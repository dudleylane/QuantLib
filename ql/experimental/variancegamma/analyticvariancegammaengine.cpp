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
#include <ql/experimental/variancegamma/analyticvariancegammaengine.hpp>
#include <ql/math/distributions/gammadistribution.hpp>
#include <ql/math/integrals/kronrodintegral.hpp>
#include <ql/math/integrals/segmentintegral.hpp>
#include <ql/pricingengines/blackscholescalculator.hpp>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <utility>

namespace QuantLib
{

    namespace
    {

        class Integrand
        {
          public:
            Integrand(ext::shared_ptr<StrikedTypePayoff> payoff,
                      Real s0,
                      Real t,
                      Real riskFreeDiscount,
                      Real dividendDiscount,
                      Real sigma,
                      Real nu,
                      Real theta)
            : payoff_(std::move(payoff)), s0_(s0), t_(t), riskFreeDiscount_(riskFreeDiscount),
              dividendDiscount_(dividendDiscount), sigma_(sigma), nu_(nu), theta_(theta)
            {
                // omega makes the asset's mean over the gamma time its forward: the mean of exp((theta + sigma^2/2) x)
                // is (1 - nu (theta + sigma^2/2))^(-t/nu), which needs nu (theta + sigma^2/2) below 1.  At 1 omega is
                // -infinity and the forward 0 wherever it is defined, which the Black-Scholes price's limit there would
                // price (#586); above 1 omega isn't a number.
                Real base = 1.0 - theta_ * nu_ - (sigma_ * sigma_ * nu_) / 2.0;
                QL_REQUIRE(base > 0.0, "nu (theta + sigma^2/2) (" << 1.0 - base << ") must be below 1");
                omega_ = std::log(base) / nu_;
                // We can precompute the denominator of the gamma pdf (does not depend on x)
                // shape = t_/nu_, scale = nu_
                GammaFunction gf;
                logGammaDenom_ = gf.logValue(t_ / nu_) + t_ / nu_ * std::log(nu_);
                logGammaOfShapePlusOne_ = gf.logValue(t_ / nu_ + 1.0);
                // For the pdf taken from its mean t, with k = t/nu: ln(Gamma(k) nu^k) - (k - 1) ln t + k, which is
                // c(k) + ln(sqrt(2 pi k) nu), c(k) the remainder of Stirling's series for ln Gamma(k), here to its
                // fifth term: within 1.9e-14 from k = 10, where the engine takes it.
                Real k = t_ / nu_, k2 = k * k;
                Real c = 1.0 / 1680.0 - 1.0 / (1188.0 * k2);
                c = (1.0 / 12.0 - (1.0 / 360.0 - (1.0 / 1260.0 - c / k2) / k2) / k2) / k;
                logNormFromTheMean_ = c + std::log(std::sqrt(2.0 * M_PI * k) * nu_);
            }

            Real operator()(Real x) const
            {
                Real bsprice = blackScholesPrice(x);

                // Multiply by gamma distribution
                Real gamp = gammaPdf(x);
                Real result = bsprice * gamp;
                return result;
            }

            // The integrand with the gamma pdf taken from its mean t: with k = t/nu and e = x/t - 1 the pdf is
            // exp(k (ln(1 + e) - e) - ln(1 + e) - c(k)) / (sqrt(2 pi k) nu).  Near t, where a narrow pdf's mass is, no
            // term is much larger than the result, where in logarithms terms of order k ln k cancel: at t/nu = 1e7 that
            // cost 2.6e-8 of the price, 9.7e-5 on a call worth 3,778 at a spot of 10,000 (#580).
            Real fromTheMean(Real x) const
            {
                Real e = x / t_ - 1.0;
                Real logOnePlusE = std::log1p(e);
                Real logPdf = t_ / nu_ * (logOnePlusE - e) - logOnePlusE - logNormFromTheMean_;
                return blackScholesPrice(x) * std::exp(logPdf);
            }

