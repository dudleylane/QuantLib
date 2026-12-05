/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2026 dudleylane

 This file is new in the dudleylane fork of QuantLib and is licensed
 under the GNU Affero General Public License v3.0 or later (AGPL-3.0+).
 See the LICENSE file in the repository root for the full license text.

 Unlike upstream QuantLib files (which remain under BSD-3-Clause — see
 LICENSE.TXT), this file and any derivative works of it are subject to
 the copyleft and network-use clauses of AGPL-3.0.

 This program is distributed in the hope that it will be useful, but WITHOUT
 ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 FOR A PARTICULAR PURPOSE.  See the license for more details.
*/

/*! \file riskfreeclock.hpp
    \brief A dividend curve or a volatility read on the clock of a Black-Scholes engine's times

    An engine on a GeneralizedBlackScholesProcess times a date d as process->time(d): the year fraction of the
    risk-free curve's day counter from its reference date to d.  A dividend curve or a volatility on another day counter
    counts the same span as another number of years.  Read at the engine's time, it is read at another date; and a rate
    or a volatility it returns is per year of its own day counter, which the engine's formulas then take together with
    the engine's time.  These functions read such a structure at the time its own day counter gives the span from the
    risk-free curve's reference date to d, and give what they return per year of the engine's time of d.  Where the two
    day counters agree, that time is the engine's own to the bit, and each function returns what the plain read does.

    They convert between day counters only.  A structure whose reference date isn't the risk-free curve's is read as
    the engine read it before: at the time of the span from the risk-free curve's reference date, on its own clock.
*/

#ifndef quantlib_risk_free_clock_hpp
#define quantlib_risk_free_clock_hpp

#include <ql/handle.hpp>
#include <ql/types.hpp>

namespace QuantLib
{

    class BlackVolTermStructure;
    class Date;
    class YieldTermStructure;

    namespace detail
    {

        /*! \p s / \p t: the factor that takes a rate or a variance per year of a day counter that counts a span as
            \p s years to one per year of a day counter that counts it as \p t.  Exactly 1 where \p s equals \p t,
            and where \p t is 0.
        */
        Real perYearOf(Time s, Time t);

        /*! The Black volatility of \p vol for \p strike at the time its own day counter gives [\p from, \p to], per
            year of the engine's time \p t of the same span: squared and multiplied by \p t, it is the variance there.
        */
        Volatility blackVolOnClock(
            const Handle<BlackVolTermStructure>& vol, const Date& from, const Date& to, Real strike, Time t);

        //! the Black variance of \p vol for \p strike at the time its own day counter gives [\p from, \p to]
        Real
        blackVarianceOnClock(const Handle<BlackVolTermStructure>& vol, const Date& from, const Date& to, Real strike);

        /*! The continuous zero rate of \p curve at the time its own day counter gives [\p from, \p to], per year of the
            engine's time \p t of the same span: multiplied by \p t, it is minus the logarithm of the discount there.
        */
        Rate zeroRateOnClock(const Handle<YieldTermStructure>& curve, const Date& from, const Date& to, Time t);

        //! the discount of \p curve at the time its own day counter gives [\p from, \p to]
        DiscountFactor discountOnClock(const Handle<YieldTermStructure>& curve, const Date& from, const Date& to);

    }

}

#endif
