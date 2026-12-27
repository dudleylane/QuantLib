/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003 RiskMap srl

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
#include <ql/currency.hpp>
#include <ql/experimental/credit/riskyassetswap.hpp>
#include <ql/indexes/ibor/euribor.hpp>
#include <ql/indexes/iborindex.hpp>
#include <ql/instruments/vanillaswap.hpp>
#include <ql/math/comparison.hpp>
#include <ql/math/interpolation.hpp>
#include <ql/math/interpolations/backwardflatinterpolation.hpp>
#include <ql/math/interpolations/convexmonotoneinterpolation.hpp>
#include <ql/math/interpolations/forwardflatinterpolation.hpp>
#include <ql/math/interpolations/linearinterpolation.hpp>
#include <ql/math/interpolations/loginterpolation.hpp>
#include <ql/models/shortrate/onefactormodels/hullwhite.hpp>
#include <ql/pricingengines/swap/treeswapengine.hpp>
#include <ql/quotes/simplequote.hpp>
#include <ql/termstructures/credit/defaultprobabilityhelpers.hpp>
#include <ql/termstructures/credit/piecewisedefaultcurve.hpp>
#include <ql/termstructures/globalbootstrap.hpp>
#include <ql/termstructures/localbootstrap.hpp>
#include <ql/termstructures/yield/compositezeroyieldstructure.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/termstructures/yield/forwardspreadedtermstructure.hpp>
#include <ql/termstructures/yield/impliedtermstructure.hpp>
#include <ql/termstructures/yield/piecewiseforwardspreadedtermstructure.hpp>
#include <ql/termstructures/yield/piecewiseyieldcurve.hpp>
#include <ql/termstructures/yield/piecewisezerospreadedtermstructure.hpp>
#include <ql/termstructures/yield/ratehelpers.hpp>
#include <ql/termstructures/yield/zerospreadedtermstructure.hpp>
#include <ql/time/calendars/nullcalendar.hpp>
#include <ql/time/calendars/target.hpp>
#include <ql/time/calendars/weekendsonly.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/time/daycounters/thirty360.hpp>
#include <ql/utilities/dataformatters.hpp>
#include <array>
#include <cstddef>
#include <functional>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(TermStructureTests)

struct Datum
{
    Integer n;
    TimeUnit units;
    Rate rate;
};

struct CommonVars
{
    // common data
    Calendar calendar;
    Natural settlementDays;
    ext::shared_ptr<YieldTermStructure> termStructure;
    ext::shared_ptr<YieldTermStructure> dummyTermStructure;

    // setup
    CommonVars()
    {
        calendar = TARGET();
        settlementDays = 2;
        Date today = calendar.adjust(Date::todaysDate());
        Settings::instance().evaluationDate() = today;
        Date settlement = calendar.advance(today, settlementDays, Days);
        Datum depositData[] = {
            {1, Months, 4.581}, {2, Months, 4.573}, {3, Months, 4.557}, {6, Months, 4.496}, {9, Months, 4.490}};
        Datum swapData[] = {
            {1, Years, 4.54}, {5, Years, 4.99}, {10, Years, 5.47}, {20, Years, 5.89}, {30, Years, 5.96}};
        Size deposits = std::size(depositData), swaps = std::size(swapData);

        std::vector<ext::shared_ptr<RateHelper>> instruments(deposits + swaps);
        for (Size i = 0; i < deposits; i++)
        {
            instruments[i] = ext::shared_ptr<RateHelper>(
                new DepositRateHelper(depositData[i].rate / 100, depositData[i].n * depositData[i].units,
                                      settlementDays, calendar, ModifiedFollowing, true, Actual360()));
        }
        ext::shared_ptr<IborIndex> index(new IborIndex("dummy", 6 * Months, settlementDays, Currency(), calendar,
                                                       ModifiedFollowing, false, Actual360()));
        for (Size i = 0; i < swaps; ++i)
        {
            instruments[i + deposits] = ext::shared_ptr<RateHelper>(
                new SwapRateHelper(swapData[i].rate / 100, swapData[i].n * swapData[i].units, calendar, Annual,
                                   Unadjusted, Thirty360(Thirty360::BondBasis), index));
        }
        termStructure = ext::shared_ptr<YieldTermStructure>(
            new PiecewiseYieldCurve<Discount, LogLinear>(settlement, instruments, Actual360()));
        dummyTermStructure = ext::shared_ptr<YieldTermStructure>(
            new PiecewiseYieldCurve<Discount, LogLinear>(settlement, instruments, Actual360()));
    }
};

Real sub(Real x, Real y)
{
    return x - y;
}


BOOST_AUTO_TEST_CASE(testReferenceChange)
{

    BOOST_TEST_MESSAGE("Testing term structure against evaluation date change...");

    CommonVars vars;

    ext::shared_ptr<SimpleQuote> flatRate(new SimpleQuote);
    Handle<Quote> flatRateHandle(flatRate);
    vars.termStructure = ext::shared_ptr<YieldTermStructure>(
        new FlatForward(vars.settlementDays, NullCalendar(), flatRateHandle, Actual360()));
    Date today = Settings::instance().evaluationDate();
    flatRate->setValue(.03);
    Integer days[] = {10, 30, 60, 120, 360, 720};
    Size i;

    std::vector<DiscountFactor> expected(std::size(days));
    for (i = 0; i < std::size(days); i++)
        expected[i] = vars.termStructure->discount(today + days[i]);

    Settings::instance().evaluationDate() = today + 30;
    std::vector<DiscountFactor> calculated(std::size(days));
    for (i = 0; i < std::size(days); i++)
        calculated[i] = vars.termStructure->discount(today + 30 + days[i]);

    for (i = 0; i < std::size(days); i++)
    {
        if (!close(expected[i], calculated[i]))
            BOOST_ERROR("\n  Discount at " << days[i] << " days:\n"
                                           << std::setprecision(12) << "    before date change: " << expected[i] << "\n"
                                           << "    after date change:  " << calculated[i]);
    }
}

BOOST_AUTO_TEST_CASE(testImplied)
{

    BOOST_TEST_MESSAGE("Testing consistency of implied term structure...");

    CommonVars vars;

    auto flatRate = ext::make_shared<SimpleQuote>();
    vars.termStructure =
        ext::make_shared<FlatForward>(vars.settlementDays, NullCalendar(), Handle<Quote>(flatRate), Actual360());
    Real tolerance = 1.0e-10;
    Date today = Settings::instance().evaluationDate();
    Date newToday = today + 3 * Years;
    Date newSettlement = vars.calendar.advance(newToday, vars.settlementDays, Days);
    Date testDate = newSettlement + 5 * Years;
    ext::shared_ptr<YieldTermStructure> implied(
        new ImpliedTermStructure(Handle<YieldTermStructure>(vars.termStructure), newSettlement));
    for (int i = 1; i < 4; i++)
    {
        flatRate->setValue(i / 100.0);
        DiscountFactor baseDiscount = vars.termStructure->discount(newSettlement);
        DiscountFactor discount = vars.termStructure->discount(testDate);
        DiscountFactor impliedDiscount = implied->discount(testDate);
        if (std::fabs(discount - baseDiscount * impliedDiscount) > tolerance)
            BOOST_ERROR("unable to reproduce discount from implied curve\n"
                        << std::fixed << std::setprecision(10) << "    calculated: " << baseDiscount * impliedDiscount
                        << "\n"
                        << "    expected:   " << discount);
    }
}

BOOST_AUTO_TEST_CASE(testImpliedObs)
{

    BOOST_TEST_MESSAGE("Testing observability of implied term structure...");

    CommonVars vars;

    Date today = Settings::instance().evaluationDate();
    Date newToday = today + 3 * Years;
    Date newSettlement = vars.calendar.advance(newToday, vars.settlementDays, Days);
    RelinkableHandle<YieldTermStructure> h;
    ext::shared_ptr<YieldTermStructure> implied(new ImpliedTermStructure(h, newSettlement));
    Flag flag;
    flag.registerWith(implied);
    h.linkTo(vars.termStructure);
    if (!flag.isUp())
        BOOST_ERROR("Observer was not notified of term structure change");
}

