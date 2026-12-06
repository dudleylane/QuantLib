/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003, 2004 Ferdinando Ametrano
 Copyright (C) 2005, 2007 StatPro Italia srl
 Copyright (C) 2006 Warren Chou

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

#include "preconditions.hpp"
#include "toplevelfixture.hpp"
#include "utilities.hpp"
#include <ql/instruments/lookbackoption.hpp>
#include <ql/instruments/vanillaoption.hpp>
#include <ql/math/matrix.hpp>
#include <ql/pricingengines/lookback/analyticcontinuousfixedlookback.hpp>
#include <ql/pricingengines/lookback/analyticcontinuousfloatinglookback.hpp>
#include <ql/pricingengines/lookback/analyticcontinuouspartialfixedlookback.hpp>
#include <ql/pricingengines/lookback/analyticcontinuouspartialfloatinglookback.hpp>
#include <ql/pricingengines/lookback/mclookbackengine.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanengine.hpp>
#include <ql/processes/blackscholesprocess.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancecurve.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancesurface.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/termstructures/yield/forwardcurve.hpp>
#include <ql/time/calendars/nullcalendar.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/utilities/dataformatters.hpp>
#include <iterator>
#include <vector>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(LookbackOptionTests)

#undef REPORT_FAILURE_FLOATING
#define REPORT_FAILURE_FLOATING(greekName, minmax, payoff, exercise, s, q, r, today, v, expected, calculated, error, \
                                tolerance)                                                                           \
    BOOST_ERROR(exerciseTypeToString(exercise)                                                                       \
                << payoff->optionType() << " lookback option with " << payoffTypeToString(payoff) << " payoff:\n"    \
                << "    underlying value: " << s << "\n"                                                             \
                << "    dividend yield:   " << io::rate(q) << "\n"                                                   \
                << "    risk-free rate:   " << io::rate(r) << "\n"                                                   \
                << "    reference date:   " << today << "\n"                                                         \
                << "    maturity:         " << exercise->lastDate() << "\n"                                          \
                << "    volatility:       " << io::volatility(v) << "\n\n"                                           \
                << "    expected   " << greekName << ": " << expected << "\n"                                        \
                << "    calculated " << greekName << ": " << calculated << "\n"                                      \
                << "    error:            " << error << "\n"                                                         \
                << "    tolerance:        " << tolerance);

#undef REPORT_FAILURE_FIXED
#define REPORT_FAILURE_FIXED(greekName, minmax, payoff, exercise, s, q, r, today, v, expected, calculated, error, \
                             tolerance)                                                                           \
    BOOST_ERROR(exerciseTypeToString(exercise)                                                                    \
                << payoff->optionType() << " lookback option with " << payoffTypeToString(payoff) << " payoff:\n" \
                << "    underlying value: " << s << "\n"                                                          \
                << "    strike:           " << payoff->strike() << "\n"                                           \
                << "    dividend yield:   " << io::rate(q) << "\n"                                                \
                << "    risk-free rate:   " << io::rate(r) << "\n"                                                \
                << "    reference date:   " << today << "\n"                                                      \
                << "    maturity:         " << exercise->lastDate() << "\n"                                       \
                << "    volatility:       " << io::volatility(v) << "\n\n"                                        \
                << "    expected   " << greekName << ": " << expected << "\n"                                     \
                << "    calculated " << greekName << ": " << calculated << "\n"                                   \
                << "    error:            " << error << "\n"                                                      \
                << "    tolerance:        " << tolerance);

#undef REPORT_FAILURE_MC
#define REPORT_FAILURE_MC(lookbackType, optionType, analytical, monteCarlo, tolerance)                                 \
    BOOST_ERROR("Analytical and MC " << lookbackType << " " << optionType << " values differed by more than tolerance" \
                                     << "\n"                                                                           \
                                     << "    Analytical:    " << analytical << "\n"                                    \
                                     << "    Monte Carlo:   " << monteCarlo << "\n"                                    \
                                     << "    tolerance:     " << tolerance << "\n"                                     \
                                     << "    difference:    " << std::abs(analytical - monteCarlo));

struct LookbackOptionData
{
    Option::Type type;
    Real strike;
    Real minmax;
    Real s;       // spot
    Rate q;       // dividend
    Rate r;       // risk-free rate
    Time t;       // time to maturity
    Volatility v; // volatility

    // Partial-time lookback options:
    Real l;  // level above/below actual extremum
    Real t1; // time to start of lookback period

    Real result; // result
    Real tol;    // tolerance
};


