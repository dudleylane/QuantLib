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

/*! \file discretizedbarrieroption.hpp
    \brief discretized barrier option
*/

#ifndef quantlib_discretized_barrier_option_h
#define quantlib_discretized_barrier_option_h

#include <ql/discretizedasset.hpp>
#include <ql/instruments/barrieroption.hpp>
#include <ql/methods/lattices/bsmlattice.hpp>
#include <ql/pricingengines/vanilla/discretizedvanillaoption.hpp>

namespace QuantLib
{

    //! Discretized barrier option
    /*! As DiscretizedVanillaOption does, and so its knock-in leg, it starts a European option from the payoff at the
        exercise time, whatever its sign, and has to be initialized at that time, as BinomialBarrierEngine does (#243).
        That payoff is detail::europeanPayoffAtNodes(), in which a jump counts in proportion to where it falls among
        the nodes, and the exercise condition there compares against it (#292).  A knock-out passes it its barrier, so
        the live nodes' cells stop there and the one next to it is weighed by the distance to the barrier (#473).

        Under American exercise the holder of a knock-out exercises on reaching the barrier where that pays more than
        the rebate, so at an exercise time a knocked-out node holds the better of the rebate and exercising on the
        barrier (#511).  At the first exercise time, where that is after today, it holds the mean of that and the
        rebate: a node on the barrier then stands for paths half of which met the barrier before exercise was allowed,
        and so the knock-out side of the exercise window opens with the exercise inside it, whether or not a node lies
        on the barrier at that time (knockOutExerciseShare()).  Until #511 a knocked-out node held the rebate, and an
        American up-and-out call struck at 100 at 120 (spot 100, r 5 %, q 0, volatility 20 %, one year) came out up to
        0.098 below its value at 950 to 1,050 steps on Cox-Ross-Rubinstein trees, where BinomialBarrierEngine takes
        Boyle and Lau's numbers of steps, and up to 0.099 on Jarrow-Rudd, Tian and Leisen-Reimer trees; it is within
        0.0037 and 0.056.  Exercisable only from half a year in, it is within 0.0062 on Cox-Ross-Rubinstein trees,
        against 0.040 until then, and on the other trees up to 0.23 off, much as it was: before the exercise window the
        lattice's barrier is in effect at the next node out, and the rebate on the barrier no longer offsets that.

        \note It knocks a path out, or in, at the first node at or past the barrier, so a barrier between two levels of
              nodes is in effect up to a level further out, and which level moves with the number of steps: at 950 to
              1,050 steps a European up-and-out call comes out up to about 11 % above its value on the trees other than
              Cox-Ross-Rubinstein's, which BinomialBarrierEngine prices on Boyle and Lau's numbers of steps (#506; the
              engine gives the figures).  DiscretizedDermanKaniBarrierOption interpolates the value next to the
              barrier.
    */
    class DiscretizedBarrierOption : public DiscretizedAsset
    {
      public:
        DiscretizedBarrierOption(const BarrierOption::arguments&,
                                 const StochasticProcess& process,
                                 const TimeGrid& grid = TimeGrid());

        void reset(Size size) override;

        const Array& vanilla() const { return vanilla_.values(); }

        const BarrierOption::arguments& arguments() const { return arguments_; }

        std::vector<Time> mandatoryTimes() const override { return stoppingTimes_; }

        void checkBarrier(Array& optvalues, const Array& grid) const;

        /*! The share of the paths at a knocked-out node now that met the barrier while the option could be exercised:
            1 within an American knock-out's exercise window, a half at the window's first time where that is after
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
        BarrierOption::arguments arguments_;
        std::vector<Time> stoppingTimes_;
        DiscretizedVanillaOption vanilla_;
    };

    //! Derman-Kani discretized barrier option
    /*! It starts from the values of its unenhanced DiscretizedBarrierOption, and so from a European payoff whatever its
        sign (#243).

        Its interpolation runs between the lattice whose barrier lies at the node next to the barrier and the plain one,
        whose barrier is in effect at the next node out.  Under American exercise the holder of a knock-out exercises
        on reaching the barrier where that pays more than the rebate, so each of the two pays on its barrier the better
        of the rebate and exercising there: next to a knock-out barrier the lattice interpolates toward the better of
        the rebate and exercising at the node, from the plain lattice with each knocked-out node at the better of the
        rebate and exercising at that node (#511).  At the first exercise time, where that is after today, both take
        the mean of that and the rebate, as DiscretizedBarrierOption::knockedOutValue() does.  With a spot of 100,
        r 5 %, q 0 and a volatility of 20 % over a year, at 950 to 1,050 steps on Cox-Ross-Rubinstein, Jarrow-Rudd,
        Tian and Leisen-Reimer trees, an American up-and-out call struck at 100 at 120 is within 0.0034 of its value;
        interpolating toward the rebate, as it did until then, it came out up to 0.21 below it.  Exercisable only from
        half a year in, it is within 0.019, against 0.064 until then.
    */
    class DiscretizedDermanKaniBarrierOption : public DiscretizedAsset
    {
      public:
        DiscretizedDermanKaniBarrierOption(const BarrierOption::arguments&,
                                           const StochasticProcess& process,
                                           const TimeGrid& grid = TimeGrid());

        void reset(Size size) override;

        std::vector<Time> mandatoryTimes() const override { return unenhanced_.mandatoryTimes(); }

      protected:
        void postAdjustValuesImpl() override;

      private:
        void adjustBarrier(Array& optvalues, const Array& grid);
        DiscretizedBarrierOption unenhanced_;
    };
}


#endif
