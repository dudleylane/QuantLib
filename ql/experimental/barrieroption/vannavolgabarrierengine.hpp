/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2013 Yue Tian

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

/*! \file vannavolgabarrierengine.hpp
    \brief Vanna/Volga barrier option engine
*/

#ifndef quantlib_vanna_volga_barrier_engine_hpp
#define quantlib_vanna_volga_barrier_engine_hpp

#include <ql/instruments/barrieroption.hpp>
#include <ql/processes/blackscholesprocess.hpp>
#include <ql/quotes/deltavolquote.hpp>

namespace QuantLib
{

    //! Vanna/Volga barrier option engine
    /*! The smile adjustment is timed to the exercise date, as the barrier option is: each curve
        discounts to that date, and the variance runs to it on Actual365Fixed, the day counter of
        the ATM volatility AnalyticBarrierEngine prices the barrier option at.  The quotes are taken
        as the smile to that date, and their maturity isn't read, though the three must carry the
        same one.  \p bsPriceWithSmile, taken where \p adaptVanDelta is true, is the vanilla on that
        smile to the exercise date.  An option on its exercise date, priced only where the
        reference date's events are included, is refused.  AnalyticBarrierEngine takes the
        volatility and the foreign curve per year of the domestic curve's day counter (#469), so
        the barrier option depends on the curves through their discount factors only.

        The smile adjustment is weighted by the probability of no touch at the ATM volatility, and
        covers the option only.  A rebate, of either sign, is valued at the ATM volatility, to the
        exercise date, and paid at the touch for a knock-out and at expiry if the barrier isn't
        touched for a knock-in, as AnalyticBarrierEngine values it.  The additional result
        "RebatePrice" is its part of the value.  Where the spot is already at or beyond the
        barrier, a knock-out is worth 0 and a knock-in the vanilla, with no rebate.

        The volatility at the strike comes from VannaVolgaInterpolation, whose documentation says
        where the method holds.

        \ingroup barrierengines
    */
    class VannaVolgaBarrierEngine : public BarrierOption::engine
    {
      public:
        // Constructor
        VannaVolgaBarrierEngine(Handle<DeltaVolQuote> atmVol,
                                Handle<DeltaVolQuote> vol25Put,
                                Handle<DeltaVolQuote> vol25Call,
                                Handle<Quote> spotFX,
                                Handle<YieldTermStructure> domesticTS,
                                Handle<YieldTermStructure> foreignTS,
                                bool adaptVanDelta = false,
                                Real bsPriceWithSmile = 0.0);

        void calculate() const override;

      private:
        const Handle<DeltaVolQuote> atmVol_;
        const Handle<DeltaVolQuote> vol25Put_;
        const Handle<DeltaVolQuote> vol25Call_;
        const Handle<Quote> spotFX_;
        const Handle<YieldTermStructure> domesticTS_;
        const Handle<YieldTermStructure> foreignTS_;
        const bool adaptVanDelta_;
        const Real bsPriceWithSmile_;
    };


}

#endif
