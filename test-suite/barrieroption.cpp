/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003 Neil Firth
 Copyright (C) 2003, 2004, 2005, 2007, 2008 StatPro Italia srl
 Copyright (C) 2004 Ferdinando Ametrano
 Copyright (C) 2013 Yue Tian
 Copyright (C) 2014 Thema Consulting SA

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
#include <ql/experimental/barrieroption/perturbativebarrieroptionengine.hpp>
#include <ql/experimental/barrieroption/vannavolgabarrierengine.hpp>
#include <ql/experimental/barrieroption/vannavolgainterpolation.hpp>
#include <ql/experimental/lattices/extendedbinomialtree.hpp>
#include <ql/instruments/barrieroption.hpp>
#include <ql/instruments/europeanoption.hpp>
#include <ql/math/interpolations/bicubicsplineinterpolation.hpp>
#include <ql/models/equity/hestonmodel.hpp>
#include <ql/pricingengines/barrier/analyticbarrierengine.hpp>
#include <ql/pricingengines/barrier/analyticbinarybarrierengine.hpp>
#include <ql/pricingengines/barrier/binomialbarrierengine.hpp>
#include <ql/pricingengines/barrier/fdblackscholesbarrierengine.hpp>
#include <ql/pricingengines/barrier/fdhestonbarrierengine.hpp>
#include <ql/pricingengines/barrier/mcbarrierengine.hpp>
#include <ql/pricingengines/blackdeltacalculator.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/vanilla/analyticdigitalamericanengine.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/binomialengine.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancecurve.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancesurface.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/termstructures/yield/forwardcurve.hpp>
#include <ql/termstructures/yield/zerocurve.hpp>
#include <ql/time/calendars/nullcalendar.hpp>
#include <ql/time/calendars/target.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/time/daycounters/business252.hpp>
#include <ql/timegrid.hpp>
#include <ql/utilities/dataformatters.hpp>
#include <functional>
#include <thread>
#include <type_traits>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(BarrierOptionTests)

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

#undef REPORT_FX_FAILURE
#define REPORT_FX_FAILURE(greekName, barrierType, barrier, rebate, payoff, exercise, s, q, r, today, vol25Put, atmVol, \
                          vol25Call, v, expected, calculated, error, tolerance)                                        \
    BOOST_ERROR("\n"                                                                                                   \
                << barrierTypeToString(barrierType) << " " << exerciseTypeToString(exercise) << " "                    \
                << payoff->optionType() << " FX option with " << payoffTypeToString(payoff) << " payoff:\n"            \
                << "    underlying value: " << s << "\n"                                                               \
                << "    strike:           " << payoff->strike() << "\n"                                                \
                << "    barrier:          " << barrier << "\n"                                                         \
                << "    rebate:           " << rebate << "\n"                                                          \
                << "    dividend yield:   " << io::rate(q) << "\n"                                                     \
                << "    risk-free rate:   " << io::rate(r) << "\n"                                                     \
                << "    reference date:   " << today << "\n"                                                           \
                << "    maturity:         " << exercise->lastDate() << "\n"                                            \
                << "    25PutVol:         " << io::volatility(vol25Put) << "\n"                                        \
                << "    atmVol:           " << io::volatility(atmVol) << "\n"                                          \
                << "    25CallVol:        " << io::volatility(vol25Call) << "\n"                                       \
                << "    volatility:       " << io::volatility(v) << "\n\n"                                             \
                << "    expected   " << greekName << ": " << expected << "\n"                                          \
                << "    calculated " << greekName << ": " << calculated << "\n"                                        \
                << "    error:            " << error << "\n"                                                           \
                << "    tolerance:        " << tolerance);

struct BarrierOptionData
{
    Barrier::Type type;
    Volatility volatility;
    Real strike;
    Real barrier;
    Real callValue;
    Real putValue;
};

struct NewBarrierOptionData
{
    Barrier::Type barrierType;
    Real barrier;
    Real rebate;
    Option::Type type;
    Exercise::Type exType;
    Real strike;
    Real s;       // spot
    Rate q;       // dividend
    Rate r;       // risk-free rate
    Time t;       // time to maturity
    Volatility v; // volatility
    Real result;  // result
    Real tol;     // tolerance
};

struct BarrierFxOptionData
{
    Barrier::Type barrierType;
    Real barrier;
    Real rebate;
    Option::Type type;
    Real strike;
    Real s;               // spot
    Rate q;               // dividend
    Rate r;               // risk-free rate
    Time t;               // time to maturity
    Volatility vol25Put;  // 25 delta put vol
    Volatility volAtm;    // atm vol
    Volatility vol25Call; // 25 delta call vol
    Volatility v;         // volatility at strike
    Real result;          // result
    Real tol;             // tolerance
};

#define QL_ASSERT_EXCEPTION_THROWN(statement) \
    auto exception_thrown = false;            \
    try                                       \
    {                                         \
        statement                             \
    }                                         \
    catch (const std::exception&)             \
    {                                         \
        exception_thrown = true;              \
    }                                         \
    if (!exception_thrown)                    \
    {                                         \
        BOOST_FAIL("exception expected");     \
    }

BOOST_AUTO_TEST_CASE(testParity)
{

    BOOST_TEST_MESSAGE("Testing that knock-in plus knock-out barrier options "
                       "replicate a European option...");

    Date today = Settings::instance().evaluationDate();

    DayCounter dc = Actual360();

    ext::shared_ptr<SimpleQuote> spot = ext::make_shared<SimpleQuote>(100.0);
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, 0.01, dc);
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, 0.20, dc);
    RelinkableHandle<BlackVolTermStructure> volHandle(volTS);

    ext::shared_ptr<BlackScholesProcess> stochProcess =
        ext::make_shared<BlackScholesProcess>(Handle<Quote>(spot), Handle<YieldTermStructure>(rTS), volHandle);

    Date exerciseDate = today + 6 * Months;

    ext::shared_ptr<StrikedTypePayoff> payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0);

    ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(exerciseDate);

    BarrierOption knockIn(Barrier::DownIn, 90.0, 0.0, payoff, exercise);
    BarrierOption knockOut(Barrier::DownOut, 90.0, 0.0, payoff, exercise);
    EuropeanOption european(payoff, exercise);

    ext::shared_ptr<PricingEngine> barrierEngine = ext::make_shared<AnalyticBarrierEngine>(stochProcess);

    ext::shared_ptr<PricingEngine> europeanEngine = ext::make_shared<AnalyticEuropeanEngine>(stochProcess);

    knockIn.setPricingEngine(barrierEngine);
    knockOut.setPricingEngine(barrierEngine);
    european.setPricingEngine(europeanEngine);

    Real replicated = knockIn.NPV() + knockOut.NPV();
    Real expected = european.NPV();
    Real error = std::fabs(replicated - expected);
    if (error > 1e-7)
    {
        BOOST_ERROR("Failed to replicate European option"
                    << "\n    knock-in:   " << knockIn.NPV() << "\n    knock-out:  " << knockOut.NPV()
                    << "\n    replicated: " << replicated << "\n    expected:   " << expected << std::scientific
                    << std::setprecision(3) << "\n    error:      " << error);
    }

    // try again with different day counters

    volHandle.linkTo(flatVol(today, 0.20, Business252(TARGET())));

    replicated = knockIn.NPV() + knockOut.NPV();
    expected = european.NPV();
    error = std::fabs(replicated - expected);
    if (error > 1e-7)
    {
        BOOST_ERROR("Failed to replicate European option"
                    << "\n    knock-in:   " << knockIn.NPV() << "\n    knock-out:  " << knockOut.NPV()
                    << "\n    replicated: " << replicated << "\n    expected:   " << expected << std::scientific
                    << std::setprecision(3) << "\n    error:      " << error);
    }
}

BOOST_AUTO_TEST_CASE(testPutCallSymmetry)
{
    BOOST_TEST_MESSAGE("Testing put-call symmetry for barrier options...");

    Date today = Settings::instance().evaluationDate();

    struct PutCallSymmetryTestCase
    {
        Real callStrike;
        Real callBarrier;
        Barrier::Type callType;
        Real putStrike;
        Real putBarrier;
        Barrier::Type putType;
    };

    PutCallSymmetryTestCase cases[] = {{90, 95, Barrier::DownOut, 111.11111, 105.26315, Barrier::UpOut},
                                       {95, 95, Barrier::DownOut, 105.26315, 105.26315, Barrier::UpOut},
                                       {100, 95, Barrier::DownOut, 100.0, 105.26315, Barrier::UpOut},
                                       {105, 95, Barrier::DownOut, 95.23809, 105.26315, Barrier::UpOut},
                                       {110, 95, Barrier::DownOut, 90.90909, 105.26315, Barrier::UpOut},

                                       {90.0, 120.0, Barrier::UpOut, 111.11111, 83.33333, Barrier::DownOut},
                                       {95.0, 120.0, Barrier::UpOut, 105.26315, 83.33333, Barrier::DownOut},
                                       {100.0, 120.0, Barrier::UpOut, 100.0, 83.33333, Barrier::DownOut},
                                       {105.0, 120.0, Barrier::UpOut, 95.23809, 83.33333, Barrier::DownOut},
                                       {110.0, 120.0, Barrier::UpOut, 90.90909, 83.33333, Barrier::DownOut}};

    DayCounter dc = Actual360();
    Date maturity = today + 360;
    ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);
    Real r = 0.01;
    Real rebate = 0.0;
    Real spotPrice = 100;

    ext::shared_ptr<SimpleQuote> spot = ext::make_shared<SimpleQuote>();
    ext::shared_ptr<SimpleQuote> qRateCall = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<SimpleQuote> rRateCall = ext::make_shared<SimpleQuote>(r);
    ext::shared_ptr<SimpleQuote> rRatePut = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<SimpleQuote> qRatePut = ext::make_shared<SimpleQuote>(r);
    ext::shared_ptr<SimpleQuote> vol = ext::make_shared<SimpleQuote>(0.25);

    Handle<Quote> underlying(spot);
    Handle<YieldTermStructure> dividendTSCall(flatRate(today, qRateCall, dc));
    Handle<YieldTermStructure> dividendTSPut(flatRate(today, qRatePut, dc));
    Handle<YieldTermStructure> riskFreeTSCall(flatRate(today, rRateCall, dc));
    Handle<YieldTermStructure> riskFreeTSPut(flatRate(today, rRatePut, dc));
    Handle<BlackVolTermStructure> blackVolTS(flatVol(today, vol, dc));

    const ext::shared_ptr<BlackScholesMertonProcess> processCall =
        ext::make_shared<BlackScholesMertonProcess>(underlying, dividendTSCall, riskFreeTSCall, blackVolTS);
    const ext::shared_ptr<BlackScholesMertonProcess> processPut =
        ext::make_shared<BlackScholesMertonProcess>(underlying, dividendTSPut, riskFreeTSPut, blackVolTS);

    ext::shared_ptr<PricingEngine> callEngine = ext::make_shared<AnalyticBarrierEngine>(processCall);
    ext::shared_ptr<PricingEngine> putEngine = ext::make_shared<AnalyticBarrierEngine>(processPut);

    for (auto& i : cases)
    {
        ext::shared_ptr<StrikedTypePayoff> putPayoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, i.putStrike);
        ext::shared_ptr<StrikedTypePayoff> callPayoff =
            ext::make_shared<PlainVanillaPayoff>(Option::Call, i.callStrike);
        BarrierOption putOption(i.putType, i.putBarrier, rebate, putPayoff, exercise);
        putOption.setPricingEngine(putEngine);
        BarrierOption callOption(i.callType, i.callBarrier, rebate, callPayoff, exercise);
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

BOOST_AUTO_TEST_CASE(testHaugValues)
{

    BOOST_TEST_MESSAGE("Testing barrier options against Haug's values...");

    Exercise::Type european = Exercise::European;
    Exercise::Type american = Exercise::American;
    NewBarrierOptionData values[] = {
        /* The data below are from
          "Option pricing formulas", E.G. Haug, McGraw-Hill 1998 pag. 72
        */
        //     barrierType, barrier, rebate,         type, exercise, strk,     s,    q,    r,    t,    v,  result, tol
        {Barrier::DownOut, 95.0, 3.0, Option::Call, european, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 9.0246, 1.0e-4},
        {Barrier::DownOut, 95.0, 3.0, Option::Call, european, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 6.7924, 1.0e-4},
        {Barrier::DownOut, 95.0, 3.0, Option::Call, european, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 4.8759, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Call, european, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 3.0000, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Call, european, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 3.0000, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Call, european, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 3.0000, 1.0e-4},
        {Barrier::UpOut, 105.0, 3.0, Option::Call, european, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 2.6789, 1.0e-4},
        {Barrier::UpOut, 105.0, 3.0, Option::Call, european, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 2.3580, 1.0e-4},
        {Barrier::UpOut, 105.0, 3.0, Option::Call, european, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 2.3453, 1.0e-4},

        {Barrier::DownIn, 95.0, 3.0, Option::Call, european, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 7.7627, 1.0e-4},
        {Barrier::DownIn, 95.0, 3.0, Option::Call, european, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 4.0109, 1.0e-4},
        {Barrier::DownIn, 95.0, 3.0, Option::Call, european, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 2.0576, 1.0e-4},
        {Barrier::DownIn, 100.0, 3.0, Option::Call, european, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 13.8333, 1.0e-4},
        {Barrier::DownIn, 100.0, 3.0, Option::Call, european, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 7.8494, 1.0e-4},
        {Barrier::DownIn, 100.0, 3.0, Option::Call, european, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 3.9795, 1.0e-4},
        {Barrier::UpIn, 105.0, 3.0, Option::Call, european, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 14.1112, 1.0e-4},
        {Barrier::UpIn, 105.0, 3.0, Option::Call, european, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 8.4482, 1.0e-4},
        {Barrier::UpIn, 105.0, 3.0, Option::Call, european, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 4.5910, 1.0e-4},

        {Barrier::DownOut, 95.0, 3.0, Option::Call, european, 90, 100.0, 0.04, 0.08, 0.50, 0.30, 8.8334, 1.0e-4},
        {Barrier::DownOut, 95.0, 3.0, Option::Call, european, 100, 100.0, 0.04, 0.08, 0.50, 0.30, 7.0285, 1.0e-4},
        {Barrier::DownOut, 95.0, 3.0, Option::Call, european, 110, 100.0, 0.04, 0.08, 0.50, 0.30, 5.4137, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Call, european, 90, 100.0, 0.04, 0.08, 0.50, 0.30, 3.0000, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Call, european, 100, 100.0, 0.04, 0.08, 0.50, 0.30, 3.0000, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Call, european, 110, 100.0, 0.04, 0.08, 0.50, 0.30, 3.0000, 1.0e-4},
        {Barrier::UpOut, 105.0, 3.0, Option::Call, european, 90, 100.0, 0.04, 0.08, 0.50, 0.30, 2.6341, 1.0e-4},
        {Barrier::UpOut, 105.0, 3.0, Option::Call, european, 100, 100.0, 0.04, 0.08, 0.50, 0.30, 2.4389, 1.0e-4},
        {Barrier::UpOut, 105.0, 3.0, Option::Call, european, 110, 100.0, 0.04, 0.08, 0.50, 0.30, 2.4315, 1.0e-4},

        {Barrier::DownIn, 95.0, 3.0, Option::Call, european, 90, 100.0, 0.04, 0.08, 0.50, 0.30, 9.0093, 1.0e-4},
        {Barrier::DownIn, 95.0, 3.0, Option::Call, european, 100, 100.0, 0.04, 0.08, 0.50, 0.30, 5.1370, 1.0e-4},
        {Barrier::DownIn, 95.0, 3.0, Option::Call, european, 110, 100.0, 0.04, 0.08, 0.50, 0.30, 2.8517, 1.0e-4},
        {Barrier::DownIn, 100.0, 3.0, Option::Call, european, 90, 100.0, 0.04, 0.08, 0.50, 0.30, 14.8816, 1.0e-4},
        {Barrier::DownIn, 100.0, 3.0, Option::Call, european, 100, 100.0, 0.04, 0.08, 0.50, 0.30, 9.2045, 1.0e-4},
        {Barrier::DownIn, 100.0, 3.0, Option::Call, european, 110, 100.0, 0.04, 0.08, 0.50, 0.30, 5.3043, 1.0e-4},
        {Barrier::UpIn, 105.0, 3.0, Option::Call, european, 90, 100.0, 0.04, 0.08, 0.50, 0.30, 15.2098, 1.0e-4},
        {Barrier::UpIn, 105.0, 3.0, Option::Call, european, 100, 100.0, 0.04, 0.08, 0.50, 0.30, 9.7278, 1.0e-4},
        {Barrier::UpIn, 105.0, 3.0, Option::Call, european, 110, 100.0, 0.04, 0.08, 0.50, 0.30, 5.8350, 1.0e-4},


        //     barrierType, barrier, rebate,         type, exercise, strk,     s,    q,    r,    t,    v,  result, tol
        {Barrier::DownOut, 95.0, 3.0, Option::Put, european, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 2.2798, 1.0e-4},
        {Barrier::DownOut, 95.0, 3.0, Option::Put, european, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 2.2947, 1.0e-4},
        {Barrier::DownOut, 95.0, 3.0, Option::Put, european, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 2.6252, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Put, european, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 3.0000, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Put, european, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 3.0000, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Put, european, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 3.0000, 1.0e-4},
        {Barrier::UpOut, 105.0, 3.0, Option::Put, european, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 3.7760, 1.0e-4},
        {Barrier::UpOut, 105.0, 3.0, Option::Put, european, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 5.4932, 1.0e-4},
        {Barrier::UpOut, 105.0, 3.0, Option::Put, european, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 7.5187, 1.0e-4},

        {Barrier::DownIn, 95.0, 3.0, Option::Put, european, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 2.9586, 1.0e-4},
        {Barrier::DownIn, 95.0, 3.0, Option::Put, european, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 6.5677, 1.0e-4},
        {Barrier::DownIn, 95.0, 3.0, Option::Put, european, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 11.9752, 1.0e-4},
        {Barrier::DownIn, 100.0, 3.0, Option::Put, european, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 2.2845, 1.0e-4},
        {Barrier::DownIn, 100.0, 3.0, Option::Put, european, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 5.9085, 1.0e-4},
        {Barrier::DownIn, 100.0, 3.0, Option::Put, european, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 11.6465, 1.0e-4},
        {Barrier::UpIn, 105.0, 3.0, Option::Put, european, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 1.4653, 1.0e-4},
        {Barrier::UpIn, 105.0, 3.0, Option::Put, european, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 3.3721, 1.0e-4},
        {Barrier::UpIn, 105.0, 3.0, Option::Put, european, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 7.0846, 1.0e-4},

        {Barrier::DownOut, 95.0, 3.0, Option::Put, european, 90, 100.0, 0.04, 0.08, 0.50, 0.30, 2.4170, 1.0e-4},
        {Barrier::DownOut, 95.0, 3.0, Option::Put, european, 100, 100.0, 0.04, 0.08, 0.50, 0.30, 2.4258, 1.0e-4},
        {Barrier::DownOut, 95.0, 3.0, Option::Put, european, 110, 100.0, 0.04, 0.08, 0.50, 0.30, 2.6246, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Put, european, 90, 100.0, 0.04, 0.08, 0.50, 0.30, 3.0000, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Put, european, 100, 100.0, 0.04, 0.08, 0.50, 0.30, 3.0000, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Put, european, 110, 100.0, 0.04, 0.08, 0.50, 0.30, 3.0000, 1.0e-4},
        {Barrier::UpOut, 105.0, 3.0, Option::Put, european, 90, 100.0, 0.04, 0.08, 0.50, 0.30, 4.2293, 1.0e-4},
        {Barrier::UpOut, 105.0, 3.0, Option::Put, european, 100, 100.0, 0.04, 0.08, 0.50, 0.30, 5.8032, 1.0e-4},
        {Barrier::UpOut, 105.0, 3.0, Option::Put, european, 110, 100.0, 0.04, 0.08, 0.50, 0.30, 7.5649, 1.0e-4},

        {Barrier::DownIn, 95.0, 3.0, Option::Put, european, 90, 100.0, 0.04, 0.08, 0.50, 0.30, 3.8769, 1.0e-4},
        {Barrier::DownIn, 95.0, 3.0, Option::Put, european, 100, 100.0, 0.04, 0.08, 0.50, 0.30, 7.7989, 1.0e-4},
        {Barrier::DownIn, 95.0, 3.0, Option::Put, european, 110, 100.0, 0.04, 0.08, 0.50, 0.30, 13.3078, 1.0e-4},
        {Barrier::DownIn, 100.0, 3.0, Option::Put, european, 90, 100.0, 0.04, 0.08, 0.50, 0.30, 3.3328, 1.0e-4},
        {Barrier::DownIn, 100.0, 3.0, Option::Put, european, 100, 100.0, 0.04, 0.08, 0.50, 0.30, 7.2636, 1.0e-4},
        {Barrier::DownIn, 100.0, 3.0, Option::Put, european, 110, 100.0, 0.04, 0.08, 0.50, 0.30, 12.9713, 1.0e-4},
        {Barrier::UpIn, 105.0, 3.0, Option::Put, european, 90, 100.0, 0.04, 0.08, 0.50, 0.30, 2.0658, 1.0e-4},
        {Barrier::UpIn, 105.0, 3.0, Option::Put, european, 100, 100.0, 0.04, 0.08, 0.50, 0.30, 4.4226, 1.0e-4},
        {Barrier::UpIn, 105.0, 3.0, Option::Put, european, 110, 100.0, 0.04, 0.08, 0.50, 0.30, 8.3686, 1.0e-4},

        // Options with american exercise: values computed with 400 steps of Haug's VBA code (handles only out options),
        // which the plain lattice matched to 5e-5 while it took the rebate on a knock-out's barrier.  Where exercising
        // on the barrier pays more than the rebate, the holder exercises as the barrier is reached (#511): five rows
        // hold the obstacle problem's values instead, from implicit steps in ln S between the barrier and a far
        // boundary, with the exercise value projected after each, on 12,000 nodes at 16,000 and 32,000 steps,
        // extrapolated, and the two whose spot is on the barrier are worth exercising at once, since the option is
        // alive there, as triggered() has it.  Haug's figures for those seven were 10.4655, 3.0000, 11.8076, 3.3993,
        // 3.3512, 11.5773 and 3.0000; at 400 steps the lattices are within 0.0031 and 0.0014 of the new values.
        //     barrierType, barrier, rebate,         type, exercise, strk,     s,    q,    r,    t,    v,  result, tol
        {Barrier::DownOut, 95.0, 0.0, Option::Call, american, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 10.5445, 1.0e-4},
        {Barrier::DownOut, 95.0, 0.0, Option::Call, american, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 4.5159, 1.0e-4},
        {Barrier::DownOut, 95.0, 0.0, Option::Call, american, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 2.5971, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Call, american, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 10.0000, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Call, american, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 3.0000, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Call, american, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 3.0000, 1.0e-4},
        {Barrier::UpOut, 105.0, 0.0, Option::Call, american, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 12.0603, 1.0e-4},
        {Barrier::UpOut, 105.0, 0.0, Option::Call, american, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 3.9216, 1.0e-4},
        {Barrier::UpOut, 105.0, 3.0, Option::Call, american, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 2.3457, 1.0e-4},

        {Barrier::DownOut, 95.0, 3.0, Option::Put, american, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 2.2795, 1.0e-4},
        {Barrier::DownOut, 95.0, 0.0, Option::Put, american, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 3.8147, 1.0e-4},
        {Barrier::DownOut, 95.0, 0.0, Option::Put, american, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 11.7492, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Put, american, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 3.0000, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Put, american, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 3.0000, 1.0e-4},
        {Barrier::DownOut, 100.0, 3.0, Option::Put, american, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 10.0000, 1.0e-4},
        {Barrier::UpOut, 105.0, 0.0, Option::Put, american, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 1.4763, 1.0e-4},
        {Barrier::UpOut, 105.0, 0.0, Option::Put, american, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 3.3001, 1.0e-4},
        {Barrier::UpOut, 105.0, 0.0, Option::Put, american, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 10.0000, 1.0e-4},

        // some american in-options - results (roughly) verified with other numerical methods
        //     barrierType, barrier, rebate,         type, exercise, strk,     s,    q,    r,    t,    v,  result, tol
        {Barrier::DownIn, 95.0, 3.0, Option::Call, american, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 7.7615, 1.0e-4},
        {Barrier::DownIn, 95.0, 3.0, Option::Call, american, 100, 100.0, 0.04, 0.08, 0.50, 0.25, 4.0118, 1.0e-4},
        {Barrier::DownIn, 95.0, 3.0, Option::Call, american, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 2.0544, 1.0e-4},
        {Barrier::DownIn, 100.0, 3.0, Option::Call, american, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 13.8308, 1.0e-4},
        {Barrier::UpIn, 105.0, 3.0, Option::Call, american, 90, 100.0, 0.04, 0.08, 0.50, 0.25, 14.1150, 1.0e-4},
        {Barrier::UpIn, 105.0, 3.0, Option::Call, american, 110, 100.0, 0.04, 0.08, 0.50, 0.25, 4.5900, 1.0e-4},

        /*
            Data from "Going to Extreme: Correcting Simulation Bias in Exotic
            Option Valuation"
            D.R. Beaglehole, P.H. Dybvig and G. Zhou
            Financial Analysts Journal; Jan / Feb 1997; 53, 1
        */
        //    barrierType, barrier, rebate,         type, strike,     s,    q,    r,    t,    v,  result, tol
        // { Barrier::DownOut,    45.0,    0.0,  Option::Put,     50,  50.0,-0.05, 0.10, 0.25, 0.50,   4.032, 1.0e-3 },
        // { Barrier::DownOut,    45.0,    0.0,  Option::Put,     50,  50.0,-0.05, 0.10, 1.00, 0.50,   5.477, 1.0e-3 }

    };


    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<SimpleQuote> qRate = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    auto runTest = [&](const NewBarrierOptionData& value, const bool useZeroSpot, const bool useTriggeredBarrier)
    {
        Date exDate = today + timeToDays(value.t);

        spot->setValue(useZeroSpot ? 0.0 : value.s);
        qRate->setValue(value.q);
        rRate->setValue(value.r);
        vol->setValue(value.v);

        ext::shared_ptr<StrikedTypePayoff> payoff = ext::make_shared<PlainVanillaPayoff>(value.type, value.strike);

        ext::shared_ptr<BlackScholesMertonProcess> stochProcess = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(spot), Handle<YieldTermStructure>(qTS), Handle<YieldTermStructure>(rTS),
            Handle<BlackVolTermStructure>(volTS));

        ext::shared_ptr<Exercise> exercise;
        if (value.exType == Exercise::European)
            exercise = ext::make_shared<EuropeanExercise>(exDate);
        else
            exercise = ext::make_shared<AmericanExercise>(exDate);

        const auto barrier = useTriggeredBarrier ? (value.barrierType == Barrier::Type::DownIn ||
                                                            value.barrierType == Barrier::Type::DownOut ?
                                                        value.s * 1.01 :
                                                        value.s * 0.99) :
                                                   value.barrier;

        BarrierOption barrierOption(value.barrierType, barrier, value.rebate, payoff, exercise);

        ext::shared_ptr<PricingEngine> engine;
        Real calculated;
        Real expected;
        Real error;
        Real tol;

        // AnalyticBarrierEngine and FdBlackScholesBarrierEngine support only european exercise type

        engine = ext::make_shared<AnalyticBarrierEngine>(stochProcess);
        barrierOption.setPricingEngine(engine);

        if (!useZeroSpot && !useTriggeredBarrier && value.exType == Exercise::European)
        {
            Real calculated = barrierOption.NPV();
            Real expected = value.result;
            Real error = std::fabs(calculated - expected);
            if (error > value.tol)
            {
                REPORT_FAILURE("value", value.barrierType, value.barrier, value.rebate, payoff, exercise, value.s,
                               value.q, value.r, today, value.v, expected, calculated, error, value.tol);
            }
        }
        else
        {
            QL_ASSERT_EXCEPTION_THROWN(barrierOption.NPV();)
        }

        engine = ext::make_shared<FdBlackScholesBarrierEngine>(stochProcess, 200, 400);
        barrierOption.setPricingEngine(engine);

        if (!useZeroSpot && !useTriggeredBarrier && value.exType == Exercise::European)
        {
            calculated = barrierOption.NPV();
            expected = value.result;
            error = std::fabs(calculated - expected);
            if (error > 5.0e-3)
            {
                REPORT_FAILURE("fd value", value.barrierType, value.barrier, value.rebate, payoff, exercise, value.s,
                               value.q, value.r, today, value.v, expected, calculated, error, value.tol);
            }
        }
        else
        {
            QL_ASSERT_EXCEPTION_THROWN(barrierOption.NPV();)
        }

        engine =
            ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedBarrierOption>>(stochProcess, 400);
        barrierOption.setPricingEngine(engine);

        if (!useZeroSpot && !useTriggeredBarrier)
        {
            calculated = barrierOption.NPV();
            expected = value.result;
            error = std::fabs(calculated - expected);
            tol = 1.1e-2;
            if (error > tol)
            {
                REPORT_FAILURE("Binomial (Boyle-lau) value", value.barrierType, value.barrier, value.rebate, payoff,
                               exercise, value.s, value.q, value.r, today, value.v, expected, calculated, error, tol);
            }
        }
        else
        {
            QL_ASSERT_EXCEPTION_THROWN(barrierOption.NPV();)
        }

        // Note: here, to test Derman convergence, we force maxTimeSteps to
        // timeSteps, effectively disabling Boyle-Lau barrier adjustment.
        // Production code should always enable Boyle-Lau. In most cases it
        // gives very good convergence with only a modest timeStep increment.
        engine = ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedDermanKaniBarrierOption>>(
            stochProcess, 400);
        barrierOption.setPricingEngine(engine);

        if (!useZeroSpot && !useTriggeredBarrier)
        {
            calculated = barrierOption.NPV();
            expected = value.result;
            error = std::fabs(calculated - expected);
            tol = 4e-2;
            if (error > tol)
            {
                REPORT_FAILURE("Binomial (Derman) value", value.barrierType, value.barrier, value.rebate, payoff,
                               exercise, value.s, value.q, value.r, today, value.v, expected, calculated, error, tol);
            }
        }
        else
        {
            QL_ASSERT_EXCEPTION_THROWN(barrierOption.NPV();)
        }
    };

    for (auto& value : values)
    {
        runTest(value, false, false);
        runTest(value, true, false);
        runTest(value, false, true);
    }
}

