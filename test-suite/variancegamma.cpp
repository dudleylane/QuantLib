/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
Copyright (C) 2010 Adrian O' Neill
Copyright (C) 2018 Roy Zywina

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
#include <ql/experimental/variancegamma/analyticvariancegammaengine.hpp>
#include <ql/experimental/variancegamma/fftvariancegammaengine.hpp>
#include <ql/instruments/europeanoption.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/time/daycounters/thirty360.hpp>
#include <ql/utilities/dataformatters.hpp>
#include <map>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(VarianceGammaTests)

#undef REPORT_FAILURE
#define REPORT_FAILURE(greekName, payoff, exercise, s, q, r, today, sigma, nu, theta, expected, calculated, error, \
                       tolerance)                                                                                  \
    BOOST_FAIL(exerciseTypeToString(exercise)                                                                      \
               << " " << payoff->optionType() << " option with " << payoffTypeToString(payoff) << " payoff:\n"     \
               << "    underlying value: " << s << "\n"                                                            \
               << "    strike:           " << payoff->strike() << "\n"                                             \
               << "    dividend yield:   " << io::rate(q) << "\n"                                                  \
               << "    risk-free rate:   " << io::rate(r) << "\n"                                                  \
               << "    reference date:   " << today << "\n"                                                        \
               << "    maturity:         " << exercise->lastDate() << "\n"                                         \
               << "    sigma:            " << sigma << "\n"                                                        \
               << "    nu:               " << nu << "\n"                                                           \
               << "    theta:            " << theta << "\n\n"                                                      \
               << "    expected   " << greekName << ": " << expected << "\n"                                       \
               << "    calculated " << greekName << ": " << calculated << "\n"                                     \
               << "    error:            " << error << "\n"                                                        \
               << "    tolerance:        " << tolerance);

struct VarianceGammaProcessData
{
    Real s; // spot
    Rate q; // dividend
    Rate r; // risk-free rate
    Real sigma;
    Real nu;
    Real theta;
};

struct VarianceGammaOptionData
{
    Option::Type type;
    Real strike;
    Time t; // time to maturity
};


BOOST_AUTO_TEST_CASE(testVarianceGamma)
{

    BOOST_TEST_MESSAGE("Testing variance-gamma model for European options...");

    VarianceGammaProcessData processes[] = {//    spot,    q,    r,sigma,   nu, theta
                                            {6000, 0.00, 0.05, 0.20, 0.05, -0.50},
                                            {6000, 0.02, 0.05, 0.15, 0.01, -0.50}};

    VarianceGammaOptionData options[] = {
        //            type,strike,  t
        {Option::Call, 5550, 1.0}, {Option::Call, 5600, 1.0}, {Option::Call, 5650, 1.0}, {Option::Call, 5700, 1.0},
        {Option::Call, 5750, 1.0}, {Option::Call, 5800, 1.0}, {Option::Call, 5850, 1.0}, {Option::Call, 5900, 1.0},
        {Option::Call, 5950, 1.0}, {Option::Call, 6000, 1.0}, {Option::Call, 6050, 1.0}, {Option::Call, 6100, 1.0},
        {Option::Call, 6150, 1.0}, {Option::Call, 6200, 1.0}, {Option::Call, 6250, 1.0}, {Option::Call, 6300, 1.0},
        {Option::Call, 6350, 1.0}, {Option::Call, 6400, 1.0}, {Option::Call, 6450, 1.0}, {Option::Call, 6500, 1.0},
        {Option::Call, 6550, 1.0}, {Option::Put, 5550, 1.0}};

    Real results[std::size(processes)][std::size(options)] = {
        {955.1637, 922.7529, 890.9872, 859.8739, 829.4197, 799.6303, 770.5104, 742.0640, 714.2943, 687.2032, 660.7921,
         635.0613, 610.0103, 585.6379, 561.9416, 538.9186, 516.5649, 494.8760, 473.8464, 453.4700, 433.7400, 234.4870},
        {732.8705, 698.5542, 665.1404, 632.6498, 601.1002, 570.5068, 540.8824, 512.2367, 484.5766, 457.9064, 432.2273,
         407.5381, 383.8346, 361.1102, 339.3559, 318.5599, 298.7087, 279.7864, 261.7751, 244.6552, 228.4057, 130.9974}};

    Real tol = 0.01;

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    for (Size i = 0; i < std::size(processes); i++)
    {
        ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(processes[i].s));
        ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(processes[i].q));
        ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
        ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(processes[i].r));
        ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);

        ext::shared_ptr<VarianceGammaProcess> stochProcess(new VarianceGammaProcess(
            Handle<Quote>(spot), Handle<YieldTermStructure>(qTS), Handle<YieldTermStructure>(rTS), processes[i].sigma,
            processes[i].nu, processes[i].theta));

        // Analytic engine
        ext::shared_ptr<PricingEngine> analyticEngine(new VarianceGammaEngine(stochProcess));

        // FFT engine
        ext::shared_ptr<FFTVarianceGammaEngine> fftEngine(new FFTVarianceGammaEngine(stochProcess));

        // which requires a list of options
        std::vector<ext::shared_ptr<Instrument>> optionList;

        std::vector<ext::shared_ptr<StrikedTypePayoff>> payoffs;
        for (Size j = 0; j < std::size(options); j++)
        {
            Date exDate = today + timeToDays(options[j].t);
            ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));

            ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(options[j].type, options[j].strike));
            payoffs.push_back(payoff);

            // Test analytic engine
            ext::shared_ptr<EuropeanOption> option(new EuropeanOption(payoff, exercise));
            option->setPricingEngine(analyticEngine);

            Real calculated = option->NPV();
            Real expected = results[i][j];
            Real error = std::fabs(calculated - expected);

            if (error > tol)
            {
                REPORT_FAILURE("analytic value", payoff, exercise, processes[i].s, processes[i].q, processes[i].r,
                               today, processes[i].sigma, processes[i].nu, processes[i].theta, expected, calculated,
                               error, tol);
            }
            optionList.push_back(option);
        }

        // Test FFT engine
        // FFT engine is extremely efficient when sent a list of options to calculate first
        fftEngine->precalculate(optionList);
        for (Size j = 0; j < std::size(options); j++)
        {
            ext::shared_ptr<VanillaOption> option = ext::static_pointer_cast<VanillaOption>(optionList[j]);
            option->setPricingEngine(fftEngine);

            Real calculated = option->NPV();
            Real expected = results[i][j];
            Real error = std::fabs(calculated - expected);
            if (error > tol)
            {
                ext::shared_ptr<StrikedTypePayoff> payoff =
                    ext::dynamic_pointer_cast<StrikedTypePayoff>(option->payoff());
                REPORT_FAILURE("fft value", payoff, option->exercise(), processes[i].s, processes[i].q, processes[i].r,
                               today, processes[i].sigma, processes[i].nu, processes[i].theta, expected, calculated,
                               error, tol);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testFFTEngineAtAnySpot)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma FFT engine at spots far from 100...");

    // As FFTVanillaEngine (EuropeanOptionTests/testFFTEngineAtAnySpot): at a spot of 1.2 the call at the money a
    // year out priced 0.598 for 0.110, and below 1 the engine threw (#577).

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.05, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.02, dc));

    for (Real spot : {0.5, 1.2, 100.0})
    {
        for (Integer days : {30, 365})
        {
            const auto process = ext::make_shared<VarianceGammaProcess>(
                Handle<Quote>(ext::make_shared<SimpleQuote>(spot)), qTS, rTS, 0.2, 0.1, -0.1);
            const auto analytic = ext::make_shared<VarianceGammaEngine>(process, 1e-10 * spot);
            const auto fft = ext::make_shared<FFTVarianceGammaEngine>(process);
            const auto exercise = ext::make_shared<EuropeanExercise>(today + days);
            const Real tolerance = 1e-5 * spot;

            std::vector<ext::shared_ptr<Instrument>> options;
            std::vector<Real> expected;
            for (Real moneyness : {0.9, 1.0, 1.05})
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
                    BOOST_ERROR("FFT engine off at a spot of " << spot << " and " << days << " days:"
                                                               << "\n    option:     " << i << "\n    calculated: "
                                                               << calculated << "\n    expected:   " << expected[i]
                                                               << "\n    error:      " << calculated - expected[i]
                                                               << "\n    tolerance:  " << tolerance);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testFFTEngineOnHeavyTails)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma FFT engine where the right tail is heavy...");

    // The underlying's moment E[S^p] is finite only below lambda+, the positive root of
    // sigma^2 nu p^2 / 2 + theta nu p = 1. FFTEngine damped every expiry at 1.25, which needs lambda+ above 2.25, on a
    // grid 16 wide at the least: the damped calls the transform adds to each call came to 0.014 times the spot a year
    // out at lambda+ 2.44, 0.345 times it at 2.03 and 1e10 times it five years out at 2.31, and every price was NaN at
    // lambda+ 2.25 and below 1, where the forward is infinite. Where the distribution was wide they were off too: 30.6
    // times the spot at sigma 0.6 14.4 years out (#601).

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.05, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.02, dc));
    const Real spot = 100.0;
    const Real tolerance = 1e-6 * spot;
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(spot));

    const auto options = [&](Integer days)
    {
        const auto exercise = ext::make_shared<EuropeanExercise>(today + days);
        std::vector<ext::shared_ptr<Instrument>> result;
        for (Real moneyness : {0.75, 1.0, 1.25})
            for (Option::Type type : {Option::Call, Option::Put})
                result.push_back(ext::make_shared<VanillaOption>(
                    ext::make_shared<PlainVanillaPayoff>(type, moneyness * spot), exercise));
        return result;
    };
    const auto check = [&](const ext::shared_ptr<VarianceGammaProcess>& process, Integer days, Real spacing)
    {
        const auto analytic = ext::make_shared<VarianceGammaEngine>(process, 1e-10 * spot);
        const auto fft = ext::make_shared<FFTVarianceGammaEngine>(process, spacing);
        auto list = options(days);
        fft->precalculate(list);
        for (Size i = 0; i < list.size(); ++i)
        {
            list[i]->setPricingEngine(analytic);
            const Real expected = list[i]->NPV();
            list[i]->setPricingEngine(fft);
            const Real calculated = list[i]->NPV();
            if (!(std::fabs(calculated - expected) <= tolerance))
                BOOST_ERROR("FFT engine off at sigma "
                            << process->sigma() << ", nu " << process->nu() << ", theta " << process->theta() << ", "
                            << days << " days and a spacing of " << spacing << ":"
                            << "\n    option:     " << i << "\n    calculated: " << calculated
                            << "\n    expected:   " << expected << "\n    error:      " << calculated - expected
                            << "\n    tolerance:  " << tolerance);
        }
    };

    struct Case
    {
        Real sigma, nu, theta;
        Integer days;
    };
    const Case cases[] = {{0.6, 0.2, -0.1, 5256},
                          {0.3, 0.5, 0.4, 3285},
                          {0.3, 1.0, 0.3, 365},
                          {0.3, 1.0, 0.4, 365},
                          {0.3, 1.0, 0.34319444444444447, 365}, // lambda+ 2.25
                          {0.3, 1.0, 0.7793333333333334, 365},  // lambda+ 1.2
                          {1.2, 0.5, -0.8, 1825}};
    for (const auto& c : cases)
        check(ext::make_shared<VarianceGammaProcess>(s0, qTS, rTS, c.sigma, c.nu, c.theta), c.days, 0.001);

    // at lambda+ 1.05 five years out the grid would need more than 2^20 points at a spacing of 0.001, the default
    // until #607, and twice it reaches as far on as many, as does the default since
    const auto heavy = ext::make_shared<VarianceGammaProcess>(s0, qTS, rTS, 0.3, 1.0, 0.9051309523809524);
    auto list = options(1825);
    BOOST_CHECK_EXCEPTION(ext::make_shared<FFTVarianceGammaEngine>(heavy, 0.001)->precalculate(list), Error,
                          ExpectedErrorMessage("too heavy for a grid of 2^20 points"));
    check(heavy, 1825, 0.002);
    check(heavy, 1825, 0.01);
    BOOST_CHECK_NO_THROW(ext::make_shared<FFTVarianceGammaEngine>(heavy)->precalculate(list));

    // lambda+ below 1
    list = options(365);
    BOOST_CHECK_EXCEPTION(
        ext::make_shared<FFTVarianceGammaEngine>(ext::make_shared<VarianceGammaProcess>(s0, qTS, rTS, 0.3, 1.0, 0.96))
            ->precalculate(list),
        Error, ExpectedErrorMessage("the underlying's forward is infinite"));
}

