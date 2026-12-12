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
#include <ql/experimental/variancegamma/fftvanillaengine.hpp>
#include <ql/pricingengines/riskfreeclock.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <complex>

namespace QuantLib
{

    FFTVanillaEngine::FFTVanillaEngine(const ext::shared_ptr<GeneralizedBlackScholesProcess>& process,
                                       Real logStrikeSpacing)
    : FFTEngine(process, logStrikeSpacing)
    {
    }

    std::unique_ptr<FFTEngine> FFTVanillaEngine::clone() const
    {
        ext::shared_ptr<GeneralizedBlackScholesProcess> process =
            ext::dynamic_pointer_cast<GeneralizedBlackScholesProcess>(process_);
        return std::unique_ptr<FFTEngine>(new FFTVanillaEngine(process, lambda_));
    }

    void FFTVanillaEngine::precalculateExpiry(Date d)
    {
        ext::shared_ptr<GeneralizedBlackScholesProcess> process =
            ext::dynamic_pointer_cast<GeneralizedBlackScholesProcess>(process_);

        // each curve from its own reference date, with none of it before (#518, #615)
        dividendDiscount_ = detail::discountOnClock(process->dividendYield(), d);
        riskFreeDiscount_ = detail::riskFreeDiscountOnClock(*process, d);

        // the engine's time, from the clock's start, the earliest of the structures' reference dates (#615)
        t_ = detail::clockTime(*process, d);

        ext::shared_ptr<BlackConstantVol> constVol =
            ext::dynamic_pointer_cast<BlackConstantVol>(*(process->blackVolatility()));
        QL_REQUIRE(constVol, "Constant volatility required");
        Real vol = constVol->blackVol(0.0, 0.0);
        // per year of t_'s day counter, the risk-free curve's, as the transform multiplies it by t_ (#519), over the
        // volatility's own time of the date, with none of it before its reference date (#518)
        var_ = vol * vol * detail::perYearOf(detail::ownTime(*constVol, d), t_);
    }

    std::complex<Real> FFTVanillaEngine::complexFourierTransform(std::complex<Real> u) const
    {
        std::complex<Real> i1(0, 1);

        Real s = process_->x0();

        std::complex<Real> phi = std::exp(i1 * u * (std::log(s) - (var_ * t_) / 2.0) - (var_ * u * u * t_) / 2.0);
        phi = phi * std::pow(dividendDiscount_ / riskFreeDiscount_, i1 * u);
        return phi;
    }

    Real FFTVanillaEngine::transformTail(Real logStrike, Real alpha, Real lastPoint, Real spacing) const
    {
        // With a = V / 2, V the variance to the expiry, m = ln S0 - a + ln(Dq / Dr) and beta = alpha + 1, the damped
        // call's transform times e^(-ivk) is Dr e^(beta m + a beta^2 + ivc - a v^2) / ((alpha + iv) (beta + iv)),
        // c = m + 2 a beta - k. The Gaussian decays along rays from U within pi/4 of the real axis, and e^(ivc) along
        // those on c's side: the tail is taken along the one at pi/8.
        const Real a = var_ * t_ / 2.0, beta = alpha + 1.0, U = lastPoint;
        const Real m = std::log(process_->x0()) - a + std::log(dividendDiscount_ / riskFreeDiscount_);
        const Real c = m + 2.0 * a * beta - logStrike;
        const Real logConstant = std::log(riskFreeDiscount_) + beta * m + a * beta * beta;
        const Real angle = (c >= 0.0 ? M_PI : -M_PI) / 8.0;
        const Real cosine = std::cos(angle), sine = std::sin(angle), cosine2 = std::cos(2.0 * angle);
        const auto alongRay = [=](Real s)
        {
            // at v = U + s e^(i angle); the exponent's real part as terms of one sign but the first, which never
            // gives inf - inf, and the denominator divided out factor by factor
            const Real vr = U + s * cosine, vi = s * sine;
            const Real realOfSquare = U * U + s * (2.0 * U * cosine + s * cosine2);
            const Real re = logConstant - c * vi - (a > 0.0 ? a * realOfSquare : 0.0);
            const Real im = vr * (c - 2.0 * a * vi);
            return std::exp(std::complex<Real>(re, im)) / std::complex<Real>(alpha - vi, vr) /
                   std::complex<Real>(beta - vi, vr);
        };
        const std::complex<Real> i1(0.0, 1.0);
        const std::complex<Real> logDerivativeAtU = i1 * c - 2.0 * a * U - i1 / (alpha + i1 * U) - i1 / (beta + i1 * U);
        return integrateTail(alongRay, logDerivativeAtU, std::polar(1.0, angle), spacing);
    }

    Real FFTVanillaEngine::discountFactor(Date d) const
    {
        ext::shared_ptr<GeneralizedBlackScholesProcess> process =
            ext::dynamic_pointer_cast<GeneralizedBlackScholesProcess>(process_);
        // as riskFreeDiscount_ is read (#615)
        return detail::riskFreeDiscountOnClock(*process, d);
    }

    Real FFTVanillaEngine::dividendYield(Date d) const
    {
        ext::shared_ptr<GeneralizedBlackScholesProcess> process =
            ext::dynamic_pointer_cast<GeneralizedBlackScholesProcess>(process_);
        // as dividendDiscount_ is read (#518)
        return detail::discountOnClock(process->dividendYield(), d);
    }

}
