/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003, 2004 Ferdinando Ametrano
 Copyright (C) 2005, 2007, 2008, 2017 StatPro Italia srl
 Copyright (C) 2009, 2011 Master IMAFA - Polytech'Nice Sophia - Université de Nice Sophia Antipolis
 Copyright (C) 2014 Bernd Lewerenz
 Copyright (C) 2020, 2021 Jack Gillett
 Copyright (C) 2021 Skandinaviska Enskilda Banken AB (publ)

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
#include <ql/experimental/asian/analytic_cont_geom_av_price_heston.hpp>
#include <ql/experimental/exoticoptions/continuousarithmeticasianvecerengine.hpp>
#include <ql/instruments/asianoption.hpp>
#include <ql/math/integrals/gaussianquadratures.hpp>
#include <ql/math/interpolations/backwardflatinterpolation.hpp>
#include <ql/pricingengines/asian/analytic_cont_geom_av_price.hpp>
#include <ql/pricingengines/asian/analytic_discr_geom_av_price.hpp>
#include <ql/pricingengines/asian/analytic_discr_geom_av_price_heston.hpp>
#include <ql/pricingengines/asian/analytic_discr_geom_av_strike.hpp>
#include <ql/pricingengines/asian/choiasianengine.hpp>
#include <ql/pricingengines/asian/continuousarithmeticasianlevyengine.hpp>
#include <ql/pricingengines/asian/fdblackscholesasianengine.hpp>
#include <ql/pricingengines/asian/mc_discr_arith_av_price.hpp>
#include <ql/pricingengines/asian/mc_discr_arith_av_price_heston.hpp>
#include <ql/pricingengines/asian/mc_discr_arith_av_strike.hpp>
#include <ql/pricingengines/asian/mc_discr_geom_av_price.hpp>
#include <ql/pricingengines/asian/mc_discr_geom_av_price_heston.hpp>
#include <ql/pricingengines/asian/turnbullwakemanasianengine.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/vanilla/analytichestonengine.hpp>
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
#include <cmath>
#include <complex>
#include <iomanip>
#include <limits>
#include <map>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(AsianOptionTests)

#undef REPORT_FAILURE
#define REPORT_FAILURE(greekName, averageType, runningAccumulator, pastFixings, fixingDates, payoff, exercise, s, q,  \
                       r, today, v, expected, calculated, tolerance)                                                  \
    BOOST_ERROR(exerciseTypeToString(exercise)                                                                        \
                << " Asian option with " << averageTypeToString(averageType) << " and " << payoffTypeToString(payoff) \
                << " payoff:\n"                                                                                       \
                << "    running variable: " << io::checknull(runningAccumulator) << "\n"                              \
                << "    past fixings:     " << io::checknull(pastFixings) << "\n"                                     \
                << "    future fixings:   " << fixingDates.size() << "\n"                                             \
                << "    underlying value: " << s << "\n"                                                              \
                << "    strike:           " << payoff->strike() << "\n"                                               \
                << "    dividend yield:   " << io::rate(q) << "\n"                                                    \
                << "    risk-free rate:   " << io::rate(r) << "\n"                                                    \
                << "    reference date:   " << today << "\n"                                                          \
                << "    maturity:         " << exercise->lastDate() << "\n"                                           \
                << "    volatility:       " << io::volatility(v) << "\n\n"                                            \
                << "    expected   " << greekName << ": " << expected << "\n"                                         \
                << "    calculated " << greekName << ": " << calculated << "\n"                                       \
                << "    error:            " << std::fabs(expected - calculated) << "\n"                               \
                << "    tolerance:        " << tolerance);


std::string averageTypeToString(Average::Type averageType)
{

    if (averageType == Average::Geometric)
        return "Geometric Averaging";
    else if (averageType == Average::Arithmetic)
        return "Arithmetic Averaging";
    else
        QL_FAIL("unknown averaging");
}

struct DiscreteAverageData
{
    Option::Type type;
    Real underlying;
    Real strike;
    Rate dividendYield;
    Rate riskFreeRate;
    Time first;
    Time length;
    Size fixings;
    Volatility volatility;
    bool controlVariate;
    Real result;
};

struct ContinuousAverageData
{
    Option::Type type;
    Real spot;
    Real currentAverage;
    Real strike;
    Rate dividendYield;
    Rate riskFreeRate;
    Volatility volatility;
    Natural length;
    Natural elapsed;
    Real result;
};

struct DiscreteAverageDataTermStructure
{
    Option::Type type;
    Real underlying;
    Real strike;
    Rate b;
    Rate riskFreeRate;
    Time first; // t1
    Time expiry;
    Size fixings;
    Volatility volatility;
    std::string slope;
    Real result;
};

struct VecerData
{
    Real spot;
    Rate riskFreeRate;
    Volatility volatility;
    Real strike;
    Natural length;
    Real result;
    Real tolerance;
};


BOOST_AUTO_TEST_CASE(testAnalyticContinuousGeometricAveragePrice)
{

    BOOST_TEST_MESSAGE("Testing analytic continuous geometric average-price Asians...");

    // data from "Option Pricing Formulas", Haug, pag.96-97

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(80.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(-0.03));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.05));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.20));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
        new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

    ext::shared_ptr<PricingEngine> engine(new AnalyticContinuousGeometricAveragePriceAsianEngine(stochProcess));

    Average::Type averageType = Average::Geometric;
    Option::Type type = Option::Put;
    Real strike = 85.0;
    Date exerciseDate = today + 90;

    Size pastFixings = Null<Size>();
    Real runningAccumulator = Null<Real>();

    ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strike));

    ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exerciseDate));

    ContinuousAveragingAsianOption option(averageType, payoff, exercise);
    option.setPricingEngine(engine);

    Real calculated = option.NPV();
    Real expected = 4.6922;
    Real tolerance = 1.0e-4;
    if (std::fabs(calculated - expected) > tolerance)
    {
        REPORT_FAILURE("value", averageType, runningAccumulator, pastFixings, std::vector<Date>(), payoff, exercise,
                       spot->value(), qRate->value(), rRate->value(), today, vol->value(), expected, calculated,
                       tolerance);
    }

    // trying to approximate the continuous version with the discrete version
    runningAccumulator = 1.0;
    pastFixings = 0;
    std::vector<Date> fixingDates(exerciseDate - today + 1);
    for (Size i = 0; i < fixingDates.size(); i++)
    {
        fixingDates[i] = today + i;
    }
    ext::shared_ptr<PricingEngine> engine2(new AnalyticDiscreteGeometricAveragePriceAsianEngine(stochProcess));
    DiscreteAveragingAsianOption option2(averageType, runningAccumulator, pastFixings, fixingDates, payoff, exercise);
    option2.setPricingEngine(engine2);

    calculated = option2.NPV();
    tolerance = 3.0e-3;
    if (std::fabs(calculated - expected) > tolerance)
    {
        REPORT_FAILURE("value", averageType, runningAccumulator, pastFixings, fixingDates, payoff, exercise,
                       spot->value(), qRate->value(), rRate->value(), today, vol->value(), expected, calculated,
                       tolerance);
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousGeometricAveragePriceGreeks)
{

    BOOST_TEST_MESSAGE("Testing analytic continuous geometric average-price Asian greeks...");

    std::map<std::string, Real> calculated, expected, tolerance;
    tolerance["delta"] = 1.0e-5;
    tolerance["gamma"] = 1.0e-5;
    tolerance["theta"] = 1.0e-5;
    tolerance["rho"] = 1.0e-5;
    tolerance["divRho"] = 1.0e-5;
    tolerance["vega"] = 1.0e-5;

    Option::Type types[] = {Option::Call, Option::Put};
    Real underlyings[] = {100.0};
    Real strikes[] = {90.0, 100.0, 110.0};
    Rate qRates[] = {0.04, 0.05, 0.06};
    Rate rRates[] = {0.01, 0.05, 0.15};
    Integer lengths[] = {1, 2};
    Volatility vols[] = {0.11, 0.50, 1.20};

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();
    Settings::instance().evaluationDate() = today;

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    Handle<YieldTermStructure> qTS(flatRate(qRate, dc));
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    Handle<YieldTermStructure> rTS(flatRate(rRate, dc));
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));
    Handle<BlackVolTermStructure> volTS(flatVol(vol, dc));

    ext::shared_ptr<BlackScholesMertonProcess> process(
        new BlackScholesMertonProcess(Handle<Quote>(spot), qTS, rTS, volTS));

    for (auto& type : types)
    {
        for (Real strike : strikes)
        {
            for (int length : lengths)
            {

                ext::shared_ptr<EuropeanExercise> maturity(new EuropeanExercise(today + length * Years));

                ext::shared_ptr<PlainVanillaPayoff> payoff(new PlainVanillaPayoff(type, strike));

                ext::shared_ptr<PricingEngine> engine(new AnalyticContinuousGeometricAveragePriceAsianEngine(process));

                ContinuousAveragingAsianOption option(Average::Geometric, payoff, maturity);
                option.setPricingEngine(engine);

                Size pastFixings = Null<Size>();
                Real runningAverage = Null<Real>();

                for (Real u : underlyings)
                {
                    for (Real m : qRates)
                    {
                        for (Real n : rRates)
                        {
                            for (Real v : vols)
                            {

                                Rate q = m, r = n;
                                spot->setValue(u);
                                qRate->setValue(q);
                                rRate->setValue(r);
                                vol->setValue(v);

                                Real value = option.NPV();
                                calculated["delta"] = option.delta();
                                calculated["gamma"] = option.gamma();
                                calculated["theta"] = option.theta();
                                calculated["rho"] = option.rho();
                                calculated["divRho"] = option.dividendRho();
                                calculated["vega"] = option.vega();

                                if (value > spot->value() * 1.0e-5)
                                {
                                    // perturb spot and get delta and gamma
                                    Real du = u * 1.0e-4;
                                    spot->setValue(u + du);
                                    Real value_p = option.NPV(), delta_p = option.delta();
                                    spot->setValue(u - du);
                                    Real value_m = option.NPV(), delta_m = option.delta();
                                    spot->setValue(u);
                                    expected["delta"] = (value_p - value_m) / (2 * du);
                                    expected["gamma"] = (delta_p - delta_m) / (2 * du);

                                    // perturb rates and get rho and dividend rho
                                    Spread dr = r * 1.0e-4;
                                    rRate->setValue(r + dr);
                                    value_p = option.NPV();
                                    rRate->setValue(r - dr);
                                    value_m = option.NPV();
                                    rRate->setValue(r);
                                    expected["rho"] = (value_p - value_m) / (2 * dr);

                                    Spread dq = q * 1.0e-4;
                                    qRate->setValue(q + dq);
                                    value_p = option.NPV();
                                    qRate->setValue(q - dq);
                                    value_m = option.NPV();
                                    qRate->setValue(q);
                                    expected["divRho"] = (value_p - value_m) / (2 * dq);

                                    // perturb volatility and get vega
                                    Volatility dv = v * 1.0e-4;
                                    vol->setValue(v + dv);
                                    value_p = option.NPV();
                                    vol->setValue(v - dv);
                                    value_m = option.NPV();
                                    vol->setValue(v);
                                    expected["vega"] = (value_p - value_m) / (2 * dv);

                                    // perturb date and get theta
                                    Time dT = dc.yearFraction(today - 1, today + 1);
                                    Settings::instance().evaluationDate() = today - 1;
                                    value_m = option.NPV();
                                    Settings::instance().evaluationDate() = today + 1;
                                    value_p = option.NPV();
                                    Settings::instance().evaluationDate() = today;
                                    expected["theta"] = (value_p - value_m) / dT;

                                    // compare
                                    std::map<std::string, Real>::iterator it;
                                    for (it = calculated.begin(); it != calculated.end(); ++it)
                                    {
                                        std::string greek = it->first;
                                        Real expct = expected[greek], calcl = calculated[greek], tol = tolerance[greek];
                                        Real error = relativeError(expct, calcl, u);
                                        if (error > tol)
                                        {
                                            REPORT_FAILURE(greek, Average::Geometric, runningAverage, pastFixings,
                                                           std::vector<Date>(), payoff, maturity, u, q, r, today, v,
                                                           expct, calcl, tol);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAveragePrice)
{

    BOOST_TEST_MESSAGE("Testing analytic discrete geometric average-price Asians...");

    // data from "Implementing Derivatives Model",
    // Clewlow, Strickland, p.118-123

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(100.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.03));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.06));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.20));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
        new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

    ext::shared_ptr<PricingEngine> engine(new AnalyticDiscreteGeometricAveragePriceAsianEngine(stochProcess));

    Average::Type averageType = Average::Geometric;
    Real runningAccumulator = 1.0;
    Size pastFixings = 0;
    Size futureFixings = 10;
    Option::Type type = Option::Call;
    Real strike = 100.0;
    ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strike));

    Date exerciseDate = today + 360;
    ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exerciseDate));

    std::vector<Date> fixingDates(futureFixings);
    auto dt = (Integer)std::lround(360.0 / futureFixings);
    fixingDates[0] = today + dt;
    for (Size j = 1; j < futureFixings; j++)
        fixingDates[j] = fixingDates[j - 1] + dt;

    DiscreteAveragingAsianOption option(averageType, runningAccumulator, pastFixings, fixingDates, payoff, exercise);
    option.setPricingEngine(engine);

    Real calculated = option.NPV();
    Real expected = 5.3425606635;
    Real tolerance = 1e-10;
    if (std::fabs(calculated - expected) > tolerance)
    {
        REPORT_FAILURE("value", averageType, runningAccumulator, pastFixings, fixingDates, payoff, exercise,
                       spot->value(), qRate->value(), rRate->value(), today, vol->value(), expected, calculated,
                       tolerance);
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAverageStrike)
{

    BOOST_TEST_MESSAGE("Testing analytic discrete geometric average-strike Asians...");

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(100.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.03));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.06));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.20));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
        new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

    ext::shared_ptr<PricingEngine> engine(new AnalyticDiscreteGeometricAverageStrikeAsianEngine(stochProcess));

    Average::Type averageType = Average::Geometric;
    Real runningAccumulator = 1.0;
    Size pastFixings = 0;
    Size futureFixings = 10;
    Option::Type type = Option::Call;
    Real strike = 100.0;
    ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strike));

    Date exerciseDate = today + 360;
    ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exerciseDate));

    std::vector<Date> fixingDates(futureFixings);
    auto dt = (Integer)std::lround(360.0 / futureFixings);
    fixingDates[0] = today + dt;
    for (Size j = 1; j < futureFixings; j++)
        fixingDates[j] = fixingDates[j - 1] + dt;

    DiscreteAveragingAsianOption option(averageType, runningAccumulator, pastFixings, fixingDates, payoff, exercise);
    option.setPricingEngine(engine);

    Real calculated = option.NPV();
    // Times from today, by the joint normal law of log S_T and log G.  This was 4.97109 when the
    // times ran from the first fixing, which is 36 days from today.
    Real expected = 4.95620;
    Real tolerance = 1e-5;
    if (std::fabs(calculated - expected) > tolerance)
    {
        REPORT_FAILURE("value", averageType, runningAccumulator, pastFixings, fixingDates, payoff, exercise,
                       spot->value(), qRate->value(), rRate->value(), today, vol->value(), expected, calculated,
                       tolerance);
    }
}

