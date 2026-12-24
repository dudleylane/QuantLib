/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2013 Gary Kennedy
 Copyright (C) 2015, 2024 Peter Caspers
 Copyright (C) 2017 Klaus Spanderen
 Copyright (C) 2020 Marcin Rybacki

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
#include <ql/pricingengines/blackcalculator.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/blackformulatemplate.hpp>
#include <cmath>
#include <iomanip>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(BlackFormulaTests)

BOOST_AUTO_TEST_CASE(testBachelierImpliedVol)
{

    BOOST_TEST_MESSAGE("Testing Bachelier implied vol...");

    Real forward = 1.0;
    Real bpvol = 0.01;
    Real tte = 10.0;
    Real stdDev = bpvol * std::sqrt(tte);
    Option::Type optionType = Option::Call;
    Real discount = 0.95;

    Real d[] = {-3.0, -2.0, -1.0, -0.5, 0.0, 0.5, 1.0, 2.0, 3.0};
    for (Real i : d)
    {


        Real strike = forward - i * bpvol * std::sqrt(tte);

        Real callPrem = bachelierBlackFormula(optionType, strike, forward, stdDev, discount);

        Real impliedBpVol = bachelierBlackFormulaImpliedVolChoi(optionType, strike, forward, tte, callPrem, discount);

        if (std::fabs(bpvol - impliedBpVol) > 1.0e-12)
        {
            BOOST_ERROR("Failed, expected " << bpvol << " realised " << impliedBpVol);
        }

        Real impliedBpVolExact = bachelierBlackFormulaImpliedVol(optionType, strike, forward, tte, callPrem, discount);

        if (std::fabs(bpvol - impliedBpVolExact) > 1.0e-15)
        {
            BOOST_ERROR("Failed, expected " << bpvol << " realised " << impliedBpVolExact);
        }
    }
}

