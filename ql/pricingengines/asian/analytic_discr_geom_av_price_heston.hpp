/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2020 Jack Gillett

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

/*! \file analytic_discr_geom_av_price_heston.hpp
    \brief Analytic engine for discrete geometric average price Asian
           in the Heston model
*/

#ifndef quantlib_analytic_discrete_geometric_average_price_asian_heston_engine_hpp
#define quantlib_analytic_discrete_geometric_average_price_asian_heston_engine_hpp

#include <ql/exercise.hpp>
#include <ql/instruments/asianoption.hpp>
#include <ql/math/integrals/gaussianquadratures.hpp>
#include <ql/processes/hestonprocess.hpp>
#include <complex>

namespace QuantLib
{

    //! Pricing engine for European discrete geometric average price Asian
    /*! This class implements a discrete geometric average price
        Asian option with European exercise under the Heston stochastic
        vol model where spot and variance follow the processes

        \f[
        \begin{array}{rcl}
        dS(t, S)  &=& (r-d) S dt +\sqrt{v} S dW_1 \\
        dv(t, S)  &=& \kappa (\theta - v) dt + \sigma \sqrt{v} dW_2 \\
        dW_1 dW_2 &=& \rho dt \\
        \end{array}
        \f]

        References:

        Implements the analytical solution for continuous geometric Asian
        options developed in "A Recursive Method for Discretely Monitored
        Geometric Asian Option Prices", B. Kim, J. Kim, J. Kim & I. S. Wee,
        Bull. Korean Math. Soc. 53, 733-749 (2016)

        The exponent of Phi is formed without the published terms in
        1/sigma^2, which grow and cancel as the volatility of variance
        sigma falls: the recursion for omega tilde (Equation 19), and
        kappa^2 theta (T - t) / sigma^2 against the sum of the logs of
        F, are recast so that neither forms them (#384). Terms in
        1/sigma remain, so rounding still grows as sigma falls. Where
        an interval's F, as published, isn't finite, the branch of its
        log can't be followed, and the price is NaN (#392).

        \ingroup asianengines

        \test
        - the correctness of the returned value is tested by reproducing
              results in Tables 1, 2 and 3 of the paper

        \todo handle seasoned options
    */
    class AnalyticDiscreteGeometricAveragePriceAsianHestonEngine : public DiscreteAveragingAsianOption::engine
    {
      public:
        explicit AnalyticDiscreteGeometricAveragePriceAsianHestonEngine(ext::shared_ptr<HestonProcess> process,
                                                                        Real xiRightLimit = 100.0);
        void calculate() const override;

        /*! Equation (21): the mean of exp(s Y + w log S(T)) seen from t, with Y the sum of log S over the times in t_n
            from kStar on, divided by the size of t_n. The discount factors are those that the process's two curves have
            at t, T and those times. tauK has the first kStar times of t_n, then t, the other times of t_n and T, and
            from t on none is before the one in front of it.
        */
        std::complex<Real> Phi(std::complex<Real> s,
                               std::complex<Real> w,
                               Time t,
                               Time T,
                               Size kStar,
                               const std::vector<Time>& t_n,
                               const std::vector<Time>& tauK) const;

      private:
        // Initial process params
        Real v0_, rho_, kappa_, theta_, sigma_, logS0_;
        Handle<YieldTermStructure> dividendYield_;
        Handle<YieldTermStructure> riskFreeRate_;
        Handle<Quote> s0_;

        ext::shared_ptr<HestonProcess> process_;

        // A lookup table for the reuslts of omega_tilde() to avoid repeated calls for given Phi call
        mutable std::map<Size, std::complex<Real>> omegaTildeLookupTable_;

        // Cutoff parameter for integral in Eqs (23) and (24)
        Real xiRightLimit_;

        // Integrator for equation (23) and (24)
        GaussLegendreIntegration integrator_;

        // Integrand
        class Integrand;

        // The logs of the discount factors that Eq (16) needs: what the risk-free rate less the dividend yield comes to
        // until the start, the expiry and each fixing
        struct Carry
        {
            Real toStart = 0.0, toExpiry = 0.0;
            std::vector<Real> toFixing;
        };

        Carry carryTo(Time t, Time T, const std::vector<Time>& t_n) const;

        // Equation (21), on what carryTo() returns for the same times
        std::complex<Real> phiOnCarry(std::complex<Real> s,
                                      std::complex<Real> w,
                                      Time t,
                                      Time T,
                                      Size kStar,
                                      const std::vector<Time>& t_n,
                                      const std::vector<Time>& tauK,
                                      const Carry& carry) const;

        // Equation (11)
        std::complex<Real> F(const std::complex<Real>& z1, const std::complex<Real>& z2, Time tau) const;

        std::complex<Real> F_tilde(const std::complex<Real>& z1, const std::complex<Real>& z2, Time tau) const;

        // Equation (14)
        std::complex<Real> z(const std::complex<Real>& s, const std::complex<Real>& w, Size k, Size n) const;

        // Equation (15)
        std::complex<Real>
        omega(const std::complex<Real>& s, const std::complex<Real>& w, Size k, Size kStar, Size n) const;

        // Equation (16)
        std::complex<Real> a(const std::complex<Real>& s,
                             const std::complex<Real>& w,
                             Time t,
                             Time T,
                             Size kStar,
                             const std::vector<Time>& t_n,
                             const Carry& carry) const;

        // Equation (19)
        std::complex<Real> omega_tilde(const std::complex<Real>& s,
                                       const std::complex<Real>& w,
                                       Size k,
                                       Size kStar,
                                       Size n,
                                       const std::vector<Time>& tauK) const;
    };
}


#endif