namespace
{
    ext::shared_ptr<PricingEngine> geometricAverageStrikeEngine(const Date& today,
                                                                Rate r,
                                                                Rate q,
                                                                Volatility vol,
                                                                const DayCounter& rdc = Actual360(),
                                                                const DayCounter& qdc = Actual360(),
                                                                const DayCounter& vdc = Actual360())
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, q, qdc)),
            Handle<YieldTermStructure>(flatRate(today, r, rdc)),
            Handle<BlackVolTermStructure>(flatVol(today, vol, vdc)));
        return ext::make_shared<AnalyticDiscreteGeometricAverageStrikeAsianEngine>(process);
    }

    DiscreteAveragingAsianOption
    geometricAverageStrikeOption(Option::Type type, const std::vector<Date>& fixingDates, const Date& expiry)
    {
        return DiscreteAveragingAsianOption(Average::Geometric, 1.0, 0, fixingDates,
                                            ext::make_shared<PlainVanillaPayoff>(type, 100.0),
                                            ext::make_shared<EuropeanExercise>(expiry));
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAverageStrikeJointLaw)
{
    BOOST_TEST_MESSAGE("Testing geometric average-strike Asians against the joint law of the spot and the average...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;

    // From the joint normal law of log S_T and log G, with times from today, at 120 digits.
    const struct
    {
        Option::Type type;
        Rate r, q;
        Volatility vol;
        Integer expiry;
        std::vector<Integer> fixings;
        Real expected;
    } cases[] = {
        {Option::Call, 0.06, 0.03, 0.2, 360, {36, 72, 108, 144, 180, 216, 252, 288, 324, 360}, 4.9562015963111501},
        {Option::Put, 0.06, 0.03, 0.2, 360, {36, 72, 108, 144, 180, 216, 252, 288, 324, 360}, 3.3394716567512672},
        {Option::Call, 0.06, 0.03, 0.2, 360, {36, 90, 180, 360}, 5.5683675681304581},
        {Option::Put, 0.06, 0.03, 0.2, 360, {36, 90, 180, 360}, 3.6645938872479126},
        {Option::Call, -0.02, 0.03, 0.5, 360, {180}, 12.595032341669582},
        {Option::Put, -0.02, 0.03, 0.5, 360, {180}, 15.051726906086996},
        {Option::Call, 0.03, 0.03, 0.2, 360, {90, 180}, 5.8590286009900968},
        {Option::Put, 0.03, 0.03, 0.2, 360, {90, 180}, 5.7377986937736873},
        {Option::Call,
         0.03,
         0.0,
         1.0,
         720,
         {30, 60, 90, 120, 150, 180, 210, 240, 270, 300, 330, 360},
         46.640127820548166},
        {Option::Put,
         0.03,
         0.0,
         1.0,
         720,
         {30, 60, 90, 120, 150, 180, 210, 240, 270, 300, 330, 360},
         34.757134824848887},
        {Option::Call, 0.06, 0.0, 0.01, 360, {0, 90, 180, 270, 360}, 2.9564170878146980},
        {Option::Put, 0.06, 0.0, 0.01, 360, {0, 90, 180, 270, 360}, 1.9841786563318663e-9},
        {Option::Call, 0.06, 0.03, 0.000001, 360, {36, 90, 180, 360}, 1.5522944142200960},
        {Option::Put, 0.06, 0.03, 0.000001, 360, {36, 90, 180, 360}, 0.0}};

    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.type << ", r " << c.r << ", q " << c.q << ", volatility " << c.vol << ", first fixing in "
                                  << c.fixings.front() << " days of " << c.fixings.size())
        {
            std::vector<Date> fixingDates;
            for (Integer d : c.fixings)
                fixingDates.push_back(today + d);
            auto option = geometricAverageStrikeOption(c.type, fixingDates, today + c.expiry);
            option.setPricingEngine(geometricAverageStrikeEngine(today, c.r, c.q, c.vol));
            BOOST_CHECK_SMALL(option.NPV() - c.expected, 1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAverageStrikeFixingsAtMaturity)
{
    BOOST_TEST_MESSAGE("Testing geometric average-strike Asians with every fixing at maturity...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const auto engine = geometricAverageStrikeEngine(today, 0.06, 0.03, 0.20);

    // The average is then the spot at maturity, so the payoff is 0.  157 days gives year
    // fractions whose rounding must not leave a variance behind.
    for (Integer days : {157, 360})
    {
        for (Size n : {1, 3, 7})
        {
            for (Option::Type type : {Option::Call, Option::Put})
            {
                BOOST_TEST_CONTEXT(type << ", " << n << " fixings in " << days << " days")
                {
                    auto option = geometricAverageStrikeOption(type, std::vector<Date>(n, today + days), today + days);
                    option.setPricingEngine(engine);
                    BOOST_CHECK_SMALL(option.NPV(), 1.0e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAverageStrikeDayCounters)
{
    BOOST_TEST_MESSAGE("Testing geometric average-strike Asians with different day counters...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const std::vector<Date> fixingDates = {today + 36, today + 90, today + 180, today + 360};
    const DayCounter dayCounters[] = {Actual360(), Actual365Fixed()};
    const Real scales[] = {1.0, 365.0 / 360.0};

    for (Option::Type type : {Option::Call, Option::Put})
    {
        auto option = geometricAverageStrikeOption(type, fixingDates, today + 360);
        option.setPricingEngine(geometricAverageStrikeEngine(today, 0.06, 0.03, 0.20));
        const Real expected = option.NPV();

        // The same rates and volatility quoted on other clocks, each one on its own.
        for (Size r = 0; r < 2; ++r)
        {
            for (Size q = 0; q < 2; ++q)
            {
                for (Size v = 0; v < 2; ++v)
                {
                    BOOST_TEST_CONTEXT(type << ", " << dayCounters[r] << ", " << dayCounters[q] << ", "
                                            << dayCounters[v])
                    {
                        option.setPricingEngine(geometricAverageStrikeEngine(
                            today, 0.06 * scales[r], 0.03 * scales[q], 0.20 * std::sqrt(scales[v]), dayCounters[r],
                            dayCounters[q], dayCounters[v]));
                        BOOST_CHECK_SMALL(option.NPV() - expected, 1.0e-10);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAverageStrikeNoVolatility)
{
    BOOST_TEST_MESSAGE("Testing geometric average-strike Asians with no volatility...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const std::vector<Date> fixingDates = {today + 180, today + 360};
    const Date expiry = today + 360;

    // The average is the geometric mean of the forwards at half a year and a year.
    for (Rate r : {0.06, 0.03, -0.02})
    {
        for (Volatility vol : {0.0, 1e-300, 1e-160, 1e-14})
        {
            for (Option::Type type : {Option::Call, Option::Put})
            {
                BOOST_TEST_CONTEXT(type << ", r " << r << ", volatility " << vol)
                {
                    auto option = geometricAverageStrikeOption(type, fixingDates, expiry);
                    option.setPricingEngine(geometricAverageStrikeEngine(today, r, 0.03, vol));
                    const Real forward = 100.0 * std::exp(r - 0.03);
                    const Real average = 100.0 * std::exp((r - 0.03) * 0.75);
                    const Real expected = std::exp(-r) * std::max(Real(int(type)) * (forward - average), 0.0);
                    BOOST_CHECK_SMALL(option.NPV() - expected, 1.0e-12);
                }
            }
        }
    }

    // On a curve that isn't flat, each fixing needs its own forward:  the rate to the first
    // is 1 % and the one to the second 6 %.
    const DayCounter dc = Actual360();
    const auto riskFree = ext::make_shared<ZeroCurve>(std::vector<Date>({today, today + 180, today + 360}),
                                                      std::vector<Rate>({0.01, 0.01, 0.06}), dc);
    const auto dividends = flatRate(today, 0.03, dc);
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(dividends),
        Handle<YieldTermStructure>(riskFree), Handle<BlackVolTermStructure>(flatVol(today, 0.0, dc)));
    const Real forward1 = 100.0 * dividends->discount(fixingDates[0]) / riskFree->discount(fixingDates[0]);
    const Real forward2 = 100.0 * dividends->discount(fixingDates[1]) / riskFree->discount(fixingDates[1]);
    const Real average = std::sqrt(forward1 * forward2);
    for (Option::Type type : {Option::Call, Option::Put})
    {
        BOOST_TEST_CONTEXT(type << " on a curve that isn't flat")
        {
            auto option = geometricAverageStrikeOption(type, fixingDates, expiry);
            option.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAverageStrikeAsianEngine>(process));
            const Real expected = riskFree->discount(expiry) * std::max(Real(int(type)) * (forward2 - average), 0.0);
            BOOST_CHECK_SMALL(option.NPV() - expected, 1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAverageStrikeFixingDates)
{
    BOOST_TEST_MESSAGE("Testing geometric average-strike Asians on unusual fixing dates...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const auto engine = geometricAverageStrikeEngine(today, 0.06, 0.03, 0.20);

    // With no past fixings to go with it, a past date doesn't count.
    auto withPastDate = geometricAverageStrikeOption(Option::Call, {today - 30, today + 180, today + 360}, today + 360);
    withPastDate.setPricingEngine(engine);
    auto withoutPastDate = geometricAverageStrikeOption(Option::Call, {today + 180, today + 360}, today + 360);
    withoutPastDate.setPricingEngine(engine);
    BOOST_CHECK_SMALL(withPastDate.NPV() - withoutPastDate.NPV(), 1.0e-14);

    auto noFixings = geometricAverageStrikeOption(Option::Call, std::vector<Date>(), today + 360);
    noFixings.setPricingEngine(engine);
    BOOST_CHECK_EXCEPTION(noFixings.NPV(), Error, ExpectedErrorMessage("no future fixings"));

    auto fixingLater = geometricAverageStrikeOption(Option::Call, {today + 180, today + 361}, today + 360);
    fixingLater.setPricingEngine(engine);
    BOOST_CHECK_EXCEPTION(fixingLater.NPV(), Error,
                          ExpectedErrorMessage("last fixing date must be before exercise date"));
}

BOOST_AUTO_TEST_CASE(testMCDiscreteGeometricAveragePrice)
{

    BOOST_TEST_MESSAGE("Testing Monte Carlo discrete geometric average-price Asians...");

    // data from "Implementing Derivatives Model",
    // Clewlow, Strickland, p.118-123

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(100.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.03));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.06));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.20));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
        new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

    Real tolerance = 4.0e-3;

    ext::shared_ptr<PricingEngine> engine =
        MakeMCDiscreteGeometricAPEngine<LowDiscrepancy>(stochProcess).withSamples(8191);

    Average::Type averageType = Average::Geometric;
    Real runningAccumulator = 1.0;
    Size pastFixings = 0;
    Size futureFixings = 10;
    Option::Type type = Option::Call;
    Real strike = 100.0;
    ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strike));

    Date exerciseDate = today + 360;
    ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exerciseDate));

    std::vector<Date> fixingDates(futureFixings);
    auto dt = (Integer)std::lround(360.0 / futureFixings);
    fixingDates[0] = today + dt;
    for (Size j = 1; j < futureFixings; j++)
        fixingDates[j] = fixingDates[j - 1] + dt;

    DiscreteAveragingAsianOption option(averageType, runningAccumulator, pastFixings, fixingDates, payoff, exercise);
    option.setPricingEngine(engine);

    Real calculated = option.NPV();

    ext::shared_ptr<PricingEngine> engine2(new AnalyticDiscreteGeometricAveragePriceAsianEngine(stochProcess));
    option.setPricingEngine(engine2);
    Real expected = option.NPV();

    if (std::fabs(calculated - expected) > tolerance)
    {
        REPORT_FAILURE("value", averageType, runningAccumulator, pastFixings, fixingDates, payoff, exercise,
                       spot->value(), qRate->value(), rRate->value(), today, vol->value(), expected, calculated,
                       tolerance);
    }
}

void testDiscreteGeometricAveragePriceHeston(const ext::shared_ptr<PricingEngine>& engine, const Real tol[])
{

    // data from "A Recursive Method for Discretely Monitored Geometric Asian Option
    // Prices", Kim, Kim, Kim & Wee, Bull. Korean Math. Soc. 53, 733-749, 2016
    int days[] = {30, 91, 182, 365, 730, 1095, 30, 91, 182, 365, 730, 1095, 30, 91, 182, 365, 730, 1095};
    Real strikes[] = {90, 90, 90, 90, 90, 90, 100, 100, 100, 100, 100, 100, 110, 110, 110, 110, 110, 110};

    // Prices from Tables 1, 2 and 3
    Real prices[] = {10.2732, 10.9554, 11.9916, 13.6950, 16.1773, 18.0146, 2.4389, 3.7881, 5.2132,
                     7.2243,  9.9948,  12.0639, 0.1012,  0.5949,  1.4444,  2.9479, 5.3531, 7.3315};

    DayCounter dc = Actual365Fixed();
    Date today = Settings::instance().evaluationDate();

    Handle<Quote> spot(ext::shared_ptr<Quote>(new SimpleQuote(100)));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.05));

    Real v0 = 0.09;

    Option::Type type(Option::Call);
    Average::Type averageType = Average::Geometric;

    Real runningAccumulator = 1.0;
    Size pastFixings = 0;

    for (Size i = 0; i < std::size(strikes); i++)
    {
        Real strike = strikes[i];
        int day = days[i];
        Real expected = prices[i];
        Real tolerance = tol[i];

        Size futureFixings = int(std::floor(day / 7.0));
        std::vector<Date> fixingDates(futureFixings);

        Date expiryDate = today + day * Days;

        // I suppose "weekly fixings" roughly means this?
        for (int i = futureFixings - 1; i >= 0; i--)
        {
            fixingDates[i] = expiryDate - i * 7;
        }

        ext::shared_ptr<Exercise> europeanExercise(new EuropeanExercise(expiryDate));
        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strike));

        DiscreteAveragingAsianOption option(averageType, runningAccumulator, pastFixings, fixingDates, payoff,
                                            europeanExercise);
        option.setPricingEngine(engine);

        Real calculated = option.NPV();

        if (std::fabs(calculated - expected) > tolerance)
        {
            REPORT_FAILURE("value", averageType, 1.0, 0.0, std::vector<Date>(), payoff, europeanExercise, spot->value(),
                           qRate->value(), rRate->value(), today, std::sqrt(v0), expected, calculated, tolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testMCDiscreteGeometricAveragePriceHeston, *precondition(if_speed(Fast)))
{

    BOOST_TEST_MESSAGE("Testing MC discrete geometric average-price Asians under Heston...");

    // 30-day options need wider tolerance due to uncertainty around what "weekly
    // fixing" dates mean over a 30-day month!
    Real tol[] = {4.0e-2, 2.0e-2, 2.0e-2, 4.0e-2, 8.0e-2, 2.0e-1, 1.0e-1, 4.0e-2, 3.0e-2,
                  2.0e-2, 9.0e-2, 2.0e-1, 2.0e-2, 1.0e-2, 2.0e-2, 2.0e-2, 7.0e-2, 2.0e-1};

    DayCounter dc = Actual365Fixed();
    Date today = Settings::instance().evaluationDate();

    Handle<Quote> spot(ext::shared_ptr<Quote>(new SimpleQuote(100)));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.05));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);

    Real v0 = 0.09;
    Real kappa = 1.15;
    Real theta = 0.0348;
    Real sigma = 0.39;
    Real rho = -0.64;

    ext::shared_ptr<HestonProcess> hestonProcess(new HestonProcess(
        Handle<YieldTermStructure>(rTS), Handle<YieldTermStructure>(qTS), spot, v0, kappa, theta, sigma, rho));

    ext::shared_ptr<PricingEngine> engine =
        MakeMCDiscreteGeometricAPHestonEngine<LowDiscrepancy>(hestonProcess).withSamples(8191).withSeed(43);

    testDiscreteGeometricAveragePriceHeston(engine, tol);
}

BOOST_AUTO_TEST_CASE(testMCDiscreteArithmeticAveragePrice, *precondition(if_speed(Fast)))
{

    BOOST_TEST_MESSAGE("Testing Monte Carlo discrete arithmetic average-price Asians...");

    // data from "Asian Option", Levy, 1997
    // in "Exotic Options: The State of the Art",
    // edited by Clewlow, Strickland
    DiscreteAverageData cases4[] = {
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 2, 0.13, true, 1.3942835683},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 4, 0.13, true, 1.5852442983},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 8, 0.13, true, 1.66970673},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 12, 0.13, true, 1.6980019214},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 26, 0.13, true, 1.7255070456},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 52, 0.13, true, 1.7401553533},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 100, 0.13, true, 1.7478303712},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 250, 0.13, true, 1.7490291943},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 500, 0.13, true, 1.7515113291},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 1000, 0.13, true, 1.7537344885},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 2, 0.13, true, 1.8496053697},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 4, 0.13, true, 2.0111495205},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 8, 0.13, true, 2.0852138818},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 12, 0.13, true, 2.1105094397},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 26, 0.13, true, 2.1346526695},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 52, 0.13, true, 2.147489651},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 100, 0.13, true, 2.154728109},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 250, 0.13, true, 2.1564276565},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 500, 0.13, true, 2.1594238588},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 1000, 0.13, true, 2.1595367326},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 2, 0.13, true, 2.63315092584},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 4, 0.13, true, 2.76723962361},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 8, 0.13, true, 2.83124836881},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 12, 0.13, true, 2.84290301412},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 26, 0.13, true, 2.88179560417},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 52, 0.13, true, 2.88447044543},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 100, 0.13, true, 2.89985329603},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 250, 0.13, true, 2.90047296063},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 500, 0.13, true, 2.89813412160},
        {Option::Put, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 1000, 0.13, true, 2.89703362437}};

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(100.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.03));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.06));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.20));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    const ext::shared_ptr<BlackScholesMertonProcess> stochProcess = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(spot), Handle<YieldTermStructure>(qTS), Handle<YieldTermStructure>(rTS),
        Handle<BlackVolTermStructure>(volTS));

    const ext::shared_ptr<PricingEngine> fdEngine =
        ext::make_shared<FdBlackScholesAsianEngine>(stochProcess, 100, 100, 100);

    const ext::shared_ptr<PricingEngine> twEngine = ext::make_shared<TurnbullWakemanAsianEngine>(stochProcess);

    const ext::shared_ptr<PricingEngine> choiEngine = ext::make_shared<ChoiAsianEngine>(stochProcess, 10, 2 << 12);


    Average::Type averageType = Average::Arithmetic;
    Real runningSum = 0.0;
    Size pastFixings = 0;
    for (auto& l : cases4)
    {
        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(l.type, l.strike));

        Time dt = l.length / (l.fixings - 1);
        std::vector<Time> timeIncrements(l.fixings);
        std::vector<Date> fixingDates(l.fixings);
        timeIncrements[0] = l.first;
        fixingDates[0] = today + timeToDays(timeIncrements[0]);
        for (Size i = 1; i < l.fixings; i++)
        {
            timeIncrements[i] = i * dt + l.first;
            fixingDates[i] = today + timeToDays(timeIncrements[i]);
        }
        ext::shared_ptr<Exercise> exercise(new EuropeanExercise(fixingDates[l.fixings - 1]));

        spot->setValue(l.underlying);
        qRate->setValue(l.dividendYield);
        rRate->setValue(l.riskFreeRate);
        vol->setValue(l.volatility);

        const ext::shared_ptr<PricingEngine> engine = MakeMCDiscreteArithmeticAPEngine<LowDiscrepancy>(stochProcess)
                                                          .withSamples(2047)
                                                          .withControlVariate(l.controlVariate);

        DiscreteAveragingAsianOption option(averageType, runningSum, pastFixings, fixingDates, payoff, exercise);
        option.setPricingEngine(engine);

        Real calculated = option.NPV();
        Real expected = l.result;
        Real tolerance = 2.0e-2;
        if (std::fabs(calculated - expected) > tolerance)
        {
            REPORT_FAILURE("value", averageType, runningSum, pastFixings, fixingDates, payoff, exercise, spot->value(),
                           qRate->value(), rRate->value(), today, vol->value(), expected, calculated, tolerance);
        }

        if (l.fixings < 100)
        {
            option.setPricingEngine(fdEngine);
            calculated = option.NPV();
            if (std::fabs(calculated - expected) > tolerance)
            {
                BOOST_TEST_MESSAGE("The consistency check of the PDE engine failed");
                REPORT_FAILURE("value", averageType, runningSum, pastFixings, fixingDates, payoff, exercise,
                               spot->value(), qRate->value(), rRate->value(), today, vol->value(), expected, calculated,
                               tolerance);
            }
        }

        option.setPricingEngine(twEngine);
        calculated = option.NPV();
        tolerance = 3.0e-2;
        if (std::fabs(calculated - expected) > tolerance)
        {
            BOOST_TEST_MESSAGE("The consistency check of the analytic approximation engine failed");
            REPORT_FAILURE("value", averageType, runningSum, pastFixings, fixingDates, payoff, exercise, spot->value(),
                           qRate->value(), rRate->value(), today, vol->value(), expected, calculated, tolerance);
        }

        if (l.fixings < 100)
        {
            option.setPricingEngine(choiEngine);
            calculated = option.NPV();
            if (std::fabs(calculated - expected) > tolerance)
            {
                BOOST_TEST_MESSAGE("The consistency check of the Choi Asian engine failed");
                REPORT_FAILURE("value", averageType, runningSum, pastFixings, fixingDates, payoff, exercise,
                               spot->value(), qRate->value(), rRate->value(), today, vol->value(), expected, calculated,
                               tolerance);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testMCDiscreteArithmeticAveragePriceHeston, *precondition(if_speed(Slow)))
{

    BOOST_TEST_MESSAGE("Testing Monte Carlo discrete arithmetic average-price Asians in Heston model...");

    // data from "A numerical method to price exotic path-dependent
    // options on an underlying described by the Heston stochastic
    // volatility model", Ballestra, Pacelli and Zirilli, Journal
    // of Banking & Finance, 2007 (section 4 - Numerical Results)

    // nb. for Heston, the volatility param below is ignored
    DiscreteAverageData cases[] = {
        {Option::Call, 120.0, 100.0, 0.0, 0.05, 1.0 / 12.0, 11.0 / 12.0, 12, 0.1, false, 22.50}};

    Real vol = 0.3;
    Real v0 = vol * vol;
    Real kappa = 11.35;
    Real theta = 0.022;
    Real sigma = 0.618;
    Real rho = -0.5;

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(100.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.03));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.06));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);

    Average::Type averageType = Average::Arithmetic;
    Real runningSum = 0.0;
    Size pastFixings = 0;

    for (auto& l : cases)
    {

        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(l.type, l.strike));

        Time dt = l.length / (l.fixings - 1);
        std::vector<Time> timeIncrements(l.fixings);
        std::vector<Date> fixingDates(l.fixings);
        timeIncrements[0] = l.first;
        fixingDates[0] = today + Integer(timeIncrements[0] * 365.25);
        for (Size i = 1; i < l.fixings; i++)
        {
            timeIncrements[i] = i * dt + l.first;
            fixingDates[i] = today + Integer(timeIncrements[i] * 365.25);
        }
        ext::shared_ptr<Exercise> exercise(new EuropeanExercise(fixingDates[l.fixings - 1]));

        spot->setValue(l.underlying);
        qRate->setValue(l.dividendYield);
        rRate->setValue(l.riskFreeRate);

        ext::shared_ptr<HestonProcess> hestonProcess(
            new HestonProcess(Handle<YieldTermStructure>(rTS), Handle<YieldTermStructure>(qTS), Handle<Quote>(spot), v0,
                              kappa, theta, sigma, rho));

        ext::shared_ptr<PricingEngine> engine =
            MakeMCDiscreteArithmeticAPHestonEngine<LowDiscrepancy>(hestonProcess).withSeed(42).withSamples(4095);

        DiscreteAveragingAsianOption option(averageType, runningSum, pastFixings, fixingDates, payoff, exercise);
        option.setPricingEngine(engine);

        Real calculated = option.NPV();
        Real expected = l.result;
        // Bounds given in paper, "22.48 to 22.52"
        Real tolerance = 5.0e-2;

        if (std::fabs(calculated - expected) > tolerance)
        {
            REPORT_FAILURE("value", averageType, runningSum, pastFixings, fixingDates, payoff, exercise, spot->value(),
                           qRate->value(), rRate->value(), today, vol, expected, calculated, tolerance);
        }

        // Also test the control variate version of the pricer
        ext::shared_ptr<PricingEngine> engine2 = MakeMCDiscreteArithmeticAPHestonEngine<LowDiscrepancy>(hestonProcess)
                                                     .withSeed(42)
                                                     .withSteps(48)
                                                     .withSamples(4095)
                                                     .withControlVariate(true);

        option.setPricingEngine(engine2);

        Real calculatedCV = option.NPV();
        Real expectedCV = l.result;
        tolerance = 3.0e-2;

        if (std::fabs(calculatedCV - expectedCV) > tolerance)
        {
            REPORT_FAILURE("value", averageType, runningSum, pastFixings, fixingDates, payoff, exercise, spot->value(),
                           qRate->value(), rRate->value(), today, vol, expectedCV, calculatedCV, tolerance);
        }
    }

    // An additional dataset using the Heston parameters coming from "General lower
    // bounds for arithmetic Asian option prices", Applied Mathematical Finance 15(2)
    // 123-149 (2008), by Albrecher, H., Mayer, P., and Schoutens, W. The numerical
    // accuracy of prices given in Table 6 is low, but higher accuracy prices for the
    // same parameters and options are reported by in "Pricing bounds and approximations
    // for discrete arithmetic Asian options under time-changed Levy processes" by Zeng,
    // P.P., and Kwok Y.K. (2013) in Table 4.
    Real strikes[] = {60.0, 80.0, 100.0, 120.0, 140.0};
    Real prices[] = {42.5990, 29.3698, 18.2360, 10.0565, 4.9609};

    Real v02 = 0.0175;
    Real kappa2 = 1.5768;
    Real theta2 = 0.0398;
    Real sigma2 = 0.5751;
    Real rho2 = -0.5711;

    DayCounter dc2 = Actual365Fixed();

    ext::shared_ptr<SimpleQuote> spot2(new SimpleQuote(100.0));
    ext::shared_ptr<SimpleQuote> qRate2(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS2 = flatRate(today, qRate2, dc2);
    ext::shared_ptr<SimpleQuote> rRate2(new SimpleQuote(0.03));
    ext::shared_ptr<YieldTermStructure> rTS2 = flatRate(today, rRate2, dc2);

    ext::shared_ptr<HestonProcess> hestonProcess2(
        new HestonProcess(Handle<YieldTermStructure>(rTS2), Handle<YieldTermStructure>(qTS2), Handle<Quote>(spot2), v02,
                          kappa2, theta2, sigma2, rho2));

    ext::shared_ptr<PricingEngine> engine3 = MakeMCDiscreteArithmeticAPHestonEngine<LowDiscrepancy>(hestonProcess2)
                                                 .withSeed(42)
                                                 .withSteps(180)
                                                 .withSamples(8191);

    ext::shared_ptr<PricingEngine> engine4 = MakeMCDiscreteArithmeticAPHestonEngine<LowDiscrepancy>(hestonProcess2)
                                                 .withSeed(42)
                                                 .withSteps(180)
                                                 .withSamples(8191)
                                                 .withControlVariate(true);

    std::vector<Date> fixingDates(120);
    for (Size i = 1; i <= 120; i++)
    {
        fixingDates[i - 1] = today + Period(i, Months);
    }

    ext::shared_ptr<Exercise> exercise(new EuropeanExercise(fixingDates[119]));

    for (Size i = 0; i < std::size(prices); i++)
    {
        Real strike = strikes[i];
        Real expected = prices[i];

        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(Option::Call, strike));

        DiscreteAveragingAsianOption option(averageType, runningSum, pastFixings, fixingDates, payoff, exercise);

        option.setPricingEngine(engine3);
        Real calculated = option.NPV();
        Real tolerance = 9.0e-2;

        if (std::fabs(calculated - expected) > tolerance)
        {
            REPORT_FAILURE("value", averageType, runningSum, pastFixings, fixingDates, payoff, exercise, spot->value(),
                           qRate2->value(), rRate2->value(), today, vol, expected, calculated, tolerance);
        }

        option.setPricingEngine(engine4);
        calculated = option.NPV();
        tolerance = 3.0e-2;

        if (std::fabs(calculated - expected) > tolerance)
        {
            REPORT_FAILURE("value", averageType, runningSum, pastFixings, fixingDates, payoff, exercise, spot->value(),
                           qRate2->value(), rRate2->value(), today, vol, expected, calculated, tolerance);
        }
    }
}


