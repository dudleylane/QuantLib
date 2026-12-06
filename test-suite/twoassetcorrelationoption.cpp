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
#include <ql/instruments/twoassetcorrelationoption.hpp>
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/exotic/analytictwoassetcorrelationengine.hpp>
#include <ql/quotes/simplequote.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancesurface.hpp>
#include <ql/time/calendars/nullcalendar.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/utilities/dataformatters.hpp>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(TwoAssetCorrelationOptionTests)

BOOST_AUTO_TEST_CASE(testAnalyticEngine)
{
    BOOST_TEST_MESSAGE("Testing analytic engine for two-asset correlation option...");

    Date today = Settings::instance().evaluationDate();
    DayCounter dc = Actual360();

    Option::Type type = Option::Call;
    Real strike1 = 50.0;
    Real strike2 = 70.0;
    Date exDate = today + 180;

    ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(exDate);

    TwoAssetCorrelationOption option(type, strike1, strike2, exercise);

    Handle<Quote> underlying1(ext::make_shared<SimpleQuote>(52.0));
    Handle<Quote> underlying2(ext::make_shared<SimpleQuote>(65.0));
    Handle<YieldTermStructure> dividendTS1(flatRate(today, 0.0, dc));
    Handle<YieldTermStructure> dividendTS2(flatRate(today, 0.0, dc));
    Handle<YieldTermStructure> riskFreeTS(flatRate(today, 0.1, dc));
    Handle<BlackVolTermStructure> blackVolTS1(flatVol(today, 0.2, dc));
    Handle<BlackVolTermStructure> blackVolTS2(flatVol(today, 0.3, dc));
    Handle<Quote> correlation(ext::make_shared<SimpleQuote>(0.75));

    ext::shared_ptr<BlackScholesMertonProcess> process1 =
        ext::make_shared<BlackScholesMertonProcess>(underlying1, dividendTS1, riskFreeTS, blackVolTS1);

    ext::shared_ptr<BlackScholesMertonProcess> process2 =
        ext::make_shared<BlackScholesMertonProcess>(underlying2, dividendTS2, riskFreeTS, blackVolTS2);

    option.setPricingEngine(ext::make_shared<AnalyticTwoAssetCorrelationEngine>(process1, process2, correlation));

    Real calculated = option.NPV();
    Real expected = 4.7073;
    Real error = std::fabs(calculated - expected);
    Real tolerance = 1e-4;
    if (error > tolerance)
        BOOST_ERROR("Failed to reproduce holder-extensible option value" << "\n    expected:   " << expected
                                                                         << "\n    calculated: " << calculated
                                                                         << "\n    error:      " << error);
}

BOOST_AUTO_TEST_CASE(testAgainstDefinition)
{
    BOOST_TEST_MESSAGE("Testing two-asset correlation options against their definition...");

    const Date today(7, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    // Values from the definition, integrated in mpmath at 40 digits over the first asset's normal: where it ends past
    // its strike, the second asset's conditional Black-Scholes value. With Drezner's six-decimal bivariate normal, the
    // engine missed them by 2.4e-7 to 1.3e-5.
    const struct
    {
        Option::Type type;
        Real s1, s2, strike1, strike2;
        Rate r, q1, q2;
        Volatility vol1, vol2;
        Real rho;
        Integer days;
        Real value;
    } cases[] = {{Option::Call, 100, 100, 95, 105, 0.05, 0.01, 0.02, 0.2, 0.3, 0.5, 365, 9.569572037467},
                 {Option::Put, 100, 100, 105, 95, 0.05, 0.01, 0.02, 0.2, 0.3, -0.5, 365, 2.328588798723},
                 {Option::Call, 52, 65, 50, 70, 0.10, 0.0, 0.0, 0.2, 0.3, 0.75, 182, 4.696339492015},
                 {Option::Put, 100, 110, 90, 120, 0.01, 0.05, 0.04, 0.35, 0.15, 0.9, 730, 17.00428278003}};

    for (const auto& c : cases)
    {
        const Handle<YieldTermStructure> rTS(flatRate(today, c.r, dc));
        const auto process1 = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(c.s1)), Handle<YieldTermStructure>(flatRate(today, c.q1, dc)),
            rTS, Handle<BlackVolTermStructure>(flatVol(today, c.vol1, dc)));
        const auto process2 = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(c.s2)), Handle<YieldTermStructure>(flatRate(today, c.q2, dc)),
            rTS, Handle<BlackVolTermStructure>(flatVol(today, c.vol2, dc)));
        TwoAssetCorrelationOption option(c.type, c.strike1, c.strike2,
                                         ext::make_shared<EuropeanExercise>(today + c.days));
        option.setPricingEngine(ext::make_shared<AnalyticTwoAssetCorrelationEngine>(
            process1, process2, Handle<Quote>(ext::make_shared<SimpleQuote>(c.rho))));

        BOOST_TEST_CONTEXT(c.type << " with spots " << c.s1 << " and " << c.s2 << ", strikes " << c.strike1 << " and "
                                  << c.strike2 << ", correlation " << c.rho)
        {
            BOOST_CHECK_SMALL(option.NPV() - c.value, 1.0e-10);
        }
    }
}


