/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2026 dudleylane

 This file is new in the dudleylane fork of QuantLib and is licensed
 under the GNU Affero General Public License v3.0 or later (AGPL-3.0+).
 See the LICENSE file in the repository root for the full license text.

 Unlike upstream QuantLib files (which remain under BSD-3-Clause — see
 LICENSE.TXT), this file and any derivative works of it are subject to
 the copyleft and network-use clauses of AGPL-3.0.

 This program is distributed in the hope that it will be useful, but WITHOUT
 ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 FOR A PARTICULAR PURPOSE.  See the license for more details.
*/

/*! \file blackformulatemplate.hpp
    \brief Engine-level AAD proof-of-concept: scalar-templated Black formula

    The companion file `aad.hpp` exposes `aadDerivative(f, x)` for any
    scalar function the user wraps themselves. This header demonstrates
    the next step: a pricing primitive (the Black-1976 lognormal call /
    put formula) re-templated on a scalar type `T`, so it can be
    instantiated either with `Real` (matches the existing
    `blackFormula()` to machine precision) or with `AADReal` (allows
    tape-based AD over the formula's inputs).

    This is the first file in the fork that demonstrates the
    template-parameterise-Real pattern. It is deliberately a tiny
    surface — a single free function — so the AAD-vs-non-AAD
    instantiation contract is easy to inspect. Generalising the
    pattern to BlackCalculator, AnalyticEuropeanEngine, and the
    process / curve hierarchy is a multi-week follow-up; this file
    establishes the pattern.

    Math operators on `T` must satisfy ADL with `std::log`, `std::log1p`,
    `std::exp`, `std::sqrt`, `std::erfc`, `std::acos`, and the standard
    arithmetic.
    CoDi-Pack's RealReverse satisfies these via its ADL overloads in the
    codi:: namespace.
*/

#ifndef quantlib_black_formula_template_hpp
#define quantlib_black_formula_template_hpp

#include <ql/errors.hpp>
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/mathconstants.hpp>
#include <ql/option.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <cmath>
#include <type_traits>

namespace QuantLib
{

