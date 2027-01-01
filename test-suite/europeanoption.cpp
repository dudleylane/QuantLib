/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003, 2007 Ferdinando Ametrano
 Copyright (C) 2003, 2007 StatPro Italia srl
 Copyright (C) 2009 Klaus Spanderen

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
#include <ql/experimental/lattices/extendedbinomialtree.hpp>
#include <ql/experimental/variancegamma/fftvanillaengine.hpp>
#include <ql/instruments/europeanoption.hpp>
#include <ql/math/interpolations/bicubicsplineinterpolation.hpp>
#include <ql/math/interpolations/bilinearinterpolation.hpp>
#include <ql/math/randomnumbers/rngtraits.hpp>
#include <ql/methods/lattices/bsmlattice.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/vanilla/analyticdividendeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanvasicekengine.hpp>
#include <ql/pricingengines/vanilla/binomialengine.hpp>
#include <ql/pricingengines/vanilla/fdblackscholesvanillaengine.hpp>
#include <ql/pricingengines/vanilla/fdcirvanillaengine.hpp>
#include <ql/pricingengines/vanilla/fdhestonvanillaengine.hpp>
#include <ql/pricingengines/vanilla/integralengine.hpp>
#include <ql/pricingengines/vanilla/mceuropeanengine.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancecurve.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancesurface.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/termstructures/yield/forwardcurve.hpp>
#include <ql/termstructures/yield/zerocurve.hpp>
#include <ql/time/calendars/target.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/time/daycounters/business252.hpp>
#include <ql/utilities/dataformatters.hpp>
#include <algorithm>
#include <iomanip>
#include <map>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(EuropeanOptionTests)

#undef REPORT_FAILURE
#define REPORT_FAILURE(greekName, payoff, exercise, s, q, r, today, v, expected, calculated, error, tolerance)  \
    BOOST_ERROR(exerciseTypeToString(exercise)                                                                  \
                << " " << payoff->optionType() << " option with " << payoffTypeToString(payoff) << " payoff:\n" \
                << "    spot value:       " << s << "\n"                                                        \
                << "    strike:           " << payoff->strike() << "\n"                                         \
                << "    dividend yield:   " << io::rate(q) << "\n"                                              \
                << "    risk-free rate:   " << io::rate(r) << "\n"                                              \
                << "    reference date:   " << today << "\n"                                                    \
                << "    maturity:         " << exercise->lastDate() << "\n"                                     \
                << "    volatility:       " << io::volatility(v) << "\n\n"                                      \
                << "    expected " << greekName << ":   " << expected << "\n"                                   \
                << "    calculated " << greekName << ": " << calculated << "\n"                                 \
                << "    error:            " << error << "\n"                                                    \
                << "    tolerance:        " << tolerance);

// utilities

struct EuropeanOptionData
{
    Option::Type type;
    Real strike;
    Real s;       // spot
    Rate q;       // dividend
    Rate r;       // risk-free rate
    Time t;       // time to maturity
    Volatility v; // volatility
    Real result;  // expected result
    Real tol;     // tolerance
};

enum EngineType
{
    Analytic,
    JR,
    CRR,
    EQP,
    TGEO,
    TIAN,
    LR,
    JOSHI,
    FiniteDifferences,
    Integral,
    PseudoMonteCarlo,
    QuasiMonteCarlo,
    FFT
};

ext::shared_ptr<GeneralizedBlackScholesProcess> makeProcess(const ext::shared_ptr<Quote>& u,
                                                            const ext::shared_ptr<YieldTermStructure>& q,
                                                            const ext::shared_ptr<YieldTermStructure>& r,
                                                            const ext::shared_ptr<BlackVolTermStructure>& vol)
{
    return ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(u), Handle<YieldTermStructure>(q),
                                                       Handle<YieldTermStructure>(r),
                                                       Handle<BlackVolTermStructure>(vol));
}

ext::shared_ptr<VanillaOption> makeOption(const ext::shared_ptr<StrikedTypePayoff>& payoff,
                                          const ext::shared_ptr<Exercise>& exercise,
                                          const ext::shared_ptr<Quote>& u,
                                          const ext::shared_ptr<YieldTermStructure>& q,
                                          const ext::shared_ptr<YieldTermStructure>& r,
                                          const ext::shared_ptr<BlackVolTermStructure>& vol,
                                          EngineType engineType,
                                          Size binomialSteps,
                                          Size samples)
{

    ext::shared_ptr<GeneralizedBlackScholesProcess> stochProcess = makeProcess(u, q, r, vol);

    ext::shared_ptr<PricingEngine> engine;
    switch (engineType)
    {
        case Analytic:
            engine = ext::shared_ptr<PricingEngine>(new AnalyticEuropeanEngine(stochProcess));
            break;
        case JR:
            engine = ext::shared_ptr<PricingEngine>(new BinomialVanillaEngine<JarrowRudd>(stochProcess, binomialSteps));
            break;
        case CRR:
            engine = ext::shared_ptr<PricingEngine>(
                new BinomialVanillaEngine<CoxRossRubinstein>(stochProcess, binomialSteps));
            break;
        case EQP:
            engine = ext::shared_ptr<PricingEngine>(
                new BinomialVanillaEngine<AdditiveEQPBinomialTree>(stochProcess, binomialSteps));
            break;
        case TGEO:
            engine = ext::shared_ptr<PricingEngine>(new BinomialVanillaEngine<Trigeorgis>(stochProcess, binomialSteps));
            break;
        case TIAN:
            engine = ext::shared_ptr<PricingEngine>(new BinomialVanillaEngine<Tian>(stochProcess, binomialSteps));
            break;
        case LR:
            engine =
                ext::shared_ptr<PricingEngine>(new BinomialVanillaEngine<LeisenReimer>(stochProcess, binomialSteps));
            break;
        case JOSHI:
            engine = ext::shared_ptr<PricingEngine>(new BinomialVanillaEngine<Joshi4>(stochProcess, binomialSteps));
            break;
        case FiniteDifferences:
            engine =
                ext::shared_ptr<PricingEngine>(new FdBlackScholesVanillaEngine(stochProcess, binomialSteps, samples));
            break;
        case Integral:
            engine = ext::shared_ptr<PricingEngine>(new IntegralEngine(stochProcess));
            break;
        case PseudoMonteCarlo:
            engine = MakeMCEuropeanEngine<PseudoRandom>(stochProcess).withSteps(1).withSamples(samples).withSeed(42);
            break;
        case QuasiMonteCarlo:
            engine = MakeMCEuropeanEngine<LowDiscrepancy>(stochProcess).withSteps(1).withSamples(samples);
            break;
        case FFT:
            engine = ext::shared_ptr<PricingEngine>(new FFTVanillaEngine(stochProcess));
            break;
        default:
            QL_FAIL("unknown engine type");
    }

    ext::shared_ptr<VanillaOption> option(new EuropeanOption(payoff, exercise));
    option->setPricingEngine(engine);
    return option;
}

