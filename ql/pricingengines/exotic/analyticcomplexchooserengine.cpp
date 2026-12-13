/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2014 Master IMAFA - Polytech'Nice Sophia - Université de Nice Sophia Antipolis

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

#include <ql/exercise.hpp>
#include <ql/math/distributions/bivariatenormaldistribution.hpp>
#include <ql/pricingengines/exotic/analyticcomplexchooserengine.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <algorithm>
#include <utility>

using std::pow;
using std::log;
using std::exp;
using std::sqrt;

namespace QuantLib
{

    AnalyticComplexChooserEngine::AnalyticComplexChooserEngine(ext::shared_ptr<GeneralizedBlackScholesProcess> process)
    : process_(std::move(process))
    {
        registerWith(process_);
    }

    void AnalyticComplexChooserEngine::calculate() const
    {
        Real S = process_->x0();
        Real Xc = arguments_.strikeCall;
        Real Xp = arguments_.strikePut;
        const Date choosing = arguments_.choosingDate;
        const Date callExpiry = arguments_.exerciseCall->lastDate();
        const Date putExpiry = arguments_.exercisePut->lastDate();

        Real varianceT = variance(choosing);
        Real varianceTc = variance(callExpiry);
        Real varianceTp = variance(putExpiry);

        const auto forward = [&](const Date& d) { return S * dividendDiscount(d) / riskFreeDiscount(d); };

        // With no variance to speak of before the choosing date, the spot there is known, and so is the choice.
        if (varianceT < QL_EPSILON * QL_EPSILON)
        {
            results_.value =
                riskFreeDiscount(choosing) * std::max(bsCalculator(forward(choosing), Option::Call).value(),
                                                      bsCalculator(forward(choosing), Option::Put).value());
            return;
        }

        Real i = criticalValue();

        Real sT = sqrt(varianceT);
        Real d1 = log(forward(choosing) / i) / sT + sT / 2;
        Real d2 = d1 - sT;

        Real sc = sqrt(varianceTc);
        Real y1 = log(forward(callExpiry) / Xc) / sc + sc / 2;

        Real sp = sqrt(varianceTp);
        Real y2 = log(forward(putExpiry) / Xp) / sp + sp / 2;

        // In variance rather than in time, since the one needn't grow in proportion to the other.
        Real rho1 = sqrt(varianceT / varianceTc);
        Real rho2 = sqrt(varianceT / varianceTp);

        Real ComplexChooser =
            S * dividendDiscount(callExpiry) * BivariateCumulativeNormalDistributionWe04DP(rho1)(d1, y1) -
            Xc * riskFreeDiscount(callExpiry) * BivariateCumulativeNormalDistributionWe04DP(rho1)(d2, y1 - sc);
        ComplexChooser -= S * dividendDiscount(putExpiry) * BivariateCumulativeNormalDistributionWe04DP(rho2)(-d1, -y2);
        ComplexChooser +=
            Xp * riskFreeDiscount(putExpiry) * BivariateCumulativeNormalDistributionWe04DP(rho2)(-d2, -y2 + sp);

        results_.value = ComplexChooser;
    }

    BlackScholesCalculator AnalyticComplexChooserEngine::bsCalculator(Real spot, Option::Type optionType) const
    {
        const Date choosing = arguments_.choosingDate;
        const Date expiry =
            optionType == Option::Call ? arguments_.exerciseCall->lastDate() : arguments_.exercisePut->lastDate();

        // What's left after the choosing date, forward from there.
        return {ext::make_shared<PlainVanillaPayoff>(optionType, strike(optionType)), spot,
                dividendDiscount(expiry) / dividendDiscount(choosing), std::sqrt(variance(expiry) - variance(choosing)),
                riskFreeDiscount(expiry) / riskFreeDiscount(choosing)};
    }

    Real AnalyticComplexChooserEngine::criticalValue() const
    {
        Real Sv = process_->x0();

        BlackScholesCalculator bs = bsCalculator(Sv, Option::Call);
        Real ci = bs.value();
        Real dc = bs.delta();

        bs = bsCalculator(Sv, Option::Put);
        Real Pi = bs.value();
        Real dp = bs.delta();

        Real yi = ci - Pi;
        Real di = dc - dp;
        // Relative to the strikes, since the rounding of a value that size can exceed anything less.
        Real epsilon = 1.0e-12 * (strike(Option::Call) + strike(Option::Put));

        // Newton-Raphson process
        while (std::fabs(yi) > epsilon)
        {
            Sv = Sv - yi / di;

            bs = bsCalculator(Sv, Option::Call);
            ci = bs.value();
            dc = bs.delta();

            bs = bsCalculator(Sv, Option::Put);
            Pi = bs.value();
            dp = bs.delta();

            yi = ci - Pi;
            di = dc - dp;
        }
        return Sv;
    }


    Real AnalyticComplexChooserEngine::strike(Option::Type optionType) const
    {
        if (optionType == Option::Call)
            return arguments_.strikeCall;
        else
            return arguments_.strikePut;
    }

    // The volatility and the dividend curve are read where their own day counters put each date (#468), each from its
    // own reference date, with none of it before it starts (#518).
    Real AnalyticComplexChooserEngine::variance(const Date& d) const
    {
        return detail::blackVarianceOnClock(process_->blackVolatility(), d, arguments_.strikeCall);
    }

    DiscountFactor AnalyticComplexChooserEngine::dividendDiscount(const Date& d) const
    {
        return detail::discountOnClock(process_->dividendYield(), d);
    }

    // the risk-free curve from its reference date, with no rate before it starts, and a date before every structure
    // starts refused (#616)
    DiscountFactor AnalyticComplexChooserEngine::riskFreeDiscount(const Date& d) const
    {
        return detail::riskFreeDiscountOnClock(*process_, d);
    }

}
