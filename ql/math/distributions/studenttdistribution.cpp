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

#include <ql/math/beta.hpp>
#include <ql/math/distributions/studenttdistribution.hpp>
#include <ql/mathconstants.hpp>
#include <boost/math/special_functions/gamma.hpp>
#include <cmath>

namespace QuantLib
{

    StudentDistribution::StudentDistribution(Integer n) : n_(n)
    {
        QL_REQUIRE(n > 0, "invalid parameter for t-distribution");
        // the ratio of the two gamma functions, which overflow from 343 and 344 degrees of freedom (#844)
        normalization_ = 1.0 / (boost::math::tgamma_delta_ratio(0.5 * n, Real(0.5)) * std::sqrt(M_PI * n));
    }

    Real StudentDistribution::operator()(Real x) const
    {
        const Real n = n_;
        return normalization_ * std::exp(-0.5 * (n + 1.0) * std::log1p(x * x / n));
    }

    Real CumulativeStudentDistribution::operator()(Real x) const
    {
        Real xx = 1.0 * n_ / (x * x + n_);
        Real sig = (x > 0 ? 1.0 : -1.0);

        return 0.5 +
               0.5 * sig * (incompleteBetaFunction(0.5 * n_, 0.5, 1.0) - incompleteBetaFunction(0.5 * n_, 0.5, xx));
    }

    Real InverseCumulativeStudent::operator()(Real y) const
    {
        QL_REQUIRE(y >= 0 && y <= 1, "argument out of range [0, 1]");

        Real x = 0;
        Size count = 0;

        // do a few newton steps to find x
        do
        {
            x -= (f_(x) - y) / d_(x);
            count++;
        } while (std::fabs(f_(x) - y) > accuracy_ && count < maxIterations_);

        QL_REQUIRE(count < maxIterations_, "maximum number of iterations " << maxIterations_
                                                                           << " reached in InverseCumulativeStudent, "
                                                                           << "y=" << y << ", x=" << x);

        return x;
    }

}
