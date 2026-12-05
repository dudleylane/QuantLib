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
#include <ql/exercise.hpp>
#include <ql/experimental/barrieroption/suowangdoublebarrierengine.hpp>
#include <ql/instruments/asianoption.hpp>
#include <ql/instruments/barrieroption.hpp>
#include <ql/instruments/complexchooseroption.hpp>
#include <ql/instruments/doublebarrieroption.hpp>
#include <ql/instruments/europeanoption.hpp>
#include <ql/instruments/holderextensibleoption.hpp>
#include <ql/instruments/lookbackoption.hpp>
#include <ql/instruments/partialtimebarrieroption.hpp>
#include <ql/instruments/softbarrieroption.hpp>
#include <ql/instruments/vanillaoption.hpp>
#include <ql/pricingengines/asian/continuousarithmeticasianlevyengine.hpp>
#include <ql/pricingengines/barrier/analyticbarrierengine.hpp>
#include <ql/pricingengines/barrier/analyticdoublebarrierengine.hpp>
#include <ql/pricingengines/barrier/analyticpartialtimebarrieroptionengine.hpp>
#include <ql/pricingengines/barrier/analyticsoftbarrierengine.hpp>
#include <ql/pricingengines/exotic/analyticcomplexchooserengine.hpp>
#include <ql/pricingengines/exotic/analyticholderextensibleoptionengine.hpp>
#include <ql/pricingengines/lookback/analyticcontinuousfixedlookback.hpp>
#include <ql/pricingengines/lookback/analyticcontinuousfloatinglookback.hpp>
#include <ql/pricingengines/lookback/analyticcontinuouspartialfixedlookback.hpp>
#include <ql/pricingengines/lookback/analyticcontinuouspartialfloatinglookback.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/cashdividendeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/qdfpamericanengine.hpp>
#include <ql/pricingengines/vanilla/qdplusamericanengine.hpp>
#include <ql/processes/blackscholesprocess.hpp>
#include <ql/quotes/simplequote.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/time/calendars/nullcalendar.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(RiskFreeClockTests)

namespace
{

    // An engine on a GeneralizedBlackScholesProcess times a date as the risk-free curve's day counter does.  The
    // engines below read the volatility and the dividend curve at that time, which on their own day counters is another
    // date, or took them per year of their own day counters beside a risk-free rate per year of its own (#468, #469).
    // Each market here has the spot at 100, a volatility on Actual365Fixed, and curves at 5 % and 2 %, continuous, that
    // discount to every date alike: on Actual365Fixed, or on Actual360 at the rate that discounts as the Actual365Fixed
    // one does.  So each option has one price on all four.  Every structure starts today: where the dividend curve or
    // the volatility starts later, the engines read it as if it started with the risk-free curve (#518).
    using ClockProcess = ext::shared_ptr<GeneralizedBlackScholesProcess>;
    using ClockPricer = std::function<Real(const ClockProcess&)>;