void testEngineConsistency(
    EngineType engine, Size binomialSteps, Size samples, std::map<std::string, Real> tolerance, bool testGreeks = false)
{

    std::map<std::string, Real> calculated, expected;

    // test options
    Option::Type types[] = {Option::Call, Option::Put};
    Real strikes[] = {75.0, 100.0, 125.0};
    Integer lengths[] = {1};

    // test data
    Real underlyings[] = {100.0};
    Rate qRates[] = {0.00, 0.05};
    Rate rRates[] = {0.01, 0.05, 0.15};
    Volatility vols[] = {0.11, 0.50, 1.20};

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);

    for (auto& type : types)
    {
        for (Real strike : strikes)
        {
            for (int length : lengths)
            {
                Date exDate = today + length * 360;
                ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));
                ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strike));
                // reference option
                ext::shared_ptr<VanillaOption> refOption =
                    makeOption(payoff, exercise, spot, qTS, rTS, volTS, Analytic, Null<Size>(), Null<Size>());
                // option to check
                ext::shared_ptr<VanillaOption> option =
                    makeOption(payoff, exercise, spot, qTS, rTS, volTS, engine, binomialSteps, samples);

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

                                expected.clear();
                                calculated.clear();

                                expected["value"] = refOption->NPV();
                                calculated["value"] = option->NPV();

                                if (testGreeks && option->NPV() > spot->value() * 1.0e-5)
                                {
                                    expected["delta"] = refOption->delta();
                                    expected["gamma"] = refOption->gamma();
                                    expected["theta"] = refOption->theta();
                                    calculated["delta"] = option->delta();
                                    calculated["gamma"] = option->gamma();
                                    calculated["theta"] = option->theta();
                                }
                                std::map<std::string, Real>::iterator it;
                                for (it = calculated.begin(); it != calculated.end(); ++it)
                                {
                                    std::string greek = it->first;
                                    Real expct = expected[greek], calcl = calculated[greek], tol = tolerance[greek];
                                    Real error = relativeError(expct, calcl, u);
                                    if (error > tol)
                                    {
                                        REPORT_FAILURE(greek, payoff, exercise, u, q, r, today, v, expct, calcl, error,
                                                       tol);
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


BOOST_AUTO_TEST_CASE(testValues)
{

    BOOST_TEST_MESSAGE("Testing European option values...");

    /* The data below are from
       "Option pricing formulas", E.G. Haug, McGraw-Hill 1998
    */
    EuropeanOptionData values[] = {// pag 2-8
                                   //        type, strike,   spot,    q,    r,    t,  vol,   value,    tol
                                   {Option::Call, 65.00, 60.00, 0.00, 0.08, 0.25, 0.30, 2.1334, 1.0e-4},
                                   {Option::Put, 95.00, 100.00, 0.05, 0.10, 0.50, 0.20, 2.4648, 1.0e-4},
                                   {Option::Put, 19.00, 19.00, 0.10, 0.10, 0.75, 0.28, 1.7011, 1.0e-4},
                                   {Option::Call, 19.00, 19.00, 0.10, 0.10, 0.75, 0.28, 1.7011, 1.0e-4},
                                   {Option::Call, 1.60, 1.56, 0.08, 0.06, 0.50, 0.12, 0.0291, 1.0e-4},
                                   {Option::Put, 70.00, 75.00, 0.05, 0.10, 0.50, 0.35, 4.0870, 1.0e-4},
                                   // pag 24
                                   {Option::Call, 100.00, 90.00, 0.10, 0.10, 0.10, 0.15, 0.0205, 1.0e-4},
                                   {Option::Call, 100.00, 100.00, 0.10, 0.10, 0.10, 0.15, 1.8734, 1.0e-4},
                                   {Option::Call, 100.00, 110.00, 0.10, 0.10, 0.10, 0.15, 9.9413, 1.0e-4},
                                   {Option::Call, 100.00, 90.00, 0.10, 0.10, 0.10, 0.25, 0.3150, 1.0e-4},
                                   {Option::Call, 100.00, 100.00, 0.10, 0.10, 0.10, 0.25, 3.1217, 1.0e-4},
                                   {Option::Call, 100.00, 110.00, 0.10, 0.10, 0.10, 0.25, 10.3556, 1.0e-4},
                                   {Option::Call, 100.00, 90.00, 0.10, 0.10, 0.10, 0.35, 0.9474, 1.0e-4},
                                   {Option::Call, 100.00, 100.00, 0.10, 0.10, 0.10, 0.35, 4.3693, 1.0e-4},
                                   {Option::Call, 100.00, 110.00, 0.10, 0.10, 0.10, 0.35, 11.1381, 1.0e-4},
                                   {Option::Call, 100.00, 90.00, 0.10, 0.10, 0.50, 0.15, 0.8069, 1.0e-4},
                                   {Option::Call, 100.00, 100.00, 0.10, 0.10, 0.50, 0.15, 4.0232, 1.0e-4},
                                   {Option::Call, 100.00, 110.00, 0.10, 0.10, 0.50, 0.15, 10.5769, 1.0e-4},
                                   {Option::Call, 100.00, 90.00, 0.10, 0.10, 0.50, 0.25, 2.7026, 1.0e-4},
                                   {Option::Call, 100.00, 100.00, 0.10, 0.10, 0.50, 0.25, 6.6997, 1.0e-4},
                                   {Option::Call, 100.00, 110.00, 0.10, 0.10, 0.50, 0.25, 12.7857, 1.0e-4},
                                   {Option::Call, 100.00, 90.00, 0.10, 0.10, 0.50, 0.35, 4.9329, 1.0e-4},
                                   {Option::Call, 100.00, 100.00, 0.10, 0.10, 0.50, 0.35, 9.3679, 1.0e-4},
                                   {Option::Call, 100.00, 110.00, 0.10, 0.10, 0.50, 0.35, 15.3086, 1.0e-4},
                                   {Option::Put, 100.00, 90.00, 0.10, 0.10, 0.10, 0.15, 9.9210, 1.0e-4},
                                   {Option::Put, 100.00, 100.00, 0.10, 0.10, 0.10, 0.15, 1.8734, 1.0e-4},
                                   {Option::Put, 100.00, 110.00, 0.10, 0.10, 0.10, 0.15, 0.0408, 1.0e-4},
                                   {Option::Put, 100.00, 90.00, 0.10, 0.10, 0.10, 0.25, 10.2155, 1.0e-4},
                                   {Option::Put, 100.00, 100.00, 0.10, 0.10, 0.10, 0.25, 3.1217, 1.0e-4},
                                   {Option::Put, 100.00, 110.00, 0.10, 0.10, 0.10, 0.25, 0.4551, 1.0e-4},
                                   {Option::Put, 100.00, 90.00, 0.10, 0.10, 0.10, 0.35, 10.8479, 1.0e-4},
                                   {Option::Put, 100.00, 100.00, 0.10, 0.10, 0.10, 0.35, 4.3693, 1.0e-4},
                                   {Option::Put, 100.00, 110.00, 0.10, 0.10, 0.10, 0.35, 1.2376, 1.0e-4},
                                   {Option::Put, 100.00, 90.00, 0.10, 0.10, 0.50, 0.15, 10.3192, 1.0e-4},
                                   {Option::Put, 100.00, 100.00, 0.10, 0.10, 0.50, 0.15, 4.0232, 1.0e-4},
                                   {Option::Put, 100.00, 110.00, 0.10, 0.10, 0.50, 0.15, 1.0646, 1.0e-4},
                                   {Option::Put, 100.00, 90.00, 0.10, 0.10, 0.50, 0.25, 12.2149, 1.0e-4},
                                   {Option::Put, 100.00, 100.00, 0.10, 0.10, 0.50, 0.25, 6.6997, 1.0e-4},
                                   {Option::Put, 100.00, 110.00, 0.10, 0.10, 0.50, 0.25, 3.2734, 1.0e-4},
                                   {Option::Put, 100.00, 90.00, 0.10, 0.10, 0.50, 0.35, 14.4452, 1.0e-4},
                                   {Option::Put, 100.00, 100.00, 0.10, 0.10, 0.50, 0.35, 9.3679, 1.0e-4},
                                   {Option::Put, 100.00, 110.00, 0.10, 0.10, 0.50, 0.35, 5.7963, 1.0e-4},
                                   // pag 27
                                   {Option::Call, 40.00, 42.00, 0.08, 0.04, 0.75, 0.35, 5.0975, 1.0e-4}};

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

        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(value.type, value.strike));
        Date exDate = today + timeToDays(value.t);
        ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));

        spot->setValue(value.s);
        qRate->setValue(value.q);
        rRate->setValue(value.r);
        vol->setValue(value.v);

        ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
            new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));
        ext::shared_ptr<PricingEngine> engine(new AnalyticEuropeanEngine(stochProcess));

        EuropeanOption option(payoff, exercise);
        option.setPricingEngine(engine);

        Real calculated = option.NPV();
        Real error = std::fabs(calculated - value.result);
        Real tolerance = value.tol;
        if (error > tolerance)
        {
            REPORT_FAILURE("value", payoff, exercise, value.s, value.q, value.r, today, value.v, value.result,
                           calculated, error, tolerance);
        }

        engine = ext::shared_ptr<PricingEngine>(new FdBlackScholesVanillaEngine(stochProcess, 200, 400));
        option.setPricingEngine(engine);

        calculated = option.NPV();
        error = std::fabs(calculated - value.result);
        tolerance = 1.0e-3;
        if (error > tolerance)
        {
            REPORT_FAILURE("value", payoff, exercise, value.s, value.q, value.r, today, value.v, value.result,
                           calculated, error, tolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testGreekValues)
{

    BOOST_TEST_MESSAGE("Testing European option greek values...");

    /* The data below are from
       "Option pricing formulas", E.G. Haug, McGraw-Hill 1998
       pag 11-16
    */
    EuropeanOptionData values[] = {//        type, strike,   spot,    q,    r,        t,  vol,  value
                                   // delta
                                   {Option::Call, 100.00, 105.00, 0.10, 0.10, 0.500000, 0.36, 0.5946, 0},
                                   {Option::Put, 100.00, 105.00, 0.10, 0.10, 0.500000, 0.36, -0.3566, 0},
                                   // elasticity
                                   {Option::Put, 100.00, 105.00, 0.10, 0.10, 0.500000, 0.36, -4.8775, 0},
                                   // gamma
                                   {Option::Call, 60.00, 55.00, 0.00, 0.10, 0.750000, 0.30, 0.0278, 0},
                                   {Option::Put, 60.00, 55.00, 0.00, 0.10, 0.750000, 0.30, 0.0278, 0},
                                   // vega
                                   {Option::Call, 60.00, 55.00, 0.00, 0.10, 0.750000, 0.30, 18.9358, 0},
                                   {Option::Put, 60.00, 55.00, 0.00, 0.10, 0.750000, 0.30, 18.9358, 0},
                                   // theta
                                   {Option::Put, 405.00, 430.00, 0.05, 0.07, 1.0 / 12.0, 0.20, -31.1924, 0},
                                   // theta per day
                                   {Option::Put, 405.00, 430.00, 0.05, 0.07, 1.0 / 12.0, 0.20, -0.0855, 0},
                                   // rho
                                   {Option::Call, 75.00, 72.00, 0.00, 0.09, 1.000000, 0.19, 38.7325, 0},
                                   // dividendRho
                                   {Option::Put, 490.00, 500.00, 0.05, 0.08, 0.250000, 0.15, 42.2254, 0}};

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);
    ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
        new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));
    ext::shared_ptr<PricingEngine> engine(new AnalyticEuropeanEngine(stochProcess));

    ext::shared_ptr<StrikedTypePayoff> payoff;
    Date exDate;
    ext::shared_ptr<Exercise> exercise;
    ext::shared_ptr<VanillaOption> option;
    Real calculated;

    Integer i = -1;

    i++;
    payoff = ext::shared_ptr<StrikedTypePayoff>(new PlainVanillaPayoff(values[i].type, values[i].strike));
    exDate = today + timeToDays(values[i].t);
    exercise = ext::shared_ptr<Exercise>(new EuropeanExercise(exDate));
    spot->setValue(values[i].s);
    qRate->setValue(values[i].q);
    rRate->setValue(values[i].r);
    vol->setValue(values[i].v);
    option = ext::shared_ptr<VanillaOption>(new EuropeanOption(payoff, exercise));
    option->setPricingEngine(engine);
    calculated = option->delta();
    Real error = std::fabs(calculated - values[i].result);
    Real tolerance = 1e-4;
    if (error > tolerance)
        REPORT_FAILURE("delta", payoff, exercise, values[i].s, values[i].q, values[i].r, today, values[i].v,
                       values[i].result, calculated, error, tolerance);

    i++;
    payoff = ext::shared_ptr<StrikedTypePayoff>(new PlainVanillaPayoff(values[i].type, values[i].strike));
    exDate = today + timeToDays(values[i].t);
    exercise = ext::shared_ptr<Exercise>(new EuropeanExercise(exDate));
    spot->setValue(values[i].s);
    qRate->setValue(values[i].q);
    rRate->setValue(values[i].r);
    vol->setValue(values[i].v);
    option = ext::shared_ptr<VanillaOption>(new EuropeanOption(payoff, exercise));
    option->setPricingEngine(engine);
    calculated = option->delta();
    error = std::fabs(calculated - values[i].result);
    if (error > tolerance)
        REPORT_FAILURE("delta", payoff, exercise, values[i].s, values[i].q, values[i].r, today, values[i].v,
                       values[i].result, calculated, error, tolerance);

    i++;
    payoff = ext::shared_ptr<StrikedTypePayoff>(new PlainVanillaPayoff(values[i].type, values[i].strike));
    exDate = today + timeToDays(values[i].t);
    exercise = ext::shared_ptr<Exercise>(new EuropeanExercise(exDate));
    spot->setValue(values[i].s);
    qRate->setValue(values[i].q);
    rRate->setValue(values[i].r);
    vol->setValue(values[i].v);
    option = ext::shared_ptr<VanillaOption>(new EuropeanOption(payoff, exercise));
    option->setPricingEngine(engine);
    calculated = option->elasticity();
    error = std::fabs(calculated - values[i].result);
    if (error > tolerance)
        REPORT_FAILURE("elasticity", payoff, exercise, values[i].s, values[i].q, values[i].r, today, values[i].v,
                       values[i].result, calculated, error, tolerance);


    i++;
    payoff = ext::shared_ptr<StrikedTypePayoff>(new PlainVanillaPayoff(values[i].type, values[i].strike));
    exDate = today + timeToDays(values[i].t);
    exercise = ext::shared_ptr<Exercise>(new EuropeanExercise(exDate));
    spot->setValue(values[i].s);
    qRate->setValue(values[i].q);
    rRate->setValue(values[i].r);
    vol->setValue(values[i].v);
    option = ext::shared_ptr<VanillaOption>(new EuropeanOption(payoff, exercise));
    option->setPricingEngine(engine);
    calculated = option->gamma();
    error = std::fabs(calculated - values[i].result);
    if (error > tolerance)
        REPORT_FAILURE("gamma", payoff, exercise, values[i].s, values[i].q, values[i].r, today, values[i].v,
                       values[i].result, calculated, error, tolerance);

    i++;
    payoff = ext::shared_ptr<StrikedTypePayoff>(new PlainVanillaPayoff(values[i].type, values[i].strike));
    exDate = today + timeToDays(values[i].t);
    exercise = ext::shared_ptr<Exercise>(new EuropeanExercise(exDate));
    spot->setValue(values[i].s);
    qRate->setValue(values[i].q);
    rRate->setValue(values[i].r);
    vol->setValue(values[i].v);
    option = ext::shared_ptr<VanillaOption>(new EuropeanOption(payoff, exercise));
    option->setPricingEngine(engine);
    calculated = option->gamma();
    error = std::fabs(calculated - values[i].result);
    if (error > tolerance)
        REPORT_FAILURE("gamma", payoff, exercise, values[i].s, values[i].q, values[i].r, today, values[i].v,
                       values[i].result, calculated, error, tolerance);


    i++;
    payoff = ext::shared_ptr<StrikedTypePayoff>(new PlainVanillaPayoff(values[i].type, values[i].strike));
    exDate = today + timeToDays(values[i].t);
    exercise = ext::shared_ptr<Exercise>(new EuropeanExercise(exDate));
    spot->setValue(values[i].s);
    qRate->setValue(values[i].q);
    rRate->setValue(values[i].r);
    vol->setValue(values[i].v);
    option = ext::shared_ptr<VanillaOption>(new EuropeanOption(payoff, exercise));
    option->setPricingEngine(engine);
    calculated = option->vega();
    error = std::fabs(calculated - values[i].result);
    if (error > tolerance)
        REPORT_FAILURE("vega", payoff, exercise, values[i].s, values[i].q, values[i].r, today, values[i].v,
                       values[i].result, calculated, error, tolerance);


    i++;
    payoff = ext::shared_ptr<StrikedTypePayoff>(new PlainVanillaPayoff(values[i].type, values[i].strike));
    exDate = today + timeToDays(values[i].t);
    exercise = ext::shared_ptr<Exercise>(new EuropeanExercise(exDate));
    spot->setValue(values[i].s);
    qRate->setValue(values[i].q);
    rRate->setValue(values[i].r);
    vol->setValue(values[i].v);
    option = ext::shared_ptr<VanillaOption>(new EuropeanOption(payoff, exercise));
    option->setPricingEngine(engine);
    calculated = option->vega();
    error = std::fabs(calculated - values[i].result);
    if (error > tolerance)
        REPORT_FAILURE("vega", payoff, exercise, values[i].s, values[i].q, values[i].r, today, values[i].v,
                       values[i].result, calculated, error, tolerance);


    i++;
    payoff = ext::shared_ptr<StrikedTypePayoff>(new PlainVanillaPayoff(values[i].type, values[i].strike));
    exDate = today + timeToDays(values[i].t);
    exercise = ext::shared_ptr<Exercise>(new EuropeanExercise(exDate));
    spot->setValue(values[i].s);
    qRate->setValue(values[i].q);
    rRate->setValue(values[i].r);
    vol->setValue(values[i].v);
    option = ext::shared_ptr<VanillaOption>(new EuropeanOption(payoff, exercise));
    option->setPricingEngine(engine);
    calculated = option->theta();
    error = std::fabs(calculated - values[i].result);
    if (error > tolerance)
        REPORT_FAILURE("theta", payoff, exercise, values[i].s, values[i].q, values[i].r, today, values[i].v,
                       values[i].result, calculated, error, tolerance);


    i++;
    payoff = ext::shared_ptr<StrikedTypePayoff>(new PlainVanillaPayoff(values[i].type, values[i].strike));
    exDate = today + timeToDays(values[i].t);
    exercise = ext::shared_ptr<Exercise>(new EuropeanExercise(exDate));
    spot->setValue(values[i].s);
    qRate->setValue(values[i].q);
    rRate->setValue(values[i].r);
    vol->setValue(values[i].v);
    option = ext::shared_ptr<VanillaOption>(new EuropeanOption(payoff, exercise));
    option->setPricingEngine(engine);
    calculated = option->thetaPerDay();
    error = std::fabs(calculated - values[i].result);
    if (error > tolerance)
        REPORT_FAILURE("thetaPerDay", payoff, exercise, values[i].s, values[i].q, values[i].r, today, values[i].v,
                       values[i].result, calculated, error, tolerance);


    i++;
    payoff = ext::shared_ptr<StrikedTypePayoff>(new PlainVanillaPayoff(values[i].type, values[i].strike));
    exDate = today + timeToDays(values[i].t);
    exercise = ext::shared_ptr<Exercise>(new EuropeanExercise(exDate));
    spot->setValue(values[i].s);
    qRate->setValue(values[i].q);
    rRate->setValue(values[i].r);
    vol->setValue(values[i].v);
    option = ext::shared_ptr<VanillaOption>(new EuropeanOption(payoff, exercise));
    option->setPricingEngine(engine);
    calculated = option->rho();
    error = std::fabs(calculated - values[i].result);
    if (error > tolerance)
        REPORT_FAILURE("rho", payoff, exercise, values[i].s, values[i].q, values[i].r, today, values[i].v,
                       values[i].result, calculated, error, tolerance);


    i++;
    payoff = ext::shared_ptr<StrikedTypePayoff>(new PlainVanillaPayoff(values[i].type, values[i].strike));
    exDate = today + timeToDays(values[i].t);
    exercise = ext::shared_ptr<Exercise>(new EuropeanExercise(exDate));
    spot->setValue(values[i].s);
    qRate->setValue(values[i].q);
    rRate->setValue(values[i].r);
    vol->setValue(values[i].v);
    option = ext::shared_ptr<VanillaOption>(new EuropeanOption(payoff, exercise));
    option->setPricingEngine(engine);
    calculated = option->dividendRho();
    error = std::fabs(calculated - values[i].result);
    if (error > tolerance)
        REPORT_FAILURE("dividendRho", payoff, exercise, values[i].s, values[i].q, values[i].r, today, values[i].v,
                       values[i].result, calculated, error, tolerance);
}

