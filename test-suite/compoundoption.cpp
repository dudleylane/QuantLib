/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2009 Dimitri Reiswich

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
#include <ql/instruments/compoundoption.hpp>
#include <ql/instruments/europeanoption.hpp>
#include <ql/pricingengines/exotic/analyticcompoundoptionengine.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanengine.hpp>
#include <ql/quotes/simplequote.hpp>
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
#include <ql/utilities/dataformatters.hpp>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(CompoundOptionTests)

#undef REPORT_FAILURE
#define REPORT_FAILURE(greekName, payoffM, payoffD, exerciseM, exerciseD, s, q, r, today, v, expected, calculated, \
                       error, tolerance)                                                                           \
    BOOST_FAIL("\nmother option type:   "                                                                          \
               << payoffM->optionType() << "\ndaughter option type: " << payoffD->optionType()                     \
               << "\nspot value:           " << s << "\nstrike mother:        " << payoffM->strike()               \
               << "\nstrike daughter:      " << payoffD->strike() << "\ndividend yield:       " << io::rate(q)     \
               << "\nrisk-free rate:       " << io::rate(r) << "\nreference date:       " << today                 \
               << "\nmaturity mother:      " << exerciseM->lastDate() << "\nmaturity daughter:    "                \
               << exerciseD->lastDate() << "\nvolatility:           " << io::volatility(v) << "\n  expected "      \
               << greekName << ": " << expected << "\ncalculated " << greekName << ": " << calculated              \
               << "\nerror:                " << error << "\ntolerance:            " << tolerance);

struct CompoundOptionData
{
    Option::Type typeMother;
    Option::Type typeDaughter;
    Real strikeMother;
    Real strikeDaughter;
    Real s;         // spot
    Rate q;         // dividend
    Rate r;         // risk-free rate
    Time tMother;   // time to maturity
    Time tDaughter; // time to maturity
    Volatility v;   // volatility
    Real npv;       // expected result
    Real tol;       // tolerance
    Real delta;
    Real gamma;
    Real vega;
    Real theta;
};


