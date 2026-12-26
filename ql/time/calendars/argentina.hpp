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

/*! \file argentina.hpp
    \brief Argentinian calendars
*/

#ifndef quantlib_argentinian_calendar_hpp
#define quantlib_argentinian_calendar_hpp

#include <ql/time/calendar.hpp>

namespace QuantLib
{

    //! Argentinian calendars
    /*! Holidays for the Buenos Aires stock exchange (data from
        <https://www.byma.com.ar/mercado/calendario-bursatil>, the
        laws on holidays and, until 2026, the days it traded):
        <ul>
        <li>Saturdays</li>
        <li>Sundays</li>
        <li>New Year's Day, January 1st</li>
        <li>Carnival Monday and Tuesday (since 2011)</li>
        <li>Day of Remembrance for Truth and Justice, March 24th (since
            2006)</li>
        <li>Holy Thursday</li>
        <li>Good Friday</li>
        <li>Malvinas Day, April 2nd (since 2001; it moved until
            2006)</li>
        <li>Labour Day, May 1st</li>
        <li>May Revolution, May 25th</li>
        <li>Death of General Martín Miguel de Güemes, June 17th
            (since 2016; it moves, but not from a Friday)</li>
        <li>Death of General Manuel Belgrano, June 20th (third Monday
            of June until 2010)</li>
        <li>Independence Day, July 9th</li>
        <li>Death of General José de San Martín, August 17th (it moves;
            third Monday of August until 2016)</li>
        <li>Day of Respect for Cultural Diversity, October 12th (it
            moves; Columbus Day until 2010, second Monday of October
            from 2011 to 2016)</li>
        <li>Bank Workers' Day, November 6th (from 2001 to 2018, and
            in 2023)</li>
        <li>National Sovereignty Day, November 20th (it moves; fourth
            Monday of November from 2010 to 2016)</li>
        <li>Immaculate Conception, December 8th</li>
        <li>Christmas Eve, December 24th (until 2023)</li>
        <li>Christmas, December 25th</li>
        <li>New Year's Eve, December 31st</li>
        </ul>
        Those that move are kept on the Monday before if on a Tuesday or
        a Wednesday, and on the Monday after if on a Thursday or a
        Friday.  On a weekend the government may move them, or not.

        Holidays of a single year, such as those the government adds
        next to a weekend, are available for 2006-2026 only.

        \ingroup calendars
    */
    class Argentina : public Calendar
    {
      private:
        class MervalImpl final : public Calendar::WesternImpl
        {
          public:
            std::string name() const override { return "Buenos Aires stock exchange"; }
            bool isBusinessDay(const Date&) const override;
        };

      public:
        enum Market
        {
            Merval //!< Buenos Aires stock exchange calendar
        };
        Argentina(Market m = Merval);
    };

}


#endif
