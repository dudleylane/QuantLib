/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2007 Klaus Spanderen
 Copyright (C) 2007 StatPro Italia srl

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

/*! \file analytichestonhullwhiteengine.hpp
    \brief analytic heston engine incl. stochastic interest rates
*/

#ifndef quantlib_analytic_heston_hull_white_engine_hpp
#define quantlib_analytic_heston_hull_white_engine_hpp

#include <ql/models/equity/hestonmodel.hpp>
#include <ql/models/shortrate/onefactormodels/hullwhite.hpp>
#include <ql/pricingengines/vanilla/analytichestonengine.hpp>

namespace QuantLib
{

    //! Analytic Heston engine incl. stochastic interest rates
    /*! This class is pricing a european option under the following process

        \f[
        \begin{array}{rcl}
        dS(t, S)  &=& (r-d) S dt +\sqrt{v} S dW_1 \\
        dv(t, S)  &=& \kappa (\theta - v) dt + \sigma \sqrt{v} dW_2 \\
        dr(t)     &=& (\theta(t) - a r) dt + \eta dW_3 \\
        dW_1 dW_2 &=& \rho dt \\
        dW_1 dW_3 &=& 0 \\
        dW_2 dW_3 &=& 0 \\
        \end{array}
        \f]

        References:

        Karel in't Hout, Joris Bierkens, Antoine von der Ploeg,
        Joe in't Panhuis, A Semi closed-from analytic pricing formula for
        call options in a hybrid Heston-Hull-White Model.

        A. Sepp, Pricing European-Style Options under Jump Diffusion
        Processes with Stochastic Volatility: Applications of Fourier
        Transform (<http://math.ut.ee/~spartak/papers/stochjumpvols.pdf>)

        The constructor taking an integration order prices on that many
        Gauss-Laguerre nodes with AnalyticHestonEngine's AngledContour form,
        on whose line the rates' term only damps. Until #378 it took
        Gatheral's form, whose P1 is taken on Im z = -1, near which the
        characteristic function is singular where moments of order just
        above 1 explode within the option's life: on two grids of
        parameters that form was up to 0.89 off, and the angled contour is up
        to 0.046 off. On some rows at a small v0, at the money, it is
        further off than Gatheral's was (#490). The constructor taking a
        relative tolerance keeps Gatheral's form, on Gauss-Lobatto (#491),
        and AnalyticH1HWEngine takes Gatheral's form with both (#492).

        \ingroup vanillaengines

        \test the correctness of the returned value is tested by
              reproducing results available in web/literature, testing
              against QuantLib's analytic Heston and
              Black-Scholes-Merton Hull-White engine
    */
    class AnalyticHestonHullWhiteEngine : public AnalyticHestonEngine
    {
      public:
        // see AnalticHestonEninge for usage of different constructors
        AnalyticHestonHullWhiteEngine(const ext::shared_ptr<HestonModel>& hestonModel,
                                      ext::shared_ptr<HullWhite> hullWhiteModel,
                                      Size integrationOrder = 144);

        AnalyticHestonHullWhiteEngine(const ext::shared_ptr<HestonModel>& model,
                                      ext::shared_ptr<HullWhite> hullWhiteModel,
                                      Real relTolerance,
                                      Size maxEvaluations);


        void update() override;
        void calculate() const override;

      protected:
        // with the form and the integration given: AnalyticH1HWEngine keeps Gatheral's form with both (#378)
        AnalyticHestonHullWhiteEngine(const ext::shared_ptr<HestonModel>& model,
                                      ext::shared_ptr<HullWhite> hullWhiteModel,
                                      ComplexLogFormula cpxLog,
                                      const Integration& integration);

        std::complex<Real> addOnTerm(Real phi, Time t, Size j) const override;
        // -m (z^2 + i z): the term addOnTerm gives at z = phi - i for j = 1 and at z = phi for j = 2 (#378)
        std::function<std::complex<Real>(const std::complex<Real>&)> complexAddOnTerm(Time t) const override;

        const ext::shared_ptr<HullWhite> hullWhiteModel_;

      private:
        void setParameters();
        mutable Real m_;
        mutable Real a_, sigma_;
    };

    inline std::complex<Real> AnalyticHestonHullWhiteEngine::addOnTerm(Real u, Time, Size j) const
    {
        return std::complex<Real>(-m_ * u * u, u * (m_ - 2 * m_ * (j - 1)));
    }

}

#endif
