/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2001, 2002, 2003 Sadruddin Rejeb
 Copyright (C) 2003, 2004, 2005, 2006, 2007, 2008, 2012 Ferdinando Ametrano
 Copyright (C) 2006 Mark Joshi
 Copyright (C) 2006 StatPro Italia srl
 Copyright (C) 2007 Cristina Duminuco
 Copyright (C) 2007 Chiara Fornarola
 Copyright (C) 2013 Gary Kennedy
 Copyright (C) 2015, 2024 Peter Caspers
 Copyright (C) 2017 Klaus Spanderen
 Copyright (C) 2019 Wojciech Ślusarski
 Copyright (C) 2020 Marcin Rybacki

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

#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/math/functional.hpp>
#include <ql/math/solvers1d/brent.hpp>
#include <ql/math/solvers1d/newtonsafe.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <boost/math/distributions/normal.hpp>
#include <boost/math/special_functions/atanh.hpp>
#include <boost/math/special_functions/fpclassify.hpp>
#include <boost/math/special_functions/sign.hpp>
#include <algorithm>
#include <array>
#include <cmath>

namespace
{
    void checkParameters(QuantLib::Real strike, QuantLib::Real forward, QuantLib::Real displacement)
    {
        QL_REQUIRE(displacement >= 0.0, "displacement (" << displacement << ") must be non-negative");
        QL_REQUIRE(strike + displacement >= 0.0,
                   "strike + displacement (" << strike << " + " << displacement << ") must be non-negative");
        QL_REQUIRE(forward + displacement > 0.0,
                   "forward + displacement (" << forward << " + " << displacement << ") must be positive");
    }

    // How far rounding can put a price on its intrinsic value below it. That goes
    // with the forward and the strike, however close they are to each other.
    QuantLib::Real roundingOfIntrinsicValue(QuantLib::Real strike, QuantLib::Real forward)
    {
        return 42 * QL_EPSILON * std::max(std::fabs(strike), std::fabs(forward));
    }

    // log(forward / strike), the forward and the strike with their displacement, to its last digits (#641). Near the
    // forward their ratio rounds by up to QL_EPSILON / 2, which its logarithm keeps, so d1 and d2 were off by up to
    // QL_EPSILON / (2 s). Within a factor 2 of each other log1p of their difference over the strike keeps x's digits,
    // with the difference taken before the displacement, one rounding of itself: the sums' own difference keeps it only
    // to an ulp of the larger sum, many of the difference's where the displacement is large next to the forward (#651).
    // Further out the logarithm's rounding is a small part of x, and below strike / 2 log1p would carry that of the
    // quotient, which nears -1, into x. BlackCalculator takes x the same way on the sums it's given (#639).
    QuantLib::Real logForwardOverStrike(QuantLib::Real forward, QuantLib::Real strike, QuantLib::Real difference)
    {
        return 0.5 * strike <= forward && forward <= 2.0 * strike ? std::log1p(difference / strike) :
                                                                    std::log(forward / strike);
    }
}

namespace QuantLib
{

    namespace detail
    {
        Real blackValueOutOfTheMoney(Real lower, Real x, Real stdDev)
        {
            const Real invSqrt2 = M_SQRT_2, invSqrt2Pi = 0.398942280401432677940, sqrtHalfPi = 1.25331413731550025121;
            const Real z = std::fabs(x) / stdDev, h = 0.5 * stdDev, w = z - h, far = z + h;
            const Real q = 0.5 * w * w;
            // Past the density's cut, where the library takes n(w) as 0 (w^2 / 2 >= 690), the two terms are taken:
            // where w lies past it both are 0, and the value is below e^-690 of min(F, K); where w lies at or below
            // -37.15 N(-w) is 1 and the far term below e^-690 of the value, so they're exact. From |w| of about
            // 1.34e154 w^2 overflows, and n(w) below would be NaN.
            if (q >= 690.0)
                return w > 0.0 ? 0.0 : Null<Real>();
            const bool series = z >= 2.0 && stdDev <= 0.25 * z && (z >= 8.0 || std::fabs(x) <= 6.0);
            // Elsewhere the far term is taken from a little before the cut, at 689, so that no rounding of the far
            // argument as the two terms take it puts an option past the cut with this form not taken: on both sides of
            // the cut the form is exact.
            if (!series && !(0.5 * far * far >= 689.0))
                return Null<Real>();
            // n(w), with w^2 / 2 taken as q + qe so that its rounding, about w^2 QL_EPSILON / 2 of n(w), stays out
            // of it.
            const Real qe = 0.5 * std::fma(w, w, -2.0 * q);
            const Real density = std::exp(-q) * (1.0 - qe) * invSqrt2Pi;
            if (!series)
            {
                // Laplace's continued fraction, M(u) = 1 / (u + 1 / (u + 2 / (u + 3 / ...))), from a depth of 24: from
                // u = 37 its terms fall so fast that a depth of 8 takes it to an ulp.
                Real ratio = 0.0;
                for (int m = 24; m >= 1; --m)
                    ratio = Real(m) / (far + ratio);
                return lower * (0.5 * std::erfc(w * invSqrt2) - density / (far + ratio));
            }

            // The terms fall by about (h / z)^2 each, so 2^-54 of the sum takes K of them, about 18.7 / log(z / h): at
            // most 9 where s = z / 4, h = z / 8.
            constexpr int maxTerms = 12;
            std::array<Real, 2 * maxTerms + 1> integral{}; // I_0 .. I_(2 maxTerms)
            const int terms = std::min(maxTerms, 1 + int(std::ceil(18.7 / std::log(z / h))));
            const int needed = 2 * terms; // I_0 .. I_(2 terms - 1)
            if (z >= 8.0)
            {
                // r_m = I_m / I_(m-1) = m / (z + r_(m+1)), backward from the fixed point at a depth of 24 more than the
                // ratios needed, which takes each to within an ulp from z = 8; I_0 = M = 1 / (z + r_1).
                std::array<Real, 2 * maxTerms + 1> r{};
                const int depth = 24 + needed;
                Real ratio = 0.5 * (std::sqrt(z * z + 4.0 * depth) - z);
                for (int m = depth - 1; m >= 1; --m)
                {
                    ratio = Real(m) / (z + ratio);
                    if (m < needed)
                        r[m] = ratio;
                }
                integral[0] = 1.0 / (z + r[1]);
                for (int n = 1; n < needed; ++n)
                    integral[n] = integral[n - 1] * r[n];
            }
            else
            {
                // M = sqrt(pi / 2) erfc(u) exp(u^2), u = z / sqrt(2) rounded (erfc(u) exp(u^2) is smooth, so u's
                // rounding moves M by about QL_EPSILON), u^2 as p + e; I_1 = 1 - z M; then forward,
                // I_(n+1) = n I_(n-1) - z I_n, whose error reaches the value as about QL_EPSILON (x / 2)^(2k) z^2 /
                // (2k + 1)! in its k-th term.
                const Real u = z * invSqrt2;
                const Real p = u * u;
                const Real e = std::fma(u, u, -p);
                integral[0] = sqrtHalfPi * std::erfc(u) * std::exp(p) * (1.0 + e);
                integral[1] = 1.0 - z * integral[0];
                for (int n = 1; n + 1 < needed; ++n)
                    integral[n + 1] = Real(n) * integral[n - 1] - z * integral[n];
            }
            Real sum = 0.0, coefficient = h; // h^(2k+1) / (2k+1)!
            for (int k = 0; k < terms; ++k)
            {
                const int n = 2 * k + 1;
                if (k > 0)
                    coefficient *= h * h / Real((n - 1) * n);
                const Real term = coefficient * integral[n];
                sum += term;
                if (term < 0x1p-54 * sum)
                    break;
            }
            return lower * density * 2.0 * sum;
        }
    }

    namespace
    {
        // Where blackFormula() takes its value near the forward: below detail::blackNearForwardStdDev, and from there
        // to detail::blackSeriesStdDev where the forward and the strike, with their displacement, are within a factor
        // 2 of each other.
        bool blackNearTheForward(Real stdDev, Real strike, Real forward)
        {
            return stdDev < detail::blackNearForwardStdDev ||
                   (stdDev < detail::blackSeriesStdDev && 0.5 * strike <= forward && forward <= 2.0 * strike);
        }