BOOST_AUTO_TEST_CASE(testPutCallParity)
{

    BOOST_TEST_MESSAGE("Testing compound-option put-call parity...");

    // Test Put Call Parity for compound options.
    // Formula taken from: "Foreign Exchange Risk", Wystup, Risk 2002
    // Page 81, Equation 9.5


    CompoundOptionData values[] = {
        // type Mother, typeDaughter, strike Mother, strike Daughter,  spot,    q,    r,    t Mother, t Daughter,  vol
        {Option::Put, Option::Call, 50.0, 520.0, 500.0, 0.03, 0.08, 0.25, 0.5, 0.35},
        {Option::Call, Option::Call, 50.0, 520.0, 500.0, 0.03, 0.08, 0.25, 0.5, 0.35},
        {Option::Call, Option::Put, 50.0, 520.0, 500.0, 0.03, 0.08, 0.25, 0.5, 0.35},
        {Option::Call, Option::Call, 0.05, 1.14, 1.20, 0.0, 0.01, 0.5, 2.0, 0.11},
        {Option::Call, Option::Put, 0.05, 1.14, 1.20, 0.0, 0.01, 0.5, 2.0, 0.11},
        {Option::Call, Option::Call, 10.0, 122.0, 120.0, 0.06, 0.02, 0.1, 0.7, 0.22},
        {Option::Call, Option::Put, 10.0, 122.0, 120.0, 0.06, 0.02, 0.1, 0.7, 0.22},
        {Option::Call, Option::Call, 0.4, 8.2, 8.0, 0.05, 0.00, 2.0, 3.0, 0.08},
        {Option::Call, Option::Put, 0.4, 8.2, 8.0, 0.05, 0.00, 2.0, 3.0, 0.08},
        {Option::Call, Option::Call, 0.02, 1.6, 1.6, 0.013, 0.022, 0.45, 0.5, 0.17},
        {Option::Call, Option::Put, 0.02, 1.6, 1.6, 0.013, 0.022, 0.45, 0.5, 0.17},
    };

    Calendar calendar = TARGET();

    DayCounter dc = Actual360();
    Date todaysDate = Settings::instance().evaluationDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));

    ext::shared_ptr<YieldTermStructure> rTS(new FlatForward(0, NullCalendar(), Handle<Quote>(rRate), dc));

    ext::shared_ptr<YieldTermStructure> qTS(new FlatForward(0, NullCalendar(), Handle<Quote>(qRate), dc));

    ext::shared_ptr<BlackVolTermStructure> volTS(
        new BlackConstantVol(todaysDate, NullCalendar(), Handle<Quote>(vol), dc));

    for (auto& value : values)
    {

        ext::shared_ptr<StrikedTypePayoff> payoffMotherCall(new PlainVanillaPayoff(Option::Call, value.strikeMother));

        ext::shared_ptr<StrikedTypePayoff> payoffMotherPut(new PlainVanillaPayoff(Option::Put, value.strikeMother));

        ext::shared_ptr<StrikedTypePayoff> payoffDaughter(
            new PlainVanillaPayoff(value.typeDaughter, value.strikeDaughter));

        Date matDateMom = todaysDate + timeToDays(value.tMother);
        Date matDateDaughter = todaysDate + timeToDays(value.tDaughter);

        ext::shared_ptr<Exercise> exerciseCompound(new EuropeanExercise(matDateMom));
        ext::shared_ptr<Exercise> exerciseDaughter(new EuropeanExercise(matDateDaughter));

        spot->setValue(value.s);
        qRate->setValue(value.q);
        rRate->setValue(value.r);
        vol->setValue(value.v);

        CompoundOption compoundOptionCall(payoffMotherCall, exerciseCompound, payoffDaughter, exerciseDaughter);

        CompoundOption compoundOptionPut(payoffMotherPut, exerciseCompound, payoffDaughter, exerciseDaughter);

        VanillaOption vanillaOption(EuropeanOption(payoffDaughter, exerciseDaughter));

        ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
            new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));


        ext::shared_ptr<PricingEngine> engineCompound(new AnalyticCompoundOptionEngine(stochProcess));

        ext::shared_ptr<PricingEngine> engineEuropean(new AnalyticEuropeanEngine(stochProcess));

        compoundOptionCall.setPricingEngine(engineCompound);
        compoundOptionPut.setPricingEngine(engineCompound);
        vanillaOption.setPricingEngine(engineEuropean);

        Real discFact = rTS->discount(matDateMom);
        Real discStrike = value.strikeMother * discFact;

        Real calculated = compoundOptionCall.NPV() + discStrike - compoundOptionPut.NPV() - vanillaOption.NPV();

        Real expected = 0.0;
        Real error = std::abs(calculated - expected);
        Real tolerance = 1.0e-8;

        if (error > tolerance)
        {
            REPORT_FAILURE("put call parity", payoffMotherCall, payoffDaughter, exerciseCompound, exerciseDaughter,
                           value.s, value.q, value.r, todaysDate, value.v, value.delta, calculated, error, tolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testValues)
{

    BOOST_TEST_MESSAGE("Testing compound-option values and greeks...");

    CompoundOptionData values[] = {
        // type Mother, typeDaughter, strike Mother, strike Daughter,  spot,    q,    r,    t Mother, t Daughter,  vol,
        // value,    tol, delta, gamma, vega, theta
        // Tolerance is taken to be pretty high with 1.0e-3, since the price/theta is very sensitive with respect to
        // the implementation of the bivariate normal - which differs in the various implementations.
        // Option Value Taken from Haug 2007, Greeks from www.sitmo.com
        {Option::Put, Option::Call, 50.0, 520.0, 500.0, 0.03, 0.08, 0.25, 0.5, 0.35, 21.1965, 1.0e-3, -0.1966, 0.0007,
         -32.1241, -3.3837},
        //*********************************************************
        // Option Values and Greeks taken from www.sitmo.com
        {Option::Call, Option::Call, 50.0, 520.0, 500.0, 0.03, 0.08, 0.25, 0.5, 0.35, 17.5945, 1.0e-3, 0.3219, 0.0038,
         106.5185, -65.1614},
        {Option::Call, Option::Put, 50.0, 520.0, 500.0, 0.03, 0.08, 0.25, 0.5, 0.35, 18.7128, 1.0e-3, -0.2906, 0.0036,
         103.3856, -46.6982},
        {Option::Put, Option::Put, 50.0, 520.0, 500.0, 0.03, 0.08, 0.25, 0.5, 0.35, 15.2601, 1.0e-3, 0.1760, 0.0005,
         -35.2570, -10.1126},
        // type Mother, typeDaughter, strike Mother, strike Daughter,  spot,    q,    r,    t Mother, t Daughter,  vol,
        // value,    tol, delta, gamma, vega, theta
        {Option::Call, Option::Call, 0.05, 1.14, 1.20, 0.0, 0.01, 0.5, 2.0, 0.11, 0.0729, 1.0e-3, 0.6614, 2.5762,
         0.5812, -0.0297},
        {Option::Call, Option::Put, 0.05, 1.14, 1.20, 0.0, 0.01, 0.5, 2.0, 0.11, 0.0074, 1.0e-3, -0.1334, 1.9681,
         0.2933, -0.0155},
        {Option::Put, Option::Call, 0.05, 1.14, 1.20, 0.0, 0.01, 0.5, 2.0, 0.11, 0.0021, 1.0e-3, -0.0426, 0.7252,
         -0.0052, -0.0058},
        {Option::Put, Option::Put, 0.05, 1.14, 1.20, 0.0, 0.01, 0.5, 2.0, 0.11, 0.0192, 1.0e-3, 0.1626, 0.1171, -0.2931,
         -0.0028},
        // type Mother, typeDaughter, strike Mother, strike Daughter,  spot,    q,    r,    t Mother, t Daughter,  vol,
        // value,    tol, delta, gamma, vega, theta
        {Option::Call, Option::Call, 10.0, 122.0, 120.0, 0.06, 0.02, 0.1, 0.7, 0.22, 0.4419, 1.0e-3, 0.1049, 0.0195,
         11.3368, -6.2871},
        {Option::Call, Option::Put, 10.0, 122.0, 120.0, 0.06, 0.02, 0.1, 0.7, 0.22, 2.6112, 1.0e-3, -0.3618, 0.0337,
         28.4843, -13.4124},
        {Option::Put, Option::Call, 10.0, 122.0, 120.0, 0.06, 0.02, 0.1, 0.7, 0.22, 4.1616, 1.0e-3, -0.3174, 0.0024,
         -26.6403, -2.2720},
        {Option::Put, Option::Put, 10.0, 122.0, 120.0, 0.06, 0.02, 0.1, 0.7, 0.22, 1.0914, 1.0e-3, 0.1748, 0.0165,
         -9.4928, -4.8995},
        //*********************************************************
        //*********************************************************
        // Option Values and Greeks taken from mathfinance VBA implementation
        // type Mother, typeDaughter, strike Mother, strike Daughter,  spot,    q,    r,    t Mother, t Daughter,  vol,
        // value,    tol, delta, gamma, vega, theta
        {Option::Call, Option::Call, 0.4, 8.2, 8.0, 0.05, 0.00, 2.0, 3.0, 0.08, 0.0099, 1.0e-3, 0.0285, 0.0688, 0.7764,
         -0.0027},
        {Option::Call, Option::Put, 0.4, 8.2, 8.0, 0.05, 0.00, 2.0, 3.0, 0.08, 0.9826, 1.0e-3, -0.7224, 0.2158, 2.7279,
         -0.3332},
        {Option::Put, Option::Call, 0.4, 8.2, 8.0, 0.05, 0.00, 2.0, 3.0, 0.08, 0.3585, 1.0e-3, -0.0720, -0.0835,
         -1.5633, -0.0117},
        {Option::Put, Option::Put, 0.4, 8.2, 8.0, 0.05, 0.00, 2.0, 3.0, 0.08, 0.0168, 1.0e-3, 0.0378, 0.0635, 0.3882,
         0.0021},
        // type Mother, typeDaughter, strike Mother, strike Daughter,  spot,    q,    r,    t Mother, t Daughter,  vol,
        // value,    tol, delta, gamma, vega, theta
        {Option::Call, Option::Call, 0.02, 1.6, 1.6, 0.013, 0.022, 0.45, 0.5, 0.17, 0.0680, 1.0e-3, 0.4937, 2.1271,
         0.4418, -0.0843},
        {Option::Call, Option::Put, 0.02, 1.6, 1.6, 0.013, 0.022, 0.45, 0.5, 0.17, 0.0605, 1.0e-3, -0.4169, 2.0836,
         0.4330, -0.0697},
        {Option::Put, Option::Call, 0.02, 1.6, 1.6, 0.013, 0.022, 0.45, 0.5, 0.17, 0.0081, 1.0e-3, -0.0417, 0.0761,
         -0.0045, -0.0020},
        {Option::Put, Option::Put, 0.02, 1.6, 1.6, 0.013, 0.022, 0.45, 0.5, 0.17, 0.0078, 1.0e-3, 0.0413, 0.0326,
         -0.0133, -0.0016}};

    Calendar calendar = TARGET();

    DayCounter dc = Actual360();
    Date todaysDate = Settings::instance().evaluationDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));

    ext::shared_ptr<YieldTermStructure> rTS(new FlatForward(0, NullCalendar(), Handle<Quote>(rRate), dc));

    ext::shared_ptr<YieldTermStructure> qTS(new FlatForward(0, NullCalendar(), Handle<Quote>(qRate), dc));

    ext::shared_ptr<BlackVolTermStructure> volTS(
        new BlackConstantVol(todaysDate, NullCalendar(), Handle<Quote>(vol), dc));

    for (auto& value : values)
    {

        ext::shared_ptr<StrikedTypePayoff> payoffMother(new PlainVanillaPayoff(value.typeMother, value.strikeMother));

        ext::shared_ptr<StrikedTypePayoff> payoffDaughter(
            new PlainVanillaPayoff(value.typeDaughter, value.strikeDaughter));

        Date matDateMom = todaysDate + timeToDays(value.tMother);
        Date matDateDaughter = todaysDate + timeToDays(value.tDaughter);

        ext::shared_ptr<Exercise> exerciseMother(new EuropeanExercise(matDateMom));
        ext::shared_ptr<Exercise> exerciseDaughter(new EuropeanExercise(matDateDaughter));

        spot->setValue(value.s);
        qRate->setValue(value.q);
        rRate->setValue(value.r);
        vol->setValue(value.v);

        CompoundOption compoundOption(payoffMother, exerciseMother, payoffDaughter, exerciseDaughter);

        ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
            new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

        ext::shared_ptr<PricingEngine> engineCompound(new AnalyticCompoundOptionEngine(stochProcess));

        compoundOption.setPricingEngine(engineCompound);

        Real calculated = compoundOption.NPV();
        Real error = std::fabs(calculated - value.npv); //-values[i].npv
        Real tolerance = value.tol;

        if (error > tolerance)
        {
            REPORT_FAILURE("value", payoffMother, payoffDaughter, exerciseMother, exerciseDaughter, value.s, value.q,
                           value.r, todaysDate, value.v, value.npv, calculated, error, tolerance);
        }

        calculated = compoundOption.delta();
        error = std::fabs(calculated - value.delta);
        tolerance = value.tol;

        if (error > tolerance)
        {
            REPORT_FAILURE("delta", payoffMother, payoffDaughter, exerciseMother, exerciseDaughter, value.s, value.q,
                           value.r, todaysDate, value.v, value.delta, calculated, error, tolerance);
        }

        calculated = compoundOption.gamma();
        error = std::fabs(calculated - value.gamma);
        tolerance = value.tol;

        if (error > tolerance)
        {
            REPORT_FAILURE("gamma", payoffMother, payoffDaughter, exerciseMother, exerciseDaughter, value.s, value.q,
                           value.r, todaysDate, value.v, value.gamma, calculated, error, tolerance);
        }

        calculated = compoundOption.vega();
        error = std::fabs(calculated - value.vega);
        tolerance = value.tol;

        if (error > tolerance)
        {
            REPORT_FAILURE("vega", payoffMother, payoffDaughter, exerciseMother, exerciseDaughter, value.s, value.q,
                           value.r, todaysDate, value.v, value.vega, calculated, error, tolerance);
        }

        calculated = compoundOption.theta();
        error = std::fabs(calculated - value.theta);
        tolerance = value.tol;

        if (error > tolerance)
        {
            REPORT_FAILURE("theta", payoffMother, payoffDaughter, exerciseMother, exerciseDaughter, value.s, value.q,
                           value.r, todaysDate, value.v, value.theta, calculated, error, tolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAgainstDefinition)
{
    BOOST_TEST_MESSAGE("Testing compound options against their definition...");

    const Date today(7, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    // Values from the definition, integrated in mpmath at 40 digits over the spot at the mother's expiry: the mother's
    // payoff on the daughter's Black-Scholes value there. With Drezner's six-decimal bivariate normal, the engine
    // missed them by 7e-7 to 8.2e-6.
    const struct
    {
        Option::Type typeMother, typeDaughter;
        Real strikeMother, strikeDaughter;
        Rate r, q;
        Volatility vol;
        Integer daysMother, daysDaughter;
        Real value;
    } cases[] = {{Option::Call, Option::Call, 5, 100, 0.05, 0.01, 0.2, 182, 365, 6.011025521920},
                 {Option::Call, Option::Put, 5, 100, 0.05, 0.01, 0.2, 182, 365, 2.693314135442},
                 {Option::Put, Option::Call, 2, 95, 0.05, 0.01, 0.3, 91, 365, 0.009672355748556},
                 {Option::Put, Option::Put, 2, 105, 0.01, 0.05, 0.25, 182, 730, 0.0007917069755117}};

    for (const auto& c : cases)
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, c.q, dc)),
            Handle<YieldTermStructure>(flatRate(today, c.r, dc)),
            Handle<BlackVolTermStructure>(flatVol(today, c.vol, dc)));
        CompoundOption option(ext::make_shared<PlainVanillaPayoff>(c.typeMother, c.strikeMother),
                              ext::make_shared<EuropeanExercise>(today + c.daysMother),
                              ext::make_shared<PlainVanillaPayoff>(c.typeDaughter, c.strikeDaughter),
                              ext::make_shared<EuropeanExercise>(today + c.daysDaughter));
        option.setPricingEngine(ext::make_shared<AnalyticCompoundOptionEngine>(process));

        BOOST_TEST_CONTEXT(c.typeMother << " on a " << c.typeDaughter << ", strikes " << c.strikeMother << " and "
                                        << c.strikeDaughter)
        {
            BOOST_CHECK_SMALL(option.NPV() - c.value, 1.0e-10);
        }
    }
}

