/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2020 StatPro Italia srl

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
#include <ql/cashflows/couponpricer.hpp>
#include <ql/cashflows/iborcoupon.hpp>
#include <ql/currencies/america.hpp>
#include <ql/currencies/europe.hpp>
#include <ql/experimental/coupons/proxyibor.hpp>
#include <ql/indexes/bmaindex.hpp>
#include <ql/indexes/fallbackiborindex.hpp>
#include <ql/indexes/ibor/bbsw.hpp>
#include <ql/indexes/ibor/cdi.hpp>
#include <ql/indexes/ibor/custom.hpp>
#include <ql/indexes/ibor/euribor.hpp>
#include <ql/indexes/ibor/sofr.hpp>
#include <ql/indexes/ibor/usdlibor.hpp>
#include <ql/instruments/swap.hpp>
#include <ql/pricingengines/swap/discountingswapengine.hpp>
#include <ql/quotes/lastfixingquote.hpp>
#include <ql/quotes/simplequote.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/time/calendars/australia.hpp>
#include <ql/time/calendars/bespokecalendar.hpp>
#include <ql/time/calendars/brazil.hpp>
#include <ql/time/calendars/target.hpp>
#include <ql/time/calendars/unitedkingdom.hpp>
#include <ql/time/calendars/unitedstates.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/schedule.hpp>
#include <ql/utilities/dataformatters.hpp>
#include <boost/algorithm/string/case_conv.hpp>
#include <algorithm>
#include <barrier>
#include <string>
#include <thread>
#include <vector>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(IndexTests)

BOOST_AUTO_TEST_CASE(testFixingObservability)
{
    BOOST_TEST_MESSAGE("Testing observability of index fixings...");

    ext::shared_ptr<InterestRateIndex> i1 = ext::make_shared<Euribor6M>();
    ext::shared_ptr<InterestRateIndex> i2 = ext::make_shared<BMAIndex>();

    Flag f1;
    f1.registerWith(i1);
    f1.lower();

    Flag f2;
    f2.registerWith(i2);
    f2.lower();

    Date today = Date::todaysDate();

    ext::shared_ptr<Index> euribor = ext::make_shared<Euribor6M>();

    Date d1 = today;
    while (!euribor->isValidFixingDate(d1))
        d1++;

    euribor->addFixing(d1, -0.003);
    if (!f1.isUp())
        BOOST_FAIL("Observer was not notified of added Euribor fixing");

    ext::shared_ptr<Index> bma = ext::make_shared<BMAIndex>();

    Date d2 = today;
    while (!bma->isValidFixingDate(d2))
        d2++;

    bma->addFixing(d2, 0.01);
    if (!f2.isUp())
        BOOST_FAIL("Observer was not notified of added BMA fixing");
}

BOOST_AUTO_TEST_CASE(testFixingHasHistoricalFixing)
{
    BOOST_TEST_MESSAGE("Testing if index has historical fixings...");

    auto testCase = [](const std::string& indexName, const bool& expected, const bool& testResult)
    {
        if (expected != testResult)
        {
            BOOST_FAIL("Historical fixing " << (testResult ? "" : "not ") << "found for " << indexName << ".");
        }
    };

    std::string name;
    auto fixingFound = true;
    auto fixingNotFound = false;

    auto euribor3M = ext::make_shared<Euribor3M>();
    auto euribor6M = ext::make_shared<Euribor6M>();
    auto euribor6M_a = ext::make_shared<Euribor6M>();

    Date today = Settings::instance().evaluationDate();
    while (!euribor6M->isValidFixingDate(today))
        today--;

    euribor6M->addFixing(today, 0.01);

    name = euribor3M->name();
    testCase(name, fixingNotFound, euribor3M->hasHistoricalFixing(today));

    name = euribor6M->name();
    testCase(name, fixingFound, euribor6M->hasHistoricalFixing(today));
    testCase(name, fixingFound, euribor6M_a->hasHistoricalFixing(today));

    IndexManager::instance().clearHistories();

    name = euribor3M->name();
    testCase(name, fixingNotFound, euribor3M->hasHistoricalFixing(today));

    name = euribor6M->name();
    testCase(name, fixingNotFound, euribor6M->hasHistoricalFixing(today));
    testCase(name, fixingNotFound, euribor6M_a->hasHistoricalFixing(today));
}

