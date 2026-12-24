/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2006 Piter Dias
 Copyright (C) 2011 StatPro Italia srl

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

#include <ql/errors.hpp>
#include <ql/time/daycounters/business252.hpp>
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <vector>

namespace QuantLib
{

    namespace
    {

        // The business days of a calendar year.  A month's are a mask of its
        // days, the 1st in the lowest place, so that a part of a month is
        // counted without asking the calendar about each of its days again
        // (#803).
        struct YearFigures
        {
            // 0 until the calendar is asked
            std::array<std::uint32_t, 12> months = {};
            // the number in the whole year, -1 until it's needed
            Date::serial_type total = -1;
        };

        // The business days, year by year, of calendars with a given key
        // (detail::appendBusinessDaysKey).  Calendars with the same key share
        // them, such as joint calendars built alike for each instrument
        // (#226); others don't, even under the same name (#122).  The key is
        // the one the calendar kept had when the entry was made, and the copy
        // keeps its implementation, and the ones in the key, alive, so that no
        // other calendar can be given their addresses while the figures are
        // kept.
        struct CalendarFigures
        {
            const void* implementation; // the calendar kept's
            Calendar calendar;
            std::vector<std::uintptr_t> key;
            // detail::calendarChangeCount() when the calendar kept was last
            // found to have the key; only a lookup of that calendar sets it.
            unsigned long long checked;
            // one year after another, from the first
            Year firstYear;
            std::vector<YearFigures> years;
        };

        // A calendar's added holidays are kept in its implementation, and
        // Calendar has no other public handle on it.
        const void* implementationOf(const Calendar& calendar)
        {
            return &calendar.addedHolidays();
        }

        // Per thread, because a day count across months writes to these even
        // when each thread has its own day counter (#87).  Most recently used
        // first, for at most this many calendars, all made under one count of
        // the changes that keys don't show.
        constexpr std::size_t maxCalendarFigures = 8;
        thread_local std::vector<CalendarFigures> calendarFigures_;
        thread_local unsigned long long calendarFiguresUnkeyedChanges_ = 0;

        CalendarFigures& figuresFor(const Calendar& calendar)
        {
            // In this order: see detail::recordCalendarChange.
            const unsigned long long changes = detail::calendarChangeCount();
            const unsigned long long unkeyedChanges = detail::unkeyedCalendarChangeCount();
            if (unkeyedChanges != calendarFiguresUnkeyedChanges_)
            {
                // some calendar's business days changed in a way keys don't
                // show, so none of the figures can be trusted.
                calendarFigures_.clear();
                calendarFiguresUnkeyedChanges_ = unkeyedChanges;
            }
            const void* implementation = implementationOf(calendar);
            auto i =
                std::find_if(calendarFigures_.begin(), calendarFigures_.end(),
                             [implementation](const CalendarFigures& f) { return f.implementation == implementation; });
            if (i == calendarFigures_.end() || i->checked != changes)
            {
                // A calendar not kept, or one whose holidays or weekend may
                // have changed since, or those of a calendar it's joined with.
                // Only the calendar counted on is read, not the ones kept,
                // which other threads may be changing.
                std::vector<std::uintptr_t> key;
                detail::appendBusinessDaysKey(calendar, key);
                i = std::find_if(calendarFigures_.begin(), calendarFigures_.end(),
                                 [&key](const CalendarFigures& f) { return f.key == key; });
                if (i == calendarFigures_.end())
                {
                    if (calendarFigures_.size() == maxCalendarFigures)
                        calendarFigures_.pop_back();
                    calendarFigures_.insert(calendarFigures_.begin(),
                                            CalendarFigures{implementation, calendar, std::move(key), changes, 0, {}});
                    return calendarFigures_.front();
                }
                // Figures are those of their key, whoever has it now; but
                // only the calendar kept can show it still has it.  A
                // calendar that changed leaves its figures to its old key,
                // which it may have again.
                if (i->implementation == implementation)
                    i->checked = changes;
            }
            std::rotate(calendarFigures_.begin(), i, i + 1);
            return calendarFigures_.front();
        }

