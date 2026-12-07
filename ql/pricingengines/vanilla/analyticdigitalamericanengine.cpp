/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003 Neil Firth
 Copyright (C) 2004 Ferdinando Ametrano
 Copyright (C) 2007 StatPro Italia srl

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
#include <ql/pricingengines/americanpayoffatexpiry.hpp>
#include <ql/pricingengines/americanpayoffathit.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <ql/pricingengines/vanilla/analyticdigitalamericanengine.hpp>
#include <utility>

namespace QuantLib
{

    AnalyticDigitalAmericanEngine::AnalyticDigitalAmericanEngine(
        ext::shared_ptr<GeneralizedBlackScholesProcess> process)
    : process_(std::move(process))
    {
        registerWith(process_);
    }

    void AnalyticDigitalAmericanEngine::calculate() const
    {

        ext::shared_ptr<AmericanExercise> ex = ext::dynamic_pointer_cast<AmericanExercise>(arguments_.exercise);
        QL_REQUIRE(ex, "non-American exercise given");
        QL_REQUIRE(ex->dates()[0] <= process_->blackVolatility()->referenceDate(),
                   "American option with window exercise not handled yet");

        ext::shared_ptr<StrikedTypePayoff> payoff = ext::dynamic_pointer_cast<StrikedTypePayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-striked payoff given");

        Real spot = process_->stateVariable()->value();
        QL_REQUIRE(spot > 0.0, "negative or null underlying given");

        // the volatility and the dividend curve from their own reference dates, none of either before it starts (#555)
        Real variance = detail::blackVarianceOnClock(process_->blackVolatility(), ex->lastDate(), payoff->strike());
        Rate dividendDiscount = detail::discountOnClock(process_->dividendYield(), ex->lastDate());
        Rate riskFreeDiscount = process_->riskFreeRate()->discount(ex->lastDate());

        if (ex->payoffAtExpiry())
        {
            AmericanPayoffAtExpiry pricer(spot, riskFreeDiscount, dividendDiscount, variance, payoff, knock_in());
            results_.value = pricer.value();
        }
        else
        {
            AmericanPayoffAtHit pricer(spot, riskFreeDiscount, dividendDiscount, variance, payoff);
            results_.value = pricer.value();
            // With no variance the value has a step where the forward meets the
            // strike, and the Greeks divide by the standard deviation.
            if (variance >= QL_EPSILON)
            {
                results_.delta = pricer.delta();
                results_.gamma = pricer.gamma();

                DayCounter rfdc = process_->riskFreeRate()->dayCounter();
                Time t = rfdc.yearFraction(process_->riskFreeRate()->referenceDate(), arguments_.exercise->lastDate());
                results_.rho = pricer.rho(t);
            }
        }
    }

}
