/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2009 Roland Lichters
 Copyright (C) 2009 Ferdinando Ametrano
 Copyright (C) 2014 Peter Caspers
 Copyright (C) 2017 Joseph Jeisman
 Copyright (C) 2017 Fabrice Lecuyer
 Copyright (C) 2025 Paolo D'Elia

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

/*! \file overnightindexedcoupon.hpp
    \brief coupon paying the compounded daily overnight rate
*/

#ifndef quantlib_overnight_indexed_coupon_hpp
#define quantlib_overnight_indexed_coupon_hpp

#include <ql/cashflows/couponpricer.hpp>
#include <ql/cashflows/floatingratecoupon.hpp>
#include <ql/cashflows/rateaveraging.hpp>
#include <ql/indexes/iborindex.hpp>
#include <ql/time/schedule.hpp>


namespace QuantLib
{

    class OvernightIndexedCouponPricer;
    class CompoundingOvernightIndexedCouponPricer;

    //! overnight coupon
    /*! %Coupon paying the interest, depending on the averaging convention,
        due to daily overnight fixings.

        Its rate is compounded or averaged, and annualised, on its index's
        day counter, as the fixings are; its own day counter, the index's
        unless another is given, scales its amounts.

        \warning telescopicValueDates optimizes the schedule for calculation
        speed: the coupon keeps the value dates of a front stub, from the start
        of its rate computation period to 7 business days past that start or the
        evaluation date at construction, whichever is later, and of a back stub,
        from the business day before its lockout, or before the period's end
        without one, to that end. Where the two don't meet, one period runs from
        the front stub's last value date to the back stub's first, and its
        forecast is taken from the curve's discount factors at those dates. The
        inspectors give the coupon's own dates. The pricers take its dense dates
        (denseDates()), built on first use, once that period's fixing date is on
        or before the evaluation date (pricingDates()), so an aged coupon takes
        each fixing stored for the period; an averaged coupon priced without the
        approximation, as BlackAveragingOvernightIndexedCouponPricer prices it,
        and caps and floors on each day's rate on the Black pricers are priced
        on them always. A compounded coupon with a nonzero spread compounded
        daily is priced day by day, so it builds all its value dates whatever
        telescopicValueDates says.
    */
    class OvernightIndexedCoupon : public FloatingRateCoupon
    {
      public:
        //! the dates a coupon's fixings are taken on and applied over, and its accrual periods
        struct Dates
        {
            //! value dates for the rates to be compounded
            std::vector<Date> valueDates;
            //! interest dates, the rate computation period's with or without observation shift
            std::vector<Date> interestDates;
            //! fixing dates for the rates to be compounded
            std::vector<Date> fixingDates;
            //! accrual (compounding) periods
            std::vector<Time> dt;
        };
        OvernightIndexedCoupon(const Date& paymentDate,
                               Real nominal,
                               const Date& startDate,
                               const Date& endDate,
                               const ext::shared_ptr<OvernightIndex>& overnightIndex,
                               Real gearing = 1.0,
                               Spread spread = 0.0,
                               const Date& refPeriodStart = Date(),
                               const Date& refPeriodEnd = Date(),
                               const DayCounter& dayCounter = DayCounter(),
                               bool telescopicValueDates = false,
                               RateAveraging::Type averagingMethod = RateAveraging::Compound,
                               Natural lookbackDays = Null<Natural>(),
                               Natural lockoutDays = 0,
                               bool applyObservationShift = false,
                               bool compoundSpread = false,
                               const Date& rateComputationStartDate = Date(),
                               const Date& rateComputationEndDate = Date());
        //! \name Inspectors
        //@{
        //! overnight index, the object index() gives
        const ext::shared_ptr<OvernightIndex>& overnightIndex() const { return overnightIndex_; }
        //! fixing dates for the rates to be compounded
        const std::vector<Date>& fixingDates() const { return dates_.fixingDates; }
        /*! accrual (compounding) periods: between the interest dates or, with observation shift and a lookback,
            between the value dates, the days the observed fixings are for */
        const std::vector<Time>& dt() const { return dates_.dt; }
        //! fixings to be compounded
        const std::vector<Rate>& indexFixings() const;
        //! value dates for the rates to be compounded
        const std::vector<Date>& valueDates() const { return dates_.valueDates; }
        /*! interest dates for the rates to be compounded, the rate computation period's with or without observation
            shift */
        const std::vector<Date>& interestDates() const { return dates_.interestDates; }
        //! the coupon's value, interest and fixing dates and accrual periods, as the inspectors above give them
        const Dates& dates() const { return dates_; }
        /*! the dates the coupon would have without telescopic value dates: its own, unless telescopic value dates
            leave out fixing days between their front and back stubs, when they are built on first use as the
            constructor builds them without telescopic value dates */
        const Dates& denseDates() const;
        /*! the dates the pricers take at an evaluation date: the coupon's own, unless telescopic value dates leave
            out fixing days between their front and back stubs and the fixing date of the period between the stubs
            is on or before the evaluation date, when its dense dates */
        const Dates& pricingDates(const Date& evaluationDate) const
        {
            // Once the fixing of the period between the stubs is due, the period's fixings are taken one fixing day at
            // a time, as without telescopic value dates; until then the period is forecast as a whole, from the curve's
            // discount factors at its value dates, which are the dense dates' first and last there. Inline, because out
            // of line the call takes the evaluation date's address, and compute() then reloads it at each stored
            // fixing.
            return gapFixingDate_ != Date() && gapFixingDate_ <= evaluationDate ? denseDates() : dates_;
        }
        //! averaging method
        RateAveraging::Type averagingMethod() const { return averagingMethod_; }
        //! lockout days
        Natural lockoutDays() const { return lockoutDays_; }
        //! apply observation shift
        bool applyObservationShift() const { return applyObservationShift_; }
        //! is the spread compounded daily or added after compounding?
        bool compoundSpreadDaily() const { return compoundSpreadDaily_; }
        /*! effectiveSpread and effectiveIndexFixing are set such that
            coupon amount = notional * accrualPeriod * ( gearing * effectiveIndexFixing + effectiveSpread )
            notice that
              - gearing = 1 is required if compoundSpreadDaily = true
              - effectiveSpread = spread() if compoundSpreadDaily = false
              - effectiveIndexFixing is the fixings compounded without the spread if compoundSpreadDaily = true,
                annualised over the period the coupon's rate is */
        Real effectiveSpread() const;
        Real effectiveIndexFixing() const;
        //! rate computation start date, from which the rate is computed; a null date stands for the accrual start
        const Date& rateComputationStartDate() const { return rateComputationStartDate_; }
        //! rate computation end date, up to which the rate is computed; a null date stands for the accrual end
        const Date& rateComputationEndDate() const { return rateComputationEndDate_; }
        //@}
        //! \name FloatingRateCoupon interface
        //@{
        //! the date when the coupon is fully determined
        Date fixingDate() const override { return dates_.fixingDates.back(); }
        Real accruedAmount(const Date&) const override;
        const OvernightIndexedCoupon* overnightIndexedCoupon() const final { return this; }
        //@}
        //! \name Visitability
        //@{
        void accept(AcyclicVisitor&) override;
        //@}
        //! \name Telescopic property
        //! Telescopic formula cannot be used with lookback days
        //! being different than intrinsic index fixing delay.
        //! Only when index fixing delay is 0 and observation shift is used,
        //! we can apply telescopic formula, when applying lookback period.
        //@{
        bool canApplyTelescopicFormula() const
        {
            return fixingDays_ == index_->fixingDays() || (applyObservationShift_ && index_->fixingDays() == 0);
        }
        //@}
      private:
        ext::shared_ptr<OvernightIndex> overnightIndex_;
        Dates dates_;
        // where telescopic value dates leave out fixing days between their stubs, the fixing date of the period
        // between them, else a null date; and the dense dates, once built
        Date gapFixingDate_;
        mutable ext::shared_ptr<const Dates> denseDates_;
        mutable std::vector<Rate> fixings_;
        Size n_;
        RateAveraging::Type averagingMethod_;
        Natural lockoutDays_;
        bool applyObservationShift_;
        bool compoundSpreadDaily_;
        Date rateComputationStartDate_, rateComputationEndDate_;