BOOST_AUTO_TEST_CASE(testGreeks)
{

    BOOST_TEST_MESSAGE("Testing analytic European option greeks...");

    std::map<std::string, Real> calculated, expected, tolerance;
    tolerance["delta"] = 1.0e-5;
    tolerance["gamma"] = 1.0e-5;
    tolerance["theta"] = 1.0e-5;
    tolerance["rho"] = 1.0e-5;
    tolerance["divRho"] = 1.0e-5;
    tolerance["vega"] = 1.0e-5;

    Option::Type types[] = {Option::Call, Option::Put};
    Real strikes[] = {50.0, 99.5, 100.0, 100.5, 150.0};
    Real underlyings[] = {100.0};
    Rate qRates[] = {0.04, 0.05, 0.06};
    Rate rRates[] = {0.01, 0.05, 0.15};
    Time residualTimes[] = {1.0, 2.0};
    Volatility vols[] = {0.11, 0.50, 1.20};

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();
    Settings::instance().evaluationDate() = today;

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    Handle<YieldTermStructure> qTS(flatRate(qRate, dc));
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    Handle<YieldTermStructure> rTS(flatRate(rRate, dc));
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));
    Handle<BlackVolTermStructure> volTS(flatVol(vol, dc));

    ext::shared_ptr<StrikedTypePayoff> payoff;

    for (auto& type : types)
    {
        for (Real strike : strikes)
        {
            for (Real residualTime : residualTimes)
            {
                Date exDate = today + timeToDays(residualTime);
                ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));
                for (Size kk = 0; kk < 4; kk++)
                {
                    // option to check
                    if (kk == 0)
                    {
                        payoff = ext::shared_ptr<StrikedTypePayoff>(new PlainVanillaPayoff(type, strike));
                    }
                    else if (kk == 1)
                    {
                        payoff = ext::shared_ptr<StrikedTypePayoff>(new CashOrNothingPayoff(type, strike, 100.0));
                    }
                    else if (kk == 2)
                    {
                        payoff = ext::shared_ptr<StrikedTypePayoff>(new AssetOrNothingPayoff(type, strike));
                    }
                    else if (kk == 3)
                    {
                        payoff = ext::shared_ptr<StrikedTypePayoff>(new GapPayoff(type, strike, 100.0));
                    }

                    ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
                        new BlackScholesMertonProcess(Handle<Quote>(spot), qTS, rTS, volTS));
                    ext::shared_ptr<PricingEngine> engine(new AnalyticEuropeanEngine(stochProcess));
                    EuropeanOption option(payoff, exercise);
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
                                            Real expct = expected[greek], calcl = calculated[greek],
                                                 tol = tolerance[greek];
                                            Real error = relativeError(expct, calcl, u);
                                            if (error > tol)
                                            {
                                                REPORT_FAILURE(greek, payoff, exercise, u, q, r, today, v, expct, calcl,
                                                               error, tol);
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
}

BOOST_AUTO_TEST_CASE(testImpliedVol)
{

    BOOST_TEST_MESSAGE("Testing European option implied volatility...");

    Size maxEvaluations = 100;
    Real tolerance = 1.0e-6;

    // test options
    Option::Type types[] = {Option::Call, Option::Put};
    Real strikes[] = {90.0, 99.5, 100.0, 100.5, 110.0};
    Integer lengths[] = {36, 180, 360, 1080};

    // test data
    Real underlyings[] = {90.0, 95.0, 99.9, 100.0, 100.1, 105.0, 110.0};
    Rate qRates[] = {0.01, 0.05, 0.10};
    Rate rRates[] = {0.01, 0.05, 0.10};
    Volatility vols[] = {0.01, 0.20, 0.30, 0.70, 0.90};

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);

    for (auto& type : types)
    {
        for (Real& strike : strikes)
        {
            for (int length : lengths)
            {
                // option to check
                Date exDate = today + length;
                ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));
                ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strike));
                ext::shared_ptr<VanillaOption> option =
                    makeOption(payoff, exercise, spot, qTS, rTS, volTS, Analytic, Null<Size>(), Null<Size>());

                ext::shared_ptr<GeneralizedBlackScholesProcess> process = makeProcess(spot, qTS, rTS, volTS);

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

                                Real value = option->NPV();
                                Volatility implVol = 0.0; // just to remove a warning...
                                if (value != 0.0)
                                {
                                    // shift guess somehow
                                    vol->setValue(v * 0.5);
                                    if (std::fabs(value - option->NPV()) <= 1.0e-12)
                                    {
                                        // flat price vs vol --- pointless (and
                                        // numerically unstable) to solve
                                        continue;
                                    }
                                    try
                                    {
                                        implVol = option->impliedVolatility(value, process, tolerance, maxEvaluations);
                                    }
                                    catch (std::exception& e)
                                    {
                                        BOOST_ERROR("\nimplied vol calculation failed:"
                                                    << "\n   option:         " << type
                                                    << "\n   strike:         " << strike << "\n   spot value:     " << u
                                                    << "\n   dividend yield: " << io::rate(q) << "\n   risk-free rate: "
                                                    << io::rate(r) << "\n   today:          " << today
                                                    << "\n   maturity:       " << exDate << "\n   volatility:     "
                                                    << io::volatility(v) << "\n   option value:   " << value << "\n"
                                                    << e.what());
                                    }
                                    if (std::fabs(implVol - v) > tolerance)
                                    {
                                        // the difference might not matter
                                        vol->setValue(implVol);
                                        Real value2 = option->NPV();
                                        Real error = relativeError(value, value2, u);
                                        if (error > tolerance)
                                        {
                                            BOOST_ERROR(type << " option :\n"
                                                             << "    spot value:          " << u << "\n"
                                                             << "    strike:              " << strike << "\n"
                                                             << "    dividend yield:      " << io::rate(q) << "\n"
                                                             << "    risk-free rate:      " << io::rate(r) << "\n"
                                                             << "    maturity:            " << exDate << "\n\n"
                                                             << "    original volatility: " << io::volatility(v) << "\n"
                                                             << "    price:               " << value << "\n"
                                                             << "    implied volatility:  " << io::volatility(implVol)
                                                             << "\n"
                                                             << "    corresponding price: " << value2 << "\n"
                                                             << "    error:               " << error);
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

BOOST_AUTO_TEST_CASE(testImpliedVolWithDividends)
{

    BOOST_TEST_MESSAGE("Testing European option implied volatility with dividends...");

    Size maxEvaluations = 100;
    Real tolerance = 1.0e-6;

    // test options
    Option::Type types[] = {Option::Call, Option::Put};
    Real strikes[] = {90.0, 99.5, 100.0, 100.5, 110.0};
    Integer lengths[] = {36, 180, 360, 1080};

    // test data
    Real underlyings[] = {90.0, 95.0, 99.9, 100.0, 100.1, 105.0, 110.0};
    Rate qRates[] = {0.01, 0.05, 0.10};
    Rate rRates[] = {0.01, 0.05, 0.10};
    Volatility vols[] = {0.01, 0.20, 0.30, 0.70, 0.90};

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);

    for (auto& type : types)
    {
        for (Real& strike : strikes)
        {
            for (int length : lengths)
            {
                // option to check
                Date exDate = today + length;
                ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));
                ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strike));
                auto process = makeProcess(spot, qTS, rTS, volTS);
                auto dividends = DividendVector({today + length / 2}, {1.0});
                auto option = makeOption(payoff, exercise, spot, qTS, rTS, volTS, Analytic, Null<Size>(), Null<Size>());
                auto divEngine = ext::make_shared<AnalyticDividendEuropeanEngine>(process, dividends);
                option->setPricingEngine(divEngine);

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

                                Real value = option->NPV();
                                Volatility implVol = 0.0; // just to remove a warning...
                                if (value != 0.0)
                                {
                                    // shift guess somehow
                                    vol->setValue(v * 0.5);
                                    if (std::fabs(value - option->NPV()) <= 1.0e-12)
                                    {
                                        // flat price vs vol --- pointless (and
                                        // numerically unstable) to solve
                                        continue;
                                    }
                                    try
                                    {
                                        implVol = option->impliedVolatility(value, process, dividends, tolerance,
                                                                            maxEvaluations);
                                    }
                                    catch (std::exception& e)
                                    {
                                        BOOST_ERROR("\nimplied vol calculation failed:"
                                                    << "\n   option:         " << type
                                                    << "\n   strike:         " << strike << "\n   spot value:     " << u
                                                    << "\n   dividend yield: " << io::rate(q) << "\n   risk-free rate: "
                                                    << io::rate(r) << "\n   today:          " << today
                                                    << "\n   maturity:       " << exDate << "\n   volatility:     "
                                                    << io::volatility(v) << "\n   option value:   " << value << "\n"
                                                    << e.what());
                                    }
                                    if (std::fabs(implVol - v) > tolerance)
                                    {
                                        // the difference might not matter
                                        vol->setValue(implVol);
                                        Real value2 = option->NPV();
                                        Real error = relativeError(value, value2, u);
                                        if (error > tolerance)
                                        {
                                            BOOST_ERROR(type << " option :\n"
                                                             << "    spot value:          " << u << "\n"
                                                             << "    strike:              " << strike << "\n"
                                                             << "    dividend yield:      " << io::rate(q) << "\n"
                                                             << "    risk-free rate:      " << io::rate(r) << "\n"
                                                             << "    maturity:            " << exDate << "\n\n"
                                                             << "    original volatility: " << io::volatility(v) << "\n"
                                                             << "    price:               " << value << "\n"
                                                             << "    implied volatility:  " << io::volatility(implVol)
                                                             << "\n"
                                                             << "    corresponding price: " << value2 << "\n"
                                                             << "    error:               " << error);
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

BOOST_AUTO_TEST_CASE(testImpliedVolContainment)
{

    BOOST_TEST_MESSAGE("Testing self-containment of "
                       "implied volatility calculation...");

    Size maxEvaluations = 100;
    Real tolerance = 1.0e-6;

    // test options

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(100.0));
    Handle<Quote> underlying(spot);
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.05));
    Handle<YieldTermStructure> qTS(flatRate(today, qRate, dc));
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.03));
    Handle<YieldTermStructure> rTS(flatRate(today, rRate, dc));
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.20));
    Handle<BlackVolTermStructure> volTS(flatVol(today, vol, dc));

    Date exerciseDate = today + 1 * Years;
    ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exerciseDate));
    ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(Option::Call, 100.0));

    ext::shared_ptr<BlackScholesMertonProcess> process(new BlackScholesMertonProcess(underlying, qTS, rTS, volTS));
    ext::shared_ptr<PricingEngine> engine(new AnalyticEuropeanEngine(process));
    // link to the same stochastic process, which shouldn't be changed
    // by calling methods of either option

    ext::shared_ptr<VanillaOption> option1(new EuropeanOption(payoff, exercise));
    option1->setPricingEngine(engine);
    ext::shared_ptr<VanillaOption> option2(new EuropeanOption(payoff, exercise));
    option2->setPricingEngine(engine);

    // test

    Real refValue = option2->NPV();

    Flag f;
    f.registerWith(option2);

    option1->impliedVolatility(refValue * 1.5, process, tolerance, maxEvaluations);

    if (f.isUp())
        BOOST_ERROR("implied volatility calculation triggered a change "
                    "in another instrument");

    option2->recalculate();
    if (std::fabs(option2->NPV() - refValue) >= 1.0e-8)
        BOOST_ERROR("implied volatility calculation changed the value " << "of another instrument: \n"
                                                                        << std::setprecision(8)
                                                                        << "previous value: " << refValue << "\n"
                                                                        << "current value:  " << option2->NPV());

    vol->setValue(vol->value() * 1.5);

    if (!f.isUp())
        BOOST_ERROR("volatility change not notified");

    if (std::fabs(option2->NPV() - refValue) <= 1.0e-8)
        BOOST_ERROR("volatility change did not cause the value to change");
}

BOOST_AUTO_TEST_CASE(testJRBinomialEngines)
{

    BOOST_TEST_MESSAGE("Testing JR binomial European engines "
                       "against analytic results...");

    EngineType engine = JR;
    Size steps = 251;
    Size samples = Null<Size>();
    std::map<std::string, Real> relativeTol;
    relativeTol["value"] = 0.002;
    relativeTol["delta"] = 1.0e-3;
    relativeTol["gamma"] = 1.0e-4;
    relativeTol["theta"] = 0.03;
    testEngineConsistency(engine, steps, samples, relativeTol, true);
}

BOOST_AUTO_TEST_CASE(testCRRBinomialEngines)
{

    BOOST_TEST_MESSAGE("Testing CRR binomial European engines "
                       "against analytic results...");

    EngineType engine = CRR;
    Size steps = 501;
    Size samples = Null<Size>();
    std::map<std::string, Real> relativeTol;
    relativeTol["value"] = 0.02;
    relativeTol["delta"] = 1.0e-3;
    relativeTol["gamma"] = 1.0e-4;
    relativeTol["theta"] = 0.03;
    testEngineConsistency(engine, steps, samples, relativeTol, true);
}

BOOST_AUTO_TEST_CASE(testEQPBinomialEngines)
{

    BOOST_TEST_MESSAGE("Testing EQP binomial European engines "
                       "against analytic results...");

    EngineType engine = EQP;
    Size steps = 501;
    Size samples = Null<Size>();
    std::map<std::string, Real> relativeTol;
    relativeTol["value"] = 0.02;
    relativeTol["delta"] = 1.0e-3;
    relativeTol["gamma"] = 1.0e-4;
    relativeTol["theta"] = 0.03;
    testEngineConsistency(engine, steps, samples, relativeTol, true);
}

BOOST_AUTO_TEST_CASE(testTGEOBinomialEngines)
{

    BOOST_TEST_MESSAGE("Testing TGEO binomial European engines "
                       "against analytic results...");

    EngineType engine = TGEO;
    Size steps = 251;
    Size samples = Null<Size>();
    std::map<std::string, Real> relativeTol;
    relativeTol["value"] = 0.002;
    relativeTol["delta"] = 1.0e-3;
    relativeTol["gamma"] = 1.0e-4;
    relativeTol["theta"] = 0.03;
    testEngineConsistency(engine, steps, samples, relativeTol, true);
}

