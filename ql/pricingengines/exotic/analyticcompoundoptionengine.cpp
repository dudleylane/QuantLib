/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2009 Dimitri Reiswich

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

#include <ql/math/solvers1d/brent.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/blackscholescalculator.hpp>
#include <ql/pricingengines/exotic/analyticcompoundoptionengine.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <utility>

namespace QuantLib
{

    namespace
    {

        // Helper Class needed to solve an implicit problem of finding a
        // spot to a corresponding option price.
        class ImpliedSpotHelper
        {
          public:
            ImpliedSpotHelper(DiscountFactor dividendDiscount,
                              DiscountFactor riskFreeDiscount,
                              Real standardDeviation,
                              ext::shared_ptr<PlainVanillaPayoff> payoff,
                              Real strike)
            : dividendDiscount_(dividendDiscount), riskFreeDiscount_(riskFreeDiscount),
              standardDeviation_(standardDeviation), strike_(strike), payoff_(std::move(payoff))
            {
            }
            Real operator()(Real spot) const
            {
                Real forwardPrice = spot * dividendDiscount_ / riskFreeDiscount_;
                Real value = blackFormula(payoff_, forwardPrice, standardDeviation_, riskFreeDiscount_);
                return value - strike_;
            }

          private:
            DiscountFactor dividendDiscount_;
            DiscountFactor riskFreeDiscount_;
            Real standardDeviation_;
            Real strike_;
            ext::shared_ptr<PlainVanillaPayoff> payoff_;
        };

    }

    AnalyticCompoundOptionEngine::AnalyticCompoundOptionEngine(ext::shared_ptr<GeneralizedBlackScholesProcess> process)
    : process_(std::move(process))
    {
        registerWith(process_);
    }

