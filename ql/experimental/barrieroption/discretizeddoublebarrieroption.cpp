/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2015 Thema Consulting SA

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

#include <ql/experimental/barrieroption/discretizeddoublebarrieroption.hpp>
#include <ql/utilities/null.hpp>
#include <vector>

namespace QuantLib
{

    namespace
    {
        // A European option's payoff at the nodes at its exercise time, with a double knock-out's barriers (#473).
        Array europeanPayoffInsideBarriers(const DoubleBarrierOption::arguments& args,
                                           const Lattice& lattice,
                                           const Array& grid)
        {
            if (args.barrierType != DoubleBarrier::KnockOut)
                return detail::europeanPayoffAtNodes(*args.payoff, lattice, grid);
            return detail::europeanPayoffAtNodes(*args.payoff, lattice, grid, args.barrier_lo, args.barrier_hi);
        }
    }

    DiscretizedDoubleBarrierOption::DiscretizedDoubleBarrierOption(const DoubleBarrierOption::arguments& args,
                                                                   const StochasticProcess& process,
                                                                   const TimeGrid& grid)
    : arguments_(args), vanilla_(arguments_, process, grid)
    {
        QL_REQUIRE(!args.exercise->dates().empty(), "specify at least one stopping date");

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

    void DiscretizedDoubleBarrierOption::reset(Size size)
    {
        vanilla_.initialize(method(), time());
        values_ = Array(size, 0.0);
        // As DiscretizedVanillaOption does, and so its knock-in leg: a European option starts from its payoff at
        // expiry, which checkBarrier() then keeps whatever its sign (#243), and in which a jump counts in proportion
        // to where it falls among the nodes (#292), within a knock-out's barriers (#473).
        if (arguments_.exercise->type() == Exercise::European && isOnTime(stoppingTimes_[0]))
        {
            values_ = europeanPayoffInsideBarriers(arguments_, *method(), method()->grid(time()));
            QL_ENSURE(values_.size() == size,
                      "the lattice has " << size << " nodes at the exercise time, and its grid " << values_.size());
        }
        adjustValues();
    }

    void DiscretizedDoubleBarrierOption::postAdjustValuesImpl()
    {
        if (arguments_.barrierType != DoubleBarrier::KnockOut)
        {
            vanilla_.rollback(time());
        }
        Array grid = method()->grid(time());
        checkBarrier(values_, grid);
    }

    void DiscretizedDoubleBarrierOption::checkBarrier(Array& optvalues, const Array& grid) const
    {

        Time now = time();
        bool endTime = isOnTime(stoppingTimes_.back());
        bool stoppingTime = false;
        switch (arguments_.exercise->type())
        {
            case Exercise::American:
                if ((now <= stoppingTimes_[1] || isOnTime(stoppingTimes_[1])) &&
                    (now >= stoppingTimes_[0] || isOnTime(stoppingTimes_[0])))
                    stoppingTime = true;
                break;
            case Exercise::European:
                if (isOnTime(stoppingTimes_[0]))
                    stoppingTime = true;
                break;
            case Exercise::Bermudan:
                for (Real i : stoppingTimes_)
                {
                    if (isOnTime(i))
                    {
                        stoppingTime = true;
                        break;
                    }
                }
                break;
            default:
                QL_FAIL("invalid option type");
        }
        // At a European option's exercise time, the payoff it starts from (#292, #473).
        const bool european = arguments_.exercise->type() == Exercise::European;
        const Array europeanPayoff =
            european && stoppingTime ? europeanPayoffInsideBarriers(arguments_, *method(), grid) : Array();
        const auto exerciseValue = [&](Size j) { return european ? europeanPayoff[j] : (*arguments_.payoff)(grid[j]); };
        // An American knock-out's holder exercises on reaching a barrier where that pays more than the rebate (#511).
        const Real knockedOutLo = knockedOutValue((*arguments_.payoff)(arguments_.barrier_lo));
        const Real knockedOutHi = knockedOutValue((*arguments_.payoff)(arguments_.barrier_hi));
        for (Size j = 0; j < optvalues.size(); j++)
        {
            switch (arguments_.barrierType)
            {
                case DoubleBarrier::KnockIn:
                    if (grid[j] <= arguments_.barrier_lo)
                    {
                        // knocked in dn
                        if (stoppingTime)
                        {
                            optvalues[j] = std::max(vanilla()[j], exerciseValue(j));
                        }
                        else
                            optvalues[j] = vanilla()[j];
                    }
                    else if (grid[j] >= arguments_.barrier_hi)
                    {
                        // knocked in up
                        if (stoppingTime)
                        {
                            optvalues[j] = std::max(vanilla()[j], exerciseValue(j));
                        }
                        else
                            optvalues[j] = vanilla()[j];
                    }
                    else if (endTime)
                        optvalues[j] = arguments_.rebate;
                    break;
                case DoubleBarrier::KnockOut:
                    if (grid[j] <= arguments_.barrier_lo)
                        optvalues[j] = knockedOutLo;
                    else if (grid[j] >= arguments_.barrier_hi)
                        optvalues[j] = knockedOutHi;
                    else if (stoppingTime)
                        optvalues[j] = std::max(optvalues[j], exerciseValue(j));
                    break;
                case DoubleBarrier::KIKO:
                    // low barrier is KI, high is KO
                    if (grid[j] <= arguments_.barrier_lo)
                    {
                        // knocked in dn
                        if (stoppingTime)
                        {
                            optvalues[j] = std::max(vanilla()[j], exerciseValue(j));
                        }
                        else
                            optvalues[j] = vanilla()[j];
                    }
                    else if (grid[j] >= arguments_.barrier_hi)
                        optvalues[j] = arguments_.rebate; // knocked out hi
                    else if (endTime)
                        optvalues[j] = arguments_.rebate;
                    break;
                case DoubleBarrier::KOKI:
                    // low barrier is KO, high is KI
                    if (grid[j] <= arguments_.barrier_lo)
                        optvalues[j] = arguments_.rebate; // knocked out lo
                    else if (grid[j] >= arguments_.barrier_hi)
                    {
                        // knocked in up
                        if (stoppingTime)
                        {
                            optvalues[j] = std::max(vanilla()[j], exerciseValue(j));
                        }
                        else
                            optvalues[j] = vanilla()[j];
                    }
                    else if (endTime)
                        optvalues[j] = arguments_.rebate;
                    break;
                default:
                    QL_FAIL("invalid barrier type");
            }
        }
    }


    Real DiscretizedDoubleBarrierOption::knockOutExerciseShare() const
    {
        if (arguments_.barrierType != DoubleBarrier::KnockOut || arguments_.exercise->type() != Exercise::American)
            return 0.0;
        const Time now = time();
        if (!((now <= stoppingTimes_[1] || isOnTime(stoppingTimes_[1])) &&
              (now >= stoppingTimes_[0] || isOnTime(stoppingTimes_[0]))))
            return 0.0;
        // At the window's first time, where that is after today, a node on a barrier stands for paths half of which met
        // it before exercise was allowed, and half of which are still alive there.  With the mean of the two values,
        // the window opens on the barriers with the exercise inside them, whether or not a node lies on a barrier at
        // that time; with either value alone it opens a step early or late wherever one does.
        return stoppingTimes_[0] > 0.0 && isOnTime(stoppingTimes_[0]) ? 0.5 : 1.0;
    }

    Real DiscretizedDoubleBarrierOption::knockedOutValue(Real exercise) const
    {
        const Real share = knockOutExerciseShare();
        if (share == 0.0)
            return arguments_.rebate;
        const Real exercised = std::max(arguments_.rebate, exercise);
        return share == 1.0 ? exercised : arguments_.rebate + share * (exercised - arguments_.rebate);
    }


    DiscretizedDermanKaniDoubleBarrierOption::DiscretizedDermanKaniDoubleBarrierOption(
        const DoubleBarrierOption::arguments& args, const StochasticProcess& process, const TimeGrid& grid)
    : unenhanced_(args, process, grid)
    {
    }

    void DiscretizedDermanKaniDoubleBarrierOption::reset(Size size)
    {
        unenhanced_.initialize(method(), time());
        // It starts from its unenhanced option's values, and so from a European payoff whatever its sign (#243).
        values_ = unenhanced_.values();
        adjustValues();
    }

    void DiscretizedDermanKaniDoubleBarrierOption::postAdjustValuesImpl()
    {
        unenhanced_.rollback(time());

        Array grid = method()->grid(time());
        if (unenhanced_.knockOutExerciseShare() > 0.0)
        {
            // The interpolation below is linear in where a barrier lies between the node next to it and the next node
            // out: from the lattice whose barrier is at the node to the plain one, whose barrier is in effect at the
            // next node out.  An American knock-out pays on a barrier the better of the rebate and exercising there
            // (#511), so the plain lattice's knocked-out nodes take their value from exercising at each node, where its
            // barrier is in effect, rather than on the barrier (knockedOutValue()).
            const DoubleBarrierOption::arguments& args = unenhanced_.arguments();
            Array& plain = unenhanced_.values();
            for (Size j = 0; j < plain.size(); ++j)
            {
                if (grid[j] <= args.barrier_lo || grid[j] >= args.barrier_hi)
                    plain[j] = unenhanced_.knockedOutValue((*args.payoff)(grid[j]));
            }
        }
        unenhanced_.checkBarrier(values_, grid); // compute payoffs
        adjustBarrier(values_, grid);
    }

    void DiscretizedDermanKaniDoubleBarrierOption::adjustBarrier(Array& optvalues, const Array& grid)
    {
        const DoubleBarrierOption::arguments& args = unenhanced_.arguments();
        const Real barrier_lo = args.barrier_lo, barrier_hi = args.barrier_hi;
        const Payoff& payoff = *args.payoff;
        // The value next to a barrier is interpolated between the value on it, the vanilla's at a knock-in barrier
        // and the rebate at a knock-out one, and the value the plain lattice gives there.  So a KIKO or KOKI option
        // takes the knock-in's rule at one barrier and the knock-out's at the other, where the lattice refused both
        // (#506).  It isn't floored at 0, so that a negative rebate is paid (#241).  The value on a knock-out barrier
        // is the one the node would take if the barrier lay at it, where an American knock-out's holder may exercise
        // (#511); for KIKO and KOKI options that is the rebate.
        const auto knockedOut = [&](Real node) { return unenhanced_.knockedOutValue(payoff(node)); };
        const DoubleBarrier::Type type = args.barrierType;
        const bool knockInAtLo = type == DoubleBarrier::KnockIn || type == DoubleBarrier::KIKO;
        const bool knockInAtHi = type == DoubleBarrier::KnockIn || type == DoubleBarrier::KOKI;
        for (Size j = 0; j < optvalues.size() - 1; ++j)
        {
            if (grid[j] <= barrier_lo && grid[j + 1] > barrier_lo)
            {
                // grid[j+1] is the first node above barrier_lo: interpolate optvalues[j+1]
                const Real onBarrier = knockInAtLo ? unenhanced_.vanilla()[j + 1] : knockedOut(grid[j + 1]);
                optvalues[j + 1] =
                    ((barrier_lo - grid[j]) * onBarrier + (grid[j + 1] - barrier_lo) * unenhanced_.values()[j + 1]) /
                    (grid[j + 1] - grid[j]);
            }
            else if (grid[j] < barrier_hi && grid[j + 1] >= barrier_hi)
            {
                // grid[j] is the last node below barrier_hi: interpolate optvalues[j]
                const Real onBarrier = knockInAtHi ? unenhanced_.vanilla()[j] : knockedOut(grid[j]);
                optvalues[j] =
                    ((barrier_hi - grid[j]) * unenhanced_.values()[j] + (grid[j + 1] - barrier_hi) * onBarrier) /
                    (grid[j + 1] - grid[j]);
            }
        }
    }

}
