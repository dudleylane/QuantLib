/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2015 Johannes Göttker-Schnetmann
 Copyright (C) 2015 Klaus Spanderen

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

#include <ql/math/expm1.hpp>
#include <ql/math/functional.hpp>
#include <ql/math/integrals/gausslobattointegral.hpp>
#include <ql/methods/finitedifferences/utilities/bsmrndcalculator.hpp>
#include <ql/methods/finitedifferences/utilities/hestonrndcalculator.hpp>
#include <ql/pricingengines/vanilla/analytichestonengine.hpp>
#include <ql/processes/blackscholesprocess.hpp>
#include <ql/processes/hestonprocess.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/time/calendars/nullcalendar.hpp>
#include <complex>
#include <utility>

namespace QuantLib
{

    namespace
    {
        struct HestonParams
        {
            Real v0, kappa, theta, sigma, rho;
        };

        HestonParams getHestonParams(const ext::shared_ptr<HestonProcess>& process)
        {
            const HestonParams p = {process->v0(), process->kappa(), process->theta(), process->sigma(),
                                    process->rho()};
            return p;
        }

        std::complex<Real> gamma(const HestonParams& p, Real p_x)
        {
            return std::complex<Real>(p.kappa, p.rho * p.sigma * p_x);
        }

        std::complex<Real> omega(const HestonParams& p, Real p_x)
        {
            const std::complex<Real> g = gamma(p, p_x);
            return std::sqrt(g * g + p.sigma * p.sigma * std::complex<Real>(p_x * p_x, -p_x));
        }

        class CpxPv_Helper
        {
          public:
            CpxPv_Helper(const HestonParams& p, Real x, Time t)
            : p_(p), t_(t), x_(x),
              c_inf_(std::min(10.0, std::max(0.0001, std::sqrt(1.0 - squared(p_.rho)) / p_.sigma)) *
                     (p_.v0 + p_.kappa * p_.theta * t))
            {
            }

            Real p0(Real p_x) const
            {
                if (p_x < QL_EPSILON)
                {
                    return 0.0;
                }

                const Real u_x = std::max(QL_EPSILON, -std::log(p_x) / c_inf_);
                return std::real(phi(u_x) / ((p_x * c_inf_) * std::complex<Real>(0.0, u_x)));
            }

          private:
            std::complex<Real> phi(Real p_x) const
            {
                const Real sigma2 = p_.sigma * p_.sigma;
                const std::complex<Real> g = gamma(p_, p_x);
                const std::complex<Real> o = omega(p_, p_x);
                const std::complex<Real> gamma = (g - o) / (g + o);

                return 2.0 *
                       std::exp(std::complex<Real>(0.0, p_x * x_) -
                                p_.v0 * std::complex<Real>(p_x * p_x, -p_x) /
                                    (g + o * (1.0 + std::exp(-o * t_)) / (1.0 - std::exp(-o * t_))) +
                                p_.kappa * p_.theta / sigma2 *
                                    ((g - o) * t_ - 2.0 * std::log((1.0 - gamma * std::exp(-o * t_)) / (1.0 - gamma))));
            }

            const HestonParams p_;
            const Time t_;
            const Real x_, c_inf_;
        };
    }


    HestonRNDCalculator::HestonRNDCalculator(ext::shared_ptr<HestonProcess> hestonProcess,
                                             Real integrationEps,
                                             Size maxIntegrationIterations)
    : hestonProcess_(std::move(hestonProcess)), x0_(std::log(hestonProcess_->s0()->value())),
      integrationEps_(integrationEps), maxIntegrationIterations_(maxIntegrationIterations)
    {
    }

    Real HestonRNDCalculator::x_t(Real x, Time t) const
    {
        const DiscountFactor dr = hestonProcess_->riskFreeRate()->discount(t);
        const DiscountFactor dq = hestonProcess_->dividendYield()->discount(t);

        return x - x0_ + std::log(dr / dq);
    }

    Real HestonRNDCalculator::pdf(Real x, Time t) const
    {
        // the density of log(S_t / F) at x_t, which is the density of log S_t at x. Until #387 it was a Gauss-Lobatto
        // of Dragulescu and Yakovenko's form mapped onto (0, 1]: up to 4.1e-7 off at its absolute accuracy of 1e-7,
        // and 1e-8 to 1.7e-7 off where the characteristic function decays fast, the body included.
        return detail::HestonLogMoneynessDistribution(hestonProcess_->v0(), hestonProcess_->kappa(),
                                                      hestonProcess_->theta(), hestonProcess_->sigma(),
                                                      hestonProcess_->rho(), t)
            .density(x_t(x, t), 0.1 * integrationEps_, maxIntegrationIterations_);
    }