BOOST_AUTO_TEST_CASE(testBabsiriValues)
{

    BOOST_TEST_MESSAGE("Testing barrier options against Babsiri's values...");

    /*
        Data from
        "Simulating Path-Dependent Options: A New Approach"
          - M. El Babsiri and G. Noel
            Journal of Derivatives; Winter 1998; 6, 2
    */
    BarrierOptionData values[] = {
        {Barrier::DownIn, 0.10, 100, 90, 0.07187, 0.0}, {Barrier::DownIn, 0.15, 100, 90, 0.60638, 0.0},
        {Barrier::DownIn, 0.20, 100, 90, 1.64005, 0.0}, {Barrier::DownIn, 0.25, 100, 90, 2.98495, 0.0},
        {Barrier::DownIn, 0.30, 100, 90, 4.50952, 0.0}, {Barrier::UpIn, 0.10, 100, 110, 4.79148, 0.0},
        {Barrier::UpIn, 0.15, 100, 110, 7.08268, 0.0},  {Barrier::UpIn, 0.20, 100, 110, 9.11008, 0.0},
        {Barrier::UpIn, 0.25, 100, 110, 11.06148, 0.0}, {Barrier::UpIn, 0.30, 100, 110, 12.98351, 0.0}};

    Real underlyingPrice = 100.0;
    Real rebate = 0.0;
    Rate r = 0.05;
    Rate q = 0.02;

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();
    ext::shared_ptr<SimpleQuote> underlying = ext::make_shared<SimpleQuote>(underlyingPrice);

    ext::shared_ptr<SimpleQuote> qH_SME = ext::make_shared<SimpleQuote>(q);
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qH_SME, dc);

    ext::shared_ptr<SimpleQuote> rH_SME = ext::make_shared<SimpleQuote>(r);
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rH_SME, dc);

    ext::shared_ptr<SimpleQuote> volatility = ext::make_shared<SimpleQuote>(0.10);
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, volatility, dc);

    Date exDate = today + 360;
    ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(exDate);

    for (auto& value : values)
    {
        volatility->setValue(value.volatility);

        ext::shared_ptr<StrikedTypePayoff> callPayoff =
            ext::make_shared<PlainVanillaPayoff>(Option::Call, value.strike);

        ext::shared_ptr<BlackScholesMertonProcess> stochProcess = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(underlying), Handle<YieldTermStructure>(qTS), Handle<YieldTermStructure>(rTS),
            Handle<BlackVolTermStructure>(volTS));


        ext::shared_ptr<PricingEngine> engine = ext::make_shared<AnalyticBarrierEngine>(stochProcess);

        // analytic
        BarrierOption barrierCallOption(value.type, value.barrier, rebate, callPayoff, exercise);
        barrierCallOption.setPricingEngine(engine);
        Real calculated = barrierCallOption.NPV();
        Real expected = value.callValue;
        Real error = std::fabs(calculated - expected);
        Real maxErrorAllowed = 1.0e-5;
        if (error > maxErrorAllowed)
        {
            REPORT_FAILURE("value", value.type, value.barrier, rebate, callPayoff, exercise, underlyingPrice, q, r,
                           today, value.volatility, expected, calculated, error, maxErrorAllowed);
        }

        Real maxMcRelativeErrorAllowed = 2.0e-2;

        ext::shared_ptr<PricingEngine> mcEngine = MakeMCBarrierEngine<LowDiscrepancy>(stochProcess)
                                                      .withStepsPerYear(1)
                                                      .withBrownianBridge()
                                                      .withSamples(131071)     // 2^17-1
                                                      .withMaxSamples(1048575) // 2^20-1
                                                      .withSeed(5);

        barrierCallOption.setPricingEngine(mcEngine);
        calculated = barrierCallOption.NPV();
        error = std::fabs(calculated - expected) / expected;
        if (error > maxMcRelativeErrorAllowed)
        {
            REPORT_FAILURE("value", value.type, value.barrier, rebate, callPayoff, exercise, underlyingPrice, q, r,
                           today, value.volatility, expected, calculated, error, maxMcRelativeErrorAllowed);
        }
    }
}

BOOST_AUTO_TEST_CASE(testBeagleholeValues)
{

    BOOST_TEST_MESSAGE("Testing barrier options against Beaglehole's values...");

    /*
        Data from
        "Going to Extreme: Correcting Simulation Bias in Exotic
         Option Valuation"
          - D.R. Beaglehole, P.H. Dybvig and G. Zhou
            Financial Analysts Journal; Jan / Feb 1997; 53, 1
    */
    BarrierOptionData values[] = {{Barrier::DownOut, 0.50, 50, 45, 5.477, 0.0}};

    Real underlyingPrice = 50.0;
    Real rebate = 0.0;
    Rate r = std::log(1.1);
    Rate q = 0.00;

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> underlying = ext::make_shared<SimpleQuote>(underlyingPrice);

    ext::shared_ptr<SimpleQuote> qH_SME = ext::make_shared<SimpleQuote>(q);
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qH_SME, dc);

    ext::shared_ptr<SimpleQuote> rH_SME = ext::make_shared<SimpleQuote>(r);
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rH_SME, dc);

    ext::shared_ptr<SimpleQuote> volatility = ext::make_shared<SimpleQuote>(0.10);
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, volatility, dc);


    Date exDate = today + 360;
    ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(exDate);

    for (auto& value : values)
    {
        volatility->setValue(value.volatility);

        ext::shared_ptr<StrikedTypePayoff> callPayoff =
            ext::make_shared<PlainVanillaPayoff>(Option::Call, value.strike);

        ext::shared_ptr<BlackScholesMertonProcess> stochProcess = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(underlying), Handle<YieldTermStructure>(qTS), Handle<YieldTermStructure>(rTS),
            Handle<BlackVolTermStructure>(volTS));

        ext::shared_ptr<PricingEngine> engine = ext::make_shared<AnalyticBarrierEngine>(stochProcess);

        BarrierOption barrierCallOption(value.type, value.barrier, rebate, callPayoff, exercise);
        barrierCallOption.setPricingEngine(engine);
        Real calculated = barrierCallOption.NPV();
        Real expected = value.callValue;
        Real maxErrorAllowed = 1.0e-3;
        Real error = std::fabs(calculated - expected);
        if (error > maxErrorAllowed)
        {
            REPORT_FAILURE("value", value.type, value.barrier, rebate, callPayoff, exercise, underlyingPrice, q, r,
                           today, value.volatility, expected, calculated, error, maxErrorAllowed);
        }

        Real maxMcRelativeErrorAllowed = 0.01;
        ext::shared_ptr<PricingEngine> mcEngine = MakeMCBarrierEngine<LowDiscrepancy>(stochProcess)
                                                      .withStepsPerYear(1)
                                                      .withBrownianBridge()
                                                      .withSamples(131071)     // 2^17-1
                                                      .withMaxSamples(1048575) // 2^20-1
                                                      .withSeed(10);

        barrierCallOption.setPricingEngine(mcEngine);
        calculated = barrierCallOption.NPV();
        error = std::fabs(calculated - expected) / expected;
        if (error > maxMcRelativeErrorAllowed)
        {
            REPORT_FAILURE("value", value.type, value.barrier, rebate, callPayoff, exercise, underlyingPrice, q, r,
                           today, value.volatility, expected, calculated, error, maxMcRelativeErrorAllowed);
        }
    }
}

BOOST_AUTO_TEST_CASE(testLocalVolAndHestonComparison)
{
    BOOST_TEST_MESSAGE("Testing local volatility and Heston FD engines "
                       "for barrier options...");

    const Date settlementDate(5, July, 2002);
    Settings::instance().evaluationDate() = settlementDate;

    const DayCounter dayCounter = Actual365Fixed();
    const Calendar calendar = TARGET();

    Integer t[] = {13, 41, 75, 165, 256, 345, 524, 703};
    Rate r[] = {0.0357, 0.0349, 0.0341, 0.0355, 0.0359, 0.0368, 0.0386, 0.0401};

    std::vector<Rate> rates(1, 0.0357);
    std::vector<Date> dates(1, settlementDate);
    for (Size i = 0; i < 8; ++i)
    {
        dates.push_back(settlementDate + t[i]);
        rates.push_back(r[i]);
    }
    const Handle<YieldTermStructure> rTS(ext::make_shared<ZeroCurve>(dates, rates, dayCounter));
    const Handle<YieldTermStructure> qTS(flatRate(settlementDate, 0.0, dayCounter));

    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(4500.00));

    const std::vector<Real> strikes = {100,  500,  2000, 3400, 3600, 3800, 4000, 4200,  4400,  4500,
                                       4600, 4800, 5000, 5200, 5400, 5600, 7500, 10000, 20000, 30000};

    const std::vector<Volatility> v = {
        1.015873, 1.015873, 1.015873, 0.89729,  0.796493, 0.730914, 0.631335, 0.568895, 0.711309, 0.711309, 0.711309,
        0.641309, 0.635593, 0.583653, 0.508045, 0.463182, 0.516034, 0.500534, 0.500534, 0.500534, 0.448706, 0.416661,
        0.375470, 0.353442, 0.516034, 0.482263, 0.447713, 0.387703, 0.355064, 0.337438, 0.316966, 0.306859, 0.497587,
        0.464373, 0.430764, 0.374052, 0.344336, 0.328607, 0.310619, 0.301865, 0.479511, 0.446815, 0.414194, 0.361010,
        0.334204, 0.320301, 0.304664, 0.297180, 0.461866, 0.429645, 0.398092, 0.348638, 0.324680, 0.312512, 0.299082,
        0.292785, 0.444801, 0.413014, 0.382634, 0.337026, 0.315788, 0.305239, 0.293855, 0.288660, 0.428604, 0.397219,
        0.368109, 0.326282, 0.307555, 0.298483, 0.288972, 0.284791, 0.420971, 0.389782, 0.361317, 0.321274, 0.303697,
        0.295302, 0.286655, 0.282948, 0.413749, 0.382754, 0.354917, 0.316532, 0.300016, 0.292251, 0.284420, 0.281164,
        0.400889, 0.370272, 0.343525, 0.307904, 0.293204, 0.286549, 0.280189, 0.277767, 0.390685, 0.360399, 0.334344,
        0.300507, 0.287149, 0.281380, 0.276271, 0.274588, 0.383477, 0.353434, 0.327580, 0.294408, 0.281867, 0.276746,
        0.272655, 0.271617, 0.379106, 0.349214, 0.323160, 0.289618, 0.277362, 0.272641, 0.269332, 0.268846, 0.377073,
        0.347258, 0.320776, 0.286077, 0.273617, 0.269057, 0.266293, 0.266265, 0.399925, 0.369232, 0.338895, 0.289042,
        0.265509, 0.255589, 0.249308, 0.249665, 0.423432, 0.406891, 0.373720, 0.314667, 0.281009, 0.263281, 0.246451,
        0.242166, 0.453704, 0.453704, 0.453704, 0.381255, 0.334578, 0.305527, 0.268909, 0.251367, 0.517748, 0.517748,
        0.517748, 0.416577, 0.364770, 0.331595, 0.287423, 0.264285};

    Matrix blackVolMatrix(strikes.size(), dates.size() - 1);
    for (Size i = 0; i < strikes.size(); ++i)
        for (Size j = 1; j < dates.size(); ++j)
        {
            blackVolMatrix[i][j - 1] = v[i * (dates.size() - 1) + j - 1];
        }

    const ext::shared_ptr<BlackVarianceSurface> volTS = ext::make_shared<BlackVarianceSurface>(
        settlementDate, calendar, std::vector<Date>(dates.begin() + 1, dates.end()), strikes, blackVolMatrix,
        dayCounter);
    volTS->setInterpolation<Bicubic>();
    const ext::shared_ptr<GeneralizedBlackScholesProcess> localVolProcess =
        ext::make_shared<BlackScholesMertonProcess>(s0, qTS, rTS, Handle<BlackVolTermStructure>(volTS));

    const Real v0 = 0.195662;
    const Real kappa = 5.6628;
    const Real theta = 0.0745911;
    const Real sigma = 1.1619;
    const Real rho = -0.511493;

    ext::shared_ptr<HestonProcess> hestonProcess =
        ext::make_shared<HestonProcess>(rTS, qTS, s0, v0, kappa, theta, sigma, rho);

    ext::shared_ptr<HestonModel> hestonModel = ext::make_shared<HestonModel>(hestonProcess);

    ext::shared_ptr<PricingEngine> fdHestonEngine = ext::make_shared<FdHestonBarrierEngine>(hestonModel, 100, 400, 50);

    ext::shared_ptr<PricingEngine> fdLocalVolEngine = ext::make_shared<FdBlackScholesBarrierEngine>(
        localVolProcess, 100, 400, 0, FdmSchemeDesc::Douglas(), true, 0.35);

    const Real strike = s0->value();
    const Real barrier = 3000;
    const Real rebate = 100;
    const Date exDate = settlementDate + Period(20, Months);

    const ext::shared_ptr<StrikedTypePayoff> payoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, strike);

    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(exDate);

    BarrierOption barrierOption(Barrier::DownOut, barrier, rebate, payoff, exercise);

    barrierOption.setPricingEngine(fdHestonEngine);
    const Real expectedHestonNPV = 111.5;
    const Real calculatedHestonNPV = barrierOption.NPV();

    barrierOption.setPricingEngine(fdLocalVolEngine);
    const Real expectedLocalVolNPV = 132.8;
    const Real calculatedLocalVolNPV = barrierOption.NPV();

    const Real tol = 0.01;

    if (std::fabs(expectedHestonNPV - calculatedHestonNPV) > tol * expectedHestonNPV)
    {
        BOOST_FAIL("Failed to reproduce Heston barrier price for "
                   << "\n    strike:     " << payoff->strike() << "\n    barrier:    " << barrier
                   << "\n    maturity:   " << exDate << "\n    calculated: " << calculatedHestonNPV
                   << "\n    expected:   " << expectedHestonNPV);
    }
    if (std::fabs(expectedLocalVolNPV - calculatedLocalVolNPV) > tol * expectedLocalVolNPV)
    {
        BOOST_FAIL("Failed to reproduce Heston barrier price for "
                   << "\n    strike:     " << payoff->strike() << "\n    barrier:    " << barrier
                   << "\n    maturity:   " << exDate << "\n    calculated: " << calculatedLocalVolNPV
                   << "\n    expected:   " << expectedLocalVolNPV);
    }
}

