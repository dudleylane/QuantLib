/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*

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
#include <ql/exercise.hpp>
#include <ql/instruments/payoffs.hpp>
#include <ql/instruments/vanillaoption.hpp>
#include <ql/math/comparison.hpp>
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/pricingengines/blackcalculator.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/blackformulatemplate.hpp>
#include <ql/pricingengines/blackscholescalculator.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/baroneadesiwhaleyengine.hpp>
#include <ql/pricingengines/vanilla/juquadraticengine.hpp>
#include <ql/processes/blackscholesprocess.hpp>
#include <ql/quotes/simplequote.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <algorithm>
#include <cmath>
#include <iomanip>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(BlackCalculatorTests)

struct BlackCalculatorTestData
{
    Option::Type type;
    Real strike;
    Real forward;
    Real stdDev;
    Real discount;
    Real tolerance;
    Real refValue;
};

BOOST_AUTO_TEST_CASE(testBlackCalculatorBasicValues)
{
    BOOST_TEST_MESSAGE("Testing BlackCalculator basic option values...");

    BlackCalculatorTestData values[] = {
        // type, strike, forward, stdDev, discount, tolerance
        {Option::Call, 100.0, 100.0, 0.20, 1.0, 1e-8, 7.9655674554058038}, // ATM Call
        {Option::Put, 100.0, 100.0, 0.20, 1.0, 1e-8, 7.9655674554058038},  // ATM Put
        {Option::Call, 90.0, 100.0, 0.20, 1.0, 1e-8, 13.589108116054803},  // ITM Call
        {Option::Put, 110.0, 100.0, 0.20, 1.0, 1e-8, 14.292010941409899},  // ITM Put
        {Option::Call, 110.0, 100.0, 0.20, 1.0, 1e-8, 4.2920109414098846}, // OTM Call
        {Option::Put, 90.0, 100.0, 0.20, 1.0, 1e-8, 3.5891081160548062},   // OTM Put
        {Option::Call, 100.0, 100.0, 0.0, 1.0, 1e-8, 0.0},                 // Zero vol Call
        {Option::Put, 100.0, 100.0, 0.0, 1.0, 1e-8, 0.0},                  // Zero vol Put
    };

    for (auto& data : values)
    {
        // Test constructor with Option::Type
        BlackCalculator calc1(data.type, data.strike, data.forward, data.stdDev, data.discount);
        Real value1 = calc1.value();

        // Test constructor with Payoff
        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(data.type, data.strike));
        BlackCalculator calc2(payoff, data.forward, data.stdDev, data.discount);
        Real value2 = calc2.value();

        // Both constructors should give the same result
        Real error = std::fabs(value1 - value2);
        if (error > data.tolerance)
        {
            BOOST_ERROR("BlackCalculator constructor mismatch for "
                        << (data.type == Option::Call ? "Call" : "Put") << " strike=" << data.strike
                        << " forward=" << data.forward << " stdDev=" << data.stdDev << " discount=" << data.discount
                        << " value1=" << value1 << " value2=" << value2 << " error=" << error);
        }

        Real error2 = std::fabs(value1 - data.refValue);
        if (error2 > data.tolerance)
        {
            BOOST_ERROR("BlackCalculator constructor rf value error for "
                        << (data.type == Option::Call ? "Call" : "Put") << " strike=" << data.strike
                        << " forward=" << data.forward << " stdDev=" << data.stdDev << " discount=" << data.discount
                        << " value1=" << value1 << " value2=" << value2 << " error=" << error);
        }

        // Basic sanity checks
        if (data.stdDev == 0.0)
        {
            // With zero volatility, option value should be intrinsic value
            Real intrinsic = data.discount * std::max(0.0, data.type == Option::Call ? data.forward - data.strike :
                                                                                       data.strike - data.forward);
            if (std::fabs(value1 - intrinsic) > data.tolerance)
            {
                BOOST_ERROR("BlackCalculator zero volatility test failed for "
                            << (data.type == Option::Call ? "Call" : "Put") << " expected=" << intrinsic
                            << " calculated=" << value1);
            }
        }

        // Option value should be non-negative
        if (value1 < -data.tolerance)
        {
            BOOST_ERROR("BlackCalculator negative option value: " << value1);
        }
    }
}

BOOST_AUTO_TEST_CASE(testBlackCalculatorGreeks)
{
    BOOST_TEST_MESSAGE("Testing BlackCalculator Greeks calculations...");

    Real forward = 100.0;
    Real strike = 105.0;
    Real stdDev = 0.20;
    Real discount = 0.95;
    Real spot = 98.0;
    Real maturity = 1.0;
    Real tolerance = 1e-6;
    Real refDelta = 0.42921547913932068;
    Real refDeltaFwd = 0.42063116955653351;
    Real refGamma = 0.019527733248736884;
    Real refGammaFwd = 0.018754435012086908;
    Real refTheta = -4.31290436588883;
    Real refVega = 37.508870024173795;
    Real refRho = 36.452803157675653;
    Real refElasticity = 7.4974624362037323;
    Real refElasticityFwd = 7.4974624362037199;
    Real refItmCashProb = 0.36544163566592136;
    Real refItmAssetProb = 0.44276965216477238;
    Real refDividendRho = -42.063116955653371;
    Real refStrikeSensitivity = -0.34716955388262527;
    Real refStrikeGamma = 0.017010825407788574;
    Real refVanna = 0.65822482825836837;
    Real refVolga = 9.2856964243177753;

    BlackCalculator calc(Option::Call, strike, forward, stdDev, discount);

    Real delta = calc.delta(spot);
    Real deltaForward = calc.deltaForward();
    Real gamma = calc.gamma(spot);
    Real gammaForward = calc.gammaForward();
    Real theta = calc.theta(spot, maturity);
    Real vega = calc.vega(maturity);
    Real rho = calc.rho(maturity);
    Real elasticity = calc.elasticity(spot);
    Real elasticityForward = calc.elasticityForward();
    Real itmCashProb = calc.itmCashProbability();
    Real itmAssetProb = calc.itmAssetProbability();
    Real dividendRho = calc.dividendRho(maturity);
    Real strikeSensitivity = calc.strikeSensitivity();
    Real strikeGamma = calc.strikeGamma();
    Real vanna = calc.vanna(spot, maturity);
    Real volga = calc.volga(maturity);

    if (std::fabs(deltaForward - refDeltaFwd) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call fwd delta error");
    }

    if (std::fabs(delta - refDelta) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call delta error");
    }

    if (std::fabs(gammaForward - refGammaFwd) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call fwd gamma error");
    }

    if (std::fabs(gamma - refGamma) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call gamma error");
    }

    if (std::fabs(theta - refTheta) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call theta error");
    }

    if (std::fabs(vega - refVega) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call vega error");
    }

    if (std::fabs(rho - refRho) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call rho error");
    }

    if (std::fabs(elasticityForward - refElasticityFwd) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call fwd elasticity error");
    }

    if (std::fabs(elasticity - refElasticity) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call elasticity error");
    }

    if (std::fabs(itmCashProb - refItmCashProb) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call itm cash probability error");
    }

    if (std::fabs(itmAssetProb - refItmAssetProb) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call itm asset probability error");
    }

    if (std::fabs(dividendRho - refDividendRho) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call dividend rho error");
    }

    if (std::fabs(strikeSensitivity - refStrikeSensitivity) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call strike sensitivity error");
    }

    if (std::fabs(strikeGamma - refStrikeGamma) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call strike gamma error");
    }

    if (std::fabs(vanna - refVanna) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call vanna error");
    }

    if (std::fabs(volga - refVolga) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call volga error");
    }
}

BOOST_AUTO_TEST_CASE(testBlackCalculatorPutCallParity)
{
    BOOST_TEST_MESSAGE("Testing BlackCalculator put-call parity...");

    Real forward = 100.0;
    Real strike = 105.0;
    Real stdDev = 0.25;
    Real discount = 0.95;
    Real tolerance = 1e-10;

    BlackCalculator callCalc(Option::Call, strike, forward, stdDev, discount);
    BlackCalculator putCalc(Option::Put, strike, forward, stdDev, discount);

    Real callValue = callCalc.value();
    Real putValue = putCalc.value();

    // Put-Call parity: C - P = discount * (F - K)
    Real paritylhs = callValue - putValue;
    Real parityrhs = discount * (forward - strike);
    Real parityError = std::fabs(paritylhs - parityrhs);

    if (parityError > tolerance)
    {
        BOOST_ERROR("BlackCalculator put-call parity violation: " << "C-P=" << paritylhs << " discount*(F-K)="
                                                                  << parityrhs << " error=" << parityError);
    }
}

