/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2004 FIMAT Group
 Copyright (C) 2005, 2006, 2007, 2008, 2009, 2010, 2011 StatPro Italia srl
 Copyright (C) 2023 Skandinaviska Enskilda Banken AB (publ)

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

#include <ql/time/calendars/taiwan.hpp>
#include <set>

namespace QuantLib
{

    Taiwan::Taiwan(Market)
    {
        // all calendar instances share the same implementation instance
        static ext::shared_ptr<Calendar::Impl> impl(new Taiwan::TsecImpl);
        impl_ = impl;
    }

    bool Taiwan::TsecImpl::isWeekend(Weekday w) const
    {
        return w == Saturday || w == Sunday;
    }

    bool Taiwan::TsecImpl::isBusinessDay(const Date& date) const
    {
        Weekday w = date.weekday();
        Day d = date.dayOfMonth();
        Month m = date.month();
        Year y = date.year();

        if (w == Saturday && y >= 2006 && y <= 2018)
        {
            // Saturdays on which the exchange traded, for a day of a week given off beside a holiday
            static const std::set<Date> tradingSaturdays = {
                Date(14, October, 2006),  Date(3, March, 2007),      Date(14, April, 2007),
                Date(23, June, 2007),     Date(29, September, 2007), Date(10, January, 2009),
                Date(17, January, 2009),  Date(6, June, 2009),       Date(6, February, 2010),
                Date(4, February, 2012),  Date(3, March, 2012),      Date(22, December, 2012),
                Date(23, February, 2013), Date(14, September, 2013), Date(27, December, 2014),
                Date(30, January, 2016),  Date(4, June, 2016),       Date(10, September, 2016),
                Date(18, February, 2017), Date(3, June, 2017),       Date(30, September, 2017),
                Date(31, March, 2018),    Date(22, December, 2018)};
            return tradingSaturdays.find(date) != tradingSaturdays.end();
        }

        // Before the Lunar New Year the exchange settles for two days without trading: both are holidays here.

        if (isWeekend(w)
            // New Year's Day (possibly moved to Friday or Monday since 2015)
            || ((d == 1 || (d == 2 && w == Monday && y >= 2015)) && m == January) ||
            (d == 31 && w == Friday && m == December && y >= 2015)
            // Peace Memorial Day (possibly moved to Friday or Monday since 2015)
            || ((d == 28 || (d == 27 && w == Friday && y >= 2015) || (d == 29 && w == Monday && y >= 2015)) &&
                m == February) ||
            (d == 1 && w == Monday && m == March && !Date::isLeap(y) && y >= 2015)
            // Labor Day (possibly moved to Friday or Monday since 2015)
            || ((d == 1 || (d == 2 && w == Monday && y >= 2015)) && m == May) ||
            (d == 30 && w == Friday && m == April && y >= 2015)
            // Teachers' Day (since 2025, possibly moved to Friday or Monday)
            || ((d == 28 || (d == 27 && w == Friday) || (d == 29 && w == Monday)) && m == September && y >= 2025)
            // Double Tenth (possibly moved to Friday or Monday since 2015)
            ||
            ((d == 10 || (d == 9 && w == Friday && y >= 2015) || (d == 11 && w == Monday && y >= 2015)) && m == October)
            // Taiwan Retrocession Day (since 2025, possibly moved to Friday or Monday)
            || ((d == 25 || (d == 24 && w == Friday) || (d == 26 && w == Monday)) && m == October && y >= 2025)
            // Constitution Day (since 2025, possibly moved to Friday or Monday)
            || ((d == 25 || (d == 24 && w == Friday) || (d == 26 && w == Monday)) && m == December && y >= 2025))
            return false;

        if (y == 2002)
        {
            // Dragon Boat Festival and Moon Festival fall on Saturday
            if ( // Chinese Lunar New Year
                (d >= 7 && d <= 17 && m == February)
                // Tomb Sweeping Day
                || (d == 5 && m == April)
                // no trade, for a typhoon
                || (d == 6 && m == September))
                return false;
        }

        if (y == 2003)
        {
            // Tomb Sweeping Day falls on Saturday
            if ( // Chinese Lunar New Year
                ((d >= 29 && m == January) || (d <= 5 && m == February))
                // Dragon Boat Festival
                || (d == 4 && m == June)
                // Moon Festival
                || (d == 11 && m == September))
                return false;
        }

        if (y == 2004)
        {
            // Tomb Sweeping Day falls on Sunday
            if ( // Chinese Lunar New Year
                (d >= 19 && d <= 26 && m == January)
                // Dragon Boat Festival
                || (d == 22 && m == June)
                // Moon Festival
                || (d == 28 && m == September)
                // no trade, for typhoons
                || ((d == 24 || d == 25) && m == August) || (d == 25 && m == October))
                return false;
        }

        if (y == 2005)
        {
            // Dragon Boat and Moon Festival fall on Saturday or Sunday
            if ( // Chinese Lunar New Year
                (d >= 4 && d <= 13 && m == February)
                // Tomb Sweeping Day
                || (d == 5 && m == April)
                // make up for Labor Day, not seen in other years
                || (d == 2 && m == May)
                // no trade, for typhoons
                || (d == 18 && m == July) || (d == 5 && m == August) || (d == 1 && m == September))
                return false;
        }

        if (y == 2006)
        {
            // Dragon Boat and Moon Festival fall on Saturday or Sunday
            if ( // Chinese Lunar New Year
                ((d >= 26 && m == January) || (d <= 2 && m == February))
                // Tomb Sweeping Day
                || (d == 5 && m == April)
                // Dragon Boat Festival
                || (d == 31 && m == May)
                // Moon Festival
                || (d == 6 && m == October)
                // adjusted holiday
                || (d == 9 && m == October))
                return false;
        }

        if (y == 2007)
        {
            if ( // Chinese Lunar New Year
                (d >= 15 && d <= 25 && m == February)
                // Tomb Sweeping Day
                || (d == 5 && m == April)
                // adjusted holidays
                || (d == 6 && m == April) ||
                (d == 18 && m == June)
                // Dragon Boat Festival
                || (d == 19 && m == June)
                // adjusted holiday
                || (d == 24 && m == September)
                // Moon Festival
                || (d == 25 && m == September)
                // no trade, for a typhoon
                || (d == 18 && m == September))
                return false;
        }

        if (y == 2008)
        {
            if ( // Chinese Lunar New Year
                (d >= 4 && d <= 11 && m == February)
                // Tomb Sweeping Day
                || (d == 4 && m == April)
                // no trade, for typhoons
                || (d == 28 && m == July) || (d == 29 && m == September))
                return false;
        }

        if (y == 2009)
        {
            if ( // Public holiday
                (d == 2 && m == January)
                // Chinese Lunar New Year
                || (d >= 22 && m == January)
                // Tomb Sweeping Day
                || (d == 4 && m == April)
                // Dragon Boat Festival
                || ((d == 28 || d == 29) && m == May)
                // Moon Festival
                || (d == 3 && m == October)
                // no trade, for a typhoon
                || (d == 7 && m == August))
                return false;
        }

        if (y == 2010)
        {
            if ( // Chinese Lunar New Year
                (d >= 11 && d <= 19 && m == February)
                // Tomb Sweeping Day
                || (d == 5 && m == April)
                // Dragon Boat Festival
                || (d == 16 && m == June)
                // Moon Festival
                || (d == 22 && m == September))
                return false;
        }

        if (y == 2011)
        {
            if ( // Spring Festival
                ((d == 31 && m == January) || (d <= 7 && m == February))
                // Children's Day
                || (d == 4 && m == April)
                // Tomb Sweeping Day
                || (d == 5 && m == April)
                // Labour Day
                || (d == 2 && m == May)
                // Dragon Boat Festival
                || (d == 6 && m == June)
                // Mid-Autumn Festival
                || (d == 12 && m == September))
                return false;
        }

        if (y == 2012)
        {
            if ( // Spring Festival
                (d >= 19 && d <= 27 && m == January)
                // Peace Memorial Day
                || (d == 27 && m == February)
                // Children's Day
                // Tomb Sweeping Day
                || (d == 4 && m == April)
                // Labour Day
                || (d == 1 && m == May)
                // Dragon Boat Festival
                || (d == 23 && m == June)
                // Mid-Autumn Festival
                || (d == 30 && m == September)
                // Memorial Day:
                // Founding of the Republic of China
                || (d == 31 && m == December)
                // no trade, for a typhoon
                || (d == 2 && m == August))
                return false;
        }

        if (y == 2013)
        {
            if ( // Spring Festival
                (d >= 7 && d <= 15 && m == February)
                // Children's Day
                || (d == 4 && m == April)
                // Tomb Sweeping Day
                || (d == 5 && m == April)
                // Labour Day
                || (d == 1 && m == May)
                // Dragon Boat Festival
                || (d == 12 && m == June)
                // Mid-Autumn Festival
                || (d >= 19 && d <= 20 && m == September)
                // no trade, for a typhoon
                || (d == 21 && m == August))
                return false;
        }

        if (y == 2014)
        {
            if ( // Lunar New Year
                (d >= 28 && d <= 30 && m == January)
                // Spring Festival
                || ((d == 31 && m == January) || (d <= 4 && m == February))
                // Children's Day
                || (d == 4 && m == April)
                // Tomb Sweeping Day
                || (d == 5 && m == April)
                // Dragon Boat Festival
                || (d == 2 && m == June)
                // Mid-Autumn Festival
                || (d == 8 && m == September)
                // no trade, for a typhoon
                || (d == 23 && m == July))
                return false;
        }

        if (y == 2015)
        {
            if ( // adjusted holidays
                (d == 2 && m == January)
                // Lunar New Year
                || (d >= 16 && d <= 23 && m == February)
                // adjusted holidays
                || (d == 3 && m == April)
                // adjusted holidays
                || (d == 6 && m == April)
                // adjusted holidays
                || (d == 19 && m == June)
                // adjusted holidays
                || (d == 28 && m == September)
                // no trade, for typhoons
                || (d == 10 && m == July) || (d == 29 && m == September))
                return false;
        }

        if (y == 2016)
        {
            if ( // Lunar New Year
                (d >= 4 && d <= 12 && m == February)
                // Children's Day
                || (d == 4 && m == April)
                // adjusted holidays
                || (d == 5 && m == April)
                // Dragon Boat Festival
                || (d == 9 && m == June)
                // adjusted holidays
                || (d == 10 && m == June)
                // Mid-Autumn Festival
                || (d == 15 && m == September)
                // adjusted holidays
                || (d == 16 && m == September)
                // no trade, for typhoons
                || (d == 8 && m == July) || ((d == 27 || d == 28) && m == September))
                return false;
        }

        if (y == 2017)
        {
            if ( // Lunar New Year
                ((d >= 25 && m == January) || (d == 1 && m == February))
                // adjusted holidays
                || (d == 27 && m == February)
                // adjusted holidays
                || (d == 3 && m == April)
                // Children's Day
                || (d == 4 && m == April)
                // adjusted holidays
                || (d == 29 && m == May)
                // Dragon Boat Festival
                || (d == 30 && m == May)
                // Mid-Autumn Festival
                || (d == 4 && m == October)
                // adjusted holidays
                || (d == 9 && m == October))
                return false;
        }

        if (y == 2018)
        {
            if ( // Lunar New Year
                (d >= 13 && d <= 20 && m == February)
                // Children's Day
                || (d == 4 && m == April)
                // Tomb Sweeping Day
                || (d == 5 && m == April)
                // adjusted holidays
                || (d == 6 && m == April)
                // Dragon Boat Festival
                || (d == 18 && m == June)
                // Mid-Autumn Festival
                || (d == 24 && m == September)
                // adjusted holidays
                || (d == 31 && m == December))
                return false;
        }

        if (y == 2019)
        {
            if ( // Lunar New Year
                ((d == 31 && m == January) || (d <= 8 && m == February))
                // adjusted holidays
                || (d == 1 && m == March)
                // Children's Day
                || (d == 4 && m == April)
                // Tomb Sweeping Day
                || (d == 5 && m == April)
                // Dragon Boat Festival
                || (d == 7 && m == June)
                // Mid-Autumn Festival
                || (d == 13 && m == September)
                // adjusted holidays
                || (d == 11 && m == October)
                // no trade, for typhoons
                || (d == 9 && m == August) || (d == 30 && m == September))
                return false;
        }

        if (y == 2020)
        {
            if ( // adjusted holiday
                (d >= 21 && d <= 23 && m == January)
                // Lunar New Year
                || (d >= 24 && d <= 29 && m == January)
                // adjusted holiday
                || (d == 2 && m == April)
                // adjusted holiday
                || (d == 3 && m == April)
                // Dragon Boat Festival
                || (d == 25 && m == June)
                // adjusted holiday
                || (d == 26 && m == June)
                // Mid-Autumn Festival
                || (d == 1 && m == October)
                // adjusted holiday
                || (d == 2 && m == October))
                return false;
        }

        if (y == 2021)
        {
            // Tomb Sweeping Day falls on Sunday
            if ( // adjusted holiday
                (d >= 8 && d <= 10 && m == February)
                // Lunar New Year
                || (d >= 11 && d <= 16 && m == February)
                // Children's Day
                || (d == 2 && m == April)
                // adjusted holiday
                || (d == 5 && m == April)
                // Dragon Boat Festival
                || (d == 14 && m == June)
                // adjusted holiday
                || (d == 20 && m == September)
                // Mid-Autumn Festival
                || (d == 21 && m == September))
                return false;
        }

        if (y == 2022)
        {
            // Mid-Autumn Festival falls on Saturday
            if ( // Lunar New Year
                ((d >= 27 && m == January) || (d <= 4 && m == February))
                // Children's Day
                || (d == 4 && m == April)
                // Tomb Sweeping Day
                || (d == 5 && m == April)
                // Dragon Boat Festival
                || (d == 3 && m == June)
                // adjusted holiday
                || (d == 9 && m == September))
                return false;
        }

        if (y == 2023)
        {
            if ( // adjusted holiday
                (d >= 18 && d <= 20 && m == January)
                // Lunar New Year
                || (d >= 21 && d <= 24 && m == January)
                // adjusted holiday
                || (d >= 25 && d <= 27 && m == January)
                // adjusted holiday
                || (d == 27 && m == February)
                // adjusted holiday
                || (d == 3 && m == April)
                // Children's Day
                || (d == 4 && m == April)
                // Tomb Sweeping Day
                || (d == 5 && m == April)
                // Dragon Boat Festival
                || (d == 22 && m == June)
                // adjusted holiday
                || (d == 23 && m == June)
                // Mid-Autumn Festival
                || (d == 29 && m == September)
                // adjusted holiday
                || (d == 9 && m == October)
                // no trade, for a typhoon
                || (d == 3 && m == August))
                return false;
        }

        if (y == 2024)
        {
            if ( // adjusted holiday
                (d >= 6 && d <= 8 && m == February)
                // Lunar New Year
                || (d >= 9 && d <= 12 && m == February)
                // adjusted holiday
                || (d >= 13 && d <= 14 && m == February)
                // Children's Day
                || (d == 4 && m == April)
                // Tomb-sweeping Day
                || (d == 5 && m == April)
                // Dragon Boat Festival
                || (d == 10 && m == June)
                // Mid-autumn/Moon Festival
                || (d == 17 && m == September)
                // no trade, for typhoons
                || ((d == 24 || d == 25) && m == July) || ((d == 2 || d == 3 || d == 31) && m == October))
                return false;
        }

        if (y == 2025)
        {
            // Dragon Boat Festival falls on Saturday
            if ( // adjusted holiday
                (d >= 23 && d <= 24 && m == January)
                // Lunar New Year
                || (d >= 27 && d <= 31 && m == January)
                // adjusted holiday
                || (d == 3 && m == April)
                // Children's Day & Tomb-sweeping Day
                || (d == 4 && m == April)
                // adjusted holiday
                || (d == 30 && m == May)
                // Mid-Autumn Festival
                || (d == 6 && m == October))
                return false;
        }

        if (y == 2026)
        {
            if ( // adjusted holiday
                (d >= 12 && d <= 13 && m == February)
                // Lunar New Year
                || (d >= 16 && d <= 20 && m == February)
                // adjusted holiday
                || (d == 3 && m == April)
                // adjusted holiday (Tomb-sweeping Day falls on Sunday)
                || (d == 6 && m == April)
                // Dragon Boat Festival
                || (d == 19 && m == June)
                // Mid-Autumn Festival
                || (d == 25 && m == September)
                // no trade, for typhoons
                || (d == 10 && m == July) || (d == 23 && m == October))
                return false;
        }

        if (y == 2027)
        {
            if ( // no trading before the Lunar New Year
                (d >= 2 && d <= 3 && m == February)
                // Lunar New Year
                || (d >= 4 && d <= 10 && m == February)
                // adjusted holiday (Children's Day falls on Sunday)
                || (d == 6 && m == April)
                // Tomb-sweeping Day
                || (d == 5 && m == April)
                // Dragon Boat Festival
                || (d == 9 && m == June)
                // Mid-Autumn Festival
                || (d == 15 && m == September))
                return false;
        }

        return true;
    }

}
