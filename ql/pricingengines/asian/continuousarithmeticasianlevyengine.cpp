/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2011 Master IMAFA - Polytech'Nice Sophia - Université de Nice Sophia Antipolis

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
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/pricingengines/asian/continuousarithmeticasianlevyengine.hpp>
#include <ql/pricingengines/blackcalculator.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <algorithm>
#include <cmath>
#include <utility>

using namespace std;

namespace QuantLib
{

    namespace
    {
        Real expm1OverX(Real x)
        {
            return x == 0.0 ? 1.0 : std::expm1(x) / x;
        }

        // The variance of the integral over (0, 1) of exp(x t) times a martingale whose
        // log has variance w t, which is 2 int_0^1 int_0^t exp(x (s + t)) expm1(w s) ds dt.
        // Its second moment less its mean squared would cancel at low volatility.
        Real levyVariance(Real x, Real w)
        {
            // The halving below wouldn't end.
            QL_REQUIRE(std::isfinite(x) && std::isfinite(w), "the carry and the variance must be finite");

            Size doublings = 0;
            while (std::fabs(x) + w > 0.5)
            {
                x *= 0.5;
                w *= 0.5;
                ++doublings;
            }

            // With phi(x) = expm1(x) / x, the integral is the divided difference
            // 2 w phi[x, 2 x, 2 x + w].  This sums its complete homogeneous polynomials,
            // which subtract nothing.  All three nodes are at most 1 in size, so 20 terms
            // leave less than a rounding error.  The covariance is phi(x + w) - phi(x),
            // and the doubling needs it for the part across the two halves.
            Real covariance = 0.0, variance = 0.0;
            Real power = 1.0, covariancePolynomial = 1.0, momentPolynomial = 1.0, variancePolynomial = 1.0;
            Real factorial = 2.0;
            for (Size k = 0; k < 20; ++k)
            {
                covariance += covariancePolynomial / factorial;
                variance += variancePolynomial / (factorial * (k + 3));
                power *= x;
                covariancePolynomial = (x + w) * covariancePolynomial + power;
                momentPolynomial = 2.0 * x * momentPolynomial + power;
                variancePolynomial = (2.0 * x + w) * variancePolynomial + momentPolynomial;
                factorial *= k + 3;
            }
            covariance *= w;
            variance *= 2.0 * w;

            // Doubling the interval splits the integral into two triangles and a
            // rectangle, all of them positive, whatever the sign of the carry.
            for (Size i = 0; i < doublings; ++i)
            {
                const Real mean = expm1OverX(x);
                const Real e = std::exp(x), ew = std::exp(w), em1 = std::expm1(w);
                variance =
                    0.25 * ((1.0 + e * e * ew) * variance + e * e * em1 * mean * mean + 2.0 * e * mean * covariance);
                covariance = 0.5 * ((1.0 + e * ew) * covariance + e * em1 * mean);
                x *= 2.0;
                w *= 2.0;
            }
            return variance;
        }
    }

    ContinuousArithmeticAsianLevyEngine::ContinuousArithmeticAsianLevyEngine(
        ext::shared_ptr<GeneralizedBlackScholesProcess> process, Handle<Quote> currentAverage)
    : process_(std::move(process)), currentAverage_(std::move(currentAverage))
    {
        registerWith(process_);
        registerWith(currentAverage_);
    }

    ContinuousArithmeticAsianLevyEngine::ContinuousArithmeticAsianLevyEngine(
        ext::shared_ptr<GeneralizedBlackScholesProcess> process, Handle<Quote> currentAverage, Date startDate)
    : process_(std::move(process)), currentAverage_(std::move(currentAverage)), startDate_(startDate)
    {
        registerWith(process_);
        registerWith(currentAverage_);
    }

