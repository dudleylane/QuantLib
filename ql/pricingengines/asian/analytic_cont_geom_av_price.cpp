/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003, 2004 Ferdinando Ametrano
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
#include <ql/pricingengines/asian/analytic_cont_geom_av_price.hpp>
#include <ql/pricingengines/blackcalculator.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <ql/processes/blackscholesprocess.hpp>
#include <utility>

namespace QuantLib
{

    AnalyticContinuousGeometricAveragePriceAsianEngine::AnalyticContinuousGeometricAveragePriceAsianEngine(
        ext::shared_ptr<GeneralizedBlackScholesProcess> process)
    : process_(std::move(process))
    {
        registerWith(process_);
    }

    void AnalyticContinuousGeometricAveragePriceAsianEngine::calculate() const
    {
        QL_REQUIRE(arguments_.averageType == Average::Geometric, "not a geometric average option");
        QL_REQUIRE(arguments_.exercise->type() == Exercise::European, "not an European Option");

        // Check if this is a seasoned option
        if (arguments_.startDate != Date())
        {
            QL_FAIL("seasoned continuous geometric Asian options not yet supported - "
                    "requires adjustment of forward price and variance based on "
                    "accumulated geometric average. This feature needs mathematical "
                    "review and implementation.");
        }

        Date exercise = arguments_.exercise->lastDate();

        ext::shared_ptr<PlainVanillaPayoff> payoff = ext::dynamic_pointer_cast<PlainVanillaPayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-plain payoff given");

        // Each structure is read to the exercise from its own reference date, with none of it before (#518): t_q and
        // t_v are the dividend curve's and the volatility's own times of the exercise, and the volatility is the one
        // over t_v.
        const Handle<YieldTermStructure>& dividends = process_->dividendYield();
        const Handle<BlackVolTermStructure>& vol = process_->blackVolatility();
        const Date& riskFreeReference = process_->riskFreeRate()->referenceDate();
        const Time t_q = detail::ownTime(**dividends, exercise);
        const Time t_v = detail::ownTime(**vol, exercise);
        Volatility volatility = detail::blackVolOnClock(vol, exercise, payoff->strike(), t_v);
        Real variance = detail::blackVarianceOnClock(vol, exercise, payoff->strike());
        DiscountFactor riskFreeDiscount = process_->riskFreeRate()->discount(exercise);

        DayCounter rfdc = process_->riskFreeRate()->dayCounter();
        DayCounter divdc = dividends->dayCounter();

        // The three rates per year of s_q, the dividend curve's day counter's time of the span from the risk-free
        // curve's reference date, as the dividend yield is (#519): s_q is t_q where the dividend curve starts with the
        // risk-free curve.
        const Time s_q = divdc.yearFraction(riskFreeReference, exercise);
        const Time t_r = rfdc.yearFraction(riskFreeReference, exercise);
        const Real perDividendYearOfRate = detail::perYearOf(t_r, s_q);
        const Real perDividendYearOfVariance = detail::perYearOf(t_v, s_q);
        Spread dividendYield =
            0.5 * (process_->riskFreeRate()->zeroRate(exercise, rfdc, Continuous, NoFrequency).rate() *
                       perDividendYearOfRate +
                   detail::zeroRateOnClock(dividends, exercise, s_q) +
                   volatility * volatility * perDividendYearOfVariance / 6.0);

        DiscountFactor dividendDiscount = std::exp(-dividendYield * s_q);

        Real spot = process_->stateVariable()->value();
        QL_REQUIRE(spot > 0.0, "negative or null underlying");
        Real forward = spot * dividendDiscount / riskFreeDiscount;

        BlackCalculator black(payoff, forward, std::sqrt(variance / 3.0), riskFreeDiscount);

        results_.value = black.value();
        results_.delta = black.delta(spot);
        results_.gamma = black.gamma(spot);

        results_.dividendRho = black.dividendRho(t_q) / 2.0;

        results_.rho = black.rho(t_r) + 0.5 * black.dividendRho(s_q) * perDividendYearOfRate;

        results_.vega =
            black.vega(t_v) / std::sqrt(3.0) + black.dividendRho(s_q) * volatility * perDividendYearOfVariance / 6.0;
        try
        {
            results_.theta = black.theta(spot, t_v);
        }
        catch (Error&)
        {
            results_.theta = Null<Real>();
        }
    }

}