BOOST_AUTO_TEST_CASE(testFixingLookupsStoreNothing)
{
    BOOST_TEST_MESSAGE("Testing that looking up fixings stores nothing...");

    // The repository of fixings is read while pricing, so a lookup that writes
    // races with every thread sharing it (#86).  It also changes what later
    // readers see: the quote below relies on the last date being a real fixing.
    const Date today(15, June, 2026);
    Settings::instance().evaluationDate() = today;
    const Date lastFixing(12, June, 2026);
    const Date saturday(13, June, 2026);

    const auto& manager = IndexManager::instance();
    const std::vector<std::string> before = manager.histories();
    auto index = ext::make_shared<Euribor3M>();

    // A name with no history stays without one.
    BOOST_CHECK(index->timeSeries().empty());
    BOOST_CHECK(!index->hasHistoricalFixing(today));
    BOOST_CHECK(index->pastFixing(today) == Null<Real>());
    BOOST_CHECK(manager.histories() == before);

    // A history doesn't gain the dates looked up in it.
    index->addFixing(lastFixing, 0.01);
    BOOST_CHECK(!index->hasHistoricalFixing(today));
    BOOST_CHECK(index->pastFixing(today) == Null<Real>());
    BOOST_CHECK_EQUAL(index->timeSeries().size(), 1U);
    BOOST_CHECK_EQUAL(index->timeSeries().lastDate(), lastFixing);

    LastFixingQuote quote(index);
    BOOST_CHECK_EQUAL(quote.referenceDate(), lastFixing);
    BOOST_CHECK_EQUAL(quote.value(), 0.01);

    // A rejected fixing leaves no entry either.
    BOOST_CHECK_THROW(index->addFixing(saturday, 0.02), Error);
    BOOST_CHECK_EQUAL(index->timeSeries().size(), 1U);
    BOOST_CHECK_EQUAL(index->timeSeries().lastDate(), lastFixing);
}

BOOST_AUTO_TEST_CASE(testNotifiersFromSeveralThreads, *boost::unit_test::label("threads"))
{
    BOOST_TEST_MESSAGE("Testing index notifiers asked for from several threads...");

    struct Probe : Index
    {
        explicit Probe(std::string name) : name_(std::move(name)) {}
        std::string name() const override { return name_; }
        Calendar fixingCalendar() const override { return TARGET(); }
        bool isValidFixingDate(const Date&) const override { return true; }
        Real fixing(const Date&, bool) const override { return Null<Real>(); }
        using Index::notifier;
        std::string name_;
    };

    // Index constructors ask for notifiers, so threads building indexes share
    // the map holding them.  In each round the threads ask for one new name at
    // the same moment.  Without a lock two of them can miss it and each insert
    // one, and an index holding the loser never hears of a fixing (#123).
    constexpr Size nThreads = 8, nRounds = 2000;
    std::vector<std::vector<ext::shared_ptr<Observable>>> seen(nThreads);
    std::barrier<> start(nThreads);
    std::vector<std::thread> threads;
    for (Size i = 0; i < nThreads; ++i)
        threads.emplace_back(
            [&start, &out = seen[i]]
            {
                out.reserve(nRounds);
                for (Size round = 0; round < nRounds; ++round)
                {
                    const Probe probe("notifier probe " + std::to_string(round));
                    start.arrive_and_wait();
                    out.push_back(probe.notifier());
                }
            });
    for (auto& t : threads)
        t.join();

    Size roundsWithSeveralNotifiers = 0;
    for (Size round = 0; round < nRounds; ++round)
        if (!std::all_of(seen.begin(), seen.end(), [&](const auto& out) { return out[round] == seen[0][round]; }))
            ++roundsWithSeveralNotifiers;

#ifdef QL_ENABLE_SESSIONS
    // Each thread has a manager of its own, so nothing is shared to begin with.
    BOOST_CHECK_EQUAL(roundsWithSeveralNotifiers, nRounds);
#else
    BOOST_CHECK_EQUAL(roundsWithSeveralNotifiers, 0U);
#endif
}

BOOST_AUTO_TEST_CASE(testFixingsNotifyWhateverTheNamesCase)
{
    BOOST_TEST_MESSAGE("Testing that fixings notify indexes named in another case...");

    const Date lastFixing(12, June, 2026);
    Settings::instance().evaluationDate() = Date(15, June, 2026);
    auto makeIndex = [](const std::string& family)
    {
        return ext::make_shared<IborIndex>(family, 3 * Months, 2, USDCurrency(), TARGET(), ModifiedFollowing, false,
                                           Actual360());
    };
    auto lowerCase = makeIndex("notifier probe");
    auto upperCase = makeIndex("NOTIFIER PROBE");

    // Fixings are stored whatever the case of the name, so each index reads
    // the other's, and its observers have to hear about them too (#123).
    Flag flag;
    flag.registerWith(lowerCase);
    upperCase->addFixing(lastFixing, 0.01);
    BOOST_CHECK(lowerCase->hasHistoricalFixing(lastFixing));
    BOOST_CHECK(flag.isUp());
}