BOOST_AUTO_TEST_CASE(testAnalyticContinuousFloatingLookback)
{

    BOOST_TEST_MESSAGE("Testing analytic continuous floating-strike lookback options...");


    LookbackOptionData values[] = {

        // data from "Option Pricing Formulas", Haug, 1998, pg.61-62

        // type,             strike, minmax, s,     q,    r,    t,    v,    l, t1, result,  tol
        {Option::Call, 0, 100, 120.0, 0.06, 0.10, 0.50, 0.30, 0, 0, 25.3533, 1.0e-4},

        // data from "Connecting discrete and continuous path-dependent options",
        // Broadie, Glasserman & Kou, 1999, pg.70-74

        // type,             strike, minmax, s,     q,    r,    t,    v,    l, t1, result,  tol
        {Option::Call, 0, 100, 100.0, 0.00, 0.05, 1.00, 0.30, 0, 0, 23.7884, 1.0e-4},
        {Option::Call, 0, 100, 100.0, 0.00, 0.05, 0.20, 0.30, 0, 0, 10.7190, 1.0e-4},
        {Option::Call, 0, 100, 110.0, 0.00, 0.05, 0.20, 0.30, 0, 0, 14.4597, 1.0e-4},
        {Option::Put, 0, 100, 100.0, 0.00, 0.10, 0.50, 0.30, 0, 0, 15.3526, 1.0e-4},
        {Option::Put, 0, 110, 100.0, 0.00, 0.10, 0.50, 0.30, 0, 0, 16.8468, 1.0e-4},
        {Option::Put, 0, 120, 100.0, 0.00, 0.10, 0.50, 0.30, 0, 0, 21.0645, 1.0e-4},
    };

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    for (auto& value : values)
    {
        Date exDate = today + timeToDays(value.t);
        ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));

        spot->setValue(value.s);
        qRate->setValue(value.q);
        rRate->setValue(value.r);
        vol->setValue(value.v);

        ext::shared_ptr<FloatingTypePayoff> payoff(new FloatingTypePayoff(value.type));

        ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
            new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

        ext::shared_ptr<PricingEngine> engine(new AnalyticContinuousFloatingLookbackEngine(stochProcess));

        ContinuousFloatingLookbackOption option(value.minmax, payoff, exercise);
        option.setPricingEngine(engine);

        Real calculated = option.NPV();
        Real expected = value.result;
        Real error = std::fabs(calculated - expected);
        if (error > value.tol)
        {
            REPORT_FAILURE_FLOATING("value", values[i].minmax, payoff, exercise, value.s, value.q, value.r, today,
                                    value.v, expected, calculated, error, value.tol);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousFixedLookback)
{

    BOOST_TEST_MESSAGE("Testing analytic continuous fixed-strike lookback options...");

    LookbackOptionData values[] = {
        // data from "Option Pricing Formulas", Haug, 1998, pg.63-64
        // type,            strike, minmax,  s,     q,    r,    t,    v,    l, t1, result,  tol
        {Option::Call, 95, 100, 100.0, 0.00, 0.10, 0.50, 0.10, 0, 0, 13.2687, 1.0e-4},
        {Option::Call, 95, 100, 100.0, 0.00, 0.10, 0.50, 0.20, 0, 0, 18.9263, 1.0e-4},
        {Option::Call, 95, 100, 100.0, 0.00, 0.10, 0.50, 0.30, 0, 0, 24.9857, 1.0e-4},
        {Option::Call, 100, 100, 100.0, 0.00, 0.10, 0.50, 0.10, 0, 0, 8.5126, 1.0e-4},
        {Option::Call, 100, 100, 100.0, 0.00, 0.10, 0.50, 0.20, 0, 0, 14.1702, 1.0e-4},
        {Option::Call, 100, 100, 100.0, 0.00, 0.10, 0.50, 0.30, 0, 0, 20.2296, 1.0e-4},
        {Option::Call, 105, 100, 100.0, 0.00, 0.10, 0.50, 0.10, 0, 0, 4.3908, 1.0e-4},
        {Option::Call, 105, 100, 100.0, 0.00, 0.10, 0.50, 0.20, 0, 0, 9.8905, 1.0e-4},
        {Option::Call, 105, 100, 100.0, 0.00, 0.10, 0.50, 0.30, 0, 0, 15.8512, 1.0e-4},
        {Option::Call, 95, 100, 100.0, 0.00, 0.10, 1.00, 0.10, 0, 0, 18.3241, 1.0e-4},
        {Option::Call, 95, 100, 100.0, 0.00, 0.10, 1.00, 0.20, 0, 0, 26.0731, 1.0e-4},
        {Option::Call, 95, 100, 100.0, 0.00, 0.10, 1.00, 0.30, 0, 0, 34.7116, 1.0e-4},
        {Option::Call, 100, 100, 100.0, 0.00, 0.10, 1.00, 0.10, 0, 0, 13.8000, 1.0e-4},
        {Option::Call, 100, 100, 100.0, 0.00, 0.10, 1.00, 0.20, 0, 0, 21.5489, 1.0e-4},
        {Option::Call, 100, 100, 100.0, 0.00, 0.10, 1.00, 0.30, 0, 0, 30.1874, 1.0e-4},
        {Option::Call, 105, 100, 100.0, 0.00, 0.10, 1.00, 0.10, 0, 0, 9.5445, 1.0e-4},
        {Option::Call, 105, 100, 100.0, 0.00, 0.10, 1.00, 0.20, 0, 0, 17.2965, 1.0e-4},
        {Option::Call, 105, 100, 100.0, 0.00, 0.10, 1.00, 0.30, 0, 0, 25.9002, 1.0e-4},

        {Option::Put, 95, 100, 100.0, 0.00, 0.10, 0.50, 0.10, 0, 0, 0.6899, 1.0e-4},
        {Option::Put, 95, 100, 100.0, 0.00, 0.10, 0.50, 0.20, 0, 0, 4.4448, 1.0e-4},
        {Option::Put, 95, 100, 100.0, 0.00, 0.10, 0.50, 0.30, 0, 0, 8.9213, 1.0e-4},
        {Option::Put, 100, 100, 100.0, 0.00, 0.10, 0.50, 0.10, 0, 0, 3.3917, 1.0e-4},
        {Option::Put, 100, 100, 100.0, 0.00, 0.10, 0.50, 0.20, 0, 0, 8.3177, 1.0e-4},
        {Option::Put, 100, 100, 100.0, 0.00, 0.10, 0.50, 0.30, 0, 0, 13.1579, 1.0e-4},
        {Option::Put, 105, 100, 100.0, 0.00, 0.10, 0.50, 0.10, 0, 0, 8.1478, 1.0e-4},
        {Option::Put, 105, 100, 100.0, 0.00, 0.10, 0.50, 0.20, 0, 0, 13.0739, 1.0e-4},
        {Option::Put, 105, 100, 100.0, 0.00, 0.10, 0.50, 0.30, 0, 0, 17.9140, 1.0e-4},
        {Option::Put, 95, 100, 100.0, 0.00, 0.10, 1.00, 0.10, 0, 0, 1.0534, 1.0e-4},
        {Option::Put, 95, 100, 100.0, 0.00, 0.10, 1.00, 0.20, 0, 0, 6.2813, 1.0e-4},
        {Option::Put, 95, 100, 100.0, 0.00, 0.10, 1.00, 0.30, 0, 0, 12.2376, 1.0e-4},
        {Option::Put, 100, 100, 100.0, 0.00, 0.10, 1.00, 0.10, 0, 0, 3.8079, 1.0e-4},
        {Option::Put, 100, 100, 100.0, 0.00, 0.10, 1.00, 0.20, 0, 0, 10.1294, 1.0e-4},
        {Option::Put, 100, 100, 100.0, 0.00, 0.10, 1.00, 0.30, 0, 0, 16.3889, 1.0e-4},
        {Option::Put, 105, 100, 100.0, 0.00, 0.10, 1.00, 0.10, 0, 0, 8.3321, 1.0e-4},
        {Option::Put, 105, 100, 100.0, 0.00, 0.10, 1.00, 0.20, 0, 0, 14.6536, 1.0e-4},
        {Option::Put, 105, 100, 100.0, 0.00, 0.10, 1.00, 0.30, 0, 0, 20.9130, 1.0e-4}

    };

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    for (auto& value : values)
    {
        Date exDate = today + timeToDays(value.t);
        ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));

        spot->setValue(value.s);
        qRate->setValue(value.q);
        rRate->setValue(value.r);
        vol->setValue(value.v);

        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(value.type, value.strike));

        ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
            new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

        ext::shared_ptr<PricingEngine> engine(new AnalyticContinuousFixedLookbackEngine(stochProcess));

        ContinuousFixedLookbackOption option(value.minmax, payoff, exercise);
        option.setPricingEngine(engine);

        Real calculated = option.NPV();
        Real expected = value.result;
        Real error = std::fabs(calculated - expected);
        if (error > value.tol)
        {
            REPORT_FAILURE_FIXED("value", values[i].minmax, payoff, exercise, value.s, value.q, value.r, today, value.v,
                                 expected, calculated, error, value.tol);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousPartialFloatingLookback)
{

    BOOST_TEST_MESSAGE("Testing analytic continuous partial floating-strike lookback options...");


    LookbackOptionData values[] = {

        // data from "Option Pricing Formulas, Second Edition", Haug, 2006, pg.146

        // type,         strike, minmax, s,    q,    r,    t,    v,    l,  t1,     result,   tol
        {Option::Call, 0, 90, 90, 0, 0.06, 1, 0.1, 1, 0.25, 8.6524, 1.0e-4},
        {Option::Call, 0, 90, 90, 0, 0.06, 1, 0.1, 1, 0.5, 9.2128, 1.0e-4},
        {Option::Call, 0, 90, 90, 0, 0.06, 1, 0.1, 1, 0.75, 9.5567, 1.0e-4},

        {Option::Call, 0, 110, 110, 0, 0.06, 1, 0.1, 1, 0.25, 10.5751, 1.0e-4},
        {Option::Call, 0, 110, 110, 0, 0.06, 1, 0.1, 1, 0.5, 11.2601, 1.0e-4},
        {Option::Call, 0, 110, 110, 0, 0.06, 1, 0.1, 1, 0.75, 11.6804, 1.0e-4},

        {Option::Call, 0, 90, 90, 0, 0.06, 1, 0.2, 1, 0.25, 13.3402, 1.0e-4},
        {Option::Call, 0, 90, 90, 0, 0.06, 1, 0.2, 1, 0.5, 14.5121, 1.0e-4},
        {Option::Call, 0, 90, 90, 0, 0.06, 1, 0.2, 1, 0.75, 15.314, 1.0e-4},

        {Option::Call, 0, 110, 110, 0, 0.06, 1, 0.2, 1, 0.25, 16.3047, 1.0e-4},
        {Option::Call, 0, 110, 110, 0, 0.06, 1, 0.2, 1, 0.5, 17.737, 1.0e-4},
        {Option::Call, 0, 110, 110, 0, 0.06, 1, 0.2, 1, 0.75, 18.7171, 1.0e-4},

        {Option::Call, 0, 90, 90, 0, 0.06, 1, 0.3, 1, 0.25, 17.9831, 1.0e-4},
        {Option::Call, 0, 90, 90, 0, 0.06, 1, 0.3, 1, 0.5, 19.6618, 1.0e-4},
        {Option::Call, 0, 90, 90, 0, 0.06, 1, 0.3, 1, 0.75, 20.8493, 1.0e-4},

        {Option::Call, 0, 110, 110, 0, 0.06, 1, 0.3, 1, 0.25, 21.9793, 1.0e-4},
        {Option::Call, 0, 110, 110, 0, 0.06, 1, 0.3, 1, 0.5, 24.0311, 1.0e-4},
        {Option::Call, 0, 110, 110, 0, 0.06, 1, 0.3, 1, 0.75, 25.4825, 1.0e-4},

        {Option::Put, 0, 90, 90, 0, 0.06, 1, 0.1, 1, 0.25, 2.7189, 1.0e-4},
        {Option::Put, 0, 90, 90, 0, 0.06, 1, 0.1, 1, 0.5, 3.4639, 1.0e-4},
        {Option::Put, 0, 90, 90, 0, 0.06, 1, 0.1, 1, 0.75, 4.1912, 1.0e-4},

        {Option::Put, 0, 110, 110, 0, 0.06, 1, 0.1, 1, 0.25, 3.3231, 1.0e-4},
        {Option::Put, 0, 110, 110, 0, 0.06, 1, 0.1, 1, 0.5, 4.2336, 1.0e-4},
        {Option::Put, 0, 110, 110, 0, 0.06, 1, 0.1, 1, 0.75, 5.1226, 1.0e-4},

        {Option::Put, 0, 90, 90, 0, 0.06, 1, 0.2, 1, 0.25, 7.9153, 1.0e-4},
        {Option::Put, 0, 90, 90, 0, 0.06, 1, 0.2, 1, 0.5, 9.5825, 1.0e-4},
        {Option::Put, 0, 90, 90, 0, 0.06, 1, 0.2, 1, 0.75, 11.0362, 1.0e-4},

        {Option::Put, 0, 110, 110, 0, 0.06, 1, 0.2, 1, 0.25, 9.6743, 1.0e-4},
        {Option::Put, 0, 110, 110, 0, 0.06, 1, 0.2, 1, 0.5, 11.7119, 1.0e-4},
        {Option::Put, 0, 110, 110, 0, 0.06, 1, 0.2, 1, 0.75, 13.4887, 1.0e-4},

        {Option::Put, 0, 90, 90, 0, 0.06, 1, 0.3, 1, 0.25, 13.4719, 1.0e-4},
        {Option::Put, 0, 90, 90, 0, 0.06, 1, 0.3, 1, 0.5, 16.1495, 1.0e-4},
        {Option::Put, 0, 90, 90, 0, 0.06, 1, 0.3, 1, 0.75, 18.4071, 1.0e-4},

        {Option::Put, 0, 110, 110, 0, 0.06, 1, 0.3, 1, 0.25, 16.4657, 1.0e-4},
        {Option::Put, 0, 110, 110, 0, 0.06, 1, 0.3, 1, 0.5, 19.7383, 1.0e-4},
        {Option::Put, 0, 110, 110, 0, 0.06, 1, 0.3, 1, 0.75, 22.4976, 1.0e-4}};

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    for (auto& value : values)
    {
        Date exDate = today + timeToDays(value.t);
        ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));

        spot->setValue(value.s);
        qRate->setValue(value.q);
        rRate->setValue(value.r);
        vol->setValue(value.v);

        ext::shared_ptr<FloatingTypePayoff> payoff(new FloatingTypePayoff(value.type));

        ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
            new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

        ext::shared_ptr<PricingEngine> engine(new AnalyticContinuousPartialFloatingLookbackEngine(stochProcess));

        Date lookbackEnd = today + timeToDays(value.t1);
        ContinuousPartialFloatingLookbackOption option(value.minmax, value.l, lookbackEnd, payoff, exercise);
        option.setPricingEngine(engine);

        Real calculated = option.NPV();
        Real expected = value.result;
        Real error = std::fabs(calculated - expected);
        if (error > value.tol)
        {
            REPORT_FAILURE_FLOATING("value", values[i].minmax, payoff, exercise, value.s, value.q, value.r, today,
                                    value.v, expected, calculated, error, value.tol);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousPartialFixedLookback)
{

    BOOST_TEST_MESSAGE("Testing analytic continuous fixed-strike lookback options...");

    LookbackOptionData values[] = {// data from "Option Pricing Formulas, Second Edition", Haug, 2006, pg.148
                                   // type,         strike, minmax, s,    q,    r,    t,    v, l,   t1,  result,   tol
                                   {Option::Call, 90, 0, 100, 0, 0.06, 1, 0.1, 0, 0.25, 20.2845, 1.0e-4},
                                   {Option::Call, 90, 0, 100, 0, 0.06, 1, 0.1, 0, 0.5, 19.6239, 1.0e-4},
                                   {Option::Call, 90, 0, 100, 0, 0.06, 1, 0.1, 0, 0.75, 18.6244, 1.0e-4},

                                   {Option::Call, 110, 0, 100, 0, 0.06, 1, 0.1, 0, 0.25, 4.0432, 1.0e-4},
                                   {Option::Call, 110, 0, 100, 0, 0.06, 1, 0.1, 0, 0.5, 3.958, 1.0e-4},
                                   {Option::Call, 110, 0, 100, 0, 0.06, 1, 0.1, 0, 0.75, 3.7015, 1.0e-4},

                                   {Option::Call, 90, 0, 100, 0, 0.06, 1, 0.2, 0, 0.25, 27.5385, 1.0e-4},
                                   {Option::Call, 90, 0, 100, 0, 0.06, 1, 0.2, 0, 0.5, 25.8126, 1.0e-4},
                                   {Option::Call, 90, 0, 100, 0, 0.06, 1, 0.2, 0, 0.75, 23.4957, 1.0e-4},

                                   {Option::Call, 110, 0, 100, 0, 0.06, 1, 0.2, 0, 0.25, 11.4895, 1.0e-4},
                                   {Option::Call, 110, 0, 100, 0, 0.06, 1, 0.2, 0, 0.5, 10.8995, 1.0e-4},
                                   {Option::Call, 110, 0, 100, 0, 0.06, 1, 0.2, 0, 0.75, 9.8244, 1.0e-4},

                                   {Option::Call, 90, 0, 100, 0, 0.06, 1, 0.3, 0, 0.25, 35.4578, 1.0e-4},
                                   {Option::Call, 90, 0, 100, 0, 0.06, 1, 0.3, 0, 0.5, 32.7172, 1.0e-4},
                                   {Option::Call, 90, 0, 100, 0, 0.06, 1, 0.3, 0, 0.75, 29.1473, 1.0e-4},

                                   {Option::Call, 110, 0, 100, 0, 0.06, 1, 0.3, 0, 0.25, 19.725, 1.0e-4},
                                   {Option::Call, 110, 0, 100, 0, 0.06, 1, 0.3, 0, 0.5, 18.4025, 1.0e-4},
                                   {Option::Call, 110, 0, 100, 0, 0.06, 1, 0.3, 0, 0.75, 16.2976, 1.0e-4},

                                   {Option::Put, 90, 0, 100, 0, 0.06, 1, 0.1, 0, 0.25, 0.4973, 1.0e-4},
                                   {Option::Put, 90, 0, 100, 0, 0.06, 1, 0.1, 0, 0.5, 0.4632, 1.0e-4},
                                   {Option::Put, 90, 0, 100, 0, 0.06, 1, 0.1, 0, 0.75, 0.3863, 1.0e-4},

                                   {Option::Put, 110, 0, 100, 0, 0.06, 1, 0.1, 0, 0.25, 12.6978, 1.0e-4},
                                   {Option::Put, 110, 0, 100, 0, 0.06, 1, 0.1, 0, 0.5, 10.9492, 1.0e-4},
                                   {Option::Put, 110, 0, 100, 0, 0.06, 1, 0.1, 0, 0.75, 9.1555, 1.0e-4},

                                   {Option::Put, 90, 0, 100, 0, 0.06, 1, 0.2, 0, 0.25, 4.5863, 1.0e-4},
                                   {Option::Put, 90, 0, 100, 0, 0.06, 1, 0.2, 0, 0.5, 4.1925, 1.0e-4},
                                   {Option::Put, 90, 0, 100, 0, 0.06, 1, 0.2, 0, 0.75, 3.5831, 1.0e-4},

                                   {Option::Put, 110, 0, 100, 0, 0.06, 1, 0.2, 0, 0.25, 19.0255, 1.0e-4},
                                   {Option::Put, 110, 0, 100, 0, 0.06, 1, 0.2, 0, 0.5, 16.9433, 1.0e-4},
                                   {Option::Put, 110, 0, 100, 0, 0.06, 1, 0.2, 0, 0.75, 14.6505, 1.0e-4},

                                   {Option::Put, 90, 0, 100, 0, 0.06, 1, 0.3, 0, 0.25, 9.9348, 1.0e-4},
                                   {Option::Put, 90, 0, 100, 0, 0.06, 1, 0.3, 0, 0.5, 9.1111, 1.0e-4},
                                   {Option::Put, 90, 0, 100, 0, 0.06, 1, 0.3, 0, 0.75, 7.9267, 1.0e-4},

                                   {Option::Put, 110, 0, 100, 0, 0.06, 1, 0.3, 0, 0.25, 25.2112, 1.0e-4},
                                   {Option::Put, 110, 0, 100, 0, 0.06, 1, 0.3, 0, 0.5, 22.8217, 1.0e-4},
                                   {Option::Put, 110, 0, 100, 0, 0.06, 1, 0.3, 0, 0.75, 20.0566, 1.0e-4}};

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    for (auto& value : values)
    {
        Date exDate = today + timeToDays(value.t);
        ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));

        spot->setValue(value.s);
        qRate->setValue(value.q);
        rRate->setValue(value.r);
        vol->setValue(value.v);

        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(value.type, value.strike));

        ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
            new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

        ext::shared_ptr<PricingEngine> engine(new AnalyticContinuousPartialFixedLookbackEngine(stochProcess));

        Date lookbackStart = today + timeToDays(value.t1);
        ContinuousPartialFixedLookbackOption option(lookbackStart, payoff, exercise);
        option.setPricingEngine(engine);

        Real calculated = option.NPV();
        Real expected = value.result;
        Real error = std::fabs(calculated - expected);
        if (error > value.tol)
        {
            REPORT_FAILURE_FIXED("value", values[i].minmax, payoff, exercise, value.s, value.q, value.r, today, value.v,
                                 expected, calculated, error, value.tol);
        }
    }
}

