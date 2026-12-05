/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2012 Master IMAFA - Polytech'Nice Sophia - Université de Nice Sophia Antipolis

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
#include <ql/pricingengines/barrier/analytictwoassetbarrierengine.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <cmath>
#include <utility>

namespace QuantLib
{

    AnalyticTwoAssetBarrierEngine::AnalyticTwoAssetBarrierEngine(
        ext::shared_ptr<GeneralizedBlackScholesProcess> process1,
        ext::shared_ptr<GeneralizedBlackScholesProcess> process2,
        Handle<Quote> rho)
    : process1_(std::move(process1)), process2_(std::move(process2)), rho_(std::move(rho))
    {
        registerWith(process1_);
        registerWith(process2_);
        registerWith(rho_);
    }

    void AnalyticTwoAssetBarrierEngine::calculate() const
    {
        ext::shared_ptr<PlainVanillaPayoff> payoff = ext::dynamic_pointer_cast<PlainVanillaPayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-plain payoff given");
        QL_REQUIRE(payoff->strike() > 0.0, "strike must be positive");

        Real spot2 = process2_->x0();
        // option is triggered by S2
        QL_REQUIRE(spot2 > 0.0, "negative or null underlying given");
        QL_REQUIRE(!triggered(spot2), "barrier touched");

        Barrier::Type barrierType = arguments_.barrierType;

        Time T = residualTime();
        // Each structure where its own day counter puts the expiry; times are the first process's risk-free curve's,
        // and the rates and volatilities below are per year of it (#519).
        const Date& from = process1_->riskFreeRate()->referenceDate();
        const Date& expiry = arguments_.exercise->lastDate();
        if (detail::blackVarianceOnClock(process2_->blackVolatility(), from, expiry, payoff->strike()) < QL_EPSILON)
        {
            // The second asset follows its forward, which is monotonic, so it hits the barrier, if at all, now or at
            // expiry. A spot past the barrier was refused above, and one on it hits it now. The first asset's payoff is
            // worth its Black-Scholes value.
            Real forward2 = spot2 * std::exp(costOfCarry2() * T);
            bool down = barrierType == Barrier::DownIn || barrierType == Barrier::DownOut;
            bool hit = spot2 == barrier() || (down ? forward2 <= barrier() : forward2 >= barrier());
            bool knockIn = barrierType == Barrier::DownIn || barrierType == Barrier::UpIn;
            Real vanilla = blackFormula(
                payoff->optionType(), payoff->strike(), underlying1() * std::exp(costOfCarry1() * T),
                std::sqrt(detail::blackVarianceOnClock(process1_->blackVolatility(), from, expiry, payoff->strike())),
                std::exp(-riskFreeRate() * T));
            results_.value = hit == knockIn ? vanilla : 0.0;
            return;
        }

        switch (payoff->optionType())
        {
            case Option::Call:
                switch (barrierType)
                {
                    case Barrier::DownOut:
                        results_.value = A(1, -1) + B(1, -1);
                        break;
                    case Barrier::UpOut:
                        results_.value = A(1, 1) + B(1, 1);
                        break;
                    case Barrier::DownIn:
                        results_.value = call() - (A(1, -1) + B(1, -1));
                        break;
                    case Barrier::UpIn:
                        results_.value = call() - (A(1, 1) + B(1, 1));
                        break;
                }
                break;
            case Option::Put:
                switch (barrierType)
                {
                    case Barrier::DownOut:
                        results_.value = A(-1, -1) + B(-1, -1);
                        break;
                    case Barrier::UpOut:
                        results_.value = A(-1, 1) + B(-1, 1);
                        break;
                    case Barrier::DownIn:
                        results_.value = put() - (A(-1, -1) + B(-1, -1));
                        break;
                    case Barrier::UpIn:
                        results_.value = put() - (A(-1, 1) + B(-1, 1));
                        break;
                }
                break;
            default:
                QL_FAIL("unknown type");
        }
    }

    Real AnalyticTwoAssetBarrierEngine::underlying1() const
    {
        return process1_->x0();
    }