BOOST_AUTO_TEST_CASE(testOnCurvesAndVolatilitiesThatArentFlat)
{
    BOOST_TEST_MESSAGE("Testing compound options on curves and volatilities that aren't flat...");

    const Date today(7, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date motherExpiry = today + 182, daughterExpiry = today + 365;

    // Each curve's forward rate is flat between its dates, and a BlackVarianceCurve's variance is linear in time from 0
    // through its pillars, so the discount factors and the variances at the two expiries have closed forms.
    const auto forwards = [&](const std::vector<Integer>& days, const std::vector<Rate>& rates)
    {
        std::vector<Date> dates{today};
        std::vector<Rate> forward{rates.front()};
        for (Size i = 0; i < days.size(); ++i)
        {
            dates.push_back(today + days[i]);
            forward.push_back(rates[i]);
        }
        return Handle<YieldTermStructure>(ext::make_shared<ForwardCurve>(dates, forward, dc));
    };
    const auto variances = [&](const std::vector<Integer>& days, const std::vector<Volatility>& vols)
    {
        std::vector<Date> dates;
        for (Integer d : days)
            dates.push_back(today + d);
        return Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceCurve>(today, dates, vols, dc));
    };
    const Handle<YieldTermStructure> r(flatRate(today, 0.05, dc)), q(flatRate(today, 0.01, dc));
    // A smile, where the volatility at the mother's strike, a premium, is far from the one at the daughter's.
    const std::vector<Real> strikes = {2.0, 4.0, 8.0, 50.0, 100.0, 150.0, 300.0};
    Matrix smileVols(strikes.size(), 2);
    for (Size i = 0; i < strikes.size(); ++i)
    {
        Real m = std::log(strikes[i] / 100.0);
        smileVols[i][0] = 0.18 + 0.05 * m * m;
        smileVols[i][1] = 0.22 + 0.04 * m * m;
    }
    const Handle<BlackVolTermStructure> smile(ext::make_shared<BlackVarianceSurface>(
        today, NullCalendar(), std::vector<Date>{motherExpiry, daughterExpiry}, strikes, smileVols, dc));

    const struct
    {
        std::string name;
        Handle<YieldTermStructure> r, q;
        Handle<BlackVolTermStructure> vol;
        Date motherExpiry;
    } markets[] = {
        {"a volatility rising from 15 % to 25 %", r, q, variances({182, 365}, {0.15, 0.25}), motherExpiry},
        {"a volatility falling from 22 % to 18 %", r, q, variances({182, 365}, {0.22, 0.18}), motherExpiry},
        {"rates stepping at the mother's expiry", forwards({182, 365}, {0.01, 0.09}),
         forwards({182, 365}, {0.00, 0.06}), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)), motherExpiry},
        {"rates and volatility changing inside both spans", forwards({45, 150, 300, 365}, {0.08, 0.01, 0.06, 0.02}),
         forwards({45, 150, 300, 365}, {0.00, 0.07, 0.01, 0.05}),
         variances({30, 120, 250, 365}, {0.30, 0.18, 0.26, 0.22}), motherExpiry},
        {"the same expiry for both", r, q, variances({182, 365}, {0.15, 0.25}), daughterExpiry},
        {"a smile", r, q, smile, motherExpiry}};

    // Values from the definition, integrated in mpmath at 40 digits over the underlying at the mother's expiry: the
    // mother's payoff on the daughter's Black value there, on the discount factors and the variance between the
    // expiries, with every variance at the daughter's strike. The engine's formulas held only on flat curves and a
    // flat volatility, and it read the mother's volatility at the mother's strike: it missed these by 4.8 to 7.2 on the
    // smile and 4.8e-4 to 1.1 elsewhere, and priced only the same expiry's right.
    const struct
    {
        Size market;
        Option::Type typeMother, typeDaughter;
        Real strikeMother, value;
    } cases[] = {
        {0, Option::Call, Option::Call, 5, 7.024401275770486}, {0, Option::Call, Option::Put, 4, 4.136137074846789},
        {0, Option::Put, Option::Call, 8, 0.8267175188922974}, {0, Option::Put, Option::Put, 6, 0.7228943115019569},
        {1, Option::Call, Option::Call, 5, 5.905886958515447}, {1, Option::Call, Option::Put, 4, 3.028084033098989},
        {1, Option::Put, Option::Call, 8, 3.318684065687502},  {1, Option::Put, Option::Put, 6, 2.987030882991159},
        {2, Option::Call, Option::Call, 5, 4.979955328061871}, {2, Option::Call, Option::Put, 4, 3.736585384017737},
        {2, Option::Put, Option::Call, 8, 2.876670692354696},  {2, Option::Put, Option::Put, 6, 1.986017968688548},
        {3, Option::Call, Option::Call, 5, 5.437758739590694}, {3, Option::Call, Option::Put, 4, 5.074036411999094},
        {3, Option::Put, Option::Call, 8, 3.152222888162561},  {3, Option::Put, Option::Put, 6, 1.820493403559152},
        {4, Option::Call, Option::Call, 5, 9.461169867186691}, {4, Option::Call, Option::Put, 4, 6.110392191393521},
        {4, Option::Put, Option::Call, 8, 4.169628613085025},  {4, Option::Put, Option::Put, 6, 3.209863647583},
        {5, Option::Call, Option::Call, 5, 6.307049263959696}, {5, Option::Call, Option::Put, 4, 3.450947452304039},
        {5, Option::Put, Option::Call, 8, 1.688421770482354},  {5, Option::Put, Option::Put, 6, 1.525766734301414}};

    for (const auto& c : cases)
    {
        const auto& m = markets[c.market];
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), m.q, m.r, m.vol);
        CompoundOption option(ext::make_shared<PlainVanillaPayoff>(c.typeMother, c.strikeMother),
                              ext::make_shared<EuropeanExercise>(m.motherExpiry),
                              ext::make_shared<PlainVanillaPayoff>(c.typeDaughter, 100.0),
                              ext::make_shared<EuropeanExercise>(daughterExpiry));
        option.setPricingEngine(ext::make_shared<AnalyticCompoundOptionEngine>(process));

        BOOST_TEST_CONTEXT(m.name << ", a " << c.typeMother << " on a " << c.typeDaughter)
        {
            BOOST_CHECK_SMALL(option.NPV() - c.value, 1.0e-10);
        }
    }
}