            // The integrand over u = ln x, on which the gamma pdf times dx is x^(t/nu) exp(-x/nu) / (Gamma(t/nu)
            // nu^(t/nu)) du: bounded, where below a shape of 1 the pdf is not (#570).
            Real overLogX(Real u) const
            {
                Real x = std::exp(u);
                return blackScholesPrice(x) * std::exp(t_ / nu_ * u - x / nu_ - logGammaDenom_);
            }

            // The integral up to x = e^u with the Black-Scholes price taken at x throughout: that price times the
            // gamma distribution's mass below x, (x/nu)^(t/nu) e^(-x/nu) / Gamma(t/nu + 1) to within x/nu of itself.
            Real upTo(Real u) const
            {
                Real x = std::exp(u);
                Real logMass = t_ / nu_ * (u - std::log(nu_)) - x / nu_ - logGammaOfShapePlusOne_;
                return blackScholesPrice(x) * std::exp(logMass);
            }

            // The forward the Black-Scholes price at x is taken on, as BlackScholesCalculator forms it: infinite where
            // it overflows.
            Real forward(Real x) const
            {
                return s0_ * std::exp(theta_ * x + omega_ * t_ + (sigma_ * sigma_ * x) / 2.0) * dividendDiscount_ /
                       riskFreeDiscount_;
            }

            // Where that forward crosses the payoff's strike, and the Black-Scholes price's N(d1) and N(d2) step over
            // about sigma sqrt(x) / |theta + sigma^2/2|.  Not a number where the forward doesn't depend on x.
            Real strikeCrossing() const
            {
                Real slope = theta_ + sigma_ * sigma_ / 2.0;
                if (slope == 0.0)
                    return std::numeric_limits<Real>::quiet_NaN();
                return (std::log(payoff_->strike() * riskFreeDiscount_ / (s0_ * dividendDiscount_)) - omega_ * t_) /
                       slope;
            }

            // Out of the money at x = 0, an option gains value with x: as the forward moves to its strike, up to x*
            // where it crosses into the money, and through the variance alone where it never crosses.  This is x*
            // where it lies above 0, the largest Real where the forward never crosses the strike, and 0 for an option
            // in or at the money at 0.
            Real outOfTheMoneyUntil() const
            {
                Real logForwardOverStrike =
                    std::log(s0_ * dividendDiscount_ / (payoff_->strike() * riskFreeDiscount_)) + omega_ * t_;
                bool call = payoff_->optionType() == Option::Call;
                if (call ? logForwardOverStrike >= 0.0 : logForwardOverStrike <= 0.0)
                    return 0.0;
                Real xStar = strikeCrossing();
                return xStar > 0.0 ? xStar : QL_MAX_REAL;
            }

            // A bound on the integrand at x: the gamma pdf times the risk-free discount times a bound on the payoff's
            // mean size on the forward F at x: a cash-or-nothing payoff's cash; F for a call, plus max(0, K2 - K1,
            // -K2) for a gap call on strikes K1 and K2; K for a put struck at K, or max(K2, K1 - K2) for a gap put.
            Real bound(Real x) const
            {
                Real size;
                auto gap = ext::dynamic_pointer_cast<GapPayoff>(payoff_);
                if (auto cash = ext::dynamic_pointer_cast<CashOrNothingPayoff>(payoff_))
                    size = std::abs(cash->cashPayoff());
                else if (payoff_->optionType() == Option::Call)
                    size = forward(x) +
                           (gap ? std::max({0.0, gap->secondStrike() - gap->strike(), -gap->secondStrike()}) : 0.0);
                else
                    size = gap ? std::max(gap->secondStrike(), gap->strike() - gap->secondStrike()) : payoff_->strike();
                Real gamp = gammaPdf(x);
                return riskFreeDiscount_ * size * gamp;
            }

          private:
            // The gamma pdf at x, of shape t/nu and scale nu, its terms in one exponential: its factor exp(-x/nu) alone
            // underflows from x/nu of about 745, where a call's forward, and so the integrand, can still be far from 0.
            Real gammaPdf(Real x) const { return std::exp((t_ / nu_ - 1.0) * std::log(x) - x / nu_ - logGammaDenom_); }

