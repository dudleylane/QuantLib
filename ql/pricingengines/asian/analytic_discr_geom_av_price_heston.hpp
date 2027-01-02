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
#include <ql/processes/hestonprocess.hpp>
#include <complex>
#include <functional>

namespace QuantLib
{

    namespace detail
    {
        //! what lewisIntegral() returns: the integral, where it was cut off and the evaluations it took
        struct LewisIntegral
        {
            Real value = 0.0, cutoff = 0.0;
            Size evaluations = 0;
        };

        /*! The integral that Lewis's form on Re s = 1/2 takes off the forward to price a call on A, undiscounted:

            \f[
            \frac{\sqrt{K}}{\pi} \int_0^\infty
                \frac{\mathrm{Re}\left[\phi(u) e^{-iu \log K}\right]}{u^2 + 1/4} du,
            \f]

            with phi(u) the mean of A^(1/2 + iu), at a strike above 0. It is taken to relativeAccuracy times the larger
            of the forward and the strike, the search for its cut-off starting from the one given, and refused where
            that needs more than maxEvaluations evaluations.
        */
        LewisIntegral lewisIntegral(const std::function<std::complex<Real>(Real)>& phi,
                                    Real forward,
                                    Real strike,
                                    Real cutoff,
                                    Real relativeAccuracy,
                                    Size maxEvaluations);

        /*! Whether a moment of A bounds an option's time value by relativeAccuracy times the larger of the forward and
            the strike. logMoment(p) is the logarithm of the mean of A^p, or infinity where A has no such moment.
        */
        bool negligibleTimeValue(const std::function<Real(Real)>& logMoment,
                                 Real forward,
                                 Real strike,
                                 Real relativeAccuracy);
    }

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
        1/sigma remain, so rounding still grows as sigma falls.

        Each interval's log F is taken on its branch continued in tau
        from tau = 0, where F is 1, by counting F's crossings of its
        negative real axis, and without forming F where it would
        overflow (#392). The price comes from Lewis's form on
        Re s = 1/2,

        \f[
        C = F - \frac{\sqrt{K}}{\pi} \int_0^\infty
            \frac{\mathrm{Re}\left[\Phi(1/2 + iu) e^{-iu \log K}\right]}{u^2 + 1/4} du,
        \f]

        with F the average's forward and K the strike net of past
        fixings, and puts by parity, in place of Equations 23 and 24 on
        a fixed range. The cut-off is where the integrand's tail bound
        falls to relativeAccuracy / 100 of K. The range up to it is cut
        into panels [0, 1], [1, 2], [2, 4] and so on, each split into
        as many equal pieces as it has periods of the integrand's
        oscillation at the faster of its ends, and each piece is
        integrated by adaptive Gauss-Kronrod, to relativeAccuracy times
        the larger of F and K in all, though on the options measured
        the terms in 1/sigma take some prices further off than that,
        without an error, from a volatility of variance of 8e-8 down.
        Where the pieces need more than maxEvaluations evaluations, the
        price is refused: before any is integrated where 15 evaluations
        a piece already need more, and otherwise once refinements have
        spent them, which on the options measured happens only at a
        volatility of variance of 2e-8 or less, where the terms in
        1/sigma above dominate (#384). Where no fixing has passed and
        every fixing still to come falls on one date, F is that date's
        forward, taken exactly. Where the average is known, as where no
        fixing is to come after today or the variance starts at 0 and
        stays there, and at a strike at or below 0, the price is its
        discounted intrinsic value, with no integral taken. So it is
        where a moment of the average bounds the time value by
        relativeAccuracy times the larger of F and K: at strikes far
        from F for the average's deviation, where the integrand would
        turn thousands of times, as on most strikes once most of the
        fixings have passed. A schedule with no fixings, past or to
        come, is refused, as is a running product of past fixings that
        isn't finite.

        \ingroup asianengines

        \test
        - the correctness of the returned value is tested by reproducing
              results in Tables 1, 2 and 3 of the paper

        \todo handle seasoned options
    */
    class AnalyticDiscreteGeometricAveragePriceAsianHestonEngine : public DiscreteAveragingAsianOption::engine
    {
      public:
        //! relativeAccuracy 1e-10 and maxEvaluations 100,000
        explicit AnalyticDiscreteGeometricAveragePriceAsianHestonEngine(ext::shared_ptr<HestonProcess> process);
        /*! relativeAccuracy is relative to the larger of the average's forward and the strike, net of past fixings:
            the integral is taken to relativeAccuracy times that value, its cut-off where the integrand's tail bound
            falls to relativeAccuracy / 100 of the strike, and the price is refused where that needs more than
            maxEvaluations evaluations of the integrand.
        */
        AnalyticDiscreteGeometricAveragePriceAsianHestonEngine(ext::shared_ptr<HestonProcess> process,
                                                               Real relativeAccuracy,
                                                               Size maxEvaluations);
        /*! \deprecated The integral's cut-off is found from its integrand, so xiRightLimit is ignored. Use one of
                        the other constructors.
                        Deprecated after version 1.0.0.
        */
        [[deprecated("The cut-off is found from the integrand; use a constructor without xiRightLimit")]]
        AnalyticDiscreteGeometricAveragePriceAsianHestonEngine(ext::shared_ptr<HestonProcess> process,
                                                               Real xiRightLimit);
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

        // The integral's accuracy, relative to the larger of the forward and the strike, and its budget (#392)
        Real relativeAccuracy_;
        Size maxEvaluations_;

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

        // the logarithm of phiOnCarry()
        std::complex<Real> logPhiOnCarry(std::complex<Real> s,
                                         std::complex<Real> w,
                                         Time t,
                                         Time T,
                                         Size kStar,
                                         const std::vector<Time>& t_n,
                                         const std::vector<Time>& tauK,
                                         const Carry& carry) const;

        // log Phi(p) from today at a real p, with w = 0, or infinity where the average has no such moment (#397)
        Real logMoment(Real p,
                       Time T,
                       Size kStar,
                       const std::vector<Time>& t_n,
                       const std::vector<Time>& tauK,
                       const Carry& carry) const;

        // Equation (11)
        std::complex<Real> F(const std::complex<Real>& z1, const std::complex<Real>& z2, Time tau) const;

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
