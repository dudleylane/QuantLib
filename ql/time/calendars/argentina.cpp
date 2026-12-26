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

#include <ql/time/calendars/argentina.hpp>

namespace QuantLib
{

    Argentina::Argentina(Market)
    {
        // all calendar instances share the same implementation instance
        static ext::shared_ptr<Calendar::Impl> impl(new Argentina::MervalImpl);
        impl_ = impl;
    }

    bool Argentina::MervalImpl::isBusinessDay(const Date& date) const
    {
        Weekday w = date.weekday();
        Day d = date.dayOfMonth(), dd = date.dayOfYear();
        Month m = date.month();
        Year y = date.year();
        Day em = easterMonday(y);
        const bool third = w == Monday && d >= 15 && d <= 21; // the month's third Monday
        // Where a holiday on the given day of the month is kept if it moves: on the Monday before a Tuesday or a
        // Wednesday, and on the one after a Thursday or a Friday.
        const auto moved = [&](Day h) { return w == Monday && d >= h - 2 && d <= h + 4 && d != h + 1 && d != h + 2; };

        if (isWeekend(w)
            // New Year's Day
            || (d == 1 && m == January)
            // Carnival Monday and Tuesday
            || ((dd == em - 49 || dd == em - 48) && y >= 2011)
            // Day of Remembrance for Truth and Justice
            || (d == 24 && m == March && y >= 2006)
            // Holy Thursday
            || (dd == em - 4)
            // Good Friday
            || (dd == em - 3)
            // Malvinas Day; it moved until 2006, and in 2020
            || (d == 2 && m == April && (y == 2001 || (y >= 2007 && y != 2020))) ||
            (d == 1 && m == April && y == 2002) || (d == 31 && m == March && (y == 2003 || y == 2020)) ||
            (d == 5 && m == April && y == 2004)
            // Labour Day
            || (d == 1 && m == May)
            // May Revolution
            || (d == 25 && m == May)
            // Death of General Martín Miguel de Güemes, June 17th; kept there on a Friday, as June 20th is that Monday
            || ((moved(17) || (d == 17 && w == Friday)) && m == June && y >= 2016)
            // Death of General Manuel Belgrano
            || ((y >= 2011 ? d == 20 : third) && m == June)
            // Independence Day
            || (d == 9 && m == July)
            // Death of General José de San Martín, August 17th
            || ((y >= 2017 ? moved(17) : (y == 2011 ? d == 22 : third)) && m == August)
            // Day of Respect for Cultural Diversity, Columbus Day until 2010, October 12th
            || ((y >= 2017 ? moved(12) :
                 y >= 2011 ? (w == Monday && d >= 8 && d <= 14) :
                 y >= 2002 ? (w == Monday && d >= 10 && d <= 16) :
                 y == 2001 ? d == 8 :
                             moved(12)) &&
                m == October)
            // Bank Workers' Day
            || (d == 6 && m == November && ((y >= 2001 && y <= 2018) || y == 2023))
            // National Sovereignty Day, November 20th
            || ((y >= 2017 ? moved(20) :
                 y == 2015 ? d == 27 :
                             (y >= 2010 && w == Monday && d >= 22 && d <= 28)) &&
                m == November)
            // Immaculate Conception
            || (d == 8 && m == December)
            // Christmas Eve
            || (d == 24 && m == December && y < 2024 && y != 2009 && (y < 2002 || y > 2004))
            // Christmas
            || (d == 25 && m == December)
            // New Year's Eve
            || ((d == 31 || (d == 30 && w == Friday && y < 2022)) && m == December && (y < 2002 || y > 2004)))
            return false;

        // days for which no rule is given: holidays of one year, those added next to a weekend (without trading until
        // October 2025), and closures
        if ((y == 2006 && d == 29 && m == December) || (y == 2009 && d == 10 && m == July) ||
            (y == 2010 && ((d == 24 && m == May) || (d == 27 && m == October))) ||
            (y == 2011 && ((d == 25 && m == March) || (d == 9 && m == December))) ||
            (y == 2012 && ((d == 27 && m == February) || (d == 30 && m == April) || (d == 24 && m == September))) ||
            (y == 2013 && ((d == 31 && m == January) || (d == 20 && m == February) || (d == 1 && m == April) ||
                           (d == 21 && m == June))) ||
            (y == 2014 && ((d == 2 && m == May) || (d == 26 && m == December))) ||
            (y == 2015 && ((d == 23 && m == March) || (d == 7 && m == December))) ||
            (y == 2016 && ((d == 8 && m == July) || (d == 9 && m == December))) ||
            (y == 2018 && ((d == 30 && m == April) || (d == 30 && m == November))) ||
            (y == 2019 && ((d == 8 && m == July) || (d == 19 && m == August) || (d == 14 && m == October))) ||
            (y == 2020 && ((d == 23 && m == March) || (d == 10 && m == July) || (d == 7 && m == December))) ||
            (y == 2021 && ((d == 24 && m == May) || (d == 8 && m == October) || (d == 22 && m == November))) ||
            (y == 2022 && ((d == 18 && m == May) || (d == 2 && m == September) || (d == 7 && m == October) ||
                           (d == 21 && m == November) || (d == 9 && m == December))) ||
            (y == 2023 && ((d == 26 && m == May) || (d == 19 && m == June) || (d == 13 && m == October))) ||
            (y == 2024 && ((d == 1 && m == April) || (d == 21 && m == June) || (d == 11 && m == October))) ||
            (y == 2025 && ((d == 2 && m == May) || (d == 15 && m == August) || (d == 10 && m == October))) ||
            (y == 2026 && (d == 9 || d == 10) && m == November))
            return false;

        return true;
    }

}