BOOST_AUTO_TEST_CASE(testFixingsSharedOnlyByNamesEqualButForCase)
{
    BOOST_TEST_MESSAGE("Testing that only names equal but for case share fixings...");

    struct Named : Index
    {
        explicit Named(std::string name) : name_(std::move(name)) {}
        std::string name() const override { return name_; }
        Calendar fixingCalendar() const override { return TARGET(); }
        bool isValidFixingDate(const Date&) const override { return true; }
        Real fixing(const Date&, bool) const override { return Null<Real>(); }
        std::string name_;
    };

    // The names differ in case, in one character, or in length, one being the
    // other's start, and '_' falls between the upper-case letters and the
    // lower-case ones, so comparing them unconverted orders them otherwise.
    // Each name stores a fixing on a date of its own, all in one repository,
    // and each name has to see the fixings of the names equal to it but for
    // case, and only those. The repository keeps the first of the names equal
    // but for case, and lists the names it keeps by their upper-case forms,
    // compared character by character, a name before the longer ones it
    // starts (#89).
    const std::vector<std::string> names = {"probe", "PROBE", "Probe",  "probe_", "probeA", "probea",
                                            "proba", "prob",  "probe ", "PROBF",  "_probe", "Aprobe"};
    const Date first(1, June, 2026);
    for (Size i = 0; i < names.size(); ++i)
        Named(names[i]).addFixing(first + Integer(i), 0.01, true);

    for (const auto& read : names)
    {
        const Named index(read);
        for (Size i = 0; i < names.size(); ++i)
        {
            const bool shared = boost::algorithm::to_upper_copy(read) == boost::algorithm::to_upper_copy(names[i]);
            BOOST_CHECK_MESSAGE(index.hasHistoricalFixing(first + Integer(i)) == shared,
                                "\"" << read << "\" " << (shared ? "doesn't see" : "sees") << " the fixing stored as \""
                                     << names[i] << "\"");
        }
    }

    const std::vector<std::string> listed = {"Aprobe", "prob",   "proba", "probe", "probe ",
                                             "probeA", "probe_", "PROBF", "_probe"};
    const std::vector<std::string> histories = IndexManager::instance().histories();
    BOOST_CHECK_EQUAL_COLLECTIONS(histories.begin(), histories.end(), listed.begin(), listed.end());
}

BOOST_AUTO_TEST_CASE(testObserverOfFixingsBuildingAnIndex)
{
    BOOST_TEST_MESSAGE("Testing an observer of fixings that builds an index...");

    // It asks for a notifier while the fixing's notifier is notifying, so a
    // lock held across the notification would hang here (#123).
    struct Builder : Observer
    {
        bool built = false;
        void update() override
        {
            const Euribor6M index;
            built = true;
        }
    };

    Settings::instance().evaluationDate() = Date(15, June, 2026);
    auto euribor = ext::make_shared<Euribor3M>();
    Builder builder;
    builder.registerWith(euribor);
    euribor->addFixing(Date(12, June, 2026), 0.01);
    BOOST_CHECK(builder.built);
}

BOOST_AUTO_TEST_CASE(testTenorNormalization)
{
    BOOST_TEST_MESSAGE("Testing that interest-rate index tenor is normalized correctly...");

    auto i12m = IborIndex("foo", 12 * Months, 2, Currency(), TARGET(), Following, false, Actual360());
    auto i1y = IborIndex("foo", 1 * Years, 2, Currency(), TARGET(), Following, false, Actual360());

    if (i12m.name() != i1y.name())
        BOOST_ERROR("12M index and 1Y index yield different names");


    auto i6d = IborIndex("foo", 6 * Days, 2, Currency(), TARGET(), Following, false, Actual360());
    auto i7d = IborIndex("foo", 7 * Days, 2, Currency(), TARGET(), Following, false, Actual360());

    Date testDate(28, April, 2023);
    Date maturity6d = i6d.maturityDate(testDate);
    Date maturity7d = i7d.maturityDate(testDate);

    if (maturity6d >= maturity7d)
    {
        BOOST_ERROR("inconsistent maturity dates and tenors" << "\n  maturity date for 6-days index: " << maturity6d
                                                             << "\n  maturity date for 7-days index: " << maturity7d);
    }
}

