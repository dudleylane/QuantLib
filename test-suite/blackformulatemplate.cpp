/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2026 dudleylane

 This file is new in the dudleylane fork of QuantLib and is licensed
 under the GNU Affero General Public License v3.0 or later (AGPL-3.0+).
 See the LICENSE file in the repository root for the full license text.

 This program is distributed in the hope that it will be useful, but WITHOUT
 ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 FOR A PARTICULAR PURPOSE.  See the license for more details.
*/

#include "toplevelfixture.hpp"
#include "utilities.hpp"
#include <ql/math/aad.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/blackformulatemplate.hpp>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(BlackFormulaTemplateTests)

BOOST_AUTO_TEST_CASE(testRealInstantiationMatchesBlackFormula)
{
    BOOST_TEST_MESSAGE("blackFormulaT<Real> matches blackFormula() to "
                       "machine precision...");

    const Real strike = 100.0;
    const Real forward = 105.0;
    const Real stddev = 0.20 * std::sqrt(0.5);
    const DiscountFactor df = std::exp(-0.03 * 0.5);

    Real callT = blackFormulaT<Real>(Option::Call, strike, forward, stddev, df);
    Real putT = blackFormulaT<Real>(Option::Put, strike, forward, stddev, df);

    Real callRef = blackFormula(Option::Call, strike, forward, stddev) * df;
    Real putRef = blackFormula(Option::Put, strike, forward, stddev) * df;

    BOOST_CHECK_SMALL(std::fabs(callT - callRef), 1.0e-12);
    BOOST_CHECK_SMALL(std::fabs(putT - putRef), 1.0e-12);
}

BOOST_AUTO_TEST_CASE(testDeepOutOfTheMoneyMatchesBlackFormula)
{
    BOOST_TEST_MESSAGE("blackFormulaT<Real> matches blackFormula() deep "
                       "out of the money...");

    // A put built on 1 - N(d) loses its relative precision once N(d) is close
    // to 1, and went negative at strike 20 (#85).  The tolerance allows for
    // rounding: the two can contract their products into FMAs differently.
    const Real forward = 100.0;
    const Real stddev = 0.20;
    const DiscountFactor df = 0.97;

    for (Real strike : {90.0, 50.0, 30.0, 25.0, 20.0, 10.0})
    {
        const Real put = blackFormulaT<Real>(Option::Put, strike, forward, stddev, df);
        const Real ref = blackFormula(Option::Put, strike, forward, stddev, df);
        BOOST_CHECK_GT(put, 0.0);
        BOOST_CHECK_SMALL((put - ref) / ref, 1.0e-14);
    }
    for (Real strike : {110.0, 200.0, 400.0, 800.0})
    {
        const Real call = blackFormulaT<Real>(Option::Call, strike, forward, stddev, df);
        const Real ref = blackFormula(Option::Call, strike, forward, stddev, df);
        BOOST_CHECK_GT(call, 0.0);
        BOOST_CHECK_SMALL((call - ref) / ref, 1.0e-14);
    }
}

BOOST_AUTO_TEST_CASE(testPutCallParity)
{
    BOOST_TEST_MESSAGE("blackFormulaT respects put-call parity for "
                       "any (forward, strike) ...");

    const Real strike = 95.0;
    const Real forward = 100.0;
    const Real stddev = 0.30;
    const DiscountFactor df = 0.98;

    Real call = blackFormulaT<Real>(Option::Call, strike, forward, stddev, df);
    Real put = blackFormulaT<Real>(Option::Put, strike, forward, stddev, df);
    // Parity: Call - Put = df * (F - K)
    Real lhs = call - put;
    Real rhs = df * (forward - strike);
    BOOST_CHECK_SMALL(std::fabs(lhs - rhs), 1.0e-12);
}

BOOST_AUTO_TEST_CASE(testDisplacementMatchesBlackFormula)
{
    BOOST_TEST_MESSAGE("blackFormulaT<Real> with non-zero displacement "
                       "matches blackFormula() for shifted-lognormal inputs...");

    // Shifted-lognormal regime: negative-rate capable. A 2% shift lets
    // us price a -1% forward against a -0.5% strike.
    const Real strike = -0.005;
    const Real forward = -0.01;
    const Real stddev = 0.015;
    const DiscountFactor df = 0.99;
    const Real displacement = 0.02;

    Real callT = blackFormulaT<Real>(Option::Call, strike, forward, stddev, df, displacement);
    Real putT = blackFormulaT<Real>(Option::Put, strike, forward, stddev, df, displacement);

    Real callRef = blackFormula(Option::Call, strike, forward, stddev, df, displacement);
    Real putRef = blackFormula(Option::Put, strike, forward, stddev, df, displacement);

    BOOST_CHECK_SMALL(std::fabs(callT - callRef), 1.0e-12);
    BOOST_CHECK_SMALL(std::fabs(putT - putRef), 1.0e-12);
}

