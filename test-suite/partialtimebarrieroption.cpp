/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2014 Master IMAFA - Polytech'Nice Sophia - Université de Nice Sophia Antipolis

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
#include <ql/instruments/partialtimebarrieroption.hpp>
#include <ql/instruments/vanillaoption.hpp>
#include <ql/math/matrix.hpp>
#include <ql/pricingengines/barrier/analyticpartialtimebarrieroptionengine.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanengine.hpp>
#include <ql/quotes/simplequote.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancecurve.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancesurface.hpp>
#include <ql/termstructures/yield/forwardcurve.hpp>
#include <ql/time/calendars/nullcalendar.hpp>
#include <ql/time/calendars/target.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/utilities/dataformatters.hpp>
#include <iterator>
#include <utility>
#include <vector>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(PartialTimeBarrierOptionTests)

#undef REPORT_FAILURE
#define REPORT_FAILURE(greekName, barrierType, barrier, rebate, payoff, exercise, s, q, r, today, v, expected, \
                       calculated, error, tolerance)                                                           \
    BOOST_ERROR("\n"                                                                                           \
                << barrierTypeToString(barrierType) << " " << exerciseTypeToString(exercise) << " "            \
                << payoff->optionType() << " option with " << payoffTypeToString(payoff) << " payoff:\n"       \
                << "    underlying value: " << s << "\n"                                                       \
                << "    strike:           " << payoff->strike() << "\n"                                        \
                << "    barrier:          " << barrier << "\n"                                                 \
                << "    rebate:           " << rebate << "\n"                                                  \
                << "    dividend yield:   " << io::rate(q) << "\n"                                             \
                << "    risk-free rate:   " << io::rate(r) << "\n"                                             \
                << "    reference date:   " << today << "\n"                                                   \
                << "    maturity:         " << exercise->lastDate() << "\n"                                    \
                << "    volatility:       " << io::volatility(v) << "\n\n"                                     \
                << "    expected   " << greekName << ": " << expected << "\n"                                  \
                << "    calculated " << greekName << ": " << calculated << "\n"                                \
                << "    error:            " << error << "\n"                                                   \
                << "    tolerance:        " << tolerance);

struct TestCase
{
    Real underlying;
    Real strike;
    Integer days;
    Real result;
};


BOOST_AUTO_TEST_CASE(testAnalyticEngine)
{
    BOOST_TEST_MESSAGE("Testing analytic engine for partial-time barrier option...");

    Date today = Settings::instance().evaluationDate();

    Option::Type type = Option::Call;
    DayCounter dc = Actual360();
    Date maturity = today + 360;
    auto exercise = ext::make_shared<EuropeanExercise>(maturity);
    Real barrier = 100.0;
    Real rebate = 0.0;

    auto spot = ext::make_shared<SimpleQuote>();
    auto qRate = ext::make_shared<SimpleQuote>(0.0);
    auto rRate = ext::make_shared<SimpleQuote>(0.1);
    auto vol = ext::make_shared<SimpleQuote>(0.25);

    Handle<Quote> underlying(spot);
    Handle<YieldTermStructure> dividendTS(flatRate(today, qRate, dc));
    Handle<YieldTermStructure> riskFreeTS(flatRate(today, rRate, dc));
    Handle<BlackVolTermStructure> blackVolTS(flatVol(today, vol, dc));

    const auto process = ext::make_shared<BlackScholesMertonProcess>(underlying, dividendTS, riskFreeTS, blackVolTS);
    auto engine = ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process);

    TestCase cases[] = {{95.0, 90.0, 1, 0.0393},     {95.0, 110.0, 1, 0.0000},
                        {105.0, 90.0, 1, 9.8751},    {105.0, 110.0, 1, 6.2303},

                        {95.0, 90.0, 90, 6.2747},    {95.0, 110.0, 90, 3.7352},
                        {105.0, 90.0, 90, 15.6324},  {105.0, 110.0, 90, 9.6812},

                        {95.0, 90.0, 180, 10.3345},  {95.0, 110.0, 180, 5.8712},
                        {105.0, 90.0, 180, 19.2896}, {105.0, 110.0, 180, 11.6055},

                        {95.0, 90.0, 270, 13.4342},  {95.0, 110.0, 270, 7.1270},
                        {105.0, 90.0, 270, 22.0753}, {105.0, 110.0, 270, 12.7342},

                        {95.0, 90.0, 359, 16.8576},  {95.0, 110.0, 359, 7.5763},
                        {105.0, 90.0, 359, 25.1488}, {105.0, 110.0, 359, 13.1376}};

    for (auto& i : cases)
    {
        Date coverEventDate = today + i.days;
        auto payoff = ext::make_shared<PlainVanillaPayoff>(type, i.strike);
        PartialTimeBarrierOption option(Barrier::DownOut, PartialBarrier::EndB1, barrier, rebate, coverEventDate,
                                        payoff, exercise);
        option.setPricingEngine(engine);

        spot->setValue(i.underlying);
        Real calculated = option.NPV();
        Real expected = i.result;
        Real error = std::fabs(calculated - expected);
        Real tolerance = 1e-4;
        if (error > tolerance)
            REPORT_FAILURE("value", Barrier::DownOut, barrier, rebate, payoff, exercise, i.underlying, 0.0, 0.1, today,
                           0.25, expected, calculated, error, tolerance);
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticEnginePutOption)
{
    BOOST_TEST_MESSAGE("Testing analytic engine for partial-time put barrier option...");

    Date today = Settings::instance().evaluationDate();

    Option::Type type = Option::Put;
    DayCounter dc = Actual360();
    Date maturity = today + 360;
    auto exercise = ext::make_shared<EuropeanExercise>(maturity);
    Real barrier = 100.0;
    Real rebate = 0.0;

    auto spot = ext::make_shared<SimpleQuote>();
    auto qRate = ext::make_shared<SimpleQuote>(0.0);
    auto rRate = ext::make_shared<SimpleQuote>(0.1);
    auto vol = ext::make_shared<SimpleQuote>(0.25);

    Handle<Quote> underlying(spot);
    Handle<YieldTermStructure> dividendTS(flatRate(today, qRate, dc));
    Handle<YieldTermStructure> riskFreeTS(flatRate(today, rRate, dc));
    Handle<BlackVolTermStructure> blackVolTS(flatVol(today, vol, dc));

    const auto process = ext::make_shared<BlackScholesMertonProcess>(underlying, dividendTS, riskFreeTS, blackVolTS);
    auto engine = ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process);

    TestCase cases[] = {
        {95.0, 90.0, 1, 1.5551},   {95.0, 95.0, 1, 2.0589},   {90.0, 95.0, 1, 4.4512},   {99.0, 90.0, 1, 0.3404},

        {95.0, 90.0, 90, 2.4181},  {95.0, 95.0, 90, 3.2257},  {90.0, 95.0, 90, 5.0624},  {99.0, 90.0, 90, 1.5992},

        {95.0, 90.0, 180, 3.0021}, {95.0, 95.0, 180, 4.0617}, {90.0, 95.0, 180, 5.7960}, {99.0, 90.0, 180, 2.1903},

        {95.0, 90.0, 270, 3.4194}, {95.0, 95.0, 270, 4.7362}, {90.0, 95.0, 270, 6.4370}, {99.0, 90.0, 270, 2.6025},

        {95.0, 90.0, 359, 3.5965}, {95.0, 95.0, 359, 5.1865}, {90.0, 95.0, 359, 6.8782}, {99.0, 90.0, 359, 2.7759}};

    for (auto& i : cases)
    {
        Date coverEventDate = today + i.days;
        auto payoff = ext::make_shared<PlainVanillaPayoff>(type, i.strike);
        PartialTimeBarrierOption option(Barrier::UpOut, PartialBarrier::EndB1, barrier, rebate, coverEventDate, payoff,
                                        exercise);
        option.setPricingEngine(engine);

        spot->setValue(i.underlying);
        Real calculated = option.NPV();
        Real expected = i.result;
        Real error = std::fabs(calculated - expected);
        Real tolerance = 1e-4;
        if (error > tolerance)
            REPORT_FAILURE("value", Barrier::UpOut, barrier, rebate, payoff, exercise, i.underlying, 0.0, 0.1, today,
                           0.25, expected, calculated, error, tolerance);
    }
}

