/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2005 StatPro Italia srl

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

/*! \file greeks.hpp
    \brief default greek calculations
*/

#ifndef quantlib_greeks_hpp
#define quantlib_greeks_hpp

#include <ql/processes/blackscholesprocess.hpp>

namespace QuantLib
{

    /*! Default theta calculation for Black-Scholes options: Black and Scholes' equation at time 0,
        r V - (r - q) S Delta - sigma^2 S^2 Gamma / 2, with r and q the risk-free and dividend curves' zero rates at
        time 0 and sigma the local volatility there, each per year of its own structure's day counter.  Where those
        count days otherwise, its terms are per different years; the overload taking the expiry takes them all per
        year of the volatility's day counter (#524).
    */
    Real blackScholesTheta(const ext::shared_ptr<GeneralizedBlackScholesProcess>&, Real value, Real delta, Real gamma);

    /*! Theta per year of the Black volatility's day counter, as AnalyticEuropeanEngine's is: Black and Scholes'
        equation at time 0 as above, with the risk-free rate, the dividend yield and the local variance each taken from
        per year of its own structure's day counter to per year of the volatility's over the span from
        detail::clockStart(), the earliest of the structures' reference dates, to \p expiry (#524).  That is exact
        where the day counters are proportional, as Actual360 and Actual365Fixed are, and an average over the span
        otherwise.  Each is read at clockStart(), as 0 where its structure starts after it (#518), so where the
        risk-free curve starts after the others no risk-free rate runs there (#623).  Where every structure starts on
        the same date and the day counters count days alike, it is the overload above's theta to the bit.
    */
    Real blackScholesTheta(
        const ext::shared_ptr<GeneralizedBlackScholesProcess>&, Real value, Real delta, Real gamma, const Date& expiry);

    //! default theta-per-day calculation
    Real defaultThetaPerDay(Real theta);

}


#endif
