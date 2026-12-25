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

#include "preconditions.hpp"
#include "toplevelfixture.hpp"
#include "utilities.hpp"
#include <ql/cashflows/dividend.hpp>
#include <ql/exercise.hpp>
#include <ql/experimental/barrieroption/binomialdoublebarrierengine.hpp>
#include <ql/experimental/barrieroption/perturbativebarrieroptionengine.hpp>
#include <ql/experimental/barrieroption/suowangdoublebarrierengine.hpp>
#include <ql/experimental/barrieroption/vannavolgadoublebarrierengine.hpp>
#include <ql/experimental/exoticoptions/continuousarithmeticasianvecerengine.hpp>
#include <ql/experimental/variancegamma/analyticvariancegammaengine.hpp>
#include <ql/experimental/variancegamma/fftvanillaengine.hpp>
#include <ql/experimental/variancegamma/variancegammaprocess.hpp>
#include <ql/instruments/asianoption.hpp>
#include <ql/instruments/barrieroption.hpp>
#include <ql/instruments/basketoption.hpp>
#include <ql/instruments/bonds/convertiblebonds.hpp>
#include <ql/instruments/complexchooseroption.hpp>
#include <ql/instruments/compoundoption.hpp>
#include <ql/instruments/doublebarrieroption.hpp>
#include <ql/instruments/europeanoption.hpp>
#include <ql/instruments/holderextensibleoption.hpp>
#include <ql/instruments/lookbackoption.hpp>
#include <ql/instruments/margrabeoption.hpp>
#include <ql/instruments/partialtimebarrieroption.hpp>
#include <ql/instruments/payoffs.hpp>
#include <ql/instruments/simplechooseroption.hpp>
#include <ql/instruments/softbarrieroption.hpp>
#include <ql/instruments/twoassetbarrieroption.hpp>
#include <ql/instruments/twoassetcorrelationoption.hpp>
#include <ql/instruments/vanillaoption.hpp>
#include <ql/instruments/vanillaswingoption.hpp>
#include <ql/instruments/varianceswap.hpp>
#include <ql/instruments/writerextensibleoption.hpp>
#include <ql/math/integrals/gaussianquadratures.hpp>
#include <ql/math/interpolations/linearinterpolation.hpp>
#include <ql/methods/finitedifferences/meshers/fdmblackscholesmesher.hpp>
#include <ql/methods/finitedifferences/meshers/fdmblackscholesmultistrikemesher.hpp>
#include <ql/methods/finitedifferences/meshers/fdmmeshercomposite.hpp>
#include <ql/methods/finitedifferences/meshers/uniform1dmesher.hpp>
#include <ql/methods/finitedifferences/operators/fdm2dblackscholesop.hpp>
#include <ql/methods/finitedifferences/operators/fdmblackscholesfwdop.hpp>
#include <ql/methods/finitedifferences/operators/fdmblackscholesop.hpp>
#include <ql/methods/finitedifferences/operators/fdmcirop.hpp>
#include <ql/methods/finitedifferences/operators/fdmlinearoplayout.hpp>
#include <ql/pricingengines/asian/analytic_cont_geom_av_price.hpp>
#include <ql/pricingengines/asian/analytic_discr_geom_av_price.hpp>
#include <ql/pricingengines/asian/choiasianengine.hpp>
#include <ql/pricingengines/asian/continuousarithmeticasianlevyengine.hpp>
#include <ql/pricingengines/asian/fdblackscholesasianengine.hpp>
#include <ql/pricingengines/asian/mc_discr_arith_av_price.hpp>
#include <ql/pricingengines/asian/turnbullwakemanasianengine.hpp>
#include <ql/pricingengines/barrier/analyticbarrierengine.hpp>
#include <ql/pricingengines/barrier/analyticbinarybarrierengine.hpp>
#include <ql/pricingengines/barrier/analyticdoublebarrierbinaryengine.hpp>
#include <ql/pricingengines/barrier/analyticdoublebarrierengine.hpp>
#include <ql/pricingengines/barrier/analyticpartialtimebarrieroptionengine.hpp>
#include <ql/pricingengines/barrier/analyticsoftbarrierengine.hpp>
#include <ql/pricingengines/barrier/analytictwoassetbarrierengine.hpp>
#include <ql/pricingengines/barrier/binomialbarrierengine.hpp>
#include <ql/pricingengines/barrier/fdblackscholesbarrierengine.hpp>
#include <ql/pricingengines/barrier/mcbarrierengine.hpp>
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
#include <ql/pricingengines/blackformula.hpp>
#include <ql/pricingengines/bond/binomialconvertibleengine.hpp>
#include <ql/pricingengines/exotic/analyticamericanmargrabeengine.hpp>
#include <ql/pricingengines/exotic/analyticcomplexchooserengine.hpp>
#include <ql/pricingengines/exotic/analyticcompoundoptionengine.hpp>
#include <ql/pricingengines/exotic/analyticeuropeanmargrabeengine.hpp>
#include <ql/pricingengines/exotic/analyticholderextensibleoptionengine.hpp>
#include <ql/pricingengines/exotic/analyticsimplechooserengine.hpp>
#include <ql/pricingengines/exotic/analytictwoassetcorrelationengine.hpp>
#include <ql/pricingengines/exotic/analyticwriterextensibleoptionengine.hpp>
#include <ql/pricingengines/forward/replicatingvarianceswapengine.hpp>
#include <ql/pricingengines/lookback/analyticcontinuousfixedlookback.hpp>
#include <ql/pricingengines/lookback/analyticcontinuousfloatinglookback.hpp>
#include <ql/pricingengines/lookback/analyticcontinuouspartialfixedlookback.hpp>
#include <ql/pricingengines/lookback/analyticcontinuouspartialfloatinglookback.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <ql/pricingengines/vanilla/analyticbsmhullwhiteengine.hpp>
#include <ql/pricingengines/vanilla/analyticdigitalamericanengine.hpp>
#include <ql/pricingengines/vanilla/analyticdividendeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanvasicekengine.hpp>
#include <ql/pricingengines/vanilla/baroneadesiwhaleyengine.hpp>
#include <ql/pricingengines/vanilla/binomialengine.hpp>
#include <ql/pricingengines/vanilla/bjerksundstenslandengine.hpp>
#include <ql/pricingengines/vanilla/cashdividendeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/fdblackscholesshoutengine.hpp>
#include <ql/pricingengines/vanilla/fdblackscholesvanillaengine.hpp>
#include <ql/pricingengines/vanilla/fdcirvanillaengine.hpp>
#include <ql/pricingengines/vanilla/fdsimplebsswingengine.hpp>
#include <ql/pricingengines/vanilla/integralengine.hpp>
#include <ql/pricingengines/vanilla/jumpdiffusionengine.hpp>
#include <ql/pricingengines/vanilla/juquadraticengine.hpp>
#include <ql/pricingengines/vanilla/mcamericanengine.hpp>
#include <ql/pricingengines/vanilla/mcdigitalengine.hpp>
#include <ql/pricingengines/vanilla/mceuropeanengine.hpp>
#include <ql/pricingengines/vanilla/qdfpamericanengine.hpp>
#include <ql/pricingengines/vanilla/qdplusamericanengine.hpp>
#include <ql/processes/blackscholesprocess.hpp>
#include <ql/processes/coxingersollrossprocess.hpp>
#include <ql/processes/merton76process.hpp>
#include <ql/processes/stochasticprocessarray.hpp>
#include <ql/quotes/deltavolquote.hpp>
#include <ql/quotes/simplequote.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancecurve.hpp>
#include <ql/termstructures/volatility/equityfx/localconstantvol.hpp>
#include <ql/termstructures/volatility/equityfx/localvoltermstructure.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/termstructures/yield/forwardcurve.hpp>
#include <ql/termstructures/yield/piecewiseyieldcurve.hpp>
#include <ql/termstructures/yield/ratehelpers.hpp>
#include <ql/termstructures/yield/zerospreadedtermstructure.hpp>
#include <ql/time/calendars/nullcalendar.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/time/daycounters/actualactual.hpp>
#include <ql/time/daycounters/business252.hpp>
#include <ql/time/daycounters/thirty360.hpp>
#include <ql/time/schedule.hpp>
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
    // one does.  So each option has one price on all four.  Every structure starts today, except in the cases at the
    // end, where the dividend curve and the volatility start later (#518).
    using ClockProcess = ext::shared_ptr<GeneralizedBlackScholesProcess>;
    using ClockPricer = std::function<Real(const ClockProcess&)>;

    ClockProcess
    clockProcess(const DayCounter& riskFree, const DayCounter& dividend, Volatility vol, Rate dividendYield = 0.02)
    {
        const Date today = Settings::instance().evaluationDate();
        const auto curve = [&today](Rate rate, const DayCounter& dc)
        {
            return Handle<YieldTermStructure>(
                ext::make_shared<FlatForward>(today, rate / dc.yearFraction(today, today + 365), dc, Continuous));
        };
        return ext::make_shared<GeneralizedBlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), curve(dividendYield, dividend), curve(0.05, riskFree),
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

            // Levy's, on a fresh average, on one 90 days old and on one from 30 days, a forward start (#614)
            for (Volatility vol : {0.20, 0.0})
            {
                checkOnEveryClock(
                    "Levy's, from 30 days",
                    [=](const ClockProcess& process)
                    {
                        ContinuousAveragingAsianOption option(Average::Arithmetic, today + 30, clockPayoff(type, 100.0),
                                                              clockExercise(365));
                        option.setPricingEngine(ext::make_shared<ContinuousArithmeticAsianLevyEngine>(
                            process, Handle<Quote>(ext::make_shared<SimpleQuote>(100.0))));
                        return option.NPV();
                    },
                    vol);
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
    // to the start or the end of the lookback period too.  The lookbacks then ran on the volatility's clock (#526); now
    // all three take each curve's discount factors and the volatility's variances where their own day counters put
    // the two dates, and the correlations from the variances (#529).  On the markets of the case above, the
    // partial-time barrier had been up to 5.9e-2 apart, relatively, and the lookbacks 1.9e-3.  The cover date, or the
    // lookback period's start or end, is 91 or 182 days away, and the exercise 365.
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
    // which took each rate per year of its own day counter: up to 6.6e-3 apart (#524).  It now takes them per year of
    // the volatility's, as the engine's rates are.  It takes the curves' zero rates at time 0, from their discounts
    // over 0.0001 years, which on these curves are from 2.6e-12 to 3.4e-11 off each curve's rate, relatively, by its
    // day counter: so the theta moves by up to 1.2e-11 from one market to another, and is checked to 1e-10.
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
                checkOnEveryClock("discrete geometric average's " + what, discrete(result), 0.20, unit,
                                  what == "theta" ? 1.0e-10 : 1.0e-12);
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

namespace
{

    // Curves at 5 % and the given dividend yield, continuous, on the given day counters, each set to discount to the
    // expiry as such a curve on Actual365Fixed does, the spot at 100 and the given volatility.  Where a day counter
    // isn't proportional to Actual365Fixed, its curve discounts the dates before the expiry otherwise.
    ClockProcess clockProcessTo(const Date& expiry,
                                const DayCounter& riskFree,
                                const DayCounter& dividend,
                                const Handle<BlackVolTermStructure>& vol,
                                Rate dividendYield = 0.02)
    {
        const Date today = Settings::instance().evaluationDate();
        const auto curve = [&](Rate rate, const DayCounter& dc)
        {
            return Handle<YieldTermStructure>(ext::make_shared<FlatForward>(
                today, rate * Actual365Fixed().yearFraction(today, expiry) / dc.yearFraction(today, expiry), dc,
                Continuous));
        };
        return ext::make_shared<GeneralizedBlackScholesProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                                                                curve(dividendYield, dividend), curve(0.05, riskFree),
                                                                vol);
    }

    Handle<BlackVolTermStructure> clockFlatVol(Volatility vol, const DayCounter& dc)
    {
        return Handle<BlackVolTermStructure>(
            ext::make_shared<BlackConstantVol>(Settings::instance().evaluationDate(), NullCalendar(), vol, dc));
    }

    ext::shared_ptr<Exercise> clockExercise(Integer days, bool american)
    {
        const Date today = Settings::instance().evaluationDate();
        if (american)
            return ext::make_shared<AmericanExercise>(today, today + days);
        return ext::make_shared<EuropeanExercise>(today + days);
    }

    // A vanilla option expiring in a year on a binomial engine on trees of type T, and a result of it.
    template <class T>
    ClockPricer binomialClockPricer(
        Option::Type type, bool american, Size steps, Real (OneAssetOption::*result)() const, Integer days = 365)
    {
        return [=](const ClockProcess& process)
        {
            VanillaOption option(clockPayoff(type, 100.0), clockExercise(days, american));
            option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<T>>(process, steps));
            return (option.*result)();
        };
    }

    // Every binomial vanilla engine's value, delta and gamma, European and American, and the binomial barrier engines'
    // values, in a year or in the given number of days.
    std::vector<std::pair<std::string, ClockPricer>> binomialClockPricers(Integer days = 365)
    {
        std::vector<std::pair<std::string, ClockPricer>> pricers;
        const std::pair<std::string, Real (OneAssetOption::*)() const> results[] = {
            {"value", &OneAssetOption::NPV}, {"delta", &OneAssetOption::delta}, {"gamma", &OneAssetOption::gamma}};
        for (Option::Type type : {Option::Call, Option::Put})
        {
            for (bool american : {false, true})
            {
                const std::string option = std::string(american ? "American " : "European ") +
                                           (type == Option::Call ? "call" : "put") + " at 100, 101 steps, ";
                for (const auto& [what, result] : results)
                {
                    pricers.emplace_back(option + "Cox-Ross-Rubinstein's " + what,
                                         binomialClockPricer<CoxRossRubinstein>(type, american, 101, result, days));
                    pricers.emplace_back(option + "Jarrow-Rudd's " + what,
                                         binomialClockPricer<JarrowRudd>(type, american, 101, result, days));
                    pricers.emplace_back(
                        option + "additive EQP's " + what,
                        binomialClockPricer<AdditiveEQPBinomialTree>(type, american, 101, result, days));
                    pricers.emplace_back(option + "Trigeorgis's " + what,
                                         binomialClockPricer<Trigeorgis>(type, american, 101, result, days));
                    pricers.emplace_back(option + "Tian's " + what,
                                         binomialClockPricer<Tian>(type, american, 101, result, days));
                    pricers.emplace_back(option + "Leisen-Reimer's " + what,
                                         binomialClockPricer<LeisenReimer>(type, american, 101, result, days));
                    pricers.emplace_back(option + "Joshi's " + what,
                                         binomialClockPricer<Joshi4>(type, american, 101, result, days));
                }
            }
        }
        for (bool dermanKani : {false, true})
        {
            for (bool american : {false, true})
            {
                const std::string lattice = dermanKani ? ", Derman and Kani's lattice" : ", the plain lattice";
                const std::string exercise = american ? "American " : "European ";
                const auto barrier = [=](Barrier::Type barrierType, Real level, Option::Type type)
                {
                    return [=](const ClockProcess& process)
                    {
                        BarrierOption option(barrierType, level, 2.0, clockPayoff(type, 100.0),
                                             clockExercise(days, american));
                        if (dermanKani)
                            option.setPricingEngine(
                                ext::make_shared<
                                    BinomialBarrierEngine<CoxRossRubinstein, DiscretizedDermanKaniBarrierOption>>(
                                    process, 101));
                        else
                            option.setPricingEngine(
                                ext::make_shared<BinomialBarrierEngine<CoxRossRubinstein, DiscretizedBarrierOption>>(
                                    process, 101));
                        return option.NPV();
                    };
                };
                pricers.emplace_back(exercise + "down-and-out call at 100 over 90 with a rebate of 2" + lattice,
                                     barrier(Barrier::DownOut, 90.0, Option::Call));
                pricers.emplace_back(exercise + "up-and-in put at 100 under 120 with a rebate of 2" + lattice,
                                     barrier(Barrier::UpIn, 120.0, Option::Put));
            }
        }
        for (DoubleBarrier::Type barrierType : {DoubleBarrier::KnockOut, DoubleBarrier::KnockIn})
        {
            pricers.emplace_back(
                barrierType == DoubleBarrier::KnockOut ? "double knock-out call at 100 between 80 and 130" :
                                                         "double knock-in call at 100 between 80 and 130",
                [=](const ClockProcess& process)
                {
                    DoubleBarrierOption option(barrierType, 80.0, 130.0, 0.0, clockPayoff(Option::Call, 100.0),
                                               clockExercise(days, false));
                    option.setPricingEngine(
                        ext::make_shared<BinomialDoubleBarrierEngine<CoxRossRubinstein>>(process, 101));
                    return option.NPV();
                });
        }
        pricers.emplace_back(
            "convertible zero-coupon bond, 201 steps",
            [=](const ClockProcess& process)
            {
                const Date today = Settings::instance().evaluationDate();
                const Date maturity = today + days;
                Schedule schedule(maturity - 1 * Years, maturity, Period(Annual), NullCalendar(), Unadjusted,
                                  Unadjusted, DateGeneration::Backward, false);
                ConvertibleZeroCouponBond bond(ext::make_shared<AmericanExercise>(today, maturity), 1.0,
                                               CallabilitySchedule(), today, 0, Actual365Fixed(), schedule, 100.0);
                bond.setPricingEngine(ext::make_shared<BinomialConvertibleEngine<CoxRossRubinstein>>(
                    process, 201, Handle<Quote>(ext::make_shared<SimpleQuote>(0.0)), DividendSchedule()));
                return bond.NPV();
            });
        return pricers;
    }

    // Every binomial vanilla engine's theta, European and American, in a year or in the given number of days.
    std::vector<std::pair<std::string, ClockPricer>> binomialThetaPricers(Integer days = 365)
    {
        std::vector<std::pair<std::string, ClockPricer>> pricers;
        for (Option::Type type : {Option::Call, Option::Put})
        {
            for (bool american : {false, true})
            {
                const std::string option = std::string(american ? "American " : "European ") +
                                           (type == Option::Call ? "call" : "put") + " at 100, 101 steps, ";
                const auto theta = &OneAssetOption::theta;
                pricers.emplace_back(option + "Cox-Ross-Rubinstein's theta",
                                     binomialClockPricer<CoxRossRubinstein>(type, american, 101, theta, days));
                pricers.emplace_back(option + "Jarrow-Rudd's theta",
                                     binomialClockPricer<JarrowRudd>(type, american, 101, theta, days));
                pricers.emplace_back(option + "additive EQP's theta",
                                     binomialClockPricer<AdditiveEQPBinomialTree>(type, american, 101, theta, days));
                pricers.emplace_back(option + "Trigeorgis's theta",
                                     binomialClockPricer<Trigeorgis>(type, american, 101, theta, days));
                pricers.emplace_back(option + "Tian's theta",
                                     binomialClockPricer<Tian>(type, american, 101, theta, days));
                pricers.emplace_back(option + "Leisen-Reimer's theta",
                                     binomialClockPricer<LeisenReimer>(type, american, 101, theta, days));
                pricers.emplace_back(option + "Joshi's theta",
                                     binomialClockPricer<Joshi4>(type, american, 101, theta, days));
            }
        }
        return pricers;
    }

}

BOOST_AUTO_TEST_CASE(testBinomialEnginesOnEveryClock)
{
    BOOST_TEST_MESSAGE("Testing the binomial engines on curves that count days otherwise...");

    // The binomial engines build a flat process from the dividend yield and the volatility to the expiry, each per
    // year of its own day counter, and run their tree on the risk-free curve's time, so the tree took the dividend
    // yield and the variance over another span than the expiry's (#520): on these markets their values were up to
    // 1.4 % apart, relatively.  They now take both per year of the risk-free curve's day counter.  The vanilla
    // engines' theta comes from blackScholesTheta, which took each rate per year of its own day counter: up to 1.4 %
    // apart (#524).  It now takes them per year of the volatility's, as AnalyticEuropeanEngine's theta is.  A tree
    // takes its drift from the process's forward rates over 0.0001 years, whose rounding moves its values by up to
    // 1.0e-11 from one market to another where the risk-free curve counts days otherwise, as from a market on
    // Actual365Fixed to the same one on Actual360, where nothing is mapped, and the theta takes the curves' zero rates
    // at time 0 from their discounts over 0.0001 years too; so they are checked to 1e-10.
    Settings::instance().evaluationDate() = Date(10, November, 2026);

    for (const auto& [name, price] : binomialClockPricers())
        checkOnEveryClock(name, price, 0.20, ClockUnit::Price, 1.0e-10);
    for (const auto& [name, theta] : binomialThetaPricers())
        checkOnEveryClock(name, theta, 0.20, ClockUnit::Price, 1.0e-10);
}

