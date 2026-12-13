/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2014 Master IMAFA - Polytech'Nice Sophia - Université de Nice Sophia Antipolis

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
#include <ql/math/distributions/bivariatenormaldistribution.hpp>
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/pricingengines/barrier/analyticpartialtimebarrieroptionengine.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <algorithm>
#include <cmath>
#include <utility>

namespace QuantLib
{

    namespace
    {
        // An end window's reflected terms are powers exp(nu a) times bivariate normals of about exp(-nu a), multiplied
        // through their logarithms (powerTimesM). Where the drift per unit of variance over the window, nu, is large,
        // both logarithms are about 2 V1 nu^2 and cancel to a moderate value, so a rounding of epsilon in either is a
        // relative error of about 2 V1 nu^2 epsilon in the term. The terms are then of the order of 1 / nu of the
        // price, and so is the error of taking the window without its variance. Against the definition, on a spot of
        // 100 with V1 = 0.02 and the rate less the dividend yield from -0.3 to 0.5, the two errors crossed where the
        // logarithms reach 0.2 / epsilon to 0.6 / epsilon, at up to 1.5e-7; beyond it the terms soon lose all their
        // digits.
        bool reflectedTermsLoseTheirDigits(Real logPower, Real logPower1)
        {
            return std::max(std::fabs(logPower), std::fabs(logPower1)) > 0.5 / QL_EPSILON;
        }
    }

    AnalyticPartialTimeBarrierOptionEngine::AnalyticPartialTimeBarrierOptionEngine(
        ext::shared_ptr<GeneralizedBlackScholesProcess> process)
    : process_(std::move(process))
    {
        registerWith(process_);
    }

    Real AnalyticPartialTimeBarrierOptionEngine::calculate(PartialTimeBarrierOption::arguments& arguments,
                                                           const ext::shared_ptr<PlainVanillaPayoff>& payoff,
                                                           const Market& market) const
    {
        Barrier::Type barrierType = arguments.barrierType;
        PartialBarrier::Range barrierRange = arguments.barrierRange;
        Real barrier = arguments.barrier;
        Real strike = payoff->strike();

        switch (barrierType)
        {
            case Barrier::DownOut:
                switch (barrierRange)
                {
                    case PartialBarrier::Start:
                        return CA(1, barrier, strike, market);
                    case PartialBarrier::EndB1:
                        return CoB1(barrier, strike, market);
                    case PartialBarrier::EndB2:
                        return CoB2(Barrier::DownOut, barrier, strike, market);
                    default:
                        QL_FAIL("invalid barrier range");
                }
                break;

            case Barrier::DownIn:
                switch (barrierRange)
                {
                    case PartialBarrier::Start:
                        return CIA(1, barrier, strike, market);
                    case PartialBarrier::EndB1:
                    case PartialBarrier::EndB2:
                        QL_FAIL("Down-and-in partial-time end barrier is not implemented");
                    default:
                        QL_FAIL("invalid barrier range");
                }
                break;

            case Barrier::UpOut:
                switch (barrierRange)
                {
                    case PartialBarrier::Start:
                        return CA(-1, barrier, strike, market);
                    case PartialBarrier::EndB1:
                        return CoB1(barrier, strike, market);
                    case PartialBarrier::EndB2:
                        return CoB2(Barrier::UpOut, barrier, strike, market);
                    default:
                        QL_FAIL("invalid barrier range");
                }
                break;

            case Barrier::UpIn:
                switch (barrierRange)
                {
                    case PartialBarrier::Start:
                        return CIA(-1, barrier, strike, market);
                    case PartialBarrier::EndB1:
                    case PartialBarrier::EndB2:
                        QL_FAIL("Up-and-in partial-time end barrier is not implemented");
                    default:
                        QL_FAIL("invalid barrier range");
                }
                break;
            default:
                QL_FAIL("unknown barrier type");
        }
    }

