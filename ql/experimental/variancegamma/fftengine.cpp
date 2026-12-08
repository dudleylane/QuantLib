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
#include <ql/experimental/variancegamma/fftengine.hpp>
#include <ql/math/fastfouriertransform.hpp>
#include <ql/math/interpolations/linearinterpolation.hpp>
#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <utility>

namespace QuantLib
{

    namespace
    {
        // The least value of a convex function on (a, b) and where it is taken, by golden-section search; the
        // function is never evaluated at a or b.
        template <class F>
        std::pair<Real, Real> goldenSectionLeast(const F& f, Real a, Real b)
        {
            const Real g = (std::sqrt(5.0) - 1.0) / 2.0;
            Real c = b - g * (b - a), d = a + g * (b - a);
            Real fc = f(c), fd = f(d);
            for (Size i = 0; i < 60; ++i)
            {
                if (fc < fd)
                {
                    b = d;
                    d = c;
                    fd = fc;
                    c = b - g * (b - a);
                    fc = f(c);
                }
                else
                {
                    a = c;
                    c = d;
                    fc = fd;
                    d = a + g * (b - a);
                    fd = f(d);
                }
            }
            return fc < fd ? std::make_pair(c, fc) : std::make_pair(d, fd);
        }
    }

    FFTEngine::FFTEngine(ext::shared_ptr<StochasticProcess1D> process, Real logStrikeSpacing)
    : process_(std::move(process)), lambda_(logStrikeSpacing)
    {
        QL_REQUIRE(lambda_ > 0.0, "log-strike spacing (" << lambda_ << ") must be positive");
        registerWith(process_);
    }

    void FFTEngine::calculate() const
    {
        QL_REQUIRE(arguments_.exercise->type() == Exercise::European, "not an European Option");

        ext::shared_ptr<StrikedTypePayoff> payoff = ext::dynamic_pointer_cast<StrikedTypePayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-striked payoff given");

        auto r1 = resultMap_.find(arguments_.exercise->lastDate());
        if (r1 != resultMap_.end())
        {
            auto r2 = r1->second.find(payoff);
            if (r2 != r1->second.end())
            {
                results_.value = r2->second;
                return;
            }
        }

        // Option not precalculated - do entire FFT for one option.  Not very efficient - call precalculate!
        calculateUncached(payoff, arguments_.exercise);
    }

    void FFTEngine::update()
    {
        // Process has changed so cached values may no longer be correct
        resultMap_.clear();

        // Call base class implementation
        VanillaOption::engine::update();
    }

    Real FFTEngine::criticalMoment() const
    {
        return QL_MAX_REAL;
    }

