/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2020, 2021 Jack Gillett

 This file is part of QuantLib, a free-software/open-source library
 for financial quantitative analysts and developers - http://quantlib.org/

 QuantLib is free software: you can redistribute it and/or modify it
 under the terms of the QuantLib license.  You should have received a
 copy of the license along with this program; if not, please email
 <quantlib-dev@lists.sf.net>. The license is also available online at
 <https://www.quantlib.org/license.shtml>.

 This program is distributed in the hope that it will be useful, but WITHOUT
 ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 FOR A PARTICULAR PURPOSE.  See the license for more details.
*/

#include <ql/math/expm1.hpp>
#include <ql/math/integrals/kronrodintegral.hpp>
#include <ql/pricingengines/asian/analytic_discr_geom_av_price_heston.hpp>
#include <ql/pricingengines/asian/mcdiscreteasianenginebase.hpp>
#include <ql/pricingengines/vanilla/analytichestonengine.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <utility>

namespace QuantLib
{

    namespace
    {
        /* log F continued in tau from tau = 0, where F is 1 (#392). With g = c / temp and q = (1 - g) / (1 + g),
           F = e^x (1 + q e^-2x) / (1 + q), so the principal logs give x + Log(1 + q e^-2x) - Log(1 + q) up to 2 pi i n,
           where n counts the crossings of w(s) = 1 + q e^(-2 s x), s from 0 to 1, over its negative real axis. w is on
           that axis where |q| e^(-2 s Re x) > 1 and arg q - 2 s Im x is pi modulo 2 pi; as Re x >= 0, that is only
           below s* = min(1, log|q| / (2 Re x)), and never where |q| <= 1. The crossings are the points pi + 2 pi k the
           phase passes on [0, s*): downwards where Im x > 0, upwards where it is below 0. */
        std::complex<Real> continuedLogOfF(const std::complex<Real>& q, const std::complex<Real>& x)
        {
            const std::complex<Real> principal = x + std::log(1.0 + q * std::exp(-2.0 * x)) - std::log(1.0 + q);
            const Real modulus = std::abs(q);
            if (!(modulus > 1.0))
                return principal;
            const Real a = x.real(), b = x.imag(), phase0 = std::arg(q);
            const Real sStar = a > 0.0 ? std::min(1.0, std::log(modulus) / (2.0 * a)) : 1.0;
            const Real phase1 = phase0 - 2.0 * b * sStar;
            // the counts are held in Reals: exact below 2^53, and defined beyond, where no price is resolved anyway
            const Real k0 = std::ceil((phase0 - M_PI) / (2.0 * M_PI)), k1 = std::ceil((phase1 - M_PI) / (2.0 * M_PI));
            Real n = 0.0;
            if (b > 0.0)
                n = -std::max(0.0, k0 - k1);
            else if (b < 0.0)
                n = std::max(0.0, k1 - k0);
            return principal + std::complex<Real>(0.0, 2.0 * M_PI * n);
        }
    }

    namespace detail
    {