BOOST_AUTO_TEST_CASE(testMonteCarloEnginesOnEveryClock, *precondition(if_speed(Fast)))
{
    BOOST_TEST_MESSAGE("Testing the Monte Carlo engines on curves that count days otherwise...");

    // The Monte Carlo engines step a GeneralizedBlackScholesProcess on the risk-free curve's time, and it read the
    // dividend curve and the volatility at those times on their own day counters (#520): on these markets their
    // prices were up to 1.0 % apart, relatively.  It now reads each between the dates of a step's two times,
    // and the barrier and digital engines' crossing probabilities take its diffusion, per year of the risk-free
    // curve's day counter.  With the same seed each market draws the same paths.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();
    std::vector<Date> fixings;
    for (Integer month = 1; month <= 12; ++month)
        fixings.push_back(today + Period(month, Months));

    for (Option::Type type : {Option::Call, Option::Put})
    {
        BOOST_TEST_CONTEXT(type)
        {
            checkOnEveryClock(
                "European at 100, 12 steps",
                [=](const ClockProcess& process)
                {
                    VanillaOption option(clockPayoff(type, 100.0), clockExercise(365));
                    option.setPricingEngine(
                        MakeMCEuropeanEngine<PseudoRandom>(process).withSteps(12).withSamples(2000).withSeed(42));
                    return option.NPV();
                },
                0.20);
            checkOnEveryClock(
                "American at 100, least squares on 50 steps",
                [=](const ClockProcess& process)
                {
                    VanillaOption option(clockPayoff(type, 100.0), clockExercise(365, true));
                    option.setPricingEngine(MakeMCAmericanEngine<PseudoRandom>(process)
                                                .withSteps(50)
                                                .withAntitheticVariate()
                                                .withCalibrationSamples(1024)
                                                .withSamples(2000)
                                                .withSeed(42));
                    return option.NPV();
                },
                0.20);
            checkOnEveryClock(
                type == Option::Call ? "down-and-out call at 100 over 90, 50 steps" :
                                       "up-and-out put at 100 under 115, 50 steps",
                [=](const ClockProcess& process)
                {
                    BarrierOption option(type == Option::Call ? Barrier::DownOut : Barrier::UpOut,
                                         type == Option::Call ? 90.0 : 115.0, 0.0, clockPayoff(type, 100.0),
                                         clockExercise(365));
                    option.setPricingEngine(
                        MakeMCBarrierEngine<PseudoRandom>(process).withSteps(50).withSamples(2000).withSeed(42));
                    return option.NPV();
                },
                0.20);
            checkOnEveryClock(
                type == Option::Call ? "one-touch paying 10 at 110, 50 steps" : "one-touch paying 10 at 90, 50 steps",
                [=](const ClockProcess& process)
                {
                    VanillaOption option(
                        ext::make_shared<CashOrNothingPayoff>(type, type == Option::Call ? 110.0 : 90.0, 10.0),
                        clockExercise(365, true));
                    option.setPricingEngine(
                        MakeMCDigitalEngine<PseudoRandom>(process).withSteps(50).withSamples(2000).withSeed(42));
                    return option.NPV();
                },
                0.20);
            for (bool controlVariate : {false, true})
            {
                checkOnEveryClock(
                    std::string("arithmetic average at 100 over 12 monthly fixings") +
                        (controlVariate ? ", with the geometric average as a control variate" : ""),
                    [=](const ClockProcess& process)
                    {
                        DiscreteAveragingAsianOption option(Average::Arithmetic, 0.0, 0, fixings,
                                                            clockPayoff(type, 100.0),
                                                            ext::make_shared<EuropeanExercise>(fixings.back()));
                        option.setPricingEngine(MakeMCDiscreteArithmeticAPEngine<PseudoRandom>(process)
                                                    .withControlVariate(controlVariate)
                                                    .withSamples(2000)
                                                    .withSeed(42));
                        return option.NPV();
                    },
                    0.20);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBinomialAndMonteCarloEnginesOnDayCountersThatArentProportional)
{
    BOOST_TEST_MESSAGE("Testing the binomial and Monte Carlo engines on day counters that aren't proportional...");

    // From 10 November 2027 the year to come holds 29 February 2028.  ActualActual(ISDA) counts it as 1.00039 years
    // and Thirty360 as 1, where Actual365Fixed counts 1.00274.  Market A has every structure on Actual365Fixed; G has
    // the curves on ActualActual(ISDA), set to discount to the expiry as A's do; H has the volatility on Thirty360, and
    // H' a volatility on Actual365Fixed with H's variance to the expiry.  So an option on G is A's, and one on H is
    // H''s, where the trees and a single Monte Carlo step take only what each structure gives the expiry.  The
    // engines read the volatility on G, and the volatility on H, at the risk-free curve's time on their own day
    // counters (#520): G's values were from 0.24 % below A's to 0.20 % above, relatively, and H's from 0.23 % below
    // H''s to 0.29 % above.
    Settings::instance().evaluationDate() = Date(10, November, 2027);
    const Date today = Settings::instance().evaluationDate();
    const Integer days = 366;
    const Date expiry = today + days;
    const DayCounter a365 = Actual365Fixed(), isda = ActualActual(ActualActual::ISDA),
                     thirty = Thirty360(Thirty360::BondBasis);
    const Volatility vol = 0.20;
    const ClockProcess a = clockProcessTo(expiry, a365, a365, clockFlatVol(vol, a365));
    const ClockProcess g = clockProcessTo(expiry, isda, isda, clockFlatVol(vol, a365));
    const ClockProcess h = clockProcessTo(expiry, a365, a365, clockFlatVol(vol, thirty));
    const ClockProcess hPrime = clockProcessTo(
        expiry, a365, a365,
        clockFlatVol(vol * std::sqrt(thirty.yearFraction(today, expiry) / a365.yearFraction(today, expiry)), a365));

    std::vector<std::pair<std::string, ClockPricer>> pricers = binomialClockPricers(days);
    for (Option::Type type : {Option::Call, Option::Put})
    {
        pricers.emplace_back(
            type == Option::Call ? "European call at 100, one Monte Carlo step" :
                                   "European put at 100, one Monte Carlo step",
            [=](const ClockProcess& process)
            {
                VanillaOption option(clockPayoff(type, 100.0), clockExercise(days, false));
                option.setPricingEngine(
                    MakeMCEuropeanEngine<PseudoRandom>(process).withSteps(1).withSamples(2000).withSeed(42));
                return option.NPV();
            });
    }
    for (const auto& [name, price] : pricers)
    {
        BOOST_TEST_CONTEXT(name)
        {
            // to 1e-10, as on every clock, for the trees' own rounding
            BOOST_TEST_CONTEXT("the curves on ActualActual(ISDA)")
            {
                checkClockClose(price(g), price(a), 1.0e-10);
            }
            BOOST_TEST_CONTEXT("the volatility on Thirty360")
            {
                checkClockClose(price(h), price(hPrime));
            }
        }
    }

    // Over 12 monthly fixings the arithmetic average draws the same paths on H as on a market whose volatility, on
    // Actual365Fixed, has H's variance to each fixing: the variance between two fixings is the one between their
    // dates.  It drew H's paths with the variance between the fixings' times on Actual365Fixed (its call 0.063 % low
    // and its put 0.091 %), while its geometric control variate's value, which reads the volatility at each fixing's
    // date on its own day counter since #519, took the dates' (#520).
    std::vector<Date> fixings;
    std::vector<Volatility> fixingVols;
    for (Integer month = 1; month <= 12; ++month)
    {
        fixings.push_back(today + Period(month, Months));
        fixingVols.push_back(
            vol * std::sqrt(thirty.yearFraction(today, fixings.back()) / a365.yearFraction(today, fixings.back())));
    }
    const ClockProcess hFixings = clockProcessTo(
        expiry, a365, a365,
        Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceCurve>(today, fixings, fixingVols, a365)));
    for (Option::Type type : {Option::Call, Option::Put})
    {
        BOOST_TEST_CONTEXT(type)
        {
            const auto asian = [=](const ClockProcess& process)
            {
                DiscreteAveragingAsianOption option(Average::Arithmetic, 0.0, 0, fixings, clockPayoff(type, 100.0),
                                                    ext::make_shared<EuropeanExercise>(fixings.back()));
                option.setPricingEngine(
                    MakeMCDiscreteArithmeticAPEngine<PseudoRandom>(process).withSamples(2000).withSeed(42));
                return option.NPV();
            };
            checkClockClose(asian(h), asian(hFixings));
        }
    }
}

BOOST_AUTO_TEST_CASE(testBlackScholesThetaIsPerYearOfTheVolatility)
{
    BOOST_TEST_MESSAGE("Testing the theta from Black and Scholes' equation per year of the volatility's day "
                       "counter...");

    // blackScholesTheta took the risk-free rate, the dividend yield and the local variance at time 0 each per year of
    // its own structure's day counter (#524).  Given the expiry, it takes each per year of the volatility's over the
    // span to the expiry, as AnalyticEuropeanEngine's theta is per year of the volatility's.  From 10 November 2027,
    // over 29 February 2028, to an expiry in 366 days, on A's market with every structure on Actual365Fixed and:
    // - V, the volatility on Actual360 with A's variance to every date: a theta per year of Actual360 is A's times
    //   360/365;
    // - L, a local volatility given on Actual360 whose variance is A's: A's;
    // - I, the curves on ActualActual(ISDA), discounting to the expiry as A's do: A's, where the span's ratio of the
    //   two day counters' years isn't its first day's.  The curves' zero rates at time 0, from their discounts over
    //   0.0001 years, are up to 3.4e-11 off each curve's rate there, relatively, and up to 6.0e-12 on A's, so I's theta
    //   is checked to 1e-10.
    Settings::instance().evaluationDate() = Date(10, November, 2027);
    const Date today = Settings::instance().evaluationDate();
    const Integer days = 366;
    const Date expiry = today + days;
    const DayCounter a365 = Actual365Fixed(), a360 = Actual360(), isda = ActualActual(ActualActual::ISDA);
    const Volatility vol = 0.20;
    // Actual360's year to come, 365/360 of Actual365Fixed's
    const Real a360Year = a360.yearFraction(today, today + 365);
    const ClockProcess a = clockProcessTo(expiry, a365, a365, clockFlatVol(vol, a365));
    const ClockProcess v = clockProcessTo(expiry, a365, a365, clockFlatVol(vol / std::sqrt(a360Year), a360));
    const ClockProcess l = ext::make_shared<GeneralizedBlackScholesProcess>(
        a->stateVariable(), a->dividendYield(), a->riskFreeRate(), a->blackVolatility(),
        Handle<LocalVolTermStructure>(ext::make_shared<LocalConstantVol>(today, vol / std::sqrt(a360Year), a360)));
    const ClockProcess i = clockProcessTo(expiry, isda, isda, clockFlatVol(vol, a365));

    std::vector<Date> fixings;
    for (Integer month = 1; month <= 12; ++month)
        fixings.push_back(today + Period(month, Months));
    std::vector<std::pair<std::string, ClockPricer>> pricers;
    for (Option::Type type : {Option::Call, Option::Put})
    {
        const std::string option = type == Option::Call ? "call" : "put";
        pricers.emplace_back(
            "discrete geometric average " + option,
            [=](const ClockProcess& process)
            {
                DiscreteAveragingAsianOption asian(Average::Geometric, 1.0, 0, fixings, clockPayoff(type, 100.0),
                                                   ext::make_shared<EuropeanExercise>(fixings.back()));
                asian.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianEngine>(process));
                return asian.theta();
            });
        pricers.emplace_back("European " + option + ", analytic",
                             [=](const ClockProcess& process)
                             {
                                 VanillaOption european(clockPayoff(type, 100.0), clockExercise(days, false));
                                 european.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
                                 return european.theta();
                             });
        for (bool american : {false, true})
        {
            const std::string exercise = american ? "American " : "European ";
            pricers.emplace_back(
                exercise + option + ", Cox-Ross-Rubinstein's",
                binomialClockPricer<CoxRossRubinstein>(type, american, 101, &OneAssetOption::theta, days));
            pricers.emplace_back(exercise + option + ", Leisen-Reimer's",
                                 binomialClockPricer<LeisenReimer>(type, american, 101, &OneAssetOption::theta, days));
        }
    }

    for (const auto& [name, theta] : pricers)
    {
        BOOST_TEST_CONTEXT(name << "'s theta")
        {
            const Real onA = theta(a);
            BOOST_TEST_CONTEXT("the volatility on Actual360")
            {
                checkClockClose(theta(v), onA / a360Year);
            }
            BOOST_TEST_CONTEXT("a local volatility given on Actual360")
            {
                checkClockClose(theta(l), onA);
            }
            BOOST_TEST_CONTEXT("the curves on ActualActual(ISDA)")
            {
                checkClockClose(theta(i), onA, 1.0e-10);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testProcessArrayGivesEachProcessItsOwnClock, *precondition(if_speed(Fast)))
{
    BOOST_TEST_MESSAGE("Testing a process array whose processes' curves count days otherwise...");

    // StochasticProcessArray times its processes on the first one's risk-free curve, and passed that time to each
    // process, which read it as its own risk-free curve's (#520): on these markets, two assets whose curves are on
    // Actual360 or on Actual365Fixed and discount every date alike, under volatilities on Actual365Fixed, basket
    // options were up to 0.91 % apart, relatively.  It now passes each process its own time of the same date,
    // and takes the drift and the diffusion per unit of the array's time.  With the same seed each market draws the
    // same paths.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();
    const DayCounter a365 = Actual365Fixed(), a360 = Actual360();
    Matrix correlation(2, 2, 0.5);
    correlation[0][0] = correlation[1][1] = 1.0;
    const auto array =
        [&](const ext::shared_ptr<StochasticProcess1D>& first, const ext::shared_ptr<StochasticProcess1D>& second)
    {
        return ext::make_shared<StochasticProcessArray>(
            std::vector<ext::shared_ptr<StochasticProcess1D>>{first, second}, correlation);
    };
    const auto onCurves = [&](const DayCounter& first, const DayCounter& second)
    { return array(clockProcess(first, first, 0.20), clockProcess(second, second, 0.30)); };
    const auto basketPayoff = [](Option::Type type) -> ext::shared_ptr<BasketPayoff>
    {
        if (type == Option::Call)
            return ext::make_shared<MaxBasketPayoff>(clockPayoff(type, 100.0));
        return ext::make_shared<MinBasketPayoff>(clockPayoff(type, 100.0));
    };
    const auto european = [&](const ext::shared_ptr<StochasticProcessArray>& processes, Option::Type type)
    {
        BasketOption option(basketPayoff(type), clockExercise(365));
        option.setPricingEngine(
            MakeMCEuropeanBasketEngine<PseudoRandom>(processes).withSteps(12).withSamples(2000).withSeed(42));
        return option.NPV();
    };
    const auto american = [&](const ext::shared_ptr<StochasticProcessArray>& processes, Option::Type type)
    {
        BasketOption option(basketPayoff(type), clockExercise(365, true));
        option.setPricingEngine(MakeMCAmericanBasketEngine<PseudoRandom>(processes)
                                    .withSteps(50)
                                    .withCalibrationSamples(1024)
                                    .withSamples(2000)
                                    .withSeed(42));
        return option.NPV();
    };
    const std::vector<std::pair<DayCounter, DayCounter>> markets = {{a365, a360}, {a360, a365}, {a360, a360}};

    for (Option::Type type : {Option::Call, Option::Put})
    {
        BOOST_TEST_CONTEXT(type)
        {
            const auto reference = onCurves(a365, a365);
            const Real expectedEuropean = european(reference, type);
            const Real expectedAmerican = american(reference, type);
            for (const auto& [first, second] : markets)
            {
                BOOST_TEST_CONTEXT("the first asset's curves on " << first.name() << " and the second's on "
                                                                  << second.name())
                {
                    const auto processes = onCurves(first, second);
                    checkClockClose(european(processes, type), expectedEuropean);
                    checkClockClose(american(processes, type), expectedAmerican);
                }
            }
        }
    }

    // Each read, against the market on Actual365Fixed curves: over a span from 0.3 into a day to another date, between
    // the dates, and at an instant, per unit of the array's time.
    const auto at = [](const ext::shared_ptr<StochasticProcessArray>& processes, const Date& d, Real fraction)
    { return processes->time(d) + fraction * (processes->time(d + 1) - processes->time(d)); };
    const auto reference = onCurves(a365, a365);
    const Time r0 = at(reference, today + 30, 0.3), r1 = at(reference, today + 200, 0.0);
    const Array x0 = reference->initialValues();
    const Array dw = {0.7, -0.4};
    for (const auto& [first, second] : markets)
    {
        BOOST_TEST_CONTEXT("the first asset's curves on " << first.name() << " and the second's on " << second.name())
        {
            const auto processes = onCurves(first, second);
            const Time t0 = at(processes, today + 30, 0.3), t1 = at(processes, today + 200, 0.0);
            // the array's time per year of the reference's, the same on every day for these day counters
            const Real perYear = (t1 - t0) / (r1 - r0);
            const Array expectation = processes->expectation(t0, x0, t1 - t0);
            const Array evolved = processes->evolve(t0, x0, t1 - t0, dw);
            const Array drift = processes->drift(t0, x0);
            const Matrix deviation = processes->stdDeviation(t0, x0, t1 - t0);
            const Matrix diffusion = processes->diffusion(t0, x0);
            const Array expectedExpectation = reference->expectation(r0, x0, r1 - r0);
            const Array expectedEvolved = reference->evolve(r0, x0, r1 - r0, dw);
            const Array expectedDrift = reference->drift(r0, x0);
            const Matrix expectedDeviation = reference->stdDeviation(r0, x0, r1 - r0);
            const Matrix expectedDiffusion = reference->diffusion(r0, x0);
            for (Size i = 0; i < 2; ++i)
            {
                checkClockClose(expectation[i], expectedExpectation[i], 1.0e-14);
                checkClockClose(evolved[i], expectedEvolved[i], 1.0e-14);
                checkClockClose(drift[i], expectedDrift[i] / perYear, 1.0e-9);
                for (Size j = 0; j < 2; ++j)
                {
                    checkClockClose(deviation[i][j], expectedDeviation[i][j], 1.0e-14);
                    checkClockClose(diffusion[i][j], expectedDiffusion[i][j] / std::sqrt(perYear), 1.0e-14);
                }
            }
        }
    }

    // relinked to curves on another day counter, the array maps the second process's times from the next read
    {
        const auto curve = [&today](Rate rate, const DayCounter& dc)
        {
            return ext::shared_ptr<YieldTermStructure>(
                ext::make_shared<FlatForward>(today, rate / dc.yearFraction(today, today + 365), dc, Continuous));
        };
        RelinkableHandle<YieldTermStructure> riskFree(curve(0.05, a365)), dividend(curve(0.02, a365));
        const auto second = ext::make_shared<GeneralizedBlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), dividend, riskFree, clockFlatVol(0.30, a365));
        const auto processes = array(clockProcess(a365, a365, 0.20), second);
        const Real expected = european(processes, Option::Call);
        riskFree.linkTo(curve(0.05, a360));
        dividend.linkTo(curve(0.02, a360));
        BOOST_TEST_CONTEXT("the second asset's curves relinked to Actual360 ones")
        {
            checkClockClose(european(processes, Option::Call), expected);
        }
    }
}

BOOST_AUTO_TEST_CASE(testBlackScholesProcessReadsEachStructureBetweenDates)
{
    BOOST_TEST_MESSAGE("Testing that the Black-Scholes process reads each structure between the dates of its "
                       "times...");

    // GeneralizedBlackScholesProcess's time is the risk-free curve's year fraction.  It read the dividend curve and the
    // volatility at that time on their own day counters (#520).  It now reads them at the time each one's own day
    // counter gives the same date, where the risk-free day counter's year fraction is strictly increasing in the date:
    // a span's forwards and variance between its dates, and the dividend yield and the local volatility at an instant
    // per year of the risk-free curve's day counter, where the structure counts each day of a calendar year alike.
    Settings::instance().evaluationDate() = Date(10, November, 2027);
    const Date today = Settings::instance().evaluationDate();
    const DayCounter a365 = Actual365Fixed(), isda = ActualActual(ActualActual::ISDA),
                     thirty = Thirty360(Thirty360::BondBasis);
    const Volatility vol = 0.20;
    const Date expiry = today + 366;
    // whole days on each side of 29 February 2028, and the year to come
    const std::pair<Date, Date> spans[] = {
        {today, today + 30}, {Date(28, February, 2028), Date(1, March, 2028)}, {today + 30, expiry}};

    const auto checkReads = [&](const ClockProcess& process, const Handle<BlackVolTermStructure>& volTS)
    {
        const Handle<YieldTermStructure>& riskFree = process->riskFreeRate();
        const Handle<YieldTermStructure>& dividend = process->dividendYield();
        for (const auto& [d0, d1] : spans)
        {
            BOOST_TEST_CONTEXT("from " << d0 << " to " << d1)
            {
                const Time t0 = process->time(d0), dt = process->time(d1) - t0;
                const Real variance = volTS->blackVariance(d1, 100.0) - volTS->blackVariance(d0, 100.0);
                const Real growth =
                    riskFree->discount(d0) / riskFree->discount(d1) * dividend->discount(d1) / dividend->discount(d0);
                checkClockClose(process->variance(t0, 100.0, dt), variance, 1.0e-14);
                checkClockClose(process->expectation(t0, 100.0, dt), 100.0 * growth, 1.0e-14);
                checkClockClose(process->evolve(t0, 100.0, dt, 0.7),
                                100.0 * growth * std::exp(0.7 * std::sqrt(variance) - 0.5 * variance), 1.0e-14);
                // halfway through the last day, the volatility's time halfway through it
                const Time t = 0.5 * (process->time(d1 - 1) + process->time(d1));
                checkClockClose(process->variance(0.0, 100.0, t),
                                0.5 * (volTS->blackVariance(d1 - 1, 100.0) + volTS->blackVariance(d1, 100.0)), 1.0e-14);
            }
        }
    };

    // the volatility on Actual365Fixed and the curves on each day counter
    for (const auto& [riskFree, dividend] :
         {std::make_pair(a365, a365), std::make_pair(DayCounter(Actual360()), DayCounter(Actual360())),
          std::make_pair(DayCounter(Actual360()), a365), std::make_pair(a365, DayCounter(Actual360())),
          std::make_pair(isda, isda), std::make_pair(isda, a365)})
    {
        BOOST_TEST_CONTEXT("the risk-free curve on " << riskFree.name() << " and the dividend curve on "
                                                     << dividend.name())
        {
            const Handle<BlackVolTermStructure> volTS = clockFlatVol(vol, a365);
            const ClockProcess process = clockProcessTo(expiry, riskFree, dividend, volTS);
            checkReads(process, volTS);
            // per year of the risk-free curve's day counter, at an instant in 2028, where each day is 1/366 of a year
            // on ActualActual(ISDA)
            const Date d = Date(1, March, 2028);
            const Time t = process->time(d) + 0.3 * (process->time(d + 1) - process->time(d));
            const Real perYear = (riskFree.yearFraction(today, d + 1) - riskFree.yearFraction(today, d)) /
                                 (a365.yearFraction(today, d + 1) - a365.yearFraction(today, d));
            const Real dividendPerYear = (dividend.yearFraction(today, d + 1) - dividend.yearFraction(today, d)) /
                                         (riskFree.yearFraction(today, d + 1) - riskFree.yearFraction(today, d));
            const Rate q = process->dividendYield()->forwardRate(d, d + 1, dividend, Continuous).rate();
            const Rate r = process->riskFreeRate()->forwardRate(d, d + 1, riskFree, Continuous).rate();
            checkClockClose(process->diffusion(t, 100.0), vol / std::sqrt(perYear), 1.0e-14);
            checkClockClose(process->drift(t, 100.0), r - q * dividendPerYear - 0.5 * vol * vol / perYear, 1.0e-9);
        }
    }

    // a volatility curve on Actual365Fixed, which the process reads as a local volatility curve
    {
        const Handle<BlackVolTermStructure> volTS(
            ext::make_shared<BlackVarianceCurve>(today, std::vector<Date>{today + 30, Date(1, March, 2028), expiry},
                                                 std::vector<Volatility>{0.25, 0.21, 0.18}, a365));
        BOOST_TEST_CONTEXT("a volatility curve, and the curves on Actual360")
        {
            const ClockProcess process = clockProcessTo(expiry, Actual360(), Actual360(), volTS);
            checkReads(process, volTS);
            // Three days before the expiry, a time on Actual360 would be past the curve's last date as a time on
            // Actual365Fixed, where its local volatility is 0.18; at the date it is about 0.165.
            const Date d = expiry - 3;
            const Time t = process->time(d) + 0.3 * (process->time(d + 1) - process->time(d));
            const Real localVariance = (volTS->blackVariance(d + 1, 100.0) - volTS->blackVariance(d, 100.0)) /
                                       (Actual360().yearFraction(today, d + 1) - Actual360().yearFraction(today, d));
            checkClockClose(process->diffusion(t, 100.0), std::sqrt(localVariance));
        }
    }

    // relinked to a volatility on another day counter, the process maps times to that one's from the next read
    {
        RelinkableHandle<BlackVolTermStructure> volTS(clockFlatVol(vol, a365).currentLink());
        const ClockProcess process = clockProcessTo(expiry, Actual360(), Actual360(), volTS);
        for (const DayCounter& dc : {DayCounter(a365), thirty, DayCounter(Actual360()), DayCounter(a365)})
        {
            BOOST_TEST_CONTEXT("relinked to a volatility on " << dc.name())
            {
                volTS.linkTo(clockFlatVol(vol, dc).currentLink());
                checkReads(process, volTS);
            }
        }
    }

    // The volatility on Thirty360, which counts days in lumps: 31 December and 31 January count nothing, and 29
    // February 2028 two days.  An instantaneous read on it would jump from day to day, and a discretization that
    // samples it once in a step would take the step's variance from one day; the process reads it at the risk-free
    // time.
    {
        const Handle<BlackVolTermStructure> volTS = clockFlatVol(vol, thirty);
        BOOST_TEST_CONTEXT("the volatility on Thirty360")
        {
            const ClockProcess process = clockProcessTo(expiry, a365, a365, volTS);
            checkReads(process, volTS);
            for (const Date& d : {Date(31, December, 2027), Date(29, February, 2028), Date(1, March, 2028)})
            {
                BOOST_TEST_CONTEXT("on " << d)
                {
                    BOOST_CHECK_EQUAL(process->diffusion(process->time(d), 100.0), vol);
                }
            }
        }
    }

    // The dividend curve on Thirty360: its discount over a span is read between the span's dates, as on the others.
    {
        const Handle<BlackVolTermStructure> volTS = clockFlatVol(vol, a365);
        BOOST_TEST_CONTEXT("the dividend curve on Thirty360")
        {
            checkReads(clockProcessTo(expiry, a365, thirty, volTS), volTS);
        }
    }

    // Where the risk-free day counter's year fraction isn't strictly increasing in the date, a time can be the time of
    // several dates, and where the structures count days as the risk-free curve does and start with it, there's
    // nothing to map: the process reads every structure at its own time, as it did.
    {
        const Handle<BlackVolTermStructure> volTS = clockFlatVol(vol, a365);
        for (const ClockProcess& process :
             {clockProcessTo(expiry, thirty, a365, volTS), clockProcessTo(expiry, Actual360(true), a365, volTS)})
        {
            BOOST_TEST_CONTEXT("the risk-free curve on " << process->riskFreeRate()->dayCounter().name())
            {
                const Time t0 = 0.25, dt = 0.5;
                BOOST_CHECK_EQUAL(process->variance(t0, 100.0, dt),
                                  volTS->blackVariance(t0 + dt, 0.01) - volTS->blackVariance(t0, 0.01));
                BOOST_CHECK_EQUAL(
                    process->expectation(t0, 100.0, dt),
                    100.0 *
                        std::exp(
                            dt *
                            (process->riskFreeRate()->forwardRate(t0, t0 + dt, Continuous, NoFrequency, true).rate() -
                             process->dividendYield()
                                 ->forwardRate(t0, t0 + dt, Continuous, NoFrequency, true)
                                 .rate())));
                BOOST_CHECK_EQUAL(process->diffusion(t0, 100.0), vol);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testClockMapTakesEachTimeToItsDate)
{
    BOOST_TEST_MESSAGE("Testing the map from the risk-free curve's time to another day counter's...");

    Settings::instance().evaluationDate() = Date(10, November, 2027);
    const Date today = Settings::instance().evaluationDate();
    const DayCounter a365 = Actual365Fixed(), a360 = Actual360(), isda = ActualActual(ActualActual::ISDA),
                     thirty = Thirty360(Thirty360::BondBasis);

    // the identity where the day counters agree, and where the first one's year fraction isn't strictly increasing
    BOOST_CHECK(detail::ClockMap(a365, today, Actual365Fixed(), today).isIdentity());
    BOOST_CHECK(detail::ClockMap(thirty, today, a365, today).isIdentity());
    BOOST_CHECK(detail::ClockMap(Actual360(true), today, a365, today).isIdentity());
    BOOST_CHECK(detail::ClockMap(Actual365Fixed(Actual365Fixed::NoLeap), today, a365, today).isIdentity());
    BOOST_CHECK(detail::ClockMap().isIdentity());
    BOOST_CHECK(!detail::ClockMap(a365, today, a365, today).hasEvenSlope());
    // an even slope where both count each day of a calendar year alike
    BOOST_CHECK(detail::ClockMap(a360, today, a365, today).hasEvenSlope());
    BOOST_CHECK(detail::ClockMap(isda, today, a360, today).hasEvenSlope());
    BOOST_CHECK(!detail::ClockMap(a365, today, thirty, today).isIdentity());
    BOOST_CHECK(!detail::ClockMap(a365, today, thirty, today).hasEvenSlope());
    BOOST_CHECK(!detail::ClockMap(isda, today, Actual360(true), today).hasEvenSlope());

    // every whole day for three years, through 29 February 2028, to its date, and the time between two days linearly
    for (const auto& [from, to] : {std::make_pair(a365, thirty), std::make_pair(a360, isda),
                                   std::make_pair(isda, thirty), std::make_pair(isda, a365)})
    {
        BOOST_TEST_CONTEXT("from " << from.name() << " to " << to.name())
        {
            const detail::ClockMap map(from, today, to, today);
            for (Date d = today; d < today + 3 * 365; ++d)
            {
                const Time t = from.yearFraction(today, d), next = from.yearFraction(today, d + 1);
                const Time s = to.yearFraction(today, d), sNext = to.yearFraction(today, d + 1);
                BOOST_CHECK_SMALL(map(t) - s, 1.0e-15);
                BOOST_CHECK_SMALL(map(t + 0.25 * (next - t)) - (s + 0.25 * (sNext - s)), 1.0e-15);
                BOOST_CHECK_SMALL(map.slope(t + 0.25 * (next - t)) - (sNext - s) / (next - t), 1.0e-12);
            }
        }
    }

    // A time within 1e-9 days of a whole day's is that day's, since a time computed from a date can round below it:
    // just below 1 January 2028's time on Actual360, the slope to ActualActual(ISDA) is 2028's, not 2027's.
    {
        const detail::ClockMap map(a360, today, isda, today);
        const Date newYear(1, January, 2028);
        const Time t = a360.yearFraction(today, newYear) - 1.0e-12 / 360.0;
        BOOST_CHECK_SMALL(map.slope(t) - 360.0 / 366.0, 1.0e-14);
        BOOST_CHECK_SMALL(map(t) - isda.yearFraction(today, newYear), 1.0e-15);
    }

    // Over a span, the other day counter's time per unit of the first one's: from 20 December 2027 to 10 January 2028
    // Thirty360 counts 20 days where Actual365Fixed counts 21, none from 31 December to 1 January.  Over no span, the
    // slope on the day; and the identity's is 1 either way.
    {
        const detail::ClockMap map(a365, today, thirty, today);
        const Date start(20, December, 2027), end(10, January, 2028);
        const Time t1 = a365.yearFraction(today, start), t2 = a365.yearFraction(today, end);
        BOOST_CHECK_SMALL(map.slope(t1, t2) - (thirty.yearFraction(start, end) / (t2 - t1)), 1.0e-14);
        BOOST_CHECK_SMALL(map.slope(t1, t2) - (20.0 / 360.0) / (21.0 / 365.0), 1.0e-14);
        BOOST_CHECK_EQUAL(map.slope(t1, t1), map.slope(t1));
        BOOST_CHECK_EQUAL(detail::ClockMap().slope(t1, t2), 1.0);
        BOOST_CHECK_EQUAL(detail::ClockMap().slope(t1, t1), 1.0);
    }

    // no date beyond the last one there is
    BOOST_CHECK_THROW(detail::ClockMap(a360, today, a365, today)(500.0), Error);
}

namespace
{

    // A volatility on the given day counter whose variance to each date is a flat volatility's on another one, linear
    // in its own time within each day: on a market's risk-free day counter, another market's variance by date.
    class ClockedFlatVol : public BlackVarianceTermStructure
    {
      public:
        ClockedFlatVol(Volatility vol, const DayCounter& dayCounter, DayCounter counted)
        : BlackVarianceTermStructure(Settings::instance().evaluationDate(), NullCalendar(), Following, dayCounter),
          vol_(vol), counted_(std::move(counted))
        {
        }
        Date maxDate() const override { return referenceDate() + 3 * 366; }
        Real minStrike() const override { return QL_MIN_REAL; }
        Real maxStrike() const override { return QL_MAX_REAL; }

      protected:
        Real blackVarianceImpl(Time t, Real) const override
        {
            // the last day whose time is at most t, and the fraction of the next one's time past it
            const Date today = referenceDate();
            Integer day = 0, after = maxDate() - today;
            while (after - day > 1)
            {
                const Integer middle = (day + after) / 2;
                if (dayCounter().yearFraction(today, today + middle) <= t)
                    day = middle;
                else
                    after = middle;
            }
            const Time start = dayCounter().yearFraction(today, today + day),
                       end = dayCounter().yearFraction(today, today + day + 1);
            const Time counted = counted_.yearFraction(today, today + day),
                       countedEnd = counted_.yearFraction(today, today + day + 1);
            return vol_ * vol_ * (counted + (t - start) / (end - start) * (countedEnd - counted));
        }

      private:
        Volatility vol_;
        DayCounter counted_;
    };

    // A market: a process with the spot at 100, curves and a volatility on the market's day counters, and the given
    // dividend yield and volatility; so an option's second asset has its own dividend curve and volatility.
    using ClockMarket = std::function<ClockProcess(Rate dividendYield, Volatility vol)>;

    // An option's value on a market, and the tolerance, relative, its values on two markets that differ only in their
    // day counters are checked to.
    struct ClockMarketPricer
    {
        std::string name;
        std::function<Real(const ClockMarket&)> price;
        Real tolerance;
    };

    // a cash dividend of 2 in 182 days
    DividendSchedule clockDividends()
    {
        return {ext::make_shared<FixedDividend>(2.0, Date(Settings::instance().evaluationDate()) + 182)};
    }

    // Every finite-difference engine on Black-Scholes processes but the CIR hybrid's, on options expiring in the given
    // number of days, and on the local volatility too, where asked, for the engines that take it.  Each is checked to
    // about ten times what rounding moves its value by from a market on Actual365Fixed to the same one on Actual360,
    // where nothing is mapped: a grid on the risk-free curve's time rounds otherwise where that curve counts days so.
    std::vector<ClockMarketPricer> finiteDifferenceClockPricers(Integer days, bool localVol)
    {
        const Date today = Settings::instance().evaluationDate();
        std::vector<Date> fixings;
        for (Integer month = 1; month <= 12; ++month)
            fixings.push_back(today + Period(month, Months));
        Matrix correlation(2, 2, 0.5);
        correlation[0][0] = correlation[1][1] = 1.0;

        std::vector<ClockMarketPricer> pricers;
        pricers.push_back({"European call at 100",
                           [=](const ClockMarket& market)
                           {
                               VanillaOption option(clockPayoff(Option::Call, 100.0), clockExercise(days, false));
                               option.setPricingEngine(
                                   ext::make_shared<FdBlackScholesVanillaEngine>(market(0.02, 0.20), 400, 200));
                               return option.NPV();
                           },
                           2.0e-10});
        pricers.push_back({"American put at 100",
                           [=](const ClockMarket& market)
                           {
                               VanillaOption option(clockPayoff(Option::Put, 100.0), clockExercise(days, true));
                               option.setPricingEngine(
                                   ext::make_shared<FdBlackScholesVanillaEngine>(market(0.02, 0.20), 400, 200));
                               return option.NPV();
                           },
                           3.0e-10});
        if (localVol)
            pricers.push_back({"European call at 100, local volatility",
                               [=](const ClockMarket& market)
                               {
                                   VanillaOption option(clockPayoff(Option::Call, 100.0), clockExercise(days, false));
                                   option.setPricingEngine(ext::make_shared<FdBlackScholesVanillaEngine>(
                                       market(0.02, 0.20), 400, 200, 0, FdmSchemeDesc::Douglas(), true));
                                   return option.NPV();
                               },
                               2.0e-10});
        for (auto model : {FdBlackScholesVanillaEngine::Spot, FdBlackScholesVanillaEngine::Escrowed})
        {
            const std::string modelName =
                model == FdBlackScholesVanillaEngine::Spot ? ", the spot model" : ", the escrowed model";
            pricers.push_back({"European call at 100 with a dividend of 2 in 182 days" + modelName,
                               [=](const ClockMarket& market)
                               {
                                   VanillaOption option(clockPayoff(Option::Call, 100.0), clockExercise(days, false));
                                   option.setPricingEngine(MakeFdBlackScholesVanillaEngine(market(0.02, 0.20))
                                                               .withTGrid(200)
                                                               .withXGrid(400)
                                                               .withCashDividends({today + 182}, {2.0})
                                                               .withCashDividendModel(model));
                                   return option.NPV();
                               },
                               1.0e-10});
        }
        pricers.push_back({"American put at 100 with the dividend, the escrowed model",
                           [=](const ClockMarket& market)
                           {
                               VanillaOption option(clockPayoff(Option::Put, 100.0), clockExercise(days, true));
                               option.setPricingEngine(
                                   MakeFdBlackScholesVanillaEngine(market(0.02, 0.20))
                                       .withTGrid(200)
                                       .withXGrid(400)
                                       .withCashDividends({today + 182}, {2.0})
                                       .withCashDividendModel(FdBlackScholesVanillaEngine::Escrowed));
                               return option.NPV();
                           },
                           6.0e-8});
        pricers.push_back({"down-and-out call at 100 over 90 with a rebate of 2",
                           [=](const ClockMarket& market)
                           {
                               BarrierOption option(Barrier::DownOut, 90.0, 2.0, clockPayoff(Option::Call, 100.0),
                                                    clockExercise(days));
                               option.setPricingEngine(
                                   ext::make_shared<FdBlackScholesBarrierEngine>(market(0.02, 0.20), 400, 200));
                               return option.NPV();
                           },
                           4.0e-10});
        for (bool dividend : {false, true})
            pricers.push_back({dividend ? "shout put at 105 with the dividend" : "shout put at 105",
                               [=](const ClockMarket& market)
                               {
                                   VanillaOption option(clockPayoff(Option::Put, 105.0),
                                                        ext::make_shared<AmericanExercise>(today + days));
                                   option.setPricingEngine(ext::make_shared<FdBlackScholesShoutEngine>(
                                       market(0.02, 0.20), dividend ? clockDividends() : DividendSchedule(), 400, 200));
                                   return option.NPV();
                               },
                               dividend ? 3.0e-7 : 2.0e-10});
        pricers.push_back({"call at 100 on the arithmetic average of 12 monthly fixings",
                           [=](const ClockMarket& market)
                           {
                               DiscreteAveragingAsianOption option(Average::Arithmetic, 0.0, 0, fixings,
                                                                   clockPayoff(Option::Call, 100.0),
                                                                   ext::make_shared<EuropeanExercise>(fixings.back()));
                               option.setPricingEngine(
                                   ext::make_shared<FdBlackScholesAsianEngine>(market(0.02, 0.20), 100, 100, 50));
                               return option.NPV();
                           },
                           3.0e-8});
        pricers.push_back({"swing put forward at 100, 3 of 12 monthly rights",
                           [=](const ClockMarket& market)
                           {
                               VanillaSwingOption option(ext::make_shared<VanillaForwardPayoff>(Option::Put, 100.0),
                                                         ext::make_shared<SwingExercise>(fixings), 0, 3);
                               option.setPricingEngine(
                                   ext::make_shared<FdSimpleBSSwingEngine>(market(0.02, 0.20), 50, 200));
                               return option.NPV();
                           },
                           3.0e-8});
        for (bool local : {false, true})
        {
            if (local && !localVol)
                continue;
            pricers.push_back(
                {local ? "call at 100 on the larger of two assets, the second at a dividend yield of 3 % and a "
                         "volatility of 30 %, correlated at 0.5, two-dimensional, local volatility" :
                         "call at 100 on the larger of two assets, the second at a dividend yield of 3 % and a "
                         "volatility of 30 %, correlated at 0.5, two-dimensional",
                 [=](const ClockMarket& market)
                 {
                     BasketOption option(ext::make_shared<MaxBasketPayoff>(clockPayoff(Option::Call, 100.0)),
                                         clockExercise(days));
                     option.setPricingEngine(ext::make_shared<Fd2dBlackScholesVanillaEngine>(
                         market(0.02, 0.20), market(0.03, 0.30), 0.5, 100, 100, 50, 0, FdmSchemeDesc::Hundsdorfer(),
                         local));
                     return option.NPV();
                 },
                 4.0e-8});
        }
        pricers.push_back(
            {"the same, n-dimensional",
             [=](const ClockMarket& market)
             {
                 BasketOption option(ext::make_shared<MaxBasketPayoff>(clockPayoff(Option::Call, 100.0)),
                                     clockExercise(days));
                 option.setPricingEngine(ext::make_shared<FdndimBlackScholesVanillaEngine>(
                     std::vector<ClockProcess>{market(0.02, 0.20), market(0.03, 0.30)}, correlation, 30, 15));
                 return option.NPV();
             },
             8.0e-8});
        return pricers;
    }

    // A call at 100 on the CIR hybrid, whose rate runs on the risk-free curve's time, its parameters per year of that.
    ClockMarketPricer cirClockPricer(Integer days)
    {
        return {"call at 100, the CIR hybrid",
                [=](const ClockMarket& market)
                {
                    VanillaOption option(clockPayoff(Option::Call, 100.0), clockExercise(days));
                    option.setPricingEngine(
                        MakeFdCIRVanillaEngine(ext::make_shared<CoxIngersollRossProcess>(1.0792, 0.02438, 0.06, 0.0240),
                                               market(0.02, 0.20), 0.00789));
                    return option.NPV();
                },
                1.0e-12};
    }

    // the market whose curves are on the given day counters and whose volatility is on Actual365Fixed, as clockProcess
    ClockMarket clockMarket(const DayCounter& riskFree, const DayCounter& dividend)
    {
        return [=](Rate dividendYield, Volatility vol) { return clockProcess(riskFree, dividend, vol, dividendYield); };
    }

    // A local volatility on Actual365Fixed that rises from 20 % by 10 % a year, whatever the spot, or that fails
    // everywhere.
    class ClockLocalVol : public LocalVolTermStructure
    {
      public:
        explicit ClockLocalVol(bool fails)
        : LocalVolTermStructure(Settings::instance().evaluationDate(), NullCalendar(), Following, Actual365Fixed()),
          fails_(fails)
        {
        }
        Date maxDate() const override { return Date::maxDate(); }
        Real minStrike() const override { return QL_MIN_REAL; }
        Real maxStrike() const override { return QL_MAX_REAL; }

      protected:
        Volatility localVolImpl(Time t, Real) const override
        {
            QL_REQUIRE(!fails_, "no local volatility here");
            return 0.20 + 0.10 * t;
        }

      private:
        bool fails_;
    };

    // the process with such a local volatility in place of the one its Black volatility gives
    ClockProcess withClockLocalVol(const ClockProcess& process, bool fails)
    {
        return ext::make_shared<GeneralizedBlackScholesProcess>(
            process->stateVariable(), process->dividendYield(), process->riskFreeRate(), process->blackVolatility(),
            Handle<LocalVolTermStructure>(ext::make_shared<ClockLocalVol>(fails)));
    }

}

BOOST_AUTO_TEST_CASE(testFiniteDifferenceEnginesOnEveryClock, *precondition(if_speed(Fast)))
{
    BOOST_TEST_MESSAGE("Testing the finite-difference engines on curves that count days otherwise...");

    // The finite-difference engines step on the risk-free curve's time, and read the dividend curve and the volatility
    // at those times on their own day counters (#520): on these markets their values were up to 0.93 % apart,
    // relatively.  Their operators now read each between its own times of the dates of a step's two times, per unit of
    // the risk-free curve's time, and their meshers each at its own time of the date it needs.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const auto markets = clockMarkets();
    for (const auto& pricer : finiteDifferenceClockPricers(365, true))
    {
        BOOST_TEST_CONTEXT(pricer.name)
        {
            const Real expected = pricer.price(clockMarket(markets[0].first, markets[0].second));
            for (Size i = 1; i < markets.size(); ++i)
            {
                BOOST_TEST_CONTEXT("the risk-free curve on " << markets[i].first.name() << " and the dividend curve on "
                                                             << markets[i].second.name())
                {
                    checkClockClose(pricer.price(clockMarket(markets[i].first, markets[i].second)), expected,
                                    pricer.tolerance);
                }
            }
        }
    }

    // The CIR hybrid's rate runs on the risk-free curve's time, so here only the dividend curve may count days
    // otherwise: on Actual360 the call was 0.18 % off.
    const ClockMarketPricer cir = cirClockPricer(365);
    BOOST_TEST_CONTEXT(cir.name)
    {
        checkClockClose(cir.price(clockMarket(Actual365Fixed(), Actual360())),
                        cir.price(clockMarket(Actual365Fixed(), Actual365Fixed())), cir.tolerance);
    }

    // The two-asset engine steps on the first asset's risk-free curve's time, and maps it to the second's where that
    // counts days otherwise.  With the first asset on Actual365Fixed's market and the second on another, the call was
    // up to 0.11 % off, relatively (#520); with the second's structures read through its own maps from the first's
    // time, unmapped, it would be 0.43 % off with the second's risk-free curve on Actual360.
    for (bool local : {false, true})
    {
        BOOST_TEST_CONTEXT((local ? "the two-asset engine on the local volatility" : "the two-asset engine"))
        {
            const auto price = [=](const DayCounter& riskFree, const DayCounter& dividend)
            {
                BasketOption option(ext::make_shared<MaxBasketPayoff>(clockPayoff(Option::Call, 100.0)),
                                    clockExercise(365));
                option.setPricingEngine(ext::make_shared<Fd2dBlackScholesVanillaEngine>(
                    clockProcess(markets[0].first, markets[0].second, 0.20, 0.02),
                    clockProcess(riskFree, dividend, 0.30, 0.03), 0.5, 100, 100, 50, 0, FdmSchemeDesc::Hundsdorfer(),
                    local));
                return option.NPV();
            };
            const Real expected = price(markets[0].first, markets[0].second);
            for (Size i = 1; i < markets.size(); ++i)
            {
                BOOST_TEST_CONTEXT("the second asset's risk-free curve on " << markets[i].first.name()
                                                                            << " and its dividend curve on "
                                                                            << markets[i].second.name())
                {
                    checkClockClose(price(markets[i].first, markets[i].second), expected, 1.0e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testFiniteDifferenceEnginesOnDayCountersThatArentProportional)
{
    BOOST_TEST_MESSAGE("Testing the finite-difference engines on day counters that aren't proportional...");

    // From 10 November 2027 the year to come holds 29 February 2028.  G has the curves on ActualActual(ISDA), set to
    // discount to the expiry as such curves on Actual365Fixed do, under a volatility on Actual365Fixed, and G' is G
    // with a volatility on ActualActual(ISDA) whose variance to each date is G's.  H has every structure on
    // Actual365Fixed but the volatility, on Thirty360, which counts no time on some days and three days on others, and
    // H' is H with a volatility on Actual365Fixed whose variance to each date is H's.  An engine steps on the risk-free
    // curve's time, the same on G and G' and on H and H', and reads the volatility between the dates of two times, so
    // an option is worth on G what it is on G', and on H what it is on H', to rounding.  The engines but the
    // n-dimensional one, which reads the volatility by date, read it on G and H at the risk-free curve's time on its
    // own day counter (#520): G's values were from 0.051 % to 0.131 % below those on G', relatively, and H's from
    // 0.009 % below those on H' to 0.135 % above.  The engines take no local volatility here: on G' and H' the slope of
    // the variance changes from one date to the next, and the local volatility LocalVolSurface gives is that of the day
    // that holds a step's middle, so those markets don't check it.
    Settings::instance().evaluationDate() = Date(10, November, 2027);
    const Date expiry = Date(Settings::instance().evaluationDate()) + 366;
    const DayCounter a365 = Actual365Fixed(), isda = ActualActual(ActualActual::ISDA),
                     thirty = Thirty360(Thirty360::BondBasis);
    // a market with the curves on the given day counter and a flat volatility on the other, or, given a third, the
    // volatility on the other day counter with a flat one's variance by date on the third
    const auto market = [=](const DayCounter& curves, const DayCounter& volDayCounter, const DayCounter& counted)
    {
        return ClockMarket(
            [=](Rate dividendYield, Volatility vol)
            {
                const Handle<BlackVolTermStructure> volTS =
                    counted.empty() ?
                        clockFlatVol(vol, volDayCounter) :
                        Handle<BlackVolTermStructure>(ext::make_shared<ClockedFlatVol>(vol, volDayCounter, counted));
                return clockProcessTo(expiry, curves, curves, volTS, dividendYield);
            });
    };
    const ClockMarket g = market(isda, a365, DayCounter()), gPrime = market(isda, isda, a365);
    const ClockMarket h = market(a365, thirty, DayCounter()), hPrime = market(a365, a365, thirty);

    std::vector<ClockMarketPricer> pricers = finiteDifferenceClockPricers(366, false);
    pricers.push_back(cirClockPricer(366));
    for (const auto& pricer : pricers)
    {
        BOOST_TEST_CONTEXT(pricer.name)
        {
            BOOST_TEST_CONTEXT("the curves on ActualActual(ISDA)")
            {
                checkClockClose(pricer.price(g), pricer.price(gPrime), 1.0e-12);
            }
            BOOST_TEST_CONTEXT("the volatility on Thirty360")
            {
                checkClockClose(pricer.price(h), pricer.price(hPrime), 1.0e-12);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testFiniteDifferenceOperatorsAndMeshersOnEveryClock)
{
    BOOST_TEST_MESSAGE("Testing the finite-difference operators and meshers on curves that count days otherwise...");

    // The Black-Scholes operators, backward and forward, the two-asset one and the CIR hybrid's take the dividend
    // curve and the volatility between their own times of the dates of a step's two times, per unit of the risk-free
    // curve's time, and a local volatility at its own time of the step's middle (#520).  So over the step between two
    // dates each takes the same drift and variance on every market: applied to a function on a mesh, times the step,
    // each gives what it gives on Actual365Fixed's market.  The forward operator has no engine here, and the engines'
    // cases take flat volatilities, whose local volatility is the same at every time.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();
    const auto mesh =
        ext::make_shared<FdmMesherComposite>(ext::make_shared<Uniform1dMesher>(std::log(50.0), std::log(200.0), 41));
    const Array x = mesh->locations(0);
    Array f(x.size());
    for (Size i = 0; i < x.size(); ++i)
        f[i] = std::exp(x[i]) * (1.0 + 0.1 * std::sin(10.0 * x[i]));

    // the volatility an operator takes: the Black one, the local one the process gives from it, one rising in time, or
    // one that fails everywhere, where the operator takes 20 % in its place
    enum class ClockVol
    {
        Black,
        Local,
        Rising,
        Failing
    };
    const std::vector<std::pair<ClockVol, std::string>> vols = {
        {ClockVol::Black, "the Black volatility"},
        {ClockVol::Local, "the local volatility"},
        {ClockVol::Rising, "a local volatility rising in time"},
        {ClockVol::Failing, "a local volatility that fails, with 20 % in its place"}};
    const auto withVol = [](const ClockProcess& process, ClockVol vol)
    {
        return vol == ClockVol::Rising || vol == ClockVol::Failing ?
                   withClockLocalVol(process, vol == ClockVol::Failing) :
                   process;
    };
    const auto overwrite = [](ClockVol vol) { return vol == ClockVol::Failing ? 0.20 : -Null<Real>(); };

    // the operator applied to f over the step between the two dates, times the step
    const auto applied = [&](const ClockProcess& process, bool forward, ClockVol vol, const Date& d1, const Date& d2)
    {
        const bool localVol = vol != ClockVol::Black;
        const ext::shared_ptr<FdmLinearOpComposite> op =
            forward ? ext::shared_ptr<FdmLinearOpComposite>(
                          ext::make_shared<FdmBlackScholesFwdOp>(mesh, process, 100.0, localVol, overwrite(vol))) :
                      ext::shared_ptr<FdmLinearOpComposite>(
                          ext::make_shared<FdmBlackScholesOp>(mesh, process, 100.0, localVol, overwrite(vol)));
        const Time t1 = process->time(d1), t2 = process->time(d2);
        op->setTime(t1, t2);
        return Array(op->apply(f) * (t2 - t1));
    };
    const auto checkArraysClose = [](const Array& calculated, const Array& expected, Real tolerance)
    {
        BOOST_REQUIRE_EQUAL(calculated.size(), expected.size());
        for (Size i = 0; i < expected.size(); ++i)
            checkClockClose(calculated[i], expected[i], tolerance);
    };

    // From 20 December 2026 to 10 January 2027 Thirty360 counts 20 days, none from 31 December to 1 January, where
    // Actual365Fixed counts 21: a flat volatility on Thirty360 gives that step the variance of a flat one on
    // Actual365Fixed scaled by 20/360 over 21/365, and a flat dividend curve on Thirty360 the dividend of one on
    // Actual365Fixed at its rate scaled so.
    const Date d1 = today + 40, d2 = today + 61;
    const DayCounter a365 = Actual365Fixed(), thirty = Thirty360(Thirty360::BondBasis);
    const Real ratio = thirty.yearFraction(d1, d2) / a365.yearFraction(d1, d2);
    const auto thirtyVol = [&](Volatility vol, Rate dividendYield)
    { return clockProcessTo(today + 365, a365, a365, clockFlatVol(vol, thirty), dividendYield); };
    const auto scaledVol = [&](Volatility vol, Rate dividendYield)
    { return clockProcessTo(today + 365, a365, a365, clockFlatVol(vol * std::sqrt(ratio), a365), dividendYield); };
    const ClockProcess thirtyDividend = clockProcessTo(today + 365, a365, thirty, clockFlatVol(0.20, a365)),
                       scaledDividend = clockProcessTo(today + 365, a365, a365, clockFlatVol(0.20, a365), 0.02 * ratio);

    const auto markets = clockMarkets();
    const auto marketName = [&](Size i)
    {
        return "the risk-free curve on " + markets[i].first.name() + " and the dividend curve on " +
               markets[i].second.name();
    };
    for (bool forward : {false, true})
    {
        for (const auto& entry : vols)
        {
            const ClockVol vol = entry.first;
            BOOST_TEST_CONTEXT((forward ? "the forward operator on " : "the backward operator on ") << entry.second)
            {
                const auto process = [&](Size i)
                { return withVol(clockProcess(markets[i].first, markets[i].second, 0.20), vol); };
                const Array expected = applied(process(0), forward, vol, today + 30, today + 61);
                for (Size i = 1; i < markets.size(); ++i)
                {
                    BOOST_TEST_CONTEXT(marketName(i))
                    {
                        checkArraysClose(applied(process(i), forward, vol, today + 30, today + 61), expected, 1.0e-12);
                    }
                }
                if (vol == ClockVol::Black || vol == ClockVol::Local)
                {
                    BOOST_TEST_CONTEXT("the volatility on Thirty360")
                    {
                        checkArraysClose(applied(thirtyVol(0.20, 0.02), forward, vol, d1, d2),
                                         applied(scaledVol(0.20, 0.02), forward, vol, d1, d2), 1.0e-12);
                    }
                }
                if (vol == ClockVol::Black)
                {
                    BOOST_TEST_CONTEXT("the dividend curve on Thirty360")
                    {
                        checkArraysClose(applied(thirtyDividend, forward, vol, d1, d2),
                                         applied(scaledDividend, forward, vol, d1, d2), 1.0e-12);
                    }
                }
            }
        }
    }

    // The two-asset operator takes each asset's volatility so too, in the correlation term as in the asset's own.
    const auto mesh2 =
        ext::make_shared<FdmMesherComposite>(ext::make_shared<Uniform1dMesher>(std::log(50.0), std::log(200.0), 21),
                                             ext::make_shared<Uniform1dMesher>(std::log(50.0), std::log(200.0), 21));
    Array f2(mesh2->layout()->size());
    for (const auto& iter : *mesh2->layout())
    {
        const Real x1 = mesh2->location(iter, 0), x2 = mesh2->location(iter, 1);
        f2[iter.index()] = std::exp(0.5 * (x1 + x2)) * (1.0 + 0.1 * std::sin(10.0 * x1) * std::cos(7.0 * x2));
    }
    const auto applied2 =
        [&](const ClockProcess& p1, const ClockProcess& p2, ClockVol vol, const Date& start, const Date& end)
    {
        Fdm2dBlackScholesOp op(mesh2, p1, p2, 0.5, p1->time(today + 365), vol != ClockVol::Black, overwrite(vol));
        const Time t1 = p1->time(start), t2 = p1->time(end);
        op.setTime(t1, t2);
        return Array(op.apply(f2) * (t2 - t1));
    };
    // The operator steps on the first asset's risk-free time, and takes the second's risk-free time of each date from
    // it.  From 20 December to 10 January a second asset with every structure on Thirty360 has the drift and variance
    // of one with every structure on Actual365Fixed, at rates and a variance scaled by 20/360 over 21/365.
    const ClockProcess firstAsset = clockProcessTo(today + 365, a365, a365, clockFlatVol(0.20, a365));
    const auto flatAsset = [&](const DayCounter& dc, Real scale) -> ClockProcess
    {
        return ext::make_shared<GeneralizedBlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
            Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today, 0.03 * scale, dc, Continuous)),
            Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today, 0.05 * scale, dc, Continuous)),
            clockFlatVol(0.30 * std::sqrt(scale), dc));
    };
    const ClockProcess thirtyAsset = flatAsset(thirty, 1.0), scaledAsset = flatAsset(a365, ratio);
    for (const auto& entry : vols)
    {
        const ClockVol vol = entry.first;
        BOOST_TEST_CONTEXT("the two-asset operator on " << entry.second)
        {
            const auto asset = [&](Size i, Volatility v, Rate q)
            { return withVol(clockProcess(markets[i].first, markets[i].second, v, q), vol); };
            const Array expected = applied2(asset(0, 0.20, 0.02), asset(0, 0.30, 0.03), vol, today + 30, today + 61);
            for (Size i = 1; i < markets.size(); ++i)
            {
                BOOST_TEST_CONTEXT(marketName(i))
                {
                    checkArraysClose(applied2(asset(i, 0.20, 0.02), asset(i, 0.30, 0.03), vol, today + 30, today + 61),
                                     expected, 1.0e-12);
                }
                // the second asset alone on the market: the operator maps the first's risk-free time to its own
                BOOST_TEST_CONTEXT("the second asset alone on " << marketName(i))
                {
                    checkArraysClose(applied2(asset(0, 0.20, 0.02), asset(i, 0.30, 0.03), vol, today + 30, today + 61),
                                     expected, 1.0e-12);
                }
            }
            if (vol == ClockVol::Black || vol == ClockVol::Local)
            {
                BOOST_TEST_CONTEXT("the volatilities on Thirty360")
                {
                    checkArraysClose(applied2(thirtyVol(0.20, 0.02), thirtyVol(0.30, 0.03), vol, d1, d2),
                                     applied2(scaledVol(0.20, 0.02), scaledVol(0.30, 0.03), vol, d1, d2), 1.0e-12);
                }
                BOOST_TEST_CONTEXT("the second asset on Thirty360")
                {
                    checkArraysClose(applied2(firstAsset, thirtyAsset, vol, d1, d2),
                                     applied2(firstAsset, scaledAsset, vol, d1, d2), 1.0e-12);
                }
            }
        }
    }

    // The CIR hybrid's operator takes the Black-Scholes process's dividend curve and volatility so too, in its equity
    // term and in its correlation term.  Its rate runs on the risk-free curve's time, so that curve stays on
    // Actual365Fixed here.
    const auto cirMesh =
        ext::make_shared<FdmMesherComposite>(ext::make_shared<Uniform1dMesher>(std::log(50.0), std::log(200.0), 21),
                                             ext::make_shared<Uniform1dMesher>(0.0, 0.1, 11));
    Array g(cirMesh->layout()->size());
    for (const auto& iter : *cirMesh->layout())
    {
        const Real x1 = cirMesh->location(iter, 0), rate = cirMesh->location(iter, 1);
        g[iter.index()] = std::exp(x1) * (1.0 + 0.1 * std::sin(10.0 * x1)) * std::exp(-rate);
    }
    const auto appliedCir = [&](const ClockProcess& process, const Date& start, const Date& end)
    {
        FdmCIROp op(cirMesh, ext::make_shared<CoxIngersollRossProcess>(1.0792, 0.02438, 0.06, 0.0240), process, 0.5,
                    100.0);
        const Time t1 = process->time(start), t2 = process->time(end);
        op.setTime(t1, t2);
        return Array(op.apply(g) * (t2 - t1));
    };
    BOOST_TEST_CONTEXT("the CIR hybrid's operator")
    {
        BOOST_TEST_CONTEXT("the dividend curve on Actual360")
        {
            checkArraysClose(appliedCir(clockProcess(a365, Actual360(), 0.20), today + 30, today + 61),
                             appliedCir(clockProcess(a365, a365, 0.20), today + 30, today + 61), 1.0e-12);
        }
        BOOST_TEST_CONTEXT("the volatility on Thirty360")
        {
            checkArraysClose(appliedCir(thirtyVol(0.20, 0.02), d1, d2), appliedCir(scaledVol(0.20, 0.02), d1, d2),
                             1.0e-12);
        }
        BOOST_TEST_CONTEXT("the dividend curve on Thirty360")
        {
            checkArraysClose(appliedCir(thirtyDividend, d1, d2), appliedCir(scaledDividend, d1, d2), 1.0e-12);
        }
    }

    // The meshers take the dividend curve's discounts and the volatility at their own times of the dates they need,
    // so they lay out the same mesh on every market.
    const auto meshes = [&](const ClockProcess& process)
    {
        const Time maturity = process->time(today + 365);
        return std::make_pair(
            FdmBlackScholesMesher(100, process, maturity, 100.0, Null<Real>(), Null<Real>(), 0.0001, 1.5,
                                  std::pair<Real, Real>(100.0, 0.1), clockDividends())
                .locations(),
            FdmBlackScholesMultiStrikeMesher(100, process, maturity, {90.0, 100.0, 110.0}).locations());
    };
    const auto expected = meshes(clockProcess(markets[0].first, markets[0].second, 0.20));
    for (Size i = 1; i < markets.size(); ++i)
    {
        BOOST_TEST_CONTEXT(marketName(i))
        {
            const auto calculated = meshes(clockProcess(markets[i].first, markets[i].second, 0.20));
            BOOST_TEST_CONTEXT("the mesher with a dividend")
            {
                checkArraysClose(Array(calculated.first.begin(), calculated.first.end()),
                                 Array(expected.first.begin(), expected.first.end()), 1.0e-12);
            }
            BOOST_TEST_CONTEXT("the mesher for several strikes")
            {
                checkArraysClose(Array(calculated.second.begin(), calculated.second.end()),
                                 Array(expected.second.begin(), expected.second.end()), 1.0e-12);
            }
        }
    }
}

namespace
{

    // A dividend curve that starts a day after the risk-free curve and a volatility that starts two days after it,
    // and a market with every structure from today, no dividend over the first day, no variance over the first two,
    // and the same dividend and variance from then on.  None of a structure has run before its reference date, so an
    // engine prices alike on both (#518).  The curves are at 5 % and 2 %, continuous, the volatility flat from its
    // start, all on Actual365Fixed, and the spot at 100.
    ClockProcess laterStructuresProcess(Volatility vol)
    {
        const Date today = Settings::instance().evaluationDate();
        return ext::make_shared<GeneralizedBlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
            Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today + 1, 0.02, Actual365Fixed(), Continuous)),
            Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today, 0.05, Actual365Fixed(), Continuous)),
            Handle<BlackVolTermStructure>(
                ext::make_shared<BlackConstantVol>(today + 2, NullCalendar(), vol, Actual365Fixed())));
    }

    ClockProcess fromTodayProcess(Volatility vol)
    {
        const Date today = Settings::instance().evaluationDate();
        const Date far = today + 3 * 365;
        // the forward is 0 over the first day and 2 % after it
        const Handle<YieldTermStructure> dividends(ext::make_shared<ForwardCurve>(
            std::vector<Date>{today, today + 1, far}, std::vector<Rate>{0.0, 0.0, 0.02}, Actual365Fixed()));
        // the variance is 0 to the second day, and grows by vol^2 a year after it
        const Real fromStart = Actual365Fixed().yearFraction(today + 2, far);
        const Real fromToday = Actual365Fixed().yearFraction(today, far);
        const Handle<BlackVolTermStructure> volatility(ext::make_shared<BlackVarianceCurve>(
            today, std::vector<Date>{today + 2, far},
            std::vector<Volatility>{0.0, vol * std::sqrt(fromStart / fromToday)}, Actual365Fixed()));
        return ext::make_shared<GeneralizedBlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), dividends,
            Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today, 0.05, Actual365Fixed(), Continuous)),
            volatility);
    }

    // The risk-free curve the given number of days after the dividend curve and the volatility, which have run those
    // days of their rate and variance by its reference date; and the market with every structure from today and no
    // risk-free rate over those days.  An engine reads each structure from its own reference date, as
    // AnalyticEuropeanEngine does (#518), so the forward, the discount and the variance to each date are the same on
    // both.  Two days, and a dividend yield of 2 % on Actual365Fixed, unless a row says otherwise.
    ClockProcess riskFreeCurveLaterBy(Volatility vol,
                                      Integer days,
                                      Rate dividendYield = 0.02,
                                      const DayCounter& dividendDayCounter = Actual365Fixed())
    {
        const Date today = Settings::instance().evaluationDate();
        return ext::make_shared<GeneralizedBlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
            Handle<YieldTermStructure>(
                ext::make_shared<FlatForward>(today, dividendYield, dividendDayCounter, Continuous)),
            Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today + days, 0.05, Actual365Fixed(), Continuous)),
            Handle<BlackVolTermStructure>(
                ext::make_shared<BlackConstantVol>(today, NullCalendar(), vol, Actual365Fixed())));
    }

    ClockProcess laterRiskFreeProcess(Volatility vol)
    {
        return riskFreeCurveLaterBy(vol, 2);
    }

    ClockProcess noRiskFreeRateFor(Volatility vol,
                                   Integer days,
                                   Rate dividendYield = 0.02,
                                   const DayCounter& dividendDayCounter = Actual365Fixed())
    {
        const Date today = Settings::instance().evaluationDate();
        // the forward is 0 over the first days and 5 % after them
        const Handle<YieldTermStructure> riskFree(
            ext::make_shared<ForwardCurve>(std::vector<Date>{today, today + days, today + 3 * 365},
                                           std::vector<Rate>{0.0, 0.0, 0.05}, Actual365Fixed()));
        return ext::make_shared<GeneralizedBlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
            Handle<YieldTermStructure>(
                ext::make_shared<FlatForward>(today, dividendYield, dividendDayCounter, Continuous)),
            riskFree,
            Handle<BlackVolTermStructure>(
                ext::make_shared<BlackConstantVol>(today, NullCalendar(), vol, Actual365Fixed())));
    }

    ClockProcess noEarlyRiskFreeRateProcess(Volatility vol)
    {
        return noRiskFreeRateFor(vol, 2);
    }

    // The result where the structures start later is the one where every structure starts today; a pricer that
    // throws fails under its own name.
    void checkFromEachReferenceDate(const std::string& name,
                                    const ClockPricer& price,
                                    Volatility vol,
                                    Real tolerance = 1.0e-12)
    {
        BOOST_TEST_CONTEXT(name << ", at a volatility of " << vol * 100 << " %")
        {
            try
            {
                checkClockClose(price(laterStructuresProcess(vol)), price(fromTodayProcess(vol)), tolerance);
            }
            catch (std::exception& e)
            {
                BOOST_ERROR(e.what());
            }
        }
    }

    // The result where the risk-free curve starts later is the one with no risk-free rate over the days before it
    // starts.
    void checkWhereTheRiskFreeCurveStartsLater(const std::string& name,
                                               const ClockPricer& price,
                                               Volatility vol,
                                               Real tolerance = 1.0e-12,
                                               Integer days = 2,
                                               Rate dividendYield = 0.02,
                                               const DayCounter& dividendDayCounter = Actual365Fixed())
    {
        BOOST_TEST_CONTEXT(name << ", at a volatility of " << vol * 100 << " %, the risk-free curve from " << days
                                << " days on")
        {
            try
            {
                checkClockClose(price(riskFreeCurveLaterBy(vol, days, dividendYield, dividendDayCounter)),
                                price(noRiskFreeRateFor(vol, days, dividendYield, dividendDayCounter)), tolerance);
            }
            catch (std::exception& e)
            {
                BOOST_ERROR(e.what());
            }
        }
    }

    // A barrier option, on an analytic engine, in the given number of days.
    template <class Engine>
    ClockPricer laterBarrierPricer(
        Barrier::Type barrierType, Real barrier, Real rebate, Option::Type type, Real strike, Integer days)
    {
        return [=](const ClockProcess& process)
        {
            BarrierOption option(barrierType, barrier, rebate, clockPayoff(type, strike), clockExercise(days));
            option.setPricingEngine(ext::make_shared<Engine>(process));
            return option.NPV();
        };
    }

    // A double-barrier option, on an analytic engine, at the given strike in the given number of days: by default,
    // at 100 in a year.
    template <class Engine>
    ClockPricer laterDoubleBarrierPricer(DoubleBarrier::Type barrierType,
                                         Real low,
                                         Real high,
                                         Option::Type type,
                                         Real strike = 100.0,
                                         Integer days = 365)
    {
        return [=](const ClockProcess& process)
        {
            DoubleBarrierOption option(barrierType, low, high, 0.0, clockPayoff(type, strike), clockExercise(days));
            option.setPricingEngine(ext::make_shared<Engine>(process));
            return option.NPV();
        };
    }

    // The analytic engines whose reads #518 changed, and those reading through the helpers it changed, on options of
    // the given type in the given number of days; the options with dates of their own only in a year.
    std::vector<std::pair<std::string, ClockPricer>> laterAnalyticPricers(Option::Type type, Integer days)
    {
        const std::string option = type == Option::Call ? "call" : "put";
        const Date today = Settings::instance().evaluationDate();
        const Handle<Quote> correlation(ext::make_shared<SimpleQuote>(0.5));
        // in the money for the options exercised today or tomorrow, which are worth their forward's distance from it
        const Real strike = days > 1 ? 100.0 : strikeInTheMoney(type);
        const Real secondStrike = strike + (type == Option::Call ? 5.0 : -5.0);
        std::vector<std::pair<std::string, ClockPricer>> pricers = {
            {"down-and-out " + option + " over 90 with a rebate of 3",
             laterBarrierPricer<AnalyticBarrierEngine>(Barrier::DownOut, 90.0, 3.0, type, strike, days)},
            {"up-and-in " + option + " under 115",
             laterBarrierPricer<AnalyticBarrierEngine>(Barrier::UpIn, 115.0, 0.0, type, strike, days)},
            {"continuous geometric average " + option,
             [=](const ClockProcess& process)
             {
                 ContinuousAveragingAsianOption o(Average::Geometric, clockPayoff(type, strike), clockExercise(days));
                 o.setPricingEngine(ext::make_shared<AnalyticContinuousGeometricAveragePriceAsianEngine>(process));
                 return o.NPV();
             }},
            {"two-asset correlation " + option,
             [=](const ClockProcess& process)
             {
                 TwoAssetCorrelationOption o(type, strike, secondStrike, clockExercise(days));
                 o.setPricingEngine(ext::make_shared<AnalyticTwoAssetCorrelationEngine>(process, process, correlation));
                 return o.NPV();
             }},
            {"two-asset down-and-out " + option + " over 90",
             [=](const ClockProcess& process)
             {
                 TwoAssetBarrierOption o(Barrier::DownOut, 90.0, clockPayoff(type, strike), clockExercise(days));
                 o.setPricingEngine(ext::make_shared<AnalyticTwoAssetBarrierEngine>(process, process, correlation));
                 return o.NPV();
             }},
        };
        // These read the dividend curve and the volatility through the helpers since #555, and Vecer's engine takes the
        // option exercised today to AnalyticEuropeanEngine: before, they refused the options exercised today and
        // tomorrow, before the volatility starts, and QD+ the one exercised today, before the dividend curve starts.
        {
            const std::vector<std::pair<std::string, ClockPricer>> byDate = {
                {"European " + option + ", AnalyticDividendEuropeanEngine with 2 in 182 days",
                 [=](const ClockProcess& process)
                 {
                     VanillaOption o(clockPayoff(type, strike), clockExercise(days));
                     o.setPricingEngine(ext::make_shared<AnalyticDividendEuropeanEngine>(
                         process, DividendVector({today + 182}, {2.0})));
                     return o.NPV();
                 }},
                {"European " + option + ", AnalyticDividendEuropeanEngine's theta with 2 in 182 days",
                 [=](const ClockProcess& process)
                 {
                     VanillaOption o(clockPayoff(type, strike), clockExercise(days));
                     o.setPricingEngine(ext::make_shared<AnalyticDividendEuropeanEngine>(
                         process, DividendVector({today + 182}, {2.0})));
                     return o.theta();
                 }},
                {"European " + option + ", CashDividendEuropeanEngine with 2 in 60 and 240 days",
                 [=](const ClockProcess& process)
                 {
                     VanillaOption o(clockPayoff(type, strike), clockExercise(days));
                     o.setPricingEngine(ext::make_shared<CashDividendEuropeanEngine>(
                         process, DividendVector({today + 60, today + 240}, {2.0, 2.0})));
                     return o.NPV();
                 }},
                {"double knock-out " + option + " between 80 and 120",
                 laterDoubleBarrierPricer<AnalyticDoubleBarrierEngine>(DoubleBarrier::KnockOut, 80.0, 120.0, type,
                                                                       strike, days)},
                {"Vecer's continuous arithmetic average " + option,
                 [=](const ClockProcess& process)
                 {
                     ContinuousAveragingAsianOption o(Average::Arithmetic, today, clockPayoff(type, strike),
                                                      clockExercise(days));
                     o.setPricingEngine(ext::make_shared<ContinuousArithmeticAsianVecerEngine>(
                         process, Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), today, 200, 200));
                     return o.NPV();
                 }},
                {"American " + option + ", QD+",
                 [=](const ClockProcess& process)
                 {
                     VanillaOption o(clockPayoff(type, strike),
                                     ext::make_shared<AmericanExercise>(today, today + days));
                     o.setPricingEngine(ext::make_shared<QdPlusAmericanEngine>(process));
                     return o.NPV();
                 }},
            };
            pricers.insert(pricers.end(), byDate.begin(), byDate.end());
        }
        // Levy's engine returns NaN where the averaging starts on the exercise date, today (#558), and the double
        // no-touch engine refuses an option expiring today.
        if (days > 0)
        {
            pricers.emplace_back("Levy's continuous arithmetic average " + option,
                                 [=](const ClockProcess& process)
                                 {
                                     ContinuousAveragingAsianOption o(Average::Arithmetic, today,
                                                                      clockPayoff(type, strike), clockExercise(days));
                                     o.setPricingEngine(ext::make_shared<ContinuousArithmeticAsianLevyEngine>(
                                         process, Handle<Quote>(ext::make_shared<SimpleQuote>(100.0))));
                                     return o.NPV();
                                 });
            if (type == Option::Call)
                pricers.emplace_back(
                    "double no-touch paying 1 between 80 and 130",
                    [=](const ClockProcess& process)
                    {
                        DoubleBarrierOption o(DoubleBarrier::KnockOut, 80.0, 130.0, 0.0,
                                              ext::make_shared<CashOrNothingPayoff>(Option::Call, 0.0, 1.0),
                                              clockExercise(days));
                        o.setPricingEngine(ext::make_shared<AnalyticDoubleBarrierBinaryEngine>(process));
                        return o.NPV();
                    });
        }
        if (days == 365)
        {
            const std::vector<std::pair<std::string, ClockPricer>> yearly = {
                {"double knock-out " + option + " between 80 and 120, Suo and Wang's engine",
                 laterDoubleBarrierPricer<SuoWangDoubleBarrierEngine>(DoubleBarrier::KnockOut, 80.0, 120.0, type)},
                {"down-and-out " + option + " over 90 watched from 182 days",
                 [=](const ClockProcess& process)
                 {
                     PartialTimeBarrierOption o(Barrier::DownOut, PartialBarrier::EndB1, 90.0, 0.0, today + 182,
                                                clockPayoff(type, 100.0), clockExercise(365));
                     o.setPricingEngine(ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process));
                     return o.NPV();
                 }},
                {"down-and-out " + option + " over 90 watched to 182 days",
                 [=](const ClockProcess& process)
                 {
                     PartialTimeBarrierOption o(Barrier::DownOut, PartialBarrier::Start, 90.0, 0.0, today + 182,
                                                clockPayoff(type, 100.0), clockExercise(365));
                     o.setPricingEngine(ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process));
                     return o.NPV();
                 }},
                {"partial fixed-strike lookback " + option + " from 120 days",
                 [=](const ClockProcess& process)
                 {
                     ContinuousPartialFixedLookbackOption o(today + 120, clockPayoff(type, 100.0), clockExercise(365));
                     o.setPricingEngine(ext::make_shared<AnalyticContinuousPartialFixedLookbackEngine>(process));
                     return o.NPV();
                 }},
                {"partial floating-strike lookback " + option + " to 240 days",
                 [=](const ClockProcess& process)
                 {
                     ContinuousPartialFloatingLookbackOption o(
                         100.0, 1.0, today + 240, ext::make_shared<FloatingTypePayoff>(type), clockExercise(365));
                     o.setPricingEngine(ext::make_shared<AnalyticContinuousPartialFloatingLookbackEngine>(process));
                     return o.NPV();
                 }},
                {"discrete geometric average " + option + " over 12 monthly fixings",
                 [=](const ClockProcess& process)
                 {
                     std::vector<Date> fixings;
                     for (Integer month = 1; month <= 12; ++month)
                         fixings.push_back(today + Period(month, Months));
                     DiscreteAveragingAsianOption o(Average::Geometric, 1.0, 0, fixings, clockPayoff(type, 100.0),
                                                    ext::make_shared<EuropeanExercise>(fixings.back()));
                     o.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianEngine>(process));
                     return o.NPV();
                 }},
                {type == Option::Call ? "call on a call at 100, for 5 in 182 days" :
                                        "put on a call at 100, for 5 in 182 days",
                 [=](const ClockProcess& process)
                 {
                     CompoundOption o(clockPayoff(type, 5.0), clockExercise(182), clockPayoff(Option::Call, 100.0),
                                      clockExercise(365));
                     o.setPricingEngine(ext::make_shared<AnalyticCompoundOptionEngine>(process));
                     return o.NPV();
                 }},
                {"holder-extensible " + option + ", to 545 days at 105 for 1",
                 [=](const ClockProcess& process)
                 {
                     HolderExtensibleOption o(type, 1.0, today + 545, 105.0, clockPayoff(type, 100.0),
                                              clockExercise(365));
                     o.setPricingEngine(ext::make_shared<AnalyticHolderExtensibleOptionEngine>(process));
                     return o.NPV();
                 }},
                // the engine takes down-and-out calls and up-and-out puts
                {type == Option::Call ? "soft down-and-out call between 85 and 95" :
                                        "soft up-and-out put between 105 and 115",
                 [=](const ClockProcess& process)
                 {
                     SoftBarrierOption o(type == Option::Call ? Barrier::DownOut : Barrier::UpOut,
                                         type == Option::Call ? 85.0 : 105.0, type == Option::Call ? 95.0 : 115.0,
                                         clockPayoff(type, 100.0), clockExercise(365));
                     o.setPricingEngine(ext::make_shared<AnalyticSoftBarrierEngine>(process));
                     return o.NPV();
                 }},
            };
            pricers.insert(pricers.end(), yearly.begin(), yearly.end());
            if (type == Option::Call)
            {
                pricers.emplace_back(
                    "complex chooser of a call at 100 in a year or a put at 95 in 300 days, chosen in 90 days",
                    [=](const ClockProcess& process)
                    {
                        ComplexChooserOption o(today + 90, 100.0, 95.0, clockExercise(365), clockExercise(300));
                        o.setPricingEngine(ext::make_shared<AnalyticComplexChooserEngine>(process));
                        return o.NPV();
                    });
            }
        }
        return pricers;
    }

    // A vanilla option on an engine built from the process and the given arguments.
    template <class Engine, class... Args>
    ClockPricer laterVanillaPricer(const ext::shared_ptr<StrikedTypePayoff>& payoff,
                                   const ext::shared_ptr<Exercise>& exercise,
                                   Args... args)
    {
        return [=](const ClockProcess& process)
        {
            VanillaOption option(payoff, exercise);
            option.setPricingEngine(ext::make_shared<Engine>(process, args...));
            return option.NPV();
        };
    }

    // An option on two assets, each the process, made by the given function, on an engine built from the two and the
    // given arguments.
    template <class Engine, class Make, class... Args>
    ClockPricer laterTwoAssetPricer(Make make, Args... args)
    {
        return [=](const ClockProcess& process)
        {
            const auto option = make();
            option->setPricingEngine(ext::make_shared<Engine>(process, process, args...));
            return option->NPV();
        };
    }

    // A basket option on two assets, each the process, on an engine built from the two and the given arguments.
    template <class Engine, class... Args>
    ClockPricer laterBasketPricer(Option::Type type, Real first, Real second, Real strike, Integer days, Args... args)
    {
        return [=](const ClockProcess& process)
        {
            Array weights(2);
            weights[0] = first;
            weights[1] = second;
            BasketOption option(ext::make_shared<AverageBasketPayoff>(clockPayoff(type, strike), weights),
                                clockExercise(days));
            option.setPricingEngine(ext::make_shared<Engine>(std::vector<ClockProcess>{process, process}, args...));
            return option.NPV();
        };
    }

    // An arithmetic average over daily fixings from today to the exercise, or over twelve monthly ones to an exercise
    // in a year, on an engine built from the process.
    template <class Engine>
    ClockPricer laterAveragePricer(Option::Type type, Real strike, Integer days)
    {
        return [=](const ClockProcess& process)
        {
            const Date today = Settings::instance().evaluationDate();
            std::vector<Date> fixings;
            if (days < 365)
            {
                for (Integer day = 0; day <= days; ++day)
                    fixings.push_back(today + day);
            }
            else
            {
                for (Integer month = 1; month <= 12; ++month)
                    fixings.push_back(today + Period(month, Months));
            }
            DiscreteAveragingAsianOption option(Average::Arithmetic, 0.0, 0, fixings, clockPayoff(type, strike),
                                                ext::make_shared<EuropeanExercise>(fixings.back()));
            option.setPricingEngine(ext::make_shared<Engine>(process));
            return option.NPV();
        };
    }

    // More engines that read the dividend curve and the volatility through the helpers since #555, on options of the
    // given type in the given number of days: before, each refused an option exercised before either starts.  Those
    // that didn't price an option with no variance to its exercise until #571 are in laterDividendPricers(), but
    // Choi's basket and the American Margrabe engine.
    std::vector<std::pair<std::string, ClockPricer>> laterByDatePricers(Option::Type type, Integer days)
    {
        const std::string option = type == Option::Call ? "call" : "put";
        const Date today = Settings::instance().evaluationDate();
        const Real strike = days > 1 ? 100.0 : strikeInTheMoney(type);
        const auto american = [=](bool atExpiry)
        { return ext::make_shared<AmericanExercise>(today, today + days, atExpiry); };
        const auto digital = ext::make_shared<CashOrNothingPayoff>(type, type == Option::Call ? 105.0 : 95.0, 10.0);
        const auto spread = [=]()
        {
            return ext::make_shared<BasketOption>(
                ext::make_shared<SpreadBasketPayoff>(clockPayoff(type, type == Option::Call ? -10.0 : 10.0)),
                clockExercise(days));
        };
        // in the money, at quantities of 2 and 1, for a call; out of it, at 1 and 2, for a put
        const Integer first = type == Option::Call ? 2 : 1, second = type == Option::Call ? 1 : 2;
        std::vector<std::pair<std::string, ClockPricer>> pricers = {
            {"European " + option + ", AnalyticEuropeanEngine",
             laterVanillaPricer<AnalyticEuropeanEngine>(clockPayoff(type, strike), clockExercise(days))},
            {"American " + option + ", Barone-Adesi and Whaley's engine",
             laterVanillaPricer<BaroneAdesiWhaleyApproximationEngine>(clockPayoff(type, strike), american(false))},
            {"American " + option + ", Bjerksund and Stensland's engine",
             laterVanillaPricer<BjerksundStenslandApproximationEngine>(clockPayoff(type, strike), american(false))},
            {"American " + option + ", Ju's engine",
             laterVanillaPricer<JuQuadraticApproximationEngine>(clockPayoff(type, strike), american(false))},
            {"European " + option + ", AnalyticBlackVasicekEngine at a correlation of 0.5",
             laterVanillaPricer<AnalyticBlackVasicekEngine>(clockPayoff(type, strike), clockExercise(days),
                                                            ext::make_shared<Vasicek>(0.05, 0.3, 0.05, 0.01), 0.5)},
            {"arithmetic average " + option + ", Turnbull and Wakeman's engine",
             laterAveragePricer<TurnbullWakemanAsianEngine>(type, strike, days)},
            {"arithmetic average " + option + ", Choi's engine",
             laterAveragePricer<ChoiAsianEngine>(type, strike, days)},
            {"digital American " + option + " paying 10 at the hit",
             laterVanillaPricer<AnalyticDigitalAmericanEngine>(digital, american(false))},
            {"digital American " + option + " paying 10 at expiry",
             laterVanillaPricer<AnalyticDigitalAmericanEngine>(digital, american(true))},
            {"down-and-in binary " + option + " under 95 paying 10 at expiry",
             [=](const ClockProcess& process)
             {
                 BarrierOption o(Barrier::DownIn, 95.0, 0.0, ext::make_shared<CashOrNothingPayoff>(type, 100.0, 10.0),
                                 american(true));
                 o.setPricingEngine(ext::make_shared<AnalyticBinaryBarrierEngine>(process));
                 return o.NPV();
             }},
            {"writer-extensible " + option + ", by 182 days at 105",
             [=](const ClockProcess& process)
             {
                 WriterExtensibleOption o(ext::make_shared<PlainVanillaPayoff>(type, strike), clockExercise(days),
                                          ext::make_shared<PlainVanillaPayoff>(type, 105.0), clockExercise(days + 182));
                 o.setPricingEngine(ext::make_shared<AnalyticWriterExtensibleOptionEngine>(process));
                 return o.NPV();
             }},
            {"Kirk's spread " + option, laterTwoAssetPricer<KirkEngine>(spread, 0.5)},
            {"Bjerksund and Stensland's spread " + option,
             laterTwoAssetPricer<BjerksundStenslandSpreadEngine>(spread, 0.5)},
            {"single-factor basket " + option,
             laterBasketPricer<SingleFactorBsmBasketEngine>(type, 0.5, 0.5, strike, days)},
            {"European Margrabe " + option,
             laterTwoAssetPricer<AnalyticEuropeanMargrabeEngine>(
                 [=]() { return ext::make_shared<MargrabeOption>(first, second, clockExercise(days)); }, 0.5)},
        };
        // With no strike left, Turnbull and Wakeman's engine takes the average's forward alone.
        if (type == Option::Call)
            pricers.emplace_back("arithmetic average call struck at 0, Turnbull and Wakeman's engine",
                                 laterAveragePricer<TurnbullWakemanAsianEngine>(type, 0.0, days));
        const Matrix correlation = {{1.0, 0.5}, {0.5, 1.0}};
        pricers.emplace_back("Choi's basket " + option,
                             laterBasketPricer<ChoiBasketEngine>(type, 0.5, 0.5, strike, days, correlation));
        pricers.emplace_back(
            "American Margrabe " + option,
            laterTwoAssetPricer<AnalyticAmericanMargrabeEngine>(
                [=]() { return ext::make_shared<MargrabeOption>(first, second, american(false)); }, 0.5));
        // a swap that ends today has no variance per year
        if (days > 0 && type == Option::Call)
            pricers.emplace_back("replicated fair variance of a swap from today",
                                 [=](const ClockProcess& process)
                                 {
                                     std::vector<Real> calls, puts;
                                     for (Real k = 100.0; k <= 150.0; k += 5.0)
                                         calls.push_back(k);
                                     for (Real k = 100.0; k >= 50.0; k -= 5.0)
                                         puts.push_back(k);
                                     VarianceSwap o(Position::Long, 0.04, 50000.0, today, today + days);
                                     o.setPricingEngine(
                                         ext::make_shared<ReplicatingVarianceSwapEngine>(process, 5.0, calls, puts));
                                     return o.variance();
                                 });
        return pricers;
    }

    // The engines whose reads go through the helpers since #555 and which priced NaN or 0, or threw, with no variance
    // to the exercise until #571, on options of the given type exercised in the given number of days, tomorrow unless
    // a row says otherwise.
    std::vector<std::pair<std::string, ClockPricer>> laterDividendPricers(Option::Type type, Integer days = 1)
    {
        const std::string option = type == Option::Call ? "call" : "put";
        const Real strike = days > 1 ? 100.0 : strikeInTheMoney(type);
        const auto spread = [=]()
        {
            return ext::make_shared<BasketOption>(
                ext::make_shared<SpreadBasketPayoff>(clockPayoff(type, type == Option::Call ? -10.0 : 10.0)),
                clockExercise(days));
        };
        std::vector<std::pair<std::string, ClockPricer>> pricers = {
            {"European " + option + ", IntegralEngine",
             laterVanillaPricer<IntegralEngine>(clockPayoff(type, strike), clockExercise(days))},
            {"operator-splitting spread " + option, laterTwoAssetPricer<OperatorSplittingSpreadEngine>(spread, 0.5)},
            {"Deng, Li and Zhou's spread " + option,
             laterBasketPricer<DengLiZhouBasketEngine>(type, 1.0, -1.0, type == Option::Call ? -10.0 : 10.0, days,
                                                       Matrix{{1.0, 0.5}, {0.5, 1.0}})},
            {"Stulz's " + option + " on the maximum",
             laterTwoAssetPricer<StulzEngine>(
                 [=]()
                 {
                     return ext::make_shared<BasketOption>(ext::make_shared<MaxBasketPayoff>(clockPayoff(type, strike)),
                                                           clockExercise(days));
                 },
                 0.5)},
        };
        // at the money, at quantities of 1 and 1
        if (type == Option::Call)
            pricers.emplace_back(
                "European Margrabe exchange at the money",
                laterTwoAssetPricer<AnalyticEuropeanMargrabeEngine>(
                    [=]() { return ext::make_shared<MargrabeOption>(1, 1, clockExercise(days)); }, 0.5));
        return pricers;
    }

    // The continuous lookbacks in the given number of days, a year unless a row says otherwise, which return NaN
    // without variance (#516).
    std::vector<std::pair<std::string, ClockPricer>> laterLookbackPricers(Option::Type type, Integer days = 365)
    {
        const std::string option = type == Option::Call ? "call" : "put";
        return {{"fixed-strike lookback " + option,
                 [=](const ClockProcess& process)
                 {
                     ContinuousFixedLookbackOption o(100.0, clockPayoff(type, 100.0), clockExercise(days));
                     o.setPricingEngine(ext::make_shared<AnalyticContinuousFixedLookbackEngine>(process));
                     return o.NPV();
                 }},
                {"floating-strike lookback " + option, [=](const ClockProcess& process)
                 {
                     ContinuousFloatingLookbackOption o(100.0, ext::make_shared<FloatingTypePayoff>(type),
                                                        clockExercise(days));
                     o.setPricingEngine(ext::make_shared<AnalyticContinuousFloatingLookbackEngine>(process));
                     return o.NPV();
                 }}};
    }

    // The engines with dates of their own, on options of the given type at 100, with that date the given number of days
    // out and exercised in the given number of days: the partial-time barriers' cover date, the partial lookbacks'
    // start or end, the mother's expiry, and the choosing date between a call at 100 and a put at 95, the put exercised
    // in 300 days where the call is in a year, with it otherwise.
    std::vector<std::pair<std::string, ClockPricer>>
    laterDatedPricers(Option::Type type, Integer dateDays, Integer days)
    {
        const std::string option = type == Option::Call ? "call" : "put";
        const std::string day = "day " + std::to_string(dateDays);
        const Date today = Settings::instance().evaluationDate();
        const Date date = today + dateDays;
        const auto barrierPricer = [=](Barrier::Type barrierType, PartialBarrier::Range range, Real barrier)
        {
            return [=](const ClockProcess& process)
            {
                PartialTimeBarrierOption o(barrierType, range, barrier, 0.0, date, clockPayoff(type, 100.0),
                                           clockExercise(days));
                o.setPricingEngine(ext::make_shared<AnalyticPartialTimeBarrierOptionEngine>(process));
                return o.NPV();
            };
        };
        std::vector<std::pair<std::string, ClockPricer>> pricers = {
            {"down-and-out " + option + " over 90 watched from " + day,
             barrierPricer(Barrier::DownOut, PartialBarrier::EndB1, 90.0)},
            {"down-and-out " + option + " over 90 watched to " + day,
             barrierPricer(Barrier::DownOut, PartialBarrier::Start, 90.0)},
            // out at once where the underlying is past the barrier on the cover date, as the spot is
            {(type == Option::Call ? "down-and-out call over 101" : "up-and-out put under 99") +
                 std::string(" watched from ") + day + ", out at once past the barrier then",
             barrierPricer(type == Option::Call ? Barrier::DownOut : Barrier::UpOut, PartialBarrier::EndB2,
                           type == Option::Call ? 101.0 : 99.0)},
            {"partial fixed-strike lookback " + option + " from " + day,
             [=](const ClockProcess& process)
             {
                 ContinuousPartialFixedLookbackOption o(date, clockPayoff(type, 100.0), clockExercise(days));
                 o.setPricingEngine(ext::make_shared<AnalyticContinuousPartialFixedLookbackEngine>(process));
                 return o.NPV();
             }},
            {"partial floating-strike lookback " + option + " to " + day,
             [=](const ClockProcess& process)
             {
                 ContinuousPartialFloatingLookbackOption o(100.0, 1.0, date, ext::make_shared<FloatingTypePayoff>(type),
                                                           clockExercise(days));
                 o.setPricingEngine(ext::make_shared<AnalyticContinuousPartialFloatingLookbackEngine>(process));
                 return o.NPV();
             }},
            {option + " on a call at 100, for 5 on " + day,
             [=](const ClockProcess& process)
             {
                 CompoundOption o(clockPayoff(type, 5.0), clockExercise(dateDays), clockPayoff(Option::Call, 100.0),
                                  clockExercise(days));
                 o.setPricingEngine(ext::make_shared<AnalyticCompoundOptionEngine>(process));
                 return o.NPV();
             }},
            {"theta of the " + option + " on a call at 100, for 5 on " + day,
             [=](const ClockProcess& process)
             {
                 CompoundOption o(clockPayoff(type, 5.0), clockExercise(dateDays), clockPayoff(Option::Call, 100.0),
                                  clockExercise(days));
                 o.setPricingEngine(ext::make_shared<AnalyticCompoundOptionEngine>(process));
                 return o.theta();
             }},
        };
        if (type == Option::Call)
            pricers.emplace_back("complex chooser of a call at 100 or a put at 95, chosen on " + day,
                                 [=](const ClockProcess& process)
                                 {
                                     ComplexChooserOption o(date, 100.0, 95.0, clockExercise(days),
                                                            clockExercise(days == 365 ? 300 : days));
                                     o.setPricingEngine(ext::make_shared<AnalyticComplexChooserEngine>(process));
                                     return o.NPV();
                                 });
        return pricers;
    }

    // The dividend engines on options of the given type at 100, exercised in the given number of days, with a dividend
    // of 2 tomorrow and another in 182 days; and the cash dividend engine with a dividend of 2 today alone, which it
    // prices with AnalyticDividendEuropeanEngine.
    std::vector<std::pair<std::string, ClockPricer>> laterDividendEnginePricers(Option::Type type, Integer days)
    {
        const std::string option = type == Option::Call ? "call" : "put";
        const Date today = Settings::instance().evaluationDate();
        const DividendSchedule dividends = DividendVector({today + 1, today + 182}, {2.0, 2.0});
        const std::string analytic = " at 100, AnalyticDividendEuropeanEngine with 2 tomorrow and in 182 days";
        return {
            {"European " + option + analytic, laterVanillaPricer<AnalyticDividendEuropeanEngine>(
                                                  clockPayoff(type, 100.0), clockExercise(days), dividends)},
            {"theta of the European " + option + analytic,
             [=](const ClockProcess& process)
             {
                 VanillaOption o(clockPayoff(type, 100.0), clockExercise(days));
                 o.setPricingEngine(ext::make_shared<AnalyticDividendEuropeanEngine>(process, dividends));
                 return o.theta();
             }},
            {"European " + option + " at 100, CashDividendEuropeanEngine with 2 tomorrow and in 182 days",
             laterVanillaPricer<CashDividendEuropeanEngine>(clockPayoff(type, 100.0), clockExercise(days), dividends)},
            {"European " + option + " at 100, CashDividendEuropeanEngine with 2 today",
             laterVanillaPricer<CashDividendEuropeanEngine>(clockPayoff(type, 100.0), clockExercise(days),
                                                            DividendVector({today}, {2.0}))},
        };
    }

    // The Vanna-Volga engine on a double knock-out over 80 and under 120, struck at 100, on the given curves, with a
    // smile of 20 % at the money, 22 % at a 25-delta put and 21 % at a 25-delta call.
    template <class Engine>
    Real vannaVolgaPrice(const Handle<YieldTermStructure>& domestic,
                         const Handle<YieldTermStructure>& foreign,
                         Option::Type type,
                         Real rebate,
                         const Date& exercise)
    {
        const auto quote = [](Real value) { return Handle<Quote>(ext::make_shared<SimpleQuote>(value)); };
        const Handle<DeltaVolQuote> atm(
            ext::make_shared<DeltaVolQuote>(quote(0.20), DeltaVolQuote::Fwd, 1.0, DeltaVolQuote::AtmDeltaNeutral));
        const Handle<DeltaVolQuote> put25(ext::make_shared<DeltaVolQuote>(-0.25, quote(0.22), 1.0, DeltaVolQuote::Fwd));
        const Handle<DeltaVolQuote> call25(ext::make_shared<DeltaVolQuote>(0.25, quote(0.21), 1.0, DeltaVolQuote::Fwd));
        DoubleBarrierOption option(DoubleBarrier::KnockOut, 80.0, 120.0, rebate, clockPayoff(type, 100.0),
                                   ext::make_shared<EuropeanExercise>(exercise));
        option.setPricingEngine(ext::make_shared<VannaVolgaDoubleBarrierEngine<Engine>>(
            atm, put25, call25, quote(100.0), domestic, foreign));
        return option.NPV();
    }

}

