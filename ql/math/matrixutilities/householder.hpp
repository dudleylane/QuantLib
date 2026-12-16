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

/*! \file householder.hpp
    \brief Householder transformation and Householder projection
*/

#ifndef quantlib_householder_hpp
#define quantlib_householder_hpp

#include <ql/math/matrix.hpp>

namespace QuantLib
{

    //! the Householder reflection along the direction of a vector
    /*! The transformation takes x to x - 2 (y . x) y, and getMatrix() is its matrix, I - 2 y y^T, where y is the
        direction of the vector v given, v / |v|, whatever v's length. The zero vector stands for no reflection, the
        identity, and a vector with an entry that isn't finite is refused.

        References:
        https://en.wikipedia.org/wiki/Householder_transformation
    */
    class HouseholderTransformation
    {
      public:
        explicit HouseholderTransformation(Array v);

        Matrix getMatrix() const;
        Array operator()(const Array& x) const;

      private:
        const Array v_;
    };


    //! the Householder reflection that takes a vector onto the direction of e
    /*! operator()(a) takes a to |a| e / |e|, whatever the lengths of a and e and whichever side of the plane
        orthogonal to e a lies on, and reflectionVector(a) is a vector v such that HouseholderTransformation(v) does:
        the zero vector, for no reflection, where a already lies along e to within QL_EPSILON. A zero e or a, or a
        vector with an entry that isn't finite, is refused.
    */
    class HouseholderReflection
    {
      public:
        explicit HouseholderReflection(Array e);

        Array operator()(const Array& a) const;
        Array reflectionVector(const Array& a) const;

      private:
        const Array e_;
    };
}

#endif
