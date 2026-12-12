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
    risk-free curve's day counter from its reference date to d.  A dividend curve or a volatility counts its own time
    from its own reference date, on its own day counter; and a rate or a volatility it returns is per year of its own
    day counter, which the engine's formulas then take together with the engine's time.  These functions read such a
    structure by date, as AnalyticEuropeanEngine does: from its own reference date to the date, with none of it before
    its reference date (#518).  They give a rate or a volatility per year of the engine's time of the date.  Where the
    structure's reference date and day counter are the risk-free curve's, its time is the engine's to the bit, and
    each function returns what the plain read does.

    So a structure that starts after the risk-free curve has no rate and no variance until its reference date; and
    one that starts before it has run some of them before the risk-free curve's reference date.  An engine that times
    the option from there, and takes a rate or a volatility per year of its time, spreads those over the span (#518);
    one that times it from clockStart(), the earliest of the three reference dates, counts them where they run, with
    no risk-free rate before the risk-free curve's reference date (#557).
*/

#ifndef quantlib_risk_free_clock_hpp
#define quantlib_risk_free_clock_hpp

#include <ql/handle.hpp>
#include <ql/types.hpp>

namespace QuantLib
{

    class BlackVolTermStructure;
    class Date;
    class GeneralizedBlackScholesProcess;
    class TermStructure;
    class YieldTermStructure;

    namespace detail
    {

        /*! \p s / \p t: the factor that takes a rate or a variance per year of a day counter that counts a span as
            \p s years to one per year of a day counter that counts it as \p t.  Exactly 1 where \p s equals \p t,
            and where \p t is 0.
        */
        Real perYearOf(Time s, Time t);

        /*! The year fraction the day counter of \p ts gives from its reference date to \p d: its own time of \p d,
            0 for a date on or before its reference date, before which none of it has run (#518).
        */
        Time ownTime(const TermStructure& ts, const Date& d);

        /*! Its own time of the span from \p from to \p d, for an engine that times an option from \p from:
            ownTime(ts, d) where \p from is on or before its reference date, and the year fraction its day counter
            gives from \p from to \p d otherwise.
        */
        Time ownTime(const TermStructure& ts, const Date& from, const Date& d);

        /*! The Black volatility of \p vol for \p strike from its reference date to \p d, per year of the engine's
            time \p t of the date: squared and multiplied by \p t, it is the variance to \p d.  0 for a date before
            its reference date.
        */
        Volatility blackVolOnClock(const Handle<BlackVolTermStructure>& vol, const Date& d, Real strike, Time t);

        //! the Black variance of \p vol for \p strike from its reference date to \p d, 0 for a date before it
        Real blackVarianceOnClock(const Handle<BlackVolTermStructure>& vol, const Date& d, Real strike);

        /*! The continuous zero rate of \p curve from its reference date to \p d, per year of the engine's time \p t
            of the date: multiplied by \p t, it is minus the logarithm of the discount to \p d.  0 for a date before
            its reference date.
        */
        Rate zeroRateOnClock(const Handle<YieldTermStructure>& curve, const Date& d, Time t);

        //! the discount of \p curve from its reference date to \p d, 1 for a date before it
        DiscountFactor discountOnClock(const Handle<YieldTermStructure>& curve, const Date& d);

        /*! The date an engine on \p process times an option from: the earliest of the risk-free curve's, the dividend
            curve's and the volatility's reference dates, before which none of them has run.  The risk-free curve's
            reference date where no structure starts before it (#557).
        */
        Date clockStart(const GeneralizedBlackScholesProcess& process);

        /*! The engine's time of \p d: the year fraction of the risk-free curve's day counter from clockStart() to
            \p d.  process.time(d), to the bit, where no structure starts before the risk-free curve (#557).  A date
            before clockStart(), before every structure starts, is refused.
        */
        Time clockTime(const GeneralizedBlackScholesProcess& process, const Date& d);

        /*! The risk-free curve's discount to \p d, as discountOnClock() reads it: 1 for a date before its reference
            date.  A date before clockStart(), before every structure starts, is refused, as clockTime() refuses it
            (#557).
        */
        DiscountFactor riskFreeDiscountOnClock(const GeneralizedBlackScholesProcess& process, const Date& d);

    }

}

#endif