BOOST_AUTO_TEST_CASE(testAnalyticEnginesReadEachStructureFromItsReferenceDate)
{
    BOOST_TEST_MESSAGE("Testing the analytic engines on a dividend curve and a volatility that start later...");

    // A dividend curve or a volatility that started after the risk-free curve was read as if it started with it, over
    // the expiry's span from its own reference date (#518): on these markets prices were up to 1.3e-2 apart,
    // relatively, and the barrier and Asian engines refused the options exercised today and tomorrow.  Each is now
    // read from its own reference date, with none of it before.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    Settings::instance().includeReferenceDateEvents() = true; // for the options exercised today

    for (Option::Type type : {Option::Call, Option::Put})
    {
        // in a year, and tomorrow and today, before the volatility starts
        for (Integer days : {365, 1, 0})
        {
            for (const auto& [name, price] : laterAnalyticPricers(type, days))
            {
                for (Volatility vol : {0.20, 0.0})
                    checkFromEachReferenceDate(name + ", in " + std::to_string(days) + " days", price, vol);
            }
        }
        for (const auto& [name, price] : laterLookbackPricers(type))
            checkFromEachReferenceDate(name, price, 0.20);
    }

    // FFTVanillaEngine needs a constant volatility, so it is checked against a market with every structure from the
    // risk-free curve's reference date, at the volatility and the dividend yield that give the same variance and the
    // same dividend discount to the expiry: where the dividend curve and the volatility start after the risk-free
    // curve, and where they start two days before it, as on the market of the risk-free curve from two days later.
    const Date today = Settings::instance().evaluationDate();
    const auto equivalent = [](const Date& from, Real dividendSpan, Real varianceSpan)
    {
        return ext::make_shared<GeneralizedBlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
            Handle<YieldTermStructure>(
                ext::make_shared<FlatForward>(from, 0.02 * dividendSpan, Actual365Fixed(), Continuous)),
            Handle<YieldTermStructure>(ext::make_shared<FlatForward>(from, 0.05, Actual365Fixed(), Continuous)),
            Handle<BlackVolTermStructure>(ext::make_shared<BlackConstantVol>(
                from, NullCalendar(), 0.20 * std::sqrt(varianceSpan), Actual365Fixed())));
    };
    const std::tuple<std::string, ClockProcess, ClockProcess> markets[] = {
        {"structures after the risk-free curve", laterStructuresProcess(0.20),
         equivalent(today, 364.0 / 365.0, 363.0 / 365.0)},
        {"structures before the risk-free curve", laterRiskFreeProcess(0.20),
         equivalent(today + 2, 365.0 / 363.0, 365.0 / 363.0)}};
    for (const auto& [market, process, same] : markets)
    {
        for (Option::Type type : {Option::Call, Option::Put})
        {
            BOOST_TEST_CONTEXT("FFTVanillaEngine's European " << (type == Option::Call ? "call" : "put") << ", "
                                                              << market)
            {
                const auto fft = [=](const ClockProcess& p)
                {
                    VanillaOption option(clockPayoff(type, 100.0), clockExercise(365));
                    option.setPricingEngine(ext::make_shared<FFTVanillaEngine>(p));
                    return option.NPV();
                };
                checkClockClose(fft(process), fft(same));
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBinomialEnginesReadEachStructureFromItsReferenceDate)
{
    BOOST_TEST_MESSAGE("Testing the binomial engines on a dividend curve and a volatility that start later...");

    // The binomial engines took the dividend yield and the volatility to the expiry from each one's own reference
    // date, as if it started with the risk-free curve (#518): on these markets their values were up to 5.3e-3 apart,
    // relatively, and an American put's theta -2.7 where it is 2.4.  The vanilla engines' theta takes the rates and the
    // local volatility where the clock starts, on these markets the risk-free curve's reference date, at which a
    // structure that starts later has none (#623).
    Settings::instance().evaluationDate() = Date(10, November, 2026);

    for (const auto& [name, price] : binomialClockPricers())
        checkFromEachReferenceDate(name, price, 0.20);
    for (const auto& [name, theta] : binomialThetaPricers())
        checkFromEachReferenceDate(name, theta, 0.20);
}

BOOST_AUTO_TEST_CASE(testEnginesOnStructuresThatStartBeforeTheRiskFreeCurve)
{
    BOOST_TEST_MESSAGE("Testing engines on a dividend curve and a volatility that start before the risk-free "
                       "curve...");

    // A dividend curve and a volatility that start two days before the risk-free curve have run two days of their
    // rate and variance by its reference date, and an engine counts them, as AnalyticEuropeanEngine does (#518): it
    // prices as on the market with every structure from today and no risk-free rate over the first two days.  Before,
    // prices there were up to 1.3e-2 apart, relatively, and the trees' 6.1e-3.  The engines time the option from the
    // earliest of the structures' reference dates (#557): those that timed it from the risk-free curve's spread the
    // first two days over the option's life where they time other dates on that clock, the averaging's, the model's
    // or the year a variance is per, and gave an option exercised on the risk-free curve's reference date variance and
    // no time.  Before, Levy's and the discrete geometric average's were up to 0.55 % apart a year out, and on that
    // date Ikeda and Kunitomo's double-barrier engine priced 0, Suo and Wang's and the discrete geometric average's
    // up to 18 % below, the two-asset barrier engine NaN, and QD+ and the trees refused the option.  The day before
    // it, and three days on where the risk-free curve starts five days on, the engines read the risk-free curve on the
    // clock, with no rate before it starts, and price as on that market (#615): before, most refused the option,
    // reading the risk-free curve by date before its reference date.  The extensible options read it at their second
    // dates too, which the risk-free curve from 400 days on puts before it.  The engines with dates of their own and
    // the dividend engines time the option from the clock's start too, and take the dividends paid from then on
    // (#616): before, a cover date, a lookback period's start or end, a mother's expiry or a choosing date before the
    // risk-free curve's reference date was refused, and the dividend engines left out a dividend paid before it and
    // refused an option exercised before it.  The trees' theta and the discrete geometric average's read the rates
    // and the local volatility where the clock starts, with no risk-free rate there (#623): before, they read them on
    // the risk-free curve's reference date, 2.3 to 2.5 a year apart, and 4.6 to 8.2 where the dividend curve and the
    // volatility change after the first day.
    // Not checked: Vecer's, which times the option from today (#566); Bjerksund and Stensland's American engine before
    // the risk-free curve's reference date, where it reads the curve by date (#575); theta, but the European
    // Margrabe, compound, dividend, binomial and discrete geometric average engines'; and the trees at no volatility,
    // which they refuse.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const auto refusesBeforeTheRiskFreeCurve = [](const std::string& name)
    { return name.find("Bjerksund and Stensland's engine") != std::string::npos; };

    for (Option::Type type : {Option::Call, Option::Put})
    {
        // in a year, on the risk-free curve's reference date, and the day before it
        for (Integer days : {365, 2, 1})
        {
            for (const auto& [name, price] : laterAnalyticPricers(type, days))
            {
                if (name.find("Vecer") != std::string::npos || (days == 1 && refusesBeforeTheRiskFreeCurve(name)))
                    continue;
                for (Volatility vol : {0.20, 0.0})
                    checkWhereTheRiskFreeCurveStartsLater(name + ", in " + std::to_string(days) + " days", price, vol);
            }
            for (const auto& [name, price] : laterByDatePricers(type, days))
            {
                if (days == 1 && refusesBeforeTheRiskFreeCurve(name))
                    continue;
                for (Volatility vol : {0.20, 0.0})
                    checkWhereTheRiskFreeCurveStartsLater(name + ", in " + std::to_string(days) + " days", price, vol);
            }
            for (const auto& [name, price] : laterDividendPricers(type, days))
                checkWhereTheRiskFreeCurveStartsLater(name + ", in " + std::to_string(days) + " days", price, 0.20);
            for (const auto& [name, price] : laterLookbackPricers(type, days))
            {
                checkWhereTheRiskFreeCurveStartsLater(name + ", in " + std::to_string(days) + " days", price, 0.20);
                // with no dividend yield, where no rate runs to the exercise either: the engines' limit of equal rates
                if (days < 365)
                    checkWhereTheRiskFreeCurveStartsLater(name + " with no dividend yield, in " + std::to_string(days) +
                                                              " days",
                                                          price, 0.20, 1.0e-12, 2, 0.0);
            }
            const std::string kind = type == Option::Call ? "call" : "put";
            checkWhereTheRiskFreeCurveStartsLater(
                (type == Option::Call ? "soft down-and-out call between 85 and 95, in " :
                                        "soft up-and-out put between 105 and 115, in ") +
                    std::to_string(days) + " days",
                [=](const ClockProcess& process)
                {
                    SoftBarrierOption o(type == Option::Call ? Barrier::DownOut : Barrier::UpOut,
                                        type == Option::Call ? 85.0 : 105.0, type == Option::Call ? 95.0 : 115.0,
                                        clockPayoff(type, 100.0), clockExercise(days));
                    o.setPricingEngine(ext::make_shared<AnalyticSoftBarrierEngine>(process));
                    return o.NPV();
                },
                0.20);
            for (Volatility vol : {0.20, 0.0})
                checkWhereTheRiskFreeCurveStartsLater(
                    "European " + kind + " at 100, FFTVanillaEngine, in " + std::to_string(days) + " days",
                    [=](const ClockProcess& process)
                    {
                        VanillaOption o(clockPayoff(type, 100.0), clockExercise(days));
                        o.setPricingEngine(ext::make_shared<FFTVanillaEngine>(process));
                        return o.NPV();
                    },
                    vol);
        }
        // the risk-free curve five days after the others, and options in three days
        for (const auto& [name, price] : laterAnalyticPricers(type, 3))
        {
            if (name.find("Vecer") != std::string::npos || refusesBeforeTheRiskFreeCurve(name))
                continue;
            for (Volatility vol : {0.20, 0.0})
                checkWhereTheRiskFreeCurveStartsLater(name + ", in 3 days", price, vol, 1.0e-12, 5);
        }
        for (const auto& [name, price] : laterByDatePricers(type, 3))
        {
            if (refusesBeforeTheRiskFreeCurve(name))
                continue;
            for (Volatility vol : {0.20, 0.0})
                checkWhereTheRiskFreeCurveStartsLater(name + ", in 3 days", price, vol, 1.0e-12, 5);
        }
        for (const auto& [name, price] : laterDividendPricers(type, 3))
            checkWhereTheRiskFreeCurveStartsLater(name + ", in 3 days", price, 0.20, 1.0e-12, 5);
        for (const auto& [name, price] : laterLookbackPricers(type, 3))
        {
            checkWhereTheRiskFreeCurveStartsLater(name + ", in 3 days", price, 0.20, 1.0e-12, 5);
            checkWhereTheRiskFreeCurveStartsLater(name + " with no dividend yield, in 3 days", price, 0.20, 1.0e-12, 5,
                                                  0.0);
        }
        // A dividend paid tomorrow, before the risk-free curve's reference date, comes off the spot on both markets,
        // and so does one paid today, the clock's start (#616): options exercised tomorrow, on that date and a year
        // out, and in three days and a year out where the risk-free curve starts five days on.
        const Integer dividendRows[][2] = {{1, 2}, {2, 2}, {365, 2}, {3, 5}, {365, 5}};
        for (const auto& row : dividendRows)
        {
            const Integer days = row[0], gap = row[1];
            for (const auto& [name, price] : laterDividendEnginePricers(type, days))
                for (Volatility vol : {0.20, 0.0})
                    checkWhereTheRiskFreeCurveStartsLater(name + ", in " + std::to_string(days) + " days", price, vol,
                                                          1.0e-12, gap);
        }
        // The dates of the engines that have them, tomorrow and on the risk-free curve's reference date, and three
        // days on where the risk-free curve starts five days on, with the options exercised a year out or the day after
        // (#616); the partial lookbacks at 20 % only, as they return NaN without variance (#516).
        const Integer datedRows[][3] = {{1, 365, 2}, {2, 365, 2}, {3, 365, 5}, {3, 4, 5}};
        for (const auto& row : datedRows)
        {
            const Integer dateDays = row[0], days = row[1], gap = row[2];
            for (const auto& [name, price] : laterDatedPricers(type, dateDays, days))
            {
                for (Volatility vol : {0.20, 0.0})
                {
                    if (vol == 0.0 && name.find("lookback") != std::string::npos)
                        continue;
                    checkWhereTheRiskFreeCurveStartsLater(name + ", in " + std::to_string(days) + " days", price, vol,
                                                          1.0e-12, gap);
                }
            }
        }
        // What the lists take only a year out: the discrete geometric average over daily fixings to the expiry, and
        // Suo and Wang's engine on the risk-free curve's reference date and the day before it, where it prices the
        // option's European part with AnalyticEuropeanEngine (#615).
        const std::string option = type == Option::Call ? "call" : "put";
        for (Integer days : {2, 1})
        {
            const Real strike = days > 1 ? 100.0 : strikeInTheMoney(type);
            for (Volatility vol : {0.20, 0.0})
            {
                checkWhereTheRiskFreeCurveStartsLater(
                    "discrete geometric average " + option + " over daily fixings, in " + std::to_string(days) +
                        " days",
                    [=](const ClockProcess& process)
                    {
                        const Date today = Settings::instance().evaluationDate();
                        std::vector<Date> fixings;
                        for (Integer day = 1; day <= days; ++day)
                            fixings.push_back(today + day);
                        DiscreteAveragingAsianOption o(Average::Geometric, 1.0, 0, fixings, clockPayoff(type, strike),
                                                       clockExercise(days));
                        o.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianEngine>(process));
                        return o.NPV();
                    },
                    vol);
                checkWhereTheRiskFreeCurveStartsLater("double knock-out " + option +
                                                          " between 80 and 120, Suo and Wang's engine, in " +
                                                          std::to_string(days) + " days",
                                                      laterDoubleBarrierPricer<SuoWangDoubleBarrierEngine>(
                                                          DoubleBarrier::KnockOut, 80.0, 120.0, type, strike, days),
                                                      vol);
            }
        }
        // A double one-touch touched at the spot pays at once, discounted from the expiry: the day before the
        // risk-free curve's reference date, with no risk-free rate.
        if (type == Option::Call)
            checkWhereTheRiskFreeCurveStartsLater(
                "double one-touch at 101 and 130 paying 1 tomorrow, touched at the spot",
                [](const ClockProcess& process)
                {
                    DoubleBarrierOption o(DoubleBarrier::KnockIn, 101.0, 130.0, 0.0,
                                          ext::make_shared<CashOrNothingPayoff>(Option::Call, 0.0, 1.0),
                                          clockExercise(1));
                    o.setPricingEngine(ext::make_shared<AnalyticDoubleBarrierBinaryEngine>(process));
                    return o.NPV();
                },
                0.20);
        // Choi's engine took a fixing on the risk-free curve's reference date for today's, the spot.
        checkWhereTheRiskFreeCurveStartsLater(
            std::string("arithmetic average ") + (type == Option::Call ? "call" : "put") +
                " over daily fixings from two to five days on, Choi's engine",
            [=](const ClockProcess& process)
            {
                const Date today = Settings::instance().evaluationDate();
                std::vector<Date> fixings;
                for (Integer day = 2; day <= 5; ++day)
                    fixings.push_back(today + day);
                DiscreteAveragingAsianOption option(Average::Arithmetic, 0.0, 0, fixings, clockPayoff(type, 100.0),
                                                    ext::make_shared<EuropeanExercise>(fixings.back()));
                option.setPricingEngine(ext::make_shared<ChoiAsianEngine>(process));
                return option.NPV();
            },
            0.20);
        // The Hull-White hybrid's short rate runs from the risk-free curve's reference date, as the curve does: an
        // option exercised on that date or before it takes no rate variance, and prices as AnalyticEuropeanEngine
        // prices it (#615).
        for (Integer days : {2, 1})
        {
            BOOST_TEST_CONTEXT("Hull-White hybrid's " << option << " at 100, in " << days << " days")
            {
                try
                {
                    const ClockProcess process = laterRiskFreeProcess(0.20);
                    VanillaOption o(clockPayoff(type, 100.0), clockExercise(days));
                    o.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
                    const Real european = o.NPV();
                    o.setPricingEngine(ext::make_shared<AnalyticBSMHullWhiteEngine>(
                        0.3, process, ext::make_shared<HullWhite>(process->riskFreeRate(), 0.1, 0.01)));
                    BOOST_CHECK_EQUAL(o.NPV(), european);
                }
                catch (std::exception& e)
                {
                    BOOST_ERROR(e.what());
                }
            }
        }
        // AnalyticEuropeanEngine on a discount curve of its own reads that curve from its reference date too.
        const Integer discounted[][3] = {{1, 2, 2}, {1, 2, 3}, {2, 2, 3}, {3, 5, 5}};
        for (const auto& row : discounted)
        {
            const Integer days = row[0], gap = row[1], discountStart = row[2];
            checkWhereTheRiskFreeCurveStartsLater(
                "European " + option + " at 100 on a discount curve at 4 % from " + std::to_string(discountStart) +
                    " days on, AnalyticEuropeanEngine, in " + std::to_string(days) + " days",
                [=](const ClockProcess& process)
                {
                    const Date today = Settings::instance().evaluationDate();
                    VanillaOption o(clockPayoff(type, 100.0), clockExercise(days));
                    o.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(
                        process, Handle<YieldTermStructure>(ext::make_shared<FlatForward>(
                                     today + discountStart, 0.04, Actual365Fixed(), Continuous))));
                    return o.NPV();
                },
                0.20, 1.0e-12, gap);
        }
        // The holder-extensible option exercised before the risk-free curve starts and extended to 30 days on; and
        // both extensible options with both dates before it, where the risk-free curve starts 400 days on.
        const Integer extended[][2] = {{1, 2}, {3, 5}, {1, 400}};
        for (const auto& row : extended)
        {
            const Integer days = row[0], gap = row[1];
            checkWhereTheRiskFreeCurveStartsLater(
                "holder-extensible " + option + " at 100, to 30 days at 105 for 1, in " + std::to_string(days) +
                    " days",
                [=](const ClockProcess& process)
                {
                    const Date today = Settings::instance().evaluationDate();
                    HolderExtensibleOption o(type, 1.0, today + 30, 105.0, clockPayoff(type, 100.0),
                                             clockExercise(days));
                    o.setPricingEngine(ext::make_shared<AnalyticHolderExtensibleOptionEngine>(process));
                    return o.NPV();
                },
                0.20, 1.0e-12, gap);
        }
        for (const auto& [name, price] : laterByDatePricers(type, 1))
        {
            if (name.find("writer-extensible") != std::string::npos)
                checkWhereTheRiskFreeCurveStartsLater(name + ", in 1 day", price, 0.20, 1.0e-12, 400);
        }
        // No risk-free rate runs before the risk-free curve starts, so the day before it an option's rho to that curve
        // is 0, as its central difference is.  Barone-Adesi and Whaley's and Ju's engines give a rho to an American
        // put alone, which they price as a European one there, with no rate to its exercise.
        {
            const ClockProcess process = laterRiskFreeProcess(0.20);
            const Date today = Settings::instance().evaluationDate();
            const auto checkNoRho = [](const std::string& name, const auto& payoff, const auto& exercise,
                                       const ext::shared_ptr<PricingEngine>& engine)
            {
                BOOST_TEST_CONTEXT(name)
                {
                    try
                    {
                        VanillaOption o(payoff, exercise);
                        o.setPricingEngine(engine);
                        BOOST_CHECK_EQUAL(o.rho(), 0.0);
                    }
                    catch (std::exception& e)
                    {
                        BOOST_ERROR(e.what());
                    }
                }
            };
            const auto american = ext::make_shared<AmericanExercise>(today, today + 1);
            checkNoRho("European " + option + " at 100, AnalyticEuropeanEngine, in 1 day", clockPayoff(type, 100.0),
                       clockExercise(1), ext::make_shared<AnalyticEuropeanEngine>(process));
            checkNoRho("European " + option + " at 100, AnalyticDividendEuropeanEngine with 2 tomorrow, in 1 day",
                       clockPayoff(type, 100.0), clockExercise(1),
                       ext::make_shared<AnalyticDividendEuropeanEngine>(process, DividendVector({today + 1}, {2.0})));
            checkNoRho("digital American " + option + " paying 10 at the hit, in 1 day",
                       ext::make_shared<CashOrNothingPayoff>(type, type == Option::Call ? 105.0 : 95.0, 10.0), american,
                       ext::make_shared<AnalyticDigitalAmericanEngine>(process));
            if (type == Option::Put)
            {
                checkNoRho("American put at 100, Barone-Adesi and Whaley's engine, in 1 day", clockPayoff(type, 100.0),
                           american, ext::make_shared<BaroneAdesiWhaleyApproximationEngine>(process));
                checkNoRho("American put at 100, Ju's engine, in 1 day", clockPayoff(type, 100.0), american,
                           ext::make_shared<JuQuadraticApproximationEngine>(process));
            }
        }
        // The European Margrabe engine takes the option's time on the clock too, which only its theta reads, so its
        // theta is the same on both markets.
        if (type == Option::Call)
        {
            for (Integer days : {1, 2, 365})
                checkWhereTheRiskFreeCurveStartsLater(
                    "theta of the European Margrabe exchange at the money, in " + std::to_string(days) + " days",
                    [=](const ClockProcess& process)
                    {
                        MargrabeOption o(1, 1, clockExercise(days));
                        o.setPricingEngine(ext::make_shared<AnalyticEuropeanMargrabeEngine>(process, process, 0.5));
                        return o.theta();
                    },
                    0.20);
        }
    }
    // On the two markets the trees take the same rate, dividend yield and variance in each step, but they take their
    // drift from the process's forward rates, which a curve gives over a ten-thousandth of a year, to 5e-11
    // relatively.  Those roundings differ with the rates, and the trees' values are up to 1.2e-11 apart.  Their
    // theta takes the rates and the local volatility where the clock starts, with no risk-free rate there (#623); and
    // so does the discrete geometric average's, a year out and on the risk-free curve's reference date and the day
    // before it, and in three days where the risk-free curve starts five days on.
    for (Integer days : {365, 2, 1})
    {
        for (const auto& [name, price] : binomialClockPricers(days))
            checkWhereTheRiskFreeCurveStartsLater(name + ", in " + std::to_string(days) + " days", price, 0.20,
                                                  1.0e-10);
        for (const auto& [name, theta] : binomialThetaPricers(days))
            checkWhereTheRiskFreeCurveStartsLater(name + ", in " + std::to_string(days) + " days", theta, 0.20,
                                                  1.0e-10);
    }
    for (const auto& [name, theta] : binomialThetaPricers(3))
        checkWhereTheRiskFreeCurveStartsLater(name + ", in 3 days", theta, 0.20, 1.0e-10, 5);
    // A dividend curve on 30/360 counts the days to the expiry from the clock's start otherwise than from the
    // risk-free curve's reference date, and the theta takes its rate per year of the volatility's day counter over the
    // span from the clock's start.
    const DayCounter thirty360 = Thirty360(Thirty360::BondBasis);
    for (const auto& [name, theta] : binomialThetaPricers())
        checkWhereTheRiskFreeCurveStartsLater(name + ", on a dividend curve on 30/360", theta, 0.20, 1.0e-10, 2, 0.02,
                                              thirty360);
    const auto averageTheta = [](Option::Type type, Integer days, Integer every) -> ClockPricer
    {
        return [=](const ClockProcess& process)
        {
            const Date today = Settings::instance().evaluationDate();
            std::vector<Date> fixings;
            for (Integer day = every; day < days; day += every)
                fixings.push_back(today + day);
            fixings.push_back(today + days);
            DiscreteAveragingAsianOption o(Average::Geometric, 1.0, 0, fixings, clockPayoff(type, 100.0),
                                           clockExercise(days));
            o.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianEngine>(process));
            return o.theta();
        };
    };
    const Integer averagedRows[][3] = {{365, 30, 2}, {2, 1, 2}, {1, 1, 2}, {3, 1, 5}};
    for (Option::Type type : {Option::Call, Option::Put})
    {
        const std::string average = std::string("theta of the discrete geometric average ") +
                                    (type == Option::Call ? "call" : "put") + " at 100 over fixings every ";
        for (const auto& row : averagedRows)
        {
            const Integer days = row[0], every = row[1], gap = row[2];
            checkWhereTheRiskFreeCurveStartsLater(average + std::to_string(every) + " days, in " +
                                                      std::to_string(days) + " days",
                                                  averageTheta(type, days, every), 0.20, 1.0e-12, gap);
        }
        checkWhereTheRiskFreeCurveStartsLater(average + "30 days, in 365 days, on a dividend curve on 30/360",
                                              averageTheta(type, 365, 30), 0.20, 1.0e-12, 2, 0.02, thirty360);
    }
    // A dividend curve whose forward rises from 0 to 4 % after the first day, and a volatility of 30 % over the first
    // day and about 20 % after it: the theta reads both where the clock starts, not on the risk-free curve's reference
    // date.
    {
        const Date today = Settings::instance().evaluationDate();
        const Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
        const Handle<YieldTermStructure> dividends(ext::make_shared<ForwardCurve>(
            std::vector<Date>{today, today + 1, today + 3 * 365}, std::vector<Rate>{0.0, 0.0, 0.04}, Actual365Fixed()));
        const Handle<BlackVolTermStructure> volatility(
            ext::make_shared<BlackVarianceCurve>(today, std::vector<Date>{today + 1, today + 3 * 365},
                                                 std::vector<Volatility>{0.30, 0.20}, Actual365Fixed()));
        const ClockProcess later = ext::make_shared<GeneralizedBlackScholesProcess>(
            spot, dividends,
            Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today + 2, 0.05, Actual365Fixed(), Continuous)),
            volatility);
        const ClockProcess noRate =
            ext::make_shared<GeneralizedBlackScholesProcess>(spot, dividends,
                                                             Handle<YieldTermStructure>(ext::make_shared<ForwardCurve>(
                                                                 std::vector<Date>{today, today + 2, today + 3 * 365},
                                                                 std::vector<Rate>{0.0, 0.0, 0.05}, Actual365Fixed())),
                                                             volatility);
        const auto checkTheta = [&](const std::string& name, const ClockPricer& theta, Real tolerance)
        {
            BOOST_TEST_CONTEXT(name << ", on a dividend curve and a volatility that change after the first day")
            {
                try
                {
                    checkClockClose(theta(later), theta(noRate), tolerance);
                }
                catch (std::exception& e)
                {
                    BOOST_ERROR(e.what());
                }
            }
        };
        for (const auto& [name, theta] : binomialThetaPricers())
            checkTheta(name, theta, 1.0e-10);
        for (Option::Type type : {Option::Call, Option::Put})
            checkTheta(std::string("theta of the discrete geometric average ") +
                           (type == Option::Call ? "call" : "put") + " at 100 over fixings every 30 days, in 365 days",
                       averageTheta(type, 365, 30), 1.0e-12);
    }
    // A convertible bond's tree runs from its settlement date, which settlement days put between the clock's start and
    // the risk-free curve's reference date; and a dividend tomorrow, before that date, comes off the stock.
    for (Natural settlementDays : {2U, 1U, 0U})
    {
        checkWhereTheRiskFreeCurveStartsLater(
            settlementDays == 2 ? "convertible zero-coupon bond settling in two days, 201 steps" :
            settlementDays == 1 ? "convertible zero-coupon bond settling tomorrow, 201 steps" :
                                  "convertible zero-coupon bond on a stock paying 2 tomorrow, 201 steps",
            [=](const ClockProcess& process)
            {
                const Date today = Settings::instance().evaluationDate();
                const Date maturity = today + 365;
                Schedule schedule(maturity - 1 * Years, maturity, Period(Annual), NullCalendar(), Unadjusted,
                                  Unadjusted, DateGeneration::Backward, false);
                ConvertibleZeroCouponBond bond(ext::make_shared<AmericanExercise>(today, maturity), 1.0,
                                               CallabilitySchedule(), today, settlementDays, Actual365Fixed(), schedule,
                                               100.0);
                bond.setPricingEngine(ext::make_shared<BinomialConvertibleEngine<CoxRossRubinstein>>(
                    process, 201, Handle<Quote>(ext::make_shared<SimpleQuote>(0.0)),
                    settlementDays > 0 ? DividendSchedule() : DividendVector({today + 1}, {2.0})));
                return bond.NPV();
            },
            0.20, 1.0e-10);
    }
    // The perturbative engine integrates the rates and the volatility over the engine's time; orders 0 and 1, as
    // order 2 takes seconds a price.  A year out the forward curve's jump at two days falls inside one of the first
    // order's thousand steps, and each step takes the drift from its integrals over the step (#617).  Two days out
    // the option is exercised on the risk-free curve's reference date, which the engine refused until #557 for want
    // of time to read the variance over, and a day out before the risk-free curve starts, where the engine prices it
    // from the clock's start.
    const std::pair<Natural, Natural> perturbativeRows[] = {{0, 365}, {0, 2}, {0, 1}, {1, 365}, {1, 2}, {1, 1}};
    for (const auto& row : perturbativeRows)
    {
        const Natural order = row.first, days = row.second;
        checkWhereTheRiskFreeCurveStartsLater(
            "perturbative up-and-out put at 100 under 120, order " + std::to_string(order) + ", exercised in " +
                std::to_string(days) + (days == 1 ? " day" : " days"),
            [=](const ClockProcess& process)
            {
                BarrierOption option(Barrier::UpOut, 120.0, 0.0, clockPayoff(Option::Put, 100.0), clockExercise(days));
                option.setPricingEngine(ext::make_shared<PerturbativeBarrierOptionEngine>(process, order));
                return option.NPV();
            },
            0.20);
    }
    // An average exercised on the risk-free curve's reference date takes none of its rate, so its rho is 0, not NaN.
    const Date today = Settings::instance().evaluationDate();
    DiscreteAveragingAsianOption average(Average::Geometric, 1.0, 0, {today + 1, today + 2},
                                         clockPayoff(Option::Call, 100.0), clockExercise(2));
    average.setPricingEngine(
        ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianEngine>(laterRiskFreeProcess(0.20)));
    BOOST_CHECK_EQUAL(average.rho(), 0.0);
}