BOOST_AUTO_TEST_CASE(testCustomIborIndex)
{
    BOOST_TEST_MESSAGE("Testing CustomIborIndex...");

    auto fixCal = BespokeCalendar("Fixings");
    fixCal.addHoliday(Date(8, January, 2025));

    auto valCal = BespokeCalendar("Value");
    valCal.addHoliday(Date(21, January, 2025));

    auto matCal = BespokeCalendar("Maturity");
    matCal.addHoliday(Date(7, January, 2025));
    matCal.addHoliday(Date(15, January, 2025));
    matCal.addHoliday(Date(23, April, 2025));
    matCal.addHoliday(Date(30, April, 2025));

    auto ibor = CustomIborIndex("Custom Ibor", 3 * Months, 2, Currency(), fixCal, valCal,
                                matCal, // NOLINT(cppcoreguidelines-slicing)
                                ModifiedFollowing, true, Actual360());
    auto iborClone = ibor.clone(Handle<YieldTermStructure>());

    for (IborIndex* index : {static_cast<IborIndex*>(&ibor), iborClone.get()})
    {
        auto* as_custom = dynamic_cast<CustomIborIndex*>(index);
        BOOST_CHECK_EQUAL(index->fixingCalendar(), fixCal);
        BOOST_CHECK_EQUAL(as_custom->valueCalendar(), valCal);
        BOOST_CHECK_EQUAL(as_custom->maturityCalendar(), matCal);

        BOOST_CHECK_EXCEPTION(index->valueDate(Date(8, January, 2025)), Error,
                              ExpectedErrorMessage("Fixing date January 8th, 2025 is not valid"));

        BOOST_CHECK_EQUAL(index->valueDate(Date(7, January, 2025)), Date(9, January, 2025));
        BOOST_CHECK_EQUAL(index->valueDate(Date(13, January, 2025)), Date(16, January, 2025));
        BOOST_CHECK_EQUAL(index->valueDate(Date(20, January, 2025)), Date(23, January, 2025));

        BOOST_CHECK_EQUAL(index->fixingDate(Date(23, January, 2025)), Date(20, January, 2025));
        BOOST_CHECK_EQUAL(index->fixingDate(Date(16, January, 2025)), Date(14, January, 2025));
        BOOST_CHECK_EQUAL(index->fixingDate(Date(10, January, 2025)), Date(7, January, 2025));

        BOOST_CHECK_EQUAL(index->maturityDate(Date(23, January, 2025)), Date(24, April, 2025));
        BOOST_CHECK_EQUAL(index->maturityDate(Date(30, January, 2025)), Date(29, April, 2025));
        BOOST_CHECK_EQUAL(index->maturityDate(Date(28, February, 2025)), Date(31, May, 2025));
    }
}

BOOST_AUTO_TEST_CASE(testCdiIndex)
{
    BOOST_TEST_MESSAGE("Testing Brazil CDI forecastFixing...");
    Date today = Settings::instance().evaluationDate();
    auto flatRate = ext::make_shared<SimpleQuote>(0.05);
    Handle<YieldTermStructure> ts(ext::make_shared<FlatForward>(today, Handle<Quote>(flatRate), Business252()));


    auto cdi = ext::make_shared<Cdi>(ts);
    auto testFixingDate = Brazil(Brazil::Settlement).advance(today, Period(1, Months));
    auto forecast = cdi->forecastFixing(testFixingDate);

    DiscountFactor discountStart = ts->discount(testFixingDate);
    DiscountFactor discountEnd = ts->discount(Brazil(Brazil::Settlement).advance(testFixingDate, Period(1, Days)));

    auto approx = pow(discountStart / discountEnd, 252.0) - 1.0;
    QL_ASSERT(std::fabs(0.05127 - forecast) < 1e-5, "discrepancy in fixing forecast computation\n");
    QL_ASSERT(std::fabs(approx - forecast) < 1e-6, "discrepancy in fixing forecast computation with approximation\n");
}

BOOST_AUTO_TEST_CASE(testCdiCouponsReplicateTheCurve)
{
    BOOST_TEST_MESSAGE("Testing that par coupons on Cdi replicate the curve...");

    // Cdi's fixings compound while an IborCoupon accrues simply, so the coupon
    // has to forecast the simple rate, not what fixing() returns (#125).
    const Date today(15, June, 2026);
    Settings::instance().evaluationDate() = today;
    const Handle<YieldTermStructure> curve(ext::make_shared<FlatForward>(today, 0.12, Business252()));
    const auto cdi = ext::make_shared<Cdi>(curve);
    const auto pricer =
        ext::make_shared<BlackIborCouponPricer>(Handle<OptionletVolatilityStructure>(), BlackIborCouponPricer::Black76,
                                                Handle<Quote>(ext::make_shared<SimpleQuote>(1.0)), false);

    const Date start(15, December, 2026);
    for (const Period& period : {1 * Days, 6 * Months, 5 * Years})
    {
        const Date end = cdi->fixingCalendar().advance(start, period);
        IborCoupon coupon(end, 1.0, start, end, 0, cdi);
        coupon.setPricer(pricer);
        BOOST_CHECK_SMALL(coupon.amount() - (curve->discount(start) / curve->discount(end) - 1.0), 1.0e-12);
    }
}

