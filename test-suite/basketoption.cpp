/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003, 2004, 2005, 2008 StatPro Italia srl
 Copyright (C) 2004 Ferdinando Ametrano
 Copyright (C) 2004 Neil Firth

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
#include <ql/instruments/basketoption.hpp>
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/math/randomnumbers/sobolbrownianbridgersg.hpp>
#include <ql/math/statistics/incrementalstatistics.hpp>
#include <ql/models/equity/hestonmodel.hpp>
#include <ql/pricingengines/basket/bjerksundstenslandspreadengine.hpp>
#include <ql/pricingengines/basket/choibasketengine.hpp>
#include <ql/pricingengines/basket/denglizhoubasketengine.hpp>
#include <ql/pricingengines/basket/fd2dblackscholesvanillaengine.hpp>
#include <ql/pricingengines/basket/fdndimblackscholesvanillaengine.hpp>
#include <ql/pricingengines/basket/kirkengine.hpp>
#include <ql/pricingengines/basket/mcamericanbasketengine.hpp>
#include <ql/pricingengines/basket/mceuropeanbasketengine.hpp>
#include <ql/pricingengines/basket/operatorsplittingspreadengine.hpp>
#include <ql/pricingengines/basket/singlefactorbsmbasketengine.hpp>
#include <ql/pricingengines/basket/stulzengine.hpp>
#include <ql/pricingengines/basket/vectorbsmprocessextractor.hpp>
#include <ql/pricingengines/blackcalculator.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/vanilla/fdblackscholesvanillaengine.hpp>
#include <ql/processes/stochasticprocessarray.hpp>
#include <ql/quotes/simplequote.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/termstructures/volatility/equityfx/hestonblackvolsurface.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/termstructures/yield/zerocurve.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/time/daycounters/yearfractiontodate.hpp>
#include <ql/utilities/dataformatters.hpp>
#include <cmath>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(BasketOptionTests)

#undef REPORT_FAILURE_2
#define REPORT_FAILURE_2(greekName, basketType, payoff, exercise, s1, s2, q1, q2, r, today, v1, v2, rho, expected, \
                         calculated, error, tolerance)                                                             \
    BOOST_ERROR(exerciseTypeToString(exercise)                                                                     \
                << " " << payoff->optionType() << " option on " << basketTypeToString(basketType) << " with "      \
                << payoffTypeToString(payoff) << " payoff:\n"                                                      \
                << "1st underlying value: " << s1 << "\n"                                                          \
                << "2nd underlying value: " << s2 << "\n"                                                          \
                << "              strike: " << payoff->strike() << "\n"                                            \
                << "  1st dividend yield: " << io::rate(q1) << "\n"                                                \
                << "  2nd dividend yield: " << io::rate(q2) << "\n"                                                \
                << "      risk-free rate: " << io::rate(r) << "\n"                                                 \
                << "      reference date: " << today << "\n"                                                       \
                << "            maturity: " << exercise->lastDate() << "\n"                                        \
                << "1st asset volatility: " << io::volatility(v1) << "\n"                                          \
                << "2nd asset volatility: " << io::volatility(v2) << "\n"                                          \
                << "         correlation: " << rho << "\n\n"                                                       \
                << "    expected   " << greekName << ": " << expected << "\n"                                      \
                << "    calculated " << greekName << ": " << calculated << "\n"                                    \
                << "    error:            " << error << "\n"                                                       \
                << "    tolerance:        " << tolerance);

#undef REPORT_FAILURE_3
#define REPORT_FAILURE_3(greekName, basketType, payoff, exercise, s1, s2, s3, r, today, v1, v2, v3, rho, expected, \
                         calculated, error, tolerance)                                                             \
    BOOST_ERROR(exerciseTypeToString(exercise)                                                                     \
                << " " << payoff->optionType() << " option on " << basketTypeToString(basketType) << " with "      \
                << payoffTypeToString(payoff) << " payoff:\n"                                                      \
                << "1st underlying value: " << s1 << "\n"                                                          \
                << "2nd underlying value: " << s2 << "\n"                                                          \
                << "3rd underlying value: " << s3 << "\n"                                                          \
                << "              strike: " << payoff->strike() << "\n"                                            \
                << "      risk-free rate: " << io::rate(r) << "\n"                                                 \
                << "      reference date: " << today << "\n"                                                       \
                << "            maturity: " << exercise->lastDate() << "\n"                                        \
                << "1st asset volatility: " << io::volatility(v1) << "\n"                                          \
                << "2nd asset volatility: " << io::volatility(v2) << "\n"                                          \
                << "3rd asset volatility: " << io::volatility(v3) << "\n"                                          \
                << "         correlation: " << rho << "\n\n"                                                       \
                << "    expected   " << greekName << ": " << expected << "\n"                                      \
                << "    calculated " << greekName << ": " << calculated << "\n"                                    \
                << "    error:            " << error << "\n"                                                       \
                << "    tolerance:        " << tolerance);


enum BasketType
{
    MinBasket,
    MaxBasket,
    SpreadBasket
};

std::string basketTypeToString(BasketType basketType)
{
    switch (basketType)
    {
        case MinBasket:
            return "MinBasket";
        case MaxBasket:
            return "MaxBasket";
        case SpreadBasket:
            return "Spread";
    }
    QL_FAIL("unknown basket option type");
}

ext::shared_ptr<BasketPayoff> basketTypeToPayoff(BasketType basketType, const ext::shared_ptr<Payoff>& p)
{
    switch (basketType)
    {
        case MinBasket:
            return ext::shared_ptr<BasketPayoff>(new MinBasketPayoff(p));
        case MaxBasket:
            return ext::shared_ptr<BasketPayoff>(new MaxBasketPayoff(p));
        case SpreadBasket:
            return ext::shared_ptr<BasketPayoff>(new SpreadBasketPayoff(p));
    }
    QL_FAIL("unknown basket option type");
}

struct BasketOptionOneData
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

struct BasketOptionTwoData
{
    BasketType basketType;
    Option::Type type;
    Real strike;
    Real s1;
    Real s2;
    Rate q1;
    Rate q2;
    Rate r;
    Time t; // years
    Volatility v1;
    Volatility v2;
    Real rho;
    Real result;
    Real tol;
};

struct BasketOptionThreeData
{
    BasketType basketType;
    Option::Type type;
    Real strike;
    Real s1;
    Real s2;
    Real s3;
    Rate r;
    Time t; // months
    Volatility v1;
    Volatility v2;
    Volatility v3;
    Real rho;
    Real euroValue;
    Real amValue;
};

BasketOptionOneData oneDataValues[] = {
    //        type, strike,   spot,    q,    r,    t,  vol,   value, tol
    {Option::Put, 100.00, 80.00, 0.0, 0.06, 0.5, 0.4, 21.6059, 1e-2},
    {Option::Put, 100.00, 85.00, 0.0, 0.06, 0.5, 0.4, 18.0374, 1e-2},
    {Option::Put, 100.00, 90.00, 0.0, 0.06, 0.5, 0.4, 14.9187, 1e-2},
    {Option::Put, 100.00, 95.00, 0.0, 0.06, 0.5, 0.4, 12.2314, 1e-2},
    {Option::Put, 100.00, 100.00, 0.0, 0.06, 0.5, 0.4, 9.9458, 1e-2},
    {Option::Put, 100.00, 105.00, 0.0, 0.06, 0.5, 0.4, 8.0281, 1e-2},
    {Option::Put, 100.00, 110.00, 0.0, 0.06, 0.5, 0.4, 6.4352, 1e-2},
    {Option::Put, 100.00, 115.00, 0.0, 0.06, 0.5, 0.4, 5.1265, 1e-2},
    {Option::Put, 100.00, 120.00, 0.0, 0.06, 0.5, 0.4, 4.0611, 1e-2},

    // Longstaff Schwartz 1D example
    // use constant and three Laguerre polynomials
    // 100,000 paths and 50 timesteps per year
    {Option::Put, 40.00, 36.00, 0.0, 0.06, 1.0, 0.2, 4.478, 1e-2},
    {Option::Put, 40.00, 36.00, 0.0, 0.06, 2.0, 0.2, 4.840, 1e-2},
    {Option::Put, 40.00, 36.00, 0.0, 0.06, 1.0, 0.4, 7.101, 1e-2},
    {Option::Put, 40.00, 36.00, 0.0, 0.06, 2.0, 0.4, 8.508, 1e-2},

    {Option::Put, 40.00, 38.00, 0.0, 0.06, 1.0, 0.2, 3.250, 1e-2},
    {Option::Put, 40.00, 38.00, 0.0, 0.06, 2.0, 0.2, 3.745, 1e-2},
    {Option::Put, 40.00, 38.00, 0.0, 0.06, 1.0, 0.4, 6.148, 1e-2},
    {Option::Put, 40.00, 38.00, 0.0, 0.06, 2.0, 0.4, 7.670, 1e-2},

    {Option::Put, 40.00, 40.00, 0.0, 0.06, 1.0, 0.2, 2.314, 1e-2},
    {Option::Put, 40.00, 40.00, 0.0, 0.06, 2.0, 0.2, 2.885, 1e-2},
    {Option::Put, 40.00, 40.00, 0.0, 0.06, 1.0, 0.4, 5.312, 1e-2},
    {Option::Put, 40.00, 40.00, 0.0, 0.06, 2.0, 0.4, 6.920, 1e-2},

    {Option::Put, 40.00, 42.00, 0.0, 0.06, 1.0, 0.2, 1.617, 1e-2},
    {Option::Put, 40.00, 42.00, 0.0, 0.06, 2.0, 0.2, 2.212, 1e-2},
    {Option::Put, 40.00, 42.00, 0.0, 0.06, 1.0, 0.4, 4.582, 1e-2},
    {Option::Put, 40.00, 42.00, 0.0, 0.06, 2.0, 0.4, 6.248, 1e-2},

    {Option::Put, 40.00, 44.00, 0.0, 0.06, 1.0, 0.2, 1.110, 1e-2},
    {Option::Put, 40.00, 44.00, 0.0, 0.06, 2.0, 0.2, 1.690, 1e-2},
    {Option::Put, 40.00, 44.00, 0.0, 0.06, 1.0, 0.4, 3.948, 1e-2},
    {Option::Put, 40.00, 44.00, 0.0, 0.06, 2.0, 0.4, 5.647, 1e-2}};


BOOST_AUTO_TEST_CASE(testEuroTwoValues)
{

    BOOST_TEST_MESSAGE("Testing two-asset European basket options...");

    /*
        Data from:
        Excel spreadsheet www.maths.ox.ac.uk/~firth/computing/excel.shtml
        and
        "Option pricing formulas", E.G. Haug, McGraw-Hill 1998 pag 56-58
        European two asset max basket options
    */
    BasketOptionTwoData values[] = {
        //      basketType,   optionType, strike,    s1,    s2,   q1,   q2,    r,    t,   v1,   v2,  rho, result, tol
        // data from http://www.maths.ox.ac.uk/~firth/computing/excel.shtml
        {MinBasket, Option::Call, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.90, 10.898, 1.0e-3},
        {MinBasket, Option::Call, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.70, 8.483, 1.0e-3},
        {MinBasket, Option::Call, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.50, 6.844, 1.0e-3},
        {MinBasket, Option::Call, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.30, 5.531, 1.0e-3},
        {MinBasket, Option::Call, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.10, 4.413, 1.0e-3},
        {MinBasket, Option::Call, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.50, 0.70, 0.00, 4.981, 1.0e-3},
        {MinBasket, Option::Call, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.50, 0.30, 0.00, 4.159, 1.0e-3},
        {MinBasket, Option::Call, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.50, 0.10, 0.00, 2.597, 1.0e-3},
        {MinBasket, Option::Call, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.50, 0.10, 0.50, 4.030, 1.0e-3},

        {MaxBasket, Option::Call, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.90, 17.565, 1.0e-3},
        {MaxBasket, Option::Call, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.70, 19.980, 1.0e-3},
        {MaxBasket, Option::Call, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.50, 21.619, 1.0e-3},
        {MaxBasket, Option::Call, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.30, 22.932, 1.0e-3},
        {MaxBasket, Option::Call, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.10, 24.049, 1.1e-3},
        {MaxBasket, Option::Call, 100.0, 80.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.30, 16.508, 1.0e-3},
        {MaxBasket, Option::Call, 100.0, 80.0, 80.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.30, 8.049, 1.0e-3},
        {MaxBasket, Option::Call, 100.0, 80.0, 120.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.30, 30.141, 1.0e-3},
        {MaxBasket, Option::Call, 100.0, 120.0, 120.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.30, 42.889, 1.0e-3},

        {MinBasket, Option::Put, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.90, 11.369, 1.0e-3},
        {MinBasket, Option::Put, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.70, 12.856, 1.0e-3},
        {MinBasket, Option::Put, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.50, 13.890, 1.0e-3},
        {MinBasket, Option::Put, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.30, 14.741, 1.0e-3},
        {MinBasket, Option::Put, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.10, 15.485, 1.0e-3},

        {MinBasket, Option::Put, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 0.50, 0.30, 0.30, 0.10, 11.893, 1.0e-3},
        {MinBasket, Option::Put, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 0.25, 0.30, 0.30, 0.10, 8.881, 1.0e-3},
        {MinBasket, Option::Put, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 2.00, 0.30, 0.30, 0.10, 19.268, 1.0e-3},

        {MaxBasket, Option::Put, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.90, 7.339, 1.0e-3},
        {MaxBasket, Option::Put, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.70, 5.853, 1.0e-3},
        {MaxBasket, Option::Put, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.50, 4.818, 1.0e-3},
        {MaxBasket, Option::Put, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.30, 3.967, 1.1e-3},
        {MaxBasket, Option::Put, 100.0, 100.0, 100.0, 0.00, 0.00, 0.05, 1.00, 0.30, 0.30, 0.10, 3.223, 1.0e-3},

        //      basketType,   optionType, strike,    s1,    s2,   q1,   q2,    r,    t,   v1,   v2,  rho,  result, tol
        // data from "Option pricing formulas" VB code + spreadsheet
        {MinBasket, Option::Call, 98.0, 100.0, 105.0, 0.00, 0.00, 0.05, 0.50, 0.11, 0.16, 0.63, 4.8177, 1.0e-4},
        {MaxBasket, Option::Call, 98.0, 100.0, 105.0, 0.00, 0.00, 0.05, 0.50, 0.11, 0.16, 0.63, 11.6323, 1.0e-4},
        {MinBasket, Option::Put, 98.0, 100.0, 105.0, 0.00, 0.00, 0.05, 0.50, 0.11, 0.16, 0.63, 2.0376, 1.0e-4},
        {MaxBasket, Option::Put, 98.0, 100.0, 105.0, 0.00, 0.00, 0.05, 0.50, 0.11, 0.16, 0.63, 0.5731, 1.0e-4},
        {MinBasket, Option::Call, 98.0, 100.0, 105.0, 0.06, 0.09, 0.05, 0.50, 0.11, 0.16, 0.63, 2.9340, 1.0e-4},
        {MinBasket, Option::Put, 98.0, 100.0, 105.0, 0.06, 0.09, 0.05, 0.50, 0.11, 0.16, 0.63, 3.5224, 1.0e-4},
        // data from "Option pricing formulas", E.G. Haug, McGraw-Hill 1998 pag 58
        {MaxBasket, Option::Call, 98.0, 100.0, 105.0, 0.06, 0.09, 0.05, 0.50, 0.11, 0.16, 0.63, 8.0701, 1.0e-4},
        {MaxBasket, Option::Put, 98.0, 100.0, 105.0, 0.06, 0.09, 0.05, 0.50, 0.11, 0.16, 0.63, 1.2181, 1.0e-4},

        /* "Option pricing formulas", E.G. Haug, McGraw-Hill 1998 pag 59-60
            Kirk approx. for a european spread option on two futures*/

        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.1, 0.20, 0.20, -0.5, 4.7530, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.1, 0.20, 0.20, 0.0, 3.7970, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.1, 0.20, 0.20, 0.5, 2.5537, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.1, 0.25, 0.20, -0.5, 5.4275, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.1, 0.25, 0.20, 0.0, 4.3712, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.1, 0.25, 0.20, 0.5, 3.0086, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.1, 0.20, 0.25, -0.5, 5.4061, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.1, 0.20, 0.25, 0.0, 4.3451, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.1, 0.20, 0.25, 0.5, 2.9723, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.5, 0.20, 0.20, -0.5, 10.7517, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.5, 0.20, 0.20, 0.0, 8.7020, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.5, 0.20, 0.20, 0.5, 6.0257, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.5, 0.25, 0.20, -0.5, 12.1941, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.5, 0.25, 0.20, 0.0, 9.9340, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.5, 0.25, 0.20, 0.5, 7.0067, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.5, 0.20, 0.25, -0.5, 12.1483, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.5, 0.20, 0.25, 0.0, 9.8780, 1.0e-3},
        {SpreadBasket, Option::Call, 3.0, 122.0, 120.0, 0.0, 0.0, 0.10, 0.5, 0.20, 0.25, 0.5, 6.9284, 1.0e-3}};

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot1(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> spot2(new SimpleQuote(0.0));

    ext::shared_ptr<SimpleQuote> qRate1(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS1 = flatRate(today, qRate1, dc);
    ext::shared_ptr<SimpleQuote> qRate2(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS2 = flatRate(today, qRate2, dc);

    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);

    ext::shared_ptr<SimpleQuote> vol1(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS1 = flatVol(today, vol1, dc);
    ext::shared_ptr<SimpleQuote> vol2(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS2 = flatVol(today, vol2, dc);

    const Real mcRelativeErrorTolerance = 0.01;
    const Real fdRelativeErrorTolerance = 0.01;

    for (auto& value : values)
    {

        ext::shared_ptr<PlainVanillaPayoff> payoff(new PlainVanillaPayoff(value.type, value.strike));

        Date exDate = today + timeToDays(value.t);
        ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));

        spot1->setValue(value.s1);
        spot2->setValue(value.s2);
        qRate1->setValue(value.q1);
        qRate2->setValue(value.q2);
        rRate->setValue(value.r);
        vol1->setValue(value.v1);
        vol2->setValue(value.v2);


        ext::shared_ptr<PricingEngine> analyticEngine;
        ext::shared_ptr<GeneralizedBlackScholesProcess> p1, p2;
        switch (value.basketType)
        {
            case MaxBasket:
            case MinBasket:
                p1 = ext::shared_ptr<GeneralizedBlackScholesProcess>(new BlackScholesMertonProcess(
                    Handle<Quote>(spot1), Handle<YieldTermStructure>(qTS1), Handle<YieldTermStructure>(rTS),
                    Handle<BlackVolTermStructure>(volTS1)));
                p2 = ext::shared_ptr<GeneralizedBlackScholesProcess>(new BlackScholesMertonProcess(
                    Handle<Quote>(spot2), Handle<YieldTermStructure>(qTS2), Handle<YieldTermStructure>(rTS),
                    Handle<BlackVolTermStructure>(volTS2)));
                analyticEngine = ext::shared_ptr<PricingEngine>(new StulzEngine(p1, p2, value.rho));
                break;
            case SpreadBasket:
                p1 = ext::shared_ptr<GeneralizedBlackScholesProcess>(new BlackProcess(
                    Handle<Quote>(spot1), Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS1)));
                p2 = ext::shared_ptr<GeneralizedBlackScholesProcess>(new BlackProcess(
                    Handle<Quote>(spot2), Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS2)));

                analyticEngine = ext::shared_ptr<PricingEngine>(
                    new KirkEngine(ext::dynamic_pointer_cast<BlackProcess>(p1),
                                   ext::dynamic_pointer_cast<BlackProcess>(p2), value.rho));
                break;
            default:
                QL_FAIL("unknown basket type");
        }

        std::vector<ext::shared_ptr<StochasticProcess1D>> procs = {p1, p2};

        Matrix correlationMatrix(2, 2, value.rho);
        for (Integer j = 0; j < 2; j++)
        {
            correlationMatrix[j][j] = 1.0;
        }

        ext::shared_ptr<StochasticProcessArray> process(new StochasticProcessArray(procs, correlationMatrix));

        ext::shared_ptr<PricingEngine> mcEngine = MakeMCEuropeanBasketEngine<PseudoRandom, Statistics>(process)
                                                      .withStepsPerYear(1)
                                                      .withSamples(10000)
                                                      .withSeed(42);

        ext::shared_ptr<PricingEngine> fdEngine(new Fd2dBlackScholesVanillaEngine(p1, p2, value.rho, 50, 50, 15));

        BasketOption basketOption(basketTypeToPayoff(value.basketType, payoff), exercise);

        // analytic engine
        basketOption.setPricingEngine(analyticEngine);
        Real calculated = basketOption.NPV();
        Real expected = value.result;
        Real error = std::fabs(calculated - expected);
        if (error > value.tol)
        {
            REPORT_FAILURE_2("value", value.basketType, payoff, exercise, value.s1, value.s2, value.q1, value.q2,
                             value.r, today, value.v1, value.v2, value.rho, value.result, calculated, error, value.tol);
        }

        // fd engine
        basketOption.setPricingEngine(fdEngine);
        calculated = basketOption.NPV();
        Real relError = relativeError(calculated, expected, expected);
        if (relError > mcRelativeErrorTolerance)
        {
            REPORT_FAILURE_2("FD value", value.basketType, payoff, exercise, value.s1, value.s2, value.q1, value.q2,
                             value.r, today, value.v1, value.v2, value.rho, value.result, calculated, relError,
                             fdRelativeErrorTolerance);
        }

        // mc engine
        basketOption.setPricingEngine(mcEngine);
        calculated = basketOption.NPV();
        relError = relativeError(calculated, expected, value.s1);
        if (relError > mcRelativeErrorTolerance)
        {
            REPORT_FAILURE_2("MC value", value.basketType, payoff, exercise, value.s1, value.s2, value.q1, value.q2,
                             value.r, today, value.v1, value.v2, value.rho, value.result, calculated, relError,
                             mcRelativeErrorTolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testBarraquandThreeValues, *precondition(if_speed(Slow)))
{

    BOOST_TEST_MESSAGE("Testing three-asset basket options "
                       "against Barraquand's values...");

    /*
        Data from:
        "Numerical Valuation of High Dimensional American Securities"
        Barraquand, J. and Martineau, D.
        Journal of Financial and Quantitative Analysis 1995 3(30) 383-405
    */
    BasketOptionThreeData values[] = {
        // time in months is with 30 days to the month..
        // basketType, optionType,       strike,    s1,    s2,   s3,    r,    t,   v1,   v2,  v3,  rho, euro, american,
        // Table 2
        // not using 4 month case to speed up test
        /*
                {MaxBasket, Option::Call,  35.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 0.0, 8.59, 8.59},
                {MaxBasket, Option::Call,  40.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 0.0, 3.84, 3.84},
                {MaxBasket, Option::Call,  45.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 0.0, 0.89, 0.89},
                {MaxBasket, Option::Call,  35.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 0.0, 12.55, 12.55},
                {MaxBasket, Option::Call,  40.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 0.0, 7.87, 7.87},
                {MaxBasket, Option::Call,  45.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 0.0, 4.26, 4.26},
                {MaxBasket, Option::Call,  35.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 0.0, 15.29, 15.29},
                {MaxBasket, Option::Call,  40.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 0.0, 10.72, 10.72},
                {MaxBasket, Option::Call,  45.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 0.0, 6.96, 6.96},
        */
        /*
                {MaxBasket, Option::Call,  35.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 0.5, 7.78, 7.78},
                {MaxBasket, Option::Call,  40.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 0.5, 3.18, 3.18},
                {MaxBasket, Option::Call,  45.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 0.5, 0.82, 0.82},
                {MaxBasket, Option::Call,  35.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 0.5, 10.97, 10.97},
                {MaxBasket, Option::Call,  40.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 0.5, 6.69, 6.69},
                {MaxBasket, Option::Call,  45.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 0.5, 3.70, 3.70},
                {MaxBasket, Option::Call,  35.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 0.5, 13.23, 13.23},
                {MaxBasket, Option::Call,  40.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 0.5, 9.11, 9.11},
                {MaxBasket, Option::Call,  45.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 0.5, 5.98, 5.98},
        */
        /*
                {MaxBasket, Option::Call,  35.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 1.0, 6.53, 6.53},
                {MaxBasket, Option::Call,  40.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 1.0, 2.38, 2.38},
                {MaxBasket, Option::Call,  45.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 1.0, 0.74, 0.74},
                {MaxBasket, Option::Call,  35.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 1.0, 8.51, 8.51},
                {MaxBasket, Option::Call,  40.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 1.0, 4.92, 4.92},
                {MaxBasket, Option::Call,  45.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 1.0, 2.97, 2.97},
                {MaxBasket, Option::Call,  35.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 1.0, 10.04, 10.04},
                {MaxBasket, Option::Call,  40.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 1.0, 6.64, 6.64},
                {MaxBasket, Option::Call,  45.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 1.0, 4.61, 4.61},
        */
        // Table 3

        {MaxBasket, Option::Put, 35.0, 40.0, 40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 0.0, 0.00, 0.00},
        {MaxBasket, Option::Put, 40.0, 40.0, 40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 0.0, 0.13, 0.23},
        {MaxBasket, Option::Put, 45.0, 40.0, 40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 0.0, 2.26, 5.00},
        //{MaxBasket, Option::Put,  35.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 0.0, 0.01, 0.01},
        {MaxBasket, Option::Put, 40.0, 40.0, 40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 0.0, 0.25, 0.44},
        {MaxBasket, Option::Put, 45.0, 40.0, 40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 0.0, 1.55, 5.00},
        //{MaxBasket, Option::Put,  35.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 0.0, 0.03, 0.04},
        //{MaxBasket, Option::Put,  40.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 0.0, 0.31, 0.57},
        {MaxBasket, Option::Put, 45.0, 40.0, 40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 0.0, 1.41, 5.00},

        /*
                {MaxBasket, Option::Put,  35.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 0.5, 0.00, 0.00},
                {MaxBasket, Option::Put,  40.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 0.5, 0.38, 0.48},
                {MaxBasket, Option::Put,  45.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 0.5, 3.00, 5.00},
                {MaxBasket, Option::Put,  35.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 0.5, 0.07, 0.09},
                {MaxBasket, Option::Put,  40.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 0.5, 0.72, 0.93},
                {MaxBasket, Option::Put,  45.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 0.5, 2.65, 5.00},
                {MaxBasket, Option::Put,  35.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 0.5, 0.17, 0.20},
        */
        {MaxBasket, Option::Put, 40.0, 40.0, 40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 0.5, 0.91, 1.19},
        /*
                {MaxBasket, Option::Put,  45.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 0.5, 2.63, 5.00},

                {MaxBasket, Option::Put,  35.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 1.0, 0.01, 0.01},
                {MaxBasket, Option::Put,  40.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 1.0, 0.84, 0.08},
                {MaxBasket, Option::Put,  45.0,  40.0,  40.0, 40.0, 0.05, 1.00, 0.20, 0.30, 0.50, 1.0, 4.18, 5.00},
                {MaxBasket, Option::Put,  35.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 1.0, 0.19, 0.19},
                {MaxBasket, Option::Put,  40.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 1.0, 1.51, 1.56},
                {MaxBasket, Option::Put,  45.0,  40.0,  40.0, 40.0, 0.05, 4.00, 0.20, 0.30, 0.50, 1.0, 4.49, 5.00},
                {MaxBasket, Option::Put,  35.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 1.0, 0.41, 0.42},
                {MaxBasket, Option::Put,  40.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 1.0, 1.87, 1.96},
                {MaxBasket, Option::Put,  45.0,  40.0,  40.0, 40.0, 0.05, 7.00, 0.20, 0.30, 0.50, 1.0, 4.70, 5.20}
        */
    };

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot1(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> spot2(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> spot3(new SimpleQuote(0.0));

    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);

    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);

    ext::shared_ptr<SimpleQuote> vol1(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS1 = flatVol(today, vol1, dc);
    ext::shared_ptr<SimpleQuote> vol2(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS2 = flatVol(today, vol2, dc);
    ext::shared_ptr<SimpleQuote> vol3(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS3 = flatVol(today, vol3, dc);

    for (auto& value : values)
    {

        ext::shared_ptr<PlainVanillaPayoff> payoff(new PlainVanillaPayoff(value.type, value.strike));

        Date exDate = today + Integer(value.t) * 30;
        ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));
        ext::shared_ptr<Exercise> amExercise(new AmericanExercise(today, exDate));

        spot1->setValue(value.s1);
        spot2->setValue(value.s2);
        spot3->setValue(value.s3);
        rRate->setValue(value.r);
        vol1->setValue(value.v1);
        vol2->setValue(value.v2);
        vol3->setValue(value.v3);

        ext::shared_ptr<StochasticProcess1D> stochProcess1(
            new BlackScholesMertonProcess(Handle<Quote>(spot1), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS1)));

        ext::shared_ptr<StochasticProcess1D> stochProcess2(
            new BlackScholesMertonProcess(Handle<Quote>(spot2), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS2)));

        ext::shared_ptr<StochasticProcess1D> stochProcess3(
            new BlackScholesMertonProcess(Handle<Quote>(spot3), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS3)));

        std::vector<ext::shared_ptr<StochasticProcess1D>> procs = {stochProcess1, stochProcess2, stochProcess3};

        Matrix correlation(3, 3, value.rho);
        for (Integer j = 0; j < 3; j++)
        {
            correlation[j][j] = 1.0;
        }

        ext::shared_ptr<StochasticProcessArray> process(new StochasticProcessArray(procs, correlation));

        // use a 3D sobol sequence...
        // Think long and hard before moving to more than 1 timestep....
        ext::shared_ptr<PricingEngine> mcQuasiEngine =
            MakeMCEuropeanBasketEngine<LowDiscrepancy>(process).withStepsPerYear(1).withSamples(8091).withSeed(42);

        BasketOption euroBasketOption(basketTypeToPayoff(value.basketType, payoff), exercise);
        euroBasketOption.setPricingEngine(mcQuasiEngine);

        Real expected = value.euroValue;
        Real calculated = euroBasketOption.NPV();
        Real relError = relativeError(calculated, expected, value.s1);
        Real mcRelativeErrorTolerance = 0.01;
        if (relError > mcRelativeErrorTolerance)
        {
            REPORT_FAILURE_3("MC Quasi value", value.basketType, payoff, exercise, value.s1, value.s2, value.s3,
                             value.r, today, value.v1, value.v2, value.v3, value.rho, value.euroValue, calculated,
                             relError, mcRelativeErrorTolerance);
        }


        Size requiredSamples = 1000;
        Size timeSteps = 500;
        BigNatural seed = 1;
        ext::shared_ptr<PricingEngine> mcLSMCEngine = MakeMCAmericanBasketEngine<>(process)
                                                          .withSteps(timeSteps)
                                                          .withAntitheticVariate()
                                                          .withSamples(requiredSamples)
                                                          .withCalibrationSamples(requiredSamples / 4)
                                                          .withSeed(seed);

        BasketOption amBasketOption(basketTypeToPayoff(value.basketType, payoff), amExercise);
        amBasketOption.setPricingEngine(mcLSMCEngine);

        expected = value.amValue;
        calculated = amBasketOption.NPV();
        relError = relativeError(calculated, expected, value.s1);
        Real mcAmericanRelativeErrorTolerance = 0.01;
        if (relError > mcAmericanRelativeErrorTolerance)
        {
            REPORT_FAILURE_3("MC LSMC Value", value.basketType, payoff, exercise, value.s1, value.s2, value.s3, value.r,
                             today, value.v1, value.v2, value.v3, value.rho, value.amValue, calculated, relError,
                             mcRelativeErrorTolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testTavellaValues)
{

    BOOST_TEST_MESSAGE("Testing three-asset American basket options "
                       "against Tavella's values...");

    /*
        Data from:
        "Quantitative Methods in Derivatives Pricing"
        Tavella, D. A.   -   Wiley (2002)
    */
    BasketOptionThreeData values[] = {
        // time in months is with 30 days to the month..
        // basketType, optionType,       strike,    s1,    s2,   s3,    r,    t,   v1,   v2,  v3,  rho, euroValue,
        // american Value,
        {MaxBasket, Option::Call, 100, 100, 100, 100, 0.05, 3.00, 0.20, 0.20, 0.20, 0.0, -999, 18.082}};

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot1(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> spot2(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> spot3(new SimpleQuote(0.0));

    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.1));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);

    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.05));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);

    ext::shared_ptr<SimpleQuote> vol1(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS1 = flatVol(today, vol1, dc);
    ext::shared_ptr<SimpleQuote> vol2(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS2 = flatVol(today, vol2, dc);
    ext::shared_ptr<SimpleQuote> vol3(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS3 = flatVol(today, vol3, dc);

    Real mcRelativeErrorTolerance = 0.01;
    Size requiredSamples = 10000;
    Size timeSteps = 20;
    BigNatural seed = 0;


    ext::shared_ptr<PlainVanillaPayoff> payoff(new PlainVanillaPayoff(values[0].type, values[0].strike));

    Date exDate = today + timeToDays(values[0].t);
    ext::shared_ptr<Exercise> exercise(new AmericanExercise(today, exDate));

    spot1->setValue(values[0].s1);
    spot2->setValue(values[0].s2);
    spot3->setValue(values[0].s3);
    vol1->setValue(values[0].v1);
    vol2->setValue(values[0].v2);
    vol3->setValue(values[0].v3);

    ext::shared_ptr<StochasticProcess1D> stochProcess1(
        new BlackScholesMertonProcess(Handle<Quote>(spot1), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS1)));

    ext::shared_ptr<StochasticProcess1D> stochProcess2(
        new BlackScholesMertonProcess(Handle<Quote>(spot2), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS2)));

    ext::shared_ptr<StochasticProcess1D> stochProcess3(
        new BlackScholesMertonProcess(Handle<Quote>(spot3), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS3)));

    std::vector<ext::shared_ptr<StochasticProcess1D>> procs = {stochProcess1, stochProcess2, stochProcess3};

    Matrix correlation(3, 3, 0.0);
    for (Integer j = 0; j < 3; j++)
    {
        correlation[j][j] = 1.0;
    }
    correlation[1][0] = -0.25;
    correlation[0][1] = -0.25;
    correlation[2][0] = 0.25;
    correlation[0][2] = 0.25;
    correlation[2][1] = 0.3;
    correlation[1][2] = 0.3;

    ext::shared_ptr<StochasticProcessArray> process(new StochasticProcessArray(procs, correlation));
    ext::shared_ptr<PricingEngine> mcLSMCEngine = MakeMCAmericanBasketEngine<>(process)
                                                      .withSteps(timeSteps)
                                                      .withAntitheticVariate()
                                                      .withSamples(requiredSamples)
                                                      .withCalibrationSamples(requiredSamples / 4)
                                                      .withSeed(seed);

    BasketOption basketOption(basketTypeToPayoff(values[0].basketType, payoff), exercise);
    basketOption.setPricingEngine(mcLSMCEngine);

    Real calculated = basketOption.NPV();
    Real expected = values[0].amValue;
    Real errorEstimate = basketOption.errorEstimate();
    Real relError = relativeError(calculated, expected, values[0].s1);
    if (relError > mcRelativeErrorTolerance)
    {
        REPORT_FAILURE_3("MC LSMC Tavella value", values[0].basketType, payoff, exercise, values[0].s1, values[0].s2,
                         values[0].s3, values[0].r, today, values[0].v1, values[0].v2, values[0].v3, values[0].rho,
                         values[0].amValue, calculated, errorEstimate, mcRelativeErrorTolerance);
    }
}