BOOST_AUTO_TEST_CASE(testDividendBarrierOption)
{
    BOOST_TEST_MESSAGE("Testing barrier option pricing with discrete dividends...");

    DayCounter dc = Actual365Fixed();

    Date today(11, February, 2018);
    Date maturity = today + Period(1, Years);
    Settings::instance().evaluationDate() = today;

    Real spot = 100.0;
    Real strike = 105.0;
    Real rebate = 5.0;

    Real barriers[] = {80.0, 120.0, 80.0, 120.0};
    Barrier::Type barrierTypes[] = {Barrier::DownOut, Barrier::UpOut, Barrier::DownIn, Barrier::UpIn};

    Rate r = 0.05;
    Rate q = 0.0;
    Volatility v = 0.02;

    Handle<Quote> s0(ext::make_shared<SimpleQuote>(spot));
    Handle<YieldTermStructure> qTS(flatRate(today, q, dc));
    Handle<YieldTermStructure> rTS(flatRate(today, r, dc));
    Handle<BlackVolTermStructure> volTS(flatVol(today, v, dc));

    auto bsProcess = ext::make_shared<BlackScholesMertonProcess>(s0, qTS, rTS, volTS);

    Real divAmount = 30;
    Date divDate = today + Period(6, Months);
    auto dividends = DividendVector({divDate}, {divAmount});

    auto douglas =
        ext::make_shared<FdBlackScholesBarrierEngine>(bsProcess, dividends, 100, 100, 0, FdmSchemeDesc::Douglas());

    auto crankNicolson = ext::make_shared<FdBlackScholesBarrierEngine>(bsProcess, dividends, 100, 100, 0,
                                                                       FdmSchemeDesc::CrankNicolson());

    auto craigSnyed =
        ext::make_shared<FdBlackScholesBarrierEngine>(bsProcess, dividends, 100, 100, 0, FdmSchemeDesc::CraigSneyd());

    auto hundsdorfer =
        ext::make_shared<FdBlackScholesBarrierEngine>(bsProcess, dividends, 100, 100, 0, FdmSchemeDesc::Hundsdorfer());

    auto mol = ext::make_shared<FdBlackScholesBarrierEngine>(bsProcess, dividends, 100, 100, 0,
                                                             FdmSchemeDesc::MethodOfLines());

    auto trPDF2 =
        ext::make_shared<FdBlackScholesBarrierEngine>(bsProcess, dividends, 100, 100, 0, FdmSchemeDesc::TrBDF2());

    auto hestonEngine = ext::make_shared<FdHestonBarrierEngine>(
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, v * v, 1.0, v * v, 0.005, 0.0)),
        dividends, 50, 101, 3);

    ext::shared_ptr<PricingEngine> engines[] = {douglas,     crankNicolson, trPDF2,      craigSnyed,
                                                hundsdorfer, mol,           hestonEngine};

    auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, strike);
    auto exercise = ext::make_shared<EuropeanExercise>(maturity);

    Real expected[] = {rTS->discount(divDate) * rebate,
                       (*payoff)((spot - divAmount * rTS->discount(divDate)) / rTS->discount(maturity)) *
                           rTS->discount(maturity),
                       29.154, 4.765};

    Real relTol = 2e-4;
    for (Size i = 0; i < std::size(barriers); ++i)
    {
        for (Size j = 0; j < std::size(engines); ++j)
        {
            Real barrier = barriers[i];
            Barrier::Type barrierType = barrierTypes[i];

            BarrierOption barrierOption(barrierType, barrier, rebate, payoff, exercise);
            barrierOption.setPricingEngine(engines[j]);

            Real calculated = barrierOption.NPV();
            Real diff = std::fabs(calculated - expected[i]);
            if (diff > relTol * expected[i])
            {
                BOOST_ERROR("Failed to reproduce barrier price with discrete dividends:"
                            << "\n    engine:     " << j << "\n    strike:     " << strike << "\n    barrier:    "
                            << barrier << "\n    maturity:   " << maturity << "\n    calculated: " << calculated
                            << "\n    expected:   " << expected[i] << std::scientific << "\n    difference  " << diff
                            << "\n    tolerance   " << relTol * expected[i]);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testDividendBarrierOptionWithDividendsPastMaturity)
{
    BOOST_TEST_MESSAGE("Testing barrier option pricing with discrete dividends past maturity...");

    DayCounter dc = Actual365Fixed();

    Date today(11, February, 2018);
    Date maturity = today + Period(1, Years);
    Settings::instance().evaluationDate() = today;

    Real spot = 100.0;
    Real strike = 105.0;
    Real rebate = 5.0;

    Real barriers[] = {90.0, 110.0};
    Barrier::Type barrierTypes[] = {Barrier::DownOut, Barrier::UpOut};

    Rate r = 0.05;
    Rate q = 0.0;
    Volatility v = 0.02;

    Handle<Quote> s0(ext::make_shared<SimpleQuote>(spot));
    Handle<YieldTermStructure> qTS(flatRate(today, q, dc));
    Handle<YieldTermStructure> rTS(flatRate(today, r, dc));
    Handle<BlackVolTermStructure> volTS(flatVol(today, v, dc));

    auto bsProcess = ext::make_shared<BlackScholesMertonProcess>(s0, qTS, rTS, volTS);

    Real divAmount = 30;
    Date divDate = today + Period(18, Months);
    auto dividends = DividendVector({divDate}, {divAmount});

    ext::shared_ptr<PricingEngine> engines[] = {
        ext::make_shared<FdBlackScholesBarrierEngine>(bsProcess, 100, 100, 0, FdmSchemeDesc::Douglas()),
        ext::make_shared<FdHestonBarrierEngine>(
            ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, v * v, 1.0, v * v, 0.005, 0.0)),
            50, 101, 3)};

    ext::shared_ptr<PricingEngine> enginesWithDividends[] = {
        ext::make_shared<FdBlackScholesBarrierEngine>(bsProcess, dividends, 100, 100, 0, FdmSchemeDesc::Douglas()),
        ext::make_shared<FdHestonBarrierEngine>(
            ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, v * v, 1.0, v * v, 0.005, 0.0)),
            dividends, 50, 101, 3)};

    auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, strike);
    auto exercise = ext::make_shared<EuropeanExercise>(maturity);

    for (Size i = 0; i < std::size(barriers); ++i)
    {
        for (Size j = 0; j < std::size(engines); ++j)
        {
            Real barrier = barriers[i];
            Barrier::Type barrierType = barrierTypes[i];

            BarrierOption barrierOption(barrierType, barrier, rebate, payoff, exercise);

            barrierOption.setPricingEngine(engines[j]);
            Real withoutDividends = barrierOption.NPV();

            barrierOption.setPricingEngine(enginesWithDividends[j]);
            Real withDividends = barrierOption.NPV();

            Real diff = std::fabs(withDividends - withoutDividends);
            Real tolerance = 1e-12;
            if (diff > tolerance)
            {
                BOOST_ERROR("Dividends past maturity affected option price:"
                            << "\n    engine:           " << j << "\n    strike:           " << strike
                            << "\n    barrier:          " << barrier << "\n    maturity:         " << maturity
                            << "\n    without dividend: " << withoutDividends << "\n    with dividend:    "
                            << withDividends << std::scientific << "\n    difference        " << diff);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedVolatility)
{
    BOOST_TEST_MESSAGE("Testing implied volatility for barrier options...");

    DayCounter dc = Actual365Fixed();

    Date today(11, February, 2018);
    Date maturity = today + Period(1, Years);
    Settings::instance().evaluationDate() = today;

    Real spot = 100.0;

    Rate r = 0.05;
    Rate q = 0.0;

    Handle<Quote> s0(ext::make_shared<SimpleQuote>(spot));
    Handle<YieldTermStructure> qTS(flatRate(today, q, dc));
    Handle<YieldTermStructure> rTS(flatRate(today, r, dc));
    Handle<BlackVolTermStructure> dummyVolTS(flatVol(today, 0.0, dc));

    auto bsProcess = ext::make_shared<BlackScholesMertonProcess>(s0, qTS, rTS, dummyVolTS);

    Real divAmount = 10;
    Date divDate = today + Period(6, Months);
    auto dividends = DividendVector({divDate}, {divAmount});

    Real strike = 105.0;
    Real rebate = 5.0;

    auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, strike);
    auto exercise = ext::make_shared<EuropeanExercise>(maturity);

    Real barriers[] = {90.0, 110.0, 90.0, 110.0};
    Barrier::Type barrierTypes[] = {Barrier::DownOut, Barrier::UpOut, Barrier::DownIn, Barrier::UpIn};
    Real targetWithoutDividends[] = {1.0, 1.0, 5.0, 5.0};
    Real targetWithDividends[] = {8.0, 12.0, 9.0, 8.0};
    Real tolerance = 1e-5;

    for (Size i = 0; i < std::size(barriers); ++i)
    {
        Real barrier = barriers[i];
        Barrier::Type barrierType = barrierTypes[i];

        BarrierOption barrierOption(barrierType, barrier, rebate, payoff, exercise);
        Volatility impliedVol = barrierOption.impliedVolatility(targetWithoutDividends[i], bsProcess, 1e-6);

        RelinkableHandle<BlackVolTermStructure> volTS(flatVol(today, impliedVol, dc));
        auto process = ext::make_shared<BlackScholesMertonProcess>(s0, qTS, rTS, volTS);
        barrierOption.setPricingEngine(ext::make_shared<AnalyticBarrierEngine>(process));

        Real diff = std::fabs(barrierOption.NPV() - targetWithoutDividends[i]);
        if (diff > tolerance)
        {
            BOOST_ERROR("Failed to reproduce target option price:"
                        << "\n    strike:       " << strike << "\n    barrier:      " << barrier
                        << "\n    maturity:     " << maturity << "\n    target value: " << targetWithoutDividends[i]
                        << "\n    calculated:   " << barrierOption.NPV() << std::scientific << "\n    difference    "
                        << diff);
        }

        impliedVol = barrierOption.impliedVolatility(targetWithDividends[i], bsProcess, dividends, 1e-6);

        volTS.linkTo(flatVol(today, impliedVol, dc));
        barrierOption.setPricingEngine(ext::make_shared<FdBlackScholesBarrierEngine>(process, dividends));

        diff = std::fabs(barrierOption.NPV() - targetWithDividends[i]);
        if (diff > tolerance)
        {
            BOOST_ERROR("Failed to reproduce target option price:"
                        << "\n    strike:       " << strike << "\n    barrier:      " << barrier
                        << "\n    maturity:     " << maturity << "\n    target value: " << targetWithDividends[i]
                        << "\n    calculated:   " << barrierOption.NPV() << std::scientific << "\n    difference    "
                        << diff);
        }
    }
}

BOOST_AUTO_TEST_CASE(testLowVolatility)
{
    BOOST_TEST_MESSAGE("Testing barrier options with low volatility value...");

    DayCounter dc = Actual365Fixed();

    Date today(11, February, 2018);
    Settings::instance().evaluationDate() = today;

    Date maturity = today + Period(1, Years);

    Real spot = 100.0;
    Volatility vol = 1e-7;

    auto Q = ext::make_shared<SimpleQuote>();
    auto R = ext::make_shared<SimpleQuote>();

    Handle<Quote> s0(ext::make_shared<SimpleQuote>(spot));
    Handle<YieldTermStructure> qTS(flatRate(today, Q, dc));
    Handle<YieldTermStructure> rTS(flatRate(today, R, dc));
    Handle<BlackVolTermStructure> volTS(flatVol(today, vol, dc));

    auto process = ext::make_shared<BlackScholesMertonProcess>(s0, qTS, rTS, volTS);
    auto engine = ext::make_shared<AnalyticBarrierEngine>(process);

    auto check = [&](Real strike, Option::Type optionType, Real barrier, Barrier::Type barrierType, Real rebate, Rate r,
                     Rate q, Real expected)
    {
        R->setValue(r);
        Q->setValue(q);
        auto payoff = ext::make_shared<PlainVanillaPayoff>(optionType, strike);
        auto exercise = ext::make_shared<EuropeanExercise>(maturity);
        BarrierOption option(barrierType, barrier, rebate, payoff, exercise);
        option.setPricingEngine(engine);
        Real value = option.NPV();
        Real diff = std::fabs(value - expected);
        if (std::isnan(value) || diff > 0.5)
        {
            BOOST_ERROR("Failed to match expected price:"
                        << "\n    strike:         " << strike << "\n    option type:    " << optionType
                        << "\n    barrier:        " << barrier << "\n    barrier type:   " << barrierType
                        << "\n    rebate:         " << rebate << "\n    risk-free rate: " << r
                        << "\n    dividend yield: " << q << "\n    expected:       " << expected
                        << "\n    calculated:     " << value);
        }
    };

    //    strike          type     barrier     barrier type     rebate       r      q    expected

    check(105.0, Option::Put, 107.0, Barrier::UpOut, 4.0, 0.03, 0.01, 3.0);  // fwd = 102, put, ITM, k < H
    check(109.0, Option::Put, 107.0, Barrier::UpOut, 4.0, 0.03, 0.01, 7.0);  // fwd = 102, put, ITM, k > H
    check(100.0, Option::Put, 107.0, Barrier::UpOut, 4.0, 0.03, 0.01, 0.0);  // fwd = 102, put, OTM
    check(99.0, Option::Put, 101.0, Barrier::UpOut, 4.0, 0.03, 0.01, 4.0);   // fwd = 102, knocked out, k < H
    check(105.0, Option::Put, 101.0, Barrier::UpOut, 4.0, 0.03, 0.01, 4.0);  // fwd = 102, knocked out, k > H
    check(105.0, Option::Call, 107.0, Barrier::UpOut, 4.0, 0.03, 0.01, 0.0); // fwd = 102, call, OTM, k < H
    check(109.0, Option::Call, 107.0, Barrier::UpOut, 4.0, 0.03, 0.01, 0.0); // fwd = 102, call, OTM, k > H
    check(100.0, Option::Call, 107.0, Barrier::UpOut, 4.0, 0.03, 0.01, 2.0); // fwd = 102, call, ITM
    check(105.0, Option::Call, 101.0, Barrier::UpOut, 4.0, 0.03, 0.01, 4.0); // fwd = 102, knocked out, k < H
    check(99.0, Option::Call, 101.0, Barrier::UpOut, 4.0, 0.03, 0.01, 4.0);  // fwd = 102, knocked out, k > H

    check(105.0, Option::Put, 107.0, Barrier::UpIn, 4.0, 0.03, 0.0, 4.0);  // fwd = 103, not triggered, k < H
    check(109.0, Option::Put, 107.0, Barrier::UpIn, 4.0, 0.03, 0.0, 4.0);  // fwd = 103, not triggered, k > H
    check(105.0, Option::Put, 101.0, Barrier::UpIn, 4.0, 0.03, 0.0, 2.0);  // fwd = 103, put, ITM
    check(100.0, Option::Put, 101.0, Barrier::UpIn, 4.0, 0.03, 0.0, 0.0);  // fwd = 103, put, OTM, k < H
    check(102.0, Option::Put, 101.0, Barrier::UpIn, 4.0, 0.03, 0.0, 0.0);  // fwd = 103, put, OTM, k > H
    check(105.0, Option::Call, 107.0, Barrier::UpIn, 4.0, 0.03, 0.0, 4.0); // fwd = 103, not triggered, k < H
    check(109.0, Option::Call, 107.0, Barrier::UpIn, 4.0, 0.03, 0.0, 4.0); // fwd = 103, not triggered, k > H
    check(105.0, Option::Call, 101.0, Barrier::UpIn, 4.0, 0.03, 0.0, 0.0); // fwd = 103, call, OTM
    check(100.0, Option::Call, 101.0, Barrier::UpIn, 4.0, 0.03, 0.0, 3.0); // fwd = 103, call, ITM, k < H
    check(102.0, Option::Call, 101.0, Barrier::UpIn, 4.0, 0.03, 0.0, 1.0); // fwd = 103, call, ITM, k > H

    check(91.0, Option::Put, 93.0, Barrier::DownOut, 4.0, 0.01, 0.03, 0.0);   // fwd = 98, put, OTM, k < H
    check(95.0, Option::Put, 93.0, Barrier::DownOut, 4.0, 0.01, 0.03, 0.0);   // fwd = 98, put, OTM, k > H
    check(100.0, Option::Put, 93.0, Barrier::DownOut, 4.0, 0.01, 0.03, 2.0);  // fwd = 98, put, ITM
    check(97.0, Option::Put, 99.0, Barrier::DownOut, 4.0, 0.01, 0.03, 4.0);   // fwd = 98, knocked out, k < H
    check(101.0, Option::Put, 99.0, Barrier::DownOut, 4.0, 0.01, 0.03, 4.0);  // fwd = 98, knocked out, k > H
    check(91.0, Option::Call, 93.0, Barrier::DownOut, 4.0, 0.01, 0.03, 7.0);  // fwd = 98, call, ITM
    check(95.0, Option::Call, 93.0, Barrier::DownOut, 4.0, 0.01, 0.03, 3.0);  // fwd = 98, call, ITM
    check(100.0, Option::Call, 93.0, Barrier::DownOut, 4.0, 0.01, 0.03, 0.0); // fwd = 98, call, OTM
    check(95.0, Option::Call, 99.0, Barrier::DownOut, 4.0, 0.01, 0.03, 4.0);  // fwd = 98, knocked out, k < H
    check(101.0, Option::Call, 99.0, Barrier::DownOut, 4.0, 0.01, 0.03, 4.0); // fwd = 98, knocked out, k > H

    check(91.0, Option::Put, 93.0, Barrier::DownIn, 4.0, 0.01, 0.04, 4.0);   // fwd = 97, not triggered, k < H
    check(95.0, Option::Put, 93.0, Barrier::DownIn, 4.0, 0.01, 0.04, 4.0);   // fwd = 97, not triggered, k > H
    check(100.0, Option::Put, 99.0, Barrier::DownIn, 4.0, 0.01, 0.04, 3.0);  // fwd = 97, put, ITM
    check(95.0, Option::Put, 99.0, Barrier::DownIn, 4.0, 0.01, 0.04, 0.0);   // fwd = 97, put, OTM, k < H
    check(95.0, Option::Put, 99.0, Barrier::DownIn, 4.0, 0.01, 0.04, 0.0);   // fwd = 97, put, OTM, k > H
    check(91.0, Option::Call, 93.0, Barrier::DownIn, 4.0, 0.01, 0.04, 4.0);  // fwd = 97, not triggered, k < H
    check(95.0, Option::Call, 93.0, Barrier::DownIn, 4.0, 0.01, 0.04, 4.0);  // fwd = 97, not triggered, k > H
    check(98.0, Option::Call, 99.0, Barrier::DownIn, 4.0, 0.01, 0.04, 0.0);  // fwd = 97, call, OTM, k < H
    check(100.0, Option::Call, 99.0, Barrier::DownIn, 4.0, 0.01, 0.04, 0.0); // fwd = 97, call, OTM, k > H
    check(95.0, Option::Call, 99.0, Barrier::DownIn, 4.0, 0.01, 0.04, 2.0);  // fwd = 97, call, ITM
}

BOOST_AUTO_TEST_CASE(testPerturbative)
{
    BOOST_TEST_MESSAGE("Testing perturbative engine for barrier options...");

    Real S = 100.0;
    Real rebate = 0.0;
    Rate r = 0.03;
    Rate q = 0.02;

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> underlying = ext::make_shared<SimpleQuote>(S);
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, q, dc);
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, r, dc);

    std::vector<Date> dates(2);
    std::vector<Volatility> vols(2);

    dates[0] = today + 90;
    vols[0] = 0.105;
    dates[1] = today + 180;
    vols[1] = 0.11;

    ext::shared_ptr<BlackVolTermStructure> volTS = ext::make_shared<BlackVarianceCurve>(today, dates, vols, dc);

    ext::shared_ptr<BlackScholesMertonProcess> stochProcess = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(underlying), Handle<YieldTermStructure>(qTS), Handle<YieldTermStructure>(rTS),
        Handle<BlackVolTermStructure>(volTS));

    Real strike = 101.0;
    Real barrier = 101.0;
    Date exDate = today + 180;

    ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(exDate);
    ext::shared_ptr<StrikedTypePayoff> payoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, strike);

    BarrierOption option(Barrier::UpOut, barrier, rebate, payoff, exercise);

    Natural order = 0;
    bool zeroGamma = false;
    ext::shared_ptr<PricingEngine> engine =
        ext::make_shared<PerturbativeBarrierOptionEngine>(stochProcess, order, zeroGamma);

    option.setPricingEngine(engine);

    Real calculated = option.NPV();
    Real expected = 0.897365;
    Real tolerance = 1.0e-6;
    if (std::fabs(calculated - expected) > tolerance)
    {
        BOOST_ERROR("Failed to reproduce expected value" << "\n  calculated: " << std::setprecision(8) << calculated
                                                         << "\n  expected:   " << std::setprecision(8) << expected);
    }

    order = 1;
    engine = ext::make_shared<PerturbativeBarrierOptionEngine>(stochProcess, order, zeroGamma);

    option.setPricingEngine(engine);

    calculated = option.NPV();
    expected = 0.894374;
    if (std::fabs(calculated - expected) > tolerance)
    {
        BOOST_ERROR("Failed to reproduce expected value" << "\n  calculated: " << std::setprecision(8) << calculated
                                                         << "\n  expected:   " << std::setprecision(8) << expected);
    }

    /* Too slow, skip
    order = 2;
    engine = ext::make_shared<PerturbativeBarrierOptionEngine>(stochProcess,
                                                                 order,
                                                                 zeroGamma);

    option.setPricingEngine(engine);

    calculated = option.NPV();
    expected = 0.8943754;
    if (std::fabs(calculated-expected) > tolerance) {
        BOOST_ERROR("Failed to reproduce expected value"
                    << "\n  calculated: " << std::setprecision(8) << calculated
                    << "\n  expected:   " << std::setprecision(8) << expected);
    }
    */
}

