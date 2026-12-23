/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003 Ferdinando Ametrano
 Copyright (C) 2001, 2002, 2003 Sadruddin Rejeb
 Copyright (C) 2004, 2005, 2006, 2007 StatPro Italia srl
 Copyright (C) 2015 Peter Caspers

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

#include <ql/processes/blackscholesprocess.hpp>
#include <ql/termstructures/volatility/equityfx/localconstantvol.hpp>
#include <ql/termstructures/volatility/equityfx/localvolcurve.hpp>
#include <ql/termstructures/volatility/equityfx/localvolsurface.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/time/calendars/nullcalendar.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual364.hpp>
#include <ql/time/daycounters/actual36525.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/time/daycounters/actual366.hpp>
#include <ql/time/daycounters/actualactual.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>


namespace QuantLib
{

    namespace detail
    {

        namespace
        {
            // The day counters whose year fraction is strictly increasing in the date, and counts every day of a
            // calendar year alike: the Actual/N ones without the last day, a day being 1/N of a year, with N, and
            // Actual/Actual (ISDA), with 0.
            bool countsDaysEvenly(const DayCounter& dc, Real& daysPerYear)
            {
                const std::string name = dc.name();
                const std::pair<DayCounter, Real> actualN[] = {{Actual360(), 360.0},
                                                               {Actual364(), 364.0},
                                                               {Actual36525(), 365.25},
                                                               {Actual365Fixed(), 365.0},
                                                               {Actual366(), 366.0}};
                for (const auto& [actual, n] : actualN)
                {
                    if (name == actual.name())
                    {
                        daysPerYear = n;
                        return true;
                    }
                }
                daysPerYear = 0.0;
                return name == ActualActual(ActualActual::ISDA).name();
            }
        }

        ClockMap::ClockMap(const DayCounter& from, const Date& reference, DayCounter to, const Date& start)
        : reference_(reference), start_(std::max(reference, start)), from_(from), to_(std::move(to))
        {
            if (from_.empty() || to_.empty() || (from_ == to_ && start_ == reference_))
                return;
            Real daysPerYear;
            if (!countsDaysEvenly(from_, daysPerYear))
                return;
            kind_ = daysPerYear > 0.0 ? ActualN : ActualActualISDA;
            daysPerYear_ = daysPerYear;
            Real unused;
            evenSlope_ = countsDaysEvenly(to_, unused);
        }

        std::pair<Date, Real> ClockMap::date(Time t) const
        {
            Real days;
            if (kind_ == ActualN)
            {
                days = t * daysPerYear_;
            }
            else
            {
                // Actual/Actual (ISDA) counts each day as a year's 1/365 or 1/366, by the calendar year it is in
                Year y = reference_.year();
                Date start = reference_;
                Time left = t;
                for (;;)
                {
                    const Real daysInYear = Date::isLeap(y) ? 366.0 : 365.0;
                    if (y == Date::maxDate().year())
                    {
                        days = (start - reference_) + left * daysInYear;
                        break;
                    }
                    const Date next(1, January, y + 1);
                    const Time span = (next - start) / daysInYear;
                    if (left < span)
                    {
                        days = (start - reference_) + left * daysInYear;
                        break;
                    }
                    left -= span;
                    start = next;
                    ++y;
                }
            }
            // a whole day and the next one within the dates there are
            QL_REQUIRE(days > static_cast<Real>(Date::minDate() - reference_) - 1.0 &&
                           days < static_cast<Real>(Date::maxDate() - reference_),
                       "time " << t << " from " << reference_ << " is beyond the dates there are");
            const Real whole = std::round(days);
            if (std::fabs(days - whole) <= 1.0e-9)
                return {reference_ + static_cast<Date::serial_type>(whole), 0.0};
            const Real before = std::floor(days);
            return {reference_ + static_cast<Date::serial_type>(before), days - before};
        }

        Time ClockMap::otherTime(const Date& d) const
        {
            // a structure that starts later has run nothing before its start (#559)
            if (start_ > reference_ && d < start_)
                return 0.0;
            return to_.yearFraction(start_, d);
        }

        Time ClockMap::operator()(Time t) const
        {
            if (kind_ == Identity)
                return t;
            const auto [d, fraction] = date(t);
            const Time s = otherTime(d);
            if (fraction == 0.0)
                return s;
            return s + fraction * (otherTime(d + 1) - s);
        }

