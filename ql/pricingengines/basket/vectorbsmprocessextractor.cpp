/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2024 Klaus Spanderen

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

/*! \file vectorbsmprocessextractor.cpp
 */
#include <ql/math/comparison.hpp>
#include <ql/math/functional.hpp>
#include <ql/pricingengines/basket/vectorbsmprocessextractor.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>

namespace QuantLib::detail
{

    VectorBsmProcessExtractor::VectorBsmProcessExtractor(std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>> p)
    : processes_(std::move(p))
    {
    }

    Array VectorBsmProcessExtractor::extractProcesses(
        const std::function<Real(const ext::shared_ptr<GeneralizedBlackScholesProcess>&)>& f) const
    {

        Array x(processes_.size());
        std::transform(processes_.begin(), processes_.end(), x.begin(), f);

        return x;
    }

    DiscountFactor VectorBsmProcessExtractor::getInterestRateDf(const Date& maturityDate) const
    {
        // each risk-free curve from its reference date, with no rate before it starts, and a date before every
        // structure of a process starts refused (#615)
        const Array dr = extractProcesses([maturityDate](const auto& p) -> DiscountFactor
                                          { return detail::riskFreeDiscountOnClock(*p, maturityDate); });

        QL_REQUIRE(
            std::equal(dr.begin() + 1, dr.end(), dr.begin(), [](Real a, Real b) -> bool { return close_enough(a, b); }),
            "interest rates need to be the same for all underlyings");

        return dr[0];
    }

    Array VectorBsmProcessExtractor::getSpot() const
    {
        return extractProcesses([](const auto& p) -> Real { return p->x0(); });
    }

    // Each dividend curve and volatility is read from its own reference date, with none of it before it starts: a
    // discount of 1 and no variance to a date before then (#555).

    Array VectorBsmProcessExtractor::getDividendYieldDf(const Date& maturityDate) const
    {
        return extractProcesses([maturityDate](const auto& p) -> DiscountFactor
                                { return detail::discountOnClock(p->dividendYield(), maturityDate); });
    }

    Array VectorBsmProcessExtractor::getBlackVariance(const Date& maturityDate) const
    {
        return extractProcesses([maturityDate](const auto& p) -> Volatility
                                { return detail::blackVarianceOnClock(p->blackVolatility(), maturityDate, p->x0()); });
    }

    Array VectorBsmProcessExtractor::getBlackStdDev(const Date& maturityDate) const
    {
        return extractProcesses(
            [maturityDate](const auto& p) -> Volatility
            {
                const Time maturity = detail::ownTime(**p->blackVolatility(), maturityDate);
                return detail::blackVolOnClock(p->blackVolatility(), maturityDate, p->x0(), maturity) *
                       std::sqrt(maturity);
            });
    }

}