        // The undiscounted value there, as BlackCalculator takes it: F (N(d1) - N(d2)) + sign (F - K) N(sign d2),
        // with x = log1p((F - K) / K) and a positive standard deviation, F - K the difference taken before the
        // displacement (#651). Below detail::blackNearForwardStdDev N(d1) - N(d2) is taken from the density at d2
        // (#633). Above it, F N(d1) - K N(d2) kept a rounding of the forward's size, and N(d1) - N(d2) is taken from
        // its series around the midpoint c = x / s (#645); where n(c) is 0, N(sign d2) of a put needn't be, as d2 lies
        // s / 2 nearer the mean, and the form would fall below zero: there, more than 37 standard deviations out, it
        // returns Null<Real>(), for the two terms.
        Real blackValueNearTheForward(Integer sign,
                                      Real strike,
                                      Real forward,
                                      Real difference,
                                      Real stdDev,
                                      Real x,
                                      const CumulativeNormalDistribution& phi)
        {
            const Real d1 = x / stdDev + 0.5 * stdDev;
            const Real d2 = d1 - stdDev;
            if (stdDev < detail::blackNearForwardStdDev)
            {
                const Real density = phi.derivative(d2);
                const Real between =
                    density == 0.0 ? 0.0 : stdDev * std::sqrt(strike / forward) * (1.0 + x * x / 24.0) * density;
                return forward * between + sign * difference * phi(sign * d2);
            }
            const Real c = x / stdDev;
            const Real density = phi.derivative(c);
            if (!(density > 0.0))
                return Null<Real>();
            const Real between = stdDev * density * detail::normalDifferenceSeries(c * c, stdDev * stdDev);
            return forward * between + sign * difference * phi(sign * d2);
        }
    }

    Real blackFormula(Option::Type optionType, Real strike, Real forward, Real stdDev, Real discount, Real displacement)
    {
        checkParameters(strike, forward, displacement);
        QL_REQUIRE(stdDev >= 0.0, "stdDev (" << stdDev << ") must be non-negative");
        QL_REQUIRE(discount > 0.0, "discount (" << discount << ") must be positive");

        auto sign = Integer(optionType);

        // Below QL_EPSILON the value is within 0.4 F s of the value at zero volatility, less than the rounding of F
        // (#633).
        if (stdDev < QL_EPSILON)
            return std::max((forward - strike) * sign, Real(0.0)) * discount;

        // Taken before the displacement, as its sums keep it only to an ulp of the larger one (#651).
        const Real difference = forward - strike;
        forward = forward + displacement;
        strike = strike + displacement;

        // since displacement is non-negative strike==0 iff displacement==0
        // so returning forward*discount is OK
        if (strike == 0.0)
            return (optionType == Option::Call ? Real(forward * discount) : 0.0);

        CumulativeNormalDistribution phi;
        Real result = Null<Real>();
        // Out of the money, from 2 standard deviations to the strike, F N(d1) - K N(d2) is the difference of two terms
        // about z / s times the value, and where only one of them lies past the cumulative normal's cut, the other was
        // the value (#660, #669). Below a standard deviation of 64 both forms need |x| >= 2 s (the far term's from
        // z + s / 2 >= 37.1), and |x| is at most |F - K| / min(F, K): where that is below 1.75 s, which leaves a margin
        // for the roundings, neither is taken, and the logarithm is left out.
        if (sign * difference < 0.0 &&
            (std::fabs(difference) >= 1.75 * stdDev * std::min(forward, strike) || stdDev >= 64.0))
        {
            const Real value = detail::blackValueOutOfTheMoney(
                std::min(forward, strike), logForwardOverStrike(forward, strike, difference), stdDev);
            if (value != Null<Real>())
                result = discount * value;
        }
        if (result == Null<Real>() && blackNearTheForward(stdDev, strike, forward))
        {
            const Real value = blackValueNearTheForward(sign, strike, forward, difference, stdDev,
                                                        std::log1p(difference / strike), phi);
            if (value != Null<Real>())
                result = discount * value;
        }
        if (result == Null<Real>())
        {
            Real d1 = std::log(forward / strike) / stdDev + 0.5 * stdDev;
            Real d2 = d1 - stdDev;
            Real nd1 = phi(sign * d1);
            Real nd2 = phi(sign * d2);
            result = discount * sign * (forward * nd1 - strike * nd2);
        }
        QL_ENSURE(result >= 0.0, "negative value (" << result << ") for " << stdDev << " stdDev, " << optionType
                                                    << " option, " << strike << " strike , " << forward << " forward");
        return result;
    }

    Real blackFormula(
        const ext::shared_ptr<PlainVanillaPayoff>& payoff, Real forward, Real stdDev, Real discount, Real displacement)
    {
        return blackFormula(payoff->optionType(), payoff->strike(), forward, stdDev, discount, displacement);
    }

    Real blackFormulaForwardDerivative(
        Option::Type optionType, Real strike, Real forward, Real stdDev, Real discount, Real displacement)
    {
        checkParameters(strike, forward, displacement);
        QL_REQUIRE(stdDev >= 0.0, "stdDev (" << stdDev << ") must be non-negative");
        QL_REQUIRE(discount > 0.0, "discount (" << discount << ") must be positive");

        auto sign = Integer(optionType);

        if (stdDev == 0.0)
            return sign * std::max(1.0 * boost::math::sign((forward - strike) * sign), 0.0) * discount;

        const Real difference = forward - strike;
        forward = forward + displacement;
        strike = strike + displacement;

        if (strike == 0.0)
            return (optionType == Option::Call ? discount : 0.0);

        Real d1 = logForwardOverStrike(forward, strike, difference) / stdDev + 0.5 * stdDev;
        CumulativeNormalDistribution phi;
        return sign * phi(sign * d1) * discount;
    }

    Real blackFormulaForwardDerivative(
        const ext::shared_ptr<PlainVanillaPayoff>& payoff, Real forward, Real stdDev, Real discount, Real displacement)
    {
        return blackFormulaForwardDerivative(payoff->optionType(), payoff->strike(), forward, stdDev, discount,
                                             displacement);
    }

    Real blackFormulaImpliedStdDevApproximation(
        Option::Type optionType, Real strike, Real forward, Real blackPrice, Real discount, Real displacement)
    {
        checkParameters(strike, forward, displacement);
        QL_REQUIRE(blackPrice >= 0.0, "blackPrice (" << blackPrice << ") must be non-negative");
        QL_REQUIRE(discount > 0.0, "discount (" << discount << ") must be positive");

        Real stdDev;
        // Taken before the displacement, as its sums keep it only to an ulp of the larger one (#651).
        const Real difference = forward - strike;
        forward = forward + displacement;
        strike = strike + displacement;
        if (difference == 0.0)
            // Brenner-Subrahmanyan (1988) and Feinstein (1988) ATM approx.
            stdDev = blackPrice / discount * std::sqrt(2.0 * M_PI) / forward;
        else
        {
            // Corrado and Miller extended moneyness approximation
            Real moneynessDelta = Integer(optionType) * difference;
            Real moneynessDelta_2 = moneynessDelta / 2.0;
            Real temp = blackPrice / discount - moneynessDelta_2;
            Real moneynessDelta_PI = moneynessDelta * moneynessDelta / M_PI;
            Real temp2 = temp * temp - moneynessDelta_PI;
            Real sum = forward + strike;
            // The value is the same for the price, the forward, the strike and the displacement multiplied by one
            // factor. From |temp| or |F - K| of about 1.34e154 a square above overflows, and temp2 was +inf, -inf,
            // taken as 0 below, or NaN without a fused multiply-add where both squares did (#696): there they are
            // taken in units of the power of two that puts the larger of |temp| and |F - K| in [1, 2).
            if (!std::isfinite(temp2))
            {
                const Real m = std::fmax(std::fabs(temp), std::fabs(moneynessDelta));
                const int e = std::isfinite(m) && m > 0.0 ? std::ilogb(m) : 0;
                temp = std::ldexp(temp, -e);
                moneynessDelta = std::ldexp(moneynessDelta, -e);
                temp2 = temp * temp - moneynessDelta * moneynessDelta / M_PI;
                sum = std::ldexp(forward, -e) + std::ldexp(strike, -e);
            }
            if (temp2 < 0.0) // approximation breaks down, 2 alternatives:
                // 1. zero it
                temp2 = 0.0;
            // 2. Manaster-Koehler (1982) efficient Newton-Raphson seed
            // return std::fabs(std::log(forward/strike))*std::sqrt(2.0);
            temp2 = std::sqrt(temp2);
            temp += temp2;
            temp *= std::sqrt(2.0 * M_PI);
            stdDev = temp / sum;
        }
        QL_ENSURE(stdDev >= 0.0, "stdDev (" << stdDev << ") must be non-negative");
        return stdDev;
    }

