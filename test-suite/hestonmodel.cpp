/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2005, 2007, 2009, 2010, 2012, 2014, 2017 Klaus Spanderen
 Copyright (C) 2022 Ignacio Anguita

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
#include <ql/instruments/barrieroption.hpp>
#include <ql/instruments/vanillaoption.hpp>
#include <ql/math/functional.hpp>
#include <ql/math/integrals/gausslobattointegral.hpp>
#include <ql/math/optimization/differentialevolution.hpp>
#include <ql/math/optimization/levenbergmarquardt.hpp>
#include <ql/math/randomnumbers/rngtraits.hpp>
#include <ql/methods/finitedifferences/operators/numericaldifferentiation.hpp>
#include <ql/methods/montecarlo/pathgenerator.hpp>
#include <ql/models/equity/hestonmodel.hpp>
#include <ql/models/equity/hestonmodelhelper.hpp>
#include <ql/models/equity/piecewisetimedependenthestonmodel.hpp>
#include <ql/pricingengines/barrier/fdblackscholesbarrierengine.hpp>
#include <ql/pricingengines/barrier/fdhestonbarrierengine.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/vanilla/analyticdividendeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/analytichestonengine.hpp>
#include <ql/pricingengines/vanilla/analyticpdfhestonengine.hpp>
#include <ql/pricingengines/vanilla/analyticptdhestonengine.hpp>
#include <ql/pricingengines/vanilla/coshestonengine.hpp>
#include <ql/pricingengines/vanilla/exponentialfittinghestonengine.hpp>
#include <ql/pricingengines/vanilla/fdblackscholesvanillaengine.hpp>
#include <ql/pricingengines/vanilla/fdhestonvanillaengine.hpp>
#include <ql/pricingengines/vanilla/hestonexpansionengine.hpp>
#include <ql/pricingengines/vanilla/mceuropeanhestonengine.hpp>
#include <ql/processes/hestonprocess.hpp>
#include <ql/quotes/simplequote.hpp>
#include <ql/termstructures/volatility/equityfx/hestonblackvolsurface.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/termstructures/yield/zerocurve.hpp>
#include <ql/time/calendars/nullcalendar.hpp>
#include <ql/time/calendars/target.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/time/daycounters/actualactual.hpp>
#include <ql/time/period.hpp>
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <utility>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(HestonModelTests)

struct CalibrationMarketData
{
    Handle<Quote> s0;
    Handle<YieldTermStructure> riskFreeTS, dividendYield;
    std::vector<ext::shared_ptr<CalibrationHelper>> options;
};

CalibrationMarketData getDAXCalibrationMarketData()
{
    /* this example is taken from A. Sepp
       Pricing European-Style Options under Jump Diffusion Processes
       with Stochstic Volatility: Applications of Fourier Transform
       http://math.ut.ee/~spartak/papers/stochjumpvols.pdf
    */

    Date settlementDate(Settings::instance().evaluationDate());

    DayCounter dayCounter = Actual365Fixed();
    Calendar calendar = TARGET();

    Integer t[] = {13, 41, 75, 165, 256, 345, 524, 703};
    Rate r[] = {0.0357, 0.0349, 0.0341, 0.0355, 0.0359, 0.0368, 0.0386, 0.0401};

    std::vector<Date> dates;
    std::vector<Rate> rates;
    dates.push_back(settlementDate);
    rates.push_back(0.0357);
    Size i;
    for (i = 0; i < 8; ++i)
    {
        dates.push_back(settlementDate + t[i]);
        rates.push_back(r[i]);
    }
    Handle<YieldTermStructure> riskFreeTS(ext::make_shared<ZeroCurve>(dates, rates, dayCounter));

    Handle<YieldTermStructure> dividendYield(flatRate(settlementDate, 0.0, dayCounter));

    Volatility v[] = {0.6625, 0.4875, 0.4204, 0.3667, 0.3431, 0.3267, 0.3121, 0.3121, 0.6007, 0.4543, 0.3967, 0.3511,
                      0.3279, 0.3154, 0.2984, 0.2921, 0.5084, 0.4221, 0.3718, 0.3327, 0.3155, 0.3027, 0.2919, 0.2889,
                      0.4541, 0.3869, 0.3492, 0.3149, 0.2963, 0.2926, 0.2819, 0.2800, 0.4060, 0.3607, 0.3330, 0.2999,
                      0.2887, 0.2811, 0.2751, 0.2775, 0.3726, 0.3396, 0.3108, 0.2781, 0.2788, 0.2722, 0.2661, 0.2686,
                      0.3550, 0.3277, 0.3012, 0.2781, 0.2781, 0.2661, 0.2661, 0.2681, 0.3428, 0.3209, 0.2958, 0.2740,
                      0.2688, 0.2627, 0.2580, 0.2620, 0.3302, 0.3062, 0.2799, 0.2631, 0.2573, 0.2533, 0.2504, 0.2544,
                      0.3343, 0.2959, 0.2705, 0.2540, 0.2504, 0.2464, 0.2448, 0.2462, 0.3460, 0.2845, 0.2624, 0.2463,
                      0.2425, 0.2385, 0.2373, 0.2422, 0.3857, 0.2860, 0.2578, 0.2399, 0.2357, 0.2327, 0.2312, 0.2351,
                      0.3976, 0.2860, 0.2607, 0.2356, 0.2297, 0.2268, 0.2241, 0.2320};

    Handle<Quote> s0(ext::make_shared<SimpleQuote>(4468.17));
    Real strike[] = {3400, 3600, 3800, 4000, 4200, 4400, 4500, 4600, 4800, 5000, 5200, 5400, 5600};

    std::vector<ext::shared_ptr<CalibrationHelper>> options;

    for (Size s = 0; s < 13; ++s)
    {
        for (Size m = 0; m < 8; ++m)
        {
            Handle<Quote> vol(ext::make_shared<SimpleQuote>(v[s * 8 + m]));

            Period maturity((int)((t[m] + 3) / 7.), Weeks); // round to weeks
            options.push_back(ext::make_shared<HestonModelHelper>(maturity, calendar, s0, strike[s], vol, riskFreeTS,
                                                                  dividendYield,
                                                                  BlackCalibrationHelper::ImpliedVolError));
        }
    }

    CalibrationMarketData marketData = {s0, riskFreeTS, dividendYield, options};

    return marketData;
}

struct HestonProcessDiscretizationDesc
{
    HestonProcess::Discretization discretization;
    Size nSteps;
    std::string name;
};

struct HestonParameter
{
    Real v0, kappa, theta, sigma, rho;
};

void reportOnIntegrationMethodTest(VanillaOption& option,
                                   const ext::shared_ptr<HestonModel>& model,
                                   const AnalyticHestonEngine::Integration& integration,
                                   AnalyticHestonEngine::ComplexLogFormula formula,
                                   bool isAdaptive,
                                   Real expected,
                                   Real tol,
                                   Size valuations,
                                   const std::string& method)
{

    if (integration.isAdaptiveIntegration() != isAdaptive)
        BOOST_ERROR(method << " is not an adaptive integration routine");

    const ext::shared_ptr<AnalyticHestonEngine> engine =
        ext::make_shared<AnalyticHestonEngine>(model, formula, integration, 1e-9);

    option.setPricingEngine(engine);
    const Real calculated = option.NPV();

    const Real error = std::fabs(calculated - expected);

    if (std::isnan(error) || error > tol)
    {
        BOOST_ERROR("failed to reproduce simple Heston Pricing with "
                    << "\n    integration method: " << method << std::setprecision(12) << "\n    expected          : "
                    << expected << "\n    calculated        : " << calculated << "\n    error             : " << error);
    }

    if (valuations != Null<Size>() && valuations != engine->numberOfEvaluations())
    {
        BOOST_ERROR("nubmer of function evaluations does not match "
                    << "\n    integration method      : " << method << "\n    expected function calls : " << valuations
                    << "\n    number of function calls: " << engine->numberOfEvaluations());
    }
}

class LogCharacteristicFunction
{
  public:
    LogCharacteristicFunction(Size n, Time t, ext::shared_ptr<COSHestonEngine> engine)
    : t_(t), alpha_(0.0, 1.0), engine_(std::move(engine))
    {
        for (Size i = 1; i < n; ++i, alpha_ *= std::complex<Real>(0, 1))
            ;
    }

    Real operator()(Real u) const { return (std::log(engine_->chF(u, t_)) / alpha_).real(); }

  private:
    const Time t_;
    std::complex<Real> alpha_;
    const ext::shared_ptr<COSHestonEngine> engine_;
};

class HestonIntegrationMaxBoundTestFct
{
  public:
    explicit HestonIntegrationMaxBoundTestFct(Real maxBound)
    : maxBound_(maxBound), callCounter_(ext::make_shared<Size>(Size(0)))
    {
    }

    Real operator()()
    {
        ++(*callCounter_);
        return maxBound_;
    }

    Size getCallCounter() const { return *callCounter_; }

  private:
    const Real maxBound_;
    const ext::shared_ptr<Size> callCounter_;
};


BOOST_AUTO_TEST_CASE(testBlackCalibration)
{
    BOOST_TEST_MESSAGE("Testing Heston model calibration using a flat volatility surface...");

    /* calibrate a Heston model to a constant volatility surface without
       smile. expected result is a vanishing volatility of the volatility.
       In addition theta and v0 should be equal to the constant variance */

    DayCounter dayCounter = Actual360();
    Calendar calendar = NullCalendar();

    Handle<YieldTermStructure> riskFreeTS(flatRate(0.04, dayCounter));
    Handle<YieldTermStructure> dividendTS(flatRate(0.50, dayCounter));

    std::vector<Period> optionMaturities = {1 * Months, 2 * Months, 3 * Months, 6 * Months,
                                            9 * Months, 1 * Years,  2 * Years};

    std::vector<ext::shared_ptr<CalibrationHelper>> options;
    Handle<Quote> s0(ext::make_shared<SimpleQuote>(1.0));
    Handle<Quote> vol(ext::make_shared<SimpleQuote>(0.1));
    Volatility volatility = vol->value();

    for (auto& optionMaturitie : optionMaturities)
    {
        for (Real moneyness = -1.0; moneyness < 2.0; moneyness += 1.0)
        {
            const Time tau = dayCounter.yearFraction(riskFreeTS->referenceDate(),
                                                     calendar.advance(riskFreeTS->referenceDate(), optionMaturitie));
            const Real fwdPrice = s0->value() * dividendTS->discount(tau) / riskFreeTS->discount(tau);
            const Real strikePrice = fwdPrice * std::exp(-moneyness * volatility * std::sqrt(tau));

            options.push_back(ext::make_shared<HestonModelHelper>(optionMaturitie, calendar, s0, strikePrice, vol,
                                                                  riskFreeTS, dividendTS));
        }
    }

    for (Real sigma = 0.1; sigma < 0.7; sigma += 0.2)
    {
        const Real v0 = 0.01;
        const Real kappa = 0.2;
        const Real theta = 0.02;
        const Real rho = -0.75;

        ext::shared_ptr<HestonProcess> process(
            ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho));

        ext::shared_ptr<HestonModel> model(ext::make_shared<HestonModel>(process));
        ext::shared_ptr<PricingEngine> engine(ext::make_shared<AnalyticHestonEngine>(model, 96));

        for (auto& option : options)
            ext::dynamic_pointer_cast<BlackCalibrationHelper>(option)->setPricingEngine(engine);

        LevenbergMarquardt om(1e-8, 1e-8, 1e-8);
        model->calibrate(options, om, EndCriteria(400, 40, 1.0e-8, 1.0e-8, 1.0e-8));

        Real tolerance = 3.0e-3;

        if (model->sigma() > tolerance)
        {
            BOOST_ERROR("Failed to reproduce expected sigma" << "\n    calculated: " << model->sigma()
                                                             << "\n    expected:   " << 0.0
                                                             << "\n    tolerance:  " << tolerance);
        }

        if (std::fabs(model->kappa() * (model->theta() - volatility * volatility)) > tolerance)
        {
            BOOST_ERROR("Failed to reproduce expected theta" << "\n    calculated: " << model->theta()
                                                             << "\n    expected:   " << volatility * volatility);
        }

        if (std::fabs(model->v0() - volatility * volatility) > tolerance)
        {
            BOOST_ERROR("Failed to reproduce expected v0" << "\n    calculated: " << model->v0()
                                                          << "\n    expected:   " << volatility * volatility);
        }
    }
}

BOOST_AUTO_TEST_CASE(testDAXCalibration)
{

    BOOST_TEST_MESSAGE("Testing Heston model calibration using DAX volatility data...");

    Date settlementDate(5, July, 2002);
    Settings::instance().evaluationDate() = settlementDate;

    CalibrationMarketData marketData = getDAXCalibrationMarketData();

    const Handle<YieldTermStructure> riskFreeTS = marketData.riskFreeTS;
    const Handle<YieldTermStructure> dividendTS = marketData.dividendYield;
    const Handle<Quote> s0 = marketData.s0;

    const std::vector<ext::shared_ptr<CalibrationHelper>>& options = marketData.options;

    const Real v0 = 0.1;
    const Real kappa = 1.0;
    const Real theta = 0.1;
    const Real sigma = 0.5;
    const Real rho = -0.5;

    const ext::shared_ptr<HestonProcess> process(
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho));

    const ext::shared_ptr<HestonModel> model(ext::make_shared<HestonModel>(process));

    const ext::shared_ptr<PricingEngine> engines[] = {ext::make_shared<AnalyticHestonEngine>(model, 64),
                                                      ext::make_shared<COSHestonEngine>(model, 12, 75),
                                                      ext::make_shared<ExponentialFittingHestonEngine>(model)};

    const Array params = model->params();
    for (const auto& engine : engines)
    {
        model->setParams(params);
        for (const auto& option : options)
            ext::dynamic_pointer_cast<BlackCalibrationHelper>(option)->setPricingEngine(engine);

        LevenbergMarquardt om(1e-8, 1e-8, 1e-8);
        model->calibrate(options, om, EndCriteria(400, 40, 1.0e-8, 1.0e-8, 1.0e-8));

        Real sse = 0;
        for (Size i = 0; i < 13 * 8; ++i)
        {
            const Real diff = options[i]->calibrationError() * 100.0;
            sse += diff * diff;
        }
        Real expected = 177.2; // see article by A. Sepp.
        if (std::fabs(sse - expected) > 1.0)
        {
            BOOST_FAIL("Failed to reproduce calibration error" << "\n    calculated: " << sse
                                                               << "\n    expected:   " << expected);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticVsBlack)
{
    BOOST_TEST_MESSAGE("Testing analytic Heston engine against Black formula...");

    Date settlementDate = Settings::instance().evaluationDate();

    DayCounter dayCounter = ActualActual(ActualActual::ISDA);
    Date exerciseDate = settlementDate + 6 * Months;

    ext::shared_ptr<StrikedTypePayoff> payoff(ext::make_shared<PlainVanillaPayoff>(Option::Put, 30));
    ext::shared_ptr<Exercise> exercise(ext::make_shared<EuropeanExercise>(exerciseDate));

    Handle<YieldTermStructure> riskFreeTS(flatRate(0.1, dayCounter));
    Handle<YieldTermStructure> dividendTS(flatRate(0.04, dayCounter));

    Handle<Quote> s0(ext::make_shared<SimpleQuote>(32.0));

    const Real v0 = 0.05;
    const Real kappa = 5.0;
    const Real theta = 0.05;
    const Real sigma = 1.0e-4;
    const Real rho = 0.0;

    ext::shared_ptr<HestonProcess> process(
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho));

    VanillaOption option(payoff, exercise);
    ext::shared_ptr<PricingEngine> engine(
        ext::make_shared<AnalyticHestonEngine>(ext::make_shared<HestonModel>(process), 144));

    option.setPricingEngine(engine);
    Real calculated = option.NPV();

    Real yearFraction = dayCounter.yearFraction(settlementDate, exerciseDate);
    Real forwardPrice = 32 * std::exp((0.1 - 0.04) * yearFraction);
    Real expected = blackFormula(payoff->optionType(), payoff->strike(), forwardPrice, std::sqrt(0.05 * yearFraction)) *
                    std::exp(-0.1 * yearFraction);
    Real error = std::fabs(calculated - expected);
    Real tolerance = 2.0e-7;
    if (error > tolerance)
    {
        BOOST_FAIL("failed to reproduce Black price with AnalyticHestonEngine"
                   << "\n    calculated: " << calculated << "\n    expected:   " << expected
                   << "\n    error:      " << std::scientific << error);
    }

    engine = ext::make_shared<FdHestonVanillaEngine>(ext::make_shared<HestonModel>(process), 200, 200, 100);
    option.setPricingEngine(engine);

    calculated = option.NPV();
    error = std::fabs(calculated - expected);
    tolerance = 1.0e-3;
    if (error > tolerance)
    {
        BOOST_FAIL("failed to reproduce Black price with FdHestonVanillaEngine"
                   << "\n    calculated: " << calculated << "\n    expected:   " << expected
                   << "\n    error:      " << std::scientific << error);
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticVsCached)
{
    BOOST_TEST_MESSAGE("Testing analytic Heston engine against cached values...");

    Date settlementDate(27, December, 2004);
    Settings::instance().evaluationDate() = settlementDate;
    DayCounter dayCounter = ActualActual(ActualActual::ISDA);
    Date exerciseDate(28, March, 2005);

    ext::shared_ptr<StrikedTypePayoff> payoff(ext::make_shared<PlainVanillaPayoff>(Option::Call, 1.05));
    ext::shared_ptr<Exercise> exercise(ext::make_shared<EuropeanExercise>(exerciseDate));

    Handle<YieldTermStructure> riskFreeTS(flatRate(0.0225, dayCounter));
    Handle<YieldTermStructure> dividendTS(flatRate(0.02, dayCounter));

    Handle<Quote> s0(ext::make_shared<SimpleQuote>(1.0));
    const Real v0 = 0.1;
    const Real kappa = 3.16;
    const Real theta = 0.09;
    const Real sigma = 0.4;
    const Real rho = -0.2;

    ext::shared_ptr<HestonProcess> process(
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho));

    VanillaOption option(payoff, exercise);

    ext::shared_ptr<AnalyticHestonEngine> engine(
        ext::make_shared<AnalyticHestonEngine>(ext::make_shared<HestonModel>(process), 64));

    option.setPricingEngine(engine);

    Real expected1 = 0.0404774515;
    Real calculated1 = option.NPV();
    Real tolerance = 1.0e-8;

    if (std::fabs(calculated1 - expected1) > tolerance)
    {
        BOOST_ERROR("Failed to reproduce cached analytic price" << "\n    calculated: " << calculated1
                                                                << "\n    expected:   " << expected1);
    }


    // reference values from www.wilmott.com, technical forum
    // search for "Heston or VG price check"

    Real K[] = {0.9, 1.0, 1.1};
    Real expected2[] = {0.1330371, 0.0641016, 0.0270645};
    Real calculated2[6];

    Size i;
    for (i = 0; i < 6; ++i)
    {
        Date exerciseDate(8 + i / 3, September, 2005);

        ext::shared_ptr<StrikedTypePayoff> payoff(ext::make_shared<PlainVanillaPayoff>(Option::Call, K[i % 3]));
        ext::shared_ptr<Exercise> exercise(ext::make_shared<EuropeanExercise>(exerciseDate));

        Handle<YieldTermStructure> riskFreeTS(flatRate(0.05, dayCounter));
        Handle<YieldTermStructure> dividendTS(flatRate(0.02, dayCounter));

        Real s = riskFreeTS->discount(0.7) / dividendTS->discount(0.7);
        Handle<Quote> s0(ext::make_shared<SimpleQuote>(s));

        ext::shared_ptr<HestonProcess> process(
            ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, 0.09, 1.2, 0.08, 1.8, -0.45));

        VanillaOption option(payoff, exercise);

        ext::shared_ptr<PricingEngine> engine(
            ext::make_shared<AnalyticHestonEngine>(ext::make_shared<HestonModel>(process)));

        option.setPricingEngine(engine);
        calculated2[i] = option.NPV();
    }

    // we are after the value for T=0.7
    Time t1 = dayCounter.yearFraction(settlementDate, Date(8, September, 2005));
    Time t2 = dayCounter.yearFraction(settlementDate, Date(9, September, 2005));

    for (i = 0; i < 3; ++i)
    {
        const Real interpolated = calculated2[i] + (calculated2[i + 3] - calculated2[i]) / (t2 - t1) * (0.7 - t1);

        if (std::fabs(interpolated - expected2[i]) > 100 * tolerance)
        {
            BOOST_ERROR("Failed to reproduce cached analytic prices:" << "\n    calculated: " << interpolated
                                                                      << "\n    expected:   " << expected2[i]);
        }
    }
}

BOOST_AUTO_TEST_CASE(testMcVsCached)
{
    BOOST_TEST_MESSAGE("Testing Monte Carlo Heston engine against cached values...");

    Date settlementDate(27, December, 2004);
    Settings::instance().evaluationDate() = settlementDate;

    DayCounter dayCounter = ActualActual(ActualActual::ISDA);
    Date exerciseDate(28, March, 2005);

    ext::shared_ptr<StrikedTypePayoff> payoff(ext::make_shared<PlainVanillaPayoff>(Option::Put, 1.05));
    ext::shared_ptr<Exercise> exercise(ext::make_shared<EuropeanExercise>(exerciseDate));

    Handle<YieldTermStructure> riskFreeTS(flatRate(0.7, dayCounter));
    Handle<YieldTermStructure> dividendTS(flatRate(0.4, dayCounter));

    Handle<Quote> s0(ext::make_shared<SimpleQuote>(1.05));

    ext::shared_ptr<HestonProcess> process(ext::make_shared<HestonProcess>(
        riskFreeTS, dividendTS, s0, 0.3, 1.16, 0.2, 0.8, 0.8, HestonProcess::QuadraticExponentialMartingale));

    VanillaOption option(payoff, exercise);

    ext::shared_ptr<PricingEngine> engine;
    engine = MakeMCEuropeanHestonEngine<PseudoRandom>(process)
                 .withStepsPerYear(11)
                 .withAntitheticVariate()
                 .withSamples(50000)
                 .withSeed(1234);

    option.setPricingEngine(engine);

    Real expected = 0.0632851308977151;
    Real calculated = option.NPV();
    Real errorEstimate = option.errorEstimate();
    Real tolerance = 7.5e-4;

    if (std::fabs(calculated - expected) > 2.34 * errorEstimate)
    {
        BOOST_ERROR("Failed to reproduce cached price" << "\n    calculated: " << calculated
                                                       << "\n    expected:   " << expected << " +/- " << errorEstimate);
    }

    if (errorEstimate > tolerance)
    {
        BOOST_ERROR("failed to reproduce error estimate" << "\n    calculated: " << errorEstimate
                                                         << "\n    expected:   " << tolerance);
    }
}

BOOST_AUTO_TEST_CASE(testFdBarrierVsCached, *precondition(if_speed(Fast)))
{
    BOOST_TEST_MESSAGE("Testing FD barrier Heston engine against cached values...");

    DayCounter dc = Actual360();
    Date today = Settings::instance().evaluationDate();

    Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    Handle<YieldTermStructure> rTS(flatRate(today, 0.08, dc));
    Handle<YieldTermStructure> qTS(flatRate(today, 0.04, dc));

    Date exDate = today + 180;
    ext::shared_ptr<Exercise> exercise(ext::make_shared<EuropeanExercise>(exDate));

    ext::shared_ptr<StrikedTypePayoff> payoff(ext::make_shared<PlainVanillaPayoff>(Option::Call, 90.0));

    ext::shared_ptr<HestonProcess> process(
        ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.25 * 0.25, 1.0, 0.25 * 0.25, 0.001, 0.0));

    ext::shared_ptr<PricingEngine> engine;
    engine = ext::make_shared<FdHestonBarrierEngine>(ext::make_shared<HestonModel>(process), 200, 400, 100);

    BarrierOption option(Barrier::DownOut, 95.0, 3.0, payoff, exercise);
    option.setPricingEngine(engine);

    Real calculated = option.NPV();
    Real expected = 9.0246;
    Real error = std::fabs(calculated - expected);
    if (error > 1.0e-3)
    {
        BOOST_FAIL("failed to reproduce cached price with FD Barrier engine"
                   << "\n    calculated: " << calculated << "\n    expected:   " << expected
                   << "\n    error:      " << std::scientific << error);
    }

    option = BarrierOption(Barrier::DownIn, 95.0, 3.0, payoff, exercise);
    option.setPricingEngine(engine);

    calculated = option.NPV();
    expected = 7.7627;
    error = std::fabs(calculated - expected);
    if (error > 1.0e-3)
    {
        BOOST_FAIL("failed to reproduce cached price with FD Barrier engine"
                   << "\n    calculated: " << calculated << "\n    expected:   " << expected
                   << "\n    error:      " << std::scientific << error);
    }
}

BOOST_AUTO_TEST_CASE(testFdVanillaVsCached)
{
    BOOST_TEST_MESSAGE("Testing FD vanilla Heston engine against cached values...");

    Date settlementDate(27, December, 2004);
    Settings::instance().evaluationDate() = settlementDate;

    DayCounter dayCounter = ActualActual(ActualActual::ISDA);
    Date exerciseDate(28, March, 2005);

    ext::shared_ptr<StrikedTypePayoff> payoff(ext::make_shared<PlainVanillaPayoff>(Option::Put, 1.05));
    ext::shared_ptr<Exercise> exercise(ext::make_shared<EuropeanExercise>(exerciseDate));

    Handle<YieldTermStructure> riskFreeTS(flatRate(0.7, dayCounter));
    Handle<YieldTermStructure> dividendTS(flatRate(0.4, dayCounter));

    Handle<Quote> s0(ext::make_shared<SimpleQuote>(1.05));

    VanillaOption option(payoff, exercise);

    ext::shared_ptr<HestonProcess> process(
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, 0.3, 1.16, 0.2, 0.8, 0.8));

    option.setPricingEngine(
        MakeFdHestonVanillaEngine(ext::make_shared<HestonModel>(process)).withTGrid(100).withXGrid(200).withVGrid(100));

    Real expected = 0.06325;
    Real calculated = option.NPV();
    Real error = std::fabs(calculated - expected);
    Real tolerance = 1.0e-4;

    if (error > tolerance)
    {
        BOOST_FAIL("failed to reproduce cached price with FD engine"
                   << "\n    calculated: " << calculated << "\n    expected:   " << expected
                   << "\n    error:      " << std::scientific << error);
    }
}

BOOST_AUTO_TEST_CASE(testFdVanillaWithDividendsVsCached)
{
    BOOST_TEST_MESSAGE("Testing FD vanilla Heston engine for discrete dividends...");

    Date settlementDate(27, December, 2004);
    Settings::instance().evaluationDate() = settlementDate;

    DayCounter dayCounter = ActualActual(ActualActual::ISDA);

    auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, 95.0);

    auto s0 = Handle<Quote>(ext::make_shared<SimpleQuote>(100.0));
    auto riskFreeTS = Handle<YieldTermStructure>(flatRate(0.05, dayCounter));
    auto dividendTS = Handle<YieldTermStructure>(flatRate(0.0, dayCounter));

    auto exerciseDate = Date(28, March, 2006);
    auto exercise = ext::make_shared<EuropeanExercise>(exerciseDate);

    std::vector<Date> dividendDates;
    std::vector<Real> dividends;
    for (Date d = settlementDate + 3 * Months; d < exercise->lastDate(); d += 6 * Months)
    {
        dividendDates.push_back(d);
        dividends.push_back(1.0);
    }

    auto process = ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, 0.04, 1.0, 0.04, 0.001, 0.0);

    VanillaOption option(payoff, exercise);
    option.setPricingEngine(MakeFdHestonVanillaEngine(ext::make_shared<HestonModel>(process))
                                .withCashDividends(dividendDates, dividends)
                                .withTGrid(200)
                                .withXGrid(400)
                                .withVGrid(100));

    Real calculated = option.NPV();
    // Value calculated with an independent FD framework, validated with
    // an independent MC framework
    Real expected = 12.946;
    Real error = std::fabs(calculated - expected);
    Real tolerance = 5.0e-3;

    if (error > tolerance)
    {
        BOOST_FAIL("failed to reproduce discrete dividend price with FD engine"
                   << "\n    calculated: " << calculated << "\n    expected:   " << expected
                   << "\n    error:      " << std::scientific << error);
    }
}

BOOST_AUTO_TEST_CASE(testFdAmerican)
{
    BOOST_TEST_MESSAGE("Testing FD vanilla Heston engine for american exercise...");

    Date settlementDate(27, December, 2004);
    Settings::instance().evaluationDate() = settlementDate;

    DayCounter dayCounter = ActualActual(ActualActual::ISDA);

    auto s0 = Handle<Quote>(ext::make_shared<SimpleQuote>(100.0));
    auto riskFreeTS = Handle<YieldTermStructure>(flatRate(0.05, dayCounter));
    auto dividendTS = Handle<YieldTermStructure>(flatRate(0.03, dayCounter));
    auto process = ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, 0.04, 1.0, 0.04, 0.001, 0.0);
    auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, 95.0);
    auto exerciseDate = Date(28, March, 2006);
    auto exercise = ext::make_shared<AmericanExercise>(settlementDate, exerciseDate);
    auto option = VanillaOption(payoff, exercise);
    option.setPricingEngine(
        MakeFdHestonVanillaEngine(ext::make_shared<HestonModel>(process)).withTGrid(200).withXGrid(400).withVGrid(100));
    Real calculated = option.NPV();

    Handle<BlackVolTermStructure> volTS(flatVol(settlementDate, 0.2, dayCounter));
    ext::shared_ptr<BlackScholesMertonProcess> ref_process(
        ext::make_shared<BlackScholesMertonProcess>(s0, dividendTS, riskFreeTS, volTS));
    ext::shared_ptr<PricingEngine> ref_engine(ext::make_shared<FdBlackScholesVanillaEngine>(ref_process, 200, 400));
    option.setPricingEngine(ref_engine);
    Real expected = option.NPV();

    Real error = std::fabs(calculated - expected);
    Real tolerance = 1.0e-3;

    if (error > tolerance)
    {
        BOOST_FAIL("failed to reproduce american option price with FD engine"
                   << "\n    calculated: " << calculated << "\n    expected:   " << expected
                   << "\n    error:      " << std::scientific << error);
    }
}

