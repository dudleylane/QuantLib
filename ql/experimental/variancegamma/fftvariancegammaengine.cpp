/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
Copyright (C) 2010 Adrian O' Neill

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

#include <ql/exercise.hpp>
#include <ql/experimental/variancegamma/fftvariancegammaengine.hpp>
#include <cmath>

namespace QuantLib
{

    FFTVarianceGammaEngine::FFTVarianceGammaEngine(const ext::shared_ptr<VarianceGammaProcess>& process,
                                                   Real logStrikeSpacing)
    : FFTEngine(process, logStrikeSpacing)
    {
    }

    std::unique_ptr<FFTEngine> FFTVarianceGammaEngine::clone() const
    {
        ext::shared_ptr<VarianceGammaProcess> process = ext::dynamic_pointer_cast<VarianceGammaProcess>(process_);
        return std::unique_ptr<FFTEngine>(new FFTVarianceGammaEngine(process, lambda_));
    }

    void FFTVarianceGammaEngine::precalculateExpiry(Date d)
    {
        ext::shared_ptr<VarianceGammaProcess> process = ext::dynamic_pointer_cast<VarianceGammaProcess>(process_);

        dividendDiscount_ = process->dividendYield()->discount(d);
        riskFreeDiscount_ = process->riskFreeRate()->discount(d);

        DayCounter rfdc = process->riskFreeRate()->dayCounter();
        t_ = rfdc.yearFraction(process->riskFreeRate()->referenceDate(), d);

        sigma_ = process->sigma();
        nu_ = process->nu();
        theta_ = process->theta();
    }

    std::complex<Real> FFTVarianceGammaEngine::complexFourierTransform(std::complex<Real> u) const
    {
        Real s = process_->x0();

        std::complex<Real> i1(0, 1);

        Real omega = std::log(1.0 - theta_ * nu_ - sigma_ * sigma_ * nu_ / 2.0) / nu_;
        std::complex<Real> phi =
            std::exp(i1 * u * (std::log(s) + omega * t_)) * std::pow(dividendDiscount_ / riskFreeDiscount_, i1 * u);
        phi = phi * (std::pow((1.0 - i1 * theta_ * nu_ * u + sigma_ * sigma_ * nu_ * u * u / 2.0), (-t_ / nu_)));

        return phi;
    }

    Real FFTVarianceGammaEngine::criticalMoment() const
    {
        // E[S^p] is finite where a p^2 + b p < 1, a = sigma^2 nu / 2 and b = theta nu: below the positive root of
        // a p^2 + b p - 1, taken in the form that doesn't cancel (#601)
        const Real a = sigma_ * sigma_ * nu_ / 2.0, b = theta_ * nu_;
        if (a == 0.0)
            return b > 0.0 ? 1.0 / b : QL_MAX_REAL;
        const Real root = std::sqrt(b * b + 4.0 * a);
        return b >= 0.0 ? 2.0 / (b + root) : (root - b) / (2.0 * a);
    }

    Real FFTVarianceGammaEngine::transformTail(Real logStrike, Real alpha, Real lastPoint, Real spacing) const
    {
        // With x = ln S0 + omega t + ln(Dq / Dr), beta = alpha + 1 and a = t / nu, the damped call's transform times
        // e^(-ivk) is Dr e^(beta x + ivc) g(z)^(-a) / ((alpha + iv) (beta + iv)), c = x - k and z = v - i beta, where
        // g(z) = 1 - i theta nu z + sigma^2 nu z^2 / 2 = (1 - i mu+ z) (1 + i mu- z), with mu+- = (r +- theta nu) / 2,
        // r the square root of (theta nu)^2 + 2 sigma^2 nu, taken in the forms that don't cancel. g's zeros and the
        // denominator's lie on the imaginary axis, and the tail is taken along the vertical ray from U on c's side,
        // where e^(ivc) decays: each of g's factors keeps its imaginary part's sign there, so the principal logarithm
        // of their product is the continuation of the transform's, and it can't give inf - inf.
        const Real omega = std::log(1.0 - theta_ * nu_ - sigma_ * sigma_ * nu_ / 2.0) / nu_;
        const Real x = std::log(process_->x0()) + omega * t_ + std::log(dividendDiscount_ / riskFreeDiscount_);
        const Real beta = alpha + 1.0, a = t_ / nu_, U = lastPoint, c = x - logStrike;
        const Real h = sigma_ * sigma_ * nu_ / 2.0, b = theta_ * nu_, r = std::sqrt(b * b + 4.0 * h);
        const Real muPlus = b >= 0.0 ? (r + b) / 2.0 : 2.0 * h / (r - b);
        const Real muMinus = b <= 0.0 ? (r - b) / 2.0 : 2.0 * h / (r + b);
        const Real logConstant = std::log(riskFreeDiscount_) + beta * x;
        const Real side = c >= 0.0 ? 1.0 : -1.0;
        const std::complex<Real> i1(0.0, 1.0);
        const auto alongRay = [=](Real s)
        {
            const std::complex<Real> v(U, side * s), z = v - i1 * beta;
            return std::exp(logConstant + i1 * v * c -
                            a * std::log((1.0 - i1 * muPlus * z) * (1.0 + i1 * muMinus * z))) /
                   ((alpha + i1 * v) * (beta + i1 * v));
        };
        const std::complex<Real> z(U, -beta);
        const std::complex<Real> logDerivativeAtU =
            i1 * c - a * (-i1 * muPlus / (1.0 - i1 * muPlus * z) + i1 * muMinus / (1.0 + i1 * muMinus * z)) -
            i1 / (alpha + i1 * U) - i1 / (beta + i1 * U);
        return integrateTail(alongRay, logDerivativeAtU, side * i1, spacing);
    }

    Real FFTVarianceGammaEngine::discountFactor(Date d) const
    {
        ext::shared_ptr<VarianceGammaProcess> process = ext::dynamic_pointer_cast<VarianceGammaProcess>(process_);
        return process->riskFreeRate()->discount(d);
    }

    Real FFTVarianceGammaEngine::dividendYield(Date d) const
    {
        ext::shared_ptr<VarianceGammaProcess> process = ext::dynamic_pointer_cast<VarianceGammaProcess>(process_);
        return process->dividendYield()->discount(d);
    }

}
