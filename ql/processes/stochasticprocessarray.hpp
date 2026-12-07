/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2005 Klaus Spanderen
 Copyright (C) 2005 StatPro Italia srl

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

/*! \file stochasticprocessarray.hpp
    \brief Array of correlated 1-D stochastic processes
*/

#ifndef quantlib_stochastic_process_array_hpp
#define quantlib_stochastic_process_array_hpp

#include <ql/processes/blackscholesprocess.hpp>
#include <ql/stochasticprocess.hpp>
#include <vector>

namespace QuantLib
{

    //! %Array of correlated 1-D stochastic processes
    /*! The array's time is the first process's, as time() gives it.  A Black-Scholes process whose risk-free curve
        counts days otherwise than the first one's, or starts later, is passed its own time of the same date, as
        detail::ClockMap maps it where the first risk-free day counter has an inverse (#520): for its reads over a
        span, between the dates of the span's ends, from its risk-free curve's reference date where that is the
        later, with none of the span before it (#559), and from the first one's otherwise; for its drift and
        diffusion, per unit of the array's time, from the first one's reference date, only where the map's slope is
        constant within each calendar year (#569).  Every other process is passed the array's time.

        \ingroup processes
    */
    class StochasticProcessArray : public StochasticProcess
    {
      public:
        StochasticProcessArray(const std::vector<ext::shared_ptr<StochasticProcess1D>>&, const Matrix& correlation);
        // stochastic process interface
        Size size() const override;
        Array initialValues() const override;
        Array drift(Time t, const Array& x) const override;
        Array expectation(Time t0, const Array& x0, Time dt) const override;

        Matrix diffusion(Time t, const Array& x) const override;
        Matrix covariance(Time t0, const Array& x0, Time dt) const override;
        Matrix stdDeviation(Time t0, const Array& x0, Time dt) const override;

        Array apply(const Array& x0, const Array& dx) const override;
        Array evolve(Time t0, const Array& x0, Time dt, const Array& dw) const override;

        Time time(const Date&) const override;
        // inspectors
        const ext::shared_ptr<StochasticProcess1D>& process(Size i) const;
        Matrix correlation() const;
        //! \name Observer interface
        //@{
        void update() override;
        //@}

      protected:
        std::vector<ext::shared_ptr<StochasticProcess1D>> processes_;
        Matrix sqrtCorrelation_;

      private:
        // each process's time of the date of a time of the array's, built on first use after each update (#520):
        // for the reads over a span and, from the first process's reference date, for those at an instant (#559)
        mutable std::vector<detail::ClockMap> clocks_, instantClocks_;
        mutable bool clocksUpdated_ = false;
        void updateClocks() const;
        const detail::ClockMap& clock(Size i) const;
        const detail::ClockMap& instantClock(Size i) const;
    };

}


#endif
