/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
Copyright (C) 2010 Adrian O' Neill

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

/*! \file fftengine.hpp
    \brief base class for FFT option pricing engines
*/

#ifndef quantlib_fft_engine_hpp
#define quantlib_fft_engine_hpp

#include <ql/instruments/vanillaoption.hpp>
#include <ql/stochasticprocess.hpp>
#include <complex>
#include <functional>
#include <utility>

namespace QuantLib
{

    //! Base class for FFT pricing engines for European vanilla options
    /*! \ingroup vanillaengines

        The engine calculates the values of all options with the same expiry at the same time, from the same
        points of the transform. For that reason it is very inefficient to price options individually.  When
        using this engine you should collect all the options you wish to price in a list and call
        the engine's precalculate method before calling the NPV method of the option.

        Each expiry has a grid of log strikes, a power of 2 points, n, as far apart as the spacing given,
        centred on the expiry's strikes and at least 16 wide. Its width w is the period of the trapezoid rule
        over the transform's n points, 2 pi / w apart, which integrates rather than Carr and Madan's Simpson
        weights (#577). Strikes must be positive and finite.

        Despite its name, the engine no longer takes an FFT (#607). The rule's sum is a function of the log
        strike, which the FFT gave at the grid's points, and the engine read it between them by linear
        interpolation. A few days out the call's curvature is large near the money, and under variance gamma,
        where t/nu < 1/2, infinite at a strike near the forward: a day out, at the default spacing then, 0.001,
        the interpolation was 0.064 % of an at-the-money Black-Scholes call's value off, and up to 8.3 % of a
        variance-gamma call's. The engine now takes the sum at each strike, with half weights at both ends, plus
        what the transform adds past its last point, U = (n - 1) 2 pi / w, about 2 pi over the spacing
        (transformTail()): the integral from U, and the end terms by which the rule's points from U on add up to
        more than it (endTerms()). Until #607 the sum stopped at U. Where t/nu is small variance gamma's
        transform falls only as a power, and a few days out the prices missed what lies past U by up to 3.9e-5
        of the spot at that spacing; Black and Scholes' falls as a Gaussian, and where the log-price's standard
        deviation was small the prices missed it too, by up to 1.1e-5 of the spot at 1.6e-4 and 1.8e-8 at
        5.2e-4.

        The spacing so sets only the number of the transform's points, n, and the cost: each strike takes a sum
        over them and an integral along a ray, where the FFT took of the order of n log2 n operations for the
        expiry. FFTVanillaEngine's and FFTVarianceGammaEngine's default spacing is 0.01, from 0.001 before #607;
        on the expiries measured there, with a hundred strikes each the engine took about a quarter fewer
        instructions than before, and with a thousand about 4.5 times as many. At spacings from 0.001 to 0.2
        every price measured was as near its value as the width allows (below); at 0.5, within 3.4e-9 of the
        spot, and at 1, where U is about 6 and the transform isn't locally exponential there, within 2.4e-8.

        The rule's error at a strike is what the damped calls struck a whole number of grid widths w above
        and below it add (#601). Below, they come to at most about e^(-alpha w) times the discounted forward,
        alpha the damping. Above, a call struck at K is worth at most c_p D E[S^p] K^(1-p), D the discount
        factor and c_p = (p-1)^(p-1) / p^p, at any order p above 1 and below the critical moment (see
        criticalMoment()), and the engine takes the order that makes that least. The damping is 1.25, as it
        was before #601, where that order is above 2.25 and the calls above add at most 2e-9 of the discounted
        forward on the strikes' own grid. Otherwise it is ln(1 + 5e8) / w, the least that limits the calls
        below to 2e-9, on the first of the strikes' grid and its doublings where it is below that order less 1
        and the calls above add no more. An expiry that would take more than 2^20 points, or more than its
        strikes' own grid where that is larger, is refused; a wider spacing reaches further on as many points.

        References:
        Carr, P. and D. B. Madan (1998),
        "Option Valuation using the fast Fourier transform,"
        Journal of Computational Finance, 2, 61-73.
    */