BOOST_AUTO_TEST_CASE(testZeroStddevShortCircuits)
{
    BOOST_TEST_MESSAGE("blackFormulaT<Real> with stddev=0 returns "
                       "discount * intrinsic (matches blackFormula)...");

    const Real strike = 100.0;
    const DiscountFactor df = 0.97;
    const Real zero = 0.0;

    // ITM call: forward > strike
    Real callItm = blackFormulaT<Real>(Option::Call, strike, 110.0, zero, df);
    BOOST_CHECK_SMALL(std::fabs(callItm - df * (110.0 - strike)), 1.0e-14);

    // OTM call: forward < strike
    Real callOtm = blackFormulaT<Real>(Option::Call, strike, 90.0, zero, df);
    BOOST_CHECK_SMALL(std::fabs(callOtm - 0.0), 1.0e-14);

    // ITM put: forward < strike
    Real putItm = blackFormulaT<Real>(Option::Put, strike, 90.0, zero, df);
    BOOST_CHECK_SMALL(std::fabs(putItm - df * (strike - 90.0)), 1.0e-14);

    // OTM put: forward > strike
    Real putOtm = blackFormulaT<Real>(Option::Put, strike, 110.0, zero, df);
    BOOST_CHECK_SMALL(std::fabs(putOtm - 0.0), 1.0e-14);

    // Same thing must also match upstream's stddev==0 branch.
    Real callRef = blackFormula(Option::Call, strike, 110.0, zero, df);
    BOOST_CHECK_SMALL(std::fabs(callItm - callRef), 1.0e-14);
}

BOOST_AUTO_TEST_CASE(testNearTheForwardMatchesBlackFormula)
{
    BOOST_TEST_MESSAGE("blackFormulaT<Real> near the forward at small "
                       "standard deviations matches blackFormula()...");

    // #633: from QL_EPSILON F N(d1) - K N(d2) is the difference of two
    // numbers near F / 2 where the option is worth about 0.4 F s D, and
    // up to 1e-15 it priced below zero; below QL_EPSILON it took the
    // formula's value only at 0. #645: from 2^-26 to 2^-3, within a
    // factor 2 of the strike, the same was true; there N(d1) - N(d2) now
    // comes from its series. Strikes up to 42 ulps either side of the
    // forward and at it, with and without a displacement.
    const DiscountFactor df = 0.97;
    const Real forward = 0.02;
    const Real stdDevs[] = {0.0, 1.0e-17, QL_EPSILON, 1.0e-15, 1.0e-12, 1.0e-8, 0x1p-26, 1.0e-4, 1.0e-2, 0.1};
    for (Real displacement : {0.0, 0.01})
        for (Real stddev : stdDevs)
            for (int j : {-42, -1, 0, 1, 42})
            {
                Real strike = forward;
                for (int i = 0; i < std::abs(j); ++i)
                    strike = std::nextafter(strike, j > 0 ? 1.0 : 0.0);
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    const Real sign = Integer(type);
                    const Real value = blackFormulaT<Real>(type, strike, forward, stddev, df, displacement);
                    BOOST_TEST_CONTEXT(type << ", displacement " << displacement << ", stdDev " << stddev << ", strike "
                                            << j << " ulps from the forward")
                    {
                        BOOST_CHECK_CLOSE_FRACTION(value, blackFormula(type, strike, forward, stddev, df, displacement),
                                                   1.0e-12);
                        if (stddev < QL_EPSILON)
                        {
                            BOOST_CHECK_EQUAL(value, df * std::max(sign * (forward - strike), 0.0));
                        }
                        else
                        {
                            // The forward less the strike before the displacement, which the sums keep only to an
                            // ulp of the larger one (#651).
                            const Real intrinsic = df * std::max(sign * (forward - strike), 0.0);
                            BOOST_CHECK_GE(value, intrinsic * (1.0 - 4.0 * QL_EPSILON));
                        }
                    }
                }
            }
}