        // the figures of the years from the first to the last, the first's first
        YearFigures* yearFigures(CalendarFigures& figures, Year first, Year last)
        {
            std::vector<YearFigures>& years = figures.years;
            if (years.empty())
                figures.firstYear = first;
            if (first < figures.firstYear)
            {
                years.insert(years.begin(), figures.firstYear - first, YearFigures());
                figures.firstYear = first;
            }
            if (static_cast<std::size_t>(last - figures.firstYear) >= years.size())
                years.resize(last - figures.firstYear + 1);
            return years.data() + (first - figures.firstYear);
        }

        // asks the calendar about each day of a month
        std::uint32_t daysAsked(const Calendar& calendar, Integer month, Year year)
        {
            const Date first(1, Month(month), year);
            const Day length = Date::endOfMonth(first).dayOfMonth();
            std::uint32_t days = 0;
            for (Day i = 0; i < length; ++i)
            {
                if (calendar.isBusinessDay(first + i))
                    days |= std::uint32_t(1) << i;
            }
            return days;
        }

        // the number of business days among the first ones of a month
        Date::serial_type
        businessDays(YearFigures& figures, const Calendar& calendar, Integer month, Year year, Day firstOnes = 31)
        {
            std::uint32_t& days = figures.months[month - 1];
            if (days == 0)
                days = daysAsked(calendar, month, year);
            return std::popcount(days & ((std::uint32_t(1) << firstOnes) - 1));
        }

    }

    std::string Business252::Impl::name() const
    {
        std::ostringstream out;
        out << "Business/252(" << calendar_.name() << ")";
        return out.str();
    }

    Date::serial_type Business252::Impl::dayCount(const Date& d1, const Date& d2) const
    {
        if (d1 == d2)
            return 0;
        QL_REQUIRE(d1 != Date() && d2 != Date(), "null date");

        // As in Calendar::businessDaysBetween, d1 counts and d2 doesn't, and
        // from a later date to an earlier one the number is negative.
        const bool forwards = d1 < d2;
        const Date &from = forwards ? d1 : d2, &to = forwards ? d2 : d1;
        const Year firstYear = from.year(), lastYear = to.year(), years = lastYear - firstYear;
        const Integer firstMonth = from.month(), lastMonth = to.month();
        YearFigures* const figures = yearFigures(figuresFor(calendar_), firstYear, lastYear);

        // the whole months from the first date's to before the last one's...
        Date::serial_type total = 0;
        for (Integer m = firstMonth; m < (years == 0 ? lastMonth : 13); ++m)
            total += businessDays(figures[0], calendar_, m, firstYear);
        for (Year i = 1; i < years; ++i)
        {
            if (figures[i].total < 0)
            {
                Date::serial_type wholeYear = 0;
                for (Integer m = 1; m <= 12; ++m)
                    wholeYear += businessDays(figures[i], calendar_, m, firstYear + i);
                figures[i].total = wholeYear;
            }
            total += figures[i].total;
        }
        for (Integer m = 1; years > 0 && m < lastMonth; ++m)
            total += businessDays(figures[years], calendar_, m, lastYear);
        // ...and the days before each date in its own month, or up to it
        // backwards.
        const Day before = forwards ? 1 : 0;
        total += businessDays(figures[years], calendar_, lastMonth, lastYear, to.dayOfMonth() - before) -
                 businessDays(figures[0], calendar_, firstMonth, firstYear, from.dayOfMonth() - before);
#ifdef QL_HIGH_RESOLUTION_DATE
        // The calendar goes from day to day at the first date's time, and so
        // on to the last date where that is later in its day.
        if (to.fractionOfDay() > from.fractionOfDay() && calendar_.isBusinessDay(to))
            ++total;
#endif
        return forwards ? total : -total;
    }

    Time Business252::Impl::yearFraction(const Date& d1, const Date& d2, const Date&, const Date&) const
    {
        return dayCount(d1, d2) / 252.0;
    }

}