BOOST_AUTO_TEST_CASE(testVannaVolgaSimpleBarrierValues)
{
    BOOST_TEST_MESSAGE("Testing barrier FX options against Vanna/Volga values...");

    BarrierFxOptionData values[] = {

        // barrierType,barrier,rebate,type,strike,s,q,r,t,vol25Put,volAtm,vol25Call,vol, result, tol
        {Barrier::UpOut, 1.5, 0, Option::Call, 1.13321, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.11638, 0.148127, 1.0e-4},
        {Barrier::UpOut, 1.5, 0, Option::Call, 1.22687, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.10088, 0.075943, 1.0e-4},
        {Barrier::UpOut, 1.5, 0, Option::Call, 1.31179, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08925, 0.0274771, 1.0e-4},
        {Barrier::UpOut, 1.5, 0, Option::Call, 1.38843, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08463, 0.00573, 1.0e-4},
        {Barrier::UpOut, 1.5, 0, Option::Call, 1.46047, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08412, 0.00012, 1.0e-4},

        {Barrier::UpOut, 1.5, 0, Option::Put, 1.13321, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.11638, 0.00697606, 1.0e-4},
        {Barrier::UpOut, 1.5, 0, Option::Put, 1.22687, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.10088, 0.020078, 1.0e-4},
        {Barrier::UpOut, 1.5, 0, Option::Put, 1.31179, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08925, 0.0489395, 1.0e-4},
        {Barrier::UpOut, 1.5, 0, Option::Put, 1.38843, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08463, 0.0969877, 1.0e-4},
        {Barrier::UpOut, 1.5, 0, Option::Put, 1.46047, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08412, 0.157, 1.0e-4},

        {Barrier::UpIn, 1.5, 0, Option::Call, 1.13321, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.11638, 0.0322202, 1.0e-4},
        {Barrier::UpIn, 1.5, 0, Option::Call, 1.22687, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.10088, 0.0241491, 1.0e-4},
        {Barrier::UpIn, 1.5, 0, Option::Call, 1.31179, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08925, 0.0164275, 1.0e-4},
        {Barrier::UpIn, 1.5, 0, Option::Call, 1.38843, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08463, 0.01, 1.0e-4},
        {Barrier::UpIn, 1.5, 0, Option::Call, 1.46047, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08412, 0.00489, 1.0e-4},

        {Barrier::UpIn, 1.5, 0, Option::Put, 1.13321, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.11638, 0.000560713, 1.0e-4},
        {Barrier::UpIn, 1.5, 0, Option::Put, 1.22687, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.10088, 0.000546804, 1.0e-4},
        {Barrier::UpIn, 1.5, 0, Option::Put, 1.31179, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08925, 0.000130649, 1.0e-4},
        {Barrier::UpIn, 1.5, 0, Option::Put, 1.38843, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08463, 0.000300828, 1.0e-4},
        {Barrier::UpIn, 1.5, 0, Option::Put, 1.46047, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08412, 0.00135, 1.0e-4},

        {Barrier::DownOut, 1.1, 0, Option::Call, 1.13321, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.11638, 0.17746, 1.0e-4},
        {Barrier::DownOut, 1.1, 0, Option::Call, 1.22687, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.10088, 0.0994142, 1.0e-4},
        {Barrier::DownOut, 1.1, 0, Option::Call, 1.31179, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08925, 0.0439, 1.0e-4},
        {Barrier::DownOut, 1.1, 0, Option::Call, 1.38843, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08463, 0.01574, 1.0e-4},
        {Barrier::DownOut, 1.1, 0, Option::Call, 1.46047, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08412, 0.00501, 1.0e-4},

        {Barrier::DownOut, 1.3, 0, Option::Call, 1.13321, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.11638, 0.00612, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Call, 1.22687, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.10088, 0.00426, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Call, 1.31179, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08925, 0.00257, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Call, 1.38843, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08463, 0.00122, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Call, 1.46047, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08412, 0.00045, 1.0e-4},

        {Barrier::DownOut, 1.1, 0, Option::Put, 1.13321, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.11638, 0.00022, 1.0e-4},
        {Barrier::DownOut, 1.1, 0, Option::Put, 1.22687, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.10088, 0.00284, 1.0e-4},
        {Barrier::DownOut, 1.1, 0, Option::Put, 1.31179, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08925, 0.02032, 1.0e-4},
        {Barrier::DownOut, 1.1, 0, Option::Put, 1.38843, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08463, 0.058235, 1.0e-4},
        {Barrier::DownOut, 1.1, 0, Option::Put, 1.46047, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08412, 0.109432, 1.0e-4},

        {Barrier::DownOut, 1.3, 0, Option::Put, 1.13321, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.11638, 0, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Put, 1.22687, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.10088, 0, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Put, 1.31179, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08925, 0, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Put, 1.38843, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08463, 0.00017, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Put, 1.46047, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08412, 0.00083, 1.0e-4},

        {Barrier::DownIn, 1.1, 0, Option::Call, 1.13321, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.11638, 0.00289, 1.0e-4},
        {Barrier::DownIn, 1.1, 0, Option::Call, 1.22687, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.10088, 0.00067784, 1.0e-4},
        {Barrier::DownIn, 1.1, 0, Option::Call, 1.31179, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08925, 0, 1.0e-4},
        {Barrier::DownIn, 1.1, 0, Option::Call, 1.38843, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08463, 0, 1.0e-4},
        {Barrier::DownIn, 1.1, 0, Option::Call, 1.46047, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08412, 0, 1.0e-4},

        {Barrier::DownIn, 1.3, 0, Option::Call, 1.13321, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.11638, 0.17423, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Call, 1.22687, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.10088, 0.09584, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Call, 1.31179, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08925, 0.04133, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Call, 1.38843, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08463, 0.01452, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Call, 1.46047, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08412, 0.00456, 1.0e-4},

        {Barrier::DownIn, 1.1, 0, Option::Put, 1.13321, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.11638, 0.00732, 1.0e-4},
        {Barrier::DownIn, 1.1, 0, Option::Put, 1.22687, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.10088, 0.01778, 1.0e-4},
        {Barrier::DownIn, 1.1, 0, Option::Put, 1.31179, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08925, 0.02875, 1.0e-4},
        {Barrier::DownIn, 1.1, 0, Option::Put, 1.38843, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08463, 0.0390535, 1.0e-4},
        {Barrier::DownIn, 1.1, 0, Option::Put, 1.46047, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08412, 0.0489236, 1.0e-4},

        {Barrier::DownIn, 1.3, 0, Option::Put, 1.13321, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.11638, 0.00753, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Put, 1.22687, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.10088, 0.02062, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Put, 1.31179, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08925, 0.04907, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Put, 1.38843, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08463, 0.09711, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Put, 1.46047, 1.30265, 0.0003541, 0.0033871, 1, 0.10087, 0.08925, 0.08463,
         0.08412, 0.15752, 1.0e-4},

        {Barrier::UpOut, 1.6, 0, Option::Call, 1.06145, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.12511, 0.20493, 1.0e-4},
        {Barrier::UpOut, 1.6, 0, Option::Call, 1.19545, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.1089, 0.105577, 1.0e-4},
        {Barrier::UpOut, 1.6, 0, Option::Call, 1.32238, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09444, 0.0358872, 1.0e-4},
        {Barrier::UpOut, 1.6, 0, Option::Call, 1.44298, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09197, 0.00634958, 1.0e-4},
        {Barrier::UpOut, 1.6, 0, Option::Call, 1.56345, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09261, 0, 1.0e-4},

        {Barrier::UpOut, 1.6, 0, Option::Put, 1.06145, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.12511, 0.0108218, 1.0e-4},
        {Barrier::UpOut, 1.6, 0, Option::Put, 1.19545, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.1089, 0.0313339, 1.0e-4},
        {Barrier::UpOut, 1.6, 0, Option::Put, 1.32238, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09444, 0.0751237, 1.0e-4},
        {Barrier::UpOut, 1.6, 0, Option::Put, 1.44298, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09197, 0.153407, 1.0e-4},
        {Barrier::UpOut, 1.6, 0, Option::Put, 1.56345, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09261, 0.253767, 1.0e-4},

        {Barrier::UpIn, 1.6, 0, Option::Call, 1.06145, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.12511, 0.05402, 1.0e-4},
        {Barrier::UpIn, 1.6, 0, Option::Call, 1.19545, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.1089, 0.0410069, 1.0e-4},
        {Barrier::UpIn, 1.6, 0, Option::Call, 1.32238, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09444, 0.0279562, 1.0e-4},
        {Barrier::UpIn, 1.6, 0, Option::Call, 1.44298, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09197, 0.0173055, 1.0e-4},
        {Barrier::UpIn, 1.6, 0, Option::Call, 1.56345, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09261, 0.00764, 1.0e-4},

        {Barrier::UpIn, 1.6, 0, Option::Put, 1.06145, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.12511, 0.000962737, 1.0e-4},
        {Barrier::UpIn, 1.6, 0, Option::Put, 1.19545, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.1089, 0.00102637, 1.0e-4},
        {Barrier::UpIn, 1.6, 0, Option::Put, 1.32238, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09444, 0.000419834, 1.0e-4},
        {Barrier::UpIn, 1.6, 0, Option::Put, 1.44298, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09197, 0.00159277, 1.0e-4},
        {Barrier::UpIn, 1.6, 0, Option::Put, 1.56345, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09261, 0.00473629, 1.0e-4},

        {Barrier::DownOut, 1, 0, Option::Call, 1.06145, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.12511, 0.255098, 1.0e-4},
        {Barrier::DownOut, 1, 0, Option::Call, 1.19545, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.1089, 0.145701, 1.0e-4},
        {Barrier::DownOut, 1, 0, Option::Call, 1.32238, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09444, 0.06384, 1.0e-4},
        {Barrier::DownOut, 1, 0, Option::Call, 1.44298, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09197, 0.02366, 1.0e-4},
        {Barrier::DownOut, 1, 0, Option::Call, 1.56345, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09261, 0.00764, 1.0e-4},

        {Barrier::DownOut, 1.3, 0, Option::Call, 1.06145, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.12511, 0.00592, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Call, 1.19545, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.1089, 0.00421, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Call, 1.32238, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09444, 0.00256, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Call, 1.44298, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09197, 0.0012, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Call, 1.56345, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09261, 0.0004, 1.0e-4},

        {Barrier::DownOut, 1, 0, Option::Put, 1.06145, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.12511, 0, 1.0e-4},
        {Barrier::DownOut, 1, 0, Option::Put, 1.19545, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.1089, 0.00280549, 1.0e-4},
        {Barrier::DownOut, 1, 0, Option::Put, 1.32238, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09444, 0.0279945, 1.0e-4},
        {Barrier::DownOut, 1, 0, Option::Put, 1.44298, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09197, 0.0896352, 1.0e-4},
        {Barrier::DownOut, 1, 0, Option::Put, 1.56345, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09261, 0.175182, 1.0e-4},

        {Barrier::DownOut, 1.3, 0, Option::Put, 1.06145, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.12511, 0.00000, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Put, 1.19545, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.1089, 0.00000, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Put, 1.32238, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09444, 0.00000, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Put, 1.44298, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09197, 0.0002, 1.0e-4},
        {Barrier::DownOut, 1.3, 0, Option::Put, 1.56345, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09261, 0.00096, 1.0e-4},

        {Barrier::DownIn, 1, 0, Option::Call, 1.06145, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.12511, 0.00384783, 1.0e-4},
        {Barrier::DownIn, 1, 0, Option::Call, 1.19545, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.1089, 0.000883232, 1.0e-4},
        {Barrier::DownIn, 1, 0, Option::Call, 1.32238, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09444, 0, 1.0e-4},
        {Barrier::DownIn, 1, 0, Option::Call, 1.44298, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09197, 0.00000, 1.0e-4},
        {Barrier::DownIn, 1, 0, Option::Call, 1.56345, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09261, 0.00000, 1.0e-4},

        {Barrier::DownIn, 1.3, 0, Option::Call, 1.06145, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.12511, 0.25302, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Call, 1.19545, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.1089, 0.14238, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Call, 1.32238, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09444, 0.06128, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Call, 1.44298, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09197, 0.02245, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Call, 1.56345, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09261, 0.00725, 1.0e-4},

        {Barrier::DownIn, 1, 0, Option::Put, 1.06145, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.12511, 0.01178, 1.0e-4},
        {Barrier::DownIn, 1, 0, Option::Put, 1.19545, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.1089, 0.0295548, 1.0e-4},
        {Barrier::DownIn, 1, 0, Option::Put, 1.32238, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09444, 0.047549, 1.0e-4},
        {Barrier::DownIn, 1, 0, Option::Put, 1.44298, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09197, 0.0653642, 1.0e-4},
        {Barrier::DownIn, 1, 0, Option::Put, 1.56345, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09261, 0.0833221, 1.0e-4},

        {Barrier::DownIn, 1.3, 0, Option::Put, 1.06145, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.12511, 0.01178, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Put, 1.19545, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.1089, 0.03236, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Put, 1.32238, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09444, 0.07554, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Put, 1.44298, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09197, 0.15479, 1.0e-4},
        {Barrier::DownIn, 1.3, 0, Option::Put, 1.56345, 1.30265, 0.0009418, 0.0039788, 2, 0.10891, 0.09525, 0.09197,
         0.09261, 0.25754, 1.0e-4},

    };

    DayCounter dc = Actual365Fixed();
    Date today(5, March, 2013);
    Settings::instance().evaluationDate() = today;

    ext::shared_ptr<SimpleQuote> spot = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<SimpleQuote> qRate = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol25Put = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<SimpleQuote> volAtm = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<SimpleQuote> vol25Call = ext::make_shared<SimpleQuote>(0.0);

    for (auto& value : values)
    {

        spot->setValue(value.s);
        qRate->setValue(value.q);
        rRate->setValue(value.r);
        vol25Put->setValue(value.vol25Put);
        volAtm->setValue(value.volAtm);
        vol25Call->setValue(value.vol25Call);

        ext::shared_ptr<StrikedTypePayoff> payoff = ext::make_shared<PlainVanillaPayoff>(value.type, value.strike);

        Date exDate = today + timeToDays(value.t, 365);
        ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(exDate);

        Handle<DeltaVolQuote> volAtmQuote = Handle<DeltaVolQuote>(ext::make_shared<DeltaVolQuote>(
            Handle<Quote>(volAtm), DeltaVolQuote::Fwd, value.t, DeltaVolQuote::AtmDeltaNeutral));

        Handle<DeltaVolQuote> vol25PutQuote(Handle<DeltaVolQuote>(
            ext::make_shared<DeltaVolQuote>(-0.25, Handle<Quote>(vol25Put), value.t, DeltaVolQuote::Fwd)));

        Handle<DeltaVolQuote> vol25CallQuote(Handle<DeltaVolQuote>(
            ext::make_shared<DeltaVolQuote>(0.25, Handle<Quote>(vol25Call), value.t, DeltaVolQuote::Fwd)));

        BarrierOption barrierOption(value.barrierType, value.barrier, value.rebate, payoff, exercise);

        Real bsVanillaPrice =
            blackFormula(value.type, value.strike, spot->value() * qTS->discount(value.t) / rTS->discount(value.t),
                         value.v * std::sqrt(value.t), rTS->discount(value.t));
        ext::shared_ptr<PricingEngine> vannaVolgaEngine = ext::make_shared<VannaVolgaBarrierEngine>(
            volAtmQuote, vol25PutQuote, vol25CallQuote, Handle<Quote>(spot), Handle<YieldTermStructure>(rTS),
            Handle<YieldTermStructure>(qTS), true, bsVanillaPrice);
        barrierOption.setPricingEngine(vannaVolgaEngine);

        Real calculated = barrierOption.NPV();
        Real expected = value.result;
        Real error = std::fabs(calculated - expected);
        if (error > value.tol)
        {
            REPORT_FX_FAILURE("value", value.barrierType, value.barrier, value.rebate, payoff, exercise, value.s,
                              value.q, value.r, today, value.vol25Put, value.volAtm, value.vol25Call, value.v, expected,
                              calculated, error, value.tol);
        }
    }
}

BOOST_AUTO_TEST_CASE(testBinomialExerciseAtMaturity)
{
    BOOST_TEST_MESSAGE("Testing a binomial American barrier option's exercise at maturity...");

    const Date today(21, September, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date maturity = today + 91;
    const Size steps = 51;

    // The last point of this grid rounds below the option's maturity.
    const Time T = dc.yearFraction(today, maturity);
    BOOST_REQUIRE(TimeGrid(T, steps).back() < T);

    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.15, dc)));
    auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, 85.0);
    auto europeanExercise = ext::make_shared<EuropeanExercise>(maturity);
    auto americanExercise = ext::make_shared<AmericanExercise>(today, maturity);

    VanillaOption vanilla(payoff, europeanExercise);
    vanilla.setPricingEngine(ext::make_shared<BinomialVanillaEngine<CoxRossRubinstein>>(process, steps));

    // Giving the number of steps as the maximum keeps the vanilla's tree, and
    // the tree's nodes are between 58 and 171, so these barriers are never hit.
    auto engine =
        ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedBarrierOption>>(process, steps, steps);
    for (const auto& [type, barrier] : {std::make_pair(Barrier::DownOut, 1.0), std::make_pair(Barrier::UpOut, 1000.0)})
    {
        BarrierOption european(type, barrier, 0.0, payoff, europeanExercise);
        BarrierOption american(type, barrier, 0.0, payoff, americanExercise);
        european.setPricingEngine(engine);
        american.setPricingEngine(engine);
        BOOST_CHECK_SMALL(european.NPV() - vanilla.NPV(), 1.0e-10);
        BOOST_CHECK_SMALL(american.NPV() - vanilla.NPV(), 1.0e-10);
    }
}

BOOST_AUTO_TEST_CASE(testBinomialGreeksWithCoincidentNodes)
{
    BOOST_TEST_MESSAGE("Testing binomial barrier Greeks when a tree collapses to one price...");

    const Date today(15, August, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Size steps = 101;

    // The moves are too small to register, so all the nodes of a step round to one price.
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<BlackVolTermStructure>(flatVol(today, 1.0e-17, dc)));
    BarrierOption option(Barrier::DownOut, 50.0, 0.0, ext::make_shared<PlainVanillaPayoff>(Option::Call, 20.0),
                         ext::make_shared<EuropeanExercise>(today + 365));
    option.setPricingEngine(
        ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedBarrierOption>>(process, steps, steps));

    BOOST_CHECK_CLOSE(option.NPV(), 80.0, 1.0e-10);
    BOOST_CHECK_EXCEPTION(option.delta(), Error, ExpectedErrorMessage("delta not provided"));
    BOOST_CHECK_EXCEPTION(option.gamma(), Error, ExpectedErrorMessage("gamma not provided"));
}

BOOST_AUTO_TEST_CASE(testTrivariateNormalInPerturbativeEngine)
{
    BOOST_TEST_MESSAGE("Testing the perturbative engine's trivariate normal distribution...");

    // The expected values come from integrating the conditional bivariate normal
    // distribution, in the form with Owen's T function, by adaptive quadrature.
    struct Case
    {
        Real h1, h2, h3, r21, r31, r32, expected;
    };
    const Case cases[] = {{1.0, 1.0, 1.0, 0.5, 0.5, 0.5, 0.67777953297041},
                          {-1.0, -1.0, -1.0, 0.5, 0.5, 0.5, 0.033796989364212},
                          {-1.0, 0.5, 2.0, -0.5, 0.3, 0.1, 0.061064466760885},
                          {2.0, -2.0, 1.0, 0.3, -0.3, 0.2, 0.021181906494869},
                          {3.0, 3.0, 3.0, -0.2, -0.2, -0.2, 0.99595069815636},
                          {-3.0, -3.0, -3.0, 0.9, 0.9, 0.9, 0.00040880688852035},
                          {0.5, -0.5, 0.2, 0.99, 0.98, 0.97, 0.30847665986883},
                          // With an argument this far out, the integrand is negligible over part of the range.
                          {12.0, -1.0, 0.0, 0.5, 0.5, 0.5, 0.12739820657663},
                          {20.0, 20.0, -2.0, 0.5, 0.3, 0.2, 0.022750131948179},
                          {-12.0, 0.0, 0.0, 0.5, 0.5, 0.5, 0.0}};

    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT("limits " << c.h1 << ", " << c.h2 << ", " << c.h3)
        {
            const Real calculated = detail::trivariateCumulativeNormal(c.h1, c.h2, c.h3, c.r21, c.r31, c.r32);
            BOOST_CHECK_SMALL(calculated - c.expected, 1.0e-9);
        }
    }
}

BOOST_AUTO_TEST_CASE(testPerturbativeEngineFromSeveralThreads, *boost::unit_test::label("threads"))
{
    BOOST_TEST_MESSAGE("Testing the perturbative engine from several threads...");

    // The engine kept its working variables in statics, so threads pricing at the same time
    // could get each other's numbers, even on separate options (#134).  Each thread here has
    // its own process, option and engine, with inputs that differ from the other threads', and
    // it also evaluates the trivariate normal that order 2 spends its time in; order 2 itself
    // is too slow to price here.  The threads call the engine's calculate() directly: under
    // QL_ENABLE_SESSIONS the evaluation date belongs to the thread that set it, and NPV()
    // would test the option's expiry against an unset one.
    const Date today(15, October, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual360();
    const Real trivariate[][6] = {{1.0, 1.0, 1.0, 0.5, 0.5, 0.5},
                                  {-1.0, 0.5, 2.0, -0.5, 0.3, 0.1},
                                  {2.0, -2.0, 1.0, 0.3, -0.3, 0.2},
                                  {0.5, -0.5, 0.2, 0.99, 0.98, 0.97}};

    constexpr Size nThreads = 4, nRounds = 4;
    std::vector<ext::shared_ptr<PerturbativeBarrierOptionEngine>> engines;
    for (Size i = 0; i < nThreads; ++i)
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.02, dc)),
            Handle<YieldTermStructure>(flatRate(today, 0.03, dc)),
            Handle<BlackVolTermStructure>(flatVol(today, 0.1 + 0.02 * i, dc)));
        const BarrierOption option(Barrier::UpOut, 102.0 + 2.0 * i, 0.0,
                                   ext::make_shared<PlainVanillaPayoff>(Option::Put, 101.0),
                                   ext::make_shared<EuropeanExercise>(today + 180));
        engines.push_back(ext::make_shared<PerturbativeBarrierOptionEngine>(process, 1, false));
        option.setupArguments(engines.back()->getArguments());
    }

    // Thread i starts at its own trivariate case, so that the threads differ there too.
    auto results = [&engines, &trivariate](Size i)
    {
        std::vector<Real> out;
        engines[i]->calculate();
        out.push_back(dynamic_cast<const Instrument::results*>(engines[i]->getResults())->value);
        for (Size k = 0; k < std::size(trivariate); ++k)
        {
            const Real* c = trivariate[(i + k) % std::size(trivariate)];
            out.push_back(detail::trivariateCumulativeNormal(c[0], c[1], c[2], c[3], c[4], c[5]));
        }
        return out;
    };

    std::vector<std::vector<Real>> expected;
    for (Size i = 0; i < nThreads; ++i)
        expected.push_back(results(i));

    std::vector<std::vector<std::vector<Real>>> seen(nThreads);
    std::vector<std::thread> threads;
    for (Size i = 0; i < nThreads; ++i)
        threads.emplace_back(
            [&results, &out = seen[i], i]
            {
                for (Size round = 0; round < nRounds; ++round)
                    out.push_back(results(i));
            });
    for (auto& t : threads)
        t.join();

    for (Size i = 0; i < nThreads; ++i)
        for (Size round = 0; round < nRounds; ++round)
            BOOST_CHECK_MESSAGE(seen[i][round] == expected[i],
                                "thread " << i << " got results in round " << round
                                          << " that differ from the same calculation on one thread");
}

BOOST_AUTO_TEST_CASE(testPerturbativeEngineAtLowVolatility)
{
    BOOST_TEST_MESSAGE("Testing the perturbative engine at low volatility...");

    // At low volatility the engine's terms carry exponentials that grow like exp(2 (r - q) |log(S/H)| / sigma^2)
    // beside probabilities that shrink as fast.  Order 1, the default, took the difference of two such terms and lost
    // it to rounding, 2.9 % off at 1.5 % on the first market here and off by orders of magnitude below that, and every
    // order overflowed to NaN at 0.3 % (#522).  On a flat market each order is the analytic price, and where the
    // risk-free rate rises and the barrier is out of reach, the European one.  Orders 0 and 1 are within 1.8e-10 of
    // those, relatively, from 0.7 % up and wherever the forward ends on the barrier, and within 2.4e-8 below 0.7 %,
    // where the engine's own normal distribution is that far off in its tail.  With no variance to the expiry the
    // engine refuses.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date expiry(10, November, 2027);
    const auto exercise = ext::make_shared<EuropeanExercise>(expiry);
    const Handle<YieldTermStructure> flatR(flatRate(today, 0.05, dc)), q(flatRate(today, 0.02, dc));
    // a zero rate of 2 % + 3 % t: the forward rate rises from 2 % to 8 %
    const Handle<YieldTermStructure> risingR(
        ext::make_shared<ZeroCurve>(std::vector<Date>{today, expiry}, std::vector<Rate>{0.02, 0.05}, dc));

    const auto check = [&](const std::string& market, const Handle<YieldTermStructure>& r, Real spot, Real strike,
                           Volatility vol, bool european, Real tolerance)
    {
        const auto process =
            ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(spot)), q, r,
                                                        Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
        const auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, strike);
        BarrierOption option(Barrier::UpOut, 120.0, 0.0, payoff, exercise);
        Real expected;
        if (european)
        {
            // blackFormula, as AnalyticEuropeanEngine loses a put this far out of the money to rounding (#561)
            const Real discount = r->discount(expiry);
            expected = blackFormula(Option::Put, strike, spot * q->discount(expiry) / discount,
                                    vol * std::sqrt(dc.yearFraction(today, expiry)), discount);
        }
        else
        {
            option.setPricingEngine(ext::make_shared<AnalyticBarrierEngine>(process));
            expected = option.NPV();
        }
        for (Natural order : {0U, 1U})
        {
            option.setPricingEngine(ext::make_shared<PerturbativeBarrierOptionEngine>(process, order));
            const Real calculated = option.NPV();
            BOOST_CHECK_MESSAGE(std::fabs(calculated / expected - 1.0) <= tolerance,
                                market << " at a volatility of " << vol << ", order " << order << ":\n    calculated: "
                                       << std::setprecision(16) << calculated << "\n    expected:   " << expected
                                       << "\n    relative error: " << std::setprecision(3)
                                       << std::fabs(calculated / expected - 1.0) << " (tolerance " << tolerance << ")");
        }
    };

    for (Volatility vol : {0.02, 0.015, 0.012, 0.01, 0.007, 0.005, 0.003, 0.001})
        check("#522's flat market", flatR, 100.0, 100.0, vol, false, vol >= 0.007 ? 1.0e-9 : 1.0e-7);
    for (Volatility vol : {0.02, 0.015, 0.012, 0.01, 0.007, 0.005, 0.003, 0.001})
        check("a rising risk-free rate", risingR, 100.0, 100.0, vol, true, vol >= 0.007 ? 1.0e-9 : 1.0e-7);
    // the forward ends on the barrier, and the strike is above it
    for (Volatility vol : {0.02, 0.01, 0.005, 0.003, 0.001})
        check("a forward ending on the barrier", flatR, 120.0 * std::exp(-0.03), 125.0, vol, false, 1.0e-9);

    const auto process =
        ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), q, flatR,
                                                    Handle<BlackVolTermStructure>(flatVol(today, 0.0, dc)));
    BarrierOption option(Barrier::UpOut, 120.0, 0.0, ext::make_shared<PlainVanillaPayoff>(Option::Put, 100.0),
                         exercise);
    for (Natural order : {0U, 1U, 2U})
    {
        option.setPricingEngine(ext::make_shared<PerturbativeBarrierOptionEngine>(process, order));
        BOOST_CHECK_EXCEPTION(option.NPV(), Error,
                              ExpectedErrorMessage("needs variance from the structures' earliest reference date to the "
                                                   "expiry"));
    }
}

