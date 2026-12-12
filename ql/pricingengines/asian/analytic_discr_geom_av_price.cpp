/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003, 2004 Ferdinando Ametrano
 Copyright (C) 2005 Gary Kennedy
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
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/pricingengines/asian/analytic_discr_geom_av_price.hpp>
#include <ql/pricingengines/blackcalculator.hpp>
#include <ql/pricingengines/greeks.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <numeric>
#include <utility>

namespace QuantLib
{

    AnalyticDiscreteGeometricAveragePriceAsianEngine::AnalyticDiscreteGeometricAveragePriceAsianEngine(
        ext::shared_ptr<GeneralizedBlackScholesProcess> process)
    : process_(std::move(process))
    {
        registerWith(process_);
    }

    void AnalyticDiscreteGeometricAveragePriceAsianEngine::calculate() const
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
            runningLog = 1.0;
            pastFixings = 0;
        }

        ext::shared_ptr<PlainVanillaPayoff> payoff = ext::dynamic_pointer_cast<PlainVanillaPayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-plain payoff given");

        // The option's clock starts where the structures start: a fixing from there on is still to come, and what a
        // dividend curve or a volatility that starts before the risk-free curve runs before it is counted where it
        // runs, with no risk-free rate before the risk-free curve's reference date (#557).
        const Date referenceDate = detail::clockStart(*process_);
        DayCounter voldc = process_->blackVolatility()->dayCounter();
        std::vector<Time> fixingTimes;
        Size i;
        for (i = 0; i < arguments_.fixingDates.size(); i++)
        {
            if (arguments_.fixingDates[i] >= referenceDate)
            {
                Time t = voldc.yearFraction(referenceDate, arguments_.fixingDates[i]);
                fixingTimes.push_back(t);
            }
        }

        Size remainingFixings = fixingTimes.size();
        Size numberOfFixings = pastFixings + remainingFixings;
        Real N = static_cast<Real>(numberOfFixings);

        Real pastWeight = pastFixings / N;
        Real futureWeight = 1.0 - pastWeight;

        Time timeSum = std::accumulate(fixingTimes.begin(), fixingTimes.end(), Real(0.0));

        // The fixing times are the volatility's day counter's from the clock's start, so the volatility and the rates
        // go per year of that clock, each read to the expiry from its own reference date, with none of it before
        // (#518), and the fixing times onto each curve's clock for its sensitivity (#519).
        Date exDate = arguments_.exercise->lastDate();
        const Time volatilityTime = voldc.yearFraction(referenceDate, exDate);
        const Handle<BlackVolTermStructure>& vol = process_->blackVolatility();
        Volatility vola = detail::blackVolOnClock(vol, exDate, payoff->strike(), volatilityTime);
        Real temp = 0.0;
        for (i = pastFixings + 1; i < numberOfFixings; i++)
            temp += fixingTimes[i - pastFixings - 1] * (N - i);
        Real variance = vola * vola / N / N * (timeSum + 2.0 * temp);
        Real dsigG_dsig = std::sqrt((timeSum + 2.0 * temp)) / N;
        Real sigG = vola * dsigG_dsig;
        Real dmuG_dsig = -(vola * timeSum) / N;

        // the risk-free curve's own time of the expiry, over which its rate runs
        const Handle<YieldTermStructure>& riskFree = process_->riskFreeRate();
        const Time tRho = detail::ownTime(**riskFree, exDate);
        const Real riskFreePerVolatilityYear = detail::perYearOf(tRho, volatilityTime);
        // the dividend curve's own time of the expiry, over which its rate runs
        const Handle<YieldTermStructure>& dividends = process_->dividendYield();
        const Time tDiv = detail::ownTime(**dividends, exDate);
        const Real dividendPerVolatilityYear = detail::perYearOf(tDiv, volatilityTime);
        Rate dividendRate = detail::zeroRateOnClock(dividends, exDate, volatilityTime);
        Rate riskFreeRate = detail::zeroRateOnClock(riskFree, exDate, volatilityTime);
        Rate nu = riskFreeRate - dividendRate - 0.5 * vola * vola;

        Real s = process_->stateVariable()->value();
        QL_REQUIRE(s > 0.0, "positive underlying value required");

        Size M = (pastFixings == 0 ? 1 : pastFixings);
        Real muG = pastWeight * runningLog / M + futureWeight * std::log(s) + nu * timeSum / N;
        Real forwardPrice = std::exp(muG + variance / 2.0);

        DiscountFactor riskFreeDiscount = detail::riskFreeDiscountOnClock(*process_, exDate);

        BlackCalculator black(payoff, forwardPrice, std::sqrt(variance), riskFreeDiscount);

        results_.value = black.value();
        results_.delta = futureWeight * black.delta(forwardPrice) * forwardPrice / s;
        results_.gamma =
            forwardPrice * futureWeight / (s * s) *
            (black.gamma(forwardPrice) * futureWeight * forwardPrice - pastWeight * black.delta(forwardPrice));

        Real Nx_1, nx_1;
        CumulativeNormalDistribution CND;
        NormalDistribution ND;
        if (sigG > QL_EPSILON)
        {
            Real x_1 = (muG - std::log(payoff->strike()) + variance) / sigG;
            Nx_1 = CND(x_1);
            nx_1 = ND(x_1);
        }
        else
        {
            Nx_1 = (muG > std::log(payoff->strike()) ? 1.0 : 0.0);
            nx_1 = 0.0;
        }
        results_.vega = forwardPrice * riskFreeDiscount * ((dmuG_dsig + sigG * dsigG_dsig) * Nx_1 + nx_1 * dsigG_dsig);

        if (payoff->optionType() == Option::Put)
            results_.vega -= riskFreeDiscount * forwardPrice * (dmuG_dsig + sigG * dsigG_dsig);
        // per unit of the volatility over its own time of the expiry, which vola is per year of the clock's (#518)
        results_.vega *= std::sqrt(detail::perYearOf(detail::ownTime(**vol, exDate), volatilityTime));

        // none where the risk-free curve starts on or after the expiry, as its rate then runs over none of the span
        const Time riskFreeTimeSum = timeSum * riskFreePerVolatilityYear;
        results_.rho = tRho > 0.0 ? black.rho(tRho) * riskFreeTimeSum / (N * tRho) -
                                        (tRho - riskFreeTimeSum / N) * results_.value :
                                    0.0;

        // none where the dividend curve starts on or after the expiry, as its rate then runs over none of the span
        results_.dividendRho =
            tDiv > 0.0 ? black.dividendRho(tDiv) * (timeSum * dividendPerVolatilityYear) / (N * tDiv) : 0.0;

        results_.strikeSensitivity = black.strikeSensitivity();

        // per year of the volatility's day counter, as the fixing times and the rates are (#524)
        results_.theta = blackScholesTheta(process_, results_.value, results_.delta, results_.gamma, exDate);
    }
}