BOOST_AUTO_TEST_CASE(testTIANBinomialEngines)
{

    BOOST_TEST_MESSAGE("Testing TIAN binomial European engines "
                       "against analytic results...");

    EngineType engine = TIAN;
    Size steps = 251;
    Size samples = Null<Size>();
    std::map<std::string, Real> relativeTol;
    relativeTol["value"] = 0.002;
    relativeTol["delta"] = 1.0e-3;
    relativeTol["gamma"] = 1.0e-4;
    relativeTol["theta"] = 0.03;
    testEngineConsistency(engine, steps, samples, relativeTol, true);
}

BOOST_AUTO_TEST_CASE(testLRBinomialEngines)
{

    BOOST_TEST_MESSAGE("Testing LR binomial European engines "
                       "against analytic results...");

    EngineType engine = LR;
    Size steps = 251;
    Size samples = Null<Size>();
    std::map<std::string, Real> relativeTol;
    relativeTol["value"] = 1.0e-6;
    relativeTol["delta"] = 1.0e-3;
    relativeTol["gamma"] = 1.0e-4;
    relativeTol["theta"] = 0.03;
    testEngineConsistency(engine, steps, samples, relativeTol, true);
}

BOOST_AUTO_TEST_CASE(testJOSHIBinomialEngines)
{

    BOOST_TEST_MESSAGE("Testing Joshi binomial European engines "
                       "against analytic results...");

    EngineType engine = JOSHI;
    Size steps = 251;
    Size samples = Null<Size>();
    std::map<std::string, Real> relativeTol;
    relativeTol["value"] = 1.0e-7;
    relativeTol["delta"] = 1.0e-3;
    relativeTol["gamma"] = 1.0e-4;
    relativeTol["theta"] = 0.03;
    testEngineConsistency(engine, steps, samples, relativeTol, true);
}

BOOST_AUTO_TEST_CASE(testFdEngines)
{

    BOOST_TEST_MESSAGE("Testing finite-difference European engines "
                       "against analytic results...");

    EngineType engine = FiniteDifferences;
    Size timeSteps = 500;
    Size gridPoints = 500;
    std::map<std::string, Real> relativeTol;
    relativeTol["value"] = 1.0e-4;
    relativeTol["delta"] = 1.0e-6;
    relativeTol["gamma"] = 1.0e-6;
    relativeTol["theta"] = 1.0e-3;
    testEngineConsistency(engine, timeSteps, gridPoints, relativeTol, true);
}

BOOST_AUTO_TEST_CASE(testIntegralEngines)
{

    BOOST_TEST_MESSAGE("Testing integral engines against analytic results...");

    EngineType engine = Integral;
    Size timeSteps = 300;
    Size gridPoints = 300;
    std::map<std::string, Real> relativeTol;
    relativeTol["value"] = 0.0001;
    testEngineConsistency(engine, timeSteps, gridPoints, relativeTol);
}

BOOST_AUTO_TEST_CASE(testIntegralEngineAtVerySmallVariances)
{
    BOOST_TEST_MESSAGE("Testing the integral engine at very small variances...");

    // The payoff counts its calls and throws past the 5001 the engine's SegmentIntegral(5000) makes, so a price that
    // reads more ends on that error. At r = 5 %, with no dividend and a year to the expiry, the logarithm of the price
    // over the spot has a mean of about 0.05, where a spacing of the doubles is 2^-57. Taken over drift +- 10 standard
    // deviations in that logarithm, the rule's interval was empty below about 2 QL_EPSILON of the drift, and the price
    // 0; up to about 78 the nodes stopped moving and the loop never ended; above, the nodes drifted, 0.6 % off at
    // 1e-13. Taken over the standardized variable, each is the value without volatility, S - K D, where the strike lies
    // some 5e11 standard deviations from the forward. Without variance the engine takes the payoff at the forward
    // alone.
    class CountingCall : public PlainVanillaPayoff
    {
      public:
        CountingCall(Real strike, Size& calls) : PlainVanillaPayoff(Option::Call, strike), calls_(calls) {}
        Real operator()(Real price) const override
        {
            QL_REQUIRE(++calls_ <= 5001, "more than 5001 calls");
            return PlainVanillaPayoff::operator()(price);
        }

      private:
        Size& calls_;
    };

    const Date today(15, January, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const auto vol = ext::make_shared<SimpleQuote>(0.0);
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
    Size calls = 0;
    VanillaOption option(ext::make_shared<CountingCall>(100.0, calls), ext::make_shared<EuropeanExercise>(today + 365));
    option.setPricingEngine(ext::make_shared<IntegralEngine>(process));
    const Real expected = 100.0 - 100.0 * std::exp(-0.05);

    for (Real volatility : {0.0, 1e-18, 1e-16, 1e-13})
    {
        vol->setValue(volatility);
        calls = 0;
        Real value = Null<Real>();
        BOOST_CHECK_NO_THROW(value = option.NPV());
        BOOST_CHECK_EQUAL(calls, Size(volatility == 0.0 ? 1 : 5001));
        BOOST_CHECK_SMALL(value / expected - 1.0, 1e-12);
    }
}

BOOST_AUTO_TEST_CASE(testMcEngines)
{

    BOOST_TEST_MESSAGE("Testing Monte Carlo European engines "
                       "against analytic results...");

    EngineType engine = PseudoMonteCarlo;
    Size steps = Null<Size>();
    Size samples = 40000;
    std::map<std::string, Real> relativeTol;
    relativeTol["value"] = 0.01;
    testEngineConsistency(engine, steps, samples, relativeTol);
}

BOOST_AUTO_TEST_CASE(testQmcEngines)
{

    BOOST_TEST_MESSAGE("Testing Quasi Monte Carlo European engines "
                       "against analytic results...");

    EngineType engine = QuasiMonteCarlo;
    Size steps = Null<Size>();
    Size samples = 4095; // 2^12-1
    std::map<std::string, Real> relativeTol;
    relativeTol["value"] = 0.01;
    testEngineConsistency(engine, steps, samples, relativeTol);
}

BOOST_AUTO_TEST_CASE(testLocalVolatility)
{
    BOOST_TEST_MESSAGE("Testing finite-differences with local volatility...");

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
    const ext::shared_ptr<YieldTermStructure> rTS(new ZeroCurve(dates, rates, dayCounter));
    const ext::shared_ptr<YieldTermStructure> qTS(flatRate(settlementDate, 0.0, dayCounter));

    const ext::shared_ptr<Quote> s0(new SimpleQuote(4500.00));

    const std::vector<Real> strikes = {100,  500,  2000, 3400, 3600, 3800, 4000, 4200,  4400,  4500,
                                       4600, 4800, 5000, 5200, 5400, 5600, 7500, 10000, 20000, 30000};

    Volatility v[] = {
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

    const ext::shared_ptr<BlackVarianceSurface> volTS(
        new BlackVarianceSurface(settlementDate, calendar, std::vector<Date>(dates.begin() + 1, dates.end()), strikes,
                                 blackVolMatrix, dayCounter));
    volTS->setInterpolation<Bicubic>();
    const ext::shared_ptr<GeneralizedBlackScholesProcess> process = makeProcess(s0, qTS, rTS, volTS);

    const std::pair<FdmSchemeDesc, std::string> schemeDescs[] = {
        std::make_pair(FdmSchemeDesc::Douglas(), "Douglas"),
        std::make_pair(FdmSchemeDesc::CrankNicolson(), "Crank-Nicolson"),
        std::make_pair(FdmSchemeDesc::ModifiedCraigSneyd(), "Mod. Craig-Sneyd")};

    for (Size i = 2; i < dates.size(); i += 2)
    {
        for (Size j = 3; j < strikes.size() - 5; j += 5)
        {
            const Date& exDate = dates[i];
            const ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(Option::Call, strikes[j]));

            const ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));

            EuropeanOption option(payoff, exercise);
            option.setPricingEngine(ext::shared_ptr<PricingEngine>(new AnalyticEuropeanEngine(process)));

            const Real tol = 0.001;
            const Real expectedNPV = option.NPV();
            const Real expectedDelta = option.delta();
            const Real expectedGamma = option.gamma();

            option.setPricingEngine(ext::shared_ptr<PricingEngine>(new FdBlackScholesVanillaEngine(process, 200, 400)));

            Real calculatedNPV = option.NPV();
            const Real calculatedDelta = option.delta();
            const Real calculatedGamma = option.gamma();

            // check implied pricing first
            if (std::fabs(expectedNPV - calculatedNPV) > tol * expectedNPV)
            {
                BOOST_FAIL("Failed to reproduce option price for "
                           << "\n    strike:     " << payoff->strike() << "\n    maturity:   " << exDate
                           << "\n    calculated: " << calculatedNPV << "\n    expected:   " << expectedNPV);
            }
            if (std::fabs(expectedDelta - calculatedDelta) > tol * expectedDelta)
            {
                BOOST_FAIL("Failed to reproduce option delta for "
                           << "\n    strike:     " << payoff->strike() << "\n    maturity:   " << exDate
                           << "\n    calculated: " << calculatedDelta << "\n    expected:   " << expectedDelta);
            }
            if (std::fabs(expectedGamma - calculatedGamma) > tol * expectedGamma)
            {
                BOOST_FAIL("Failed to reproduce option gamma for "
                           << "\n    strike:     " << payoff->strike() << "\n    maturity:   " << exDate
                           << "\n    calculated: " << calculatedGamma << "\n    expected:   " << expectedGamma);
            }

            // check local vol pricing
            // delta/gamma are not the same by definition (model implied greeks)
            for (const auto& schemeDesc : schemeDescs)
            {
                option.setPricingEngine(
                    ext::make_shared<FdBlackScholesVanillaEngine>(process, 25, 100, 0, schemeDesc.first, true, 0.35));

                calculatedNPV = option.NPV();
                if (std::fabs(expectedNPV - calculatedNPV) > tol * expectedNPV)
                {
                    BOOST_FAIL("Failed to reproduce local vol option price for "
                               << "\n    strike:     " << payoff->strike() << "\n    maturity:   " << exDate
                               << "\n    calculated: " << calculatedNPV << "\n    expected:   " << expectedNPV
                               << "\n    scheme:     " << schemeDesc.second);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticEngineDiscountCurve)
{
    BOOST_TEST_MESSAGE("Testing separate discount curve for analytic European engine...");

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(1000.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.01));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.015));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.02));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);
    ext::shared_ptr<SimpleQuote> discRate(new SimpleQuote(0.015));
    ext::shared_ptr<YieldTermStructure> discTS = flatRate(today, discRate, dc);

    ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
        new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));
    ext::shared_ptr<PricingEngine> engineSingleCurve(new AnalyticEuropeanEngine(stochProcess));
    ext::shared_ptr<PricingEngine> engineMultiCurve(
        new AnalyticEuropeanEngine(stochProcess, Handle<YieldTermStructure>(discTS)));

    ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(Option::Call, 1025.0));
    Date exDate = today + Period(1, Years);
    ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));
    EuropeanOption option(payoff, exercise);
    Real npvSingleCurve, npvMultiCurve;
    option.setPricingEngine(engineSingleCurve);
    npvSingleCurve = option.NPV();
    option.setPricingEngine(engineMultiCurve);
    npvMultiCurve = option.NPV();
    // check that NPV is the same regardless of engine interface
    BOOST_CHECK_EQUAL(npvSingleCurve, npvMultiCurve);
    // check that NPV changes if discount rate is changed
    discRate->setValue(0.023);
    npvMultiCurve = option.NPV();
    BOOST_CHECK_NE(npvSingleCurve, npvMultiCurve);
}

BOOST_AUTO_TEST_CASE(testPDESchemes)
{
    BOOST_TEST_MESSAGE("Testing different PDE schemes to solve Black-Scholes PDEs...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(18, February, 2018);

    Settings::instance().evaluationDate() = today;

    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.06, dc));
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.10, dc));
    const Handle<BlackVolTermStructure> volTS(flatVol(today, 0.35, dc));

    const Date maturity = today + Period(6, Months);

    const ext::shared_ptr<BlackScholesMertonProcess> process =
        ext::make_shared<BlackScholesMertonProcess>(spot, qTS, rTS, volTS);

    const ext::shared_ptr<PricingEngine> analytic = ext::make_shared<AnalyticEuropeanEngine>(process);

    // Crank-Nicolson and Douglas scheme are the same in one dimension
    const ext::shared_ptr<PricingEngine> douglas =
        ext::make_shared<FdBlackScholesVanillaEngine>(process, 15, 100, 0, FdmSchemeDesc::Douglas());

    const ext::shared_ptr<PricingEngine> crankNicolson =
        ext::make_shared<FdBlackScholesVanillaEngine>(process, 15, 100, 0, FdmSchemeDesc::CrankNicolson());

    const ext::shared_ptr<PricingEngine> implicitEuler =
        ext::make_shared<FdBlackScholesVanillaEngine>(process, 500, 100, 0, FdmSchemeDesc::ImplicitEuler());

    const ext::shared_ptr<PricingEngine> explicitEuler =
        ext::make_shared<FdBlackScholesVanillaEngine>(process, 1000, 100, 0, FdmSchemeDesc::ExplicitEuler());

    const ext::shared_ptr<PricingEngine> methodOfLines =
        ext::make_shared<FdBlackScholesVanillaEngine>(process, 1, 100, 0, FdmSchemeDesc::MethodOfLines());

    const ext::shared_ptr<PricingEngine> hundsdorfer =
        ext::make_shared<FdBlackScholesVanillaEngine>(process, 10, 100, 0, FdmSchemeDesc::Hundsdorfer());

    const ext::shared_ptr<PricingEngine> craigSneyd =
        ext::make_shared<FdBlackScholesVanillaEngine>(process, 10, 100, 0, FdmSchemeDesc::CraigSneyd());

    const ext::shared_ptr<PricingEngine> modCraigSneyd =
        ext::make_shared<FdBlackScholesVanillaEngine>(process, 15, 100, 0, FdmSchemeDesc::ModifiedCraigSneyd());

    const ext::shared_ptr<PricingEngine> trBDF2 =
        ext::make_shared<FdBlackScholesVanillaEngine>(process, 15, 100, 0, FdmSchemeDesc::TrBDF2());


    const std::pair<ext::shared_ptr<PricingEngine>, std::string> engines[] = {
        std::make_pair(douglas, "Douglas"),
        std::make_pair(crankNicolson, "Crank-Nicolson"),
        std::make_pair(implicitEuler, "Implicit-Euler"),
        std::make_pair(explicitEuler, "Explicit-Euler"),
        std::make_pair(methodOfLines, "Method-of-Lines"),
        std::make_pair(hundsdorfer, "Hundsdorfer"),
        std::make_pair(craigSneyd, "Craig-Sneyd"),
        std::make_pair(modCraigSneyd, "Modified Craig-Sneyd"),
        std::make_pair(trBDF2, "TR-BDF2")};

    const ext::shared_ptr<PlainVanillaPayoff> payoff(ext::make_shared<PlainVanillaPayoff>(Option::Put, spot->value()));

    const ext::shared_ptr<Exercise> exercise(ext::make_shared<EuropeanExercise>(maturity));

    VanillaOption option(payoff, exercise);

    option.setPricingEngine(analytic);
    const Real expected = option.NPV();

    const Real tol = 0.006;
    for (const auto& engine : engines)
    {
        option.setPricingEngine(engine.first);
        const Real calculated = option.NPV();

        const Real diff = std::fabs(expected - calculated);

        if (diff > tol)
        {
            BOOST_FAIL("Failed to reproduce European option values with the "
                       << engine.second << " PDE scheme"
                       << "\n    calculated: " << calculated << "\n    expected:   " << expected
                       << "\n    difference: " << diff << "\n    tolerance:  " << tol);
        }
    }
}