        LewisIntegral lewisIntegral(const std::function<std::complex<Real>(Real)>& phi,
                                    Real forward,
                                    Real strike,
                                    Real cutoff,
                                    Real relativeAccuracy,
                                    Size maxEvaluations)
        {
            /* The cut-off U. Beyond u the integrand's tail is at most K crit(u), crit(u) = u |phi(u)| / (pi sqrt(K)
               (u^2 + 1/4)), where |phi| doesn't rise past u; U is where crit falls to relativeAccuracy / 100. The
               search starts from the cut-off given: it doubles while crit is above that (at most 64 times) or halves
               while crit at half is not (down to 1), then bisects 30 times between the last two points. */
            const Real eps = relativeAccuracy / 100.0;
            const Real logK = std::log(strike), sqrtK = std::sqrt(strike);
            const std::complex<Real> i(0.0, 1.0);
            Real U = cutoff;
            Size used = 0;
            const auto crit = [&](Real u)
            {
                const Real bound = u * std::abs(phi(u)) / (M_PI * sqrtK * (u * u + 0.25));
                QL_REQUIRE(std::isfinite(bound), "non-finite integrand bound at u = " << u);
                return bound;
            };
            if (crit(U) > eps)
            {
                Real lo = U, hi = 2.0 * U;
                for (Size doublings = 0; doublings < 64 && crit(hi) > eps; ++doublings)
                {
                    lo = hi;
                    hi *= 2.0;
                }
                for (Size b = 0; b < 30; ++b)
                {
                    const Real mid = 0.5 * (lo + hi);
                    (crit(mid) > eps ? lo : hi) = mid;
                }
                U = hi;
            }
            else
            {
                Real hi = U;
                while (hi > 1.0 && crit(0.5 * hi) <= eps)
                    hi *= 0.5;
                if (hi < U && hi > 1.0)
                {
                    Real lo = 0.5 * hi;
                    for (Size b = 0; b < 30; ++b)
                    {
                        const Real mid = 0.5 * (lo + hi);
                        (crit(mid) > eps ? lo : hi) = mid;
                    }
                }
                U = hi;
            }

            /* Panels [0, 1], [1, 2], [2, 4], ... up to U. At each panel end, the rate at which the integrand's phase
               turns, |arg(Phi(1/2 + i(u + d)) e^{-id log K} / Phi(1/2 + iu))| / d, the larger of its values at steps d
               and d / 2, d = 1e-3 max(1, 1e-6 u). A panel with p > 1 periods at the larger of its ends' rates is split
               into ceil(p) equal pieces, each integrated by adaptive Gauss-Kronrod from 15 points: on a wider piece,
               the 15- and 7-point estimates can agree with each other and both be wrong. Where the pieces need more
               evaluations than the budget, the price is refused. */
            std::vector<Real> edges{0.0};
            for (Real e = 1.0; e < U; e *= 2.0)
                edges.push_back(e);
            edges.push_back(U);
            const Size panels = edges.size() - 1;
            const auto rate = [&](Real u)
            {
                const Real d = 1e-3 * std::max(1.0, 1e-6 * u);
                const std::complex<Real> p0 = phi(u);
                const Real r1 = std::fabs(std::arg(phi(u + d) * std::polar(1.0, -d * logK) / p0) / d),
                           r2 = std::fabs(std::arg(phi(u + 0.5 * d) * std::polar(1.0, -0.5 * d * logK) / p0) /
                                          (0.5 * d));
                QL_REQUIRE(std::isfinite(r1) && std::isfinite(r2), "non-finite phase rate at u = " << u);
                return std::max(r1, r2);
            };
            std::vector<Real> rates(panels + 1);
            for (Size j = 0; j <= panels; ++j)
                rates[j] = rate(edges[j]);
            std::vector<Size> pieces(panels, 1);
            Real needed = 0.0;
            for (Size j = 0; j < panels; ++j)
            {
                const Real periods = (edges[j + 1] - edges[j]) * std::max(rates[j], rates[j + 1]) / (2.0 * M_PI);
                // more pieces than any budget could take are refused below, whatever their count
                if (periods > 1.0)
                    pieces[j] = Size(std::min(std::ceil(periods), 1e15));
                needed += 15.0 * Real(pieces[j]);
            }
            QL_REQUIRE(needed <= Real(maxEvaluations), "maximum number of function evaluations exceeded: "
                                                           << needed
                                                           << " needed to resolve the integrand's oscillation");

            /* The tolerance, relativeAccuracy times the larger of F and K, is shared out equally between the panels,
               and a panel's between its pieces. The integrand is taken over the power of two 2^e at or below the larger
               of F and K, which leaves every sum and comparison the integrator makes the same to the bit, and the
               integral, times 2^e again, too; but the tolerance it sees, relativeAccuracy (F or K) / 2^e over the
               pieces, is then above its floor, QL_EPSILON, whatever the units of S and K, unless a piece's share is
               below about 2.2e-16 of relativeAccuracy. */
            const Real scale = std::ldexp(1.0, std::ilogb(std::max(forward, strike)));
            const Real tolerance = relativeAccuracy * (std::max(forward, strike) / scale) / Real(panels);
            const Size mostPieces = *std::max_element(pieces.begin(), pieces.end());
            QL_REQUIRE(tolerance / Real(mostPieces) > QL_EPSILON,
                       "the accuracy asked for, " << relativeAccuracy << " shared between " << panels
                                                  << " panels and up to " << mostPieces
                                                  << " pieces a panel, is below what the integrator resolves");
            const auto scaled = [&](Real u)
            { return sqrtK / M_PI / scale * std::real(phi(u) * std::exp(-u * logK * i)) / (u * u + 0.25); };
            Size piecesLeft = std::accumulate(pieces.begin(), pieces.end(), Size(0));
            Real integral = 0.0;
            for (Size j = 0; j < panels; ++j)
            {
                const Real width = (edges[j + 1] - edges[j]) / Real(pieces[j]);
                Real part = 0.0;
                for (Size k = 0; k < pieces[j]; ++k, --piecesLeft)
                {
                    // refinements of earlier pieces may have taken what the pieces still to come need
                    QL_REQUIRE(maxEvaluations - used >= 15 * piecesLeft,
                               "maximum number of function evaluations exceeded: "
                                   << maxEvaluations - used << " left for the " << piecesLeft
                                   << " pieces still to integrate, as refinements took the rest");
                    const Real lo = edges[j] + width * Real(k),
                               hi = k + 1 == pieces[j] ? edges[j + 1] : edges[j] + width * Real(k + 1);
                    GaussKronrodAdaptive integrator(tolerance / Real(pieces[j]), maxEvaluations - used, 0);
                    part += integrator(scaled, lo, hi);
                    used += integrator.numberOfEvaluations();
                }
                integral += part;
            }
            return {scale * integral, U, used};
        }