            Real blackScholesPrice(Real x) const
            {
                // Compute adjusted black scholes price
                Real s0_adj = s0_ * std::exp(theta_ * x + omega_ * t_ + (sigma_ * sigma_ * x) / 2.0);
                // Where the forward underflows to 0 the asset is worth nothing at expiry, and the price is the payoff
                // there, discounted: a put pays its strike, a call nothing.  Where it overflows, as at the bottom of
                // the window around t near t/nu = 256 where nu (theta + sigma^2/2) is far below 0, a put's or a
                // cash-or-nothing call's price is its limit there, the payoff at the largest price, discounted: a put
                // pays nothing.  A call with an asset part, whose limit is infinite, is taken from its put wherever its
                // forward overflows in its range (calculate()).  Until #586 BlackCalculator refused a forward of 0, and
                // priced these at NaN on an infinite one; a forward that isn't a number is still left to it, which
                // refuses it.
                Real fwd = s0_adj * dividendDiscount_ / riskFreeDiscount_;
                if (fwd == 0.0)
                    return riskFreeDiscount_ * (*payoff_)(QL_MIN_POSITIVE_REAL);
                if (std::isinf(fwd))
                    return riskFreeDiscount_ * (*payoff_)(QL_MAX_REAL);
                Real vol_adj = sigma_ * std::sqrt(x / t_);
                vol_adj *= std::sqrt(t_);

                BlackScholesCalculator bs(payoff_, s0_adj, dividendDiscount_, vol_adj, riskFreeDiscount_);
                return bs.value();
            }

            ext::shared_ptr<StrikedTypePayoff> payoff_;
            Real s0_;
            Real t_;
            Real riskFreeDiscount_;
            Real dividendDiscount_;
            Rate sigma_;
            Real nu_;
            Real theta_;
            Real omega_;
            Real logGammaDenom_;
            Real logGammaOfShapePlusOne_;
            Real logNormFromTheMean_;
        };

        // A vanilla, asset-or-nothing or gap call is terms + sign times the put on its strikes, by parity: with no
        // put for any other payoff.
        struct PutParity
        {
            ext::shared_ptr<StrikedTypePayoff> put;
            Real sign = 1.0, terms = 0.0;
        };

        PutParity putParity(const ext::shared_ptr<StrikedTypePayoff>& payoff,
                            Real discountedSpot,
                            DiscountFactor riskFreeDiscount)
        {
            PutParity parity;
            if (payoff->optionType() != Option::Call)
                return parity;
            if (auto vanilla = ext::dynamic_pointer_cast<PlainVanillaPayoff>(payoff))
            {
                parity.put = ext::make_shared<PlainVanillaPayoff>(Option::Put, vanilla->strike());
                parity.terms = discountedSpot - vanilla->strike() * riskFreeDiscount;
            }
            else if (auto asset = ext::dynamic_pointer_cast<AssetOrNothingPayoff>(payoff))
            {
                parity.put = ext::make_shared<AssetOrNothingPayoff>(Option::Put, asset->strike());
                parity.sign = -1.0;
                parity.terms = discountedSpot;
            }
            else if (auto gap = ext::dynamic_pointer_cast<GapPayoff>(payoff))
            {
                parity.put = ext::make_shared<GapPayoff>(Option::Put, gap->strike(), gap->secondStrike());
                parity.terms = discountedSpot - gap->secondStrike() * riskFreeDiscount;
            }
            return parity;
        }