BOOST_AUTO_TEST_CASE(testMonteCarloLookback, *precondition(if_speed(Slow)))
{
    BOOST_TEST_MESSAGE("Testing Monte Carlo engines for lookback options...");

    Real tolerance = 0.1;

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    Real strike = 90;
    Real t = 1;
    Real t1 = 0.25;

    Date exDate = today + timeToDays(t);
    ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    spot->setValue(100);
    qRate->setValue(0);
    rRate->setValue(0.06);
    vol->setValue(0.1);

    ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
        new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

    Option::Type types[] = {Option::Call, Option::Put};

    for (auto type : types)
    {
        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strike));

        /**
         * Partial Fixed
         * **/

        Date lookbackStart = today + timeToDays(t1);
        ContinuousPartialFixedLookbackOption partialFixedLookback(lookbackStart, payoff, exercise);
        ext::shared_ptr<PricingEngine> engine(new AnalyticContinuousPartialFixedLookbackEngine(stochProcess));
        partialFixedLookback.setPricingEngine(engine);

        Real analytical = partialFixedLookback.NPV();

        ext::shared_ptr<PricingEngine> mcpartialfixedengine =
            MakeMCLookbackEngine<ContinuousPartialFixedLookbackOption, PseudoRandom>(stochProcess)
                .withSteps(2000)
                .withAntitheticVariate()
                .withSeed(1)
                .withAbsoluteTolerance(tolerance);

        partialFixedLookback.setPricingEngine(mcpartialfixedengine);
        Real monteCarlo = partialFixedLookback.NPV();

        Real diff = std::abs(analytical - monteCarlo);

        if (diff > tolerance)
        {
            REPORT_FAILURE_MC("Partial Fixed", type, analytical, monteCarlo, tolerance);
        }

        /**
         * Fixed
         * **/

        Real minMax = 100;

        ContinuousFixedLookbackOption fixedLookback(minMax, payoff, exercise);
        ext::shared_ptr<PricingEngine> analyticalfixedengine(new AnalyticContinuousFixedLookbackEngine(stochProcess));
        fixedLookback.setPricingEngine(analyticalfixedengine);

        analytical = fixedLookback.NPV();

        ext::shared_ptr<PricingEngine> mcfixedengine =
            MakeMCLookbackEngine<ContinuousFixedLookbackOption, PseudoRandom>(stochProcess)
                .withSteps(2000)
                .withAntitheticVariate()
                .withSeed(1)
                .withAbsoluteTolerance(tolerance);

        fixedLookback.setPricingEngine(mcfixedengine);
        monteCarlo = fixedLookback.NPV();

        diff = std::abs(analytical - monteCarlo);

        if (diff > tolerance)
        {
            REPORT_FAILURE_MC("Fixed", type, analytical, monteCarlo, tolerance);
        }

        /**
         * Partial Floating
         * **/

        Real lambda = 1;
        Date lookbackEnd = today + timeToDays(t1);

        ext::shared_ptr<FloatingTypePayoff> floatingPayoff(new FloatingTypePayoff(type));

        ContinuousPartialFloatingLookbackOption partialFloating(minMax, lambda, lookbackEnd, floatingPayoff, exercise);
        ext::shared_ptr<PricingEngine> analyticalpartialFloatingengine(
            new AnalyticContinuousPartialFloatingLookbackEngine(stochProcess));
        partialFloating.setPricingEngine(analyticalpartialFloatingengine);

        analytical = partialFloating.NPV();

        ext::shared_ptr<PricingEngine> mcpartialfloatingengine =
            MakeMCLookbackEngine<ContinuousPartialFloatingLookbackOption, PseudoRandom>(stochProcess)
                .withSteps(2000)
                .withAntitheticVariate()
                .withSeed(1)
                .withAbsoluteTolerance(tolerance);

        partialFloating.setPricingEngine(mcpartialfloatingengine);
        monteCarlo = partialFloating.NPV();

        diff = std::abs(analytical - monteCarlo);

        if (diff > tolerance)
        {
            REPORT_FAILURE_MC("Partial Floating", type, analytical, monteCarlo, tolerance);
        }

        /**
         * Floating
         * **/

        ContinuousFloatingLookbackOption floating(minMax, floatingPayoff, exercise);
        ext::shared_ptr<PricingEngine> analyticalFloatingengine(
            new AnalyticContinuousFloatingLookbackEngine(stochProcess));
        floating.setPricingEngine(analyticalFloatingengine);

        analytical = floating.NPV();

        ext::shared_ptr<PricingEngine> mcfloatingengine =
            MakeMCLookbackEngine<ContinuousFloatingLookbackOption, PseudoRandom>(stochProcess)
                .withSteps(2000)
                .withAntitheticVariate()
                .withSeed(1)
                .withAbsoluteTolerance(tolerance);

        floating.setPricingEngine(mcfloatingengine);
        monteCarlo = floating.NPV();

        diff = std::abs(analytical - monteCarlo);

        if (diff > tolerance)
        {
            REPORT_FAILURE_MC("Floating", type, analytical, monteCarlo, tolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousLookbackZeroCarry)
{
    BOOST_TEST_MESSAGE("Testing analytic continuous lookback options with no carry...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual360();

    struct Contract
    {
        bool floating;
        Option::Type type;
        Real strike, minmax;
    };

    const auto price = [&](const Contract& c, Rate rate, Rate yield, Volatility vol, Integer days)
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, yield, dc)),
            Handle<YieldTermStructure>(flatRate(today, rate, dc)),
            Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
        const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + days);
        if (c.floating)
        {
            ContinuousFloatingLookbackOption option(c.minmax, ext::make_shared<FloatingTypePayoff>(c.type), exercise);
            option.setPricingEngine(ext::make_shared<AnalyticContinuousFloatingLookbackEngine>(process));
            return option.NPV();
        }
        ContinuousFixedLookbackOption option(c.minmax, ext::make_shared<PlainVanillaPayoff>(c.type, c.strike),
                                             exercise);
        option.setPricingEngine(ext::make_shared<AnalyticContinuousFixedLookbackEngine>(process));
        return option.NPV();
    };

    // The published formulas at 120 digits, with a carry of 1e-60 for the zero carry.
    const struct
    {
        Contract contract;
        Rate rate;
        Volatility vol;
        Integer days;
        Real expected;
    } zeroCarry[] = {{{true, Option::Call, 0.0, 90.0}, 0.05, 0.3, 360, 21.817075601587063},
                     {{true, Option::Put, 0.0, 110.0}, 0.05, 0.3, 360, 26.407720137962976},
                     {{true, Option::Call, 0.0, 100.0}, 0.05, 0.3, 360, 20.714160307478138},
                     {{true, Option::Put, 0.0, 100.0}, 0.0, 0.1, 1800, 19.128387203888579},
                     {{false, Option::Call, 95.0, 110.0}, 0.05, 0.3, 360, 31.163867260466546},
                     {{false, Option::Call, 105.0, 100.0}, 0.05, 0.3, 360, 20.604933499042216},
                     {{false, Option::Put, 105.0, 90.0}, 0.05, 0.3, 360, 26.573222724090633},
                     {{false, Option::Put, 95.0, 100.0}, 0.05, 0.3, 360, 16.226584162896631},
                     {{false, Option::Call, 100.0, 120.0}, 0.0, 0.1, 1800, 26.030589787213454},
                     {{false, Option::Put, 100.0, 80.0}, 0.02, 1.0, 90, 36.469159235623424}};

    for (const auto& c : zeroCarry)
    {
        BOOST_TEST_CONTEXT((c.contract.floating ? "floating " : "fixed ")
                           << c.contract.type << ", strike " << c.contract.strike << ", extremum " << c.contract.minmax
                           << ", rate " << c.rate << ", volatility " << c.vol << ", " << c.days << " days")
        {
            BOOST_CHECK_SMALL(price(c.contract, c.rate, c.rate, c.vol, c.days) - c.expected, 1.0e-12);
        }
    }

    // Around zero, on both sides of the switch to the limit.  A tiny carry used
    // to lose its digits to the cancellation in the ratio.
    const Contract floatingCall = {true, Option::Call, 0.0, 90.0}, floatingPut = {true, Option::Put, 0.0, 110.0};
    const Contract fixedCall = {false, Option::Call, 95.0, 110.0}, fixedPut = {false, Option::Put, 105.0, 90.0};
    const struct
    {
        Rate carry;
        Real floatingCall, fixedCall, fixedPut, floatingPut;
    } smallCarry[] = {{1.0e-13, 21.817075601593267, 31.163867260472095, 26.573222724087325, 26.407720137959013},
                      {-1.0e-13, 21.81707560158086, 31.163867260460996, 26.573222724093942, 26.407720137966939},
                      {1.0e-10, 21.817075607790629, 31.163867266015977, 26.573222720781905, 26.407720134000113},
                      {-1.0e-10, 21.817075595383497, 31.163867254917114, 26.573222727399362, 26.407720141925838},
                      {1.0e-9, 21.817075663622723, 31.163867315960862, 26.573222691003351, 26.40772009833435},
                      {-1.0e-9, 21.817075539551404, 31.16386720497223, 26.573222757177916, 26.407720177591602}};

    for (const auto& c : smallCarry)
    {
        BOOST_TEST_CONTEXT("carry " << c.carry)
        {
            const Rate rate = 0.05, yield = rate - c.carry;
            BOOST_CHECK_SMALL(price(floatingCall, rate, yield, 0.3, 360) - c.floatingCall, 1.0e-6);
            BOOST_CHECK_SMALL(price(fixedCall, rate, yield, 0.3, 360) - c.fixedCall, 1.0e-6);
            BOOST_CHECK_SMALL(price(fixedPut, rate, yield, 0.3, 360) - c.fixedPut, 1.0e-6);
            BOOST_CHECK_SMALL(price(floatingPut, rate, yield, 0.3, 360) - c.floatingPut, 1.0e-6);
        }
    }

    // A long, volatile option is the most sensitive to where the switch is.
    BOOST_CHECK_SMALL(price(fixedCall, 0.05, 0.05 - 3.0e-8, 1.0, 1800) - 267.86549772391974, 1.0e-6);
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousPartialLookbackZeroCarry)
{
    BOOST_TEST_MESSAGE("Testing analytic continuous partial lookback options with no carry...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual360();

    struct Contract
    {
        bool floating;
        Option::Type type;
        // the strike of a fixed contract and the extremum so far of a floating one
        Real level, lambda;
        Volatility vol;
        Integer days, boundary;
    };

    const auto makeProcess = [&](Rate rate, Rate yield, Volatility vol)
    {
        return ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                                                           Handle<YieldTermStructure>(flatRate(today, yield, dc)),
                                                           Handle<YieldTermStructure>(flatRate(today, rate, dc)),
                                                           Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
    };

    const auto price = [&](const Contract& c, Rate rate, Rate yield)
    {
        const auto process = makeProcess(rate, yield, c.vol);
        const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + c.days);
        if (c.floating)
        {
            ContinuousPartialFloatingLookbackOption option(c.level, c.lambda, today + c.boundary,
                                                           ext::make_shared<FloatingTypePayoff>(c.type), exercise);
            option.setPricingEngine(ext::make_shared<AnalyticContinuousPartialFloatingLookbackEngine>(process));
            return option.NPV();
        }
        ContinuousPartialFixedLookbackOption option(today + c.boundary,
                                                    ext::make_shared<PlainVanillaPayoff>(c.type, c.level), exercise);
        option.setPricingEngine(ext::make_shared<AnalyticContinuousPartialFixedLookbackEngine>(process));
        return option.NPV();
    };

    // The published formulas at 40 digits, the mean of their values at carries of
    // +1e-14 and -1e-14.  The last two of each kind look back over the whole period.
    const struct
    {
        Contract contract;
        Real expected;
    } zeroCarry[] = {{{false, Option::Call, 100.0, 1.0, 0.2, 360, 180}, 13.591379866472034},
                     {{false, Option::Put, 100.0, 1.0, 0.2, 360, 180}, 12.337868766797148},
                     {{false, Option::Call, 90.0, 1.0, 0.3, 360, 90}, 31.368195271767632},
                     {{false, Option::Put, 110.0, 1.0, 0.1, 360, 270}, 13.515472652626215},
                     {{false, Option::Call, 100.0, 1.0, 0.3, 360, 360}, 11.342020640681279},
                     {{false, Option::Put, 100.0, 1.0, 0.3, 360, 360}, 11.342020640681279},
                     {{true, Option::Call, 100.0, 1.0, 0.2, 360, 180}, 12.337868766797148},
                     {{true, Option::Put, 100.0, 1.0, 0.2, 360, 180}, 13.591379866472034},
                     {{true, Option::Call, 90.0, 1.1, 0.3, 360, 90}, 13.05103336696893},
                     {{true, Option::Put, 110.0, 0.9, 0.1, 360, 270}, 3.396700226620335},
                     {{true, Option::Call, 90.0, 1.1, 0.3, 360, 360}, 15.416494830702391},
                     {{true, Option::Put, 110.0, 0.9, 0.3, 360, 360}, 15.747852094781578}};

    for (const auto& c : zeroCarry)
    {
        BOOST_TEST_CONTEXT((c.contract.floating ? "floating " : "fixed ")
                           << c.contract.type << ", level " << c.contract.level << ", lambda " << c.contract.lambda
                           << ", volatility " << c.contract.vol << ", boundary after " << c.contract.boundary
                           << " days")
        {
            BOOST_CHECK_SMALL(price(c.contract, 0.05, 0.05) - c.expected, 1.0e-12);
        }
    }

    // Around zero, on both sides of the switch to the limit.  A tiny carry used
    // to lose its digits to the cancellation in the ratio.
    const Contract fixedCall = {false, Option::Call, 100.0, 1.0, 0.3, 360, 180};
    const Contract fixedPut = {false, Option::Put, 100.0, 1.0, 0.3, 360, 180};
    const Contract floatingCall = {true, Option::Call, 90.0, 1.1, 0.3, 360, 180};
    const Contract floatingPut = {true, Option::Put, 110.0, 0.9, 0.3, 360, 180};
    const struct
    {
        Rate carry;
        Real fixedCall, fixedPut, floatingCall, floatingPut;
    } smallCarry[] = {{1.0e-12, 20.871743755150182, 18.052757719952714, 14.2026795105722, 14.169221518894742},
                      {-1.0e-12, 20.871743755014562, 18.052757720041314, 14.20267951045812, 14.16922151897838},
                      {1.0e-10, 20.871743761863363, 18.052757715567016, 14.202679516219149, 14.169221514754692},
                      {-1.0e-10, 20.871743748301382, 18.052757724427013, 14.20267950481117, 14.16922152311843},
                      {1.0e-9, 20.87174382289228, 18.052757675697031, 14.202679567555058, 14.16922147711787},
                      {-1.0e-9, 20.871743687272465, 18.052757764296998, 14.202679453475262, 14.169221560755252}};

    for (const auto& c : smallCarry)
    {
        BOOST_TEST_CONTEXT("carry " << c.carry)
        {
            const Rate rate = 0.05, yield = rate - c.carry;
            BOOST_CHECK_SMALL(price(fixedCall, rate, yield) - c.fixedCall, 1.0e-6);
            BOOST_CHECK_SMALL(price(fixedPut, rate, yield) - c.fixedPut, 1.0e-6);
            BOOST_CHECK_SMALL(price(floatingCall, rate, yield) - c.floatingCall, 1.0e-6);
            BOOST_CHECK_SMALL(price(floatingPut, rate, yield) - c.floatingPut, 1.0e-6);
        }
    }

    // A long and volatile option moves most with the carry, and shows the size of the switch.
    const Contract longFixed = {false, Option::Call, 100.0, 1.0, 1.0, 1800, 900};
    const Contract longFloating = {true, Option::Put, 110.0, 0.9, 1.0, 1800, 900};
    const struct
    {
        Rate carry;
        Real fixedCall, floatingPut;
    } longOption[] = {{3.0e-9, 188.93398614369479, 167.51787262972205},
                      {-3.0e-9, 188.93398116816085, 167.51787206281983},
                      {3.0e-8, 188.93400853359913, 167.51787518078202},
                      {-3.0e-8, 188.93395877825973, 167.51786951175987}};

    for (const auto& c : longOption)
    {
        BOOST_TEST_CONTEXT("long option, carry " << c.carry)
        {
            const Rate rate = 0.05, yield = rate - c.carry;
            BOOST_CHECK_SMALL(price(longFixed, rate, yield) - c.fixedCall, 2.0e-6);
            BOOST_CHECK_SMALL(price(longFloating, rate, yield) - c.floatingPut, 2.0e-6);
        }
    }

    // Looking back over the whole period, a partial lookback is the contract it generalizes.
    for (Rate rate : {0.05, 0.0})
    {
        const auto process = makeProcess(rate, rate, 0.2);
        const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + 360);
        for (Option::Type type : {Option::Call, Option::Put})
        {
            BOOST_TEST_CONTEXT(type << ", rate " << rate)
            {
                const Contract fixed = {false, type, 105.0, 1.0, 0.2, 360, 360};
                VanillaOption vanilla(ext::make_shared<PlainVanillaPayoff>(type, 105.0), exercise);
                vanilla.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
                BOOST_CHECK_SMALL(price(fixed, rate, rate) - vanilla.NPV(), 1.0e-12);

                const Real extremum = type == Option::Call ? 90.0 : 110.0;
                const Contract floating = {true, type, extremum, 1.0, 0.2, 360, 360};
                ContinuousFloatingLookbackOption full(extremum, ext::make_shared<FloatingTypePayoff>(type), exercise);
                full.setPricingEngine(ext::make_shared<AnalyticContinuousFloatingLookbackEngine>(process));
                BOOST_CHECK_SMALL(price(floating, rate, rate) - full.NPV(), 1.0e-12);

                // Looking back from today, or only at today, gives the other two the other way round.
                const Contract fromToday = {false, type, 105.0, 1.0, 0.2, 360, 0};
                ContinuousFixedLookbackOption fullFixed(100.0, ext::make_shared<PlainVanillaPayoff>(type, 105.0),
                                                        exercise);
                fullFixed.setPricingEngine(ext::make_shared<AnalyticContinuousFixedLookbackEngine>(process));
                BOOST_CHECK_SMALL(price(fromToday, rate, rate) - fullFixed.NPV(), 1.0e-12);

                const Contract untilToday = {true, type, extremum, 1.0, 0.2, 360, 0};
                VanillaOption atExtremum(ext::make_shared<PlainVanillaPayoff>(type, extremum), exercise);
                atExtremum.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
                BOOST_CHECK_SMALL(price(untilToday, rate, rate) - atExtremum.NPV(), 1.0e-12);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousPartialLookbackFromToday)
{
    BOOST_TEST_MESSAGE("Testing analytic continuous partial lookback options with their boundary today...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual360();
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + 360);
    const Real spot = 100.0;

    const auto makeProcess = [&](Rate rate, Rate yield)
    {
        return ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(spot)),
                                                           Handle<YieldTermStructure>(flatRate(today, yield, dc)),
                                                           Handle<YieldTermStructure>(flatRate(today, rate, dc)),
                                                           Handle<BlackVolTermStructure>(flatVol(today, 0.2, dc)));
    };

    const struct
    {
        Rate rate, yield;
    } carries[] = {{0.05, 0.02}, {0.02, 0.05}, {0.05, 0.05}, {0.0, 0.0}};

    for (const auto& c : carries)
    {
        const auto process = makeProcess(c.rate, c.yield);
        const auto fixedEngine = ext::make_shared<AnalyticContinuousPartialFixedLookbackEngine>(process);
        const auto floatingEngine = ext::make_shared<AnalyticContinuousPartialFloatingLookbackEngine>(process);

        for (Option::Type type : {Option::Call, Option::Put})
        {
            // Looking back from today is the full contract, with the spot as its extremum so far.
            for (Real strike : {90.0, 100.0, 110.0})
            {
                BOOST_TEST_CONTEXT("rate " << c.rate << ", yield " << c.yield << ", " << type << ", strike " << strike)
                {
                    const auto payoff = ext::make_shared<PlainVanillaPayoff>(type, strike);
                    ContinuousPartialFixedLookbackOption partial(today, payoff, exercise);
                    partial.setPricingEngine(fixedEngine);
                    ContinuousFixedLookbackOption full(spot, payoff, exercise);
                    full.setPricingEngine(ext::make_shared<AnalyticContinuousFixedLookbackEngine>(process));
                    BOOST_CHECK_SMALL(partial.NPV() - full.NPV(), 1.0e-12);
                }
            }

            // Looking back only at today leaves the extremum so far, so it's a vanilla.
            const Real lambda = type == Option::Call ? 1.1 : 0.9;
            const Real other = type == Option::Call ? 90.0 : 110.0;
            for (Real extremum : {spot, other})
            {
                for (Real factor : {1.0, lambda})
                {
                    BOOST_TEST_CONTEXT("rate " << c.rate << ", yield " << c.yield << ", " << type << ", extremum "
                                               << extremum << ", lambda " << factor)
                    {
                        ContinuousPartialFloatingLookbackOption partial(
                            extremum, factor, today, ext::make_shared<FloatingTypePayoff>(type), exercise);
                        partial.setPricingEngine(floatingEngine);
                        VanillaOption vanilla(ext::make_shared<PlainVanillaPayoff>(type, factor * extremum), exercise);
                        vanilla.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
                        BOOST_CHECK_SMALL(partial.NPV() - vanilla.NPV(), 1.0e-12);
                    }
                }
            }

            // A boundary in the past isn't a contract these formulas price.
            for (Real level : {spot, 110.0})
            {
                ContinuousPartialFixedLookbackOption fixed(today - 30,
                                                           ext::make_shared<PlainVanillaPayoff>(type, level), exercise);
                fixed.setPricingEngine(fixedEngine);
                BOOST_CHECK_EXCEPTION(fixed.NPV(), Error,
                                      ExpectedErrorMessage("lookback start date must not be in the past"));

                ContinuousPartialFloatingLookbackOption floating(level, 1.0, today - 30,
                                                                 ext::make_shared<FloatingTypePayoff>(type), exercise);
                floating.setPricingEngine(floatingEngine);
                BOOST_CHECK_EXCEPTION(floating.NPV(), Error,
                                      ExpectedErrorMessage("lookback end date must not be in the past"));
            }
        }
    }
}

