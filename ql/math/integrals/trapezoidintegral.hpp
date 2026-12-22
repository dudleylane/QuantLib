/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003 Roman Gitlin
 Copyright (C) 2003 StatPro Italia srl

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

/*! \file trapezoidintegral.hpp
    \brief integral of a one-dimensional function using the trapezoid formula
*/

#ifndef quantlib_trapezoid_integral_hpp
#define quantlib_trapezoid_integral_hpp

#include <ql/errors.hpp>
#include <ql/math/integrals/integral.hpp>
#include <ql/utilities/null.hpp>

namespace QuantLib
{

    //! Integral of a one-dimensional function
    /*! Given a target accuracy \f$ \epsilon \f$, the integral of
        a function \f$ f \f$ between \f$ a \f$ and \f$ b \f$ is
        calculated by means of the trapezoid formula
        \f[
        \int_{a}^{b} f \mathrm{d}x =
        \frac{1}{2} f(x_{0}) + f(x_{1}) + f(x_{2}) + \dots
        + f(x_{N-1}) + \frac{1}{2} f(x_{N})
        \f]
        where \f$ x_0 = a \f$, \f$ x_N = b \f$, and
        \f$ x_i = a+i \Delta x \f$ with
        \f$ \Delta x = (b-a)/N \f$. The number \f$ N \f$ of intervals
        is repeatedly increased until the target accuracy is reached.

        With the MidPoint policy the rule is the midpoint rule: it starts from the midpoint rule on one interval,
        \f$ (b-a) f\left(a + \frac{b-a}{2}\right) \f$, which each refinement's weights assume, so that after
        \f$ k \f$ refinements it is the midpoint rule on \f$ 3^k \f$ intervals and reads \f$ f \f$ only at
        their midpoints. Started from the trapezoid's ends, as until #724, it was off by \f$ (T - M) / 3^k \f$,
        \f$ T \f$ and \f$ M \f$ the two rules on one interval, and it read \f$ f \f$ at \f$ a \f$ and
        \f$ b \f$.

        absoluteError() is the difference between the last two estimates, the one the rule stops on (#716). It is
        usually larger than the error of the estimate returned, but bounds nothing: where the integrand jumps it can
        be smaller, or 0. maxIterations bounds the refinements, not the evaluations, so integrationSuccess() compares
        only that difference with the accuracy; a call that would refine past the bound throws instead.

        \test the correctness of the result is tested by checking it
              against known good values.
    */
    template <class IntegrationPolicy>
    class TrapezoidIntegral : public Integrator
    {
      public:
        TrapezoidIntegral(Real accuracy, Size maxIterations) : Integrator(accuracy, maxIterations) {}

        //! whether the last integration recorded a difference of at most absoluteAccuracy()
        bool integrationSuccess() const override
        {
            return absoluteError() != Null<Real>() && absoluteError() <= absoluteAccuracy();
        }

      protected:
        Real integrate(const std::function<Real(Real)>& f, Real a, Real b) const override
        {

            // start from the coarsest rule the policy refines, the trapezoid's unless the policy has its own...
            Size N = 1;
            Real I, newI;
            if constexpr (requires { IntegrationPolicy::start(f, a, b); })
            {
                I = IntegrationPolicy::start(f, a, b);
                increaseNumberOfEvaluations(IntegrationPolicy::startEvaluations());
            }
            else
            {
                I = (f(a) + f(b)) * (b - a) / 2.0;
                increaseNumberOfEvaluations(2);
            }
            // ...and refine it
            Size i = 1;
            do
            {
                newI = IntegrationPolicy::integrate(f, a, b, I, N);
                increaseNumberOfEvaluations(N * (IntegrationPolicy::nbEvalutions() - 1));
                N *= IntegrationPolicy::nbEvalutions();
                // good enough? Also, don't run away immediately
                if (std::fabs(I - newI) <= absoluteAccuracy() && i > 5)
                {
                    // ok, exit
                    setAbsoluteError(std::fabs(I - newI));
                    return newI;
                }
                // oh well. Another step.
                I = newI;
                i++;
            } while (i < maxEvaluations());
            QL_FAIL("max number of iterations reached");
        }
    };

    // Integration policies. Each takes the nodes it adds from their index, a + (i + 1/2) dx for Default and
    // x + dx / 6 and x + 5 dx / 6 with x = a + i dx for MidPoint. Stepped as x += dx, each node carried the
    // rounding of every step before it: over 2^20 intervals on [1000, 1000 + pi] they drifted by up to 2.8e5
    // times the spacing of the doubles at b, and the trapezoid rule stopped further off than its accuracy.
    // MidPoint takes its second offset, 5 dx / 6, as dx - dx / 6, which is finite wherever dx is; taken as
    // 5.0 * dx / 6.0 it would overflow once dx passed a fifth of the largest double.
    struct Default
    {
        static Real integrate(const std::function<Real(Real)>& f, Real a, Real b, Real I, Size N)
        {
            Real sum = 0.0;
            Real dx = (b - a) / N;
            for (Size i = 0; i < N; ++i)
                sum += f(a + (i + 0.5) * dx);
            return (I + dx * sum) / 2.0;
        }
        static Size nbEvalutions() { return 2; }
    };

    struct MidPoint
    {
        // The midpoint rule on one interval, which each refinement's (I + dx * sum) / 3 assumes. Its node is
        // a + (b - a) / 2, as a + b can overflow where b - a doesn't.
        static Real start(const std::function<Real(Real)>& f, Real a, Real b) { return (b - a) * f(a + (b - a) / 2.0); }
        static Size startEvaluations() { return 1; }
        static Real integrate(const std::function<Real(Real)>& f, Real a, Real b, Real I, Size N)
        {
            Real sum = 0.0;
            Real dx = (b - a) / N;
            Real l = dx / 6.0, r = dx - l;
            for (Size i = 0; i < N; ++i)
            {
                Real x = a + i * dx;
                sum += f(x + l) + f(x + r);
            }
            return (I + dx * sum) / 3.0;
        }
        static Size nbEvalutions() { return 3; }
    };

}

#endif