    Real blackFormulaImpliedStdDevApproximation(const ext::shared_ptr<PlainVanillaPayoff>& payoff,
                                                Real forward,
                                                Real blackPrice,
                                                Real discount,
                                                Real displacement)
    {
        return blackFormulaImpliedStdDevApproximation(payoff->optionType(), payoff->strike(), forward, blackPrice,
                                                      discount, displacement);
    }

    Real blackFormulaImpliedStdDevChambers(Option::Type optionType,
                                           Real strike,
                                           Real forward,
                                           Real blackPrice,
                                           Real blackAtmPrice,
                                           Real discount,
                                           Real displacement)
    {
        checkParameters(strike, forward, displacement);
        QL_REQUIRE(blackPrice >= 0.0, "blackPrice (" << blackPrice << ") must be non-negative");
        QL_REQUIRE(blackAtmPrice >= 0.0, "blackAtmPrice (" << blackAtmPrice << ") must be non-negative");
        QL_REQUIRE(discount > 0.0, "discount (" << discount << ") must be positive");

        Real stdDev;

        // blackFormula() and its derivatives take the forward and the strike before the displacement, so that they take
        // their difference from them, not from their sums (#651).
        blackPrice /= discount;
        blackAtmPrice /= discount;

        Real s0 = M_SQRT2 * M_SQRTPI * blackAtmPrice / (forward + displacement); // Brenner-Subrahmanyam formula
        // Below QL_EPSILON blackFormula() returns the intrinsic value, so that the step from it added about the whole
        // time value over vega: an option at the forward came back at about 2 s (#676). There the value at s0 is
        // taken from the density, as BlackImpliedStdDevHelper takes it (#650), so that it rises with s0.
        Real priceAtmVol;
        if (s0 > 0.0 && s0 < QL_EPSILON)
        {
            const Real difference = forward - strike, strikeSum = strike + displacement;
            priceAtmVol =
                blackValueNearTheForward(Integer(optionType), strikeSum, forward + displacement, difference, s0,
                                         std::log1p(difference / strikeSum), CumulativeNormalDistribution());
        }
        else
            priceAtmVol = blackFormula(optionType, strike, forward, s0, 1.0, displacement);
        Real dc = blackPrice - priceAtmVol;

        if (close(dc, 0.0))
        {
            stdDev = s0;
        }
        else
        {
            Real d1 = blackFormulaStdDevDerivative(strike, forward, s0, 1.0, displacement);
            Real d2 = blackFormulaStdDevSecondDerivative(strike, forward, s0, 1.0, displacement);
            Real ds = 0.0;
            // The second-order step is the root of d1 ds + d2 ds^2 / 2 = dc that goes to dc / d1 as d2 goes to 0, d1
            // and d2 the first and second derivatives by the standard deviation at s0. As (-d1 + sqrt(d1^2 + 2 d2 dc))
            // / d2 its numerator is the difference of two numbers that agree to their last digits wherever 2 d2 dc is
            // small next to d1^2; as 2 dc / (d1 + sqrt(d1^2 + 2 d2 dc)) nothing cancels, since d1 >= 0 (#653). The
            // root is the same for d1, d2 and dc multiplied by one factor, so where d1^2 + 2 d2 dc overflows, as from
            // d1 of about 1.3e154 (#685), they are taken in units of the power of two that puts the larger of |d1| and
            // |dc| in [1, 2).
            Real a = d1, b = d2, c = dc;
            Real tmp = a * a + 2.0 * b * c;
            if (!std::isfinite(tmp))
            {
                const Real m = std::fmax(std::fabs(d1), std::fabs(dc));
                const int e = std::isfinite(m) && m > 0.0 ? std::ilogb(m) : 0;
                a = std::ldexp(d1, -e);
                b = std::ldexp(d2, -e);
                c = std::ldexp(dc, -e);
                tmp = a * a + 2.0 * b * c;
            }
            if (std::fabs(d2) > 1E-10 && tmp >= 0.0)
                ds = 2.0 * c / (a + std::sqrt(tmp)); // second order approximation
            else if (std::fabs(d1) > 1E-10)
                ds = dc / d1; // first order approximation
            stdDev = s0 + ds;
        }

        QL_ENSURE(stdDev >= 0.0, "stdDev (" << stdDev << ") must be non-negative");
        return stdDev;
    }

    Real blackFormulaImpliedStdDevChambers(const ext::shared_ptr<PlainVanillaPayoff>& payoff,
                                           Real forward,
                                           Real blackPrice,
                                           Real blackAtmPrice,
                                           Real discount,
                                           Real displacement)
    {
        return blackFormulaImpliedStdDevChambers(payoff->optionType(), payoff->strike(), forward, blackPrice,
                                                 blackAtmPrice, discount, displacement);
    }

    Real blackFormulaImpliedStdDevApproximationRS(
        Option::Type type, Real K, Real F, Real marketValue, Real df, Real displacement)
    {

        checkParameters(K, F, displacement);
        QL_REQUIRE(marketValue >= 0.0, "blackPrice (" << marketValue << ") must be non-negative");
        QL_REQUIRE(df > 0.0, "discount (" << df << ") must be positive");

        // y and the other option's value take the forward less the strike before the displacement, which the sums
        // keep only to an ulp of the larger one; y takes log1p of it within a factor 2, as the probabilities do (#651).
        const Real difference = F - K;
        F = F + displacement;
        K = K + displacement;

        const Real ey = F / K;
        // Where F / K leaves the normal doubles, so do the approximation's terms: it was 0 or infinite there, or not a
        // number, whatever the price (#675). A price of 0 is still the value of no variance.
        if (!std::isnormal(ey))
        {
            QL_REQUIRE(marketValue == 0.0, "forward over strike (" << ey << ") is beyond a double's range");
            return 0.0;
        }
        const Real y = logForwardOverStrike(F, K, difference);
        const Real alpha = marketValue / (K * df);
        // The other option's value by put-call parity, on the same scale.
        const Real other = (marketValue / df - Integer(type) * difference) / K;

        // In the formula, R = alpha + other, and R^2 - (ey - 1)^2 is 4 alpha other. In
        // those terms none of its A, B, C or E cancels, however small or large they are.
        const Real w = alpha * other / ey;

        // No time value in the money, or too little on it to hold, where what follows is 0 / 0.
        if (w <= 0.0)
            return 0.0;

        const Real c = 1.0 - M_2_PI;
        const Real sinhA = std::sinh(c * y);
        const Real A = 4.0 * sinhA * sinhA;
        const Real B = 16.0 * (std::sinh(0.5 * y) * std::sinh((0.5 - c) * y) + std::cosh(c * y) * w);
        // (ey + 1)^2 - R^2 has as a factor how far the undiscounted price is from the most it can be.
        const Real toMost = ((type == Option::Call) ? F : K) - marketValue / df;
        // Its product can leave a double's range where C doesn't: from y of about 709.1 ey and other overflow added up,
        // and on prices near the largest double so do the other factors. There it is taken over K, then over ey (#675).
        Real C = 8.0 * w * toMost * (ey + 1.0 + alpha + other) / F;
        if (!std::isfinite(C))
            C = 8.0 * w * (toMost / K) * (1.0 + (1.0 + alpha + other) / ey);
        C = std::max(0.0, C);

        // B^2 leaves a double's range from |y| of about 555.3, where B and D don't: D was infinite, and the
        // approximation 0 or infinite (#675). There D is the hypotenuse of B and sqrt(4 A C) = 4 |sinh(c y)| sqrt(C).
        const Real radicand = B * B + 4 * A * C;
        const Real D =
            std::isfinite(radicand) ? std::sqrt(radicand) : std::hypot(B, 4.0 * std::fabs(sinhA) * std::sqrt(C));
        const Real beta = 2 * C / (B + D);
        Real gamma;
        if (beta < 0.5)
        {
            gamma = -M_PI_2 * std::log(beta);
        }
        else
        {
            // Here 2 C >= B, and 1 - beta is (B + D - 2 C) / (B + D). Its numerator is
            // 4 C (A + B - C) / (D + 2 C - B), and E is A + B - C without cancelling.
            // C E can underflow where the two quotients don't.
            const Real E = 16.0 * (squared(squared(std::sinh(0.5 * c * y)) + w) + squared(std::sinh(M_1_PI * y)));
            gamma = -M_PI_2 * std::log1p(-4.0 * (C / (D + 2.0 * C - B)) * (E / (B + D)));
        }

        // gamma >= |y| but for rounding.
        const Real rootPlus = std::sqrt(gamma + std::fabs(y));
        const Real rootMinus = std::sqrt(std::max(gamma - std::fabs(y), 0.0));

        // M0 is the formula's value where the two roots meet, at a standard deviation of sqrt(2 |y|), with N(x) taken
        // as (1 + sign(x) sqrt(1 - exp(-2 x^2 / pi))) / 2. With r = sqrt(-expm1(-4 |y| / pi)), it is K df / 2 times
        // |expm1(y)| + r in the money, with r times ey for a call, and times (r - expm1((1 - 4 / pi) |y|)) / (1 + r)
        // out of it, times ey for a call. In those forms nothing cancels. From N's approximation less 1/2, M0 is 0
        // below |y| of about 4e-17, which y reaches near the forward with a displacement, and the larger root would be
        // taken for the smaller (#651); out of the money, ey r - expm1(y) and expm1(y) + r lose digits as |y| grows,
        // with none left from |y| of about 37.
        const Real root = std::sqrt(-std::expm1(-2.0 * M_2_PI * std::fabs(y)));
        const Real outOfTheMoney = (root - std::expm1((1.0 - 2.0 * M_2_PI) * std::fabs(y))) / (1.0 + root);

        if (y >= 0.0)
        {
            const Real M0 = 0.5 * K * df * ((type == Option::Call) ? Real(std::expm1(y) + ey * root) : outOfTheMoney);

            if (marketValue <= M0)
                return 2.0 * y / (rootPlus + rootMinus);
            else
                return rootPlus + rootMinus;
        }
        else
        {
            const Real M0 =
                0.5 * K * df * ((type == Option::Call) ? Real(ey * outOfTheMoney) : Real(root - std::expm1(y)));

            if (marketValue <= M0)
                return -2.0 * y / (rootPlus + rootMinus);
            else
                return rootPlus + rootMinus;
        }
    }

