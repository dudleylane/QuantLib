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
#include <boost/multiprecision/cpp_bin_float.hpp>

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

BOOST_AUTO_TEST_CASE(testWiderTypesKeepTheirPrecisionInTheTails)
{
    BOOST_TEST_MESSAGE("blackFormulaT on a wider type keeps its precision "
                       "in the tails...");

    // #658: the branch for T other than Real took 1/sqrt(2) and 1/sqrt(pi) as doubles, so a wider T was no closer
    // than a double in the tails: up to 4.7e-13 relatively on these rows, as the terms near the forward move by about
    // c^2 times the constants' rounding, c = x / s, and the value out of the money is about c^2 times smaller than
    // them. Options out of the money at 4 and 8 standard deviations, in each of the template's three forms, against
    // Black's formula in 45 digits on the same doubles: within 1e-30 where the form is exact to T's precision, and
    // within 1e-15 near the forward, where #633's form below 2^-26 leaves out s^2 / 12 of N(d1) - N(d2), and #645's
    // series from there its seventh term, each below a double's rounding (#687).
    using R50 = boost::multiprecision::cpp_bin_float_50;
    struct Row
    {
        Real stdDev;
        int m;
        Real strike;
        const char* value;
        Real tolerance;
    };
    const Row rows[] = {
        {0x1p-27, -8, 99.9999940395357, "5.45662175554393414607791362298073775787355441e-23", 1.0e-15},
        {0x1p-27, -4, 99.9999970197678, "5.16392328061925279781822544699013589864020309e-12", 1.0e-15},
        {0x1p-27, 4, 100.00000298023228, "5.16392354365945157433252887815730614273260223e-12", 1.0e-15},
        {0x1p-27, 8, 100.00000596046465, "5.45662293831408983501835852230852876563305543e-23", 1.0e-15},
        {1e-06, -8, 99.9992000032, "7.32372525106178588600131043479650227110311643e-21", 1.0e-30},
        {1e-06, -4, 99.9996000008, "6.9308868182796250355407062068003657864085973e-10", 1.0e-30},
        {1e-06, 4, 100.0004000008, "6.93091454184167083589092522164940604552135629e-10", 1.0e-30},
        {1e-06, 8, 100.00080000320001, "7.32378383220326498639881427260538762781765085e-21", 1.0e-30},
        {0.0001, -8, 99.92003199146838, "7.32082561472871290187159025250603299888632876e-19", 1.0e-30},
        {0.0001, -4, 99.96000799893345, "6.92951463005163615974574324790211244865137446e-8", 1.0e-30},
        {0.0001, 4, 100.04000800106678, "6.93228699028873338156971573958319962269480521e-8", 1.0e-30},
        {0.0001, 8, 100.08003200853504, "7.32668461847198204454315526489531338287031211e-19", 1.0e-30},
        {0.01, -8, 92.31163463866358, "7.0365005468540500203931712374438222148393201e-17", 1.0e-15},
        {0.01, -4, 96.07894391523232, "6.79358237520645274326958342628555742356921044e-6", 1.0e-30},
        {0.01, 4, 104.08107741923882, "7.07083373147853884405253493684906643471705609e-6", 1.0e-30},
        {0.01, 8, 108.32870676749586, "7.62255004409464151619114993004401407954718512e-17", 1.0e-15},
        {0.05, -8, 67.03200460356393, "2.99718126136309910969134670837456200010606469e-16", 1.0e-15},
        {0.05, -4, 81.87307530779819, "3.13477758074096374670215312867260138264919642e-5", 1.0e-15},
        {0.05, 4, 122.14027581601698, "3.82882598333567208718338023486184450745125649e-5", 1.0e-15},
        {0.05, 8, 149.18246976412703, "4.47126902900903256525216501305155507998036536e-16", 1.0e-15},
        {0.1, -8, 44.932896411722155, "4.90330004626304476196443859951225942624904941e-16", 1.0e-30},
        {0.1, -4, 67.03200460356393, "5.66809059169784782877540308534630638432742579e-5", 1.0e-15},
        {0.1, 4, 149.18246976412703, "8.45579753316294326074117931173689167515469456e-5", 1.0e-15},
        {0.1, 8, 222.55409284924679, "1.09124949376374077605824811315726835836613007e-15", 1.0e-30},
        {0.2, -8, 20.189651799465537, "6.54965044589059933215674573280868914693329682e-16", 1.0e-30},
        {0.2, -4, 44.932896411722155, "9.24966317026970104124015702271301916249892066e-5", 1.0e-30},
        {0.2, 4, 222.55409284924679, "2.05855039602046093699000852557525583829999834e-4", 1.0e-30},
        {0.2, 8, 495.3032424395115, "3.24406310269502531434628518007897256943968801e-15", 1.0e-30},
    };
    const Real forward = 100.0, discount = 0.97;
    for (const Row& row : rows)
    {
        const Option::Type type = row.m > 0 ? Option::Call : Option::Put;
        const R50 value = blackFormulaT<R50>(type, row.strike, R50(forward), R50(row.stdDev), R50(discount));
        const Real error = static_cast<Real>(abs(value / R50(row.value) - 1));
        BOOST_TEST_CONTEXT(type << ", stdDev " << row.stdDev << ", strike at " << row.m << " standard deviations")
        {
            BOOST_CHECK_SMALL(error, row.tolerance);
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