BOOST_AUTO_TEST_CASE(testGreeksOnCurvesAndVolatilitiesThatArentFlat)
{
    BOOST_TEST_MESSAGE("Testing compound option Greeks on curves and volatilities that aren't flat...");

    const Date today(7, November, 2026);
    const DayCounter dc = Actual365Fixed();
    const Date motherExpiry = today + 182, daughterExpiry = today + 365;

    // Vega is per unit of a shift of the volatility to both expiries, and theta per year with each expiry's zero rates
    // and volatility held. The curves and the volatility have their pillars at the two expiries, so they hold them
    // when the evaluation date moves a day either way.
    const struct
    {
        std::string name;
        Rate rM, rD, qM, qD;
        Volatility volM, volD;
    } markets[] = {{"a volatility rising from 15 % to 25 %", 0.05, 0.05, 0.01, 0.01, 0.15, 0.25},
                   {"rates and volatility changing", 0.08, 0.03, 0.00, 0.06, 0.22, 0.17},
                   {"no variance before the mother's expiry", 0.01, 0.06, 0.07, 0.01, 0.0, 0.20}};
    const struct
    {
        Option::Type typeMother, typeDaughter;
        Real strikeMother;
    } contracts[] = {{Option::Call, Option::Call, 5},
                     {Option::Call, Option::Put, 4},
                     {Option::Put, Option::Call, 8},
                     {Option::Put, Option::Put, 6}};

    for (const auto& m : markets)
        for (const auto& c : contracts)
        {
            const auto option = [&](const Date& d, Real spot, Volatility shift)
            {
                Settings::instance().evaluationDate() = d;
                const auto zero = [&](Rate toMother, Rate toDaughter)
                {
                    return Handle<YieldTermStructure>(
                        ext::make_shared<ZeroCurve>(std::vector<Date>{d, motherExpiry, daughterExpiry},
                                                    std::vector<Rate>{toMother, toMother, toDaughter}, dc));
                };
                const auto process = ext::make_shared<BlackScholesMertonProcess>(
                    Handle<Quote>(ext::make_shared<SimpleQuote>(spot)), zero(m.qM, m.qD), zero(m.rM, m.rD),
                    Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceCurve>(
                        d, std::vector<Date>{motherExpiry, daughterExpiry},
                        std::vector<Volatility>{m.volM + shift, m.volD + shift}, dc)));
                const auto o =
                    ext::make_shared<CompoundOption>(ext::make_shared<PlainVanillaPayoff>(c.typeMother, c.strikeMother),
                                                     ext::make_shared<EuropeanExercise>(motherExpiry),
                                                     ext::make_shared<PlainVanillaPayoff>(c.typeDaughter, 100.0),
                                                     ext::make_shared<EuropeanExercise>(daughterExpiry));
                o->setPricingEngine(ext::make_shared<AnalyticCompoundOptionEngine>(process));
                return o;
            };

            // Each value is taken before the next option moves the evaluation date.
            const Real spot = 100.0, h = 0.01;
            const Volatility dv = 1.0e-4;
            const auto base = option(today, spot, 0.0);
            const Real value = base->NPV(), delta = base->delta(), gamma = base->gamma(), vega = base->vega(),
                       theta = base->theta();
            const Real up = option(today, spot + h, 0.0)->NPV();
            const Real down = option(today, spot - h, 0.0)->NPV();
            const Real volUp = option(today, spot, dv)->NPV();
            const Real volDown = option(today, spot, -dv)->NPV();
            const Real tomorrow = option(today + 1, spot, 0.0)->NPV();
            const Real yesterday = option(today - 1, spot, 0.0)->NPV();
            const Real vegaFd = (volUp - volDown) / (2.0 * dv), thetaFd = (tomorrow - yesterday) / (2.0 / 365.0);

            BOOST_TEST_CONTEXT(m.name << ", a " << c.typeMother << " on a " << c.typeDaughter)
            {
                const Real deltaFd = (up - down) / (2.0 * h), gammaFd = (up - 2.0 * value + down) / (h * h);
                BOOST_CHECK_SMALL((delta - deltaFd) / std::max(std::fabs(deltaFd), 1.0), 1.0e-6);
                BOOST_CHECK_SMALL((gamma - gammaFd) / std::max(std::fabs(gammaFd), 1.0), 1.0e-6);
                BOOST_CHECK_SMALL((vega - vegaFd) / std::max(std::fabs(vegaFd), 1.0), 1.0e-5);
                BOOST_CHECK_SMALL((theta - thetaFd) / std::max(std::fabs(thetaFd), 1.0), 1.0e-4);
            }
        }
}