    ClockProcess clockProcess(const DayCounter& riskFree, const DayCounter& dividend, Volatility vol)
    {
        const Date today = Settings::instance().evaluationDate();
        const auto curve = [&today](Rate rate, const DayCounter& dc)
        {
            return Handle<YieldTermStructure>(
                ext::make_shared<FlatForward>(today, rate / dc.yearFraction(today, today + 365), dc, Continuous));
        };
        return ext::make_shared<GeneralizedBlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), curve(0.02, dividend), curve(0.05, riskFree),
            Handle<BlackVolTermStructure>(
                ext::make_shared<BlackConstantVol>(today, NullCalendar(), vol, Actual365Fixed())));
    }

    // The risk-free and the dividend curves' day counters, Actual365Fixed's market first.
    std::vector<std::pair<DayCounter, DayCounter>> clockMarkets()
    {
        return {{Actual365Fixed(), Actual365Fixed()},
                {Actual360(), Actual360()},
                {Actual360(), Actual365Fixed()},
                {Actual365Fixed(), Actual360()}};
    }

    // Within 1e-12 of the expected value, relatively, or absolutely where that is below 1.
    void checkClockClose(Real calculated, Real expected)
    {
        BOOST_REQUIRE(std::isfinite(expected));
        BOOST_CHECK_SMALL(calculated - expected, 1.0e-12 * std::max(std::fabs(expected), 1.0));
    }

    // The price on each market is the price on Actual365Fixed's.
    void checkOnEveryClock(const std::string& name, const ClockPricer& price, Volatility vol)
    {
        BOOST_TEST_CONTEXT(name << ", at a volatility of " << vol * 100 << " %")
        {
            const auto markets = clockMarkets();
            const Real expected = price(clockProcess(markets[0].first, markets[0].second, vol));
            for (Size i = 1; i < markets.size(); ++i)
            {
                BOOST_TEST_CONTEXT("the risk-free curve on " << markets[i].first.name() << " and the dividend curve on "
                                                             << markets[i].second.name())
                {
                    checkClockClose(price(clockProcess(markets[i].first, markets[i].second, vol)), expected);
                }
            }
        }
    }

    ext::shared_ptr<StrikedTypePayoff> clockPayoff(Option::Type type, Real strike)
    {
        return ext::make_shared<PlainVanillaPayoff>(type, strike);
    }

    ext::shared_ptr<Exercise> clockExercise(Integer days)
    {
        return ext::make_shared<EuropeanExercise>(Date(Settings::instance().evaluationDate()) + days);
    }

    // A barrier option the spot can't reach is the European option, on each market.
    void checkNeverReachedOnEveryClock(
        const std::string& name, const ClockPricer& price, Option::Type type, Real strike, Volatility vol)
    {
        BOOST_TEST_CONTEXT(name << ", at a volatility of " << vol * 100 << " %")
        {
            for (const auto& [riskFree, dividend] : clockMarkets())
            {
                BOOST_TEST_CONTEXT("the risk-free curve on " << riskFree.name() << " and the dividend curve on "
                                                             << dividend.name())
                {
                    const ClockProcess process = clockProcess(riskFree, dividend, vol);
                    EuropeanOption european(ext::make_shared<PlainVanillaPayoff>(type, strike), clockExercise(365));
                    european.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
                    checkClockClose(price(process), european.NPV());
                }
            }
        }
    }

    // in the money, for the options exercised today
    Real strikeInTheMoney(Option::Type type)
    {
        return type == Option::Call ? 90.0 : 110.0;
    }

}