BOOST_AUTO_TEST_CASE(testPerturbativeEngineSecondOrderTerm, *precondition(if_speed(Slow)))
{
    BOOST_TEST_MESSAGE("Testing the perturbative engine's second-order term...");

    // Order 2 adds the second-order term of an expansion in the departure of the drift per unit of variance from its
    // average.  Here r - q rises from 0 to 6 % over a year and the forward ends on the barrier, and the put is struck
    // above the barrier, so that its payoff jumps there.  The term, from FdBlackScholesBarrierEngine's prices with the
    // departure scaled by 0, 1/2 and 1 either way on 1,000 to 4,000 points in each direction, is 2.4159e-3 to 2e-4 of
    // itself, and the engine's is 0.9 % above it (#563).  Before #522 order 2 took the derivative of D_F with its
    // factor at the outer time, and the derivative of the terms the payoff's jump brings in with a sign and two
    // arguments wrong, and for one of their two pairs not at all: the term was 20 % below.  A price at order 2 takes
    // thousands of times as long as one at order 1.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date expiry(10, November, 2027);
    const Handle<YieldTermStructure> r(flatRate(today, 0.05, dc));
    // a zero rate of 5 % - 3 % t: q's forward rate falls from 5 % to -1 %
    const Handle<YieldTermStructure> q(
        ext::make_shared<ZeroCurve>(std::vector<Date>{today, expiry}, std::vector<Rate>{0.05, 0.02}, dc));
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(120.0 * std::exp(-0.03))), q, r,
        Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    BarrierOption option(Barrier::UpOut, 120.0, 0.0, ext::make_shared<PlainVanillaPayoff>(Option::Put, 125.0),
                         ext::make_shared<EuropeanExercise>(expiry));
    option.setPricingEngine(ext::make_shared<PerturbativeBarrierOptionEngine>(process, 1));
    const Real firstOrder = option.NPV();
    option.setPricingEngine(ext::make_shared<PerturbativeBarrierOptionEngine>(process, 2));
    const Real term = option.NPV() - firstOrder;
    const Real expected = 2.4159e-3, tolerance = 0.02;
    BOOST_CHECK_MESSAGE(std::fabs(term / expected - 1.0) <= tolerance,
                        "second-order term:\n    calculated: "
                            << std::setprecision(8) << term << "\n    expected:   " << expected
                            << "\n    relative error: " << std::setprecision(3) << std::fabs(term / expected - 1.0)
                            << " (tolerance " << tolerance << ")");
}

// Spot 100, a dividend yield of 2 % and a volatility of 20 % from today, and a risk-free curve with no rate for two
// days and 5 % after: a backward-flat forward curve, whose rate jumps at its node two days out.
ext::shared_ptr<GeneralizedBlackScholesProcess> perturbativeProcessWithAJumpInTheRate(const Date& today)
{
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> r(ext::make_shared<ForwardCurve>(
        std::vector<Date>{today, today + 2, today + 3 * 365}, std::vector<Rate>{0.0, 0.0, 0.05}, dc));
    return ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                                                       Handle<YieldTermStructure>(flatRate(today, 0.02, dc)), r,
                                                       Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
}

BOOST_AUTO_TEST_CASE(testPerturbativeEngineWhereTheDriftJumpsInsideAStep)
{
    BOOST_TEST_MESSAGE("Testing the perturbative engine where the drift jumps inside one of its steps...");

    // Orders 1 and 2 add terms in the departure of the drift per unit of variance from its average over the option's
    // life.  A put whose barrier is out of reach is the European put, whose terms are 0, since the departures add up to
    // 0 over the life.  The engine read each of its thousand steps' departure at the step's middle and took it for the
    // whole step, so where the risk-free rate jumps inside a step, here at a forward curve's node two days out, the
    // departures read didn't add up to 0: the first order was 2.7e-6 of the price off 30 days out and 5.7e-5 a year
    // out, where the jump falls inside the 67th and the 6th step (#617).  It takes each step's departure from the
    // integrals over the step now, and is within 5.8e-13 of the European put.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const auto process = perturbativeProcessWithAJumpInTheRate(today);
    for (Integer days : {30, 365})
    {
        const auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, 100.0);
        const auto exercise = ext::make_shared<EuropeanExercise>(today + days);
        VanillaOption european(payoff, exercise);
        european.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
        const Real expected = european.NPV();
        BarrierOption option(Barrier::UpOut, 10000.0, 0.0, payoff, exercise);
        option.setPricingEngine(ext::make_shared<PerturbativeBarrierOptionEngine>(process, 1));
        const Real calculated = option.NPV(), tolerance = 1.0e-11;
        BOOST_CHECK_MESSAGE(std::fabs(calculated / expected - 1.0) <= tolerance,
                            "exercised in "
                                << days << " days:\n    calculated: " << std::setprecision(16) << calculated
                                << "\n    expected:   " << expected << "\n    relative error: " << std::setprecision(3)
                                << std::fabs(calculated / expected - 1.0) << " (tolerance " << tolerance << ")");
    }
}

BOOST_AUTO_TEST_CASE(testPerturbativeEngineSecondOrderWhereTheDriftJumpsInsideAStep, *precondition(if_speed(Slow)))
{
    BOOST_TEST_MESSAGE("Testing the perturbative engine's second order where the drift jumps inside one of its "
                       "steps...");

    // As in testPerturbativeEngineWhereTheDriftJumpsInsideAStep, at order 2, which also read the departure at the
    // middle of each of a hundred inner steps from each step's middle to the expiry: a year out it was 5.8e-5 of the
    // price off (#617).  Its outer sum weighs each step's departure by the inner sum from the step's middle, which
    // where the departure jumps inside the step isn't the inner sum's mean over the step: that leaves 6.7e-9 here.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const auto process = perturbativeProcessWithAJumpInTheRate(today);
    const auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, 100.0);
    const auto exercise = ext::make_shared<EuropeanExercise>(today + 365);
    VanillaOption european(payoff, exercise);
    european.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
    const Real expected = european.NPV();
    BarrierOption option(Barrier::UpOut, 10000.0, 0.0, payoff, exercise);
    option.setPricingEngine(ext::make_shared<PerturbativeBarrierOptionEngine>(process, 2));
    const Real calculated = option.NPV(), tolerance = 1.0e-8;
    BOOST_CHECK_MESSAGE(std::fabs(calculated / expected - 1.0) <= tolerance,
                        "calculated: " << std::setprecision(16) << calculated << "\n    expected:   " << expected
                                       << "\n    relative error: " << std::setprecision(3)
                                       << std::fabs(calculated / expected - 1.0) << " (tolerance " << tolerance << ")");
}

BOOST_AUTO_TEST_CASE(testLowVolatilityLargeCarry)
{
    BOOST_TEST_MESSAGE("Testing analytic barrier engine with low volatility and large carry...");

    // Where the forward is near the barrier at low volatility, (H/S)^(2 mu) overflows and N(y)
    // underflows, while their product is finite and not negligible.  The expected values are
    // the engine's closed forms, evaluated in 200-digit arithmetic on the same binary inputs.

    const DayCounter dc = Actual365Fixed();
    const Date today(15, October, 2026);
    Settings::instance().evaluationDate() = today;

    const struct
    {
        Barrier::Type type;
        Option::Type optionType;
        Real spot, strike, barrier, rebate;
        Rate r, q;
        Volatility vol;
        Integer days;
        Real expected;
    } cases[] = {
        {Barrier::DownOut, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 0.0, 0.04943364523655579,
         0.27314598534530515, 0.005, 747, 7.6135719504503223e-6},
        {Barrier::DownOut, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 0.0, 0.04943364523655579,
         0.27314598534530515, 0.01, 747, 0.30397185187568111},
        {Barrier::DownOut, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 0.0, 0.04943364523655579,
         0.27314598534530515, 0.012985838614515886, 747, 1.4378677391320085},
        {Barrier::DownOut, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 0.0, 0.04943364523655579,
         0.27314598534530515, 0.016, 747, 3.2549740062727869},
        {Barrier::DownOut, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 0.0, 0.04943364523655579,
         0.27314598534530515, 0.02, 747, 5.9549948957634315},
        {Barrier::DownOut, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 2.0, 0.04943364523655579,
         0.27314598534530515, 0.005, 747, 1.8223841335261903},
        {Barrier::DownOut, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 2.0, 0.04943364523655579,
         0.27314598534530515, 0.01, 747, 2.1180735128774331},
        {Barrier::DownOut, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 2.0, 0.04943364523655579,
         0.27314598534530515, 0.012985838614515886, 747, 3.220988434074213},
        {Barrier::DownOut, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 2.0, 0.04943364523655579,
         0.27314598534530515, 0.016, 747, 4.9884026997480601},
        {Barrier::DownOut, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 2.0, 0.04943364523655579,
         0.27314598534530515, 0.02, 747, 7.6145160525959926},
        {Barrier::DownIn, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 0.0, 0.04943364523655579,
         0.27314598534530515, 0.005, 747, 67.044217762067952},
        {Barrier::DownIn, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 0.0, 0.04943364523655579,
         0.27314598534530515, 0.01, 747, 66.740253523764222},
        {Barrier::DownIn, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 0.0, 0.04943364523655579,
         0.27314598534530515, 0.012985838614515886, 747, 65.606357636507894},
        {Barrier::DownIn, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 0.0, 0.04943364523655579,
         0.27314598534530515, 0.016, 747, 63.789251369367116},
        {Barrier::DownIn, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 0.0, 0.04943364523655579,
         0.27314598534530515, 0.02, 747, 61.089230479876471},
        {Barrier::DownIn, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 2.0, 0.04943364523655579,
         0.27314598534530515, 0.005, 747, 67.044217970160664},
        {Barrier::DownIn, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 2.0, 0.04943364523655579,
         0.27314598534530515, 0.01, 747, 66.74857193361007},
        {Barrier::DownIn, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 2.0, 0.04943364523655579,
         0.27314598534530515, 0.012985838614515886, 747, 65.645743358757572},
        {Barrier::DownIn, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 2.0, 0.04943364523655579,
         0.27314598534530515, 0.016, 747, 63.878505578488262},
        {Barrier::DownIn, Option::Put, 40.809474692328266, 100.0, 26.788905850262115, 2.0, 0.04943364523655579,
         0.27314598534530515, 0.02, 747, 61.252770544422279},
        {Barrier::UpOut, Option::Call, 40.809474692328266, 16.65413224663781, 62.168019626209784, 0.0,
         0.27314598534530515, 0.04943364523655579, 0.005, 747, 3.1070587183012954e-6},
        {Barrier::UpOut, Option::Call, 40.809474692328266, 16.65413224663781, 62.168019626209784, 0.0,
         0.27314598534530515, 0.04943364523655579, 0.01, 747, 0.12404931596300838},
        {Barrier::UpOut, Option::Call, 40.809474692328266, 16.65413224663781, 62.168019626209784, 0.0,
         0.27314598534530515, 0.04943364523655579, 0.016, 747, 1.32833779333176},
        {Barrier::UpOut, Option::Call, 40.809474692328266, 16.65413224663781, 62.168019626209784, 2.0,
         0.27314598534530515, 0.04943364523655579, 0.005, 747, 1.1962810151877336},
        {Barrier::UpOut, Option::Call, 40.809474692328266, 16.65413224663781, 62.168019626209784, 2.0,
         0.27314598534530515, 0.04943364523655579, 0.01, 747, 1.3148952890065159},
        {Barrier::UpOut, Option::Call, 40.809474692328266, 16.65413224663781, 62.168019626209784, 2.0,
         0.27314598534530515, 0.04943364523655579, 0.016, 747, 2.4662269334823813},
        {Barrier::UpIn, Option::Call, 40.809474692328266, 16.65413224663781, 62.168019626209784, 0.0,
         0.27314598534530515, 0.04943364523655579, 0.005, 747, 27.360393080280573},
        {Barrier::UpIn, Option::Call, 40.809474692328266, 16.65413224663781, 62.168019626209784, 0.0,
         0.27314598534530515, 0.04943364523655579, 0.01, 747, 27.236346871376283},
        {Barrier::UpIn, Option::Call, 40.809474692328266, 16.65413224663781, 62.168019626209784, 0.0,
         0.27314598534530515, 0.04943364523655579, 0.016, 747, 26.032058394007532},
        {Barrier::UpIn, Option::Call, 40.809474692328266, 16.65413224663781, 62.168019626209784, 2.0,
         0.27314598534530515, 0.04943364523655579, 0.005, 747, 27.360393217065653},
        {Barrier::UpIn, Option::Call, 40.809474692328266, 16.65413224663781, 62.168019626209784, 2.0,
         0.27314598534530515, 0.04943364523655579, 0.01, 747, 27.241833275759614},
        {Barrier::UpIn, Option::Call, 40.809474692328266, 16.65413224663781, 62.168019626209784, 2.0,
         0.27314598534530515, 0.04943364523655579, 0.016, 747, 26.09124741611036},
        {Barrier::DownOut, Option::Put, 100.0, 110.0, 95.12299001155453, 4.0, 0.03, 0.08, 1e-07, 365,
         3.8817863244756615},
        {Barrier::DownOut, Option::Call, 100.0, 90.0, 95.1234180659727, 4.0, 0.03, 0.08, 1e-06, 365,
         3.8817940920599493},
        {Barrier::UpOut, Option::Call, 100.0, 90.0, 105.2, 4.0, 0.08, 0.03, 1e-05, 365, 13.964082180053597},
        {Barrier::UpOut, Option::Put, 100.0, 110.0, 105.0, 4.0, 0.08, 0.03, 1e-05, 365, 3.6996199512480566},
    };

    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.type << " " << c.optionType << " at " << c.strike << ", barrier " << c.barrier
                                  << ", rebate " << c.rebate << ", volatility " << c.vol)
        {
            const auto process =
                ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(c.spot)),
                                                            Handle<YieldTermStructure>(flatRate(today, c.q, dc)),
                                                            Handle<YieldTermStructure>(flatRate(today, c.r, dc)),
                                                            Handle<BlackVolTermStructure>(flatVol(today, c.vol, dc)));
            BarrierOption option(c.type, c.barrier, c.rebate,
                                 ext::make_shared<PlainVanillaPayoff>(c.optionType, c.strike),
                                 ext::make_shared<EuropeanExercise>(today + c.days));
            option.setPricingEngine(ext::make_shared<AnalyticBarrierEngine>(process));
            // The error is relative to the price, but absolute for prices below 1.
            BOOST_CHECK_SMALL((option.NPV() - c.expected) / std::max(c.expected, Real(1.0)), 1.0e-10);
        }
    }
}

BOOST_AUTO_TEST_CASE(testZeroVolatility)
{
    BOOST_TEST_MESSAGE("Testing barrier options with zero volatility...");

    const DayCounter dc = Actual365Fixed();
    const Date today(11, February, 2018);
    Settings::instance().evaluationDate() = today;
    const Date maturity = today + Period(1, Years);

    const auto q = ext::make_shared<SimpleQuote>();
    const auto r = ext::make_shared<SimpleQuote>();
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, q, dc)),
        Handle<YieldTermStructure>(flatRate(today, r, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.0, dc)));
    const auto engine = ext::make_shared<AnalyticBarrierEngine>(process);

    // The underlying follows its forward.  A knock-out's rebate is paid when the forward
    // reaches the barrier, and a knock-in's at maturity.
    const struct
    {
        Real strike;
        Option::Type type;
        Real barrier;
        Barrier::Type barrierType;
        Real rebate;
        Rate r, q;
        Real expected;
    } cases[] = {
        {105.0, Option::Put, 107.0, Barrier::UpOut, 4.0, 0.03, 0.01, 2.891797647676558},  // not hit
        {105.0, Option::Put, 101.0, Barrier::UpOut, 4.0, 0.03, 0.01, 3.940741347366294},  // hit after 0.4975 years
        {100.0, Option::Call, 101.0, Barrier::UpIn, 4.0, 0.03, 0.0, 2.955446645149196},   // hit
        {105.0, Option::Call, 107.0, Barrier::UpIn, 4.0, 0.03, 0.0, 3.881782134194033},   // not hit
        {91.0, Option::Call, 93.0, Barrier::DownOut, 4.0, 0.01, 0.03, 6.950018483676519}, // not hit
        {101.0, Option::Put, 99.0, Barrier::DownOut, 4.0, 0.01, 0.03, 3.979949748426480}, // hit after 0.5025 years
        {100.0, Option::Put, 99.0, Barrier::DownIn, 4.0, 0.01, 0.04, 2.926039459684483},  // hit
        {91.0, Option::Call, 93.0, Barrier::DownIn, 4.0, 0.01, 0.04, 3.960199334996672},  // not hit
        {95.0, Option::Call, 100.0, Barrier::DownOut, 4.0, 0.03, 0.0, 4.0},               // spot on the barrier
    };

    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.barrierType << " " << c.type << " at " << c.strike << ", barrier " << c.barrier)
        {
            r->setValue(c.r);
            q->setValue(c.q);
            BarrierOption option(c.barrierType, c.barrier, c.rebate,
                                 ext::make_shared<PlainVanillaPayoff>(c.type, c.strike),
                                 ext::make_shared<EuropeanExercise>(maturity));
            option.setPricingEngine(engine);
            BOOST_CHECK_SMALL(option.NPV() - c.expected, 1.0e-10);
        }
    }
}

BOOST_AUTO_TEST_CASE(testRebateWithNegativeRates)
{
    BOOST_TEST_MESSAGE("Testing analytic barrier engine's rebate with negative rates...");

    // With mu = (r - q) / vol^2 - 1/2, a negative rate can make mu^2 + 2 r / vol^2 negative.  A
    // knock-out's rebate, paid when the barrier is hit, would then take N at complex arguments in
    // closed form, and the engine integrates the first-passage density instead.  The expected
    // values are that integral in 50-digit arithmetic.  The last four rows put mu^2 + 2 r / vol^2
    // at -1e-6 and 1e-6, either side of the switch.
    const struct
    {
        Barrier::Type barrierType;
        Option::Type type;
        Real barrier;
        Rate r, q;
        Volatility vol;
        Real rebateValue;
    } cases[] = {
        {Barrier::DownOut, Option::Call, 90.0, -0.03, -0.03, 0.2, 3.1799794784456705},
        {Barrier::DownOut, Option::Call, 90.0, -0.01, -0.01, 0.2, 3.1587521587603871},
        {Barrier::DownOut, Option::Call, 90.0, -0.03, -0.08, 0.2, 2.7817449916537169},
        {Barrier::DownOut, Option::Call, 90.0, -0.03, -0.03, 0.1, 1.5635311365304024},
        {Barrier::DownOut, Option::Put, 90.0, -0.03, -0.03, 0.2, 3.1799794784456705},
        {Barrier::UpOut, Option::Put, 110.0, -0.03, -0.03, 0.2, 3.0444087352893308},
        {Barrier::UpOut, Option::Call, 110.0, -0.03, -0.03, 0.2, 3.0444087352893308},
        {Barrier::DownOut, Option::Call, 100.0, -0.03, -0.03, 0.2, 5.0},
        {Barrier::DownOut, Option::Call, 90.0, -0.03, -0.03, 0.4898969687636779, 4.3729838350748418},
        {Barrier::UpOut, Option::Put, 110.0, -0.03, -0.03, 0.4898969687636779, 4.0319268244535495},
        {Barrier::DownOut, Option::Call, 90.0, -0.03, -0.03, 0.4898989283554721, 4.3729872064255521},
        {Barrier::UpOut, Option::Put, 110.0, -0.03, -0.03, 0.4898989283554721, 4.0319295914162751},
    };

    const DayCounter dc = Actual360();
    const Date today(15, October, 2026);
    Settings::instance().evaluationDate() = today;
    const Date maturity = today + 360;

    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.barrierType << " " << c.type << ", barrier " << c.barrier << ", r " << c.r << ", q " << c.q
                                         << ", volatility " << c.vol)
        {
            const auto process =
                ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                                                            Handle<YieldTermStructure>(flatRate(today, c.q, dc)),
                                                            Handle<YieldTermStructure>(flatRate(today, c.r, dc)),
                                                            Handle<BlackVolTermStructure>(flatVol(today, c.vol, dc)));
            const auto engine = ext::make_shared<AnalyticBarrierEngine>(process);
            const auto payoff = ext::make_shared<PlainVanillaPayoff>(c.type, 100.0);
            const auto exercise = ext::make_shared<EuropeanExercise>(maturity);

            BarrierOption withRebate(c.barrierType, c.barrier, 5.0, payoff, exercise);
            withRebate.setPricingEngine(engine);
            BarrierOption withoutRebate(c.barrierType, c.barrier, 0.0, payoff, exercise);
            withoutRebate.setPricingEngine(engine);
            const Real rebateValue = withRebate.NPV() - withoutRebate.NPV();
            BOOST_CHECK_SMALL(rebateValue - c.rebateValue, 1.0e-12);

            // The rebate is a cash-at-hit digital on the barrier.
            VanillaOption digital(ext::make_shared<CashOrNothingPayoff>(
                                      c.barrierType == Barrier::DownOut ? Option::Put : Option::Call, c.barrier, 5.0),
                                  ext::make_shared<AmericanExercise>(today, maturity));
            digital.setPricingEngine(ext::make_shared<AnalyticDigitalAmericanEngine>(process));
            BOOST_CHECK_SMALL(digital.NPV() - rebateValue, 1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testNegativeRebate)
{
    BOOST_TEST_MESSAGE("Testing barrier options with a negative rebate...");

    // AnalyticBarrierEngine paid a rebate only if it was positive, and the Derman-Kani lattice floored
    // its values next to the barrier at 0, so a negative rebate dropped out of the one and was partly
    // lost in the other (#241).  The rebate's part of the value, the value less the value without it,
    // is linear in the rebate, as the plain lattice, the Monte Carlo and finite-difference engines and
    // the double-barrier engines pay it, and as the engine's zero-variance branch did.

    const DayCounter dc = Actual365Fixed();
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const auto exercise = ext::make_shared<EuropeanExercise>(today + 365);
    const auto r = ext::make_shared<SimpleQuote>(0.05);
    const auto q = ext::make_shared<SimpleQuote>(0.0);
    const auto vol = ext::make_shared<SimpleQuote>(0.20);
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, q, dc)),
        Handle<YieldTermStructure>(flatRate(today, r, dc)), Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
    const auto analytic = ext::make_shared<AnalyticBarrierEngine>(process);

    const auto npv = [&](const ext::shared_ptr<PricingEngine>& engine, Barrier::Type type, Real barrier, Real rebate,
                         Option::Type optionType, Real strike)
    {
        BarrierOption option(type, barrier, rebate, ext::make_shared<PlainVanillaPayoff>(optionType, strike), exercise);
        option.setPricingEngine(engine);
        return option.NPV();
    };
    const auto rebatePart = [&](const ext::shared_ptr<PricingEngine>& engine, Barrier::Type type, Real barrier,
                                Real rebate, Option::Type optionType, Real strike)
    {
        return npv(engine, type, barrier, rebate, optionType, strike) -
               npv(engine, type, barrier, 0.0, optionType, strike);
    };

    const std::pair<Barrier::Type, Real> barriers[] = {
        {Barrier::UpOut, 120.0}, {Barrier::UpIn, 120.0}, {Barrier::DownOut, 85.0}, {Barrier::DownIn, 85.0}};

    // A rebate of -3 is worth minus a rebate of 3.  A call struck above an up-and-out barrier, and a
    // put struck below a down-and-out one, can pay only the rebate, so with -3 they're worth less than
    // nothing.  The parent gave the value without the rebate.
    for (Volatility v : {0.20, 0.01})
    {
        vol->setValue(v);
        for (const auto& [type, barrier] : barriers)
        {
            for (Option::Type optionType : {Option::Call, Option::Put})
            {
                for (Real strike : {80.0, 100.0, 130.0})
                {
                    BOOST_TEST_CONTEXT(type << " " << optionType << " at " << strike << ", barrier " << barrier
                                            << ", volatility " << v)
                    {
                        BOOST_CHECK_SMALL(rebatePart(analytic, type, barrier, -3.0, optionType, strike) +
                                              rebatePart(analytic, type, barrier, 3.0, optionType, strike),
                                          1.0e-12);
                    }
                }
            }
        }
    }

    // As the volatility falls, the value tends to the zero-variance branch's, which pays a negative
    // rebate: the parent's lost it at any positive volatility, and jumped by it at 0.  These are
    // testZeroVolatility's markets.  At a volatility of 1e-5, a variance of 1e-10, the knock-outs that
    // hit along the forward are within 7.6e-11 of the limit, as the hitting time's spread goes as the
    // volatility squared, and the others within rounding.
    {
        const struct
        {
            Real strike;
            Option::Type type;
            Real barrier;
            Barrier::Type barrierType;
            Rate r, q;
        } cases[] = {
            {105.0, Option::Put, 107.0, Barrier::UpOut, 0.03, 0.01},  // not hit
            {105.0, Option::Put, 101.0, Barrier::UpOut, 0.03, 0.01},  // hit after 0.4975 years
            {100.0, Option::Call, 101.0, Barrier::UpIn, 0.03, 0.0},   // hit
            {105.0, Option::Call, 107.0, Barrier::UpIn, 0.03, 0.0},   // not hit
            {91.0, Option::Call, 93.0, Barrier::DownOut, 0.01, 0.03}, // not hit
            {101.0, Option::Put, 99.0, Barrier::DownOut, 0.01, 0.03}, // hit after 0.5025 years
            {100.0, Option::Put, 99.0, Barrier::DownIn, 0.01, 0.04},  // hit
            {91.0, Option::Call, 93.0, Barrier::DownIn, 0.01, 0.04},  // not hit
        };
        for (const auto& c : cases)
        {
            BOOST_TEST_CONTEXT(c.barrierType << " " << c.type << " at " << c.strike << ", barrier " << c.barrier)
            {
                r->setValue(c.r);
                q->setValue(c.q);
                vol->setValue(0.0);
                const Real limit = npv(analytic, c.barrierType, c.barrier, -4.0, c.type, c.strike);
                vol->setValue(1.0e-5);
                BOOST_CHECK_SMALL(npv(analytic, c.barrierType, c.barrier, -4.0, c.type, c.strike) - limit, 1.0e-9);
            }
        }
    }

    // The lattices pay it as the closed form does.  At 2,000 steps the rebate's part is within 3e-4 of
    // the closed form's for both lattices here, as for a positive rebate.  The parent's Derman-Kani
    // lattice was 0.96 to 1.16 off for the knock-outs, and its closed form had no rebate at all.  The
    // part doesn't depend on the payoff.
    r->setValue(0.05);
    q->setValue(0.0);
    vol->setValue(0.20);
    const auto dermanKani =
        ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedDermanKaniBarrierOption>>(process, 2000);
    const auto plain =
        ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedBarrierOption>>(process, 2000);
    for (const auto& [type, barrier] : barriers)
    {
        BOOST_TEST_CONTEXT(type << " call at 100, barrier " << barrier)
        {
            const Real expected = rebatePart(analytic, type, barrier, -3.0, Option::Call, 100.0);
            BOOST_CHECK_SMALL(rebatePart(dermanKani, type, barrier, -3.0, Option::Call, 100.0) - expected, 1.0e-3);
            BOOST_CHECK_SMALL(rebatePart(plain, type, barrier, -3.0, Option::Call, 100.0) - expected, 1.0e-3);
        }
    }
}