BOOST_AUTO_TEST_CASE(testClonesOfCdiAndProxyIbor)
{
    BOOST_TEST_MESSAGE("Testing that clones of the CDI and of a ProxyIbor forecast as the index does...");

    // the rate helpers clone their index onto the curve that they build (#841)
    const Date today(15, June, 2026);
    Settings::instance().evaluationDate() = today;
    const auto flat = [&](Rate r)
    { return Handle<YieldTermStructure>(ext::make_shared<FlatForward>(today, r, Business252(), Compounded, Annual)); };
    const Handle<YieldTermStructure> another = flat(0.13);
    const std::vector<Period> periods = {1 * Days, 1 * Months, 1 * Years, 10 * Years};

    const auto cdiClone = Cdi(flat(0.04)).clone(another);
    const Cdi cdi(another);
    BOOST_CHECK_MESSAGE(ext::dynamic_pointer_cast<Cdi>(cdiClone) != nullptr, "the clone isn't a Cdi");
    for (const Period& period : periods)
    {
        const Date d = cdi.fixingCalendar().advance(today, period);
        BOOST_CHECK_MESSAGE(cdiClone->fixing(d) == cdi.fixing(d) && std::fabs(cdiClone->fixing(d) - 0.13) < 1.0e-12,
                            "the CDI of " << d << ": " << cdiClone->fixing(d) << " from the clone, " << cdi.fixing(d)
                                          << " from the index");
    }

    const auto quote = [](Real x) { return Handle<Quote>(ext::make_shared<SimpleQuote>(x)); };
    const auto proxyClone = ProxyIbor("proxy", 6 * Months, 2, EURCurrency(), TARGET(), ModifiedFollowing, true,
                                      Actual360(), quote(0.7), ext::make_shared<Euribor6M>(flat(0.04)), quote(1.1))
                                .clone(another);
    const Euribor6M euribor(another);
    for (const Period& period : periods)
    {
        const Date d = TARGET().advance(today, period);
        const Rate expected = 0.7 * euribor.fixing(d) * 1.1;
        BOOST_CHECK_MESSAGE(proxyClone->fixing(d) == expected, "the proxy's fixing of "
                                                                   << d << ": " << proxyClone->fixing(d)
                                                                   << " from the clone instead of " << expected);
    }
}

BOOST_AUTO_TEST_CASE(testBbswDates)
{
    BOOST_TEST_MESSAGE("Testing the dates of the Australian bank bill swap rate against its conventions...");

    // "the same calendar date in the corresponding maturity month", then modified following (#841)
    const Calendar calendar = Australia();
    for (Integer months = 1; months <= 6; ++months)
    {
        const Bbsw index(months * Months);
        Size different = 0;
        for (Date d(1, January, 2026); d <= Date(31, December, 2030); ++d)
            if (calendar.isBusinessDay(d) &&
                index.maturityDate(d) != calendar.adjust(d + months * Months, ModifiedFollowing))
                ++different;
        BOOST_CHECK_MESSAGE(different == 0, months << " months: " << different
                                                   << " business days from 2026 to 2030 with another maturity");
    }

    // over a month's middle on a Sunday, and from the last business day of February
    BOOST_CHECK_EQUAL(Bbsw6M().maturityDate(Date(15, February, 2027)), Date(16, August, 2027));
    BOOST_CHECK_EQUAL(Bbsw6M().maturityDate(Date(26, February, 2027)), Date(26, August, 2027));
}