BOOST_AUTO_TEST_CASE(testFFTEngineAtShortExpiriesAndFarStrikes)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma FFT engine a few days out and far from the money...");

    // FFTEngine took the trapezoid rule's sum at a grid of log strikes, by an FFT, and the strikes between its points
    // took the linear interpolation between them. Where t/nu < 1/2 the log-return's density is infinite at a strike
    // near the forward, and the call's curvature with it: a day out at sigma 0.3, nu 1 and theta 0.2875 the call struck
    // at 99.90 was 8.3 % of its value off at the default spacing, 0.001 until #607, and a quarter of that spacing took
    // only 47 to 78 % off such errors. The transform falls there only as a power, and the sum stopped at its last
    // point, about 2 pi over the spacing, which alone left the call struck at 99.59 four days out 3.9e-5 times the spot
    // off. The engine now takes the sum at each strike, and the transform past its last point along a ray; with that
    // integral's end terms taken only to Euler and Maclaurin's first, strikes far below the forward were up to 7.2e-8
    // times the spot off at a spacing of 0.01 and 2.6e-6 at 0.1 (#607).

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.05, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.02, dc));
    const Real spot = 100.0;
    const Real tolerance = 1e-8 * spot;
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(spot));

    const std::vector<Real> nearTheMoney = {0.75, 0.9, 1.0, 1.05, 1.25};
    const std::vector<Real> farFromIt = {0.02, 0.05, 0.2, 0.5, 2.0, 5.0, 20.0, 50.0};
    struct Case
    {
        Real sigma, nu, theta;
        Integer days;
        Real spacing;
        std::vector<Real> moneyness;
    };
    // the first three rows' strikes lie about the one where the density is infinite
    const Case cases[] = {{0.3, 1.0, 0.2875, 1, 0.01, {0.9984, 0.9987, 0.999, 0.9993, 0.9996}},
                          {0.3, 1.0, 0.2875, 4, 0.01, {0.9945, 0.9952, 0.9959, 0.9966, 0.9973}},
                          {0.6, 0.2, -0.1, 2, 0.01, {0.9993, 0.9995, 0.9997, 0.9999, 1.0001}},
                          {0.6, 0.2, -0.1, 7, 0.01, nearTheMoney},
                          {0.3, 1.0, 0.2875, 1, 0.001, nearTheMoney},
                          {0.3, 1.0, 0.2875, 1, 0.5, nearTheMoney},
                          {0.1, 1.0, 0.2, 4, 0.01, farFromIt},
                          {0.1, 1.0, -0.3, 30, 0.1, farFromIt},
                          {0.6, 1.0, -0.3, 30, 0.1, farFromIt}};
    for (const auto& c : cases)
    {
        const auto process = ext::make_shared<VarianceGammaProcess>(s0, qTS, rTS, c.sigma, c.nu, c.theta);
        const auto analytic = ext::make_shared<VarianceGammaEngine>(process, 1e-10 * spot);
        const auto fft = ext::make_shared<FFTVarianceGammaEngine>(process, c.spacing);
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
                BOOST_ERROR("FFT engine off at sigma "
                            << c.sigma << ", nu " << c.nu << ", theta " << c.theta << ", " << c.days
                            << " days and a spacing of " << c.spacing << ":"
                            << "\n    strike:     " << c.moneyness[i / 2] * spot
                            << "\n    type:       " << (i % 2 == 0 ? Option::Call : Option::Put)
                            << "\n    calculated: " << calculated << "\n    expected:   " << expected[i]
                            << "\n    error:      " << calculated - expected[i] << "\n    tolerance:  " << tolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testSingularityAtZero)
{

    BOOST_TEST_MESSAGE("Testing variance-gamma model integration around zero...");

    Real stock = 100;
    Real strike = 98;
    Volatility sigma = 0.12;
    Real mu = -0.14;
    Real kappa = 0.2;

    Date valuation(1, Jan, 2017);
    Date maturity(10, Jan, 2017);
    DayCounter discountCounter = Thirty360(Thirty360::BondBasis);

    Settings::instance().evaluationDate() = valuation;

    ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);
    ext::shared_ptr<StrikedTypePayoff> payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, strike);
    VanillaOption option(payoff, exercise);

    Handle<YieldTermStructure> dividend(ext::make_shared<FlatForward>(valuation, 0.0, discountCounter));
    Handle<YieldTermStructure> disc(ext::make_shared<FlatForward>(valuation, 0.05, discountCounter));
    Handle<Quote> S0(ext::make_shared<SimpleQuote>(stock));
    ext::shared_ptr<QuantLib::VarianceGammaProcess> process =
        ext::make_shared<VarianceGammaProcess>(S0, dividend, disc, sigma, kappa, mu);

    option.setPricingEngine(ext::make_shared<VarianceGammaEngine>(process));
    // without the fix, the call below goes into an infinite loop,
    // which is hard to test for.  Until #570 it then returned 1.80574453975, 23 % below the option's value: the
    // engine's own integral, taken as in testExpiriesShorterThanNu.
    const Real expected = 2.35984229076;
    const Real tolerance = 1e-5; // the engine's default absolute accuracy
    const Real calculated = option.NPV();
    if (std::fabs(calculated - expected) > tolerance)
        BOOST_ERROR("call struck at 98 nine days out:" << std::setprecision(12) << "\n    calculated: " << calculated
                                                       << "\n    expected:   " << expected
                                                       << "\n    tolerance:  " << tolerance);
}