    Real blackFormulaImpliedStdDevApproximationRS(
        const ext::shared_ptr<PlainVanillaPayoff>& payoff, Real F, Real marketValue, Real df, Real displacement)
    {

        return blackFormulaImpliedStdDevApproximationRS(payoff->optionType(), payoff->strike(), F, marketValue, df,
                                                        displacement);
    }

    class BlackImpliedStdDevHelper
    {
      public:
        BlackImpliedStdDevHelper(
            Option::Type optionType, Real strike, Real forward, Real undiscountedBlackPrice, Real displacement = 0.0)
        : sign_(Integer(optionType)), halfOptionType_(0.5 * Integer(optionType)),
          signedStrike_(Integer(optionType) * (strike + displacement)),
          signedForward_(Integer(optionType) * (forward + displacement)), strike_(strike + displacement),
          forward_(forward + displacement), lower_(std::min(strike_, forward_)), difference_(forward - strike),
          undiscountedBlackPrice_(undiscountedBlackPrice),
          outOfTheMoney_(Integer(optionType) * (forward - strike) < 0.0)
        {
            checkParameters(strike, forward, displacement);
            QL_REQUIRE(undiscountedBlackPrice >= 0.0,
                       "undiscounted Black price (" << undiscountedBlackPrice << ") must be non-negative");
            signedMoneyness_ = Integer(optionType) * std::log((forward + displacement) / (strike + displacement));
            // Near the forward, the value as blackFormula() takes it there: F N(d1) - K N(d2) keeps a rounding of the
            // forward's size, far more than the option is worth, and the root was only as close as that over vega
            // (#650). Below QL_EPSILON, where blackFormula() takes the intrinsic value, the form from the density. The
            // forward less the strike is taken before the displacement, as blackFormula() takes it (#651).
            x_ = std::log1p(difference_ / strike_);
            // Out of the money, the value as blackFormula() takes it there (#660, #669), on x as
            // logForwardOverStrike() takes it: x_ within a factor 2, log(F / K) further out.
            xOutOfTheMoney_ = 0.5 * strike_ <= forward_ && forward_ <= 2.0 * strike_ ? x_ : sign_ * signedMoneyness_;
            // A solver takes a bound whose value is close to zero for a root, and next to zero close is absolute:
            // within (42 QL_EPSILON)^2, about 8.7e-29. From a lower bound of 0 it would stop at any price that small,
            // and at the upper one wherever the value there is that near the price, however far below it the root
            // lies, as far out of the money at prices up to about 1e-20 (#702). A power of two that puts the price in
            // [1, 2) makes both tests relative to it and leaves every step of the solver as it is. From a price of
            // 2^-40 up they pass only where the value is the price already: a double other than the price lies at
            // least 2^-93, about 1.0e-28, from it. The power stops where the function could overflow: at 2^1000 over
            // the most the option can be worth, the forward for a call and the strike for a put, or over the price
            // where that is more, as the function is at most the larger of the two (over the forward for a put too, the
            // power left a put's price below 8.7e-29 wherever it lay below about 8e-330 of the forward, and Newton's
            // method took 0 for its root, #705); at 2^1023, the largest finite power of two, which still takes a
            // double's least distance from a price, 2^-1074, to 2^-51 (past 2^1023 the power was infinite below a price
            // of 2^-1023 on forwards below about 2^-23, #704); and at 1 from a bound of about 2^1001: below 1 it would
            // shrink the function with the price, and the tests would pass where they don't without it.
            if (undiscountedBlackPrice > 0.0 && undiscountedBlackPrice < 0x1p-40)
            {
                const Real bound = std::max(optionType == Option::Call ? forward_ : strike_, undiscountedBlackPrice);
                scale_ =
                    std::ldexp(1.0, std::max(0, std::min({-std::ilogb(undiscountedBlackPrice), 1000 - std::ilogb(bound),
                                                          std::numeric_limits<Real>::max_exponent - 1})));
            }
        }

        Real operator()(Real stdDev) const
        {
#if defined(QL_EXTRA_SAFETY_CHECKS)
            QL_REQUIRE(stdDev >= 0.0, "stdDev (" << stdDev << ") must be non-negative");
#endif
            if (stdDev == 0.0)
                return (std::max(sign_ * difference_, Real(0.0)) - undiscountedBlackPrice_) * scale_;
            // Below a standard deviation of 64 both of the function's forms need |x| >= 2 s: with a margin for the
            // roundings, the test leaves the call out nearer the forward, and changes no value.
            Real result = outOfTheMoney_ && (std::fabs(xOutOfTheMoney_) >= 1.75 * stdDev || stdDev >= 64.0) ?
                              detail::blackValueOutOfTheMoney(lower_, xOutOfTheMoney_, stdDev) :
                              Null<Real>();
            if (result == Null<Real>() && blackNearTheForward(stdDev, strike_, forward_))
                result = blackValueNearTheForward(sign_, strike_, forward_, difference_, stdDev, x_, N_);
            if (result == Null<Real>())
            {
                Real temp = halfOptionType_ * stdDev;
                Real d = signedMoneyness_ / stdDev;
                Real signedD1 = d + temp;
                Real signedD2 = d - temp;
                result = signedForward_ * N_(signedD1) - signedStrike_ * N_(signedD2);
            }
            // numerical inaccuracies can yield a negative answer
            return (std::max(Real(0.0), result) - undiscountedBlackPrice_) * scale_;
        }
        Real derivative(Real stdDev) const
        {
#if defined(QL_EXTRA_SAFETY_CHECKS)
            QL_REQUIRE(stdDev >= 0.0, "stdDev (" << stdDev << ") must be non-negative");
#endif
            // d1 as the value takes it: from log(F / K), near the forward d1 was up to QL_EPSILON / (2 s) off, and at
            // QL_EPSILON the slope 81 times too steep for Newton's steps to reach the root (#650).
            Real signedD1 = blackNearTheForward(stdDev, strike_, forward_) ?
                                x_ / stdDev + 0.5 * stdDev :
                                signedMoneyness_ / stdDev + halfOptionType_ * stdDev;
            Real slope = std::fabs(signedForward_) * N_.derivative(signedD1);
            // A put's d1 lies past the cut before its d2 does, and F n(d1) = K n(d2) (#669).
            if (slope == 0.0 && outOfTheMoney_)
                slope = lower_ * N_.derivative(std::fabs(xOutOfTheMoney_) / stdDev - 0.5 * stdDev);
            return slope * scale_;
        }
        // |log(F / K)| on the sums, as the value takes it out of the money.
        Real absoluteLogRatio() const { return std::fabs(xOutOfTheMoney_); }

