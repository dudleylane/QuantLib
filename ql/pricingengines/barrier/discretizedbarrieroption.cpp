/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2014 Thema Consulting SA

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

#include <ql/pricingengines/barrier/discretizedbarrieroption.hpp>
#include <ql/utilities/null.hpp>
#include <vector>

namespace QuantLib
{

    namespace
    {
        // A European option's payoff at the nodes at its exercise time, with a knock-out's barrier (#473).
        Array
        europeanPayoffInsideBarrier(const BarrierOption::arguments& args, const Lattice& lattice, const Array& grid)
        {
            const Real lower = args.barrierType == Barrier::DownOut ? args.barrier : Null<Real>();
            const Real upper = args.barrierType == Barrier::UpOut ? args.barrier : Null<Real>();
            return detail::europeanPayoffAtNodes(*args.payoff, lattice, grid, lower, upper);
        }
    }

    DiscretizedBarrierOption::DiscretizedBarrierOption(const BarrierOption::arguments& args,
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

    void DiscretizedBarrierOption::reset(Size size)
    {
        vanilla_.initialize(method(), time());
        values_ = Array(size, 0.0);
        // As DiscretizedVanillaOption does, and so its knock-in leg: a European option starts from its payoff at
        // expiry, which checkBarrier() then keeps whatever its sign (#243), and in which a jump counts in proportion
        // to where it falls among the nodes (#292), within a knock-out's barrier (#473).
        if (arguments_.exercise->type() == Exercise::European && isOnTime(stoppingTimes_[0]))
        {
            values_ = europeanPayoffInsideBarrier(arguments_, *method(), method()->grid(time()));
            QL_ENSURE(values_.size() == size,
                      "the lattice has " << size << " nodes at the exercise time, and its grid " << values_.size());
        }
        adjustValues();
    }

    void DiscretizedBarrierOption::postAdjustValuesImpl()
    {
        if (arguments_.barrierType == Barrier::DownIn || arguments_.barrierType == Barrier::UpIn)
        {
            vanilla_.rollback(time());
        }
        Array grid = method()->grid(time());
        checkBarrier(values_, grid);
    }

    void DiscretizedBarrierOption::checkBarrier(Array& optvalues, const Array& grid) const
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
            european && stoppingTime ? europeanPayoffInsideBarrier(arguments_, *method(), grid) : Array();
        const auto exerciseValue = [&](Size j) { return european ? europeanPayoff[j] : (*arguments_.payoff)(grid[j]); };
        // An American knock-out's holder exercises on reaching the barrier where that pays more than the rebate (#511).
        const Real knockedOut = knockedOutValue((*arguments_.payoff)(arguments_.barrier));
        for (Size j = 0; j < optvalues.size(); j++)
        {
            switch (arguments_.barrierType)
            {
                case Barrier::DownIn:
                    if (grid[j] <= arguments_.barrier)
                    {
                        // knocked in
                        if (stoppingTime)
                        {
                            optvalues[j] = std::max(vanilla_.values()[j], exerciseValue(j));
                        }
                        else
                            optvalues[j] = vanilla_.values()[j];
                    }
                    else if (endTime)
                        optvalues[j] = arguments_.rebate;
                    break;
                case Barrier::DownOut:
                    if (grid[j] <= arguments_.barrier)
                        optvalues[j] = knockedOut;
                    else if (stoppingTime)
                    {
                        optvalues[j] = std::max(optvalues[j], exerciseValue(j));
                    }
                    break;
                case Barrier::UpIn:
                    if (grid[j] >= arguments_.barrier)
                    {
                        // knocked in
                        if (stoppingTime)
                        {
                            optvalues[j] = std::max(vanilla_.values()[j], exerciseValue(j));
                        }
                        else
                            optvalues[j] = vanilla_.values()[j];
                    }
                    else if (endTime)
                        optvalues[j] = arguments_.rebate;
                    break;
                case Barrier::UpOut:
                    if (grid[j] >= arguments_.barrier)
                        optvalues[j] = knockedOut;
                    else if (stoppingTime)
                        optvalues[j] = std::max(optvalues[j], exerciseValue(j));
                    break;
                default:
                    QL_FAIL("invalid barrier type");
            }
        }
    }


    Real DiscretizedBarrierOption::knockOutExerciseShare() const
    {
        if ((arguments_.barrierType != Barrier::DownOut && arguments_.barrierType != Barrier::UpOut) ||
            arguments_.exercise->type() != Exercise::American)
            return 0.0;
        const Time now = time();
        if (!((now <= stoppingTimes_[1] || isOnTime(stoppingTimes_[1])) &&
              (now >= stoppingTimes_[0] || isOnTime(stoppingTimes_[0]))))
            return 0.0;
        // At the window's first time, where that is after today, a node on the barrier stands for paths half of which
        // met it before exercise was allowed, and half of which are still alive there.  With the mean of the two
        // values, the window opens on the barrier with the exercise inside it, whether or not a node lies on the
        // barrier at that time; with either value alone it opens a step early or late wherever one does.
        return stoppingTimes_[0] > 0.0 && isOnTime(stoppingTimes_[0]) ? 0.5 : 1.0;
    }

