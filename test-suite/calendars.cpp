/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003, 2004, 2008 StatPro Italia srl
 Copyright (C) 2005 Ferdinando Ametrano
 Copyright (C) 2006 Piter Dias
 Copyright (C) 2008 Charles Chongseok Hyun
 Copyright (C) 2015 Dmitri Nesteruk
 Copyright (C) 2020 Piotr Siejda
 Copyright (C) 2020 Leonardo Arcari
 Copyright (C) 2020 Kline s.r.l.
 Copyright (C) 2022, 2024 Skandinaviska Enskilda Banken AB (publ)
 Copyright (C) 2023 Jonghee Lee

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

#include "toplevelfixture.hpp"
#include "utilities.hpp"
#include <ql/errors.hpp>
#include <ql/indexes/ibor/sofr.hpp>
#include <ql/time/calendar.hpp>
#include <ql/time/calendars/argentina.hpp>
#include <ql/time/calendars/australia.hpp>
#include <ql/time/calendars/bespokecalendar.hpp>
#include <ql/time/calendars/botswana.hpp>
#include <ql/time/calendars/brazil.hpp>
#include <ql/time/calendars/china.hpp>
#include <ql/time/calendars/denmark.hpp>
#include <ql/time/calendars/france.hpp>
#include <ql/time/calendars/germany.hpp>
#include <ql/time/calendars/hongkong.hpp>
#include <ql/time/calendars/india.hpp>
#include <ql/time/calendars/indonesia.hpp>
#include <ql/time/calendars/israel.hpp>
#include <ql/time/calendars/italy.hpp>
#include <ql/time/calendars/japan.hpp>
#include <ql/time/calendars/jointcalendar.hpp>
#include <ql/time/calendars/mexico.hpp>
#include <ql/time/calendars/newzealand.hpp>
#include <ql/time/calendars/poland.hpp>
#include <ql/time/calendars/romania.hpp>
#include <ql/time/calendars/russia.hpp>
#include <ql/time/calendars/saudiarabia.hpp>
#include <ql/time/calendars/singapore.hpp>
#include <ql/time/calendars/southafrica.hpp>
#include <ql/time/calendars/southkorea.hpp>
#include <ql/time/calendars/taiwan.hpp>
#include <ql/time/calendars/target.hpp>
#include <ql/time/calendars/thailand.hpp>
#include <ql/time/calendars/unitedkingdom.hpp>
#include <ql/time/calendars/unitedstates.hpp>
#include <algorithm>
#include <fstream>
#include <map>
#include <tuple>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(CalendarTests)

void checkHolidays(const std::vector<Date>& calculated, const std::vector<Date>& expected)
{
    std::set<Date> calc(calculated.begin(), calculated.end());
    std::set<Date> exp(expected.begin(), expected.end());

    for (Date d : calculated)
    {
        if (exp.find(d) == exp.end())
            BOOST_ERROR(d << " calculated but not expected");
    }
    for (Date d : expected)
    {
        if (calc.find(d) == calc.end())
            BOOST_ERROR(d << " expected but not calculated");
    }
}

// Dates of one year, each given by its month and day: 1225 is December 25th.
std::vector<Date> datesOf(Year y, const std::vector<Integer>& monthsAndDays)
{
    std::vector<Date> dates;
    for (Integer n : monthsAndDays)
        dates.emplace_back(n % 100, Month(n / 100), y);
    return dates;
}

// The holidays on weekdays, year by year, against a market's own list of them.
void checkYears(const Calendar& c, const std::map<Year, std::vector<Integer>>& expected)
{
    for (const auto& [y, days] : expected)
        checkHolidays(c.holidayList(Date(1, January, y), Date(31, December, y)), datesOf(y, days));
}

BOOST_AUTO_TEST_CASE(testModifiedCalendars)
{

    BOOST_TEST_MESSAGE("Testing calendar modification...");

    Calendar c1 = TARGET();
    Calendar c2 = UnitedStates(UnitedStates::NYSE);
    Date d1(1, May, 2004);    // holiday for both calendars
    Date d2(26, April, 2004); // business day

    QL_REQUIRE(c1.isHoliday(d1), "wrong assumption---correct the test");
    QL_REQUIRE(c1.isBusinessDay(d2), "wrong assumption---correct the test");

    QL_REQUIRE(c2.isHoliday(d1), "wrong assumption---correct the test");
    QL_REQUIRE(c2.isBusinessDay(d2), "wrong assumption---correct the test");

    // modify the TARGET calendar
    c1.removeHoliday(d1);
    c1.addHoliday(d2);

    // test
    std::set<Date> addedHolidays(c1.addedHolidays());
    std::set<Date> removedHolidays(c1.removedHolidays());

    QL_REQUIRE(addedHolidays.find(d1) == addedHolidays.end(), "did not expect to find date in addedHolidays");
    QL_REQUIRE(addedHolidays.find(d2) != addedHolidays.end(), "expected to find date in addedHolidays");
    QL_REQUIRE(removedHolidays.find(d1) != removedHolidays.end(), "expected to find date in removedHolidays");
    QL_REQUIRE(removedHolidays.find(d2) == removedHolidays.end(), "did not expect to find date in removedHolidays");

    if (c1.isHoliday(d1))
        BOOST_FAIL(d1 << " still a holiday for original TARGET instance");
    if (c1.isBusinessDay(d2))
        BOOST_FAIL(d2 << " still a business day for original TARGET instance");

    // any instance of TARGET should be modified...
    Calendar c3 = TARGET();
    if (c3.isHoliday(d1))
        BOOST_FAIL(d1 << " still a holiday for generic TARGET instance");
    if (c3.isBusinessDay(d2))
        BOOST_FAIL(d2 << " still a business day for generic TARGET instance");

    // ...but not other calendars
    if (c2.isBusinessDay(d1))
        BOOST_FAIL(d1 << " business day for New York");
    if (c2.isHoliday(d2))
        BOOST_FAIL(d2 << " holiday for New York");

    // restore original holiday set---test the other way around
    c3.addHoliday(d1);
    c3.removeHoliday(d2);

    if (c1.isBusinessDay(d1))
        BOOST_FAIL(d1 << " still a business day");
    if (c1.isHoliday(d2))
        BOOST_FAIL(d2 << " still a holiday");
}

BOOST_AUTO_TEST_CASE(testJointCalendars)
{

    BOOST_TEST_MESSAGE("Testing joint calendars...");

    Calendar c1 = TARGET(), c2 = UnitedKingdom(), c3 = UnitedStates(UnitedStates::NYSE), c4 = Japan(), c5 = Germany();

    std::vector<Calendar> calendar_vect;
    calendar_vect.reserve(5);
    calendar_vect.push_back(c1);
    calendar_vect.push_back(c2);
    calendar_vect.push_back(c3);
    calendar_vect.push_back(c4);
    calendar_vect.push_back(c5);

    Calendar c12h = JointCalendar(c1, c2, JoinHolidays), c12b = JointCalendar(c1, c2, JoinBusinessDays),
             c123h = JointCalendar(c1, c2, c3, JoinHolidays), c123b = JointCalendar(c1, c2, c3, JoinBusinessDays),
             c1234h = JointCalendar(c1, c2, c3, c4, JoinHolidays),
             c1234b = JointCalendar(c1, c2, c3, c4, JoinBusinessDays), cvh = JointCalendar(calendar_vect, JoinHolidays);

    // test one year, starting today
    Date firstDate = Date::todaysDate(), endDate = firstDate + 1 * Years;

    for (Date d = firstDate; d < endDate; d++)
    {

        bool b1 = c1.isBusinessDay(d), b2 = c2.isBusinessDay(d), b3 = c3.isBusinessDay(d), b4 = c4.isBusinessDay(d),
             b5 = c5.isBusinessDay(d);

        if ((b1 && b2) != c12h.isBusinessDay(d))
            BOOST_FAIL("At date " << d << ":\n"
                                  << "    inconsistency between joint calendar " << c12h.name()
                                  << " (joining holidays)\n"
                                  << "    and its components");

        if ((b1 || b2) != c12b.isBusinessDay(d))
            BOOST_FAIL("At date " << d << ":\n"
                                  << "    inconsistency between joint calendar " << c12b.name()
                                  << " (joining business days)\n"
                                  << "    and its components");

        if ((b1 && b2 && b3) != c123h.isBusinessDay(d))
            BOOST_FAIL("At date " << d << ":\n"
                                  << "    inconsistency between joint calendar " << c123h.name()
                                  << " (joining holidays)\n"
                                  << "    and its components");

        if ((b1 || b2 || b3) != c123b.isBusinessDay(d))
            BOOST_FAIL("At date " << d << ":\n"
                                  << "    inconsistency between joint calendar " << c123b.name()
                                  << " (joining business days)\n"
                                  << "    and its components");

        if ((b1 && b2 && b3 && b4) != c1234h.isBusinessDay(d))
            BOOST_FAIL("At date " << d << ":\n"
                                  << "    inconsistency between joint calendar " << c1234h.name()
                                  << " (joining holidays)\n"
                                  << "    and its components");

        if ((b1 || b2 || b3 || b4) != c1234b.isBusinessDay(d))
            BOOST_FAIL("At date " << d << ":\n"
                                  << "    inconsistency between joint calendar " << c1234b.name()
                                  << " (joining business days)\n"
                                  << "    and its components");

        if ((b1 && b2 && b3 && b4 && b5) != cvh.isBusinessDay(d))
            BOOST_FAIL("At date " << d << ":\n"
                                  << "    inconsistency between joint calendar " << cvh.name()
                                  << " (joining holidays)\n"
                                  << "    and its components");
    }
}