BOOST_AUTO_TEST_CASE(testFallbackIborIndex)
{
    BOOST_TEST_MESSAGE("Testing FallbackIborIndex pre- and post-cessation behavior...");

    // Build a 3% flat curve for the legacy and a 2.5% flat curve for the RFR.
    Date today(15, April, 2023);
    Settings::instance().evaluationDate() = today;
    DayCounter dc = Actual360();

    auto legacyQuote = ext::make_shared<SimpleQuote>(0.03);
    Handle<YieldTermStructure> legacyCurve(ext::make_shared<FlatForward>(today, Handle<Quote>(legacyQuote), dc));
    auto rfrQuote = ext::make_shared<SimpleQuote>(0.025);
    Handle<YieldTermStructure> rfrCurve(ext::make_shared<FlatForward>(today, Handle<Quote>(rfrQuote), dc));

    auto usdLibor = ext::make_shared<USDLibor>(3 * Months, legacyCurve);
    auto sofr = ext::make_shared<Sofr>(rfrCurve);
    Date cessation(30, June, 2023);
    Spread isdaSpread = 0.0026161; // indicative ISDA USD 3M → SOFR spread

    auto fallback = ext::make_shared<FallbackIborIndex>(usdLibor, sofr, cessation, isdaSpread);

    // Pre-cessation: fallback must match the legacy USDLibor forecast exactly.
    Date preCess(15, May, 2023);
    Rate legacyRate = usdLibor->forecastFixing(preCess);
    Rate fallbackPre = fallback->forecastFixing(preCess);
    BOOST_CHECK_MESSAGE(std::fabs(legacyRate - fallbackPre) < 1e-12,
                        "Pre-cessation: fallback rate " << fallbackPre << " does not match legacy " << legacyRate);

    // Post-cessation: the fallback rate should equal the compounded SOFR
    // over the 3M period plus the spread adjustment. For a flat 2.5% SOFR
    // curve the compounded rate is approximately 2.5% (simply-compounded
    // over 3M), so fallback ≈ 0.025 + 0.0026161 = 0.0276161.
    Date postCess(15, August, 2023);
    Rate fallbackPost = fallback->forecastFixing(postCess);
    BOOST_CHECK_MESSAGE(fallbackPost > 0.025, "Post-cessation fallback "
                                                  << fallbackPost
                                                  << " should exceed the raw SOFR rate 0.025 after adding the spread");
    BOOST_CHECK_MESSAGE(std::fabs(fallbackPost - (0.025 + isdaSpread)) < 5e-4,
                        "Post-cessation fallback " << fallbackPost << " differs from expected " << (0.025 + isdaSpread)
                                                   << " by more than 5 bps");

    // Inspectors.
    BOOST_CHECK_EQUAL(fallback->cessationDate(), cessation);
    BOOST_CHECK_CLOSE(fallback->spreadAdjustment(), isdaSpread, 1e-12);
    BOOST_CHECK(fallback->legacyIndex());
    BOOST_CHECK(fallback->rfrIndex());

    // Missing-RFR-curve guard.
    auto orphanSofr = ext::make_shared<Sofr>();
    auto fallbackNoCurve = ext::make_shared<FallbackIborIndex>(usdLibor, orphanSofr, cessation, isdaSpread);
    BOOST_CHECK_EXCEPTION(fallbackNoCurve->forecastFixing(postCess), Error,
                          ExpectedErrorMessage("no forwarding term structure"));

    // Published pre-cessation fixings: fixing() on a *past* date with
    // a recorded fixing must return the published value, not a
    // re-forecast. IborIndex::fixing(d) consults the fixing history
    // when d <= today (as IndexManager-stored fixings). This pins the
    // contract: FallbackIborIndex inherits the IborIndex behavior and
    // must not silently re-forecast historically-fixed dates.
    Date histFixing = usdLibor->fixingCalendar().adjust(today - 5);
    Rate publishedRate = 0.03125;
    usdLibor->addFixing(histFixing, publishedRate, /*forceOverwrite*/ true);
    BOOST_CHECK_CLOSE(usdLibor->fixing(histFixing), publishedRate, 1e-12);
    IndexManager::instance().clearHistories();
}

