/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2008 Roland Lichters
 Copyright (C) 2009, 2014 Jose Aparicio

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

#ifndef quantlib_midpoint_cdo_engine_hpp
#define quantlib_midpoint_cdo_engine_hpp

#include <ql/qldefines.hpp>

#ifndef QL_PATCH_SOLARIS

#    include <ql/experimental/credit/syntheticcdo.hpp>
#    include <utility>

namespace QuantLib
{

    class YieldTermStructure;

    //! CDO base engine taking schedule steps
    /*! The engine values both legs from today (#228). Coupons not paid by the
        evaluation date count less the premium accrued before it. Each
        coupon's period runs from the later of its accrual start and today,
        and its losses are discounted as of the middle of that period, or as
        of the discount curve's reference date if that's later (#333). The
        protection starts from the expected tranche loss on the later of
        today and the accrual start of the first coupon not yet paid or still
        accruing. Default curves dated after today, as ones built with
        settlement days are, don't reach back before their reference dates:
        the loss models take each name to have no hazard before its own
        curve's date, so a tranche on them is worth what it is on curves from
        today with no hazard until each name's date and the same hazards after
        it (#331). Until #331 every expected tranche loss was taken on the
        later of its date and the latest of the curves' dates (#275), so where
        they start on different dates the defaults until then of the names
        whose curves start earlier counted as before the protection started.
        A coupon paid before its accrual end, as under Preceding payments, has
        no premium left but still counts its protection to that end (#329). A
        premium paid after today but before the discount curve's reference
        date counts as paid on that date, as the protection over those days
        does (#328). The upfront is taken as paid on the first coupon's
        accrual start, on the tranche's remaining notional. It counts only if
        that's on or after today (#227), and not at all if it falls before the
        discount curve's reference date (#206): it's the one flow in that
        window left out.

        \warning Each coupon's premium is paid on the notional left at its
            end, so it leaves out what the notional lost in the coupon accrues
            before its default: upstream left that term out until an argument
            for it is implemented, which SyntheticCDO doesn't have (#483).
            IntegralCDOEngine pays the premium the same way (#335).
    */

    /* The engine obtains the cdo reference basket from its arguments and it
    is expecting it to have a default model assigned.
    */
    /* FIX ME: ASSUMES basket->expectedTrancheLoss(endDate) includes past
    realized losses (between cdo inception and calculation time) .... what if
    basket inception is not the same as CDO's ?????

    \todo JTD metrics might be invalid
    */
    class MidPointCDOEngine : public SyntheticCDO::engine
    {
      public:
        explicit MidPointCDOEngine(Handle<YieldTermStructure> discountCurve) : discountCurve_(std::move(discountCurve))
        {
        }
        void calculate() const override;

      protected:
        Handle<YieldTermStructure> discountCurve_;
    };

}

#endif

#endif