BOOST_AUTO_TEST_CASE(testBlackCalculatorEdgeCases)
{
    BOOST_TEST_MESSAGE("Testing BlackCalculator edge cases...");

    Real tolerance = 1e-10;

    // Test zero volatility
    {
        BlackCalculator calc(Option::Call, 100.0, 100.0, 0.0, 1.0);
        Real value = calc.value();
        Real refValue = 0.0;
        if (std::fabs(value - refValue) > tolerance)
        {
            BOOST_ERROR("BlackCalculator failed for zero volatility: " << value);
        }
    }

    // Test very high volatility
    {
        BlackCalculator calc(Option::Call, 100.0, 100.0, 2.0, 1.0);
        Real value = calc.value();
        Real refValue = 68.268949213708595;
        if (std::fabs(value - refValue) > tolerance)
        {
            BOOST_ERROR("BlackCalculator failed for very high volatility: " << value);
        }
    }

    // Test deep ITM call
    {
        BlackCalculator calc(Option::Call, 50.0, 100.0, 0.20, 1.0);
        Real value = calc.value();
        Real intrinsicValue = 100.0 - 50.0; // Should be close to intrinsic
        if (value < intrinsicValue - tolerance)
        {
            BOOST_ERROR("BlackCalculator deep ITM call below intrinsic: " << value << " vs " << intrinsicValue);
        }
    }

    // Test deep OTM call
    {
        BlackCalculator calc(Option::Call, 150.0, 100.0, 0.20, 1.0);
        Real value = calc.value();
        if (value < 0 || value > 10.0)
        { // Should be small positive value
            BOOST_ERROR("BlackCalculator deep OTM call unreasonable: " << value);
        }
    }
}

BOOST_AUTO_TEST_CASE(testBlackCalculatorNumericalDerivatives)
{
    BOOST_TEST_MESSAGE("Testing BlackCalculator numerical derivative consistency...");

    Real forward = 100.0;
    Real strike = 100.0;
    Real stdDev = 0.20;
    Real discount = 0.95;
    Real maturity = 1.0;
    Real bump = 1e-4;
    Real tolerance = 1e-3;

    BlackCalculator calc(Option::Call, strike, forward, stdDev, discount);

    // Test delta via finite differences
    BlackCalculator calcUp(Option::Call, strike, forward + bump, stdDev, discount);
    BlackCalculator calcDown(Option::Call, strike, forward - bump, stdDev, discount);

    Real analyticalDelta = calc.deltaForward();
    Real numericalDelta = (calcUp.value() - calcDown.value()) / (2.0 * bump);
    Real deltaError = std::fabs(analyticalDelta - numericalDelta);

    if (deltaError > tolerance)
    {
        BOOST_ERROR("BlackCalculator delta finite difference test failed: "
                    << "analytical=" << analyticalDelta << " numerical=" << numericalDelta << " error=" << deltaError);
    }

    // Test gamma via finite differences
    Real analyticalGamma = calc.gammaForward();
    Real numericalGamma = (calcUp.deltaForward() - calcDown.deltaForward()) / (2.0 * bump);
    Real gammaError = std::fabs(analyticalGamma - numericalGamma);

    if (gammaError > tolerance)
    {
        BOOST_ERROR("BlackCalculator gamma finite difference test failed: "
                    << "analytical=" << analyticalGamma << " numerical=" << numericalGamma << " error=" << gammaError);
    }

    Real vanna = calc.vanna(forward, maturity);
    Real volga = calc.volga(maturity);

    // Finite difference for vanna: dVega/dForward
    Real vegaFwdUp = calcUp.vega(maturity);
    Real vegaFwdDown = calcDown.vega(maturity);
    Real vannaFD = (vegaFwdUp - vegaFwdDown) / (2.0 * bump);

    if (std::fabs(vanna - vannaFD) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call vanna error: analytical=" << vanna << " finite-diff=" << vannaFD
                                                                    << " error=" << (vanna - vannaFD));
    }

    // Finite difference for volga: dVega/dVol
    BlackCalculator calcVolUp(Option::Call, strike, forward, stdDev + bump, discount);
    BlackCalculator calcVolDown(Option::Call, strike, forward, stdDev - bump, discount);
    Real vegaVolUp = calcVolUp.vega(maturity);
    Real vegaVolDown = calcVolDown.vega(maturity);
    Real volgaFD = (vegaVolUp - vegaVolDown) / (2.0 * bump);

    if (std::fabs(volga - volgaFD) > tolerance)
    {
        BOOST_ERROR("BlackCalculator call volga error: analytical=" << volga << " finite-diff=" << volgaFD
                                                                    << " error=" << (volga - volgaFD));
    }
}

BOOST_AUTO_TEST_CASE(testBlackCalculatorZeroVolatilityGreeks)
{
    BOOST_TEST_MESSAGE("Testing BlackCalculator Greeks with zero volatility...");

    Real tolerance = 1e-10;
    Real forward = 100.0;
    Real discount = 1.0;
    Real spot = 98.0;
    Real maturity = 1.0;
    Real stdDev = 0.0; // Zero volatility

    // Test different moneyness scenarios
    struct ZeroVolTestCase
    {
        Option::Type type;
        Real strike;
        std::string description;
        Real expectedDelta;
        Real expectedGamma;
        Real expectedVega;
        Real expectedTheta; // Approximate expected theta
    };

    ZeroVolTestCase testCases[] = {// ITM options should have delta = 1 for calls, -1 for puts (approximately)
                                   {Option::Call, 90.0, "ITM Call", 1.0, 0.0, 0.0, 0.0},
                                   {Option::Put, 110.0, "ITM Put", -1.0, 0.0, 0.0, 0.0},
                                   // ATM options have undefined behavior at zero vol, but should be finite
                                   {Option::Call, 100.0, "ATM Call", 0.5, 0.0, 0.0, 0.0},
                                   {Option::Put, 100.0, "ATM Put", -0.5, 0.0, 0.0, 0.0},
                                   // OTM options should have delta = 0
                                   {Option::Call, 110.0, "OTM Call", 0.0, 0.0, 0.0, 0.0},
                                   {Option::Put, 90.0, "OTM Put", 0.0, 0.0, 0.0, 0.0}};

    for (const auto& testCase : testCases)
    {
        BlackCalculator calc(testCase.type, testCase.strike, forward, stdDev, discount);

        Real deltaForward = calc.deltaForward();
        Real delta = calc.delta(spot);
        Real gammaForward = calc.gammaForward();
        Real gamma = calc.gamma(spot);
        Real vega = calc.vega(maturity);
        Real theta = calc.theta(spot, maturity);
        Real rho = calc.rho(maturity);
        Real dividendRho = calc.dividendRho(maturity);

        // All Greeks should be finite (not NaN or infinite)
        if (!std::isfinite(deltaForward) || !std::isfinite(delta) || !std::isfinite(gammaForward) ||
            !std::isfinite(gamma) || !std::isfinite(vega) || !std::isfinite(theta) || !std::isfinite(rho) ||
            !std::isfinite(dividendRho))
        {
            BOOST_ERROR("BlackCalculator " << testCase.description
                                           << " produced non-finite Greeks with zero volatility");
        }

        // Gamma should be zero (no convexity with zero vol)
        if (std::fabs(gammaForward) > tolerance || std::fabs(gamma) > tolerance)
        {
            BOOST_ERROR("BlackCalculator " << testCase.description << " gamma should be zero with zero volatility: "
                                           << "gammaForward=" << gammaForward << " gamma=" << gamma);
        }

        // Vega should be zero (no vol sensitivity)
        if (std::fabs(vega) > tolerance)
        {
            BOOST_ERROR("BlackCalculator " << testCase.description
                                           << " vega should be zero with zero volatility: " << vega);
        }

        // For clearly ITM/OTM cases, check delta bounds
        if (testCase.strike < forward * 0.95)
        { // Clearly ITM call
            if (testCase.type == Option::Call && (deltaForward < 0.99 || deltaForward > 1.01))
            {
                BOOST_ERROR("BlackCalculator ITM call deltaForward should be ~1.0 with zero vol: " << deltaForward);
            }
        }
        if (testCase.strike > forward * 1.05)
        { // Clearly OTM call
            if (testCase.type == Option::Call && std::fabs(deltaForward) > tolerance)
            {
                BOOST_ERROR("BlackCalculator OTM call deltaForward should be ~0.0 with zero vol: " << deltaForward);
            }
        }

        // Strike sensitivities should be finite
        Real strikeSens = calc.strikeSensitivity();
        Real strikeGamma = calc.strikeGamma();

        if (!std::isfinite(strikeSens) || !std::isfinite(strikeGamma))
        {
            BOOST_ERROR("BlackCalculator " << testCase.description
                                           << " strike sensitivities should be finite with zero volatility");
        }

        Real vanna = calc.vanna(spot, maturity);
        Real volga = calc.volga(maturity);

        if (std::fabs(vanna) > tolerance)
        {
            BOOST_ERROR("BlackCalculator " << testCase.description
                                           << " vanna should be zero with zero volatility: " << vanna);
        }
        if (std::fabs(volga) > tolerance)
        {
            BOOST_ERROR("BlackCalculator " << testCase.description
                                           << " volga should be zero with zero volatility: " << volga);
        }
    }

    // Test specific edge case: very small but non-zero volatility to ensure it still works
    Real smallVol = 1e-12;
    BlackCalculator calcSmallVol(Option::Call, 100.0, forward, smallVol, discount);

    Real deltaSmallVol = calcSmallVol.deltaForward();
    Real gammaSmallVol = calcSmallVol.gammaForward();
    Real vegaSmallVol = calcSmallVol.vega(maturity);

    // These should be finite and reasonable
    if (!std::isfinite(deltaSmallVol) || !std::isfinite(gammaSmallVol) || !std::isfinite(vegaSmallVol))
    {
        BOOST_ERROR("BlackCalculator failed for very small volatility");
    }

    // Delta should be close to 0.5 for ATM
    if (std::fabs(deltaSmallVol - discount * 0.5) > 0.1)
    {
        BOOST_ERROR("BlackCalculator ATM delta with small vol unreasonable: " << deltaSmallVol);
    }
}

