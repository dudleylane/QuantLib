/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2001, 2002, 2003 Sadruddin Rejeb
 Copyright (C) 2003 Ferdinando Ametrano
 Copyright (C) 2004, 2005, 2006, 2007, 2009 StatPro Italia srl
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

/*! \file blackscholesprocess.hpp
    \brief Black-Scholes processes
*/

#ifndef quantlib_black_scholes_process_hpp
#define quantlib_black_scholes_process_hpp

#include <ql/processes/eulerdiscretization.hpp>
#include <ql/quote.hpp>
#include <ql/stochasticprocess.hpp>
#include <ql/termstructures/volatility/equityfx/blackvoltermstructure.hpp>
#include <ql/termstructures/volatility/equityfx/localvoltermstructure.hpp>
#include <ql/termstructures/yieldtermstructure.hpp>
#include <ql/time/daycounter.hpp>
#include <utility>

namespace QuantLib
{

    class LocalConstantVol;
    class LocalVolCurve;

    namespace detail
    {
        /*! Takes the time a day counter gives a date from a reference date, the risk-free curve's, to the time
            another day counter gives the same date from the other structure's own reference date where that is the
            later one, 0 before it (#559), and from the first reference date otherwise (#520). Between whole days the
            other time is linear in the first. What a structure that starts before the first reference date ran
            before it is left out (#568).

            It is the identity where the two day counters count days alike, by name, and the other structure starts
            on or before the first reference date, and wherever the first one's year fraction isn't strictly
            increasing in the date, so that a time can be the time of several dates. It isn't the identity only
            where the first one is Actual/360, Actual/364, Actual/365.25, Actual/365 (Fixed) or Actual/366, each
            without the last day, or Actual/Actual (ISDA), and the other one is another or starts later.

            Its slope, the other day counter's time per unit of the first one's, is 0 before a later start and,
            from it, constant within each calendar year where the other one is one of those too. On a day counter
            that counts days in lumps, such as 30/360 or Business/252, it jumps from one day to the next.
        */
        class ClockMap
        {
          public:
            ClockMap() = default;
            /*! \p reference is the first structure's reference date and \p start the other one's; the other time
                runs from the later of the two.
            */
            ClockMap(const DayCounter& from, const Date& reference, DayCounter to, const Date& start);
            bool isIdentity() const { return kind_ == Identity; }
            /*! whether it isn't the identity and its slope is constant within each calendar year, from a later
                start
            */
            bool hasEvenSlope() const { return evenSlope_; }
            //! the other day counter's time of the date whose time is \p t
            Time operator()(Time t) const;
            /*! the slope of the map on the day that holds \p t, the one starting at \p t where \p t is the time of
                a whole day: the other day counter's time of that day per unit of the first one's
            */
            Real slope(Time t) const;
            /*! the other day counter's time between the dates of \p t1 and \p t2 per unit of the first one's, the
                slope on the day that holds \p t1 where they are equal; 1 where the map is the identity
            */
            Real slope(Time t1, Time t2) const;

          private:
            enum Kind
            {
                Identity,
                ActualN,
                ActualActualISDA
            };
            Kind kind_ = Identity;
            bool evenSlope_ = false;
            Real daysPerYear_ = 0.0;
            Date reference_, start_;
            DayCounter from_, to_;
            // the whole day and the fraction of a day after it whose time is t; within 1e-9 days of a whole day,
            // that day
            std::pair<Date, Real> date(Time t) const;
            // the other day counter's time of d from start_, 0 before a later start
            Time otherTime(const Date& d) const;
        };
    }