BOOST_AUTO_TEST_CASE(testVannaVolgaOnCurvesDatedBeforeToday)
{
    BOOST_TEST_MESSAGE("Testing the Vanna-Volga double-barrier engine on curves dated before today...");

    // The engine builds its volatility from the evaluation date, so on curves dated two days before it the volatility
    // starts after the risk-free curve.  The smile adjustment reads it from its reference date, and since #518 so do
    // the barrier option it adjusts and the rebate: the engine prices as on curves dated today that discount alike to
    // the exercise date, within 1.6e-10 relatively, where it was 5.8e-3 off.  It takes the barrier option's Greeks
    // by finite differences, hence the tolerance.
    const Date today(12, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Date exercise = today + 363;
    const auto curve = [](const Date& from, Rate rate)
    { return Handle<YieldTermStructure>(ext::make_shared<FlatForward>(from, rate, Actual365Fixed(), Continuous)); };
    const Handle<YieldTermStructure> domestic = curve(today - 2, 0.05), foreign = curve(today - 2, 0.02),
                                     domesticToday = curve(today, 0.05 * 365.0 / 363.0),
                                     foreignToday = curve(today, 0.02 * 365.0 / 363.0);
    for (Option::Type type : {Option::Call, Option::Put})
    {
        for (Real rebate : {0.0, 3.0})
        {
            BOOST_TEST_CONTEXT((type == Option::Call ? "call" : "put") << " with a rebate of " << rebate)
            {
                BOOST_TEST_CONTEXT("Ikeda and Kunitomo's engine")
                {
                    checkClockClose(
                        vannaVolgaPrice<AnalyticDoubleBarrierEngine>(domestic, foreign, type, rebate, exercise),
                        vannaVolgaPrice<AnalyticDoubleBarrierEngine>(domesticToday, foreignToday, type, rebate,
                                                                     exercise),
                        1.0e-9);
                }
                BOOST_TEST_CONTEXT("Suo and Wang's engine")
                {
                    checkClockClose(
                        vannaVolgaPrice<SuoWangDoubleBarrierEngine>(domestic, foreign, type, rebate, exercise),
                        vannaVolgaPrice<SuoWangDoubleBarrierEngine>(domesticToday, foreignToday, type, rebate,
                                                                    exercise),
                        1.0e-9);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testEnginesRefuseADateBeforeEveryStructureStarts)
{
    BOOST_TEST_MESSAGE("Testing engines on an option exercised before every structure starts...");

    // Every structure starts two days on, and the option is exercised tomorrow.  The engines that time the option from
    // the earliest of the structures' reference dates read none of a structure before its reference date, and would
    // price it on no rate, no dividend and no variance: they refuse it through the clock's helpers (#557, #615, #616),
    // as most did before, reading the risk-free curve by date there.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();
    const ClockProcess process = ext::make_shared<GeneralizedBlackScholesProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
        Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today + 2, 0.02, Actual365Fixed(), Continuous)),
        Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today + 2, 0.05, Actual365Fixed(), Continuous)),
        Handle<BlackVolTermStructure>(
            ext::make_shared<BlackConstantVol>(today + 2, NullCalendar(), 0.20, Actual365Fixed())));
    const std::pair<std::string, ClockPricer> pricers[] = {
        {"down-and-out call over 0.001",
         laterBarrierPricer<AnalyticBarrierEngine>(Barrier::DownOut, 0.001, 0.0, Option::Call, 100.0, 1)},
        {"double knock-out call between 1 and 10000",
         laterDoubleBarrierPricer<AnalyticDoubleBarrierEngine>(DoubleBarrier::KnockOut, 1.0, 10000.0, Option::Call,
                                                               100.0, 1)},
        {"double knock-out call between 1 and 10000, Suo and Wang's engine",
         laterDoubleBarrierPricer<SuoWangDoubleBarrierEngine>(DoubleBarrier::KnockOut, 1.0, 10000.0, Option::Call,
                                                              100.0, 1)},
        {"double no-touch at 80 and 130",
         [](const ClockProcess& p)
         {
             DoubleBarrierOption option(DoubleBarrier::KnockOut, 80.0, 130.0, 0.0,
                                        ext::make_shared<CashOrNothingPayoff>(Option::Call, 0.0, 1.0),
                                        clockExercise(1));
             option.setPricingEngine(ext::make_shared<AnalyticDoubleBarrierBinaryEngine>(p));
             return option.NPV();
         }},
        {"double one-touch at 101 and 130, touched at the spot",
         [](const ClockProcess& p)
         {
             DoubleBarrierOption option(DoubleBarrier::KnockIn, 101.0, 130.0, 0.0,
                                        ext::make_shared<CashOrNothingPayoff>(Option::Call, 0.0, 1.0),
                                        clockExercise(1));
             option.setPricingEngine(ext::make_shared<AnalyticDoubleBarrierBinaryEngine>(p));
             return option.NPV();
         }},
        {"continuous geometric average call at 100",
         [](const ClockProcess& p)
         {
             ContinuousAveragingAsianOption option(Average::Geometric, clockPayoff(Option::Call, 100.0),
                                                   clockExercise(1));
             option.setPricingEngine(ext::make_shared<AnalyticContinuousGeometricAveragePriceAsianEngine>(p));
             return option.NPV();
         }},
        {"discrete geometric average call at 100 fixing tomorrow",
         [=](const ClockProcess& p)
         {
             DiscreteAveragingAsianOption option(Average::Geometric, 1.0, 0, {today + 1},
                                                 clockPayoff(Option::Call, 100.0), clockExercise(1));
             option.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianEngine>(p));
             return option.NPV();
         }},
        {"European call at 100, AnalyticBlackVasicekEngine at a correlation of 0.5",
         laterVanillaPricer<AnalyticBlackVasicekEngine>(clockPayoff(Option::Call, 100.0), clockExercise(1),
                                                        ext::make_shared<Vasicek>(0.05, 0.3, 0.05, 0.01), 0.5)},
        {"American put at 100, QD+",
         [=](const ClockProcess& p)
         {
             VanillaOption option(clockPayoff(Option::Put, 100.0),
                                  ext::make_shared<AmericanExercise>(today, today + 1));
             option.setPricingEngine(ext::make_shared<QdPlusAmericanEngine>(p));
             return option.NPV();
         }},
        {"perturbative up-and-out put at 100 under 120",
         [](const ClockProcess& p)
         {
             BarrierOption option(Barrier::UpOut, 120.0, 0.0, clockPayoff(Option::Put, 100.0), clockExercise(1));
             option.setPricingEngine(ext::make_shared<PerturbativeBarrierOptionEngine>(p, 0));
             return option.NPV();
         }},
        {"two-asset correlation call at 100 and 100",
         [](const ClockProcess& p)
         {
             TwoAssetCorrelationOption option(Option::Call, 100.0, 100.0, clockExercise(1));
             option.setPricingEngine(ext::make_shared<AnalyticTwoAssetCorrelationEngine>(
                 p, p, Handle<Quote>(ext::make_shared<SimpleQuote>(0.5))));
             return option.NPV();
         }},
        {"two-asset down-and-out call at 100 over 90",
         [](const ClockProcess& p)
         {
             TwoAssetBarrierOption option(Barrier::DownOut, 90.0, clockPayoff(Option::Call, 100.0), clockExercise(1));
             option.setPricingEngine(ext::make_shared<AnalyticTwoAssetBarrierEngine>(
                 p, p, Handle<Quote>(ext::make_shared<SimpleQuote>(0.5))));
             return option.NPV();
         }},
        {"fair variance of a swap to tomorrow, from options struck 5 apart",
         [=](const ClockProcess& p)
         {
             std::vector<Real> calls, puts;
             for (Real k = 100.0; k <= 150.0; k += 5.0)
                 calls.push_back(k);
             for (Real k = 100.0; k >= 50.0; k -= 5.0)
                 puts.push_back(k);
             VarianceSwap swap(Position::Long, 0.04, 50000.0, today, today + 1);
             swap.setPricingEngine(ext::make_shared<ReplicatingVarianceSwapEngine>(p, 5.0, calls, puts));
             return swap.variance();
         }},
        {"European call at 100, FFTVanillaEngine",
         [](const ClockProcess& p)
         {
             VanillaOption option(clockPayoff(Option::Call, 100.0), clockExercise(1));
             option.setPricingEngine(ext::make_shared<FFTVanillaEngine>(p));
             return option.NPV();
         }},
        {"soft down-and-out call at 100 between 85 and 95",
         [](const ClockProcess& p)
         {
             SoftBarrierOption option(Barrier::DownOut, 85.0, 95.0, clockPayoff(Option::Call, 100.0),
                                      clockExercise(1));
             option.setPricingEngine(ext::make_shared<AnalyticSoftBarrierEngine>(p));
             return option.NPV();
         }},
        {"convertible zero-coupon bond maturing tomorrow, 201 steps", [=](const ClockProcess& p)
         {
             const Date maturity = today + 1;
             Schedule schedule(maturity - 1 * Years, maturity, Period(Annual), NullCalendar(), Unadjusted, Unadjusted,
                               DateGeneration::Backward, false);
             ConvertibleZeroCouponBond bond(ext::make_shared<AmericanExercise>(today, maturity), 1.0,
                                            CallabilitySchedule(), today, 0, Actual365Fixed(), schedule, 100.0);
             bond.setPricingEngine(ext::make_shared<BinomialConvertibleEngine<CoxRossRubinstein>>(
                 p, 201, Handle<Quote>(ext::make_shared<SimpleQuote>(0.0)), DividendSchedule()));
             return bond.NPV();
         }}};
    for (const auto& [name, price] : pricers)
    {
        BOOST_TEST_CONTEXT(name)
        {
            BOOST_CHECK_EXCEPTION(price(process), Error,
                                  ExpectedErrorMessage("before the structures' reference dates"));
        }
    }
    // The engines that read the risk-free curve through the clock's helpers since #615 refuse it there too, but
    // Bjerksund and Stensland's American engine, which reads it by date (#575).  The American Margrabe engine reads no
    // risk-free curve and times the option from the evaluation date (#557): it prices the option on no dividend and
    // no variance, as the structures give none before they start (#555).
    for (Option::Type type : {Option::Call, Option::Put})
    {
        auto tomorrow = laterByDatePricers(type, 1);
        for (const auto& more : {laterDividendPricers(type), laterLookbackPricers(type, 1)})
            tomorrow.insert(tomorrow.end(), more.begin(), more.end());
        // the holder-extensible option, which the analytic engines' list prices
        tomorrow.emplace_back(std::string("holder-extensible ") + (type == Option::Call ? "call" : "put") +
                                  " at 100, extensible to 105 for 1",
                              [=](const ClockProcess& p)
                              {
                                  HolderExtensibleOption o(type, 1.0, today + 545, 105.0, clockPayoff(type, 100.0),
                                                           clockExercise(1));
                                  o.setPricingEngine(ext::make_shared<AnalyticHolderExtensibleOptionEngine>(p));
                                  return o.NPV();
                              });
        // the dividend engines, with a dividend tomorrow, and the compound and complex chooser engines with their first
        // date tomorrow, the second a year out (#616)
        for (const auto& [name, price] : laterDividendEnginePricers(type, 1))
        {
            if (name.find("theta") == std::string::npos && name.find("today") == std::string::npos)
                tomorrow.emplace_back(name, price);
        }
        for (const auto& [name, price] : laterDatedPricers(type, 1, 365))
        {
            if ((name.find("on a call") != std::string::npos || name.find("chooser") != std::string::npos) &&
                name.find("theta") == std::string::npos)
                tomorrow.emplace_back(name, price);
        }
        for (const auto& [name, price] : tomorrow)
        {
            if (name.find("Bjerksund and Stensland's engine") != std::string::npos ||
                name.find("American Margrabe") != std::string::npos)
                continue;
            BOOST_TEST_CONTEXT(name)
            {
                BOOST_CHECK_EXCEPTION(price(process), Error,
                                      ExpectedErrorMessage("before the structures' reference dates"));
            }
        }
    }
    // Levy's engine refuses it with the averaging's start, and the binomial vanilla engine, which takes the tree's
    // maturity from the clock's start itself, refuses it at the tree's first step.
    struct OtherRefusal
    {
        std::string name, message;
        ClockPricer price;
    };
    const OtherRefusal others[] = {
        {"Levy's continuous arithmetic average call at 100 from today",
         "before the averaging's start or the structures'",
         [=](const ClockProcess& p)
         {
             ContinuousAveragingAsianOption option(Average::Arithmetic, today, clockPayoff(Option::Call, 100.0),
                                                   clockExercise(1));
             option.setPricingEngine(ext::make_shared<ContinuousArithmeticAsianLevyEngine>(
                 p, Handle<Quote>(ext::make_shared<SimpleQuote>(100.0))));
             return option.NPV();
         }},
        {"European call at 100, 101 steps of Cox, Ross and Rubinstein's tree", "negative time",
         [](const ClockProcess& p)
         {
             VanillaOption option(clockPayoff(Option::Call, 100.0), clockExercise(1));
             option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<CoxRossRubinstein>>(p, 101));
             return option.NPV();
         }}};
    for (const auto& [name, message, price] : others)
    {
        BOOST_TEST_CONTEXT(name)
        {
            BOOST_CHECK_EXCEPTION(price(process), Error, ExpectedErrorMessage(message));
        }
    }
    // Choi's engine still refuses a fixing before every structure starts as a fixing in the past.
    DiscreteAveragingAsianOption average(Average::Arithmetic, 0.0, 0, {today + 1, today + 3},
                                         clockPayoff(Option::Call, 100.0), clockExercise(3));
    average.setPricingEngine(ext::make_shared<ChoiAsianEngine>(process));
    BOOST_CHECK_EXCEPTION(average.NPV(), Error, ExpectedErrorMessage("first fixing date is in the past"));
}

