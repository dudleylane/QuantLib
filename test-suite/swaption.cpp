/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003 RiskMap srl
 Copyright (C) 2006, 2007 Ferdinando Ametrano
 Copyright (C) 2006 Marco Bianchetti
 Copyright (C) 2006 Cristina Duminuco
 Copyright (C) 2007, 2008 StatPro Italia srl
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

#include "preconditions.hpp"
#include "toplevelfixture.hpp"
#include "utilities.hpp"
#include <ql/cashflows/cashflows.hpp>
#include <ql/cashflows/iborcoupon.hpp>
#include <ql/indexes/ibor/eonia.hpp>
#include <ql/indexes/ibor/euribor.hpp>
#include <ql/indexes/swap/euriborswap.hpp>
#include <ql/instruments/floatfloatswap.hpp>
#include <ql/instruments/floatfloatswaption.hpp>
#include <ql/instruments/makeois.hpp>
#include <ql/instruments/makeswaption.hpp>
#include <ql/instruments/makevanillaswap.hpp>
#include <ql/instruments/nonstandardswaption.hpp>
#include <ql/instruments/swaption.hpp>
#include <ql/legacy/libormarketmodels/lfmswaptionengine.hpp>
#include <ql/legacy/libormarketmodels/lmexpcorrmodel.hpp>
#include <ql/legacy/libormarketmodels/lmlinexpvolmodel.hpp>
#include <ql/models/shortrate/onefactormodels/gsr.hpp>
#include <ql/models/shortrate/twofactormodels/g2.hpp>
#include <ql/pricingengines/swap/discountingswapengine.hpp>
#include <ql/pricingengines/swaption/blackswaptionengine.hpp>
#include <ql/pricingengines/swaption/g2swaptionengine.hpp>
#include <ql/pricingengines/swaption/gaussian1dfloatfloatswaptionengine.hpp>
#include <ql/pricingengines/swaption/gaussian1dnonstandardswaptionengine.hpp>
#include <ql/pricingengines/swaption/gaussian1dswaptionengine.hpp>
#include <ql/quotes/simplequote.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/termstructures/yield/zerospreadedtermstructure.hpp>
#include <ql/time/calendars/unitedstates.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/time/daycounters/thirty360.hpp>
#include <ql/time/schedule.hpp>
#include <ql/utilities/dataformatters.hpp>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(SwaptionTests)

Period exercises[] = {1 * Years, 2 * Years, 3 * Years, 5 * Years, 7 * Years, 10 * Years};
Period lengths[] = {1 * Years, 2 * Years, 3 * Years, 5 * Years, 7 * Years, 10 * Years, 15 * Years, 20 * Years};
Swap::Type type[] = {Swap::Receiver, Swap::Payer};

struct CommonVars
{
    // global data
    Date today, settlement;
    Real nominal;
    Calendar calendar;

    BusinessDayConvention fixedConvention;
    Frequency fixedFrequency;
    DayCounter fixedDayCount;

    BusinessDayConvention floatingConvention;
    Period floatingTenor;
    ext::shared_ptr<IborIndex> index;
    ext::shared_ptr<OvernightIndex> oisIndex;

    Natural settlementDays;
    RelinkableHandle<YieldTermStructure> termStructure;

    // utilities
    ext::shared_ptr<Swaption>
    makeSwaption(const ext::shared_ptr<VanillaSwap>& swap,
                 const Date& exercise,
                 Volatility volatility,
                 Settlement::Type settlementType = Settlement::Physical,
                 Settlement::Method settlementMethod = Settlement::PhysicalOTC,
                 BlackSwaptionEngine::CashAnnuityModel model = BlackSwaptionEngine::SwapRate) const
    {
        Handle<Quote> vol(ext::shared_ptr<Quote>(new SimpleQuote(volatility)));
        ext::shared_ptr<PricingEngine> engine(
            new BlackSwaptionEngine(termStructure, vol, Actual365Fixed(), 0.0, model));

        ext::shared_ptr<Swaption> result(new Swaption(swap, ext::shared_ptr<Exercise>(new EuropeanExercise(exercise)),
                                                      settlementType, settlementMethod));
        result->setPricingEngine(engine);
        return result;
    }
    ext::shared_ptr<Swaption>
    makeOISwaption(const ext::shared_ptr<OvernightIndexedSwap>& swap,
                   const Date& exercise,
                   Volatility volatility,
                   Settlement::Type settlementType = Settlement::Physical,
                   Settlement::Method settlementMethod = Settlement::PhysicalOTC,
                   BlackSwaptionEngine::CashAnnuityModel model = BlackSwaptionEngine::SwapRate) const
    {
        Handle<Quote> vol(ext::make_shared<SimpleQuote>(volatility));
        auto engine = ext::make_shared<BlackSwaptionEngine>(termStructure, vol, Actual365Fixed(), 0.0, model);

        auto result = ext::make_shared<Swaption>(swap, ext::make_shared<EuropeanExercise>(exercise), settlementType,
                                                 settlementMethod);
        result->setPricingEngine(engine);
        return result;
    }

    ext::shared_ptr<PricingEngine>
    makeEngine(Volatility volatility, BlackSwaptionEngine::CashAnnuityModel model = BlackSwaptionEngine::SwapRate) const
    {
        Handle<Quote> h(ext::make_shared<SimpleQuote>(volatility));
        return ext::make_shared<BlackSwaptionEngine>(termStructure, h, Actual365Fixed(), 0.0, model);
    }

    CommonVars()
    {
        settlementDays = 2;
        nominal = 1000000.0;
        fixedConvention = Unadjusted;
        fixedFrequency = Annual;
        fixedDayCount = Thirty360(Thirty360::BondBasis);

        index = ext::shared_ptr<IborIndex>(new Euribor6M(termStructure));
        oisIndex = ext::make_shared<Eonia>(Handle<YieldTermStructure>(ext::make_shared<ZeroSpreadedTermStructure>(
            termStructure, Handle<Quote>(ext::make_shared<SimpleQuote>(-0.01)))));
        floatingConvention = index->businessDayConvention();
        floatingTenor = index->tenor();
        calendar = index->fixingCalendar();
        today = calendar.adjust(Settings::instance().evaluationDate());
        Settings::instance().evaluationDate() = today;
        settlement = calendar.advance(today, settlementDays, Days);
        termStructure.linkTo(flatRate(settlement, 0.05, Actual365Fixed()));
    }
};


