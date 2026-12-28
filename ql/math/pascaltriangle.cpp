/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2015 Ferdinando Ametrano
 Copyright (C) 2015 Paolo Mazzocchi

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

#include <ql/math/pascaltriangle.hpp>
#include <deque>

namespace QuantLib
{

    const std::vector<BigNatural>& PascalTriangle::get(Size order)
    {
        // a deque, so that the vectors already returned stay where they are as it grows
        thread_local std::deque<std::vector<BigNatural>> coefficients;
        for (Size n = coefficients.size(); n <= order; ++n)
        {
            std::vector<BigNatural> next(n + 1, 1);
            for (Size i = 1; i < n / 2 + 1; ++i)
                next[i] = next[n - i] = coefficients[n - 1][i - 1] + coefficients[n - 1][i];
            coefficients.push_back(std::move(next));
        }
        return coefficients[order];
    }

}