BOOST_AUTO_TEST_CASE(testMCDiscreteArithmeticAverageStrike)
{

    BOOST_TEST_MESSAGE("Testing Monte Carlo discrete arithmetic average-strike Asians...");

    // data from "Asian Option", Levy, 1997
    // in "Exotic Options: The State of the Art",
    // edited by Clewlow, Strickland
    DiscreteAverageData cases5[] = {
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 2, 0.13, true, 1.51917595129},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 4, 0.13, true, 1.67940165674},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 8, 0.13, true, 1.75371215251},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 12, 0.13, true, 1.77595318693},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 26, 0.13, true, 1.81430536630},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 52, 0.13, true, 1.82269246898},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 100, 0.13, true, 1.83822402464},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 250, 0.13, true, 1.83875059026},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 500, 0.13, true, 1.83750703638},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 0.0, 11.0 / 12.0, 1000, 0.13, true, 1.83887181884},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 2, 0.13, true, 1.51154400089},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 4, 0.13, true, 1.67103508506},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 8, 0.13, true, 1.74529684070},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 12, 0.13, true, 1.76667074564},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 26, 0.13, true, 1.80528400613},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 52, 0.13, true, 1.81400883891},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 100, 0.13, true, 1.82922901451},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 250, 0.13, true, 1.82937111773},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 500, 0.13, true, 1.82826193186},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 1.0 / 12.0, 11.0 / 12.0, 1000, 0.13, true, 1.82967846654},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 2, 0.13, true, 1.49648170891},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 4, 0.13, true, 1.65443100462},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 8, 0.13, true, 1.72817806731},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 12, 0.13, true, 1.74877367895},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 26, 0.13, true, 1.78733801988},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 52, 0.13, true, 1.79624826757},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 100, 0.13, true, 1.81114186876},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 250, 0.13, true, 1.81101152587},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 500, 0.13, true, 1.81002311939},
        {Option::Call, 90.0, 87.0, 0.06, 0.025, 3.0 / 12.0, 11.0 / 12.0, 1000, 0.13, true, 1.81145760308}};

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(100.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.03));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.06));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.20));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    Average::Type averageType = Average::Arithmetic;
    Real runningSum = 0.0;
    Size pastFixings = 0;
    for (auto& l : cases5)
    {

        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(l.type, l.strike));

        Time dt = l.length / (l.fixings - 1);
        std::vector<Time> timeIncrements(l.fixings);
        std::vector<Date> fixingDates(l.fixings);
        timeIncrements[0] = l.first;
        fixingDates[0] = today + timeToDays(timeIncrements[0]);
        for (Size i = 1; i < l.fixings; i++)
        {
            timeIncrements[i] = i * dt + l.first;
            fixingDates[i] = today + timeToDays(timeIncrements[i]);
        }
        ext::shared_ptr<Exercise> exercise(new EuropeanExercise(fixingDates[l.fixings - 1]));

        spot->setValue(l.underlying);
        qRate->setValue(l.dividendYield);
        rRate->setValue(l.riskFreeRate);
        vol->setValue(l.volatility);

        ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
            new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

        ext::shared_ptr<PricingEngine> engine =
            MakeMCDiscreteArithmeticASEngine<LowDiscrepancy>(stochProcess).withSeed(3456789).withSamples(1023);

        DiscreteAveragingAsianOption option(averageType, runningSum, pastFixings, fixingDates, payoff, exercise);
        option.setPricingEngine(engine);

        Real calculated = option.NPV();
        Real expected = l.result;
        Real tolerance = 2.0e-2;
        if (std::fabs(calculated - expected) > tolerance)
        {
            REPORT_FAILURE("value", averageType, runningSum, pastFixings, fixingDates, payoff, exercise, spot->value(),
                           qRate->value(), rRate->value(), today, vol->value(), expected, calculated, tolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testMCDiscreteArithmeticAverageStrikeExerciseDate)
{

    BOOST_TEST_MESSAGE("Testing that MC arithmetic average-strike Asian is sensitive to exercise date...");

    // Issue #646: the engine was insensitive to exercise date because
    // timeGrid() did not include it.

    Date today = Date::todaysDate();
    DayCounter dc = Actual360();

    auto spot = ext::make_shared<SimpleQuote>(90.0);
    auto qRate = ext::make_shared<SimpleQuote>(0.0);
    auto rRate = ext::make_shared<SimpleQuote>(0.0);
    auto vol = ext::make_shared<SimpleQuote>(0.20);

    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    auto stochProcess = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(spot), Handle<YieldTermStructure>(qTS), Handle<YieldTermStructure>(rTS),
        Handle<BlackVolTermStructure>(volTS));

    auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, 90.0);
    Average::Type averageType = Average::Arithmetic;
    Real runningSum = 0.0;
    Size pastFixings = 0;

    // monthly fixings for 6 months
    std::vector<Date> fixingDates;
    for (Size i = 0; i <= 6; i++)
        fixingDates.push_back(today + Period(i, Months));

    // price with exercise at last fixing
    auto exercise1 = ext::make_shared<EuropeanExercise>(fixingDates.back());
    DiscreteAveragingAsianOption option1(averageType, runningSum, pastFixings, fixingDates, payoff, exercise1);
    option1.setPricingEngine(
        MakeMCDiscreteArithmeticASEngine<LowDiscrepancy>(stochProcess).withSeed(42).withSamples(8191));
    Real price1 = option1.NPV();

    // price with exercise 3 months after last fixing
    auto exercise2 = ext::make_shared<EuropeanExercise>(fixingDates.back() + Period(3, Months));
    DiscreteAveragingAsianOption option2(averageType, runningSum, pastFixings, fixingDates, payoff, exercise2);
    option2.setPricingEngine(
        MakeMCDiscreteArithmeticASEngine<LowDiscrepancy>(stochProcess).withSeed(42).withSamples(8191));
    Real price2 = option2.NPV();

    // with r=q=0 and vol>0, a later exercise date must give a higher price
    if (price2 <= price1)
        BOOST_FAIL("average-strike Asian option should be sensitive to "
                   "exercise date: price with exercise at last fixing = "
                   << std::setprecision(16) << std::scientific << price1
                   << ", price with exercise 3 months later = " << price2);
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAveragePriceGreeks)
{

    BOOST_TEST_MESSAGE("Testing discrete-averaging geometric Asian greeks...");

    std::map<std::string, Real> calculated, expected, tolerance;
    tolerance["delta"] = 1.0e-5;
    tolerance["gamma"] = 1.0e-5;
    tolerance["theta"] = 1.0e-5;
    tolerance["rho"] = 1.0e-5;
    tolerance["divRho"] = 1.0e-5;
    tolerance["vega"] = 1.0e-5;

    Option::Type types[] = {Option::Call, Option::Put};
    Real underlyings[] = {100.0};
    Real strikes[] = {90.0, 100.0, 110.0};
    Rate qRates[] = {0.04, 0.05, 0.06};
    Rate rRates[] = {0.01, 0.05, 0.15};
    Integer lengths[] = {1, 2};
    Volatility vols[] = {0.11, 0.50, 1.20};

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();
    Settings::instance().evaluationDate() = today;

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    Handle<YieldTermStructure> qTS(flatRate(qRate, dc));
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    Handle<YieldTermStructure> rTS(flatRate(rRate, dc));
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));
    Handle<BlackVolTermStructure> volTS(flatVol(vol, dc));

    ext::shared_ptr<BlackScholesMertonProcess> process(
        new BlackScholesMertonProcess(Handle<Quote>(spot), qTS, rTS, volTS));

    for (auto& type : types)
    {
        for (Real strike : strikes)
        {
            for (int length : lengths)
            {

                ext::shared_ptr<EuropeanExercise> maturity(new EuropeanExercise(today + length * Years));

                ext::shared_ptr<PlainVanillaPayoff> payoff(new PlainVanillaPayoff(type, strike));

                Real runningAverage = 120;
                Size pastFixings = 1;

                std::vector<Date> fixingDates;
                for (Date d = today + 3 * Months; d <= maturity->lastDate(); d += 3 * Months)
                    fixingDates.push_back(d);


                ext::shared_ptr<PricingEngine> engine(new AnalyticDiscreteGeometricAveragePriceAsianEngine(process));

                DiscreteAveragingAsianOption option(Average::Geometric, runningAverage, pastFixings, fixingDates,
                                                    payoff, maturity);
                option.setPricingEngine(engine);

                for (Real u : underlyings)
                {
                    for (Real m : qRates)
                    {
                        for (Real n : rRates)
                        {
                            for (Real v : vols)
                            {

                                Rate q = m, r = n;
                                spot->setValue(u);
                                qRate->setValue(q);
                                rRate->setValue(r);
                                vol->setValue(v);

                                Real value = option.NPV();
                                calculated["delta"] = option.delta();
                                calculated["gamma"] = option.gamma();
                                calculated["theta"] = option.theta();
                                calculated["rho"] = option.rho();
                                calculated["divRho"] = option.dividendRho();
                                calculated["vega"] = option.vega();

                                if (value > spot->value() * 1.0e-5)
                                {
                                    // perturb spot and get delta and gamma
                                    Real du = u * 1.0e-4;
                                    spot->setValue(u + du);
                                    Real value_p = option.NPV(), delta_p = option.delta();
                                    spot->setValue(u - du);
                                    Real value_m = option.NPV(), delta_m = option.delta();
                                    spot->setValue(u);
                                    expected["delta"] = (value_p - value_m) / (2 * du);
                                    expected["gamma"] = (delta_p - delta_m) / (2 * du);

                                    // perturb rates and get rho and dividend rho
                                    Spread dr = r * 1.0e-4;
                                    rRate->setValue(r + dr);
                                    value_p = option.NPV();
                                    rRate->setValue(r - dr);
                                    value_m = option.NPV();
                                    rRate->setValue(r);
                                    expected["rho"] = (value_p - value_m) / (2 * dr);

                                    Spread dq = q * 1.0e-4;
                                    qRate->setValue(q + dq);
                                    value_p = option.NPV();
                                    qRate->setValue(q - dq);
                                    value_m = option.NPV();
                                    qRate->setValue(q);
                                    expected["divRho"] = (value_p - value_m) / (2 * dq);

                                    // perturb volatility and get vega
                                    Volatility dv = v * 1.0e-4;
                                    vol->setValue(v + dv);
                                    value_p = option.NPV();
                                    vol->setValue(v - dv);
                                    value_m = option.NPV();
                                    vol->setValue(v);
                                    expected["vega"] = (value_p - value_m) / (2 * dv);

                                    // perturb date and get theta
                                    Time dT = dc.yearFraction(today - 1, today + 1);
                                    Settings::instance().evaluationDate() = today - 1;
                                    value_m = option.NPV();
                                    Settings::instance().evaluationDate() = today + 1;
                                    value_p = option.NPV();
                                    Settings::instance().evaluationDate() = today;
                                    expected["theta"] = (value_p - value_m) / dT;

                                    // compare
                                    std::map<std::string, Real>::iterator it;
                                    for (it = calculated.begin(); it != calculated.end(); ++it)
                                    {
                                        std::string greek = it->first;
                                        Real expct = expected[greek], calcl = calculated[greek], tol = tolerance[greek];
                                        Real error = relativeError(expct, calcl, u);
                                        if (error > tol)
                                        {
                                            REPORT_FAILURE(greek, Average::Geometric, runningAverage, pastFixings,
                                                           std::vector<Date>(), payoff, maturity, u, q, r, today, v,
                                                           expct, calcl, tol);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testPastFixings)
{

    BOOST_TEST_MESSAGE("Testing use of past fixings in Asian options...");

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(100.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.03));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.06));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.20));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(Option::Put, 100.0));


    ext::shared_ptr<Exercise> exercise(new EuropeanExercise(today + 1 * Years));

    ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
        new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

    // MC arithmetic average-price

    Real runningSum = 0.0;
    Size pastFixings = 0;
    std::vector<Date> fixingDates1;
    for (Integer i = 0; i <= 12; ++i)
        fixingDates1.push_back(today + i * Months);

    DiscreteAveragingAsianOption option1(Average::Arithmetic, runningSum, pastFixings, fixingDates1, payoff, exercise);

    pastFixings = 2;
    runningSum = pastFixings * spot->value() * 0.8;
    std::vector<Date> fixingDates2;
    for (Integer i = -2; i <= 12; ++i)
        fixingDates2.push_back(today + i * Months);

    DiscreteAveragingAsianOption option2(Average::Arithmetic, runningSum, pastFixings, fixingDates2, payoff, exercise);

    ext::shared_ptr<PricingEngine> engine =
        MakeMCDiscreteArithmeticAPEngine<LowDiscrepancy>(stochProcess).withSamples(2047);

    option1.setPricingEngine(engine);
    option2.setPricingEngine(engine);

    Real price1 = option1.NPV();
    Real price2 = option2.NPV();

    if (close(price1, price2))
    {
        BOOST_ERROR("past fixings had no effect on arithmetic average-price option"
                    << "\n  without fixings: " << price1 << "\n  with fixings:    " << price2);
    }

    // Test past-fixings-as-a-vector interface

    std::vector<Real> allPastFixings = {spot->value() * 0.8, spot->value() * 0.8};

    DiscreteAveragingAsianOption option1a(Average::Arithmetic, fixingDates1, payoff, exercise);

    DiscreteAveragingAsianOption option2a(Average::Arithmetic, fixingDates2, payoff, exercise, allPastFixings);

    option1a.setPricingEngine(engine);
    option2a.setPricingEngine(engine);

    Real price1a = option1a.NPV();
    Real price2a = option2a.NPV();

    if (std::fabs(price1 - price1a) > 1e-8)
    {
        BOOST_ERROR("Unseasoned option prices do not match in old and new interface"
                    << "\n  Old Interface: " << price1 << "\n  New Interface: " << price1a);
    }

    if (std::fabs(price2 - price2a) > 1e-8)
    {
        BOOST_ERROR("Seasoned option prices do not match in old and new interface" << "\n  Old Interface: " << price2
                                                                                   << "\n  New Interface: " << price2a);
    }

    // MC arithmetic average-strike

    engine = MakeMCDiscreteArithmeticASEngine<LowDiscrepancy>(stochProcess).withSamples(2047);

    option1.setPricingEngine(engine);
    option2.setPricingEngine(engine);

    price1 = option1.NPV();
    price2 = option2.NPV();

    if (close(price1, price2))
    {
        BOOST_ERROR("past fixings had no effect on arithmetic average-strike option"
                    << "\n  without fixings: " << price1 << "\n  with fixings:    " << price2);
    }

    // analytic geometric average-price

    Real runningProduct = 1.0;
    pastFixings = 0;

    DiscreteAveragingAsianOption option3(Average::Geometric, runningProduct, pastFixings, fixingDates1, payoff,
                                         exercise);

    pastFixings = 2;
    runningProduct = spot->value() * spot->value();

    DiscreteAveragingAsianOption option4(Average::Geometric, runningProduct, pastFixings, fixingDates2, payoff,
                                         exercise);

    engine = ext::shared_ptr<PricingEngine>(new AnalyticDiscreteGeometricAveragePriceAsianEngine(stochProcess));

    option3.setPricingEngine(engine);
    option4.setPricingEngine(engine);

    Real price3 = option3.NPV();
    Real price4 = option4.NPV();

    if (close(price3, price4))
    {
        BOOST_ERROR("past fixings had no effect on geometric average-price option"
                    << "\n  without fixings: " << price3 << "\n  with fixings:    " << price4);
    }

    // MC geometric average-price

    engine = MakeMCDiscreteGeometricAPEngine<LowDiscrepancy>(stochProcess).withSamples(2047);

    option3.setPricingEngine(engine);
    option4.setPricingEngine(engine);

    price3 = option3.NPV();
    price4 = option4.NPV();

    if (close(price3, price4))
    {
        BOOST_ERROR("past fixings had no effect on geometric average-price option"
                    << "\n  without fixings: " << price3 << "\n  with fixings:    " << price4);
    }
}

BOOST_AUTO_TEST_CASE(testPastFixingsModelDependency)
{

    BOOST_TEST_MESSAGE("Testing use of past fixings in Asian options where model dependency is flagged...");

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(100.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.03));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.06));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.20));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    ext::shared_ptr<StrikedTypePayoff> call_payoff(new PlainVanillaPayoff(Option::Call, 20.0));
    ext::shared_ptr<StrikedTypePayoff> put_payoff(new PlainVanillaPayoff(Option::Put, 20.0));

    std::vector<Date> fixingDates = {today - 6 * Weeks, today - 2 * Weeks, today + 2 * Weeks, today + 6 * Weeks};

    ext::shared_ptr<Exercise> exercise(new EuropeanExercise(today + 6 * Weeks));

    ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
        new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

    // Test guaranteed exercise (calls) and permanent OTMness (puts), with the average price TW
    // engine

    ext::shared_ptr<PricingEngine> engine =
        ext::shared_ptr<PricingEngine>(new TurnbullWakemanAsianEngine(stochProcess));

    std::vector<Real> allPastFixings = {spot->value(), spot->value()};

    DiscreteAveragingAsianOption call_option(Average::Arithmetic, fixingDates, call_payoff, exercise, allPastFixings);
    DiscreteAveragingAsianOption put_option(Average::Arithmetic, fixingDates, put_payoff, exercise, allPastFixings);

    call_option.setPricingEngine(engine);
    put_option.setPricingEngine(engine);

    // The expected call NPV is equal to that of an averaging forward over the same fixing dates,
    // since exercise is guaranteed
    Real expected_call_option_npv =
        rTS->discount(exercise->lastDate()) *
        ((100.0 + 100.0 + 100.0 * qTS->discount(fixingDates[2]) / rTS->discount(fixingDates[2]) +
          100.0 * qTS->discount(fixingDates[3]) / rTS->discount(fixingDates[3])) /
             fixingDates.size() -
         call_payoff->strike());

    BOOST_CHECK_EQUAL(call_option.NPV(), expected_call_option_npv);
    BOOST_CHECK_EQUAL(put_option.NPV(), 0.0);

    // Compare greeks to numerical greeks
    Real dS = 0.001;
    Real callPrice = call_option.NPV();
    Real putPrice = put_option.NPV();
    Real callDelta = call_option.delta();
    Real callGamma = call_option.gamma();
    Real putDelta = put_option.delta();
    Real putGamma = put_option.gamma();

    ext::shared_ptr<SimpleQuote> spotUp(new SimpleQuote(100.0 + dS));
    ext::shared_ptr<SimpleQuote> spotDown(new SimpleQuote(100.0 - dS));

    ext::shared_ptr<BlackScholesMertonProcess> stochProcessUp(
        new BlackScholesMertonProcess(Handle<Quote>(spotUp), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

    ext::shared_ptr<BlackScholesMertonProcess> stochProcessDown(
        new BlackScholesMertonProcess(Handle<Quote>(spotDown), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

    ext::shared_ptr<PricingEngine> engineUp(new TurnbullWakemanAsianEngine(stochProcessUp));

    ext::shared_ptr<PricingEngine> engineDown(new TurnbullWakemanAsianEngine(stochProcessDown));

    call_option.setPricingEngine(engineUp);
    Real callCalculatedUp = call_option.NPV();
    put_option.setPricingEngine(engineUp);
    Real putCalculatedUp = put_option.NPV();

    call_option.setPricingEngine(engineDown);
    Real callCalculatedDown = call_option.NPV();
    put_option.setPricingEngine(engineDown);
    Real putCalculatedDown = put_option.NPV();

    Real callDeltaBump = (callCalculatedUp - callCalculatedDown) / (2 * dS);
    Real callGammaBump = (callCalculatedUp + callCalculatedDown - 2 * callPrice) / (dS * dS);

    Real putDeltaBump = (putCalculatedUp - putCalculatedDown) / (2 * dS);
    Real putGammaBump = (putCalculatedUp + putCalculatedDown - 2 * putPrice) / (dS * dS);

    Real tolerance = 1.0e-8;
    if (std::fabs(callDeltaBump - callDelta) > tolerance)
    {
        BOOST_ERROR("Seasoned analytic call delta did not match numerical delta:"
                    << "\n    analytic delta:  " << callDelta << "\n    bump delta:      " << callDeltaBump
                    << "\n    error:           " << std::fabs(callDeltaBump - callDelta));
    }
    if (std::fabs(callGammaBump - callGamma) > tolerance)
    {
        BOOST_ERROR("Seasoned analytic call gamma did not match numerical gamma:"
                    << "\n    analytic gamma:  " << callGamma << "\n    bump gamma:      " << callGammaBump
                    << "\n    error:           " << std::fabs(callGammaBump - callGamma));
    }
    if (std::fabs(putDeltaBump - putDelta) > tolerance)
    {
        BOOST_ERROR("Seasoned analytic put delta did not match numerical delta:"
                    << "\n    analytic delta:  " << putDelta << "\n    bump delta:      " << putDeltaBump
                    << "\n    error:           " << std::fabs(putDeltaBump - putDelta));
    }
    if (std::fabs(putGammaBump - putGamma) > tolerance)
    {
        BOOST_ERROR("Seasoned analytic put gamma did not match numerical gamma:"
                    << "\n    analytic gamma:  " << putGamma << "\n    bump gamma:      " << putGammaBump
                    << "\n    error:           " << std::fabs(putGammaBump - putGamma));
    }
}

BOOST_AUTO_TEST_CASE(testAllFixingsInThePast)
{

    BOOST_TEST_MESSAGE("Testing Asian options with all fixing dates in the past...");

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(100.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.005));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.01));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.20));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(vol, dc);

    ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
        new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

    Date exerciseDate = today + 2 * Weeks;
    Date startDate = exerciseDate - 1 * Years;
    std::vector<Date> fixingDates;
    fixingDates.reserve(12);
    for (Integer i = 0; i < 12; ++i)
        fixingDates.push_back(startDate + i * Months);
    Size pastFixings = 12;

    ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(Option::Put, 100.0));
    ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exerciseDate));

    // MC arithmetic average-price

    Real runningSum = pastFixings * spot->value();

    DiscreteAveragingAsianOption option1(Average::Arithmetic, runningSum, pastFixings, fixingDates, payoff, exercise);
    option1.setPricingEngine(MakeMCDiscreteArithmeticAPEngine<LowDiscrepancy>(stochProcess).withSamples(2047));

    // MC arithmetic average-strike

    DiscreteAveragingAsianOption option2(Average::Arithmetic, runningSum, pastFixings, fixingDates, payoff, exercise);
    option2.setPricingEngine(MakeMCDiscreteArithmeticASEngine<LowDiscrepancy>(stochProcess).withSamples(2047));

    // MC geometric average-price

    Real runningProduct = std::pow(spot->value(), int(pastFixings));

    DiscreteAveragingAsianOption option3(Average::Geometric, runningProduct, pastFixings, fixingDates, payoff,
                                         exercise);
    option3.setPricingEngine(MakeMCDiscreteGeometricAPEngine<LowDiscrepancy>(stochProcess).withSamples(2047));

    DiscreteAveragingAsianOption option4(Average::Arithmetic, runningSum, pastFixings, fixingDates, payoff, exercise);
    option4.setPricingEngine(ext::make_shared<ChoiAsianEngine>(stochProcess));

    // Check that NPV raises a specific exception instead of crashing.
    // (It used to do that.)

    bool raised = false;
    try
    {
        option1.NPV();
    }
    catch (detail::PastFixingsOnly&)
    {
        raised = true;
    }
    if (!raised)
    {
        BOOST_FAIL("exception expected");
    }

    raised = false;
    try
    {
        option2.NPV();
    }
    catch (detail::PastFixingsOnly&)
    {
        raised = true;
    }
    if (!raised)
    {
        BOOST_FAIL("exception expected");
    }

    raised = false;
    try
    {
        option3.NPV();
    }
    catch (detail::PastFixingsOnly&)
    {
        raised = true;
    }
    if (!raised)
    {
        BOOST_FAIL("exception expected");
    }

    raised = false;
    try
    {
        option4.NPV();
    }
    catch (Error&)
    {
        raised = true;
    }
    if (!raised)
    {
        BOOST_FAIL("exception expected");
    }

    // also check with the evaluation date on last fixing

    Settings::instance().evaluationDate() = fixingDates.back();

    raised = false;
    try
    {
        option1.NPV();
    }
    catch (detail::PastFixingsOnly&)
    {
        raised = true;
    }
    if (!raised)
    {
        BOOST_FAIL("exception expected");
    }

    raised = false;
    try
    {
        option2.NPV();
    }
    catch (detail::PastFixingsOnly&)
    {
        raised = true;
    }
    if (!raised)
    {
        BOOST_FAIL("exception expected");
    }

    raised = false;
    try
    {
        option3.NPV();
    }
    catch (detail::PastFixingsOnly&)
    {
        raised = true;
    }
    if (!raised)
    {
        BOOST_FAIL("exception expected");
    }

    raised = false;
    try
    {
        option4.NPV();
    }
    catch (Error&)
    {
        raised = true;
    }
    if (!raised)
    {
        BOOST_FAIL("exception expected");
    }
}

BOOST_AUTO_TEST_CASE(testTurnbullWakemanEveryFixingKnown)
{
    BOOST_TEST_MESSAGE("Testing Turnbull-Wakeman engine with every fixing known...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const auto riskFree = flatRate(today, 0.03, dc);
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.01, dc)),
        Handle<YieldTermStructure>(riskFree), Handle<BlackVolTermStructure>(flatVol(today, 0.25, dc)));
    const auto engine = ext::make_shared<TurnbullWakemanAsianEngine>(process);

    std::vector<Date> pastDates;
    for (Integer i = 12; i > 0; --i)
        pastDates.push_back(today - 30 * i);
    const ext::shared_ptr<Exercise> laterExercise = ext::make_shared<EuropeanExercise>(today + 14);
    const DiscountFactor laterDiscount = riskFree->discount(laterExercise->lastDate());

    for (Option::Type type : {Option::Call, Option::Put})
    {
        for (Real strike : {95.0, 100.0, 105.0})
        {
            BOOST_TEST_CONTEXT(type << ", strike " << strike << ", every fixing past")
            {
                const auto payoff = ext::make_shared<PlainVanillaPayoff>(type, strike);
                DiscreteAveragingAsianOption option(Average::Arithmetic, pastDates, payoff, laterExercise,
                                                    std::vector<Real>(12, 100.0));
                option.setPricingEngine(engine);
                BOOST_CHECK_SMALL(option.NPV() - laterDiscount * (*payoff)(100.0), 1.0e-12);
                BOOST_CHECK_EQUAL(option.delta(), 0.0);
                BOOST_CHECK_EQUAL(option.gamma(), 0.0);
            }
        }
    }

    // Today's fixing is the spot, so it's known too, though the option still moves with it.
    std::vector<Date> datesUntilToday(pastDates.end() - 5, pastDates.end());
    datesUntilToday.push_back(today);
    const ext::shared_ptr<Exercise> soonExercise = ext::make_shared<EuropeanExercise>(today + 2);
    const DiscountFactor soonDiscount = riskFree->discount(soonExercise->lastDate());

    for (Option::Type type : {Option::Call, Option::Put})
    {
        for (Real strike : {95.0, 105.0})
        {
            BOOST_TEST_CONTEXT(type << ", strike " << strike << ", last fixing today")
            {
                const auto payoff = ext::make_shared<PlainVanillaPayoff>(type, strike);
                DiscreteAveragingAsianOption option(Average::Arithmetic, datesUntilToday, payoff, soonExercise,
                                                    std::vector<Real>(5, 100.0));
                option.setPricingEngine(engine);
                const Real expected = soonDiscount * (*payoff)(100.0);
                BOOST_CHECK_SMALL(option.NPV() - expected, 1.0e-12);
                BOOST_CHECK_SMALL(option.delta() - (expected > 0.0 ? int(type) * soonDiscount / 6.0 : 0.0), 1.0e-12);
                BOOST_CHECK_EQUAL(option.gamma(), 0.0);
                BOOST_CHECK_EQUAL(option.result<Real>("sigma"), 0.0);
                const auto spotVols = option.result<std::vector<Real>>("spotVols");
                BOOST_REQUIRE_EQUAL(spotVols.size(), 1U);
                BOOST_CHECK_SMALL(spotVols.front() - 0.25, 1.0e-12);
            }
        }
    }

    DiscreteAveragingAsianOption noFixings(Average::Arithmetic, 0.0, 0, std::vector<Date>(),
                                           ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), laterExercise);
    noFixings.setPricingEngine(engine);
    BOOST_CHECK_EXCEPTION(noFixings.NPV(), Error, ExpectedErrorMessage("no fixings given"));
}

BOOST_AUTO_TEST_CASE(testTurnbullWakemanLowVolatility)
{
    BOOST_TEST_MESSAGE("Testing Turnbull-Wakeman engine at low volatility...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    std::vector<Date> fixingDates;
    for (Integer i = 1; i <= 12; ++i)
        fixingDates.push_back(today + 30 * i);
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + 370);

    // The approximation at 200 digits, with past fixings of 100.  The first groups are
    // struck at the forward, where the value is all in the variance of the average.
    const struct
    {
        Option::Type type;
        Real strike;
        Size pastFixings;
        Rate yield;
        Volatility vol;
        Real expected;
    } cases[] = {{Option::Call, 100.0, 0, 0.03, 0.0, 0.0},
                 {Option::Call, 100.0, 0, 0.03, 1e-08, 2.3571780135560013e-7},
                 {Option::Put, 100.0, 0, 0.03, 1e-08, 2.3571780135560013e-7},
                 {Option::Call, 100.0, 0, 0.03, 1e-06, 2.3571780135560502e-5},
                 {Option::Call, 100.0, 0, 0.03, 0.0001, 0.0023571780140470352},
                 {Option::Call, 100.0, 5, 0.03, 1e-08, 1.6638903625101185e-7},
                 {Option::Put, 100.0, 5, 0.03, 1e-06, 1.6638903625101531e-5},
                 {Option::Call, 100.0, 5, 0.03, 0.0001, 0.0016638903628567307},
                 {Option::Put, 101.07584928597844, 0, 0.01, 0.0, 3.4091532110404864e-15},
                 {Option::Call, 101.07584928597844, 0, 0.01, 1e-08, 2.3877087780495098e-7},
                 {Option::Put, 101.07584928597844, 0, 0.01, 1e-08, 2.3877088121410419e-7},
                 {Option::Call, 101.07584928597844, 0, 0.01, 1e-06, 2.3877087949248675e-5},
                 {Option::Put, 101.07584928597844, 0, 0.01, 0.0001, 0.0023877087955924816},
                 {Option::Call, 100.75942302539653, 5, 0.01, 0.0, 1.0567839308680046e-14},
                 {Option::Put, 100.75942302539653, 5, 0.01, 1e-08, 1.6854414495809985e-7},
                 {Option::Call, 100.75942302539653, 5, 0.01, 1e-06, 1.6854415029486213e-5},
                 {Option::Call, 100.75942302539653, 5, 0.01, 0.0001, 0.001685441502775244},
                 {Option::Call, 95.0, 0, 0.03, 0.0, 4.8502340112612151},
                 {Option::Put, 95.0, 0, 0.03, 0.0, 0.0},
                 {Option::Call, 95.0, 0, 0.03, 1e-06, 4.8502340112612151},
                 {Option::Put, 95.0, 0, 0.03, 1e-06, 0.0},
                 {Option::Call, 96.02205682167951, 0, 0.01, 0.0, 4.9024152192396494},
                 {Option::Put, 96.02205682167951, 0, 0.01, 0.0, 0.0}};

    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.type << ", strike " << c.strike << ", " << c.pastFixings << " past, yield " << c.yield
                                  << ", volatility " << c.vol)
        {
            const auto process =
                ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                                                            Handle<YieldTermStructure>(flatRate(today, c.yield, dc)),
                                                            Handle<YieldTermStructure>(flatRate(today, 0.03, dc)),
                                                            Handle<BlackVolTermStructure>(flatVol(today, c.vol, dc)));
            DiscreteAveragingAsianOption option(Average::Arithmetic, 100.0 * c.pastFixings, c.pastFixings, fixingDates,
                                                ext::make_shared<PlainVanillaPayoff>(c.type, c.strike), exercise);
            option.setPricingEngine(ext::make_shared<TurnbullWakemanAsianEngine>(process));
            BOOST_CHECK_SMALL(option.NPV() - c.expected, 1.0e-12);
        }
    }

    // With one fixing to come, a sixth of a lognormal forward of 100, the second moment is known.
    const Volatility vol = 0.25;
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.03, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.03, dc)), Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
    const Date lastFixing = today + 360;
    DiscreteAveragingAsianOption option(Average::Arithmetic, 500.0, 5, {lastFixing},
                                        ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), exercise);
    option.setPricingEngine(ext::make_shared<TurnbullWakemanAsianEngine>(process));
    const Real expectedSecondMoment =
        (100.0 / 6.0) * (100.0 / 6.0) * std::exp(vol * vol * dc.yearFraction(today, lastFixing));
    BOOST_CHECK_SMALL(option.result<Real>("exp_A_2") - expectedSecondMoment, 1.0e-10);
}

