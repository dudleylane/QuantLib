/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2004, 2007 StatPro Italia srl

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
#include <ql/pricingengines/blackcalculator.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <ql/pricingengines/vanilla/analyticdividendeuropeanengine.hpp>
#include <utility>

namespace QuantLib
{

    AnalyticDividendEuropeanEngine::AnalyticDividendEuropeanEngine(
        ext::shared_ptr<GeneralizedBlackScholesProcess> process, DividendSchedule dividends)
    : process_(std::move(process)), dividends_(std::move(dividends))
    {
        registerWith(process_);
    }

    void AnalyticDividendEuropeanEngine::calculate() const
    {

        QL_REQUIRE(arguments_.exercise->type() == Exercise::European, "not an European option");

        ext::shared_ptr<StrikedTypePayoff> payoff = ext::dynamic_pointer_cast<StrikedTypePayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-striked payoff given");

        // The dividend curve and the volatility are read from their own reference dates, with none of either before
        // it starts: no dividend yield and no variance to a date before then (#555). The option is timed from the
        // earliest of the structures' reference dates, before which none of them has run, so the spot is the
        // underlying's there and the dividends are those paid from then on; the risk-free curve is read from its own
        // reference date, with no rate before it starts, and a date before every structure starts is refused (#616).
        const Date start = detail::clockStart(*process_);
        Real riskless = 0.0;
        Size i;
        for (i = 0; i < dividends_.size(); i++)
        {
            const Date cashFlowDate = dividends_[i]->date();

            if (cashFlowDate >= start && cashFlowDate <= arguments_.exercise->lastDate())
            {

                riskless += dividends_[i]->amount() * detail::riskFreeDiscountOnClock(*process_, cashFlowDate) /
                            detail::discountOnClock(process_->dividendYield(), cashFlowDate);
            }
        }

        Real spot = process_->stateVariable()->value() - riskless;
        QL_REQUIRE(spot > 0.0, "negative or null underlying after subtracting dividends");

        DiscountFactor dividendDiscount =
            detail::discountOnClock(process_->dividendYield(), arguments_.exercise->lastDate());
        DiscountFactor riskFreeDiscount = detail::riskFreeDiscountOnClock(*process_, arguments_.exercise->lastDate());
        Real forwardPrice = spot * dividendDiscount / riskFreeDiscount;

        Real variance = detail::blackVarianceOnClock(process_->blackVolatility(), arguments_.exercise->lastDate(),
                                                     payoff->strike());

        BlackCalculator black(payoff, forwardPrice, std::sqrt(variance), riskFreeDiscount);

        results_.value = black.value();
        results_.delta = black.delta(spot);
        results_.gamma = black.gamma(spot);

        DayCounter voldc = process_->blackVolatility()->dayCounter();
        Time t = detail::ownTime(**process_->blackVolatility(), arguments_.exercise->lastDate());
        results_.vega = black.vega(t);

        // Theta is per year of the volatility's day counter, as AnalyticEuropeanEngine's is, and so are the rates in
        // its dividends' term; the dividend curve is read where its own day counter puts each dividend (#519), and
        // each curve's rate to it from its own reference date, with none of it before (#518). Both are taken over the
        // span from the clock's start (#616). Rho is to the risk-free curve's rate, which runs from its reference
        // date: a dividend or an exercise before it takes none (#616).
        Real delta_theta = 0.0, delta_rho = 0.0;
        for (i = 0; i < dividends_.size(); i++)
        {
            Date d = dividends_[i]->date();

            if (d >= start && d <= arguments_.exercise->lastDate())
            {
                const Time volatilityTime = voldc.yearFraction(start, d);
                const DiscountFactor riskFreeDiscountToDividend = detail::riskFreeDiscountOnClock(*process_, d);
                delta_theta -= dividends_[i]->amount() *
                               (detail::zeroRateOnClock(process_->riskFreeRate(), d, volatilityTime) -
                                detail::zeroRateOnClock(process_->dividendYield(), d, volatilityTime)) *
                               riskFreeDiscountToDividend / detail::discountOnClock(process_->dividendYield(), d);

                Time t = detail::ownTime(**process_->riskFreeRate(), d);
                delta_rho += dividends_[i]->amount() * t * riskFreeDiscountToDividend /
                             detail::discountOnClock(process_->dividendYield(), d);
            }
        }
        t = detail::ownTime(**process_->riskFreeRate(), arguments_.exercise->lastDate());
        try
        {
            results_.theta = black.theta(spot, voldc.yearFraction(start, arguments_.exercise->lastDate())) +
                             delta_theta * black.delta(spot);
        }
        catch (Error&)
        {
            results_.theta = Null<Real>();
        }

        results_.rho = black.rho(t) + delta_rho * black.delta(spot);
    }

}