    Real DiscretizedBarrierOption::knockedOutValue(Real exercise) const
    {
        const Real share = knockOutExerciseShare();
        if (share == 0.0)
            return arguments_.rebate;
        const Real exercised = std::max(arguments_.rebate, exercise);
        return share == 1.0 ? exercised : arguments_.rebate + share * (exercised - arguments_.rebate);
    }


    DiscretizedDermanKaniBarrierOption::DiscretizedDermanKaniBarrierOption(const BarrierOption::arguments& args,
                                                                           const StochasticProcess& process,
                                                                           const TimeGrid& grid)
    : unenhanced_(args, process, grid)
    {
    }

    void DiscretizedDermanKaniBarrierOption::reset(Size size)
    {
        unenhanced_.initialize(method(), time());
        // It starts from its unenhanced option's values, and so from a European payoff whatever its sign (#243).
        values_ = unenhanced_.values();
        adjustValues();
    }

    void DiscretizedDermanKaniBarrierOption::postAdjustValuesImpl()
    {
        unenhanced_.rollback(time());

        Array grid = method()->grid(time());
        if (unenhanced_.knockOutExerciseShare() > 0.0)
        {
            // The interpolation below is linear in where the barrier lies between the node next to it and the next
            // node out: from the lattice whose barrier is at the node to the plain one, whose barrier is in effect at
            // the next node out.  An American knock-out pays on its barrier the better of the rebate and exercising
            // there (#511), so the plain lattice's knocked-out nodes take their value from exercising at each node,
            // where its barrier is in effect, rather than on the barrier (knockedOutValue()).
            const BarrierOption::arguments& args = unenhanced_.arguments();
            const bool down = args.barrierType == Barrier::DownOut;
            Array& plain = unenhanced_.values();
            for (Size j = 0; j < plain.size(); ++j)
            {
                if (down ? grid[j] <= args.barrier : grid[j] >= args.barrier)
                    plain[j] = unenhanced_.knockedOutValue((*args.payoff)(grid[j]));
            }
        }
        adjustBarrier(values_, grid);
        unenhanced_.checkBarrier(values_, grid); // compute payoffs
    }

    void DiscretizedDermanKaniBarrierOption::adjustBarrier(Array& optvalues, const Array& grid)
    {
        Real barrier = unenhanced_.arguments().barrier;
        const Payoff& payoff = *unenhanced_.arguments().payoff;
        // The value next to the barrier is interpolated between the value on it, the rebate for a knock-out and the
        // vanilla for a knock-in, and the value the plain lattice gives there.  It isn't floored at 0, so that a
        // negative rebate is paid (#241).  The value on the barrier is the one the node would take if the barrier lay
        // at it, where an American knock-out's holder may exercise (#511).
        const auto knockedOut = [&](Real node) { return unenhanced_.knockedOutValue(payoff(node)); };
        switch (unenhanced_.arguments().barrierType)
        {
            case Barrier::DownIn:
                for (Size j = 0; j < optvalues.size() - 1; ++j)
                {
                    if (grid[j] <= barrier && grid[j + 1] > barrier)
                    {
                        // grid[j+1] above barrier, grid[j] under (in),
                        // interpolate optvalues[j+1]
                        Real ltob = (barrier - grid[j]);
                        Real htob = (grid[j + 1] - barrier);
                        Real htol = (grid[j + 1] - grid[j]);
                        Real u1 = unenhanced_.values()[j + 1];
                        Real t1 = unenhanced_.vanilla()[j + 1];
                        optvalues[j + 1] = (ltob * t1 + htob * u1) / htol;
                    }
                }
                break;
            case Barrier::DownOut:
                for (Size j = 0; j < optvalues.size() - 1; ++j)
                {
                    if (grid[j] <= barrier && grid[j + 1] > barrier)
                    {
                        // grid[j+1] above barrier, grid[j] under (out),
                        // interpolate optvalues[j+1]
                        Real a = (barrier - grid[j]) * knockedOut(grid[j + 1]);
                        Real b = (grid[j + 1] - barrier) * unenhanced_.values()[j + 1];
                        Real c = (grid[j + 1] - grid[j]);
                        optvalues[j + 1] = (a + b) / c;
                    }
                }
                break;
            case Barrier::UpIn:
                for (Size j = 0; j < optvalues.size() - 1; ++j)
                {
                    if (grid[j] < barrier && grid[j + 1] >= barrier)
                    {
                        // grid[j+1] above barrier (in), grid[j] under,
                        // interpolate optvalues[j]
                        Real ltob = (barrier - grid[j]);
                        Real htob = (grid[j + 1] - barrier);
                        Real htol = (grid[j + 1] - grid[j]);
                        Real u = unenhanced_.values()[j];
                        Real t = unenhanced_.vanilla()[j];
                        optvalues[j] = (ltob * u + htob * t) / htol; // derman std
                    }
                }
                break;
            case Barrier::UpOut:
                for (Size j = 0; j < optvalues.size() - 1; ++j)
                {
                    if (grid[j] < barrier && grid[j + 1] >= barrier)
                    {
                        // grid[j+1] above barrier (out), grid[j] under,
                        // interpolate optvalues[j]
                        Real a = (barrier - grid[j]) * unenhanced_.values()[j];
                        Real b = (grid[j + 1] - barrier) * knockedOut(grid[j]);
                        Real c = (grid[j + 1] - grid[j]);
                        optvalues[j] = (a + b) / c;
                    }
                }
                break;
        }
    }

}