BOOST_AUTO_TEST_CASE(testBlackCalculatorZeroVolatilityLimit)
{
    BOOST_TEST_MESSAGE("Testing BlackCalculator at zero volatility against a tiny one...");

    const Real spot = 100.0, strike = 100.0, discount = 0.9, tiny = 1.0e-9;
    const Time maturity = 1.0;

    const auto check = [&](const ext::shared_ptr<StrikedTypePayoff>& payoff, Real forward, Real tolerance)
    {
        const BlackCalculator zero(payoff, forward, 0.0, discount);
        const BlackCalculator limit(payoff, forward, tiny, discount);
        BOOST_TEST_CONTEXT(payoff->name() << " " << payoff->optionType() << ", forward " << forward)
        {
            BOOST_CHECK_SMALL(zero.value() - limit.value(), tolerance);
            BOOST_CHECK_SMALL(zero.delta(spot) - limit.delta(spot), tolerance);
            BOOST_CHECK_SMALL(zero.deltaForward() - limit.deltaForward(), tolerance);
            BOOST_CHECK_SMALL(zero.strikeSensitivity() - limit.strikeSensitivity(), tolerance);
            BOOST_CHECK_SMALL(zero.rho(maturity) - limit.rho(maturity), tolerance);
            BOOST_CHECK_SMALL(zero.dividendRho(maturity) - limit.dividendRho(maturity), tolerance);
            BOOST_CHECK_SMALL(zero.theta(spot, maturity) - limit.theta(spot, maturity), tolerance);
        }
    };

    for (Option::Type type : {Option::Call, Option::Put})
    {
        const ext::shared_ptr<StrikedTypePayoff> payoffs[] = {ext::make_shared<PlainVanillaPayoff>(type, strike),
                                                              ext::make_shared<CashOrNothingPayoff>(type, strike, 10.0),
                                                              ext::make_shared<AssetOrNothingPayoff>(type, strike),
                                                              ext::make_shared<GapPayoff>(type, strike, 90.0)};
        for (const auto& payoff : payoffs)
        {
            check(payoff, 120.0, 1.0e-10);
            check(payoff, 80.0, 1.0e-10);
        }
        // At the money the value differs by about 0.4 tiny, and rho by rounding over tiny.
        check(payoffs[0], strike, 1.0e-5);
    }
}

BOOST_AUTO_TEST_CASE(testBlackCalculatorVannaAndVolgaOfEveryPayoff)
{
    BOOST_TEST_MESSAGE("Testing BlackCalculator vanna and volga of every payoff...");

    // #193: every payoff took the vanilla option's vanna and volga, and volga was the derivative of vega in the
    // standard deviation, off by sqrt(T). The references differentiate the value numerically at 50 digits (mpmath),
    // with the spot at 98, r 3 %, q 1 %, a volatility of 20 %, a strike of 105, a cash payoff of 10 and, for the gap
    // option, a second strike of 95.
    const Real spot = 98.0, r = 0.03, q = 0.01, vol = 0.20, strike = 105.0;

    const auto payoff = [&](int kind, Option::Type type) -> ext::shared_ptr<StrikedTypePayoff>
    {
        switch (kind)
        {
            case 0:
                return ext::make_shared<PlainVanillaPayoff>(type, strike);
            case 1:
                return ext::make_shared<CashOrNothingPayoff>(type, strike, 10.0);
            case 2:
                return ext::make_shared<AssetOrNothingPayoff>(type, strike);
            default:
                return ext::make_shared<GapPayoff>(type, strike, 95.0);
        }
    };

    // The calls' values. A put's are the same for a vanilla or gap option, whose call less put is a forward, and the
    // opposite for a digital one, whose call and put add up to a certain payment.
    struct Reference
    {
        int kind;
        Time maturity;
        Real vanna, volga;
    };
    const Reference references[] = {
        {0, 0.25, 1.1535272664931643054, 33.344444036573564081},
        {0, 1.0, 0.67413685999881116858, 9.5771300398156322677},
        {0, 2.0, 0.47656763695992381716, -2.5703642003370959040},
        {0, 10.0, 0.17169004440697774126, -27.847008010781431753},
        {1, 0.25, -0.94424049664847642690, -81.125966989411471049},
        {1, 1.0, -0.88404569593266916028, -44.018921526154388396},
        {1, 2.0, -0.66410109407338786254, -18.657998474950035381},
        {1, 10.0, -0.25053287408792578972, 32.622599880157448719},
        {2, 0.25, -8.7609979483158381771, -818.47820935224688193},
        {2, 1.0, -8.6083429472942150144, -452.62154598480544589},
        {2, 2.0, -6.4964938508106487395, -198.47934818731246741},
        {2, 10.0, -2.4589051335162430508, 314.69029073087177980},
        {3, 0.25, 0.20928676984468787846, -47.781522952837906968},
        {3, 1.0, -0.20990883593385799170, -34.441791486338756128},
        {3, 2.0, -0.18753345711346404538, -21.228362675287131285},
        {3, 10.0, -0.078842829680948048458, 4.7755918693760169663},
    };

    for (const auto& reference : references)
    {
        for (Option::Type type : {Option::Call, Option::Put})
        {
            const Real sign = type == Option::Put && (reference.kind == 1 || reference.kind == 2) ? -1.0 : 1.0;
            const Time t = reference.maturity;
            const BlackCalculator calc(payoff(reference.kind, type), spot * std::exp((r - q) * t), vol * std::sqrt(t),
                                       std::exp(-r * t));
            BOOST_TEST_CONTEXT(payoff(reference.kind, type)->description() << ", T = " << t)
            {
                BOOST_CHECK_SMALL(calc.vanna(spot, t) / (sign * reference.vanna) - 1.0, 1.0e-12);
                BOOST_CHECK_SMALL(calc.volga(t) / (sign * reference.volga) - 1.0, 1.0e-12);
            }
        }
    }
}