BOOST_AUTO_TEST_CASE(testPutCallSymmetry)
{
    BOOST_TEST_MESSAGE("Testing put-call symmetry for the partial-time barrier option...");

    Date today = Settings::instance().evaluationDate();

    struct PutCallSymmetryTestCase
    {
        Real callStrike;
        Real callBarrier;
        Barrier::Type callType;
        Real putStrike;
        Real putBarrier;
        Integer days;
        Barrier::Type putType;
    };

    PutCallSymmetryTestCase cases[] = {
        {105.2631, 95.2380, Barrier::DownOut, 95.0, 105.0, 1, Barrier::UpOut},
        {105.2631, 95.2380, Barrier::DownOut, 95.0, 105.0, 90, Barrier::UpOut},
        {105.2631, 95.2380, Barrier::DownOut, 95.0, 105.0, 180, Barrier::UpOut},
        {105.2631, 95.2380, Barrier::DownOut, 95.0, 105.0, 270, Barrier::UpOut},
        {105.2631, 95.2380, Barrier::DownOut, 95.0, 105.0, 359, Barrier::UpOut},

        {110.0, 120.0, Barrier::UpOut, 90.9090, 83.3333, 1, Barrier::DownOut},
        {110.0, 120.0, Barrier::UpOut, 90.9090, 83.3333, 90, Barrier::DownOut},
        {110.0, 120.0, Barrier::UpOut, 90.9090, 83.3333, 180, Barrier::DownOut},
        {110.0, 120.0, Barrier::UpOut, 90.9090, 83.3333, 270, Barrier::DownOut},
        {110.0, 120.0, Barrier::UpOut, 90.9090, 83.3333, 359, Barrier::DownOut},
    };

    DayCounter dc = Actual360();
    Date maturity = today + 360;
    auto exercise = ext::make_shared<EuropeanExercise>(maturity);
    Real r = 0.01;
    Real rebate = 0.0;
    Real spotPrice = 100.0;

    auto spot = ext::make_shared<SimpleQuote>();
    auto qRate = ext::make_shared<SimpleQuote>(0.0);
    auto rRate = ext::make_shared<SimpleQuote>(r);
    auto vol = ext::make_shared<SimpleQuote>(0.25);

    Handle<Quote> underlying(spot);
    Handle<YieldTermStructure> dividendTSCall(flatRate(today, qRate, dc));
    Handle<YieldTermStructure> riskFreeTSCall(flatRate(today, rRate, dc));
    Handle<YieldTermStructure> dividendTSPut(flatRate(today, rRate, dc));
    Handle<YieldTermStructure> riskFreeTSPut(flatRate(today, qRate, dc));
    Handle<BlackVolTermStructure> blackVolTS(flatVol(today, vol, dc));

    const auto callProcess =
        ext::make_shared<BlackScholesMertonProcess>(underlying, dividendTSCall, riskFreeTSCall, blackVolTS);
    const auto putProcess =
        ext::make_shared<BlackScholesMertonProcess>(underlying, dividendTSPut, riskFreeTSPut, blackVolTS);
    auto callEngine = ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(callProcess);
    auto putEngine = ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(putProcess);

    for (auto& i : cases)
    {
        Date coverEventDate = today + i.days;
        auto putPayoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, i.putStrike);
        auto callPayoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, i.callStrike);
        PartialTimeBarrierOption putOption(i.putType, PartialBarrier::EndB1, i.putBarrier, rebate, coverEventDate,
                                           putPayoff, exercise);
        putOption.setPricingEngine(putEngine);
        PartialTimeBarrierOption callOption(i.callType, PartialBarrier::EndB1, i.callBarrier, rebate, coverEventDate,
                                            callPayoff, exercise);
        callOption.setPricingEngine(callEngine);

        spot->setValue(spotPrice);
        Real putValue = putOption.NPV();
        Real callValue = callOption.NPV();
        Real callAmount = (i.putStrike / spotPrice);
        Real error = std::fabs(putValue - callAmount * callValue);
        Real tolerance = 1e-4;
        if (error > tolerance)
            BOOST_ERROR("Failed to reproduce the put-call symmetry for the partial-time barrier options "
                        << "\n    error:      " << error);
    }
}