BOOST_AUTO_TEST_CASE(testVannaVolgaLowVolatility)
{
    BOOST_TEST_MESSAGE("Testing Vanna/Volga barrier engine at low volatility...");

    // The engine weights its smile adjustment by lambda, the probability at the ATM volatility that
    // the barrier isn't touched, which has a term (B/S)^(2 mu / vol^2) N(y).  At low volatility,
    // with the drift toward the barrier, the power overflows while N(y) underflows, though their
    // product is finite.

    const DayCounter dc = Actual365Fixed();
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const auto exercise = ext::make_shared<EuropeanExercise>(today + 365);

    const auto spot = ext::make_shared<SimpleQuote>(100.0);
    const auto r = ext::make_shared<SimpleQuote>();
    const auto q = ext::make_shared<SimpleQuote>();
    const auto vol = ext::make_shared<SimpleQuote>();
    const Handle<YieldTermStructure> rTS(flatRate(today, r, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, q, dc));
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(spot), qTS, rTS, Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
    // A flat smile: the three quotes share the volatility.
    const Handle<DeltaVolQuote> atm(
        ext::make_shared<DeltaVolQuote>(Handle<Quote>(vol), DeltaVolQuote::Fwd, 1.0, DeltaVolQuote::AtmDeltaNeutral));
    const Handle<DeltaVolQuote> put25(
        ext::make_shared<DeltaVolQuote>(-0.25, Handle<Quote>(vol), 1.0, DeltaVolQuote::Fwd));
    const Handle<DeltaVolQuote> call25(
        ext::make_shared<DeltaVolQuote>(0.25, Handle<Quote>(vol), 1.0, DeltaVolQuote::Fwd));

    // On a flat smile the adjustment is 0, so a knock-out is AnalyticBarrierEngine's value, floored
    // at 0 and capped at the vanilla, and a knock-in is the vanilla less that.  The forward is 105.13
    // for r 5 % and 95.12 for q 5 %, so it crosses the barriers at 102 and 98.
    const struct
    {
        Barrier::Type type;
        Option::Type optionType;
        Real barrier;
        Rate r, q;
        Volatility vol;
    } cases[] = {
        {Barrier::UpOut, Option::Call, 120.0, 0.05, 0.0, 0.006},
        {Barrier::UpOut, Option::Call, 120.0, 0.05, 0.0, 0.005},
        {Barrier::UpOut, Option::Call, 102.0, 0.05, 0.0, 0.003},
        {Barrier::UpOut, Option::Call, 102.0, 0.05, 0.0, 0.001},
        {Barrier::DownOut, Option::Put, 98.0, 0.0, 0.05, 0.001},
        {Barrier::UpIn, Option::Call, 102.0, 0.05, 0.0, 0.001},
        {Barrier::UpOut, Option::Call, 102.0, 0.05, 0.0, 0.0001},
        {Barrier::DownIn, Option::Put, 98.0, 0.0, 0.05, 0.0001},
    };

    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.type << " " << c.optionType << " at 100, barrier " << c.barrier << ", r " << c.r << ", q "
                                  << c.q << ", volatility " << c.vol)
        {
            r->setValue(c.r);
            q->setValue(c.q);
            vol->setValue(c.vol);
            const auto payoff = ext::make_shared<PlainVanillaPayoff>(c.optionType, 100.0);
            VanillaOption vanilla(payoff, exercise);
            vanilla.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
            const bool up = c.type == Barrier::UpOut || c.type == Barrier::UpIn;
            BarrierOption knockOut(up ? Barrier::UpOut : Barrier::DownOut, c.barrier, 0.0, payoff, exercise);
            knockOut.setPricingEngine(ext::make_shared<AnalyticBarrierEngine>(process));
            const Real out = std::max(0.0, std::min(vanilla.NPV(), knockOut.NPV()));
            const Real expected = c.type == Barrier::UpOut || c.type == Barrier::DownOut ? out : vanilla.NPV() - out;

            for (bool adaptVanDelta : {false, true})
            {
                BarrierOption option(c.type, c.barrier, 0.0, payoff, exercise);
                option.setPricingEngine(ext::make_shared<VannaVolgaBarrierEngine>(
                    atm, put25, call25, Handle<Quote>(spot), rTS, qTS, adaptVanDelta, vanilla.NPV()));
                BOOST_CHECK_SMALL(option.NPV() - expected, 1.0e-12);
                const Real lambda = option.result<Real>("lambda");
                BOOST_CHECK_MESSAGE(lambda >= 0.0 && lambda <= 1.0, "lambda " << lambda << " outside [0, 1]");
            }
        }
    }

    // lambda itself, against the engine's formula in 60-digit arithmetic on the same inputs: an up
    // barrier with the drift up and a down barrier with the drift down, each at the forward, where
    // lambda tends to 1/2.  At 0.27 % the product is of normal numbers; at 0.268 % N(y) comes out
    // as 0 while the power is finite; below that the power overflows.  Through logarithms, the
    // exponent 2 mu ln(B/S) / vol^2, 5,000 at 0.1 %, cancels against ln N(y), so lambda's rounding
    // error scales with epsilon times the exponent, 1.1e-12 at 0.1 %.
    const struct
    {
        bool up;
        Volatility vol;
        Real expected;
    } lambdas[] = {
        {true, 0.005, 0.48109732597574618},   {true, 0.0027, 0.48977458364508357},
        {true, 0.00268, 0.48985021851101041}, {true, 0.0025, 0.49053103921877357},
        {true, 0.001, 0.49621042770794782},   {false, 0.005, 0.47910756647333016},
        {false, 0.0027, 0.48869822334144685}, {false, 0.00268, 0.48878181978734687},
        {false, 0.0025, 0.48953430595915891}, {false, 0.001, 0.49581152532636219},
    };
    for (const auto& c : lambdas)
    {
        BOOST_TEST_CONTEXT((c.up ? "up" : "down") << "-and-out at the forward, volatility " << c.vol)
        {
            r->setValue(c.up ? 0.05 : 0.0);
            q->setValue(c.up ? 0.0 : 0.05);
            vol->setValue(c.vol);
            // 100 exp(0.05) and 100 exp(-0.05), as doubles
            const Real barrier = c.up ? 105.12710963760242 : 95.1229424500714;
            BarrierOption option(c.up ? Barrier::UpOut : Barrier::DownOut, barrier, 0.0,
                                 ext::make_shared<PlainVanillaPayoff>(c.up ? Option::Call : Option::Put, 100.0),
                                 exercise);
            option.setPricingEngine(
                ext::make_shared<VannaVolgaBarrierEngine>(atm, put25, call25, Handle<Quote>(spot), rTS, qTS));
            option.NPV();
            BOOST_CHECK_SMALL(option.result<Real>("lambda") - c.expected, 1.0e-11);
        }
    }
}

BOOST_AUTO_TEST_CASE(testVannaVolgaRebate)
{
    BOOST_TEST_MESSAGE("Testing Vanna/Volga barrier engine's rebate...");

    // The engine priced the knock-out with the rebate, capped it at the vanilla, and priced a knock-in
    // as the vanilla less that (#221): a knock-in lost the knock-out's rebate and never took its own,
    // and a knock-out whose rebate lifts it above the vanilla was capped.  It now prices the knock-out
    // without the rebate, and adds the rebate's value at the ATM volatility, as AnalyticBarrierEngine
    // gives it.

    // On a flat smile the adjustment is 0, so the engine gives AnalyticBarrierEngine's values, rebate
    // included.  The curves are on Actual365Fixed, the volatility's day counter: on others
    // AnalyticBarrierEngine's drift depended on their day counters until #469, and until #211 the
    // engine took the vanilla to the quotes' maturity read on them.  The parent gave 8.0665, 2.3841, 0 and
    // 10.4506 here, against 10.9505, 2.3841, 2.3084 and 11.0247.
    {
        const DayCounter dc = Actual365Fixed();
        const Date today(10, November, 2026);
        Settings::instance().evaluationDate() = today;
        const auto exercise = ext::make_shared<EuropeanExercise>(today + 365);
        const auto spot = ext::make_shared<SimpleQuote>(100.0);
        const auto vol = ext::make_shared<SimpleQuote>(0.20);
        const Handle<YieldTermStructure> rTS(flatRate(today, 0.05, dc));
        const Handle<YieldTermStructure> qTS(flatRate(today, 0.0, dc));
        const auto analytic = ext::make_shared<AnalyticBarrierEngine>(ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(spot), qTS, rTS, Handle<BlackVolTermStructure>(flatVol(today, vol, dc))));
        const Handle<DeltaVolQuote> atm(ext::make_shared<DeltaVolQuote>(Handle<Quote>(vol), DeltaVolQuote::Fwd, 1.0,
                                                                        DeltaVolQuote::AtmDeltaNeutral));
        const Handle<DeltaVolQuote> put25(
            ext::make_shared<DeltaVolQuote>(-0.25, Handle<Quote>(vol), 1.0, DeltaVolQuote::Fwd));
        const Handle<DeltaVolQuote> call25(
            ext::make_shared<DeltaVolQuote>(0.25, Handle<Quote>(vol), 1.0, DeltaVolQuote::Fwd));
        const auto vannaVolga =
            ext::make_shared<VannaVolgaBarrierEngine>(atm, put25, call25, Handle<Quote>(spot), rTS, qTS);

        const std::pair<Barrier::Type, Real> options[] = {
            {Barrier::UpIn, 120.0}, {Barrier::UpOut, 120.0}, {Barrier::DownIn, 85.0}, {Barrier::DownOut, 85.0}};
        for (const auto& [type, barrier] : options)
        {
            BOOST_TEST_CONTEXT(type << " call at 100, barrier " << barrier << ", flat smile")
            {
                Real rebatePrice[2];
                for (Size i = 0; i < 2; ++i)
                {
                    const Real rebate = i == 0 ? 3.0 : -3.0;
                    BOOST_TEST_CONTEXT("rebate " << rebate)
                    {
                        BarrierOption option(type, barrier, rebate,
                                             ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), exercise);
                        option.setPricingEngine(analytic);
                        const Real expected = option.NPV();
                        option.setPricingEngine(vannaVolga);
                        BOOST_CHECK_CLOSE_FRACTION(option.NPV(), expected, 1.0e-12);
                        rebatePrice[i] = option.result<Real>("RebatePrice");
                    }
                }
                // A negative rebate is paid as AnalyticBarrierEngine pays it since #241: its part of the value is a
                // positive one's, negated.  The parent gave 0 for it, as AnalyticBarrierEngine did.
                BOOST_CHECK_SMALL(rebatePrice[0] + rebatePrice[1], 1.0e-13);
            }
        }
    }

    // On testVannaVolgaSimpleBarrierValues' market, but with the curves on Actual360: the exercise
    // date is then at 365/360 on them, and at 1, the quotes' maturity, on the volatility's
    // Actual365Fixed.  The rebate is AnalyticBarrierEngine's at the ATM volatility, to the exercise
    // date.
    {
        const DayCounter dc = Actual365Fixed();
        const Date today(10, November, 2026);
        Settings::instance().evaluationDate() = today;
        const auto exercise = ext::make_shared<EuropeanExercise>(today + 365);
        const Volatility atmVol = 0.08925;
        const Handle<Quote> spot(ext::make_shared<SimpleQuote>(1.30265));
        const Handle<DeltaVolQuote> atm(
            ext::make_shared<DeltaVolQuote>(Handle<Quote>(ext::make_shared<SimpleQuote>(atmVol)), DeltaVolQuote::Fwd,
                                            1.0, DeltaVolQuote::AtmDeltaNeutral));
        const Handle<DeltaVolQuote> put25(ext::make_shared<DeltaVolQuote>(
            -0.25, Handle<Quote>(ext::make_shared<SimpleQuote>(0.10087)), 1.0, DeltaVolQuote::Fwd));
        const Handle<DeltaVolQuote> call25(ext::make_shared<DeltaVolQuote>(
            0.25, Handle<Quote>(ext::make_shared<SimpleQuote>(0.08463)), 1.0, DeltaVolQuote::Fwd));
        const Handle<YieldTermStructure> rTS(flatRate(today, 0.0033871, Actual360())),
            qTS(flatRate(today, 0.0003541, Actual360()));
        const auto analytic = ext::make_shared<AnalyticBarrierEngine>(ext::make_shared<BlackScholesMertonProcess>(
            spot, qTS, rTS, Handle<BlackVolTermStructure>(flatVol(today, atmVol, dc))));
        const auto vannaVolga = ext::make_shared<VannaVolgaBarrierEngine>(atm, put25, call25, spot, rTS, qTS);

        const Real rebate = 0.01;
        const std::pair<Barrier::Type, Real> options[] = {
            {Barrier::UpIn, 1.5}, {Barrier::UpOut, 1.5}, {Barrier::DownIn, 1.1}, {Barrier::DownOut, 1.1}};
        for (const auto& [type, barrier] : options)
        {
            for (Real strike : {1.13321, 1.31179, 1.46047})
            {
                BOOST_TEST_CONTEXT(type << " call struck at " << strike << ", barrier " << barrier)
                {
                    const auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, strike);
                    BarrierOption with(type, barrier, rebate, payoff, exercise);
                    BarrierOption without(type, barrier, 0.0, payoff, exercise);
                    with.setPricingEngine(analytic);
                    without.setPricingEngine(analytic);
                    const Real expected = with.NPV() - without.NPV();
                    with.setPricingEngine(vannaVolga);
                    without.setPricingEngine(vannaVolga);
                    BOOST_CHECK_CLOSE_FRACTION(with.NPV() - without.NPV(), expected, 1.0e-12);
                    BOOST_CHECK_CLOSE_FRACTION(with.result<Real>("RebatePrice"), expected, 1.0e-12);
                }
            }
        }
    }
}


BOOST_AUTO_TEST_CASE(testVannaVolgaTimedToTheExerciseDate)
{
    BOOST_TEST_MESSAGE("Testing that the Vanna/Volga barrier engine times its smile adjustment to the exercise "
                       "date...");

    // The engine took its smile adjustment, the vanilla and the probability of no touch to the quotes' maturity, read
    // on each curve's day counter, and the barrier option to the exercise date (#211).  It now takes all of it to the
    // exercise date: each curve's discount factor to it, and the variance to it on the volatility's Actual365Fixed.  So
    // the vanilla is AnalyticEuropeanEngine's at the smile's volatility at the strike, markets whose curves count days
    // differently but discount alike give the same "VanillaPrice" and "lambda", and the price doesn't depend on the
    // quotes' maturity.  The parent's vanilla was up to 9.7e-4 off across the markets and 8.7e-4 off
    // AnalyticEuropeanEngine, relatively, and its price up to 3.5e-2 off across the quotes' maturities.  Since
    // AnalyticBarrierEngine takes the volatility and the foreign curve per year of the domestic curve's day counter
    // (#469), the markets give the same price too: to 1.3e-10, relatively.  It was up to 1.4e-3 off across them.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(1.30265));
    const Rate r = 0.0033871, q = 0.0003541;
    // Each curve at the rate that discounts on its day counter as the given one does on Actual365Fixed.
    const auto curve = [&](Rate rate, const DayCounter& dc)
    { return Handle<YieldTermStructure>(flatRate(today, rate / dc.yearFraction(today, today + 365), dc)); };
    const std::pair<DayCounter, DayCounter> markets[] = {{Actual365Fixed(), Actual365Fixed()},
                                                         {Actual360(), Actual365Fixed()},
                                                         {Actual365Fixed(), Actual360()},
                                                         {Actual360(), Actual360()}};
    // The smile, with the given maturity on its three quotes.
    const auto engine = [&](Time maturity, const Handle<YieldTermStructure>& rTS, const Handle<YieldTermStructure>& qTS)
    {
        const auto quote = [maturity](Real delta, Volatility vol)
        {
            const Handle<Quote> v(ext::make_shared<SimpleQuote>(vol));
            return Handle<DeltaVolQuote>(
                delta == 0.0 ?
                    ext::make_shared<DeltaVolQuote>(v, DeltaVolQuote::Fwd, maturity, DeltaVolQuote::AtmDeltaNeutral) :
                    ext::make_shared<DeltaVolQuote>(delta, v, maturity, DeltaVolQuote::Fwd));
        };
        return ext::make_shared<VannaVolgaBarrierEngine>(quote(0.0, 0.08925), quote(-0.25, 0.10087),
                                                         quote(0.25, 0.08463), spot, rTS, qTS);
    };
    const auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, 1.31179);

    for (Integer days : {365, 730})
    {
        const auto exercise = ext::make_shared<EuropeanExercise>(today + days);
        const Time t = days / 365.0; // the exercise date on the volatility's Actual365Fixed
        for (const auto& [type, barrier] : {std::pair{Barrier::UpOut, 1.5}, std::pair{Barrier::DownOut, 1.1}})
        {
            BarrierOption option(type, barrier, 0.0, payoff, exercise);
            option.setPricingEngine(engine(t, curve(r, Actual365Fixed()), curve(q, Actual365Fixed())));
            const Real vanilla = option.result<Real>("VanillaPrice"), lambda = option.result<Real>("lambda"),
                       price = option.NPV();
            for (const auto& [domestic, foreign] : markets)
            {
                BOOST_TEST_CONTEXT(type << " call, " << days << " days, the domestic curve on " << domestic.name()
                                        << " and the foreign on " << foreign.name())
                {
                    const Handle<YieldTermStructure> rTS = curve(r, domestic), qTS = curve(q, foreign);
                    option.setPricingEngine(engine(t, rTS, qTS));
                    const Real npv = option.NPV();
                    BOOST_CHECK_CLOSE_FRACTION(npv, price, 1.0e-8);
                    BOOST_CHECK_CLOSE_FRACTION(option.result<Real>("VanillaPrice"), vanilla, 1.0e-12);
                    BOOST_CHECK_CLOSE_FRACTION(option.result<Real>("lambda"), lambda, 1.0e-12);

                    EuropeanOption european(payoff, exercise);
                    european.setPricingEngine(
                        ext::make_shared<AnalyticEuropeanEngine>(ext::make_shared<BlackScholesMertonProcess>(
                            spot, qTS, rTS,
                            Handle<BlackVolTermStructure>(
                                flatVol(today, option.result<Real>("StrikeVol"), Actual365Fixed())))));
                    BOOST_CHECK_CLOSE_FRACTION(option.result<Real>("VanillaPrice"), european.NPV(), 1.0e-12);

                    // The quotes' maturity isn't read: the price is the same at an Actual360 curve's time to the
                    // exercise date, or at another expiry's.
                    for (Time maturity : {days / 360.0, 0.5})
                    {
                        option.setPricingEngine(engine(maturity, rTS, qTS));
                        BOOST_CHECK_EQUAL(option.NPV(), npv);
                    }
                }
            }
        }
    }

    // An option on its exercise date is priced only where the reference date's events are included.  The engine took
    // its smile over the quotes' maturity there, and priced an up-and-in call struck at 1.2, which can no longer knock
    // in, at 0.0192; it now refuses, as there's no time left for a smile to act over.
    Settings::instance().includeReferenceDateEvents() = true;
    for (Barrier::Type type : {Barrier::UpIn, Barrier::UpOut})
    {
        BarrierOption expiring(type, 1.5, 0.0, ext::make_shared<PlainVanillaPayoff>(Option::Call, 1.2),
                               ext::make_shared<EuropeanExercise>(today));
        expiring.setPricingEngine(engine(1.0, curve(r, Actual365Fixed()), curve(q, Actual365Fixed())));
        BOOST_CHECK_EXCEPTION(expiring.NPV(), Error, ExpectedErrorMessage("needs time to the exercise date"));
    }
}

