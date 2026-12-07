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
#include <ql/math/distributions/normaldistribution.hpp>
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
        Date today = Settings::instance().evaluationDate();
        DayCounter rfdc = process_->riskFreeRate()->dayCounter();
        Real spot = process_->stateVariable()->value();
        auto payoff = ext::dynamic_pointer_cast<StrikedTypePayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-plain payoff given");
        Real strike = payoff->strike();
        Date maturity = arguments_.exercise->lastDate();
        Real timeToMaturity = rfdc.yearFraction(today, maturity);
        Real timeToChoosing = rfdc.yearFraction(today, arguments_.choosingDate);
        // The volatility and the dividend yield per year of the times' day counter, the risk-free curve's, so that
        // curves and a volatility that count days otherwise are priced rather than refused; the volatility to the
        // choosing date per year of that span, which is the same where the day counters are proportional (#519).
        // Each structure's own time of a span from today starts at its reference date where that is later, since none
        // of it has run before (#518).
        const Handle<BlackVolTermStructure>& vol = process_->blackVolatility();
        const Handle<YieldTermStructure>& dividends = process_->dividendYield();
        const Volatility flatVolatility = vol->blackVol(detail::ownTime(**vol, maturity), strike);
        Volatility volatility =
            flatVolatility * std::sqrt(detail::perYearOf(detail::ownTime(**vol, today, maturity), timeToMaturity));
        Volatility choosingVolatility =
            flatVolatility *
            std::sqrt(detail::perYearOf(detail::ownTime(**vol, today, arguments_.choosingDate), timeToChoosing));
        Rate dividendRate =
            dividends->zeroRate(detail::ownTime(**dividends, maturity), Continuous, NoFrequency).rate() *
            detail::perYearOf(detail::ownTime(**dividends, today, maturity), timeToMaturity);
        Rate riskFreeRate = process_->riskFreeRate()->zeroRate(maturity, rfdc, Continuous, NoFrequency);

        QL_REQUIRE(spot > 0.0, "negative or null spot value");
        QL_REQUIRE(strike > 0.0, "negative or null strike value");
        QL_REQUIRE(volatility >= 0.0, "negative volatility");
        QL_REQUIRE(timeToChoosing > 0.0, "choosing date earlier than or equal to evaluation date");

        if (volatility == 0.0)
        {
            // At the choosing date the holder takes whichever option is in the money, so the value is D(T) |F(T) - K|
            // (#523).
            results_.value = std::fabs(spot * std::exp(-dividendRate * timeToMaturity) -
                                       strike * std::exp(-riskFreeRate * timeToMaturity));
            return;
        }

        Real d = (std::log(spot / strike) +
                  ((riskFreeRate - dividendRate) + volatility * volatility * 0.5) * timeToMaturity) /
                 (volatility * std::sqrt(timeToMaturity));

        Real y = (std::log(spot / strike) + (riskFreeRate - dividendRate) * timeToMaturity +
                  (choosingVolatility * choosingVolatility * timeToChoosing / 2)) /
                 (choosingVolatility * std::sqrt(timeToChoosing));

        CumulativeNormalDistribution f;

        results_.value =
            spot * std::exp(-dividendRate * timeToMaturity) * f(d) -
            strike * std::exp(-riskFreeRate * timeToMaturity) * f(d - volatility * std::sqrt(timeToMaturity)) -
            spot * std::exp(-dividendRate * timeToMaturity) * f(-y) +
            strike * std::exp(-riskFreeRate * timeToMaturity) * f(-y + choosingVolatility * std::sqrt(timeToChoosing));
    }

}
