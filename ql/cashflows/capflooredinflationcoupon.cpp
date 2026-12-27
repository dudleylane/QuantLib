/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2009 Chris Kenyon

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

#include <ql/cashflows/capflooredinflationcoupon.hpp>
#include <ql/cashflows/inflationcouponpricer.hpp>

namespace QuantLib
{

    void CappedFlooredYoYInflationCoupon::setCommon(Rate cap, Rate floor)
    {

        isCapped_ = false;
        isFloored_ = false;

        if (gearing_ > 0)
        {
            if (cap != Null<Rate>())
            {
                isCapped_ = true;
                cap_ = cap;
            }
            if (floor != Null<Rate>())
            {
                floor_ = floor;
                isFloored_ = true;
            }
        }
        else
        {
            if (cap != Null<Rate>())
            {
                floor_ = cap;
                isFloored_ = true;
            }
            if (floor != Null<Rate>())
            {
                isCapped_ = true;
                cap_ = floor;
            }
        }
        if (isCapped_ && isFloored_)
        {
            QL_REQUIRE(cap >= floor, "cap level (" << cap << ") less than floor level (" << floor << ")");
        }
    }


    CappedFlooredYoYInflationCoupon::CappedFlooredYoYInflationCoupon(
        const ext::shared_ptr<YoYInflationCoupon>& underlying, Rate cap, Rate floor)
    : YoYInflationCoupon(underlying->date(),
                         underlying->nominal(),
                         underlying->accrualStartDate(),
                         underlying->accrualEndDate(),
                         underlying->fixingDays(),
                         underlying->yoyIndex(),
                         underlying->observationLag(),
                         underlying->interpolation(),
                         underlying->dayCounter(),
                         underlying->gearing(),
                         underlying->spread(),
                         underlying->referencePeriodStart(),
                         underlying->referencePeriodEnd()),
      underlying_(underlying), isFloored_(false), isCapped_(false)
    {
        CappedFlooredYoYInflationCoupon::setCommon(cap, floor);
        registerWith(underlying);
    }


    void CappedFlooredYoYInflationCoupon::setPricer(const ext::shared_ptr<YoYInflationCouponPricer>& pricer)
    {

        YoYInflationCoupon::setPricer(pricer);
        if (underlying_ != nullptr)
            underlying_->setPricer(pricer);
    }


    Rate CappedFlooredYoYInflationCoupon::underlyingRate() const
    {
        if (underlying_ != nullptr)
            return underlying_->rate();

        QL_REQUIRE(pricer_, "pricer not set");
        pricer_->initialize(*this);
        return pricer_->swapletRate();
    }

    void CappedFlooredYoYInflationCoupon::performCalculations() const
    {
        const Rate swapletRate = underlyingRate();
        Rate floorletRate = 0.0, capletRate = 0.0;

        if (isFloored_ || isCapped_)
        {
            const auto couponPricer = underlying_ != nullptr ? underlying_->pricer() : pricer();
            QL_REQUIRE(couponPricer, "pricer not set");

            // the underlying coupon may have its rate already, and other coupons may have used the pricer since
            if (underlying_ != nullptr)
                couponPricer->initialize(*underlying_);

            if (isFloored_)
                floorletRate = couponPricer->floorletRate(effectiveFloor());
            if (isCapped_)
                capletRate = couponPricer->capletRate(effectiveCap());
        }

        rate_ = swapletRate + floorletRate - capletRate;
    }


    Rate CappedFlooredYoYInflationCoupon::cap() const
    {
        if ((gearing_ > 0) && isCapped_)
            return cap_;
        if ((gearing_ < 0) && isFloored_)
            return floor_;
        return Null<Rate>();
    }


    Rate CappedFlooredYoYInflationCoupon::floor() const
    {
        if ((gearing_ > 0) && isFloored_)
            return floor_;
        if ((gearing_ < 0) && isCapped_)
            return cap_;
        return Null<Rate>();
    }


    Rate CappedFlooredYoYInflationCoupon::effectiveCap() const
    {
        return (cap_ - spread()) / gearing();
    }


    Rate CappedFlooredYoYInflationCoupon::effectiveFloor() const
    {
        return (floor_ - spread()) / gearing();
    }


    void CappedFlooredYoYInflationCoupon::accept(AcyclicVisitor& v)
    {
        typedef YoYInflationCoupon super;
        auto* v1 = dynamic_cast<Visitor<CappedFlooredYoYInflationCoupon>*>(&v);

        if (v1 != nullptr)
            v1->visit(*this);
        else
            super::accept(v);
    }

}
