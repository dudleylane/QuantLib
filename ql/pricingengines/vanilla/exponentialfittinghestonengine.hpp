/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2020 Klaus Spanderen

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

/*! \file exponentialfittinghestonengine.hpp
    \brief analytic Heston-model engine based on exponential fitting
*/

#ifndef quantlib_exponential_fitting_heston_engine_hpp
#define quantlib_exponential_fitting_heston_engine_hpp

#include <ql/instruments/vanillaoption.hpp>
#include <ql/pricingengines/vanilla/analytichestonengine.hpp>
#include <vector>

namespace QuantLib
{
    class AnalyticHestonEngine;

    //! analytic Heston-model engine based on
    //  exponentially fitted Gauss-Laguerre quadrature

    /*! References:
        D. Conte, L. Ixaru, B. Paternoster, G. Santomauro, 2014
        Exponentially-fitted Gauss–Laguerre quadrature rule for
        integrals over an unbounded interval

        For adaptation details see
        https://hpcquantlib.wordpress.com/2020/05/17/optimized-heston-model-integration-exponentially-fitted-gauss-laguerre-quadrature-rule/

        With OptimalCV, no scaling given and alpha -0.5, the engine takes AngledContour where
        AnalyticHestonEngine::optimalControlVariate takes AsymptoticChF and c_inf times AngledContour's scaling is at
        least 0.05, a bound measured on samples of parameters (#373); elsewhere it takes optimalControlVariate's
        choice. AsymptoticChF is fitted at a scaling of 1 unless one is given, and there it was more than 1e-6 off on
        a spot of 100 on 3,067 of the 7,621 rows of six samples where the default takes it, by up to 1.6e-4. So with
        no scaling given its price is checked (#486): the rule also integrates AsymptoticChF's control variate
        corrected (AnalyticHestonEngine::AP_Helper::AsymptoticChFCorrection), on the nodes at 1 and at 2/3. Where the
        two corrected prices differ by more than 1e-9 times the spot, the engine takes AnalyticHestonEngine's price
        with AngledContour on exp-sinh at 1e-12, or with OptimalCV where that throws; elsewhere it takes the
        corrected price at 1 where the uncorrected one differs from it by more than that, and keeps the uncorrected
        one otherwise. Of the 7,610 rows with a reference none is now more than 1e-6 off, the worst 2.1e-7, and the
        engine falls back on 953 of the 7,621. The check adds about 1.3 times a price's instructions to each price it
        checks, and a fallback 11 to 12 times. Where both fallbacks throw, the uncorrected price stays, as before,
        and it can be far off. With a scaling given, AsymptoticChF is priced at it, unchecked.
    */


    class ExponentialFittingHestonEngine
    : public GenericModelEngine<HestonModel, VanillaOption::arguments, VanillaOption::results>
    {
      public:
        typedef AnalyticHestonEngine::ComplexLogFormula ControlVariate;

        explicit ExponentialFittingHestonEngine(const ext::shared_ptr<HestonModel>& model,
                                                ControlVariate cv = ControlVariate::OptimalCV,
                                                Real scaling = Null<Real>(),
                                                Real alpha = -0.5);

        void calculate() const override;

      private:
        const ControlVariate cv_;
        const Real scaling_, alpha_;
        const ext::shared_ptr<AnalyticHestonEngine> analyticEngine_;

        static std::vector<Real> moneyness_;
    };
}

#endif