    std::pair<Real, Size> FFTEngine::dampingAndGridSize(Real minLogStrike, Size log2_n) const
    {
        // With w the grid's width and alpha the damping, the trapezoid rule's error at a strike K is the sum over
        // m != 0 of e^(alpha m w) C(K e^(m w)), C the call. The calls below, m < 0, are each worth at most the
        // discounted forward D F, so they add at most e^(-alpha w) / (1 - e^(-alpha w)) times it. The calls above
        // are bounded through the moments: (s - X)^+ <= c_p s^p X^(1 - p) with c_p = (p - 1)^(p - 1) / p^p, for any
        // p > 1, so C(X) <= c_p D E[S^p] X^(1 - p), and over all m > 0 they add at most D F B e^(alpha w) / (1 -
        // e^(-(p - alpha - 1) w)), B = c_p E[(S/F)^p] (K e^w / F)^(1 - p) at the lowest strike K, where alpha < p - 1.
        // The engine takes the p in (1, critical moment) that makes B least: the logarithm of B is convex in p.
        const Real limit = criticalMoment();
        QL_REQUIRE(limit > 1.0,
                   "the underlying's forward is infinite: its moments are finite only below order " << limit);

        // ln E[S^p] from the transform at u = -ip, infinite where that isn't real, positive and finite: past the
        // critical moment a power of a negative number is complex, and its real part may be positive.
        const Real infinity = std::numeric_limits<Real>::infinity();
        const auto logMoment = [this, infinity](Real p)
        {
            const std::complex<Real> m = complexFourierTransform(std::complex<Real>(0.0, -p));
            return m.imag() == 0.0 && m.real() > 0.0 && m.real() <= QL_MAX_REAL ? std::log(m.real()) : infinity;
        };
        const Real logForward = logMoment(1.0);
        QL_REQUIRE(logForward < infinity, "the underlying's forward ("
                                              << complexFourierTransform(std::complex<Real>(0.0, -1.0))
                                              << ") must be positive and finite");
        const auto logBoundAtTheForward = [&](Real p)
        { return (p - 1.0) * std::log(p - 1.0) - p * std::log(p) + logMoment(p) - p * logForward; };

        // the orders searched: above 1 and below the critical moment, at most 64, and only as far as the moments
        // stay within a double's range
        Real top = std::min(limit, 64.0);
        if (!(top < limit && logMoment(top) < infinity))
        {
            Real low = 1.0, high = top;
            for (Size i = 0; i < 100; ++i)
            {
                const Real middle = (low + high) / 2.0;
                if (middle <= low || middle >= high)
                    break;
                (logMoment(middle) < infinity ? low : high) = middle;
            }
            top = low;
        }

        // Each sum is limited to 2e-9 of the discounted forward. At the strikes' own grid, at least 16 wide, the
        // engines' damping before #601, 1.25, limits the calls below to 2.06e-9 (#577); elsewhere ln(1 + 1 / 2e-9) / w
        // limits them to 2e-9, the least damping that does, since the rule's rounding grows with E[S^(alpha + 1)].
        const Real tolerance = 2e-9;
        const Real logForwardOverStrike = logForward - minLogStrike;
        const Size first = log2_n, last = std::max<Size>(20, log2_n);
        for (; log2_n <= last; ++log2_n)
        {
            const Real w = std::ldexp(lambda_, static_cast<int>(log2_n));
            const auto [p, logB] = goldenSectionLeast(
                [&](Real q) { return logBoundAtTheForward(q) + (1.0 - q) * (w - logForwardOverStrike); }, 1.0, top);
            const auto above = [&, p = p, logB = logB](Real alpha)
            { return alpha < p - 1.0 ? std::exp(logB + alpha * w) / -std::expm1(-(p - alpha - 1.0) * w) : infinity; };
            if (log2_n == first && above(1.25) <= tolerance)
                return {1.25, log2_n};
            // above 1.25 at the strikes' grid alone, where it can't limit the calls above if 1.25 didn't
            const Real alpha = std::log1p(1.0 / tolerance) / w;
            if (above(alpha) <= tolerance)
                return {alpha, log2_n};
        }
        QL_FAIL("the underlying's right tail is too heavy for a grid of 2^"
                << last << " points at a log-strike spacing of " << lambda_ << "; a wider spacing reaches further");
    }

    void FFTEngine::calculateUncached(const ext::shared_ptr<StrikedTypePayoff>& payoff,
                                      const ext::shared_ptr<Exercise>& exercise) const
    {
        ext::shared_ptr<VanillaOption> option(new VanillaOption(payoff, exercise));
        std::vector<ext::shared_ptr<Instrument>> optionList;
        optionList.push_back(option);

        ext::shared_ptr<FFTEngine> tempEngine(clone().release());
        tempEngine->precalculate(optionList);
        option->setPricingEngine(tempEngine);
        results_.value = option->NPV();
    }