BOOST_AUTO_TEST_CASE(testKahlJaeckelCase, *precondition(if_speed(Fast)))
{
    BOOST_TEST_MESSAGE("Testing MC and FD Heston engines for the Kahl-Jaeckel example...");

    /* Example taken from Wilmott mag (Sept. 2005).
       "Not-so-complex logarithms in the Heston model",
       Example was also discussed within the Wilmott thread
       "QuantLib code is very high quatlity"
    */

    Date settlementDate(30, March, 2007);
    Settings::instance().evaluationDate() = settlementDate;

    DayCounter dayCounter = ActualActual(ActualActual::ISDA);
    Date exerciseDate(30, March, 2017);

    const ext::shared_ptr<StrikedTypePayoff> payoff(ext::make_shared<PlainVanillaPayoff>(Option::Call, 200));
    const ext::shared_ptr<Exercise> exercise(ext::make_shared<EuropeanExercise>(exerciseDate));

    VanillaOption option(payoff, exercise);


    Handle<YieldTermStructure> riskFreeTS(flatRate(0.0, dayCounter));
    Handle<YieldTermStructure> dividendTS(flatRate(0.0, dayCounter));

    Handle<Quote> s0(ext::make_shared<SimpleQuote>(100));

    const Real v0 = 0.16;
    const Real theta = v0;
    const Real kappa = 1.0;
    const Real sigma = 2.0;
    const Real rho = -0.8;


    const HestonProcessDiscretizationDesc descriptions[] = {
        {HestonProcess::NonCentralChiSquareVariance, 10, "NonCentralChiSquareVariance"},
        {HestonProcess::QuadraticExponentialMartingale, 100, "QuadraticExponentialMartingale"},
    };

    const Real tolerance = 0.2;
    const Real expected = 4.95212;

    for (const auto& description : descriptions)
    {
        const ext::shared_ptr<HestonProcess> process(ext::make_shared<HestonProcess>(
            riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho, description.discretization));

        const ext::shared_ptr<PricingEngine> engine = MakeMCEuropeanHestonEngine<PseudoRandom>(process)
                                                          .withSteps(description.nSteps)
                                                          .withAntitheticVariate()
                                                          .withAbsoluteTolerance(tolerance)
                                                          .withSeed(1234);
        option.setPricingEngine(engine);

        const Real calculated = option.NPV();
        const Real errorEstimate = option.errorEstimate();

        if (std::fabs(calculated - expected) > 2.34 * errorEstimate)
        {
            BOOST_ERROR("Failed to reproduce cached price with MC engine"
                        << "\n    discretization: " << description.name << "\n    expected:       " << expected
                        << "\n    calculated:     " << calculated << " +/- " << errorEstimate);
        }

        if (errorEstimate > tolerance)
        {
            BOOST_ERROR("failed to reproduce error estimate with MC engine"
                        << "\n    discretization: " << description.name << "\n    calculated    : " << errorEstimate
                        << "\n    expected      :   " << tolerance);
        }
    }

    option.setPricingEngine(MakeMCEuropeanHestonEngine<LowDiscrepancy>(
                                ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma,
                                                                rho, HestonProcess::BroadieKayaExactSchemeLaguerre))
                                .withSteps(1)
                                .withSamples(1023));

    Real calculated = option.NPV();
    if (std::fabs(calculated - expected) > 0.5 * tolerance)
    {
        BOOST_ERROR("Failed to reproduce cached price with MC engine"
                    << "\n    discretization: BroadieKayaExactSchemeLobatto"
                    << "\n    calculated:     " << calculated << "\n    expected:       " << expected
                    << "\n    tolerance:      " << tolerance);
    }


    const ext::shared_ptr<HestonModel> hestonModel(ext::make_shared<HestonModel>(
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho)));

    option.setPricingEngine(ext::make_shared<FdHestonVanillaEngine>(hestonModel, 200, 401, 101));

    calculated = option.NPV();
    Real error = std::fabs(calculated - expected);
    if (error > 5.0e-2)
    {
        BOOST_FAIL("failed to reproduce cached price with FD engine"
                   << "\n    calculated: " << calculated << "\n    expected:   " << expected
                   << "\n    error:      " << std::scientific << error);
    }

    option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(hestonModel, 1e-6, 1000));

    calculated = option.NPV();
    error = std::fabs(calculated - expected);

    if (error > 0.00002)
    {
        BOOST_FAIL("failed to reproduce cached price with "
                   "GaussLobatto engine"
                   << "\n    calculated: " << calculated << "\n    expected:   " << expected
                   << "\n    error:      " << std::scientific << error);
    }

    option.setPricingEngine(ext::make_shared<COSHestonEngine>(hestonModel, 16, 400));
    calculated = option.NPV();
    error = std::fabs(calculated - expected);

    if (error > 0.00002)
    {
        BOOST_FAIL("failed to reproduce cached price with "
                   "Cosine engine"
                   << "\n    calculated: " << calculated << "\n    expected:   " << expected
                   << "\n    error:      " << std::scientific << error);
    }

    option.setPricingEngine(ext::make_shared<ExponentialFittingHestonEngine>(hestonModel));
    calculated = option.NPV();
    error = std::fabs(calculated - expected);

    if (error > 0.00002)
    {
        BOOST_FAIL("failed to reproduce cached price with "
                   "exponential fitting Heston engine"
                   << "\n    calculated: " << calculated << "\n    expected:   " << expected
                   << "\n    error:      " << std::scientific << error);
    }
}

BOOST_AUTO_TEST_CASE(testDifferentIntegrals, *precondition(if_speed(Fast)))
{
    BOOST_TEST_MESSAGE("Testing different numerical Heston integration algorithms...");

    const Date settlementDate(27, December, 2004);
    Settings::instance().evaluationDate() = settlementDate;

    const DayCounter dayCounter = ActualActual(ActualActual::ISDA);

    Handle<YieldTermStructure> riskFreeTS(flatRate(0.05, dayCounter));
    Handle<YieldTermStructure> dividendTS(flatRate(0.03, dayCounter));

    const Real strikes[] = {0.5, 0.7, 1.0, 1.25, 1.5, 2.0};
    const Integer maturities[] = {1, 2, 3, 12, 60, 120, 360};
    const Option::Type types[] = {Option::Put, Option::Call};

    const HestonParameter equityfx = {0.07, 2.0, 0.04, 0.55, -0.8};
    const HestonParameter highCorr = {0.07, 1.0, 0.04, 0.55, 0.995};
    const HestonParameter lowVolOfVol = {0.07, 1.0, 0.04, 0.025, -0.75};
    const HestonParameter highVolOfVol = {0.07, 1.0, 0.04, 5.0, -0.75};
    const HestonParameter kappaEqSigRho = {0.07, 0.4, 0.04, 0.5, 0.8};

    std::vector<HestonParameter> params = {equityfx, highCorr, lowVolOfVol, highVolOfVol, kappaEqSigRho};
    const Real tol[] = {1e-3, 1e-3, 0.2, 0.01, 1e-3};

    for (auto iter = params.begin(); iter != params.end(); ++iter)
    {

        Handle<Quote> s0(ext::make_shared<SimpleQuote>(1.0));
        ext::shared_ptr<HestonProcess> process(ext::make_shared<HestonProcess>(
            riskFreeTS, dividendTS, s0, iter->v0, iter->kappa, iter->theta, iter->sigma, iter->rho));

        ext::shared_ptr<HestonModel> model(ext::make_shared<HestonModel>(process));

        ext::shared_ptr<AnalyticHestonEngine> lobattoEngine(
            ext::make_shared<AnalyticHestonEngine>(model, 1e-10, 1000000));
        ext::shared_ptr<AnalyticHestonEngine> laguerreEngine(ext::make_shared<AnalyticHestonEngine>(model, 128));
        ext::shared_ptr<AnalyticHestonEngine> legendreEngine(ext::make_shared<AnalyticHestonEngine>(
            model, AnalyticHestonEngine::Gatheral, AnalyticHestonEngine::Integration::gaussLegendre(512)));
        ext::shared_ptr<AnalyticHestonEngine> chebyshevEngine(ext::make_shared<AnalyticHestonEngine>(
            model, AnalyticHestonEngine::Gatheral, AnalyticHestonEngine::Integration::gaussChebyshev(512)));
        ext::shared_ptr<AnalyticHestonEngine> chebyshev2ndEngine(ext::make_shared<AnalyticHestonEngine>(
            model, AnalyticHestonEngine::Gatheral, AnalyticHestonEngine::Integration::gaussChebyshev2nd(512)));

        Real maxLegendreDiff = 0.0;
        Real maxChebyshevDiff = 0.0;
        Real maxChebyshev2ndDiff = 0.0;
        Real maxLaguerreDiff = 0.0;

        for (int maturitie : maturities)
        {
            ext::shared_ptr<Exercise> exercise(
                ext::make_shared<EuropeanExercise>(settlementDate + Period(maturitie, Months)));

            for (Real strike : strikes)
            {
                for (auto type : types)
                {

                    ext::shared_ptr<StrikedTypePayoff> payoff(ext::make_shared<PlainVanillaPayoff>(type, strike));

                    VanillaOption option(payoff, exercise);

                    option.setPricingEngine(lobattoEngine);
                    const Real lobattoNPV = option.NPV();

                    option.setPricingEngine(laguerreEngine);
                    const Real laguerre = option.NPV();

                    option.setPricingEngine(legendreEngine);
                    const Real legendre = option.NPV();

                    option.setPricingEngine(chebyshevEngine);
                    const Real chebyshev = option.NPV();

                    option.setPricingEngine(chebyshev2ndEngine);
                    const Real chebyshev2nd = option.NPV();

                    maxLaguerreDiff = std::max(maxLaguerreDiff, std::fabs(lobattoNPV - laguerre));
                    maxLegendreDiff = std::max(maxLegendreDiff, std::fabs(lobattoNPV - legendre));
                    maxChebyshevDiff = std::max(maxChebyshevDiff, std::fabs(lobattoNPV - chebyshev));
                    maxChebyshev2ndDiff = std::max(maxChebyshev2ndDiff, std::fabs(lobattoNPV - chebyshev2nd));
                }
            }
        }
        const Real maxDiff = std::max({maxLaguerreDiff, maxLegendreDiff, maxChebyshevDiff, maxChebyshev2ndDiff});

        const Real tr = tol[iter - params.begin()];
        if (maxDiff > tr)
        {
            BOOST_ERROR("Failed to reproduce Heston pricing values "
                        "within given tolerance"
                        << "\n    maxDifference: " << maxDiff << "\n    tolerance:     " << tr);
        }
    }
}

BOOST_AUTO_TEST_CASE(testMultipleStrikesEngine)
{
    BOOST_TEST_MESSAGE("Testing multiple-strikes FD Heston engine...");

    Date settlementDate(27, December, 2004);
    Settings::instance().evaluationDate() = settlementDate;

    DayCounter dayCounter = ActualActual(ActualActual::ISDA);
    Date exerciseDate(28, March, 2006);

    ext::shared_ptr<Exercise> exercise(ext::make_shared<EuropeanExercise>(exerciseDate));

    Handle<YieldTermStructure> riskFreeTS(flatRate(0.06, dayCounter));
    Handle<YieldTermStructure> dividendTS(flatRate(0.02, dayCounter));

    Handle<Quote> s0(ext::make_shared<SimpleQuote>(1.05));

    ext::shared_ptr<HestonProcess> process(
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, 0.16, 2.5, 0.09, 0.8, -0.8));
    ext::shared_ptr<HestonModel> model(ext::make_shared<HestonModel>(process));

    std::vector<Real> strikes = {1.0, 0.5, 0.75, 1.5, 2.0};

    ext::shared_ptr<FdHestonVanillaEngine> singleStrikeEngine(
        ext::make_shared<FdHestonVanillaEngine>(model, 20, 400, 50));
    ext::shared_ptr<FdHestonVanillaEngine> multiStrikeEngine(
        ext::make_shared<FdHestonVanillaEngine>(model, 20, 400, 50));
    multiStrikeEngine->enableMultipleStrikesCaching(strikes);

    Real relTol = 5e-3;
    for (Real& strike : strikes)
    {
        ext::shared_ptr<StrikedTypePayoff> payoff(ext::make_shared<PlainVanillaPayoff>(Option::Put, strike));

        VanillaOption aOption(payoff, exercise);
        aOption.setPricingEngine(multiStrikeEngine);

        Real npvCalculated = aOption.NPV();
        Real deltaCalculated = aOption.delta();
        Real gammaCalculated = aOption.gamma();
        Real thetaCalculated = aOption.theta();

        aOption.setPricingEngine(singleStrikeEngine);
        Real npvExpected = aOption.NPV();
        Real deltaExpected = aOption.delta();
        Real gammaExpected = aOption.gamma();
        Real thetaExpected = aOption.theta();

        if (std::fabs(npvCalculated - npvExpected) / npvExpected > relTol)
        {
            BOOST_FAIL("failed to reproduce price with FD multi strike engine"
                       << "\n    calculated: " << npvCalculated << "\n    expected:   " << npvExpected
                       << "\n    error:      " << std::scientific << relTol);
        }
        if (std::fabs(deltaCalculated - deltaExpected) / deltaExpected > relTol)
        {
            BOOST_FAIL("failed to reproduce delta with FD multi strike engine"
                       << "\n    calculated: " << deltaCalculated << "\n    expected:   " << deltaExpected
                       << "\n    error:      " << std::scientific << relTol);
        }
        if (std::fabs(gammaCalculated - gammaExpected) / gammaExpected > relTol)
        {
            BOOST_FAIL("failed to reproduce gamma with FD multi strike engine"
                       << "\n    calculated: " << gammaCalculated << "\n    expected:   " << gammaExpected
                       << "\n    error:      " << std::scientific << relTol);
        }
        if (std::fabs(thetaCalculated - thetaExpected) / thetaExpected > relTol)
        {
            BOOST_FAIL("failed to reproduce theta with FD multi strike engine"
                       << "\n    calculated: " << thetaCalculated << "\n    expected:   " << thetaExpected
                       << "\n    error:      " << std::scientific << relTol);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticPiecewiseTimeDependent)
{
    BOOST_TEST_MESSAGE("Testing analytic piecewise time dependent Heston prices...");

    Date settlementDate(27, December, 2004);
    Settings::instance().evaluationDate() = settlementDate;
    DayCounter dayCounter = ActualActual(ActualActual::ISDA);
    Date exerciseDate(28, March, 2005);

    ext::shared_ptr<StrikedTypePayoff> payoff(ext::make_shared<PlainVanillaPayoff>(Option::Call, 1.0));
    ext::shared_ptr<Exercise> exercise(ext::make_shared<EuropeanExercise>(exerciseDate));

    std::vector<Date> dates = {settlementDate, {1, January, 2007}};
    std::vector<Rate> irates = {0.0, 0.2};
    Handle<YieldTermStructure> riskFreeTS(ext::make_shared<ZeroCurve>(dates, irates, dayCounter));

    std::vector<Rate> qrates = {0.0, 0.3};
    Handle<YieldTermStructure> dividendTS(ext::make_shared<ZeroCurve>(dates, qrates, dayCounter));

    const Real v0 = 0.1;
    Handle<Quote> s0(ext::make_shared<SimpleQuote>(1.0));

    ConstantParameter theta(0.09, PositiveConstraint());
    ConstantParameter kappa(3.16, PositiveConstraint());
    ConstantParameter sigma(4.40, PositiveConstraint());
    ConstantParameter rho(-0.8, BoundaryConstraint(-1.0, 1.0));

    ext::shared_ptr<PiecewiseTimeDependentHestonModel> model = ext::make_shared<PiecewiseTimeDependentHestonModel>(
        riskFreeTS, dividendTS, s0, v0, theta, kappa, sigma, rho, TimeGrid(20.0, 2));

    VanillaOption option(payoff, exercise);

    ext::shared_ptr<HestonProcess> hestonProcess(
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa(0.0), theta(0.0), sigma(0.0), rho(0.0)));
    ext::shared_ptr<HestonModel> hestonModel = ext::make_shared<HestonModel>(hestonProcess);
    option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(hestonModel));

    const Real expected = option.NPV();

    option.setPricingEngine(ext::shared_ptr<PricingEngine>(new AnalyticPTDHestonEngine(model, 192)));

    const Real calculatedGatheral = option.NPV();
    if (std::fabs(calculatedGatheral - expected) > 1e-7)
    {
        BOOST_ERROR("failed to reproduce Heston prices with Gatheral ChF" << "\n    calculated: " << calculatedGatheral
                                                                          << "\n    expected:   " << expected);
    }

    option.setPricingEngine(ext::shared_ptr<PricingEngine>(
        new AnalyticPTDHestonEngine(model, AnalyticPTDHestonEngine::AndersenPiterbarg,
                                    AnalyticPTDHestonEngine::Integration::gaussLobatto(1e-12, Null<Real>(), 100000))));
    const Real calculatedAndersenPiterbarg = option.NPV();

    if (std::fabs(calculatedAndersenPiterbarg - expected) > 1e-9)
    {
        BOOST_ERROR("failed to reproduce Heston prices Andersen-Piterbarg"
                    << "\n    calculated: " << calculatedAndersenPiterbarg << "\n    expected:   " << expected);
    }
}

BOOST_AUTO_TEST_CASE(testDAXCalibrationOfTimeDependentModel)
{
    BOOST_TEST_MESSAGE("Testing time-dependent Heston model calibration...");

    Date settlementDate(5, July, 2002);
    Settings::instance().evaluationDate() = settlementDate;

    CalibrationMarketData marketData = getDAXCalibrationMarketData();

    const Handle<YieldTermStructure> riskFreeTS = marketData.riskFreeTS;
    const Handle<YieldTermStructure> dividendTS = marketData.dividendYield;
    const Handle<Quote> s0 = marketData.s0;

    const std::vector<ext::shared_ptr<CalibrationHelper>>& options = marketData.options;

    std::vector<Time> modelTimes = {0.25, 10.0};
    const TimeGrid modelGrid(modelTimes.begin(), modelTimes.end());

    const Real v0 = 0.1;
    ConstantParameter sigma(0.5, PositiveConstraint());
    ConstantParameter theta(0.1, PositiveConstraint());
    ConstantParameter rho(-0.5, BoundaryConstraint(-1.0, 1.0));

    std::vector<Time> pTimes(1, 0.25);
    PiecewiseConstantParameter kappa(pTimes, PositiveConstraint());

    for (Size i = 0; i < pTimes.size() + 1; ++i)
    {
        kappa.setParam(i, 10.0);
    }

    ext::shared_ptr<PiecewiseTimeDependentHestonModel> model = ext::make_shared<PiecewiseTimeDependentHestonModel>(
        riskFreeTS, dividendTS, s0, v0, theta, kappa, sigma, rho, modelGrid);

    const ext::shared_ptr<PricingEngine> engines[] = {
        ext::make_shared<AnalyticPTDHestonEngine>(model),
        ext::make_shared<AnalyticPTDHestonEngine>(model, AnalyticPTDHestonEngine::AndersenPiterbarg,
                                                  AnalyticPTDHestonEngine::Integration::gaussLaguerre(64)),
        ext::make_shared<AnalyticPTDHestonEngine>(model, AnalyticPTDHestonEngine::AndersenPiterbarg,
                                                  AnalyticPTDHestonEngine::Integration::discreteTrapezoid(72))};

    for (const auto& engine : engines)
    {
        for (const auto& option : options)
            ext::dynamic_pointer_cast<BlackCalibrationHelper>(option)->setPricingEngine(engine);

        LevenbergMarquardt om(1e-8, 1e-8, 1e-8);
        model->calibrate(options, om, EndCriteria(400, 40, 1.0e-8, 1.0e-8, 1.0e-8));

        Real sse = 0;
        for (Size i = 0; i < 13 * 8; ++i)
        {
            const Real diff = options[i]->calibrationError() * 100.0;
            sse += diff * diff;
        }

        Real expected = 74.4;
        if (std::fabs(sse - expected) > 1.0)
        {
            BOOST_ERROR("Failed to reproduce calibration error" << "\n    calculated: " << sse
                                                                << "\n    expected:   " << expected);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAlanLewisReferencePrices)
{
    BOOST_TEST_MESSAGE("Testing Alan Lewis reference prices...");

    /*
     * testing Alan Lewis reference prices posted in
     * http://wilmott.com/messageview.cfm?catid=34&threadid=90957
     */

    const Date settlementDate(5, July, 2002);
    Settings::instance().evaluationDate() = settlementDate;

    const Date maturityDate(5, July, 2003);
    const ext::shared_ptr<Exercise> exercise(ext::make_shared<EuropeanExercise>(maturityDate));

    const DayCounter dayCounter = Actual365Fixed();
    const Handle<YieldTermStructure> riskFreeTS(flatRate(0.01, dayCounter));
    const Handle<YieldTermStructure> dividendTS(flatRate(0.02, dayCounter));

    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    const Real v0 = 0.04;
    const Real rho = -0.5;
    const Real sigma = 1.0;
    const Real kappa = 4.0;
    const Real theta = 0.25;

    const ext::shared_ptr<HestonProcess> process(
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho));
    const ext::shared_ptr<HestonModel> model(ext::make_shared<HestonModel>(process));

    const ext::shared_ptr<PricingEngine> laguerreEngine(ext::make_shared<AnalyticHestonEngine>(model, 128U));

    const ext::shared_ptr<PricingEngine> gaussLobattoEngine(
        ext::make_shared<AnalyticHestonEngine>(model, QL_EPSILON, 100000U));

    const ext::shared_ptr<PricingEngine> cosEngine(ext::make_shared<COSHestonEngine>(model, 20, 400));

    const ext::shared_ptr<PricingEngine> exponentialFittingEngine(
        ext::make_shared<ExponentialFittingHestonEngine>(model));

    const ext::shared_ptr<PricingEngine> andersenPiterbargEngine(new AnalyticHestonEngine(
        model, AnalyticHestonEngine::AndersenPiterbarg,
        AnalyticHestonEngine::Integration::gaussLobatto(Null<Real>(), 1e-14, 1000000), QL_EPSILON));

    const ext::shared_ptr<PricingEngine> angledContourEngine(new AnalyticHestonEngine(
        model, AnalyticHestonEngine::AngledContour,
        AnalyticHestonEngine::Integration::gaussLobatto(Null<Real>(), 1e-14, 1000000), QL_EPSILON));

    const ext::shared_ptr<PricingEngine> optimalCvEngine(new AnalyticHestonEngine(
        model, AnalyticHestonEngine::OptimalCV,
        AnalyticHestonEngine::Integration::gaussLobatto(Null<Real>(), 1e-14, 1000000), QL_EPSILON));

    const Real strikes[] = {80, 90, 100, 110, 120};
    const Option::Type types[] = {Option::Put, Option::Call};
    const ext::shared_ptr<PricingEngine> engines[] = {
        laguerreEngine,           gaussLobattoEngine,  cosEngine,      andersenPiterbargEngine,
        exponentialFittingEngine, angledContourEngine, optimalCvEngine};

    const Real expectedResults[][2] = {
        {7.958878113256768285213263077598987193482161301733, 26.774758743998854221382195325726949201687074848341},
        {12.017966707346304987709573290236471654992071308187, 20.933349000596710388139445766564068085476194042256},
        {17.055270961270109413522653999411000974895436309183, 16.070154917028834278213466703938231827658768230714},
        {23.017825898442800538908781834822560777763225722188, 12.132211516709844867860534767549426052805766831181},
        {29.811026202682471843340682293165857439167301370697, 9.024913483457835636553375454092357136489051667150}};

    const Real tol = 1e-12; // 3e-15 works on linux/ia32,
                            // but keep some buffer for other platforms

    for (Size i = 0; i < std::size(strikes); ++i)
    {
        const Real strike = strikes[i];

        for (Size j = 0; j < std::size(types); ++j)
        {
            const Option::Type type = types[j];

            for (Size k = 0; k < std::size(engines); ++k)
            {
                const ext::shared_ptr<PricingEngine> engine = engines[k];

                const ext::shared_ptr<StrikedTypePayoff> payoff(ext::make_shared<PlainVanillaPayoff>(type, strike));

                VanillaOption option(payoff, exercise);
                option.setPricingEngine(engine);

                const Real expected = expectedResults[i][j];
                const Real calculated = option.NPV();
                const Real relError = std::fabs(calculated - expected) / expected;

                if (relError > tol || std::isnan(calculated))
                {
                    BOOST_ERROR("failed to reproduce Alan Lewis Reference prices "
                                << "\n    strike     : " << strike << "\n    option type: " << type
                                << "\n    engine type: " << k << "\n    rel. error : " << relError);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testExpansionOnAlanLewisReference)
{
    BOOST_TEST_MESSAGE("Testing expansion on Alan Lewis reference prices...");

    const Date settlementDate(5, July, 2002);
    Settings::instance().evaluationDate() = settlementDate;

    const Date maturityDate(5, July, 2003);
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturityDate);

    const DayCounter dayCounter = Actual365Fixed();
    const Handle<YieldTermStructure> riskFreeTS(flatRate(0.01, dayCounter));
    const Handle<YieldTermStructure> dividendTS(flatRate(0.02, dayCounter));

    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    const Real v0 = 0.04;
    const Real rho = -0.5;
    const Real sigma = 1.0;
    const Real kappa = 4.0;
    const Real theta = 0.25;

    const ext::shared_ptr<HestonProcess> process =
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho);
    const ext::shared_ptr<HestonModel> model = ext::make_shared<HestonModel>(process);

    const ext::shared_ptr<PricingEngine> lpp2Engine =
        ext::make_shared<HestonExpansionEngine>(model, HestonExpansionEngine::LPP2);
    // don't test Forde as it does not behave well on this example
    const ext::shared_ptr<PricingEngine> lpp3Engine =
        ext::make_shared<HestonExpansionEngine>(model, HestonExpansionEngine::LPP3);

    const Real strikes[] = {80, 90, 100, 110, 120};
    const Option::Type types[] = {Option::Put, Option::Call};
    const ext::shared_ptr<PricingEngine> engines[] = {lpp2Engine, lpp3Engine};

    const Real expectedResults[][2] = {
        {7.958878113256768285213263077598987193482161301733, 26.774758743998854221382195325726949201687074848341},
        {12.017966707346304987709573290236471654992071308187, 20.933349000596710388139445766564068085476194042256},
        {17.055270961270109413522653999411000974895436309183, 16.070154917028834278213466703938231827658768230714},
        {23.017825898442800538908781834822560777763225722188, 12.132211516709844867860534767549426052805766831181},
        {29.811026202682471843340682293165857439167301370697, 9.024913483457835636553375454092357136489051667150}};

    const Real tol[2] = {1.003e-2, 3.645e-3};

    for (Size i = 0; i < std::size(strikes); ++i)
    {
        const Real strike = strikes[i];

        for (Size j = 0; j < std::size(types); ++j)
        {
            const Option::Type type = types[j];

            for (Size k = 0; k < std::size(engines); ++k)
            {
                const ext::shared_ptr<PricingEngine> engine = engines[k];

                const ext::shared_ptr<StrikedTypePayoff> payoff = ext::make_shared<PlainVanillaPayoff>(type, strike);

                VanillaOption option(payoff, exercise);
                option.setPricingEngine(engine);

                const Real expected = expectedResults[i][j];
                const Real calculated = option.NPV();
                const Real relError = std::fabs(calculated - expected) / expected;

                if (relError > tol[k])
                {
                    BOOST_ERROR("failed to reproduce Alan Lewis Reference prices "
                                << "\n    strike     : " << strike << "\n    option type: " << type
                                << "\n    engine type: " << k << "\n    rel. error : " << relError);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testExpansionOnFordeReference)
{
    BOOST_TEST_MESSAGE("Testing expansion on Forde reference prices...");

    const Real forward = 100.0;
    const Real v0 = 0.04;
    const Real rho = -0.4;
    const Real sigma = 0.2;
    const Real kappa = 1.15;
    const Real theta = 0.04;

    const Real terms[] = {0.1, 1.0, 5.0, 10.0};

    const Real strikes[] = {60, 80, 90, 100, 110, 120, 140};

    const Real referenceVols[][7] = {{0.27284673574924445, 0.22360758200372477, 0.21023988547031242, 0.1990674789471587,
                                      0.19118230678920461, 0.18721342919371017, 0.1899869903378507},
                                     {0.25200775151345, 0.2127275920953156, 0.20286528150874591, 0.19479398358151515,
                                      0.18872591728967686, 0.18470857955411824, 0.18204457060905446},
                                     {0.21637821506229973, 0.20077227130455172, 0.19721753043236154, 0.1942233023784151,
                                      0.191693211401571, 0.18955229722896752, 0.18491727548069495},
                                     {0.20672925973965342, 0.198583062164427, 0.19668274423922746, 0.1950420231354201,
                                      0.193610364344706, 0.1923502827886502, 0.18934360917857015}};

    const Real tol[][4] = {
        {0.06, 0.03, 0.03, 0.02}, {0.15, 0.08, 0.04, 0.02}, {0.06, 0.08, 1.0, 1.0}
        // forde breaks down for long maturities
    };
    const Real tolAtm[][4] = {{4e-6, 7e-4, 2e-3, 9e-4}, {7e-6, 4e-4, 9e-4, 4e-4}, {4e-4, 3e-2, 0.28, 1.0}};
    for (Size j = 0; j < std::size(terms); ++j)
    {
        const Real term = terms[j];
        const ext::shared_ptr<HestonExpansion> lpp2 =
            ext::make_shared<LPP2HestonExpansion>(kappa, theta, sigma, v0, rho, term);
        const ext::shared_ptr<HestonExpansion> lpp3 =
            ext::make_shared<LPP3HestonExpansion>(kappa, theta, sigma, v0, rho, term);
        const ext::shared_ptr<HestonExpansion> forde =
            ext::make_shared<FordeHestonExpansion>(kappa, theta, sigma, v0, rho, term);
        const ext::shared_ptr<HestonExpansion> expansions[] = {lpp2, lpp3, forde};
        for (Size i = 0; i < std::size(strikes); ++i)
        {
            const Real strike = strikes[i];
            for (Size k = 0; k < std::size(expansions); ++k)
            {
                const ext::shared_ptr<HestonExpansion> expansion = expansions[k];

                const Real expected = referenceVols[j][i];
                const Real calculated = expansion->impliedVolatility(strike, forward);
                const Real relError = std::fabs(calculated - expected) / expected;
                const Real refTol = strike == forward ? tolAtm[k][j] : tol[k][j];
                if (relError > refTol)
                {
                    BOOST_ERROR("failed to reproduce Forde reference vols " << "\n    strike        : " << strike
                                                                            << "\n    expansion type: " << k
                                                                            << "\n    rel. error    : " << relError);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAllIntegrationMethods)
{
    BOOST_TEST_MESSAGE("Testing semi-analytic Heston pricing with all "
                       "integration methods...");

    const Date settlementDate(7, February, 2017);
    Settings::instance().evaluationDate() = settlementDate;

    const DayCounter dayCounter = Actual365Fixed();
    const Handle<YieldTermStructure> riskFreeTS(flatRate(0.05, dayCounter));
    const Handle<YieldTermStructure> dividendTS(flatRate(0.075, dayCounter));

    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    const Real v0 = 0.1;
    const Real rho = -0.75;
    const Real sigma = 0.4;
    const Real kappa = 4.0;
    const Real theta = 0.05;

    const ext::shared_ptr<HestonModel> model = ext::make_shared<HestonModel>(
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho));

    const ext::shared_ptr<StrikedTypePayoff> payoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, s0->value());

    const Date maturityDate = settlementDate + Period(1, Years);
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturityDate);

    VanillaOption option(payoff, exercise);

    const Real tol = 1e-8;
    const Real expected = 10.147041515497;

    // Gauss-Laguerre with Gatheral logarithm integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussLaguerre(),
                                  AnalyticHestonEngine::Gatheral, false, expected, tol, 256,
                                  "Gauss-Laguerre with Gatheral logarithm");

    // Gauss-Laguerre with branch correction integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussLaguerre(),
                                  AnalyticHestonEngine::BranchCorrection, false, expected, tol, 256,
                                  "Gauss-Laguerre with branch correction");

    // Gauss-Laguerre with Andersen-Piterbarg integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussLaguerre(),
                                  AnalyticHestonEngine::AndersenPiterbarg, false, expected, tol, 128,
                                  "Gauss-Laguerre with Andersen Piterbarg control variate");

    // Gauss-Legendre with Gatheral logarithm integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussLegendre(),
                                  AnalyticHestonEngine::Gatheral, false, expected, tol, 256,
                                  "Gauss-Legendre with Gatheral logarithm");

    // Gauss-Legendre with branch correction integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussLegendre(),
                                  AnalyticHestonEngine::BranchCorrection, false, expected, tol, 256,
                                  "Gauss-Legendre with branch correction");

    // Gauss-Legendre with Andersen-Piterbarg integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussLegendre(256),
                                  AnalyticHestonEngine::AndersenPiterbarg, false, expected, 1e-4, 256,
                                  "Gauss-Legendre with Andersen Piterbarg control variate");

    // Gauss-Chebyshev with Gatheral logarithm integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussChebyshev(512),
                                  AnalyticHestonEngine::Gatheral, false, expected, 1e-4, 1024,
                                  "Gauss-Chebyshev with Gatheral logarithm");

    // Gauss-Chebyshev with branch correction integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussChebyshev(512),
                                  AnalyticHestonEngine::BranchCorrection, false, expected, 1e-4, 1024,
                                  "Gauss-Chebyshev with branch correction");

    // Gauss-Chebyshev with Andersen-Piterbarg integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussChebyshev(512),
                                  AnalyticHestonEngine::AndersenPiterbarg, false, expected, 1e-4, 512,
                                  "Gauss-Laguerre with Andersen Piterbarg control variate");

    // Gauss-Chebyshev2nd with Gatheral logarithm integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussChebyshev2nd(512),
                                  AnalyticHestonEngine::Gatheral, false, expected, 2e-4, 1024,
                                  "Gauss-Chebyshev2nd with Gatheral logarithm");

    // Gauss-Chebyshev with branch correction integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussChebyshev2nd(512),
                                  AnalyticHestonEngine::BranchCorrection, false, expected, 2e-4, 1024,
                                  "Gauss-Chebyshev2nd with branch correction");

    // Gauss-Chebyshev with Andersen-Piterbarg integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussChebyshev2nd(512),
                                  AnalyticHestonEngine::AndersenPiterbarg, false, expected, 2e-4, 512,
                                  "Gauss-Chebyshev2nd with Andersen Piterbarg control variate");

    // Discrete Simpson rule with Gatheral logarithm
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::discreteSimpson(512),
                                  AnalyticHestonEngine::Gatheral, false, expected, tol, 1024,
                                  "Discrete Simpson rule with Gatheral logarithm");

    // Discrete Simpson rule with Andersen-Piterbarg integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::discreteSimpson(64),
                                  AnalyticHestonEngine::AndersenPiterbarg, false, expected, tol, 64,
                                  "Discrete Simpson rule with Andersen Piterbarg control variate");

    // Discrete Trapezoid rule with Gatheral logarithm
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::discreteTrapezoid(512),
                                  AnalyticHestonEngine::Gatheral, false, expected, 2e-4, 1024,
                                  "Discrete Trapezoid rule with Gatheral logarithm");

    // Discrete Trapezoid rule with Andersen-Piterbarg integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::discreteTrapezoid(64),
                                  AnalyticHestonEngine::AndersenPiterbarg, false, expected, tol, 64,
                                  "Discrete Trapezoid rule with Andersen Piterbarg control variate");

    // Gauss-Lobatto with Gatheral logarithm
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussLobatto(tol, Null<Real>()),
                                  AnalyticHestonEngine::Gatheral, true, expected, tol, Null<Size>(),
                                  "Gauss-Lobatto with Gatheral logarithm");

    // Gauss-Lobatto with Andersen-Piterbarg integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussLobatto(tol, Null<Real>()),
                                  AnalyticHestonEngine::AndersenPiterbarg, true, expected, tol, Null<Size>(),
                                  "Gauss-Lobatto with Andersen Piterbarg control variate");

    // Gauss-Konrod with Gatheral logarithm
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussKronrod(tol),
                                  AnalyticHestonEngine::Gatheral, true, expected, tol, Null<Size>(),
                                  "Gauss-Konrod with Gatheral logarithm");

    // Gauss-Konrod with Andersen-Piterbarg integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussKronrod(tol),
                                  AnalyticHestonEngine::AndersenPiterbarg, true, expected, tol, Null<Size>(),
                                  "Gauss-Konrod with Andersen Piterbarg control variate");

    // Simpson with Gatheral logarithm
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::simpson(tol),
                                  AnalyticHestonEngine::Gatheral, true, expected, 1e-6, Null<Size>(),
                                  "Simpson with Gatheral logarithm");

    // Simpson with Andersen-Piterbarg integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::simpson(tol),
                                  AnalyticHestonEngine::AndersenPiterbarg, true, expected, 1e-6, Null<Size>(),
                                  "Simpson with Andersen Piterbarg control variate");

    // Trapezoid with Gatheral logarithm
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::trapezoid(tol),
                                  AnalyticHestonEngine::Gatheral, true, expected, 1e-6, Null<Size>(),
                                  "Trapezoid with Gatheral logarithm");

    // Trapezoid with Andersen-Piterbarg integration method
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::trapezoid(tol),
                                  AnalyticHestonEngine::AndersenPiterbarg, true, expected, 1e-6, Null<Size>(),
                                  "Trapezoid with Andersen Piterbarg control variate");

    // Angled contour shift integral
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussLaguerre(),
                                  AnalyticHestonEngine::AngledContour, false, expected, tol, 128,
                                  "Angled contour shift integral");

    // Angled contour shift integral w/o control variate
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::gaussLaguerre(192),
                                  AnalyticHestonEngine::AngledContourNoCV, false, expected, tol, 192,
                                  "Angled contour shift integral without control variate");

