/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2013, 2015 Peter Caspers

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

#include <ql/mathconstants.hpp>
#include <ql/termstructures/volatility/kahalesmilesection.hpp>
#include <algorithm>

using std::sqrt;

namespace QuantLib
{

    namespace
    {

        Real kahaleNormal(Real x)
        {
            return 0.5 * std::erfc(-x * M_SQRT_2);
        }

        // f N(-d1) for the d2 at the strike k.  f = k exp(s d2 + s^2 / 2) overflows where s is large; there it's
        // k n(d2) N(-d1) / n(d1), as f n(d1) = k n(d2), with Laplace's continued fraction for n(d1) / N(-d1).
        Real kahaleMomentBeyond(Real k, Real d2, Real s)
        {
            const Real d1 = d2 + s;
            if (d1 < 20.0)
                return k * std::exp(s * (d2 + 0.5 * s)) * kahaleNormal(-d1);
            Real x = d1;
            for (Size i = 20; i > 0; --i)
                x = d1 + i / x;
            return k * M_SQRT_2 * M_1_SQRTPI * std::exp(-0.5 * d2 * d2) / x;
        }

        // What the price at k has over the tangent at k0 on one of Kahale's functions: k times the mass of its
        // lognormal density between the two strikes, less the mass's first moment.
        Real kahaleGain(Real k0, Real k, Real d20, Real s)
        {
            const Real d2 = d20 - std::log(k / k0) / s;
            const Real mass = d2 > 0.0 ? kahaleNormal(-d2) - kahaleNormal(-d20) : kahaleNormal(d20) - kahaleNormal(d2);
            const Real moment = d2 + s > 0.0 ?
                                    kahaleMomentBeyond(k, d2, s) - kahaleMomentBeyond(k0, d20, s) :
                                    k0 * std::exp(s * (d20 + 0.5 * s)) * (kahaleNormal(d20 + s) - kahaleNormal(d2 + s));
            return k * mass - moment;
        }

        // The function between two strikes whose slope rises by a given amount, the density's mass there.  There is
        // one for each place of the mass's mean between the strikes, so for each share of the rise, times the
        // interval, that the price gains over its tangent.  x goes through them from -1, all the mass at k0, to 1, all
        // of it at k1, by way of the smaller of the density's tails outside the interval.
        struct KahaleSearch
        {
            KahaleSearch(Real k0, Real k1, Real mass, Real share)
            : k0_(k0), k1_(k1), mass_(mass), share_(share), middle_(quantile(0.5 * (1.0 - mass)))
            {
            }

            static Real quantile(Real p) { return boost::math::quantile(boost::math::normal_distribution<Real>(), p); }

            Real operator()(Real x) const
            {
                if (std::fabs(x) >= 1.0)
                {
                    s_ = 0.0;
                    return (x < 0.0 ? 1.0 : 0.0) - share_;
                }
                const Real lower = middle_ + 1.0 - 1.0 / (1.0 - std::fabs(x));
                const Real upper = quantile(mass_ + kahaleNormal(lower));
                const Real width = std::log(k1_ / k0_);
                s_ = width / (upper - lower);
                d20_ = x < 0.0 ? upper : -lower;
                // where s is this large the density goes as 1 / strike
                if (!(upper - lower > 1.0e-6))
                    return k1_ / (k1_ - k0_) - 1.0 / width - share_;
                return kahaleGain(k0_, k1_, d20_, s_) / (mass_ * (k1_ - k0_)) - share_;
            }

            Real k0_, k1_, mass_, share_, middle_;
            mutable Real d20_ = 0.0, s_ = 0.0;
        };

    }

    Real KahaleSmileSection::cFunction::operator()(Real k) const
    {
        if (interpolated_)
            return c0_ + c0p_ * (k - k0_) + kahaleGain(k0_, k, d20_, s_);
        if (exponential_)
            return c0_ * std::exp(-a_ * (k - k0_));
        if (s_ < QL_EPSILON)
            return std::max(f_ - k, 0.0) + a_ * k + b_;
        boost::math::normal_distribution<Real> normal;
        Real d1 = std::log(f_ / k) / s_ + s_ / 2.0;
        Real d2 = d1 - s_;
        return f_ * boost::math::cdf(normal, d1) - k * boost::math::cdf(normal, d2) + a_ * k + b_;
    }

