/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2020 Jack Gillett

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

#include <ql/experimental/asian/analytic_cont_geom_av_price_heston.hpp>
#include <ql/math/expm1.hpp>
#include <ql/pricingengines/asian/analytic_discr_geom_av_price_heston.hpp>
#include <ql/pricingengines/vanilla/analytichestonengine.hpp>
#include <algorithm>
#include <cmath>
#include <limits>

namespace QuantLib
{

    AnalyticContinuousGeometricAveragePriceAsianHestonEngine::AnalyticContinuousGeometricAveragePriceAsianHestonEngine(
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

        riskFreeRate_ = process_->riskFreeRate();
        dividendYield_ = process_->dividendYield();
    }

    AnalyticContinuousGeometricAveragePriceAsianHestonEngine::AnalyticContinuousGeometricAveragePriceAsianHestonEngine(
        ext::shared_ptr<HestonProcess> process)
    : AnalyticContinuousGeometricAveragePriceAsianHestonEngine(std::move(process), 1e-10, 100000)
    {
    }

    AnalyticContinuousGeometricAveragePriceAsianHestonEngine::Carry
    AnalyticContinuousGeometricAveragePriceAsianHestonEngine::carryTo(Time t, Time T) const
    {
        const Real atStart = std::log(riskFreeRate_->discount(t) / dividendYield_->discount(t));
        const auto carryUntil = [&](Time u)
        { return atStart - std::log(riskFreeRate_->discount(u) / dividendYield_->discount(u)); };

        Carry result;
        result.toExpiry = carryUntil(T);
        // a day at a time, by Gauss-Legendre on two nodes, as a curve can bend or jump on any date
        Date date = riskFreeRate_->referenceDate();
        for (Time from = t; from < T;)
        {
            const Time to = date < Date::maxDate() ? std::min(T, process_->time(++date)) : T;
            if (to > from)
            {
                const Time mid = 0.5 * (from + to), half = 0.5 * (to - from), node = half / std::sqrt(3.0);
                result.integral += half * (carryUntil(mid - node) + carryUntil(mid + node));
                from = to;
            }
        }
        return result;
    }

