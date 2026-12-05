/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2013 Yue Tian
 Copyright (C) 2015 Thema Consulting SA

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
#include <ql/experimental/barrieroption/binomialdoublebarrierengine.hpp>
#include <ql/experimental/barrieroption/mcdoublebarrierengine.hpp>
#include <ql/experimental/barrieroption/suowangdoublebarrierengine.hpp>
#include <ql/experimental/barrieroption/vannavolgabarrierengine.hpp>
#include <ql/experimental/barrieroption/vannavolgadoublebarrierengine.hpp>
#include <ql/experimental/lattices/extendedbinomialtree.hpp>
#include <ql/instruments/barrieroption.hpp>
#include <ql/instruments/doublebarrieroption.hpp>
#include <ql/instruments/vanillaoption.hpp>
#include <ql/math/functional.hpp>
#include <ql/math/interpolations/bicubicsplineinterpolation.hpp>
#include <ql/models/equity/hestonmodel.hpp>
#include <ql/pricingengines/barrier/analyticdoublebarrierbinaryengine.hpp>
#include <ql/pricingengines/barrier/analyticdoublebarrierengine.hpp>
#include <ql/pricingengines/barrier/fdhestondoublebarrierengine.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/binomialengine.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancecurve.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancesurface.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/termstructures/yield/zerocurve.hpp>
#include <ql/time/calendars/nullcalendar.hpp>
#include <ql/time/calendars/target.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/timegrid.hpp>
#include <ql/utilities/dataformatters.hpp>
#include <functional>
#include <type_traits>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(DoubleBarrierOptionTests)

#undef REPORT_FAILURE
#define REPORT_FAILURE(greekName, barrierType, barrierlo, barrierhi, payoff, exercise, s, q, r, today, v, expected, \
                       calculated, error, tolerance)                                                                \
    BOOST_ERROR("\n"                                                                                                \
                << barrierType << " " << exerciseTypeToString(exercise) << " " << payoff->optionType()              \
                << " option with " << payoffTypeToString(payoff) << " payoff:\n"                                    \
                << "    underlying value: " << s << "\n"                                                            \
                << "    strike:           " << payoff->strike() << "\n"                                             \
                << "    barrier low:      " << barrierlo << "\n"                                                    \
                << "    barrier high:     " << barrierhi << "\n"                                                    \
                << "    dividend yield:   " << io::rate(q) << "\n"                                                  \
                << "    risk-free rate:   " << io::rate(r) << "\n"                                                  \
                << "    reference date:   " << today << "\n"                                                        \
                << "    maturity:         " << exercise->lastDate() << "\n"                                         \
                << "    volatility:       " << io::volatility(v) << "\n\n"                                          \
                << "    expected   " << greekName << ": " << expected << "\n"                                       \
                << "    calculated " << greekName << ": " << calculated << "\n"                                     \
                << "    error:            " << error << "\n"                                                        \
                << "    tolerance:        " << tolerance);

#undef REPORT_FAILURE_VANNAVOLGA
#define REPORT_FAILURE_VANNAVOLGA(greekName, barrierType, barrier1, barrier2, rebate, payoff, exercise, s, q, r, \
                                  today, vol25Put, atmVol, vol25Call, v, expected, calculated, error, tolerance) \
    BOOST_ERROR("\n"                                                                                             \
                << "Double Barrier Option " << barrierType << " " << exerciseTypeToString(exercise) << " "       \
                << payoff->optionType() << " option with " << payoffTypeToString(payoff) << " payoff:\n"         \
                << "    underlying value: " << s << "\n"                                                         \
                << "    strike:           " << payoff->strike() << "\n"                                          \
                << "    barrier1:         " << barrier1 << "\n"                                                  \
                << "    barrier2:         " << barrier2 << "\n"                                                  \
                << "    rebate:           " << rebate << "\n"                                                    \
                << "    dividend yield:   " << io::rate(q) << "\n"                                               \
                << "    risk-free rate:   " << io::rate(r) << "\n"                                               \
                << "    reference date:   " << today << "\n"                                                     \
                << "    maturity:         " << exercise->lastDate() << "\n"                                      \
                << "    25PutVol:         " << io::volatility(vol25Put) << "\n"                                  \
                << "    atmVol:           " << io::volatility(atmVol) << "\n"                                    \
                << "    25CallVol:        " << io::volatility(vol25Call) << "\n"                                 \
                << "    volatility:       " << io::volatility(v) << "\n\n"                                       \
                << "    expected   " << greekName << ": " << expected << "\n"                                    \
                << "    calculated " << greekName << ": " << calculated << "\n"                                  \
                << "    error:            " << error << "\n"                                                     \
                << "    tolerance:        " << tolerance);

#undef REPORT_FAILURE_DOUBLE_BARRIER_MC
#define REPORT_FAILURE_DOUBLE_BARRIER_MC(analytical, monteCarlo, diff) \
    BOOST_ERROR("\n"                                                   \
                << "Double Barrier Option "                            \
                << "Threshold exceeded: " << diff << "\n"              \
                << "Analytical: " << analytical << "\n"                \
                << "Monte Carlo: " << monteCarlo << "\n");

struct NewBarrierOptionData
{
    DoubleBarrier::Type barrierType;
    Real barrierlo;
    Real barrierhi;
    Option::Type type;
    Exercise::Type exType;
    Real strike;
    Real s;       // spot
    Rate q;       // dividend
    Rate r;       // risk-free rate
    Time t;       // time to maturity
    Volatility v; // volatility
    Real result;  // result
    Real tol;     // tolerance
};

struct DoubleBarrierFxOptionData
{
    DoubleBarrier::Type barrierType;
    Real barrier1;
    Real barrier2;
    Real rebate;
    Option::Type type;
    Real strike;
    Real s;               // spot
    Rate q;               // dividend
    Rate r;               // risk-free rate
    Time t;               // time to maturity
    Volatility vol25Put;  // 25 delta put vol
    Volatility volAtm;    // atm vol
    Volatility vol25Call; // 25 delta call vol
    Volatility v;         // volatility at strike
    Real result;          // result
    Real tol;             // tolerance
};

// The engines that price double knock-outs and knock-ins in closed form, which the cases below hold to the same values.
// Before #191 Suo and Wang's gave NaN at low and zero volatility and with many terms, priced knock-outs struck beyond
// the far barrier below zero, and left out images where the volatility is wide against the corridor.
std::vector<std::pair<std::string, ext::shared_ptr<PricingEngine>>>
analyticDoubleBarrierEngines(const ext::shared_ptr<GeneralizedBlackScholesProcess>& process, int series = 5)
{
    return {{"Ikeda-Kunitomo", ext::make_shared<AnalyticDoubleBarrierEngine>(process, series)},
            {"Suo-Wang", ext::make_shared<SuoWangDoubleBarrierEngine>(process, series)}};
}


