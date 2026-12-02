/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2005, 2008 Klaus Spanderen
 Copyright (C) 2007 StatPro Italia srl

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
#include <ql/instruments/europeanoption.hpp>
#include <ql/math/optimization/levenbergmarquardt.hpp>
#include <ql/models/equity/batesmodel.hpp>
#include <ql/models/equity/hestonmodelhelper.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/batesengine.hpp>
#include <ql/pricingengines/vanilla/fdbatesvanillaengine.hpp>
#include <ql/pricingengines/vanilla/jumpdiffusionengine.hpp>
#include <ql/pricingengines/vanilla/mceuropeanhestonengine.hpp>
#include <ql/processes/batesprocess.hpp>
#include <ql/processes/merton76process.hpp>
#include <ql/quotes/simplequote.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/termstructures/yield/zerocurve.hpp>
#include <ql/time/calendars/target.hpp>
#include <ql/time/daycounters/actualactual.hpp>
#include <ql/time/period.hpp>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(BatesModelTests)

Real getCalibrationError(std::vector<ext::shared_ptr<BlackCalibrationHelper>>& options)
{
    Real sse = 0;
    for (auto& option : options)
    {
        const Real diff = option->calibrationError() * 100.0;
        sse += diff * diff;
    }
    return sse;
}

struct HestonModelData
{
    const char* const name;
    Real v0;
    Real kappa;
    Real theta;
    Real sigma;
    Real rho;
    Real r;
    Real q;
};

HestonModelData hestonModels[] = {
    // ADI finite difference schemes for option pricing in the
    // Heston model with correlation, K.J. in t'Hout and S. Foulon,
    {"'t Hout case 1", 0.04, 1.5, 0.04, 0.3, -0.9, 0.025, 0.0},
    // Efficient numerical methods for pricing American options under
    // stochastic volatility, Samuli Ikonen and Jari Toivanen,
    {"Ikonen-Toivanen", 0.0625, 5, 0.16, 0.9, 0.1, 0.1, 0.0},
    // Not-so-complex logarithms in the Heston model,
    // Christian Kahl and Peter Jäckel
    {"Kahl-Jaeckel", 0.16, 1.0, 0.16, 2.0, -0.8, 0.0, 0.0},
    // self defined test cases
    {"Equity case", 0.07, 2.0, 0.04, 0.55, -0.8, 0.03, 0.035},
};