BOOST_AUTO_TEST_CASE(testNoVarianceBetweenTheExpiries)
{
    BOOST_TEST_MESSAGE("Testing compound options with no variance between the expiries...");

    const Date today(7, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date motherExpiry = today + 182, daughterExpiry = today + 365;
    const Handle<YieldTermStructure> r(flatRate(today, 0.05, dc)), q(flatRate(today, 0.01, dc));
    const auto option =
        [&](Option::Type typeMother, Option::Type typeDaughter, Real strikeMother, Volatility volatilityDaughter)
    {
        // Without its check, the variance curve lets the variance fall between the expiries.
        const Handle<BlackVolTermStructure> vol(
            ext::make_shared<BlackVarianceCurve>(today, std::vector<Date>{motherExpiry, daughterExpiry},
                                                 std::vector<Volatility>{0.2, volatilityDaughter}, dc, false));
        const auto o = ext::make_shared<CompoundOption>(ext::make_shared<PlainVanillaPayoff>(typeMother, strikeMother),
                                                        ext::make_shared<EuropeanExercise>(motherExpiry),
                                                        ext::make_shared<PlainVanillaPayoff>(typeDaughter, 100.0),
                                                        ext::make_shared<EuropeanExercise>(daughterExpiry));
        o->setPricingEngine(ext::make_shared<AnalyticCompoundOptionEngine>(ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), q, r, vol)));
        return o;
    };

    // A variance to the daughter's expiry that is the one to the mother's, but 2e-14 below it, as rounding can leave
    // it, is no variance between the expiries: the daughter there is worth its discounted intrinsic value. Values from
    // the definition, as above.
    const Volatility noneBetween = 0.2 * std::sqrt(dc.yearFraction(today, motherExpiry)) * (1.0 - 1.0e-14);
    const struct
    {
        Option::Type typeMother, typeDaughter;
        Real strikeMother, value;
    } cases[] = {{Option::Call, Option::Call, 5, 5.118057718974441},
                 {Option::Call, Option::Put, 4, 2.336071309456394},
                 {Option::Put, Option::Call, 8, 4.117034889461456},
                 {Option::Put, Option::Put, 6, 3.902940739754413}};
    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT("a " << c.typeMother << " on a " << c.typeDaughter)
        {
            BOOST_CHECK_SMALL(option(c.typeMother, c.typeDaughter, c.strikeMother, noneBetween)->NPV() - c.value,
                              1.0e-10);
        }
    }

    // A variance that falls between the expiries is refused.
    BOOST_CHECK_EXCEPTION(option(Option::Call, Option::Call, 5.0, 0.1)->NPV(), Error,
                          ExpectedErrorMessage("is below the one to the mother's"));
}