    Real AnalyticTwoAssetBarrierEngine::underlying2() const
    {
        return process2_->x0();
    }

    Real AnalyticTwoAssetBarrierEngine::strike() const
    {
        ext::shared_ptr<PlainVanillaPayoff> payoff = ext::dynamic_pointer_cast<PlainVanillaPayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-plain payoff given");
        return payoff->strike();
    }

    Time AnalyticTwoAssetBarrierEngine::residualTime() const
    {
        return process1_->time(arguments_.exercise->lastDate());
    }

    Volatility AnalyticTwoAssetBarrierEngine::volatility1() const
    {
        return detail::blackVolOnClock(process1_->blackVolatility(), process1_->riskFreeRate()->referenceDate(),
                                       arguments_.exercise->lastDate(), strike(), residualTime());
    }

    Volatility AnalyticTwoAssetBarrierEngine::volatility2() const
    {
        return detail::blackVolOnClock(process2_->blackVolatility(), process1_->riskFreeRate()->referenceDate(),
                                       arguments_.exercise->lastDate(), strike(), residualTime());
    }

    Real AnalyticTwoAssetBarrierEngine::barrier() const
    {
        return arguments_.barrier;
    }

    Real AnalyticTwoAssetBarrierEngine::rho() const
    {
        return rho_->value();
    }

    Rate AnalyticTwoAssetBarrierEngine::riskFreeRate() const
    {
        return process1_->riskFreeRate()->zeroRate(residualTime(), Continuous, NoFrequency);
    }


    Rate AnalyticTwoAssetBarrierEngine::dividendYield1() const
    {
        return detail::zeroRateOnClock(process1_->dividendYield(), process1_->riskFreeRate()->referenceDate(),
                                       arguments_.exercise->lastDate(), residualTime());
    }

    Rate AnalyticTwoAssetBarrierEngine::dividendYield2() const
    {
        return detail::zeroRateOnClock(process2_->dividendYield(), process1_->riskFreeRate()->referenceDate(),
                                       arguments_.exercise->lastDate(), residualTime());
    }

    Rate AnalyticTwoAssetBarrierEngine::costOfCarry1() const
    {
        return riskFreeRate() - dividendYield1();
    }

    Rate AnalyticTwoAssetBarrierEngine::costOfCarry2() const
    {
        return riskFreeRate() - dividendYield2();
    }

    Real AnalyticTwoAssetBarrierEngine::d1() const
    {
        return (std::log(underlying1() / strike()) +
                (mu(costOfCarry1(), volatility1()) + volatility1() * volatility1()) * residualTime()) /
               (volatility1() * std::sqrt(residualTime()));
    }

    Real AnalyticTwoAssetBarrierEngine::d2() const
    {
        return d1() - volatility1() * std::sqrt(residualTime());
    }

    Real AnalyticTwoAssetBarrierEngine::d3() const
    {
        return d1() + (2 * rho() * std::log(barrier() / underlying2())) / (volatility2() * std::sqrt(residualTime()));
    }

    Real AnalyticTwoAssetBarrierEngine::d4() const
    {
        return d2() + (2 * rho() * std::log(barrier() / underlying2())) / (volatility2() * std::sqrt(residualTime()));
    }

    Real AnalyticTwoAssetBarrierEngine::e1() const
    {
        return (std::log(barrier() / underlying2()) -
                (mu(costOfCarry2(), volatility2()) + rho() * volatility1() * volatility2()) * residualTime()) /
               (volatility2() * std::sqrt(residualTime()));
    }

    Real AnalyticTwoAssetBarrierEngine::e2() const
    {
        return e1() + rho() * volatility1() * std::sqrt(residualTime());
    }

    Real AnalyticTwoAssetBarrierEngine::e3() const
    {
        return e1() - (2 * std::log(barrier() / underlying2())) / (volatility2() * std::sqrt(residualTime()));
    }

    Real AnalyticTwoAssetBarrierEngine::e4() const
    {
        return e2() - (2 * std::log(barrier() / underlying2())) / (volatility2() * std::sqrt(residualTime()));
    }

    Real AnalyticTwoAssetBarrierEngine::mu(Real b, Real vol) const
    {
        return b - (vol * vol) / 2;
    }

