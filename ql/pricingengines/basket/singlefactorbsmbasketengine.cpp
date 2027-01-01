/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2024 Klaus Spanderen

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

/*! \file singlefactorbsmbasketengine.cpp
 */

#include <ql/exercise.hpp>
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/math/functional.hpp>
#include <ql/math/solvers1d/brent.hpp>
#include <ql/math/solvers1d/halley.hpp>
#include <ql/math/solvers1d/newton.hpp>
#include <ql/math/solvers1d/ridder.hpp>
#include <ql/pricingengines/basket/singlefactorbsmbasketengine.hpp>
#include <ql/pricingengines/basket/vectorbsmprocessextractor.hpp>
#include <ql/pricingengines/blackformula.hpp>

namespace QuantLib
{

    namespace
    {
        // A coefficient, or in the engine a forward, whose standard deviation has the other sign, which
        // SumExponentialsRootSolver::getRoot() and the engine refuse.
        void checkCoefficientSigns(const Array& a, const Array& sig)
        {
            for (Size i = 0; i < a.size(); ++i)
                QL_REQUIRE(a[i] * sig[i] >= 0.0, "a*sig should not be negative");
        }

        // What SumExponentialsRootSolver::getRoot() refuses: a strike at or below 0 where every coefficient is
        // positive too, which the engine doesn't refuse, as both its forms' limits find such a strike out of the
        // basket's reach (#665).
        void checkSingleFactorBasketInputs(const Array& a, const Array& sig, Real K)
        {
            checkCoefficientSigns(a, sig);

            const bool logProb = std::all_of(a.begin(), a.end(), [](Real x) -> bool { return x > 0; });

            QL_REQUIRE(K > 0 || !logProb, "non-positive strikes only allowed for spread options");
        }

        // ln(exp(a) + exp(b)), which neither exponential takes out of a double's range
        Real logOfSum(Real a, Real b)
        {
            const Real larger = std::max(a, b);
            return std::isinf(larger) ? larger : larger + std::log1p(std::exp(std::min(a, b) - larger));
        }

        // A term whose coefficient is 0 is 0 wherever its exponential is finite, but 0 exp(s x) is NaN once s x passes
        // about 709.78, in the function and both its derivatives, and the solvers saw no change of sign there and threw
        // on roots the other terms have (#666). Its standard deviation is taken as 0, as the engine takes that of an
        // asset whose forward is 0 (#655), so that the term is 0 everywhere and the loops stay as they are.
        Array withoutWeightlessDeviations(const Array& a, Array sig)
        {
            for (Size i = 0; i < a.size() && i < sig.size(); ++i)
                if (a[i] == 0.0)
                    sig[i] = 0.0;
            return sig;
        }

        // From its guess, within [-10, 10], the solvers' search for a bracket widens it by 2.6 times at each of its
        // evaluations of the function, which count against the solver's 100 with the solve's. Where a standard
        // deviation s_j that isn't 0 is small, the root, about ln((K - C) / a_j) / s_j where the basket reaches the
        // strike K through that asset alone, C the other terms' sum, can lie past what the search reaches with
        // evaluations left for the solve: the engine threw below s_j of about 1e-38 (#656). A root within searchReach
        // of 0 takes the search and the solve at most 29 evaluations on a line, and 94 on a step, where the search
        // widens the bracket on alternate sides and the solve bisects.
        constexpr Real searchReach = 1e10;

        // The root's size is at most the logarithm of a ratio of sums of at most n doubles, about 1454 + ln n, over
        // some asset's standard deviation, so it lies within [-searchReach, searchReach] wherever every standard
        // deviation that isn't 0 is at least 1500 / searchReach.
        bool searchReachesTheRoot(const Array& stdDev)
        {
            return std::all_of(stdDev.begin(), stdDev.end(),
                               [](Real s) -> bool { return s == 0.0 || std::fabs(s) * searchReach >= 1500.0; });
        }

        // Where the root of f, which rises with x, lies: 1 where f is below 0 at searchReach, -1 where it is above 0
        // at -searchReach, and 0 otherwise, where the root lies within the reach or f isn't a number at its ends.
        template <class F>
        int sideOfTheRoot(const F& f)
        {
            if (f(searchReach) < 0.0)
                return 1;
            return f(-searchReach) > 0.0 ? -1 : 0;
        }

