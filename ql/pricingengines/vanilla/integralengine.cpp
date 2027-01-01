/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003, 2004 Ferdinando Ametrano
 Copyright (C) 2007 StatPro Italia srl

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

#include <ql/exercise.hpp>
#include <ql/math/integrals/segmentintegral.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <ql/pricingengines/vanilla/integralengine.hpp>
#include <utility>

namespace QuantLib
{

    namespace
    {

        class Integrand
        {
          public:
            Integrand(ext::shared_ptr<Payoff> payoff, Real s0, Rate drift, Real stdDev)
            : payoff_(std::move(payoff)), s0_(s0), drift_(drift), stdDev_(stdDev)
            {
            }
            // the payoff z standard deviations from the mean of the logarithm of the price over the spot, times the
            // standard normal density without its 1 / sqrt(2 pi)
            Real operator()(Real z) const
            {
                Real temp = s0_ * std::exp(drift_ + stdDev_ * z);
                Real result = (*payoff_)(temp);
                return result * std::exp(-0.5 * z * z);
            }

          private:
            ext::shared_ptr<Payoff> payoff_;
            Real s0_;
            Rate drift_;
            Real stdDev_;
        };
    }

    IntegralEngine::IntegralEngine(ext::shared_ptr<GeneralizedBlackScholesProcess> process)
    : process_(std::move(process))
    {
        registerWith(process_);
    }

    void IntegralEngine::calculate() const
    {

        QL_REQUIRE(arguments_.exercise->type() == Exercise::European, "not an European Option");

        ext::shared_ptr<StrikedTypePayoff> payoff = ext::dynamic_pointer_cast<StrikedTypePayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-striked payoff given");

        // each curve and the volatility from its own reference date, none of it before it starts, and a date before
        // every structure starts refused (#555, #615)
        Real variance = detail::blackVarianceOnClock(process_->blackVolatility(), arguments_.exercise->lastDate(),
                                                     payoff->strike());

        DiscountFactor dividendDiscount =
            detail::discountOnClock(process_->dividendYield(), arguments_.exercise->lastDate());
        DiscountFactor riskFreeDiscount = detail::riskFreeDiscountOnClock(*process_, arguments_.exercise->lastDate());

        // without variance the underlying ends at its forward (#571)
        if (variance == 0.0)
        {
            const Real forward = process_->stateVariable()->value() * dividendDiscount / riskFreeDiscount;
            results_.value = riskFreeDiscount * (*payoff)(forward);
            return;
        }

        Rate drift = std::log(dividendDiscount / riskFreeDiscount) - 0.5 * variance;

        // The integral is taken over z = (x - drift) / sqrt(variance), x the logarithm of the price over the spot, from
        // -10 to 10, so neither its nodes nor the density's argument depend on how the standard deviation compares with
        // the drift.
        Integrand f(arguments_.payoff, process_->stateVariable()->value(), drift, std::sqrt(variance));
        SegmentIntegral integrator(5000);
        results_.value = riskFreeDiscount / std::sqrt(2.0 * M_PI) * integrator(f, -10.0, 10.0);
    }

}