        bool negligibleTimeValue(const std::function<Real(Real)>& logMoment,
                                 Real forward,
                                 Real strike,
                                 Real relativeAccuracy)
        {
            /* At any p above 1 where K is above F, and at any p below 0 where K is below it, the time value is at most
               K^(1 - p) times the moment of order p, as (A - K)+ or (K - A)+ is at most K (A / K)^p, if that moment is
               finite. By Jensen's inequality it takes a p, or 1 - p, of at least -log(relativeAccuracy) / |log(F / K)|,
               and the nearer p is to [0, 1], the surer is its moment to be finite. Of 1,973 random options that needed
               more than 100,000 evaluations 1.1 times that settled 1,967, and no multiple from 1.02 to 5 settled the
               other six (#397). */
            const Real logF = std::log(forward), logK = std::log(strike), logAccuracy = std::log(relativeAccuracy);
            const Real q = std::max(1.5, 1.1 * std::fabs(logAccuracy / (logK - logF))), p = logK > logF ? q : 1.0 - q;
            return logMoment(p) + (1.0 - p) * logK <= logAccuracy + std::max(logK, logF);
        }

    }

    AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::AnalyticDiscreteGeometricAveragePriceAsianHestonEngine(
        ext::shared_ptr<HestonProcess> process, Real relativeAccuracy, Size maxEvaluations)
    : process_(std::move(process)), relativeAccuracy_(relativeAccuracy), maxEvaluations_(maxEvaluations)
    {
        registerWith(process_);

        v0_ = process_->v0();
        rho_ = process_->rho();
        kappa_ = process_->kappa();
        theta_ = process_->theta();
        sigma_ = process_->sigma();
        s0_ = process_->s0();
        logS0_ = std::log(s0_->value());

        riskFreeRate_ = process_->riskFreeRate();
        dividendYield_ = process_->dividendYield();
    }

    AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::AnalyticDiscreteGeometricAveragePriceAsianHestonEngine(
        ext::shared_ptr<HestonProcess> process)
    : AnalyticDiscreteGeometricAveragePriceAsianHestonEngine(std::move(process), 1e-10, 100000)
    {
    }

    AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::AnalyticDiscreteGeometricAveragePriceAsianHestonEngine(
        ext::shared_ptr<HestonProcess> process, Real)
    : AnalyticDiscreteGeometricAveragePriceAsianHestonEngine(std::move(process))
    {
    }

    std::complex<Real> AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::F(const std::complex<Real>& z1,
                                                                                 const std::complex<Real>& z2,
                                                                                 Time tau) const
    {
        std::complex<Real> temp = std::sqrt(kappa_ * kappa_ - 2.0 * z1 * sigma_ * sigma_);
        std::complex<Real> x = 0.5 * tau * temp;
        // Where |x| < 1e-4, sinh(x) / temp = (tau / 2) sinh(x) / x comes from its series, whose first term left out,
        // x^4 / 120, is below 8.4e-19 there. That covers temp = 0, where the quotient is 0 / 0 (#385).
        if (std::norm(x) < 1e-8)
        {
            return cosh(x) + (kappa_ - z2 * sigma_ * sigma_) * (0.5 * tau) * (1.0 + x * x / 6.0);
        }
        return cosh(x) + (kappa_ - z2 * sigma_ * sigma_) * sinh(x) / temp;
    }

