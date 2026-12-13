/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2006 Warren Chou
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
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/lookback/analyticcontinuouspartialfloatinglookback.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <algorithm>
#include <cmath>
#include <utility>

namespace QuantLib
{

    AnalyticContinuousPartialFloatingLookbackEngine::AnalyticContinuousPartialFloatingLookbackEngine(
        ext::shared_ptr<GeneralizedBlackScholesProcess> process)
    : process_(std::move(process))
    {
        registerWith(process_);
    }

    void AnalyticContinuousPartialFloatingLookbackEngine::calculate() const
    {

        ext::shared_ptr<FloatingTypePayoff> payoff = ext::dynamic_pointer_cast<FloatingTypePayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "Non-floating payoff given");

        Real spot = process_->x0();
        QL_REQUIRE(spot > 0.0, "negative or null underlying");
        // The option is timed from the earliest of the structures' reference dates, before which none of them has run,
        // so the spot is the underlying's there: the risk-free curve's reference date where no structure starts before
        // it, and the date before it from which the others run where they do (#616).
        const Date today = detail::clockStart(*process_);
        const Date& end = arguments_.lookbackPeriodEnd;
        const Date& exercise = arguments_.exercise->lastDate();
        QL_REQUIRE(end >= today, "lookback end date must not be in the past");

        Real eta = 0.0;
        switch (payoff->optionType())
        {
            case Option::Call:
                eta = 1.0;
                break;
            case Option::Put:
                eta = -1.0;
                break;
            default:
                QL_FAIL("Unknown type");
        }