BOOST_AUTO_TEST_CASE(testVannaVolgaInterpolation)
{
    BOOST_TEST_MESSAGE("Testing the Vanna/Volga interpolation's update and preconditions...");

    // update() appended the premia and vegas at the quotes without clearing them, and value() read the first three,
    // so after a second update() it paired the new ATM volatility with the first update's premia and vegas (#222).
    // Both engines build a new interpolation for each price, so they weren't affected.
    const Real spot = 100.0;
    const Time T = 1.0;
    const VannaVolga vannaVolga(spot, std::exp(-0.05), 1.0, T);
    const std::vector<Real> strikes = {90.0, 105.0, 120.0};
    std::vector<Real> vols = {0.25, 0.20, 0.22};
    Interpolation updated = vannaVolga.interpolate(strikes.begin(), strikes.end(), vols.begin());
    vols[0] = 0.35;
    vols[1] = 0.30;
    vols[2] = 0.32;
    updated.update();
    const Interpolation fresh = vannaVolga.interpolate(strikes.begin(), strikes.end(), vols.begin());
    for (Real k : {100.0, 110.0})
    {
        BOOST_TEST_CONTEXT("strike " << k)
        {
            BOOST_CHECK_EQUAL(updated(k), fresh(k));
        }
    }

    // value() weights each quote by the vega at the ATM volatility, and divides by the logs of the strikes' ratios.
    // At a zero ATM volatility, with two equal strikes, or with a strike so far from the forward that the vega there
    // underflows, it divided 0 by 0, and the implied volatility threw "option price (nan) must be non-negative".  The
    // interpolation now says why, when it's built.
    const VannaVolga atForward(spot, 1.0, 1.0, T);
    const auto valueAt100 = [&](const std::vector<Real>& k, const std::vector<Real>& v)
    { return atForward.interpolate(k.begin(), k.end(), v.begin())(100.0); };
    const auto saying = [](const std::string& text)
    { return [text](const Error& e) { return std::string(e.what()).find(text) != std::string::npos; }; };
    BOOST_CHECK_EXCEPTION(valueAt100({95.0, 100.0, 105.0}, {0.2, 0.0, 0.2}), Error, saying("positive ATM volatility"));
    BOOST_CHECK_EXCEPTION(valueAt100({95.0, 95.0, 105.0}, {0.2, 0.2, 0.2}), Error, saying("three distinct strikes"));
    // 99.5 is 50 ATM standard deviations from the forward
    BOOST_CHECK_EXCEPTION(valueAt100({99.5, 100.0, 100.5}, {0.0101, 0.0001, 0.0101}), Error,
                          saying("ATM standard deviations"));

    // Through the engine, at a zero ATM volatility on a flat smile.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<Quote> zero(ext::make_shared<SimpleQuote>(0.0));
    const Handle<DeltaVolQuote> atm(
        ext::make_shared<DeltaVolQuote>(zero, DeltaVolQuote::Fwd, 1.0, DeltaVolQuote::AtmDeltaNeutral));
    const Handle<DeltaVolQuote> put25(ext::make_shared<DeltaVolQuote>(-0.25, zero, 1.0, DeltaVolQuote::Fwd));
    const Handle<DeltaVolQuote> call25(ext::make_shared<DeltaVolQuote>(0.25, zero, 1.0, DeltaVolQuote::Fwd));
    BarrierOption option(Barrier::UpOut, 120.0, 0.0, ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                         ext::make_shared<EuropeanExercise>(today + 365));
    option.setPricingEngine(ext::make_shared<VannaVolgaBarrierEngine>(
        atm, put25, call25, Handle<Quote>(ext::make_shared<SimpleQuote>(spot)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc))));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, saying("positive ATM volatility"));
}

BOOST_AUTO_TEST_CASE(testVannaVolgaInterpolationSaysWhereItsMethodFails)
{
    BOOST_TEST_MESSAGE("Testing that the Vanna/Volga interpolation says why it can't price where its method fails...");

    // On a smile too steep or too skewed for the method, its call price leaves the bounds a call can take, and the
    // implied volatility threw with a message about the price: negative, below the intrinsic value ("negative Put price
    // ... implied by put-call parity") or above the discounted forward ("root not bracketed").  It now says that the
    // method doesn't hold, and where the quotes lie (#242).  Spot 100, r 5 %, q 0, a year, and the strikes of the
    // 25-delta put and call (forward delta) and the delta-neutral ATM strike.
    const Real spot = 100.0;
    const Time T = 1.0;
    const DiscountFactor dDiscount = std::exp(-0.05), fDiscount = 1.0;
    const auto valueOn = [&](Real atmVol, Real putVol, Real callVol, const auto& strikeFrom)
    {
        const BlackDeltaCalculator atm(Option::Call, DeltaVolQuote::Fwd, spot, dDiscount, fDiscount,
                                       atmVol * std::sqrt(T));
        const BlackDeltaCalculator put(Option::Put, DeltaVolQuote::Fwd, spot, dDiscount, fDiscount,
                                       putVol * std::sqrt(T));
        const BlackDeltaCalculator call(Option::Call, DeltaVolQuote::Fwd, spot, dDiscount, fDiscount,
                                        callVol * std::sqrt(T));
        const std::vector<Real> strikes = {put.strikeFromDelta(-0.25), atm.atmStrike(DeltaVolQuote::AtmDeltaNeutral),
                                           call.strikeFromDelta(0.25)};
        const std::vector<Real> vols = {putVol, atmVol, callVol};
        Interpolation smile =
            VannaVolga(spot, dDiscount, fDiscount, T).interpolate(strikes.begin(), strikes.end(), vols.begin());
        smile.enableExtrapolation();
        return smile(strikeFrom(strikes));
    };
    const auto midwayFromPutToAtm = [](const std::vector<Real>& k) { return 0.5 * (k[0] + k[1]); };
    const auto saying = [](const std::string& text)
    { return [text](const Error& e) { return std::string(e.what()).find(text) != std::string::npos; }; };

    // #242's table: ATM 0.05 % and 0.1 %, the wings 1 % above, midway between the put's strike and the ATM one.
    // The method's prices there are -5.95e+31 and 9.1e+06, against a discounted forward of 100.
    BOOST_CHECK_EXCEPTION(valueOn(0.0005, 0.0105, 0.0105, midwayFromPutToAtm), Error,
                          saying("doesn't hold for this smile"));
    BOOST_CHECK_EXCEPTION(valueOn(0.001, 0.011, 0.011, midwayFromPutToAtm), Error,
                          saying("doesn't hold for this smile"));
    // ATM 5 %, the wings at 20 %, at 99: the method's price is 4.16, below the intrinsic value, 5.83.
    BOOST_CHECK_EXCEPTION(valueOn(0.05, 0.20, 0.20, [](const std::vector<Real>&) { return 99.0; }), Error,
                          saying("doesn't hold for this smile"));
    // An ordinary skewed smile, ATM 10 %, the 25-delta put at 12.5 % and the call at 8.7 % (a risk reversal of
    // -3.8 % and a butterfly of 0.6 %): past the call's quote the method's volatility keeps falling, and at 125 its
    // call price is -0.037 (#291).
    BOOST_CHECK_EXCEPTION(valueOn(0.10, 0.125, 0.087, [](const std::vector<Real>&) { return 125.0; }), Error,
                          saying("doesn't hold for this smile"));
}

BOOST_AUTO_TEST_CASE(testBinomialEuropeanKeepsANegativePayoff)
{
    BOOST_TEST_MESSAGE("Testing that the binomial barrier engines keep a European payoff's negative part...");

    // A gap call pays S - K2 above its trigger, 100, so it's negative between the two, and a European holder can't
    // decline it.  The lattices floored the payoff at 0 at expiry, and gave 0 to 5.87 where these knock-outs are
    // worth -14.05 to 5.15 (#243).  The expected values are the call struck at the trigger less K2 - 100 barrier
    // digitals there, each digital from AnalyticBarrierEngine's calls by central differences at 0.02 and 0.01,
    // extrapolated; a knock-in and a knock-out add up to the vanilla gap call, AnalyticEuropeanEngine's.  Asked for
    // 1,000 steps, the engine takes 1,011 for the barrier at 120 and 1,023 for the one at 85.  At an odd number of
    // steps the trigger, at the spot, lies midway between two nodes at expiry: at the odd numbers of steps the engine
    // takes between 389 and 2,671, the knock-outs were within 0.013 and the sums within 0.005.  At an even number a
    // node lies on the trigger, where the payoff jumps, and at 1,082 steps they were 0.46 and 0.57 off until the
    // lattices counted the jump in proportion to where it falls among the nodes (#292).
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto european = ext::make_shared<EuropeanExercise>(today + 365);
    const auto american = ext::make_shared<AmericanExercise>(today, today + 365);
    const std::vector<std::pair<std::string, ext::shared_ptr<PricingEngine>>> engines = {
        {"plain", ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedBarrierOption>>(process, 1000)},
        {"Derman-Kani", ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedDermanKaniBarrierOption>>(
                            process, 1000)}};

    const struct
    {
        Barrier::Type knockOut, knockIn;
        Real barrier, secondStrike, expected, vanilla;
    } cases[] = {
        {Barrier::UpOut, Barrier::UpIn, 120.0, 110.0, -0.524392, 5.127335},
        {Barrier::DownOut, Barrier::DownIn, 85.0, 110.0, 5.148434, 5.127335},
        {Barrier::UpOut, Barrier::UpIn, 120.0, 150.0, -7.326220, -16.165657},
        {Barrier::DownOut, Barrier::DownIn, 85.0, 150.0, -14.054912, -16.165657},
    };
    for (const auto& [name, engine] : engines)
    {
        for (const auto& c : cases)
        {
            BOOST_TEST_CONTEXT(name << " lattice, " << c.knockOut << " at " << c.barrier << ", paying S - "
                                    << c.secondStrike)
            {
                const auto payoff = ext::make_shared<GapPayoff>(Option::Call, 100.0, c.secondStrike);
                BarrierOption knockOut(c.knockOut, c.barrier, 0.0, payoff, european);
                BarrierOption knockIn(c.knockIn, c.barrier, 0.0, payoff, european);
                knockOut.setPricingEngine(engine);
                knockIn.setPricingEngine(engine);
                BOOST_CHECK_SMALL(knockOut.NPV() - c.expected, 0.02);
                BOOST_CHECK_SMALL(knockOut.NPV() + knockIn.NPV() - c.vanilla, 0.005);
            }
        }

        // A cash-or-nothing call paying -10 is worth minus one paying 10: exactly on the plain lattice, while the
        // Derman-Kani one keeps, at expiry, the larger of its interpolated value and the payoff next to the barrier,
        // 3.6e-5 off here for the up-and-out.  The parent's were worth 0.
        const auto pays = ext::make_shared<CashOrNothingPayoff>(Option::Call, 100.0, 10.0);
        const auto owes = ext::make_shared<CashOrNothingPayoff>(Option::Call, 100.0, -10.0);
        for (const auto& [type, barrier] :
             {std::make_pair(Barrier::DownOut, 85.0), std::make_pair(Barrier::DownIn, 85.0),
              std::make_pair(Barrier::UpOut, 120.0), std::make_pair(Barrier::UpIn, 120.0)})
        {
            BOOST_TEST_CONTEXT(name << " lattice, " << type << " at " << barrier << ", cash or nothing")
            {
                BarrierOption paying(type, barrier, 0.0, pays, european);
                BarrierOption owing(type, barrier, 0.0, owes, european);
                paying.setPricingEngine(engine);
                owing.setPricingEngine(engine);
                BOOST_CHECK_GT(paying.NPV(), 0.5);
                BOOST_CHECK_SMALL(owing.NPV() + paying.NPV(), name == "plain" ? 1.0e-12 : 1.0e-4);
            }
        }

        // With American exercise the holder declines a negative payoff: up and out at 120, a gap call paying S - 150
        // is never worth exercising.
        BOOST_TEST_CONTEXT(name << " lattice, American")
        {
            BarrierOption option(Barrier::UpOut, 120.0, 0.0, ext::make_shared<GapPayoff>(Option::Call, 100.0, 150.0),
                                 american);
            option.setPricingEngine(engine);
            BOOST_CHECK_EQUAL(option.NPV(), 0.0);
        }
    }
}