    //! Generalized Black-Scholes stochastic process
    /*! This class describes the stochastic process \f$ S \f$ governed by
        \f[
            d\ln S(t) = (r(t) - q(t) - \frac{\sigma(t, S)^2}{2}) dt
                     + \sigma dW_t.
        \f]

        \warning while the interface is expressed in terms of \f$ S \f$,
                 the internal calculations work on \f$ ln S \f$.

        Its time is the risk-free curve's: the year fraction its day counter gives a date from its reference date.
        Where the dividend curve or the volatility counts days otherwise or starts later, the process reads it at
        its own time of the date of each time, as detail::ClockMap maps it, where the risk-free day counter's year
        fraction is strictly increasing in the date (Actual/360, Actual/364, Actual/365.25, Actual/365 (Fixed) or
        Actual/366, each without the last day, or Actual/Actual (ISDA)):
        - over a span, the dividend curve's forward and the variance, in expectation(), variance() and evolve() for a
          volatility that doesn't depend on the strike: between the span's two dates, from the structure's own
          reference date where it starts after the risk-free curve, with none of it before (#559), and from the
          risk-free curve's otherwise (#520);
        - at an instant, the dividend yield in drift() and the local volatility in diffusion(): at the date's time
          on the structure's own day counter from the risk-free curve's reference date, per year of the risk-free
          curve's, only where the structure counts each day of a calendar year alike too, as those day counters do.
          On a day counter that counts days in lumps, such as 30/360 or Business/252, the rate at an instant jumps
          from one day to the next, and a discretization that samples it once in a step would take the step's
          variance from one day; there these reads stay at the risk-free time. A structure that starts later is
          read at an instant as from the risk-free curve's reference date: held at 0 before its start, a
          discretization that samples each step's start would take no variance for a whole step that starts before
          the volatility does (#569).
        With another risk-free day counter, the process reads every structure at the risk-free time, on the
        structure's own day counter, wherever it starts.

        \ingroup processes
    */
    class GeneralizedBlackScholesProcess : public StochasticProcess1D
    {
      public:
        GeneralizedBlackScholesProcess(
            Handle<Quote> x0,
            Handle<YieldTermStructure> dividendTS,
            Handle<YieldTermStructure> riskFreeTS,
            Handle<BlackVolTermStructure> blackVolTS,
            const ext::shared_ptr<discretization>& d = ext::shared_ptr<discretization>(new EulerDiscretization),
            bool forceDiscretization = false);

        GeneralizedBlackScholesProcess(Handle<Quote> x0,
                                       Handle<YieldTermStructure> dividendTS,
                                       Handle<YieldTermStructure> riskFreeTS,
                                       Handle<BlackVolTermStructure> blackVolTS,
                                       Handle<LocalVolTermStructure> localVolTS);

        //! \name StochasticProcess1D interface
        //@{
        Real x0() const override;
        /*! \todo revise extrapolation */
        Real drift(Time t, Real x) const override;
        /*! \todo revise extrapolation */
        Real diffusion(Time t, Real x) const override;
        Real apply(Real x0, Real dx) const override;
        /*! \warning in general raises a "not implemented" exception.
                     It should be rewritten to return the expectation E(S)
                     of the process, not exp(E(log S)).
        */
        Real expectation(Time t0, Real x0, Time dt) const override;
        Real stdDeviation(Time t0, Real x0, Time dt) const override;
        Real variance(Time t0, Real x0, Time dt) const override;
        Real evolve(Time t0, Real x0, Time dt, Real dw) const override;
        //@}
        Time time(const Date&) const override;
        //! \name Observer interface
        //@{
        void update() override;
        //@}
        //! \name Inspectors
        //@{
        const Handle<Quote>& stateVariable() const;
        const Handle<YieldTermStructure>& dividendYield() const;
        const Handle<YieldTermStructure>& riskFreeRate() const;
        const Handle<BlackVolTermStructure>& blackVolatility() const;
        /*! The local volatility passed to the constructor, if any, or one derived from the Black volatility.
            A derived one is rebuilt at most once after each notification of this process, at the first call.
            Derived from a BlackConstantVol or a BlackVarianceCurve, it is rebuilt, and the handle relinked and
            its observers notified, only if the Black volatility object, or a BlackConstantVol's reference date
            or value, differs from the one it was built from, if a copy of this process, which shares the handle,
            has relinked it since, or if extrapolation has been enabled on it.
        */
        const Handle<LocalVolTermStructure>& localVolatility() const;
        /*! The maps from the risk-free curve's time of a date to the dividend curve's, the Black volatility's and
            the local volatility's time of the same date, from each one's own reference date where it starts after
            the risk-free curve (#520, #559), set at the first call after each notification of this process. The
            process reads each structure over a span through its map, and so do the finite-difference operators and
            meshers built on it.
        */
        const detail::ClockMap& dividendClock() const;
        const detail::ClockMap& volatilityClock() const;
        const detail::ClockMap& localVolClock() const;
        //@}
      private:
        Handle<Quote> x0_;
        Handle<YieldTermStructure> riskFreeRate_, dividendYield_;
        Handle<BlackVolTermStructure> blackVolatility_;
        Handle<LocalVolTermStructure> externalLocalVolTS_;
        bool forceDiscretization_;
        bool hasExternalLocalVol_;
        mutable RelinkableHandle<LocalVolTermStructure> localVolatility_;
        mutable bool updated_, isStrikeIndependent_;
        // What the local volatility linked above was built from: the BlackConstantVol or BlackVarianceCurve,
        // the object this process linked, and a BlackConstantVol's reference date and value. Weak pointers,
        // so that neither keeps an object alive nor matches a later object at the same address.
        mutable ext::weak_ptr<BlackVolTermStructure> localVolSource_;
        mutable ext::weak_ptr<LocalVolTermStructure> localVolLinked_;
        mutable Date localVolDate_;
        mutable Volatility localVolValue_ = 0.0;
        // The dividend curve's, the Black volatility's and the local volatility's clocks against the risk-free
        // curve's, set at the first read after each notification of this process (#520): for reads over a span,
        // from each structure's own reference date where it is the later (#559), and for the reads at an instant,
        // from the risk-free curve's (#569).
        mutable detail::ClockMap dividendClock_, volatilityClock_, localVolClock_;
        mutable detail::ClockMap dividendInstantClock_, localVolInstantClock_;
        mutable bool clocksUpdated_ = false;
        void updateClocks() const;
        // the logarithm of the dividend curve's discount at t1 over the one at t2, between their dates on clock
        Real dividendLogGrowth(const detail::ClockMap& clock, Time t1, Time t2) const;
    };