    void AnalyticCompoundOptionEngine::calculate() const
    {

        QL_REQUIRE(strikeDaughter() > 0.0, "Daughter strike must be positive");

        QL_REQUIRE(strikeMother() > 0.0, "Mother strike must be positive");

        QL_REQUIRE(spot() > 0.0, "negative or null underlying given");

        Real S = spot();
        Real strD = strikeDaughter();
        Real strM = strikeMother();
        Real phi = typeDaughter(); // -1 or 1
        Real w = typeMother();     // -1 or 1

        // The engine runs on the volatility's clock: its times are the volatility's day counter's from the risk-free
        // curve's reference date, and its rates per year of it (#519). It works from discount factors and total
        // variances, since the option depends only on the underlying at the mother's expiry and on the forward and
        // the variance between the two expiries; so the curves and the volatility needn't be flat (#529, #530).
        // The variances are the volatility's to each expiry from its own reference date, with none of it before
        // (#518), and rTM and rTD, the times the vega and theta take them over, are its own times of the expiries.
        const Handle<BlackVolTermStructure>& vol = process_->blackVolatility();
        Time rTM = detail::ownTime(**vol, maturityMother());
        Time rTD = detail::ownTime(**vol, maturityDaughter());
        Real varianceM = variance(maturityMother());
        Real varianceD = variance(maturityDaughter());
        // A variance that falls between the expiries would be an arbitrage; one that falls by rounding isn't.
        QL_REQUIRE(varianceD >= varianceM * (1.0 - 1.0e-12), "the variance to the daughter's expiry ("
                                                                 << varianceD << ") is below the one to the mother's ("
                                                                 << varianceM << ")");
        varianceD = std::max(varianceD, varianceM);

        DiscountFactor ddM = dividendDiscountMother();
        DiscountFactor ddD = dividendDiscountDaughter();
        DiscountFactor rdM = riskFreeDiscountMother();
        DiscountFactor rdD = riskFreeDiscountDaughter();
        // between the two expiries
        DiscountFactor ddMD = ddD / ddM;
        DiscountFactor rdMD = rdD / rdM;
        Real stdDevMD = std::sqrt(varianceD - varianceM);

        Real rM = riskFreeRateMother();
        Real rD = riskFreeRateDaughter();
        Real dD = dividendRateDaughter();

        // With no variance to the mother's expiry, the underlying there is its forward, and the daughter's value and
        // the mother's choice are known (#527).
        if (varianceM < QL_EPSILON * QL_EPSILON)
        {
            Real forwardM = S * ddM / rdM;
            BlackScholesCalculator daughter(payoffDaughter(), forwardM, ddMD, stdDevMD, rdMD);
            Real exercise = w * (daughter.value() - strM);
            if (exercise > 0.0)
            {
                results_.value = rdM * exercise;
                results_.delta = w * ddM * daughter.delta();
                results_.gamma = w * ddM * ddM / rdM * daughter.gamma();
                results_.vega = w * rdM * daughter.vega(rTD);
                Real decay = rTD > 0.0 ? 0.5 * daughter.vega(1.0) * stdDevMD / rTD : 0.0;
                results_.theta =
                    w * rdM * ((dD - rD) * daughter.delta() * forwardM + rD * daughter.value() - rM * strM - decay);
            }
            else
            {
                results_.value = results_.delta = results_.gamma = results_.vega = results_.theta = 0.0;
            }
            return;
        }

        /* Solver Setup ***************************************************/
        // the underlying at the mother's expiry at which the daughter is worth the mother's strike
        ext::shared_ptr<ImpliedSpotHelper> f(new ImpliedSpotHelper(ddMD, rdMD, stdDevMD, payoffDaughter(), strM));

        Brent solver;
        solver.setMaxEvaluations(1000);
        Real accuracy = 1.0e-6;

        Real sSolved = solver.solve(*f, accuracy, strD, 1.0e-6, strD * 1000.0);
        /* Solver Setup Finished*****************************************/

        Real stdDevM = std::sqrt(varianceM);
        Real stdDevD = std::sqrt(varianceD);

        // In variance rather than in time, since the one needn't grow in proportion to the other.
        Real rho = stdDevM / stdDevD;
        BivariateCumulativeNormalDistribution N2(w * rho);

        // X transforms the critical spot as in Wystup's book: minus the mother's d2 there.
        Real X = (std::log(sSolved * rdM / (S * ddM)) + 0.5 * varianceM) / stdDevM;
        Real XmSM = X - stdDevM;
        Real dP = std::log(S * ddD / (rdD * strD)) / stdDevD + 0.5 * stdDevD;
        Real dM = dP - stdDevD;
        // the daughter's d1 between the two expiries, at the critical spot
        Real dPT12 = std::log(sSolved * ddMD / (rdMD * strD)) / stdDevMD + 0.5 * stdDevMD;
        Real eX = (X * stdDevD + stdDevM * dM) / stdDevMD;

        Real N2XmSM = N2(-phi * w * XmSM, phi * dP);
        Real N2X = N2(-phi * w * X, phi * dM);
        Real NeX = N_(-phi * w * eX);
        Real NX = N_(-phi * w * X);
        Real NT12 = N_(phi * dPT12);
        Real ndP = n_(dP);
        Real nXm = n_(XmSM);

        // the value's derivatives with respect to the standard deviations to the two expiries
        Real vegaM = S * ddD * nXm * NT12;
        Real vegaD = w * S * ddD * ndP * NeX;

        results_.value = phi * w * S * ddD * N2XmSM - phi * w * strD * rdD * N2X - w * strM * rdM * NX;
        results_.delta = phi * w * ddD * N2XmSM;
        results_.gamma = (vegaM / stdDevM + vegaD / stdDevD) / (S * S);
        // per unit of a shift of the volatility to both expiries
        results_.vega = vegaM * std::sqrt(rTM) + vegaD * std::sqrt(rTD);
        // per year with each expiry's zero rates and volatility held, as BlackCalculator's
        results_.theta = phi * w * dD * S * ddD * N2XmSM - phi * w * rD * strD * rdD * N2X - w * rM * strM * rdM * NX -
                         0.5 * (vegaM * stdDevM / rTM + vegaD * stdDevD / rTD);
    }

    Real AnalyticCompoundOptionEngine::typeDaughter() const
    {
        // returns -1 or 1 according to put or call
        return (Real)payoffDaughter()->optionType();
    }

    Real AnalyticCompoundOptionEngine::typeMother() const
    {
        return (Real)payoffMother()->optionType();
    }

