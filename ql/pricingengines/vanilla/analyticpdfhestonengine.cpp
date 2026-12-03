/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2014, 2015 Klaus Spanderen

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

/*! \file analyticpdfhestonengine.cpp
    \brief Analytic engine for arbitrary European payoffs under the Heston model
*/

#include <ql/instruments/payoffs.hpp>
#include <ql/math/integrals/gausslobattointegral.hpp>
#include <ql/methods/finitedifferences/utilities/hestonrndcalculator.hpp>
#include <ql/pricingengines/vanilla/analyticpdfhestonengine.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <utility>
#include <vector>

namespace QuantLib
{

    AnalyticPDFHestonEngine::AnalyticPDFHestonEngine(ext::shared_ptr<HestonModel> model,
                                                     Real integrationEps_,
                                                     Size maxIntegrationIterations)
    : maxIntegrationIterations_(maxIntegrationIterations), integrationEps_(integrationEps_), model_(std::move(model))
    {
    }

    void AnalyticPDFHestonEngine::calculate() const
    {
        // this is an European option pricer
        QL_REQUIRE(arguments_.exercise->type() == Exercise::European, "not an European option");

        const ext::shared_ptr<HestonProcess>& process = model_->process();
        const Time t = process->time(arguments_.exercise->lastDate());
        const DiscountFactor rD = process->riskFreeRate()->discount(t);
        const Real F = process->s0()->value() * process->dividendYield()->discount(t) / rD;
        const Payoff& payoff = *arguments_.payoff;

        const detail::HestonLogMoneynessDistribution X(process->v0(), process->kappa(), process->theta(),
                                                       process->sigma(), process->rho(), t);
        const Real V = X.expectedIntegratedVariance();
        if (V == 0.0)
        {
            // S_t = F where no variance is expected: at t = 0, which only an option with includeReferenceDateEvents
            // reaches, or with v0 and theta both 0
            results_.value = rD * payoff(F);
            return;
        }

        const Real eps = integrationEps_;
        const Size budget = maxIntegrationIterations_;
        // the share of eps each part may take: the densities over the range, the body's integral, and each end
        const Real inner = 0.02, outer = 0.05, ends = 0.02;
        const auto failed = [budget](const std::string& where, const std::exception& e) -> std::string
        {
            std::ostringstream os;
            os << "AnalyticPDFHestonEngine: " << where << ": " << e.what() << " (gaussLobattoIntegrationOrder "
               << budget << ")";
            return os.str();
        };

        // the body in y = log(S_t / F): the mean -V/2 +- 8 standard deviations, widened to a strike +- 1
        const Real sd = std::sqrt(V);
        Real yL = -0.5 * V - 8.0 * sd, yU = -0.5 * V + 8.0 * sd;
        const auto striked = ext::dynamic_pointer_cast<StrikedTypePayoff>(arguments_.payoff);
        const bool atStrike = striked && striked->strike() > 0.0 && std::isfinite(striked->strike());
        const Real yK = atStrike ? std::log(striked->strike() / F) : 0.0;
        if (atStrike)
        {
            yL = std::min(yL, yK - sd);
            yU = std::max(yU, yK + sd);
        }

        // Each end is then held to where X's mass beyond it is negligible, since near rho = -1 or 1 it can end well
        // inside the mean +- 8 standard deviations (below): P(X > y) and E[e^X 1{X > y}] are below e^-46 above the
        // upper end by a Chernoff bound at the best c on a grid of 400, and likewise below the lower end. Where
        // E[e^{cX}] is infinite for every c > 1, E[e^X 1{X > y}] has no such bound, and the upper end isn't held.
        const Real pMinus = X.lowerMomentBound(), pPlus = X.upperMomentBound();
        const Real negligible = 46.0;
        if (pPlus > 1.0)
        {
            Real held = -QL_MAX_REAL;
            for (Real s : {0.0, 1.0})
            {
                Real best = QL_MAX_REAL;
                for (Size i = 1; i < 400; ++i)
                {
                    const Real c = s + 0.98 * (pPlus - s) * i / 400.0;
                    best = std::min(best, (X.logMoment(c) + negligible) / (c - s));
                }
                held = std::max(held, best);
            }
            yU = std::min(yU, held);
        }
        {
            Real held = QL_MAX_REAL;
            for (Real s : {0.0, 1.0})
            {
                Real best = -QL_MAX_REAL;
                for (Size i = 1; i < 400; ++i)
                {
                    const Real c = s - 0.98 * (s - pMinus) * i / 400.0;
                    best = std::max(best, -(X.logMoment(c) + negligible) / (s - c));
                }
                held = std::min(held, best);
            }
            yL = std::max(yL, held);
        }

        // Beyond the body, where 61 samples at factors of 2 find the payoff affine, f = a + b S, each tail is exact:
        // rD (a P + b F Q), P the probability beyond and Q = E[e^X] beyond. Elsewhere the body is extended to where a
        // Chernoff bound on the sampled growth C S^n is within its share; a growth outside the moments' strip has no
        // price.
        Real tails = 0.0, YL = yL, YU = yU;
        for (bool upper : {true, false})
        {
            const Real y0 = upper ? yU : yL;
            std::array<Real, 61> S, f;
            for (Size k = 0; k < S.size(); ++k)
            {
                S[k] = F * std::exp(y0) * std::ldexp(1.0, upper ? int(k) : -int(k));
                f[k] = payoff(S[k]);
                QL_REQUIRE(std::isfinite(f[k]),
                           "AnalyticPDFHestonEngine: the payoff is " << f[k] << " at S = " << S[k]);
            }
            const Real b = (f[1] - f[0]) / (S[1] - S[0]), a = f[0] - b * S[0];
            bool affine = true;
            for (Size k = 0; k < S.size(); ++k)
                if (std::fabs(f[k] - (a + b * S[k])) > 1e-12 * (std::fabs(a) + std::fabs(b) * S[k]) + 1e-300)
                    affine = false;
            if (affine)
            {
                try
                {
                    if (a != 0.0)
                        tails += rD * a * X.tail(y0, 0.0, upper, ends * eps / (2.0 * rD * std::fabs(a)), budget);
                    if (b != 0.0)
                        tails +=
                            rD * b * F * X.tail(y0, 1.0, upper, ends * eps / (2.0 * rD * std::fabs(b) * F), budget);
                }
                catch (std::exception& e)
                {
                    std::ostringstream where;
                    where << "the " << (upper ? "upper" : "lower") << " tail beyond log(S/F) = " << y0;
                    QL_FAIL(failed(where.str(), e));
                }
                continue;
            }

            Real n = 0.0, C = 0.0;
            if (f[60] != 0.0 && f[59] != 0.0)
                n = std::log(std::fabs(f[60] / f[59])) / std::log(S[60] / S[59]);
            for (Size k = 0; k < S.size(); ++k)
                C = std::max(C, std::fabs(f[k]) * std::pow(S[k], -n));
            if (C == 0.0)
                continue;
            // the end Y at which rD C F^n E[e^{cX}] e^{-(c - n) Y}, bounding the payoff's weight beyond it for any c
            // on n's far side within the strip, is the tail's share, at the best c on a grid of 400
            const Real logBound = std::log(rD * C) + n * std::log(F) - std::log(ends * eps);
            if (upper)
            {
                QL_REQUIRE(n < pPlus, "AnalyticPDFHestonEngine: the payoff grows as S^"
                                          << n << " as S grows, and E[S^" << n << "] is infinite (orders up to "
                                          << pPlus << " are finite)");
                const Real lo = std::max(n, 0.98 * pMinus);
                Real best = QL_MAX_REAL;
                for (Size i = 1; i < 400; ++i)
                {
                    const Real c = lo + 0.98 * (pPlus - lo) * i / 400.0;
                    best = std::min(best, (logBound + X.logMoment(c)) / (c - n));
                }
                YU = std::max(best, yU);
                QL_REQUIRE(YU + std::log(F) < 700.0,
                           "AnalyticPDFHestonEngine: the payoff's growth takes the range to S = e^"
                               << YU + std::log(F) << ", beyond double precision");
            }
            else
            {
                QL_REQUIRE(n > pMinus, "AnalyticPDFHestonEngine: the payoff grows as S^"
                                           << n << " as S falls to 0, and E[S^" << n << "] is infinite (orders down to "
                                           << pMinus << " are finite)");
                const Real hi = std::min(n, 0.98 * pPlus);
                Real best = -QL_MAX_REAL;
                for (Size i = 1; i < 400; ++i)
                {
                    const Real c = hi - 0.98 * (hi - pMinus) * i / 400.0;
                    best = std::max(best, -(logBound + X.logMoment(c)) / (n - c));
                }
                YL = std::min(best, yL);
                QL_REQUIRE(YL + std::log(F) > -700.0,
                           "AnalyticPDFHestonEngine: the payoff's growth takes the range to S = e^"
                               << YL + std::log(F) << ", beyond double precision");
            }
        }

        // The body, split at the strike. Each end carries its S, so that one at the strike is the strike itself, and
        // the payoff is read at S held inside its piece's open interval: so it takes its limit from inside at each
        // end, and F e^y rounding onto or across the strike can't change its side.
        std::vector<std::pair<Real, Real>> points = {{YL, F * std::exp(YL)}, {YU, F * std::exp(YU)}};
        if (atStrike && yK > YL && yK < YU)
            points.emplace_back(yK, striked->strike());

        // X = (rho / sigma) (v_t - v_0 - kappa theta t) + (rho kappa / sigma - 1/2) I + sqrt(1 - rho^2) int sqrt(v) dZ,
        // I = int v. So at rho = -1 X is at most y_b = -rho (v_0 + kappa theta t) / sigma, at rho = 1 where kappa >=
        // sigma / 2 it is at least y_b, and over a short expiry, where I is small, it stays near that side of y_b at
        // any kappa. Near such a rho X's density falls to 0 within a sliver past y_b, and a rule whose samples all
        // fall past the sliver integrates 0 and accepts it. So the body is also split at y_b, and each side halved
        // toward it, at most 8 times, until the piece next to y_b is no wider than 16 w on the side of X's bulk,
        // w = sqrt(1 - rho^2) sqrt(V) the scale of X's noise, and 16 l on the sliver's (above y_b where rho < 0, below
        // it where rho > 0). Past y_b by x the noise has to beat beta I, beta = |rho| kappa / sigma +- 1/2, so X's
        // mass there falls off as exp(-x / l), l = (1 - rho^2) / (2 beta), often far below w (w where beta <= 0).
        const Real rho = process->rho(), sigma = process->sigma();
        if (rho != 0.0 && sigma > 0.0)
        {
            const Real yb = -rho * (process->v0() + process->kappa() * process->theta() * t) / sigma;
            if (yb > YL && yb < YU)
            {
                const Real w = std::sqrt(std::max(0.0, 1.0 - rho * rho)) * sd;
                const Real beta = std::fabs(rho) * process->kappa() / sigma + (rho < 0.0 ? 0.5 : -0.5);
                const Real l = beta > 0.0 ? std::min(w, (1.0 - rho * rho) / (2.0 * beta)) : w;
                // at rho = -1 or 1 both scales are 0, and each side takes all 8
                const auto halvings = [](Real width, Real scale, Real c)
                {
                    return scale > 0.0 ? int(std::min(8.0, std::max(0.0, std::ceil(std::log2(width / (c * scale)))))) :
                                         8;
                };
                const int above = halvings(YU - yb, rho < 0.0 ? l : w, 16.0);
                const int below = halvings(yb - YL, rho < 0.0 ? w : l, 16.0);
                points.emplace_back(yb, F * std::exp(yb));
                for (int j = 1; j <= above; ++j)
                {
                    const Real y = yb + (YU - yb) * std::ldexp(1.0, -j);
                    points.emplace_back(y, F * std::exp(y));
                }
                for (int j = 1; j <= below; ++j)
                {
                    const Real y = yb - (yb - YL) * std::ldexp(1.0, -j);
                    points.emplace_back(y, F * std::exp(y));
                }
            }
        }
        std::sort(points.begin(), points.end());
        const Real L = YU - YL;
        Real body = 0.0;
        for (Size i = 0; i + 1 < points.size(); ++i)
        {
            const Real lo = std::nextafter(points[i].second, QL_MAX_REAL);
            const Real hi = std::nextafter(points[i + 1].second, 0.0);
            if (lo > hi)
                continue; // the piece's ends are within two ulps
            std::string densityFailed;
            const auto g = [&](Real y) -> Real
            {
                const Real fy = payoff(std::clamp(F * std::exp(y), lo, hi));
                if (fy == 0.0)
                    return 0.0;
                try
                {
                    return rD * fy * X.density(y, inner * eps / (rD * std::fabs(fy) * L), budget);
                }
                catch (std::exception& e)
                {
                    std::ostringstream where;
                    where << "the density at log(S/F) = " << y;
                    densityFailed = failed(where.str(), e);
                    throw;
                }
            };
            const GaussLobattoIntegral integral(budget, outer * eps / (points.size() - 1), Null<Real>(), false);
            try
            {
                body += integral(g, points[i].first, points[i + 1].first);
            }
            catch (std::exception& e)
            {
                if (!densityFailed.empty())
                    QL_FAIL(densityFailed);
                std::ostringstream where;
                where << "the payoff's integral over log(S/F) in [" << points[i].first << ", " << points[i + 1].first
                      << "]";
                QL_FAIL(failed(where.str(), e));
            }
        }

        results_.value = body + tails;
    }

    Real AnalyticPDFHestonEngine::Pv(Real x_t, Time t) const
    {
        return HestonRNDCalculator(model_->process(), integrationEps_, maxIntegrationIterations_).pdf(x_t, t);
    }

    Real AnalyticPDFHestonEngine::cdf(Real s, Time t) const
    {
        const Real x_t = std::log(s);
        return HestonRNDCalculator(model_->process(), integrationEps_, maxIntegrationIterations_).cdf(x_t, t);
    }
}