        Real ClockMap::slope(Time t) const
        {
            if (kind_ == Identity)
                return 1.0;
            const Date d = date(t).first;
            return (otherTime(d + 1) - otherTime(d)) /
                   (from_.yearFraction(reference_, d + 1) - from_.yearFraction(reference_, d));
        }

        Real ClockMap::slope(Time t1, Time t2) const
        {
            if (kind_ == Identity)
                return 1.0;
            if (t2 == t1)
                return slope(t1);
            return ((*this)(t2) - (*this)(t1)) / (t2 - t1);
        }

    }

    GeneralizedBlackScholesProcess::GeneralizedBlackScholesProcess(Handle<Quote> x0,
                                                                   Handle<YieldTermStructure> dividendTS,
                                                                   Handle<YieldTermStructure> riskFreeTS,
                                                                   Handle<BlackVolTermStructure> blackVolTS,
                                                                   Handle<LocalVolTermStructure> localVolTS)
    : StochasticProcess1D(ext::make_shared<EulerDiscretization>()), x0_(std::move(x0)),
      riskFreeRate_(std::move(riskFreeTS)), dividendYield_(std::move(dividendTS)),
      blackVolatility_(std::move(blackVolTS)), externalLocalVolTS_(std::move(localVolTS)), forceDiscretization_(false),
      hasExternalLocalVol_(true), updated_(false), isStrikeIndependent_(false)
    {
        registerWith(x0_);
        registerWith(riskFreeRate_);
        registerWith(dividendYield_);
        registerWith(blackVolatility_);
        registerWith(externalLocalVolTS_);
    }

    GeneralizedBlackScholesProcess::GeneralizedBlackScholesProcess(Handle<Quote> x0,
                                                                   Handle<YieldTermStructure> dividendTS,
                                                                   Handle<YieldTermStructure> riskFreeTS,
                                                                   Handle<BlackVolTermStructure> blackVolTS,
                                                                   const ext::shared_ptr<discretization>& disc,
                                                                   bool forceDiscretization)
    : StochasticProcess1D(disc), x0_(std::move(x0)), riskFreeRate_(std::move(riskFreeTS)),
      dividendYield_(std::move(dividendTS)), blackVolatility_(std::move(blackVolTS)),
      forceDiscretization_(forceDiscretization), hasExternalLocalVol_(false), updated_(false),
      isStrikeIndependent_(false)
    {
        registerWith(x0_);
        registerWith(riskFreeRate_);
        registerWith(dividendYield_);
        registerWith(blackVolatility_);
    }

    Real GeneralizedBlackScholesProcess::x0() const
    {
        return x0_->value();
    }

    Real GeneralizedBlackScholesProcess::drift(Time t, Real x) const
    {
        Real sigma = diffusion(t, x);
        // we could be more anticipatory if we know the right dt
        // for which the drift will be used
        Time t1 = t + 0.0001;
        // an instantaneous read: mapped only where the map's slope is constant within each calendar year (#520),
        // from the risk-free curve's reference date (#569)
        if (!clocksUpdated_)
            updateClocks();
        if (!dividendInstantClock_.hasEvenSlope())
            return riskFreeRate_->forwardRate(t, t1, Continuous, NoFrequency, true).rate() -
                   dividendYield_->forwardRate(t, t1, Continuous, NoFrequency, true).rate() - 0.5 * sigma * sigma;
        return riskFreeRate_->forwardRate(t, t1, Continuous, NoFrequency, true).rate() -
               dividendLogGrowth(dividendInstantClock_, t, t1) / (t1 - t) - 0.5 * sigma * sigma;
    }

    Real GeneralizedBlackScholesProcess::diffusion(Time t, Real x) const
    {
        // an instantaneous read: mapped only where the map's slope is constant within each calendar year (#520),
        // from the risk-free curve's reference date (#569)
        if (!clocksUpdated_)
            updateClocks();
        const detail::ClockMap& clock = localVolInstantClock_;
        if (!clock.hasEvenSlope())
            return localVolatility()->localVol(t, x, true);
        // the local volatility at the date's time on its own day counter, per year of the risk-free curve's
        return localVolatility()->localVol(clock(t), x, true) * std::sqrt(clock.slope(t));
    }

    Real GeneralizedBlackScholesProcess::apply(Real x0, Real dx) const
    {
        return x0 * std::exp(dx);
    }

