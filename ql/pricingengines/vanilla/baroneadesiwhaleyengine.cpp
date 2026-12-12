/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003, 2006 Ferdinando Ametrano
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
#include <ql/math/comparison.hpp>
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/pricingengines/blackcalculator.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <ql/pricingengines/vanilla/baroneadesiwhaleyengine.hpp>
#include <cmath>
#include <cstring>
#include <utility>

namespace QuantLib
{

    namespace detail
    {

        // The value of exercising at the best fixed time, and its delta and
        // gamma. With the flat rates these engines assume, exercising at time
        // s*T, for s in [0, 1], is worth phi*(spot*dividendDiscount^s -
        // K*riskFreeDiscount^s) on average, at any variance. The holder can
        // do at least that, and can also hold to expiry for the European
        // value. So the largest of these is a lower bound on the American
        // value at any variance, and at zero variance, where the underlying's
        // path is deterministic, it is that value. Over s, the largest is at
        // s = 1 (the European value), at s = 0 (the intrinsic value) or at
        // the formula's one stationary point, which exists when both rates
        // are nonzero, of the same sign and different. Where that point is a
        // minimum it is below both ends, so taking the largest of the three
        // is right either way. The delta and gamma are those of the largest.
        // At the stationary point the value does not move with s, so its
        // delta is phi*dividendDiscount^s; its gamma comes from s moving with
        // the spot, as ds/dspot = 1/(spot*(a - c)), with
        // a = log(riskFreeDiscount) and c = log(dividendDiscount).
        FixedExerciseResults bestFixedExercise(const StrikedTypePayoff& payoff,
                                               Real spot,
                                               DiscountFactor dividendDiscount,
                                               DiscountFactor riskFreeDiscount,
                                               const BlackCalculator& black)
        {
            Real phi = (payoff.optionType() == Option::Call) ? 1.0 : -1.0;
            FixedExerciseResults results = {black.value(), black.delta(spot), black.gamma(spot), 1.0};
            Real intrinsic = payoff(spot);
            if (intrinsic > results.value)
                results = {intrinsic, intrinsic > 0.0 ? phi : 0.0, 0.0, 0.0};
            Real a = std::log(riskFreeDiscount), c = std::log(dividendDiscount);
            if (a != c && a * c > 0.0)
            {
                Real s = std::log(c * spot / (a * payoff.strike())) / (a - c);
                if (s > 0.0 && s < 1.0)
                {
                    Real value =
                        phi * (spot * std::pow(dividendDiscount, s) - payoff.strike() * std::pow(riskFreeDiscount, s));
                    if (value > results.value)
                    {
                        Real delta = phi * std::pow(dividendDiscount, s);
                        results = {value, delta, delta * c / (spot * (a - c)), s};
                    }
                }
            }
            return results;
        }

        Real CriticalPriceCache::operator()(const ext::shared_ptr<StrikedTypePayoff>& payoff,
                                            DiscountFactor riskFreeDiscount,
                                            DiscountFactor dividendDiscount,
                                            Real variance,
                                            Real tolerance)
        {
            auto same = [](Real a, Real b) { return std::memcmp(&a, &b, sizeof(Real)) == 0; };
            if (valid_ && payoff->optionType() == type_ && same(payoff->strike(), strike_) &&
                same(riskFreeDiscount, riskFreeDiscount_) && same(dividendDiscount, dividendDiscount_) &&
                same(variance, variance_) && same(tolerance, tolerance_))
                return criticalPrice_;
            Real criticalPrice = BaroneAdesiWhaleyApproximationEngine::criticalPrice(
                payoff, riskFreeDiscount, dividendDiscount, variance, tolerance);
            valid_ = true;
            type_ = payoff->optionType();
            strike_ = payoff->strike();
            riskFreeDiscount_ = riskFreeDiscount;
            dividendDiscount_ = dividendDiscount;
            variance_ = variance;
            tolerance_ = tolerance;
            criticalPrice_ = criticalPrice;
            return criticalPrice;
        }

    }

    BaroneAdesiWhaleyApproximationEngine::BaroneAdesiWhaleyApproximationEngine(
        ext::shared_ptr<GeneralizedBlackScholesProcess> process)
    : process_(std::move(process))
    {
        registerWith(process_);
    }


