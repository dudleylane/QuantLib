/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2002, 2003, 2004 Ferdinando Ametrano
 Copyright (C) 2002, 2003 RiskMap srl
 Copyright (C) 2003, 2004, 2005, 2007 StatPro Italia srl
 Copyright (C) 2007 Affine Group Limited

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

/*! \file binomialengine.hpp
    \brief Binomial option engine
*/

#ifndef quantlib_binomial_engine_hpp
#define quantlib_binomial_engine_hpp

#include <ql/math/comparison.hpp>
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/methods/lattices/binomialtree.hpp>
#include <ql/methods/lattices/bsmlattice.hpp>
#include <ql/pricingengines/greeks.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <ql/pricingengines/vanilla/discretizedvanillaoption.hpp>
#include <ql/processes/blackscholesprocess.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <cmath>

namespace QuantLib
{

    //! Pricing engine for vanilla options using binomial trees
    /*! \ingroup vanillaengines

        \note Leisen-Reimer and Joshi trees, and their extended versions, take an odd number of steps: given an even
              number, the engine prices on one step more, as the tree is built (#472).

        \test the correctness of the returned values is tested by
              checking it against analytic results.

        \todo Greeks are not overly accurate. They could be improved
              by building a tree so that it has three points at the
              current time. The value would be fetched from the middle
              one, while the two side points would be used for
              estimating partial derivatives.
    */
    template <class T>
    class BinomialVanillaEngine : public VanillaOption::engine
    {
      public:
        BinomialVanillaEngine(ext::shared_ptr<GeneralizedBlackScholesProcess> process, Size timeSteps)
        : process_(std::move(process)), timeSteps_(timeSteps)
        {
            QL_REQUIRE(timeSteps >= 2, "at least 2 time steps required, " << timeSteps << " provided");
            registerWith(process_);
        }
        void calculate() const override;

      private:
        ext::shared_ptr<GeneralizedBlackScholesProcess> process_;
        Size timeSteps_;
    };


    // template definitions

    template <class T>
    void BinomialVanillaEngine<T>::calculate() const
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

        ext::shared_ptr<PlainVanillaPayoff> payoff = ext::dynamic_pointer_cast<PlainVanillaPayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-plain payoff given");

        ext::shared_ptr<StochasticProcess1D> bs(
            new GeneralizedBlackScholesProcess(process_->stateVariable(), flatDividends, flatRiskFree, flatVol));

        ext::shared_ptr<T> tree(new T(bs, maturity, timeSteps_, payoff->strike()));

        // A tree can take more steps than it's given: Leisen-Reimer and Joshi trees take an odd number, one more than
        // an even number given.  The grid and the lattice take the tree's own number (#472).
        const Size steps = tree->columns() - 1;
        TimeGrid grid(maturity, steps);

        ext::shared_ptr<BlackScholesLattice<T>> lattice(new BlackScholesLattice<T>(tree, r, maturity, steps));

        DiscretizedVanillaOption option(arguments_, *process_, grid);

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

        // Store results
        results_.value = p0;
        results_.delta = delta;
        results_.gamma = gamma;
        if (delta == Null<Real>() || gamma == Null<Real>())
        {
            results_.theta = Null<Real>();
        }
        else if (arguments_.exercise->type() == Exercise::American && arguments_.exercise->date(0) <= referenceDate &&
                 close_enough(p0, (*payoff)(s0)))
        {
            // The option is exercised now, and its value doesn't depend on the date.
            // Black-Scholes' equation, which blackScholesTheta solves, doesn't hold here.
            results_.theta = 0.0;
        }
        else
        {
            // per year of the volatility's day counter, as AnalyticEuropeanEngine's theta is (#524)
            results_.theta = blackScholesTheta(process_, results_.value, results_.delta, results_.gamma, maturityDate);
        }
    }

}


#endif