    Real GeneralizedBlackScholesProcess::expectation(Time t0, Real x0, Time dt) const
    {
        localVolatility(); // trigger update
        if (isStrikeIndependent_ && !forceDiscretization_)
        {
            // exact value for curves
            if (dividendClock().isIdentity())
                return x0 *
                       std::exp(dt * (riskFreeRate_->forwardRate(t0, t0 + dt, Continuous, NoFrequency, true).rate() -
                                      dividendYield_->forwardRate(t0, t0 + dt, Continuous, NoFrequency, true).rate()));
            return x0 * std::exp(dt * riskFreeRate_->forwardRate(t0, t0 + dt, Continuous, NoFrequency, true).rate() -
                                 dividendLogGrowth(dividendClock(), t0, t0 + dt));
        }
        else
        {
            QL_FAIL("not implemented");
        }
    }

    Real GeneralizedBlackScholesProcess::stdDeviation(Time t0, Real x0, Time dt) const
    {
        localVolatility(); // trigger update
        if (isStrikeIndependent_ && !forceDiscretization_)
        {
            // exact value for curves
            return std::sqrt(variance(t0, x0, dt));
        }
        else
        {
            return discretization_->diffusion(*this, t0, x0, dt);
        }
    }

    Real GeneralizedBlackScholesProcess::variance(Time t0, Real x0, Time dt) const
    {
        localVolatility(); // trigger update
        if (isStrikeIndependent_ && !forceDiscretization_)
        {
            // exact value for curves
            const detail::ClockMap& clock = volatilityClock();
            if (clock.isIdentity())
                return blackVolatility_->blackVariance(t0 + dt, 0.01) - blackVolatility_->blackVariance(t0, 0.01);
            return blackVolatility_->blackVariance(clock(t0 + dt), 0.01) -
                   blackVolatility_->blackVariance(clock(t0), 0.01);
        }
        else
        {
            return discretization_->variance(*this, t0, x0, dt);
        }
    }

    Real GeneralizedBlackScholesProcess::evolve(Time t0, Real x0, Time dt, Real dw) const
    {
        localVolatility(); // trigger update
        if (isStrikeIndependent_ && !forceDiscretization_)
        {
            // exact value for curves
            Real var = variance(t0, x0, dt);
            Real drift;
            if (dividendClock().isIdentity())
                drift = (riskFreeRate_->forwardRate(t0, t0 + dt, Continuous, NoFrequency, true).rate() -
                         dividendYield_->forwardRate(t0, t0 + dt, Continuous, NoFrequency, true).rate()) *
                            dt -
                        0.5 * var;
            else
                drift = riskFreeRate_->forwardRate(t0, t0 + dt, Continuous, NoFrequency, true).rate() * dt -
                        dividendLogGrowth(dividendClock(), t0, t0 + dt) - 0.5 * var;
            return apply(x0, std::sqrt(var) * dw + drift);
        }
        else
            return apply(x0, discretization_->drift(*this, t0, x0, dt) + stdDeviation(t0, x0, dt) * dw);
    }

    Time GeneralizedBlackScholesProcess::time(const Date& d) const
    {
        return riskFreeRate_->dayCounter().yearFraction(riskFreeRate_->referenceDate(), d);
    }

    void GeneralizedBlackScholesProcess::update()
    {
        updated_ = false;
        clocksUpdated_ = false;
        StochasticProcess1D::update();
    }

    void GeneralizedBlackScholesProcess::updateClocks() const
    {
        // An empty handle, which the reads would refuse anyway, keeps the identity, so that a read that doesn't
        // need a structure doesn't fail on it.
        dividendClock_ = volatilityClock_ = localVolClock_ = detail::ClockMap();
        dividendInstantClock_ = localVolInstantClock_ = detail::ClockMap();
        if (!riskFreeRate_.empty())
        {
            // Over a span, a structure that starts after the risk-free curve is read from its own reference date
            // (#559); at an instant, every structure is read from the risk-free curve's (#569).
            const DayCounter riskFreeDayCounter = riskFreeRate_->dayCounter();
            const Date reference = riskFreeRate_->referenceDate();
            if (!dividendYield_.empty())
            {
                const DayCounter dayCounter = dividendYield_->dayCounter();
                dividendClock_ =
                    detail::ClockMap(riskFreeDayCounter, reference, dayCounter, dividendYield_->referenceDate());
                dividendInstantClock_ = detail::ClockMap(riskFreeDayCounter, reference, dayCounter, reference);
            }
            if (!blackVolatility_.empty())
                volatilityClock_ = detail::ClockMap(riskFreeDayCounter, reference, blackVolatility_->dayCounter(),
                                                    blackVolatility_->referenceDate());
            // the local volatility passed to the constructor, or the one derived from the Black volatility
            if (hasExternalLocalVol_ || !blackVolatility_.empty())
            {
                const Handle<LocalVolTermStructure>& localVol = localVolatility();
                if (!localVol.empty())
                {
                    const DayCounter dayCounter = localVol->dayCounter();
                    localVolClock_ =
                        detail::ClockMap(riskFreeDayCounter, reference, dayCounter, localVol->referenceDate());
                    localVolInstantClock_ = detail::ClockMap(riskFreeDayCounter, reference, dayCounter, reference);
                }
            }
        }
        clocksUpdated_ = true;
    }

