/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2014 Klaus Spanderen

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

/*! \file analyticpdfhestonengine.hpp
    \brief Analytic engine for arbitrary European payoffs under the Heston model
*/

#ifndef quantlib_analytic_pdf_heston_engine_hpp
#define quantlib_analytic_pdf_heston_engine_hpp

#include <ql/instruments/vanillaoption.hpp>
#include <ql/models/equity/hestonmodel.hpp>
#include <ql/pricingengines/genericmodelengine.hpp>

namespace QuantLib
{

    //! Analytic engine for arbitrary European payoffs under the Heston model

    /*! The price is the discounted payoff's integral against the density of X = log(S_T / F_T), F_T the forward,
        which detail::HestonLogMoneynessDistribution inverts from the characteristic function (#387).

        - The body is X's mean -V/2 +- 8 standard deviations, V the expected integrated variance, widened to a
          StrikedTypePayoff's strike +- 1 standard deviation and split there.
        - Each end of the body is then held to where X's mass beyond it is below e^-46 by a Chernoff bound on X's
          moments, since near a correlation of -1 or 1 that mass can end well inside the 8 standard deviations; the
          upper end only where a moment E[S^n] of an order n above 1 is finite.
        - Where rho isn't 0, the body is split at y_b = -rho (v0 + kappa theta T) / sigma too. At rho = -1 X is at
          most y_b, at rho = 1 with kappa >= sigma / 2 it is at least y_b, and over a short expiry it stays near that
          side of y_b at any kappa; near such a rho X's density falls to 0 within a sliver past y_b, and a
          Gauss-Lobatto rule whose samples all fall past the sliver integrates 0 and accepts it. So each side of y_b
          is halved toward it, at most 8 times, until the piece next to it is no wider than 16 times the scale on
          which X's mass changes there: w = sqrt(1 - rho^2) sqrt(V) on the side of X's bulk, and on the sliver's side
          the smaller of w and l = (1 - rho^2) / (2 beta), beta = |rho| kappa / sigma + 1/2 where rho < 0 and - 1/2
          where rho > 0 (w where beta <= 0).
        - Beyond the body, where 61 samples at factors of 2 find the payoff affine, a + b S, each tail is exact:
          the discounted a P(X beyond) + b F E[e^X; X beyond], each inverted on its own line.
        - Elsewhere the range is extended until a Chernoff bound on the payoff's sampled growth C S^n is within
          its share. Where n leaves the strip of finite moments E[S^n], the price is infinite, and the engine
          refuses it.

        gaussLobattoEps is the price's absolute accuracy: the densities may take 2 % of it over the range, the
        body's integral 5 % and each end 2 %. It is what the integrals' error control aims at, not a bound: where
        an integrand oscillates many times before it decays, an integral can miss its share many times over (see
        detail::HestonLogMoneynessDistribution), as the lower tail did on a five-year put two standard deviations
        out of the money at kappa 2, sigma 2 and rho -0.8, which came out 1.24e-6 high.

        gaussLobattoIntegrationOrder bounds the evaluations of each Gauss-Lobatto integral; where one needs more, the
        engine throws, saying which integral, and a larger order prices most such options. Where the characteristic
        function decays slowly a density takes tens of thousands: at kappa 0.01, sigma 0.3 and v0 0.01 some ten-year
        options need more than 20,000, and at sigma 2, with v0 = theta = 0.04, more than half the one- and five-year
        calls and puts within two standard deviations of the money need more than 10,000, at kappa 0.5 and 2 and any
        correlation; the default throws there.

        Near rho = -1 or 1 an inversion can still be above its cutoff at Re w = 1e5, and the engine refuses it
        whatever the order. At kappa 0.5, for instance, it does so at rho = 1 at every expiry from a day to thirty
        years at sigma 1, and over a week at sigma 0.3; at rho = -1 from a month to ten years at sigma 2; and over
        a day at sigma 1 at either rho, as it does at kappa 4.

        At t = 0, which only an option with includeReferenceDateEvents reaches, the price is the discounted
        payoff at the forward.

        \warning The payoff is seen only through its values at the points the integrals sample. A kink or a jump
                 other than a StrikedTypePayoff's strike is integrated without a split, so the integrals' error
                 control can be fooled by it, and a feature narrower than the samples' spacing can be missed
                 whole: a box seen that way, paying 1 where F <= S_T < 1.001 F, worth 0.0147 over seven days at
                 kappa 1, sigma 2 and rho 0.7, came out at 0. Price a payoff made of striked pieces piece by piece.

        References:

        L. Andersen and V. Piterbarg, 2007, Moment explosions in stochastic volatility models, Finance and
        Stochastics 11, 29-50.

        L. Andersen and M. Lake, 2018, Robust High-Precision Option Pricing by Fourier Transforms: Contour
        Deformations and Double-Exponential Quadrature,
        https://papers.ssrn.com/sol3/papers.cfm?abstract_id=3231626

        Until #387 it integrated over a lognormal range on the density of A. Dragulescu and V. Yakovenko, 2002,
        Probability distribution of returns in the Heston model with stochastic volatility,
        http://arxiv.org/pdf/cond-mat/0203046.pdf

        \test the correctness of the returned value is tested by
              reproducing digital prices using call spreads and the
              AnalyticHestonEngine, and calls, puts and digitals
              against the AnalyticHestonEngine where the
              characteristic function decays slowly and near a
              correlation of -1 or 1.

    */
    class AnalyticPDFHestonEngine
    : public GenericModelEngine<HestonModel, VanillaOption::arguments, VanillaOption::results>
    {
      public:
        explicit AnalyticPDFHestonEngine(ext::shared_ptr<HestonModel> model,
                                         Real gaussLobattoEps = 1e-6,
                                         Size gaussLobattoIntegrationOrder = 10000UL);
        void calculate() const override;


        // probability in x_t = ln(s_t)
        Real Pv(Real x_t, Time t) const;

        // P(S_t <= X), the cumulative distribution function of S_t
        Real cdf(Real X, Time t) const;

      private:
        const Size maxIntegrationIterations_;
        const Real integrationEps_;

        const ext::shared_ptr<HestonModel> model_;
    };
}


#endif