BOOST_AUTO_TEST_CASE(testLevyEngineOnAnAveragingThatStartsOnItsExerciseDate)
{
    BOOST_TEST_MESSAGE("Testing Levy's engine on an averaging that starts on its exercise date...");

    // An averaging that starts on its exercise date averages the spot on that date, so the option is the European
    // option to it.  Levy's formula divides by the averaging's length, and the engine priced NaN there (#558): on an
    // option exercised today, on a market with every structure from today, and where the risk-free curve starts two
    // days after the dividend curve and the volatility, on each day to its reference date, where the option is the
    // European option on the market with every structure from today and no risk-free rate over the first two days.
    // Where the dividend curve and the volatility start after the risk-free curve, one of no length today reads none
    // of either, as AnalyticEuropeanEngine does.  One that started 30 days ago, at an average of 95, has none of its
    // length left on its exercise date, today, and pays on that average, as the formula has it.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    Settings::instance().includeReferenceDateEvents() = true; // for the options exercised today
    const auto levy =
        [](const ClockProcess& process, Option::Type type, Real strike, Integer start, Integer days, Real average)
    {
        ContinuousAveragingAsianOption option(Average::Arithmetic, Date(Settings::instance().evaluationDate()) + start,
                                              clockPayoff(type, strike), clockExercise(days));
        option.setPricingEngine(ext::make_shared<ContinuousArithmeticAsianLevyEngine>(
            process, Handle<Quote>(ext::make_shared<SimpleQuote>(average))));
        return option.NPV();
    };
    const auto european = [](const ClockProcess& process, Option::Type type, Real strike, Integer days)
    {
        VanillaOption option(clockPayoff(type, strike), clockExercise(days));
        option.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
        return option.NPV();
    };
    for (Option::Type type : {Option::Call, Option::Put})
    {
        for (Real strike : {90.0, 100.0, 110.0})
        {
            for (Volatility vol : {0.20, 0.0})
            {
                BOOST_TEST_CONTEXT((type == Option::Call ? "call" : "put")
                                   << " at " << strike << ", at a volatility of " << vol * 100 << " %")
                {
                    try
                    {
                        const ClockProcess fromToday = clockProcess(Actual365Fixed(), Actual365Fixed(), vol);
                        checkClockClose(levy(fromToday, type, strike, 0, 0, 100.0),
                                        european(fromToday, type, strike, 0));
                        checkClockClose(levy(laterStructuresProcess(vol), type, strike, 0, 0, 100.0),
                                        european(fromTodayProcess(vol), type, strike, 0));
                        checkClockClose(levy(fromToday, type, strike, -30, 0, 95.0),
                                        std::max(type == Option::Call ? 95.0 - strike : strike - 95.0, 0.0));
                        for (Integer days : {0, 1, 2})
                        {
                            BOOST_TEST_CONTEXT("where the risk-free curve starts later, in " << days << " days")
                            {
                                checkClockClose(levy(laterRiskFreeProcess(vol), type, strike, days, days, 100.0),
                                                european(noEarlyRiskFreeRateProcess(vol), type, strike, days));
                            }
                        }
                    }
                    catch (std::exception& e)
                    {
                        BOOST_ERROR(e.what());
                    }
                }
            }
        }
    }
}