BOOST_AUTO_TEST_CASE(testFSpreaded)
{

    BOOST_TEST_MESSAGE("Testing consistency of forward-spreaded term structure...");

    CommonVars vars;

    Real tolerance = 1.0e-10;
    ext::shared_ptr<Quote> me(new SimpleQuote(0.01));
    Handle<Quote> mh(me);
    ext::shared_ptr<YieldTermStructure> spreaded(
        new ForwardSpreadedTermStructure(Handle<YieldTermStructure>(vars.termStructure), mh));
    Date testDate = vars.termStructure->referenceDate() + 5 * Years;
    DayCounter tsdc = vars.termStructure->dayCounter();
    DayCounter sprdc = spreaded->dayCounter();
    Rate forward = vars.termStructure->forwardRate(testDate, testDate, tsdc, Continuous, NoFrequency);
    Rate spreadedForward = spreaded->forwardRate(testDate, testDate, sprdc, Continuous, NoFrequency);
    if (std::fabs(forward - (spreadedForward - me->value())) > tolerance)
        BOOST_ERROR("unable to reproduce forward from spreaded curve\n"
                    << std::setprecision(10) << "    calculated: " << io::rate(spreadedForward - me->value()) << "\n"
                    << "    expected:   " << io::rate(forward));
}

BOOST_AUTO_TEST_CASE(testFSpreadedObs)
{

    BOOST_TEST_MESSAGE("Testing observability of forward-spreaded "
                       "term structure...");

    CommonVars vars;

    ext::shared_ptr<SimpleQuote> me(new SimpleQuote(0.01));
    Handle<Quote> mh(me);
    RelinkableHandle<YieldTermStructure> h; //(vars.dummyTermStructure);
    ext::shared_ptr<YieldTermStructure> spreaded(new ForwardSpreadedTermStructure(h, mh));
    Flag flag;
    flag.registerWith(spreaded);
    h.linkTo(vars.termStructure);
    if (!flag.isUp())
        BOOST_ERROR("Observer was not notified of term structure change");
    flag.lower();
    me->setValue(0.005);
    if (!flag.isUp())
        BOOST_ERROR("Observer was not notified of spread change");
}

BOOST_AUTO_TEST_CASE(testZSpreaded)
{

    BOOST_TEST_MESSAGE("Testing consistency of zero-spreaded term structure...");

    CommonVars vars;

    Real tolerance = 1.0e-10;
    ext::shared_ptr<Quote> me(new SimpleQuote(0.01));
    Handle<Quote> mh(me);
    ext::shared_ptr<YieldTermStructure> spreaded(
        new ZeroSpreadedTermStructure(Handle<YieldTermStructure>(vars.termStructure), mh));
    Date testDate = vars.termStructure->referenceDate() + 5 * Years;
    DayCounter rfdc = vars.termStructure->dayCounter();
    Rate zero = vars.termStructure->zeroRate(testDate, rfdc, Continuous, NoFrequency);
    Rate spreadedZero = spreaded->zeroRate(testDate, rfdc, Continuous, NoFrequency);
    if (std::fabs(zero - (spreadedZero - me->value())) > tolerance)
        BOOST_ERROR("unable to reproduce zero yield from spreaded curve\n"
                    << std::setprecision(10) << "    calculated: " << io::rate(spreadedZero - me->value()) << "\n"
                    << "    expected:   " << io::rate(zero));
}

BOOST_AUTO_TEST_CASE(testZSpreadedObs)
{

    BOOST_TEST_MESSAGE("Testing observability of zero-spreaded term structure...");

    CommonVars vars;

    ext::shared_ptr<SimpleQuote> me(new SimpleQuote(0.01));
    Handle<Quote> mh(me);
    RelinkableHandle<YieldTermStructure> h(vars.dummyTermStructure);

    ext::shared_ptr<YieldTermStructure> spreaded(new ZeroSpreadedTermStructure(h, mh));
    Flag flag;
    flag.registerWith(spreaded);
    h.linkTo(vars.termStructure);
    if (!flag.isUp())
        BOOST_ERROR("Observer was not notified of term structure change");
    flag.lower();
    me->setValue(0.005);
    if (!flag.isUp())
        BOOST_ERROR("Observer was not notified of spread change");
}

BOOST_AUTO_TEST_CASE(testCreateWithNullUnderlying)
{
    BOOST_TEST_MESSAGE("Testing that a zero-spreaded curve can be created with "
                       "a null underlying curve...");

    CommonVars vars;

    Handle<Quote> spread(ext::shared_ptr<Quote>(new SimpleQuote(0.01)));
    RelinkableHandle<YieldTermStructure> underlying;
    // this shouldn't throw
    ext::shared_ptr<YieldTermStructure> spreaded(new ZeroSpreadedTermStructure(underlying, spread));
    // if we do this, the curve can work.
    underlying.linkTo(vars.termStructure);
    // check that we can use it
    spreaded->referenceDate();
}

BOOST_AUTO_TEST_CASE(testLinearInterpolationSpreadedForwardRate)
{

    BOOST_TEST_MESSAGE("Testing linear interpolation of forward rates between two dates...");

    CommonVars vars;

    // Define the forward rate spreads
    auto calendar = vars.calendar;
    auto dc = vars.termStructure->dayCounter();
    Date today = Settings::instance().evaluationDate();
    Date settlement = calendar.advance(today, vars.settlementDays, Days);
    ext::shared_ptr<SimpleQuote> spread1 = ext::make_shared<SimpleQuote>(0.02);
    ext::shared_ptr<SimpleQuote> spread2 = ext::make_shared<SimpleQuote>(0.03);
    std::vector<Handle<Quote>> spreads = {Handle<Quote>(spread1), Handle<Quote>(spread2)};

    // Define the dates where spreads are specified
    std::vector<Date> spreadDates = {vars.calendar.advance(today, 100, Days), vars.calendar.advance(today, 150, Days)};

    Date interpolationDate = vars.calendar.advance(today, 120, Days);

    // Create the forward spreaded term structure
    ext::shared_ptr<YieldTermStructure> spreadedTermStructure =
        ext::make_shared<InterpolatedPiecewiseForwardSpreadedTermStructure<Linear>>(
            Handle<YieldTermStructure>(vars.termStructure), spreads, spreadDates);

    // Reference dates
    Date d0 = vars.calendar.advance(today, 100, Days);
    Date d1 = vars.calendar.advance(today, 150, Days);
    Date d2 = vars.calendar.advance(today, 120, Days);

    // Compute expected interpolated forward rate
    Real time0 = dc.yearFraction(settlement, d0);
    Real time1 = dc.yearFraction(settlement, d1);
    Real time2 = dc.yearFraction(settlement, d2);

    Real m = (0.03 - 0.02) / (time1 - time0);

    Time t = dc.yearFraction(settlement, interpolationDate);
    Rate expectedForwardRate =
        vars.termStructure->forwardRate(t, t, Continuous, NoFrequency, true) + (m * (time2 - time0) + 0.02);
    Rate interpolatedForwardRate = spreadedTermStructure->forwardRate(t, t, Continuous, NoFrequency, true);

    Real tolerance = 1e-9;

    if (std::fabs(interpolatedForwardRate - expectedForwardRate) > tolerance)
        BOOST_ERROR("unable to reproduce interpolated forward rate\n"
                    << std::setprecision(10) << "    calculated: " << io::rate(interpolatedForwardRate) << "\n"
                    << "    expected: " << io::rate(expectedForwardRate));
}

