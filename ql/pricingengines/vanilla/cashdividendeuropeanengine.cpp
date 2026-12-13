/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2025 Klaus Spanderen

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

/*! \file cashdividendeuropeanengine.cpp
 */

#include <ql/exercise.hpp>
#include <ql/instruments/basketoption.hpp>
#include <ql/payoff.hpp>
#include <ql/pricingengines/basket/choibasketengine.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <ql/pricingengines/vanilla/analyticdividendeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/cashdividendeuropeanengine.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/termstructures/yield/flatforward.hpp>

namespace QuantLib
{
    CashDividendEuropeanEngine::CashDividendEuropeanEngine(ext::shared_ptr<GeneralizedBlackScholesProcess> process,
                                                           DividendSchedule dividends,
                                                           CashDividendModel cashDividendModel)
    : process_(std::move(process)), dividends_(std::move(dividends)), cashDividendModel_(cashDividendModel)
    {

        registerWith(process_);
    }

    void CashDividendEuropeanEngine::calculate() const
    {

        const ext::shared_ptr<EuropeanExercise> exercise =
            ext::dynamic_pointer_cast<EuropeanExercise>(arguments_.exercise);
        QL_REQUIRE(exercise, "not an European option");

        const ext::shared_ptr<StrikedTypePayoff> payoff =
            ext::dynamic_pointer_cast<PlainVanillaPayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-striked payoff given");

        const Real strike = payoff->strike();

        const Handle<YieldTermStructure> rTS = process_->riskFreeRate();
        const Handle<YieldTermStructure> qTS = process_->dividendYield();

        // The option is timed from the earliest of the structures' reference dates, before which none of them has run,
        // so the spot is the underlying's there and the dividends are those paid from then on. Maturity is the
        // risk-free curve's time from then, the risk-free curve is read from its own reference date, with no rate
        // before it starts, and a date before every structure starts is refused (#616).
        const Date start = detail::clockStart(*process_);
        const Date maturityDate = exercise->lastDate();
        const Time maturity = detail::clockTime(*process_, maturityDate);

        DividendSchedule dividends;
        std::copy_if(dividends_.begin(), dividends_.end(), std::back_inserter(dividends),
                     [start, maturityDate](const ext::shared_ptr<Dividend>& div) -> bool
                     { return (div->date() >= start && div->date() <= maturityDate && div->amount() > 0.0); });
        std::sort(dividends.begin(), dividends.end(),
                  [](const ext::shared_ptr<Dividend>& d1, const ext::shared_ptr<Dividend>& d2)
                  { return d1->date() < d2->date(); });

        if (cashDividendModel_ == Escrowed || (dividends.size() == 1 && dividends.back()->date() == start))
        {
            VanillaOption option(payoff, exercise);
            option.setPricingEngine(ext::make_shared<AnalyticDividendEuropeanEngine>(process_, dividends_));

            results_.value = option.NPV();
            return;
        }

        DividendSchedule underlyings(dividends);
        if (!underlyings.empty() && underlyings.back()->date() == maturityDate)
        {
            underlyings.back() = ext::make_shared<FixedDividend>(underlyings.back()->amount() + strike, maturityDate);
        }
        else
            underlyings.emplace_back(ext::make_shared<FixedDividend>(strike, maturityDate));

        if (underlyings.size() == 1)
        {
            VanillaOption option(
                ext::make_shared<PlainVanillaPayoff>(payoff->optionType(), underlyings.back()->amount()), exercise);
            option.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process_));

            results_.value = option.NPV();
            return;
        }

        const Handle<BlackVolTermStructure> volTS = process_->blackVolatility();

        const Handle<YieldTermStructure> zeroRateTS(ext::make_shared<FlatForward>(start, 0.0, rTS->dayCounter()));

        // Each underlying's volatility, its variance over maturity, is per year of maturity's day counter, the
        // risk-free curve's, and counts on it (#468) from the clock's start, where maturity starts, whatever the
        // volatility's own reference date: the variance is the volatility's by date, with none of it before that
        // (#518). The dividend curve and the volatility are read through the helpers, which hold either at no rate and
        // no variance before it starts (#555), and so is the risk-free curve (#616).
        std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>> processes;
        for (const auto& div : underlyings)
        {
            const Rate r_mod = std::log(detail::riskFreeDiscountOnClock(*process_, div->date())) / maturity;
            const Rate q_mod = std::log(detail::discountOnClock(qTS, div->date())) / maturity;

            processes.emplace_back(ext::make_shared<GeneralizedBlackScholesProcess>(
                Handle<Quote>(ext::make_shared<SimpleQuote>(div->amount())),
                Handle<YieldTermStructure>(ext::make_shared<FlatForward>(start, q_mod - r_mod, rTS->dayCounter())),
                zeroRateTS,
                Handle<BlackVolTermStructure>(ext::make_shared<BlackConstantVol>(
                    start, volTS->calendar(),
                    Handle<Quote>(ext::make_shared<SimpleQuote>(
                        std::sqrt(detail::blackVarianceOnClock(volTS, div->date(), strike) / maturity))),
                    rTS->dayCounter()))));
        }

        Array v(underlyings.size());
        for (Size i = 0; i < underlyings.size(); ++i)
            v[i] = detail::blackVarianceOnClock(volTS, underlyings[i]->date(), strike);

        Matrix rho(underlyings.size(), underlyings.size());
        for (Size i = 0; i < underlyings.size(); ++i)
        {
            rho[i][i] = 1.0;
            for (Size j = 0; j < i; ++j)
                if (v[j] > QL_EPSILON)
                    rho[i][j] = rho[j][i] = v[j] / std::sqrt(v[i] * v[j]);
                else
                    rho[i][j] = rho[j][i] = QL_EPSILON;
        }

        BasketOption basketOption(
            ext::make_shared<AverageBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(Option::Put, process_->x0()),
                                                  Array(underlyings.size(), 1.0)),
            ext::make_shared<EuropeanExercise>(maturityDate));

        basketOption.setPricingEngine(ext::make_shared<ChoiBasketEngine>(processes, rho, 10, 2000, false, true));

        const DiscountFactor dividendDiscount = detail::discountOnClock(qTS, maturityDate);
        if (payoff->optionType() == Option::Call)
            results_.value = basketOption.NPV() * dividendDiscount;
        else
        {
            const Real divDiscounted =
                std::accumulate(dividends.begin(), dividends.end(), Real(0),
                                [this, &qTS](Real acc, const ext::shared_ptr<Dividend>& div) -> Real
                                {
                                    return acc + div->amount() *
                                                     detail::riskFreeDiscountOnClock(*process_, div->date()) /
                                                     detail::discountOnClock(qTS, div->date());
                                });

            const Real fwd = (process_->x0() - divDiscounted) * dividendDiscount /
                             detail::riskFreeDiscountOnClock(*process_, maturityDate);

            results_.value = basketOption.NPV() * dividendDiscount -
                             (fwd - payoff->strike()) * detail::riskFreeDiscountOnClock(*process_, maturityDate);
        }
    }
}