BOOST_AUTO_TEST_SUITE(BasketOptionAmericanTest, *precondition(if_speed(Fast)))

struct sliceOne
{
    static const int from{0}, to{5};
};
struct sliceTwo
{
    static const int from{5}, to{11};
};
struct sliceThree
{
    static const int from{11}, to{17};
};
struct sliceFour
{
    static const int from{17}, to{23};
};
struct sliceFive
{
    static const int from{23}, to{29};
};

using slices = boost::mpl::vector<sliceOne, sliceTwo, sliceThree, sliceFour, sliceFive>;

BOOST_AUTO_TEST_CASE_TEMPLATE(testOneDAmericanValues, T, slices)
{
    const int from = T::from;
    const int to = T::to;

    BOOST_TEST_MESSAGE("Testing basket American options against 1-D case "
                       "from "
                       << from << " to " << to - 1 << "...");

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot1(new SimpleQuote(0.0));

    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);

    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.05));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);

    ext::shared_ptr<SimpleQuote> vol1(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS1 = flatVol(today, vol1, dc);

    Size requiredSamples = 10000;
    Size timeSteps = 52;
    BigNatural seed = 0;

    ext::shared_ptr<StochasticProcess1D> stochProcess1(
        new BlackScholesMertonProcess(Handle<Quote>(spot1), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS1)));

    std::vector<ext::shared_ptr<StochasticProcess1D>> procs = {stochProcess1};

    Matrix correlation(1, 1, 1.0);

    ext::shared_ptr<StochasticProcessArray> process(new StochasticProcessArray(procs, correlation));

    ext::shared_ptr<PricingEngine> mcLSMCEngine = MakeMCAmericanBasketEngine<>(process)
                                                      .withSteps(timeSteps)
                                                      .withAntitheticVariate()
                                                      .withSamples(requiredSamples)
                                                      .withCalibrationSamples(requiredSamples / 4)
                                                      .withSeed(seed);

    for (Size i = from; i < to; i++)
    {
        ext::shared_ptr<PlainVanillaPayoff> payoff(
            new PlainVanillaPayoff(oneDataValues[i].type, oneDataValues[i].strike));

        Date exDate = today + timeToDays(oneDataValues[i].t);
        ext::shared_ptr<Exercise> exercise(new AmericanExercise(today, exDate));

        spot1->setValue(oneDataValues[i].s);
        vol1->setValue(oneDataValues[i].v);
        rRate->setValue(oneDataValues[i].r);
        qRate->setValue(oneDataValues[i].q);

        BasketOption basketOption( // process,
            basketTypeToPayoff(MaxBasket, payoff), exercise);
        basketOption.setPricingEngine(mcLSMCEngine);

        Real calculated = basketOption.NPV();
        Real expected = oneDataValues[i].result;
        // Real errorEstimate = basketOption.errorEstimate();
        Real relError = relativeError(calculated, expected, oneDataValues[i].s);
        // Real error = std::fabs(calculated-expected);

        if (relError > oneDataValues[i].tol)
        {
            BOOST_FAIL("expected value: " << oneDataValues[i].result << "\n"
                                          << "calculated:     " << calculated);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

/* This unit test is a regression test to check for a crash in
   monte carlo if the required sample is odd.  The crash occurred
   because the samples array size was off by one when antithetic
   paths were added.
*/

BOOST_AUTO_TEST_CASE(testOddSamples)
{

    BOOST_TEST_MESSAGE("Testing antithetic engine using odd sample number...");

    Size requiredSamples = 10001; // The important line
    Size timeSteps = 53;
    BasketOptionOneData values[] = {//        type, strike,   spot,    q,    r,    t,  vol,   value, tol
                                    {Option::Put, 100.00, 80.00, 0.0, 0.06, 0.5, 0.4, 21.6059, 1e-2}};

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot1(new SimpleQuote(0.0));

    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);

    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.05));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);

    ext::shared_ptr<SimpleQuote> vol1(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS1 = flatVol(today, vol1, dc);


    BigNatural seed = 0;

    ext::shared_ptr<StochasticProcess1D> stochProcess1(
        new BlackScholesMertonProcess(Handle<Quote>(spot1), Handle<YieldTermStructure>(qTS),
                                      Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS1)));

    std::vector<ext::shared_ptr<StochasticProcess1D>> procs = {stochProcess1};

    Matrix correlation(1, 1, 1.0);

    ext::shared_ptr<StochasticProcessArray> process(new StochasticProcessArray(procs, correlation));

    ext::shared_ptr<PricingEngine> mcLSMCEngine = MakeMCAmericanBasketEngine<>(process)
                                                      .withSteps(timeSteps)
                                                      .withAntitheticVariate()
                                                      .withSamples(requiredSamples)
                                                      .withCalibrationSamples(requiredSamples / 4)
                                                      .withSeed(seed);

    for (auto& value : values)
    {
        ext::shared_ptr<PlainVanillaPayoff> payoff(new PlainVanillaPayoff(value.type, value.strike));

        Date exDate = today + timeToDays(value.t);
        ext::shared_ptr<Exercise> exercise(new AmericanExercise(today, exDate));

        spot1->setValue(value.s);
        vol1->setValue(value.v);
        rRate->setValue(value.r);
        qRate->setValue(value.q);

        BasketOption basketOption( // process,
            basketTypeToPayoff(MaxBasket, payoff), exercise);
        basketOption.setPricingEngine(mcLSMCEngine);

        Real calculated = basketOption.NPV();
        Real expected = value.result;
        // Real errorEstimate = basketOption.errorEstimate();
        Real relError = relativeError(calculated, expected, value.s);
        // Real error = std::fabs(calculated-expected);

        if (relError > value.tol)
        {
            BOOST_FAIL("expected value: " << value.result << "\n"
                                          << "calculated:     " << calculated);
        }
    }
}

BOOST_AUTO_TEST_CASE(testLocalVolatilitySpreadOption)
{

    BOOST_TEST_MESSAGE("Testing 2D local-volatility spread-option pricing...");

    const DayCounter dc = Actual360();
    const Date today = Date(21, September, 2017);
    const Date maturity = today + Period(3, Months);

    const Handle<YieldTermStructure> riskFreeRate(flatRate(today, 0.07, dc));
    const Handle<YieldTermStructure> dividendYield(flatRate(today, 0.03, dc));

    const Handle<Quote> s1(ext::make_shared<SimpleQuote>(100));
    const Handle<Quote> s2(ext::make_shared<SimpleQuote>(110));

    const ext::shared_ptr<HestonModel> hm1(ext::make_shared<HestonModel>(
        ext::make_shared<HestonProcess>(riskFreeRate, dividendYield, s1, 0.09, 1.0, 0.06, 0.6, -0.75)));

    const ext::shared_ptr<HestonModel> hm2(ext::make_shared<HestonModel>(
        ext::make_shared<HestonProcess>(riskFreeRate, dividendYield, s2, 0.1, 2.0, 0.07, 0.8, 0.85)));

    const Handle<BlackVolTermStructure> vol1(ext::make_shared<HestonBlackVolSurface>(Handle<HestonModel>(hm1)));

    const Handle<BlackVolTermStructure> vol2(ext::make_shared<HestonBlackVolSurface>(Handle<HestonModel>(hm2)));

    BasketOption basketOption(
        basketTypeToPayoff(SpreadBasket, ext::make_shared<PlainVanillaPayoff>(Option::Call, s2->value() - s1->value())),
        ext::make_shared<EuropeanExercise>(maturity));

    const Real rho = -0.6;

    const ext::shared_ptr<GeneralizedBlackScholesProcess> bs2(
        ext::make_shared<GeneralizedBlackScholesProcess>(s2, dividendYield, riskFreeRate, vol2));

    const ext::shared_ptr<GeneralizedBlackScholesProcess> bs1(
        ext::make_shared<GeneralizedBlackScholesProcess>(s1, dividendYield, riskFreeRate, vol1));

    basketOption.setPricingEngine(ext::make_shared<Fd2dBlackScholesVanillaEngine>(
        bs1, bs2, rho, 11, 11, 6, 0, FdmSchemeDesc::Hundsdorfer(), true, 0.25));

    const Real tolerance = 0.01;
    const Real expected = 2.561;
    const Real calculated = basketOption.NPV();

    if (std::fabs(expected - calculated) > tolerance)
    {
        BOOST_ERROR("Failed to reproduce expected local volatility price" << "\n    calculated: " << calculated
                                                                          << "\n    expected:   " << expected
                                                                          << "\n    tolerance:  " << tolerance);
    }
}

BOOST_AUTO_TEST_CASE(test2DPDEGreeks)
{

    BOOST_TEST_MESSAGE("Testing Greeks of two-dimensional PDE engine...");

    const Real s1 = 100;
    const Real s2 = 100;
    const Real r = 0.013;
    const Volatility v = 0.2;
    const Real rho = 0.5;
    const Real strike = s1 - s2;
    const Size maturityInDays = 1095;

    const DayCounter dc = Actual365Fixed();
    const Date today = Date::todaysDate();
    const Date maturity = today + maturityInDays;

    const ext::shared_ptr<SimpleQuote> spot1(ext::make_shared<SimpleQuote>(s1));
    const ext::shared_ptr<SimpleQuote> spot2(ext::make_shared<SimpleQuote>(s2));

    const Handle<YieldTermStructure> rTS(flatRate(today, r, dc));
    const Handle<BlackVolTermStructure> vTS(flatVol(today, v, dc));

    const ext::shared_ptr<BlackProcess> p1(ext::make_shared<BlackProcess>(Handle<Quote>(spot1), rTS, vTS));

    const ext::shared_ptr<BlackProcess> p2(ext::make_shared<BlackProcess>(Handle<Quote>(spot2), rTS, vTS));

    BasketOption option(
        ext::make_shared<SpreadBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike)),
        ext::make_shared<EuropeanExercise>(maturity));

    option.setPricingEngine(ext::make_shared<Fd2dBlackScholesVanillaEngine>(p1, p2, rho));

    const Real calculatedDelta = option.delta();
    const Real calculatedGamma = option.gamma();

    option.setPricingEngine(ext::make_shared<KirkEngine>(p1, p2, rho));

    const Real eps = 1.0;
    const Real npv = option.NPV();

    spot1->setValue(s1 + eps);
    spot2->setValue(s2 + eps);
    const Real npvUp = option.NPV();

    spot1->setValue(s1 - eps);
    spot2->setValue(s2 - eps);
    const Real npvDown = option.NPV();

    const Real expectedDelta = (npvUp - npvDown) / (2 * eps);
    const Real expectedGamma = (npvUp + npvDown - 2 * npv) / (eps * eps);

    const Real tol = 0.0005;
    if (std::fabs(expectedDelta - calculatedDelta) > tol)
    {
        BOOST_FAIL("failed to reproduce delta with 2dim PDE"
                   << std::fixed << std::setprecision(8) << "\n    calculated: " << calculatedDelta
                   << "\n    expected:   " << expectedDelta << "\n    tolerance:  " << tol);
    }

    if (std::fabs(expectedGamma - calculatedGamma) > tol)
    {
        BOOST_FAIL("failed to reproduce delta with 2dim PDE"
                   << std::fixed << std::setprecision(8) << "\n    calculated: " << calculatedGamma
                   << "\n    expected:   " << expectedGamma << "\n    tolerance:  " << tol);
    }
}