#ifdef QL_BOOST_HAS_EXP_SINH
    // Angled contour shift integral with expSinh
    reportOnIntegrationMethodTest(option, model, AnalyticHestonEngine::Integration::expSinh(),
                                  AnalyticHestonEngine::AngledContour, true, expected, 1e-8, Null<Size>(),
                                  "exp-sinh integration with angled contour shift integral");
#endif
}

BOOST_AUTO_TEST_CASE(testSimpsonAndTrapezoidStopAtTheirBound)
{
    BOOST_TEST_MESSAGE("Testing that Heston's Simpson and trapezoid integrations stop at their bound...");

    // #294: simpson() and trapezoid() pass their bound to rules that count estimates, each on twice the intervals
    // of the one before, so the n-th estimate rests on 2^(n-1) + 1 evaluations. Their default was 1000, and a call
    // whose estimates never agreed didn't return. An integrand returning NaN fails every comparison, so at the
    // default of 24 each rule now throws after 2^23 + 1 evaluations, given an upper bound or not. Past that count
    // the integrand throws its own type, so that a rule that runs on fails here rather than hanging the suite.
    using Integration = AnalyticHestonEngine::Integration;
    struct RanOn
    {
    };
    static constexpr Size allowed = (Size(1) << 23) + 1;
    const auto stops = [](const std::string& name, const Integration& integration, bool withUpperBound)
    {
        BOOST_TEST_CONTEXT(name << (withUpperBound ? " on [0, 10]" : " on [0, infinity)"))
        {
            Size calls = 0;
            const std::function<Real(Real)> nan = [&calls](Real) -> Real
            {
                if (++calls > allowed)
                    throw RanOn();
                return std::numeric_limits<Real>::quiet_NaN();
            };
            try
            {
                const Real result =
                    withUpperBound ? integration.calculate(1.0, nan, 10.0) : integration.calculate(1.0, nan);
                BOOST_ERROR("returned " << result);
            }
            catch (const Error& e)
            {
                BOOST_CHECK(ExpectedErrorMessage("max number of iterations reached")(e));
                BOOST_CHECK_EQUAL(integration.numberOfEvaluations(), allowed);
            }
            catch (const RanOn&)
            {
                BOOST_ERROR("ran on past " << allowed << " evaluations");
            }
        }
    };
    for (bool withUpperBound : {true, false})
    {
        stops("Simpson", Integration::simpson(1e-8), withUpperBound);
        stops("trapezoid", Integration::trapezoid(1e-8), withUpperBound);
    }

    // An explicit bound still counts estimates, as before #294: a rule returns at a bound equal to the estimate it
    // stops at, and throws at one less, where counting evaluations would throw at both. On testAllIntegrationMethods'
    // market with the Andersen-Piterbarg control variate at andersenPiterbargEpsilon 1e-9, the trapezoid rule stops at
    // its 7th estimate, on 65 evaluations, the first at which a rule may stop, and Simpson's rule at its 8th, on 129.
    // Both stopped at their 7th until #340 read the limit off the characteristic function, which put it at 52.26
    // where the closed form gave 41.13: Simpson's 7th estimate now differs from its 6th by 20 times the tolerance,
    // and its 8th from its 7th by 2.6e-6 times.
    const Date today(7, February, 2017);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(0.05, dc));
    const Handle<YieldTermStructure> qTS(flatRate(0.075, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const auto model =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.1, 4.0, 0.05, 0.4, -0.75));
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Put, 100.0),
                         ext::make_shared<EuropeanExercise>(today + Period(1, Years)));
    const Real expected = 10.147041515497;
    for (bool simpson : {true, false})
    {
        BOOST_TEST_CONTEXT((simpson ? "Simpson" : "trapezoid"))
        {
            const auto rule = simpson ? &Integration::simpson : &Integration::trapezoid;
            const Size stopsAt = simpson ? 8 : 7;
            const auto engine = ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::AndersenPiterbarg,
                                                                       rule(1e-8, stopsAt), 1e-9);
            option.setPricingEngine(engine);
            BOOST_CHECK_SMALL(option.NPV() - expected, 1e-8);
            BOOST_CHECK_EQUAL(engine->numberOfEvaluations(), (Size(1) << (stopsAt - 1)) + 1);
            option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
                model, AnalyticHestonEngine::AndersenPiterbarg, rule(1e-8, stopsAt - 1), 1e-9));
            BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("max number of iterations reached"));
        }
    }
}

BOOST_AUTO_TEST_CASE(testCosHestonCumulants)
{
    BOOST_TEST_MESSAGE("Testing Heston COS cumulants...");

    const Date settlementDate(7, February, 2017);
    Settings::instance().evaluationDate() = settlementDate;

    const DayCounter dayCounter = Actual365Fixed();
    const Handle<YieldTermStructure> riskFreeTS(flatRate(0.15, dayCounter));
    const Handle<YieldTermStructure> dividendTS(flatRate(0.075, dayCounter));

    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    const Real v0 = 0.1;
    const Real rho = -0.75;
    const Real sigma = 0.4;
    const Real kappa = 4.0;
    const Real theta = 0.25;

    const ext::shared_ptr<HestonModel> model = ext::make_shared<HestonModel>(
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho));

    const ext::shared_ptr<COSHestonEngine> cosEngine = ext::make_shared<COSHestonEngine>(model);

    const Real tol = 1e-7;
    const NumericalDifferentiation::Scheme central(NumericalDifferentiation::Central);

    for (Time t = 0.01; t < 41.0; t += t)
    {
        const Real nc1 = NumericalDifferentiation(std::function<Real(Real)>(LogCharacteristicFunction(1, t, cosEngine)),
                                                  1, 1e-5, 5, central)(0.0);

        const Real c1 = cosEngine->c1(t);

        if (std::fabs(nc1 - c1) > tol)
        {
            BOOST_ERROR(" failed to reproduce first cumulant" << "\n    expected:   " << nc1 << "\n    calculated: "
                                                              << c1 << "\n    difference: " << std::fabs(nc1 - c1));
        }

        const Real nc2 = NumericalDifferentiation(std::function<Real(Real)>(LogCharacteristicFunction(2, t, cosEngine)),
                                                  2, 1e-2, 5, central)(0.0);

        const Real c2 = cosEngine->c2(t);

        if (std::fabs(nc2 - c2) > tol)
        {
            BOOST_ERROR(" failed to reproduce second cumulant" << "\n    expected:   " << nc2 << "\n    calculated: "
                                                               << c2 << "\n    difference: " << std::fabs(nc2 - c2));
        }

        const Real nc3 = NumericalDifferentiation(std::function<Real(Real)>(LogCharacteristicFunction(3, t, cosEngine)),
                                                  3, 5e-3, 7, central)(0.0);

        const Real c3 = cosEngine->c3(t);

        if (std::fabs(nc3 - c3) > tol)
        {
            BOOST_ERROR(" failed to reproduce third cumulant" << "\n    expected:   " << nc3 << "\n    calculated: "
                                                              << c3 << "\n    difference: " << std::fabs(nc3 - c3));
        }

        const Real nc4 = NumericalDifferentiation(std::function<Real(Real)>(LogCharacteristicFunction(4, t, cosEngine)),
                                                  4, 5e-2, 9, central)(0.0);

        const Real c4 = cosEngine->c4(t);

        if (std::fabs(nc4 - c4) > 10 * tol)
        {
            BOOST_ERROR(" failed to reproduce 4th cumulant" << "\n    expected:   " << nc4 << "\n    calculated: " << c4
                                                            << "\n    difference: " << std::fabs(nc4 - c4));
        }
    }
}

BOOST_AUTO_TEST_CASE(testCosHestonEngine)
{
    BOOST_TEST_MESSAGE("Testing Heston pricing via COS method...");

    const Date settlementDate(7, February, 2017);
    Settings::instance().evaluationDate() = settlementDate;

    const DayCounter dayCounter = Actual365Fixed();
    const Handle<YieldTermStructure> riskFreeTS(flatRate(0.15, dayCounter));
    const Handle<YieldTermStructure> dividendTS(flatRate(0.07, dayCounter));

    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    const Real v0 = 0.1;
    const Real rho = -0.75;
    const Real sigma = 1.8;
    const Real kappa = 4.0;
    const Real theta = 0.22;

    const ext::shared_ptr<HestonModel> model = ext::make_shared<HestonModel>(
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho));

    const Date maturityDate = settlementDate + Period(1, Years);

    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturityDate);

    const ext::shared_ptr<PricingEngine> cosEngine(ext::make_shared<COSHestonEngine>(model, 25, 600));

    const ext::shared_ptr<StrikedTypePayoff> payoffs[] = {
        ext::make_shared<PlainVanillaPayoff>(Option::Call, s0->value() + 20),
        ext::make_shared<PlainVanillaPayoff>(Option::Call, s0->value() + 150),
        ext::make_shared<PlainVanillaPayoff>(Option::Put, s0->value() - 20),
        ext::make_shared<PlainVanillaPayoff>(Option::Put, s0->value() - 90)};

    const Real expected[] = {9.364410588426075, 0.01036797658132471, 5.319092971836708, 0.01032681906278383};

    const Real tol = 1e-10;

    for (Size i = 0; i < std::size(payoffs); ++i)
    {
        VanillaOption option(payoffs[i], exercise);

        option.setPricingEngine(cosEngine);
        const Real calculated = option.NPV();

        const Real error = std::fabs(expected[i] - calculated);

        if (error > tol)
        {
            BOOST_ERROR(" failed to reproduce prices with COSHestonEngine" << "\n    expected:   " << expected[i]
                                                                           << "\n    calculated: " << calculated
                                                                           << "\n    difference: " << error);
        }
    }
}

BOOST_AUTO_TEST_CASE(testCosHestonEngineTruncation)
{
    BOOST_TEST_MESSAGE("Testing Heston pricing via COS method outside truncation bounds...");

    const Date todaysDate(22, August, 2022);
    const Date maturity(23, August, 2022);
    Settings::instance().evaluationDate() = todaysDate;

    Option::Type type(Option::Call);
    Real underlying = 100;
    Real strike = 200;
    Rate dividendYield = 0;
    Rate riskFreeRate = 0;
    DayCounter dayCounter = Actual365Fixed();

    ext::shared_ptr<Exercise> europeanExercise(new EuropeanExercise(maturity));
    Handle<Quote> underlyingH(ext::shared_ptr<Quote>(new SimpleQuote(underlying)));
    Handle<YieldTermStructure> riskFreeTS(
        ext::shared_ptr<YieldTermStructure>(new FlatForward(todaysDate, riskFreeRate, dayCounter)));
    Handle<YieldTermStructure> dividendTS(
        ext::shared_ptr<YieldTermStructure>(new FlatForward(todaysDate, dividendYield, dayCounter)));

    ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strike));
    VanillaOption europeanOption(payoff, europeanExercise);

    ext::shared_ptr<HestonProcess> hestonProcess(
        new HestonProcess(riskFreeTS, dividendTS, underlyingH, .007, .8, .007, .1, -.2));
    ext::shared_ptr<HestonModel> hestonModel(new HestonModel(hestonProcess));

    europeanOption.setPricingEngine(ext::shared_ptr<PricingEngine>(new COSHestonEngine(hestonModel)));

    const Real tol = 1e-7;
    const Real error = std::fabs(europeanOption.NPV() - 0.0);

    if (error > tol)
    {
        BOOST_ERROR(" failed to reproduce prices with COSHestonEngine" << "\n    expected:   " << 0.0
                                                                       << "\n    calculated: " << europeanOption.NPV()
                                                                       << "\n    difference: " << error);
    }
}

BOOST_AUTO_TEST_CASE(testCharacteristicFct)
{
    BOOST_TEST_MESSAGE("Testing Heston characteristic function...");

    const Date settlementDate(30, March, 2017);
    Settings::instance().evaluationDate() = settlementDate;

    const DayCounter dayCounter = Actual365Fixed();
    const Handle<YieldTermStructure> riskFreeTS(flatRate(0.35, dayCounter));
    const Handle<YieldTermStructure> dividendTS(flatRate(0.17, dayCounter));

    const Handle<Quote> s0(ext::shared_ptr<Quote>(new SimpleQuote(100.0)));

    const Real v0 = 0.1;
    const Real rho = -0.85;
    const Real sigma = 0.8;
    const Real kappa = 2.0;
    const Real theta = 0.15;

    const ext::shared_ptr<HestonModel> model = ext::make_shared<HestonModel>(
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho));

    const Real u[] = {1.0, 0.45, 3, 4};
    const Real t[] = {0.01, 23.2, 3.2};

    const COSHestonEngine cosEngine(model);
    const AnalyticHestonEngine analyticEngine(model);

    constexpr double tol = 100 * QL_EPSILON;
    for (Real i : u)
    {
        for (Real j : t)
        {
            const std::complex<Real> c = cosEngine.chF(i, j);
            const std::complex<Real> a = analyticEngine.chF(i, j);

            const Real error = std::abs(a - c);
            if (error > tol)
            {
                BOOST_ERROR(" failed to reproduce prices with characteristic Fct"
                            << "\n    Cos Engine:      " << c << "\n    analytic engine: " << a
                            << "\n    difference:      " << error);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAndersenPiterbargPricing)
{
    BOOST_TEST_MESSAGE("Testing Andersen-Piterbarg method to "
                       "price under the Heston model...");

    const Date settlementDate(30, March, 2017);
    Settings::instance().evaluationDate() = settlementDate;

    const DayCounter dayCounter = Actual365Fixed();
    const Handle<YieldTermStructure> riskFreeTS(flatRate(0.10, dayCounter));
    const Handle<YieldTermStructure> dividendTS(flatRate(0.06, dayCounter));

    const Handle<Quote> s0(ext::shared_ptr<Quote>(new SimpleQuote(100.0)));

    const Real v0 = 0.1;
    const Real rho = 0.80;
    const Real sigma = 0.75;
    const Real kappa = 1.0;
    const Real theta = 0.1;

    const ext::shared_ptr<HestonModel> model = ext::make_shared<HestonModel>(
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho));

    const ext::shared_ptr<AnalyticHestonEngine> andersenPiterbargLaguerreEngine(ext::make_shared<AnalyticHestonEngine>(
        model, AnalyticHestonEngine::AndersenPiterbarg, AnalyticHestonEngine::Integration::gaussLaguerre()));

    const ext::shared_ptr<AnalyticHestonEngine> andersenPiterbargLobattoEngine(ext::make_shared<AnalyticHestonEngine>(
        model, AnalyticHestonEngine::AndersenPiterbarg,
        AnalyticHestonEngine::Integration::gaussLobatto(Null<Real>(), 1e-9, 10000), 1e-9));

    const ext::shared_ptr<AnalyticHestonEngine> andersenPiterbargSimpsonEngine(ext::make_shared<AnalyticHestonEngine>(
        model, AnalyticHestonEngine::AndersenPiterbarg, AnalyticHestonEngine::Integration::discreteSimpson(256), 1e-8));

    const ext::shared_ptr<AnalyticHestonEngine> andersenPiterbargTrapezoidEngine(
        ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::AndersenPiterbarg,
                                               AnalyticHestonEngine::Integration::discreteTrapezoid(164), 1e-8));

    const ext::shared_ptr<AnalyticHestonEngine> andersenPiterbargTrapezoidEngine2(
        ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::AndersenPiterbarg,
                                               AnalyticHestonEngine::Integration::trapezoid(1e-8, 256), 1e-8));

    const ext::shared_ptr<ExponentialFittingHestonEngine> andersenPiterbargExponentialFittingEngine(
        ext::make_shared<ExponentialFittingHestonEngine>(model));

    const ext::shared_ptr<PricingEngine> engines[] = {
        andersenPiterbargLaguerreEngine,  andersenPiterbargLobattoEngine,    andersenPiterbargSimpsonEngine,
        andersenPiterbargTrapezoidEngine, andersenPiterbargTrapezoidEngine2, andersenPiterbargExponentialFittingEngine};

    const std::string algos[] = {"Gauss-Laguerre",     "Gauss-Lobatto", "Discrete Simpson",
                                 "Discrete Trapezoid", "Trapezoid",     "Exponential Fitting"};

    const ext::shared_ptr<PricingEngine> analyticEngine(ext::make_shared<AnalyticHestonEngine>(model, 192));

    const Date maturityDates[] = {settlementDate + Period(1, Days), settlementDate + Period(1, Weeks),
                                  settlementDate + Period(1, Years), settlementDate + Period(10, Years)};

    const Option::Type optionTypes[] = {Option::Call, Option::Put};
    const Real strikes[] = {50, 75, 90, 100, 110, 130, 150, 200};

    const Real tol = 1e-8;

    for (auto maturityDate : maturityDates)
    {
        const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturityDate);

        for (auto optionType : optionTypes)
        {
            for (Real strike : strikes)
            {
                VanillaOption option(ext::make_shared<PlainVanillaPayoff>(optionType, strike), exercise);

                option.setPricingEngine(analyticEngine);
                const Real expected = option.NPV();

                for (Size k = 0; k < std::size(engines); ++k)
                {
                    option.setPricingEngine(engines[k]);
                    const Real calculated = option.NPV();

                    const Real error = std::fabs(calculated - expected);

                    if (error > tol)
                    {
                        BOOST_ERROR(" failed to reproduce prices with Andersen-"
                                    "Piterbarg control variate"
                                    << "\n    algorithm      : " << algos[k] << "\n    strike         : " << strike
                                    << "\n    control variate: " << calculated << "\n    classic engine : " << expected
                                    << "\n    difference:      " << error);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAndersenPiterbargControlVariateIntegrand)
{
    BOOST_TEST_MESSAGE("Testing Andersen-Piterbarg Integrand "
                       "with control variate...");

    const Date settlementDate(17, April, 2017);
    Settings::instance().evaluationDate() = settlementDate;
    const Date maturityDate = settlementDate + Period(2, Years);

    const DayCounter dayCounter = Actual365Fixed();
    const Rate r = 0.075;
    const Rate q = 0.05;
    const Handle<YieldTermStructure> rTS(flatRate(r, dayCounter));
    const Handle<YieldTermStructure> qTS(flatRate(q, dayCounter));

    const Time maturity = dayCounter.yearFraction(settlementDate, maturityDate);
    const DiscountFactor df = rTS->discount(maturity);

    const Handle<Quote> s0(ext::shared_ptr<Quote>(new SimpleQuote(100.0)));
    const Real fwd = s0->value() * qTS->discount(maturity) / df;

    const Real strike = 150;
    const Real sx = std::log(strike);
    const Real dd = std::log(s0->value() * qTS->discount(maturity) / df);

    const Real v0 = 0.08;
    const Real rho = -0.8;
    const Real sigma = 0.5;
    const Real kappa = 4.0;
    const Real theta = 0.05;

    const ext::shared_ptr<HestonModel> hestonModel(
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, v0, kappa, theta, sigma, rho)));

    const ext::shared_ptr<COSHestonEngine> cosEngine(ext::make_shared<COSHestonEngine>(hestonModel));

    const ext::shared_ptr<AnalyticHestonEngine> engine(ext::make_shared<AnalyticHestonEngine>(
        hestonModel, AnalyticHestonEngine::AndersenPiterbarg, AnalyticHestonEngine::Integration::gaussLaguerre()));

    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike),
                         ext::make_shared<EuropeanExercise>(maturityDate));
    option.setPricingEngine(engine);

    const Real refNPV = option.NPV();

    const Volatility implStdDev = blackFormulaImpliedStdDev(Option::Call, strike, fwd, refNPV, df);

    const Real var = cosEngine->var(maturity);
    const Real stdDev = std::sqrt(var);

    const Real d = (std::log(s0->value() / strike) + (r - q) * maturity + 0.5 * var) / stdDev;

    const Real skew = cosEngine->skew(maturity);
    const Real kurt = cosEngine->kurtosis(maturity);

    const NormalDistribution n;

    const Real q3 = 1 / 6. * s0->value() * stdDev * (2 * stdDev - d) * n(d);
    const Real q4 = 1 / 24. * s0->value() * stdDev * (d * d - 3 * d * stdDev - 1) * n(d);
    const Real q5 = 1 / 72. * s0->value() * stdDev *
                    (d * d * d * d - 5 * d * d * d * stdDev - 6 * d * d + 15 * d * stdDev + 3) * n(d);

    const Real bsNPV = blackFormula(Option::Call, strike, fwd, stdDev, df);

    // different variance values for the control variate
    const Real variances[] = {
        v0 * maturity, ((1 - std::exp(-kappa * maturity)) * (v0 - theta) / (kappa * maturity) + theta) * maturity,
        // second moment as control variate
        var,
        // third and fourth moment pricing based on
        // Corrado C. and T. Su, (1996-b),
        // “Skewness and Kurtosis in S&P 500 IndexReturns Implied by Option Prices”,
        // Journal of Financial Research 19 (2), 175-192.
        squared(blackFormulaImpliedStdDev(Option::Call, strike, fwd, bsNPV + skew * q3, df)),
        squared(blackFormulaImpliedStdDev(Option::Call, strike, fwd, bsNPV + skew * q3 + kurt * q4, df)),
        // Moment matching based on
        // Rubinstein M., (1998), “Edgeworth Binomial Trees”,
        // Journal of Derivatives 5 (3), 20-27.
        squared(
            blackFormulaImpliedStdDev(Option::Call, strike, fwd, bsNPV + skew * q3 + kurt * q4 + skew * skew * q5, df)),
        // implied vol as control variate
        squared(implStdDev),
        // remaining function becomes zero for u -> 0
        -8.0 * std::log(engine->chF(std::complex<Real>(0, -0.5), maturity).real())};

    for (Size i = 0; i < std::size(variances); ++i)
    {
        const Real sigmaBS = std::sqrt(variances[i] / maturity);

        for (Real u = 0.001; u < 15; u *= 1.05)
        {
            const std::complex<Real> z(u, -0.5);

            const std::complex<Real> phiBS =
                std::exp(-0.5 * sigmaBS * sigmaBS * maturity * (z * z + std::complex<Real>(-z.imag(), z.real())));

            const std::complex<Real> ex = std::exp(std::complex<Real>(0.0, u * (dd - sx)));

            const std::complex<Real> chf = engine->chF(z, maturity);

            const Real orig = (-ex * chf / (u * u + 0.25)).real();
            const Real cv = (ex * (phiBS - chf) / (u * u + 0.25)).real();

            if (std::fabs(cv) > 0.03)
            {
                BOOST_ERROR(" Control variate function is greater "
                            "than original function"
                            << "\n    control variate method  : " << i << "\n    z value                 : " << u
                            << "\n    control variate function: " << cv << "\n    original function       : " << orig);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAndersenPiterbargConvergence)
{
    BOOST_TEST_MESSAGE("Testing Andersen-Piterbarg pricing convergence...");

    const Date settlementDate(5, July, 2002);
    Settings::instance().evaluationDate() = settlementDate;
    const Date maturityDate(5, July, 2003);

    const DayCounter dayCounter = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(0.01, dayCounter));
    const Handle<YieldTermStructure> qTS(flatRate(0.02, dayCounter));

    const Handle<Quote> s0(ext::shared_ptr<Quote>(new SimpleQuote(100.0)));

    const Real v0 = 0.04;
    const Real rho = -0.5;
    const Real sigma = 1.0;
    const Real kappa = 4.0;
    const Real theta = 0.25;

    const ext::shared_ptr<HestonModel> hestonModel(
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, v0, kappa, theta, sigma, rho)));

    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, s0->value()),
                         ext::make_shared<EuropeanExercise>(maturityDate));


    // Alan Lewis reference prices posted in
    // http://wilmott.com/messageview.cfm?catid=34&threadid=90957
    const Real reference = 16.070154917028834278213466703938231827658768230714;

    const Real diffs[] = {0.0892433814611486298, 0.00013096156482816923, 1.34107015270501506e-07,
                          1.22913235145460931e-10, 1.24344978758017533e-13};

    for (Size n = 10; n <= 50; n += 10)
    {
        option.setPricingEngine(
            ext::make_shared<AnalyticHestonEngine>(hestonModel, AnalyticHestonEngine::AndersenPiterbarg,
                                                   AnalyticHestonEngine::Integration::discreteTrapezoid(n), 1e-13));

        const Real calculatedDiff = std::fabs(option.NPV() - reference);
        if (calculatedDiff > 1.25 * diffs[n / 10 - 1])
            BOOST_ERROR("failed to prove convergence for trapezoid rule "
                        << "\n  calculated difference: " << calculatedDiff
                        << "\n  expected difference:   " << diffs[n / 10 - 1]);
    }
}

BOOST_AUTO_TEST_CASE(testAndersenPiterbargLimitAtSmallDecayRate)
{
    BOOST_TEST_MESSAGE("Testing the Andersen-Piterbarg integration limit where log(u) takes most of it...");

    // #299: the limit u solves c_inf u + log(u) = L, L = -log(epsilon). Its search stepped down from L / c_inf in
    // growing steps; where log(u) is more than about two thirds of L, as at epsilon 1e-17 from c_inf 4e-11 down, it
    // went below 0 and threw "unable to bracket root". It now searches between bounds below and above the root. Each
    // limit here is the root to a relative 1e-12, those the old search found included.
    using Integration = AnalyticHestonEngine::Integration;
    const auto checkRoot = [](Real cInf, Real epsilon, Real v0, Time t)
    {
        BOOST_TEST_CONTEXT("c_inf " << cInf << ", epsilon " << epsilon)
        {
            try
            {
                const Real u = Integration::andersenPiterbargIntegrationLimit(cInf, epsilon, v0, t);
                const auto f = [cInf, epsilon](Real x) { return cInf * x + std::log(x) + std::log(epsilon); };
                BOOST_CHECK_LT(f(u * (1.0 - 1e-12)), 0.0);
                BOOST_CHECK_GT(f(u * (1.0 + 1e-12)), 0.0);
            }
            catch (const Error& e)
            {
                BOOST_ERROR("threw " << e.what());
            }
        }
    };
    for (Real epsilon : {1e-17, 1e-25, 3e-42})
        for (Real cInf : {1e-6, 1e-8, 1e-10, 4e-11, 3e-11, 1e-11, 1e-14})
            checkRoot(cInf, epsilon, 0.04, 0.5);
    // Where rounding leaves the left side at most L at the bracket's top, the top is the root to rounding, and Brent
    // would refuse the bracket: 1 / epsilon at a tiny c_inf, and 1 next to c_inf = L, where v0 t is large enough
    // that the Gaussian part's root lies below it.
    checkRoot(1e-300, 0.7, 0.04, 0.5);
    checkRoot(std::nextafter(-std::log(0.1), 3.0), 0.1, 1.0, 10.0);

    // Through the engine: andersenPiterbargEpsilon 1e-4 at rho = -0.5, v0 = theta = 1e-4, sigma 0.5 and two years
    // gives c_inf 5.2e-4 and epsilon 3.3e-6, where the root, about 7,200, has log(u) at 70 % of L.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const auto model =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, 1e-4, 1.0, 1e-4, 0.5, -0.5));
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                         ext::make_shared<EuropeanExercise>(today + Period(730, Days)));
    // exp-sinh takes no limit
    option.setPricingEngine(
        ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::OptimalCV, Integration::expSinh(1e-12)));
    const Real expected = option.NPV();
    option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::AndersenPiterbarg,
                                                                   Integration::simpson(1e-8), 1e-4));
    try
    {
        BOOST_CHECK_SMALL(option.NPV() - expected, 1e-5);
    }
    catch (const Error& e)
    {
        BOOST_ERROR("Simpson's rule with the Andersen-Piterbarg limit at andersenPiterbargEpsilon 1e-4 threw "
                    << e.what());
    }
}

