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
        // v with each entry scaled by the power of two that puts its largest in [1, 2), and that power's exponent, or
        // the zero vector as it is and 0. The scaling is exact but where an entry falls into the subnormals, so a
        // vector's squares, sums and norms taken on it stay in the double's range at any length. Each entry is scaled
        // on its own, since the single factor 2^-e overflows where the largest entry is subnormal. A vector with an
        // entry that isn't finite is refused.
        Array scaledToLargestEntry(Array v, int& e)
        {
            QL_REQUIRE(std::all_of(v.begin(), v.end(), [](Real x) { return std::isfinite(x); }),
                       "vector with an entry that isn't finite given");
            Real largest = 0.0;
            for (Real x : v)
                largest = std::max(largest, std::abs(x));
            e = (largest == 0.0) ? 0 : std::ilogb(largest);
            for (Real& x : v)
                x = std::ldexp(x, -e);
            return v;
        }

        // The direction of v: the zero vector as it is, and any other v scaled as above, then divided by its norm.
        // Unscaled, the norm's square underflowed below a length of about 1.5e-154 and overflowed from about 1.34e154
        // (#636). A vector with an entry that isn't finite has no direction.
        Array unitDirection(Array v)
        {
            int e;
            v = scaledToLargestEntry(std::move(v), e);
            const Real norm = Norm2(v);
            if (norm > 0.0)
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

    HouseholderReflection::HouseholderReflection(Array e) : e_(unitDirection(std::move(e)))
    {
        // every branch below takes e of unit length: an e of another length took a elsewhere, and the zero vector to
        // -a (#647)
        QL_REQUIRE(std::any_of(e_.begin(), e_.end(), [](Real x) { return x != 0.0; }), "target of length zero given");
    }

    Array HouseholderReflection::reflectionVector(const Array& a) const
    {
        // The reflection depends only on a's direction, so it is taken on a scaled by a power of two: eps, the norms
        // and their squares underflowed or overflowed below about 1e-153 to 1e-162 and from about 1e154, by direction,
        // where a was left as it was, refused or NaN, or lost digits (#647).
        int k;
        const Array s = scaledToLargestEntry(a, k);
        const Real ns = Norm2(s);
        QL_REQUIRE(ns > 0, "vector of length zero given");

        const Real sDotE = DotProduct(s, e_);
        // The zero vector and the series take s to |s| e only where s . e > 0: elsewhere they took it to -|s| e, so
        // that the target of a vector near -e changed where eps crossed 1e-4 (#647). Where s . e <= 0, s - |s| e is
        // at least |s| sqrt(2) long, and nothing cancels in it.
        if (sDotE > 0.0)
        {
            const Array s1 = sDotE * e_;
            // s - s1 keeps the rounding of its terms along e, where its exact component is 0, and near e, at an angle
            // theta, that rounding is most of it: the series took a about QL_EPSILON / theta of |a| from |a| e, and a
            // vector along e, such as 2^k e for some e off the axes, to about -a (#662). Taken out once more, it leaves
            // rounding across e, which moves the result by about its own size. Along an axis it was 0 already.
            Array s2 = s - s1;
            s2 -= DotProduct(s2, e_) * e_;

            const Real s2s2 = DotProduct(s2, s2);
            const Real eps = s2s2 / (sDotE * sDotE);
            if (eps < QL_EPSILON * QL_EPSILON)
            {
                return Array(a.size(), 0.0);
            }
            else if (eps < 1e-4)
            {
                const Real eps2 = eps * eps;
                const Real eps3 = eps * eps2;
                const Real eps4 = eps2 * eps2;
                const Array v = (s2 - s1 * (eps / 2.0 - eps2 / 8.0 + eps3 / 16.0 - 5 / 128.0 * eps4)) /
                                (sDotE * std::sqrt(eps + eps2 / 4.0 - eps3 / 8.0 + 5 / 64.0 * eps4));
                return v;
            }

            // s - |s| e, with its component along e, s . e - |s|, taken as -|s2|^2 / (|s| + s . e): as the difference
            // of two numbers near |s| it lost about QL_EPSILON / theta of |a|, along an axis too (#662).
            const Array c = s2 - (s2s2 / (ns + sDotE)) * e_;
            return c / Norm2(c);
        }

        const Array c = s - ns * e_;
        return c / Norm2(c);
    }

    Array HouseholderReflection::operator()(const Array& a) const
    {
        // The reflection is linear: taken on a scaled by a power of two and scaled back, a goes to |a| e at any length,
        // up to the rounding of the result's entries, where on a as given its products lost digits in the subnormals
        // and 2 (v . a) could overflow (#647).
        int k;
        const Array s = scaledToLargestEntry(a, k);
        Array b = HouseholderTransformation(reflectionVector(s))(s);
        for (Real& x : b)
            x = std::ldexp(x, k);
        return b;
    }
}