BOOST_AUTO_TEST_CASE(testBinomialDigitalWhereverItsTriggerFalls)
{
    BOOST_TEST_MESSAGE("Testing that the binomial barrier engines count a payoff's jump wherever it falls among the "
                       "nodes...");

    // A payoff that jumps at its strike was valued at each node at expiry, so its jump counted in full at every node
    // past the trigger and not at all before it, wherever the trigger fell between two nodes.  Struck at the spot,
    // the trigger lies midway between two nodes at an odd number of steps and on a node at an even one, and at the
    // even numbers here the parent's knock-outs were 0.08 to 0.09 off for the cash-or-nothing options paying 10 and
    // for the gap calls, and 0.83 to 0.95 for the asset-or-nothing calls; knocked in, 0.02 to 0.03 and 0.19 to 0.30.
    // A supershare's or superfund's second strike, 110, falls anywhere among the nodes, and they were up to 0.075 and
    // 0.0083 off at either number.  The node whose cell holds a jump now takes the payoff's average over its cell
    // (#292).  Asked for 1,081 and 1,000 steps, the engine takes 1,082 and 1,011 for the barrier at 120; asked for
    // 1,103 and 1,000, 1,104 and 1,023 for the one at 85.  The payoffs are made of cash-or-nothing and asset-or-nothing
    // ones, and the knock-outs' values come from AnalyticBinaryBarrierEngine's paid at expiry; a knock-in and a
    // knock-out add up to the European option.  Each tolerance is about three times the largest error measured on
    // these lattices at these numbers of steps.
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto european = ext::make_shared<EuropeanExercise>(today + 365);
    const auto atExpiry = ext::make_shared<AmericanExercise>(today, today + 365, true);

    const auto cash = [](Option::Type type, Real strike)
    { return ext::make_shared<CashOrNothingPayoff>(type, strike, 1.0); };
    const auto asset = [](Real strike) { return ext::make_shared<AssetOrNothingPayoff>(Option::Call, strike); };
    struct Piece
    {
        Real weight;
        ext::shared_ptr<StrikedTypePayoff> payoff;
    };
    const struct
    {
        std::string name;
        ext::shared_ptr<StrikedTypePayoff> payoff;
        std::vector<Piece> pieces;
        Real tolerance;
    } cases[] = {
        {"cash-or-nothing call paying 10",
         ext::make_shared<CashOrNothingPayoff>(Option::Call, 100.0, 10.0),
         {{10.0, cash(Option::Call, 100.0)}},
         0.008},
        {"cash-or-nothing put paying 10",
         ext::make_shared<CashOrNothingPayoff>(Option::Put, 100.0, 10.0),
         {{10.0, cash(Option::Put, 100.0)}},
         0.0025},
        {"asset-or-nothing call", asset(100.0), {{1.0, asset(100.0)}}, 0.1},
        {"gap call paying S - 90",
         ext::make_shared<GapPayoff>(Option::Call, 100.0, 90.0),
         {{1.0, asset(100.0)}, {-90.0, cash(Option::Call, 100.0)}},
         0.02},
        {"supershare on [100, 110) paying 10",
         ext::make_shared<SuperSharePayoff>(100.0, 110.0, 10.0),
         {{10.0, cash(Option::Call, 100.0)}, {-10.0, cash(Option::Call, 110.0)}},
         0.006},
        {"superfund on [100, 110)",
         ext::make_shared<SuperFundPayoff>(100.0, 110.0),
         {{0.01, asset(100.0)}, {-0.01, asset(110.0)}},
         0.0006},
    };
    const struct
    {
        Barrier::Type knockOut, knockIn;
        Real barrier;
        Size evenAsked, oddAsked;
    } barriers[] = {{Barrier::UpOut, Barrier::UpIn, 120.0, 1081, 1000},
                    {Barrier::DownOut, Barrier::DownIn, 85.0, 1103, 1000}};

    for (const auto& b : barriers)
    {
        for (const auto& c : cases)
        {
            Real knockedOut = 0.0, europeanValue = 0.0;
            for (const auto& piece : c.pieces)
            {
                BarrierOption out(b.knockOut, b.barrier, 0.0, piece.payoff, atExpiry);
                out.setPricingEngine(ext::make_shared<AnalyticBinaryBarrierEngine>(process));
                knockedOut += piece.weight * out.NPV();
                VanillaOption all(piece.payoff, european);
                all.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
                europeanValue += piece.weight * all.NPV();
            }
            for (Size steps : {b.evenAsked, b.oddAsked})
            {
                const std::vector<std::pair<std::string, ext::shared_ptr<PricingEngine>>> engines = {
                    {"plain", ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedBarrierOption>>(
                                  process, steps)},
                    {"Derman-Kani",
                     ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedDermanKaniBarrierOption>>(
                         process, steps)}};
                for (const auto& [name, engine] : engines)
                {
                    BOOST_TEST_CONTEXT(name << " lattice asked for " << steps << " steps, " << c.name << ", barrier at "
                                            << b.barrier)
                    {
                        BarrierOption knockOut(b.knockOut, b.barrier, 0.0, c.payoff, european);
                        BarrierOption knockIn(b.knockIn, b.barrier, 0.0, c.payoff, european);
                        knockOut.setPricingEngine(engine);
                        knockIn.setPricingEngine(engine);
                        BOOST_CHECK_SMALL(knockOut.NPV() - knockedOut, c.tolerance);
                        BOOST_CHECK_SMALL(knockIn.NPV() - (europeanValue - knockedOut), c.tolerance);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBinomialDigitalOnTreesBuiltAroundTheStrike)
{
    BOOST_TEST_MESSAGE("Testing the binomial barrier engines' digitals on trees built around the strike...");

    // Leisen-Reimer and Joshi trees, and their extended versions, are built around the strike.  At an odd number of
    // steps, the number they're built for, the strike falls between two nodes at expiry and their probabilities price
    // the jump of a payoff that jumps there, so the lattices leave that jump at the nodes: here, at 101 steps, a
    // cash-or-nothing call paying 10 is within 2.8e-6 of its European value, where counting its jump in proportion put
    // it 4.5e-3 off (#292).  At an even number the trees take one step more, and so do the lattices (#472), so at 100
    // steps it prices as at 101; when the lattices took one step fewer than the trees, a node lay next to the strike
    // and they counted the jump in proportion, 9.6e-4 off, where #292's parent was 0.37 off.  A knock-out and a
    // knock-in on one lattice add up to its European option, so their sum checks the knock-in's European leg too.
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto european = ext::make_shared<EuropeanExercise>(today + 365);
    const auto payoff = ext::make_shared<CashOrNothingPayoff>(Option::Call, 100.0, 10.0);
    VanillaOption vanilla(payoff, european);
    vanilla.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
    const Real expected = vanilla.NPV();

    const auto check = [&](auto tree, const std::string& name)
    {
        using T = typename decltype(tree)::type;
        for (Size steps : {101, 100})
        {
            const std::vector<std::pair<std::string, ext::shared_ptr<PricingEngine>>> engines = {
                {"plain", ext::make_shared<BinomialBarrierEngine<T, DiscretizedBarrierOption>>(process, steps)},
                {"Derman-Kani",
                 ext::make_shared<BinomialBarrierEngine<T, DiscretizedDermanKaniBarrierOption>>(process, steps)}};
            for (const auto& [lattice, engine] : engines)
            {
                BOOST_TEST_CONTEXT(name << " tree, " << lattice << " lattice, " << steps << " steps")
                {
                    BarrierOption knockOut(Barrier::UpOut, 120.0, 0.0, payoff, european);
                    BarrierOption knockIn(Barrier::UpIn, 120.0, 0.0, payoff, european);
                    knockOut.setPricingEngine(engine);
                    knockIn.setPricingEngine(engine);
                    BOOST_CHECK_SMALL(knockOut.NPV() + knockIn.NPV() - expected, 1.0e-5);
                }
            }
        }
    };
    check(std::type_identity<LeisenReimer>(), "Leisen-Reimer");
    check(std::type_identity<Joshi4>(), "Joshi");
    check(std::type_identity<ExtendedLeisenReimer>(), "extended Leisen-Reimer");
    check(std::type_identity<ExtendedJoshi4>(), "extended Joshi");
}

BOOST_AUTO_TEST_CASE(testBinomialPayoffAtExpiryNodes)
{
    BOOST_TEST_MESSAGE("Testing the payoff the binomial lattices start a European option from...");

    // Nodes a tenth apart in the logarithm of the underlying, centred on 100: with five, the middle node's cell runs
    // from 0.05 below it to 0.05 above, and the end nodes' cells are as wide on their open side.  A payoff that jumps
    // inside a node's cell gives that node its average over the cell, each side of the jump valued at its midpoint
    // (#292).  On a tree built around the strike, at an odd number of steps, the jump at the strike stays at the nodes.
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto at = [](Real x) { return 100.0 * std::exp(x); };
    const auto nodes = [&](Size n)
    {
        Array grid(n);
        for (Size j = 0; j < n; ++j)
            grid[j] = at(0.1 * (Real(j) - 0.5 * (Real(n) - 1.0)));
        return grid;
    };
    const Array five = nodes(5), four = nodes(4);
    const BlackScholesLattice<CoxRossRubinstein> crr(ext::make_shared<CoxRossRubinstein>(process, 1.0, 4, 100.0), 0.05,
                                                     1.0, 4);
    const auto check = [](const std::string& what, const Lattice& lattice, const Payoff& payoff, const Array& grid,
                          const std::vector<Real>& expected)
    {
        BOOST_TEST_CONTEXT(what)
        {
            const Array values = detail::europeanPayoffAtNodes(payoff, lattice, grid);
            BOOST_REQUIRE_EQUAL(values.size(), expected.size());
            for (Size j = 0; j < values.size(); ++j)
                BOOST_CHECK_SMALL(values[j] - expected[j], 1.0e-12 * std::max(1.0, std::fabs(expected[j])));
        }
    };

    // a payoff that doesn't jump among the nodes takes its value at each node, to the bit
    for (const auto& payoff :
         std::vector<ext::shared_ptr<Payoff>>{ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                              ext::make_shared<CashOrNothingPayoff>(Option::Call, 0.0, 1.0)})
    {
        const Array values = detail::europeanPayoffAtNodes(*payoff, crr, five);
        for (Size j = 0; j < five.size(); ++j)
            BOOST_CHECK_EQUAL(values[j], (*payoff)(five[j]));
    }

    check("a jump inside the middle cell", crr, CashOrNothingPayoff(Option::Call, at(0.02), 1.0), five,
          {0.0, 0.0, 0.3, 1.0, 1.0});
    check("a jump on the middle node", crr, CashOrNothingPayoff(Option::Call, 100.0, 1.0), five,
          {0.0, 0.0, 0.5, 1.0, 1.0});
    check("a call's jump in the top node's cell, past the node", crr, CashOrNothingPayoff(Option::Call, at(0.23), 1.0),
          five, {0.0, 0.0, 0.0, 0.0, 0.2});
    check("a put's jump in the bottom node's cell, past the node", crr,
          CashOrNothingPayoff(Option::Put, at(-0.23), 1.0), five, {0.2, 0.0, 0.0, 0.0, 0.0});
    check("two jumps in one cell", crr, SuperSharePayoff(at(-0.03), at(0.02), 1.0), five, {0.0, 0.0, 0.5, 0.0, 0.0});
    check("two jumps in two cells", crr, SuperSharePayoff(at(0.02), at(0.13), 1.0), five, {0.0, 0.0, 0.3, 0.8, 0.0});
    check("an asset-or-nothing call", crr, AssetOrNothingPayoff(Option::Call, at(0.02)), five,
          {0.0, 0.0, 0.3 * at(0.035), five[3], five[4]});
    check("a jump inside a cell, at an odd number of steps", crr, CashOrNothingPayoff(Option::Call, at(0.02), 1.0),
          four, {0.0, 0.0, 0.8, 1.0});

    const auto aroundTheStrike = [&](auto tree, const std::string& name)
    {
        using T = typename decltype(tree)::type;
        const BlackScholesLattice<T> lattice(ext::make_shared<T>(process, 1.0, 3, 100.0), 0.05, 1.0, 3);
        check(name + ", odd number of steps", lattice, CashOrNothingPayoff(Option::Call, at(0.02), 1.0), four,
              {0.0, 0.0, 1.0, 1.0});
        check(name + ", odd number of steps, second strike", lattice, SuperSharePayoff(at(0.02), at(0.13), 1.0), four,
              {0.0, 0.0, 1.0, 0.3});
        check(name + ", even number of steps", lattice, CashOrNothingPayoff(Option::Call, at(0.02), 1.0), five,
              {0.0, 0.0, 0.3, 1.0, 1.0});
    };
    aroundTheStrike(std::type_identity<LeisenReimer>(), "Leisen-Reimer");
    aroundTheStrike(std::type_identity<Joshi4>(), "Joshi");
    aroundTheStrike(std::type_identity<ExtendedLeisenReimer>(), "extended Leisen-Reimer");
    aroundTheStrike(std::type_identity<ExtendedJoshi4>(), "extended Joshi");
}

BOOST_AUTO_TEST_CASE(testBinomialPayoffAtExpiryNodesInsideKnockOutBarriers)
{
    BOOST_TEST_MESSAGE("Testing the payoff the binomial lattices start a European knock-out from...");

    // The nodes of testBinomialPayoffAtExpiryNodes, a tenth apart in the logarithm of the underlying and centred on
    // 100, with knock-out barriers (#473).  A node at or past a barrier is knocked out and keeps the payoff at the
    // node.  A live node's cell stops at a barrier it reaches past, and where the barrier lies inside the cell of the
    // live node next to a knocked-out one, that cell weighs each point by its distance to the barrier: with the
    // barrier 0.03 above the middle node, its cell runs from 0.05 below the node to 0.03 above, and the part of it
    // past a jump 0.01 above the node weighs (0.02 / 0.08)^2 = 0.0625, where over the whole cell, evenly, it weighed
    // 0.4.  Every other cell weighs its points evenly, as without a barrier.
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto at = [](Real x) { return 100.0 * std::exp(x); };
    Array five(5);
    for (Size j = 0; j < 5; ++j)
        five[j] = at(0.1 * (Real(j) - 2.0));
    const BlackScholesLattice<CoxRossRubinstein> crr(ext::make_shared<CoxRossRubinstein>(process, 1.0, 4, 100.0), 0.05,
                                                     1.0, 4);
    const Real none = Null<Real>();
    const auto check =
        [&](const std::string& what, const Payoff& payoff, Real lower, Real upper, const std::vector<Real>& expected)
    {
        BOOST_TEST_CONTEXT(what)
        {
            const Array values = detail::europeanPayoffAtNodes(payoff, crr, five, lower, upper);
            BOOST_REQUIRE_EQUAL(values.size(), expected.size());
            for (Size j = 0; j < values.size(); ++j)
                BOOST_CHECK_SMALL(values[j] - expected[j], 1.0e-12 * std::max(1.0, std::fabs(expected[j])));
        }
    };
    const CashOrNothingPayoff callAbove(Option::Call, at(0.01), 1.0), putBelow(Option::Put, at(-0.01), 1.0);

    check("a call's jump inside the cell next to the upper barrier", callAbove, none, at(0.03),
          {0.0, 0.0, 0.0625, 1.0, 1.0});
    check("a put's jump inside the cell next to the lower barrier", putBelow, at(-0.03), none,
          {1.0, 1.0, 0.0625, 0.0, 0.0});
    // the product of the distances, (0.03 - x) (x + 0.03), over [0.01, 0.03] against [-0.03, 0.03]: 7/27
    check("a jump inside a cell between the two barriers", callAbove, at(-0.03), at(0.03),
          {0.0, 0.0, 7.0 / 27.0, 1.0, 1.0});
    check("a jump at the barrier", CashOrNothingPayoff(Option::Call, at(0.03), 1.0), none, at(0.03),
          {0.0, 0.0, 0.0, 1.0, 1.0});
    check("a jump past the barrier, inside the cell as it was", CashOrNothingPayoff(Option::Call, at(0.04), 1.0), none,
          at(0.03), {0.0, 0.0, 0.0, 1.0, 1.0});
    check("a put struck at the barrier, paying wherever the option survives",
          CashOrNothingPayoff(Option::Put, at(0.03), 1.0), none, at(0.03), {1.0, 1.0, 1.0, 0.0, 0.0});
    // the barrier past the cell's end: the cell keeps its even weight, 0.4 past the jump
    check("a barrier past the end of the cell next to it", callAbove, none, at(0.07), {0.0, 0.0, 0.4, 1.0, 1.0});
    // a node on the barrier is knocked out, and its cell's jump counts nowhere
    check("a node on the barrier", CashOrNothingPayoff(Option::Call, at(0.07), 1.0), none, five[3],
          {0.0, 0.0, 0.0, 1.0, 1.0});

    // a cell that isn't next to a knocked-out node is as without a barrier, to the bit
    for (Real strike : {at(-0.02), at(0.02), at(0.04)})
    {
        const CashOrNothingPayoff payoff(Option::Call, strike, 1.0);
        BOOST_CHECK_EQUAL(detail::europeanPayoffAtNodes(payoff, crr, five, at(-0.13), at(0.13))[2],
                          detail::europeanPayoffAtNodes(payoff, crr, five)[2]);
    }
    const CashOrNothingPayoff lowCall(Option::Call, at(-0.12), 1.0);
    BOOST_CHECK_EQUAL(detail::europeanPayoffAtNodes(lowCall, crr, five, none, at(0.13))[1],
                      detail::europeanPayoffAtNodes(lowCall, crr, five)[1]);
}

BOOST_AUTO_TEST_CASE(testBinomialKnockOutPaysNothingPastItsBarrier)
{
    BOOST_TEST_MESSAGE("Testing that the binomial knock-outs count no jump at or past their barrier...");

    // A cash-or-nothing call struck at or above an up-and-out barrier pays on no path that survives, and so does a put
    // struck at or below a down-and-out one: each is worth 0.  The cell of the live node next to the barrier reached
    // past it, so a jump there counted, and at 95 to 105 requested steps these came out at up to 0.048 (#473).  A put
    // struck at an up-and-out barrier, or a call struck at a down-and-out one, pays on every path that survives, as
    // one struck far past the barrier does, and on a tree that isn't built around the strike the two are priced on
    // the same lattice, so they agree to the bit; with the jump counted they didn't.  Leisen-Reimer and Joshi trees
    // are built around each option's own strike, so there the two are priced on different trees.
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto european = ext::make_shared<EuropeanExercise>(today + 365);
    const auto cash = [](Option::Type type, Real strike)
    { return ext::make_shared<CashOrNothingPayoff>(type, strike, 10.0); };

    const auto check = [&](auto tree, const std::string& name, bool builtAroundTheStrike)
    {
        using T = typename decltype(tree)::type;
        for (Size steps = 95; steps <= 105; ++steps)
        {
            const std::vector<std::pair<std::string, ext::shared_ptr<PricingEngine>>> engines = {
                {"plain", ext::make_shared<BinomialBarrierEngine<T, DiscretizedBarrierOption>>(process, steps)},
                {"Derman-Kani",
                 ext::make_shared<BinomialBarrierEngine<T, DiscretizedDermanKaniBarrierOption>>(process, steps)}};
            for (const auto& [lattice, engine] : engines)
            {
                const auto price =
                    [&](Barrier::Type type, Real barrier, const ext::shared_ptr<StrikedTypePayoff>& payoff)
                {
                    BarrierOption option(type, barrier, 0.0, payoff, european);
                    option.setPricingEngine(engine);
                    return option.NPV();
                };
                BOOST_TEST_CONTEXT(name << " tree, " << lattice << " lattice, " << steps << " steps")
                {
                    for (Real past : {0.0, 0.2, 0.5})
                    {
                        BOOST_CHECK_EQUAL(price(Barrier::UpOut, 120.0, cash(Option::Call, 120.0 + past)), 0.0);
                        BOOST_CHECK_EQUAL(price(Barrier::DownOut, 80.0, cash(Option::Put, 80.0 - past)), 0.0);
                    }
                    if (!builtAroundTheStrike)
                    {
                        BOOST_CHECK_EQUAL(price(Barrier::UpOut, 120.0, cash(Option::Put, 120.0)),
                                          price(Barrier::UpOut, 120.0, cash(Option::Put, 200.0)));
                        BOOST_CHECK_EQUAL(price(Barrier::DownOut, 80.0, cash(Option::Call, 80.0)),
                                          price(Barrier::DownOut, 80.0, cash(Option::Call, 40.0)));
                    }
                }
            }
        }
    };
    check(std::type_identity<CoxRossRubinstein>(), "Cox-Ross-Rubinstein", false);
    check(std::type_identity<JarrowRudd>(), "Jarrow-Rudd", false);
    check(std::type_identity<Tian>(), "Tian", false);
    check(std::type_identity<LeisenReimer>(), "Leisen-Reimer", true);
    check(std::type_identity<Joshi4>(), "Joshi", true);
}

BOOST_AUTO_TEST_CASE(testBinomialKnockOutWeighsTheCellAtItsBarrier)
{
    BOOST_TEST_MESSAGE("Testing the binomial knock-outs' payoff next to the barrier against analytic values...");

    // Cash-or-nothing options paying 10 that jump within about a node's spacing inside a knock-out barrier: calls
    // struck at 119.5 and 119 under an up-and-out barrier at 120, and puts struck at 80.5 and 81 over a down-and-out
    // one at 80.  On Cox-Ross-Rubinstein trees, Boyle and Lau's numbers of steps for i = 18 to 25 put level i of the
    // tree just past the barrier.  At expiry the nodes lie on every other level, the even ones at an even number of
    // steps and the odd ones at an odd number, so where level i holds no node the barrier lies inside the cell of the
    // live node below it, near the cell's end.  That cell now stops at the barrier and weighs each point by its
    // distance to it, and the options come out within 2e-4 of AnalyticBinaryBarrierEngine's values, 0.0011, 0.0045,
    // 0.0019 and 0.0074; when the cell reached past the barrier and took the probability as even across it, they came
    // out 0.0028 to 0.0066 above them (#473).  Where level i holds a node it's knocked out, and the paths that end
    // between the live node's cell and the barrier count at no node, as before.
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Real spot = 100.0, volatility = 0.20, maturity = 1.0;
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(spot)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)),
        Handle<BlackVolTermStructure>(flatVol(today, volatility, dc)));
    const auto european = ext::make_shared<EuropeanExercise>(today + 365);
    const auto atExpiry = ext::make_shared<AmericanExercise>(today, today + 365, true);

    const struct
    {
        Barrier::Type type;
        Real barrier;
        Option::Type optionType;
        std::vector<Real> strikes;
    } cases[] = {{Barrier::UpOut, 120.0, Option::Call, {119.5, 119.0}},
                 {Barrier::DownOut, 80.0, Option::Put, {80.5, 81.0}}};
    for (const auto& c : cases)
    {
        const Real divisor = std::pow(std::log(c.barrier > spot ? c.barrier / spot : spot / c.barrier), 2);
        for (Real strike : c.strikes)
        {
            const auto payoff = ext::make_shared<CashOrNothingPayoff>(c.optionType, strike, 10.0);
            BarrierOption expected(c.type, c.barrier, 0.0, payoff, atExpiry);
            expected.setPricingEngine(ext::make_shared<AnalyticBinaryBarrierEngine>(process));
            BarrierOption option(c.type, c.barrier, 0.0, payoff, european);
            for (Size i = 18; i <= 25; ++i)
            {
                const auto steps = Size((i * i * volatility * volatility * maturity) / divisor);
                if ((steps - i) % 2 == 0)
                    continue;
                // the engines take these numbers of steps as they are
                const std::vector<std::pair<std::string, ext::shared_ptr<PricingEngine>>> engines = {
                    {"plain", ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedBarrierOption>>(
                                  process, steps, steps)},
                    {"Derman-Kani",
                     ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedDermanKaniBarrierOption>>(
                         process, steps, steps)}};
                for (const auto& [lattice, engine] : engines)
                {
                    BOOST_TEST_CONTEXT(c.type << " at " << c.barrier << ", struck at " << strike << ", " << lattice
                                              << " lattice, " << steps << " steps")
                    {
                        option.setPricingEngine(engine);
                        BOOST_CHECK_SMALL(option.NPV() - expected.NPV(), 3.0e-4);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBinomialEvenStepsOnTreesBuiltAroundTheStrike)
{
    BOOST_TEST_MESSAGE("Testing the binomial barrier engine at an even number of steps on trees built around the "
                       "strike...");

    // As in EuropeanOptionTests' case of the same name: Leisen-Reimer and Joshi trees, and their extended versions,
    // take an odd number of steps, one more than an even number given, and so do the lattices, so an even number
    // prices as one more, to the bit, on both lattices (#472).
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.02, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto european = ext::make_shared<EuropeanExercise>(today + 365);
    const auto american = ext::make_shared<AmericanExercise>(today, today + 365);
    const auto vanilla = [](Option::Type type, Real strike)
    { return ext::make_shared<PlainVanillaPayoff>(type, strike); };
    const struct
    {
        std::string name;
        Barrier::Type type;
        Real barrier;
        ext::shared_ptr<StrikedTypePayoff> payoff;
        ext::shared_ptr<Exercise> exercise;
    } cases[] = {
        {"up-and-out call", Barrier::UpOut, 120.0, vanilla(Option::Call, 100.0), european},
        {"down-and-out put", Barrier::DownOut, 80.0, vanilla(Option::Put, 100.0), european},
        {"up-and-in call", Barrier::UpIn, 120.0, vanilla(Option::Call, 100.0), european},
        {"up-and-out cash-or-nothing call", Barrier::UpOut, 120.0,
         ext::make_shared<CashOrNothingPayoff>(Option::Call, 110.0, 10.0), european},
        {"American down-and-out put", Barrier::DownOut, 80.0, vanilla(Option::Put, 100.0), american},
    };

    const auto check = [&](auto tree, const std::string& name)
    {
        using T = typename decltype(tree)::type;
        for (Size steps : {10, 100})
        {
            const std::vector<std::pair<std::string, std::function<ext::shared_ptr<PricingEngine>(Size)>>> engines = {
                {"plain", [&](Size n)
                 { return ext::make_shared<BinomialBarrierEngine<T, DiscretizedBarrierOption>>(process, n); }},
                {"Derman-Kani", [&](Size n)
                 {
                     return ext::make_shared<BinomialBarrierEngine<T, DiscretizedDermanKaniBarrierOption>>(process, n);
                 }}};
            for (const auto& [lattice, engine] : engines)
            {
                for (const auto& c : cases)
                {
                    BOOST_TEST_CONTEXT(name << " tree, " << lattice << " lattice, " << steps << " steps, " << c.name)
                    {
                        BarrierOption even(c.type, c.barrier, 0.0, c.payoff, c.exercise);
                        BarrierOption odd(c.type, c.barrier, 0.0, c.payoff, c.exercise);
                        even.setPricingEngine(engine(steps));
                        odd.setPricingEngine(engine(steps + 1));
                        BOOST_CHECK_EQUAL(even.NPV(), odd.NPV());
                        BOOST_CHECK_EQUAL(even.delta(), odd.delta());
                        BOOST_CHECK_EQUAL(even.gamma(), odd.gamma());
                        BOOST_CHECK_EQUAL(even.theta(), odd.theta());
                    }
                }
            }
        }
    };
    check(std::type_identity<LeisenReimer>(), "Leisen-Reimer");
    check(std::type_identity<Joshi4>(), "Joshi");
    check(std::type_identity<ExtendedLeisenReimer>(), "extended Leisen-Reimer");
    check(std::type_identity<ExtendedJoshi4>(), "extended Joshi");
}

BOOST_AUTO_TEST_CASE(testBinomialAmericanKnockOutExercisedOnItsBarrier)
{
    BOOST_TEST_MESSAGE("Testing that the binomial barrier engine lets an American knock-out be exercised as the "
                       "barrier is reached...");

    // As in DoubleBarrierOptionTests' case of the same name: the value just inside the barrier tends to the better of
    // the rebate and exercising there, where both lattices took the rebate until #511.  On a Cox-Ross-Rubinstein tree,
    // which the engine takes at Boyle and Lau's numbers of steps, the plain lattice was 0.098 below an up-and-out call
    // struck at 100 at 120 and 0.27 below one at 110, and Derman and Kani's 0.15 and 0.28; they are within 0.0020.
    // The expected values solve the obstacle problem in ln S between 20 and the barrier by implicit steps, with the
    // exercise value projected after each, on 12,000 nodes at 16,000 and 32,000 steps, extrapolated; on 24,000 nodes
    // they move by 1.3e-7.  The last row is first exercisable half a year in, and before then the barrier pays the
    // rebate: solved so at 32,120 and 64,240 steps, extrapolated, the value moves by 3.6e-7 on 24,000 nodes, and the
    // lattices are within 0.0062 of it.  Each tolerance is about three times the largest error measured.
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto american = ext::make_shared<AmericanExercise>(today, today + 365);
    const auto later = ext::make_shared<AmericanExercise>(today + 182, today + 365);
    const std::vector<std::pair<std::string, ext::shared_ptr<PricingEngine>>> engines = {
        {"plain", ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedBarrierOption>>(process, 1000)},
        {"Derman-Kani", ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedDermanKaniBarrierOption>>(
                            process, 1000)}};
    const struct
    {
        Real barrier;
        bool fromHalfAYear;
        Real expected, tolerance;
    } cases[] = {{120.0, false, 9.22931429, 0.006}, {110.0, false, 6.79832188, 0.006}, {120.0, true, 4.80163738, 0.02}};
    for (const auto& [lattice, engine] : engines)
    {
        for (const auto& c : cases)
        {
            BOOST_TEST_CONTEXT(lattice << " lattice, up-and-out call struck at 100 at " << c.barrier
                                       << (c.fromHalfAYear ? ", exercisable from half a year in" : ""))
            {
                BarrierOption option(Barrier::UpOut, c.barrier, 0.0,
                                     ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                     c.fromHalfAYear ? later : american);
                option.setPricingEngine(engine);
                BOOST_CHECK_SMALL(option.NPV() - c.expected, c.tolerance);
            }
        }
    }

    // Derman and Kani's interpolation runs toward the plain lattice, whose barrier is in effect at the next node out,
    // and there a knocked-out node holds the better of the rebate and exercising at that node.  Boyle and Lau's numbers
    // of steps put that node within 0.01 of the barrier on a Cox-Ross-Rubinstein tree, so that it hardly matters there.
    // On a Jarrow-Rudd tree at 1,000 steps the lattice is within 0.0041 of both calls, and with that node at exercising
    // on the barrier it came out 0.057 and 0.13 below them.
    const auto jarrowRudd =
        ext::make_shared<BinomialBarrierEngine<JarrowRudd, DiscretizedDermanKaniBarrierOption>>(process, 1000);
    for (const auto& [barrier, expected] : {std::pair{120.0, 9.22931429}, std::pair{110.0, 6.79832188}})
    {
        BOOST_TEST_CONTEXT("Derman-Kani lattice on a Jarrow-Rudd tree, up-and-out call struck at 100 at " << barrier)
        {
            BarrierOption option(Barrier::UpOut, barrier, 0.0,
                                 ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), american);
            option.setPricingEngine(jarrowRudd);
            BOOST_CHECK_SMALL(option.NPV() - expected, 0.012);
        }
    }

    // At the first exercise time, where that is after today, a knocked-out node holds the mean of the rebate and
    // exercising on the barrier, so that the window opens on the barrier with the exercise inside it.  At 1,050 steps
    // the engine takes Boyle and Lau's 1,082, which put a node just past the barrier, at 120.01, at every even step,
    // and a first exercise date on day 181, 182 or 184 falls on step 537, 540 or 545: only day 182's step has one
    // there.  With no rebate and with a rebate of 10, its price lies on the line through the other two, in steps,
    // within 8.4e-5; with the rebate alone or exercising alone there, the window would open on the barrier a step late
    // or early, and with no rebate the price would be 0.0093 below the line or 0.0091 above it.
    const std::vector<std::pair<std::string, ext::shared_ptr<PricingEngine>>> finerEngines = {
        {"plain", ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedBarrierOption>>(process, 1050)},
        {"Derman-Kani", ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedDermanKaniBarrierOption>>(
                            process, 1050)}};
    for (const auto& [lattice, engine] : finerEngines)
    {
        for (Real rebate : {0.0, 10.0})
        {
            BOOST_TEST_CONTEXT(lattice << " lattice, up-and-out call struck at 100 at 120 with a rebate of " << rebate
                                       << ", first exercisable on day 182")
            {
                const auto price = [&](Integer day)
                {
                    BarrierOption option(Barrier::UpOut, 120.0, rebate,
                                         ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                         ext::make_shared<AmericanExercise>(today + day, today + 365));
                    option.setPricingEngine(engine);
                    return option.NPV();
                };
                const Real before = price(181), on = price(182), after = price(184);
                BOOST_CHECK_SMALL(on - (before + (540.0 - 537.0) / (545.0 - 537.0) * (after - before)), 3e-4);
            }
        }
    }

    // Only an American knock-out is exercised on its barrier: knockOutExerciseShare() is 0 for every other barrier type
    // and exercise.  A knock-in can't be exercised before it knocks in, and once it has, a call on a stock paying no
    // dividends isn't exercised early, so an American down-and-in or up-and-in call is worth the European one.  So is a
    // Bermudan up-and-out call struck at the spot and exercisable today and at expiry, since exercising today pays
    // nothing.  On both lattices, with no rebate and with a rebate of 3, each prices as the European one to the bit;
    // the checks allow 1e-12.
    const auto european = ext::make_shared<EuropeanExercise>(today + 365);
    const auto todayAndExpiry = ext::make_shared<BermudanExercise>(std::vector<Date>{today, today + 365});
    for (const auto& [lattice, engine] : engines)
    {
        for (Real rebate : {0.0, 3.0})
        {
            BOOST_TEST_CONTEXT(lattice << " lattice, calls struck at 100 with a rebate of " << rebate)
            {
                const auto price = [&](Barrier::Type type, Real barrier, const ext::shared_ptr<Exercise>& exercise)
                {
                    BarrierOption option(type, barrier, rebate,
                                         ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), exercise);
                    option.setPricingEngine(engine);
                    return option.NPV();
                };
                BOOST_CHECK_SMALL(price(Barrier::DownIn, 80.0, american) - price(Barrier::DownIn, 80.0, european),
                                  1e-12);
                BOOST_CHECK_SMALL(price(Barrier::UpIn, 120.0, american) - price(Barrier::UpIn, 120.0, european), 1e-12);
                BOOST_CHECK_SMALL(price(Barrier::UpOut, 120.0, todayAndExpiry) - price(Barrier::UpOut, 120.0, european),
                                  1e-12);
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