// Checks a call and a put struck at strike, days after the evaluation date, against their expected values at the
// engine's default absolute accuracy, and put-call parity: spot 100 unless given, flat rates of 5 % and 2 % on the day
// counter.
void checkAgainstTheIntegral(const DayCounter& dayCounter,
                             Real sigma,
                             Real nu,
                             Real theta,
                             Integer days,
                             Real strike,
                             Real expectedCall,
                             Real expectedPut,
                             Real spot = 100.0)
{
    const Date today = Settings::instance().evaluationDate();
    const Real tolerance = 1e-5; // the engine's default absolute accuracy
    const Handle<YieldTermStructure> riskFree(ext::make_shared<FlatForward>(today, 0.05, dayCounter));
    const Handle<YieldTermStructure> dividend(ext::make_shared<FlatForward>(today, 0.02, dayCounter));
    const auto process = ext::make_shared<VarianceGammaProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(spot)),
                                                                dividend, riskFree, sigma, nu, theta);
    const Date expiry = today + days;
    Real npv[2];
    for (Option::Type type : {Option::Call, Option::Put})
    {
        EuropeanOption option(ext::make_shared<PlainVanillaPayoff>(type, strike),
                              ext::make_shared<EuropeanExercise>(expiry));
        option.setPricingEngine(ext::make_shared<VarianceGammaEngine>(process));
        const Real expected = type == Option::Call ? expectedCall : expectedPut;
        const Real calculated = npv[type == Option::Call ? 0 : 1] = option.NPV();
        if (std::fabs(calculated - expected) > tolerance)
            BOOST_ERROR(std::setprecision(12) << type << " struck at " << strike << " expiring on " << expiry << ", on "
                                              << dayCounter.name() << " at sigma " << sigma << ", nu " << nu
                                              << " and theta " << theta << ":\n    calculated: " << calculated
                                              << "\n    expected:   " << expected << "\n    tolerance:  " << tolerance);
    }
    // the integral keeps put-call parity exactly
    const Real forward = spot * dividend->discount(expiry) - strike * riskFree->discount(expiry);
    if (std::fabs(npv[0] - npv[1] - forward) > 2.0 * tolerance)
        BOOST_ERROR(std::setprecision(12)
                    << "put-call parity struck at " << strike << " expiring on " << expiry << ", on "
                    << dayCounter.name() << " at sigma " << sigma << ", nu " << nu << " and theta " << theta
                    << ":\n    call less put: " << npv[0] - npv[1] << "\n    forward:       " << forward);
}

// The engine's price of one payoff against the integral, to the absolute accuracy the engine is given, by default its
// default: spot 100, flat rates of 5 % and 2 % on the day counter, by default Actual365Fixed.  A throw is that row's
// error, so the rows after it are still checked.
void checkPayoffAgainstTheIntegral(const ext::shared_ptr<StrikedTypePayoff>& payoff,
                                   Real sigma,
                                   Real nu,
                                   Real theta,
                                   Integer days,
                                   Real expected,
                                   Real accuracy = 1e-5,
                                   const DayCounter& dayCounter = Actual365Fixed())
{
    const Date today = Settings::instance().evaluationDate();
    const Real tolerance = accuracy;
    const Handle<YieldTermStructure> riskFree(ext::make_shared<FlatForward>(today, 0.05, dayCounter));
    const Handle<YieldTermStructure> dividend(ext::make_shared<FlatForward>(today, 0.02, dayCounter));
    const auto process = ext::make_shared<VarianceGammaProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                                                                dividend, riskFree, sigma, nu, theta);
    const Date expiry = today + days;
    EuropeanOption option(payoff, ext::make_shared<EuropeanExercise>(expiry));
    option.setPricingEngine(ext::make_shared<VarianceGammaEngine>(process, accuracy));
    Real calculated = 0.0;
    try
    {
        calculated = option.NPV();
    }
    catch (const std::exception& e)
    {
        BOOST_ERROR(std::setprecision(12)
                    << payoff->name() << " " << payoff->optionType() << " struck at " << payoff->strike()
                    << " expiring on " << expiry << ", on " << dayCounter.name() << " at sigma " << sigma << ", nu "
                    << nu << " and theta " << theta << ": " << e.what());
        return;
    }
    if (std::fabs(calculated - expected) > tolerance)
        BOOST_ERROR(std::setprecision(12)
                    << payoff->name() << " " << payoff->optionType() << " struck at " << payoff->strike()
                    << " expiring on " << expiry << ", on " << dayCounter.name() << " at sigma " << sigma << ", nu "
                    << nu << " and theta " << theta << ":\n    calculated: " << calculated
                    << "\n    expected:   " << expected << "\n    tolerance:  " << tolerance);
}

BOOST_AUTO_TEST_CASE(testExpiriesShorterThanNu)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma engine on expiries shorter than nu...");

    // Where t < nu the gamma density is infinite at 0, and much of its mass lies very close to it.  The expected
    // values are the engine's own integral, taken over y = x^(t/nu), on which the density has no singularity, by an
    // adaptive Gauss-Kronrod rule to 1e-12 and by a 2,000,000-segment rule, and with its part below x = 0.1 taken
    // over ln x by an adaptive Gauss-Kronrod rule: the three agree to 4.1e-10.
    Settings::instance().evaluationDate() = Date(10, November, 2026);

    // Until #570 the engine priced the call struck at 90 a day out at 2.60, a quarter of its value, and its call less
    // its put missed the forward by 7.41.
    struct Row
    {
        Integer days;
        Real strike, call, put;
    };
    const Row rows[] = {
        {1, 90.0, 10.0108082828, 0.00395966199104},  {1, 100.0, 0.133563224370, 0.125344834388},
        {1, 110.0, 0.00296649526176, 9.99337833609}, {7, 90.0, 10.0791826057, 0.0312714093455},
        {7, 100.0, 0.748053117800, 0.690557476351},  {7, 110.0, 0.0252644068182, 9.95818432029},
        {30, 90.0, 10.3850337292, 0.180178193885},   {30, 100.0, 2.12974501607, 1.88387791836},
        {30, 110.0, 0.182525460856, 9.89564680079},
    };
    for (const Row& row : rows)
        checkAgainstTheIntegral(Actual365Fixed(), 0.20, 0.10, -0.10, row.days, row.strike, row.call, row.put);

    // At t/nu = 0.49, a put whose part below 0.1 is 4.3e-4 off where the rule there takes its first estimates on the
    // whole range or its halves, not its eighths; until #570 the engine priced it 0.037 low.
    checkAgainstTheIntegral(Thirty360(Thirty360::BondBasis), 0.80, 0.50, -0.30, 91, 130.0, 6.02049257519,
                            34.9166632236);
}

BOOST_AUTO_TEST_CASE(testAbsoluteAccuracy)
{
    BOOST_TEST_MESSAGE("Testing that the variance-gamma engine prices to its absolute accuracy...");

    // The values above x = 0.1 of the first four rows' options lie in small parts of the integral's long range, where
    // a rule whose first estimate spans the whole range can miss them: until #578 the engine priced the call struck
    // at 95 three months out 1.73e-4 too high, and the three puts 8.8e-5, 4.9e-5 and 2.6e-5 too low, the last 18 %
    // of its value.  Until #600 the rule above 0.1 was on x, where the fifth row's call was 1.85e-5 off with the rule's
    // first estimate on the whole range, and the last row's put 1.99e-5 off with the rule allowed 100 times the
    // engine's accuracy; over u = ln x neither fails.  The expected values are the engine's own integral, taken as in
    // testExpiriesShorterThanNu: the two adaptive rules agree to 1.4e-14, and the segment rule to 2.3e-9.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    checkAgainstTheIntegral(Actual365Fixed(), 0.50, 0.30, -0.20, 91, 95.0, 11.7247966361, 6.04528978857);
    checkAgainstTheIntegral(Actual365Fixed(), 0.20, 2.00, -0.10, 1, 95.0, 5.02976327009, 0.0222297647071);
    checkAgainstTheIntegral(Actual365Fixed(), 0.20, 0.05, -0.50, 14, 70.0, 30.0577807614, 0.000345745785404);
    checkAgainstTheIntegral(Thirty360(Thirty360::BondBasis), 0.20, 0.50, -0.10, 7, 50.0, 50.0098531939,
                            0.000147033683816);
    checkAgainstTheIntegral(Actual365Fixed(), 0.20, 1.00, -0.10, 9, 130.0, 0.00623063026945, 29.8953583267);
    checkAgainstTheIntegral(Thirty360(Thirty360::BondBasis), 0.20, 1.00, -0.10, 182, 95.0, 9.28536329205,
                            2.92745390506);
}