        Dates makeDates(bool telescopic, Date& gapFixingDate) const;
        Rate averageRate(const Date& date) const;
    };

    //! capped floored overnight indexed coupon
    class CappedFlooredOvernightIndexedCoupon : public FloatingRateCoupon
    {
      public:
        /*! capped / floored compounded, backward-looking on coupon.  The cap can be applied to the
            effective period rate (the default) or to the daily rates. */
        explicit CappedFlooredOvernightIndexedCoupon(const ext::shared_ptr<OvernightIndexedCoupon>& underlying,
                                                     Real cap = Null<Real>(),
                                                     Real floor = Null<Real>(),
                                                     bool nakedOption = false,
                                                     bool dailyCapFloor = false);

        //! \name Observer interface
        //@{
        void deepUpdate() override;
        //@}
        //! \name LazyObject interface
        //@{
        void performCalculations() const override;
        void alwaysForwardNotifications();
        //@}
        //! \name Coupon interface
        //@{
        Rate rate() const override;
        Rate convexityAdjustment() const override;
        //@}
        //! \name FloatingRateCoupon interface
        //@{
        Date fixingDate() const override { return underlying_->fixingDate(); }
        const OvernightIndexedCoupon* overnightIndexedCoupon() const final { return underlying_.get(); }
        //@}
        //! cap
        Rate cap() const;
        //! floor
        Rate floor() const;
        //! effective cap of fixing
        Rate effectiveCap() const;
        //! effective floor of fixing
        Rate effectiveFloor() const;
        //! effective caplet volatility
        Real effectiveCapletVolatility() const;
        //! effective floorlet volatility
        Real effectiveFloorletVolatility() const;
        //@}
        //! \name Visitability
        //@{
        void accept(AcyclicVisitor&) override;