BOOST_AUTO_TEST_CASE(testForwardFlatInterpolationSpreadedForwardRate)
{

    BOOST_TEST_MESSAGE("Testing forward flat interpolation of forward rates between two dates...");

    CommonVars vars;

    auto dc = vars.termStructure->dayCounter();
    Date today = Settings::instance().evaluationDate();

    // Define the forward rate spreads
    ext::shared_ptr<SimpleQuote> spread1 = ext::make_shared<SimpleQuote>(0.02);
    ext::shared_ptr<SimpleQuote> spread2 = ext::make_shared<SimpleQuote>(0.03);
    std::vector<Handle<Quote>> spreads = {Handle<Quote>(spread1), Handle<Quote>(spread2)};

    // Define the spread dates
    std::vector<Date> spreadDates = {vars.calendar.advance(today, 75, Days), vars.calendar.advance(today, 260, Days)};

    Date interpolationDate = vars.calendar.advance(today, 100, Days);

    // Create the forward spreaded term structure using ForwardFlat interpolation
    ext::shared_ptr<YieldTermStructure> spreadedTermStructure =
        ext::make_shared<InterpolatedPiecewiseForwardSpreadedTermStructure<ForwardFlat>>(
            Handle<YieldTermStructure>(vars.termStructure), spreads, spreadDates);

    Time t = dc.yearFraction(today, interpolationDate);
    Rate expectedForwardRate = vars.termStructure->forwardRate(t, t, Continuous, NoFrequency, true) + spread1->value();

    Rate interpolatedForwardRate = spreadedTermStructure->forwardRate(t, t, Continuous, NoFrequency, true);

    Real tolerance = 1e-9;

    if (std::fabs(interpolatedForwardRate - expectedForwardRate) > tolerance)
        BOOST_ERROR("unable to reproduce interpolated forward rate\n"
                    << std::setprecision(10) << "    calculated: " << io::rate(interpolatedForwardRate) << "\n"
                    << "    expected: " << io::rate(expectedForwardRate));
}


BOOST_AUTO_TEST_CASE(testBackwardFlatInterpolationSpreadedForwardRate)
{

    BOOST_TEST_MESSAGE("Testing backward flat interpolation of forward rates between two dates...");

    CommonVars vars;

    auto dc = vars.termStructure->dayCounter();
    Date today = Settings::instance().evaluationDate();

    // Define the forward rate spreads
    ext::shared_ptr<SimpleQuote> spread1 = ext::make_shared<SimpleQuote>(0.02);
    ext::shared_ptr<SimpleQuote> spread2 = ext::make_shared<SimpleQuote>(0.03);
    ext::shared_ptr<SimpleQuote> spread3 = ext::make_shared<SimpleQuote>(0.04);
    std::vector<Handle<Quote>> spreads = {Handle<Quote>(spread1), Handle<Quote>(spread2), Handle<Quote>(spread3)};

    // Define the spread dates
    std::vector<Date> spreadDates = {vars.calendar.advance(today, 100, Days), vars.calendar.advance(today, 200, Days),
                                     vars.calendar.advance(today, 300, Days)};

    Date interpolationDate = vars.calendar.advance(today, 110, Days);

    ext::shared_ptr<YieldTermStructure> spreadedTermStructure =
        ext::make_shared<InterpolatedPiecewiseForwardSpreadedTermStructure<BackwardFlat>>(
            Handle<YieldTermStructure>(vars.termStructure), spreads, spreadDates);

    Time t = dc.yearFraction(today, interpolationDate);
    Rate expectedForwardRate = vars.termStructure->forwardRate(t, t, Continuous, NoFrequency, true) + spread2->value();

    Rate interpolatedForwardRate = spreadedTermStructure->forwardRate(t, t, Continuous, NoFrequency, true);

    Real tolerance = 1e-9;

    if (std::fabs(interpolatedForwardRate - expectedForwardRate) > tolerance)
        BOOST_ERROR("unable to reproduce interpolated forward rate\n"
                    << std::setprecision(10) << "    calculated: " << io::rate(interpolatedForwardRate) << "\n"
                    << "    expected: " << io::rate(expectedForwardRate));
}


BOOST_AUTO_TEST_CASE(testBackwardFlatInterpolationZeroRate)
{

    BOOST_TEST_MESSAGE("Testing backward flat interpolation of zero rates between two dates...");

    CommonVars vars;
    auto dc = vars.termStructure->dayCounter();
    Date today = Settings::instance().evaluationDate();
    Date referenceDate = vars.termStructure->referenceDate();

    // Define the zero rate spreads
    ext::shared_ptr<SimpleQuote> spread1 = ext::make_shared<SimpleQuote>(0.02);
    ext::shared_ptr<SimpleQuote> spread2 = ext::make_shared<SimpleQuote>(0.03);
    ext::shared_ptr<SimpleQuote> spread3 = ext::make_shared<SimpleQuote>(0.04);
    std::vector<Handle<Quote>> spreads = {Handle<Quote>(spread1), Handle<Quote>(spread2), Handle<Quote>(spread3)};

    // Define the spread dates
    std::vector<Date> spreadDates = {vars.calendar.advance(today, 100, Days), vars.calendar.advance(today, 200, Days),
                                     vars.calendar.advance(today, 300, Days)};
    std::vector<Time> times(spreadDates.size());
    std::vector<Real> spreadValues(spreadDates.size());
    for (Size i = 0; i < spreadDates.size(); i++)
    {
        times[i] = dc.yearFraction(referenceDate, spreadDates[i]);
        spreadValues[i] = spreads[i]->value();
    }

    Date interpolationDate = vars.calendar.advance(today, 110, Days);

    ext::shared_ptr<YieldTermStructure> spreadedTermStructure =
        ext::make_shared<InterpolatedPiecewiseForwardSpreadedTermStructure<BackwardFlat>>(
            Handle<YieldTermStructure>(vars.termStructure), spreads, spreadDates);

    BackwardFlatInterpolation bckFlatInterpolation(times.begin(), times.end(), spreadValues.begin());

    Time t = dc.yearFraction(today, interpolationDate);
    Rate nonSpreadedRate = vars.termStructure->zeroRate(t, Continuous, NoFrequency, true);
    // the first spread up to its date, and from there on the interpolation
    Rate spreadPrimitive = (times[0] * spreadValues[0] + bckFlatInterpolation.primitive(t, true)) / t;
    Rate expectedZeroRate = nonSpreadedRate + spreadPrimitive;

    Rate interpolatedZeroRate = spreadedTermStructure->zeroRate(t, Continuous, NoFrequency, true);

    Real tolerance = 1e-9;

    if (std::fabs(interpolatedZeroRate - expectedZeroRate) > tolerance)
        BOOST_ERROR("unable to reproduce interpolated zero rate\n"
                    << std::setprecision(10) << "    calculated: " << io::rate(interpolatedZeroRate) << "\n"
                    << "    expected: " << io::rate(expectedZeroRate));
}


