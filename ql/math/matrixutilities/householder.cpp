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

#include <ql/math/matrixutilities/householder.hpp>
#include <algorithm>
#include <cmath>

namespace QuantLib
{

    namespace
    {
        // The direction of v: the zero vector as it is, and any other v with each entry scaled by the power of two
        // that puts its largest in [1, 2), then divided by its norm. Unscaled, the norm's square underflowed below a
        // length of about 1.5e-154 and overflowed from about 1.34e154 (#636). Each entry is scaled on its own, since
        // the factor 2^-e overflows where the largest entry is subnormal. A vector with an entry that isn't finite
        // has no direction.
        Array unitDirection(Array v)
        {
            QL_REQUIRE(std::all_of(v.begin(), v.end(), [](Real x) { return std::isfinite(x); }),
                       "vector with an entry that isn't finite given");
            Real largest = 0.0;
            for (Real x : v)
                largest = std::max(largest, std::abs(x));
            if (largest == 0.0)
                return v;
            const int e = std::ilogb(largest);
            for (Real& x : v)
                x = std::ldexp(x, -e);
            const Real norm = Norm2(v);
            v /= norm;
            return v;
        }
    }

    HouseholderTransformation::HouseholderTransformation(Array v) : v_(unitDirection(std::move(v))) {}


    Array HouseholderTransformation::operator()(const Array& x) const
    {
        return x - (2.0 * DotProduct(v_, x)) * v_;
    }

    Matrix HouseholderTransformation::getMatrix() const
    {
        // v_ is the direction of the vector given, or the zero vector, which HouseholderReflection::reflectionVector
        // returns where its argument already lies along e: it stands for no reflection, and the matrix is the identity,
        // as operator() is. Divided by its norm here, every entry was NaN, and ChoiBasketEngine refused such a basket
        // (#627).
        const Size n = v_.size();

        Matrix m(n, n);
        for (Size i = 0; i < n; ++i)
            for (Size j = 0; j < n; ++j)
                m[i][j] = ((i == j) ? 1.0 : 0.0) - 2 * v_[i] * v_[j];

        return m;
    }

    HouseholderReflection::HouseholderReflection(Array e) : e_(std::move(e)) {}

    Array HouseholderReflection::reflectionVector(const Array& a) const
    {
        const Real na = Norm2(a);
        QL_REQUIRE(na > 0, "vector of length zero given");

        const Real aDotE = DotProduct(a, e_);
        const Array a1 = aDotE * e_;
        const Array a2 = a - a1;

        const Real eps = DotProduct(a2, a2) / (aDotE * aDotE);
        if (eps < QL_EPSILON * QL_EPSILON)
        {
            return Array(a.size(), 0.0);
        }
        else if (eps < 1e-4)
        {
            const Real eps2 = eps * eps;
            const Real eps3 = eps * eps2;
            const Real eps4 = eps2 * eps2;
            const Array v = (a2 - a1 * (eps / 2.0 - eps2 / 8.0 + eps3 / 16.0 - 5 / 128.0 * eps4)) /
                            (aDotE * std::sqrt(eps + eps2 / 4.0 - eps3 / 8.0 + 5 / 64.0 * eps4));
            return v;
        }
        else
        {
            const Array c = a - na * e_;
            return c / Norm2(c);
        }
    }

    Array HouseholderReflection::operator()(const Array& a) const
    {
        const Array v = reflectionVector(a);
        return HouseholderTransformation(v)(a);
    }
}