        bool isCapped() const { return cap_ != Null<Real>(); }
        bool isFloored() const { return floor_ != Null<Real>(); }

        /*! sets the pricer of the coupon and of its underlying, whose rate is the coupon's before its options, as
            CappedFlooredCoupon::setPricer does; an underlying priced on another pricer is given it afterwards */
        void setPricer(const ext::shared_ptr<FloatingRateCouponPricer>& pricer) override;

        ext::shared_ptr<OvernightIndexedCoupon> underlying() const { return underlying_; }
        bool nakedOption() const { return nakedOption_; }
        bool dailyCapFloor() const { return dailyCapFloor_; }
        bool compoundSpreadDaily() const { return underlying_->compoundSpreadDaily(); }
        //! averaging method
        RateAveraging::Type averagingMethod() const { return underlying_->averagingMethod(); }

      protected:
        ext::shared_ptr<OvernightIndexedCoupon> underlying_;
        Rate cap_, floor_;
        bool nakedOption_;
        bool dailyCapFloor_;
        mutable Real effectiveCapletVolatility_;
        mutable Real effectiveFloorletVolatility_;
    };

    //! helper class building a sequence of overnight coupons
    class OvernightLeg
    {
      public:
        OvernightLeg(Schedule schedule, const ext::shared_ptr<OvernightIndex>& overnightIndex);
        OvernightLeg& withNotionals(Real notional);
        OvernightLeg& withNotionals(const std::vector<Real>& notionals);
        OvernightLeg& withPaymentDayCounter(const DayCounter&);
        OvernightLeg& withPaymentAdjustment(BusinessDayConvention);
        OvernightLeg& withPaymentCalendar(const Calendar&);
        OvernightLeg& withPaymentLag(Integer lag);
        OvernightLeg& withGearings(Real gearing);
        OvernightLeg& withGearings(const std::vector<Real>& gearings);
        OvernightLeg& withSpreads(Spread spread);
        OvernightLeg& withSpreads(const std::vector<Spread>& spreads);
        OvernightLeg& withTelescopicValueDates(bool telescopicValueDates);
        OvernightLeg& withAveragingMethod(RateAveraging::Type averagingMethod);
        OvernightLeg& withLookbackDays(Natural lookbackDays);
        OvernightLeg& withLockoutDays(Natural lockoutDays);
        OvernightLeg& withObservationShift(bool applyObservationShift = true);
        OvernightLeg& compoundingSpreadDaily(bool compoundSpreadDaily = true);
        OvernightLeg& withLookback(const Period& lookback);
        OvernightLeg& withCaps(Rate cap);
        OvernightLeg& withCaps(const std::vector<Rate>& caps);
        OvernightLeg& withFloors(Rate floor);
        OvernightLeg& withFloors(const std::vector<Rate>& floors);
        OvernightLeg& withNakedOption(bool nakedOption);
        OvernightLeg& withDailyCapFloor(bool dailyCapFloor = true);
        OvernightLeg& inArrears(bool inArrears);
        OvernightLeg& withLastRecentPeriod(const ext::optional<Period>& lastRecentPeriod);
        OvernightLeg& withLastRecentPeriodCalendar(const Calendar& lastRecentPeriodCalendar);
        OvernightLeg& withPaymentDates(const std::vector<Date>& paymentDates);
        OvernightLeg& withCouponPricer(const ext::shared_ptr<OvernightIndexedCouponPricer>& couponPricer);

        operator Leg() const;

      private:
        Schedule schedule_;
        ext::shared_ptr<OvernightIndex> overnightIndex_;
        std::vector<Real> notionals_;
        DayCounter paymentDayCounter_;
        Calendar paymentCalendar_;
        BusinessDayConvention paymentAdjustment_ = Following;
        Integer paymentLag_ = 0;
        std::vector<Real> gearings_;
        std::vector<Spread> spreads_;
        bool telescopicValueDates_ = false;
        RateAveraging::Type averagingMethod_ = RateAveraging::Compound;
        Natural lookbackDays_ = Null<Natural>();
        Natural lockoutDays_ = 0;
        bool applyObservationShift_ = false;
        bool compoundSpreadDaily_ = false;
        std::vector<Rate> caps_, floors_;
        bool nakedOption_ = false;
        bool dailyCapFloor_ = false;
        bool inArrears_ = true;
        ext::optional<Period> lastRecentPeriod_;
        Calendar lastRecentPeriodCalendar_;
        std::vector<Date> paymentDates_;
        ext::shared_ptr<OvernightIndexedCouponPricer> couponPricer_;
    };

}

#endif