BOOST_AUTO_TEST_CASE(testFdEngineWithNonConstantParameters)
{
    BOOST_TEST_MESSAGE("Testing finite-difference European engine "
                       "with non-constant parameters...");

    Real u = 190.0;
    Volatility v = 0.20;

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(u));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, v, dc);

    std::vector<Date> dates(5);
    std::vector<Rate> rates(5);
    dates[0] = today;
    rates[0] = 0.0;
    dates[1] = today + 90;
    rates[1] = 0.001;
    dates[2] = today + 180;
    rates[2] = 0.002;
    dates[3] = today + 270;
    rates[3] = 0.005;
    dates[4] = today + 360;
    rates[4] = 0.01;
    ext::shared_ptr<YieldTermStructure> rTS = ext::make_shared<ForwardCurve>(dates, rates, dc);
    Rate r = rTS->zeroRate(dates[4], dc, Continuous);

    ext::shared_ptr<BlackScholesProcess> process = ext::make_shared<BlackScholesProcess>(
        Handle<Quote>(spot), Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS));

    ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + 360);
    ext::shared_ptr<StrikedTypePayoff> payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, 190.0);

    EuropeanOption option(payoff, exercise);

    option.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
    Real expected = option.NPV();

    Size timeSteps = 200;
    Size gridPoints = 201;
    option.setPricingEngine(ext::make_shared<FdBlackScholesVanillaEngine>(process, timeSteps, gridPoints));
    Real calculated = option.NPV();

    Real tolerance = 0.01;
    Real error = std::fabs(expected - calculated);
    if (error > tolerance)
    {
        REPORT_FAILURE("value", payoff, exercise, u, 0.0, r, today, v, expected, calculated, error, tolerance);
    }
}

BOOST_AUTO_TEST_CASE(testDouglasVsCrankNicolson)
{
    BOOST_TEST_MESSAGE("Testing Douglas vs Crank-Nicolson scheme "
                       "for finite-difference European PDE engines...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(5, October, 2018);

    Settings::instance().evaluationDate() = today;

    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.02, dc));
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.075, dc));
    const Handle<BlackVolTermStructure> volTS(flatVol(today, 0.25, dc));

    const ext::shared_ptr<BlackScholesMertonProcess> process =
        ext::make_shared<BlackScholesMertonProcess>(spot, qTS, rTS, volTS);

    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Put, spot->value() + 2),
                         ext::make_shared<EuropeanExercise>(today + Period(6, Months)));

    option.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));

    const Real npv = option.NPV();
    const Real schemeTol = 1e-12;
    const Real npvTol = 1e-2;

    for (Real theta = 0.2; theta < 0.81; theta += 0.1)
    {
        option.setPricingEngine(ext::make_shared<FdBlackScholesVanillaEngine>(
            process, 500, 100, 0, FdmSchemeDesc(FdmSchemeDesc::CrankNicolsonType, theta, 0.0)));
        const Real crankNicolsonNPV = option.NPV();

        const Real npvDiff = std::fabs(crankNicolsonNPV - npv);
        if (npvDiff > npvTol)
        {
            BOOST_FAIL("Failed to reproduce european option values "
                       "with the Crank-Nicolson PDE scheme "
                       << "\n    Analytic NPV:       " << npv << "\n    Crank-Nicolson NPV: " << crankNicolsonNPV
                       << "\n    theta:              " << theta << "\n    difference:         " << npvDiff
                       << "\n    tolerance:          " << npvTol);
        }

        option.setPricingEngine(ext::make_shared<FdBlackScholesVanillaEngine>(
            process, 500, 100, 0, FdmSchemeDesc(FdmSchemeDesc::DouglasType, theta, 0.0)));
        const Real douglasNPV = option.NPV();

        const Real schemeDiff = std::fabs(crankNicolsonNPV - douglasNPV);

        if (schemeDiff > schemeTol)
        {
            BOOST_FAIL("Failed to reproduce Douglas scheme option values "
                       "with the Crank-Nicolson PDE scheme "
                       << "\n    Dougles NPV:        " << douglasNPV << "\n    Crank-Nicolson NPV: " << crankNicolsonNPV
                       << "\n    difference:         " << schemeDiff << "\n    tolerance:          " << schemeTol);
        }
    }
}

BOOST_AUTO_TEST_CASE(testFFTEngines)
{

    BOOST_TEST_MESSAGE("Testing FFT European engines "
                       "against analytic results...");

    EngineType engine = FFT;
    Size steps = Null<Size>();
    Size samples = Null<Size>();
    std::map<std::string, Real> relativeTol;
    relativeTol["value"] = 0.01;
    testEngineConsistency(engine, steps, samples, relativeTol);
}

BOOST_AUTO_TEST_CASE(testFFTEngineAtAnySpot)
{
    BOOST_TEST_MESSAGE("Testing the FFT engine at spots far from 100...");

    // FFTEngine sized its log-strike grid from the largest strike K alone and centred it on 0, so the transform's
    // spacing grew as K fell: at a spot of 1.2 the call at the money a year out priced 0.598 for 0.111; below a K of
    // 1 the grid had 2 points or a size that wasn't defined; and it covered strikes only from about 1/K to K. Where
    // the grid was fine its Simpson weights were off by about 1.2e-5 times the spot, and by 6 % of it ten years out
    // at a volatility of 0.5 (#577).

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.05, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.02, dc));

    struct Case
    {
        Real spot;
        Volatility vol;
        Integer days;
    };
    const Case cases[] = {{0.5, 0.2, 30},  {0.5, 0.2, 365},   {1.2, 0.2, 30},     {1.2, 0.2, 365},
                          {5.0, 0.2, 365}, {100.0, 0.2, 365}, {100.0, 0.5, 3650}, {10000.0, 0.2, 365}};
    for (const auto& c : cases)
    {
        const auto process =
            ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(c.spot)), qTS, rTS,
                                                        Handle<BlackVolTermStructure>(flatVol(today, c.vol, dc)));
        const auto analytic = ext::make_shared<AnalyticEuropeanEngine>(process);
        const auto exercise = ext::make_shared<EuropeanExercise>(today + c.days);
        const Real tolerance = 1e-5 * c.spot;

        std::vector<ext::shared_ptr<Instrument>> options;
        std::vector<Real> expected;
        for (Real moneyness : {0.9, 1.0, 1.05})
        {
            for (Option::Type type : {Option::Call, Option::Put})
            {
                const auto option = ext::make_shared<VanillaOption>(
                    ext::make_shared<PlainVanillaPayoff>(type, moneyness * c.spot), exercise);
                option->setPricingEngine(analytic);
                expected.push_back(option->NPV());
                options.push_back(option);
            }
        }

        // all together, then each alone
        const auto together = ext::make_shared<FFTVanillaEngine>(process);
        together->precalculate(options);
        const auto alone = ext::make_shared<FFTVanillaEngine>(process);
        for (const auto& engine : {ext::shared_ptr<PricingEngine>(together), ext::shared_ptr<PricingEngine>(alone)})
        {
            for (Size i = 0; i < options.size(); ++i)
            {
                options[i]->setPricingEngine(engine);
                const Real calculated = options[i]->NPV();
                if (!(std::fabs(calculated - expected[i]) <= tolerance))
                    BOOST_ERROR("FFT engine off at a spot of "
                                << c.spot << ", a volatility of " << c.vol << " and " << c.days << " days, "
                                << (engine == together ? "priced together" : "priced alone") << ":"
                                << "\n    option:     " << i << "\n    calculated: " << calculated
                                << "\n    expected:   " << expected[i] << "\n    error:      "
                                << calculated - expected[i] << "\n    tolerance:  " << tolerance);
            }
        }
    }

    const auto process =
        ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(1.0)), qTS, rTS,
                                                    Handle<BlackVolTermStructure>(flatVol(today, 0.2, dc)));
    BOOST_CHECK_EXCEPTION(ext::make_shared<FFTVanillaEngine>(process, 0.0), Error,
                          ExpectedErrorMessage("log-strike spacing (0) must be positive"));
    VanillaOption atTheMoney(ext::make_shared<PlainVanillaPayoff>(Option::Call, 1.0),
                             ext::make_shared<EuropeanExercise>(today + 365));
    atTheMoney.setPricingEngine(ext::make_shared<FFTVanillaEngine>(process, 1e-20));
    BOOST_CHECK_EXCEPTION(atTheMoney.NPV(), Error, ExpectedErrorMessage("too small for a grid 16 wide"));
    for (Real strike : {0.0, std::numeric_limits<Real>::infinity()})
    {
        VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike),
                             ext::make_shared<EuropeanExercise>(today + 365));
        option.setPricingEngine(ext::make_shared<FFTVanillaEngine>(process));
        BOOST_CHECK_EXCEPTION(option.NPV(), Error,
                              ExpectedErrorMessage("strike (" + std::string(strike == 0.0 ? "0" : "inf") +
                                                   ") must be positive and finite"));
    }
}