      private:
        Integer sign_;
        Real halfOptionType_;
        Real signedStrike_, signedForward_, strike_, forward_, lower_, difference_;
        Real undiscountedBlackPrice_, signedMoneyness_, x_;
        Real xOutOfTheMoney_;
        bool outOfTheMoney_;
        Real scale_ = 1.0;
        CumulativeNormalDistribution N_;
    };

    namespace
    {
        // The helper on stdDev / unit, with its derivative there (#650).
        class BlackImpliedStdDevHelperInUnits
        {
          public:
            BlackImpliedStdDevHelperInUnits(const BlackImpliedStdDevHelper& f, Real unit) : f_(f), unit_(unit) {}
            Real operator()(Real y) const { return f_(unit_ * y); }
            Real derivative(Real y) const { return unit_ * f_.derivative(unit_ * y); }

          private:
            const BlackImpliedStdDevHelper& f_;
            Real unit_;
        };

        // Where blackFormulaImpliedStdDev() checks its answer against the price a whole accuracy below it: where
        // V / vega, about s^3 / log(F / K)^2 far out of the money, can lie below this many accuracies (#670).
        constexpr Real newtonShortStepCheck = 4.0;
    }


    Real blackFormulaImpliedStdDev(Option::Type optionType,
                                   Real strike,
                                   Real forward,
                                   Real blackPrice,
                                   Real discount,
                                   Real displacement,
                                   Real guess,
                                   Real accuracy,
                                   Natural maxIterations)
    {
        checkParameters(strike, forward, displacement);

        QL_REQUIRE(discount > 0.0, "discount (" << discount << ") must be positive");

        QL_REQUIRE(blackPrice >= 0.0, "option price (" << blackPrice << ") must be non-negative");
        // check the price of the "other" option implied by put-call paity
        Real otherOptionPrice = blackPrice - Integer(optionType) * (forward - strike) * discount;
        const Real rounding = discount * roundingOfIntrinsicValue(strike + displacement, forward + displacement);
        if (otherOptionPrice < 0.0 && otherOptionPrice >= -rounding)
            otherOptionPrice = 0.0;
        QL_REQUIRE(otherOptionPrice >= 0.0, "negative "
                                                << Option::Type(-1 * optionType) << " price (" << otherOptionPrice
                                                << ") implied by put-call parity. No solution exists for " << optionType
                                                << " strike " << strike << ", forward " << forward << ", price "
                                                << blackPrice << ", deflator " << discount);

        // solve for the out-of-the-money option which has
        // greater vega/price ratio, i.e.
        // it is numerically more robust for implied vol calculations
        const bool inTheMoney =
            (optionType == Option::Put && strike > forward) || (optionType == Option::Call && strike < forward);
        if (inTheMoney)
        {
            optionType = Option::Type(-Integer(optionType));
            blackPrice = otherOptionPrice;
        }

        // Both take the forward and the strike before the displacement: the helper so that it takes their difference
        // from them, not from their sums (#651), and the guess so that it adds the displacement once (#674).
        if (guess == Null<Real>())
            guess =
                blackFormulaImpliedStdDevApproximation(optionType, strike, forward, blackPrice, discount, displacement);
        else
            QL_REQUIRE(guess >= 0.0, "stdDev guess (" << guess << ") must be non-negative");
        BlackImpliedStdDevHelper f(optionType, strike, forward, blackPrice / discount, displacement);
        NewtonSafe solver;
        solver.setMaxEvaluations(maxIterations);
        Real minSdtDev = 0.0, maxStdDev = 24.0; // 24 = 300% * sqrt(60)
        // In the money, a price within its rounding of the value at a standard deviation of 0 can lie on either side of
        // it. Below it 0 is the answer. Above it parity leaves the other option that rounding for a price, which far
        // enough in the money is more than that option can be worth, and the solver found no root (#677): there 0 is
        // the answer too.
        if (inTheMoney && blackPrice > 0.0 && blackPrice <= rounding && f(maxStdDev) < 0.0)
            return 0.0;
        // The solver's steps don't shrink below an ulp of the root, so at an accuracy of less than a few of its ulps
        // it can run out of evaluations: from a root of about 1 up, below an ulp of it (#672). The first solve takes
        // at least 16 QL_EPSILON times the bracket's end, 16 ulps of any root in it or more; an accuracy that isn't
        // positive is refused, as before.
        const Real firstAccuracy = accuracy > 0.0 ? std::max(accuracy, 16.0 * QL_EPSILON * maxStdDev) : accuracy;
        Real stdDev = solver.solve(f, firstAccuracy, guess, minSdtDev, maxStdDev);
        // The last solve's unit, and its accuracy in that unit.
        Real unit = 1.0, accuracyInUnits = firstAccuracy;
        if (accuracy < firstAccuracy && stdDev > 0.0)
        {
            // Below that the root found is the guess of a second solve, on stdDev / unit: unit is a power of two, so
            // each of its steps and tests is the one on stdDev divided exactly, at the accuracy asked or at 16 ulps of
            // the root found, whichever is more, as the solver takes an accuracy below QL_EPSILON as QL_EPSILON. Near
            // the forward the first solve's accuracy can be more than the standard deviation itself (#650). unit is
            // at least 2^-1000, so that 24 / unit is finite.
            unit = std::ldexp(1.0,
                              std::max({std::ilogb(accuracy) - std::ilogb(QL_EPSILON), std::ilogb(stdDev) + 4, -1000}));
            accuracyInUnits = std::max(accuracy / unit, QL_EPSILON);
            const BlackImpliedStdDevHelperInUnits g(f, unit);
            stdDev = unit * solver.solve(g, accuracy / unit, stdDev / unit, minSdtDev / unit, maxStdDev / unit);
        }
        // Far out of the money the solver's step, (V - P) / vega = Delta (1 - P / V), is about Delta = V / vega, about
        // s^3 / x^2, wherever the price at the iterate is many times the target, however far below it the root lies,
        // and the solve stops on the first step shorter than the accuracy: where Delta is below it, up to 0.56 of s
        // above the root (#670). The value is convex there, so only a step from above stops short, and the answer is
        // more than the accuracy off only where the price a whole accuracy below it is still above the target. There
        // Brent's method takes the root between 0 and that point: it stops on the bracket's width, within the accuracy.
        const Real stepAccuracy = unit * accuracyInUnits, x = f.absoluteLogRatio();
        if (stdDev > stepAccuracy && stdDev * stdDev * stdDev < newtonShortStepCheck * stepAccuracy * x * x)
        {
            const BlackImpliedStdDevHelperInUnits g(f, unit);
            const Real below = stdDev / unit - accuracyInUnits;
            if (g(below) > 0.0)
            {
                Brent brent;
                brent.setMaxEvaluations(maxIterations);
                stdDev = unit * brent.solve(g, accuracyInUnits, 0.5 * below, 0.0, below);
            }
        }
        QL_ENSURE(stdDev >= 0.0, "stdDev (" << stdDev << ") must be non-negative");
        return stdDev;
    }

    Real blackFormulaImpliedStdDev(const ext::shared_ptr<PlainVanillaPayoff>& payoff,
                                   Real forward,
                                   Real blackPrice,
                                   Real discount,
                                   Real displacement,
                                   Real guess,
                                   Real accuracy,
                                   Natural maxIterations)
    {
        return blackFormulaImpliedStdDev(payoff->optionType(), payoff->strike(), forward, blackPrice, discount,
                                         displacement, guess, accuracy, maxIterations);
    }


    namespace
    {
        Real Np(Real x, Real v)
        {
            return CumulativeNormalDistribution()(x / v + 0.5 * v);
        }
        Real Nm(Real x, Real v)
        {
            return std::exp(-x) * CumulativeNormalDistribution()(x / v - 0.5 * v);
        }
        Real phi(Real x, Real v)
        {
            const Real ax = 2 * std::fabs(x);
            const Real v2 = v * v;
            return (v2 - ax) / (v2 + ax);
        }
        Real F(Real v, Real x, Real cs, Real w)
        {
            return cs + Nm(x, v) + w * Np(x, v);
        }
        // Also sets rounding to about how far q's rounding moves G, over QL_EPSILON: q is known to about QL_EPSILON q,
        // which moves its quantile k by that over the normal density n(k), and G by its slope in k, G / root on either
        // branch, times that. q / n(k) is the Mills ratio M(-k), at most sqrt(pi / 2), where k <= 0, and
        // q M(k) / (1 - q), M(k) at most sqrt(pi / 2) and 1 / k, where k > 0, growing as q nears 1 (#671, #672).
        Real G(Real v, Real x, Real cs, Real w, Real& rounding)
        {
            const Real q = F(v, x, cs, w) / (1 + w);

            // Acklam's inverse w/o Halley's refinement step
            // does not provide enough accuracy. But both together are
            // slower than the boost replacement.
            const Real k = MaddockInverseCumulativeNormal()(q);
            const Real root = std::sqrt(k * k + 2 * std::fabs(x));

            // k + root cancels for k well below 0.
            const Real g = k >= 0.0 ? Real(k + root) : Real(2 * std::fabs(x) / (root - k));
            const Real sqrtHalfPi = 1.25331413731550025121;
            rounding =
                (root > 0.0 ? g / root : 1.0) * (k > 0.0 ? q * std::min(sqrtHalfPi, 1.0 / k) / (1.0 - q) : sqrtHalfPi);
            return g;
        }
    }