        // The option depends on the curves and the volatility only through the forwards and the variances at the end
        // of the lookback period and at the exercise and the path to the end of the period, so the formulas take each
        // curve's discount factors and the volatility's variances there, each where its own day counter puts the date
        // (#468, #526), rather than flat rates and a flat volatility (#529, #530). The variances are read at the
        // extreme so far.
        Real minmax = arguments_.minmax;
        Real variance1 = detail::blackVarianceOnClock(process_->blackVolatility(), end, minmax);
        Real variance2 = detail::blackVarianceOnClock(process_->blackVolatility(), exercise, minmax);
        // A variance that falls between the dates would be an arbitrage; one that falls by rounding isn't.
        QL_REQUIRE(variance2 >= variance1 * (1.0 - 1.0e-12),
                   "the variance to the exercise (" << variance2 << ") is below the one to the end of the lookback "
                                                    << "period (" << variance1 << ")");
        variance2 = std::max(variance2, variance1);
        Market market = {spot,
                         minmax,
                         arguments_.lambda,
                         detail::discountOnClock(process_->riskFreeRate(), end),
                         detail::discountOnClock(process_->riskFreeRate(), exercise),
                         detail::discountOnClock(process_->dividendYield(), end),
                         detail::discountOnClock(process_->dividendYield(), exercise),
                         variance1,
                         variance2};
        results_.value = A(eta, market);
    }

    // Haug's formula on a flat market in variance time, whose rates are 0, whose volatility is 1 and whose times are
    // the variances V1 and V2. Over the lookback period the drift per unit of variance is the one that gives the
    // forward at its end, b - 1/2 with b the carry to the end of the period over the variance to it. After the period
    // the market's log-forward to the exercise is the flat market's plus delta = c2 - b V2, with c2 the carry to the
    // exercise; the payoff is homogeneous, (S - lambda m)+ = e^delta (S e^-delta - lambda e^-delta m)+, so the option
    // is e^delta times the flat market's with lambda e^-delta. Where the drift per unit of variance is constant over
    // the period the option is the same on both markets, and the formulas are exact. Each of the flat market's terms
    // is written here with the market's forwards F1 and F2 at the two dates; on a flat market they are the terms as
    // they were.
    Real AnalyticContinuousPartialFloatingLookbackEngine::A(Real eta, const Market& market) const
    {
        const Real V1 = market.variance1, V2 = market.variance2, W = V2 - V1;
        if (V1 < QL_EPSILON)
            return periodWithoutVariance(eta, market);

        const Real spot = market.spot, minmax = market.minmax, lambda = market.lambda;
        const Real F1 = spot * market.dividend1 / market.riskFree1;
        const Real F2 = spot * market.dividend2 / market.riskFree2;
        const Real carry = std::log(market.dividend1 / market.riskFree1) / V1;
        const Real x = 2.0 * carry;
        const Real delta = std::log(market.dividend2 / market.riskFree2) - carry * V2;
        const bool fullLookbackPeriod = W == 0.0;

        const Real sd1 = std::sqrt(V1), sd2 = std::sqrt(V2), sdW = std::sqrt(W);
        const Real ls = std::log(spot / minmax);
        const Real d1 = (ls + (carry + 0.5) * V2) / sd2;
        const Real d2 = d1 - sd2;
        Real e1 = 0, e2 = 0;
        if (!fullLookbackPeriod)
        {
            e1 = (carry + 0.5) * sdW;
            e2 = e1 - sdW;
        }
        const Real f1 = (ls + (carry + 0.5) * V1) / sd1;
        const Real f2 = f1 - sd1;

        BivariateCumulativeNormalDistributionWe04DP cnbn1(1), cnbn2(0), cnbn3(-1);
        if (!fullLookbackPeriod)
        {
            cnbn1 = BivariateCumulativeNormalDistributionWe04DP(std::sqrt(V1 / V2));
            cnbn2 = BivariateCumulativeNormalDistributionWe04DP(-std::sqrt(W / V2));
            cnbn3 = BivariateCumulativeNormalDistributionWe04DP(-std::sqrt(V1 / V2));
        }

        // The value over the exercise's risk-free discount factor for a lambda of e^(delta + l1): the flat market's
        // option with lambda e^l1, times e^delta. Its reflected terms are powers times normal probabilities; the powers
        // grow as V2 b^2 where the probabilities fall as fast, so they are multiplied through their logarithms.
        const auto undiscounted = [&](Real l1, Real logPowerS, Real logPowerL)
        {
            const Real lambdaHere = std::exp(delta + l1);
            const Real g1 = l1 / sd2;

            Real n1 = f_(eta * (d1 - g1));
            Real n2 = f_(eta * (d2 - g1));

            Real n4 = 0, n5 = 0, n6 = 0, n7 = 0, g2 = 0;
            if (!fullLookbackPeriod)
            {
                g2 = l1 / sdW;
                n5 = cnbn2(-eta * (d1 - g1), eta * (e1 - g2));
                n6 = cnbn3(eta * -f2, eta * (d2 - g1));
                n7 = f_(eta * (e2 - g2));
            }
            Real n8 = f_(-eta * f1);

            // The terms divided by x cancel at no carry, where this takes the limit of their ratio:
            // the derivative of their combined numerator with respect to x at zero.
            Real reflected;
            if (std::fabs(x) < 1.0e-8)
            {
                Real n3 = cnbn1(eta * (-f1 + x * sd1), eta * (-d1 + x * sd2 - g1));
                if (!fullLookbackPeriod)
                    n4 = cnbn2(-eta * (d1 + g1), eta * (e1 + g2));
                else
                    n4 = f_(-eta * (d1 + g1));
                // The derivative of a bivariate normal probability M(h, k; rho) along (dh, dk).
                const auto derivative = [this](Real h, Real k, Real dh, Real dk, Real rho)
                {
                    if (rho == 1.0)
                        return h < k ? Real(f_.derivative(h) * dh) : Real(f_.derivative(k) * dk);
                    if (rho == -1.0)
                        return h + k > 0.0 ? Real(f_.derivative(h) * dh + f_.derivative(k) * dk) : Real(0.0);
                    // With the boundary today an argument can be infinite, and then rho is 0.
                    if (rho == 0.0)
                        return f_.derivative(h) * f_(k) * dh + f_.derivative(k) * f_(h) * dk;
                    const Real z = std::sqrt((1.0 - rho) * (1.0 + rho));
                    return f_.derivative(h) * f_((k - rho * h) / z) * dh +
                           f_.derivative(k) * f_((h - rho * k) / z) * dk;
                };
                const Real a = sd2;
                const Real u = sd1;
                const Real v = sdW;
                const Real dn3 = derivative(-eta * f1, eta * (-d1 - g1), eta * u / 2.0, eta * a / 2.0, u / a);
                Real ratio = -ls * n3 + dn3 - (a * a / 2.0 + l1) * n4;
                if (fullLookbackPeriod)
                {
                    ratio -= -eta * a / 2.0 * f_.derivative(d1 + g1);
                }
                else
                {
                    const Real dn7 = eta * v / 2.0 * f_.derivative(e2 - g2);
                    const Real dn8 = -eta * u / 2.0 * f_.derivative(f1);
                    ratio -= derivative(-eta * (d1 + g1), eta * (e1 + g2), -eta * a / 2.0, eta * v / 2.0, -v / a);
                    ratio -= u * u / 2.0 * n7 * n8 + dn7 * n8 + n7 * dn8;
                }
                reflected = lambdaHere * spot * ratio;
            }
            else
            {
                Real powerS = powerTimesM(cnbn1, logPowerS, eta * (-f1 + x * sd1), eta * (-d1 + x * sd2 - g1));
                Real powerL = fullLookbackPeriod ? powerTimesN(logPowerL, -eta * (d1 + g1)) :
                                                   powerTimesM(cnbn2, logPowerL, -eta * (d1 + g1), eta * (e1 + g2));
                reflected = lambdaHere * (powerS - powerL - F1 * n7 * n8) / x;
            }

            // Over the full period n5, n6 and n7 are 0.
            return eta * (F2 * n1 - lambdaHere * minmax * n2 + reflected + F2 * n5 + lambdaHere * minmax * n6 -
                          lambdaHere * F1 * n7 * n8);
        };

        const Real l1 = std::log(lambda) - delta;
        // Over the full period, with lambda e^-delta on the far side of 1 (below it for a call, above it for a put),
        // the payoff can't be out of the money, and the formulas don't hold. The payoff is linear there: a call pays
        // the underlying less lambda times the minimum, whose expectation is the forward less the call's with
        // lambda e^-delta at 1, and a put lambda times the maximum less the underlying.
        const bool linear = fullLookbackPeriod && eta * l1 < 0.0;
        const Real l1Formula = linear ? 0.0 : l1;
        // the flat market's spot times (spot / minmax)^-x, and its spot times its forward to the exercise over the spot
        // times lambda^x, as logarithms
        const Real logPowerS = std::log(spot) - x * ls;
        const Real logPowerL = std::log(spot) + carry * V2 + x * l1Formula;
        if (std::max(std::fabs(logPowerS), std::fabs(logPowerL)) > 0.5 / QL_EPSILON)
            return periodWithoutVariance(eta, market);
        Real value = undiscounted(l1Formula, logPowerS, logPowerL);
        if (linear)
            return market.riskFree2 * (eta * (F2 - lambda * F1) + lambda * std::exp(-delta) * value);
        return market.riskFree2 * value;
    }

    // With no variance over the lookback period the underlying follows its forward through it, taken at the period's
    // ends, so the extreme is the extreme so far, the spot or the forward at the end of the period, whichever is
    // lowest for a call or highest for a put: a vanilla option struck at lambda times it.
    Real AnalyticContinuousPartialFloatingLookbackEngine::periodWithoutVariance(Real eta, const Market& market) const
    {
        Real F1 = market.spot * market.dividend1 / market.riskFree1;
        Real F2 = market.spot * market.dividend2 / market.riskFree2;
        Real extreme =
            eta > 0.0 ? std::min({market.minmax, market.spot, F1}) : std::max({market.minmax, market.spot, F1});
        return blackFormula(eta > 0.0 ? Option::Call : Option::Put, market.lambda * extreme, F2,
                            std::sqrt(market.variance2 - market.variance1), market.riskFree2);
    }

    // exp(logPower) * M(a, b), multiplied through the logarithm of M where M is below 0.1 and the power above 100, so
    // that it stays finite where the power overflows and M underflows (as in AnalyticPartialTimeBarrierOptionEngine).
    Real AnalyticContinuousPartialFloatingLookbackEngine::powerTimesM(
        const BivariateCumulativeNormalDistributionWe04DP& M, Real logPower, Real a, Real b) const
    {
        Real m = M(a, b);
        Real power = std::exp(logPower);
        return power <= 100.0 || m >= 0.1 ? Real(power * m) : Real(std::exp(logPower + M.logValue(a, b)));
    }

    // exp(logPower) * N(a), in the same way
    Real AnalyticContinuousPartialFloatingLookbackEngine::powerTimesN(Real logPower, Real a) const
    {
        Real n = f_(a);
        Real power = std::exp(logPower);
        return power <= 100.0 || n >= 0.1 ? Real(power * n) : Real(std::exp(logPower + f_.logValue(a)));
    }
}