BOOST_AUTO_TEST_CASE(testFFTEngineOnWideDistributions)
{
    BOOST_TEST_MESSAGE("Testing the FFT engine where the log-price's distribution is wide...");

    // FFTEngine damped every expiry at 1.25, on a grid 16 wide at the least, and the transform adds to each call the
    // damped calls struck a whole number of grid widths above and below it: at a volatility of 1 they came to 2.2e-4
    // times the spot four years out, 34.5 times it 6.25 years out and 9.2e6 times it 14.4 years out (#601).

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.05, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.02, dc));
    const Real spot = 100.0;
    const Real tolerance = 1e-7 * spot;

    struct Case
    {
        Volatility vol;
        Integer days;
    };
    const Case cases[] = {{1.0, 1460}, {1.0, 2281}, {1.0, 5256}, {1.2, 3650}, {2.0, 365}, {2.0, 5840}};
    for (const auto& c : cases)
    {
        const auto process =
            ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(spot)), qTS, rTS,
                                                        Handle<BlackVolTermStructure>(flatVol(today, c.vol, dc)));
        const auto analytic = ext::make_shared<AnalyticEuropeanEngine>(process);
        const auto fft = ext::make_shared<FFTVanillaEngine>(process);
        const auto exercise = ext::make_shared<EuropeanExercise>(today + c.days);

        std::vector<ext::shared_ptr<Instrument>> options;
        std::vector<Real> expected;
        for (Real moneyness : {0.75, 1.0, 1.25})
        {
            for (Option::Type type : {Option::Call, Option::Put})
            {
                const auto option = ext::make_shared<VanillaOption>(
                    ext::make_shared<PlainVanillaPayoff>(type, moneyness * spot), exercise);
                option->setPricingEngine(analytic);
                expected.push_back(option->NPV());
                options.push_back(option);
            }
        }
        fft->precalculate(options);
        for (Size i = 0; i < options.size(); ++i)
        {
            options[i]->setPricingEngine(fft);
            const Real calculated = options[i]->NPV();
            if (!(std::fabs(calculated - expected[i]) <= tolerance))
                BOOST_ERROR("FFT engine off at a volatility of "
                            << c.vol << " and " << c.days << " days:"
                            << "\n    option:     " << i << "\n    calculated: " << calculated
                            << "\n    expected:   " << expected[i] << "\n    error:      " << calculated - expected[i]
                            << "\n    tolerance:  " << tolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testFFTEngineAtShortExpiriesAndFarStrikes)
{
    BOOST_TEST_MESSAGE("Testing the FFT engine a few days out, at low volatility and far from the money...");

    // FFTEngine took the trapezoid rule's sum at a grid of log strikes, by an FFT, and the strikes between its points
    // took the linear interpolation between them: a day out at a volatility of 0.2 the call at the money was 6.4e-4 of
    // its value off at the default spacing, 0.001 until #607. The sum stopped at the transform's last point, about 2 pi
    // over the spacing, which alone left the call struck at 100.01 1.1e-5 times the spot off a day out at a volatility
    // of 0.003. The engine now takes the sum at each strike, and the transform past its last point along a ray; with
    // that integral's end terms taken only to Euler and Maclaurin's first, strikes far below the forward were up to
    // 7.1e-8 times the spot off at a spacing of 0.01 and 3.3e-6 at 0.1 (#607). The last two rows pin the integral's
    // tolerance and its ray: at 1e-6 rather than 1e-10 the call struck at 100.05 three days out at a volatility of
    // 0.015 was 2.0e-7 times the spot off at a spacing of 0.1, and on a ray at pi/4 rather than pi/8 the call struck at
    // 100.01 a day out 6.5e-8 at 0.5.

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.05, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.02, dc));
    const Real spot = 100.0;
    const Real tolerance = 1e-8 * spot;

    const std::vector<Real> nearTheMoney = {0.75, 0.9, 1.0, 1.05, 1.25};
    const std::vector<Real> atTheMoney = {0.99, 0.999, 0.9995, 1.0001, 1.0005, 1.001, 1.01};
    const std::vector<Real> farFromIt = {0.02, 0.05, 0.2, 0.5, 2.0, 5.0, 20.0, 50.0};
    struct Case
    {
        Volatility vol;
        Integer days;
        Real spacing;
        std::vector<Real> moneyness;
    };
    const Case cases[] = {{0.2, 1, 0.01, nearTheMoney},  {0.2, 7, 0.01, nearTheMoney}, {0.2, 30, 0.01, nearTheMoney},
                          {0.5, 1, 0.01, nearTheMoney},  {0.2, 1, 0.5, nearTheMoney},  {0.003, 1, 0.01, atTheMoney},
                          {0.003, 3, 0.001, atTheMoney}, {0.003, 30, 0.01, farFromIt}, {0.003, 365, 0.1, farFromIt},
                          {0.3, 30, 0.1, farFromIt},     {0.015, 3, 0.1, atTheMoney},  {0.015, 1, 0.5, atTheMoney}};
    for (const auto& c : cases)
    {
        const auto process =
            ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(spot)), qTS, rTS,
                                                        Handle<BlackVolTermStructure>(flatVol(today, c.vol, dc)));
        const auto analytic = ext::make_shared<AnalyticEuropeanEngine>(process);
        const auto fft = ext::make_shared<FFTVanillaEngine>(process, c.spacing);
        const auto exercise = ext::make_shared<EuropeanExercise>(today + c.days);

        std::vector<ext::shared_ptr<Instrument>> options;
        std::vector<Real> expected;
        for (Real moneyness : c.moneyness)
        {
            for (Option::Type type : {Option::Call, Option::Put})
            {
                const auto option = ext::make_shared<VanillaOption>(
                    ext::make_shared<PlainVanillaPayoff>(type, moneyness * spot), exercise);
                option->setPricingEngine(analytic);
                expected.push_back(option->NPV());
                options.push_back(option);
            }
        }
        fft->precalculate(options);
        for (Size i = 0; i < options.size(); ++i)
        {
            options[i]->setPricingEngine(fft);
            const Real calculated = options[i]->NPV();
            if (!(std::fabs(calculated - expected[i]) <= tolerance))
                BOOST_ERROR("FFT engine off at a volatility of "
                            << c.vol << ", " << c.days << " days and a spacing of " << c.spacing << ":"
                            << "\n    strike:     " << c.moneyness[i / 2] * spot
                            << "\n    type:       " << (i % 2 == 0 ? Option::Call : Option::Put)
                            << "\n    calculated: " << calculated << "\n    expected:   " << expected[i]
                            << "\n    error:      " << calculated - expected[i] << "\n    tolerance:  " << tolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testFdEnginesWithNonStrikedPayoff)
{

    BOOST_TEST_MESSAGE("Testing FD vanilla engines with a non-striked payoff...");

    // Each of them used the strike without checking that the payoff had one, so
    // they failed on a null pointer: "px != 0" from Boost's, and undefined
    // behaviour from the standard library's (#108).

    class CappedCallPayoff : public Payoff
    {
      public:
        std::string name() const override { return "CappedCall"; }
        std::string description() const override { return name(); }
        Real operator()(Real s) const override { return std::min(std::max(s - 100.0, 0.0), 20.0); }
    };

    Date today(15, May, 2026);
    Settings::instance().evaluationDate() = today;
    DayCounter dc = Actual360();

    Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    Handle<YieldTermStructure> qTS(flatRate(today, 0.0, dc));
    auto bsProcess = ext::make_shared<BlackScholesMertonProcess>(
        spot, qTS, rTS, Handle<BlackVolTermStructure>(flatVol(today, 0.2, dc)));
    auto hestonModel =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, spot, 0.04, 1.0, 0.04, 0.5, -0.7));
    auto cirProcess = ext::make_shared<CoxIngersollRossProcess>(1.0, 0.02, 0.03, 0.03);

    OneAssetOption option(ext::make_shared<CappedCallPayoff>(), ext::make_shared<EuropeanExercise>(today + 1 * Years));

    const ext::shared_ptr<PricingEngine> engines[] = {ext::make_shared<FdBlackScholesVanillaEngine>(bsProcess),
                                                      ext::make_shared<FdHestonVanillaEngine>(hestonModel),
                                                      MakeFdCIRVanillaEngine(cirProcess, bsProcess, 0.0)};
    for (const auto& engine : engines)
    {
        option.setPricingEngine(engine);
        BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("non-striked payoff given"));
    }
}

BOOST_AUTO_TEST_CASE(testLeisenReimerFarFromTheMoney)
{
    BOOST_TEST_MESSAGE("Testing Leisen-Reimer engines far from the money...");

    const Date today(15, August, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    const auto makeProcess = [&](Rate r, Rate q, Volatility vol)
    {
        return ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, q, dc)),
            Handle<YieldTermStructure>(flatRate(today, r, dc)), Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
    };

    struct Case
    {
        Option::Type type;
        Real strike;
        Volatility vol;
        Integer days;
        Rate r, q;
    };

    // The up probability is 1 up to the last digits, or the digits are all gone, or the
    // probabilities underflow altogether with a strike of 1e6.
    const Case cases[] = {{Option::Put, 500.0, 0.15, 1, 0.03, 0.01},   {Option::Put, 1.0e6, 0.15, 1, 0.03, 0.01},
                          {Option::Call, 500.0, 0.15, 1, 0.03, 0.01},  {Option::Call, 20.0, 0.15, 1, 0.03, 0.01},
                          {Option::Call, 1.0e-4, 0.15, 1, 0.03, 0.01}, {Option::Put, 20.0, 0.15, 1, 0.03, 0.01},
                          {Option::Call, 20.0, 0.01, 365, 0.0, 0.0},   {Option::Put, 150.0, 0.05, 1, 0.03, 0.01},
                          {Option::Call, 90.0, 0.05, 1, 0.01, 0.05},   {Option::Put, 200.0, 0.01, 30, 0.01, 0.05}};

    for (const auto& c : cases)
    {
        const auto process = makeProcess(c.r, c.q, c.vol);
        VanillaOption option(ext::make_shared<PlainVanillaPayoff>(c.type, c.strike),
                             ext::make_shared<EuropeanExercise>(today + c.days));

        option.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
        const Real npv = option.NPV();
        const Real delta = option.delta();
        const Real gamma = option.gamma();
        const Real theta = option.theta();

        const auto check = [&](const std::string& tree, const ext::shared_ptr<PricingEngine>& engine)
        {
            option.setPricingEngine(engine);
            // The delta and theta of a tree are taken a couple of steps into it,
            // which is what most of these tolerances allow for.
            if (!(std::fabs(option.NPV() - npv) <= 1.0e-9 * std::max(1.0, std::fabs(npv))) ||
                !(std::fabs(option.delta() - delta) <= 1.0e-4) || !(std::fabs(option.gamma() - gamma) <= 1.0e-8) ||
                !(std::fabs(option.theta() - theta) <= 1.0e-3))
                BOOST_ERROR(tree << " tree, strike " << c.strike << ", volatility " << c.vol << ", " << c.days
                                 << " days:\n"
                                 << std::setprecision(12) << "    value: " << option.NPV() << " against " << npv
                                 << "\n    delta: " << option.delta() << " against " << delta
                                 << "\n    gamma: " << option.gamma() << " against " << gamma
                                 << "\n    theta: " << option.theta() << " against " << theta);
        };

        check("Leisen-Reimer", ext::make_shared<BinomialVanillaEngine<LeisenReimer>>(process, 801));
        check("extended Leisen-Reimer", ext::make_shared<BinomialVanillaEngine<ExtendedLeisenReimer>>(process, 51));
    }

    // With r < q, this put is never worth exercising early.
    const auto process = makeProcess(0.01, 0.05, 0.01);
    const auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, 200.0);
    const Date maturity = today + 30;
    VanillaOption european(payoff, ext::make_shared<EuropeanExercise>(maturity));
    european.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
    VanillaOption american(payoff, ext::make_shared<AmericanExercise>(today, maturity));
    american.setPricingEngine(ext::make_shared<BinomialVanillaEngine<LeisenReimer>>(process, 801));
    BOOST_CHECK_CLOSE(american.NPV(), european.NPV(), 1.0e-9);

    // There's no tree to build without a variance.
    const auto flat = makeProcess(0.0, 0.0, 0.0);
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Put, 120.0),
                         ext::make_shared<EuropeanExercise>(today + 365));
    option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<LeisenReimer>>(flat, 101));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("positive variance"));
    option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<ExtendedLeisenReimer>>(flat, 101));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("positive variance"));
}

BOOST_AUTO_TEST_CASE(testJoshiFarFromTheMoney)
{
    BOOST_TEST_MESSAGE("Testing that Joshi engines refuse strikes too far from the money...");

    const Date today(15, August, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    struct Case
    {
        Real strike;
        Volatility vol;
        Integer days;
        Rate r, q;
        Size steps;
    };

    // The first has probabilities in the thousands.  The other two have them in range,
    // but the series has turned around: they'd price at 440.5 and 100.309, against the
    // right values of 400.0 and 100.246.
    const Case cases[] = {
        {500.0, 0.15, 1, 0.03, 0.01, 801}, {500.0, 0.10, 1825, 0.0, 0.0, 11}, {200.0, 0.10, 30, 0.01, 0.05, 101}};

    for (const auto& c : cases)
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, c.q, dc)),
            Handle<YieldTermStructure>(flatRate(today, c.r, dc)),
            Handle<BlackVolTermStructure>(flatVol(today, c.vol, dc)));
        VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Put, c.strike),
                             ext::make_shared<EuropeanExercise>(today + c.days));

        option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<Joshi4>>(process, c.steps));
        BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("too far from the money"));
        option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<ExtendedJoshi4>>(process, c.steps));
        BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("too far from the money"));
    }

    // Still in range: the check only refuses trees whose moves make no sense.
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.01, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.03, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.15, dc)));
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Put, 105.0),
                         ext::make_shared<EuropeanExercise>(today + 30));
    option.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
    const Real expected = option.NPV();
    option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<Joshi4>>(process, 101));
    BOOST_CHECK_CLOSE(option.NPV(), expected, 1.0e-3);
    option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<ExtendedJoshi4>>(process, 101));
    BOOST_CHECK_CLOSE(option.NPV(), expected, 1.0e-3);
}

BOOST_AUTO_TEST_CASE(testAdditiveEQPWithLargeDrift)
{
    BOOST_TEST_MESSAGE("Testing additive EQP engines with a large drift per step...");

    const Date today(15, August, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    const Handle<YieldTermStructure> dividends(flatRate(today, 0.0, dc));
    const Handle<BlackVolTermStructure> vol(flatVol(today, 0.02, dc));

    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        spot, dividends, Handle<YieldTermStructure>(flatRate(today, 0.10, dc)), vol);
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                         ext::make_shared<EuropeanExercise>(today + Period(1, Years)));

    option.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
    const Real expected = option.NPV();

    // Over ten steps, the moves would be the square root of a negative number.
    option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<AdditiveEQPBinomialTree>>(process, 10));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("more steps are needed"));
    option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<ExtendedAdditiveEQPBinomialTree>>(process, 10));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("more steps are needed"));

    option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<AdditiveEQPBinomialTree>>(process, 501));
    BOOST_CHECK_CLOSE(option.NPV(), expected, 0.1);
    option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<ExtendedAdditiveEQPBinomialTree>>(process, 501));
    BOOST_CHECK_CLOSE(option.NPV(), expected, 0.1);

    // The extended tree works its moves out step by step, so here it can start
    // fine and only then run into a forward rate of 100%.
    const std::vector<Date> dates = {today, today + Period(6, Months), today + Period(5, Years)};
    const std::vector<Rate> forwards = {0.01, 0.01, 1.00};
    const auto steep = ext::make_shared<BlackScholesMertonProcess>(
        spot, dividends, Handle<YieldTermStructure>(ext::make_shared<ForwardCurve>(dates, forwards, dc)), vol);
    option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<ExtendedAdditiveEQPBinomialTree>>(steep, 10));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("more steps are needed"));
}

BOOST_AUTO_TEST_CASE(testBinomialGreeksWithCoincidentNodes)
{
    BOOST_TEST_MESSAGE("Testing binomial Greeks when a tree collapses to one price...");

    const Date today(15, August, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    // The moves are too small to register, so all the nodes of a step round to one
    // price.  That's enough for the value, but it leaves nothing to take differences of.
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<BlackVolTermStructure>(flatVol(today, 1.0e-17, dc)));
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 20.0),
                         ext::make_shared<EuropeanExercise>(today + 365));

    const std::pair<std::string, ext::shared_ptr<PricingEngine>> engines[] = {
        {"CRR", ext::make_shared<BinomialVanillaEngine<CoxRossRubinstein>>(process, 101)},
        {"JR", ext::make_shared<BinomialVanillaEngine<JarrowRudd>>(process, 101)},
        {"EQP", ext::make_shared<BinomialVanillaEngine<AdditiveEQPBinomialTree>>(process, 101)},
        {"Trigeorgis", ext::make_shared<BinomialVanillaEngine<Trigeorgis>>(process, 101)},
        {"extended CRR", ext::make_shared<BinomialVanillaEngine<ExtendedCoxRossRubinstein>>(process, 101)}};

    for (const auto& engine : engines)
    {
        BOOST_TEST_CONTEXT(engine.first << " tree")
        {
            option.setPricingEngine(engine.second);
            BOOST_CHECK_CLOSE(option.NPV(), 80.0, 1.0e-10);
            BOOST_CHECK_EXCEPTION(option.delta(), Error, ExpectedErrorMessage("delta not provided"));
            BOOST_CHECK_EXCEPTION(option.gamma(), Error, ExpectedErrorMessage("gamma not provided"));
            BOOST_CHECK_EXCEPTION(option.theta(), Error, ExpectedErrorMessage("theta not provided"));
        }
    }
}

