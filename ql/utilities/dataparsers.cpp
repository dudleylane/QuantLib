/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2002, 2003 Decillion Pty(Ltd)
 Copyright (C) 2006 Joseph Wang
 Copyright (2) 2009 Mark Joshi
 Copyright (2) 2009 StatPro Italia srl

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
#include <ql/time/period.hpp>
#include <ql/utilities/dataparsers.hpp>
#include <ql/utilities/null.hpp>
#ifndef QL_PATCH_SOLARIS
#    include <boost/algorithm/string/case_conv.hpp>
#    include <boost/date_time/gregorian/gregorian.hpp>
#endif
#include <cctype>
#include <cmath>
#include <locale>
#include <string>
#if defined(BOOST_NO_STDC_NAMESPACE)
namespace std
{
    using ::toupper;
}
#endif

namespace QuantLib
{

    Period PeriodParser::parse(const std::string& str)
    {
        QL_REQUIRE(str.length() > 1, "period string length must be at least 2");

        // one period after the other, each up to its unit; so the string ends with one
        const char* const units = "DdWwMmYy";
        QL_REQUIRE(str.find_last_of(units) == str.length() - 1, "unknown '" << str << "' unit");

        Size end = str.find_first_of(units) + 1;
        Period result = parseOnePeriod(str.substr(0, end));
        while (end < str.length())
        {
            const Size begin = end;
            end = str.find_first_of(units, begin) + 1;
            const Period next = parseOnePeriod(str.substr(begin, end - begin));
            // added to months, years count as months, and weeks added to days as days
            const bool alike = result.units() == next.units() || result.length() == 0 || next.length() == 0;
            const auto length = [alike](const Period& p)
            {
                return double(p.length()) * (alike ? 1 : p.units() == Years ? 12 : p.units() == Weeks ? 7 : 1);
            };
            QL_REQUIRE(std::fabs(length(result)) + std::fabs(length(next)) <= QL_MAX_INTEGER,
                       "period '" << str << "' too long");
            result += next;
        }
        return result;
    }

    Period PeriodParser::parseOnePeriod(const std::string& str)
    {
        QL_REQUIRE(str.length() > 1, "single period require a string of at "
                                     "least 2 characters");

        Size iPos = str.find_first_of("DdWwMmYy");
        QL_REQUIRE(iPos == str.length() - 1, "unknown '" << str.substr(str.length() - 1, str.length()) << "' unit");
        TimeUnit units = Days;
        char abbr = static_cast<char>(std::toupper(str[iPos]));
        if (abbr == 'D')
            units = Days;
        else if (abbr == 'W')
            units = Weeks;
        else if (abbr == 'M')
            units = Months;
        else if (abbr == 'Y')
            units = Years;

        Size nPos = str.find_first_of("-+0123456789");
        QL_REQUIRE(nPos < iPos, "no numbers of " << units << " provided");
        Integer n;
        try
        {
            n = std::stoi(str.substr(nPos, iPos));
        }
        catch (std::exception& e)
        {
            QL_FAIL("unable to parse the number of units of " << units << " in '" << str << "'. Error:" << e.what());
        }

        return {n, units};
    }

    Date DateParser::parseFormatted(const std::string& str, const std::string& fmt)
    {
#ifndef QL_PATCH_SOLARIS
        using namespace boost::gregorian;

        date boostDate;
        std::istringstream is(str);
        is.imbue(std::locale(std::locale(), new date_input_facet(fmt)));
        is >> boostDate;
        QL_REQUIRE(!boostDate.is_special(), "'" << str << "' is not a date in the format '" << fmt << "'");
        date_duration noDays = boostDate - date(1901, 1, 1);
        return Date(1, January, 1901) + noDays.days();
#else
        QL_FAIL("DateParser::parseFormatted not supported under Solaris");
#endif
    }

    Date DateParser::parseISO(const std::string& str)
    {
        QL_REQUIRE(str.size() == 10 && str[4] == '-' && str[7] == '-', "invalid format");
        Integer year = std::stoi(str.substr(0, 4));
        Month month = static_cast<Month>(std::stoi(str.substr(5, 2)));
        Integer day = std::stoi(str.substr(8, 2));

        return {day, month, year};
    }

}
