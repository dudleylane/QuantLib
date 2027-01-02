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

/*! \file analytic_cont_geom_av_price_heston.hpp
    \brief Analytic engine for continuous geometric average price Asian
           in the Heston model
*/

#ifndef quantlib_analytic_continuous_geometric_average_price_asian_heston_engine_hpp
#define quantlib_analytic_continuous_geometric_average_price_asian_heston_engine_hpp

#include <ql/exercise.hpp>
#include <ql/instruments/asianoption.hpp>
#include <ql/processes/hestonprocess.hpp>
#include <complex>
#include <concepts>
#include <utility>

namespace QuantLib
{

    //! Pricing engine for European continuous geometric average price Asian
    /*! This class implements a continuous geometric average price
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

        The joint transform of the average and the spot is that of
        "Pricing of geometric Asian options under Heston's stochastic
        volatility model", B. Kim & I. S. Wee, Quantative Finance 14:10,
        1795-1809 (2014). The paper gives it as a series in powers of
        the time to expiry, of which the engine took 50 terms until
        #895: too few at a high volatility of variance or a long expiry.
        Its exponent is now integrated from the model's own equations,
        by Taylor steps whose length follows the solution, with no term
        in 1/sigma^2 where the variance hardly moves (#552) and with the
        logarithm on its branch.

        The price comes from Lewis's form on Re s = 1/2,

        \f[
        C = F - \frac{\sqrt{K}}{\pi} \int_0^\infty
            \frac{\mathrm{Re}\left[\Phi(1/2 + iu) e^{-iu \log K}\right]}{u^2 + 1/4} du,
        \f]

        with F the average's forward and K the strike, and puts by
        parity, as AnalyticDiscreteGeometricAveragePriceAsianHestonEngine
        takes it: the cut-off is where the integrand's tail bound falls
        to relativeAccuracy / 100 of K, the range up to it is cut into
        pieces no longer than a period of the integrand's oscillation,
        and each is integrated by adaptive Gauss-Kronrod, to
        relativeAccuracy times the larger of F and K in all. The price
        is refused where that needs more than maxEvaluations evaluations
        of the integrand, or more than 10 times as many Taylor steps.
        Where the average is known, as where the option expires today or
        the variance starts at 0 and stays there, and at a strike at or
        below 0, the price is its discounted intrinsic value, with no
        integral taken. So it is where a moment of the average bounds
        the time value by relativeAccuracy times the larger of F and K.

        The averaging starts on the risk-free curve's reference date. An
        option that names another start date is refused (#955).

        \ingroup asianengines

        \test
        - the correctness of the returned value is tested by reproducing
              results in Table 1 and Table 4 of the paper, and prices
              found by an integration of their own

        \todo handle seasoned options
    */
    class AnalyticContinuousGeometricAveragePriceAsianHestonEngine : public ContinuousAveragingAsianOption::engine
    {
      public:
        //! relativeAccuracy 1e-10 and maxEvaluations 100,000
        explicit AnalyticContinuousGeometricAveragePriceAsianHestonEngine(ext::shared_ptr<HestonProcess> process);
        /*! The integral is taken to relativeAccuracy times the larger of the average's forward and the strike, and cut
            off where a bound on its tail falls to relativeAccuracy / 100 of the strike. The price is refused where that
            needs more than maxEvaluations evaluations of the integrand, or more than 10 times as many Taylor steps.
        */
        AnalyticContinuousGeometricAveragePriceAsianHestonEngine(ext::shared_ptr<HestonProcess> process,
                                                                 Real relativeAccuracy,
                                                                 Size maxEvaluations);
        /*! \deprecated No series is summed, and the integral's cut-off is found from its integrand, so both arguments
                        are ignored. Use one of the other constructors.
                        Deprecated after version 1.0.0.
        */
        template <std::integral Terms>
        [[deprecated("No series is summed and the cut-off is found from the integrand; use another constructor")]]
        AnalyticContinuousGeometricAveragePriceAsianHestonEngine(ext::shared_ptr<HestonProcess> process,
                                                                 Terms /*summationCutoff*/,
                                                                 Real /*xiRightLimit*/ = 100.0)
        : AnalyticContinuousGeometricAveragePriceAsianHestonEngine(std::move(process))
        {
        }
        void calculate() const override;

        /*! Equation (25): the mean of exp(s Y + w log S(T)) seen from t, where Y is the integral of log S from t to T,
            over T, and the spot and the variance at t are the process's own. Where s and w are real and that mean is
            infinite, this returns infinity.
        */
        std::complex<Real> Phi(const std::complex<Real>& s, const std::complex<Real>& w, Real T, Real t = 0.0) const;
        /*! \deprecated No series is summed, so its number of terms is ignored. Use the other overload.
                        Deprecated after version 1.0.0.
        */
        [[deprecated("No series is summed; use the overload without cutoff")]]
        std::complex<Real>
        Phi(const std::complex<Real>& s, const std::complex<Real>& w, Real T, Real t, Size cutoff) const;

      private:
        // Initial process params
        Real v0_, rho_, kappa_, theta_, sigma_;
        Handle<YieldTermStructure> dividendYield_;
        Handle<YieldTermStructure> riskFreeRate_;
        Handle<Quote> s0_;

        ext::shared_ptr<HestonProcess> process_;

        // The integral's accuracy, relative to the larger of the forward and the strike, and its budget
        Real relativeAccuracy_;
        Size maxEvaluations_;

        // What the risk-free rate less the dividend yield comes to from t to T, and the integral over the times between
        // of what it comes to until then
        struct Carry
        {
            Real toExpiry = 0.0, integral = 0.0;
        };

        Carry carryTo(Time t, Time T) const;

        // The logarithm of Phi, on what carryTo() returns for the same times. It adds the steps it takes to steps, and
        // is refused where they come to more than 10 times maxEvaluations.
        std::complex<Real> logPhi(const std::complex<Real>& s,
                                  const std::complex<Real>& w,
                                  Time T,
                                  Time t,
                                  const Carry& carry,
                                  Size& steps) const;
    };
}


#endif