BOOST_AUTO_TEST_CASE(testBlackCalculatorGreeksAtAZeroStrike)
{
    BOOST_TEST_MESSAGE("Testing BlackCalculator Greeks at a zero strike...");

    // #201: at a strike that close() takes for zero, initialize() takes d1 and d2 as infinite and the densities as
    // zero, and eight Greeks multiplied those zeros by something infinite. Such an option can't end out of the money.
    // A vanilla or asset-or-nothing call is worth S e^(-qT), a cash-or-nothing call its cash discounted, a gap call
    // the difference, and a put nothing; theta is minus their derivatives in the expiry.
    const Real spot = 100.0, r = 0.03, q = 0.01, vol = 0.20, cash = 10.0, secondStrike = 95.0;
    const Time maturity = 1.0;
    const Real forward = spot * std::exp((r - q) * maturity), discount = std::exp(-r * maturity);
    const Real asset = spot * std::exp(-q * maturity);

    // Two strikes inside close()'s band, and one outside it, whose densities underflow without its help.
    for (Real strike : {0.0, 1.0e-30, 1.0e-20})
    {
        for (Option::Type type : {Option::Call, Option::Put})
        {
            const Real call = type == Option::Call ? 1.0 : 0.0;
            struct Case
            {
                ext::shared_ptr<StrikedTypePayoff> payoff;
                Real value, theta, strikeSensitivity;
            };
            const Case cases[] = {
                {ext::make_shared<PlainVanillaPayoff>(type, strike), call * asset, call * q * asset, -call * discount},
                {ext::make_shared<CashOrNothingPayoff>(type, strike, cash), call * cash * discount,
                 call * r * cash * discount, 0.0},
                {ext::make_shared<AssetOrNothingPayoff>(type, strike), call * asset, call * q * asset, 0.0},
                {ext::make_shared<GapPayoff>(type, strike, secondStrike), call * (asset - secondStrike * discount),
                 call * (q * asset - r * secondStrike * discount), 0.0}};

            for (const auto& c : cases)
            {
                const BlackCalculator calc(c.payoff, forward, vol * std::sqrt(maturity), discount);
                BOOST_TEST_CONTEXT(c.payoff->description())
                {
                    BOOST_CHECK_SMALL(calc.value() - c.value, 1.0e-12);
                    BOOST_CHECK_SMALL(calc.theta(spot, maturity) - c.theta, 1.0e-12);
                    BOOST_CHECK_SMALL(calc.strikeSensitivity() - c.strikeSensitivity, 1.0e-12);
                    BOOST_CHECK_SMALL(calc.gamma(spot), 1.0e-12);
                    BOOST_CHECK_SMALL(calc.gammaForward(), 1.0e-12);
                    BOOST_CHECK_SMALL(calc.vega(maturity), 1.0e-12);
                    BOOST_CHECK_SMALL(calc.strikeGamma(), 1.0e-12);
                    BOOST_CHECK_SMALL(calc.vanna(spot, maturity), 1.0e-12);
                    BOOST_CHECK_SMALL(calc.volga(maturity), 1.0e-12);
                }
            }
        }
    }

    // BlackScholesCalculator takes them from BlackCalculator.
    const BlackScholesCalculator bs(Option::Call, 0.0, spot, std::exp(-q * maturity), vol * std::sqrt(maturity),
                                    discount);
    BOOST_CHECK_SMALL(bs.gamma(), 1.0e-12);
    BOOST_CHECK_SMALL(bs.theta(maturity) - q * asset, 1.0e-12);
    BOOST_CHECK_SMALL(bs.vega(maturity), 1.0e-12);

    // And so does the engine through which a call struck at zero is usually priced.
    const Date today(9, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dayCounter = Actual365Fixed();
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(spot)), Handle<YieldTermStructure>(flatRate(today, q, dayCounter)),
        Handle<YieldTermStructure>(flatRate(today, r, dayCounter)),
        Handle<BlackVolTermStructure>(flatVol(today, vol, dayCounter)));
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 0.0),
                         ext::make_shared<EuropeanExercise>(today + 365));
    option.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
    BOOST_CHECK_SMALL(option.NPV() - asset, 1.0e-12);
    BOOST_CHECK_SMALL(option.gamma(), 1.0e-12);
    BOOST_CHECK_SMALL(option.vega(), 1.0e-12);
    BOOST_CHECK_SMALL(option.theta() - q * asset, 1.0e-12);
    BOOST_CHECK_SMALL(option.strikeSensitivity() + discount, 1.0e-12);
}

