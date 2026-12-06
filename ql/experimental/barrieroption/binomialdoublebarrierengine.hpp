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

/*! \file binomialdoublebarrierengine.hpp
    \brief Binomial Double Barrier option engine
*/

#ifndef quantlib_binomial_double_barrier_engine_hpp
#define quantlib_binomial_double_barrier_engine_hpp

#include <ql/experimental/barrieroption/discretizeddoublebarrieroption.hpp>
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/methods/lattices/binomialtree.hpp>
#include <ql/methods/lattices/bsmlattice.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <ql/processes/blackscholesprocess.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <cmath>
#include <utility>

namespace QuantLib
{

    //! Pricing engine for double barrier options using binomial trees
    /*! \ingroup barrierengines

        \note This engine requires the discretized option classes.  By default it takes
              DiscretizedDermanKaniDoubleBarrierOption, Derman and Kani's lattice, which interpolates the value next to
              each barrier.  Until #506 it took the plain lattice, DiscretizedDoubleBarrierOption, which knocks a path
              out, or in, at the first node at or past a barrier, so a barrier between two levels of nodes is in effect
              up to a level further out, and which level moves with the number of steps.  With a spot of 100, r 5 %,
              q 0 and a volatility of 20 % over a year, at 950 to 1,050 steps, a double knock-out call struck at 100
              inside barriers at 80 and 120, worth 1.1147, comes out on the plain lattice up to 0.1355 above its value
              on a Cox-Ross-Rubinstein tree, and up to between 0.0718 (Tian) and 0.1356 (Leisen-Reimer and Joshi) above
              it on Jarrow-Rudd, additive equal-probabilities, Trigeorgis, Tian, Leisen-Reimer and Joshi trees; on
              Derman and Kani's lattice it is within 0.0057 on a Cox-Ross-Rubinstein tree and within 0.0173 on the
              others.  In the same setting, against a finite-difference solution, Derman and Kani's lattice prices a
              call, a put and a cash-or-nothing call struck at 100, each as a knock-in, a knock-out, a KIKO and a KOKI
              option, within 0.0103 on Cox-Ross-Rubinstein, Jarrow-Rudd and Tian trees, where the plain lattice is up to
              0.1355 off.

        \note Leisen-Reimer and Joshi trees, and their extended versions, take an odd number of steps: given an even
              number, the engine prices on one step more, as the tree is built (#472).

        \note A European payoff is paid whatever its sign, as its holder can't decline it, so a gap payoff's
              negative part counts; with American or Bermudan exercise the holder exercises only where the payoff
              is worth more than holding on (#243).

        \note At expiry a European payoff that jumps, as a cash-or-nothing, asset-or-nothing or gap payoff does at its
              strike and a superfund or supershare one at both, counts its jump in proportion to where it falls among
              the nodes: the node whose cell holds the jump takes the payoff's average over the cell, so that the value
              doesn't swing with whether the number of steps puts a node on the jump (#292).  On a Leisen-Reimer or
              Joshi tree the jump at the strike stays at the nodes, as the tree is built around the strike and prices it
              there.  At a knock-out's barriers the cells stop, so a jump at or past a barrier counts at no live node,
              and where a barrier lies inside the cell of the live node next to it, the cell's average weighs each point
              by its distance to the barrier, or by the product of its distances to the two where the cell reaches both
              (#473).  The average can still be further off than the payoff at the nodes was: on a Cox-Ross-Rubinstein
              tree, struck at 80.5 inside barriers at 80 and 120, a cash-or-nothing call paying 10 comes out up to
              0.0082 off at 950 to 1,050 steps on the Derman-Kani lattice, against 0.0068 at the nodes alone; struck at
              82, 0.0083 against 0.020, and at 119.5, 0.0022 against 0.0073.  A call struck at or past the upper
              barrier, or a put struck at or past the lower one, comes out at 0.  With American or Bermudan exercise the
              exercise condition takes the payoff at the nodes.

        \test the correctness of the returned values is tested by
              checking it against analytic results.
    */
    template <class T, class D = DiscretizedDermanKaniDoubleBarrierOption>
    class BinomialDoubleBarrierEngine : public DoubleBarrierOption::engine
    {
      public:
        BinomialDoubleBarrierEngine(ext::shared_ptr<GeneralizedBlackScholesProcess> process, Size timeSteps)
        : process_(std::move(process)), timeSteps_(timeSteps)
        {
            QL_REQUIRE(timeSteps > 0, "timeSteps must be positive, " << timeSteps << " not allowed");
            registerWith(process_);
        }
        void calculate() const override;

      private:
        ext::shared_ptr<GeneralizedBlackScholesProcess> process_;
        Size timeSteps_;
    };


    // template definitions

