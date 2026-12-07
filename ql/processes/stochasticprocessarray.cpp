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

#include <ql/math/matrixutilities/pseudosqrt.hpp>
#include <ql/processes/stochasticprocessarray.hpp>
#include <cmath>

namespace QuantLib
{

    StochasticProcessArray::StochasticProcessArray(const std::vector<ext::shared_ptr<StochasticProcess1D>>& processes,
                                                   const Matrix& correlation)
    : processes_(processes), sqrtCorrelation_(pseudoSqrt(correlation, SalvagingAlgorithm::Spectral))
    {

        QL_REQUIRE(!processes.empty(), "no processes given");
        QL_REQUIRE(correlation.rows() == processes.size(), "mismatch between number of processes "
                                                           "and size of correlation matrix");
        for (auto& process : processes_)
        {
            QL_REQUIRE(process, "null 1-D stochastic process");
            registerWith(process);
        }
    }

    Size StochasticProcessArray::size() const
    {
        return processes_.size();
    }

    Array StochasticProcessArray::initialValues() const
    {
        Array tmp(size());
        for (Size i = 0; i < size(); ++i)
            tmp[i] = processes_[i]->x0();
        return tmp;
    }

    void StochasticProcessArray::updateClocks() const
    {
        clocks_.assign(processes_.size(), detail::ClockMap());
        instantClocks_.assign(processes_.size(), detail::ClockMap());
        const auto first = ext::dynamic_pointer_cast<GeneralizedBlackScholesProcess>(processes_[0]);
        if (first && !first->riskFreeRate().empty())
        {
            const DayCounter dayCounter = first->riskFreeRate()->dayCounter();
            const Date reference = first->riskFreeRate()->referenceDate();
            for (Size j = 1; j < processes_.size(); ++j)
            {
                const auto process = ext::dynamic_pointer_cast<GeneralizedBlackScholesProcess>(processes_[j]);
                if (process && !process->riskFreeRate().empty())
                {
                    const Handle<YieldTermStructure>& riskFree = process->riskFreeRate();
                    clocks_[j] =
                        detail::ClockMap(dayCounter, reference, riskFree->dayCounter(), riskFree->referenceDate());
                    instantClocks_[j] = detail::ClockMap(dayCounter, reference, riskFree->dayCounter(), reference);
                }
            }
        }
        clocksUpdated_ = true;
    }

    const detail::ClockMap& StochasticProcessArray::clock(Size i) const
    {
        if (!clocksUpdated_)
            updateClocks();
        return clocks_[i];
    }

    const detail::ClockMap& StochasticProcessArray::instantClock(Size i) const
    {
        if (!clocksUpdated_)
            updateClocks();
        return instantClocks_[i];
    }

    void StochasticProcessArray::update()
    {
        clocksUpdated_ = false;
        StochasticProcess::update();
    }

    Array StochasticProcessArray::drift(Time t, const Array& x) const
    {
        Array tmp(size());
        for (Size i = 0; i < size(); ++i)
        {
            // an instantaneous read: mapped only where the map's slope is constant within each calendar year (#520),
            // from the first process's reference date (#569)
            const detail::ClockMap& c = instantClock(i);
            if (!c.hasEvenSlope())
                tmp[i] = processes_[i]->drift(t, x[i]);
            else
                tmp[i] = processes_[i]->drift(c(t), x[i]) * c.slope(t);
        }
        return tmp;
    }

    Matrix StochasticProcessArray::diffusion(Time t, const Array& x) const
    {
        Matrix tmp = sqrtCorrelation_;
        for (Size i = 0; i < size(); ++i)
        {
            const detail::ClockMap& c = instantClock(i);
            Real sigma = !c.hasEvenSlope() ? processes_[i]->diffusion(t, x[i]) :
                                             processes_[i]->diffusion(c(t), x[i]) * std::sqrt(c.slope(t));
            std::transform(tmp.row_begin(i), tmp.row_end(i), tmp.row_begin(i),
                           [=](Real x) -> Real { return x * sigma; });
        }
        return tmp;
    }

    Array StochasticProcessArray::expectation(Time t0, const Array& x0, Time dt) const
    {
        Array tmp(size());
        for (Size i = 0; i < size(); ++i)
        {
            // a read over a span: between the dates of its ends (#520)
            const detail::ClockMap& c = clock(i);
            if (c.isIdentity())
            {
                tmp[i] = processes_[i]->expectation(t0, x0[i], dt);
            }
            else
            {
                const Time s0 = c(t0);
                tmp[i] = processes_[i]->expectation(s0, x0[i], c(t0 + dt) - s0);
            }
        }
        return tmp;
    }

    Matrix StochasticProcessArray::stdDeviation(Time t0, const Array& x0, Time dt) const
    {
        Matrix tmp = sqrtCorrelation_;
        for (Size i = 0; i < size(); ++i)
        {
            const detail::ClockMap& c = clock(i);
            Real sigma;
            if (c.isIdentity())
            {
                sigma = processes_[i]->stdDeviation(t0, x0[i], dt);
            }
            else
            {
                const Time s0 = c(t0);
                sigma = processes_[i]->stdDeviation(s0, x0[i], c(t0 + dt) - s0);
            }
            std::transform(tmp.row_begin(i), tmp.row_end(i), tmp.row_begin(i),
                           [=](Real x) -> Real { return x * sigma; });
        }
        return tmp;
    }

    Matrix StochasticProcessArray::covariance(Time t0, const Array& x0, Time dt) const
    {
        Matrix tmp = stdDeviation(t0, x0, dt);
        return tmp * transpose(tmp);
    }

    Array StochasticProcessArray::evolve(Time t0, const Array& x0, Time dt, const Array& dw) const
    {
        const Array dz = sqrtCorrelation_ * dw;

        Array tmp(size());
        for (Size i = 0; i < size(); ++i)
        {
            const detail::ClockMap& c = clock(i);
            if (c.isIdentity())
            {
                tmp[i] = processes_[i]->evolve(t0, x0[i], dt, dz[i]);
            }
            else
            {
                const Time s0 = c(t0);
                tmp[i] = processes_[i]->evolve(s0, x0[i], c(t0 + dt) - s0, dz[i]);
            }
        }
        return tmp;
    }

    Array StochasticProcessArray::apply(const Array& x0, const Array& dx) const
    {
        Array tmp(size());
        for (Size i = 0; i < size(); ++i)
            tmp[i] = processes_[i]->apply(x0[i], dx[i]);
        return tmp;
    }

    Time StochasticProcessArray::time(const Date& d) const
    {
        return processes_[0]->time(d);
    }

    const ext::shared_ptr<StochasticProcess1D>& StochasticProcessArray::process(Size i) const
    {
        return processes_[i];
    }

    Matrix StochasticProcessArray::correlation() const
    {
        return sqrtCorrelation_ * transpose(sqrtCorrelation_);
    }

}