    void AnalyticPartialTimeBarrierOptionEngine::calculate() const
    {
        ext::shared_ptr<PlainVanillaPayoff> payoff = ext::dynamic_pointer_cast<PlainVanillaPayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-plain payoff given");
        QL_REQUIRE(payoff->strike() > 0.0, "strike must be positive");

        Real spot = process_->x0();
        QL_REQUIRE(spot > 0.0, "negative or null underlying given");
        // The option is timed from the earliest of the structures' reference dates, before which none of them has run,
        // so the spot is the underlying's there: the risk-free curve's reference date where no structure starts before
        // it, and the date before it from which the others run where they do (#616).
        const Date today = detail::clockStart(*process_);
        const Date& cover = arguments_.coverEventDate;
        const Date& exercise = arguments_.exercise->lastDate();
        // Part of a window would be in the past, where the engine can't know the path.
        QL_REQUIRE(cover >= today, "cover event date has passed");
        // A window that starts today watches today's spot, so a spot past the barrier has hit it already: the Start
        // window, and EndB2 with the cover date today. EndB1 is hit from either side, so only by a spot on the barrier.
        // As in AnalyticBarrierEngine, a spot on the barrier passes, and a knock-out there is worth 0.
        if (arguments_.barrierRange == PartialBarrier::Start ||
            (arguments_.barrierRange == PartialBarrier::EndB2 && cover == today))
        {
            bool down = arguments_.barrierType == Barrier::DownIn || arguments_.barrierType == Barrier::DownOut;
            QL_REQUIRE(down ? spot >= arguments_.barrier : spot <= arguments_.barrier, "barrier touched");
        }

        // The option depends on the curves and the volatility only through the forwards and the variances at the two
        // dates and the path in between, so the formulas take each curve's discount factors and the volatility's
        // variances there, each where its own day counter puts the date (#468, #526), rather than flat rates and a
        // flat volatility (#529, #530). The variances are read at the option's own strike: a put's too, though it is
        // priced as a call struck elsewhere.
        Real strike = payoff->strike();
        Real variance1 = detail::blackVarianceOnClock(process_->blackVolatility(), cover, strike);
        Real variance2 = detail::blackVarianceOnClock(process_->blackVolatility(), exercise, strike);
        // A variance that falls between the dates would be an arbitrage; one that falls by rounding isn't.
        QL_REQUIRE(variance2 >= variance1 * (1.0 - 1.0e-12),
                   "the variance to the exercise (" << variance2 << ") is below the one to the cover date ("
                                                    << variance1 << ")");
        variance2 = std::max(variance2, variance1);
        Market market = {spot,
                         detail::discountOnClock(process_->riskFreeRate(), cover),
                         detail::discountOnClock(process_->riskFreeRate(), exercise),
                         detail::discountOnClock(process_->dividendYield(), cover),
                         detail::discountOnClock(process_->dividendYield(), exercise),
                         variance1,
                         variance2};

        auto getSymmetricBarrierType = [](Barrier::Type barrierType) -> Barrier::Type
        {
            if (barrierType == Barrier::UpIn)
                return Barrier::DownIn;
            if (barrierType == Barrier::DownIn)
                return Barrier::UpIn;
            if (barrierType == Barrier::UpOut)
                return Barrier::DownOut;
            return Barrier::UpOut;
        };

        auto tmp_arguments_ = arguments_;
        if (payoff->optionType() == Option::Put)
        {
            // The put is K / S times the call on the exchanged curves, struck at S^2 / K with the barrier at S^2 / H,
            // on the same variances. S (S / H) rather than S^2 / H, which can round away from S: a spot on the barrier
            // must stay on it. The strike goes through the same expression, so that rounding can't move it past the
            // barrier or off it.
            Real callStrike = spot * (spot / payoff->strike());
            ext::shared_ptr<PlainVanillaPayoff> callPayoff =
                ext::make_shared<PlainVanillaPayoff>(Option::Call, callStrike);
            tmp_arguments_.barrierType = getSymmetricBarrierType(arguments_.barrierType);
            tmp_arguments_.barrier = spot * (spot / arguments_.barrier);
            tmp_arguments_.payoff = callPayoff;
            std::swap(market.riskFree1, market.dividend1);
            std::swap(market.riskFree2, market.dividend2);

            results_.value = payoff->strike() / spot * calculate(tmp_arguments_, callPayoff, market);
        }
        else
            results_.value = calculate(tmp_arguments_, payoff, market);
    }