BOOST_AUTO_TEST_CASE(testBlackVasicekEngineWithDeterministicRates)
{
    BOOST_TEST_MESSAGE("Testing Black-Vasicek engine with deterministic rates...");

    // With a vanishing short-rate volatility and a long-term mean equal to the initial
    // rate, the rate stays where it is and the price is the Black-Scholes one, whatever
    // the payoff, the dividends, and the term structure and day counter of the volatility.
    DayCounter dc = Actual365Fixed();
    Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    Date maturity = today + 1 * Years;

    Rate r = 0.05;
    Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    auto qRate = ext::make_shared<SimpleQuote>(0.0);
    Handle<YieldTermStructure> qTS(flatRate(today, qRate, dc));
    Handle<YieldTermStructure> rTS(flatRate(today, r, dc));
    auto vasicek = ext::make_shared<Vasicek>(r, 0.3, r, 1.0e-10);

    std::vector<Handle<BlackVolTermStructure>> volCurves = {
        Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)),
        Handle<BlackVolTermStructure>(flatVol(today, 0.20, Actual360())),
        Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceCurve>(
            today, std::vector<Date>{today + 3 * Months, maturity}, std::vector<Volatility>{0.10, 0.20}, dc))};

    for (Size i = 0; i < volCurves.size(); ++i)
    {
        auto process = ext::make_shared<BlackScholesMertonProcess>(spot, qTS, rTS, volCurves[i]);
        auto vasicekEngine = ext::make_shared<AnalyticBlackVasicekEngine>(process, vasicek, 0.0);
        auto blackEngine = ext::make_shared<AnalyticEuropeanEngine>(process);
        auto exercise = ext::make_shared<EuropeanExercise>(maturity);

        for (Option::Type type : {Option::Call, Option::Put})
        {
            for (Real strike : {80.0, 100.0, 120.0})
            {
                std::vector<ext::shared_ptr<StrikedTypePayoff>> payoffs = {
                    ext::make_shared<PlainVanillaPayoff>(type, strike),
                    ext::make_shared<CashOrNothingPayoff>(type, strike, 10.0),
                    ext::make_shared<AssetOrNothingPayoff>(type, strike)};

                for (const auto& payoff : payoffs)
                {
                    VanillaOption option(payoff, exercise);
                    option.setPricingEngine(vasicekEngine);
                    VanillaOption reference(payoff, exercise);
                    reference.setPricingEngine(blackEngine);

                    // Changing the dividend yield after the first
                    // pricing also checks that the engine hears about it.
                    for (Rate q : {0.0, 0.03})
                    {
                        qRate->setValue(q);
                        BOOST_TEST_CONTEXT("volatility " << i << ", " << type << ", strike " << strike << ", payoff "
                                                         << payoffTypeToString(payoff) << ", dividend yield " << q)
                        {
                            BOOST_CHECK_SMALL(option.NPV() - reference.NPV(), 1e-8);
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBlackVasicekEngineWithStochasticRates)
{
    BOOST_TEST_MESSAGE("Testing Black-Vasicek engine against the closed-form total variance...");

    DayCounter dc = Actual365Fixed();
    Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    Date maturity = today + 2 * Years;

    Real s0 = 100.0;
    Volatility sigmaS = 0.25;
    Rate r0 = 0.03;
    Real b = 0.04, sigmaR = 0.015;

    Time T = dc.yearFraction(today, maturity);

    // On the rate curve's day counter the engine takes the volatility's part in closed form, and
    // on Actual/360 day by day, which a constant volatility makes the same.
    for (Real a : {0.4, 5.0})
    {
        auto vasicek = ext::make_shared<Vasicek>(r0, a, b, sigmaR);
        DiscountFactor zcb = vasicek->discountBond(0.0, T, r0);
        Real g = (1.0 - std::exp(-a * T)) / a;

        for (Rate q : {0.0, 0.02})
        {
            for (const DayCounter& volatilityDayCounter : {dc, DayCounter(Actual360())})
            {
                auto process = ext::make_shared<BlackScholesMertonProcess>(
                    Handle<Quote>(ext::make_shared<SimpleQuote>(s0)),
                    Handle<YieldTermStructure>(flatRate(today, q, dc)),
                    Handle<YieldTermStructure>(flatRate(today, r0, dc)),
                    Handle<BlackVolTermStructure>(flatVol(today, sigmaS, volatilityDayCounter)));
                Real forward = s0 * std::exp(-q * T) / zcb;
                // the volatility on the rate's clock
                Volatility sigma = sigmaS * std::sqrt(volatilityDayCounter.yearFraction(today, maturity) / T);

                for (Real rho : {-0.5, 0.0, 0.5})
                {
                    // The integral over [0, T] of sigma^2 + 2 rho sigma sigmaR g(u) + sigmaR^2 g(u)^2,
                    // with g(u) = (1 - exp(-a u)) / a.
                    Real variance =
                        sigma * sigma * T + 2.0 * rho * sigma * sigmaR * (T - g) / a +
                        sigmaR * sigmaR * (T - 2.0 * g + (1.0 - std::exp(-2.0 * a * T)) / (2.0 * a)) / (a * a);

                    auto engine = ext::make_shared<AnalyticBlackVasicekEngine>(process, vasicek, rho);

                    for (Option::Type type : {Option::Call, Option::Put})
                    {
                        for (Real strike : {80.0, 100.0, 120.0})
                        {
                            VanillaOption option(ext::make_shared<PlainVanillaPayoff>(type, strike),
                                                 ext::make_shared<EuropeanExercise>(maturity));
                            option.setPricingEngine(engine);
                            BOOST_TEST_CONTEXT("mean reversion " << a << ", dividend yield " << q << ", volatility on "
                                                                 << volatilityDayCounter.name() << ", correlation "
                                                                 << rho << ", " << type << ", strike " << strike)
                            {
                                BOOST_CHECK_SMALL(option.NPV() -
                                                      blackFormula(type, strike, forward, std::sqrt(variance), zcb),
                                                  1e-12);
                            }
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBlackVasicekEngineWithSmallMeanReversion)
{
    BOOST_TEST_MESSAGE("Testing Black-Vasicek engine with mean reversion close to zero...");

    DayCounter dc = Actual365Fixed();
    Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    Date maturity = today + 2 * Years;

    Real s0 = 100.0;
    Volatility sigmaS = 0.25;
    Rate r0 = 0.03;
    Real sigmaR = 0.15, rho = 0.5;

    Time T = dc.yearFraction(today, maturity);

    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(s0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, r0, dc)), Handle<BlackVolTermStructure>(flatVol(today, sigmaS, dc)));

    // The limit of the variance for no mean reversion, which is off by something of the order of a.
    Real variance = sigmaS * sigmaS * T + rho * sigmaS * sigmaR * T * T + sigmaR * sigmaR * T * T * T / 3.0;

    for (Real a : {1e-10, 1e-12, 1e-14, 1e-16})
    {
        auto vasicek = ext::make_shared<Vasicek>(r0, a, r0, sigmaR);
        DiscountFactor zcb = vasicek->discountBond(0.0, T, r0);
        auto engine = ext::make_shared<AnalyticBlackVasicekEngine>(process, vasicek, rho);

        for (Option::Type type : {Option::Call, Option::Put})
        {
            VanillaOption option(ext::make_shared<PlainVanillaPayoff>(type, 100.0),
                                 ext::make_shared<EuropeanExercise>(maturity));
            option.setPricingEngine(engine);
            BOOST_TEST_CONTEXT("mean reversion " << a << ", " << type)
            {
                BOOST_CHECK_SMALL(option.NPV() - blackFormula(type, 100.0, s0 / zcb, std::sqrt(variance), zcb), 1e-8);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBlackVasicekEngineWithNoVariance)
{
    BOOST_TEST_MESSAGE("Testing Black-Vasicek engine with no variance...");

    DayCounter dc = Actual365Fixed();
    Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    Settings::instance().includeReferenceDateEvents() = true;

    // No rates, no dividends, no volatility of either kind: the spot stays where it is.
    Real spot = 100.0;
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(spot)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.0, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.0, dc)));
    auto vasicek = ext::make_shared<Vasicek>(0.0, 0.3, 0.0, 1e-200);
    auto engine = ext::make_shared<AnalyticBlackVasicekEngine>(process, vasicek, 0.5);

    for (Date maturity : {today, today + 1 * Years})
    {
        for (Option::Type type : {Option::Call, Option::Put})
        {
            for (Real strike : {80.0, 100.0, 120.0})
            {
                VanillaOption option(ext::make_shared<PlainVanillaPayoff>(type, strike),
                                     ext::make_shared<EuropeanExercise>(maturity));
                option.setPricingEngine(engine);
                BOOST_TEST_CONTEXT("maturity " << maturity << ", " << type << ", strike " << strike)
                {
                    BOOST_CHECK_SMALL(option.NPV() - std::max(Real(type) * (spot - strike), 0.0), 1e-14);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBlackVasicekEngineWithVolatilityCurve)
{
    BOOST_TEST_MESSAGE("Testing Black-Vasicek engine with a correlation and a volatility curve...");

    // On a curve linear in variance between its dates, the stock's instantaneous volatility
    // is the forward volatility between them. The variance is the curve's to maturity, plus
    // 2 rho sigmaR times the sum over those intervals of the forward volatility times the
    // integral of g(T - u), plus sigmaR^2 times the integral of g(T - u)^2 over [0, T], with
    // g(x) = (1 - exp(-a x)) / a. The engine used to take the volatility to maturity, flat,
    // for the middle term (#143).
    DayCounter dc = Actual365Fixed();
    Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;

    Real s0 = 100.0;
    Rate r0 = 0.03;
    Real b = 0.04, sigmaR = 0.015;
    std::vector<Date> dates = {today + 1 * Weeks, today + 3 * Months, today + 1 * Years, today + 3 * Years};
    auto curve =
        ext::make_shared<BlackVarianceCurve>(today, dates, std::vector<Volatility>{0.35, 0.10, 0.20, 0.25}, dc);
    // Beyond its last date the volatility is flat, and the variance still linear.
    curve->enableExtrapolation();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(s0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, r0, dc)), Handle<BlackVolTermStructure>(curve));

    for (Real a : {0.4, 5.0})
    {
        auto vasicek = ext::make_shared<Vasicek>(r0, a, b, sigmaR);
        // the integral of g from 0 to x
        auto G = [a](Time x) { return (x - (1.0 - std::exp(-a * x)) / a) / a; };

        for (Period tenor : {2 * Months, 1 * Years, 2 * Years, 5 * Years})
        {
            Date maturity = today + tenor;
            Time T = dc.yearFraction(today, maturity);
            DiscountFactor zcb = vasicek->discountBond(0.0, T, r0);

            Real cross = 0.0;
            Time t0 = 0.0;
            for (Size i = 0; i <= dates.size() && t0 < T; ++i)
            {
                Time t1 = i < dates.size() ? std::min(dc.yearFraction(today, dates[i]), T) : T;
                Real forwardVariance = curve->blackVariance(t1, s0) - curve->blackVariance(t0, s0);
                cross += std::sqrt(forwardVariance / (t1 - t0)) * (G(T - t0) - G(T - t1));
                t0 = t1;
            }
            Real g = (1.0 - std::exp(-a * T)) / a;
            Real rateVariance = sigmaR * sigmaR * (T - 2.0 * g + (1.0 - std::exp(-2.0 * a * T)) / (2.0 * a)) / (a * a);

            for (Real rho : {-0.9, 0.5})
            {
                Real variance = curve->blackVariance(T, s0) + 2.0 * rho * sigmaR * cross + rateVariance;
                auto engine = ext::make_shared<AnalyticBlackVasicekEngine>(process, vasicek, rho);

                for (Option::Type type : {Option::Call, Option::Put})
                {
                    for (Real strike : {80.0, 100.0, 120.0})
                    {
                        VanillaOption option(ext::make_shared<PlainVanillaPayoff>(type, strike),
                                             ext::make_shared<EuropeanExercise>(maturity));
                        option.setPricingEngine(engine);
                        BOOST_TEST_CONTEXT("mean reversion " << a << ", maturity " << maturity << ", correlation "
                                                             << rho << ", " << type << ", strike " << strike)
                        {
                            BOOST_CHECK_SMALL(
                                option.NPV() - blackFormula(type, strike, s0 / zcb, std::sqrt(variance), zcb), 1e-12);
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBlackVasicekEngineWithVolatilityOnBusinessDays)
{
    BOOST_TEST_MESSAGE("Testing Black-Vasicek engine with the volatility on business days...");

    // On Business/252 the stock's variance accrues on business days only, while the rate's
    // clock, Actual/365 Fixed, runs every day. So the stock covaries with the rate on business
    // days only, with a volatility of sigma sqrt(365 / 252) on the rate's clock, and the term
    // between the two volatilities is smaller than with the variance spread over every day.
    DayCounter dc = Actual365Fixed();
    Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    Calendar calendar = TARGET();

    Real s0 = 100.0;
    Volatility sigma = 0.20;
    Rate r0 = 0.03;
    Real b = 0.04, sigmaR = 0.015;
    auto volatility = ext::make_shared<BlackConstantVol>(today, calendar, sigma, Business252(calendar));
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(s0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, r0, dc)), Handle<BlackVolTermStructure>(volatility));

    for (Real a : {0.4, 5.0})
    {
        auto vasicek = ext::make_shared<Vasicek>(r0, a, b, sigmaR);
        // the integral of g from 0 to x
        auto G = [a](Time x) { return (x - (1.0 - std::exp(-a * x)) / a) / a; };

        for (Period tenor : {3 * Months, 2 * Years})
        {
            Date maturity = today + tenor;
            Time T = dc.yearFraction(today, maturity);
            DiscountFactor zcb = vasicek->discountBond(0.0, T, r0);

            Real cross = 0.0;
            for (Date d = today; d < maturity; ++d)
            {
                if (calendar.isBusinessDay(d))
                    cross += sigma * std::sqrt(365.0 / 252.0) *
                             (G(T - dc.yearFraction(today, d)) - G(T - dc.yearFraction(today, d + 1)));
            }
            Real g = (1.0 - std::exp(-a * T)) / a;
            Real rateVariance = sigmaR * sigmaR * (T - 2.0 * g + (1.0 - std::exp(-2.0 * a * T)) / (2.0 * a)) / (a * a);

            for (Real rho : {-0.5, 0.5})
            {
                Real variance = volatility->blackVariance(maturity, s0) + 2.0 * rho * sigmaR * cross + rateVariance;
                VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                     ext::make_shared<EuropeanExercise>(maturity));
                option.setPricingEngine(ext::make_shared<AnalyticBlackVasicekEngine>(process, vasicek, rho));
                BOOST_TEST_CONTEXT("mean reversion " << a << ", maturity " << maturity << ", correlation " << rho)
                {
                    BOOST_CHECK_SMALL(
                        option.NPV() - blackFormula(Option::Call, 100.0, s0 / zcb, std::sqrt(variance), zcb), 1e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBlackVasicekEngineWithFallingVariance)
{
    BOOST_TEST_MESSAGE("Testing Black-Vasicek engine with a volatility whose variance falls...");

    // A variance that falls has no instantaneous volatility, which the term between the two
    // volatilities needs. With no correlation that term vanishes, and the engine takes the
    // variance to maturity as it is.
    DayCounter dc = Actual365Fixed();
    Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    Date maturity = today + 6 * Months;

    Real s0 = 100.0;
    Rate r0 = 0.03;
    Real a = 0.4, sigmaR = 0.015;
    auto curve =
        ext::make_shared<BlackVarianceCurve>(today, std::vector<Date>{today + 1 * Months, today + 3 * Months, maturity},
                                             std::vector<Volatility>{0.30, 0.10, 0.20}, dc, false);
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(s0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, r0, dc)), Handle<BlackVolTermStructure>(curve));
    auto vasicek = ext::make_shared<Vasicek>(r0, a, r0, sigmaR);
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                         ext::make_shared<EuropeanExercise>(maturity));

    option.setPricingEngine(ext::make_shared<AnalyticBlackVasicekEngine>(process, vasicek, 0.5));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("decreasing variance at strike"));

    option.setPricingEngine(ext::make_shared<AnalyticBlackVasicekEngine>(process, vasicek, 0.0));
    Time T = dc.yearFraction(today, maturity);
    Real g = (1.0 - std::exp(-a * T)) / a;
    Real variance = curve->blackVariance(maturity, 100.0) +
                    sigmaR * sigmaR * (T - 2.0 * g + (1.0 - std::exp(-2.0 * a * T)) / (2.0 * a)) / (a * a);
    DiscountFactor zcb = vasicek->discountBond(0.0, T, r0);
    BOOST_CHECK_SMALL(option.NPV() - blackFormula(Option::Call, 100.0, s0 / zcb, std::sqrt(variance), zcb), 1e-12);
}

// Additional results, checked against the expected ones key by key: the same keys, and the same values to the bit
void checkAdditionalResults(const std::map<std::string, ext::any>& calculated,
                            const std::map<std::string, ext::any>& expected,
                            const std::string& step)
{
    for (const auto& entry : calculated)
    {
        if (expected.count(entry.first) == 0)
            BOOST_ERROR(step << ": unexpected additional result \"" << entry.first << "\"");
    }
    for (const auto& [key, value] : expected)
    {
        auto entry = calculated.find(key);
        if (entry == calculated.end())
        {
            BOOST_ERROR(step << ": additional result \"" << key << "\" missing");
        }
        else if (const auto* x = ext::any_cast<Real>(&value))
        {
            const auto* y = ext::any_cast<Real>(&entry->second);
            if (y == nullptr)
                BOOST_ERROR(step << ": additional result \"" << key << "\" isn't a Real");
            else if (*y != *x)
                BOOST_ERROR(step << ": additional result \"" << key << "\" is " << std::setprecision(17) << *y
                                 << ", expected " << *x);
        }
        else
        {
            const auto* expectedString = ext::any_cast<std::string>(&value);
            const auto* calculatedString = ext::any_cast<std::string>(&entry->second);
            if (expectedString == nullptr || calculatedString == nullptr || *calculatedString != *expectedString)
                BOOST_ERROR(step << ": additional result \"" << key << "\" isn't the expected string");
        }
    }
}

// The additional results a fresh engine gives an option on the payoff and exercise
std::map<std::string, ext::any> freshAdditionalResults(const ext::shared_ptr<StrikedTypePayoff>& payoff,
                                                       const ext::shared_ptr<Exercise>& exercise,
                                                       const ext::shared_ptr<PricingEngine>& engine)
{
    VanillaOption option(payoff, exercise);
    option.setPricingEngine(engine);
    option.NPV();
    return option.additionalResults();
}

BOOST_AUTO_TEST_CASE(testAnalyticEngineAdditionalResultsMatchAFreshEngine)
{
    BOOST_TEST_MESSAGE("Testing that the analytic European engine's additional results match a fresh engine's...");

    // The engine keeps its last additional results across reset() and writes the next calculation's values into
    // them (#88). Whatever it calculated before, the results must be what a fresh engine gives.
    DayCounter dc = Actual365Fixed();
    Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;

    auto spot = ext::make_shared<SimpleQuote>(100.0);
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(spot), Handle<YieldTermStructure>(flatRate(today, 0.01, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.03, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    Handle<YieldTermStructure> discountCurve(flatRate(today, 0.04, dc));
    auto call = ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0);
    auto put = ext::make_shared<PlainVanillaPayoff>(Option::Put, 90.0);
    auto inOneYear = ext::make_shared<EuropeanExercise>(today + 1 * Years);
    auto inSixMonths = ext::make_shared<EuropeanExercise>(today + 6 * Months);
    auto fresh = [&process](const ext::shared_ptr<StrikedTypePayoff>& payoff, const ext::shared_ptr<Exercise>& exercise)
    { return freshAdditionalResults(payoff, exercise, ext::make_shared<AnalyticEuropeanEngine>(process)); };

    auto engine = ext::make_shared<AnalyticEuropeanEngine>(process);
    VanillaOption option(call, inOneYear);
    option.setPricingEngine(engine);

    // recalculations as the spot moves
    for (Real s : {100.0, 101.0, 99.5, 100.25})
    {
        spot->setValue(s);
        option.NPV();
        checkAdditionalResults(option.additionalResults(), fresh(call, inOneYear),
                               "recalculation at spot " + std::to_string(s));
        BOOST_CHECK_EQUAL(ext::any_cast<Real>(option.additionalResults().at("spot")), s);
    }

    // a calculation without a reset, which writes over the last results
    engine->calculate();
    checkAdditionalResults(dynamic_cast<const Instrument::results&>(*engine->getResults()).additionalResults,
                           fresh(call, inOneYear), "calculation without a reset");

    // a calculation that fails before it writes its additional results, then one that doesn't
    spot->setValue(0.0);
    BOOST_CHECK_THROW(option.NPV(), Error);
    spot->setValue(100.5);
    option.NPV();
    checkAdditionalResults(option.additionalResults(), fresh(call, inOneYear), "after a failed calculation");

    // past the option's expiry, where the engine isn't called, and back
    Settings::instance().evaluationDate() = today + 2 * Years;
    spot->setValue(101.5);
    BOOST_CHECK_EQUAL(option.NPV(), 0.0);
    BOOST_CHECK(option.additionalResults().empty());
    Settings::instance().evaluationDate() = today;
    spot->setValue(98.5);
    option.NPV();
    checkAdditionalResults(option.additionalResults(), fresh(call, inOneYear), "after expiry");

    // two options priced in turn by one engine
    VanillaOption other(put, inSixMonths);
    other.setPricingEngine(engine);
    for (Real s : {102.0, 97.0, 103.0})
    {
        spot->setValue(s);
        option.NPV();
        other.NPV();
        checkAdditionalResults(option.additionalResults(), fresh(call, inOneYear),
                               "the call, sharing its engine, at spot " + std::to_string(s));
        checkAdditionalResults(other.additionalResults(), fresh(put, inSixMonths),
                               "the put, sharing its engine, at spot " + std::to_string(s));
    }

    // an engine that discounts on a curve of its own
    option.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process, discountCurve));
    for (Real s : {104.0, 96.0, 105.0})
    {
        spot->setValue(s);
        option.NPV();
        checkAdditionalResults(
            option.additionalResults(),
            freshAdditionalResults(call, inOneYear, ext::make_shared<AnalyticEuropeanEngine>(process, discountCurve)),
            "discounting on its own curve at spot " + std::to_string(s));
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticEngineAdditionalResultsUnderADerivedEngine)
{
    BOOST_TEST_MESSAGE("Testing the analytic European engine's additional results under a derived engine "
                       "that changes them...");

    // A derived engine can add, rename or replace additional results around the base class's calculate(). The base
    // class writes into its last results only while they hold its own keys and nothing else (#88); otherwise it
    // inserts its results as a fresh engine does. Either way, a change shows only in the calculation that made it.
    class ChangingEngine : public AnalyticEuropeanEngine
    {
      public:
        using AnalyticEuropeanEngine::AnalyticEuropeanEngine;
        int change = 0;
        void calculate() const override
        {
            if (change == 1)
                results_.additionalResults["added before"] = 1.0;
            AnalyticEuropeanEngine::calculate();
            changeAfter(results_.additionalResults, change);
        }
        // what the engine changes after the base class's calculate()
        static void changeAfter(std::map<std::string, ext::any>& results, int change)
        {
            switch (change)
            {
                case 2: // a key after all of the base class's
                    results["zz added after"] = 2.0;
                    break;
                case 3: // a key renamed, in the same place
                    results["vol"] = results.at("volatility");
                    results.erase("volatility");
                    break;
                case 4: // a value that isn't a Real
                    results["spot"] = std::string("replaced");
                    break;
                default:
                    break;
            }
        }
    };

    DayCounter dc = Actual365Fixed();
    Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;

    auto spot = ext::make_shared<SimpleQuote>(100.0);
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(spot), Handle<YieldTermStructure>(flatRate(today, 0.01, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.03, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0);
    auto exercise = ext::make_shared<EuropeanExercise>(today + 1 * Years);
    auto engine = ext::make_shared<ChangingEngine>(process);
    VanillaOption option(payoff, exercise);
    option.setPricingEngine(engine);

    // each change, followed by a calculation without one
    const int changes[] = {0, 1, 0, 2, 0, 3, 0, 4, 0, 0};
    for (Size i = 0; i < std::size(changes); ++i)
    {
        engine->change = changes[i];
        spot->setValue(100.0 + 0.5 * (i + 1));
        option.NPV();
        auto expected = freshAdditionalResults(payoff, exercise, ext::make_shared<AnalyticEuropeanEngine>(process));
        if (changes[i] == 1)
            expected["added before"] = 1.0;
        ChangingEngine::changeAfter(expected, changes[i]);
        checkAdditionalResults(option.additionalResults(), expected,
                               "calculation " + std::to_string(i) + ", change " + std::to_string(changes[i]));
    }
}

BOOST_AUTO_TEST_CASE(testBinomialEvenStepsOnTreesBuiltAroundTheStrike)
{
    BOOST_TEST_MESSAGE("Testing the binomial engine at an even number of steps on trees built around the strike...");

    // Leisen-Reimer and Joshi trees, and their extended versions, take an odd number of steps, one more than an even
    // number given.  The engine's lattice took the number given, so its steps were longer than the tree's and the
    // strike fell beside a node at expiry: at 1,000 steps an at-the-money call was 0.0093 off, where at 1,001 it is
    // 3.8e-7 off.  The lattice now takes the tree's own number of steps, so an even number prices as one more, to the
    // bit, and a lattice given another number of steps than its tree is built for refuses it (#472).
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.02, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const Date expiry = today + 365;
    const struct
    {
        std::string name;
        Option::Type type;
        Real strike;
        ext::shared_ptr<Exercise> exercise;
    } cases[] = {{"European call", Option::Call, 100.0, ext::make_shared<EuropeanExercise>(expiry)},
                 {"European put", Option::Put, 90.0, ext::make_shared<EuropeanExercise>(expiry)},
                 {"American put", Option::Put, 100.0, ext::make_shared<AmericanExercise>(today, expiry)}};

    const auto check = [&](auto tree, const std::string& name)
    {
        using T = typename decltype(tree)::type;
        for (Size steps : {10, 100})
        {
            for (const auto& c : cases)
            {
                BOOST_TEST_CONTEXT(name << " tree, " << steps << " steps, " << c.name << " struck at " << c.strike)
                {
                    VanillaOption even(ext::make_shared<PlainVanillaPayoff>(c.type, c.strike), c.exercise);
                    VanillaOption odd(ext::make_shared<PlainVanillaPayoff>(c.type, c.strike), c.exercise);
                    even.setPricingEngine(ext::make_shared<BinomialVanillaEngine<T>>(process, steps));
                    odd.setPricingEngine(ext::make_shared<BinomialVanillaEngine<T>>(process, steps + 1));
                    BOOST_CHECK_EQUAL(even.NPV(), odd.NPV());
                    BOOST_CHECK_EQUAL(even.delta(), odd.delta());
                    BOOST_CHECK_EQUAL(even.gamma(), odd.gamma());
                    BOOST_CHECK_EQUAL(even.theta(), odd.theta());
                }
            }
        }
    };
    check(std::type_identity<LeisenReimer>(), "Leisen-Reimer");
    check(std::type_identity<Joshi4>(), "Joshi");
    check(std::type_identity<ExtendedLeisenReimer>(), "extended Leisen-Reimer");
    check(std::type_identity<ExtendedJoshi4>(), "extended Joshi");

    const auto lattice = [&](auto tree, Size treeSteps, Size latticeSteps)
    {
        using T = typename decltype(tree)::type;
        const BlackScholesLattice<T> built(ext::make_shared<T>(process, 1.0, treeSteps, 100.0), 0.05, 1.0,
                                           latticeSteps);
        return built.size(latticeSteps);
    };
    BOOST_CHECK_EXCEPTION(lattice(std::type_identity<LeisenReimer>(), 100, 100), Error,
                          ExpectedErrorMessage("the lattice is given 100 steps, but its tree is built for 101"));
    BOOST_CHECK_EXCEPTION(lattice(std::type_identity<CoxRossRubinstein>(), 100, 99), Error,
                          ExpectedErrorMessage("the lattice is given 99 steps, but its tree is built for 100"));
    BOOST_CHECK_EQUAL(lattice(std::type_identity<LeisenReimer>(), 100, 101), 102U);
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
