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
#include <ql/pricingengines/lookback/analyticcontinuouspartialfixedlookback.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <algorithm>
#include <cmath>
#include <utility>

namespace QuantLib
{

    AnalyticContinuousPartialFixedLookbackEngine::AnalyticContinuousPartialFixedLookbackEngine(
        ext::shared_ptr<GeneralizedBlackScholesProcess> process)
    : process_(std::move(process))
    {
        registerWith(process_);
    }

    void AnalyticContinuousPartialFixedLookbackEngine::calculate() const
    {

        ext::shared_ptr<PlainVanillaPayoff> payoff = ext::dynamic_pointer_cast<PlainVanillaPayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "Non-plain payoff given");

        Real spot = process_->x0();
        QL_REQUIRE(spot > 0.0, "negative or null underlying");
        // The option is timed from the earliest of the structures' reference dates, before which none of them has run,
        // so the spot is the underlying's there: the risk-free curve's reference date where no structure starts before
        // it, and the date before it from which the others run where they do (#616).
        const Date today = detail::clockStart(*process_);
        const Date& start = arguments_.lookbackPeriodStart;
        const Date& exercise = arguments_.exercise->lastDate();
        QL_REQUIRE(start >= today, "lookback start date must not be in the past");

        Real eta = 0.0;
        switch (payoff->optionType())
        {
            case Option::Call:
                QL_REQUIRE(payoff->strike() >= 0.0, "Strike must be positive or null");
                eta = 1.0;
                break;
            case Option::Put:
                QL_REQUIRE(payoff->strike() > 0.0, "Strike must be positive");
                eta = -1.0;
                break;
            default:
                QL_FAIL("Unknown type");
        }