BOOST_AUTO_TEST_CASE(testForwardSpreadsFromTheReferenceDate)
{
    BOOST_TEST_MESSAGE("Testing spreads on forward rates as their dates come and go...");

    // The spread's integral used to start at the first spread's date (#840), and so was right only on a curve whose
    // reference date that is.  Here one curve is kept while the evaluation date moves past every one of its dates.
    const Date start(15, September, 2026);
    const std::vector<Integer> days = {0, 90, 365, 1095};
    const std::vector<Spread> values = {0.01, 0.03, 0.02, 0.04};
    std::vector<Date> dates;
    std::vector<Handle<Quote>> spreads;
    for (Size i = 0; i < days.size(); ++i)
    {
        dates.push_back(start + days[i]);
        spreads.emplace_back(ext::make_shared<SimpleQuote>(values[i]));
    }

    const auto check = [&](const std::string& name, const auto& interpolator, const auto& between)
    {
        // the spread half-way through a day, which is its mean over that day
        const auto spreadAt = [&](Real day) -> Spread
        {
            if (day < days.front())
                return values.front();
            if (day > days.back())
                return values.back();
            const Size i = std::upper_bound(days.begin(), days.end(), day) - days.begin();
            return between(values[i - 1], values[i], (day - days[i - 1]) / (days[i] - days[i - 1]));
        };

        Settings::instance().evaluationDate() = start - 400;
        const Handle<YieldTermStructure> original(flatRate(0.03, Actual365Fixed()));
        InterpolatedPiecewiseForwardSpreadedTermStructure curve(original, spreads, dates, interpolator);
        curve.enableExtrapolation();
        for (const Integer moved : {-400, -30, 0, 1, 45, 200, 1200})
        {
            Settings::instance().evaluationDate() = start + moved;
            Real integral = 0.0;
            Integer day = 0;
            for (const Integer horizon : {1, 45, 366, 1500})
            {
                for (; day < horizon; ++day)
                    integral += spreadAt(moved + day + 0.5) / 365.0;
                const Date date = start + moved + horizon;
                const DiscountFactor expected = original->discount(date, true) * std::exp(-integral);
                BOOST_CHECK_MESSAGE(std::fabs(curve.discount(date) / expected - 1.0) < 1e-13,
                                    name << " spreads from " << start << " on, on " << start + moved << " to " << date
                                         << ": discount factor " << std::setprecision(12) << curve.discount(date)
                                         << ", should be " << expected);
            }
        }
    };
    check("backward flat", BackwardFlat(), [](Spread, Spread next, Real) { return next; });
    check("forward flat", ForwardFlat(), [](Spread last, Spread, Real) { return last; });
    check("linear", Linear(), [](Spread last, Spread next, Real x) { return last + x * (next - last); });
}

BOOST_AUTO_TEST_CASE(testLinkToNullUnderlying)
{
    BOOST_TEST_MESSAGE("Testing that an underlying curve can be relinked to "
                       "a null underlying curve...");

    CommonVars vars;

    Handle<Quote> spread(ext::shared_ptr<Quote>(new SimpleQuote(0.01)));
    RelinkableHandle<YieldTermStructure> underlying(vars.termStructure);
    ext::shared_ptr<YieldTermStructure> spreaded(new ZeroSpreadedTermStructure(underlying, spread));
    // check that we can use it
    spreaded->referenceDate();
    // if we do this, the curve can't work anymore. But it shouldn't
    // throw as long as we don't try to use it.
    underlying.reset();
}

BOOST_AUTO_TEST_CASE(testCompositeZeroYieldStructures)
{
    BOOST_TEST_MESSAGE("Testing composite zero yield structures...");

    Settings::instance().evaluationDate() = Date(10, Nov, 2017);

    // First curve
    std::vector<Date> dates = {Date(10, Nov, 2017), Date(13, Nov, 2017), Date(12, Feb, 2018), Date(10, May, 2018),
                               Date(10, Aug, 2018), Date(12, Nov, 2018), Date(21, Dec, 2018), Date(15, Jan, 2020),
                               Date(31, Mar, 2021), Date(28, Feb, 2023), Date(21, Dec, 2026), Date(31, Jan, 2030),
                               Date(28, Feb, 2031), Date(31, Mar, 2036), Date(28, Feb, 2041), Date(28, Feb, 2048),
                               Date(31, Dec, 2141)};

    std::vector<Rate> rates = {0.0655823213132524, 0.0655823213132524, 0.0699455024156877, 0.0799107139233497,
                               0.0813931951022577, 0.0841615820666691, 0.0501297919004145, 0.0823483583439658,
                               0.0860720030924466, 0.0922887604375688, 0.10588902278996,   0.117021968693922,
                               0.109824660896137,  0.109231572878364,  0.119218123236241,  0.128647300167664,
                               0.0506086995288751};

    ext::shared_ptr<YieldTermStructure> termStructure1 =
        ext::shared_ptr<YieldTermStructure>(new ForwardCurve(dates, rates, Actual365Fixed(), NullCalendar()));

    // Second curve
    dates = {Date(10, Nov, 2017), Date(13, Nov, 2017), Date(11, Dec, 2017), Date(12, Feb, 2018), Date(10, May, 2018),
             Date(31, Jan, 2022), Date(7, Dec, 2023),  Date(31, Jan, 2025), Date(31, Mar, 2028), Date(7, Dec, 2033),
             Date(1, Feb, 2038),  Date(2, Apr, 2046),  Date(2, Jan, 2051),  Date(31, Dec, 2141)};

    rates = {0.056656806197189,  0.056656806197189,  0.0419541633454473, 0.0286681050019797, 0.0148840226959593,
             0.0246680238374363, 0.0255349067810599, 0.0298907184711927, 0.0263943927922053, 0.0291924526539802,
             0.0270049276163556, 0.028775807327614,  0.0293567711641792, 0.010518655099659};

    ext::shared_ptr<YieldTermStructure> termStructure2 =
        ext::shared_ptr<YieldTermStructure>(new ForwardCurve(dates, rates, Actual365Fixed(), NullCalendar()));

    typedef Real (*binary_f)(Real, Real);

    ext::shared_ptr<YieldTermStructure> compoundCurve =
        ext::shared_ptr<YieldTermStructure>(new CompositeZeroYieldStructure<binary_f>(
            Handle<YieldTermStructure>(termStructure1), Handle<YieldTermStructure>(termStructure2), sub));

    // Expected values
    dates = {Date(10, Nov, 2017), Date(15, Dec, 2017), Date(15, Jun, 2018), Date(15, Sep, 2029),
             Date(15, Sep, 2038), Date(15, Mar, 2046), Date(15, Dec, 2141)};

    rates = {0.00892551511527986, 0.0278755322562788, 0.0512001768603456, 0.0729941474263546,
             0.0778333309498459,  0.0828451659139004, 0.0503573807521742};

    Real tolerance = 1.0e-10;
    for (Size i = 0; i < dates.size(); ++i)
    {
        Rate actual = compoundCurve->zeroRate(dates[i], Actual365Fixed(), Continuous).rate();
        Rate expected = rates[i];

        if (std::fabs(actual - expected) > tolerance)
            BOOST_ERROR("unable to reproduce zero yield rate from composite input curve\n"
                        << std::fixed << std::setprecision(10) << "    calculated: " << actual << "\n"
                        << "    expected:   " << expected);
    }
}

BOOST_AUTO_TEST_CASE(testNullTimeToReference)
{
    BOOST_TEST_MESSAGE("Testing zero-rate calculation for null time-to-reference...");

    Rate rate = 0.02;
    auto dayCount = Thirty360(Thirty360::BondBasis);
    auto curve = FlatForward(Date(30, August, 2023), rate, dayCount);

    // the time between August 30th and 31st is null for the 30/360 day count convention
    Rate expected = rate;
    Rate calculated = curve.zeroRate(Date(31, August, 2023), dayCount, Continuous);
    Real tolerance = 1.0e-10;

    if (std::fabs(calculated - expected) > tolerance)
        BOOST_ERROR("unable to reproduce zero yield rate from curve\n"
                    << std::fixed << std::setprecision(10) << "    calculated: " << calculated << "\n"
                    << "    expected:   " << expected);
}

namespace
{
    // The instrument set CommonVars uses, returned so that the lazy-object tests below can bind it to curves
    // whose reference dates behave differently.  These helpers are date-relative: their maturities track the
    // evaluation date.
    std::vector<ext::shared_ptr<RateHelper>> relativeDateInstruments(const Calendar& calendar, Natural settlementDays)
    {
        Datum depositData[] = {
            {1, Months, 4.581}, {2, Months, 4.573}, {3, Months, 4.557}, {6, Months, 4.496}, {9, Months, 4.490}};
        Datum swapData[] = {
            {1, Years, 4.54}, {5, Years, 4.99}, {10, Years, 5.47}, {20, Years, 5.89}, {30, Years, 5.96}};

        std::vector<ext::shared_ptr<RateHelper>> instruments;
        for (const auto& d : depositData)
            instruments.emplace_back(ext::make_shared<DepositRateHelper>(
                d.rate / 100, d.n * d.units, settlementDays, calendar, ModifiedFollowing, true, Actual360()));

        auto index = ext::make_shared<IborIndex>("dummy", 6 * Months, settlementDays, Currency(), calendar,
                                                 ModifiedFollowing, false, Actual360());
        for (const auto& s : swapData)
            instruments.emplace_back(ext::make_shared<SwapRateHelper>(
                s.rate / 100, s.n * s.units, calendar, Annual, Unadjusted, Thirty360(Thirty360::BondBasis), index));
        return instruments;
    }
}

