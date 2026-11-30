/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2002, 2003 Sadruddin Rejeb
 Copyright (C) 2004, 2007 StatPro Italia srl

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

/*! \file discretizedvanillaoption.hpp
    \brief discretized vanilla option
*/

#ifndef quantlib_discretized_vanilla_option_h
#define quantlib_discretized_vanilla_option_h

#include <ql/discretizedasset.hpp>
#include <ql/instruments/vanillaoption.hpp>
#include <ql/methods/lattices/bsmlattice.hpp>

namespace QuantLib
{

    namespace detail
    {
        /*! The payoff at the nodes \p grid of \p lattice at a European option's exercise time.  A payoff that
            jumps, as a cash-or-nothing, asset-or-nothing or gap payoff does at its strike and a superfund or
            supershare one at both its strikes, counts its jump in proportion to where the jump falls: the node whose
            cell holds it, from the midpoint to the node below to the midpoint to the node above in the logarithm of
            the underlying, takes the payoff's average over that cell, each side of the jump valued at its midpoint.
            At the node alone, the jump counted in full or not at all, wherever it fell in the cell (#292).  Every
            other node, and a payoff that doesn't jump, takes the payoff at the node.

            Leisen-Reimer and Joshi trees, and their extended versions, are built around the strike they're given.  At
            an odd number of steps, the number they're built for, the strike falls between two nodes at the end, and
            their probabilities price its jump there, so on their lattices the jump at the strike is left at the nodes;
            a superfund's or supershare's other jump is still averaged.  At an even number of steps the trees take one
            more than the lattice does (#472), the strike falls beside a node, and its jump is averaged as on any other
            tree.

            The cells take no account of a barrier: next to a knock-out barrier a cell can reach past it, and the
            average takes the probability as even across the cell, where it falls to 0 at the barrier (#473).
        */
        Array europeanPayoffAtNodes(const Payoff& payoff, const Lattice& lattice, const Array& grid);
    }

    //! Discretized vanilla option
    /*! For European exercise it starts from the payoff at the exercise time, whatever the payoff's sign, as the
        holder can't decline it, and so it has to be initialized at that time, as the binomial engines do; initialized
        later, it would floor the payoff at 0 there.  With American or Bermudan exercise it starts at 0 and takes the
        larger of the payoff and the value at each exercise time (#243).  For European exercise the payoff is
        detail::europeanPayoffAtNodes(), so that a jump counts in proportion to where it falls among the nodes
        (#292).
    */
    class DiscretizedVanillaOption : public DiscretizedAsset
    {
      public:
        DiscretizedVanillaOption(const VanillaOption::arguments&,
                                 const StochasticProcess& process,
                                 const TimeGrid& grid = TimeGrid());

        void reset(Size size) override;

        std::vector<Time> mandatoryTimes() const override { return stoppingTimes_; }

      protected:
        void postAdjustValuesImpl() override;

      private:
        void applySpecificCondition();
        VanillaOption::arguments arguments_;
        std::vector<Time> stoppingTimes_;
    };

}


#endif