BOOST_AUTO_TEST_CASE(testShapesJustAboveOne)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma engine where t/nu is just above 1...");

    // Twenty days out at nu 0.05, t/nu = 1.096: the gamma pdf's derivative is infinite at 0, and below x = 0.1 the
    // rule on x falls short of the engine's accuracy.  Until #581 the engine took its last estimate anyway, and priced
    // the puts struck at 150 and 400 5.27e-5 and 3.19e-4 too high.  The expected values are the engine's own integral,
    // taken over x^(t/nu) by an adaptive rule at 1e-10; taken over ln x below 0.1 and over x above it, it agrees to
    // 1.1e-13.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    checkAgainstTheIntegral(Actual365Fixed(), 0.30, 0.05, -0.10, 20, 150.0, 0.000558029676058, 49.6996905834);
    checkAgainstTheIntegral(Actual365Fixed(), 0.30, 0.05, -0.10, 20, 400.0, 6.434e-13, 299.015138453);
}

BOOST_AUTO_TEST_CASE(testLargeShapes)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma engine where t/nu is large...");

    // From t/nu = 10 the engine integrates over a window around the gamma pdf's mean t, on the pdf taken from it. Until
    // #580 it took the pdf's denominator, Gamma(t/nu) nu^(t/nu), factor by factor, and where t/nu is large the factors
    // leave a double's range: at nu 0.01 the options 584 days out, t/nu = 160, priced 1.33e-4 and 8.26e-5 high, where
    // nu^(t/nu) is subnormal, and 591 days out they threw, where it is 0; at nu 0.02 the options 1,256 days out,
    // t/nu = 172.1, priced 0, where Gamma(t/nu) is infinite; and the next four rows' options threw.  With the pdf in
    // logarithms alone the structure still missed three of them: from t/nu of about 500 the search for the integral's
    // upper limit stopped below the pdf, so the call struck at 80 a week out at nu 1e-5 priced 21.30, worth 20.04, and
    // the options a year out at nu 1e-4 priced 0; and the rules below x = 0.1 stopped on estimates that agreed beside a
    // narrow pdf, so the put struck at 95 two days out at nu 5e-5, t/nu = 109.6, worth 1.11e-4, priced 1.0e-6.  The
    // next two rows' options, whose denominators were in range, missed the same way: three days out at t/nu = 16 the
    // put struck at 98, worth 0.117, priced 1.78e-3 low, and a day out at nu 4e-5, t/nu = 68.5, the call struck at 102,
    // worth 0.0125, priced 1.34e-4 (before #581, 7.5e-5 high, and the put 5.9e-4 high).  At sigma 0.8, nu 1 and theta
    // 0.28 ten years out a call's integrand is at most the pdf at 2.5 times its scale, nu / (1 - nu (theta +
    // sigma^2/2)), times the discounted spot: a window around the pdf alone misses 0.030 of the call, and one around
    // the pdf at the scale without sigma^2/2 4.0e-5; at a spot of 10,000 ten years out at nu 1e-6, t/nu = 1e7, the
    // window on the pdf in logarithms priced the call 7.7e-5 low.  The expected values are the engine's own integral
    // over t +- 40 sqrt(nu t), from 0 where that is below it, by an adaptive Gauss-Kronrod rule at 1e-12 (1e-8 at the
    // spot of 10,000) on the pdf taken from its mean; by 2,000 20-point Gauss-Legendre panels on it they agree to
    // 6.2e-11, and with the pdf in logarithms to 6.5e-11 below t/nu = 25.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    checkAgainstTheIntegral(Actual365Fixed(), 0.20, 0.01, -0.10, 584, 100.0, 11.9609047653, 7.42188119602);
    checkAgainstTheIntegral(Actual365Fixed(), 0.20, 0.01, -0.10, 591, 100.0, 12.0398108895, 7.44945281529);
    checkAgainstTheIntegral(Actual365Fixed(), 0.20, 0.02, -0.10, 1256, 100.0, 18.1518782286, 8.99589171340);
    checkAgainstTheIntegral(Actual365Fixed(), 0.20, 1e-4, -0.10, 3, 100.0, 0.734441575391, 0.709791133325);
    checkAgainstTheIntegral(Actual365Fixed(), 0.20, 1e-5, -0.10, 7, 80.0, 20.0383267513, 1.3125e-16);
    checkAgainstTheIntegral(Actual365Fixed(), 0.20, 1e-4, -0.10, 365, 100.0, 9.22698016327, 6.33005528266);
    checkAgainstTheIntegral(Actual365Fixed(), 0.20, 5e-5, -0.10, 2, 95.0, 5.01517687336, 1.11344816963e-4);
    checkAgainstTheIntegral(Actual365Fixed(), 0.20, 3.0 / 365.0 / 16.0, 0.10, 3, 98.0, 2.14051557414, 0.116686881013);
    checkAgainstTheIntegral(Actual365Fixed(), 0.20, 4e-5, -0.10, 1, 102.0, 0.0124963154532, 2.00400397163);
    checkAgainstTheIntegral(Actual365Fixed(), 0.80, 1.0, 0.28, 3652, 100.0, 79.0341136738, 57.8064612353);
    checkAgainstTheIntegral(Actual365Fixed(), 0.20, 1e-6, -0.10, 3650, 10000.0, 3016.67624489, 894.675314686, 10000.0);

    // A put pays only below its strike and a cash-or-nothing call at most its cash, so the engine takes them on the
    // window around t alone.  On the window that takes in a call's pdf at the larger scale as well, at nu 1 ten years
    // out, the put struck at 100 throws at theta 0.97, where nu (theta + sigma^2/2) is 0.99 and the window reaches
    // where the forward overflows, and at theta 0.9 the rule misses the narrow pdf around t, and the cash-or-nothing
    // call struck at 200, worth 1.68e-4, prices 2.6e-6.  The expected values are taken as above.
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Put, 100.0), 0.20, 1.0, 0.97, 3652,
                                  60.6364509620);
    checkPayoffAgainstTheIntegral(ext::make_shared<CashOrNothingPayoff>(Option::Call, 200.0, 10.0), 0.20, 1.0, 0.90,
                                  3652, 1.68011725730e-4);
}