BOOST_AUTO_TEST_CASE(testAndersenPiterbargLimitAtAverageVariance)
{
    BOOST_TEST_MESSAGE("Testing the Andersen-Piterbarg integration limit's Gaussian part at the average variance...");

    /* #339: below u of about 1 / (sigma t) the characteristic function decays as a Gaussian at the average variance
       theta + (v0 - theta) (1 - e^{-kappa t}) / (kappa t), and the limit's Gaussian part took v0. Well above theta the
       limit fell short of where the integrand had decayed; well below it, the limit lay so far out that
       Gauss-Kronrod's first panel saw nothing of the integrand. Gauss-Kronrod at 1e-8 against exp-sinh, which takes no
       limit: these were 0.019 to 0.55 off above theta and 0.85 to 98 off below it, and doCalculation 0.017 and 0.80
       off. */
    using Integration = AnalyticHestonEngine::Integration;
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    // theta 0.04; a strike of 0 is the forward
    struct Case
    {
        Real v0, kappa, sigma, rho;
        Period maturity;
        Real strike, andersenPiterbargEpsilon;
    };
    const Case aboveAt1e8 = {2.56, 10.0, 0.5, 0.5, Period(10, Years), 80.0, 1e-8};
    const Case aboveAtDefault = {2.56, 10.0, 0.2, 0.5, Period(10, Years), 80.0, 1e-25};
    const Case below = {1e-9, 1.0, 0.5, -0.5, Period(365, Days), 110.0, 1e-25};

    using Pricer = std::function<Real(const ext::shared_ptr<HestonModel>&, VanillaOption&, Real)>;
    const auto test = [&](const Case& c, const std::string& what, const Pricer& price)
    {
        const auto model = ext::make_shared<HestonModel>(
            ext::make_shared<HestonProcess>(rTS, qTS, s0, c.v0, c.kappa, 0.04, c.sigma, c.rho));
        const Date maturity = today + c.maturity;
        const Real strike =
            c.strike != 0.0 ? c.strike : s0->value() * qTS->discount(maturity) / rTS->discount(maturity);
        VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike),
                             ext::make_shared<EuropeanExercise>(maturity));
        option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::OptimalCV,
                                                                       Integration::expSinh(1e-12)));
        const Real expected = option.NPV();
        BOOST_TEST_CONTEXT(what << ", v0 " << c.v0 << ", strike " << strike)
        {
            try
            {
                BOOST_CHECK_SMALL(price(model, option, strike) - expected, 1e-7);
            }
            catch (const Error& e)
            {
                BOOST_ERROR("threw " << e.what());
            }
        }
    };

    const std::pair<AnalyticHestonEngine::ComplexLogFormula, std::string> formulas[] = {
        {AnalyticHestonEngine::AndersenPiterbarg, "AndersenPiterbarg"},
        {AnalyticHestonEngine::AndersenPiterbargOptCV, "AndersenPiterbargOptCV"},
        {AnalyticHestonEngine::AngledContour, "AngledContour"},
        {AnalyticHestonEngine::AngledContourNoCV, "AngledContourNoCV"},
        {AnalyticHestonEngine::OptimalCV, "OptimalCV"}};
    for (const Case& c : {aboveAt1e8, aboveAtDefault, below})
    {
        for (const auto& [cpxLog, name] : formulas)
            test(c, name,
                 [&c, cpxLog](const ext::shared_ptr<HestonModel>& model, VanillaOption& option, Real)
                 {
                     option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
                         model, cpxLog, Integration::gaussKronrod(1e-8), c.andersenPiterbargEpsilon));
                     return option.NPV();
                 });

        // AsymptoticChF's control variate carries e^{Re psi}, and it is refused where Re psi is 0.1 or more (#342):
        // 261, 1,644 and 0.36 here. Before, Gauss-Kronrod threw at the first two, where e^{Re psi} is 2e113 and
        // overflows, so they were skipped; the last priced within 1e-7.
        BOOST_TEST_CONTEXT("AsymptoticChF, v0 " << c.v0)
        {
            const auto model = ext::make_shared<HestonModel>(
                ext::make_shared<HestonProcess>(rTS, qTS, s0, c.v0, c.kappa, 0.04, c.sigma, c.rho));
            VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, c.strike),
                                 ext::make_shared<EuropeanExercise>(today + c.maturity));
            option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::AsymptoticChF,
                                                                           Integration::gaussKronrod(1e-8),
                                                                           c.andersenPiterbargEpsilon));
            BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("needs Re psi below 0.1"));
        }
    }

    // the deprecated doCalculation at the forward, where its scale (#343) doesn't enter
    Case belowAtForward = below, aboveAtForward = aboveAt1e8;
    belowAtForward.strike = aboveAtForward.strike = 0.0;
    for (const Case& c : {belowAtForward, aboveAtForward})
        for (const auto cpxLog : {AnalyticHestonEngine::AndersenPiterbarg, AnalyticHestonEngine::OptimalCV})
            test(c, cpxLog == AnalyticHestonEngine::OptimalCV ? "doCalculation, OptimalCV" : "doCalculation",
                 [&](const ext::shared_ptr<HestonModel>& model, VanillaOption&, Real strike)
                 {
                     const Date maturity = today + c.maturity;
                     const AnalyticHestonEngine engine(model, cpxLog, Integration::gaussKronrod(1e-8),
                                                       c.andersenPiterbargEpsilon);
                     Real value = 0.0;
                     Size evaluations = 0;
                     QL_DEPRECATED_DISABLE_WARNING
                     AnalyticHestonEngine::doCalculation(rTS->discount(maturity), qTS->discount(maturity), s0->value(),
                                                         strike, dc.yearFraction(today, maturity), c.kappa, 0.04,
                                                         c.sigma, c.v0, c.rho, PlainVanillaPayoff(Option::Call, strike),
                                                         Integration::gaussKronrod(1e-8), cpxLog, &engine, value,
                                                         evaluations);
                     QL_DEPRECATED_ENABLE_WARNING
                     return value;
                 });

    /* Integration::gaussKronrod splits the range three times before accepting an interval (#346), and at that depth the
       rows below theta priced within 1e-7 with the limit's Gaussian part at v0 too. So they are priced again at a
       minimum depth of 0, the rule before #346, where the limit's position shows. */
    for (const auto& [cpxLog, name] : formulas)
        test(below, name + ", at a minimum depth of 0",
             [&below, cpxLog](const ext::shared_ptr<HestonModel>& model, VanillaOption& option, Real)
             {
                 option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
                     model, cpxLog, Integration::gaussKronrod(1e-8, 1000, 0), below.andersenPiterbargEpsilon));
                 return option.NPV();
             });
    for (const auto cpxLog : {AnalyticHestonEngine::AndersenPiterbarg, AnalyticHestonEngine::OptimalCV})
        test(belowAtForward,
             cpxLog == AnalyticHestonEngine::OptimalCV ? "doCalculation, OptimalCV, at a minimum depth of 0" :
                                                         "doCalculation, at a minimum depth of 0",
             [&, cpxLog](const ext::shared_ptr<HestonModel>& model, VanillaOption&, Real strike)
             {
                 const Case& c = belowAtForward;
                 const Date maturity = today + c.maturity;
                 const AnalyticHestonEngine engine(model, cpxLog, Integration::gaussKronrod(1e-8, 1000, 0),
                                                   c.andersenPiterbargEpsilon);
                 Real value = 0.0;
                 Size evaluations = 0;
                 QL_DEPRECATED_DISABLE_WARNING
                 AnalyticHestonEngine::doCalculation(rTS->discount(maturity), qTS->discount(maturity), s0->value(),
                                                     strike, dc.yearFraction(today, maturity), c.kappa, 0.04, c.sigma,
                                                     c.v0, c.rho, PlainVanillaPayoff(Option::Call, strike),
                                                     Integration::gaussKronrod(1e-8, 1000, 0), cpxLog, &engine, value,
                                                     evaluations);
                 QL_DEPRECATED_ENABLE_WARNING
                 return value;
             });
}

BOOST_AUTO_TEST_CASE(testDoCalculationAwayFromTheForward)
{
    BOOST_TEST_MESSAGE("Testing the deprecated AnalyticHestonEngine::doCalculation away from the forward...");

    /* #343: doCalculation scaled its control variate's correction by sqrt(K F) / pi where calculate() takes F / pi, so
       away from the forward the correction was sqrt(K / F) times what it should be. By Gauss-Kronrod at 1e-8 against
       exp-sinh, which calculate() met to 5e-12, these were 0.023 to 0.188 off with AndersenPiterbarg and OptimalCV
       (AngledContour here), 0.040 to 0.133 with AndersenPiterbargOptCV, and 4.7 to 3,539 with AsymptoticChF, whose
       control variate is worth up to 23,746 here. Since #342 AsymptoticChF is refused at kappa 1, where Re psi is 0.54
       to 7.40, so its correction is checked at kappa 0.1 and sigma 0.5, where Re psi is 0.057 and 0.072 and OptimalCV
       takes AsymptoticChF too; with #343's scaling it was 0.21 to 0.62 off there. */
    using Integration = AnalyticHestonEngine::Integration;
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const Real v0 = 0.04, theta = 0.04, rho = -0.5;

    struct Parameters
    {
        Real kappa, sigma;
        bool asymptoticChFRefused;
    };
    const std::pair<AnalyticHestonEngine::ComplexLogFormula, std::string> formulas[] = {
        {AnalyticHestonEngine::AndersenPiterbarg, "AndersenPiterbarg"},
        {AnalyticHestonEngine::AndersenPiterbargOptCV, "AndersenPiterbargOptCV"},
        {AnalyticHestonEngine::AsymptoticChF, "AsymptoticChF"},
        {AnalyticHestonEngine::OptimalCV, "OptimalCV"}};
    for (const Parameters& p : {Parameters{1.0, 0.2, true}, Parameters{1.0, 0.5, true}, Parameters{0.1, 0.5, false}})
    {
        const auto model = ext::make_shared<HestonModel>(
            ext::make_shared<HestonProcess>(rTS, qTS, s0, v0, p.kappa, theta, p.sigma, rho));
        for (Integer years : {1, 5})
        {
            const Date maturity = today + Period(years, Years);
            for (Real strike : {80.0, 125.0})
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    const PlainVanillaPayoff payoff(type, strike);
                    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(payoff),
                                         ext::make_shared<EuropeanExercise>(maturity));
                    // AngledContour, which OptimalCV takes at kappa 1; at kappa 0.1 OptimalCV takes AsymptoticChF
                    option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
                        model, AnalyticHestonEngine::AngledContour, Integration::expSinh(1e-12)));
                    const Real expected = option.NPV();
                    for (const auto& [cpxLog, name] : formulas)
                        BOOST_TEST_CONTEXT(name << ", kappa " << p.kappa << ", sigma " << p.sigma << ", " << years
                                                << " years, " << type << " struck at " << strike)
                        {
                            const AnalyticHestonEngine engine(model, cpxLog, Integration::gaussKronrod(1e-8));
                            Real value = 0.0;
                            Size evaluations = 0;
                            const auto price = [&]()
                            {
                                QL_DEPRECATED_DISABLE_WARNING
                                AnalyticHestonEngine::doCalculation(
                                    rTS->discount(maturity), qTS->discount(maturity), s0->value(), strike,
                                    dc.yearFraction(today, maturity), p.kappa, theta, p.sigma, v0, rho, payoff,
                                    Integration::gaussKronrod(1e-8), cpxLog, &engine, value, evaluations);
                                QL_DEPRECATED_ENABLE_WARNING
                            };
                            if (cpxLog == AnalyticHestonEngine::AsymptoticChF && p.asymptoticChFRefused)
                            {
                                BOOST_CHECK_EXCEPTION(price(), Error, ExpectedErrorMessage("needs Re psi below 0.1"));
                            }
                            else
                            {
                                try
                                {
                                    price();
                                    BOOST_CHECK_SMALL(value - expected, 1e-7);
                                }
                                catch (const Error& e)
                                {
                                    BOOST_ERROR("threw " << e.what());
                                }
                            }
                        }
                }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAndersenPiterbargLimitWhereTheIntegrandFallsToEpsilon)
{
    BOOST_TEST_MESSAGE("Testing the Andersen-Piterbarg integration limit where the integrand falls to epsilon...");

    /* #340 and #347: the limit was the larger of two roots, each where an asymptotic of the integrand's modulus
       |phi(u - i (alpha + 1))| / u falls to epsilon. The exponential e^{-c_inf u} left out the asymptotic's constant
       e^{Re psi} (#340), and between the Gaussian regime and the exponential one phi follows neither (#347). Where the
       limit stopped short, the integrand there was above epsilon, and the truncation cost more than the
       andersenPiterbargEpsilon the caller set. By Gauss-Kronrod at 1e-8 against exp-sinh, which takes no limit, these
       were 1.7 to 35 times epsilon off at kappa 5 and 10 years, where Re psi is 10.9; 2.7 to 2.9 times where the
       Gaussian root is the larger even of the exponential root with its constant, Re psi being 0.28; and 1.04 to 1.06
       times where Re psi is -0.05. AsymptoticChF is refused at the first two since #342, where Re psi is 0.1 or more.
     */
    using Integration = AnalyticHestonEngine::Integration;
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    // theta 0.04
    struct Case
    {
        Real v0, kappa, sigma, rho;
        Period maturity;
        Real strike, andersenPiterbargEpsilon;
        bool asymptoticChFRefused;
    };
    const Case cases[] = {{0.04, 5.0, 1.0, -0.5, Period(10, Years), 100.0, 1e-6, true},
                          {0.64, 0.1, 0.5, 0.0, Period(91, Days), 100.0, 1e-8, true},
                          {0.64, 0.1, 0.5, 0.5, Period(91, Days), 80.0, 1e-8, false}};
    const std::pair<AnalyticHestonEngine::ComplexLogFormula, std::string> formulas[] = {
        {AnalyticHestonEngine::AndersenPiterbarg, "AndersenPiterbarg"},
        {AnalyticHestonEngine::AndersenPiterbargOptCV, "AndersenPiterbargOptCV"},
        {AnalyticHestonEngine::AngledContour, "AngledContour"},
        {AnalyticHestonEngine::AngledContourNoCV, "AngledContourNoCV"},
        {AnalyticHestonEngine::OptimalCV, "OptimalCV"},
        {AnalyticHestonEngine::AsymptoticChF, "AsymptoticChF"}};
    for (const Case& c : cases)
    {
        const auto model = ext::make_shared<HestonModel>(
            ext::make_shared<HestonProcess>(rTS, qTS, s0, c.v0, c.kappa, 0.04, c.sigma, c.rho));
        const Date maturity = today + c.maturity;
        const PlainVanillaPayoff payoff(Option::Call, c.strike);
        VanillaOption option(ext::make_shared<PlainVanillaPayoff>(payoff),
                             ext::make_shared<EuropeanExercise>(maturity));
        option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::OptimalCV,
                                                                       Integration::expSinh(1e-12)));
        const Real expected = option.NPV();
        for (const auto& [cpxLog, name] : formulas)
        {
            BOOST_TEST_CONTEXT(name << ", v0 " << c.v0 << ", kappa " << c.kappa << ", rho " << c.rho)
            {
                if (cpxLog == AnalyticHestonEngine::AsymptoticChF && c.asymptoticChFRefused)
                {
                    option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
                        model, cpxLog, Integration::gaussKronrod(1e-8), c.andersenPiterbargEpsilon));
                    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("needs Re psi below 0.1"));
                    continue;
                }
                try
                {
                    option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
                        model, cpxLog, Integration::gaussKronrod(1e-8), c.andersenPiterbargEpsilon));
                    BOOST_CHECK_SMALL(option.NPV() - expected, c.andersenPiterbargEpsilon);
                }
                catch (const Error& e)
                {
                    BOOST_ERROR("threw " << e.what());
                }
            }
        }

        // the deprecated doCalculation, which reads its limit off phi(u - i / 2)
        for (const auto cpxLog : {AnalyticHestonEngine::AndersenPiterbarg, AnalyticHestonEngine::OptimalCV})
            BOOST_TEST_CONTEXT("doCalculation, "
                               << (cpxLog == AnalyticHestonEngine::OptimalCV ? "OptimalCV" : "AndersenPiterbarg")
                               << ", v0 " << c.v0 << ", kappa " << c.kappa << ", rho " << c.rho)
            {
                const AnalyticHestonEngine engine(model, cpxLog, Integration::gaussKronrod(1e-8),
                                                  c.andersenPiterbargEpsilon);
                Real value = 0.0;
                Size evaluations = 0;
                try
                {
                    QL_DEPRECATED_DISABLE_WARNING
                    AnalyticHestonEngine::doCalculation(rTS->discount(maturity), qTS->discount(maturity), s0->value(),
                                                        c.strike, dc.yearFraction(today, maturity), c.kappa, 0.04,
                                                        c.sigma, c.v0, c.rho, payoff, Integration::gaussKronrod(1e-8),
                                                        cpxLog, &engine, value, evaluations);
                    QL_DEPRECATED_ENABLE_WARNING
                    BOOST_CHECK_SMALL(value - expected, c.andersenPiterbargEpsilon);
                }
                catch (const Error& e)
                {
                    BOOST_ERROR("threw " << e.what());
                }
            }
    }
}

BOOST_AUTO_TEST_CASE(testAsymptoticChFRefusedWhereRePsiIsLarge)
{
    BOOST_TEST_MESSAGE("Testing that the AsymptoticChF control variate is refused where Re psi is large...");

    /* #342: AsymptoticChF's control variate carries e^{psi}, so near u = 0 the integrand it leaves is about e^{Re psi}
       times the price's scale, and a rule's error on it is multiplied by that. Where Re psi is 0.1 or more, the bound
       below which OptimalCV takes it, it is refused, through calculate(), the deprecated doCalculation and
       ExponentialFittingHestonEngine alike. Before, at kappa 3, two years, sigma 0.3, v0 0.01 and rho 0.3, where
       Re psi is 9.94, a call struck at 110 came out 1.2e-2 off on Gauss-Laguerre with 128 nodes, through calculate()
       and doCalculation; and ExponentialFittingHestonEngine's AsymptoticChF at kappa 1, one year, sigma 0.3, v0 0.16
       and rho 0, where Re psi is 2.84, came out 3.8e-3 off an at-the-money call. AngledContour, which OptimalCV takes
       there, prices both. */
    using Integration = AnalyticHestonEngine::Integration;
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const Real theta = 0.04;
    const auto hestonModel = [&](Real v0, Real kappa, Real sigma, Real rho)
    {
        return ext::make_shared<HestonModel>(
            ext::make_shared<HestonProcess>(rTS, qTS, s0, v0, kappa, theta, sigma, rho));
    };
    const ExpectedErrorMessage refusal("needs Re psi below 0.1");

    {
        const Real v0 = 0.01, kappa = 3.0, sigma = 0.3, rho = 0.3, strike = 110.0;
        const auto model = hestonModel(v0, kappa, sigma, rho);
        const Date maturity = today + Period(2, Years);
        const PlainVanillaPayoff payoff(Option::Call, strike);
        VanillaOption option(ext::make_shared<PlainVanillaPayoff>(payoff),
                             ext::make_shared<EuropeanExercise>(maturity));
        option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::AngledContour,
                                                                       Integration::expSinh(1e-12)));
        const Real expected = option.NPV();
        const Integration laguerre = Integration::gaussLaguerre(128);

        BOOST_TEST_CONTEXT("calculate()")
        {
            option.setPricingEngine(
                ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::AsymptoticChF, laguerre));
            BOOST_CHECK_EXCEPTION(option.NPV(), Error, refusal);
            for (const auto cpxLog : {AnalyticHestonEngine::AngledContour, AnalyticHestonEngine::OptimalCV})
            {
                option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(model, cpxLog, laguerre));
                BOOST_CHECK_SMALL(option.NPV() - expected, 1e-8);
            }
        }

        // doCalculation takes OptimalCV, which takes AngledContour here, but not AngledContour itself
        BOOST_TEST_CONTEXT("doCalculation")
        {
            for (const auto cpxLog : {AnalyticHestonEngine::AsymptoticChF, AnalyticHestonEngine::OptimalCV})
            {
                const AnalyticHestonEngine engine(model, cpxLog, laguerre);
                Real value = 0.0;
                Size evaluations = 0;
                const auto price = [&]()
                {
                    QL_DEPRECATED_DISABLE_WARNING
                    AnalyticHestonEngine::doCalculation(rTS->discount(maturity), qTS->discount(maturity), s0->value(),
                                                        strike, dc.yearFraction(today, maturity), kappa, theta, sigma,
                                                        v0, rho, payoff, laguerre, cpxLog, &engine, value, evaluations);
                    QL_DEPRECATED_ENABLE_WARNING
                };
                if (cpxLog == AnalyticHestonEngine::AsymptoticChF)
                {
                    BOOST_CHECK_EXCEPTION(price(), Error, refusal);
                }
                else
                {
                    BOOST_CHECK_NO_THROW(price());
                    BOOST_CHECK_SMALL(value - expected, 1e-8);
                }
            }
        }
    }

    BOOST_TEST_CONTEXT("ExponentialFittingHestonEngine")
    {
        const auto model = hestonModel(0.16, 1.0, 0.3, 0.0);
        VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                             ext::make_shared<EuropeanExercise>(today + Period(365, Days)));
        option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::AngledContour,
                                                                       Integration::expSinh(1e-12)));
        const Real expected = option.NPV();
        option.setPricingEngine(
            ext::make_shared<ExponentialFittingHestonEngine>(model, AnalyticHestonEngine::AsymptoticChF));
        BOOST_CHECK_EXCEPTION(option.NPV(), Error, refusal);
        for (const auto cv : {AnalyticHestonEngine::AngledContour, AnalyticHestonEngine::OptimalCV})
        {
            option.setPricingEngine(ext::make_shared<ExponentialFittingHestonEngine>(model, cv));
            BOOST_CHECK_SMALL(option.NPV() - expected, 1e-8);
        }
    }

    /* Below the bound an explicit AsymptoticChF prices, at kappa 0.5, three months, sigma 0.5, v0 0.01 and rho -0.7,
       where Re psi is 0.098, and at kappa 0.5, five years, sigma 1, v0 0.01 and rho -0.9, where it is 0.099. Both came
       out about 3e-5 off until #486, and are now within 1.4e-8. ExponentialFittingHestonEngine's default, OptimalCV,
       takes AsymptoticChF at the second, where c_inf times AngledContour's scaling is 0.0445, and since #373
       AngledContour at the first, where it is 0.14. */
    BOOST_TEST_CONTEXT("ExponentialFittingHestonEngine below the bound")
    {
        const struct
        {
            Real v0, kappa, sigma, rho;
            Period tenor;
            bool takesAsymptoticChF;
        } rows[] = {{0.01, 0.5, 0.5, -0.7, Period(3, Months), false}, {0.01, 0.5, 1.0, -0.9, Period(5, Years), true}};
        for (const auto& row : rows)
            BOOST_TEST_CONTEXT("sigma " << row.sigma)
            {
                const auto model = hestonModel(row.v0, row.kappa, row.sigma, row.rho);
                VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                     ext::make_shared<EuropeanExercise>(today + row.tenor));
                option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
                    model, AnalyticHestonEngine::AngledContour, Integration::expSinh(1e-12)));
                const Real expected = option.NPV();
                option.setPricingEngine(
                    ext::make_shared<ExponentialFittingHestonEngine>(model, AnalyticHestonEngine::AsymptoticChF));
                Real asymptotic = 0.0;
                BOOST_CHECK_NO_THROW(asymptotic = option.NPV());
                BOOST_CHECK_SMALL(asymptotic - expected, 1e-7);
                option.setPricingEngine(ext::make_shared<ExponentialFittingHestonEngine>(model));
                if (row.takesAsymptoticChF)
                {
                    BOOST_CHECK_EQUAL(option.NPV(), asymptotic);
                }
                else
                {
                    BOOST_CHECK_SMALL(option.NPV() - expected, 1e-8);
                }
            }
    }

    /* The bound's two uses agree to the last bit, as optimalControlVariate and the refusal take Re psi from one
       function. With rho stepped an ulp at a time where Re psi crosses 0.1, OptimalCV prices on every step, and an
       explicit AsymptoticChF is refused on exactly the steps where OptimalCV takes AngledContour, and gives OptimalCV's
       price on the others. This is a guard: before #342 it fails only because nothing was refused, and it passes with
       optimalControlVariate keeping its own copy of the expression too (GCC 15 at -O2). At one year c_inf is at most
       0.054 on [0.5, 0.8], so OptimalCV's choice goes by Re psi alone: 0.131 at rho 0.5 and 0.076 at 0.8. */
    {
        const Real v0 = 0.01, kappa = 1.0, sigma = 0.8;
        const Date maturity = today + Period(365, Days);
        const Time t = dc.yearFraction(today, maturity);
        const auto takes = [&](Real rho)
        { return AnalyticHestonEngine::optimalControlVariate(t, v0, kappa, theta, sigma, rho); };
        Real lo = 0.5, hi = 0.8;
        BOOST_REQUIRE(takes(lo) == AnalyticHestonEngine::AngledContour &&
                      takes(hi) == AnalyticHestonEngine::AsymptoticChF);
        for (Real mid = lo + (hi - lo) / 2; mid > lo && mid < hi; mid = lo + (hi - lo) / 2)
            (takes(mid) == AnalyticHestonEngine::AngledContour ? lo : hi) = mid;

        VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                             ext::make_shared<EuropeanExercise>(maturity));
        const Integration laguerre = Integration::gaussLaguerre(128);
        Real rho = lo;
        for (Size i = 0; i < 4; ++i)
            rho = std::nextafter(rho, 0.0);
        Size refused = 0, priced = 0;
        for (Size i = 0; i < 10; ++i, rho = std::nextafter(rho, 1.0))
            BOOST_TEST_CONTEXT("rho " << std::setprecision(17) << rho)
            {
                const auto model = hestonModel(v0, kappa, sigma, rho);
                option.setPricingEngine(
                    ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::OptimalCV, laguerre));
                Real optimal = 0.0;
                BOOST_CHECK_NO_THROW(optimal = option.NPV());
                option.setPricingEngine(
                    ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::AsymptoticChF, laguerre));
                if (takes(rho) == AnalyticHestonEngine::AngledContour)
                {
                    BOOST_CHECK_EXCEPTION(option.NPV(), Error, refusal);
                    ++refused;
                }
                else
                {
                    BOOST_CHECK_EQUAL(option.NPV(), optimal);
                    ++priced;
                }
            }
        BOOST_CHECK(refused > 0 && priced > 0);
    }
}

BOOST_AUTO_TEST_CASE(testExponentialFittingTakesAngledContourAboveItsBound)
{
    BOOST_TEST_MESSAGE("Testing that ExponentialFittingHestonEngine's default takes AngledContour above its bound...");

    /* #373: where optimalControlVariate takes AsymptoticChF, ExponentialFittingHestonEngine's default, OptimalCV,
       took it at the scaling of 1 its rule is fitted at, and came out up to 4.0e-4 off on a spot of 100. It takes
       AngledContour where c_inf times AngledContour's scaling is at least 0.05. The first four rows are the worst of
       four samples, 1.2e-5 to 4.0e-4 off before, two of them calls worth 1.2e-8 and 1.2e-13; the fifth is at 0.0517,
       1.6e-5 off before. All five are now within 1.6e-9, at AngledContour's price. Below the bound AngledContour can
       be the worse of the two, and the default still takes AsymptoticChF: at 0.0307, where AngledContour is 3.5e-6
       off and AsymptoticChF at the scaling of 1 2.9e-8, and at 0.0475, where they are 1.3e-5 and 8.6e-7 off. Since
       #486 AsymptoticChF's price is checked there, and on both rows the engine takes AnalyticHestonEngine's, the
       expected price. Where a scaling is given, or an alpha other than -0.5, the default takes
       optimalControlVariate's choice as before, unchecked, and at such an alpha AsymptoticChF is refused (#487). */
    using Integration = AnalyticHestonEngine::Integration;
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const ExpectedErrorMessage alphaRefusal("alpha must be equal to -0.5");

    const struct
    {
        Real kappa, theta;
        Period tenor;
        Real sigma, v0, rho, strike, r, q, tolerance;
        bool takesAngledContour;
    } rows[] = {
        {0.1, 0.04, Period(10, Years), 0.5, 1e-5, 0.0, 125.0, 0.03, 0.01, 1e-8, true},
        {0.2, 0.09, Period(9, Months), 0.25, 0.0025, -0.9, 140.0, 0.05, 0.0, 1e-8, true},
        {0.575674, 0.208161, Period(113, Days), 0.335884, 0.0433461, 0.919977, 76.8216, 0.027253, 0.0189825, 1e-8,
         true},
        {0.0677778, 0.982666, Period(288, Days), 0.273701, 0.0415389, -0.913972, 240.921, -0.00516979, 0.0166465, 1e-8,
         true},
        {0.2, 0.09, Period(4, Months), 0.6, 0.0025, -0.9, 105.0, 0.05, 0.0, 1e-8, true},
        {0.2, 0.09, Period(9, Months), 2.0, 0.09, -0.9, 105.0, 0.05, 0.0, 1e-8, false},
        {0.26244, 0.350696, Period(676, Days), 2.85974, 0.74683, 0.885575, 88.9041, 0.0759784, 0.0163762, 1e-8, false}};
    for (const auto& row : rows)
        BOOST_TEST_CONTEXT("kappa " << row.kappa << ", " << row.tenor << ", sigma " << row.sigma << ", strike "
                                    << row.strike)
        {
            const Handle<YieldTermStructure> rTS(flatRate(row.r, dc)), qTS(flatRate(row.q, dc));
            const auto model = ext::make_shared<HestonModel>(
                ext::make_shared<HestonProcess>(rTS, qTS, s0, row.v0, row.kappa, row.theta, row.sigma, row.rho));
            const Date maturity = today + row.tenor;
            BOOST_REQUIRE(AnalyticHestonEngine::optimalControlVariate(dc.yearFraction(today, maturity), row.v0,
                                                                      row.kappa, row.theta, row.sigma,
                                                                      row.rho) == AnalyticHestonEngine::AsymptoticChF);
            VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, row.strike),
                                 ext::make_shared<EuropeanExercise>(maturity));
            option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::AngledContour,
                                                                           Integration::expSinh(1e-12)));
            const Real expected = option.NPV();
            option.setPricingEngine(
                ext::make_shared<ExponentialFittingHestonEngine>(model, AnalyticHestonEngine::AsymptoticChF));
            const Real asymptotic = option.NPV();
            option.setPricingEngine(ext::make_shared<ExponentialFittingHestonEngine>(model));
            const Real calculated = option.NPV();
            BOOST_CHECK_SMALL(calculated - expected, row.tolerance);
            if (!row.takesAngledContour)
            {
                BOOST_CHECK_EQUAL(calculated, asymptotic);
            }
            else
            {
                option.setPricingEngine(
                    ext::make_shared<ExponentialFittingHestonEngine>(model, AnalyticHestonEngine::AngledContour));
                BOOST_CHECK_EQUAL(calculated, option.NPV());
                option.setPricingEngine(
                    ext::make_shared<ExponentialFittingHestonEngine>(model, AnalyticHestonEngine::OptimalCV, 1.0));
                const Real optimalAtOne = option.NPV();
                option.setPricingEngine(
                    ext::make_shared<ExponentialFittingHestonEngine>(model, AnalyticHestonEngine::AsymptoticChF, 1.0));
                BOOST_CHECK_EQUAL(optimalAtOne, option.NPV());
                option.setPricingEngine(ext::make_shared<ExponentialFittingHestonEngine>(
                    model, AnalyticHestonEngine::OptimalCV, Null<Real>(), -0.25));
                BOOST_CHECK_EXCEPTION(option.NPV(), Error, alphaRefusal);
            }
        }
}