BOOST_AUTO_TEST_CASE(testLazyObject)
{

    BOOST_TEST_MESSAGE("Testing piecewise curve freeze and recalculation across an evaluation date change...");

    Calendar calendar = TARGET();
    Natural settlementDays = 2;
    Date today = calendar.adjust(Date(13, May, 2026));
    Settings::instance().evaluationDate() = today;

    std::vector<ext::shared_ptr<RateHelper>> instruments = relativeDateInstruments(calendar, settlementDays);

    // Moving reference date, which is the supported pairing for date-relative helpers: the curve tracks the
    // evaluation date, so the bootstrap re-initialises and the pillars move along with the helpers.
    auto curve = ext::make_shared<PiecewiseYieldCurve<ForwardRate, BackwardFlat>>(settlementDays, calendar, instruments,
                                                                                  Actual360());
    curve->discount(curve->referenceDate());
    std::vector<Date> nodes = curve->dates();

    curve->freeze();
    Settings::instance().evaluationDate() = calendar.advance(today, 100, Days);

    // While frozen nothing recomputes, so the nodes must be untouched.
    if (curve->dates() != nodes)
        BOOST_ERROR("frozen curve changed its nodes after the evaluation date moved");

    curve->recalculate();

    std::vector<Date> updated = curve->dates();
    if (updated.size() != nodes.size())
        BOOST_ERROR("node count changed after recalculation:\n"
                    << "    before: " << nodes.size() << "\n"
                    << "    after:  " << updated.size());

    for (Size i = 0; i < nodes.size(); ++i)
    {
        if (updated[i] == nodes[i])
            BOOST_ERROR("node " << i << " did not move after recalculation:\n"
                                << "    date: " << updated[i]);
    }

    curve->unfreeze();
}

BOOST_AUTO_TEST_CASE(testLazyObjectWithFixedReferenceDate)
{

    BOOST_TEST_MESSAGE("Testing piecewise curve recalculation with a fixed reference date...");

    Calendar calendar = TARGET();
    Natural settlementDays = 2;
    Date today = calendar.adjust(Date(13, May, 2026));
    Settings::instance().evaluationDate() = today;
    Date settlement = calendar.advance(today, settlementDays, Days);

    std::vector<ext::shared_ptr<RateHelper>> instruments = relativeDateInstruments(calendar, settlementDays);

    // Fixed reference date, so TermStructure::moving_ is false while the helpers above remain date-relative.  The
    // pillars move to the helpers' new dates, and the reference date stays put.  Until #800 they did so because the
    // first solve after the move failed on the old pillars, as the 30Y swap then ended past them, and the bootstrap's
    // second attempt took them again.
    //
    // This is the Python test recovered in #23, as upstream's bindings still run it.  Until #34 the fork's stale
    // maxTime() cache made the retry fail too, and this case asserted that recalculate() threw.
    auto curve = ext::make_shared<PiecewiseYieldCurve<ForwardRate, BackwardFlat>>(settlement, instruments, Actual360());
    curve->discount(curve->referenceDate());
    std::vector<Date> nodes = curve->dates();

    curve->freeze();
    Settings::instance().evaluationDate() = calendar.advance(today, 100, Days);

    if (curve->dates() != nodes)
        BOOST_ERROR("frozen curve changed its nodes after the evaluation date moved");

    curve->recalculate();

    std::vector<Date> updated = curve->dates();
    if (updated.size() != nodes.size())
    {
        BOOST_ERROR("node count changed after recalculation:\n"
                    << "    before: " << nodes.size() << "\n"
                    << "    after:  " << updated.size());
    }
    else
    {
        if (updated[0] != nodes[0])
            BOOST_ERROR("the fixed reference date moved after recalculation:\n"
                        << "    before: " << nodes[0] << "\n"
                        << "    after:  " << updated[0]);
        for (Size i = 1; i < nodes.size(); ++i)
        {
            if (updated[i] == nodes[i])
                BOOST_ERROR("node " << i << " did not move after recalculation:\n"
                                    << "    date: " << updated[i]);
        }
    }

    curve->unfreeze();
}

namespace
{
    // Builds a moving piecewise curve on the given date and uses it, then moves the evaluation date and checks
    // that the range check follows the re-bootstrapped curve: a lookup at the new end succeeds, maxTime() agrees
    // with maxDate(), and a time one day past the end is still rejected.
    void checkRangeAfterEvaluationDateChange(const Date& start)
    {
        Calendar calendar = TARGET();
        Natural settlementDays = 2;
        Date today = calendar.adjust(start);
        Settings::instance().evaluationDate() = today;

        auto curve = ext::make_shared<PiecewiseYieldCurve<ForwardRate, BackwardFlat>>(
            settlementDays, calendar, relativeDateInstruments(calendar, settlementDays), Actual360());
        curve->discount(1.0); // bootstraps, and the range check reads maxTime()

        Settings::instance().evaluationDate() = calendar.advance(today, 100, Days);

        try
        {
            curve->discount(curve->maxDate());
        }
        catch (std::exception& e)
        {
            BOOST_ERROR("curve built on " << today << " failed after the evaluation date moved:\n    " << e.what());
            return;
        }

        Time expected = curve->timeFromReference(curve->maxDate());
        if (!close_enough(curve->maxTime(), expected))
            BOOST_ERROR("maxTime() of the curve built on " << today << " did not follow the evaluation date:\n"
                                                           << "    maxTime():                    " << curve->maxTime()
                                                           << "\n"
                                                           << "    timeFromReference(maxDate()): " << expected);

        BOOST_CHECK_EXCEPTION(curve->discount(curve->timeFromReference(curve->maxDate() + 1)), Error,
                              ExpectedErrorMessage("is past max curve time"));
    }
}

// maxTime() is cached (issue #1), and PiecewiseYieldCurve::update() never calls TermStructure::update(), where
// the cache used to be invalidated.  So until #34 the cache kept the value read on the curve's first use: once the
// evaluation date moved and the curve re-bootstrapped, the range check still compared against the old span.  With
// par coupons the two start dates below fail in opposite directions.  From January 5th, 2026 the 30Y span gains a
// leap day, so the old value is too short and the bootstrap itself threw ("time (30.4389) is past max curve time
// (30.4361)").  From March 24th, 2026 the old value is a day too long, so a lookup past the end went through
// without extrapolation.  #34's own case, indexed coupons from May 13th, 2026, failed the first way.
BOOST_AUTO_TEST_CASE(testRangeAfterEvaluationDateChange)
{

    BOOST_TEST_MESSAGE("Testing the range of a moving piecewise curve across an evaluation date change...");

    checkRangeAfterEvaluationDateChange(Date(5, January, 2026));
    checkRangeAfterEvaluationDateChange(Date(24, March, 2026));
}

