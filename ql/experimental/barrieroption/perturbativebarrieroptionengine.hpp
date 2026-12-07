/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2008 StatPro Italia srl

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

/*! \file perturbativebarrieroptionengine.hpp
    \brief perturbative barrier-option engine
*/

#ifndef quantlib_perturbative_barrier_option_engine_hpp
#define quantlib_perturbative_barrier_option_engine_hpp

#include <ql/instruments/barrieroption.hpp>
#include <ql/processes/blackscholesprocess.hpp>

namespace QuantLib
{

    namespace detail
    {
        //! the probability that X1 < h1, X2 < h2 and X3 < h3, for standard normal variables with the given correlations
        Real trivariateCumulativeNormal(Real h1, Real h2, Real h3, Real r21, Real r31, Real r32);
    }

    //! perturbative barrier-option engine
    /*! This engine implements the approach described in
        <http://www.econ.univpm.it/recchioni/finance/w3/>.

        It integrates over the risk-free curve's times, and reads the dividend curve and the volatility at their own
        times of the same dates, taken as proportional to the risk-free curve's with the ratio at the expiry. That is
        exact where their day counters are proportional, as Actual360 and Actual365Fixed are, and otherwise an
        approximation at the dates between today and the expiry.

        Every order works in units of variance, so the engine refuses a volatility with none from the risk-free
        curve's reference date to the expiry.  Order 2 integrates over two times, and a price takes thousands of times
        as long as one at order 1.

        The expansion is in the departure of the drift per unit of variance from its average, so where the barrier
        matters and that drift changes over the option's life, it converges more slowly as the volatility falls, and
        the engine's terms move away from the expansion's (#563).  On an up-and-out put under a barrier of 120, with
        r - q rising from 0 to 6 % over a year and the forward ending on the barrier, a strike of 119 is 2.2 % off at
        order 1 and 0.54 % off at order 2 at a volatility of 2 %, and at 1 % the second-order term is larger than the
        first.

        \warning This was reported to fail tests on Mac OS X 10.8.4.

        \ingroup barrierengines
    */
    class PerturbativeBarrierOptionEngine : public BarrierOption::engine
    {
      public:
        explicit PerturbativeBarrierOptionEngine(ext::shared_ptr<GeneralizedBlackScholesProcess>,
                                                 Natural order = 1,
                                                 bool zeroGamma = false);
        void calculate() const override;

      private:
        ext::shared_ptr<GeneralizedBlackScholesProcess> process_;
        Natural order_;
        bool zeroGamma_;
    };

}


#endif