BOOST_AUTO_TEST_CASE(testExponentialFittingChecksAsymptoticChF)
{
    BOOST_TEST_MESSAGE("Testing that ExponentialFittingHestonEngine checks its AsymptoticChF price...");

    /* #486: with AsymptoticChF and no scaling given, ExponentialFittingHestonEngine's rule takes the scaling of 1 it
       is fitted at, and there calls on a spot of 100 were more than 1e-6 off on most rows where the default takes
       it. The rule now also integrates AsymptoticChF's control variate corrected, on the nodes at 1 and at 2/3.
       Where the two corrected prices are within 1e-9 times the spot of each other, the engine keeps the uncorrected
       price where the corrected one at 1 is within that of it, to the bit, and takes the corrected one otherwise.
       Where they aren't, it takes AnalyticHestonEngine's price with AngledContour on exp-sinh at 1e-12; where that
       throws, with OptimalCV; and where both do, the uncorrected price, as before. The rows: three kept, the second
       with the spot and strike ten times larger, the third at 20 years, where the uncorrected price is 2.9e-8 from
       the corrected one and 1.8e-7 before discounting, as the tolerance is on prices; three corrected,
       by 2.1e-5, 1.2e-6 and 1.35e-7; three that fall back, the last next to rho = 1, where OptimalCV on exp-sinh is
       5e-3 off and the uncorrected price 2.2, and its expected value is Gauss-Lobatto's on AngledContour at 1e-12 and
       COS's, which agree within 1e-9; one where only OptimalCV prices; and one, with an explicit AsymptoticChF, where
       neither does. */
    using Integration = AnalyticHestonEngine::Integration;
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    enum Outcome
    {
        Kept,
        Corrected,
        FallsBack,
        FallsBackToOptimalCV,
        NeitherPrices
    };
    const struct
    {
        Real spot, kappa, theta;
        Period tenor;
        Real sigma, v0, rho, strike, r, q;
        Outcome outcome;
        Real expected;
    } rows[] = {
        {100.0, 0.2, 0.09, Period(9, Months), 2.0, 0.09, -0.9, 140.0, 0.05, 0.0, Kept, Null<Real>()},
        {1000.0, 0.2, 0.09, Period(9, Months), 2.0, 0.09, -0.9, 1400.0, 0.05, 0.0, Kept, Null<Real>()},
        {100.0, 0.0232838, 0.0228719, Period(7437, Days), 0.397751, 0.00176523, -0.052963, 37.5901, 0.0910046,
         0.0154229, Kept, Null<Real>()},
        {100.0, 0.2, 0.09, Period(3, Years), 1.2, 0.09, -0.9, 140.0, 0.05, 0.0, Corrected, Null<Real>()},
        {100.0, 0.2, 0.09, Period(4, Months), 2.0, 0.0025, -0.9, 95.0, 0.05, 0.0, Corrected, Null<Real>()},
        {100.0, 0.105089, 0.0168225, Period(88, Days), 2.09392, 0.000303959, 0.32031, 106.042, 0.0550994, 0.0263431,
         Corrected, Null<Real>()},
        {100.0, 0.2, 0.09, Period(7, Years), 1.2, 0.0225, -0.9, 140.0, 0.05, 0.0, FallsBack, Null<Real>()},
        {100.0, 0.2, 0.09, Period(3, Years), 2.0, 0.09, -0.9, 105.0, 0.05, 0.0, FallsBack, Null<Real>()},
        {100.0, 0.1, 0.04, Period(2, Years), 0.2, 2.56, 0.999999, 100.0, 0.03, 0.01, FallsBack, 73.2094518000193},
        {100.0, 0.0251852, 0.00407507, Period(4598, Days), 0.355989, 0.169527, 0.984954, 20.2199, 0.0685533, 0.031863,
         FallsBackToOptimalCV, Null<Real>()},
        {100.0, 1.36903, 0.00831171, Period(593, Days), 0.152055, 0.00064738, -0.987017, 141.2, 0.0503857, 0.00893627,
         NeitherPrices, Null<Real>()}};
    for (const auto& row : rows)
        BOOST_TEST_CONTEXT("spot " << row.spot << ", kappa " << row.kappa << ", " << row.tenor << ", sigma "
                                   << row.sigma << ", rho " << row.rho << ", strike " << row.strike)
        {
            const Handle<Quote> s0(ext::make_shared<SimpleQuote>(row.spot));
            const Handle<YieldTermStructure> rTS(flatRate(row.r, dc)), qTS(flatRate(row.q, dc));
            const auto model = ext::make_shared<HestonModel>(
                ext::make_shared<HestonProcess>(rTS, qTS, s0, row.v0, row.kappa, row.theta, row.sigma, row.rho));
            const Date maturity = today + row.tenor;
            const auto price = [&](Option::Type type, const ext::shared_ptr<PricingEngine>& engine)
            {
                VanillaOption option(ext::make_shared<PlainVanillaPayoff>(type, row.strike),
                                     ext::make_shared<EuropeanExercise>(maturity));
                option.setPricingEngine(engine);
                return option.NPV();
            };
            const auto fitted = [&](Real scaling)
            {
                return ext::make_shared<ExponentialFittingHestonEngine>(model, AnalyticHestonEngine::AsymptoticChF,
                                                                        scaling);
            };
            const auto analytic = [&](AnalyticHestonEngine::ComplexLogFormula cv)
            { return ext::make_shared<AnalyticHestonEngine>(model, cv, Integration::expSinh(1e-12)); };

            const Real checked = price(Option::Call, fitted(Null<Real>()));
            const Real uncorrected = price(Option::Call, fitted(1.0));
            if (row.outcome != NeitherPrices)
            {
                BOOST_REQUIRE(AnalyticHestonEngine::optimalControlVariate(dc.yearFraction(today, maturity), row.v0,
                                                                          row.kappa, row.theta, row.sigma, row.rho) ==
                              AnalyticHestonEngine::AsymptoticChF);
                BOOST_CHECK_EQUAL(price(Option::Call, ext::make_shared<ExponentialFittingHestonEngine>(model)),
                                  checked);
            }
            switch (row.outcome)
            {
                case Kept:
                    BOOST_CHECK_EQUAL(checked, uncorrected);
                    BOOST_CHECK_SMALL(checked - price(Option::Call, analytic(AnalyticHestonEngine::AngledContour)),
                                      1e-9 * row.spot);
                    break;
                case Corrected:
                {
                    const Real expected = price(Option::Call, analytic(AnalyticHestonEngine::AngledContour));
                    BOOST_CHECK_NE(checked, expected);
                    BOOST_CHECK_SMALL(checked - expected, 1e-11 * row.spot);
                    BOOST_CHECK_GT(std::fabs(uncorrected - checked), 1e-9 * row.spot);
                    break;
                }
                case FallsBack:
                    BOOST_CHECK_EQUAL(checked, price(Option::Call, analytic(AnalyticHestonEngine::AngledContour)));
                    BOOST_CHECK_GT(std::fabs(uncorrected - checked), 1e-8 * row.spot);
                    if (row.expected != Null<Real>())
                        BOOST_CHECK_SMALL(checked - row.expected, 1e-9);
                    break;
                case FallsBackToOptimalCV:
                    BOOST_CHECK_THROW(price(Option::Call, analytic(AnalyticHestonEngine::AngledContour)),
                                      std::exception);
                    BOOST_CHECK_EQUAL(checked, price(Option::Call, analytic(AnalyticHestonEngine::OptimalCV)));
                    BOOST_CHECK_GT(std::fabs(uncorrected - checked), 1e-8 * row.spot);
                    break;
                case NeitherPrices:
                    BOOST_CHECK_THROW(price(Option::Call, analytic(AnalyticHestonEngine::AngledContour)),
                                      std::exception);
                    BOOST_CHECK_THROW(price(Option::Call, analytic(AnalyticHestonEngine::OptimalCV)), std::exception);
                    BOOST_CHECK_EQUAL(checked, uncorrected);
                    break;
            }

            // a put takes the call's branch, so put-call parity holds to rounding
            const DiscountFactor rd = rTS->discount(maturity);
            const Real fwd = row.spot * qTS->discount(maturity) / rd;
            BOOST_CHECK_SMALL(checked - price(Option::Put, fitted(Null<Real>())) - (fwd - row.strike) * rd,
                              1e-12 * row.spot);
        }
}

BOOST_AUTO_TEST_CASE(testIntegrationTakesItsLimitOnce)
{
    BOOST_TEST_MESSAGE("Testing that AnalyticHestonEngine::Integration takes its integration limit once...");

    /* #352: where c_inf is positive and the limit isn't Null<Real>(), Integration::calculate asked maxBound for it to
       see whether there was one, and again for the bound it integrates to, so each price on these rules worked out
       its limit twice, and since #340 that reads the characteristic function. Where the limit is Null<Real>(), the
       rule maps [0, infinity) onto [0, 1] through c_inf instead, and that took one call before as well. e^{-2u}
       integrates to (1 - e^{-2}) / 2 on [0, 1] and to 1 / 2 on [0, infinity). */
    using Integration = AnalyticHestonEngine::Integration;
    const auto f = [](Real u) -> Real { return std::exp(-2.0 * u); };
    const std::vector<std::pair<std::string, Integration>> rules = {
        {"Gauss-Kronrod", Integration::gaussKronrod(1e-12)},
        {"Gauss-Lobatto", Integration::gaussLobatto(1e-12, 1e-12)},
        {"Simpson's rule", Integration::simpson(1e-10)},
        {"the trapezoid rule", Integration::trapezoid(1e-10)},
        {"the discrete Simpson rule", Integration::discreteSimpson()},
        {"the discrete trapezoid rule", Integration::discreteTrapezoid()}};
    for (const auto& [name, integration] : rules)
        BOOST_TEST_CONTEXT(name)
        {
            Size calls = 0;
            const Real bounded = integration.calculate(1.0, f,
                                                       [&calls]() -> Real
                                                       {
                                                           ++calls;
                                                           return 1.0;
                                                       });
            BOOST_CHECK_EQUAL(calls, Size(1));
            BOOST_CHECK_SMALL(bounded - 0.5 * (1.0 - std::exp(-2.0)), 1e-6);

            calls = 0;
            const Real unbounded = integration.calculate(1.0, f,
                                                         [&calls]() -> Real
                                                         {
                                                             ++calls;
                                                             return Null<Real>();
                                                         });
            BOOST_CHECK_EQUAL(calls, Size(1));
            BOOST_CHECK_SMALL(unbounded - 0.5, 1e-6);
        }
}

BOOST_AUTO_TEST_CASE(testPiecewiseTimeDependentChFvsHestonChF)
{
    BOOST_TEST_MESSAGE("Testing piecewise time dependent "
                       "ChF vs Heston ChF...");

    const Date settlementDate(5, July, 2017);
    Settings::instance().evaluationDate() = settlementDate;
    const Date maturityDate(5, July, 2018);

    const DayCounter dayCounter = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(0.01, dayCounter));
    const Handle<YieldTermStructure> qTS(flatRate(0.02, dayCounter));

    const Handle<Quote> s0(ext::shared_ptr<Quote>(new SimpleQuote(100.0)));

    const Real v0 = 0.04;
    const Real rho = -0.5;
    const Real sigma = 1.0;
    const Real kappa = 4.0;
    const Real theta = 0.25;

    const ConstantParameter thetaP(theta, PositiveConstraint());
    const ConstantParameter kappaP(kappa, PositiveConstraint());
    const ConstantParameter sigmaP(sigma, PositiveConstraint());
    const ConstantParameter rhoP(rho, BoundaryConstraint(-1.0, 1.0));

    const ext::shared_ptr<AnalyticHestonEngine> analyticEngine(ext::make_shared<AnalyticHestonEngine>(
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, v0, kappa, theta, sigma, rho))));

    const ext::shared_ptr<AnalyticPTDHestonEngine> ptdHestonEngine(
        ext::make_shared<AnalyticPTDHestonEngine>(ext::make_shared<PiecewiseTimeDependentHestonModel>(
            rTS, qTS, s0, v0, thetaP, kappaP, sigmaP, rhoP,
            TimeGrid(dayCounter.yearFraction(settlementDate, maturityDate), 10))));

    constexpr double tol = 100 * QL_EPSILON;
    for (Real r = 0.1; r < 4; r += 0.25)
    {
        for (Real phi = 0; phi < 360; phi += 60)
        {
            for (Time t = 0.1; t <= 1.0; t += 0.3)
            {
                const std::complex<Real> z = r * std::exp(std::complex<Real>(0, phi));

                const std::complex<Real> a = analyticEngine->chF(z, t);
                const std::complex<Real> b = ptdHestonEngine->chF(z, t);

                if (std::abs(a - b) > tol)
                    BOOST_ERROR("failed to compare characteristic function "
                                << "\n  time dependent model: " << b << "\n  Heston model        : " << a
                                << "\n  Difference          : " << std::abs(a - b));
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testPiecewiseTimeDependentComparison)
{
    BOOST_TEST_MESSAGE("Testing piecewise time dependent "
                       "ChF vs Heston ChF...");

    const Date settlementDate(5, July, 2017);
    Settings::instance().evaluationDate() = settlementDate;

    const DayCounter dc = Actual365Fixed();
    const Date maturityDate(5, July, 2018);
    const Time maturity = dc.yearFraction(settlementDate, maturityDate);

    const Handle<YieldTermStructure> rTS(flatRate(0.05, dc));
    const Handle<YieldTermStructure> qTS(flatRate(0.08, dc));

    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    std::vector<Time> modelTimes = {0.25, 0.75, 10.0};
    const TimeGrid modelGrid(modelTimes.begin(), modelTimes.end());

    const Real v0 = 0.1;
    ConstantParameter theta(0.1, PositiveConstraint());
    ConstantParameter kappa(1.0, PositiveConstraint());
    ConstantParameter rho(-0.75, BoundaryConstraint(-1.0, 1.0));

    std::vector<Time> pTimes(2);
    pTimes[0] = 0.25;
    pTimes[1] = 0.75;
    PiecewiseConstantParameter sigma(pTimes, PositiveConstraint());

    sigma.setParam(0, 0.30);
    sigma.setParam(1, 0.15);
    sigma.setParam(2, 1.25);

    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, s0->value()),
                         ext::make_shared<EuropeanExercise>(maturityDate));

    const ext::shared_ptr<PiecewiseTimeDependentHestonModel> ptdModel(
        ext::make_shared<PiecewiseTimeDependentHestonModel>(rTS, qTS, s0, v0, theta, kappa, sigma, rho, modelGrid));

    const ext::shared_ptr<AnalyticPTDHestonEngine> ptdHestonEngine(ext::make_shared<AnalyticPTDHestonEngine>(ptdModel));

    option.setPricingEngine(ptdHestonEngine);
    const Real calculatedGatheral = option.NPV();

    const ext::shared_ptr<AnalyticPTDHestonEngine> ptdAPEngine(
        ext::make_shared<AnalyticPTDHestonEngine>(ptdModel, AnalyticPTDHestonEngine::AndersenPiterbarg,
                                                  AnalyticPTDHestonEngine::Integration::discreteTrapezoid(128), 1e-12));
    option.setPricingEngine(ptdAPEngine);
    const Real calculatedAndersenPiterbarg = option.NPV();

    if (std::fabs(calculatedGatheral - calculatedAndersenPiterbarg) > 1e-10)
        BOOST_ERROR("failed to reproduce npv for time dependent Heston model "
                    << "\n  Gatheral ChF         : " << calculatedGatheral
                    << "\n  AndersenPiterbarg ChF: " << calculatedAndersenPiterbarg
                    << "\n  Difference          : " << std::fabs(calculatedGatheral - calculatedAndersenPiterbarg));

    const ext::shared_ptr<HestonProcess> firstPartProcess(ext::make_shared<HestonProcess>(
        rTS, qTS, s0, v0, 1.0, 0.1, 0.30, -0.75, HestonProcess::QuadraticExponentialMartingale));

    typedef PseudoRandom::rsg_type rsg_type;
    typedef PseudoRandom::urng_type urng_type;
    typedef MultiPathGenerator<rsg_type>::sample_type sample_type;

    const MultiPathGenerator<rsg_type> firstPathGen(firstPartProcess, TimeGrid(pTimes.front(), 6),
                                                    PseudoRandom::make_sequence_generator(12, 1234));

    const urng_type urng(5678);

    Statistics stat;
    const DiscountFactor df = rTS->discount(maturityDate);

    const Size nSims = 10000;
    for (Size i = 0; i < nSims; ++i)
    {
        Real priceS = 0.0;

        for (Size j = 0; j < 2; ++j)
        {
            const sample_type& path1 = (j & 1) != 0U ? firstPathGen.antithetic() : firstPathGen.next();
            const Real spot1 = path1.value[0].back();
            const Real v1 = path1.value[1].back();

            const MultiPathGenerator<rsg_type> secondPathGen(
                ext::make_shared<HestonProcess>(rTS, qTS, Handle<Quote>(ext::make_shared<SimpleQuote>(spot1)), v1, 1.0,
                                                0.1, 0.15, -0.75, HestonProcess::QuadraticExponentialMartingale),
                TimeGrid(pTimes[1] - pTimes[0], 12), PseudoRandom::make_sequence_generator(24, urng.nextInt32()));

            const sample_type& path2 = secondPathGen.next();
            const Real spot2 = path2.value[0].back();
            const Real v2 = path2.value[1].back();

            const MultiPathGenerator<rsg_type> thirdPathGen(
                ext::make_shared<HestonProcess>(rTS, qTS, Handle<Quote>(ext::make_shared<SimpleQuote>(spot2)), v2, 1.0,
                                                0.1, 1.25, -0.75, HestonProcess::QuadraticExponentialMartingale),
                TimeGrid(maturity - pTimes[1], 6), PseudoRandom::make_sequence_generator(12, urng.nextInt32()));
            const sample_type& path3 = thirdPathGen.next();
            const Real spot3 = path3.value[0].back();

            priceS += 0.5 * (*option.payoff())(spot3);
        }

        stat.add(priceS * df);
    }

    const Real calculatedMC = stat.mean();
    const Real errorEstimate = stat.errorEstimate();

    if (std::fabs(calculatedMC - calculatedGatheral) > 3.0 * errorEstimate)
        BOOST_ERROR("failed to reproduce npv for time dependent Heston model"
                    << "\n  Gatheral ChF     : " << calculatedGatheral << "\n  Monte-Carlo      : " << calculatedMC
                    << "\n  Monte-Carlo error: " << errorEstimate
                    << "\n  Difference       : " << std::fabs(calculatedGatheral - calculatedMC));
}

BOOST_AUTO_TEST_CASE(testPiecewiseTimeDependentChFAsymtotic)
{
    BOOST_TEST_MESSAGE("Testing piecewise time dependent "
                       "ChF vs Heston ChF...");

    const Date settlementDate(5, July, 2017);
    Settings::instance().evaluationDate() = settlementDate;
    const Date maturityDate = settlementDate + Period(13, Months);

    const DayCounter dc = Actual365Fixed();
    const Time maturity = dc.yearFraction(settlementDate, maturityDate);
    const Handle<YieldTermStructure> rTS(flatRate(0.0, dc));

    std::vector<Time> modelTimes = {0.01, 0.5, 2.0};

    const TimeGrid modelGrid(modelTimes.begin(), modelTimes.end());

    const Real v0 = 0.1;
    const std::vector<Time> pTimes(modelTimes.begin(), modelTimes.end() - 1);

    PiecewiseConstantParameter sigma(pTimes, PositiveConstraint());
    PiecewiseConstantParameter theta(pTimes, PositiveConstraint());
    PiecewiseConstantParameter kappa(pTimes, PositiveConstraint());
    PiecewiseConstantParameter rho(pTimes, BoundaryConstraint(-1.0, 1.0));

    const Real sigmas[] = {0.01, 0.2, 0.6};
    const Real thetas[] = {0.16, 0.06, 0.36};
    const Real kappas[] = {1.0, 0.3, 4.0};
    const Real rhos[] = {0.5, -0.75, -0.25};

    for (Size i = 0; i < 3; ++i)
    {
        sigma.setParam(i, sigmas[i]);
        theta.setParam(i, thetas[i]);
        kappa.setParam(i, kappas[i]);
        rho.setParam(i, rhos[i]);
    }

    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const ext::shared_ptr<PiecewiseTimeDependentHestonModel> ptdModel(
        ext::make_shared<PiecewiseTimeDependentHestonModel>(rTS, rTS, s0, v0, theta, kappa, sigma, rho, modelGrid));

    const Real eps = 1e-8;

    const ext::shared_ptr<AnalyticPTDHestonEngine> ptdHestonEngine(
        ext::make_shared<AnalyticPTDHestonEngine>(ptdModel, AnalyticPTDHestonEngine::AndersenPiterbarg,
                                                  AnalyticPTDHestonEngine::Integration::discreteTrapezoid(128), eps));

    const std::complex<Real> D_u_inf = -std::complex<Real>(std::sqrt(1 - rhos[0] * rhos[0]), rhos[0]) / sigmas[0];

    const std::complex<Real> dd =
        std::complex<Real>(kappas[0], (2 * kappas[0] * rhos[0] - sigmas[0]) / (2 * std::sqrt(1 - rhos[0] * rhos[0]))) /
        (sigmas[0] * sigmas[0]);

    std::complex<Real> C_u_inf(0.0, 0.0), cc(0.0, 0.0), clog(0.0, 0.0);

    for (Size i = 0; i < 3; ++i)
    {
        const Real kappa = kappas[i];
        const Real theta = thetas[i];
        const Real sigma = sigmas[i];
        const Real rho = rhos[i];
        const Time tau = std::min(maturity, modelGrid[i + 1]) - modelGrid[i];

        C_u_inf += -kappa * theta * tau / sigma * std::complex<Real>(std::sqrt(1 - rho * rho), rho);

        cc += kappa * std::complex<Real>(2 * kappa, (2 * kappa * rho - sigma) / sqrt(1 - rho * rho)) * tau * theta /
              (2 * sigma * sigma);

        const std::complex<Real> Di =
            (i < 2) ?
                sigma / sigmas[i + 1] * std::complex<Real>(std::sqrt(1 - rhos[i + 1] * rhos[i + 1]), rhos[i + 1]) :
                std::complex<Real>(0.0, 0.0);

        clog += 2 * kappa * theta / (sigma * sigma) *
                std::log(1.0 - (Di - std::complex<Real>(std::sqrt(1 - rho * rho), rho)) /
                                   (Di + std::complex<Real>(std::sqrt(1 - rho * rho), -rho)));
    }

    const Real epsilon = eps * M_PI / s0->value();

    const Real uM = AnalyticHestonEngine::Integration::andersenPiterbargIntegrationLimit(
        -(C_u_inf + D_u_inf * v0).real(), epsilon, v0, maturity);

    const Real expectedUM = 18.6918883427;
    if (std::fabs(uM - expectedUM) > 1e-5)
    {
        BOOST_ERROR("failed to reproduce Andersen-Piterbarg "
                    "Integration bounds for piecewise constant "
                    "time dependent Heston Model"
                    << "\n  calculated : " << uM << "\n  expected   : " << expectedUM
                    << "\n  diff       : " << std::fabs(uM - expectedUM) << "\n  tolerance  : " << 1e-5);
    }

    const Real u = 1e8;
    const std::complex<Real> expectedlnChF = ptdHestonEngine->lnChF(u, maturity);
    const std::complex<Real> calculatedAsympotic = (D_u_inf * u + dd) * v0 + C_u_inf * u + cc + clog;

    if (std::abs(expectedlnChF - calculatedAsympotic) > 0.01)
    {
        BOOST_ERROR("failed to reproduce asymptotic of characteristic function"
                    << "\n  ln(ChF)   : " << expectedlnChF << "\n  asymptotic: " << calculatedAsympotic
                    << "\n  diff      : " << std::abs(expectedlnChF - calculatedAsympotic)
                    << "\n  tolerance : " << 0.01);
    }

    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, s0->value()),
                         ext::make_shared<EuropeanExercise>(maturityDate));
    option.setPricingEngine(ptdHestonEngine);

    const Real expectedNPV = 17.43851162589377;
    const Real calculatedNPV = option.NPV();
    const Real diffNPV = std::fabs(expectedNPV - calculatedNPV);
    if (diffNPV > 1e-9)
    {
        BOOST_ERROR("failed to reproduce high precision prices for "
                    "piecewise constant time dependent Heston model"
                    << "\n  expeceted : " << expectedNPV << "\n  calclated : " << calculatedNPV
                    << "\n  diff      : " << diffNPV << "\n  tolerance : " << 1e-9);
    }
}

BOOST_AUTO_TEST_CASE(testPiecewiseTimeDependentAndersenPiterbargLimit)
{
    BOOST_TEST_MESSAGE("Testing AnalyticPTDHestonEngine's Andersen-Piterbarg integration limit...");

    /* #344: the limit was the closed form's root, with its Gaussian part at v0 and c_inf's v0 term at the first
       interval's sigma and rho. On piecewise parameters that can misstate where the characteristic function has
       decayed, and on constant ones v0 well above theta does, as it did in AnalyticHestonEngine before #339. By
       Gauss-Kronrod at 1e-8, against exp-sinh, which takes no limit, the three models below were 0.0385, 7.5e-6 and
       0.067 off at andersenPiterbargEpsilon 1e-8, and 0.084, 4.3e-5 and 0.088 at 1e-6. The limit now takes its
       Gaussian part at the control variate's variance and is then read off the characteristic function, as
       AnalyticHestonEngine's is (#340). The first model needs the read: with the root at that variance alone it was
       4.7e-4 and 2.0e-3 off. The second needs the root there: read on from the root at v0 it was 1.6e-6 and 1.6e-5
       off, where the characteristic function had decayed and the control variate's Gaussian, at a variance below v0,
       hadn't. */
    using Integration = AnalyticHestonEngine::Integration;
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    const auto test = [&](const std::string& what, const ext::shared_ptr<PiecewiseTimeDependentHestonModel>& model,
                          const Date& maturity, Real strike)
    {
        VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike),
                             ext::make_shared<EuropeanExercise>(maturity));
        option.setPricingEngine(ext::make_shared<AnalyticPTDHestonEngine>(
            model, AnalyticPTDHestonEngine::AndersenPiterbarg, Integration::expSinh(1e-12)));
        const Real expected = option.NPV();
        for (const Real epsilon : {1e-8, 1e-6})
        {
            option.setPricingEngine(ext::make_shared<AnalyticPTDHestonEngine>(
                model, AnalyticPTDHestonEngine::AndersenPiterbarg, Integration::gaussKronrod(1e-8), epsilon));
            BOOST_TEST_CONTEXT(what << ", andersenPiterbargEpsilon " << epsilon)
            {
                try
                {
                    BOOST_CHECK_SMALL(option.NPV() - expected, std::max(1e-7, epsilon));
                }
                catch (const Error& e)
                {
                    BOOST_ERROR("threw " << e.what());
                }
            }
        }
    };

    // sigma, theta, kappa and rho on [0, t1), [t1, t2) and from t2, with the grid {t1, t2, 3}
    struct Piecewise
    {
        Time t1, t2;
        Real sigma[3], theta[3], kappa[3], rho[3], v0;
        Integer days;
        Real strike;
    };
    const Piecewise needsTheRead = {
        0.01, 1.0, {0.1, 0.3, 0.6}, {0.04, 0.01, 0.04}, {0.3, 4.0, 0.3}, {-0.5, -0.5, 0.0}, 0.4, 730, 125.0};
    const Piecewise needsTheRootAtTheControlVariatesVariance = {
        0.01, 1.0, {0.1, 0.01, 0.1}, {0.01, 0.09, 0.16}, {4.0, 0.3, 4.0}, {-0.5, -0.9, -0.9}, 0.4, 396, 125.0};
    for (const auto& [c, what] : {std::make_pair(needsTheRead, "the read"),
                                  std::make_pair(needsTheRootAtTheControlVariatesVariance, "the root")})
    {
        const std::vector<Time> pTimes = {c.t1, c.t2}, gridTimes = {c.t1, c.t2, 3.0};
        PiecewiseConstantParameter sigma(pTimes, PositiveConstraint()), theta(pTimes, PositiveConstraint()),
            kappa(pTimes, PositiveConstraint()), rho(pTimes, BoundaryConstraint(-1.0, 1.0));
        for (Size i = 0; i < 3; ++i)
        {
            sigma.setParam(i, c.sigma[i]);
            theta.setParam(i, c.theta[i]);
            kappa.setParam(i, c.kappa[i]);
            rho.setParam(i, c.rho[i]);
        }
        test(std::string("piecewise, needing ") + what,
             ext::make_shared<PiecewiseTimeDependentHestonModel>(rTS, qTS, s0, c.v0, theta, kappa, sigma, rho,
                                                                 TimeGrid(gridTimes.begin(), gridTimes.end())),
             today + Period(c.days, Days), c.strike);
    }

    // constant parameters, v0 well above theta: testAndersenPiterbargLimitAtAverageVariance's first case (#339)
    const Date maturity = today + Period(10, Years);
    test("constant",
         ext::make_shared<PiecewiseTimeDependentHestonModel>(
             rTS, qTS, s0, 2.56, ConstantParameter(0.04, PositiveConstraint()),
             ConstantParameter(10.0, PositiveConstraint()), ConstantParameter(0.5, PositiveConstraint()),
             ConstantParameter(0.5, BoundaryConstraint(-1.0, 1.0)), TimeGrid(dc.yearFraction(today, maturity), 10)),
         maturity, 80.0);
}

BOOST_AUTO_TEST_CASE(testSmallSigmaExpansion)
{
    BOOST_TEST_MESSAGE("Testing small sigma expansion of "
                       "the characteristic function...");

    const Date settlementDate(20, March, 2020);
    Settings::instance().evaluationDate() = settlementDate;
    const Date maturityDate = settlementDate + Period(2, Years);

    const DayCounter dc = Actual365Fixed();
    const Time t = dc.yearFraction(settlementDate, maturityDate);
    const Handle<YieldTermStructure> rTS(flatRate(0.0, dc));

    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(100));

    const Real theta = 0.1 * 0.1;
    const Real v0 = theta + 0.02;
    const Real kappa = 1.25;
    const Real sigma = 1e-9;
    const Real rho = -0.9;

    const ext::shared_ptr<HestonModel> hestonModel =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, rTS, spot, v0, kappa, theta, sigma, rho));

    const ext::shared_ptr<AnalyticHestonEngine> engine = ext::make_shared<AnalyticHestonEngine>(hestonModel);

    const std::complex<Real> expectedChF(0.990463578538352651, 2.60693475987521132e-12);

    const std::complex<Real> calculatedChF = engine->chF(std::complex<Real>(0.55, -0.5), t);

    const Real diffChF = std::abs(expectedChF - calculatedChF);
    const Real tolChF = 1e-12;
    if (diffChF > tolChF)
    {
        BOOST_ERROR("failed to reproduce normalized characteristic function "
                    "value for small sigma"
                    << "\n  expeceted : " << expectedChF << "\n  calclated : " << calculatedChF
                    << "\n  diff      : " << diffChF << "\n  tolerance : " << tolChF);
    }

    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 120.0),
                         ext::make_shared<EuropeanExercise>(maturityDate));

    option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
        hestonModel, AnalyticHestonEngine::AndersenPiterbarg, AnalyticHestonEngine::Integration::gaussLaguerre(192)));

    const Real calculatedNPV = option.NPV();

    const Real stdDev = std::sqrt(((1 - std::exp(-kappa * t)) * (v0 - theta) / (kappa * t) + theta) * t);

    const Real expectedNPV = blackFormula(Option::Call, 120.0, 100.0, stdDev);

    const Real diffNPV = std::fabs(calculatedNPV - expectedNPV);
    const Real tolNPV = 50 * sigma;

    if (diffNPV > tolNPV)
    {
        BOOST_ERROR("failed to reproduce Black Scholes prices "
                    "for Heston model with very small sigma"
                    << "\n  expeceted : " << expectedNPV << "\n  calclated : " << calculatedNPV
                    << "\n  diff      : " << diffNPV << "\n  tolerance : " << tolNPV);
    }
}