BOOST_AUTO_TEST_CASE(testForwardsOutOfRange)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma engine where the forward leaves a double's range...");

    // Ten years out at sigma 0.2, where nu (theta + sigma^2/2) nears 1, a call's integrand is the discounted spot times
    // the gamma pdf at the scale nu / (1 - nu (theta + sigma^2/2)), and the call's range reaches where the forward
    // overflows: from t/nu = 10 the window that takes in that pdf, and below it the upper limit the search steps to.
    // Until #586 the engine threw on the vanilla, asset-or-nothing and gap calls below: at nu 1 (t/nu 10.0055) and 0.5
    // with nu (theta + sigma^2/2) at 0.97 and 0.9, and at nu 2 (t/nu 5.0027) with it at 0.95 and 0.99: at 0.99 a
    // seventh of the call's value lies where the forward overflows.  Where nu (theta + sigma^2/2) is far below 0 the
    // forward overflows at the bottom of the call's window instead, and on the call fifty years out at nu 0.01 and
    // theta -100 (t/nu 5,003), checked after the rows, nearly all of its value lies there.  Below about -14.7, near
    // t/nu 256, where the window around t starts at 0, it overflows there for every option, as on the put 9,344 days
    // out at nu 0.1 and theta -200, checked after that call.  At nu 0.01, t/nu 1,000, and theta 79.98 the forward also
    // underflows to 0 at the bottom of the window around t, where BlackCalculator refused it, and the engine threw on
    // every option.  The expected values are the engine's own integral: the puts' as in testLargeShapes, the price
    // where the forward underflows being the payoff at a price of 0, discounted, and where it overflows the payoff at
    // the largest price; the calls' without put-call parity, as the discounted spot times the integral of N(d1) over
    // the pdf at the scale above, less the discounted strike (the gap call's second) times that of N(d2) over the pdf,
    // each by an adaptive Gauss-Kronrod rule at 1e-13 over its mean +- 40 standard deviations, d1 taken from the
    // forward's logarithm.  By parity, from the puts, they agree to 1.6e-12.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    struct Row
    {
        Real nu, theta;
        ext::shared_ptr<StrikedTypePayoff> payoff;
        Real expected;
    };
    const Row rows[] = {
        {1.0, 0.95, ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), 81.8640831438},
        {1.0, 0.95, ext::make_shared<AssetOrNothingPayoff>(Option::Call, 100.0), 81.8640881826},
        {1.0, 0.95, ext::make_shared<GapPayoff>(Option::Call, 100.0, 90.0), 81.8640836476},
        {0.5, 1.78, ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), 81.8640560466},
        {2.0, 0.455, ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), 81.7451997356},
        {2.0, 0.455, ext::make_shared<AssetOrNothingPayoff>(Option::Call, 100.0), 81.7771924426},
        {2.0, 0.455, ext::make_shared<GapPayoff>(Option::Call, 100.0, 90.0), 81.7483990063},
        {2.0, 0.475, ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), 81.8637199899},
        {0.01, 79.98, ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), 81.8641034076},
        {0.01, 79.98, ext::make_shared<PlainVanillaPayoff>(Option::Put, 100.0), 60.6364509690},
        {0.01, 79.98, ext::make_shared<AssetOrNothingPayoff>(Option::Put, 100.0), 3.42189282112e-137},
        {0.01, 79.98, ext::make_shared<CashOrNothingPayoff>(Option::Put, 100.0, 10.0), 6.06364509690},
        {0.01, 79.98, ext::make_shared<GapPayoff>(Option::Put, 100.0, 90.0), 54.5728058721},
        {0.01, 79.98, ext::make_shared<CashOrNothingPayoff>(Option::Call, 100.0, 10.0), 3.93768248436e-138},
    };
    for (const Row& row : rows)
        checkPayoffAgainstTheIntegral(row.payoff, 0.20, row.nu, row.theta, 3652, row.expected);
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), 0.20, 0.01, -100.0, 18262,
                                  36.7637627349);
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Put, 100.0), 0.20, 0.1, -200.0, 9344,
                                  27.8037300453);

    // Where the forward stays in range the engine integrates a call itself.  By parity a call far out of the money
    // would carry its put's error: struck at 400, 64 days out at nu 0.05 (t/nu 3.51), where the put's is -1.18e-8, the
    // call, worth 2.14e-17, would price -1.18e-8.  Its value is the engine's own integral by 20-point Gauss-Legendre
    // rules on 4,000 equal panels, over ln x below x = 0.1 and over x above it.
    const Date today = Settings::instance().evaluationDate();
    const Handle<YieldTermStructure> riskFree(ext::make_shared<FlatForward>(today, 0.05, Actual365Fixed()));
    const Handle<YieldTermStructure> dividend(ext::make_shared<FlatForward>(today, 0.02, Actual365Fixed()));
    const auto process = ext::make_shared<VarianceGammaProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                                                                dividend, riskFree, 0.20, 0.05, -0.10);
    EuropeanOption farCall(ext::make_shared<PlainVanillaPayoff>(Option::Call, 400.0),
                           ext::make_shared<EuropeanExercise>(today + 64));
    farCall.setPricingEngine(ext::make_shared<VarianceGammaEngine>(process));
    const Real expected = 2.13513115853e-17, tolerance = 1e-12, calculated = farCall.NPV();
    if (std::fabs(calculated - expected) > tolerance)
        BOOST_ERROR(std::setprecision(12) << "call struck at 400 expiring on " << today + 64
                                          << ", at sigma 0.2, nu 0.05 and theta -0.1:\n    calculated: " << calculated
                                          << "\n    expected:   " << expected << "\n    tolerance:  " << tolerance);

    // Where the engine takes a call from the put on its strikes, the put is the engine's own price of it, over the
    // put's own range, so the two satisfy put-call parity to rounding: from t/nu = 10 at nu 1 and theta 0.95 and at nu
    // 0.01 and theta -100, and below it at nu 2 and theta 0.455.
    struct ParityRow
    {
        Real nu, theta;
        Integer days;
        ext::shared_ptr<StrikedTypePayoff> call, put;
    };
    const ParityRow parityRows[] = {
        {1.0, 0.95, 3652, ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
         ext::make_shared<PlainVanillaPayoff>(Option::Put, 100.0)},
        {1.0, 0.95, 3652, ext::make_shared<AssetOrNothingPayoff>(Option::Call, 100.0),
         ext::make_shared<AssetOrNothingPayoff>(Option::Put, 100.0)},
        {1.0, 0.95, 3652, ext::make_shared<GapPayoff>(Option::Call, 100.0, 90.0),
         ext::make_shared<GapPayoff>(Option::Put, 100.0, 90.0)},
        {0.01, -100.0, 18262, ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
         ext::make_shared<PlainVanillaPayoff>(Option::Put, 100.0)},
        {2.0, 0.455, 3652, ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
         ext::make_shared<PlainVanillaPayoff>(Option::Put, 100.0)},
        {2.0, 0.455, 3652, ext::make_shared<AssetOrNothingPayoff>(Option::Call, 100.0),
         ext::make_shared<AssetOrNothingPayoff>(Option::Put, 100.0)},
        {2.0, 0.455, 3652, ext::make_shared<GapPayoff>(Option::Call, 100.0, 90.0),
         ext::make_shared<GapPayoff>(Option::Put, 100.0, 90.0)},
    };
    for (const ParityRow& row : parityRows)
    {
        const auto engine = ext::make_shared<VarianceGammaEngine>(ext::make_shared<VarianceGammaProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), dividend, riskFree, 0.20, row.nu, row.theta));
        const Date expiry = today + row.days;
        EuropeanOption call(row.call, ext::make_shared<EuropeanExercise>(expiry));
        EuropeanOption put(row.put, ext::make_shared<EuropeanExercise>(expiry));
        call.setPricingEngine(engine);
        put.setPricingEngine(engine);
        const Real discountedSpot = 100.0 * dividend->discount(expiry);
        Real difference;
        if (const auto gap = ext::dynamic_pointer_cast<GapPayoff>(row.call))
            difference = call.NPV() - put.NPV() - (discountedSpot - gap->secondStrike() * riskFree->discount(expiry));
        else if (ext::dynamic_pointer_cast<AssetOrNothingPayoff>(row.call))
            difference = call.NPV() + put.NPV() - discountedSpot;
        else
            difference = call.NPV() - put.NPV() - (discountedSpot - row.call->strike() * riskFree->discount(expiry));
        if (std::fabs(difference) > 1e-12)
            BOOST_ERROR(std::setprecision(12)
                        << row.call->name() << " call and put struck at " << row.call->strike() << " expiring on "
                        << expiry << ", at sigma 0.2, nu " << row.nu << " and theta " << row.theta
                        << ", miss put-call parity by " << difference);
    }
}

BOOST_AUTO_TEST_CASE(testCallsBeyondTheSearchStart)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma engine on calls whose value lies beyond its search's start...");

    // Below t/nu = 10, where nu (theta + sigma^2/2) nears 1, a vanilla, asset-or-nothing or gap call's integrand is
    // about the discounted spot times the gamma pdf at a scale of nu / (1 - nu (theta + sigma^2/2)), whose mean lies
    // far past 15 sqrt(nu t), where the search for the upper limit starts: at nu (theta + sigma^2/2) = 0.999 and nu 2
    // ten years out (t/nu 5.0027), 0.9995 and nu 0.2 a year out (t/nu 5), and 0.995 and nu 0.01 30 days out (t/nu
    // 8.2192), 10,006, 2,000 and 16.4 against 67.1, 6.71 and 0.430.  The integrand at the start is below the target
    // there, and until #589 the engine priced each call at about 0.  The expected values are the engine's own
    // integral, as in testForwardsOutOfRange, without parity; by parity, from the puts, they agree to 7.1e-14.
    Settings::instance().evaluationDate() = Date(10, November, 2026);

    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), 0.20, 2.0, 0.4795, 3652,
                                  81.8641033771);
    checkPayoffAgainstTheIntegral(ext::make_shared<AssetOrNothingPayoff>(Option::Call, 100.0), 0.20, 0.2, 4.9775, 365,
                                  98.0198673287);
    checkPayoffAgainstTheIntegral(ext::make_shared<GapPayoff>(Option::Call, 100.0, 90.0), 0.20, 0.01, 99.48, 30,
                                  99.8357514684);
}

BOOST_AUTO_TEST_CASE(testValuePastTheUpperLimit)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma engine on what lies past its upper limit at large nu...");

    // Below t/nu = 10, what lies past the search's stop is about the integrand there times the pdf's decay length:
    // nu for a payoff bounded by a constant, and nu / (1 - nu (theta + sigma^2/2)) for a vanilla, asset-or-nothing
    // or gap call.  Until #590 the search stopped where the integrand alone was below the target, the accuracy times
    // 1e-4, which left more than the accuracy past it where that length is about 1e4 or more: at nu 1000 and nu
    // (theta + sigma^2/2) = 0.98741 fifty years out, a length of 79,428, a call 6.23 times the accuracy low; at nu 50
    // and 0.995 150 years out, at an accuracy of 1, an asset-or-nothing call 1.76 low; and at nu 1e5 and 0.99 a year
    // out, a put 5.95 times the accuracy low and a call 186 times.  Where the forward overflows before the stop the
    // engine takes the call from the put, whose search then needs nu too.  The expected values are the integral over
    // the whole pdf, over u = ln x, by adaptive Gauss-Kronrod rules to 1e-10, the calls from the puts by parity.
    Settings::instance().evaluationDate() = Date(10, November, 2026);

    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), 0.20, 1000.0, -0.01901259,
                                  18250, 29.2834842439);
    checkPayoffAgainstTheIntegral(ext::make_shared<AssetOrNothingPayoff>(Option::Call, 100.0), 0.20, 50.0, -0.0001,
                                  54750, 4.97867921805, 1.0);
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), 0.20, 1e5, -0.0199901, 365,
                                  2.90404138601);
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Put, 100.0), 0.20, 1e5, -0.0199901, 365,
                                  0.00711650540557);
}