    KahaleSmileSection::KahaleSmileSection(const ext::shared_ptr<SmileSection>& source,
                                           const Real atm,
                                           const bool interpolate,
                                           const bool exponentialExtrapolation,
                                           const bool deleteArbitragePoints,
                                           const std::vector<Real>& moneynessGrid,
                                           const Real gap,
                                           const int forcedLeftIndex,
                                           const int forcedRightIndex)
    : SmileSection(*source), source_(source), moneynessGrid_(moneynessGrid), gap_(gap), interpolate_(interpolate),
      exponentialExtrapolation_(exponentialExtrapolation), forcedLeftIndex_(forcedLeftIndex),
      forcedRightIndex_(forcedRightIndex)
    {

        // only shifted lognormal smile sections are supported

        QL_REQUIRE(source->volatilityType() == ShiftedLognormal,
                   "KahaleSmileSection only supports shifted lognormal source sections");

        ssutils_ = ext::make_shared<SmileSectionUtils>(*source, moneynessGrid, atm, deleteArbitragePoints);

        moneynessGrid_ = ssutils_->moneyGrid();
        k_ = ssutils_->strikeGrid();
        c_ = ssutils_->callPrices();
        f_ = ssutils_->atmLevel();

        // for shifted smile sections we shift the forward and the strikes
        // and do as if we were in a lognormal setting

        for (Real& i : k_)
        {
            i += source_->shift();
        }

        f_ += source_->shift();

        compute();
    }

    void KahaleSmileSection::compute()
    {

        std::pair<Size, Size> afIdx = ssutils_->arbitragefreeIndices();
        leftIndex_ = afIdx.first;
        rightIndex_ = afIdx.second;

        cFunctions_ = std::vector<ext::shared_ptr<cFunction>>(rightIndex_ - leftIndex_ + 2);

        // extrapolation in the leftmost interval

        Brent brent;
        bool success;
        Real secl = 0.0;

        do
        {
            success = true;
            try
            {
                Real k1 = k_[leftIndex_];
                Real c1 = c_[leftIndex_];
                Real c0 = c_[0];
                secl = (c_[leftIndex_] - c_[0]) / (k_[leftIndex_] - k_[0]);
                Real sec = (c_[leftIndex_ + 1] - c_[leftIndex_]) / (k_[leftIndex_ + 1] - k_[leftIndex_]);
                Real c1p;
                if (interpolate_)
                    c1p = (secl + sec) / 2;
                else
                {
                    c1p = -source_->digitalOptionPrice(k1 - source_->shift() + gap_ / 2.0, Option::Call, 1.0, gap_);
                    QL_REQUIRE(secl < c1p && c1p <= 0.0, "dummy");
                    // can not extrapolate so throw exception which is caught
                    // below
                }
                sHelper1 sh1(k1, c0, c1, c1p);
                Real s = brent.solve(sh1, QL_KAHALE_ACC, 0.20, 0.00,
                                     QL_KAHALE_SMAX); // numerical parameters
                                                      // hardcoded here
                sh1(s);
                ext::shared_ptr<cFunction> cFct1(new cFunction(sh1.f_, s, 0.0, sh1.b_));
                // Every interval's until it has its own, as the check below
                // may ask for a strike above k1.
                std::fill(cFunctions_.begin(), cFunctions_.end(), cFct1);
                // sanity check - in rare cases we can get digitials
                // which are not monotonic or greater than 1.0
                // due to numerical effects. Move to the next index in
                // these cases.
                // The strike is halfway up to k1, which has the shift in it.
                Real dig = digitalOptionPrice(k1 / 2.0 - source_->shift(), Option::Call, 1.0, gap_);
                QL_REQUIRE(dig >= -c1p && dig <= 1.0, "dummy");
                if (static_cast<int>(leftIndex_) < forcedLeftIndex_)
                {
                    leftIndex_++;
                    success = false;
                }
            }
            catch (...)
            {
                leftIndex_++;
                success = false;
            }
        } while (!success && leftIndex_ < rightIndex_);

        QL_REQUIRE(leftIndex_ < rightIndex_,
                   "can not extrapolate to left, right index of af region reached (" << rightIndex_ << ")");

        // interpolation

        Real cp0 = 0.0, cp1 = 0.0;

        if (interpolate_)
        {

            for (Size i = leftIndex_; i < rightIndex_; i++)
            {
                Real k0 = k_[i];
                Real k1 = k_[i + 1];
                Real c0 = c_[i];
                Real sec = (c_[i + 1] - c_[i]) / (k_[i + 1] - k_[i]);
                if (i == leftIndex_)
                    cp0 = leftIndex_ > 0 ? (secl + sec) / 2.0 : sec;
                Real secr;
                if (i == rightIndex_ - 1)
                    secr = 0.0;
                else
                    secr = (c_[i + 2] - c_[i + 1]) / (k_[i + 2] - k_[i + 1]);
                cp1 = (sec + secr) / 2.0;
                // The points are free of arbitrage, so the slopes rise and
                // there is a function between them.  Where the rise is
                // rounding alone, or all in one of the points, it's straight.
                Real d20 = 0.0, s = 0.0;
                if (cp0 < sec && sec < cp1)
                {
                    const KahaleSearch search(k0, k1, cp1 - cp0, (sec - cp0) / (cp1 - cp0));
                    search(brent.solve(search, QL_KAHALE_ACC, 0.0, -1.0, 1.0));
                    d20 = search.d20_;
                    s = search.s_;
                }
                cFunctions_[leftIndex_ > 0 ? i - leftIndex_ + 1 : 0] =
                    s > 0.0 ? ext::make_shared<cFunction>(k0, c0, cp0, d20, s) :
                              ext::make_shared<cFunction>(k0, 0.0, sec, c0 - sec * k0);
                cp0 = cp1;
            }
        }

        // extrapolation of right wing

        do
        {
            success = true;
            try
            {
                Real k0 = k_[rightIndex_];
                Real c0 = c_[rightIndex_];
                Real cp0;
                if (interpolate_)
                    cp0 = 0.5 * (c_[rightIndex_] - c_[rightIndex_ - 1]) / (k_[rightIndex_] - k_[rightIndex_ - 1]);
                else
                {
                    cp0 = -source_->digitalOptionPrice(k0 - shift() - gap_ / 2.0, Option::Call, 1.0, gap_);
                }
                ext::shared_ptr<cFunction> cFct;
                if (exponentialExtrapolation_)
                {
                    const Real a = -cp0 / c0;
                    QL_REQUIRE(c0 > 0.0 && a > 0.0 && a <= QL_MAX_REAL, "dummy"); // this is caught below
                    cFct = ext::make_shared<cFunction>(k0, c0, a);
                }
                else
                {
                    sHelper sh(k0, c0, cp0);
                    Real s;
                    s = brent.solve(sh, QL_KAHALE_ACC, 0.20, 0.0,
                                    QL_KAHALE_SMAX); // numerical parameters
                                                     // hardcoded here
                    sh(s);
                    cFct = ext::make_shared<cFunction>(sh.f_, s, 0.0, 0.0);
                }
                cFunctions_[rightIndex_ - leftIndex_ + 1] = cFct;
            }
            catch (...)
            {
                rightIndex_--;
                success = false;
            }
            if (static_cast<int>(rightIndex_) > forcedRightIndex_)
            {
                rightIndex_--;
                success = false;
            }
        } while (!success && rightIndex_ > leftIndex_);

        QL_REQUIRE(leftIndex_ < rightIndex_,
                   "can not extrapolate to right, left index of af region reached (" << leftIndex_ << ")");
    }