namespace
{
    // A partial lookback: a fixed one looks back from its date to the exercise, a floating one from today to its date,
    // from its extreme so far and with its lambda.
    struct PartialLookbackContract
    {
        bool floating;
        Option::Type type;
        Real strikeOrExtreme, lambda;
    };

    Real partialLookbackValue(const PartialLookbackContract& c,
                              const ext::shared_ptr<GeneralizedBlackScholesProcess>& process,
                              const Date& date,
                              const Date& exercise)
    {
        const auto toExercise = ext::make_shared<EuropeanExercise>(exercise);
        if (c.floating)
        {
            ContinuousPartialFloatingLookbackOption option(c.strikeOrExtreme, c.lambda, date,
                                                           ext::make_shared<FloatingTypePayoff>(c.type), toExercise);
            option.setPricingEngine(ext::make_shared<AnalyticContinuousPartialFloatingLookbackEngine>(process));
            return option.NPV();
        }
        ContinuousPartialFixedLookbackOption option(
            date, ext::make_shared<PlainVanillaPayoff>(c.type, c.strikeOrExtreme), toExercise);
        option.setPricingEngine(ext::make_shared<AnalyticContinuousPartialFixedLookbackEngine>(process));
        return option.NPV();
    }

    // fixed ones at three strikes; floating ones from an extreme at the spot or 5 from it, with lambda 1 or 10 % from
    // it
    const PartialLookbackContract partialLookbackContracts[] = {
        {false, Option::Call, 90.0, 1.0}, {false, Option::Call, 100.0, 1.0}, {false, Option::Call, 110.0, 1.0},
        {false, Option::Put, 90.0, 1.0},  {false, Option::Put, 100.0, 1.0},  {false, Option::Put, 110.0, 1.0},
        {true, Option::Call, 100.0, 1.0}, {true, Option::Call, 95.0, 1.0},   {true, Option::Call, 100.0, 1.1},
        {true, Option::Put, 100.0, 1.0},  {true, Option::Put, 105.0, 1.0},   {true, Option::Put, 100.0, 0.9}};
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousPartialLookbacksOnTermStructures)
{
    BOOST_TEST_MESSAGE("Testing analytic continuous partial lookback options on curves and volatilities that aren't "
                       "flat...");

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date first = today + 182, exercise = today + 365;

    // Each market's forward rates and forward variance are flat from today to the first date and from there to the
    // exercise, but not over both: the volatility rises or falls at the first date, the risk-free or the dividend rate
    // rises there, or all of them move. The contracts look back from the first date (fixed) or to it (floating), so the
    // drift per unit of variance is constant over the lookback period, where the formulas are exact. Values from the
    // definition, conditioned on the underlying at the first date: the fixed ones in mpmath at 30 digits with the
    // closed-form law of the extreme after it, the floating ones with the law of the extreme of its bridge before it,
    // by Gauss-Legendre rules in double precision, which agree with mpmath to 1e-16 where both were run. The engines
    // took flat rates and a flat volatility to the exercise, and missed all 60 by up to 3.6. Four more look back over
    // their whole life, fixed ones from today and floating ones to the exercise. The drift per unit of variance changes
    // inside their period, which the formulas take it as constant over (#532), so their values are the definition on
    // a market with the same forwards and variances at the exercise and that drift constant: they check the formulas
    // on what the engines read, which the engines read before too, not the market.
    const struct
    {
        Rate r1, r2, q1, q2;
        Volatility vol1, vol2; // the Black volatilities to the first date and to the exercise
    } markets[] = {{0.05, 0.05, 0.02, 0.02, 0.15, 0.25},
                   {0.05, 0.05, 0.02, 0.02, 0.22, 0.18},
                   {0.01, 0.09, 0.02, 0.02, 0.20, 0.20},
                   {0.03, 0.03, 0.00, 0.10, 0.20, 0.20},
                   {0.08, 0.02, 0.10, 0.00, 0.15, 0.25}};
    const Real values[][16] = {
        {30.65626518529, 21.80539600173, 14.385189978, 8.131519067891, 15.26131631563, 23.95478795338, 14.64600102801,
         15.33082339688, 9.79020003508, 12.85466810675, 13.42934364068, 7.002855710728, 22.31571804623, 16.40116308167,
         19.29808796227, 19.41879316563},
        {19.81284225779, 12.35082754242, 6.882550285701, 3.669571129794, 8.692283482478, 15.83130971408, 14.13382406084,
         14.72665891623, 7.854047595516, 11.72504497574, 12.26165259729, 4.701113240732, 16.18219296445, 11.72092864831,
         14.61785352892, 13.28526808384},
        {22.77342375498, 14.87419005598, 8.81787440887, 5.397178969008, 11.53918818996, 19.55065931595, 14.82275632192,
         15.35523500095, 8.980578931258, 11.4169212644, 12.01799138683, 5.189864564088, 17.91193172047, 13.07340501605,
         15.98075375752, 15.004582979},
        {21.59788570973, 13.63795960366, 7.696423866305, 6.403311987962, 12.93856552439, 21.22771987203, 10.74128952013,
         11.30339643804, 5.953350518012, 15.93045007658, 16.5142175569, 8.023423301946, 15.37616831675, 15.38932913683,
         13.45468858445, 17.31080886913},
        {27.57740354893, 19.00588540689, 12.12323497454, 9.47236717171, 17.10356608466, 26.04782263951, 13.2279468512,
         13.75490417237, 8.680054793683, 13.69838061554, 14.43889120701, 7.625175287244, 20.51480573585, 17.53667521531,
         17.54188800257, 20.5095929486}};
    const PartialLookbackContract wholeLife[] = {{false, Option::Call, 100.0, 1.0},
                                                 {false, Option::Put, 100.0, 1.0},
                                                 {true, Option::Call, 100.0, 1.0},
                                                 {true, Option::Put, 100.0, 1.0}};

    // forward rates of f1 to the first date and f2 from there
    auto curve = [&](Rate f1, Rate f2)
    {
        return Handle<YieldTermStructure>(ext::make_shared<ForwardCurve>(std::vector<Date>{today, first, exercise},
                                                                         std::vector<Rate>{f1, f1, f2}, dc));
    };
    for (Size i = 0; i < std::size(markets); ++i)
    {
        const auto& m = markets[i];
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), curve(m.q1, m.q2), curve(m.r1, m.r2),
            Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceCurve>(
                today, std::vector<Date>{first, exercise}, std::vector<Volatility>{m.vol1, m.vol2}, dc)));
        for (Size j = 0; j < 16; ++j)
        {
            const bool onFirst = j < std::size(partialLookbackContracts);
            const auto& c = onFirst ? partialLookbackContracts[j] : wholeLife[j - std::size(partialLookbackContracts)];
            const Date date = onFirst ? first : c.floating ? exercise : today;
            BOOST_TEST_CONTEXT("market " << i << ": " << (c.floating ? "floating " : "fixed ") << c.type << " at "
                                         << c.strikeOrExtreme << ", lambda " << c.lambda << ", lookback date " << date)
            {
                BOOST_CHECK_SMALL(partialLookbackValue(c, process, date, exercise) - values[i][j], 1.0e-10);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousPartialLookbacksOnASmile)
{
    BOOST_TEST_MESSAGE("Testing analytic continuous partial lookback options on a volatility smile...");

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date first = today + 182, exercise = today + 365;

    // A volatility surface whose variances at the two dates, at a fixed lookback's strike or a floating one's extreme
    // so far, are the ones the definition takes, as in testAnalyticContinuousPartialLookbacksOnTermStructures: on a
    // smile they differ from contract to contract. The engines read the volatility to the exercise for both spans, and
    // missed all 12 contracts, by up to 1.3.
    const std::vector<Real> strikes = {80, 85, 90, 95, 100, 105, 110, 115, 120, 125};
    const Volatility vols[][2] = {{0.26, 0.28},   {0.24, 0.265}, {0.22, 0.25}, {0.20, 0.235}, {0.18, 0.22},
                                  {0.185, 0.222}, {0.19, 0.225}, {0.20, 0.23}, {0.21, 0.235}, {0.22, 0.24}};
    Matrix volMatrix(strikes.size(), 2);
    for (Size i = 0; i < strikes.size(); ++i)
    {
        volMatrix[i][0] = vols[i][0];
        volMatrix[i][1] = vols[i][1];
    }
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.02, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)),
        Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceSurface>(
            today, NullCalendar(), std::vector<Date>{first, exercise}, strikes, volMatrix, dc)));

    const Real values[] = {28.37391815323, 18.24846129982, 11.72505339873, 7.83981007305,
                           12.80805148121, 21.2237573562,  14.36616754741, 15.94566271971,
                           9.081632525487, 12.44628547954, 13.20582760897, 6.221900609497};
    for (Size j = 0; j < std::size(partialLookbackContracts); ++j)
    {
        const auto& c = partialLookbackContracts[j];
        BOOST_TEST_CONTEXT((c.floating ? "floating " : "fixed ")
                           << c.type << " at " << c.strikeOrExtreme << ", lambda " << c.lambda)
        {
            BOOST_CHECK_SMALL(partialLookbackValue(c, process, first, exercise) - values[j], 1.0e-10);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousPartialLookbacksWithLittleOrNoVariance)
{
    BOOST_TEST_MESSAGE("Testing analytic continuous partial lookback options with little or no variance over a "
                       "span...");

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date first = today + 182, exercise = today + 365;
    const Time t1 = dc.yearFraction(today, first), t2 = dc.yearFraction(today, exercise);

    // the variances v1 to the first date and v2 to the exercise, on flat rates
    auto value = [&](const PartialLookbackContract& c, Real v1, Real v2, Rate r, Rate q)
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, q, dc)),
            Handle<YieldTermStructure>(flatRate(today, r, dc)),
            Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceCurve>(
                today, std::vector<Date>{first, exercise},
                std::vector<Volatility>{std::sqrt(v1 / t1), std::sqrt(v2 / t2)}, dc, false)));
        return partialLookbackValue(c, process, first, exercise);
    };
    const Real v1 = 0.04 * t1;

    // With no variance over the lookback period the underlying follows its forward through it, which on flat rates
    // moves one way: a fixed lookback is the vanilla option to the first date on the forward there times the larger,
    // or for a put the smaller, of 1 and the forward's growth over the period, and a floating one is the vanilla option
    // from the first date struck at lambda times the smallest, or largest, of its extreme so far, the spot and the
    // forward at the first date. The engines read the volatility to the exercise for the period too.
    const struct
    {
        Rate r, q;
        Real values[12];
    } withoutVariance[] = {
        {0.05,
         0.02,
         {13.57327735912, 7.006916483992, 2.994573329718, 1.405001408553, 4.708653635515, 10.59290499737,
          7.014199820519, 9.988281761734, 3.00159494426, 4.783619539716, 6.556668383801, 1.429695437117}},
        {0.02,
         0.05,
         {10.40250380991, 4.780012256985, 1.789063429533, 2.424186934554, 7.006916483992, 14.16686387851,
          4.712594387375, 6.36774143691, 1.766350800271, 7.014199820519, 10.32365833815, 2.430317362921}}};
    // With no variance after the end of a floating lookback's period the underlying follows its forward from there,
    // and where lambda times that growth leaves the payoff positive throughout it is linear. Values from the
    // definition, as in testAnalyticContinuousPartialLookbacksOnTermStructures.
    const struct
    {
        Rate r, q;
        Real values[6];
    } withoutVarianceAfter[] = {
        {0.05, 0.02, {12.53077004678, 13.23135655247, 5.488887899862, 9.202377721104, 9.829334962089, 2.540536553685}},
        {0.02, 0.05, {8.401897569934, 8.97393070059, 2.98744036413, 13.64700712904, 14.4495472385, 4.764153402677}}};
    for (const auto& m : withoutVariance)
    {
        for (Size j = 0; j < std::size(partialLookbackContracts); ++j)
        {
            const auto& c = partialLookbackContracts[j];
            BOOST_TEST_CONTEXT("r " << m.r << ", q " << m.q << ": " << (c.floating ? "floating " : "fixed ") << c.type
                                    << " at " << c.strikeOrExtreme << ", lambda " << c.lambda)
            {
                if (c.floating)
                {
                    BOOST_CHECK_SMALL(value(c, 0.0, 0.02, m.r, m.q) - m.values[j], 1.0e-10);
                }
                else
                {
                    BOOST_CHECK_SMALL(value(c, v1, v1, m.r, m.q) - m.values[j], 1.0e-10);
                    // A variance to the exercise 2e-14 below the one to the first date, as rounding can leave it, is
                    // none over the period.
                    BOOST_CHECK_SMALL(value(c, v1, v1 * (1.0 - 2.0e-14), m.r, m.q) - m.values[j], 1.0e-10);
                }
            }
        }
    }
    for (const auto& m : withoutVarianceAfter)
    {
        for (Size j = 0; j < 6; ++j)
        {
            const auto& c = partialLookbackContracts[6 + j];
            BOOST_TEST_CONTEXT("r " << m.r << ", q " << m.q << ", no variance after the period: " << c.type << " at "
                                    << c.strikeOrExtreme << ", lambda " << c.lambda)
            {
                BOOST_CHECK_SMALL(value(c, v1, v1, m.r, m.q) - m.values[j], 1.0e-10);
                BOOST_CHECK_SMALL(value(c, v1, v1 * (1.0 - 2.0e-14), m.r, m.q) - m.values[j], 1.0e-10);
            }
        }
    }
    // A variance that falls further is refused.
    BOOST_CHECK_EXCEPTION(value(partialLookbackContracts[1], v1, 0.75 * v1, 0.05, 0.02), Error,
                          ExpectedErrorMessage("is below the one to the start of the lookback period"));
    BOOST_CHECK_EXCEPTION(value(partialLookbackContracts[6], v1, 0.75 * v1, 0.05, 0.02), Error,
                          ExpectedErrorMessage("is below the one to the end of the lookback period"));

    // With little variance over the lookback period and some carry over it, the drift per unit of variance there is
    // large, and the formulas' reflected terms are large powers times small normal probabilities. Past 0.5 /
    // QL_EPSILON on their logarithms the engines take the period as having no variance. Values from the definition, at
    // r 5 % and q 2 %. The engines take the fixed lookbacks with a variance of 1e-10 over the period, and the floating
    // ones with 1e-9 over it or 1e-12 after it, by the formulas: within 1e-14 of these, relatively, but 3e-9 for the
    // floating ones with 1e-9. They take both kinds with 1e-11 over the period by the limit, within 5e-9; there the
    // formulas were up to 2e-4 off for the fixed lookbacks and 1e-3 for the floating ones.
    const struct
    {
        bool floating;
        Real v1, v2, tolerance;
        Real values[6];
    } littleVariance[] = {{false,
                           v1,
                           v1 + 1.0e-10,
                           1.0e-12,
                           {13.57327764367729, 7.006916696520283, 2.994573455798260, 1.405001465723769,
                            4.708653773513941, 10.59290521912030}},
                          {false,
                           v1,
                           v1 + 1.0e-11,
                           1.0e-7,
                           {13.57327738757716, 7.006916505245153, 2.994573342325838, 1.405001414269898,
                            4.708653649314457, 10.59290501954117}},
                          {true,
                           1.0e-9,
                           1.0e-9 + 0.02,
                           1.0e-7,
                           {7.014201721876812, 9.988281873984690, 3.001596111705583, 4.783621107527127,
                            6.556668521788928, 1.429696068885719}},
                          {true,
                           1.0e-11,
                           1.0e-11 + 0.02,
                           1.0e-7,
                           {7.014199839532866, 9.988281762856510, 3.001594955934927, 4.783619555393598,
                            6.556668385181117, 1.429695443434756}},
                          {true,
                           v1,
                           v1 + 1.0e-12,
                           1.0e-12,
                           {12.53077004677656, 13.23135655247115, 5.488887900083816, 9.202377721432715,
                            9.829334962401790, 2.540536553870383}}};
    for (const auto& m : littleVariance)
    {
        for (Size j = 0; j < 6; ++j)
        {
            const auto& c = partialLookbackContracts[(m.floating ? 6 : 0) + j];
            BOOST_TEST_CONTEXT("variances " << m.v1 << " and " << m.v2 << ": " << (c.floating ? "floating " : "fixed ")
                                            << c.type << " at " << c.strikeOrExtreme << ", lambda " << c.lambda)
            {
                BOOST_CHECK_SMALL(value(c, m.v1, m.v2, 0.05, 0.02) - m.values[j], m.tolerance);
            }
        }
    }

    // At no volatility, and exercised today with reference-date events included, the engines gave NaN for every one of
    // these (#516): each is worth its payoff along the forward, which here rises from 100 to 100 e^0.03.
    Settings::instance().includeReferenceDateEvents() = true;
    const Real alongTheForward = std::exp(-0.05) * (100.0 * std::exp(0.03) - 100.0);
    for (Volatility vol : {0.20, 1.0e-2, 1.0e-4, 0.0})
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.02, dc)),
            Handle<YieldTermStructure>(flatRate(today, 0.05, dc)),
            Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
        for (Option::Type type : {Option::Call, Option::Put})
        {
            BOOST_TEST_CONTEXT("volatility " << vol << ", " << type)
            {
                const bool call = type == Option::Call;
                BOOST_CHECK_SMALL(partialLookbackValue({false, type, call ? 90.0 : 110.0, 1.0}, process, today, today) -
                                      10.0,
                                  1.0e-12);
                BOOST_CHECK_SMALL(
                    partialLookbackValue({true, type, call ? 95.0 : 105.0, 1.0}, process, today, today) - 5.0, 1.0e-12);
                if (vol == 0.0)
                {
                    const Real expected = call ? alongTheForward : 0.0;
                    BOOST_CHECK_SMALL(partialLookbackValue({false, type, 100.0, 1.0}, process, today + 120, exercise) -
                                          expected,
                                      1.0e-12);
                    BOOST_CHECK_SMALL(partialLookbackValue({true, type, 100.0, 1.0}, process, today + 240, exercise) -
                                          expected,
                                      1.0e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousPartialFixedLookbackStruckAtZero)
{
    BOOST_TEST_MESSAGE("Testing analytic continuous partial fixed lookback calls struck at zero...");

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date first = today + 182, exercise = today + 365;

    // A call struck at 0 pays the maximum over the lookback period. As the strike goes to 0 the reflected term's power
    // goes to 0 or to infinity, and its probability to 0 faster than any power of the strike: the engine gave NaN where
    // the carry is negative or zero. Values from the definition, integrated in mpmath at 30 digits; exchanging the rate
    // and the dividend yield leaves the maximum's value from today as it is.
    const struct
    {
        Rate r, q;
        Real fromFirst, fromToday;
    } markets[] = {{0.05, 0.02, 108.798496722, 113.0301354707},
                   {0.02, 0.05, 107.1831028263, 113.0301354707},
                   {0.03, 0.03, 108.5055613705, 113.5268662759}};
    for (const auto& m : markets)
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, m.q, dc)),
            Handle<YieldTermStructure>(flatRate(today, m.r, dc)),
            Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
        BOOST_TEST_CONTEXT("r " << m.r << ", q " << m.q)
        {
            const PartialLookbackContract call = {false, Option::Call, 0.0, 1.0};
            BOOST_CHECK_SMALL(partialLookbackValue(call, process, first, exercise) - m.fromFirst, 1.0e-10);
            BOOST_CHECK_SMALL(partialLookbackValue(call, process, today, exercise) - m.fromToday, 1.0e-10);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