BOOST_AUTO_TEST_CASE(testDoubleBarrierEnginesOnEveryClock)
{
    BOOST_TEST_MESSAGE("Testing the analytic double-barrier engines on curves that count days otherwise...");

    // AnalyticDoubleBarrierEngine and SuoWangDoubleBarrierEngine read the volatility and the dividend curve at the
    // risk-free curve's time to the exercise date, and took the volatility per year of its own day counter (#468).  On
    // these markets their prices were up to 1.9e-2 apart, relatively, and a corridor the spot can't leave was priced up
    // to 0.063 off the European option, 0.027 at zero volatility.  At zero volatility Suo and Wang's engine also gave
    // up to 0.027 for a knock-in at 90 and 110, which the spot, on its forward, never reaches.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    Settings::instance().includeReferenceDateEvents() = true; // for the options exercised today

    for (Option::Type type : {Option::Call, Option::Put})
    {
        for (bool suoWang : {false, true})
        {
            BOOST_TEST_CONTEXT((suoWang ? "SuoWangDoubleBarrierEngine, " : "AnalyticDoubleBarrierEngine, ") << type)
            {
                const auto price = [type, suoWang](DoubleBarrier::Type barrierType, Real lo, Real hi, Real rebate,
                                                   Real strike, Integer days) -> ClockPricer
                {
                    return [=](const ClockProcess& process)
                    {
                        DoubleBarrierOption option(barrierType, lo, hi, rebate, clockPayoff(type, strike),
                                                   clockExercise(days));
                        if (suoWang)
                            option.setPricingEngine(ext::make_shared<SuoWangDoubleBarrierEngine>(process));
                        else
                            option.setPricingEngine(ext::make_shared<AnalyticDoubleBarrierEngine>(process));
                        return option.NPV();
                    };
                };
                for (Volatility vol : {0.20, 0.0})
                {
                    checkOnEveryClock("knock-out at 80 and 120",
                                      price(DoubleBarrier::KnockOut, 80.0, 120.0, 0.0, 100.0, 365), vol);
                    checkOnEveryClock("knock-in at 90 and 110",
                                      price(DoubleBarrier::KnockIn, 90.0, 110.0, 0.0, 100.0, 365), vol);
                    checkOnEveryClock("knock-out at 80 and 120 with a rebate",
                                      price(DoubleBarrier::KnockOut, 80.0, 120.0, 3.0, 100.0, 365), vol);
                    checkOnEveryClock("knock-in at 90 and 110 with a rebate",
                                      price(DoubleBarrier::KnockIn, 90.0, 110.0, 3.0, 100.0, 365), vol);
                    checkNeverReachedOnEveryClock("knock-out at 1 and 10000",
                                                  price(DoubleBarrier::KnockOut, 1.0, 10000.0, 0.0, 100.0, 365), type,
                                                  100.0, vol);
                }
                checkOnEveryClock("knock-out at 80 and 120 exercised today",
                                  price(DoubleBarrier::KnockOut, 80.0, 120.0, 0.0, strikeInTheMoney(type), 0), 0.20);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBarrierEnginesOnEveryClock)
{
    BOOST_TEST_MESSAGE("Testing the analytic barrier engines on curves that count days otherwise...");

    // AnalyticBarrierEngine took each curve's zero rate, and the volatility, per year of its own day counter, so its
    // drift mixed three clocks (#469); AnalyticSoftBarrierEngine and AnalyticPartialTimeBarrierOptionEngine read the
    // volatility and the dividend curve at the risk-free curve's time (#468).  On these markets their prices were up to
    // 4.8e-3, 2.0e-2 and 1.8e-2 apart, relatively, and a barrier the spot can't reach was priced up to 4.4e-5 off the
    // European option.  A put on a partial-time barrier is priced as a call on the two curves exchanged.  At a cover
    // date of today no span gives the volatility per year; the engine takes it per year of the span to the exercise
    // date, and a volatility per year of no span had the prices up to 1.1e-2 apart.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    Settings::instance().includeReferenceDateEvents() = true; // for the options exercised today

    for (Option::Type type : {Option::Call, Option::Put})
    {
        BOOST_TEST_CONTEXT(type)
        {
            const auto barrier = [type](Barrier::Type barrierType, Real h, Real rebate, Real strike,
                                        Integer days) -> ClockPricer
            {
                return [=](const ClockProcess& process)
                {
                    BarrierOption option(barrierType, h, rebate, clockPayoff(type, strike), clockExercise(days));
                    option.setPricingEngine(ext::make_shared<AnalyticBarrierEngine>(process));
                    return option.NPV();
                };
            };
            const auto soft = [type](Barrier::Type barrierType, Real lo, Real hi) -> ClockPricer
            {
                return [=](const ClockProcess& process)
                {
                    SoftBarrierOption option(barrierType, lo, hi, clockPayoff(type, 100.0), clockExercise(365));
                    option.setPricingEngine(ext::make_shared<AnalyticSoftBarrierEngine>(process));
                    return option.NPV();
                };
            };
            const auto partial = [type](Barrier::Type barrierType, PartialBarrier::Range range,
                                        Integer coverDays) -> ClockPricer
            {
                return [=](const ClockProcess& process)
                {
                    PartialTimeBarrierOption option(barrierType, range, 90.0, 0.0,
                                                    Date(Settings::instance().evaluationDate()) + coverDays,
                                                    clockPayoff(type, 100.0), clockExercise(365));
                    option.setPricingEngine(ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process));
                    return option.NPV();
                };
            };

            for (Volatility vol : {0.20, 0.0})
            {
                // The forward rises through 102 in about eight months, and never reaches 98.
                checkOnEveryClock("down-and-out at 90 with a rebate", barrier(Barrier::DownOut, 90.0, 3.0, 100.0, 365),
                                  vol);
                checkOnEveryClock("up-and-out at 115 with a rebate", barrier(Barrier::UpOut, 115.0, 3.0, 100.0, 365),
                                  vol);
                checkOnEveryClock("down-and-in at 90", barrier(Barrier::DownIn, 90.0, 0.0, 100.0, 365), vol);
                checkOnEveryClock("up-and-in at 115", barrier(Barrier::UpIn, 115.0, 0.0, 100.0, 365), vol);
                checkOnEveryClock("up-and-out at 102 with a rebate", barrier(Barrier::UpOut, 102.0, 3.0, 100.0, 365),
                                  vol);
                checkOnEveryClock("down-and-out at 98 with a rebate", barrier(Barrier::DownOut, 98.0, 3.0, 100.0, 365),
                                  vol);
                checkOnEveryClock("up-and-in at 102 with a rebate", barrier(Barrier::UpIn, 102.0, 3.0, 100.0, 365),
                                  vol);
                checkOnEveryClock("down-and-in at 98 with a rebate", barrier(Barrier::DownIn, 98.0, 3.0, 100.0, 365),
                                  vol);
                checkNeverReachedOnEveryClock("down-and-out at 0.001",
                                              barrier(Barrier::DownOut, 0.001, 0.0, 100.0, 365), type, 100.0, vol);

                if (type == Option::Call)
                {
                    checkOnEveryClock("soft down-and-out at 85 to 95", soft(Barrier::DownOut, 85.0, 95.0), vol);
                    checkOnEveryClock("soft down-and-in at 85 to 95", soft(Barrier::DownIn, 85.0, 95.0), vol);
                }
                else
                {
                    checkOnEveryClock("soft up-and-out at 105 to 115", soft(Barrier::UpOut, 105.0, 115.0), vol);
                    checkOnEveryClock("soft up-and-in at 105 to 115", soft(Barrier::UpIn, 105.0, 115.0), vol);
                }

                checkOnEveryClock("partial-time down-and-out at 90 from the start",
                                  partial(Barrier::DownOut, PartialBarrier::Start, 182), vol);
                checkOnEveryClock("partial-time down-and-in at 90 from the start",
                                  partial(Barrier::DownIn, PartialBarrier::Start, 182), vol);
                checkOnEveryClock("partial-time down-and-out at 90 to the end",
                                  partial(Barrier::DownOut, PartialBarrier::EndB1, 182), vol);
                checkOnEveryClock("partial-time down-and-out at 90 from today",
                                  partial(Barrier::DownOut, PartialBarrier::Start, 0), vol);
                checkOnEveryClock("partial-time down-and-out at 90 to the end from today",
                                  partial(Barrier::DownOut, PartialBarrier::EndB1, 0), vol);
                checkOnEveryClock("partial-time down-and-out at 90 to the end from tomorrow",
                                  partial(Barrier::DownOut, PartialBarrier::EndB1, 1), vol);
                if (type == Option::Put)
                    checkOnEveryClock("partial-time down-and-out at 90 to the end from today, type B2",
                                      partial(Barrier::DownOut, PartialBarrier::EndB2, 0), vol);
            }

            checkOnEveryClock("down-and-out at 80 with a rebate, exercised today",
                              barrier(Barrier::DownOut, 80.0, 3.0, strikeInTheMoney(type), 0), 0.20);
            checkOnEveryClock("up-and-in at 120 with a rebate, exercised today",
                              barrier(Barrier::UpIn, 120.0, 3.0, strikeInTheMoney(type), 0), 0.20);
        }
    }
}

BOOST_AUTO_TEST_CASE(testOtherAnalyticEnginesOnEveryClock)
{
    BOOST_TEST_MESSAGE("Testing the analytic lookback, Asian, chooser, extensible, cash-dividend and QD engines on "
                       "curves that count days otherwise...");

    // Each of these engines read the volatility, and all but the QD and cash-dividend engines the dividend curve, at
    // the risk-free curve's time or per year of its own day counter (#468).  On these markets their prices were up to
    // 1.0e-2 apart, relatively (the lookbacks), 9.6e-3 (Levy's, and 2.2e-2 at zero volatility), 9.4e-3 (the
    // holder-extensible and complex chooser engines), 7.9e-3 (QD+ and QD fixed point) and 7.3e-3 (cash dividends).
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    Settings::instance().includeReferenceDateEvents() = true; // for the options exercised today
    const Date today = Settings::instance().evaluationDate();

    for (Option::Type type : {Option::Call, Option::Put})
    {
        BOOST_TEST_CONTEXT(type)
        {
            // the lookbacks, with windows that start or end today too
            checkOnEveryClock(
                "fixed lookback",
                [type](const ClockProcess& process)
                {
                    ContinuousFixedLookbackOption option(100.0, clockPayoff(type, 100.0), clockExercise(365));
                    option.setPricingEngine(ext::make_shared<AnalyticContinuousFixedLookbackEngine>(process));
                    return option.NPV();
                },
                0.20);
            // The minimum so far, or for a put the maximum, at the spot or 5 from it.  Exercised today with it at the
            // spot, the engine gives NaN, as the lookbacks do at zero volatility (#516), so they run at 20 % only.
            const Real away = type == Option::Call ? 95.0 : 105.0;
            for (const auto& [label, minmax, days] :
                 {std::tuple{"at the spot", 100.0, 365}, std::tuple{"5 from the spot", away, 365},
                  std::tuple{"5 from the spot, exercised today", away, 0}})
            {
                checkOnEveryClock(
                    std::string("floating lookback, its extreme ") + label,
                    [=](const ClockProcess& process)
                    {
                        ContinuousFloatingLookbackOption option(minmax, ext::make_shared<FloatingTypePayoff>(type),
                                                                clockExercise(days));
                        option.setPricingEngine(ext::make_shared<AnalyticContinuousFloatingLookbackEngine>(process));
                        return option.NPV();
                    },
                    0.20);
            }
            for (Integer startDays : {120, 0})
            {
                checkOnEveryClock(
                    "partial fixed lookback from " + std::to_string(startDays) + " days",
                    [=](const ClockProcess& process)
                    {
                        ContinuousPartialFixedLookbackOption option(today + startDays, clockPayoff(type, 100.0),
                                                                    clockExercise(365));
                        option.setPricingEngine(
                            ext::make_shared<AnalyticContinuousPartialFixedLookbackEngine>(process));
                        return option.NPV();
                    },
                    0.20);
            }
            checkOnEveryClock(
                "partial fixed lookback from today, exercised today",
                [=](const ClockProcess& process)
                {
                    ContinuousPartialFixedLookbackOption option(today, clockPayoff(type, strikeInTheMoney(type)),
                                                                clockExercise(0));
                    option.setPricingEngine(ext::make_shared<AnalyticContinuousPartialFixedLookbackEngine>(process));
                    return option.NPV();
                },
                0.20);
            for (Integer endDays : {240, 0})
            {
                checkOnEveryClock(
                    "partial floating lookback to " + std::to_string(endDays) + " days",
                    [=](const ClockProcess& process)
                    {
                        ContinuousPartialFloatingLookbackOption option(100.0, 1.0, today + endDays,
                                                                       ext::make_shared<FloatingTypePayoff>(type),
                                                                       clockExercise(365));
                        option.setPricingEngine(
                            ext::make_shared<AnalyticContinuousPartialFloatingLookbackEngine>(process));
                        return option.NPV();
                    },
                    0.20);
            }

            // Levy's, on a fresh average and on one 90 days old
            for (Volatility vol : {0.20, 0.0})
            {
                checkOnEveryClock(
                    "Levy's, fresh",
                    [=](const ClockProcess& process)
                    {
                        ContinuousAveragingAsianOption option(Average::Arithmetic, today, clockPayoff(type, 100.0),
                                                              clockExercise(365));
                        option.setPricingEngine(ext::make_shared<ContinuousArithmeticAsianLevyEngine>(
                            process, Handle<Quote>(ext::make_shared<SimpleQuote>(100.0))));
                        return option.NPV();
                    },
                    vol);
                checkOnEveryClock(
                    "Levy's, seasoned",
                    [=](const ClockProcess& process)
                    {
                        ContinuousAveragingAsianOption option(Average::Arithmetic, today - 90, clockPayoff(type, 100.0),
                                                              clockExercise(275));
                        option.setPricingEngine(ext::make_shared<ContinuousArithmeticAsianLevyEngine>(
                            process, Handle<Quote>(ext::make_shared<SimpleQuote>(98.0))));
                        return option.NPV();
                    },
                    vol);
            }

            // cash dividends of 2 in two and eight months
            for (Integer days : {365, 0})
            {
                checkOnEveryClock(
                    "cash dividends to " + std::to_string(days) + " days",
                    [=](const ClockProcess& process)
                    {
                        VanillaOption option(clockPayoff(type, days == 0 ? strikeInTheMoney(type) : 100.0),
                                             clockExercise(days));
                        option.setPricingEngine(ext::make_shared<CashDividendEuropeanEngine>(
                            process, DividendVector({today + 60, today + 240}, {2.0, 2.0})));
                        return option.NPV();
                    },
                    0.20);
            }

            // QD+ and QD fixed point, on an American option exercisable to a year from today; exercisable only today,
            // both engines throw (#517)
            for (bool fixedPoint : {false, true})
            {
                checkOnEveryClock(
                    fixedPoint ? "QD fixed point" : "QD+",
                    [=](const ClockProcess& process)
                    {
                        VanillaOption option(clockPayoff(type, 100.0),
                                             ext::make_shared<AmericanExercise>(today, today + 365));
                        if (fixedPoint)
                            option.setPricingEngine(ext::make_shared<QdFpAmericanEngine>(process));
                        else
                            option.setPricingEngine(ext::make_shared<QdPlusAmericanEngine>(process));
                        return option.NPV();
                    },
                    0.20);
            }

            // holder-extensible, extended to 545 days at 105 for a premium of 1, and exercised today
            for (Volatility vol : {0.20, 0.0})
            {
                checkOnEveryClock(
                    "holder-extensible",
                    [=](const ClockProcess& process)
                    {
                        HolderExtensibleOption option(type, 1.0, today + 545, 105.0, clockPayoff(type, 100.0),
                                                      clockExercise(365));
                        option.setPricingEngine(ext::make_shared<AnalyticHolderExtensibleOptionEngine>(process));
                        return option.NPV();
                    },
                    vol);
            }
            checkOnEveryClock(
                "holder-extensible exercised today",
                [=](const ClockProcess& process)
                {
                    HolderExtensibleOption option(type, 1.0, today + 180, 105.0,
                                                  clockPayoff(type, strikeInTheMoney(type)), clockExercise(0));
                    option.setPricingEngine(ext::make_shared<AnalyticHolderExtensibleOptionEngine>(process));
                    return option.NPV();
                },
                0.20);
        }
    }

    // a complex chooser between a call to 365 days at 100 and a put to 300 days at 95, chosen in 90 days or today
    for (Integer choosingDays : {90, 0})
    {
        for (Volatility vol : {0.20, 0.0})
        {
            checkOnEveryClock(
                "complex chooser chosen in " + std::to_string(choosingDays) + " days",
                [=](const ClockProcess& process)
                {
                    ComplexChooserOption option(today + choosingDays, 100.0, 95.0, clockExercise(365),
                                                clockExercise(300));
                    option.setPricingEngine(ext::make_shared<AnalyticComplexChooserEngine>(process));
                    return option.NPV();
                },
                vol);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