BOOST_AUTO_TEST_CASE(testTurnbullWakemanAsianEngine)
{

    BOOST_TEST_MESSAGE("Testing Turnbull-Wakeman engine for discrete-time arithmetic average-rate "
                       "Asians options with term structure support...");

    // Data from Haug, "Option Pricing Formulas", Table 4-28, p.201
    // Type, underlying, strike, b, rfRate, t1, expiry, fixings, base vol, slope, expected result
    DiscreteAverageDataTermStructure cases[] = {
        {Option::Call, 100, 80, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "flat", 19.5152},
        {Option::Call, 100, 80, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "up", 19.5063},
        {Option::Call, 100, 80, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "down", 19.5885},
        {Option::Put, 100, 80, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "flat", 0.0090},
        {Option::Put, 100, 80, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "up", 0.0001},
        {Option::Put, 100, 80, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "down", 0.0823},

        {Option::Call, 100, 90, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "flat", 10.1437},
        {Option::Call, 100, 90, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "up", 9.8313},
        {Option::Call, 100, 90, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "down", 10.7062},
        {Option::Put, 100, 90, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "flat", 0.3906},
        {Option::Put, 100, 90, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "up", 0.0782},
        {Option::Put, 100, 90, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "down", 0.9531},

        {Option::Call, 100, 100, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "flat", 3.2700},
        {Option::Call, 100, 100, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "up", 2.2819},
        {Option::Call, 100, 100, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "down", 4.3370},
        {Option::Put, 100, 100, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "flat", 3.2700},
        {Option::Put, 100, 100, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "up", 2.2819},
        {Option::Put, 100, 100, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "down", 4.3370},

        {Option::Call, 100, 110, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "flat", 0.5515},
        {Option::Call, 100, 110, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "up", 0.1314},
        {Option::Call, 100, 110, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "down", 1.2429},
        {Option::Put, 100, 110, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "flat", 10.3046},
        {Option::Put, 100, 110, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "up", 9.8845},
        {Option::Put, 100, 110, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "down", 10.9960},

        {Option::Call, 100, 120, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "flat", 0.0479},
        {Option::Call, 100, 120, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "up", 0.0016},
        {Option::Call, 100, 120, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "down", 0.2547},
        {Option::Put, 100, 120, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "flat", 19.5541},
        {Option::Put, 100, 120, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "up", 19.5078},
        {Option::Put, 100, 120, 0, 0.05, 1.0 / 52, 0.5, 26, 0.2, "down", 19.7609}};

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();

    for (auto& l : cases)
    {
        Time dt = (l.expiry - l.first) / (l.fixings - 1);
        std::vector<Date> fixingDates(l.fixings);
        fixingDates[0] = today + timeToDays(l.first, 360);

        for (Size i = 1; i < l.fixings; i++)
        {
            fixingDates[i] = today + timeToDays(i * dt + l.first, 360);
        }

        // Set up market data
        ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(l.underlying));
        ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, l.b + l.riskFreeRate, dc);
        ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, l.riskFreeRate, dc);
        ext::shared_ptr<BlackVolTermStructure> volTS;
        Volatility volSlope = 0.005;
        if (l.slope == "flat")
        {
            volTS = flatVol(today, l.volatility, dc);
        }
        else if (l.slope == "up")
        {
            std::vector<Volatility> volatilities(l.fixings);
            for (Size i = 0; i < l.fixings; ++i)
            {
                // Loop to fill a vector of vols from 7.5 % to 20 %
                volatilities[i] = l.volatility - (l.fixings - 1) * volSlope + i * volSlope;
            }
            volTS = ext::make_shared<BlackVarianceCurve>(today, fixingDates, volatilities, dc, true);
        }
        else if (l.slope == "down")
        {
            std::vector<Volatility> volatilities(l.fixings);
            for (Size i = 0; i < l.fixings; ++i)
            {
                // Loop to fill a vector of vols from 32.5 % to 20 %
                volatilities[i] = l.volatility + (l.fixings - 1) * volSlope - i * volSlope;
            }
            volTS = ext::make_shared<BlackVarianceCurve>(today, fixingDates, volatilities, dc, false);
        }
        else
        {
            QL_FAIL("unexpected slope type in engine test case");
        }

        Average::Type averageType = Average::Arithmetic;

        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(l.type, l.strike));

        Date maturity = today + timeToDays(l.expiry, 360);

        ext::shared_ptr<Exercise> exercise(new EuropeanExercise(maturity));

        ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
            new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

        // Construct engine
        ext::shared_ptr<PricingEngine> engine(new TurnbullWakemanAsianEngine(stochProcess));

        DiscreteAveragingAsianOption option(averageType, 0, 0, fixingDates, payoff, exercise);
        option.setPricingEngine(engine);

        Real calculated = option.NPV();
        Real expected = l.result;
        Real tolerance = 2.5e-3;
        Real error = std::fabs(expected - calculated);
        if (error > tolerance)
        {
            BOOST_ERROR("Failed to reproduce expected NPV:"
                        << "\n    type:            " << l.type << "\n    spot:            " << l.underlying
                        << "\n    strike:          " << l.strike << "\n    dividend yield:  " << l.b + l.riskFreeRate
                        << "\n    risk-free rate:  " << l.riskFreeRate << "\n    volatility:      " << l.volatility
                        << "\n    slope:           " << l.slope << "\n    reference date:  " << today
                        << "\n    expiry:          " << l.expiry << "\n    expected value:  " << expected
                        << "\n    calculated:      " << calculated << "\n    error:           " << error);
        }

        // Compare greeks to numerical greeks
        Real dS = 0.001;
        Real delta = option.delta();
        Real gamma = option.gamma();

        ext::shared_ptr<SimpleQuote> spotUp(new SimpleQuote(l.underlying + dS));
        ext::shared_ptr<SimpleQuote> spotDown(new SimpleQuote(l.underlying - dS));

        ext::shared_ptr<BlackScholesMertonProcess> stochProcessUp(
            new BlackScholesMertonProcess(Handle<Quote>(spotUp), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

        ext::shared_ptr<BlackScholesMertonProcess> stochProcessDown(
            new BlackScholesMertonProcess(Handle<Quote>(spotDown), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

        ext::shared_ptr<PricingEngine> engineUp(new TurnbullWakemanAsianEngine(stochProcessUp));

        ext::shared_ptr<PricingEngine> engineDown(new TurnbullWakemanAsianEngine(stochProcessDown));

        option.setPricingEngine(engineUp);
        Real calculatedUp = option.NPV();

        option.setPricingEngine(engineDown);
        Real calculatedDown = option.NPV();

        Real deltaBump = (calculatedUp - calculatedDown) / (2 * dS);
        Real gammaBump = (calculatedUp + calculatedDown - 2 * calculated) / (dS * dS);

        tolerance = 1.0e-6;
        Real deltaError = std::fabs(deltaBump - delta);
        if (deltaError > tolerance)
        {
            BOOST_ERROR("Analytical delta failed to match bump delta:"
                        << "\n    type:            " << l.type << "\n    spot:            " << l.underlying
                        << "\n    strike:          " << l.strike << "\n    dividend yield:  " << l.b + l.riskFreeRate
                        << "\n    risk-free rate:  " << l.riskFreeRate << "\n    volatility:      " << l.volatility
                        << "\n    slope:           " << l.slope << "\n    reference date:  " << today
                        << "\n    expiry:          " << l.expiry << "\n    analytic delta:  " << delta
                        << "\n    bump delta:      " << deltaBump << "\n    error:           " << deltaError);
        }

        Real gammaError = std::fabs(gammaBump - gamma);
        if (gammaError > tolerance)
        {
            BOOST_ERROR("Analytical gamma failed to match bump gamma:"
                        << "\n    type:            " << l.type << "\n    spot:            " << l.underlying
                        << "\n    strike:          " << l.strike << "\n    dividend yield:  " << l.b + l.riskFreeRate
                        << "\n    risk-free rate:  " << l.riskFreeRate << "\n    volatility:      " << l.volatility
                        << "\n    slope:           " << l.slope << "\n    reference date:  " << today
                        << "\n    expiry:          " << l.expiry << "\n    analytic gamma:  " << gamma
                        << "\n    bump gamma:      " << gammaBump << "\n    error:           " << gammaError);
        }
    }
}

BOOST_AUTO_TEST_CASE(testLevyEngine)
{

    BOOST_TEST_MESSAGE("Testing Levy engine for Asians options...");

    // data from Haug, "Option Pricing Formulas", p.99-100
    ContinuousAverageData cases[] = {{Option::Call, 6.80, 6.80, 6.90, 0.09, 0.07, 0.14, 180, 0, 0.0944},
                                     {Option::Put, 6.80, 6.80, 6.90, 0.09, 0.07, 0.14, 180, 0, 0.2237},
                                     {Option::Call, 100.0, 100.0, 95.0, 0.05, 0.1, 0.15, 270, 0, 7.0544},
                                     {Option::Call, 100.0, 100.0, 95.0, 0.05, 0.1, 0.15, 270, 90, 5.6731},
                                     {Option::Call, 100.0, 100.0, 95.0, 0.05, 0.1, 0.15, 270, 180, 5.0806},
                                     {Option::Call, 100.0, 100.0, 95.0, 0.05, 0.1, 0.35, 270, 0, 10.1213},
                                     {Option::Call, 100.0, 100.0, 95.0, 0.05, 0.1, 0.35, 270, 90, 6.9705},
                                     {Option::Call, 100.0, 100.0, 95.0, 0.05, 0.1, 0.35, 270, 180, 5.1411},
                                     {Option::Call, 100.0, 100.0, 100.0, 0.05, 0.1, 0.15, 270, 0, 3.7845},
                                     {Option::Call, 100.0, 100.0, 100.0, 0.05, 0.1, 0.15, 270, 90, 1.9964},
                                     {Option::Call, 100.0, 100.0, 100.0, 0.05, 0.1, 0.15, 270, 180, 0.6722},
                                     {Option::Call, 100.0, 100.0, 100.0, 0.05, 0.1, 0.35, 270, 0, 7.5038},
                                     {Option::Call, 100.0, 100.0, 100.0, 0.05, 0.1, 0.35, 270, 90, 4.0687},
                                     {Option::Call, 100.0, 100.0, 100.0, 0.05, 0.1, 0.35, 270, 180, 1.4222},
                                     {Option::Call, 100.0, 100.0, 105.0, 0.05, 0.1, 0.15, 270, 0, 1.6729},
                                     {Option::Call, 100.0, 100.0, 105.0, 0.05, 0.1, 0.15, 270, 90, 0.3565},
                                     {Option::Call, 100.0, 100.0, 105.0, 0.05, 0.1, 0.15, 270, 180, 0.0004},
                                     {Option::Call, 100.0, 100.0, 105.0, 0.05, 0.1, 0.35, 270, 0, 5.4071},
                                     {Option::Call, 100.0, 100.0, 105.0, 0.05, 0.1, 0.35, 270, 90, 2.1359},
                                     {Option::Call, 100.0, 100.0, 105.0, 0.05, 0.1, 0.35, 270, 180, 0.1552}};

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();

    for (auto& l : cases)
    {

        ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(l.spot));
        ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, l.dividendYield, dc);
        ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, l.riskFreeRate, dc);
        ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, l.volatility, dc);

        Average::Type averageType = Average::Arithmetic;
        ext::shared_ptr<Quote> average(new SimpleQuote(l.currentAverage));

        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(l.type, l.strike));

        Date startDate = today - l.elapsed;
        Date maturity = startDate + l.length;

        ext::shared_ptr<Exercise> exercise(new EuropeanExercise(maturity));

        ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
            new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

        auto engine = ext::make_shared<ContinuousArithmeticAsianLevyEngine>(stochProcess, Handle<Quote>(average));

        ContinuousAveragingAsianOption option(averageType, startDate, payoff, exercise);
        option.setPricingEngine(engine);

        Real calculated = option.NPV();
        Real expected = l.result;
        Real tolerance = 1.0e-4;
        Real error = std::fabs(expected - calculated);
        if (error > tolerance)
        {
            BOOST_ERROR("Asian option with Levy engine:"
                        << "\n    spot:            " << l.spot << "\n    current average: " << l.currentAverage
                        << "\n    strike:          " << l.strike << "\n    dividend yield:  " << l.dividendYield
                        << "\n    risk-free rate:  " << l.riskFreeRate << "\n    volatility:      " << l.volatility
                        << "\n    reference date:  " << today << "\n    length:          " << l.length
                        << "\n    elapsed:         " << l.elapsed << "\n    expected value:  " << expected
                        << "\n    calculated:      " << calculated << "\n    error:           " << error);
        }
    }
}

BOOST_AUTO_TEST_CASE(testLevyEngineLowVolatility)
{
    BOOST_TEST_MESSAGE("Testing Levy engine at low volatility...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual360();
    const Rate rate = 0.05;
    const Real runningAverage = 97.0;

    const auto price = [&](Option::Type type, Real strike, Rate yield, Volatility vol, Integer days, Integer elapsed)
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, yield, dc)),
            Handle<YieldTermStructure>(flatRate(today, rate, dc)),
            Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
        ContinuousAveragingAsianOption option(Average::Arithmetic, today - elapsed,
                                              ext::make_shared<PlainVanillaPayoff>(type, strike),
                                              ext::make_shared<EuropeanExercise>(today + days));
        option.setPricingEngine(ext::make_shared<ContinuousArithmeticAsianLevyEngine>(
            process, Handle<Quote>(ext::make_shared<SimpleQuote>(runningAverage))));
        return option.NPV();
    };

    // The Levy formula at 200 digits, with the variance of the average as its second
    // moment less its mean squared.
    const struct
    {
        Option::Type type;
        Real strike;
        Rate yield;
        Volatility vol;
        Integer days, elapsed;
        Real expected;
    } cases[] = {// at the forward, with no carry
                 {Option::Call, 100.0, 0.05, 1e-08, 360, 0, 2.1909613397998808e-7},
                 {Option::Put, 100.0, 0.05, 1e-08, 360, 0, 2.1909613397998808e-7},
                 {Option::Call, 100.0, 0.05, 1e-06, 360, 0, 2.1909613397999415e-5},
                 {Option::Put, 100.0, 0.05, 1e-06, 360, 0, 2.1909613397999415e-5},
                 {Option::Call, 100.0, 0.05, 0.0001, 360, 0, 0.0021909613404084812},
                 {Option::Put, 100.0, 0.05, 0.0001, 360, 0, 0.0021909613404084812},
                 // at the forward, already averaging
                 {Option::Call, 99.0, 0.05, 1e-07, 360, 180, 1.4606408931999208e-6},
                 {Option::Call, 100.01007545225968, 0.02, 1e-05, 360, 180, 0.00014883322570541661},
                 {Option::Call, 98.00992544775961, 0.08, 0.001, 360, 180, 0.014335534827390018},
                 // at the forward, with carry
                 {Option::Call, 101.51511317838951, 0.02, 1e-06, 360, 0, 2.2324983859167442e-5},
                 {Option::Put, 101.51511317838951, 0.02, 1e-06, 360, 0, 2.2324983853078358e-5},
                 {Option::Call, 98.51488817163941, 0.08, 1e-06, 360, 0, 2.1503301638979408e-5},
                 {Option::Put, 98.51488817163941, 0.08, 1e-06, 360, 0, 2.1503301641488545e-5},
                 // in and out of the money
                 {Option::Call, 95.0, 0.05, 1e-06, 360, 0, 4.75614712250357},
                 {Option::Put, 95.0, 0.05, 1e-06, 360, 0, 0.0},
                 {Option::Call, 105.0, 0.05, 0.001, 360, 0, 0.0},
                 {Option::Put, 105.0, 0.05, 0.001, 360, 0, 4.75614712250357},
                 // a carry of -vol^2 and of -vol^2 / 2, where the published form divides by zero
                 {Option::Call, 100.0, 0.09000000000000001, 0.2, 360, 0, 3.4477433605728321},
                 {Option::Put, 100.0, 0.09000000000000001, 0.2, 360, 180, 4.1361596454355052},
                 {Option::Call, 100.0, 0.07, 0.2, 360, 0, 3.8979193402025997},
                 {Option::Put, 100.0, 0.07, 0.2, 360, 180, 3.7828221576999984},
                 {Option::Call, 100.0, 0.060000000000000005, 0.1, 360, 0, 1.9545414219716023},
                 {Option::Put, 100.0, 0.060000000000000005, 0.1, 360, 180, 2.1863982974492689},
                 {Option::Call, 100.0, 0.05500000000000001, 0.1, 360, 0, 2.0708107789060057},
                 {Option::Put, 100.0, 0.05500000000000001, 0.1, 360, 180, 2.0901522160151582},
                 // either side of the size where the series starts halving, and well beyond it
                 {Option::Call, 100.0, 0.05, 0.7063993204979744, 360, 0, 15.688771120435772},
                 {Option::Call, 100.0, 0.05, 0.7078135418272089, 360, 0, 15.721018241785484},
                 {Option::Call, 100.0, 1.05, 0.7063993204979744, 360, 0, 1.368963703067961},
                 {Option::Call, 100.0, 1.05, 0.7078135418272089, 360, 0, 1.3792855612771913},
                 {Option::Call, 100.0, -0.95, 0.7063993204979744, 360, 0, 71.806222984174782},
                 {Option::Call, 100.0, -0.95, 0.7078135418272089, 360, 0, 71.830200075288743},
                 {Option::Call, 100.0, 0.05, 1.0, 3600, 0, 47.470921414283465},
                 {Option::Put, 100.0, 0.05, 1.0, 3600, 0, 47.470921414283465},
                 // a very long and a very short average
                 {Option::Call, 65.93670447326677, 0.08, 0.001, 10800, 0, 0.016508652616527219},
                 {Option::Call, 162.1781234618833, 0.020000000000000004, 0.001, 10800, 0, 0.050736315380048788},
                 {Option::Call, 99.99583344907167, 0.08, 0.001, 1, 0, 0.0012137108938385315},
                 {Option::Call, 100.00416678240983, 0.020000000000000004, 0.001, 1, 0, 0.001213837328640876}};

    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.type << ", strike " << c.strike << ", yield " << c.yield << ", volatility " << c.vol
                                  << ", " << c.days << " days, " << c.elapsed << " elapsed")
        {
            BOOST_CHECK_SMALL(price(c.type, c.strike, c.yield, c.vol, c.days, c.elapsed) - c.expected, 1.0e-11);
        }
    }

    // With no volatility the average is known, and a strike of 30 is covered by the fixings so far
    // once half of them are in.  So is that strike at any volatility.
    const auto knownValue = [&](Option::Type type, Real strike, Rate yield, Integer elapsed)
    {
        const Real carry = rate - yield;
        const Real remaining = 100.0 * (carry == 0.0 ? 1.0 : std::expm1(carry) / carry);
        const Real weight = elapsed / 360.0;
        const Real average = (runningAverage * weight + remaining) / (1.0 + weight);
        return std::exp(-rate) * PlainVanillaPayoff(type, strike)(average);
    };
    for (Option::Type type : {Option::Call, Option::Put})
    {
        for (Integer elapsed : {0, 180})
        {
            for (Real strike : {30.0, 90.0, 100.0, 110.0})
            {
                for (Rate yield : {0.05, 0.02, 0.08})
                {
                    BOOST_TEST_CONTEXT(type << ", strike " << strike << ", yield " << yield << ", " << elapsed
                                            << " elapsed")
                    {
                        BOOST_CHECK_SMALL(price(type, strike, yield, 0.0, 360, elapsed) -
                                              knownValue(type, strike, yield, elapsed),
                                          1.0e-12);
                    }
                }
            }
        }
        BOOST_TEST_CONTEXT(type << ", covered strike")
        {
            BOOST_CHECK_SMALL(price(type, 30.0, 0.05, 0.2, 360, 180) - knownValue(type, 30.0, 0.05, 180), 1.0e-12);
        }
    }

    // An infinite variance is refused.  It would never come within reach of the series.
    BOOST_CHECK_EXCEPTION(price(Option::Call, 100.0, 0.05, std::numeric_limits<Real>::infinity(), 360, 0), Error,
                          ExpectedErrorMessage("the carry and the variance must be finite"));
}