        // An adaptive Gauss-Kronrod rule can accept a panel that holds a narrow part of its integrand with the panel's
        // value several times its tolerance off: its 7-point and 15-point values miss that part alike, and their
        // difference, the rule's estimate of its error, stays below the tolerance.  The engine's integrands have up to
        // three such parts: the gamma pdf around its mean t; a call's asset part, the discounted spot times the pdf at
        // a scale of nu / (1 - nu (theta + sigma^2/2)), around its mean t / (1 - nu (theta + sigma^2/2)); and the step
        // where the forward crosses the strike (strikeCrossing()).  Until #591 and #593 the rules above x = 0.1 and
        // over the window from t/nu = 10 priced options up to 5.24 times the engine's accuracy off where a panel held
        // one or two of them.  This integrates f over [a, b] cut at those of the points given that lie inside it, each
        // piece by the rule at its share of absErr, with up to maxEvaluations evaluations, and at a minimum depth of 2,
        // or, with maxPanel given, the least depth from 2 that leaves no panel longer than maxPanel before any
        // estimate; with no point inside, it is the rule over [a, b].
        Real integrateInPieces(const std::function<Real(Real)>& f,
                               Real a,
                               Real b,
                               std::array<Real, 4> at,
                               Real absErr,
                               Size maxEvaluations = 2000,
                               Real maxPanel = Null<Real>())
        {
            // a point outside (a, b), or one that isn't a number, goes to b, where it cuts nothing
            for (Real& c : at)
                if (!(c > a && c < b))
                    c = b;
            // an insertion sort puts the points in order: a point left after a larger one would cut nothing
            for (Size i = 1; i < at.size(); ++i)
                for (Size j = i; j > 0 && at[j] < at[j - 1]; --j)
                    std::swap(at[j], at[j - 1]);
            Size pieces = 1;
            Real last = a;
            for (Real c : at)
                if (c > last && c < b)
                {
                    ++pieces;
                    last = c;
                }
            auto depth = [maxPanel](Real length)
            {
                Size d = 2;
                if (maxPanel != Null<Real>())
                    while (length > std::ldexp(maxPanel, int(d)))
                        ++d;
                return d;
            };
            Real sum = 0.0, from = a;
            for (Real c : at)
                if (c > from && c < b)
                {
                    sum += GaussKronrodAdaptive(absErr / pieces, maxEvaluations, depth(c - from))(f, from, c);
                    from = c;
                }
            return sum + GaussKronrodAdaptive(absErr / pieces, maxEvaluations, depth(b - from))(f, from, b);
        }
    }


    VarianceGammaEngine::VarianceGammaEngine(ext::shared_ptr<VarianceGammaProcess> process, Real absoluteError)
    : process_(std::move(process)), absErr_(absoluteError)
    {
        QL_REQUIRE(absErr_ > 0, "absolute error must be positive");
        registerWith(process_);
    }

