/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2006 Warren Chou
 Copyright (C) 2007 StatPro Italia srl
 Copyright (C) 2014 Francois Botha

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

/*! \file analyticcontinuouspartialfloatinglookback.hpp
    \brief Analytic engine for continuous floating-strike lookback
*/

#ifndef quantlib_analytic_continuous_partial_floating_lookback_engine_hpp
#define quantlib_analytic_continuous_partial_floating_lookback_engine_hpp

#include <ql/instruments/lookbackoption.hpp>
#include <ql/math/distributions/bivariatenormaldistribution.hpp>
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/pricingengines/lookback/analyticcontinuousfloatinglookback.hpp>
#include <ql/processes/blackscholesprocess.hpp>


namespace QuantLib
{

    //! Pricing engine for European continuous partial-time floating-strike lookback option
    /*! Formula from "Option Pricing Formulas, Second Edition",
        E.G. Haug, 2006, p.146

        The formulas take the curves and the volatility through
        the discount factors and the variances to the end of the
        lookback period and to the exercise, each read where its
        own day counter puts the date, and the variances at the
        extreme so far. So the forwards and the variances at both
        dates are the market's whatever the term structures.

        Over the lookback period, the drift per unit of variance
        is taken as the one that gives the forward at its end.
        That is exact where it is constant over the period, as on
        curves and a volatility whose forward rates are flat
        there, whatever they do outside it. Where it changes inside
        the period the formulas are an approximation (#532).

        With no variance over the period the underlying follows
        its forward there, taken at the period's ends. The period
        is taken so where its variance is below QL_EPSILON, or so
        small against the carry over it that the formulas'
        reflected terms would lose their digits to rounding. A
        variance to the exercise below the one to the end of the
        period is refused.

        \ingroup lookbackengines

        \test returned values are verified against results from
              literature, and on curves and volatilities that
              aren't flat against the definition.
    */
    class AnalyticContinuousPartialFloatingLookbackEngine : public ContinuousPartialFloatingLookbackOption::engine
    {
      public:
        AnalyticContinuousPartialFloatingLookbackEngine(ext::shared_ptr<GeneralizedBlackScholesProcess> process);
        void calculate() const override;

      private:
        // The spot, the extreme so far, lambda, and the discount factors and variances to the end of the lookback
        // period (1) and to the exercise (2).
        struct Market
        {
            Real spot, minmax, lambda;
            DiscountFactor riskFree1, riskFree2, dividend1, dividend2;
            Real variance1, variance2;
        };
        ext::shared_ptr<GeneralizedBlackScholesProcess> process_;
        CumulativeNormalDistribution f_;
        Real A(Real eta, const Market& market) const;
        Real periodWithoutVariance(Real eta, const Market& market) const;
        Real powerTimesM(const BivariateCumulativeNormalDistributionWe04DP& M, Real logPower, Real a, Real b) const;
        Real powerTimesN(Real logPower, Real a) const;
    };

}


#endif