    // Haug's arguments on the market's forwards and variances. With x the logarithm of the underlying over the spot,
    // m1 and m2 its means at the two dates, h and k those of the barrier and the strike, and V1 and V2 the variances:
    // d1 = (m2 + V2 - k) / sqrt(V2), e1 = (m1 + V1 - h) / sqrt(V1), g1 = (m2 + V2 - h) / sqrt(V2), each less its
    // standard deviation for d2, e2 and g2, and the correlation sqrt(V1 / V2). The reflected terms are the same with
    // m1 and m2 moved by an offset a, weighted by exp(nu a) and, under the share measure, exp((nu + 1) a), where nu is
    // the drift per unit of variance over the window the barrier is watched in. A start window's a is 2 h. An end
    // window's is 2 h + 2 (nu V1 - m1): conditioned on x at the cover date, the reflection over the window weighs the
    // reflected path by exp(2 nu (h - x)), and over x's distribution that moves its mean. Where the drift per unit of
    // variance is the same over both spans, nu V1 is m1, and both are Haug's terms with flat rates and volatility.
    AnalyticPartialTimeBarrierOptionEngine::Terms
    AnalyticPartialTimeBarrierOptionEngine::terms(Real barrier, Real strike, const Market& market, bool endWindow) const
    {
        Real h = std::log(barrier / market.spot), k = std::log(strike / market.spot);
        // the logarithms of the forwards over the spot at each date, and of the one at the exercise over the one at
        // the cover date, from the discount factors between the dates
        Real c1 = std::log(market.dividend1 / market.riskFree1);
        Real c2 = std::log(market.dividend2 / market.riskFree2);
        Real c12 = std::log((market.dividend2 / market.dividend1) * (market.riskFree1 / market.riskFree2));
        Real v1 = market.variance1, v2 = market.variance2;
        Real s1 = std::sqrt(v1), s2 = std::sqrt(v2);

        // The drift per unit of variance over the watched window, and the offset of the reflected terms less h.
        Real nu, offsetLessH;
        if (endWindow)
        {
            // (m2 - m1) / (V2 - V1) and h + 2 (nu V1 - m1), with the halves of the variances cancelled
            Real perVariance = c12 / (v2 - v1);
            nu = perVariance - 0.5;
            offsetLessH = h - 2.0 * c1 + 2.0 * v1 * perVariance;
        }
        else
        {
            nu = c1 / v1 - 0.5;
            offsetLessH = h;
        }
        Real offset = offsetLessH + h;

        Terms t;
        t.d1 = (c2 - k + 0.5 * v2) / s2;
        t.d2 = t.d1 - s2;
        t.e1 = (c1 - h + 0.5 * v1) / s1;
        t.e2 = t.e1 - s1;
        // e1 with m1 moved by the offset, with the logarithms added first: at V1 = 0 both terms are infinite.
        t.e3 = (c1 + offsetLessH + 0.5 * v1) / s1;
        t.e4 = t.e3 - s1;
        t.f1 = (c2 + offset - k + 0.5 * v2) / s2;
        t.f2 = t.f1 - s2;
        t.g1 = (c2 - h + 0.5 * v2) / s2;
        t.g2 = t.g1 - s2;
        t.g3 = (c2 + offsetLessH + 0.5 * v2) / s2;
        t.g4 = t.g3 - s2;
        t.rho = s1 / s2;
        t.logPower = nu * offset;
        t.logPower1 = (nu + 1.0) * offset;
        return t;
    }

    Real AnalyticPartialTimeBarrierOptionEngine::CoB2(Barrier::Type barrierType,
                                                      Real barrier,
                                                      Real strike,
                                                      const Market& market) const
    {
        QL_REQUIRE(strike < barrier, "case of strike>barrier is not implemented for OutEnd B2 type");

        if (market.variance2 - market.variance1 < QL_EPSILON)
            return endWindowWithoutVarianceInIt(PartialBarrier::EndB2, barrierType, barrier, strike, market);

        // With no variance to the cover date and the forward there on the barrier, the barrier is hit then. The e
        // terms would be 0 / 0.
        Real h = std::log(barrier / market.spot), c1 = std::log(market.dividend1 / market.riskFree1);
        if (market.variance1 == 0.0 && c1 == h)
            return 0.0;

        Terms t = terms(barrier, strike, market, true);
        // A window whose variance is too small against its drift for the reflected terms is taken without it.
        if (reflectedTermsLoseTheirDigits(t.logPower, t.logPower1))
            return endWindowWithoutVarianceInIt(PartialBarrier::EndB2, barrierType, barrier, strike, market);
        Real S1 = market.spot * market.dividend2, X1 = strike * market.riskFree2;
        auto image = [&](Real x, Real y, Real corr) { return powerTimesM(t.logPower, x, y, corr); };
        auto image1 = [&](Real x, Real y, Real corr) { return powerTimesM(t.logPower1, x, y, corr); };

        Real result;
        switch (barrierType)
        {
            case Barrier::DownOut:
                result = S1 * (M(t.g1, t.e1, t.rho) - image1(t.g3, -t.e3, -t.rho));
                result -= X1 * (M(t.g2, t.e2, t.rho) - image(t.g4, -t.e4, -t.rho));
                return result;

            case Barrier::UpOut:
                result = S1 * (M(-t.g1, -t.e1, t.rho) - image1(-t.g3, t.e3, -t.rho));
                result -= X1 * (M(-t.g2, -t.e2, t.rho) - image(-t.g4, t.e4, -t.rho));
                result -= S1 * (M(-t.d1, -t.e1, t.rho) - image1(t.e3, -t.f1, -t.rho));
                result += X1 * (M(-t.d2, -t.e2, t.rho) - image(t.e4, -t.f2, -t.rho));
                return result;

            default:
                QL_FAIL("invalid barrier type");
        }
    }