    void FFTEngine::precalculate(const std::vector<ext::shared_ptr<Instrument>>& optionList)
    {
        // Group payoffs by expiry date
        // as with FFT we can compute a bunch of these at once
        resultMap_.clear();

        typedef std::vector<ext::shared_ptr<StrikedTypePayoff>> PayoffList;
        typedef std::map<Date, PayoffList> PayoffMap;
        PayoffMap payoffMap;

        for (const auto& optIt : optionList)
        {
            ext::shared_ptr<VanillaOption> option = ext::dynamic_pointer_cast<VanillaOption>(optIt);
            QL_REQUIRE(option, "instrument must be option");
            QL_REQUIRE(option->exercise()->type() == Exercise::European, "not an European Option");

            ext::shared_ptr<StrikedTypePayoff> payoff = ext::dynamic_pointer_cast<StrikedTypePayoff>(option->payoff());
            QL_REQUIRE(payoff, "non-striked payoff given");
            QL_REQUIRE(payoff->strike() > 0.0 && std::isfinite(payoff->strike()),
                       "strike (" << payoff->strike() << ") must be positive and finite");

            payoffMap[option->exercise()->lastDate()].push_back(payoff);
        }

        std::complex<Real> i1(0, 1);

        for (auto& payIt : payoffMap)
        {
            Date expiryDate = payIt.first;

            // The log-strike grid: n points lambda apart, centred on the multiple of lambda nearest halfway between
            // the expiry's smallest and largest log strikes, so that n doesn't grow with the strikes' level. Its
            // width, n lambda, is the trapezoid rule's period: a price takes in e^(alpha n lambda) times the call
            // struck that far above, and e^(-alpha n lambda) times the one that far below, about e^(-alpha n lambda)
            // times the spot, which leads where the distribution isn't wide. So the grid is at least 16 wide, where
            // that is 2e-9 at a damping of 1.25, and reaches a point past each strike; where the distribution is
            // wide it widens further (#601, below). Until #577 n came from the largest strike K alone
            // and the grid was centred on 0: the transform's spacing grew as K fell, 12.3 at a K of 1.2; below 1
            // the grid had 2 points or a size that wasn't defined; and it covered strikes only from about 1/K to K.
            Real minLogStrike = QL_MAX_REAL, maxLogStrike = -QL_MAX_REAL;
            for (const auto& payoff : payIt.second)
            {
                Real logStrike = std::log(payoff->strike());
                minLogStrike = std::min(minLogStrike, logStrike);
                maxLogStrike = std::max(maxLogStrike, logStrike);
            }
            Real centre = lambda_ * std::round((minLogStrike + maxLogStrike) / (2.0 * lambda_));
            Real halfWidth = std::max({8.0, centre - minLogStrike + lambda_, maxLogStrike - centre + 2.0 * lambda_});
            Size log2_n = 1;
            while (std::ldexp(lambda_, static_cast<int>(log2_n)) < 2.0 * halfWidth)
            {
                ++log2_n;
                QL_REQUIRE(log2_n < 8 * sizeof(Size), "log-strike spacing (" << lambda_ << ") too small for a grid "
                                                                             << 2.0 * halfWidth << " wide");
            }

            // The damping and the grid's width follow the underlying's distribution (#601; dampingAndGridSize()).
            // Until #601 the damping was 1.25 and the grid only as wide as the strikes needed, at every expiry:
            // prices drifted off where the log-price's standard deviation passed about 2, 2.2e4 times the spot at a
            // volatility of 1 nine years out, and were wrong where the moment of order 2.25 was infinite.
            precalculateExpiry(expiryDate);
            const auto [alpha, log2_m] = dampingAndGridSize(minLogStrike, log2_n);
            log2_n = log2_m;
            Size n = static_cast<std::size_t>(1) << log2_n;

            // Strike range (equation 19,20), from centre - b to centre + b - lambda
            Real b = n * lambda_ / 2.0;

            // Grid spacing (equation 23)
            Real eta = 2.0 * M_PI / (lambda_ * n);

            // Discount factor
            Real df = discountFactor(expiryDate);
            Real div = dividendYield(expiryDate);

            // Input to fourier transform
            std::vector<std::complex<Real>> fti;
            fti.resize(n);

            for (Size i = 0; i < n; i++)
            {
                Real v_j = eta * i;
                // The trapezoid rule. Carr and Madan's Simpson weights are 4/3 T(eta) - 1/3 T(2 eta), and T(2 eta)'s
                // period is n lambda / 2, half the trapezoid's: at the default spacing they were off by about 1.2e-5
                // times the spot, and by 6 % of it ten years out at a volatility of 0.5 (#577).
                Real sw = (i == 0) ? eta / 2.0 : eta;

                std::complex<Real> psi = df * complexFourierTransform(v_j - (alpha + 1) * i1);
                psi = psi / (alpha * alpha + alpha - v_j * v_j + i1 * (2 * alpha + 1.0) * v_j);

                fti[i] = std::exp(i1 * (b - centre) * v_j) * sw * psi;
            }

            // Perform fft
            std::vector<std::complex<Real>> results(n);
            FastFourierTransform fft(log2_n);
            fft.transform(fti.begin(), fti.end(), results.begin());

            // Call prices only at the points from the one below the lowest strike to the one above the highest, and one
            // more on each side: linear interpolation reads no others. At a wide grid's ends exp(k) leaves a double's
            // range, and the strikes there aren't increasing, which QL_EXTRA_SAFETY_CHECKS refuses.
            const auto position = [&](Real logStrike) { return (logStrike - (centre - b)) / lambda_; };
            const Size first = static_cast<Size>(std::max(0.0, std::floor(position(minLogStrike)) - 1.0));
            const Size last = static_cast<Size>(std::min(n - 1.0, std::ceil(position(maxLogStrike)) + 1.0));
            std::vector<Real> prices(last - first + 1), strikes(last - first + 1);
            for (Size i = first; i <= last; i++)
            {
                Real k_u = centre - b + lambda_ * i;
                prices[i - first] = (std::exp(-alpha * k_u) / M_PI) * results[i].real();
                strikes[i - first] = std::exp(k_u);
            }
            LinearInterpolation calls(strikes.begin(), strikes.end(), prices.begin());

            for (const auto& payoff : payIt.second)
            {
                Real callPrice = calls(payoff->strike());
                switch (payoff->optionType())
                {
                    case Option::Call:
                        resultMap_[expiryDate][payoff] = callPrice;
                        break;
                    case Option::Put:
                        resultMap_[expiryDate][payoff] = callPrice - process_->x0() * div + payoff->strike() * df;
                        break;
                    default:
                        QL_FAIL("Invalid option type");
                }
            }
        }
    }

}