    //! Black-Scholes (1973) stochastic process
    /*! This class describes the stochastic process \f$ S \f$ for a stock
        given by
        \f[
            d\ln S(t) = (r(t) - \frac{\sigma(t, S)^2}{2}) dt + \sigma dW_t.
        \f]

        The dividend yield is a curve flat at 0 that starts where the
        risk-free curve does, whatever its handle is linked to, so it adds no
        date of its own to those the engines time an option from (#763).

        \warning while the interface is expressed in terms of \f$ S \f$,
                 the internal calculations work on \f$ ln S \f$.

        \ingroup processes
    */
    class BlackScholesProcess : public GeneralizedBlackScholesProcess
    {
      public:
        BlackScholesProcess(
            const Handle<Quote>& x0,
            const Handle<YieldTermStructure>& riskFreeTS,
            const Handle<BlackVolTermStructure>& blackVolTS,
            const ext::shared_ptr<discretization>& d = ext::shared_ptr<discretization>(new EulerDiscretization),
            bool forceDiscretization = false);
    };

    //! Merton (1973) extension to the Black-Scholes stochastic process
    /*! This class describes the stochastic process ln(S) for a stock or
        stock index paying a continuous dividend yield given by
        \f[
            d\ln S(t, S) = (r(t) - q(t) - \frac{\sigma(t, S)^2}{2}) dt
                     + \sigma dW_t.
        \f]

        \ingroup processes
    */
    class BlackScholesMertonProcess : public GeneralizedBlackScholesProcess
    {
      public:
        BlackScholesMertonProcess(
            const Handle<Quote>& x0,
            const Handle<YieldTermStructure>& dividendTS,
            const Handle<YieldTermStructure>& riskFreeTS,
            const Handle<BlackVolTermStructure>& blackVolTS,
            const ext::shared_ptr<discretization>& d = ext::shared_ptr<discretization>(new EulerDiscretization),
            bool forceDiscretization = false);
    };

    //! Black (1976) stochastic process
    /*! This class describes the stochastic process \f$ S \f$ for a
        forward or futures contract given by
        \f[
            d\ln S(t) = -\frac{\sigma(t, S)^2}{2} dt + \sigma dW_t.
        \f]

        \warning while the interface is expressed in terms of \f$ S \f$,
                 the internal calculations work on \f$ ln S \f$.

        \ingroup processes
    */
    class BlackProcess : public GeneralizedBlackScholesProcess
    {
      public:
        BlackProcess(
            const Handle<Quote>& x0,
            const Handle<YieldTermStructure>& riskFreeTS,
            const Handle<BlackVolTermStructure>& blackVolTS,
            const ext::shared_ptr<discretization>& d = ext::shared_ptr<discretization>(new EulerDiscretization),
            bool forceDiscretization = false);
    };

    //! Garman-Kohlhagen (1983) stochastic process
    /*! This class describes the stochastic process \f$ S \f$ for an exchange
        rate given by
        \f[
            d\ln S(t) = (r(t) - r_f(t) - \frac{\sigma(t, S)^2}{2}) dt
                     + \sigma dW_t.
        \f]

        \warning while the interface is expressed in terms of \f$ S \f$,
                 the internal calculations work on \f$ ln S \f$.

        \ingroup processes
    */
    class GarmanKohlagenProcess : public GeneralizedBlackScholesProcess
    {
      public:
        GarmanKohlagenProcess(
            const Handle<Quote>& x0,
            const Handle<YieldTermStructure>& foreignRiskFreeTS,
            const Handle<YieldTermStructure>& domesticRiskFreeTS,
            const Handle<BlackVolTermStructure>& blackVolTS,
            const ext::shared_ptr<discretization>& d = ext::shared_ptr<discretization>(new EulerDiscretization),
            bool forceDiscretization = false);
    };

}


#endif