BOOST_AUTO_TEST_CASE(testAnalyticVsBlack)
{

    BOOST_TEST_MESSAGE("Testing analytic Bates engine against Black formula...");

    Date settlementDate = Date::todaysDate();
    Settings::instance().evaluationDate() = settlementDate;

    DayCounter dayCounter = ActualActual(ActualActual::ISDA);
    Date exerciseDate = settlementDate + 6 * Months;

    ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(Option::Put, 30));
    ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exerciseDate));

    Handle<YieldTermStructure> riskFreeTS(flatRate(0.1, dayCounter));
    Handle<YieldTermStructure> dividendTS(flatRate(0.04, dayCounter));
    Handle<Quote> s0(ext::shared_ptr<Quote>(new SimpleQuote(32.0)));

    Real yearFraction = dayCounter.yearFraction(settlementDate, exerciseDate);
    Real forwardPrice = s0->value() * std::exp((0.1 - 0.04) * yearFraction);
    Real expected = blackFormula(payoff->optionType(), payoff->strike(), forwardPrice, std::sqrt(0.05 * yearFraction)) *
                    std::exp(-0.1 * yearFraction);
    const Real v0 = 0.05;
    const Real kappa = 5.0;
    const Real theta = 0.05;
    const Real sigma = 1.0e-4;
    const Real rho = 0.0;
    const Real lambda = 0.0001;
    const Real nu = 0.0;
    const Real delta = 0.0001;

    VanillaOption option(payoff, exercise);

    ext::shared_ptr<BatesProcess> process(
        new BatesProcess(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho, lambda, nu, delta));

    ext::shared_ptr<PricingEngine> engine(new BatesEngine(ext::make_shared<BatesModel>(process), 64));

    option.setPricingEngine(engine);
    Real calculated = option.NPV();

    Real tolerance = 2.0e-7;
    Real error = std::fabs(calculated - expected);
    if (error > tolerance)
    {
        BOOST_ERROR("failed to reproduce Black price with BatesEngine"
                    << std::fixed << "\n    calculated: " << calculated << "\n    expected:   " << expected
                    << std::scientific << "\n    error:      " << error);
    }

    engine = ext::shared_ptr<PricingEngine>(
        new BatesDetJumpEngine(ext::make_shared<BatesDetJumpModel>(process, 1.0, 0.0001), 64));

    option.setPricingEngine(engine);
    calculated = option.NPV();

    error = std::fabs(calculated - expected);
    if (error > tolerance)
    {
        BOOST_ERROR("failed to reproduce Black price with "
                    "BatesDetJumpEngine"
                    << std::fixed << "\n    calculated: " << calculated << "\n    expected:   " << expected
                    << std::scientific << "\n    error:      " << error);
    }

    engine = ext::shared_ptr<PricingEngine>(
        new BatesDoubleExpEngine(ext::make_shared<BatesDoubleExpModel>(process, 0.0001, 0.0001, 0.0001), 64));

    option.setPricingEngine(engine);
    calculated = option.NPV();

    error = std::fabs(calculated - expected);
    if (error > tolerance)
    {
        BOOST_ERROR("failed to reproduce Black price with BatesDoubleExpEngine"
                    << std::fixed << "\n    calculated: " << calculated << "\n    expected:   " << expected
                    << std::scientific << "\n    error:      " << error);
    }

    engine = ext::shared_ptr<PricingEngine>(
        new BatesDoubleExpDetJumpEngine(ext::make_shared<BatesDoubleExpDetJumpModel>(

                                            process, 0.0001, 0.0001, 0.0001, 0.5, 1.0, 0.0001),
                                        64));

    option.setPricingEngine(engine);
    calculated = option.NPV();

    error = std::fabs(calculated - expected);
    if (error > tolerance)
    {
        BOOST_ERROR("failed to reproduce Black price with "
                    "BatesDoubleExpDetJumpEngine"
                    << std::fixed << "\n    calculated: " << calculated << "\n    expected:   " << expected
                    << std::scientific << "\n    error:      " << error);
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticAndMcVsJumpDiffusion)
{

    BOOST_TEST_MESSAGE("Testing analytic Bates engine against Merton-76 engine...");

    Date settlementDate = Date::todaysDate();
    Settings::instance().evaluationDate() = settlementDate;

    DayCounter dayCounter = ActualActual(ActualActual::ISDA);

    ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(Option::Put, 95));

    Handle<YieldTermStructure> riskFreeTS(flatRate(0.1, dayCounter));
    Handle<YieldTermStructure> dividendTS(flatRate(0.04, dayCounter));
    Handle<Quote> s0(ext::shared_ptr<Quote>(new SimpleQuote(100)));

    Real v0 = 0.0433;
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(std::sqrt(v0)));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(settlementDate, vol, dayCounter);

    const Real kappa = 0.5;
    const Real theta = v0;
    const Real sigma = 1.0e-4;
    const Real rho = 0.0;

    ext::shared_ptr<SimpleQuote> jumpIntensity(new SimpleQuote(2));
    ext::shared_ptr<SimpleQuote> meanLogJump(new SimpleQuote(-0.2));
    ext::shared_ptr<SimpleQuote> jumpVol(new SimpleQuote(0.2));

    ext::shared_ptr<BatesProcess> batesProcess(new BatesProcess(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma,
                                                                rho, jumpIntensity->value(), meanLogJump->value(),
                                                                jumpVol->value()));

    ext::shared_ptr<Merton76Process> mertonProcess(
        new Merton76Process(s0, dividendTS, riskFreeTS, Handle<BlackVolTermStructure>(volTS),
                            Handle<Quote>(jumpIntensity), Handle<Quote>(meanLogJump), Handle<Quote>(jumpVol)));

    ext::shared_ptr<PricingEngine> batesEngine(new BatesEngine(ext::make_shared<BatesModel>(batesProcess), 160));

    const Real mcTol = 0.1;
    ext::shared_ptr<PricingEngine> mcBatesEngine = MakeMCEuropeanHestonEngine<PseudoRandom>(batesProcess)
                                                       .withStepsPerYear(2)
                                                       .withAntitheticVariate()
                                                       .withAbsoluteTolerance(mcTol)
                                                       .withSeed(1234);

    ext::shared_ptr<PricingEngine> mertonEngine(new JumpDiffusionEngine(mertonProcess, 1e-10, 1000));

    for (Integer i = 1; i <= 5; i += 2)
    {
        Date exerciseDate = settlementDate + i * Years;
        ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exerciseDate));

        VanillaOption batesOption(payoff, exercise);

        batesOption.setPricingEngine(batesEngine);
        Real calculated = batesOption.NPV();

        batesOption.setPricingEngine(mcBatesEngine);
        Real mcCalculated = batesOption.NPV();

        EuropeanOption mertonOption(payoff, exercise);
        mertonOption.setPricingEngine(mertonEngine);
        Real expected = mertonOption.NPV();

        Real tolerance = 2e-8;
        Real relError = std::fabs(calculated - expected) / expected;
        if (relError > tolerance)
        {
            BOOST_FAIL("failed to reproduce Merton76 price with semi "
                       "analytic BatesEngine"
                       << std::fixed << std::setprecision(8) << "\n    calculated: " << calculated
                       << "\n    expected:   " << expected << "\n    rel. error: " << relError
                       << "\n    tolerance:  " << tolerance);
        }

        Real mcError = std::fabs(expected - mcCalculated);
        if (mcError > 3 * mcTol)
        {
            BOOST_FAIL("failed to reproduce Merton76 price with Monte-Carlo "
                       "BatesEngine"
                       << std::fixed << std::setprecision(8) << "\n    calculated: " << mcCalculated
                       << "\n    expected:   " << expected << "\n    error: " << mcError
                       << "\n    tolerance:  " << mcTol);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticVsMCPricing)
{
    BOOST_TEST_MESSAGE("Testing analytic Bates engine against Monte-Carlo "
                       "engine...");

    Date settlementDate(30, March, 2007);
    Settings::instance().evaluationDate() = settlementDate;

    DayCounter dayCounter = ActualActual(ActualActual::ISDA);
    Date exerciseDate(30, March, 2012);

    ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(Option::Put, 100));
    ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exerciseDate));


    for (auto& hestonModel : hestonModels)
    {
        Handle<YieldTermStructure> riskFreeTS(flatRate(hestonModel.r, dayCounter));
        Handle<YieldTermStructure> dividendTS(flatRate(hestonModel.q, dayCounter));
        Handle<Quote> s0(ext::shared_ptr<Quote>(new SimpleQuote(100)));

        ext::shared_ptr<BatesProcess> batesProcess(
            new BatesProcess(riskFreeTS, dividendTS, s0, hestonModel.v0, hestonModel.kappa, hestonModel.theta,
                             hestonModel.sigma, hestonModel.rho, 2.0, -0.2, 0.1));

        const Real mcTolerance = 0.5;
        ext::shared_ptr<PricingEngine> mcEngine = MakeMCEuropeanHestonEngine<PseudoRandom>(batesProcess)
                                                      .withStepsPerYear(20)
                                                      .withAntitheticVariate()
                                                      .withAbsoluteTolerance(mcTolerance)
                                                      .withSeed(1234);

        ext::shared_ptr<BatesModel> batesModel(new BatesModel(batesProcess));

        ext::shared_ptr<PricingEngine> fdEngine(new FdBatesVanillaEngine(batesModel, 50, 100, 30));

        ext::shared_ptr<PricingEngine> analyticEngine(new BatesEngine(batesModel, 160));

        VanillaOption option(payoff, exercise);

        option.setPricingEngine(mcEngine);
        const Real calculated = option.NPV();

        option.setPricingEngine(analyticEngine);
        const Real expected = option.NPV();

        option.setPricingEngine(fdEngine);
        const Real fdCalculated = option.NPV();

        const Real mcError = std::fabs(calculated - expected);
        if (mcError > 3 * mcTolerance)
        {
            BOOST_FAIL("failed to reproduce Monte-Carlo price for BatesEngine"
                       << "\n    parameter:  " << hestonModel.name << std::fixed << std::setprecision(8)
                       << "\n    calculated: " << calculated << "\n    expected:   " << expected
                       << "\n    error: " << mcError << "\n    tolerance:  " << mcTolerance);
        }
        const Real fdTolerance = 0.2;
        const Real fdError = std::fabs(fdCalculated - expected);
        if (fdError > fdTolerance)
        {
            BOOST_FAIL("failed to reproduce PIDE price for BatesEngine"
                       << "\n    parameter:  " << hestonModel.name << std::fixed << std::setprecision(8)
                       << "\n    calculated: " << fdCalculated << "\n    expected:   " << expected
                       << "\n    error: " << fdError << "\n    tolerance:  " << fdTolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testDAXCalibration)
{
    /* this example is taken from A. Sepp
       Pricing European-Style Options under Jump Diffusion Processes
       with Stochstic Volatility: Applications of Fourier Transform
       http://math.ut.ee/~spartak/papers/stochjumpvols.pdf
    */

    BOOST_TEST_MESSAGE("Testing Bates model calibration using DAX volatility data...");

    Date settlementDate(5, July, 2002);
    Settings::instance().evaluationDate() = settlementDate;

    DayCounter dayCounter = Actual365Fixed();
    Calendar calendar = TARGET();

    Integer t[] = {13, 41, 75, 165, 256, 345, 524, 703};
    Rate r[] = {0.0357, 0.0349, 0.0341, 0.0355, 0.0359, 0.0368, 0.0386, 0.0401};

    std::vector<Date> dates;
    std::vector<Rate> rates;
    dates.push_back(settlementDate);
    rates.push_back(0.0357);
    for (Size i = 0; i < 8; ++i)
    {
        dates.push_back(settlementDate + t[i]);
        rates.push_back(r[i]);
    }
    Handle<YieldTermStructure> riskFreeTS(ext::shared_ptr<YieldTermStructure>(new ZeroCurve(dates, rates, dayCounter)));

    Handle<YieldTermStructure> dividendTS(flatRate(settlementDate, 0.0, dayCounter));

    Volatility v[] = {0.6625, 0.4875, 0.4204, 0.3667, 0.3431, 0.3267, 0.3121, 0.3121, 0.6007, 0.4543, 0.3967, 0.3511,
                      0.3279, 0.3154, 0.2984, 0.2921, 0.5084, 0.4221, 0.3718, 0.3327, 0.3155, 0.3027, 0.2919, 0.2889,
                      0.4541, 0.3869, 0.3492, 0.3149, 0.2963, 0.2926, 0.2819, 0.2800, 0.4060, 0.3607, 0.3330, 0.2999,
                      0.2887, 0.2811, 0.2751, 0.2775, 0.3726, 0.3396, 0.3108, 0.2781, 0.2788, 0.2722, 0.2661, 0.2686,
                      0.3550, 0.3277, 0.3012, 0.2781, 0.2781, 0.2661, 0.2661, 0.2681, 0.3428, 0.3209, 0.2958, 0.2740,
                      0.2688, 0.2627, 0.2580, 0.2620, 0.3302, 0.3062, 0.2799, 0.2631, 0.2573, 0.2533, 0.2504, 0.2544,
                      0.3343, 0.2959, 0.2705, 0.2540, 0.2504, 0.2464, 0.2448, 0.2462, 0.3460, 0.2845, 0.2624, 0.2463,
                      0.2425, 0.2385, 0.2373, 0.2422, 0.3857, 0.2860, 0.2578, 0.2399, 0.2357, 0.2327, 0.2312, 0.2351,
                      0.3976, 0.2860, 0.2607, 0.2356, 0.2297, 0.2268, 0.2241, 0.2320};

    Handle<Quote> s0(ext::shared_ptr<Quote>(new SimpleQuote(4468.17)));
    Real strike[] = {3400, 3600, 3800, 4000, 4200, 4400, 4500, 4600, 4800, 5000, 5200, 5400, 5600};


    Real v0 = 0.0433;
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(std::sqrt(v0)));

    const Real kappa = 1.0;
    const Real theta = v0;
    const Real sigma = 1.0;
    const Real rho = 0.0;
    const Real lambda = 1.1098;
    const Real nu = -0.1285;
    const Real delta = 0.1702;

    ext::shared_ptr<BatesProcess> process(
        new BatesProcess(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho, lambda, nu, delta));

    ext::shared_ptr<BatesModel> batesModel(new BatesModel(process));

    ext::shared_ptr<PricingEngine> batesEngine(new BatesEngine(batesModel, 64));

    std::vector<ext::shared_ptr<BlackCalibrationHelper>> options;

    for (Size s = 0; s < 13; ++s)
    {
        for (Size m = 0; m < 8; ++m)
        {
            Handle<Quote> vol(ext::shared_ptr<Quote>(new SimpleQuote(v[s * 8 + m])));

            Period maturity((int)((t[m] + 3) / 7.), Weeks); // round to weeks

            // this is the calibration helper for the bates models
            options.push_back(ext::shared_ptr<BlackCalibrationHelper>(
                new HestonModelHelper(maturity, calendar, s0->value(), strike[s], vol, riskFreeTS, dividendTS,
                                      BlackCalibrationHelper::ImpliedVolError)));
            options.back()->setPricingEngine(batesEngine);
        }
    }

    // check calibration engine
    LevenbergMarquardt om;
    batesModel->calibrate(std::vector<ext::shared_ptr<CalibrationHelper>>(options.begin(), options.end()), om,
                          EndCriteria(400, 40, 1.0e-8, 1.0e-8, 1.0e-8));

    Real expected = 36.6;
    Real calculated = getCalibrationError(options);

    if (std::fabs(calculated - expected) > 2.5)
        BOOST_ERROR("failed to calibrate the bates model" << "\n    calculated: " << calculated
                                                          << "\n    expected:   " << expected);

    // check pricing of derived engines
    std::vector<ext::shared_ptr<PricingEngine>> pricingEngines;

    process = ext::make_shared<BatesProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho, 1.0, -0.1, 0.1);

    pricingEngines.push_back(
        ext::shared_ptr<PricingEngine>(new BatesDetJumpEngine(ext::make_shared<BatesDetJumpModel>(process), 64)));

    ext::shared_ptr<HestonProcess> hestonProcess(
        new HestonProcess(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho));

    pricingEngines.push_back(ext::shared_ptr<PricingEngine>(
        new BatesDoubleExpEngine(ext::make_shared<BatesDoubleExpModel>(hestonProcess, 1.0), 64)));

    pricingEngines.push_back(ext::shared_ptr<PricingEngine>(
        new BatesDoubleExpDetJumpEngine(ext::make_shared<BatesDoubleExpDetJumpModel>(hestonProcess, 1.0), 64)));

    // The calibration errors, sums of squared differences in implied volatility, on accurate prices: Gatheral's form
    // on Gauss-Lobatto at 1e-12 and AndersenPiterbarg's on 144 Gauss-Laguerre nodes give 5897.056, 5499.522 and
    // 6498.126, and agree to 1e-6. Until #378 these engines took Gatheral's form on the 64 nodes below, and the values
    // expected here were theirs, 5896.37, 5499.29 and 6497.89, up to 0.69 below. They take AndersenPiterbarg's form
    // now, which gives 5897.04, 5499.52 and 6498.12.
    Real expectedValues[] = {5897.06, 5499.52, 6498.13};

    Real tolerance = 0.1;
    for (Size i = 0; i < pricingEngines.size(); ++i)
    {
        for (auto& option : options)
        {
            option->setPricingEngine(pricingEngines[i]);
        }

        Real calculated = std::fabs(getCalibrationError(options));
        if (std::fabs(calculated - expectedValues[i]) > tolerance)
            BOOST_ERROR("failed to calculated prices for derived Bates models"
                        << "\n    calculated: " << calculated << "\n    expected:   " << expectedValues[i]);
    }
}