    class FFTEngine : public VanillaOption::engine
    {
      public:
        FFTEngine(ext::shared_ptr<StochasticProcess1D> process, Real logStrikeSpacing);
        void calculate() const override;
        void update() override;

        void precalculate(const std::vector<ext::shared_ptr<Instrument>>& optionList);
        virtual std::unique_ptr<FFTEngine> clone() const = 0;

      protected:
        virtual void precalculateExpiry(Date d) = 0;
        virtual std::complex<Real> complexFourierTransform(std::complex<Real> u) const = 0;
        virtual Real discountFactor(Date d) const = 0;
        virtual Real dividendYield(Date d) const = 0;
        /*! The supremum of the orders p at which the underlying's moment E[S^p] is finite at the expiry last
            passed to precalculateExpiry(). Every order is, by default; an engine whose model's moments become
            infinite must say where, since the grid and the damping are chosen from them (#601).
        */
        virtual Real criticalMoment() const;
        /*! What the transform adds, at the expiry last passed to precalculateExpiry(), past the last of the
            trapezoid rule's points, \p lastPoint = U, to the call at log strike \p logStrike damped by
            e^(alpha k): the real part of the integral from U to infinity of e^(-ivk) psi(v), psi the damped
            call's transform D phi(v - (alpha + 1) i) / ((alpha + iv) (alpha + 1 + iv)), plus endTerms() at U,
            the rule's points being \p spacing apart. 0 by default: an engine whose transform isn't negligible
            past U must give it, or its prices miss what lies there (#607). integrateTail() takes it along a
            ray from U, where e^(-ivk) psi(v) decays.
        */
        virtual Real transformTail(Real logStrike, Real alpha, Real lastPoint, Real spacing) const;
        /*! By how much the trapezoid rule's points from U on, \p spacing = h apart, add up to more than the
            integral from U of an f that is locally exponential at U: f(U) (h / 2) (1 / x - coth x), x = h f'(U)
            / (2 f(U)), given f(U) and its logarithmic derivative f'(U) / f(U). Its first term is Euler and
            Maclaurin's -(h^2 / 12) f'(U). Taken alone, it left calls struck far from the forward up to 7.2e-8
            of the spot off at a spacing of 0.01 and 3.3e-6 at 0.1, where f oscillates fast (#607).
        */
        static std::complex<Real>
        endTerms(std::complex<Real> valueAtU, std::complex<Real> logDerivativeAtU, Real spacing);
        /*! The real part of the integral of f from U to infinity, taken along the ray U + s d, s from 0, by
            exp-sinh at a relative tolerance of 1e-10, plus endTerms() at U: 0 where f(U) is 0. \p alongRay gives
            f(U + s d) for s >= 0. f must be analytic between the ray and the real axis, decay there as Jordan's
            lemma asks, and not grow along the ray.
        */
        static Real integrateTail(const std::function<std::complex<Real>(Real)>& alongRay,
                                  std::complex<Real> logDerivativeAtU,
                                  std::complex<Real> direction,
                                  Real spacing);
        void calculateUncached(const ext::shared_ptr<StrikedTypePayoff>& payoff,
                               const ext::shared_ptr<Exercise>& exercise) const;

        ext::shared_ptr<StochasticProcess1D> process_;
        Real lambda_; // Log strike spacing

      private:
        // the damping and the binary logarithm of the grid's number of points for the expiry last passed to
        // precalculateExpiry(), from its lowest log strike and its strikes' own number of points (#601)
        std::pair<Real, Size> dampingAndGridSize(Real minLogStrike, Size log2_n) const;

        typedef std::map<ext::shared_ptr<StrikedTypePayoff>, Real> PayoffResultMap;
        typedef std::map<Date, PayoffResultMap> ResultMap;
        ResultMap resultMap_;
    };

}


#endif