BOOST_AUTO_TEST_CASE(testUSSettlement)
{
    BOOST_TEST_MESSAGE("Testing US settlement holiday list...");

    std::vector<Date> expectedHol;
    expectedHol.emplace_back(1, January, 2004);
    expectedHol.emplace_back(19, January, 2004);
    expectedHol.emplace_back(16, February, 2004);
    expectedHol.emplace_back(31, May, 2004);
    expectedHol.emplace_back(5, July, 2004);
    expectedHol.emplace_back(6, September, 2004);
    expectedHol.emplace_back(11, October, 2004);
    expectedHol.emplace_back(11, November, 2004);
    expectedHol.emplace_back(25, November, 2004);
    expectedHol.emplace_back(24, December, 2004);

    expectedHol.emplace_back(31, December, 2004);
    expectedHol.emplace_back(17, January, 2005);
    expectedHol.emplace_back(21, February, 2005);
    expectedHol.emplace_back(30, May, 2005);
    expectedHol.emplace_back(4, July, 2005);
    expectedHol.emplace_back(5, September, 2005);
    expectedHol.emplace_back(10, October, 2005);
    expectedHol.emplace_back(11, November, 2005);
    expectedHol.emplace_back(24, November, 2005);
    expectedHol.emplace_back(26, December, 2005);

    Calendar c = UnitedStates(UnitedStates::Settlement);
    checkHolidays(c.holidayList(Date(1, January, 2004), Date(31, December, 2005)), expectedHol);

    // before Uniform Monday Holiday Act
    expectedHol = std::vector<Date>();
    expectedHol.emplace_back(2, January, 1961);
    expectedHol.emplace_back(22, February, 1961);
    expectedHol.emplace_back(30, May, 1961);
    expectedHol.emplace_back(4, July, 1961);
    expectedHol.emplace_back(4, September, 1961);
    expectedHol.emplace_back(10, November, 1961);
    expectedHol.emplace_back(23, November, 1961);
    expectedHol.emplace_back(25, December, 1961);

    checkHolidays(c.holidayList(Date(1, January, 1961), Date(31, December, 1961)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testUSGovernmentBondMarket)
{
    BOOST_TEST_MESSAGE("Testing US government bond market holiday list...");

    std::vector<Date> expectedHol;
    expectedHol.emplace_back(1, January, 2004);
    expectedHol.emplace_back(19, January, 2004);
    expectedHol.emplace_back(16, February, 2004);
    expectedHol.emplace_back(9, April, 2004);
    expectedHol.emplace_back(31, May, 2004);
    expectedHol.emplace_back(11, June, 2004); // Reagan's funeral
    expectedHol.emplace_back(5, July, 2004);
    expectedHol.emplace_back(6, September, 2004);
    expectedHol.emplace_back(11, October, 2004);
    expectedHol.emplace_back(11, November, 2004);
    expectedHol.emplace_back(25, November, 2004);
    expectedHol.emplace_back(24, December, 2004);

    Calendar c = UnitedStates(UnitedStates::GovernmentBond);
    checkHolidays(c.holidayList(Date(1, January, 2004), Date(31, December, 2004)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testUSGovernmentBondMarketInSeptember2001)
{
    BOOST_TEST_MESSAGE("Testing the US government bond market's closure in September 2001...");

    // it closed early on the 11th, and opened again on the 13th
    const Calendar c = UnitedStates(UnitedStates::GovernmentBond);
    BOOST_CHECK(c.isBusinessDay(Date(11, September, 2001)));
    BOOST_CHECK(c.isHoliday(Date(12, September, 2001)));
    BOOST_CHECK(c.isBusinessDay(Date(13, September, 2001)));
}

BOOST_AUTO_TEST_CASE(testUSNewYorkStockExchange)
{
    BOOST_TEST_MESSAGE("Testing New York Stock Exchange holiday list...");

    std::vector<Date> expectedHol;
    expectedHol.emplace_back(1, January, 2004);
    expectedHol.emplace_back(19, January, 2004);
    expectedHol.emplace_back(16, February, 2004);
    expectedHol.emplace_back(9, April, 2004);
    expectedHol.emplace_back(31, May, 2004);
    expectedHol.emplace_back(11, June, 2004);
    expectedHol.emplace_back(5, July, 2004);
    expectedHol.emplace_back(6, September, 2004);
    expectedHol.emplace_back(25, November, 2004);
    expectedHol.emplace_back(24, December, 2004);

    expectedHol.emplace_back(17, January, 2005);
    expectedHol.emplace_back(21, February, 2005);
    expectedHol.emplace_back(25, March, 2005);
    expectedHol.emplace_back(30, May, 2005);
    expectedHol.emplace_back(4, July, 2005);
    expectedHol.emplace_back(5, September, 2005);
    expectedHol.emplace_back(24, November, 2005);
    expectedHol.emplace_back(26, December, 2005);

    expectedHol.emplace_back(2, January, 2006);
    expectedHol.emplace_back(16, January, 2006);
    expectedHol.emplace_back(20, February, 2006);
    expectedHol.emplace_back(14, April, 2006);
    expectedHol.emplace_back(29, May, 2006);
    expectedHol.emplace_back(4, July, 2006);
    expectedHol.emplace_back(4, September, 2006);
    expectedHol.emplace_back(23, November, 2006);
    expectedHol.emplace_back(25, December, 2006);

    Calendar c = UnitedStates(UnitedStates::NYSE);
    checkHolidays(c.holidayList(Date(1, January, 2004), Date(31, December, 2006)), expectedHol);

    std::vector<Date> histClose;
    histClose.emplace_back(30, October, 2012);   // Hurricane Sandy
    histClose.emplace_back(29, October, 2012);   // Hurricane Sandy
    histClose.emplace_back(11, June, 2004);      // Reagan's funeral
    histClose.emplace_back(14, September, 2001); // September 11, 2001
    histClose.emplace_back(13, September, 2001); // September 11, 2001
    histClose.emplace_back(12, September, 2001); // September 11, 2001
    histClose.emplace_back(11, September, 2001); // September 11, 2001
    histClose.emplace_back(27, April, 1994);     // Nixon's funeral.
    histClose.emplace_back(27, September, 1985); // Hurricane Gloria
    histClose.emplace_back(14, July, 1977);      // 1977 Blackout
    histClose.emplace_back(25, January, 1973);   // Johnson's funeral.
    histClose.emplace_back(28, December, 1972);  // Truman's funeral
    histClose.emplace_back(21, July, 1969);      // Lunar exploration nat. day
    histClose.emplace_back(31, March, 1969);     // Eisenhower's funeral
    histClose.emplace_back(10, February, 1969);  // heavy snow
    histClose.emplace_back(5, July, 1968);       // Day after Independence Day
    histClose.emplace_back(9, April, 1968);      // Mourning for MLK
    histClose.emplace_back(24, December, 1965);  // Christmas Eve
    histClose.emplace_back(25, November, 1963);  // Kennedy's funeral
    histClose.emplace_back(29, May, 1961);       // Day before Decoration Day
    histClose.emplace_back(26, December, 1958);  // Day after Christmas
    histClose.emplace_back(24, December, 1956);  // Christmas Eve
    histClose.emplace_back(24, December, 1954);  // Christmas Eve
    // June 12-Dec. 31, 1968
    // Four day week (closed on Wednesdays) - Paperwork Crisis
    histClose.emplace_back(12, Jun, 1968);
    histClose.emplace_back(19, Jun, 1968);
    histClose.emplace_back(26, Jun, 1968);
    histClose.emplace_back(3, Jul, 1968);
    histClose.emplace_back(10, Jul, 1968);
    histClose.emplace_back(17, Jul, 1968);
    histClose.emplace_back(20, Nov, 1968);
    histClose.emplace_back(27, Nov, 1968);
    histClose.emplace_back(4, Dec, 1968);
    histClose.emplace_back(11, Dec, 1968);
    histClose.emplace_back(18, Dec, 1968);
    // Presidential election days
    histClose.emplace_back(4, Nov, 1980);
    histClose.emplace_back(2, Nov, 1976);
    histClose.emplace_back(7, Nov, 1972);
    histClose.emplace_back(5, Nov, 1968);
    histClose.emplace_back(3, Nov, 1964);
    for (auto i : histClose)
    {
        if (!c.isHoliday(i))
            BOOST_FAIL(i << " should be holiday (historical close)");
    }
}

BOOST_AUTO_TEST_CASE(testSOFR)
{
    BOOST_TEST_MESSAGE("Testing holidays for SOFR...");

    // Good Friday
    for (const Date goodFriday :
         {Date(14, April, 2017), Date(30, March, 2018), Date(19, April, 2019), Date(10, April, 2020),
          Date(2, April, 2021), Date(15, April, 2022), Date(7, April, 2023), Date(29, March, 2024),
          Date(18, April, 2025), Date(3, April, 2026), Date(26, March, 2027), Date(14, April, 2028),
          Date(30, March, 2029), Date(19, April, 2030), Date(11, April, 2031)})
        BOOST_TEST(UnitedStates(UnitedStates::SOFR).isHoliday(goodFriday));
}

BOOST_AUTO_TEST_CASE(testUSFederalReserveJuneteenth)
{
    BOOST_TEST_MESSAGE("Testing holiday occurrence of Juneteenth for US Federal Reserve calendar...");

    auto fedCalendar = UnitedStates(UnitedStates::FederalReserve);

    std::vector<Date> expectedHol;
    // Sunday, moved to Monday 20th: expectedHol.emplace_back(19, June, 2022);
    expectedHol.emplace_back(20, June, 2022);
    expectedHol.emplace_back(19, June, 2023);
    expectedHol.emplace_back(19, June, 2024);
    expectedHol.emplace_back(19, June, 2025);
    // Saturday: expectedHol.emplace_back(19, June, 2026);
    expectedHol.emplace_back(19, June, 2027);
    expectedHol.emplace_back(19, June, 2028);
    expectedHol.emplace_back(19, June, 2029);
    expectedHol.emplace_back(19, June, 2030);
    expectedHol.emplace_back(19, June, 2031);
    // Saturday: expectedHol.emplace_back(19, June, 2032);
    // Sunday, moved to Monday 20th: expectedHol.emplace_back(19, June, 2033);
    expectedHol.emplace_back(20, June, 2033);
    for (Date holiday : expectedHol)
    {
        if (!fedCalendar.isHoliday(holiday))
            BOOST_ERROR(holiday << " should be a holiday for " << fedCalendar.name());
    }

    Date notMovedToFriday(18, June, 2027);
    if (fedCalendar.isHoliday(notMovedToFriday))
        BOOST_ERROR(notMovedToFriday << " should not be a holiday for " << fedCalendar.name());
}

BOOST_AUTO_TEST_CASE(testTARGET)
{
    BOOST_TEST_MESSAGE("Testing TARGET holiday list...");

    std::vector<Date> expectedHol;
    expectedHol.emplace_back(1, January, 1999);
    expectedHol.emplace_back(31, December, 1999);

    expectedHol.emplace_back(21, April, 2000);
    expectedHol.emplace_back(24, April, 2000);
    expectedHol.emplace_back(1, May, 2000);
    expectedHol.emplace_back(25, December, 2000);
    expectedHol.emplace_back(26, December, 2000);

    expectedHol.emplace_back(1, January, 2001);
    expectedHol.emplace_back(13, April, 2001);
    expectedHol.emplace_back(16, April, 2001);
    expectedHol.emplace_back(1, May, 2001);
    expectedHol.emplace_back(25, December, 2001);
    expectedHol.emplace_back(26, December, 2001);
    expectedHol.emplace_back(31, December, 2001);

    expectedHol.emplace_back(1, January, 2002);
    expectedHol.emplace_back(29, March, 2002);
    expectedHol.emplace_back(1, April, 2002);
    expectedHol.emplace_back(1, May, 2002);
    expectedHol.emplace_back(25, December, 2002);
    expectedHol.emplace_back(26, December, 2002);

    expectedHol.emplace_back(1, January, 2003);
    expectedHol.emplace_back(18, April, 2003);
    expectedHol.emplace_back(21, April, 2003);
    expectedHol.emplace_back(1, May, 2003);
    expectedHol.emplace_back(25, December, 2003);
    expectedHol.emplace_back(26, December, 2003);

    expectedHol.emplace_back(1, January, 2004);
    expectedHol.emplace_back(9, April, 2004);
    expectedHol.emplace_back(12, April, 2004);

    expectedHol.emplace_back(25, March, 2005);
    expectedHol.emplace_back(28, March, 2005);
    expectedHol.emplace_back(26, December, 2005);

    expectedHol.emplace_back(14, April, 2006);
    expectedHol.emplace_back(17, April, 2006);
    expectedHol.emplace_back(1, May, 2006);
    expectedHol.emplace_back(25, December, 2006);
    expectedHol.emplace_back(26, December, 2006);

    Calendar c = TARGET();
    checkHolidays(c.holidayList(Date(1, January, 1999), Date(31, December, 2006)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testGermanyFrankfurt)
{
    BOOST_TEST_MESSAGE("Testing Frankfurt Stock Exchange holiday list...");

    std::vector<Date> expectedHol;

    expectedHol.emplace_back(1, January, 2003);
    expectedHol.emplace_back(18, April, 2003);
    expectedHol.emplace_back(21, April, 2003);
    expectedHol.emplace_back(1, May, 2003);
    expectedHol.emplace_back(24, December, 2003);
    expectedHol.emplace_back(25, December, 2003);
    expectedHol.emplace_back(26, December, 2003);

    expectedHol.emplace_back(1, January, 2004);
    expectedHol.emplace_back(9, April, 2004);
    expectedHol.emplace_back(12, April, 2004);
    expectedHol.emplace_back(24, December, 2004);

    Calendar c = Germany(Germany::FrankfurtStockExchange);
    checkHolidays(c.holidayList(Date(1, January, 2003), Date(31, December, 2004)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testGermanyEurex)
{
    BOOST_TEST_MESSAGE("Testing Eurex holiday list...");

    std::vector<Date> expectedHol;

    expectedHol.emplace_back(1, January, 2003);
    expectedHol.emplace_back(18, April, 2003);
    expectedHol.emplace_back(21, April, 2003);
    expectedHol.emplace_back(1, May, 2003);
    expectedHol.emplace_back(24, December, 2003);
    expectedHol.emplace_back(25, December, 2003);
    expectedHol.emplace_back(26, December, 2003);
    expectedHol.emplace_back(31, December, 2003);

    expectedHol.emplace_back(1, January, 2004);
    expectedHol.emplace_back(9, April, 2004);
    expectedHol.emplace_back(12, April, 2004);
    expectedHol.emplace_back(24, December, 2004);
    expectedHol.emplace_back(31, December, 2004);

    Calendar c = Germany(Germany::Eurex);
    checkHolidays(c.holidayList(Date(1, January, 2003), Date(31, December, 2004)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testGermanyXetra)
{
    BOOST_TEST_MESSAGE("Testing Xetra holiday list...");

    std::vector<Date> expectedHol;

    expectedHol.emplace_back(1, January, 2003);
    expectedHol.emplace_back(18, April, 2003);
    expectedHol.emplace_back(21, April, 2003);
    expectedHol.emplace_back(1, May, 2003);
    expectedHol.emplace_back(24, December, 2003);
    expectedHol.emplace_back(25, December, 2003);
    expectedHol.emplace_back(26, December, 2003);

    expectedHol.emplace_back(1, January, 2004);
    expectedHol.emplace_back(9, April, 2004);
    expectedHol.emplace_back(12, April, 2004);
    expectedHol.emplace_back(24, December, 2004);

    Calendar c = Germany(Germany::Xetra);
    checkHolidays(c.holidayList(Date(1, January, 2003), Date(31, December, 2004)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testUKSettlement)
{
    BOOST_TEST_MESSAGE("Testing UK settlement holiday list...");

    std::vector<Date> expectedHol;

    expectedHol.emplace_back(1, January, 2004);
    expectedHol.emplace_back(9, April, 2004);
    expectedHol.emplace_back(12, April, 2004);
    expectedHol.emplace_back(3, May, 2004);
    expectedHol.emplace_back(31, May, 2004);
    expectedHol.emplace_back(30, August, 2004);
    expectedHol.emplace_back(27, December, 2004);
    expectedHol.emplace_back(28, December, 2004);

    expectedHol.emplace_back(3, January, 2005);
    expectedHol.emplace_back(25, March, 2005);
    expectedHol.emplace_back(28, March, 2005);
    expectedHol.emplace_back(2, May, 2005);
    expectedHol.emplace_back(30, May, 2005);
    expectedHol.emplace_back(29, August, 2005);
    expectedHol.emplace_back(26, December, 2005);
    expectedHol.emplace_back(27, December, 2005);

    expectedHol.emplace_back(2, January, 2006);
    expectedHol.emplace_back(14, April, 2006);
    expectedHol.emplace_back(17, April, 2006);
    expectedHol.emplace_back(1, May, 2006);
    expectedHol.emplace_back(29, May, 2006);
    expectedHol.emplace_back(28, August, 2006);
    expectedHol.emplace_back(25, December, 2006);
    expectedHol.emplace_back(26, December, 2006);

    expectedHol.emplace_back(1, January, 2007);
    expectedHol.emplace_back(6, April, 2007);
    expectedHol.emplace_back(9, April, 2007);
    expectedHol.emplace_back(7, May, 2007);
    expectedHol.emplace_back(28, May, 2007);
    expectedHol.emplace_back(27, August, 2007);
    expectedHol.emplace_back(25, December, 2007);
    expectedHol.emplace_back(26, December, 2007);

    Calendar c = UnitedKingdom(UnitedKingdom::Settlement);
    checkHolidays(c.holidayList(Date(1, January, 2004), Date(31, December, 2007)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testUKExchange)
{
    BOOST_TEST_MESSAGE("Testing London Stock Exchange holiday list...");

    std::vector<Date> expectedHol;

    expectedHol.emplace_back(1, January, 2004);
    expectedHol.emplace_back(9, April, 2004);
    expectedHol.emplace_back(12, April, 2004);
    expectedHol.emplace_back(3, May, 2004);
    expectedHol.emplace_back(31, May, 2004);
    expectedHol.emplace_back(30, August, 2004);
    expectedHol.emplace_back(27, December, 2004);
    expectedHol.emplace_back(28, December, 2004);

    expectedHol.emplace_back(3, January, 2005);
    expectedHol.emplace_back(25, March, 2005);
    expectedHol.emplace_back(28, March, 2005);
    expectedHol.emplace_back(2, May, 2005);
    expectedHol.emplace_back(30, May, 2005);
    expectedHol.emplace_back(29, August, 2005);
    expectedHol.emplace_back(26, December, 2005);
    expectedHol.emplace_back(27, December, 2005);

    expectedHol.emplace_back(2, January, 2006);
    expectedHol.emplace_back(14, April, 2006);
    expectedHol.emplace_back(17, April, 2006);
    expectedHol.emplace_back(1, May, 2006);
    expectedHol.emplace_back(29, May, 2006);
    expectedHol.emplace_back(28, August, 2006);
    expectedHol.emplace_back(25, December, 2006);
    expectedHol.emplace_back(26, December, 2006);

    expectedHol.emplace_back(1, January, 2007);
    expectedHol.emplace_back(6, April, 2007);
    expectedHol.emplace_back(9, April, 2007);
    expectedHol.emplace_back(7, May, 2007);
    expectedHol.emplace_back(28, May, 2007);
    expectedHol.emplace_back(27, August, 2007);
    expectedHol.emplace_back(25, December, 2007);
    expectedHol.emplace_back(26, December, 2007);

    Calendar c = UnitedKingdom(UnitedKingdom::Exchange);
    checkHolidays(c.holidayList(Date(1, January, 2004), Date(31, December, 2007)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testUKMetals)
{
    BOOST_TEST_MESSAGE("Testing London Metals Exchange holiday list...");

    std::vector<Date> expectedHol;

    expectedHol.emplace_back(1, January, 2004);
    expectedHol.emplace_back(9, April, 2004);
    expectedHol.emplace_back(12, April, 2004);
    expectedHol.emplace_back(3, May, 2004);
    expectedHol.emplace_back(31, May, 2004);
    expectedHol.emplace_back(30, August, 2004);
    expectedHol.emplace_back(27, December, 2004);
    expectedHol.emplace_back(28, December, 2004);

    expectedHol.emplace_back(3, January, 2005);
    expectedHol.emplace_back(25, March, 2005);
    expectedHol.emplace_back(28, March, 2005);
    expectedHol.emplace_back(2, May, 2005);
    expectedHol.emplace_back(30, May, 2005);
    expectedHol.emplace_back(29, August, 2005);
    expectedHol.emplace_back(26, December, 2005);
    expectedHol.emplace_back(27, December, 2005);

    expectedHol.emplace_back(2, January, 2006);
    expectedHol.emplace_back(14, April, 2006);
    expectedHol.emplace_back(17, April, 2006);
    expectedHol.emplace_back(1, May, 2006);
    expectedHol.emplace_back(29, May, 2006);
    expectedHol.emplace_back(28, August, 2006);
    expectedHol.emplace_back(25, December, 2006);
    expectedHol.emplace_back(26, December, 2006);

    expectedHol.emplace_back(1, January, 2007);
    expectedHol.emplace_back(6, April, 2007);
    expectedHol.emplace_back(9, April, 2007);
    expectedHol.emplace_back(7, May, 2007);
    expectedHol.emplace_back(28, May, 2007);
    expectedHol.emplace_back(27, August, 2007);
    expectedHol.emplace_back(25, December, 2007);
    expectedHol.emplace_back(26, December, 2007);

    Calendar c = UnitedKingdom(UnitedKingdom::Metals);
    checkHolidays(c.holidayList(Date(1, January, 2004), Date(31, December, 2007)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testItalyExchange)
{
    BOOST_TEST_MESSAGE("Testing Milan Stock Exchange holiday list...");

    std::vector<Date> expectedHol;

    expectedHol.emplace_back(1, January, 2002);
    expectedHol.emplace_back(29, March, 2002);
    expectedHol.emplace_back(1, April, 2002);
    expectedHol.emplace_back(1, May, 2002);
    expectedHol.emplace_back(15, August, 2002);
    expectedHol.emplace_back(24, December, 2002);
    expectedHol.emplace_back(25, December, 2002);
    expectedHol.emplace_back(26, December, 2002);
    expectedHol.emplace_back(31, December, 2002);

    expectedHol.emplace_back(1, January, 2003);
    expectedHol.emplace_back(18, April, 2003);
    expectedHol.emplace_back(21, April, 2003);
    expectedHol.emplace_back(1, May, 2003);
    expectedHol.emplace_back(15, August, 2003);
    expectedHol.emplace_back(24, December, 2003);
    expectedHol.emplace_back(25, December, 2003);
    expectedHol.emplace_back(26, December, 2003);
    expectedHol.emplace_back(31, December, 2003);

    expectedHol.emplace_back(1, January, 2004);
    expectedHol.emplace_back(9, April, 2004);
    expectedHol.emplace_back(12, April, 2004);
    expectedHol.emplace_back(24, December, 2004);
    expectedHol.emplace_back(31, December, 2004);

    Calendar c = Italy(Italy::Exchange);
    checkHolidays(c.holidayList(Date(1, January, 2002), Date(31, December, 2004)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testRussia)
{
    BOOST_TEST_MESSAGE("Testing Russia holiday list...");

    std::vector<Date> expectedHol;

    // exhaustive holiday list for the year 2012
    expectedHol.emplace_back(1, January, 2012);
    expectedHol.emplace_back(2, January, 2012);
    expectedHol.emplace_back(7, January, 2012);
    expectedHol.emplace_back(8, January, 2012);
    expectedHol.emplace_back(14, January, 2012);
    expectedHol.emplace_back(15, January, 2012);
    expectedHol.emplace_back(21, January, 2012);
    expectedHol.emplace_back(22, January, 2012);
    expectedHol.emplace_back(28, January, 2012);
    expectedHol.emplace_back(29, January, 2012);
    expectedHol.emplace_back(4, February, 2012);
    expectedHol.emplace_back(5, February, 2012);
    expectedHol.emplace_back(11, February, 2012);
    expectedHol.emplace_back(12, February, 2012);
    expectedHol.emplace_back(18, February, 2012);
    expectedHol.emplace_back(19, February, 2012);
    expectedHol.emplace_back(23, February, 2012);
    expectedHol.emplace_back(25, February, 2012);
    expectedHol.emplace_back(26, February, 2012);
    expectedHol.emplace_back(3, March, 2012);
    expectedHol.emplace_back(4, March, 2012);
    expectedHol.emplace_back(8, March, 2012);
    expectedHol.emplace_back(9, March, 2012);
    expectedHol.emplace_back(10, March, 2012);
    expectedHol.emplace_back(17, March, 2012);
    expectedHol.emplace_back(18, March, 2012);
    expectedHol.emplace_back(24, March, 2012);
    expectedHol.emplace_back(25, March, 2012);
    expectedHol.emplace_back(31, March, 2012);
    expectedHol.emplace_back(1, April, 2012);
    expectedHol.emplace_back(7, April, 2012);
    expectedHol.emplace_back(8, April, 2012);
    expectedHol.emplace_back(14, April, 2012);
    expectedHol.emplace_back(15, April, 2012);
    expectedHol.emplace_back(21, April, 2012);
    expectedHol.emplace_back(22, April, 2012);
    expectedHol.emplace_back(29, April, 2012);
    expectedHol.emplace_back(30, April, 2012);
    expectedHol.emplace_back(1, May, 2012);
    expectedHol.emplace_back(6, May, 2012);
    expectedHol.emplace_back(9, May, 2012);
    expectedHol.emplace_back(13, May, 2012);
    expectedHol.emplace_back(19, May, 2012);
    expectedHol.emplace_back(20, May, 2012);
    expectedHol.emplace_back(26, May, 2012);
    expectedHol.emplace_back(27, May, 2012);
    expectedHol.emplace_back(2, June, 2012);
    expectedHol.emplace_back(3, June, 2012);
    expectedHol.emplace_back(10, June, 2012);
    expectedHol.emplace_back(11, June, 2012);
    expectedHol.emplace_back(12, June, 2012);
    expectedHol.emplace_back(16, June, 2012);
    expectedHol.emplace_back(17, June, 2012);
    expectedHol.emplace_back(23, June, 2012);
    expectedHol.emplace_back(24, June, 2012);
    expectedHol.emplace_back(30, June, 2012);
    expectedHol.emplace_back(1, July, 2012);
    expectedHol.emplace_back(7, July, 2012);
    expectedHol.emplace_back(8, July, 2012);
    expectedHol.emplace_back(14, July, 2012);
    expectedHol.emplace_back(15, July, 2012);
    expectedHol.emplace_back(21, July, 2012);
    expectedHol.emplace_back(22, July, 2012);
    expectedHol.emplace_back(28, July, 2012);
    expectedHol.emplace_back(29, July, 2012);
    expectedHol.emplace_back(4, August, 2012);
    expectedHol.emplace_back(5, August, 2012);
    expectedHol.emplace_back(11, August, 2012);
    expectedHol.emplace_back(12, August, 2012);
    expectedHol.emplace_back(18, August, 2012);
    expectedHol.emplace_back(19, August, 2012);
    expectedHol.emplace_back(25, August, 2012);
    expectedHol.emplace_back(26, August, 2012);
    expectedHol.emplace_back(1, September, 2012);
    expectedHol.emplace_back(2, September, 2012);
    expectedHol.emplace_back(8, September, 2012);
    expectedHol.emplace_back(9, September, 2012);
    expectedHol.emplace_back(15, September, 2012);
    expectedHol.emplace_back(16, September, 2012);
    expectedHol.emplace_back(22, September, 2012);
    expectedHol.emplace_back(23, September, 2012);
    expectedHol.emplace_back(29, September, 2012);
    expectedHol.emplace_back(30, September, 2012);
    expectedHol.emplace_back(6, October, 2012);
    expectedHol.emplace_back(7, October, 2012);
    expectedHol.emplace_back(13, October, 2012);
    expectedHol.emplace_back(14, October, 2012);
    expectedHol.emplace_back(20, October, 2012);
    expectedHol.emplace_back(21, October, 2012);
    expectedHol.emplace_back(27, October, 2012);
    expectedHol.emplace_back(28, October, 2012);
    expectedHol.emplace_back(3, November, 2012);
    expectedHol.emplace_back(4, November, 2012);
    expectedHol.emplace_back(5, November, 2012);
    expectedHol.emplace_back(10, November, 2012);
    expectedHol.emplace_back(11, November, 2012);
    expectedHol.emplace_back(17, November, 2012);
    expectedHol.emplace_back(18, November, 2012);
    expectedHol.emplace_back(24, November, 2012);
    expectedHol.emplace_back(25, November, 2012);
    expectedHol.emplace_back(1, December, 2012);
    expectedHol.emplace_back(2, December, 2012);
    expectedHol.emplace_back(8, December, 2012);
    expectedHol.emplace_back(9, December, 2012);
    expectedHol.emplace_back(15, December, 2012);
    expectedHol.emplace_back(16, December, 2012);
    expectedHol.emplace_back(22, December, 2012);
    expectedHol.emplace_back(23, December, 2012);
    expectedHol.emplace_back(29, December, 2012);
    expectedHol.emplace_back(30, December, 2012);
    expectedHol.emplace_back(31, December, 2012);

    // exhaustive holiday list for the year 2013
    expectedHol.emplace_back(1, January, 2013);
    expectedHol.emplace_back(2, January, 2013);
    expectedHol.emplace_back(3, January, 2013);
    expectedHol.emplace_back(4, January, 2013);
    expectedHol.emplace_back(5, January, 2013);
    expectedHol.emplace_back(6, January, 2013);
    expectedHol.emplace_back(7, January, 2013);
    expectedHol.emplace_back(12, January, 2013);
    expectedHol.emplace_back(13, January, 2013);
    expectedHol.emplace_back(19, January, 2013);
    expectedHol.emplace_back(20, January, 2013);
    expectedHol.emplace_back(26, January, 2013);
    expectedHol.emplace_back(27, January, 2013);
    expectedHol.emplace_back(2, February, 2013);
    expectedHol.emplace_back(3, February, 2013);
    expectedHol.emplace_back(9, February, 2013);
    expectedHol.emplace_back(10, February, 2013);
    expectedHol.emplace_back(16, February, 2013);
    expectedHol.emplace_back(17, February, 2013);
    expectedHol.emplace_back(23, February, 2013);
    expectedHol.emplace_back(24, February, 2013);
    expectedHol.emplace_back(2, March, 2013);
    expectedHol.emplace_back(3, March, 2013);
    expectedHol.emplace_back(8, March, 2013);
    expectedHol.emplace_back(9, March, 2013);
    expectedHol.emplace_back(10, March, 2013);
    expectedHol.emplace_back(16, March, 2013);
    expectedHol.emplace_back(17, March, 2013);
    expectedHol.emplace_back(23, March, 2013);
    expectedHol.emplace_back(24, March, 2013);
    expectedHol.emplace_back(30, March, 2013);
    expectedHol.emplace_back(31, March, 2013);
    expectedHol.emplace_back(6, April, 2013);
    expectedHol.emplace_back(7, April, 2013);
    expectedHol.emplace_back(13, April, 2013);
    expectedHol.emplace_back(14, April, 2013);
    expectedHol.emplace_back(20, April, 2013);
    expectedHol.emplace_back(21, April, 2013);
    expectedHol.emplace_back(27, April, 2013);
    expectedHol.emplace_back(28, April, 2013);
    expectedHol.emplace_back(1, May, 2013);
    expectedHol.emplace_back(4, May, 2013);
    expectedHol.emplace_back(5, May, 2013);
    expectedHol.emplace_back(9, May, 2013);
    expectedHol.emplace_back(11, May, 2013);
    expectedHol.emplace_back(12, May, 2013);
    expectedHol.emplace_back(18, May, 2013);
    expectedHol.emplace_back(19, May, 2013);
    expectedHol.emplace_back(25, May, 2013);
    expectedHol.emplace_back(26, May, 2013);
    expectedHol.emplace_back(1, June, 2013);
    expectedHol.emplace_back(2, June, 2013);
    expectedHol.emplace_back(8, June, 2013);
    expectedHol.emplace_back(9, June, 2013);
    expectedHol.emplace_back(12, June, 2013);
    expectedHol.emplace_back(15, June, 2013);
    expectedHol.emplace_back(16, June, 2013);
    expectedHol.emplace_back(22, June, 2013);
    expectedHol.emplace_back(23, June, 2013);
    expectedHol.emplace_back(29, June, 2013);
    expectedHol.emplace_back(30, June, 2013);
    expectedHol.emplace_back(6, July, 2013);
    expectedHol.emplace_back(7, July, 2013);
    expectedHol.emplace_back(13, July, 2013);
    expectedHol.emplace_back(14, July, 2013);
    expectedHol.emplace_back(20, July, 2013);
    expectedHol.emplace_back(21, July, 2013);
    expectedHol.emplace_back(27, July, 2013);
    expectedHol.emplace_back(28, July, 2013);
    expectedHol.emplace_back(3, August, 2013);
    expectedHol.emplace_back(4, August, 2013);
    expectedHol.emplace_back(10, August, 2013);
    expectedHol.emplace_back(11, August, 2013);
    expectedHol.emplace_back(17, August, 2013);
    expectedHol.emplace_back(18, August, 2013);
    expectedHol.emplace_back(24, August, 2013);
    expectedHol.emplace_back(25, August, 2013);
    expectedHol.emplace_back(31, August, 2013);
    expectedHol.emplace_back(1, September, 2013);
    expectedHol.emplace_back(7, September, 2013);
    expectedHol.emplace_back(8, September, 2013);
    expectedHol.emplace_back(14, September, 2013);
    expectedHol.emplace_back(15, September, 2013);
    expectedHol.emplace_back(21, September, 2013);
    expectedHol.emplace_back(22, September, 2013);
    expectedHol.emplace_back(28, September, 2013);
    expectedHol.emplace_back(29, September, 2013);
    expectedHol.emplace_back(5, October, 2013);
    expectedHol.emplace_back(6, October, 2013);
    expectedHol.emplace_back(12, October, 2013);
    expectedHol.emplace_back(13, October, 2013);
    expectedHol.emplace_back(19, October, 2013);
    expectedHol.emplace_back(20, October, 2013);
    expectedHol.emplace_back(26, October, 2013);
    expectedHol.emplace_back(27, October, 2013);
    expectedHol.emplace_back(2, November, 2013);
    expectedHol.emplace_back(3, November, 2013);
    expectedHol.emplace_back(4, November, 2013);
    expectedHol.emplace_back(9, November, 2013);
    expectedHol.emplace_back(10, November, 2013);
    expectedHol.emplace_back(16, November, 2013);
    expectedHol.emplace_back(17, November, 2013);
    expectedHol.emplace_back(23, November, 2013);
    expectedHol.emplace_back(24, November, 2013);
    expectedHol.emplace_back(30, November, 2013);
    expectedHol.emplace_back(1, December, 2013);
    expectedHol.emplace_back(7, December, 2013);
    expectedHol.emplace_back(8, December, 2013);
    expectedHol.emplace_back(14, December, 2013);
    expectedHol.emplace_back(15, December, 2013);
    expectedHol.emplace_back(21, December, 2013);
    expectedHol.emplace_back(22, December, 2013);
    expectedHol.emplace_back(28, December, 2013);
    expectedHol.emplace_back(29, December, 2013);
    expectedHol.emplace_back(31, December, 2013);

    // exhaustive holiday list for the year 2014
    expectedHol.emplace_back(1, January, 2014);
    expectedHol.emplace_back(2, January, 2014);
    expectedHol.emplace_back(3, January, 2014);
    expectedHol.emplace_back(4, January, 2014);
    expectedHol.emplace_back(5, January, 2014);
    expectedHol.emplace_back(7, January, 2014);
    expectedHol.emplace_back(11, January, 2014);
    expectedHol.emplace_back(12, January, 2014);
    expectedHol.emplace_back(18, January, 2014);
    expectedHol.emplace_back(19, January, 2014);
    expectedHol.emplace_back(25, January, 2014);
    expectedHol.emplace_back(26, January, 2014);
    expectedHol.emplace_back(1, February, 2014);
    expectedHol.emplace_back(2, February, 2014);
    expectedHol.emplace_back(8, February, 2014);
    expectedHol.emplace_back(9, February, 2014);
    expectedHol.emplace_back(15, February, 2014);
    expectedHol.emplace_back(16, February, 2014);
    expectedHol.emplace_back(22, February, 2014);
    expectedHol.emplace_back(23, February, 2014);
    expectedHol.emplace_back(1, March, 2014);
    expectedHol.emplace_back(2, March, 2014);
    expectedHol.emplace_back(8, March, 2014);
    expectedHol.emplace_back(9, March, 2014);
    expectedHol.emplace_back(10, March, 2014);
    expectedHol.emplace_back(15, March, 2014);
    expectedHol.emplace_back(16, March, 2014);
    expectedHol.emplace_back(22, March, 2014);
    expectedHol.emplace_back(23, March, 2014);
    expectedHol.emplace_back(29, March, 2014);
    expectedHol.emplace_back(30, March, 2014);
    expectedHol.emplace_back(5, April, 2014);
    expectedHol.emplace_back(6, April, 2014);
    expectedHol.emplace_back(12, April, 2014);
    expectedHol.emplace_back(13, April, 2014);
    expectedHol.emplace_back(19, April, 2014);
    expectedHol.emplace_back(20, April, 2014);
    expectedHol.emplace_back(26, April, 2014);
    expectedHol.emplace_back(27, April, 2014);
    expectedHol.emplace_back(1, May, 2014);
    expectedHol.emplace_back(3, May, 2014);
    expectedHol.emplace_back(4, May, 2014);
    expectedHol.emplace_back(9, May, 2014);
    expectedHol.emplace_back(10, May, 2014);
    expectedHol.emplace_back(11, May, 2014);
    expectedHol.emplace_back(17, May, 2014);
    expectedHol.emplace_back(18, May, 2014);
    expectedHol.emplace_back(24, May, 2014);
    expectedHol.emplace_back(25, May, 2014);
    expectedHol.emplace_back(31, May, 2014);
    expectedHol.emplace_back(1, June, 2014);
    expectedHol.emplace_back(7, June, 2014);
    expectedHol.emplace_back(8, June, 2014);
    expectedHol.emplace_back(12, June, 2014);
    expectedHol.emplace_back(14, June, 2014);
    expectedHol.emplace_back(15, June, 2014);
    expectedHol.emplace_back(21, June, 2014);
    expectedHol.emplace_back(22, June, 2014);
    expectedHol.emplace_back(28, June, 2014);
    expectedHol.emplace_back(29, June, 2014);
    expectedHol.emplace_back(5, July, 2014);
    expectedHol.emplace_back(6, July, 2014);
    expectedHol.emplace_back(12, July, 2014);
    expectedHol.emplace_back(13, July, 2014);
    expectedHol.emplace_back(19, July, 2014);
    expectedHol.emplace_back(20, July, 2014);
    expectedHol.emplace_back(26, July, 2014);
    expectedHol.emplace_back(27, July, 2014);
    expectedHol.emplace_back(2, August, 2014);
    expectedHol.emplace_back(3, August, 2014);
    expectedHol.emplace_back(9, August, 2014);
    expectedHol.emplace_back(10, August, 2014);
    expectedHol.emplace_back(16, August, 2014);
    expectedHol.emplace_back(17, August, 2014);
    expectedHol.emplace_back(23, August, 2014);
    expectedHol.emplace_back(24, August, 2014);
    expectedHol.emplace_back(30, August, 2014);
    expectedHol.emplace_back(31, August, 2014);
    expectedHol.emplace_back(6, September, 2014);
    expectedHol.emplace_back(7, September, 2014);
    expectedHol.emplace_back(13, September, 2014);
    expectedHol.emplace_back(14, September, 2014);
    expectedHol.emplace_back(20, September, 2014);
    expectedHol.emplace_back(21, September, 2014);
    expectedHol.emplace_back(27, September, 2014);
    expectedHol.emplace_back(28, September, 2014);
    expectedHol.emplace_back(4, October, 2014);
    expectedHol.emplace_back(5, October, 2014);
    expectedHol.emplace_back(11, October, 2014);
    expectedHol.emplace_back(12, October, 2014);
    expectedHol.emplace_back(18, October, 2014);
    expectedHol.emplace_back(19, October, 2014);
    expectedHol.emplace_back(25, October, 2014);
    expectedHol.emplace_back(26, October, 2014);
    expectedHol.emplace_back(1, November, 2014);
    expectedHol.emplace_back(2, November, 2014);
    expectedHol.emplace_back(4, November, 2014);
    expectedHol.emplace_back(8, November, 2014);
    expectedHol.emplace_back(9, November, 2014);
    expectedHol.emplace_back(15, November, 2014);
    expectedHol.emplace_back(16, November, 2014);
    expectedHol.emplace_back(22, November, 2014);
    expectedHol.emplace_back(23, November, 2014);
    expectedHol.emplace_back(29, November, 2014);
    expectedHol.emplace_back(30, November, 2014);
    expectedHol.emplace_back(6, December, 2014);
    expectedHol.emplace_back(7, December, 2014);
    expectedHol.emplace_back(13, December, 2014);
    expectedHol.emplace_back(14, December, 2014);
    expectedHol.emplace_back(20, December, 2014);
    expectedHol.emplace_back(21, December, 2014);
    expectedHol.emplace_back(27, December, 2014);
    expectedHol.emplace_back(28, December, 2014);
    expectedHol.emplace_back(31, December, 2014);

    // exhaustive holiday list for the year 2015
    expectedHol.emplace_back(1, January, 2015);
    expectedHol.emplace_back(2, January, 2015);
    expectedHol.emplace_back(3, January, 2015);
    expectedHol.emplace_back(4, January, 2015);
    expectedHol.emplace_back(7, January, 2015);
    expectedHol.emplace_back(10, January, 2015);
    expectedHol.emplace_back(11, January, 2015);
    expectedHol.emplace_back(17, January, 2015);
    expectedHol.emplace_back(18, January, 2015);
    expectedHol.emplace_back(24, January, 2015);
    expectedHol.emplace_back(25, January, 2015);
    expectedHol.emplace_back(31, January, 2015);
    expectedHol.emplace_back(1, February, 2015);
    expectedHol.emplace_back(7, February, 2015);
    expectedHol.emplace_back(8, February, 2015);
    expectedHol.emplace_back(14, February, 2015);
    expectedHol.emplace_back(15, February, 2015);
    expectedHol.emplace_back(21, February, 2015);
    expectedHol.emplace_back(22, February, 2015);
    expectedHol.emplace_back(23, February, 2015);
    expectedHol.emplace_back(28, February, 2015);
    expectedHol.emplace_back(1, March, 2015);
    expectedHol.emplace_back(7, March, 2015);
    expectedHol.emplace_back(8, March, 2015);
    expectedHol.emplace_back(9, March, 2015);
    expectedHol.emplace_back(14, March, 2015);
    expectedHol.emplace_back(15, March, 2015);
    expectedHol.emplace_back(21, March, 2015);
    expectedHol.emplace_back(22, March, 2015);
    expectedHol.emplace_back(28, March, 2015);
    expectedHol.emplace_back(29, March, 2015);
    expectedHol.emplace_back(4, April, 2015);
    expectedHol.emplace_back(5, April, 2015);
    expectedHol.emplace_back(11, April, 2015);
    expectedHol.emplace_back(12, April, 2015);
    expectedHol.emplace_back(18, April, 2015);
    expectedHol.emplace_back(19, April, 2015);
    expectedHol.emplace_back(25, April, 2015);
    expectedHol.emplace_back(26, April, 2015);
    expectedHol.emplace_back(1, May, 2015);
    expectedHol.emplace_back(2, May, 2015);
    expectedHol.emplace_back(3, May, 2015);
    expectedHol.emplace_back(9, May, 2015);
    expectedHol.emplace_back(10, May, 2015);
    expectedHol.emplace_back(11, May, 2015);
    expectedHol.emplace_back(16, May, 2015);
    expectedHol.emplace_back(17, May, 2015);
    expectedHol.emplace_back(23, May, 2015);
    expectedHol.emplace_back(24, May, 2015);
    expectedHol.emplace_back(30, May, 2015);
    expectedHol.emplace_back(31, May, 2015);
    expectedHol.emplace_back(6, June, 2015);
    expectedHol.emplace_back(7, June, 2015);
    expectedHol.emplace_back(12, June, 2015);
    expectedHol.emplace_back(13, June, 2015);
    expectedHol.emplace_back(14, June, 2015);
    expectedHol.emplace_back(20, June, 2015);
    expectedHol.emplace_back(21, June, 2015);
    expectedHol.emplace_back(27, June, 2015);
    expectedHol.emplace_back(28, June, 2015);
    expectedHol.emplace_back(4, July, 2015);
    expectedHol.emplace_back(5, July, 2015);
    expectedHol.emplace_back(11, July, 2015);
    expectedHol.emplace_back(12, July, 2015);
    expectedHol.emplace_back(18, July, 2015);
    expectedHol.emplace_back(19, July, 2015);
    expectedHol.emplace_back(25, July, 2015);
    expectedHol.emplace_back(26, July, 2015);
    expectedHol.emplace_back(1, August, 2015);
    expectedHol.emplace_back(2, August, 2015);
    expectedHol.emplace_back(8, August, 2015);
    expectedHol.emplace_back(9, August, 2015);
    expectedHol.emplace_back(15, August, 2015);
    expectedHol.emplace_back(16, August, 2015);
    expectedHol.emplace_back(22, August, 2015);
    expectedHol.emplace_back(23, August, 2015);
    expectedHol.emplace_back(29, August, 2015);
    expectedHol.emplace_back(30, August, 2015);
    expectedHol.emplace_back(5, September, 2015);
    expectedHol.emplace_back(6, September, 2015);
    expectedHol.emplace_back(12, September, 2015);
    expectedHol.emplace_back(13, September, 2015);
    expectedHol.emplace_back(19, September, 2015);
    expectedHol.emplace_back(20, September, 2015);
    expectedHol.emplace_back(26, September, 2015);
    expectedHol.emplace_back(27, September, 2015);
    expectedHol.emplace_back(3, October, 2015);
    expectedHol.emplace_back(4, October, 2015);
    expectedHol.emplace_back(10, October, 2015);
    expectedHol.emplace_back(11, October, 2015);
    expectedHol.emplace_back(17, October, 2015);
    expectedHol.emplace_back(18, October, 2015);
    expectedHol.emplace_back(24, October, 2015);
    expectedHol.emplace_back(25, October, 2015);
    expectedHol.emplace_back(31, October, 2015);
    expectedHol.emplace_back(1, November, 2015);
    expectedHol.emplace_back(4, November, 2015);
    expectedHol.emplace_back(7, November, 2015);
    expectedHol.emplace_back(8, November, 2015);
    expectedHol.emplace_back(14, November, 2015);
    expectedHol.emplace_back(15, November, 2015);
    expectedHol.emplace_back(21, November, 2015);
    expectedHol.emplace_back(22, November, 2015);
    expectedHol.emplace_back(28, November, 2015);
    expectedHol.emplace_back(29, November, 2015);
    expectedHol.emplace_back(5, December, 2015);
    expectedHol.emplace_back(6, December, 2015);
    expectedHol.emplace_back(12, December, 2015);
    expectedHol.emplace_back(13, December, 2015);
    expectedHol.emplace_back(19, December, 2015);
    expectedHol.emplace_back(20, December, 2015);
    expectedHol.emplace_back(26, December, 2015);
    expectedHol.emplace_back(27, December, 2015);
    expectedHol.emplace_back(31, December, 2015);

    // exhaustive holiday list for the year 2016
    expectedHol.emplace_back(1, January, 2016);
    expectedHol.emplace_back(2, January, 2016);
    expectedHol.emplace_back(3, January, 2016);
    expectedHol.emplace_back(7, January, 2016);
    expectedHol.emplace_back(8, January, 2016);
    expectedHol.emplace_back(9, January, 2016);
    expectedHol.emplace_back(10, January, 2016);
    expectedHol.emplace_back(16, January, 2016);
    expectedHol.emplace_back(17, January, 2016);
    expectedHol.emplace_back(23, January, 2016);
    expectedHol.emplace_back(24, January, 2016);
    expectedHol.emplace_back(30, January, 2016);
    expectedHol.emplace_back(31, January, 2016);
    expectedHol.emplace_back(6, February, 2016);
    expectedHol.emplace_back(7, February, 2016);
    expectedHol.emplace_back(13, February, 2016);
    expectedHol.emplace_back(14, February, 2016);
    expectedHol.emplace_back(21, February, 2016);
    expectedHol.emplace_back(23, February, 2016);
    expectedHol.emplace_back(27, February, 2016);
    expectedHol.emplace_back(28, February, 2016);
    expectedHol.emplace_back(5, March, 2016);
    expectedHol.emplace_back(6, March, 2016);
    expectedHol.emplace_back(8, March, 2016);
    expectedHol.emplace_back(12, March, 2016);
    expectedHol.emplace_back(13, March, 2016);
    expectedHol.emplace_back(19, March, 2016);
    expectedHol.emplace_back(20, March, 2016);
    expectedHol.emplace_back(26, March, 2016);
    expectedHol.emplace_back(27, March, 2016);
    expectedHol.emplace_back(2, April, 2016);
    expectedHol.emplace_back(3, April, 2016);
    expectedHol.emplace_back(9, April, 2016);
    expectedHol.emplace_back(10, April, 2016);
    expectedHol.emplace_back(16, April, 2016);
    expectedHol.emplace_back(17, April, 2016);
    expectedHol.emplace_back(23, April, 2016);
    expectedHol.emplace_back(24, April, 2016);
    expectedHol.emplace_back(30, April, 2016);
    expectedHol.emplace_back(1, May, 2016);
    expectedHol.emplace_back(2, May, 2016);
    expectedHol.emplace_back(3, May, 2016);
    expectedHol.emplace_back(7, May, 2016);
    expectedHol.emplace_back(8, May, 2016);
    expectedHol.emplace_back(9, May, 2016);
    expectedHol.emplace_back(14, May, 2016);
    expectedHol.emplace_back(15, May, 2016);
    expectedHol.emplace_back(21, May, 2016);
    expectedHol.emplace_back(22, May, 2016);
    expectedHol.emplace_back(28, May, 2016);
    expectedHol.emplace_back(29, May, 2016);
    expectedHol.emplace_back(4, June, 2016);
    expectedHol.emplace_back(5, June, 2016);
    expectedHol.emplace_back(11, June, 2016);
    expectedHol.emplace_back(12, June, 2016);
    expectedHol.emplace_back(13, June, 2016);
    expectedHol.emplace_back(18, June, 2016);
    expectedHol.emplace_back(19, June, 2016);
    expectedHol.emplace_back(25, June, 2016);
    expectedHol.emplace_back(26, June, 2016);
    expectedHol.emplace_back(2, July, 2016);
    expectedHol.emplace_back(3, July, 2016);
    expectedHol.emplace_back(9, July, 2016);
    expectedHol.emplace_back(10, July, 2016);
    expectedHol.emplace_back(16, July, 2016);
    expectedHol.emplace_back(17, July, 2016);
    expectedHol.emplace_back(23, July, 2016);
    expectedHol.emplace_back(24, July, 2016);
    expectedHol.emplace_back(30, July, 2016);
    expectedHol.emplace_back(31, July, 2016);
    expectedHol.emplace_back(6, August, 2016);
    expectedHol.emplace_back(7, August, 2016);
    expectedHol.emplace_back(13, August, 2016);
    expectedHol.emplace_back(14, August, 2016);
    expectedHol.emplace_back(20, August, 2016);
    expectedHol.emplace_back(21, August, 2016);
    expectedHol.emplace_back(27, August, 2016);
    expectedHol.emplace_back(28, August, 2016);
    expectedHol.emplace_back(3, September, 2016);
    expectedHol.emplace_back(4, September, 2016);
    expectedHol.emplace_back(10, September, 2016);
    expectedHol.emplace_back(11, September, 2016);
    expectedHol.emplace_back(17, September, 2016);
    expectedHol.emplace_back(18, September, 2016);
    expectedHol.emplace_back(24, September, 2016);
    expectedHol.emplace_back(25, September, 2016);
    expectedHol.emplace_back(1, October, 2016);
    expectedHol.emplace_back(2, October, 2016);
    expectedHol.emplace_back(8, October, 2016);
    expectedHol.emplace_back(9, October, 2016);
    expectedHol.emplace_back(15, October, 2016);
    expectedHol.emplace_back(16, October, 2016);
    expectedHol.emplace_back(22, October, 2016);
    expectedHol.emplace_back(23, October, 2016);
    expectedHol.emplace_back(29, October, 2016);
    expectedHol.emplace_back(30, October, 2016);
    expectedHol.emplace_back(4, November, 2016);
    expectedHol.emplace_back(5, November, 2016);
    expectedHol.emplace_back(6, November, 2016);
    expectedHol.emplace_back(12, November, 2016);
    expectedHol.emplace_back(13, November, 2016);
    expectedHol.emplace_back(19, November, 2016);
    expectedHol.emplace_back(20, November, 2016);
    expectedHol.emplace_back(26, November, 2016);
    expectedHol.emplace_back(27, November, 2016);
    expectedHol.emplace_back(3, December, 2016);
    expectedHol.emplace_back(4, December, 2016);
    expectedHol.emplace_back(10, December, 2016);
    expectedHol.emplace_back(11, December, 2016);
    expectedHol.emplace_back(17, December, 2016);
    expectedHol.emplace_back(18, December, 2016);
    expectedHol.emplace_back(24, December, 2016);
    expectedHol.emplace_back(25, December, 2016);
    expectedHol.emplace_back(30, December, 2016);
    expectedHol.emplace_back(31, December, 2016);

    Calendar c = Russia(Russia::MOEX);
    checkHolidays(c.holidayList(Date(1, January, 2012), Date(31, December, 2016), true), expectedHol);
}

BOOST_AUTO_TEST_CASE(testBrazil)
{
    BOOST_TEST_MESSAGE("Testing Brazil holiday list...");

    std::vector<Date> expectedHol;

    // expectedHol.push_back(Date(1,January,2005)); // Saturday
    expectedHol.emplace_back(7, February, 2005);
    expectedHol.emplace_back(8, February, 2005);
    expectedHol.emplace_back(25, March, 2005);
    expectedHol.emplace_back(21, April, 2005);
    // expectedHol.push_back(Date(1,May,2005)); // Sunday
    expectedHol.emplace_back(26, May, 2005);
    expectedHol.emplace_back(7, September, 2005);
    expectedHol.emplace_back(12, October, 2005);
    expectedHol.emplace_back(2, November, 2005);
    expectedHol.emplace_back(15, November, 2005);
    // expectedHol.push_back(Date(25,December,2005)); // Sunday

    // expectedHol.push_back(Date(1,January,2006)); // Sunday
    expectedHol.emplace_back(27, February, 2006);
    expectedHol.emplace_back(28, February, 2006);
    expectedHol.emplace_back(14, April, 2006);
    expectedHol.emplace_back(21, April, 2006);
    expectedHol.emplace_back(1, May, 2006);
    expectedHol.emplace_back(15, June, 2006);
    expectedHol.emplace_back(7, September, 2006);
    expectedHol.emplace_back(12, October, 2006);
    expectedHol.emplace_back(2, November, 2006);
    expectedHol.emplace_back(15, November, 2006);
    expectedHol.emplace_back(25, December, 2006);

    Calendar c = Brazil();
    checkHolidays(c.holidayList(Date(1, January, 2005), Date(31, December, 2006)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testDenmark)
{

    BOOST_TEST_MESSAGE("Testing Denmark holiday list...");

    std::vector<Date> expectedHol;
    expectedHol.emplace_back(1, January, 2020);
    expectedHol.emplace_back(9, April, 2020);
    expectedHol.emplace_back(10, April, 2020);
    expectedHol.emplace_back(13, April, 2020);
    expectedHol.emplace_back(8, May, 2020);
    expectedHol.emplace_back(21, May, 2020);
    expectedHol.emplace_back(22, May, 2020);
    expectedHol.emplace_back(1, June, 2020);
    expectedHol.emplace_back(5, June, 2020);
    expectedHol.emplace_back(24, December, 2020);
    expectedHol.emplace_back(25, December, 2020);
    // Saturday: expectedHol.emplace_back(26, December, 2020);
    expectedHol.emplace_back(31, December, 2020);

    expectedHol.emplace_back(1, January, 2021);
    expectedHol.emplace_back(1, April, 2021);
    expectedHol.emplace_back(2, April, 2021);
    expectedHol.emplace_back(5, April, 2021);
    expectedHol.emplace_back(30, April, 2021);
    expectedHol.emplace_back(13, May, 2021);
    expectedHol.emplace_back(14, May, 2021);
    expectedHol.emplace_back(24, May, 2021);
    // Saturday: expectedHol.emplace_back(5, June, 2021);
    expectedHol.emplace_back(24, December, 2021);
    // Saturday: expectedHol.emplace_back(25, December, 2021);
    // Sunday: expectedHol.emplace_back(26, December, 2021);
    expectedHol.emplace_back(31, December, 2021);

    // Saturday: expectedHol.emplace_back(1, January, 2022);
    expectedHol.emplace_back(14, April, 2022);
    expectedHol.emplace_back(15, April, 2022);
    expectedHol.emplace_back(18, April, 2022);
    expectedHol.emplace_back(13, May, 2022);
    expectedHol.emplace_back(26, May, 2022);
    expectedHol.emplace_back(27, May, 2022);
    // Sunday: expectedHol.emplace_back(5, June, 2022);
    expectedHol.emplace_back(6, June, 2022);
    // Saturday: expectedHol.emplace_back(24, December, 2022);
    // Sunday: expectedHol.emplace_back(25, December, 2022);
    expectedHol.emplace_back(26, December, 2022);
    // Saturday: expectedHol.emplace_back(31, December, 2022);

    Calendar c = Denmark();
    checkHolidays(c.holidayList(Date(1, January, 2020), Date(31, December, 2022)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testSouthKoreanSettlement)
{
    BOOST_TEST_MESSAGE("Testing South-Korean settlement holiday list...");

    std::vector<Date> expectedHol;
    expectedHol.emplace_back(1, January, 2004);
    expectedHol.emplace_back(21, January, 2004);
    expectedHol.emplace_back(22, January, 2004);
    expectedHol.emplace_back(23, January, 2004);
    expectedHol.emplace_back(1, March, 2004);
    expectedHol.emplace_back(5, April, 2004);
    expectedHol.emplace_back(15, April, 2004); // election day
    //    expectedHol.push_back(Date(1,May,2004)); // Saturday
    expectedHol.emplace_back(5, May, 2004);
    expectedHol.emplace_back(26, May, 2004);
    //    expectedHol.push_back(Date(6,June,2004)); // Sunday
    //    expectedHol.push_back(Date(17,July,2004)); // Saturday
    //    expectedHol.push_back(Date(15,August,2004)); // Sunday
    expectedHol.emplace_back(27, September, 2004);
    expectedHol.emplace_back(28, September, 2004);
    expectedHol.emplace_back(29, September, 2004);
    //    expectedHol.push_back(Date(3,October,2004)); // Sunday
    //    expectedHol.push_back(Date(25,December,2004)); // Saturday

    //    expectedHol.push_back(Date(1,January,2005)); // Saturday
    expectedHol.emplace_back(8, February, 2005);
    expectedHol.emplace_back(9, February, 2005);
    expectedHol.emplace_back(10, February, 2005);
    expectedHol.emplace_back(1, March, 2005);
    expectedHol.emplace_back(5, April, 2005);
    expectedHol.emplace_back(5, May, 2005);
    //    expectedHol.push_back(Date(15,May,2005)); // Sunday
    expectedHol.emplace_back(6, June, 2005);
    //    expectedHol.push_back(Date(17,July,2005)); // Sunday
    expectedHol.emplace_back(15, August, 2005);
    //    expectedHol.push_back(Date(17,September,2005)); // Saturday
    //    expectedHol.push_back(Date(18,September,2005)); // Sunday
    expectedHol.emplace_back(19, September, 2005);
    expectedHol.emplace_back(3, October, 2005);
    //    expectedHol.push_back(Date(25,December,2005)); // Sunday

    //    expectedHol.push_back(Date(1,January,2006)); // Sunday
    //    expectedHol.push_back(Date(28,January,2006)); // Saturday
    //    expectedHol.push_back(Date(29,January,2006)); // Sunday
    expectedHol.emplace_back(30, January, 2006);
    expectedHol.emplace_back(1, March, 2006);
    expectedHol.emplace_back(1, May, 2006);
    expectedHol.emplace_back(5, May, 2006);
    expectedHol.emplace_back(31, May, 2006); // election
    expectedHol.emplace_back(6, June, 2006);
    expectedHol.emplace_back(17, July, 2006);
    expectedHol.emplace_back(15, August, 2006);
    expectedHol.emplace_back(3, October, 2006);
    expectedHol.emplace_back(5, October, 2006);
    expectedHol.emplace_back(6, October, 2006);
    //    expectedHol.push_back(Date(7,October,2006)); // Saturday
    expectedHol.emplace_back(25, December, 2006);

    expectedHol.emplace_back(1, January, 2007);
    //    expectedHol.push_back(Date(17,February,2007)); // Saturday
    //    expectedHol.push_back(Date(18,February,2007)); // Sunday
    expectedHol.emplace_back(19, February, 2007);
    expectedHol.emplace_back(1, March, 2007);
    expectedHol.emplace_back(1, May, 2007);
    //    expectedHol.push_back(Date(5,May,2007)); // Saturday
    expectedHol.emplace_back(24, May, 2007);
    expectedHol.emplace_back(6, June, 2007);
    expectedHol.emplace_back(17, July, 2007);
    expectedHol.emplace_back(15, August, 2007);
    expectedHol.emplace_back(24, September, 2007);
    expectedHol.emplace_back(25, September, 2007);
    expectedHol.emplace_back(26, September, 2007);
    expectedHol.emplace_back(3, October, 2007);
    expectedHol.emplace_back(19, December, 2007); // election
    expectedHol.emplace_back(25, December, 2007);
    expectedHol.emplace_back(1, January, 2008);
    expectedHol.emplace_back(6, February, 2008);
    expectedHol.emplace_back(7, February, 2008);
    expectedHol.emplace_back(8, February, 2008);
    expectedHol.emplace_back(9, April, 2008);
    expectedHol.emplace_back(1, May, 2008);
    expectedHol.emplace_back(5, May, 2008);
    expectedHol.emplace_back(12, May, 2008);
    expectedHol.emplace_back(6, June, 2008);
    expectedHol.emplace_back(15, August, 2008);
    expectedHol.emplace_back(15, September, 2008);
    expectedHol.emplace_back(3, October, 2008);
    expectedHol.emplace_back(25, December, 2008);
    expectedHol.emplace_back(1, January, 2009);
    expectedHol.emplace_back(26, January, 2009);
    expectedHol.emplace_back(27, January, 2009);
    expectedHol.emplace_back(1, May, 2009);
    expectedHol.emplace_back(5, May, 2009);
    expectedHol.emplace_back(2, October, 2009);
    expectedHol.emplace_back(25, December, 2009);
    expectedHol.emplace_back(1, January, 2010);
    expectedHol.emplace_back(15, February, 2010);
    expectedHol.emplace_back(1, March, 2010);
    expectedHol.emplace_back(5, May, 2010);
    expectedHol.emplace_back(21, May, 2010);
    expectedHol.emplace_back(2, June, 2010);
    expectedHol.emplace_back(21, September, 2010);
    expectedHol.emplace_back(22, September, 2010);
    expectedHol.emplace_back(23, September, 2010);
    expectedHol.emplace_back(2, February, 2011);
    expectedHol.emplace_back(3, February, 2011);
    expectedHol.emplace_back(4, February, 2011);
    expectedHol.emplace_back(1, March, 2011);
    expectedHol.emplace_back(5, May, 2011);
    expectedHol.emplace_back(10, May, 2011);
    expectedHol.emplace_back(6, June, 2011);
    expectedHol.emplace_back(15, August, 2011);
    expectedHol.emplace_back(12, September, 2011);
    expectedHol.emplace_back(13, September, 2011);
    expectedHol.emplace_back(3, October, 2011);
    expectedHol.emplace_back(23, January, 2012);
    expectedHol.emplace_back(24, January, 2012);
    expectedHol.emplace_back(1, March, 2012);
    expectedHol.emplace_back(11, April, 2012);
    expectedHol.emplace_back(1, May, 2012);
    expectedHol.emplace_back(28, May, 2012);
    expectedHol.emplace_back(6, June, 2012);
    expectedHol.emplace_back(15, August, 2012);
    expectedHol.emplace_back(1, October, 2012);
    expectedHol.emplace_back(3, October, 2012);
    expectedHol.emplace_back(19, December, 2012);
    expectedHol.emplace_back(25, December, 2012);
    expectedHol.emplace_back(1, January, 2013);
    expectedHol.emplace_back(11, February, 2013);
    expectedHol.emplace_back(1, March, 2013);
    expectedHol.emplace_back(1, May, 2013);
    expectedHol.emplace_back(17, May, 2013);
    expectedHol.emplace_back(6, June, 2013);
    expectedHol.emplace_back(15, August, 2013);
    expectedHol.emplace_back(18, September, 2013);
    expectedHol.emplace_back(19, September, 2013);
    expectedHol.emplace_back(20, September, 2013);
    expectedHol.emplace_back(3, October, 2013);
    expectedHol.emplace_back(9, October, 2013);
    expectedHol.emplace_back(25, December, 2013);
    expectedHol.emplace_back(1, January, 2014);
    expectedHol.emplace_back(30, January, 2014);
    expectedHol.emplace_back(31, January, 2014);
    expectedHol.emplace_back(1, May, 2014);
    expectedHol.emplace_back(5, May, 2014);
    expectedHol.emplace_back(6, May, 2014);
    expectedHol.emplace_back(4, June, 2014);
    expectedHol.emplace_back(6, June, 2014);
    expectedHol.emplace_back(15, August, 2014);
    expectedHol.emplace_back(8, September, 2014);
    expectedHol.emplace_back(9, September, 2014);
    expectedHol.emplace_back(10, September, 2014);
    expectedHol.emplace_back(3, October, 2014);
    expectedHol.emplace_back(9, October, 2014);
    expectedHol.emplace_back(25, December, 2014);
    expectedHol.emplace_back(1, January, 2015);
    expectedHol.emplace_back(18, February, 2015);
    expectedHol.emplace_back(19, February, 2015);
    expectedHol.emplace_back(20, February, 2015);
    expectedHol.emplace_back(1, May, 2015);
    expectedHol.emplace_back(5, May, 2015);
    expectedHol.emplace_back(25, May, 2015);
    expectedHol.emplace_back(14, August, 2015);
    expectedHol.emplace_back(28, September, 2015);
    expectedHol.emplace_back(29, September, 2015);
    expectedHol.emplace_back(9, October, 2015);
    expectedHol.emplace_back(25, December, 2015);
    expectedHol.emplace_back(1, January, 2016);
    expectedHol.emplace_back(8, February, 2016);
    expectedHol.emplace_back(9, February, 2016);
    expectedHol.emplace_back(10, February, 2016);
    expectedHol.emplace_back(1, March, 2016);
    expectedHol.emplace_back(13, April, 2016);
    expectedHol.emplace_back(5, May, 2016);
    expectedHol.emplace_back(6, May, 2016);
    expectedHol.emplace_back(6, June, 2016);
    expectedHol.emplace_back(15, August, 2016);
    expectedHol.emplace_back(14, September, 2016);
    expectedHol.emplace_back(15, September, 2016);
    expectedHol.emplace_back(16, September, 2016);
    expectedHol.emplace_back(3, October, 2016);
    expectedHol.emplace_back(27, January, 2017);
    expectedHol.emplace_back(30, January, 2017);
    expectedHol.emplace_back(1, March, 2017);
    expectedHol.emplace_back(1, May, 2017);
    expectedHol.emplace_back(3, May, 2017);
    expectedHol.emplace_back(5, May, 2017);
    expectedHol.emplace_back(9, May, 2017);
    expectedHol.emplace_back(6, June, 2017);
    expectedHol.emplace_back(15, August, 2017);
    expectedHol.emplace_back(2, October, 2017);
    expectedHol.emplace_back(3, October, 2017);
    expectedHol.emplace_back(4, October, 2017);
    expectedHol.emplace_back(5, October, 2017);
    expectedHol.emplace_back(6, October, 2017);
    expectedHol.emplace_back(9, October, 2017);
    expectedHol.emplace_back(25, December, 2017);
    expectedHol.emplace_back(1, January, 2018);
    expectedHol.emplace_back(15, February, 2018);
    expectedHol.emplace_back(16, February, 2018);
    expectedHol.emplace_back(1, March, 2018);
    expectedHol.emplace_back(1, May, 2018);
    expectedHol.emplace_back(7, May, 2018);
    expectedHol.emplace_back(22, May, 2018);
    expectedHol.emplace_back(6, June, 2018);
    expectedHol.emplace_back(13, June, 2018);
    expectedHol.emplace_back(15, August, 2018);
    expectedHol.emplace_back(24, September, 2018);
    expectedHol.emplace_back(25, September, 2018);
    expectedHol.emplace_back(26, September, 2018);
    expectedHol.emplace_back(3, October, 2018);
    expectedHol.emplace_back(9, October, 2018);
    expectedHol.emplace_back(25, December, 2018);
    expectedHol.emplace_back(1, January, 2019);
    expectedHol.emplace_back(4, February, 2019);
    expectedHol.emplace_back(5, February, 2019);
    expectedHol.emplace_back(6, February, 2019);
    expectedHol.emplace_back(1, March, 2019);
    expectedHol.emplace_back(1, May, 2019);
    expectedHol.emplace_back(6, May, 2019);
    expectedHol.emplace_back(6, June, 2019);
    expectedHol.emplace_back(15, August, 2019);
    expectedHol.emplace_back(12, September, 2019);
    expectedHol.emplace_back(13, September, 2019);
    expectedHol.emplace_back(3, October, 2019);
    expectedHol.emplace_back(9, October, 2019);
    expectedHol.emplace_back(25, December, 2019);
    expectedHol.emplace_back(1, January, 2020);
    expectedHol.emplace_back(24, January, 2020);
    expectedHol.emplace_back(27, January, 2020);
    expectedHol.emplace_back(15, April, 2020);
    expectedHol.emplace_back(30, April, 2020);
    expectedHol.emplace_back(1, May, 2020);
    expectedHol.emplace_back(5, May, 2020);
    expectedHol.emplace_back(17, August, 2020);
    expectedHol.emplace_back(30, September, 2020);
    expectedHol.emplace_back(1, October, 2020);
    expectedHol.emplace_back(2, October, 2020);
    expectedHol.emplace_back(9, October, 2020);
    expectedHol.emplace_back(25, December, 2020);
    expectedHol.emplace_back(1, January, 2021);
    expectedHol.emplace_back(11, February, 2021);
    expectedHol.emplace_back(12, February, 2021);
    expectedHol.emplace_back(1, March, 2021);
    expectedHol.emplace_back(5, May, 2021);
    expectedHol.emplace_back(19, May, 2021);
    expectedHol.emplace_back(16, August, 2021);
    expectedHol.emplace_back(20, September, 2021);
    expectedHol.emplace_back(21, September, 2021);
    expectedHol.emplace_back(22, September, 2021);
    expectedHol.emplace_back(4, October, 2021);
    expectedHol.emplace_back(11, October, 2021);
    expectedHol.emplace_back(31, January, 2022);
    expectedHol.emplace_back(1, February, 2022);
    expectedHol.emplace_back(2, February, 2022);
    expectedHol.emplace_back(1, March, 2022);
    expectedHol.emplace_back(9, March, 2022);
    expectedHol.emplace_back(5, May, 2022);
    expectedHol.emplace_back(1, June, 2022);
    expectedHol.emplace_back(6, June, 2022);
    expectedHol.emplace_back(15, August, 2022);
    expectedHol.emplace_back(9, September, 2022);
    expectedHol.emplace_back(12, September, 2022);
    expectedHol.emplace_back(3, October, 2022);
    expectedHol.emplace_back(10, October, 2022);
    // expectedHol.emplace_back(1, January, 2023);    // Sunday
    // expectedHol.emplace_back(21, January, 2023);    // Saturday
    expectedHol.emplace_back(23, January, 2023);
    expectedHol.emplace_back(24, January, 2023);
    expectedHol.emplace_back(1, March, 2023);
    expectedHol.emplace_back(1, May, 2023);
    expectedHol.emplace_back(5, May, 2023);
    expectedHol.emplace_back(29, May, 2023);
    expectedHol.emplace_back(6, June, 2023);
    expectedHol.emplace_back(15, August, 2023);
    expectedHol.emplace_back(28, September, 2023);
    expectedHol.emplace_back(29, September, 2023);
    // expectedHol.emplace_back(30, September, 2023);    // Saturday
    expectedHol.emplace_back(2, October, 2023);
    expectedHol.emplace_back(3, October, 2023);
    expectedHol.emplace_back(9, October, 2023);
    expectedHol.emplace_back(25, December, 2023);
    expectedHol.emplace_back(1, January, 2024);
    expectedHol.emplace_back(9, February, 2024);
    // expectedHol.emplace_back(10, February, 2024);    // Saturday
    expectedHol.emplace_back(12, February, 2024);
    expectedHol.emplace_back(1, March, 2024);
    expectedHol.emplace_back(10, April, 2024);
    expectedHol.emplace_back(1, May, 2024);
    expectedHol.emplace_back(6, May, 2024);
    expectedHol.emplace_back(15, May, 2024);
    expectedHol.emplace_back(6, June, 2024);
    expectedHol.emplace_back(15, August, 2024);
    expectedHol.emplace_back(16, September, 2024);
    expectedHol.emplace_back(17, September, 2024);
    expectedHol.emplace_back(18, September, 2024);
    expectedHol.emplace_back(1, October, 2024);
    expectedHol.emplace_back(3, October, 2024);
    expectedHol.emplace_back(9, October, 2024);
    expectedHol.emplace_back(25, December, 2024);
    expectedHol.emplace_back(1, January, 2025);
    expectedHol.emplace_back(27, January, 2025);
    expectedHol.emplace_back(28, January, 2025);
    expectedHol.emplace_back(29, January, 2025);
    expectedHol.emplace_back(30, January, 2025);
    expectedHol.emplace_back(3, March, 2025);
    expectedHol.emplace_back(1, May, 2025);
    expectedHol.emplace_back(5, May, 2025);
    expectedHol.emplace_back(6, May, 2025);
    expectedHol.emplace_back(3, June, 2025);
    expectedHol.emplace_back(6, June, 2025);
    expectedHol.emplace_back(15, August, 2025);
    expectedHol.emplace_back(3, October, 2025);
    expectedHol.emplace_back(6, October, 2025);
    expectedHol.emplace_back(7, October, 2025);
    expectedHol.emplace_back(8, October, 2025);
    expectedHol.emplace_back(9, October, 2025);
    expectedHol.emplace_back(25, December, 2025);
    expectedHol.emplace_back(1, January, 2026);
    expectedHol.emplace_back(16, February, 2026);
    expectedHol.emplace_back(17, February, 2026);
    expectedHol.emplace_back(18, February, 2026);
    expectedHol.emplace_back(2, March, 2026);
    expectedHol.emplace_back(1, May, 2026);
    expectedHol.emplace_back(5, May, 2026);
    expectedHol.emplace_back(25, May, 2026);
    expectedHol.emplace_back(3, June, 2026);
    // expectedHol.emplace_back(6, June, 2026);    // Saturday
    expectedHol.emplace_back(17, July, 2026);
    expectedHol.emplace_back(17, August, 2026);
    expectedHol.emplace_back(24, September, 2026);
    expectedHol.emplace_back(25, September, 2026);
    // expectedHol.emplace_back(26, September, 2026);    // Saturday
    expectedHol.emplace_back(5, October, 2026);
    expectedHol.emplace_back(9, October, 2026);
    expectedHol.emplace_back(25, December, 2026);
    expectedHol.emplace_back(1, January, 2027);
    // expectedHol.emplace_back(6, February, 2027);    // Saturday
    expectedHol.emplace_back(8, February, 2027);
    expectedHol.emplace_back(9, February, 2027);
    expectedHol.emplace_back(1, March, 2027);
    // expectedHol.emplace_back(1, May, 2027);    // Saturday
    expectedHol.emplace_back(3, May, 2027);
    expectedHol.emplace_back(5, May, 2027);
    expectedHol.emplace_back(13, May, 2027);
    // expectedHol.emplace_back(6, June, 2027);    // Sunday
    // expectedHol.emplace_back(17, July, 2027);    // Saturday
    expectedHol.emplace_back(19, July, 2027);
    expectedHol.emplace_back(16, August, 2027);
    expectedHol.emplace_back(14, September, 2027);
    expectedHol.emplace_back(15, September, 2027);
    expectedHol.emplace_back(16, September, 2027);
    expectedHol.emplace_back(4, October, 2027);
    expectedHol.emplace_back(11, October, 2027);
    expectedHol.emplace_back(27, December, 2027);
    // expectedHol.emplace_back(1, January, 2028);    // Saturday
    expectedHol.emplace_back(26, January, 2028);
    expectedHol.emplace_back(27, January, 2028);
    expectedHol.emplace_back(28, January, 2028);
    expectedHol.emplace_back(1, March, 2028);
    expectedHol.emplace_back(12, April, 2028);
    expectedHol.emplace_back(1, May, 2028);
    expectedHol.emplace_back(2, May, 2028);
    expectedHol.emplace_back(5, May, 2028);
    expectedHol.emplace_back(6, June, 2028);
    expectedHol.emplace_back(17, July, 2028);
    expectedHol.emplace_back(15, August, 2028);
    expectedHol.emplace_back(2, October, 2028);
    expectedHol.emplace_back(3, October, 2028);
    expectedHol.emplace_back(4, October, 2028);
    expectedHol.emplace_back(5, October, 2028);
    expectedHol.emplace_back(9, October, 2028);
    expectedHol.emplace_back(25, December, 2028);
    expectedHol.emplace_back(1, January, 2029);
    expectedHol.emplace_back(12, February, 2029);
    expectedHol.emplace_back(13, February, 2029);
    expectedHol.emplace_back(14, February, 2029);
    expectedHol.emplace_back(1, March, 2029);
    expectedHol.emplace_back(1, May, 2029);
    expectedHol.emplace_back(7, May, 2029);
    expectedHol.emplace_back(21, May, 2029);
    expectedHol.emplace_back(6, June, 2029);
    expectedHol.emplace_back(17, July, 2029);
    expectedHol.emplace_back(15, August, 2029);
    expectedHol.emplace_back(21, September, 2029);
    // expectedHol.emplace_back(22, September, 2029);    // Saturday
    expectedHol.emplace_back(24, September, 2029);
    expectedHol.emplace_back(3, October, 2029);
    expectedHol.emplace_back(9, October, 2029);
    expectedHol.emplace_back(25, December, 2029);
    expectedHol.emplace_back(1, January, 2030);
    // expectedHol.emplace_back(2, February, 2030);    // Saturday
    expectedHol.emplace_back(4, February, 2030);
    expectedHol.emplace_back(5, February, 2030);
    expectedHol.emplace_back(1, March, 2030);
    expectedHol.emplace_back(1, May, 2030);
    expectedHol.emplace_back(6, May, 2030);
    expectedHol.emplace_back(9, May, 2030);
    expectedHol.emplace_back(6, June, 2030);
    expectedHol.emplace_back(17, July, 2030);
    expectedHol.emplace_back(15, August, 2030);
    expectedHol.emplace_back(11, September, 2030);
    expectedHol.emplace_back(12, September, 2030);
    expectedHol.emplace_back(13, September, 2030);
    expectedHol.emplace_back(3, October, 2030);
    expectedHol.emplace_back(9, October, 2030);
    expectedHol.emplace_back(25, December, 2030);
    expectedHol.emplace_back(1, January, 2031);
    expectedHol.emplace_back(22, January, 2031);
    expectedHol.emplace_back(23, January, 2031);
    expectedHol.emplace_back(24, January, 2031);
    expectedHol.emplace_back(3, March, 2031);
    expectedHol.emplace_back(1, May, 2031);
    expectedHol.emplace_back(5, May, 2031);
    expectedHol.emplace_back(28, May, 2031);
    expectedHol.emplace_back(6, June, 2031);
    expectedHol.emplace_back(17, July, 2031);
    expectedHol.emplace_back(15, August, 2031);
    expectedHol.emplace_back(30, September, 2031);
    expectedHol.emplace_back(1, October, 2031);
    expectedHol.emplace_back(2, October, 2031);
    expectedHol.emplace_back(3, October, 2031);
    expectedHol.emplace_back(9, October, 2031);
    expectedHol.emplace_back(25, December, 2031);
    expectedHol.emplace_back(1, January, 2032);
    expectedHol.emplace_back(10, February, 2032);
    expectedHol.emplace_back(11, February, 2032);
    expectedHol.emplace_back(12, February, 2032);
    expectedHol.emplace_back(1, March, 2032);
    // expectedHol.emplace_back(1, May, 2032);    // Saturday
    expectedHol.emplace_back(3, May, 2032);
    expectedHol.emplace_back(5, May, 2032);
    expectedHol.emplace_back(17, May, 2032);
    // expectedHol.emplace_back(6, June, 2032);    // Sunday
    // expectedHol.emplace_back(17, July, 2032);    // Saturday
    expectedHol.emplace_back(19, July, 2032);
    expectedHol.emplace_back(16, August, 2032);
    // expectedHol.emplace_back(18, September, 2032);    // Saturday
    expectedHol.emplace_back(20, September, 2032);
    expectedHol.emplace_back(21, September, 2032);
    expectedHol.emplace_back(4, October, 2032);
    expectedHol.emplace_back(11, October, 2032);
    expectedHol.emplace_back(27, December, 2032);
    // expectedHol.emplace_back(1, January, 2033);    // Saturday
    expectedHol.emplace_back(31, January, 2033);
    expectedHol.emplace_back(1, February, 2033);
    expectedHol.emplace_back(2, February, 2033);
    expectedHol.emplace_back(1, March, 2033);
    // expectedHol.emplace_back(1, May, 2033);    // Sunday
    expectedHol.emplace_back(2, May, 2033);
    expectedHol.emplace_back(5, May, 2033);
    expectedHol.emplace_back(6, May, 2033);
    expectedHol.emplace_back(6, June, 2033);
    // expectedHol.emplace_back(17, July, 2033);    // Sunday
    expectedHol.emplace_back(18, July, 2033);
    expectedHol.emplace_back(15, August, 2033);
    expectedHol.emplace_back(7, September, 2033);
    expectedHol.emplace_back(8, September, 2033);
    expectedHol.emplace_back(9, September, 2033);
    expectedHol.emplace_back(3, October, 2033);
    expectedHol.emplace_back(10, October, 2033);
    expectedHol.emplace_back(26, December, 2033);
    // expectedHol.emplace_back(1, January, 2034);    // Sunday
    // expectedHol.emplace_back(18, February, 2034);    // Saturday
    expectedHol.emplace_back(20, February, 2034);
    expectedHol.emplace_back(21, February, 2034);
    expectedHol.emplace_back(1, March, 2034);
    expectedHol.emplace_back(1, May, 2034);
    expectedHol.emplace_back(5, May, 2034);
    expectedHol.emplace_back(25, May, 2034);
    expectedHol.emplace_back(6, June, 2034);
    expectedHol.emplace_back(17, July, 2034);
    expectedHol.emplace_back(15, August, 2034);
    expectedHol.emplace_back(26, September, 2034);
    expectedHol.emplace_back(27, September, 2034);
    expectedHol.emplace_back(28, September, 2034);
    expectedHol.emplace_back(3, October, 2034);
    expectedHol.emplace_back(9, October, 2034);
    expectedHol.emplace_back(25, December, 2034);
    expectedHol.emplace_back(1, January, 2035);
    expectedHol.emplace_back(7, February, 2035);
    expectedHol.emplace_back(8, February, 2035);
    expectedHol.emplace_back(9, February, 2035);
    expectedHol.emplace_back(1, March, 2035);
    expectedHol.emplace_back(1, May, 2035);
    expectedHol.emplace_back(7, May, 2035);
    expectedHol.emplace_back(15, May, 2035);
    expectedHol.emplace_back(6, June, 2035);
    expectedHol.emplace_back(17, July, 2035);
    expectedHol.emplace_back(15, August, 2035);
    // expectedHol.emplace_back(15, September, 2035);    // Saturday
    expectedHol.emplace_back(17, September, 2035);
    expectedHol.emplace_back(18, September, 2035);
    expectedHol.emplace_back(3, October, 2035);
    expectedHol.emplace_back(9, October, 2035);
    expectedHol.emplace_back(25, December, 2035);
    expectedHol.emplace_back(1, January, 2036);
    expectedHol.emplace_back(28, January, 2036);
    expectedHol.emplace_back(29, January, 2036);
    expectedHol.emplace_back(30, January, 2036);
    expectedHol.emplace_back(3, March, 2036);
    expectedHol.emplace_back(1, May, 2036);
    expectedHol.emplace_back(5, May, 2036);
    expectedHol.emplace_back(6, May, 2036);
    expectedHol.emplace_back(6, June, 2036);
    expectedHol.emplace_back(17, July, 2036);
    expectedHol.emplace_back(15, August, 2036);
    expectedHol.emplace_back(3, October, 2036);
    // expectedHol.emplace_back(4, October, 2036);    // Saturday
    expectedHol.emplace_back(6, October, 2036);
    expectedHol.emplace_back(7, October, 2036);
    expectedHol.emplace_back(9, October, 2036);
    expectedHol.emplace_back(25, December, 2036);
    expectedHol.emplace_back(1, January, 2037);
    // expectedHol.emplace_back(14, February, 2037);    // Saturday
    expectedHol.emplace_back(16, February, 2037);
    expectedHol.emplace_back(17, February, 2037);
    expectedHol.emplace_back(2, March, 2037);
    expectedHol.emplace_back(1, May, 2037);
    expectedHol.emplace_back(5, May, 2037);
    expectedHol.emplace_back(22, May, 2037);
    // expectedHol.emplace_back(6, June, 2037);    // Saturday
    expectedHol.emplace_back(17, July, 2037);
    expectedHol.emplace_back(17, August, 2037);
    expectedHol.emplace_back(23, September, 2037);
    expectedHol.emplace_back(24, September, 2037);
    expectedHol.emplace_back(25, September, 2037);
    expectedHol.emplace_back(5, October, 2037);
    expectedHol.emplace_back(9, October, 2037);
    expectedHol.emplace_back(25, December, 2037);
    expectedHol.emplace_back(1, January, 2038);
    expectedHol.emplace_back(3, February, 2038);
    expectedHol.emplace_back(4, February, 2038);
    expectedHol.emplace_back(5, February, 2038);
    expectedHol.emplace_back(1, March, 2038);
    // expectedHol.emplace_back(1, May, 2038);    // Saturday
    expectedHol.emplace_back(3, May, 2038);
    expectedHol.emplace_back(5, May, 2038);
    expectedHol.emplace_back(11, May, 2038);
    // expectedHol.emplace_back(6, June, 2038);    // Sunday
    // expectedHol.emplace_back(17, July, 2038);    // Saturday
    expectedHol.emplace_back(19, July, 2038);
    expectedHol.emplace_back(16, August, 2038);
    expectedHol.emplace_back(13, September, 2038);
    expectedHol.emplace_back(14, September, 2038);
    expectedHol.emplace_back(15, September, 2038);
    expectedHol.emplace_back(4, October, 2038);
    expectedHol.emplace_back(11, October, 2038);
    expectedHol.emplace_back(27, December, 2038);
    // expectedHol.emplace_back(1, January, 2039);    // Saturday
    expectedHol.emplace_back(24, January, 2039);
    expectedHol.emplace_back(25, January, 2039);
    expectedHol.emplace_back(26, January, 2039);
    expectedHol.emplace_back(1, March, 2039);
    // expectedHol.emplace_back(1, May, 2039);    // Sunday
    expectedHol.emplace_back(2, May, 2039);
    expectedHol.emplace_back(3, May, 2039);
    expectedHol.emplace_back(5, May, 2039);
    expectedHol.emplace_back(6, June, 2039);
    // expectedHol.emplace_back(17, July, 2039);    // Sunday
    expectedHol.emplace_back(18, July, 2039);
    expectedHol.emplace_back(15, August, 2039);
    // expectedHol.emplace_back(1, October, 2039);    // Saturday
    expectedHol.emplace_back(3, October, 2039);
    expectedHol.emplace_back(4, October, 2039);
    expectedHol.emplace_back(5, October, 2039);
    expectedHol.emplace_back(10, October, 2039);
    expectedHol.emplace_back(26, December, 2039);
    // expectedHol.emplace_back(1, January, 2040);    // Sunday
    // expectedHol.emplace_back(11, February, 2040);    // Saturday
    expectedHol.emplace_back(13, February, 2040);
    expectedHol.emplace_back(14, February, 2040);
    expectedHol.emplace_back(1, March, 2040);
    expectedHol.emplace_back(1, May, 2040);
    expectedHol.emplace_back(7, May, 2040);
    expectedHol.emplace_back(18, May, 2040);
    expectedHol.emplace_back(6, June, 2040);
    expectedHol.emplace_back(17, July, 2040);
    expectedHol.emplace_back(15, August, 2040);
    expectedHol.emplace_back(20, September, 2040);
    expectedHol.emplace_back(21, September, 2040);
    // expectedHol.emplace_back(22, September, 2040);    // Saturday
    expectedHol.emplace_back(3, October, 2040);
    expectedHol.emplace_back(9, October, 2040);
    expectedHol.emplace_back(25, December, 2040);
    expectedHol.emplace_back(1, January, 2041);
    expectedHol.emplace_back(31, January, 2041);
    expectedHol.emplace_back(1, February, 2041);
    // expectedHol.emplace_back(2, February, 2041);    // Saturday
    expectedHol.emplace_back(1, March, 2041);
    expectedHol.emplace_back(1, May, 2041);
    expectedHol.emplace_back(6, May, 2041);
    expectedHol.emplace_back(7, May, 2041);
    expectedHol.emplace_back(6, June, 2041);
    expectedHol.emplace_back(17, July, 2041);
    expectedHol.emplace_back(15, August, 2041);
    expectedHol.emplace_back(9, September, 2041);
    expectedHol.emplace_back(10, September, 2041);
    expectedHol.emplace_back(11, September, 2041);
    expectedHol.emplace_back(3, October, 2041);
    expectedHol.emplace_back(9, October, 2041);
    expectedHol.emplace_back(25, December, 2041);
    expectedHol.emplace_back(1, January, 2042);
    expectedHol.emplace_back(21, January, 2042);
    expectedHol.emplace_back(22, January, 2042);
    expectedHol.emplace_back(23, January, 2042);
    expectedHol.emplace_back(3, March, 2042);
    expectedHol.emplace_back(1, May, 2042);
    expectedHol.emplace_back(5, May, 2042);
    expectedHol.emplace_back(26, May, 2042);
    expectedHol.emplace_back(6, June, 2042);
    expectedHol.emplace_back(17, July, 2042);
    expectedHol.emplace_back(15, August, 2042);
    // expectedHol.emplace_back(27, September, 2042);    // Saturday
    expectedHol.emplace_back(29, September, 2042);
    expectedHol.emplace_back(30, September, 2042);
    expectedHol.emplace_back(3, October, 2042);
    expectedHol.emplace_back(9, October, 2042);
    expectedHol.emplace_back(25, December, 2042);
    expectedHol.emplace_back(1, January, 2043);
    expectedHol.emplace_back(9, February, 2043);
    expectedHol.emplace_back(10, February, 2043);
    expectedHol.emplace_back(11, February, 2043);
    expectedHol.emplace_back(2, March, 2043);
    expectedHol.emplace_back(1, May, 2043);
    expectedHol.emplace_back(5, May, 2043);
    expectedHol.emplace_back(18, May, 2043);
    // expectedHol.emplace_back(6, June, 2043);    // Saturday
    expectedHol.emplace_back(17, July, 2043);
    expectedHol.emplace_back(17, August, 2043);
    expectedHol.emplace_back(16, September, 2043);
    expectedHol.emplace_back(17, September, 2043);
    expectedHol.emplace_back(18, September, 2043);
    expectedHol.emplace_back(5, October, 2043);
    expectedHol.emplace_back(9, October, 2043);
    expectedHol.emplace_back(25, December, 2043);
    expectedHol.emplace_back(1, January, 2044);
    expectedHol.emplace_back(29, January, 2044);
    // expectedHol.emplace_back(30, January, 2044);    // Saturday
    expectedHol.emplace_back(1, February, 2044);
    expectedHol.emplace_back(1, March, 2044);
    // expectedHol.emplace_back(1, May, 2044);    // Sunday
    expectedHol.emplace_back(2, May, 2044);
    expectedHol.emplace_back(5, May, 2044);
    expectedHol.emplace_back(6, May, 2044);
    expectedHol.emplace_back(6, June, 2044);
    // expectedHol.emplace_back(17, July, 2044);    // Sunday
    expectedHol.emplace_back(18, July, 2044);
    expectedHol.emplace_back(15, August, 2044);
    expectedHol.emplace_back(3, October, 2044);
    expectedHol.emplace_back(4, October, 2044);
    expectedHol.emplace_back(5, October, 2044);
    expectedHol.emplace_back(6, October, 2044);
    expectedHol.emplace_back(10, October, 2044);
    expectedHol.emplace_back(26, December, 2044);
    // expectedHol.emplace_back(1, January, 2045);    // Sunday
    expectedHol.emplace_back(16, February, 2045);
    expectedHol.emplace_back(17, February, 2045);
    // expectedHol.emplace_back(18, February, 2045);    // Saturday
    expectedHol.emplace_back(1, March, 2045);
    expectedHol.emplace_back(1, May, 2045);
    expectedHol.emplace_back(5, May, 2045);
    expectedHol.emplace_back(24, May, 2045);
    expectedHol.emplace_back(6, June, 2045);
    expectedHol.emplace_back(17, July, 2045);
    expectedHol.emplace_back(15, August, 2045);
    expectedHol.emplace_back(25, September, 2045);
    expectedHol.emplace_back(26, September, 2045);
    expectedHol.emplace_back(27, September, 2045);
    expectedHol.emplace_back(3, October, 2045);
    expectedHol.emplace_back(9, October, 2045);
    expectedHol.emplace_back(25, December, 2045);
    expectedHol.emplace_back(1, January, 2046);
    expectedHol.emplace_back(5, February, 2046);
    expectedHol.emplace_back(6, February, 2046);
    expectedHol.emplace_back(7, February, 2046);
    expectedHol.emplace_back(1, March, 2046);
    expectedHol.emplace_back(1, May, 2046);
    expectedHol.emplace_back(7, May, 2046);
    expectedHol.emplace_back(14, May, 2046);
    expectedHol.emplace_back(6, June, 2046);
    expectedHol.emplace_back(17, July, 2046);
    expectedHol.emplace_back(15, August, 2046);
    expectedHol.emplace_back(14, September, 2046);
    // expectedHol.emplace_back(15, September, 2046);    // Saturday
    expectedHol.emplace_back(17, September, 2046);
    expectedHol.emplace_back(3, October, 2046);
    expectedHol.emplace_back(9, October, 2046);
    expectedHol.emplace_back(25, December, 2046);
    expectedHol.emplace_back(1, January, 2047);
    expectedHol.emplace_back(25, January, 2047);
    // expectedHol.emplace_back(26, January, 2047);    // Saturday
    expectedHol.emplace_back(28, January, 2047);
    expectedHol.emplace_back(1, March, 2047);
    expectedHol.emplace_back(1, May, 2047);
    expectedHol.emplace_back(2, May, 2047);
    expectedHol.emplace_back(6, May, 2047);
    expectedHol.emplace_back(6, June, 2047);
    expectedHol.emplace_back(17, July, 2047);
    expectedHol.emplace_back(15, August, 2047);
    expectedHol.emplace_back(3, October, 2047);
    expectedHol.emplace_back(4, October, 2047);
    // expectedHol.emplace_back(5, October, 2047);    // Saturday
    expectedHol.emplace_back(7, October, 2047);
    expectedHol.emplace_back(9, October, 2047);
    expectedHol.emplace_back(25, December, 2047);
    expectedHol.emplace_back(1, January, 2048);
    expectedHol.emplace_back(13, February, 2048);
    expectedHol.emplace_back(14, February, 2048);
    // expectedHol.emplace_back(15, February, 2048);    // Saturday
    expectedHol.emplace_back(2, March, 2048);
    expectedHol.emplace_back(1, May, 2048);
    expectedHol.emplace_back(5, May, 2048);
    expectedHol.emplace_back(20, May, 2048);
    // expectedHol.emplace_back(6, June, 2048);    // Saturday
    expectedHol.emplace_back(17, July, 2048);
    expectedHol.emplace_back(17, August, 2048);
    expectedHol.emplace_back(21, September, 2048);
    expectedHol.emplace_back(22, September, 2048);
    expectedHol.emplace_back(23, September, 2048);
    expectedHol.emplace_back(5, October, 2048);
    expectedHol.emplace_back(9, October, 2048);
    expectedHol.emplace_back(25, December, 2048);
    expectedHol.emplace_back(1, January, 2049);
    expectedHol.emplace_back(1, February, 2049);
    expectedHol.emplace_back(2, February, 2049);
    expectedHol.emplace_back(3, February, 2049);
    expectedHol.emplace_back(1, March, 2049);
    // expectedHol.emplace_back(1, May, 2049);    // Saturday
    expectedHol.emplace_back(3, May, 2049);
    expectedHol.emplace_back(5, May, 2049);
    expectedHol.emplace_back(10, May, 2049);
    // expectedHol.emplace_back(6, June, 2049);    // Sunday
    // expectedHol.emplace_back(17, July, 2049);    // Saturday
    expectedHol.emplace_back(19, July, 2049);
    expectedHol.emplace_back(16, August, 2049);
    expectedHol.emplace_back(10, September, 2049);
    // expectedHol.emplace_back(11, September, 2049);    // Saturday
    expectedHol.emplace_back(13, September, 2049);
    expectedHol.emplace_back(4, October, 2049);
    expectedHol.emplace_back(11, October, 2049);
    expectedHol.emplace_back(27, December, 2049);
    // expectedHol.emplace_back(1, January, 2050);    // Saturday
    // expectedHol.emplace_back(22, January, 2050);    // Saturday
    expectedHol.emplace_back(24, January, 2050);
    expectedHol.emplace_back(25, January, 2050);
    expectedHol.emplace_back(1, March, 2050);
    // expectedHol.emplace_back(1, May, 2050);    // Sunday
    expectedHol.emplace_back(2, May, 2050);
    expectedHol.emplace_back(5, May, 2050);
    expectedHol.emplace_back(30, May, 2050);
    expectedHol.emplace_back(6, June, 2050);
    // expectedHol.emplace_back(17, July, 2050);    // Sunday
    expectedHol.emplace_back(18, July, 2050);
    expectedHol.emplace_back(15, August, 2050);
    expectedHol.emplace_back(29, September, 2050);
    expectedHol.emplace_back(30, September, 2050);
    // expectedHol.emplace_back(1, October, 2050);    // Saturday
    expectedHol.emplace_back(3, October, 2050);
    expectedHol.emplace_back(10, October, 2050);
    expectedHol.emplace_back(26, December, 2050);

    Calendar c = SouthKorea(SouthKorea::Settlement);
    checkHolidays(c.holidayList(Date(1, January, 2004), Date(31, December, 2050)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testKoreaStockExchange)
{
    BOOST_TEST_MESSAGE("Testing Korea Stock Exchange holiday list...");

    std::vector<Date> expectedHol;
    expectedHol.emplace_back(1, January, 2004);
    expectedHol.emplace_back(21, January, 2004);
    expectedHol.emplace_back(22, January, 2004);
    expectedHol.emplace_back(23, January, 2004);
    expectedHol.emplace_back(1, March, 2004);
    expectedHol.emplace_back(5, April, 2004);
    expectedHol.emplace_back(15, April, 2004); // election day
    //    expectedHol.push_back(Date(1,May,2004)); // Saturday
    expectedHol.emplace_back(5, May, 2004);
    expectedHol.emplace_back(26, May, 2004);
    //    expectedHol.push_back(Date(6,June,2004)); // Sunday
    //    expectedHol.push_back(Date(17,July,2004)); // Saturday
    //    expectedHol.push_back(Date(15,August,2004)); // Sunday
    expectedHol.emplace_back(27, September, 2004);
    expectedHol.emplace_back(28, September, 2004);
    expectedHol.emplace_back(29, September, 2004);
    //    expectedHol.push_back(Date(3,October,2004)); // Sunday
    //    expectedHol.push_back(Date(25,December,2004)); // Saturday
    expectedHol.emplace_back(31, December, 2004);

    //    expectedHol.push_back(Date(1,January,2005)); // Saturday
    expectedHol.emplace_back(8, February, 2005);
    expectedHol.emplace_back(9, February, 2005);
    expectedHol.emplace_back(10, February, 2005);
    expectedHol.emplace_back(1, March, 2005);
    expectedHol.emplace_back(5, April, 2005);
    expectedHol.emplace_back(5, May, 2005);
    //    expectedHol.push_back(Date(15,May,2005)); // Sunday
    expectedHol.emplace_back(6, June, 2005);
    //    expectedHol.push_back(Date(17,July,2005)); // Sunday
    expectedHol.emplace_back(15, August, 2005);
    //    expectedHol.push_back(Date(17,September,2005)); // Saturday
    //    expectedHol.push_back(Date(18,September,2005)); // Sunday
    expectedHol.emplace_back(19, September, 2005);
    expectedHol.emplace_back(3, October, 2005);
    //    expectedHol.push_back(Date(25,December,2005)); // Sunday
    expectedHol.emplace_back(30, December, 2005);

    //    expectedHol.push_back(Date(1,January,2006)); // Sunday
    //    expectedHol.push_back(Date(28,January,2006)); // Saturday
    //    expectedHol.push_back(Date(29,January,2006)); // Sunday
    expectedHol.emplace_back(30, January, 2006);
    expectedHol.emplace_back(1, March, 2006);
    expectedHol.emplace_back(1, May, 2006);
    expectedHol.emplace_back(5, May, 2006);
    expectedHol.emplace_back(31, May, 2006); // election
    expectedHol.emplace_back(6, June, 2006);
    expectedHol.emplace_back(17, July, 2006);
    expectedHol.emplace_back(15, August, 2006);
    expectedHol.emplace_back(3, October, 2006);
    expectedHol.emplace_back(5, October, 2006);
    expectedHol.emplace_back(6, October, 2006);
    //    expectedHol.push_back(Date(7,October,2006)); // Saturday
    expectedHol.emplace_back(25, December, 2006);
    expectedHol.emplace_back(29, December, 2006);

    expectedHol.emplace_back(1, January, 2007);
    //    expectedHol.push_back(Date(17,February,2007)); // Saturday
    //    expectedHol.push_back(Date(18,February,2007)); // Sunday
    expectedHol.emplace_back(19, February, 2007);
    expectedHol.emplace_back(1, March, 2007);
    expectedHol.emplace_back(1, May, 2007);
    //    expectedHol.push_back(Date(5,May,2007)); // Saturday
    expectedHol.emplace_back(24, May, 2007);
    expectedHol.emplace_back(6, June, 2007);
    expectedHol.emplace_back(17, July, 2007);
    expectedHol.emplace_back(15, August, 2007);
    expectedHol.emplace_back(24, September, 2007);
    expectedHol.emplace_back(25, September, 2007);
    expectedHol.emplace_back(26, September, 2007);
    expectedHol.emplace_back(3, October, 2007);
    expectedHol.emplace_back(19, December, 2007); // election
    expectedHol.emplace_back(25, December, 2007);
    expectedHol.emplace_back(31, December, 2007);
    expectedHol.emplace_back(1, January, 2008);
    expectedHol.emplace_back(6, February, 2008);
    expectedHol.emplace_back(7, February, 2008);
    expectedHol.emplace_back(8, February, 2008);
    expectedHol.emplace_back(9, April, 2008);
    expectedHol.emplace_back(1, May, 2008);
    expectedHol.emplace_back(5, May, 2008);
    expectedHol.emplace_back(12, May, 2008);
    expectedHol.emplace_back(6, June, 2008);
    expectedHol.emplace_back(15, August, 2008);
    expectedHol.emplace_back(15, September, 2008);
    expectedHol.emplace_back(3, October, 2008);
    expectedHol.emplace_back(25, December, 2008);
    expectedHol.emplace_back(31, December, 2008);
    expectedHol.emplace_back(1, January, 2009);
    expectedHol.emplace_back(26, January, 2009);
    expectedHol.emplace_back(27, January, 2009);
    expectedHol.emplace_back(1, May, 2009);
    expectedHol.emplace_back(5, May, 2009);
    expectedHol.emplace_back(2, October, 2009);
    expectedHol.emplace_back(25, December, 2009);
    expectedHol.emplace_back(31, December, 2009);
    expectedHol.emplace_back(1, January, 2010);
    expectedHol.emplace_back(15, February, 2010);
    expectedHol.emplace_back(1, March, 2010);
    expectedHol.emplace_back(5, May, 2010);
    expectedHol.emplace_back(21, May, 2010);
    expectedHol.emplace_back(2, June, 2010);
    expectedHol.emplace_back(21, September, 2010);
    expectedHol.emplace_back(22, September, 2010);
    expectedHol.emplace_back(23, September, 2010);
    expectedHol.emplace_back(31, December, 2010);
    expectedHol.emplace_back(2, February, 2011);
    expectedHol.emplace_back(3, February, 2011);
    expectedHol.emplace_back(4, February, 2011);
    expectedHol.emplace_back(1, March, 2011);
    expectedHol.emplace_back(5, May, 2011);
    expectedHol.emplace_back(10, May, 2011);
    expectedHol.emplace_back(6, June, 2011);
    expectedHol.emplace_back(15, August, 2011);
    expectedHol.emplace_back(12, September, 2011);
    expectedHol.emplace_back(13, September, 2011);
    expectedHol.emplace_back(3, October, 2011);
    expectedHol.emplace_back(30, December, 2011);
    expectedHol.emplace_back(23, January, 2012);
    expectedHol.emplace_back(24, January, 2012);
    expectedHol.emplace_back(1, March, 2012);
    expectedHol.emplace_back(11, April, 2012);
    expectedHol.emplace_back(1, May, 2012);
    expectedHol.emplace_back(28, May, 2012);
    expectedHol.emplace_back(6, June, 2012);
    expectedHol.emplace_back(15, August, 2012);
    expectedHol.emplace_back(1, October, 2012);
    expectedHol.emplace_back(3, October, 2012);
    expectedHol.emplace_back(19, December, 2012);
    expectedHol.emplace_back(25, December, 2012);
    expectedHol.emplace_back(31, December, 2012);
    expectedHol.emplace_back(1, January, 2013);
    expectedHol.emplace_back(11, February, 2013);
    expectedHol.emplace_back(1, March, 2013);
    expectedHol.emplace_back(1, May, 2013);
    expectedHol.emplace_back(17, May, 2013);
    expectedHol.emplace_back(6, June, 2013);
    expectedHol.emplace_back(15, August, 2013);
    expectedHol.emplace_back(18, September, 2013);
    expectedHol.emplace_back(19, September, 2013);
    expectedHol.emplace_back(20, September, 2013);
    expectedHol.emplace_back(3, October, 2013);
    expectedHol.emplace_back(9, October, 2013);
    expectedHol.emplace_back(25, December, 2013);
    expectedHol.emplace_back(31, December, 2013);
    expectedHol.emplace_back(1, January, 2014);
    expectedHol.emplace_back(30, January, 2014);
    expectedHol.emplace_back(31, January, 2014);
    expectedHol.emplace_back(1, May, 2014);
    expectedHol.emplace_back(5, May, 2014);
    expectedHol.emplace_back(6, May, 2014);
    expectedHol.emplace_back(4, June, 2014);
    expectedHol.emplace_back(6, June, 2014);
    expectedHol.emplace_back(15, August, 2014);
    expectedHol.emplace_back(8, September, 2014);
    expectedHol.emplace_back(9, September, 2014);
    expectedHol.emplace_back(10, September, 2014);
    expectedHol.emplace_back(3, October, 2014);
    expectedHol.emplace_back(9, October, 2014);
    expectedHol.emplace_back(25, December, 2014);
    expectedHol.emplace_back(31, December, 2014);
    expectedHol.emplace_back(1, January, 2015);
    expectedHol.emplace_back(18, February, 2015);
    expectedHol.emplace_back(19, February, 2015);
    expectedHol.emplace_back(20, February, 2015);
    expectedHol.emplace_back(1, May, 2015);
    expectedHol.emplace_back(5, May, 2015);
    expectedHol.emplace_back(25, May, 2015);
    expectedHol.emplace_back(14, August, 2015);
    expectedHol.emplace_back(28, September, 2015);
    expectedHol.emplace_back(29, September, 2015);
    expectedHol.emplace_back(9, October, 2015);
    expectedHol.emplace_back(25, December, 2015);
    expectedHol.emplace_back(31, December, 2015);
    expectedHol.emplace_back(1, January, 2016);
    expectedHol.emplace_back(8, February, 2016);
    expectedHol.emplace_back(9, February, 2016);
    expectedHol.emplace_back(10, February, 2016);
    expectedHol.emplace_back(1, March, 2016);
    expectedHol.emplace_back(13, April, 2016);
    expectedHol.emplace_back(5, May, 2016);
    expectedHol.emplace_back(6, May, 2016);
    expectedHol.emplace_back(6, June, 2016);
    expectedHol.emplace_back(15, August, 2016);
    expectedHol.emplace_back(14, September, 2016);
    expectedHol.emplace_back(15, September, 2016);
    expectedHol.emplace_back(16, September, 2016);
    expectedHol.emplace_back(3, October, 2016);
    expectedHol.emplace_back(30, December, 2016);
    expectedHol.emplace_back(27, January, 2017);
    expectedHol.emplace_back(30, January, 2017);
    expectedHol.emplace_back(1, March, 2017);
    expectedHol.emplace_back(1, May, 2017);
    expectedHol.emplace_back(3, May, 2017);
    expectedHol.emplace_back(5, May, 2017);
    expectedHol.emplace_back(9, May, 2017);
    expectedHol.emplace_back(6, June, 2017);
    expectedHol.emplace_back(15, August, 2017);
    expectedHol.emplace_back(2, October, 2017);
    expectedHol.emplace_back(3, October, 2017);
    expectedHol.emplace_back(4, October, 2017);
    expectedHol.emplace_back(5, October, 2017);
    expectedHol.emplace_back(6, October, 2017);
    expectedHol.emplace_back(9, October, 2017);
    expectedHol.emplace_back(25, December, 2017);
    expectedHol.emplace_back(29, December, 2017);
    expectedHol.emplace_back(1, January, 2018);
    expectedHol.emplace_back(15, February, 2018);
    expectedHol.emplace_back(16, February, 2018);
    expectedHol.emplace_back(1, March, 2018);
    expectedHol.emplace_back(1, May, 2018);
    expectedHol.emplace_back(7, May, 2018);
    expectedHol.emplace_back(22, May, 2018);
    expectedHol.emplace_back(6, June, 2018);
    expectedHol.emplace_back(13, June, 2018);
    expectedHol.emplace_back(15, August, 2018);
    expectedHol.emplace_back(24, September, 2018);
    expectedHol.emplace_back(25, September, 2018);
    expectedHol.emplace_back(26, September, 2018);
    expectedHol.emplace_back(3, October, 2018);
    expectedHol.emplace_back(9, October, 2018);
    expectedHol.emplace_back(25, December, 2018);
    expectedHol.emplace_back(31, December, 2018);
    expectedHol.emplace_back(1, January, 2019);
    expectedHol.emplace_back(4, February, 2019);
    expectedHol.emplace_back(5, February, 2019);
    expectedHol.emplace_back(6, February, 2019);
    expectedHol.emplace_back(1, March, 2019);
    expectedHol.emplace_back(1, May, 2019);
    expectedHol.emplace_back(6, May, 2019);
    expectedHol.emplace_back(6, June, 2019);
    expectedHol.emplace_back(15, August, 2019);
    expectedHol.emplace_back(12, September, 2019);
    expectedHol.emplace_back(13, September, 2019);
    expectedHol.emplace_back(3, October, 2019);
    expectedHol.emplace_back(9, October, 2019);
    expectedHol.emplace_back(25, December, 2019);
    expectedHol.emplace_back(31, December, 2019);
    expectedHol.emplace_back(1, January, 2020);
    expectedHol.emplace_back(24, January, 2020);
    expectedHol.emplace_back(27, January, 2020);
    expectedHol.emplace_back(15, April, 2020);
    expectedHol.emplace_back(30, April, 2020);
    expectedHol.emplace_back(1, May, 2020);
    expectedHol.emplace_back(5, May, 2020);
    expectedHol.emplace_back(17, August, 2020);
    expectedHol.emplace_back(30, September, 2020);
    expectedHol.emplace_back(1, October, 2020);
    expectedHol.emplace_back(2, October, 2020);
    expectedHol.emplace_back(9, October, 2020);
    expectedHol.emplace_back(25, December, 2020);
    expectedHol.emplace_back(31, December, 2020);
    expectedHol.emplace_back(1, January, 2021);
    expectedHol.emplace_back(11, February, 2021);
    expectedHol.emplace_back(12, February, 2021);
    expectedHol.emplace_back(1, March, 2021);
    expectedHol.emplace_back(5, May, 2021);
    expectedHol.emplace_back(19, May, 2021);
    expectedHol.emplace_back(16, August, 2021);
    expectedHol.emplace_back(20, September, 2021);
    expectedHol.emplace_back(21, September, 2021);
    expectedHol.emplace_back(22, September, 2021);
    expectedHol.emplace_back(4, October, 2021);
    expectedHol.emplace_back(11, October, 2021);
    expectedHol.emplace_back(31, December, 2021);
    expectedHol.emplace_back(31, January, 2022);
    expectedHol.emplace_back(1, February, 2022);
    expectedHol.emplace_back(2, February, 2022);
    expectedHol.emplace_back(1, March, 2022);
    expectedHol.emplace_back(9, March, 2022);
    expectedHol.emplace_back(5, May, 2022);
    expectedHol.emplace_back(1, June, 2022);
    expectedHol.emplace_back(6, June, 2022);
    expectedHol.emplace_back(15, August, 2022);
    expectedHol.emplace_back(9, September, 2022);
    expectedHol.emplace_back(12, September, 2022);
    expectedHol.emplace_back(3, October, 2022);
    expectedHol.emplace_back(10, October, 2022);
    expectedHol.emplace_back(30, December, 2022);
    // expectedHol.emplace_back(1, January, 2023);    // Sunday
    // expectedHol.emplace_back(21, January, 2023);    // Saturday
    expectedHol.emplace_back(23, January, 2023);
    expectedHol.emplace_back(24, January, 2023);
    expectedHol.emplace_back(1, March, 2023);
    expectedHol.emplace_back(1, May, 2023);
    expectedHol.emplace_back(5, May, 2023);
    expectedHol.emplace_back(29, May, 2023);
    expectedHol.emplace_back(6, June, 2023);
    expectedHol.emplace_back(15, August, 2023);
    expectedHol.emplace_back(28, September, 2023);
    expectedHol.emplace_back(29, September, 2023);
    // expectedHol.emplace_back(30, September, 2023);    // Saturday
    expectedHol.emplace_back(2, October, 2023);
    expectedHol.emplace_back(3, October, 2023);
    expectedHol.emplace_back(9, October, 2023);
    expectedHol.emplace_back(25, December, 2023);
    expectedHol.emplace_back(29, December, 2023);
    expectedHol.emplace_back(1, January, 2024);
    expectedHol.emplace_back(9, February, 2024);
    // expectedHol.emplace_back(10, February, 2024);    // Saturday
    expectedHol.emplace_back(12, February, 2024);
    expectedHol.emplace_back(1, March, 2024);
    expectedHol.emplace_back(10, April, 2024);
    expectedHol.emplace_back(1, May, 2024);
    expectedHol.emplace_back(6, May, 2024);
    expectedHol.emplace_back(15, May, 2024);
    expectedHol.emplace_back(6, June, 2024);
    expectedHol.emplace_back(15, August, 2024);
    expectedHol.emplace_back(16, September, 2024);
    expectedHol.emplace_back(17, September, 2024);
    expectedHol.emplace_back(18, September, 2024);
    expectedHol.emplace_back(1, October, 2024);
    expectedHol.emplace_back(3, October, 2024);
    expectedHol.emplace_back(9, October, 2024);
    expectedHol.emplace_back(25, December, 2024);
    expectedHol.emplace_back(31, December, 2024);
    expectedHol.emplace_back(1, January, 2025);
    expectedHol.emplace_back(27, January, 2025);
    expectedHol.emplace_back(28, January, 2025);
    expectedHol.emplace_back(29, January, 2025);
    expectedHol.emplace_back(30, January, 2025);
    expectedHol.emplace_back(3, March, 2025);
    expectedHol.emplace_back(1, May, 2025);
    expectedHol.emplace_back(5, May, 2025);
    expectedHol.emplace_back(6, May, 2025);
    expectedHol.emplace_back(3, June, 2025);
    expectedHol.emplace_back(6, June, 2025);
    expectedHol.emplace_back(15, August, 2025);
    expectedHol.emplace_back(3, October, 2025);
    expectedHol.emplace_back(6, October, 2025);
    expectedHol.emplace_back(7, October, 2025);
    expectedHol.emplace_back(8, October, 2025);
    expectedHol.emplace_back(9, October, 2025);
    expectedHol.emplace_back(25, December, 2025);
    expectedHol.emplace_back(31, December, 2025);
    expectedHol.emplace_back(1, January, 2026);
    expectedHol.emplace_back(16, February, 2026);
    expectedHol.emplace_back(17, February, 2026);
    expectedHol.emplace_back(18, February, 2026);
    expectedHol.emplace_back(2, March, 2026);
    expectedHol.emplace_back(1, May, 2026);
    expectedHol.emplace_back(5, May, 2026);
    expectedHol.emplace_back(25, May, 2026);
    expectedHol.emplace_back(3, June, 2026);
    // expectedHol.emplace_back(6, June, 2026);    // Saturday
    expectedHol.emplace_back(17, July, 2026);
    expectedHol.emplace_back(17, August, 2026);
    expectedHol.emplace_back(24, September, 2026);
    expectedHol.emplace_back(25, September, 2026);
    // expectedHol.emplace_back(26, September, 2026);    // Saturday
    expectedHol.emplace_back(5, October, 2026);
    expectedHol.emplace_back(9, October, 2026);
    expectedHol.emplace_back(25, December, 2026);
    expectedHol.emplace_back(31, December, 2026);
    expectedHol.emplace_back(1, January, 2027);
    // expectedHol.emplace_back(6, February, 2027);    // Saturday
    expectedHol.emplace_back(8, February, 2027);
    expectedHol.emplace_back(9, February, 2027);
    expectedHol.emplace_back(1, March, 2027);
    // expectedHol.emplace_back(1, May, 2027);    // Saturday
    expectedHol.emplace_back(3, May, 2027);
    expectedHol.emplace_back(5, May, 2027);
    expectedHol.emplace_back(13, May, 2027);
    // expectedHol.emplace_back(6, June, 2027);    // Sunday
    // expectedHol.emplace_back(17, July, 2027);    // Saturday
    expectedHol.emplace_back(19, July, 2027);
    expectedHol.emplace_back(16, August, 2027);
    expectedHol.emplace_back(14, September, 2027);
    expectedHol.emplace_back(15, September, 2027);
    expectedHol.emplace_back(16, September, 2027);
    expectedHol.emplace_back(4, October, 2027);
    expectedHol.emplace_back(11, October, 2027);
    expectedHol.emplace_back(27, December, 2027);
    expectedHol.emplace_back(31, December, 2027);
    // expectedHol.emplace_back(1, January, 2028);    // Saturday
    expectedHol.emplace_back(26, January, 2028);
    expectedHol.emplace_back(27, January, 2028);
    expectedHol.emplace_back(28, January, 2028);
    expectedHol.emplace_back(1, March, 2028);
    expectedHol.emplace_back(12, April, 2028);
    expectedHol.emplace_back(1, May, 2028);
    expectedHol.emplace_back(2, May, 2028);
    expectedHol.emplace_back(5, May, 2028);
    expectedHol.emplace_back(6, June, 2028);
    expectedHol.emplace_back(17, July, 2028);
    expectedHol.emplace_back(15, August, 2028);
    expectedHol.emplace_back(2, October, 2028);
    expectedHol.emplace_back(3, October, 2028);
    expectedHol.emplace_back(4, October, 2028);
    expectedHol.emplace_back(5, October, 2028);
    expectedHol.emplace_back(9, October, 2028);
    expectedHol.emplace_back(25, December, 2028);
    expectedHol.emplace_back(29, December, 2028);
    expectedHol.emplace_back(1, January, 2029);
    expectedHol.emplace_back(12, February, 2029);
    expectedHol.emplace_back(13, February, 2029);
    expectedHol.emplace_back(14, February, 2029);
    expectedHol.emplace_back(1, March, 2029);
    expectedHol.emplace_back(1, May, 2029);
    expectedHol.emplace_back(7, May, 2029);
    expectedHol.emplace_back(21, May, 2029);
    expectedHol.emplace_back(6, June, 2029);
    expectedHol.emplace_back(17, July, 2029);
    expectedHol.emplace_back(15, August, 2029);
    expectedHol.emplace_back(21, September, 2029);
    // expectedHol.emplace_back(22, September, 2029);    // Saturday
    expectedHol.emplace_back(24, September, 2029);
    expectedHol.emplace_back(3, October, 2029);
    expectedHol.emplace_back(9, October, 2029);
    expectedHol.emplace_back(25, December, 2029);
    expectedHol.emplace_back(31, December, 2029);
    expectedHol.emplace_back(1, January, 2030);
    // expectedHol.emplace_back(2, February, 2030);    // Saturday
    expectedHol.emplace_back(4, February, 2030);
    expectedHol.emplace_back(5, February, 2030);
    expectedHol.emplace_back(1, March, 2030);
    expectedHol.emplace_back(1, May, 2030);
    expectedHol.emplace_back(6, May, 2030);
    expectedHol.emplace_back(9, May, 2030);
    expectedHol.emplace_back(6, June, 2030);
    expectedHol.emplace_back(17, July, 2030);
    expectedHol.emplace_back(15, August, 2030);
    expectedHol.emplace_back(11, September, 2030);
    expectedHol.emplace_back(12, September, 2030);
    expectedHol.emplace_back(13, September, 2030);
    expectedHol.emplace_back(3, October, 2030);
    expectedHol.emplace_back(9, October, 2030);
    expectedHol.emplace_back(25, December, 2030);
    expectedHol.emplace_back(31, December, 2030);
    expectedHol.emplace_back(1, January, 2031);
    expectedHol.emplace_back(22, January, 2031);
    expectedHol.emplace_back(23, January, 2031);
    expectedHol.emplace_back(24, January, 2031);
    expectedHol.emplace_back(3, March, 2031);
    expectedHol.emplace_back(1, May, 2031);
    expectedHol.emplace_back(5, May, 2031);
    expectedHol.emplace_back(28, May, 2031);
    expectedHol.emplace_back(6, June, 2031);
    expectedHol.emplace_back(17, July, 2031);
    expectedHol.emplace_back(15, August, 2031);
    expectedHol.emplace_back(30, September, 2031);
    expectedHol.emplace_back(1, October, 2031);
    expectedHol.emplace_back(2, October, 2031);
    expectedHol.emplace_back(3, October, 2031);
    expectedHol.emplace_back(9, October, 2031);
    expectedHol.emplace_back(25, December, 2031);
    expectedHol.emplace_back(31, December, 2031);
    expectedHol.emplace_back(1, January, 2032);
    expectedHol.emplace_back(10, February, 2032);
    expectedHol.emplace_back(11, February, 2032);
    expectedHol.emplace_back(12, February, 2032);
    expectedHol.emplace_back(1, March, 2032);
    // expectedHol.emplace_back(1, May, 2032);    // Saturday
    expectedHol.emplace_back(3, May, 2032);
    expectedHol.emplace_back(5, May, 2032);
    expectedHol.emplace_back(17, May, 2032);
    // expectedHol.emplace_back(6, June, 2032);    // Sunday
    // expectedHol.emplace_back(17, July, 2032);    // Saturday
    expectedHol.emplace_back(19, July, 2032);
    expectedHol.emplace_back(16, August, 2032);
    // expectedHol.emplace_back(18, September, 2032);    // Saturday
    expectedHol.emplace_back(20, September, 2032);
    expectedHol.emplace_back(21, September, 2032);
    expectedHol.emplace_back(4, October, 2032);
    expectedHol.emplace_back(11, October, 2032);
    expectedHol.emplace_back(27, December, 2032);
    expectedHol.emplace_back(31, December, 2032);
    // expectedHol.emplace_back(1, January, 2033);    // Saturday
    expectedHol.emplace_back(31, January, 2033);
    expectedHol.emplace_back(1, February, 2033);
    expectedHol.emplace_back(2, February, 2033);
    expectedHol.emplace_back(1, March, 2033);
    // expectedHol.emplace_back(1, May, 2033);    // Sunday
    expectedHol.emplace_back(2, May, 2033);
    expectedHol.emplace_back(5, May, 2033);
    expectedHol.emplace_back(6, May, 2033);
    expectedHol.emplace_back(6, June, 2033);
    // expectedHol.emplace_back(17, July, 2033);    // Sunday
    expectedHol.emplace_back(18, July, 2033);
    expectedHol.emplace_back(15, August, 2033);
    expectedHol.emplace_back(7, September, 2033);
    expectedHol.emplace_back(8, September, 2033);
    expectedHol.emplace_back(9, September, 2033);
    expectedHol.emplace_back(3, October, 2033);
    expectedHol.emplace_back(10, October, 2033);
    expectedHol.emplace_back(26, December, 2033);
    expectedHol.emplace_back(30, December, 2033);
    // expectedHol.emplace_back(1, January, 2034);    // Sunday
    // expectedHol.emplace_back(18, February, 2034);    // Saturday
    expectedHol.emplace_back(20, February, 2034);
    expectedHol.emplace_back(21, February, 2034);
    expectedHol.emplace_back(1, March, 2034);
    expectedHol.emplace_back(1, May, 2034);
    expectedHol.emplace_back(5, May, 2034);
    expectedHol.emplace_back(25, May, 2034);
    expectedHol.emplace_back(6, June, 2034);
    expectedHol.emplace_back(17, July, 2034);
    expectedHol.emplace_back(15, August, 2034);
    expectedHol.emplace_back(26, September, 2034);
    expectedHol.emplace_back(27, September, 2034);
    expectedHol.emplace_back(28, September, 2034);
    expectedHol.emplace_back(3, October, 2034);
    expectedHol.emplace_back(9, October, 2034);
    expectedHol.emplace_back(25, December, 2034);
    expectedHol.emplace_back(29, December, 2034);
    expectedHol.emplace_back(1, January, 2035);
    expectedHol.emplace_back(7, February, 2035);
    expectedHol.emplace_back(8, February, 2035);
    expectedHol.emplace_back(9, February, 2035);
    expectedHol.emplace_back(1, March, 2035);
    expectedHol.emplace_back(1, May, 2035);
    expectedHol.emplace_back(7, May, 2035);
    expectedHol.emplace_back(15, May, 2035);
    expectedHol.emplace_back(6, June, 2035);
    expectedHol.emplace_back(17, July, 2035);
    expectedHol.emplace_back(15, August, 2035);
    // expectedHol.emplace_back(15, September, 2035);    // Saturday
    expectedHol.emplace_back(17, September, 2035);
    expectedHol.emplace_back(18, September, 2035);
    expectedHol.emplace_back(3, October, 2035);
    expectedHol.emplace_back(9, October, 2035);
    expectedHol.emplace_back(25, December, 2035);
    expectedHol.emplace_back(31, December, 2035);
    expectedHol.emplace_back(1, January, 2036);
    expectedHol.emplace_back(28, January, 2036);
    expectedHol.emplace_back(29, January, 2036);
    expectedHol.emplace_back(30, January, 2036);
    expectedHol.emplace_back(3, March, 2036);
    expectedHol.emplace_back(1, May, 2036);
    expectedHol.emplace_back(5, May, 2036);
    expectedHol.emplace_back(6, May, 2036);
    expectedHol.emplace_back(6, June, 2036);
    expectedHol.emplace_back(17, July, 2036);
    expectedHol.emplace_back(15, August, 2036);
    expectedHol.emplace_back(3, October, 2036);
    // expectedHol.emplace_back(4, October, 2036);    // Saturday
    expectedHol.emplace_back(6, October, 2036);
    expectedHol.emplace_back(7, October, 2036);
    expectedHol.emplace_back(9, October, 2036);
    expectedHol.emplace_back(25, December, 2036);
    expectedHol.emplace_back(31, December, 2036);
    expectedHol.emplace_back(1, January, 2037);
    // expectedHol.emplace_back(14, February, 2037);    // Saturday
    expectedHol.emplace_back(16, February, 2037);
    expectedHol.emplace_back(17, February, 2037);
    expectedHol.emplace_back(2, March, 2037);
    expectedHol.emplace_back(1, May, 2037);
    expectedHol.emplace_back(5, May, 2037);
    expectedHol.emplace_back(22, May, 2037);
    // expectedHol.emplace_back(6, June, 2037);    // Saturday
    expectedHol.emplace_back(17, July, 2037);
    expectedHol.emplace_back(17, August, 2037);
    expectedHol.emplace_back(23, September, 2037);
    expectedHol.emplace_back(24, September, 2037);
    expectedHol.emplace_back(25, September, 2037);
    expectedHol.emplace_back(5, October, 2037);
    expectedHol.emplace_back(9, October, 2037);
    expectedHol.emplace_back(25, December, 2037);
    expectedHol.emplace_back(31, December, 2037);
    expectedHol.emplace_back(1, January, 2038);
    expectedHol.emplace_back(3, February, 2038);
    expectedHol.emplace_back(4, February, 2038);
    expectedHol.emplace_back(5, February, 2038);
    expectedHol.emplace_back(1, March, 2038);
    // expectedHol.emplace_back(1, May, 2038);    // Saturday
    expectedHol.emplace_back(3, May, 2038);
    expectedHol.emplace_back(5, May, 2038);
    expectedHol.emplace_back(11, May, 2038);
    // expectedHol.emplace_back(6, June, 2038);    // Sunday
    // expectedHol.emplace_back(17, July, 2038);    // Saturday
    expectedHol.emplace_back(19, July, 2038);
    expectedHol.emplace_back(16, August, 2038);
    expectedHol.emplace_back(13, September, 2038);
    expectedHol.emplace_back(14, September, 2038);
    expectedHol.emplace_back(15, September, 2038);
    expectedHol.emplace_back(4, October, 2038);
    expectedHol.emplace_back(11, October, 2038);
    expectedHol.emplace_back(27, December, 2038);
    expectedHol.emplace_back(31, December, 2038);
    // expectedHol.emplace_back(1, January, 2039);    // Saturday
    expectedHol.emplace_back(24, January, 2039);
    expectedHol.emplace_back(25, January, 2039);
    expectedHol.emplace_back(26, January, 2039);
    expectedHol.emplace_back(1, March, 2039);
    // expectedHol.emplace_back(1, May, 2039);    // Sunday
    expectedHol.emplace_back(2, May, 2039);
    expectedHol.emplace_back(3, May, 2039);
    expectedHol.emplace_back(5, May, 2039);
    expectedHol.emplace_back(6, June, 2039);
    // expectedHol.emplace_back(17, July, 2039);    // Sunday
    expectedHol.emplace_back(18, July, 2039);
    expectedHol.emplace_back(15, August, 2039);
    // expectedHol.emplace_back(1, October, 2039);    // Saturday
    expectedHol.emplace_back(3, October, 2039);
    expectedHol.emplace_back(4, October, 2039);
    expectedHol.emplace_back(5, October, 2039);
    expectedHol.emplace_back(10, October, 2039);
    expectedHol.emplace_back(26, December, 2039);
    expectedHol.emplace_back(30, December, 2039);
    // expectedHol.emplace_back(1, January, 2040);    // Sunday
    // expectedHol.emplace_back(11, February, 2040);    // Saturday
    expectedHol.emplace_back(13, February, 2040);
    expectedHol.emplace_back(14, February, 2040);
    expectedHol.emplace_back(1, March, 2040);
    expectedHol.emplace_back(1, May, 2040);
    expectedHol.emplace_back(7, May, 2040);
    expectedHol.emplace_back(18, May, 2040);
    expectedHol.emplace_back(6, June, 2040);
    expectedHol.emplace_back(17, July, 2040);
    expectedHol.emplace_back(15, August, 2040);
    expectedHol.emplace_back(20, September, 2040);
    expectedHol.emplace_back(21, September, 2040);
    // expectedHol.emplace_back(22, September, 2040);    // Saturday
    expectedHol.emplace_back(3, October, 2040);
    expectedHol.emplace_back(9, October, 2040);
    expectedHol.emplace_back(25, December, 2040);
    expectedHol.emplace_back(31, December, 2040);
    expectedHol.emplace_back(1, January, 2041);
    expectedHol.emplace_back(31, January, 2041);
    expectedHol.emplace_back(1, February, 2041);
    // expectedHol.emplace_back(2, February, 2041);    // Saturday
    expectedHol.emplace_back(1, March, 2041);
    expectedHol.emplace_back(1, May, 2041);
    expectedHol.emplace_back(6, May, 2041);
    expectedHol.emplace_back(7, May, 2041);
    expectedHol.emplace_back(6, June, 2041);
    expectedHol.emplace_back(17, July, 2041);
    expectedHol.emplace_back(15, August, 2041);
    expectedHol.emplace_back(9, September, 2041);
    expectedHol.emplace_back(10, September, 2041);
    expectedHol.emplace_back(11, September, 2041);
    expectedHol.emplace_back(3, October, 2041);
    expectedHol.emplace_back(9, October, 2041);
    expectedHol.emplace_back(25, December, 2041);
    expectedHol.emplace_back(31, December, 2041);
    expectedHol.emplace_back(1, January, 2042);
    expectedHol.emplace_back(21, January, 2042);
    expectedHol.emplace_back(22, January, 2042);
    expectedHol.emplace_back(23, January, 2042);
    expectedHol.emplace_back(3, March, 2042);
    expectedHol.emplace_back(1, May, 2042);
    expectedHol.emplace_back(5, May, 2042);
    expectedHol.emplace_back(26, May, 2042);
    expectedHol.emplace_back(6, June, 2042);
    expectedHol.emplace_back(17, July, 2042);
    expectedHol.emplace_back(15, August, 2042);
    // expectedHol.emplace_back(27, September, 2042);    // Saturday
    expectedHol.emplace_back(29, September, 2042);
    expectedHol.emplace_back(30, September, 2042);
    expectedHol.emplace_back(3, October, 2042);
    expectedHol.emplace_back(9, October, 2042);
    expectedHol.emplace_back(25, December, 2042);
    expectedHol.emplace_back(31, December, 2042);
    expectedHol.emplace_back(1, January, 2043);
    expectedHol.emplace_back(9, February, 2043);
    expectedHol.emplace_back(10, February, 2043);
    expectedHol.emplace_back(11, February, 2043);
    expectedHol.emplace_back(2, March, 2043);
    expectedHol.emplace_back(1, May, 2043);
    expectedHol.emplace_back(5, May, 2043);
    expectedHol.emplace_back(18, May, 2043);
    // expectedHol.emplace_back(6, June, 2043);    // Saturday
    expectedHol.emplace_back(17, July, 2043);
    expectedHol.emplace_back(17, August, 2043);
    expectedHol.emplace_back(16, September, 2043);
    expectedHol.emplace_back(17, September, 2043);
    expectedHol.emplace_back(18, September, 2043);
    expectedHol.emplace_back(5, October, 2043);
    expectedHol.emplace_back(9, October, 2043);
    expectedHol.emplace_back(25, December, 2043);
    expectedHol.emplace_back(31, December, 2043);
    expectedHol.emplace_back(1, January, 2044);
    expectedHol.emplace_back(29, January, 2044);
    // expectedHol.emplace_back(30, January, 2044);    // Saturday
    expectedHol.emplace_back(1, February, 2044);
    expectedHol.emplace_back(1, March, 2044);
    // expectedHol.emplace_back(1, May, 2044);    // Sunday
    expectedHol.emplace_back(2, May, 2044);
    expectedHol.emplace_back(5, May, 2044);
    expectedHol.emplace_back(6, May, 2044);
    expectedHol.emplace_back(6, June, 2044);
    // expectedHol.emplace_back(17, July, 2044);    // Sunday
    expectedHol.emplace_back(18, July, 2044);
    expectedHol.emplace_back(15, August, 2044);
    expectedHol.emplace_back(3, October, 2044);
    expectedHol.emplace_back(4, October, 2044);
    expectedHol.emplace_back(5, October, 2044);
    expectedHol.emplace_back(6, October, 2044);
    expectedHol.emplace_back(10, October, 2044);
    expectedHol.emplace_back(26, December, 2044);
    expectedHol.emplace_back(30, December, 2044);
    // expectedHol.emplace_back(1, January, 2045);    // Sunday
    expectedHol.emplace_back(16, February, 2045);
    expectedHol.emplace_back(17, February, 2045);
    // expectedHol.emplace_back(18, February, 2045);    // Saturday
    expectedHol.emplace_back(1, March, 2045);
    expectedHol.emplace_back(1, May, 2045);
    expectedHol.emplace_back(5, May, 2045);
    expectedHol.emplace_back(24, May, 2045);
    expectedHol.emplace_back(6, June, 2045);
    expectedHol.emplace_back(17, July, 2045);
    expectedHol.emplace_back(15, August, 2045);
    expectedHol.emplace_back(25, September, 2045);
    expectedHol.emplace_back(26, September, 2045);
    expectedHol.emplace_back(27, September, 2045);
    expectedHol.emplace_back(3, October, 2045);
    expectedHol.emplace_back(9, October, 2045);
    expectedHol.emplace_back(25, December, 2045);
    expectedHol.emplace_back(29, December, 2045);
    expectedHol.emplace_back(1, January, 2046);
    expectedHol.emplace_back(5, February, 2046);
    expectedHol.emplace_back(6, February, 2046);
    expectedHol.emplace_back(7, February, 2046);
    expectedHol.emplace_back(1, March, 2046);
    expectedHol.emplace_back(1, May, 2046);
    expectedHol.emplace_back(7, May, 2046);
    expectedHol.emplace_back(14, May, 2046);
    expectedHol.emplace_back(6, June, 2046);
    expectedHol.emplace_back(17, July, 2046);
    expectedHol.emplace_back(15, August, 2046);
    expectedHol.emplace_back(14, September, 2046);
    // expectedHol.emplace_back(15, September, 2046);    // Saturday
    expectedHol.emplace_back(17, September, 2046);
    expectedHol.emplace_back(3, October, 2046);
    expectedHol.emplace_back(9, October, 2046);
    expectedHol.emplace_back(25, December, 2046);
    expectedHol.emplace_back(31, December, 2046);
    expectedHol.emplace_back(1, January, 2047);
    expectedHol.emplace_back(25, January, 2047);
    // expectedHol.emplace_back(26, January, 2047);    // Saturday
    expectedHol.emplace_back(28, January, 2047);
    expectedHol.emplace_back(1, March, 2047);
    expectedHol.emplace_back(1, May, 2047);
    expectedHol.emplace_back(2, May, 2047);
    expectedHol.emplace_back(6, May, 2047);
    expectedHol.emplace_back(6, June, 2047);
    expectedHol.emplace_back(17, July, 2047);
    expectedHol.emplace_back(15, August, 2047);
    expectedHol.emplace_back(3, October, 2047);
    expectedHol.emplace_back(4, October, 2047);
    // expectedHol.emplace_back(5, October, 2047);    // Saturday
    expectedHol.emplace_back(7, October, 2047);
    expectedHol.emplace_back(9, October, 2047);
    expectedHol.emplace_back(25, December, 2047);
    expectedHol.emplace_back(31, December, 2047);
    expectedHol.emplace_back(1, January, 2048);
    expectedHol.emplace_back(13, February, 2048);
    expectedHol.emplace_back(14, February, 2048);
    // expectedHol.emplace_back(15, February, 2048);    // Saturday
    expectedHol.emplace_back(2, March, 2048);
    expectedHol.emplace_back(1, May, 2048);
    expectedHol.emplace_back(5, May, 2048);
    expectedHol.emplace_back(20, May, 2048);
    // expectedHol.emplace_back(6, June, 2048);    // Saturday
    expectedHol.emplace_back(17, July, 2048);
    expectedHol.emplace_back(17, August, 2048);
    expectedHol.emplace_back(21, September, 2048);
    expectedHol.emplace_back(22, September, 2048);
    expectedHol.emplace_back(23, September, 2048);
    expectedHol.emplace_back(5, October, 2048);
    expectedHol.emplace_back(9, October, 2048);
    expectedHol.emplace_back(25, December, 2048);
    expectedHol.emplace_back(31, December, 2048);
    expectedHol.emplace_back(1, January, 2049);
    expectedHol.emplace_back(1, February, 2049);
    expectedHol.emplace_back(2, February, 2049);
    expectedHol.emplace_back(3, February, 2049);
    expectedHol.emplace_back(1, March, 2049);
    // expectedHol.emplace_back(1, May, 2049);    // Saturday
    expectedHol.emplace_back(3, May, 2049);
    expectedHol.emplace_back(5, May, 2049);
    expectedHol.emplace_back(10, May, 2049);
    // expectedHol.emplace_back(6, June, 2049);    // Sunday
    // expectedHol.emplace_back(17, July, 2049);    // Saturday
    expectedHol.emplace_back(19, July, 2049);
    expectedHol.emplace_back(16, August, 2049);
    expectedHol.emplace_back(10, September, 2049);
    // expectedHol.emplace_back(11, September, 2049);    // Saturday
    expectedHol.emplace_back(13, September, 2049);
    expectedHol.emplace_back(4, October, 2049);
    expectedHol.emplace_back(11, October, 2049);
    expectedHol.emplace_back(27, December, 2049);
    expectedHol.emplace_back(31, December, 2049);
    // expectedHol.emplace_back(1, January, 2050);    // Saturday
    // expectedHol.emplace_back(22, January, 2050);    // Saturday
    expectedHol.emplace_back(24, January, 2050);
    expectedHol.emplace_back(25, January, 2050);
    expectedHol.emplace_back(1, March, 2050);
    // expectedHol.emplace_back(1, May, 2050);    // Sunday
    expectedHol.emplace_back(2, May, 2050);
    expectedHol.emplace_back(5, May, 2050);
    expectedHol.emplace_back(30, May, 2050);
    expectedHol.emplace_back(6, June, 2050);
    // expectedHol.emplace_back(17, July, 2050);    // Sunday
    expectedHol.emplace_back(18, July, 2050);
    expectedHol.emplace_back(15, August, 2050);
    expectedHol.emplace_back(29, September, 2050);
    expectedHol.emplace_back(30, September, 2050);
    // expectedHol.emplace_back(1, October, 2050);    // Saturday
    expectedHol.emplace_back(3, October, 2050);
    expectedHol.emplace_back(10, October, 2050);
    expectedHol.emplace_back(26, December, 2050);
    expectedHol.emplace_back(30, December, 2050);

    Calendar c = SouthKorea(SouthKorea::KRX);
    checkHolidays(c.holidayList(Date(1, January, 2004), Date(31, December, 2050)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testChinaSSE)
{
    BOOST_TEST_MESSAGE("Testing China Shanghai Stock Exchange holiday list...");

    std::vector<Date> expectedHol;

    // China Shanghai Securities Exchange holiday list in the year 2014
    expectedHol.emplace_back(1, Jan, 2014);
    expectedHol.emplace_back(31, Jan, 2014);
    expectedHol.emplace_back(3, Feb, 2014);
    expectedHol.emplace_back(4, Feb, 2014);
    expectedHol.emplace_back(5, Feb, 2014);
    expectedHol.emplace_back(6, Feb, 2014);
    expectedHol.emplace_back(7, Apr, 2014);
    expectedHol.emplace_back(1, May, 2014);
    expectedHol.emplace_back(2, May, 2014);
    expectedHol.emplace_back(2, Jun, 2014);
    expectedHol.emplace_back(8, Sep, 2014);
    expectedHol.emplace_back(1, Oct, 2014);
    expectedHol.emplace_back(2, Oct, 2014);
    expectedHol.emplace_back(3, Oct, 2014);
    expectedHol.emplace_back(6, Oct, 2014);
    expectedHol.emplace_back(7, Oct, 2014);

    // China Shanghai Securities Exchange holiday list in the year 2015
    expectedHol.emplace_back(1, Jan, 2015);
    expectedHol.emplace_back(2, Jan, 2015);
    expectedHol.emplace_back(18, Feb, 2015);
    expectedHol.emplace_back(19, Feb, 2015);
    expectedHol.emplace_back(20, Feb, 2015);
    expectedHol.emplace_back(23, Feb, 2015);
    expectedHol.emplace_back(24, Feb, 2015);
    expectedHol.emplace_back(6, Apr, 2015);
    expectedHol.emplace_back(1, May, 2015);
    expectedHol.emplace_back(22, Jun, 2015);
    expectedHol.emplace_back(3, Sep, 2015);
    expectedHol.emplace_back(4, Sep, 2015);
    expectedHol.emplace_back(1, Oct, 2015);
    expectedHol.emplace_back(2, Oct, 2015);
    expectedHol.emplace_back(5, Oct, 2015);
    expectedHol.emplace_back(6, Oct, 2015);
    expectedHol.emplace_back(7, Oct, 2015);

    // China Shanghai Securities Exchange holiday list in the year 2016
    expectedHol.emplace_back(1, Jan, 2016);
    expectedHol.emplace_back(8, Feb, 2016);
    expectedHol.emplace_back(9, Feb, 2016);
    expectedHol.emplace_back(10, Feb, 2016);
    expectedHol.emplace_back(11, Feb, 2016);
    expectedHol.emplace_back(12, Feb, 2016);
    expectedHol.emplace_back(4, Apr, 2016);
    expectedHol.emplace_back(2, May, 2016);
    expectedHol.emplace_back(9, Jun, 2016);
    expectedHol.emplace_back(10, Jun, 2016);
    expectedHol.emplace_back(15, Sep, 2016);
    expectedHol.emplace_back(16, Sep, 2016);
    expectedHol.emplace_back(3, Oct, 2016);
    expectedHol.emplace_back(4, Oct, 2016);
    expectedHol.emplace_back(5, Oct, 2016);
    expectedHol.emplace_back(6, Oct, 2016);
    expectedHol.emplace_back(7, Oct, 2016);

    // China Shanghai Securities Exchange holiday list in the year 2017
    expectedHol.emplace_back(2, Jan, 2017);
    expectedHol.emplace_back(27, Jan, 2017);
    expectedHol.emplace_back(30, Jan, 2017);
    expectedHol.emplace_back(31, Jan, 2017);
    expectedHol.emplace_back(1, Feb, 2017);
    expectedHol.emplace_back(2, Feb, 2017);
    expectedHol.emplace_back(3, April, 2017);
    expectedHol.emplace_back(4, April, 2017);
    expectedHol.emplace_back(1, May, 2017);
    expectedHol.emplace_back(29, May, 2017);
    expectedHol.emplace_back(30, May, 2017);
    expectedHol.emplace_back(2, Oct, 2017);
    expectedHol.emplace_back(3, Oct, 2017);
    expectedHol.emplace_back(4, Oct, 2017);
    expectedHol.emplace_back(5, Oct, 2017);
    expectedHol.emplace_back(6, Oct, 2017);

    // China Shanghai Securities Exchange holiday list in the year 2018
    expectedHol.emplace_back(1, Jan, 2018);
    expectedHol.emplace_back(15, Feb, 2018);
    expectedHol.emplace_back(16, Feb, 2018);
    expectedHol.emplace_back(19, Feb, 2018);
    expectedHol.emplace_back(20, Feb, 2018);
    expectedHol.emplace_back(21, Feb, 2018);
    expectedHol.emplace_back(5, April, 2018);
    expectedHol.emplace_back(6, April, 2018);
    expectedHol.emplace_back(30, April, 2018);
    expectedHol.emplace_back(1, May, 2018);
    expectedHol.emplace_back(18, June, 2018);
    expectedHol.emplace_back(24, September, 2018);
    expectedHol.emplace_back(1, Oct, 2018);
    expectedHol.emplace_back(2, Oct, 2018);
    expectedHol.emplace_back(3, Oct, 2018);
    expectedHol.emplace_back(4, Oct, 2018);
    expectedHol.emplace_back(5, Oct, 2018);
    expectedHol.emplace_back(31, December, 2018);

    // China Shanghai Securities Exchange holiday list in the year 2019
    expectedHol.emplace_back(1, Jan, 2019);
    expectedHol.emplace_back(4, Feb, 2019);
    expectedHol.emplace_back(5, Feb, 2019);
    expectedHol.emplace_back(6, Feb, 2019);
    expectedHol.emplace_back(7, Feb, 2019);
    expectedHol.emplace_back(8, Feb, 2019);
    expectedHol.emplace_back(5, April, 2019);
    expectedHol.emplace_back(1, May, 2019);
    expectedHol.emplace_back(2, May, 2019);
    expectedHol.emplace_back(3, May, 2019);
    expectedHol.emplace_back(7, June, 2019);
    expectedHol.emplace_back(13, September, 2019);
    expectedHol.emplace_back(1, October, 2019);
    expectedHol.emplace_back(2, October, 2019);
    expectedHol.emplace_back(3, October, 2019);
    expectedHol.emplace_back(4, October, 2019);
    expectedHol.emplace_back(7, October, 2019);

    // China Shanghai Securities Exchange holiday list in the year 2020
    expectedHol.emplace_back(1, Jan, 2020);
    expectedHol.emplace_back(24, Jan, 2020);
    expectedHol.emplace_back(27, Jan, 2020);
    expectedHol.emplace_back(28, Jan, 2020);
    expectedHol.emplace_back(29, Jan, 2020);
    expectedHol.emplace_back(30, Jan, 2020);
    expectedHol.emplace_back(31, Jan, 2020);
    expectedHol.emplace_back(6, April, 2020);
    expectedHol.emplace_back(1, May, 2020);
    expectedHol.emplace_back(4, May, 2020);
    expectedHol.emplace_back(5, May, 2020);
    expectedHol.emplace_back(25, June, 2020);
    expectedHol.emplace_back(26, June, 2020);
    expectedHol.emplace_back(1, October, 2020);
    expectedHol.emplace_back(2, October, 2020);
    expectedHol.emplace_back(5, October, 2020);
    expectedHol.emplace_back(6, October, 2020);
    expectedHol.emplace_back(7, October, 2020);
    expectedHol.emplace_back(8, October, 2020);

    // China Shanghai Securities Exchange holiday list in the year 2021
    expectedHol.emplace_back(1, Jan, 2021);
    expectedHol.emplace_back(11, Feb, 2021);
    expectedHol.emplace_back(12, Feb, 2021);
    expectedHol.emplace_back(15, Feb, 2021);
    expectedHol.emplace_back(16, Feb, 2021);
    expectedHol.emplace_back(17, Feb, 2021);
    expectedHol.emplace_back(5, April, 2021);
    expectedHol.emplace_back(3, May, 2021);
    expectedHol.emplace_back(4, May, 2021);
    expectedHol.emplace_back(5, May, 2021);
    expectedHol.emplace_back(14, June, 2021);
    expectedHol.emplace_back(20, September, 2021);
    expectedHol.emplace_back(21, September, 2021);
    expectedHol.emplace_back(1, October, 2021);
    expectedHol.emplace_back(4, October, 2021);
    expectedHol.emplace_back(5, October, 2021);
    expectedHol.emplace_back(6, October, 2021);
    expectedHol.emplace_back(7, October, 2021);

    // China Shanghai Securities Exchange holiday list in the year 2022
    expectedHol.emplace_back(3, Jan, 2022);
    expectedHol.emplace_back(31, Jan, 2022);
    expectedHol.emplace_back(1, Feb, 2022);
    expectedHol.emplace_back(2, Feb, 2022);
    expectedHol.emplace_back(3, Feb, 2022);
    expectedHol.emplace_back(4, Feb, 2022);
    expectedHol.emplace_back(4, April, 2022);
    expectedHol.emplace_back(5, April, 2022);
    expectedHol.emplace_back(2, May, 2022);
    expectedHol.emplace_back(3, May, 2022);
    expectedHol.emplace_back(4, May, 2022);
    expectedHol.emplace_back(3, June, 2022);
    expectedHol.emplace_back(12, September, 2022);
    expectedHol.emplace_back(3, October, 2022);
    expectedHol.emplace_back(4, October, 2022);
    expectedHol.emplace_back(5, October, 2022);
    expectedHol.emplace_back(6, October, 2022);
    expectedHol.emplace_back(7, October, 2022);

    // China Shanghai Securities Exchange holiday list in the year 2023
    expectedHol.emplace_back(2, Jan, 2023);
    expectedHol.emplace_back(23, Jan, 2023);
    expectedHol.emplace_back(24, Jan, 2023);
    expectedHol.emplace_back(25, Jan, 2023);
    expectedHol.emplace_back(26, Jan, 2023);
    expectedHol.emplace_back(27, Jan, 2023);
    expectedHol.emplace_back(5, April, 2023);
    expectedHol.emplace_back(1, May, 2023);
    expectedHol.emplace_back(2, May, 2023);
    expectedHol.emplace_back(3, May, 2023);
    expectedHol.emplace_back(22, June, 2023);
    expectedHol.emplace_back(23, June, 2023);
    expectedHol.emplace_back(29, September, 2023);
    expectedHol.emplace_back(2, October, 2023);
    expectedHol.emplace_back(3, October, 2023);
    expectedHol.emplace_back(4, October, 2023);
    expectedHol.emplace_back(5, October, 2023);
    expectedHol.emplace_back(6, October, 2023);

    // China Shanghai Securities Exchange holiday list in the year 2024
    expectedHol.emplace_back(1, Jan, 2024);
    expectedHol.emplace_back(9, Feb, 2024);
    expectedHol.emplace_back(12, Feb, 2024);
    expectedHol.emplace_back(13, Feb, 2024);
    expectedHol.emplace_back(14, Feb, 2024);
    expectedHol.emplace_back(15, Feb, 2024);
    expectedHol.emplace_back(16, Feb, 2024);
    expectedHol.emplace_back(4, April, 2024);
    expectedHol.emplace_back(5, April, 2024);
    expectedHol.emplace_back(1, May, 2024);
    expectedHol.emplace_back(2, May, 2024);
    expectedHol.emplace_back(3, May, 2024);
    expectedHol.emplace_back(10, Jun, 2024);
    expectedHol.emplace_back(16, Sep, 2024);
    expectedHol.emplace_back(17, Sep, 2024);
    expectedHol.emplace_back(1, Oct, 2024);
    expectedHol.emplace_back(2, Oct, 2024);
    expectedHol.emplace_back(3, Oct, 2024);
    expectedHol.emplace_back(4, Oct, 2024);
    expectedHol.emplace_back(7, Oct, 2024);

    // China Shanghai Securities Exchange holiday list in the year 2025
    expectedHol.emplace_back(1, Jan, 2025);
    expectedHol.emplace_back(28, Jan, 2025);
    expectedHol.emplace_back(29, Jan, 2025);
    expectedHol.emplace_back(30, Jan, 2025);
    expectedHol.emplace_back(31, Jan, 2025);
    expectedHol.emplace_back(3, Feb, 2025);
    expectedHol.emplace_back(4, Feb, 2025);
    expectedHol.emplace_back(4, April, 2025);
    expectedHol.emplace_back(1, May, 2025);
    expectedHol.emplace_back(2, May, 2025);
    expectedHol.emplace_back(5, May, 2025);
    expectedHol.emplace_back(2, Jun, 2025);
    expectedHol.emplace_back(1, Oct, 2025);
    expectedHol.emplace_back(2, Oct, 2025);
    expectedHol.emplace_back(3, Oct, 2025);
    expectedHol.emplace_back(6, Oct, 2025);
    expectedHol.emplace_back(7, Oct, 2025);
    expectedHol.emplace_back(8, Oct, 2025);

    // China Shanghai Securities Exchange holiday list in the year 2026
    expectedHol.emplace_back(1, Jan, 2026);
    expectedHol.emplace_back(2, Jan, 2026);
    expectedHol.emplace_back(16, Feb, 2026);
    expectedHol.emplace_back(17, Feb, 2026);
    expectedHol.emplace_back(18, Feb, 2026);
    expectedHol.emplace_back(19, Feb, 2026);
    expectedHol.emplace_back(20, Feb, 2026);
    expectedHol.emplace_back(23, Feb, 2026);
    expectedHol.emplace_back(6, April, 2026);
    expectedHol.emplace_back(1, May, 2026);
    expectedHol.emplace_back(4, May, 2026);
    expectedHol.emplace_back(5, May, 2026);
    expectedHol.emplace_back(19, Jun, 2026);
    expectedHol.emplace_back(25, Sep, 2026);
    expectedHol.emplace_back(1, Oct, 2026);
    expectedHol.emplace_back(2, Oct, 2026);
    expectedHol.emplace_back(5, Oct, 2026);
    expectedHol.emplace_back(6, Oct, 2026);
    expectedHol.emplace_back(7, Oct, 2026);

    // China Shanghai Securities Exchange holiday list in the year 2027
    expectedHol.emplace_back(1, January, 2027);
    expectedHol.emplace_back(5, February, 2027);
    expectedHol.emplace_back(8, February, 2027);
    expectedHol.emplace_back(9, February, 2027);
    expectedHol.emplace_back(10, February, 2027);
    expectedHol.emplace_back(11, February, 2027);
    expectedHol.emplace_back(12, February, 2027);
    expectedHol.emplace_back(5, April, 2027);
    expectedHol.emplace_back(3, May, 2027);
    expectedHol.emplace_back(4, May, 2027);
    expectedHol.emplace_back(5, May, 2027);
    expectedHol.emplace_back(9, June, 2027);
    expectedHol.emplace_back(15, September, 2027);
    expectedHol.emplace_back(1, October, 2027);
    expectedHol.emplace_back(4, October, 2027);
    expectedHol.emplace_back(5, October, 2027);
    expectedHol.emplace_back(6, October, 2027);
    expectedHol.emplace_back(7, October, 2027);

    Calendar c = China(China::SSE);
    checkHolidays(c.holidayList(Date(1, January, 2014), Date(31, December, 2027)), expectedHol);
}

BOOST_AUTO_TEST_CASE(testChinaIB)
{
    BOOST_TEST_MESSAGE("Testing China Inter Bank working weekends list...");

    std::vector<Date> expectedWorkingWeekEnds;

    // China Inter Bank working weekends list in the year 2014
    expectedWorkingWeekEnds.emplace_back(26, Jan, 2014);
    expectedWorkingWeekEnds.emplace_back(8, Feb, 2014);
    expectedWorkingWeekEnds.emplace_back(4, May, 2014);
    expectedWorkingWeekEnds.emplace_back(28, Sep, 2014);
    expectedWorkingWeekEnds.emplace_back(11, Oct, 2014);

    // China Inter Bank working weekends list in the year 2015
    expectedWorkingWeekEnds.emplace_back(4, Jan, 2015);
    expectedWorkingWeekEnds.emplace_back(15, Feb, 2015);
    expectedWorkingWeekEnds.emplace_back(28, Feb, 2015);
    expectedWorkingWeekEnds.emplace_back(6, Sep, 2015);
    expectedWorkingWeekEnds.emplace_back(10, Oct, 2015);

    // China Inter Bank working weekends list in the year 2016
    expectedWorkingWeekEnds.emplace_back(6, Feb, 2016);
    expectedWorkingWeekEnds.emplace_back(14, Feb, 2016);
    expectedWorkingWeekEnds.emplace_back(12, Jun, 2016);
    expectedWorkingWeekEnds.emplace_back(18, Sep, 2016);
    expectedWorkingWeekEnds.emplace_back(8, Oct, 2016);
    expectedWorkingWeekEnds.emplace_back(9, Oct, 2016);

    // China Inter Bank working weekends list in the year 2017
    expectedWorkingWeekEnds.emplace_back(22, Jan, 2017);
    expectedWorkingWeekEnds.emplace_back(4, Feb, 2017);
    expectedWorkingWeekEnds.emplace_back(1, April, 2017);
    expectedWorkingWeekEnds.emplace_back(27, May, 2017);
    expectedWorkingWeekEnds.emplace_back(30, Sep, 2017);

    // China Inter Bank working weekends list in the year 2018
    expectedWorkingWeekEnds.emplace_back(11, Feb, 2018);
    expectedWorkingWeekEnds.emplace_back(24, Feb, 2018);
    expectedWorkingWeekEnds.emplace_back(8, April, 2018);
    expectedWorkingWeekEnds.emplace_back(28, April, 2018);
    expectedWorkingWeekEnds.emplace_back(29, Sep, 2018);
    expectedWorkingWeekEnds.emplace_back(30, Sep, 2018);
    expectedWorkingWeekEnds.emplace_back(29, December, 2018);

    // China Inter Bank working weekends list in the year 2019
    expectedWorkingWeekEnds.emplace_back(2, Feb, 2019);
    expectedWorkingWeekEnds.emplace_back(3, Feb, 2019);
    expectedWorkingWeekEnds.emplace_back(28, April, 2019);
    expectedWorkingWeekEnds.emplace_back(5, May, 2019);
    expectedWorkingWeekEnds.emplace_back(29, September, 2019);
    expectedWorkingWeekEnds.emplace_back(12, October, 2019);

    // China Inter Bank working weekends list in the year 2020
    expectedWorkingWeekEnds.emplace_back(19, January, 2020);
    expectedWorkingWeekEnds.emplace_back(26, April, 2020);
    expectedWorkingWeekEnds.emplace_back(9, May, 2020);
    expectedWorkingWeekEnds.emplace_back(28, June, 2020);
    expectedWorkingWeekEnds.emplace_back(27, September, 2020);
    expectedWorkingWeekEnds.emplace_back(10, October, 2020);

    // China Inter Bank working weekends list in the year 2021
    expectedWorkingWeekEnds.emplace_back(7, Feb, 2021);
    expectedWorkingWeekEnds.emplace_back(20, Feb, 2021);
    expectedWorkingWeekEnds.emplace_back(25, April, 2021);
    expectedWorkingWeekEnds.emplace_back(8, May, 2021);
    expectedWorkingWeekEnds.emplace_back(18, September, 2021);
    expectedWorkingWeekEnds.emplace_back(26, September, 2021);
    expectedWorkingWeekEnds.emplace_back(9, October, 2021);

    // China Inter Bank working weekends list in the year 2022
    expectedWorkingWeekEnds.emplace_back(29, Jan, 2022);
    expectedWorkingWeekEnds.emplace_back(30, Jan, 2022);
    expectedWorkingWeekEnds.emplace_back(2, April, 2022);
    expectedWorkingWeekEnds.emplace_back(24, April, 2022);
    expectedWorkingWeekEnds.emplace_back(7, May, 2022);
    expectedWorkingWeekEnds.emplace_back(8, October, 2022);
    expectedWorkingWeekEnds.emplace_back(9, October, 2022);

    // China Inter Bank working weekends list in the year 2023
    expectedWorkingWeekEnds.emplace_back(28, Jan, 2023);
    expectedWorkingWeekEnds.emplace_back(29, Jan, 2023);
    expectedWorkingWeekEnds.emplace_back(23, April, 2023);
    expectedWorkingWeekEnds.emplace_back(6, May, 2023);
    expectedWorkingWeekEnds.emplace_back(25, June, 2023);
    expectedWorkingWeekEnds.emplace_back(7, October, 2023);
    expectedWorkingWeekEnds.emplace_back(8, October, 2023);

    // China Inter Bank working weekends list in the year 2024
    expectedWorkingWeekEnds.emplace_back(4, Feb, 2024);
    expectedWorkingWeekEnds.emplace_back(18, Feb, 2024);
    expectedWorkingWeekEnds.emplace_back(7, April, 2024);
    expectedWorkingWeekEnds.emplace_back(28, April, 2024);
    expectedWorkingWeekEnds.emplace_back(11, May, 2024);
    expectedWorkingWeekEnds.emplace_back(14, Sep, 2024);
    expectedWorkingWeekEnds.emplace_back(29, Sep, 2024);
    expectedWorkingWeekEnds.emplace_back(12, October, 2024);

    // China Inter Bank working weekends list in the year 2025
    expectedWorkingWeekEnds.emplace_back(26, Jan, 2025);
    expectedWorkingWeekEnds.emplace_back(8, Feb, 2025);
    expectedWorkingWeekEnds.emplace_back(27, Apr, 2025);
    expectedWorkingWeekEnds.emplace_back(28, Sep, 2025);
    expectedWorkingWeekEnds.emplace_back(11, Oct, 2025);

    // China Inter Bank working weekends list in the year 2026
    expectedWorkingWeekEnds.emplace_back(4, Jan, 2026);
    expectedWorkingWeekEnds.emplace_back(14, Feb, 2026);
    expectedWorkingWeekEnds.emplace_back(28, Feb, 2026);
    expectedWorkingWeekEnds.emplace_back(9, May, 2026);
    expectedWorkingWeekEnds.emplace_back(20, Sep, 2026);
    expectedWorkingWeekEnds.emplace_back(10, Oct, 2026);

    // China Inter Bank working weekends list in the year 2027
    expectedWorkingWeekEnds.emplace_back(31, January, 2027);
    expectedWorkingWeekEnds.emplace_back(14, February, 2027);
    expectedWorkingWeekEnds.emplace_back(8, May, 2027);
    expectedWorkingWeekEnds.emplace_back(26, September, 2027);
    expectedWorkingWeekEnds.emplace_back(9, October, 2027);

    Calendar c = China(China::IB);
    Date start(1, Jan, 2014);
    Date end(31, Dec, 2027);

    Size k = 0;

    while (start <= end)
    {
        if (c.isBusinessDay(start) && c.isWeekend(start.weekday()))
        {
            if (expectedWorkingWeekEnds[k] != start)
                BOOST_FAIL("expected working weekend was " << expectedWorkingWeekEnds[k]
                                                           << " while calculated working weekend is " << start);
            ++k;
        }
        ++start;
    }

    if (k != (expectedWorkingWeekEnds.size()))
        BOOST_FAIL("there were " << expectedWorkingWeekEnds.size() << " expected working weekends, while there are "
                                 << k << " calculated working weekends");
}

BOOST_AUTO_TEST_CASE(testMexicoInaugurationDay)
{
    BOOST_TEST_MESSAGE("Testing Mexican Inauguration Day holiday...");

    // The first five Inauguration Days 2024 and later
    std::vector<Date> expectedHol;
    expectedHol.emplace_back(1, Oct, 2024);
    expectedHol.emplace_back(1, Oct, 2030);
    expectedHol.emplace_back(1, Oct, 2036);
    expectedHol.emplace_back(1, Oct, 2042);
    expectedHol.emplace_back(1, Oct, 2048);

    // Some years of non-Inaugurations
    std::vector<Date> expectedWorkingDays;
    expectedWorkingDays.emplace_back(1, Oct, 2018);
    expectedWorkingDays.emplace_back(1, Oct, 2025);
    expectedWorkingDays.emplace_back(1, Oct, 2026);
    expectedWorkingDays.emplace_back(1, Oct, 2027);
    // 2028 falls on a weekend
    expectedWorkingDays.emplace_back(1, Oct, 2029);
    expectedWorkingDays.emplace_back(1, Oct, 2031);
    expectedWorkingDays.emplace_back(1, Oct, 2032);
    // 2033 and 2034 fall on weekends
    expectedWorkingDays.emplace_back(1, Oct, 2035);

    Calendar mexico = Mexico();
    for (auto holiday : expectedHol)
    {
        if (!mexico.isHoliday(holiday))
        {
            BOOST_FAIL("Expected to have an Inauguration Day holiday in the Mexican calendar for date " << holiday);
        }
    }
    for (auto workingDay : expectedWorkingDays)
    {
        if (!mexico.isBusinessDay(workingDay))
        {
            BOOST_FAIL("Did not expect to have a holiday in the Mexican calendar for date " << workingDay);
        }
    }
}


BOOST_AUTO_TEST_CASE(testNewZealand)
{
    BOOST_TEST_MESSAGE("Testing a few holiday rules for New Zealand...");

    auto auckland = NewZealand(NewZealand::Auckland);
    auto wellington = NewZealand(NewZealand::Wellington);

    for (const auto& calendar : {auckland, wellington})
    {
        // mid-week New Year's day
        BOOST_TEST(calendar.isHoliday({1, January, 2025}));
        BOOST_TEST(calendar.isHoliday({2, January, 2025}));
        BOOST_TEST(calendar.isBusinessDay({3, January, 2025}));
        // New Year's day on Sunday
        BOOST_TEST(calendar.isHoliday({1, January, 2023}));
        BOOST_TEST(calendar.isHoliday({2, January, 2023}));
        BOOST_TEST(calendar.isHoliday({3, January, 2023}));
        BOOST_TEST(calendar.isBusinessDay({4, January, 2023}));
        // New Year's day on Saturday
        BOOST_TEST(calendar.isHoliday({1, January, 2022}));
        BOOST_TEST(calendar.isHoliday({2, January, 2022}));
        BOOST_TEST(calendar.isHoliday({3, January, 2022}));
        BOOST_TEST(calendar.isHoliday({4, January, 2022}));
        BOOST_TEST(calendar.isBusinessDay({5, January, 2022}));
        // New Year's day on Friday
        BOOST_TEST(calendar.isHoliday({1, January, 2027}));
        BOOST_TEST(calendar.isHoliday({2, January, 2027}));
        BOOST_TEST(calendar.isHoliday({3, January, 2027}));
        BOOST_TEST(calendar.isHoliday({4, January, 2027}));
        BOOST_TEST(calendar.isBusinessDay({5, January, 2027}));

        // mid-week Christmas day
        BOOST_TEST(calendar.isHoliday({25, December, 2024}));
        BOOST_TEST(calendar.isHoliday({26, December, 2024}));
        BOOST_TEST(calendar.isBusinessDay({27, December, 2024}));
        // Christmas day on Sunday
        BOOST_TEST(calendar.isHoliday({25, December, 2022}));
        BOOST_TEST(calendar.isHoliday({26, December, 2022}));
        BOOST_TEST(calendar.isHoliday({27, December, 2022}));
        BOOST_TEST(calendar.isBusinessDay({28, December, 2022}));
        // Christmas day on Saturday
        BOOST_TEST(calendar.isHoliday({25, December, 2021}));
        BOOST_TEST(calendar.isHoliday({26, December, 2021}));
        BOOST_TEST(calendar.isHoliday({27, December, 2021}));
        BOOST_TEST(calendar.isHoliday({28, December, 2021}));
        BOOST_TEST(calendar.isBusinessDay({29, December, 2021}));
        // Christmas day on Friday
        BOOST_TEST(calendar.isHoliday({25, December, 2026}));
        BOOST_TEST(calendar.isHoliday({26, December, 2026}));
        BOOST_TEST(calendar.isHoliday({27, December, 2026}));
        BOOST_TEST(calendar.isHoliday({28, December, 2026}));
        BOOST_TEST(calendar.isBusinessDay({29, December, 2026}));

        // Waitangi Day is moved to Monday but only since 2013
        BOOST_TEST(calendar.isHoliday({8, February, 2021}));
        BOOST_TEST(calendar.isHoliday({7, February, 2022}));
        BOOST_TEST(calendar.isBusinessDay({8, February, 2010}));
        BOOST_TEST(calendar.isBusinessDay({7, February, 2011}));

        // The same goes for ANZAC Day
        BOOST_TEST(calendar.isHoliday({27, April, 2020}));
        BOOST_TEST(calendar.isHoliday({26, April, 2021}));
        BOOST_TEST(calendar.isBusinessDay({27, April, 2009}));
        BOOST_TEST(calendar.isBusinessDay({26, April, 2010}));
    }

    // different Anniversary Day for the two calendars
    BOOST_TEST(auckland.isBusinessDay({22, January, 2024}));
    BOOST_TEST(wellington.isHoliday({22, January, 2024}));
    BOOST_TEST(auckland.isHoliday({29, January, 2024}));
    BOOST_TEST(wellington.isBusinessDay({29, January, 2024}));
    BOOST_TEST(auckland.isBusinessDay({19, January, 2026}));
    BOOST_TEST(wellington.isHoliday({19, January, 2026}));
    BOOST_TEST(auckland.isHoliday({26, January, 2026}));
    BOOST_TEST(wellington.isBusinessDay({26, January, 2026}));
    BOOST_TEST(auckland.isBusinessDay({25, January, 2027}));
    BOOST_TEST(wellington.isHoliday({25, January, 2027}));
    BOOST_TEST(auckland.isHoliday({1, February, 2027}));
    BOOST_TEST(wellington.isBusinessDay({1, February, 2027}));
}


BOOST_AUTO_TEST_CASE(testTASECalendar)
{
    BOOST_TEST_MESSAGE("Testing TASE calendar...");

    auto c = Israel(Israel::TASE);

    // its weekend in these years was Friday and Saturday, where Calendar::isWeekend answers for the week since 2026
    const auto holidays = [&c](Year y)
    {
        std::vector<Date> result = c.holidayList(Date(1, January, y), Date(31, December, y), true);
        result.erase(std::remove_if(result.begin(), result.end(),
                                    [](const Date& d) { return d.weekday() == Friday || d.weekday() == Saturday; }),
                     result.end());
        return result;
    };

    // with the Knesset election of January 22nd, a day of rest by law, on which the exchange had no session
    std::vector<Date> expected2013 = {
        {22, January, 2013},   {24, February, 2013},  {25, March, 2013},     {26, March, 2013},
        {31, March, 2013},     {1, April, 2013},      {15, April, 2013},     {16, April, 2013},
        {14, May, 2013},       {15, May, 2013},       {16, July, 2013},      {4, September, 2013},
        {5, September, 2013},  {18, September, 2013}, {19, September, 2013}, {25, September, 2013},
        {26, September, 2013},
    };

    checkHolidays(holidays(2013), expected2013);

    std::vector<Date> expected2025 = {
        {13, April, 2025},  {30, April, 2025},     {1, May, 2025},        {1, June, 2025},       {2, June, 2025},
        {3, August, 2025},  {22, September, 2025}, {23, September, 2025}, {24, September, 2025}, {1, October, 2025},
        {2, October, 2025}, {6, October, 2025},    {7, October, 2025},    {13, October, 2025},   {14, October, 2025},
    };

    checkHolidays(holidays(2025), expected2025);
}

BOOST_AUTO_TEST_CASE(testSHIRCalendar)
{
    BOOST_TEST_MESSAGE("Testing SHIR calendar...");

    std::vector<Date> expected = {
        Date(5, May, 2022),        Date(3, June, 2022),       Date(26, September, 2022), Date(27, September, 2022),
        Date(4, October, 2022),    Date(5, October, 2022),    Date(10, October, 2022),   Date(17, October, 2022),
        Date(1, November, 2022),   Date(26, December, 2022),  Date(2, January, 2023),    Date(7, March, 2023),
        Date(8, March, 2023),      Date(5, April, 2023),      Date(6, April, 2023),      Date(7, April, 2023),
        Date(10, April, 2023),     Date(12, April, 2023),     Date(26, April, 2023),     Date(26, May, 2023),
        Date(29, May, 2023),       Date(27, July, 2023),      Date(15, September, 2023), Date(25, September, 2023),
        Date(25, December, 2023),  Date(26, December, 2023),  Date(1, January, 2024),    Date(27, February, 2024),
        Date(25, March, 2024),     Date(29, March, 2024),     Date(22, April, 2024),     Date(23, April, 2024),
        Date(29, April, 2024),     Date(14, May, 2024),       Date(27, May, 2024),       Date(12, June, 2024),
        Date(13, August, 2024),    Date(2, October, 2024),    Date(3, October, 2024),    Date(4, October, 2024),
        Date(11, October, 2024),   Date(17, October, 2024),   Date(24, October, 2024),   Date(25, December, 2024),
        Date(26, December, 2024),  Date(1, January, 2025),    Date(14, March, 2025),     Date(18, April, 2025),
        Date(1, May, 2025),        Date(26, May, 2025),       Date(2, June, 2025),       Date(22, September, 2025),
        Date(23, September, 2025), Date(24, September, 2025), Date(1, October, 2025),    Date(2, October, 2025),
        Date(7, October, 2025),    Date(14, October, 2025),   Date(25, December, 2025),  Date(26, December, 2025),
    };

    auto c = Israel(Israel::SHIR);
    checkHolidays(c.holidayList(Date(5, May, 2022), Date(31, December, 2025)), expected);
}

BOOST_AUTO_TEST_CASE(testSHIRAgainstBankOfIsraelList)
{
    BOOST_TEST_MESSAGE("Testing SHIR's calendar against the Bank of Israel's list for 2026 and 2027...");

    // "The dates in 2026-2027, when SHIR will not be published - (Aside from Saturdays and Sundays)", from the Bank of
    // Israel's Market Operation Department, July 2nd, 2026. Its list for 2027 has no holidays abroad yet, so only its
    // own days are checked for that year.
    const std::vector<Date> expected2026 = {
        Date(1, January, 2026),    Date(3, March, 2026),      Date(4, March, 2026),    Date(1, April, 2026),
        Date(2, April, 2026),      Date(3, April, 2026),      Date(6, April, 2026),    Date(8, April, 2026),
        Date(22, April, 2026),     Date(22, May, 2026),       Date(25, May, 2026),     Date(23, July, 2026),
        Date(11, September, 2026), Date(21, September, 2026), Date(27, October, 2026), Date(25, December, 2026),
        Date(28, December, 2026),
    };
    const std::vector<Date> listed2027 = {
        Date(23, March, 2027),  Date(24, March, 2027),   Date(21, April, 2027), Date(22, April, 2027),
        Date(28, April, 2027),  Date(12, May, 2027),     Date(11, June, 2027),  Date(12, August, 2027),
        Date(1, October, 2027), Date(11, October, 2027),
    };

    const Calendar c = Israel(Israel::SHIR);
    checkHolidays(c.holidayList(Date(1, January, 2026), Date(31, December, 2026)), expected2026);
    for (const Date& d : listed2027)
        BOOST_CHECK_MESSAGE(c.isHoliday(d), d << " should be a holiday");
}

BOOST_AUTO_TEST_CASE(testStartOfMonth)
{
    BOOST_TEST_MESSAGE("Testing start-of-month calculation...");

    Calendar c = TARGET(); // any calendar would be OK

    Date som, counter = Date::minDate() + 2 * Months;
    Date last = Date::maxDate();

    while (counter < last)
    {
        som = c.startOfMonth(counter);
        // check that som is som
        if (!c.isStartOfMonth(som))
            BOOST_FAIL("\n  " << som.weekday() << " " << som << " is not the first business day in " << som.month()
                              << " " << som.year() << " according to " << c.name());
        // check that som is in the same month as counter
        if (som.month() != counter.month())
            BOOST_FAIL("\n  " << som << " is not in the same month as " << counter);
        // Check that previous business day is in a different month
        if (c.advance(som, -1, Days, Unadjusted).month() == som.month())
            BOOST_FAIL("\n  " << c.advance(som, -1, Days, Unadjusted) << " is in the same month as " << som);
        counter = counter + 1;
    }
}

BOOST_AUTO_TEST_CASE(testEndOfMonth)
{
    BOOST_TEST_MESSAGE("Testing end-of-month calculation...");

    Calendar c = TARGET(); // any calendar would be OK

    Date eom, counter = Date::minDate();
    Date last = Date::maxDate() - 2 * Months;

    while (counter <= last)
    {
        eom = c.endOfMonth(counter);
        // check that eom is eom
        if (!c.isEndOfMonth(eom))
            BOOST_FAIL("\n  " << eom.weekday() << " " << eom << " is not the last business day in " << eom.month()
                              << " " << eom.year() << " according to " << c.name());
        // check that eom is in the same month as counter
        if (eom.month() != counter.month())
            BOOST_FAIL("\n  " << eom << " is not in the same month as " << counter);
        // Check that next business day is in a different month
        if (c.advance(eom, 1, Days, Unadjusted).month() == eom.month())
            BOOST_FAIL("\n  " << c.advance(eom, 1, Days, Unadjusted) << " is in the same month as " << eom);
        counter = counter + 1;
    }
}

BOOST_AUTO_TEST_CASE(testBusinessDaysBetween)
{

    BOOST_TEST_MESSAGE("Testing calculation of business days between dates...");

    std::vector<Date> testDates;
    testDates.emplace_back(1, February, 2002);  // isBusinessDay = true
    testDates.emplace_back(4, February, 2002);  // isBusinessDay = true
    testDates.emplace_back(16, May, 2003);      // isBusinessDay = true
    testDates.emplace_back(17, December, 2003); // isBusinessDay = true
    testDates.emplace_back(17, December, 2004); // isBusinessDay = true
    testDates.emplace_back(19, December, 2005); // isBusinessDay = true
    testDates.emplace_back(2, January, 2006);   // isBusinessDay = true
    testDates.emplace_back(13, March, 2006);    // isBusinessDay = true
    testDates.emplace_back(15, May, 2006);      // isBusinessDay = true
    testDates.emplace_back(17, March, 2006);    // isBusinessDay = true
    testDates.emplace_back(15, May, 2006);      // isBusinessDay = true
    testDates.emplace_back(26, July, 2006);     // isBusinessDay = true
    testDates.emplace_back(26, July, 2006);     // isBusinessDay = true
    testDates.emplace_back(27, July, 2006);     // isBusinessDay = true
    testDates.emplace_back(29, July, 2006);     // isBusinessDay = false
    testDates.emplace_back(29, July, 2006);     // isBusinessDay = false

    // default params: from date included, to excluded
    Date::serial_type expected[] = {1, 321, 152, 251, 252, 10, 48, 42, -38, 38, 51, 0, 1, 2, 0};

    // exclude from, include to
    Date::serial_type expected_include_to[] = {1, 321, 152, 251, 252, 10, 48, 42, -38, 38, 51, 0, 1, 1, 0};

    // include both from and to
    Date::serial_type expected_include_all[] = {2, 322, 153, 252, 253, 11, 49, 43, -39, 39, 52, 1, 2, 2, 0};

    // exclude both from and to
    Date::serial_type expected_exclude_all[] = {0, 320, 151, 250, 251, 9, 47, 41, -37, 37, 50, 0, 0, 1, 0};

    Calendar calendar = Brazil();

    for (Size i = 1; i < testDates.size(); i++)
    {
        Integer calculated = calendar.businessDaysBetween(testDates[i - 1], testDates[i], true, false);
        if (calculated != expected[i - 1])
        {
            BOOST_ERROR("from " << testDates[i - 1] << " included"
                                << " to " << testDates[i] << " excluded:\n"
                                << "    calculated: " << calculated << "\n"
                                << "    expected:   " << expected[i - 1]);
        }

        calculated = calendar.businessDaysBetween(testDates[i - 1], testDates[i], false, true);
        if (calculated != expected_include_to[i - 1])
        {
            BOOST_ERROR("from " << testDates[i - 1] << " excluded"
                                << " to " << testDates[i] << " included:\n"
                                << "    calculated: " << calculated << "\n"
                                << "    expected:   " << expected_include_to[i - 1]);
        }

        calculated = calendar.businessDaysBetween(testDates[i - 1], testDates[i], true, true);
        if (calculated != expected_include_all[i - 1])
        {
            BOOST_ERROR("from " << testDates[i - 1] << " included"
                                << " to " << testDates[i] << " included:\n"
                                << "    calculated: " << calculated << "\n"
                                << "    expected:   " << expected_include_all[i - 1]);
        }

        calculated = calendar.businessDaysBetween(testDates[i - 1], testDates[i], false, false);
        if (calculated != expected_exclude_all[i - 1])
        {
            BOOST_ERROR("from " << testDates[i - 1] << " excluded"
                                << " to " << testDates[i] << " excluded:\n"
                                << "    calculated: " << calculated << "\n"
                                << "    expected:   " << expected_exclude_all[i - 1]);
        }
    }
}

BOOST_AUTO_TEST_CASE(testBespokeCalendars)
{

    BOOST_TEST_MESSAGE("Testing bespoke calendars...");

    BespokeCalendar a1;
    BespokeCalendar b1;

    Date testDate1 = Date(4, October, 2008); // Saturday
    Date testDate2 = Date(5, October, 2008); // Sunday
    Date testDate3 = Date(6, October, 2008); // Monday
    Date testDate4 = Date(7, October, 2008); // Tuesday

    if (!a1.isBusinessDay(testDate1))
        BOOST_ERROR(testDate1 << " erroneously detected as holiday");
    if (!a1.isBusinessDay(testDate2))
        BOOST_ERROR(testDate2 << " erroneously detected as holiday");
    if (!a1.isBusinessDay(testDate3))
        BOOST_ERROR(testDate3 << " erroneously detected as holiday");
    if (!a1.isBusinessDay(testDate4))
        BOOST_ERROR(testDate4 << " erroneously detected as holiday");

    if (!b1.isBusinessDay(testDate1))
        BOOST_ERROR(testDate1 << " erroneously detected as holiday");
    if (!b1.isBusinessDay(testDate2))
        BOOST_ERROR(testDate2 << " erroneously detected as holiday");
    if (!b1.isBusinessDay(testDate3))
        BOOST_ERROR(testDate3 << " erroneously detected as holiday");
    if (!b1.isBusinessDay(testDate4))
        BOOST_ERROR(testDate4 << " erroneously detected as holiday");

    a1.addWeekend(Sunday);

    if (!a1.isBusinessDay(testDate1))
        BOOST_ERROR(testDate1 << " erroneously detected as holiday");
    if (a1.isBusinessDay(testDate2))
        BOOST_ERROR(testDate2 << " (Sunday) not detected as weekend");
    if (!a1.isBusinessDay(testDate3))
        BOOST_ERROR(testDate3 << " erroneously detected as holiday");
    if (!a1.isBusinessDay(testDate4))
        BOOST_ERROR(testDate4 << " erroneously detected as holiday");

    if (!b1.isBusinessDay(testDate1))
        BOOST_ERROR(testDate1 << " erroneously detected as holiday");
    if (!b1.isBusinessDay(testDate2))
        BOOST_ERROR(testDate2 << " erroneously detected as holiday");
    if (!b1.isBusinessDay(testDate3))
        BOOST_ERROR(testDate3 << " erroneously detected as holiday");
    if (!b1.isBusinessDay(testDate4))
        BOOST_ERROR(testDate4 << " erroneously detected as holiday");

    a1.addHoliday(testDate3);

    if (!a1.isBusinessDay(testDate1))
        BOOST_ERROR(testDate1 << " erroneously detected as holiday");
    if (a1.isBusinessDay(testDate2))
        BOOST_ERROR(testDate2 << " (Sunday) not detected as weekend");
    if (a1.isBusinessDay(testDate3))
        BOOST_ERROR(testDate3 << " (marked as holiday) not detected");
    if (!a1.isBusinessDay(testDate4))
        BOOST_ERROR(testDate4 << " erroneously detected as holiday");

    if (!b1.isBusinessDay(testDate1))
        BOOST_ERROR(testDate1 << " erroneously detected as holiday");
    if (!b1.isBusinessDay(testDate2))
        BOOST_ERROR(testDate2 << " erroneously detected as holiday");
    if (!b1.isBusinessDay(testDate3))
        BOOST_ERROR(testDate3 << " erroneously detected as holiday");
    if (!b1.isBusinessDay(testDate4))
        BOOST_ERROR(testDate4 << " erroneously detected as holiday");

    BespokeCalendar a2 = a1; // linked to a1

    a2.addWeekend(Saturday);

    if (a1.isBusinessDay(testDate1))
        BOOST_ERROR(testDate1 << " (Saturday) not detected as weekend");
    if (a1.isBusinessDay(testDate2))
        BOOST_ERROR(testDate2 << " (Sunday) not detected as weekend");
    if (a1.isBusinessDay(testDate3))
        BOOST_ERROR(testDate3 << " (marked as holiday) not detected");
    if (!a1.isBusinessDay(testDate4))
        BOOST_ERROR(testDate4 << " erroneously detected as holiday");

    if (a2.isBusinessDay(testDate1))
        BOOST_ERROR(testDate1 << " (Saturday) not detected as weekend");
    if (a2.isBusinessDay(testDate2))
        BOOST_ERROR(testDate2 << " (Sunday) not detected as weekend");
    if (a2.isBusinessDay(testDate3))
        BOOST_ERROR(testDate3 << " (marked as holiday) not detected");
    if (!a2.isBusinessDay(testDate4))
        BOOST_ERROR(testDate4 << " erroneously detected as holiday");

    a2.addHoliday(testDate4);

    if (a1.isBusinessDay(testDate1))
        BOOST_ERROR(testDate1 << " (Saturday) not detected as weekend");
    if (a1.isBusinessDay(testDate2))
        BOOST_ERROR(testDate2 << " (Sunday) not detected as weekend");
    if (a1.isBusinessDay(testDate3))
        BOOST_ERROR(testDate3 << " (marked as holiday) not detected");
    if (a1.isBusinessDay(testDate4))
        BOOST_ERROR(testDate4 << " (marked as holiday) not detected");

    if (a2.isBusinessDay(testDate1))
        BOOST_ERROR(testDate1 << " (Saturday) not detected as weekend");
    if (a2.isBusinessDay(testDate2))
        BOOST_ERROR(testDate2 << " (Sunday) not detected as weekend");
    if (a2.isBusinessDay(testDate3))
        BOOST_ERROR(testDate3 << " (marked as holiday) not detected");
    if (a2.isBusinessDay(testDate4))
        BOOST_ERROR(testDate4 << " (marked as holiday) not detected");
}

#ifdef QL_HIGH_RESOLUTION_DATE
BOOST_AUTO_TEST_CASE(testIntradayAddHolidays)
{

    BOOST_TEST_MESSAGE("Testing addHolidays with enable-intraday...");

    // test cases taken from testModifiedCalendars

    Calendar c1 = TARGET();
    Calendar c2 = UnitedStates(UnitedStates::NYSE);
    Date d1(1, May, 2004);                // holiday for both calendars
    Date d2(26, April, 2004, 0, 0, 1, 1); // business day

    Date d1Mock(1, May, 2004, 1, 1, 0, 0); // holiday for both calendars
    Date d2Mock(26, April, 2004);          // business day

    // this works anyhow because implementation uses day() month() etc
    QL_REQUIRE(c1.isHoliday(d1), "wrong assumption---correct the test");
    QL_REQUIRE(c1.isBusinessDay(d2), "wrong assumption---correct the test");

    QL_REQUIRE(c2.isHoliday(d1), "wrong assumption---correct the test");
    QL_REQUIRE(c2.isBusinessDay(d2), "wrong assumption---correct the test");

    // now with different hourly/min/sec
    QL_REQUIRE(c1.isHoliday(d1Mock), "wrong assumption---correct the test");
    QL_REQUIRE(c1.isBusinessDay(d2Mock), "wrong assumption---correct the test");

    QL_REQUIRE(c2.isHoliday(d1Mock), "wrong assumption---correct the test");
    QL_REQUIRE(c2.isBusinessDay(d2Mock), "wrong assumption---correct the test");


    // modify the TARGET calendar
    c1.removeHoliday(d1);
    c1.addHoliday(d2);

    // test
    if (c1.isHoliday(d1))
        BOOST_FAIL(d1 << " still a holiday for original TARGET instance");
    if (c1.isBusinessDay(d2))
        BOOST_FAIL(d2 << " still a business day for original TARGET instance");

    if (c1.isHoliday(d1Mock))
        BOOST_FAIL(d1Mock << " still a holiday for original TARGET instance"
                          << " and different hours/min/secs");
    if (c1.isBusinessDay(d2Mock))
        BOOST_FAIL(d2Mock << " still a business day for generic TARGET instance"
                          << " and different hours/min/secs");

    // any instance of TARGET should be modified...
    Calendar c3 = TARGET();
    if (c3.isHoliday(d1))
        BOOST_FAIL(d1 << " still a holiday for generic TARGET instance");
    if (c3.isBusinessDay(d2))
        BOOST_FAIL(d2 << " still a business day for generic TARGET instance");

    if (c3.isHoliday(d1Mock))
        BOOST_FAIL(d1Mock << " still a holiday for original TARGET instance"
                          << " and different hours/min/secs");
    if (c3.isBusinessDay(d2Mock))
        BOOST_FAIL(d2Mock << " still a business day for generic TARGET instance"
                          << " and different hours/min/secs");

    // ...but not other calendars
    if (c2.isBusinessDay(d1))
        BOOST_FAIL(d1 << " business day for New York");
    if (c2.isHoliday(d2))
        BOOST_FAIL(d2 << " holiday for New York");

    if (c2.isBusinessDay(d1Mock))
        BOOST_FAIL(d1Mock << " business day for New York"
                          << " and different hours/min/secs");
    if (c2.isHoliday(d2Mock))
        BOOST_FAIL(d2Mock << " holiday for New York"
                          << " and different hours/min/secs");

    // restore original holiday set---test the other way around
    c3.addHoliday(d1Mock);
    c3.removeHoliday(d2Mock);

    if (c1.isBusinessDay(d1))
        BOOST_FAIL(d1 << " still a business day");
    if (c1.isHoliday(d2))
        BOOST_FAIL(d2 << " still a holiday");

    if (c1.isBusinessDay(d1Mock))
        BOOST_FAIL(d1Mock << " still a business day"
                          << " and different hours/min/secs");
    if (c1.isHoliday(d2Mock))
        BOOST_FAIL(d2Mock << " still a holiday and different hours/min/secs");
}
#endif

BOOST_AUTO_TEST_CASE(testDayLists)
{

    BOOST_TEST_MESSAGE("Testing holidayList and businessDaysList...");
    Calendar germany = Germany();
    Date firstDate = Settings::instance().evaluationDate(), endDate = firstDate + 1 * Years;

    // Test that a crossed range returns an empty vector
    BOOST_CHECK_EQUAL(germany.holidayList(endDate, firstDate, true).size(), 0);
    BOOST_CHECK_EQUAL(germany.businessDayList(endDate, firstDate).size(), 0);
    // Test that the range is inclusive on both sides
    BOOST_CHECK_EQUAL(germany.holidayList(firstDate, firstDate, true).size(),
                      static_cast<size_t>(germany.isHoliday(firstDate)));
    BOOST_CHECK_EQUAL(germany.businessDayList(firstDate, firstDate).size(),
                      static_cast<size_t>(germany.isBusinessDay(firstDate)));

    std::vector<Date> holidays = germany.holidayList(firstDate, endDate, true);
    std::vector<Date> businessDays = germany.businessDayList(firstDate, endDate);

    auto it_holidays = holidays.begin(), it_businessDays = businessDays.begin();
    for (Date d = firstDate; d <= endDate; d++)
    {
        if (it_holidays != holidays.end() && it_businessDays != businessDays.end() && d == *it_holidays &&
            d == *it_businessDays)
        {
            BOOST_FAIL("Date " << d << "is both holiday and business day.");
            ++it_holidays;
            ++it_businessDays;
        }
        else if (it_holidays != holidays.end() && d == *it_holidays)
        {
            ++it_holidays;
        }
        else if (it_businessDays != businessDays.end() && d == *it_businessDays)
        {
            ++it_businessDays;
        }
        else
        {
            BOOST_FAIL("Date " << d << "is neither holiday nor business day.");
        }
    }
}

BOOST_AUTO_TEST_CASE(testHongKongExchangeIn2026)
{
    BOOST_TEST_MESSAGE("Testing the Hong Kong exchange's holidays in 2026...");

    // HKEX's circular CT/075/25
    const std::vector<Date> expected = {
        {1, January, 2026}, {17, February, 2026}, {18, February, 2026}, {19, February, 2026}, {3, April, 2026},
        {6, April, 2026},   {7, April, 2026},     {1, May, 2026},       {25, May, 2026},      {19, June, 2026},
        {1, July, 2026},    {1, October, 2026},   {19, October, 2026},  {25, December, 2026},
    };

    const Calendar c = HongKong(HongKong::HKEx);
    checkHolidays(c.holidayList(Date(1, January, 2026), Date(31, December, 2026)), expected);
}

BOOST_AUTO_TEST_CASE(testHongKongExchangeFrom2007To2027)
{
    BOOST_TEST_MESSAGE("Testing the Hong Kong exchange's holidays from 2007 to 2027...");

    // the government's lists of general holidays, on which the exchange doesn't trade, and the days on which it didn't
    // for a typhoon or a rainstorm: 806 and 822 of 2008, 929 of 2011, 814 of 2013, 802 and 1021 of 2016, 823 of 2017,
    // 1013 of 2020 and 2021, 717, 901 and 908 of 2023 and 906 of 2024
    const std::map<Year, std::vector<Integer>> listed = {
        {2007, {101, 219, 220, 405, 406, 409, 501, 524, 619, 702, 926, 1001, 1019, 1225, 1226}},
        {2008, {101, 207, 208, 321, 324, 404, 501, 512, 609, 701, 806, 822, 915, 1001, 1007, 1225, 1226}},
        {2009, {101, 126, 127, 128, 410, 413, 501, 528, 701, 1001, 1026, 1225}},
        {2010, {101, 215, 216, 402, 405, 406, 521, 616, 701, 923, 1001, 1227}},
        {2011, {203, 204, 405, 422, 425, 502, 510, 606, 701, 913, 929, 1005, 1226, 1227}},
        {2012, {102, 123, 124, 125, 404, 406, 409, 501, 702, 1001, 1002, 1023, 1225, 1226}},
        {2013, {101, 211, 212, 213, 329, 401, 404, 501, 517, 612, 701, 814, 920, 1001, 1014, 1225, 1226}},
        {2014, {101, 131, 203, 418, 421, 501, 506, 602, 701, 909, 1001, 1002, 1225, 1226}},
        {2015, {101, 219, 220, 403, 406, 407, 501, 525, 701, 903, 928, 1001, 1021, 1225}},
        {2016, {101, 208, 209, 210, 325, 328, 404, 502, 609, 701, 802, 916, 1010, 1021, 1226, 1227}},
        {2017, {102, 130, 131, 404, 414, 417, 501, 503, 530, 823, 1002, 1005, 1225, 1226}},
        {2018, {101, 216, 219, 330, 402, 405, 501, 522, 618, 702, 925, 1001, 1017, 1225, 1226}},
        {2019, {101, 205, 206, 207, 405, 419, 422, 501, 513, 607, 701, 1001, 1007, 1225, 1226}},
        {2020, {101, 127, 128, 410, 413, 430, 501, 625, 701, 1001, 1002, 1013, 1026, 1225}},
        {2021, {101, 212, 215, 402, 405, 406, 519, 614, 701, 922, 1001, 1013, 1014, 1227}},
        {2022, {201, 202, 203, 405, 415, 418, 502, 509, 603, 701, 912, 1004, 1226, 1227}},
        {2023, {102, 123, 124, 125, 405, 407, 410, 501, 526, 622, 717, 901, 908, 1002, 1023, 1225, 1226}},
        {2024, {101, 212, 213, 329, 401, 404, 501, 515, 610, 701, 906, 918, 1001, 1011, 1225, 1226}},
        {2025, {101, 129, 130, 131, 404, 418, 421, 501, 505, 701, 1001, 1007, 1029, 1225, 1226}},
        {2026, {101, 217, 218, 219, 403, 406, 407, 501, 525, 619, 701, 1001, 1019, 1225}},
        {2027, {101, 208, 209, 326, 329, 405, 513, 609, 701, 916, 1001, 1008, 1227}}};
    const Calendar c = HongKong(HongKong::HKEx);
    checkYears(c, listed);

    // the day after Christmas and Boxing Day, when one or both fall on a weekend, before those lists
    BOOST_CHECK(c.isHoliday(Date(27, December, 2004)));
    BOOST_CHECK(c.isHoliday(Date(27, December, 2005)));
}

BOOST_AUTO_TEST_CASE(testSingaporeExchangeIn2027)
{
    BOOST_TEST_MESSAGE("Testing the Singapore exchange's holidays in 2027...");

    // from the public holidays the Ministry of Manpower gives for that year, on weekdays
    const std::vector<Date> expected = {
        {1, January, 2027}, {8, February, 2027}, {10, March, 2027}, {26, March, 2027},
        {17, May, 2027},    {20, May, 2027},     {9, August, 2027}, {28, October, 2027},
    };

    const Calendar c = Singapore(Singapore::SGX);
    checkHolidays(c.holidayList(Date(1, January, 2027), Date(31, December, 2027)), expected);
}

BOOST_AUTO_TEST_CASE(testSouthAfricaIn2026)
{
    BOOST_TEST_MESSAGE("Testing South Africa's holidays in 2026...");

    const std::vector<Date> expected = {
        {1, January, 2026},   {3, April, 2026},     {6, April, 2026},      {27, April, 2026},   {1, May, 2026},
        {16, June, 2026},     {10, August, 2026},   {24, September, 2026}, {4, November, 2026}, // local elections
        {16, December, 2026}, {25, December, 2026},
    };

    const Calendar c = SouthAfrica();
    checkHolidays(c.holidayList(Date(1, January, 2026), Date(31, December, 2026)), expected);
    BOOST_CHECK(c.isBusinessDay(Date(4, November, 2025)));
}

BOOST_AUTO_TEST_CASE(testFranceSettlementMovesWithEaster)
{
    BOOST_TEST_MESSAGE("Testing that France's Ascension and Whit Monday move with Easter...");

    const Calendar c = France(France::Settlement);

    const std::vector<Date> expected2024 = {
        {1, January, 2024}, {1, April, 2024},   {1, May, 2024},      {8, May, 2024},       {9, May, 2024},
        {20, May, 2024},    {15, August, 2024}, {1, November, 2024}, {11, November, 2024}, {25, December, 2024},
    };
    checkHolidays(c.holidayList(Date(1, January, 2024), Date(31, December, 2024)), expected2024);

    const std::vector<Date> expected2025 = {
        {1, January, 2025}, {21, April, 2025}, {1, May, 2025},     {8, May, 2025},       {29, May, 2025},
        {9, June, 2025},    {14, July, 2025},  {15, August, 2025}, {11, November, 2025}, {25, December, 2025},
    };
    checkHolidays(c.holidayList(Date(1, January, 2025), Date(31, December, 2025)), expected2025);
}

BOOST_AUTO_TEST_CASE(testRomaniaExchangeIn2026)
{
    BOOST_TEST_MESSAGE("Testing the Bucharest Stock Exchange's holidays of 2026...");

    // from BVB's schedule of trading sessions
    const std::vector<Date> expected = {
        {1, January, 2026},   {2, January, 2026},  {6, January, 2026},   {7, January, 2026},
        {10, April, 2026},    {13, April, 2026},   {1, May, 2026},       {1, June, 2026},
        {30, November, 2026}, {1, December, 2026}, {25, December, 2026},
    };
    const Calendar c = Romania(Romania::BVB);
    checkHolidays(c.holidayList(Date(1, January, 2026), Date(31, December, 2026)), expected);
}

BOOST_AUTO_TEST_CASE(testRomaniaPublicHolidaysFromWhenTheyWereAdded)
{
    BOOST_TEST_MESSAGE("Testing the years from which Romania's newer public holidays apply...");

    const Calendar c = Romania(Romania::Public);

    // Good Friday, the last Friday before Orthodox Easter, from 2018
    BOOST_CHECK(c.isBusinessDay(Date(14, April, 2017)));
    BOOST_CHECK(c.isHoliday(Date(6, April, 2018)));
    BOOST_CHECK(c.isHoliday(Date(18, April, 2025)));
    // and not the Western one, a week before it in 2026
    BOOST_CHECK(c.isBusinessDay(Date(3, April, 2026)));

    // Epiphany and St John the Baptist, added in 2023 and first on weekdays since then in 2025
    BOOST_CHECK(c.isBusinessDay(Date(6, January, 2022)));
    BOOST_CHECK(c.isBusinessDay(Date(7, January, 2022)));
    BOOST_CHECK(c.isHoliday(Date(6, January, 2025)));
    BOOST_CHECK(c.isHoliday(Date(7, January, 2025)));
}

BOOST_AUTO_TEST_CASE(testBotswanaPublicHolidaysAct)
{
    BOOST_TEST_MESSAGE("Testing Botswana's calendar against its Public Holidays Act...");

    const Calendar c = Botswana();

    // from the Botswana Stock Exchange's list of market holidays
    const std::vector<Date> expected2026 = {
        {1, January, 2026},    {2, January, 2026}, {3, April, 2026},     {6, April, 2026}, {1, May, 2026},
        {14, May, 2026},       {15, May, 2026},    {1, July, 2026},      {20, July, 2026}, {21, July, 2026},
        {30, September, 2026}, {1, October, 2026}, {25, December, 2026},
    };
    checkHolidays(c.holidayList(Date(1, January, 2026), Date(31, December, 2026)), expected2026);

    // the provisos of the Act: a holiday on a Sunday moves to Monday, and January 2nd, October 1st or
    // Boxing Day on a Monday brings the following Tuesday
    BOOST_CHECK(c.isHoliday(Date(3, January, 2022))); // January 2nd on a Sunday
    BOOST_CHECK(c.isBusinessDay(Date(4, January, 2022)));
    BOOST_CHECK(c.isHoliday(Date(3, January, 2023))); // January 2nd on a Monday
    BOOST_CHECK(c.isBusinessDay(Date(4, January, 2023)));
    BOOST_CHECK(c.isHoliday(Date(1, October, 2018))); // September 30th on a Sunday, and October 1st on a Monday
    BOOST_CHECK(c.isHoliday(Date(2, October, 2018)));
    BOOST_CHECK(c.isBusinessDay(Date(3, October, 2018)));
    BOOST_CHECK(c.isHoliday(Date(2, October, 2023))); // September 30th on a Saturday, and October 1st on a Sunday
    BOOST_CHECK(c.isBusinessDay(Date(3, October, 2023)));
    BOOST_CHECK(c.isHoliday(Date(27, December, 2021))); // Boxing Day on a Sunday
    BOOST_CHECK(c.isBusinessDay(Date(28, December, 2021)));
    BOOST_CHECK(c.isHoliday(Date(26, December, 2022))); // Christmas on a Sunday, and Boxing Day on a Monday
    BOOST_CHECK(c.isHoliday(Date(27, December, 2022)));
    BOOST_CHECK(c.isBusinessDay(Date(28, December, 2022)));

    // the second day and the Tuesday are in every year, and the holiday for President Mogae in only one
    BOOST_CHECK(c.isHoliday(Date(2, January, 2025)));
    BOOST_CHECK(c.isBusinessDay(Date(3, January, 2025)));
    BOOST_CHECK(c.isHoliday(Date(22, July, 2025)));
    BOOST_CHECK(c.isBusinessDay(Date(23, July, 2025)));
    BOOST_CHECK(c.isBusinessDay(Date(15, May, 2025)));
}

BOOST_AUTO_TEST_CASE(testItalySettlementOnSaintFrancis)
{
    BOOST_TEST_MESSAGE("Testing Italy's national holiday of Saint Francis...");

    const Calendar c = Italy(Italy::Settlement);

    // law 151 of 2025 applies from 2026, when October 4th is a Sunday
    BOOST_CHECK(c.isBusinessDay(Date(4, October, 2024)));
    BOOST_CHECK(c.isHoliday(Date(4, October, 2027)));
    BOOST_CHECK(c.isHoliday(Date(4, October, 2028)));

    const std::vector<Date> expected2027 = {
        {1, January, 2027}, {6, January, 2027},  {29, March, 2027},   {2, June, 2027},
        {4, October, 2027}, {1, November, 2027}, {8, December, 2027},
    };
    checkHolidays(c.holidayList(Date(1, January, 2027), Date(31, December, 2027)), expected2027);
}

BOOST_AUTO_TEST_CASE(testItalyExchangeAgainstItsCalendars)
{
    BOOST_TEST_MESSAGE("Testing the Milan Stock Exchange against its published calendars...");

    const std::vector<Date> expected = {
        {1, January, 2024},
        {29, March, 2024},
        {1, April, 2024},
        {1, May, 2024},
        {15, August, 2024},
        {24, December, 2024},
        {25, December, 2024},
        {26, December, 2024},
        {31, December, 2024},

        {1, January, 2025},
        {18, April, 2025},
        {21, April, 2025},
        {1, May, 2025},
        {15, August, 2025},
        {24, December, 2025},
        {25, December, 2025},
        {26, December, 2025},
        {31, December, 2025},

        {1, January, 2026},
        {3, April, 2026},
        {6, April, 2026},
        {1, May, 2026},
        {24, December, 2026},
        {25, December, 2026},
        {31, December, 2026},

        // December 24th and 31st are half days from here on
        {1, January, 2027},
        {26, March, 2027},
        {29, March, 2027},
    };
    const Calendar c = Italy(Italy::Exchange);
    checkHolidays(c.holidayList(Date(1, January, 2024), Date(31, December, 2027)), expected);
}

BOOST_AUTO_TEST_CASE(testTaiwanExchangeIn2025And2026)
{
    BOOST_TEST_MESSAGE("Testing the Taiwan Stock Exchange's holidays of 2025 and 2026...");

    // from TWSE's holiday schedule, with the two days before each Lunar New Year when it settles but doesn't trade
    std::vector<Date> expected = {
        {1, January, 2025},   {23, January, 2025},  {24, January, 2025},  {27, January, 2025},   {28, January, 2025},
        {29, January, 2025},  {30, January, 2025},  {31, January, 2025},  {28, February, 2025},  {3, April, 2025},
        {4, April, 2025},     {1, May, 2025},       {30, May, 2025},      {29, September, 2025}, {6, October, 2025},
        {10, October, 2025},  {24, October, 2025},  {25, December, 2025},

        {1, January, 2026},   {12, February, 2026}, {13, February, 2026}, {16, February, 2026},  {17, February, 2026},
        {18, February, 2026}, {19, February, 2026}, {20, February, 2026}, {27, February, 2026},  {3, April, 2026},
        {6, April, 2026},     {1, May, 2026},       {19, June, 2026},     {25, September, 2026}, {28, September, 2026},
        {9, October, 2026},   {26, October, 2026},  {25, December, 2026},
    };
    expected.emplace_back(10, July, 2026); // closed for typhoons
    expected.emplace_back(23, October, 2026);
    const Calendar c = Taiwan();
    checkHolidays(c.holidayList(Date(1, January, 2025), Date(31, December, 2026)), expected);
}

BOOST_AUTO_TEST_CASE(testTaiwanExchangeIn2027)
{
    BOOST_TEST_MESSAGE("Testing the Taiwan Stock Exchange's holidays of 2027...");

    // from TWSE's holiday schedule, as those of 2025 and 2026
    checkYears(
        Taiwan(),
        {{2027, {101, 202, 203, 204, 205, 208, 209, 210, 301, 405, 406, 430, 609, 915, 928, 1011, 1025, 1224, 1231}}});
}

BOOST_AUTO_TEST_CASE(testTaiwanMovesHolidaysOffWeekends)
{
    BOOST_TEST_MESSAGE("Testing that Taiwan moves its fixed holidays off weekends since 2015...");

    const Calendar c = Taiwan();

    // on a Saturday to Friday, and on a Sunday to Monday
    const std::vector<Date> moved = {
        {27, February, 2015}, {9, October, 2015},   {29, February, 2016},  {2, May, 2016},      {2, January, 2017},
        {9, October, 2020},   {1, March, 2021},     {30, April, 2021},     {11, October, 2021}, {31, December, 2021},
        {2, May, 2022},       {2, January, 2023},   {29, September, 2025}, {24, October, 2025}, {27, February, 2026},
        {9, October, 2026},   {26, October, 2026},  {1, March, 2027},      {30, April, 2027},   {11, October, 2027},
        {24, December, 2027}, {31, December, 2027},
    };
    for (const Date& date : moved)
        BOOST_CHECK_MESSAGE(c.isHoliday(date), date << " should be a holiday");

    const std::vector<Date> notMoved = {
        {27, February, 2009}, // before 2015
        {1, March, 2032},     // February has a 29th, and the 28th is a Saturday, so it's the Friday before
        {24, December, 2021}, // Constitution Day is a holiday only from 2025
        {25, December, 2024},
    };
    for (const Date& date : notMoved)
        BOOST_CHECK_MESSAGE(c.isBusinessDay(date), date << " should be a business day");
    BOOST_CHECK(c.isHoliday(Date(27, February, 2032)));
}

BOOST_AUTO_TEST_CASE(testSaudiArabiaAgainstTheExchangesNotices)
{
    BOOST_TEST_MESSAGE("Testing Saudi Arabia's Eid holidays and Founding Day against the exchange's notices...");

    const Calendar c = SaudiArabia();

    // what the notices close between January and National Day, year by year; the last session
    // before a holiday and the first one after it stay open
    const std::vector<std::vector<Date>> closures = {
        {Date(3, July, 2016), Date(4, July, 2016), Date(5, July, 2016), Date(6, July, 2016), Date(7, July, 2016),
         Date(11, September, 2016), Date(12, September, 2016), Date(13, September, 2016), Date(14, September, 2016),
         Date(15, September, 2016)},
        {Date(25, June, 2017), Date(26, June, 2017), Date(27, June, 2017), Date(28, June, 2017), Date(29, June, 2017),
         Date(30, August, 2017), Date(31, August, 2017), Date(3, September, 2017), Date(4, September, 2017),
         Date(5, September, 2017)},
        {Date(13, June, 2018), Date(14, June, 2018), Date(17, June, 2018), Date(18, June, 2018), Date(19, June, 2018),
         Date(19, August, 2018), Date(20, August, 2018), Date(21, August, 2018), Date(22, August, 2018),
         Date(23, August, 2018)},
        {Date(2, June, 2019), Date(3, June, 2019), Date(4, June, 2019), Date(5, June, 2019), Date(6, June, 2019),
         Date(11, August, 2019), Date(12, August, 2019), Date(13, August, 2019), Date(14, August, 2019),
         Date(15, August, 2019)},
        {Date(24, May, 2020), Date(25, May, 2020), Date(26, May, 2020), Date(27, May, 2020), Date(28, May, 2020),
         Date(29, July, 2020), Date(30, July, 2020), Date(2, August, 2020), Date(3, August, 2020),
         Date(4, August, 2020)},
        {Date(11, May, 2021), Date(12, May, 2021), Date(13, May, 2021), Date(16, May, 2021), Date(18, July, 2021),
         Date(19, July, 2021), Date(20, July, 2021), Date(21, July, 2021), Date(22, July, 2021)},
        {Date(22, February, 2022), Date(1, May, 2022), Date(2, May, 2022), Date(3, May, 2022), Date(4, May, 2022),
         Date(5, May, 2022), Date(7, July, 2022), Date(10, July, 2022), Date(11, July, 2022), Date(12, July, 2022)},
        {Date(22, February, 2023), Date(18, April, 2023), Date(19, April, 2023), Date(20, April, 2023),
         Date(23, April, 2023), Date(24, April, 2023), Date(25, June, 2023), Date(26, June, 2023), Date(27, June, 2023),
         Date(28, June, 2023), Date(29, June, 2023)},
        {Date(22, February, 2024), Date(7, April, 2024), Date(8, April, 2024), Date(9, April, 2024),
         Date(10, April, 2024), Date(11, April, 2024), Date(16, June, 2024), Date(17, June, 2024), Date(18, June, 2024),
         Date(19, June, 2024), Date(20, June, 2024)},
        {Date(23, February, 2025), Date(30, March, 2025), Date(31, March, 2025), Date(1, April, 2025),
         Date(2, April, 2025), Date(5, June, 2025), Date(8, June, 2025), Date(9, June, 2025), Date(10, June, 2025)},
        {Date(22, February, 2026), Date(17, March, 2026), Date(18, March, 2026), Date(19, March, 2026),
         Date(22, March, 2026), Date(23, March, 2026), Date(24, May, 2026), Date(25, May, 2026), Date(26, May, 2026),
         Date(27, May, 2026), Date(28, May, 2026)},
        {Date(22, February, 2027), Date(7, March, 2027), Date(8, March, 2027), Date(9, March, 2027),
         Date(10, March, 2027), Date(11, March, 2027), Date(16, May, 2027), Date(17, May, 2027), Date(18, May, 2027),
         Date(19, May, 2027), Date(20, May, 2027)},
        {Date(22, February, 2028), Date(27, February, 2028), Date(28, February, 2028), Date(29, February, 2028),
         Date(1, March, 2028), Date(2, March, 2028), Date(3, May, 2028), Date(4, May, 2028), Date(7, May, 2028),
         Date(8, May, 2028), Date(9, May, 2028)},
        {Date(12, February, 2029), Date(13, February, 2029), Date(14, February, 2029), Date(15, February, 2029),
         Date(18, February, 2029), Date(22, February, 2029), Date(22, April, 2029), Date(23, April, 2029),
         Date(24, April, 2029), Date(25, April, 2029), Date(26, April, 2029)},
    };
    for (const std::vector<Date>& days : closures)
    {
        const Year y = days.front().year();
        checkHolidays(c.holidayList(Date(1, January, y), Date(20, September, y)), days);
    }

    // Founding Day goes to the Thursday before a Friday and the Sunday after a Saturday
    BOOST_CHECK(c.isHoliday(Date(21, February, 2030)));
    BOOST_CHECK(c.isBusinessDay(Date(24, February, 2030)));
    BOOST_CHECK(c.isHoliday(Date(23, February, 2031)));
    BOOST_CHECK(c.isBusinessDay(Date(20, February, 2031)));
    // and it starts in 2022: these are a Monday, the Thursday before a Friday, and the Sunday after a Saturday
    BOOST_CHECK(c.isBusinessDay(Date(22, February, 2021)));
    BOOST_CHECK(c.isBusinessDay(Date(21, February, 2019)));
    BOOST_CHECK(c.isBusinessDay(Date(23, February, 2020)));

    // the only notices found before 2016 are for Eid Al-Adha of 2012 and Eid Al-Fitr of 2015
    BOOST_CHECK(c.isBusinessDay(Date(24, October, 2012)));
    BOOST_CHECK(c.isHoliday(Date(27, October, 2012)));
    BOOST_CHECK(c.isHoliday(Date(31, October, 2012)));
    BOOST_CHECK(c.isBusinessDay(Date(3, November, 2012)));
    BOOST_CHECK(c.isBusinessDay(Date(15, July, 2015)));
    BOOST_CHECK(c.isHoliday(Date(16, July, 2015)));
    BOOST_CHECK(c.isHoliday(Date(21, July, 2015)));
    BOOST_CHECK(c.isBusinessDay(Date(22, July, 2015)));
}

BOOST_AUTO_TEST_CASE(testSaudiArabiaNationalDayOffWeekends)
{
    BOOST_TEST_MESSAGE("Testing that Saudi Arabia's National Day moves off a weekend...");

    const Calendar c = SaudiArabia();

    // on a Friday it goes to the Thursday before
    for (Year y : {2016, 2022, 2033})
    {
        BOOST_CHECK(c.isHoliday(Date(22, September, y)));
        BOOST_CHECK(c.isBusinessDay(Date(25, September, y)));
    }
    // on a Saturday it goes to the Sunday after
    for (Year y : {2017, 2023, 2028})
    {
        BOOST_CHECK(c.isBusinessDay(Date(21, September, y)));
        BOOST_CHECK(c.isHoliday(Date(24, September, y)));
        BOOST_CHECK(c.isBusinessDay(Date(25, September, y)));
    }
    // on any other day it stays where it is
    BOOST_CHECK(c.isBusinessDay(Date(22, September, 2024)));
    BOOST_CHECK(c.isHoliday(Date(23, September, 2024)));
    BOOST_CHECK(c.isBusinessDay(Date(24, September, 2024)));

    // in the old week a Saturday was a working day, so the Saturday of 2006 moved nothing...
    BOOST_CHECK(c.isHoliday(Date(23, September, 2006)));
    BOOST_CHECK(c.isBusinessDay(Date(24, September, 2006)));
    // ...and the Thursday of 2010 was part of the weekend, so it was kept on the day before
    BOOST_CHECK(c.isBusinessDay(Date(21, September, 2010)));
    BOOST_CHECK(c.isHoliday(Date(22, September, 2010)));
    BOOST_CHECK(c.isBusinessDay(Date(25, September, 2010)));
    // on the Friday of 2005 and of 2011 it went to the Saturday after, by royal decree
    BOOST_CHECK(c.isHoliday(Date(24, September, 2005)));
    BOOST_CHECK(c.isBusinessDay(Date(25, September, 2005)));
    BOOST_CHECK(c.isHoliday(Date(24, September, 2011)));

    // it has been a public holiday since 2005, and the market traded on it before, on a Thursday in 2004
    for (Year y : {2002, 2003, 2004})
        BOOST_CHECK(c.isBusinessDay(Date(23, September, y)));
}

BOOST_AUTO_TEST_CASE(testSaudiArabiaThursdaySessions)
{
    BOOST_TEST_MESSAGE("Testing that Saudi Arabia's exchange held Thursday sessions from 1994 to 2006...");

    const Calendar c = SaudiArabia();

    // added from May 28th, 1994, by the CMA's history of the market...
    BOOST_CHECK(c.isHoliday(Date(26, May, 1994)));
    BOOST_CHECK(c.isBusinessDay(Date(2, June, 1994)));
    BOOST_CHECK(c.isBusinessDay(Date(1, June, 2000)));
    // ...and cancelled from June 15th, 2006, by its notice; Fridays stayed closed throughout
    BOOST_CHECK(c.isBusinessDay(Date(8, June, 2006)));
    BOOST_CHECK(c.isHoliday(Date(9, June, 2006)));
    BOOST_CHECK(c.isHoliday(Date(15, June, 2006)));

    // extended by royal order
    BOOST_CHECK(c.isHoliday(Date(23, September, 2018)));
    BOOST_CHECK(c.isHoliday(Date(24, September, 2018)));
    BOOST_CHECK(c.isBusinessDay(Date(25, September, 2018)));

    // declared by royal order after the World Cup match against Argentina
    BOOST_CHECK(c.isBusinessDay(Date(22, November, 2022)));
    BOOST_CHECK(c.isHoliday(Date(23, November, 2022)));
    BOOST_CHECK(c.isBusinessDay(Date(24, November, 2022)));
}

BOOST_AUTO_TEST_CASE(testSaudiArabiaAgainstReportedTradingDays)
{
    BOOST_TEST_MESSAGE("Testing Saudi Arabia's calendar against the exchange's reported trading days...");

    const Calendar c = SaudiArabia();

    struct Period
    {
        Date from, to;
        Date::serial_type tradingDays;
    };
    // the exchange's annual and interim statistical reports; none found for the whole of 2018 or 2023
    const Period periods[] = {
        {Date(1, January, 2012), Date(31, December, 2012), 251},
        {Date(1, January, 2013), Date(31, December, 2013), 248},
        {Date(1, January, 2014), Date(31, December, 2014), 250},
        {Date(1, January, 2015), Date(31, December, 2015), 251},
        {Date(1, January, 2013), Date(31, March, 2013), 64},
        {Date(1, April, 2013), Date(30, June, 2013), 64},
        {Date(1, July, 2013), Date(30, September, 2013), 59},
        {Date(1, October, 2013), Date(31, December, 2013), 61},
        {Date(1, January, 2016), Date(31, December, 2016), 249},
        {Date(1, January, 2017), Date(31, December, 2017), 250},
        {Date(1, January, 2019), Date(31, December, 2019), 250},
        {Date(1, January, 2020), Date(31, December, 2020), 251},
        {Date(1, January, 2021), Date(31, December, 2021), 250},
        {Date(1, January, 2022), Date(31, December, 2022), 248},
        {Date(1, January, 2024), Date(31, December, 2024), 250},
        {Date(1, January, 2025), Date(31, December, 2025), 251},
        {Date(1, January, 2023), Date(30, September, 2023), 183},
        {Date(1, January, 2024), Date(30, September, 2024), 184},
        {Date(1, January, 2020), Date(31, March, 2020), 65},
        {Date(1, January, 2021), Date(31, March, 2021), 64},
        {Date(1, January, 2020), Date(30, June, 2020), 125},
        {Date(1, January, 2021), Date(30, June, 2021), 125},
    };
    for (const Period& p : periods)
    {
        BOOST_CHECK_MESSAGE(c.businessDaysBetween(p.from, p.to, true, true) == p.tradingDays,
                            "from " << p.from << " to " << p.to << ": calculated "
                                    << c.businessDaysBetween(p.from, p.to, true, true) << ", reported "
                                    << p.tradingDays);
    }
}

BOOST_AUTO_TEST_CASE(testIndonesiaExchangeAgainstItsSessions)
{
    BOOST_TEST_MESSAGE("Testing Indonesia's holidays against the sessions the exchange held...");

    const Calendar c = Indonesia();

    // the weekdays with no session, year by year: until November 2025 the weekdays on which four
    // banks' shares didn't trade, less days missing from that data; after that the exchange's calendar
    const std::vector<std::vector<Date>> closures = {
        {Date(1, January, 2015), Date(19, February, 2015), Date(3, April, 2015), Date(1, May, 2015),
         Date(14, May, 2015), Date(2, June, 2015), Date(16, July, 2015), Date(17, July, 2015), Date(20, July, 2015),
         Date(21, July, 2015), Date(17, August, 2015), Date(24, September, 2015), Date(14, October, 2015),
         Date(9, December, 2015), Date(24, December, 2015), Date(25, December, 2015), Date(31, December, 2015)},
        {Date(1, January, 2016), Date(8, February, 2016), Date(9, March, 2016), Date(25, March, 2016),
         Date(5, May, 2016), Date(6, May, 2016), Date(4, July, 2016), Date(5, July, 2016), Date(6, July, 2016),
         Date(7, July, 2016), Date(8, July, 2016), Date(17, August, 2016), Date(12, September, 2016),
         Date(12, December, 2016), Date(26, December, 2016)},
        {Date(2, January, 2017),   Date(15, February, 2017), Date(28, March, 2017),     Date(14, April, 2017),
         Date(19, April, 2017),    Date(24, April, 2017),    Date(1, May, 2017),        Date(11, May, 2017),
         Date(25, May, 2017),      Date(1, June, 2017),      Date(23, June, 2017),      Date(26, June, 2017),
         Date(27, June, 2017),     Date(28, June, 2017),     Date(29, June, 2017),      Date(30, June, 2017),
         Date(17, August, 2017),   Date(1, September, 2017), Date(21, September, 2017), Date(1, December, 2017),
         Date(25, December, 2017), Date(26, December, 2017)},
        {Date(1, January, 2018),    Date(16, February, 2018), Date(30, March, 2018),    Date(1, May, 2018),
         Date(10, May, 2018),       Date(29, May, 2018),      Date(1, June, 2018),      Date(11, June, 2018),
         Date(12, June, 2018),      Date(13, June, 2018),     Date(14, June, 2018),     Date(15, June, 2018),
         Date(18, June, 2018),      Date(19, June, 2018),     Date(17, August, 2018),   Date(22, August, 2018),
         Date(11, September, 2018), Date(20, November, 2018), Date(24, December, 2018), Date(25, December, 2018),
         Date(31, December, 2018)},
        {Date(1, January, 2019), Date(5, February, 2019), Date(7, March, 2019), Date(3, April, 2019),
         Date(17, April, 2019), Date(19, April, 2019), Date(1, May, 2019), Date(30, May, 2019), Date(3, June, 2019),
         Date(4, June, 2019), Date(5, June, 2019), Date(6, June, 2019), Date(7, June, 2019), Date(24, December, 2019),
         Date(25, December, 2019), Date(31, December, 2019)},
        {Date(1, January, 2020),  Date(25, March, 2020),    Date(10, April, 2020),    Date(1, May, 2020),
         Date(7, May, 2020),      Date(21, May, 2020),      Date(22, May, 2020),      Date(25, May, 2020),
         Date(1, June, 2020),     Date(31, July, 2020),     Date(17, August, 2020),   Date(20, August, 2020),
         Date(21, August, 2020),  Date(28, October, 2020),  Date(29, October, 2020),  Date(30, October, 2020),
         Date(9, December, 2020), Date(24, December, 2020), Date(25, December, 2020), Date(31, December, 2020)},
        {Date(1, January, 2021), Date(12, February, 2021), Date(11, March, 2021), Date(2, April, 2021),
         Date(12, May, 2021), Date(13, May, 2021), Date(14, May, 2021), Date(26, May, 2021), Date(1, June, 2021),
         Date(20, July, 2021), Date(11, August, 2021), Date(17, August, 2021), Date(20, October, 2021),
         Date(31, December, 2021)},
        {Date(1, February, 2022), Date(28, February, 2022), Date(3, March, 2022), Date(15, April, 2022),
         Date(29, April, 2022), Date(2, May, 2022), Date(3, May, 2022), Date(4, May, 2022), Date(5, May, 2022),
         Date(6, May, 2022), Date(16, May, 2022), Date(26, May, 2022), Date(1, June, 2022), Date(17, August, 2022)},
        {Date(23, January, 2023), Date(22, March, 2023),  Date(23, March, 2023),     Date(7, April, 2023),
         Date(19, April, 2023),   Date(20, April, 2023),  Date(21, April, 2023),     Date(24, April, 2023),
         Date(25, April, 2023),   Date(1, May, 2023),     Date(18, May, 2023),       Date(1, June, 2023),
         Date(2, June, 2023),     Date(28, June, 2023),   Date(29, June, 2023),      Date(30, June, 2023),
         Date(19, July, 2023),    Date(17, August, 2023), Date(28, September, 2023), Date(25, December, 2023),
         Date(26, December, 2023)},
        {Date(1, January, 2024),    Date(8, February, 2024),  Date(9, February, 2024),  Date(14, February, 2024),
         Date(11, March, 2024),     Date(12, March, 2024),    Date(29, March, 2024),    Date(8, April, 2024),
         Date(9, April, 2024),      Date(10, April, 2024),    Date(11, April, 2024),    Date(12, April, 2024),
         Date(15, April, 2024),     Date(1, May, 2024),       Date(9, May, 2024),       Date(10, May, 2024),
         Date(23, May, 2024),       Date(24, May, 2024),      Date(17, June, 2024),     Date(18, June, 2024),
         Date(16, September, 2024), Date(27, November, 2024), Date(25, December, 2024), Date(26, December, 2024),
         Date(31, December, 2024)},
        {Date(1, January, 2025),  Date(27, January, 2025),  Date(28, January, 2025),  Date(29, January, 2025),
         Date(28, March, 2025),   Date(31, March, 2025),    Date(1, April, 2025),     Date(2, April, 2025),
         Date(3, April, 2025),    Date(4, April, 2025),     Date(7, April, 2025),     Date(18, April, 2025),
         Date(1, May, 2025),      Date(12, May, 2025),      Date(13, May, 2025),      Date(29, May, 2025),
         Date(30, May, 2025),     Date(6, June, 2025),      Date(9, June, 2025),      Date(27, June, 2025),
         Date(18, August, 2025),  Date(5, September, 2025), Date(25, December, 2025), Date(26, December, 2025),
         Date(31, December, 2025)},
        {Date(1, January, 2026),   Date(16, January, 2026), Date(16, February, 2026), Date(17, February, 2026),
         Date(18, March, 2026),    Date(19, March, 2026),   Date(20, March, 2026),    Date(23, March, 2026),
         Date(24, March, 2026),    Date(3, April, 2026),    Date(1, May, 2026),       Date(14, May, 2026),
         Date(15, May, 2026),      Date(27, May, 2026),     Date(28, May, 2026),      Date(1, June, 2026),
         Date(16, June, 2026),     Date(17, August, 2026),  Date(25, August, 2026),   Date(24, December, 2026),
         Date(25, December, 2026), Date(31, December, 2026)},
    };
    for (const std::vector<Date>& days : closures)
    {
        const Year y = days.front().year();
        checkHolidays(c.holidayList(Date(1, January, y), Date(31, December, y)), days);
    }

    // Labour Day has been a holiday since 2014 and Pancasila Day since 2017, and both are rules from then on
    BOOST_CHECK(c.isBusinessDay(Date(1, May, 2013)));
    BOOST_CHECK(c.isBusinessDay(Date(1, June, 2016)));
    BOOST_CHECK(c.isHoliday(Date(1, May, 2029)));
    BOOST_CHECK(c.isHoliday(Date(1, June, 2029)));
}

BOOST_AUTO_TEST_CASE(testIndonesiaExchangeIn2027)
{
    BOOST_TEST_MESSAGE("Testing the Indonesia Stock Exchange's holidays of 2027...");

    // from the exchange's announcement of September 2026
    checkYears(Indonesia(), {{2027, {101, 105, 205, 308, 309, 310, 311, 312, 315,  325,
                                     326, 506, 517, 518, 519, 520, 601, 817, 1224, 1231}}});
}

BOOST_AUTO_TEST_CASE(testIndonesiaClosuresBefore2015)
{
    BOOST_TEST_MESSAGE("Testing Indonesia's closures before 2015...");

    const Calendar c = Indonesia();

    // the exchange closed on these: common leave, the suspension of October 2008, and elections
    const std::vector<Date> closed = {
        Date(30, December, 2005), Date(31, March, 2006),    Date(26, May, 2006),      Date(18, August, 2006),
        Date(21, December, 2007), Date(24, December, 2007), Date(31, December, 2007), Date(9, October, 2008),
        Date(10, October, 2008),  Date(8, July, 2009),      Date(18, May, 2012),      Date(9, April, 2014),
        Date(9, July, 2014),
    };
    for (const Date& d : closed)
        BOOST_CHECK_MESSAGE(c.isHoliday(d), d << " should be a holiday");

    // and it traded on this one, a Wednesday, which the block for 2007 had closed in place of December 24th
    BOOST_CHECK(c.isBusinessDay(Date(24, October, 2007)));
}

BOOST_AUTO_TEST_CASE(testIndiaClearingHolidaysIn2027)
{
    BOOST_TEST_MESSAGE("Testing India's clearing holidays for 2027 against NSE Clearing's list...");

    // NCL/CMPT/78129
    const std::vector<Date> expected = {
        Date(26, January, 2027), Date(19, February, 2027), Date(10, March, 2027), Date(22, March, 2027),
        Date(26, March, 2027),   Date(1, April, 2027),     Date(7, April, 2027),  Date(14, April, 2027),
        Date(15, April, 2027),   Date(19, April, 2027),    Date(17, May, 2027),   Date(20, May, 2027),
        Date(16, June, 2027),    Date(29, October, 2027),
    };

    const Calendar c = India();
    checkHolidays(c.holidayList(Date(1, January, 2027), Date(31, December, 2027)), expected);
}

BOOST_AUTO_TEST_CASE(testIndiaClearingHolidaysIn2026)
{
    BOOST_TEST_MESSAGE("Testing India's clearing holidays for 2026 against NSE Clearing's notices...");

    // NCL/CMPT/71904 with January 15th from NCL/CMPT/72278. The settlement calendars NSE Clearing issued for each
    // month of the year leave out exactly these weekdays. February 19th, March 19th, April 1st and August 26th are
    // trade dates in those calendars: the exchange trades on them, but this calendar is the clearing one.
    const std::vector<Date> expected = {
        Date(15, January, 2026), Date(26, January, 2026),  Date(19, February, 2026),  Date(3, March, 2026),
        Date(19, March, 2026),   Date(26, March, 2026),    Date(31, March, 2026),     Date(1, April, 2026),
        Date(3, April, 2026),    Date(14, April, 2026),    Date(1, May, 2026),        Date(28, May, 2026),
        Date(26, June, 2026),    Date(26, August, 2026),   Date(14, September, 2026), Date(2, October, 2026),
        Date(20, October, 2026), Date(10, November, 2026), Date(24, November, 2026),  Date(25, December, 2026),
    };

    const Calendar c = India();
    checkHolidays(c.holidayList(Date(1, January, 2026), Date(31, December, 2026)), expected);
}

BOOST_AUTO_TEST_CASE(testIndiaClearingHolidaysIn2024And2025)
{
    BOOST_TEST_MESSAGE("Testing India's clearing holidays for 2024 and 2025 against NSE Clearing's notices...");

    const Calendar c = India();

    // NCL/CMPT/59922, with the closures declared later: January 22nd, May 20th (NSE/CMTR/61518), November 20th
    // (NSE/CMTR/64960) and September 18th. The public holiday moved from the 16th to the 18th, but NCL/CMPT/63950
    // kept the 16th as a settlement holiday as well.
    const std::vector<Date> expected2024 = {
        Date(22, January, 2024),   Date(26, January, 2024),   Date(19, February, 2024), Date(8, March, 2024),
        Date(25, March, 2024),     Date(29, March, 2024),     Date(1, April, 2024),     Date(9, April, 2024),
        Date(11, April, 2024),     Date(17, April, 2024),     Date(1, May, 2024),       Date(20, May, 2024),
        Date(23, May, 2024),       Date(17, June, 2024),      Date(17, July, 2024),     Date(15, August, 2024),
        Date(16, September, 2024), Date(18, September, 2024), Date(2, October, 2024),   Date(1, November, 2024),
        Date(15, November, 2024),  Date(20, November, 2024),  Date(25, December, 2024),
    };
    checkHolidays(c.holidayList(Date(1, January, 2024), Date(31, December, 2024)), expected2024);

    // NCL/CMPT/65916, with September 8th from NCL/CMPT/70039, which kept the 5th as well
    const std::vector<Date> expected2025 = {
        Date(19, February, 2025), Date(26, February, 2025), Date(14, March, 2025),    Date(31, March, 2025),
        Date(1, April, 2025),     Date(10, April, 2025),    Date(14, April, 2025),    Date(18, April, 2025),
        Date(1, May, 2025),       Date(12, May, 2025),      Date(15, August, 2025),   Date(27, August, 2025),
        Date(5, September, 2025), Date(8, September, 2025), Date(2, October, 2025),   Date(21, October, 2025),
        Date(22, October, 2025),  Date(5, November, 2025),  Date(25, December, 2025),
    };
    checkHolidays(c.holidayList(Date(1, January, 2025), Date(31, December, 2025)), expected2025);
}

BOOST_AUTO_TEST_CASE(testIndiaAgainstNseSettlementHolidayLists)
{
    BOOST_TEST_MESSAGE("Testing India's holidays against NSE Clearing's yearly lists...");

    const Calendar c = India();

    // the weekdays of NSE Clearing's "CM - Settlement Holidays for the Calendar Year" circulars
    // NSE/CMPT/19701
    const std::vector<Date> expected2012 = {
        Date(26, January, 2012),  Date(20, February, 2012), Date(8, March, 2012),     Date(23, March, 2012),
        Date(2, April, 2012),     Date(5, April, 2012),     Date(6, April, 2012),     Date(1, May, 2012),
        Date(2, July, 2012),      Date(15, August, 2012),   Date(20, August, 2012),   Date(19, September, 2012),
        Date(2, October, 2012),   Date(24, October, 2012),  Date(13, November, 2012), Date(14, November, 2012),
        Date(28, November, 2012), Date(25, December, 2012),
    };
    checkHolidays(c.holidayList(Date(1, January, 2012), Date(31, December, 2012)), expected2012);

    // NSE/CMPT/22402; trading moved from November 14th to the 15th, and neither settled (NSE/CMPT/24989)
    const std::vector<Date> expected2013 = {
        Date(25, January, 2013),  Date(19, February, 2013),  Date(27, March, 2013),    Date(29, March, 2013),
        Date(1, April, 2013),     Date(11, April, 2013),     Date(19, April, 2013),    Date(24, April, 2013),
        Date(1, May, 2013),       Date(1, July, 2013),       Date(9, August, 2013),    Date(15, August, 2013),
        Date(9, September, 2013), Date(30, September, 2013), Date(2, October, 2013),   Date(16, October, 2013),
        Date(4, November, 2013),  Date(14, November, 2013),  Date(15, November, 2013), Date(25, December, 2013),
    };
    checkHolidays(c.holidayList(Date(1, January, 2013), Date(31, December, 2013)), expected2013);

    // NSE/CMPT/25348, with the election days of April 24th (NSE/CMPT/26402) and October 15th (NSE/CMPT/27816)
    const std::vector<Date> expected2014 = {
        Date(14, January, 2014), Date(19, February, 2014), Date(27, February, 2014), Date(17, March, 2014),
        Date(31, March, 2014),   Date(1, April, 2014),     Date(8, April, 2014),     Date(14, April, 2014),
        Date(18, April, 2014),   Date(24, April, 2014),    Date(1, May, 2014),       Date(14, May, 2014),
        Date(1, July, 2014),     Date(29, July, 2014),     Date(15, August, 2014),   Date(18, August, 2014),
        Date(29, August, 2014),  Date(2, October, 2014),   Date(3, October, 2014),   Date(6, October, 2014),
        Date(15, October, 2014), Date(23, October, 2014),  Date(24, October, 2014),  Date(4, November, 2014),
        Date(6, November, 2014), Date(25, December, 2014),
    };
    checkHolidays(c.holidayList(Date(1, January, 2014), Date(31, December, 2014)), expected2014);

    // NSE/CMPT/28438
    const std::vector<Date> expected2015 = {
        Date(26, January, 2015),   Date(17, February, 2015),  Date(19, February, 2015), Date(6, March, 2015),
        Date(1, April, 2015),      Date(2, April, 2015),      Date(3, April, 2015),     Date(14, April, 2015),
        Date(1, May, 2015),        Date(4, May, 2015),        Date(1, July, 2015),      Date(18, August, 2015),
        Date(17, September, 2015), Date(25, September, 2015), Date(2, October, 2015),   Date(22, October, 2015),
        Date(11, November, 2015),  Date(12, November, 2015),  Date(25, November, 2015), Date(24, December, 2015),
        Date(25, December, 2015),
    };
    checkHolidays(c.holidayList(Date(1, January, 2015), Date(31, December, 2015)), expected2015);

    // NSE/CMPT/31421
    const std::vector<Date> expected2016 = {
        Date(26, January, 2016), Date(19, February, 2016), Date(7, March, 2016),      Date(24, March, 2016),
        Date(25, March, 2016),   Date(1, April, 2016),     Date(8, April, 2016),      Date(14, April, 2016),
        Date(15, April, 2016),   Date(19, April, 2016),    Date(6, July, 2016),       Date(15, August, 2016),
        Date(17, August, 2016),  Date(5, September, 2016), Date(13, September, 2016), Date(11, October, 2016),
        Date(12, October, 2016), Date(31, October, 2016),  Date(14, November, 2016),  Date(12, December, 2016),
    };
    checkHolidays(c.holidayList(Date(1, January, 2016), Date(31, December, 2016)), expected2016);

    // NSCCL/CMPT/33820, with no settlement on February 21st (NSCCL/CMPT/34182)
    const std::vector<Date> expected2017 = {
        Date(26, January, 2017), Date(21, February, 2017), Date(24, February, 2017), Date(13, March, 2017),
        Date(28, March, 2017),   Date(4, April, 2017),     Date(14, April, 2017),    Date(1, May, 2017),
        Date(10, May, 2017),     Date(26, June, 2017),     Date(15, August, 2017),   Date(17, August, 2017),
        Date(25, August, 2017),  Date(2, October, 2017),   Date(19, October, 2017),  Date(20, October, 2017),
        Date(1, December, 2017), Date(25, December, 2017),
    };
    checkHolidays(c.holidayList(Date(1, January, 2017), Date(31, December, 2017)), expected2017);

    // NSCCL/CMPT/36634, which revised NSCCL/CMPT/36595
    const std::vector<Date> expected2018 = {
        Date(26, January, 2018),   Date(13, February, 2018), Date(19, February, 2018), Date(2, March, 2018),
        Date(29, March, 2018),     Date(30, March, 2018),    Date(30, April, 2018),    Date(1, May, 2018),
        Date(15, August, 2018),    Date(17, August, 2018),   Date(22, August, 2018),   Date(13, September, 2018),
        Date(20, September, 2018), Date(2, October, 2018),   Date(18, October, 2018),  Date(7, November, 2018),
        Date(8, November, 2018),   Date(21, November, 2018), Date(23, November, 2018), Date(25, December, 2018),
    };
    checkHolidays(c.holidayList(Date(1, January, 2018), Date(31, December, 2018)), expected2018);

    // NCL/CMPT/39791, with the election days of April 29th and October 21st
    const std::vector<Date> expected2019 = {
        Date(19, February, 2019),  Date(4, March, 2019),     Date(21, March, 2019),    Date(1, April, 2019),
        Date(17, April, 2019),     Date(19, April, 2019),    Date(29, April, 2019),    Date(1, May, 2019),
        Date(5, June, 2019),       Date(12, August, 2019),   Date(15, August, 2019),   Date(2, September, 2019),
        Date(10, September, 2019), Date(2, October, 2019),   Date(8, October, 2019),   Date(21, October, 2019),
        Date(28, October, 2019),   Date(12, November, 2019), Date(25, December, 2019),
    };
    checkHolidays(c.holidayList(Date(1, January, 2019), Date(31, December, 2019)), expected2019);

    // NCL/CMPT/42962
    const std::vector<Date> expected2020 = {
        Date(19, February, 2020), Date(21, February, 2020), Date(10, March, 2020),    Date(25, March, 2020),
        Date(1, April, 2020),     Date(2, April, 2020),     Date(6, April, 2020),     Date(10, April, 2020),
        Date(14, April, 2020),    Date(1, May, 2020),       Date(7, May, 2020),       Date(25, May, 2020),
        Date(2, October, 2020),   Date(30, October, 2020),  Date(16, November, 2020), Date(30, November, 2020),
        Date(25, December, 2020),
    };
    checkHolidays(c.holidayList(Date(1, January, 2020), Date(31, December, 2020)), expected2020);

    // NCL/CMPT/46687
    const std::vector<Date> expected2021 = {
        Date(26, January, 2021), Date(19, February, 2021), Date(11, March, 2021),     Date(29, March, 2021),
        Date(1, April, 2021),    Date(2, April, 2021),     Date(13, April, 2021),     Date(14, April, 2021),
        Date(21, April, 2021),   Date(13, May, 2021),      Date(26, May, 2021),       Date(21, July, 2021),
        Date(16, August, 2021),  Date(19, August, 2021),   Date(10, September, 2021), Date(15, October, 2021),
        Date(19, October, 2021), Date(4, November, 2021),  Date(5, November, 2021),   Date(19, November, 2021),
    };
    checkHolidays(c.holidayList(Date(1, January, 2021), Date(31, December, 2021)), expected2021);

    // NCL/CMPT/50630
    const std::vector<Date> expected2022 = {
        Date(26, January, 2022), Date(1, March, 2022),    Date(18, March, 2022),   Date(1, April, 2022),
        Date(14, April, 2022),   Date(15, April, 2022),   Date(3, May, 2022),      Date(16, May, 2022),
        Date(9, August, 2022),   Date(15, August, 2022),  Date(16, August, 2022),  Date(31, August, 2022),
        Date(5, October, 2022),  Date(24, October, 2022), Date(26, October, 2022), Date(8, November, 2022),
    };
    checkHolidays(c.holidayList(Date(1, January, 2022), Date(31, December, 2022)), expected2022);

    // NCL/CMPT/54855, with June 28th moved to the 29th (NCL/CMPT/57291) and September 28th to the 29th (NCL/CMPT/58636)
    const std::vector<Date> expected2023 = {
        Date(26, January, 2023),   Date(7, March, 2023),      Date(22, March, 2023),    Date(30, March, 2023),
        Date(4, April, 2023),      Date(7, April, 2023),      Date(14, April, 2023),    Date(1, May, 2023),
        Date(5, May, 2023),        Date(29, June, 2023),      Date(15, August, 2023),   Date(16, August, 2023),
        Date(19, September, 2023), Date(29, September, 2023), Date(2, October, 2023),   Date(24, October, 2023),
        Date(14, November, 2023),  Date(27, November, 2023),  Date(25, December, 2023),
    };
    checkHolidays(c.holidayList(Date(1, January, 2023), Date(31, December, 2023)), expected2023);
}

BOOST_AUTO_TEST_CASE(testIndiaClosuresBefore2012)
{
    BOOST_TEST_MESSAGE("Testing India's closures before 2012...");

    const Calendar c = India();

    // the exchanges closed on these: rain in Mumbai, Ramzan Id, the attacks on Mumbai and polling days
    const std::vector<Date> closed = {
        Date(28, July, 2005),  Date(4, November, 2005), Date(27, November, 2008),
        Date(30, April, 2009), Date(13, October, 2009),
    };
    for (const Date& d : closed)
        BOOST_CHECK_MESSAGE(c.isHoliday(d), d << " should be a holiday");
}

BOOST_AUTO_TEST_CASE(testTASETradingDaysAgainstItsReports)
{
    BOOST_TEST_MESSAGE("Testing TASE's calendar against the trading days it reports...");

    // The exchange's results releases give its trading days per quarter: 2021's are the releases of that year, 2022 to
    // 2024 the fourth quarter's of 2023 and 2024, 2025 and 2026 the third quarter's of 2026. The first quarter of 2021
    // is the nine months' 179 less the other two, and the fourth quarter of 2026 is as scheduled. The 61 of the third
    // quarter of 2026 needs Friday, September 18th closed, before the eve of Yom Kippur on the Sunday.
    struct Reported
    {
        Year year;
        Date::serial_type days[4];
    };
    const std::vector<Reported> reported = {
        {2021, {62, 61, 56, 65}}, {2022, {64, 61, 61, 58}}, {2023, {64, 58, 61, 66}},
        {2024, {63, 57, 65, 60}}, {2025, {64, 60, 62, 60}}, {2026, {62, 57, 61, 64}},
    };

    const Calendar c = Israel(Israel::TASE);
    for (const Reported& r : reported)
    {
        for (Size q = 0; q < 4; ++q)
        {
            const Date from(1, Month(3 * q + 1), r.year);
            const Date to = from + 3 * Months;
            BOOST_CHECK_MESSAGE(c.businessDaysBetween(from, to) == r.days[q],
                                "quarter " << q + 1 << " of " << r.year << ": " << c.businessDaysBetween(from, to)
                                           << " trading days, " << r.days[q] << " reported");
        }
    }

    // And 2019 and 2020 from the releases of 2020 and 2021. The second quarter of 2020 is left out: it reports 57 where
    // the calendar has 58, and nothing here says which day that was.
    BOOST_CHECK_EQUAL(c.businessDaysBetween(Date(1, January, 2019), Date(1, April, 2019)), 63);
    BOOST_CHECK_EQUAL(c.businessDaysBetween(Date(1, April, 2019), Date(1, July, 2019)), 60);
    BOOST_CHECK_EQUAL(c.businessDaysBetween(Date(1, January, 2020), Date(1, April, 2020)), 63);
    BOOST_CHECK_EQUAL(c.businessDaysBetween(Date(1, July, 2020), Date(1, October, 2020)), 62);
    BOOST_CHECK_EQUAL(c.businessDaysBetween(Date(1, October, 2020), Date(1, January, 2021)), 66);
}

BOOST_AUTO_TEST_CASE(testTASEWeekFrom2026)
{
    BOOST_TEST_MESSAGE("Testing TASE's move to a Monday to Friday week...");

    const Calendar c = Israel(Israel::TASE);

    // Thursday the 1st was the old week's last session and Monday the 5th the new week's first
    BOOST_CHECK(c.isBusinessDay(Date(1, January, 2026)));
    BOOST_CHECK(c.isHoliday(Date(2, January, 2026)));
    BOOST_CHECK(c.isHoliday(Date(4, January, 2026)));
    BOOST_CHECK(c.isBusinessDay(Date(5, January, 2026)));
    BOOST_CHECK(c.isBusinessDay(Date(9, January, 2026)));
    BOOST_CHECK(c.isHoliday(Date(11, January, 2026)));
    // and the old week before that
    BOOST_CHECK(c.isBusinessDay(Date(28, December, 2025)));
    BOOST_CHECK(c.isHoliday(Date(26, December, 2025)));

    // No session on a Friday before a Sunday that's a holiday or a holiday's eve: Yom Kippur's eve in 2026 and Purim in
    // 2028. The exchange's schedule has these as non-trading days.
    BOOST_CHECK(c.isHoliday(Date(18, September, 2026)));
    BOOST_CHECK(c.isHoliday(Date(10, March, 2028)));

    // isWeekend has only the weekday to go on, so it answers for the week as it is now
    BOOST_CHECK(c.isWeekend(Saturday));
    BOOST_CHECK(c.isWeekend(Sunday));
    BOOST_CHECK(!c.isWeekend(Friday));
    // so a list of holidays is exact from the switch on, Friday the 2nd being the old week's weekend
    const std::vector<Date> expected2026 = {
        Date(2, January, 2026),    Date(3, March, 2026),      Date(1, April, 2026),      Date(2, April, 2026),
        Date(7, April, 2026),      Date(8, April, 2026),      Date(21, April, 2026),     Date(22, April, 2026),
        Date(21, May, 2026),       Date(22, May, 2026),       Date(23, July, 2026),      Date(11, September, 2026),
        Date(18, September, 2026), Date(21, September, 2026), Date(25, September, 2026), Date(2, October, 2026),
        Date(27, October, 2026),
    };
    checkHolidays(c.holidayList(Date(1, January, 2026), Date(31, December, 2026)), expected2026);
    // and before it lists each Friday and leaves out holidays on a Sunday, which needs includeWeekEnds to see
    const std::vector<Date> list2025 = c.holidayList(Date(1, June, 2025), Date(7, June, 2025));
    BOOST_CHECK_MESSAGE(std::find(list2025.begin(), list2025.end(), Date(6, June, 2025)) != list2025.end(),
                        "Friday, June 6th, 2025 should be listed");
    BOOST_CHECK_MESSAGE(std::find(list2025.begin(), list2025.end(), Date(1, June, 2025)) == list2025.end(),
                        "Sunday, June 1st, 2025 shouldn't be listed");
}

BOOST_AUTO_TEST_CASE(testIsraelElectionDays)
{
    BOOST_TEST_MESSAGE("Testing Israel's election days...");

    const Calendar tase = Israel(Israel::TASE), settlement = Israel(Israel::Settlement);
    const std::vector<Date> elections = {
        Date(28, January, 2003), Date(28, March, 2006),   Date(10, February, 2009), Date(22, January, 2013),
        Date(17, March, 2015),   Date(30, October, 2018), Date(9, April, 2019),     Date(17, September, 2019),
        Date(2, March, 2020),    Date(23, March, 2021),   Date(1, November, 2022),  Date(27, February, 2024),
        Date(27, October, 2026),
    };
    // Knesset elections are days of rest by law, and municipal ones days off from 2018, and a daily series of the
    // exchange's index has no session on any of those before 2019. The Bank of Israel's lists, from 2023, have the last
    // two for settlement; the others follow them by assumption.
    for (const Date& d : elections)
    {
        BOOST_CHECK_MESSAGE(tase.isHoliday(d), d << " should be a holiday for TASE");
        BOOST_CHECK_MESSAGE(settlement.isHoliday(d), d << " should be a holiday for settlement");
    }

    // municipal elections before 2018 weren't days off, and the series has a session on each
    for (const Date& d : {Date(28, October, 2003), Date(11, November, 2008), Date(22, October, 2013)})
    {
        BOOST_CHECK_MESSAGE(tase.isBusinessDay(d), d << " should be a business day for TASE");
        BOOST_CHECK_MESSAGE(settlement.isBusinessDay(d), d << " should be a business day for settlement");
    }

    // the municipal elections of October 31st, 2023 moved to February 2024, though TASE's schedule still has them
    BOOST_CHECK(tase.isBusinessDay(Date(31, October, 2023)));
}

BOOST_AUTO_TEST_CASE(testIsraelHolidaysOf2001And2038)
{
    BOOST_TEST_MESSAGE("Testing Israel's Tishrei holidays of 2001 and Independence Day of 2038...");

    // Rosh Hashana 5762 fell on Tuesday, September 18th, 2001, and Yom Kippur, Sukkot and Simchat Torah follow from it.
    // Iyar 5th, 5798 falls on Monday, May 10th, 2038, which moves Independence Day to the Tuesday and Memorial Day to
    // the Monday. In 2001 TASE traded Sunday to Thursday, and in 2038 it trades Monday to Friday.
    struct Expected
    {
        Israel::Market market;
        std::vector<Date> closed, open;
    };
    const std::vector<Expected> expected = {
        {Israel::TASE,
         {Date(17, September, 2001), Date(18, September, 2001), Date(19, September, 2001), Date(26, September, 2001),
          Date(27, September, 2001), Date(1, October, 2001), Date(2, October, 2001), Date(8, October, 2001),
          Date(9, October, 2001), Date(10, May, 2038), Date(11, May, 2038)},
         {Date(16, September, 2001), Date(25, September, 2001), Date(30, September, 2001), Date(7, October, 2001),
          Date(7, May, 2038)}},
        {Israel::Settlement,
         {Date(18, September, 2001), Date(19, September, 2001), Date(26, September, 2001), Date(27, September, 2001),
          Date(2, October, 2001), Date(9, October, 2001), Date(11, May, 2038)},
         {Date(17, September, 2001), Date(25, September, 2001), Date(1, October, 2001), Date(8, October, 2001),
          Date(10, May, 2038)}},
        {Israel::SHIR,
         {Date(17, September, 2001), Date(18, September, 2001), Date(19, September, 2001), Date(26, September, 2001),
          Date(27, September, 2001), Date(2, October, 2001), Date(9, October, 2001), Date(11, May, 2038)},
         {Date(25, September, 2001), Date(1, October, 2001), Date(8, October, 2001), Date(10, May, 2038)}},
    };
    for (const Expected& e : expected)
    {
        const Calendar c = Israel(e.market);
        for (const Date& d : e.closed)
            BOOST_CHECK_MESSAGE(c.isHoliday(d), d << " should be a holiday for " << c.name());
        for (const Date& d : e.open)
            BOOST_CHECK_MESSAGE(c.isBusinessDay(d), d << " should be a business day for " << c.name());
    }
}

BOOST_AUTO_TEST_CASE(testTASEGeneralStrikeOf2012)
{
    BOOST_TEST_MESSAGE("Testing TASE's closure for the general strike of 2012...");

    // The Histadrut's general strike closed the exchange on Wednesday and Thursday, February 8th and 9th, 2012, and a
    // daily series of its index has a session on the Tuesday before and the Monday after
    const Calendar c = Israel(Israel::TASE);
    BOOST_CHECK(c.isBusinessDay(Date(7, February, 2012)));
    BOOST_CHECK(c.isHoliday(Date(8, February, 2012)));
    BOOST_CHECK(c.isHoliday(Date(9, February, 2012)));
    BOOST_CHECK(c.isBusinessDay(Date(13, February, 2012)));
}

BOOST_AUTO_TEST_CASE(testIsraelSettlementAgainstZahav)
{
    BOOST_TEST_MESSAGE("Testing Israel's settlement calendar against the Bank of Israel's lists...");

    const Calendar c = Israel();
    BOOST_CHECK(c == Israel(Israel::Settlement));
    BOOST_CHECK(c != Israel(Israel::TASE));

    // the Bank of Israel's "ZAHAV RTGS system" lists of operating or business days, leaving out Saturdays; its short
    // days and holidays' eves are open
    const std::vector<Date> expected2023 = {
        Date(7, March, 2023),      Date(6, April, 2023),      Date(12, April, 2023),
        Date(26, April, 2023),     Date(26, May, 2023),       Date(27, July, 2023),
        Date(17, September, 2023), Date(24, September, 2023), Date(25, September, 2023),
    };
    checkHolidays(c.holidayList(Date(1, January, 2023), Date(31, December, 2023)), expected2023);

    const std::vector<Date> expected2024 = {
        Date(27, February, 2024), Date(24, March, 2024),   Date(23, April, 2024),   Date(29, April, 2024),
        Date(14, May, 2024),      Date(12, June, 2024),    Date(13, August, 2024),  Date(3, October, 2024),
        Date(4, October, 2024),   Date(11, October, 2024), Date(17, October, 2024), Date(24, October, 2024),
    };
    checkHolidays(c.holidayList(Date(1, January, 2024), Date(31, December, 2024)), expected2024);

    const std::vector<Date> expected2025 = {
        Date(14, March, 2025),  Date(13, April, 2025),     Date(1, May, 2025),        Date(2, June, 2025),
        Date(3, August, 2025),  Date(23, September, 2025), Date(24, September, 2025), Date(1, October, 2025),
        Date(2, October, 2025), Date(7, October, 2025),    Date(14, October, 2025),
    };
    checkHolidays(c.holidayList(Date(1, January, 2025), Date(31, December, 2025)), expected2025);

    const std::vector<Date> expected2026 = {
        Date(3, March, 2026),      Date(2, April, 2026),    Date(8, April, 2026),      Date(22, April, 2026),
        Date(22, May, 2026),       Date(23, July, 2026),    Date(13, September, 2026), Date(20, September, 2026),
        Date(21, September, 2026), Date(27, October, 2026),
    };
    checkHolidays(c.holidayList(Date(1, January, 2026), Date(31, December, 2026)), expected2026);

    const std::vector<Date> expected2027 = {
        Date(23, March, 2027),  Date(22, April, 2027),   Date(28, April, 2027),
        Date(12, May, 2027),    Date(11, June, 2027),    Date(12, August, 2027),
        Date(3, October, 2027), Date(10, October, 2027), Date(11, October, 2027),
    };
    checkHolidays(c.holidayList(Date(1, January, 2027), Date(31, December, 2027)), expected2027);

    // Sundays and Fridays are open whichever week the exchange trades
    BOOST_CHECK(c.isBusinessDay(Date(1, June, 2025)));
    BOOST_CHECK(c.isBusinessDay(Date(6, June, 2025)));
    BOOST_CHECK(c.isBusinessDay(Date(4, January, 2026)));
    BOOST_CHECK(c.isBusinessDay(Date(9, January, 2026)));
    BOOST_CHECK(c.isHoliday(Date(10, January, 2026)));
    BOOST_CHECK(c.isWeekend(Saturday));
    BOOST_CHECK(!c.isWeekend(Friday));
    BOOST_CHECK(!c.isWeekend(Sunday));
}


BOOST_AUTO_TEST_CASE(testSaudiArabiaAgainstDailySessionsFrom2008To2015)
{
    BOOST_TEST_MESSAGE("Testing Saudi Arabia's calendar against the sessions held from 2008 to 2015...");

    const Calendar c = SaudiArabia();

    // the days of the trading week with no trades in any of 199 shares and no level of the TASI index; the two agree on
    // every day from February 2nd, 2008, where TASI's series starts, and no holiday falls before that in 2008
    const std::vector<Date> closures = {
        Date(23, September, 2008), Date(29, September, 2008), Date(30, September, 2008), Date(1, October, 2008),
        Date(4, October, 2008),    Date(5, October, 2008),    Date(6, December, 2008),   Date(7, December, 2008),
        Date(8, December, 2008),   Date(9, December, 2008),   Date(10, December, 2008),  Date(19, September, 2009),
        Date(20, September, 2009), Date(21, September, 2009), Date(22, September, 2009), Date(23, September, 2009),
        Date(28, November, 2009),  Date(29, November, 2009),  Date(30, November, 2009),  Date(1, December, 2009),
        Date(2, December, 2009),   Date(7, September, 2010),  Date(8, September, 2010),  Date(11, September, 2010),
        Date(12, September, 2010), Date(13, September, 2010), Date(22, September, 2010), Date(13, November, 2010),
        Date(14, November, 2010),  Date(15, November, 2010),  Date(16, November, 2010),  Date(17, November, 2010),
        Date(26, February, 2011),  Date(19, March, 2011),     Date(27, August, 2011),    Date(28, August, 2011),
        Date(29, August, 2011),    Date(30, August, 2011),    Date(31, August, 2011),    Date(24, September, 2011),
        Date(5, November, 2011),   Date(6, November, 2011),   Date(7, November, 2011),   Date(8, November, 2011),
        Date(9, November, 2011),   Date(18, August, 2012),    Date(19, August, 2012),    Date(20, August, 2012),
        Date(21, August, 2012),    Date(22, August, 2012),    Date(23, September, 2012), Date(27, October, 2012),
        Date(28, October, 2012),   Date(29, October, 2012),   Date(30, October, 2012),   Date(31, October, 2012),
        Date(6, August, 2013),     Date(7, August, 2013),     Date(8, August, 2013),     Date(11, August, 2013),
        Date(12, August, 2013),    Date(22, September, 2013), Date(23, September, 2013), Date(13, October, 2013),
        Date(14, October, 2013),   Date(15, October, 2013),   Date(16, October, 2013),   Date(17, October, 2013),
        Date(27, July, 2014),      Date(28, July, 2014),      Date(29, July, 2014),      Date(30, July, 2014),
        Date(31, July, 2014),      Date(23, September, 2014), Date(5, October, 2014),    Date(6, October, 2014),
        Date(7, October, 2014),    Date(8, October, 2014),    Date(9, October, 2014),    Date(25, January, 2015),
        Date(16, July, 2015),      Date(19, July, 2015),      Date(20, July, 2015),      Date(21, July, 2015),
        Date(22, September, 2015), Date(23, September, 2015), Date(24, September, 2015), Date(27, September, 2015),
        Date(28, September, 2015),
    };
    for (Date d(1, January, 2008); d <= Date(31, December, 2015); ++d)
    {
        const Weekday w = d.weekday();
        const bool weekend = d < Date(29, June, 2013) ? (w == Thursday || w == Friday) : (w == Friday || w == Saturday);
        const bool closed = weekend || std::find(closures.begin(), closures.end(), d) != closures.end();
        BOOST_CHECK_MESSAGE(c.isHoliday(d) == closed, d << (closed ? " had no session" : " had a session"));
    }
}

BOOST_AUTO_TEST_CASE(testSaudiArabiaAgainstDailySessionsFrom2002To2007)
{
    BOOST_TEST_MESSAGE("Testing Saudi Arabia's calendar against the sessions held from 2002 to 2007...");

    const Calendar c = SaudiArabia();

    // the days of the trading week with no trades in any of 199 shares, from the first day of the series, the only one
    // found that reaches these years; besides the Eid holidays they are National Day from 2005, the Saturday after it
    // in 2005, and the four Thursdays the market was suspended for the share split of 2006
    const std::vector<Date> closures = {
        Date(20, February, 2002),  Date(21, February, 2002),  Date(23, February, 2002), Date(24, February, 2002),
        Date(25, February, 2002),  Date(4, December, 2002),   Date(5, December, 2002),  Date(7, December, 2002),
        Date(8, December, 2002),   Date(9, December, 2002),   Date(6, February, 2003),  Date(8, February, 2003),
        Date(9, February, 2003),   Date(10, February, 2003),  Date(11, February, 2003), Date(12, February, 2003),
        Date(13, February, 2003),  Date(22, November, 2003),  Date(23, November, 2003), Date(24, November, 2003),
        Date(25, November, 2003),  Date(26, November, 2003),  Date(27, November, 2003), Date(29, January, 2004),
        Date(31, January, 2004),   Date(1, February, 2004),   Date(2, February, 2004),  Date(3, February, 2004),
        Date(4, February, 2004),   Date(5, February, 2004),   Date(11, November, 2004), Date(13, November, 2004),
        Date(14, November, 2004),  Date(15, November, 2004),  Date(16, November, 2004), Date(17, November, 2004),
        Date(18, November, 2004),  Date(20, January, 2005),   Date(22, January, 2005),  Date(23, January, 2005),
        Date(24, January, 2005),   Date(25, January, 2005),   Date(26, January, 2005),  Date(27, January, 2005),
        Date(24, September, 2005), Date(1, November, 2005),   Date(2, November, 2005),  Date(3, November, 2005),
        Date(5, November, 2005),   Date(6, November, 2005),   Date(7, November, 2005),  Date(9, January, 2006),
        Date(10, January, 2006),   Date(11, January, 2006),   Date(12, January, 2006),  Date(14, January, 2006),
        Date(15, January, 2006),   Date(30, March, 2006),     Date(6, April, 2006),     Date(13, April, 2006),
        Date(20, April, 2006),     Date(23, September, 2006), Date(21, October, 2006),  Date(22, October, 2006),
        Date(23, October, 2006),   Date(24, October, 2006),   Date(25, October, 2006),  Date(30, December, 2006),
        Date(31, December, 2006),  Date(1, January, 2007),    Date(2, January, 2007),   Date(3, January, 2007),
        Date(23, September, 2007), Date(13, October, 2007),   Date(14, October, 2007),  Date(15, October, 2007),
        Date(16, October, 2007),   Date(17, October, 2007),   Date(18, December, 2007), Date(19, December, 2007),
        Date(22, December, 2007),  Date(23, December, 2007),
    };
    for (Date d(31, December, 2001); d <= Date(31, December, 2007); ++d)
    {
        const Weekday w = d.weekday();
        // Thursdays had a session until June 8th, 2006
        const bool weekend = w == Friday || (w == Thursday && d >= Date(15, June, 2006));
        const bool closed = weekend || std::find(closures.begin(), closures.end(), d) != closures.end();
        BOOST_CHECK_MESSAGE(c.isHoliday(d) == closed, d << (closed ? " had no session" : " had a session"));
    }
}

BOOST_AUTO_TEST_CASE(testBuenosAiresAgainstItsSessions)
{
    BOOST_TEST_MESSAGE("Testing the Buenos Aires exchange's holidays against the days it traded...");

    // the weekdays with no session: until December 23rd, 2026 those on which four companies' shares didn't trade and,
    // from 2013 to October 2018, the index has no value, less days missing from that data; after it by the laws
    const std::map<Year, std::vector<Integer>> closures = {
        {2005, {324, 325, 525, 620, 815, 1010, 1208, 1230}},
        {2006, {324, 413, 414, 501, 525, 619, 821, 1016, 1106, 1208, 1225, 1229}},
        {2007, {101, 402, 405, 406, 501, 525, 618, 709, 820, 1015, 1106, 1224, 1225, 1231}},
        {2008, {101, 320, 321, 324, 402, 501, 616, 709, 818, 1013, 1106, 1208, 1224, 1225, 1231}},
        {2009, {101, 324, 402, 409, 410, 501, 525, 615, 709, 710, 817, 1012, 1106, 1208, 1225, 1231}},
        {2010, {101, 324, 401, 402, 524, 525, 621, 709, 816, 1011, 1027, 1122, 1208, 1224, 1231}},
        {2011, {307, 308, 324, 325, 421, 422, 525, 620, 822, 1010, 1128, 1208, 1209, 1230}},
        {2012, {220, 221, 227, 402, 405, 406, 430, 501, 525, 620, 709, 820, 924, 1008, 1106, 1126, 1224, 1225, 1231}},
        {2013,
         {101, 131, 211, 212, 220, 328, 329, 401, 402, 501, 620, 621, 709, 819, 1014, 1106, 1125, 1224, 1225, 1231}},
        {2014,
         {101, 303, 304, 324, 402, 417, 418, 501, 502, 620, 709, 818, 1013, 1106, 1124, 1208, 1224, 1225, 1226, 1231}},
        {2015, {101, 216, 217, 323, 324, 402, 403, 501, 525, 709, 817, 1012, 1106, 1127, 1207, 1208, 1224, 1225, 1231}},
        {2016, {101, 208, 209, 324, 325, 525, 617, 620, 708, 815, 1010, 1128, 1208, 1209, 1230}},
        {2017, {227, 228, 324, 413, 414, 501, 525, 620, 821, 1016, 1106, 1120, 1208, 1225}},
        {2018, {101, 212, 213, 329, 330, 402, 430, 501, 525, 620, 709, 820, 1015, 1106, 1119, 1130, 1224, 1225, 1231}},
        {2019, {101, 304, 305, 402, 418, 419, 501, 617, 620, 708, 709, 819, 1014, 1118, 1224, 1225, 1231}},
        {2020, {101, 224, 225, 323,  324,  331,  409,  410,  501,  525, 615,
                709, 710, 817, 1012, 1123, 1207, 1208, 1224, 1225, 1231}},
        {2021, {101, 215, 216, 324, 401, 402, 524, 525, 621, 709, 816, 1008, 1011, 1122, 1208, 1224, 1231}},
        {2022, {228, 301, 324, 414, 415, 518, 525, 617, 620, 815, 902, 1007, 1010, 1121, 1208, 1209}},
        {2023, {220, 221, 324, 406, 407, 501, 525, 526, 619, 620, 821, 1013, 1016, 1106, 1120, 1208, 1225}},
        {2024, {101, 212, 213, 328, 329, 401, 402, 501, 617, 620, 621, 709, 1011, 1118, 1225, 1231}},
        {2025, {101, 303, 304, 324, 402, 417, 418, 501, 502, 616, 620, 709, 815, 1010, 1124, 1208, 1225, 1231}},
        {2026, {101, 216, 217, 324, 402, 403, 501, 525, 615, 709, 817, 1012, 1109, 1110, 1123, 1208, 1225, 1231}},
        {2027, {101, 208, 209, 324, 325, 326, 402, 525, 621, 709, 816, 1011, 1208, 1231}}};
    const Calendar c = Argentina(Argentina::Merval);
    checkYears(c, closures);

    // April 2nd and October 12th moved in these years, the second to a Monday that a decree or a law gives; and the
    // exchange opened on Christmas Eve and New Year's Eve from 2002 to 2004
    const std::vector<Date> closed = {
        {2, April, 2001},  {8, October, 2001},  {1, April, 2002}, {14, October, 2002},
        {31, March, 2003}, {13, October, 2003}, {5, April, 2004}, {11, October, 2004},
    };
    for (const Date& d : closed)
        BOOST_CHECK_MESSAGE(c.isHoliday(d), d << " should be a holiday");
    const std::vector<Date> open = {
        {15, October, 2001},  {24, December, 2002}, {31, December, 2002}, {24, December, 2003},
        {31, December, 2003}, {24, December, 2004}, {31, December, 2004},
    };
    for (const Date& d : open)
        BOOST_CHECK_MESSAGE(c.isBusinessDay(d), d << " should be a business day");
}

BOOST_AUTO_TEST_CASE(testJapanAgainstTheGovernmentsList)
{
    BOOST_TEST_MESSAGE("Testing Japan's holidays against the government's list from 1955 to 2027...");

    // the Cabinet Office's list of holidays, those on weekdays
    const std::map<Year, std::vector<Integer>> listed = {
        {1955, {321, 429, 503, 505, 1103, 1123}},
        {1956, {321, 503, 1123}},
        {1957, {101, 115, 321, 429, 503, 923}},
        {1958, {101, 115, 321, 429, 505, 923, 1103}},
        {1959, {101, 115, 410, 429, 505, 924, 1103, 1123}},
        {1960, {101, 115, 429, 503, 505, 923, 1103, 1123}},
        {1961, {321, 503, 505, 1103, 1123}},
        {1962, {101, 115, 321, 503, 1123}},
        {1963, {101, 115, 321, 429, 503, 924}},
        {1964, {101, 115, 320, 429, 505, 923, 1103, 1123}},
        {1965, {101, 115, 429, 503, 505, 923, 1103, 1123}},
        {1966, {321, 429, 503, 505, 915, 923, 1010, 1103, 1123}},
        {1967, {321, 503, 505, 915, 1010, 1103, 1123}},
        {1968, {101, 115, 320, 429, 503, 923, 1010}},
        {1969, {101, 115, 211, 321, 429, 505, 915, 923, 1010, 1103}},
        {1970, {101, 115, 211, 429, 505, 915, 923, 1103, 1123}},
        {1971, {101, 115, 211, 429, 503, 505, 915, 924, 1103, 1123}},
        {1972, {211, 320, 503, 505, 915, 1010, 1103, 1123}},
        {1973, {101, 115, 321, 430, 503, 924, 1010, 1123}},
        {1974, {101, 115, 211, 321, 429, 503, 506, 916, 923, 1010, 1104}},
        {1975, {101, 115, 211, 321, 429, 505, 915, 924, 1010, 1103, 1124}},
        {1976, {101, 115, 211, 429, 503, 505, 915, 923, 1011, 1103, 1123}},
        {1977, {211, 321, 429, 503, 505, 915, 923, 1010, 1103, 1123}},
        {1978, {102, 116, 321, 503, 505, 915, 1010, 1103, 1123}},
        {1979, {101, 115, 212, 321, 430, 503, 924, 1010, 1123}},
        {1980, {101, 115, 211, 320, 429, 505, 915, 923, 1010, 1103, 1124}},
        {1981, {101, 115, 211, 429, 504, 505, 915, 923, 1103, 1123}},
        {1982, {101, 115, 211, 322, 429, 503, 505, 915, 923, 1011, 1103, 1123}},
        {1983, {211, 321, 429, 503, 505, 915, 923, 1010, 1103, 1123}},
        {1984, {102, 116, 320, 430, 503, 924, 1010, 1123}},
        {1985, {101, 115, 211, 321, 429, 503, 506, 916, 923, 1010, 1104}},
        {1986, {101, 115, 211, 321, 429, 505, 915, 923, 1010, 1103, 1124}},
        {1987, {101, 115, 211, 429, 504, 505, 915, 923, 1103, 1123}},
        {1988, {101, 115, 211, 321, 429, 503, 504, 505, 915, 923, 1010, 1103, 1123}},
        {1989, {102, 116, 224, 321, 503, 504, 505, 915, 1010, 1103, 1123}},
        {1990, {101, 115, 212, 321, 430, 503, 504, 924, 1010, 1112, 1123, 1224}},
        {1991, {101, 115, 211, 321, 429, 503, 506, 916, 923, 1010, 1104, 1223}},
        {1992, {101, 115, 211, 320, 429, 504, 505, 915, 923, 1103, 1123, 1223}},
        {1993, {101, 115, 211, 429, 503, 504, 505, 609, 915, 923, 1011, 1103, 1123, 1223}},
        {1994, {211, 321, 429, 503, 504, 505, 915, 923, 1010, 1103, 1123, 1223}},
        {1995, {102, 116, 321, 503, 504, 505, 915, 1010, 1103, 1123}},
        {1996, {101, 115, 212, 320, 429, 503, 506, 916, 923, 1010, 1104, 1223}},
        {1997, {101, 115, 211, 320, 429, 505, 721, 915, 923, 1010, 1103, 1124, 1223}},
        {1998, {101, 115, 211, 429, 504, 505, 720, 915, 923, 1103, 1123, 1223}},
        {1999, {101, 115, 211, 322, 429, 503, 504, 505, 720, 915, 923, 1011, 1103, 1123, 1223}},
        {2000, {110, 211, 320, 503, 504, 505, 720, 915, 1009, 1103, 1123}},
        {2001, {101, 108, 212, 320, 430, 503, 504, 720, 924, 1008, 1123, 1224}},
        {2002, {101, 114, 211, 321, 429, 503, 506, 916, 923, 1014, 1104, 1223}},
        {2003, {101, 113, 211, 321, 429, 505, 721, 915, 923, 1013, 1103, 1124, 1223}},
        {2004, {101, 112, 211, 429, 503, 504, 505, 719, 920, 923, 1011, 1103, 1123, 1223}},
        {2005, {110, 211, 321, 429, 503, 504, 505, 718, 919, 923, 1010, 1103, 1123, 1223}},
        {2006, {102, 109, 321, 503, 504, 505, 717, 918, 1009, 1103, 1123}},
        {2007, {101, 108, 212, 321, 430, 503, 504, 716, 917, 924, 1008, 1123, 1224}},
        {2008, {101, 114, 211, 320, 429, 505, 506, 721, 915, 923, 1013, 1103, 1124, 1223}},
        {2009, {101, 112, 211, 320, 429, 504, 505, 506, 720, 921, 922, 923, 1012, 1103, 1123, 1223}},
        {2010, {101, 111, 211, 322, 429, 503, 504, 505, 719, 920, 923, 1011, 1103, 1123, 1223}},
        {2011, {110, 211, 321, 429, 503, 504, 505, 718, 919, 923, 1010, 1103, 1123, 1223}},
        {2012, {102, 109, 320, 430, 503, 504, 716, 917, 1008, 1123, 1224}},
        {2013, {101, 114, 211, 320, 429, 503, 506, 715, 916, 923, 1014, 1104, 1223}},
        {2014, {101, 113, 211, 321, 429, 505, 506, 721, 915, 923, 1013, 1103, 1124, 1223}},
        {2015, {101, 112, 211, 429, 504, 505, 506, 720, 921, 922, 923, 1012, 1103, 1123, 1223}},
        {2016, {101, 111, 211, 321, 429, 503, 504, 505, 718, 811, 919, 922, 1010, 1103, 1123, 1223}},
        {2017, {102, 109, 320, 503, 504, 505, 717, 811, 918, 1009, 1103, 1123}},
        {2018, {101, 108, 212, 321, 430, 503, 504, 716, 917, 924, 1008, 1123, 1224}},
        {2019, {101, 114, 211, 321, 429, 430, 501, 502, 503, 506, 715, 812, 916, 923, 1014, 1022, 1104}},
        {2020, {101, 113, 211, 224, 320, 429, 504, 505, 506, 723, 724, 810, 921, 922, 1103, 1123}},
        {2021, {101, 111, 211, 223, 429, 503, 504, 505, 722, 723, 809, 920, 923, 1103, 1123}},
        {2022, {110, 211, 223, 321, 429, 503, 504, 505, 718, 811, 919, 923, 1010, 1103, 1123}},
        {2023, {102, 109, 223, 321, 503, 504, 505, 717, 811, 918, 1009, 1103, 1123}},
        {2024, {101, 108, 212, 223, 320, 429, 503, 506, 715, 812, 916, 923, 1014, 1104}},
        {2025, {101, 113, 211, 224, 320, 429, 505, 506, 721, 811, 915, 923, 1013, 1103, 1124}},
        {2026, {101, 112, 211, 223, 320, 429, 504, 505, 506, 720, 811, 921, 922, 923, 1012, 1103, 1123}},
        {2027, {101, 111, 211, 223, 322, 429, 503, 504, 505, 719, 811, 920, 923, 1011, 1103, 1123}}};
    const Calendar c = Japan();
    for (const auto& [y, days] : listed)
    {
        // the calendar has the banks' holidays at the turn of the year too
        std::vector<Date> expected = datesOf(y, days);
        for (const Date& d : datesOf(y, {102, 103, 1231}))
        {
            if (!c.isWeekend(d.weekday()) && std::find(expected.begin(), expected.end(), d) == expected.end())
                expected.push_back(d);
        }
        checkHolidays(c.holidayList(Date(1, January, y), Date(31, December, y)), expected);
    }

    // equinoxes after 2100, which has no leap day, by the astronomical calculation
    const std::vector<Date> equinoxes = {
        {23, September, 2100}, {21, March, 2101},     {23, September, 2101}, {21, March, 2102},     {21, March, 2103},
        {20, March, 2104},     {23, September, 2104}, {23, September, 2105}, {23, September, 2106},
    };
    for (const Date& d : equinoxes)
        BOOST_CHECK_MESSAGE(c.isHoliday(d), d << " should be a holiday");
}

BOOST_AUTO_TEST_CASE(testThailandAgainstTheCentralBanksLists)
{
    BOOST_TEST_MESSAGE("Testing Thailand's holidays against the Bank of Thailand's lists from 2022 to 2027...");

    // less January 2nd, 2024, which its list gives as cancelled
    checkYears(
        Thailand(),
        {{2022, {103, 216, 406, 413, 414, 415, 502, 504, 516, 603, 713, 728, 729, 812, 1013, 1014, 1024, 1205, 1212}},
         {2023, {102, 306, 406, 413, 414, 501, 504, 505, 605, 728, 801, 814, 1013, 1023, 1205, 1211, 1229}},
         {2024, {101, 226, 408, 412, 415, 416, 501, 506, 522, 603, 722, 729, 812, 1014, 1023, 1205, 1210, 1231}},
         {2025, {101, 212, 407, 414, 415, 501, 505, 512, 602, 603, 710, 728, 811, 812, 1013, 1023, 1205, 1210, 1231}},
         {2026, {101, 102, 303, 406,  413,  414,  415,  501,  504,  601, 603,
                 728, 729, 812, 1013, 1016, 1023, 1207, 1210, 1216, 1231}},
         {2027, {101, 222, 406, 413, 414, 415, 503, 504, 520, 603, 719, 728, 812, 1013, 1025, 1206, 1210, 1231}}});
}

BOOST_AUTO_TEST_CASE(testAustraliaOnNewSouthWalesHolidays)
{
    BOOST_TEST_MESSAGE("Testing Australia's settlement calendar on holidays of New South Wales alone...");

    const Calendar settlement = Australia(Australia::Settlement), exchange = Australia(Australia::ASX);

    // the Monday after an Anzac Day on a Sunday until 2010, and on a weekend in 2026 and 2027; Easter Tuesday, as Anzac
    // Day was Easter Monday; and the APEC meeting in Sydney
    const std::vector<Date> closed = {
        {26, April, 1993},    {26, April, 1999}, {26, April, 2004}, {26, April, 2010},
        {7, September, 2007}, {26, April, 2011}, {27, April, 2026}, {26, April, 2027},
    };
    for (const Date& d : closed)
        BOOST_CHECK_MESSAGE(settlement.isHoliday(d), d << " should be a holiday");

    // a Saturday until 2025, and a Sunday from 2011 to 2025
    for (const Date& d : {Date(27, April, 2009), Date(27, April, 2015), Date(27, April, 2020), Date(26, April, 2021)})
        BOOST_CHECK_MESSAGE(settlement.isBusinessDay(d), d << " should be a business day");

    // the exchange trades on them
    for (const Date& d : {Date(7, September, 2007), Date(27, April, 2026), Date(26, April, 2027)})
        BOOST_CHECK_MESSAGE(exchange.isBusinessDay(d), d << " should be a business day on the exchange");
}

BOOST_AUTO_TEST_CASE(testPolandOnChristmasEve)
{
    BOOST_TEST_MESSAGE("Testing that Christmas Eve is a holiday in Poland since 2025...");

    const Calendar settlement = Poland(Poland::Settlement), exchange = Poland(Poland::WSE);
    for (Year y : {2025, 2026, 2027, 2029})
        BOOST_CHECK_MESSAGE(settlement.isHoliday(Date(24, December, y)), "December 24th, " << y);
    BOOST_CHECK(settlement.isBusinessDay(Date(24, December, 2024)));

    // Warsaw's exchange was closed on it before
    BOOST_CHECK(exchange.isHoliday(Date(24, December, 2024)));
    BOOST_CHECK(exchange.isHoliday(Date(24, December, 2026)));
}

BOOST_AUTO_TEST_CASE(testWarsawExchangeAgainstItsSessions)
{
    BOOST_TEST_MESSAGE("Testing the Warsaw exchange's holidays against its sessions...");

    const Calendar exchange = Poland(Poland::WSE), settlement = Poland(Poland::Settlement);

    // the numbers of sessions the exchange gives, from the first date to the second
    const std::vector<std::tuple<Date, Date, Integer>> sessions = {
        {Date(1, January, 2001), Date(31, December, 2001), 250},
        {Date(1, January, 2005), Date(31, December, 2005), 251},
        {Date(1, January, 2006), Date(31, December, 2006), 251},
        {Date(1, March, 2007), Date(29, February, 2008), 250},
        {Date(1, January, 2008), Date(31, December, 2008), 251},
        {Date(1, January, 2009), Date(31, December, 2009), 252},
        {Date(1, February, 2012), Date(31, January, 2013), 250},
        {Date(1, January, 2014), Date(31, December, 2014), 249},
    };
    for (const auto& [from, to, n] : sessions)
        BOOST_CHECK_MESSAGE(exchange.businessDaysBetween(from, to, true, true) == n,
                            "from " << from << " to " << to << " the calendar has "
                                    << exchange.businessDaysBetween(from, to, true, true)
                                    << " business days, and the exchange had " << n << " sessions");

    // the weekdays on which it closed and the settlement calendar doesn't, which has Christmas Eve since 2025
    const std::map<Year, std::vector<Integer>> closed = {
        {2001, {413, 1224}},
        {2002, {329, 1224}},
        {2003, {418, 1224}},
        {2004, {409, 1224}},
        {2005, {325, 408}},
        {2006, {414}},
        {2007, {406, 1224, 1231}},
        {2008, {321, 502, 1224}},
        {2009, {102, 410, 1224}},
        {2010, {402, 1224}},
        {2011, {422}},
        {2012, {406, 1224, 1231}},
        {2013, {329, 1224, 1231}},
        {2014, {418, 1224, 1231}},
        {2015, {403, 1224, 1231}},
        {2016, {325}},
        {2017, {414}},
        {2018, {102, 330, 1112, 1224, 1231}},
        {2019, {419, 1224, 1231}},
        {2020, {410, 1224, 1231}},
        {2021, {402, 1224, 1231}},
        {2022, {415}},
        {2023, {407}},
        {2024, {329, 1224, 1231}},
        {2025, {418, 1231}},
        {2026, {403, 1231}},
        {2027, {326, 1231}},
    };
    for (const auto& [y, days] : closed)
    {
        std::vector<Date> besides;
        for (const Date& d : exchange.holidayList(Date(1, January, y), Date(31, December, y)))
            if (settlement.isBusinessDay(d))
                besides.push_back(d);
        checkHolidays(besides, datesOf(y, days));
    }
}

BOOST_AUTO_TEST_CASE(testTaiwanExchangeFrom2002To2024)
{
    BOOST_TEST_MESSAGE("Testing the Taiwan Stock Exchange's holidays against its sessions from 2002 to 2024...");

    const Calendar c = Taiwan();

    // the weekdays without a session in the exchange's monthly record of its index
    checkYears(
        c,
        {{2002, {101, 207, 208, 211, 212, 213, 214, 215, 228, 405, 501, 906, 1010}},
         {2003, {101, 129, 130, 131, 203, 204, 205, 228, 501, 604, 911, 1010}},
         {2004, {101, 119, 120, 121, 122, 123, 126, 622, 824, 825, 928, 1025}},
         {2005, {204, 207, 208, 209, 210, 211, 228, 405, 502, 718, 805, 901, 1010}},
         {2006, {126, 127, 130, 131, 201, 202, 228, 405, 501, 531, 1006, 1009, 1010}},
         {2007, {101, 215, 216, 219, 220, 221, 222, 223, 228, 405, 406, 501, 618, 619, 918, 924, 925, 1010}},
         {2008, {101, 204, 205, 206, 207, 208, 211, 228, 404, 501, 728, 929, 1010}},
         {2009, {101, 102, 122, 123, 126, 127, 128, 129, 130, 501, 528, 529, 807}},
         {2010, {101, 211, 212, 215, 216, 217, 218, 219, 405, 616, 922}},
         {2011, {131, 201, 202, 203, 204, 207, 228, 404, 405, 502, 606, 912, 1010}},
         {2012, {119, 120, 123, 124, 125, 126, 127, 227, 228, 404, 501, 802, 1010, 1231}},
         {2013, {101, 207, 208, 211, 212, 213, 214, 215, 228, 404, 405, 501, 612, 821, 919, 920, 1010}},
         {2014, {101, 128, 129, 130, 131, 203, 204, 228, 404, 501, 602, 723, 908, 1010}},
         {2015, {101, 102, 216, 217, 218, 219, 220, 223, 227, 403, 406, 501, 619, 710, 928, 929, 1009}},
         {2016, {101, 204, 205, 208, 209, 210, 211, 212, 229, 404, 405, 502, 609, 610, 708, 915, 916, 927, 928, 1010}},
         {2017, {102, 125, 126, 127, 130, 131, 201, 227, 228, 403, 404, 501, 529, 530, 1004, 1009, 1010}},
         {2018, {101, 213, 214, 215, 216, 219, 220, 228, 404, 405, 406, 501, 618, 924, 1010, 1231}},
         {2019, {101, 131, 201, 204, 205, 206, 207, 208, 228, 301, 404, 405, 501, 607, 809, 913, 930, 1010, 1011}},
         {2020, {101, 121, 122, 123, 124, 127, 128, 129, 228, 402, 403, 501, 625, 626, 1001, 1002, 1009}},
         {2021, {101, 208, 209, 210, 211, 212, 215, 216, 301, 402, 405, 430, 614, 920, 921, 1011, 1231}},
         {2022, {127, 128, 131, 201, 202, 203, 204, 228, 404, 405, 502, 603, 909, 1010}},
         {2023,
          {102, 118, 119, 120, 123, 124, 125, 126, 127, 227, 228, 403, 404, 405, 501, 622, 623, 803, 929, 1009, 1010}},
         {2024,
          {101, 206, 207, 208, 209, 212, 213, 214, 228, 404, 405, 501, 610, 724, 725, 917, 1002, 1003, 1010, 1031}}});

    // the Saturdays with one, up to 2026
    const std::vector<Date> expected = {
        {14, October, 2006},   {3, March, 2007},      {14, April, 2007},    {23, June, 2007},
        {29, September, 2007}, {10, January, 2009},   {17, January, 2009},  {6, June, 2009},
        {6, February, 2010},   {4, February, 2012},   {3, March, 2012},     {22, December, 2012},
        {23, February, 2013},  {14, September, 2013}, {27, December, 2014}, {30, January, 2016},
        {4, June, 2016},       {10, September, 2016}, {18, February, 2017}, {3, June, 2017},
        {30, September, 2017}, {31, March, 2018},     {22, December, 2018},
    };
    std::vector<Date> saturdays;
    for (Date d(5, January, 2002); d <= Date(31, December, 2026); d += 7)
        if (c.isBusinessDay(d))
            saturdays.push_back(d);
    BOOST_CHECK_EQUAL_COLLECTIONS(saturdays.begin(), saturdays.end(), expected.begin(), expected.end());
}

BOOST_AUTO_TEST_CASE(testChinaFestivalsSince2008)
{
    BOOST_TEST_MESSAGE("Testing that three of China's festivals are holidays since 2008...");

    for (China::Market market : {China::SSE, China::IB})
    {
        const Calendar c = China(market);

        // Ching Ming, Tuen Ng and Mid-Autumn
        for (const Date& d : {Date(4, April, 2008), Date(9, June, 2008), Date(15, September, 2008)})
            BOOST_CHECK_MESSAGE(c.isHoliday(d), c << ": " << d << " should be a holiday");

        // those days of the years before, on which Shanghai's exchange traded
        for (const Date& d : {Date(9, June, 2004), Date(15, September, 2004), Date(4, April, 2005), Date(9, June, 2005),
                              Date(15, September, 2005), Date(4, April, 2006), Date(9, June, 2006),
                              Date(15, September, 2006), Date(4, April, 2007)})
            BOOST_CHECK_MESSAGE(c.isBusinessDay(d), c << ": " << d << " should be a business day");
    }
}

BOOST_AUTO_TEST_CASE(testAustraliaExchangeAfterAnzacDay)
{
    BOOST_TEST_MESSAGE("Testing the Australian exchange on the days after Anzac Day...");

    const Calendar c = Australia(Australia::ASX);

    // a Monday after an Anzac Day on a Sunday, and Easter Tuesday, as Anzac Day was Easter Monday
    for (const Date& d : {Date(26, April, 2010), Date(26, April, 2011)})
        BOOST_CHECK_MESSAGE(c.isHoliday(d), d << " should be a holiday");

    // it traded on the Mondays after its other Anzac Days at a weekend
    for (const Date& d : {Date(26, April, 2004), Date(27, April, 2009), Date(27, April, 2015), Date(27, April, 2020),
                          Date(26, April, 2021), Date(27, April, 2026)})
        BOOST_CHECK_MESSAGE(c.isBusinessDay(d), d << " should be a business day");

    // the numbers of trading days in the exchange's report of April 2011
    BOOST_CHECK_EQUAL(c.businessDaysBetween(Date(1, April, 2010), Date(30, April, 2010), true, true), 19);
    BOOST_CHECK_EQUAL(c.businessDaysBetween(Date(1, April, 2011), Date(30, April, 2011), true, true), 18);
}

BOOST_AUTO_TEST_CASE(testThailandExchangeFrom2002To2004)
{
    BOOST_TEST_MESSAGE("Testing the Thai exchange's holidays from 2002 to 2004...");

    const Calendar c = Thailand();

    // New Year's Eve of 2003 was a business day, and the holiday January 2nd
    checkYears(c, {{2002, {101, 226, 408, 415, 416, 501, 506, 527, 701, 725, 812, 1023, 1205, 1210, 1230, 1231}},
                   {2003, {101, 217, 407, 414, 415, 501, 505, 515, 701, 714, 812, 1023, 1205, 1210}},
                   {2004, {101, 102, 305, 406, 413, 414, 415, 503, 505, 602, 701, 802, 812, 1025, 1206, 1210, 1231}}});

    // the day after the coup of 2006, two days given for New Year's Eves on a Sunday, and a special holiday
    for (const Date& d :
         {Date(20, September, 2006), Date(2, January, 2007), Date(2, January, 2018), Date(3, January, 2017)})
        BOOST_CHECK_MESSAGE(c.isHoliday(d), d << " should be a holiday");
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