BOOST_AUTO_TEST_CASE(testBlackCalculatorInTheMoneyProbabilitiesOfEachType)
{
    BOOST_TEST_MESSAGE("Testing BlackCalculator in-the-money probabilities of each type...");

    // #235: itmCashProbability() and itmAssetProbability() gave a put the call's, N(d2) and N(d1). A put is in the
    // money below the strike, so its are N(-d2) and N(-d1), as blackFormulaCashItmProbability and
    // blackFormulaAssetItmProbability give, and for every payoff, whose type sets the side of the strike. The two
    // compute d2 differently, so they agree to rounding.
    const Real forward = 100.0, discount = 0.95;
    const auto payoff = [](int kind, Option::Type type, Real strike) -> ext::shared_ptr<StrikedTypePayoff>
    {
        switch (kind)
        {
            case 0:
                return ext::make_shared<PlainVanillaPayoff>(type, strike);
            case 1:
                return ext::make_shared<CashOrNothingPayoff>(type, strike, 10.0);
            case 2:
                return ext::make_shared<AssetOrNothingPayoff>(type, strike);
            default:
                return ext::make_shared<GapPayoff>(type, strike, 95.0);
        }
    };

    std::vector<std::pair<Real, Real>> strikesAndStdDevs;
    for (Real strike : {60.0, 95.0, 100.0, 105.0, 160.0})
        for (Real stdDev : {0.05, 0.2, 1.0, 3.0})
            strikesAndStdDevs.emplace_back(strike, stdDev);
    // Far from the money, where a put's or a call's probabilities are about 1e-16 to 1e-15, and 1 - N(d) would lose
    // most of their digits.
    strikesAndStdDevs.emplace_back(20.0, 0.2);
    strikesAndStdDevs.emplace_back(500.0, 0.2);

    for (const auto& [strike, stdDev] : strikesAndStdDevs)
    {
        for (Option::Type type : {Option::Call, Option::Put})
        {
            const Real cash = blackFormulaCashItmProbability(type, strike, forward, stdDev);
            const Real asset = blackFormulaAssetItmProbability(type, strike, forward, stdDev);
            for (int kind = 0; kind < 4; ++kind)
            {
                const BlackCalculator calc(payoff(kind, type, strike), forward, stdDev, discount);
                BOOST_TEST_CONTEXT(payoff(kind, type, strike)->description() << ", stdDev " << stdDev)
                {
                    BOOST_CHECK_CLOSE_FRACTION(calc.itmCashProbability(), cash, 1.0e-12);
                    BOOST_CHECK_CLOSE_FRACTION(calc.itmAssetProbability(), asset, 1.0e-12);
                }
            }
            // A cash-or-nothing option's value is the discounted cash times the first, and an asset-or-nothing
            // option's the discounted forward times the second.
            const BlackCalculator vanilla(type, strike, forward, stdDev, discount);
            const BlackCalculator cashOrNothing(ext::make_shared<CashOrNothingPayoff>(type, strike, 1.0), forward,
                                                stdDev, discount);
            const BlackCalculator assetOrNothing(ext::make_shared<AssetOrNothingPayoff>(type, strike), forward, stdDev,
                                                 discount);
            BOOST_TEST_CONTEXT((type == Option::Call ? "call" : "put")
                               << ", strike " << strike << ", stdDev " << stdDev)
            {
                BOOST_CHECK_SMALL(cashOrNothing.value() / discount - vanilla.itmCashProbability(), 1.0e-14);
                BOOST_CHECK_SMALL(assetOrNothing.value() / (discount * forward) - vanilla.itmAssetProbability(),
                                  1.0e-14);
            }
        }
        // A call's and a put's add up to 1.
        const BlackCalculator call(Option::Call, strike, forward, stdDev, discount);
        const BlackCalculator put(Option::Put, strike, forward, stdDev, discount);
        BOOST_TEST_CONTEXT("strike " << strike << ", stdDev " << stdDev)
        {
            BOOST_CHECK_SMALL(call.itmCashProbability() + put.itmCashProbability() - 1.0, 1.0e-15);
            BOOST_CHECK_SMALL(call.itmAssetProbability() + put.itmAssetProbability() - 1.0, 1.0e-15);
        }
    }

    // Where initialize() takes d1 and d2 as infinite: a zero strike, which no put ends below, and no volatility
    // away from the money. (With no volatility at the money, d1 and d2 are 0, and both types get 1/2.)
    struct Limit
    {
        Real strike, stdDev, call;
    };
    for (const Limit& limit : {Limit{0.0, 0.2, 1.0}, Limit{90.0, 0.0, 1.0}, Limit{110.0, 0.0, 0.0}})
    {
        for (Option::Type type : {Option::Call, Option::Put})
        {
            const Real expected = type == Option::Call ? limit.call : 1.0 - limit.call;
            const BlackCalculator calc(type, limit.strike, forward, limit.stdDev, discount);
            BOOST_TEST_CONTEXT((type == Option::Call ? "call" : "put")
                               << ", strike " << limit.strike << ", stdDev " << limit.stdDev)
            {
                BOOST_CHECK_EQUAL(calc.itmCashProbability(), expected);
                BOOST_CHECK_EQUAL(calc.itmAssetProbability(), expected);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testEnginesReportAPutsOwnInTheMoneyProbability)
{
    BOOST_TEST_MESSAGE("Testing that engines report a put's own in-the-money probability...");

    // #235: AnalyticEuropeanEngine, and Barone-Adesi-Whaley and Ju where early exercise is never optimal, report
    // BlackCalculator's itmCashProbability() as the option's, so a put's was the call's. #235's market: the spot at
    // 100, a strike of 105, a volatility of 20 % and a year on Actual/365 (Fixed), with r 3 % and q 0, where an
    // American call is never exercised early, and with r 0 and q 1 %, where an American put isn't.
    const Real spot = 100.0, strike = 105.0, vol = 0.20;
    const Date today(15, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dayCounter = Actual365Fixed();
    const Date maturity = today + 365;
    const Time t = dayCounter.yearFraction(today, maturity);

    struct Market
    {
        Rate r, q;
        Option::Type european;
    };
    for (const Market& market : {Market{0.03, 0.0, Option::Call}, Market{0.0, 0.01, Option::Put}})
    {
        const auto process = ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(spot)),
            Handle<YieldTermStructure>(flatRate(today, market.q, dayCounter)),
            Handle<YieldTermStructure>(flatRate(today, market.r, dayCounter)),
            Handle<BlackVolTermStructure>(flatVol(today, vol, dayCounter)));
        const Real forward = spot * std::exp((market.r - market.q) * t);
        const Real stdDev = vol * std::sqrt(t);

        Real sum = 0.0;
        for (Option::Type type : {Option::Call, Option::Put})
        {
            const Real expected = blackFormulaCashItmProbability(type, strike, forward, stdDev);
            const auto payoff = ext::make_shared<PlainVanillaPayoff>(type, strike);
            BOOST_TEST_CONTEXT((type == Option::Call ? "call" : "put") << ", r " << market.r << ", q " << market.q)
            {
                VanillaOption european(payoff, ext::make_shared<EuropeanExercise>(maturity));
                european.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
                BOOST_CHECK_CLOSE_FRACTION(european.itmCashProbability(), expected, 1.0e-12);
                sum += european.itmCashProbability();

                if (type == market.european)
                {
                    VanillaOption american(payoff, ext::make_shared<AmericanExercise>(today, maturity));
                    american.setPricingEngine(ext::make_shared<BaroneAdesiWhaleyApproximationEngine>(process));
                    BOOST_CHECK_CLOSE_FRACTION(american.itmCashProbability(), expected, 1.0e-12);
                    american.setPricingEngine(ext::make_shared<JuQuadraticApproximationEngine>(process));
                    BOOST_CHECK_CLOSE_FRACTION(american.itmCashProbability(), expected, 1.0e-12);
                }
            }
        }
        BOOST_CHECK_SMALL(sum - 1.0, 1.0e-15);
    }
}

BOOST_AUTO_TEST_CASE(testBlackCalculatorPutsFarOutOfTheMoney)
{
    BOOST_TEST_MESSAGE("Testing BlackCalculator on puts far out of the money...");

    // #561: a put's alpha and beta were N(d1) - 1 and 1 - N(d2), and its digital puts took 1 - N(d2) and 1 - N(d1),
    // which keep only the rounding of N(d1) and N(d2) near 1. Struck at 100 on a forward of 100 e^0.03, discounted at
    // e^-0.05, a put was 5.8e-5 off, relatively, at a standard deviation of 0.005, below zero at 0.0036742 and 0 at
    // 0.003; on a forward of 110 at 0.01 the put, both digital puts and the forward delta were all 0. The expected
    // values are the formulas' in quad precision on these inputs; blackFormula and blackFormulaForwardDerivative take
    // N(-d1) and N(-d2) themselves.
    //
    // Each tolerance is about ten times the largest error measured on these rows: 8.3e-12 on the values, 2.0e-13 on
    // the digital puts and 1.8e-11 on the forward delta, whose terms in the density cancel.
    const Real valueTolerance = 1.0e-10, digitalTolerance = 2.0e-12, deltaTolerance = 2.0e-10;
    const Real strike = 100.0, discount = std::exp(-0.05), cash = 10.0, forward = 100.0 * std::exp(0.03);
    struct Row
    {
        Real forward, stdDev, put, cashOrNothing, assetOrNothing, deltaForward;
    };
    const Row rows[] = {
        {forward, 0.005, 7.5489348363741999e-11, 9.5302898954807464e-09, 9.5227409606443732e-08,
         -9.2413014323967603e-10},
        {forward, 0.0036742, 6.7856787541025412e-18, 1.5516854282358716e-15, 1.5510068603604613e-14,
         -1.5051676801399043e-16},
        {forward, 0.003, 2.165240369502546e-25, 7.3588458517414288e-23, 7.3566806113719262e-22,
         -7.1392578410487934e-24},
        {110.0, 0.02, 3.654813707228638e-07, 9.4146529504524499e-06, 9.3781048133801634e-05, -8.5255498303456029e-07},
        {110.0, 0.01, 7.981051506154402e-23, 7.7730748956950821e-21, 7.765093844188927e-20, -7.0591762219899336e-22}};
    for (const Row& row : rows)
    {
        const BlackCalculator put(Option::Put, strike, row.forward, row.stdDev, discount);
        const BlackCalculator cashOrNothing(ext::make_shared<CashOrNothingPayoff>(Option::Put, strike, cash),
                                            row.forward, row.stdDev, discount);
        const BlackCalculator assetOrNothing(ext::make_shared<AssetOrNothingPayoff>(Option::Put, strike), row.forward,
                                             row.stdDev, discount);
        BOOST_TEST_CONTEXT("forward " << row.forward << ", stdDev " << row.stdDev)
        {
            BOOST_CHECK_CLOSE_FRACTION(put.value(), row.put, valueTolerance);
            BOOST_CHECK_CLOSE_FRACTION(
                put.value(), blackFormula(Option::Put, strike, row.forward, row.stdDev, discount), valueTolerance);
            BOOST_CHECK_CLOSE_FRACTION(cashOrNothing.value(), row.cashOrNothing, digitalTolerance);
            BOOST_CHECK_CLOSE_FRACTION(assetOrNothing.value(), row.assetOrNothing, digitalTolerance);
            BOOST_CHECK_CLOSE_FRACTION(put.deltaForward(), row.deltaForward, deltaTolerance);
            BOOST_CHECK_CLOSE_FRACTION(
                put.deltaForward(),
                blackFormulaForwardDerivative(Option::Put, strike, row.forward, row.stdDev, discount), deltaTolerance);
        }
    }

    // AnalyticEuropeanEngine prices through it: the second row's put, on a spot of 100 with r 5 % and q 2 % continuous
    // on Actual/365 (Fixed) over a year, at a volatility of 0.36742 %.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dayCounter = Actual365Fixed();
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
        Handle<YieldTermStructure>(flatRate(today, 0.02, dayCounter)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dayCounter)),
        Handle<BlackVolTermStructure>(flatVol(today, 0.0036742, dayCounter)));
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Put, strike),
                         ext::make_shared<EuropeanExercise>(today + 365));
    option.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
    BOOST_CHECK_CLOSE_FRACTION(option.NPV(), rows[1].put, valueTolerance);
}