BOOST_AUTO_TEST_CASE(testValueGainedPastTheSearchStart)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma engine on options gaining value past its search's start...");

    // Out of the money at x = 0, an option gains value with x: as the forward moves to its strike, up to x*, where it
    // crosses into the money, and through the variance alone where it never crosses.  Below t/nu = 10 the search for
    // the upper limit starts at 15 sqrt(nu t), and the integrand there can be below the target while the value lies
    // past it: a day out at nu 6 and theta 0.1, where the forward crosses 400 at x* = 13.2 against a start of 1.92,
    // and at nu 27 and sigma 0.1, where the forward moves away from 330 at theta -0.006, and from 30 at theta -0.004.
    // Until #598 the search stopped at its start, and the engine priced each option before the last at about 0: the
    // asset-or-nothing call struck at 400 1,530 times the accuracy low, the gap put struck at 60, which pays 54 less
    // the spot, 1.95 times too high, and the options at nu 27 1.26 to 16.0 times too low.  The last two rows' searches
    // go on far past where they would have stopped: the asset-or-nothing put at nu 1e5 and nu (theta + sigma^2/2) =
    // 0.999 ten years out from 15,000 to about 2e6, and the one at nu 4e4, whose value lies below its search's start at
    // 2,366, past x* = 54,270.  Until #600 the range above 0.1 was taken on x and also cut where the search would have
    // stopped: on x without that cut, the first is 443 times its accuracy off and the second 12.5 times.  Over u = ln x
    // it needs no such cut: uncut, the two are 8.1e-9 and 1.7e-10 times their accuracy off.  The expected values are
    // the integral over the whole pdf, over u = ln x, by adaptive Gauss-Kronrod rules to 1e-10, the calls from the puts
    // by parity; a composite Gauss-Legendre rule, cut also at 1, 2, 4, 8, 16 and 32 widths either side of where the
    // forward crosses the strike and d1 and d2 cross 0, agrees to within 1.8e-13.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    struct Row
    {
        ext::shared_ptr<StrikedTypePayoff> payoff;
        Real sigma, nu, theta;
        Integer days;
        Real expected;
    };
    const Row rows[] = {
        {ext::make_shared<AssetOrNothingPayoff>(Option::Call, 400.0), 0.1, 6.0, 0.1, 1, 0.0153028190090},
        {ext::make_shared<PlainVanillaPayoff>(Option::Call, 400.0), 0.1, 6.0, 0.1, 1, 0.00798081951185},
        {ext::make_shared<GapPayoff>(Option::Call, 400.0, 360.0), 0.1, 6.0, 0.1, 1, 0.00871301946158},
        {ext::make_shared<CashOrNothingPayoff>(Option::Call, 250.0, 10.0), 0.1, 6.0, 0.1, 1, 0.000516570476467},
        {ext::make_shared<PlainVanillaPayoff>(Option::Put, 20.0), 0.1, 6.0, -0.5, 1, 0.00291396834582},
        {ext::make_shared<AssetOrNothingPayoff>(Option::Put, 40.0), 0.1, 1.0, -0.5, 1, 0.00516465409950},
        {ext::make_shared<CashOrNothingPayoff>(Option::Put, 40.0, 10.0), 0.1, 1.0, -0.5, 1, 0.00178065503936},
        {ext::make_shared<GapPayoff>(Option::Put, 40.0, 36.0), 0.1, 1.0, -0.5, 1, 0.00124570404220},
        {ext::make_shared<GapPayoff>(Option::Put, 60.0, 54.0), 0.1, 0.2, -0.5, 1, -1.95157836860e-05},
        {ext::make_shared<AssetOrNothingPayoff>(Option::Put, 20.0), 0.3, 1.0, -0.1, 1, 1.59052896528e-05},
        {ext::make_shared<PlainVanillaPayoff>(Option::Call, 330.0), 0.1, 27.0, -0.006, 1, 4.03981536172e-05},
        {ext::make_shared<AssetOrNothingPayoff>(Option::Call, 330.0), 0.1, 27.0, -0.006, 1, 0.000160451775898},
        {ext::make_shared<GapPayoff>(Option::Call, 330.0, 297.0), 0.1, 27.0, -0.006, 1, 5.24035158979e-05},
        {ext::make_shared<PlainVanillaPayoff>(Option::Put, 30.0), 0.1, 27.0, -0.004, 1, 1.25514588637e-05},
        {ext::make_shared<AssetOrNothingPayoff>(Option::Put, 30.0), 0.1, 27.0, -0.004, 1, 3.67761196265e-05},
        {ext::make_shared<CashOrNothingPayoff>(Option::Put, 30.0, 10.0), 0.1, 27.0, -0.004, 1, 1.64425261634e-05},
        {ext::make_shared<AssetOrNothingPayoff>(Option::Put, 100.0), 0.2, 1e5, -0.01999001, 3650, 0.00741477320202},
        {ext::make_shared<AssetOrNothingPayoff>(Option::Put, 20.0), 0.9, 4e4, -0.40503, 227, 0.000127174724822},
    };
    for (const Row& row : rows)
        checkPayoffAgainstTheIntegral(row.payoff, row.sigma, row.nu, row.theta, row.days, row.expected);
}

BOOST_AUTO_TEST_CASE(testNarrowPartsOfTheIntegrand)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma engine where its integrand has narrow parts...");

    // The engine's integrands have up to three narrow parts: the gamma pdf around t, a call's asset part around
    // t / (1 - nu (theta + sigma^2/2)), and the step where the forward crosses the strike.  An adaptive rule can accept
    // a panel that holds one or two of them with its value several times its tolerance off, and the engine cuts its
    // ranges at them.  Over the window from t/nu = 10, until #593 the engine priced the call struck at 50 a month out
    // at nu 0.001 (t/nu 82.2) 5.24 times its accuracy too high and the put struck at 200 ten years out at nu 0.2 1.07
    // times; cut only at the two means, the gap call a month out at nu 0.005 is 4.82 times off, and cut without t, the
    // call struck at 100 at nu 0.001 and nu (theta + sigma^2/2) = -1 2.67 times.  Above x = 0.1 below t/nu = 10, until
    // #591 the engine priced the gap call struck at 50 a year out at nu 0.2 1.88 times its accuracy too high, and until
    // #600 it took that part on x, where cut only at the two means the gap call a month out at nu 0.01 was 3.36 times
    // off, cut without the call's mean the asset-or-nothing call 129 times, and at minimum depths of 0 and 1 on each
    // piece the call at nu 0.0085 1.83 times; over u = ln x none of those fails.  The expected values are the engine's
    // own integral, as in testForwardsOutOfRange, the calls' parts at 1e-12 below t/nu = 10; by parity, from the puts,
    // the calls' agree to 8.5e-14.
    Settings::instance().evaluationDate() = Date(10, November, 2026);

    // over the window from t/nu = 10
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Call, 50.0), 0.20, 0.001, 199.98, 30,
                                  78.0854948469, 0.1);
    checkPayoffAgainstTheIntegral(ext::make_shared<GapPayoff>(Option::Call, 50.0, 45.0), 0.20, 0.005, 179.98, 30,
                                  99.8351993442);
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Put, 200.0), 0.20, 0.2, -5.02, 3652,
                                  119.828763641, 0.1);
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), 0.20, 0.001, -1000.02, 30,
                                  99.6606191070);
    // above x = 0.1, below t/nu = 10
    checkPayoffAgainstTheIntegral(ext::make_shared<GapPayoff>(Option::Call, 50.0, 45.0), 0.20, 0.2, 4.48, 365,
                                  96.9485766870, 0.1);
    checkPayoffAgainstTheIntegral(ext::make_shared<GapPayoff>(Option::Call, 50.0, 45.0), 0.20, 0.01, 89.98, 30,
                                  99.7131641897, 0.001);
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Call, 200.0), 0.20, 0.0085,
                                  105.86235294117647, 30, 99.7617800687);
    checkPayoffAgainstTheIntegral(ext::make_shared<AssetOrNothingPayoff>(Option::Call, 200.0), 0.20, 0.04, 22.48, 30,
                                  88.5702790797, 0.001);
}

