/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2007 François du Vignaud
 Copyright (C) 2003 Niels Elken Sønderby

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

/*! \file kronrodintegral.hpp
    \brief Integral of a 1-dimensional function using the Gauss-Kronrod method
*/

#ifndef quantlib_kronrod_integral_hpp
#define quantlib_kronrod_integral_hpp

#include <ql/errors.hpp>
#include <ql/math/integrals/integral.hpp>
#include <ql/types.hpp>
#include <ql/utilities/null.hpp>
#include <functional>

namespace QuantLib
{

    //! Integral of a 1-dimensional function using the Gauss-Kronrod methods
    /*! This class provide a non-adaptive integration procedure which
        uses fixed Gauss-Kronrod abscissae to sample the integrand at
        a maximum of 87 points.  It is provided for fast integration
        of smooth functions.

        This function applies the Gauss-Kronrod 10-point, 21-point, 43-point
        and 87-point integration rules in succession until an estimate of the
        integral of f over (a, b) is achieved within the desired absolute and
        relative error limits, epsabs and epsrel. The function returns the
        final approximation, result, an estimate of the absolute error,
        abserr and the number of function evaluations used, neval. The
        Gauss-Kronrod rules are designed in such a way that each rule uses
        all the results of its predecessors, in order to minimize the total
        number of function evaluations.
    */
    class GaussKronrodNonAdaptive : public Integrator
    {
      public:
        GaussKronrodNonAdaptive(Real absoluteAccuracy, Size maxEvaluations, Real relativeAccuracy);
        void setRelativeAccuracy(Real);
        Real relativeAccuracy() const;

      protected:
        Real integrate(const std::function<Real(Real)>& f, Real a, Real b) const override;

      private:
        Real relativeAccuracy_;
    };

    //! Integral of a 1-dimensional function using the Gauss-Kronrod methods
    /*! This class provide an adaptive integration procedure using 15
        points Gauss-Kronrod integration rule.  This is more robust in
        that it allows to integrate less smooth functions (though
        singular functions should be integrated using dedicated
        algorithms) but less efficient beacuse it does not reuse
        precedently computed points during computation steps.

        The tolerance is halved along with the interval, so the
        integration can fail on an integrand whose error doesn't fall
        as fast, such as a singular one.  It then throws, once it has
        no interval left to split.  It also throws as soon as an
        interval's tolerance is below half the spacing of doubles at
        its value, where only the two rules agreeing to the last bit
        could meet it, and so on a NaN or infinite value.  Without a
        limit on the function evaluations, an integrand may otherwise
        take up to about two billion of them, so give one if it could
        be costly or very rough.

        An interval is accepted once its 7-point Gauss and 15-point
        Kronrod estimates agree to its share of the tolerance, so the
        tolerance is met interval by interval rather than on the
        result, and the two estimates can agree on an interval whose
        nodes miss the integrand's shape while both are off.  With a
        minimum depth d, an interval fewer than d halvings below the
        whole range is split without being evaluated, so that none
        wider than 1/2^d of the range is accepted; one too narrow to
        split is evaluated as at depth 0.  At 0, the default, the whole
        range can be accepted on its first 15 evaluations.  At d an
        integral over a range that can be split takes at least
        15 * 2^d evaluations, and throws on a smaller maximum (#346).

        References:

        Gauss-Kronrod Integration
        <http://mathcssun1.emporia.edu/~oneilcat/ExperimentApplet3/ExperimentApplet3.html>

        NMS - Numerical Analysis Library
        <http://www.math.iastate.edu/burkardt/f_src/nms/nms.html>

        \test the correctness of the result is tested by checking it
              against known good values.
    */
    class GaussKronrodAdaptive : public Integrator
    {
      public:
        explicit GaussKronrodAdaptive(Real tolerance,
                                      Size maxFunctionEvaluations = Null<Size>(),
                                      Size minimumDepth = 0);

      protected:
        Real integrate(const std::function<Real(Real)>& f, Real a, Real b) const override;

      private:
        Real integrateRecursively(
            const std::function<Real(Real)>& f, Real a, Real b, Real tolerance, Size depth, Real& error) const;
        Size minimumDepth_;
    };
}

#endif