BOOST_AUTO_TEST_CASE(testSmallSigmaExpansion4ExpFitting)
{
    BOOST_TEST_MESSAGE("Testing small sigma expansion for the "
                       "exponential fitting Heston engine...");

    const Date todaysDate(13, March, 2020);
    Settings::instance().evaluationDate() = todaysDate;

    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(0.05, dc));
    const Handle<YieldTermStructure> qTS(flatRate(0.075, dc));

    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));

    // special case: reduce sigma
    const Date maturityDate = Date(14, March, 2021);
    const Time maturity = dc.yearFraction(todaysDate, maturityDate);
    const Real fwd = spot->value() * qTS->discount(maturity) / rTS->discount(maturity);

    const Real v0 = 0.04;
    const Real rho = -0.5;
    const Real kappa = 4.0;
    const Real theta = 0.04;

    const Real moneyness = 0.1;
    const Real strike = std::exp(-moneyness * std::sqrt(theta * maturity)) * fwd;

    const Real expected = blackFormula(Option::Call, strike, fwd, std::sqrt(v0 * maturity), rTS->discount(maturity));

    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike),
                         ext::make_shared<EuropeanExercise>(maturityDate));

    for (Real sigma = 1e-4; sigma > 1e-12; sigma *= 0.1)
    {
        option.setPricingEngine(ext::make_shared<ExponentialFittingHestonEngine>(ext::make_shared<HestonModel>(
            ext::make_shared<HestonProcess>(rTS, qTS, spot, v0, kappa, theta, sigma, rho))));
        const Real calculated = option.NPV();

        const Real diff = std::fabs(expected - calculated);

        if (diff > 0.01 * sigma)
        {
            BOOST_ERROR("failed to reproduce Black Scholes prices "
                        "for Heston model with very small sigma"
                        << "\n  expeceted : " << expected << "\n  calclated : " << calculated << "\n  sigma     : "
                        << sigma << "\n  diff      : " << diff << "\n  tolerance : " << 10 * sigma);
        }
    }


    // generic cases
    const Real kappas[] = {0.5, 1.0, 4.0};
    const Real thetas[] = {0.04, 0.09};
    const Real v0s[] = {0.025, 0.20};
    const Integer maturities[] = {1, 31, 182, 1850};

    for (int maturitie : maturities)
    {
        const Date maturityDate = todaysDate + Period(maturitie, Days);
        const DiscountFactor df = rTS->discount(maturityDate);
        const Real fwd = spot->value() * qTS->discount(maturityDate) / df;

        const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturityDate);

        const Time t = dc.yearFraction(todaysDate, maturityDate);

        Option::Type optionType = Option::Call;

        for (Real kappa : kappas)
        {
            for (Real theta : thetas)
            {
                for (Real v0 : v0s)
                {
                    const ext::shared_ptr<PricingEngine> engine =
                        ext::make_shared<ExponentialFittingHestonEngine>(ext::make_shared<HestonModel>(
                            ext::make_shared<HestonProcess>(rTS, qTS, spot, v0, kappa, theta, 1e-13, -0.8)));

                    const Real stdDev =
                        std::sqrt(((1 - std::exp(-kappa * t)) * (v0 - theta) / (kappa * t) + theta) * t);

                    for (Real strike = spot->value() * exp(-10 * stdDev); strike < spot->value() * exp(10 * stdDev);
                         strike *= 1.2)
                    {

                        VanillaOption option(ext::make_shared<PlainVanillaPayoff>(optionType, strike), exercise);

                        option.setPricingEngine(engine);
                        const Real calculated = option.NPV();

                        const Real expected = blackFormula(optionType, strike, fwd, stdDev, df);

                        const Real diff = std::fabs(expected - calculated);
                        if (diff > 1e-10)
                        {
                            BOOST_ERROR("failed to reproduce Black Scholes prices "
                                        "for Heston model with very small sigma"
                                        << "\n  expceted  : " << expected << "\n  calculated: " << calculated
                                        << "\n  diff      : " << diff << "\n  tolerance : " << 1e-10);
                        }

                        optionType = (optionType == Option::Call) ? Option::Put : Option::Call;
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testExponentialFitting4StrikesAndMaturities)
{
    BOOST_TEST_MESSAGE("Testing exponential fitting Heston engine "
                       "with high precision results for large moneyness...");

    const Date todaysDate = Date(13, May, 2020);
    Settings::instance().evaluationDate() = todaysDate;

    const DayCounter dc = Actual365Fixed();

    const Handle<YieldTermStructure> rTS(flatRate(0.0507, dc));
    const Handle<YieldTermStructure> qTS(flatRate(0.0469, dc));

    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(1.0));

    const Real moneyness[] = {-20, -10, -5, 2.5, 1, 0, 1, 2.5, 5, 10, 20};
    const Period maturities[] = {Period(1, Days), Period(1, Months), Period(1, Years), Period(10, Years)};

    const Real v0 = 0.04;
    const Real rho = -0.6;
    const Real sigma = 0.75;
    const Real kappa = 2.5;
    const Real theta = 0.06;

    // Reference prices are calculated using a boost multi-precision
    // implementation of the AnalyticHestonEngine,
    // https://github.com/klausspanderen/HestonExponentialFitting

    const Real referenceValues[] = {
        1.1631865252540813e-58,  1.06426822273258466e-49, 6.92896489110422086e-16, 8.19515526286263236e-06,
        0.000625608178476390504, 0.00417261379371945684,  0.000625608178476390504, 8.19515526286263236e-06,
        1.92308901296741414e-10, 1.57327901822368115e-23, 5.7830515043285098e-58,  3.56081886910098813e-48,
        2.9489071194212509e-23,  1.54181757781090727e-11, 0.000367960011879847279, 0.00493886106106039818,
        0.0227152343265593776,   0.00493886106106039818,  0.000367960011879847279, 3.06653474407784574e-06,
        8.86665241279348934e-11, 1.51206812371708868e-20, 4.18506719865401643e-29, 2.46637786897559908e-15,
        1.75338784910563671e-08, 0.00284789176080218294,  0.0199133097064688458,   0.0776848755698912041,
        0.0199133097064688458,   0.00284789176080218294,  0.00012462190796343504,  2.59755319566692257e-07,
        1.13853114743124721e-12, 4.27612073892114211e-39, 1.08387452075906664e-25, 4.15179522944463802e-11,
        0.00134157732880653131,  0.029018582813884912,    0.176405213088554197,    0.029018582813884912,
        0.00134157732880653131,  5.43674074281991917e-06, 6.51443921040230507e-11, 9.25756999394709285e-21};

    const ext::shared_ptr<HestonModel> model =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, v0, kappa, theta, sigma, rho));

    const ext::shared_ptr<PricingEngine> engine = ext::make_shared<ExponentialFittingHestonEngine>(model);

    Size idx = 0;
    for (auto maturitie : maturities)
    {
        const Date maturityDate = todaysDate + maturitie;
        const Time t = dc.yearFraction(todaysDate, maturityDate);

        const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturityDate);

        const DiscountFactor df = rTS->discount(t);
        const Real fwd = s0->value() * qTS->discount(t) / df;

        for (Size j = 0; j < std::size(moneyness); ++j, ++idx)
        {
            const Real strike = std::exp(-moneyness[j] * std::sqrt(theta * t)) * fwd;

            for (Size k = 0; k < 2; ++k)
            {
                const ext::shared_ptr<PlainVanillaPayoff> payoff =
                    ext::make_shared<PlainVanillaPayoff>((k) != 0U ? Option::Put : Option::Call, strike);

                VanillaOption option(payoff, exercise);
                option.setPricingEngine(engine);

                const Real calculated = option.NPV();

                Real expected;
                if (payoff->optionType() == Option::Call)
                    if (fwd < strike)
                        expected = referenceValues[idx];
                    else
                        expected = (fwd - strike) * df + referenceValues[idx];
                else if (fwd > strike)
                    expected = referenceValues[idx];
                else
                    expected = referenceValues[idx] - (fwd - strike) * df;

                const Real diff = std::fabs(calculated - expected);
                const Real tol = 1e-8;
                if (diff > tol)
                {
                    BOOST_ERROR("failed to reproduce cached extreme "
                                "Heston model prices with exponential fitted "
                                "Gauss-Laguerre quadrature rule"
                                << "\n  forward   : " << fwd << "\n  strike    : " << strike
                                << "\n  expected  : " << expected << "\n  calculated: " << calculated
                                << "\n  diff      : " << diff << "\n  tolerance : " << tol);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testHestonEngineIntegration)
{
    BOOST_TEST_MESSAGE("Testing Heston engine integration signature...");

    auto square = [](Real x) -> Real { return x * x; };

    const AnalyticHestonEngine::Integration integration = AnalyticHestonEngine::Integration::gaussLobatto(1e-12, 1e-12);

    const Real c1 = integration.calculate(1.0, square, Real(1.0));

    HestonIntegrationMaxBoundTestFct testFct(1.0);
    const Real c2 = integration.calculate(1.0, square, testFct);

    if (testFct.getCallCounter() == 0 || std::fabs(c1 - 1 / 3.) > 1e-10 || std::fabs(c2 - 1 / 3.) > 1e-10)
    {
        BOOST_ERROR("failed to test Heston engine integration signature");
    }
}

BOOST_AUTO_TEST_CASE(testOptimalControlVariateChoice)
{
    BOOST_TEST_MESSAGE("Testing optimal control variate choice for the Heston model...");

    Real v0 = 0.0225;
    Real rho = 0.5;
    Real sigma = 2.0;
    Real kappa = 0.1;
    Real theta = 0.01;
    Time t = 2.0;

    AnalyticHestonEngine::ComplexLogFormula calculated =
        AnalyticHestonEngine::optimalControlVariate(t, v0, kappa, theta, sigma, rho);

    if (calculated != AnalyticHestonEngine::AsymptoticChF)
    {
        BOOST_ERROR("failed to reproduce optimal control variate choice");
    }

    calculated = AnalyticHestonEngine::optimalControlVariate(t, v0, kappa, theta, 0.05, rho);
    if (calculated != AnalyticHestonEngine::AngledContour)
    {
        BOOST_ERROR("failed to reproduce optimal control variate choice");
    }

    calculated = AnalyticHestonEngine::optimalControlVariate(t, 0.5, kappa, theta, sigma, rho);
    if (calculated != AnalyticHestonEngine::AngledContour)
    {
        BOOST_ERROR("failed to reproduce optimal control variate choice");
    }
}

BOOST_AUTO_TEST_CASE(testAsymptoticControlVariate)
{
    BOOST_TEST_MESSAGE("Testing Heston asymptotic control variate...");

    const Date todaysDate = Date(4, August, 2020);
    Settings::instance().evaluationDate() = todaysDate;

    const DayCounter dc = Actual365Fixed();

    const Handle<YieldTermStructure> rTS(flatRate(0.0, dc));

    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(1.0));

    const Real v0 = 0.0225;
    const Real rho = 0.5;
    const Real sigma = 2.0;
    const Real kappa = 0.1;
    const Real theta = 0.01;

    const ext::shared_ptr<HestonModel> model =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, rTS, s0, v0, kappa, theta, sigma, rho));

    const Date maturityDate = todaysDate + Period(2, Years);
    const Time t = dc.yearFraction(todaysDate, maturityDate);
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturityDate);

    const Real moneynesses[] = {-15, -10, -5, 0, 5, 10, 15};

    const Real expected[] = {0.0074676425640918,    0.008680823863233695,  0.010479611906112223, 0.023590088942038945,
                             0.0019575784806211706, 0.0005490310253748906, 0.0001657118753134695};

    const ext::shared_ptr<PricingEngine> engines[] = {
        ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::OptimalCV,
                                               AnalyticHestonEngine::Integration::gaussLobatto(1e-10, 1e-10, 100000)),
        ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::OptimalCV,
                                               AnalyticHestonEngine::Integration::gaussLaguerre(96)),
        ext::make_shared<ExponentialFittingHestonEngine>(model)};

    for (Size j = 0; j < std::size(engines); ++j)
    {
        for (Size i = 0; i < std::size(moneynesses); ++i)
        {
            const Real moneyness = moneynesses[i];

            const Real strike = std::exp(-moneyness * std::sqrt(theta * t));

            const ext::shared_ptr<PlainVanillaPayoff> payoff =
                ext::make_shared<PlainVanillaPayoff>(strike > 1.0 ? Option::Call : Option::Put, strike);

            const ext::shared_ptr<PricingEngine> engine = engines[j];

            VanillaOption option(payoff, exercise);
            option.setPricingEngine(engine);

            const Real calculated = option.NPV();

            const ext::shared_ptr<AnalyticHestonEngine> analyticHestonEngine =
                ext::dynamic_pointer_cast<AnalyticHestonEngine>(engine);

            if ((analyticHestonEngine != nullptr) && analyticHestonEngine->numberOfEvaluations() > 5000)
            {
                BOOST_ERROR("too many function valuation needed "
                            << "\n  moneyness      : " << moneyness << "\n  evaluations    : "
                            << analyticHestonEngine->numberOfEvaluations() << "\n  max evaluations: " << 5000);
            }

            const Real diff = std::fabs(calculated - expected[i]);
            if (diff > 5e-8)
            {
                BOOST_ERROR("failed to reproduce extreme Heston model values for"
                            << "\n  moneyness : " << moneyness << "\n  #engine   : " << j
                            << "\n  calculated: " << calculated << "\n  expected  : " << expected[i]
                            << "\n  difference: " << diff << "\n  tolerance : " << 1e-8);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testLocalVolFromHestonModel)
{
    BOOST_TEST_MESSAGE("Testing Local Volatility pricing from Heston Model...");

    const auto todaysDate = Date(28, June, 2021);
    Settings::instance().evaluationDate() = todaysDate;

    const auto dc = Actual365Fixed();

    const Handle<YieldTermStructure> rTS(
        ext::make_shared<ZeroCurve>(std::vector<Date>{todaysDate, todaysDate + Period(90, Days),
                                                      todaysDate + Period(180, Days), todaysDate + Period(1, Years)},
                                    std::vector<Rate>{0.075, 0.05, 0.075, 0.1}, dc));

    const Handle<YieldTermStructure> qTS(ext::make_shared<ZeroCurve>(
        std::vector<Date>{todaysDate, todaysDate + Period(90, Days), todaysDate + Period(1, Years)},
        std::vector<Rate>{0.06, 0.04, 0.12}, dc));

    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    const Real v0 = 0.1;
    const Real rho = -0.75;
    const Real sigma = 0.8;
    const Real kappa = 1.0;
    const Real theta = 0.16;

    const auto hestonModel =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, v0, kappa, theta, sigma, rho));

    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 120.0),
                         ext::make_shared<EuropeanExercise>(todaysDate + Period(1, Years)));

    option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
        hestonModel, AnalyticHestonEngine::OptimalCV, AnalyticHestonEngine::Integration::gaussLaguerre(192)));

    const Real expected = option.NPV();

    option.setPricingEngine(ext::make_shared<FdBlackScholesVanillaEngine>(
        ext::make_shared<BlackScholesMertonProcess>(
            s0, qTS, rTS,
            Handle<BlackVolTermStructure>(ext::make_shared<HestonBlackVolSurface>(
                Handle<HestonModel>(hestonModel), AnalyticHestonEngine::OptimalCV,
                AnalyticHestonEngine::Integration::gaussLaguerre(24)))),
        25, 125, 1, FdmSchemeDesc::Douglas(), true, 0.4));

    const Real calculated = option.NPV();

    const Real tol = 0.002;
    const Real diff = std::fabs(calculated - expected);
    if (diff > tol)
    {
        BOOST_ERROR("failed to reproduce Heston model values with "
                    "local volatility pricing"
                    << "\n  calculated: " << calculated << "\n  expected  : " << expected << "\n  difference: " << diff
                    << "\n  tolerance : " << tol);
    }
}

BOOST_AUTO_TEST_CASE(testOptimalAlphaKmin)
{
    BOOST_TEST_MESSAGE("Testing optimal Alpha k_min for characteristic function...");

    SavedSettings backup;

    const Date todaysDate(1, January, 2023);
    Settings::instance().evaluationDate() = todaysDate;

    // Example taken from figure 3 in Andersen and M. Lake, 2018
    // Robust High-Precision Option Pricing by Fourier Transforms:
    const DayCounter dc = Actual365Fixed();
    const auto model = ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(
        Handle<YieldTermStructure>(flatRate(0.0, dc)), Handle<YieldTermStructure>(flatRate(0.0, dc)),
        Handle<Quote>(ext::make_shared<SimpleQuote>(150)), 0.01, 0.1, 0.01, 2.0, 0.8));

    const auto engine = ext::make_shared<AnalyticHestonEngine>(
        model, AnalyticHestonEngine::Gatheral,
        AnalyticHestonEngine::Integration::gaussLobatto(Null<Real>(), 1e-12, 100000));

    const Real strike = 100;

    const Real alphaStar = AnalyticHestonEngine::OptimalAlpha(1.0, engine.get()).alphaSmallerMinusOne(strike).first;

    QL_CHECK_SMALL(alphaStar + 3.71, 0.0051);

    const Date maturityDate = todaysDate + Period(15, Months);

    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike),
                         ext::make_shared<EuropeanExercise>(maturityDate));
    option.setPricingEngine(engine);
    const Real expected = option.NPV();

    option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
        model, AnalyticHestonEngine::AngledContour,
        AnalyticHestonEngine::Integration::gaussLobatto(Null<Real>(), 1e-12, 5000)));

    if (std::abs(option.NPV() - expected) / expected > 1e-10)
        BOOST_ERROR("failed to reproduce reference values with Angled-Contour");

    option.setPricingEngine(ext::make_shared<ExponentialFittingHestonEngine>(
        model, ExponentialFittingHestonEngine::ControlVariate::OptimalCV));

    if (std::abs(option.NPV() - expected) / expected > 1e-8)
        BOOST_ERROR("failed to reproduce reference values with Angled-Contour"
                    "and exponential fitting");
}

BOOST_AUTO_TEST_CASE(testOptimalAlphaKmax)
{
    BOOST_TEST_MESSAGE("Testing optimal Alpha k_min for characteristic function...");

    SavedSettings backup;

    const Date todaysDate(1, January, 2022);
    Settings::instance().evaluationDate() = todaysDate;

    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> yTS = Handle<YieldTermStructure>(flatRate(0.0, dc));
    const Handle<Quote> spot = Handle<Quote>(ext::make_shared<SimpleQuote>(75));

    const Time T = 2;
    const Real strike = 100;

    // case 1: kappa - sigma*rho > 0
    auto model =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(yTS, yTS, spot, .1, 1.2, 0.2, 0.2, -0.8));
    auto engine = ext::make_shared<AnalyticHestonEngine>(model);
    Real alphaStar = AnalyticHestonEngine::OptimalAlpha(T, engine.get()).alphaGreaterZero(strike).first;
    QL_CHECK_SMALL(alphaStar - 3.22615, 1e-4);

    // case 2: kappa - sigma*rho < 0, T < t_cut
    model = ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(yTS, yTS, spot, 0.1, 1.2, 0.2, 1.5, 0.9));
    engine = ext::make_shared<AnalyticHestonEngine>(model);
    alphaStar = AnalyticHestonEngine::OptimalAlpha(T, engine.get()).alphaGreaterZero(strike).first;
    QL_CHECK_SMALL(alphaStar - 0.31137, 1e-4);

    // case 3: kappa - sigma*rho < 0, T >= t_cut
    model = ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(yTS, yTS, spot, 0.1, 1.2, 0.2, 2.25, 0.9));
    engine = ext::make_shared<AnalyticHestonEngine>(model);
    alphaStar = AnalyticHestonEngine::OptimalAlpha(T, engine.get()).alphaGreaterZero(strike).first;
    QL_CHECK_SMALL(alphaStar - 0.11940, 1e-4);

    // case 4: kappa - sigma*rho == 0
    model = ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(yTS, yTS, spot, 0.1, 1.0, 0.2, 2.0, 0.5));
    engine = ext::make_shared<AnalyticHestonEngine>(model);
    alphaStar = AnalyticHestonEngine::OptimalAlpha(T, engine.get()).alphaGreaterZero(strike).first;
    QL_CHECK_SMALL(alphaStar - 0.28006, 1e-4);
}
BOOST_AUTO_TEST_CASE(testNonCentralChiSquareVarianceOverShortSteps)
{
    BOOST_TEST_MESSAGE("Testing Heston's non-central chi-square variance over short steps...");

    const Date today(15, May, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    // The scale of the distribution times its quantile, from the extended-precision series.
    struct Case
    {
        Real sigma;
        Time dt;
        Real dw, expected;
    };
    const Case cases[] = {
        {0.5, 1.0 / 3650, -1.0, 0.03834530539131428}, {0.5, 1.0 / 3650, 0.0, 0.03998288018144979},
        {0.5, 1.0 / 3650, 1.0, 0.041654694608660565}, {0.3, 1.0 / 3650, -1.0, 0.03900711522144514},
        {0.3, 1.0 / 3650, 0.0, 0.039993837146795816}, {0.3, 1.0 / 3650, 1.0, 0.040992884778603675},
        {0.1, 1.0 / 365, -1.0, 0.038955344256327344}, {0.1, 1.0 / 365, 0.0, 0.0399931692270607},
        {0.1, 1.0 / 365, 1.0, 0.041044655744592144},  {0.03, 1.0 / 52, -1.0, 0.0391798296111755},
        {0.03, 1.0 / 52, 0.0, 0.039995755318154226},  {0.03, 1.0 / 52, 1.0, 0.04082017039141387},
    };

    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT("sigma: " << c.sigma << ", dt: " << c.dt << ", dw: " << c.dw)
        {
            const HestonProcess process(rTS, qTS, s0, 0.04, 1.5, 0.04, c.sigma, -0.5,
                                        HestonProcess::NonCentralChiSquareVariance);
            Array x0(2), dw(2);
            x0[0] = 100.0;
            x0[1] = 0.04;
            dw[0] = 0.1;
            dw[1] = c.dw;
            BOOST_CHECK_SMALL(process.evolve(0.0, x0, c.dt, dw)[1] - c.expected, 1e-10);
        }
    }
}

BOOST_AUTO_TEST_CASE(testUnitCorrelationWithGaussLobatto)
{
    BOOST_TEST_MESSAGE("Testing the analytic Heston engine's Gauss-Lobatto integration at rho = -1 and 1...");

    // #239: at rho = -1 or 1 the decay rate c_inf is 0, and Gauss-Lobatto's integration limit, taken from it, threw
    // "unable to bracket root". HestonModel's rho constraint is closed, so a calibration can return either.
    const Date today(15, May, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.005, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.03, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    const auto model = [&](Real v0, Real kappa, Real theta, Real sigma, Real rho)
    {
        return ext::make_shared<HestonModel>(
            ext::make_shared<HestonProcess>(rTS, qTS, s0, v0, kappa, theta, sigma, rho));
    };
    const auto forward = [&](Time t) { return s0->value() * qTS->discount(t) / rTS->discount(t); };
    // At rho = 1, log S_t = log F + (v_t - w) / sigma + (kappa / sigma - 1/2) int_0^t v ds with w = v0 + kappa theta t,
    // so where kappa >= sigma / 2, S_t >= F e^{-w / sigma}: a call struck at or below that edge never pays less than
    // zero, and is worth D (F - K).
    const auto edgeCall = [&](Time t, Real strike) { return rTS->discount(t) * (forward(t) - strike); };

    const auto check = [&](const std::string& name, const ext::shared_ptr<AnalyticHestonEngine>& engine, Time t,
                           Real strike, Real expected, Real tolerance)
    {
        BOOST_TEST_CONTEXT(name)
        {
            try
            {
                const Real calculated =
                    engine->priceVanillaPayoff(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike), t);
                if (std::fabs(calculated - expected) > tolerance)
                    BOOST_ERROR("failed to price a call at rho = -1 or 1" << "\n    calculated: " << calculated
                                                                          << "\n    expected:   " << expected
                                                                          << "\n    tolerance:  " << tolerance);
            }
            catch (const std::exception& e)
            {
                BOOST_ERROR("failed to price a call at rho = -1 or 1: " << e.what());
            }
        }
    };
    using Integration = AnalyticHestonEngine::Integration;

    // #239's item 1, through the (model, relTolerance, maxEvaluations) constructor, OptimalCV with Gauss-Lobatto.
    // Expected: exp-sinh with OptimalCV at 1e-13, which priced rho = -1 and 1 before #239 and after.
    {
        const Time t = 0.5;
        const Real strike = 0.8 * forward(t);
        const Real expected[] = {20.277039580528548, 19.753416071649774};
        const Real rhos[] = {-1.0, 1.0};
        const char* names[] = {"item 1 at rho -1", "item 1 at rho 1"};
        for (Size i = 0; i < 2; ++i)
            check(names[i], ext::make_shared<AnalyticHestonEngine>(model(0.04, 2.0, 0.04, 0.2, rhos[i]), 1e-8, 1000), t,
                  strike, expected[i], 10 * 1e-8 * expected[i]);
    }

    // A day, a standard deviation in the money, at rho = -1: [0, 1] doesn't converge within the 1,000 evaluations,
    // and the integration takes [0, U] whole, in 350 of them. Expected: exp-sinh with AngledContour at 1e-13.
    {
        const Time t = 1.0 / 365;
        const Real v0 = 0.01, kappa = 2.0, theta = 0.04;
        const Real vAvg = theta - (v0 - theta) * std::expm1(-kappa * t) / (kappa * t);
        const Real strike = forward(t) * std::exp(-std::sqrt(vAvg * t));
        const Real expected = 0.56862933150413819;
        check("a day at rho -1",
              ext::make_shared<AnalyticHestonEngine>(model(v0, kappa, theta, 0.05, -1.0), 1e-8, 1000), t, strike,
              expected, 10 * 1e-8 * expected);
    }

    // kappa just above sigma / 2 at rho = 1, where the integrand decays as slowly as e^{-a sqrt(u)} with a small a.
    // Gauss-Lobatto over [0, U] whole stopped 1.2e-7 off, so the integration takes [0, 1] and the rest apart; and on
    // the tilted line the characteristic function and its control variate are taken as one exponential, without which
    // the rule ran out of machine numbers. The strike is below the edge. Integration::gaussLobatto splits the range
    // twice before accepting a panel (#341), and at that depth [0, U] whole priced it within the tolerance too, so it
    // is priced again at a minimum depth of 0, the rule before, where the split shows.
    {
        const Real v0 = 0.09, theta = 0.09, sigma = 1.0, kappa = 0.5 * sigma + 1e-8;
        const Time t = 2.0;
        const Real strike = forward(t) * std::exp(-1.001 * (v0 + kappa * theta * t) / sigma);
        const Real expected = edgeCall(t, strike);
        check("kappa near sigma / 2 at rho 1",
              ext::make_shared<AnalyticHestonEngine>(model(v0, kappa, theta, sigma, 1.0),
                                                     AnalyticHestonEngine::AngledContour,
                                                     Integration::gaussLobatto(1e-10, Null<Real>(), 1000000)),
              t, strike, expected, 10 * 1e-10 * expected);
        check("kappa near sigma / 2 at rho 1, at a minimum depth of 0",
              ext::make_shared<AnalyticHestonEngine>(model(v0, kappa, theta, sigma, 1.0),
                                                     AnalyticHestonEngine::AngledContour,
                                                     Integration::gaussLobatto(1e-10, Null<Real>(), 1000000, false, 0)),
              t, strike, expected, 10 * 1e-10 * expected);
    }

    // A day at rho = 1 and sigma 0.05, the strike halfway from the forward to the edge. There the line tilts against
    // log(F / K), and its factor e^{-u tan(phi) log(F / K)} grows before the integrand decays; with no bound on that
    // growth the price came out 1.8e12. The strike is above the edge, so the call could pay less than zero, but only
    // where the variance falls from 0.04 to below 0.0201 within the day, about 38 of its standard deviations: D (F - K)
    // is the price to rounding.
    {
        const Real v0 = 0.04, kappa = 2.0, theta = 0.04, sigma = 0.05;
        const Time t = 1.0 / 365;
        const Real strike = forward(t) * std::exp(-0.5 * (v0 + kappa * theta * t) / sigma);
        const Real expected = edgeCall(t, strike);
        check("a day at rho 1, halfway to the edge",
              ext::make_shared<AnalyticHestonEngine>(model(v0, kappa, theta, sigma, 1.0),
                                                     AnalyticHestonEngine::AngledContour,
                                                     Integration::gaussLobatto(1e-8, Null<Real>(), 1000000)),
              t, strike, expected, 10 * 1e-8 * expected);
    }
}

BOOST_AUTO_TEST_CASE(testUnitCorrelationRefusals)
{
    BOOST_TEST_MESSAGE("Testing the analytic Heston engine's refusals at rho = -1 and 1...");

    // Where rho is -1 or 1 and an integration can't price, it must refuse rather than return a value. Gauss-Legendre
    // and the Gauss-Chebyshev rules map their nodes to u through c_inf, and at c_inf = 0 they returned 98.51 at
    // #239's item 1, whose price is 20.28 at rho = -1 and 19.75 at 1. At rho = 1 with kappa = sigma / 2, no integration
    // limit cuts the integrand off at the edge F e^{-w / sigma}, and near it the limit is past the 5e8 the engine
    // takes. With no bound there, Gauss-Lobatto's result depended on the strike's last bits, from a refusal to -296.25
    // for a call worth 9.89, and a billionth of w / sigma below the edge it was 9.7e-6 off. Each may price one day, but
    // only near its price.
    const Date today(15, May, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.005, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.03, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    const auto model = [&](Real v0, Real kappa, Real theta, Real sigma, Real rho)
    {
        return ext::make_shared<HestonModel>(
            ext::make_shared<HestonProcess>(rTS, qTS, s0, v0, kappa, theta, sigma, rho));
    };
    const auto forward = [&](Time t) { return s0->value() * qTS->discount(t) / rTS->discount(t); };

    const auto refusesOrPrices = [&](const std::string& name, const ext::shared_ptr<AnalyticHestonEngine>& engine,
                                     Time t, Real strike, Real expected, Real tolerance)
    {
        BOOST_TEST_CONTEXT(name)
        {
            Real calculated = Null<Real>();
            try
            {
                calculated = engine->priceVanillaPayoff(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike), t);
            }
            catch (const QuantLib::Error&)
            {
                return;
            }
            if (std::fabs(calculated - expected) > tolerance)
                BOOST_ERROR("neither refused nor priced a call at rho = -1 or 1" << "\n    calculated: " << calculated
                                                                                 << "\n    expected:   " << expected
                                                                                 << "\n    tolerance:  " << tolerance);
        }
    };
    using Integration = AnalyticHestonEngine::Integration;

    // #239's item 1; its prices from exp-sinh with OptimalCV at 1e-13
    {
        const Time t = 0.5;
        const Real strike = 0.8 * forward(t);
        const Real expected[] = {20.277039580528548, 19.753416071649774};
        const Real rhos[] = {-1.0, 1.0};
        for (Size i = 0; i < 2; ++i)
        {
            const auto m = model(0.04, 2.0, 0.04, 0.2, rhos[i]);
            const std::string at = rhos[i] < 0.0 ? " at rho -1" : " at rho 1";
            refusesOrPrices("Gauss-Legendre" + at,
                            ext::make_shared<AnalyticHestonEngine>(m, AnalyticHestonEngine::OptimalCV,
                                                                   Integration::gaussLegendre(128)),
                            t, strike, expected[i], 1e-6 * expected[i]);
            refusesOrPrices("Gauss-Chebyshev" + at,
                            ext::make_shared<AnalyticHestonEngine>(m, AnalyticHestonEngine::OptimalCV,
                                                                   Integration::gaussChebyshev(128)),
                            t, strike, expected[i], 1e-6 * expected[i]);
            refusesOrPrices("Gauss-Chebyshev of the second kind" + at,
                            ext::make_shared<AnalyticHestonEngine>(m, AnalyticHestonEngine::OptimalCV,
                                                                   Integration::gaussChebyshev2nd(128)),
                            t, strike, expected[i], 1e-6 * expected[i]);
        }
    }

    // kappa = sigma / 2 at rho = 1, the strike at the edge and a billionth of w / sigma below it, where the call is
    // worth D (F - K) (see testUnitCorrelationWithGaussLobatto); held, if it prices, to ten times its tolerance. Each
    // is priced again at a minimum depth of 0, the rule before #341, where the bound shows: without it, at the default
    // depth Gauss-Lobatto ran out of machine numbers, which counts as a refusal here.
    {
        const Real v0 = 0.04, kappa = 0.2, theta = 0.04, sigma = 0.4;
        const Time t = 0.25;
        const auto engine = ext::make_shared<AnalyticHestonEngine>(
            model(v0, kappa, theta, sigma, 1.0), AnalyticHestonEngine::AngledContour,
            Integration::gaussLobatto(1e-8, Null<Real>(), 10000));
        const auto engineAtDepth0 = ext::make_shared<AnalyticHestonEngine>(
            model(v0, kappa, theta, sigma, 1.0), AnalyticHestonEngine::AngledContour,
            Integration::gaussLobatto(1e-8, Null<Real>(), 10000, false, 0));
        const Real below[] = {0.0, 1e-9};
        const char* names[] = {"kappa = sigma / 2 at rho 1, at the edge", "kappa = sigma / 2 at rho 1, below the edge"};
        for (Size i = 0; i < 2; ++i)
        {
            const Real strike = forward(t) * std::exp(-(1.0 + below[i]) * (v0 + kappa * theta * t) / sigma);
            const Real expected = rTS->discount(t) * (forward(t) - strike);
            refusesOrPrices(names[i], engine, t, strike, expected, 10 * 1e-8 * expected);
            refusesOrPrices(std::string(names[i]) + ", at a minimum depth of 0", engineAtDepth0, t, strike, expected,
                            10 * 1e-8 * expected);
        }
    }

    // Five minutes from expiry at the money, v0 1e-12 at rho = 1, through the simple constructor: the Gaussian limit
    // from v0 t is 3.8e9, past the 5e8 too, and there Gauss-Lobatto returned the control variate's value, 7.98e-5 for
    // a call worth 5.47e-5. Expected: the integrand along the tilted line, integrated piece by piece over
    // [2^k, 2^{k+1}] (exp-sinh agrees within 3e-10 on that line, and is 6e-5 and 2.2e-4 off on the real line); held,
    // if it prices, to ten times its tolerance. It is priced again at a minimum depth of 0, the rule before #341, with
    // what the simple constructor takes otherwise (OptimalCV, Gauss-Lobatto at 1e-8 with 1,000 evaluations, and an
    // Andersen-Piterbarg epsilon of 1e-40), where the bound shows: without it, at the default depth Gauss-Lobatto ran
    // out of evaluations, which counts as a refusal here.
    {
        const Time t = 1e-5;
        const Real expected = 5.4685277433047485e-05;
        refusesOrPrices("five minutes at rho 1",
                        ext::make_shared<AnalyticHestonEngine>(model(1e-12, 2.0, 0.04, 1.0, 1.0), 1e-8, 1000), t,
                        forward(t), expected, 10 * 1e-8 * expected);
        refusesOrPrices("five minutes at rho 1, at a minimum depth of 0",
                        ext::make_shared<AnalyticHestonEngine>(
                            model(1e-12, 2.0, 0.04, 1.0, 1.0), AnalyticHestonEngine::OptimalCV,
                            Integration::gaussLobatto(1e-8, Null<Real>(), 1000, false, 0), 1e-40),
                        t, forward(t), expected, 10 * 1e-8 * expected);
    }
}

