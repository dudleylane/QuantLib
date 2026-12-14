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
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual364.hpp>
#include <ql/time/daycounters/actual36525.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/time/daycounters/actual366.hpp>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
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

        // Neumaier's compensated sum, which keeps what each addition rounds off: a sum of thousands of terms is then
        // as accurate as its terms.
        class CompensatedSum
        {
          public:
            void add(Real x)
            {
                const Real sum = sum_ + x;
                compensation_ += std::fabs(sum_) >= std::fabs(x) ? (sum_ - sum) + x : (x - sum) + sum_;
                sum_ = sum;
            }
            Real value() const { return sum_ + compensation_; }

          private:
            Real sum_ = 0.0, compensation_ = 0.0;
        };

        /* Levy's mean factor and variance, as expm1OverX() and levyVariance() give them, of the average of the spot
           from `from` to `to`, given the spot at `from`, from each structure as it is across the averaging (#619).
           With F the forward to each instant over the one to `from`, V the variance to it at the strike, and T2 the
           averaging's length, the mean factor is the integral of F over T2, and the variance twice the integral of
           F(u) expm1(V(u) - V(from)) F(v) over u < v, over T2 squared.  Levy's formula takes F exponential and V
           linear in time over the averaging.  The average is over time as it passes, each of its days alike, whatever
           the structures' day counters: on a risk-free curve's clock a zero-rate curve on 30/360 would weigh the 31st
           of a month at nothing.

           A structure's features lie at whole dates: its reference date, before which none of it runs, its nodes, and
           the steps of a day counter that counts days in lumps.  Between two whole dates the integrands are smooth.  So
           each day is taken by Gauss-Legendre on three nodes, the triangle within it through the integral of the
           quadratic through the nodes, the three-stage Gauss-Legendre Runge-Kutta tableau, and each structure is read
           at its own time of each date, linear within a day, as the process's clock maps read it.  On longer panels an
           adaptive rule accepted panels whose nodes all missed a forward rate's spike a day or two long, 2.7e-5 of the
           strike off; two nodes a day missed the triangle by 3e-10, relatively, and Simpson's rule by 7e-11 of it on
           an averaging of 12 days.  Without the variance, the mean factor alone, a variance of 0, and no read of the
           volatility.
        */
        std::pair<Real, Real> momentsAcrossTheAveraging(const GeneralizedBlackScholesProcess& process,
                                                        const Date& from,
                                                        const Date& to,
                                                        Real strike,
                                                        bool withVariance)
        {
            const Real root15 = std::sqrt(15.0);
            const Real node[3] = {0.5 - root15 / 10.0, 0.5, 0.5 + root15 / 10.0};
            const Real weight[3] = {5.0 / 18.0, 4.0 / 9.0, 5.0 / 18.0};
            // tableau[k][j]: the integral from 0 to node k of the quadratic that is 1 at node j and 0 at the others
            const Real tableau[3][3] = {{5.0 / 36.0, 2.0 / 9.0 - root15 / 15.0, 5.0 / 36.0 - root15 / 30.0},
                                        {5.0 / 36.0 + root15 / 24.0, 2.0 / 9.0, 5.0 / 36.0 - root15 / 24.0},
                                        {5.0 / 36.0 + root15 / 30.0, 2.0 / 9.0 + root15 / 15.0, 5.0 / 36.0}};
            const YieldTermStructure& riskFree = **process.riskFreeRate();
            const YieldTermStructure& dividend = **process.dividendYield();
            const BlackVolTermStructure* volatility = withVariance ? &**process.blackVolatility() : nullptr;
            // each structure's own time of the day's start, 0 on or before its reference date (#518)
            Time riskFreeTime = detail::ownTime(riskFree, from);
            Time dividendTime = detail::ownTime(dividend, from);
            Time volatilityTime = withVariance ? detail::ownTime(*volatility, from) : 0.0;
            const DiscountFactor riskFreeFrom = riskFree.discount(riskFreeTime);
            const DiscountFactor dividendFrom = dividend.discount(dividendTime);
            const Real varianceFrom = withVariance ? volatility->blackVariance(volatilityTime, strike) : 0.0;
            // the integrals over the days so far, in days, of F, of F expm1(V - V(from)), and over the triangle
            CompensatedSum meanSum, weightedSum, triangleSum;
            Real t = 0.0;
            for (Date d = from; d < to;)
            {
                const Date next = std::min(d + 1, to);
                const Real tNext = daysBetween(from, next), h = tNext - t;
                const Time riskFreeNext = detail::ownTime(riskFree, next);
                const Time dividendNext = detail::ownTime(dividend, next);
                const Time volatilityNext = withVariance ? detail::ownTime(*volatility, next) : 0.0;
                Real forward[3], weighted[3];
                for (Size k = 0; k < 3; ++k)
                {
                    const Real s = node[k];
                    forward[k] = dividend.discount(dividendTime + s * (dividendNext - dividendTime)) / dividendFrom *
                                 (riskFreeFrom / riskFree.discount(riskFreeTime + s * (riskFreeNext - riskFreeTime)));
                    weighted[k] = 0.0;
                    if (withVariance)
                    {
                        const Real variance =
                            volatility->blackVariance(volatilityTime + s * (volatilityNext - volatilityTime), strike);
                        weighted[k] = forward[k] * std::expm1(variance - varianceFrom);
                    }
                }
                Real mean = 0.0, weightedMean = 0.0, triangle = 0.0;
                for (Size k = 0; k < 3; ++k)
                {
                    mean += weight[k] * forward[k];
                    weightedMean += weight[k] * weighted[k];
                    triangle +=
                        weight[k] * forward[k] *
                        (tableau[k][0] * weighted[0] + tableau[k][1] * weighted[1] + tableau[k][2] * weighted[2]);
                }
                // the triangle within the day, and the day against those before it
                triangleSum.add(h * h * triangle + weightedSum.value() * (h * mean));
                weightedSum.add(h * weightedMean);
                meanSum.add(h * mean);
                t = tNext;
                riskFreeTime = riskFreeNext;
                dividendTime = dividendNext;
                volatilityTime = volatilityNext;
                d = next;
            }
            return {meanSum.value() / t, 2.0 * triangleSum.value() / (t * t)};
        }

        // Whether a day counter's year fraction is the number of days between the dates over a fixed number: Actual/N
        // without the last day.  Its name is read once: a DayCounter compares by its name, which it builds anew.
        bool countsActualDays(const DayCounter& dayCounter)
        {
            static const std::string actualN[] = {Actual365Fixed().name(), Actual360().name(), Actual36525().name(),
                                                  Actual364().name(), Actual366().name()};
            const std::string name = dayCounter.name();
            return std::find(std::begin(actualN), std::end(actualN), name) != std::end(actualN);
        }

        /* Whether Levy's formula is exact across the averaging from `from`: each curve a FlatForward compounded
           continuously, the volatility a BlackConstantVol, each on an Actual/N day counter without the last day, and
           none starting after `from`.  Each structure then runs its rate or its variance at one pace per day across
           the averaging, as the formula takes them.  It only spares the integration's cost: where the moments are
           integrated on such a market they agree with Levy's, which the engine then keeps.
        */
        bool levyIsExact(const GeneralizedBlackScholesProcess& process, const Date& from)
        {
            const auto* riskFree = dynamic_cast<const FlatForward*>(process.riskFreeRate().currentLink().get());
            const auto* dividend = dynamic_cast<const FlatForward*>(process.dividendYield().currentLink().get());
            const auto* volatility =
                dynamic_cast<const BlackConstantVol*>(process.blackVolatility().currentLink().get());
            return riskFree != nullptr && dividend != nullptr && volatility != nullptr &&
                   riskFree->compounding() == Continuous && dividend->compounding() == Continuous &&
                   riskFree->referenceDate() <= from && dividend->referenceDate() <= from &&
                   volatility->referenceDate() <= from && countsActualDays(riskFree->dayCounter()) &&
                   countsActualDays(dividend->dayCounter()) && countsActualDays(volatility->dayCounter());
        }

        /* Levy's mean factor and variance, or the ones across the averaging where either differs from Levy's by more
           than 1e-12 relatively (#619).  Where the carry and the variance are flat over the averaging they agree within
           1e-15, and the engine keeps Levy's, so that its price is the one before, to the bit; elsewhere they differ by
           as much as the structures do.
        */
        void takeMomentsAcrossTheAveraging(const GeneralizedBlackScholesProcess& process,
                                           const Date& from,
                                           const Date& to,
                                           Real strike,
                                           bool withVariance,
                                           Real& meanFactor,
                                           Real& variance)
        {
            if (levyIsExact(process, from))
                return;
            const std::pair<Real, Real> acrossTheAveraging =
                momentsAcrossTheAveraging(process, from, to, strike, withVariance);
            const auto agrees = [](Real integrated, Real levys)
            { return std::fabs(integrated - levys) <= 1.0e-12 * std::fabs(levys); };
            if (!agrees(acrossTheAveraging.first, meanFactor) || !agrees(acrossTheAveraging.second, variance))
            {
                meanFactor = acrossTheAveraging.first;
                variance = acrossTheAveraging.second;
            }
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

        Date maturity = arguments_.exercise->lastDate();
        // Remaining time to maturity, from the clock's start, where the structures start (#557), or from the
        // averaging's start where that is later, a forward start, priced below.
        const Date clockStart = detail::clockStart(*process_);
        const Date now = std::max(clockStart, startDate);
        QL_REQUIRE(maturity >= now, "exercise date (" << maturity
                                                      << ") before the averaging's start or the structures' (" << now
                                                      << ")");
        // the time still to come on the risk-free curve's clock, which times the rates, the volatility and the discount
        Time T2 = rfdc.yearFraction(now, arguments_.exercise->lastDate());
        // The average is over time as it passes, each of its days alike, as the moments across it take it (#619), so
        // the fixings so far weigh against the average still to come as their days do, and the gates below read the
        // dates.  The risk-free curve's year fractions, which weighed them until #630, count days otherwise: on 30/360
        // the 30th to the 31st of a month counts no time, and on Business/252 a weekend none, so an averaging over such
        // a day was taken as one of no length, and that day's fixings, or the day still to come, weighed nothing.
        const Real averagingDays = daysBetween(startDate, maturity);
        const Real daysSoFar = daysBetween(startDate, now);
        const Real daysToCome = daysBetween(now, maturity);

        Real strike = payoff->strike();

        // An averaging of no length, which starts on the exercise date, averages the spot on that date, so the option
        // is the European option to it, each structure read as below (#558): the formula divides by the averaging's
        // length, and priced NaN there.
        if (startDate == maturity)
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
        // average's mean factor and variance are those over its own span, from each structure as it is across it
        // (#619). That spot's mean is the forward to the start and its log-variance the variance to it, so the
        // average's mean is that forward times the mean factor, and the variance to the start adds to its
        // log-variance whole. Levy's formula on each structure's totals to the expiry, which the engine had taken
        // there, averaged that variance down with the rest and counted the carry to the start only in part.
        if (startDate > clockStart)
        {
            const DiscountFactor riskFreeToStart = detail::riskFreeDiscountOnClock(*process_, startDate);
            const DiscountFactor dividendToStart = detail::discountOnClock(process_->dividendYield(), startDate);
            const DiscountFactor riskFreeDiscount = detail::riskFreeDiscountOnClock(*process_, maturity);
            const DiscountFactor dividendDiscount = detail::discountOnClock(process_->dividendYield(), maturity);
            const Real carry = std::log(dividendDiscount / dividendToStart * (riskFreeToStart / riskFreeDiscount));
            Real meanFactor = expm1OverX(carry);
            // With a strike at or below 0 the payoff is sure, as above, and needs no variance.
            if (strike <= 0.0)
            {
                Real noVariance = 0.0;
                takeMomentsAcrossTheAveraging(*process_, startDate, maturity, strike, false, meanFactor, noVariance);
                const Real mean = spot * dividendToStart / riskFreeToStart * meanFactor;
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
            Real variance = levyVariance(carry, varianceToExpiry - varianceToStart);
            takeMomentsAcrossTheAveraging(*process_, startDate, maturity, strike, true, meanFactor, variance);
            const Real mean = spot * dividendToStart / riskFreeToStart * meanFactor;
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

        Real meanFactor = expm1OverX(b * T2);
        const DiscountFactor discount = std::exp(-riskFreeRate * T2);

        Real X;
        if (now > startDate)
        {
            QL_REQUIRE(!currentAverage_.empty() && currentAverage_->isValid(),
                       "current average required for seasoned option");
            X = strike - (daysSoFar / averagingDays) * currentAverage_->value();
        }
        else
        {
            X = strike;
        }

        // With a strike already covered by the fixings so far, the payoff is sure.
        Real variance = X > 0.0 ? levyVariance(b * T2, volatility * volatility * T2) : 0.0;
        // Levy's formula takes the carry and the variance flat over the averaging; the engine takes the mean factor and
        // the variance from each structure as it is across it, the variance only where the payoff isn't sure (#619).
        // An averaging that ends where the clock starts has none of it left.
        if (now < maturity)
            takeMomentsAcrossTheAveraging(*process_, now, maturity, strike, X > 0.0, meanFactor, variance);
        const Real mean = spot * daysToCome / averagingDays * meanFactor;
        const Real Se = mean * discount;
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