BOOST_AUTO_TEST_CASE(testWithNoVarianceBeforeTheMothersExpiry)
{
    BOOST_TEST_MESSAGE("Testing compound options with no variance before the mother's expiry...");

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> r(flatRate(today, 0.05, dc)), q(flatRate(today, 0.02, dc));
    const auto process = [&](Volatility vol)
    {
        return ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), q, r,
                                                           Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
    };
    const auto option = [&](Option::Type typeMother, Option::Type typeDaughter, Real strikeMother,
                            const Date& motherExpiry, Volatility vol)
    {
        const auto o = ext::make_shared<CompoundOption>(ext::make_shared<PlainVanillaPayoff>(typeMother, strikeMother),
                                                        ext::make_shared<EuropeanExercise>(motherExpiry),
                                                        ext::make_shared<PlainVanillaPayoff>(typeDaughter, 100.0),
                                                        ext::make_shared<EuropeanExercise>(today + 365));
        o->setPricingEngine(ext::make_shared<AnalyticCompoundOptionEngine>(process(vol)));
        return o;
    };

    // At a volatility of 0 the underlying at the mother's expiry is its forward, 101.5, and the daughter there is worth
    // its discounted intrinsic value, 2.97 for the call and 0 for the put. So the calls on either are never exercised,
    // a put on the call is a short forward on the underlying at the daughter's expiry plus the mother's strike, and a
    // put on the put is the mother's strike, both with each expiry's rate held for theta. Gamma was NaN there, and vega
    // and theta on a put; they are the limits the engine gives at a volatility of 1e-12.
    const Real strikeMother = 5.0, spot = 100.0, strikeDaughter = 100.0;
    const DiscountFactor rdM = r->discount(today + 182), rdD = r->discount(today + 365), qdD = q->discount(today + 365);
    const struct
    {
        Option::Type typeMother, typeDaughter;
        Real value, delta, theta;
    } limits[] = {{Option::Call, Option::Call, 0.0, 0.0, 0.0},
                  {Option::Call, Option::Put, 0.0, 0.0, 0.0},
                  {Option::Put, Option::Call, strikeMother * rdM - spot * qdD + strikeDaughter * rdD, -qdD,
                   0.05 * strikeMother * rdM - 0.02 * spot * qdD + 0.05 * strikeDaughter * rdD},
                  {Option::Put, Option::Put, strikeMother * rdM, 0.0, 0.05 * strikeMother * rdM}};
    for (const auto& l : limits)
    {
        const auto atZero = option(l.typeMother, l.typeDaughter, 5.0, today + 182, 0.0);
        const auto near = option(l.typeMother, l.typeDaughter, 5.0, today + 182, 1.0e-12);
        BOOST_TEST_CONTEXT("a " << l.typeMother << " on a " << l.typeDaughter << " at a volatility of 0")
        {
            BOOST_CHECK_SMALL(atZero->NPV() - l.value, 1.0e-12);
            BOOST_CHECK_SMALL(atZero->delta() - l.delta, 1.0e-12);
            BOOST_CHECK_SMALL(atZero->gamma(), 1.0e-15);
            BOOST_CHECK_SMALL(atZero->vega(), 1.0e-15);
            BOOST_CHECK_SMALL(atZero->theta() - l.theta, 1.0e-12);
            BOOST_CHECK_SMALL(atZero->NPV() - near->NPV(), 1.0e-12);
            BOOST_CHECK_SMALL(atZero->delta() - near->delta(), 1.0e-12);
            BOOST_CHECK_SMALL(atZero->theta() - near->theta(), 1.0e-12);
        }
    }

    // A mother expiring today, with today's events included, is the daughter less the mother's strike where it is
    // exercised: its gamma and theta were NaN there. Its theta adds the strike's carry to the daughter's.
    Settings::instance().includeReferenceDateEvents() = true;
    for (Option::Type typeDaughter : {Option::Call, Option::Put})
    {
        const auto mother = option(Option::Call, typeDaughter, 5.0, today, 0.20);
        EuropeanOption daughter(ext::make_shared<PlainVanillaPayoff>(typeDaughter, 100.0),
                                ext::make_shared<EuropeanExercise>(today + 365));
        daughter.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process(0.20)));
        BOOST_TEST_CONTEXT("a call on a " << typeDaughter << " expiring today")
        {
            BOOST_CHECK_SMALL(mother->NPV() - (daughter.NPV() - 5.0), 1.0e-12);
            BOOST_CHECK_SMALL(mother->delta() - daughter.delta(), 1.0e-12);
            BOOST_CHECK_SMALL(mother->gamma() - daughter.gamma(), 1.0e-12);
            BOOST_CHECK_SMALL(mother->vega() - daughter.vega(), 1.0e-10);
            BOOST_CHECK_SMALL(mother->theta() - (daughter.theta() - 0.05 * 5.0), 1.0e-10);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