BOOST_AUTO_TEST_CASE(testVecerEngine)
{
    BOOST_TEST_MESSAGE("Testing Vecer engine for Asian options...");

    VecerData cases[] = {{1.9, 0.05, 0.5, 2.0, 1, 0.193174, 1.0e-5}, {2.0, 0.05, 0.5, 2.0, 1, 0.246416, 1.0e-5},
                         {2.1, 0.05, 0.5, 2.0, 1, 0.306220, 1.0e-4}, {2.0, 0.02, 0.1, 2.0, 1, 0.055986, 2.0e-4},
                         {2.0, 0.18, 0.3, 2.0, 1, 0.218388, 1.0e-4}, {2.0, 0.0125, 0.25, 2.0, 2, 0.172269, 1.0e-4},
                         {2.0, 0.05, 0.5, 2.0, 2, 0.350095, 2.0e-4}};

    Date today = Settings::instance().evaluationDate();
    DayCounter dayCounter = Actual360();

    Option::Type type = Option::Call;
    Handle<YieldTermStructure> q(flatRate(today, 0.0, dayCounter));

    Size timeSteps = 200;
    Size assetSteps = 200;

    for (auto& i : cases)
    {
        Handle<Quote> u(ext::make_shared<SimpleQuote>(i.spot));
        Handle<YieldTermStructure> r(flatRate(today, i.riskFreeRate, dayCounter));
        Handle<BlackVolTermStructure> sigma(flatVol(today, i.volatility, dayCounter));
        ext::shared_ptr<BlackScholesMertonProcess> process =
            ext::make_shared<BlackScholesMertonProcess>(u, q, r, sigma);

        Date maturity = today + i.length * 360;
        ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);
        ext::shared_ptr<StrikedTypePayoff> payoff = ext::make_shared<PlainVanillaPayoff>(type, i.strike);
        Handle<Quote> average(ext::make_shared<SimpleQuote>(0.0));

        ContinuousAveragingAsianOption option(Average::Arithmetic, payoff, exercise);
        option.setPricingEngine(ext::make_shared<ContinuousArithmeticAsianVecerEngine>(
            process, average, today, timeSteps, assetSteps, -1.0, 1.0));

        Real calculated = option.NPV();
        Real error = std::fabs(calculated - i.result);
        if (error > i.tolerance)
            BOOST_ERROR("Failed to reproduce expected NPV"
                        << "\n    calculated: " << calculated << "\n    expected:   " << i.result
                        << "\n    expected:   " << i.result << "\n    error:      " << error
                        << "\n    tolerance:  " << i.tolerance);
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousGeometricAveragePriceHeston)
{

    BOOST_TEST_MESSAGE("Testing analytic continuous geometric Asians under Heston...");

    // data from "Pricing of Geometric Asian Options under Heston's Stochastic
    // Volatility Model", Kim & Wee, Quantitative Finance, 14:10, 1795-1809, 2011

    // 73, 348 and 1095 are 0.2, 1.5 and 3.0 years respectively in Actual365Fixed
    Time days[] = {73, 73, 73, 73, 73, 548, 548, 548, 548, 548, 1095, 1095, 1095, 1095, 1095};
    Real strikes[] = {90.0,  95.0,  100.0, 105.0, 110.0, 90.0,  95.0, 100.0,
                      105.0, 110.0, 90.0,  95.0,  100.0, 105.0, 110.0};

    // Prices from Table 1 (params obey Feller condition)
    Real prices[] = {10.6571, 6.5871, 3.4478,  1.4552,  0.4724,  16.5030, 13.7625, 11.3374,
                     9.2245,  7.4122, 20.5102, 18.3060, 16.2895, 14.4531, 12.7882};

    // Prices from Table 4 (params do not obey Feller condition)
    Real prices_2[] = {10.6425, 6.4362, 3.1578,  1.1936,  0.3609,  14.9955, 11.6707, 8.7767,
                       6.3818,  4.5118, 18.1219, 15.2009, 12.5707, 10.2539, 8.2611};

    // 0.2 and 3.0 match to 1e-4. Unfortunatly 1.5 corresponds to 547.5 days, 547 and 548
    // bound the expected answer but are both out by ~5e-3
    Real tolerance = 1.0e-2;

    DayCounter dc = Actual365Fixed();
    Date today = Settings::instance().evaluationDate();
    Option::Type type(Option::Call);
    Average::Type averageType = Average::Geometric;

    Handle<Quote> spot(ext::shared_ptr<Quote>(new SimpleQuote(100)));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.05));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);

    Real v0 = 0.09;
    Real kappa = 1.15;
    Real theta = 0.348;
    Real sigma = 0.39;
    Real rho = -0.64;

    ext::shared_ptr<HestonProcess> hestonProcess(new HestonProcess(
        Handle<YieldTermStructure>(rTS), Handle<YieldTermStructure>(qTS), spot, v0, kappa, theta, sigma, rho));

    ext::shared_ptr<AnalyticContinuousGeometricAveragePriceAsianHestonEngine> engine(
        new AnalyticContinuousGeometricAveragePriceAsianHestonEngine(hestonProcess));

    for (Size i = 0; i < std::size(strikes); i++)
    {
        Real strike = strikes[i];
        Time day = days[i];
        Real expected = prices[i];

        Date expiryDate = today + day * Days;

        ext::shared_ptr<Exercise> europeanExercise(new EuropeanExercise(expiryDate));
        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strike));

        ContinuousAveragingAsianOption option(averageType, payoff, europeanExercise);
        option.setPricingEngine(engine);

        Real calculated = option.NPV();

        if (std::fabs(calculated - expected) > tolerance)
        {
            REPORT_FAILURE("value", averageType, 1.0, 0.0, std::vector<Date>(), payoff, europeanExercise, spot->value(),
                           qRate->value(), rRate->value(), today, std::sqrt(v0), expected, calculated, tolerance);
        }
    }

    Real v0_2 = 0.09;
    Real kappa_2 = 2.0;
    Real theta_2 = 0.09;
    Real sigma_2 = 1.0;
    Real rho_2 = -0.3;

    ext::shared_ptr<HestonProcess> hestonProcess_2(new HestonProcess(Handle<YieldTermStructure>(rTS),
                                                                     Handle<YieldTermStructure>(qTS), spot, v0_2,
                                                                     kappa_2, theta_2, sigma_2, rho_2));

    ext::shared_ptr<AnalyticContinuousGeometricAveragePriceAsianHestonEngine> engine_2(
        new AnalyticContinuousGeometricAveragePriceAsianHestonEngine(hestonProcess_2));

    for (Size i = 0; i < std::size(strikes); i++)
    {
        Real strike = strikes[i];
        Time day = days[i];
        Real expected = prices_2[i];

        Date expiryDate = today + day * Days;

        ext::shared_ptr<Exercise> europeanExercise(new EuropeanExercise(expiryDate));
        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strike));

        ContinuousAveragingAsianOption option(averageType, payoff, europeanExercise);
        option.setPricingEngine(engine_2);

        Real calculated = option.NPV();

        if (std::fabs(calculated - expected) > tolerance)
        {
            REPORT_FAILURE("value", averageType, 1.0, 0.0, std::vector<Date>(), payoff, europeanExercise, spot->value(),
                           qRate->value(), rRate->value(), today, std::sqrt(v0), expected, calculated, tolerance);
        }
    }

    // Also test the continuous data from the authors' subsequent paper

    // data from "A Recursive Method for Discretely Monitored Geometric Asian Option
    // Prices", Kim, Kim, Kim & Wee, Bull. Korean Math. Soc. 53, 733-749, 2016

    // 73, 348 and 1095 are 0.2, 1.5 and 3.0 years respectively in Actual365Fixed
    Time days_3[] = {30, 91, 182, 365, 730, 1095, 30, 91, 182, 365, 730, 1095, 30, 91, 182, 365, 730, 1095};
    Real strikes_3[] = {90, 90, 90, 90, 90, 90, 100, 100, 100, 100, 100, 100, 110, 110, 110, 110, 110, 110};

    // 30-day options need wider tolerance due to the day-bracket issue discussed above
    Real tol_3[] = {2.0e-2, 1.0e-2, 1.0e-2, 1.0e-2, 1.0e-2, 1.0e-2, 2.0e-2, 1.0e-2, 1.0e-2,
                    1.0e-2, 1.0e-2, 1.0e-2, 2.0e-2, 1.0e-2, 1.0e-2, 1.0e-2, 1.0e-2, 1.0e-2};

    // Prices from Tables 1, 2 and 3
    Real prices_3[] = {10.1513, 10.8175, 11.8664, 13.5931, 16.0988, 17.9475, 2.0472, 3.5735, 5.0588,
                       7.1132,  9.9139,  11.9959, 0.0350,  0.4869,  1.3376,  2.8569, 5.2804, 7.2682};

    // Note that although these parameters look similar to the first set above, theta
    // is a factor of 10 smaller. I guess there is a mis-transcription somewhere!
    Real v0_3 = 0.09;
    Real kappa_3 = 1.15;
    Real theta_3 = 0.0348;
    Real sigma_3 = 0.39;
    Real rho_3 = -0.64;

    ext::shared_ptr<HestonProcess> hestonProcess_3(new HestonProcess(Handle<YieldTermStructure>(rTS),
                                                                     Handle<YieldTermStructure>(qTS), spot, v0_3,
                                                                     kappa_3, theta_3, sigma_3, rho_3));

    ext::shared_ptr<AnalyticContinuousGeometricAveragePriceAsianHestonEngine> engine_3(
        new AnalyticContinuousGeometricAveragePriceAsianHestonEngine(hestonProcess_3));

    for (Size i = 0; i < std::size(strikes_3); i++)
    {
        Real strike = strikes_3[i];
        Time day = days_3[i];
        Real expected = prices_3[i];
        Real tolerance = tol_3[i];

        Date expiryDate = today + day * Days;

        ext::shared_ptr<Exercise> europeanExercise(new EuropeanExercise(expiryDate));
        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strike));

        ContinuousAveragingAsianOption option(averageType, payoff, europeanExercise);
        option.setPricingEngine(engine_3);

        Real calculated = option.NPV();

        if (std::fabs(calculated - expected) > tolerance)
        {
            REPORT_FAILURE("value", averageType, 1.0, 0.0, std::vector<Date>(), payoff, europeanExercise, spot->value(),
                           qRate->value(), rRate->value(), today, std::sqrt(v0), expected, calculated, tolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousGeometricAveragePriceHestonAccuracy)
{
    BOOST_TEST_MESSAGE("Testing the accuracy of analytic continuous geometric Asians under Heston...");

    // The expected calls are Lewis's integral on the average's characteristic function, whose exponent comes from the
    // model's Riccati equations by an adaptive Runge-Kutta method, and the forwards come from the same. The puts are
    // theirs by parity. The engine summed 50 terms of a series for the exponent, took the principal logarithm of its
    // sum and integrated up to 100 on 128 nodes (#895): it was up to 3.3 off on these rows, and had two calls below
    // zero.

    const DayCounter dc = Actual365Fixed();
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.05, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.0, dc));

    struct Model
    {
        Real v0, kappa, theta, sigma, rho;
    };
    const Model first = {0.09, 1.15, 0.348, 0.39, -0.64}, second = {0.09, 2.0, 0.09, 1.0, -0.3},
                third = {0.09, 1.15, 0.0348, 0.39, -0.64}, upward = {0.04, 0.3, 0.04, 1.0, 0.9},
                downward = {0.09, 0.5, 0.09, 1.5, -0.9};
    const struct
    {
        Model model;
        Integer days;
        Real strike, forward, call;
    } cases[] = {
        {third, 1, 95.0, 100.004797110122, 5.0041115728157},
        {third, 1, 100.0, 100.004797110122, 0.363948950257152},
        {third, 1, 105.0, 100.004797110122, 1.55911463012463e-09},
        {third, 30, 110.0, 100.14610179662, 0.0335052945829254},
        {upward, 365, 130.0, 102.081674021753, 0.819366324695834},
        {downward, 365, 130.0, 102.018263421094, 0.00187322266382175},
        {second, 548, 100.0, 102.744908753931, 8.780899560411},
        {first, 1095, 100.0, 100.918844708787, 16.2894551178881},
        {upward, 1825, 100.0, 109.050404185991, 7.74986486979692},
        {downward, 1825, 130.0, 111.581745786658, 0.745869802272143},
        {third, 3650, 70.0, 124.969428029765, 34.679277366192},
        {third, 3650, 130.0, 124.969428029765, 9.78235870040112},
        {upward, 3650, 130.0, 117.796312453372, 1.34049248167522},
        {downward, 3650, 70.0, 124.628864540006, 35.9255315823103},
    };

    // a tenth of the accuracy that the engine is asked for on a spot of 100
    const Real tolerance = 1e-9;
    for (const auto& c : cases)
    {
        const Date expiry = today + c.days;
        const auto engine =
            ext::make_shared<AnalyticContinuousGeometricAveragePriceAsianHestonEngine>(ext::make_shared<HestonProcess>(
                rTS, qTS, spot, c.model.v0, c.model.kappa, c.model.theta, c.model.sigma, c.model.rho));
        for (Option::Type type : {Option::Call, Option::Put})
        {
            ContinuousAveragingAsianOption option(Average::Geometric,
                                                  ext::make_shared<PlainVanillaPayoff>(type, c.strike),
                                                  ext::make_shared<EuropeanExercise>(expiry));
            option.setPricingEngine(engine);
            const Real expected =
                type == Option::Call ? c.call : c.call - rTS->discount(expiry) * (c.forward - c.strike);
            const Real calculated = option.NPV();
            BOOST_CHECK_MESSAGE(std::fabs(calculated - expected) <= tolerance,
                                "failed to reproduce the price of a continuous geometric average"
                                    << "\n    sigma, rho:    " << c.model.sigma << ", " << c.model.rho
                                    << "\n    days:          " << c.days << "\n    type:          " << type
                                    << "\n    strike:        " << c.strike << std::setprecision(15)
                                    << "\n    calculated:    " << calculated << "\n    expected:      " << expected
                                    << "\n    difference:    " << calculated - expected
                                    << "\n    tolerance:     " << tolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousGeometricAveragePriceHestonSmallSigma)
{
    BOOST_TEST_MESSAGE(
        "Testing analytic continuous geometric Asians under Heston at small volatilities of variance...");

    // Without a volatility of variance the variance runs along a fixed path and the average is lognormal, so the option
    // is worth Black's formula. From there the price moves in proportion to rho sigma, by up to 23.3 of it over ten
    // years. The engine's exponent had terms in 1 / sigma^2 that cancel (#552): at a sigma of 1e-8 prices were up to 54
    // off, and at 0 they were NaN.

    const DayCounter dc = Actual365Fixed();
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Real s0 = 100.0, v0 = 0.04, theta = 0.09;
    const Rate r = 0.05, q = 0.01;
    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(s0));
    const Handle<YieldTermStructure> rTS(flatRate(today, r, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, q, dc));
    const auto price = [&](Real kappa, Real sigma, Real rho, Real strike, const Date& expiry)
    {
        ContinuousAveragingAsianOption option(Average::Geometric,
                                              ext::make_shared<PlainVanillaPayoff>(Option::Call, strike),
                                              ext::make_shared<EuropeanExercise>(expiry));
        option.setPricingEngine(ext::make_shared<AnalyticContinuousGeometricAveragePriceAsianHestonEngine>(
            ext::make_shared<HestonProcess>(rTS, qTS, spot, v0, kappa, theta, sigma, rho)));
        return option.NPV();
    };

    const GaussLegendreIntegration integral(32);
    for (Integer days : {30, 3650})
    {
        const Date expiry = today + days;
        const Time T = dc.yearFraction(today, expiry);
        for (Real kappa : {0.0, 1.5})
        {
            // a variance that runs at the time t weighs (T - t) / T in the average's logarithm
            const auto weighted = [&](Natural power)
            {
                return 0.5 * T *
                       integral(
                           [&](Real x)
                           {
                               const Time t = 0.5 * T * (1.0 + x);
                               return std::pow((T - t) / T, Real(power)) *
                                      (theta + (v0 - theta) * std::exp(-kappa * t));
                           });
            };
            const Real variance = weighted(2);
            const Real forward = s0 * std::exp(0.5 * ((r - q) * T - weighted(1) + variance));
            for (Real strike : {80.0, 100.0, 120.0})
            {
                const Real expected =
                    blackFormula(Option::Call, strike, forward, std::sqrt(variance), rTS->discount(expiry));
                for (Real rho : {-0.7, 1.0})
                {
                    for (Real sigma : {0.0, 1e-12, 1e-8, 1e-6, 1e-4})
                    {
                        const Real calculated = price(kappa, sigma, rho, strike, expiry);
                        const Real tolerance = 1e-10 + 25.0 * sigma;
                        BOOST_CHECK_MESSAGE(std::fabs(calculated - expected) <= tolerance,
                                            "failed to reproduce Black's formula at a small volatility of variance"
                                                << "\n    days:          " << days << "\n    kappa:         " << kappa
                                                << "\n    sigma, rho:    " << sigma << ", " << rho
                                                << "\n    strike:        " << strike << std::setprecision(15)
                                                << "\n    calculated:    " << calculated << "\n    expected:      "
                                                << expected << "\n    difference:    " << calculated - expected
                                                << "\n    tolerance:     " << tolerance);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousGeometricAveragePriceHestonIntrinsicValue)
{
    BOOST_TEST_MESSAGE("Testing analytic continuous geometric Asians under Heston worth their intrinsic value...");

    // Where the average is known, at a strike at or below zero, and far from the forward, where a moment of the average
    // shows the time value to be negligible, the option is worth its discounted intrinsic value. An average without
    // variance was priced up to 0.29 off, an expiry today and a strike at or below zero gave NaN, and a put struck at
    // 1e-40 was worth -31.

    const DayCounter dc = Actual365Fixed();
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Real s0 = 100.0;
    const Rate r = 0.05, q = 0.01;
    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(s0));
    const Handle<YieldTermStructure> rTS(flatRate(today, r, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, q, dc));
    const auto price = [&](Real v0, Real kappa, Real theta, Option::Type type, Real strike, const Date& expiry)
    {
        ContinuousAveragingAsianOption option(Average::Geometric, ext::make_shared<PlainVanillaPayoff>(type, strike),
                                              ext::make_shared<EuropeanExercise>(expiry));
        option.setPricingEngine(ext::make_shared<AnalyticContinuousGeometricAveragePriceAsianHestonEngine>(
            ext::make_shared<HestonProcess>(rTS, qTS, spot, v0, kappa, theta, 0.39, -0.64)));
        return option.NPV();
    };
    const auto check =
        [&](const std::string& why, Option::Type type, Real strike, const Date& expiry, Real forward, Real calculated)
    {
        const Real expected =
            rTS->discount(expiry) * std::max(type == Option::Call ? forward - strike : strike - forward, 0.0);
        BOOST_CHECK_MESSAGE(std::fabs(calculated - expected) <= 1e-12 * std::max(forward, std::fabs(strike)),
                            "failed to price an option at its discounted intrinsic value"
                                << "\n    why:           " << why << "\n    type:          " << type
                                << "\n    strike:        " << strike << std::setprecision(15)
                                << "\n    calculated:    " << calculated << "\n    expected:      " << expected);
    };

    const Date expiry = today + 1 * Years;
    const Real certain = s0 * std::exp(0.5 * (r - q) * dc.yearFraction(today, expiry));
    const auto forwardByParity = [&](Real v0, Real kappa, Real theta, const Date& last)
    {
        return 100.0 + (price(v0, kappa, theta, Option::Call, 100.0, last) -
                        price(v0, kappa, theta, Option::Put, 100.0, last)) /
                           rTS->discount(last);
    };
    const Real forward = forwardByParity(0.09, 1.15, 0.0348, expiry);
    const Real forwardTomorrow = forwardByParity(1e-6, 1.15, 1e-6, today + 1);
    for (Option::Type type : {Option::Call, Option::Put})
    {
        for (Real strike : {90.0, 100.0, 110.0})
        {
            check("v0 and theta 0", type, strike, expiry, certain, price(0.0, 1.15, 0.0, type, strike, expiry));
            check("v0 and kappa 0", type, strike, expiry, certain, price(0.0, 0.0, 0.0348, type, strike, expiry));
            // where today's events count, an option that expires today isn't expired
            Settings::instance().includeReferenceDateEvents() = true;
            check("expiring today", type, strike, today, s0, price(0.09, 1.15, 0.0348, type, strike, today));
            Settings::instance().includeReferenceDateEvents() = false;
        }
        for (Real strike : {0.0, -1e-10, -10.0})
            check("a strike at or below zero", type, strike, expiry, forward,
                  price(0.09, 1.15, 0.0348, type, strike, expiry));
        for (Real strike : {1e-40, 1e40})
            check("a strike far from the forward", type, strike, expiry, forward,
                  price(0.09, 1.15, 0.0348, type, strike, expiry));
        // with so little variance the integrand hardly decays, and the integral would need more than its budget
        for (Real strike : {50.0, 200.0})
            check("a strike far from the forward for its variance", type, strike, today + 1, forwardTomorrow,
                  price(1e-6, 1.15, 1e-6, type, strike, today + 1));
    }

    // Next to the forward it would take a moment of an order without limit to show that. The price goes on through it.
    const Real atForward = price(0.09, 1.15, 0.0348, Option::Call, forward, expiry);
    for (Real strike : {std::nextafter(forward, 0.0), std::nextafter(forward, 200.0), forward * (1.0 + 1e-13)})
    {
        const Real calculated = price(0.09, 1.15, 0.0348, Option::Call, strike, expiry);
        BOOST_CHECK_MESSAGE(std::fabs(calculated - atForward) <= 1e-10,
                            "the price jumps next to the forward" << std::setprecision(17)
                                                                  << "\n    strike:            " << strike
                                                                  << "\n    calculated:        " << calculated
                                                                  << "\n    at the forward:    " << atForward);
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousGeometricAveragePriceHestonPhi)
{
    BOOST_TEST_MESSAGE("Testing the joint transform of a continuous geometric average and the spot under Heston...");

    // Phi(s, w, T, t) is the mean of exp(s Y + w log S(T)), Y the integral of log S from t to T over T. It is public,
    // and has to work before the engine has priced anything (#942), when it gave 0.276 for the mean of 1.

    const DayCounter dc = Actual365Fixed();
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Real s0 = 100.0;
    const Rate r = 0.05, q = 0.01;
    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(s0));
    const Handle<YieldTermStructure> rTS(flatRate(today, r, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, q, dc));
    const auto process = [&](Real v0, Real kappa, Real theta, Real sigma, Real rho)
    { return ext::make_shared<HestonProcess>(rTS, qTS, spot, v0, kappa, theta, sigma, rho); };
    using Engine = AnalyticContinuousGeometricAveragePriceAsianHestonEngine;
    using Complex = std::complex<Real>;
    const auto check = [](const std::string& what, const Complex& calculated, const Complex& expected, Real tolerance)
    {
        BOOST_CHECK_MESSAGE(std::abs(calculated - expected) <= tolerance * std::abs(expected),
                            "failed to reproduce "
                                << what << std::setprecision(15) << "\n    calculated:    " << calculated
                                << "\n    expected:      " << expected << "\n    tolerance:     " << tolerance);
    };

    const auto heston = process(0.09, 1.15, 0.0348, 0.39, -0.64);
    check("the mean of 1", Engine(heston).Phi(0.0, 0.0, 2.0), 1.0, 0.0);
    check("the spot's forward", Engine(heston).Phi(0.0, 1.0, 2.0), s0 * std::exp((r - q) * 2.0), 1e-13);

    // Without s it is the spot's own characteristic function. Without rho and with next to no kappa every other term of
    // the series in the exponent is nothing.
    for (const auto& p : {heston, process(0.09, 1e-20, 0.0348, 0.39, 0.0)})
    {
        const AnalyticHestonEngine plain(ext::make_shared<HestonModel>(p));
        for (const Complex& w : {Complex(0.5, 3.0), Complex(0.2, -40.0), Complex(-0.3, 0.1)})
            check("the spot's characteristic function", Engine(p).Phi(0.0, w, 2.0),
                  std::exp(w * (std::log(s0) + (r - q) * 2.0)) * plain.chF(Complex(w.imag(), -w.real()), 2.0), 1e-12);
    }

    // on flat curves, seen from t it is what it is today on what is left of the time, with s in proportion
    const Complex s(0.7, 9.0), w(0.2, -3.0);
    check("the transform seen from a later time", Engine(heston).Phi(s, w, 2.0, 0.5),
          Engine(heston).Phi(0.75 * s, w, 1.5), 1e-13);
    check("the transform seen from the end", Engine(heston).Phi(s, w, 2.0, 2.0), std::exp(w * std::log(s0)), 1e-13);

    // At a variance that stays as it is, log S moves as a Brownian motion of drift mu and variance v, and the exponent
    // is normal.
    const Real v = 0.04, mu = r - q - 0.5 * v;
    for (Time t : {0.0, 0.5, 1.5})
    {
        const Time T = 2.0, x = T - t;
        const Complex mean = s * (x / T * std::log(s0) + 0.5 * mu * x * x / T) + w * (std::log(s0) + mu * x);
        const Complex variance = v * x * (s * s * x * x / (3.0 * T * T) + s * w * x / T + w * w);
        check("the normal transform", Engine(process(v, 1.0, v, 0.0, 0.3)).Phi(s, w, T, t),
              std::exp(mean + 0.5 * variance), 1e-12);
    }

    // The mean of S(T)^w becomes infinite at a time that has a closed form: with b = rho sigma w - kappa and
    // D = b^2 - sigma^2 w (w - 1), at log((b + sqrt(D)) / (b - sqrt(D))) / sqrt(D) where D and b are above 0, at
    // 2 atan2(sqrt(-D), b) / sqrt(-D) where D is below 0, and never elsewhere.
    const struct
    {
        Real power, sigma, rho;
    } powers[] = {{3.0, 1.0, 1.0}, {5.0, 0.3, 0.9}, {2.5, 1.0, -0.5}, {-3.0, 1.0, 0.3}};
    for (const auto& c : powers)
    {
        const Real kappa = 0.5, b = c.rho * c.sigma * c.power - kappa,
                   D = b * b - c.sigma * c.sigma * c.power * (c.power - 1.0), root = std::sqrt(std::fabs(D));
        const Time last = D > 0.0 ? std::log((b + root) / (b - root)) / root : 2.0 * std::atan2(root, b) / root;
        const Engine engine(process(0.04, kappa, 0.05, c.sigma, c.rho));
        const Real before = engine.Phi(0.0, c.power, 0.999 * last).real();
        const Real after = engine.Phi(0.0, c.power, 1.001 * last).real();
        BOOST_CHECK_MESSAGE(std::isfinite(before) && std::isinf(after),
                            "the mean of a power of the spot isn't finite before its last time and infinite after it"
                                << "\n    power:         " << c.power << "\n    sigma, rho:    " << c.sigma << ", "
                                << c.rho << "\n    last time:     " << last << "\n    before it:     " << before
                                << "\n    after it:      " << after);
    }

    QL_DEPRECATED_DISABLE_WARNING
    check("the transform with a number of terms", Engine(heston).Phi(s, w, 2.0, 0.5, 50),
          Engine(heston).Phi(s, w, 2.0, 0.5), 0.0);
    QL_DEPRECATED_ENABLE_WARNING

    const std::vector<std::pair<Time, Time>> outside = {{0.0, 0.0}, {-1.0, 0.0}, {1.0, 1.5}, {1.0, -0.5}};
    for (const auto& [T, t] : outside)
        BOOST_CHECK_EXCEPTION(Engine(heston).Phi(s, w, T, t), Error, ExpectedErrorMessage("must lie between 0 and T"));
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousGeometricAveragePriceHestonCurves)
{
    BOOST_TEST_MESSAGE("Testing analytic continuous geometric Asians under Heston on curves that bend...");

    // The average's forward takes the integral of what the rates come to until each time. On curves whose forward rates
    // jump it is a sum over their pieces. The engine took one rule over the whole time to expiry, which left prices on
    // these curves up to 1.2e-4 off.

    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Real s0 = 100.0, v = 0.04;
    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(s0));
    const std::vector<Date> dates = {today, today + 40, today + 41, today + 200, today + 400};
    const std::vector<Rate> risky = {0.01, 0.01, 3.0, 0.03, -0.02}, paid = {0.02, 0.02, 0.02, 0.06, 0.0};
    for (const DayCounter& dc : {DayCounter(Actual365Fixed()), DayCounter(Actual360())})
    {
        const Handle<YieldTermStructure> rTS(
            ext::make_shared<InterpolatedForwardCurve<BackwardFlat>>(dates, risky, dc));
        const Handle<YieldTermStructure> qTS(ext::make_shared<InterpolatedForwardCurve<BackwardFlat>>(dates, paid, dc));
        for (Integer days : {41, 120, 365})
        {
            const Date expiry = today + days;
            const Time T = dc.yearFraction(today, expiry);
            Real carry = 0.0, integral = 0.0;
            for (Size i = 1; i < dates.size() && dates[i - 1] < expiry; ++i)
            {
                const Time dt = dc.yearFraction(dates[i - 1], std::min(dates[i], expiry));
                integral += (carry + 0.5 * (risky[i] - paid[i]) * dt) * dt;
                carry += (risky[i] - paid[i]) * dt;
            }
            // at a variance that stays as it is the average's logarithm has a variance of v T / 3
            const Real forward = s0 * std::exp(integral / T - v * T / 4.0 + v * T / 6.0);
            const Real expected =
                blackFormula(Option::Call, 105.0, forward, std::sqrt(v * T / 3.0), rTS->discount(expiry));
            ContinuousAveragingAsianOption option(Average::Geometric,
                                                  ext::make_shared<PlainVanillaPayoff>(Option::Call, 105.0),
                                                  ext::make_shared<EuropeanExercise>(expiry));
            option.setPricingEngine(ext::make_shared<AnalyticContinuousGeometricAveragePriceAsianHestonEngine>(
                ext::make_shared<HestonProcess>(rTS, qTS, spot, v, 1.0, v, 0.0, -0.5)));
            const Real calculated = option.NPV();
            BOOST_CHECK_MESSAGE(std::fabs(calculated - expected) <= 1e-10,
                                "failed to reproduce the price on curves that bend"
                                    << "\n    day counter:   " << dc.name() << "\n    days:          " << days
                                    << std::setprecision(15) << "\n    calculated:    " << calculated
                                    << "\n    expected:      " << expected);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousGeometricAveragePriceHestonBudget)
{
    BOOST_TEST_MESSAGE("Testing analytic continuous geometric Asians under Heston with a small budget...");

    // What can't be priced to the accuracy asked within the budget is refused, and so are parameters that aren't finite
    // numbers.

    const DayCounter dc = Actual365Fixed();
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.05, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.0, dc));
    const auto process = [&](Real kappa, Real sigma)
    { return ext::make_shared<HestonProcess>(rTS, qTS, spot, 0.09, kappa, 0.09, sigma, -0.9); };
    using Engine = AnalyticContinuousGeometricAveragePriceAsianHestonEngine;

    ContinuousAveragingAsianOption option(Average::Geometric, ext::make_shared<PlainVanillaPayoff>(Option::Call, 130.0),
                                          ext::make_shared<EuropeanExercise>(today + 1825));
    const auto refused = [&](const ext::shared_ptr<Engine>& engine, const std::string& message)
    {
        option.setPricingEngine(engine);
        BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage(message));
    };
    const auto downward = process(0.5, 1.5);
    refused(ext::make_shared<Engine>(downward, 1e-10, 100), "maximum number of function evaluations exceeded");
    refused(ext::make_shared<Engine>(downward, 1e-10, 400), "maximum number of steps exceeded: more than 4000");
    refused(ext::make_shared<Engine>(downward, 1e-15, 100000), "is below what the integrator resolves");
    refused(ext::make_shared<Engine>(process(0.5, std::numeric_limits<Real>::infinity())), "no step can be taken");
    refused(ext::make_shared<Engine>(process(std::numeric_limits<Real>::quiet_NaN(), 1.5)),
            "non-finite forward of the average");

    option.setPricingEngine(ext::make_shared<Engine>(downward));
    const Real expected = option.NPV();
    BOOST_CHECK(option.result<Size>("evaluations") > 0 && option.result<Size>("steps") > 0);
    option.setPricingEngine(ext::make_shared<Engine>(downward, 1e-10, 100000));
    BOOST_CHECK_EQUAL(option.NPV(), expected);

    QL_DEPRECATED_DISABLE_WARNING
    option.setPricingEngine(ext::make_shared<Engine>(downward, 50));
    BOOST_CHECK_EQUAL(option.NPV(), expected);
    option.setPricingEngine(ext::make_shared<Engine>(downward, 50, 100));
    BOOST_CHECK_EQUAL(option.NPV(), expected);
    QL_DEPRECATED_ENABLE_WARNING
}

BOOST_AUTO_TEST_CASE(testAnalyticContinuousGeometricAveragePriceHestonStartDate)
{
    BOOST_TEST_MESSAGE("Testing the start date of continuous geometric Asians under Heston...");

    // The engine prices an averaging that starts on the risk-free curve's reference date, which can be a settlement
    // date. It priced an option that names another start date as one of these, 53 % too high at the money where the
    // averaging began half a year ago (#955).

    const DayCounter dc = Actual365Fixed();
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    const auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0);
    const auto exercise = ext::make_shared<EuropeanExercise>(today + 365);
    for (const Date& reference : {today, today + 2})
    {
        const Handle<YieldTermStructure> rTS(flatRate(reference, 0.05, dc));
        const Handle<YieldTermStructure> qTS(flatRate(reference, 0.01, dc));
        const auto engine = ext::make_shared<AnalyticContinuousGeometricAveragePriceAsianHestonEngine>(
            ext::make_shared<HestonProcess>(rTS, qTS, spot, 0.04, 1.15, 0.0348, 0.39, -0.64));
        ContinuousAveragingAsianOption unnamed(Average::Geometric, payoff, exercise);
        unnamed.setPricingEngine(engine);
        ContinuousAveragingAsianOption named(Average::Geometric, reference, payoff, exercise);
        named.setPricingEngine(engine);
        BOOST_CHECK_EQUAL(named.NPV(), unnamed.NPV());
        for (Integer days : {-180, -1, 1, 180})
        {
            ContinuousAveragingAsianOption other(Average::Geometric, reference + days, payoff, exercise);
            other.setPricingEngine(engine);
            BOOST_CHECK_EXCEPTION(other.NPV(), Error, ExpectedErrorMessage("the averaging must start on"));
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAveragePriceHeston)
{

    BOOST_TEST_MESSAGE("Testing analytic discrete geometric average-price Asians under Heston...");

    // 30-day options need wider tolerance due to uncertainty around what "weekly
    // fixing" dates mean over a 30-day month!
    Real tol[] = {3.0e-2, 2.0e-2, 2.0e-2, 2.0e-2, 3.0e-2, 4.0e-2, 8.0e-2, 1.0e-2, 2.0e-2,
                  3.0e-2, 3.0e-2, 4.0e-2, 2.0e-2, 1.0e-2, 1.0e-2, 2.0e-2, 3.0e-2, 4.0e-2};

    DayCounter dc = Actual365Fixed();
    Date today = Settings::instance().evaluationDate();

    Handle<Quote> spot(ext::shared_ptr<Quote>(new SimpleQuote(100)));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.05));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);

    Real v0 = 0.09;
    Real kappa = 1.15;
    Real theta = 0.0348;
    Real sigma = 0.39;
    Real rho = -0.64;

    ext::shared_ptr<HestonProcess> hestonProcess(new HestonProcess(
        Handle<YieldTermStructure>(rTS), Handle<YieldTermStructure>(qTS), spot, v0, kappa, theta, sigma, rho));

    ext::shared_ptr<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine> engine(
        new AnalyticDiscreteGeometricAveragePriceAsianHestonEngine(hestonProcess));

    AsianOptionTests::testDiscreteGeometricAveragePriceHeston(engine, tol);
}

BOOST_AUTO_TEST_CASE(testDiscreteGeometricAveragePriceHestonPastFixings)
{

    BOOST_TEST_MESSAGE("Testing Analytic vs MC for seasoned discrete geometric Asians under Heston...");

    // 30-day options need wider tolerance due to uncertainty around what "weekly
    // fixing" dates mean over a 30-day month!

    int days[] = {30, 90, 180, 360, 720};
    Real strikes[] = {90, 100, 110};

    Real tol[3][5][2] = {{{
                              0.04, // strike=90, days=30, k=0
                              0.04, // strike=90, days=30, k=1
                          },
                          {
                              0.04, // strike=90, days=90, k=0
                              0.04, // strike=90, days=90, k=1
                          },
                          {
                              0.04, // strike=90, days=180, k=0
                              0.04, // strike=90, days=180, k=1
                          },
                          {
                              0.05, // strike=90, days=360, k=0
                              0.04, // strike=90, days=360, k=1
                          },
                          {
                              0.04, // strike=90, days=720, k=0
                              0.04, // strike=90, days=720, k=1
                          }},

                         {{
                              0.04, // strike=100, days=30, k=0
                              0.04, // strike=100, days=30, k=1
                          },
                          {
                              0.04, // strike=100, days=90, k=0
                              0.04, // strike=100, days=90, k=1
                          },
                          {
                              0.04, // strike=100, days=180, k=0
                              0.04, // strike=100, days=180, k=1
                          },
                          {
                              0.06, // strike=100, days=360, k=0
                              0.06, // strike=100, days=360, k=1
                          },
                          {
                              0.06, // strike=100, days=720, k=0
                              0.05, // strike=100, days=720, k=1
                          }},

                         {{
                              0.04, // strike=110, days=30, k=0
                              0.04, // strike=110, days=30, k=1
                          },
                          {
                              0.04, // strike=110, days=90, k=0
                              0.04, // strike=110, days=90, k=1
                          },
                          {
                              0.04, // strike=110, days=180, k=0
                              0.04, // strike=110, days=180, k=1
                          },
                          {
                              0.05, // strike=110, days=360, k=0
                              0.04, // strike=110, days=360, k=1
                          },
                          {
                              0.06, // strike=110, days=720, k=0
                              0.05, // strike=110, days=720, k=1
                          }}};

    DayCounter dc = Actual365Fixed();
    Date today = Settings::instance().evaluationDate();

    Handle<Quote> spot(ext::shared_ptr<Quote>(new SimpleQuote(100)));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.05));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);

    Real v0 = 0.09;
    Real kappa = 1.15;
    Real theta = 0.0348;
    Real sigma = 0.39;
    Real rho = -0.64;

    ext::shared_ptr<HestonProcess> hestonProcess(new HestonProcess(
        Handle<YieldTermStructure>(rTS), Handle<YieldTermStructure>(qTS), spot, v0, kappa, theta, sigma, rho));

    ext::shared_ptr<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine> analyticEngine(
        new AnalyticDiscreteGeometricAveragePriceAsianHestonEngine(hestonProcess));

    ext::shared_ptr<PricingEngine> mcEngine =
        MakeMCDiscreteGeometricAPHestonEngine<LowDiscrepancy>(hestonProcess).withSamples(8191).withSeed(43);

    Option::Type type(Option::Call);
    Average::Type averageType = Average::Geometric;

    for (Size strike_index = 0; strike_index < std::size(strikes); strike_index++)
    {

        for (Size day_index = 0; day_index < std::size(days); day_index++)
        {

            for (Size k = 0; k < 2; k++)
            {

                Size futureFixings = int(std::floor(days[day_index] / 30.0));
                std::vector<Date> fixingDates(futureFixings);
                Date expiryDate = today + days[day_index] * Days;

                for (int i = futureFixings - 1; i >= 0; i--)
                {
                    fixingDates[i] = expiryDate - i * 30;
                }

                ext::shared_ptr<Exercise> europeanExercise(new EuropeanExercise(expiryDate));
                ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strikes[strike_index]));

                Real runningAccumulator = 1.0;
                Size pastFixingsCount = 0;
                if (k == 0)
                {
                    runningAccumulator = 100.0;
                    pastFixingsCount = 1;
                }
                else
                {
                    runningAccumulator = 95.0 * 100.0 * 105.0;
                    pastFixingsCount = 3;
                }

                DiscreteAveragingAsianOption option(averageType, runningAccumulator, pastFixingsCount, fixingDates,
                                                    payoff, europeanExercise);

                option.setPricingEngine(analyticEngine);
                Real analyticPrice = option.NPV();

                option.setPricingEngine(mcEngine);
                Real mcPrice = option.NPV();

                auto tolerance = tol[strike_index][day_index][k];

                if (std::fabs(analyticPrice - mcPrice) > tolerance)
                {
                    REPORT_FAILURE("value", averageType, runningAccumulator, pastFixingsCount, std::vector<Date>(),
                                   payoff, europeanExercise, spot->value(), qRate->value(), rRate->value(), today,
                                   std::sqrt(v0), analyticPrice, mcPrice, tolerance);
                }
            }
        }
    }
}


BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAveragePriceHestonSmallTemp)
{
    BOOST_TEST_MESSAGE("Testing analytic discrete geometric Asians under Heston where F's temp is small...");

    // The engine's F(z1, z2, tau) is cosh(tau temp / 2) + (kappa - z2 sigma^2) sinh(tau temp / 2) / temp, with
    // temp = sqrt(kappa^2 - 2 z1 sigma^2). Its special case for temp -> 0 was taken wherever kappa^2 was within 1e-8
    // of 2 sigma^2, whatever z1, and dropped tau; and where temp is 0 the quotient was 0 / 0 (#385).

    DayCounter dc = Actual365Fixed();
    Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;

    Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Real v0 = 0.04, theta = 0.04;

    std::vector<Date> monthly;
    for (Integer i = 1; i <= 12; ++i)
        monthly.push_back(today + i * Months);
    const std::vector<Date> single = {today + 6 * Months};

    auto heston = [&](Real kappa, Real sigma, Real rho)
    { return ext::make_shared<HestonProcess>(rTS, qTS, spot, v0, kappa, theta, sigma, rho); };
    auto geometric = [&](const std::vector<Date>& fixings, Real kappa, Real sigma, Real rho)
    {
        DiscreteAveragingAsianOption option(Average::Geometric, 1.0, 0, fixings,
                                            ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                            ext::make_shared<EuropeanExercise>(fixings.back()));
        option.setPricingEngine(
            ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(heston(kappa, sigma, rho)));
        return option.NPV();
    };

    // On the line kappa^2 = 2 sigma^2 the price is smooth: it is the average of its neighbours'.
    for (Real kappa : {1.0, 2.0})
    {
        const Real sigma = kappa * std::sqrt(0.5);
        const Real onLine = geometric(monthly, kappa, sigma, -0.5);
        const Real around = 0.5 * (geometric(monthly, kappa, sigma * (1.0 - 1e-6), -0.5) +
                                   geometric(monthly, kappa, sigma * (1.0 + 1e-6), -0.5));
        if (!(std::fabs(onLine - around) < 1e-9))
            BOOST_ERROR("price on kappa^2 = 2 sigma^2 is not its neighbours' average"
                        << "\n    kappa:      " << kappa << "\n    price:      " << onLine
                        << "\n    neighbours: " << around << "\n    difference: " << onLine - around);
    }

    // Next to the Black-Scholes limit the price is the Black-Scholes price at sqrt(theta), up to the Heston price's own
    // first-order term in rho sigma, which adds about 2.4e-7. testAnalyticDiscreteGeometricAveragePriceHestonSmallSigma
    // takes larger kappas.
    DiscreteAveragingAsianOption blackScholesOption(Average::Geometric, 1.0, 0, monthly,
                                                    ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                                    ext::make_shared<EuropeanExercise>(monthly.back()));
    blackScholesOption.setPricingEngine(
        ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianEngine>(ext::make_shared<BlackScholesMertonProcess>(
            spot, qTS, rTS, Handle<BlackVolTermStructure>(flatVol(today, std::sqrt(theta), dc)))));
    const Real blackScholes = blackScholesOption.NPV();
    for (Real kappa : {1e-6, 1e-5, 1e-4})
    {
        const Real price = geometric(monthly, kappa, 1e-6, -0.5);
        if (!(std::fabs(price - blackScholes) < 1e-5))
            BOOST_ERROR("price next to the Black-Scholes limit is not the Black-Scholes price"
                        << "\n    kappa:         " << kappa << "\n    sigma:         1e-6"
                        << "\n    price:         " << price << "\n    Black-Scholes: " << blackScholes
                        << "\n    difference:    " << price - blackScholes);
    }

    // MCDiscreteArithmeticAPHestonEngine takes this engine's price as its control variate's value, so its price is
    // smooth across the line too.
    DiscreteAveragingAsianOption arithmetic(Average::Arithmetic, 0.0, 0, monthly,
                                            ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                            ext::make_shared<EuropeanExercise>(monthly.back()));
    Real controlled[2];
    for (Size i = 0; i < 2; ++i)
    {
        arithmetic.setPricingEngine(
            MakeMCDiscreteArithmeticAPHestonEngine<LowDiscrepancy>(heston(1.0, std::sqrt(0.5) * (1.0 + i * 1e-8), -0.5))
                .withSeed(42)
                .withSamples(4095)
                .withControlVariate(true));
        controlled[i] = arithmetic.NPV();
    }
    if (!(std::fabs(controlled[0] - controlled[1]) < 1e-6))
        BOOST_ERROR("control-variate price on kappa^2 = 2 sigma^2 differs from its neighbour's"
                    << "\n    on the line:   " << controlled[0] << "\n    next to it:    " << controlled[1]
                    << "\n    difference:    " << controlled[0] - controlled[1]);

    // At kappa = 0, temp is 0 on the step from the last fixing to expiry. HestonModel refuses kappa = 0;
    // HestonProcess, which the engine takes, doesn't.
    for (const auto& fixings : {single, monthly})
    {
        const Real atZero = geometric(fixings, 0.0, 0.3, -0.5);
        const Real near = geometric(fixings, 1e-12, 0.3, -0.5);
        if (!(std::fabs(atZero - near) < 1e-10))
            BOOST_ERROR("price at kappa = 0 is not the limit of kappa -> 0" << "\n    fixings:      " << fixings.size()
                                                                            << "\n    kappa = 0:     " << atZero
                                                                            << "\n    kappa = 1e-12: " << near);
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAveragePriceHestonSmallSigma)
{
    BOOST_TEST_MESSAGE("Testing analytic discrete geometric Asians under Heston at a small volatility of variance...");

    // With v0 = theta the price tends to the Black-Scholes price at sqrt(theta) as sigma -> 0. The engine took log F
    // and omega_tilde's recursion in forms whose terms in 1/sigma^2 (2 kappa theta / sigma^2 is 8e10 at kappa 1, sigma
    // 1e-6) amplified the rounding of F near 1, so the price was off by up to 1.1e-3 at sigma 1e-6 and 0.15 at sigma
    // 1e-7, and moved by up to 1.6 when kappa or sigma moved by 1e-8 of itself (#384). What remains here is the
    // price's own first-order term in rho sigma, up to 2.3e-7 at sigma 1e-6, and the closed form's remaining terms in
    // 1/sigma, which move the price by up to 1.4e-8 at sigma 1e-7.

    DayCounter dc = Actual365Fixed();
    Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;

    Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Real v0 = 0.04, theta = 0.04;

    std::vector<Date> monthly;
    for (Integer i = 1; i <= 12; ++i)
        monthly.push_back(today + i * Months);

    DiscreteAveragingAsianOption option(Average::Geometric, 1.0, 0, monthly,
                                        ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                        ext::make_shared<EuropeanExercise>(monthly.back()));
    option.setPricingEngine(
        ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianEngine>(ext::make_shared<BlackScholesMertonProcess>(
            spot, qTS, rTS, Handle<BlackVolTermStructure>(flatVol(today, std::sqrt(theta), dc)))));
    const Real blackScholes = option.NPV();

    for (Real sigma : {1e-6, 1e-7})
    {
        for (Real kappa : {0.1, 1.0, 3.0})
        {
            option.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(
                ext::make_shared<HestonProcess>(rTS, qTS, spot, v0, kappa, theta, sigma, -0.5)));
            const Real price = option.NPV();
            if (!(std::fabs(price - blackScholes) < 1e-6))
                BOOST_ERROR("price at a small volatility of variance is not the Black-Scholes price"
                            << "\n    kappa:         " << kappa << "\n    sigma:         " << sigma
                            << "\n    price:         " << price << "\n    Black-Scholes: " << blackScholes
                            << "\n    difference:    " << price - blackScholes);
        }
    }
}