BOOST_AUTO_TEST_CASE(testBlackEngineCaching)
{

    BOOST_TEST_MESSAGE("Testing swaption result caching in Black engine...");

    CommonVars vars;

    Date exerciseDate = vars.calendar.advance(vars.today, 1 * Years);
    Date startDate = vars.calendar.advance(exerciseDate, vars.settlementDays, Days);

    ext::shared_ptr<VanillaSwap> swap = MakeVanillaSwap(1 * Years, vars.index, 0.03)
                                            .withEffectiveDate(startDate)
                                            .withFixedLegTenor(1 * Years)
                                            .withFixedLegDayCount(vars.fixedDayCount)
                                            .withFloatingLegSpread(0.0)
                                            .withType(Swap::Payer);
    ext::shared_ptr<Swaption> swaption = vars.makeSwaption(swap, exerciseDate, 0.12);

    BOOST_CHECK(!swaption->isCalculated());

    swaption->NPV();

    BOOST_CHECK(swaption->isCalculated());
}

BOOST_AUTO_TEST_CASE(testStrikeDependency)
{

    BOOST_TEST_MESSAGE("Testing swaption dependency on strike...");

    CommonVars vars;

    Rate strikes[] = {0.03, 0.04, 0.05, 0.06, 0.07};

    for (auto& exercise : exercises)
    {
        for (auto& length : lengths)
        {
            for (auto& k : type)
            {
                Date exerciseDate = vars.calendar.advance(vars.today, exercise);
                Date startDate = vars.calendar.advance(exerciseDate, vars.settlementDays, Days);
                // store the results for different rates...
                std::vector<Real> values;
                std::vector<Real> values_cash;
                Volatility vol = 0.20;
                for (Real strike : strikes)
                {
                    ext::shared_ptr<VanillaSwap> swap = MakeVanillaSwap(length, vars.index, strike)
                                                            .withEffectiveDate(startDate)
                                                            .withFixedLegTenor(1 * Years)
                                                            .withFixedLegDayCount(vars.fixedDayCount)
                                                            .withFloatingLegSpread(0.0)
                                                            .withType(k);
                    ext::shared_ptr<Swaption> swaption = vars.makeSwaption(swap, exerciseDate, vol);
                    values.push_back(swaption->NPV());
                    ext::shared_ptr<Swaption> swaption_cash =
                        vars.makeSwaption(swap, exerciseDate, vol, Settlement::Cash, Settlement::ParYieldCurve);
                    values_cash.push_back(swaption_cash->NPV());
                }
                // and check that they go the right way
                if (k == Swap::Payer)
                {
                    auto it = std::adjacent_find(values.begin(), values.end(), std::less<>());
                    if (it != values.end())
                    {
                        Size n = it - values.begin();
                        BOOST_ERROR("NPV of Payer swaption with delivery settlement"
                                    "is increasing with the strike:"
                                    << "\noption tenor: " << exercise << "\noption date:  " << exerciseDate
                                    << "\nvolatility:   " << io::rate(vol) << "\nswap tenor:   " << length
                                    << "\nvalue:        " << values[n] << " at strike: " << io::rate(strikes[n])
                                    << "\nvalue:        " << values[n + 1]
                                    << " at strike: " << io::rate(strikes[n + 1]));
                    }
                    auto it_cash = std::adjacent_find(values_cash.begin(), values_cash.end(), std::less<>());
                    if (it_cash != values_cash.end())
                    {
                        Size n = it_cash - values_cash.begin();
                        BOOST_ERROR("NPV of Payer swaption with cash settlement"
                                    "is increasing with the strike:"
                                    << "\noption tenor: " << exercise << "\noption date:  " << exerciseDate
                                    << "\nvolatility:   " << io::rate(vol) << "\nswap tenor:   " << length
                                    << "\nvalue:        " << values_cash[n] << " at strike: " << io::rate(strikes[n])
                                    << "\nvalue:        " << values_cash[n + 1]
                                    << " at strike: " << io::rate(strikes[n + 1]));
                    }
                }
                else
                {
                    auto it = std::adjacent_find(values.begin(), values.end(), std::greater<>());
                    if (it != values.end())
                    {
                        Size n = it - values.begin();
                        BOOST_ERROR("NPV of Receiver swaption with delivery settlement"
                                    "is increasing with the strike:"
                                    << "\noption tenor: " << exercise << "\noption date:  " << exerciseDate
                                    << "\nvolatility:   " << io::rate(vol) << "\nswap tenor:   " << length
                                    << "\nvalue:        " << values[n] << " at strike: " << io::rate(strikes[n])
                                    << "\nvalue:        " << values[n + 1]
                                    << " at strike: " << io::rate(strikes[n + 1]));
                    }
                    auto it_cash = std::adjacent_find(values_cash.begin(), values_cash.end(), std::greater<>());
                    if (it_cash != values_cash.end())
                    {
                        Size n = it_cash - values_cash.begin();
                        BOOST_ERROR("NPV of Receiver swaption with cash settlement"
                                    "is increasing with the strike:"
                                    << "\noption tenor: " << exercise << "\noption date:  " << exerciseDate
                                    << "\nvolatility:   " << io::rate(vol) << "\nswap tenor:   " << length
                                    << "\nvalue:        " << values_cash[n] << " at strike: " << io::rate(strikes[n])
                                    << "\nvalue:        " << values_cash[n + 1]
                                    << " at strike: " << io::rate(strikes[n + 1]));
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSpreadDependency)
{

    BOOST_TEST_MESSAGE("Testing swaption dependency on spread...");

    CommonVars vars;

    Spread spreads[] = {-0.002, -0.001, 0.0, 0.001, 0.002};

    for (auto exercise : exercises)
    {
        for (auto& length : lengths)
        {
            for (auto& k : type)
            {
                Date exerciseDate = vars.calendar.advance(vars.today, exercise);
                Date startDate = vars.calendar.advance(exerciseDate, vars.settlementDays, Days);
                // store the results for different rates...
                std::vector<Real> values;
                std::vector<Real> values_cash;
                for (Real spread : spreads)
                {
                    ext::shared_ptr<VanillaSwap> swap = MakeVanillaSwap(length, vars.index, 0.06)
                                                            .withFixedLegTenor(1 * Years)
                                                            .withFixedLegDayCount(vars.fixedDayCount)
                                                            .withEffectiveDate(startDate)
                                                            .withFloatingLegSpread(spread)
                                                            .withType(k);
                    ext::shared_ptr<Swaption> swaption = vars.makeSwaption(swap, exerciseDate, 0.20);
                    values.push_back(swaption->NPV());
                    ext::shared_ptr<Swaption> swaption_cash =
                        vars.makeSwaption(swap, exerciseDate, 0.20, Settlement::Cash, Settlement::ParYieldCurve);
                    values_cash.push_back(swaption_cash->NPV());
                }
                // and check that they go the right way
                if (k == Swap::Payer)
                {
                    auto it = std::adjacent_find(values.begin(), values.end(), std::greater<>());
                    if (it != values.end())
                    {
                        Size n = it - values.begin();
                        BOOST_ERROR("NPV is decreasing with the spread "
                                    << "in a payer swaption (physical delivered):"
                                    << "\nexercise date: " << exerciseDate << "\nlength:        " << length
                                    << "\nvalue:         " << values[n] << " for spread: " << io::rate(spreads[n])
                                    << "\nvalue:         " << values[n + 1]
                                    << " for spread: " << io::rate(spreads[n + 1]));
                    }
                    auto it_cash = std::adjacent_find(values_cash.begin(), values_cash.end(), std::greater<>());
                    if (it_cash != values_cash.end())
                    {
                        Size n = it_cash - values_cash.begin();
                        BOOST_ERROR("NPV is decreasing with the spread "
                                    << "in a payer swaption (cash delivered):"
                                    << "\nexercise date: " << exerciseDate << "\nlength: " << length
                                    << "\nvalue:  " << values_cash[n] << " for spread: " << io::rate(spreads[n])
                                    << "\nvalue:  " << values_cash[n + 1]
                                    << " for spread: " << io::rate(spreads[n + 1]));
                    }
                }
                else
                {
                    auto it = std::adjacent_find(values.begin(), values.end(), std::less<>());
                    if (it != values.end())
                    {
                        Size n = it - values.begin();
                        BOOST_ERROR("NPV is increasing with the spread "
                                    << "in a receiver swaption (physical delivered):"
                                       "\nexercise date: "
                                    << exerciseDate << "\nlength: " << length << "\nvalue:  " << values[n]
                                    << " for spread: " << io::rate(spreads[n]) << "\nvalue:  " << values[n + 1]
                                    << " for spread: " << io::rate(spreads[n + 1]));
                    }
                    auto it_cash = std::adjacent_find(values_cash.begin(), values_cash.end(), std::less<>());
                    if (it_cash != values_cash.end())
                    {
                        Size n = it_cash - values_cash.begin();
                        BOOST_ERROR("NPV is increasing with the spread "
                                    << "in a receiver swaption (cash delivered):"
                                       "\nexercise date: "
                                    << exerciseDate << "\nlength: " << length << "\nvalue:  " << values_cash[n]
                                    << " for spread: " << io::rate(spreads[n]) << "\nvalue:  " << values_cash[n + 1]
                                    << " for spread: " << io::rate(spreads[n + 1]));
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSpreadTreatment)
{

    BOOST_TEST_MESSAGE("Testing swaption treatment of spread...");

    CommonVars vars;

    Spread spreads[] = {-0.002, -0.001, 0.0, 0.001, 0.002};

    for (auto exercise : exercises)
    {
        for (auto& length : lengths)
        {
            for (auto& k : type)
            {
                Date exerciseDate = vars.calendar.advance(vars.today, exercise);
                Date startDate = vars.calendar.advance(exerciseDate, vars.settlementDays, Days);
                for (Real spread : spreads)
                {
                    ext::shared_ptr<VanillaSwap> swap = MakeVanillaSwap(length, vars.index, 0.06)
                                                            .withFixedLegTenor(1 * Years)
                                                            .withFixedLegDayCount(vars.fixedDayCount)
                                                            .withEffectiveDate(startDate)
                                                            .withFloatingLegSpread(spread)
                                                            .withType(k);
                    Spread correction = spread * swap->floatingLegBPS() / swap->fixedLegBPS();
                    ext::shared_ptr<VanillaSwap> equivalentSwap = MakeVanillaSwap(length, vars.index, 0.06 + correction)
                                                                      .withFixedLegTenor(1 * Years)
                                                                      .withFixedLegDayCount(vars.fixedDayCount)
                                                                      .withEffectiveDate(startDate)
                                                                      .withFloatingLegSpread(0.0)
                                                                      .withType(k);
                    ext::shared_ptr<Swaption> swaption1 = vars.makeSwaption(swap, exerciseDate, 0.20);
                    ext::shared_ptr<Swaption> swaption2 = vars.makeSwaption(equivalentSwap, exerciseDate, 0.20);
                    ext::shared_ptr<Swaption> swaption1_cash =
                        vars.makeSwaption(swap, exerciseDate, 0.20, Settlement::Cash, Settlement::ParYieldCurve);
                    ext::shared_ptr<Swaption> swaption2_cash = vars.makeSwaption(
                        equivalentSwap, exerciseDate, 0.20, Settlement::Cash, Settlement::ParYieldCurve);
                    if (std::fabs(swaption1->NPV() - swaption2->NPV()) > 1.0e-6)
                        BOOST_ERROR("wrong spread treatment:" << "\nexercise: " << exerciseDate
                                                              << "\nlength:   " << length << "\ntype      " << k
                                                              << "\nspread:   " << io::rate(spread)
                                                              << "\noriginal swaption value:   " << swaption1->NPV()
                                                              << "\nequivalent swaption value: " << swaption2->NPV());

                    if (std::fabs(swaption1_cash->NPV() - swaption2_cash->NPV()) > 1.0e-6)
                        BOOST_ERROR("wrong spread treatment:"
                                    << "\nexercise date: " << exerciseDate << "\nlength: " << length << "\npay "
                                    << (k ? "fixed" : "floating") << "\nspread: " << io::rate(spread)
                                    << "\nvalue of original swaption:   " << swaption1_cash->NPV()
                                    << "\nvalue of equivalent swaption: " << swaption2_cash->NPV());
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testCachedValue)
{

    BOOST_TEST_MESSAGE("Testing swaption values against cached values...");

    bool usingAtParCoupons = IborCoupon::Settings::instance().usingAtParCoupons();

    CommonVars vars;

    vars.today = Date(13, March, 2002);
    vars.settlement = Date(15, March, 2002);
    Settings::instance().evaluationDate() = vars.today;
    vars.termStructure.linkTo(flatRate(vars.settlement, 0.05, Actual365Fixed()));
    Date exerciseDate = vars.calendar.advance(vars.settlement, 5 * Years);
    Date startDate = vars.calendar.advance(exerciseDate, vars.settlementDays, Days);
    ext::shared_ptr<VanillaSwap> swap = MakeVanillaSwap(10 * Years, vars.index, 0.06)
                                            .withEffectiveDate(startDate)
                                            .withFixedLegTenor(1 * Years)
                                            .withFixedLegDayCount(vars.fixedDayCount);

    ext::shared_ptr<Swaption> swaption = vars.makeSwaption(swap, exerciseDate, 0.20);

    Real cachedNPV = usingAtParCoupons ? 0.036418158579 : 0.036421429684;

    if (std::fabs(swaption->NPV() - cachedNPV) > 1.0e-12)
        BOOST_ERROR("failed to reproduce cached swaption value:\n"
                    << std::fixed << std::setprecision(12) << "\ncalculated: " << swaption->NPV()
                    << "\nexpected:   " << cachedNPV);

    ext::shared_ptr<OvernightIndexedSwap> oiswap = MakeOIS(10 * Years, vars.oisIndex, 0.06)
                                                       .withEffectiveDate(startDate)
                                                       .withPaymentFrequency(Annual)
                                                       .withFixedLegDayCount(vars.fixedDayCount);

    ext::shared_ptr<Swaption> oiswaption = vars.makeOISwaption(oiswap, exerciseDate, 0.20);

    cachedNPV = 0.014101075767;

    if (std::fabs(oiswaption->NPV() - cachedNPV) > 1.0e-12)
        BOOST_ERROR("failed to reproduce cached overnight-indexed swaption value:\n"
                    << std::fixed << std::setprecision(12) << "\ncalculated: " << oiswaption->NPV()
                    << "\nexpected:   " << cachedNPV);
}

BOOST_AUTO_TEST_CASE(testVega)
{

    BOOST_TEST_MESSAGE("Testing swaption vega...");

    CommonVars vars;

    Settlement::Type types[] = {Settlement::Physical, Settlement::Cash};
    Settlement::Method methods[] = {Settlement::PhysicalOTC, Settlement::ParYieldCurve};
    Rate strikes[] = {0.03, 0.04, 0.05, 0.06, 0.07};
    Volatility vols[] = {0.01, 0.20, 0.30, 0.70, 0.90};
    Volatility shift = 1e-8;
    for (auto& exercise : exercises)
    {
        Date exerciseDate = vars.calendar.advance(vars.today, exercise);
        Date startDate = vars.calendar.advance(exerciseDate, vars.settlementDays * Days);
        for (auto& length : lengths)
        {
            for (Real strike : strikes)
            {
                for (Size h = 0; h < std::size(type); h++)
                {
                    ext::shared_ptr<VanillaSwap> swap = MakeVanillaSwap(length, vars.index, strike)
                                                            .withEffectiveDate(startDate)
                                                            .withFixedLegTenor(1 * Years)
                                                            .withFixedLegDayCount(vars.fixedDayCount)
                                                            .withFloatingLegSpread(0.0)
                                                            .withType(type[h]);
                    for (Real vol : vols)
                    {
                        ext::shared_ptr<Swaption> swaption =
                            vars.makeSwaption(swap, exerciseDate, vol, types[h], methods[h]);
                        ext::shared_ptr<Swaption> swaption1 =
                            vars.makeSwaption(swap, exerciseDate, vol - shift, types[h], methods[h]);
                        ext::shared_ptr<Swaption> swaption2 =
                            vars.makeSwaption(swap, exerciseDate, vol + shift, types[h], methods[h]);

                        Real swaptionNPV = swaption->NPV();
                        Real numericalVegaPerPoint = (swaption2->NPV() - swaption1->NPV()) / (200.0 * shift);
                        // check only relevant vega
                        if (numericalVegaPerPoint / swaptionNPV > 1.0e-7)
                        {
                            Real analyticalVegaPerPoint = swaption->result<Real>("vega") / 100.0;
                            Real discrepancy = std::fabs(analyticalVegaPerPoint - numericalVegaPerPoint);
                            discrepancy /= numericalVegaPerPoint;
                            Real tolerance = 0.015;
                            if (discrepancy > tolerance)
                                BOOST_FAIL("failed to compute swaption vega:"
                                           << "\n  option tenor:    " << exercise << "\n  volatility:      "
                                           << io::rate(vol) << "\n  option type:     " << swaption->type()
                                           << "\n  swap tenor:      " << length << "\n  strike:          "
                                           << io::rate(strike) << "\n  settlement:      " << types[h]
                                           << "\n  nominal:         " << swaption->underlying()->nominal()
                                           << "\n  npv:             " << swaptionNPV << "\n  calculated vega: "
                                           << analyticalVegaPerPoint << "\n  expected vega:   " << numericalVegaPerPoint
                                           << "\n  discrepancy:     " << io::rate(discrepancy)
                                           << "\n  tolerance:       " << io::rate(tolerance));
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testCashSettledSwaptions)
{

    BOOST_TEST_MESSAGE("Testing cash settled swaptions modified annuity...");

    const Rate strike = 0.05;

    // On the second date some of the swaps pay on a 31st.  30/360 then counts one day more to a later payment from one
    // payment to the next, as CashFlows does at a yield, than straight from the settlement date (#761).
    for (const Date& evaluationDate : {Date(Settings::instance().evaluationDate()), Date(23, December, 2026)})
    {
        Settings::instance().evaluationDate() = evaluationDate;
        const CommonVars vars;

        // the ratio of the cash settled swaption's NPV to the physically settled one's against the annuities'
        const auto check = [&](const Period& exercise, const Period& length, BusinessDayConvention fixedLegConvention,
                               const DayCounter& fixedLegDayCount)
        {
            const Date exerciseDate = vars.calendar.advance(vars.today, exercise);
            const Date startDate = vars.calendar.advance(exerciseDate, vars.settlementDays, Days);
            const Date maturity = vars.calendar.advance(startDate, length, vars.floatingConvention);
            const Schedule floatSchedule(startDate, maturity, vars.floatingTenor, vars.calendar,
                                         vars.floatingConvention, vars.floatingConvention, DateGeneration::Forward,
                                         false);
            const Schedule fixedSchedule(startDate, maturity, Period(vars.fixedFrequency), vars.calendar,
                                         fixedLegConvention, fixedLegConvention, DateGeneration::Forward, true);
            const auto swap =
                ext::make_shared<VanillaSwap>(type[0], vars.nominal, fixedSchedule, strike, fixedLegDayCount,
                                              floatSchedule, vars.index, 0.0, vars.index->dayCounter());
            swap->setPricingEngine(ext::make_shared<DiscountingSwapEngine>(vars.termStructure));

            // The fixed leg's value per unit of its rate, on the discount curve for physical settlement, and at the
            // swap's fair rate for cash settlement on the par yield curve.
            const Real annuity = std::fabs(swap->fixedLegBPS()) / 0.0001;
            const InterestRate fairRate(swap->fairRate(), fixedLegDayCount, Compounded, vars.fixedFrequency);
            const Real cashAnnuity = CashFlows::npv(swap->fixedLeg(), fairRate, false, vars.settlement) / strike;

            const Real physicalValue = vars.makeSwaption(swap, exerciseDate, 0.20)->NPV();
            const Real cashValue =
                vars.makeSwaption(swap, exerciseDate, 0.20, Settlement::Cash, Settlement::ParYieldCurve)->NPV();

            const Real difference = cashAnnuity / annuity - cashValue / physicalValue;
            BOOST_CHECK_MESSAGE(
                std::fabs(difference) <= 1e-10,
                "the NPVs' ratio must be equal to the annuities' ratio"
                    << "\n    Swaption " << exercise << " x " << length << " (underlying swap fixed leg "
                    << fixedLegConvention << ", " << fixedLegDayCount.name() << ")"
                    << "\n    Today           : " << vars.today << "\n    Settlement date : " << vars.settlement
                    << "\n    Exercise date   : " << exerciseDate << "\n    Swap start date : " << startDate
                    << "\n    Swap end date   : " << maturity
                    << "\n    physical delivered swaption npv : " << physicalValue << "    annuity : " << annuity
                    << "\n    cash delivered swaption npv     : " << cashValue << "    annuity : " << cashAnnuity
                    << "\n    difference of the ratios : " << difference);
        };

        for (const Period& exercise : exercises)
        {
            for (const Period& length : lengths)
            {
                for (BusinessDayConvention convention : {Unadjusted, ModifiedFollowing})
                {
                    check(exercise, length, convention, Thirty360(Thirty360::BondBasis));
                    check(exercise, length, convention, Actual365Fixed());
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testImpliedVolatility, *precondition(if_speed(Faster)))
{

    BOOST_TEST_MESSAGE("Testing implied volatility for swaptions...");

    CommonVars vars;

    Size maxEvaluations = 100;
    Real tolerance = 1.0e-08;

    Settlement::Type types[] = {Settlement::Physical, Settlement::Cash};
    Settlement::Method methods[] = {Settlement::PhysicalOTC, Settlement::ParYieldCurve};
    Swaption::PriceType priceTypes[] = {Swaption::Spot, Swaption::Forward};
    // test data
    Rate strikes[] = {0.02, 0.03, 0.04, 0.05, 0.06, 0.07};
    Volatility vols[] = {0.01, 0.05, 0.10, 0.20, 0.30, 0.70, 0.90};

    for (auto& exercise : exercises)
    {
        for (auto& length : lengths)
        {
            Date exerciseDate = vars.calendar.advance(vars.today, exercise);
            Date startDate = vars.calendar.advance(exerciseDate, vars.settlementDays, Days);

            for (Real& strike : strikes)
            {
                for (auto& k : type)
                {
                    ext::shared_ptr<VanillaSwap> swap = MakeVanillaSwap(length, vars.index, strike)
                                                            .withEffectiveDate(startDate)
                                                            .withFixedLegTenor(1 * Years)
                                                            .withFixedLegDayCount(vars.fixedDayCount)
                                                            .withFloatingLegSpread(0.0)
                                                            .withType(k);
                    for (Size h = 0; h < std::size(types); h++)
                    {
                        for (auto priceType : priceTypes)
                        {
                            for (Real vol : vols)
                            {
                                ext::shared_ptr<Swaption> swaption = vars.makeSwaption(
                                    swap, exerciseDate, vol, types[h], methods[h], BlackSwaptionEngine::DiscountCurve);
                                // Black price
                                Real value = priceType == Swaption::Spot ? swaption->NPV() :
                                                                           swaption->result<Real>("forwardPrice");
                                Volatility implVol = 0.0;
                                try
                                {
                                    implVol = swaption->impliedVolatility(value, vars.termStructure, 0.10, tolerance,
                                                                          maxEvaluations, 1.0e-7, 4.0, ShiftedLognormal,
                                                                          0.0, priceType);
                                }
                                catch (std::exception& e)
                                {
                                    // couldn't bracket?
                                    swaption->setPricingEngine(
                                        vars.makeEngine(0.0, BlackSwaptionEngine::DiscountCurve));
                                    Real value2 = priceType == Swaption::Spot ? swaption->NPV() :
                                                                                swaption->result<Real>("forwardPrice");
                                    if (std::fabs(value - value2) < tolerance)
                                    {
                                        // ok, just skip:
                                        continue;
                                    }
                                    // otherwise, report error
                                    BOOST_ERROR(
                                        "implied vol failure: "
                                        << exercise << "x" << length << " " << k << "\nsettlement: " << types[h]
                                        << "\nstrike      " << strike << "\natm level:  " << io::rate(swap->fairRate())
                                        << "\nvol:        " << io::volatility(vol) << "\nprice:      " << value << "\n"
                                        << "\ntype:       " << (priceType == Swaption::Spot ? "spot" : "forward")
                                        << "\n"
                                        << e.what());
                                }
                                if (std::fabs(implVol - vol) > tolerance)
                                {
                                    // the difference might not matter
                                    swaption->setPricingEngine(
                                        vars.makeEngine(implVol, BlackSwaptionEngine::DiscountCurve));
                                    Real value2 = priceType == Swaption::Spot ? swaption->NPV() :
                                                                                swaption->result<Real>("forwardPrice");
                                    if (std::fabs(value - value2) > tolerance)
                                    {
                                        BOOST_ERROR("implied vol failure: "
                                                    << exercise << "x" << length << " " << k
                                                    << "\nsettlement:    " << types[h] << "\nstrike         " << strike
                                                    << "\natm level:     " << io::rate(swap->fairRate())
                                                    << "\nvol:           " << io::volatility(vol)
                                                    << "\nprice:         " << value << "\ntype:          "
                                                    << (priceType == Swaption::Spot ? "spot" : "forward") << "\n"
                                                    << "\nimplied vol:   " << io::volatility(implVol)
                                                    << "\nimplied price: " << value2);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}


BOOST_AUTO_TEST_CASE(testImpliedVolatilityOis, *precondition(if_speed(Fast)))
{

    BOOST_TEST_MESSAGE("Testing implied volatility for overnight-indexed swaptions...");

    CommonVars vars;

    Size maxEvaluations = 100;
    Real tolerance = 1.0e-08;

    Settlement::Type types[] = {Settlement::Physical, Settlement::Cash};
    Settlement::Method methods[] = {Settlement::PhysicalOTC, Settlement::ParYieldCurve};
    Swaption::PriceType priceTypes[] = {Swaption::Spot, Swaption::Forward};
    // test data
    Rate strikes[] = {0.02, 0.03, 0.04, 0.05, 0.06, 0.07};
    Volatility vols[] = {0.01, 0.05, 0.10, 0.20, 0.30, 0.70, 0.90};

    for (auto& exercise : exercises)
    {
        for (auto& length : lengths)
        {
            Date exerciseDate = vars.calendar.advance(vars.today, exercise);
            Date startDate = vars.calendar.advance(exerciseDate, vars.settlementDays, Days);

            for (Real& strike : strikes)
            {
                for (auto& k : type)
                {
                    ext::shared_ptr<OvernightIndexedSwap> swap = MakeOIS(length, vars.oisIndex, strike)
                                                                     .withEffectiveDate(startDate)
                                                                     .withPaymentFrequency(Annual)
                                                                     .withFixedLegDayCount(vars.fixedDayCount)
                                                                     .withType(k);
                    for (Size h = 0; h < std::size(types); h++)
                    {
                        for (auto priceType : priceTypes)
                        {
                            for (Real vol : vols)
                            {
                                ext::shared_ptr<Swaption> swaption = vars.makeOISwaption(
                                    swap, exerciseDate, vol, types[h], methods[h], BlackSwaptionEngine::DiscountCurve);
                                // Black price
                                Real value = priceType == Swaption::Spot ? swaption->NPV() :
                                                                           swaption->result<Real>("forwardPrice");
                                Volatility implVol = 0.0;
                                try
                                {
                                    implVol = swaption->impliedVolatility(value, vars.termStructure, 0.10, tolerance,
                                                                          maxEvaluations, 1.0e-7, 4.0, ShiftedLognormal,
                                                                          0.0, priceType);
                                }
                                catch (std::exception& e)
                                {
                                    // couldn't bracket?
                                    swaption->setPricingEngine(
                                        vars.makeEngine(0.0, BlackSwaptionEngine::DiscountCurve));
                                    Real value2 = priceType == Swaption::Spot ? swaption->NPV() :
                                                                                swaption->result<Real>("forwardPrice");
                                    if (std::fabs(value - value2) < tolerance)
                                    {
                                        // ok, just skip:
                                        continue;
                                    }
                                    // otherwise, report error
                                    BOOST_ERROR(
                                        "implied vol failure: "
                                        << exercise << "x" << length << " " << k << "\nsettlement: " << types[h]
                                        << "\nstrike      " << strike << "\natm level:  " << io::rate(swap->fairRate())
                                        << "\nvol:        " << io::volatility(vol) << "\nprice:      " << value << "\n"
                                        << "\ntype:       " << (priceType == Swaption::Spot ? "spot" : "forward")
                                        << "\n"
                                        << e.what());
                                }
                                if (std::fabs(implVol - vol) > tolerance)
                                {
                                    // the difference might not matter
                                    swaption->setPricingEngine(
                                        vars.makeEngine(implVol, BlackSwaptionEngine::DiscountCurve));
                                    Real value2 = priceType == Swaption::Spot ? swaption->NPV() :
                                                                                swaption->result<Real>("forwardPrice");
                                    if (std::fabs(value - value2) > tolerance)
                                    {
                                        BOOST_ERROR("implied vol failure: "
                                                    << exercise << "x" << length << " " << k
                                                    << "\nsettlement:    " << types[h] << "\nstrike         " << strike
                                                    << "\natm level:     " << io::rate(swap->fairRate())
                                                    << "\nvol:           " << io::volatility(vol)
                                                    << "\nprice:         " << value << "\ntype:          "
                                                    << (priceType == Swaption::Spot ? "spot" : "forward") << "\n"
                                                    << "\nimplied vol:   " << io::volatility(implVol)
                                                    << "\nimplied price: " << value2);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

template <typename Engine>
ext::shared_ptr<Engine> makeConstVolEngine(const Handle<YieldTermStructure>& discountCurve, Volatility volatility)
{
    Handle<Quote> h(ext::make_shared<SimpleQuote>(volatility));
    return ext::make_shared<Engine>(discountCurve, h);
}

template <typename Engine>
void checkSwaptionDelta(bool useBachelierVol)
{
    CommonVars vars;
    Date today = vars.today;
    Calendar calendar = vars.calendar;

    const Real bump = 1.e-4;
    const Real epsilon = 1.e-10;

    RelinkableHandle<YieldTermStructure> projectionCurveHandle;

    const Real projectionRate = 0.01;
    RelinkableHandle<Quote> projectionQuoteHandle;

    ext::shared_ptr<YieldTermStructure> projectionCurve =
        ext::make_shared<FlatForward>(today, projectionQuoteHandle, Actual365Fixed());
    projectionCurveHandle.linkTo(projectionCurve);

    Handle<YieldTermStructure> discountHandle(
        ext::make_shared<FlatForward>(today, Handle<Quote>(ext::make_shared<SimpleQuote>(0.0085)), Actual365Fixed()));
    ext::shared_ptr<DiscountingSwapEngine> swapEngine = ext::make_shared<DiscountingSwapEngine>(discountHandle);

    ext::shared_ptr<IborIndex> idx = ext::make_shared<Euribor6M>(projectionCurveHandle);

    Settlement::Type types[] = {Settlement::Physical, Settlement::Cash};
    Settlement::Method methods[] = {Settlement::PhysicalOTC, Settlement::CollateralizedCashPrice};

    Rate strikes[] = {0.03, 0.04, 0.05, 0.06, 0.07};
    Volatility vols[] = {0.0, 0.10, 0.20, 0.30, 0.70, 0.90};

    for (Real vol : vols)
    {
        for (auto exercise : exercises)
        {
            for (auto& length : lengths)
            {
                for (Real& strike : strikes)
                {
                    for (Size h = 0; h < std::size(type); h++)
                    {
                        Volatility volatility = useBachelierVol ? vol / 100.0 : vol;
                        ext::shared_ptr<Engine> swaptionEngine = makeConstVolEngine<Engine>(discountHandle, volatility);

                        Date exerciseDate = calendar.advance(today, exercise);
                        Date startDate = calendar.advance(exerciseDate, 2 * Days);
                        projectionQuoteHandle.linkTo(ext::make_shared<SimpleQuote>(projectionRate));

                        ext::shared_ptr<VanillaSwap> underlying =
                            MakeVanillaSwap(length, idx, strike)
                                .withEffectiveDate(startDate)
                                .withFixedLegTenor(1 * Years)
                                .withFixedLegDayCount(Thirty360(Thirty360::BondBasis))
                                .withFloatingLegSpread(0.0)
                                .withType(type[h]);
                        underlying->setPricingEngine(swapEngine);

                        Real fairRate = underlying->fairRate();

                        ext::shared_ptr<Swaption> swaption = ext::make_shared<Swaption>(
                            underlying, ext::make_shared<EuropeanExercise>(exerciseDate), types[h], methods[h]);
                        swaption->setPricingEngine(swaptionEngine);

                        Real value = swaption->NPV();
                        Real delta = swaption->result<Real>("delta") * bump;

                        projectionQuoteHandle.linkTo(ext::make_shared<SimpleQuote>(projectionRate + bump));

                        Real bumpedFairRate = underlying->fairRate();
                        Real bumpedValue = swaption->NPV();
                        Real bumpedDelta = swaption->result<Real>("delta") * bump;

                        Real deltaBump = bumpedFairRate - fairRate;
                        Real approxDelta = (bumpedValue - value) / deltaBump * bump;

                        Real lowerBound = std::min(delta, bumpedDelta) - epsilon;
                        Real upperBound = std::max(delta, bumpedDelta) + epsilon;

                        /*! Based on the Mean Value Theorem, the below inequality
                            should hold for any function that is monotonic in the
                            area of the bump.
                        */
                        bool checkIsCorrect = (lowerBound < approxDelta) && (approxDelta < upperBound);

                        if (!checkIsCorrect)
                            BOOST_FAIL("failed to compute swaption delta:"
                                       << "\n  option tenor:     " << exerciseDate << "\n  volatility:       "
                                       << io::rate(volatility) << "\n  option type:      " << swaption->type()
                                       << "\n  swap tenor:       " << length << "\n  strike:           " << strike
                                       << "\n  settlement:       " << types[h] << "\n  method:           " << methods[h]
                                       << "\n  nominal:          " << swaption->underlying()->nominal()
                                       << "\n  npv:              " << value << "\n  calculated delta: " << delta
                                       << "\n  expected delta:   " << approxDelta);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSwaptionDeltaInBlackModel)
{

    BOOST_TEST_MESSAGE("Testing swaption delta in Black model...");

    checkSwaptionDelta<BlackSwaptionEngine>(false);
}

BOOST_AUTO_TEST_CASE(testSwaptionDeltaInBachelierModel)
{

    BOOST_TEST_MESSAGE("Testing swaption delta in Bachelier model...");

    checkSwaptionDelta<BachelierSwaptionEngine>(true);
}

BOOST_AUTO_TEST_CASE(testEnginesRefuseExercisesTheyDontPrice)
{
    BOOST_TEST_MESSAGE("Testing that swaption engines refuse the exercises that they don't price...");

    // Three engines took an American exercise, whose dates are its first and its last, for a Bermudan one on the two.
    // Two others took any exercise for a European one (#819).
    const CommonVars vars;
    const Handle<YieldTermStructure> curve = vars.termStructure;
    const DayCounter dayCounter = vars.index->dayCounter();
    const ext::shared_ptr<VanillaSwap> swap = MakeVanillaSwap(4 * Years, vars.index, 0.05)
                                                  .withType(Swap::Receiver)
                                                  .withEffectiveDate(vars.calendar.advance(vars.settlement, 1 * Years))
                                                  .withNominal(vars.nominal);
    const Schedule& schedule = swap->floatingSchedule();
    // pays half the index and 2.5 %, and receives the index
    const auto floatFloatSwap =
        ext::make_shared<FloatFloatSwap>(Swap::Payer, vars.nominal, vars.nominal, schedule, vars.index, dayCounter,
                                         schedule, vars.index, dayCounter, false, false, 0.5, 0.025);

    std::vector<Date> dates;
    for (Size i : {0, 2, 4, 6})
        dates.push_back(vars.index->fixingDate(schedule.date(i)));
    const ext::shared_ptr<Exercise> european = ext::make_shared<EuropeanExercise>(dates.front());
    const ext::shared_ptr<Exercise> bermudan = ext::make_shared<BermudanExercise>(dates);
    const ext::shared_ptr<Exercise> american = ext::make_shared<AmericanExercise>(dates.front(), dates.back());

    const auto gsr = ext::make_shared<Gsr>(curve, std::vector<Date>(), std::vector<Real>{0.01}, 0.03, 60.0);
    const auto g2 = ext::make_shared<G2>(curve, 0.03, 0.007, 0.1, 0.004, -0.5);
    const auto process = ext::make_shared<LiborForwardModelProcess>(10, vars.index);
    const auto marketModel = ext::make_shared<LiborForwardModel>(
        process,
        ext::make_shared<LmLinearExponentialVolatilityModel>(process->fixingTimes(), 0.291, 1.483, 0.116, 0.00001),
        ext::make_shared<LmExponentialCorrelationModel>(10, 0.5));

    const auto value = [](Option&& swaption, const ext::shared_ptr<PricingEngine>& engine)
    {
        swaption.setPricingEngine(engine);
        return swaption.NPV();
    };
    const auto check = [&](const std::string& name, const auto& priced, bool pricesBermudan)
    {
        BOOST_TEST_CONTEXT(name)
        {
            const Real expected = priced(european);
            BOOST_CHECK_GT(expected, 0.0);
            if (pricesBermudan)
                BOOST_CHECK_GT(priced(bermudan), 1.01 * expected);
            else
                BOOST_CHECK_EXCEPTION(priced(bermudan), Error, ExpectedErrorMessage("not a European option"));
            BOOST_CHECK_EXCEPTION(
                priced(american), Error,
                ExpectedErrorMessage(pricesBermudan ? "American exercise isn't supported" : "not a European option"));
        }
    };

    check(
        "Gaussian1dSwaptionEngine", [&](const ext::shared_ptr<Exercise>& exercise)
        { return value(Swaption(swap, exercise), ext::make_shared<Gaussian1dSwaptionEngine>(gsr)); }, true);
    check(
        "Gaussian1dNonstandardSwaptionEngine",
        [&](const ext::shared_ptr<Exercise>& exercise)
        {
            return value(NonstandardSwaption(Swaption(swap, exercise)),
                         ext::make_shared<Gaussian1dNonstandardSwaptionEngine>(gsr));
        },
        true);
    check(
        "Gaussian1dFloatFloatSwaptionEngine",
        [&](const ext::shared_ptr<Exercise>& exercise)
        {
            return value(FloatFloatSwaption(floatFloatSwap, exercise),
                         ext::make_shared<Gaussian1dFloatFloatSwaptionEngine>(gsr));
        },
        true);
    check(
        "G2SwaptionEngine", [&](const ext::shared_ptr<Exercise>& exercise)
        { return value(Swaption(swap, exercise), ext::make_shared<G2SwaptionEngine>(g2, 6.0, 32)); }, false);
    check(
        "LfmSwaptionEngine", [&](const ext::shared_ptr<Exercise>& exercise)
        { return value(Swaption(swap, exercise), ext::make_shared<LfmSwaptionEngine>(marketModel, curve)); }, false);
}

BOOST_AUTO_TEST_CASE(testMakeSwaptionWithExerciseCalendar)
{

    BOOST_TEST_MESSAGE("Testing MakeSwaption with exercise calendar override...");

    // Use a specific date where TARGET and US Settlement diverge:
    // 1Y advance from Oct 9, 2015 gives Oct 10, 2016 (TARGET)
    // vs Oct 11, 2016 (US), because Oct 10 is Columbus Day.
    Date today(9, October, 2015);
    Settings::instance().evaluationDate() = today;
    RelinkableHandle<YieldTermStructure> termStructure;
    termStructure.linkTo(flatRate(today, 0.05, Actual365Fixed()));

    auto swapIndex = ext::make_shared<EuriborSwapIsdaFixA>(5 * Years, termStructure);
    Calendar targetCalendar = swapIndex->fixingCalendar();
    Calendar usCalendar = UnitedStates(UnitedStates::Settlement);

    // Default uses swap index's fixing calendar (TARGET)
    Swaption defaultSwaption = MakeSwaption(swapIndex, 1 * Years, 0.05);
    Date defaultExercise = defaultSwaption.exercise()->dates().front();

    Date expected = targetCalendar.advance(targetCalendar.adjust(today), 1 * Years, ModifiedFollowing);
    BOOST_CHECK_EQUAL(defaultExercise, expected);

    // With custom calendar, exercise date differs
    Swaption customSwaption = MakeSwaption(swapIndex, 1 * Years, 0.05).withExerciseCalendar(usCalendar);
    Date customExercise = customSwaption.exercise()->dates().front();

    Date expectedCustom = usCalendar.advance(usCalendar.adjust(today), 1 * Years, ModifiedFollowing);
    BOOST_CHECK_EQUAL(customExercise, expectedCustom);
    BOOST_CHECK_NE(customExercise, defaultExercise);

    // Explicit withExerciseDate takes precedence over calendar
    Date explicitDate = targetCalendar.advance(today, 6 * Months);
    Date fixingDate = targetCalendar.advance(today, 1 * Years);
    Swaption explicitSwaption =
        MakeSwaption(swapIndex, fixingDate, 0.05).withExerciseCalendar(usCalendar).withExerciseDate(explicitDate);
    BOOST_CHECK_EQUAL(explicitSwaption.exercise()->dates().front(), explicitDate);
}

BOOST_AUTO_TEST_CASE(testMakeSwaptionNominalFromFixingDate)
{
    BOOST_TEST_MESSAGE("Testing the nominal of a swaption made from a fixing date...");

    const Date today(9, October, 2015);
    Settings::instance().evaluationDate() = today;
    Handle<YieldTermStructure> curve(flatRate(today, 0.05, Actual365Fixed()));
    auto index = ext::make_shared<EuriborSwapIsdaFixA>(10 * Years, curve);

    ext::shared_ptr<Swaption> byDefault = MakeSwaption(index, Date(9, October, 2020), 0.03);
    BOOST_CHECK_EQUAL(byDefault->underlying()->nominal(), 1.0);

    ext::shared_ptr<Swaption> given = MakeSwaption(index, Date(9, October, 2020), 0.03).withNominal(100.0);
    BOOST_CHECK_EQUAL(given->underlying()->nominal(), 100.0);
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