        // The root of f, which rises with x, on the given side of [-searchReach, searchReach]: the span from the reach
        // to the largest double, halved at the geometric mean of its ends until they lie within a factor 2, which
        // takes 10 evaluations, then Brent's method on it; +inf or -inf where f is still on the reach's side of 0 at
        // the largest double. Brent's method doesn't close in its 100 evaluations a bracket many orders of magnitude
        // wider than the root: one from bounds on the terms, whose far end the smallest standard deviation sets,
        // didn't where a larger one sets the root.
        template <class F>
        Real rootPastTheSearch(const F& f, int side, Real xTol)
        {
            // rises with y, and is below 0 at searchReach
            const auto g = [&f, side](Real y) -> Real { return side * f(side * y); };
            if (g(QL_MAX_REAL) < 0.0)
                return side * std::numeric_limits<Real>::infinity();
            Real lower = searchReach, upper = QL_MAX_REAL;
            while (upper > 2.0 * lower)
            {
                const Real middle = std::sqrt(lower) * std::sqrt(upper);
                if (g(middle) < 0.0)
                    lower = middle;
                else
                    upper = middle;
            }
            return side * QuantLib::Brent().solve(g, xTol, 0.5 * lower + 0.5 * upper, lower, upper);
        }
    }

    namespace detail
    {
        SumExponentialsRootSolver::SumExponentialsRootSolver(Array a, Array sig, Real K)
        : a_(std::move(a)), sig_(withoutWeightlessDeviations(a_, std::move(sig))), K_(K)
        {
            QL_REQUIRE(a_.size() == sig_.size(), "Arrays must have the same size");
        }

        Real SumExponentialsRootSolver::operator()(Real x) const
        {
            ++fCtr_;

            Real s = 0.0;
            for (Size i = 0; i < a_.size(); ++i)
                s += a_[i] * std::exp(sig_[i] * x);
            return s - K_;
        }

        Real SumExponentialsRootSolver::derivative(Real x) const
        {
            ++fPrimeCtr_;

            Real s = 0.0;
            for (Size i = 0; i < a_.size(); ++i)
                s += a_[i] * sig_[i] * std::exp(sig_[i] * x);
            return s;
        }

        Real SumExponentialsRootSolver::secondDerivative(Real x) const
        {
            ++fDoublePrimeCtr_;

            Real s = 0.0;
            for (Size i = 0; i < a_.size(); ++i)
                s += a_[i] * squared(sig_[i]) * std::exp(sig_[i] * x);
            return s;
        }

        Size SumExponentialsRootSolver::getFCtr() const
        {
            return fCtr_;
        }

        Size SumExponentialsRootSolver::getDerivativeCtr() const
        {
            return fPrimeCtr_;
        }

        Size SumExponentialsRootSolver::getSecondDerivativeCtr() const
        {
            return fDoublePrimeCtr_;
        }

        Real SumExponentialsRootSolver::getRoot(Real xTol, Strategy strategy) const
        {
            checkSingleFactorBasketInputs(a_, sig_, K_);

            // linear approximation
            const Array attr = a_ * sig_;
            const Real denom = std::accumulate(attr.begin(), attr.end(), Real(0.0));
            const Real xInit =
                (std::abs(denom) > 1000 * QL_EPSILON) ?
                    std::min(10.0, std::max(-10.0, (K_ - std::accumulate(a_.begin(), a_.end(), Real(0.0))) / denom)) :
                    Real(0.0);

            switch (strategy)
            {
                case Brent:
                    return QuantLib::Brent().solve(*this, xTol, xInit, 1.0);
                case Newton:
                    return QuantLib::Newton().solve(*this, xTol, xInit, 1.0);
                case Ridder:
                    return QuantLib::Ridder().solve(*this, xTol, xInit, 1.0);
                case Halley:
                    return QuantLib::Halley().solve(*this, xTol, xInit, 1.0);
                default:
                    QL_FAIL("unknown strategy type");
            }
        }
    }

