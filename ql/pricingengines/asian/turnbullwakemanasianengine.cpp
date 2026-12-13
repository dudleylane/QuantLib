/*
 Copyright (C) 2021 Skandinaviska Enskilda Banken AB (publ)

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
#include <ql/pricingengines/asian/turnbullwakemanasianengine.hpp>
#include <ql/pricingengines/blackcalculator.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <cmath>

using namespace QuantLib;

void TurnbullWakemanAsianEngine::calculate() const
{

    // Enforce a few required things
    QL_REQUIRE(arguments_.exercise->type() == Exercise::European, "not a European Option");
    QL_REQUIRE(arguments_.averageType == Average::Type::Arithmetic, "must be Arithmetic Average::Type");

    // Calculate the accrued portion
    Size pastFixings = arguments_.pastFixings;
    Size futureFixings = arguments_.fixingDates.size();
    Real accruedAverage = 0;
    if (pastFixings != 0)
    {
        accruedAverage = arguments_.runningAccumulator / (pastFixings + futureFixings);
    }
    results_.additionalResults["accrued"] = accruedAverage;

    // The risk-free curve from its reference date, with no rate before it starts, and a date before every structure
    // starts refused (#615); each fixing's below too.
    Real discount = detail::riskFreeDiscountOnClock(*process_, arguments_.exercise->lastDate());
    results_.additionalResults["discount"] = discount;

    ext::shared_ptr<PlainVanillaPayoff> payoff = ext::dynamic_pointer_cast<PlainVanillaPayoff>(arguments_.payoff);
    QL_REQUIRE(payoff, "non-plain payoff given");

    // We will read the volatility off the surface at the effective strike
    Real effectiveStrike = payoff->strike() - accruedAverage;
    results_.additionalResults["strike"] = payoff->strike();
    results_.additionalResults["effective_strike"] = effectiveStrike;

    // With every fixing known, only the discounting is left.
    if (futureFixings == 0)
    {
        QL_REQUIRE(pastFixings > 0, "no fixings given");
        results_.value = discount * (*payoff)(accruedAverage);
        results_.delta = 0.0;
        results_.gamma = 0.0;
        return;
    }

    // If the effective strike is negative, exercise resp. permanent OTM is guaranteed and the
    // valuation is made easy
    Size m = futureFixings + pastFixings;
    if (effectiveStrike <= 0.0)
    {
        // For a reference, see "Option Pricing Formulas", Haug, 2nd ed, p. 193
        if (payoff->optionType() == Option::Type::Call)
        {
            Real spot = process_->stateVariable()->value();
            Real S_A_hat = accruedAverage;
            for (const auto& fd : arguments_.fixingDates)
            {
                // the dividend curve from its own reference date, with no dividend before it starts (#555)
                S_A_hat += (spot * detail::discountOnClock(process_->dividendYield(), fd) /
                            detail::riskFreeDiscountOnClock(*process_, fd)) /
                           m;
            }
            results_.value = discount * (S_A_hat - payoff->strike());
            results_.delta = discount * (S_A_hat - accruedAverage) / spot;
        }
        else if (payoff->optionType() == Option::Type::Put)
        {
            results_.value = 0;
            results_.delta = 0;
        }
        results_.gamma = 0;
        return;
    }

    // We should only get this far when the effectiveStrike > 0 but will check anyway
    QL_REQUIRE(effectiveStrike > 0.0, "expected effectiveStrike to be positive");

    // Expected value of the non-accrued portion of the average prices
    // In general, m will equal n below if there is no accrued. If accrued, m > n.
    Real EA = 0.0;
    std::vector<Real> forwards;
    std::vector<Time> times;
    std::vector<Real> spotVars;
    std::vector<Real> spotVolsVec; // additional results only
    Real spot = process_->stateVariable()->value();

    for (const auto& fd : arguments_.fixingDates)
    {
        // The dividend curve and the volatility from their own reference dates, with no dividend and no variance to a
        // fixing before either starts (#555).
        DiscountFactor dividendDiscount = detail::discountOnClock(process_->dividendYield(), fd);
        DiscountFactor riskFreeDiscountForFwdEstimation = detail::riskFreeDiscountOnClock(*process_, fd);

        forwards.push_back(spot * dividendDiscount / riskFreeDiscountForFwdEstimation);
        times.push_back(detail::ownTime(**process_->blackVolatility(), fd));

        spotVars.push_back(process_->blackVolatility()->blackVariance(times.back(), effectiveStrike));
        spotVolsVec.push_back(process_->blackVolatility()->blackVol(times.back(), effectiveStrike));

        EA += forwards.back();
    }
    EA /= m;

    // Variance of A, term by term.  As the difference between E[A^2] and E[A]^2, it would
    // cancel at low volatility.
    Real varA = 0.0;
    Size n = forwards.size();

    for (Size i = 0; i < n; ++i)
    {
        varA += forwards[i] * forwards[i] * std::expm1(spotVars[i]);
        for (Size j = 0; j < i; ++j)
        {
            varA += 2 * forwards[i] * forwards[j] * std::expm1(spotVars[j]);
        }
    }

    varA /= m * m;
    Real EA2 = EA * EA + varA;

    // Calculate value
    Real tn = times.back();
    Real stdDev = std::sqrt(std::log1p(varA / (EA * EA)));
    // With the last fixing today, the variance is 0 and there's no time to divide it by.
    Real sigma = tn > 0.0 ? Real(stdDev / std::sqrt(tn)) : Real(0.0);

    // Populate results
    BlackCalculator black(payoff->optionType(), effectiveStrike, EA, stdDev, discount);

    results_.value = black.value();
    results_.delta = black.delta(spot);
    results_.gamma = black.gamma(spot);

    results_.additionalResults["forward"] = EA;
    results_.additionalResults["exp_A_2"] = EA2;
    results_.additionalResults["tte"] = tn;
    results_.additionalResults["sigma"] = sigma;
    results_.additionalResults["times"] = times;
    results_.additionalResults["spotVols"] = spotVolsVec;
    results_.additionalResults["forwards"] = forwards;
}