BOOST_AUTO_TEST_CASE(testBlackCalculatorNearTheForward)
{
    BOOST_TEST_MESSAGE("Testing BlackCalculator near the forward at small standard deviations...");

    // #633: below QL_EPSILON BlackCalculator took an option whose forward was within close() of its strike as one at
    // the money, with N(d1) = N(d2) = 1/2: in the money it priced at half its value without volatility, and out of the
    // money below zero, to -3.8e-11 on a forward of 10,000. From QL_EPSILON, F N(d1) - K N(d2) is the difference of
    // two numbers near F / 2 where the option is worth about 0.4 F s D: up to 1e-15 it priced below zero, where
    // blackFormula refused it, and at 1e-12 it was up to 1.1e-2 of its value off. Strikes up to 60 ulps either side
    // of forwards of 1, 100 and 10,000, and at them, at standard deviations from 0 to 1e-8.
    const Real discount = 0.97, cash = 10.0;
    const int ulps[] = {-60, -42, -20, -2, -1, 0, 1, 2, 20, 42, 60};
    const Real stdDevs[] = {0.0, 1.0e-17, 1.0e-16, QL_EPSILON, 1.0e-15, 1.0e-14, 1.0e-12, 1.0e-10, 1.0e-8};
    for (Real forward : {1.0, 100.0, 1.0e4})
        for (Real stdDev : stdDevs)
            for (int j : ulps)
            {
                Real strike = forward;
                for (int i = 0; i < std::abs(j); ++i)
                    strike = std::nextafter(strike, j > 0 ? 2.0 * forward : 0.0);
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    const Real intrinsic = discount * std::max(Integer(type) * (forward - strike), 0.0);
                    const BlackCalculator calculator(type, strike, forward, stdDev, discount);
                    const BlackCalculator gap(ext::make_shared<GapPayoff>(type, strike, strike), forward, stdDev,
                                              discount);
                    const BlackCalculator cashOrNothing(ext::make_shared<CashOrNothingPayoff>(type, strike, cash),
                                                        forward, stdDev, discount);
                    const BlackCalculator assetOrNothing(ext::make_shared<AssetOrNothingPayoff>(type, strike), forward,
                                                         stdDev, discount);
                    const Real values[] = {calculator.value(), blackFormula(type, strike, forward, stdDev, discount),
                                           blackFormulaT<Real>(type, strike, forward, stdDev, discount)};
                    BOOST_TEST_CONTEXT(type << ", forward " << forward << ", stdDev " << stdDev << ", strike " << j
                                            << " ulps from it")
                    {
                        for (Real value : values)
                        {
                            if (stdDev < QL_EPSILON)
                            {
                                // The value without volatility, within 0.4 F s D of the option's, less than the
                                // rounding of F.
                                BOOST_CHECK_EQUAL(value, intrinsic);
                            }
                            else
                            {
                                // Never below the value without volatility, beyond its rounding, and at the money
                                // D F erf(s / sqrt(8)).
                                BOOST_CHECK_GE(value, intrinsic * (1.0 - 4.0 * QL_EPSILON));
                                if (j == 0)
                                    BOOST_CHECK_CLOSE_FRACTION(
                                        value, discount * forward * std::erf(stdDev / std::sqrt(8.0)), 1.0e-14);
                            }
                        }

                        // A gap option paid at its strike is the plain one; the digital options are each the
                        // discounted payoff times its probability.
                        BOOST_CHECK_EQUAL(gap.value(), calculator.value());
                        BOOST_CHECK_EQUAL(cashOrNothing.value(),
                                          discount * (cash * cashOrNothing.itmCashProbability()));
                        BOOST_CHECK_EQUAL(assetOrNothing.value(),
                                          discount * (forward * assetOrNothing.itmAssetProbability()));

                        // Without volatility each is on its own side of the strike unless the forward is the strike.
                        if (stdDev == 0.0)
                        {
                            const Real probability = j == 0 ? 0.5 : (intrinsic > 0.0 ? 1.0 : 0.0);
                            BOOST_CHECK_EQUAL(cashOrNothing.itmCashProbability(), probability);
                            BOOST_CHECK_EQUAL(assetOrNothing.itmAssetProbability(), probability);
                        }
                    }
                }
                BOOST_TEST_CONTEXT("forward " << forward << ", stdDev " << stdDev << ", strike " << j
                                              << " ulps from it")
                {
                    const Real parity = BlackCalculator(Option::Call, strike, forward, stdDev, discount).value() -
                                        BlackCalculator(Option::Put, strike, forward, stdDev, discount).value();
                    BOOST_CHECK_SMALL(parity - discount * (forward - strike), 4.0 * QL_EPSILON * discount * forward);
                }
            }

    // Against the formula in 50 digits on these inputs, on a forward of 100 discounted at 0.97: on the parent the rows
    // at QL_EPSILON were below zero or up to 9.5 times their value off, those at 1e-12 up to 1.1e-2 of it and those
    // just below 2^-26 up to 1.2e-6. Each tolerance is about ten times the largest error measured on its rows: 2.2e-15
    // on those within two standard deviations of the forward, and 5.4e-13 on those eight out, where the value's two
    // terms cancel.
    const Real nearTolerance = 2.0e-14, farTolerance = 5.0e-12;
    struct Row
    {
        Option::Type type;
        Real stdDev, strike, value, tolerance;
    };
    const Row rows[] = {
        {Option::Put, QL_EPSILON, 99.999999999999829, 2.16086992615277105e-29, farTolerance},
        {Option::Call, QL_EPSILON, 99.999999999999986, 1.71868746193178072e-14, nearTolerance},
        {Option::Put, QL_EPSILON, 99.999999999999986, 3.40234554557186437e-15, nearTolerance},
        {Option::Call, QL_EPSILON, 100.00000000000004, 2.26001188068747470e-16, nearTolerance},
        {Option::Call, QL_EPSILON, 100.00000000000017, 2.16086992615299918e-29, farTolerance},
        {Option::Put, 1.0e-12, 99.9999999992, 7.32371459510731761e-27, farTolerance},
        {Option::Call, 1.0e-12, 99.999999999949992, 6.76916304118868167e-11, nearTolerance},
        {Option::Put, 1.0e-12, 99.999999999949992, 1.91838726013748402e-11, nearTolerance},
        {Option::Call, 1.0e-12, 100.00000000019999, 8.23833018208035908e-13, nearTolerance},
        {Option::Call, 1.0e-12, 100.0000000008, 7.32371459902785960e-27, farTolerance},
        {Option::Put, 1.4901161193847655e-08, 99.999988079071755, 1.09132440433791535e-22, farTolerance},
        {Option::Call, 1.4901161193847655e-08, 99.99999925494194, 1.00860395939211191e-06, nearTolerance},
        {Option::Put, 1.4901161193847655e-08, 99.99999925494194, 2.85897641490500585e-07, nearTolerance},
        {Option::Call, 1.4901161193847655e-08, 100.00000298023228, 1.22725690712885560e-08, nearTolerance},
        {Option::Call, 1.4901161193847655e-08, 100.00001192092967, 1.09132453443393014e-22, farTolerance}};
    for (const Row& row : rows)
    {
        BOOST_TEST_CONTEXT(row.type << ", stdDev " << row.stdDev << ", strike " << row.strike)
        {
            BOOST_CHECK_CLOSE_FRACTION(BlackCalculator(row.type, row.strike, 100.0, row.stdDev, 0.97).value(),
                                       row.value, row.tolerance);
            BOOST_CHECK_CLOSE_FRACTION(blackFormula(row.type, row.strike, 100.0, row.stdDev, 0.97), row.value,
                                       row.tolerance);
            BOOST_CHECK_CLOSE_FRACTION(blackFormulaT<Real>(row.type, row.strike, 100.0, row.stdDev, 0.97), row.value,
                                       row.tolerance);
        }
    }

    // Where (F - K) / K overflows, the density at d2 is 0 and a call is worth its value without volatility.
    BOOST_CHECK_EQUAL(BlackCalculator(Option::Call, 1.0e-20, 1.0e300, 1.0e-10, discount).value(),
                      discount * (1.0e300 - 1.0e-20));
    BOOST_CHECK_EQUAL(blackFormula(Option::Call, 1.0e-20, 1.0e300, 1.0e-10, discount), discount * (1.0e300 - 1.0e-20));
    BOOST_CHECK_EQUAL(blackFormulaT<Real>(Option::Call, 1.0e-20, 1.0e300, 1.0e-10, discount),
                      discount * (1.0e300 - 1.0e-20));
}