    std::complex<Real> AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::z(const std::complex<Real>& s,
                                                                                 const std::complex<Real>& w,
                                                                                 Size k,
                                                                                 Size n) const
    {
        auto k_ = Real(k);
        auto n_ = Real(n);
        std::complex<Real> term1 = (2 * rho_ * kappa_ - sigma_) * ((n_ - k_ + 1) * s + n_ * w) / (2 * sigma_ * n_);
        std::complex<Real> term2 = (1 - rho_ * rho_) * pow(((n_ - k_ + 1) * s + n_ * w), 2) / (2 * n_ * n_);

        return term1 + term2;
    }

    std::complex<Real> AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::omega(
        const std::complex<Real>& s, const std::complex<Real>& w, Size k, Size kStar, Size n) const
    {
        if (k == kStar)
        {
            return 0;
        }
        else if (k == n + 1)
        {
            return rho_ * w / sigma_;
        }
        else
        {
            return rho_ * s / (sigma_ * n);
        }
    }

    std::complex<Real> AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::a(const std::complex<Real>& s,
                                                                                 const std::complex<Real>& w,
                                                                                 Time t,
                                                                                 Time T,
                                                                                 Size kStar,
                                                                                 const std::vector<Time>& t_n,
                                                                                 const Carry& carry) const
    {
        auto kStar_ = Real(kStar);
        auto n_ = Real(t_n.size());
        Real temp = -rho_ * kappa_ * theta_ / sigma_;

        Time summation = 0.0;
        Real summation2 = 0.0;
        for (Size i = kStar + 1; i <= t_n.size(); i++)
        {
            summation += t_n[i - 1];
            summation2 += carry.toFixing[i - 1];
        }
        // This is Eq (16) modified for non-constant rates
        std::complex<Real> term1 =
            (s * (n_ - kStar_) / n_ + w) * (logS0_ - rho_ * v0_ / sigma_ - t * temp - carry.toStart);
        std::complex<Real> term2 = temp * (s * summation / n_ + w * T) + w * carry.toExpiry + summation2 * s / n_;

        return term1 + term2;
    }

    std::complex<Real>
    AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::omega_tilde(const std::complex<Real>& s,
                                                                        const std::complex<Real>& w,
                                                                        Size k,
                                                                        Size kStar,
                                                                        Size n,
                                                                        const std::vector<Time>& tauK) const
    {
        std::complex<Real> omega_k = omega(s, w, k, kStar, n);
        if (k == n + 1)
        {
            return omega_k;
        }
        else
        {
            Time dTauk = tauK[k + 1] - tauK[k];
            std::complex<Real> z_kp1 = z(s, w, k + 1, n);

            // omega_tilde calls itself recursivly, use lookup map to avoid extreme slowdown when k large
            std::complex<Real> omega_kp1 = 0.0;

            auto position = omegaTildeLookupTable_.find(k + 1);

            if (position != omegaTildeLookupTable_.end())
            {
                std::complex<Real> value = position->second;
                omega_kp1 = value;
            }
            else
            {
                omega_kp1 = omega_tilde(s, w, k + 1, kStar, n, tauK);
            }

            // kappa / sigma^2 - 2 F~ / (F sigma^2) = [w' cosh x + (2z - kappa w') sinh(x) / temp] / F, w' = omega_kp1,
            // with no 1 / sigma^2 left (#384). Where |x| >= 1e-4, the numerator and F are both taken times e^-x, from
            // e^-2x - 1 without cancellation; below, from F's series.
            const std::complex<Real> temp = std::sqrt(kappa_ * kappa_ - 2.0 * z_kp1 * sigma_ * sigma_);
            const std::complex<Real> x = 0.5 * dTauk * temp;
            const std::complex<Real> c = kappa_ - omega_kp1 * sigma_ * sigma_, d = 2.0 * z_kp1 - kappa_ * omega_kp1;
            std::complex<Real> num, den;
            if (std::norm(x) < 1e-8)
            {
                const std::complex<Real> S = 0.5 * dTauk * (1.0 + x * x / 6.0), ch = std::cosh(x);
                num = omega_kp1 * ch + d * S;
                den = ch + c * S;
            }
            else
            {
                const std::complex<Real> em = expm1(-2.0 * x), ce = 1.0 + 0.5 * em, se = -0.5 * em / temp;
                num = omega_kp1 * ce + d * se;
                den = ce + c * se;
            }
            // den, e^-2x where c = -temp, can round to 0 there once e^-2x is lost against 1; the quotient's limit is w'
            std::complex<Real> result = omega_k + (den == 0.0 ? omega_kp1 : num / den);

            // Store this value in our mutable lookup map
            omegaTildeLookupTable_[k] = result;

            return result;
        }
    }

    AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::Carry
    AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::carryTo(Time t, Time T, const std::vector<Time>& t_n) const
    {
        Carry result;
        result.toStart = -std::log(riskFreeRate_->discount(t) / dividendYield_->discount(t));
        result.toExpiry = -std::log(riskFreeRate_->discount(T) / dividendYield_->discount(T));
        result.toFixing.reserve(t_n.size());
        for (Time fixingTime : t_n)
        {
            // no curve has a discount factor for the times of -1 that calculate() puts in front, and a() skips them
            if (fixingTime < 0)
            {
                result.toFixing.push_back(1.0);
            }
            else
            {
                result.toFixing.push_back(
                    -std::log(riskFreeRate_->discount(fixingTime) / dividendYield_->discount(fixingTime)));
            }
        }
        return result;
    }

    std::complex<Real> AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::Phi(const std::complex<Real> s,
                                                                                   const std::complex<Real> w,
                                                                                   Time t,
                                                                                   Time T,
                                                                                   Size kStar,
                                                                                   const std::vector<Time>& t_n,
                                                                                   const std::vector<Time>& tauK) const
    {
        const Size n = t_n.size();
        QL_REQUIRE(n > 0, "no fixing times given");
        QL_REQUIRE(kStar <= n, "kStar (" << kStar << ") exceeds the number of fixings (" << n << ")");
        QL_REQUIRE(tauK.size() >= n + 2, "at least " << n + 2 << " times needed in tauK, " << tauK.size() << " given");
        QL_REQUIRE(tauK[kStar] == t && tauK[n + 1] == T &&
                       std::equal(t_n.begin() + kStar, t_n.end(), tauK.begin() + kStar + 1) &&
                       std::is_sorted(tauK.begin() + kStar, tauK.begin() + n + 2),
                   "tauK must have the start, the fixing times from kStar on and the expiry, in the order of time");

        return phiOnCarry(s, w, t, T, kStar, t_n, tauK, carryTo(t, T, t_n));
    }

    std::complex<Real> AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::phiOnCarry(const std::complex<Real> s,
                                                                                          const std::complex<Real> w,
                                                                                          Time t,
                                                                                          Time T,
                                                                                          Size kStar,
                                                                                          const std::vector<Time>& t_n,
                                                                                          const std::vector<Time>& tauK,
                                                                                          const Carry& carry) const
    {
        return std::exp(logPhiOnCarry(s, w, t, T, kStar, t_n, tauK, carry));
    }

