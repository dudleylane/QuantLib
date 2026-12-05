/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2009 Dimitri Reiswich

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

/*! \file analyticcompoundoptionengine.hpp
    \brief Analytic compound option engines
*/

#ifndef quantlib_analytic_compound_option_engine_hpp
#define quantlib_analytic_compound_option_engine_hpp

#include <ql/instruments/compoundoption.hpp>
#include <ql/math/distributions/bivariatenormaldistribution.hpp>
#include <ql/processes/blackscholesprocess.hpp>

namespace QuantLib
{

    //! Pricing engine for compound options using analytical formulae
    /*! The formulas are taken from "Foreign Exchange Risk",
        Uwe Wystup, Risk 2002, where closed form Greeks are available.
        (not available in Haug 2007).
        Value: Page 84, Greeks: Pages 94-95.

        The engine works from discount factors and total variances, so the curves and the volatility needn't be flat:
        the option depends only on the underlying at the mother's expiry, and on the forward and the variance between
        the two expiries. Both variances are read at the daughter's strike, a level of the underlying; the mother's
        strike is a premium. A variance that falls between the two expiries is refused. With no variance to the
        mother's expiry, the underlying there is its forward.

        Times are the volatility's day counter's. Vega is per unit of a shift of the volatility to both expiries,
        and theta per year with each expiry's zero rates and volatility held, as BlackCalculator's are.

        \test the correctness of the returned value is tested by
              reproducing results available in literature, and on
              curves and volatilities that aren't flat against the
              integral over the underlying at the mother's expiry.

        \test the Greeks are tested on such curves and volatilities
              against finite differences.
    */
    class AnalyticCompoundOptionEngine : public CompoundOption::engine
    {
      public:
        explicit AnalyticCompoundOptionEngine(ext::shared_ptr<GeneralizedBlackScholesProcess> process);
        void calculate() const override;

      private:
        CumulativeNormalDistribution N_;
        NormalDistribution n_;
        ext::shared_ptr<GeneralizedBlackScholesProcess> process_;

        // helper methods
        Time residualTimeMother() const;
        Time residualTimeDaughter() const;
        Time volatilityTimeMother() const;
        Time volatilityTimeDaughter() const;

        Date maturityMother() const;
        Date maturityDaughter() const;

        Real strikeDaughter() const;
        Real strikeMother() const;

        Real spot() const;

        Real variance(const Date& d) const;

        Real riskFreeRateMother() const;
        Real riskFreeRateDaughter() const;
        Real dividendRateDaughter() const;

        Real typeDaughter() const;
        Real typeMother() const;

        DiscountFactor riskFreeDiscountDaughter() const;
        DiscountFactor riskFreeDiscountMother() const;

        DiscountFactor dividendDiscountDaughter() const;
        DiscountFactor dividendDiscountMother() const;

        ext::shared_ptr<PlainVanillaPayoff> payoffMother() const;
        ext::shared_ptr<PlainVanillaPayoff> payoffDaughter() const;
    };

}

#endif