    Real KahaleSmileSection::optionPrice(Rate strike, Option::Type type, Real discount) const
    {
        // option prices are directly available, so implement this function
        // rather than use smileSection
        // standard implementation
        Real shifted_strike = std::max(strike + shift(), QL_KAHALE_EPS);
        int i = index(shifted_strike);
        if (interpolate_ || (i == 0 || i == (int)(rightIndex_ - leftIndex_ + 1)))
            return discount * (type == Option::Call ? (*cFunctions_[i])(shifted_strike) :
                                                      (*cFunctions_[i])(shifted_strike) + shifted_strike - f_);
        else
            return source_->optionPrice(strike, type, discount);
    }

    Real KahaleSmileSection::volatilityImpl(Rate strike) const
    {
        Real shifted_strike = std::max(strike + shift(), QL_KAHALE_EPS);
        int i = index(shifted_strike);
        if (!interpolate_ && !(i == 0 || i == (int)(rightIndex_ - leftIndex_ + 1)))
            return source_->volatility(strike);
        Real c = (*cFunctions_[i])(shifted_strike);
        Real vol = 0.0;
        try
        {
            Option::Type type = shifted_strike >= f_ ? Option::Call : Option::Put;
            vol =
                blackFormulaImpliedStdDev(type, shifted_strike, f_, type == Option::Put ? shifted_strike - f_ + c : c) /
                sqrt(exerciseTime());
        }
        catch (...)
        {
        }
        return vol;
    }

    Size KahaleSmileSection::index(Rate strike) const
    {
        int i = static_cast<int>(std::upper_bound(k_.begin(), k_.end(), strike) - k_.begin()) -
                static_cast<int>(leftIndex_);
        return std::max(std::min(i, static_cast<int>(rightIndex_ - leftIndex_ + 1)), 0);
    }
}