namespace
{

    // The average's mean factor and Levy's variance over the averaging from `from` to `to`, given the spot at `from`,
    // as the market has them (#619): with F the forward to each instant over the one to `from` and V the variance to
    // it at the strike, the mean factor is the mean of F over the averaging's days, and the variance twice the integral
    // of F(u) expm1(V(u) - V(from)) F(v) over u < v, over the days squared.  Each structure is read at its own time of
    // each date, 0 on or before its reference date (#518), and linearly within a day, as the process's clock maps read
    // it.  Both integrals are taken a day at a time by Gauss-Legendre on five nodes, and the integral of
    // F expm1(V - V(from)) from the day's start to each node by Gauss-Legendre on five nodes of its own.  Without the
    // variance, the mean factor alone, a variance of 0, and no read of the volatility.
    std::pair<Real, Real> levyMomentsAsTheMarketHasThem(
        const ClockProcess& process, const Date& from, const Date& to, Real strike, bool withVariance = true)
    {
        if (to == from)
            return {1.0, 0.0};
        const YieldTermStructure& riskFree = **process->riskFreeRate();
        const YieldTermStructure& dividend = **process->dividendYield();
        const BlackVolTermStructure& volatility = **process->blackVolatility();
        const auto own = [](const TermStructure& structure, const Date& d)
        { return d <= structure.referenceDate() ? 0.0 : structure.timeFromReference(d); };
        const DiscountFactor riskFreeFrom = riskFree.discount(own(riskFree, from));
        const DiscountFactor dividendFrom = dividend.discount(own(dividend, from));
        const Real varianceFrom = withVariance ? volatility.blackVariance(own(volatility, from), strike) : 0.0;
        GaussLegendreIntegration gauss(5);
        Real days = 0.0, mean = 0.0, weighted = 0.0, triangle = 0.0;
        for (Date d = from; d < to; ++d)
        {
            const Date next = d + 1;
            const Time riskFree0 = own(riskFree, d), riskFree1 = own(riskFree, next);
            const Time dividend0 = own(dividend, d), dividend1 = own(dividend, next);
            const Time volatility0 = withVariance ? own(volatility, d) : 0.0;
            const Time volatility1 = withVariance ? own(volatility, next) : 0.0;
            // at the fraction s of the day
            const auto forward = [&](Real s)
            {
                return dividend.discount(dividend0 + s * (dividend1 - dividend0)) / dividendFrom *
                       (riskFreeFrom / riskFree.discount(riskFree0 + s * (riskFree1 - riskFree0)));
            };
            const auto weightedForward = [&](Real s)
            {
                if (!withVariance)
                    return 0.0;
                const Real variance = volatility.blackVariance(volatility0 + s * (volatility1 - volatility0), strike);
                return forward(s) * std::expm1(variance - varianceFrom);
            };
            Real dayMean = 0.0, dayWeighted = 0.0, dayTriangle = 0.0;
            for (Size k = 0; k < gauss.order(); ++k)
            {
                const Real s = 0.5 * (1.0 + gauss.x()[k]), weight = 0.5 * gauss.weights()[k];
                Real toNode = 0.0;
                for (Size j = 0; j < gauss.order(); ++j)
                    toNode += 0.5 * gauss.weights()[j] * weightedForward(0.5 * s * (1.0 + gauss.x()[j]));
                dayMean += weight * forward(s);
                dayWeighted += weight * weightedForward(s);
                dayTriangle += weight * forward(s) * s * toNode;
            }
            // the triangle within the day, and the day against those before it
            triangle += dayTriangle + weighted * dayMean;
            weighted += dayWeighted;
            mean += dayMean;
            days += 1.0;
        }
        return {mean / days, 2.0 * triangle / (days * days)};
    }

    // Levy's engine's price as the market has it (#619): Black's formula on the lognormal with the average's first two
    // moments, from each structure as it is across the averaging.  From the clock's start, the earliest reference date,
    // the fixings so far, at the given average, weigh against the average still to come by their days (#630).
    // An averaging that starts later is a forward start: given the spot at its start, whose mean is the forward to it
    // and whose log-variance is the variance to it, the average is the one over its own span, so its mean is that
    // forward times the mean factor and the variance to the start adds to its log-variance whole.  With the fixings so
    // far covering the strike, or a forward start's strike at or below 0, the payoff is sure.
    Real levyPriceAsTheMarketHasIt(const ClockProcess& process,
                                   Option::Type type,
                                   Real strike,
                                   const Date& start,
                                   const Date& expiry,
                                   Real average)
    {
        const auto discount = [](const Handle<YieldTermStructure>& curve, const Date& d)
        { return d <= curve->referenceDate() ? 1.0 : curve->discount(d); };
        const Date clockStart =
            std::min({process->riskFreeRate()->referenceDate(), process->dividendYield()->referenceDate(),
                      process->blackVolatility()->referenceDate()});
        const Real eta = type == Option::Call ? 1.0 : -1.0;
        const DiscountFactor riskFree = discount(process->riskFreeRate(), expiry);
        if (start > clockStart)
        {
            const Real forwardToStart =
                process->x0() * discount(process->dividendYield(), start) / discount(process->riskFreeRate(), start);
            if (strike <= 0.0)
            {
                const Real meanFactor = levyMomentsAsTheMarketHasThem(process, start, expiry, strike, false).first;
                return std::max(eta * (forwardToStart * meanFactor - strike), 0.0) * riskFree;
            }
            const auto [meanFactor, variance] = levyMomentsAsTheMarketHasThem(process, start, expiry, strike);
            const Real toStart = start <= process->blackVolatility()->referenceDate() ?
                                     0.0 :
                                     process->blackVolatility()->blackVariance(start, strike);
            return blackFormula(type, strike, forwardToStart * meanFactor,
                                std::sqrt(toStart + std::log1p(variance / (meanFactor * meanFactor))), riskFree);
        }
        const Real averagingDays = daysBetween(start, expiry), daysToCome = daysBetween(clockStart, expiry);
        const Real X = strike - (averagingDays - daysToCome) / averagingDays * average;
        const auto [meanFactor, variance] = levyMomentsAsTheMarketHasThem(process, clockStart, expiry, strike, X > 0.0);
        const Real mean = process->x0() * daysToCome / averagingDays * meanFactor;
        if (X <= 0.0)
            return std::max(eta * (mean - X), 0.0) * riskFree;
        return blackFormula(type, X, mean, std::sqrt(std::log1p(variance / (meanFactor * meanFactor))), riskFree);
    }

}

BOOST_AUTO_TEST_CASE(testLevyEngineOnForwardStartAveragings)
{
    BOOST_TEST_MESSAGE("Testing Levy's engine on averagings that start after the structures...");

    // An averaging that starts after the structures' earliest reference date is a forward start.  The engine prices
    // Black's formula on a lognormal with the average's first two moments: given the spot at the start, the average is
    // the one over the averaging, so its mean is the forward to the start times the averaging's mean factor, and the
    // variance to the start adds to its log-variance whole.  The moments here are levyPriceAsTheMarketHasIt()'s, from
    // each structure as it is across the averaging (#619), each read from its own reference date, with none of it
    // before (#518).  The engine had taken Levy's formula on each structure's totals to the expiry: where the risk-free
    // curve starts two days after the dividend curve and the volatility, an option three days out averaging from that
    // curve's reference date priced 13 % low (#614), and where every structure starts today it refused an averaging
    // that starts later.  An averaging from the earliest reference date takes the same moments.  With a strike at or
    // below 0 the payoff is sure.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();

    const auto expected =
        [&today](const ClockProcess& process, Option::Type type, Real strike, Integer start, Integer days)
    { return levyPriceAsTheMarketHasIt(process, type, strike, today + start, today + days, 100.0); };
    const auto levy = [](const ClockProcess& process, Option::Type type, Real strike, Integer start, Integer days)
    {
        ContinuousAveragingAsianOption option(Average::Arithmetic, Date(Settings::instance().evaluationDate()) + start,
                                              clockPayoff(type, strike), clockExercise(days));
        option.setPricingEngine(ext::make_shared<ContinuousArithmeticAsianLevyEngine>(
            process, Handle<Quote>(ext::make_shared<SimpleQuote>(100.0))));
        return option.NPV();
    };

    const std::pair<std::string, std::function<ClockProcess(Volatility)>> markets[] = {
        {"every structure from today",
         [](Volatility vol) { return clockProcess(Actual365Fixed(), Actual365Fixed(), vol); }},
        {"the risk-free curve two days after the others", laterRiskFreeProcess},
        {"the dividend curve and the volatility after the risk-free curve", laterStructuresProcess},
        {"the dividend curve three days after the others", [](Volatility vol)
         {
             const Date today = Settings::instance().evaluationDate();
             return ext::make_shared<GeneralizedBlackScholesProcess>(
                 Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                 Handle<YieldTermStructure>(
                     ext::make_shared<FlatForward>(today + 3, 0.02, Actual365Fixed(), Continuous)),
                 Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today, 0.05, Actual365Fixed(), Continuous)),
                 Handle<BlackVolTermStructure>(
                     ext::make_shared<BlackConstantVol>(today, NullCalendar(), vol, Actual365Fixed())));
         }}};
    for (const auto& [market, process] : markets)
    {
        for (Volatility vol : {0.20, 0.0})
        {
            for (Integer days : {3, 30, 365})
            {
                for (Integer start : {0, 1, 2, 5})
                {
                    if (start >= days)
                        continue;
                    for (Option::Type type : {Option::Call, Option::Put})
                    {
                        for (Real strike : {95.0, 100.0, 105.0, 0.0, -10.0})
                        {
                            BOOST_TEST_CONTEXT(market << ", at a volatility of " << vol * 100 << " %, "
                                                      << (type == Option::Call ? "call" : "put") << " at " << strike
                                                      << " averaged from day " << start << " to day " << days)
                            {
                                try
                                {
                                    checkClockClose(levy(process(vol), type, strike, start, days),
                                                    expected(process(vol), type, strike, start, days));
                                }
                                catch (std::exception& e)
                                {
                                    BOOST_ERROR(e.what());
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // An averaging of no length is the European option to its date, and with a strike at or below 0 it pays for sure,
    // as a forward start does.
    for (const auto& [market, process] : markets)
    {
        for (Integer days : {1, 2, 5})
        {
            for (Option::Type type : {Option::Call, Option::Put})
            {
                for (Real strike : {0.0, -10.0})
                {
                    BOOST_TEST_CONTEXT(market << ", " << (type == Option::Call ? "call" : "put") << " at " << strike
                                              << " averaged on day " << days)
                    {
                        try
                        {
                            checkClockClose(levy(process(0.20), type, strike, days, days),
                                            expected(process(0.20), type, strike, days, days));
                        }
                        catch (std::exception& e)
                        {
                            BOOST_ERROR(e.what());
                        }
                    }
                }
            }
        }
    }

    // With no rates every curve discounts every date alike, so a forward start has one price whatever the curves'
    // day counters, beside a volatility on Thirty360, which isn't proportional to them: the variances to the start and
    // to the expiry are the volatility's own.
    for (Option::Type type : {Option::Call, Option::Put})
    {
        checkOnEveryCurveClock(
            std::string(type == Option::Call ? "call" : "put") + " averaged from day 30",
            [=](const ClockProcess& process) { return levy(process, type, 100.0, 30, 365); }, 0.20);
    }

    // A variance that falls over the averaging is refused, and one that falls by rounding is none over it.
    const auto onVariances = [&today](Volatility toStart, Volatility toExpiry)
    {
        return ext::make_shared<GeneralizedBlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
            Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today, 0.02, Actual365Fixed(), Continuous)),
            Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today, 0.05, Actual365Fixed(), Continuous)),
            Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceCurve>(
                today, std::vector<Date>{today + 30, today + 365}, std::vector<Volatility>{toStart, toExpiry},
                Actual365Fixed(), false)));
    };
    const ClockProcess roundingFall = onVariances(0.20, 0.20 * std::sqrt(30.0 / 365.0) * (1.0 - 1.0e-14));
    BOOST_REQUIRE(roundingFall->blackVolatility()->blackVariance(today + 365, 100.0) <
                  roundingFall->blackVolatility()->blackVariance(today + 30, 100.0));
    for (Option::Type type : {Option::Call, Option::Put})
    {
        BOOST_TEST_CONTEXT((type == Option::Call ? "call" : "put") << " where the variance falls by rounding")
        {
            try
            {
                checkClockClose(levy(roundingFall, type, 100.0, 30, 365), expected(roundingFall, type, 100.0, 30, 365));
            }
            catch (std::exception& e)
            {
                BOOST_ERROR(e.what());
            }
        }
    }
    BOOST_CHECK_EXCEPTION(levy(onVariances(0.40, 0.10), Option::Call, 100.0, 30, 365), Error,
                          ExpectedErrorMessage("is below the one to the averaging's start"));
    // A sure payoff reads no variance, so it refuses none.
    BOOST_TEST_CONTEXT("call at -10 where the variance falls")
    {
        try
        {
            checkClockClose(levy(onVariances(0.40, 0.10), Option::Call, -10.0, 30, 365),
                            expected(onVariances(0.40, 0.10), Option::Call, -10.0, 30, 365));
        }
        catch (std::exception& e)
        {
            BOOST_ERROR(e.what());
        }
    }
}

BOOST_AUTO_TEST_CASE(testLevyEngineOnStructuresThatChangeOverTheAveraging)
{
    BOOST_TEST_MESSAGE("Testing Levy's engine on structures that change over the averaging...");

    // Levy's formula takes the carry and the variance flat over the averaging, and the engine took it on each
    // structure's totals to the expiry whatever the market (#619): a volatility of 40 % over the first 30 days and 20 %
    // after them priced a call on a year's average at the money 12.0 % low, a risk-free forward rising from 1 % to 9 %
    // over the year 7.50 % high, and #518's market, where the dividend curve starts a day into the averaging and the
    // volatility two days into it, a call on a three-day average 179 % high.  The engine now takes the average's two
    // moments from each structure as it is across the averaging, as levyPriceAsTheMarketHasIt() does, and keeps Levy's
    // where both agree within 1e-12.  Where each curve is a FlatForward compounded continuously and the volatility a
    // BlackConstantVol, each counting actual days over a fixed year and none starting after the averaging, Levy's
    // formula is exact, and the engine doesn't integrate.  Beside the issue's markets, each of the others fails one of
    // those alone: a risk-free curve compounded simply, and a risk-free curve, a dividend curve or a volatility on
    // 30/360, which counts days in lumps.  Each is priced on an averaging from today, on one that started 30 days ago
    // at an average of 95, and on one from tomorrow, a forward start.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();
    const DayCounter dc = Actual365Fixed();
    const DayCounter thirty = Thirty360(Thirty360::BondBasis);
    const auto curve = [today](Rate rate, const DayCounter& dayCounter, Compounding compounding)
    { return Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today, rate, dayCounter, compounding)); };
    const auto constantVol = [today](Volatility vol, const DayCounter& dayCounter)
    {
        return Handle<BlackVolTermStructure>(
            ext::make_shared<BlackConstantVol>(today, NullCalendar(), vol, dayCounter));
    };
    const auto market = [](const Handle<YieldTermStructure>& dividend, const Handle<YieldTermStructure>& riskFree,
                           const Handle<BlackVolTermStructure>& vol)
    {
        return ext::make_shared<GeneralizedBlackScholesProcess>(Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                                                                dividend, riskFree, vol);
    };
    const auto rising = [today, dc]()
    {
        return Handle<YieldTermStructure>(ext::make_shared<InterpolatedForwardCurve<Linear>>(
            std::vector<Date>{today, today + 365, today + 3 * 365}, std::vector<Rate>{0.01, 0.09, 0.09}, dc,
            NullCalendar(), Linear()));
    };
    const std::pair<std::string, std::function<ClockProcess(Volatility)>> markets[] = {
        {"the volatility twice as high over the first 30 days",
         [=](Volatility vol)
         {
             // the variance to day 30 at twice the volatility, and at the volatility from then on
             const Handle<BlackVolTermStructure> twiceAsHigh(ext::make_shared<BlackVarianceCurve>(
                 today, std::vector<Date>{today + 30, today + 365},
                 std::vector<Volatility>{2.0 * vol, vol * std::sqrt((4.0 * 30.0 + 335.0) / 365.0)}, dc));
             return market(curve(0.02, dc, Continuous), curve(0.05, dc, Continuous), twiceAsHigh);
         }},
        {"a risk-free forward rising from 1 % to 9 % over the year",
         [=](Volatility vol) { return market(curve(0.02, dc, Continuous), rising(), constantVol(vol, dc)); }},
        {"the dividend curve and the volatility after the risk-free curve", laterStructuresProcess},
        {"the risk-free curve two days after the others", laterRiskFreeProcess},
        {"a risk-free curve compounded simply", [=](Volatility vol)
         { return market(curve(0.02, dc, Continuous), curve(0.05, dc, Simple), constantVol(vol, dc)); }},
        {"a risk-free curve on 30/360", [=](Volatility vol)
         { return market(curve(0.02, dc, Continuous), curve(0.05, thirty, Continuous), constantVol(vol, dc)); }},
        {"a dividend curve on 30/360", [=](Volatility vol)
         { return market(curve(0.02, thirty, Continuous), curve(0.05, dc, Continuous), constantVol(vol, dc)); }},
        {"a volatility on 30/360", [=](Volatility vol)
         { return market(curve(0.02, dc, Continuous), curve(0.05, dc, Continuous), constantVol(vol, thirty)); }}};
    const auto levy =
        [today](const ClockProcess& process, Option::Type type, Real strike, Integer start, Integer days, Real average)
    {
        ContinuousAveragingAsianOption option(Average::Arithmetic, today + start, clockPayoff(type, strike),
                                              clockExercise(days));
        option.setPricingEngine(ext::make_shared<ContinuousArithmeticAsianLevyEngine>(
            process, Handle<Quote>(ext::make_shared<SimpleQuote>(average))));
        return option.NPV();
    };
    const auto check = [&](const std::string& name, const ClockProcess& process, Option::Type type, Real strike,
                           Integer start, Integer days, Real average)
    {
        BOOST_TEST_CONTEXT(name << ", " << (type == Option::Call ? "call" : "put") << " at " << strike
                                << " averaged from day " << start << " to day " << days)
        {
            try
            {
                checkClockClose(levy(process, type, strike, start, days, average),
                                levyPriceAsTheMarketHasIt(process, type, strike, today + start, today + days, average));
            }
            catch (std::exception& e)
            {
                BOOST_ERROR(e.what());
            }
        }
    };

    for (const auto& [name, process] : markets)
    {
        for (Volatility vol : {0.20, 0.0})
        {
            const ClockProcess p = process(vol);
            for (Integer days : {3, 30, 365})
            {
                for (Integer start : {-30, 0, 1})
                {
                    for (Option::Type type : {Option::Call, Option::Put})
                    {
                        for (Real strike : {90.0, 100.0, 110.0})
                            check(name + (vol > 0.0 ? ", at a volatility of 20 %" : ", at no volatility"), p, type,
                                  strike, start, days, 95.0);
                    }
                }
            }
        }
    }

    // Where the fixings so far cover the strike the payoff is sure, and the engine takes the mean factor alone from
    // the structures, with no variance.
    for (const auto& [name, process] : markets)
    {
        for (Integer days : {3, 365})
        {
            for (Option::Type type : {Option::Call, Option::Put})
                check(name, process(0.20), type, 5.0, -30, days, 95.0);
        }
    }

    // An averaging that ends today, where the clock starts, has none of it left: the option pays what the fixings so
    // far give, and the engine takes no moments over no days.  Events on the evaluation date are included here, or the
    // option, exercised on that date, would be expired and priced at 0 without the engine.
    {
        SavedSettings backup;
        Settings::instance().includeReferenceDateEvents() = true;
        for (const auto& [name, process] : markets)
        {
            for (Option::Type type : {Option::Call, Option::Put})
            {
                for (Real strike : {90.0, 100.0, 110.0})
                {
                    BOOST_TEST_CONTEXT(name << ", " << (type == Option::Call ? "call" : "put") << " at " << strike
                                            << " averaged from day -30 to today")
                    {
                        checkClockClose(levy(process(0.20), type, strike, -30, 0, 95.0),
                                        std::max((type == Option::Call ? 1.0 : -1.0) * (95.0 - strike), 0.0));
                    }
                }
            }
        }
    }

    // A forward start with a strike at or below 0 pays for sure and reads no volatility, so one that ends before the
    // expiry refuses none of it.
    const ClockProcess shortVolatility =
        market(curve(0.02, dc, Continuous), rising(),
               Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceCurve>(today, std::vector<Date>{today + 180},
                                                                                  std::vector<Volatility>{0.20}, dc)));
    for (Option::Type type : {Option::Call, Option::Put})
        check("a volatility that ends on day 180", shortVolatility, type, -10.0, 30, 365, 100.0);

    // The engine weighs each day of the averaging alike, whatever the structures' day counters: with no rates, an
    // averaging from today has one price whatever the curves' day counters, beside a volatility on 30/360, and so,
    // since the fixings so far weigh by their days too, does one from 30 days ago (#630).
    for (Option::Type type : {Option::Call, Option::Put})
    {
        checkOnEveryCurveClock(
            std::string(type == Option::Call ? "call" : "put") + " averaged from today",
            [=](const ClockProcess& process) { return levy(process, type, 100.0, 0, 365, 100.0); }, 0.20);
        checkOnEveryCurveClock(
            std::string(type == Option::Call ? "call" : "put") + " averaged from 30 days ago",
            [=](const ClockProcess& process) { return levy(process, type, 100.0, -30, 365, 95.0); }, 0.20);
    }
}