    Real AnalyticPartialTimeBarrierOptionEngine::CoB1(Real barrier, Real strike, const Market& market) const
    {
        if (market.variance2 - market.variance1 < QL_EPSILON)
            return endWindowWithoutVarianceInIt(PartialBarrier::EndB1, Barrier::DownOut, barrier, strike, market);

        // With no variance to the cover date and the forward there on the barrier, the barrier is hit then. The e
        // terms would be 0 / 0.
        Real h = std::log(barrier / market.spot), c1 = std::log(market.dividend1 / market.riskFree1);
        if (market.variance1 == 0.0 && c1 == h)
            return 0.0;

        Terms t = terms(barrier, strike, market, true);
        // A window whose variance is too small against its drift for the reflected terms is taken without it.
        if (reflectedTermsLoseTheirDigits(t.logPower, t.logPower1))
            return endWindowWithoutVarianceInIt(PartialBarrier::EndB1, Barrier::DownOut, barrier, strike, market);
        Real S1 = market.spot * market.dividend2, X1 = strike * market.riskFree2;
        auto image = [&](Real x, Real y, Real corr) { return powerTimesM(t.logPower, x, y, corr); };
        auto image1 = [&](Real x, Real y, Real corr) { return powerTimesM(t.logPower1, x, y, corr); };

        Real result;
        if (strike > barrier)
        {
            result = S1 * (M(t.d1, t.e1, t.rho) - image1(t.f1, -t.e3, -t.rho));
            result -= X1 * (M(t.d2, t.e2, t.rho) - image(t.f2, -t.e4, -t.rho));
            return result;
        }
        else
        {
            result = S1 * (M(-t.g1, -t.e1, t.rho) - image1(-t.g3, t.e3, -t.rho));
            result -= X1 * (M(-t.g2, -t.e2, t.rho) - image(-t.g4, t.e4, -t.rho));
            result -= S1 * (M(-t.d1, -t.e1, t.rho) - image1(-t.f1, t.e3, -t.rho));
            result += X1 * (M(-t.d2, -t.e2, t.rho) - image(-t.f2, t.e4, -t.rho));
            result += S1 * (M(t.g1, t.e1, t.rho) - image1(t.g3, -t.e3, -t.rho));
            result -= X1 * (M(t.g2, t.e2, t.rho) - image(t.g4, -t.e4, -t.rho));
            return result;
        }
    }

    // eta = -1: Up-and-In Call
    // eta =  1: Down-and-In Call
    // A put comes here as the equivalent call. The vanilla is CA's, so that a knock-in that isn't hit is worth 0
    // exactly.
    Real AnalyticPartialTimeBarrierOptionEngine::CIA(Integer eta, Real barrier, Real strike, const Market& market) const
    {
        return vanilla(strike, market) - CA(eta, barrier, strike, market);
    }

    Real AnalyticPartialTimeBarrierOptionEngine::CA(Integer eta, Real barrier, Real strike, const Market& market) const
    {
        // Partial-Time-Start- OUT  Call Option calculation
        // With no variance to the cover date the underlying follows its forward over the window, taken at its ends:
        // from the spot to the forward at the cover date. A spot on the barrier hits it now.
        if (market.variance1 < QL_EPSILON)
        {
            Real forward1 = market.spot * (market.dividend1 / market.riskFree1);
            Real low = std::min(market.spot, forward1), high = std::max(market.spot, forward1);
            bool hit = eta == 1 ? low <= barrier : high >= barrier;
            return hit ? 0.0 : vanilla(strike, market);
        }

        Terms t = terms(barrier, strike, market, false);
        auto image = [&](Real x, Real y, Real corr) { return powerTimesM(t.logPower, x, y, corr); };
        auto image1 = [&](Real x, Real y, Real corr) { return powerTimesM(t.logPower1, x, y, corr); };

        Real result;
        result = market.spot * market.dividend2;
        result *= (M(t.d1, eta * t.e1, eta * t.rho) - image1(t.f1, eta * t.e3, eta * t.rho));
        result -=
            (strike * market.riskFree2 * (M(t.d2, eta * t.e2, eta * t.rho) - image(t.f2, eta * t.e4, eta * t.rho)));
        return result;
    }