BOOST_AUTO_TEST_CASE(testInOutParity)
{
    BOOST_TEST_MESSAGE("Testing in-out parity for partial-time barrier options...");

    const Date today(1, January, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const ext::shared_ptr<EuropeanExercise> exercise = ext::make_shared<EuropeanExercise>(today + 182);
    const Date coverEventDate = today + 91;
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.04, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.08, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.25, dc)));
    const auto barrierEngine = ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process);
    const auto vanillaEngine = ext::make_shared<AnalyticEuropeanEngine>(process);

    const struct
    {
        Barrier::Type knockIn, knockOut;
        Real barrier;
    } cases[] = {{Barrier::DownIn, Barrier::DownOut, 85.0}, {Barrier::UpIn, Barrier::UpOut, 115.0}};

    for (auto type : {Option::Put, Option::Call})
    {
        for (Real strike : {80.0, 100.0, 130.0})
        {
            const auto payoff = ext::make_shared<PlainVanillaPayoff>(type, strike);
            VanillaOption vanilla(payoff, exercise);
            vanilla.setPricingEngine(vanillaEngine);

            for (const auto& c : cases)
            {
                PartialTimeBarrierOption knockIn(c.knockIn, PartialBarrier::Start, c.barrier, 0.0, coverEventDate,
                                                 payoff, exercise);
                PartialTimeBarrierOption knockOut(c.knockOut, PartialBarrier::Start, c.barrier, 0.0, coverEventDate,
                                                  payoff, exercise);
                knockIn.setPricingEngine(barrierEngine);
                knockOut.setPricingEngine(barrierEngine);

                BOOST_TEST_CONTEXT(c.knockIn << " at " << c.barrier << ", " << type << " at " << strike)
                {
                    BOOST_CHECK_SMALL(knockIn.NPV() + knockOut.NPV() - vanilla.NPV(), 1.0e-10);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticEngineNearZeroD2)
{
    BOOST_TEST_MESSAGE("Testing that partial-time barrier prices stay finite with d2 near zero...");

    const Date today(1, January, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Integer pillars[] = {91, 182, 365, 730, 1095};
    const Rate rates[] = {0.01, 0.03, 0.05, 0.02, 0.04};
    const Volatility instantVols[] = {0.30, 0.22, 0.20, 0.25, 0.20};
    std::vector<Date> dates = {today}, volDates;
    std::vector<Rate> forwards = {rates[0]};
    std::vector<Rate> yields = {rates[0] - 0.5 * instantVols[0] * instantVols[0]};
    std::vector<Volatility> blackVols;
    Real variance = 0.0;
    Time previous = 0.0;
    for (Size i = 0; i < std::size(pillars); ++i)
    {
        const Date date = today + pillars[i];
        const Time t = dc.yearFraction(today, date);
        variance += instantVols[i] * instantVols[i] * (t - previous);
        previous = t;
        dates.push_back(date);
        volDates.push_back(date);
        forwards.push_back(rates[i]);
        // The carry is half the variance rate, so that d2 cancels to near zero.
        yields.push_back(rates[i] - 0.5 * instantVols[i] * instantVols[i]);
        blackVols.push_back(std::sqrt(variance / t));
    }
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
        Handle<YieldTermStructure>(ext::make_shared<ForwardCurve>(dates, yields, dc)),
        Handle<YieldTermStructure>(ext::make_shared<ForwardCurve>(dates, forwards, dc)),
        Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceCurve>(today, volDates, blackVols, dc, false)));
    auto engine = ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process);
    auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0);
    auto exercise = ext::make_shared<EuropeanExercise>(today + 548);

    for (Barrier::Type type : {Barrier::DownOut, Barrier::DownIn})
    {
        for (PartialBarrier::Range range : {PartialBarrier::Start, PartialBarrier::EndB1})
        {
            if (type == Barrier::DownIn && range == PartialBarrier::EndB1)
                continue;
            PartialTimeBarrierOption option(type, range, 85.0, 0.0, today + 274, payoff, exercise);
            option.setPricingEngine(engine);
            BOOST_TEST_CONTEXT("type " << type << ", range " << Integer(range))
            {
                BOOST_CHECK(std::isfinite(option.NPV()));
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticEngineAgainstDefinition)
{
    BOOST_TEST_MESSAGE("Testing partial-time barrier options against their definition...");

    const Date today(7, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    // Values from the definition, integrated in mpmath at 40 digits by conditioning on the spot at the cover date: the
    // no-hit density on [0, t1] times the vanilla from there for Start, and the density of the spot times a
    // single-barrier knock-out on [t1, T] for EndB1 and EndB2. With Drezner's six-decimal bivariate normal, the
    // engine missed them by 1e-5 to 1.2e-4.
    const struct
    {
        Option::Type type;
        Barrier::Type barrierType;
        PartialBarrier::Range range;
        Real strike, barrier;
        Rate r, q;
        Volatility vol;
        Integer coverDays, days;
        Real value;
    } cases[] = {
        {Option::Call, Barrier::UpIn, PartialBarrier::Start, 110, 110, 0.03, 0.03, 0.10, 46, 183, 0.01885093984689},
        {Option::Call, Barrier::UpOut, PartialBarrier::Start, 110, 120, 0.05, 0.01, 0.25, 182, 365, 2.219124627834},
        {Option::Put, Barrier::DownOut, PartialBarrier::Start, 110, 95, 0.02, 0.04, 0.10, 91, 365, 6.703830930539},
        {Option::Put, Barrier::DownIn, PartialBarrier::Start, 90, 90, 0.02, 0.04, 0.10, 91, 365, 0.1758179450867},
        {Option::Call, Barrier::UpOut, PartialBarrier::EndB1, 90, 120, 0.05, 0.01, 0.25, 182, 365, 6.274896049660},
        {Option::Put, Barrier::UpOut, PartialBarrier::EndB1, 110, 105, 0.05, 0.01, 0.25, 182, 365, 9.328861863291},
        {Option::Call, Barrier::DownOut, PartialBarrier::EndB2, 90, 95, 0.05, 0.01, 0.25, 182, 365, 13.11315486649},
        {Option::Put, Barrier::UpOut, PartialBarrier::EndB2, 110, 105, 0.05, 0.01, 0.25, 182, 365, 9.322155342781}};

    for (const auto& c : cases)
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, c.q, dc)),
            Handle<YieldTermStructure>(flatRate(today, c.r, dc)),
            Handle<BlackVolTermStructure>(flatVol(today, c.vol, dc)));
        PartialTimeBarrierOption option(c.barrierType, c.range, c.barrier, 0.0, today + c.coverDays,
                                        ext::make_shared<PlainVanillaPayoff>(c.type, c.strike),
                                        ext::make_shared<EuropeanExercise>(today + c.days));
        option.setPricingEngine(ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process));

        BOOST_TEST_CONTEXT(c.type << " " << c.barrierType << " at " << c.barrier << ", range " << Integer(c.range)
                                  << ", strike " << c.strike << ", r " << c.r << ", q " << c.q << ", vol " << c.vol)
        {
            BOOST_CHECK_SMALL(option.NPV() - c.value, 1.0e-10);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticEngineAtZeroVolatility)
{
    BOOST_TEST_MESSAGE("Testing partial-time barrier options at zero volatility...");

    const Date today(7, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    // The underlying follows its forward, S exp((r - q) t): from a spot of 100, 102.01 at the cover date and 104.08 at
    // expiry where r is 5% and q 1%, and 98.03 and 96.08 the other way round. A knock-out that isn't hit, or a knock-in
    // that is, pays the discounted payoff at the forward.
    const struct
    {
        Option::Type type;
        Barrier::Type barrierType;
        PartialBarrier::Range range;
        Real spot, strike, barrier;
        Rate r, q;
        Real value;
    } cases[] = {
        {Option::Call, Barrier::UpOut, PartialBarrier::Start, 100, 95, 103, 0.05, 0.01, 8.638188047348976},   // not hit
        {Option::Call, Barrier::UpOut, PartialBarrier::Start, 100, 95, 101, 0.05, 0.01, 0.0},                 // hit
        {Option::Call, Barrier::UpIn, PartialBarrier::Start, 100, 95, 101, 0.05, 0.01, 8.638188047348976},    // hit
        {Option::Call, Barrier::UpIn, PartialBarrier::Start, 100, 95, 103, 0.05, 0.01, 0.0},                  // not hit
        {Option::Put, Barrier::DownOut, PartialBarrier::Start, 100, 105, 99, 0.05, 0.01, 0.8741061976581647}, // not hit
        {Option::Put, Barrier::DownOut, PartialBarrier::Start, 100, 105, 99, 0.01, 0.05, 0.0},                // hit
        {Option::Put, Barrier::DownIn, PartialBarrier::Start, 100, 105, 99, 0.01, 0.05, 8.83229009359125},    // hit
        {Option::Call, Barrier::DownOut, PartialBarrier::EndB1, 100, 95, 105, 0.05, 0.01, 8.638188047348976}, // below
        {Option::Call, Barrier::UpOut, PartialBarrier::EndB1, 100, 95, 103, 0.05, 0.01, 0.0},                 // crosses
        {Option::Put, Barrier::DownOut, PartialBarrier::EndB1, 100, 105, 97, 0.01, 0.05, 0.0},                // crosses
        {Option::Call, Barrier::DownOut, PartialBarrier::EndB2, 100, 95, 105, 0.05, 0.01, 0.0},               // below
        {Option::Call, Barrier::DownOut, PartialBarrier::EndB2, 100, 95, 101, 0.05, 0.01, 8.638188047348976}, // not hit
        {Option::Put, Barrier::UpOut, PartialBarrier::EndB2, 100, 110, 105, 0.05, 0.01, 5.630253320161735},   // not hit
        {Option::Put, Barrier::UpOut, PartialBarrier::EndB2, 100, 110, 103, 0.05, 0.01, 0.0},                 // hit
        // A spot on the barrier hits it. A put's barrier is reflected in the spot, and must stay on it there, though
        // 101.3 * 101.3 / 101.3 and 7.7 * 7.7 / 7.7 aren't 101.3 and 7.7 in floating point.
        {Option::Call, Barrier::DownOut, PartialBarrier::Start, 100, 95, 100, 0.05, 0.01, 0.0},
        {Option::Put, Barrier::UpOut, PartialBarrier::Start, 101.3, 105, 101.3, 0.01, 0.05, 0.0},
        {Option::Put, Barrier::UpIn, PartialBarrier::Start, 101.3, 105, 101.3, 0.01, 0.05, 7.5956918417403285},
        {Option::Put, Barrier::DownOut, PartialBarrier::Start, 7.7, 9, 7.7, 0.05, 0.01, 0.0},
        {Option::Put, Barrier::DownIn, PartialBarrier::Start, 7.7, 9, 7.7, 0.05, 0.01, 0.9376811006378315}};

    for (const auto& c : cases)
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(c.spot)), Handle<YieldTermStructure>(flatRate(today, c.q, dc)),
            Handle<YieldTermStructure>(flatRate(today, c.r, dc)),
            Handle<BlackVolTermStructure>(flatVol(today, 0.0, dc)));
        PartialTimeBarrierOption option(c.barrierType, c.range, c.barrier, 0.0, today + 182,
                                        ext::make_shared<PlainVanillaPayoff>(c.type, c.strike),
                                        ext::make_shared<EuropeanExercise>(today + 365));
        option.setPricingEngine(ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process));

        BOOST_TEST_CONTEXT(c.type << " " << c.barrierType << " at " << c.barrier << ", range " << Integer(c.range)
                                  << ", spot " << c.spot << ", strike " << c.strike << ", r " << c.r << ", q " << c.q)
        {
            BOOST_CHECK_SMALL(option.NPV() - c.value, 1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticEngineAtLowVolatility)
{
    BOOST_TEST_MESSAGE("Testing partial-time barrier options at low volatility...");

    const Date today(7, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    // Values from the definition, as in testAnalyticEngineAgainstDefinition, with the differences of normal
    // distributions taken from their tails. The image terms multiply powers of H / S, whose exponents grow as
    // 1 / sigma^2, by bivariate normals. The first seven cases were NaN, where the power overflowed and the bivariate
    // normal underflowed, and the last four were off by 2e-11 to 1e-10, where the power multiplied the bivariate
    // normal's absolute error.
    const struct
    {
        Option::Type type;
        Barrier::Type barrierType;
        PartialBarrier::Range range;
        Real strike, barrier;
        Rate r, q;
        Volatility vol;
        Integer coverDays;
        Real value;
    } cases[] = {
        // #136's: the forward stays below the barrier, so the option is worth the vanilla
        {Option::Call, Barrier::UpOut, PartialBarrier::Start, 100, 120, 0.05, 0.0, 0.005, 182, 4.8770575499285994},
        {Option::Call, Barrier::UpOut, PartialBarrier::EndB1, 100, 120, 0.05, 0.0, 0.005, 182, 4.8770575499285994},
        {Option::Call, Barrier::DownOut, PartialBarrier::Start, 90, 80, 0.01, 0.05, 0.005, 182, 6.0184574126462758},
        {Option::Put, Barrier::DownOut, PartialBarrier::EndB1, 110, 80, 0.01, 0.05, 0.003, 182, 13.782539262337085},
        {Option::Put, Barrier::DownOut, PartialBarrier::EndB2, 110, 80, 0.01, 0.05, 0.005, 182, 13.782539262337085},
        {Option::Call, Barrier::UpIn, PartialBarrier::Start, 90, 120, 0.05, 0.01, 0.005, 182, 0.0},
        {Option::Put, Barrier::DownIn, PartialBarrier::Start, 110, 80, 0.01, 0.05, 0.003, 182, 0.0},
        // the forward ends just below the barrier, so this one is worth well under the vanilla's 13.394
        {Option::Call, Barrier::UpOut, PartialBarrier::EndB1, 90, 105, 0.05, 0.01, 0.005, 1, 12.760001615804285},
        {Option::Put, Barrier::DownOut, PartialBarrier::EndB1, 110, 95, 0.01, 0.05, 0.02, 1, 8.1081720009354941},
        {Option::Call, Barrier::DownOut, PartialBarrier::EndB1, 90, 95, 0.01, 0.05, 0.02, 182, 4.5563978823115077},
        {Option::Put, Barrier::UpOut, PartialBarrier::EndB2, 110, 105, 0.05, 0.01, 0.02, 1, 4.1070509318425685},
        {Option::Call, Barrier::UpOut, PartialBarrier::Start, 110, 105, 0.05, 0.01, 0.02, 182, 0.00048555527733394633}};

    for (const auto& c : cases)
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, c.q, dc)),
            Handle<YieldTermStructure>(flatRate(today, c.r, dc)),
            Handle<BlackVolTermStructure>(flatVol(today, c.vol, dc)));
        PartialTimeBarrierOption option(c.barrierType, c.range, c.barrier, 0.0, today + c.coverDays,
                                        ext::make_shared<PlainVanillaPayoff>(c.type, c.strike),
                                        ext::make_shared<EuropeanExercise>(today + 365));
        option.setPricingEngine(ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process));

        BOOST_TEST_CONTEXT(c.type << " " << c.barrierType << " at " << c.barrier << ", range " << Integer(c.range)
                                  << ", strike " << c.strike << ", r " << c.r << ", q " << c.q << ", vol " << c.vol
                                  << ", cover in " << c.coverDays << " days")
        {
            BOOST_CHECK_SMALL(option.NPV() - c.value, 1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testPutWithStrikeOnBarrier)
{
    BOOST_TEST_MESSAGE("Testing partial-time puts with the strike on the barrier...");

    const Date today(7, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    // A put is priced as a call, with its strike and barrier reflected in the spot. EndB2 implements only call strikes
    // below the barrier, so a put with its strike on the barrier is a case it doesn't implement, whatever the spot.
    // Reflected by different expressions, a strike and barrier of 60 at a spot of 50 came apart, and the puts priced.
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(50.0)), Handle<YieldTermStructure>(flatRate(today, 0.01, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    for (Barrier::Type barrierType : {Barrier::DownOut, Barrier::UpOut})
    {
        PartialTimeBarrierOption option(barrierType, PartialBarrier::EndB2, 60.0, 0.0, today + 182,
                                        ext::make_shared<PlainVanillaPayoff>(Option::Put, 60.0),
                                        ext::make_shared<EuropeanExercise>(today + 365));
        option.setPricingEngine(ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process));
        BOOST_TEST_CONTEXT(barrierType)
        {
            BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("not implemented for OutEnd B2 type"));
        }
    }
}

BOOST_AUTO_TEST_CASE(testSpotPastBarrier)
{
    BOOST_TEST_MESSAGE("Testing partial-time barrier options with the spot past the barrier...");

    const Date today(7, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    const auto vol = ext::make_shared<SimpleQuote>(0.20);
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.01, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
    const auto engine = ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process);
    auto price =
        [&](Option::Type type, Barrier::Type barrierType, PartialBarrier::Range range, Real strike, Real barrier)
    {
        PartialTimeBarrierOption option(barrierType, range, barrier, 0.0, today + 182,
                                        ext::make_shared<PlainVanillaPayoff>(type, strike),
                                        ext::make_shared<EuropeanExercise>(today + 365));
        option.setPricingEngine(engine);
        return option.NPV();
    };

    // A Start window watches the spot from today, so with the spot past the barrier a knock-out is already dead and a
    // knock-in already in. The engine refuses it at any volatility, as AnalyticBarrierEngine does; at 20% the formulas
    // gave -9.999 for the first case and 22.63 for the second. A spot on the barrier hits it, so a knock-out there is
    // worth 0.
    const struct
    {
        Option::Type type;
        Barrier::Type barrierType;
        Real strike, barrier;
    } startCases[] = {{Option::Call, Barrier::DownOut, 95, 105}, {Option::Call, Barrier::DownIn, 95, 105},
                      {Option::Call, Barrier::UpOut, 95, 95},    {Option::Call, Barrier::UpIn, 95, 95},
                      {Option::Put, Barrier::DownOut, 105, 105}, {Option::Put, Barrier::UpOut, 105, 95}};
    for (Volatility v : {0.20, 0.0})
    {
        vol->setValue(v);
        for (const auto& c : startCases)
        {
            BOOST_TEST_CONTEXT(c.type << " " << c.barrierType << " at " << c.barrier << ", strike " << c.strike
                                      << ", volatility " << v)
            {
                BOOST_CHECK_EXCEPTION(price(c.type, c.barrierType, PartialBarrier::Start, c.strike, c.barrier), Error,
                                      ExpectedErrorMessage("barrier touched"));
                if (c.barrierType == Barrier::DownOut || c.barrierType == Barrier::UpOut)
                    BOOST_CHECK_SMALL(price(c.type, c.barrierType, PartialBarrier::Start, c.strike, 100.0), 1.0e-12);
            }
        }
    }

    // The End windows start watching at the cover date, so today's spot can be on either side of the barrier. Values
    // from the definition, as in testAnalyticEngineAgainstDefinition. The two EndB2 options have today's spot where,
    // from the cover date, it would knock them out.
    vol->setValue(0.20);
    const struct
    {
        Option::Type type;
        Barrier::Type barrierType;
        PartialBarrier::Range range;
        Real strike, barrier, value;
    } endCases[] = {{Option::Call, Barrier::DownOut, PartialBarrier::EndB1, 95, 105, 6.715029217737929},
                    {Option::Call, Barrier::UpOut, PartialBarrier::EndB1, 95, 95, 10.32745322844149},
                    {Option::Put, Barrier::DownOut, PartialBarrier::EndB1, 105, 105, 6.396213073906356},
                    {Option::Put, Barrier::UpOut, PartialBarrier::EndB1, 105, 95, 3.780991933731649},
                    {Option::Call, Barrier::DownOut, PartialBarrier::EndB2, 95, 105, 6.563376024817099},
                    {Option::Put, Barrier::UpOut, PartialBarrier::EndB2, 105, 95, 3.620020939775625}};
    for (const auto& c : endCases)
    {
        BOOST_TEST_CONTEXT(c.type << " " << c.barrierType << " at " << c.barrier << ", range " << Integer(c.range)
                                  << ", strike " << c.strike)
        {
            BOOST_CHECK_SMALL(price(c.type, c.barrierType, c.range, c.strike, c.barrier) - c.value, 1.0e-10);
        }
    }
}

BOOST_AUTO_TEST_CASE(testCoverDateInThePast)
{
    BOOST_TEST_MESSAGE("Testing that partial-time barrier options refuse a cover date in the past...");

    const Date today(7, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    // Part of the window would be in the past, where the engine can't know the path. At 20% volatility the engine threw
    // on the volatility's negative time; at zero volatility it priced the options from the forward, read backwards.
    const auto vol = ext::make_shared<SimpleQuote>(0.20);
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.01, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
    for (Volatility v : {0.20, 0.0})
    {
        vol->setValue(v);
        for (PartialBarrier::Range range : {PartialBarrier::Start, PartialBarrier::EndB1, PartialBarrier::EndB2})
        {
            PartialTimeBarrierOption option(Barrier::DownOut, range, 95.0, 0.0, today - 30,
                                            ext::make_shared<PlainVanillaPayoff>(Option::Call, 90.0),
                                            ext::make_shared<EuropeanExercise>(today + 365));
            option.setPricingEngine(ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process));
            BOOST_TEST_CONTEXT("range " << Integer(range) << ", volatility " << v)
            {
                BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("cover event date has passed"));
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticEngineWithCoverDateToday)
{
    BOOST_TEST_MESSAGE("Testing partial-time barrier options with the cover date today...");

    const Date today(7, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.01, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto engine = ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process);
    auto price =
        [&](Option::Type type, Barrier::Type barrierType, PartialBarrier::Range range, Real strike, Real barrier)
    {
        PartialTimeBarrierOption option(barrierType, range, barrier, 0.0, today,
                                        ext::make_shared<PlainVanillaPayoff>(type, strike),
                                        ext::make_shared<EuropeanExercise>(today + 365));
        option.setPricingEngine(engine);
        return option.NPV();
    };

    // With the cover date today, a Start window watches only today's spot: a knock-out is the vanilla and a knock-in
    // nothing, unless the spot is on the barrier, which hits it. The End windows watch all of [0, T], so they are
    // single-barrier knock-outs, EndB1 of the type today's spot gives it and EndB2 of its own, and a spot on the
    // barrier hits them too. Values from AnalyticEuropeanEngine and AnalyticBarrierEngine; the engine returned NaN for
    // them all.
    const struct
    {
        Option::Type type;
        Barrier::Type barrierType;
        PartialBarrier::Range range;
        Real strike, barrier, value;
    } cases[] = {{Option::Call, Barrier::DownOut, PartialBarrier::Start, 90, 80, 15.90062408568442},
                 {Option::Call, Barrier::DownIn, PartialBarrier::Start, 90, 80, 0.0},
                 {Option::Call, Barrier::UpOut, PartialBarrier::Start, 110, 120, 5.6024865456755082},
                 {Option::Call, Barrier::DownOut, PartialBarrier::Start, 90, 100, 0.0},
                 {Option::Call, Barrier::DownIn, PartialBarrier::Start, 90, 100, 15.90062408568442},
                 {Option::Call, Barrier::DownOut, PartialBarrier::EndB1, 90, 80, 15.560130539087725},
                 {Option::Call, Barrier::UpOut, PartialBarrier::EndB1, 90, 120, 3.6440509417988145},
                 {Option::Call, Barrier::DownOut, PartialBarrier::EndB1, 90, 100, 0.0},
                 {Option::Call, Barrier::UpOut, PartialBarrier::EndB2, 90, 120, 3.6440509417988145},
                 {Option::Call, Barrier::DownOut, PartialBarrier::EndB2, 90, 100, 0.0},
                 {Option::Put, Barrier::DownOut, PartialBarrier::Start, 110, 80, 11.232739865837233},
                 {Option::Put, Barrier::UpIn, PartialBarrier::Start, 110, 120, 0.0},
                 {Option::Put, Barrier::UpIn, PartialBarrier::Start, 110, 100, 11.232739865837233},
                 {Option::Put, Barrier::UpOut, PartialBarrier::EndB1, 110, 120, 10.463827574754459},
                 {Option::Put, Barrier::DownOut, PartialBarrier::EndB2, 110, 80, 4.7930889025533263},
                 {Option::Put, Barrier::UpOut, PartialBarrier::EndB2, 110, 100, 0.0}};
    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.type << " " << c.barrierType << " at " << c.barrier << ", range " << Integer(c.range)
                                  << ", strike " << c.strike)
        {
            BOOST_CHECK_SMALL(price(c.type, c.barrierType, c.range, c.strike, c.barrier) - c.value, 1.0e-12);
        }
    }

    // An EndB2 window that starts today with the spot past the barrier has been knocked out already. It is refused, as
    // a Start window is and as AnalyticBarrierEngine refuses a single-barrier option.
    BOOST_CHECK_EXCEPTION(price(Option::Call, Barrier::DownOut, PartialBarrier::EndB2, 90, 120), Error,
                          ExpectedErrorMessage("barrier touched"));
    BOOST_CHECK_EXCEPTION(price(Option::Put, Barrier::UpOut, PartialBarrier::EndB2, 110, 80), Error,
                          ExpectedErrorMessage("barrier touched"));
}

namespace
{
    // The contracts priced on each market below: every formula, both strikes against the barrier for EndB1, and the
    // puts, which the engine prices as calls on the exchanged curves.
    struct PartialTimeBarrierContract
    {
        Option::Type type;
        Barrier::Type barrierType;
        PartialBarrier::Range range;
        Real strike, barrier;
    };

    const PartialTimeBarrierContract partialTimeBarrierContracts[] = {
        {Option::Call, Barrier::DownOut, PartialBarrier::Start, 100, 90},
        {Option::Call, Barrier::UpOut, PartialBarrier::Start, 100, 110},
        {Option::Put, Barrier::DownOut, PartialBarrier::Start, 100, 90},
        {Option::Put, Barrier::UpOut, PartialBarrier::Start, 100, 110},
        {Option::Call, Barrier::DownIn, PartialBarrier::Start, 100, 90},
        {Option::Put, Barrier::UpIn, PartialBarrier::Start, 100, 110},
        {Option::Call, Barrier::UpOut, PartialBarrier::EndB1, 100, 110},
        {Option::Call, Barrier::DownOut, PartialBarrier::EndB1, 100, 90},
        {Option::Put, Barrier::DownOut, PartialBarrier::EndB1, 100, 90},
        {Option::Put, Barrier::UpOut, PartialBarrier::EndB1, 100, 110},
        {Option::Call, Barrier::DownOut, PartialBarrier::EndB2, 85, 90},
        {Option::Call, Barrier::UpOut, PartialBarrier::EndB2, 100, 110},
        {Option::Put, Barrier::DownOut, PartialBarrier::EndB2, 100, 90},
        {Option::Put, Barrier::UpOut, PartialBarrier::EndB2, 120, 110}};
}

BOOST_AUTO_TEST_CASE(testAnalyticEngineOnTermStructures)
{
    BOOST_TEST_MESSAGE("Testing partial-time barrier options on curves and volatilities that aren't flat...");

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date cover = today + 182, exercise = today + 365;

    // Each market's forward rates and forward variance are flat from today to the cover date and from there to the
    // exercise, but not over both: the volatility rises or falls at the cover date, the risk-free or the dividend rate
    // rises there, or all of them move. The drift per unit of variance is then constant over each span, where the
    // formulas are exact. Values from the definition, integrated in mpmath at 40 digits by conditioning on the spot at
    // the cover date, as in testAnalyticEngineAgainstDefinition, with each span's own drift and variance. The engine
    // took flat rates and a flat volatility to the exercise, and missed them by up to 1.7.
    const struct
    {
        Rate r1, r2, q1, q2;
        Volatility vol1, vol2; // the Black volatilities to the cover date and to the exercise
    } markets[] = {{0.05, 0.05, 0.02, 0.02, 0.15, 0.25},
                   {0.05, 0.05, 0.02, 0.02, 0.22, 0.18},
                   {0.01, 0.09, 0.02, 0.02, 0.20, 0.20},
                   {0.03, 0.03, 0.00, 0.10, 0.20, 0.20},
                   {0.08, 0.02, 0.10, 0.00, 0.15, 0.25}};
    const Real values[][14] = {{9.552372192171, 4.479149753051, 4.435543565109, 6.321459776649, 1.571389735887,
                                1.905377270805, 1.950551936728, 8.996476879203, 0.9259713656828, 5.911854049272,
                                14.15067673296, 0.06582001130122, 0.1034219029819, 11.94606834062},
                               {7.227822576529, 0.8414130612875, 0.6771581026264, 4.545307812120, 1.241740619936,
                                1.027330503741, 5.225418256979, 8.364741068370, 3.144026658529, 5.486171584474,
                                16.61644060298, 0.3005100956756, 0.3226203211272, 15.39932452050},
                               {7.437823602387, 2.060430625950, 1.232513031495, 5.153694726577, 1.794602813405,
                                1.171382947743, 3.566896399360, 8.513934514330, 2.513929132632, 5.917936900109,
                                15.21552184528, 0.1926771027507, 0.1807585947400, 14.70313531895},
                               {5.781219155194, 1.023146421266, 2.393019448405, 6.513457336144, 0.9431854502918,
                                2.145587821721, 2.966170928240, 6.402999855444, 2.993815732745, 7.781440407975,
                                12.62905100812, 0.1267141607913, 0.2691696931437, 17.41982472793},
                               {7.701640051854, 4.540087354729, 4.360382438136, 7.753692192011, 1.764496209935,
                                1.707231282520, 1.258863102029, 7.177207470570, 1.397187211450, 7.319928511165,
                                11.45088270809, 0.07459324160109, 0.09084958314958, 14.58040071509}};

    // forward rates of f1 to the cover date and f2 from there
    auto curve = [&](Rate f1, Rate f2)
    {
        return Handle<YieldTermStructure>(ext::make_shared<ForwardCurve>(std::vector<Date>{today, cover, exercise},
                                                                         std::vector<Rate>{f1, f1, f2}, dc));
    };
    for (Size i = 0; i < std::size(markets); ++i)
    {
        const auto& m = markets[i];
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), curve(m.q1, m.q2), curve(m.r1, m.r2),
            Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceCurve>(
                today, std::vector<Date>{cover, exercise}, std::vector<Volatility>{m.vol1, m.vol2}, dc)));
        const auto engine = ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process);
        for (Size j = 0; j < std::size(partialTimeBarrierContracts); ++j)
        {
            const auto& c = partialTimeBarrierContracts[j];
            PartialTimeBarrierOption option(c.barrierType, c.range, c.barrier, 0.0, cover,
                                            ext::make_shared<PlainVanillaPayoff>(c.type, c.strike),
                                            ext::make_shared<EuropeanExercise>(exercise));
            option.setPricingEngine(engine);
            BOOST_TEST_CONTEXT("market " << i << ": " << c.type << " " << c.barrierType << " at " << c.barrier
                                         << ", range " << Integer(c.range) << ", strike " << c.strike)
            {
                BOOST_CHECK_SMALL(option.NPV() - values[i][j], 1.0e-10);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticEngineOnASmile)
{
    BOOST_TEST_MESSAGE("Testing partial-time barrier options on a volatility smile...");

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date cover = today + 182, exercise = today + 365;

    // A volatility surface whose variances at the two dates, at each option's own strike, are the ones the definition
    // takes, as in testAnalyticEngineOnTermStructures. A put is priced as a call struck at S^2 / K, but on its own
    // strike's variances: the last three rows' strikes are away from the spot, where S^2 / K's volatilities differ.
    // The engine read the volatility to the exercise, the put's at S^2 / K, and missed them by up to 0.98.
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
            today, NullCalendar(), std::vector<Date>{cover, exercise}, strikes, volMatrix, dc)));
    const auto engine = ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process);

    const Real values[] = {8.353055985982, 2.653583219282,  2.532360086634,  5.419503573136, 1.632356400870,
                           1.668983933112, 3.052899182672,  8.860855987294,  1.643834517350, 5.910929686992,
                           15.86041121882, 0.1092568155727, 0.1542869156591, 13.99495304548};
    std::vector<std::pair<PartialTimeBarrierContract, Real>> cases;
    for (Size j = 0; j < std::size(partialTimeBarrierContracts); ++j)
        cases.emplace_back(partialTimeBarrierContracts[j], values[j]);
    cases.emplace_back(PartialTimeBarrierContract{Option::Put, Barrier::UpOut, PartialBarrier::Start, 90, 110},
                       3.174501700239);
    cases.emplace_back(PartialTimeBarrierContract{Option::Put, Barrier::UpOut, PartialBarrier::EndB1, 105, 110},
                       7.762453682897);

    for (const auto& [c, value] : cases)
    {
        PartialTimeBarrierOption option(c.barrierType, c.range, c.barrier, 0.0, cover,
                                        ext::make_shared<PlainVanillaPayoff>(c.type, c.strike),
                                        ext::make_shared<EuropeanExercise>(exercise));
        option.setPricingEngine(engine);
        BOOST_TEST_CONTEXT(c.type << " " << c.barrierType << " at " << c.barrier << ", range " << Integer(c.range)
                                  << ", strike " << c.strike)
        {
            BOOST_CHECK_SMALL(option.NPV() - value, 1.0e-10);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticEngineWithLittleOrNoVarianceOverASpan)
{
    BOOST_TEST_MESSAGE("Testing partial-time barrier options with little or no variance over one of their spans...");

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date cover = today + 182, exercise = today + 365;
    const Time t1 = dc.yearFraction(today, cover), t2 = dc.yearFraction(today, exercise);

    // the variances v1 to the cover date and v2 to the exercise, on flat rates of 5% and dividends of 1%
    auto price = [&](const PartialTimeBarrierContract& c, Real v1, Real v2, Rate r = 0.05, Rate q = 0.01)
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, q, dc)),
            Handle<YieldTermStructure>(flatRate(today, r, dc)),
            Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceCurve>(
                today, std::vector<Date>{cover, exercise},
                std::vector<Volatility>{std::sqrt(v1 / t1), std::sqrt(v2 / t2)}, dc, false)));
        PartialTimeBarrierOption option(c.barrierType, c.range, c.barrier, 0.0, cover,
                                        ext::make_shared<PlainVanillaPayoff>(c.type, c.strike),
                                        ext::make_shared<EuropeanExercise>(exercise));
        option.setPricingEngine(ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process));
        return option.NPV();
    };
    const PartialTimeBarrierContract contracts[] = {{Option::Call, Barrier::UpOut, PartialBarrier::Start, 100, 101},
                                                    {Option::Call, Barrier::UpOut, PartialBarrier::Start, 100, 103},
                                                    {Option::Call, Barrier::UpIn, PartialBarrier::Start, 100, 101},
                                                    {Option::Put, Barrier::DownOut, PartialBarrier::Start, 100, 99},
                                                    {Option::Call, Barrier::UpOut, PartialBarrier::EndB1, 100, 110},
                                                    {Option::Call, Barrier::DownOut, PartialBarrier::EndB1, 95, 101},
                                                    {Option::Put, Barrier::DownOut, PartialBarrier::EndB1, 100, 90},
                                                    {Option::Call, Barrier::DownOut, PartialBarrier::EndB2, 95, 101},
                                                    {Option::Call, Barrier::DownOut, PartialBarrier::EndB2, 85, 90},
                                                    {Option::Put, Barrier::UpOut, PartialBarrier::EndB2, 120, 110},
                                                    {Option::Call, Barrier::UpOut, PartialBarrier::EndB2, 100, 101}};

    // Values from the definition, integrated in mpmath at 40 digits. With no variance to the cover date the spot there
    // is its forward, 102.01: a Start window is hit or not by the forward's path, and an End window is a single-barrier
    // knock-out from the forward over the window, EndB2 only from the barrier's far side.
    const Real withoutToTheCover[] = {0.0,
                                      9.826297782739,
                                      9.826297782739,
                                      5.944256857894,
                                      0.09535154930088,
                                      1.363074698937,
                                      0.1789244114428,
                                      1.363074698937,
                                      15.05741069893,
                                      9.537446487798,
                                      0.0};
    // With none over the window the spot follows its forward there, up 2.0%: an End window is passed where no barrier
    // lies between the spot at the cover date and its forward at the exercise, from the barrier's far side for EndB2.
    const Real withoutOverTheWindow[] = {0.001199056537619, 0.01577081963403, 7.621337988564,  0.0,
                                         7.104135574421,    10.34607797285,   3.410855251974,  9.879189288077,
                                         18.15454664636,    15.43007634755,   0.01316278620420};
    for (Size i = 0; i < std::size(contracts); ++i)
    {
        const auto& c = contracts[i];
        BOOST_TEST_CONTEXT(c.type << " " << c.barrierType << " at " << c.barrier << ", range " << Integer(c.range)
                                  << ", strike " << c.strike)
        {
            BOOST_CHECK_SMALL(price(c, 0.0, 0.04 * t2) - withoutToTheCover[i], 1.0e-10);
            BOOST_CHECK_SMALL(price(c, 0.04 * t1, 0.04 * t1) - withoutOverTheWindow[i], 1.0e-10);
            // A variance to the exercise 2e-14 below the one to the cover date, as rounding can leave it, is none
            // over the window.
            BOOST_CHECK_SMALL(price(c, 0.04 * t1, 0.04 * t1 * (1.0 - 2.0e-14)) - withoutOverTheWindow[i], 1.0e-10);
        }
    }
    // A variance that falls further is refused.
    BOOST_CHECK_EXCEPTION(price(contracts[4], 0.04 * t1, 0.03 * t1), Error,
                          ExpectedErrorMessage("is below the one to the cover date"));

    // With no variance to the cover date and no carry, the forward there is the spot: an End window whose barrier is at
    // the spot is hit at the cover date.
    const PartialTimeBarrierContract atTheBarrier[] = {{Option::Call, Barrier::DownOut, PartialBarrier::EndB1, 95, 100},
                                                       {Option::Call, Barrier::DownOut, PartialBarrier::EndB2, 95, 100},
                                                       {Option::Put, Barrier::UpOut, PartialBarrier::EndB1, 105, 100}};
    for (const auto& c : atTheBarrier)
    {
        BOOST_TEST_CONTEXT(c.type << " " << c.barrierType << " at " << c.barrier << ", range " << Integer(c.range))
        {
            BOOST_CHECK_SMALL(price(c, 0.0, 0.04 * t2, 0.03, 0.03), 1.0e-12);
        }
    }

    // A little variance dv over an end window. With a carry over the window, the reflected terms are powers times
    // bivariate normals whose logarithms grow as 1 / dv^2 and cancel. At 5% and 1% they hold at dv = 1e-9, 2.0e-8 off,
    // where taking the window without its variance would be 1.3e-6 off; at 5e-11 and 1e-11 they would lose their
    // digits, 4.3e-6 and 8e15 off, and the window is taken without its variance, 6.6e-8 and 1.3e-8 off. With no carry,
    // at 3% and 3%, the drift per unit of variance is -1/2 however small dv is, and the terms hold: 2.1e-10 off at
    // 1e-13, where the window without its variance would be 1.1e-5 off. Values from the definition, integrated in
    // mpmath at 50 digits.
    const PartialTimeBarrierContract endContracts[] = {
        {Option::Call, Barrier::UpOut, PartialBarrier::EndB1, 100, 110},
        {Option::Call, Barrier::DownOut, PartialBarrier::EndB1, 100, 90},
        {Option::Put, Barrier::DownOut, PartialBarrier::EndB1, 100, 90},
        {Option::Put, Barrier::UpOut, PartialBarrier::EndB1, 100, 110},
        {Option::Call, Barrier::DownOut, PartialBarrier::EndB2, 85, 90},
        {Option::Call, Barrier::UpOut, PartialBarrier::EndB2, 100, 110},
        {Option::Put, Barrier::DownOut, PartialBarrier::EndB2, 100, 90},
        {Option::Put, Barrier::UpOut, PartialBarrier::EndB2, 120, 110},
        {Option::Call, Barrier::DownOut, PartialBarrier::EndB1, 95, 101},
        {Option::Call, Barrier::DownOut, PartialBarrier::EndB2, 95, 101}};
    const struct
    {
        Real dv;
        Rate r, q;
        Real values[10];
    } littleVariance[] = {{1.0e-9,
                           0.05,
                           0.01,
                           {7.104134260961, 7.622537176451, 3.410854710197, 3.740496251606, 18.15454631887,
                            1.210039859981, 0.7819384710934, 15.43007585087, 10.34607702573, 9.879188749054}},
                          {5.0e-11,
                           0.05,
                           0.01,
                           {7.104135508748, 7.622537051669, 3.410855224885, 3.740496126824, 18.15454662999,
                            1.210040459385, 0.7819387191481, 15.43007632271, 10.34607792550, 9.879189261125}},
                          {1.0e-11,
                           0.05,
                           0.01,
                           {7.104135561286, 7.622537046415, 3.410855246556, 3.740496121570, 18.15454664309,
                            1.210040484623, 0.7819387295926, 15.43007634258, 10.34607796338, 9.879189282686}},
                          {1.0e-13,
                           0.03,
                           0.03,
                           {5.463096290723, 5.463106768119, 5.463095755995, 5.463106768119, 15.05974573549,
                            1.110946238261, 1.325168041192, 19.33602882360, 8.099466286943, 7.603522143823}}};
    for (const auto& l : littleVariance)
    {
        for (Size i = 0; i < std::size(endContracts); ++i)
        {
            const auto& c = endContracts[i];
            BOOST_TEST_CONTEXT(c.type << " " << c.barrierType << " at " << c.barrier << ", range " << Integer(c.range)
                                      << ", strike " << c.strike << ", dv " << l.dv << ", r " << l.r << ", q " << l.q)
            {
                BOOST_CHECK_SMALL(price(c, 0.04 * t1, 0.04 * t1 + l.dv, l.r, l.q) - l.values[i], 1.0e-7);
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
