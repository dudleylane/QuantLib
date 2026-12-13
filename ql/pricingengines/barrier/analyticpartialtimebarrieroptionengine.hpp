/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2014 Master IMAFA - Polytech'Nice Sophia - Université de Nice Sophia Antipolis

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

/*! \file analyticpartialtimebarrieroptionengine.hpp
    \brief Analytic engine for partial-time barrier options
*/

#ifndef quantlib_analytic_partial_time_barrier_option_engine_hpp
#define quantlib_analytic_partial_time_barrier_option_engine_hpp

#include <ql/instruments/partialtimebarrieroption.hpp>
#include <ql/processes/blackscholesprocess.hpp>
#include <utility>

namespace QuantLib
{

    //! analytic engine for partial-time %barrier %options.
    /*! Formulas from Haug, Option Pricing Formulas.

        It doesn't currently cover the case of knock-in
        partial-time end options.

        The engine times the option from today, the earliest of
        the curves' and the volatility's reference dates. A start
        window watches the underlying from today, and so does an
        end window of type B2 whose cover date is today. A spot
        already past the barrier is then refused with "barrier
        touched", as in AnalyticBarrierEngine.

        A cover date before today is refused, since part of the
        window would be in the past.

        The formulas take the curves and the volatility through
        the discount factors and the variances to the cover date
        and to the exercise, each read where its own day counter
        puts the date, and the variances at the option's own
        strike. So the forwards and the variances at both dates,
        and the correlation between the underlying there, are the
        market's whatever the term structures.

        Over the window the barrier is watched in, the drift per
        unit of variance is taken as the one that gives the
        forwards at both of its ends. That is exact where it is
        constant over the window, as on curves and a volatility
        whose forward rates are flat there, whatever they do
        outside it. Where it changes inside the window, the path
        between the window's ends is taken as a Brownian bridge
        with a straight mean, while the market's bends with the
        drift: a forward rate moving by 2 to 4 points across a
        six-month window, or the forward volatility by 4 to 10
        points, put the worst prices measured 0.026 to 0.115 off
        on a spot of 100 (#532).

        With no variance over the window the underlying follows
        its forward there, taken at the window's ends, so a
        barrier the forward crosses and crosses back inside the
        window isn't hit. An end window is taken so where its
        variance is below QL_EPSILON, or so small against the
        carry over it that the formulas' reflected terms would
        lose their digits to rounding. On a spot of 100 with a
        variance of 0.02 to the cover date, prices on either side
        of the second switch were within 1.5e-7 of the
        definition's, and below the first, where there is no
        carry over the window, within 5.2e-7. A variance to the
        exercise below the one to the cover date is refused.

        \test the engine is tested on curves and volatilities
              that aren't flat against the definition, integrated
              over the underlying at the cover date.
    */
    class AnalyticPartialTimeBarrierOptionEngine : public PartialTimeBarrierOption::engine
    {
      public:
        explicit AnalyticPartialTimeBarrierOptionEngine(ext::shared_ptr<GeneralizedBlackScholesProcess> process);
        void calculate() const override;

      private:
        // The spot, and the discount factors and variances to the cover date (1) and to the exercise (2), of the call
        // the formulas price: a put comes as the call on the exchanged curves.
        struct Market
        {
            Real spot;
            DiscountFactor riskFree1, riskFree2, dividend1, dividend2;
            Real variance1, variance2;
        };
        // The arguments of the formulas' normal distributions, the correlation between the underlying at the two
        // dates, and the logarithms of the powers that weigh the reflected terms.
        struct Terms
        {
            Real d1, d2, e1, e2, e3, e4, f1, f2, g1, g2, g3, g4, rho, logPower, logPower1;
        };
        ext::shared_ptr<GeneralizedBlackScholesProcess> process_;
        Real calculate(PartialTimeBarrierOption::arguments& arguments,
                       const ext::shared_ptr<PlainVanillaPayoff>& payoff,
                       const Market& market) const;
        Terms terms(Real barrier, Real strike, const Market& market, bool endWindow) const;
        Real M(Real a, Real b, Real rho) const;
        Real powerTimesM(Real logPower, Real a, Real b, Real rho) const;
        Real CoB2(Barrier::Type barrierType, Real barrier, Real strike, const Market& market) const;
        Real CoB1(Real barrier, Real strike, const Market& market) const;
        Real CA(Integer n, Real barrier, Real strike, const Market& market) const;
        Real CIA(Integer n, Real barrier, Real strike, const Market& market) const;
        Real endWindowWithoutVarianceInIt(PartialBarrier::Range range,
                                          Barrier::Type barrierType,
                                          Real barrier,
                                          Real strike,
                                          const Market& market) const;
        Real vanilla(Real strike, const Market& market) const;
    };

}


#endif