    const detail::ClockMap& GeneralizedBlackScholesProcess::dividendClock() const
    {
        if (!clocksUpdated_)
            updateClocks();
        return dividendClock_;
    }

    const detail::ClockMap& GeneralizedBlackScholesProcess::volatilityClock() const
    {
        if (!clocksUpdated_)
            updateClocks();
        return volatilityClock_;
    }

    const detail::ClockMap& GeneralizedBlackScholesProcess::localVolClock() const
    {
        if (!clocksUpdated_)
            updateClocks();
        return localVolClock_;
    }

    Real GeneralizedBlackScholesProcess::dividendLogGrowth(const detail::ClockMap& clock, Time t1, Time t2) const
    {
        return std::log(dividendYield_->discount(clock(t1), true) / dividendYield_->discount(clock(t2), true));
    }

    const Handle<Quote>& GeneralizedBlackScholesProcess::stateVariable() const
    {
        return x0_;
    }

    const Handle<YieldTermStructure>& GeneralizedBlackScholesProcess::dividendYield() const
    {
        return dividendYield_;
    }

    const Handle<YieldTermStructure>& GeneralizedBlackScholesProcess::riskFreeRate() const
    {
        return riskFreeRate_;
    }

    const Handle<BlackVolTermStructure>& GeneralizedBlackScholesProcess::blackVolatility() const
    {
        return blackVolatility_;
    }

    const Handle<LocalVolTermStructure>& GeneralizedBlackScholesProcess::localVolatility() const
    {
        if (hasExternalLocalVol_)
            return externalLocalVolTS_;

        if (!updated_)
        {
            isStrikeIndependent_ = true;

            // The local volatility linked for a BlackConstantVol or a BlackVarianceCurve is kept while it is
            // what a rebuild would link: built from the same Black volatility object (and, for a constant one,
            // from the same reference date and value), still the handle's current link (copies of a process
            // share the link, so another copy may have relinked it), and without extrapolation enabled on it.
            const auto unchanged = [this](const auto& source)
            {
                if (localVolatility_.empty())
                    return false;
                const ext::shared_ptr<LocalVolTermStructure>& current = localVolatility_.currentLink();
                return !current->allowsExtrapolation() && localVolLinked_.lock() == current &&
                       localVolSource_.lock() == source;
            };
            const auto relink = [this](const auto& source, const ext::shared_ptr<LocalVolTermStructure>& localVol)
            {
                localVolatility_.linkTo(localVol);
                localVolSource_ = source;
                localVolLinked_ = localVol;
            };

            // constant Black vol?
            ext::shared_ptr<BlackConstantVol> constVol =
                ext::dynamic_pointer_cast<BlackConstantVol>(*blackVolatility());
            if (constVol != nullptr)
            {
                // ok, the local vol is constant too.
                const Date referenceDate = constVol->referenceDate();
                const Volatility vol = constVol->blackVol(0.0, x0_->value());
                if (!unchanged(constVol) || referenceDate != localVolDate_ ||
                    std::memcmp(&vol, &localVolValue_, sizeof(Volatility)) != 0)
                {
                    relink(constVol, ext::make_shared<LocalConstantVol>(referenceDate, vol, constVol->dayCounter()));
                    localVolDate_ = referenceDate;
                    localVolValue_ = vol;
                }
                updated_ = true;
                return localVolatility_;
            }

            // ok, so it's not constant. Maybe it's strike-independent?
            ext::shared_ptr<BlackVarianceCurve> volCurve =
                ext::dynamic_pointer_cast<BlackVarianceCurve>(*blackVolatility());
            if (volCurve != nullptr)
            {
                // ok, we can use the optimized algorithm; LocalVolCurve reads the curve as it goes.
                if (!unchanged(volCurve))
                    relink(volCurve, ext::make_shared<LocalVolCurve>(Handle<BlackVarianceCurve>(volCurve)));
                updated_ = true;
                return localVolatility_;
            }

            // ok, so it's strike-dependent. Never mind.
            localVolatility_.linkTo(
                ext::make_shared<LocalVolSurface>(blackVolatility_, riskFreeRate_, dividendYield_, x0_->value()));
            updated_ = true;
            isStrikeIndependent_ = false;
            return localVolatility_;
        }
        else
        {
            return localVolatility_;
        }
    }


