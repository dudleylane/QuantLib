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
                omega_ = std::log(1.0 - theta_ * nu_ - (sigma_ * sigma_ * nu_) / 2.0) / nu_;
                // We can precompute the denominator of the gamma pdf (does not depend on x)
                // shape = t_/nu_, scale = nu_
                GammaFunction gf;
                gammaDenom_ = std::exp(gf.logValue(t_ / nu_)) * std::pow(nu_, t_ / nu_);
                logGammaDenom_ = gf.logValue(t_ / nu_) + t_ / nu_ * std::log(nu_);
                logGammaOfShapePlusOne_ = gf.logValue(t_ / nu_ + 1.0);
            }

            Real operator()(Real x) const
            {
                Real bsprice = blackScholesPrice(x);

                // Multiply by gamma distribution
                Real gamp = (std::pow(x, t_ / nu_ - 1.0) * std::exp(-x / nu_)) / gammaDenom_;
                Real result = bsprice * gamp;
                return result;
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

          private:
            Real blackScholesPrice(Real x) const
            {
                // Compute adjusted black scholes price
                Real s0_adj = s0_ * std::exp(theta_ * x + omega_ * t_ + (sigma_ * sigma_ * x) / 2.0);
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
            Real gammaDenom_;
            Real logGammaDenom_;
            Real logGammaOfShapePlusOne_;
        };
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

        DayCounter rfdc = process_->riskFreeRate()->dayCounter();
        Time t = rfdc.yearFraction(process_->riskFreeRate()->referenceDate(), arguments_.exercise->lastDate());

        Integrand f(payoff, process_->x0(), t, riskFreeDiscount, dividendDiscount, process_->sigma(), process_->nu(),
                    process_->theta());

        Real infinity = 15.0 * std::sqrt(process_->nu() * t);
        Real target = absErr_ * 1e-4;
        Real val = f(infinity);
        while (std::abs(val) > target)
        {
            infinity *= 1.5;
            val = f(infinity);
        }
        // the integration is split due to occasional singularities at 0
        Real split = 0.1;
        Real shape = t / process_->nu();
        Real pvA = 0.0;
        bool reachedOnX = false;
        if (shape >= 1.0)
        {
            // From a shape of 1 the gamma pdf is finite at 0, and a rule on x is the cheapest, but its estimate is
            // taken only where the rule reports reaching absErr.  Between shapes of 1 and 2 the pdf's derivative is
            // infinite at 0, and the rule falls short: until #581 the engine took its last estimate whatever its error,
            // 3.2e-4 off a put struck at 400 twenty days out at nu 0.05.  Where it falls short, the rule over u = ln x
            // below takes the part instead, as NumericHaganPricer falls back from the same rule.  A bound on the shape
            // wouldn't do: above 2 the rule's error doesn't shrink with absErr, and at 1e-6 it was 4.6e-6 off options
            // at a shape of 2.74.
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
            // depth of 1, options measured for #570 missed by up to 4.3e-4.
            Real top = std::log(split), bottom = top - 64.0;
            GaussKronrodAdaptive integrator1(absErr_, Null<Size>(), 3);
            pvA = integrator1([&f](Real u) { return f.overLogX(u); }, bottom, top) + f.upTo(bottom);
        }
        // Above 0.1 the integrand can lie in a small part of a long range, as a far out-of-the-money option's does,
        // and a rule whose first estimate spans the whole range can miss it: until #578 the Gauss-Lobatto rule here
        // priced a call worth 11.72 too high by 1.73e-4, and a put far out of the money 18 % too low.  A minimum depth
        // of 2 splits the range into four before any estimate is taken, and the tolerance halves with each split; at a
        // depth of 0 options measured for #578 missed by up to 9.6e-5.
        GaussKronrodAdaptive integrator2(absErr_, 2000, 2);
        Real pvB = integrator2(f, split, infinity);
        results_.value = pvA + pvB;
    }

}