    Real HestonRNDCalculator::cdf(Real x, Time t) const
    {
        CpxPv_Helper helper(getHestonParams(hestonProcess_), x_t(x, t), t);

        return GaussLobattoIntegral(maxIntegrationIterations_,
                                    0.1 * integrationEps_)([&](Real p_x) { return helper.p0(p_x); }, 0.0, 1.0) /
                   M_TWOPI +
               0.5;
    }

    Real HestonRNDCalculator::invcdf(Real p, Time t) const
    {
        const Real v0 = hestonProcess_->v0();
        const Real kappa = hestonProcess_->kappa();
        const Real theta = hestonProcess_->theta();

        // through expm1, which keeps its precision where kappa t is small, and is 1 where it is 0
        const Volatility expVol = std::sqrt(theta + (v0 - theta) * detail::decayRatio(kappa * t));

        const ext::shared_ptr<BlackScholesMertonProcess> bsmProcess(ext::make_shared<BlackScholesMertonProcess>(
            hestonProcess_->s0(), hestonProcess_->dividendYield(), hestonProcess_->riskFreeRate(),
            Handle<BlackVolTermStructure>(
                ext::make_shared<BlackConstantVol>(hestonProcess_->riskFreeRate()->referenceDate(), NullCalendar(),
                                                   expVol, hestonProcess_->riskFreeRate()->dayCounter()))));

        const Real guess = BSMRNDCalculator(bsmProcess).invcdf(p, t);

        return RiskNeutralDensityCalculator::InvCDFHelper(this, guess, 0.1 * integrationEps_, maxIntegrationIterations_)
            .inverseCDF(p, t);
    }

    detail::HestonLogMoneynessDistribution::HestonLogMoneynessDistribution(
        Real v0, Real kappa, Real theta, Real sigma, Real rho, Time t)
    : v0_(v0), kappa_(kappa), theta_(theta), sigma_(sigma), rho_(rho), t_(t),
      // through decayRatio, which keeps its precision where kappa t is small and is 1 where it is 0
      variance_((theta + (v0 - theta) * decayRatio(kappa * t)) * t)
    {
        QL_REQUIRE(t >= 0.0, "negative time (" << t << ") given");
        pMinus_ = momentBound(false);
        pPlus_ = momentBound(true);
    }

    std::complex<Real> detail::HestonLogMoneynessDistribution::lnPsi(const std::complex<Real>& w) const
    {
        // log psi(w), psi(w) = E[e^{-i w X}]; hestonLnChF's is E[e^{i z X}], so z = -w
        return hestonLnChF(kappa_, theta_, sigma_, rho_, v0_, -w, t_);
    }

    Real detail::HestonLogMoneynessDistribution::logMoment(Real a) const
    {
        return std::real(lnPsi(std::complex<Real>(0.0, a)));
    }

    Real detail::HestonLogMoneynessDistribution::explosionTime(Real q) const
    {
        // the time at which E[S_t^q] becomes infinite, solving the moment's Riccati equation; none for q in [0, 1]
        if (q * (q - 1.0) <= 0.0)
            return QL_MAX_REAL;
        const Real k = kappa_ - rho_ * sigma_ * q, D = k * k - sigma_ * sigma_ * q * (q - 1.0);
        if (D >= 0.0)
        {
            if (k >= 0.0)
                return QL_MAX_REAL;
            // log((-k + g) / (-k - g)) / g, which is 2 / -k where g is 0
            const Real g = std::sqrt(D);
            return g == 0.0 ? -2.0 / k : std::log1p(2.0 * g / (-k - g)) / g;
        }
        // (2 / b) (pi / 2 + atan(k / b)), which cancels where k / b is large and negative
        const Real b = std::sqrt(-D);
        return 2.0 / b * (k < 0.0 ? std::atan(b / -k) : M_PI_2 + std::atan(k / b));
    }

    Real detail::HestonLogMoneynessDistribution::momentBound(bool upper) const
    {
        // the order beyond [0, 1] whose explosion time is t, by bisection, held to +-200
        Real inside = upper ? 1.0 : 0.0, outside = upper ? 200.0 : -200.0;
        if (explosionTime(outside) > t_)
            return outside;
        for (;;)
        {
            const Real m = 0.5 * (inside + outside);
            if (m == inside || m == outside)
                return inside;
            (explosionTime(m) > t_ ? inside : outside) = m;
        }
    }