    std::complex<Real> AnalyticContinuousGeometricAveragePriceAsianHestonEngine::logPhi(
        const std::complex<Real>& s, const std::complex<Real>& w, Time T, Time t, const Carry& carry, Size& steps) const
    {
        /* Seen from a time x before T, the mean is exp(u(x) log S + A(x) + B(x) v), times what the rates add, with
           u(x) = w + m x, m = s / T, the exposure to log S still to come. By the model's equations

               B' = q + l B + p B^2,  A' = kappa theta B,  A(0) = B(0) = 0,
               p = sigma^2 / 2,  l = rho sigma u - kappa,  q = (u^2 - u) / 2,

           and with B = G / F the first is the linear system F' = -p G, G' = l G + q F, F(0) = 1, G(0) = 0, while A is
           -(kappa theta / p) log F. Its coefficients are polynomials in x, so each coefficient of its Taylor series
           follows from the few before it. It is integrated up to T - t by steps of that series (#895):

           - at first from F = 1 and G = B at each step's start. Over a step log F is log(1 + z), z = -p times the
             integral of G, so A has no term in 1 / sigma^2 that would have to cancel, and a volatility of variance of 0
             is a value like any other (#552);
           - from where sigma |u| is at least kappa and 1 / x, so that nothing cancels any more, as F = exp(int l / 2) f
             with f'' = Q f, Q = l^2 / 4 - l' / 2 - p q, from f = 1 and f' = y at each step's start. That takes out the
             factor that turns fastest, and a term takes three products instead of five.

           A step h keeps h |Q|^(1/2) at 3 or less. That leaves the logarithm over a step on its principal branch, and
           F, where u is real, at most one zero in a step, as two lie at least pi / |Q|^(1/2) apart: F's first zero is
           where the mean becomes infinite. */
        const std::complex<Real> m = s / T;
        const Time tau = T - t;
        const Real p = 0.5 * sigma_ * sigma_, rhoBar2 = (1.0 - rho_) * (1.0 + rho_);
        const bool isReal = s.imag() == 0.0 && w.imag() == 0.0;
        constexpr Real reach = 3.0;
        const auto size = [](const std::complex<Real>& z) { return std::fabs(z.real()) + std::fabs(z.imag()); };
        const auto l = [&](Time x) { return rho_ * sigma_ * (w + m * x) - kappa_; };
        const std::complex<Real> l1 = rho_ * sigma_ * m, Q2 = -0.25 * rhoBar2 * sigma_ * sigma_ * m * m;

        std::complex<Real> A = 0.0, B = 0.0, y = 0.0, sumOfLogs = 0.0;
        Time x = 0.0, secondFrom = 0.0;
        bool second = false;
        while (x < tau)
        {
            // at x + d: u = u0 + m d, l = l0 + l1 d and Q = Q0 + Q1 d + Q2 d^2
            const std::complex<Real> u0 = w + m * x, l0 = l(x);
            const std::complex<Real> Q0 = 0.25 * (kappa_ * kappa_ + sigma_ * (sigma_ - 2.0 * rho_ * kappa_) * u0 -
                                                  rhoBar2 * sigma_ * sigma_ * u0 * u0) -
                                          0.5 * l1;
            const std::complex<Real> Q1 =
                0.25 * m * (sigma_ * (sigma_ - 2.0 * rho_ * kappa_) - 2.0 * rhoBar2 * sigma_ * sigma_ * u0);
            if (!second && sigma_ * std::abs(u0) >= std::fabs(kappa_) && sigma_ * std::abs(u0) * x >= 1.0)
            {
                second = true;
                secondFrom = x;
                y = -(p * B + 0.5 * l0);
            }

            // as long as each part of the rate allows by itself, then as all of them together do over that length
            const Real a0 = std::abs(Q0), a1 = std::abs(Q1), a2 = std::abs(Q2);
            const Real b0 = second ? 0.0 : 0.5 * std::abs(l0), b1 = second ? 0.0 : 0.5 * std::abs(l1);
            Time h = std::min({tau - x, reach / std::sqrt(a0), std::cbrt(reach * reach / a1),
                               std::sqrt(reach / std::sqrt(a2)), reach / b0, std::sqrt(reach / b1)});
            h = std::min(h, reach / (b0 + b1 * h + std::sqrt(a0 + a1 * h + a2 * h * h)));
            QL_REQUIRE(h > 0.0, "no step can be taken at an exposure of " << u0);
            QL_REQUIRE(++steps / 10 <= maxEvaluations_,
                       "maximum number of steps exceeded: more than " << 10.0 * Real(maxEvaluations_));

            // the series ends where four terms in a row are nothing beside their sum
            constexpr Size most = 80;
            constexpr Real nothing = 0x1p-54;
            if (!second)
            {
                const std::complex<Real> c0 = h * l0, c1 = h * h * l1, d0 = 0.5 * h * (u0 * u0 - u0),
                                         d1 = h * h * m * (u0 - 0.5), d2 = 0.5 * h * h * h * m * m;
                std::complex<Real> f1 = 1.0, f2 = 0.0, f3 = 0.0, g1 = B, g2 = 0.0, G = B, integral = B;
                for (Size k = 1, quiet = 0; k <= most && quiet < 4; ++k)
                {
                    const Real inverse = 1.0 / Real(k);
                    const std::complex<Real> g = inverse * (c0 * g1 + c1 * g2 + d0 * f1 + d1 * f2 + d2 * f3);
                    const std::complex<Real> f = -(p * h * inverse) * g1;
                    f3 = f2;
                    f2 = f1;
                    f1 = f;
                    g2 = g1;
                    g1 = g;
                    G += g;
                    integral += g / Real(k + 1);
                    quiet = k > 3 && size(g) <= nothing * size(G) ? quiet + 1 : 0;
                }
                integral *= h;
                const std::complex<Real> z = -p * integral;
                if (isReal && !(z.real() > -1.0))
                    return std::numeric_limits<Real>::infinity();
                // log(1 + z) / z is 1 at 0
                A += integral * (z == 0.0 ? std::complex<Real>(1.0) : log1p(z) / z);
                B = G / (1.0 + z);
            }
            else
            {
                const std::complex<Real> q0 = h * h * Q0, q1 = h * h * h * Q1, q2 = h * h * h * h * Q2;
                std::complex<Real> f1 = h * y, f2 = 1.0, f3 = 0.0, f4 = 0.0, f = 1.0 + f1, hdf = f1;
                for (Size k = 2, quiet = 0; k <= most && quiet < 4; ++k)
                {
                    const std::complex<Real> g = (q0 * f2 + q1 * f3 + q2 * f4) / Real(k * (k - 1));
                    f4 = f3;
                    f3 = f2;
                    f2 = f1;
                    f1 = g;
                    f += g;
                    hdf += Real(k) * g;
                    quiet = Real(k) * size(g) <= nothing * size(hdf) ? quiet + 1 : 0;
                }
                if (isReal && !(f.real() > 0.0))
                    return std::numeric_limits<Real>::infinity();
                sumOfLogs += std::log(f);
                y = hdf / (h * f);
            }
            x = h < tau - x ? x + h : tau;
        }
        A *= kappa_ * theta_;
        if (second)
        {
            const Time rest = tau - secondFrom;
            A -= kappa_ * theta_ / p * (0.5 * rest * (l(secondFrom) + 0.5 * rest * l1) + sumOfLogs);
            B = -(y + 0.5 * l(tau)) / p;
        }
        return (w + m * tau) * std::log(s0_->value()) + m * carry.integral + w * carry.toExpiry + A + B * v0_;
    }