BOOST_AUTO_TEST_CASE(testStepsBelowATenth)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma engine where the step at the strike lies below x = 0.1...");

    // Where the forward crosses the strike, at x*, the Black-Scholes price steps between its values on either side of
    // the strike over about w = sigma / (|theta + sigma^2/2| sqrt(x*)) in u = ln x.  Below t/nu = 10, where such a step
    // is narrow and reaches below x = 0.1, a rule on x can have nodes either side of it, and its estimates then agree
    // on a value that misses it.  Until #594 the engine took that rule's estimate where the rule reported reaching its
    // accuracy, and priced the call struck at 70 4.16e-3 too high, the put struck at 200 a week out 4.62 times its
    // accuracy and the gap call struck at 130 7.36 times; over u uncut, where the rule reported falling short, the
    // asset-or-nothing call struck at 50 was 3.38 times too high, and the gap call at t/nu 0.7, below a shape of 1,
    // 4.37 times.  The engine takes that part over u, cut at x* e^(-8 w) and x* e^(8 w): cut at x* alone, the put
    // struck at 200 thirty days out is 811 times its accuracy off, and cut 4 widths either side, the asset-or-nothing
    // call struck at 90 1.43 times.  The expected values are the engine's own integral at 1e-12 of each value; by
    // parity, from the puts, the calls' agree to within 5.9e-13.
    Settings::instance().evaluationDate() = Date(10, November, 2026);

    checkAgainstTheIntegral(Actual365Fixed(), 0.20, 0.035, 22.837142857142858, 14, 70.0, 60.6304698211, 30.5730348055);
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Put, 200.0), 0.20, 0.018,
                                  -55.57555555555556, 7, 100.011339200, 0.001);
    checkPayoffAgainstTheIntegral(ext::make_shared<GapPayoff>(Option::Call, 130.0, 117.0), 0.20, 0.004, -50.02, 14,
                                  15.2832321693, 0.1);
    checkPayoffAgainstTheIntegral(ext::make_shared<AssetOrNothingPayoff>(Option::Call, 90.0), 0.20, 0.004, 49.98, 14,
                                  65.0279446493);
    checkPayoffAgainstTheIntegral(ext::make_shared<AssetOrNothingPayoff>(Option::Call, 50.0), 0.20, 0.0085,
                                  -117.6670588235294, 30, 93.5100347756, 1.0);
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Put, 200.0), 0.20, 0.0085,
                                  -117.6670588235294, 30, 157.546519132);
    checkPayoffAgainstTheIntegral(ext::make_shared<GapPayoff>(Option::Call, 110.0, 99.0), 0.20, 0.027397260273972605,
                                  18.23, 7, 20.3742929080, 0.1);
}

// A day counter that counts each day as a minute, a year fraction of days / 525,600, so that an option expiring days
// after the evaluation date expires as many minutes after it.
class DaysAsMinutes : public DayCounter
{
    class Impl final : public DayCounter::Impl
    {
      public:
        std::string name() const override { return "days as minutes"; }
        Time yearFraction(const Date& d1, const Date& d2, const Date&, const Date&) const override
        {
            return (d2 - d1) / 525600.0;
        }
    };

  public:
    DaysAsMinutes() : DayCounter(ext::make_shared<Impl>()) {}
};

BOOST_AUTO_TEST_CASE(testShortExpiries)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma engine on options expiring within minutes or days...");

    // Where t is far below x = 0.1, a rule on x over [0, 0.1] can have too few nodes on the gamma pdf's mass, or none,
    // and its estimates then agree on a value that misses it.  Until #584 the engine priced the call struck at 100 a
    // minute out at about 0 for 0.0106, the call struck at 99.5 ten minutes out at 0.480 for 0.500, the call struck at
    // 101.5 four hours out 3.64 times its accuracy too high and the asset-or-nothing call two days out 1.54 times too
    // low.  Below t = 0.01 the engine takes that part over u = ln x, cut from a shape of 1 at t, where the pdf over u
    // peaks: without that cut, the cash-or-nothing call is 1.94 times its accuracy too low.  The expected values are
    // the engine's own integral at 1e-12 of each value or of 1, whichever is the larger; by parity, from the puts, the
    // calls' agree to within 2.6e-13.
    Settings::instance().evaluationDate() = Date(10, November, 2026);

    const DaysAsMinutes minutes;
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), 0.20,
                                  6.341958396752917e-07, -0.1, 1, 0.0105612506440, 1e-5, minutes);
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Call, 99.5), 0.20,
                                  1.2683916793505836e-05, -0.1, 10, 0.500060025781, 1e-5, minutes);
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Call, 101.5), 0.20,
                                  4.6123333794566666e-05, 0.1, 240, 9.90087105229e-5, 1e-5, minutes);
    checkPayoffAgainstTheIntegral(ext::make_shared<AssetOrNothingPayoff>(Option::Call, 99.5), 0.20, 2.0 / 365.0 / 3.0,
                                  -0.1, 2, 65.8668391000);
    checkPayoffAgainstTheIntegral(ext::make_shared<CashOrNothingPayoff>(Option::Call, 101.5, 10.0), 0.20,
                                  0.0006061374782835969, 0.1, 3154, 1.63097749859, 0.1, minutes);
}

BOOST_AUTO_TEST_CASE(testStepsAboveATenth)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma engine where the step at the strike lies above x = 0.1...");

    // Where the forward crosses the strike, at x*, the Black-Scholes price steps between its values on either side of
    // the strike over about w = sigma / (|theta + sigma^2/2| sqrt(x*)) in u = ln x.  Above x = 0.1 below t/nu = 10 the
    // engine cut its range at x* until #600, and where w was small the step's upper half lay at the start of the piece
    // above x*, whose first nodes lay past it: until #604 it priced the cash-or-nothing call struck at 135.463 155
    // times its accuracy too high, and the asset-or-nothing call at an accuracy of 1e-7 256 times.  Where x* lay a few
    // widths below 0.1, the step's part above 0.1 lay at the start of the range from 0.1, which nothing cut near it:
    // until #597 the asset-or-nothing call struck at 3.86697e12, worth 41.1, was 6.72 times its accuracy too high.  The
    // engine now cuts that range at the step's ends, x* e^(-8 w) and x* e^(8 w), as below 0.1, and since #600 takes it
    // over u: without the lower end one of the rows below fails, without the upper end two, without both one, and with
    // both at two widths one; on x, until #600, two, all twelve, eleven and six did.  The points are put in order, and
    // a point left after a larger one cuts nothing: with the last point left out of the order two of the rows below
    // fail, and with each point moved back at most one place one.  The expected values are the integral over the whole
    // pdf, over u, by composite Gauss-Legendre rules on pieces cut at t, nu, a call's mean, and at x* and where d1 and
    // d2 cross 0, each of those also at 1, 2, 4, 8, 16 and 32 widths either side, apart from QuantLib.  Adaptive
    // Gauss-Kronrod rules over u on pieces cut at those points alone, the calls from the puts by parity, agree to
    // within 5.9e-6 of the accuracy on the first ten rows, and miss the last two by 13.7 and 4.31 times it, half of
    // each one's step lying at the end of a long piece.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    struct Row
    {
        ext::shared_ptr<StrikedTypePayoff> payoff;
        Real sigma, nu, theta;
        Integer days;
        Real expected, accuracy;
    };
    const Row rows[] = {
        {ext::make_shared<CashOrNothingPayoff>(Option::Call, 135.463, 10.0), 0.0133512, 0.0787534, 11.7392, 18,
         0.585695099895, 1e-5},
        {ext::make_shared<CashOrNothingPayoff>(Option::Call, 123.451, 10.0), 0.0103777, 0.0971953, 9.75859, 28,
         0.440802120923, 1e-5},
        {ext::make_shared<CashOrNothingPayoff>(Option::Call, 5.47045, 10.0), 0.0103708, 0.112093, -23.2652, 20,
         9.00837095145, 1e-5},
        {ext::make_shared<AssetOrNothingPayoff>(Option::Call, 5.90611), 0.0101217, 0.0153193, 59.4616, 44,
         99.7288450527, 1e-7},
        {ext::make_shared<PlainVanillaPayoff>(Option::Call, 77.7763), 0.0101438, 0.0157689, 60.0494, 23, 99.2809512514,
         1e-7},
        {ext::make_shared<AssetOrNothingPayoff>(Option::Call, 34.1025), 0.0148862, 0.13955, -16.6868, 49, 95.9563294127,
         1e-3},
        {ext::make_shared<GapPayoff>(Option::Put, 90.5052, 81.45468), 0.0141722, 0.0115272, 80.3028, 20, 80.5177834104,
         1e-5},
        {ext::make_shared<GapPayoff>(Option::Call, 83.6331, 75.26979), 0.00180172, 0.124989, 7.22767, 27, 58.4758085409,
         1e-5},
        {ext::make_shared<AssetOrNothingPayoff>(Option::Call, 3.86697e12), 0.2, 0.002, 399.98, 7, 41.1458523226, 1e-5},
        {ext::make_shared<AssetOrNothingPayoff>(Option::Call, 4.25035e12), 0.2, 0.002, 399.98, 7, 40.8575792823, 1e-3},
        {ext::make_shared<AssetOrNothingPayoff>(Option::Call, 176.094), 0.00291178, 0.0142744, 63.6471, 27,
         99.0299640704, 1e-5},
        {ext::make_shared<PlainVanillaPayoff>(Option::Put, 706.072), 0.00113462, 0.0837453, -34.9467, 259,
         665.789909221, 1e-7},
    };
    for (const Row& row : rows)
        checkPayoffAgainstTheIntegral(row.payoff, row.sigma, row.nu, row.theta, row.days, row.expected, row.accuracy);
}

