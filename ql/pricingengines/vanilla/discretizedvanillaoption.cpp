/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2002, 2003 Sadruddin Rejeb
 Copyright (C) 2004 StatPro Italia srl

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
#include <ql/experimental/lattices/extendedbinomialtree.hpp>
#include <ql/instruments/payoffs.hpp>
#include <ql/methods/lattices/binomialtree.hpp>
#include <ql/pricingengines/vanilla/discretizedvanillaoption.hpp>
#include <cmath>
#include <vector>

namespace QuantLib
{

    namespace detail
    {
        namespace
        {
            // Where the payoff jumps, in increasing order, at underlyings above 0: a cash-or-nothing payoff struck at
            // 0 pays the same at every node.
            std::vector<Real> payoffJumps(const Payoff& payoff)
            {
                std::vector<Real> jumps;
                if (const auto* cash = dynamic_cast<const CashOrNothingPayoff*>(&payoff))
                    jumps = {cash->strike()};
                else if (const auto* asset = dynamic_cast<const AssetOrNothingPayoff*>(&payoff))
                    jumps = {asset->strike()};
                else if (const auto* gap = dynamic_cast<const GapPayoff*>(&payoff))
                    jumps = {gap->strike()};
                else if (const auto* fund = dynamic_cast<const SuperFundPayoff*>(&payoff))
                    jumps = {fund->strike(), fund->secondStrike()};
                else if (const auto* share = dynamic_cast<const SuperSharePayoff*>(&payoff))
                    jumps = {share->strike(), share->secondStrike()};
                std::erase_if(jumps, [](Real k) { return !(k > 0.0); });
                return jumps;
            }

            // Whether the lattice's tree is built around the strike it's given.
            bool builtAroundStrike(const Lattice& lattice)
            {
                return dynamic_cast<const BlackScholesLattice<LeisenReimer>*>(&lattice) != nullptr ||
                       dynamic_cast<const BlackScholesLattice<Joshi4>*>(&lattice) != nullptr ||
                       dynamic_cast<const BlackScholesLattice<ExtendedLeisenReimer>*>(&lattice) != nullptr ||
                       dynamic_cast<const BlackScholesLattice<ExtendedJoshi4>*>(&lattice) != nullptr;
            }
        }

        Array europeanPayoffAtNodes(const Payoff& payoff, const Lattice& lattice, const Array& grid)
        {
            const Size n = grid.size();
            Array values(n);
            for (Size j = 0; j < n; ++j)
                values[j] = payoff(grid[j]);
            std::vector<Real> jumps = payoffJumps(payoff);
            // n nodes after n - 1 steps: at an odd number, a tree built around the strike prices its jump there.
            if (!jumps.empty() && n % 2 == 0 && builtAroundStrike(lattice))
                std::erase(jumps, dynamic_cast<const StrikedTypePayoff&>(payoff).strike());
            if (jumps.empty() || n < 2)
                return values;

            std::vector<Real> x(n);
            for (Size j = 0; j < n; ++j)
                x[j] = std::log(grid[j]);
            for (Size j = 0; j < n; ++j)
            {
                // The node's cell runs from the midpoint to the node below to the midpoint to the node above, and an
                // end node's is as wide on its open side as on the other.  Neighbouring cells share their boundary to
                // the bit, so a jump lies inside one cell at most, and a jump on a boundary inside none.
                const Real below = j > 0 ? x[j - 1] : 2.0 * x[j] - x[j + 1];
                const Real above = j + 1 < n ? x[j + 1] : 2.0 * x[j] - x[j - 1];
                const Real from = 0.5 * (below + x[j]), to = 0.5 * (x[j] + above);
                Real sum = 0.0, start = from;
                for (Real jump : jumps)
                {
                    const Real at = std::log(jump);
                    if (at > start && at < to)
                    {
                        sum += (at - start) * payoff(std::exp(0.5 * (start + at)));
                        start = at;
                    }
                }
                if (start != from)
                    values[j] = (sum + (to - start) * payoff(std::exp(0.5 * (start + to)))) / (to - from);
            }
            return values;
        }
    }

    DiscretizedVanillaOption::DiscretizedVanillaOption(const VanillaOption::arguments& args,
                                                       const StochasticProcess& process,
                                                       const TimeGrid& grid)
    : arguments_(args)
    {
        // the exercise condition below is the value paid at once, undiscounted
        const auto earlyExercise = ext::dynamic_pointer_cast<EarlyExercise>(args.exercise);
        QL_REQUIRE(earlyExercise == nullptr || !earlyExercise->payoffAtExpiry(), "payoff at expiry not handled");

        stoppingTimes_.resize(args.exercise->dates().size());
        for (Size i = 0; i < stoppingTimes_.size(); ++i)
        {
            stoppingTimes_[i] = process.time(args.exercise->date(i));
            if (!grid.empty())
            {
                // adjust to the given grid
                stoppingTimes_[i] = grid.closestTime(stoppingTimes_[i]);
            }
        }
    }

    void DiscretizedVanillaOption::reset(Size size)
    {
        values_ = Array(size, 0.0);
        // A European option pays its payoff at expiry whatever its sign, as the holder can't decline it, so the
        // lattice starts from the payoff there, and the exercise condition, the larger of the two, leaves it as it is.
        // Early exercise is the holder's choice: there the lattice starts at 0 (#243).  A jump in the payoff counts in
        // proportion to where it falls among the nodes (#292).
        if (arguments_.exercise->type() == Exercise::European && isOnTime(stoppingTimes_[0]))
        {
            values_ = detail::europeanPayoffAtNodes(*arguments_.payoff, *method(), method()->grid(time()));
            QL_ENSURE(values_.size() == size,
                      "the lattice has " << size << " nodes at the exercise time, and its grid " << values_.size());
        }
        adjustValues();
    }

    void DiscretizedVanillaOption::postAdjustValuesImpl()
    {

        Time now = time();
        switch (arguments_.exercise->type())
        {
            case Exercise::American:
                if ((now <= stoppingTimes_[1] || isOnTime(stoppingTimes_[1])) &&
                    (now >= stoppingTimes_[0] || isOnTime(stoppingTimes_[0])))
                    applySpecificCondition();
                break;
            case Exercise::European:
                if (isOnTime(stoppingTimes_[0]))
                {
                    // against the payoff the lattice starts from, so that the condition leaves it as it is (#292)
                    const Array payoff =
                        detail::europeanPayoffAtNodes(*arguments_.payoff, *method(), method()->grid(time()));
                    for (Size j = 0; j < values_.size(); j++)
                        values_[j] = std::max(values_[j], payoff[j]);
                }
                break;
            case Exercise::Bermudan:
                for (Real stoppingTime : stoppingTimes_)
                {
                    if (isOnTime(stoppingTime))
                        applySpecificCondition();
                }
                break;
            default:
                QL_FAIL("invalid option type");
        }
    }

    void DiscretizedVanillaOption::applySpecificCondition()
    {
        Array grid = method()->grid(time());
        for (Size j = 0; j < values_.size(); j++)
        {
            values_[j] = std::max(values_[j], (*arguments_.payoff)(grid[j]));
        }
    }

}