    std::complex<Real> AnalyticContinuousGeometricAveragePriceAsianHestonEngine::Phi(const std::complex<Real>& s,
                                                                                     const std::complex<Real>& w,
                                                                                     Real T,
                                                                                     Real t) const
    {
        QL_REQUIRE(T > 0.0 && t >= 0.0 && t <= T, "the time t (" << t << ") must lie between 0 and T (" << T << ")");
        Size steps = 0;
        return std::exp(logPhi(s, w, T, t, carryTo(t, T), steps));
    }

    std::complex<Real> AnalyticContinuousGeometricAveragePriceAsianHestonEngine::Phi(
        const std::complex<Real>& s, const std::complex<Real>& w, Real T, Real t, Size) const
    {
        return Phi(s, w, T, t);
    }

    void AnalyticContinuousGeometricAveragePriceAsianHestonEngine::calculate() const
    {
        QL_REQUIRE(arguments_.averageType == Average::Geometric, "not a geometric average option");
        QL_REQUIRE(arguments_.exercise->type() == Exercise::European, "not an European Option");

        ext::shared_ptr<PlainVanillaPayoff> payoff = ext::dynamic_pointer_cast<PlainVanillaPayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-plain payoff given");

        // the averaging that is priced here starts where the process does (#955)
        QL_REQUIRE(arguments_.startDate == Date() || arguments_.startDate == riskFreeRate_->referenceDate(),
                   "the averaging must start on the risk-free curve's reference date, "
                       << riskFreeRate_->referenceDate() << ", not on " << arguments_.startDate);

        Real strike = payoff->strike();
        Date exercise = arguments_.exercise->lastDate();

        Time expiryTime = this->process_->time(exercise);
        QL_REQUIRE(expiryTime >= 0.0, "Expiry Date cannot be in the past");

        Real expiryDcf = riskFreeRate_->discount(expiryTime);
        Real expiryDividendDiscount = dividendYield_->discount(expiryTime);

        // TODO: extend to cover seasoned options (discussed in paper)
        const Carry carry = carryTo(0.0, expiryTime);
        Size steps = 0;
        const auto logPhiAt = [&](const std::complex<Real>& s)
        { return logPhi(s, 0.0, expiryTime, 0.0, carry, steps); };

        // The average's forward F is Phi(1). An option that expires today is on today's spot.
        const Real forward = expiryTime > 0.0 ? std::exp(std::real(logPhiAt(1.0))) : s0_->value();
        QL_REQUIRE(std::isfinite(forward), "non-finite forward of the average: " << forward);

        /* The call is F less Lewis's integral, and the put K less it, so term1 is (F - K) / 2 and term2 (F + K) / 2
           less the integral. Where the average is known, as today or where the variance starts at 0 and stays there,
           that integral is min(F, K), and term2 |F - K| / 2, which makes the price the discounted intrinsic value. So
           it is at a strike at or below 0, as the call is exercised on every path, and where a moment of the average
           bounds the time value by the accuracy asked. */
        const Real term1 = 0.5 * (forward - strike);
        Real term2 = std::fabs(term1), cutoff = 0.0;
        Size evaluations = 0;
        const bool averageKnown = expiryTime == 0.0 || (v0_ == 0.0 && (theta_ == 0.0 || kappa_ == 0.0));
        // the variance of the average's logarithm without a volatility of variance, at the mean variance
        const Real V = (theta_ + (v0_ - theta_) * detail::decayRatio(kappa_ * expiryTime)) * expiryTime / 3.0;
        /* A bound needs |p| V^(1/2) of about 2. Next to the forward the order asked for has no end, and a hundred
           deviations is where it is left alone. */
        const auto logMoment = [&](Real p)
        { return p * p * V < 1e4 ? std::real(logPhiAt(p)) : std::numeric_limits<Real>::infinity(); };
        if (!averageKnown && strike > 0.0 &&
            !detail::negligibleTimeValue(logMoment, forward, strike, relativeAccuracy_))
        {
            /* The search for the cut-off starts from Andersen and Piterbarg's limit, at the average's decay rate c, in
               which a variance still to run for a time x has the weight x / T, and V. Without a volatility of variance
               only the Gaussian is left. */
            const Real eps = relativeAccuracy_ / 100.0;
            const Real c = std::sqrt(1.0 - rho_ * rho_) * (v0_ + 0.5 * kappa_ * theta_ * expiryTime) / sigma_;
            const Real guess =
                c > 0.0 && std::isfinite(c) ?
                    AnalyticHestonEngine::Integration::andersenPiterbargIntegrationLimit(c, eps, V, 1.0) :
                    (V > 0.0 ? std::sqrt(-2.0 * std::log(eps) / V) : 1.0);
            const auto phi = [&](Real u) { return std::exp(logPhiAt(std::complex<Real>(0.5, u))); };
            const detail::LewisIntegral integral =
                detail::lewisIntegral(phi, forward, strike, guess, relativeAccuracy_, maxEvaluations_);
            term2 = 0.5 * (forward + strike) - integral.value;
            cutoff = integral.cutoff;
            evaluations = integral.evaluations;
        }

        // Apply the payoff functions
        Real value = 0.0;
        switch (payoff->optionType())
        {
            case Option::Call:
                value = expiryDcf * (term1 + term2);
                break;
            case Option::Put:
                value = expiryDcf * (-term1 + term2);
                break;
            default:
                QL_FAIL("unknown option type");
        }

        results_.value = value;

        results_.additionalResults["dcf"] = expiryDcf;
        results_.additionalResults["qf"] = expiryDividendDiscount;
        results_.additionalResults["s0"] = s0_->value();
        results_.additionalResults["strike"] = strike;
        results_.additionalResults["expiryTime"] = expiryTime;
        results_.additionalResults["exercise"] = exercise;

        results_.additionalResults["term1"] = term1;
        results_.additionalResults["term2"] = term2;
        results_.additionalResults["cutoff"] = cutoff;
        results_.additionalResults["evaluations"] = evaluations;
        results_.additionalResults["steps"] = steps;
    }
}