BOOST_AUTO_TEST_CASE(testBlackCalculatorGreeksNearTheForward)
{
    BOOST_TEST_MESSAGE("Testing BlackCalculator's Greeks near the forward at small standard deviations...");

    // #639: every Greek but vanna and volga took F alpha' + x beta', which for a plain option is F n(d1) - K n(d2) = 0,
    // as the difference of two numbers near F n(d1), and divided it by the standard deviation s or by s^2, and vega
    // took log(K / F) / s^2; near the forward the rounding outweighed the Greek, and from QL_EPSILON to 1e-14 a plain
    // call's deltas, gammas, vega and rhos could have the wrong sign. At s = QL_EPSILON itself the Greeks took their
    // limits without volatility, where the constructor takes the volatility, and from 2^-26 on d1 and d2 came from
    // log(F / K), off by up to QL_EPSILON / (2 s). Each Greek of plain and cash-or-nothing calls and puts against its
    // closed form, with d1 and d2 from log1p((F - K) / K): strikes up to 20 ulps either side of forwards of 1 and 100,
    // at them, and F exp(m s) for m of +-0.5, +-2 and +-8, at standard deviations from QL_EPSILON to 1e-4.
    const Real discount = 0.97, cash = 10.0, maturity = 2.0, rootT = std::sqrt(maturity);
    const Real stdDevs[] = {QL_EPSILON, 1.0e-15, 1.0e-14, 1.0e-12, 1.0e-10, 1.0e-8, 0x1p-26, 1.0e-6, 1.0e-4};
    const NormalDistribution density;
    const CumulativeNormalDistribution cumulative;
    // Each Greek within 1e-12 of its closed form, or of the size of the closed form's terms where they cancel: in d1
    // and d2, x / s and s / 2, and the factors 1 - d1 d2 and d1^2 d2 - d1 - d2.
    const auto check = [](const char* greek, Real value, Real expected, Real size)
    {
        BOOST_TEST_CONTEXT(greek)
        {
            BOOST_CHECK_LE(std::fabs(value - expected),
                           1.0e-12 * std::max({std::fabs(value), std::fabs(expected), size}));
        }
    };
    for (Real forward : {1.0, 100.0})
        for (Real s : stdDevs)
        {
            Real strikes[13];
            int k = 0;
            for (int j : {-20, -2, -1, 0, 1, 2, 20})
            {
                Real strike = forward;
                for (int i = 0; i < std::abs(j); ++i)
                    strike = std::nextafter(strike, j > 0 ? 2.0 * forward : 0.0);
                strikes[k++] = strike;
            }
            for (Real m : {-8.0, -2.0, -0.5, 0.5, 2.0, 8.0})
                strikes[k++] = forward * std::exp(m * s);
            const Real F = forward, S = 0.95 * forward, D = discount, T = maturity, C = cash;
            for (Real K : strikes)
            {
                const Real x = std::log1p((F - K) / K), d1 = x / s + 0.5 * s, d2 = d1 - s;
                const Real n1 = density(d1), n2 = density(d2), dSize = std::fabs(x / s) + 0.5 * s;
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    const Real w = Integer(type), N1 = cumulative(w * d1), N2 = cumulative(w * d2);
                    BOOST_TEST_CONTEXT(type << ", forward " << F << ", stdDev " << s << ", strike "
                                            << std::setprecision(17) << K)
                    {
                        const BlackCalculator plain(type, K, F, s, D);
                        const Real delta = D * w * N1 * F / S, gamma = D * n1 * F / (S * S * s);
                        check("plain forward delta", plain.deltaForward(), D * w * N1, 0.0);
                        check("plain delta", plain.delta(S), delta, 0.0);
                        check("plain forward gamma", plain.gammaForward(), D * n1 / (F * s), 0.0);
                        check("plain gamma", plain.gamma(S), gamma, 0.0);
                        check("plain vega", plain.vega(T), D * F * n1 * rootT, 0.0);
                        check(
                            "plain theta", plain.theta(S, T),
                            -(std::log(D) * plain.value() + std::log(F / S) * S * delta + 0.5 * s * s * S * S * gamma) /
                                T,
                            (std::fabs(std::log(D) * plain.value()) + std::fabs(std::log(F / S) * S * delta) +
                             0.5 * s * s * S * S * gamma) /
                                T);
                        check("plain rho", plain.rho(T), T * D * w * K * N2, 0.0);
                        check("plain dividend rho", plain.dividendRho(T), -T * D * w * F * N1, 0.0);
                        check("plain strike sensitivity", plain.strikeSensitivity(), -D * w * N2, 0.0);
                        check("plain strike gamma", plain.strikeGamma(), D * n2 / (K * s), 0.0);
                        check("plain vanna", plain.vanna(S, T), -D * rootT * F * n1 * d2 / (S * s),
                              D * rootT * F * n1 * dSize / (S * s));
                        check("plain volga", plain.volga(T), D * T * F * n1 * d1 * d2 / s,
                              D * T * F * n1 * dSize * dSize / s);

                        const BlackCalculator digital(ext::make_shared<CashOrNothingPayoff>(type, K, C), F, s, D);
                        const Real cDelta = D * w * C * n2 / (S * s), cGamma = -D * w * C * n2 * d1 / (S * S * s * s),
                                   cGammaSize = D * C * n2 * dSize / (S * S * s * s);
                        check("cash-or-nothing forward delta", digital.deltaForward(), D * w * C * n2 / (F * s), 0.0);
                        check("cash-or-nothing delta", digital.delta(S), cDelta, 0.0);
                        check("cash-or-nothing forward gamma", digital.gammaForward(),
                              -D * w * C * n2 * d1 / (F * F * s * s), D * C * n2 * dSize / (F * F * s * s));
                        check("cash-or-nothing gamma", digital.gamma(S), cGamma, cGammaSize);
                        check("cash-or-nothing vega", digital.vega(T), -D * w * C * n2 * d1 * rootT / s,
                              D * C * n2 * dSize * rootT / s);
                        check("cash-or-nothing theta", digital.theta(S, T),
                              -(std::log(D) * digital.value() + std::log(F / S) * S * cDelta +
                                0.5 * s * s * S * S * cGamma) /
                                  T,
                              (std::fabs(std::log(D) * digital.value()) + std::fabs(std::log(F / S) * S * cDelta) +
                               0.5 * s * s * S * S * cGammaSize) /
                                  T);
                        check("cash-or-nothing rho", digital.rho(T), T * D * C * (w * n2 / s - N2),
                              T * D * C * (n2 / s + N2));
                        check("cash-or-nothing dividend rho", digital.dividendRho(T), -T * D * w * C * n2 / s, 0.0);
                        check("cash-or-nothing strike sensitivity", digital.strikeSensitivity(),
                              -D * w * C * n2 / (K * s), 0.0);
                        check("cash-or-nothing strike gamma", digital.strikeGamma(),
                              D * w * C * n2 * (1.0 - d2 / s) / (K * K * s),
                              D * C * n2 * (1.0 + dSize / s) / (K * K * s));
                        check("cash-or-nothing vanna", digital.vanna(S, T),
                              -D * w * C * rootT * n2 * (1.0 - d1 * d2) / (S * s * s),
                              D * C * rootT * n2 * (1.0 + dSize * dSize) / (S * s * s));
                        check("cash-or-nothing volga", digital.volga(T),
                              -D * w * C * T * n2 * (d1 * d1 * d2 - d1 - d2) / (s * s),
                              D * C * T * n2 * (dSize * dSize * dSize + 2.0 * dSize) / (s * s));
                    }
                }
            }
        }
}