    // critical commodity price
    Real BaroneAdesiWhaleyApproximationEngine::criticalPrice(const ext::shared_ptr<StrikedTypePayoff>& payoff,
                                                             DiscountFactor riskFreeDiscount,
                                                             DiscountFactor dividendDiscount,
                                                             Real variance,
                                                             Real tolerance)
    {

        // The Barone-Adesi-Whaley (1987) approximation was derived assuming
        // non-negative interest rates. For r < 0 the critical-price Newton
        // iteration is numerically unstable: seed-value formulas can
        // produce negative Si, Su, or non-finite quantities. Bjerksund-
        // Stensland handles r < 0 natively; use that engine instead.
        // This engine's calculate() and Ju's return the European value
        // before calling this wherever early exercise is never optimal,
        // which covers puts with r <= 0 and q >= r, and the zero-variance
        // value wherever the variance is below QL_EPSILON. So what reaches
        // this check from them is r < 0 where early exercise can be optimal,
        // at a nonzero variance.
        QL_REQUIRE(riskFreeDiscount <= 1.0, "Barone-Adesi-Whaley approximation is not defined for "
                                            "negative interest rates (risk-free discount factor "
                                                << riskFreeDiscount
                                                << " > 1). Use "
                                                   "BjerksundStenslandApproximationEngine instead, which "
                                                   "handles negative rates correctly.");

        // Calculation of seed value, Si
        Real n = 2.0 * std::log(dividendDiscount / riskFreeDiscount) / (variance);
        Real m = -2.0 * std::log(riskFreeDiscount) / (variance);
        Real bT = std::log(dividendDiscount / riskFreeDiscount);

        Real qu, Su, h, Si;
        switch (payoff->optionType())
        {
            case Option::Call:
                qu = (-(n - 1.0) + std::sqrt(((n - 1.0) * (n - 1.0)) + 4.0 * m)) / 2.0;
                Su = payoff->strike() / (1.0 - 1.0 / qu);
                h = -(bT + 2.0 * std::sqrt(variance)) * payoff->strike() / (Su - payoff->strike());
                Si = payoff->strike() + (Su - payoff->strike()) * (1.0 - std::exp(h));
                break;
            case Option::Put:
                qu = (-(n - 1.0) - std::sqrt(((n - 1.0) * (n - 1.0)) + 4.0 * m)) / 2.0;
                Su = payoff->strike() / (1.0 - 1.0 / qu);
                h = (bT - 2.0 * std::sqrt(variance)) * payoff->strike() / (payoff->strike() - Su);
                Si = Su + (payoff->strike() - Su) * std::exp(h);
                break;
            default:
                QL_FAIL("unknown option type");
        }

        // The seed belongs between Su, the perpetual critical price, and the
        // strike. Where the carry works against early exercise (a put with
        // r > q, a call with q > r), h grows like 2*b^2*T^2/variance as the
        // variance vanishes, and the seed leaves that range: a put's goes
        // above the strike, up to infinity, and a call's below it, down to
        // minus infinity. The Newton step below then either throws in
        // blackFormula or, from a huge finite put seed, loses the strike to
        // cancellation. Su is finite there, and tends to the strike as the
        // critical price does, so Newton starts from it instead.
        if (payoff->optionType() == Option::Put ? !(Si <= payoff->strike()) : !(Si >= payoff->strike()))
            Si = Su;


        // Newton Raphson algorithm for finding critical price Si
        Real Q, LHS, RHS, bi;
        Real forwardSi = Si * dividendDiscount / riskFreeDiscount;
        Real d1 = (std::log(forwardSi / payoff->strike()) + 0.5 * variance) / std::sqrt(variance);
        CumulativeNormalDistribution cumNormalDist;
        Real K = (!close(riskFreeDiscount, 1.0, 1000)) ?
                     Real(-2.0 * std::log(riskFreeDiscount) / (variance * (1.0 - riskFreeDiscount))) :
                     2.0 / variance;
        Real temp =
            blackFormula(payoff->optionType(), payoff->strike(), forwardSi, std::sqrt(variance)) * riskFreeDiscount;
        const Size maxIterations = 100;
        Size iter = 0;
        switch (payoff->optionType())
        {
            case Option::Call:
                Q = (-(n - 1.0) + std::sqrt(((n - 1.0) * (n - 1.0)) + 4 * K)) / 2;
                LHS = Si - payoff->strike();
                RHS = temp + (1 - dividendDiscount * cumNormalDist(d1)) * Si / Q;
                bi = dividendDiscount * cumNormalDist(d1) * (1 - 1 / Q) +
                     (1 - dividendDiscount * cumNormalDist.derivative(d1) / std::sqrt(variance)) / Q;
                while (std::fabs(LHS - RHS) / payoff->strike() > tolerance)
                {
                    QL_REQUIRE(++iter <= maxIterations, "Barone-Adesi-Whaley critical-price iteration "
                                                        "failed to converge after "
                                                            << maxIterations << " steps");
                    Si = (payoff->strike() + RHS - bi * Si) / (1 - bi);
                    forwardSi = Si * dividendDiscount / riskFreeDiscount;
                    d1 = (std::log(forwardSi / payoff->strike()) + 0.5 * variance) / std::sqrt(variance);
                    LHS = Si - payoff->strike();
                    Real temp2 = blackFormula(payoff->optionType(), payoff->strike(), forwardSi, std::sqrt(variance)) *
                                 riskFreeDiscount;
                    RHS = temp2 + (1 - dividendDiscount * cumNormalDist(d1)) * Si / Q;
                    bi = dividendDiscount * cumNormalDist(d1) * (1 - 1 / Q) +
                         (1 - dividendDiscount * cumNormalDist.derivative(d1) / std::sqrt(variance)) / Q;
                }
                break;
            case Option::Put:
                Q = (-(n - 1.0) - std::sqrt(((n - 1.0) * (n - 1.0)) + 4 * K)) / 2;
                LHS = payoff->strike() - Si;
                RHS = temp - (1 - dividendDiscount * cumNormalDist(-d1)) * Si / Q;
                bi = -dividendDiscount * cumNormalDist(-d1) * (1 - 1 / Q) -
                     (1 + dividendDiscount * cumNormalDist.derivative(-d1) / std::sqrt(variance)) / Q;
                while (std::fabs(LHS - RHS) / payoff->strike() > tolerance)
                {
                    QL_REQUIRE(++iter <= maxIterations, "Barone-Adesi-Whaley critical-price iteration "
                                                        "failed to converge after "
                                                            << maxIterations << " steps");
                    Si = (payoff->strike() - RHS + bi * Si) / (1 + bi);
                    forwardSi = Si * dividendDiscount / riskFreeDiscount;
                    d1 = (std::log(forwardSi / payoff->strike()) + 0.5 * variance) / std::sqrt(variance);
                    LHS = payoff->strike() - Si;
                    Real temp2 = blackFormula(payoff->optionType(), payoff->strike(), forwardSi, std::sqrt(variance)) *
                                 riskFreeDiscount;
                    RHS = temp2 - (1 - dividendDiscount * cumNormalDist(-d1)) * Si / Q;
                    bi = -dividendDiscount * cumNormalDist(-d1) * (1 - 1 / Q) -
                         (1 + dividendDiscount * cumNormalDist.derivative(-d1) / std::sqrt(variance)) / Q;
                }
                break;
            default:
                QL_FAIL("unknown option type");
        }

        return Si;
    }