BOOST_AUTO_TEST_CASE(testPutCallParityWithDisplacement)
{
    BOOST_TEST_MESSAGE("blackFormulaT put-call parity under a "
                       "non-zero displacement...");

    const Real strike = -0.002;
    const Real forward = 0.001;
    const Real stddev = 0.02;
    const DiscountFactor df = 0.995;
    const Real displacement = 0.01;

    Real call = blackFormulaT<Real>(Option::Call, strike, forward, stddev, df, displacement);
    Real put = blackFormulaT<Real>(Option::Put, strike, forward, stddev, df, displacement);
    // Parity is unchanged by displacement: Call - Put = df * (F - K)
    Real lhs = call - put;
    Real rhs = df * (forward - strike);
    BOOST_CHECK_SMALL(std::fabs(lhs - rhs), 1.0e-12);
}

BOOST_AUTO_TEST_CASE(testInvalidInputsRejected)
{
    BOOST_TEST_MESSAGE("blackFormulaT rejects strike+displacement<0 and "
                       "forward+displacement<=0 with clear errors...");

    // strike + displacement < 0
    BOOST_CHECK_THROW(blackFormulaT<Real>(Option::Call, -0.05, 0.01, 0.1, 1.0, 0.01), QuantLib::Error);

    // forward + displacement <= 0
    BOOST_CHECK_THROW(blackFormulaT<Real>(Option::Call, 0.01, -0.05, 0.1, 1.0, 0.01), QuantLib::Error);
}

#ifdef QL_ENABLE_AAD

BOOST_AUTO_TEST_CASE(testAadDeltaMatchesAnalyticDelta)
{
    BOOST_TEST_MESSAGE("blackFormulaT<AADReal> with reverse-mode AAD "
                       "produces dPrice/dForward = df * N(d1)...");

    const Real strike = 100.0;
    const Real forward = 105.0;
    const Real stddev = 0.20 * std::sqrt(0.5);
    const DiscountFactor df = std::exp(-0.03 * 0.5);

    // Differentiate the Black formula w.r.t. the forward.
    auto pricer = [&](AADReal F)
    {
        // strike, stddev, df held as constants (deduce the
        // appropriate AADReal types where the templated function
        // requires them).
        AADReal sd = stddev;
        AADReal d = df;
        return blackFormulaT<AADReal>(Option::Call, strike, F, sd, d);
    };
    Real aadDelta = aadDerivative(pricer, forward);

    // Analytic Black delta on the forward measure: df * N(d1)
    Real d1 = std::log(forward / strike) / stddev + 0.5 * stddev;
    CumulativeNormalDistribution N;
    Real analyticDelta = df * N(d1);

    BOOST_CHECK_SMALL(std::fabs(aadDelta - analyticDelta), 1.0e-10);
}

BOOST_AUTO_TEST_CASE(testAadDeepOutOfTheMoneyDeltas)
{
    BOOST_TEST_MESSAGE("blackFormulaT<AADReal> keeps value and delta deep "
                       "out of the money...");

    // N(x) as 0.5*(1 + erf(x/sqrt(2))) cancels for large negative x: at these
    // points the value came out as 0 and the delta with the wrong sign (#85).
    const Real forward = 100.0;
    const Real stddev = 0.20;
    const DiscountFactor df = 0.97;
    const Real invSqrt2 = 0.7071067811865475;

    const auto check = [&](Option::Type type, Real strike)
    {
        const Real sign = Integer(type);
        const auto pricer = [&](AADReal F)
        {
            AADReal sd = stddev;
            AADReal d = df;
            return blackFormulaT<AADReal>(type, strike, F, sd, d);
        };
        const Real d1 = std::log(forward / strike) / stddev + 0.5 * stddev;
        const Real analyticDelta = df * sign * 0.5 * std::erfc(-sign * d1 * invSqrt2);
        BOOST_CHECK_SMALL((aadDerivative(pricer, forward) - analyticDelta) / analyticDelta, 1.0e-10);
        AADReal F = forward;
        BOOST_CHECK_GT(codi::RealTraits::getPassiveValue(pricer(F)), 0.0);
    };
    check(Option::Put, 20.0);
    check(Option::Put, 10.0);
    check(Option::Call, 800.0);
}

#endif // QL_ENABLE_AAD

BOOST_AUTO_TEST_SUITE_END()
BOOST_AUTO_TEST_SUITE_END()