namespace
{
    // An option on the geometric average of the spot at expiry and of nPast fixings already taken, whose product is
    // runningProduct, priced by the engine at its defaults.
    Real hestonGeometricOneToCome(const Date& today,
                                  const DayCounter& dc,
                                  Rate r,
                                  Rate q,
                                  Real kappa,
                                  Real theta,
                                  Real sigma,
                                  Real rho,
                                  Real v0,
                                  Option::Type type,
                                  Real strike,
                                  const Date& expiry,
                                  Size nPast,
                                  Real runningProduct)
    {
        Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
        Handle<YieldTermStructure> rTS(flatRate(today, r, dc));
        Handle<YieldTermStructure> qTS(flatRate(today, q, dc));
        DiscreteAveragingAsianOption option(Average::Geometric, runningProduct, nPast, {expiry},
                                            ext::make_shared<PlainVanillaPayoff>(type, strike),
                                            ext::make_shared<EuropeanExercise>(expiry));
        option.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(
            ext::make_shared<HestonProcess>(rTS, qTS, spot, v0, kappa, theta, sigma, rho)));
        return option.NPV();
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAveragePriceHestonOneFixingToCome)
{
    BOOST_TEST_MESSAGE("Testing analytic discrete geometric Asians under Heston with one fixing to come...");

    // With one fixing still to come, at expiry, the average is a power of the spot then, and with no past fixings it
    // is the spot, so the option is the European one. The expected values are those prices to 30 digits: Lewis's form
    // of the option on that power, integrated in 30-digit arithmetic to where the integrand's bound is below 1e-16 of
    // the strike, with Heston's characteristic function in a form whose log is checked for continuity. The engine took
    // Eqs (23)-(24) on 128 Gauss-Legendre nodes from 1e-8 of a fixed cut-off of 100 to the cut-off, with the principal
    // log of F as written (#392), and was off on these rows by 2.84 on the first two, 0.188 on the third, 2.8e-6 on the
    // fourth, NaN on the fifth, where F overflowed, 0.015 near rho = 1, 16.8 on the forward's row, up to 0.035 with
    // three past fixings and 0.041 with five.

    DayCounter dc = Actual365Fixed();
    Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;

    const struct
    {
        Real kappa, theta, sigma, rho, v0;
        Rate r, q;
        Option::Type type;
        Real strike;
        Date expiry;
        Size nPast;
        Real runningProduct;
        Real expected;
    } cases[] = {
        // no past fixings: European options
        {5.0, 0.04, 1.5, -0.9, 0.01, 0.03, 0.01, Option::Call, 120.0, today + 6 * Months, 0, 1.0,
         0.00076498892625379835},
        {5.0, 0.04, 1.5, -0.9, 0.01, 0.03, 0.01, Option::Put, 120.0, today + 6 * Months, 0, 1.0, 18.723435802904323},
        {0.05, 0.04, 1.0, -0.9, 0.01, 0.03, 0.01, Option::Call, 120.0, today + 6 * Months, 0, 1.0,
         0.0016805887240404858},
        {0.05, 0.04, 0.39, 0.5, 0.09, 0.03, 0.01, Option::Call, 80.0, today + 6 * Months, 0, 1.0, 21.521887511321786},
        {1.0, 0.04, 1.0, -0.5, 0.04, 0.03, 0.01, Option::Call, 100.0, today + 30 * Years, 0, 1.0, 42.248040323337939},
        {1.15, 0.04, 1.0, 1.0 - 1e-12, 0.01, 0.03, 0.01, Option::Call, 100.0, today + 182, 0, 1.0, 2.5086925762969776},
        // where rho sigma - kappa, times the time to the one date, is between 20 and 30, the forward taken from the
        // characteristic function at 1 is off by up to 3.8e-6 of itself
        {0.1, 0.04, 1.0, 0.9, 0.25, 0.03, 0.01, Option::Call, 100.0, today + 30 * Years, 0, 1.0, 40.685687117590895},
        // three past fixings at 95, 100 and 105 and one to come, in 30 days, as in
        // testDiscreteGeometricAveragePriceHestonPastFixings
        {1.15, 0.0348, 0.39, -0.64, 0.09, 0.05, 0.0, Option::Call, 90.0, today + 30, 3, 95.0 * 100.0 * 105.0,
         9.9320596928547182},
        {1.15, 0.0348, 0.39, -0.64, 0.09, 0.05, 0.0, Option::Call, 100.0, today + 30, 3, 95.0 * 100.0 * 105.0,
         0.82634660392336479},
        {1.15, 0.0348, 0.39, -0.64, 0.09, 0.05, 0.0, Option::Call, 110.0, today + 30, 3, 95.0 * 100.0 * 105.0,
         5.4647861847492e-09},
        // five past fixings at 160 and one to come, in 30 days: the integrand oscillates with a period of about 16
        // and decays slowly, so a 15-point rule over a wider interval can agree with its 7-point one and both be wrong;
        // the put is worth 0 to far below the tolerance, as the average is below the strike only if the spot falls
        // from 100 to below 9.54 in the 30 days
        {0.3, 0.04, 1.0, 0.9, 0.01, 0.05, 0.0, Option::Call, 100.0, today + 30, 5, 104857600000.0, 47.840440953779712},
        {0.3, 0.04, 1.0, 0.9, 0.01, 0.05, 0.0, Option::Put, 100.0, today + 30, 5, 104857600000.0, 0.0},
    };

    // above the engine's default accuracy on every row, 1e-10 of the larger of the average's forward and the strike:
    // at most 1.5e-8, on the options with five past fixings
    const Real tolerance = 2e-8;
    for (const auto& c : cases)
    {
        const Real price = hestonGeometricOneToCome(today, dc, c.r, c.q, c.kappa, c.theta, c.sigma, c.rho, c.v0, c.type,
                                                    c.strike, c.expiry, c.nPast, c.runningProduct);
        BOOST_CHECK_MESSAGE(std::fabs(price - c.expected) <= tolerance,
                            "failed to reproduce the price with one fixing to come"
                                << "\n    kappa:         " << c.kappa << "\n    sigma:         " << c.sigma
                                << "\n    rho:           " << c.rho << "\n    v0:            " << c.v0
                                << "\n    type:          " << c.type << "\n    strike:        " << c.strike
                                << "\n    expiry:        " << c.expiry << "\n    past fixings:  " << c.nPast
                                << std::setprecision(17) << "\n    price:         " << price << "\n    expected:      "
                                << c.expected << "\n    difference:    " << price - c.expected
                                << "\n    tolerance:     " << tolerance);
    }

    // where the characteristic function falls more slowly than either of the two asymptotics that give the engine its
    // first guess at the integral's end: ended there, the price is 1.2e-9 off at an accuracy of 1e-12
    const Date tenYears = today + 10 * Years;
    DiscreteAveragingAsianOption option(Average::Geometric, 1.0, 0, {tenYears},
                                        ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                        ext::make_shared<EuropeanExercise>(tenYears));
    const Handle<YieldTermStructure> noRate(flatRate(today, 0.0, dc));
    option.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(
        ext::make_shared<HestonProcess>(noRate, noRate, Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), 0.56, 2.5,
                                        0.46, 1.4, -0.3),
        1e-12, 100000));
    const Real expected = 69.294674050428124;
    const Real difference = option.NPV() - expected;
    BOOST_CHECK_MESSAGE(std::fabs(difference) <= 1e-10,
                        "failed to reproduce the price at an accuracy of 1e-12"
                            << std::setprecision(17) << "\n    price:         " << option.NPV()
                            << "\n    expected:      " << expected << "\n    difference:    " << difference);
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAveragePriceHestonKnownAverage)
{
    BOOST_TEST_MESSAGE("Testing analytic discrete geometric Asians under Heston whose average is known...");

    // Where no fixing is to come after today, or the variance starts at 0 and stays there, the average is known, and
    // the option is worth its discounted intrinsic value, which the engine takes exactly: Phi(s) is F^s there, and the
    // integrand doesn't decay. Eqs (23)-(24) on their fixed nodes were off by up to 0.33 on these rows. A schedule with
    // no fixings, past or to come, is refused; Eqs (23)-(24) gave NaN.

    DayCounter dc = Actual365Fixed();
    Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Real s0 = 100.0;
    const Rate r = 0.05, q = 0.01;
    Handle<Quote> spot(ext::make_shared<SimpleQuote>(s0));
    Handle<YieldTermStructure> rTS(flatRate(today, r, dc));
    Handle<YieldTermStructure> qTS(flatRate(today, q, dc));
    const auto engine = [&](Real v0, Real kappa, Real theta)
    {
        return ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(
            ext::make_shared<HestonProcess>(rTS, qTS, spot, v0, kappa, theta, 0.39, -0.64));
    };

    std::vector<Date> monthly;
    Real meanTime = 0.0;
    for (Integer i = 1; i <= 12; ++i)
    {
        monthly.push_back(today + i * Months);
        meanTime += dc.yearFraction(today, monthly.back()) / 12.0;
    }

    const Real tolerance = 1e-12;
    const auto check = [&](const std::string& schedule, DiscreteAveragingAsianOption& option, Real average,
                           const Date& expiry, Option::Type type, Real strike)
    {
        const Real expected = std::exp(-r * dc.yearFraction(today, expiry)) *
                              std::max(type == Option::Call ? average - strike : strike - average, 0.0);
        const Real calculated = option.NPV();
        BOOST_CHECK_MESSAGE(std::fabs(calculated - expected) <= tolerance,
                            "failed to price an option on a known average at its discounted intrinsic value"
                                << std::setprecision(17) << "\n    schedule:    " << schedule << "\n    type:        "
                                << type << "\n    strike:      " << strike << "\n    calculated:  " << calculated
                                << "\n    expected:    " << expected << "\n    tolerance:   " << tolerance);
    };

    for (Option::Type type : {Option::Call, Option::Put})
    {
        for (Real strike : {90.0, 100.0, 110.0})
        {
            const auto payoff = ext::make_shared<PlainVanillaPayoff>(type, strike);

            DiscreteAveragingAsianOption allPast(Average::Geometric, 95.0 * 100.0 * 105.0, 3, {}, payoff,
                                                 ext::make_shared<EuropeanExercise>(today + 30));
            allPast.setPricingEngine(engine(0.09, 1.15, 0.0348));
            check("three past fixings, none to come", allPast, std::cbrt(95.0 * 100.0 * 105.0), today + 30, type,
                  strike);

            DiscreteAveragingAsianOption lastToday(Average::Geometric, {today - 60, today - 30, today}, payoff,
                                                   ext::make_shared<EuropeanExercise>(today + 5), {95.0, 105.0});
            lastToday.setPricingEngine(engine(0.09, 1.15, 0.0348));
            check("two past fixings, the last today", lastToday, std::cbrt(95.0 * 105.0 * s0), today + 5, type, strike);

            DiscreteAveragingAsianOption onlyToday(Average::Geometric, 1.0, 0, {today}, payoff,
                                                   ext::make_shared<EuropeanExercise>(today + 30));
            onlyToday.setPricingEngine(engine(0.09, 1.15, 0.0348));
            check("the only fixing today, none past", onlyToday, s0, today + 30, type, strike);

            DiscreteAveragingAsianOption noVariance(Average::Geometric, 1.0, 0, monthly, payoff,
                                                    ext::make_shared<EuropeanExercise>(monthly.back()));
            noVariance.setPricingEngine(engine(0.0, 1.15, 0.0));
            check("v0 and theta 0", noVariance, s0 * std::exp((r - q) * meanTime), monthly.back(), type, strike);
            noVariance.setPricingEngine(engine(0.0, 0.0, 0.0348));
            check("v0 and kappa 0", noVariance, s0 * std::exp((r - q) * meanTime), monthly.back(), type, strike);

            // expiring today, where today's events count, so that the option isn't expired
            Settings::instance().includeReferenceDateEvents() = true;
            DiscreteAveragingAsianOption expiringToday(Average::Geometric, {today - 30, today}, payoff,
                                                       ext::make_shared<EuropeanExercise>(today), {95.0});
            expiringToday.setPricingEngine(engine(0.09, 1.15, 0.0348));
            check("one past fixing, the last today, expiring today", expiringToday, std::sqrt(95.0 * s0), today, type,
                  strike);
            Settings::instance().includeReferenceDateEvents() = false;
        }
    }

    DiscreteAveragingAsianOption noFixings(Average::Geometric, 1.0, 0, {},
                                           ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                           ext::make_shared<EuropeanExercise>(today + 30));
    noFixings.setPricingEngine(engine(0.09, 1.15, 0.0348));
    BOOST_CHECK_EXCEPTION(noFixings.NPV(), Error, ExpectedErrorMessage("no fixing dates and no past fixings given"));

    // As an arithmetic engine's control variate, which leaves the past fixings out, an option with no fixing to come
    // throws what that engine throws there; Eqs (23)-(24) gave NaN. The MC engine prices its control variate before
    // it checks the schedule, so its caller gets the same exception as before. Any other error fails the check
    // rather than ending the case.
    const auto pastFixingsOnly = [](const Error& e)
    { return dynamic_cast<const detail::PastFixingsOnly*>(&e) != nullptr; };
    DiscreteAveragingAsianOption seasonedOut(Average::Arithmetic, 12 * 100.0, 12, {},
                                             ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                             ext::make_shared<EuropeanExercise>(today + 14));
    seasonedOut.setPricingEngine(engine(0.09, 1.15, 0.0348));
    BOOST_CHECK_EXCEPTION(seasonedOut.NPV(), Error, pastFixingsOnly);
    seasonedOut.setPricingEngine(MakeMCDiscreteArithmeticAPHestonEngine<LowDiscrepancy>(
                                     ext::make_shared<HestonProcess>(rTS, qTS, spot, 0.09, 1.15, 0.0348, 0.39, -0.64))
                                     .withSamples(1023)
                                     .withSteps(12)
                                     .withControlVariate(true));
    BOOST_CHECK_EXCEPTION(seasonedOut.NPV(), Error, pastFixingsOnly);
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAveragePriceHestonStrikesAtOrBelowZero)
{
    BOOST_TEST_MESSAGE("Testing analytic discrete geometric Asians under Heston struck at or below zero...");

    // At a strike at or below 0 the call is exercised on every path and the put on none, so the call is worth the
    // discounted forward of the average less the discounted strike, and the put nothing (#398). On one fixing to come
    // the forward is the spot's; on more it comes from put-call parity at a strike of 100, where the engine integrates.

    DayCounter dc = Actual365Fixed();
    Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Real s0 = 100.0;
    const Rate r = 0.05, q = 0.01;
    Handle<Quote> spot(ext::make_shared<SimpleQuote>(s0));
    Handle<YieldTermStructure> rTS(flatRate(today, r, dc));
    Handle<YieldTermStructure> qTS(flatRate(today, q, dc));
    const auto process = ext::make_shared<HestonProcess>(rTS, qTS, spot, 0.09, 1.15, 0.0348, 0.39, -0.64);
    const auto engine = ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(process);

    const Date expiry = today + 60;
    const DiscountFactor discount = rTS->discount(expiry);
    struct Schedule
    {
        std::string description;
        Real product;
        Size past;
        std::vector<Date> toCome;
        Real forward;
    };
    const auto price = [&](const Schedule& schedule, Option::Type type, Real strike)
    {
        DiscreteAveragingAsianOption option(Average::Geometric, schedule.product, schedule.past, schedule.toCome,
                                            ext::make_shared<PlainVanillaPayoff>(type, strike),
                                            ext::make_shared<EuropeanExercise>(expiry));
        option.setPricingEngine(engine);
        return option.NPV();
    };

    std::vector<Schedule> schedules = {
        {"one fixing to come", 1.0, 0, {today + 30}, s0 * std::exp((r - q) * dc.yearFraction(today, today + 30))},
        {"two fixings to come", 1.0, 0, {today + 30, today + 60}, Null<Real>()},
        {"two past fixings, two to come", 95.0 * 105.0, 2, {today + 30, today + 60}, Null<Real>()}};

    const Real tolerance = 1e-12;
    for (Schedule& schedule : schedules)
    {
        if (schedule.forward == Null<Real>())
            schedule.forward =
                100.0 + (price(schedule, Option::Call, 100.0) - price(schedule, Option::Put, 100.0)) / discount;
        for (Real strike : {0.0, -1e-10, -10.0})
        {
            const Real expected = discount * (schedule.forward - strike);
            const Real call = price(schedule, Option::Call, strike);
            BOOST_CHECK_MESSAGE(std::fabs(call - expected) <= tolerance * expected,
                                "failed to price a call struck at or below zero at its discounted intrinsic value"
                                    << std::setprecision(17) << "\n    schedule:    " << schedule.description
                                    << "\n    strike:      " << strike << "\n    calculated:  " << call
                                    << "\n    expected:    " << expected << "\n    tolerance:   " << tolerance);
            const Real put = price(schedule, Option::Put, strike);
            BOOST_CHECK_MESSAGE(put == 0.0, "a put struck at or below zero isn't worth nothing"
                                                << std::setprecision(17)
                                                << "\n    schedule:    " << schedule.description
                                                << "\n    strike:      " << strike << "\n    calculated:  " << put);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAveragePriceHestonTimeValueBound)
{
    BOOST_TEST_MESSAGE("Testing analytic discrete geometric Asians under Heston whose time value is negligible...");

    // Once most of its fixings have passed the average hardly moves, and away from its forward the option is worth its
    // discounted intrinsic value to far below the accuracy asked. The integral would take up to 685,905 evaluations
    // there, more than the budget, so the engine first bounds the time value by a moment of the average (#397).

    DayCounter dc = Actual365Fixed();
    Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    Handle<Quote> spot(ext::make_shared<SimpleQuote>(1.0));
    Handle<YieldTermStructure> rTS(flatRate(today, 0.05, dc));
    Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const auto price = [&](Size past, const std::vector<Date>& toCome, Real v0, Real kappa, Real theta, Real sigma,
                           Real rho, Option::Type type, Real strike)
    {
        DiscreteAveragingAsianOption option(Average::Geometric, 1.0, past, toCome,
                                            ext::make_shared<PlainVanillaPayoff>(type, strike),
                                            ext::make_shared<EuropeanExercise>(toCome.back()));
        option.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(
            ext::make_shared<HestonProcess>(rTS, qTS, spot, v0, kappa, theta, sigma, rho)));
        return option.NPV();
    };

    // 250 past fixings at the spot and one to come, and strikes forty orders of magnitude away on four to come
    const auto intrinsic = [&](Size past, const std::vector<Date>& toCome, const std::vector<Real>& strikes)
    {
        const auto at = [&](Option::Type type, Real strike)
        { return price(past, toCome, 0.01, 0.3, 0.04, 1.0, 0.9, type, strike); };
        const DiscountFactor discount = rTS->discount(toCome.back());
        const Real forward = 1.0 + (at(Option::Call, 1.0) - at(Option::Put, 1.0)) / discount;
        for (Real strike : strikes)
        {
            for (Option::Type type : {Option::Call, Option::Put})
            {
                const Real expected =
                    discount * std::max(type == Option::Call ? forward - strike : strike - forward, 0.0);
                const Real calculated = at(type, strike);
                BOOST_CHECK_MESSAGE(
                    std::fabs(calculated - expected) <= 1e-12 * expected,
                    "failed to price an option of negligible time value at its discounted intrinsic value"
                        << std::setprecision(17) << "\n    past fixings:  " << past << "\n    last fixing:   "
                        << toCome.back() << "\n    type:          " << type << "\n    strike:        " << strike
                        << "\n    calculated:    " << calculated << "\n    expected:      " << expected);
            }
        }
    };
    intrinsic(250, {today + 1}, {0.7, 0.8, 0.9, 1.1, 1.2, 1.3});
    intrinsic(250, {today + 7}, {0.7, 0.8, 0.9, 1.1, 1.2, 1.3});
    intrinsic(0, {today + 30, today + 60, today + 90, today + 120}, {1e-40, 1e40});

    // Where the moment is infinite its formula gives a number all the same, a small one on the first three options
    // below, and the bound on the fourth is 8.7e-6, above the accuracy: each has a time value, which has to be kept.
    // The expected values are Lewis's integral on a characteristic function that small steps of the model's linear
    // system give, without the closed form.
    struct Row
    {
        Size past;
        Integer toCome, every;
        Real v0, kappa, theta, sigma, rho;
        Option::Type type;
        Real strike, expected;
    };
    const Row rows[] = {{2, 1, 365, 0.04, 0.1, 0.13, 0.6, 0.996, Option::Call, 1.2, 0.003380637800552},
                        {0, 2, 90, 0.025, 1.0, 0.09, 0.2, -0.9, Option::Put, 0.8, 0.001264867901313},
                        {0, 4, 90, 0.011, 0.9, 0.05, 0.4, -0.1, Option::Put, 0.8, 0.000794100983513},
                        {0, 1, 365, 0.018, 0.3, 0.12, 0.1, 0.6, Option::Put, 0.5, 1.4365983e-08}};
    const Real tolerance = 1e-11;
    for (const Row& row : rows)
    {
        std::vector<Date> toCome;
        for (Integer i = 1; i <= row.toCome; ++i)
            toCome.push_back(today + i * row.every);
        const Real calculated =
            price(row.past, toCome, row.v0, row.kappa, row.theta, row.sigma, row.rho, row.type, row.strike);
        BOOST_CHECK_MESSAGE(std::fabs(calculated - row.expected) <= tolerance,
                            "failed to reproduce the price of an option with a time value"
                                << std::setprecision(17) << "\n    past fixings:  " << row.past
                                << "\n    to come:       " << row.toCome << "\n    sigma, rho:    " << row.sigma << ", "
                                << row.rho << "\n    strike:        " << row.strike
                                << "\n    calculated:    " << calculated << "\n    expected:      " << row.expected
                                << "\n    tolerance:     " << tolerance);
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAveragePriceHestonUnits)
{
    BOOST_TEST_MESSAGE("Testing analytic discrete geometric Asians under Heston in other units of the spot...");

    // The price is homogeneous of degree one in the spot and the strike. The engine's integrator takes an absolute
    // tolerance, relativeAccuracy times the larger of the forward and the strike, and refuses one at or below
    // QL_EPSILON, which small units of the spot would give; so the engine divides the integrand and the tolerance by
    // the power of two at or below that larger value, which changes nothing else the integrator computes.

    DayCounter dc = Actual365Fixed();
    Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));

    std::vector<Date> monthly;
    for (Integer i = 1; i <= 12; ++i)
        monthly.push_back(today + i * Months);

    const auto price = [&](Real unit)
    {
        Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0 * unit));
        DiscreteAveragingAsianOption option(Average::Geometric, 1.0, 0, monthly,
                                            ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0 * unit),
                                            ext::make_shared<EuropeanExercise>(monthly.back()));
        option.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(
            ext::make_shared<HestonProcess>(rTS, qTS, spot, 0.04, 1.15, 0.0348, 0.39, -0.64)));
        return option.NPV() / unit;
    };

    const Real reference = price(1.0);
    // the integrator decides alike in every unit, so the prices differ only by the inputs' rounding (2.0e-13 at most
    // with GCC, contracted or not)
    const Real tolerance = 1e-10;
    for (Real unit : {std::ldexp(1.0, -30), 1e-9, 1e9})
    {
        const Real scaled = price(unit);
        BOOST_CHECK_MESSAGE(std::fabs(scaled - reference) <= tolerance,
                            "price not homogeneous in the spot and the strike"
                                << std::setprecision(17) << "\n    unit:          " << unit
                                << "\n    price / unit:  " << scaled << "\n    at unit 1:     " << reference);
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAveragePriceHestonBudget)
{
    BOOST_TEST_MESSAGE("Testing analytic discrete geometric Asians under Heston with a small budget...");

    // A budget too small for the integrand's oscillation, or an accuracy the integrator can't resolve, is refused
    // before any integration, with the engine's own message, and so is a budget that the first pieces' refinements
    // use up, once they have.

    DayCounter dc = Actual365Fixed();
    Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const auto process = ext::make_shared<HestonProcess>(rTS, qTS, spot, 0.04, 1.15, 0.0348, 0.39, -0.64);

    const Date expiry = today + 6 * Months;
    DiscreteAveragingAsianOption option(Average::Geometric, 1.0, 0, {expiry},
                                        ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                        ext::make_shared<EuropeanExercise>(expiry));

    option.setPricingEngine(
        ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(process, 1e-10, 100));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("needed to resolve the integrand's oscillation"));

    // the eleven pieces need 165 evaluations, and their refinements 90 more
    option.setPricingEngine(
        ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(process, 1e-10, 200));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("as refinements took the rest"));

    option.setPricingEngine(
        ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(process, 1e-17, 100000));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("is below what the integrator resolves"));

    // the defaults, given explicitly, and the deprecated constructor, whose limit is no longer used
    option.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(process));
    const Real byDefault = option.NPV();
    option.setPricingEngine(
        ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(process, 1e-10, 100000));
    const Real explicitDefaults = option.NPV();
    QL_DEPRECATED_DISABLE_WARNING
    option.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(process, 50.0));
    QL_DEPRECATED_ENABLE_WARNING
    const Real deprecated = option.NPV();
    BOOST_CHECK_MESSAGE(explicitDefaults == byDefault && deprecated == byDefault,
                        "constructors disagree" << std::setprecision(17) << "\n    by default:          " << byDefault
                                                << "\n    explicit defaults:   " << explicitDefaults
                                                << "\n    deprecated (50.0):   " << deprecated);
}

BOOST_AUTO_TEST_CASE(testAnalyticDiscreteGeometricAveragePriceHestonPhiWinding)
{
    BOOST_TEST_MESSAGE("Testing analytic discrete geometric Asians under Heston where Phi's log winds...");

    // Phi needs log F on each interval continued from tau = 0, where F is 1. The engine takes it as
    // x + log(1 + q e^{-2x}) - log(1 + q), which doesn't overflow where F's cosh and sinh would, and adds 2 pi i for
    // each time 1 + q e^{-2 s x} crosses the negative real axis as s goes from 0 to 1. On the pricing integral's line
    // no option measured has a crossing (#392), but Phi is public: at this s and w one interval has one, and without
    // it Phi is 25 % off. The expected value is Phi in 40-digit arithmetic, each log F followed along tau from 0.

    DayCounter dc = Actual365Fixed();
    Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));

    // twelve annual fixings, the last at expiry; the parameters are from a search for crossings
    std::vector<Time> fixingTimes, tauK(1, 0.0);
    for (Integer i = 1; i <= 12; ++i)
    {
        fixingTimes.push_back(i);
        tauK.push_back(i);
    }
    tauK.push_back(12.0);
    const AnalyticDiscreteGeometricAveragePriceAsianHestonEngine engine(
        ext::make_shared<HestonProcess>(rTS, qTS, spot, 0.10224678607179259, 0.60441683049688499, 0.21870800266844304,
                                        2.5675952674609004, 0.87858534316430714));

    const std::complex<Real> s(-3.4205515932330841, -1.1139558121348538), w(0.54664583090670282, 0.34869077235989737);
    const std::complex<Real> phi = engine.Phi(s, w, 0.0, 12.0, 0, fixingTimes, tauK);
    const std::complex<Real> expected(-3.07451636069188247456392422107e-06, -1.61206255617019937799918234866e-07);
    const Real tolerance = 1e-10;
    BOOST_CHECK_MESSAGE(std::abs(phi - expected) <= tolerance * std::abs(expected),
                        "failed to reproduce Phi where its log's factor winds"
                            << std::setprecision(17) << "\n    Phi:            " << phi << "\n    expected:       "
                            << expected << "\n    relative error: " << std::abs(phi - expected) / std::abs(expected)
                            << "\n    tolerance:      " << tolerance);
}

BOOST_AUTO_TEST_CASE(testChoiAsianEngineVsMC)
{
    BOOST_TEST_MESSAGE("Testing ChoiAsianEngine against Monte-Carlo pricer...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(5, January, 2025);
    const Date maturity = today + Period(13, Months);

    std::vector<Date> fixingDates(1, today + Period(1, Months));
    while (fixingDates.back() < maturity - Period(1, Months))
        fixingDates.push_back(fixingDates.back() + Period(1, Months));

    const Size pastFixingsCount = 2;
    const Real runningAccumulator = pastFixingsCount * 97.0;

    const ext::shared_ptr<PlainVanillaPayoff> payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, 110);
    const ext::shared_ptr<EuropeanExercise> exercise = ext::make_shared<EuropeanExercise>(maturity);

    DiscreteAveragingAsianOption option(Average::Arithmetic, runningAccumulator, pastFixingsCount, fixingDates, payoff,
                                        exercise);

    // market data is constant in time
    ext::shared_ptr<BlackScholesMertonProcess> process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100)), Handle<YieldTermStructure>(flatRate(today, 0.035, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.1, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.5, dc)));

    option.setPricingEngine(MakeMCDiscreteArithmeticAPEngine<LowDiscrepancy>(process).withSamples(32000).withSeed(43));
    Real expected = option.NPV();

    option.setPricingEngine(ext::make_shared<ChoiAsianEngine>(process, 20, 2 << 12));
    Real calculated = option.NPV();
    Real diff = std::abs(calculated - expected);
    Real tol = 0.01;

    if (diff > tol)
        REPORT_FAILURE("value", Average::Arithmetic, runningAccumulator, pastFixingsCount, fixingDates, payoff,
                       exercise, process->x0(), 0.035, 0.1, today, 0.5, expected, calculated, tol);

    // market data is not constant in time
    process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100)),
        Handle<YieldTermStructure>(ext::make_shared<ZeroCurve>(
            std::vector<Date>({today, today + Period(3, Months), today + Period(13, Months)}),
            std::vector<Real>({0.1, 0.0, 0.15}), dc, Calendar())),
        Handle<YieldTermStructure>(ext::make_shared<ZeroCurve>(
            std::vector<Date>({today, today + Period(3, Months), today + Period(13, Months)}),
            std::vector<Real>({0.1, 0.2, 0.05}), dc)),
        Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceCurve>(
            today, std::vector<Date>({today + Period(1, Days), today + Period(100, Days), today + Period(13, Months)}),
            std::vector<Real>({0.25, 0.5, 0.4}), dc)));

    option.setPricingEngine(MakeMCDiscreteArithmeticAPEngine<LowDiscrepancy>(process).withSamples(32000).withSeed(43));
    expected = option.NPV();

    option.setPricingEngine(ext::make_shared<ChoiAsianEngine>(process, 20, 2 << 12));
    calculated = option.NPV();

    diff = std::abs(calculated - expected);
    tol = 0.01;

    if (diff > tol)
        REPORT_FAILURE("value", Average::Arithmetic, runningAccumulator, pastFixingsCount, fixingDates, payoff,
                       exercise, process->x0(), 0.0, 0.0, today, 0.0, expected, calculated, tol);
}

BOOST_AUTO_TEST_CASE(testChoiAsianEngineSpecialCases)
{
    BOOST_TEST_MESSAGE("Testing special cases for ChoiAsianEngine...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(5, January, 2025);
    const Date maturity = today + Period(1, Years);

    const Size pastFixingsCount = 2;
    const Real runningAccumulator = pastFixingsCount * 97.0;

    std::vector<Date> fixingDates({today, today + Period(3, Weeks)});

    const Handle<YieldTermStructure> rTS(flatRate(today, 0.2, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.075, dc));
    const Handle<BlackVolTermStructure> vTS(flatVol(today, 0.5, dc));

    const ext::shared_ptr<BlackScholesMertonProcess> process =
        ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100)), qTS, rTS, vTS);

    const ext::shared_ptr<PricingEngine> choiEngine = ext::make_shared<ChoiAsianEngine>(process);

    const ext::shared_ptr<PlainVanillaPayoff> payoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, 103);
    const ext::shared_ptr<EuropeanExercise> exercise = ext::make_shared<EuropeanExercise>(maturity);

    DiscreteAveragingAsianOption asianOption(Average::Arithmetic, runningAccumulator, pastFixingsCount, fixingDates,
                                             payoff, exercise);
    asianOption.setPricingEngine(choiEngine);

    Real calculated = asianOption.NPV();

    Real expected = blackFormula(
        payoff->optionType(), payoff->strike() - (runningAccumulator + process->x0()) / (pastFixingsCount + 2),
        100.0 / (pastFixingsCount + 2) * qTS->discount(fixingDates.back()) / rTS->discount(fixingDates.back()),
        std::sqrt(vTS->blackVariance(fixingDates.back(), payoff->strike())), rTS->discount(maturity));

    Real diff = std::abs(calculated - expected);
    const Real tol = 1000 * QL_EPSILON;

    if (diff > tol)
        REPORT_FAILURE("value", Average::Arithmetic, runningAccumulator, pastFixingsCount, fixingDates, payoff,
                       exercise, process->x0(), 0.075, 0.2, today, 0.5, expected, calculated, tol);

    fixingDates = std::vector<Date>(1, today);

    asianOption = DiscreteAveragingAsianOption(Average::Arithmetic, runningAccumulator, pastFixingsCount, fixingDates,
                                               payoff, exercise);
    asianOption.setPricingEngine(choiEngine);
    calculated = asianOption.NPV();

    expected = rTS->discount(maturity) * (*payoff)((runningAccumulator + process->x0()) / (pastFixingsCount + 1));

    diff = std::abs(calculated - expected);
    if (diff > tol)
        REPORT_FAILURE("value", Average::Arithmetic, runningAccumulator, pastFixingsCount, fixingDates, payoff,
                       exercise, process->x0(), 0.075, 0.2, today, 0.5, expected, calculated, tol);

    fixingDates.clear();
    asianOption = DiscreteAveragingAsianOption(Average::Arithmetic, runningAccumulator, pastFixingsCount, fixingDates,
                                               payoff, exercise);
    asianOption.setPricingEngine(choiEngine);
    calculated = asianOption.NPV();
    expected = rTS->discount(maturity) * (*payoff)(runningAccumulator / pastFixingsCount);

    diff = std::abs(calculated - expected);
    if (diff > tol)
        REPORT_FAILURE("value", Average::Arithmetic, runningAccumulator, pastFixingsCount, fixingDates, payoff,
                       exercise, process->x0(), 0.075, 0.2, today, 0.5, expected, calculated, tol);
}