BOOST_AUTO_TEST_CASE(testLevyEngineOnDaysTheRiskFreeCurveCountsAsNoTime)
{
    BOOST_TEST_MESSAGE("Testing Levy's engine on days the risk-free curve's day counter counts as no time...");

    // The engine read its gates, as it weighed the fixings so far, on the risk-free curve's year fractions (#630).  On
    // 30/360 the 30th to the 31st of a month counts no time, and on Business/252 a weekend none: 30 and 31 January 2027
    // are a Saturday and a Sunday.  An averaging over that day alone was taken as one of no length and priced as the
    // European option, a call at the money 0.415 for 0.240; fixings so far over that day weighed nothing, and so did
    // that day still to come; and an averaging over it that ends today paid on the spot, not on its fixings.  The
    // engine now reads the dates and weighs each day alike, as levyPriceAsTheMarketHasIt() does.  Actual365Fixed and
    // Actual/Actual (ISDA) count the day, and price as before up to rounding.
    struct Averaging
    {
        std::string name;
        Date today, start, expiry;
    };
    const Averaging averagings[] = {
        {"a day's averaging from today", Date(30, January, 2027), Date(30, January, 2027), Date(31, January, 2027)},
        {"a day's averaging from tomorrow", Date(29, January, 2027), Date(30, January, 2027), Date(31, January, 2027)},
        {"a day's fixings so far", Date(31, January, 2027), Date(30, January, 2027), Date(1, March, 2027)},
        {"a day still to come", Date(30, January, 2027), Date(1, January, 2027), Date(31, January, 2027)},
        {"a day's averaging that ends today", Date(31, January, 2027), Date(30, January, 2027),
         Date(31, January, 2027)}};
    const DayCounter dc = Actual365Fixed();
    Settings::instance().includeReferenceDateEvents() = true; // for the averaging that ends today
    for (const Averaging& averaging : averagings)
    {
        Settings::instance().evaluationDate() = averaging.today;
        for (const DayCounter& riskFree : {DayCounter(Thirty360(Thirty360::BondBasis)), DayCounter(Business252()),
                                           DayCounter(Actual365Fixed()), DayCounter(ActualActual(ActualActual::ISDA))})
        {
            const ClockProcess process = ext::make_shared<GeneralizedBlackScholesProcess>(
                Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                Handle<YieldTermStructure>(ext::make_shared<FlatForward>(averaging.today, 0.02, dc, Continuous)),
                Handle<YieldTermStructure>(ext::make_shared<FlatForward>(averaging.today, 0.05, riskFree, Continuous)),
                Handle<BlackVolTermStructure>(
                    ext::make_shared<BlackConstantVol>(averaging.today, NullCalendar(), 0.20, dc)));
            for (Option::Type type : {Option::Call, Option::Put})
            {
                for (Real strike : {90.0, 100.0, 110.0})
                {
                    BOOST_TEST_CONTEXT(averaging.name << ", the risk-free curve on " << riskFree.name() << ", " << type
                                                      << " at " << strike)
                    {
                        ContinuousAveragingAsianOption option(Average::Arithmetic, averaging.start,
                                                              clockPayoff(type, strike),
                                                              ext::make_shared<EuropeanExercise>(averaging.expiry));
                        option.setPricingEngine(ext::make_shared<ContinuousArithmeticAsianLevyEngine>(
                            process, Handle<Quote>(ext::make_shared<SimpleQuote>(95.0))));
                        const Real expected = averaging.expiry == averaging.today ?
                                                  std::max((type == Option::Call ? 1.0 : -1.0) * (95.0 - strike), 0.0) :
                                                  levyPriceAsTheMarketHasIt(process, type, strike, averaging.start,
                                                                            averaging.expiry, 95.0);
                        checkClockClose(option.NPV(), expected);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBarriersOutOfReachWhereStructuresStartOnOtherDates)
{
    BOOST_TEST_MESSAGE("Testing barriers out of reach where the structures start on other dates...");

    // A barrier the spot can't reach leaves the European option, which AnalyticEuropeanEngine prices from each
    // structure's own reference date (#518).  Where the dividend curve and the volatility start after the risk-free
    // curve the double-barrier engines were up to 3.6e-3 off it, relatively, and AnalyticBarrierEngine 7.2e-7; where
    // they start before it, 4.0e-3 and 1.1e-6.
    Settings::instance().evaluationDate() = Date(10, November, 2026);

    for (const auto& [market, process] :
         {std::make_pair(std::string("structures after the risk-free curve"), laterStructuresProcess(0.20)),
          std::make_pair(std::string("structures before the risk-free curve"), laterRiskFreeProcess(0.20))})
    {
        for (Option::Type type : {Option::Call, Option::Put})
        {
            EuropeanOption european(clockPayoff(type, 100.0), clockExercise(365));
            european.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
            const std::pair<std::string, ClockPricer> pricers[] = {
                {"down-and-out over 0.001",
                 laterBarrierPricer<AnalyticBarrierEngine>(Barrier::DownOut, 0.001, 0.0, type, 100.0, 365)},
                {"double knock-out between 1 and 10000",
                 laterDoubleBarrierPricer<AnalyticDoubleBarrierEngine>(DoubleBarrier::KnockOut, 1.0, 10000.0, type)},
                {"double knock-out between 1 and 10000, Suo and Wang's engine",
                 laterDoubleBarrierPricer<SuoWangDoubleBarrierEngine>(DoubleBarrier::KnockOut, 1.0, 10000.0, type)}};
            for (const auto& [name, price] : pricers)
            {
                BOOST_TEST_CONTEXT(name << (type == Option::Call ? " call" : " put") << ", " << market)
                {
                    checkClockClose(price(process), european.NPV());
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSimpleChooserOnStructuresThatStartLater)
{
    BOOST_TEST_MESSAGE("Testing the simple chooser on a dividend curve and a volatility that start later...");

    // On the choosing date the holder takes the call or the put, so by put-call parity the option is the call and,
    // from the choosing date, the dividend curve's discount from it times a put on the strike carried back to it by
    // the curves' discounts.  The engine's formula holds that exactly where the volatility is flat from its own start,
    // as here, with no variance before it, as for the option chosen tomorrow.  It took the volatility's variance to
    // the choosing date over that span from its own reference date (#518): 5.1e-3 off at 90 days, relatively.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();

    const ClockProcess process = laterStructuresProcess(0.20);
    const Date expiry = today + 365;
    // by date, as AnalyticEuropeanEngine prices it; before the volatility's reference date, where that engine refuses
    // to read it, with no variance
    const auto european = [&](Option::Type type, Real strike, const Date& exercise)
    {
        if (exercise < process->blackVolatility()->referenceDate())
        {
            const DiscountFactor discount = process->riskFreeRate()->discount(exercise);
            return blackFormula(type, strike, process->x0() * process->dividendYield()->discount(exercise) / discount,
                                0.0, discount);
        }
        EuropeanOption option(clockPayoff(type, strike), ext::make_shared<EuropeanExercise>(exercise));
        option.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
        return option.NPV();
    };
    for (Integer days : {1, 90, 182, 300})
    {
        BOOST_TEST_CONTEXT("chosen in " << days << " days")
        {
            const Date choosing = today + days;
            SimpleChooserOption option(choosing, 100.0, clockExercise(365));
            option.setPricingEngine(ext::make_shared<AnalyticSimpleChooserEngine>(process));
            const DiscountFactor riskFree =
                process->riskFreeRate()->discount(expiry) / process->riskFreeRate()->discount(choosing);
            const DiscountFactor dividend =
                process->dividendYield()->discount(expiry) / process->dividendYield()->discount(choosing);
            checkClockClose(option.NPV(), european(Option::Call, 100.0, expiry) +
                                              dividend * european(Option::Put, 100.0 * riskFree / dividend, choosing));
        }
    }
}

BOOST_AUTO_TEST_CASE(testSimpleChooserOnStructuresThatStartBeforeTheRiskFreeCurveOrToday)
{
    BOOST_TEST_MESSAGE("Testing the simple chooser on structures that start before the risk-free curve or before "
                       "today...");

    // The engine timed the option from the evaluation date (#556).  Where the dividend curve and the volatility start
    // two days before the risk-free curve, it took the curve's rate over a span two days longer than the curve's own:
    // at no volatility 0.91 % apart from the market with every structure from today and no risk-free rate over the
    // first two days, which it now prices alike, chosen before the risk-free curve starts too.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();
    for (Integer days : {1, 2, 3, 182})
    {
        const ClockPricer chooser = [=](const ClockProcess& process)
        {
            SimpleChooserOption option(today + days, 100.0, clockExercise(365));
            option.setPricingEngine(ext::make_shared<AnalyticSimpleChooserEngine>(process));
            return option.NPV();
        };
        for (Volatility vol : {0.20, 0.0})
            checkWhereTheRiskFreeCurveStartsLater("simple chooser chosen in " + std::to_string(days) + " days", chooser,
                                                  vol);
    }

    // A dividend curve and a volatility that start two days after the risk-free curve have none of their rate or
    // variance before then, as on the market with every structure from today and none over the first two days.
    const auto market = [&](bool fromToday)
    {
        const Date far = today + 3 * 365;
        Handle<YieldTermStructure> dividends;
        Handle<BlackVolTermStructure> volatility;
        if (fromToday)
        {
            dividends = Handle<YieldTermStructure>(ext::make_shared<ForwardCurve>(
                std::vector<Date>{today, today + 2, far}, std::vector<Rate>{0.0, 0.0, 0.02}, Actual365Fixed()));
            const Real fromStart = Actual365Fixed().yearFraction(today + 2, far);
            const Real fromTodayToFar = Actual365Fixed().yearFraction(today, far);
            volatility = Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceCurve>(
                today, std::vector<Date>{today + 2, far},
                std::vector<Volatility>{0.0, 0.20 * std::sqrt(fromStart / fromTodayToFar)}, Actual365Fixed()));
        }
        else
        {
            dividends = Handle<YieldTermStructure>(
                ext::make_shared<FlatForward>(today + 2, 0.02, Actual365Fixed(), Continuous));
            volatility = Handle<BlackVolTermStructure>(
                ext::make_shared<BlackConstantVol>(today + 2, NullCalendar(), 0.20, Actual365Fixed()));
        }
        return ext::make_shared<GeneralizedBlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), dividends,
            Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today, 0.05, Actual365Fixed(), Continuous)),
            volatility);
    };
    for (Integer days : {1, 2, 3, 182})
    {
        BOOST_TEST_CONTEXT("simple chooser chosen in " << days
                                                       << " days, the dividend curve and the volatility from "
                                                          "two days on")
        {
            const auto price = [&](const ClockProcess& process)
            {
                SimpleChooserOption option(today + days, 100.0, clockExercise(365));
                option.setPricingEngine(ext::make_shared<AnalyticSimpleChooserEngine>(process));
                return option.NPV();
            };
            try
            {
                checkClockClose(price(market(false)), price(market(true)));
            }
            catch (std::exception& e)
            {
                BOOST_ERROR(e.what());
            }
        }
    }

    // A dividend curve and a volatility that start after the expiry hold none of their rate or variance over the
    // option's life, which is then the one on no dividend yield and no volatility.
    const auto fromAfterTheExpiry = [&](bool none)
    {
        const Date start = today + 400;
        return ext::make_shared<GeneralizedBlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
            Handle<YieldTermStructure>(
                ext::make_shared<FlatForward>(none ? today : start, none ? 0.0 : 0.02, Actual365Fixed(), Continuous)),
            Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today, 0.05, Actual365Fixed(), Continuous)),
            Handle<BlackVolTermStructure>(ext::make_shared<BlackConstantVol>(none ? today : start, NullCalendar(),
                                                                             none ? 0.0 : 0.20, Actual365Fixed())));
    };
    for (Integer days : {1, 182})
    {
        BOOST_TEST_CONTEXT("simple chooser chosen in " << days
                                                       << " days, the dividend curve and the volatility from "
                                                          "after the expiry")
        {
            const auto price = [&](const ClockProcess& process)
            {
                SimpleChooserOption option(today + days, 100.0, clockExercise(365));
                option.setPricingEngine(ext::make_shared<AnalyticSimpleChooserEngine>(process));
                return option.NPV();
            };
            try
            {
                checkClockClose(price(fromAfterTheExpiry(false)), price(fromAfterTheExpiry(true)));
            }
            catch (std::exception& e)
            {
                BOOST_ERROR(e.what());
            }
        }
    }

    // And where every structure starts two days before the evaluation date, it left out the two days that
    // AnalyticEuropeanEngine counts, and missed put-call parity against it by 6.2e-2 and 5.0e-2.
    Settings::instance().evaluationDate() = Date(12, November, 2026);
    const Date curveDate(10, November, 2026);
    const ClockProcess earlier = ext::make_shared<GeneralizedBlackScholesProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
        Handle<YieldTermStructure>(ext::make_shared<FlatForward>(curveDate, 0.02, Actual365Fixed(), Continuous)),
        Handle<YieldTermStructure>(ext::make_shared<FlatForward>(curveDate, 0.05, Actual365Fixed(), Continuous)),
        Handle<BlackVolTermStructure>(
            ext::make_shared<BlackConstantVol>(curveDate, NullCalendar(), 0.20, Actual365Fixed())));
    const Date expiry(10, November, 2027);
    const auto european = [&](Option::Type type, Real strike, const Date& exercise)
    {
        EuropeanOption option(clockPayoff(type, strike), ext::make_shared<EuropeanExercise>(exercise));
        option.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(earlier));
        return option.NPV();
    };
    for (const Date& choosing : {Date(10, February, 2027), Date(11, May, 2027)})
    {
        BOOST_TEST_CONTEXT("simple chooser chosen on " << choosing << ", every structure from two days before today")
        {
            SimpleChooserOption option(choosing, 100.0, ext::make_shared<EuropeanExercise>(expiry));
            option.setPricingEngine(ext::make_shared<AnalyticSimpleChooserEngine>(earlier));
            const DiscountFactor riskFree =
                earlier->riskFreeRate()->discount(expiry) / earlier->riskFreeRate()->discount(choosing);
            const DiscountFactor dividend =
                earlier->dividendYield()->discount(expiry) / earlier->dividendYield()->discount(choosing);
            checkClockClose(option.NPV(), european(Option::Call, 100.0, expiry) +
                                              dividend * european(Option::Put, 100.0 * riskFree / dividend, choosing));
        }
    }
}

BOOST_AUTO_TEST_CASE(testPerturbativeBarrierEngineOnStructuresThatStartLater)
{
    BOOST_TEST_MESSAGE("Testing the perturbative barrier engine on a dividend curve and a volatility that start "
                       "later...");

    // Order 0 prices alike on both markets.  Orders 1 and 2 divide by the variance from the earliest of the
    // structures' reference dates, here the risk-free curve's, to each step's middle, which a volatility that starts
    // two days later leaves at 0 over the first steps, so they refuse both markets rather than return NaN, as order 2
    // did on the market from today (#518).
    Settings::instance().evaluationDate() = Date(10, November, 2026);

    const auto perturbative = [](Natural order)
    {
        return [=](const ClockProcess& process)
        {
            BarrierOption option(Barrier::UpOut, 120.0, 0.0, clockPayoff(Option::Put, 100.0), clockExercise(365));
            option.setPricingEngine(ext::make_shared<PerturbativeBarrierOptionEngine>(process, order));
            return option.NPV();
        };
    };
    checkFromEachReferenceDate("perturbative up-and-out put at 100 under 120, order 0", perturbative(0), 0.20);
    for (Natural order : {1U, 2U})
    {
        BOOST_TEST_CONTEXT("order " << order)
        {
            BOOST_CHECK_THROW(perturbative(order)(laterStructuresProcess(0.20)), Error);
            BOOST_CHECK_THROW(perturbative(order)(fromTodayProcess(0.20)), Error);
        }
    }
}

BOOST_AUTO_TEST_CASE(testGreeksOnStructuresThatStartLater)
{
    BOOST_TEST_MESSAGE("Testing greeks on a dividend curve and a volatility that start later...");

    // The geometric average engines' vega, rho and dividend rho and the compound engine's vega against central
    // differences of their own prices, where the dividend curve and the volatility start later, after the expiry
    // too, or the risk-free curve does.  They took each sensitivity over the expiry's span from the structure's own
    // reference date (#518).  They are up to 1.3e-8 apart, relatively, the compound engine's vega with the dividend
    // curve from 400 days, at every step from 1e-4 to 1e-6, so they are checked to 1e-7.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();

    for (const auto& [riskFreeStart, dividendStart, volatilityStart] :
         {std::tuple{0, 1, 2}, std::tuple{0, 400, 0}, std::tuple{0, 0, 400}, std::tuple{2, 0, 0}})
    {
        const auto rate = ext::make_shared<SimpleQuote>(0.05);
        const auto yield = ext::make_shared<SimpleQuote>(0.02);
        const auto vol = ext::make_shared<SimpleQuote>(0.20);
        const ClockProcess process = ext::make_shared<GeneralizedBlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
            Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today + dividendStart, Handle<Quote>(yield),
                                                                     Actual365Fixed(), Continuous)),
            Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today + riskFreeStart, Handle<Quote>(rate),
                                                                     Actual365Fixed(), Continuous)),
            Handle<BlackVolTermStructure>(ext::make_shared<BlackConstantVol>(today + volatilityStart, NullCalendar(),
                                                                             Handle<Quote>(vol), Actual365Fixed())));
        const auto central = [](SimpleQuote& quote, const Instrument& option)
        {
            const Real h = 1.0e-5, x = quote.value();
            quote.setValue(x + h);
            const Real up = option.NPV();
            quote.setValue(x - h);
            const Real down = option.NPV();
            quote.setValue(x);
            return (up - down) / (2.0 * h);
        };
        std::vector<Date> fixings;
        for (Integer month = 1; month <= 12; ++month)
            fixings.push_back(today + Period(month, Months));
        for (Option::Type type : {Option::Call, Option::Put})
        {
            BOOST_TEST_CONTEXT("the risk-free curve from " << riskFreeStart << " days, the dividend curve from "
                                                           << dividendStart << " days, the volatility from "
                                                           << volatilityStart << " days, "
                                                           << (type == Option::Call ? "call" : "put"))
            {
                ContinuousAveragingAsianOption continuous(Average::Geometric, clockPayoff(type, 100.0),
                                                          clockExercise(365));
                continuous.setPricingEngine(
                    ext::make_shared<AnalyticContinuousGeometricAveragePriceAsianEngine>(process));
                DiscreteAveragingAsianOption discrete(Average::Geometric, 1.0, 0, fixings, clockPayoff(type, 100.0),
                                                      ext::make_shared<EuropeanExercise>(fixings.back()));
                discrete.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianEngine>(process));
                for (const auto& [name, option] :
                     {std::pair<std::string, const OneAssetOption*>{"continuous geometric average", &continuous},
                      std::pair<std::string, const OneAssetOption*>{"discrete geometric average", &discrete}})
                {
                    BOOST_TEST_CONTEXT(name)
                    {
                        checkClockClose(option->vega(), central(*vol, *option), 1.0e-7);
                        checkClockClose(option->rho(), central(*rate, *option), 1.0e-7);
                        checkClockClose(option->dividendRho(), central(*yield, *option), 1.0e-7);
                    }
                }
                CompoundOption compound(clockPayoff(type, 5.0), clockExercise(182), clockPayoff(Option::Call, 100.0),
                                        clockExercise(365));
                compound.setPricingEngine(ext::make_shared<AnalyticCompoundOptionEngine>(process));
                BOOST_TEST_CONTEXT("compound on a call")
                {
                    checkClockClose(compound.vega(), central(*vol, compound), 1.0e-7);
                }
                // AnalyticEuropeanEngine's and AnalyticDividendEuropeanEngine's, which take the dividend rho and the
                // vega over each structure's own span, none of it before it starts (#555)
                VanillaOption european(clockPayoff(type, 100.0), clockExercise(365));
                european.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
                VanillaOption dividend(clockPayoff(type, 100.0), clockExercise(365));
                dividend.setPricingEngine(
                    ext::make_shared<AnalyticDividendEuropeanEngine>(process, DividendVector({today + 182}, {2.0})));
                BOOST_TEST_CONTEXT("European, AnalyticEuropeanEngine")
                {
                    checkClockClose(european.vega(), central(*vol, european), 1.0e-7);
                    checkClockClose(european.rho(), central(*rate, european), 1.0e-7);
                    checkClockClose(european.dividendRho(), central(*yield, european), 1.0e-7);
                }
                BOOST_TEST_CONTEXT("European, AnalyticDividendEuropeanEngine with 2 in 182 days")
                {
                    checkClockClose(dividend.vega(), central(*vol, dividend), 1.0e-7);
                    checkClockClose(dividend.rho(), central(*rate, dividend), 1.0e-7);
                }
                // With the dividend curve from after the expiry, a call is never exercised early, and the American
                // engines give the European engine's Greeks.
                if (dividendStart > 365 && type == Option::Call)
                {
                    VanillaOption baw(clockPayoff(type, 100.0), ext::make_shared<AmericanExercise>(today, today + 365));
                    baw.setPricingEngine(ext::make_shared<BaroneAdesiWhaleyApproximationEngine>(process));
                    VanillaOption bs(clockPayoff(type, 100.0), ext::make_shared<AmericanExercise>(today, today + 365));
                    bs.setPricingEngine(ext::make_shared<BjerksundStenslandApproximationEngine>(process));
                    VanillaOption ju(clockPayoff(type, 100.0), ext::make_shared<AmericanExercise>(today, today + 365));
                    ju.setPricingEngine(ext::make_shared<JuQuadraticApproximationEngine>(process));
                    for (const auto& [name, american] :
                         {std::pair<std::string, const VanillaOption*>{"Barone-Adesi and Whaley's", &baw},
                          std::pair<std::string, const VanillaOption*>{"Bjerksund and Stensland's", &bs},
                          std::pair<std::string, const VanillaOption*>{"Ju's", &ju}})
                    {
                        BOOST_TEST_CONTEXT("American, " << name << " engine")
                        {
                            checkClockClose(american->vega(), central(*vol, *american), 1.0e-7);
                            checkClockClose(american->rho(), central(*rate, *american), 1.0e-7);
                            checkClockClose(american->dividendRho(), central(*yield, *american), 1.0e-7);
                        }
                    }
                }
            }
        }
    }
}

namespace
{

    // A second asset whose risk-free curve, dividend curve and volatility start the given numbers of days after
    // today, flat from their starts at 3 % (5 % if it starts today, as the first asset's), 1 % and 25 %, continuous,
    // on Actual365Fixed; or, from today, the one whose structures start today, with no rate, dividend or variance
    // before those days and the same after them.
    ClockProcess
    secondAssetProcess(Integer riskFreeStart, Integer dividendStart, Integer volatilityStart, bool fromToday)
    {
        const Date today = Settings::instance().evaluationDate();
        const Date far = today + 3 * 365;
        const DayCounter dc = Actual365Fixed();
        const auto curve = [&](Integer start, Rate rate)
        {
            if (fromToday && start > 0)
                return Handle<YieldTermStructure>(ext::make_shared<ForwardCurve>(
                    std::vector<Date>{today, today + start, far}, std::vector<Rate>{0.0, 0.0, rate}, dc));
            return Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today + start, rate, dc, Continuous));
        };
        const Volatility vol = 0.25;
        Handle<BlackVolTermStructure> volatility(
            ext::make_shared<BlackConstantVol>(today + volatilityStart, NullCalendar(), vol, dc));
        if (fromToday && volatilityStart > 0)
            volatility = Handle<BlackVolTermStructure>(ext::make_shared<BlackVarianceCurve>(
                today, std::vector<Date>{today + volatilityStart, far},
                std::vector<Volatility>{
                    0.0, vol * std::sqrt(dc.yearFraction(today + volatilityStart, far) / dc.yearFraction(today, far))},
                dc));
        return ext::make_shared<GeneralizedBlackScholesProcess>(
            Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), curve(dividendStart, 0.01),
            curve(riskFreeStart, riskFreeStart > 0 ? 0.03 : 0.05), volatility);
    }

}

BOOST_AUTO_TEST_CASE(testMoreEnginesReadEachStructureFromItsReferenceDate)
{
    BOOST_TEST_MESSAGE("Testing more engines on a dividend curve and a volatility that start later...");

    // These engines read the dividend curve and the volatility by date, and refused an option exercised before either
    // starts (#555): on these markets they threw on the options exercised today and tomorrow, which the market with
    // every structure from today prices.  Each is now read from its own reference date, with none of it before.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    Settings::instance().includeReferenceDateEvents() = true; // for the options exercised today

    for (Option::Type type : {Option::Call, Option::Put})
    {
        // in a year, and tomorrow and today, before the volatility starts
        for (Integer days : {365, 1, 0})
        {
            auto pricers = laterByDatePricers(type, days);
            const auto more = laterDividendPricers(type, days);
            pricers.insert(pricers.end(), more.begin(), more.end());
            for (const auto& [name, price] : pricers)
            {
                for (Volatility vol : {0.20, 0.0})
                    checkFromEachReferenceDate(name + ", in " + std::to_string(days) + " days", price, vol);
            }
        }
        // These with some variance to the exercise: tomorrow, where only the dividend curve starts later, two days on.
        for (const auto& [name, price] : laterDividendPricers(type))
        {
            BOOST_TEST_CONTEXT(name << ", in 1 day, the dividend curve from two days on")
            {
                try
                {
                    checkClockClose(price(secondAssetProcess(0, 2, 0, false)),
                                    price(secondAssetProcess(0, 2, 0, true)));
                }
                catch (std::exception& e)
                {
                    BOOST_ERROR(e.what());
                }
            }
        }
    }

    // Some reads are at dates that the markets above never put before a structure starts: the dividend engines' at
    // their dividends' dates, the writer-extensible option's at its extended expiry, the variance swap's at its
    // maturity, the American Margrabe option's dividends at its exercise tomorrow, the day the dividend curve starts
    // above, and Choi's engine's for each fixing with some variance, which it reads again for the spots of a basket
    // where more than one fixing has some.  Here the dividend curve, or the volatility, starts in 400 days, after all
    // of them.
    const auto readsLater = [](const std::string& name)
    {
        for (const char* engine : {"AnalyticDividendEuropeanEngine", "CashDividendEuropeanEngine", "writer-extensible",
                                   "American Margrabe", "Choi's engine", "variance of a swap"})
        {
            if (name.find(engine) != std::string::npos)
                return true;
        }
        return false;
    };
    for (Option::Type type : {Option::Call, Option::Put})
    {
        auto pricers = laterAnalyticPricers(type, 365);
        const auto tomorrow = laterByDatePricers(type, 1);
        pricers.insert(pricers.end(), tomorrow.begin(), tomorrow.end());
        // daily fixings to three days on, three of them with some variance
        for (const auto& [name, price] : laterByDatePricers(type, 3))
        {
            if (name.find("Choi's engine") != std::string::npos)
                pricers.emplace_back(name + ", fixings to three days on", price);
        }
        for (const auto& [name, price] : pricers)
        {
            if (!readsLater(name))
                continue;
            for (const auto& [dividendStart, volatilityStart] : {std::pair(400, 0), std::pair(0, 400)})
            {
                BOOST_TEST_CONTEXT(name << ", the " << (dividendStart > 0 ? "dividend curve" : "volatility")
                                        << " from 400 days on")
                {
                    try
                    {
                        checkClockClose(price(secondAssetProcess(0, dividendStart, volatilityStart, false)),
                                        price(secondAssetProcess(0, dividendStart, volatilityStart, true)));
                    }
                    catch (std::exception& e)
                    {
                        BOOST_ERROR(e.what());
                    }
                }
            }
        }
    }

    // AnalyticEuropeanEngine's time to expiry, among its additional results, is the volatility's own: none before it
    // starts.
    VanillaOption european(clockPayoff(Option::Call, strikeInTheMoney(Option::Call)), clockExercise(1));
    european.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(laterStructuresProcess(0.20)));
    BOOST_CHECK_EQUAL(european.result<Real>("timeToExpiry"), 0.0);
}

namespace
{

    // An option on assets that are each the process, and its payoff where they all end at the given forward.
    struct NoVarianceOption
    {
        std::string name;
        ClockPricer price;
        std::function<Real(Real)> payoff;
    };

    // Options on the engines that priced NaN, threw or returned 0 with no variance to the exercise until #571, but the
    // American Margrabe and the jump-diffusion ones, exercised in the given number of days.  The spreads are struck at
    // the strike less 100, so that a strike of 100 puts them at the money.
    std::vector<NoVarianceOption> noVarianceOptions(Option::Type type, Real strike, Integer days)
    {
        const Date today = Settings::instance().evaluationDate();
        const ext::shared_ptr<Exercise> exercise = clockExercise(days);
        const Matrix correlation = {{1.0, 0.5}, {0.5, 1.0}};
        const Real w = type == Option::Call ? 1.0 : -1.0;
        const auto vanilla = [=](Real forward) { return std::max(w * (forward - strike), 0.0); };
        const auto spread = [=](Real) { return std::max(w * (100.0 - strike), 0.0); };
        const auto spreadOption = [=]()
        {
            return ext::make_shared<BasketOption>(
                ext::make_shared<SpreadBasketPayoff>(clockPayoff(type, strike - 100.0)), exercise);
        };
        const auto maximum = [=]()
        {
            return ext::make_shared<BasketOption>(ext::make_shared<MaxBasketPayoff>(clockPayoff(type, strike)),
                                                  exercise);
        };
        const auto minimum = [=]()
        {
            return ext::make_shared<BasketOption>(ext::make_shared<MinBasketPayoff>(clockPayoff(type, strike)),
                                                  exercise);
        };
        // on three assets, whose weights add up to 0
        const auto threeAssets = [=](Real first, Real second, Real third) -> ClockPricer
        {
            return [=](const ClockProcess& process)
            {
                const Matrix rho = {{1.0, 0.5, 0.5}, {0.5, 1.0, 0.5}, {0.5, 0.5, 1.0}};
                BasketOption option(ext::make_shared<AverageBasketPayoff>(clockPayoff(type, strike - 100.0),
                                                                          Array({first, second, third})),
                                    exercise);
                option.setPricingEngine(
                    ext::make_shared<DengLiZhouBasketEngine>(std::vector<ClockProcess>(3, process), rho));
                return option.NPV();
            };
        };
        // 10 of one asset for 9, 10 or 11 of the other
        const Integer other = static_cast<Integer>(std::lround(strike / 10.0));
        const Integer first = type == Option::Call ? 10 : other, second = type == Option::Call ? other : 10;

        std::vector<NoVarianceOption> options = {
            {"IntegralEngine", laterVanillaPricer<IntegralEngine>(clockPayoff(type, strike), exercise), vanilla},
            {"IntegralEngine, paying 10 in the money",
             laterVanillaPricer<IntegralEngine>(ext::make_shared<CashOrNothingPayoff>(type, strike, 10.0), exercise),
             [=](Real forward) { return w * (forward - strike) > 0.0 ? 10.0 : 0.0; }},
            {"OperatorSplittingSpreadEngine", laterTwoAssetPricer<OperatorSplittingSpreadEngine>(spreadOption, 0.5),
             spread},
            {"OperatorSplittingSpreadEngine, first order",
             laterTwoAssetPricer<OperatorSplittingSpreadEngine>(spreadOption, 0.5,
                                                                OperatorSplittingSpreadEngine::First),
             spread},
            {"BjerksundStenslandSpreadEngine", laterTwoAssetPricer<BjerksundStenslandSpreadEngine>(spreadOption, 0.5),
             spread},
            {"DengLiZhouBasketEngine",
             laterBasketPricer<DengLiZhouBasketEngine>(type, 1.0, -1.0, strike - 100.0, days, correlation), spread},
            {"DengLiZhouBasketEngine, one asset less two", threeAssets(1.0, -0.4, -0.6), spread},
            {"DengLiZhouBasketEngine, two assets less one", threeAssets(0.3, 0.7, -1.0), spread},
            {"ChoiBasketEngine, average",
             laterBasketPricer<ChoiBasketEngine>(type, 0.5, 0.5, strike, days, correlation), vanilla},
            {"ChoiBasketEngine, spread",
             laterBasketPricer<ChoiBasketEngine>(type, 1.0, -1.0, strike - 100.0, days, correlation), spread},
            {"StulzEngine, maximum", laterTwoAssetPricer<StulzEngine>(maximum, 0.5), vanilla},
            {"StulzEngine, minimum", laterTwoAssetPricer<StulzEngine>(minimum, 0.5), vanilla},
            {"AnalyticEuropeanMargrabeEngine",
             laterTwoAssetPricer<AnalyticEuropeanMargrabeEngine>(
                 [=]() { return ext::make_shared<MargrabeOption>(first, second, exercise); }, 0.5),
             [=](Real forward) { return std::max(first - second, 0) * forward; }},
        };
        // Between barriers at 80 and 130, which no forward here reaches: 10 of cash, or a rebate of 3.
        if (type == Option::Call && strike == 100.0)
        {
            for (DoubleBarrier::Type barrier :
                 {DoubleBarrier::KnockOut, DoubleBarrier::KnockIn, DoubleBarrier::KIKO, DoubleBarrier::KOKI})
            {
                const bool american = barrier == DoubleBarrier::KIKO || barrier == DoubleBarrier::KOKI;
                options.push_back(
                    {"AnalyticDoubleBarrierBinaryEngine, barrier type " + std::to_string(static_cast<int>(barrier)),
                     [=](const ClockProcess& process)
                     {
                         DoubleBarrierOption option(
                             barrier, 80.0, 130.0, 3.0, ext::make_shared<CashOrNothingPayoff>(Option::Call, 0.0, 10.0),
                             american ? ext::make_shared<AmericanExercise>(today, today + days) : exercise);
                         option.setPricingEngine(ext::make_shared<AnalyticDoubleBarrierBinaryEngine>(process));
                         return option.NPV();
                     },
                     [=](Real) { return barrier == DoubleBarrier::KnockOut ? 10.0 : 3.0; }});
            }
        }
        // The variance gamma process has no volatility to leave out: only an option without time has no variance.
        if (days == 0)
            options.push_back(
                {"VarianceGammaEngine",
                 [=](const ClockProcess& process)
                 {
                     VanillaOption option(clockPayoff(type, strike), exercise);
                     option.setPricingEngine(ext::make_shared<VarianceGammaEngine>(
                         ext::make_shared<VarianceGammaProcess>(process->stateVariable(), process->dividendYield(),
                                                                process->riskFreeRate(), 0.20, 0.05, -0.10)));
                     return option.NPV();
                 },
                 vanilla});
        return options;
    }

    // The process with jumps of -5 % at the given intensity, whose logarithms have the given standard deviation.
    ext::shared_ptr<PricingEngine>
    jumpEngine(const ClockProcess& process, Real intensity, Real deviation, Real accuracy = 1.0e-4)
    {
        const auto quote = [](Real x) { return Handle<Quote>(ext::make_shared<SimpleQuote>(x)); };
        return ext::make_shared<JumpDiffusionEngine>(
            ext::make_shared<Merton76Process>(process->stateVariable(), process->dividendYield(),
                                              process->riskFreeRate(), process->blackVolatility(), quote(intensity),
                                              quote(-0.05), quote(deviation)),
            accuracy);
    }

    // The option's value and Greeks on the two engines.
    void checkSameResults(const ext::shared_ptr<StrikedTypePayoff>& payoff,
                          const ext::shared_ptr<Exercise>& exercise,
                          const ext::shared_ptr<PricingEngine>& calculated,
                          const ext::shared_ptr<PricingEngine>& expected,
                          Real tolerance = 1.0e-12)
    {
        VanillaOption option(payoff, exercise), reference(payoff, exercise);
        option.setPricingEngine(calculated);
        reference.setPricingEngine(expected);
        checkClockClose(option.NPV(), reference.NPV(), tolerance);
        checkClockClose(option.delta(), reference.delta(), tolerance);
        checkClockClose(option.gamma(), reference.gamma(), tolerance);
        checkClockClose(option.theta(), reference.theta(), tolerance);
        checkClockClose(option.vega(), reference.vega(), tolerance);
        checkClockClose(option.rho(), reference.rho(), tolerance);
        checkClockClose(option.dividendRho(), reference.dividendRho(), tolerance);
    }

}