BOOST_AUTO_TEST_CASE(testUnitCorrelationWithRulesTakingNoLimit)
{
    BOOST_TEST_MESSAGE("Testing the analytic Heston engine's rules that take no limit at rho = -1 and 1...");

    // #239 changed Gauss-Lobatto's integration where c_inf is 0. Gauss-Laguerre, the default, and exp-sinh take no
    // limit and priced rho = -1 and 1 before; #239 kept their values there, and #300 has OptimalCV take
    // AngledContour there with them too (see testOptimalCVAtUnitCorrelation).
    const Date today(15, May, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.005, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.03, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    const auto model = [&](Real v0, Real kappa, Real theta, Real sigma, Real rho)
    {
        return ext::make_shared<HestonModel>(
            ext::make_shared<HestonProcess>(rTS, qTS, s0, v0, kappa, theta, sigma, rho));
    };
    const auto forward = [&](Time t) { return s0->value() * qTS->discount(t) / rTS->discount(t); };
    const auto price = [&](const ext::shared_ptr<AnalyticHestonEngine>& engine, Time t, Real strike)
    { return engine->priceVanillaPayoff(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike), t); };

    // The default engine at #239's item 1. Until #300 OptimalCV took AsymptoticChF here, whose control variate
    // vanishes at rho = -1 and 1, and Gauss-Laguerre's 144 nodes priced 20.277039806025588 and 19.753416060295287,
    // 1.1e-8 and 5.7e-10 off, relative. On AngledContour, which OptimalCV takes there now, they are within 3.6e-16 of
    // the expected prices, AngledContour's on exp-sinh at 1e-13 and on Gauss-Lobatto at 1e-12, which agree to the
    // bit. #239's path at rho = -1 or 1, its contour as well as its control variate, taken for Gauss-Laguerre too,
    // moved them by up to 2.3e-7.
    {
        const Time t = 0.5;
        const Real strike = 0.8 * forward(t);
        const Real expected[] = {20.277039580528609, 19.753416071649774};
        const Real rhos[] = {-1.0, 1.0};
        for (Size i = 0; i < 2; ++i)
            BOOST_TEST_CONTEXT("the default engine at rho " << rhos[i])
            {
                QL_CHECK_CLOSE(
                    price(ext::make_shared<AnalyticHestonEngine>(model(0.04, 2.0, 0.04, 0.2, rhos[i])), t, strike),
                    expected[i], 1e-8); // percent: 1e-10 relative
            }
    }

    // exp-sinh with OptimalCV at rho = 1, which takes AngledContour there since #300, the strike below the edge
    // F e^{-w / sigma}, where the call is worth D (F - K) (see testUnitCorrelationWithGaussLobatto). Taking #239's
    // path for exp-sinh too made it throw here.
    {
        const Real v0 = 0.01, kappa = 2.0, theta = 0.04, sigma = 0.05;
        const Time t = 91 / 365.0;
        const Real strike = forward(t) * std::exp(-1.03 * (v0 + kappa * theta * t) / sigma);
        const Real expected = rTS->discount(t) * (forward(t) - strike);
        BOOST_TEST_CONTEXT("exp-sinh at rho 1")
        {
            const Real calculated = price(ext::make_shared<AnalyticHestonEngine>(
                                              model(v0, kappa, theta, sigma, 1.0), AnalyticHestonEngine::OptimalCV,
                                              AnalyticHestonEngine::Integration::expSinh(1e-8)),
                                          t, strike);
            BOOST_CHECK_SMALL(calculated - expected, 10 * 1e-8 * expected);
        }
    }
}

BOOST_AUTO_TEST_CASE(testAverageVarianceAtSmallKappaT)
{
    BOOST_TEST_MESSAGE("Testing the analytic Heston engine's control variate at small kappa t...");

    // #239's item 3: the control variate's average variance, theta + (v0 - theta) (1 - e^{-kappa t}) / (kappa t),
    // lost its precision in 1 - e^{-kappa t}. At v0 1e-16 and kappa t of 1e-10 or 1e-11 it came out negative, and
    // every rule threw "stdDev (-nan) must be non-negative". Gauss-Lobatto and exp-sinh must price there, and agree.
    // Gauss-Laguerre, the default, is far off at maturities of seconds (#297), and isn't tested here.
    const Date today(15, May, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.005, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.03, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    const Time t = 1e-6;
    const auto atTheMoney =
        ext::make_shared<PlainVanillaPayoff>(Option::Call, s0->value() * qTS->discount(t) / rTS->discount(t));
    for (Real kappa : {1e-4, 1e-5})
    {
        BOOST_TEST_CONTEXT("kappa " << kappa)
        {
            const auto model = ext::make_shared<HestonModel>(
                ext::make_shared<HestonProcess>(rTS, qTS, s0, 1e-16, kappa, 0.04, 1.0, -0.7));
            const Real gaussLobatto =
                AnalyticHestonEngine(model, AnalyticHestonEngine::AngledContour,
                                     AnalyticHestonEngine::Integration::gaussLobatto(1e-10, Null<Real>(), 1000000))
                    .priceVanillaPayoff(atTheMoney, t);
            const Real expSinh = AnalyticHestonEngine(model, AnalyticHestonEngine::AngledContour,
                                                      AnalyticHestonEngine::Integration::expSinh(1e-13))
                                     .priceVanillaPayoff(atTheMoney, t);
            QL_CHECK_CLOSE(gaussLobatto, expSinh, 1e-5); // percent: 1e-7 relative
        }
    }
}

BOOST_AUTO_TEST_CASE(testSmallSigmaAtSmallKappa)
{
    BOOST_TEST_MESSAGE("Testing the analytic Heston engine at a small vol of vol and a small kappa...");

    // Where sigma <= 1e-6 and kappa >= 1e-8, chF took an expansion to second order in sigma whose coefficients cancel
    // as kappa t falls and are then divided by kappa up to its fourth power. At kappa 1e-7 it was 4 % off psi at a
    // month, and off by 305 times psi's modulus at a day; the default engine's one-month call was 1.9e-2 off at the
    // money, and 1.8e-3 off at 120, where it is worth 7.0e-11 (#348). The expected values are psi, in Albrecher et
    // al.'s form, and the calls priced from it on Lewis's integral, both in 40-digit arithmetic.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const auto model =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.01, 1e-7, 0.04, 1e-6, -0.9));

    const struct
    {
        Time t;
        std::complex<Real> z, expected;
    } chFs[] = {
        {1.0 / 12, {50.0, -0.5}, {0.352829328787733984, 6.89188681364005115e-7}},
        {1.0 / 365, {500.0, 0.0}, {0.0325596664469323407, -0.000222946161945409635}},
    };
    const AnalyticHestonEngine engine(model);
    for (const auto& c : chFs)
    {
        BOOST_TEST_CONTEXT("t " << c.t << ", z " << c.z)
        {
            BOOST_CHECK_SMALL(std::abs(engine.chF(c.z, c.t) - c.expected) / std::abs(c.expected), 1e-12);
        }
    }

    const struct
    {
        Period tenor;
        Real strike, expected;
    } calls[] = {
        {Period(1, Months), 100.0, 1.225747832190659172},
        {Period(1, Months), 120.0, 6.9706496744708271501e-11},
        {Period(1, Years), 100.0, 4.9670623942747426555},
        {Period(10, Years), 100.0, 20.524881264016906766},
    };
    for (const auto& c : calls)
    {
        BOOST_TEST_CONTEXT(c.tenor << ", strike " << c.strike)
        {
            VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, c.strike),
                                 ext::make_shared<EuropeanExercise>(today + c.tenor));
            option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(model));
            BOOST_CHECK_SMALL(option.NPV() - c.expected, 1e-12);
        }
    }

    // At rho = -1 and 1 Gauss-Lobatto takes AP_Helper's unit-correlation path, which read log psi off chF where chF
    // took the expansion, and threw (#348).
    for (const auto& [rho, expected] : {std::pair{-1.0, 1.2257478040848120745}, {1.0, 1.225747797058272924}})
    {
        BOOST_TEST_CONTEXT("rho " << rho)
        {
            VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                 ext::make_shared<EuropeanExercise>(today + Period(1, Months)));
            option.setPricingEngine(
                ext::make_shared<AnalyticHestonEngine>(ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(
                                                           rTS, qTS, s0, 0.01, 1e-7, 0.04, 1e-7, rho)),
                                                       1e-8, 10000));
            BOOST_CHECK_SMALL(option.NPV() - expected, 1e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testVolOfVolWhoseSquareUnderflows)
{
    BOOST_TEST_MESSAGE("Testing the analytic Heston engine where sigma^2 underflows...");

    // At sigma 1e-300 sigma^2 is 0, and lnChF's general form, which multiplies kappa theta / sigma^2 by a factor of
    // order sigma^2, is NaN: the default engine priced at NaN where kappa < 1e-8 (#355), and above that chF's
    // expansion in sigma lost digits as kappa fell (#348). There the variance follows its mean, so a call is worth
    // Black's price at the integrated variance.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const Date maturity = today + Period(1, Years);
    const Time t = dc.yearFraction(today, maturity);
    const Real v0 = 0.01, theta = 0.04;
    for (Real kappa : {1e-9, 1e-7, 0.5})
    {
        BOOST_TEST_CONTEXT("kappa " << kappa)
        {
            const auto model = ext::make_shared<HestonModel>(
                ext::make_shared<HestonProcess>(rTS, qTS, s0, v0, kappa, theta, 1e-300, -0.9));
            const Real variance = (theta + (v0 - theta) * -std::expm1(-kappa * t) / (kappa * t)) * t;
            const Real expected = blackFormula(Option::Call, 100.0, s0->value() * qTS->discount(t) / rTS->discount(t),
                                               std::sqrt(variance), rTS->discount(t));
            VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                 ext::make_shared<EuropeanExercise>(maturity));
            option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(model));
            BOOST_CHECK_SMALL(option.NPV() - expected, 1e-12);
            option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
                model, AnalyticHestonEngine::AngledContour, AnalyticHestonEngine::Integration::expSinh(1e-12)));
            BOOST_CHECK_SMALL(option.NPV() - expected, 1e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testCharacteristicFunctionFormsAtSmallSigma)
{
    BOOST_TEST_MESSAGE("Testing the Heston engines' forms of the characteristic function at a small vol of vol...");

    // At sigma <= 1e-5 the Gatheral form took a small-sigma branch that holds only where sigma phi is small against
    // kappa. At kappa 1e-7 its integrand grew instead of decaying, and the first call below came back at 1.21 (#349).
    // Its full formula, the BranchCorrection form and COSHestonEngine's chF took g - D as written, which cancels where
    // sigma phi is small against kappa, and multiplied its rounding by 1 / sigma^2: at sigma 1e-7 and kappa 1 the
    // second call came back 0.075 off on COSHestonEngine, and the third 0.20 off on the BranchCorrection form (#350).
    // Just past the branch, at sigma 1.0001e-5 and kappa 1, Gauss-Lobatto couldn't converge on the fourth. The
    // expected values are the calls priced from psi, in Albrecher et al.'s form, on Lewis's integral in 40-digit
    // arithmetic.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const auto model = [&](Real kappa, Real sigma, Real rho)
    {
        return ext::make_shared<HestonModel>(
            ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.04, kappa, 0.04, sigma, rho));
    };
    using Integration = AnalyticHestonEngine::Integration;

    const struct
    {
        std::string name;
        ext::shared_ptr<PricingEngine> engine;
        Real strike, expected, tolerance;
    } calls[] = {
        {"Gatheral form on Gauss-Lobatto",
         ext::make_shared<AnalyticHestonEngine>(model(1e-7, 1e-5, 0.9), AnalyticHestonEngine::Gatheral,
                                                Integration::gaussLobatto(1e-12, 1e-12, 200000)),
         100.0, 29.607660814395950492, 1e-10},
        {"COSHestonEngine", ext::make_shared<COSHestonEngine>(model(1.0, 1e-7, 0.0)), 100.0, 29.60766082993939809,
         1e-12},
        {"BranchCorrection form on Gauss-Laguerre",
         ext::make_shared<AnalyticHestonEngine>(model(1.0, 1e-7, -0.9), AnalyticHestonEngine::BranchCorrection,
                                                Integration::gaussLaguerre(192)),
         80.0, 38.007384315908049838, 1e-12},
        {"Gatheral form on Gauss-Lobatto past the small-sigma branch",
         ext::make_shared<AnalyticHestonEngine>(model(1.0, 1.0001e-5, -0.9), AnalyticHestonEngine::Gatheral,
                                                Integration::gaussLobatto(1e-12, 1e-12, 200000)),
         100.0, 29.60766082907875836, 1e-10},
    };
    for (const auto& c : calls)
    {
        BOOST_TEST_CONTEXT(c.name)
        {
            VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, c.strike),
                                 ext::make_shared<EuropeanExercise>(today + Period(10, Years)));
            option.setPricingEngine(c.engine);
            BOOST_CHECK_SMALL(option.NPV() - c.expected, c.tolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testBranchCorrectionFormOnDiscreteRules)
{
    BOOST_TEST_MESSAGE("Testing the BranchCorrection form on the discrete Simpson and trapezoid rules...");

    // The discrete rules take phi = 0 as a node. The BranchCorrection form had no case for phi = 0, and divided by phi
    // there, so on these rules, which the constructor accepts with it, it returned NaN (#361). It now takes the
    // Gatheral form's characteristic function, limit included, and so its prices.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const auto model =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.09, 1.5, 0.06, 0.3, -0.8));
    using Integration = AnalyticHestonEngine::Integration;

    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                         ext::make_shared<EuropeanExercise>(today + Period(1, Years)));
    const struct
    {
        std::string name;
        Integration integration;
    } rules[] = {{"discrete Simpson", Integration::discreteSimpson(1000)},
                 {"discrete trapezoid", Integration::discreteTrapezoid(1000)}};
    for (const auto& rule : rules)
    {
        BOOST_TEST_CONTEXT(rule.name)
        {
            option.setPricingEngine(
                ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::Gatheral, rule.integration));
            const Real gatheral = option.NPV();
            option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
                model, AnalyticHestonEngine::BranchCorrection, rule.integration));
            BOOST_CHECK_SMALL(option.NPV() - gatheral, 1e-12);
        }
    }
}

// A user's add-on term: an independent Gaussian factor of volatility s in the log-price, beside the Heston model's,
// t s^2 / 2 (g^2 - g) with g = 1 + i phi for P1 and i phi for P2.
class GaussianAddOnHestonEngine : public AnalyticHestonEngine
{
  public:
    GaussianAddOnHestonEngine(const ext::shared_ptr<HestonModel>& model,
                              Real s,
                              const Integration& integration,
                              ComplexLogFormula cpxLog = Gatheral)
    : AnalyticHestonEngine(model, cpxLog, integration), s_(s)
    {
    }

  protected:
    std::complex<Real> addOnTerm(Real phi, Time t, Size j) const override
    {
        const std::complex<Real> g((j == 1) ? 1.0 : 0.0, phi);
        return 0.5 * s_ * s_ * t * (g * g - g);
    }

    Real s_;
};

// The same term at any complex z, as AndersenPiterbarg's form and the angled contour take it: with g = iz,
// t s^2 / 2 (g^2 - g) = -t s^2 / 2 (z^2 + iz).
class GaussianComplexAddOnHestonEngine : public GaussianAddOnHestonEngine
{
  public:
    using GaussianAddOnHestonEngine::GaussianAddOnHestonEngine;

  protected:
    std::function<std::complex<Real>(const std::complex<Real>&)> complexAddOnTerm(Time t) const override
    {
        const Real m = 0.5 * s_ * s_ * t;
        return [m](const std::complex<Real>& z) { return -m * (z * z + std::complex<Real>(-z.imag(), z.real())); };
    }
};

BOOST_AUTO_TEST_CASE(testAddOnTermAtZeroOnDiscreteRules)
{
    BOOST_TEST_MESSAGE("Testing an add-on term's part of the integrand's limit at phi = 0...");

    // The discrete Simpson rule takes phi = 0 as a node, where the Gatheral form takes the integrand's limit. The
    // limit left out the add-on term's part, the slope of its imaginary part at 0, so an engine with an add-on term
    // took a wrong value at that node: here, with a user's add-on term, prices came out 1.0e-2 to 2.0e-2 off at 1,000
    // nodes, where the rule itself is within 1e-9 (#362). Gauss-Laguerre's nodes never reach phi = 0.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const auto model =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.09, 1.5, 0.06, 0.3, -0.8));
    using Integration = AnalyticHestonEngine::Integration;

    for (const Period& tenor : {Period(1, Years), Period(5, Years)})
    {
        for (Real strike : {80.0, 100.0, 120.0})
        {
            BOOST_TEST_CONTEXT("tenor " << tenor << ", strike " << strike)
            {
                VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike),
                                     ext::make_shared<EuropeanExercise>(today + tenor));
                option.setPricingEngine(
                    ext::make_shared<GaussianAddOnHestonEngine>(model, 0.2, Integration::gaussLaguerre(192)));
                const Real expected = option.NPV();
                option.setPricingEngine(
                    ext::make_shared<GaussianAddOnHestonEngine>(model, 0.2, Integration::discreteSimpson(1000)));
                BOOST_CHECK_SMALL(option.NPV() - expected, 1e-8);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAddOnTermOffGatheralsForm)
{
    BOOST_TEST_MESSAGE("Testing an add-on term on AndersenPiterbarg's form and the angled contour...");

    // Gatheral's form takes an engine's add-on term through addOnTerm(phi, t, j), on its two lines, and
    // AndersenPiterbarg's form and the angled contour take it at complex arguments, through complexAddOnTerm (#378).
    // An engine that gives only addOnTerm is refused on them, as every engine with an add-on term was before, and one
    // that gives both prices on them as on Gatheral's form. The other forms take no add-on term, and refuse both, as
    // do OptimalCV where it takes AsymptoticChF and the angled contour's path at rho = -1 or 1 on Gauss-Lobatto.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const auto model =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.09, 1.5, 0.06, 0.3, -0.8));
    using Integration = AnalyticHestonEngine::Integration;
    const ExpectedErrorMessage refusal("only Heston model is supported");

    for (const Period& tenor : {Period(1, Years), Period(5, Years)})
    {
        for (Real strike : {80.0, 100.0, 120.0})
        {
            VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike),
                                 ext::make_shared<EuropeanExercise>(today + tenor));
            option.setPricingEngine(
                ext::make_shared<GaussianComplexAddOnHestonEngine>(model, 0.2, Integration::gaussLaguerre(192)));
            const Real gatheral = option.NPV();
            for (const auto form : {AnalyticHestonEngine::AndersenPiterbarg, AnalyticHestonEngine::AngledContour})
            {
                BOOST_TEST_CONTEXT("tenor " << tenor << ", strike " << strike << ", form " << form)
                {
                    option.setPricingEngine(
                        ext::make_shared<GaussianAddOnHestonEngine>(model, 0.2, Integration::gaussLaguerre(192), form));
                    BOOST_CHECK_EXCEPTION(option.NPV(), Error, refusal);
                    option.setPricingEngine(ext::make_shared<GaussianComplexAddOnHestonEngine>(
                        model, 0.2, Integration::gaussLaguerre(192), form));
                    BOOST_CHECK_SMALL(option.NPV() - gatheral, 1e-12);
                }
            }
        }
    }

    // On a model where AsymptoticChF's control variate is allowed, at a Re psi of 0.029 against #342's bound of 0.1,
    // so that its refusal is the add-on term's; OptimalCV takes AsymptoticChF there.
    const auto allowed =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.04, 0.5, 0.04, 1.5, -0.9));
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                         ext::make_shared<EuropeanExercise>(today + Period(1, Years)));
    for (const auto form : {AnalyticHestonEngine::AsymptoticChF, AnalyticHestonEngine::AngledContourNoCV,
                            AnalyticHestonEngine::AndersenPiterbargOptCV, AnalyticHestonEngine::OptimalCV})
    {
        BOOST_TEST_CONTEXT("form " << form)
        {
            option.setPricingEngine(ext::make_shared<GaussianComplexAddOnHestonEngine>(
                allowed, 0.2, Integration::gaussLaguerre(192), form));
            BOOST_CHECK_EXCEPTION(option.NPV(), Error, refusal);
        }
    }
    const auto unitCorrelation =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.09, 1.5, 0.06, 0.3, -1.0));
    option.setPricingEngine(ext::make_shared<GaussianComplexAddOnHestonEngine>(
        unitCorrelation, 0.2, Integration::gaussLobatto(1e-8, Null<Real>(), 10000),
        AnalyticHestonEngine::AngledContour));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, refusal);
}

BOOST_AUTO_TEST_CASE(testGaussLobattoSplitsBeforeAccepting)
{
    BOOST_TEST_MESSAGE("Testing that Gauss-Lobatto's Heston prices split every panel twice before accepting one...");

    // Gauss-Lobatto accepts a panel once its 4-point and 7-point estimates agree to the tolerance, and they can agree
    // on a panel whose nodes miss the integrand's shape. At a relative tolerance of 1e-8 the AngledContourNoCV price
    // below came back 6.9e-4 off after 200 evaluations, and the Gatheral one 5.0e-6 off after 1,780 (#341).
    // Integration::gaussLobatto now splits every panel twice before accepting one.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    using Integration = AnalyticHestonEngine::Integration;

    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                         ext::make_shared<EuropeanExercise>(today + Period(10, Years)));
    const auto price = [&](const ext::shared_ptr<PricingEngine>& engine)
    {
        option.setPricingEngine(engine);
        return option.NPV();
    };

    // v0, kappa, theta, sigma, rho
    const auto angled =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, 2.56, 5.0, 0.04, 0.5, 0.5));
    const Real expectedAngled = price(
        ext::make_shared<AnalyticHestonEngine>(angled, AnalyticHestonEngine::OptimalCV, Integration::expSinh(1e-12)));
    const Real angledPrice = price(ext::make_shared<AnalyticHestonEngine>(
        angled, AnalyticHestonEngine::AngledContourNoCV, Integration::gaussLobatto(1e-8, Null<Real>(), 10000)));
    BOOST_CHECK_SMALL(angledPrice - expectedAngled, 1e-8);

    const auto gatheral =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, 1e-5, 0.1, 0.04, 1.0, 0.0));
    const Real expectedGatheral = price(
        ext::make_shared<AnalyticHestonEngine>(gatheral, AnalyticHestonEngine::OptimalCV, Integration::expSinh(1e-12)));
    const Real gatheralPrice = price(ext::make_shared<AnalyticHestonEngine>(
        gatheral, AnalyticHestonEngine::Gatheral, Integration::gaussLobatto(1e-8, Null<Real>(), 10000)));
    BOOST_CHECK_SMALL(gatheralPrice - expectedGatheral, 1e-8);
}

BOOST_AUTO_TEST_CASE(testGaussKronrodSplitsBeforeAccepting)
{
    BOOST_TEST_MESSAGE("Testing that Gauss-Kronrod's Heston prices split the range three times before accepting an "
                       "interval...");

    // Gauss-Kronrod accepts an interval once its 7-point and 15-point estimates agree to its share of the tolerance,
    // and they can agree on an interval the integrand isn't resolved on while both are off. At an absolute tolerance
    // of 1e-8 the AngledContour price three days from expiry below came back 1.1e-5 off after 15 evaluations, the
    // whole range accepted on its first estimate; the Andersen-Piterbarg price two years out 5.6e-6 off after 525;
    // and the AnalyticPTDHestonEngine price 3.6e-5 off after 435 (#346). Integration::gaussKronrod now splits the
    // range three times before accepting an interval.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    using Integration = AnalyticHestonEngine::Integration;

    // theta 0.04, rho 0, calls struck at 80
    struct Case
    {
        std::string what;
        Real v0, kappa, sigma;
        Period maturity;
        AnalyticHestonEngine::ComplexLogFormula form;
        Real andersenPiterbargEpsilon;
    };
    const Case cases[] = {
        {"AngledContour, three days", 0.01, 0.5, 0.5, Period(3, Days), AnalyticHestonEngine::AngledContour, 8.3138e-6},
        {"AndersenPiterbarg, two years", 1e-5, 0.1, 0.5, Period(2, Years), AnalyticHestonEngine::AndersenPiterbarg,
         9.0134e-8}};
    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.what)
        {
            const auto model = ext::make_shared<HestonModel>(
                ext::make_shared<HestonProcess>(rTS, qTS, s0, c.v0, c.kappa, 0.04, c.sigma, 0.0));
            VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 80.0),
                                 ext::make_shared<EuropeanExercise>(today + c.maturity));
            option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::OptimalCV,
                                                                           Integration::expSinh(1e-12)));
            const Real expected = option.NPV();
            const auto engine = ext::make_shared<AnalyticHestonEngine>(model, c.form, Integration::gaussKronrod(1e-8),
                                                                       c.andersenPiterbargEpsilon);
            option.setPricingEngine(engine);
            BOOST_CHECK_SMALL(option.NPV() - expected, 1e-8);
            BOOST_CHECK_GE(engine->numberOfEvaluations(), Size(120));
        }
    }

    // sigma, theta, kappa and rho on [0, 0.25), [0.25, 0.5) and from 0.5, with the grid {0.25, 0.5, 3}; v0 1e-4
    const std::vector<Time> pTimes = {0.25, 0.5}, gridTimes = {0.25, 0.5, 3.0};
    PiecewiseConstantParameter sigma(pTimes, PositiveConstraint()), theta(pTimes, PositiveConstraint()),
        kappa(pTimes, PositiveConstraint()), rho(pTimes, BoundaryConstraint(-1.0, 1.0));
    const Real sigmas[] = {0.01, 0.01, 0.01}, thetas[] = {0.36, 0.04, 0.16}, kappas[] = {4.0, 0.3, 0.3},
               rhos[] = {0.0, 0.0, -0.9};
    for (Size i = 0; i < 3; ++i)
    {
        sigma.setParam(i, sigmas[i]);
        theta.setParam(i, thetas[i]);
        kappa.setParam(i, kappas[i]);
        rho.setParam(i, rhos[i]);
    }
    const auto piecewise = ext::make_shared<PiecewiseTimeDependentHestonModel>(
        rTS, qTS, s0, 1e-4, theta, kappa, sigma, rho, TimeGrid(gridTimes.begin(), gridTimes.end()));
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 80.0),
                         ext::make_shared<EuropeanExercise>(today + Period(7, Days)));
    option.setPricingEngine(ext::make_shared<AnalyticPTDHestonEngine>(
        piecewise, AnalyticPTDHestonEngine::AndersenPiterbarg, Integration::expSinh(1e-12), 1e-8));
    const Real expected = option.NPV();
    option.setPricingEngine(ext::make_shared<AnalyticPTDHestonEngine>(
        piecewise, AnalyticPTDHestonEngine::AndersenPiterbarg, Integration::gaussKronrod(1e-8), 1e-8));
    BOOST_TEST_CONTEXT("AnalyticPTDHestonEngine, seven days")
    {
        BOOST_CHECK_SMALL(option.NPV() - expected, 1e-8);
    }
}

BOOST_AUTO_TEST_CASE(testHestonPartOfTheLimitAtZero)
{
    BOOST_TEST_MESSAGE("Testing the Heston part of the integrand's limit at phi = 0 near kappa = rho sigma and at "
                       "small kappa...");

    // The discrete Simpson rule takes phi = 0 as a node, where the Gatheral form takes the integrand's limit. Its
    // Heston part, half the variance integrated under each probability's measure, was taken as differences of
    // exponentials divided by (rho sigma - kappa)^2 for P1 and kappa^2 for P2, so it lost digits where
    // (rho sigma - kappa) t or kappa t is small (#363). Here, with kappa 1.1e-7 on either side of rho sigma and at
    // 1e-12, prices on 4,000 nodes came out 6.3e-7 to 4.8e-6 off, where the rule itself is within 6.4e-11.
    // Gauss-Laguerre's nodes never reach phi = 0.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    using Integration = AnalyticHestonEngine::Integration;

    // kappa and theta; v0 0.04, sigma 0.1 and rho 0.5 throughout, so rho sigma = 0.05.
    const std::pair<Real, Real> parameters[] = {{0.05 - 1.1e-7, 0.04}, {0.05 + 1.1e-7, 0.04}, {1e-12, 0.2}};
    for (const auto& [kappa, theta] : parameters)
    {
        const auto model =
            ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.04, kappa, theta, 0.1, 0.5));
        for (const Period& tenor : {Period(1, Months), Period(1, Years)})
        {
            for (Real strike : {80.0, 100.0, 120.0})
            {
                BOOST_TEST_CONTEXT("kappa " << std::setprecision(10) << kappa << ", theta " << theta << ", tenor "
                                            << tenor << ", strike " << strike)
                {
                    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike),
                                         ext::make_shared<EuropeanExercise>(today + tenor));
                    option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
                        model, AnalyticHestonEngine::Gatheral, Integration::gaussLaguerre(192)));
                    const Real expected = option.NPV();
                    option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
                        model, AnalyticHestonEngine::Gatheral, Integration::discreteSimpson(4000)));
                    BOOST_CHECK_SMALL(option.NPV() - expected, 1e-9);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testOptimalCVScaledOnExpSinh)
{
    BOOST_TEST_MESSAGE("Testing the analytic Heston engine's exp-sinh scaling with OptimalCV...");

    // OptimalCV takes AngledContour at 0.15 years and less, and exp-sinh integrates AngledContour over u = s x with
    // s = 0.25 / sqrt(vAvg t / 2), held between 0.25 and 1,000. OptimalCV went unscaled (#380): at the money at v0
    // 1e-4, 1e-5 and 1e-6 years from expiry, where s is at its cap, it came out 0.41 % and 0.37 % off at tolerances
    // from 1e-8 to 1e-13. The expected prices agree within 2.4e-11 with integrals along two other contours and the
    // real line.
    const Date today(15, May, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.005, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.03, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    struct Row
    {
        Real sigma, rho;
        Time t;
        Real expected;
    };
    const Row rows[] = {{1.0, -0.3, 1e-5, 0.00125641908755557}, {3.0, 0.3, 1e-6, 0.000397477580467564}};
    for (const Row& row : rows)
    {
        BOOST_TEST_CONTEXT("sigma " << row.sigma << ", rho " << row.rho << ", t " << row.t)
        {
            const auto model = ext::make_shared<HestonModel>(
                ext::make_shared<HestonProcess>(rTS, qTS, s0, 1e-4, 0.001, 0.04, row.sigma, row.rho));
            const auto atTheMoney = ext::make_shared<PlainVanillaPayoff>(
                Option::Call, s0->value() * qTS->discount(row.t) / rTS->discount(row.t));
            const Real calculated = AnalyticHestonEngine(model, AnalyticHestonEngine::OptimalCV,
                                                         AnalyticHestonEngine::Integration::expSinh(1e-8))
                                        .priceVanillaPayoff(atTheMoney, row.t);
            BOOST_CHECK_SMALL(calculated - row.expected, 10 * 1e-8 * row.expected);
        }
    }
}

BOOST_AUTO_TEST_CASE(testDoCalculationScaledOnExpSinh)
{
    BOOST_TEST_MESSAGE("Testing the deprecated AnalyticHestonEngine::doCalculation's exp-sinh scaling...");

    // calculate() integrates the Andersen-Piterbarg forms on exp-sinh over u = s x, with s = 0.25 / sqrt(vAvg t / 2)
    // held between 0.25 and 1,000, by the form it prices with (#380). The deprecated doCalculation took s = 1 for
    // every form (#382): at testOptimalCVScaledOnExpSinh's rows, where s is at its cap, AndersenPiterbarg,
    // AndersenPiterbargOptCV and OptimalCV came out 0.41 % and 0.37 % off at tolerances from 1e-8 to 1e-13.
    const Date today(15, May, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.005, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.03, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    struct Row
    {
        Real sigma, rho;
        Time t;
        Real expected;
    };
    const Row rows[] = {{1.0, -0.3, 1e-5, 0.00125641908755557}, {3.0, 0.3, 1e-6, 0.000397477580467564}};
    const std::pair<AnalyticHestonEngine::ComplexLogFormula, std::string> formulas[] = {
        {AnalyticHestonEngine::AndersenPiterbarg, "AndersenPiterbarg"},
        {AnalyticHestonEngine::AndersenPiterbargOptCV, "AndersenPiterbargOptCV"},
        {AnalyticHestonEngine::OptimalCV, "OptimalCV"}};
    for (const Row& row : rows)
        for (const auto& [cpxLog, name] : formulas)
        {
            BOOST_TEST_CONTEXT(name << ", sigma " << row.sigma << ", rho " << row.rho << ", t " << row.t)
            {
                const auto model = ext::make_shared<HestonModel>(
                    ext::make_shared<HestonProcess>(rTS, qTS, s0, 1e-4, 0.001, 0.04, row.sigma, row.rho));
                const Real forward = s0->value() * qTS->discount(row.t) / rTS->discount(row.t);
                const auto integration = AnalyticHestonEngine::Integration::expSinh(1e-8);
                const AnalyticHestonEngine engine(model, cpxLog, integration);
                Real value = 0.0;
                Size evaluations = 0;
                QL_DEPRECATED_DISABLE_WARNING
                AnalyticHestonEngine::doCalculation(rTS->discount(row.t), qTS->discount(row.t), s0->value(), forward,
                                                    row.t, 0.001, 0.04, row.sigma, 1e-4, row.rho,
                                                    PlainVanillaPayoff(Option::Call, forward), integration, cpxLog,
                                                    &engine, value, evaluations);
                QL_DEPRECATED_ENABLE_WARNING
                BOOST_CHECK_SMALL(value - row.expected, 10 * 1e-8 * row.expected);
            }
        }
}

BOOST_AUTO_TEST_CASE(testPiecewiseTimeDependentScaledOnExpSinh)
{
    BOOST_TEST_MESSAGE("Testing AnalyticPTDHestonEngine's exp-sinh scaling...");

    // AnalyticHestonEngine integrates its Andersen-Piterbarg forms on exp-sinh over u = s x, with s = 0.25 / sqrt(vAvg
    // t / 2) held between 0.25 and 1,000. AnalyticPTDHestonEngine took s = 1 (#382). A day from expiry at v0 1e-2,
    // where s is 67.5, a call 10 % in the money, about 20 standard deviations and so worth D (F - K) to far past
    // rounding, came back 8.0e-10 off on constant parameters, at tolerances of 1e-8 and 1e-13 alike. Scaled, it is
    // within 1.9e-14, and within 1.5e-15 of AnalyticHestonEngine's AndersenPiterbarg on the same rule. Scaled or not,
    // exp-sinh stops at its refinement cap here (#383).
    const Date today(15, May, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.005, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.03, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const Real v0 = 0.01, kappa = 0.001, theta = 0.04, sigma = 3.0, rho = 0.3;

    const Date maturity = today + Period(1, Days);
    const Real forward = s0->value() * qTS->discount(maturity) / rTS->discount(maturity);
    const Real strike = 0.9 * forward;
    const Real expected = rTS->discount(maturity) * (forward - strike);
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike),
                         ext::make_shared<EuropeanExercise>(maturity));

    const auto integration = AnalyticHestonEngine::Integration::expSinh(1e-8);
    option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, v0, kappa, theta, sigma, rho)),
        AnalyticHestonEngine::AndersenPiterbarg, integration));
    const Real constantParameters = option.NPV();

    // one interval, so constant parameters
    PiecewiseConstantParameter thetaP({}, PositiveConstraint()), kappaP({}, PositiveConstraint()),
        sigmaP({}, PositiveConstraint()), rhoP({}, BoundaryConstraint(-1.0, 1.0));
    thetaP.setParam(0, theta);
    kappaP.setParam(0, kappa);
    sigmaP.setParam(0, sigma);
    rhoP.setParam(0, rho);
    option.setPricingEngine(
        ext::make_shared<AnalyticPTDHestonEngine>(ext::make_shared<PiecewiseTimeDependentHestonModel>(
                                                      rTS, qTS, s0, v0, thetaP, kappaP, sigmaP, rhoP, TimeGrid(1.0, 1)),
                                                  AnalyticPTDHestonEngine::AndersenPiterbarg, integration, 1e-8));
    const Real calculated = option.NPV();

    BOOST_CHECK_SMALL(calculated - expected, 1e-11 * expected);
    BOOST_CHECK_SMALL(calculated - constantParameters, 1e-13 * expected);
}

