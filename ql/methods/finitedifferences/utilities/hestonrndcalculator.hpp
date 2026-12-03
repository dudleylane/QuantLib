/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2015 Johannes Göttker-Schnetmann
 Copyright (C) 2015 Klaus Spanderen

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

/*! \file hestonrndcalculator.hpp
    \brief risk neutral terminal density calculator for the
           Heston stochastic volatility model
*/

#ifndef quantlib_heston_risk_neutral_density_calculator_hpp
#define quantlib_heston_risk_neutral_density_calculator_hpp

#include <ql/methods/finitedifferences/utilities/riskneutraldensitycalculator.hpp>
#include <ql/shared_ptr.hpp>
#include <complex>

namespace QuantLib
{
    class HestonProcess;

    namespace detail
    {

        //! The distribution of X = log(S_t / F_t) under the Heston model, F_t the forward
        /*! Its density and its tails are Fourier inversions on a line Im w = a strictly inside the strip of finite
            moments E[e^{aX}] (a contour shift; Andersen and Lake, 2018). The strip's ends are where the moment's
            explosion time is t (Andersen and Piterbarg, 2007), held to +-200. The density's line goes through the
            saddle point of e^{-a y} E[e^{aX}], where its integrand neither cancels nor grows, and each integral
            stops where the characteristic function falls below 1e-16 of its value at 0, refusing one that hasn't
            fallen by 1e5. Every Gauss-Lobatto runs without its convergence estimate, which accepted subintervals it
            hadn't resolved (#387). AnalyticPDFHestonEngine prices with it, and HestonRNDCalculator::pdf is its
            density.

            An integral can still miss its accuracy many times over where its integrand oscillates many times before
            it decays: at kappa 0.5, sigma 2, rho 1 and thirty years, the density 4 standard deviations below the
            mean, asked for to 3.35e-12, was 1.1e-9 off. At rho = -1 or 1 the characteristic function decays only
            as exp(-c sqrt(u)), and at rho = 1 with sigma = 2 kappa, where X is an affine function of v_t, only as
            u^(-2 kappa theta / sigma^2), so an integral can still be above the cutoff at Re w = 1e5, and is refused.

            References:

            L. Andersen and V. Piterbarg, 2007, Moment explosions in stochastic volatility models, Finance and
            Stochastics 11, 29-50.

            L. Andersen and M. Lake, 2018, Robust High-Precision Option Pricing by Fourier Transforms: Contour
            Deformations and Double-Exponential Quadrature,
            https://papers.ssrn.com/sol3/papers.cfm?abstract_id=3231626
        */
        class HestonLogMoneynessDistribution
        {
          public:
            HestonLogMoneynessDistribution(Real v0, Real kappa, Real theta, Real sigma, Real rho, Time t);

            //! E[e^{aX}] is finite for lowerMomentBound() < a < upperMomentBound()
            Real lowerMomentBound() const { return pMinus_; }
            Real upperMomentBound() const { return pPlus_; }
            //! the expected integrated variance V, so that E[X] = -V/2; X has no density where it is 0
            Real expectedIntegratedVariance() const { return variance_; }
            //! log E[e^{aX}], for a strictly inside the strip
            Real logMoment(Real a) const;
            //! the density of X at y, to an absolute accuracy, in at most maxEvaluations
            Real density(Real y, Real absoluteAccuracy, Size maxEvaluations) const;
            //! E[e^{sX} 1{X > y}] where upper, E[e^{sX} 1{X < y}] where not, for s strictly inside the strip
            Real tail(Real y, Real s, bool upper, Real absoluteAccuracy, Size maxEvaluations) const;

          private:
            std::complex<Real> lnPsi(const std::complex<Real>& w) const;
            Real explosionTime(Real q) const;
            Real momentBound(bool upper) const;
            Real saddlePoint(Real y) const;
            Real cutoff(Real a, Real logM) const;

            Real v0_, kappa_, theta_, sigma_, rho_;
            Time t_;
            Real variance_, pMinus_, pPlus_;
        };
    }

    //! Risk neutral terminal probability density for the Heston model

    /*! pdf is detail::HestonLogMoneynessDistribution's density (#387), and cdf, P(log S_t <= x), comes from its
        tails (#496), each to an absolute accuracy of 0.1 integrationEps, a target rather than a bound (#497). invcdf
        solves cdf = q by Brent's method to 0.1 integrationEps, from the Black-Scholes quantile at the expected average
        variance. Where the expected integrated variance is 0, log S_t is log F with certainty: cdf is a step there,
        invcdf returns log F, and pdf refuses.
     */

    class HestonRNDCalculator : public RiskNeutralDensityCalculator
    {
      public:
        explicit HestonRNDCalculator(ext::shared_ptr<HestonProcess> hestonProcess,
                                     Real integrationEps = 1e-6,
                                     Size maxIntegrationIterations = 10000UL);

        // x=ln(S)
        Real pdf(Real x, Time t) const override;
        Real cdf(Real x, Time t) const override;
        Real invcdf(Real q, Time t) const override;

      private:
        Real x_t(Real x, Time t) const;

        const ext::shared_ptr<HestonProcess> hestonProcess_;
        const Real x0_;
        const Real integrationEps_;
        const Size maxIntegrationIterations_;
    };
}

#endif