BOOST_AUTO_TEST_CASE(testBlackCalculatorNearTheForwardBelowAnEighth)
{
    BOOST_TEST_MESSAGE("Testing BlackCalculator near the forward at standard deviations up to 2^-3...");

    // #645: from 2^-26, where #633's form stops, BlackCalculator, blackFormula and blackFormulaT took the value as
    // F N(d1) - K N(d2), two terms near F / 2 where the option is worth about 0.4 F s D, so it kept a rounding of the
    // forward's size: near the money about QL_EPSILON / (0.4 s) of the value, more out of the money, and in the money
    // it could fall below the value without volatility. Strikes F exp(m s) for m from -37.15 to 37.15 on forwards of
    // 1, 100 and 10,000, at standard deviations from 2^-26 to 0.12: each is never below the value without volatility,
    // beyond its rounding, a gap option paid at its strike is the plain one, and a call less a put is the discounted
    // forward less the strike. At 37.15 standard deviations the density at the midpoint of d1 and d2 is 0, where a
    // put's N(-d2) isn't.
    const Real discount = 0.97;
    const Real stdDevs[] = {0x1p-26, 1.0e-7, 1.0e-6, 1.0e-5, 1.0e-4, 1.0e-3, 1.0e-2, 0.05, 0x1p-4, 0.08, 0.1, 0.12};
    for (Real forward : {1.0, 100.0, 1.0e4})
        for (Real stdDev : stdDevs)
            for (Real m : {-37.15, -20.0, -12.0, -8.0, -6.0, -4.0, -2.0, 2.0, 4.0, 6.0, 8.0, 12.0, 20.0, 37.15})
            {
                const Real strike = forward * std::exp(m * stdDev);
                BOOST_TEST_CONTEXT("forward " << forward << ", stdDev " << stdDev << ", strike " << m
                                              << " standard deviations from it")
                {
                    for (Option::Type type : {Option::Call, Option::Put})
                    {
                        const Real intrinsic = discount * std::max(Integer(type) * (forward - strike), 0.0);
                        const BlackCalculator calculator(type, strike, forward, stdDev, discount);
                        const BlackCalculator gap(ext::make_shared<GapPayoff>(type, strike, strike), forward, stdDev,
                                                  discount);
                        const Real values[] = {calculator.value(),
                                               blackFormula(type, strike, forward, stdDev, discount),
                                               blackFormulaT<Real>(type, strike, forward, stdDev, discount)};
                        BOOST_TEST_CONTEXT(type)
                        {
                            for (Real value : values)
                                BOOST_CHECK_GE(value, intrinsic * (1.0 - 4.0 * QL_EPSILON));
                            BOOST_CHECK_EQUAL(gap.value(), calculator.value());
                        }
                    }
                    const Real parity = BlackCalculator(Option::Call, strike, forward, stdDev, discount).value() -
                                        BlackCalculator(Option::Put, strike, forward, stdDev, discount).value();
                    BOOST_CHECK_SMALL(parity - discount * (forward - strike),
                                      4.0 * QL_EPSILON * discount * std::max(forward, strike));
                }
            }

    // Against the formula in 50 digits on these inputs, on a forward of 100 discounted at 0.97: on the parent the rows
    // within two standard deviations were 1.5e-14 to 1.3e-7 of their value off, and those four to eight out, up to
    // 1e-2, 5.6e-12 to 1.2e-6. Within two standard deviations the tolerance is 1e-14, where the largest error measured
    // on these rows is 3.8e-15; further out 2e-12, where the value's two terms cancel and the rounding of N's argument
    // weighs about (x / s)^4 QL_EPSILON (6.7e-13 measured; the rows at 0.08 eight out need the series' last term,
    // 1.1e-11 and 6.0e-12 of their values); and 1e-11 on the two rows twelve out and beyond a factor 2, where the
    // formula keeps its two terms (9.1e-13 measured) and the series would be 1.4e-10 off or more.
    const Real nearTolerance = 1.0e-14, farTolerance = 2.0e-12;
    struct Row
    {
        Option::Type type;
        Real stdDev, strike, value, tolerance;
    };
    const Row rows[] = {{Option::Put, 0x1p-26, 99.9999970197678, 1.22725686271375477e-8, nearTolerance},
                        {Option::Put, 1.0e-7, 99.999980000002, 8.23598070895014727e-8, nearTolerance},
                        {Option::Call, 1.0e-6, 100.0002000002, 8.23598977522222373e-7, nearTolerance},
                        {Option::Put, 1.0e-5, 99.99800001999986, 8.23589917878593553e-6, nearTolerance},
                        {Option::Call, 1.0e-4, 100.02000200013335, 8.23680516955191436e-5, nearTolerance},
                        {Option::Put, 1.0e-4, 99.99999999999983, 3.86974011819879487e-3, nearTolerance},
                        {Option::Put, 1.0e-3, 99.9000499833375, 8.07756021580222488e-3, nearTolerance},
                        {Option::Put, 1.0e-2, 98.01986733067552, 8.15395201149566582e-3, nearTolerance},
                        {Option::Put, 0.03, 94.17645335842487, 2.39755936131900870e-2, nearTolerance},
                        {Option::Put, 0.05, 90.48374180359595, 3.91619162121804378e-2, nearTolerance},
                        {Option::Call, 0x1p-4, 113.31484530668263, 5.47736965897301389e-2, nearTolerance},
                        {Option::Call, 0.08, 117.35108709918103, 7.13305762400201648e-2, nearTolerance},
                        {Option::Put, 0.12, 78.66278610665535, 8.75319558862215688e-2, nearTolerance},
                        {Option::Call, 0.124, 128.14599321940213, 1.15433873165586528e-1, nearTolerance},
                        {Option::Put, 0x1p-26, 99.9999940395357, 1.03278462981983879e-11, farTolerance},
                        {Option::Call, 0x1p-26, 100.00001192092967, 1.09132453443393822e-22, farTolerance},
                        {Option::Put, 1.0e-7, 100.000060000018, 5.82000174574194143e-5, farTolerance},
                        {Option::Put, 1.0e-7, 99.999920000032, 7.32375164558061152e-22, farTolerance},
                        {Option::Call, 1.0e-6, 100.0004000008, 6.93091454184167084e-10, farTolerance},
                        {Option::Put, 1.0e-5, 99.99200031999148, 7.32346159572802112e-20, farTolerance},
                        {Option::Call, 1.0e-4, 100.08003200853504, 7.32668461847198204e-19, farTolerance},
                        {Option::Put, 1.0e-3, 99.20319148370606, 7.29451714739242432e-18, farTolerance},
                        {Option::Put, 1.0e-3, 99.60079893439915, 6.91705194384464120e-7, farTolerance},
                        {Option::Call, 1.0e-2, 108.32870676749586, 7.62255004409464152e-17, farTolerance},
                        {Option::Put, 0.08, 52.729242404304856, 4.25120376401174929e-16, farTolerance},
                        {Option::Call, 0.08, 189.64808793049514, 8.06232665247751580e-16, farTolerance},
                        {Option::Put, 0.12, 23.692775868212177, 8.26032489957701841e-34, 1.0e-11},
                        {Option::Call, 0.12, 422.0695816996552, 3.48643187506776656e-33, 1.0e-11}};
    for (const Row& row : rows)
    {
        BOOST_TEST_CONTEXT(row.type << ", stdDev " << row.stdDev << ", strike " << std::setprecision(17) << row.strike)
        {
            BOOST_CHECK_CLOSE_FRACTION(BlackCalculator(row.type, row.strike, 100.0, row.stdDev, 0.97).value(),
                                       row.value, row.tolerance);
            BOOST_CHECK_CLOSE_FRACTION(blackFormula(row.type, row.strike, 100.0, row.stdDev, 0.97), row.value,
                                       row.tolerance);
            BOOST_CHECK_CLOSE_FRACTION(blackFormulaT<Real>(row.type, row.strike, 100.0, row.stdDev, 0.97), row.value,
                                       row.tolerance);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()