// recalculate() re-bootstraps without a notification, so a cache that only update() invalidates keeps whatever it
// read while the curve was frozen.  Until #34, maxTime() here still returned the value from before the evaluation
// date moved, a day longer than the re-bootstrapped curve.
BOOST_AUTO_TEST_CASE(testRangeAfterFrozenRecalculation)
{

    BOOST_TEST_MESSAGE("Testing the range of a frozen moving curve after recalculation...");

    Calendar calendar = TARGET();
    Natural settlementDays = 2;
    Date today = calendar.adjust(Date(24, March, 2026));
    Settings::instance().evaluationDate() = today;

    auto curve = ext::make_shared<PiecewiseYieldCurve<ForwardRate, BackwardFlat>>(
        settlementDays, calendar, relativeDateInstruments(calendar, settlementDays), Actual360());
    curve->discount(1.0);

    curve->freeze();
    Settings::instance().evaluationDate() = calendar.advance(today, 100, Days);
    // Frozen, the curve keeps its pillars while its reference date moves, and the range check reads maxTime()
    // against both.
    curve->discount(1.0);
    curve->recalculate();

    Time expected = curve->timeFromReference(curve->maxDate());
    if (!close_enough(curve->maxTime(), expected))
        BOOST_ERROR("maxTime() did not follow the curve through recalculate():\n"
                    << "    maxTime():                    " << curve->maxTime() << "\n"
                    << "    timeFromReference(maxDate()): " << expected);

    curve->unfreeze();
}

namespace
{
    // does what it was given to do as soon as it's told, as a program that shows live figures might
    class EagerObserver : public Observer
    {
      public:
        EagerObserver(const ext::shared_ptr<Observable>& subject, std::function<void()> whenTold)
        : whenTold_(std::move(whenTold))
        {
            registerWith(subject);
        }
        void update() override { whenTold_(); }

      private:
        std::function<void()> whenTold_;
    };

    // By default, observers are told in the order of their addresses.  The cases below make their curves and helpers in
    // numbered slots of one block, so that either can be told first.
    class Slots
    {
      public:
        template <class T, class... Args>
        ext::shared_ptr<T> make(Size slot, Args&&... args)
        {
            static_assert(sizeof(T) <= size);
            QL_REQUIRE((slot + 1) * size <= memory_.size(), "there is no slot " << slot);
            return ext::shared_ptr<T>(new (&memory_[slot * size]) T(std::forward<Args>(args)...),
                                      [](T* object) { object->~T(); });
        }

      private:
        static constexpr Size size = 4096;
        alignas(std::max_align_t) std::array<std::byte, 48 * size> memory_;
    };

    // the instruments of the curves below, in the slots from the given one on
    typedef std::vector<ext::shared_ptr<RateHelper>> RateHelpers;

    RateHelpers deposits(Slots& slots, Size slot)
    {
        RateHelpers helpers;
        for (const Integer months : {1, 3, 6, 12})
            helpers.push_back(slots.make<DepositRateHelper>(slot++, 0.03 + 0.0005 * months, months * Months, 2,
                                                            TARGET(), Following, false, Actual360()));
        return helpers;
    }

    RateHelpers depositsAndSwaps(Slots& slots, Size slot)
    {
        RateHelpers helpers = deposits(slots, slot);
        slot += helpers.size();
        for (const Integer years : {2, 3, 6})
            helpers.push_back(slots.make<SwapRateHelper>(slot++, 0.036 + 0.001 * years, years * Years, TARGET(), Annual,
                                                         Unadjusted, Thirty360(Thirty360::BondBasis),
                                                         ext::make_shared<Euribor6M>()));
        return helpers;
    }

    RateHelpers futures(Slots& slots, Size slot)
    {
        RateHelpers helpers;
        for (const Date& start : {Date(17, March, 2027), Date(16, June, 2027), Date(15, September, 2027)})
            helpers.push_back(
                slots.make<FuturesRateHelper>(slot++, 96.5, start, 3, TARGET(), ModifiedFollowing, true, Actual360()));
        return helpers;
    }

    // Moves the evaluation date under a curve that an observer reads as soon as it's told, and compares its nodes with
    // those of a curve made after the move.  make() takes the slots, the curve's own one and the first one of its
    // helpers.
    template <class MakeCurve>
    void checkCurveReadWhenTold(const std::string& name, const MakeCurve& make, Real tolerance = 1e-10)
    {
        const Date today(10, December, 2026);
        for (const Integer days : {1, 21})
            for (const Size slot : {0, 23})
            {
                BOOST_TEST_CONTEXT(name << ", " << days << " days on, the curve " << (slot == 0 ? "before" : "after")
                                        << " its helpers in memory")
                {
                    Settings::instance().evaluationDate() = today;
                    const auto slots = std::make_unique<Slots>();
                    const auto curve = make(*slots, slot, 1);
                    curve->nodes();
                    const EagerObserver observer(curve, [&]() { curve->nodes(); });

                    BOOST_CHECK_NO_THROW(Settings::instance().evaluationDate() = today + days);

                    const auto nodes = curve->nodes(), expected = make(*slots, 24, 25)->nodes();
                    BOOST_REQUIRE_EQUAL(nodes.size(), expected.size());
                    for (Size i = 0; i < nodes.size(); ++i)
                    {
                        BOOST_CHECK_EQUAL(nodes[i].first, expected[i].first);
                        BOOST_CHECK_SMALL(nodes[i].second / expected[i].second - 1.0, tolerance);
                    }
                }
            }
    }
}

// A piecewise curve used to tell its observers of a new evaluation date before it dropped the reference date (#792), so
// one that read it at once bootstrapped it from the old date, and left it so for everybody.  And its helpers are told
// of the new date in no particular order with the curve, which was then built on those still on the old one (#793).
BOOST_AUTO_TEST_CASE(testCurveReadWhenToldOfANewDate)
{
    BOOST_TEST_MESSAGE("Testing piecewise curves read by an observer told of a new evaluation date...");

    typedef PiecewiseYieldCurve<Discount, LogLinear> Curve;
    const std::vector<std::pair<std::string, std::function<RateHelpers(Slots&, Size)>>> instruments = {
        {"deposits", deposits}, {"deposits and swaps", depositsAndSwaps}, {"futures", futures}};
    for (const auto& [name, makeHelpers] : instruments)
    {
        checkCurveReadWhenTold(
            name, [&](Slots& slots, Size slot, Size firstHelper)
            { return slots.make<Curve>(slot, 0, TARGET(), makeHelpers(slots, firstHelper), Actual360()); });
        checkCurveReadWhenTold(name + " on a curve from a fixed date",
                               [&](Slots& slots, Size slot, Size firstHelper)
                               {
                                   return slots.make<Curve>(slot, Date(10, December, 2026),
                                                            makeHelpers(slots, firstHelper), Actual360());
                               });
    }

    typedef PiecewiseYieldCurve<ForwardRate, ConvexMonotone, LocalBootstrap> LocalCurve;
    checkCurveReadWhenTold(
        "deposits and swaps, bootstrapped locally", [](Slots& slots, Size slot, Size firstHelper)
        { return slots.make<LocalCurve>(slot, 0, TARGET(), depositsAndSwaps(slots, firstHelper), Actual360()); }, 1e-9);

    // a deposit of nine months among the additional helpers, with a node on its pillar and its error as a penalty
    typedef PiecewiseYieldCurve<SimpleZeroYield, Linear, GlobalBootstrap> GlobalCurve;
    checkCurveReadWhenTold(
        "deposits, bootstrapped globally",
        [](Slots& slots, Size slot, Size firstHelper)
        {
            const RateHelpers helpers = deposits(slots, firstHelper);
            const ext::shared_ptr<RateHelper> another = slots.make<DepositRateHelper>(
                firstHelper + helpers.size(), 0.034, 9 * Months, 2, TARGET(), Following, false, Actual360());
            return slots.make<GlobalCurve>(slot, 0, TARGET(), helpers, Actual360(), Linear(),
                                           GlobalCurve::bootstrap_type(
                                               {another}, [=]() { return std::vector<Date>{another->pillarDate()}; },
                                               [=]() { return Array(1, another->quoteError()); }, 1e-12));
        },
        1e-9);
}

