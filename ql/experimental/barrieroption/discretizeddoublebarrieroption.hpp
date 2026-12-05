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

/*! \file discretizeddoublebarrieroption.hpp
    \brief discretized double barrier option
*/

#ifndef quantlib_discretized_double_barrier_option_h
#define quantlib_discretized_double_barrier_option_h

#include <ql/discretizedasset.hpp>
#include <ql/instruments/doublebarrieroption.hpp>
#include <ql/methods/lattices/bsmlattice.hpp>
#include <ql/pricingengines/vanilla/discretizedvanillaoption.hpp>

namespace QuantLib
{

    //! Standard discretized option helper class
    /*! This class is used with the BinomialDoubleBarrierEngine to
        implement a standard binomial algorithm for double barrier
        options

        As DiscretizedVanillaOption does, and so its knock-in leg, it starts a European option from the payoff at the
        exercise time, whatever its sign, and has to be initialized at that time, as BinomialDoubleBarrierEngine does
        (#243).  That payoff is detail::europeanPayoffAtNodes(), in which a jump counts in proportion to where it falls
        among the nodes, and the exercise condition there compares against it (#292).  A knock-out passes it its
        barriers, so the live nodes' cells stop there and the ones next to them are weighed by the distance to the
        barrier (#473).

        Under American exercise the holder of a knock-out exercises on reaching a barrier where that pays more than
        the rebate, so at an exercise time a node knocked out there holds the better of the rebate and exercising on
        the barrier (#511).  At the first exercise time, where that is after today, it holds the mean of that and the
        rebate: a node on a barrier then stands for paths half of which met the barrier before exercise was allowed,
        and so the knock-out side of the exercise window opens with the exercise inside it, whether or not a node lies
        on a barrier at that time (knockOutExerciseShare()).  Until #511 a knocked-out node held the rebate, and an
        American double knock-out call struck at 100 inside 80 and 120 (spot 100, r 5 %, q 0, volatility 20 %, one
        year) came out up to 0.090 below its value at 950 to 1,050 steps on Cox-Ross-Rubinstein, Jarrow-Rudd, Tian and
        Leisen-Reimer trees, and inside 90 and 110 up to 0.17; it is within 0.057 and 0.081.  Exercisable only from half
        a year in, the call inside 80 and 120 is up to 0.24 off, as it was: before the exercise window the lattice's
        barriers are in effect at the next nodes out, and the rebate on them no longer offsets that.

        \note It knocks a path out, or in, at the first node at or past a barrier, so a barrier between two levels of
              nodes is in effect up to a level further out, and which level moves with the number of steps: at 950 to
              1,050 steps a European double knock-out call comes out up to about 12 % above its value (#506;
              BinomialDoubleBarrierEngine gives the figures).  DiscretizedDermanKaniDoubleBarrierOption, the engine's
              default since then, interpolates the value next to each barrier.
    */
    class DiscretizedDoubleBarrierOption : public DiscretizedAsset
    {
      public:
        DiscretizedDoubleBarrierOption(const DoubleBarrierOption::arguments&,
                                       const StochasticProcess& process,
                                       const TimeGrid& grid = TimeGrid());

        void reset(Size size) override;

        const Array& vanilla() const { return vanilla_.values(); }

        const DoubleBarrierOption::arguments& arguments() const { return arguments_; }

        std::vector<Time> mandatoryTimes() const override { return stoppingTimes_; }

        void checkBarrier(Array& optvalues, const Array& grid) const;

        /*! The share of the paths at a knocked-out node now that met a barrier while the option could be exercised: 1
            within an American knock-out's exercise window, a half at the window's first time where that is after
            today, and 0 otherwise (#511).
        */
        Real knockOutExerciseShare() const;

        /*! The value of a knocked-out node now, where exercising pays \p exercise: the rebate, the better of the rebate
            and \p exercise, or the mean of the two, as knockOutExerciseShare() is 0, 1 or a half (#511).
        */
        Real knockedOutValue(Real exercise) const;

      protected:
        void postAdjustValuesImpl() override;

      private:
        DoubleBarrierOption::arguments arguments_;
        std::vector<Time> stoppingTimes_;
        DiscretizedVanillaOption vanilla_;
    };

    //! Derman-Kani-Ergener-Bardhan discretized option helper class
    /*! This class is used with the BinomialDoubleBarrierEngine to
        implement the enhanced binomial algorithm of E.Derman, I.Kani,
        D.Ergener, I.Bardhan ("Enhanced Numerical Methods for Options with
        Barriers", 1995)

        It starts from the values of its unenhanced DiscretizedDoubleBarrierOption, and so from a European payoff
        whatever its sign (#243).

        Its interpolation runs between the lattice whose barrier lies at the node next to a barrier and the plain one,
        whose barrier is in effect at the next node out.  Under American exercise the holder of a knock-out exercises
        on reaching a barrier where that pays more than the rebate, so each of the two pays on its barrier the better
        of the rebate and exercising there: next to a knock-out barrier the lattice interpolates toward the better of
        the rebate and exercising at the node, from the plain lattice with each knocked-out node at the better of the
        rebate and exercising at that node (#511).  At the first exercise time, where that is after today, both take
        the mean of that and the rebate, as DiscretizedDoubleBarrierOption::knockedOutValue() does.  With a spot of
        100, r 5 %, q 0 and a volatility of 20 % over a year, at 950 to 1,050 steps on Cox-Ross-Rubinstein,
        Jarrow-Rudd, Tian and Leisen-Reimer trees, an American double knock-out call struck at 100 inside 80 and 120 is
        within 0.0063 of its value, and inside 90 and 110 within 0.011; interpolating toward the rebate, as it did
        until then, it came out up to 0.32 and 0.67 below them.  Exercisable only from half a year in, the call inside
        80 and 120 is within 0.015, against 0.10 until then.

        \note Next to a knock-in barrier it interpolates toward the vanilla's value, and next to a knock-out barrier
              toward the rebate, or for an American knock-out as above, so it prices KnockIn, KnockOut, KIKO and KOKI
              options; it refused KIKO and KOKI until #506.  Its interpolation takes the value to be linear between
              the barrier and the node next to it, which a payoff that jumps near a barrier isn't.  With a spot of
              100, r 5 %, q 0 and a volatility of 20 % over a year, on Cox-Ross-Rubinstein trees at 950 to 1,050
              steps, a European knock-out cash-or-nothing call paying 10 inside barriers at 80 and 120 comes out up to
              0.0082 off struck at 80.5, against 0.0033 struck at 100, where the plain lattice is 0.2104 and 0.1247
              off.
    */
    class DiscretizedDermanKaniDoubleBarrierOption : public DiscretizedAsset
    {
      public:
        DiscretizedDermanKaniDoubleBarrierOption(const DoubleBarrierOption::arguments&,
                                                 const StochasticProcess& process,
                                                 const TimeGrid& grid = TimeGrid());

        void reset(Size size) override;

        std::vector<Time> mandatoryTimes() const override { return unenhanced_.mandatoryTimes(); }

      protected:
        void postAdjustValuesImpl() override;

      private:
        void adjustBarrier(Array& optvalues, const Array& grid);
        DiscretizedDoubleBarrierOption unenhanced_;
    };
}

#endif
