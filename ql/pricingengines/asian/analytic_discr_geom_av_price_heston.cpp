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
#include <ql/pricingengines/asian/analytic_discr_geom_av_price_heston.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace QuantLib
{

    // A class to perform the integrations in Eqs (23) and (24)
    class AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::Integrand
    {
      private:
        Real t_, T_, K_, logK_;
        Size kStar_;
        const std::vector<Time> t_n_, tauK_;
        const Carry& carry_;
        const AnalyticDiscreteGeometricAveragePriceAsianHestonEngine* const parent_;
        Real xiRightLimit_;
        std::complex<Real> i_;

      public:
        Integrand(Real t,
                  Real T,
                  Size kStar,
                  std::vector<Time> t_n,
                  std::vector<Time> tauK,
                  const Carry& carry,
                  Real K,
                  const AnalyticDiscreteGeometricAveragePriceAsianHestonEngine* const parent,
                  Real xiRightLimit)
        : t_(t), T_(T), K_(K), logK_(std::log(K)), kStar_(kStar), t_n_(std::move(t_n)), tauK_(std::move(tauK)),
          carry_(carry), parent_(parent), xiRightLimit_(xiRightLimit), i_(std::complex<Real>(0.0, 1.0))
        {
        }

        Real operator()(Real xi) const
        {
            Real xiDash = (0.5 + 1e-8 + 0.5 * xi) * xiRightLimit_; // Map xi to full range

            std::complex<Real> inner1 = parent_->phiOnCarry(1.0 + xiDash * i_, 0, t_, T_, kStar_, t_n_, tauK_, carry_);
            std::complex<Real> inner2 = -K_ * parent_->phiOnCarry(xiDash * i_, 0, t_, T_, kStar_, t_n_, tauK_, carry_);

            return 0.5 * xiRightLimit_ * std::real((inner1 + inner2) * std::exp(-xiDash * logK_ * i_) / (xiDash * i_));
        }
    };


    AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::AnalyticDiscreteGeometricAveragePriceAsianHestonEngine(
        ext::shared_ptr<HestonProcess> process, Real xiRightLimit)
    : process_(std::move(process)), xiRightLimit_(xiRightLimit), integrator_(128)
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

    std::complex<Real> AnalyticDiscreteGeometricAveragePriceAsianHestonEngine::F_tilde(const std::complex<Real>& z1,
                                                                                       const std::complex<Real>& z2,
                                                                                       Time tau) const
    {
        std::complex<Real> temp = std::sqrt(kappa_ * kappa_ - 2.0 * z1 * sigma_ * sigma_);
        return 0.5 * temp * sinh(0.5 * tau * temp) + 0.5 * (kappa_ - z2 * sigma_ * sigma_) * cosh(0.5 * tau * temp);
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
        // log takes the branch of the principal log of F.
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
            // The branch is the principal log of F as written: m turns of 2 pi between it and x + log(1 + q). Where
            // that F has overflowed, its log's angle no longer follows F's, so m isn't known and no value is returned.
            const std::complex<Real> f = F(z_k, omega_tilde_k, dTau);
            if (!std::isfinite(f.real()) || !std::isfinite(f.imag()))
                return {std::numeric_limits<Real>::quiet_NaN(), std::numeric_limits<Real>::quiet_NaN()};
            const Real m = std::round((std::log(f).imag() - x.imag() - l1.imag()) / (2.0 * M_PI));
            sum34 += zPart - 2.0 * kappa_ * theta_ * (l1 + std::complex<Real>(0.0, 2.0 * M_PI * m)) / (sigma_ * sigma_);
        }

        return std::exp(aTerm + omegaTerm + sum34);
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

        Size kStar = pastFixings;

        // Need the log of some discount factors to calculate the r-adjusted a factor (Eq 16)
        const Carry carry = carryTo(startTime, expiryTime, fixingTimes);

        // To account for seasoning, we need to calculate an 'adjusted' strike (Eq 6)
        Real prefactor = std::exp(runningLog / fixingTimes.size());
        Real adjustedStrike = strike / prefactor;

        // Calculate the two terms in eq (23) - Phi(1,0) is real (asian forward) but need to type convert
        Real term1 = 0.5 * (std::real(phiOnCarry(1, 0, startTime, expiryTime, kStar, fixingTimes, tauK, carry)) -
                            adjustedStrike);

        Integrand integrand(startTime, expiryTime, kStar, fixingTimes, tauK, carry, adjustedStrike, this,
                            xiRightLimit_);
        Real term2 = integrator_(integrand) / M_PI;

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
        results_.additionalResults["xiRightLimit"] = xiRightLimit_;
        results_.additionalResults["fixingTimes"] = fixingTimes;
        results_.additionalResults["tauK"] = tauK;
        results_.additionalResults["adjustedStrike"] = adjustedStrike;
        results_.additionalResults["prefactor"] = prefactor;
        results_.additionalResults["kStar"] = kStar;
    }
}