    std::complex<Real>
    AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::logPhiOnCarry(const std::complex<Real> s,
                                                                          const std::complex<Real> w,
                                                                          Time t,
                                                                          Time T,
                                                                          Size kStar,
                                                                          const std::vector<Time>& t_n,
                                                                          const std::vector<Time>& tauK,
                                                                          const Carry& carry) const
    {

        // Clear the mutable lookup map before evaluating Phi
        omegaTildeLookupTable_ = std::map<Size, std::complex<Real>>();

        Size n = t_n.size();
        // from the last interval down, so that each value finds the next one in the table
        for (Size k = n; k > kStar; --k)
            omega_tilde(s, w, k, kStar, n, tauK);
        std::complex<Real> aTerm = a(s, w, t, T, kStar, t_n, carry);
        std::complex<Real> omegaTerm = v0_ * omega_tilde(s, w, kStar, kStar, n, tauK);

        // term3 - term4, kappa^2 theta (T - t) / sigma^2 - (2 kappa theta / sigma^2) sum log F, an interval at a time:
        // (2 kappa theta / sigma^2)(kappa dTau / 2 - log F), with log F = x + log(1 + q), q = (c - temp) e^-x sinh(x) /
        // temp and c - temp = sigma^2 [2z / (kappa + temp) - w'], is 2 kappa theta z dTau / (kappa + temp) - (2 kappa
        // theta / sigma^2) log(1 + q). q is of order sigma^2, so no two terms of order 1 / sigma^2 cancel (#384). The
        // log takes the branch of log F continued in tau from tau = 0 (#392).
        std::complex<Real> sum34 = 0.0;
        for (Size i = kStar + 1; i <= n + 1; i++)
        {
            Real dTau = tauK[i] - tauK[i - 1];
            std::complex<Real> z_k = z(s, w, i, n);
            std::complex<Real> omega_tilde_k = omega_tilde(s, w, i, kStar, n, tauK);

            const std::complex<Real> temp = std::sqrt(kappa_ * kappa_ - 2.0 * z_k * sigma_ * sigma_);
            const std::complex<Real> x = 0.5 * dTau * temp, c = kappa_ - omega_tilde_k * sigma_ * sigma_;
            const std::complex<Real> kpt = kappa_ + temp;
            const bool small = std::norm(x) < 1e-8;
            // e^-x sinh(x) / temp, from F's series where |x| < 1e-4
            const std::complex<Real> se =
                small ? std::exp(-x) * (0.5 * dTau) * (1.0 + x * x / 6.0) : -0.5 * expm1(-2.0 * x) / temp;
            std::complex<Real> l1;
            if (!small && 1.0 + c / temp == 0.0)
                l1 = -2.0 * x; // F = e^-x
            else
            {
                const std::complex<Real> q = kpt == 0.0 ? -omega_tilde_k : 2.0 * z_k / kpt - omega_tilde_k;
                l1 = log1p(sigma_ * sigma_ * q * se);
            }
            const std::complex<Real> zPart =
                kpt == 0.0 ? std::complex<Real>(0.0) : 2.0 * kappa_ * theta_ * z_k * dTau / kpt;
            // m: the turns of 2 pi between x + log(1 + q) and log F continued in tau from 0, where F is 1, without
            // forming F where |x| >= 1e-4 (it overflows past Re x of about 710). Below, F is near 1 and its principal
            // log is that branch. Where 1 + g is 0, F is e^-x.
            std::complex<Real> logF;
            if (small)
                logF = std::log(F(z_k, omega_tilde_k, dTau));
            else
            {
                const std::complex<Real> g = c / temp;
                logF = 1.0 + g == 0.0 ? -x + std::log(0.5 * (1.0 - g)) : continuedLogOfF((1.0 - g) / (1.0 + g), x);
            }
            const Real m = std::round((logF.imag() - x.imag() - l1.imag()) / (2.0 * M_PI));
            sum34 += zPart - 2.0 * kappa_ * theta_ * (l1 + std::complex<Real>(0.0, 2.0 * M_PI * m)) / (sigma_ * sigma_);
        }

        return aTerm + omegaTerm + sum34;
    }

    Real AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::logMoment(Real p,
                                                                           Time T,
                                                                           Size kStar,
                                                                           const std::vector<Time>& t_n,
                                                                           const std::vector<Time>& tauK,
                                                                           const Carry& carry) const
    {
        const Real result = std::real(logPhiOnCarry(p, 0.0, 0.0, T, kStar, t_n, tauK, carry));
        /* The moment is finite where on each interval F stays above 0 from the interval's end, where it is 1, back to
           its start; beyond F's first zero the formula goes on giving numbers that are no moments. At a real p, with
           d = kappa^2 - 2 z sigma^2, m = sqrt|d|, c = kappa - omega~ sigma^2 and x = tau m / 2, F is
           cosh x + (c / m) sinh x where d > 0, which has a zero only where c < -m, at x = atanh(-m / c), and
           cos x + (c / m) sin x where d < 0, whose first zero is at x = atan2(m, -c). */
        const Size n = t_n.size();
        for (Size k = kStar + 1; k <= n + 1; ++k)
        {
            const Real d = kappa_ * kappa_ - 2.0 * std::real(z(p, 0.0, k, n)) * sigma_ * sigma_;
            const Real c = kappa_ - std::real(omega_tilde(p, 0.0, k, kStar, n, tauK)) * sigma_ * sigma_;
            const Real m = std::sqrt(std::fabs(d)), x = 0.5 * (tauK[k] - tauK[k - 1]) * m;
            const bool finite = d > 0.0 ? c >= -m || x < std::atanh(-m / c) : x < std::atan2(m, -c);
            if (!finite)
                return std::numeric_limits<Real>::infinity();
        }
        return result;
    }