BOOST_AUTO_TEST_CASE(testSmallVolOfVolAndKappa)
{
    BOOST_TEST_MESSAGE("Testing the Bates engine at a small vol of vol and a small kappa...");

    // BatesEngine took AnalyticHestonEngine's Gatheral form until #378, which at sigma <= 1e-5 took a small-sigma
    // branch that holds only where sigma phi is small against kappa. At kappa 1e-7 and v0 < theta / 2 its integrand
    // grew instead of decaying: the one-month call below came back at 6.2e106, and the one-year call at NaN (#349). It
    // takes AndersenPiterbarg's form now, on the same characteristic function. With jumps at an intensity of 1e-12 the
    // model is Heston's to well within the tolerance, and the expected values are Heston's calls, priced from psi in
    // Albrecher et al.'s form on Lewis's integral in 40-digit arithmetic.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const auto engine = ext::make_shared<BatesEngine>(ext::make_shared<BatesModel>(
        ext::make_shared<BatesProcess>(rTS, qTS, s0, 0.01, 1e-7, 0.04, 1e-5, 0.0, 1e-12, 0.0, 1e-6)));

    for (const auto& [tenor, expected] :
         {std::pair{Period(1, Months), 20.11485926350989613}, {Period(1, Years), 21.391004252763103911}})
    {
        BOOST_TEST_CONTEXT(tenor)
        {
            VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 80.0),
                                 ext::make_shared<EuropeanExercise>(today + tenor));
            option.setPricingEngine(engine);
            BOOST_CHECK_SMALL(option.NPV() - expected, 1e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testDetJumpEnginesAtTheAverageIntensity)
{
    BOOST_TEST_MESSAGE("Testing the deterministic-intensity Bates engines at the average intensity...");

    // The DetJump models' jump intensity starts at lambda and tends to thetaLambda at the rate kappaLambda. The add-on
    // term is linear in the intensity, so each DetJump engine's call equals its constant-intensity engine's at the
    // intensity's average over the option's life, thetaLambda + (lambda - thetaLambda) (1 - e^{-y}) / y with
    // y = kappaLambda T. The engines took that average from (y - 1 + e^{-y}) / y and (1 - e^{-y}) / y, differences of
    // exponentials divided by y, so at small kappaLambda the calls came back up to 1.4e-4 off, at kappaLambda 1e-12
    // over a month, where thetaLambda = lambda leaves the intensity at lambda (#367). At thetaLambda = lambda the
    // average is lambda whatever the decay, so the rows at thetaLambda 0.25 and kappaLambda 1 check that the engines
    // take the average.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const auto hestonProcess = ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.04, 1.5, 0.04, 0.3, -0.5);
    const auto batesProcess = [&](Real intensity)
    { return ext::make_shared<BatesProcess>(rTS, qTS, s0, 0.04, 1.5, 0.04, 0.3, -0.5, intensity, -0.1, 0.1); };
    const Real lambda = 1.0;

    for (const auto& [thetaLambda, kappaLambda] :
         {std::pair{1.0, 1e-12}, {1.0, 1e-10}, {1.0, 1e-8}, {0.25, 1e-12}, {0.25, 1.0}})
    {
        for (const Period& tenor : {Period(1, Months), Period(1, Years)})
        {
            const Date maturity = today + tenor;
            const Real y = kappaLambda * hestonProcess->time(maturity);
            const Real average = thetaLambda + (lambda - thetaLambda) * (-std::expm1(-y) / y);
            const auto bates = ext::make_shared<BatesEngine>(ext::make_shared<BatesModel>(batesProcess(average)), 192);
            const auto batesDetJump = ext::make_shared<BatesDetJumpEngine>(
                ext::make_shared<BatesDetJumpModel>(batesProcess(lambda), kappaLambda, thetaLambda), 192);
            const auto doubleExp = ext::make_shared<BatesDoubleExpEngine>(
                ext::make_shared<BatesDoubleExpModel>(hestonProcess, average, 0.1, 0.1, 0.5), 192);
            const auto doubleExpDetJump = ext::make_shared<BatesDoubleExpDetJumpEngine>(
                ext::make_shared<BatesDoubleExpDetJumpModel>(hestonProcess, lambda, 0.1, 0.1, 0.5, kappaLambda,
                                                             thetaLambda),
                192);
            for (Real strike : {80.0, 100.0, 120.0})
            {
                BOOST_TEST_CONTEXT("thetaLambda " << thetaLambda << ", kappaLambda " << kappaLambda << ", " << tenor
                                                  << ", strike " << strike)
                {
                    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike),
                                         ext::make_shared<EuropeanExercise>(maturity));
                    option.setPricingEngine(bates);
                    const Real expected = option.NPV();
                    option.setPricingEngine(batesDetJump);
                    BOOST_CHECK_SMALL(option.NPV() - expected, 1e-12);
                    option.setPricingEngine(doubleExp);
                    const Real expectedDoubleExp = option.NPV();
                    option.setPricingEngine(doubleExpDetJump);
                    BOOST_CHECK_SMALL(option.NPV() - expectedDoubleExp, 1e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testDefaultEnginesNearAMomentExplosion)
{
    BOOST_TEST_MESSAGE("Testing the Bates engines' defaults near a moment explosion...");

    // At a vol of vol of 3 the moments of order above 1.0044 (kappa 0.1, rho 0.7) and 1.00098 (kappa 0.001, rho 0.9)
    // explode within three years, so Heston's characteristic function is singular just past Im z = -1, where
    // Gatheral's form takes P1. The four engines' defaults took that form on 144 Gauss-Laguerre nodes, and the
    // three-year calls at the forward below came back 0.253 and 0.889 to 0.891 low (#378). They take
    // AndersenPiterbarg's form now, on Lewis's line, Im z = -1/2, and are within 1e-6 and 6e-5 of the expected values,
    // the rule's own error: at 192 nodes they are within 9e-8 and 1.5e-5. The expected values are Lewis's integral,
    // with Heston's characteristic function in Albrecher et al.'s form times the jumps', in 40-digit arithmetic.
    const Date today(15, May, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.005, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.03, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const Date maturity = today + 1095;
    const Real forward = s0->value() * qTS->discount(maturity) / rTS->discount(maturity);
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, forward),
                         ext::make_shared<EuropeanExercise>(maturity));

    const struct
    {
        Real kappa, rho, tolerance;
        Real expected[4];
    } rows[] = {{0.1, 0.7, 1e-5, {7.6603866172490332, 5.6530870446299991, 7.2554784057220975, 5.2534359752301565}},
                {0.001, 0.9, 1e-4, {7.3993777604395219, 5.3206061564813672, 6.9485358112518590, 4.8449217659449025}}};
    for (const auto& row : rows)
    {
        const auto batesProcess =
            ext::make_shared<BatesProcess>(rTS, qTS, s0, 0.04, row.kappa, 0.04, 3.0, row.rho, 0.5, -0.1, 0.1);
        const auto hestonProcess = ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.04, row.kappa, 0.04, 3.0, row.rho);
        const std::pair<std::string, ext::shared_ptr<PricingEngine>> engines[] = {
            {"BatesEngine", ext::make_shared<BatesEngine>(ext::make_shared<BatesModel>(batesProcess))},
            {"BatesDetJumpEngine",
             ext::make_shared<BatesDetJumpEngine>(ext::make_shared<BatesDetJumpModel>(batesProcess, 1.0, 0.1))},
            {"BatesDoubleExpEngine", ext::make_shared<BatesDoubleExpEngine>(
                                         ext::make_shared<BatesDoubleExpModel>(hestonProcess, 0.5, 0.1, 0.1, 0.5))},
            {"BatesDoubleExpDetJumpEngine",
             ext::make_shared<BatesDoubleExpDetJumpEngine>(
                 ext::make_shared<BatesDoubleExpDetJumpModel>(hestonProcess, 0.5, 0.1, 0.1, 0.5, 1.0, 0.1))}};
        for (Size i = 0; i < 4; ++i)
        {
            BOOST_TEST_CONTEXT(engines[i].first << ", kappa " << row.kappa << ", rho " << row.rho)
            {
                option.setPricingEngine(engines[i].second);
                BOOST_CHECK_SMALL(option.NPV() - row.expected[i], row.tolerance);
            }
        }
    }
}

// an engine with its add-on terms, protected, made public
template <class Engine>
struct ExposedAddOnTerms : Engine
{
    using Engine::Engine;
    using Engine::addOnTerm;
    using Engine::complexAddOnTerm;
};

BOOST_AUTO_TEST_CASE(testComplexAddOnTermsMatchTheAddOnTerms)
{
    BOOST_TEST_MESSAGE("Testing the Bates engines' add-on terms at complex arguments...");

    // Gatheral's form takes each engine's add-on term through addOnTerm(phi, t, j), the term at z = phi - i for j = 1
    // and at z = phi for j = 2, and AndersenPiterbarg's takes it at any complex z through complexAddOnTerm (#378). The
    // two are written apart, so this checks that they agree.
    const Date today(15, May, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.005, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.03, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const auto batesProcess = ext::make_shared<BatesProcess>(rTS, qTS, s0, 0.04, 1.5, 0.04, 0.3, -0.5, 0.5, -0.1, 0.1);
    const auto hestonProcess = ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.04, 1.5, 0.04, 0.3, -0.5);

    const auto check = [](const auto& engine, const std::string& name)
    {
        for (Time t : {1.0 / 12, 1.0, 3.0})
        {
            BOOST_TEST_CONTEXT(name << ", t " << t)
            {
                const auto term = engine->complexAddOnTerm(t);
                BOOST_REQUIRE(term);
                for (Real phi : {0.3, 1.7, 7.5, 40.3})
                {
                    const std::complex<Real> atPhiLessI = engine->addOnTerm(phi, t, 1);
                    const std::complex<Real> atPhi = engine->addOnTerm(phi, t, 2);
                    BOOST_CHECK_SMALL(std::abs(term(std::complex<Real>(phi, -1.0)) - atPhiLessI),
                                      1e-14 * std::abs(atPhiLessI));
                    BOOST_CHECK_SMALL(std::abs(term(std::complex<Real>(phi, 0.0)) - atPhi), 1e-14 * std::abs(atPhi));
                }
            }
        }
    };
    check(ext::make_shared<ExposedAddOnTerms<BatesEngine>>(ext::make_shared<BatesModel>(batesProcess)), "BatesEngine");
    check(ext::make_shared<ExposedAddOnTerms<BatesDetJumpEngine>>(
              ext::make_shared<BatesDetJumpModel>(batesProcess, 1.0, 0.1)),
          "BatesDetJumpEngine");
    check(ext::make_shared<ExposedAddOnTerms<BatesDoubleExpEngine>>(
              ext::make_shared<BatesDoubleExpModel>(hestonProcess, 0.5, 0.1, 0.1, 0.5)),
          "BatesDoubleExpEngine");
    check(ext::make_shared<ExposedAddOnTerms<BatesDoubleExpDetJumpEngine>>(
              ext::make_shared<BatesDoubleExpDetJumpModel>(hestonProcess, 0.5, 0.1, 0.1, 0.5, 1.0, 0.1)),
          "BatesDoubleExpDetJumpEngine");
}

// a BatesEngine whose addOnTerm gives no jumps on the lines it changes, and whose complexAddOnTerm is BatesEngine's
template <bool changesItsFirstLine, bool changesItsSecondLine>
struct BatesEngineChangingAddOnTermAlone : BatesEngine
{
    using BatesEngine::BatesEngine;

  protected:
    std::complex<Real> addOnTerm(Real phi, Time t, Size j) const override
    {
        if ((j == 1) ? changesItsFirstLine : changesItsSecondLine)
            return 0.0;
        return BatesEngine::addOnTerm(phi, t, j);
    }
};

BOOST_AUTO_TEST_CASE(testAnEngineChangingAddOnTermAloneIsRefused)
{
    BOOST_TEST_MESSAGE(
        "Testing that a Bates engine changing addOnTerm alone is refused on AndersenPiterbarg's form...");
    // A class derived from BatesEngine that changes addOnTerm and not complexAddOnTerm would price on its default,
    // AndersenPiterbarg's form, on BatesEngine's jumps. So AP_Helper refuses it where the two disagree, at z = 1 - i
    // for the first line or z = 1 for the second (#378). Its relative-tolerance constructor, on Gatheral's form, takes
    // its addOnTerm, as it did.
    const Date today(15, May, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const auto batesModel = ext::make_shared<BatesModel>(
        ext::make_shared<BatesProcess>(rTS, qTS, s0, 0.04, 1.5, 0.04, 0.3, -0.5, 0.5, -0.1, 0.1));
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                         ext::make_shared<EuropeanExercise>(today + Period(1, Years)));

    const ExpectedErrorMessage refusal("complexAddOnTerm disagrees with addOnTerm");
    option.setPricingEngine(ext::make_shared<BatesEngineChangingAddOnTermAlone<true, true>>(batesModel));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, refusal);
    option.setPricingEngine(ext::make_shared<BatesEngineChangingAddOnTermAlone<true, false>>(batesModel));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, refusal);
    option.setPricingEngine(ext::make_shared<BatesEngineChangingAddOnTermAlone<false, true>>(batesModel));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, refusal);

    // with no jumps on either line, Gatheral's form prices it as Heston's
    option.setPricingEngine(ext::make_shared<BatesEngineChangingAddOnTermAlone<true, true>>(batesModel, 1e-10, 100000));
    const Real withoutJumps = option.NPV();
    option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.04, 1.5, 0.04, 0.3, -0.5)),
        AnalyticHestonEngine::Gatheral, AnalyticHestonEngine::Integration::gaussLobatto(1e-10, Null<Real>(), 100000)));
    BOOST_CHECK_SMALL(withoutJumps - option.NPV(), 1e-12);
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