    SingleFactorBsmBasketEngine::SingleFactorBsmBasketEngine(
        std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>> p, Real xTol)
    : xTol_(xTol), n_(p.size()), processes_(std::move(p))
    {

        std::for_each(processes_.begin(), processes_.end(), [this](const auto& p) { registerWith(p); });
    }

    void SingleFactorBsmBasketEngine::calculate() const
    {
        const ext::shared_ptr<AverageBasketPayoff> avgPayoff =
            ext::dynamic_pointer_cast<AverageBasketPayoff>(arguments_.payoff);
        QL_REQUIRE(avgPayoff, "average basket payoff expected");
        const ext::shared_ptr<PlainVanillaPayoff> payoff =
            ext::dynamic_pointer_cast<PlainVanillaPayoff>(avgPayoff->basePayoff());
        QL_REQUIRE(payoff, "non-plain vanilla payoff given");
        const Real strike = payoff->strike();

        const Array weights = avgPayoff->weights();
        QL_REQUIRE(n_ == weights.size(), "wrong number of weights arguments in payoff");

        const ext::shared_ptr<EuropeanExercise> exercise =
            ext::dynamic_pointer_cast<EuropeanExercise>(arguments_.exercise);
        QL_REQUIRE(exercise, "not an European exercise");
        const Date maturityDate = exercise->lastDate();

        const detail::VectorBsmProcessExtractor pExtractor(processes_);
        const Array s = pExtractor.getSpot();
        const Array dq = pExtractor.getDividendYieldDf(maturityDate);
        const DiscountFactor dr0 = pExtractor.getInterestRateDf(maturityDate);

        Array stdDev = pExtractor.getBlackStdDev(maturityDate);

        const Array fwdBasket = weights * s * dq / dr0;

        // An asset whose forward is 0, as one whose weight is 0, adds 0 to the basket, but its volatility had kept a
        // basket whose other assets have none from the value without volatility below, and in either form's function
        // its term, 0 exp(s_i x) or 0 expm1(s_i x - s_i^2 / 2), is 0 times infinity, NaN, once the exponential
        // overflows: there the solvers' search for a bracket saw no change of sign, and the engine threw on strikes
        // the basket without the asset reached (#655). Its standard deviation is taken as 0, so that the basket prices
        // as it does without the asset wherever that basket prices; where the exponential is finite its term was 0.
        for (Size i = 0; i < n_; ++i)
            if (fwdBasket[i] == 0.0)
                stdDev[i] = 0.0;

        // first check if all vols are zero -> intrinsic case
        if (std::all_of(stdDev.begin(), stdDev.end(), [](Real x) -> bool { return close_enough(x, 0.0); }))
        {
            const Real forward = std::accumulate(fwdBasket.begin(), fwdBasket.end(), Real(0.0));
            results_.value = dr0 * payoff->operator()(forward);

            // what d below tends to as the volatilities go to zero
            results_.additionalResults["d"] =
                forward == strike ? Real(0.0) : std::copysign(std::numeric_limits<Real>::infinity(), forward - strike);
        }
        else
        {
            const CumulativeNormalDistribution N;
            const Real cp = (payoff->optionType() == Option::Call) ? 1.0 : -1.0;

            const Array v = stdDev * stdDev;

            Array a = fwdBasket * Exp(-0.5 * v);
            // A strike at or below 0 where every coefficient is positive lies out of the basket's reach, and both
            // forms' limits below take the option's certain value: the engine had refused it, and priced it beside an
            // asset whose forward is 0, whose coefficient is 0 (#665). A coefficient has its forward's sign but
            // underflows to 0 from a standard deviation of about 38.6, where this check passed a sold asset at a
            // positive one (#734), so it takes the forwards.
            checkCoefficientSigns(fwdBasket, stdDev);

            // Both forms below take d as -x, x the root of a function that rises with x, a sum of a term for each
            // asset: constant where the asset has no volatility (above, an asset without a forward has none), rising
            // from 0 to +inf where the forward and the standard deviation are positive and from -inf to 0 where both
            // are negative (the input check refuses opposite signs). Here at least one term rises or falls. Where the
            // function's limits as x goes to -inf and +inf have one sign it has no root, and the solver threw (#644):
            // the basket stays on one side of the strike, and the option is worth D max(cp (F - K), 0) for sure, with
            // d +inf where the basket stays above the strike and -inf where it stays below, as without volatility
            // above. Each form takes its own function's limits, summed as the function sums them, so that its solver
            // runs only where the function changes sign: near C, the constant terms' sum, the two forms' limits round
            // apart.
            bool rises = false, falls = false;
            Real constant = 0.0, risingLimit = 0.0, fallingLimit = 0.0;
            for (Size i = 0; i < n_; ++i)
            {
                if (stdDev[i] == 0.0)
                    constant += fwdBasket[i];
                else if (stdDev[i] > 0.0)
                {
                    rises = true;
                    risingLimit -= fwdBasket[i];
                }
                else
                {
                    falls = true;
                    fallingLimit -= fwdBasket[i];
                }
            }
            const Real infinity = std::numeric_limits<Real>::infinity();
            const auto takeTheCertainValue = [&](Real d)
            {
                results_.value =
                    dr0 * payoff->operator()(std::accumulate(fwdBasket.begin(), fwdBasket.end(), Real(0.0)));
                results_.additionalResults["d"] = d;
            };
            const auto outOfReach = [&](Real lower, Real upper) -> bool
            {
                lower = falls ? -infinity : lower;
                upper = rises ? infinity : upper;
                if (!(lower >= 0.0 || upper <= 0.0))
                    return false;
                takeTheCertainValue(upper <= 0.0 ? -infinity : infinity);
                return true;
            };

            // Where a standard deviation is small enough that the root can lie past the search's reach, each form
            // finds on which side of the reach it lies, and past the reach takes it as rootPastTheSearch() does
            // (#656); where it lies past every double the option is worth the certain value, as where the basket never
            // reaches the strike, with d -inf where the root lies above every double and +inf where it lies below.
            // Within the reach the search finds the root as before.
            const bool searchReaches = searchReachesTheRoot(stdDev);

            // Near the forward the two terms of cp D (sum_i F_i N(cp (d + s_i)) - K N(cp d)), below, are each about
            // F N(cp d), and they cancel to below their rounding: options there priced below zero, down to -6.9e-15
            // (#634), and from 2^-26 up they kept a rounding of the forward's size, 1.4e-7 of the value within two
            // standard deviations at 2^-26, with d from the main root only to about QL_EPSILON / s (#659). So where
            // sum_i F_i s_i, s_i each asset's standard deviation, is below 2^-10, until #849 2^-26, of
            // sum_i |F_i|, or below 2^-3 (detail::blackSeriesStdDev) of it where the basket's forward and the strike
            // lie within a factor 2 of each other, both above 0 or, as a spread's can, both below, as Black's formula
            // takes its forms near the forward, the price is taken as
            // D [sum_i F_i (N(d + s_i) - N(d)) + cp (F - K) N(cp d)], F the sum of the forwards: each difference from
            // the density at its midpoint c_i = d + s_i / 2 where the density at d isn't 0, by the series below where
            // |s_i| max(1, |c_i|) < 2^-4 and, from 2^-26 up, by #645's six terms where |s_i| < 2^-3 and
            // |c_i s_i| <= log 2, and as a difference of N on its tail's side elsewhere. N keeps about QL_EPSILON
            // absolutely, so such a difference keeps about QL_EPSILON / (0.4 s_i) of itself near the forward, as the
            // two terms do: the form gains digits only where a difference comes from a series. Where the density at d
            // is 0, from |d| of about 38.6, the series' terms are 0, but their powers of c_i overflow from
            // |d| of about 2.4e51, which a root past the search's reach gives, and they were NaN (#656). d is -x, x the
            // root of sum_i F_i expm1(s_i x - s_i^2 / 2) = K - F, which keeps the digits that sum_i a_i exp(s_i x) = K
            // rounds away near 1; the solver takes it divided by sum_i F_i s_i, so that its test on the function's
            // value can't stop it short of the root. The price is largest at d, so d's error moves it only at second
            // order.
            //
            // Below 2^-10 the form is taken at every strike, for the solver's sake. sum_i a_i exp(s_i x) keeps a
            // rounding of the forwards' size, so in x it moves in steps of about QL_EPSILON sum_i |F_i| / sum_i F_i
            // s_i. Where those were wider than what the solver closes its bracket to, about half its accuracy, it could
            // find the root on a step on which the sum is never K, as where the compiler fuses the multiplication and
            // the addition, and spend its other evaluations on halving the far end of the bracket: the engine refused
            // spreads of small standard deviations for it (#849). At 2^-10 the steps are a fifth of that at the default
            // accuracy. In the form's function every term has the sign of x but within |s_i| / 2 of 0, so nothing
            // cancels.
            Real slope = 0.0, size = 0.0;
            for (Size i = 0; i < n_; ++i)
            {
                slope += fwdBasket[i] * stdDev[i];
                size += std::abs(fwdBasket[i]);
            }

            const Real forward = std::accumulate(fwdBasket.begin(), fwdBasket.end(), Real(0.0));
            const bool nearTheForward =
                slope < 0x1p-10 * size ||
                (slope < detail::blackSeriesStdDev * size && ((0.5 * strike <= forward && forward <= 2.0 * strike) ||
                                                              (2.0 * strike <= forward && forward <= 0.5 * strike)));
            if (slope > 0.0 && nearTheForward)
            {
                const Real strikeLessForward = strike - forward;
                if (outOfReach(risingLimit - strikeLessForward, fallingLimit - strikeLessForward))
                    return;

                const auto f = [&](Real x) -> Real
                {
                    Real sum = 0.0;
                    for (Size i = 0; i < n_; ++i)
                        sum += fwdBasket[i] * std::expm1(stdDev[i] * x - 0.5 * v[i]);
                    return (sum - strikeLessForward) / slope;
                };
                const int side = searchReaches ? 0 : sideOfTheRoot(f);
                const Real root = side == 0 ?
                                      QuantLib::Brent().solve(
                                          f, xTol_, std::min(10.0, std::max(-10.0, strikeLessForward / slope)), 1.0) :
                                      rootPastTheSearch(f, side, xTol_);
                if (std::isinf(root))
                {
                    takeTheCertainValue(-root);
                    return;
                }
                const Real d = -root;

                const Real nd = N.derivative(d);
                const bool aboveTheSwitch = !(slope < detail::blackNearForwardStdDev * size);
                Real nearSum = 0.0, farSum = 0.0;
                for (Size i = 0; i < n_; ++i)
                {
                    const Real si = stdDev[i], c = d + 0.5 * si;
                    if (nd > 0.0 && std::abs(si) * std::max(1.0, std::abs(c)) < 0x1p-4)
                    {
                        // N(d + s) - N(d) = n(c) s (1 + s^2 He_2(c) / 24 + s^4 He_4(c) / 1920 + s^6 He_6(c) / 322560),
                        // to about QL_EPSILON of itself here, with n(c) = n(d) exp(-s (d / 2 + s / 8))
                        const Real cc = c * c;
                        nearSum += fwdBasket[i] * si * std::exp(-si * (0.5 * d + 0.125 * si)) *
                                   (1.0 + v[i] * (cc - 1.0) / 24.0 + v[i] * v[i] * ((cc - 6.0) * cc + 3.0) / 1920.0 +
                                    v[i] * v[i] * v[i] * (((cc - 15.0) * cc + 45.0) * cc - 15.0) / 322560.0);
                    }
                    else if (aboveTheSwitch && nd > 0.0 && std::abs(si) < detail::blackSeriesStdDev &&
                             std::abs(c * si) <= M_LN2)
                    {
                        // N(d + s) - N(d) = n(c) s S(c^2, s^2), S #645's six terms, whose first term left out is
                        // at most 4.8e-16 of the sum here, with n(c) as above
                        nearSum += fwdBasket[i] * si * std::exp(-si * (0.5 * d + 0.125 * si)) *
                                   detail::normalDifferenceSeries(c * c, v[i]);
                    }
                    else
                        farSum += fwdBasket[i] * (c <= 0.0 ? N(d + si) - N(d) : N(-d) - N(-d - si));
                }

                results_.value = dr0 * (nd * nearSum + farSum - cp * strikeLessForward * N(cp * d));
                results_.additionalResults["d"] = d;
                return;
            }

            if (outOfReach(constant - strike, constant - strike))
                return;

            // The solver takes sum_i a_i exp(s_i x) - K, a_i = F_i exp(-s_i^2 / 2), as it stands, and needs its terms
            // within a double's range and well above the size it takes for 0. No term is larger at the root than
            // |K| + sum_i |F_i|, so no exponential there is larger than that over |a_i|. Where that isn't below the
            // largest double, as near the forward from s_i of about 37.7, the engine took d where the exponential
            // overflows, and from about 38.6, where a_i is 0, it threw. And the solver takes a value within
            // (42 QL_EPSILON)^2, about 8.7e-29, of 0 for 0, wherever it meets one: on a forward and a strike below
            // that it took its guess for the root, and d was 0 whatever the strike (#734). At the root the terms that
            // rise with x and those that fall, with the strike less the constant terms on the side where it is
            // positive, come to one sum, at least as large as |K - C|, C the constant terms, and as the largest |a_i|
            // of whichever side has the smaller: from 2^-40 up, 8.7e-29 is below that sum's rounding. In both cases x
            // is taken as the root of the logarithm of the two sides' ratio, each exponent whole, s_i (x - s_i / 2):
            // nearly a line on either side of the root, where the sum itself, at large s_i, is a step, on which
            // Brent's method can run out of evaluations.
            const Real largestTerm = std::abs(strike) + size, strikeLessConstant = strike - constant;
            Real largestRising = 0.0, largestFalling = 0.0;
            bool inRange = true;
            for (Size i = 0; i < n_; ++i)
            {
                if (stdDev[i] == 0.0)
                    continue;
                const Real coefficient = std::abs(a[i]);
                inRange = inRange && coefficient * QL_MAX_REAL > largestTerm;
                Real& largest = stdDev[i] > 0.0 ? largestRising : largestFalling;
                largest = std::max(largest, coefficient);
            }
            const Real leastSum = std::max(std::abs(strikeLessConstant), std::min(largestRising, largestFalling));
            inRange = inRange && leastSum >= 0x1p-40;

            Real root;
            if (inRange)
            {
                const detail::SumExponentialsRootSolver rootSolver(std::move(a), stdDev, strike);
                const int side = searchReaches ? 0 : sideOfTheRoot(rootSolver);
                root = side == 0 ? rootSolver.getRoot(xTol_, detail::SumExponentialsRootSolver::Brent) :
                                   rootPastTheSearch(rootSolver, side, xTol_);
            }
            else
            {
                const auto f = [&](Real x) -> Real
                {
                    Real rising = -infinity, falling = -infinity;
                    (strikeLessConstant > 0.0 ? falling : rising) = std::log(std::abs(strikeLessConstant));
                    for (Size i = 0; i < n_; ++i)
                    {
                        if (stdDev[i] != 0.0)
                        {
                            Real& sum = stdDev[i] > 0.0 ? rising : falling;
                            sum = logOfSum(sum, std::log(std::abs(fwdBasket[i])) + stdDev[i] * (x - 0.5 * stdDev[i]));
                        }
                    }
                    return rising - falling;
                };
                const int side = sideOfTheRoot(f);
                root = side == 0 ? QuantLib::Brent().solve(f, xTol_, 0.0, 1.0) : rootPastTheSearch(f, side, xTol_);
            }
            if (std::isinf(root))
            {
                takeTheCertainValue(-root);
                return;
            }
            const Real d = -root;

            results_.value =
                cp * dr0 *
                std::inner_product(fwdBasket.begin(), fwdBasket.end(), stdDev.begin(), Real(-strike * N(cp * d)),
                                   std::plus<>(), [d, cp, &N](Real x, Real y) -> Real { return x * N(cp * (d + y)); });

            results_.additionalResults["d"] = d;
        }
    }
}
