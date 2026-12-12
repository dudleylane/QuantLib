/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2004 Neil Firth
 Copyright (C) 2007 StatPro Italia srl
 Copyright (C) 2013 Fabien Le Floc'h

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
#include <ql/math/comparison.hpp>
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/pricingengines/blackcalculator.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <ql/pricingengines/vanilla/baroneadesiwhaleyengine.hpp>
#include <ql/pricingengines/vanilla/juquadraticengine.hpp>
#include <utility>

namespace QuantLib
{

    /*  An Approximate Formula for Pricing American Options
        Journal of Derivatives Winter 1999
        Ju, N.
    */


    JuQuadraticApproximationEngine::JuQuadraticApproximationEngine(
        ext::shared_ptr<GeneralizedBlackScholesProcess> process)
    : process_(std::move(process))
    {
        registerWith(process_);
    }

    void JuQuadraticApproximationEngine::calculate() const
    {

        QL_REQUIRE(arguments_.exercise->type() == Exercise::American, "not an American Option");

        ext::shared_ptr<AmericanExercise> ex = ext::dynamic_pointer_cast<AmericanExercise>(arguments_.exercise);
        QL_REQUIRE(ex, "non-American exercise given");
        QL_REQUIRE(!ex->payoffAtExpiry(), "payoff at expiry not handled");

        ext::shared_ptr<StrikedTypePayoff> payoff = ext::dynamic_pointer_cast<StrikedTypePayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-striked payoff given");

        // The volatility and the dividend curve from their own reference dates, with no variance and no dividend
        // before either starts (#555).
        Real variance = detail::blackVarianceOnClock(process_->blackVolatility(), ex->lastDate(), payoff->strike());
        DiscountFactor dividendDiscount = detail::discountOnClock(process_->dividendYield(), ex->lastDate());
        // the risk-free curve from its reference date, with no rate before it starts (#615)
        DiscountFactor riskFreeDiscount = detail::riskFreeDiscountOnClock(*process_, ex->lastDate());
        Real spot = process_->stateVariable()->value();
        QL_REQUIRE(spot > 0.0, "negative or null underlying given");
        Real forwardPrice = spot * dividendDiscount / riskFreeDiscount;
        BlackCalculator black(payoff, forwardPrice, std::sqrt(variance), riskFreeDiscount);

        // Early exercise is never optimal for a call when q <= 0 and q <= r,
        // and for a put when r <= 0 and r <= q; the European value is then
        // exact (see BaroneAdesiWhaleyApproximationEngine::calculate()). The
        // put half has to come first: criticalPrice() rejects a risk-free
        // discount factor above 1, and at r = 0 the put's critical price is
        // 0, where hA below vanishes.
        bool earlyExerciseNeverOptimal =
            (payoff->optionType() == Option::Call && dividendDiscount >= 1.0 && dividendDiscount >= riskFreeDiscount) ||
            (payoff->optionType() == Option::Put && riskFreeDiscount >= 1.0 && riskFreeDiscount >= dividendDiscount);

        if (earlyExerciseNeverOptimal)
        {
            // early exercise never optimal
            results_.value = black.value();
            results_.delta = black.delta(spot);
            results_.deltaForward = black.deltaForward();
            results_.elasticity = black.elasticity(spot);
            results_.gamma = black.gamma(spot);

            // each structure's own time, 0 for an exercise before it starts (#555, #615)
            Time t = detail::ownTime(**process_->riskFreeRate(), arguments_.exercise->lastDate());
            results_.rho = black.rho(t);

            t = detail::ownTime(**process_->dividendYield(), arguments_.exercise->lastDate());
            results_.dividendRho = black.dividendRho(t);

            t = detail::ownTime(**process_->blackVolatility(), arguments_.exercise->lastDate());
            results_.vega = black.vega(t);
            results_.theta = black.theta(spot, t);
            results_.thetaPerDay = black.thetaPerDay(spot, t);

            results_.strikeSensitivity = black.strikeSensitivity();
            results_.itmCashProbability = black.itmCashProbability();
        }
        else if (variance < QL_EPSILON)
        {
            // As in BaroneAdesiWhaleyApproximationEngine::calculate(): the
            // critical-price seed is unstable at near-zero variance, and the
            // path is deterministic, so this is the value of the best exercise
            // time.
            detail::FixedExerciseResults zero =
                detail::bestFixedExercise(*payoff, spot, dividendDiscount, riskFreeDiscount, black);
            results_.value = zero.value;
            results_.delta = zero.delta;
            results_.gamma = zero.gamma;
        }
        else
        {
            // early exercise can be optimal
            CumulativeNormalDistribution cumNormalDist;
            NormalDistribution normalDist;

            Real tolerance = 1e-6;
            Real Sk = criticalPriceCache_(payoff, riskFreeDiscount, dividendDiscount, variance, tolerance);

            Real forwardSk = Sk * dividendDiscount / riskFreeDiscount;

            Real alpha = -2.0 * std::log(riskFreeDiscount) / (variance);
            Real beta = 2.0 * std::log(dividendDiscount / riskFreeDiscount) / (variance);
            Real h = 1 - riskFreeDiscount;
            Real phi;
            switch (payoff->optionType())
            {
                case Option::Call:
                    phi = 1;
                    break;
                case Option::Put:
                    phi = -1;
                    break;
                default:
                    QL_FAIL("unknown option type");
            }
            // alpha and h both vanish at r = 0, so dividing by either gives
            // 0/0. Their ratio tends to 2/variance, the limit criticalPrice()
            // uses for its K, and every other quotient by alpha or h enters
            // multiplied by alpha. So the block is written in terms of
            // alpha/h, alpha*lambda' and alpha*V_E(h), which stay finite; for
            // r != 0 it is algebraically the original.
            Real alphaOverH = (!close(riskFreeDiscount, 1.0, 1000)) ? Real(alpha / h) : Real(2.0 / variance);
            Real temp_root = std::sqrt((beta - 1) * (beta - 1) + 4 * alphaOverH);
            Real lambda = (-(beta - 1) + phi * temp_root) / 2;
            Real alpha_lambda_prime = -phi * alphaOverH * alphaOverH / temp_root;

            Real black_Sk =
                blackFormula(payoff->optionType(), payoff->strike(), forwardSk, std::sqrt(variance)) * riskFreeDiscount;
            Real hA = phi * (Sk - payoff->strike()) - black_Sk;

            Real d1_Sk = (std::log(forwardSk / payoff->strike()) + 0.5 * variance) / std::sqrt(variance);
            Real d2_Sk = d1_Sk - std::sqrt(variance);
            // alpha times the three terms of V_E(h); in the second,
            // alpha/log(riskFreeDiscount) is exactly -2/variance
            Real part1 = forwardSk * normalDist(d1_Sk) / std::sqrt(variance);
            Real part2 = 2.0 * phi * forwardSk * cumNormalDist(phi * d1_Sk) * std::log(dividendDiscount) / variance;
            Real part3 = phi * alpha * payoff->strike() * cumNormalDist(phi * d2_Sk);
            Real alpha_V_E_h = part1 + part2 + part3;

            Real b = (1 - h) * alpha_lambda_prime / (2 * (2 * lambda + beta - 1));
            Real c = -((1 - h) / (2 * lambda + beta - 1)) *
                     (alpha_V_E_h / hA + alphaOverH + alpha_lambda_prime / (2 * lambda + beta - 1));
            Real temp_spot_ratio = std::log(spot / Sk);
            Real chi = temp_spot_ratio * (b * temp_spot_ratio + c);

            // The correction below divides by 1 - chi, and chi can reach 1, mostly
            // for puts with r near 0 and q < 0. The formula as published then
            // gives any number at all: 90.24 for a put with K = 80, r = 0.1%,
            // q = -0.5%, vol = 80% and 90 days to expiry, worth 6.28, with chi
            // at 0.99999. So above chiStart chi saturates at chiLimit, which keeps
            // the value and the delta continuous; below chiStart this is the
            // published formula. Against QD fixed-point prices the error is flat
            // for a limit between 0.4 and 0.6 and grows on either side (#46).
            const Real chiStart = 0.4, chiLimit = 0.6;
            Real chiSlope = 1.0, chiCurvature = 0.0;
            if (chi > chiStart)
            {
                chiSlope = std::exp((chiStart - chi) / (chiLimit - chiStart));
                chiCurvature = -chiSlope / (chiLimit - chiStart);
                chi = chiLimit - (chiLimit - chiStart) * chiSlope;
            }

            if (phi * (Sk - spot) > 0)
            {
                results_.value = black.value() + hA * std::pow((spot / Sk), lambda) / (1 - chi);
                Real temp_chi_prime = (2 * b / spot) * std::log(spot / Sk);
                Real published_chi_prime = temp_chi_prime + c / spot;
                Real chi_prime = chiSlope * published_chi_prime;
                Real chi_double_prime = chiSlope * (2 * b / (spot * spot) - temp_chi_prime / spot - c / (spot * spot)) +
                                        chiCurvature * published_chi_prime * published_chi_prime;
                Real d1_S = (std::log(forwardPrice / payoff->strike()) + 0.5 * variance) / std::sqrt(variance);
                // There is a typo in the original paper from Ju-Zhong
                // the first term is the Black-Scholes delta/gamma.
                results_.delta = phi * dividendDiscount * cumNormalDist(phi * d1_S) +
                                 (lambda / (spot * (1 - chi)) + chi_prime / ((1 - chi) * (1 - chi))) *
                                     (phi * (Sk - payoff->strike()) - black_Sk) * std::pow((spot / Sk), lambda);

                results_.gamma =
                    dividendDiscount * normalDist(phi * d1_S) / (spot * std::sqrt(variance)) +
                    (2 * lambda * chi_prime / (spot * (1 - chi) * (1 - chi)) +
                     2 * chi_prime * chi_prime / ((1 - chi) * (1 - chi) * (1 - chi)) +
                     chi_double_prime / ((1 - chi) * (1 - chi)) + lambda * (lambda - 1) / (spot * spot * (1 - chi))) *
                        (phi * (Sk - payoff->strike()) - black_Sk) * std::pow((spot / Sk), lambda);
            }
            else
            {
                results_.value = phi * (spot - payoff->strike());
                results_.delta = phi;
                results_.gamma = 0;
            }

            // an American option is worth at least this, and the correction can
            // land below it
            detail::FixedExerciseResults bound =
                detail::bestFixedExercise(*payoff, spot, dividendDiscount, riskFreeDiscount, black);
            if (results_.value < bound.value)
            {
                results_.value = bound.value;
                results_.delta = bound.delta;
                results_.gamma = bound.gamma;
            }
        } // end of "early exercise can be optimal"
    }

}