BOOST_AUTO_TEST_CASE(testEuropeanHaugValues)
{

    BOOST_TEST_MESSAGE("Testing double barrier european options against Haug's values...");

    Exercise::Type european = Exercise::European;
    NewBarrierOptionData values[] = {
        /* The data below are from
          "The complete guide to option pricing formulas 2nd Ed",E.G. Haug, McGraw-Hill, p.156 and following.

          Note:
          The book uses b instead of q (q=r-b)
        */
        //           BarrierType, barr.lo,  barr.hi,         type, exercise,strk,     s,   q,   r,    t,    v,  result,
        //           tol
        {DoubleBarrier::KnockOut, 50.0, 150.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 4.3515,
         1.0e-4},
        {DoubleBarrier::KnockOut, 50.0, 150.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 6.1644,
         1.0e-4},
        {DoubleBarrier::KnockOut, 50.0, 150.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 7.0373,
         1.0e-4},
        {DoubleBarrier::KnockOut, 50.0, 150.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 6.9853,
         1.0e-4},
        {DoubleBarrier::KnockOut, 50.0, 150.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 7.9336,
         1.0e-4},
        {DoubleBarrier::KnockOut, 50.0, 150.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 6.5088,
         1.0e-4},

        {DoubleBarrier::KnockOut, 60.0, 140.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 4.3505,
         1.0e-4},
        {DoubleBarrier::KnockOut, 60.0, 140.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 5.8500,
         1.0e-4},
        {DoubleBarrier::KnockOut, 60.0, 140.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 5.7726,
         1.0e-4},
        {DoubleBarrier::KnockOut, 60.0, 140.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 6.8082,
         1.0e-4},
        {DoubleBarrier::KnockOut, 60.0, 140.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 6.3383,
         1.0e-4},
        {DoubleBarrier::KnockOut, 60.0, 140.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 4.3841,
         1.0e-4},

        {DoubleBarrier::KnockOut, 70.0, 130.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 4.3139,
         1.0e-4},
        {DoubleBarrier::KnockOut, 70.0, 130.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 4.8293,
         1.0e-4},
        {DoubleBarrier::KnockOut, 70.0, 130.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 3.7765,
         1.0e-4},
        {DoubleBarrier::KnockOut, 70.0, 130.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 5.9697,
         1.0e-4},
        {DoubleBarrier::KnockOut, 70.0, 130.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 4.0004,
         1.0e-4},
        {DoubleBarrier::KnockOut, 70.0, 130.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 2.2563,
         1.0e-4},

        {DoubleBarrier::KnockOut, 80.0, 120.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 3.7516,
         1.0e-4},
        {DoubleBarrier::KnockOut, 80.0, 120.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 2.6387,
         1.0e-4},
        {DoubleBarrier::KnockOut, 80.0, 120.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 1.4903,
         1.0e-4},
        {DoubleBarrier::KnockOut, 80.0, 120.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 3.5805,
         1.0e-4},
        {DoubleBarrier::KnockOut, 80.0, 120.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 1.5098,
         1.0e-4},
        {DoubleBarrier::KnockOut, 80.0, 120.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 0.5635,
         1.0e-4},

        {DoubleBarrier::KnockOut, 90.0, 110.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 1.2055,
         1.0e-4},
        {DoubleBarrier::KnockOut, 90.0, 110.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 0.3098,
         1.0e-4},
        {DoubleBarrier::KnockOut, 90.0, 110.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 0.0477,
         1.0e-4},
        {DoubleBarrier::KnockOut, 90.0, 110.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 0.5537,
         1.0e-4},
        {DoubleBarrier::KnockOut, 90.0, 110.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 0.0441,
         1.0e-4},
        {DoubleBarrier::KnockOut, 90.0, 110.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 0.0011,
         1.0e-4},

        //           BarrierType, barr.lo,  barr.hi,         type, exercise,strk,     s,   q,   r,    t,    v,  result,
        //           tol
        {DoubleBarrier::KnockOut, 50.0, 150.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 1.8825, 1.0e-4},
        {DoubleBarrier::KnockOut, 50.0, 150.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 3.7855, 1.0e-4},
        {DoubleBarrier::KnockOut, 50.0, 150.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 5.7191, 1.0e-4},
        {DoubleBarrier::KnockOut, 50.0, 150.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 2.1374, 1.0e-4},
        {DoubleBarrier::KnockOut, 50.0, 150.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 4.7033, 1.0e-4},
        {DoubleBarrier::KnockOut, 50.0, 150.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 7.1683, 1.0e-4},

        {DoubleBarrier::KnockOut, 60.0, 140.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 1.8825, 1.0e-4},
        {DoubleBarrier::KnockOut, 60.0, 140.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 3.7845, 1.0e-4},
        {DoubleBarrier::KnockOut, 60.0, 140.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 5.6060, 1.0e-4},
        {DoubleBarrier::KnockOut, 60.0, 140.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 2.1374, 1.0e-4},
        {DoubleBarrier::KnockOut, 60.0, 140.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 4.6236, 1.0e-4},
        {DoubleBarrier::KnockOut, 60.0, 140.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 6.1062, 1.0e-4},

        {DoubleBarrier::KnockOut, 70.0, 130.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 1.8825, 1.0e-4},
        {DoubleBarrier::KnockOut, 70.0, 130.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 3.7014, 1.0e-4},
        {DoubleBarrier::KnockOut, 70.0, 130.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 4.6472, 1.0e-4},
        {DoubleBarrier::KnockOut, 70.0, 130.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 2.1325, 1.0e-4},
        {DoubleBarrier::KnockOut, 70.0, 130.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 3.8944, 1.0e-4},
        {DoubleBarrier::KnockOut, 70.0, 130.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 3.5868, 1.0e-4},

        {DoubleBarrier::KnockOut, 80.0, 120.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 1.8600, 1.0e-4},
        {DoubleBarrier::KnockOut, 80.0, 120.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 2.6866, 1.0e-4},
        {DoubleBarrier::KnockOut, 80.0, 120.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 2.0719, 1.0e-4},
        {DoubleBarrier::KnockOut, 80.0, 120.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 1.8883, 1.0e-4},
        {DoubleBarrier::KnockOut, 80.0, 120.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 1.7851, 1.0e-4},
        {DoubleBarrier::KnockOut, 80.0, 120.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 0.8244, 1.0e-4},

        {DoubleBarrier::KnockOut, 90.0, 110.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 0.9473, 1.0e-4},
        {DoubleBarrier::KnockOut, 90.0, 110.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 0.3449, 1.0e-4},
        {DoubleBarrier::KnockOut, 90.0, 110.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 0.0578, 1.0e-4},
        {DoubleBarrier::KnockOut, 90.0, 110.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 0.4555, 1.0e-4},
        {DoubleBarrier::KnockOut, 90.0, 110.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 0.0491, 1.0e-4},
        {DoubleBarrier::KnockOut, 90.0, 110.0, Option::Put, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 0.0013, 1.0e-4},

        //           BarrierType, barr.lo,  barr.hi,         type,  strk,     s,   q,   r,    t,    v,  result, tol
        {DoubleBarrier::KnockIn, 50.0, 150.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 0.0000, 1.0e-4},
        {DoubleBarrier::KnockIn, 50.0, 150.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 0.0900, 1.0e-4},
        {DoubleBarrier::KnockIn, 50.0, 150.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 1.1537, 1.0e-4},
        {DoubleBarrier::KnockIn, 50.0, 150.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 0.0292, 1.0e-4},
        {DoubleBarrier::KnockIn, 50.0, 150.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 1.6487, 1.0e-4},
        {DoubleBarrier::KnockIn, 50.0, 150.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 5.7321, 1.0e-4},

        {DoubleBarrier::KnockIn, 60.0, 140.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 0.0010, 1.0e-4},
        {DoubleBarrier::KnockIn, 60.0, 140.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 0.4045, 1.0e-4},
        {DoubleBarrier::KnockIn, 60.0, 140.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 2.4184, 1.0e-4},
        {DoubleBarrier::KnockIn, 60.0, 140.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 0.2062, 1.0e-4},
        {DoubleBarrier::KnockIn, 60.0, 140.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 3.2439, 1.0e-4},
        {DoubleBarrier::KnockIn, 60.0, 140.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 7.8569, 1.0e-4},

        {DoubleBarrier::KnockIn, 70.0, 130.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 0.0376, 1.0e-4},
        {DoubleBarrier::KnockIn, 70.0, 130.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 1.4252, 1.0e-4},
        {DoubleBarrier::KnockIn, 70.0, 130.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 4.4145, 1.0e-4},
        {DoubleBarrier::KnockIn, 70.0, 130.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 1.0447, 1.0e-4},
        {DoubleBarrier::KnockIn, 70.0, 130.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 5.5818, 1.0e-4},
        {DoubleBarrier::KnockIn, 70.0, 130.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 9.9846, 1.0e-4},

        {DoubleBarrier::KnockIn, 80.0, 120.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 0.5999, 1.0e-4},
        {DoubleBarrier::KnockIn, 80.0, 120.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 3.6158, 1.0e-4},
        {DoubleBarrier::KnockIn, 80.0, 120.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 6.7007, 1.0e-4},
        {DoubleBarrier::KnockIn, 80.0, 120.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 3.4340, 1.0e-4},
        {DoubleBarrier::KnockIn, 80.0, 120.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 8.0724, 1.0e-4},
        {DoubleBarrier::KnockIn, 80.0, 120.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 11.6774,
         1.0e-4},

        {DoubleBarrier::KnockIn, 90.0, 110.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.15, 3.1460, 1.0e-4},
        {DoubleBarrier::KnockIn, 90.0, 110.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.25, 5.9447, 1.0e-4},
        {DoubleBarrier::KnockIn, 90.0, 110.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.25, 0.35, 8.1432, 1.0e-4},
        {DoubleBarrier::KnockIn, 90.0, 110.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.15, 6.4608, 1.0e-4},
        {DoubleBarrier::KnockIn, 90.0, 110.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.25, 9.5382, 1.0e-4},
        {DoubleBarrier::KnockIn, 90.0, 110.0, Option::Call, european, 100, 100.0, 0.0, 0.1, 0.50, 0.35, 12.2398,
         1.0e-4},

    };

    DayCounter dc = Actual360();
    Date today = Date::todaysDate();

    ext::shared_ptr<SimpleQuote> spot(new SimpleQuote(0.0));
    ext::shared_ptr<SimpleQuote> qRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate(new SimpleQuote(0.0));
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol(new SimpleQuote(0.0));
    ext::shared_ptr<BlackVolTermStructure> volTS = flatVol(today, vol, dc);

    for (auto& value : values)
    {
        Date exDate = today + timeToDays(value.t);
        ext::shared_ptr<Exercise> exercise(new EuropeanExercise(exDate));

        spot->setValue(value.s);
        qRate->setValue(value.q);
        rRate->setValue(value.r);
        vol->setValue(value.v);

        ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(value.type, value.strike));

        ext::shared_ptr<BlackScholesMertonProcess> stochProcess(
            new BlackScholesMertonProcess(Handle<Quote>(spot), Handle<YieldTermStructure>(qTS),
                                          Handle<YieldTermStructure>(rTS), Handle<BlackVolTermStructure>(volTS)));

        DoubleBarrierOption opt(value.barrierType, value.barrierlo, value.barrierhi,
                                0, // no rebate
                                payoff, exercise);

        // Ikeda/Kunitomo engine
        ext::shared_ptr<PricingEngine> engine(new AnalyticDoubleBarrierEngine(stochProcess));
        opt.setPricingEngine(engine);

        Real calculated = opt.NPV();
        Real expected = value.result;
        Real error = std::fabs(calculated - expected);
        if (error > value.tol)
        {
            REPORT_FAILURE("Ikeda/Kunitomo value", value.barrierType, value.barrierlo, value.barrierhi, payoff,
                           exercise, value.s, value.q, value.r, today, value.v, expected, calculated, error, value.tol);
        }

        // Wulin Suo/Yong Wang engine
        engine = ext::shared_ptr<PricingEngine>(new SuoWangDoubleBarrierEngine(stochProcess));
        opt.setPricingEngine(engine);

        calculated = opt.NPV();
        expected = value.result;
        error = std::fabs(calculated - expected);
        if (error > value.tol)
        {
            REPORT_FAILURE("Wulin/Yong value", value.barrierType, value.barrierlo, value.barrierhi, payoff, exercise,
                           value.s, value.q, value.r, today, value.v, expected, calculated, error, value.tol);
        }

        engine = ext::shared_ptr<PricingEngine>(
            new BinomialDoubleBarrierEngine<CoxRossRubinstein, DiscretizedDoubleBarrierOption>(stochProcess, 300));
        opt.setPricingEngine(engine);
        calculated = opt.NPV();
        expected = value.result;
        error = std::fabs(calculated - expected);
        double tol = 0.28;
        if (error > tol)
        {
            REPORT_FAILURE("Binomial value", value.barrierType, value.barrierlo, value.barrierhi, payoff, exercise,
                           value.s, value.q, value.r, today, value.v, expected, calculated, error, tol);
        }

        engine = ext::shared_ptr<PricingEngine>(
            new BinomialDoubleBarrierEngine<CoxRossRubinstein, DiscretizedDermanKaniDoubleBarrierOption>(stochProcess,
                                                                                                         300));
        opt.setPricingEngine(engine);
        calculated = opt.NPV();
        expected = value.result;
        error = std::fabs(calculated - expected);
        tol = 0.033; // error one order of magnitude lower than plain binomial
        if (error > tol)
        {
            REPORT_FAILURE("Binomial (Derman) value", value.barrierType, value.barrierlo, value.barrierhi, payoff,
                           exercise, value.s, value.q, value.r, today, value.v, expected, calculated, error, tol);
        }

        if (value.barrierType == DoubleBarrier::KnockOut)
        {
            engine = ext::make_shared<FdHestonDoubleBarrierEngine>(
                ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(
                    Handle<YieldTermStructure>(rTS), Handle<YieldTermStructure>(qTS), Handle<Quote>(spot),
                    squared(vol->value()), 1.0, squared(vol->value()), 0.001, 0.0)),
                251, 76, 3);

            opt.setPricingEngine(engine);
            calculated = opt.NPV();
            expected = value.result;
            error = std::fabs(calculated - expected);

            tol = 0.025; // error one order of magnitude lower than plain binomial
            if (error > tol)
            {
                REPORT_FAILURE("Heston value", value.barrierType, value.barrierlo, value.barrierhi, payoff, exercise,
                               value.s, value.q, value.r, today, value.v, expected, calculated, error, tol);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testVannaVolgaDoubleBarrierValues)
{
    BOOST_TEST_MESSAGE("Testing double-barrier FX options against Vanna/Volga values...");

    DoubleBarrierFxOptionData values[] = {

        //            BarrierType, barr.1, barr.2, rebate,         type,    strike,          s,         q,         r, t,
        //            vol25Put,    volAtm,vol25Call,      vol,    result,   tol

        // The values are the engine's own, to five decimals.  Five moved when its smile took the forward
        // rather than the spot (#212), each by lambda times the change in the vanilla at the strike: the
        // knock-outs at 1.13321, the one-year put at 1.46047, and the two-year call at 1.06145 and put at
        // 1.56345, which were 0.14413, 0.00017, 0.11103, 0.19981 and 0.17704.  When the adjustment and the
        // vanilla given to it were timed to the exercise date rather than to t on these Actual360 curves,
        // 5 or 10 days short of it (#211), all but the two at 0 moved, by up to 8.2e-6, and three past
        // their fifth decimal: the one-year call at 1.31179 and put at 1.22687, and the two-year put at
        // 1.56345, which were 0.02710, 0.00353 and 0.17703.  When the barrier option's variance came to run
        // on the volatility's Actual365Fixed rather than over these curves' time to the exercise date,
        // 365/360 of it, with the foreign rate per year of the latter (#468), all but the two at 0 moved,
        // by up to 1.1e-3, fourteen past their fifth decimal, to the values the engine gave and gives on
        // Actual365Fixed curves that discount alike.

        {DoubleBarrier::KnockOut, 1.1, 1.5, 0.0, Option::Call, 1.13321, 1.30265, 0.0003541, 0.0033871, 1.0, 0.10087,
         0.08925, 0.08463, 0.11638, 0.14496, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.1, 1.5, 0.0, Option::Call, 1.22687, 1.30265, 0.0003541, 0.0033871, 1.0, 0.10087,
         0.08925, 0.08463, 0.10088, 0.07497, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.1, 1.5, 0.0, Option::Call, 1.31179, 1.30265, 0.0003541, 0.0033871, 1.0, 0.10087,
         0.08925, 0.08463, 0.08925, 0.02722, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.1, 1.5, 0.0, Option::Call, 1.38843, 1.30265, 0.0003541, 0.0033871, 1.0, 0.10087,
         0.08925, 0.08463, 0.08463, 0.00570, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.1, 1.5, 0.0, Option::Call, 1.46047, 1.30265, 0.0003541, 0.0033871, 1.0, 0.10087,
         0.08925, 0.08463, 0.08412, 0.00013, 1.0e-4},

        {DoubleBarrier::KnockOut, 1.1, 1.5, 0.0, Option::Put, 1.13321, 1.30265, 0.0003541, 0.0033871, 1.0, 0.10087,
         0.08925, 0.08463, 0.11638, 0.00021, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.1, 1.5, 0.0, Option::Put, 1.22687, 1.30265, 0.0003541, 0.0033871, 1.0, 0.10087,
         0.08925, 0.08463, 0.10088, 0.00352, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.1, 1.5, 0.0, Option::Put, 1.31179, 1.30265, 0.0003541, 0.0033871, 1.0, 0.10087,
         0.08925, 0.08463, 0.08925, 0.02221, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.1, 1.5, 0.0, Option::Put, 1.38843, 1.30265, 0.0003541, 0.0033871, 1.0, 0.10087,
         0.08925, 0.08463, 0.08463, 0.06067, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.1, 1.5, 0.0, Option::Put, 1.46047, 1.30265, 0.0003541, 0.0033871, 1.0, 0.10087,
         0.08925, 0.08463, 0.08412, 0.11147, 1.0e-4},

        {DoubleBarrier::KnockOut, 1.0, 1.6, 0.0, Option::Call, 1.06145, 1.30265, 0.0009418, 0.0039788, 2.0, 0.10891,
         0.09525, 0.09197, 0.12511, 0.20098, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.0, 1.6, 0.0, Option::Call, 1.19545, 1.30265, 0.0009418, 0.0039788, 2.0, 0.10891,
         0.09525, 0.09197, 0.10890, 0.10444, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.0, 1.6, 0.0, Option::Call, 1.32238, 1.30265, 0.0009418, 0.0039788, 2.0, 0.10891,
         0.09525, 0.09197, 0.09444, 0.03568, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.0, 1.6, 0.0, Option::Call, 1.44298, 1.30265, 0.0009418, 0.0039788, 2.0, 0.10891,
         0.09525, 0.09197, 0.09197, 0.00634, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.0, 1.6, 0.0, Option::Call, 1.56345, 1.30265, 0.0009418, 0.0039788, 2.0, 0.10891,
         0.09525, 0.09197, 0.09261, 0.00000, 1.0e-4},

        {DoubleBarrier::KnockOut, 1.0, 1.6, 0.0, Option::Put, 1.06145, 1.30265, 0.0009418, 0.0039788, 2.0, 0.10891,
         0.09525, 0.09197, 0.12511, 0.00000, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.0, 1.6, 0.0, Option::Put, 1.19545, 1.30265, 0.0009418, 0.0039788, 2.0, 0.10891,
         0.09525, 0.09197, 0.10890, 0.00433, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.0, 1.6, 0.0, Option::Put, 1.32238, 1.30265, 0.0009418, 0.0039788, 2.0, 0.10891,
         0.09525, 0.09197, 0.09444, 0.03175, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.0, 1.6, 0.0, Option::Put, 1.44298, 1.30265, 0.0009418, 0.0039788, 2.0, 0.10891,
         0.09525, 0.09197, 0.09197, 0.09379, 1.0e-4},
        {DoubleBarrier::KnockOut, 1.0, 1.6, 0.0, Option::Put, 1.56345, 1.30265, 0.0009418, 0.0039788, 2.0, 0.10891,
         0.09525, 0.09197, 0.09261, 0.17779, 1.0e-4}

    };

    DayCounter dc = Actual360();
    Date today(05, Mar, 2013);
    Settings::instance().evaluationDate() = today;

    ext::shared_ptr<SimpleQuote> spot = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<SimpleQuote> qRate = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<YieldTermStructure> qTS = flatRate(today, qRate, dc);
    ext::shared_ptr<SimpleQuote> rRate = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<YieldTermStructure> rTS = flatRate(today, rRate, dc);
    ext::shared_ptr<SimpleQuote> vol25Put = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<SimpleQuote> volAtm = ext::make_shared<SimpleQuote>(0.0);
    ext::shared_ptr<SimpleQuote> vol25Call = ext::make_shared<SimpleQuote>(0.0);

    for (auto& value : values)
    {

        for (Size j = 0; j <= 1; j++)
        {

            auto barrierType = static_cast<DoubleBarrier::Type>(j);

            spot->setValue(value.s);
            qRate->setValue(value.q);
            rRate->setValue(value.r);
            vol25Put->setValue(value.vol25Put);
            volAtm->setValue(value.volAtm);
            vol25Call->setValue(value.vol25Call);

            ext::shared_ptr<StrikedTypePayoff> payoff = ext::make_shared<PlainVanillaPayoff>(value.type, value.strike);

            Date exDate = today + timeToDays(value.t, 365);
            ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(exDate);

            Handle<DeltaVolQuote> volAtmQuote = Handle<DeltaVolQuote>(ext::make_shared<DeltaVolQuote>(
                Handle<Quote>(volAtm), DeltaVolQuote::Fwd, value.t, DeltaVolQuote::AtmDeltaNeutral));

            // always delta neutral atm
            Handle<DeltaVolQuote> vol25PutQuote(Handle<DeltaVolQuote>(
                ext::make_shared<DeltaVolQuote>(-0.25, Handle<Quote>(vol25Put), value.t, DeltaVolQuote::Fwd)));

            Handle<DeltaVolQuote> vol25CallQuote(Handle<DeltaVolQuote>(
                ext::make_shared<DeltaVolQuote>(0.25, Handle<Quote>(vol25Call), value.t, DeltaVolQuote::Fwd)));

            DoubleBarrierOption doubleBarrierOption(barrierType, value.barrier1, value.barrier2, value.rebate, payoff,
                                                    exercise);

            // The vanilla at the smile's volatility, to the exercise date: discounted to it, with its variance
            // over the volatility's time to it, t on Actual365Fixed.
            Real bsVanillaPrice =
                blackFormula(value.type, value.strike, spot->value() * qTS->discount(exDate) / rTS->discount(exDate),
                             value.v * sqrt(value.t), rTS->discount(exDate));
            ext::shared_ptr<PricingEngine> vannaVolgaEngine =
                ext::make_shared<VannaVolgaDoubleBarrierEngine<SuoWangDoubleBarrierEngine>>(
                    volAtmQuote, vol25PutQuote, vol25CallQuote, Handle<Quote>(spot), Handle<YieldTermStructure>(rTS),
                    Handle<YieldTermStructure>(qTS), true, bsVanillaPrice);
            doubleBarrierOption.setPricingEngine(vannaVolgaEngine);

            // Expected result for KO is given in array, for KI is evaluated as vanilla - KO
            Real expected = 0;
            if (barrierType == DoubleBarrier::KnockOut)
                expected = value.result;
            else if (barrierType == DoubleBarrier::KnockIn)
                expected = (bsVanillaPrice - value.result);

            Real calculated = doubleBarrierOption.NPV();
            Real error = std::fabs(calculated - expected);
            if (error > value.tol)
            {
                REPORT_FAILURE_VANNAVOLGA("value", barrierType, value.barrier1, value.barrier2, value.rebate, payoff,
                                          exercise, value.s, value.q, value.r, today, value.vol25Put, value.volAtm,
                                          value.vol25Call, value.v, expected, calculated, error, value.tol);
            }

            vannaVolgaEngine = ext::make_shared<VannaVolgaDoubleBarrierEngine<AnalyticDoubleBarrierEngine>>(
                volAtmQuote, vol25PutQuote, vol25CallQuote, Handle<Quote>(spot), Handle<YieldTermStructure>(rTS),
                Handle<YieldTermStructure>(qTS), true, bsVanillaPrice);
            doubleBarrierOption.setPricingEngine(vannaVolgaEngine);

            calculated = doubleBarrierOption.NPV();
            error = std::fabs(calculated - expected);
            Real maxtol = 5.0e-3; // different engines have somewhat different results
            if (error > maxtol)
            {
                REPORT_FAILURE_VANNAVOLGA("value", barrierType, value.barrier1, value.barrier2, value.rebate, payoff,
                                          exercise, value.s, value.q, value.r, today, value.vol25Put, value.volAtm,
                                          value.vol25Call, value.v, expected, calculated, error, value.tol);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testMonteCarloDoubleBarrierWithAnalytical, *precondition(if_speed(Fast)))
{
    BOOST_TEST_MESSAGE("Testing MC double-barrier options against analytical values...");

    Real tolerance = 0.01; // percentage difference between analytical and monte carlo values to be tolerated

    // set up dates
    Calendar calendar = TARGET();
    Date todaysDate(15, May, 1998);
    Date settlementDate(17, May, 1998);
    Settings::instance().evaluationDate() = todaysDate;

    // our options
    Option::Type type(Option::Put);
    Real underlying = 36;
    Real strike = 40;
    Spread dividendYield = 0.00;
    Rate riskFreeRate = 0.06;
    Volatility volatility = 0.20;
    Date maturity(17, May, 1999);
    DayCounter dayCounter = Actual365Fixed();

    std::vector<Date> exerciseDates;
    for (Integer i = 1; i <= 4; i++)
        exerciseDates.push_back(settlementDate + 3 * i * Months);

    ext::shared_ptr<Exercise> europeanExercise(new EuropeanExercise(maturity));

    Handle<Quote> underlyingH(ext::shared_ptr<Quote>(new SimpleQuote(underlying)));

    // bootstrap the yield/dividend/vol curves
    Handle<YieldTermStructure> flatTermStructure(
        ext::shared_ptr<YieldTermStructure>(new FlatForward(settlementDate, riskFreeRate, dayCounter)));
    Handle<YieldTermStructure> flatDividendTS(
        ext::shared_ptr<YieldTermStructure>(new FlatForward(settlementDate, dividendYield, dayCounter)));
    Handle<BlackVolTermStructure> flatVolTS(
        ext::shared_ptr<BlackVolTermStructure>(new BlackConstantVol(settlementDate, calendar, volatility, dayCounter)));
    ext::shared_ptr<StrikedTypePayoff> payoff(new PlainVanillaPayoff(type, strike));
    ext::shared_ptr<BlackScholesMertonProcess> bsmProcess(
        new BlackScholesMertonProcess(underlyingH, flatDividendTS, flatTermStructure, flatVolTS));

    Real barrierLow = underlying * 0.9;
    Real barrierHigh = underlying * 1.1;

    DoubleBarrierOption knockIndoubleBarrierOption(DoubleBarrier::KnockIn, barrierLow, barrierHigh, 0, payoff,
                                                   europeanExercise);

    ext::shared_ptr<PricingEngine> analyticdoublebarrierengine(new AnalyticDoubleBarrierEngine(bsmProcess));
    knockIndoubleBarrierOption.setPricingEngine(analyticdoublebarrierengine);
    Real analytical = knockIndoubleBarrierOption.NPV();

    ext::shared_ptr<PricingEngine> mcdoublebarrierengine;
    mcdoublebarrierengine = MakeMCDoubleBarrierEngine<PseudoRandom>(bsmProcess)
                                .withSteps(5000)
                                .withAntitheticVariate()
                                .withAbsoluteTolerance(0.5)
                                .withSeed(1);
    knockIndoubleBarrierOption.setPricingEngine(mcdoublebarrierengine);
    Real monteCarlo = knockIndoubleBarrierOption.NPV();

    Real percentageDiff = std::abs(analytical - monteCarlo) / analytical;

    if (percentageDiff > tolerance)
    {
        REPORT_FAILURE_DOUBLE_BARRIER_MC(analytical, monteCarlo, percentageDiff);
    }

    DoubleBarrierOption knockOutDoubleBarrierOption(DoubleBarrier::KnockOut, barrierLow, barrierHigh, 0, payoff,
                                                    europeanExercise);

    knockOutDoubleBarrierOption.setPricingEngine(analyticdoublebarrierengine);
    analytical = knockOutDoubleBarrierOption.NPV();

    tolerance = 0.01;

    mcdoublebarrierengine = MakeMCDoubleBarrierEngine<PseudoRandom>(bsmProcess)
                                .withSteps(5000)
                                .withAntitheticVariate()
                                .withAbsoluteTolerance(tolerance)
                                .withSeed(10);
    knockOutDoubleBarrierOption.setPricingEngine(mcdoublebarrierengine);
    monteCarlo = knockOutDoubleBarrierOption.NPV();

    Real diff = std::abs(analytical - monteCarlo);

    if (diff > tolerance)
    {
        REPORT_FAILURE_DOUBLE_BARRIER_MC(analytical, monteCarlo, diff);
    }
}

BOOST_AUTO_TEST_CASE(testBinomialExerciseAtMaturity)
{
    BOOST_TEST_MESSAGE("Testing a binomial American double barrier option's exercise at maturity...");

    const Date today(21, September, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Date maturity = today + 91;
    const Size steps = 51;

    // The last point of this grid rounds below the option's maturity.
    const Time T = dc.yearFraction(today, maturity);
    BOOST_REQUIRE(TimeGrid(T, steps).back() < T);

    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.15, dc)));
    auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, 85.0);
    auto europeanExercise = ext::make_shared<EuropeanExercise>(maturity);

    VanillaOption vanilla(payoff, europeanExercise);
    vanilla.setPricingEngine(ext::make_shared<BinomialVanillaEngine<CoxRossRubinstein>>(process, steps));

    // The tree's nodes are between 58 and 171, so these barriers are never hit.
    auto engine = ext::make_shared<BinomialDoubleBarrierEngine<CoxRossRubinstein, DiscretizedDoubleBarrierOption>>(
        process, steps);
    DoubleBarrierOption european(DoubleBarrier::KnockOut, 1.0, 1000.0, 0.0, payoff, europeanExercise);
    DoubleBarrierOption american(DoubleBarrier::KnockOut, 1.0, 1000.0, 0.0, payoff,
                                 ext::make_shared<AmericanExercise>(today, maturity));
    european.setPricingEngine(engine);
    american.setPricingEngine(engine);
    BOOST_CHECK_SMALL(european.NPV() - vanilla.NPV(), 1.0e-10);
    BOOST_CHECK_SMALL(american.NPV() - vanilla.NPV(), 1.0e-10);
}

BOOST_AUTO_TEST_CASE(testBinomialGreeksWithCoincidentNodes)
{
    BOOST_TEST_MESSAGE("Testing binomial double barrier Greeks when a tree collapses to one price...");

    const Date today(15, August, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    // The moves are too small to register, so all the nodes of a step round to one price.
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<BlackVolTermStructure>(flatVol(today, 1.0e-17, dc)));
    DoubleBarrierOption option(DoubleBarrier::KnockOut, 50.0, 200.0, 0.0,
                               ext::make_shared<PlainVanillaPayoff>(Option::Call, 20.0),
                               ext::make_shared<EuropeanExercise>(today + 365));
    option.setPricingEngine(
        ext::make_shared<BinomialDoubleBarrierEngine<CoxRossRubinstein, DiscretizedDoubleBarrierOption>>(process, 101));

    BOOST_CHECK_CLOSE(option.NPV(), 80.0, 1.0e-10);
    BOOST_CHECK_EXCEPTION(option.delta(), Error, ExpectedErrorMessage("delta not provided"));
    BOOST_CHECK_EXCEPTION(option.gamma(), Error, ExpectedErrorMessage("gamma not provided"));
}

BOOST_AUTO_TEST_CASE(testStrikesOutsideCorridor)
{
    BOOST_TEST_MESSAGE("Testing double-barrier options with strikes outside the corridor...");

    const Date today(1, January, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.04, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.08, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.25, dc)));
    const auto engine = ext::make_shared<AnalyticDoubleBarrierEngine>(process);
    const Real lower = 80.0, upper = 120.0;

    const struct
    {
        Option::Type type;
        Real strike;
        Integer days;
    } cases[] = {{Option::Call, 70.0, 365},  {Option::Call, 72.0, 182},  {Option::Put, 132.0, 182},
                 {Option::Put, 130.0, 365},  {Option::Call, 132.0, 365}, {Option::Put, 70.0, 365},
                 {Option::Call, 120.0, 365}, {Option::Put, 80.0, 365}};

    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.type << " at " << c.strike << ", " << c.days << " days")
        {
            const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + c.days);
            const auto payoff = ext::make_shared<PlainVanillaPayoff>(c.type, c.strike);

            Real expected = 0.0;
            if ((c.type == Option::Call && c.strike < lower) || (c.type == Option::Put && c.strike > upper))
            {
                // On survival, the terminal spot is inside the corridor, so a call struck below
                // it pays what one struck at the lower barrier does, plus a fixed amount.
                const Real boundary = c.type == Option::Call ? lower : upper;
                DoubleBarrierOption atBoundary(DoubleBarrier::KnockOut, lower, upper, 0.0,
                                               ext::make_shared<PlainVanillaPayoff>(c.type, boundary), exercise);
                atBoundary.setPricingEngine(engine);
                DoubleBarrierOption noTouch(DoubleBarrier::KnockOut, lower, upper, 0.0,
                                            ext::make_shared<CashOrNothingPayoff>(Option::Call, 0.0, 1.0), exercise);
                noTouch.setPricingEngine(ext::make_shared<AnalyticDoubleBarrierBinaryEngine>(process));
                expected = atBoundary.NPV() + std::fabs(c.strike - boundary) * noTouch.NPV();
            }

            VanillaOption vanilla(payoff, exercise);
            vanilla.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
            for (const auto& [name, e] : analyticDoubleBarrierEngines(process))
            {
                BOOST_TEST_CONTEXT(name)
                {
                    DoubleBarrierOption knockOut(DoubleBarrier::KnockOut, lower, upper, 0.0, payoff, exercise);
                    knockOut.setPricingEngine(e);
                    BOOST_CHECK_SMALL(knockOut.NPV() - expected, 1.0e-10);

                    DoubleBarrierOption knockIn(DoubleBarrier::KnockIn, lower, upper, 0.0, payoff, exercise);
                    knockIn.setPricingEngine(e);
                    BOOST_CHECK_SMALL(knockIn.NPV() - (vanilla.NPV() - expected), 1.0e-10);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testLowVolatility)
{
    BOOST_TEST_MESSAGE("Testing double-barrier options with low volatility...");

    const Date today(1, January, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + 365);
    for (auto type : {Option::Call, Option::Put})
    {
        BOOST_TEST_CONTEXT(type)
        {
            const Rate rate = type == Option::Call ? 0.05 : -0.05;
            const auto process =
                ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                                                            Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
                                                            Handle<YieldTermStructure>(flatRate(today, rate, dc)),
                                                            Handle<BlackVolTermStructure>(flatVol(today, 0.01, dc)));
            const auto payoff = ext::make_shared<PlainVanillaPayoff>(type, 100.0);
            VanillaOption vanilla(payoff, exercise);
            vanilla.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
            // The chance of touching a barrier is negligible at this volatility, so the vanilla is a reference.  A
            // series of 1 is the images n = -1 to 1 for Ikeda and Kunitomo's, and n = -1 and 0 for Suo and Wang's.
            for (const auto& [name, e] : analyticDoubleBarrierEngines(process, 1))
            {
                BOOST_TEST_CONTEXT(name)
                {
                    DoubleBarrierOption option(DoubleBarrier::KnockOut, 80.0, 120.0, 0.0, payoff, exercise);
                    option.setPricingEngine(e);
                    BOOST_CHECK_SMALL(option.NPV() - vanilla.NPV(), 1.0e-10);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testLowVolatilityDefaultSeries)
{
    BOOST_TEST_MESSAGE("Testing double-barrier options with low volatility and the default series...");

    const Date today(1, January, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + 365);

    // The expected knock-outs were computed at high precision, from the series and from
    // the eigenfunction expansion of a Brownian motion between absorbing barriers.
    const struct
    {
        Option::Type type;
        Real strike, lower, upper;
        Rate rate, yield;
        Volatility vol;
        Real expected;
    } cases[] = {{Option::Call, 100.0, 80.0, 120.0, 0.05, 0.0, 0.015, 4.877221511864799},
                 {Option::Call, 100.0, 80.0, 120.0, 0.05, 0.0, 0.01, 4.877057602069671},
                 {Option::Call, 100.0, 80.0, 120.0, 0.05, 0.0, 0.001, 4.877057549928599},
                 {Option::Put, 100.0, 80.0, 120.0, -0.05, 0.0, 0.015, 5.127282006046837},
                 {Option::Put, 100.0, 80.0, 120.0, -0.05, 0.0, 0.005, 5.127109637602404},
                 // strikes outside the corridor
                 {Option::Put, 125.0, 80.0, 120.0, -0.05, 0.0, 0.01, 31.40888704700301},
                 {Option::Call, 75.0, 80.0, 120.0, 0.05, 0.0, 0.01, 28.65779316244645},
                 // the forward, 105.13 or 95.12, within a few standard deviations of a barrier
                 {Option::Call, 100.0, 90.0, 106.0, 0.05, 0.0, 0.02, 2.159501345126396},
                 {Option::Call, 105.68, 90.0, 106.18, 0.05, 0.0, 0.02, 0.007076524762800735},
                 {Option::Call, 105.5, 90.0, 106.0, 0.05, 0.0, 0.02, 0.007165793285474151},
                 {Option::Call, 85.0, 90.0, 105.39, 0.05, 0.0, 0.005, 12.74427820748627},
                 {Option::Call, 85.0, 90.0, 105.2, 0.05, 0.0, 0.001, 14.38350500240597},
                 {Option::Put, 115.0, 95.0, 110.0, -0.05, 0.0, 0.01, 10.276478844482},
                 {Option::Put, 100.0, 95.05, 110.0, -0.05, 0.0, 0.001, 3.945584826693297},
                 {Option::Put, 100.0, 94.5, 110.0, -0.05, 0.0, 0.02, 2.078889037029212},
                 // the forward just outside the corridor
                 {Option::Call, 100.0, 95.0, 105.0, 0.05, 0.0, 0.01, 1.632298530490283},
                 // a carry that comes from the dividend yield
                 {Option::Call, 90.0, 80.0, 120.0, 0.03, 0.08, 0.01, 4.971536621664699},
                 {Option::Put, 100.0, 80.0, 120.0, 0.03, 0.08, 0.01, 4.73291876678731}};

    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.type << " at " << c.strike << ", corridor " << c.lower << "-" << c.upper << ", rate "
                                  << c.rate << ", yield " << c.yield << ", volatility " << c.vol)
        {
            const auto process =
                ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                                                            Handle<YieldTermStructure>(flatRate(today, c.yield, dc)),
                                                            Handle<YieldTermStructure>(flatRate(today, c.rate, dc)),
                                                            Handle<BlackVolTermStructure>(flatVol(today, c.vol, dc)));
            const auto payoff = ext::make_shared<PlainVanillaPayoff>(c.type, c.strike);
            VanillaOption vanilla(payoff, exercise);
            vanilla.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));

            for (const auto& [name, e] : analyticDoubleBarrierEngines(process))
            {
                BOOST_TEST_CONTEXT(name)
                {
                    DoubleBarrierOption knockOut(DoubleBarrier::KnockOut, c.lower, c.upper, 0.0, payoff, exercise);
                    knockOut.setPricingEngine(e);
                    BOOST_CHECK_SMALL(knockOut.NPV() - c.expected, 1.0e-10);

                    DoubleBarrierOption knockIn(DoubleBarrier::KnockIn, c.lower, c.upper, 0.0, payoff, exercise);
                    knockIn.setPricingEngine(e);
                    BOOST_CHECK_SMALL(knockIn.NPV() - (vanilla.NPV() - c.expected), 1.0e-10);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testZeroVolatility)
{
    BOOST_TEST_MESSAGE("Testing double-barrier options with zero volatility...");

    const Date today(1, January, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Real spot = 100.0;
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + 365);

    const struct
    {
        Option::Type type;
        Real strike, lower, upper;
        Rate rate, yield;
    } cases[] = {{Option::Call, 100.0, 80.0, 120.0, 0.05, 0.0}, {Option::Call, 100.0, 80.0, 105.0, 0.05, 0.0},
                 {Option::Put, 100.0, 80.0, 120.0, -0.05, 0.0}, {Option::Put, 100.0, 96.0, 120.0, -0.05, 0.0},
                 {Option::Put, 110.0, 80.0, 120.0, 0.05, 0.0},  {Option::Call, 130.0, 80.0, 120.0, 0.05, 0.0},
                 {Option::Call, 90.0, 80.0, 120.0, 0.03, 0.03}, {Option::Put, 105.0, 80.0, 120.0, 0.03, 0.03},
                 {Option::Put, 125.0, 80.0, 120.0, 0.03, 0.08}, {Option::Put, 125.0, 96.0, 120.0, 0.03, 0.08},
                 {Option::Call, 75.0, 80.0, 120.0, 0.08, 0.03}};

    // The last volatility goes through the series, and shows that the limit is reached.
    for (Volatility vol : {0.0, 1.0e-9, 1.0e-7})
    {
        for (const auto& c : cases)
        {
            BOOST_TEST_CONTEXT(c.type << " at " << c.strike << ", corridor " << c.lower << "-" << c.upper << ", rate "
                                      << c.rate << ", yield " << c.yield << ", volatility " << vol)
            {
                const auto process = ext::make_shared<BlackScholesMertonProcess>(
                    Handle<Quote>(ext::make_shared<SimpleQuote>(spot)),
                    Handle<YieldTermStructure>(flatRate(today, c.yield, dc)),
                    Handle<YieldTermStructure>(flatRate(today, c.rate, dc)),
                    Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
                const auto payoff = ext::make_shared<PlainVanillaPayoff>(c.type, c.strike);

                const Real forward = spot * std::exp(c.rate - c.yield);
                const Real atExpiry = std::exp(-c.rate) * (*payoff)(forward);
                const bool hit = forward <= c.lower || forward >= c.upper;

                for (const auto& [name, e] : analyticDoubleBarrierEngines(process))
                {
                    BOOST_TEST_CONTEXT(name)
                    {
                        DoubleBarrierOption knockOut(DoubleBarrier::KnockOut, c.lower, c.upper, 0.0, payoff, exercise);
                        knockOut.setPricingEngine(e);
                        BOOST_CHECK_SMALL(knockOut.NPV() - (hit ? 0.0 : atExpiry), 1.0e-10);

                        DoubleBarrierOption knockIn(DoubleBarrier::KnockIn, c.lower, c.upper, 0.0, payoff, exercise);
                        knockIn.setPricingEngine(e);
                        BOOST_CHECK_SMALL(knockIn.NPV() - (hit ? atExpiry : 0.0), 1.0e-10);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testManySeriesTerms)
{
    BOOST_TEST_MESSAGE("Testing double-barrier options with many terms of the series...");

    const Date today(1, January, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.2, dc)));
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + 365);

    const auto byDefault = analyticDoubleBarrierEngines(process);
    for (auto type : {Option::Call, Option::Put})
    {
        for (Size i = 0; i < byDefault.size(); ++i)
        {
            BOOST_TEST_CONTEXT(type << ", " << byDefault[i].first)
            {
                DoubleBarrierOption option(DoubleBarrier::KnockOut, 80.0, 120.0, 0.0,
                                           ext::make_shared<PlainVanillaPayoff>(type, 100.0), exercise);
                option.setPricingEngine(byDefault[i].second);
                const Real converged = option.NPV();
                BOOST_CHECK_GT(converged, 1.0);
                // The series has long converged, and powers of the barriers overflow on the way.
                for (int series : {20, 100, 1000})
                {
                    option.setPricingEngine(analyticDoubleBarrierEngines(process, series)[i].second);
                    BOOST_CHECK_SMALL(option.NPV() - converged, 1.0e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testVolatilityWideAgainstCorridor)
{
    BOOST_TEST_MESSAGE("Testing double-barrier options with a volatility wide against the corridor...");

    // The engine summed five images on each side whatever the volatility, and the ones it left out grow with
    // vol sqrt(T) / ln(U/L).  At three, a knock-out worth 5.8e-20 came out at 1.9e-4 (#188), and at 8.1e-4 from Suo
    // and Wang's ten (#191).
    const Date today(7, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();

    // The expected knock-outs were computed at 50 digits from the eigenfunction expansion of a Brownian motion between
    // absorbing barriers, and agree with the images summed to convergence.
    const struct
    {
        Option::Type type;
        Real strike, lower, upper;
        Rate rate, yield;
        Volatility vol;
        Integer days;
        Real expected;
    } cases[] = {{Option::Call, 100.0, 95.0, 105.0, 0.05, 0.0, 0.20, 365, 2.895955618685644e-9},
                 {Option::Put, 100.0, 95.0, 105.0, 0.05, 0.0, 0.20, 365, 3.1136335531010289e-9},
                 {Option::Call, 100.0, 95.0, 105.0, 0.05, 0.0, 0.30, 365, 5.7677750380529312e-20},
                 {Option::Call, 100.0, 90.0, 110.0, 0.05, 0.0, 0.40, 365, 5.9031691682024408e-9},
                 // prices that matter, the first two just above the switch, where the expansion takes the most terms
                 {Option::Call, 100.0, 80.0, 120.0, 0.05, 0.0, 0.205, 365, 1.0420037113477526},
                 {Option::Put, 100.0, 80.0, 120.0, 0.05, 0.0, 0.205, 365, 1.3863814120032144},
                 {Option::Call, 100.0, 80.0, 120.0, 0.05, 0.0, 0.30, 365, 0.23218752955068753},
                 {Option::Put, 100.0, 80.0, 120.0, 0.05, 0.0, 0.30, 365, 0.36003905325934824},
                 {Option::Call, 105.0, 90.0, 110.0, 0.03, 0.08, 0.25, 182, 0.0051770602150516141},
                 {Option::Put, 95.0, 90.0, 110.0, 0.03, 0.08, 0.30, 182, 0.0015814529248605193},
                 // strikes outside the corridor
                 {Option::Call, 75.0, 80.0, 120.0, 0.05, 0.0, 0.35, 365, 0.70570055675003369},
                 {Option::Put, 125.0, 80.0, 120.0, -0.01, 0.02, 0.35, 365, 0.85968578746806998}};

    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.type << " at " << c.strike << ", corridor " << c.lower << "-" << c.upper << ", rate "
                                  << c.rate << ", yield " << c.yield << ", volatility " << c.vol << ", " << c.days
                                  << " days")
        {
            const auto process =
                ext::make_shared<BlackScholesMertonProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                                                            Handle<YieldTermStructure>(flatRate(today, c.yield, dc)),
                                                            Handle<YieldTermStructure>(flatRate(today, c.rate, dc)),
                                                            Handle<BlackVolTermStructure>(flatVol(today, c.vol, dc)));
            const auto payoff = ext::make_shared<PlainVanillaPayoff>(c.type, c.strike);
            const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + c.days);
            VanillaOption vanilla(payoff, exercise);
            vanilla.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));

            for (const auto& [name, e] : analyticDoubleBarrierEngines(process))
            {
                BOOST_TEST_CONTEXT(name)
                {
                    DoubleBarrierOption knockOut(DoubleBarrier::KnockOut, c.lower, c.upper, 0.0, payoff, exercise);
                    knockOut.setPricingEngine(e);
                    BOOST_CHECK_CLOSE_FRACTION(knockOut.NPV(), c.expected, 1.0e-11);

                    DoubleBarrierOption knockIn(DoubleBarrier::KnockIn, c.lower, c.upper, 0.0, payoff, exercise);
                    knockIn.setPricingEngine(e);
                    BOOST_CHECK_SMALL(knockIn.NPV() - (vanilla.NPV() - c.expected), 1.0e-12);
                }
            }
        }
    }

    // The engines move from the images to the eigenfunction expansion above vol sqrt(T) = ln(U/L) / 2, and the two
    // agree there: a year out, between one volatility and the next above it.
    const Volatility atSwitch = 0.5 * std::log(120.0 / 80.0);
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + 365);
    for (Size engine = 0; engine < 2; ++engine)
    {
        for (auto type : {Option::Call, Option::Put})
        {
            for (Real strike : {85.0, 100.0, 115.0})
            {
                Real values[2];
                std::string name;
                for (Size i = 0; i < 2; ++i)
                {
                    const Volatility vol = i == 0 ? atSwitch : std::nextafter(atSwitch, 1.0);
                    const auto process = ext::make_shared<BlackScholesMertonProcess>(
                        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                        Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
                        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)),
                        Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
                    DoubleBarrierOption option(DoubleBarrier::KnockOut, 80.0, 120.0, 0.0,
                                               ext::make_shared<PlainVanillaPayoff>(type, strike), exercise);
                    const auto e = analyticDoubleBarrierEngines(process)[engine];
                    name = e.first;
                    option.setPricingEngine(e.second);
                    values[i] = option.NPV();
                }
                BOOST_TEST_CONTEXT(name << ", " << type << " at " << strike)
                {
                    BOOST_CHECK_GT(values[0], 0.01);
                    BOOST_CHECK_SMALL(values[1] - values[0], 1.0e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testVannaVolgaVolatilityWideAgainstCorridor)
{
    BOOST_TEST_MESSAGE("Testing the Vanna/Volga double-barrier engine's no-touch probability with a volatility wide "
                       "against the corridor...");

    // The engine weights its smile adjustment by the probability of no touch at the ATM volatility, its "lambda"
    // result.  It summed ten images of the spot in the barriers, and the ones it left out grow with
    // vol sqrt(T) / ln(U/L): at three, it came out at 1.05e-3 where it's 7.05e-20 (#192).
    const Date today(7, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Time t = 1.0;
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + 365);

    // The expected probabilities, from a spot of 100 over a year, were computed at 50 digits from the eigenfunction
    // expansion, and agree with the images summed to convergence.
    const struct
    {
        Real lower, upper;
        Rate rate, yield;
        Volatility vol;
        Real expected;
    } cases[] = {
        {80.0, 120.0, 0.05, 0.0, 0.10, 0.84709795307854111},    {80.0, 120.0, 0.05, 0.0, 0.20, 0.36957633485842937},
        {95.0, 105.0, 0.05, 0.0, 0.10, 0.0083302228618299781},  {95.0, 105.0, 0.05, 0.0, 0.20, 3.4753710877833915e-9},
        {95.0, 105.0, 0.05, 0.0, 0.30, 7.0505631931950004e-20}, {90.0, 110.0, 0.03, 0.01, 0.40, 3.8382603877726967e-9}};

    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT("corridor " << c.lower << "-" << c.upper << ", rate " << c.rate << ", yield " << c.yield
                                       << ", volatility " << c.vol)
        {
            // lambda depends on the ATM volatility only, so the smile is flat
            const Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0)), vol(ext::make_shared<SimpleQuote>(c.vol));
            const Handle<DeltaVolQuote> atm(
                ext::make_shared<DeltaVolQuote>(vol, DeltaVolQuote::Fwd, t, DeltaVolQuote::AtmDeltaNeutral));
            const Handle<DeltaVolQuote> put25(ext::make_shared<DeltaVolQuote>(-0.25, vol, t, DeltaVolQuote::Fwd));
            const Handle<DeltaVolQuote> call25(ext::make_shared<DeltaVolQuote>(0.25, vol, t, DeltaVolQuote::Fwd));
            const Handle<YieldTermStructure> rTS(flatRate(today, c.rate, dc)), qTS(flatRate(today, c.yield, dc));
            const std::pair<std::string, ext::shared_ptr<PricingEngine>> engines[] = {
                {"Ikeda-Kunitomo", ext::make_shared<VannaVolgaDoubleBarrierEngine<AnalyticDoubleBarrierEngine>>(
                                       atm, put25, call25, spot, rTS, qTS)},
                {"Suo-Wang", ext::make_shared<VannaVolgaDoubleBarrierEngine<SuoWangDoubleBarrierEngine>>(
                                 atm, put25, call25, spot, rTS, qTS)}};
            for (const auto& [name, e] : engines)
            {
                BOOST_TEST_CONTEXT(name)
                {
                    DoubleBarrierOption option(DoubleBarrier::KnockOut, c.lower, c.upper, 0.0,
                                               ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), exercise);
                    option.setPricingEngine(e);
                    BOOST_CHECK_CLOSE_FRACTION(option.result<Real>("lambda"), c.expected, 1.0e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testRebate)
{
    BOOST_TEST_MESSAGE("Testing double-barrier options' rebates in the closed-form engines...");

    // The lattice and Monte Carlo engines pay a rebate at the first touch of either barrier for a knock-out, and at
    // expiry if neither barrier is touched for a knock-in.  The closed-form engines left it out of their values (#210):
    // the knock-out call below came out at 1.114682 with a rebate of 5, where the lattice gives 4.187953.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const auto rRate = ext::make_shared<SimpleQuote>(0.05), qRate = ext::make_shared<SimpleQuote>(0.0);
    const auto vol = ext::make_shared<SimpleQuote>(0.20);
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, qRate, dc)),
        Handle<YieldTermStructure>(flatRate(today, rRate, dc)), Handle<BlackVolTermStructure>(flatVol(today, vol, dc)));
    const auto engines = analyticDoubleBarrierEngines(process);
    const ext::shared_ptr<Exercise> inAYear = ext::make_shared<EuropeanExercise>(today + 365);

    // the value with the rebate, less the value without
    const auto rebatePart = [](const ext::shared_ptr<PricingEngine>& engine, DoubleBarrier::Type type,
                               Option::Type optionType, Real lower, Real upper, Real rebate,
                               const ext::shared_ptr<Exercise>& exercise)
    {
        const auto payoff = ext::make_shared<PlainVanillaPayoff>(optionType, 100.0);
        DoubleBarrierOption with(type, lower, upper, rebate, payoff, exercise);
        DoubleBarrierOption without(type, lower, upper, 0.0, payoff, exercise);
        with.setPricingEngine(engine);
        without.setPricingEngine(engine);
        return with.NPV() - without.NPV();
    };

    // The issue's case, against the lattice at 2,000 steps, which is within 2.1e-3 of the closed forms here.
    const auto lattice =
        ext::make_shared<BinomialDoubleBarrierEngine<CoxRossRubinstein, DiscretizedDermanKaniDoubleBarrierOption>>(
            process, 2000);
    for (Option::Type optionType : {Option::Call, Option::Put})
    {
        for (DoubleBarrier::Type type : {DoubleBarrier::KnockOut, DoubleBarrier::KnockIn})
        {
            BOOST_TEST_CONTEXT(optionType << " " << type)
            {
                DoubleBarrierOption option(type, 80.0, 120.0, 5.0,
                                           ext::make_shared<PlainVanillaPayoff>(optionType, 100.0), inAYear);
                option.setPricingEngine(lattice);
                const Real expected = option.NPV();
                for (const auto& [name, e] : engines)
                {
                    BOOST_TEST_CONTEXT(name)
                    {
                        option.setPricingEngine(e);
                        BOOST_CHECK_SMALL(option.NPV() - expected, 3.0e-3);
                    }
                }
            }
        }
    }

    // A negative rebate, which the Derman-Kani lattice floored at 0 next to the barriers (#241).  Its part of the value
    // there is within 6.9e-4 of the closed forms', where the parent's was 0.04 to 2.9 off.  The part doesn't depend on
    // the payoff.
    for (DoubleBarrier::Type type : {DoubleBarrier::KnockOut, DoubleBarrier::KnockIn})
    {
        BOOST_TEST_CONTEXT(type << ", rebate -5")
        {
            const Real expected = rebatePart(lattice, type, Option::Call, 80.0, 120.0, -5.0, inAYear);
            for (const auto& [name, e] : engines)
            {
                BOOST_TEST_CONTEXT(name)
                {
                    BOOST_CHECK_SMALL(rebatePart(e, type, Option::Call, 80.0, 120.0, -5.0, inAYear) - expected, 1.5e-3);
                }
            }
        }
    }

    // The implied volatility inverts the value with the rebate in it, where that value rises with the volatility.
    {
        DoubleBarrierOption knockIn(DoubleBarrier::KnockIn, 80.0, 120.0, 5.0,
                                    ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), inAYear);
        knockIn.setPricingEngine(engines.front().second);
        BOOST_CHECK_SMALL(knockIn.impliedVolatility(knockIn.NPV(), process, 1.0e-8) - 0.20, 1.0e-6);
    }

    // The rebate's part against the lattice's, at a negative rate too, and on a corridor off the spot's centre: within
    // 1.1e-3 at 2,000 steps.
    const struct
    {
        Rate r, q;
        Real lower, upper;
    } markets[] = {{0.05, 0.0, 80.0, 120.0}, {-0.03, 0.0, 80.0, 120.0}, {-0.03, 0.04, 90.0, 125.0}};
    for (const auto& m : markets)
    {
        for (DoubleBarrier::Type type : {DoubleBarrier::KnockOut, DoubleBarrier::KnockIn})
        {
            BOOST_TEST_CONTEXT(type << ", rate " << m.r << ", yield " << m.q << ", corridor " << m.lower << "-"
                                    << m.upper)
            {
                rRate->setValue(m.r);
                qRate->setValue(m.q);
                const Real expected = rebatePart(lattice, type, Option::Call, m.lower, m.upper, 5.0, inAYear);
                for (const auto& [name, e] : engines)
                {
                    BOOST_TEST_CONTEXT(name)
                    {
                        BOOST_CHECK_SMALL(rebatePart(e, type, Option::Call, m.lower, m.upper, 5.0, inAYear) - expected,
                                          2.0e-3);
                    }
                }
            }
        }
    }

    // Over a grid, negative rates included, a rebate's part is finite, and between 0 and the rebate where rates aren't
    // negative.  A knock-out's is what AnalyticDoubleBarrierBinaryEngine pays at a touch for KIKO and KOKI options
    // together.  At r = 0 nothing is discounted, and a touch by expiry or none is certain, so a knock-out's part and a
    // knock-in's add up to the rebate.
    const Real rebate = 3.0;
    const std::pair<Real, Real> corridors[] = {{80.0, 120.0}, {95.0, 105.0}, {99.0, 130.0}};
    for (Rate r : {-0.03, 0.0, 0.02, 0.08})
    {
        for (Rate q : {0.0, 0.04, -0.02})
        {
            for (Volatility v : {0.002, 0.05, 0.2, 0.6})
            {
                for (Integer days : {7, 182, 1826})
                {
                    for (const auto& [lower, upper] : corridors)
                    {
                        BOOST_TEST_CONTEXT("rate " << r << ", yield " << q << ", volatility " << v << ", " << days
                                                   << " days, corridor " << lower << "-" << upper)
                        {
                            rRate->setValue(r);
                            qRate->setValue(q);
                            vol->setValue(v);
                            const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + days);
                            Real atTouch = 0.0;
                            for (DoubleBarrier::Type binaryType : {DoubleBarrier::KIKO, DoubleBarrier::KOKI})
                            {
                                DoubleBarrierOption binary(
                                    binaryType, lower, upper, 0.0,
                                    ext::make_shared<CashOrNothingPayoff>(Option::Call, 0.0, 1.0),
                                    ext::make_shared<AmericanExercise>(today, today + days));
                                binary.setPricingEngine(ext::make_shared<AnalyticDoubleBarrierBinaryEngine>(process));
                                atTouch += binary.NPV();
                            }
                            for (const auto& [name, e] : engines)
                            {
                                BOOST_TEST_CONTEXT(name)
                                {
                                    const Real knockOut = rebatePart(e, DoubleBarrier::KnockOut, Option::Call, lower,
                                                                     upper, rebate, exercise);
                                    const Real knockIn = rebatePart(e, DoubleBarrier::KnockIn, Option::Put, lower,
                                                                    upper, rebate, exercise);
                                    BOOST_REQUIRE(std::isfinite(knockOut) && std::isfinite(knockIn));
                                    BOOST_CHECK_SMALL(knockOut - rebate * atTouch, 1.0e-12 * rebate);
                                    if (r >= 0.0)
                                    {
                                        BOOST_CHECK(knockOut > -1.0e-12 && knockOut < rebate * (1.0 + 1.0e-12));
                                        BOOST_CHECK(knockIn > -1.0e-12 && knockIn < rebate * (1.0 + 1.0e-12));
                                    }
                                    if (r == 0.0)
                                        BOOST_CHECK_SMALL(knockOut + knockIn - rebate, 1.0e-12 * rebate);
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // At zero volatility the underlying follows its forward, 100 exp((r - q) t).  A knock-out's rebate is paid when
    // the forward reaches a barrier, if it does within the year, and a knock-in's at expiry if it doesn't.  The last
    // volatility goes through the series, and shows that the limit is reached.
    const struct
    {
        Rate r, q;
        Real lower, upper;
    } forwards[] = {{0.01, 0.10, 95.0, 120.0}, {0.10, 0.01, 80.0, 105.0}, {0.03, 0.03, 95.0, 105.0},
                    {-0.05, 0.0, 96.0, 120.0}, {-0.05, 0.0, 90.0, 120.0}, {0.0, 0.08, 95.0, 120.0}};
    for (Volatility v : {0.0, 1.0e-9, 1.0e-7})
    {
        for (const auto& c : forwards)
        {
            BOOST_TEST_CONTEXT("rate " << c.r << ", yield " << c.q << ", corridor " << c.lower << "-" << c.upper
                                       << ", volatility " << v)
            {
                rRate->setValue(c.r);
                qRate->setValue(c.q);
                vol->setValue(v);
                const Rate drift = c.r - c.q;
                const bool down = drift < 0.0 && std::log(c.lower / 100.0) >= drift;
                const bool up = drift > 0.0 && std::log(c.upper / 100.0) <= drift;
                const Time hit = down ? std::log(c.lower / 100.0) / drift :
                                 up   ? std::log(c.upper / 100.0) / drift :
                                        0.0;
                const Real knockOut = down || up ? rebate * std::exp(-c.r * hit) : 0.0;
                const Real knockIn = down || up ? 0.0 : rebate * std::exp(-c.r);
                for (const auto& [name, e] : engines)
                {
                    BOOST_TEST_CONTEXT(name)
                    {
                        BOOST_CHECK_SMALL(
                            rebatePart(e, DoubleBarrier::KnockOut, Option::Call, c.lower, c.upper, rebate, inAYear) -
                                knockOut,
                            1.0e-10);
                        BOOST_CHECK_SMALL(
                            rebatePart(e, DoubleBarrier::KnockIn, Option::Call, c.lower, c.upper, rebate, inAYear) -
                                knockIn,
                            1.0e-10);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testVannaVolgaRebate)
{
    BOOST_TEST_MESSAGE("Testing the Vanna/Volga double-barrier engine's rebate...");

    // The engine passed the rebate to the engine it wraps, which left it out (#210).  It now prices the option there
    // without it, so that its caps and its knock-in as vanilla less knock-out still hold, and adds the rebate's value
    // at the ATM volatility, as AnalyticDoubleBarrierEngine gives it.  The market is
    // testVannaVolgaDoubleBarrierValues', with its curves on Actual360: the exercise date, 365 days on, is then at
    // 365/360 on them, and at 1, the quotes' maturity, on the volatility's Actual365Fixed.  The rebate's variance runs
    // over the latter, and its foreign rate is per year of the former, as AnalyticDoubleBarrierEngine takes them
    // (#468); so it is again with the foreign curve on Actual365Fixed, where its rate per year of its own day counter
    // would be another.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const Time t = 1.0;
    const ext::shared_ptr<Exercise> exercise = ext::make_shared<EuropeanExercise>(today + 365);
    const Volatility atmVol = 0.08925;
    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(1.30265));
    const Handle<DeltaVolQuote> atm(ext::make_shared<DeltaVolQuote>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(atmVol)), DeltaVolQuote::Fwd, t, DeltaVolQuote::AtmDeltaNeutral));
    const Handle<DeltaVolQuote> put25(ext::make_shared<DeltaVolQuote>(
        -0.25, Handle<Quote>(ext::make_shared<SimpleQuote>(0.10087)), t, DeltaVolQuote::Fwd));
    const Handle<DeltaVolQuote> call25(ext::make_shared<DeltaVolQuote>(
        0.25, Handle<Quote>(ext::make_shared<SimpleQuote>(0.08463)), t, DeltaVolQuote::Fwd));
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.0033871, Actual360()));

    const Real rebate = 0.01;
    for (const DayCounter& foreignDc : {DayCounter(Actual360()), DayCounter(Actual365Fixed())})
    {
        const Handle<YieldTermStructure> qTS(flatRate(today, 0.0003541, foreignDc));
        const auto analytic = ext::make_shared<AnalyticDoubleBarrierEngine>(ext::make_shared<BlackScholesMertonProcess>(
            spot, qTS, rTS, Handle<BlackVolTermStructure>(flatVol(today, atmVol, dc))));
        const std::pair<std::string, ext::shared_ptr<PricingEngine>> engines[] = {
            {"Ikeda-Kunitomo", ext::make_shared<VannaVolgaDoubleBarrierEngine<AnalyticDoubleBarrierEngine>>(
                                   atm, put25, call25, spot, rTS, qTS)},
            {"Suo-Wang", ext::make_shared<VannaVolgaDoubleBarrierEngine<SuoWangDoubleBarrierEngine>>(atm, put25, call25,
                                                                                                     spot, rTS, qTS)}};

        for (DoubleBarrier::Type type : {DoubleBarrier::KnockOut, DoubleBarrier::KnockIn})
        {
            for (Real strike : {1.13321, 1.31179, 1.46047})
            {
                BOOST_TEST_CONTEXT(type << " call struck at " << strike << ", the foreign curve on "
                                        << foreignDc.name())
                {
                    const auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, strike);
                    DoubleBarrierOption with(type, 1.1, 1.5, rebate, payoff, exercise);
                    DoubleBarrierOption without(type, 1.1, 1.5, 0.0, payoff, exercise);
                    with.setPricingEngine(analytic);
                    without.setPricingEngine(analytic);
                    const Real expected = with.NPV() - without.NPV();
                    for (const auto& [name, e] : engines)
                    {
                        BOOST_TEST_CONTEXT(name)
                        {
                            with.setPricingEngine(e);
                            without.setPricingEngine(e);
                            BOOST_CHECK_CLOSE_FRACTION(with.result<Real>("RebatePrice"), expected, 1.0e-12);
                            BOOST_CHECK_CLOSE_FRACTION(with.NPV() - without.NPV(), expected, 1.0e-12);
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testVannaVolgaSmileForward)
{
    BOOST_TEST_MESSAGE("Testing the Vanna/Volga double-barrier engine's smile at the strike...");

    // The engine reads the smile at the strike through VannaVolga, whose forward is spot times the
    // foreign discount over the domestic one, and prices the vanilla there: "VanillaPrice", which
    // caps the knock-out, makes the knock-in, and enters the price under adaptVanDelta.  The
    // expected values are Castagna and Mercurio's Vanna-Volga price at the strike, from the three
    // pillars at their forward-delta strikes, its implied volatility, and the vanilla there, in
    // 60-digit arithmetic.  The engine inverts the price with NewtonSafe to 1e-6 in standard
    // deviation, which moves a vanilla by at most the discounted forward times 0.4e-6, 4.0e-5 here.
    const DayCounter dc = Actual365Fixed();
    const Date today(5, March, 2013);
    Settings::instance().evaluationDate() = today;
    const auto spot = ext::make_shared<SimpleQuote>(100.0);
    const Handle<YieldTermStructure> rTS(flatRate(today, 0.05, dc));
    const Handle<YieldTermStructure> qTS(flatRate(today, 0.0, dc));
    const Handle<DeltaVolQuote> atm(ext::make_shared<DeltaVolQuote>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(0.10)), DeltaVolQuote::Fwd, 1.0, DeltaVolQuote::AtmDeltaNeutral));
    const Handle<DeltaVolQuote> put25(ext::make_shared<DeltaVolQuote>(
        -0.25, Handle<Quote>(ext::make_shared<SimpleQuote>(0.12)), 1.0, DeltaVolQuote::Fwd));
    const Handle<DeltaVolQuote> call25(ext::make_shared<DeltaVolQuote>(
        0.25, Handle<Quote>(ext::make_shared<SimpleQuote>(0.11)), 1.0, DeltaVolQuote::Fwd));
    const auto exercise = ext::make_shared<EuropeanExercise>(today + 365);

    const struct
    {
        Real strike;
        Option::Type type;
        Real expected;
    } cases[] = {
        {80.0, Option::Call, 24.092501877835453},  {80.0, Option::Put, 0.19085583789256529},
        {100.0, Option::Call, 7.1891950774350199}, {100.0, Option::Put, 2.3121375275064104},
        {120.0, Option::Call, 1.0790830779175948}, {120.0, Option::Put, 15.226614018003263},
    };

    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.type << " at " << c.strike)
        {
            const auto payoff = ext::make_shared<PlainVanillaPayoff>(c.type, c.strike);
            DoubleBarrierOption option(DoubleBarrier::KnockOut, 60.0, 160.0, 0.0, payoff, exercise);
            option.setPricingEngine(ext::make_shared<VannaVolgaDoubleBarrierEngine<SuoWangDoubleBarrierEngine>>(
                atm, put25, call25, Handle<Quote>(spot), rTS, qTS));
            const Real suoWang = option.result<Real>("VanillaPrice");
            option.setPricingEngine(ext::make_shared<VannaVolgaDoubleBarrierEngine<AnalyticDoubleBarrierEngine>>(
                atm, put25, call25, Handle<Quote>(spot), rTS, qTS));
            const Real analytic = option.result<Real>("VanillaPrice");
            BOOST_CHECK_SMALL(suoWang - c.expected, 1.0e-4);
            BOOST_CHECK_SMALL(analytic - c.expected, 1.0e-4);

            // The single-barrier engine reads the same smile, the same way.
            BarrierOption single(Barrier::UpOut, 160.0, 0.0, payoff, exercise);
            single.setPricingEngine(
                ext::make_shared<VannaVolgaBarrierEngine>(atm, put25, call25, Handle<Quote>(spot), rTS, qTS));
            BOOST_CHECK_CLOSE_FRACTION(suoWang, single.result<Real>("VanillaPrice"), 1.0e-12);
            BOOST_CHECK_CLOSE_FRACTION(analytic, single.result<Real>("VanillaPrice"), 1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testVannaVolgaTimedToTheExerciseDate)
{
    BOOST_TEST_MESSAGE("Testing that the Vanna/Volga double-barrier engine times its smile adjustment to the "
                       "exercise date...");

    // The engine took its smile adjustment, the vanillas and the probability of no touch to the quotes' maturity, read
    // on each curve's day counter, and the barrier option to the exercise date (#211).  It now takes all of it to the
    // exercise date: each curve's discount factor to it, and the variance to it on the volatility's Actual365Fixed.  So
    // markets whose curves count days differently but discount alike give the same "VanillaPrice" and "lambda", the
    // price doesn't depend on the quotes' maturity, and lambda is the probability of no touch
    // AnalyticDoubleBarrierBinaryEngine gives, where the two curves count alike: it reads the foreign curve over the
    // domestic curve's time (#468).  The parent's vanilla was up to 9.7e-4 off across the markets, relatively, its
    // price up to 1.4e-3 off across the quotes' maturities, and its lambda 3.1e-5 off the binary engine's on Actual360
    // curves.  Since SuoWangDoubleBarrierEngine reads the volatility and the foreign curve where their own day counters
    // put the exercise date (#468), the markets give the same price too: to 1.1e-10, relatively, about what moving the
    // discount factors by a few ulps does to it.  It was up to 1.4e-2 off across them.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(1.30265));
    const Rate r = 0.0033871, q = 0.0003541;
    const Volatility atmVol = 0.08925;
    // Each curve at the rate that discounts on its day counter as the given one does on Actual365Fixed.
    const auto curve = [&](Rate rate, const DayCounter& dc)
    { return Handle<YieldTermStructure>(flatRate(today, rate / dc.yearFraction(today, today + 365), dc)); };
    const std::pair<DayCounter, DayCounter> markets[] = {{Actual365Fixed(), Actual365Fixed()},
                                                         {Actual360(), Actual365Fixed()},
                                                         {Actual365Fixed(), Actual360()},
                                                         {Actual360(), Actual360()}};
    // The smile, with the given maturity on its three quotes.
    const auto engine = [&](Time maturity, const Handle<YieldTermStructure>& rTS, const Handle<YieldTermStructure>& qTS)
    {
        const auto quote = [maturity](Real delta, Volatility vol)
        {
            const Handle<Quote> v(ext::make_shared<SimpleQuote>(vol));
            return Handle<DeltaVolQuote>(
                delta == 0.0 ?
                    ext::make_shared<DeltaVolQuote>(v, DeltaVolQuote::Fwd, maturity, DeltaVolQuote::AtmDeltaNeutral) :
                    ext::make_shared<DeltaVolQuote>(delta, v, maturity, DeltaVolQuote::Fwd));
        };
        return ext::make_shared<VannaVolgaDoubleBarrierEngine<SuoWangDoubleBarrierEngine>>(
            quote(0.0, atmVol), quote(-0.25, 0.10087), quote(0.25, 0.08463), spot, rTS, qTS);
    };
    const auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, 1.31179);

    for (Integer days : {365, 730})
    {
        const auto exercise = ext::make_shared<EuropeanExercise>(today + days);
        const Time t = days / 365.0; // the exercise date on the volatility's Actual365Fixed
        DoubleBarrierOption option(DoubleBarrier::KnockOut, 1.1, 1.5, 0.0, payoff, exercise);
        option.setPricingEngine(engine(t, curve(r, Actual365Fixed()), curve(q, Actual365Fixed())));
        const Real vanilla = option.result<Real>("VanillaPrice"), lambda = option.result<Real>("lambda"),
                   price = option.NPV();
        for (const auto& [domestic, foreign] : markets)
        {
            BOOST_TEST_CONTEXT(days << " days, the domestic curve on " << domestic.name() << " and the foreign on "
                                    << foreign.name())
            {
                const Handle<YieldTermStructure> rTS = curve(r, domestic), qTS = curve(q, foreign);
                option.setPricingEngine(engine(t, rTS, qTS));
                const Real npv = option.NPV();
                BOOST_CHECK_CLOSE_FRACTION(npv, price, 1.0e-8);
                BOOST_CHECK_CLOSE_FRACTION(option.result<Real>("VanillaPrice"), vanilla, 1.0e-12);
                BOOST_CHECK_CLOSE_FRACTION(option.result<Real>("lambda"), lambda, 1.0e-12);
                if (domestic == foreign)
                {
                    DoubleBarrierOption noTouch(DoubleBarrier::KnockOut, 1.1, 1.5, 0.0,
                                                ext::make_shared<CashOrNothingPayoff>(Option::Call, 0.0, 1.0),
                                                exercise);
                    noTouch.setPricingEngine(
                        ext::make_shared<AnalyticDoubleBarrierBinaryEngine>(ext::make_shared<BlackScholesMertonProcess>(
                            spot, qTS, rTS, Handle<BlackVolTermStructure>(flatVol(today, atmVol, Actual365Fixed())))));
                    BOOST_CHECK_SMALL(option.result<Real>("lambda") - noTouch.NPV() / rTS->discount(today + days),
                                      1.0e-12);
                }

                // The quotes' maturity isn't read: the price is the same at an Actual360 curve's time to the
                // exercise date, or at another expiry's.
                for (Time maturity : {days / 360.0, 0.5})
                {
                    option.setPricingEngine(engine(maturity, rTS, qTS));
                    BOOST_CHECK_EQUAL(option.NPV(), npv);
                }
            }
        }
    }

    // An option on its exercise date is priced only where the reference date's events are included.  The engine took
    // its smile over the quotes' maturity there; it now refuses, as there's no time left for a smile to act over.
    Settings::instance().includeReferenceDateEvents() = true;
    for (DoubleBarrier::Type type : {DoubleBarrier::KnockOut, DoubleBarrier::KnockIn})
    {
        DoubleBarrierOption expiring(type, 1.1, 1.5, 0.0, payoff, ext::make_shared<EuropeanExercise>(today));
        expiring.setPricingEngine(engine(1.0, curve(r, Actual365Fixed()), curve(q, Actual365Fixed())));
        BOOST_CHECK_EXCEPTION(expiring.NPV(), Error, ExpectedErrorMessage("needs time to the exercise date"));
    }
}

BOOST_AUTO_TEST_CASE(testBinomialEuropeanKeepsANegativePayoff)
{
    BOOST_TEST_MESSAGE("Testing that the binomial double barrier engine keeps a European payoff's negative part...");

    // As in BarrierOptionTests' case of the same name, a gap call paying S - K2 above its trigger, 100, here knocked
    // out at 80 or 120.  The lattices floored the payoff at 0 at expiry, and gave 0.15 and 0 where these knock-outs
    // are worth -0.48 and -6.84 (#243).  The expected values come the same way from AnalyticDoubleBarrierEngine's
    // calls.  At 1,001 steps the trigger lies midway between two nodes at expiry.  The plain lattice's barriers fall
    // between its nodes, which puts it 0.11 off paying S - 150, as the payoff is -30 at the upper barrier, and up to
    // 0.49 off at the odd numbers of steps between 950 and 1,050; the Derman-Kani lattice interpolates at the barriers,
    // and is within 0.015 there.  The sums are within 0.002.
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto european = ext::make_shared<EuropeanExercise>(today + 365);
    const auto american = ext::make_shared<AmericanExercise>(today, today + 365);
    const auto plain =
        ext::make_shared<BinomialDoubleBarrierEngine<CoxRossRubinstein, DiscretizedDoubleBarrierOption>>(process, 1001);
    const auto dermanKani =
        ext::make_shared<BinomialDoubleBarrierEngine<CoxRossRubinstein, DiscretizedDermanKaniDoubleBarrierOption>>(
            process, 1001);

    const struct
    {
        Real secondStrike, expected, vanilla, plainTolerance;
    } cases[] = {{110.0, -0.476583, 5.127335, 0.02}, {150.0, -6.841644, -16.165657, 0.5}};
    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT("paying S - " << c.secondStrike)
        {
            const auto payoff = ext::make_shared<GapPayoff>(Option::Call, 100.0, c.secondStrike);
            DoubleBarrierOption knockOut(DoubleBarrier::KnockOut, 80.0, 120.0, 0.0, payoff, european);
            DoubleBarrierOption knockIn(DoubleBarrier::KnockIn, 80.0, 120.0, 0.0, payoff, european);
            knockOut.setPricingEngine(plain);
            knockIn.setPricingEngine(plain);
            BOOST_CHECK_SMALL(knockOut.NPV() - c.expected, c.plainTolerance);
            BOOST_CHECK_SMALL(knockOut.NPV() + knockIn.NPV() - c.vanilla, 0.005);
            knockOut.setPricingEngine(dermanKani);
            knockIn.setPricingEngine(dermanKani);
            BOOST_CHECK_SMALL(knockOut.NPV() - c.expected, 0.02);
            BOOST_CHECK_SMALL(knockOut.NPV() + knockIn.NPV() - c.vanilla, 0.005);
        }
    }

    // A cash-or-nothing call paying -10 is worth minus one paying 10.  The parent's were worth 0.
    const auto pays = ext::make_shared<CashOrNothingPayoff>(Option::Call, 100.0, 10.0);
    const auto owes = ext::make_shared<CashOrNothingPayoff>(Option::Call, 100.0, -10.0);
    for (const auto type : {DoubleBarrier::KnockIn, DoubleBarrier::KnockOut, DoubleBarrier::KIKO, DoubleBarrier::KOKI})
    {
        BOOST_TEST_CONTEXT(type << ", cash or nothing")
        {
            DoubleBarrierOption paying(type, 80.0, 120.0, 0.0, pays, european);
            DoubleBarrierOption owing(type, 80.0, 120.0, 0.0, owes, european);
            paying.setPricingEngine(plain);
            owing.setPricingEngine(plain);
            BOOST_CHECK_GT(paying.NPV(), 0.0);
            BOOST_CHECK_SMALL(owing.NPV() + paying.NPV(), 1.0e-12);
            // the Derman-Kani class took knock-ins and knock-outs only until #506
            paying.setPricingEngine(dermanKani);
            owing.setPricingEngine(dermanKani);
            BOOST_CHECK_GT(paying.NPV(), 0.0);
            BOOST_CHECK_SMALL(owing.NPV() + paying.NPV(), 1.0e-12);
        }
    }

    // With American exercise the holder declines a negative payoff: knocked out at 120, a gap call paying S - 150 is
    // never worth exercising.
    DoubleBarrierOption option(DoubleBarrier::KnockOut, 80.0, 120.0, 0.0,
                               ext::make_shared<GapPayoff>(Option::Call, 100.0, 150.0), american);
    option.setPricingEngine(plain);
    BOOST_CHECK_EQUAL(option.NPV(), 0.0);
    option.setPricingEngine(dermanKani);
    BOOST_CHECK_EQUAL(option.NPV(), 0.0);
}

BOOST_AUTO_TEST_CASE(testBinomialDigitalWhereverItsTriggerFalls)
{
    BOOST_TEST_MESSAGE("Testing that the binomial double barrier engine counts a payoff's jump wherever it falls "
                       "among the nodes...");

    // As in BarrierOptionTests' case of the same name, payoffs that jump at their strike, the spot, here knocked out
    // at 80 or 120.  At 1,000 steps a node lies on the trigger, and the parent's Derman-Kani lattice was 0.087 off a
    // cash-or-nothing call paying 10 and 0.085 off a gap call paying S - 90; at 1,001 steps the trigger lies midway
    // between two nodes, and it's 0.0033 and 0.0058 off.  The node whose cell holds a jump now takes the payoff's
    // average over its cell, 0.0007 and 0.0019 off at 1,000 steps (#292).  The expected values come from
    // AnalyticDoubleBarrierEngine's calls by central differences at 0.02 and 0.01, extrapolated.  The plain lattice's
    // barriers fall between its nodes, which leaves it far off these values, so its knock-in-knock-out and
    // knock-out-knock-in options are checked by how much they move from 1,000 to 1,001 steps: 0.0089 and 0.027 in
    // the parent, 0.00004 and 0.0049 now.  On Leisen-Reimer and Joshi trees, at 1,001 steps, the jump at the strike
    // stays at the nodes, and a knock-out and a knock-in add up to the European option within 3e-8.  At 1,000 steps
    // the lattices take one more, as the trees do (#472), so they price as at 1,001; when they took one step fewer
    // than the trees, the sum was 0.118 off in the parent and 9.4e-5 off with the average.
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto european = ext::make_shared<EuropeanExercise>(today + 365);
    const auto cash = ext::make_shared<CashOrNothingPayoff>(Option::Call, 100.0, 10.0);

    const auto call = [&](Real strike)
    {
        DoubleBarrierOption option(DoubleBarrier::KnockOut, 80.0, 120.0, 0.0,
                                   ext::make_shared<PlainVanillaPayoff>(Option::Call, strike), european);
        option.setPricingEngine(ext::make_shared<AnalyticDoubleBarrierEngine>(process));
        return option.NPV();
    };
    const auto digital = [&](Real h) { return (call(100.0 - h) - call(100.0 + h)) / (2.0 * h); };
    const Real knockedOutDigital = (4.0 * digital(0.01) - digital(0.02)) / 3.0;
    const struct
    {
        std::string name;
        ext::shared_ptr<StrikedTypePayoff> payoff;
        Real expected, tolerance;
    } cases[] = {
        {"cash-or-nothing call paying 10", cash, 10.0 * knockedOutDigital, 0.008},
        {"gap call paying S - 90", ext::make_shared<GapPayoff>(Option::Call, 100.0, 90.0),
         call(100.0) + 10.0 * knockedOutDigital, 0.02},
    };
    for (Size steps : {1000, 1001})
    {
        const auto engine =
            ext::make_shared<BinomialDoubleBarrierEngine<CoxRossRubinstein, DiscretizedDermanKaniDoubleBarrierOption>>(
                process, steps);
        for (const auto& c : cases)
        {
            BOOST_TEST_CONTEXT("Derman-Kani lattice, " << steps << " steps, " << c.name)
            {
                DoubleBarrierOption option(DoubleBarrier::KnockOut, 80.0, 120.0, 0.0, c.payoff, european);
                option.setPricingEngine(engine);
                BOOST_CHECK_SMALL(option.NPV() - c.expected, c.tolerance);
            }
        }
    }

    for (const auto& [type, tolerance] :
         {std::make_pair(DoubleBarrier::KIKO, 0.001), std::make_pair(DoubleBarrier::KOKI, 0.01)})
    {
        BOOST_TEST_CONTEXT("plain lattice, " << type)
        {
            DoubleBarrierOption option(type, 80.0, 120.0, 0.0, cash, european);
            option.setPricingEngine(
                ext::make_shared<BinomialDoubleBarrierEngine<CoxRossRubinstein, DiscretizedDoubleBarrierOption>>(
                    process, 1000));
            const Real even = option.NPV();
            option.setPricingEngine(
                ext::make_shared<BinomialDoubleBarrierEngine<CoxRossRubinstein, DiscretizedDoubleBarrierOption>>(
                    process, 1001));
            BOOST_CHECK_SMALL(option.NPV() - even, tolerance);
        }
    }

    VanillaOption vanilla(cash, european);
    vanilla.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
    const Real expected = vanilla.NPV();
    const auto aroundTheStrike = [&](auto tree, const std::string& name)
    {
        using T = typename decltype(tree)::type;
        for (Size steps : {1001, 1000})
        {
            const std::vector<std::pair<std::string, ext::shared_ptr<PricingEngine>>> engines = {
                {"plain",
                 ext::make_shared<BinomialDoubleBarrierEngine<T, DiscretizedDoubleBarrierOption>>(process, steps)},
                {"Derman-Kani",
                 ext::make_shared<BinomialDoubleBarrierEngine<T, DiscretizedDermanKaniDoubleBarrierOption>>(process,
                                                                                                            steps)}};
            for (const auto& [lattice, engine] : engines)
            {
                BOOST_TEST_CONTEXT(name << " tree, " << lattice << " lattice, " << steps << " steps")
                {
                    DoubleBarrierOption knockOut(DoubleBarrier::KnockOut, 80.0, 120.0, 0.0, cash, european);
                    DoubleBarrierOption knockIn(DoubleBarrier::KnockIn, 80.0, 120.0, 0.0, cash, european);
                    knockOut.setPricingEngine(engine);
                    knockIn.setPricingEngine(engine);
                    BOOST_CHECK_SMALL(knockOut.NPV() + knockIn.NPV() - expected, 1.0e-6);
                }
            }
        }
    };
    aroundTheStrike(std::type_identity<LeisenReimer>(), "Leisen-Reimer");
    aroundTheStrike(std::type_identity<Joshi4>(), "Joshi");
}

BOOST_AUTO_TEST_CASE(testBinomialKnockOutPaysNothingPastItsBarriers)
{
    BOOST_TEST_MESSAGE("Testing that the binomial double knock-outs count no jump at or past their barriers...");

    // As in BarrierOptionTests' case of the same name, knocked out at 80 and 120: a cash-or-nothing call struck at or
    // above 120, or a put struck at or below 80, is worth 0, and came out at up to 0.049 at 95 to 105 steps (#473); a
    // put struck at 120, or a call struck at 80, pays on every path that survives, as one struck far past the barrier
    // does, and on a tree that isn't built around the strike the two agree to the bit.
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto european = ext::make_shared<EuropeanExercise>(today + 365);
    const auto cash = [](Option::Type type, Real strike)
    { return ext::make_shared<CashOrNothingPayoff>(type, strike, 10.0); };

    const auto check = [&](auto tree, const std::string& name, bool builtAroundTheStrike)
    {
        using T = typename decltype(tree)::type;
        for (Size steps = 95; steps <= 105; ++steps)
        {
            const std::vector<std::pair<std::string, ext::shared_ptr<PricingEngine>>> engines = {
                {"plain",
                 ext::make_shared<BinomialDoubleBarrierEngine<T, DiscretizedDoubleBarrierOption>>(process, steps)},
                {"Derman-Kani",
                 ext::make_shared<BinomialDoubleBarrierEngine<T, DiscretizedDermanKaniDoubleBarrierOption>>(process,
                                                                                                            steps)}};
            for (const auto& [lattice, engine] : engines)
            {
                const auto price = [&](const ext::shared_ptr<StrikedTypePayoff>& payoff)
                {
                    DoubleBarrierOption option(DoubleBarrier::KnockOut, 80.0, 120.0, 0.0, payoff, european);
                    option.setPricingEngine(engine);
                    return option.NPV();
                };
                BOOST_TEST_CONTEXT(name << " tree, " << lattice << " lattice, " << steps << " steps")
                {
                    for (Real past : {0.0, 0.2, 0.5})
                    {
                        BOOST_CHECK_EQUAL(price(cash(Option::Call, 120.0 + past)), 0.0);
                        BOOST_CHECK_EQUAL(price(cash(Option::Put, 80.0 - past)), 0.0);
                    }
                    if (!builtAroundTheStrike)
                    {
                        BOOST_CHECK_EQUAL(price(cash(Option::Put, 120.0)), price(cash(Option::Put, 200.0)));
                        BOOST_CHECK_EQUAL(price(cash(Option::Call, 80.0)), price(cash(Option::Call, 40.0)));
                    }
                }
            }
        }
    };
    check(std::type_identity<CoxRossRubinstein>(), "Cox-Ross-Rubinstein", false);
    check(std::type_identity<JarrowRudd>(), "Jarrow-Rudd", false);
    check(std::type_identity<Tian>(), "Tian", false);
    check(std::type_identity<LeisenReimer>(), "Leisen-Reimer", true);
    check(std::type_identity<Joshi4>(), "Joshi", true);
}

BOOST_AUTO_TEST_CASE(testBinomialEvenStepsOnTreesBuiltAroundTheStrike)
{
    BOOST_TEST_MESSAGE("Testing the binomial double barrier engine at an even number of steps on trees built around "
                       "the strike...");

    // As in EuropeanOptionTests' case of the same name: Leisen-Reimer and Joshi trees, and their extended versions,
    // take an odd number of steps, one more than an even number given, and so do the lattices, so an even number
    // prices as one more, to the bit, on both lattices (#472).
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.02, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto european = ext::make_shared<EuropeanExercise>(today + 365);
    const struct
    {
        std::string name;
        DoubleBarrier::Type type;
        ext::shared_ptr<StrikedTypePayoff> payoff;
    } cases[] = {
        {"knock-out call", DoubleBarrier::KnockOut, ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0)},
        {"knock-in put", DoubleBarrier::KnockIn, ext::make_shared<PlainVanillaPayoff>(Option::Put, 100.0)},
        {"knock-out cash-or-nothing call", DoubleBarrier::KnockOut,
         ext::make_shared<CashOrNothingPayoff>(Option::Call, 110.0, 10.0)},
    };

    const auto check = [&](auto tree, const std::string& name)
    {
        using T = typename decltype(tree)::type;
        for (Size steps : {10, 100})
        {
            const std::vector<std::pair<std::string, std::function<ext::shared_ptr<PricingEngine>(Size)>>> engines = {
                {"plain",
                 [&](Size n)
                 {
                     return ext::make_shared<BinomialDoubleBarrierEngine<T, DiscretizedDoubleBarrierOption>>(process,
                                                                                                             n);
                 }},
                {"Derman-Kani", [&](Size n)
                 {
                     return ext::make_shared<BinomialDoubleBarrierEngine<T, DiscretizedDermanKaniDoubleBarrierOption>>(
                         process, n);
                 }}};
            for (const auto& [lattice, engine] : engines)
            {
                for (const auto& c : cases)
                {
                    BOOST_TEST_CONTEXT(name << " tree, " << lattice << " lattice, " << steps << " steps, " << c.name)
                    {
                        DoubleBarrierOption even(c.type, 80.0, 120.0, 0.0, c.payoff, european);
                        DoubleBarrierOption odd(c.type, 80.0, 120.0, 0.0, c.payoff, european);
                        even.setPricingEngine(engine(steps));
                        odd.setPricingEngine(engine(steps + 1));
                        BOOST_CHECK_EQUAL(even.NPV(), odd.NPV());
                        BOOST_CHECK_EQUAL(even.delta(), odd.delta());
                        BOOST_CHECK_EQUAL(even.gamma(), odd.gamma());
                        BOOST_CHECK_EQUAL(even.theta(), odd.theta());
                    }
                }
            }
        }
    };
    check(std::type_identity<LeisenReimer>(), "Leisen-Reimer");
    check(std::type_identity<Joshi4>(), "Joshi");
    check(std::type_identity<ExtendedLeisenReimer>(), "extended Leisen-Reimer");
    check(std::type_identity<ExtendedJoshi4>(), "extended Joshi");
}

BOOST_AUTO_TEST_CASE(testBinomialEngineDefaultsToTheDermanKaniLattice)
{
    BOOST_TEST_MESSAGE("Testing that the binomial double-barrier engine takes Derman and Kani's lattice by default...");

    // Until #506 BinomialDoubleBarrierEngine took the plain lattice by default, which knocks out, or in, at the first
    // node at or past a barrier: on a Cox-Ross-Rubinstein tree at 950 to 1,050 steps, a double knock-out call struck at
    // 100 inside 80 and 120 came out up to 0.1355 above its value of 1.1147, where Derman and Kani's lattice is within
    // 0.0057.  The default now prices as Derman and Kani's lattice, to the bit, on every barrier type.
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto european = ext::make_shared<EuropeanExercise>(today + 365);
    const auto byDefault = ext::make_shared<BinomialDoubleBarrierEngine<CoxRossRubinstein>>(process, 1000);
    const auto dermanKani =
        ext::make_shared<BinomialDoubleBarrierEngine<CoxRossRubinstein, DiscretizedDermanKaniDoubleBarrierOption>>(
            process, 1000);
    const std::pair<std::string, ext::shared_ptr<StrikedTypePayoff>> payoffs[] = {
        {"call struck at 100", ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0)},
        {"put struck at 100", ext::make_shared<PlainVanillaPayoff>(Option::Put, 100.0)},
        {"cash-or-nothing call paying 10", ext::make_shared<CashOrNothingPayoff>(Option::Call, 100.0, 10.0)}};
    for (const auto type : {DoubleBarrier::KnockIn, DoubleBarrier::KnockOut, DoubleBarrier::KIKO, DoubleBarrier::KOKI})
    {
        for (const auto& [name, payoff] : payoffs)
        {
            BOOST_TEST_CONTEXT(type << ", " << name)
            {
                try
                {
                    DoubleBarrierOption option(type, 80.0, 120.0, 0.0, payoff, european);
                    option.setPricingEngine(byDefault);
                    const Real npv = option.NPV();
                    option.setPricingEngine(dermanKani);
                    BOOST_CHECK_EQUAL(npv, option.NPV());
                }
                catch (std::exception& e)
                {
                    BOOST_ERROR("refused with \"" << e.what() << "\"");
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testDermanKaniLatticeOnEveryBarrierType)
{
    BOOST_TEST_MESSAGE("Testing Derman and Kani's double-barrier lattice on knock-in, knock-out, KIKO and KOKI "
                       "options...");

    // Derman and Kani's lattice interpolates the value next to a barrier toward the value on it: the vanilla's at a
    // knock-in barrier and the rebate at a knock-out one.  Until #506 it refused KIKO and KOKI options, which take the
    // knock-in's rule at one barrier and the knock-out's at the other.  Spot 100, r 5 %, q 0 and a volatility of 20 %
    // over a year, barriers at 80 and 120, no rebate; the engine's default lattice on a Cox-Ross-Rubinstein tree at
    // 1,000 and 1,001 steps.  The knock-ins and knock-outs are checked against AnalyticDoubleBarrierEngine, the
    // cash-or-nothing call's from its calls by central differences, extrapolated, and as the European one less the
    // knock-out.  The KIKO and KOKI values are a Crank-Nicolson solution in ln S between the barriers on 8,000 nodes
    // and 8,000 steps, started by implicit half-steps from each cell's average payoff, which takes the vanilla's
    // Black-Scholes value at a knock-in barrier and 0 at a knock-out one.  It is within 1.3e-7 of one on 4,000 nodes
    // and 4,000 steps, and within 4.1e-8 of the analytic engine on the knock-in and knock-out calls and puts here.
    // The lattice is within 0.0042 of every value, where the plain lattice is from 0.0052 to 0.085 off.  Without a
    // rebate a KIKO and a KOKI option add up to a knock-in, as the first barrier touched knocks one in and the other
    // out, and the lattice keeps that to rounding.
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    const auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto european = ext::make_shared<EuropeanExercise>(today + 365);
    const auto analytic = ext::make_shared<AnalyticDoubleBarrierEngine>(process);
    const auto analyticValue = [&](DoubleBarrier::Type type, Option::Type optionType, Real strike)
    {
        DoubleBarrierOption option(type, 80.0, 120.0, 0.0, ext::make_shared<PlainVanillaPayoff>(optionType, strike),
                                   european);
        option.setPricingEngine(analytic);
        return option.NPV();
    };
    const auto digital = [&](Real h)
    {
        return (analyticValue(DoubleBarrier::KnockOut, Option::Call, 100.0 - h) -
                analyticValue(DoubleBarrier::KnockOut, Option::Call, 100.0 + h)) /
               (2.0 * h);
    };
    const Real cashKnockOut = 10.0 * (4.0 * digital(0.01) - digital(0.02)) / 3.0;
    const auto cash = ext::make_shared<CashOrNothingPayoff>(Option::Call, 100.0, 10.0);
    VanillaOption cashEuropean(cash, european);
    cashEuropean.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));

    const struct
    {
        DoubleBarrier::Type type;
        Real call, put, cash;
    } expected[] = {{DoubleBarrier::KnockOut, analyticValue(DoubleBarrier::KnockOut, Option::Call, 100.0),
                     analyticValue(DoubleBarrier::KnockOut, Option::Put, 100.0), cashKnockOut},
                    {DoubleBarrier::KnockIn, analyticValue(DoubleBarrier::KnockIn, Option::Call, 100.0),
                     analyticValue(DoubleBarrier::KnockIn, Option::Put, 100.0), cashEuropean.NPV() - cashKnockOut},
                    {DoubleBarrier::KIKO, 0.09912076, 3.90153807, 0.12701600},
                    {DoubleBarrier::KOKI, 9.23678095, 0.21330322, 3.60496696}};
    const ext::shared_ptr<StrikedTypePayoff> payoffs[] = {ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                                          ext::make_shared<PlainVanillaPayoff>(Option::Put, 100.0),
                                                          cash};
    const std::string names[] = {"call struck at 100", "put struck at 100", "cash-or-nothing call paying 10"};
    const Real tolerance = 0.005;
    for (Size steps : {1000, 1001})
    {
        const auto engine = ext::make_shared<BinomialDoubleBarrierEngine<CoxRossRubinstein>>(process, steps);
        const auto price = [&](DoubleBarrier::Type type, const ext::shared_ptr<StrikedTypePayoff>& payoff)
        {
            DoubleBarrierOption option(type, 80.0, 120.0, 0.0, payoff, european);
            option.setPricingEngine(engine);
            return option.NPV();
        };
        for (const auto& row : expected)
        {
            const Real values[] = {row.call, row.put, row.cash};
            for (Size k = 0; k < 3; ++k)
            {
                BOOST_TEST_CONTEXT(steps << " steps, " << row.type << ", " << names[k])
                {
                    try
                    {
                        const Real npv = price(row.type, payoffs[k]);
                        BOOST_TEST_MESSAGE("    " << steps << " steps, " << row.type << ", " << names[k] << ": " << npv
                                                  << " against " << values[k] << ", " << npv - values[k]);
                        BOOST_CHECK_SMALL(npv - values[k], tolerance);
                    }
                    catch (std::exception& e)
                    {
                        BOOST_ERROR("refused with \"" << e.what() << "\"");
                    }
                }
            }
        }
        for (Size k = 0; k < 3; ++k)
        {
            BOOST_TEST_CONTEXT(steps << " steps, KIKO and KOKI against the knock-in, " << names[k])
            {
                try
                {
                    BOOST_CHECK_SMALL(price(DoubleBarrier::KIKO, payoffs[k]) + price(DoubleBarrier::KOKI, payoffs[k]) -
                                          price(DoubleBarrier::KnockIn, payoffs[k]),
                                      1.0e-10);
                }
                catch (std::exception& e)
                {
                    BOOST_ERROR("refused with \"" << e.what() << "\"");
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBinomialAmericanKnockOutExercisedOnItsBarriers)
{
    BOOST_TEST_MESSAGE("Testing that the binomial double barrier engine lets an American knock-out be exercised as a "
                       "barrier is reached...");

    // The holder of an American knock-out exercises on reaching a barrier where that pays more than the rebate, so the
    // value just inside a barrier tends to the better of the two.  Until #511 both lattices took the rebate there: on a
    // Cox-Ross-Rubinstein tree at 1,000 and 1,001 steps the plain lattice was 0.017 to 0.020 below a call struck at 90
    // inside 80 and 120, and Derman and Kani's was 0.31 below a call struck at 100 inside 80 and 120 and 0.47 below
    // one inside 90 and 110.  They are within 0.0022 and 0.0032.  The expected values solve the obstacle problem in
    // ln S between the barriers by implicit steps, with the exercise value projected after each and the better of the
    // rebate and exercising there on each barrier, on 8,000 nodes at 32,000 and 64,000 steps, extrapolated; on 16,000
    // nodes they move by 5e-8, and solved with the rebate on the barriers they agree within 5e-5.  The last two rows
    // are first exercisable half a year in, and before then a barrier pays the rebate: solved so on 8,000 nodes at
    // 32,120 and 64,240 steps, extrapolated, the value moves by 5.4e-8 on 16,000 nodes.  The plain lattice is up to
    // 0.038 above it, since its barriers are in effect at the next nodes out until then, and Derman and Kani's within
    // 0.0047.  Each tolerance is about three times the largest error measured.
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual365Fixed();
    auto process = ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
        Handle<YieldTermStructure>(flatRate(today, 0.05, dc)), Handle<BlackVolTermStructure>(flatVol(today, 0.20, dc)));
    const auto american = ext::make_shared<AmericanExercise>(today, today + 365);
    const auto later = ext::make_shared<AmericanExercise>(today + 182, today + 365);
    const auto engine = [&](bool dermanKani, Size steps) -> ext::shared_ptr<PricingEngine>
    {
        if (dermanKani)
            return ext::make_shared<
                BinomialDoubleBarrierEngine<CoxRossRubinstein, DiscretizedDermanKaniDoubleBarrierOption>>(process,
                                                                                                          steps);
        return ext::make_shared<BinomialDoubleBarrierEngine<CoxRossRubinstein, DiscretizedDoubleBarrierOption>>(process,
                                                                                                                steps);
    };
    const struct
    {
        bool dermanKani, fromHalfAYear;
        Real strike, lower, upper, expected, tolerance;
    } cases[] = {{false, false, 90.0, 80.0, 120.0, 15.40913192, 0.007},
                 {true, false, 100.0, 80.0, 120.0, 9.13156972, 0.01},
                 {true, false, 100.0, 90.0, 110.0, 5.52443377, 0.01},
                 {false, true, 100.0, 80.0, 120.0, 4.70408363, 0.12},
                 {true, true, 100.0, 80.0, 120.0, 4.70408363, 0.015}};
    for (const auto& c : cases)
    {
        for (Size steps : {1000, 1001})
        {
            BOOST_TEST_CONTEXT((c.dermanKani ? "Derman-Kani" : "plain")
                               << " lattice, call struck at " << c.strike << " inside " << c.lower << " and " << c.upper
                               << (c.fromHalfAYear ? " exercisable from half a year in, " : ", ") << steps << " steps")
            {
                DoubleBarrierOption option(DoubleBarrier::KnockOut, c.lower, c.upper, 0.0,
                                           ext::make_shared<PlainVanillaPayoff>(Option::Call, c.strike),
                                           c.fromHalfAYear ? later : american);
                option.setPricingEngine(engine(c.dermanKani, steps));
                BOOST_CHECK_SMALL(option.NPV() - c.expected, c.tolerance);
            }
        }
    }

    // At the first exercise time, where that is after today, a knocked-out node holds the mean of the rebate and
    // exercising on the barrier, so that the window opens on the barriers with the exercise inside them.  At 1,050
    // steps a node lies just past the upper barrier, at 120.34, at every even step, and a first exercise date on day
    // 181, 182 or 184 falls on step 521, 524 or 529: only day 182's step has one there, and on the lower barrier the
    // call pays the rebate whatever the rule.  With no rebate and with a rebate of 10, its price lies on the line
    // through the other two, in steps, within 1.3e-4; with the rebate alone or exercising alone there, the window would
    // open on the barrier a step late or early, and with no rebate the price would be up to 0.0096 below the line or
    // 0.0094 above it.
    for (bool dermanKani : {false, true})
    {
        for (Real rebate : {0.0, 10.0})
        {
            BOOST_TEST_CONTEXT((dermanKani ? "Derman-Kani" : "plain")
                               << " lattice, call struck at 100 inside 80 and 120 with a rebate of " << rebate
                               << ", first exercisable on day 182")
            {
                const auto price = [&](Integer day)
                {
                    DoubleBarrierOption option(DoubleBarrier::KnockOut, 80.0, 120.0, rebate,
                                               ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                                               ext::make_shared<AmericanExercise>(today + day, today + 365));
                    option.setPricingEngine(engine(dermanKani, 1050));
                    return option.NPV();
                };
                const Real before = price(181), on = price(182), after = price(184);
                BOOST_CHECK_SMALL(on - (before + (524.0 - 521.0) / (529.0 - 521.0) * (after - before)), 4e-4);
            }
        }
    }

    // With the spot on a barrier the engine takes the barrier as reached at once, so an American knock-out there is
    // exercised on it where it can be, and pays the rebate where it can't yet: a call struck at 90 inside 100 and 120
    // with a rebate of 3 is worth 10 exercisable from today, and 3 from half a year in.
    for (bool dermanKani : {false, true})
    {
        for (bool fromHalfAYear : {false, true})
        {
            BOOST_TEST_CONTEXT((dermanKani ? "Derman-Kani" : "plain")
                               << " lattice, call struck at 90 inside 100 and 120 with the spot on the lower barrier"
                               << (fromHalfAYear ? ", exercisable from half a year in" : ""))
            {
                DoubleBarrierOption option(DoubleBarrier::KnockOut, 100.0, 120.0, 3.0,
                                           ext::make_shared<PlainVanillaPayoff>(Option::Call, 90.0),
                                           fromHalfAYear ? later : american);
                option.setPricingEngine(engine(dermanKani, 1000));
                BOOST_CHECK_SMALL(option.NPV() - (fromHalfAYear ? 3.0 : 10.0), 1e-12);
            }
        }
    }

    // Only an American knock-out is exercised on its barriers: knockOutExerciseShare() is 0 for every other barrier
    // type and exercise.  A knock-in, KIKO or KOKI option can't be exercised before it knocks in, and once it has, a
    // call on a stock paying no dividends isn't exercised early, so the American call is worth the European one.  So is
    // a Bermudan knock-out call struck at the spot and exercisable today and at expiry, since exercising today pays
    // nothing.  On both lattices, with no rebate and with a rebate of 3, each prices as the European one to the bit;
    // the checks allow 1e-12.
    const auto european = ext::make_shared<EuropeanExercise>(today + 365);
    const auto todayAndExpiry = ext::make_shared<BermudanExercise>(std::vector<Date>{today, today + 365});
    for (bool dermanKani : {false, true})
    {
        for (Real rebate : {0.0, 3.0})
        {
            const auto price = [&](DoubleBarrier::Type type, const ext::shared_ptr<Exercise>& exercise)
            {
                DoubleBarrierOption option(type, 80.0, 120.0, rebate,
                                           ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0), exercise);
                option.setPricingEngine(engine(dermanKani, 1000));
                return option.NPV();
            };
            for (DoubleBarrier::Type type : {DoubleBarrier::KnockIn, DoubleBarrier::KIKO, DoubleBarrier::KOKI})
            {
                BOOST_TEST_CONTEXT((dermanKani ? "Derman-Kani" : "plain")
                                   << " lattice, " << type << " call struck at 100 inside 80 and 120 with a rebate of "
                                   << rebate)
                {
                    BOOST_CHECK_SMALL(price(type, american) - price(type, european), 1e-12);
                }
            }
            BOOST_TEST_CONTEXT((dermanKani ? "Derman-Kani" : "plain")
                               << " lattice, Bermudan knock-out call struck at 100 inside 80 and 120 with a rebate of "
                               << rebate)
            {
                BOOST_CHECK_SMALL(
                    price(DoubleBarrier::KnockOut, todayAndExpiry) - price(DoubleBarrier::KnockOut, european), 1e-12);
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