    namespace
    {
        // Where blackFormulaImpliedStdDevLiRS() hands over to Newton's method within a factor 2 of the forward, and
        // from how many standard deviations out by its guess (#670).
        constexpr Real lirsNearForwardGuess = 0x1p-20, lirsNearForwardAccuracy = 0x1p-46, lirsFarOutOfTheMoney = 5.0;

        // Whether the root lies within blackFormulaImpliedStdDev()'s search: it takes the option out of the money, at
        // the price it takes for it, and searches standard deviations up to 24, so where that option's value there
        // reaches the price, and where its first test doesn't take 0 for the root: where the price times the power
        // of two BlackImpliedStdDevHelper takes stays below about 8.7e-29, as at prices below about 8e-330 of the most
        // the option can be worth, the value at 0 is close to zero.
        bool newtonBracketsTheRoot(
            Option::Type optionType, Real strike, Real forward, Real blackPrice, Real discount, Real displacement)
        {
            if ((optionType == Option::Put && strike > forward) || (optionType == Option::Call && strike < forward))
            {
                blackPrice = std::max(blackPrice - Integer(optionType) * (forward - strike) * discount, Real(0.0));
                optionType = optionType == Option::Put ? Option::Call : Option::Put;
            }
            const BlackImpliedStdDevHelper f(optionType, strike, forward, blackPrice / discount, displacement);
            return !close(f(0.0), 0.0) && f(24.0) >= 0.0;
        }
    }

    Real blackFormulaImpliedStdDevLiRS(Option::Type optionType,
                                       Real strike,
                                       Real forward,
                                       Real blackPrice,
                                       Real discount,
                                       Real displacement,
                                       Real guess,
                                       Real w,
                                       Real accuracy,
                                       Natural maxIterations)
    {

        QL_REQUIRE(discount > 0.0, "discount (" << discount << ") must be positive");

        QL_REQUIRE(blackPrice >= 0.0, "option price (" << blackPrice << ") must be non-negative");

        // The time value takes the forward less the strike before the displacement, and so does Newton's method below:
        // their sums keep it only to an ulp of the larger one (#651).
        const Real strikeBefore = strike, forwardBefore = forward;
        strike = strike + displacement;
        forward = forward + displacement;

        const Real timeValue =
            blackPrice / discount - std::max(Integer(optionType) * (forwardBefore - strikeBefore), 0.0);
        QL_REQUIRE(timeValue >= -roundingOfIntrinsicValue(strike, forward),
                   "option price (" << blackPrice << ") is below its intrinsic value");
        if (timeValue <= 0.0)
            return 0.0;
        // In the money, a time value within the price's rounding can also be more than the option's can be, far enough
        // from the forward: 0 is the answer there too (#677).
        const bool inTheMoney = Integer(optionType) * (forwardBefore - strikeBefore) > 0.0;
        const Real mostTimeValue = std::min(forward, strike);
        if (inTheMoney && timeValue >= mostTimeValue && timeValue <= roundingOfIntrinsicValue(strike, forward))
            return 0.0;

        if (guess == Null<Real>())
        {
            // On the forward and the strike before the displacement where it's one the approximation takes (#651).
            const auto approximation = [&](Option::Type type, Real price)
            {
                return displacement >= 0.0 ?
                           blackFormulaImpliedStdDevApproximationRS(type, strikeBefore, forwardBefore, price, discount,
                                                                    displacement) :
                           blackFormulaImpliedStdDevApproximationRS(type, strike, forward, price, discount);
            };
            guess = approximation(optionType, blackPrice);
            // In the money the price can round to the most the option can be worth, where the approximation is infinite
            // and the iteration ran out, while its time value is still less than the other option's most: it takes the
            // approximation for the other option there (#677).
            if (std::isinf(guess) && inTheMoney && timeValue < mostTimeValue)
                guess = approximation(Option::Type(-Integer(optionType)), timeValue * discount);
            // Too low to tell from no variance, and the iteration can't start from it.
            if (guess == 0.0)
                return 0.0;
        }
        else
        {
            QL_REQUIRE(guess > 0.0, "stdDev guess (" << guess << ") must be positive");
        }

        // By in-out duality, this is the out-of-the-money option's price over the
        // lower of the forward and the strike, with x below 0 whichever it is.
        const Real x = -std::fabs(std::log(forward / strike));
        const Real cs = timeValue / std::min(forward, strike);
        QL_REQUIRE(cs < 1.0, "option price (" << blackPrice << ") is at or above the most the option can be worth");

        // Within a factor 2 of the forward the rounding of the probability G passes to the quantile leaves the
        // standard deviation known only to about 1e-15 absolutely at a weight w of 1, and to about (1 + w) / 2 times
        // that above 1. So a standard deviation about that small can take a step to 0, where the next one takes
        // 0 / 0, or pass the quantile a probability above 1, and at an accuracy about that small the iteration runs
        // out of iterations or stops further off than asked (#650). There Newton's method on blackFormula()'s own
        // value near the forward takes it, from the same guess: below a guess of 2^-20, and below an accuracy of
        // 2^-46, (1 + w) / 2 times that above 1, where the guess is below 1. From about 1 up the iteration resolves
        // the standard deviation relatively, to the floor of its steps below.
        // Far out of the money its step is Newton's on the price, about s / c^2 at c = |x| / s standard deviations out
        // wherever the price at the iterate is many times the target, however far the root lies: from RS's guess, up
        // to 12 % above the root, it took about 0.1 c^2 steps, stopped short where s / c^2 is below the accuracy, and
        // from about 31 out ran out of its 100 iterations (#670). From 5 out by the guess Newton's method takes it,
        // which checks its own answer there, where the root lies within its search, up to a standard deviation of 24:
        // RS's guess can lie below 24 where the root doesn't.
        // A displacement below 0, which this iteration takes and Newton's method refuses, hands over on the sums.
        const Real newtonStrike = displacement >= 0.0 ? strikeBefore : strike,
                   newtonForward = displacement >= 0.0 ? forwardBefore : forward,
                   newtonDisplacement = displacement >= 0.0 ? displacement : 0.0;
        const bool nearTheForward = 0.5 * strike <= forward && forward <= 2.0 * strike;
        if ((nearTheForward &&
             (guess < lirsNearForwardGuess ||
              (guess < 1.0 && accuracy < lirsNearForwardAccuracy * std::max(1.0, 0.5 * (1.0 + w))))) ||
            (guess < 24.0 && -x >= lirsFarOutOfTheMoney * guess &&
             newtonBracketsTheRoot(optionType, newtonStrike, newtonForward, blackPrice, discount, newtonDisplacement)))
            return blackFormulaImpliedStdDev(optionType, newtonStrike, newtonForward, blackPrice, discount,
                                             newtonDisplacement, guess, accuracy, maxIterations);

        // Its step is alphaK times G - vk, known no closer than alphaK times an ulp of vk and G's rounding, so it can't
        // fall far below that floor, which can be many ulps of the standard deviation where q nears 1. Where twice the
        // floor is more than the accuracy, as outside the factor 2 at accuracies below about 1e-13 of the standard
        // deviation and below an ulp of it from about 1 up, the iteration stops on a step below it once its steps have
        // changed sign: until then the iterates approach the root from one side, and a step below the floor can be
        // less than what's left. It ran out of iterations (#671, #672).
        Size nIter = 0;
        Real dv, vk, vkp1 = guess, step = 0.0;
        bool atItsFloor;

        do
        {
            vk = vkp1;
            const Real alphaK = (1 + w) / (1 + phi(x, vk));
            // alphaK can reach the billions. As alphaK * G + (1 - alphaK) * vk, the step would be what's left of two
            // large numbers, with more rounding than the step needs, of a size that depends on the compiler's flags.
            Real rounding;
            vkp1 = vk + alphaK * (G(vk, x, cs, w, rounding) - vk);
            const Real previousStep = step;
            step = vkp1 - vk;
            dv = std::fabs(step);
            atItsFloor = dv <= 2.0 * alphaK * (vk + rounding) * QL_EPSILON && step * previousStep < 0.0;
        } while (dv > accuracy && !atItsFloor && ++nIter < maxIterations);

        QL_REQUIRE(dv <= accuracy || atItsFloor, "max iterations exceeded");
        QL_REQUIRE(vk >= 0.0, "stdDev (" << vk << ") must be non-negative");

        // The answer is the iterate after the last step, the step the stop measures: the iterate before it lies that
        // step away, up to the accuracy, and so could lie more than the accuracy from the root (#706). Where the
        // accuracy is coarser than vk the step can overshoot below 0, as from a guess well above the root at a weight
        // above 1, and 0 is then nearer any root.
        return std::max(vkp1, Real(0.0));
    }