    // specific models

    namespace
    {
        // A dividend yield of 0 from the risk-free curve's reference date, whatever that handle is linked to, or from
        // the evaluation date while it is empty.  A curve from the evaluation date would start before a risk-free curve
        // and a volatility from a settlement date, and an engine that times the option from the earliest of the three
        // would count the days before those two start, over which nothing runs (#763).
        class NoDividendYield : public FlatForward
        {
          public:
            explicit NoDividendYield(const Handle<YieldTermStructure>& riskFreeTS)
            : FlatForward(0, NullCalendar(), 0.0, Actual365Fixed()), riskFreeTS_(riskFreeTS)
            {
                registerWith(riskFreeTS_);
            }

            // Flattened for the cost: an engine reads this several times a price, and the handle's dereference, which
            // checks again that it isn't empty, is a call otherwise.
            [[gnu::flatten]] const Date& referenceDate() const override
            {
                return riskFreeTS_.empty() ? FlatForward::referenceDate() : riskFreeTS_->referenceDate();
            }

            // Only the date comes from the risk-free curve, so a move of its rates isn't passed on: the process hears
            // of it from that curve, and would tell every engine on it a second time.  The evaluation date counts too,
            // since a bootstrapped curve tells its observers that it moves before it has.
            void update() override
            {
                const Date evaluationDate = Settings::instance().evaluationDate().value();
                Date start;
                try
                {
                    start = referenceDate();
                }
                catch (Error&)
                {
                    // the risk-free curve has no date yet
                }
                if (start != start_ || evaluationDate != evaluationDate_)
                {
                    start_ = start;
                    evaluationDate_ = evaluationDate;
                    FlatForward::update();
                }
            }

          private:
            Handle<YieldTermStructure> riskFreeTS_;
            Date start_, evaluationDate_; // when last updated
        };
    }

    BlackScholesProcess::BlackScholesProcess(const Handle<Quote>& x0,
                                             const Handle<YieldTermStructure>& riskFreeTS,
                                             const Handle<BlackVolTermStructure>& blackVolTS,
                                             const ext::shared_ptr<discretization>& d,
                                             bool forceDiscretization)
    : GeneralizedBlackScholesProcess(x0,
                                     Handle<YieldTermStructure>(ext::make_shared<NoDividendYield>(riskFreeTS)),
                                     riskFreeTS,
                                     blackVolTS,
                                     d,
                                     forceDiscretization)
    {
    }


    BlackScholesMertonProcess::BlackScholesMertonProcess(const Handle<Quote>& x0,
                                                         const Handle<YieldTermStructure>& dividendTS,
                                                         const Handle<YieldTermStructure>& riskFreeTS,
                                                         const Handle<BlackVolTermStructure>& blackVolTS,
                                                         const ext::shared_ptr<discretization>& d,
                                                         bool forceDiscretization)
    : GeneralizedBlackScholesProcess(x0, dividendTS, riskFreeTS, blackVolTS, d, forceDiscretization)
    {
    }


    BlackProcess::BlackProcess(const Handle<Quote>& x0,
                               const Handle<YieldTermStructure>& riskFreeTS,
                               const Handle<BlackVolTermStructure>& blackVolTS,
                               const ext::shared_ptr<discretization>& d,
                               bool forceDiscretization)
    : GeneralizedBlackScholesProcess(x0, riskFreeTS, riskFreeTS, blackVolTS, d, forceDiscretization)
    {
    }


    GarmanKohlagenProcess::GarmanKohlagenProcess(const Handle<Quote>& x0,
                                                 const Handle<YieldTermStructure>& foreignRiskFreeTS,
                                                 const Handle<YieldTermStructure>& domesticRiskFreeTS,
                                                 const Handle<BlackVolTermStructure>& blackVolTS,
                                                 const ext::shared_ptr<discretization>& d,
                                                 bool forceDiscretization)
    : GeneralizedBlackScholesProcess(x0, foreignRiskFreeTS, domesticRiskFreeTS, blackVolTS, d, forceDiscretization)
    {
    }

}