    Date AnalyticCompoundOptionEngine::maturityDaughter() const
    {
        return arguments_.daughterExercise->lastDate();
    }

    Date AnalyticCompoundOptionEngine::maturityMother() const
    {
        return arguments_.exercise->lastDate();
    }

    Time AnalyticCompoundOptionEngine::residualTimeDaughter() const
    {
        return process_->time(maturityDaughter());
    }

    Time AnalyticCompoundOptionEngine::residualTimeMother() const
    {
        return process_->time(maturityMother());
    }

    // Where the volatility's day counter puts each maturity, from the risk-free curve's reference date (#519).
    Time AnalyticCompoundOptionEngine::volatilityTimeDaughter() const
    {
        return process_->blackVolatility()->dayCounter().yearFraction(process_->riskFreeRate()->referenceDate(),
                                                                      maturityDaughter());
    }

    Time AnalyticCompoundOptionEngine::volatilityTimeMother() const
    {
        return process_->blackVolatility()->dayCounter().yearFraction(process_->riskFreeRate()->referenceDate(),
                                                                      maturityMother());
    }

    // The variance to a date, at the daughter's strike: the formulas take one underlying's variance to both expiries,
    // and the mother's strike is a premium, not a level of the underlying.
    Real AnalyticCompoundOptionEngine::variance(const Date& d) const
    {
        return detail::blackVarianceOnClock(process_->blackVolatility(), d, strikeDaughter());
    }

    ext::shared_ptr<PlainVanillaPayoff> AnalyticCompoundOptionEngine::payoffDaughter() const
    {
        ext::shared_ptr<PlainVanillaPayoff> dPayoff =
            ext::dynamic_pointer_cast<PlainVanillaPayoff>(arguments_.daughterPayoff);
        QL_REQUIRE(dPayoff, "non-plain payoff given");
        return dPayoff;
    }

    ext::shared_ptr<PlainVanillaPayoff> AnalyticCompoundOptionEngine::payoffMother() const
    {
        ext::shared_ptr<PlainVanillaPayoff> mPayoff = ext::dynamic_pointer_cast<PlainVanillaPayoff>(arguments_.payoff);
        QL_REQUIRE(mPayoff, "non-plain payoff given");
        return mPayoff;
    }

    Real AnalyticCompoundOptionEngine::strikeMother() const
    {
        return payoffMother()->strike();
    }

    Real AnalyticCompoundOptionEngine::strikeDaughter() const
    {
        return payoffDaughter()->strike();
    }

    DiscountFactor AnalyticCompoundOptionEngine::riskFreeDiscountDaughter() const
    {
        return process_->riskFreeRate()->discount(residualTimeDaughter());
    }

    DiscountFactor AnalyticCompoundOptionEngine::riskFreeDiscountMother() const
    {
        return process_->riskFreeRate()->discount(residualTimeMother());
    }

    // The dividend discounts, and the rates, where each curve's own day counter puts each maturity (#519).
    DiscountFactor AnalyticCompoundOptionEngine::dividendDiscountDaughter() const
    {
        return detail::discountOnClock(process_->dividendYield(), maturityDaughter());
    }

    DiscountFactor AnalyticCompoundOptionEngine::dividendDiscountMother() const
    {
        return detail::discountOnClock(process_->dividendYield(), maturityMother());
    }

    Real AnalyticCompoundOptionEngine::spot() const
    {
        return process_->x0();
    }

    // per year of the volatility's day counter
    Real AnalyticCompoundOptionEngine::riskFreeRateMother() const
    {
        return process_->riskFreeRate()->zeroRate(residualTimeMother(), Continuous, NoFrequency).rate() *
               detail::perYearOf(residualTimeMother(), volatilityTimeMother());
    }

    Real AnalyticCompoundOptionEngine::riskFreeRateDaughter() const
    {
        return process_->riskFreeRate()->zeroRate(residualTimeDaughter(), Continuous, NoFrequency).rate() *
               detail::perYearOf(residualTimeDaughter(), volatilityTimeDaughter());
    }

    Real AnalyticCompoundOptionEngine::dividendRateDaughter() const
    {
        return detail::zeroRateOnClock(process_->dividendYield(), maturityDaughter(), volatilityTimeDaughter());
    }

}