    void VarianceGammaEngine::calculate() const
    {

        QL_REQUIRE(arguments_.exercise->type() == Exercise::European, "not an European Option");

        ext::shared_ptr<StrikedTypePayoff> payoff = ext::dynamic_pointer_cast<StrikedTypePayoff>(arguments_.payoff);
        QL_REQUIRE(payoff, "non-striked payoff given");

        DiscountFactor dividendDiscount = process_->dividendYield()->discount(arguments_.exercise->lastDate());
        DiscountFactor riskFreeDiscount = process_->riskFreeRate()->discount(arguments_.exercise->lastDate());

        // Where the forward leaves a double's range the engine takes the Black-Scholes price's limits, and with a spot
        // or a discount of 0, or infinite, the forward is 0 or infinite at every x, so the limits would price it:
        // until #586 BlackCalculator refused such inputs, or the rule failed.  A spot or a discount that isn't
        // positive and finite is refused here.
        Real s0 = process_->x0();
        QL_REQUIRE(s0 > 0.0 && std::isfinite(s0), "spot (" << s0 << ") must be positive and finite");
        QL_REQUIRE(dividendDiscount > 0.0 && std::isfinite(dividendDiscount),
                   "dividend discount (" << dividendDiscount << ") must be positive and finite");
        QL_REQUIRE(riskFreeDiscount > 0.0 && std::isfinite(riskFreeDiscount),
                   "risk-free discount (" << riskFreeDiscount << ") must be positive and finite");

        DayCounter rfdc = process_->riskFreeRate()->dayCounter();
        Time t = rfdc.yearFraction(process_->riskFreeRate()->referenceDate(), arguments_.exercise->lastDate());

        // without time to the exercise the gamma time is 0, and the underlying ends at its forward (#571)
        if (t == 0.0)
        {
            results_.value = riskFreeDiscount * (*payoff)(s0 * dividendDiscount / riskFreeDiscount);
            return;
        }

        Integrand f(payoff, process_->x0(), t, riskFreeDiscount, dividendDiscount, process_->sigma(), process_->nu(),
                    process_->theta());

        Real shape = t / process_->nu();
        if (shape >= 10.0)
        {
            // From t/nu = 10 the engine integrates over a window around the gamma pdf's mean t.  The rules below and
            // above 0.1 and the search for the upper limit suit a pdf spread from 0: the rules stop where their first
            // estimates agree, as two that both miss a pdf narrow beside their nodes can, and from t/nu of about 500
            // the search stops below the pdf.  Until #580 a put worth 0.117 three days out at t/nu = 16 priced 1.8e-3
            // low, and on the pdf in logarithms options a year out at t/nu = 1e4 priced 0.  Beyond 16 standard
            // deviations, sqrt(nu t), of t the pdf has at most 1.7e-16 of its mass from t/nu = 10, and less as t/nu
            // grows.  A put pays only below a strike and a cash-or-nothing call at most its cash, so their integrands
            // are at most a constant times the pdf, and that window holds them.  Any other call's integrand also grows
            // like exp((theta + sigma^2/2) x), as the discounted spot times the pdf at a scale of nu / (1 - nu (theta +
            // sigma^2/2)), and its window takes in that pdf's as well.  Only such a call takes the wider window: on it
            // the rule can miss the pdf around t.  Where nu (theta + sigma^2/2) nears 1 its top reaches where the
            // forward overflows, and where it is far below 0 its bottom does, from t/nu of about 1,900 at -1: the
            // forward is monotone in x, so it is finite over the window wherever it is at both ends.  Until #586 the
            // engine threw there.  There a vanilla, asset-or-nothing or gap call is taken from the put on its strikes,
            // by parity, on the window around t: the call is worth about the discounted spot, so the put's error is
            // small beside it.  Elsewhere parity would carry the put's absolute error into calls far out of the money,
            // and price some below 0.  An adaptive rule takes the integral, its first estimates on the quarters of each
            // piece of the window cut at the integrand's narrow parts that lie inside it (integrateInPieces()).
            Real nu = process_->nu(), stdDev = std::sqrt(nu * t);
            Real lower = t - 16.0 * stdDev, upper = t + 16.0 * stdDev;
            // the mean of a call's asset part, where the call is integrated directly; t otherwise
            Real assetMean = t;
            PutParity parity;
            if (payoff->optionType() == Option::Call && !ext::dynamic_pointer_cast<CashOrNothingPayoff>(payoff))
            {
                Real sigma = process_->sigma();
                Real tilt = 1.0 / (1.0 - nu * (process_->theta() + sigma * sigma / 2.0));
                Real bottom = lower * std::min(1.0, tilt), top = upper * std::max(1.0, tilt);
                if (!std::isfinite(f.forward(std::max(0.0, bottom))) || !std::isfinite(f.forward(top)))
                    parity = putParity(payoff, process_->x0() * dividendDiscount, riskFreeDiscount);
                if (parity.put)
                {
                    f = Integrand(parity.put, process_->x0(), t, riskFreeDiscount, dividendDiscount, sigma, nu,
                                  process_->theta());
                }
                else
                {
                    lower = bottom;
                    upper = top;
                    assetMean = t / (1.0 - nu * (process_->theta() + sigma * sigma / 2.0));
                }
            }
            results_.value = integrateInPieces([&f](Real x) { return f.fromTheMean(x); }, std::max(0.0, lower), upper,
                                               {t, assetMean, f.strikeCrossing(), Null<Real>()}, absErr_);
            if (parity.put)
                results_.value = parity.terms + parity.sign * results_.value;
            return;
        }

        // The search for the upper limit steps from 15 sqrt(nu t), at least 4.7 times the pdf's mean t below t/nu =
        // 10, until the integrand is below the target.  A vanilla, asset-or-nothing or gap call's integrand also grows
        // like exp((theta + sigma^2/2) x), as the discounted spot times the pdf at a scale of nu / (1 - nu (theta +
        // sigma^2/2)), whose mean t / (1 - nu (theta + sigma^2/2)) lies far past the start where nu (theta +
        // sigma^2/2) nears 1.  There the integrand at the start can be below the target, and until #589 the search
        // stopped at its start, short of the call's value, and priced the call at about 0.  Such a call's search
        // steps past that mean before it stops.  What lies past the stop is then about the integrand there times the
        // pdf's decay length: nu for a payoff bounded by a constant, and nu / (1 - nu (theta + sigma^2/2)) for such a
        // call.  Until #590 the stop compared the integrand alone with the target, which left more than the accuracy
        // past it where that length was about 1e4 or more; the search stops where the integrand times the length, or
        // times 1 where the length is shorter, is below the target.  Out of the money at x = 0, an option's integrand
        // at the start can be below the target while its value lies past it (Integrand::outOfTheMoneyUntil()), and
        // until #598 the search stopped there: a day out at nu 6, it priced an asset-or-nothing call struck at 400,
        // whose forward crosses the strike at x = 13.2 against a start of 1.92, at about 0 for 0.0153, and at nu 27 a
        // call struck at 330, whose forward moves away from its strike, 4.04 times the accuracy low.  From where it
        // would stop, such an option's search goes on while the integrand's bound (Integrand::bound()) times the
        // length is above the target, up to x* where the forward crosses the strike, and without end where it never
        // does.  Until #600 the range above 0.1 was taken on x and also cut where the search would have stopped:
        // without that cut, an asset-or-nothing put at nu 1e5 and nu (theta + sigma^2/2) = 0.999 ten years out, whose
        // search went on from 15,000 to about 2e6, was 443 times its accuracy off.  Taken over u = ln x, the range
        // needs no such cut.  The integrand and its bound read the gamma pdf in one exponential
        // (Integrand::gammaPdf()).  Until #605 they took its factor exp(-x/nu) apart, which underflows from x/nu of
        // about 745, where a call's forward can still be finite as nu (theta + sigma^2/2) nears 1, and read 0 there: 47
        // days out at nu 0.0147 and nu (theta + sigma^2/2) = 0.967, the search stopped at x = 11.2, where the forward
        // was still finite, short of 4.3e-3 of an asset-or-nothing call struck at 704 and worth 99.74, and the rule
        // above 0.1 threw; an asset-or-nothing call struck at 1.64e307, whose forward crosses the strike at x = 7.49,
        // between 745 nu = 7.45 and where it overflows, 7.52, was priced at 0 for 44.69.
        auto upperLimit = [start = 15.0 * std::sqrt(process_->nu() * t), target = absErr_ * 1e-4](const Integrand& g,
                                                                                                  Real past, Real scale)
        {
            Real until = g.outOfTheMoneyUntil();
            Real infinity = start;
            Real val = g(infinity);
            for (;;)
            {
                if (!(std::abs(val) * scale > target || infinity < past) &&
                    !(infinity < until && g.bound(infinity) * scale > target))
                    break;
                infinity *= 1.5;
                val = g(infinity);
            }
            return infinity;
        };
        const Real boundedScale = std::max(1.0, process_->nu());
        Real tiltedMean = 0.0, scale = boundedScale;
        if (payoff->optionType() == Option::Call && !ext::dynamic_pointer_cast<CashOrNothingPayoff>(payoff))
        {
            Real sigma = process_->sigma();
            Real a = process_->nu() * (process_->theta() + sigma * sigma / 2.0);
            tiltedMean = t / (1.0 - a);
            scale = std::max(1.0, process_->nu() / (1.0 - a));
        }
        Real infinity = upperLimit(f, tiltedMean, scale);
        // Where nu (theta + sigma^2/2) nears 1 the search can step past where the forward overflows, and until #586 the
        // rule above 0.1 then threw.  There a vanilla, asset-or-nothing or gap call is taken as from t/nu = 10: the put
        // on its strikes, over the put's own range, and parity's terms.  Where theta + sigma^2/2 < 0 the forward is
        // largest at 0, s0 D_q / D_r (1 - nu (theta + sigma^2/2))^(t/nu), which below t/nu = 10 overflows only where
        // nu (theta + sigma^2/2) is of the order of -1e30 or below.
        PutParity parity;
        if (!std::isfinite(f.forward(infinity)))
            parity = putParity(payoff, process_->x0() * dividendDiscount, riskFreeDiscount);
        if (parity.put)
        {
            f = Integrand(parity.put, process_->x0(), t, riskFreeDiscount, dividendDiscount, process_->sigma(),
                          process_->nu(), process_->theta());
            infinity = upperLimit(f, 0.0, boundedScale);
        }
        // the integration is split due to occasional singularities at 0
        Real split = 0.1;
        // Where the forward crosses the strike, at x* (strikeCrossing()), the Black-Scholes price steps between its
        // values on either side of the strike: over u = ln x, d1 and d2 are about (u - ln x*) / w near x*, w = sigma /
        // (|theta + sigma^2/2| sqrt(x*)), and 8 widths either side, at x* e^(-8 w) and x* e^(8 w), N(d1) and N(d2) are
        // within about 1e-15 of 0 or 1.  Where w is below 1 those are the ends of a narrow step; a wider one is wider
        // than the pdf over u, whose standard deviation is at least 0.32 below t/nu = 10, and needs no cut of its own.
        // With no x* above 0, or a wider step, none.
        Real stepFrom = Null<Real>(), stepTo = Null<Real>();
        if (Real xStar = f.strikeCrossing(); xStar > 0.0)
        {
            Real sigma = process_->sigma();
            Real w = sigma / (std::abs(process_->theta() + sigma * sigma / 2.0) * std::sqrt(xStar));
            if (w < 1.0)
            {
                stepFrom = xStar * std::exp(-8.0 * w);
                stepTo = xStar * std::exp(8.0 * w);
            }
        }
        Real pvA = 0.0;
        bool reachedOnX = false;
        if (shape >= 1.0 && stepFrom >= split && t >= 0.01)
        {
            // From a shape of 1 the gamma pdf is finite at 0, and a rule on x is the cheapest, but its estimate is
            // taken only where the rule reports reaching absErr.  Between shapes of 1 and 2 the pdf's derivative is
            // infinite at 0, and the rule falls short: until #581 the engine took its last estimate whatever its error,
            // 3.2e-4 off a put struck at 400 twenty days out at nu 0.05.  Where it falls short, the rule over u = ln x
            // below takes the part instead, as NumericHaganPricer falls back from the same rule.  A bound on the shape
            // wouldn't do: above 2 the rule's error doesn't shrink with absErr, and at 1e-6 it was 4.6e-6 off options
            // at a shape of 2.74.  Nor is the rule on x taken where a narrow step reaches below 0.1, or where t is
            // below 0.01: its nodes on [0, 0.1], 21 at first, can lie either side of a narrow step, or too few of them
            // on the pdf's mass, and its estimates then agree on a value that misses it.  Until #594 the call struck at
            // 70 fourteen days out at nu 0.035 and theta 22.84 priced 4.16e-3 high at the default accuracy, where the
            // rule reported reaching it, and until #584 options expiring within minutes priced at about 0, or at a part
            // of their value.
            GaussKronrodNonAdaptive integrator1(absErr_, 1000, 0);
            pvA = integrator1(f, 0, split);
            reachedOnX = integrator1.integrationSuccess();
        }
        if (!reachedOnX)
        {
            // Below a shape of 1 the gamma pdf is infinite at 0, and much of its mass lies closer to 0 than any node
            // of a rule on x: until #570 an in-the-money call a day out priced at a quarter of its value.  Over
            // u = ln x the integrand is bounded.  Below x = 0.1 e^-64, about 1.6e-29, the Black-Scholes price is
            // its value at 0 to within 2e-15 sigma times the forward, so that part is the price there times the pdf's
            // mass below it, which a day out at nu 1 is 84 % of the pdf's mass.  A minimum depth of 3 splits the
            // range into eight before any estimate is taken, so no two nodes are more than 0.83 apart in u; with a
            // depth of 1, options measured for #570 missed by up to 4.3e-4.  Where a narrow step reaches below 0.1 the
            // range is cut at its ends, so that one short piece holds the step whole: cut at x* alone, a long piece
            // holding half the step at its end can have no node close enough to x* to see it.  From a shape of 1 the
            // range is also cut at t, where the pdf over u peaks, unless t lies inside the step's piece, whose nodes
            // are at most 0.42 apart.  The pdf's standard deviation over u is 1.28 at a shape of 1 and 0.32 at 10,
            // against up to 0.83 between nodes on the range uncut, where a cash-or-nothing call at t = 0.006 and t/nu
            // 9.9 is 1.94 times an accuracy of 0.1 off.  Each piece is taken at the least depth that leaves it no panel
            // longer than 8 (integrateInPieces()), as the range uncut has.
            Real top = std::log(split), bottom = top - 64.0;
            Real atT = shape >= 1.0 && !(t > stepFrom && t < stepTo) ? std::log(t) : Null<Real>();
            pvA = integrateInPieces([&f](Real u) { return f.overLogX(u); }, bottom, top,
                                    {std::log(stepFrom), std::log(stepTo), atT, Null<Real>()}, absErr_, Null<Size>(),
                                    8.0) +
                  f.upTo(bottom);
        }
        // Above 0.1 the integrand can lie in a small part of a long range, as a far out-of-the-money option's does,
        // and a rule whose first estimate spans the whole range can miss it: until #578 the Gauss-Lobatto rule here
        // priced a call worth 11.72 too high by 1.73e-4, and a put far out of the money 18 % too low.  The part is
        // taken over u = ln x, as below 0.1, on pieces cut at t, a call's mean and, where a narrow step lies there, the
        // step's ends (integrateInPieces()), each at the least depth from 2 that leaves it no panel longer than 8.  A
        // rule on x spreads its nodes evenly over a piece, while the integrand's parts lie at distances in proportion
        // to x: until #600 the part was taken on x, a piece could run thousands of times as far as its start, and its
        // first nodes lay past the value there: ten years out at nu 1e6, an asset-or-nothing call struck at 100 and
        // worth 81.87 was 5.19 times its accuracy low, its value from 10 to 61 left out of a piece from 10 to 47,434
        // whose first node lay at 60.7.  On x the range was also cut at x*, and a minimum depth of 2 was needed: at a
        // depth of 0 options measured for #578 missed by up to 9.6e-5.  Over u a cut at x* moves no price measured by
        // more than 2.3e-6 of the accuracy, and a depth of 0 none by more than 0.09 of it.  Until #597 and #604 a
        // step's part above 0.1 could lie at the start of a long piece whose first nodes lay past it, and an
        // asset-or-nothing call struck at 3.86697e12, worth 41.1, was priced 6.72 times its accuracy too high, a
        // cash-or-nothing call struck at 135.463 155 times; a narrow step now lies whole in a short piece of its own.
        Real assetMean = tiltedMean > 0.0 && !parity.put ? tiltedMean : t;
        auto logOf = [](Real x) { return x == Null<Real>() ? Null<Real>() : std::log(x); };
        Real pvB =
            integrateInPieces([&f](Real u) { return f.overLogX(u); }, std::log(split), std::log(infinity),
                              {std::log(t), std::log(assetMean), logOf(stepFrom), logOf(stepTo)}, absErr_, 2000, 8.0);
        results_.value = pvA + pvB;
        if (parity.put)
            results_.value = parity.terms + parity.sign * results_.value;
    }

}
