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

#include <ql/errors.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <ql/processes/blackscholesprocess.hpp>
#include <ql/termstructures/volatility/equityfx/blackvoltermstructure.hpp>
#include <ql/termstructures/yieldtermstructure.hpp>
#include <algorithm>
#include <cmath>

namespace QuantLib::detail
{

    Time ownTime(const TermStructure& ts, const Date& d)
    {
        const Date& reference = ts.referenceDate();
        return d > reference ? ts.dayCounter().yearFraction(reference, d) : 0.0;
    }

    Time ownTime(const TermStructure& ts, const Date& from, const Date& d)
    {
        return from > ts.referenceDate() ? ts.dayCounter().yearFraction(from, d) : ownTime(ts, d);
    }

    Real perYearOf(Time s, Time t)
    {
        // Exactly 1 where the clocks agree, so that a rate or a volatility multiplied by it is the plain read's to the
        // bit; and where t is 0, where nothing is per year of it.
        return s == t || t == 0.0 ? 1.0 : s / t;
    }

    // Each read below is the structure's from its reference date to d, as the plain read by date is, where d is on or
    // after it; none of it has run before (#518).

    Volatility blackVolOnClock(const Handle<BlackVolTermStructure>& vol, const Date& d, Real strike, Time t)
    {
        if (d < vol->referenceDate())
            return 0.0;
        const Time s = ownTime(**vol, d);
        return vol->blackVol(s, strike) * std::sqrt(perYearOf(s, t));
    }

    Real blackVarianceOnClock(const Handle<BlackVolTermStructure>& vol, const Date& d, Real strike)
    {
        if (d < vol->referenceDate())
            return 0.0;
        return vol->blackVariance(ownTime(**vol, d), strike);
    }

    Rate zeroRateOnClock(const Handle<YieldTermStructure>& curve, const Date& d, Time t)
    {
        if (d < curve->referenceDate())
            return 0.0;
        const Time s = ownTime(**curve, d);
        return curve->zeroRate(s, Continuous, NoFrequency) * perYearOf(s, t);
    }

    DiscountFactor discountOnClock(const Handle<YieldTermStructure>& curve, const Date& d)
    {
        if (d < curve->referenceDate())
            return 1.0;
        return curve->discount(ownTime(**curve, d));
    }

    Date clockStart(const GeneralizedBlackScholesProcess& process)
    {
        return std::min({process.riskFreeRate()->referenceDate(), process.dividendYield()->referenceDate(),
                         process.blackVolatility()->referenceDate()});
    }

    namespace
    {
        // Before every structure starts the helpers read nothing, which would price there silently: refused, as the
        // risk-free curve refuses a date before its reference date when an engine reads it by date.
        Date clockStartOnOrBefore(const GeneralizedBlackScholesProcess& process, const Date& d)
        {
            const Date start = clockStart(process);
            QL_REQUIRE(d >= start, "date (" << d << ") before the structures' reference dates (" << start << ")");
            return start;
        }
    }

    Time clockTime(const GeneralizedBlackScholesProcess& process, const Date& d)
    {
        // as process.time(d) computes it, from the clock's start
        return process.riskFreeRate()->dayCounter().yearFraction(clockStartOnOrBefore(process, d), d);
    }

    DiscountFactor riskFreeDiscountOnClock(const GeneralizedBlackScholesProcess& process, const Date& d)
    {
        clockStartOnOrBefore(process, d);
        return discountOnClock(process.riskFreeRate(), d);
    }

}
