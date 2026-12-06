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
#include <ql/cashflows/dividend.hpp>
#include <ql/exercise.hpp>
#include <ql/experimental/barrieroption/perturbativebarrieroptionengine.hpp>
#include <ql/experimental/barrieroption/suowangdoublebarrierengine.hpp>
#include <ql/experimental/exoticoptions/continuousarithmeticasianvecerengine.hpp>
#include <ql/experimental/variancegamma/fftvanillaengine.hpp>
#include <ql/instruments/asianoption.hpp>
#include <ql/instruments/barrieroption.hpp>
#include <ql/instruments/complexchooseroption.hpp>
#include <ql/instruments/compoundoption.hpp>
#include <ql/instruments/doublebarrieroption.hpp>
#include <ql/instruments/europeanoption.hpp>
#include <ql/instruments/holderextensibleoption.hpp>
#include <ql/instruments/lookbackoption.hpp>
#include <ql/instruments/partialtimebarrieroption.hpp>
#include <ql/instruments/payoffs.hpp>
#include <ql/instruments/simplechooseroption.hpp>
#include <ql/instruments/softbarrieroption.hpp>
#include <ql/instruments/twoassetbarrieroption.hpp>
#include <ql/instruments/twoassetcorrelationoption.hpp>
#include <ql/instruments/vanillaoption.hpp>
#include <ql/instruments/varianceswap.hpp>
#include <ql/pricingengines/asian/analytic_cont_geom_av_price.hpp>
#include <ql/pricingengines/asian/analytic_discr_geom_av_price.hpp>
#include <ql/pricingengines/asian/continuousarithmeticasianlevyengine.hpp>
#include <ql/pricingengines/barrier/analyticbarrierengine.hpp>
#include <ql/pricingengines/barrier/analyticdoublebarrierbinaryengine.hpp>
#include <ql/pricingengines/barrier/analyticdoublebarrierengine.hpp>
#include <ql/pricingengines/barrier/analyticpartialtimebarrieroptionengine.hpp>
#include <ql/pricingengines/barrier/analyticsoftbarrierengine.hpp>
#include <ql/pricingengines/barrier/analytictwoassetbarrierengine.hpp>
#include <ql/pricingengines/exotic/analyticcomplexchooserengine.hpp>
#include <ql/pricingengines/exotic/analyticcompoundoptionengine.hpp>
#include <ql/pricingengines/exotic/analyticholderextensibleoptionengine.hpp>
#include <ql/pricingengines/exotic/analyticsimplechooserengine.hpp>
#include <ql/pricingengines/exotic/analytictwoassetcorrelationengine.hpp>
#include <ql/pricingengines/forward/replicatingvarianceswapengine.hpp>
#include <ql/pricingengines/lookback/analyticcontinuousfixedlookback.hpp>
#include <ql/pricingengines/lookback/analyticcontinuousfloatinglookback.hpp>
#include <ql/pricingengines/lookback/analyticcontinuouspartialfixedlookback.hpp>
#include <ql/pricingengines/lookback/analyticcontinuouspartialfloatinglookback.hpp>
#include <ql/pricingengines/vanilla/analyticdividendeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/cashdividendeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/qdfpamericanengine.hpp>
#include <ql/pricingengines/vanilla/qdplusamericanengine.hpp>
#include <ql/processes/blackscholesprocess.hpp>
#include <ql/quotes/simplequote.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancecurve.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/time/calendars/nullcalendar.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/time/daycounters/thirty360.hpp>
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

    // Within the tolerance of the expected value, relatively, or absolutely where that is below 1.
    void checkClockClose(Real calculated, Real expected, Real tolerance = 1.0e-12)
    {
        BOOST_REQUIRE(std::isfinite(expected));
        BOOST_CHECK_SMALL(calculated - expected, tolerance * std::max(std::fabs(expected), 1.0));
    }

    // What a result is per: a price, or a sensitivity to a curve's rate, which is per year of that curve's day counter.
    // A curve on Actual360 counts the year to come as 365/360 years, so such a sensitivity to it is 365/360 of the one
    // to the same curve on Actual365Fixed.  The volatility is on Actual365Fixed on every market, so a vega and a theta,
    // per year of its day counter, are prices here (#519).
    enum class ClockUnit
    {
        Price,
        PerRiskFreeYear,
        PerDividendYear
    };

    Real clockYear(const DayCounter& dc)
    {
        const Date today = Settings::instance().evaluationDate();
        return dc.yearFraction(today, today + 365);
    }

    // The result on each market is the one on Actual365Fixed's, per its own curve's year.
    void checkOnEveryClock(const std::string& name,
                           const ClockPricer& price,
                           Volatility vol,
                           ClockUnit unit = ClockUnit::Price,
                           Real tolerance = 1.0e-12)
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
                    const Real perYear = unit == ClockUnit::PerRiskFreeYear ? clockYear(markets[i].first) :
                                         unit == ClockUnit::PerDividendYear ? clockYear(markets[i].second) :
                                                                              1.0;
                    checkClockClose(price(clockProcess(markets[i].first, markets[i].second, vol)), expected * perYear,
                                    tolerance);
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

    // No rates, so every curve discounts every date alike, and a volatility on Thirty360, which isn't proportional to
    // Actual365Fixed or Actual360.  The curves are on the given day counter.
    ClockProcess noRatesProcess(const DayCounter& curves, const Handle<BlackVolTermStructure>& vol)
    {
        const Date today = Settings::instance().evaluationDate();
        const Handle<YieldTermStructure> noRates(ext::make_shared<FlatForward>(today, 0.0, curves, Continuous));
        return ext::make_shared<GeneralizedBlackScholesProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                                                                noRates, noRates, vol);
    }

    // The same with a flat volatility on Thirty360.
    ClockProcess noRatesProcess(const DayCounter& curves, Volatility vol)
    {
        return noRatesProcess(
            curves, Handle<BlackVolTermStructure>(ext::make_shared<BlackConstantVol>(
                        Settings::instance().evaluationDate(), NullCalendar(), vol, Thirty360(Thirty360::BondBasis))));
    }

    // The result with the curves on Actual365Fixed or on Actual360 is the one with them on Thirty360, where the
    // risk-free curve's clock is the volatility's.
    void
    checkOnEveryCurveClock(const std::string& name, const ClockPricer& price, const Handle<BlackVolTermStructure>& vol)
    {
        BOOST_TEST_CONTEXT(name)
        {
            const Real expected = price(noRatesProcess(Thirty360(Thirty360::BondBasis), vol));
            for (const DayCounter& curves : {DayCounter(Actual365Fixed()), DayCounter(Actual360())})
            {
                BOOST_TEST_CONTEXT("the curves on " << curves.name())
                {
                    checkClockClose(price(noRatesProcess(curves, vol)), expected);
                }
            }
        }
    }

    // The same with a flat volatility on Thirty360.
    void checkOnEveryCurveClock(const std::string& name, const ClockPricer& price, Volatility vol)
    {
        BOOST_TEST_CONTEXT("at a volatility of " << vol * 100 << " %")
        {
            checkOnEveryCurveClock(
                name, price,
                Handle<BlackVolTermStructure>(ext::make_shared<BlackConstantVol>(
                    Settings::instance().evaluationDate(), NullCalendar(), vol, Thirty360(Thirty360::BondBasis))));
        }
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
    // date of today no span gives the volatility per year, and one per year of no span had the prices up to 1.1e-2
    // apart; the engine now takes the variance to each date, none to today (#529).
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

BOOST_AUTO_TEST_CASE(testTwoAssetEnginesOnEveryClock)
{
    BOOST_TEST_MESSAGE("Testing the analytic two-asset barrier and correlation engines on curves that count days "
                       "otherwise...");

    // AnalyticTwoAssetBarrierEngine read both volatilities and both dividend curves at the first process's risk-free
    // time, and AnalyticTwoAssetCorrelationEngine read each process's at its own, with the first process's rate at the
    // second's time (#519).  Both now time the two processes on the first one's risk-free curve.  With the same process
    // for both assets, on these markets their prices were up to 1.5e-2 and 1.1e-2 apart, relatively, and the barrier
    // engine's 9.4e-3 at zero volatility.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Handle<Quote> correlation(ext::make_shared<SimpleQuote>(0.5));

    for (Option::Type type : {Option::Call, Option::Put})
    {
        BOOST_TEST_CONTEXT(type)
        {
            // the barrier on the second asset, at 90 or at 110
            for (Barrier::Type barrierType : {Barrier::DownOut, Barrier::UpOut, Barrier::DownIn, Barrier::UpIn})
            {
                const Real barrier = barrierType == Barrier::DownOut || barrierType == Barrier::DownIn ? 90.0 : 110.0;
                BOOST_TEST_CONTEXT(barrierType << " at " << barrier)
                {
                    for (Volatility vol : {0.20, 0.0})
                    {
                        checkOnEveryClock(
                            "two-asset barrier",
                            [=](const ClockProcess& process)
                            {
                                TwoAssetBarrierOption option(barrierType, barrier, clockPayoff(type, 100.0),
                                                             clockExercise(365));
                                option.setPricingEngine(
                                    ext::make_shared<AnalyticTwoAssetBarrierEngine>(process, process, correlation));
                                return option.NPV();
                            },
                            vol);
                    }
                }
            }

            // the second asset struck at 100 or at 105
            for (int strike2 : {100, 105})
            {
                checkOnEveryClock(
                    "two-asset correlation, the second asset struck at " + std::to_string(strike2),
                    [=](const ClockProcess& process)
                    {
                        TwoAssetCorrelationOption option(type, 100.0, strike2, clockExercise(365));
                        option.setPricingEngine(
                            ext::make_shared<AnalyticTwoAssetCorrelationEngine>(process, process, correlation));
                        return option.NPV();
                    },
                    0.20);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testCompoundAndSimpleChooserEnginesOnEveryClock)
{
    BOOST_TEST_MESSAGE("Testing the analytic compound and simple chooser engines on curves that count days "
                       "otherwise...");

    // AnalyticCompoundOptionEngine read the volatility and the dividend curve at the risk-free curve's times, and took
    // the volatility per year of its own day counter (#519).  On these markets its prices were up to 1.7e-2 apart,
    // relatively, and 1.4e-2 at zero volatility.  Its vega is now per unit of the volatility's own, and its theta per
    // year of the volatility's day counter, as AnalyticEuropeanEngine's are.  AnalyticSimpleChooserEngine refused
    // curves and a volatility that count days otherwise, and a zero volatility (#523).
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();

    // a call or a put at 5, exercised in 182 days, on a call or a put at 100 to 365 days
    for (Option::Type motherType : {Option::Call, Option::Put})
    {
        for (Option::Type daughterType : {Option::Call, Option::Put})
        {
            BOOST_TEST_CONTEXT("a " << motherType << " on a " << daughterType)
            {
                const auto compound = [=](Real (OneAssetOption::*result)() const) -> ClockPricer
                {
                    return [=](const ClockProcess& process)
                    {
                        CompoundOption option(clockPayoff(motherType, 5.0), clockExercise(182),
                                              clockPayoff(daughterType, 100.0), clockExercise(365));
                        option.setPricingEngine(ext::make_shared<AnalyticCompoundOptionEngine>(process));
                        return (option.*result)();
                    };
                };
                for (Volatility vol : {0.20, 0.0})
                    checkOnEveryClock("compound option", compound(&OneAssetOption::NPV), vol);
                checkOnEveryClock("compound option's delta", compound(&OneAssetOption::delta), 0.20);
                checkOnEveryClock("compound option's gamma", compound(&OneAssetOption::gamma), 0.20);
                checkOnEveryClock("compound option's vega", compound(&OneAssetOption::vega), 0.20);
                checkOnEveryClock("compound option's theta", compound(&OneAssetOption::theta), 0.20);
            }
        }
    }

    // a simple chooser between a call and a put at 100 to 365 days, chosen in 182
    for (Volatility vol : {0.20, 0.0})
    {
        checkOnEveryClock(
            "simple chooser",
            [=](const ClockProcess& process)
            {
                SimpleChooserOption option(today + 182, 100.0, clockExercise(365));
                option.setPricingEngine(ext::make_shared<AnalyticSimpleChooserEngine>(process));
                return option.NPV();
            },
            vol);
    }
    // at zero volatility the holder chooses whichever option is in the money: D(T) |F(T) - K|
    for (const auto& [riskFree, dividend] : clockMarkets())
    {
        BOOST_TEST_CONTEXT("simple chooser at zero volatility, the risk-free curve on "
                           << riskFree.name() << " and the dividend curve on " << dividend.name())
        {
            const ClockProcess process = clockProcess(riskFree, dividend, 0.0);
            SimpleChooserOption option(today + 182, 100.0, clockExercise(365));
            option.setPricingEngine(ext::make_shared<AnalyticSimpleChooserEngine>(process));
            const Date expiry = today + 365;
            checkClockClose(option.NPV(), std::fabs(100.0 * process->dividendYield()->discount(expiry) -
                                                    100.0 * process->riskFreeRate()->discount(expiry)));
        }
    }
}

BOOST_AUTO_TEST_CASE(testCompoundAndSimpleChooserEnginesOnDayCountersThatArentProportional)
{
    BOOST_TEST_MESSAGE("Testing the analytic compound and simple chooser engines on day counters that aren't "
                       "proportional...");

    // Where the volatility's day counter isn't proportional to the risk-free curve's, as Thirty360 isn't to
    // Actual365Fixed, a volatility per year of the one over the span to the expiry isn't one per year of it over an
    // earlier span.  AnalyticCompoundOptionEngine now runs on the volatility's clock, the correlation between the
    // maturities and the variance between them included, and AnalyticSimpleChooserEngine takes the volatility to the
    // choosing date per year of that span (#519).  With no rates, every curve discounts every date alike, so each
    // option has one price whatever the curves' day counters.  The volatility is on Thirty360 on each market, and so
    // are the curves on the first.  The mother's expiry and the choice are 181 days of Thirty360 away, and 182 of
    // Actual365Fixed.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();

    for (Option::Type motherType : {Option::Call, Option::Put})
    {
        for (Option::Type daughterType : {Option::Call, Option::Put})
        {
            BOOST_TEST_CONTEXT("a " << motherType << " on a " << daughterType)
            {
                const auto compound = [=](Real (OneAssetOption::*result)() const) -> ClockPricer
                {
                    return [=](const ClockProcess& process)
                    {
                        CompoundOption option(clockPayoff(motherType, 5.0), clockExercise(182),
                                              clockPayoff(daughterType, 100.0), clockExercise(365));
                        option.setPricingEngine(ext::make_shared<AnalyticCompoundOptionEngine>(process));
                        return (option.*result)();
                    };
                };
                checkOnEveryCurveClock("compound option", compound(&OneAssetOption::NPV), 0.20);
                checkOnEveryCurveClock("compound option's delta", compound(&OneAssetOption::delta), 0.20);
                checkOnEveryCurveClock("compound option's gamma", compound(&OneAssetOption::gamma), 0.20);
                checkOnEveryCurveClock("compound option's vega", compound(&OneAssetOption::vega), 0.20);
                checkOnEveryCurveClock("compound option's theta", compound(&OneAssetOption::theta), 0.20);
            }
        }
    }

    // at zero volatility, struck at the forward, where the formula's limit is 0 / 0 and the value is 0
    for (Volatility vol : {0.20, 0.0})
    {
        checkOnEveryCurveClock(
            "simple chooser",
            [=](const ClockProcess& process)
            {
                SimpleChooserOption option(today + 182, 100.0, clockExercise(365));
                option.setPricingEngine(ext::make_shared<AnalyticSimpleChooserEngine>(process));
                return option.NPV();
            },
            vol);
    }
}

BOOST_AUTO_TEST_CASE(testPartialTimeBarrierAndPartialLookbackEnginesOnDayCountersThatArentProportional)
{
    BOOST_TEST_MESSAGE("Testing the analytic partial-time barrier and partial lookback engines on day counters that "
                       "aren't proportional...");

    // AnalyticPartialTimeBarrierOptionEngine reads the volatility at the cover date and at the exercise date, but took
    // the correlation between the underlying at the two on the risk-free curve's clock; both partial lookback engines
    // took one volatility per year of the risk-free curve's day counter over the span to the exercise date for the span
    // to the start or the end of the lookback period too.  Now the lookbacks run on the volatility's clock (#526), and
    // the partial-time barrier takes each curve's discount factors and the volatility's variances where their own day
    // counters put the two dates, and the correlation from the variances (#529).  On the markets of the case above,
    // the partial-time barrier had been up to 5.9e-2 apart, relatively, and the lookbacks 1.9e-3.  The cover date, or
    // the lookback period's start or end, is 91 or 182 days away, and the exercise 365.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();

    const std::pair<PartialBarrier::Range, std::string> ranges[] = {
        {PartialBarrier::Start, "start"}, {PartialBarrier::EndB1, "end B1"}, {PartialBarrier::EndB2, "end B2"}};
    for (Integer days : {91, 182})
    {
        BOOST_TEST_CONTEXT(days << " days to the cover date or the lookback's start or end")
        {
            for (Barrier::Type barrierType : {Barrier::DownOut, Barrier::UpOut, Barrier::DownIn, Barrier::UpIn})
            {
                const bool in = barrierType == Barrier::DownIn || barrierType == Barrier::UpIn;
                const Real barrier = barrierType == Barrier::DownOut || barrierType == Barrier::DownIn ? 90.0 : 110.0;
                for (const auto& [range, rangeName] : ranges)
                {
                    for (Option::Type type : {Option::Call, Option::Put})
                    {
                        for (Real strike : {100.0, 85.0})
                        {
                            // The engine prices no knock-in end window, and an end window B2 only where a call's
                            // strike is below the barrier, as a put's is above it.
                            if ((in && range != PartialBarrier::Start) ||
                                (range == PartialBarrier::EndB2 &&
                                 (type == Option::Call ? strike >= barrier : strike <= barrier)))
                                continue;
                            checkOnEveryCurveClock(
                                "partial-time " + rangeName + " window",
                                [=, range = range](const ClockProcess& process)
                                {
                                    PartialTimeBarrierOption option(barrierType, range, barrier, 0.0, today + days,
                                                                    clockPayoff(type, strike), clockExercise(365));
                                    option.setPricingEngine(
                                        ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process));
                                    return option.NPV();
                                },
                                0.20);
                        }
                    }
                }
            }
            for (Option::Type type : {Option::Call, Option::Put})
            {
                checkOnEveryCurveClock(
                    "partial fixed lookback",
                    [=](const ClockProcess& process)
                    {
                        ContinuousPartialFixedLookbackOption option(today + days, clockPayoff(type, 100.0),
                                                                    clockExercise(365));
                        option.setPricingEngine(
                            ext::make_shared<AnalyticContinuousPartialFixedLookbackEngine>(process));
                        return option.NPV();
                    },
                    0.20);
                checkOnEveryCurveClock(
                    "partial floating lookback",
                    [=](const ClockProcess& process)
                    {
                        ContinuousPartialFloatingLookbackOption option(
                            100.0, 1.0, today + days, ext::make_shared<FloatingTypePayoff>(type), clockExercise(365));
                        option.setPricingEngine(
                            ext::make_shared<AnalyticContinuousPartialFloatingLookbackEngine>(process));
                        return option.NPV();
                    },
                    0.20);
            }
        }
    }

    // A volatility that rises from 15 % at 91 days to 25 % at 365, on Thirty360: the partial-time barrier reads it
    // where its own day counter puts the cover date and the exercise, so each window still has one price, which this
    // checks.  With no rates the drift per unit of variance is -1/2 throughout, so that price is the value (#529).
    const Handle<BlackVolTermStructure> rising(ext::make_shared<BlackVarianceCurve>(
        today, std::vector<Date>{today + 91, today + 182, today + 365}, std::vector<Volatility>{0.15, 0.20, 0.25},
        Thirty360(Thirty360::BondBasis)));
    for (Integer days : {91, 182})
    {
        for (const auto& [range, rangeName] : ranges)
        {
            for (Barrier::Type barrierType : {Barrier::DownOut, Barrier::UpOut})
            {
                const Real barrier = barrierType == Barrier::DownOut ? 90.0 : 110.0;
                const Real strike = barrierType == Barrier::DownOut ? 85.0 : 100.0;
                BOOST_TEST_CONTEXT("a rising volatility, " << days << " days to the cover date")
                {
                    checkOnEveryCurveClock(
                        "partial-time " + rangeName + " window",
                        [=, range = range](const ClockProcess& process)
                        {
                            PartialTimeBarrierOption option(barrierType, range, barrier, 0.0, today + days,
                                                            clockPayoff(Option::Call, strike), clockExercise(365));
                            option.setPricingEngine(ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process));
                            return option.NPV();
                        },
                        rising);
                }
            }
        }
    }

    // From 2026-10-31 Thirty360 counts the same 60 days to 2026-12-30 and to 2026-12-31.  With the cover date, or the
    // lookback period's start or end, on the 30th and the exercise on the 31st, no variance accrues between them, and
    // with no rates each of these options is one to the 30th that other engines price; the correlation is 1.  With the
    // curves on Actual365Fixed the end windows had been up to 0.39 off, the fixed lookbacks 0.43 and the floating ones
    // 0.028.
    Settings::instance().evaluationDate() = Date(31, October, 2026);
    const Date cover(30, December, 2026);
    const auto toCover = ext::make_shared<EuropeanExercise>(cover);
    const auto toExercise = ext::make_shared<EuropeanExercise>(Date(31, December, 2026));
    for (const DayCounter& curves : {DayCounter(Actual365Fixed()), DayCounter(Thirty360(Thirty360::BondBasis))})
    {
        BOOST_TEST_CONTEXT("the curves on " << curves.name() << ", with no variance after the 30th")
        {
            const ClockProcess process = noRatesProcess(curves, 0.20);
            const auto european = [&](const ext::shared_ptr<StrikedTypePayoff>& payoff)
            {
                EuropeanOption option(payoff, toCover);
                option.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
                return option.NPV();
            };
            const auto vanilla = [&](Option::Type type, Real strike) { return european(clockPayoff(type, strike)); };
            const auto digital = [&](Option::Type type, Real strike, Real cash)
            { return european(ext::make_shared<CashOrNothingPayoff>(type, strike, cash)); };
            const auto window = [&](Barrier::Type barrierType, PartialBarrier::Range range, Real barrier,
                                    Option::Type type, Real strike)
            {
                PartialTimeBarrierOption option(barrierType, range, barrier, 0.0, cover, clockPayoff(type, strike),
                                                toExercise);
                option.setPricingEngine(ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process));
                return option.NPV();
            };
            const auto barrierToCover = [&](Barrier::Type barrierType, Real barrier, Option::Type type, Real strike)
            {
                BarrierOption option(barrierType, barrier, 0.0, clockPayoff(type, strike), toCover);
                option.setPricingEngine(ext::make_shared<AnalyticBarrierEngine>(process));
                return option.NPV();
            };

            // a start window: the barrier option to the 30th
            checkClockClose(window(Barrier::DownOut, PartialBarrier::Start, 90.0, Option::Call, 100.0),
                            barrierToCover(Barrier::DownOut, 90.0, Option::Call, 100.0));
            checkClockClose(window(Barrier::UpIn, PartialBarrier::Start, 110.0, Option::Put, 100.0),
                            barrierToCover(Barrier::UpIn, 110.0, Option::Put, 100.0));
            // an end window B1, knocked out only by a spot on the barrier on the 30th: the vanilla option
            for (Option::Type type : {Option::Call, Option::Put})
            {
                checkClockClose(window(Barrier::DownOut, PartialBarrier::EndB1, 90.0, type, 100.0),
                                vanilla(type, 100.0));
                checkClockClose(window(Barrier::UpOut, PartialBarrier::EndB1, 110.0, type, 100.0),
                                vanilla(type, 100.0));
            }
            // an end window B2, knocked out by a spot past the barrier on the 30th: (S - 85)+ 1{S > 90} is
            // (S - 90)+ + 5 1{S > 90}, (S - 100)+ 1{S < 110} is (S - 100)+ - (S - 110)+ - 10 1{S > 110}, and so on
            checkClockClose(window(Barrier::DownOut, PartialBarrier::EndB2, 90.0, Option::Call, 85.0),
                            vanilla(Option::Call, 90.0) + digital(Option::Call, 90.0, 5.0));
            checkClockClose(window(Barrier::UpOut, PartialBarrier::EndB2, 110.0, Option::Call, 100.0),
                            vanilla(Option::Call, 100.0) - vanilla(Option::Call, 110.0) -
                                digital(Option::Call, 110.0, 10.0));
            checkClockClose(window(Barrier::DownOut, PartialBarrier::EndB2, 90.0, Option::Put, 100.0),
                            vanilla(Option::Put, 100.0) - vanilla(Option::Put, 90.0) -
                                digital(Option::Put, 90.0, 10.0));
            checkClockClose(window(Barrier::UpOut, PartialBarrier::EndB2, 110.0, Option::Put, 115.0),
                            vanilla(Option::Put, 110.0) + digital(Option::Put, 110.0, 5.0));
            // a fixed lookback from the 30th: the vanilla option; a floating one to the 30th: the lookback to the 30th
            for (Option::Type type : {Option::Call, Option::Put})
            {
                ContinuousPartialFixedLookbackOption fixed(cover, clockPayoff(type, 100.0), toExercise);
                fixed.setPricingEngine(ext::make_shared<AnalyticContinuousPartialFixedLookbackEngine>(process));
                checkClockClose(fixed.NPV(), vanilla(type, 100.0));
                ContinuousPartialFloatingLookbackOption partial(100.0, 1.0, cover,
                                                                ext::make_shared<FloatingTypePayoff>(type), toExercise);
                partial.setPricingEngine(ext::make_shared<AnalyticContinuousPartialFloatingLookbackEngine>(process));
                ContinuousFloatingLookbackOption full(100.0, ext::make_shared<FloatingTypePayoff>(type), toCover);
                full.setPricingEngine(ext::make_shared<AnalyticContinuousFloatingLookbackEngine>(process));
                checkClockClose(partial.NPV(), full.NPV());
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testAsianEnginesOnEveryClock)
{
    BOOST_TEST_MESSAGE("Testing the analytic geometric Asian engines and Vecer's engine on curves that count days "
                       "otherwise...");

    // AnalyticContinuousGeometricAveragePriceAsianEngine added up the risk-free rate, the dividend yield and the
    // variance each per year of its own day counter; AnalyticDiscreteGeometricAveragePriceAsianEngine took the rates
    // per year of theirs at fixing times on the volatility's; and ContinuousArithmeticAsianVecerEngine took the
    // volatility and the dividend yield per year of theirs over the risk-free curve's time (#519).  On these markets
    // their prices were up to 4.3e-3, 3.8e-3 and 9.6e-3 apart, relatively, 2.3e-2, 2.3e-2 and 9.4e-3 at zero
    // volatility, and their sensitivities up to 1.9e-2.  The discrete engine's theta comes from blackScholesTheta,
    // which takes each rate per year of its own day counter (#524), and isn't checked here.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();
    std::vector<Date> fixings;
    for (Integer month = 1; month <= 12; ++month)
        fixings.push_back(today + Period(month, Months));

    for (Option::Type type : {Option::Call, Option::Put})
    {
        BOOST_TEST_CONTEXT(type)
        {
            const auto continuous = [=](Real (OneAssetOption::*result)() const) -> ClockPricer
            {
                return [=](const ClockProcess& process)
                {
                    ContinuousAveragingAsianOption option(Average::Geometric, clockPayoff(type, 100.0),
                                                          clockExercise(365));
                    option.setPricingEngine(
                        ext::make_shared<AnalyticContinuousGeometricAveragePriceAsianEngine>(process));
                    return (option.*result)();
                };
            };
            const auto discrete = [=](Real (OneAssetOption::*result)() const) -> ClockPricer
            {
                return [=](const ClockProcess& process)
                {
                    DiscreteAveragingAsianOption option(Average::Geometric, 1.0, 0, fixings, clockPayoff(type, 100.0),
                                                        ext::make_shared<EuropeanExercise>(fixings.back()));
                    option.setPricingEngine(
                        ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianEngine>(process));
                    return (option.*result)();
                };
            };
            for (Volatility vol : {0.20, 0.0})
            {
                checkOnEveryClock("continuous geometric average", continuous(&OneAssetOption::NPV), vol);
                checkOnEveryClock("discrete geometric average", discrete(&OneAssetOption::NPV), vol);
                checkOnEveryClock(
                    "Vecer's continuous arithmetic average, 200 by 200",
                    [=](const ClockProcess& process)
                    {
                        ContinuousAveragingAsianOption option(Average::Arithmetic, today, clockPayoff(type, 100.0),
                                                              clockExercise(365));
                        option.setPricingEngine(ext::make_shared<ContinuousArithmeticAsianVecerEngine>(
                            process, Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), today, 200, 200));
                        return option.NPV();
                    },
                    vol);
            }

            const std::tuple<std::string, Real (OneAssetOption::*)() const, ClockUnit> sensitivities[] = {
                {"delta", &OneAssetOption::delta, ClockUnit::Price},
                {"gamma", &OneAssetOption::gamma, ClockUnit::Price},
                {"rho", &OneAssetOption::rho, ClockUnit::PerRiskFreeYear},
                {"dividend rho", &OneAssetOption::dividendRho, ClockUnit::PerDividendYear},
                {"vega", &OneAssetOption::vega, ClockUnit::Price},
                {"theta", &OneAssetOption::theta, ClockUnit::Price}};
            for (const auto& [what, result, unit] : sensitivities)
            {
                checkOnEveryClock("continuous geometric average's " + what, continuous(result), 0.20, unit);
                if (what != "theta")
                    checkOnEveryClock("discrete geometric average's " + what, discrete(result), 0.20, unit);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testDividendEuropeanVarianceSwapAndFftEnginesOnEveryClock)
{
    BOOST_TEST_MESSAGE("Testing the analytic dividend European, replicating variance swap and FFT engines on curves "
                       "that count days otherwise...");

    // AnalyticDividendEuropeanEngine gave its theta per year of the risk-free curve's day counter, with its dividends'
    // term per year of each curve's, and read the dividend curve at the risk-free curve's time for its rho (#519).  On
    // these markets its theta was up to 1.4e-2 apart, relatively, and its rho 1.6e-6; the theta is now per year of the
    // volatility's day counter, as AnalyticEuropeanEngine's is.  ReplicatingVarianceSwapEngine gave the fair variance
    // per year of the risk-free curve's day counter, 1.4e-2 apart; it is now per year of the volatility's.
    // FFTVanillaEngine took the variance per year of the volatility's day counter over the risk-free curve's time: up
    // to 8.3e-3 apart.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();

    for (Option::Type type : {Option::Call, Option::Put})
    {
        BOOST_TEST_CONTEXT(type)
        {
            // with a dividend of 2 in 182 days, and with none
            for (bool withDividend : {true, false})
            {
                BOOST_TEST_CONTEXT((withDividend ? "with a dividend" : "without dividends"))
                {
                    const auto european = [=](Real (OneAssetOption::*result)() const) -> ClockPricer
                    {
                        return [=](const ClockProcess& process)
                        {
                            VanillaOption option(clockPayoff(type, 100.0), clockExercise(365));
                            option.setPricingEngine(ext::make_shared<AnalyticDividendEuropeanEngine>(
                                process, withDividend ? DividendVector({today + 182}, {2.0}) : DividendSchedule()));
                            return (option.*result)();
                        };
                    };
                    for (Volatility vol : {0.20, 0.0})
                    {
                        checkOnEveryClock("dividend European", european(&OneAssetOption::NPV), vol);
                        checkOnEveryClock("dividend European's rho", european(&OneAssetOption::rho), vol,
                                          ClockUnit::PerRiskFreeYear);
                        checkOnEveryClock("dividend European's theta", european(&OneAssetOption::theta), vol);
                    }
                    checkOnEveryClock("dividend European's delta", european(&OneAssetOption::delta), 0.20);
                    checkOnEveryClock("dividend European's gamma", european(&OneAssetOption::gamma), 0.20);
                    checkOnEveryClock("dividend European's vega", european(&OneAssetOption::vega), 0.20);
                }
            }

            checkOnEveryClock(
                "FFT",
                [=](const ClockProcess& process)
                {
                    VanillaOption option(clockPayoff(type, 100.0), clockExercise(365));
                    option.setPricingEngine(ext::make_shared<FFTVanillaEngine>(process));
                    return option.NPV();
                },
                0.20);
        }
    }

    // puts from 20 to 100 and calls from 100 to 200, by 5
    for (Volatility vol : {0.20, 0.0})
    {
        checkOnEveryClock(
            "replicated fair variance",
            [=](const ClockProcess& process)
            {
                std::vector<Real> callStrikes, putStrikes;
                for (Real strike = 100.0; strike <= 200.0; strike += 5.0)
                    callStrikes.push_back(strike);
                for (Real strike = 20.0; strike <= 100.0; strike += 5.0)
                    putStrikes.push_back(strike);
                VarianceSwap varianceSwap(Position::Long, 0.04, 50000.0, today, today + 365);
                varianceSwap.setPricingEngine(
                    ext::make_shared<ReplicatingVarianceSwapEngine>(process, 5.0, callStrikes, putStrikes));
                return varianceSwap.variance();
            },
            vol);
    }
}

BOOST_AUTO_TEST_CASE(testBinaryAndPerturbativeBarrierEnginesOnEveryClock)
{
    BOOST_TEST_MESSAGE("Testing the analytic double-barrier binary and the perturbative barrier engines on curves that "
                       "count days otherwise...");

    // AnalyticDoubleBarrierBinaryEngine read the dividend curve at the risk-free curve's time (#519): up to 8.4e-5
    // apart on these markets, relatively.  PerturbativeBarrierOptionEngine integrates in the risk-free curve's time,
    // and read the dividend curve and the volatility at those times on their own day counters: up to 8.8e-3 apart.  Its
    // own rounding moves its prices of order 1 by up to 5.0e-13 from one market to another, so they are checked to
    // 1e-11.
    Settings::instance().evaluationDate() = Date(10, November, 2026);

    for (DoubleBarrier::Type barrierType : {DoubleBarrier::KnockOut, DoubleBarrier::KnockIn})
    {
        for (Volatility vol : {0.20, 0.0})
        {
            checkOnEveryClock(
                barrierType == DoubleBarrier::KnockOut ? "double no-touch at 80 and 130" :
                                                         "double one-touch at 80 and 130",
                [=](const ClockProcess& process)
                {
                    DoubleBarrierOption option(barrierType, 80.0, 130.0, 0.0,
                                               ext::make_shared<CashOrNothingPayoff>(Option::Call, 0.0, 1.0),
                                               clockExercise(365));
                    option.setPricingEngine(ext::make_shared<AnalyticDoubleBarrierBinaryEngine>(process));
                    return option.NPV();
                },
                vol);
        }
    }

    // an up-and-out put at 100 with its barrier at 120, to orders 0 and 1; order 2 takes seconds a price
    for (Natural order : {0U, 1U})
    {
        checkOnEveryClock(
            "perturbative up-and-out put, order " + std::to_string(order),
            [=](const ClockProcess& process)
            {
                BarrierOption option(Barrier::UpOut, 120.0, 0.0, clockPayoff(Option::Put, 100.0), clockExercise(365));
                option.setPricingEngine(ext::make_shared<PerturbativeBarrierOptionEngine>(process, order));
                return option.NPV();
            },
            0.20, ClockUnit::Price, 1.0e-11);
    }
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