    void BaroneAdesiWhaleyApproximationEngine::calculate() const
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

        // Early exercise of a call is never optimal when q <= 0 and q <= r:
        // in the money, holding is worth at least
        // S*dividendDiscount - K*riskFreeDiscount >= S - K. The mirror image
        // holds for a put when r <= 0 and r <= q. The European value is then
        // exact, at any variance. The put half has to come before
        // criticalPrice(), which rejects a risk-free discount factor above 1.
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
            // At near-zero variance the Newton seed-value formulas below are
            // numerically unstable (n = 2 log(.)/var, h ~ sqrt(var)). The path
            // is then deterministic, so short-circuit to the value of the best
            // exercise time and skip the iterative branch.
            results_.value = detail::bestFixedExercise(*payoff, spot, dividendDiscount, riskFreeDiscount, black).value;
        }
        else
        {
            // early exercise can be optimal
            CumulativeNormalDistribution cumNormalDist;
            Real tolerance = 1e-6;
            Real Sk = criticalPriceCache_(payoff, riskFreeDiscount, dividendDiscount, variance, tolerance);
            Real forwardSk = Sk * dividendDiscount / riskFreeDiscount;
            Real d1 = (std::log(forwardSk / payoff->strike()) + 0.5 * variance) / std::sqrt(variance);
            Real n = 2.0 * std::log(dividendDiscount / riskFreeDiscount) / variance;
            Real K = (!close(riskFreeDiscount, 1.0, 1000)) ?
                         Real(-2.0 * std::log(riskFreeDiscount) / (variance * (1.0 - riskFreeDiscount))) :
                         2.0 / variance;
            Real Q, a;
            switch (payoff->optionType())
            {
                case Option::Call:
                    Q = (-(n - 1.0) + std::sqrt(((n - 1.0) * (n - 1.0)) + 4.0 * K)) / 2.0;
                    a = (Sk / Q) * (1.0 - dividendDiscount * cumNormalDist(d1));
                    if (spot < Sk)
                    {
                        results_.value = black.value() + a * std::pow((spot / Sk), Q);
                    }
                    else
                    {
                        results_.value = spot - payoff->strike();
                    }
                    break;
                case Option::Put:
                    Q = (-(n - 1.0) - std::sqrt(((n - 1.0) * (n - 1.0)) + 4.0 * K)) / 2.0;
                    a = -(Sk / Q) * (1.0 - dividendDiscount * cumNormalDist(-d1));
                    if (spot > Sk)
                    {
                        results_.value = black.value() + a * std::pow((spot / Sk), Q);
                    }
                    else
                    {
                        results_.value = payoff->strike() - spot;
                    }
                    break;
                default:
                    QL_FAIL("unknown option type");
            }
            // the approximation can land just below the European value
            results_.value =
                std::max(results_.value,
                         detail::bestFixedExercise(*payoff, spot, dividendDiscount, riskFreeDiscount, black).value);
        } // end of "early exercise can be optimal"
    }

}
