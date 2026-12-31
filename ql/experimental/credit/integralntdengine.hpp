/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2008 Roland Lichters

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

#ifndef quantlib_integral_ntd_engine_hpp
#define quantlib_integral_ntd_engine_hpp

#include <ql/experimental/credit/nthtodefault.hpp>
#include <utility>

namespace QuantLib
{

    class YieldTermStructure;

    // Varying recoveries allowed, allow now for heterogeneous notionals
    //! Nth to default engine integrating the trigger probability over each coupon
    /*! The engine values both legs from today (#228). Coupons not paid by
        the evaluation date count less the premium accrued before it, with
        protection from the later of their accrual start and today, and the
        premium accrued on a default counts from today too. On a discount
        curve dated after today, nothing is discounted from before its
        reference date: a coupon paid after today and by then counts as paid
        on it, and so do the claims and the premium accrued on a default in the
        steps whose middle in time is by then (#336, #335). So the engine
        prices on such a curve as on one from today that doesn't discount up to
        that date and discounts as it does after. Default curves dated after
        today don't reach back before their reference dates either: the loss
        models take each name to have no hazard before its own curve's date, so
        the engine prices on them as on curves from today with no hazard until
        each name's date and the same hazards after it (#331). Until #331 every
        probability was taken on the later of its date and the latest of the
        curves' dates (#275), so where they start on different dates the
        defaults until then of the names whose curves start earlier counted as
        before the protection started. The upfront is taken as paid on the
        first coupon's accrual start, on the contract's notional. It counts
        only if that's on or after today (#227), and not at all if it falls
        before the discount curve's reference date (#206): it's the one flow in
        that window left out.

        Each coupon's protection, and the premium accrued on a default, are
        integrated in steps of the given size from where they start, the last
        step ending on the coupon's accrual end (#330). Before #330 a step
        that went past the accrual end turned the rest of the coupon into
        steps of a day. Each step's defaults count as at its middle in time
        (#335): its claims and the premium accrued on a default are discounted
        from there, and the premium accrued is what the coupon has accrued
        there, the mean of what it has accrued at the step's ends. Until #335
        they were discounted from the step's end and the premium accrued was
        counted to it, which left the protection low by about half a step's
        discounting and the premium accrued high by about half a step's
        accrual.

        The protection pays the claim on the name that is the nth to default,
        at the loss model's mean recovery for that name given that it's the
        nth default in each step, DefaultLossModel::recoveriesBeingNthEventBetween:
        its expected recovery on a model whose recoveries are fixed by name,
        and on RandomLossLM, which draws them, the mean of the recoveries
        drawn by the defaults that trigger (#250). Where the names left have
        different recoveries, that takes the model's probability of each
        name being the nth to default in each step,
        DefaultLossModel::probsBeingNthEventBetween. ConstantLossModel gives
        it where its integration integrates vectors, as GaussianQuadrature
        does and Trapezoid doesn't (#208), and the random models from their
        paths (#231). The other models don't, so the engine throws on them
        there. A claim linear in the recovery, as the library's are, is then
        priced at its mean; one that isn't would be priced at the mean
        recovery. Before #250 the engine threw on RandomLossLM.

        \warning Each step's claim is taken on the step's end date, which
            matters only for a claim that depends on the date, as
            FaceValueAccrualClaim does (#484).
    */
    class IntegralNtdEngine : public NthToDefault::engine
    {
      public:
        IntegralNtdEngine(const Period& integrationStep, Handle<YieldTermStructure> discountCurve)
        : discountCurve_(std::move(discountCurve)), integrationStepSize_(integrationStep)
        {
            QL_REQUIRE(integrationStepSize_.length() > 0,
                       "positive integration step expected, " << integrationStepSize_ << " given");
        }
        void calculate() const override;

      protected:
        Handle<YieldTermStructure> discountCurve_;
        Period integrationStepSize_;
    };

}

#endif