BOOST_AUTO_TEST_CASE(testBjerksundStenslandSpreadEngine)
{
    BOOST_TEST_MESSAGE("Testing Bjerksund-Stensland spread engine...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(1, March, 2024);
    const Date maturity = today + Period(12, Months);

    const ext::shared_ptr<EuropeanExercise> exercise = ext::make_shared<EuropeanExercise>(maturity);

    const Real rho = 0.75;
    const Real f1 = 100, f2 = 110;
    const Handle<YieldTermStructure> r = Handle<YieldTermStructure>(flatRate(today, 0.05, dc));
    const ext::shared_ptr<BlackProcess> p1 = ext::make_shared<BlackProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(f1)), r, Handle<BlackVolTermStructure>(flatVol(today, 0.25, dc)));
    const ext::shared_ptr<BlackProcess> p2 = ext::make_shared<BlackProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(f2)), r, Handle<BlackVolTermStructure>(flatVol(today, 0.35, dc)));

    const ext::shared_ptr<PricingEngine> engine = ext::make_shared<BjerksundStenslandSpreadEngine>(p1, p2, rho);

    const Real strike = 5;
    BasketOption callOption(
        ext::make_shared<SpreadBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike)), exercise);

    callOption.setPricingEngine(engine);
    const Real callNPV = callOption.NPV();

    // reference value was calculated with python packages PyFENG 0.2.6
    const Real expectedPutNPV = 17.850835947276213;

    BasketOption putOption(
        ext::make_shared<SpreadBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(Option::Put, strike)), exercise);

    putOption.setPricingEngine(engine);
    const Real putNPV = putOption.NPV();

    constexpr double tol = QL_EPSILON * 100;
    Real diff = std::abs(putNPV - expectedPutNPV);

    if (diff > tol)
    {
        BOOST_FAIL("failed to reproduce reference put price "
                   "using the Bjerksund-Stensland spread engine."
                   << std::fixed << std::setprecision(8) << "\n    calculated: " << putOption.NPV()
                   << "\n    expected  : " << expectedPutNPV << "\n    diff      : " << diff
                   << "\n    tolerance : " << tol);
    }

    const DiscountFactor df = r->discount(maturity);
    const Real fwd = (callNPV - putNPV) / df;
    diff = std::abs(fwd - (f1 - f2 - strike));

    if (diff > tol)
    {
        BOOST_FAIL("failed to reproduce call-put parity "
                   "using the Bjerksund-Stensland spread engine."
                   << std::fixed << std::setprecision(8) << "\n    calculated fwd: " << fwd << "\n    expected fwd  : "
                   << f1 - f2 - strike << "\n    diff          : " << diff << "\n    tolerance     : " << tol);
    }
}

BOOST_AUTO_TEST_CASE(testOperatorSplittingSpreadEngine)
{
    BOOST_TEST_MESSAGE("Testing Strang Operator Splitting spread engine...");

    // Example taken from
    // Chi-Fai Lo, Pricing Spread Options by the Operator Splitting Method,
    // https://papers.ssrn.com/sol3/papers.cfm?abstract_id=2429696

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(1, March, 2025);
    const Date maturity = yearFractionToDate(dc, today, 1.0);

    const Handle<YieldTermStructure> r = Handle<YieldTermStructure>(flatRate(today, 0.05, dc));

    const DiscountFactor df = r->discount(maturity);
    const DiscountFactor dq1 = flatRate(today, 0.03, dc)->discount(maturity);
    const DiscountFactor dq2 = flatRate(today, 0.02, dc)->discount(maturity);
    const Real f1 = 110 * dq1 / df, f2 = 90 * dq2 / df;

    const ext::shared_ptr<BlackProcess> p1 = ext::make_shared<BlackProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(f1)), r, Handle<BlackVolTermStructure>(flatVol(today, 0.3, dc)));
    const ext::shared_ptr<BlackProcess> p2 = ext::make_shared<BlackProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(f2)), r, Handle<BlackVolTermStructure>(flatVol(today, 0.2, dc)));

    BasketOption option(ext::make_shared<SpreadBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(Option::Call, 20.0)),
                        ext::make_shared<EuropeanExercise>(maturity));

    const Real testData[][3] = {{-0.9, 18.9323, 18.9361}, {-0.7, 18.0092, 18.012},  {-0.5, 17.0325, 17.0344},
                                {-0.4, 16.5211, 16.5227}, {-0.3, 15.9925, 15.9937}, {-0.2, 15.4449, 15.4458},
                                {-0.1, 14.8762, 14.8768}, {0.0, 14.284, 14.2843},   {0.1, 13.6651, 13.6654},
                                {0.2, 13.016, 13.0161},   {0.3, 12.3319, 12.3319},  {0.4, 11.6067, 11.6067},
                                {0.5, 10.8323, 10.8323},  {0.7, 9.0863, 9.0862},    {0.9, 6.9148, 6.9134}};
    for (const auto& i : testData)
    {
        const Real rho = i[0];
        Real expected = i[1];

        option.setPricingEngine(
            ext::make_shared<OperatorSplittingSpreadEngine>(p1, p2, rho, OperatorSplittingSpreadEngine::First));

        Real diff = std::abs(option.NPV() - expected);
        Real tol = 0.0001;

        if (diff > tol)
        {
            BOOST_FAIL("failed to reproduce reference values "
                       "using the first order operator splitting spread engine."
                       << std::fixed << std::setprecision(5) << "\n    calculated: " << option.NPV()
                       << "\n    expected  : " << expected << "\n    diff          : " << diff
                       << "\n    tolerance     : " << tol);
        }

        option.setPricingEngine(
            ext::make_shared<OperatorSplittingSpreadEngine>(p1, p2, rho, OperatorSplittingSpreadEngine::Second));

        expected = i[2];
        diff = std::abs(option.NPV() - expected);
        tol = 0.0005;

        if (diff > tol)
        {
            BOOST_FAIL("failed to reproduce reference values "
                       "using the second order operator splitting spread engine."
                       << std::fixed << std::setprecision(5) << "\n    calculated: " << option.NPV()
                       << "\n    expected  : " << expected << "\n    diff          : " << diff
                       << "\n    tolerance     : " << tol);
        }
    }
}


BOOST_AUTO_TEST_CASE(testStrangSplittingSpreadEngineVsMathematica)
{
    BOOST_TEST_MESSAGE("Testing Strang Operator Splitting spread engine "
                       "vs Mathematica results...");

    // Example taken from
    // Chi-Fai Lo, Pricing Spread Options by the Operator Splitting Method,
    // https://papers.ssrn.com/sol3/papers.cfm?abstract_id=2429696
    // Reference results have been calculated with a Mathematica script.

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(27, May, 2024);

    const auto rTS = Handle<YieldTermStructure>(flatRate(today, 0.05, dc));
    const auto volTS2 = Handle<BlackVolTermStructure>(flatVol(today, 0.2, dc));

    struct TestData
    {
        Real T, K, vol1, rho, kirkNPV, strang1, strang2;
    };

    const TestData testCases[] = {{5.0, 20, 0.1, 0.6, 15.39520956886349, 15.39641179190707, 15.41992212706643},
                                  {10., 20, 0.1, 0.6, 22.91537136258191, 22.89480115264337, 22.95919510928365},
                                  {20., 20, 0.1, 0.6, 33.69859018569740, 33.59697949481467, 33.73582501903848},
                                  {1.0, 20, 0.3, 0.6, 10.9751711157804, 10.97662152028116, 10.97661321814579},
                                  {2.0, 20, 0.3, 0.6, 15.68896063758723, 15.69277461480688, 15.69275497617036},
                                  {3.0, 20, 0.3, 0.6, 19.33110275816226, 19.33760645637910, 19.33758123861756},
                                  {4.0, 20, 0.3, 0.6, 22.40185479100672, 22.41113452093983, 22.41111679131122},
                                  {5.0, 20, 0.3, 0.6, 25.09737848235137, 25.10937922536118, 25.10938819057636},
                                  {1.0, 10, 0.3, 0.6, 16.10447007803242, 16.10494344785443, 16.10494658134660},
                                  {1.0, 40, 0.3, 0.6, 4.657519189575983, 4.657079657030094, 4.656973008981588},
                                  {1.0, 60, 0.3, 0.6, 1.837359067901817, 1.831230481909945, 1.831241843743509},
                                  {1.0, 20, 0.5, 0.6, 18.79838447214884, 18.79674735337080, 18.79654551825391},
                                  {1.0, 20, 0.3, -0.9, 20.17112122874686, 20.14780367419582, 20.15151348149147},
                                  {1.0, 20, 0.3, 0.0, 15.38036208157481, 15.37697052349819, 15.37728179978961},
                                  {2.0, 20, 0.3, -0.5, 25.80847626931109, 25.77323435009942, 25.77810550213640}};

    const Real s1 = 110.0, s2 = 90.0;
    constexpr double tol = 100 * QL_EPSILON;

    for (const auto& testCase : testCases)
    {
        const Real rho = testCase.rho;
        ;
        const Real strike = testCase.K;
        const Date maturityDate = yearFractionToDate(dc, today, testCase.T);
        const auto volTS1 = Handle<BlackVolTermStructure>(flatVol(today, testCase.vol1, dc));

        BasketOption option(
            ext::make_shared<SpreadBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(Option::Call, strike)),
            ext::make_shared<EuropeanExercise>(maturityDate));

        const DiscountFactor dr = rTS->discount(maturityDate);

        const Real F1 = s1 / dr;
        const Real F2 = s2 / dr;

        const ext::shared_ptr<BlackProcess> p1 =
            ext::make_shared<BlackProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(F1)), rTS, volTS1);

        const ext::shared_ptr<BlackProcess> p2 =
            ext::make_shared<BlackProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(F2)), rTS, volTS2);

        option.setPricingEngine(ext::make_shared<KirkEngine>(p1, p2, rho));

        const Real kirkCalculated = option.NPV();
        Real diff = std::abs(testCase.kirkNPV - kirkCalculated);
        if (diff > tol * testCase.kirkNPV)
        {
            BOOST_FAIL("failed to reproduce Kirk reference values "
                       << std::fixed << std::setprecision(16) << "\n    calculated: " << kirkCalculated
                       << "\n    expected  : " << testCase.kirkNPV << "\n    diff      : " << diff
                       << "\n    tolerance : " << tol);
        }

        option.setPricingEngine(
            ext::make_shared<OperatorSplittingSpreadEngine>(p1, p2, rho, OperatorSplittingSpreadEngine::First));

        const Real strang1Calculated = option.NPV();
        diff = std::abs(testCase.strang1 - strang1Calculated);
        if (diff > tol * testCase.strang1)
        {
            BOOST_FAIL("failed to reproduce Operator Splitting reference values "
                       << std::fixed << std::setprecision(16) << "\n    calculated: " << strang1Calculated
                       << "\n    expected  : " << testCase.strang1 << "\n    diff      : " << diff
                       << "\n    tolerance : " << tol);
        }

        option.setPricingEngine(
            ext::make_shared<OperatorSplittingSpreadEngine>(p1, p2, rho, OperatorSplittingSpreadEngine::Second));

        const Real strang2Calculated = option.NPV();
        diff = std::abs(testCase.strang2 - strang2Calculated);
        if (diff > tol * testCase.strang2)
        {
            BOOST_FAIL("failed to reproduce Operator Splitting reference values "
                       << std::fixed << std::setprecision(16) << "\n    calculated: " << strang2Calculated
                       << "\n    expected  : " << testCase.strang2 << "\n    diff      : " << diff
                       << "\n    tolerance : " << tol);
        }
    }
}


BOOST_AUTO_TEST_CASE(testPDEvsApproximations)
{
    BOOST_TEST_MESSAGE("Testing two-dimensional PDE engine "
                       "vs analytical approximations...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(5, February, 2024);
    const Date maturity = today + Period(6, Months);

    const ext::shared_ptr<SimpleQuote> s1 = ext::make_shared<SimpleQuote>(100);
    const ext::shared_ptr<SimpleQuote> s2 = ext::make_shared<SimpleQuote>(100);

    const ext::shared_ptr<SimpleQuote> r = ext::make_shared<SimpleQuote>(0.05);

    const ext::shared_ptr<SimpleQuote> v1 = ext::make_shared<SimpleQuote>(0.25);
    const ext::shared_ptr<SimpleQuote> v2 = ext::make_shared<SimpleQuote>(0.4);

    const ext::shared_ptr<BlackProcess> p1 =
        ext::make_shared<BlackProcess>(Handle<Quote>(s1), Handle<YieldTermStructure>(flatRate(today, r, dc)),
                                       Handle<BlackVolTermStructure>(flatVol(today, v1, dc)));
    const ext::shared_ptr<BlackProcess> p2 =
        ext::make_shared<BlackProcess>(Handle<Quote>(s2), Handle<YieldTermStructure>(flatRate(today, r, dc)),
                                       Handle<BlackVolTermStructure>(flatVol(today, v2, dc)));

    const Real strike = 5;

    IncrementalStatistics statKirk, statBS2014, statOs1, statOs2;

    for (Option::Type type : {Option::Call, Option::Put})
    {
        BasketOption option(ext::make_shared<SpreadBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(type, strike)),
                            ext::make_shared<EuropeanExercise>(maturity));

        for (Real rho : {-0.75, 0.0, 0.9})
        {
            const ext::shared_ptr<PricingEngine> kirkEngine = ext::make_shared<KirkEngine>(p1, p2, rho);

            const ext::shared_ptr<PricingEngine> bs2014Engine =
                ext::make_shared<BjerksundStenslandSpreadEngine>(p1, p2, rho);

            const ext::shared_ptr<PricingEngine> osEngine1 =
                ext::make_shared<OperatorSplittingSpreadEngine>(p1, p2, rho, OperatorSplittingSpreadEngine::First);

            const ext::shared_ptr<PricingEngine> osEngine2 =
                ext::make_shared<OperatorSplittingSpreadEngine>(p1, p2, rho, OperatorSplittingSpreadEngine::Second);

            const ext::shared_ptr<PricingEngine> fdEngine =
                ext::make_shared<Fd2dBlackScholesVanillaEngine>(p1, p2, rho, 50, 50, 15);

            for (Real rate : {0.0, 0.05, 0.2})
            {
                r->setValue(rate);
                for (Real spot : {75, 90, 100, 105, 175})
                {
                    s2->setValue(spot);

                    option.setPricingEngine(fdEngine);
                    const Real fdNPV = option.NPV();

                    option.setPricingEngine(kirkEngine);
                    statKirk.add(option.NPV() - fdNPV);

                    option.setPricingEngine(bs2014Engine);
                    statBS2014.add(option.NPV() - fdNPV);

                    option.setPricingEngine(osEngine1);
                    statOs1.add(option.NPV() - fdNPV);

                    option.setPricingEngine(osEngine2);
                    statOs2.add(option.NPV() - fdNPV);
                }
            }
        }
    }


    if (statKirk.standardDeviation() > 0.03)
    {
        BOOST_FAIL("failed to reproduce PDE spread option prices with Kirk engine."
                   << std::fixed << std::setprecision(5) << "\n    stdev     : " << statKirk.standardDeviation()
                   << "\n    tolerance : " << 0.03);
    }
    if (statBS2014.standardDeviation() > 0.02)
    {
        BOOST_FAIL("failed to reproduce PDE spread option prices"
                   " with Bjerksund-Stensland engine."
                   << std::fixed << std::setprecision(5) << "\n    stdev     : " << statBS2014.standardDeviation()
                   << "\n    tolerance : " << 0.02);
    }
    if (statOs1.standardDeviation() > 0.02)
    {
        BOOST_FAIL("failed to reproduce PDE spread option prices"
                   " with Operator-Splitting engine (first order)."
                   << std::fixed << std::setprecision(5) << "\n    stdev     : " << statOs1.standardDeviation()
                   << "\n    tolerance : " << 0.02);
    }

    if (statOs2.standardDeviation() > 0.02)
    {
        BOOST_FAIL("failed to reproduce PDE spread option prices"
                   " with Operator-Splitting engine (second order)."
                   << std::fixed << std::setprecision(5) << "\n    stdev     : " << statOs2.standardDeviation()
                   << "\n    tolerance : " << 0.02);
    }
}

BOOST_AUTO_TEST_CASE(testNdimPDEvs2dimPDE)
{
    BOOST_TEST_MESSAGE("Testing n-dimensional PDE engine vs two dimensional engine...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(25, February, 2024);
    const Date maturity = today + Period(6, Months);

    const ext::shared_ptr<SimpleQuote> s1 = ext::make_shared<SimpleQuote>(110);
    const ext::shared_ptr<SimpleQuote> s2 = ext::make_shared<SimpleQuote>(100);

    const Handle<YieldTermStructure> rTS = Handle<YieldTermStructure>(flatRate(today, 0.1, dc));

    const ext::shared_ptr<SimpleQuote> v1 = ext::make_shared<SimpleQuote>(0.5);
    const ext::shared_ptr<SimpleQuote> v2 = ext::make_shared<SimpleQuote>(0.3);

    const ext::shared_ptr<BlackProcess> p1 =
        ext::make_shared<BlackProcess>(Handle<Quote>(s1), rTS, Handle<BlackVolTermStructure>(flatVol(today, v1, dc)));

    const Handle<YieldTermStructure> qTS = Handle<YieldTermStructure>(flatRate(today, 0.075, dc));

    const ext::shared_ptr<GeneralizedBlackScholesProcess> p2 = ext::make_shared<GeneralizedBlackScholesProcess>(
        Handle<Quote>(s2), qTS, rTS, Handle<BlackVolTermStructure>(flatVol(today, v2, dc)));

    const Real rho = 0.75;

    const ext::shared_ptr<PricingEngine> twoDimEngine =
        ext::make_shared<Fd2dBlackScholesVanillaEngine>(p1, p2, rho, 25, 25, 100);

    const ext::shared_ptr<PricingEngine> nDimEngine = ext::make_shared<FdndimBlackScholesVanillaEngine>(
        std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>>({p1, p2}), Matrix({{1, rho}, {rho, 1}}),
        std::vector<Size>({25, 25}), 100);

    const Real tol = 0.2;
    for (const auto& exercise : std::vector<ext::shared_ptr<Exercise>>(
             {ext::make_shared<EuropeanExercise>(maturity), ext::make_shared<AmericanExercise>(today, maturity)}))
    {

        for (Option::Type type : {Option::Call, Option::Put})
        {
            BasketOption option(ext::make_shared<SpreadBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(type, 5)),
                                exercise);

            option.setPricingEngine(twoDimEngine);
            const Real sb2dNPV = option.NPV();

            option.setPricingEngine(nDimEngine);
            const Real sbndNPV = option.NPV();

            if (std::abs(sb2dNPV - sbndNPV) > tol)
            {
                BOOST_FAIL("failed to reproduce spread option prices"
                           " with multidimensional PDE engine."
                           << std::fixed << std::setprecision(5) << "\n    calculated: " << sbndNPV
                           << "\n    expected:   " << sb2dNPV << "\n    diff:       " << std::abs(sb2dNPV - sbndNPV)
                           << "\n    tolerance : " << tol);
            }

            BasketOption avgOption(ext::make_shared<AverageBasketPayoff>(
                                       ext::make_shared<PlainVanillaPayoff>(type, 200), Array({1.5, 0.5})),
                                   exercise);
            avgOption.setPricingEngine(twoDimEngine);
            const Real avg2dNPV = avgOption.NPV();

            avgOption.setPricingEngine(nDimEngine);
            const Real avgndNPV = avgOption.NPV();

            if (std::abs(avg2dNPV - avgndNPV) > tol)
            {
                BOOST_FAIL("failed to reproduce average option prices"
                           " with multidimensional PDE engine."
                           << std::fixed << std::setprecision(5) << "\n    calculated: " << avgndNPV
                           << "\n    expected:   " << avg2dNPV << "\n    diff:       " << std::abs(avg2dNPV - avgndNPV)
                           << "\n    tolerance : " << tol);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testNdimPDEinDifferentDims)
{
    BOOST_TEST_MESSAGE("Testing n-dimensional PDE engine in different dimensions...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(25, February, 2024);
    const Date maturity = today + Period(6, Months);

    const std::vector<Real> underlyings({100, 50, 75, 120});
    const std::vector<Real> volatilities({0.3, 0.2, 0.6, 0.4});

    Real strike = 5.0;

    const Handle<YieldTermStructure> rTS = Handle<YieldTermStructure>(flatRate(today, 0.05, dc));
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);

    const std::vector<Real> expected = {7.38391, 9.84887, 19.96825, 30.87275};

    std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>> processes;
    for (Size d = 1; d <= 4; ++d)
    {
        processes.push_back(ext::make_shared<BlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(underlyings[d - 1])), rTS,
            Handle<BlackVolTermStructure>(flatVol(today, volatilities[d - 1], dc))));

        strike += underlyings[d - 1];

        Matrix rho(d, d);
        for (Size i = 0; i < d; ++i)
            for (Size j = 0; j < d; ++j)
                rho(i, j) = rho(j, i) = std::exp(-0.5 * std::abs(Real(i - j)));

        BasketOption option(ext::make_shared<AverageBasketPayoff>(
                                ext::make_shared<PlainVanillaPayoff>(Option::Call, strike), Array(d, 1.0)),
                            exercise);

        if (d > 1)
            option.setPricingEngine(ext::make_shared<ChoiBasketEngine>(processes, rho, 15));
        else
            option.setPricingEngine(ext::make_shared<SingleFactorBsmBasketEngine>(processes));

        const Real expected = option.NPV();

        option.setPricingEngine(ext::make_shared<FdndimBlackScholesVanillaEngine>(processes, rho, 30, 7));

        const Real calculated = option.NPV();
        const Real diff = std::abs(calculated - expected);
        const Real tol = 0.05;

        if (diff > tol)
        {
            BOOST_FAIL("failed to reproduce precalculated "
                       << d << "-dim option price" << std::fixed << std::setprecision(5)
                       << "\n    calculated: " << calculated << "\n    expected:   " << expected
                       << "\n    diff:       " << diff << "\n    tolerance : " << tol);
        }
    }
}

BOOST_AUTO_TEST_CASE(testDengLiZhouVsPDE)
{
    BOOST_TEST_MESSAGE("Testing Deng-Li-Zhou basket engine vs PDE engine...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(25, March, 2024);
    const Date maturity = today + Period(6, Months);

    const std::vector<Real> underlyings({50, 11, 55, 200});
    const std::vector<Real> volatilities({0.2, 0.6, 0.4, 0.3});
    const std::vector<Real> q({0.075, 0.05, 0.08, 0.04});

    const Handle<YieldTermStructure> rTS = Handle<YieldTermStructure>(flatRate(today, 0.05, dc));
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);

    std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>> processes;
    processes.reserve(4);
    for (Size d = 0; d < 4; ++d)
        processes.push_back(ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(underlyings[d])),
            Handle<YieldTermStructure>(flatRate(today, q[d], dc)), rTS,
            Handle<BlackVolTermStructure>(flatVol(today, volatilities[d], dc))));

    Matrix rho(4, 4);
    for (Size i = 0; i < 4; ++i)
        for (Size j = i; j < 4; ++j)
            rho[i][j] = rho[j][i] = std::exp(-0.5 * std::abs(Real(i) - Real(j)) - ((i != j) ? 0.02 * (i + j) : 0.0));

    const Real strike = 5.0;

    BasketOption option(ext::make_shared<AverageBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(Option::Put, strike),
                                                              Array({-1.0, -5.0, -2.0, 1.0})),
                        exercise);

    option.setPricingEngine(ext::make_shared<DengLiZhouBasketEngine>(processes, rho));
    const Real calculated = option.NPV();

    option.setPricingEngine(ext::make_shared<FdndimBlackScholesVanillaEngine>(processes, rho, 20, 10));
    const Real expected = option.NPV();
    const Real diff = std::abs(calculated - expected);
    const Real tol = 0.05;

    if (diff > tol)
    {
        BOOST_FAIL("failed to compare basket option prices"
                   << std::fixed << std::setprecision(5) << "\n    Deng-Li-Zhou: " << calculated
                   << "\n    PDE:          " << expected << "\n    diff:         " << diff
                   << "\n    tolerance:    " << tol);
    }
}


