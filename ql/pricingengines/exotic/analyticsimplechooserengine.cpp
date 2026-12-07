/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2010 Master IMAFA - Polytech'Nice Sophia - Université de Nice Sophia Antipolis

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
#include <ql/instruments/payoffs.hpp>
#include <ql/pricingengines/blackcalculator.hpp>
#include <ql/pricingengines/exotic/analyticsimplechooserengine.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <utility>

namespace QuantLib
{

    AnalyticSimpleChooserEngine::AnalyticSimpleChooserEngine(ext::shared_ptr<GeneralizedBlackScholesProcess> process)
    : process_(std::move(process))
    {
        registerWith(process_);
    }

    void AnalyticSimpleChooserEngine::calculate() const
    {
        const Date today = Settings::instance().evaluationDate();
        const Real spot = process_->stateVariable()->value();
        auto payoff = ext::dynamic_pointer_cast<StrikedTypePayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-plain payoff given");
        const Real strike = payoff->strike();
        const Date& maturity = arguments_.exercise->lastDate();
        const Date& choosingDate = arguments_.choosingDate;

        QL_REQUIRE(spot > 0.0, "negative or null spot value");
        QL_REQUIRE(strike > 0.0, "negative or null strike value");
        QL_REQUIRE(choosingDate > today, "choosing date earlier than or equal to evaluation date");

        // On the choosing date the holder takes the better of the call and the put, which by put-call parity is the
        // call plus max(0, K D_r(t, T) - S(t) D_q(t, T)): so the option is the call to the expiry plus D_q(t, T) times
        // a put to the choosing date struck at K' = K D_r(t, T) / D_q(t, T), whatever the volatility.  That put's
        // forward over K' is the expiry's forward F over K, so it is Black's put on F, struck at K and discounted to
        // the expiry, with the variance to the choosing date, read at K'.  The engine had taken the expiry's
        // volatility over both spans (#554), and timed the option from the evaluation date (#556).  The curves and the
        // volatility are read by date, each from its own reference date as AnalyticEuropeanEngine reads them, and hold
        // no rate or variance before it (#518).
        const Handle<YieldTermStructure>& riskFree = process_->riskFreeRate();
        const Handle<YieldTermStructure>& dividends = process_->dividendYield();
        const Handle<BlackVolTermStructure>& vol = process_->blackVolatility();
        const DiscountFactor riskFreeDiscount = riskFree->discount(maturity);
        const DiscountFactor dividendDiscount = detail::discountOnClock(dividends, maturity);
        const Real forward = spot * dividendDiscount / riskFreeDiscount;
        const Real putStrike = strike * (riskFreeDiscount / detail::discountOnClock(riskFree, choosingDate)) /
                               (dividendDiscount / detail::discountOnClock(dividends, choosingDate));
        const Real variance = detail::blackVarianceOnClock(vol, maturity, strike);
        const Real choosingVariance = detail::blackVarianceOnClock(vol, choosingDate, putStrike);

        results_.value =
            BlackCalculator(Option::Call, strike, forward, std::sqrt(variance), riskFreeDiscount).value() +
            BlackCalculator(Option::Put, strike, forward, std::sqrt(choosingVariance), riskFreeDiscount).value();
    }
}