BOOST_AUTO_TEST_CASE(testDefaultCurveReadWhenToldOfANewDate)
{
    BOOST_TEST_MESSAGE("Testing piecewise default curves read by an observer told of a new evaluation date...");

    // as above, on credit default swaps and on asset swaps, whose helper follows the evaluation date by itself
    const RelinkableHandle<YieldTermStructure> discountCurve(
        ext::make_shared<FlatForward>(Date(10, December, 2026), 0.03, Actual365Fixed()));
    typedef PiecewiseDefaultCurve<SurvivalProbability, LogLinear> Curve;
    typedef std::vector<ext::shared_ptr<DefaultProbabilityHelper>> Helpers;
    checkCurveReadWhenTold("credit default swaps",
                           [&](Slots& slots, Size slot, Size firstHelper)
                           {
                               Helpers helpers;
                               for (const Integer years : {1, 3, 5})
                                   helpers.push_back(slots.make<SpreadCdsHelper>(
                                       firstHelper++, 0.01 + 0.002 * years, years * Years, 1, WeekendsOnly(), Quarterly,
                                       Following, DateGeneration::CDS2015, Actual360(), 0.4, discountCurve));
                               return slots.make<Curve>(slot, 0, WeekendsOnly(), helpers, Actual365Fixed());
                           });
    checkCurveReadWhenTold("asset swaps",
                           [&](Slots& slots, Size slot, Size firstHelper)
                           {
                               Helpers helpers;
                               for (const Integer years : {1, 3, 5})
                                   helpers.push_back(slots.make<AssetSwapHelper>(
                                       firstHelper++,
                                       Handle<Quote>(ext::make_shared<SimpleQuote>(0.01 + 0.002 * years)),
                                       years * Years, 2, TARGET(), 1 * Years, Following, Actual365Fixed(), 6 * Months,
                                       Following, Actual360(), 0.4, discountCurve));
                               return slots.make<Curve>(slot, 0, TARGET(), helpers, Actual365Fixed());
                           });
}

BOOST_AUTO_TEST_CASE(testSpreadedCurvesFollowTheDateOfAPiecewiseCurve)
{
    BOOST_TEST_MESSAGE("Testing spreaded curves on a piecewise curve whose reference date moves...");

    // They work out their spreads' times from the curve's reference date as soon as they're told, so they kept the ones
    // from the date before (#792).  Reading that date doesn't bootstrap the curve, so they have to be told of the new
    // one also where nobody has asked the curve anything else.
    const Date today(10, November, 2026);
    const std::vector<Date> dates = {today + 91, today + 182, today + 365};
    std::vector<Handle<Quote>> spreads;
    for (const Spread spread : {0.001, 0.003, 0.006})
        spreads.emplace_back(ext::make_shared<SimpleQuote>(spread));

    for (const bool ofZeroRates : {true, false})
        for (const bool readBefore : {true, false})
            for (const Integer days : {1, 21})
            {
                const auto slots = std::make_unique<Slots>();
                const auto makeCurve = [&](Size slot) -> ext::shared_ptr<YieldTermStructure>
                {
                    const Handle<YieldTermStructure> curve(ext::make_shared<PiecewiseYieldCurve<Discount, LogLinear>>(
                        0, TARGET(), deposits(*slots, slot), Actual360()));
                    if (ofZeroRates)
                        return ext::make_shared<PiecewiseZeroSpreadedTermStructure>(curve, spreads, dates);
                    return ext::make_shared<InterpolatedPiecewiseForwardSpreadedTermStructure<Linear>>(curve, spreads,
                                                                                                       dates);
                };

                Settings::instance().evaluationDate() = today;
                const auto curve = makeCurve(0);
                if (readBefore)
                    curve->discount(today + 60);
                Settings::instance().evaluationDate() = today + days;

                const auto expected = makeCurve(10);
                for (const Integer day : {60, 120, 270})
                    BOOST_TEST_CONTEXT("spreads on " << (ofZeroRates ? "zero" : "forward") << " rates, the curve "
                                                     << (readBefore ? "" : "not ") << "read before the move by " << days
                                                     << " days, to day " << day)
                    {
                        BOOST_CHECK_SMALL(curve->discount(today + day) / expected->discount(today + day) - 1.0, 1e-10);
                    }
            }
}

BOOST_AUTO_TEST_CASE(testWhatAPiecewiseCurveTellsItsObserversOf)
{
    BOOST_TEST_MESSAGE("Testing what a piecewise curve tells its observers of, calculated and not...");

    const auto check = [](const std::string& name, const auto& curve, SimpleQuote& quote)
    {
        BOOST_TEST_CONTEXT(name)
        {
            curve->forwardFirstNotificationOnly();
            Size told = 0;
            bool reads = true;
            Date date = curve->referenceDate();
            const EagerObserver observer(curve,
                                         [&]()
                                         {
                                             ++told;
                                             if (reads)
                                                 date = curve->referenceDate();
                                         });

            // not calculated, it tells once of a new evaluation date and not of a quote: the reference date is all that
            // anybody has read
            quote.setValue(quote.value() + 0.0001);
            BOOST_CHECK_EQUAL(told, 0);
            Settings::instance().evaluationDate() = Date(11, November, 2026);
            BOOST_CHECK_EQUAL(told, 1);
            BOOST_CHECK_EQUAL(date, Date(11, November, 2026));
            quote.setValue(quote.value() + 0.0001);
            BOOST_CHECK_EQUAL(told, 1);

            // calculated, it tells of both, once each
            curve->nodes();
            quote.setValue(quote.value() + 0.0001);
            BOOST_CHECK_EQUAL(told, 2);
            curve->nodes();
            Settings::instance().evaluationDate() = Date(12, November, 2026);
            BOOST_CHECK_EQUAL(told, 3);
            BOOST_CHECK_EQUAL(date, Date(12, November, 2026));
            quote.setValue(quote.value() + 0.0001);
            BOOST_CHECK_EQUAL(told, 3);

            // frozen, it tells nobody of anything until it's released
            curve->freeze();
            Settings::instance().evaluationDate() = Date(13, November, 2026);
            BOOST_CHECK_EQUAL(told, 3);
            curve->unfreeze();
            BOOST_CHECK_EQUAL(told, 4);
            BOOST_CHECK_EQUAL(date, Date(13, November, 2026));

            // and it doesn't tell again of a date that nobody has read
            reads = false;
            Settings::instance().evaluationDate() = Date(14, November, 2026);
            BOOST_CHECK_EQUAL(told, 5);
            Settings::instance().evaluationDate() = Date(16, November, 2026);
            BOOST_CHECK_EQUAL(told, 5);
            BOOST_CHECK_EQUAL(curve->referenceDate(), Date(16, November, 2026));
            Settings::instance().evaluationDate() = Date(17, November, 2026);
            BOOST_CHECK_EQUAL(told, 6);
        }
    };

    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const auto rate = ext::make_shared<SimpleQuote>(0.03);
    const RateHelpers helpers = {ext::make_shared<DepositRateHelper>(Handle<Quote>(rate), 3 * Months, 2, TARGET(),
                                                                     Following, false, Actual360())};
    check("yield curve", ext::make_shared<PiecewiseYieldCurve<Discount, LogLinear>>(0, TARGET(), helpers, Actual360()),
          *rate);

    Settings::instance().evaluationDate() = Date(10, November, 2026);
    const auto spread = ext::make_shared<SimpleQuote>(0.01);
    const std::vector<ext::shared_ptr<DefaultProbabilityHelper>> creditHelpers = {ext::make_shared<SpreadCdsHelper>(
        Handle<Quote>(spread), 5 * Years, 1, TARGET(), Quarterly, Following, DateGeneration::CDS2015, Actual360(), 0.4,
        Handle<YieldTermStructure>(ext::make_shared<FlatForward>(Date(10, November, 2026), 0.03, Actual365Fixed())))};
    check("default curve",
          ext::make_shared<PiecewiseDefaultCurve<SurvivalProbability, LogLinear>>(0, TARGET(), creditHelpers,
                                                                                  Actual365Fixed()),
          *spread);
}