    Real detail::HestonLogMoneynessDistribution::saddlePoint(Real y) const
    {
        // the a minimising -a y + log E[e^{aX}], which is convex, on 0.98 of the strip, by golden section
        const Real g = 0.5 * (std::sqrt(5.0) - 1.0);
        Real lo = 0.98 * pMinus_, hi = 0.98 * pPlus_;
        Real x1 = hi - g * (hi - lo), x2 = lo + g * (hi - lo);
        Real f1 = -x1 * y + logMoment(x1), f2 = -x2 * y + logMoment(x2);
        for (Size i = 0; i < 60; ++i)
        {
            if (f1 < f2)
            {
                hi = x2;
                x2 = x1;
                f2 = f1;
                x1 = hi - g * (hi - lo);
                f1 = -x1 * y + logMoment(x1);
            }
            else
            {
                lo = x1;
                x1 = x2;
                f1 = f2;
                x2 = lo + g * (hi - lo);
                f2 = -x2 * y + logMoment(x2);
            }
        }
        return 0.5 * (lo + hi);
    }

    Real detail::HestonLogMoneynessDistribution::cutoff(Real a, Real logM) const
    {
        // where |psi(-v + i a)| falls below 1e-16 of M(a) = E[e^{aX}], its value at v = 0; exp(-36.84) = 1e-16
        Real v = 0.5;
        while (std::real(lnPsi(std::complex<Real>(-v, a))) - logM >= -36.84)
        {
            QL_REQUIRE(v < 1e5, "the characteristic function at Im w = "
                                    << a << " is still above 1e-16 of its value at 0 at Re w = " << v
                                    << ", too slow a decay to invert");
            v *= 1.25;
        }
        return v;
    }

    Real detail::HestonLogMoneynessDistribution::density(Real y, Real absoluteAccuracy, Size maxEvaluations) const
    {
        QL_REQUIRE(variance_ > 0.0, "log(S_t / F) has no density where the expected integrated variance is 0");
        // p(y) = e^{-a y} (1/pi) int_0^inf Re(e^{-i v y} psi(-v + i a)) dv, for any a in the strip; the integrand is
        // taken over M(a), so it is at most 1/pi, and the accuracy over e^{-a y} M(a)
        const Real a = saddlePoint(y), logM = logMoment(a), logScale = -a * y + logM, v = cutoff(a, logM);
        const auto f = [&](Real u)
        {
            return std::real(std::exp(std::complex<Real>(0.0, -u * y) + lnPsi(std::complex<Real>(-u, a)) - logM)) /
                   M_PI;
        };
        const GaussLobattoIntegral integral(maxEvaluations, std::max(absoluteAccuracy * std::exp(-logScale), 1e-15),
                                            Null<Real>(), false);
        return std::exp(logScale) * integral(f, 0.0, v);
    }

    Real detail::HestonLogMoneynessDistribution::tail(
        Real y, Real s, bool upper, Real absoluteAccuracy, Size maxEvaluations) const
    {
        QL_REQUIRE(variance_ > 0.0, "log(S_t / F) has no density where the expected integrated variance is 0");
        QL_REQUIRE(s > pMinus_ && s < pPlus_,
                   "E[e^{" << s << " X}] is finite only for orders in (" << pMinus_ << ", " << pPlus_ << ")");
        // e^{-(a - s) y} (1/pi) int_0^inf Re(e^{-i v y} psi(-v + i a) / (a - s + i v)) dv, its sign by the side,
        // on the line Im w = a between s and the strip's end on the tail's side, where e^{-(a - s) y} M(a) / |a - s|
        // is least on a grid of 400
        const Real lo = upper ? s : s - 0.98 * (s - pMinus_), hi = upper ? s + 0.98 * (pPlus_ - s) : s;
        Real best = QL_MAX_REAL, a = 0.5 * (lo + hi);
        for (Size i = 1; i < 400; ++i)
        {
            const Real c = lo + (hi - lo) * i / 400.0;
            const Real m = -(c - s) * y + logMoment(c) - std::log(std::fabs(c - s));
            if (m < best)
            {
                best = m;
                a = c;
            }
        }
        const Real logM = logMoment(a), as = a - s, logScale = -as * y + logM - std::log(std::fabs(as));
        const Real v = cutoff(a, logM);
        const auto f = [&](Real u)
        {
            return std::real(std::exp(std::complex<Real>(0.0, -u * y) + lnPsi(std::complex<Real>(-u, a)) - logM) /
                             std::complex<Real>(as, u)) *
                   std::fabs(as) / M_PI;
        };
        const GaussLobattoIntegral integral(maxEvaluations, std::max(absoluteAccuracy * std::exp(-logScale), 1e-15),
                                            Null<Real>(), false);
        const Real r = std::exp(logScale) * integral(f, 0.0, v);
        return upper ? r : -r;
    }
}
