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

#include <ql/pricingengines/riskfreeclock.hpp>
#include <ql/termstructures/volatility/equityfx/blackvoltermstructure.hpp>
#include <ql/termstructures/yieldtermstructure.hpp>
#include <cmath>

namespace QuantLib::detail
{

    namespace
    {

        // the span from `from` to `to`, in years of ts's own day counter
        Time ownTime(const TermStructure& ts, const Date& from, const Date& to)
        {
            return ts.dayCounter().yearFraction(from, to);
        }

    }

    Real perYearOf(Time s, Time t)
    {
        // Exactly 1 where the clocks agree, so that a rate or a volatility multiplied by it is the plain read's to the
        // bit; and where t is 0, where nothing is per year of it.
        return s == t || t == 0.0 ? 1.0 : s / t;
    }

    Volatility
    blackVolOnClock(const Handle<BlackVolTermStructure>& vol, const Date& from, const Date& to, Real strike, Time t)
    {
        Time s = ownTime(**vol, from, to);
        return vol->blackVol(s, strike) * std::sqrt(perYearOf(s, t));
    }

    Real blackVarianceOnClock(const Handle<BlackVolTermStructure>& vol, const Date& from, const Date& to, Real strike)
    {
        return vol->blackVariance(ownTime(**vol, from, to), strike);
    }

    Rate zeroRateOnClock(const Handle<YieldTermStructure>& curve, const Date& from, const Date& to, Time t)
    {
        Time s = ownTime(**curve, from, to);
        return curve->zeroRate(s, Continuous, NoFrequency) * perYearOf(s, t);
    }

    DiscountFactor discountOnClock(const Handle<YieldTermStructure>& curve, const Date& from, const Date& to)
    {
        return curve->discount(ownTime(**curve, from, to));
    }

}