BOOST_AUTO_TEST_CASE(testEachVolatilityAtItsOwnStrike)
{
    BOOST_TEST_MESSAGE("Testing two-asset correlation options with each volatility at its own strike...");

    // The engine read both volatilities at the payoff's strike X1, so on a skew the second asset's was the one for the
    // first asset's strike (#525). At zero correlation the price is N(y1), or N(-y1) for a put, times the second
    // asset's vanilla price at X2, which takes the volatility for X2: with the second volatility read at X1, the
    // options below with X1 != X2 were 3.3 % to 29 % off it. At any correlation the price is the one on two flat
    // volatilities, each the skew's at its own asset's strike.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date expiry = today + 365;

    // a skew, 23 % at 70 and 17 % at 130, the same at each date
    const std::vector<Real> strikes = {70.0, 80.0, 90.0, 100.0, 110.0, 120.0, 130.0};
    const std::vector<Date> dates = {today + 180, today + 365, today + 730};
    Matrix vols(strikes.size(), dates.size());
    for (Size i = 0; i < strikes.size(); ++i)
        for (Size j = 0; j < dates.size(); ++j)
            vols[i][j] = 0.20 - 0.10 * (strikes[i] - 100.0) / 100.0;
    const auto skew = ext::make_shared<BlackVarianceSurface>(today, NullCalendar(), dates, strikes, vols, dc);

    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.05, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.02, dc));
    const auto process = [&](const ext::shared_ptr<BlackVolTermStructure>& vol)
    { return ext::make_shared<BlackScholesMertonProcess>(spot, qTS, rTS, Handle<BlackVolTermStructure>(vol)); };
    const auto onSkew = process(skew);

    const Time T = dc.yearFraction(today, expiry);
    const DiscountFactor discount = rTS->discount(expiry);
    const Real forward = spot->value() * qTS->discount(expiry) / discount;
    const CumulativeNormalDistribution N;

    const std::pair<Real, Real> strikePairs[] = {{90.0, 110.0}, {110.0, 90.0}, {100.0, 120.0}, {105.0, 105.0}};
    for (Option::Type type : {Option::Call, Option::Put})
    {
        for (const auto& [strike1, strike2] : strikePairs)
        {
            BOOST_TEST_CONTEXT(type << " with strikes " << strike1 << " and " << strike2)
            {
                const Volatility vol1 = skew->blackVol(expiry, strike1);
                const Volatility vol2 = skew->blackVol(expiry, strike2);
                TwoAssetCorrelationOption option(type, strike1, strike2, ext::make_shared<EuropeanExercise>(expiry));

                // at zero correlation, against N(+-y1) times Black's price of the second asset at X2
                option.setPricingEngine(ext::make_shared<AnalyticTwoAssetCorrelationEngine>(
                    onSkew, onSkew, Handle<Quote>(ext::make_shared<SimpleQuote>(0.0))));
                const Real y1 = (std::log(forward / strike1) - vol1 * vol1 * T / 2.0) / (vol1 * std::sqrt(T));
                const Real expected = N(type == Option::Call ? y1 : -y1) *
                                      blackFormula(type, strike2, forward, vol2 * std::sqrt(T), discount);
                BOOST_CHECK_SMALL(option.NPV() / expected - 1.0, 1.0e-12);

                // at any correlation, the price on two flat volatilities, each the skew's at its own asset's strike
                for (Real rho : {-0.5, 0.0, 0.5})
                {
                    BOOST_TEST_CONTEXT("correlation " << rho)
                    {
                        const Handle<Quote> correlation(ext::make_shared<SimpleQuote>(rho));
                        option.setPricingEngine(
                            ext::make_shared<AnalyticTwoAssetCorrelationEngine>(onSkew, onSkew, correlation));
                        const Real onTheSkew = option.NPV();
                        option.setPricingEngine(ext::make_shared<AnalyticTwoAssetCorrelationEngine>(
                            process(flatVol(today, vol1, dc)), process(flatVol(today, vol2, dc)), correlation));
                        BOOST_CHECK_EQUAL(onTheSkew, option.NPV());
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