    Real blackFormulaImpliedStdDevLiRS(const ext::shared_ptr<PlainVanillaPayoff>& payoff,
                                       Real forward,
                                       Real blackPrice,
                                       Real discount,
                                       Real displacement,
                                       Real guess,
                                       Real omega,
                                       Real accuracy,
                                       Natural maxIterations)
    {

        return blackFormulaImpliedStdDevLiRS(payoff->optionType(), payoff->strike(), forward, blackPrice, discount,
                                             displacement, guess, omega, accuracy, maxIterations);
    }


    Real
    blackFormulaCashItmProbability(Option::Type optionType, Real strike, Real forward, Real stdDev, Real displacement)
    {
        checkParameters(strike, forward, displacement);

        auto sign = Integer(optionType);

        if (stdDev == 0.0)
            return (forward * sign > strike * sign ? 1.0 : 0.0);

        const Real difference = forward - strike;
        forward = forward + displacement;
        strike = strike + displacement;
        if (strike == 0.0)
            return (optionType == Option::Call ? 1.0 : 0.0);
        Real d2 = logForwardOverStrike(forward, strike, difference) / stdDev - 0.5 * stdDev;
        CumulativeNormalDistribution phi;
        return phi(sign * d2);
    }

    Real blackFormulaCashItmProbability(const ext::shared_ptr<PlainVanillaPayoff>& payoff,
                                        Real forward,
                                        Real stdDev,
                                        Real displacement)
    {
        return blackFormulaCashItmProbability(payoff->optionType(), payoff->strike(), forward, stdDev, displacement);
    }

    Real
    blackFormulaAssetItmProbability(Option::Type optionType, Real strike, Real forward, Real stdDev, Real displacement)
    {
        checkParameters(strike, forward, displacement);

        auto sign = Integer(optionType);

        if (stdDev == 0.0)
            return (forward * sign > strike * sign ? 1.0 : 0.0);

        const Real difference = forward - strike;
        forward = forward + displacement;
        strike = strike + displacement;
        if (strike == 0.0)
            return (optionType == Option::Call ? 1.0 : 0.0);
        Real d1 = logForwardOverStrike(forward, strike, difference) / stdDev + 0.5 * stdDev;
        CumulativeNormalDistribution phi;
        return phi(sign * d1);
    }

    Real blackFormulaAssetItmProbability(const ext::shared_ptr<PlainVanillaPayoff>& payoff,
                                         Real forward,
                                         Real stdDev,
                                         Real displacement)
    {
        return blackFormulaAssetItmProbability(payoff->optionType(), payoff->strike(), forward, stdDev, displacement);
    }

    Real
    blackFormulaVolDerivative(Rate strike, Rate forward, Real stdDev, Real expiry, Real discount, Real displacement)
    {
        return blackFormulaStdDevDerivative(strike, forward, stdDev, discount, displacement) * std::sqrt(expiry);
    }

    Real blackFormulaStdDevDerivative(Rate strike, Rate forward, Real stdDev, Real discount, Real displacement)
    {
        checkParameters(strike, forward, displacement);
        QL_REQUIRE(stdDev >= 0.0, "stdDev (" << stdDev << ") must be non-negative");
        QL_REQUIRE(discount > 0.0, "discount (" << discount << ") must be positive");

        const Real difference = forward - strike;
        forward = forward + displacement;
        strike = strike + displacement;

        if (stdDev == 0.0 || strike == 0.0)
            return 0.0;

        Real d1 = logForwardOverStrike(forward, strike, difference) / stdDev + .5 * stdDev;
        return discount * forward * CumulativeNormalDistribution().derivative(d1);
    }

    Real blackFormulaStdDevDerivative(
        const ext::shared_ptr<PlainVanillaPayoff>& payoff, Real forward, Real stdDev, Real discount, Real displacement)
    {
        return blackFormulaStdDevDerivative(payoff->strike(), forward, stdDev, discount, displacement);
    }

    Real blackFormulaStdDevSecondDerivative(Rate strike, Rate forward, Real stdDev, Real discount, Real displacement)
    {
        checkParameters(strike, forward, displacement);
        QL_REQUIRE(stdDev >= 0.0, "stdDev (" << stdDev << ") must be non-negative");
        QL_REQUIRE(discount > 0.0, "discount (" << discount << ") must be positive");

        const Real difference = forward - strike;
        forward = forward + displacement;
        strike = strike + displacement;

        if (stdDev == 0.0 || strike == 0.0)
            return 0.0;

        const Real x = logForwardOverStrike(forward, strike, difference);
        Real d1 = x / stdDev + .5 * stdDev;
        const Real variance = stdDev * stdDev;
        Real d1p = -x / variance + .5;
        if (variance >= QL_MIN_POSITIVE_REAL && std::isfinite(d1) && std::isfinite(d1p))
            return discount * forward * NormalDistribution().derivative(d1) * d1p;

        // Below a standard deviation of 2^-511 s^2 is no longer a normal double, and below about 3e-153 x / s^2 can
        // overflow, as d1 does at an infinite standard deviation: the form above then loses its digits, or is infinite
        // or NaN. The value is D F (g / 2 - g b) with g = -d1 n(d1) and b = x / s^2, taken as 0 where the library's
        // density at d1 is 0. Elsewhere b is taken as (x / s) / s, which overflows only below a standard deviation of
        // about 2e-307, and there the value as D F g / 2 - (D F g (x / s)) / s, which leaves a double's range only
        // where the value does. g b taken as (g (x / s)) / s throughout would lose digits where x / s is below s, as
        // g (x / s) is then subnormal (#652).
        const Real density = NormalDistribution()(d1);
        if (density == 0.0)
            return 0.0;
        const Real g = -d1 * density, a = x / stdDev, b = a / stdDev;
        if (std::isfinite(b))
            return discount * forward * (.5 * g - g * b);
        return discount * forward * (.5 * g) - discount * forward * (g * a) / stdDev;
    }

    Real blackFormulaStdDevSecondDerivative(
        const ext::shared_ptr<PlainVanillaPayoff>& payoff, Real forward, Real stdDev, Real discount, Real displacement)
    {
        return blackFormulaStdDevSecondDerivative(payoff->strike(), forward, stdDev, discount, displacement);
    }

    Real bachelierBlackFormula(Option::Type optionType, Real strike, Real forward, Real stdDev, Real discount)
    {
        QL_REQUIRE(stdDev >= 0.0, "stdDev (" << stdDev << ") must be non-negative");
        QL_REQUIRE(discount > 0.0, "discount (" << discount << ") must be positive");
        Real d = (forward - strike) * Integer(optionType), h = d / stdDev;
        if (stdDev == 0.0)
            return discount * std::max(d, 0.0);
        CumulativeNormalDistribution phi;
        Real result = discount * (stdDev * phi.derivative(h) + d * phi(h));
        QL_ENSURE(result >= 0.0, "negative value (" << result << ") for " << stdDev << " stdDev, " << optionType
                                                    << " option, " << strike << " strike , " << forward << " forward");
        return result;
    }

    Real
    bachelierBlackFormula(const ext::shared_ptr<PlainVanillaPayoff>& payoff, Real forward, Real stdDev, Real discount)
    {
        return bachelierBlackFormula(payoff->optionType(), payoff->strike(), forward, stdDev, discount);
    }