BOOST_AUTO_TEST_CASE(testLatticeEngineOnACurveWhoseDateMoves)
{
    BOOST_TEST_MESSAGE("Testing a lattice engine on a piecewise curve whose reference date moves...");

    // Given its times, here one a day, the engine builds its tree as soon as it's told.  On a curve of deposits and
    // swaps told before its helpers, moving the evaluation date threw (#793), and otherwise the tree was the old date's
    // (#792).
    const Date today(10, December, 2026), start = today + 30;
    const auto makeSwap = [&](Slots& slots, Size slot, Size firstHelper)
    {
        const Handle<YieldTermStructure> curve(slots.make<PiecewiseYieldCurve<Discount, LogLinear>>(
            slot, 0, TARGET(), depositsAndSwaps(slots, firstHelper), Actual365Fixed()));
        const auto schedule = [&](Frequency frequency)
        {
            return Schedule(start, start + 6 * Months, Period(frequency), TARGET(), ModifiedFollowing,
                            ModifiedFollowing, DateGeneration::Backward, false);
        };
        const auto swap = ext::make_shared<VanillaSwap>(Swap::Payer, 1000000.0, schedule(Annual), 0.04,
                                                        Thirty360(Thirty360::BondBasis), schedule(Semiannual),
                                                        ext::make_shared<Euribor6M>(curve), 0.0, Actual360());
        swap->setPricingEngine(
            ext::make_shared<TreeVanillaSwapEngine>(ext::make_shared<HullWhite>(curve), TimeGrid(250.0 / 365.0, 250)));
        return swap;
    };

    for (const Size slot : {0, 23})
    {
        const auto slots = std::make_unique<Slots>();
        Settings::instance().evaluationDate() = today;
        const auto swap = makeSwap(*slots, slot, 1);
        swap->NPV();
        for (const Integer days : {1, 21})
            BOOST_TEST_CONTEXT(days << " days on, the curve " << (slot == 0 ? "before" : "after")
                                    << " its helpers in memory")
            {
                BOOST_CHECK_NO_THROW(Settings::instance().evaluationDate() = today + days);
                BOOST_CHECK_SMALL(swap->NPV() - makeSwap(*slots, 24, 25)->NPV(), 1e-4);
            }
    }
}

BOOST_AUTO_TEST_CASE(testCurveFromAFixedDateFollowsItsHelpers)
{
    BOOST_TEST_MESSAGE("Testing piecewise curves from a fixed date on helpers that follow the evaluation date...");

    // Unless its reference date moves too, a curve took its pillars again only where the first solve failed, as it does
    // where the last helper ends past the last node.  The five-year swap below ends on the same Monday a day on, and a
    // curve that extrapolates doesn't fail, so the nodes stayed where they were; and the global bootstrap threw (#800).
    const Date today(10, December, 2026), start(14, December, 2026);
    const auto swap =
        [](Integer years, const ext::shared_ptr<SimpleQuote>& quote, Pillar::Choice pillar = Pillar::LastRelevantDate)
    {
        return ext::make_shared<SwapRateHelper>(Handle<Quote>(quote), years * Years, TARGET(), Annual, Unadjusted,
                                                Thirty360(Thirty360::BondBasis), ext::make_shared<Euribor6M>(),
                                                Handle<Quote>(), 0 * Days, Handle<YieldTermStructure>(),
                                                Null<Natural>(), pillar, Date(1, December, 2031));
    };
    const auto helpers = [&](const ext::shared_ptr<SimpleQuote>& lastQuote = ext::make_shared<SimpleQuote>(0.041),
                             Pillar::Choice lastPillar = Pillar::LastRelevantDate)
    {
        RateHelpers result;
        for (const Integer months : {3, 6, 12})
            result.push_back(ext::make_shared<DepositRateHelper>(0.03 + 0.0005 * months, months * Months, 2, TARGET(),
                                                                 Following, false, Actual360()));
        result.push_back(swap(2, ext::make_shared<SimpleQuote>(0.038)));
        result.push_back(swap(3, ext::make_shared<SimpleQuote>(0.039)));
        result.push_back(swap(5, lastQuote, lastPillar));
        return result;
    };
    const auto checkNodes = [](const auto& curve, const auto& expectedCurve, Real tolerance)
    {
        std::vector<std::pair<Date, Real>> nodes;
        BOOST_CHECK_NO_THROW(nodes = curve.nodes());
        const auto expected = expectedCurve.nodes();
        BOOST_CHECK_EQUAL(nodes.size(), expected.size());
        if (nodes.size() != expected.size())
            return;
        for (Size i = 0; i < nodes.size(); ++i)
        {
            BOOST_CHECK_EQUAL(nodes[i].first, expected[i].first);
            BOOST_CHECK_SMALL(nodes[i].second / expected[i].second - 1.0, tolerance);
        }
        BOOST_CHECK_EQUAL(curve.maxDate(), expectedCurve.maxDate());
    };
    const auto check = [&](const std::string& name, const auto& make, Real tolerance)
    {
        for (const bool extrapolates : {true, false})
            for (const Integer days : {1, 7})
                BOOST_TEST_CONTEXT(name << (extrapolates ? ", extrapolating, " : ", ") << days << " days on")
                {
                    Settings::instance().evaluationDate() = today;
                    const auto curve = make();
                    curve->enableExtrapolation(extrapolates);
                    curve->nodes();

                    Settings::instance().evaluationDate() = today + days;
                    checkNodes(*curve, *make(), tolerance);
                }
    };

    typedef PiecewiseYieldCurve<Discount, LogLinear> Curve;
    check("iterative bootstrap", [&]() { return ext::make_shared<Curve>(start, helpers(), Actual360()); }, 1e-10);
    // the last node stays, or the only one, and the curve's last date moves
    check(
        "iterative bootstrap, the last pillar on a given date",
        [&]()
        {
            return ext::make_shared<Curve>(start, helpers(ext::make_shared<SimpleQuote>(0.041), Pillar::CustomDate),
                                           Actual360());
        },
        1e-10);
    check(
        "iterative bootstrap, one swap with its pillar on a given date",
        [&]()
        {
            const RateHelpers one{swap(5, ext::make_shared<SimpleQuote>(0.041), Pillar::CustomDate)};
            return ext::make_shared<Curve>(start, one, Actual360());
        },
        1e-10);
    typedef PiecewiseYieldCurve<ForwardRate, ConvexMonotone, LocalBootstrap> LocalCurve;
    check("local bootstrap", [&]() { return ext::make_shared<LocalCurve>(start, helpers(), Actual360()); }, 1e-9);

    // a curve that couldn't meet a quote when the date moved kept its pillars, and threw with the quote put right too
    BOOST_TEST_CONTEXT("a quote put right after the date moved")
    {
        const auto quote = ext::make_shared<SimpleQuote>(0.041);
        Settings::instance().evaluationDate() = today;
        const Curve curve(start, helpers(quote), Actual360());
        curve.nodes();
        quote->setValue(10.0);
        BOOST_CHECK_THROW(curve.nodes(), Error);
        Settings::instance().evaluationDate() = today + 7;
        BOOST_CHECK_THROW(curve.nodes(), Error);
        quote->setValue(0.041);
        checkNodes(curve, Curve(start, helpers(), Actual360()), 1e-10);
    }

    typedef PiecewiseYieldCurve<SimpleZeroYield, Linear, GlobalBootstrap> GlobalCurve;
    check(
        "global bootstrap",
        [&]()
        {
            return ext::make_shared<GlobalCurve>(start, helpers(), Actual360(), Linear(),
                                                 GlobalCurve::bootstrap_type(1e-12));
        },
        1e-9);
}

BOOST_AUTO_TEST_CASE(testForwardRateRefusalNamesBothTimes)
{
    BOOST_TEST_MESSAGE("Testing that a forward rate's refusal names both of its times...");

    const Date today(15, June, 2026);
    Settings::instance().evaluationDate() = today;
    auto curve = flatRate(today, 0.03, Actual360());

    BOOST_CHECK_EXCEPTION(curve->forwardRate(2.0, 1.0, Continuous), Error, ExpectedErrorMessage("t1 (2) >= t2 (1)"));
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