    template <class T, class D>
    void BinomialDoubleBarrierEngine<T, D>::calculate() const
    {

        DayCounter rfdc = process_->riskFreeRate()->dayCounter();
        DayCounter divdc = process_->dividendYield()->dayCounter();
        DayCounter voldc = process_->blackVolatility()->dayCounter();
        Calendar volcal = process_->blackVolatility()->calendar();

        Real s0 = process_->stateVariable()->value();
        QL_REQUIRE(s0 > 0.0, "negative or null underlying given");
        Date maturityDate = arguments_.exercise->lastDate();
        Date referenceDate = process_->riskFreeRate()->referenceDate();
        Time maturity = rfdc.yearFraction(referenceDate, maturityDate);
        Rate r = process_->riskFreeRate()->zeroRate(maturityDate, rfdc, Continuous, NoFrequency);
        // The dividend yield and the volatility to the expiry per year of the risk-free curve's day counter, so that
        // the flat process, and so the tree, runs on one clock (#520): each times its own day counter's time of the
        // span over the risk-free one's, exactly 1 where the two count days alike.
        Rate q = process_->dividendYield()->zeroRate(maturityDate, divdc, Continuous, NoFrequency) *
                 detail::perYearOf(divdc.yearFraction(referenceDate, maturityDate), maturity);
        Volatility v = process_->blackVolatility()->blackVol(maturityDate, s0) *
                       std::sqrt(detail::perYearOf(voldc.yearFraction(referenceDate, maturityDate), maturity));

        // binomial trees with constant coefficient
        Handle<YieldTermStructure> flatRiskFree(
            ext::shared_ptr<YieldTermStructure>(new FlatForward(referenceDate, r, rfdc)));
        Handle<YieldTermStructure> flatDividends(
            ext::shared_ptr<YieldTermStructure>(new FlatForward(referenceDate, q, rfdc)));
        Handle<BlackVolTermStructure> flatVol(
            ext::shared_ptr<BlackVolTermStructure>(new BlackConstantVol(referenceDate, volcal, v, rfdc)));

        ext::shared_ptr<StrikedTypePayoff> payoff = ext::dynamic_pointer_cast<StrikedTypePayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-striked payoff given");

        ext::shared_ptr<StochasticProcess1D> bs(
            new GeneralizedBlackScholesProcess(process_->stateVariable(), flatDividends, flatRiskFree, flatVol));

        ext::shared_ptr<T> tree(new T(bs, maturity, timeSteps_, payoff->strike()));

        // A tree can take more steps than it's given: Leisen-Reimer and Joshi trees take an odd number, one more than
        // an even number given.  The grid and the lattice take the tree's own number (#472).
        const Size steps = tree->columns() - 1;
        TimeGrid grid(maturity, steps);

        ext::shared_ptr<BlackScholesLattice<T>> lattice(new BlackScholesLattice<T>(tree, r, maturity, steps));

        D option(arguments_, *process_, grid);
        option.initialize(lattice, maturity);

        // Partial derivatives calculated from various points in the
        // binomial tree
        // (see J.C.Hull, "Options, Futures and other derivatives", 6th edition, pp 397/398)

        // Rollback to third-last step, and get underlying prices (s2) &
        // option values (p2) at this point
        option.rollback(grid[2]);
        Array va2(option.values());
        QL_ENSURE(va2.size() == 3, "Expect 3 nodes in grid at second step");
        Real p2u = va2[2];                    // up
        Real p2m = va2[1];                    // mid
        Real p2d = va2[0];                    // down (low)
        Real s2u = lattice->underlying(2, 2); // up price
        Real s2m = lattice->underlying(2, 1); // middle price
        Real s2d = lattice->underlying(2, 0); // down (low) price

        // Over moves too small to register, all the nodes of a step round to one price
        // and these differences are 0/0.  The value is still good; the Greeks aren't there.
        Real gamma = Null<Real>();
        if (s2u > s2m && s2m > s2d)
        {
            // calculate gamma by taking the first derivate of the two deltas
            Real delta2u = (p2u - p2m) / (s2u - s2m);
            Real delta2d = (p2m - p2d) / (s2m - s2d);
            gamma = (delta2u - delta2d) / ((s2u - s2d) / 2);
        }

        // Rollback to second-last step, and get option values (p1) at
        // this point
        option.rollback(grid[1]);
        Array va(option.values());
        QL_ENSURE(va.size() == 2, "Expect 2 nodes in grid at first step");
        Real p1u = va[1];
        Real p1d = va[0];
        Real s1u = lattice->underlying(1, 1); // up (high) price
        Real s1d = lattice->underlying(1, 0); // down (low) price

        Real delta = s1u > s1d ? (p1u - p1d) / (s1u - s1d) : Null<Real>();

        // Finally, rollback to t=0
        option.rollback(0.0);
        Real p0 = option.presentValue();

        results_.value = p0;
        results_.delta = delta;
        results_.gamma = gamma;
        // theta can be approximated by calculating the numerical derivative
        // between mid value at third-last step and at t0. The underlying price
        // is the same, only time varies.
        results_.theta = (p2m - p0) / grid[2];
    }

}


#endif
