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
#include <utility>

namespace QuantLib
{

    //! Base class for FFT pricing engines for European vanilla options
    /*! \ingroup vanillaengines

        The FFT engine calculates the values of all options with the same expiry at the same time.
        For that reason it is very inefficient to price options individually.  When using this engine
        you should collect all the options you wish to price in a list and call
        the engine's precalculate method before calling the NPV method of the option.

        Each expiry's log strikes are taken on a grid of a power of 2 points, as far apart as the spacing
        given, centred on the expiry's strikes and at least 16 wide, and the transform integrates with the
        trapezoid rule rather than Carr and Madan's Simpson weights (#577). Strikes must be positive and
        finite, and strikes between the grid's points take the linear interpolation between them.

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