    Real AnalyticTwoAssetBarrierEngine::call() const
    {
        CumulativeNormalDistribution nd;
        return underlying1() * std::exp(-dividendYield1() * residualTime()) * nd(d1()) -
               strike() * std::exp(-riskFreeRate() * residualTime()) * nd(d2());
    }

    Real AnalyticTwoAssetBarrierEngine::put() const
    {
        CumulativeNormalDistribution nd;
        return strike() * std::exp(-riskFreeRate() * residualTime()) * nd(-d2()) -
               underlying1() * std::exp(-dividendYield1() * residualTime()) * nd(-d1());
    }

    Real AnalyticTwoAssetBarrierEngine::A(Real eta, Real phi) const
    {
        Real S1 = underlying1(), S2 = underlying2();
        Rate b1 = costOfCarry1(), b2 = costOfCarry2();
        Rate r = riskFreeRate();
        Time T = residualTime();
        Real H = barrier(), X = strike();
        Volatility sigma1 = volatility1(), sigma2 = volatility2();
        Real rho = rho_->value();

        Rate mu1 = b1 - sigma1 * sigma1 / 2.0;
        Rate mu2 = b2 - sigma2 * sigma2 / 2.0;

        Real d1 = (std::log(S1 / X) + (mu1 + sigma1 * sigma1) * T) / (sigma1 * std::sqrt(T));
        Real d2 = d1 - sigma1 * std::sqrt(T);
        Real d3 = d1 + (2 * rho * std::log(H / S2)) / (sigma2 * std::sqrt(T));
        Real d4 = d2 + (2 * rho * std::log(H / S2)) / (sigma2 * std::sqrt(T));

        Real e1 = (std::log(H / S2) - (mu2 + rho * sigma1 * sigma2) * T) / (sigma2 * std::sqrt(T));
        Real e2 = e1 + rho * sigma1 * std::sqrt(T);
        Real e3 = e1 - (2 * std::log(H / S2)) / (sigma2 * std::sqrt(T));
        Real e4 = e2 - (2 * std::log(H / S2)) / (sigma2 * std::sqrt(T));

        Real logPower1 = (2 * (mu2 + rho * sigma1 * sigma2) * std::log(H / S2)) / (sigma2 * sigma2);
        Real logPower2 = (2 * mu2 * std::log(H / S2)) / (sigma2 * sigma2);
        Real w =
            eta * S1 * std::exp((b1 - r) * T) *
                (M(eta * d1, phi * e1, -eta * phi * rho) - powerTimesM(logPower1, eta * d3, phi * e3, -eta * phi * rho))

            - eta * X * std::exp(-r * T) *
                  (M(eta * d2, phi * e2, -eta * phi * rho) -
                   powerTimesM(logPower2, eta * d4, phi * e4, -eta * phi * rho));

        return w;
    }

    Real AnalyticTwoAssetBarrierEngine::B(Real, Real) const
    {
        return 0.0;
    }

    Real AnalyticTwoAssetBarrierEngine::M(Real m_a, Real m_b, Real rho) const
    {
        BivariateCumulativeNormalDistribution f(rho);
        return f(m_a, m_b);
    }

    // exp(logPower) * M(a, b; rho). logValue is within about 1e-14 of M however small M is, at about 30 times its cost.
    // Where M is 0.1 or more, M itself is that close. Below 0.1 its absolute error is at most about 1e-16, and the
    // product's error is the power times it, so up to a power of 100 the product is within about 1e-14 of the term's
    // prefactor. So where M is below 0.1 and the power above 100, which takes a low volatility or a distant barrier,
    // the product goes through logs, and it stays finite where the power overflows and M underflows.
    Real AnalyticTwoAssetBarrierEngine::powerTimesM(Real logPower, Real a, Real b, Real rho) const
    {
        BivariateCumulativeNormalDistribution f(rho);
        Real power = std::exp(logPower), m = f(a, b);
        return power <= 100.0 || m >= 0.1 ? Real(power * m) : Real(std::exp(logPower + f.logValue(a, b)));
    }

}