BOOST_AUTO_TEST_CASE(testDengLiZhouWithNegativeStrike)
{
    BOOST_TEST_MESSAGE("Testing Deng-Li-Zhou basket engine with negative strike...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(27, May, 2024);
    const Date maturity = today + Period(6, Months);

    const std::vector<Real> underlyings({220, 105, 45, 1e-12});
    const std::vector<Real> volatilities({0.4, 0.25, 0.3, 0.25});
    const std::vector<Real> q({0.04, 0.075, 0.05, 0.1});

    const Handle<YieldTermStructure> rTS = Handle<YieldTermStructure>(flatRate(today, 0.03, dc));
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);

    std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>> processes;
    processes.reserve(4);
    for (Size d = 0; d < 4; ++d)
        processes.push_back(ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(underlyings[d])),
            Handle<YieldTermStructure>(flatRate(today, q[d], dc)), rTS,
            Handle<BlackVolTermStructure>(flatVol(today, volatilities[d], dc))));

    Matrix rho(4, 4, 0.0);
    rho[0][1] = rho[1][0] = 0.8;
    rho[0][2] = rho[2][0] = -0.2;
    rho[1][2] = rho[2][1] = 0.3;
    rho[0][0] = rho[1][1] = rho[2][2] = rho[3][3] = 1.0;
    rho[1][3] = rho[3][1] = 0.3;

    const Real strike = -2.0;

    BasketOption option(ext::make_shared<AverageBasketPayoff>(
                            ext::make_shared<PlainVanillaPayoff>(Option::Call, strike), Array({0.5, -2.0, 2.0, -0.75})),
                        exercise);

    option.setPricingEngine(ext::make_shared<DengLiZhouBasketEngine>(processes, rho));

    const Real calculated = option.NPV();
    const Real expected = 3.34412;
    const Real tol = 1e-5;
    const Real diff = std::abs(calculated - expected);

    if (diff > tol)
        BOOST_FAIL("failed to reproduce Deng-Li-Zhou value with negative strike"
                   << std::fixed << std::setprecision(5) << "\n    Deng-Li-Zhou: " << calculated
                   << "\n    Expected:     " << expected << "\n    diff:         " << diff
                   << "\n    tolerance:    " << tol);
}

BOOST_AUTO_TEST_CASE(testRootOfSumExponentials)
{
    BOOST_TEST_MESSAGE("Testing the root of a sum of exponentials...");

    BOOST_CHECK_THROW(detail::SumExponentialsRootSolver({2.0, 3.0, 4.0}, {0.2, 0.4, -0.1}, 0.0).getRoot(), Error);
    BOOST_CHECK_THROW(detail::SumExponentialsRootSolver({2.0, -3.0, 4.0}, {0.2, -0.4, -0.1}, 0.0).getRoot(), Error);

    MersenneTwisterUniformRng mt(42);

    for (auto strategy : {std::make_tuple("Brent", detail::SumExponentialsRootSolver::Brent),
                          std::make_tuple("Newton", detail::SumExponentialsRootSolver::Newton),
                          std::make_tuple("Ridder", detail::SumExponentialsRootSolver::Ridder),
                          std::make_tuple("Halley", detail::SumExponentialsRootSolver::Halley)})
    {

        Size fCtr = 0;
        const Size n = 10000;
        constexpr double tol = 1e8 * QL_EPSILON;
        const Real acc = 1e-4 * tol;
        IncrementalStatistics stats;

        for (Size i = 0; i < n; ++i)
        {
            const Size n = (mt.nextInt32() % 10) + 1;
            Array a(n), sig(n);
            const Real offset = (mt.nextReal() < 0.3) ? -1.0 : 0.0;
            for (Size j = 0; j < n; ++j)
            {
                a[j] = mt.nextReal() + offset;
                sig[j] = std::copysign(Real(1.0), a[j]) * mt.nextReal();
            }
            const Real kMin = detail::SumExponentialsRootSolver(a, sig, 0.0)(-10.0);
            const Real kMax = detail::SumExponentialsRootSolver(a, sig, 0.0)(10.0);
            const Real K = (kMax - kMin) * mt.nextReal() + kMin;

            const Real xValue =
                detail::SumExponentialsRootSolver(a, sig, K).getRoot(acc, detail::SumExponentialsRootSolver::Brent);

            const detail::SumExponentialsRootSolver solver(a, sig, K);
            const Real xRoot = solver.getRoot(tol, std::get<1>(strategy));

            stats.add(xValue - xRoot);
            fCtr += solver.getFCtr() + solver.getDerivativeCtr() + solver.getSecondDerivativeCtr();
        }

        if (fCtr > 15 * n)
        {
            BOOST_FAIL("too many function calls needed for solver " << std::get<0>(strategy));
        }

        if (stats.standardDeviation() > 10 * tol)
        {
            BOOST_FAIL("failed to find root of sum of exponentials"
                       << "\n    solver   : " << std::get<0>(strategy) << std::fixed << std::setprecision(15)
                       << "\n    stdev    : " << stats.standardDeviation() << "\n    tolerance: " << tol);
        }
    }
}