BOOST_AUTO_TEST_CASE(testChambersImpliedVol)
{

    BOOST_TEST_MESSAGE("Testing Chambers-Nawalkha implied vol approximation...");

    Option::Type types[] = {Option::Call, Option::Put};
    Real displacements[] = {0.0000, 0.0010, 0.0050, 0.0100, 0.0200};
    Real forwards[] = {-0.0010, 0.0000, 0.0050, 0.0100, 0.0200, 0.0500};
    Real strikes[] = {-0.0100, -0.0050, -0.0010, 0.0000, 0.0010, 0.0050, 0.0100, 0.0200, 0.0500, 0.1000};
    Real stdDevs[] = {0.10, 0.15, 0.20, 0.30, 0.50, 0.60, 0.70, 0.80, 1.00, 1.50, 2.00};
    Real discounts[] = {1.00, 0.95, 0.80, 1.10};

    Real tol = 5.0E-4;

    for (auto& type : types)
    {
        for (Real& displacement : displacements)
        {
            for (Real& forward : forwards)
            {
                for (Real& strike : strikes)
                {
                    for (Real& stdDev : stdDevs)
                    {
                        for (Real& discount : discounts)
                        {
                            if (forward + displacement > 0.0 && strike + displacement > 0.0)
                            {
                                Real premium = blackFormula(type, strike, forward, stdDev, discount, displacement);
                                Real atmPremium = blackFormula(type, forward, forward, stdDev, discount, displacement);
                                Real iStdDev = blackFormulaImpliedStdDevChambers(type, strike, forward, premium,
                                                                                 atmPremium, discount, displacement);
                                Real moneyness = (strike + displacement) / (forward + displacement);
                                if (moneyness > 1.0)
                                    moneyness = 1.0 / moneyness;
                                Real error = (iStdDev - stdDev) / stdDev * moneyness;
                                if (error > tol)
                                    BOOST_ERROR("Failed to verify Chambers-Nawalkha "
                                                "approximation for "
                                                << type << " displacement=" << displacement << " forward=" << forward
                                                << " strike=" << strike << " discount=" << discount
                                                << " stddev=" << stdDev << " result=" << iStdDev
                                                << " exceeds maximum error tolerance");
                            }
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testRadoicicStefanicaImpliedVol)
{

    BOOST_TEST_MESSAGE("Testing Radoicic-Stefanica implied vol approximation...");

    const Time T = 1.7;
    const Rate r = 0.1;
    const DiscountFactor df = std::exp(-r * T);

    const Real forward = 100;

    const Volatility vol = 0.3;
    const Real stdDev = vol * std::sqrt(T);

    const Option::Type types[] = {Option::Call, Option::Put};
    const Real strikes[] = {50, 60, 70, 80, 90, 100, 110, 125, 150, 200, 300};

    const Real tol = 0.02;

    for (Real strike : strikes)
    {
        for (auto type : types)
        {
            const ext::shared_ptr<PlainVanillaPayoff> payoff(ext::make_shared<PlainVanillaPayoff>(type, strike));

            const Real marketValue = blackFormula(payoff, forward, stdDev, df);

            const Real estVol =
                blackFormulaImpliedStdDevApproximationRS(payoff, forward, marketValue, df) / std::sqrt(T);

            const Real error = std::fabs(estVol - vol);
            if (error > tol)
            {
                BOOST_ERROR("Failed to verify Radoicic-Stefanica"
                            "approximation for "
                            << type << "\n forward     :" << forward << "\n strike      :" << strike
                            << "\n discount    :" << df << "\n implied vol :" << vol << "\n result      :" << estVol
                            << "\n error       :" << error << "\n tolerance   :" << tol);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testRadoicicStefanicaLowerBound)
{

    BOOST_TEST_MESSAGE("Testing Radoicic-Stefanica lower bound...");

    // testing lower bound plot figure 3.1 from
    // "Tighter Bounds for Implied Volatility",
    // J. Gatheral, I. Matic, R. Radoicic, D. Stefanica
    // https://papers.ssrn.com/sol3/papers.cfm?abstract_id=2922742

    const Real forward = 1.0;
    const Real k = 1.2;

    for (Real s = 0.17; s < 2.9; s += 0.01)
    {
        const Real strike = std::exp(k) * forward;
        const Real c = blackFormula(Option::Call, strike, forward, s);
        const Real estimate = blackFormulaImpliedStdDevApproximationRS(Option::Call, strike, forward, c);

        const Real error = s - estimate;
        if (std::isnan(estimate) || std::fabs(error) > 0.05)
        {
            BOOST_ERROR("Failed to lower bound Radoicic-Stefanica"
                        "approximation for "
                        << "\n forward     :" << forward << "\n strike      :" << k << "\n stdDev      :" << s
                        << "\n result      :" << estimate << "\n error       :" << error);
        }

        if (c > 1e-6 && error < 0.0)
        {
            BOOST_ERROR("Failed to verify Radoicic-Stefanica is lower bound"
                        << "\n forward     :" << forward << "\n strike      :" << k << "\n stdDev      :" << s
                        << "\n result      :" << estimate << "\n error       :" << error);
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedVolAdaptiveSuccessiveOverRelaxation)
{
    BOOST_TEST_MESSAGE("Testing implied volatility calculation via "
                       "adaptive successive over-relaxation...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(12, July, 2017);
    Settings::instance().evaluationDate() = today;

    const Date exerciseDate = today + Period(15, Months);
    const Time exerciseTime = dc.yearFraction(today, exerciseDate);

    const ext::shared_ptr<YieldTermStructure> rTS = flatRate(0.10, dc);
    const ext::shared_ptr<YieldTermStructure> qTS = flatRate(0.06, dc);

    const DiscountFactor df = rTS->discount(exerciseDate);

    const Volatility vol = 0.20;
    const Real stdDev = vol * std::sqrt(exerciseTime);

    const Real s0 = 100;
    const Real forward = s0 * qTS->discount(exerciseDate) / df;

    const Option::Type types[] = {Option::Call, Option::Put};
    const Real strikes[] = {50, 60, 70, 80, 90, 100, 110, 125, 150, 200};
    const Real displacements[] = {0, 25, 50, 100};

    const Real tol = 1e-8;

    for (Real strike : strikes)
    {
        for (auto type : types)
        {
            const ext::shared_ptr<PlainVanillaPayoff> payoff(ext::make_shared<PlainVanillaPayoff>(type, strike));

            for (Real displacement : displacements)
            {

                const Real marketValue = blackFormula(payoff, forward, stdDev, df, displacement);

                const Real impliedStdDev = blackFormulaImpliedStdDevLiRS(payoff, forward, marketValue, df, displacement,
                                                                         Null<Real>(), 1.0, tol, 100);

                const Real error = std::fabs(impliedStdDev - stdDev);
                if (error > 10 * tol)
                {
                    BOOST_ERROR("Failed to calculated implied volatility"
                                " with adaptive successive over-relaxation"
                                << "\n forward     :" << forward << "\n strike      :" << strike << "\n stdDev      :"
                                << stdDev << "\n displacement:" << displacement << "\n result      :" << impliedStdDev
                                << "\n error       :" << error << "\n tolerance   :" << tol);
                }
            }
        }
    }
}

void assertBlackFormulaForwardDerivative(Option::Type optionType, const std::vector<Real>& strikes, Real bpvol)
{
    Real forward = 1.0;
    Real tte = 10.0;
    Real stdDev = bpvol * std::sqrt(tte);
    Real discount = 0.95;
    Real displacement = 0.01;
    Real bump = 0.0001;
    Real epsilon = 1.e-10;
    std::string type = optionType == Option::Call ? "Call" : "Put";

    for (Real strike : strikes)
    {
        Real delta = blackFormulaForwardDerivative(optionType, strike, forward, stdDev, discount, displacement);
        Real bumpedDelta =
            blackFormulaForwardDerivative(optionType, strike, forward + bump, stdDev, discount, displacement);

        Real basePremium = blackFormula(optionType, strike, forward, stdDev, discount, displacement);
        Real bumpedPremium = blackFormula(optionType, strike, forward + bump, stdDev, discount, displacement);
        Real deltaApprox = (bumpedPremium - basePremium) / bump;

        /*! Based on the Mean Value Theorem, the below inequality
            should hold for any function that is monotonic in the
            area of the bump.
         */
        bool success = (std::max(delta, bumpedDelta) + epsilon > deltaApprox) &&
                       (deltaApprox > std::min(delta, bumpedDelta) - epsilon);

        if (!success)
        {
            BOOST_ERROR("Failed to calculate the derivative of the"
                        " Black formula w.r.t. forward"
                        << "\n option type       :" << type << "\n forward           :" << forward
                        << "\n strike            :" << strike << "\n stdDev            :" << stdDev
                        << "\n displacement      :" << displacement << "\n analytical delta  :" << delta
                        << "\n approximated delta:" << deltaApprox);
        }
    }
}

BOOST_AUTO_TEST_CASE(testBlackFormulaForwardDerivative)
{

    BOOST_TEST_MESSAGE("Testing forward derivative of the Black formula...");

    std::vector<Real> strikes;
    strikes.push_back(0.1);
    strikes.push_back(0.5);
    strikes.push_back(1.0);
    strikes.push_back(2.0);
    strikes.push_back(3.0);
    const Real vol = 0.1;
    assertBlackFormulaForwardDerivative(Option::Call, strikes, vol);
    assertBlackFormulaForwardDerivative(Option::Put, strikes, vol);
}

BOOST_AUTO_TEST_CASE(testBlackFormulaForwardDerivativeWithZeroStrike)
{

    BOOST_TEST_MESSAGE("Testing forward derivative of the Black formula "
                       "with zero strike...");

    std::vector<Real> strikes;
    strikes.push_back(0.0);
    const Real vol = 0.1;
    assertBlackFormulaForwardDerivative(Option::Call, strikes, vol);
    assertBlackFormulaForwardDerivative(Option::Put, strikes, vol);
}

BOOST_AUTO_TEST_CASE(testBlackFormulaForwardDerivativeWithZeroVolatility)
{

    BOOST_TEST_MESSAGE("Testing forward derivative of the Black formula "
                       "with zero volatility...");

    std::vector<Real> strikes;
    strikes.push_back(0.1);
    strikes.push_back(0.5);
    strikes.push_back(1.0);
    strikes.push_back(2.0);
    strikes.push_back(3.0);
    const Real vol = 0.0;
    assertBlackFormulaForwardDerivative(Option::Call, strikes, vol);
    assertBlackFormulaForwardDerivative(Option::Put, strikes, vol);
}

void assertBachelierBlackFormulaForwardDerivative(Option::Type optionType, const std::vector<Real>& strikes, Real bpvol)
{
    Real forward = 1.0;
    Real tte = 10.0;
    Real stdDev = bpvol * std::sqrt(tte);
    Real discount = 0.95;
    Real bump = 0.0001;
    Real epsilon = 1.e-10;
    std::string type = optionType == Option::Call ? "Call" : "Put";

    for (Real strike : strikes)
    {
        Real delta = bachelierBlackFormulaForwardDerivative(optionType, strike, forward, stdDev, discount);
        Real bumpedDelta = bachelierBlackFormulaForwardDerivative(optionType, strike, forward + bump, stdDev, discount);

        Real basePremium = bachelierBlackFormula(optionType, strike, forward, stdDev, discount);
        Real bumpedPremium = bachelierBlackFormula(optionType, strike, forward + bump, stdDev, discount);
        Real deltaApprox = (bumpedPremium - basePremium) / bump;

        /*! Based on the Mean Value Theorem, the below inequality
            should hold for any function that is monotonic in the
            area of the bump.
         */
        bool success = (std::max(delta, bumpedDelta) + epsilon > deltaApprox) &&
                       (deltaApprox > std::min(delta, bumpedDelta) - epsilon);

        if (!success)
        {
            BOOST_ERROR("Failed to calculate the derivative of the"
                        " Bachelier Black formula w.r.t. forward"
                        << "\n option type       :" << type << "\n forward           :" << forward
                        << "\n strike            :" << strike << "\n stdDev            :" << stdDev
                        << "\n analytical delta  :" << delta << "\n approximated delta:" << deltaApprox);
        }
    }
}

BOOST_AUTO_TEST_CASE(testBachelierBlackFormulaForwardDerivative)
{

    BOOST_TEST_MESSAGE("Testing forward derivative of the "
                       "Bachelier Black formula...");

    std::vector<Real> strikes;
    strikes.push_back(-3.0);
    strikes.push_back(-2.0);
    strikes.push_back(-1.0);
    strikes.push_back(-0.5);
    strikes.push_back(0.0);
    strikes.push_back(0.5);
    strikes.push_back(1.0);
    strikes.push_back(2.0);
    strikes.push_back(3.0);
    const Real vol = 0.001;
    assertBachelierBlackFormulaForwardDerivative(Option::Call, strikes, vol);
    assertBachelierBlackFormulaForwardDerivative(Option::Put, strikes, vol);
}

BOOST_AUTO_TEST_CASE(testBachelierBlackFormulaForwardDerivativeWithZeroVolatility)
{

    BOOST_TEST_MESSAGE("Testing forward derivative of the Bachelier Black formula "
                       "with zero volatility...");

    std::vector<Real> strikes;
    strikes.push_back(-3.0);
    strikes.push_back(-2.0);
    strikes.push_back(-1.0);
    strikes.push_back(-0.5);
    strikes.push_back(0.0);
    strikes.push_back(0.5);
    strikes.push_back(1.0);
    strikes.push_back(2.0);
    strikes.push_back(3.0);
    const Real vol = 0.0;
    assertBachelierBlackFormulaForwardDerivative(Option::Call, strikes, vol);
    assertBachelierBlackFormulaForwardDerivative(Option::Put, strikes, vol);
}

BOOST_AUTO_TEST_CASE(testDeepInTheMoneyPricesAreNotBelowIntrinsic)
{
    BOOST_TEST_MESSAGE("Testing that deep in-the-money Black and Bachelier prices are not below intrinsic...");

    struct Case
    {
        Option::Type type;
        Real strike, forward;
    };
    const Case cases[] = {{Option::Call, 50.0, 100.0}, {Option::Put, 100.0, 50.0},     {Option::Call, 0.03, 0.05},
                          {Option::Put, 0.05, 0.03},   {Option::Call, 1000.0, 1234.5}, {Option::Put, 1234.5, 1000.0}};

    for (const Case& c : cases)
    {
        const Real moneyness = Integer(c.type) * (c.forward - c.strike);
        for (Real discount : {1.0, 0.97})
        {
            const Real intrinsic = discount * moneyness;

            // With both d1 and d2 above 20 in the first, and (forward - strike) / stdDev at 20 in the second.
            const Real black = blackFormula(c.type, c.strike, c.forward, 0.01, discount);
            const Real bachelier = bachelierBlackFormula(c.type, c.strike, c.forward, moneyness / 20.0, discount);
            BOOST_TEST_CONTEXT("strike " << c.strike << ", forward " << c.forward << ", discount " << discount)
            {
                BOOST_CHECK_MESSAGE(black >= intrinsic, "Black is below intrinsic by " << intrinsic - black);
                BOOST_CHECK_MESSAGE(bachelier >= intrinsic,
                                    "Bachelier is below intrinsic by " << intrinsic - bachelier);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testItmProbabilitiesWithZeroVolatility)
{
    BOOST_TEST_MESSAGE("Testing in-the-money probabilities with zero volatility...");

    // Without variance these are the limits of the formulas: 1 in the money and 0 out of it.
    struct Case
    {
        Option::Type type;
        Real strike, forward, displacement;
    };
    const Case cases[] = {{Option::Call, 0.03, 0.05, 0.0},   {Option::Call, 0.05, 0.03, 0.0},
                          {Option::Put, 0.03, 0.05, 0.0},    {Option::Put, 0.05, 0.03, 0.0},
                          {Option::Call, 90.0, 100.0, 0.0},  {Option::Put, 90.0, 100.0, 0.0},
                          {Option::Call, -0.01, 0.01, 0.02}, {Option::Put, -0.01, 0.01, 0.02}};

    const Real tinyStdDev = 1.0e-8;
    const Real tolerance = 1.0e-12;
    for (const Case& c : cases)
    {
        const Real expected = Integer(c.type) * (c.forward - c.strike) > 0.0 ? 1.0 : 0.0;
        BOOST_TEST_CONTEXT("type " << c.type << ", strike " << c.strike << ", forward " << c.forward)
        {
            BOOST_CHECK_SMALL(
                blackFormulaCashItmProbability(c.type, c.strike, c.forward, 0.0, c.displacement) - expected, tolerance);
            BOOST_CHECK_SMALL(blackFormulaAssetItmProbability(c.type, c.strike, c.forward, 0.0, c.displacement) -
                                  expected,
                              tolerance);
            BOOST_CHECK_SMALL(bachelierBlackFormulaAssetItmProbability(c.type, c.strike, c.forward, 0.0) - expected,
                              tolerance);

            BOOST_CHECK_SMALL(blackFormulaCashItmProbability(c.type, c.strike, c.forward, tinyStdDev, c.displacement) -
                                  expected,
                              tolerance);
            BOOST_CHECK_SMALL(blackFormulaAssetItmProbability(c.type, c.strike, c.forward, tinyStdDev, c.displacement) -
                                  expected,
                              tolerance);
            BOOST_CHECK_SMALL(bachelierBlackFormulaAssetItmProbability(c.type, c.strike, c.forward, tinyStdDev) -
                                  expected,
                              tolerance);
        }
    }

    // On the strike, all three take it as out of the money.
    for (auto type : {Option::Call, Option::Put})
    {
        BOOST_CHECK_EQUAL(blackFormulaCashItmProbability(type, 0.05, 0.05, 0.0), 0.0);
        BOOST_CHECK_EQUAL(blackFormulaAssetItmProbability(type, 0.05, 0.05, 0.0), 0.0);
        BOOST_CHECK_EQUAL(bachelierBlackFormulaAssetItmProbability(type, 0.05, 0.05, 0.0), 0.0);
    }
}

BOOST_AUTO_TEST_CASE(testBachelierImpliedVolAtIntrinsic)
{
    BOOST_TEST_MESSAGE("Testing Bachelier implied volatility for prices at intrinsic value...");

    // Far enough in the money, a price is its intrinsic value up to rounding, to either side of it.
    const Real tte = 0.01;
    const Real vol = 1.0e-5;

    for (Real forward : {-0.01, 0.005, 0.05, 1.0})
    {
        for (Real offset : {0.01, 0.03, 0.07})
        {
            for (auto type : {Option::Call, Option::Put})
            {
                const Real strike = (type == Option::Call) ? forward - offset : forward + offset;
                const Real intrinsic = Integer(type) * (forward - strike);

                for (Real discount : {1.0, 0.95, 0.5})
                {
                    BOOST_TEST_CONTEXT("type " << type << ", strike " << strike << ", forward " << forward
                                               << ", discount " << discount)
                    {
                        const Real price = bachelierBlackFormula(type, strike, forward, vol * std::sqrt(tte), discount);
                        BOOST_CHECK_GE(bachelierBlackFormulaImpliedVol(type, strike, forward, tte, price, discount),
                                       0.0);

                        for (Real ulps : {4.0, 16.0})
                        {
                            const Real below = intrinsic * (1.0 - ulps * QL_EPSILON) * discount;
                            BOOST_CHECK_EQUAL(
                                bachelierBlackFormulaImpliedVol(type, strike, forward, tte, below, discount), 0.0);
                        }
                    }
                }

                BOOST_TEST_CONTEXT("type " << type << ", strike " << strike << ", forward " << forward)
                {
                    BOOST_CHECK_EQUAL(bachelierBlackFormulaImpliedVol(type, strike, forward, tte, intrinsic), 0.0);
                    BOOST_CHECK_EQUAL(
                        bachelierBlackFormulaImpliedVol(type, strike, forward, tte, intrinsic * (1.0 - QL_EPSILON)),
                        0.0);

                    // Further below than rounding can explain, there's no volatility to find.
                    BOOST_CHECK_EXCEPTION(
                        bachelierBlackFormulaImpliedVol(type, strike, forward, tte, intrinsic - 1.0e-12), Error,
                        ExpectedErrorMessage("negative time value"));
                }
            }
        }
    }

    // Rounding goes with the forward and the strike, whatever the distance
    // between them: the next Real below a forward of 100 is 1.4e-14 away.
    const Real strike = 99.99, forward = 100.0;
    const Real price = std::nextafter(forward, 0.0) - strike;
    BOOST_CHECK_EQUAL(bachelierBlackFormulaImpliedVol(Option::Call, strike, forward, tte, price), 0.0);
}

BOOST_AUTO_TEST_CASE(testBachelierImpliedVolJustAboveIntrinsic)
{
    BOOST_TEST_MESSAGE("Testing Bachelier implied volatility for prices just above intrinsic value...");

    const Real tte = 1.0;
    const Real vol = 1.0;
    const Real stdDev = vol * std::sqrt(tte);
    const Real forward = 0.0;

    // Time values here are near the rounding of the price, and the
    // implied volatility moves much less than they do: at 7.6, they're
    // about 4e-15 on a price of 7.6, and the implied volatility is within 2%.
    Size inverted = 0;
    for (Size i = 0; i <= 12; ++i)
    {
        const Real distance = 7.0 + i * 0.05;
        for (auto type : {Option::Call, Option::Put})
        {
            const Real strike = (type == Option::Call) ? forward - distance : forward + distance;
            for (Real discount : {1.0, 0.99, 0.95, 0.9})
            {
                BOOST_TEST_CONTEXT("type " << type << ", distance " << distance << ", discount " << discount)
                {
                    const Real price = bachelierBlackFormula(type, strike, forward, stdDev, discount);
                    const Real implied = bachelierBlackFormulaImpliedVol(type, strike, forward, tte, price, discount);
                    if (price / discount > distance)
                    {
                        BOOST_CHECK_SMALL(implied / vol - 1.0, 0.03);
                        ++inverted;
                    }
                    else
                    {
                        BOOST_CHECK_EQUAL(implied, 0.0);
                    }
                }
            }
        }
    }
    BOOST_CHECK_GT(inverted, Size(0));
}

BOOST_AUTO_TEST_CASE(testBachelierImpliedVolFarOutOfTheMoney)
{
    BOOST_TEST_MESSAGE("Testing Bachelier implied volatility for very low prices...");

    // However low, the price of an out-of-the-money option says what its volatility is.
    for (Real forward : {-0.01, 0.05, 1.0})
    {
        for (Real tte : {0.01, 1.0})
        {
            for (Real vol : {1.0e-5, 0.01})
            {
                for (Real distance : {10.0, 15.0, 20.0, 30.0, 35.0})
                {
                    for (auto type : {Option::Call, Option::Put})
                    {
                        const Real stdDev = vol * std::sqrt(tte);
                        const Real strike = forward + Integer(type) * distance * stdDev;
                        for (Real discount : {1.0, 0.95})
                        {
                            BOOST_TEST_CONTEXT("type " << type << ", strike " << strike << ", forward " << forward
                                                       << ", stdDev " << stdDev << ", discount " << discount)
                            {
                                const Real price = bachelierBlackFormula(type, strike, forward, stdDev, discount);
                                BOOST_CHECK_SMALL(
                                    bachelierBlackFormulaImpliedVol(type, strike, forward, tte, price, discount) / vol -
                                        1.0,
                                    1.0e-9);
                            }
                        }
                    }
                }
            }
        }
    }

    // No price at all is no volatility, and neither is one that's a rounding below it.
    BOOST_CHECK_EQUAL(bachelierBlackFormulaImpliedVol(Option::Call, 1.01, 1.0, 1.0, 0.0), 0.0);
    BOOST_CHECK_EQUAL(bachelierBlackFormulaImpliedVol(Option::Call, 1.01, 1.0, 1.0, -1.0e-20), 0.0);
    BOOST_CHECK_EXCEPTION(bachelierBlackFormulaImpliedVol(Option::Call, 1.01, 1.0, 1.0, -1.0e-12), Error,
                          ExpectedErrorMessage("negative time value"));
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevApproximationWhereItsSquaresOverflow)
{
    BOOST_TEST_MESSAGE("Testing Corrado and Miller's implied-standard-deviation approximation where its squares "
                       "overflow...");

    // The approximation is the same for the price, the forward, the strike and the displacement multiplied by one
    // factor, and powers of two multiply exactly. It squares w (F - K) and the price less half of it, and from about
    // 1.34e154 the squares overflowed (#696): where both did, the approximation was NaN, and refused, without a fused
    // multiply-add, and with one took its root as 0, as where only the first did, 0.94 for 1.56 where the price is
    // comparable to |F - K|; where only the second did, as beside a displacement far above |F - K|, it was infinite.
    struct Case
    {
        Option::Type type;
        Real strike, forward, price, discount, displacement;
    };
    const Case cases[] = {
        // the root taken as 0 by the formula itself
        {Option::Call, 3.0, 1.0, 0.1, 1.0, 0.0},
        {Option::Call, 4.0, 1.0, 1.0e-10, 1.0, 0.0},
        // a root above 0, out of the money, in the money, discounted and beside a displacement
        {Option::Call, 3.0, 1.0, 0.5, 1.0, 0.0},
        {Option::Put, 1.0, 3.0, 0.5, 1.0, 0.0},
        {Option::Call, 1.0, 3.0, 2.5, 1.0, 0.0},
        {Option::Call, 3.0, 1.0, 0.485, 0.97, 0.0},
        {Option::Call, 3.0, 1.0, 0.5, 1.0, 1.0},
        // near the forward beside a displacement, where only the second square overflows
        {Option::Call, std::ldexp(1.0, -599), std::ldexp(1.0, -600), 0.5, 1.0, 1.0},
    };
    for (const Case& c : cases)
    {
        const Real expected =
            blackFormulaImpliedStdDevApproximation(c.type, c.strike, c.forward, c.price, c.discount, c.displacement);
        for (int k : {300, 511, 512, 600, 800, 1000})
        {
            BOOST_TEST_CONTEXT(c.type << " struck at " << c.strike << " on a forward of " << c.forward << ", worth "
                                      << c.price << ", displacement " << c.displacement << ", times 2^" << k)
            {
                const Real u = std::ldexp(1.0, k);
                Real value = Null<Real>();
                BOOST_CHECK_NO_THROW(value = blackFormulaImpliedStdDevApproximation(c.type, u * c.strike, u * c.forward,
                                                                                    u * c.price, c.discount,
                                                                                    u * c.displacement));
                BOOST_CHECK_LE(std::fabs(value / expected - 1.0), 4 * QL_EPSILON);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevApproximationRSAgainstItsFormula)
{
    BOOST_TEST_MESSAGE("Testing the RS implied-standard-deviation approximation against its formula...");

    // The formula evaluated at 700 digits on these same doubles.
    struct Case
    {
        Option::Type type;
        Real strike, forward, price, discount, displacement, expected;
    };
    const Case cases[] = {
        {Option::Call, 1, 1, 3.9894228040143267e-09, 1, 0, 1e-08},
        {Option::Put, 1, 1, 3.9894228040143267e-09, 1, 0, 1e-08},
        {Option::Call, 1, 1, 3.9894228023520673e-05, 1, 0, 9.9999999998122072e-05},
        {Option::Call, 1, 1, 0.039877611676744924, 1, 0, 0.099998122259636515},
        {Option::Call, 1, 1, 0.51940803048395034, 0.94999999999999996, 0, 1.4938077345206533},
        {Option::Call, 1, 1, 0.98758066934844768, 1, 0, 4.822627038476881},
        {Option::Call, 0.99999999999900002, 1, 3.9899228128977036e-09, 1, 0, 9.9999999977465832e-09},
        {Option::Put, 0.99999999999900002, 1, 3.9889228350194237e-09, 1, 0, 9.9999999977465832e-09},
        {Option::Call, 1.0000000000010001, 1, 3.9893727997707974e-08, 1, 0, 9.9999999999774605e-08},
        {Option::Put, 0.99999999989999999, 1, 3.9889228237204362e-07, 1, 0, 9.999999997746462e-07},
        {Option::Call, 1.0000100000500001, 1, 7.4745976348756754e-31, 1, 0, 1.0741889306204562e-06},
        {Option::Call, 1.0001000050001667, 1, 7.4749339915241401e-30, 1, 0, 1.0741889306209454e-05},
        {Option::Put, 0.99990000499983334, 1, 7.4741865358177424e-30, 1, 0, 1.0741889306209151e-05},
        {Option::Call, 1.2840254166877414, 1, 1.3810607788827693e-141, 1, 0, 0.011143868220185562},
        {Option::Call, 2.7182818284590451, 1, 1.1290332270977463e-91, 1, 0, 0.055425652303931372},
        {Option::Call, 7.3890560989306504, 1, 3.7194507268047054e-91, 1, 0, 0.11084895914816804},
        {Option::Call, 20.085536923187668, 1, 7.3048061017546562e-200, 1, 0, 0.11179083744794927},
        {Option::Put, 0.049787068367863944, 1, 3.6024422405362772e-16, 1, 0, 0.42003994631215757},
        {Option::Put, -0.42531939744820407, 1, 5.4552732120310238e-201, 1, 0.5, 0.11179083744794927},
        {Option::Call, 0.36787944117144233, 1, 0.74998615718412287, 1, 0, 1.4799190359623655},
        {Option::Put, 0.36787944117144233, 1, 0.022082291977311399, 0.94999999999999996, 0, 0.77385818023638275},
        {Option::Call, 0.77880078307140488, 1, 0.27773748538173915, 1, 0, 0.39639866572116245},
        {Option::Put, 1.2840254166877414, 1, 0.29545084173928648, 1, 0, 0.19352225332913914},
        {Option::Call, 0.9999850000749998, 1, 0.00060594028638469267, 1, 0.5, 0.00099999774460664574},
        {Option::Call, 148.4131591025766, 1, 2.9548333577107236e-139, 1, 0, 0.22285180839078805},
        {Option::Call, 0.90483741803595952, 1, 0.98818827348728866, 1, 0, 4.8226256040435693},
        {Option::Put, 0.99900049983337502, 1, 7.4708238994857728e-29, 1, 0, 0.00010741889305968087},
        {Option::Call, 1.0000010000005, 1, 7.4745640208128288e-32, 1, 0, 1.0741889306184211e-07},
        {Option::Put, 0.99999900000050002, 1, 7.4745565293961694e-32, 1, 0, 1.0741889306200149e-07},
        // Very low prices on the money, where C E as a product underflows.
        {Option::Call, 1, 1, 3.9894228040143267e-61, 1, 0, 9.9999999999999997e-61},
        {Option::Put, 1, 1, 1.9947114020071634e-61, 0.5, 0, 9.9999999999999997e-61},
        {Option::Call, 1, 1, 3.9894228040143273e-71, 1, 0, 1.0000000000000002e-70},
        // The strike very far from the forward, out of the money on either side of where the two roots meet.
        {Option::Put, 2.0611536224385579e-09, 1, 7.7816898215502792e-117, 1, 0, 0.9924524989068878},
        {Option::Call, 485165195.40979028, 1, 3.7754050628908155e-108, 1, 0, 0.9924524989068878},
        {Option::Call, 10686474581524.463, 1, 2.2528111029279398e-160, 1, 0, 1.2197974543496031},
        {Option::Put, 4.2483542552915889e-18, 1, 6.0513847385228145e-230, 1, 0, 1.4110861237036965},
        {Option::Put, 3.9754497359086468e-31, 1, 4.7216512379786153e-114, 1, 0, 3.6670204038622751},
        {Option::Put, 3.7200759760208361e-44, 1, 1.2806657287815413e-161, 1, 0, 4.3944003680537742},
        {Option::Put, 1.3838965267367376e-87, 1, 7.0319292613061161e-100, 1, 0, 14.527690442609073},
        {Option::Put, 9.9295903962649796e-153, 1, 2.7757353114609385e-173, 1, 0, 19.292964757078},
        {Option::Call, 2.3538526683702e+17, 1, 3.8617922935994517e-12, 1, 0, 4.6602018076798144},
        {Option::Call, 2.6881171418161356e+43, 1, 5.5071508206241165e-27, 1, 0, 7.4781546572003554},
        {Option::Put, 4.2483542552915889e-18, 1, 3.2836083170394222e-18, 1, 0, 9.7206862368874045},
    };
    // Where the two branches meet, gamma - |y| is nearly 0, so gamma's rounding shows through its square root.
    const Case atTheSwitch[] = {
        {Option::Call, 100.00000120874823, 100, 0.0062022700721393598, 1, 0, 0.00015548300342851077},
        {Option::Put, 0.99999969560725488, 1, 0.00031112134099592348, 1, 0, 0.0007802471255113515},
        {Option::Put, 1.0000000001, 1, 5.3598487656668984e-06, 0.94999999999999996, 0, 1.4142136208418913e-05},
        {Option::Call, 1.00000000015, 1, 8.039630648488557e-06, 0.94999999999999996, 0.5, 1.4142136208418913e-05},
        {Option::Put, 0.99999999984999999, 1, 8.0396306480865721e-06, 0.94999999999999996, 0.5, 1.4142136209126019e-05},
    };

    const auto check = [](const Case& c, Real tolerance)
    {
        BOOST_TEST_CONTEXT("type " << c.type << ", strike " << c.strike << ", forward " << c.forward << ", price "
                                   << c.price << ", discount " << c.discount << ", displacement " << c.displacement)
        {
            const Real approx = blackFormulaImpliedStdDevApproximationRS(c.type, c.strike, c.forward, c.price,
                                                                         c.discount, c.displacement);
            BOOST_CHECK_SMALL(approx / c.expected - 1.0, tolerance);
        }
    };
    for (const Case& c : cases)
        check(c, 1.0e-9);
    for (const Case& c : atTheSwitch)
        check(c, 1.0e-7);
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevApproximationRSAcrossMoneyness)
{
    BOOST_TEST_MESSAGE("Testing the RS implied-standard-deviation approximation near and away from the money...");

    // The approximation's own error goes up to 12% far out of the money, and it holds that at any scale.
    for (Real forward : {1.0, 100.0, 0.03})
    {
        for (Real displacement : {0.0, 0.5})
        {
            for (Real discount : {1.0, 0.95})
            {
                for (Real stdDev : {1.0e-8, 1.0e-6, 1.0e-4, 1.0e-2, 0.1, 0.5})
                {
                    for (Real distance :
                         {30.0, 10.0, 3.0, 1.0, 0.3, 1.0e-3, 0.0, -1.0e-3, -0.3, -1.0, -3.0, -10.0, -30.0})
                    {
                        const Real logMoneyness = distance * stdDev;
                        const Real strike = (forward + displacement) * std::exp(-logMoneyness) - displacement;
                        for (auto type : {Option::Call, Option::Put})
                        {
                            // Further in the money, the price doesn't say what the standard deviation is.
                            if (Integer(type) * distance > 1.0)
                                continue;

                            BOOST_TEST_CONTEXT("type " << type << ", strike " << strike << ", forward " << forward
                                                       << ", stdDev " << stdDev << ", discount " << discount
                                                       << ", displacement " << displacement)
                            {
                                const Real price = blackFormula(type, strike, forward, stdDev, discount, displacement);
                                const Real approx = blackFormulaImpliedStdDevApproximationRS(
                                    type, strike, forward, price, discount, displacement);
                                BOOST_CHECK_SMALL(approx / stdDev - 1.0, 0.12);
                            }
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevApproximationRSAtItsLimits)
{
    BOOST_TEST_MESSAGE("Testing the RS implied-standard-deviation approximation at the ends of its range...");

    // In the money with a time value lost to rounding, and everywhere from far to near the strike.
    for (Real ratio : {1.0001, 1.01, 1.1, 1.5, 2.0, 3.0, 5.0, 10.0})
    {
        for (Real stdDev : {1.0e-8, 1.0e-4, 0.01, 0.05, 0.1, 0.2, 0.4, 0.8, 1.5})
        {
            for (auto type : {Option::Call, Option::Put})
            {
                for (Real strike : {1.0 / ratio, 1.0 * ratio})
                {
                    BOOST_TEST_CONTEXT("type " << type << ", strike " << strike << ", stdDev " << stdDev)
                    {
                        const Real price = blackFormula(type, strike, 1.0, stdDev);
                        const Real approx = blackFormulaImpliedStdDevApproximationRS(type, strike, 1.0, price);
                        BOOST_CHECK(std::isfinite(approx));
                        BOOST_CHECK_GE(approx, 0.0);
                    }
                }
            }
        }
    }

    for (auto type : {Option::Call, Option::Put})
    {
        // No price, on the money or off it, is no variance.
        BOOST_CHECK_EQUAL(blackFormulaImpliedStdDevApproximationRS(type, 1.0, 1.0, 0.0), 0.0);
        BOOST_CHECK_EQUAL(blackFormulaImpliedStdDevApproximationRS(type, 1.0 + 0.2 * Integer(type), 1.0, 0.0), 0.0);

        // So is an intrinsic value, or anything below it.
        const Real strike = 1.0 - 0.2 * Integer(type);
        const Real intrinsic = Integer(type) * (1.0 - strike);
        BOOST_CHECK_EQUAL(blackFormulaImpliedStdDevApproximationRS(type, strike, 1.0, intrinsic), 0.0);
        BOOST_CHECK_EQUAL(blackFormulaImpliedStdDevApproximationRS(type, strike, 1.0, 0.75 * intrinsic), 0.0);
        BOOST_CHECK_EQUAL(blackFormulaImpliedStdDevApproximationRS(type, strike, 1.0, 0.5 * intrinsic), 0.0);
        BOOST_CHECK_EQUAL(blackFormulaImpliedStdDevApproximationRS(type, strike, 1.0, 0.0), 0.0);
    }

    // A price too low to carry through the formula's squares is no variance, not a NaN.
    BOOST_CHECK_EQUAL(blackFormulaImpliedStdDevApproximationRS(Option::Call, 1.0, 1.0, 4.0e-101), 0.0);
    BOOST_CHECK_EQUAL(blackFormulaImpliedStdDevApproximationRS(Option::Call, 1.0, 1.0, 4.0e-201), 0.0);

    // The most an option can be worth takes an infinite standard deviation, and so does anything above that.
    BOOST_CHECK(std::isinf(blackFormulaImpliedStdDevApproximationRS(Option::Call, 1.0, 1.0, 1.0)));
    BOOST_CHECK(std::isinf(blackFormulaImpliedStdDevApproximationRS(Option::Call, 1.0, 1.0, 1.5)));
    BOOST_CHECK(std::isinf(blackFormulaImpliedStdDevApproximationRS(Option::Put, 1.0, 1.0, 1.0)));
    BOOST_CHECK(std::isinf(blackFormulaImpliedStdDevApproximationRS(Option::Put, 2.0611536224385579e-09, 1.0, 1.0e-5)));
    BOOST_CHECK(std::isinf(blackFormulaImpliedStdDevApproximationRS(Option::Call, 485165195.40979028, 1.0, 1.5)));
    BOOST_CHECK(std::isinf(blackFormulaImpliedStdDevApproximationRS(Option::Call, 2.6881171418161356e+43, 1.0, 1.5)));
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevAtIntrinsic)
{
    BOOST_TEST_MESSAGE("Testing implied standard deviations for prices at intrinsic value...");

    const auto liRS = [](Option::Type type, Real strike, Real forward, Real price, Real discount, Real displacement)
    { return blackFormulaImpliedStdDevLiRS(type, strike, forward, price, discount, displacement); };
    const auto newton = [](Option::Type type, Real strike, Real forward, Real price, Real discount, Real displacement)
    { return blackFormulaImpliedStdDev(type, strike, forward, price, discount, displacement); };

    // These strikes and displacements add up exactly, so the intrinsic value holds no rounding of its own.
    const Real forward = 1.0;
    for (Real discount : {1.0, 0.95, 0.5})
    {
        for (Real displacement : {0.0, 0.5})
        {
            for (Real strike : {0.25, 0.5, 0.75, 0.875, 1.125, 1.25, 1.5, 2.0, 4.0})
            {
                const Option::Type type = strike < forward ? Option::Call : Option::Put;
                const Real intrinsic = Integer(type) * (forward - strike);

                BOOST_TEST_CONTEXT("strike " << strike << ", discount " << discount << ", displacement "
                                             << displacement)
                {
                    // Below it by what rounding can explain.
                    for (Real ulps : {4.0, 16.0})
                    {
                        const Real price = intrinsic * (1.0 - ulps * QL_EPSILON) * discount;
                        BOOST_CHECK_EQUAL(liRS(type, strike, forward, price, discount, displacement), 0.0);
                        BOOST_CHECK_EQUAL(newton(type, strike, forward, price, discount, displacement), 0.0);
                    }

                    // Further below than that, there's no standard deviation to find.
                    const Real price = (intrinsic - 1.0e-12) * discount;
                    BOOST_CHECK_EXCEPTION(liRS(type, strike, forward, price, discount, displacement), Error,
                                          ExpectedErrorMessage("below its intrinsic value"));
                    BOOST_CHECK_EXCEPTION(newton(type, strike, forward, price, discount, displacement), Error,
                                          ExpectedErrorMessage("implied by put-call parity"));
                }

                if (discount == 1.0)
                {
                    BOOST_TEST_CONTEXT("strike " << strike << ", displacement " << displacement)
                    {
                        BOOST_CHECK_EQUAL(liRS(type, strike, forward, intrinsic, 1.0, displacement), 0.0);
                        BOOST_CHECK_EQUAL(newton(type, strike, forward, intrinsic, 1.0, displacement), 0.0);
                    }
                }
            }
        }
    }

    // Rounding goes with the forward and the strike, whatever the distance
    // between them: the next Real below a forward of 100 is 1.4e-14 away.
    const Real price = std::nextafter(100.0, 0.0) - 99.99;
    BOOST_CHECK_EQUAL(liRS(Option::Call, 99.99, 100.0, price, 1.0, 0.0), 0.0);
    BOOST_CHECK_EQUAL(newton(Option::Call, 99.99, 100.0, price, 1.0, 0.0), 0.0);

    // With a displacement, it goes with the sums, whatever the forward and the strike are themselves.
    const Real displaced = 0.001 - 1.0e-12;
    BOOST_CHECK_EQUAL(liRS(Option::Put, 0.002, 0.001, displaced, 1.0, 1000.0), 0.0);
    BOOST_CHECK_EQUAL(newton(Option::Put, 0.002, 0.001, displaced, 1.0, 1000.0), 0.0);

    // With a discount, it goes down with the price.
    BOOST_CHECK_EXCEPTION(newton(Option::Call, 0.5, 1.0, 0.005 - 1.0e-15, 0.01, 0.0), Error,
                          ExpectedErrorMessage("implied by put-call parity"));

    // No price at all, out of the money or on it.
    for (Real strike : {1.5, 1.0, 0.5})
    {
        const Option::Type type = strike >= forward ? Option::Call : Option::Put;
        BOOST_CHECK_EQUAL(liRS(type, strike, forward, 0.0, 1.0, 0.0), 0.0);
    }

    // In the money at low volatility, rounding puts the price on either side of its intrinsic value.
    for (Real ratio : {1.0001, 1.01, 1.5, 2.0, 5.0, 10.0})
    {
        for (Real stdDev : {1.0e-8, 1.0e-7, 1.0e-4, 0.01})
        {
            for (Real discount : {1.0, 0.95})
            {
                for (Real displacement : {0.0, 0.5})
                {
                    const Real low = (forward + displacement) / ratio - displacement;
                    const Real high = (forward + displacement) * ratio - displacement;
                    BOOST_TEST_CONTEXT("ratio " << ratio << ", stdDev " << stdDev << ", discount " << discount
                                                << ", displacement " << displacement)
                    {
                        const Real call = blackFormula(Option::Call, low, forward, stdDev, discount, displacement);
                        BOOST_CHECK_GE(liRS(Option::Call, low, forward, call, discount, displacement), 0.0);
                        BOOST_CHECK_GE(newton(Option::Call, low, forward, call, discount, displacement), 0.0);
                        const Real put = blackFormula(Option::Put, high, forward, stdDev, discount, displacement);
                        BOOST_CHECK_GE(liRS(Option::Put, high, forward, put, discount, displacement), 0.0);
                        BOOST_CHECK_GE(newton(Option::Put, high, forward, put, discount, displacement), 0.0);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevLiRSAcrossMoneyness)
{
    BOOST_TEST_MESSAGE("Testing Li-RS implied standard deviation near and away from the money...");

    for (Real forward : {1.0, 100.0, 0.03})
    {
        for (Real displacement : {0.0, 0.5})
        {
            for (Real discount : {1.0, 0.95})
            {
                for (Real stdDev : {1.0e-8, 1.0e-6, 1.0e-4, 1.0e-2, 0.1, 0.5})
                {
                    for (Real distance :
                         {30.0, 10.0, 3.0, 1.0, 0.3, 1.0e-3, 0.0, -1.0e-3, -0.3, -1.0, -3.0, -10.0, -30.0})
                    {
                        const Real logMoneyness = distance * stdDev;
                        const Real strike = (forward + displacement) * std::exp(-logMoneyness) - displacement;
                        for (auto type : {Option::Call, Option::Put})
                        {
                            // Further in the money, the price doesn't say what the standard deviation is.
                            if (Integer(type) * distance > 1.0)
                                continue;

                            BOOST_TEST_CONTEXT("type " << type << ", strike " << strike << ", forward " << forward
                                                       << ", stdDev " << stdDev << ", discount " << discount
                                                       << ", displacement " << displacement)
                            {
                                const Real price = blackFormula(type, strike, forward, stdDev, discount, displacement);
                                const Real calculated =
                                    blackFormulaImpliedStdDevLiRS(type, strike, forward, price, discount, displacement,
                                                                  Null<Real>(), 1.0, 1.0e-6 * stdDev, 100);
                                BOOST_CHECK_SMALL(calculated / stdDev - 1.0, 1.0e-5);
                            }
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevLiRSGuess)
{
    BOOST_TEST_MESSAGE("Testing the first guess of the Li-RS implied standard deviation...");

    // With an accuracy nothing can miss, it stops after its first step and returns the iterate after it (#706): the
    // same from its first guess as from RS's approximation, with the same displacement it would get if called on its
    // own, given as the guess.
    const Real strike = 1.1, forward = 1.0, discount = 0.95, stdDev = 0.3;
    for (Real displacement : {0.0, 0.5, 2.0})
    {
        const Real price = blackFormula(Option::Call, strike, forward, stdDev, discount, displacement);
        BOOST_TEST_CONTEXT("displacement " << displacement)
        {
            const Real rs =
                blackFormulaImpliedStdDevApproximationRS(Option::Call, strike, forward, price, discount, displacement);
            BOOST_CHECK_EQUAL(blackFormulaImpliedStdDevLiRS(Option::Call, strike, forward, price, discount,
                                                            displacement, Null<Real>(), 1.0, 10.0, 1),
                              blackFormulaImpliedStdDevLiRS(Option::Call, strike, forward, price, discount,
                                                            displacement, rs, 1.0, 10.0, 1));

            // One of the caller's own is taken: from the root itself the step stays there, where from RS's
            // approximation it ends 1.4e-8 to 4.4e-7 from it. And from 0.1 it comes to the same place.
            BOOST_CHECK_SMALL(blackFormulaImpliedStdDevLiRS(Option::Call, strike, forward, price, discount,
                                                            displacement, stdDev, 1.0, 10.0, 1) -
                                  stdDev,
                              1.0e-12);
            BOOST_CHECK_SMALL(blackFormulaImpliedStdDevLiRS(Option::Call, strike, forward, price, discount,
                                                            displacement, 0.1, 1.0, 1.0e-10, 100) -
                                  stdDev,
                              1.0e-8);

            // The iteration can't start from 0.
            BOOST_CHECK_EXCEPTION(
                blackFormulaImpliedStdDevLiRS(Option::Call, strike, forward, price, discount, displacement, 0.0), Error,
                ExpectedErrorMessage("must be positive"));
        }
    }

    // No finite standard deviation gives the most an option can be worth, or more, whatever the guess; from one small
    // enough for LiRS to hand over to Newton's method near the forward, the refusal is still LiRS's own (#650).
    for (Real guess : {Real(Null<Real>()), 0.5, 1.0e-7})
    {
        for (Real discount : {1.0, 0.5})
        {
            BOOST_TEST_CONTEXT("guess " << guess << ", discount " << discount)
            {
                for (Real ratio : {1.0, 1.5})
                {
                    BOOST_CHECK_EXCEPTION(
                        blackFormulaImpliedStdDevLiRS(Option::Call, 1.5, 1.0, ratio * discount, discount, 0.0, guess),
                        Error, ExpectedErrorMessage("the most the option can be worth"));
                    BOOST_CHECK_EXCEPTION(
                        blackFormulaImpliedStdDevLiRS(Option::Put, 1.0, 1.5, ratio * discount, discount, 0.0, guess),
                        Error, ExpectedErrorMessage("the most the option can be worth"));
                }
            }
        }
    }

    // At intrinsic, though, there's nothing to iterate on and it doesn't matter.
    BOOST_CHECK_EQUAL(blackFormulaImpliedStdDevLiRS(Option::Call, 0.5, 1.0, 0.5, 1.0, 0.0, 0.0), 0.0);

    // A step below the accuracy ends the iteration on about its guess, which keeps its digits at prices that
    // blackFormula can't tell from 0; at the forward, from a guess that small, the iteration is Newton's (#650).
    // Below what the guess can tell from 0, the answer is 0.
    for (Real low : {1.0e-16, 1.0e-30, 1.0e-70})
    {
        const Real price = low * M_SQRT1_2 * M_1_SQRTPI;
        BOOST_CHECK_SMALL(blackFormulaImpliedStdDevLiRS(Option::Call, 1.0, 1.0, price) / low - 1.0, 1.0e-13);
    }
    BOOST_CHECK_EQUAL(blackFormulaImpliedStdDevLiRS(Option::Call, 1.0, 1.0, 1.0e-100), 0.0);
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevBelowTheForward)
{
    BOOST_TEST_MESSAGE("Testing implied standard deviations at strikes below the forward...");

    // Below the forward it solves for a put, whichever type is asked for, and it should converge
    // as it does for a call above the forward: well beyond the accuracy, in a few evaluations.
    const Real forward = 1.0, accuracy = 1.0e-6;
    const Natural maxEvaluations = 10;

    for (Real strike : {0.8, 0.9, 0.99, 1.01, 1.1, 1.2})
    {
        for (Real stdDev : {0.2, 0.5, 1.0})
        {
            for (Option::Type type : {Option::Call, Option::Put})
            {
                BOOST_TEST_CONTEXT(type << ", strike " << strike << ", standard deviation " << stdDev)
                {
                    const Real price = blackFormula(type, strike, forward, stdDev);
                    const Real implied = blackFormulaImpliedStdDev(type, strike, forward, price, 1.0, 0.0, Null<Real>(),
                                                                   accuracy, maxEvaluations);
                    BOOST_CHECK_SMALL(implied - stdDev, 1.0e-9);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevAtVerySmallPrices)
{
    BOOST_TEST_MESSAGE("Testing implied standard deviations at very small prices...");

    // A solver takes a bound whose value is within 8.7e-29 of zero for a root, and that's where
    // these prices are, whatever they say about the standard deviation.
    const Real accuracy = 1.0e-10;

    for (Real forward : {1.0, 100.0, 1.0e-40})
    {
        for (Real stdDev : {1.0e-4, 1.0e-3, 1.0e-2, 0.1, 0.5})
        {
            for (Real distance : {14.0, 16.0, 20.0, 30.0})
            {
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    const Real strike = forward * std::exp(Integer(type) * distance * stdDev);
                    const Real price = blackFormula(type, strike, forward, stdDev);
                    BOOST_REQUIRE(price < 8.0e-29);

                    BOOST_TEST_CONTEXT("forward " << forward << ", standard deviation " << stdDev << ", " << distance
                                                  << " of them away, " << type)
                    {
                        const Real implied =
                            blackFormulaImpliedStdDev(type, strike, forward, price, 1.0, 0.0, Null<Real>(), accuracy);
                        BOOST_CHECK_SMALL(implied / stdDev - 1.0, 1.0e-6);
                    }
                }
            }
        }
    }

    // The issue's case: a forward of 1, a strike ten standard deviations of 1e-4 away.
    const Real strike = 1.0010005001667084;
    const Real price = blackFormula(Option::Call, strike, 1.0, 1.0e-4);
    BOOST_REQUIRE(price < 8.0e-29);
    BOOST_CHECK_SMALL(
        blackFormulaImpliedStdDev(Option::Call, strike, 1.0, price, 1.0, 0.0, Null<Real>(), accuracy) / 1.0e-4 - 1.0,
        1.0e-6);

    // No price at all, and the smallest there is, where nothing can be said but nothing should fail.
    BOOST_CHECK_EQUAL(blackFormulaImpliedStdDev(Option::Call, 1.1, 1.0, 0.0), 0.0);
    for (Real forward : {1.0, 1.0e100})
    {
        const Real implied =
            blackFormulaImpliedStdDev(Option::Call, 1.1 * forward, forward, std::numeric_limits<Real>::denorm_min());
        BOOST_CHECK(implied >= 0.0);
        BOOST_CHECK(implied < 24.0);
    }
}

BOOST_AUTO_TEST_CASE(testProbabilitiesAndDerivativesNearTheForward)
{
    BOOST_TEST_MESSAGE(
        "Testing Black's probabilities and derivatives near the forward at small standard deviations...");

    // #641: the cash and asset probabilities, the forward delta and the first and second derivatives by the standard
    // deviation s took d1 and d2 from log(F / K), F and K the forward and the strike with their displacement. Near the
    // forward F / K rounds by up to QL_EPSILON / 2, so d1 and d2 were off by up to QL_EPSILON / (2 s): a probability by
    // up to 0.150 at s = QL_EPSILON. Each of the five against Black's formula in long double on the same doubles, with
    // x from log1p((F - K) / K) where F and K lie within a factor 2 of each other, as BlackCalculator takes it since
    // #639, and from log(F / K) further out: strikes at forwards of 1, 1.5, 1.9, 100, 150 and 1e4 and up to 42 ulps
    // either side, at s from QL_EPSILON to 1e-7; displaced forwards and strikes, against the formula on their exact
    // sums, with F - K the inputs' own (#651), where two of them round as doubles; and forwards and strikes further
    // apart, at s of 0.2 to 10, where a strike of 1e10 times the forward would carry the rounding of (F - K) / K, near
    // -1, into log1p's x. The probabilities and the forward delta also against BlackCalculator's, which takes the sums
    // as doubles, where they're exact.
    using LD = long double;
    const LD invSqrt2 = std::sqrt(0.5L), invSqrt2Pi = 1.0L / std::sqrt(2.0L * std::acos(-1.0L));
    // N on the tail's side, where erfc's argument is positive
    const auto N = [&](LD d) { return 0.5L * std::erfc(-d * invSqrt2); };
    const auto n = [&](LD d) { return invSqrt2Pi * std::exp(-0.5L * d * d); };
    const Real discount = 0.97;
    // Within 4 QL_EPSILON: the probabilities and the forward delta over the discount absolutely, the first derivative
    // over D F n(0), its largest value, and the second over D F n(0) / s.
    const Real tolerance = 4.0 * QL_EPSILON;
    const auto checkRow = [&](Real forward, Real strike, Real displacement, Real s)
    {
        const Real f = forward + displacement, k = strike + displacement;
        // The sums are exact in long double on these rows, and so is F - K, within the factor 2 that the doubles'
        // sums decide.
        const LD fe = LD(forward) + LD(displacement), ke = LD(strike) + LD(displacement);
        const LD x = 0.5 * k <= f && f <= 2.0 * k ? std::log1p((LD(forward) - LD(strike)) / ke) : std::log(fe / ke);
        const LD d1 = x / s + 0.5L * s, d2 = x / s - 0.5L * s, scale = discount * fe * invSqrt2Pi;
        BOOST_TEST_CONTEXT("forward " << std::setprecision(17) << forward << ", strike " << strike << ", displacement "
                                      << displacement << ", stdDev " << s)
        {
            const Real vega = blackFormulaStdDevDerivative(strike, forward, s, discount, displacement);
            const Real volga = blackFormulaStdDevSecondDerivative(strike, forward, s, discount, displacement);
            BOOST_CHECK_SMALL(Real((vega - discount * fe * n(d1)) / scale), tolerance);
            BOOST_CHECK_SMALL(Real((volga + discount * fe * d1 * n(d1) * (0.5L - x / (LD(s) * s))) / (scale / s)),
                              tolerance);
            for (Option::Type type : {Option::Call, Option::Put})
            {
                BOOST_TEST_CONTEXT(type)
                {
                    const Integer w = Integer(type);
                    const Real cash = blackFormulaCashItmProbability(type, strike, forward, s, displacement);
                    const Real asset = blackFormulaAssetItmProbability(type, strike, forward, s, displacement);
                    const Real delta = blackFormulaForwardDerivative(type, strike, forward, s, discount, displacement);
                    BOOST_CHECK_SMALL(Real(cash - N(w * d2)), tolerance);
                    BOOST_CHECK_SMALL(Real(asset - N(w * d1)), tolerance);
                    BOOST_CHECK_SMALL(Real(delta / discount - w * N(w * d1)), tolerance);
                    if (LD(f) == fe && LD(k) == ke)
                    {
                        const BlackCalculator calculator(type, k, f, s, discount);
                        BOOST_CHECK_SMALL(cash - calculator.itmCashProbability(), tolerance);
                        BOOST_CHECK_SMALL(asset - calculator.itmAssetProbability(), tolerance);
                        BOOST_CHECK_SMALL((delta - calculator.deltaForward()) / discount, tolerance);
                    }
                }
            }
        }
    };
    const auto ulpsAway = [](Real x, int ulps)
    {
        for (int i = 0; i < std::abs(ulps); ++i)
            x = std::nextafter(x, ulps > 0 ? QL_MAX_REAL : -QL_MAX_REAL);
        return x;
    };
    for (Real s : {QL_EPSILON, 1.0e-15, 1.0e-14, 1.0e-12, 1.0e-10, 1.0e-8, 0x1p-26, 1.0e-7})
    {
        for (Real forward : {1.0, 1.5, 1.9, 100.0, 150.0, 1.0e4})
            for (int j : {-42, -20, -2, -1, 0, 1, 2, 20, 42})
                checkRow(forward, ulpsAway(forward, j), 0.0, s);
        for (auto [forward, displacement] : {std::pair{0.03, 1.0}, {0.001, 0.02}, {-0.005, 0.01}})
            for (int j : {-42, -20, -2, -1, 0, 1, 2, 20, 42})
                checkRow(forward, ulpsAway(forward, j), displacement, s);
    }
    for (Real s : {0.2, 1.0, 10.0})
        for (auto [forward, strike] :
             {std::pair{1.0, 1.0e10}, {1.0e10, 1.0}, {1.0, 3.0}, {3.0, 1.0}, {1.0, 0.6}, {0.6, 1.0}})
            checkRow(forward, strike, 0.0, s);
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevNearTheForward)
{
    BOOST_TEST_MESSAGE("Testing both implied standard deviation solvers near the forward...");

    // #650: near the forward blackFormulaImpliedStdDev solved on F N(d1) - K N(d2), each term about F N(x / s), far
    // more than the option is worth there, so the root was only as close to s as their rounding over vega, 7.7 times s
    // off at QL_EPSILON; it took the slope's d1 from log(F / K), 81 times too steep at QL_EPSILON; and the solver took
    // an accuracy below QL_EPSILON as QL_EPSILON, more than s itself there. LiRS's probability near 1/2 rounds, and it
    // refused most options at and near the forward at QL_EPSILON, on the quantile of a NaN or of a probability above
    // 1, or ran out of iterations. Prices from blackFormula, which takes them near the forward to a few ulps since #633
    // and #645, solved back from the default guess, by Newton's method at accuracies of 1e-9 s and 1e-30 and by LiRS at
    // 1e-9 s and its default of 1e-6: forwards of 1, 1.5 and 100; strikes at them, 1 and 20 ulps either side, and
    // F exp(m s) for m of -2, -0.5, 0.5 and 2; the option out of the money, or both at the forward; a discount of
    // 0.97; s from QL_EPSILON to 0.1, and strikes 3 times and a third of the forward, outside the factor 2 within
    // which the value takes its forms near the forward.
    const Real discount = 0.97;
    const auto ulpsAway = [](Real x, int ulps)
    {
        for (int i = 0; i < std::abs(ulps); ++i)
            x = std::nextafter(x, ulps > 0 ? QL_MAX_REAL : -QL_MAX_REAL);
        return x;
    };
    const auto checkRow = [&](Real forward, Real strike, Real s)
    {
        for (Option::Type type : {Option::Call, Option::Put})
        {
            // the option out of the money, or both at the forward, where the price is all time value
            if (Integer(type) * (forward - strike) > 0.0)
                continue;
            BOOST_TEST_CONTEXT(type << ", forward " << std::setprecision(17) << forward << ", strike " << strike
                                    << ", stdDev " << s)
            {
                const Real price = blackFormula(type, strike, forward, s, discount);
                BOOST_CHECK_SMALL(
                    blackFormulaImpliedStdDev(type, strike, forward, price, discount, 0.0, Null<Real>(), 1.0e-9 * s) /
                            s -
                        1.0,
                    1.0e-12);
                // An accuracy below what s can be told apart to is taken as what it can.
                BOOST_CHECK_SMALL(
                    blackFormulaImpliedStdDev(type, strike, forward, price, discount, 0.0, Null<Real>(), 1.0e-30) / s -
                        1.0,
                    1.0e-12);
                BOOST_CHECK_SMALL(blackFormulaImpliedStdDevLiRS(type, strike, forward, price, discount, 0.0,
                                                                Null<Real>(), 1.0, 1.0e-9 * s) /
                                          s -
                                      1.0,
                                  1.0e-9);
                BOOST_CHECK_SMALL(blackFormulaImpliedStdDevLiRS(type, strike, forward, price, discount) - s, 1.0e-6);
            }
        }
    };
    for (Real forward : {1.0, 1.5, 100.0})
    {
        for (Real s : {QL_EPSILON, 1.0e-15, 1.0e-14, 1.0e-12, 1.0e-10, 1.0e-8, 0x1p-26, 1.0e-6, 1.0e-4, 1.0e-2, 0.1})
        {
            for (int j : {-20, -1, 0, 1, 20})
                checkRow(forward, ulpsAway(forward, j), s);
            for (Real m : {-2.0, -0.5, 0.5, 2.0})
                checkRow(forward, forward * std::exp(m * s), s);
        }
        for (Real s : {0.05, 0.1})
            for (Real ratio : {3.0, 1.0 / 3.0})
                checkRow(forward, forward * ratio, s);
    }

    // At accuracies below LiRS's resolution near the forward, Newton's method takes it there.
    for (Real forward : {1.0, 1.5, 100.0})
    {
        for (Real s : {1.0e-4, 1.0e-3, 1.0e-2, 0.1})
        {
            for (Real m : {-2.0, -0.5, 0.0, 0.5, 2.0})
            {
                const Real strike = forward * std::exp(m * s);
                const Option::Type type = m < 0.0 ? Option::Put : Option::Call;
                BOOST_TEST_CONTEXT(type << ", forward " << std::setprecision(17) << forward << ", strike " << strike
                                        << ", stdDev " << s)
                {
                    const Real price = blackFormula(type, strike, forward, s, discount);
                    BOOST_CHECK_SMALL(blackFormulaImpliedStdDevLiRS(type, strike, forward, price, discount, 0.0,
                                                                    Null<Real>(), 1.0, 1.0e-14 * s) /
                                              s -
                                          1.0,
                                      1.0e-12);
                }
            }
        }
    }

    // From a guess of 1 up LiRS iterates as before, even at accuracies below its resolution near the forward: from a
    // guess of 30, beyond the range Newton's method searches, and on a call struck at 0.6 times the forward with s of
    // 2.75, at an accuracy below the doubles' spacing there, where until #672 Newton's method couldn't stop.
    BOOST_CHECK_SMALL(blackFormulaImpliedStdDevLiRS(Option::Call, 1.0, 1.0, blackFormula(Option::Call, 1.0, 1.0, 0.5),
                                                    1.0, 0.0, 30.0, 1.0, 1.0e-14) -
                          0.5,
                      1.0e-13);
    BOOST_CHECK_SMALL(blackFormulaImpliedStdDevLiRS(Option::Call, 0.6, 1.0,
                                                    blackFormula(Option::Call, 0.6, 1.0, 2.75, discount), discount, 0.0,
                                                    Null<Real>(), 1.0, 1.0e-16) /
                              2.75 -
                          1.0,
                      4.0 * QL_EPSILON);

    // LiRS's resolution near the forward grows with its weight w, to about (1 + w) / 2 times what it is at 1, and so
    // does the accuracy below which Newton's method takes it there: at a weight of 64 and an accuracy of 3e-14 the
    // iteration stopped up to 5.1e-14 off.
    for (Real forward : {1.0, 100.0})
    {
        for (Real s : {1.0e-3, 0.1})
        {
            for (Real m : {-2.0, 2.0})
            {
                const Real strike = forward * std::exp(m * s);
                const Option::Type type = m < 0.0 ? Option::Put : Option::Call;
                BOOST_TEST_CONTEXT(type << ", forward " << forward << ", strike " << std::setprecision(17) << strike
                                        << ", stdDev " << s << ", weight 64")
                {
                    const Real price = blackFormula(type, strike, forward, s, discount);
                    BOOST_CHECK_SMALL(blackFormulaImpliedStdDevLiRS(type, strike, forward, price, discount, 0.0,
                                                                    Null<Real>(), 64.0, 3.0e-14) -
                                          s,
                                      3.0e-14);
                }
            }
        }
    }

    // Where s is subnormal and so is the accuracy, from the default guess and from one far from s, nothing fails; and a
    // price at the intrinsic value is solved at 0 whatever the accuracy.
    const Real smallest = std::numeric_limits<Real>::denorm_min();
    for (Real guess : {Real(Null<Real>()), 1.0e-320})
    {
        BOOST_TEST_CONTEXT("guess " << guess)
        {
            Real implied = Null<Real>();
            BOOST_CHECK_NO_THROW(
                implied = blackFormulaImpliedStdDev(Option::Call, 1.0, 1.0, 7.0 * smallest, 1.0, 0.0, guess, smallest));
            BOOST_CHECK(implied > 0.0 && implied < 1.0e-321);
        }
    }
    BOOST_CHECK_EQUAL(blackFormulaImpliedStdDev(Option::Call, 1.1, 1.0, 0.0, 1.0, 0.0, Null<Real>(), 1.0e-30), 0.0);
}

BOOST_AUTO_TEST_CASE(testDisplacedFormulasNearTheForward)
{
    BOOST_TEST_MESSAGE("Testing Black's formulas with a displacement near the forward...");

    // #651: the functions that take a displacement D added it to the forward and the strike and took F - K from the
    // sums, which keep it only to an ulp of the larger one: where D is large next to F, many ulps of F, 64 at F = 0.03
    // and D = 1. #641's case checks the probabilities and the derivatives by s on these rows. Here, against Black's
    // formula in long double on the exact sums, x = log1p((F - K) / (K + D)) from the inputs' own difference:
    // blackFormula's value and blackFormulaT's, within 1e-13 of the time value at the forward; Newton's and LiRS's
    // implied standard deviations from that value, within twice the accuracy asked of them, 1e-9 s, out of the money or
    // at the forward, and in the money where the time value is more than a millionth of the price; and out of the money
    // or at the forward, where |c| = |x| / s is at most 1/32, the three approximations, within 1e-7 + s^2 / 12, 5e-5
    // and 1e-12 + s^2 / 12 of s, above each one's own error. Forwards of 0.03 with D = 1 and 0.001 with D = 0.02, whose
    // sums round, and -0.005 with D = 0.01, whose sums are exact; strikes at the forward and 1, 2, 20 and 42 ulps
    // either side; s from QL_EPSILON to 0.01; a discount of 0.97.
    using LD = long double;
    const LD invSqrt2 = std::sqrt(0.5L), invSqrt2Pi = 1.0L / std::sqrt(2.0L * std::acos(-1.0L));
    const auto N = [&](LD d) { return 0.5L * std::erfc(-d * invSqrt2); };
    const auto n = [&](LD d) { return invSqrt2Pi * std::exp(-0.5L * d * d); };
    const Real discount = 0.97;
    const auto ulpsAway = [](Real x, int ulps)
    {
        for (int i = 0; i < std::abs(ulps); ++i)
            x = std::nextafter(x, ulps > 0 ? QL_MAX_REAL : -QL_MAX_REAL);
        return x;
    };
    for (Real s : {QL_EPSILON, 1.0e-15, 1.0e-14, 1.0e-12, 1.0e-10, 1.0e-8, 0x1p-26, 1.0e-4, 1.0e-2})
    {
        for (auto [forward, displacement] : {std::pair{0.03, 1.0}, {0.001, 0.02}, {-0.005, 0.01}})
        {
            for (int j : {-42, -20, -2, -1, 0, 1, 2, 20, 42})
            {
                const Real strike = ulpsAway(forward, j);
                // The sums and the difference are exact in long double on these rows.
                const LD fe = LD(forward) + LD(displacement), ke = LD(strike) + LD(displacement);
                const LD x = std::log1p((LD(forward) - LD(strike)) / ke), c = x / s, s2 = LD(s) * s;
                // N(d1) - N(d2) from its series around their midpoint c, to s^4: up to 0.01 on these rows the next
                // term is below 1e-16 of it.
                const LD between =
                    s * n(c) *
                    (1.0L + s2 / 24.0L * (c * c - 1.0L) + s2 * s2 / 1920.0L * (c * c * c * c - 6.0L * c * c + 3.0L));
                // the time value at the forward, the unit of the values' errors
                const LD unit = discount * fe * s * invSqrt2Pi;
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    const Integer w = Integer(type);
                    const LD value = discount * (fe * between + w * (LD(forward) - LD(strike)) * N(w * (c - 0.5L * s)));
                    BOOST_TEST_CONTEXT(type << ", forward " << std::setprecision(17) << forward << ", strike " << strike
                                            << ", displacement " << displacement << ", stdDev " << s)
                    {
                        BOOST_CHECK_SMALL(
                            Real((blackFormula(type, strike, forward, s, discount, displacement) - value) / unit),
                            1.0e-13);
                        BOOST_CHECK_SMALL(
                            Real((blackFormulaT<Real>(type, strike, forward, s, discount, displacement) - value) /
                                 unit),
                            1.0e-13);
                        // the solvers on the option out of the money or at the forward, and in the money where the
                        // time value is more than a millionth of the price, which then fixes s to well within their
                        // accuracy: deeper in, the price's rounding can be all of it
                        const bool outOfTheMoney = w * (forward - strike) <= 0.0;
                        if (outOfTheMoney || value - discount * w * (LD(forward) - LD(strike)) > 1.0e-6L * value)
                        {
                            const Real price = Real(value);
                            BOOST_CHECK_SMALL(blackFormulaImpliedStdDev(type, strike, forward, price, discount,
                                                                        displacement, Null<Real>(), 1.0e-9 * s) /
                                                      s -
                                                  1.0,
                                              2.0e-9);
                            BOOST_CHECK_SMALL(blackFormulaImpliedStdDevLiRS(type, strike, forward, price, discount,
                                                                            displacement, Null<Real>(), 1.0,
                                                                            1.0e-9 * s) /
                                                      s -
                                                  1.0,
                                              2.0e-9);
                            if (outOfTheMoney && std::fabs(c) <= 1.0L / 32.0L)
                            {
                                const Real atTheForward =
                                    Real(discount * fe * s * invSqrt2Pi * (1.0L - s2 / 24.0L + s2 * s2 / 640.0L));
                                BOOST_CHECK_SMALL(blackFormulaImpliedStdDevApproximation(type, strike, forward, price,
                                                                                         discount, displacement) /
                                                          s -
                                                      1.0,
                                                  1.0e-7 + s * s / 12.0);
                                BOOST_CHECK_SMALL(blackFormulaImpliedStdDevApproximationRS(type, strike, forward, price,
                                                                                           discount, displacement) /
                                                          s -
                                                      1.0,
                                                  5.0e-5);
                                BOOST_CHECK_SMALL(blackFormulaImpliedStdDevChambers(type, strike, forward, price,
                                                                                    atTheForward, discount,
                                                                                    displacement) /
                                                          s -
                                                      1.0,
                                                  1.0e-12 + s * s / 12.0);
                            }
                        }
                    }
                }
            }
        }
    }

    // The default guess is the approximation's on the same inputs and displacement, which it took a second time
    // (#674): from it and from that guess given explicitly, the solve is the same to the bit.
    for (Real forward : {0.001, 0.03, 1.0})
    {
        for (Real displacement : {0.02, 1.0, 5.0})
        {
            for (Real m : {0.8, 1.0, 1.25})
            {
                for (Real s : {0.01, 0.2, 1.0})
                {
                    // the strike at m times the forward's sum, and the option out of the money or at the forward
                    const Real strike = (forward + displacement) * m - displacement;
                    const Option::Type type = strike >= forward ? Option::Call : Option::Put;
                    const Real price = blackFormula(type, strike, forward, s, discount, displacement);
                    const Real guess =
                        blackFormulaImpliedStdDevApproximation(type, strike, forward, price, discount, displacement);
                    BOOST_TEST_CONTEXT(type << ", forward " << forward << ", strike " << std::setprecision(17) << strike
                                            << ", displacement " << displacement << ", stdDev " << s)
                    {
                        BOOST_CHECK_EQUAL(
                            blackFormulaImpliedStdDev(type, strike, forward, price, discount, displacement),
                            blackFormulaImpliedStdDev(type, strike, forward, price, discount, displacement, guess));
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testStdDevSecondDerivativeWhereTheVarianceUnderflows)
{
    BOOST_TEST_MESSAGE("Testing blackFormulaStdDevSecondDerivative where s^2 underflows or x / s^2 overflows...");

    // #652: the second derivative by the standard deviation s took d1's derivative as -x / (s s) + 1/2. Below about
    // 1.6e-162 s s is 0, and at the forward that was 0 / 0; from about 1e-155 at strikes 2 % from the forward, and
    // from 1.6e-154 at a hundredth of it or a hundred times it, x / s^2 overflowed while the density at d1 was 0, and
    // 0 times an infinite factor was NaN, as at an infinite s, where d1 is infinite. Where s^2 is subnormal, or 0,
    // while d1 isn't large, as where a displacement is far larger than the forward less the strike (#651), the value
    // lost its digits or was infinite. Against D F n(d1) d1 d2 / s in long double on the exact inputs, 0 where the
    // library's density at d1 is 0 (from an exponent of -690 down): a forward of 1 and strikes from 1e-300 to 100 at
    // s from 1 down to the least double and at an infinite s; and a strike of 0 beside a displacement of 1, with
    // forwards of a s for a from -10 to 10 at s from 1e-150 to 1e-308, and from the least double to 1e-312 at s from
    // 1e-155 to 1e-160, most of them with x / s below s; and at a discount of 1e-3, forwards of a s at standard
    // deviations of 1e-309 and 1e-310, where the value over D F leaves a double's range but the value doesn't.
    using LD = long double;
    const LD invSqrt2Pi = 1.0L / std::sqrt(2.0L * std::acos(-1.0L));
    const Real least = std::numeric_limits<Real>::denorm_min();
    // Within 2e-14 relatively, plus 2 least doubles where the value is subnormal: at a = 10 the rounding of x / s
    // moves the density by up to about 9e-15 of itself.
    const LD relativeTolerance = 2.0e-14L, absoluteTolerance = 2.0L * least;
    const auto checkRow = [&](Real forward, Real strike, Real displacement, Real s, Real discount)
    {
        const LD fe = LD(forward) + LD(displacement), ke = LD(strike) + LD(displacement);
        const LD x = std::log1p((LD(forward) - LD(strike)) / ke);
        const LD d1 = x / s + 0.5L * s, d2 = x / s - 0.5L * s;
        const LD expected =
            0.5L * d1 * d1 >= 690.0L ? 0.0L : discount * fe * invSqrt2Pi * std::exp(-0.5L * d1 * d1) * d1 * d2 / s;
        BOOST_TEST_CONTEXT("forward " << std::setprecision(17) << forward << ", strike " << strike << ", displacement "
                                      << displacement << ", stdDev " << s << ", discount " << discount)
        {
            const Real volga = blackFormulaStdDevSecondDerivative(strike, forward, s, discount, displacement);
            BOOST_CHECK(std::isfinite(volga));
            BOOST_CHECK_LE(std::fabs(LD(volga) - expected),
                           relativeTolerance * std::fabs(expected) + absoluteTolerance);
        }
    };
    // s^2 is normal from 2^-511 up, and 2^-537's square is the least double
    const Real s511 = std::ldexp(1.0, -511), above511 = std::nextafter(s511, 1.0), below511 = std::nextafter(s511, 0.0);
    const Real s537 = std::ldexp(1.0, -537), infinity = std::numeric_limits<Real>::infinity();
    const Real stdDevs[] = {1.0,      1.0e-8,   1.0e-100, 1.0e-150, above511,
                            s511,     below511, 1.0e-155, 1.0e-160, s537,
                            1.0e-162, 1.0e-200, 1.0e-300, 3.0e-308, QL_MIN_POSITIVE_REAL,
                            1.0e-308, 1.0e-310, least,    infinity};
    for (Real s : stdDevs)
        for (Real strike :
             {1.0, std::nextafter(1.0, 0.0), std::nextafter(1.0, 2.0), 0.98, 1.02, 0.5, 2.0, 0.01, 100.0, 1.0e-300})
            checkRow(1.0, strike, 0.0, s, 0.97);
    for (Real s : {1.0e-150, 1.0e-155, 1.0e-160, 1.0e-200, 1.0e-300, 3.0e-308, 1.0e-308})
        for (Real a : {0.5, 1.0, 2.0, 5.0, 10.0, -1.0, -10.0})
            checkRow(a * s, 0.0, 1.0, s, 0.97);
    for (Real s : {1.0e-155, 1.0e-157, 1.0e-158, 1.0e-160})
        for (Real forward : {least, 1.0e-320, 1.0e-315, 1.0e-312})
            checkRow(forward, 0.0, 1.0, s, 0.97);
    for (Real s : {1.0e-309, 1.0e-310})
        for (Real a : {1.0, 2.0, -1.0})
            checkRow(a * s, 0.0, 1.0, s, 1.0e-3);
}

BOOST_AUTO_TEST_CASE(testChambersSecondOrderStep)
{
    BOOST_TEST_MESSAGE("Testing the Chambers-Nawalkha approximation's second-order step...");

    // #653: the approximation's second-order step was (-vega + sqrt(vega^2 + 2 volga dc)) / volga, vega and volga the
    // first and second derivatives by the standard deviation at its first guess s0, and dc the price less the price at
    // s0. Near the forward volga is about -vega s0 / 4, and where 2 volga dc was below about 1e-16 of vega^2 the square
    // root was vega to its last digits, so the step was 0 or an ulp of vega over volga, wherever dc / vega lay: a call
    // struck two ulps below a forward of 0.23565574091611993, at s = 2.376e-8 with the at-the-money price taken at
    // 1.3 s, came out 0.764 of s off. #685: vega^2 overflowed from vega of about 1.3e154, from forwards of about
    // 3.4e154 near the forward, and vega^2 + 2 volga dc was infinite or NaN: an option was refused, came back infinite
    // or took the first-order step, up to 8.41e-2 of s off on the rows below.
    //
    // Strikes up to four ulps either side of three forwards, and u = -2 to 2 standard deviations from them, calls and
    // puts, at the forwards and strikes as given and multiplied by 2^600, about 4.1e180, with the at-the-money price
    // taken at 1.3 s, so that s0 is about 1.3 s: against s, within 1e-14 near the forward, where the approximation is
    // within 6.7e-16, and within 1e-2 at u standard deviations, where its second-order step leaves it up to 5.24e-3
    // off. A refusal fails its check.
    const Real discount = 0.97;
    const auto check = [discount](Option::Type type, Real strike, Real forward, Real s, Real tolerance)
    {
        const Real price = blackFormula(type, strike, forward, s, discount);
        const Real priceAtTheForward = blackFormula(type, forward, forward, 1.3 * s, discount);
        BOOST_TEST_CONTEXT(type << " struck at " << std::setprecision(17) << strike << " on a forward of " << forward
                                << ", stdDev " << s)
        {
            try
            {
                const Real approximation =
                    blackFormulaImpliedStdDevChambers(type, strike, forward, price, priceAtTheForward, discount);
                BOOST_CHECK_LE(std::fabs(approximation / s - 1.0), tolerance);
            }
            catch (const std::exception& e)
            {
                BOOST_ERROR("the approximation refuses: " << e.what());
            }
        }
    };
    for (Real forward : {0.23565574091611993, 0.6408, 1.0})
        for (Real factor : {1.0, std::ldexp(1.0, 600)})
        {
            const Real f = factor * forward;
            for (int j = -4; j <= 4; ++j)
            {
                Real strike = f;
                for (int k = 0; k < std::abs(j); ++k)
                    strike = std::nextafter(strike, j > 0 ? 2.0 * f : 0.0);
                for (Real s : {8.8e-9, 1.0e-8, 2.376e-8, 2.95e-8, 5.0e-8})
                    for (Option::Type type : {Option::Call, Option::Put})
                        check(type, strike, f, s, 1.0e-14);
            }
            for (Real u : {-2.0, -1.0, -0.5, 0.5, 1.0, 2.0})
                for (Real s : {1.0e-13, 1.0e-8, 1.0e-4, 0.01, 0.2})
                    for (Option::Type type : {Option::Call, Option::Put})
                        check(type, f * std::exp(u * s), f, s, 1.0e-2);
        }
}

BOOST_AUTO_TEST_CASE(testValueFarOutOfTheMoney)
{
    BOOST_TEST_MESSAGE("Testing Black's value from two standard deviations out of the money...");

    // #660: out of the money Black's value was the difference of two terms about z / s times it, z = |x| / s the
    // number of standard deviations to the strike, and each kept its rounding: about z^3 QL_EPSILON / s of the
    // value, and z^4 QL_EPSILON where the form near the forward took it. From z = 2 where s <= z / 4, and below z = 8
    // where |x| <= 6, the three take it as min(F, K) n(z - s / 2) [M(z - s / 2) - M(z + s / 2)], M the Mills ratio,
    // from a series. Against Black's formula in 60 digits: calls and puts at a forward of 1 and of 100 beside a
    // displacement of 50, s from 2^-30 to 0.45 and z from 2.01 to 30, either side of the series' switch at z = 8;
    // below z = 8 beyond |x| = 6, where the two terms stay; gap options whose second strike lies 2^-20 from the
    // first; and at a forward of 1 from z = 8 to 16 beyond |x| = 6, where the series' terms come from ratios taken
    // backward: blackFormula(), blackFormulaT() and, without a displacement, BlackCalculator are within 4 z^2
    // QL_EPSILON of the value, relatively, and within 10 z^2 QL_EPSILON where the two terms stay.
    struct Case
    {
        Option::Type type;
        Real strike, forward, stdDev, displacement, secondStrike, value;
    };
    const Option::Type call = Option::Call, put = Option::Put;
    const Real discount = 0.97;
    const Case cases[] = {
        {call, 1.0000000018719584, 1, 9.313225746154785e-10, 0, Null<Real>(), 7.46725749425066e-12},
        {put, 0.9999999981280416, 1, 9.313225746154785e-10, 0, Null<Real>(), 7.467257404759207e-12},
        {call, 1.0000000037252903, 1, 9.313225746154785e-10, 0, Null<Real>(), 6.454904490367858e-15},
        {put, 0.9999999962747097, 1, 9.313225746154785e-10, 0, Null<Real>(), 6.4549040399804955e-15},
        {call, 1.0000000074412674, 1, 9.313225746154785e-10, 0, Null<Real>(), 7.406211527349305e-26},
        {put, 0.9999999925587326, 1, 9.313225746154785e-10, 0, Null<Real>(), 7.406207848370973e-26},
        {call, 1.0000000074598938, 1, 9.313225746154785e-10, 0, Null<Real>(), 6.281012983068527e-26},
        {put, 0.9999999925401062, 1, 9.313225746154785e-10, 0, Null<Real>(), 6.281009840202163e-26},
        {call, 1.0000000149011612, 1, 9.313225746154785e-10, 0, Null<Real>(), 3.57954302876038e-68},
        {put, 0.9999999850988389, 1, 9.313225746154785e-10, 0, Null<Real>(), 3.5795360952606325e-68},
        {call, 1.0000000279396777, 1, 9.313225746154785e-10, 0, Null<Real>(), 1.4742792639395205e-208},
        {put, 0.9999999720603232, 1, 9.313225746154785e-10, 0, Null<Real>(), 1.474284341740175e-208},
        {call, 1.0000000299513345, 1, 1.4901161193847656e-08, 0, Null<Real>(), 1.1947611629238285e-10},
        {put, 0.9999999700486665, 1, 1.4901161193847656e-08, 0, Null<Real>(), 1.1947611491447425e-10},
        {call, 1.0000000596046466, 1, 1.4901161193847656e-08, 0, Null<Real>(), 1.0327847132072611e-13},
        {put, 0.999999940395357, 1, 1.4901161193847656e-08, 0, Null<Real>(), 1.032784651648497e-13},
        {call, 1.000000119060285, 1, 1.4901161193847656e-08, 0, Null<Real>(), 1.1849937543001985e-24},
        {put, 0.9999998809397291, 1, 1.4901161193847656e-08, 0, Null<Real>(), 1.1849935637919613e-24},
        {call, 1.0000001193583083, 1, 1.4901161193847656e-08, 0, Null<Real>(), 1.0049617721943397e-24},
        {put, 0.999999880641706, 1, 1.4901161193847656e-08, 0, Null<Real>(), 1.0049616942321324e-24},
        {call, 1.0000002384186075, 1, 1.4901161193847656e-08, 0, Null<Real>(), 5.727258477844724e-67},
        {put, 0.9999997615814493, 1, 1.4901161193847656e-08, 0, Null<Real>(), 5.7272571123600586e-67},
        {call, 1.0000004470349357, 1, 1.4901161193847656e-08, 0, Null<Real>(), 2.3588514118550546e-207},
        {put, 0.9999995529652641, 1, 1.4901161193847656e-08, 0, Null<Real>(), 2.3588503573665367e-207},
        {call, 1.0000020100020202, 1, 1e-06, 0, Null<Real>(), 8.017914484289708e-09},
        {put, 0.99999799000202, 1, 1e-06, 0, Null<Real>(), 8.017898370724407e-09},
        {call, 1.000004000008, 1, 1e-06, 0, Null<Real>(), 6.930914543478817e-12},
        {put, 0.999996000008, 1, 1e-06, 0, Null<Real>(), 6.930886819234631e-12},
        {call, 1.00000799003192, 1, 1e-06, 0, Null<Real>(), 7.952389495919053e-23},
        {put, 0.99999201003192, 1, 1e-06, 0, Null<Real>(), 7.952325952939584e-23},
        {call, 1.00000801003208, 1, 1e-06, 0, Null<Real>(), 6.744211133651697e-23},
        {put, 0.99999199003208, 1, 1e-06, 0, Null<Real>(), 6.744157107765349e-23},
        {call, 1.0000160001280007, 1, 1e-06, 0, Null<Real>(), 3.843528389363618e-65},
        {put, 0.9999840001279993, 1, 1e-06, 0, Null<Real>(), 3.843466893337518e-65},
        {call, 1.0000300004500045, 1, 1e-06, 0, Null<Real>(), 1.5830217794737488e-205},
        {put, 0.9999700004499955, 1, 1e-06, 0, Null<Real>(), 1.5829742877897281e-205},
        {call, 1.002012021404114, 1, 0.001, 0, Null<Real>(), 8.02596768516176e-06},
        {put, 0.9979920186972463, 1, 0.001, 0, Null<Real>(), 8.009851692114213e-06},
        {call, 1.004008010677342, 1, 0.001, 0, Null<Real>(), 6.944775561888915e-09},
        {put, 0.9960079893439915, 1, 0.001, 0, Null<Real>(), 6.917051943843821e-09},
        {call, 1.0080220052338198, 1, 0.001, 0, Null<Real>(), 7.984189967177073e-20},
        {put, 0.9920418352058108, 1, 0.001, 0, Null<Real>(), 7.920650467670501e-20},
        {call, 1.0080421658755303, 1, 0.001, 0, Null<Real>(), 6.771247914718533e-20},
        {put, 0.9920219945675137, 1, 0.001, 0, Null<Real>(), 6.717226862075136e-20},
        {call, 1.016128685406095, 1, 0.001, 0, Null<Real>(), 3.874368465734754e-62},
        {put, 0.9841273200552851, 1, 0.001, 0, Null<Real>(), 3.8128718550970668e-62},
        {call, 1.030454533953517, 1, 0.001, 0, Null<Real>(), 1.606921783187737e-202},
        {put, 0.9704455335485082, 1, 0.001, 0, Null<Real>(), 1.5594300672590115e-202},
        {call, 1.1281735526803525, 1, 0.06, 0, Null<Real>(), 0.0005107946266898887},
        {put, 0.8863884440688815, 1, 0.06, 0, Null<Real>(), 0.00045276245439039456},
        {call, 1.2712491503214047, 1, 0.06, 0, Null<Real>(), 4.6868216189131804e-07},
        {put, 0.7866278610665535, 1, 0.06, 0, Null<Real>(), 3.6867844652861856e-07},
        {call, 1.6151050483868001, 1, 0.06, 0, Null<Real>(), 6.061186561255617e-18},
        {put, 0.6191547732445146, 1, 0.06, 0, Null<Real>(), 3.75281259092695e-18},
        {call, 1.6170443377857888, 1, 0.06, 0, Null<Real>(), 5.143416735495802e-18},
        {put, 0.6184122331297949, 1, 0.06, 0, Null<Real>(), 3.180751829315122e-18},
        {call, 2.611696473423118, 1, 0.06, 0, Null<Real>(), 3.7251629515511605e-60},
        {put, 0.38289288597511206, 1, 0.06, 0, Null<Real>(), 1.4263383932470477e-60},
        {call, 6.049647464412945, 1, 0.06, 0, Null<Real>(), 2.3350794267316095e-200},
        {put, 0.16529888822158656, 1, 0.06, 0, Null<Real>(), 3.8598603314781745e-201},
        {call, 1.2830499281036742, 1, 0.124, 0, Null<Real>(), 0.001124468414940956},
        {put, 0.7793928966411953, 1, 0.124, 0, Null<Real>(), 0.000876402695102365},
        {call, 1.6421395578187052, 1, 0.124, 0, Null<Real>(), 1.0994027659254127e-06},
        {put, 0.6089616410728969, 1, 0.124, 0, Null<Real>(), 6.694941125380196e-07},
        {call, 2.6932805879736987, 1, 0.124, 0, Null<Real>(), 1.6152782157442122e-17},
        {put, 0.3712944000210369, 1, 0.124, 0, Null<Real>(), 5.9974375598179885e-18},
        {call, 2.6999682130593494, 1, 0.124, 0, Null<Real>(), 1.3715740647985015e-17},
        {put, 0.3703747307702169, 1, 0.124, 0, Null<Real>(), 5.079963749811603e-18},
        {call, 7.271771976378781, 1, 0.124, 0, Null<Real>(), 1.2827442186740566e-59},
        {put, 0.13751806344428075, 1, 0.124, 0, Null<Real>(), 1.7640050084640237e-60},
        {call, 41.26439410861079, 1, 0.124, 0, Null<Real>(), 1.25851073130208e-199},
        {put, 0.024233967845691123, 1, 0.124, 0, Null<Real>(), 3.049870859583215e-201},
        {call, 1.4948113326760426, 1, 0.2, 0, Null<Real>(), 0.0019528757405553737},
        {put, 0.6689807456903467, 1, 0.2, 0, Null<Real>(), 0.0013064362691573206},
        {call, 2.225540928492468, 1, 0.2, 0, Null<Real>(), 2.0585503960204606e-06},
        {put, 0.44932896411722156, 1, 0.2, 0, Null<Real>(), 9.249663170269709e-07},
        {call, 4.943136259010431, 1, 0.2, 0, Null<Real>(), 3.518983789202101e-17},
        {put, 0.2023007150930107, 1, 0.2, 0, Null<Real>(), 7.118929369562954e-18},
        {call, 4.962948401916101, 1, 0.2, 0, Null<Real>(), 2.990329785540851e-17},
        {put, 0.20149312848264125, 1, 0.2, 0, Null<Real>(), 6.025309036834534e-18},
        {call, 24.532530197109352, 1, 0.2, 0, Null<Real>(), 3.7885483283857174e-59},
        {put, 0.04076220397836621, 1, 0.2, 0, Null<Real>(), 1.5442957974355764e-60},
        {call, 403.4287934927351, 1, 0.2, 0, Null<Real>(), 6.327426838999422e-199},
        {put, 0.0024787521766663585, 1, 0.2, 0, Null<Real>(), 1.5684123049866945e-201},
        {call, 2.470696266035941, 1, 0.45, 0, Null<Real>(), 0.005559442598952654},
        {put, 0.404744206621735, 1, 0.45, 0, Null<Real>(), 0.002250152183972169},
        {call, 6.0496474644129465, 1, 0.45, 0, Null<Real>(), 7.496604411274932e-06},
        {put, 0.16529888822158653, 1, 0.45, 0, Null<Real>(), 1.239180374620788e-06},
        {call, 36.43391239059426, 1, 0.45, 0, Null<Real>(), 2.1075597453729722e-16},
        {put, 0.027446956266441454, 1, 0.45, 0, Null<Real>(), 5.784610016016447e-18},
        {call, 36.76329761225984, 1, 0.45, 0, Null<Real>(), 1.795421072837514e-16},
        {put, 0.027201041934456924, 1, 0.45, 0, Null<Real>(), 4.883732389226088e-18},
        {call, 1339.430764394418, 1, 0.45, 0, Null<Real>(), 6.172908194135586e-58},
        {put, 0.0007465858083766792, 1, 0.45, 0, Null<Real>(), 4.608605654153731e-61},
        {call, 729416.3698477013, 1, 0.45, 0, Null<Real>(), 5.932145632522491e-197},
        {put, 1.3709590863840845e-06, 1, 0.45, 0, Null<Real>(), 8.132728956660367e-203},
        {call, 100.00000028079376, 100.0, 9.313225746154785e-10, 50.0, Null<Real>(), 1.1200885954283946e-09},
        {put, 99.99999971920624, 100.0, 9.313225746154785e-10, 50.0, Null<Real>(), 1.120088582004677e-09},
        {call, 100.00000055879354, 100.0, 9.313225746154785e-10, 50.0, Null<Real>(), 9.682356735551787e-13},
        {put, 99.99999944120646, 100.0, 9.313225746154785e-10, 50.0, Null<Real>(), 9.682356059970742e-13},
        {call, 100.0000011161901, 100.0, 9.313225746154785e-10, 50.0, Null<Real>(), 1.1109318162930618e-23},
        {put, 99.9999988838099, 100.0, 9.313225746154785e-10, 50.0, Null<Real>(), 1.1109312644462707e-23},
        {call, 100.00000111898407, 100.0, 9.313225746154785e-10, 50.0, Null<Real>(), 9.421518733414204e-24},
        {put, 99.99999888101593, 100.0, 9.313225746154785e-10, 50.0, Null<Real>(), 9.421514019115014e-24},
        {call, 100.00000223517418, 100.0, 9.313225746154785e-10, 50.0, Null<Real>(), 5.36931454314057e-66},
        {put, 99.99999776482585, 100.0, 9.313225746154785e-10, 50.0, Null<Real>(), 5.369311435859143e-66},
        {call, 100.00000419095164, 100.0, 9.313225746154785e-10, 50.0, Null<Real>(), 2.2114235459319642e-206},
        {put, 99.99999580904847, 100.0, 9.313225746154785e-10, 50.0, Null<Real>(), 2.211421862581088e-206},
        {call, 100.00000449270019, 100.0, 1.4901161193847656e-08, 50.0, Null<Real>(), 1.7921417300311415e-08},
        {put, 99.99999550729999, 100.0, 1.4901161193847656e-08, 50.0, Null<Real>(), 1.7921417538617785e-08},
        {call, 100.00000894069697, 100.0, 1.4901161193847656e-08, 50.0, Null<Real>(), 1.5491771025538776e-11},
        {put, 99.99999105930354, 100.0, 1.4901161193847656e-08, 50.0, Null<Real>(), 1.5491769447297583e-11},
        {call, 100.00001785904274, 100.0, 1.4901161193847656e-08, 50.0, Null<Real>(), 1.7774906459820725e-22},
        {put, 99.99998214095936, 100.0, 1.4901161193847656e-08, 50.0, Null<Real>(), 1.777490283201308e-22},
        {call, 100.00001790374625, 100.0, 1.4901161193847656e-08, 50.0, Null<Real>(), 1.507442645938371e-22},
        {put, 99.9999820962559, 100.0, 1.4901161193847656e-08, 50.0, Null<Real>(), 1.5074425944667035e-22},
        {call, 100.00003576279113, 100.0, 1.4901161193847656e-08, 50.0, Null<Real>(), 8.590887716767086e-65},
        {put, 99.9999642372174, 100.0, 1.4901161193847656e-08, 50.0, Null<Real>(), 8.590885668540087e-65},
        {call, 100.00006705524035, 100.0, 1.4901161193847656e-08, 50.0, Null<Real>(), 3.538277582785101e-205},
        {put, 99.9999329447896, 100.0, 1.4901161193847656e-08, 50.0, Null<Real>(), 3.5382750710471384e-205},
        {call, 100.00030150030301, 100.0, 1e-06, 50.0, Null<Real>(), 1.2026871729401176e-06},
        {put, 99.999698500303, 100.0, 1e-06, 50.0, Null<Real>(), 1.202684755383772e-06},
        {call, 100.00060000119998, 100.0, 1e-06, 50.0, Null<Real>(), 1.0396371817128228e-09},
        {put, 99.9994000012, 100.0, 1e-06, 50.0, Null<Real>(), 1.0396330227419437e-09},
        {call, 100.00119850478802, 100.0, 1e-06, 50.0, Null<Real>(), 1.192858423864716e-20},
        {put, 99.99880150478799, 100.0, 1e-06, 50.0, Null<Real>(), 1.1928488928246829e-20},
        {call, 100.001201504812, 100.0, 1e-06, 50.0, Null<Real>(), 1.0116316704677596e-20},
        {put, 99.99879850481199, 100.0, 1e-06, 50.0, Null<Real>(), 1.0116235658683259e-20},
        {call, 100.00240001920011, 100.0, 1e-06, 50.0, Null<Real>(), 5.765292584595834e-63},
        {put, 99.9976000191999, 100.0, 1e-06, 50.0, Null<Real>(), 5.765200342620756e-63},
        {call, 100.00450006750066, 100.0, 1e-06, 50.0, Null<Real>(), 2.374532674071941e-203},
        {put, 99.99550006749934, 100.0, 1e-06, 50.0, Null<Real>(), 2.3744614360176357e-203},
        {call, 100.3018032106171, 100.0, 0.001, 50.0, Null<Real>(), 0.001203895152774178},
        {put, 99.69880280458693, 100.0, 0.001, 50.0, Null<Real>(), 0.001201477753816878},
        {call, 100.60120160160128, 100.0, 0.001, 50.0, Null<Real>(), 1.0417163342836911e-06},
        {put, 99.40119840159872, 100.0, 0.001, 50.0, Null<Real>(), 1.0375577915764774e-06},
        {call, 101.20330078507297, 100.0, 0.001, 50.0, Null<Real>(), 1.19762849507659e-17},
        {put, 98.80627528087163, 100.0, 0.001, 50.0, Null<Real>(), 1.1880975701513485e-17},
        {call, 101.20632488132955, 100.0, 0.001, 50.0, Null<Real>(), 1.0156871872075339e-17},
        {put, 98.80329918512706, 100.0, 0.001, 50.0, Null<Real>(), 1.0075840293113448e-17},
        {call, 102.41930281091425, 100.0, 0.001, 50.0, Null<Real>(), 5.811552698596397e-60},
        {put, 97.61909800829278, 100.0, 0.001, 50.0, Null<Real>(), 5.719307782651981e-60},
        {call, 104.56818009302754, 100.0, 0.001, 50.0, Null<Real>(), 2.410382674783896e-200},
        {put, 95.56683003227621, 100.0, 0.001, 50.0, Null<Real>(), 2.3391451008845478e-200},
        {call, 119.22603290205288, 100.0, 0.06, 50.0, Null<Real>(), 0.07661919400348313},
        {put, 82.95826661033223, 100.0, 0.06, 50.0, Null<Real>(), 0.0679143681585593},
        {call, 140.6873725482107, 100.0, 0.06, 50.0, Null<Real>(), 7.030232428369788e-05},
        {put, 67.99417915998302, 100.0, 0.06, 50.0, Null<Real>(), 5.530176697929276e-05},
        {call, 192.26575725802002, 100.0, 0.06, 50.0, Null<Real>(), 9.091779841883444e-16},
        {put, 42.873215986677195, 100.0, 0.06, 50.0, Null<Real>(), 5.629218886390439e-16},
        {call, 192.55665066786833, 100.0, 0.06, 50.0, Null<Real>(), 7.715125103243693e-16},
        {put, 42.761834969469234, 100.0, 0.06, 50.0, Null<Real>(), 4.771127743972703e-16},
        {call, 341.75447101346765, 100.0, 0.06, 50.0, Null<Real>(), 5.5877444273268364e-58},
        {put, 7.4339328962668105, 100.0, 0.06, 50.0, Null<Real>(), 2.1395075898705827e-58},
        {call, 857.4471196619418, 100.0, 0.06, 50.0, Null<Real>(), 3.5026191400973076e-198},
        {put, -25.205166766762016, 100.0, 0.06, 50.0, Null<Real>(), 5.789790497217288e-199},
        {call, 142.45748921555113, 100.0, 0.124, 50.0, Null<Real>(), 0.1686702622411434},
        {put, 66.90893449617928, 100.0, 0.124, 50.0, Null<Real>(), 0.13146040426535463},
        {call, 196.32093367280578, 100.0, 0.124, 50.0, Null<Real>(), 0.00016491041488881207},
        {put, 41.34424616093453, 100.0, 0.124, 50.0, Null<Real>(), 0.00010042411688070309},
        {call, 353.9920881960548, 100.0, 0.124, 50.0, Null<Real>(), 2.4229173236163246e-15},
        {put, 5.694160003155538, 100.0, 0.124, 50.0, Null<Real>(), 8.996156339726986e-16},
        {call, 354.9952319589024, 100.0, 0.124, 50.0, Null<Real>(), 2.057361097197749e-15},
        {put, 5.556209615532531, 100.0, 0.124, 50.0, Null<Real>(), 7.619945624717397e-16},
        {call, 1040.765796456817, 100.0, 0.124, 50.0, Null<Real>(), 1.9241163280110992e-57},
        {put, -29.372290483357887, 100.0, 0.124, 50.0, Null<Real>(), 2.646007512696058e-58},
        {call, 6139.659116291618, 100.0, 0.124, 50.0, Null<Real>(), 1.8877660969530987e-197},
        {put, -46.36490482314633, 100.0, 0.124, 50.0, Null<Real>(), 4.5748062893745e-199},
        {call, 174.2216999014064, 100.0, 0.2, 50.0, Null<Real>(), 0.292931361083306},
        {put, 50.34711185355201, 100.0, 0.2, 50.0, Null<Real>(), 0.19596544037359812},
        {call, 283.8311392738702, 100.0, 0.2, 50.0, Null<Real>(), 0.0003087825594030691},
        {put, 17.39934461758324, 100.0, 0.2, 50.0, Null<Real>(), 0.00013874494755404586},
        {call, 691.4704388515646, 100.0, 0.2, 50.0, Null<Real>(), 5.278475683803157e-15},
        {put, -19.654892736048396, 100.0, 0.2, 50.0, Null<Real>(), 1.0678394054344414e-15},
        {call, 694.4422602874151, 100.0, 0.2, 50.0, Null<Real>(), 4.485494678311287e-15},
        {put, -19.77603072760381, 100.0, 0.2, 50.0, Null<Real>(), 9.037963555251819e-16},
        {call, 3629.8795295664027, 100.0, 0.2, 50.0, Null<Real>(), 5.6828224925786e-57},
        {put, -43.88566940324507, 100.0, 0.2, 50.0, Null<Real>(), 2.316443696153386e-58},
        {call, 60464.31902391027, 100.0, 0.2, 50.0, Null<Real>(), 9.49114025849906e-197},
        {put, -49.628187173500045, 100.0, 0.2, 50.0, Null<Real>(), 2.352618457481166e-199},
        {call, 320.60443990539113, 100.0, 0.45, 50.0, Null<Real>(), 0.8339163898428984},
        {put, 10.71163099326025, 100.0, 0.45, 50.0, Null<Real>(), 0.3375228275958254},
        {call, 857.447119661942, 100.0, 0.45, 50.0, Null<Real>(), 0.0011244906616912397},
        {put, -25.20516676676202, 100.0, 0.45, 50.0, Null<Real>(), 0.00018587705619311826},
        {call, 5415.0868585891385, 100.0, 0.45, 50.0, Null<Real>(), 3.161339618059461e-14},
        {put, -45.88295656003378, 100.0, 0.45, 50.0, Null<Real>(), 8.676915024024629e-16},
        {call, 5464.494641838976, 100.0, 0.45, 50.0, Null<Real>(), 2.6931316092562687e-14},
        {put, -45.91984370983146, 100.0, 0.45, 50.0, Null<Real>(), 7.325598583839135e-16},
        {call, 200864.6146591627, 100.0, 0.45, 50.0, Null<Real>(), 9.259362291203379e-56},
        {put, -49.8880121287435, 100.0, 0.45, 50.0, Null<Real>(), 6.912908481232116e-59},
        {call, 109412405.4771552, 100.0, 0.45, 50.0, Null<Real>(), 8.898218448783729e-195},
        {put, -49.999794356137045, 100.0, 0.45, 50.0, Null<Real>(), 1.2199093425295972e-200},
        {call, 544.5719101259294, 1, 1.1454545454545455, 0, Null<Real>(), 7.227556973189465e-08},
        {put, 0.0018363047770289056, 1, 1.1454545454545455, 0, Null<Real>(), 1.3271997396116398e-10},
        {call, 881.1694978531985, 1, 1.2329545454545454, 0, Null<Real>(), 9.655724423137162e-08},
        {put, 0.0011348554420418653, 1, 1.2329545454545454, 0, Null<Real>(), 1.0957851408453763e-10},
        {call, 1924.6511316769472, 1, 1.375, 0, Null<Real>(), 1.5232851939654103e-07},
        {put, 0.0005195746821548384, 1, 1.375, 0, Null<Real>(), 7.914604204857494e-11},
        {call, 544.5719101259294, 1, 1.05, 0, Null<Real>(), 3.258926342129669e-09},
        {put, 0.0018363047770289056, 1, 1.05, 0, Null<Real>(), 5.984382010038051e-12},
        {call, 1808.0424144560632, 1, 1.25, 0, Null<Real>(), 6.692388178462964e-09},
        {put, 0.0005530843701478336, 1, 1.25, 0, Null<Real>(), 3.701455300469997e-12},
        {call, 8103.083927575384, 1, 1.5, 0, Null<Real>(), 1.56650343760767e-08},
        {put, 0.00012340980408667956, 1, 1.5, 0, Null<Real>(), 1.9332188233627267e-12},
        {call, 544.5719101259294, 1, 0.9000000000000001, 0, Null<Real>(), 3.2527083541108017e-12},
        {put, 0.0018363047770289056, 1, 0.9000000000000001, 0, Null<Real>(), 5.972963888935498e-15},
        {call, 9181.99701760271, 1, 1.3035714285714286, 0, Null<Real>(), 1.7379787335418797e-11},
        {put, 0.00010890876985506645, 1, 1.3035714285714286, 0, Null<Real>(), 1.892811259043124e-15},
        {call, 208981.28886971297, 1, 1.75, 0, Null<Real>(), 9.445241541419035e-11},
        {put, 4.785117392129009e-06, 1, 1.75, 0, Null<Real>(), 4.519658957270363e-16},
        {call, 544.5719101259294, 1, 0.788485607008761, 0, Null<Real>(), 1.3568258793991175e-15},
        {put, 0.0018363047770289056, 1, 0.788485607008761, 0, Null<Real>(), 2.4915458439370468e-18},
        {call, 58689.287886131104, 1, 1.3742193366708386, 0, Null<Real>(), 2.1048739798195783e-14},
        {put, 1.703888453954662e-05, 1, 1.3742193366708386, 0, Null<Real>(), 3.586470471244179e-19},
        {call, 8537894.587940961, 1, 1.9975, 0, Null<Real>(), 2.859113164648573e-13},
        {put, 1.1712489416447161e-07, 1, 1.9975, 0, Null<Real>(), 3.348733268137117e-20},
        {call, 81635.78651888942, 100.0, 1.1454545454545455, 50.0, Null<Real>(), 1.0841335459784195e-05},
        {put, -49.72455428344566, 100.0, 1.1454545454545455, 50.0, Null<Real>(), 1.9907996094175122e-08},
        {call, 132125.42467797978, 100.0, 1.2329545454545454, 50.0, Null<Real>(), 1.4483586634705743e-05},
        {put, -49.82977168369372, 100.0, 1.2329545454545454, 50.0, Null<Real>(), 1.643677711268013e-08},
        {call, 288647.6697515421, 100.0, 1.375, 50.0, Null<Real>(), 2.2849277909481148e-05},
        {put, -49.92206379767678, 100.0, 1.375, 50.0, Null<Real>(), 1.1871906307283809e-08},
        {call, 81635.78651888942, 100.0, 1.05, 50.0, Null<Real>(), 4.888389513194501e-07},
        {put, -49.72455428344566, 100.0, 1.05, 50.0, Null<Real>(), 8.976573015057352e-10},
        {call, 271156.36216840945, 100.0, 1.25, 50.0, Null<Real>(), 1.003858226769445e-06},
        {put, -49.917037344477826, 100.0, 1.25, 50.0, Null<Real>(), 5.552182950704472e-10},
        {call, 1215412.5891363076, 100.0, 1.5, 50.0, Null<Real>(), 2.349755156411505e-06},
        {put, -49.981488529387, 100.0, 1.5, 50.0, Null<Real>(), 2.899828235042223e-10},
        {call, 81635.78651888942, 100.0, 0.9000000000000001, 50.0, Null<Real>(), 4.8790625311662e-10},
        {put, -49.72455428344566, 100.0, 0.9000000000000001, 50.0, Null<Real>(), 8.959445833403609e-13},
        {call, 1377249.5526404064, 100.0, 1.3035714285714286, 50.0, Null<Real>(), 2.606968100312819e-09},
        {put, -49.98366368452174, 100.0, 1.3035714285714286, 50.0, Null<Real>(), 2.839216888567863e-13},
        {call, 31347143.330456946, 100.0, 1.75, 50.0, Null<Real>(), 1.4167862312128551e-08},
        {put, -49.99928223239118, 100.0, 1.75, 50.0, Null<Real>(), 6.779488435891457e-14},
        {call, 81635.78651888942, 100.0, 0.788485607008761, 50.0, Null<Real>(), 2.0352388190986747e-13},
        {put, -49.72455428344566, 100.0, 0.788485607008761, 50.0, Null<Real>(), 3.737318765905763e-16},
        {call, 8803343.182919666, 100.0, 1.3742193366708386, 50.0, Null<Real>(), 3.157310969729366e-12},
        {put, -49.99744416731907, 100.0, 1.3742193366708386, 50.0, Null<Real>(), 5.3797057068824647e-17},
        {call, 1280684138.1911442, 100.0, 1.9975, 50.0, Null<Real>(), 4.288669746972859e-11},
        {put, -49.99998243126588, 100.0, 1.9975, 50.0, Null<Real>(), 5.023099899495076e-18},
        {call, 1.004008010677342, 1, 0.001, 0, 1.0040070531806886, 6.974128829951374e-09},
        {put, 0.9960079893439915, 1, 0.001, 0, 0.9960089392112299, 6.946294629962148e-09},
        {call, 1.016128685406095, 1, 0.001, 0, 1.0161277163502656, 3.933941380293952e-62},
        {put, 0.9841273200552851, 1, 0.001, 0, 0.9841282585922343, 3.871502824089518e-62},
        {call, 1.6421395578187052, 1, 0.124, 0, 1.642137991752385, 1.0994397207485172e-06},
        {put, 0.6089616410728969, 1, 0.124, 0, 0.6089622218239736, 6.695172550870845e-07},
        {call, 7.271771976378781, 1, 0.124, 0, 7.271765041476612, 1.2829026739162397e-59},
        {put, 0.13751806344428075, 1, 0.124, 0, 0.1375181945917259, 1.7642245953307686e-60},
        {call, 544.5719101259294, 1, 0.7865168539325844, 0, Null<Real>(), 1.1482359087664484e-15},
        {put, 0.0018363047770289056, 1, 0.7865168539325844, 0, Null<Real>(), 2.1085110844239573e-18},
        {call, 47525.03363076299, 1, 1.344445926966292, 0, Null<Real>(), 1.5870292878976573e-14},
        {put, 2.1041542185310504e-05, 1, 1.344445926966292, 0, Null<Real>(), 3.3393543710621824e-19},
        {call, 4147530.8946487186, 1, 1.902375, 0, Null<Real>(), 1.6835633161952815e-13},
        {put, 2.41107305864854e-07, 1, 1.902375, 0, Null<Real>(), 4.0591941542074365e-20},
        {call, 544.5719101259294, 1, 0.525, 0, Null<Real>(), 1.677651666110754e-33},
        {put, 0.0018363047770289056, 1, 0.525, 0, Null<Real>(), 3.080679768669685e-36},
        {call, 622964442.1984433, 1, 1.6874999999999998, 0, Null<Real>(), 4.199701531243669e-30},
        {put, 1.6052280551856172e-09, 1, 1.6874999999999998, 0, Null<Real>(), 6.741478721358333e-39},
        {call, 712641781603969.2, 1, 2.8499999999999996, 0, Null<Real>(), 3.9582039642954596e-27},
        {put, 1.403229540863101e-15, 1, 2.8499999999999996, 0, Null<Real>(), 5.554268731460825e-42},
        {call, 544.5719101259294, 1, 0.3939962476547843, 0, Null<Real>(), 4.072730209138063e-58},
        {put, 0.0018363047770289056, 1, 0.3939962476547843, 0, Null<Real>(), 7.478773938590181e-61},
        {call, 358163920132344.5, 1, 2.095810623827392, 0, Null<Real>(), 1.0387019815616104e-51},
        {put, 2.7920176874055094e-15, 1, 2.095810623827392, 0, Null<Real>(), 2.900074304463169e-66},
        {call, 2.3556373602689953e+26, 1, 3.797625, 0, Null<Real>(), 4.399223164223075e-46},
        {put, 4.245135592032756e-27, 1, 3.797625, 0, Null<Real>(), 1.8675298831738335e-72},
    };
    for (const Case& c : cases)
    {
        const Real x = std::log((c.forward + c.displacement) / (c.strike + c.displacement));
        const Real z = std::fabs(x) / c.stdDev;
        const Real tolerance = (z < 8.0 && std::fabs(x) > 6.0 ? 10 : 4) * z * z * QL_EPSILON;
        BOOST_TEST_CONTEXT(c.type << " struck at " << std::setprecision(17) << c.strike << " on a forward of "
                                  << c.forward << " beside a displacement of " << c.displacement << ", stdDev "
                                  << c.stdDev << ", second strike " << c.secondStrike)
        {
            if (c.secondStrike == Null<Real>())
            {
                const Real plain = blackFormula(c.type, c.strike, c.forward, c.stdDev, discount, c.displacement);
                BOOST_CHECK_LE(std::fabs(plain / c.value - 1.0), tolerance);
                const Real templated =
                    blackFormulaT<Real>(c.type, c.strike, c.forward, c.stdDev, discount, c.displacement);
                BOOST_CHECK_LE(std::fabs(templated / c.value - 1.0), tolerance);
                if (c.displacement == 0.0)
                {
                    const Real value = BlackCalculator(c.type, c.strike, c.forward, c.stdDev, discount).value();
                    BOOST_CHECK_LE(std::fabs(value / c.value - 1.0), tolerance);
                }
            }
            else
            {
                const BlackCalculator calculator(ext::make_shared<GapPayoff>(c.type, c.strike, c.secondStrike),
                                                 c.forward, c.stdDev, discount);
                BOOST_CHECK_LE(std::fabs(calculator.value() / c.value - 1.0), tolerance);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testValueWhereItsTermsStraddleTheNormalCut)
{
    BOOST_TEST_MESSAGE("Testing Black's formula where its two terms lie either side of the cumulative normal's cut...");

    // #669: the cumulative normal is 0 below about -37.15, as the density is. Out of the money, where one of Black's
    // two arguments lay below that and the other above it, the one term left was the value, about |d| / s times what
    // the option is worth: 124 times at s = 0.3 and 7.4 % high at s = 35, so the value fell as s rose across the cut
    // and Newton's method could stop at either root. Against Black's formula in 60 digits: options whose two
    // arguments' midpoint lies at the cut and s / 4 either side of it, at s from 1e-3 to 0.3 and forwards of 1 and
    // 100; options with one argument at -37.2 and the other s above it, at s from 0.5 to 35; options 37 standard
    // deviations out at s = 0.1, whose arguments lie above the cut but whose solves crossed it; and options at s of
    // 3e154 and 1e200, worth D F and D K to the last digit, where the near argument's square overflows. blackFormula(),
    // blackFormulaT() and BlackCalculator, but where it takes the strike as 0 (#668), are within 1e-12 of the
    // value, relatively, and where s lies below 24, the top of its search, Newton's method from the value comes back
    // within its accuracy, at 1e-9 s and, from s = 0.01, at its default of 1e-6.
    struct Case
    {
        Option::Type type;
        Real strike, forward, stdDev, discount, value;
        bool strikeBelowBlackCalculatorsFloor; // BlackCalculator takes the strike as 0 (#668)
    };
    const Option::Type call = Option::Call, put = Option::Put;
    const Case cases[] = {
        // the two arguments' midpoint at the cut and s / 4 either side, at forwards of 1 and 100
        {call, 70756.90250141038, 1, 0.3, 0.97, 2.9364763519083264e-303, false},
        {put, 1.4132896786713738e-05, 1, 0.3, 0.97, 4.1500917198146206e-308, false},
        {call, 69182.64896072222, 1, 0.3, 0.97, 4.741432210209524e-302, false},
        {put, 1.445449133593801e-05, 1, 0.3, 0.97, 6.853499080241107e-307, false},
        {call, 67643.42061365838, 1, 0.3, 0.97, 7.612953811955884e-301, false},
        {put, 1.4783403780116978e-05, 1, 0.3, 0.97, 1.1254537016152515e-305, false},
        {call, 7075690.250141039, 100, 0.3, 0.97, 2.9364763519083113e-301, false},
        {put, 0.0014132896786713737, 100, 0.3, 0.97, 4.150091719814608e-306, false},
        {call, 6918264.896072222, 100, 0.3, 0.97, 4.74143221020951e-300, false},
        {put, 0.0014454491335938009, 100, 0.3, 0.97, 6.853499080241071e-305, false},
        {call, 6764342.061365838, 100, 0.3, 0.97, 7.612953811955885e-299, false},
        {put, 0.0014783403780116978, 100, 0.3, 0.97, 1.1254537016152464e-303, false},
        {call, 41.154576014185515, 1, 0.1, 0.97, 1.5356192504161194e-304, false},
        {put, 0.024298634486121577, 1, 0.1, 0.97, 3.7313450875713595e-306, false},
        {call, 41.05181807509368, 1, 0.1, 0.97, 3.888593784738813e-304, false},
        {put, 0.024359457068886908, 1, 0.1, 0.97, 9.472403335768614e-306, false},
        {call, 40.94931670999844, 1, 0.1, 0.97, 9.840803600920277e-304, false},
        {put, 0.024420431898338216, 1, 0.1, 0.97, 2.403166741612011e-305, false},
        {call, 4115.457601418551, 100, 0.1, 0.97, 1.535619250416147e-302, false},
        {put, 2.4298634486121573, 100, 0.1, 0.97, 3.731345087571161e-304, false},
        {call, 4105.181807509368, 100, 0.1, 0.97, 3.8885937847387726e-302, false},
        {put, 2.4359457068886905, 100, 0.1, 0.97, 9.472403335768232e-304, false},
        {call, 4094.9316709998443, 100, 0.1, 0.97, 9.840803600920175e-302, false},
        {put, 2.4420431898338215, 100, 0.1, 0.97, 2.4031667416119906e-303, false},
        {call, 3.048578868442592, 1, 0.03, 0.97, 2.4077009279055094e-305, false},
        {put, 0.328021692452019, 1, 0.03, 0.97, 7.897781332899163e-306, false},
        {call, 3.0478930153585577, 1, 0.03, 0.97, 3.182297602136533e-305, false},
        {put, 0.32809550563649253, 1, 0.03, 0.97, 1.0440975408586584e-305, false},
        {call, 3.047207316574108, 1, 0.03, 0.97, 4.205858419806644e-305, false},
        {put, 0.3281693354308012, 1, 0.03, 0.97, 1.380233762544016e-305, false},
        {call, 304.8578868442592, 100, 0.03, 0.97, 2.4077009279054575e-303, false},
        {put, 32.8021692452019, 100, 0.03, 0.97, 7.897781332899626e-304, false},
        {call, 304.78930153585577, 100, 0.03, 0.97, 3.1822976021365564e-303, false},
        {put, 32.80955056364925, 100, 0.03, 0.97, 1.0440975408586497e-303, false},
        {call, 304.7207316574108, 100, 0.03, 0.97, 4.205858419806795e-303, false},
        {put, 32.81693354308012, 100, 0.03, 0.97, 1.380233762544039e-303, false},
        {call, 1.4499201883786903, 1, 0.01, 0.97, 6.667178767412983e-306, false},
        {put, 0.6896931348464126, 1, 0.01, 0.97, 4.598307424678449e-306, false},
        {call, 1.4498839408270772, 1, 0.01, 0.97, 7.316942869847788e-306, false},
        {put, 0.6897103773903147, 1, 0.01, 0.97, 5.0465714281082534e-306, false},
        {call, 1.4498476941816414, 1, 0.01, 0.97, 8.02998100108284e-306, false},
        {put, 0.6897276203652857, 1, 0.01, 0.97, 5.538499687454462e-306, false},
        {call, 144.992018837869, 100, 0.01, 0.97, 6.667178767416175e-304, false},
        {put, 68.96931348464126, 100, 0.01, 0.97, 4.59830742467911e-304, false},
        {call, 144.9883940827077, 100, 0.01, 0.97, 7.31694286984829e-304, false},
        {put, 68.97103773903147, 100, 0.01, 0.97, 5.046571428108858e-304, false},
        {call, 144.98476941816415, 100, 0.01, 0.97, 8.029981001080827e-304, false},
        {put, 68.97276203652856, 100, 0.01, 0.97, 5.5384996874535336e-304, false},
        {call, 1.0378472347677892, 1, 0.001, 0.97, 6.133324600561448e-307, false},
        {put, 0.9635329425180217, 1, 0.001, 0.97, 5.909660299788659e-307, false},
        {call, 1.0378469753060129, 1, 0.001, 0.97, 6.190633206737782e-307, false},
        {put, 0.9635331834012874, 1, 0.001, 0.97, 5.964880520926744e-307, false},
        {call, 1.0378467158443017, 1, 0.001, 0.97, 6.2484769035040315e-307, false},
        {put, 0.9635334242846134, 1, 0.001, 0.97, 6.0206163474250964e-307, false},
        {call, 103.78472347677892, 100, 0.001, 0.97, 6.133324600551684e-305, false},
        {put, 96.35329425180217, 100, 0.001, 0.97, 5.90966029978866e-305, false},
        {call, 103.78469753060129, 100, 0.001, 0.97, 6.190633206729898e-305, false},
        {put, 96.35331834012874, 100, 0.001, 0.97, 5.964880520931858e-305, false},
        {call, 103.78467158443016, 100, 0.001, 0.97, 6.248476903523925e-305, false},
        {put, 96.35334242846133, 100, 0.001, 0.97, 6.020616347402386e-305, false},
        // one argument at -37.2 and the other s above it: calls, and puts at the reciprocal strikes
        {call, 105582162.5793058, 1, 0.5, 1, 4.900853858640521e-297, false},
        {put, 9.471296813501725e-09, 1, 0.5, 1, 4.64174415347797e-305, false},
        {call, 2.7728124144228666e+31, 1, 2.0, 1, 5.367149330754669e-273, false},
        {put, 3.6064466344656786e-32, 1, 2.0, 1, 1.9356337640574886e-304, true},
        {call, 6.963429336965459e+139, 1, 10.0, 1, 8.714818593993478e-164, false},
        {put, 1.4360740256119015e-140, 1, 10.0, 1, 1.2515124620753667e-303, true},
        {call, 1.803840590747136e+236, 1, 20.0, 1, 7.121772920130352e-67, false},
        {put, 5.543727118291579e-237, 1, 20.0, 1, 3.948116566764124e-303, true},
        {call, 1.7383008701505047e+289, 1, 30.0, 1, 2.417510277691862e-13, false},
        {put, 5.752744056979149e-290, 1, 30.0, 1, 1.3907317882677874e-302, true},
        {call, 2.792834960410044e+299, 1, 35.0, 1, 0.012950517047772248, false},
        {put, 3.580591098921148e-300, 1, 35.0, 1, 4.637050606767989e-302, true},
        // 37 standard deviations out at s = 0.1: above the cut, but Newton's iterates crossed it
        {call, 40.4473043600674, 1, 0.1, 0.97, 9.520481614993352e-302, false},
        {put, 0.024723526470339385, 1, 0.1, 0.97, 2.3537987921866256e-303, false},
        {call, 4044.73043600674, 100, 0.1, 0.97, 9.520481614993178e-300, false},
        {put, 2.4723526470339388, 100, 0.1, 0.97, 2.3537987921867287e-301, false},
        {call, 202236.52180033698, 5000, 0.1, 0.97, 4.7602408074967954e-298, false},
        {put, 123.61763235169693, 5000, 0.1, 0.97, 1.1768993960933235e-299, false},
        // s of 3e154 and 1e200, where the near argument's square overflows: the two terms, exact there
        {call, 2.0, 1, 3.0e154, 0.97, 0.97, false},
        {put, 0.5, 1, 3.0e154, 0.97, 0.485, false},
        {call, 2.0, 1, 1.0e200, 0.97, 0.97, false},
        {put, 0.5, 1, 1.0e200, 0.97, 0.485, false},
    };
    for (const Case& c : cases)
    {
        BOOST_TEST_CONTEXT(c.type << " struck at " << std::setprecision(17) << c.strike << " on a forward of "
                                  << c.forward << ", stdDev " << c.stdDev)
        {
            const Real plain = blackFormula(c.type, c.strike, c.forward, c.stdDev, c.discount);
            BOOST_CHECK_LE(std::fabs(plain / c.value - 1.0), 1e-12);
            const Real templated = blackFormulaT<Real>(c.type, c.strike, c.forward, c.stdDev, c.discount, 0.0);
            BOOST_CHECK_LE(std::fabs(templated / c.value - 1.0), 1e-12);
            if (!c.strikeBelowBlackCalculatorsFloor)
            {
                const Real value = BlackCalculator(c.type, c.strike, c.forward, c.stdDev, c.discount).value();
                BOOST_CHECK_LE(std::fabs(value / c.value - 1.0), 1e-12);
            }
            if (c.stdDev < 24.0)
            {
                for (Real accuracy : {1.0e-9 * c.stdDev, 1.0e-6})
                {
                    if (accuracy == 1.0e-6 && c.stdDev < 0.01)
                        continue;
                    for (Real guess : {Real(Null<Real>()), 0.5 * c.stdDev, 2.0 * c.stdDev})
                    {
                        if (guess != Null<Real>() && (accuracy == 1.0e-6 || guess >= 24.0))
                            continue;
                        Real newton = Null<Real>();
                        BOOST_CHECK_NO_THROW(newton = blackFormulaImpliedStdDev(c.type, c.strike, c.forward, c.value,
                                                                                c.discount, 0.0, guess, accuracy, 100));
                        if (newton != Null<Real>())
                            BOOST_CHECK_LE(std::fabs(newton - c.stdDev), accuracy);
                    }
                }
            }
        }
    }

    // The value rises with s across the cut: a call and a put struck 37 standard deviations out at s = 0.1, at forwards
    // of 1 and 100, from s = 0.0994, where both arguments lie below the cut, through s of about 0.09947, where the near
    // one crosses it, and 0.09974, where the far one does and the parent's value fell by about 370 times, to 0.1.
    for (Real forward : {1.0, 100.0})
    {
        for (Option::Type type : {Option::Call, Option::Put})
        {
            const Real strike = forward * std::exp(Integer(type) * 3.7);
            Size plainDrops = 0, templatedDrops = 0, calculatorDrops = 0;
            Real plainBefore = 0.0, templatedBefore = 0.0, calculatorBefore = 0.0;
            for (Size k = 0; k <= 600; ++k)
            {
                const Real s = 0.0994 + 1.0e-6 * Real(k);
                const Real plain = blackFormula(type, strike, forward, s, 0.97);
                const Real templated = blackFormulaT<Real>(type, strike, forward, s, 0.97, 0.0);
                const Real calculator = BlackCalculator(type, strike, forward, s, 0.97).value();
                plainDrops += plain < plainBefore ? 1 : 0;
                templatedDrops += templated < templatedBefore ? 1 : 0;
                calculatorDrops += calculator < calculatorBefore ? 1 : 0;
                plainBefore = plain;
                templatedBefore = templated;
                calculatorBefore = calculator;
            }
            BOOST_TEST_CONTEXT(type << " struck at " << strike << " on a forward of " << forward)
            {
                BOOST_CHECK_EQUAL(plainDrops, 0U);
                BOOST_CHECK_EQUAL(templatedDrops, 0U);
                BOOST_CHECK_EQUAL(calculatorDrops, 0U);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevFarOutOfTheMoney)
{
    BOOST_TEST_MESSAGE("Testing implied standard deviations far out of the money...");

    // #670: far out of the money, at c = |log(F / K)| / s standard deviations out, Newton's step on the price from
    // above the root, the price at the iterate over its slope, is about s / c^2 wherever that price is many times the
    // target, however far below the root lies. blackFormulaImpliedStdDev() stopped on the first step shorter than the
    // accuracy, up to 0.56 of s above the root; LiRS, whose step there is Newton's on the price, took about 0.1 c^2
    // steps from its guess, stopped short of the root or ran out of its 100 iterations from about 31 out. Calls struck
    // at F e^(c s) and puts at F e^(-c s), forwards of 1, 100 and 5,000, discount 0.97, priced by blackFormula() and
    // taken back by both from their default guesses at the default accuracy: within it of s.
    const Real discount = 0.97, accuracy = 1.0e-6;
    for (Real forward : {1.0, 100.0, 5000.0})
    {
        for (Real s : {1.0e-5, 1.0e-4, 3.0e-4, 1.0e-3, 3.0e-3, 1.0e-2, 3.0e-2, 0.1, 0.3})
        {
            for (Real c : {5.0, 6.0, 10.0, 15.0, 20.0, 25.0, 30.0, 33.0, 35.0, 37.0})
            {
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    const Real strike = forward * std::exp(Integer(type) * c * s);
                    BOOST_TEST_CONTEXT(type << ", forward " << forward << ", stdDev " << s << ", " << c
                                            << " standard deviations out")
                    {
                        const Real price = blackFormula(type, strike, forward, s, discount);
                        Real newton = Null<Real>(), lirs = Null<Real>();
                        BOOST_CHECK_NO_THROW(newton =
                                                 blackFormulaImpliedStdDev(type, strike, forward, price, discount));
                        BOOST_CHECK_NO_THROW(lirs =
                                                 blackFormulaImpliedStdDevLiRS(type, strike, forward, price, discount));
                        BOOST_CHECK_LE(std::fabs(newton - s), accuracy);
                        BOOST_CHECK_LE(std::fabs(lirs - s), accuracy);
                    }
                }
            }
        }
    }

    // Newton's method searches standard deviations up to 24 only, so LiRS hands an option over only where the root
    // lies below that. From s of 24.05 to 25, at c from 5 to 10 on limits (the strike for a put, the forward for a
    // call) of 1e-10, 1 and 100, RS's guess can lie below 24 where the root doesn't: LiRS takes them back itself,
    // within the accuracy of s where the price fixes s to a tenth of it.
    for (Real limit : {1.0e-10, 1.0, 100.0})
    {
        for (Real s : {24.05, 24.2, 24.5, 25.0})
        {
            for (Real c : {5.0, 5.5, 6.0, 7.0, 8.0, 10.0})
            {
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    const Real far = limit * std::exp(c * s);
                    const Real strike = type == Option::Put ? limit : far, forward = type == Option::Put ? far : limit;
                    const Real price = blackFormula(type, strike, forward, s, discount);
                    if (!(4.0 * QL_EPSILON * price <
                          0.1 * accuracy * blackFormulaStdDevDerivative(strike, forward, s, discount)))
                        continue;
                    BOOST_TEST_CONTEXT(type << " struck at " << strike << ", forward " << forward << ", stdDev " << s)
                    {
                        Real lirs = Null<Real>();
                        BOOST_CHECK_NO_THROW(lirs =
                                                 blackFormulaImpliedStdDevLiRS(type, strike, forward, price, discount));
                        BOOST_CHECK_LE(std::fabs(lirs - s), accuracy);
                    }
                }
            }
        }
    }

    // Nor where RS's guess lies above 24 though the root lies below it, as at s = 23.9 and c = 20: Newton's method
    // refuses a guess outside its search, and LiRS takes those back itself.
    for (Real limit : {1.0e-10, 1.0, 100.0})
    {
        for (Option::Type type : {Option::Call, Option::Put})
        {
            const Real s = 23.9, far = limit * std::exp(20.0 * s);
            const Real strike = type == Option::Put ? limit : far, forward = type == Option::Put ? far : limit;
            const Real price = blackFormula(type, strike, forward, s, discount);
            BOOST_TEST_CONTEXT(type << " struck at " << strike << ", forward " << forward << ", stdDev " << s)
            {
                BOOST_CHECK_GT(blackFormulaImpliedStdDevApproximationRS(type, strike, forward, price, discount), 24.0);
                Real lirs = Null<Real>();
                BOOST_CHECK_NO_THROW(lirs = blackFormulaImpliedStdDevLiRS(type, strike, forward, price, discount));
                BOOST_CHECK_LE(std::fabs(lirs - s), accuracy);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevLiRSFarFromTheForwardAtTightAccuracies)
{
    BOOST_TEST_MESSAGE("Testing LiRS more than a factor 2 from the forward at tight accuracies...");

    // #671: LiRS's step is its relaxation (1 + w)(s^2 + 2 |x|) / (2 s^2) times G - s, which is known only to about an
    // ulp of s plus G's own rounding, so the step can't fall far below the relaxation times that, which more than a
    // factor 2 from the forward is many ulps of s. Below it the iteration stopped only on a step that happened to round
    // small, or ran out of its 100 iterations: of #650's 24,000 random options it refused 104 at 1e-14 s and 301 at
    // 1e-30 that Newton's method takes back within 3e-13 of s. Forwards of 1 and 100, strikes F / 8, F / 3, 3 F and
    // 8 F, the option out of the money, s from 0.02 to 4, discount 0.97, priced by blackFormula() and taken back from
    // the default guess at weights of 1 and 64 and accuracies of 1e-14 s and 1e-30: within 1.0e-12 of s, where the
    // price fixes s to a tenth of that.
    const Real discount = 0.97;
    for (Real w : {1.0, 64.0})
    {
        for (Real forward : {1.0, 100.0})
        {
            for (Real ratio : {1.0 / 8.0, 1.0 / 3.0, 3.0, 8.0})
            {
                for (Real s : {0.02, 0.03, 0.05, 0.07, 0.1, 0.15, 0.2, 0.3, 0.5, 0.7, 1.0, 1.5, 2.0, 3.0, 4.0})
                {
                    const Real strike = forward * ratio;
                    const Option::Type type = strike > forward ? Option::Call : Option::Put;
                    const Real price = blackFormula(type, strike, forward, s, discount);
                    // the price's rounding over vega, relatively; where both are 0 the price fixes nothing
                    if (!(4.0 * QL_EPSILON * price <
                          0.1 * 1.0e-12 * s * blackFormulaStdDevDerivative(strike, forward, s, discount)))
                        continue;
                    for (Real accuracy : {1.0e-14 * s, 1.0e-30})
                    {
                        BOOST_TEST_CONTEXT(type << " struck at " << strike << ", forward " << forward << ", stdDev "
                                                << s << ", weight " << w << ", accuracy " << accuracy)
                        {
                            Real lirs = Null<Real>();
                            BOOST_CHECK_NO_THROW(lirs = blackFormulaImpliedStdDevLiRS(type, strike, forward, price,
                                                                                      discount, 0.0, Null<Real>(), w,
                                                                                      accuracy));
                            BOOST_CHECK_LE(std::fabs(lirs / s - 1.0), 1.0e-12);
                        }
                    }
                }
            }
        }
    }

    // Six of #650's random options, two beside a displacement, which LiRS takes back only as it stops at twice its
    // floor, alpha times an ulp of the standard deviation and G's rounding: at the floor itself it runs out of its 100
    // iterations on each at 1e-30, and on three at 1e-14 of s too.
    struct Row
    {
        Option::Type type;
        Real s, forward, strike, displacement, w;
    };
    const Row rows[] = {
        {Option::Call, 0x1.0961718e3fedbp-2, 0x1.771bc5b8c20c4p-4, 0x1.c5a6b962f21edp-3, 0.0, 1.0},
        {Option::Call, 0x1.c036ff838d5b7p+0, 0x1.bb3904a8d2fd8p+1, 0x1.5cae7b7fcb2ebp+5, 0.0, 1.0},
        {Option::Call, 0x1.165248a3082d2p-2, 0x1.95521075b639bp+0, 0x1.74ead92ec25a8p+2, 0x1.e6627a26daabap-2, 1.0},
        {Option::Put, 0x1.254f3eefdbae3p-1, 0x1.d235480fbcf72p+9, 0x1.f94896b57c704p+5, 0.0, 1.0},
        {Option::Call, 0x1.2d56743d14bd2p-1, 0x1.466706db292aap+0, 0x1.5f5824f4a159ep+2, 0.0, 1.0},
        {Option::Call, 0x1.661d60b561ac6p+1, 0x1.09b10d3424439p-10, 0x1.612502da8f76bp+7, 0x1.3ed4763e91eabp-12, 64.0}};
    for (const Row& row : rows)
    {
        const Real price = blackFormula(row.type, row.strike, row.forward, row.s, discount, row.displacement);
        for (Real accuracy : {1.0e-14 * row.s, 1.0e-30})
        {
            BOOST_TEST_CONTEXT(row.type << " struck at " << row.strike << ", forward " << row.forward << ", stdDev "
                                        << row.s << ", displacement " << row.displacement << ", weight " << row.w
                                        << ", accuracy " << accuracy)
            {
                Real lirs = Null<Real>();
                BOOST_CHECK_NO_THROW(lirs = blackFormulaImpliedStdDevLiRS(row.type, row.strike, row.forward, price,
                                                                          discount, row.displacement, Null<Real>(),
                                                                          row.w, accuracy));
                BOOST_CHECK_LE(std::fabs(lirs / row.s - 1.0), 1.0e-12);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevBelowAnUlpOfTheRoot)
{
    BOOST_TEST_MESSAGE("Testing implied standard deviations at accuracies below an ulp of the root...");

    // #672: from a standard deviation s of about 1 up, an ulp of s is QL_EPSILON or more, and the solvers' steps can't
    // fall below about an ulp. At an accuracy below it Newton's method, whose solver takes such an accuracy as
    // QL_EPSILON, and LiRS, which stopped only on a step no longer than the accuracy, each ran out of its 100
    // iterations on options the other took back: of the 256 below, LiRS refused 14 and Newton's method 26. Calls and
    // puts on a forward of 1, struck from 0.5 to 2, at s from 1.5 to 6, discount 0.97, priced by blackFormula() and
    // taken back by both from RS's guess at accuracies of 1e-16 and 1e-30: within 1.0e-13 of s, relatively; and by LiRS
    // at a weight of 64 too, where its steps' floor is about 32 times higher (#671): within 1.0e-12.
    const Real forward = 1.0, discount = 0.97;
    for (Real accuracy : {1.0e-16, 1.0e-30})
    {
        for (Real strike : {0.5, 0.6, 0.75, 0.9, 1.0, 1.25, 1.5, 2.0})
        {
            for (Real s : {1.5, 2.0, 2.25, 2.5, 2.75, 3.0, 4.0, 6.0})
            {
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    BOOST_TEST_CONTEXT(type << " struck at " << strike << ", stdDev " << s << ", accuracy " << accuracy)
                    {
                        const Real price = blackFormula(type, strike, forward, s, discount);
                        const Real guess =
                            blackFormulaImpliedStdDevApproximationRS(type, strike, forward, price, discount);
                        Real newton = Null<Real>();
                        BOOST_CHECK_NO_THROW(newton = blackFormulaImpliedStdDev(type, strike, forward, price, discount,
                                                                                0.0, guess, accuracy));
                        BOOST_CHECK_LE(std::fabs(newton / s - 1.0), 1.0e-13);
                        for (Real w : {1.0, 64.0})
                        {
                            Real lirs = Null<Real>();
                            BOOST_CHECK_NO_THROW(lirs = blackFormulaImpliedStdDevLiRS(
                                                     type, strike, forward, price, discount, 0.0, guess, w, accuracy));
                            BOOST_CHECK_LE(std::fabs(lirs / s - 1.0), w == 1.0 ? 1.0e-13 : 1.0e-12);
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevAtSmallPricesNearTheirLimit)
{
    BOOST_TEST_MESSAGE("Testing implied standard deviations at small prices near the most the option is worth...");

    // #702: blackFormulaImpliedStdDev() searches standard deviations up to 24, and its solver takes a bound for the
    // root where the function is within (42 QL_EPSILON)^2, about 8.7e-29, of zero. Far out of the money, at prices
    // from about 8.7e-29 to 1e-20 near the most the option can be worth, the value can rise by less than that from the
    // root to 24, however far below 24 the root lies, and the solver returned 24, up to 0.85 of s off; LiRS hands such
    // options to it (#670). Puts struck at limits of 1e-28 to 1e-20 on forwards e^(c s) times that and calls the
    // other way round, at c from 5.05 to 10 and s from 13 to 23.5, discount 0.97, priced by blackFormula() and taken
    // back by both from their default guesses at the default accuracy: within it of s, where the price fixes s to a
    // tenth of it.
    const Real discount = 0.97, accuracy = 1.0e-6;
    for (Real limit : {1.0e-28, 1.0e-26, 1.0e-24, 1.0e-22, 1.0e-20})
    {
        for (Real s : {13.0, 16.0, 20.0, 23.5})
        {
            for (Real c : {5.05, 5.5, 6.0, 7.0, 8.0, 10.0})
            {
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    const Real far = limit * std::exp(c * s);
                    const Real strike = type == Option::Put ? limit : far, forward = type == Option::Put ? far : limit;
                    const Real price = blackFormula(type, strike, forward, s, discount);
                    if (!(4.0 * QL_EPSILON * price <
                          0.1 * accuracy * blackFormulaStdDevDerivative(strike, forward, s, discount)))
                        continue;
                    BOOST_TEST_CONTEXT(type << " struck at " << strike << ", forward " << forward << ", stdDev " << s)
                    {
                        Real newton = Null<Real>(), lirs = Null<Real>();
                        BOOST_CHECK_NO_THROW(newton =
                                                 blackFormulaImpliedStdDev(type, strike, forward, price, discount));
                        BOOST_CHECK_NO_THROW(lirs =
                                                 blackFormulaImpliedStdDevLiRS(type, strike, forward, price, discount));
                        BOOST_CHECK_LE(std::fabs(newton - s), accuracy);
                        BOOST_CHECK_LE(std::fabs(lirs - s), accuracy);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevAtSubnormalPrices)
{
    BOOST_TEST_MESSAGE("Testing implied standard deviations at subnormal prices on small forwards...");

    // #704: below a price of 2^-40 BlackImpliedStdDevHelper takes its value in units of the power of two that puts the
    // price in [1, 2), no higher than 2^1000 over the forward. Below a price of 2^-1023, on forwards below about 2^-23,
    // that power passed 2^1023, the largest finite power of two, and was infinite: every value the solver read was
    // infinite or NaN, and Newton's method ran out of its evaluations, as LiRS did wherever it hands an option over to
    // it, from 5 standard deviations out (#670). Each option's forward, strike and displacement are halved together
    // until its price is subnormal, and in the second set, for half of its options, 32 times more; blackFormula()
    // prices it, and both take it back from their default guesses at the default accuracy: every one, and within the
    // accuracy of s where the price fixes s to a tenth of it.
    const Real accuracy = 1.0e-6;
    const auto check = [accuracy](Option::Type type, Real strike, Real forward, Real s, Real discount,
                                  Real displacement, int moreHalvings)
    {
        Real price = blackFormula(type, strike, forward, s, discount, displacement);
        const auto halve = [&](int times)
        {
            strike = std::ldexp(strike, -times);
            forward = std::ldexp(forward, -times);
            displacement = std::ldexp(displacement, -times);
            price = blackFormula(type, strike, forward, s, discount, displacement);
        };
        while (price >= std::numeric_limits<Real>::min())
            halve(8);
        if (moreHalvings > 0)
            halve(moreHalvings);
        const Real rounding = std::max(4.0 * QL_EPSILON * price, std::numeric_limits<Real>::denorm_min());
        const bool fixed =
            rounding < 0.1 * accuracy * blackFormulaStdDevDerivative(strike, forward, s, discount, displacement);
        BOOST_TEST_CONTEXT(type << " struck at " << strike << ", forward " << forward << ", displacement "
                                << displacement << ", stdDev " << s << ", price " << price)
        {
            Real newton = Null<Real>(), lirs = Null<Real>();
            BOOST_CHECK_NO_THROW(newton =
                                     blackFormulaImpliedStdDev(type, strike, forward, price, discount, displacement));
            BOOST_CHECK_NO_THROW(
                lirs = blackFormulaImpliedStdDevLiRS(type, strike, forward, price, discount, displacement));
            if (fixed)
            {
                BOOST_CHECK_LE(std::fabs(newton - s), accuracy);
                BOOST_CHECK_LE(std::fabs(lirs - s), accuracy);
            }
        }
    };

    // The issue's options: struck at half and twice the forward, out of the money, at a discount of 1.
    for (Real forward : {1.0e-310, 1.0e-305, 1.0e-200, 1.0e-30})
        for (Real ratio : {0.5, 2.0})
            for (Real s : {0.2, 1.0, 3.0})
                check(ratio > 1.0 ? Option::Call : Option::Put, ratio * forward, forward, s, 1.0, 0.0, 0);

    // Far out of the money, c standard deviations on the displaced forward and strike, where LiRS hands the option
    // over to Newton's method.
    for (Real s : {0.01, 0.1, 0.5})
        for (Real c : {8.0, 20.0})
            for (Option::Type type : {Option::Call, Option::Put})
                for (Real displacement : {0.0, 0.5e-10})
                    for (int moreHalvings : {0, 32})
                    {
                        const Real forward = 1.0e-10;
                        const Real strike = (forward + displacement) * std::exp(Integer(type) * c * s) - displacement;
                        if (strike > 0.0)
                            check(type, strike, forward, s, 0.6, displacement, moreHalvings);
                    }
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevOfPutsFarBelowTheirForward)
{
    BOOST_TEST_MESSAGE("Testing implied standard deviations of puts priced far below their forward...");

    // #705: below a price of 2^-40 BlackImpliedStdDevHelper takes its value in units of the power of two that puts the
    // price in [1, 2), no higher than 2^1000 over the most the option can be worth. It took the forward for a put too,
    // though a put is worth at most its strike: where a put's price lay below about 8e-330 of the forward, the price
    // stayed below 8.7e-29 in those units, the solver's test at the bottom of its search took 0 for the root, and
    // Newton's method returned 0. LiRS's hand-over to Newton's method reads the same function at 0, so LiRS didn't hand
    // such a put over, and ran out of iterations on some. Puts struck at limits of 1e-200, 1e-20 and 1 on forwards
    // e^(c s) times that, and calls the other way round, worth what the put is, at c = d1 - s / 2 for d1 from 36 to 44
    // and s from 1.5 to 23, discount 0.97, priced by blackFormula() and taken back by both from their default guesses
    // at the default accuracy: within it of s, where the price fixes s to a tenth of it. LiRS returns its guess, RS's
    // approximation, where that is 0, as it is where P / (K df) or RS's beta underflows (#709), and from
    // |log(F / K)| of about 604 its own iteration leaves out a term (#735). So LiRS is checked only below 600, and
    // where the guess is above 0.
    const Real discount = 0.97, accuracy = 1.0e-6;
    for (Real limit : {1.0e-200, 1.0e-20, 1.0})
    {
        for (Real s : {1.5, 2.0, 5.0, 10.0, 15.0, 20.0, 23.0})
        {
            for (Real d1 : {36.0, 37.5, 38.5, 39.5, 41.0, 44.0})
            {
                for (Option::Type type : {Option::Put, Option::Call})
                {
                    const Real far = limit * std::exp((d1 - 0.5 * s) * s);
                    if (!std::isfinite(far))
                        continue;
                    const Real strike = type == Option::Put ? limit : far, forward = type == Option::Put ? far : limit;
                    const Real price = blackFormula(type, strike, forward, s, discount);
                    // The price's rounding over vega, D limit n(d1 - s) for the put and the call alike, in logarithms:
                    // the density's cut makes blackFormulaStdDevDerivative() 0 from d1 of about 37.15.
                    const Real d2 = d1 - s;
                    const Real rounding = std::max(4.0 * QL_EPSILON * price, std::numeric_limits<Real>::denorm_min());
                    if (!(price > 0.0 && std::log(rounding) < std::log(0.1 * accuracy * discount * limit) -
                                                                  0.5 * d2 * d2 - 0.5 * std::log(2.0 * M_PI)))
                        continue;
                    BOOST_TEST_CONTEXT(type << " struck at " << strike << ", forward " << forward << ", stdDev " << s)
                    {
                        Real newton = Null<Real>();
                        BOOST_CHECK_NO_THROW(newton =
                                                 blackFormulaImpliedStdDev(type, strike, forward, price, discount));
                        BOOST_CHECK_LE(std::fabs(newton - s), accuracy);
                        if (std::fabs(std::log(forward / strike)) < 600.0 &&
                            blackFormulaImpliedStdDevApproximationRS(type, strike, forward, price, discount) > 0.0)
                        {
                            Real lirs = Null<Real>();
                            BOOST_CHECK_NO_THROW(
                                lirs = blackFormulaImpliedStdDevLiRS(type, strike, forward, price, discount));
                            BOOST_CHECK_LE(std::fabs(lirs - s), accuracy);
                        }
                    }
                }
            }
        }
    }

    // Where the root lies above 24, the top of its search, Newton's method refuses such an option, where it took 0 for
    // the root: puts struck at limits from 1e-27 to 100 on forwards e^(c s) times that, and calls the other way round,
    // at s of 24.05, 24.2 and 28 and c of 25 and 29.
    for (Real limit : {1.0e-27, 1.0e-10, 1.0, 100.0})
    {
        for (Real s : {24.05, 24.2, 28.0})
        {
            for (Real c : {25.0, 29.0})
            {
                for (Option::Type type : {Option::Put, Option::Call})
                {
                    const Real far = limit * std::exp(c * s);
                    if (!std::isfinite(far))
                        continue;
                    const Real strike = type == Option::Put ? limit : far, forward = type == Option::Put ? far : limit;
                    const Real price = blackFormula(type, strike, forward, s, discount);
                    if (!(price > 0.0))
                        continue;
                    BOOST_TEST_CONTEXT(type << " struck at " << strike << ", forward " << forward << ", stdDev " << s)
                    {
                        BOOST_CHECK_THROW(blackFormulaImpliedStdDev(type, strike, forward, price, discount), Error);
                    }
                }
            }
        }
    }

    // A put on no strike, plus displacement, is worth nothing at any standard deviation: Newton's method refuses any
    // price above 0 for it, where on large forwards it took 0 for the root.
    for (const auto& [strike, displacement] : {std::make_pair(0.0, 0.0), std::make_pair(-1.0e-3, 1.0e-3)})
    {
        for (Real forward : {1.0, 1.0e300})
        {
            for (Real price : {1.0e-50, 1.0e-300})
            {
                BOOST_TEST_CONTEXT("put struck at " << strike << ", forward " << forward << ", displacement "
                                                    << displacement << ", price " << price)
                {
                    BOOST_CHECK_THROW(blackFormulaImpliedStdDev(Option::Put, strike, forward, price, 1.0, displacement),
                                      Error);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevLiRSReturnsTheIterateAfterItsLastStep)
{
    BOOST_TEST_MESSAGE("Testing that the Li-RS implied standard deviation returns the iterate after its last step...");

    // #706: LiRS stops once a step is at most the accuracy, and returned the iterate before that step, which can lie
    // more than the accuracy from the root where the step falls just below it. Two calls, priced at a discount of 0.97
    // and taken back from RS's guess at a weight of 1: one 4.94 standard deviations out at an accuracy of 1e-8, whose
    // first step, -9.93e-9, starts 1.071 times the accuracy above the root, and one 1.50 out at 1e-6, whose second step
    // is -9.986e-7. The answers were 1.071 and 1.0012 times the accuracy off; the iterates after those steps are 0.078
    // and 0.0026 times.
    const Real discount = 0.97;
    struct Row
    {
        Real forward, strike, s, accuracy;
    };
    const Row rows[] = {{1611.0809598580756, 1611.0943904519966, 1.6888266250540148e-6, 1.0e-8},
                        {357.24177023436914, 357.46970085624474, 4.2455359230292967e-4, 1.0e-6}};
    for (const Row& row : rows)
    {
        const Real price = blackFormula(Option::Call, row.strike, row.forward, row.s, discount);
        BOOST_TEST_CONTEXT("call struck at " << row.strike << ", forward " << row.forward << ", stdDev " << row.s
                                             << ", accuracy " << row.accuracy)
        {
            Real lirs = Null<Real>();
            BOOST_CHECK_NO_THROW(lirs = blackFormulaImpliedStdDevLiRS(Option::Call, row.strike, row.forward, price,
                                                                      discount, 0.0, Null<Real>(), 1.0, row.accuracy));
            BOOST_CHECK_LE(std::fabs(lirs - row.s), row.accuracy);
        }
    }

    // Where the accuracy is coarser than the iterate, the step can overshoot below 0: from a caller's guess 5 to 20
    // times the root at an accuracy of 10 and a weight of 2 or 64, the first step is the last, and ends between -0.59
    // and -0.017. The answer is 0, nearer the root than that iterate, and than the guess, the one before it.
    struct Overshoot
    {
        Option::Type type;
        Real s, c, w, guess;
    };
    const Overshoot overshoots[] = {{Option::Call, 0.1, 0.5, 64.0, 2.0},
                                    {Option::Put, 0.1, 2.0, 64.0, 2.0},
                                    {Option::Call, 0.5, 0.5, 2.0, 5.0},
                                    {Option::Put, 0.5, 1.0, 64.0, 2.5},
                                    {Option::Call, 0.5, 2.0, 2.0, 5.0}};
    for (const Overshoot& row : overshoots)
    {
        // Out of the money by c standard deviations, on a forward of 1.
        const Real forward = 1.0, strike = forward * std::exp(Integer(row.type) * row.c * row.s);
        const Real price = blackFormula(row.type, strike, forward, row.s, discount);
        BOOST_TEST_CONTEXT(row.type << " struck at " << strike << ", forward " << forward << ", stdDev " << row.s
                                    << ", weight " << row.w << ", guess " << row.guess)
        {
            Real lirs = Null<Real>();
            BOOST_CHECK_NO_THROW(lirs = blackFormulaImpliedStdDevLiRS(row.type, strike, forward, price, discount, 0.0,
                                                                      row.guess, row.w, 10.0));
            BOOST_CHECK_GE(lirs, 0.0);
            BOOST_CHECK_LT(std::fabs(lirs - row.s), std::fabs(row.guess - row.s));
        }
    }
}

BOOST_AUTO_TEST_CASE(testChambersBelowQlEpsilonNearTheForward)
{
    BOOST_TEST_MESSAGE("Testing the Chambers-Nawalkha approximation below QL_EPSILON near the forward...");

    // #676: the approximation priced the option at its first guess s0 with blackFormula(), which below QL_EPSILON
    // returns the intrinsic value (#633), so the price less the price at s0 was the option's whole time value, and the
    // step from s0 added up to s0 again: options at the forward came back at about 2 s, and a call struck one ulp above
    // a forward of 0.0996365 beside a displacement of 1.499, at s = 1.17e-16, 0.910 of s off. Strikes up to eight ulps
    // either side of four forwards, two of them beside a displacement, calls and puts, at s from 1e-20 to 2e-16, each
    // price and the price at the forward taken from Black's formula in long double on the exact sums, with
    // x = log1p((F - K) / (K + D)) from the inputs' own difference. With the price at the forward taken at s too, s0 is
    // s to its rounding and the answer is s within 1e-14. With it taken at 1.3 s and at 0.8 s, for the strikes within
    // half a standard deviation of the forward, the step brings s0 back to s within 1e-3, the second order's own error.
    using LD = long double;
    const LD invSqrt2 = std::sqrt(0.5L), invSqrt2Pi = 1.0L / std::sqrt(2.0L * std::acos(-1.0L));
    const auto N = [&](LD d) { return 0.5L * std::erfc(-d * invSqrt2); };
    const auto n = [&](LD d) { return invSqrt2Pi * std::exp(-0.5L * d * d); };
    const Real discount = 0.97;
    // below QL_EPSILON N(d1) - N(d2) is s n(x / s) to far below a double's precision
    const auto price = [&](Option::Type type, Real strike, Real forward, Real s, Real displacement)
    {
        const LD fe = LD(forward) + LD(displacement), ke = LD(strike) + LD(displacement);
        const LD c = std::log1p((LD(forward) - LD(strike)) / ke) / s;
        const Integer w = Integer(type);
        return Real(discount * (fe * s * n(c) + w * (LD(forward) - LD(strike)) * N(w * (c - 0.5L * s))));
    };
    for (auto [forward, displacement] : {std::pair{1.0, 0.0}, {37.5, 0.0}, {0.0996365, 1.499}, {0.03, 1.0}})
    {
        for (int j : {-8, -2, -1, 0, 1, 2, 8})
        {
            Real strike = forward;
            for (int k = 0; k < std::abs(j); ++k)
                strike = std::nextafter(strike, j > 0 ? 2.0 * forward : 0.0);
            for (Real s : {2.0e-16, 1.17e-16, 1.0e-17, 1.0e-20})
            {
                const bool near = std::fabs(forward - strike) < 0.5 * s * (forward + displacement);
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    for (Real factor : {1.0, 1.3, 0.8})
                    {
                        if (factor != 1.0 && !near)
                            continue;
                        BOOST_TEST_CONTEXT(type << " struck " << j << " ulps from a forward of "
                                                << std::setprecision(17) << forward << " beside a displacement of "
                                                << displacement << ", stdDev " << s << ", the price at the forward at "
                                                << factor << " times it")
                        {
                            const Real approximation = blackFormulaImpliedStdDevChambers(
                                type, strike, forward, price(type, strike, forward, s, displacement),
                                price(type, forward, forward, factor * s, displacement), discount, displacement);
                            BOOST_CHECK_LE(std::fabs(approximation / s - 1.0), factor == 1.0 ? 1.0e-14 : 1.0e-3);
                        }
                    }
                }
            }
        }
    }

    // a price at the forward of 0 leaves s0 at 0, where the density's form isn't defined
    for (Option::Type type : {Option::Call, Option::Put})
    {
        for (Real strike : {0.9, 1.0, 1.1})
        {
            BOOST_TEST_CONTEXT(type << " struck at " << strike << " without volatility")
            {
                const Real intrinsicValue = blackFormula(type, strike, 1.0, 0.0);
                BOOST_CHECK_EQUAL(blackFormulaImpliedStdDevChambers(type, strike, 1.0, intrinsicValue, 0.0), 0.0);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevAtTheValueWithoutVariance)
{
    BOOST_TEST_MESSAGE("Testing implied standard deviations of prices that are their value without variance...");

    // #677: in the money, a price within its rounding of the option's value at a standard deviation of 0 can lie on
    // either side of it. Below it both solvers answered 0. Above it put-call parity leaves the other option that
    // rounding for a price, which from about e^36 in the money can be more than that option can be worth, so
    // blackFormulaImpliedStdDev refused such prices with "root not bracketed", and blackFormulaImpliedStdDevLiRS as at
    // or above the most the option can be worth. Where it is less, the price itself can round to the most, where LiRS's
    // guess was infinite: "max iterations exceeded". Calls and puts e^36 to e^700 in the money, half of them beside a
    // displacement, priced from 8 ulps below that value to 32 above it, within the rounding both solvers allow a price
    // below it: both answer, at accuracies of 1e-6, 1e-9 and 1e-14, a standard deviation that prices the option within
    // 2 ulps as closely as 0 does, and from e^45 in the money 0 itself. A price 1e-12 of itself above that value is
    // still refused, as no standard deviation gives it.
    const Real discount = 0.97;
    for (Real logRatio : {36.0, 38.0, 45.0, 100.0, 268.0, 700.0})
    {
        for (Real higher : {0.7, 1.0, 13.7})
        {
            // the lower of the forward and the strike, and a displacement of 0 or of 0.4 of it: beside one far above it
            // the lower one's digits would be lost
            const Real lower = higher * std::exp(-logRatio);
            for (Real displacement : {0.0, 0.4 * lower})
            {
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    const Real forward = type == Option::Call ? higher : lower;
                    const Real strike = type == Option::Call ? lower : higher;
                    const Real value = blackFormula(type, strike, forward, 0.0, discount, displacement);
                    const Real ulp = std::nextafter(value, QL_MAX_REAL) - value;
                    for (int ulps : {-8, -1, 0, 1, 2, 3, 8, 32})
                    {
                        const Real price = value + ulps * ulp;
                        for (Real accuracy : {1.0e-6, 1.0e-9, 1.0e-14})
                        {
                            BOOST_TEST_CONTEXT(type << " e^" << logRatio << " in the money on " << higher
                                                    << " beside a displacement of " << displacement << ", priced "
                                                    << ulps << " ulps above its value without variance, accuracy "
                                                    << accuracy)
                            {
                                Real newton = Null<Real>(), lirs = Null<Real>();
                                BOOST_CHECK_NO_THROW(newton = blackFormulaImpliedStdDev(type, strike, forward, price,
                                                                                        discount, displacement,
                                                                                        Null<Real>(), accuracy));
                                BOOST_CHECK_NO_THROW(lirs = blackFormulaImpliedStdDevLiRS(type, strike, forward, price,
                                                                                          discount, displacement,
                                                                                          Null<Real>(), 1.0, accuracy));
                                for (Real answer : {newton, lirs})
                                {
                                    if (answer == Null<Real>())
                                        continue;
                                    if (logRatio >= 45.0)
                                        BOOST_CHECK_EQUAL(answer, 0.0);
                                    const Real again =
                                        blackFormula(type, strike, forward, answer, discount, displacement);
                                    BOOST_CHECK_LE(std::fabs(again - price), (std::abs(ulps) + 2) * ulp);
                                }
                            }
                        }
                    }
                    const Real above = value * (1.0 + 1.0e-12);
                    BOOST_CHECK_THROW(blackFormulaImpliedStdDev(type, strike, forward, above, discount, displacement),
                                      Error);
                    BOOST_CHECK_THROW(
                        blackFormulaImpliedStdDevLiRS(type, strike, forward, above, discount, displacement), Error);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedStdDevApproximationRSFarFromTheStrike)
{
    BOOST_TEST_MESSAGE("Testing the RS implied-standard-deviation approximation far from the strike...");

    // #675: D = sqrt(B^2 + 4 A C) left a double's range from |y| of about 555.3, y = log(F / K), where B, about
    // 4 exp(2 |y| / pi), doesn't, and the approximation was 0 or infinite there: LiRS, which takes it as its guess,
    // answered 0 for options worth up to about half the most they can be worth, and refused others. Puts struck at 1
    // on forwards of e^y and calls on e^-y, y from 300 to 709.7, and options on forwards near the largest double,
    // each priced at 700 digits and rounded: the approximation against its formula at 700 digits on the same doubles,
    // within 1.0e-12 relatively, and LiRS, up to y = 650, against the standard deviation where half an ulp of the
    // price fixes it to 1e-9 of itself, within 1.0e-9. Where the price rounds to the most the option can be worth
    // the formula is infinite, and LiRS refuses the price.
    struct Case
    {
        Option::Type type;
        Real strike, forward, price, stdDev, expected;
        bool fixesStdDev;
    };
    const Real discount = 0.5;
    const Option::Type call = Option::Call, put = Option::Put;
    const Case cases[] = {
        // the issue's rows: puts on e^y, calls on e^-y, at 0.8, 1 and 1.25 times sqrt(2 y)
        {put, 1, 1.9424263952412558e+130, 6.890573999948571e-09, 19.595917942265427, 19.901219450936356, true},
        {call, 1, 5.148200222412013e-131, 3.547405459908167e-139, 19.595917942265427, 19.901219450936356, true},
        {put, 1, 1.9424263952412558e+130, 0.24187012979116695, 24.49489742783178, 24.454163447114272, true},
        {call, 1, 5.148200222412013e-131, 1.2451958559857082e-131, 24.49489742783178, 24.454163447114272, true},
        {put, 1, 1.9424263952412558e+130, 0.49999998908617715, 30.618621784789724, 30.06348634100956, true},
        {call, 1, 5.148200222412013e-131, 2.5741000550194617e-131, 30.618621784789724, 30.063486341437237, true},
        {put, 1, 5.221469689764144e+173, 3.8122556717148384e-11, 22.627416997969522, 23.01965202533962, true},
        {call, 1, 1.9151695967140057e-174, 7.301116157368788e-185, 22.627416997969522, 23.01965202533962, true},
        {put, 1, 5.221469689764144e+173, 0.24295641281473737, 28.284271247461902, 28.248974978213496, true},
        {call, 1, 1.9151695967140057e-174, 4.6530273514948206e-175, 28.284271247461902, 28.248974978213496, true},
        {put, 1, 5.221469689764144e+173, 0.49999999993981453, 35.35533905932738, 34.679043850484355, false},
        {call, 1, 1.9151695967140057e-174, 9.575847982417374e-175, 35.35533905932738, 34.67904380664873, false},
        {put, 1, 1.4035922178528375e+217, 2.1706014293378248e-13, 25.298221281347036, 25.766372611345446, true},
        {call, 1, 7.124576406741286e-218, 1.5464615731899178e-230, 25.298221281347036, 25.766372611345446, true},
        {put, 1, 1.4035922178528375e+217, 0.24369845769672163, 31.622776601683793, 31.591196118737976, true},
        {call, 1, 7.124576406741286e-218, 1.7362482820653023e-218, 31.622776601683793, 31.591196118737976, true},
        {put, 1, 1.4035922178528375e+217, 0.499999999999658, 39.52847075210474, 38.74423146256648, false},
        {call, 1, 7.124576406741286e-218, 3.562288203368206e-218, 39.52847075210474, 38.74423560670272, false},
        {put, 1, 7.277212331783397e+238, 1.650006930862872e-14, 26.532998322843202, 27.03602891629505, true},
        {call, 1, 1.374152566130957e-239, 2.2673612581790803e-253, 26.532998322843202, 27.03602891629505, true},
        {put, 1, 7.277212331783397e+238, 0.24399117151560853, 33.166247903554, 33.13613343700937, true},
        {call, 1, 1.374152566130957e-239, 3.352810944514719e-240, 33.166247903554, 33.13613343700937, true},
        {put, 1, 7.277212331783397e+238, 0.499999999999974, 41.4578098794425, 40.62348130546065, false},
        {call, 1, 1.374152566130957e-239, 6.870762830654428e-240, 41.4578098794425, 40.62348853486457, false},
        {put, 1, 7.980432343958154e+241, 1.1506711756795952e-14, 26.70131082924582, 27.209085272935482, true},
        {call, 1, 1.2530649429752794e-242, 1.4418657111362495e-256, 26.70131082924582, 27.209085272935482, true},
        {put, 1, 7.980432343958154e+241, 0.24402898043307655, 33.37663853655727, 33.34671344057619, true},
        {call, 1, 1.2530649429752794e-242, 3.0578416045068865e-243, 33.37663853655727, 33.34671344057619, true},
        {put, 1, 7.980432343958154e+241, 0.4999999999999819, 41.72079817069659, 40.87978139581521, false},
        {call, 1, 1.2530649429752794e-242, 6.26532471487617e-243, 41.72079817069659, 40.87972445519292, false},
        {put, 1, 1.315750855486709e+242, 1.1214280435259105e-14, 26.713292571302404, 27.221404622131804, true},
        {call, 1, 7.600223065255696e-243, 8.523103282430194e-257, 26.713292571302404, 27.221404622131804, true},
        {put, 1, 1.315750855486709e+242, 0.24403165383736228, 33.391615714128, 33.36170400830144, true},
        {call, 1, 7.600223065255696e-243, 1.8546950041472143e-243, 33.391615714128, 33.36170400830144, true},
        {put, 1, 1.315750855486709e+242, 0.49999999999998235, 41.73951964266, 40.897891526037455, false},
        {call, 1, 7.600223065255696e-243, 3.800111532627714e-243, 41.73951964266, 40.89781202769483, false},
        {put, 1, 2.1693064223828275e+242, 1.092928500061566e-14, 26.72526894158411, 27.233718435516927, true},
        {call, 1, 4.6097683097327105e-243, 5.038147164387511e-257, 26.72526894158411, 27.233718435516927, true},
        {put, 1, 2.1693064223828275e+242, 0.24403432365395997, 33.406586176980134, 33.37668784334962, true},
        {call, 1, 4.6097683097327105e-243, 1.1249416916670803e-243, 33.406586176980134, 33.37668784334962, true},
        {put, 1, 2.1693064223828275e+242, 0.4999999999999828, 41.75823272122517, 40.91608112268813, false},
        {call, 1, 4.6097683097327105e-243, 2.304884154866276e-243, 41.75823272122517, 40.916045313708544, false},
        {put, 1, 1.6029126850757262e+243, 9.859949888149487e-15, 26.773120849090418, 27.28291847954071, true},
        {call, 1, 6.238642998528377e-244, 6.151270733554445e-258, 26.773120849090418, 27.28291847954071, true},
        {put, 1, 1.6029126850757262e+243, 0.24404496720343496, 33.46640106136302, 33.436556037732394, true},
        {call, 1, 6.238642998528377e-244, 1.522509425969797e-244, 33.46640106136302, 33.436556037732394, true},
        {put, 1, 1.6029126850757262e+243, 0.49999999999998446, 41.83300132670378, 40.98874033597576, false},
        {call, 1, 6.238642998528377e-244, 3.1193214992640915e-244, 41.83300132670378, 40.98882559080771, false},
        {put, 1, 3.7730203009299397e+260, 1.2590615856859878e-15, 27.712812921102042, 28.249043923756922, true},
        {call, 1, 2.6503965530043108e-261, 3.337012486722284e-276, 27.712812921102042, 28.249043923756922, true},
        {put, 1, 3.7730203009299397e+260, 0.2442465507587028, 34.64101615137755, 34.6121808253797, true},
        {call, 1, 2.6503965530043108e-261, 6.473502162140583e-262, 34.64101615137755, 34.6121808253797, true},
        {put, 1, 3.7730203009299397e+260, 0.499999999999998, 43.30127018922194, 42.41787275073065, false},
        {call, 1, 2.6503965530043108e-261, 1.3251982765021502e-261, 43.30127018922194, 42.420585180107445, false},
        {put, 1, 1.956199921370272e+282, 9.6384602397588e-17, 28.844410203711917, 29.412371955616585, true},
        {call, 1, 5.111951948651156e-283, 4.927134560463169e-299, 28.844410203711917, 29.412371955616585, true},
        {put, 1, 1.956199921370272e+282, 0.24447191182789008, 36.05551275463989, 36.027806295357145, true},
        {call, 1, 5.111951948651156e-283, 1.2497286660590562e-283, 36.05551275463989, 36.027806295357145, true},
        {put, 1, 1.956199921370272e+282, 0.49999999999999983, 45.069390943299865, 44.12909434180325, false},
        {call, 1, 5.111951948651156e-283, 2.555975974325577e-283, 45.069390943299865, 44.11423493230401, false},
        {put, 1, 1.0142320547350045e+304, 7.398897192671705e-18, 29.933259094191534, 30.531651927538118, false},
        {put, 1, 1.0142320547350045e+304, 0.2446727093253536, 37.416573867739416, 37.38987329394509, false},
        {call, 1, 9.85967654375977e-305, 2.412393773033341e-305, 37.416573867739416, 37.38987329394509, false},
        {put, 1, 1.0142320547350045e+304, 0.5, 46.77071733467427, Null<Real>(), false},
        {call, 1, 9.85967654375977e-305, 4.929838271879885e-305, 46.77071733467427, Null<Real>(), false},
        // puts from y = 705 to 709.7 at 0.8 and 1 times sqrt(2 y), and calls at -705 at 1 and 1.05 times it
        {put, 1, 1.505253833063194e+306, 5.724563603101385e-18, 30.039973368829738, 30.64134344584985, false},
        {put, 1, 1.505253833063194e+306, 0.24469160724491573, 37.54996671103717, 37.523360808364174, false},
        {put, 1, 3.023383144276055e+307, 4.907864147218958e-18, 30.103820355562846, 30.70697127515091, false},
        {put, 1, 3.023383144276055e+307, 0.2447028499160402, 37.62977544445356, 37.60322586336022, false},
        {put, 1, 4.984716099444166e+307, 4.783560224374762e-18, 30.11444835954994, 30.717895687403203, false},
        {put, 1, 4.984716099444166e+307, 0.24470471675867816, 37.64306044943742, 37.616520220544636, false},
        {put, 1, 8.218407461554972e+307, 4.662405695179304e-18, 30.12507261402037, 30.728816236518007, false},
        {put, 1, 8.218407461554972e+307, 0.2447065816289436, 37.656340767525464, 37.62980988095712, false},
        {put, 1, 1.3549863193146328e+308, 4.544320736902058e-18, 30.13569312293978, 30.73973292658438, false},
        {put, 1, 1.3549863193146328e+308, 0.24470844453030344, 37.66961640367472, 37.64309484957208, false},
        {put, 1, 1.6549840276802644e+308, 4.497928739690971e-18, 30.139940278640236, 30.744098522991955, false},
        {put, 1, 1.6549840276802644e+308, 0.2447091891403306, 37.67492534830029, 37.64840752442737, false},
        {call, 1, 6.643397797997952e-307, 1.6255836847594527e-307, 37.54996671103717, 37.523360808364174, false},
        {call, 1, 6.643397797997952e-307, 3.204131852486489e-307, 39.427465046589035, 39.36003201358994, false},
        // options on 1.7e308 struck at 1e308, where C's product leaves a double's range
        {put, 1e+308, 1.7e+308, 2.3651870514645665e+306, 0.5, 0.4877539906511332, true},
        {call, 1e+308, 1.7e+308, 3.7365187051464564e+307, 0.5, 0.48775399065113323, true},
        {put, 1e+308, 1.7e+308, 1.1523755027870328e+307, 1.0, 0.9919840826832204, true},
        {call, 1e+308, 1.7e+308, 4.652375502787032e+307, 1.0, 0.9919840826832201, true},
        {put, 1e+308, 1.7e+308, 2.969198271533031e+307, 2.0, 1.9827683817161952, true},
        {call, 1e+308, 1.7e+308, 6.46919827153303e+307, 2.0, 1.9827683817161947, true},
    };
    for (const Case& c : cases)
    {
        BOOST_TEST_CONTEXT(c.type << " struck at " << c.strike << " on a forward of " << c.forward << ", price "
                                  << c.price << ", stdDev " << c.stdDev)
        {
            if (c.expected != Null<Real>())
            {
                const Real approx =
                    blackFormulaImpliedStdDevApproximationRS(c.type, c.strike, c.forward, c.price, discount);
                BOOST_CHECK_SMALL(approx / c.expected - 1.0, 1.0e-12);
            }
            if (c.fixesStdDev)
            {
                Real stdDev = Null<Real>();
                BOOST_CHECK_NO_THROW(stdDev =
                                         blackFormulaImpliedStdDevLiRS(c.type, c.strike, c.forward, c.price, discount));
                BOOST_CHECK_SMALL(stdDev / c.stdDev - 1.0, 1.0e-9);
            }
            else if (c.expected == Null<Real>())
            {
                BOOST_CHECK_THROW(blackFormulaImpliedStdDevLiRS(c.type, c.strike, c.forward, c.price, discount), Error);
            }
        }
    }

    // Where F / K leaves the normal doubles, so do the approximation's terms: it was 0 or infinite there whatever the
    // price, or not a number. Both refuse a price above 0, here one that a standard deviation of 35 gives an option at
    // F / K of 1e320, and a price of 0 is the value of no variance.
    const Real price = 8.6094828064501e-25;
    for (auto [type, strike, forward] :
         {std::tuple{Option::Put, 1.0e-20, 1.0e300}, std::tuple{Option::Call, 1.0e300, 1.0e-30},
          std::tuple{Option::Call, 1.0e300, 1.0e-20}})
    {
        BOOST_TEST_CONTEXT(type << " struck at " << strike << " on a forward of " << forward)
        {
            BOOST_CHECK_THROW(blackFormulaImpliedStdDevApproximationRS(type, strike, forward, price, discount), Error);
            BOOST_CHECK_THROW(blackFormulaImpliedStdDevLiRS(type, strike, forward, price, discount), Error);
            BOOST_CHECK_EQUAL(blackFormulaImpliedStdDevApproximationRS(type, strike, forward, 0.0, discount), 0.0);
            BOOST_CHECK_EQUAL(blackFormulaImpliedStdDevLiRS(type, strike, forward, 0.0, discount), 0.0);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