BOOST_AUTO_TEST_CASE(testOptimalCVAtUnitCorrelation)
{
    BOOST_TEST_MESSAGE("Testing the Heston engines' OptimalCV at rho = -1 and 1...");

    // AsymptoticChF's control variate vanishes at rho = -1 and 1, and until #300 OptimalCV took it there past 0.15
    // years with the default rule, ExponentialFittingHestonEngine's default and exp-sinh. On these calls struck at 150
    // it left the first two up to 1.2e-6 and 1.0e-3 off, and at sigma 1e-5 its value was NaN from w / sigma of about
    // 720, w = v0 + kappa theta t, and Ci and Si threw from about 1,420. OptimalCV takes AngledContour there now. The
    // expected prices agree within 7e-15 with an integral along a second contour (struck at 150) or are computed to
    // 40 digits (sigma 1e-5).
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const auto exercise = ext::make_shared<EuropeanExercise>(today + Period(1, Years));

    struct Row
    {
        Real v0, kappa, theta, sigma, rho, strike, expected;
    };
    const Row rows[] = {{0.01, 1.5, 0.06, 0.3, 1.0, 150.0, 0.80138894927136872},
                        {0.01, 1.5, 0.06, 0.05, 1.0, 150.0, 0.23783854307565822},
                        {0.04, 1.0, 0.04, 1e-5, 1.0, 100.0, 8.8273212249247123},
                        {0.04, 1.0, 0.04, 1e-5, -1.0, 100.0, 8.8273212249247134},
                        {0.01, 0.001, 0.04, 1e-5, 1.0, 100.0, 4.9699156511466484}};
    for (const Row& row : rows)
    {
        const auto model = ext::make_shared<HestonModel>(
            ext::make_shared<HestonProcess>(rTS, qTS, s0, row.v0, row.kappa, row.theta, row.sigma, row.rho));
        // exp-sinh at 1e-8 is checked as testUnitCorrelationWithRulesTakingNoLimit's exp-sinh row is, and the fixed
        // nodes to 1e-10 relative
        struct Engine
        {
            std::string name;
            ext::shared_ptr<PricingEngine> engine;
            Real tolerance;
        };
        const Engine engines[] = {
            {"the default engine", ext::make_shared<AnalyticHestonEngine>(model), 1e-10},
            {"exponential fitting", ext::make_shared<ExponentialFittingHestonEngine>(model), 1e-10},
            {"exp-sinh",
             ext::make_shared<AnalyticHestonEngine>(model, AnalyticHestonEngine::OptimalCV,
                                                    AnalyticHestonEngine::Integration::expSinh(1e-8)),
             10 * 1e-8}};
        for (const Engine& e : engines)
        {
            BOOST_TEST_CONTEXT(e.name << ", v0 " << row.v0 << ", kappa " << row.kappa << ", theta " << row.theta
                                      << ", sigma " << row.sigma << ", rho " << row.rho << ", strike " << row.strike)
            {
                VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, row.strike), exercise);
                option.setPricingEngine(e.engine);
                // a throw is reported here, and leaves calculated null, so the check below fails too
                Real calculated = Null<Real>();
                BOOST_CHECK_NO_THROW(calculated = option.NPV());
                BOOST_CHECK_SMALL(calculated - row.expected, e.tolerance * row.expected);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testPiecewiseTimeDependentAtSmallSigma)
{
    BOOST_TEST_MESSAGE("Testing AnalyticPTDHestonEngine at small sigma...");

    // AnalyticPTDHestonEngine solved each interval's Riccati equation in Gatheral's form, which divides t1 - d by
    // sigma^2. Where sigma phi is small against kappa, t1 - d cancels and the division carries the loss into the
    // exponent: at sigma 1e-7 and kappa 1, ten-year calls came back up to 0.089 (Gatheral) and 0.12
    // (AndersenPiterbarg) off, and where sigma^2 underflows to 0 the price was NaN (#360). Each interval now takes its
    // solution around the root nu / (t1 + d), as AnalyticHestonEngine's lnChF does, and divides by sigma^2 only where
    // t1 - d doesn't cancel.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const std::vector<Time> gridTimes = {0.25, 1.5, 4.0, 10.5};
    const TimeGrid grid(gridTimes.begin(), gridTimes.end());
    const std::vector<Time> pTimes(gridTimes.begin(), gridTimes.end() - 1);

    const auto piecewise = [&](Real v0, const std::vector<Real>& kappas, const std::vector<Real>& thetas,
                               const std::vector<Real>& sigmas, const std::vector<Real>& rhos)
    {
        PiecewiseConstantParameter kappa(pTimes, PositiveConstraint()), theta(pTimes, PositiveConstraint()),
            sigma(pTimes, PositiveConstraint()), rho(pTimes, BoundaryConstraint(-1.0, 1.0));
        for (Size i = 0; i < gridTimes.size(); ++i)
        {
            kappa.setParam(i, kappas[i]);
            theta.setParam(i, thetas[i]);
            sigma.setParam(i, sigmas[i]);
            rho.setParam(i, rhos[i]);
        }
        return ext::make_shared<PiecewiseTimeDependentHestonModel>(rTS, qTS, s0, v0, theta, kappa, sigma, rho, grid);
    };
    const std::vector<Real> kappas = {1.0, 2.0, 0.5, 1.0}, thetas = {0.04, 0.06, 0.03, 0.05},
                            rhos = {-0.5, 0.3, -0.9, 0.0};

    struct Row
    {
        std::string name;
        ext::shared_ptr<PiecewiseTimeDependentHestonModel> model;
        Date maturity;
        Real strike, expected;
    };
    std::vector<Row> rows;

    // constant parameters on four intervals, against AnalyticHestonEngine; at kappa 1e-7 the smaller root is about
    // nu / (2 kappa), and D taken as that root plus its decaying part would cancel to 3.5e-9 of the price
    struct Constant
    {
        const char* name;
        Real kappa, rho, strike;
    };
    for (const Constant& c : {Constant{"constant parameters, kappa 1, rho 0.9, sigma 1e-7", 1.0, 0.9, 100.0},
                              Constant{"constant parameters, kappa 1, rho 0.9, sigma 1e-7", 1.0, 0.9, 120.0},
                              Constant{"constant parameters, kappa 1e-7, rho -0.9, sigma 1e-7", 1e-7, -0.9, 120.0}})
    {
        const auto model = ext::make_shared<PiecewiseTimeDependentHestonModel>(
            rTS, qTS, s0, 0.01, ConstantParameter(0.04, PositiveConstraint()),
            ConstantParameter(c.kappa, PositiveConstraint()), ConstantParameter(1e-7, PositiveConstraint()),
            ConstantParameter(c.rho, BoundaryConstraint(-1.0, 1.0)), grid);
        const Date maturity = today + Period(1, Years);
        VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, c.strike),
                             ext::make_shared<EuropeanExercise>(maturity));
        option.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(ext::make_shared<HestonModel>(
            ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.01, c.kappa, 0.04, 1e-7, c.rho))));
        rows.push_back({c.name, model, maturity, c.strike, option.NPV()});
    }

    // sigma^2 underflows to 0 on every interval: Black's price at the integrated variance
    {
        const Date maturity = today + Period(1, Years);
        const Time t = dc.yearFraction(today, maturity);
        Real v = 0.04, variance = 0.0, start = 0.0;
        for (Size i = 0; start < t; start = gridTimes[i++])
        {
            const Time tau = std::min(t, gridTimes[i]) - start;
            const Real decay = std::exp(-kappas[i] * tau);
            variance += thetas[i] * tau + (v - thetas[i]) * (1.0 - decay) / kappas[i];
            v = thetas[i] + (v - thetas[i]) * decay;
        }
        const Real forward = s0->value() * qTS->discount(maturity) / rTS->discount(maturity);
        rows.push_back({"sigma 1e-200", piecewise(0.04, kappas, thetas, {1e-200, 1e-200, 1e-200, 1e-200}, rhos),
                        maturity, 100.0,
                        blackFormula(Option::Call, 100.0, forward, std::sqrt(variance), rTS->discount(maturity))});
    }

    // sigma small on two intervals of four, against Lewis's integral of the intervals' Riccati solutions in 40 digits
    rows.push_back({"sigma 0.3, 1e-7, 0.5 and 1e-6", piecewise(0.04, kappas, thetas, {0.3, 1e-7, 0.5, 1e-6}, rhos),
                    today + Period(10, Years), 100.0, 30.378191718426549770});

    for (const Row& row : rows)
    {
        VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, row.strike),
                             ext::make_shared<EuropeanExercise>(row.maturity));
        const std::pair<std::string, ext::shared_ptr<PricingEngine>> engines[] = {
            {"Gatheral", ext::make_shared<AnalyticPTDHestonEngine>(row.model)},
            {"AndersenPiterbarg",
             ext::make_shared<AnalyticPTDHestonEngine>(row.model, AnalyticPTDHestonEngine::AndersenPiterbarg,
                                                       AnalyticPTDHestonEngine::Integration::gaussLaguerre(144))}};
        for (const auto& engine : engines)
        {
            BOOST_TEST_CONTEXT(row.name << ", strike " << row.strike << ", " << engine.first)
            {
                option.setPricingEngine(engine.second);
                // a throw is reported here, and leaves calculated null, so the check below fails too
                Real calculated = Null<Real>();
                BOOST_CHECK_NO_THROW(calculated = option.NPV());
                BOOST_CHECK_SMALL(calculated - row.expected, 1e-11 * row.expected);
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE(HestonModelExperimentalTest)

BOOST_AUTO_TEST_CASE(testAnalyticPDFHestonEngine)
{
    BOOST_TEST_MESSAGE("Testing analytic PDF Heston engine...");

    const Date settlementDate(5, January, 2014);
    Settings::instance().evaluationDate() = settlementDate;

    const DayCounter dayCounter = Actual365Fixed();
    const Handle<YieldTermStructure> riskFreeTS(flatRate(0.07, dayCounter));
    const Handle<YieldTermStructure> dividendTS(flatRate(0.185, dayCounter));

    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));

    const Real v0 = 0.1;
    const Real rho = -0.5;
    const Real sigma = 1.0;
    const Real kappa = 4.0;
    const Real theta = 0.05;

    const ext::shared_ptr<HestonModel> model(ext::make_shared<HestonModel>(
        ext::make_shared<HestonProcess>(riskFreeTS, dividendTS, s0, v0, kappa, theta, sigma, rho)));

    const Real tol = 1e-6;
    const ext::shared_ptr<AnalyticPDFHestonEngine> pdfEngine(ext::make_shared<AnalyticPDFHestonEngine>(model, tol));

    const ext::shared_ptr<PricingEngine> analyticEngine(ext::make_shared<AnalyticHestonEngine>(model, 178));

    const Date maturityDate(5, July, 2014);
    const Time maturity = dayCounter.yearFraction(settlementDate, maturityDate);
    const ext::shared_ptr<Exercise> exercise(ext::make_shared<EuropeanExercise>(maturityDate));

    // 1. check a plain vanilla call option
    for (Real strike = 40; strike < 190; strike += 20)
    {
        const ext::shared_ptr<StrikedTypePayoff> vanillaPayoff(
            ext::make_shared<PlainVanillaPayoff>(Option::Call, strike));

        VanillaOption planVanillaOption(vanillaPayoff, exercise);

        planVanillaOption.setPricingEngine(pdfEngine);
        const Real calculated = planVanillaOption.NPV();

        planVanillaOption.setPricingEngine(analyticEngine);
        const Real expected = planVanillaOption.NPV();

        if (std::fabs(calculated - expected) > 3 * tol)
        {
            BOOST_FAIL("failed to reproduce plain vanilla european prices with"
                       " the analytic probability density engine"
                       << "\n    strike     : " << strike << "\n    expected   : " << expected
                       << "\n    calculated : " << calculated
                       << "\n    diff       : " << std::fabs(calculated - expected) << "\n    tol        ; " << tol);
        }
    }

    // 2. digital call option (approx. with a call spread)
    for (Real strike = 40; strike < 190; strike += 10)
    {
        VanillaOption digitalOption(ext::make_shared<CashOrNothingPayoff>(Option::Call, strike, 1.0), exercise);
        digitalOption.setPricingEngine(pdfEngine);
        const Real calculated = digitalOption.NPV();

        const Real eps = 0.01;
        VanillaOption longCall(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike - eps), exercise);
        longCall.setPricingEngine(analyticEngine);

        VanillaOption shortCall(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike + eps), exercise);
        shortCall.setPricingEngine(analyticEngine);

        const Real expected = (longCall.NPV() - shortCall.NPV()) / (2 * eps);
        if (std::fabs(calculated - expected) > tol)
        {
            BOOST_FAIL("failed to reproduce european digital prices with"
                       " the analytic probability density engine"
                       << "\n    strike     : " << strike << "\n    expected   : " << expected
                       << "\n    calculated : " << calculated
                       << "\n    diff       : " << std::fabs(calculated - expected) << "\n    tol        : " << tol);
        }

        const DiscountFactor d = riskFreeTS->discount(maturityDate);
        const Real expectedCDF = 1.0 - expected / d;
        const Real calculatedCDF = pdfEngine->cdf(strike, maturity);

        if (std::fabs(expectedCDF - calculatedCDF) > tol)
        {
            BOOST_FAIL("failed to reproduce cumulative distribution function"
                       << "\n    strike        : " << strike << "\n    expected CDF  : " << expectedCDF
                       << "\n    calculated CDF: " << calculatedCDF << "\n    diff          : "
                       << std::fabs(calculatedCDF - expectedCDF) << "\n    tol           : " << tol);
        }
    }
}

namespace
{
    // S^n, as a payoff struck at 0, which AnalyticPDFHestonEngine doesn't split at
    class PdfHestonPowerPayoff : public StrikedTypePayoff
    {
      public:
        explicit PdfHestonPowerPayoff(Real n) : StrikedTypePayoff(Option::Call, 0.0), n_(n) {}
        std::string name() const override { return "Power"; }
        Real operator()(Real price) const override { return std::pow(price, n_); }

      private:
        Real n_;
    };

    // a cash-or-nothing digital paying 1 at its strike too
    class PdfHestonInclusiveDigital : public StrikedTypePayoff
    {
      public:
        PdfHestonInclusiveDigital(Option::Type type, Real strike) : StrikedTypePayoff(type, strike) {}
        std::string name() const override { return "InclusiveCashOrNothing"; }
        Real operator()(Real price) const override
        {
            return (type_ == Option::Call ? price >= strike_ : price <= strike_) ? 1.0 : 0.0;
        }
    };

    // a call or a put the engine sees only through its values: struck at 0, so the engine neither splits at its kink
    // nor widens its body to it
    class PdfHestonOpaqueVanilla : public StrikedTypePayoff
    {
      public:
        PdfHestonOpaqueVanilla(Option::Type type, Real kink) : StrikedTypePayoff(type, 0.0), kink_(kink) {}
        std::string name() const override { return "OpaqueVanilla"; }
        Real operator()(Real price) const override
        {
            return std::max(type_ == Option::Call ? price - kink_ : kink_ - price, 0.0);
        }

      private:
        Real kink_;
    };
}

BOOST_AUTO_TEST_CASE(testAnalyticPDFHestonEngineReadsThePayoffInsideItsPieces)
{
    BOOST_TEST_MESSAGE("Testing that the analytic PDF Heston engine reads the payoff inside its pieces...");

    // The engine splits its integral at the strike and reads the payoff at S held strictly inside each piece, so a
    // digital paying at its strike and one that doesn't sample the same values and price the same, to the bit. Read
    // at a piece's end instead, S = F e^{log(K / F)} rounds to K at most of these strikes, and a cash-or-nothing
    // call loses its payment on that point.
    const Date settlementDate(5, January, 2014);
    Settings::instance().evaluationDate() = settlementDate;
    const DayCounter dayCounter = Actual365Fixed();
    const auto model = ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(
        Handle<YieldTermStructure>(flatRate(settlementDate, 0.07, dayCounter)),
        Handle<YieldTermStructure>(flatRate(settlementDate, 0.185, dayCounter)),
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), 0.1, 4.0, 0.05, 1.0, -0.5));
    const auto engine = ext::make_shared<AnalyticPDFHestonEngine>(model);
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(Date(5, July, 2014));

    for (Option::Type type : {Option::Call, Option::Put})
        for (Real strike = 40; strike < 190; strike += 20)
        {
            VanillaOption standard(ext::make_shared<CashOrNothingPayoff>(type, strike, 1.0), exercise);
            standard.setPricingEngine(engine);
            VanillaOption inclusive(ext::make_shared<PdfHestonInclusiveDigital>(type, strike), exercise);
            inclusive.setPricingEngine(engine);
            if (standard.NPV() != inclusive.NPV())
                BOOST_ERROR("a digital paying at its strike priced differently from one that does not"
                            << "\n    type       : " << type << "\n    strike     : " << strike << std::setprecision(17)
                            << "\n    not paying : " << standard.NPV() << "\n    paying     : " << inclusive.NPV());
        }
}

BOOST_AUTO_TEST_CASE(testAnalyticPDFHestonEngineWithHeavyTails)
{
    BOOST_TEST_MESSAGE("Testing the analytic PDF Heston engine where the tails are heavy...");

    // #387's rows: ten years, spot 100, r 3 %, q 1 %, v0 0.01, theta 0.04, sigma 0.3, rho 0.5. Until #387 the
    // engine's calls were 1.25e-2 low at kappa 1 and 1.96 to 1.98 low at kappa 0.01. At kappa 0.01 some of the
    // integrals, densities and tails, need more than the default budget of 10,000 evaluations, so the engine throws
    // there, naming the budget: the call needs 22,000 and the put 17,000. The case prices at 50,000, more than twice
    // what either needs, and checks the default's throw on the call, which needs more than twice the default, so a
    // build that rounds differently stays on the same side of both checks.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const Date maturity = today + Period(10, Years);
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);
    const DiscountFactor rD = rTS->discount(maturity);
    const Real F = s0->value() * qTS->discount(maturity) / rD;
    const Real eps = 1e-6;

    for (Real kappa : {1.0, 0.01})
    {
        const auto model =
            ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.01, kappa, 0.04, 0.3, 0.5));
        const auto reference = ext::make_shared<AnalyticHestonEngine>(model, 1e-13, 10000000);
        const auto engine = ext::make_shared<AnalyticPDFHestonEngine>(model, eps, kappa == 1.0 ? 10000 : 50000);
        const auto price =
            [&](const ext::shared_ptr<StrikedTypePayoff>& payoff, const ext::shared_ptr<PricingEngine>& pricer)
        {
            VanillaOption option(payoff, exercise);
            option.setPricingEngine(pricer);
            return option.NPV();
        };
        const auto call = [&](Real K)
        { return price(ext::make_shared<PlainVanillaPayoff>(Option::Call, K), reference); };

        for (Real K : kappa == 1.0 ? std::vector<Real>{80.0, 100.0, 120.0} : std::vector<Real>{100.0})
        {
            // a digital is minus the call's slope in K: central differences at h and h/2, Richardson-extrapolated
            const Real h = 1e-3 * K;
            const Real slope =
                (4.0 * (call(K + h / 2) - call(K - h / 2)) / h - (call(K + h) - call(K - h)) / (2 * h)) / 3;
            const Real c = call(K);
            const std::vector<std::pair<ext::shared_ptr<StrikedTypePayoff>, Real>> cases = {
                {ext::make_shared<PlainVanillaPayoff>(Option::Call, K), c},
                {ext::make_shared<PlainVanillaPayoff>(Option::Put, K), c - rD * (F - K)},
                {ext::make_shared<CashOrNothingPayoff>(Option::Call, K, 1.0), -slope},
                {ext::make_shared<CashOrNothingPayoff>(Option::Put, K, 1.0), rD + slope}};
            for (const auto& [payoff, expected] : cases)
            {
                const Real calculated = price(payoff, engine);
                if (std::fabs(calculated - expected) > eps)
                    BOOST_ERROR("failed to reproduce the price with the analytic PDF Heston engine"
                                << "\n    kappa      : " << kappa << "\n    payoff     : " << payoff->description()
                                << std::setprecision(12) << "\n    expected   : " << expected << "\n    calculated : "
                                << calculated << "\n    diff       : " << std::fabs(calculated - expected)
                                << "\n    tolerance  : " << eps);
            }
        }

        if (kappa == 0.01)
            BOOST_CHECK_EXCEPTION(price(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                        ext::make_shared<AnalyticPDFHestonEngine>(model)),
                                  Error, ExpectedErrorMessage("(gaussLobattoIntegrationOrder 10000)"));
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticPDFHestonEngineOnItsExpiryDate)
{
    BOOST_TEST_MESSAGE("Testing the analytic PDF Heston engine on its expiry date...");

    // Only where reference-date events count is an option expiring today alive. Its price is the payoff at the
    // forward, which today is the spot; the engine returned 0 there until #387.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    Settings::instance().includeReferenceDateEvents() = true;
    const DayCounter dc = Actual365Fixed();
    const auto model = ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(
        Handle<YieldTermStructure>(flatRate(today, 0.03, dc)), Handle<YieldTermStructure>(flatRate(today, 0.01, dc)),
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), 0.04, 1.0, 0.04, 0.5, -0.7));
    const auto engine = ext::make_shared<AnalyticPDFHestonEngine>(model);
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today);

    const std::vector<std::pair<ext::shared_ptr<StrikedTypePayoff>, Real>> cases = {
        {ext::make_shared<PlainVanillaPayoff>(Option::Call, 90.0), 10.0},
        {ext::make_shared<PlainVanillaPayoff>(Option::Put, 90.0), 0.0},
        {ext::make_shared<PlainVanillaPayoff>(Option::Put, 110.0), 10.0},
        {ext::make_shared<CashOrNothingPayoff>(Option::Call, 90.0, 1.0), 1.0},
        {ext::make_shared<CashOrNothingPayoff>(Option::Put, 90.0, 1.0), 0.0}};
    for (const auto& [payoff, expected] : cases)
    {
        VanillaOption option(payoff, exercise);
        option.setPricingEngine(engine);
        const Real calculated = option.NPV();
        if (std::fabs(calculated - expected) > 1e-12)
            BOOST_ERROR("failed to price an option on its expiry date with the analytic PDF Heston engine"
                        << "\n    payoff     : " << payoff->description() << "\n    expected   : " << expected
                        << "\n    calculated : " << calculated);
    }
}

BOOST_AUTO_TEST_CASE(testAnalyticPDFHestonEngineOnMomentsOfTheSpot)
{
    BOOST_TEST_MESSAGE("Testing the analytic PDF Heston engine on moments of the spot...");

    // A call struck at 0 is worth the spot less its dividends, and S^0.5 the discounted moment E[S^0.5], whose tails
    // aren't affine, so the engine extends its range by a Chernoff bound. E[S^3.5] is infinite, since the moments of
    // orders above 2.994 explode within ten years, and the engine refuses it (#387).
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const Real v0 = 0.01, kappa = 1.0, theta = 0.04, sigma = 0.3, rho = 0.5;
    const auto model =
        ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(rTS, qTS, s0, v0, kappa, theta, sigma, rho));
    const auto engine = ext::make_shared<AnalyticPDFHestonEngine>(model);
    const Date maturity = today + Period(10, Years);
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);
    const Time t = dc.yearFraction(today, maturity);
    const DiscountFactor rD = rTS->discount(maturity);
    const Real F = s0->value() * qTS->discount(maturity) / rD;
    const Real eps = 1e-6;

    // E[(S / F)^n] = psi(-i n), psi the characteristic function of log(S / F)
    const auto moment = [&](Real n)
    { return std::exp(std::real(detail::hestonLnChF(kappa, theta, sigma, rho, v0, std::complex<Real>(0.0, -n), t))); };
    const std::vector<std::pair<ext::shared_ptr<StrikedTypePayoff>, Real>> cases = {
        {ext::make_shared<PlainVanillaPayoff>(Option::Call, 0.0), rD * F},
        {ext::make_shared<PlainVanillaPayoff>(Option::Put, 0.0), 0.0},
        {ext::make_shared<PdfHestonPowerPayoff>(0.5), rD * std::sqrt(F) * moment(0.5)}};
    for (const auto& [payoff, expected] : cases)
    {
        VanillaOption option(payoff, exercise);
        option.setPricingEngine(engine);
        const Real calculated = option.NPV();
        if (std::fabs(calculated - expected) > eps)
            BOOST_ERROR("failed to reproduce a moment of the spot with the analytic PDF Heston engine"
                        << "\n    payoff     : " << payoff->description() << std::setprecision(12)
                        << "\n    expected   : " << expected << "\n    calculated : " << calculated
                        << "\n    diff       : " << std::fabs(calculated - expected) << "\n    tolerance  : " << eps);
    }

    VanillaOption exploding(ext::make_shared<PdfHestonPowerPayoff>(3.5), exercise);
    exploding.setPricingEngine(engine);
    BOOST_CHECK_EXCEPTION(exploding.NPV(), Error, ExpectedErrorMessage("] is infinite"));
}

BOOST_AUTO_TEST_CASE(testAnalyticPDFHestonEngineNearUnitCorrelation)
{
    BOOST_TEST_MESSAGE("Testing the analytic PDF Heston engine near a correlation of -1 or 1...");

    // X = log(S_T / F_T) = (rho / sigma) (v_T - v_0 - kappa theta T) + (rho kappa / sigma - 1/2) I
    // + sqrt(1 - rho^2) int sqrt(v) dZ, I = int v. So at rho = -1 X is at most y_b = -rho (v_0 + kappa theta T) /
    // sigma, and near rho = -1 its density falls to 0 within a sliver above y_b; near rho = 1, below it, where kappa >=
    // sigma / 2 or the expiry is short. A Gauss-Lobatto rule whose samples all fall past the sliver integrates 0 and
    // accepts it, so the engine splits its body at y_b and halves each side toward it (#387). Spot 100, r 3 %, q 1 %,
    // v0 = theta = 0.04; calls where rho < 0 and puts where rho > 0, struck at F e^{f y_b}. Until #387 the engine threw
    // on the first three rows and was 8.2e-4 and 3.8e-6 off on the last two. Each row is priced within 1.3e-9 of 0 if a
    // part of that treatment is changed:
    // - five years, rho -0.999, f 1: the sliver's side halved only to the bulk side's scale, sqrt(1 - rho^2) sqrt(V);
    // - seven days, kappa 0.5, sigma 2, rho 0.999, f 0.5: the split made only where rho < 0 or rho kappa >= sigma / 2;
    // - ten years, rho -1, f 0.9, a call seen only through its values: each side halved at most 4 times, not 8;
    // - seven days, kappa 4, rho 0.99, f 1: the sliver's side halved only to 64 times its scale, not 16;
    // - thirty years, sigma 0.3, rho 0.999, f 0.9, a put seen only through its values: the bulk's side likewise.
    // Without the halvings all but the second fail, and without the split all five. The body's ends, held to where
    // X's mass beyond is below e^-46, aren't pinned by a row: where they matter, as for a one-year put at kappa 4,
    // sigma 2, rho 1 and f 0.5, they bring the evaluations a density needs from 10,001-15,000 to 9,001-10,000, too
    // close to the default order to test.
    const Date today(18, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.03, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.01, dc));
    const Handle<Quote> s0(ext::make_shared<SimpleQuote>(100.0));
    const Real eps = 1e-6;
    struct Row
    {
        Period maturity;
        Real kappa, sigma, rho, f;
        bool opaque;
    };
    const std::vector<Row> rows = {{Period(5, Years), 0.5, 1.0, -0.999, 1.0, false},
                                   {Period(7, Days), 0.5, 2.0, 0.999, 0.5, false},
                                   {Period(10, Years), 0.5, 1.0, -1.0, 0.9, true},
                                   {Period(7, Days), 4.0, 1.0, 0.99, 1.0, false},
                                   {Period(30, Years), 0.5, 0.3, 0.999, 0.9, true}};
    for (const Row& row : rows)
    {
        const auto model = ext::make_shared<HestonModel>(
            ext::make_shared<HestonProcess>(rTS, qTS, s0, 0.04, row.kappa, 0.04, row.sigma, row.rho));
        const Date maturity = today + row.maturity;
        const Time t = dc.yearFraction(today, maturity);
        const Real F = s0->value() * qTS->discount(maturity) / rTS->discount(maturity);
        const Real yb = -row.rho * (0.04 + row.kappa * 0.04 * t) / row.sigma;
        const Real K = F * std::exp(row.f * yb);
        const Option::Type type = row.rho < 0.0 ? Option::Call : Option::Put;
        const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);

        VanillaOption reference(ext::make_shared<PlainVanillaPayoff>(type, K), exercise);
        reference.setPricingEngine(ext::make_shared<AnalyticHestonEngine>(model, 1e-13, 10000000));
        const Real expected = reference.NPV();

        const ext::shared_ptr<StrikedTypePayoff> payoff =
            row.opaque ? ext::shared_ptr<StrikedTypePayoff>(ext::make_shared<PdfHestonOpaqueVanilla>(type, K)) :
                         ext::shared_ptr<StrikedTypePayoff>(ext::make_shared<PlainVanillaPayoff>(type, K));
        VanillaOption option(payoff, exercise);
        option.setPricingEngine(ext::make_shared<AnalyticPDFHestonEngine>(model));
        Real calculated = Null<Real>();
        std::string failure;
        try
        {
            calculated = option.NPV();
        }
        catch (std::exception& e)
        {
            failure = e.what();
        }
        if (!failure.empty())
            BOOST_ERROR("failed to price an option near a correlation of -1 or 1 with the analytic PDF Heston engine"
                        << "\n    maturity   : " << row.maturity << "\n    kappa      : " << row.kappa
                        << "\n    sigma      : " << row.sigma << "\n    rho        : " << row.rho
                        << "\n    type       : " << type << "\n    strike     : " << K
                        << "\n    payoff     : " << (row.opaque ? "seen only through its values" : "striked")
                        << "\n    error      : " << failure);
        else if (std::fabs(calculated - expected) > eps)
            BOOST_ERROR(
                "failed to reproduce the price near a correlation of -1 or 1 with the analytic PDF Heston engine"
                << "\n    maturity   : " << row.maturity << "\n    kappa      : " << row.kappa
                << "\n    sigma      : " << row.sigma << "\n    rho        : " << row.rho
                << "\n    type       : " << type << "\n    strike     : " << K
                << "\n    payoff     : " << (row.opaque ? "seen only through its values" : "striked")
                << std::setprecision(12) << "\n    expected   : " << expected << "\n    calculated : " << calculated
                << "\n    diff       : " << std::fabs(calculated - expected) << "\n    tolerance  : " << eps);
    }
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