BOOST_AUTO_TEST_CASE(testChoiAsianEngineKnownAverage)
{
    BOOST_TEST_MESSAGE("Testing ChoiAsianEngine when the average is known...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Real spot = 100.0;
    const auto rTS = flatRate(today, 0.03, dc);
    const auto qTS = flatRate(today, 0.01, dc);

    const std::vector<Date> fixingDates = {today + 30, today + 60};
    const auto exercise = ext::make_shared<EuropeanExercise>(today + 60);
    const DiscountFactor discount = rTS->discount(exercise->lastDate());

    Real average = 0.0;
    for (const Date& d : fixingDates)
        average += spot * qTS->discount(d) / rTS->discount(d) / 2.0;
    const Real sensitivity = discount * average / spot;

    // Below a standard deviation of QL_EPSILON, the volatility is as good as none.
    for (Volatility vol : {0.0, 1e-300, 1e-100, 1e-40, 1e-30, 1e-20, 1e-16})
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(spot)), Handle<YieldTermStructure>(qTS),
            Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
        for (Option::Type type : {Option::Call, Option::Put})
        {
            for (Real strike : {90.0, average, 110.0})
            {
                BOOST_TEST_CONTEXT(type << ", strike " << strike << ", volatility " << vol)
                {
                    const auto payoff = ext::make_shared<PlainVanillaPayoff>(type, strike);
                    DiscreteAveragingAsianOption option(Average::Arithmetic, 0.0, 0, fixingDates, payoff, exercise);
                    option.setPricingEngine(ext::make_shared<ChoiAsianEngine>(process));
                    DiscreteAveragingAsianOption other(Average::Arithmetic, 0.0, 0, fixingDates, payoff, exercise);
                    other.setPricingEngine(ext::make_shared<TurnbullWakemanAsianEngine>(process));

                    const Real expected = discount * (*payoff)(average);
                    Real expectedDelta = 0.5 * int(type) * sensitivity;
                    if (strike != average)
                        expectedDelta = expected > 0.0 ? Real(int(type) * sensitivity) : 0.0;
                    BOOST_CHECK_SMALL(option.NPV() - expected, 1.0e-12);
                    BOOST_CHECK_SMALL(option.delta() - expectedDelta, 1.0e-12);
                    BOOST_CHECK_EQUAL(option.gamma(), 0.0);
                    BOOST_CHECK_SMALL(option.NPV() - other.NPV(), 1.0e-12);
                    BOOST_CHECK_SMALL(option.delta() - other.delta(), 1.0e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testChoiAsianEngineLowVolatility)
{
    BOOST_TEST_MESSAGE("Testing ChoiAsianEngine at low volatility...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const auto rTS = flatRate(today, 0.03, dc);
    const auto qTS = flatRate(today, 0.01, dc);

    const std::vector<Date> fixingDates = {today + 30, today + 60, today + 90};
    const auto exercise = ext::make_shared<EuropeanExercise>(today + 90);

    Real average = 0.0;
    for (const Date& d : fixingDates)
        average += 100.0 * qTS->discount(d) / rTS->discount(d) / 3.0;

    // Moment matching is exact to first order in the volatility, so it's the reference here.  The
    // first two have some fixings or all of them below a standard deviation of QL_EPSILON.
    for (Volatility vol : {6.5e-16, 1.0e-15, 1.0e-14, 2.0e-13, 1.0e-12, 1.0e-10, 1.0e-8, 1.0e-6, 1.0e-4})
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(qTS),
            Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
        for (Option::Type type : {Option::Call, Option::Put})
        {
            for (Real strike : {average, 0.99 * average, 1.01 * average})
            {
                BOOST_TEST_CONTEXT(type << ", strike " << strike << ", volatility " << vol)
                {
                    const auto payoff = ext::make_shared<PlainVanillaPayoff>(type, strike);
                    DiscreteAveragingAsianOption option(Average::Arithmetic, 0.0, 0, fixingDates, payoff, exercise);
                    option.setPricingEngine(ext::make_shared<ChoiAsianEngine>(process));
                    DiscreteAveragingAsianOption other(Average::Arithmetic, 0.0, 0, fixingDates, payoff, exercise);
                    other.setPricingEngine(ext::make_shared<TurnbullWakemanAsianEngine>(process));
                    BOOST_CHECK_SMALL(option.NPV() - other.NPV(), 1.0e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testChoiAsianEngineFixingsKnownToday)
{
    BOOST_TEST_MESSAGE("Testing ChoiAsianEngine with its fixings known today...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const auto rTS = flatRate(today, 0.03, dc);
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.01, dc)),
        Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(flatVol(today, 0.25, dc)));
    const auto engine = ext::make_shared<ChoiAsianEngine>(process);
    const auto exercise = ext::make_shared<EuropeanExercise>(today + 14);
    const DiscountFactor discount = rTS->discount(exercise->lastDate());

    for (Option::Type type : {Option::Call, Option::Put})
    {
        for (Real strike : {95.0, 100.0, 105.0})
        {
            BOOST_TEST_CONTEXT(type << ", strike " << strike)
            {
                const auto payoff = ext::make_shared<PlainVanillaPayoff>(type, strike);
                const Real expected = discount * (*payoff)(100.0);

                // With every fixing past, nothing moves with the spot.
                DiscreteAveragingAsianOption past(Average::Arithmetic, 600.0, 6, std::vector<Date>(), payoff, exercise);
                past.setPricingEngine(engine);
                BOOST_CHECK_SMALL(past.NPV() - expected, 1.0e-12);
                BOOST_CHECK_EQUAL(past.delta(), 0.0);
                BOOST_CHECK_EQUAL(past.gamma(), 0.0);

                // With the last one today, a sixth of the average does.
                Real expectedDelta = 0.5 * int(type) * discount / 6.0;
                if (strike != 100.0)
                    expectedDelta = expected > 0.0 ? Real(int(type) * discount / 6.0) : 0.0;
                DiscreteAveragingAsianOption lastToday(Average::Arithmetic, 500.0, 5, {today}, payoff, exercise);
                lastToday.setPricingEngine(engine);
                BOOST_CHECK_SMALL(lastToday.NPV() - expected, 1.0e-12);
                BOOST_CHECK_SMALL(lastToday.delta() - expectedDelta, 1.0e-12);
                BOOST_CHECK_EQUAL(lastToday.gamma(), 0.0);
            }
        }
    }

    DiscreteAveragingAsianOption noFixings(Average::Arithmetic, 0.0, 0, std::vector<Date>(),
                                           ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), exercise);
    noFixings.setPricingEngine(engine);
    BOOST_CHECK_EXCEPTION(noFixings.NPV(), Error, ExpectedErrorMessage("no past fixings given"));
}

BOOST_AUTO_TEST_CASE(testChoiAsianEngineCoveredStrike)
{
    BOOST_TEST_MESSAGE("Testing ChoiAsianEngine with its strike covered by known fixings...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const auto rTS = flatRate(today, 0.03, dc);
    const auto qTS = flatRate(today, 0.01, dc);
    const Date expiry = today + 60;
    const DiscountFactor discount = rTS->discount(expiry);
    const auto exercise = ext::make_shared<EuropeanExercise>(expiry);

    // A surface with a strike range refuses the effective strike, so this also
    // shows that it isn't read.
    const auto surface =
        ext::make_shared<BlackVarianceSurface>(today, NullCalendar(), std::vector<Date>{today + 30, today + 90},
                                               std::vector<Real>{40.0, 160.0}, Matrix(2, 2, 0.25), dc);
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(qTS),
        Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(surface));
    const auto engine = ext::make_shared<ChoiAsianEngine>(process);

    Real forwards = 0.0;
    std::vector<Date> fixingDates = {today + 30, today + 60};
    for (const Date& d : fixingDates)
        forwards += 100.0 * qTS->discount(d) / rTS->discount(d) / 3.0;

    // One past fixing of 150 makes an effective strike of 0 with the strike at 50, and 200 a negative one.
    for (Real pastFixing : {150.0, 200.0})
    {
        const Real expectedAverage = pastFixing / 3.0 + forwards;
        for (Option::Type type : {Option::Call, Option::Put})
        {
            BOOST_TEST_CONTEXT(type << ", past fixing " << pastFixing)
            {
                DiscreteAveragingAsianOption option(Average::Arithmetic, pastFixing, 1, fixingDates,
                                                    ext::make_shared<PlainVanillaPayoff>(type, 50.0), exercise);
                option.setPricingEngine(engine);
                BOOST_CHECK_SMALL(
                    option.NPV() - (type == Option::Call ? Real(discount * (expectedAverage - 50.0)) : 0.0), 1.0e-12);
                BOOST_CHECK_SMALL(option.delta() - (type == Option::Call ? Real(discount * forwards / 100.0) : 0.0),
                                  1.0e-12);
                BOOST_CHECK_EQUAL(option.gamma(), 0.0);
            }
        }
    }

    // A fixing today counts as known, but it still moves with the spot.
    DiscreteAveragingAsianOption fixingToday(Average::Arithmetic, 0.0, 0, {today, today + 60},
                                             ext::make_shared<PlainVanillaPayoff>(Option::Call, 40.0), exercise);
    fixingToday.setPricingEngine(engine);
    const Real forward = 100.0 * qTS->discount(expiry) / rTS->discount(expiry);
    const Real average = (100.0 + forward) / 2.0;
    BOOST_CHECK_SMALL(fixingToday.NPV() - discount * (average - 40.0), 1.0e-12);
    BOOST_CHECK_SMALL(fixingToday.delta() - discount * average / 100.0, 1.0e-12);
}

BOOST_AUTO_TEST_CASE(testChoiAsianEngineFixingsWithNoVariance)
{
    BOOST_TEST_MESSAGE("Testing ChoiAsianEngine with some fixings having no variance...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const auto rTS = flatRate(today, 0.03, dc);
    const auto qTS = flatRate(today, 0.01, dc);

    // No volatility up to the first fixing.
    const std::vector<Date> dates = {today + 30, today + 60, today + 90};
    const auto curve = ext::make_shared<BlackVarianceCurve>(today, dates, std::vector<Volatility>{0.0, 0.20, 0.25}, dc);
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(qTS),
        Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(curve));
    const auto engine = ext::make_shared<ChoiAsianEngine>(process);

    std::vector<Real> forwards;
    for (const Date& d : dates)
        forwards.push_back(100.0 * qTS->discount(d) / rTS->discount(d));

    for (Option::Type type : {Option::Call, Option::Put})
    {
        for (Real strike : {45.0, 90.0, 110.0})
        {
            BOOST_TEST_CONTEXT(type << ", strike " << strike)
            {
                const auto payoff = ext::make_shared<PlainVanillaPayoff>(type, strike);

                // With one fixing left in the basket, it's Black's formula.
                const auto oneLeft = ext::make_shared<EuropeanExercise>(dates[1]);
                const DiscountFactor discount = rTS->discount(dates[1]);
                DiscreteAveragingAsianOption option(Average::Arithmetic, 0.0, 0, {dates[0], dates[1]}, payoff, oneLeft);
                option.setPricingEngine(engine);
                const Real residualStrike = strike - forwards[0] / 2.0;
                Real expected = 0.0;
                if (residualStrike > 0.0)
                {
                    expected = blackFormula(type, residualStrike, forwards[1] / 2.0,
                                            std::sqrt(curve->blackVariance(dates[1], strike)), discount);
                }
                else if (type == Option::Call)
                {
                    expected = discount * ((forwards[0] + forwards[1]) / 2.0 - strike);
                    BOOST_CHECK_SMALL(option.delta() - discount * (forwards[0] + forwards[1]) / 200.0, 1.0e-12);
                }
                BOOST_CHECK_SMALL(option.NPV() - expected, 1.0e-12);

                // With two, it's the same basket as with that fixing past, at its forward.
                const auto twoLeft = ext::make_shared<EuropeanExercise>(dates[2]);
                DiscreteAveragingAsianOption basket(Average::Arithmetic, 0.0, 0, dates, payoff, twoLeft);
                basket.setPricingEngine(engine);
                DiscreteAveragingAsianOption reference(Average::Arithmetic, forwards[0], 1, {dates[1], dates[2]},
                                                       payoff, twoLeft);
                reference.setPricingEngine(engine);
                BOOST_CHECK_SMALL(basket.NPV() - reference.NPV(), 1.0e-12);
                BOOST_TEST(basket.NPV() >= 0.0);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testContinuousSeasonedAsianOptions)
{
    BOOST_TEST_MESSAGE("Testing seasoned continuous averaging Asian options...");

    DayCounter dc = Actual365Fixed();
    Date today(15, November, 2025);
    Date settlementDate(17, November, 2025);
    Settings::instance().evaluationDate() = today;

    // Market data
    Real spot = 100.0;
    Spread dividendYield = 0.03;
    Rate riskFreeRate = 0.06;
    Volatility volatility = 0.20;
    Date maturity(17, November, 2026);
    Date startDate(17, August, 2025); // Started 3 months ago

    Handle<Quote> underlyingH = makeQuoteHandle(spot);
    Handle<YieldTermStructure> flatTermStructure(ext::make_shared<FlatForward>(settlementDate, riskFreeRate, dc));
    Handle<YieldTermStructure> flatDividendTS(ext::make_shared<FlatForward>(settlementDate, dividendYield, dc));
    Handle<BlackVolTermStructure> flatVolTS(
        ext::make_shared<BlackConstantVol>(settlementDate, TARGET(), volatility, dc));

    ext::shared_ptr<BlackScholesMertonProcess> bsmProcess =
        ext::make_shared<BlackScholesMertonProcess>(underlyingH, flatDividendTS, flatTermStructure, flatVolTS);

    Real strike = 100.0;
    ext::shared_ptr<StrikedTypePayoff> payoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, strike);
    ext::shared_ptr<Exercise> europeanExercise = ext::make_shared<EuropeanExercise>(maturity);

    // Test 1: Fresh (unseasoned) continuous arithmetic option
    ContinuousAveragingAsianOption freshOption(Average::Arithmetic, settlementDate, payoff, europeanExercise);

    freshOption.setPricingEngine(
        ext::make_shared<ContinuousArithmeticAsianLevyEngine>(bsmProcess, makeQuoteHandle(0.0)));

    Real freshNPV = freshOption.NPV();

    // Test 2: Seasoned continuous arithmetic option
    // startDate goes in the option (contract term), currentAverage goes in the engine (market data)
    Real currentAverage = 98.5; // Running average below spot
    ContinuousAveragingAsianOption seasonedOption(Average::Arithmetic, startDate, payoff, europeanExercise);

    seasonedOption.setPricingEngine(
        ext::make_shared<ContinuousArithmeticAsianLevyEngine>(bsmProcess, makeQuoteHandle(currentAverage)));

    Real seasonedNPV = seasonedOption.NPV();

    // Seasoned option should be worth less than fresh option for a put
    // when current average is below strike
    if (seasonedNPV >= freshNPV)
    {
        BOOST_ERROR("Seasoned Asian put option NPV (" << seasonedNPV << ") should be less than fresh option NPV ("
                                                      << freshNPV << ") when current average (" << currentAverage
                                                      << ") is below strike (" << strike << ")");
    }

    // Test 3: Seasoned option with high current average
    Real highAverage = 102.0; // Running average above strike
    ContinuousAveragingAsianOption seasonedHighOption(Average::Arithmetic, startDate, payoff, europeanExercise);

    seasonedHighOption.setPricingEngine(
        ext::make_shared<ContinuousArithmeticAsianLevyEngine>(bsmProcess, makeQuoteHandle(highAverage)));

    Real seasonedHighNPV = seasonedHighOption.NPV();

    // Seasoned option with higher average should be worth even less
    if (seasonedHighNPV >= seasonedNPV)
    {
        BOOST_ERROR("Seasoned Asian put with higher average ("
                    << highAverage << ") should have lower NPV (" << seasonedHighNPV
                    << ") than seasoned option with lower average (" << currentAverage << ", NPV=" << seasonedNPV
                    << ")");
    }

    // Test 4: Continuous geometric should fail for seasoned options (not yet implemented)
    ContinuousAveragingAsianOption seasonedGeometric(Average::Geometric, startDate, payoff, europeanExercise);

    seasonedGeometric.setPricingEngine(
        ext::make_shared<AnalyticContinuousGeometricAveragePriceAsianEngine>(bsmProcess));

    bool caughtExpectedError = false;
    try
    {
        Real npv = seasonedGeometric.NPV();
        (void)npv; // Suppress unused variable warning
    }
    catch (Error&)
    {
        caughtExpectedError = true;
    }

    if (!caughtExpectedError)
    {
        BOOST_ERROR("Seasoned continuous geometric Asian options should "
                    "throw an error (not yet implemented)");
    }
}

BOOST_AUTO_TEST_CASE(testRunningProductOutsideTheNormalRange)
{
    BOOST_TEST_MESSAGE("Testing geometric running products outside a double's normal range...");

    Date today(22, November, 2026);
    Settings::instance().evaluationDate() = today;
    DayCounter dc = Actual365Fixed();
    const Date expiry = today + 30;

    using Engines = std::vector<std::pair<std::string, ext::shared_ptr<PricingEngine>>>;
    // the discrete geometric average-price engines at a spot of s, the analytic Heston one where asked
    auto engines = [&](Real s, bool analyticHeston)
    {
        Handle<Quote> spot(ext::make_shared<SimpleQuote>(s));
        Handle<YieldTermStructure> rTS(flatRate(today, 0.05, dc)), qTS(flatRate(today, 0.01, dc));
        Handle<BlackVolTermStructure> vol(flatVol(today, 0.20, dc));
        auto bs = ext::make_shared<BlackScholesMertonProcess>(spot, qTS, rTS, vol);
        auto heston = ext::make_shared<HestonProcess>(rTS, qTS, spot, 0.04, 1.15, 0.04, 0.39, -0.64);
        Engines result{
            {"analytic Black-Scholes", ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianEngine>(bs)},
            {"Monte Carlo Black-Scholes",
             MakeMCDiscreteGeometricAPEngine<LowDiscrepancy>(bs).withSamples(1023).withSeed(42)},
            {"Monte Carlo Heston",
             MakeMCDiscreteGeometricAPHestonEngine<LowDiscrepancy>(heston).withSamples(1023).withSeed(42)}};
        if (analyticHeston)
            result.emplace_back("analytic Heston",
                                ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(heston));
        return result;
    };
    // n past fixings at the level, daily up to yesterday, and one to come on the expiry; a call struck at the level
    auto seasoned = [&](Real level, Size n)
    {
        std::vector<Date> dates;
        for (Size i = n; i >= 1; --i)
            dates.push_back(today - Integer(i));
        dates.push_back(expiry);
        return ext::make_shared<DiscreteAveragingAsianOption>(
            Average::Geometric, dates, ext::make_shared<PlainVanillaPayoff>(Option::Call, level),
            ext::make_shared<EuropeanExercise>(expiry), std::vector<Real>(n, level));
    };
    // the running product of n past fixings given, and one fixing to come on the expiry; a call struck at the strike
    auto given = [&](Real product, Size n, Real strike)
    {
        return ext::make_shared<DiscreteAveragingAsianOption>(
            Average::Geometric, product, n, std::vector<Date>{expiry},
            ext::make_shared<PlainVanillaPayoff>(Option::Call, strike), ext::make_shared<EuropeanExercise>(expiry));
    };

    // Refused before any engine prices them: a product past the largest double, which is inf, and one below the
    // smallest normal double, which keeps fewer digits than the fixings have. 0 and NaN keep their message.
    struct Refused
    {
        std::string what;
        ext::shared_ptr<DiscreteAveragingAsianOption> option;
        Real spot;
        std::string message;
    };
    const std::string finite = "finite running product required: inf not allowed";
    const std::string normal = "running product of at least";
    const std::string positive = "positive running product required";
    const Refused refused[] = {
        {"155 past fixings at 100", seasoned(100.0, 155), 100.0, finite},
        {"86 past fixings at 4,000", seasoned(4000.0, 86), 4000.0, finite},
        {"a given product of inf", given(std::numeric_limits<Real>::infinity(), 155, 100.0), 100.0, finite},
        {"250 past fixings at 0.052", seasoned(0.052, 250), 0.052, normal},
        {"a given product just below the smallest normal double",
         given(std::nextafter(QL_MIN_POSITIVE_REAL, 0.0), 1022, 0.5), 0.5, normal},
        {"a given product of 0", given(0.0, 10, 100.0), 100.0, positive},
        {"a given product of NaN", given(std::numeric_limits<Real>::quiet_NaN(), 10, 100.0), 100.0, positive}};
    for (const auto& row : refused)
        for (const auto& engine : engines(row.spot, true))
        {
            row.option->setPricingEngine(engine.second);
            try
            {
                Real npv = row.option->NPV();
                BOOST_ERROR(row.what << ", " << engine.first << ": priced at " << npv << " instead of refused with \""
                                     << row.message << "\"");
            }
            catch (std::exception& e)
            {
                if (std::string(e.what()).find(row.message) == std::string::npos)
                    BOOST_ERROR(row.what << ", " << engine.first << ": refused with \"" << e.what()
                                         << "\" instead of \"" << row.message << "\"");
            }
        }

    // Within the range, up to both ends, each engine prices the option at its level as the level times the option at
    // 1, as it should: a call at the level L on n fixings at L is worth L times the same call at 1, so the two prices
    // differ only by rounding. Where a row gives the product, it is the unit option's times L^n, a power of two,
    // exactly. The analytic Heston engine is left out, as #392's fix will move its prices.
    struct Priced
    {
        std::string what;
        ext::shared_ptr<DiscreteAveragingAsianOption> option, unit;
        Real level;
    };
    const Priced priced[] = {{"154 past fixings at 100", seasoned(100.0, 154), seasoned(1.0, 154), 100.0},
                             {"250 past fixings at 0.06", seasoned(0.06, 250), seasoned(1.0, 250), 0.06},
                             {"a given product of the smallest normal double", given(QL_MIN_POSITIVE_REAL, 1022, 0.5),
                              given(1.0, 1022, 1.0), 0.5},
                             {"a given product of the largest double", given(QL_MAX_REAL, 1023, 2.0),
                              given(QL_MAX_REAL / std::ldexp(1.0, 1023), 1023, 1.0), 2.0}};
    const Real tolerance = 1.0e-10;
    for (const auto& row : priced)
    {
        const Engines atLevel = engines(row.level, false), atUnit = engines(1.0, false);
        for (Size j = 0; j < atLevel.size(); ++j)
        {
            try
            {
                row.option->setPricingEngine(atLevel[j].second);
                row.unit->setPricingEngine(atUnit[j].second);
                const Real npv = row.option->NPV(), expected = row.level * row.unit->NPV();
                BOOST_TEST_MESSAGE("    " << row.what << ", " << atLevel[j].first << ": " << npv << " against "
                                          << expected << ", relative " << (npv - expected) / expected);
                if (!(std::fabs(npv - expected) <= tolerance * std::fabs(expected)))
                    BOOST_ERROR(row.what << ", " << atLevel[j].first << ": " << npv << " against " << expected
                                         << ", relative error " << (npv - expected) / expected << ", tolerance "
                                         << tolerance);
            }
            catch (std::exception& e)
            {
                BOOST_ERROR(row.what << ", " << atLevel[j].first << ": refused with \"" << e.what() << "\"");
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testHestonBuilderTakesTheControlVariateWithoutAnArgument)
{
    BOOST_TEST_MESSAGE("Testing that the Heston arithmetic-average builder's withControlVariate() takes it...");

    // MakeMCDiscreteArithmeticAPHestonEngine::withControlVariate defaulted its argument to false, the flag's own
    // starting value, so withControlVariate() left the engine without the control variate (#458), where every other
    // builder's boolean setter defaults to true.  A call at 100 on the arithmetic average of 12 monthly fixings.
    const Date today(22, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const auto process = ext::make_shared<HestonProcess>(
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<YieldTermStructure>(flatRate(today, 0.01, dc)),
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), 0.04, 1.15, 0.04, 0.39, -0.64);
    std::vector<Date> fixings;
    for (Integer i = 1; i <= 12; ++i)
        fixings.push_back(today + i * Months);
    DiscreteAveragingAsianOption option(Average::Arithmetic, 0.0, 0, fixings,
                                        ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                        ext::make_shared<EuropeanExercise>(fixings.back()));
    const auto priced = [&](const ext::shared_ptr<PricingEngine>& engine)
    {
        option.setPricingEngine(engine);
        return std::make_pair(option.NPV(), option.errorEstimate());
    };
    const auto builder = [&]()
    { return MakeMCDiscreteArithmeticAPHestonEngine<PseudoRandom>(process).withSamples(1023).withSeed(42); };
    const auto withoutArgument = priced(builder().withControlVariate());
    const auto withTrue = priced(builder().withControlVariate(true));
    const auto withFalse = priced(builder().withControlVariate(false));
    BOOST_CHECK_EQUAL(withoutArgument.first, withTrue.first);
    BOOST_CHECK_EQUAL(withoutArgument.second, withTrue.second);
    BOOST_CHECK(withoutArgument.first != withFalse.first);
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