        // The option depends on the curves and the volatility only through the forwards and the variances at the
        // start of the lookback period and at the exercise and the path in between, so the formulas take each curve's
        // discount factors and the volatility's variances there, each where its own day counter puts the date (#468,
        // #526), rather than flat rates and a flat volatility (#529, #530). The variances are read at the strike.
        Real strike = payoff->strike();
        Real variance1 = detail::blackVarianceOnClock(process_->blackVolatility(), start, strike);
        Real variance2 = detail::blackVarianceOnClock(process_->blackVolatility(), exercise, strike);
        // A variance that falls between the dates would be an arbitrage; one that falls by rounding isn't.
        QL_REQUIRE(variance2 >= variance1 * (1.0 - 1.0e-12),
                   "the variance to the exercise (" << variance2 << ") is below the one to the start of the lookback "
                                                    << "period (" << variance1 << ")");
        variance2 = std::max(variance2, variance1);
        Market market = {spot,
                         strike,
                         detail::discountOnClock(process_->riskFreeRate(), start),
                         detail::discountOnClock(process_->riskFreeRate(), exercise),
                         detail::discountOnClock(process_->dividendYield(), start),
                         detail::discountOnClock(process_->dividendYield(), exercise),
                         variance1,
                         variance2};
        results_.value = A(eta, market);
    }

    // Haug's formula on a flat market in variance time, whose rates are 0, whose volatility is 1 and whose times are
    // the variances V1 and V2: over the lookback period the drift per unit of variance is the one that gives the
    // forwards at both of its ends, b - 1/2 with b the carry over the period over its variance, and the spot is
    // S' = F1 exp(-b V1), so that the law of the underlying at the start of the period is the market's too. Where the
    // drift per unit of variance is constant over the period the option is the same on both markets, and the formulas
    // are exact. Each of the flat market's terms is written here with the market's forwards F1 and F2 at the two
    // dates; on a flat market they are the terms as they were.
    Real AnalyticContinuousPartialFixedLookbackEngine::A(Real eta, const Market& market) const
    {
        const Real V1 = market.variance1, V2 = market.variance2, W = V2 - V1;
        if (W < QL_EPSILON)
            return periodWithoutVariance(eta, market);

        const Real strike = market.strike;
        const Real F1 = market.spot * market.dividend1 / market.riskFree1;
        const Real F2 = market.spot * market.dividend2 / market.riskFree2;
        const Real growth = std::log((market.dividend2 / market.dividend1) * (market.riskFree1 / market.riskFree2));
        const Real carry = growth / W;
        const Real x = 2.0 * carry;

        const Real sd1 = std::sqrt(V1), sd2 = std::sqrt(V2), sdW = std::sqrt(W);
        const Real lf1 = std::log(F1 / strike);
        const Real d1 = (std::log(F2 / strike) + 0.5 * V2) / sd2;
        const Real d2 = d1 - sd2;
        const Real e1 = (carry + 0.5) * sdW;
        const Real e2 = e1 - sdW;

        // With the boundary today and the strike at the spot this is 0/0. Its limit is 0, and there the value
        // doesn't depend on it, as it cancels between the terms.
        Real f1 = 0.0;
        if (V1 > 0.0 || lf1 != 0.0)
        {
            f1 = (lf1 + 0.5 * V1) / sd1;
        }
        Real f2 = f1 - sd1;

        // the flat market's spot over the strike, as a logarithm
        const Real ls = lf1 - carry * V1;
        // The reflected term's power, (S' / K)^-x, times S', as a logarithm. It grows as V1 b^2 and its normal
        // probability falls as fast, so they are multiplied through their logarithms. A call struck at 0 pays the
        // maximum, and has no such term: as the strike goes to 0 the power goes to 0 or to infinity, and its
        // probability to 0 faster than any power of the strike.
        const bool struckAtZero = strike == 0.0;
        const Real logPower = struckAtZero ? Real(0.0) : Real(ls * (1.0 - x) + std::log(strike));
        if (std::fabs(logPower) > 0.5 / QL_EPSILON)
            return periodWithoutVariance(eta, market);

        Real n1 = f_(eta * d1);
        Real n2 = f_(eta * d2);

        BivariateCumulativeNormalDistributionWe04DP cnbn1(-std::sqrt(V1 / V2)), cnbn2(std::sqrt(W / V2)),
            cnbn3(-std::sqrt(W / V2));

        Real n4 = cnbn2(eta * e1, eta * d1);
        Real n5 = cnbn3(-eta * e1, eta * d1);
        Real n6 = cnbn1(eta * f2, -eta * d2);
        Real n7 = f_(eta * f1);
        Real n8 = f_(-eta * e2);

        // The terms divided by x cancel at no carry, where this takes the limit of their ratio:
        // the derivative of their combined numerator with respect to x at zero.
        Real reflected;
        if (std::fabs(x) < 1.0e-8)
        {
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
                return f_.derivative(h) * f_((k - rho * h) / z) * dh + f_.derivative(k) * f_((h - rho * k) / z) * dk;
            };
            const Real a = sd2;
            const Real u = sd1;
            const Real v = sdW;
            // The power term's part, which a call struck at 0 hasn't (above): its probability and the normal densities
            // in its derivative are all at an infinite argument there.
            Real powerPart = 0.0;
            if (!struckAtZero)
            {
                const Real n3 = cnbn1(eta * (d1 - x * sd2), eta * (-f1 + x * sd1));
                const Real dn3 = derivative(eta * d1, -eta * f1, -eta * a / 2.0, eta * u / 2.0, -u / a);
                powerPart = ls * n3 - dn3;
            }
            const Real dn4 = derivative(eta * e1, eta * d1, eta * v / 2.0, eta * a / 2.0, v / a);
            const Real dn7 = eta * u / 2.0 * f_.derivative(f1);
            const Real dn8 = -eta * v / 2.0 * f_.derivative(e2);
            reflected = F1 * std::exp(-carry * V1) *
                        (powerPart + a * a / 2.0 * n4 + dn4 - u * u / 2.0 * n7 * n8 - dn7 * n8 - n7 * dn8);
        }
        else
        {
            Real powerTerm =
                struckAtZero ? Real(0.0) : powerTimesM(cnbn1, logPower, eta * (d1 - x * sd2), eta * (-f1 + x * sd1));
            reflected = (-powerTerm + F2 * n4 - F1 * n7 * n8) / x;
        }

        return market.riskFree2 * eta * (F2 * n1 - strike * n2 + reflected - F2 * n5 - strike * n6 + F1 * n7 * n8);
    }

    // With no variance over the lookback period the underlying follows its forward through it, taken at the period's
    // ends, so the extreme is the underlying at the start times the larger, or for a put the smaller, of 1 and the
    // forward's growth over the period: a vanilla option to the start of the period.
    Real AnalyticContinuousPartialFixedLookbackEngine::periodWithoutVariance(Real eta, const Market& market) const
    {
        Real growth = (market.dividend2 / market.dividend1) * (market.riskFree1 / market.riskFree2);
        Real F1 = market.spot * market.dividend1 / market.riskFree1;
        Real extreme = eta > 0.0 ? std::max(growth, Real(1.0)) : std::min(growth, Real(1.0));
        return blackFormula(eta > 0.0 ? Option::Call : Option::Put, market.strike, F1 * extreme,
                            std::sqrt(market.variance1), market.riskFree2);
    }

    // exp(logPower) * M(a, b), multiplied through the logarithm of M where M is below 0.1 and the power above 100, so
    // that it stays finite where the power overflows and M underflows (as in AnalyticPartialTimeBarrierOptionEngine).
    Real AnalyticContinuousPartialFixedLookbackEngine::powerTimesM(const BivariateCumulativeNormalDistributionWe04DP& M,
                                                                   Real logPower,
                                                                   Real a,
                                                                   Real b) const
    {
        Real m = M(a, b);
        Real power = std::exp(logPower);
        return power <= 100.0 || m >= 0.1 ? Real(power * m) : Real(std::exp(logPower + M.logValue(a, b)));
    }
}
