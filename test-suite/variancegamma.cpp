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

BOOST_AUTO_TEST_CASE(testExpiriesShorterThanNu)
{
    BOOST_TEST_MESSAGE("Testing the variance-gamma engine on expiries shorter than nu...");

    // Where t < nu the gamma density is infinite at 0, and much of its mass lies very close to it.  The expected
    // values are the engine's own integral, taken over y = x^(t/nu), on which the density has no singularity, by an
    // adaptive Gauss-Kronrod rule to 1e-12 and by a 2,000,000-segment rule, and with its part below x = 0.1 taken
    // over ln x by an adaptive Gauss-Kronrod rule: the three agree to 4.1e-10.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Real spot = 100.0;
    const Real tolerance = 1e-5; // the engine's default absolute accuracy

    const auto check = [&](const DayCounter& dayCounter, Real sigma, Real nu, Real theta, Integer days, Real strike,
                           Real expectedCall, Real expectedPut)
    {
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
                BOOST_ERROR(std::setprecision(12)
                            << type << " struck at " << strike << " expiring on " << expiry << ", on "
                            << dayCounter.name() << " at sigma " << sigma << ", nu " << nu << " and theta " << theta
                            << ":\n    calculated: " << calculated << "\n    expected:   " << expected
                            << "\n    tolerance:  " << tolerance);
        }
        // the integral keeps put-call parity exactly
        const Real forward = spot * dividend->discount(expiry) - strike * riskFree->discount(expiry);
        if (std::fabs(npv[0] - npv[1] - forward) > 2.0 * tolerance)
            BOOST_ERROR(std::setprecision(12)
                        << "put-call parity struck at " << strike << " expiring on " << expiry << ", on "
                        << dayCounter.name() << " at sigma " << sigma << ", nu " << nu << " and theta " << theta
                        << ":\n    call less put: " << npv[0] - npv[1] << "\n    forward:       " << forward);
    };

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
        check(Actual365Fixed(), 0.20, 0.10, -0.10, row.days, row.strike, row.call, row.put);

    // At t/nu = 0.49, a put whose part below 0.1 is 4.3e-4 off where the rule there takes its first estimates on the
    // whole range or its halves, not its eighths; until #570 the engine priced it 0.037 low.
    check(Thirty360(Thirty360::BondBasis), 0.80, 0.50, -0.30, 91, 130.0, 6.02049257519, 34.9166632236);
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