BOOST_AUTO_TEST_CASE(testRootOfSumExponentialsBesideAWeightlessTerm)
{
    BOOST_TEST_MESSAGE("Testing the root of a sum of exponentials beside a term whose coefficient is 0...");

    // #666: a coefficient of 0 beside a standard deviation passes the solver's check, and its term, 0 exp(s x), was
    // NaN once s x passed about 709.78, in the function and both its derivatives: the solvers saw no change of sign
    // there and threw on roots the other term has. The term is now 0 everywhere, so each function and each root is
    // that of the sum without it, to the bit, on either side of 0 and with each strategy.
    for (Real sig : {0.5, -0.5})
    {
        for (Real K : {1.5, 3.0, 10.0, 1000.0, 0.5, 0.1, 1.0e-3})
        {
            for (auto strategy : {std::make_tuple("Brent", detail::SumExponentialsRootSolver::Brent),
                                  std::make_tuple("Newton", detail::SumExponentialsRootSolver::Newton),
                                  std::make_tuple("Ridder", detail::SumExponentialsRootSolver::Ridder),
                                  std::make_tuple("Halley", detail::SumExponentialsRootSolver::Halley)})
            {
                BOOST_TEST_CONTEXT(std::get<0>(strategy)
                                   << " at a strike of " << K << " beside a standard deviation of " << sig)
                {
                    const detail::SumExponentialsRootSolver alone(Array(1, 1.0), Array(1, 0.001), K);
                    const detail::SumExponentialsRootSolver beside({1.0, 0.0}, {0.001, sig}, K);
                    Real expected = Null<Real>(), root = Null<Real>();
                    BOOST_REQUIRE_NO_THROW(expected = alone.getRoot(1.0e-10, std::get<1>(strategy)));
                    BOOST_CHECK_NO_THROW(root = beside.getRoot(1.0e-10, std::get<1>(strategy)));
                    BOOST_CHECK_EQUAL(root, expected);
                }
            }
        }

        const detail::SumExponentialsRootSolver alone(Array(1, 1.0), Array(1, 0.001), 3.0);
        const detail::SumExponentialsRootSolver beside({1.0, 0.0}, {0.001, sig}, 3.0);
        for (Real x : {-1.0e4, -2000.0, 0.0, 2000.0, 1.0e4})
        {
            BOOST_TEST_CONTEXT("at " << x << " beside a standard deviation of " << sig)
            {
                BOOST_CHECK_EQUAL(beside(x), alone(x));
                BOOST_CHECK_EQUAL(beside.derivative(x), alone.derivative(x));
                BOOST_CHECK_EQUAL(beside.secondDerivative(x), alone.secondDerivative(x));
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSingleFactorBsmBasketEngine)
{
    BOOST_TEST_MESSAGE("Testing single factor BSM basket engine against reference results...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(3, July, 2024);
    const Date maturity = today + Period(18, Months);
    const Time deltaT = dc.yearFraction(today, maturity);
    const Real sqrtDeltaT = std::sqrt(deltaT);

    struct TestCase
    {
        const Array underlyings;
        const Array volatilities;
        const Array q;
        const Rate r;
        const Array weights;
        Option::Type optionType;
    };

    const std::vector<TestCase> testCases = {
        {{200, 50, -125}, {0.4, 0.3, -0.5}, {0.03, 0.075, 0.04}, 0.05, {0.5, 0.25, 1.0}, Option::Call},
        {{200, 50, -125}, {0.4, 0.3, -0.5}, {0.03, 0.075, 0.04}, 0.05, {0.5, 0.25, 1.0}, Option::Put},
        {{100, 50}, {0.4, -0.3}, {0.03, 0.075}, 0.025, {1.0, -2.0}, Option::Put},
        {{100, 50}, {0.4, -0.3}, {0.03, 0.075}, 0.025, {1.0, -2.0}, Option::Call},
        {{100}, {0.4}, {0.03}, 0.045, {1.0}, Option::Call},
        {{100, 50, 100, 150}, {0.4, 0.0, 0.2, 0.1}, {0.03, 0.05, 0.02, 0}, 0.045, {1.0, 2.0, 1.0, 1.0}, Option::Call},
        {{100, 50}, {0.0, 0.0}, {0.03, 0.05}, 0.055, {1.0, 1.95}, Option::Call}};

    for (const auto& t : testCases)
    {
        const Handle<YieldTermStructure> rTS = Handle<YieldTermStructure>(flatRate(today, t.r, dc));

        std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>> processes;
        processes.reserve(t.underlyings.size());
        for (Size d = 0; d < t.underlyings.size(); ++d)
            processes.push_back(ext::make_shared<BlackScholesMertonProcess>(
                Handle<Quote>(ext::make_shared<SimpleQuote>(t.underlyings[d])),
                Handle<YieldTermStructure>(flatRate(today, t.q[d], dc)), rTS,
                Handle<BlackVolTermStructure>(flatVol(today, t.volatilities[d], dc))));

        const Real strike = std::inner_product(t.weights.begin(), t.weights.end(), t.underlyings.begin(), Real(0.0));

        const ext::shared_ptr<PlainVanillaPayoff> payoff = ext::make_shared<PlainVanillaPayoff>(t.optionType, strike);

        BasketOption option(ext::make_shared<AverageBasketPayoff>(payoff, t.weights),
                            ext::make_shared<EuropeanExercise>(maturity));

        option.setPricingEngine(ext::make_shared<SingleFactorBsmBasketEngine>(processes));

        const Real calculated = option.NPV();

        Array f(processes.size());
        for (Size i = 0; i < f.size(); ++i)
        {
            f[i] = t.weights[i] * processes[i]->stateVariable()->value() *
                   processes[i]->dividendYield()->discount(maturity) / rTS->discount(maturity) *
                   std::exp(-0.5 * processes[i]->blackVolatility()->blackVariance(maturity, 0));
        }

        const SobolRsg rsg(1);
        const InverseCumulativeNormal invCumNormal;
        IncrementalStatistics stats;

        const Size nPath = 10000;
        const DiscountFactor df = rTS->discount(maturity);
        for (Size i = 0; i < nPath; ++i)
        {
            const Real z = sqrtDeltaT * invCumNormal(rsg.nextSequence().value[0]);
            Real s = 0.0;
            for (Size j = 0; j < processes.size(); ++j)
                s += f[j] * std::exp(t.volatilities[j] * z);

            stats.add(df * payoff->operator()(s));
        }

        const Real expected = stats.mean();
        const Real diff = std::abs(expected - calculated);

        const Real errorEstimate = stats.errorEstimate();
        const Real tol = std::max(1e-10, 0.1 * errorEstimate);

        if (diff > tol)
        {
            BOOST_FAIL("failed to reproduce single factor basket prices"
                       << std::fixed << std::setprecision(8) << "\n    calculated: " << calculated
                       << "\n    expected:   " << expected << "\n    diff:       " << diff
                       << "\n    tolerance:  " << tol);
        }
    }
}

BOOST_AUTO_TEST_CASE(testGoldenChoiBasketEngineExample)
{
    BOOST_TEST_MESSAGE("Testing BSM Choi basket engine against reference results...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(26, September, 2024);

    const Handle<YieldTermStructure> rTS = Handle<YieldTermStructure>(flatRate(today, 0.05, dc));

    const Real strike = 20;
    const Date maturity = today + Period(18, Months);

    const std::vector<ext::shared_ptr<SimpleQuote>> spots = {
        ext::make_shared<SimpleQuote>(100), ext::make_shared<SimpleQuote>(50), ext::make_shared<SimpleQuote>(75),
        ext::make_shared<SimpleQuote>(25)};

    const auto processGen = [&rTS, &today, &dc](const ext::shared_ptr<SimpleQuote>& spot, Rate q,
                                                Volatility vol) -> ext::shared_ptr<GeneralizedBlackScholesProcess>
    {
        return ext::make_shared<GeneralizedBlackScholesProcess>(Handle<Quote>(spot),
                                                                Handle<YieldTermStructure>(flatRate(today, q, dc)), rTS,
                                                                Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
    };

    const std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>> processes(
        {processGen(spots[0], 0.075, 0.45), processGen(spots[1], 0.035, 0.4), processGen(spots[2], 0.08, 0.35),
         processGen(spots[3], 0.02, 0.2)});

    const Matrix rho = {
        {1.0, 0.2, 0.3, 0.0},
        {0.2, 1.0, -0.3, 0.1},
        {0.3, -0.3, 1.0, 0.7},
        {0.0, 0.1, 0.7, 1.0},
    };

    const ext::shared_ptr<PricingEngine> engine =
        ext::make_shared<ChoiBasketEngine>(processes, rho, 7.0, 10000, true, true);

    const Array expected = {15.92008513388834, 22.36122704630282};
    const std::vector<Option::Type> optionTypes = {Option::Put, Option::Call};

    for (Size i = 0; i < expected.size(); ++i)
    {
        BasketOption option(ext::make_shared<AverageBasketPayoff>(
                                ext::make_shared<PlainVanillaPayoff>(optionTypes[i], strike), Array({1, -2, -1, 4})),
                            ext::make_shared<EuropeanExercise>(maturity));
        option.setPricingEngine(engine);

        const Real calculated = option.NPV();
        const Real npvDiff = std::abs(expected[i] - calculated);
        const Real npvTol = 1e-5;

        if (npvDiff > npvTol)
            BOOST_FAIL("failed to reproduce reference price with Choi engine"
                       << std::fixed << std::setprecision(8) << "\n    option type: " << optionTypes[i]
                       << "\n    calculated:  " << calculated << "\n    expected:    " << expected[i]
                       << "\n    diff:        " << npvDiff << "\n    tolerance:   " << npvTol);

        for (Size k = 0; k < processes.size(); ++k)
        {
            const Real baseSpot = spots[k]->value();

            spots[k]->setValue(baseSpot * 1.001);
            const Real up = option.NPV();
            spots[k]->setValue(baseSpot * 0.999);
            const Real down = option.NPV();

            spots[k]->setValue(baseSpot);

            const Real expectedDeltaSpot = (up - down) / (0.002 * baseSpot);
            const Real expectedDeltaFwd = expectedDeltaSpot / processes[k]->dividendYield()->discount(maturity) *
                                          processes[0]->riskFreeRate()->discount(maturity);

            const std::string deltaName = "forwardDelta " + std::to_string(k);
            const Real deltaDiff =
                std::abs(expectedDeltaFwd - ext::any_cast<Real>(option.additionalResults().at(deltaName)));
            const Real deltaTol = 5e-5;

            if (deltaDiff > deltaTol)
                BOOST_FAIL("failed to reproduce forward delta with Choi engine"
                           << std::fixed << std::setprecision(8) << "\n    option type: " << optionTypes[i]
                           << "\n    underlying:  " << i << "\n    calculated:  " << calculated << "\n    expected:    "
                           << expected[i] << "\n    diff:        " << npvDiff << "\n    tolerance:   " << npvTol);
        }
    }
}


BOOST_AUTO_TEST_CASE(testSpreadAndBasketBenchmarks)
{
    BOOST_TEST_MESSAGE("Testing benchmark spread- and basket options from the literature...");

    // Benchmark set is derived from
    // "Sum of all Black-Scholes-Merton Models: An efficient Pricing Method for
    //  Spread, Basket and Asian Options", Jaehyuk Choi, 2018

    struct SobolBrownianBridgeRsgType
    {
        enum
        {
            allowsErrorEstimate = 0
        };
        typedef SobolBrownianBridgeRsg rsg_type;

        static rsg_type make_sequence_generator(Size dim, BigNatural seed)
        {
            return rsg_type(dim, 1, SobolBrownianGenerator::Diagonal, seed, SobolRsg::JoeKuoD7);
        }
    };

    struct Benchmark
    {
        const Array underlyings;
        const Array volatilities;
        const Array q;
        const Rate r;
        const std::vector<Matrix> rhos;
        const Array weights;
        const Array maturities;
        const Array strikes;
        Option::Type optionType;
        const Array referenceNPVs;
    };

    const std::vector<Benchmark> benchmarks = {
        // Dempster and Hong [2002], Hurd and Zhou [2010]
        {{100.0, 96.0},
         {0.2, 0.1},
         {0.05, 0.05},
         0.1,
         {{{0.5}}},
         {1.0, -1.0},
         {1.0},
         {0.4, 0.8, 1.2, 1.6, 2.0, 2.4, 2.8, 3.2, 3.6, 4.0},
         Option::Put,
         {4.86947800209290982, 5.03394599708595702, 5.20170697959426764, 5.37275466121791023, 5.54708103391874285,
          5.72467640414054557, 5.90552942907314105, 6.08962715491644957, 6.27695505699956779, 6.46749708160964865}},
        {{100, 96},
         {0.2, 0.1},
         {0.05, 0.05},
         0.1,
         {{{0.5}}},
         {1.0, -1.0},
         {1.0},
         {0.4, 0.8, 1.2, 1.6, 2.0, 2.4, 2.8, 3.2, 3.6, 4.0},
         Option::Call,
         {8.312460732881519, 8.114993760660171, 7.920819775954081, 7.729932490363331, 7.542323895849758,
          7.35798429885716, 7.176902356575362, 6.999065115204262, 6.824458050072985, 6.653065107468672}},
        // Choi [2018]
        {{200, 100},
         {0.15, 0.3},
         {0.0, 0.0},
         0.0,
         {{{-0.9}}, {{-0.7}}, {{-0.5}}, {{-0.3}}, {{-0.1}}, {{0.1}}, {{0.3}}, {{0.5}}, {{0.7}}, {{0.9}}},
         {1.0, -1.0},
         {1.0},
         {100},
         Option::Call,
         {23.1398673777858619, 21.9077989170003313, 20.5982705317786383, 19.1954201364940467, 17.6770248596142956,
          16.0102190445729207, 14.1425869461427691, 11.9804918293938165, 9.32094392217566181, 5.47927202785675949}},
        // Chi-Fai Lo [2016]
        {{110, 90},
         {0.3, 0.2},
         {0.0, 0.0},
         0.05,
         {{{0.6}}},
         {1.0, -1.0},
         {1, 2, 3, 4, 5},
         {10, 20, 60},
         Option::Call,
         {16.1049476565509657, 10.9766115516406035, 1.83123363415313212, 20.2228932552954817, 15.6927477228442918,
          5.41564349607575757, 23.4547216033491992, 19.3375645886881351, 8.93714184429789604, 26.1938805393685357,
          22.4110876517984252, 12.2205433053952373, 28.6052191202546133, 25.1093443516670014, 15.2670988551783733}},
        {{110, 90},
         {0.3, 0.2},
         {0.03, 0.02},
         0.05,
         {{{0.9}}, {{0.7}}, {{0.5}}, {{0.3}}, {{0.1}}, {{-0.1}}, {{-0.3}}, {{-0.5}}, {{-0.7}}, {{-0.9}}},
         {1.0, -1.0},
         {1},
         {20},
         Option::Put,
         {7.40655995328727013, 9.57965665828979596, 11.3257533225283407, 12.8253504634935833, 14.1588257209597579,
          15.3703653131104065, 16.4873731315140475, 17.5282444792535337, 18.5060419239761167, 19.4304406116564437}},
        // Krekel et al [2004], Caldana et al. [2016]
        {{100, 100, 100, 100},
         {0.4, 0.4, 0.4, 0.4, 0.4},
         {0, 0, 0, 0, 0},
         0,
         {{{0.5}}},
         {0.25, 0.25, 0.25, 0.25},
         {5},
         {50, 60, 70, 80, 90, 100, 110, 120, 130, 140, 150},
         Option::Call,
         {54.3101760503818554, 47.4811264983728805, 41.5225192321721579, 36.3517843455707421, 31.8768031971830865,
          28.0073695445039341, 24.6605295130931736, 21.7625788671709337, 19.2493294434234272, 17.0655419939919533,
          15.1640102889333352}},
        {{100, 100, 100, 100},
         {0.4, 0.4, 0.4, 0.4},
         {0, 0, 0, 0},
         0,
         {{{-0.1}}, {{0.1}}, {{0.3}}, {{0.5}}, {{0.8}}, {{0.95}}},
         {0.25, 0.25, 0.25, 0.25},
         {5},
         {100},
         Option::Call,
         {17.756916333753729, 21.6920964834602223, 25.029299237118412, 28.0073695445038631, 32.0412264523680363,
          33.9186874338078042}},
        {{100, 100, 100, 100},
         {0.05, 0.05, 0.05, 1.0},
         {0, 0, 0, 0},
         0,
         {{{0.5}}},
         {0.25, 0.25, 0.25, 0.25},
         {5},
         {100},
         Option::Call,
         {19.4590949762084549}},
        {{100, 100, 100, 100},
         {0.4, 0.4, 0.4, 1.0},
         {0, 0, 0, 0},
         0,
         {{{0.5}}},
         {0.25, 0.25, 0.25, 0.25},
         {5},
         {100},
         Option::Call,
         {36.048540687480191}},
        {{100, 100, 100, 100},
         {0.8, 0.8, 0.8, 1.0},
         {0, 0, 0, 0},
         0,
         {{{0.5}}},
         {0.25, 0.25, 0.25, 0.25},
         {5},
         {100},
         Option::Put,
         {56.7772198387342684}},
        // Milevsky and Posner [1998], Zhou and Wnag [2008]
        {{100, 100, 100, 100, 100, 100, 100},
         {0.1155, 0.2068, 0.1453, 0.1799, 0.1559, 0.1462, 0.1568},
         {0.0169, 0.0239, 0.0136, 0.0192, 0.0081, 0.0362, 0.0166},
         0.063,
         {{{1.00, 0.35, 0.10, 0.27, 0.04, 0.17, 0.71},
           {0.35, 1.00, 0.39, 0.27, 0.50, -0.08, 0.15},
           {0.10, 0.39, 1.00, 0.53, 0.70, -0.23, 0.09},
           {0.27, 0.27, 0.53, 1.00, 0.46, -0.22, 0.32},
           {0.04, 0.50, 0.70, 0.46, 1.00, -0.29, 0.13},
           {0.17, -0.08, -0.23, -0.22, -0.29, 1.00, -0.03},
           {0.71, 0.15, 0.09, 0.32, 0.13, -0.03, 1.00}}},
         {0.10, 0.15, 0.15, 0.05, 0.20, 0.10, 0.25},
         {0.5, 1, 2, 3},
         {80, 100, 120},
         Option::Call,
         {21.6065524428379092, 3.88986167789384707, 0.0238386363683683114, 23.1411626921050093, 6.2216810431377656,
          0.353558402011174056, 26.0424328294544232, 10.2156011934593263, 2.05700439027528237, 28.6992602369071967,
          13.7425580125613358, 4.45783894060629216}},
        // Deng, Li and Zhou [2008]
        {{150, 60, 50},
         {0.3, 0.3, 0.3},
         {0, 0, 0},
         0.05,
         {{{1.0, 0.2, 0.8}, {0.2, 1.0, 0.4}, {0.8, 0.4, 1.0}}},
         {1, -1, -1},
         {0.25},
         {30, 35, 40, 45, 50},
         Option::Call,
         {13.5670355467464869, 10.3469714924350296, 7.65022045034505815, 5.48080150445291903, 3.80525160380840344}},
        {{150, 60, 50},
         {0.6, 0.6, 0.6},
         {0, 0, 0},
         0.05,
         {{{1.0, 0.2, 0.8}, {0.2, 1.0, 0.4}, {0.8, 0.4, 1.0}}},
         {1, -1, -1},
         {0.25},
         {30, 35, 40, 45, 50},
         Option::Call,
         {20.187167856927644, 17.4567855185085179, 15.0073026904179034, 12.8307539528848373, 10.9140154840369128}},
        {Array(11, 10.0),
         Array(11, 0.3),
         Array(11, 0.0),
         0.05,
         {{{0.4}}},
         {11, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
         {0.25},
         {0, 5, 10, 15, 20},
         Option::Call,
         {11.5795246248372834, 8.11486124233140238, 5.36890684802773066, 3.35146299782513601, 1.97711593318812251}},
        // new
        {{80, 120, 100, 100},
         {0.3, 0.4, 0.2, 0.35},
         {0.01, 0.03, 0.07, 0.04},
         0.03,
         {{{1.0, 0.5, 0.35, 0.35}, {0.5, 1.0, 0.5, 0.6}, {0.35, 0.5, 1.0, -0.1}, {0.35, 0.6, -0.1, 1.0}}},
         {2, 1, -1, -1.5},
         {1.5},
         {-10, -5, 5, 10, 15, 20, 25, 30, 35, 40, 45},
         Option::Put,
         {8.261706095014931, 9.48942603546257, 12.36147376566713, 14.01364513745725, 15.81293112893055,
          17.75999586876829, 19.85432452565376, 22.09433488973327, 24.47750315548787, 27.00049629189819,
          29.65930486322155}}};

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(26, September, 2024);

    typedef std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>> BlackScholesProcesses;

    const auto choiEngine = [](const BlackScholesProcesses& p, const Matrix& rho,
                               Time) -> ext::shared_ptr<PricingEngine>
    { return ext::make_shared<ChoiBasketEngine>(p, rho, 20, 2 << 12); };

    const auto choiCvEngine = [](const BlackScholesProcesses& p, const Matrix& rho,
                                 Time) -> ext::shared_ptr<PricingEngine>
    { return ext::make_shared<ChoiBasketEngine>(p, rho, 20, 2 << 12, true, true); };

    const auto dengLiZhouEngine = [](const BlackScholesProcesses& p, const Matrix& rho,
                                     Time) -> ext::shared_ptr<PricingEngine>
    { return ext::make_shared<DengLiZhouBasketEngine>(p, rho); };

    const auto kirkEngine = [](const BlackScholesProcesses& p, const Matrix& rho,
                               Time) -> ext::shared_ptr<PricingEngine>
    { return ext::make_shared<KirkEngine>(p[0], p[1], rho[0][1]); };

    const auto bsEngine = [](const BlackScholesProcesses& p, const Matrix& rho, Time) -> ext::shared_ptr<PricingEngine>
    { return ext::make_shared<BjerksundStenslandSpreadEngine>(p[0], p[1], rho[0][1]); };

    const auto osFirstOrderEngine = [](const BlackScholesProcesses& p, const Matrix& rho,
                                       Time) -> ext::shared_ptr<PricingEngine>
    {
        return ext::make_shared<OperatorSplittingSpreadEngine>(p[0], p[1], rho[0][1],
                                                               OperatorSplittingSpreadEngine::First);
    };

    const auto osSecondOrderEngine = [](const BlackScholesProcesses& p, const Matrix& rho,
                                        Time) -> ext::shared_ptr<PricingEngine>
    {
        return ext::make_shared<OperatorSplittingSpreadEngine>(p[0], p[1], rho[0][1],
                                                               OperatorSplittingSpreadEngine::Second);
    };

    const auto qmcEngine = [](const BlackScholesProcesses& p, const Matrix& rho, Time) -> ext::shared_ptr<PricingEngine>
    {
        return MakeMCEuropeanBasketEngine<SobolBrownianBridgeRsgType>(
                   ext::make_shared<StochasticProcessArray>(
                       std::vector<ext::shared_ptr<StochasticProcess1D>>(p.begin(), p.end()), rho))
            .withSteps(1)
            .withSamples(4096 - 1)
            .withSeed(12345UL);
    };

    typedef std::function<ext::shared_ptr<PricingEngine>(const BlackScholesProcesses&, const Matrix&, Time)>
        PricingEngineFactory;

    const std::vector<std::tuple<std::string, PricingEngineFactory, Real>> engines = {
        {"Choi", choiEngine, 0.000182177},
        {"Choi Control Variate", choiCvEngine, 0.000228738},
        {"Deng-Li-Zhou", dengLiZhouEngine, 0.0629703},
        {"Kirk", kirkEngine, 0.030673},
        {"Quasi-Monte-Carlo", qmcEngine, 0.28862},
        {"Bjerksund-Stensland", bsEngine, 0.0222423},
        {"Operator Splitting first order", osFirstOrderEngine, 0.00406318},
        {"Operator Splitting second order", osSecondOrderEngine, 0.000317259}};

    for (const auto& engine : engines)
    {
        std::vector<Real> diff, relDiff;

        for (const auto& b : benchmarks)
        {
            std::vector<Real> calculated;
            const Size n = b.underlyings.size();

            const Handle<YieldTermStructure> rTS = Handle<YieldTermStructure>(flatRate(today, b.r, dc));

            BlackScholesProcesses processes;
            for (Size i = 0; i < n; ++i)
                processes.push_back(ext::make_shared<BlackScholesMertonProcess>(
                    Handle<Quote>(ext::make_shared<SimpleQuote>(b.underlyings[i])),
                    Handle<YieldTermStructure>(flatRate(today, b.q[i], dc)), rTS,
                    Handle<BlackVolTermStructure>(flatVol(today, b.volatilities[i], dc))));

            for (const auto& cor : b.rhos)
            {
                Matrix rho(n, n);
                if (cor.size1() == n && cor.size2() == n)
                    rho = cor;
                else
                    for (Size i = 0; i < n; ++i)
                        for (Size j = 0; j < n; ++j)
                            rho[i][j] = (i == j) ? 1.0 : cor[0][0];

                for (Real t : b.maturities)
                {
                    const Date maturityDate = yearFractionToDate(dc, today, t);
                    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturityDate);

                    const ext::shared_ptr<PricingEngine> pricingEngine = std::get<1>(engine)(processes, rho, t);

                    const bool isSpreadEngine =
                        ext::dynamic_pointer_cast<SpreadBlackScholesVanillaEngine>(pricingEngine) != nullptr;

                    if (isSpreadEngine && b.weights != Array({1, -1}))
                        // benchmark not suitable for a two asset spread engine
                        continue;

                    const bool isDengLiZhouEngine =
                        ext::dynamic_pointer_cast<DengLiZhouBasketEngine>(pricingEngine) != nullptr;

                    if (isDengLiZhouEngine && (std::find_if(b.weights.begin(), b.weights.end(),
                                                            [](Real x) { return x < 0.0; }) == b.weights.end() ||
                                               std::find_if(b.weights.begin(), b.weights.end(),
                                                            [](Real x) { return x > 0.0; }) == b.weights.end()))
                        continue;

                    const bool isFDMEngine =
                        ext::dynamic_pointer_cast<FdndimBlackScholesVanillaEngine>(pricingEngine) != nullptr;
                    if (isFDMEngine && n > 4)
                        continue;

                    for (Real K : b.strikes)
                    {
                        const ext::shared_ptr<PlainVanillaPayoff> payoff =
                            ext::make_shared<PlainVanillaPayoff>(b.optionType, K);

                        const ext::shared_ptr<BasketPayoff> basketPayoff =
                            (isSpreadEngine) ?
                                ext::shared_ptr<BasketPayoff>(ext::make_shared<SpreadBasketPayoff>(payoff)) :
                                ext::shared_ptr<BasketPayoff>(ext::make_shared<AverageBasketPayoff>(payoff, b.weights));

                        BasketOption option(basketPayoff, exercise);
                        option.setPricingEngine(pricingEngine);

                        calculated.push_back(option.NPV());
                    }
                }
            }

            if (!calculated.empty())
            {
                for (Size i = 0; i < calculated.size(); ++i)
                {
                    diff.push_back(b.referenceNPVs[i] - calculated[i]);
                    relDiff.push_back(diff.back() / b.referenceNPVs[i]);
                }
            }
        }

        if (!diff.empty())
        {
            const Real calculatedRmse =
                std::sqrt(DotProduct(Array(diff.begin(), diff.end()), Array(diff.begin(), diff.end())) / diff.size());

            const Real expectedRmse = std::get<2>(engine);
            const Real relTol = 5;
            if (calculatedRmse / expectedRmse > relTol)
            {
                BOOST_FAIL("failed to reproduce basket- and spread-option benchmark prices"
                           << "\n    Engine         : " << std::get<0>(engine)
                           << "\n    expected RMSE  : " << expectedRmse << "\n    calculated RMSE: " << calculatedRmse);
            }
        }
    }
}


BOOST_AUTO_TEST_CASE(testFdmAmericanBasketOptions)
{
    BOOST_TEST_MESSAGE("Testing American Basket and Spread Options using FDM...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(28, October, 2024);
    const Date maturity = today + Period(9, Months);

    const Handle<YieldTermStructure> rTS = Handle<YieldTermStructure>(flatRate(today, 0.1, dc));

    const auto processGen = [&](Real spot, Rate q, Volatility vol)
    {
        return ext::make_shared<GeneralizedBlackScholesProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(spot)),
                                                                Handle<YieldTermStructure>(flatRate(today, q, dc)), rTS,
                                                                Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
    };

    const std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>> processes(
        {processGen(100, 0.02, 0.4), processGen(25, 0.035, 0.5), processGen(90, 0.08, 0.25)});

    const Matrix rho = {{1.0, 0.2, 0.6}, {0.2, 1.0, -0.3}, {0.6, -0.3, 1.0}};

    BasketOption option(ext::make_shared<AverageBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(Option::Put, -30),
                                                              Array({1, -2, -1})),
                        ext::make_shared<AmericanExercise>(today, maturity));

    option.setPricingEngine(ext::make_shared<ChoiBasketEngine>(processes, rho, 40));
    const Real expected = 15.1858;

    option.setPricingEngine(
        ext::make_shared<FdndimBlackScholesVanillaEngine>(processes, rho, std::vector<Size>(processes.size(), 20), 15));

    const Real calculated = option.NPV();
    const Real diff = std::abs(calculated - expected);
    const Real tol = 0.01;
    if (diff > tol)
        BOOST_FAIL("failed to reproduce american spread-basket option price"
                   << std::fixed << std::setprecision(8) << "\n    calculated:  " << calculated << "\n    expected:    "
                   << expected << "\n    diff:        " << diff << "\n    tolerance:   " << tol);
}

BOOST_AUTO_TEST_CASE(testChoiBasketEngineWithoutVolatility)
{
    BOOST_TEST_MESSAGE("Testing the Choi basket engine with no volatility...");

    const Date today(20, October, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date maturity = today + 365;
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);

    const Rate rate = 0.03;
    const DiscountFactor discount = flatRate(today, rate, dc)->discount(maturity);

    const Matrix rho = {{1.0, 0.5}, {0.5, 1.0}};

    const struct
    {
        Real spot1, spot2, weight1, weight2;
        Rate yield;
    } baskets[] = {{100.0, 100.0, 0.5, 0.5, 0.01}, {100.0, 100.0, 0.5, 0.5, rate}, {130.0, 90.0, 1.0, -1.0, 0.01}};

    for (const auto& b : baskets)
    {
        const Real forward1 = b.spot1 * flatRate(today, b.yield, dc)->discount(maturity) / discount;
        const Real forward2 = b.spot2 * flatRate(today, b.yield, dc)->discount(maturity) / discount;
        const Real forward = b.weight1 * forward1 + b.weight2 * forward2;

        // in the money, at it and out of it
        for (Real strike : {forward - 5.0, forward, forward + 5.0})
        {
            for (Option::Type type : {Option::Call, Option::Put})
            {
                const Real cp = type == Option::Call ? 1.0 : -1.0;
                const Real value = discount * std::max(cp * (forward - strike), 0.0);
                const Real inTheMoney = strike == forward ? 0.5 : cp * (forward - strike) > 0.0 ? 1.0 : 0.0;

                for (Volatility vol : {0.0, 1.0e-40, 1.0e-28, 1.0e-26})
                {
                    const auto makeProcess = [&](Real spot)
                    {
                        return ext::make_shared<BlackScholesMertonProcess>(
                            Handle<Quote>(ext::make_shared<SimpleQuote>(spot)),
                            Handle<YieldTermStructure>(flatRate(today, b.yield, dc)),
                            Handle<YieldTermStructure>(flatRate(today, rate, dc)),
                            Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
                    };
                    const std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>> processes = {
                        makeProcess(b.spot1), makeProcess(b.spot2)};

                    for (bool controlVariate : {false, true})
                    {
                        BOOST_TEST_CONTEXT("weights " << b.weight1 << " and " << b.weight2 << ", yield " << b.yield
                                                      << ", " << type << ", strike " << strike << ", volatility " << vol
                                                      << ", control variate " << controlVariate)
                        {
                            BasketOption option(
                                ext::make_shared<AverageBasketPayoff>(
                                    ext::make_shared<PlainVanillaPayoff>(type, strike), Array({b.weight1, b.weight2})),
                                exercise);
                            option.setPricingEngine(ext::make_shared<ChoiBasketEngine>(
                                processes, rho, 10.0, std::numeric_limits<Size>::max(), true, controlVariate));

                            BOOST_CHECK_SMALL(option.NPV() - value, 1.0e-11);
                            // with the control variate, options out of the money and some at the forward had priced
                            // below 0 by the rule's rounding (#626)
                            BOOST_CHECK_GE(option.NPV(), 0.0);
                            BOOST_CHECK_SMALL(option.result<Real>("forwardDelta 0") -
                                                  cp * inTheMoney * discount * b.weight1,
                                              1.0e-11);
                            BOOST_CHECK_SMALL(option.result<Real>("forwardDelta 1") -
                                                  cp * inTheMoney * discount * b.weight2,
                                              1.0e-11);
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testChoiBasketEngineControlVariateFarFromTheMoney)
{
    BOOST_TEST_MESSAGE("Testing the Choi basket engine's control variate far from the money...");

    // The engine as CashDividendEuropeanEngine's spot model builds it, with the control variate, at lambda = 10 and at
    // most 2,000 nodes. Taking sum_k Delta_k F_k (fHat_k - 1) off the rule's price, it had priced this put, struck at
    // 0.3 times the basket's forward, at about -1.28e-6, and had left each forward delta off its limit by up to 2.1e-4
    // of the discounted weight (#626).
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date maturity = today + 365;
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);

    const Handle<YieldTermStructure> riskFreeRate(flatRate(today, 0.050686, dc));
    const DiscountFactor discount = riskFreeRate->discount(maturity);

    const Real spots[] = {111.988022, 95.308685, 46.187423, 99.986521};
    const Rate yields[] = {0.034570, 0.017959, -0.004826, 0.042653};
    const Volatility vols[] = {0.521695, 0.141452, 0.084414, 0.324211};
    const Real loadings[] = {0.985233, 0.464415, 0.981602, 0.798198};
    const Array weights({0.657286, 0.675999, 0.631995, 0.613701});

    std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>> processes;
    Real forward = 0.0;
    for (Size i = 0; i < 4; ++i)
    {
        const Handle<YieldTermStructure> dividendYield(flatRate(today, yields[i], dc));
        processes.push_back(ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(spots[i])), dividendYield, riskFreeRate,
            Handle<BlackVolTermStructure>(flatVol(today, vols[i], dc))));
        forward += weights[i] * spots[i] * dividendYield->discount(maturity) / discount;
    }

    // one factor
    Matrix rho(4, 4);
    for (Size i = 0; i < 4; ++i)
        for (Size j = 0; j < 4; ++j)
            rho[i][j] = (i == j) ? 1.0 : loadings[i] * loadings[j];

    const ext::shared_ptr<PricingEngine> engine =
        ext::make_shared<ChoiBasketEngine>(processes, rho, 10.0, 2000, false, true);

    const Real strike = 0.3 * forward;
    const auto option = [&](Option::Type type)
    {
        const auto o = ext::make_shared<BasketOption>(
            ext::make_shared<AverageBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(type, strike), weights),
            exercise);
        o->setPricingEngine(engine);
        return o;
    };
    const auto put = option(Option::Put);
    const auto call = option(Option::Call);

    // the engine without the control variate at lambda = 40 and at most 1e6 nodes, within 4.5e-15 of it at lambda = 20
    // and 30; at lambda = 10 and 2,000 nodes the engine is about 0.8 % below it
    const Real expectedPut = 1.68292e-9;
    BOOST_CHECK_GE(put->NPV(), 0.0);
    BOOST_CHECK_SMALL(put->NPV() - expectedPut, 0.02 * expectedPut);

    // a call less a put is the discounted basket forward less the strike
    BOOST_CHECK_SMALL(call->NPV() - put->NPV() - discount * (forward - strike), 1.0e-13 * forward);

    // so far out of the money the put's forward deltas are about 0, and the call's the discounted weights
    for (Size k = 0; k < 4; ++k)
    {
        BOOST_TEST_CONTEXT("asset " << k)
        {
            const std::string name = "forwardDelta " + std::to_string(k);
            BOOST_CHECK_SMALL(put->result<Real>(name), 1.0e-8 * discount * weights[k]);
            BOOST_CHECK_SMALL(call->result<Real>(name) - discount * weights[k], 1.0e-8 * discount * weights[k]);
        }
    }
}

BOOST_AUTO_TEST_CASE(testChoiBasketEngineWithANegligibleAsset)
{
    BOOST_TEST_MESSAGE("Testing the Choi basket engine with an asset negligible beside the other...");

    // Where the basket's first direction lies along the first axis to within QL_EPSILON, as where the second asset is
    // negligible beside the first, HouseholderReflection::reflectionVector() returns the zero vector, for no
    // reflection, and HouseholderTransformation::getMatrix() divided it by its norm: the engine's rotation was NaN, and
    // it refused the option (#627). Each option is worth what it is on the first asset alone, with no rates: Black's
    // value, or the intrinsic value without volatility.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date maturity = today + 365;
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);
    const Handle<YieldTermStructure> zeroRate(flatRate(today, 0.0, dc));
    const Real spot1 = 5.0;

    // the sum of the two assets, or the second less the first
    const struct
    {
        Real weight1, correlation;
        Volatility vol;
        Real spot2;
    } baskets[] = {{1.0, QL_EPSILON, 0.0, 0.0}, {1.0, 0.5, 0.0, 0.0},   {1.0, 0.5, 0.0, 1e-15},
                   {1.0, 0.5, 1e-6, 1e-15},     {1.0, 0.5, 0.2, 1e-15}, {1.0, 0.5, 0.2, 1e-300},
                   {-1.0, 0.5, 0.0, 0.0}};

    for (const auto& b : baskets)
    {
        std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>> processes;
        for (Real spot : {spot1, b.spot2})
            processes.push_back(ext::make_shared<BlackScholesMertonProcess>(
                Handle<Quote>(ext::make_shared<SimpleQuote>(spot)), zeroRate, zeroRate,
                Handle<BlackVolTermStructure>(flatVol(today, b.vol, dc))));
        const Matrix rho = {{1.0, b.correlation}, {b.correlation, 1.0}};
        const Real stdDev = b.vol * std::sqrt(dc.yearFraction(today, maturity));

        for (Real k : {100.0, 5.0, 1.0})
        {
            for (Option::Type type : {Option::Call, Option::Put})
            {
                // struck at k times the first weight, the option is one on the first asset struck at k, of the
                // opposite type where the first weight is -1
                const Real strike = b.weight1 * k;
                const Option::Type typeOnTheFirst =
                    (b.weight1 > 0.0) ? type : ((type == Option::Call) ? Option::Put : Option::Call);
                const Real expected = blackFormula(typeOnTheFirst, k, spot1 + b.weight1 * b.spot2, stdDev);

                for (bool controlVariate : {false, true})
                {
                    BOOST_TEST_CONTEXT("weights " << b.weight1 << " and 1, correlation " << b.correlation
                                                  << ", volatility " << b.vol << ", second spot " << b.spot2 << ", "
                                                  << type << ", strike " << strike << ", control variate "
                                                  << controlVariate)
                    {
                        BasketOption option(
                            ext::make_shared<AverageBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(type, strike),
                                                                  Array({b.weight1, 1.0})),
                            exercise);
                        option.setPricingEngine(
                            ext::make_shared<ChoiBasketEngine>(processes, rho, 10.0, 2000, false, controlVariate));

                        BOOST_CHECK_SMALL(option.NPV() - expected, 1.0e-11);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSingleFactorBsmBasketEngineNearTheForward)
{
    BOOST_TEST_MESSAGE("Testing the single factor BSM basket engine near the forward...");

    // Where the basket's standard deviation is small the engine's price, cp D (sum_i F_i N(cp (d + s_i)) - K N(cp d)),
    // was two terms of about F N(d) each, which cancelled to less than their rounding: on the rows below, options
    // struck within 10 QL_EPSILON of the forward priced below zero, down to -6.9e-15, at standard deviations from 1e-25
    // to 1e-15, as did options eight and twenty standard deviations from it up to 1e-12, and d was set only to about
    // QL_EPSILON / s (#634). Each basket's forwards F_i, standard deviations s_i and discount D are taken as the engine
    // takes them.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date maturity = today + 365;
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);
    const CumulativeNormalDistribution N;

    using Processes = std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>>;
    const auto makeProcesses =
        [&](const std::vector<Real>& spots, const std::vector<Volatility>& vols, Rate rate, Rate yield)
    {
        const Handle<YieldTermStructure> riskFreeRate(flatRate(today, rate, dc));
        Processes processes;
        for (Size i = 0; i < spots.size(); ++i)
            processes.push_back(ext::make_shared<BlackScholesMertonProcess>(
                Handle<Quote>(ext::make_shared<SimpleQuote>(spots[i])),
                Handle<YieldTermStructure>(flatRate(today, yield, dc)), riskFreeRate,
                Handle<BlackVolTermStructure>(flatVol(today, vols[i], dc))));
        return processes;
    };

    // the basket's forwards and standard deviations, its forward F, sum_i F_i in the engine's order, sum_i F_i s_i and
    // the discount
    struct Basket
    {
        Array forwards, stdDevs;
        Real forward, slope;
        DiscountFactor discount;
    };
    const auto basketOf = [&](const Processes& processes, const Array& weights)
    {
        const detail::VectorBsmProcessExtractor extractor(processes);
        Basket b;
        b.discount = extractor.getInterestRateDf(maturity);
        b.forwards = weights * extractor.getSpot() * extractor.getDividendYieldDf(maturity) / b.discount;
        b.stdDevs = extractor.getBlackStdDev(maturity);
        b.forward = std::accumulate(b.forwards.begin(), b.forwards.end(), Real(0.0));
        b.slope = DotProduct(b.forwards, b.stdDevs);
        return b;
    };

    // Calls and puts struck up to 8 QL_EPSILON either side of the forward and m standard deviations from it. Where the
    // basket less the forward `shift` of its assets without volatility is lognormal, of standard deviation s, each
    // price is checked against Black's formula on it, or below QL_EPSILON, where BlackCalculator takes the intrinsic
    // value, against Bachelier's, its limit, to about 1e-13 of F s near the money, 1e-9 of the time value eight
    // standard deviations from it and 4e-8 at twenty, plus 8 QL_EPSILON of the intrinsic value, and d against
    // Black's d2. Elsewhere each price is checked to lie between the discounted intrinsic value and that plus
    // D n(0) sum_i F_i s_i, which bounds the time value.
    const auto check = [&](const Processes& processes, const Array& weights, bool lognormal, Real shift)
    {
        const Basket b = basketOf(processes, weights);
        const DiscountFactor D = b.discount;
        const Real f = b.forward - shift;
        const Real s = lognormal ? *std::max_element(b.stdDevs.begin(), b.stdDevs.end()) : b.slope / b.forward;
        const bool intrinsicOnly =
            std::all_of(b.stdDevs.begin(), b.stdDevs.end(), [](Real x) -> bool { return close_enough(x, 0.0); });
        const auto engine = ext::make_shared<SingleFactorBsmBasketEngine>(processes);

        std::vector<Real> strikes;
        for (int j = -8; j <= 8; ++j)
            strikes.push_back(shift + f * (1.0 + j * QL_EPSILON));
        for (Real m : {-20.0, -8.0, -2.0, -0.5, 0.5, 2.0, 8.0, 20.0})
            strikes.push_back(shift + f * std::exp(m * s));
        std::sort(strikes.begin(), strikes.end());
        strikes.erase(std::unique(strikes.begin(), strikes.end()), strikes.end());

        for (Real strike : strikes)
        {
            Real value[2] = {0.0, 0.0};
            for (Option::Type type : {Option::Call, Option::Put})
            {
                BOOST_TEST_CONTEXT(type << " struck " << (strike - b.forward) / b.forward
                                        << " of the forward away from it")
                {
                    const Real cp = (type == Option::Call) ? 1.0 : -1.0;
                    BasketOption option(ext::make_shared<AverageBasketPayoff>(
                                            ext::make_shared<PlainVanillaPayoff>(type, strike), weights),
                                        exercise);
                    option.setPricingEngine(engine);
                    const Real p = value[(type == Option::Call) ? 0 : 1] = option.NPV();

                    BOOST_CHECK_GE(p, 0.0);
                    if (lognormal && !intrinsicOnly)
                    {
                        const Real k = strike - shift;
                        const Real d2 = -(std::log1p((strike - b.forward) / f) + 0.5 * s * s) / s;
                        const Real dB = (f - k) / (f * s);
                        const Real expected = (s >= QL_EPSILON) ?
                                                  BlackCalculator(type, k, f, s, D).value() :
                                                  D * (cp * (f - k) * N(cp * dB) + f * s * N.derivative(dB));
                        BOOST_CHECK_SMALL(p - expected,
                                          D * (1.0e-13 * f * s * (1.0 + d2 * d2) * std::exp(-0.5 * d2 * d2) +
                                               8 * QL_EPSILON * std::max(cp * (f - k), 0.0)));
                        BOOST_CHECK_SMALL(option.result<Real>("d") - d2, 1.0e-11 * std::max(1.0, std::abs(d2)));
                    }
                    else
                    {
                        const Real intrinsic = D * std::max(cp * (b.forward - strike), 0.0);
                        BOOST_CHECK_GE(p, intrinsic * (1.0 - 8 * QL_EPSILON));
                        BOOST_CHECK_LE(p, (intrinsic + D * N.derivative(0.0) * b.slope) * (1.0 + 8 * QL_EPSILON));
                    }
                }
            }
            // a call less a put is the discounted forward less the strike
            BOOST_TEST_CONTEXT("strike " << (strike - b.forward) / b.forward << " of the forward away from it")
            {
                BOOST_CHECK_SMALL(value[0] - value[1] - D * (b.forward - strike),
                                  16 * QL_EPSILON * D * (std::abs(b.forward - strike) + b.slope));
            }
        }
    };

    // the issue's baskets, every asset at one volatility, so that the basket is lognormal
    const struct
    {
        std::vector<Real> spots;
        Array weights;
    } baskets[] = {{{100.0, 80.0}, Array({1.0, 1.0})},
                   {{100.0, 80.0}, Array({0.6, 0.4})},
                   {{100.0, 80.0, 60.0}, Array({1.0, 1.0, 1.0})},
                   {{100.0, 80.0, 60.0}, Array({0.6, 0.4, 0.3})}};
    for (const auto& basket : baskets)
    {
        for (Volatility vol :
             {0.0, 1e-30, 1e-25, 1e-20, 1e-18, 1e-17, 1e-16, 2.2e-16, QL_EPSILON, 1e-15, 1e-14, 1e-12, 1e-10, 1e-8})
        {
            BOOST_TEST_CONTEXT("weights " << basket.weights << ", volatility " << vol)
            {
                check(makeProcesses(basket.spots, std::vector<Volatility>(basket.spots.size(), vol), 0.03, 0.01),
                      basket.weights, true, 0.0);
            }
        }
    }

    // The first asset without volatility, and no rates, so that each forward is its spot: the basket less 64 is the
    // second asset. With a forward of 2^-30 beside 64 the engine takes the basket near its forward at standard
    // deviations where each difference of N is taken from its series near the money (0.05) or as a difference of N on
    // its tail's side (0.2, and 0.05 far from the money).
    for (Volatility vol : {1e-25, 1e-20, 1e-17, 1e-16, QL_EPSILON, 1e-15, 1e-12, 1e-8})
    {
        BOOST_TEST_CONTEXT("a constant 64 and 36 at volatility " << vol)
        {
            check(makeProcesses({64.0, 36.0}, {0.0, vol}, 0.0, 0.0), Array({1.0, 1.0}), true, 64.0);
        }
    }
    for (Volatility vol : {0.05, 0.2})
    {
        BOOST_TEST_CONTEXT("a constant 64 and 2^-30 at volatility " << vol)
        {
            check(makeProcesses({64.0, 0x1p-30}, {0.0, vol}, 0.0, 0.0), Array({1.0, 1.0}), true, 64.0);
        }
    }
    // The same basket at 2^-40 of its size: the engine divides the function whose root gives d by sum_i F_i s_i, so
    // that the solver, which stops where the function's value is below (42 QL_EPSILON)^2, can't stop short of the root
    // where that sum is small
    for (Volatility vol : {0.05, 0.2})
    {
        BOOST_TEST_CONTEXT("a constant 2^-34 and 2^-70 at volatility " << vol)
        {
            check(makeProcesses({0x1p-34, 0x1p-70}, {0.0, vol}, 0.0, 0.0), Array({1.0, 1.0}), true, 0x1p-34);
        }
    }

    // Where sum_i F_i s_i is at least 2^-10 (until #849 2^-26) of sum_i |F_i|, and either the forward lies beyond a
    // factor 2 of the strike or sum_i F_i s_i is at least 2^-3 (detail::blackSeriesStdDev) of it, the engine takes d as
    // before, SumExponentialsRootSolver's root of sum_i F_i exp(s_i x - s_i^2 / 2) = K, to the bit; within both it
    // takes the form near the forward (#659)
    for (const auto& basket : baskets)
    {
        for (Volatility vol : {0x1p-10, 0.01, 0.125, 0.2})
        {
            const Processes processes =
                makeProcesses(basket.spots, std::vector<Volatility>(basket.spots.size(), vol), 0.03, 0.01);
            const Basket b = basketOf(processes, basket.weights);
            const Array v = b.stdDevs * b.stdDevs;
            const auto engine = ext::make_shared<SingleFactorBsmBasketEngine>(processes);
            std::vector<Real> strikes = {0.4 * b.forward, 2.5 * b.forward};
            if (vol >= 0.125)
                strikes.insert(strikes.end(), {b.forward * (1.0 + 4 * QL_EPSILON), b.forward * std::exp(-2.0 * vol)});
            for (Real strike : strikes)
            {
                BOOST_TEST_CONTEXT("weights " << basket.weights << ", volatility " << vol << ", strike "
                                              << (strike - b.forward) / b.forward << " of the forward away from it")
                {
                    BasketOption option(ext::make_shared<AverageBasketPayoff>(
                                            ext::make_shared<PlainVanillaPayoff>(Option::Call, strike), basket.weights),
                                        exercise);
                    option.setPricingEngine(engine);
                    const Real d = -detail::SumExponentialsRootSolver(b.forwards * Exp(-0.5 * v), b.stdDevs, strike)
                                        .getRoot(1e4 * QL_EPSILON, detail::SumExponentialsRootSolver::Brent);
                    BOOST_CHECK_EQUAL(option.result<Real>("d"), d);
                }
            }
        }
    }

    // The same on an asset of 10 less a constant 15, whose forward, -5, and strikes lie below 0, where the factor 2 is
    // 2 K <= F <= K / 2
    for (Volatility vol : {0.0025, 0.01, 0.1, 0.3})
    {
        const Processes processes = makeProcesses({15.0, 10.0}, {0.0, vol}, 0.0, 0.0);
        const Array weights({-1.0, 1.0});
        const Basket b = basketOf(processes, weights);
        const Array v = b.stdDevs * b.stdDevs;
        const auto engine = ext::make_shared<SingleFactorBsmBasketEngine>(processes);
        for (Real strike : {0.4 * b.forward, 2.5 * b.forward})
        {
            BOOST_TEST_CONTEXT("10 less a constant 15 at volatility " << vol << ", strike " << strike)
            {
                BasketOption option(ext::make_shared<AverageBasketPayoff>(
                                        ext::make_shared<PlainVanillaPayoff>(Option::Call, strike), weights),
                                    exercise);
                option.setPricingEngine(engine);
                const Real d = -detail::SumExponentialsRootSolver(b.forwards * Exp(-0.5 * v), b.stdDevs, strike)
                                    .getRoot(1e4 * QL_EPSILON, detail::SumExponentialsRootSolver::Brent);
                BOOST_CHECK_EQUAL(option.result<Real>("d"), d);
            }
        }
    }

    // A basket whose only asset with volatility has no weight is a constant, which the engine prices without volatility
    // since #655; before, it had no slope, sum_i F_i s_i = 0, and the engine didn't take it near the forward, where it
    // would divide by it. Struck at its forward each option is worth 0
    for (Option::Type type : {Option::Call, Option::Put})
    {
        BOOST_TEST_CONTEXT(type << " on a constant 64 beside an asset at 0.2 without weight")
        {
            BasketOption option(ext::make_shared<AverageBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(type, 64.0),
                                                                      Array({1.0, 0.0})),
                                exercise);
            option.setPricingEngine(
                ext::make_shared<SingleFactorBsmBasketEngine>(makeProcesses({64.0, 36.0}, {0.0, 0.2}, 0.0, 0.0)));
            Real p = 1.0;
            BOOST_CHECK_NO_THROW(p = option.NPV());
            BOOST_CHECK_EQUAL(p, 0.0);
        }
    }

    // Baskets that aren't lognormal: a spread, its second asset's volatility of the sign of its weight, and three
    // assets, one at 0.2 with a forward of about 6e-13 of the basket's
    for (Volatility vol : {1e-25, 1e-17, 1e-16, QL_EPSILON, 1e-14, 1e-10})
    {
        BOOST_TEST_CONTEXT("a spread at volatility " << vol)
        {
            check(makeProcesses({130.0, 90.0}, {vol, -vol}, 0.03, 0.01), Array({1.0, -1.0}), false, 0.0);
        }
    }
    BOOST_TEST_CONTEXT("three assets at 1e-17, 1e-16 and 0.2")
    {
        check(makeProcesses({100.0, 80.0, 1e-10}, {1e-17, 1e-16, 0.2}, 0.03, 0.01), Array({1.0, 1.0, 1.0}), false, 0.0);
    }

    // Near the forward the engine refuses what it refuses elsewhere, an asset whose volatility hasn't the sign of its
    // weight; a strike at or below 0 on weights that are all positive is out of reach and priced (#665)
    const auto refused = [&](const std::vector<Real>& spots, const std::vector<Volatility>& vols, const Array& weights,
                             Option::Type type, Real strike, const std::string& message)
    {
        BasketOption option(
            ext::make_shared<AverageBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(type, strike), weights),
            exercise);
        option.setPricingEngine(ext::make_shared<SingleFactorBsmBasketEngine>(makeProcesses(spots, vols, 0.03, 0.01)));
        BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage(message));
    };
    refused({130.0, 90.0}, {1e-16, 1e-16}, Array({1.0, -1.0}), Option::Call, 40.0, "a*sig should not be negative");

    // ChoiBasketEngine prices each node's basket with this engine: on these options it had priced 140 below zero
    // without its control variate, and 143 with it
    for (const auto& basket : baskets)
    {
        Matrix rho(basket.spots.size(), basket.spots.size(), 0.5);
        for (Size i = 0; i < rho.rows(); ++i)
            rho[i][i] = 1.0;

        for (Volatility vol : {1e-25, 1e-20, 1e-18, 1e-17, 1e-16, 2.2e-16, 1e-15})
        {
            const Processes processes =
                makeProcesses(basket.spots, std::vector<Volatility>(basket.spots.size(), vol), 0.03, 0.01);
            const Real forward = basketOf(processes, basket.weights).forward;
            for (bool controlVariate : {false, true})
            {
                const auto engine = ext::make_shared<ChoiBasketEngine>(
                    processes, rho, 10.0, std::numeric_limits<Size>::max(), false, controlVariate);
                for (int j = -8; j <= 8; ++j)
                {
                    for (Option::Type type : {Option::Call, Option::Put})
                    {
                        BOOST_TEST_CONTEXT("Choi's engine, weights " << basket.weights << ", volatility " << vol
                                                                     << ", control variate " << controlVariate << ", "
                                                                     << type << " struck at the forward times 1 + " << j
                                                                     << " QL_EPSILON")
                        {
                            BasketOption option(
                                ext::make_shared<AverageBasketPayoff>(
                                    ext::make_shared<PlainVanillaPayoff>(type, forward * (1.0 + j * QL_EPSILON)),
                                    basket.weights),
                                exercise);
                            option.setPricingEngine(engine);
                            BOOST_CHECK_GE(option.NPV(), 0.0);
                        }
                    }
                }
            }
        }
    }

    // A spread whose two forwards differ by 1e-8 of the first: the engine had refused it at 1e-25, its root's 100
    // evaluations spent, and priced options below zero from 1e-17 to 1e-14
    for (Volatility vol : {1e-25, 1e-17, 1e-16, QL_EPSILON, 1e-14, 1e-10})
    {
        BOOST_TEST_CONTEXT("a spread between forwards 1e-8 apart at volatility " << vol)
        {
            check(makeProcesses({130.0, 130.0 * (1.0 - 1e-8)}, {vol, -vol}, 0.03, 0.01), Array({1.0, -1.0}), false,
                  0.0);
        }
    }
}

BOOST_AUTO_TEST_CASE(testSingleFactorBsmBasketEngineStrikesOutOfReach)
{
    BOOST_TEST_MESSAGE("Testing the single factor BSM basket engine on strikes the basket never reaches...");

    // The engine takes d as -x, x the root of a function that rises with x and sums a term for each asset: constant
    // where the asset has no volatility or no forward, and running over (0, +inf) or (-inf, 0) where it has both. Where
    // every term with volatility has one sign the basket stays above C, the sum of the constant terms, or below it, and
    // a strike at or past C leaves the function without a root: the solver threw "unable to bracket root" (#644). Each
    // such option is worth D max(cp (F - K), 0) for sure, d +inf where the basket stays above the strike, -inf where
    // it stays below and 0 where it is the strike.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date maturity = today + 365;
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);
    const Real infinity = std::numeric_limits<Real>::infinity();

    using Processes = std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>>;
    const auto makeProcesses =
        [&](const std::vector<Real>& spots, const std::vector<Volatility>& vols, Rate rate, Rate yield)
    {
        const Handle<YieldTermStructure> riskFreeRate(flatRate(today, rate, dc));
        Processes processes;
        for (Size i = 0; i < spots.size(); ++i)
            processes.push_back(ext::make_shared<BlackScholesMertonProcess>(
                Handle<Quote>(ext::make_shared<SimpleQuote>(spots[i])),
                Handle<YieldTermStructure>(flatRate(today, yield, dc)), riskFreeRate,
                Handle<BlackVolTermStructure>(flatVol(today, vols[i], dc))));
        return processes;
    };

    // the basket's forward, sum_i F_i in the engine's order, and the discount
    const auto forwardAndDiscount = [&](const Processes& processes, const Array& weights)
    {
        const detail::VectorBsmProcessExtractor extractor(processes);
        const DiscountFactor discount = extractor.getInterestRateDf(maturity);
        const Array forwards = weights * extractor.getSpot() * extractor.getDividendYieldDf(maturity) / discount;
        return std::make_pair(std::accumulate(forwards.begin(), forwards.end(), Real(0.0)), discount);
    };

    // a call and a put at the strike, each within 4 QL_EPSILON of D max(cp (F - K), 0), relatively, and d, unless it is
    // Null<Real>(), where the root lies too far out to tell
    const auto check = [&](const Processes& processes, const Array& weights, Real strike, Real d)
    {
        const auto [forward, discount] = forwardAndDiscount(processes, weights);
        const auto engine = ext::make_shared<SingleFactorBsmBasketEngine>(processes);
        for (Option::Type type : {Option::Call, Option::Put})
        {
            BOOST_TEST_CONTEXT(type << " on weights " << weights << " struck at " << std::setprecision(17) << strike)
            {
                const Real cp = (type == Option::Call) ? 1.0 : -1.0;
                BasketOption option(
                    ext::make_shared<AverageBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(type, strike), weights),
                    exercise);
                option.setPricingEngine(engine);
                Real price = Null<Real>(), engineD = Null<Real>();
                BOOST_CHECK_NO_THROW(price = option.NPV());
                BOOST_CHECK_NO_THROW(engineD = option.result<Real>("d"));
                BOOST_CHECK_SMALL(price - discount * std::max(cp * (forward - strike), 0.0),
                                  4 * QL_EPSILON * discount * (std::abs(forward) + std::abs(strike)));
                if (d != Null<Real>())
                    BOOST_CHECK_EQUAL(engineD, d);
            }
        }
    };

    // The issue's baskets: spots of 100 and 80, the second asset without volatility, so that C is its forward,
    // 81.61610720214047 as the engine takes it, or minus it, and the first asset at 0.2 or, at a spot of -100, at
    // -0.2. The issue's 81.616107202140483 is an ulp above C: struck there, the first basket has a root, and the
    // other two are out of reach. At C itself the solver had found a root on each, where the first asset's term
    // reached its limit.
    const Real c = forwardAndDiscount(makeProcesses({100.0, 80.0}, {0.2, 0.0}, 0.03, 0.01), Array({0.0, 1.0})).first;
    for (Volatility vol : {0.2, 1e-10})
    {
        BOOST_TEST_CONTEXT("the first asset at volatility " << vol)
        {
            const Processes rising = makeProcesses({100.0, 80.0}, {vol, 0.0}, 0.03, 0.01);
            const Processes falling = makeProcesses({-100.0, 80.0}, {-vol, 0.0}, 0.03, 0.01);
            for (Real gap : {50.0, 1.0, 0.0})
            {
                // At C itself the function the engine takes near the forward (at 1e-10) has for its limit on the first
                // basket the rounding error of its forward, the first asset's forward plus C, -1.4e-14 here: it has a
                // root, far out, and d is finite. The other two baskets' limits there, differences of numbers within a
                // factor 2 of each other, are exactly 0, as is every limit at 0.2.
                check(rising, Array({1.0, 1.0}), c - gap, (gap == 0.0 && vol < 0.1) ? Null<Real>() : infinity);
                check(rising, Array({1.0, -1.0}), -c - gap, infinity);
                check(falling, Array({1.0, 1.0}), c + gap, -infinity);
            }
            // a strike a step inside C has a root
            check(rising, Array({1.0, 1.0}), std::nextafter(c, infinity), Null<Real>());
            check(falling, Array({1.0, 1.0}), std::nextafter(c, -infinity), Null<Real>());
        }
    }

    // Near the forward the engine takes d from the root of sum_i F_i expm1(s_i x - s_i^2 / 2) = K - F, whose limit as
    // x goes to -inf, -sum_i F_i - (K - F) over the assets with volatility, rounds at the forward's size: here, with no
    // rates, the strike an ulp above C = 1126.443962946401, it is 9.1e-13 above 0, where C - K is below it, and the
    // function has no root.
    {
        const Processes processes =
            makeProcesses({1126.443962946401, 7664.270974031728, 0.509863101227243}, {0.0, 1e-10, 1e-10}, 0.0, 0.0);
        check(processes, Array({1.0, 1.0, 1.0}), std::nextafter(1126.443962946401, infinity), infinity);
    }

    // A basket whose only asset with volatility has no weight is the constant C, priced without volatility since #655
    for (Real strike : {63.0, 64.0, 65.0})
        check(makeProcesses({64.0, 36.0}, {0.0, 0.2}, 0.0, 0.0), Array({1.0, 0.0}), strike,
              strike < 64.0 ? infinity : (strike > 64.0 ? -infinity : 0.0));

    // ChoiBasketEngine prices each node's basket with this engine: where every weighted forward has one sign, so does
    // each node's basket, and a strike past 0 lies out of every node's reach. The forward deltas read d.
    Matrix rho(3, 3, 0.5);
    for (Size i = 0; i < 3; ++i)
        rho[i][i] = 1.0;
    const Processes processes = makeProcesses({100.0, 80.0, 120.0}, {0.2, 0.3, 0.25}, 0.03, 0.01);
    for (const auto& [weights, strike] :
         {std::make_pair(Array({-1.0, -1.0, -1.0}), 1e-9), std::make_pair(Array({-1.0, -1.0, -1.0}), 50.0),
          std::make_pair(Array({-1.0, -1.0, -1.0}), 300.0), std::make_pair(Array({-1.0, -1.0, -1.0}), 0.0),
          std::make_pair(Array({-1.0, -0.5, -2.0}), 100.0), std::make_pair(Array({-1.0, -0.5, -2.0}), 0.0)})
    {
        const auto [forward, discount] = forwardAndDiscount(processes, weights);
        for (bool controlVariate : {false, true})
        {
            const auto engine = ext::make_shared<ChoiBasketEngine>(
                processes, rho, 10.0, std::numeric_limits<Size>::max(), true, controlVariate);
            for (Option::Type type : {Option::Call, Option::Put})
            {
                BOOST_TEST_CONTEXT("Choi's engine, " << type << " on weights " << weights << " struck at " << strike
                                                     << ", control variate " << controlVariate)
                {
                    const Real cp = (type == Option::Call) ? 1.0 : -1.0;
                    BasketOption option(ext::make_shared<AverageBasketPayoff>(
                                            ext::make_shared<PlainVanillaPayoff>(type, strike), weights),
                                        exercise);
                    option.setPricingEngine(engine);
                    Real price = Null<Real>();
                    BOOST_CHECK_NO_THROW(price = option.NPV());
                    // within the rule's error in the forward, which the control variate takes out: here at most
                    // 9.0e-15 of D (|F| + |K|) without it and 1.6e-15 with it
                    BOOST_CHECK_SMALL(price - discount * std::max(cp * (forward - strike), 0.0),
                                      1.0e-13 * discount * (std::abs(forward) + std::abs(strike)));
                    for (Size k = 0; k < 3; ++k)
                    {
                        Real delta = Null<Real>();
                        BOOST_CHECK_NO_THROW(delta = option.result<Real>("forwardDelta " + std::to_string(k)));
                        BOOST_CHECK_EQUAL(delta, (type == Option::Call) ? 0.0 : -discount * weights[k]);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSingleFactorBsmBasketEngineBesideAZeroForward)
{
    BOOST_TEST_MESSAGE("Testing the single factor BSM basket engine beside an asset whose forward is zero...");

    // An asset whose forward in the basket is 0, as one whose weight is 0, adds 0 to the basket at every value of the
    // factor x, but its term in either form's function, 0 exp(s x) or, near the forward, 0 expm1(s x - s^2 / 2), was 0
    // times infinity, NaN, once s x passed about 709.78: the solver's search for a bracket saw no change of sign, and
    // the engine threw "unable to bracket root" on strikes the basket without the asset reached; and its volatility
    // kept a basket whose other assets have none from the value without volatility (#655). Each option here prices as
    // the same option on the basket without that asset, its price and d to the bit.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date maturity = today + 365;
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);

    using Processes = std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>>;
    const auto makeProcesses = [&](const std::vector<Real>& spots, const std::vector<Volatility>& vols)
    {
        const Handle<YieldTermStructure> riskFreeRate(flatRate(today, 0.03, dc));
        Processes processes;
        for (Size i = 0; i < spots.size(); ++i)
            processes.push_back(ext::make_shared<BlackScholesMertonProcess>(
                Handle<Quote>(ext::make_shared<SimpleQuote>(spots[i])),
                Handle<YieldTermStructure>(flatRate(today, 0.01, dc)), riskFreeRate,
                Handle<BlackVolTermStructure>(flatVol(today, vols[i], dc))));
        return processes;
    };

    // a call and a put at the strike on the basket with the asset, against the same on the basket without it
    const auto check = [&](const Processes& with, const Array& weightsWith, const Processes& without,
                           const Array& weightsWithout, Real strike)
    {
        const auto engineWith = ext::make_shared<SingleFactorBsmBasketEngine>(with);
        const auto engineWithout = ext::make_shared<SingleFactorBsmBasketEngine>(without);
        for (Option::Type type : {Option::Call, Option::Put})
        {
            BOOST_TEST_CONTEXT(type << " on weights " << weightsWith << " struck at " << std::setprecision(17)
                                    << strike)
            {
                const auto payoff = ext::make_shared<PlainVanillaPayoff>(type, strike);
                BasketOption optionWith(ext::make_shared<AverageBasketPayoff>(payoff, weightsWith), exercise);
                optionWith.setPricingEngine(engineWith);
                BasketOption optionWithout(ext::make_shared<AverageBasketPayoff>(payoff, weightsWithout), exercise);
                optionWithout.setPricingEngine(engineWithout);
                Real price = Null<Real>(), d = Null<Real>();
                BOOST_CHECK_NO_THROW(price = optionWith.NPV());
                BOOST_CHECK_NO_THROW(d = optionWith.result<Real>("d"));
                BOOST_CHECK_EQUAL(price, optionWithout.NPV());
                BOOST_CHECK_EQUAL(d, optionWithout.result<Real>("d"));
            }
        }
    };

    // The issue's first table: an asset at 0.1 % beside a weightless one at 50 % or -50 %. Struck at 300 and 1,000 the
    // root lies near x = 1,080 and 2,280, and beside an asset at 50 % the search for a bracket passed 709.78 / 0.5,
    // where the weightless term was NaN.
    const Processes alone = makeProcesses({100.0}, {0.001});
    for (Volatility vol : {0.5, -0.5})
    {
        BOOST_TEST_CONTEXT("the weightless asset at volatility " << vol)
        {
            const Processes processes = makeProcesses({100.0, 120.0}, {0.001, vol});
            for (Real strike : {60.0, 90.0, 101.0, 110.0, 150.0, 300.0, 1000.0})
                check(processes, Array({1.0, 0.0}), alone, Array({1.0}), strike);
        }
    }

    // An asset at a spot of 0 has a forward of 0 whatever its weight: the same, with weights of 1
    for (Real strike : {101.0, 300.0, 1000.0})
        check(makeProcesses({100.0, 0.0}, {0.001, 0.5}), Array({1.0, 1.0}), alone, Array({1.0}), strike);

    // The issue's second table: beside an asset without volatility, whose forward C bounds the basket, a strike just
    // past C has its root far out, near x = -920 at 1e-6 past C and -1,790 at 2 ulps past it, with the first asset at
    // 2 %. Beside a weightless asset at -50 % the search for a bracket passed -709.78 / 0.5 on each strike from 2 ulps
    // to 1e-6 past C, which threw.
    for (Volatility vol : {-0.5, 0.5})
    {
        BOOST_TEST_CONTEXT("beside an asset without volatility, the weightless asset at volatility " << vol)
        {
            const Processes with = makeProcesses({100.0, 80.0, 120.0}, {0.02, 0.0, vol});
            const Processes without = makeProcesses({100.0, 80.0}, {0.02, 0.0});
            const detail::VectorBsmProcessExtractor extractor(without);
            const Real c = 80.0 * extractor.getDividendYieldDf(maturity)[1] / extractor.getInterestRateDf(maturity);
            const Real infinity = std::numeric_limits<Real>::infinity();
            for (Real strike :
                 {std::nextafter(std::nextafter(c, infinity), infinity), c + 1e-12, c + 1e-9, c + 1e-6, c + 1.0})
                check(with, Array({1.0, 1.0, 0.0}), without, Array({1.0, 1.0}), strike);
        }
    }

    // Near the forward, the first asset at 1e-10, so that sum_i F_i s_i is below 2^-26 of the basket's size: a strike
    // 1e-5 or 1e-4 above the forward has its root near x = 980 or 9,800, and one below it near -980 or -9,800. On the
    // side where the weightless asset's term overflows, at either sign of its volatility, the search for a bracket
    // passed 709.78 / |s|.
    const Processes aloneNear = makeProcesses({100.0}, {1e-10});
    const detail::VectorBsmProcessExtractor extractor(aloneNear);
    const Real forward = 100.0 * extractor.getDividendYieldDf(maturity)[0] / extractor.getInterestRateDf(maturity);
    for (Volatility vol : {0.5, -0.5, 2.0})
    {
        BOOST_TEST_CONTEXT("near the forward, the weightless asset at volatility " << vol)
        {
            const Processes processes = makeProcesses({100.0, 120.0}, {1e-10, vol});
            for (Real gap : {-1e-4, -1e-5, -1e-6, 0.0, 1e-6, 1e-5, 1e-4})
                check(processes, Array({1.0, 0.0}), aloneNear, Array({1.0}), forward + gap);
        }
    }

    // An asset whose standard deviation is within (42 QL_EPSILON)^2 of 0 counts as one without volatility, and alone
    // it takes the value without volatility, d +inf or -inf. Beside a weightless asset with volatility the basket went
    // to the forms: at 1e-30 and 1e-40 the search for a bracket threw, and at -1e-30 the input check refused the sign.
    // Taken as 0 only after the test for a basket without volatility, the weightless asset's volatility still sends
    // the basket to the forms: d is finite at 1e-30 and 1e-40, and -1e-30 is refused.
    for (Volatility vol : {1e-30, -1e-30, 1e-40})
    {
        BOOST_TEST_CONTEXT("an asset at volatility " << vol << " beside the weightless asset at 0.5")
        {
            for (Real strike : {60.0, 101.0, 150.0})
                check(makeProcesses({100.0, 120.0}, {vol, 0.5}), Array({1.0, 0.0}), makeProcesses({100.0}, {vol}),
                      Array({1.0}), strike);
        }
    }
}

BOOST_AUTO_TEST_CASE(testSingleFactorBsmBasketEngineRootsPastTheSearch)
{
    BOOST_TEST_MESSAGE("Testing the single factor BSM basket engine where only assets at small standard deviations "
                       "reach the strike...");

    // The engine takes d as -x, x the root of a function that rises with x: sum_i a_i exp(s_i x) less the strike, or
    // near the forward the same less a constant and divided by sum_i F_i s_i. The solvers' search for a bracket starts
    // within [-10, 10] and widens it by 2.6 times at each of at most 100 evaluations, for the search and the solve
    // together. Where only assets at one small standard deviation s take the basket to the strike, x is about
    // ln((K - C) / F_s) / s, F_s the sum of their forwards and C that of the assets whose terms stay at their
    // forwards there, and the engine threw from s of about 1e-38 (#656). Each such option is worth
    // D max(cp (F - K), 0) to every digit, and s d is u = ln(F_s / (K - C)) up to the solver's tolerance,
    // 4 QL_EPSILON |u|, and the rounding of the function's terms, about 2 QL_EPSILON (|F| + |K|), over its slope in
    // s x there, K - C; where u / s leaves the doubles, d is +inf or -inf.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date maturity = today + 365;
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);

    using Processes = std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>>;
    const auto makeProcesses = [&](const std::vector<Real>& spots, const std::vector<Volatility>& vols)
    {
        const Handle<YieldTermStructure> riskFreeRate(flatRate(today, 0.03, dc));
        Processes processes;
        for (Size i = 0; i < spots.size(); ++i)
            processes.push_back(ext::make_shared<BlackScholesMertonProcess>(
                Handle<Quote>(ext::make_shared<SimpleQuote>(spots[i])),
                Handle<YieldTermStructure>(flatRate(today, 0.01, dc)), riskFreeRate,
                Handle<BlackVolTermStructure>(flatVol(today, vols[i], dc))));
        return processes;
    };

    // each asset's forward as the engine takes it, and the discount
    const auto forwardsAndDiscount = [&](const Processes& processes)
    {
        const detail::VectorBsmProcessExtractor extractor(processes);
        const DiscountFactor discount = extractor.getInterestRateDf(maturity);
        return std::make_pair(extractor.getSpot() * extractor.getDividendYieldDf(maturity) / discount, discount);
    };

    // ln(a / b) for a / b above 0, accurate where a / b lies near 1
    const auto logOfRatio = [](Real a, Real b) -> Real
    { return std::abs(a - b) < 0.5 * std::abs(b) ? std::log1p((a - b) / b) : std::log(a / b); };

    // a call and a put on the basket of weights 1, struck at strike, where only the assets at the standard deviation
    // s, whose forwards sum to reaching, take the basket to it, beside assets whose forwards sum to constant and whose
    // terms stay at them there
    const auto check = [&](const Processes& processes, Real strike, Real s, Real reaching, Real constant)
    {
        const auto [forwards, discount] = forwardsAndDiscount(processes);
        const Real forward = std::accumulate(forwards.begin(), forwards.end(), Real(0.0));
        const Real u = logOfRatio(reaching, strike - constant), x = -u / s;
        const Real terms = (std::abs(forward) + std::abs(strike)) / std::abs(strike - constant);
        const Real bound = QL_EPSILON * (4.0 * std::abs(u) + 2.0 * terms);
        const Array weights(forwards.size(), 1.0);
        const auto engine = ext::make_shared<SingleFactorBsmBasketEngine>(processes);
        for (Option::Type type : {Option::Call, Option::Put})
        {
            BOOST_TEST_CONTEXT(type << " struck at " << std::setprecision(17) << strike << ", s " << s)
            {
                const Real cp = (type == Option::Call) ? 1.0 : -1.0;
                BasketOption option(
                    ext::make_shared<AverageBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(type, strike), weights),
                    exercise);
                option.setPricingEngine(engine);
                Real price = Null<Real>(), d = Null<Real>();
                BOOST_CHECK_NO_THROW(price = option.NPV());
                BOOST_CHECK_NO_THROW(d = option.result<Real>("d"));
                BOOST_CHECK_SMALL(price - discount * std::max(cp * (forward - strike), 0.0),
                                  4 * QL_EPSILON * discount * (std::abs(forward) + std::abs(strike)));
                if (std::isinf(x))
                    BOOST_CHECK_EQUAL(d, -x);
                else
                    BOOST_CHECK_SMALL(s * d - u, bound);
            }
        }
    };

    // where an asset at a standard deviation far from 0 takes the basket to the strike, the root lies within the
    // search's reach, whatever the other's s: the option prices as on the basket whose other asset has no volatility
    const auto checkWithinReach = [&](const Processes& processes, const Processes& withoutVolatility, Real strike)
    {
        const auto [forwards, discount] = forwardsAndDiscount(processes);
        const Real forward = std::accumulate(forwards.begin(), forwards.end(), Real(0.0));
        const Array weights(forwards.size(), 1.0);
        const auto engine = ext::make_shared<SingleFactorBsmBasketEngine>(processes);
        const auto engineWithout = ext::make_shared<SingleFactorBsmBasketEngine>(withoutVolatility);
        for (Option::Type type : {Option::Call, Option::Put})
        {
            BOOST_TEST_CONTEXT(type << " struck at " << std::setprecision(17) << strike)
            {
                const auto payoff =
                    ext::make_shared<AverageBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(type, strike), weights);
                BasketOption option(payoff, exercise);
                option.setPricingEngine(engine);
                BasketOption optionWithout(payoff, exercise);
                optionWithout.setPricingEngine(engineWithout);
                Real price = Null<Real>();
                BOOST_CHECK_NO_THROW(price = option.NPV());
                BOOST_CHECK_SMALL(price - optionWithout.NPV(),
                                  QL_EPSILON * discount * (std::abs(forward) + std::abs(strike)));
            }
        }
    };

    for (Volatility other : {0.2, 1e-9})
    {
        // at 0.2 the engine takes its main form, at 1e-9 its form near the forward
        BOOST_TEST_CONTEXT("the first asset at volatility " << other)
        {
            for (Volatility s : {1e-20, 1e-38, 1e-39, 1e-41, 1e-45, 1e-100, 1e-200, 1e-300, 1e-310, 1e-320})
            {
                // the issue's basket: the second asset alone falls to the strike, past the first one's fall to 0
                const Processes rising = makeProcesses({100.0, 80.0}, {other, s});
                const Real secondRising = forwardsAndDiscount(rising).first[1];
                for (Real strike : {0.5 * secondRising, secondRising * (1.0 - 1e-9)})
                    check(rising, strike, s, secondRising, 0.0);

                // the same at a spot of -80 and volatility -s, whose term falls: it reaches the strike from below
                const Processes falling = makeProcesses({-100.0, -80.0}, {-other, -s});
                const Real secondFalling = forwardsAndDiscount(falling).first[1];
                for (Real strike : {0.5 * secondFalling, secondFalling * (1.0 - 1e-9)})
                    check(falling, strike, -s, secondFalling, 0.0);

                // strikes past the basket's forward, which the first asset takes it to
                const auto pastTheForward = [&](const Processes& processes)
                {
                    const Array forwards = forwardsAndDiscount(processes).first;
                    const Real forward = std::accumulate(forwards.begin(), forwards.end(), Real(0.0));
                    return std::vector<Real>({1.5 * forward, forward * (1.0 + 1e-9)});
                };
                for (Real strike : pastTheForward(rising))
                    checkWithinReach(rising, makeProcesses({100.0, 80.0}, {other, 0.0}), strike);
                for (Real strike : pastTheForward(falling))
                    checkWithinReach(falling, makeProcesses({-100.0, -80.0}, {-other, 0.0}), strike);
            }
        }
    }

    // A strike between the forward C of an asset at s, whose term stays at it, and the basket's forward, at C + p F',
    // F' the forward of an asset at 1e-12: only that asset takes the basket there, at x = ln(p) / 1e-12, past the
    // search's reach, where the smallest s lies far below 1e-12 (at -ln(p) / 1e-12 where the spots and s are negated).
    // Beside the asset at s alone the engine takes its form near the forward, and with a third asset at 0.2, whose
    // term is 0 there, its main form.
    for (Volatility s : {1e-30, 1e-45, 1e-300})
    {
        BOOST_TEST_CONTEXT("an asset at 1e-12 beside one at " << s)
        {
            for (Real sign : {1.0, -1.0})
            {
                const Processes two = makeProcesses({sign * 100.0, sign * 80.0}, {sign * 1e-12, sign * s});
                const Array twoForwards = forwardsAndDiscount(two).first;
                for (Real p : {0.5, 0.25})
                    check(two, twoForwards[1] + p * twoForwards[0], sign * 1e-12, twoForwards[0], twoForwards[1]);

                const Processes three =
                    makeProcesses({sign * 100.0, sign * 80.0, sign * 60.0}, {sign * 0.2, sign * 1e-12, sign * s});
                const Array threeForwards = forwardsAndDiscount(three).first;
                for (Real p : {0.5, 0.25})
                    check(three, threeForwards[2] + p * threeForwards[1], sign * 1e-12, threeForwards[1],
                          threeForwards[2]);
            }
        }
    }

    // Both assets at s: the basket reaches a strike past its forward only through both, at x = ln(K / F) / s, and so
    // where both spots and s are negated; below (42 QL_EPSILON)^2, about 8.7e-29, the basket counts as one without
    // volatility. At 1e100 the function is flat to its rounding over the search's brackets until they near its root.
    for (Volatility s : {1e-12, 1e-20, 1e-28})
    {
        for (Real sign : {1.0, -1.0})
        {
            const Processes both = makeProcesses({sign * 100.0, sign * 80.0}, {sign * s, sign * s});
            const auto forwards = forwardsAndDiscount(both).first;
            const Real forward = forwards[0] + forwards[1];
            for (Real strike : {1.5 * forward, forward * (1.0 + 1e-9), sign * 1e100})
                check(both, strike, sign * s, forward, 0.0);
        }
    }
}

BOOST_AUTO_TEST_CASE(testSingleFactorBsmBasketEngineNearTheForwardBelowAnEighth)
{
    BOOST_TEST_MESSAGE("Testing the single factor BSM basket engine near the forward at standard deviations up to "
                       "2^-3...");

    // From #634's switch (sum_i F_i s_i at 2^-26 of sum_i |F_i|) to below 2^-3 of it, where the basket's forward F lies
    // within a factor 2 of the strike K, the engine takes the price in the form #634 takes below the switch, D [sum_i
    // F_i (N(d + s_i) - N(d)) + cp (F - K) N(cp d)], each difference of N from a series wherever one applies, and d
    // from sum_i F_i expm1(s_i x - s_i^2 / 2) = K - F. Until #659 it took cp D (sum_i F_i N(cp (d + s_i)) - K N(cp d)),
    // whose two terms each keep a rounding of the forward's size, up to 1.39e-7 of the price within two standard
    // deviations of the forward at 2^-26, and a d off by up to about QL_EPSILON / s
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date maturity = today + 365;
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);
    // relatively, m standard deviations from the forward: out of the money each of the form's two terms keeps about
    // m^2 QL_EPSILON of itself, its density's rounding, and the price is about m^2 times smaller than either
    const auto tolerance = [](Real m) -> Real
    {
        const Real w = 1.0 + m * m;
        return 6.0 * QL_EPSILON * w * w;
    };

    using Processes = std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>>;
    const auto makeProcesses =
        [&](const std::vector<Real>& spots, const std::vector<Volatility>& vols, Rate rate, Rate yield)
    {
        const Handle<YieldTermStructure> riskFreeRate(flatRate(today, rate, dc));
        Processes processes;
        for (Size i = 0; i < spots.size(); ++i)
            processes.push_back(ext::make_shared<BlackScholesMertonProcess>(
                Handle<Quote>(ext::make_shared<SimpleQuote>(spots[i])),
                Handle<YieldTermStructure>(flatRate(today, yield, dc)), riskFreeRate,
                Handle<BlackVolTermStructure>(flatVol(today, vols[i], dc))));
        return processes;
    };

    // Calls and puts struck within 8 QL_EPSILON of the forward F and at shift + f exp(m s), f = F - shift, inside the
    // factor 2 only (K / 2 <= F <= 2 K, or 2 K <= F <= K / 2 where both lie below 0), where the basket less shift is
    // lognormal of standard deviation s: each price against BlackCalculator on f and the strike less shift, to
    // tolerance(m), and never below the discounted intrinsic value beyond its rounding; d against Black's d2, from
    // log1p
    const auto check =
        [&](const Processes& processes, const Array& weights, Real shift, Real s, const std::vector<Real>& distances)
    {
        const detail::VectorBsmProcessExtractor extractor(processes);
        const DiscountFactor D = extractor.getInterestRateDf(maturity);
        const Array forwards = weights * extractor.getSpot() * extractor.getDividendYieldDf(maturity) / D;
        const Real forward = std::accumulate(forwards.begin(), forwards.end(), Real(0.0));
        const Real f = forward - shift;
        const auto engine = ext::make_shared<SingleFactorBsmBasketEngine>(processes);

        std::vector<std::pair<Real, Real>> strikes;
        for (int j = -8; j <= 8; ++j)
            strikes.emplace_back(shift + f * (1.0 + j * QL_EPSILON), 0.0);
        for (Real m : distances)
            strikes.emplace_back(shift + f * std::exp(m * s), m);

        for (const auto& [target, m] : strikes)
        {
            // where shift isn't 0, the nearest strike whose distance from it, Black's strike below, is exact
            const Real strike = (target - shift) + shift;
            if (!((0.5 * strike <= forward && forward <= 2.0 * strike) ||
                  (2.0 * strike <= forward && forward <= 0.5 * strike)))
                continue;
            for (Option::Type type : {Option::Call, Option::Put})
            {
                BOOST_TEST_CONTEXT(type << " struck " << m << " standard deviations and "
                                        << (strike - forward) / forward << " of the forward from it")
                {
                    const Real cp = (type == Option::Call) ? 1.0 : -1.0;
                    BasketOption option(ext::make_shared<AverageBasketPayoff>(
                                            ext::make_shared<PlainVanillaPayoff>(type, strike), weights),
                                        exercise);
                    option.setPricingEngine(engine);
                    const Real p = option.NPV();
                    BOOST_CHECK_GE(p, D * std::max(cp * (forward - strike), 0.0) * (1.0 - 4 * QL_EPSILON));
                    BOOST_CHECK_CLOSE_FRACTION(p, BlackCalculator(type, strike - shift, f, s, D).value(), tolerance(m));
                    const Real d2 = -(std::log1p((strike - forward) / f) + 0.5 * s * s) / s;
                    BOOST_CHECK_SMALL(option.result<Real>("d") - d2, 1.0e-11 * std::max(1.0, std::abs(d2)));
                }
            }
        }
    };

    // #634's baskets, every asset at one volatility
    const struct
    {
        std::vector<Real> spots;
        Array weights;
    } baskets[] = {{{100.0, 80.0}, Array({1.0, 1.0})},
                   {{100.0, 80.0}, Array({0.6, 0.4})},
                   {{100.0, 80.0, 60.0}, Array({1.0, 1.0, 1.0})},
                   {{100.0, 80.0, 60.0}, Array({0.6, 0.4, 0.3})}};
    for (const auto& basket : baskets)
    {
        for (Volatility vol : {0x1p-26, 1e-7, 1e-6, 1e-4, 1e-2, 0.06, 0.1, 0.12})
        {
            BOOST_TEST_CONTEXT("weights " << basket.weights << ", volatility " << vol)
            {
                check(makeProcesses(basket.spots, std::vector<Volatility>(basket.spots.size(), vol), 0.03, 0.01),
                      basket.weights, 0.0, vol, {-8.0, -4.0, -2.0, -0.5, 0.5, 2.0, 4.0, 8.0});
            }
        }
    }

    // A constant beside one asset, where the basket less the constant is lognormal, so that Black's formula on the
    // asset gives the price. The engine takes a difference of N from detail::normalDifferenceSeries only where s_i <
    // 2^-3 and |c_i s_i| <= log 2, c_i = d + s_i / 2: at a standard deviation of 1 its six terms are about 4e-10 of the
    // difference off, and twenty standard deviations out at 0.1, where c_i s_i is about 2, about 1.6e-10, which is many
    // times more of what is left of a put's value there
    BOOST_TEST_CONTEXT("a constant 90 and 10 at volatility 1")
    {
        check(makeProcesses({90.0, 10.0}, {0.0, 1.0}, 0.0, 0.0), Array({1.0, 1.0}), 90.0, 1.0, {-0.5, 0.5});
    }
    BOOST_TEST_CONTEXT("a constant 64 and 36 at volatility 0.1")
    {
        check(makeProcesses({64.0, 36.0}, {0.0, 0.1}, 0.0, 0.0), Array({1.0, 1.0}), 64.0, 0.1,
              {-20.0, -8.0, -2.0, 2.0, 8.0});
    }

    // An asset of 10 less a constant 15, whose forward, -5, and strikes lie below 0, the same against Black's formula
    // on the asset: the engine takes the factor 2 there as 2 K <= F <= K / 2
    for (Volatility vol : {1e-7, 1e-6, 1e-4, 1e-2, 0.1})
    {
        BOOST_TEST_CONTEXT("10 less a constant 15 at volatility " << vol)
        {
            check(makeProcesses({15.0, 10.0}, {0.0, vol}, 0.0, 0.0), Array({-1.0, 1.0}), -15.0, vol,
                  {-8.0, -4.0, -2.0, -0.5, 0.5, 2.0, 4.0, 8.0});
        }
    }
}

BOOST_AUTO_TEST_CASE(testSingleFactorBsmBasketEngineSpreadsOfSmallDeviations)
{
    BOOST_TEST_MESSAGE("Testing the single factor BSM basket engine on spreads of small standard deviations...");

    // Below a sum_i F_i s_i of 2^-10 of sum_i |F_i| the engine takes the form it takes near the forward at every
    // strike. Until #849, from 2^-26 up, it took a spread's d from sum_i a_i exp(s_i x) = K unless the strike lay
    // within a factor 2 of the forward. The spread's terms cancel in that sum: the engine ran out of evaluations on
    // some spreads, which ones depending on the build, and lost digits of the others' prices
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + 365);
    const Handle<YieldTermStructure> zeroRate(flatRate(today, 0.0, dc));

    // an option on the first asset less the second, whose volatility the engine takes as a negative one
    const auto spreadOption =
        [&](Option::Type type, Real strike, Real forward1, Volatility vol1, Real forward2, Volatility vol2)
    {
        const auto process = [&](Real forward, Volatility vol)
        {
            return ext::make_shared<GeneralizedBlackScholesProcess>(
                Handle<Quote>(ext::make_shared<SimpleQuote>(forward)), zeroRate, zeroRate,
                Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
        };
        const auto option =
            ext::make_shared<BasketOption>(ext::make_shared<AverageBasketPayoff>(
                                               ext::make_shared<PlainVanillaPayoff>(type, strike), Array({1.0, -1.0})),
                                           exercise);
        option->setPricingEngine(
            ext::make_shared<SingleFactorBsmBasketEngine>(std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>>{
                process(forward1, vol1), process(forward2, -vol2)}));
        return option;
    };

    // Strikes so many standard deviations from the forward that the option is worth its intrinsic value: CI's release
    // build refused the first four, and its non-default build the others
    const struct
    {
        Real forward1;
        Volatility vol1;
        Real forward2;
        Volatility vol2;
        Real strike;
    } spreads[] = {{143.78, 4.6e-8, 143.85, 6.2e-8, 0.78}, {67.49, 7.8e-8, 66.52, 1.0e-7, 0.39},
                   {104.67, 2.1e-8, 101.9, 1.9e-8, 1.11},  {139.35, 1.9e-7, 135.19, 1.7e-7, 1.47},
                   {110.88, 1.5e-7, 110.56, 1.8e-7, 1.01}, {143.9, 6.1e-8, 144.01, 6.5e-8, 0.27},
                   {140.29, 9.4e-8, 140.07, 6.0e-8, 0.76}, {106.44, 3.6e-8, 105.42, 2.8e-8, 0.5}};
    for (const auto& s : spreads)
    {
        for (Option::Type type : {Option::Call, Option::Put})
        {
            BOOST_TEST_CONTEXT(type << " struck at " << s.strike << " on " << s.forward1 << " less " << s.forward2)
            {
                const Real cp = (type == Option::Call) ? 1.0 : -1.0;
                const auto option = spreadOption(type, s.strike, s.forward1, s.vol1, s.forward2, s.vol2);
                BOOST_CHECK_NO_THROW(
                    BOOST_CHECK_EQUAL(option->NPV(), std::max(cp * (s.forward1 - s.forward2 - s.strike), 0.0)));
            }
        }
    }

    // Two assets of forward f and standard deviation s, struck at m times 2 f s, the standard deviation of their
    // difference, which is f exp(-s^2 / 2) (exp(s x) - exp(-s x)): so d is -asinh(K / (2 f exp(-s^2 / 2))) / s, and the
    // price D [f (N(d + s) - N(d - s)) - cp K N(cp d)], whose difference is 2 s n(d) (1 + s^2 (d^2 - 1) / 6 + s^4
    // (d^4 - 6 d^2 + 3) / 120) to QL_EPSILON. Out of the money its two terms are each about m^2 times the price, and
    // keep about m^2 QL_EPSILON of themselves
    const Real f = 572.33;
    const CumulativeNormalDistribution N;
    for (Real s : {0x1p-25, 1e-7, 1e-6, 1e-5, 1e-4, 9e-4})
    {
        for (Real m : {-8.0, -4.0, -2.0, -0.5, 0.5, 2.0, 4.0, 8.0})
        {
            const Real strike = m * 2.0 * f * s, d = -std::asinh(strike / (2.0 * f * std::exp(-0.5 * s * s))) / s;
            const Real ss = s * s, dd = d * d;
            const Real difference =
                2.0 * s * N.derivative(d) * (1.0 + ss * (dd - 1.0) / 6.0 + ss * ss * ((dd - 6.0) * dd + 3.0) / 120.0);
            for (Option::Type type : {Option::Call, Option::Put})
            {
                BOOST_TEST_CONTEXT(type << " struck at " << m << " standard deviations, each asset's " << s)
                {
                    const Real cp = (type == Option::Call) ? 1.0 : -1.0;
                    const auto option = spreadOption(type, strike, f, s, f, s);
                    const Real w = 1.0 + m * m;
                    BOOST_CHECK_CLOSE_FRACTION(option->NPV(), f * difference - cp * strike * N(cp * d),
                                               6.0 * QL_EPSILON * w * w);
                    BOOST_CHECK_CLOSE_FRACTION(option->result<Real>("d"), d, 1.0e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSingleFactorBsmBasketEngineStrikesAtOrBelowZero)
{
    BOOST_TEST_MESSAGE("Testing the single factor BSM basket engine on strikes at or below zero...");

    // A basket whose forwards are all positive never reaches a strike K at or below 0, so a call on it is worth
    // D (F - K) and a put 0 for sure, F the basket's forward and D the discount, with d +inf: so the engine prices
    // every strike out of the basket's reach (#644). It refused such a strike where every a_i = F_i exp(-s_i^2 / 2) is
    // positive, F_i each asset's forward and s_i its standard deviation, but priced it beside an asset whose forward,
    // and so a_i, is 0 (#665). Each option here takes its certain value, to the bit, in both of the engine's forms,
    // with and without such an asset.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date maturity = today + 365;
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);
    const Handle<YieldTermStructure> riskFreeRate(flatRate(today, 0.03, dc));

    using Processes = std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>>;
    const auto makeProcesses = [&](const std::vector<Real>& spots, const std::vector<Volatility>& vols)
    {
        Processes processes;
        for (Size i = 0; i < spots.size(); ++i)
            processes.push_back(ext::make_shared<BlackScholesMertonProcess>(
                Handle<Quote>(ext::make_shared<SimpleQuote>(spots[i])),
                Handle<YieldTermStructure>(flatRate(today, 0.01, dc)), riskFreeRate,
                Handle<BlackVolTermStructure>(flatVol(today, vols[i], dc))));
        return processes;
    };

    struct Basket
    {
        DiscountFactor discount;
        Real forward;
    };
    const auto basketOf = [&](const Processes& processes, const Array& weights) -> Basket
    {
        const detail::VectorBsmProcessExtractor extractor(processes);
        const DiscountFactor discount = extractor.getInterestRateDf(maturity);
        const Array forwards = weights * extractor.getSpot() * extractor.getDividendYieldDf(maturity) / discount;
        return {discount, std::accumulate(forwards.begin(), forwards.end(), Real(0.0))};
    };

    // the main form at 20 % and 30 %, and the form near the forward at 1e-12 and 1e-16, where sum_i F_i s_i is below
    // 2^-26 of the basket's size; beside a weightless asset at 50 % too
    using Vols = std::vector<Volatility>;
    for (const Vols& vols : {Vols{0.2, 0.3}, Vols{1e-12, 1e-16}})
    {
        for (bool beside : {false, true})
        {
            const Processes processes = beside ? makeProcesses({100.0, 80.0, 120.0}, {vols[0], vols[1], 0.5}) :
                                                 makeProcesses({100.0, 80.0}, vols);
            const Array weights = beside ? Array({1.0, 1.0, 0.0}) : Array({1.0, 1.0});
            const Basket basket = basketOf(processes, weights);
            const auto engine = ext::make_shared<SingleFactorBsmBasketEngine>(processes);
            for (Real strike : {0.0, -1e-300, -1.0, -100.0})
            {
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    BOOST_TEST_CONTEXT(type << " struck at " << strike << " on volatilities " << vols[0] << " and "
                                            << vols[1] << (beside ? ", beside a weightless asset" : ""))
                    {
                        const auto payoff = ext::make_shared<PlainVanillaPayoff>(type, strike);
                        BasketOption option(ext::make_shared<AverageBasketPayoff>(payoff, weights), exercise);
                        option.setPricingEngine(engine);
                        Real price = Null<Real>(), d = Null<Real>();
                        BOOST_CHECK_NO_THROW(price = option.NPV());
                        BOOST_CHECK_NO_THROW(d = option.result<Real>("d"));
                        BOOST_CHECK_EQUAL(price, basket.discount * (*payoff)(basket.forward));
                        BOOST_CHECK_EQUAL(d, std::numeric_limits<Real>::infinity());
                    }
                }
            }
        }
    }

    // ChoiBasketEngine prices each node's basket with this engine, so it refused such strikes too. With its control
    // variate its forwards' means are the forwards up to rounding, so an option takes its certain value up to rounding,
    // and an asset's forward delta is D times its weight for a call and 0 for a put.
    const Processes processes = makeProcesses({100.0, 80.0}, {0.2, 0.3});
    const Array weights({1.0, 0.5});
    const Basket basket = basketOf(processes, weights);
    Matrix rho(2, 2, 0.5);
    rho[0][0] = rho[1][1] = 1.0;
    const auto choi =
        ext::make_shared<ChoiBasketEngine>(processes, rho, 10.0, std::numeric_limits<Size>::max(), true, true);
    for (Real strike : {0.0, -1.0, -100.0})
    {
        for (Option::Type type : {Option::Call, Option::Put})
        {
            BOOST_TEST_CONTEXT(type << " struck at " << strike << " through ChoiBasketEngine")
            {
                const auto payoff = ext::make_shared<PlainVanillaPayoff>(type, strike);
                BasketOption option(ext::make_shared<AverageBasketPayoff>(payoff, weights), exercise);
                option.setPricingEngine(choi);
                Real price = Null<Real>();
                BOOST_CHECK_NO_THROW(price = option.NPV());
                BOOST_CHECK_SMALL(price - basket.discount * (*payoff)(basket.forward), 1e-13 * basket.forward);
                for (Size k = 0; k < weights.size(); ++k)
                {
                    Real delta = Null<Real>();
                    BOOST_CHECK_NO_THROW(delta = option.result<Real>("forwardDelta " + std::to_string(k)));
                    BOOST_CHECK_SMALL(delta - (type == Option::Call ? basket.discount * weights[k] : 0.0), 1e-13);
                }
            }
        }
    }

    // The solver still refuses such a strike on positive coefficients, whose sum never reaches it.
    for (Real strike : {0.0, -1.0})
        BOOST_CHECK_EXCEPTION(detail::SumExponentialsRootSolver({2.0, 3.0}, {0.2, 0.4}, strike).getRoot(), Error,
                              ExpectedErrorMessage("non-positive strikes only allowed for spread options"));
}

BOOST_AUTO_TEST_CASE(testSingleFactorBsmBasketEngineTermsOutOfRange)
{
    BOOST_TEST_MESSAGE("Testing the single factor BSM basket engine where its terms leave the solver's range...");

    // The engine takes d as -x, x the root of sum_i a_i exp(s_i x) = K, a_i = F_i exp(-s_i^2 / 2), F_i each asset's
    // forward and s_i its standard deviation. a_i is 0 from s_i of about 38.6, where the engine threw, and at the root
    // the exponential is K / a_i, which overflows from about 37.7 near the forward and from less at strikes far above
    // it, where the engine took d at the overflow. And the solver takes a value within about 8.7e-29 of 0 for 0, so on
    // a forward and a strike below that, or a strike of 0 between large standard deviations, d was the solver's guess,
    // 0, or wherever the search met such a value (#734).
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date maturity = today + 365;
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(maturity);

    using Processes = std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>>;
    const auto makeProcesses = [&](const std::vector<Volatility>& vols, Real spot = 100.0)
    {
        const Handle<YieldTermStructure> riskFreeRate(flatRate(today, 0.03, dc));
        Processes processes;
        for (Volatility vol : vols)
            processes.push_back(ext::make_shared<BlackScholesMertonProcess>(
                Handle<Quote>(ext::make_shared<SimpleQuote>(spot)),
                Handle<YieldTermStructure>(flatRate(today, 0.01, dc)), riskFreeRate,
                Handle<BlackVolTermStructure>(flatVol(today, vol, dc))));
        return processes;
    };
    const auto makeOption = [&](const Processes& processes, const Array& weights, Option::Type type, Real strike)
    {
        const auto option = ext::make_shared<BasketOption>(
            ext::make_shared<AverageBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(type, strike), weights),
            exercise);
        option->setPricingEngine(ext::make_shared<SingleFactorBsmBasketEngine>(processes));
        return option;
    };

    // each asset's forward as the engine takes it, and the discount
    const detail::VectorBsmProcessExtractor extractor(makeProcesses({0.2}));
    const DiscountFactor discount = extractor.getInterestRateDf(maturity);
    const Real forward = extractor.getSpot()[0] * extractor.getDividendYieldDf(maturity)[0] / discount;

    // One asset at s: Black's formula, and its d2 to the solver's tolerance on x, 1e4 QL_EPSILON, and rounding.
    for (Real s : {20.0, 30.0, 37.0, 38.0, 38.5, 39.0, 40.0, 100.0, 1e3, 1e8, 1e12, 1e100})
    {
        const Processes processes = makeProcesses({s});
        for (Real ratio : {1e-3, 1.0, 1e3, 1e100, 1e250})
        {
            for (Option::Type type : {Option::Call, Option::Put})
            {
                BOOST_TEST_CONTEXT(type << " struck at " << ratio << " times the forward, s " << s)
                {
                    const Real strike = forward * ratio;
                    const auto option = makeOption(processes, Array(1, 1.0), type, strike);
                    Real price = Null<Real>(), d = Null<Real>();
                    BOOST_CHECK_NO_THROW(price = option->NPV());
                    BOOST_CHECK_NO_THROW(d = option->result<Real>("d"));

                    const Real d2 = -std::log(ratio) / s - 0.5 * s;
                    BOOST_CHECK_SMALL(price - blackFormula(type, strike, forward, s, discount),
                                      8 * QL_EPSILON * (type == Option::Call ? forward : strike));
                    BOOST_CHECK_SMALL(d - d2, QL_EPSILON * (1e4 + 8.0 * std::abs(d2)));
                }
            }
        }
    }

    // An asset at s of 38 or 40 bought, or sold (at -s, as the engine takes a sold asset's), beside one at 20 % or
    // without volatility, each at the forward above. Wherever the root lies, N(d + s) is 1 and N(d - s) is 0 to every
    // digit, so a call is worth the call on the other asset alone, and where the asset at s is bought its discounted
    // forward more; a put follows by parity. The asset at s sets the root from strikes of about 50 times the forward
    // where it is bought, and below about 1/50 of it where it is sold; beside an asset without volatility, at any
    // strike the basket reaches, and where it doesn't, d is infinite.
    for (Volatility vol : {0.2, 0.0})
    {
        for (Real s : {38.0, 40.0, -38.0, -40.0})
        {
            const Real side = s > 0.0 ? 1.0 : -1.0;
            const Processes processes = makeProcesses({vol, s});
            const Array weights = {1.0, side};
            for (Real ratio : {-1.0, 0.0, 1e-12, 1e-3, 0.5, 2.0, 100.0, 1e4, 1e28})
            {
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    BOOST_TEST_CONTEXT(type << " struck at " << ratio << " times the forward, s " << vol << " and "
                                            << s)
                    {
                        const Real strike = forward * ratio;
                        const auto option = makeOption(processes, weights, type, strike);
                        Real price = Null<Real>(), d = Null<Real>();
                        BOOST_CHECK_NO_THROW(price = option->NPV());
                        BOOST_CHECK_NO_THROW(d = option->result<Real>("d"));

                        const Real alone = strike > 0.0 ? blackFormula(Option::Call, strike, forward, vol, discount) :
                                                          discount * (forward - strike);
                        const Real call = alone + discount * std::max(side * forward, 0.0);
                        const Real expected =
                            type == Option::Call ? call : call - discount * (forward + side * forward - strike);
                        BOOST_CHECK_SMALL(price - expected, 8 * QL_EPSILON * (2.0 * forward + std::abs(strike)));

                        if (side > 0.0 ? strike <= (vol == 0.0 ? forward : 0.0) : vol == 0.0 && strike >= forward)
                        {
                            BOOST_CHECK_EQUAL(d, side * std::numeric_limits<Real>::infinity());
                        }
                        else
                        {
                            // the terms at -d, whose sum is the strike up to |s| times the solver's tolerance
                            const Real other = forward * std::exp(-vol * (d + 0.5 * vol));
                            const Real large = side * forward * std::exp(-s * (d + 0.5 * s));
                            BOOST_CHECK_SMALL(other + large - strike, 1e-9 * (other + std::abs(large)));
                        }
                    }
                }
            }
        }
    }

    // The forward and the strike in units of a power of two, in which Black's formula is the same to the bit.
    for (int exponent : {-85, -100, -300})
    {
        const Real unit = std::ldexp(1.0, exponent);
        for (Real s : {0.2, 0.5, 1.0})
        {
            const Processes processes = makeProcesses({s}, 100.0 * unit);
            for (Real ratio : {0.25, 0.45, 2.1, 4.0})
            {
                for (Option::Type type : {Option::Call, Option::Put})
                {
                    BOOST_TEST_CONTEXT(type << " struck at " << ratio << " times the forward in units of 2^" << exponent
                                            << ", s " << s)
                    {
                        const Real strike = forward * ratio;
                        const auto option = makeOption(processes, Array(1, 1.0), type, strike * unit);
                        Real price = Null<Real>(), d = Null<Real>();
                        BOOST_CHECK_NO_THROW(price = option->NPV());
                        BOOST_CHECK_NO_THROW(d = option->result<Real>("d"));
                        BOOST_CHECK_SMALL(price / unit - blackFormula(type, strike, forward, s, discount),
                                          8 * QL_EPSILON * (forward + strike));
                        const Real d2 = -std::log(ratio) / s - 0.5 * s;
                        BOOST_CHECK_SMALL(d - d2, QL_EPSILON * (1e4 + 8.0 * std::abs(d2)));
                    }
                }
            }
        }
    }

    // An asset less 0.6 of another struck at 0, whose terms cross where both are below 1e-29: a call is worth the first
    // asset's discounted forward and a put the second's, to every digit, and -d is where the two terms cross.
    for (const auto& [s1, s2] : {std::pair<Real, Real>{12.0, 13.0}, {5.0, 30.0}, {30.0, 23.0}})
    {
        const Processes processes = makeProcesses({s1, -s2});
        for (Option::Type type : {Option::Call, Option::Put})
        {
            BOOST_TEST_CONTEXT(type << " struck at 0, s " << s1 << " and " << -s2)
            {
                const auto option = makeOption(processes, {1.0, -0.6}, type, 0.0);
                Real price = Null<Real>(), d = Null<Real>();
                BOOST_CHECK_NO_THROW(price = option->NPV());
                BOOST_CHECK_NO_THROW(d = option->result<Real>("d"));
                BOOST_CHECK_SMALL(price - discount * forward * (type == Option::Call ? 1.0 : 0.6),
                                  8 * QL_EPSILON * forward);
                const Real crossing = std::log(0.6) / (s1 + s2) + 0.5 * (s1 - s2);
                BOOST_CHECK_SMALL(d + crossing, QL_EPSILON * (1e4 + 8.0 * std::abs(crossing)));
            }
        }
    }

    // The engine refuses a sold asset at a positive standard deviation, at any size of it: from about 38.6 it had
    // priced one, a call at -91.
    for (Volatility vol : {0.3, 30.0, 40.0, 1e3})
    {
        const auto option = makeOption(makeProcesses({0.2, vol}), Array({1.0, -1.0}), Option::Call, forward);
        BOOST_CHECK_EXCEPTION(option->NPV(), Error, ExpectedErrorMessage("a*sig should not be negative"));
    }
}

BOOST_AUTO_TEST_CASE(testAccurateAmericanBasketOptions)
{
    BOOST_TEST_MESSAGE("Testing high precision American Options Pricing using multi-dim FDM...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(28, October, 2024);
    const Date maturity = today + Period(18, Months);

    const ext::shared_ptr<GeneralizedBlackScholesProcess> p = ext::make_shared<GeneralizedBlackScholesProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100)),
        Handle<YieldTermStructure>(
            ext::make_shared<ZeroCurve>(std::vector<Date>({today, today + Period(1, Months), today + Period(2, Years)}),
                                        std::vector<Real>({0.05, 0.075, 0.02}), dc, Calendar())),
        Handle<YieldTermStructure>(
            ext::make_shared<ZeroCurve>(std::vector<Date>({today, today + Period(3, Months), today + Period(2, Years)}),
                                        std::vector<Real>({0.15, 0.1, 0.2}), dc)),
        Handle<BlackVolTermStructure>(flatVol(today, 0.25, dc)));

    const ext::shared_ptr<Exercise> exercise = ext::make_shared<AmericanExercise>(today, maturity);

    const ext::shared_ptr<PlainVanillaPayoff> payoff = ext::make_shared<PlainVanillaPayoff>(Option::Put, 120);

    VanillaOption vanillaOption(payoff, exercise);
    vanillaOption.setPricingEngine(ext::make_shared<FdBlackScholesVanillaEngine>(p, 200, 800));

    BasketOption basketOption(ext::make_shared<AverageBasketPayoff>(payoff, Array{1.}), exercise);
    basketOption.setPricingEngine(ext::make_shared<FdndimBlackScholesVanillaEngine>(
        std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>>({p}), Matrix({{1}}), 200, 800));

    const Real expected = vanillaOption.NPV();
    const Real calculated = basketOption.NPV();
    const Real diff = std::abs(expected - calculated);
    const Real tol = 0.02;
    if (diff > tol)
        BOOST_FAIL("failed to reproduce american vanilla option "
                   "price with multi-dim FDM engine"
                   << std::fixed << std::setprecision(8) << "\n    calculated:  " << calculated << "\n    expected:    "
                   << expected << "\n    diff:        " << diff << "\n    tolerance:   " << tol);
}

BOOST_AUTO_TEST_CASE(testNoDivByZeroOperatorSplitting)
{
    BOOST_TEST_MESSAGE("Testing division by zero issue for the Operator Splitting engine...");

    const DayCounter dc = Actual365Fixed();
    const Date today = Date(5, December, 2024);
    const Date maturity = today + Period(18, Months);

    const Handle<YieldTermStructure> zeroFlat(flatRate(today, Real(0), dc));

    const auto processGen = [&](Real spot, Volatility vol)
    {
        return ext::make_shared<GeneralizedBlackScholesProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(spot)),
                                                                zeroFlat, zeroFlat,
                                                                Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
    };

    BasketOption basketOption(
        ext::make_shared<SpreadBasketPayoff>(ext::make_shared<PlainVanillaPayoff>(Option::Put, Real(50))),
        ext::make_shared<EuropeanExercise>(maturity));

    const Real eps = 1e-5;


    const auto engineGen = [&](Volatility vol)
    {
        return ext::make_shared<OperatorSplittingSpreadEngine>(processGen(160, 0.25 * 3),
                                                               processGen(100, vol * 150.0 / 100.0), 1 / 3.0,
                                                               OperatorSplittingSpreadEngine::Second);
    };

    basketOption.setPricingEngine(engineGen(0.25 - eps));
    const Real lNpv = basketOption.NPV();

    basketOption.setPricingEngine(engineGen(0.25 + eps));
    const Real rNpv = basketOption.NPV();

    const Real expected = 0.5 * (rNpv + lNpv);

    basketOption.setPricingEngine(engineGen(0.25));
    const Real calculated = basketOption.NPV();

    const Real diff = std::abs(calculated - expected);
    const Real tol = 5e-8;
    if (std::isnan(calculated) || diff > tol)
        BOOST_FAIL("failed to reproduce spread option price with OperatorSplittingEngine"
                   << std::fixed << std::setprecision(8) << "\n    calculated:  " << calculated << "\n    expected:    "
                   << expected << "\n    diff:        " << diff << "\n    tolerance:   " << tol);
}


BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