BOOST_AUTO_TEST_CASE(testEnginesWithNoVarianceToTheExercise)
{
    BOOST_TEST_MESSAGE("Testing engines on options with no variance to the exercise...");

    // With no variance to the exercise each asset ends at its forward, and a European option is worth its discounted
    // payoff there: exercised today, where reference-date events are included; before the volatility starts, or on the
    // day it does; where the volatility has no variance yet; or in a year at no volatility.  Ten engines divided by the
    // variance, or by the time to the exercise, and priced NaN or threw, and Deng, Li and Zhou's took the NaN as 0.
    // Bjerksund and Stensland's spread engine priced NaN at the money (#571).
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    Settings::instance().includeReferenceDateEvents() = true;
    const Date today = Settings::instance().evaluationDate();
    const ClockProcess certain = clockProcess(Actual365Fixed(), Actual365Fixed(), 0.0);
    const ClockProcess uncertain = clockProcess(Actual365Fixed(), Actual365Fixed(), 0.30);

    struct Market
    {
        std::string name;
        ClockProcess process;
        Integer days;
    };
    const Market markets[] = {{"exercised today", uncertain, 0},
                              {"exercised tomorrow, before the volatility starts", laterStructuresProcess(0.20), 1},
                              {"exercised the day the volatility starts", laterStructuresProcess(0.20), 2},
                              {"exercised tomorrow, before any variance", fromTodayProcess(0.20), 1},
                              {"in a year, at no volatility", certain, 365}};
    for (const auto& market : markets)
    {
        const ClockProcess process = market.process;
        const Integer days = market.days;
        const DiscountFactor discount = detail::discountOnClock(process->riskFreeRate(), today + days);
        const DiscountFactor dividends = detail::discountOnClock(process->dividendYield(), today + days);
        for (Option::Type type : {Option::Call, Option::Put})
        {
            for (Real strike : {90.0, 100.0, 110.0})
            {
                for (const auto& option : noVarianceOptions(type, strike, days))
                {
                    BOOST_TEST_CONTEXT(option.name << ", " << type << " at " << strike << ", " << market.name)
                    {
                        try
                        {
                            checkClockClose(option.price(process),
                                            discount * option.payoff(100.0 * dividends / discount));
                        }
                        catch (std::exception& e)
                        {
                            BOOST_ERROR(e.what());
                        }
                    }
                }
                // Without time no jump comes, and without an intensity none ever does, and the results are those on
                // the process.  The engine reads the volatility by date, and refuses a date before it starts (#573).
                if (process->blackVolatility()->referenceDate() == today)
                {
                    BOOST_TEST_CONTEXT("JumpDiffusionEngine, " << type << " at " << strike << ", " << market.name)
                    {
                        checkSameResults(clockPayoff(type, strike), clockExercise(days),
                                         jumpEngine(process, days == 0 ? 1.0 : 0.0, 0.10),
                                         ext::make_shared<AnalyticEuropeanEngine>(process));
                    }
                }
            }
        }
        // the Margrabe engines, in the money, at it and out of it
        for (Integer second : {9, 10, 11})
        {
            BOOST_TEST_CONTEXT("exchanging " << second << " assets for 10, " << market.name)
            {
                // Waiting is worth nothing: the American option is worth exchanging the assets at once.
                MargrabeOption american(10, second, ext::make_shared<AmericanExercise>(today, today + days));
                american.setPricingEngine(ext::make_shared<AnalyticAmericanMargrabeEngine>(process, process, 0.5));
                checkClockClose(american.NPV(), 100.0 * std::max(10 - second, 0));

                // At the money the probabilities of an exchange are 1/2, as BlackCalculator takes them.  Without
                // variance the price grows at the assets' dividend yield, over the time to the exercise.
                MargrabeOption european(10, second, clockExercise(days));
                european.setPricingEngine(ext::make_shared<AnalyticEuropeanMargrabeEngine>(process, process, 0.5));
                const Real probability = second < 10 ? 1.0 : second == 10 ? 0.5 : 0.0;
                checkClockClose(european.delta1(), 10 * dividends * probability);
                checkClockClose(european.delta2(), -second * dividends * probability);
                checkClockClose(european.gamma1(), 0.0);
                checkClockClose(european.gamma2(), 0.0);
                checkClockClose(european.theta(),
                                days > 0 ? -std::log(dividends) * 365.0 / days * european.NPV() : 0.0);
            }
        }
    }

    // Jumps of one size on a process without volatility, on a call that stays in the money whatever number of them
    // comes: it is worth the process's own call, and grows as that one does.
    BOOST_TEST_CONTEXT("JumpDiffusionEngine, jumps of one size at no volatility")
    {
        checkSameResults(clockPayoff(Option::Call, 10.0), clockExercise(365), jumpEngine(certain, 1.0, 0.0, 1.0e-14),
                         ext::make_shared<AnalyticEuropeanEngine>(certain), 1.0e-10);
    }

    // A variance swap over no time has no variance per year, and is refused: it priced NaN.
    std::vector<Real> calls, puts;
    for (Real k = 100.0; k <= 150.0; k += 5.0)
        calls.push_back(k);
    for (Real k = 100.0; k >= 50.0; k -= 5.0)
        puts.push_back(k);
    VarianceSwap varianceSwap(Position::Long, 0.04, 50000.0, today, today);
    varianceSwap.setPricingEngine(ext::make_shared<ReplicatingVarianceSwapEngine>(uncertain, 5.0, calls, puts));
    BOOST_CHECK_EXCEPTION(varianceSwap.NPV(), Error, ExpectedErrorMessage("no time to maturity"));

    // One of two assets without variance, over a year: it ends at its forward, and each option is one or two of Black's
    // on the other.
    const Date exercise = today + 365;
    const DiscountFactor discount = certain->riskFreeRate()->discount(exercise);
    const Real forward = 100.0 * certain->dividendYield()->discount(exercise) / discount;
    const Real stdDev = std::sqrt(uncertain->blackVolatility()->blackVariance(exercise, 100.0));
    const auto black = [=](Option::Type type, Real strike)
    { return blackFormula(type, strike, forward, stdDev, discount); };
    const auto price = [=](const ext::shared_ptr<BasketPayoff>& payoff, const ext::shared_ptr<PricingEngine>& engine)
    {
        BasketOption option(payoff, ext::make_shared<EuropeanExercise>(exercise));
        option.setPricingEngine(engine);
        return option.NPV();
    };
    for (Option::Type type : {Option::Call, Option::Put})
    {
        const Option::Type opposite = type == Option::Call ? Option::Put : Option::Call;
        const Real w = type == Option::Call ? 1.0 : -1.0;
        for (Real strike : {-150.0, -10.0, 0.0, 10.0, 150.0})
        {
            BOOST_TEST_CONTEXT("a spread's " << type << " at " << strike)
            {
                // The second asset certain: an option struck at its forward plus the strike, the call always exercised
                // where that is below 0.
                const auto spread = ext::make_shared<SpreadBasketPayoff>(clockPayoff(type, strike));
                const Real certainly = discount * std::max(-w * strike, 0.0);
                checkClockClose(price(spread, ext::make_shared<OperatorSplittingSpreadEngine>(uncertain, certain, 0.5)),
                                forward + strike > 0.0 ? black(type, forward + strike) : certainly);
                // The first certain: the opposite option, struck at its forward less the strike, the put never
                // exercised where that is below 0.
                const Real expected = forward - strike > 0.0 ? black(opposite, forward - strike) : certainly;
                checkClockClose(
                    price(spread, ext::make_shared<DengLiZhouBasketEngine>(
                                      std::vector<ClockProcess>{certain, uncertain}, Matrix{{1.0, 0.5}, {0.5, 1.0}})),
                    expected);
                // the same with the second asset in two parts, which move together
                checkClockClose(
                    price(ext::make_shared<AverageBasketPayoff>(clockPayoff(type, strike), Array({1.0, -0.4, -0.6})),
                          ext::make_shared<DengLiZhouBasketEngine>(
                              std::vector<ClockProcess>{certain, uncertain, uncertain},
                              Matrix{{1.0, 0.5, 0.5}, {0.5, 1.0, 1.0}, {0.5, 1.0, 1.0}})),
                    expected);
            }
        }
        for (Real strike : {90.0, 100.0, 110.0})
        {
            BOOST_TEST_CONTEXT("Stulz's " << type << " at " << strike)
            {
                // The larger and the smaller of the moving asset and the forward: the first pays the forward and a
                // call struck at it, the second the forward less a put.
                const bool above = forward > strike;
                const Real intrinsic = discount * std::max(w * (forward - strike), 0.0);
                const Real beyond = black(type, strike) - black(type, forward);
                const Real onMaximum = type == Option::Call ?
                                           (above ? intrinsic + black(type, forward) : black(type, strike)) :
                                           (above ? 0.0 : beyond);
                const Real onMinimum = type == Option::Call ?
                                           (above ? beyond : 0.0) :
                                           (above ? black(type, strike) : intrinsic + black(type, forward));
                const auto maximum = ext::make_shared<MaxBasketPayoff>(clockPayoff(type, strike));
                const auto minimum = ext::make_shared<MinBasketPayoff>(clockPayoff(type, strike));
                for (const auto& [first, second] : {std::pair(certain, uncertain), std::pair(uncertain, certain)})
                {
                    checkClockClose(price(maximum, ext::make_shared<StulzEngine>(first, second, 0.5)), onMaximum);
                    checkClockClose(price(minimum, ext::make_shared<StulzEngine>(first, second, 0.5)), onMinimum);
                }
            }
        }
    }

    // An option exercised on a later day that the risk-free curve's day counter counts as no time, as Thirty360 does
    // the 31st from the 30th: with no rates it is worth what it is worth on a day counter that counts the day.
    Settings::instance().evaluationDate() = Date(30, October, 2026);
    const Date start = Settings::instance().evaluationDate();
    const DayCounter thirty360 = Thirty360(Thirty360::BondBasis);
    const Handle<BlackVolTermStructure> volatility(
        ext::make_shared<BlackConstantVol>(start, NullCalendar(), 0.20, Actual365Fixed()));
    const auto dayPricers = [=](const ClockProcess& process)
    {
        std::vector<Real> prices;
        MargrabeOption american(10, 10, ext::make_shared<AmericanExercise>(start, start + 1));
        american.setPricingEngine(ext::make_shared<AnalyticAmericanMargrabeEngine>(process, process, 0.5));
        prices.push_back(american.NPV());
        for (DoubleBarrier::Type barrier :
             {DoubleBarrier::KnockOut, DoubleBarrier::KnockIn, DoubleBarrier::KIKO, DoubleBarrier::KOKI})
        {
            const bool window = barrier == DoubleBarrier::KIKO || barrier == DoubleBarrier::KOKI;
            DoubleBarrierOption option(
                barrier, 99.0, 102.0, 3.0, ext::make_shared<CashOrNothingPayoff>(Option::Call, 0.0, 10.0),
                window ? ext::make_shared<AmericanExercise>(start, start + 1) : clockExercise(1));
            option.setPricingEngine(ext::make_shared<AnalyticDoubleBarrierBinaryEngine>(process));
            prices.push_back(option.NPV());
        }
        return prices;
    };
    const auto calculated = dayPricers(noRatesProcess(thirty360, volatility));
    const auto expected = dayPricers(noRatesProcess(Actual365Fixed(), volatility));
    for (Size i = 0; i < expected.size(); ++i)
    {
        BOOST_TEST_CONTEXT("the 31st, " << (i == 0 ? "American Margrabe" : "double barrier " + std::to_string(i)))
        {
            BOOST_CHECK_GT(expected[i], 0.0);
            checkClockClose(calculated[i], expected[i]);
        }
    }
    // The variance gamma engine takes its time from the risk-free curve, and the jump-diffusion engine its from the
    // volatility: there each is worth the payoff at the forward, which a dividend curve on another day counter moves.
    const ClockProcess noTime = clockProcess(thirty360, Actual365Fixed(), 0.20);
    VanillaOption varianceGamma(clockPayoff(Option::Call, 90.0), clockExercise(1));
    varianceGamma.setPricingEngine(ext::make_shared<VarianceGammaEngine>(ext::make_shared<VarianceGammaProcess>(
        noTime->stateVariable(), noTime->dividendYield(), noTime->riskFreeRate(), 0.20, 0.05, -0.10)));
    checkClockClose(varianceGamma.NPV(), 100.0 * noTime->dividendYield()->discount(start + 1) - 90.0);
    const ClockProcess noVolatilityTime = noRatesProcess(Actual365Fixed(), 0.20);
    checkSameResults(clockPayoff(Option::Call, 90.0), clockExercise(1), jumpEngine(noVolatilityTime, 1.0, 0.10),
                     ext::make_shared<AnalyticEuropeanEngine>(noVolatilityTime));
}

BOOST_AUTO_TEST_CASE(testBlackScholesProcessReadsStructuresThatStartLaterFromTheirReferenceDates)
{
    BOOST_TEST_MESSAGE("Testing that the Black-Scholes process reads a dividend curve and a volatility that start "
                       "later from their own reference dates...");

    // Over a span, the process read a dividend curve or a volatility on the risk-free curve's day counter at the
    // risk-free times, so one that starts later was read as if it had started with the risk-free curve, over the
    // span's dates moved by the days between the two reference dates (#559).  It now reads each one between its own
    // times of the span's dates, from its own reference date, with none of it before, as the analytic engines do
    // (#518): every read over a span is the one on the market from today with no dividend over the first day and no
    // variance over the first two.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();
    const Volatility vol = 0.20;
    const ClockProcess later = laterStructuresProcess(vol), fromToday = fromTodayProcess(vol);
    const Time day = 1.0 / 365.0;
    for (const auto& [t0, dt] :
         {std::pair{0.0, 0.5 * day}, std::pair{0.0, day}, std::pair{0.0, 2.0 * day}, std::pair{0.5 * day, 2.0 * day},
          std::pair{day, 3.0 * day}, std::pair{0.0, 0.5}, std::pair{0.25, 0.5}})
    {
        BOOST_TEST_CONTEXT("from " << t0 / day << " days for " << dt / day << " days")
        {
            checkClockClose(later->variance(t0, 100.0, dt), fromToday->variance(t0, 100.0, dt), 1.0e-14);
            checkClockClose(later->stdDeviation(t0, 100.0, dt), fromToday->stdDeviation(t0, 100.0, dt), 1.0e-14);
            checkClockClose(later->expectation(t0, 100.0, dt), fromToday->expectation(t0, 100.0, dt), 1.0e-14);
            checkClockClose(later->evolve(t0, 100.0, dt, 0.7), fromToday->evolve(t0, 100.0, dt, 0.7), 1.0e-14);
        }
    }
    // no variance before the volatility starts, and no dividend before the dividend curve does
    BOOST_CHECK_EQUAL(later->variance(0.0, 100.0, 2.0 * day), 0.0);
    checkClockClose(later->expectation(0.0, 100.0, day), 100.0 / later->riskFreeRate()->discount(today + 1), 1.0e-14);

    // At an instant the process still reads them from the risk-free curve's reference date, as before: held at 0
    // before the volatility's start, a discretization that samples each step's start would take no variance for a
    // whole step that starts before the volatility does (#569).
    BOOST_CHECK_EQUAL(later->diffusion(0.5 * day, 100.0), vol);
    checkClockClose(later->drift(0.5 * day, 100.0), 0.05 - 0.02 - 0.5 * vol * vol, 1.0e-9);
    // StochasticProcessArray, likewise, passes its time to the drift and the diffusion of a process whose risk-free
    // curve starts later, as before (#569).
    {
        const ClockProcess second = secondAssetProcess(2, 2, 2, false);
        Matrix uncorrelated(2, 2, 0.0);
        uncorrelated[0][0] = uncorrelated[1][1] = 1.0;
        const StochasticProcessArray array(std::vector<ext::shared_ptr<StochasticProcess1D>>{later, second},
                                           uncorrelated);
        const Array x(2, 100.0);
        BOOST_CHECK_EQUAL(array.drift(0.5 * day, x)[1], second->drift(0.5 * day, 100.0));
        BOOST_CHECK_EQUAL(array.diffusion(0.5 * day, x)[1][1], second->diffusion(0.5 * day, 100.0));
    }

    // A structure that starts before the risk-free curve is still read at the risk-free time from its own reference
    // date, which leaves out what it ran before the risk-free curve's (#568).
    {
        const ClockProcess earlier = laterRiskFreeProcess(vol);
        const Time t0 = 0.25, dt = 0.5;
        BOOST_CHECK_EQUAL(earlier->variance(t0, 100.0, dt), earlier->blackVolatility()->blackVariance(t0 + dt, 0.01) -
                                                                earlier->blackVolatility()->blackVariance(t0, 0.01));
        BOOST_CHECK_EQUAL(
            earlier->expectation(t0, 100.0, dt),
            100.0 *
                std::exp(dt *
                         (earlier->riskFreeRate()->forwardRate(t0, t0 + dt, Continuous, NoFrequency, true).rate() -
                          earlier->dividendYield()->forwardRate(t0, t0 + dt, Continuous, NoFrequency, true).rate())));
    }

    // The maps follow the reference dates: beside a risk-free curve that moves with the evaluation date, a volatility
    // from a fixed date five days on starts later until the evaluation date passes it, and from then the process reads
    // it from the risk-free curve's reference date.
    const ClockProcess moving = ext::make_shared<GeneralizedBlackScholesProcess>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
        Handle<YieldTermStructure>(
            ext::make_shared<FlatForward>(0, NullCalendar(), 0.02, Actual365Fixed(), Continuous)),
        Handle<YieldTermStructure>(
            ext::make_shared<FlatForward>(0, NullCalendar(), 0.05, Actual365Fixed(), Continuous)),
        Handle<BlackVolTermStructure>(
            ext::make_shared<BlackConstantVol>(today + 5, NullCalendar(), vol, Actual365Fixed())));
    for (Integer days : {0, 7, 2, 0})
    {
        Settings::instance().evaluationDate() = today + days;
        BOOST_TEST_CONTEXT("the evaluation date " << days << " days on")
        {
            // the ten days from the evaluation date that the volatility runs
            checkClockClose(moving->variance(0.0, 100.0, 10.0 * day), vol * vol * std::min(10, 5 + days) * day,
                            1.0e-14);
        }
    }
}

BOOST_AUTO_TEST_CASE(testNumericalEnginesOnStructuresThatStartLater)
{
    BOOST_TEST_MESSAGE("Testing finite-difference and Monte Carlo engines on a dividend curve and a volatility that "
                       "start later...");

    // The finite-difference and Monte Carlo engines read the dividend curve and the volatility through the process's
    // maps over each step, from each one's own reference date where it starts later (#559): they price alike on a
    // dividend curve from tomorrow and a volatility from the day after, and on the market from today with no dividend
    // over the first day and no variance over the first two.  So do the two-asset engines where the second asset's
    // structures start later, its risk-free curve too.  Before, prices were up to 2.8e-2 apart (0.87 % on the barrier
    // put), and an option exercised tomorrow took a day's variance before the volatility starts: 0.41 against 0.014.
    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const Date today = Settings::instance().evaluationDate();

    for (Option::Type type : {Option::Call, Option::Put})
    {
        const std::string option = type == Option::Call ? "call" : "put";
        // in a year, and tomorrow, before the volatility starts
        for (Integer days : {365, 1})
        {
            std::vector<std::pair<std::string, ClockPricer>> pricers = {
                {"finite-difference European " + option,
                 [=](const ClockProcess& process)
                 {
                     VanillaOption o(clockPayoff(type, 100.0), clockExercise(days));
                     o.setPricingEngine(ext::make_shared<FdBlackScholesVanillaEngine>(process, 100, 100));
                     return o.NPV();
                 }},
                {"finite-difference American " + option,
                 [=](const ClockProcess& process)
                 {
                     VanillaOption o(clockPayoff(type, 100.0), ext::make_shared<AmericanExercise>(today, today + days));
                     o.setPricingEngine(ext::make_shared<FdBlackScholesVanillaEngine>(process, 100, 100));
                     return o.NPV();
                 }},
                {"Monte Carlo European " + option, [=](const ClockProcess& process)
                 {
                     VanillaOption o(clockPayoff(type, 100.0), clockExercise(days));
                     o.setPricingEngine(
                         MakeMCEuropeanEngine<PseudoRandom>(process).withSteps(4).withSamples(10000).withSeed(42));
                     return o.NPV();
                 }}};
            if (days == 365)
                pricers.emplace_back(
                    "finite-difference down-and-out " + option + " over 90",
                    [=](const ClockProcess& process)
                    {
                        BarrierOption o(Barrier::DownOut, 90.0, 0.0, clockPayoff(type, 100.0), clockExercise(days));
                        o.setPricingEngine(ext::make_shared<FdBlackScholesBarrierEngine>(process, 100, 100));
                        return o.NPV();
                    });
            for (const auto& [name, price] : pricers)
                checkFromEachReferenceDate(name + " in " + std::to_string(days) + " days", price, 0.20);
        }
        // On the local volatility, the finite-difference engine prices as on the Black volatility where the
        // volatility starts later.  On the market from today it takes each step's local volatility at the step's
        // middle, so there the step in which the variance starts isn't priced alike.
        BOOST_TEST_CONTEXT("finite-difference European " << option << " on the local volatility")
        {
            const ClockProcess process = laterStructuresProcess(0.20);
            VanillaOption o(clockPayoff(type, 100.0), clockExercise(365));
            o.setPricingEngine(
                ext::make_shared<FdBlackScholesVanillaEngine>(process, 100, 100, 0, FdmSchemeDesc::Douglas(), true));
            const Real local = o.NPV();
            o.setPricingEngine(
                ext::make_shared<FdBlackScholesVanillaEngine>(process, 100, 100, 0, FdmSchemeDesc::Douglas(), false));
            checkClockClose(local, o.NPV(), 1.0e-12);
        }
    }

    // two assets: the second one's structures from two days on, or beside the first asset's risk-free curve, its
    // dividend curve from three days on and its volatility from four
    const auto basket = ext::make_shared<AverageBasketPayoff>(clockPayoff(Option::Call, 100.0), Array(2, 0.5));
    Matrix rho(2, 2, 0.5);
    rho[0][0] = rho[1][1] = 1.0;
    for (const auto& [riskFreeStart, dividendStart, volatilityStart] : {std::tuple{2, 2, 2}, std::tuple{0, 3, 4}})
    {
        BOOST_TEST_CONTEXT("the second asset's risk-free curve from "
                           << riskFreeStart << " days, its dividend curve from " << dividendStart
                           << " days, its volatility from " << volatilityStart << " days")
        {
            const auto price = [&](bool fromToday, Size engine)
            {
                const ClockProcess first = fromToday ? fromTodayProcess(0.20) : laterStructuresProcess(0.20);
                const ClockProcess second =
                    secondAssetProcess(riskFreeStart, dividendStart, volatilityStart, fromToday);
                BasketOption o(basket, clockExercise(365));
                if (engine == 0)
                    o.setPricingEngine(
                        ext::make_shared<Fd2dBlackScholesVanillaEngine>(first, second, 0.5, 100, 100, 50));
                else if (engine == 1)
                    o.setPricingEngine(ext::make_shared<FdndimBlackScholesVanillaEngine>(
                        std::vector<ClockProcess>{first, second}, rho, 50, 50));
                else
                    o.setPricingEngine(MakeMCEuropeanBasketEngine<PseudoRandom>(
                                           ext::make_shared<StochasticProcessArray>(
                                               std::vector<ext::shared_ptr<StochasticProcess1D>>{first, second}, rho))
                                           .withSteps(4)
                                           .withSamples(10000)
                                           .withSeed(42));
                return o.NPV();
            };
            for (Size engine : {0U, 1U, 2U})
            {
                // the n-dimensional engine takes one risk-free curve for every asset, and refuses discounts that differ
                if (engine == 1 && riskFreeStart != 0)
                    continue;
                BOOST_TEST_CONTEXT((engine == 0 ? "two-dimensional finite differences" :
                                    engine == 1 ? "n-dimensional finite differences" :
                                                  "Monte Carlo"))
                {
                    checkClockClose(price(false, engine), price(true, engine), 1.0e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testZeroDividendYieldStartsWithTheRiskFreeCurve)
{
    BOOST_TEST_MESSAGE("Testing that BlackScholesProcess's dividend yield of 0 starts with the risk-free curve...");

    // BlackScholesProcess builds its own dividend curve, flat at 0, and took it from the evaluation date.  Beside a
    // risk-free curve and a volatility from a settlement date it was the earliest of the three, so the engines that
    // time the option from the earliest one (#557) counted the days before the other two start, over which nothing
    // runs, and those that take their theta there (#623) found no rate and no variance, and so no theta (#763).  It
    // starts where the risk-free curve does now, so each result is the one on a BlackScholesMertonProcess with the
    // same curve given.
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    const DayCounter dc = Actual365Fixed();
    const auto flatCurve = [&](const Date& start, Rate rate)
    { return Handle<YieldTermStructure>(ext::make_shared<FlatForward>(start, rate, dc)); };
    const auto flatVol = [&](const Date& start)
    { return Handle<BlackVolTermStructure>(ext::make_shared<BlackConstantVol>(start, NullCalendar(), 0.20, dc)); };

    std::vector<std::pair<std::string, ClockPricer>> pricers = binomialClockPricers();
    for (const auto& theta : binomialThetaPricers())
        pricers.push_back(theta);
    const std::pair<std::string, Real (OneAssetOption::*)() const> results[] = {
        {"value", &OneAssetOption::NPV},
        {"delta", &OneAssetOption::delta},
        {"gamma", &OneAssetOption::gamma},
        {"theta", &OneAssetOption::theta},
        {"vega", &OneAssetOption::vega},
        {"rho", &OneAssetOption::rho},
        {"dividend rho", &OneAssetOption::dividendRho}};
    for (Option::Type type : {Option::Call, Option::Put})
    {
        const std::string option = type == Option::Call ? "call" : "put";
        for (const auto& [what, member] : results)
        {
            const auto result = member;
            pricers.emplace_back(
                "discrete geometric average " + option + " over fixings every 73 days, " + what,
                [=](const ClockProcess& process)
                {
                    DiscreteAveragingAsianOption o(Average::Geometric, 1.0, 0,
                                                   {today + 73, today + 146, today + 219, today + 292, today + 365},
                                                   clockPayoff(type, 100.0), clockExercise(365));
                    o.setPricingEngine(ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianEngine>(process));
                    return (o.*result)();
                });
            pricers.emplace_back("European " + option + ", AnalyticEuropeanEngine, " + what,
                                 [=](const ClockProcess& process)
                                 {
                                     VanillaOption o(clockPayoff(type, 100.0), clockExercise(365));
                                     o.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
                                     return (o.*result)();
                                 });
            pricers.emplace_back(
                "American " + option + ", Bjerksund and Stensland's engine, " + what,
                [=](const ClockProcess& process)
                {
                    VanillaOption o(clockPayoff(type, 100.0), ext::make_shared<AmericanExercise>(today, today + 365));
                    o.setPricingEngine(ext::make_shared<BjerksundStenslandApproximationEngine>(process));
                    return (o.*result)();
                });
        }
        pricers.emplace_back("finite-difference American " + option,
                             laterVanillaPricer<FdBlackScholesVanillaEngine>(
                                 clockPayoff(type, 100.0), ext::make_shared<AmericanExercise>(today, today + 365),
                                 Size(100), Size(100)));
    }
    pricers.emplace_back("replicated fair variance over 91 days",
                         [=](const ClockProcess& process)
                         {
                             std::vector<Real> calls, puts;
                             for (Real k = 100.0; k <= 150.0; k += 5.0)
                                 calls.push_back(k);
                             for (Real k = 100.0; k >= 50.0; k -= 5.0)
                                 puts.push_back(k);
                             VarianceSwap o(Position::Long, 0.04, 50000.0, today + 2, today + 93);
                             o.setPricingEngine(
                                 ext::make_shared<ReplicatingVarianceSwapEngine>(process, 5.0, calls, puts));
                             return o.variance();
                         });
    // the risk-free curve from two days on, the volatility from then too or from today; within 1e-10, as a tree reads
    // the drift from rates over 1e-4 of a year
    for (Integer volatilityDays : {2, 0})
    {
        const Handle<YieldTermStructure> riskFree = flatCurve(today + 2, 0.05);
        const Handle<BlackVolTermStructure> vol = flatVol(today + volatilityDays);
        const ClockProcess own = ext::make_shared<BlackScholesProcess>(spot, riskFree, vol);
        const ClockProcess given =
            ext::make_shared<BlackScholesMertonProcess>(spot, flatCurve(today + 2, 0.0), riskFree, vol);
        for (const auto& [name, price] : pricers)
        {
            BOOST_TEST_CONTEXT(name << ", the volatility from " << volatilityDays << " days on")
            {
                try
                {
                    checkClockClose(price(own), price(given), 1.0e-10);
                }
                catch (std::exception& e)
                {
                    BOOST_ERROR(e.what());
                }
            }
        }
    }

    // An option exercised before the curves start is refused on both.
    for (bool ownCurve : {true, false})
    {
        const Handle<YieldTermStructure> riskFree = flatCurve(today + 2, 0.05);
        const Handle<BlackVolTermStructure> vol = flatVol(today + 2);
        ClockProcess process = ext::make_shared<BlackScholesProcess>(spot, riskFree, vol);
        if (!ownCurve)
            process = ext::make_shared<BlackScholesMertonProcess>(spot, flatCurve(today + 2, 0.0), riskFree, vol);
        VanillaOption o(clockPayoff(Option::Call, 90.0), clockExercise(1));
        o.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(process));
        BOOST_CHECK_EXCEPTION(o.NPV(), Error, ExpectedErrorMessage("before the structures' reference dates"));
    }

    // The curve follows the risk-free one, and tells its own observers where it starts, not how the rates move.
    RelinkableHandle<YieldTermStructure> riskFree;
    const ClockProcess process = ext::make_shared<BlackScholesProcess>(spot, riskFree, flatVol(today));
    const Handle<YieldTermStructure> dividends = process->dividendYield();
    Flag flag;
    flag.registerWith(dividends);
    const auto checkStart = [&](const Date& start, const std::string& after)
    {
        BOOST_TEST_CONTEXT("after " << after)
        {
            BOOST_CHECK(flag.isUp());
            BOOST_CHECK_EQUAL(dividends->referenceDate(), start);
            BOOST_CHECK_EQUAL(dividends->discount(start + 365), 1.0);
            flag.lower();
        }
    };
    BOOST_CHECK_EQUAL(dividends->referenceDate(), today);
    Settings::instance().evaluationDate() = today + 1;
    checkStart(today + 1, "a move of the evaluation date, with no risk-free curve");
    const auto rate = ext::make_shared<SimpleQuote>(0.05);
    riskFree.linkTo(ext::make_shared<FlatForward>(today + 3, Handle<Quote>(rate), dc));
    checkStart(today + 3, "a link to a curve with a date of its own");
    rate->setValue(0.06);
    BOOST_CHECK(!flag.isUp());
    riskFree.linkTo(ext::make_shared<FlatForward>(3, NullCalendar(), Handle<Quote>(rate), dc));
    checkStart(today + 4, "a link to a curve that moves with the evaluation date");
    Settings::instance().evaluationDate() = today + 10;
    checkStart(today + 13, "a move of the evaluation date, with that curve");
    // a bootstrapped curve tells its observers that it moves before it has, and either of the two may hear of the
    // evaluation date first
    std::vector<RelinkableHandle<YieldTermStructure>> curves(10);
    std::vector<ClockProcess> processes;
    std::vector<Flag> flags(curves.size());
    for (Size i = 0; i < curves.size(); ++i)
    {
        const auto link = [&]
        {
            curves[i].linkTo(ext::make_shared<PiecewiseYieldCurve<Discount, LogLinear>>(
                2, NullCalendar(),
                std::vector<ext::shared_ptr<RateHelper>>{ext::make_shared<DepositRateHelper>(
                    Handle<Quote>(rate), 1 * Years, 2, NullCalendar(), Unadjusted, false, dc)},
                dc));
        };
        if (i % 2 == 0)
            link();
        processes.push_back(ext::make_shared<BlackScholesProcess>(spot, curves[i], flatVol(today)));
        flags[i].registerWith(processes[i]->dividendYield());
        if (i % 2 == 1)
            link();
        BOOST_CHECK_EQUAL(processes[i]->dividendYield()->referenceDate(), today + 12);
        flags[i].lower();
    }
    Settings::instance().evaluationDate() = today + 20;
    for (Size i = 0; i < curves.size(); ++i)
    {
        BOOST_CHECK(flags[i].isUp());
        BOOST_CHECK_EQUAL(processes[i]->dividendYield()->referenceDate(), today + 22);
    }
    // a spreaded curve has no date before the one it is built on is there
    RelinkableHandle<YieldTermStructure> underlying;
    BOOST_CHECK_NO_THROW(riskFree.linkTo(ext::make_shared<ZeroSpreadedTermStructure>(underlying, Handle<Quote>(rate))));
    flag.lower();
    underlying.linkTo(*flatCurve(today + 25, 0.05));
    checkStart(today + 25, "a link of the curve under a spreaded one");
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