    void AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::calculate() const
    {
        /* this engine cannot really check for the averageType==Geometric
           since it can be used as control variate for the Arithmetic version
        QL_REQUIRE(arguments_.averageType == Average::Geometric,
                   "not a geometric average option");
        */
        QL_REQUIRE(arguments_.exercise->type() == Exercise::European, "not an European Option");

        Real runningLog;
        Size pastFixings;
        if (arguments_.averageType == Average::Geometric)
        {
            QL_REQUIRE(arguments_.runningAccumulator > 0.0,
                       "positive running product required: " << arguments_.runningAccumulator << " not allowed");
            runningLog = std::log(arguments_.runningAccumulator);
            pastFixings = arguments_.pastFixings;
        }
        else
        { // it is being used as control variate
            runningLog = 0.0;
            pastFixings = 0;
        }
        // each fixing has its time in the lists below and in the results
        constexpr Size most = 1000000;
        QL_REQUIRE(pastFixings <= most && arguments_.fixingDates.size() <= most - pastFixings,
                   "more than " << most << " fixings given");

        ext::shared_ptr<PlainVanillaPayoff> payoff = ext::dynamic_pointer_cast<PlainVanillaPayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-plain payoff given");

        Real strike = payoff->strike();
        Date exercise = arguments_.exercise->lastDate();

        Time expiryTime = this->process_->time(exercise);
        QL_REQUIRE(expiryTime >= 0.0, "Expiry Date cannot be in the past");

        Real expiryDcf = riskFreeRate_->discount(expiryTime);

        Time startTime = 0.0;
        std::vector<Time> fixingTimes, tauK;
        for (auto& fixingDate : arguments_.fixingDates)
        {
            fixingTimes.push_back(this->process_->time(fixingDate));
        }
        std::sort(fixingTimes.begin(), fixingTimes.end());
        tauK = fixingTimes;

        // tauK is just a vector of the sorted future fixing times (ie. from the kStar element
        // onwards), with t pushed on the front and T pushed on the back!
        tauK.insert(tauK.begin(), startTime);
        tauK.push_back(expiryTime);

        // In the paper, seasoned asians are dealt with by letting the start time variable be greater
        // than 0. We can achieve the same by fixing the start time to 0.0, but attaching 'dummy'
        // fixing times at t=-1 for each past fixing, at the front of the fixing times arrays
        fixingTimes.insert(fixingTimes.begin(), pastFixings, -1.0);
        tauK.insert(tauK.begin(), pastFixings, -1.0);

        if (fixingTimes.empty())
        {
            /* Used as an arithmetic engine's control variate, which leaves the past fixings out, throw what that
               engine itself throws when no fixing is to come: it prices the control variate before it checks its
               schedule. */
            if (arguments_.averageType != Average::Geometric)
                throw detail::PastFixingsOnly();
            QL_FAIL("no fixing dates and no past fixings given");
        }
        Size kStar = pastFixings;

        // Need the log of some discount factors to calculate the r-adjusted a factor (Eq 16)
        const Carry carry = carryTo(startTime, expiryTime, fixingTimes);

        // To account for seasoning, we need to calculate an 'adjusted' strike (Eq 6)
        Real prefactor = std::exp(runningLog / fixingTimes.size());
        Real adjustedStrike = strike / prefactor;

        // Eq (23)'s first term, (F - K) / 2, with F = Phi(1), the forward of the geometric average. Where no fixing has
        // passed and every fixing still to come falls on one date, the average is the spot on that date, and F is its
        // forward, S0 D_q / D_r there, taken exactly: Phi(1) is ill-conditioned there where kappa < rho sigma, as
        // 1 + g is 0 at s = 1 on the interval to that date (#392).
        const bool oneDate = kStar == 0 && fixingTimes.front() == fixingTimes.back();
        Real term1 =
            0.5 * ((oneDate ? std::exp(logS0_ + carry.toFixing[0]) :
                              std::real(phiOnCarry(1, 0, startTime, expiryTime, kStar, fixingTimes, tauK, carry))) -
                   adjustedStrike);
        const Real forward = 2.0 * term1 + adjustedStrike;
        QL_REQUIRE(std::isfinite(forward), "non-finite forward of the average: " << forward);

        /* Where the average is known, Phi(s) is F^s, and the integrand, with nothing random left, doesn't decay:
           where no fixing is to come after today, or the variance starts at 0 and stays there (v0 = 0, with
           theta or kappa 0). The integral is then min(F, K) exactly, so term2 is |F - K| / 2, which is |term1|,
           and the price the discounted intrinsic value. At a strike at or below 0 it is that whatever the variance
           (#398): the call is exercised on every path, so its value is F - K, and the put never is. */
        const bool averageKnown =
            (v0_ == 0.0 && (theta_ == 0.0 || kappa_ == 0.0)) ||
            std::all_of(fixingTimes.begin() + kStar, fixingTimes.end(), [](Time t) { return t == 0.0; });
        /* Far from the forward for the average's deviation, the time value is below the accuracy asked, while the
           integrand still turns at the rate |log(F / K)| up to a cut-off that grows as the fixings pass: hundreds of
           thousands of evaluations (#397). Where a moment bounds the time value by that accuracy, the price is the
           discounted intrinsic value. */
        const auto logMomentOfOrder = [&](Real p) { return logMoment(p, expiryTime, kStar, fixingTimes, tauK, carry); };
        Real term2 = std::fabs(term1), U = 0.0;
        Size used = 0;
        if (!averageKnown && adjustedStrike > 0.0 &&
            !detail::negligibleTimeValue(logMomentOfOrder, forward, adjustedStrike, relativeAccuracy_))
        {
            /* Lewis's form on Re s = 1/2 (#392): the call is F less sqrt(K) / pi times the integral over u from 0 to
               infinity of Re[Phi(1/2 + iu) e^{-iu log K}] / (u^2 + 1/4), so term2 is (F + K) / 2 less that. It takes
               one Phi a node, and its integrand is finite at u = 0, so the integral starts there. Eqs (23)-(24) took
               two Phi a node, on 128 Gauss-Legendre nodes from 1e-8 of a fixed cut-off of 100 to the cut-off. The
               search for the cut-off starts from Andersen and Piterbarg's limit, at the average's decay rate c and its
               Gaussian variance V (the average weights each interval's variance by the share w of the fixings still to
               come after it). */
            const Real eps = relativeAccuracy_ / 100.0;
            const Size nFixings = fixingTimes.size();
            Real sumW = 0.0, sumW2 = 0.0;
            for (Size k = kStar + 1; k <= nFixings; ++k)
            {
                const Real w = Real(nFixings - k + 1) / Real(nFixings), dTau = tauK[k] - tauK[k - 1];
                sumW += dTau * w;
                sumW2 += dTau * w * w;
            }
            const Real c = std::sqrt(1.0 - rho_ * rho_) / sigma_ *
                           (v0_ * Real(nFixings - kStar) / Real(nFixings) + kappa_ * theta_ * sumW);
            const Real V = (theta_ + (v0_ - theta_) * detail::decayRatio(kappa_ * expiryTime)) * sumW2;
            const Real cutoff =
                c > 0.0 ? AnalyticHestonEngine::Integration::andersenPiterbargIntegrationLimit(c, eps, V, 1.0) :
                          (V > 0.0 ? std::sqrt(-2.0 * std::log(eps) / V) : 1.0);
            const auto phi = [&](Real u)
            {
                return phiOnCarry(std::complex<Real>(0.5, u), 0.0, startTime, expiryTime, kStar, fixingTimes, tauK,
                                  carry);
            };
            const detail::LewisIntegral integral =
                detail::lewisIntegral(phi, forward, adjustedStrike, cutoff, relativeAccuracy_, maxEvaluations_);
            U = integral.cutoff;
            used = integral.evaluations;
            term2 = 0.5 * (forward + adjustedStrike) - integral.value;
        }

        // Apply the payoff functions
        Real value = 0.0;
        switch (payoff->optionType())
        {
            case Option::Call:
                value = expiryDcf * prefactor * (term1 + term2);
                break;
            case Option::Put:
                value = expiryDcf * prefactor * (-term1 + term2);
                break;
            default:
                QL_FAIL("unknown option type");
        }

        results_.value = value;

        results_.additionalResults["dcf"] = expiryDcf;
        results_.additionalResults["s0"] = s0_->value();
        results_.additionalResults["strike"] = strike;
        results_.additionalResults["expiryTime"] = expiryTime;
        results_.additionalResults["term1"] = term1;
        results_.additionalResults["term2"] = term2;
        results_.additionalResults["cutoff"] = U;
        results_.additionalResults["evaluations"] = used;
        results_.additionalResults["fixingTimes"] = fixingTimes;
        results_.additionalResults["tauK"] = tauK;
        results_.additionalResults["adjustedStrike"] = adjustedStrike;
        results_.additionalResults["prefactor"] = prefactor;
        results_.additionalResults["kStar"] = kStar;
    }
}