    void ContinuousArithmeticAsianLevyEngine::calculate() const
    {
        QL_REQUIRE(arguments_.averageType == Average::Arithmetic, "not an Arithmetic average option");
        QL_REQUIRE(arguments_.exercise->type() == Exercise::European, "not an European Option");

        // Prefer start date from option if available, otherwise use constructor parameter.
        // At least one must be specified.
        Date startDate = (arguments_.startDate != Date()) ? arguments_.startDate : startDate_;
        QL_REQUIRE(startDate != Date(), "start date not provided");

        DayCounter rfdc = process_->riskFreeRate()->dayCounter();
        Real spot = process_->stateVariable()->value();

        // payoff
        ext::shared_ptr<StrikedTypePayoff> payoff = ext::dynamic_pointer_cast<StrikedTypePayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-plain payoff given");

        // original time to maturity
        Date maturity = arguments_.exercise->lastDate();
        Time T = rfdc.yearFraction(startDate, arguments_.exercise->lastDate());
        // Remaining time to maturity, from the clock's start, where the structures start (#557), or from the
        // averaging's start where that is later, a forward start, priced below.
        const Date clockStart = detail::clockStart(*process_);
        const Date now = std::max(clockStart, startDate);
        QL_REQUIRE(maturity >= now, "exercise date (" << maturity
                                                      << ") before the averaging's start or the structures' (" << now
                                                      << ")");
        Time T2 = rfdc.yearFraction(now, arguments_.exercise->lastDate());

        Real strike = payoff->strike();

        // An averaging of no length, which starts on the exercise date, averages the spot on that date, so the option
        // is the European option to it, each structure read as below (#558): the formula divides by the averaging's
        // length, and priced NaN there.
        if (T == 0.0)
        {
            const DiscountFactor riskFreeDiscount = detail::riskFreeDiscountOnClock(*process_, maturity);
            const DiscountFactor dividendDiscount = detail::discountOnClock(process_->dividendYield(), maturity);
            const Real forward = spot * dividendDiscount / riskFreeDiscount;
            // With a strike at or below 0 the payoff is sure, as where the fixings so far cover the strike, below, and
            // Black's formula refuses one below 0 (#614).
            if (strike <= 0.0)
            {
                results_.value = std::max(Real(payoff->optionType()) * (forward - strike), 0.0) * riskFreeDiscount;
                return;
            }
            const Real variance = detail::blackVarianceOnClock(process_->blackVolatility(), maturity, strike);
            results_.value =
                BlackCalculator(payoff->optionType(), strike, forward, std::sqrt(variance), riskFreeDiscount).value();
            return;
        }

        // An averaging that starts after the clock's start is a forward start (#614). Given the spot at its start, the
        // average is Levy's over its own span, on the carry and the variance each structure runs from the start to the
        // expiry, flat over the averaging, as Levy's formula takes them (#619). That spot's mean is the forward to the
        // start and its log-variance the variance to it, so the average's mean is that forward times Levy's factor,
        // and the variance to the start adds to its log-variance whole. Levy's formula on each structure's totals to
        // the expiry, which the engine had taken there, averaged that variance down with the rest and counted the
        // carry to the start only in part.
        if (startDate > clockStart)
        {
            const DiscountFactor riskFreeToStart = detail::riskFreeDiscountOnClock(*process_, startDate);
            const DiscountFactor dividendToStart = detail::discountOnClock(process_->dividendYield(), startDate);
            const DiscountFactor riskFreeDiscount = detail::riskFreeDiscountOnClock(*process_, maturity);
            const DiscountFactor dividendDiscount = detail::discountOnClock(process_->dividendYield(), maturity);
            const Real carry = std::log(dividendDiscount / dividendToStart * (riskFreeToStart / riskFreeDiscount));
            const Real meanFactor = expm1OverX(carry);
            const Real mean = spot * dividendToStart / riskFreeToStart * meanFactor;
            // With a strike at or below 0 the payoff is sure, as above, and needs no variance.
            if (strike <= 0.0)
            {
                results_.value = std::max(Real(payoff->optionType()) * (mean - strike), 0.0) * riskFreeDiscount;
                return;
            }
            const Real varianceToStart = detail::blackVarianceOnClock(process_->blackVolatility(), startDate, strike);
            Real varianceToExpiry = detail::blackVarianceOnClock(process_->blackVolatility(), maturity, strike);
            // A variance that falls over the averaging would be an arbitrage; one that falls by rounding isn't.
            QL_REQUIRE(varianceToExpiry >= varianceToStart * (1.0 - 1.0e-12),
                       "the variance to the exercise ("
                           << varianceToExpiry << ") is below the one to the averaging's start (" << varianceToStart
                           << ")");
            varianceToExpiry = std::max(varianceToExpiry, varianceToStart);
            const Real variance = levyVariance(carry, varianceToExpiry - varianceToStart);
            const Real stdDev = std::sqrt(varianceToStart + std::log1p(variance / (meanFactor * meanFactor)));
            results_.value = BlackCalculator(payoff->optionType(), strike, mean, stdDev, riskFreeDiscount).value();
            return;
        }

        // The rates and the volatility per year of T2's day counter, the risk-free curve's (#468), each read to the
        // expiry from its own reference date, with none of it before (#518).
        Volatility volatility = detail::blackVolOnClock(process_->blackVolatility(), maturity, strike, T2);

        CumulativeNormalDistribution N;

        Rate riskFreeRate = detail::zeroRateOnClock(process_->riskFreeRate(), maturity, T2);
        Rate dividendYield = detail::zeroRateOnClock(process_->dividendYield(), maturity, T2);
        Real b = riskFreeRate - dividendYield;

        const Real meanFactor = expm1OverX(b * T2);
        const Real mean = spot * T2 / T * meanFactor;
        const DiscountFactor discount = std::exp(-riskFreeRate * T2);
        const Real Se = mean * discount;

        Real X;
        if (T2 < T)
        {
            QL_REQUIRE(!currentAverage_.empty() && currentAverage_->isValid(),
                       "current average required for seasoned option");
            X = strike - ((T - T2) / T) * currentAverage_->value();
        }
        else
        {
            X = strike;
        }

        // With a strike already covered by the fixings so far, the payoff is sure.
        const Real variance = X > 0.0 ? levyVariance(b * T2, volatility * volatility * T2) : 0.0;
        const Real stdDev = std::sqrt(std::log1p(variance / (meanFactor * meanFactor)));
        const Real eta = Real(payoff->optionType());
        if (stdDev == 0.0)
        {
            results_.value = std::max(eta * (Se - X * discount), 0.0);
            return;
        }

        const Real d1 = std::log(mean / X) / stdDev + 0.5 * stdDev;
        const Real d2 = d1 - stdDev;
        results_.value = eta * (Se * N(eta * d1) - X * discount * N(eta * d2));
    }

}
