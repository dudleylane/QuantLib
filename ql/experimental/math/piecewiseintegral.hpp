/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2015 Peter Caspers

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

/*! \file piecewiseintegral.hpp
    \brief Integral of a piecewise well behaved function using
           a custom integrator for the pieces. It can be forced
           that the function is integrated only over intervals
           strictly not containing the critical points
*/

#ifndef quantlib_piecewise_integral_hpp
#define quantlib_piecewise_integral_hpp

#include <ql/math/comparison.hpp>
#include <ql/math/integrals/integral.hpp>
#include <ql/shared_ptr.hpp>
#include <ql/utilities/null.hpp>
#include <algorithm>
#include <vector>

namespace QuantLib
{

    //! Integral of a function over the pieces between its critical points
    /*! Each piece is integrated with the integrator given. numberOfEvaluations() is the sum of the pieces', and
        absoluteError() the sum of their errors where every piece's integration succeeded, Null<Real>() otherwise;
        integrationSuccess() is whether that isn't Null<Real>(), since the integral's own accuracy and
        maxEvaluations() aren't used (#716).
    */
    class PiecewiseIntegral : public Integrator
    {
      public:
        PiecewiseIntegral(ext::shared_ptr<Integrator> integrator,
                          std::vector<Real> criticalPoints,
                          bool avoidCriticalPoints = true);

        //! whether every piece's integration succeeded
        bool integrationSuccess() const override;

      protected:
        Real integrate(const std::function<Real(Real)>& f, Real a, Real b) const override;

      private:
        Real integrate_h(const std::function<Real(Real)>& f, Real a, Real b, Real& error) const;
        const ext::shared_ptr<Integrator> integrator_;
        std::vector<Real> criticalPoints_;
        const Real eps_;
    };

    // inline

    inline bool PiecewiseIntegral::integrationSuccess() const
    {
        return absoluteError() != Null<Real>();
    }

    inline Real PiecewiseIntegral::integrate_h(const std::function<Real(Real)>& f, Real a, Real b, Real& error) const
    {

        if (close_enough(a, b))
            return 0.0;
        Real result = (*integrator_)(f, a, b);
        increaseNumberOfEvaluations(integrator_->numberOfEvaluations());
        // the sum of the pieces' errors, while every piece's integration succeeds with an estimate
        if (error != Null<Real>())
        {
            if (integrator_->integrationSuccess() && integrator_->absoluteError() != Null<Real>())
                error += integrator_->absoluteError();
            else
                error = Null<Real>();
        }
        return result;
    }

    inline Real PiecewiseIntegral::integrate(const std::function<Real(Real)>& f, Real a, Real b) const
    {

        auto a0 = std::lower_bound(criticalPoints_.begin(), criticalPoints_.end(), a);

        auto b0 = std::lower_bound(criticalPoints_.begin(), criticalPoints_.end(), b);

        Real error = 0.0;

        if (a0 == criticalPoints_.end())
        {
            Real tmp = 1.0;
            if (!criticalPoints_.empty())
            {
                if (close_enough(a, criticalPoints_.back()))
                {
                    tmp = eps_;
                }
            }
            Real res = integrate_h(f, a * tmp, b, error);
            setAbsoluteError(error);
            return res;
        }

        Real res = 0.0;

        if (!close_enough(a, *a0))
        {
            res += integrate_h(f, a, std::min(*a0 / eps_, b), error);
        }

        if (b0 == criticalPoints_.end())
        {
            --b0;
            if (!close_enough(*b0, b))
            {
                res += integrate_h(f, (*b0) * eps_, b, error);
            }
        }

        for (auto x = a0; x < b0; ++x)
        {
            res += integrate_h(f, (*x) * eps_, std::min(*(x + 1) / eps_, b), error);
        }

        setAbsoluteError(error);
        return res;
    }

} // namespace QuantLib

#endif