BOOST_AUTO_TEST_CASE(testFallbackIborIndexDates)
{
    BOOST_TEST_MESSAGE("Testing that a FallbackIborIndex uses the dates of the index it wraps...");

    // Libor avoids its financial centre's holidays as well as its fixing
    // calendar's, and CustomIborIndex has a calendar for each date (#126).
    const Date today(15, June, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual360();
    const Handle<YieldTermStructure> rfrCurve(ext::make_shared<FlatForward>(today, 0.03, dc));
    const auto sofr = ext::make_shared<Sofr>(rfrCurve);

    const std::vector<ext::shared_ptr<IborIndex>> legacyIndexes = {
        ext::make_shared<USDLibor>(3 * Months),
        ext::make_shared<CustomIborIndex>(
            "Custom", 3 * Months, 2, USDCurrency(), UnitedKingdom(UnitedKingdom::Exchange),
            UnitedStates(UnitedStates::GovernmentBond), TARGET(), ModifiedFollowing, true, dc)};

    for (const auto& legacy : legacyIndexes)
    {
        const auto fallback = ext::make_shared<FallbackIborIndex>(legacy, sofr, today, 0.0);
        Size differFromFixingCalendar = 0;
        for (Date d = today + 1; d < today + 365; ++d)
        {
            if (!legacy->isValidFixingDate(d))
                continue;
            const Date value = legacy->valueDate(d);
            const Date maturity = legacy->maturityDate(value);
            BOOST_CHECK_EQUAL(fallback->valueDate(d), value);
            BOOST_CHECK_EQUAL(fallback->maturityDate(value), maturity);
            BOOST_CHECK_EQUAL(fallback->fixingDate(value), legacy->fixingDate(value));
            const Rate expected =
                (rfrCurve->discount(value) / rfrCurve->discount(maturity) - 1.0) / dc.yearFraction(value, maturity);
            BOOST_CHECK_SMALL(fallback->fixing(d) - expected, 1.0e-12);
            if (value != legacy->fixingCalendar().advance(d, legacy->fixingDays(), Days))
                ++differFromFixingCalendar;
        }
        // Without such dates this would show nothing.
        BOOST_REQUIRE(differFromFixingCalendar > 0);
    }
}

BOOST_AUTO_TEST_CASE(testFallbackIborIndexInCoupons)
{
    BOOST_TEST_MESSAGE("Testing that coupons on a FallbackIborIndex reach the fallback...");

    // IborCoupon doesn't call forecastFixing(const Date&), so coupons on this
    // index used to read the legacy curve with no spread, after cessation too,
    // and so did the legs, swaps and bonds built from them (#84).
    const Date today(15, June, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dc = Actual360();
    const Handle<YieldTermStructure> legacyCurve(ext::make_shared<FlatForward>(today, 0.05, dc));
    const Handle<YieldTermStructure> rfrCurve(ext::make_shared<FlatForward>(today, 0.03, dc));
    const Spread spread = 0.0026161;
    // The second coupon fixes on this date, on which the fallback applies.
    const Date cessation(11, June, 2027);
    auto fallback = ext::make_shared<FallbackIborIndex>(ext::make_shared<USDLibor>(3 * Months, legacyCurve),
                                                        ext::make_shared<Sofr>(rfrCurve), cessation, spread);

    // Semiannual on a 3-month index, so a par coupon's estimation period isn't
    // the index's tenor, while an indexed coupon's is.
    const Schedule schedule = MakeSchedule()
                                  .from(Date(15, December, 2026))
                                  .to(Date(15, December, 2028))
                                  .withFrequency(Semiannual)
                                  .withCalendar(fallback->fixingCalendar())
                                  .withConvention(fallback->businessDayConvention());

    for (bool indexed : {false, true})
    {
        const Leg leg = IborLeg(schedule, fallback).withNotionals(100.0).withIndexedCoupons(indexed);
        BOOST_REQUIRE(ext::dynamic_pointer_cast<IborCoupon>(leg.at(0))->fixingDate() < cessation);
        BOOST_REQUIRE(ext::dynamic_pointer_cast<IborCoupon>(leg.at(1))->fixingDate() == cessation);

        Real expectedNpv = 0.0;
        for (const auto& cashFlow : leg)
        {
            const auto coupon = ext::dynamic_pointer_cast<IborCoupon>(cashFlow);
            BOOST_REQUIRE(coupon);
            BOOST_REQUIRE(indexed == (coupon->fixingEndDate() == fallback->maturityDate(coupon->fixingValueDate())));

            const bool ceased = coupon->fixingDate() >= cessation;
            const Handle<YieldTermStructure>& curve = ceased ? rfrCurve : legacyCurve;
            const Rate expected =
                (curve->discount(coupon->fixingValueDate()) / curve->discount(coupon->fixingEndDate()) - 1.0) /
                    coupon->spanningTime() +
                (ceased ? spread : 0.0);
            BOOST_CHECK_SMALL(coupon->indexFixing() - expected, 1.0e-12);
            BOOST_CHECK_SMALL(coupon->rate() - expected, 1.0e-12);
            if (indexed)
                BOOST_CHECK_SMALL(coupon->indexFixing() - fallback->fixing(coupon->fixingDate()), 1.0e-12);
            expectedNpv += 100.0 * expected * coupon->accrualPeriod() * rfrCurve->discount(coupon->date());
        }

        Swap swap(Leg(), leg);
        swap.setPricingEngine(ext::make_shared<DiscountingSwapEngine>(rfrCurve));
        BOOST_CHECK_SMALL(swap.legNPV(1) - expectedNpv, 1.0e-8);
    }
}

BOOST_AUTO_TEST_CASE(testProxyIborInCoupons)
{
    BOOST_TEST_MESSAGE("Testing coupons on a ProxyIbor...");

    // It has no curve of its own, so a coupon on it used to throw (#125).
    const Date today(15, June, 2026);
    Settings::instance().evaluationDate() = today;
    const Handle<YieldTermStructure> curve(ext::make_shared<FlatForward>(today, 0.05, Actual360()));
    const auto gearing = ext::make_shared<SimpleQuote>(1.5);
    const auto spread = ext::make_shared<SimpleQuote>(0.5);
    const auto proxy = ext::make_shared<ProxyIbor>("proxy", 3 * Months, 2, EURCurrency(), TARGET(), ModifiedFollowing,
                                                   true, Actual360(), Handle<Quote>(gearing),
                                                   ext::make_shared<Euribor3M>(curve), Handle<Quote>(spread));

    const Schedule schedule = MakeSchedule()
                                  .from(Date(15, December, 2026))
                                  .to(Date(15, December, 2028))
                                  .withFrequency(Semiannual)
                                  .withCalendar(TARGET())
                                  .withConvention(ModifiedFollowing);

    for (bool indexed : {false, true})
    {
        const Leg leg = IborLeg(schedule, proxy).withNotionals(100.0).withIndexedCoupons(indexed);
        Real expectedNpv = 0.0;
        for (const auto& cashFlow : leg)
        {
            const auto coupon = ext::dynamic_pointer_cast<IborCoupon>(cashFlow);
            BOOST_REQUIRE(coupon);
            const Rate expected = proxy->fixing(coupon->fixingDate());
            BOOST_CHECK_SMALL(coupon->indexFixing() - expected, 1.0e-12);
            BOOST_CHECK_SMALL(coupon->rate() - expected, 1.0e-12);
            expectedNpv += 100.0 * expected * coupon->accrualPeriod() * curve->discount(coupon->date());
        }

        Swap swap(Leg(), leg);
        swap.setPricingEngine(ext::make_shared<DiscountingSwapEngine>(curve));
        BOOST_CHECK_SMALL(swap.legNPV(1) - expectedNpv, 1.0e-8);
    }

    // Both quotes enter the forecast, so they have to notify as the proxied index does.
    Flag flag;
    flag.registerWith(proxy);
    gearing->setValue(2.0);
    BOOST_CHECK(flag.isUp());
    flag.lower();
    spread->setValue(1.0);
    BOOST_CHECK(flag.isUp());
}

BOOST_AUTO_TEST_CASE(testProxyIborFixing)
{
    BOOST_TEST_MESSAGE("Testing a ProxyIbor's fixing...");

    // The forecast is gearing * proxied fixing * spread, so the spread is a factor (#127), and
    // the index's own stored fixings come first, as for any index.
    const Date today(15, June, 2026);
    Settings::instance().evaluationDate() = today;
    const Handle<YieldTermStructure> curve(ext::make_shared<FlatForward>(today, 0.05, Actual360()));
    const auto gearing = ext::make_shared<SimpleQuote>(1.5);
    const auto spread = ext::make_shared<SimpleQuote>(0.5);
    const auto euribor = ext::make_shared<Euribor3M>(curve);
    const auto proxy =
        ext::make_shared<ProxyIbor>("proxy", 3 * Months, 2, EURCurrency(), TARGET(), ModifiedFollowing, true,
                                    Actual360(), Handle<Quote>(gearing), euribor, Handle<Quote>(spread));

    for (const Date& d : {today, Date(15, September, 2026), Date(15, December, 2027)})
    {
        BOOST_TEST_CONTEXT("forecast for " << d)
        {
            BOOST_CHECK_CLOSE_FRACTION(proxy->fixing(d), 1.5 * euribor->fixing(d) * 0.5, 1.0e-15);
        }
    }
    const Date d(15, September, 2026);
    spread->setValue(0.0);
    BOOST_CHECK_EQUAL(proxy->fixing(d), 0.0);
    gearing->setValue(1.0);
    spread->setValue(1.0);
    BOOST_CHECK_CLOSE_FRACTION(proxy->fixing(d), euribor->fixing(d), 1.0e-15);
    gearing->setValue(1.5);
    spread->setValue(0.5);

    // The proxied index's stored fixing for today enters the formula.
    euribor->addFixing(today, 0.045);
    BOOST_CHECK_CLOSE_FRACTION(proxy->fixing(today), 1.5 * 0.045 * 0.5, 1.0e-15);

    // A past date needs the index's own fixing; the proxied index's history isn't used.
    const Date past(12, June, 2026);
    euribor->addFixing(past, 0.04);
    BOOST_CHECK_THROW(proxy->fixing(past), Error);
    proxy->addFixing(past, 0.07);
    BOOST_CHECK_EQUAL(proxy->fixing(past), 0.07);

    // Its own fixing for today comes first too, unless today's fixing is forecast.
    proxy->addFixing(today, 0.08);
    BOOST_CHECK_EQUAL(proxy->fixing(today), 0.08);
    BOOST_CHECK_CLOSE_FRACTION(proxy->fixing(today, true), 1.5 * 0.045 * 0.5, 1.0e-15);
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