    // An end window with no variance in it: the underlying follows its forward from the cover date, taken at the
    // window's ends, from x1 to x1 + c12 in logarithms over the spot, with x1 its logarithm at the cover date. The
    // window is passed where x1 is above L = h - min(c12, 0), for a down barrier, or below U = h - max(c12, 0), for an
    // up one, and B1 where it is either, as B1 is hit from either side. The payoff is then the call on the forward
    // from x1, worth paying where x1 is above k - c12; over x1 above y it is worth piece(y).
    Real AnalyticPartialTimeBarrierOptionEngine::endWindowWithoutVarianceInIt(
        PartialBarrier::Range range, Barrier::Type barrierType, Real barrier, Real strike, const Market& market) const
    {
        Real h = std::log(barrier / market.spot), k = std::log(strike / market.spot);
        Real c1 = std::log(market.dividend1 / market.riskFree1);
        Real c12 = std::log((market.dividend2 / market.dividend1) * (market.riskFree1 / market.riskFree2));
        Real lower = h - std::min(c12, Real(0.0)), upper = h - std::max(c12, Real(0.0)), paid = k - c12;

        if (market.variance1 < QL_EPSILON)
        {
            // No variance at all: the forward at the cover date decides.
            bool passed = range == PartialBarrier::EndB1  ? c1 > lower || c1 < upper :
                          barrierType == Barrier::DownOut ? c1 > lower :
                                                            c1 < upper;
            return passed ? vanilla(strike, market) : Real(0.0);
        }

        Real s1 = std::sqrt(market.variance1);
        CumulativeNormalDistribution N;
        auto piece = [&](Real y)
        {
            y = std::max(y, paid);
            return market.spot * market.dividend2 * N((c1 + 0.5 * market.variance1 - y) / s1) -
                   strike * market.riskFree2 * N((c1 - 0.5 * market.variance1 - y) / s1);
        };
        Real below = piece(paid) - piece(upper);
        if (range == PartialBarrier::EndB1)
            return piece(lower) + below;
        return barrierType == Barrier::DownOut ? piece(lower) : below;
    }

    // The call's value without a barrier: the formulas' terms without the barrier, as CA's are.
    Real AnalyticPartialTimeBarrierOptionEngine::vanilla(Real strike, const Market& market) const
    {
        Real S1 = market.spot * market.dividend2, X1 = strike * market.riskFree2;
        if (market.variance2 < QL_EPSILON)
            return std::max(S1 - X1, Real(0.0));
        Real s2 = std::sqrt(market.variance2);
        Real d1 =
            (std::log(market.dividend2 / market.riskFree2) - std::log(strike / market.spot) + 0.5 * market.variance2) /
            s2;
        CumulativeNormalDistribution N;
        return S1 * N(d1) - X1 * N(d1 - s2);
    }

    Real AnalyticPartialTimeBarrierOptionEngine::M(Real a, Real b, Real rho) const
    {
        BivariateCumulativeNormalDistribution CmlNormDist(rho);
        return CmlNormDist(a, b);
    }

    // exp(logPower) * M(a, b; rho). logValue is within about 1e-14 of M however small M is, at about 30 times its
    // cost. Where M is 0.1 or more, M itself is that close. Below 0.1 its absolute error is at most about 1e-16, and
    // the product's error is the power times it, so up to a power of 100 the product is within about 1e-14 of the
    // term's prefactor. So where M is below 0.1 and the power above 100, which takes a low volatility or a distant
    // barrier, the product goes through logs, and it stays finite where the power overflows and M underflows.
    Real AnalyticPartialTimeBarrierOptionEngine::powerTimesM(Real logPower, Real a, Real b, Real rho) const
    {
        BivariateCumulativeNormalDistribution f(rho);
        Real m = f(a, b);
        Real power = std::exp(logPower);
        return power <= 100.0 || m >= 0.1 ? Real(power * m) : Real(std::exp(logPower + f.logValue(a, b)));
    }

}