    //! Black-1976 lognormal call / put price, scalar-templated.
    /*! \ingroup engines */
    /*! For `T = Real`, returns the same value as
        `blackFormula(optionType, strike, forward, stddev, discount, displacement)`
        from `ql/pricingengines/blackformula.hpp` (same cumulative-normal
        approximation; same displaced-lognormal handling; same value at
        zero volatility below `QL_EPSILON`, and the same near-forward form
        below `detail::blackNearForwardStdDev`, and up to
        `detail::blackSeriesStdDev` within a factor 2 of the strike). For
        `T = AADReal`, the
        returned value is differentiable via the active CoDi tape. The AAD
        branch uses `std::erfc` and the density's `std::exp` (CoDi provides
        overloads) rather than
        `CumulativeNormalDistribution`, which is not tape-aware; the
        Real branch uses `CumulativeNormalDistribution` to match
        `blackFormula()` to within a few ulps.  They run the same
        expressions, but GCC contracts their products into FMAs only
        from -O2, so code built at another level than the library can
        round differently.

        Inputs:
          optionType   : Option::Call or Option::Put
          strike       : strike price (kept as Real; not differentiable
                         in this MVP — extending the template to
                         differentiate w.r.t. K is a follow-up)
          forward      : forward of the underlying (T)
          stddev       : sigma * sqrt(T) (T)
          discount     : discount factor for the payoff date (T,
                         defaulted to 1.0)
          displacement : displaced-lognormal shift (Real, defaulted to 0).
                         Non-zero enables negative-rate / shifted-SABR
                         pricing. Matches upstream semantics:
                         `f' = f + s`, `k' = k + s`.

        Preconditions (enforced):
          stddev >= 0 (below QL_EPSILON, discount * intrinsic)
          strike + displacement >= 0
          forward + displacement > 0 (when stddev > 0)

        Pricing convention matches `blackFormula(...)` exactly for
        `T = Real`.
    */
    template <class T>
    T blackFormulaT(
        Option::Type optionType, Real strike, T forward, T stddev, T discount = T(1.0), Real displacement = 0.0)
    {
        QL_REQUIRE(strike + displacement >= 0.0, "blackFormulaT: strike + displacement must be non-negative "
                                                 "(strike="
                                                     << strike << ", displacement=" << displacement << ")");

        QL_REQUIRE(stddev >= T(0.0), "blackFormulaT: stddev must be non-negative");

        // Below QL_EPSILON, as in blackFormula(): return discount * intrinsic (#633).
        // Displacements cancel in the intrinsic (f+s) - (k+s) = f-k, so we use the
        // undisplaced diff.
        if (stddev < T(QL_EPSILON))
        {
            if (optionType == Option::Call)
            {
                T diff = forward - strike;
                return discount * ((diff > T(0.0)) ? diff : T(0.0));
            }
            else
            {
                T diff = strike - forward;
                return discount * ((diff > T(0.0)) ? diff : T(0.0));
            }
        }
        // Near the forward, as in blackFormula(), the forward less the strike is taken before the displacement: their
        // sums keep it only to an ulp of the larger one (#651).
        const T difference = forward - strike;
        T forward_adj = forward + displacement;
        T strike_adj = strike + displacement;
        QL_REQUIRE(forward_adj > T(0.0), "blackFormulaT: forward + displacement must be positive "
                                         "(forward="
                                             << forward << ", displacement=" << displacement << ")");

        using std::acos;
        using std::erfc;
        using std::exp;
        using std::log;
        using std::log1p;
        using std::sqrt;
        const Real sign = Integer(optionType);
        // 1/sqrt(2) and 1/sqrt(pi) in T, so that a wider T keeps its own precision in the tails; for a T whose values
        // are doubles they are the doubles the branches below took before, 0.7071067811865475 and M_1_SQRTPI (#658).
        const T invSqrt2 = T(1.0) / sqrt(T(2.0));
        const T invSqrtPi = T(1.0) / sqrt(acos(T(-1.0)));

        // Out of the money, for Real as in blackFormula(): from 2 standard deviations to the strike the two terms below
        // are about z / s times the value, and where only one of them lies past the cut, the other was the value (#660,
        // #669). Another T keeps the two terms: a wider one keeps their rounding to its own precision, finer than the
        // series of blackFormula()'s form, which stops at a double's.
        if constexpr (std::is_same_v<T, Real>)
        {
            const Real lower = forward_adj < strike_adj ? forward_adj : strike_adj;
            if (sign * difference < 0.0 && (std::fabs(difference) >= 1.75 * stddev * lower || stddev >= 64.0))
            {
                const Real x = 0.5 * strike_adj <= forward_adj && forward_adj <= 2.0 * strike_adj ?
                                   std::log1p(difference / strike_adj) :
                                   std::log(forward_adj / strike_adj);
                const Real value = detail::blackValueOutOfTheMoney(lower, x, stddev);
                if (value != Null<Real>())
                    return discount * value;
            }
        }

        if (stddev < T(detail::blackNearForwardStdDev))
        {
            // As in blackFormula(): F (N(d1) - N(d2)) + sign (F - K) N(sign d2),
            // with N(d1) - N(d2) from the density at d2, as F N(d1) - K N(d2)
            // cancels near the forward (#633).
            T x = log1p(difference / strike_adj);
            T d1 = x / stddev + 0.5 * stddev;
            T d2 = d1 - stddev;
            T density, nsd2;
            if constexpr (std::is_same_v<T, Real>)
            {
                CumulativeNormalDistribution N;
                density = N.derivative(d2);
                nsd2 = N(sign * d2);
            }
            else
            {
                density = exp(-0.5 * d2 * d2) * (invSqrt2 * invSqrtPi);
                nsd2 = 0.5 * erfc(-sign * d2 * invSqrt2);
            }
            T between = T(0.0);
            if (density != T(0.0))
                between = stddev * sqrt(strike_adj / forward_adj) * (1.0 + x * x / 24.0) * density;
            return discount * (forward_adj * between + sign * difference * nsd2);
        }

        if (stddev < T(detail::blackSeriesStdDev) && T(0.5 * strike_adj) <= forward_adj &&
            forward_adj <= T(2.0 * strike_adj))
        {
            // As in blackFormula() from there to detail::blackSeriesStdDev,
            // within a factor 2: the same form, with N(d1) - N(d2) from its
            // series around the midpoint c = x / s, as F N(d1) - K N(d2) kept
            // a rounding of the forward's size (#645); where n(c) is 0, the
            // two terms below.
            T x = log1p(difference / strike_adj);
            T d1 = x / stddev + 0.5 * stddev;
            T d2 = d1 - stddev;
            T c = x / stddev;
            T density, nsd2;
            if constexpr (std::is_same_v<T, Real>)
            {
                CumulativeNormalDistribution N;
                density = N.derivative(c);
                nsd2 = N(sign * d2);
            }
            else
            {
                density = exp(-0.5 * c * c) * (invSqrt2 * invSqrtPi);
                nsd2 = 0.5 * erfc(-sign * d2 * invSqrt2);
            }
            if (density != T(0.0))
            {
                T between = stddev * density * detail::normalDifferenceSeries(T(c * c), T(stddev * stddev));
                return discount * (forward_adj * between + sign * difference * nsd2);
            }
        }

        T d1 = log(forward_adj / strike_adj) / stddev + 0.5 * stddev;
        T d2 = d1 - stddev;

        // As in blackFormula(): evaluate N at sign*d directly, because
        // 1 - N(d) cancels once N(d) is close to 1 (#85).
        T nd1, nd2;
        if constexpr (std::is_same_v<T, Real>)
        {
            // Real path: match blackFormula()'s CumulativeNormalDistribution
            // approximation.
            CumulativeNormalDistribution N;
            nd1 = N(sign * d1);
            nd2 = N(sign * d2);
        }
        else
        {
            // AAD path: inline N(x) = 0.5*erfc(-x/sqrt(2)) so std::erfc's CoDi
            // overload propagates derivatives through the tape.  erf would
            // cancel in 1 + erf(x) for large negative x.
            nd1 = 0.5 * erfc(-sign * d1 * invSqrt2);
            nd2 = 0.5 * erfc(-sign * d2 * invSqrt2);
        }

        return discount * sign * (forward_adj * nd1 - strike_adj * nd2);
    }

}

#endif