    Real bachelierBlackFormulaForwardDerivative(
        Option::Type optionType, Real strike, Real forward, Real stdDev, Real discount)
    {
        QL_REQUIRE(stdDev >= 0.0, "stdDev (" << stdDev << ") must be non-negative");
        QL_REQUIRE(discount > 0.0, "discount (" << discount << ") must be positive");
        auto sign = Integer(optionType);
        if (stdDev == 0.0)
            return sign * std::max(1.0 * boost::math::sign((forward - strike) * sign), 0.0) * discount;
        Real d = (forward - strike) * sign, h = d / stdDev;
        CumulativeNormalDistribution phi;
        return sign * phi(h) * discount;
    }

    Real bachelierBlackFormulaForwardDerivative(const ext::shared_ptr<PlainVanillaPayoff>& payoff,
                                                Real forward,
                                                Real stdDev,
                                                Real discount)
    {
        return bachelierBlackFormulaForwardDerivative(payoff->optionType(), payoff->strike(), forward, stdDev,
                                                      discount);
    }

    static Real h(Real eta)
    {

        const static Real A0 = 3.994961687345134e-1;
        const static Real A1 = 2.100960795068497e+1;
        const static Real A2 = 4.980340217855084e+1;
        const static Real A3 = 5.988761102690991e+2;
        const static Real A4 = 1.848489695437094e+3;
        const static Real A5 = 6.106322407867059e+3;
        const static Real A6 = 2.493415285349361e+4;
        const static Real A7 = 1.266458051348246e+4;

        const static Real B0 = 1.000000000000000e+0;
        const static Real B1 = 4.990534153589422e+1;
        const static Real B2 = 3.093573936743112e+1;
        const static Real B3 = 1.495105008310999e+3;
        const static Real B4 = 1.323614537899738e+3;
        const static Real B5 = 1.598919697679745e+4;
        const static Real B6 = 2.392008891720782e+4;
        const static Real B7 = 3.608817108375034e+3;
        const static Real B8 = -2.067719486400926e+2;
        const static Real B9 = 1.174240599306013e+1;

        QL_REQUIRE(eta >= 0.0, "eta (" << eta << ") must be non-negative");

        const Real num = A0 + eta * (A1 + eta * (A2 + eta * (A3 + eta * (A4 + eta * (A5 + eta * (A6 + eta * A7))))));

        const Real den =
            B0 +
            eta * (B1 +
                   eta * (B2 + eta * (B3 + eta * (B4 + eta * (B5 + eta * (B6 + eta * (B7 + eta * (B8 + eta * B9))))))));

        return std::sqrt(eta) * (num / den);
    }

    Real bachelierBlackFormulaImpliedVolChoi(
        Option::Type optionType, Real strike, Real forward, Real tte, Real bachelierPrice, Real discount)
    {

        const static Real SQRT_QL_EPSILON = std::sqrt(QL_EPSILON);

        QL_REQUIRE(tte > 0.0, "tte (" << tte << ") must be positive");

        Real forwardPremium = bachelierPrice / discount;

        Real straddlePremium;
        if (optionType == Option::Call)
        {
            straddlePremium = 2.0 * forwardPremium - (forward - strike);
        }
        else
        {
            straddlePremium = 2.0 * forwardPremium + (forward - strike);
        }

        Real nu = (forward - strike) / straddlePremium;
        QL_REQUIRE(nu < 1.0 || close_enough(nu, 1.0), "nu (" << nu << ") must be <= 1.0");
        QL_REQUIRE(nu > -1.0 || close_enough(nu, -1.0), "nu (" << nu << ") must be >= -1.0");

        nu = std::max(-1.0 + QL_EPSILON, std::min(nu, 1.0 - QL_EPSILON));

        // nu / arctanh(nu) -> 1 as nu -> 0
        Real eta = (std::fabs(nu) < SQRT_QL_EPSILON) ? 1.0 : Real(nu / boost::math::atanh(nu));

        Real heta = h(eta);

        Real impliedBpvol = std::sqrt(M_PI / (2 * tte)) * straddlePremium * heta;

        return impliedBpvol;
    }

    namespace
    {

        boost::math::normal_distribution<Real> normal_dist;

        Real phi(const Real x)
        {
            return boost::math::pdf(normal_dist, x);
        }

        Real Phi(const Real x)
        {
            return boost::math::cdf(normal_dist, x);
        }

        Real PhiTilde(const Real x)
        {
            return Phi(x) + phi(x) / x;
        }

        Real inversePhiTilde(const Real PhiTildeStar)
        {
            QL_REQUIRE(PhiTildeStar < 0.0, "inversePhiTilde(" << PhiTildeStar << "): negative argument required");
            Real xbar;
            if (PhiTildeStar < -0.001882039271)
            {
                Real g = 1.0 / (PhiTildeStar - 0.5);
                Real xibar =
                    (0.032114372355 - g * g * (0.016969777977 - g * g * (2.6207332461E-3 - 9.6066952861E-5 * g * g))) /
                    (1.0 - g * g * (0.6635646938 - g * g * (0.14528712196 - 0.010472855461 * g * g)));
                xbar = g * (0.3989422804014326 + xibar * g * g);
            }
            else
            {
                Real h = std::sqrt(-std::log(-PhiTildeStar));
                xbar = (9.4883409779 - h * (9.6320903635 - h * (0.58556997323 + 2.1464093351 * h))) /
                       (1.0 - h * (0.65174820867 + h * (1.5120247828 + 6.6437847132E-5 * h)));
            }
            Real q = (PhiTilde(xbar) - PhiTildeStar) / phi(xbar);
            Real xstar =
                xbar +
                3.0 * q * xbar * xbar * (2.0 - q * xbar * (2.0 + xbar * xbar)) /
                    (6.0 + q * xbar * (-12.0 + xbar * (6.0 * q + xbar * (-6.0 + q * xbar * (3.0 + xbar * xbar)))));
            return xstar;
        }

    } // namespace

    Real bachelierBlackFormulaImpliedVol(
        Option::Type optionType, Real strike, Real forward, Real tte, Real bachelierPrice, Real discount)
    {

        Real theta = optionType == Option::Call ? 1.0 : -1.0;

        // compound bechelierPrice, so that effectively discount = 1

        bachelierPrice /= discount;

        // handle case strike = forward

        if (close_enough(strike, forward))
        {
            return bachelierPrice / (std::sqrt(tte) * phi(0.0));
        }

        // handle case strike != forward

        Real timeValue = bachelierPrice - std::max(theta * (forward - strike), 0.0);

        if (timeValue <= 0.0 && timeValue >= -roundingOfIntrinsicValue(strike, forward))
            return 0.0;

        QL_REQUIRE(timeValue > 0.0, "bachelierBlackFormulaImpliedVolExact(theta="
                                        << theta << ",strike=" << strike << ",forward=" << forward << ",tte=" << tte
                                        << ",price=" << bachelierPrice
                                        << "): option price implies negative time value (" << timeValue << ")");

        Real PhiTildeStar = -std::abs(timeValue / (strike - forward));
        Real xstar = inversePhiTilde(PhiTildeStar);
        Real impliedVol = std::abs((strike - forward) / (xstar * std::sqrt(tte)));

        return impliedVol;
    }

    Real bachelierBlackFormulaStdDevDerivative(Rate strike, Rate forward, Real stdDev, Real discount)
    {
        QL_REQUIRE(stdDev >= 0.0, "stdDev (" << stdDev << ") must be non-negative");
        QL_REQUIRE(discount > 0.0, "discount (" << discount << ") must be positive");

        if (stdDev == 0.0)
            return 0.0;

        Real d1 = (forward - strike) / stdDev;
        return discount * CumulativeNormalDistribution().derivative(d1);
    }

    Real bachelierBlackFormulaStdDevDerivative(const ext::shared_ptr<PlainVanillaPayoff>& payoff,
                                               Real forward,
                                               Real stdDev,
                                               Real discount)
    {
        return bachelierBlackFormulaStdDevDerivative(payoff->strike(), forward, stdDev, discount);
    }

    Real bachelierBlackFormulaAssetItmProbability(Option::Type optionType, Real strike, Real forward, Real stdDev)
    {
        QL_REQUIRE(stdDev >= 0.0, "stdDev (" << stdDev << ") must be non-negative");
        Real d = (forward - strike) * Integer(optionType);
        if (stdDev == 0.0)
            return (d > 0.0 ? 1.0 : 0.0);
        CumulativeNormalDistribution phi;
        Real result = phi(d / stdDev);
        return result;
    }

    Real bachelierBlackFormulaAssetItmProbability(const ext::shared_ptr<PlainVanillaPayoff>& payoff,
                                                  Real forward,
                                                  Real stdDev)
    {
        return bachelierBlackFormulaAssetItmProbability(payoff->optionType(), payoff->strike(), forward, stdDev);
    }
}