BOOST_AUTO_TEST_CASE(testWhereThePdfFactorUnderflows)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma engine where the gamma pdf's factor exp(-x/nu) underflows...");

    // Below t/nu = 10 the search for the upper limit steps from 15 sqrt(nu t) until the integrand times the pdf's decay
    // length is below its target.  From x/nu of about 745 the pdf's factor exp(-x/nu) underflows to 0, while a vanilla,
    // asset-or-nothing or gap call's forward grows like exp((theta + sigma^2/2) x): where nu (theta + sigma^2/2) nears
    // 1 the forward can still be finite there, and the integrand far above the target.  Until #605 the integrand took
    // that factor apart from the pdf's other terms and read 0 past 745 nu: the search stopped at its first step past
    // it, short of where the forward overflows and the call is taken from its put, and the rule above 0.1 met the
    // integrand's drop to 0 inside its range and threw on the first four options, whose steps lie between the two.
    // The search's bound on the integrand read 0 there too: the last, whose forward crosses its strike at x = 7.493,
    // between 745 nu = 7.451 and where the forward overflows, 7.517, priced at 0.  The expected values are taken as in
    // testStepsAboveATenth; the adaptive rules agree with the first four to within 1.1e-6 of the accuracy and are 16.9
    // times it high on the last, whose value agrees to 1e-10 with its limit as sigma goes to 0, the discounted spot
    // times the mass above where d1 is 0 of the gamma pdf weighted by the forward.
    Settings::instance().evaluationDate() = Date(10, November, 2026);

    checkPayoffAgainstTheIntegral(ext::make_shared<AssetOrNothingPayoff>(Option::Call, 704.295), 0.0200179, 0.0147282,
                                  65.6236, 47, 99.7423869656);
    checkPayoffAgainstTheIntegral(ext::make_shared<AssetOrNothingPayoff>(Option::Call, 5.30195), 0.00161897, 0.0060979,
                                  157.960, 19, 99.8957045503);
    checkPayoffAgainstTheIntegral(ext::make_shared<AssetOrNothingPayoff>(Option::Call, 15.7836), 0.0011689, 0.57854,
                                  1.65335, 1870, 90.2604168411);
    checkPayoffAgainstTheIntegral(ext::make_shared<PlainVanillaPayoff>(Option::Call, 180.178), 0.00172231, 0.108811,
                                  9.08088, 337, 98.1703684323);
    checkPayoffAgainstTheIntegral(ext::make_shared<AssetOrNothingPayoff>(Option::Call, 1.64236e307), 0.001, 0.01,
                                  98.8599995, 31, 44.6945964950);
}

BOOST_AUTO_TEST_CASE(testLongPiecesAboveATenth)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma engine where a piece above x = 0.1 runs far past its start...");

    // Until #600 the engine took its integral above x = 0.1 below t/nu = 10 on x in pieces, and a rule on x spreads its
    // nodes evenly over a piece: where a piece ran thousands of times as far as its start, the value at its start lay
    // before the rule's first node.  The three calls at nu 1e6 ten years out were 1.65, 5.19 and 2.00 times their
    // accuracy low, and the other six 1.14 to 5.55 times off.  The engine now takes that part over u = ln x in pieces,
    // as below 0.1; on x with the same cuts, eight of the nine still fail.  The expected values are taken as in
    // testStepsAboveATenth.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    struct Row
    {
        ext::shared_ptr<StrikedTypePayoff> payoff;
        Real sigma, nu, theta;
        Integer days;
        Real expected, accuracy;
    };
    const Row rows[] = {
        {ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), 0.2, 1e6, -0.1, 3650, 21.2266304871, 1e-5},
        {ext::make_shared<AssetOrNothingPayoff>(Option::Call, 100.0), 0.2, 1e6, -0.1, 3650, 81.8723340390, 1e-5},
        {ext::make_shared<GapPayoff>(Option::Call, 100.0, 90.0), 0.2, 1e6, -0.1, 3650, 27.2912008423, 1e-5},
        {ext::make_shared<AssetOrNothingPayoff>(Option::Put, 71.2603), 0.0507064, 3713.62, -0.0012852, 48,
         0.0024585036638, 1e-5},
        {ext::make_shared<AssetOrNothingPayoff>(Option::Call, 599.721), 0.621255, 2333.67, -0.192978, 395,
         0.225573194944, 1e-3},
        {ext::make_shared<GapPayoff>(Option::Put, 61.9501, 55.75509), 0.0933378, 12790.7, -0.0042854, 30,
         0.00112602605532, 1e-5},
        {ext::make_shared<GapPayoff>(Option::Put, 5.11178, 4.600602), 0.17711, 14891.6, -0.0156219, 3,
         8.91103999949e-06, 1e-7},
        {ext::make_shared<GapPayoff>(Option::Call, 143.588, 129.2292), 0.0454146, 11949.1, -0.00103136, 32,
         0.00155336318725, 1e-5},
        {ext::make_shared<PlainVanillaPayoff>(Option::Put, 48.3297), 0.594487, 318.164, -0.176678, 81, 0.102514263076,
         1e-3},
    };
    for (const Row& row : rows)
        checkPayoffAgainstTheIntegral(row.payoff, row.sigma, row.nu, row.theta, row.days, row.expected, row.accuracy);
}

BOOST_AUTO_TEST_CASE(testRefusesInvalidInputs)
{
    BOOST_TEST_MESSAGE("Testing that the variance-gamma engine refuses a spot or a discount that isn't positive and "
                       "finite, and nu (theta + sigma^2/2) of 1 or more...");

    // Where the forward leaves a double's range the engine takes the Black-Scholes price's limits
    // (testForwardsOutOfRange).  With a spot or a discount of 0, or infinite, the forward is 0 or infinite at every
    // gamma time, and at nu (theta + sigma^2/2) of 1, where omega is -infinity, it is 0 wherever it is defined, so the
    // limits alone would price these options: at a spot of 0 a put at its discounted strike and a call at 0, and at
    // nu (theta + sigma^2/2) of 1 below t/nu = 10 a call at 0 beside such a put.  Until #586 BlackCalculator refused
    // each of them, or the rule failed, and it refused nu (theta + sigma^2/2) above 1, where omega isn't a number.
    // Each option is struck at 100 ten years out, at nu 1 (t/nu 10.0055) and 2 (t/nu 5.0027); a flat rate of 1e300
    // discounts to 0, and one of -1e300 to infinity.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dayCounter = Actual365Fixed();
    const Real infinity = std::numeric_limits<Real>::infinity(), notANumber = std::numeric_limits<Real>::quiet_NaN();
    struct Row
    {
        const char* what;
        Real spot, riskFreeRate, dividendYield, sigma, a; // a = nu (theta + sigma^2/2)
    };
    const Row rows[] = {
        {"a spot of 0", 0.0, 0.05, 0.02, 0.2, 0.12},
        {"an infinite spot", infinity, 0.05, 0.02, 0.2, 0.12},
        {"a spot that isn't a number", notANumber, 0.05, 0.02, 0.2, 0.12},
        {"a dividend discount of 0", 100.0, 0.05, 1e300, 0.2, 0.12},
        {"an infinite dividend discount", 100.0, 0.05, -1e300, 0.2, 0.12},
        {"a risk-free discount of 0", 100.0, 1e300, 0.02, 0.2, 0.12},
        {"an infinite risk-free discount", 100.0, -1e300, 0.02, 0.2, 0.12},
        {"nu (theta + sigma^2/2) of 1", 100.0, 0.05, 0.02, 0.5, 1.0},
        {"nu (theta + sigma^2/2) of 1.25", 100.0, 0.05, 0.02, 0.5, 1.25},
    };
    for (const Row& row : rows)
    {
        const Handle<YieldTermStructure> riskFree(ext::make_shared<FlatForward>(today, row.riskFreeRate, dayCounter));
        const Handle<YieldTermStructure> dividend(ext::make_shared<FlatForward>(today, row.dividendYield, dayCounter));
        for (Real nu : {1.0, 2.0})
        {
            // exact where the row's a is 1: 1 - 0.875 - 0.125 and 1 - 0.75 - 0.25
            const Real theta = row.a / nu - row.sigma * row.sigma / 2.0;
            const auto process = ext::make_shared<VarianceGammaProcess>(
                Handle<Quote>(ext::make_shared<SimpleQuote>(row.spot)), dividend, riskFree, row.sigma, nu, theta);
            for (Option::Type type : {Option::Put, Option::Call})
            {
                EuropeanOption option(ext::make_shared<PlainVanillaPayoff>(type, 100.0),
                                      ext::make_shared<EuropeanExercise>(today + 3652));
                option.setPricingEngine(ext::make_shared<VarianceGammaEngine>(process));
                Real calculated = Null<Real>();
                try
                {
                    calculated = option.NPV();
                }
                catch (Error&)
                {
                    continue;
                }
                BOOST_ERROR("the engine priced a " << type << " on " << row.what << " at nu " << nu << ": "
                                                   << calculated);
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
