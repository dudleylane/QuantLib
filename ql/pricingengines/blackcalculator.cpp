/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2003, 2004, 2005, 2006 Ferdinando Ametrano
 Copyright (C) 2006 StatPro Italia srl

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

#include <ql/math/comparison.hpp>
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/pricingengines/blackcalculator.hpp>
#include <ql/pricingengines/blackformula.hpp>
#include <ql/utilities/null.hpp>

namespace QuantLib
{

    namespace
    {
        // initialize() takes d1 and d2 as infinite at a strike this close to zero, where the option can't end out of
        // the money. The densities vanish there, and the Greeks leave their terms out, as at zero volatility.
        bool zeroStrike(Real strike)
        {
            return close(strike, 0.0);
        }
    }

    class BlackCalculator::Calculator : public AcyclicVisitor,
                                        public Visitor<Payoff>,
                                        public Visitor<PlainVanillaPayoff>,
                                        public Visitor<CashOrNothingPayoff>,
                                        public Visitor<AssetOrNothingPayoff>,
                                        public Visitor<GapPayoff>
    {
      private:
        BlackCalculator& black_;

      public:
        explicit Calculator(BlackCalculator& black) : black_(black) {}
        void visit(Payoff&) override;
        void visit(PlainVanillaPayoff&) override;
        void visit(CashOrNothingPayoff&) override;
        void visit(AssetOrNothingPayoff&) override;
        void visit(GapPayoff&) override;
    };


    BlackCalculator::BlackCalculator(const ext::shared_ptr<StrikedTypePayoff>& p,
                                     Real forward,
                                     Real stdDev,
                                     Real discount)
    : strike_(p->strike()), forward_(forward), stdDev_(stdDev), discount_(discount), variance_(stdDev * stdDev)
    {
        initialize(p);
    }

    BlackCalculator::BlackCalculator(Option::Type optionType, Real strike, Real forward, Real stdDev, Real discount)
    : strike_(strike), forward_(forward), stdDev_(stdDev), discount_(discount), variance_(stdDev * stdDev)
    {
        // initialize() reads the payoff and keeps nothing, so the payoff can live on the stack, behind a pointer
        // that owns nothing; allocating it cost two allocations a construction (#91).
        PlainVanillaPayoff payoff(optionType, strike);
        initialize(ext::shared_ptr<StrikedTypePayoff>(ext::shared_ptr<StrikedTypePayoff>(), &payoff));
    }

    void BlackCalculator::initialize(const ext::shared_ptr<StrikedTypePayoff>& p)
    {
        QL_REQUIRE(strike_ >= 0.0, "strike (" << strike_ << ") must be non-negative");
        QL_REQUIRE(forward_ > 0.0, "forward (" << forward_ << ") must be positive");
        // QL_REQUIRE(displacement_>=0.0,
        //            "displacement (" << displacement_ << ") must be non-negative");
        QL_REQUIRE(stdDev_ >= 0.0, "stdDev (" << stdDev_ << ") must be non-negative");
        QL_REQUIRE(discount_ > 0.0, "discount (" << discount_ << ") must be positive");

        // cum_d1_ and cum_d2_ are the probabilities on the option's own side of the strike: N(d1) and N(d2) for a
        // call, N(-d1) and N(-d2) for a put, each taken from its own argument.  As 1 - N(d1) and 1 - N(d2) a put's
        // kept only the rounding of N(d1) and N(d2) near 1, and far out of the money it priced below zero (#561).
        const bool put = p->optionType() == Option::Put;
        cumBetween_ = Null<Real>();
        if (stdDev_ >= QL_EPSILON)
        {
            if (zeroStrike(strike_))
            {
                d1_ = QL_MAX_REAL;
                d2_ = QL_MAX_REAL;
                cum_d1_ = put ? 0.0 : 1.0;
                cum_d2_ = put ? 0.0 : 1.0;
                n_d1_ = 0.0;
                n_d2_ = 0.0;
            }
            else
            {
                // Near the forward F / K rounds to a double near 1, so its logarithm can be off by QL_EPSILON / 2 and
                // d1 by QL_EPSILON / (2 s); log1p of (F - K) / K keeps the log-moneyness x to its last digits (#633).
                const bool nearForward = stdDev_ < detail::blackNearForwardStdDev;
                const Real x = nearForward ? std::log1p((forward_ - strike_) / strike_) : std::log(forward_ / strike_);
                d1_ = x / stdDev_ + 0.5 * stdDev_;
                d2_ = d1_ - stdDev_;
                CumulativeNormalDistribution f;
                cum_d1_ = f(put ? -d1_ : d1_);
                cum_d2_ = f(put ? -d2_ : d2_);
                n_d1_ = f.derivative(d1_);
                n_d2_ = f.derivative(d2_);
                // N(d1) - N(d2) is n(x / s) times the integral of exp(-x t / s - t^2 / 2) over [-s / 2, s / 2].  Below
                // detail::blackNearForwardStdDev exp(-t^2 / 2) is 1 to within s^2 / 8 <= QL_EPSILON / 8, which leaves
                // s n(x / s) sinh(x / 2) / (x / 2), and n(x / s) is n(d2) sqrt(K / F) to the same order.  Where n(d2)
                // isn't 0, |x| < 37.2 s, so sinh(x / 2) / (x / 2) is 1 + x^2 / 24 to the last digit.
                if (nearForward)
                    cumBetween_ =
                        n_d2_ == 0.0 ? 0.0 : stdDev_ * std::sqrt(strike_ / forward_) * (1.0 + x * x / 24.0) * n_d2_;
            }
        }
        else
        {
            // Without volatility an option is in or out of the money unless the forward is the strike.  Within close()
            // of it, one a rounding away took the limits at the money and priced at half its intrinsic value, or
            // below zero (#633).
            if (forward_ == strike_)
            {
                d1_ = 0;
                d2_ = 0;
                cum_d1_ = 0.5;
                cum_d2_ = 0.5;
                n_d1_ = M_SQRT_2 * M_1_SQRTPI;
                n_d2_ = M_SQRT_2 * M_1_SQRTPI;
            }
            else if (forward_ > strike_)
            {
                d1_ = QL_MAX_REAL;
                d2_ = QL_MAX_REAL;
                cum_d1_ = put ? 0.0 : 1.0;
                cum_d2_ = put ? 0.0 : 1.0;
                n_d1_ = 0.0;
                n_d2_ = 0.0;
            }
            else
            {
                d1_ = QL_MIN_REAL;
                d2_ = QL_MIN_REAL;
                cum_d1_ = put ? 1.0 : 0.0;
                cum_d2_ = put ? 1.0 : 0.0;
                n_d1_ = 0.0;
                n_d2_ = 0.0;
            }
        }

        x_ = strike_;
        DxDstrike_ = 1.0;

        // the following one will probably disappear as soon as
        // super-share will be properly handled
        DxDs_ = 0.0;

        // A vanilla option pays nothing at the strike.
        jump_ = 0.0;

        // this part is always executed.
        // in case of plain-vanilla payoffs, it is also the only part
        // which is executed.
        switch (p->optionType())
        {
            case Option::Call:
                alpha_ = cum_d1_;   //  N(d1)
                DalphaDd1_ = n_d1_; //  n(d1)
                beta_ = -cum_d2_;   // -N(d2)
                DbetaDd2_ = -n_d2_; // -n(d2)
                break;
            case Option::Put:
                alpha_ = 0.0 - cum_d1_; // -N(-d1), and +0 where that vanishes
                DalphaDd1_ = n_d1_;     //  n( d1)
                beta_ = cum_d2_;        //  N(-d2)
                DbetaDd2_ = -n_d2_;     // -n( d2)
                break;
            default:
                QL_FAIL("invalid option type");
        }

        // now dispatch on type.

        Calculator calc(*this);
        p->accept(calc);
    }

    void BlackCalculator::Calculator::visit(Payoff& p)
    {
        QL_FAIL("unsupported payoff type: " << p.name());
    }

    void BlackCalculator::Calculator::visit(PlainVanillaPayoff&) {}

    void BlackCalculator::Calculator::visit(CashOrNothingPayoff& payoff)
    {
        black_.cumBetween_ = Null<Real>();
        black_.alpha_ = black_.DalphaDd1_ = 0.0;
        black_.x_ = payoff.cashPayoff();
        black_.DxDstrike_ = 0.0;
        switch (payoff.optionType())
        {
            case Option::Call:
                black_.beta_ = black_.cum_d2_;
                black_.DbetaDd2_ = black_.n_d2_;
                black_.jump_ = payoff.cashPayoff();
                break;
            case Option::Put:
                black_.beta_ = black_.cum_d2_; // N(-d2)
                black_.DbetaDd2_ = -black_.n_d2_;
                black_.jump_ = -payoff.cashPayoff();
                break;
            default:
                QL_FAIL("invalid option type");
        }
    }

    void BlackCalculator::Calculator::visit(AssetOrNothingPayoff& payoff)
    {
        black_.cumBetween_ = Null<Real>();
        black_.beta_ = black_.DbetaDd2_ = 0.0;
        switch (payoff.optionType())
        {
            case Option::Call:
                black_.alpha_ = black_.cum_d1_;
                black_.DalphaDd1_ = black_.n_d1_;
                black_.jump_ = black_.strike_;
                break;
            case Option::Put:
                black_.alpha_ = black_.cum_d1_; // N(-d1)
                black_.DalphaDd1_ = -black_.n_d1_;
                black_.jump_ = -black_.strike_;
                break;
            default:
                QL_FAIL("invalid option type");
        }
    }

    void BlackCalculator::Calculator::visit(GapPayoff& payoff)
    {
        black_.x_ = payoff.secondStrike();
        black_.DxDstrike_ = 0.0;
        black_.jump_ = black_.strike_ - payoff.secondStrike();
    }

    Real BlackCalculator::value() const
    {
        // alpha is N(d1) - N(d2) - beta for a call and a put alike, so F alpha + x beta is F (N(d1) - N(d2)) +
        // (x - F) beta.  Near the forward at a small standard deviation the first is the difference of two numbers near
        // F / 2 where the option is worth about 0.4 F s; the second's terms cancel by a factor of about 1 + d2^2 at
        // most (#633).
        if (cumBetween_ != Null<Real>())
            return discount_ * (forward_ * cumBetween_ + (x_ - forward_) * beta_);
        Real result = discount_ * (forward_ * alpha_ + x_ * beta_);
        return result;
    }

    Real BlackCalculator::delta(Real spot) const
    {

        QL_REQUIRE(spot > 0.0, "positive spot value required: " << spot << " not allowed");

        // Handle zero volatility case
        if (stdDev_ <= QL_EPSILON)
        {
            // Away from the strike alpha and beta don't move with the forward.
            return discount_ * alpha_ * forward_ / spot;
        }

        Real DforwardDs = forward_ / spot;

        Real temp = stdDev_ * spot;
        Real DalphaDs = DalphaDd1_ / temp;
        Real DbetaDs = DbetaDd2_ / temp;
        Real temp2 = DalphaDs * forward_ + alpha_ * DforwardDs + DbetaDs * x_ + beta_ * DxDs_;

        return discount_ * temp2;
    }

    Real BlackCalculator::deltaForward() const
    {

        // Handle zero volatility case
        if (stdDev_ <= QL_EPSILON)
        {
            // Away from the strike alpha and beta don't move with the forward.
            return discount_ * alpha_;
        }

        Real temp = stdDev_ * forward_;
        Real DalphaDforward = DalphaDd1_ / temp;
        Real DbetaDforward = DbetaDd2_ / temp;
        Real temp2 = DalphaDforward * forward_ + alpha_ + DbetaDforward * x_; // DXDforward = 0.0

        return discount_ * temp2;
    }

    Real BlackCalculator::elasticity(Real spot) const
    {
        Real val = value();
        Real del = delta(spot);
        if (val > QL_EPSILON)
            return del / val * spot;
        else if (std::fabs(del) < QL_EPSILON)
            return 0.0;
        else if (del > 0.0)
            return QL_MAX_REAL;
        else
            return QL_MIN_REAL;
    }

    Real BlackCalculator::elasticityForward() const
    {
        Real val = value();
        Real del = deltaForward();
        if (val > QL_EPSILON)
            return del / val * forward_;
        else if (std::fabs(del) < QL_EPSILON)
            return 0.0;
        else if (del > 0.0)
            return QL_MAX_REAL;
        else
            return QL_MIN_REAL;
    }

    Real BlackCalculator::gamma(Real spot) const
    {

        QL_REQUIRE(spot > 0.0, "positive spot value required: " << spot << " not allowed");

        // Handle zero volatility case, and a zero strike, where the densities vanish too
        if (stdDev_ <= QL_EPSILON || zeroStrike(strike_))
        {
            // With no volatility, or no strike, gamma is 0 (no convexity)
            return 0.0;
        }

        Real DforwardDs = forward_ / spot;

        Real temp = stdDev_ * spot;
        Real DalphaDs = DalphaDd1_ / temp;
        Real DbetaDs = DbetaDd2_ / temp;

        Real D2alphaDs2 = -DalphaDs / spot * (1 + d1_ / stdDev_);
        Real D2betaDs2 = -DbetaDs / spot * (1 + d2_ / stdDev_);

        Real temp2 = D2alphaDs2 * forward_ + 2.0 * DalphaDs * DforwardDs + D2betaDs2 * x_ + 2.0 * DbetaDs * DxDs_;

        return discount_ * temp2;
    }

    Real BlackCalculator::gammaForward() const
    {

        // Handle zero volatility case, and a zero strike, where the densities vanish too
        if (stdDev_ <= QL_EPSILON || zeroStrike(strike_))
        {
            // With no volatility, or no strike, gamma is 0 (no convexity)
            return 0.0;
        }

        Real temp = stdDev_ * forward_;
        Real DalphaDforward = DalphaDd1_ / temp;
        Real DbetaDforward = DbetaDd2_ / temp;

        Real D2alphaDforward2 = -DalphaDforward / forward_ * (1 + d1_ / stdDev_);
        Real D2betaDforward2 = -DbetaDforward / forward_ * (1 + d2_ / stdDev_);

        Real temp2 = D2alphaDforward2 * forward_ + 2.0 * DalphaDforward + D2betaDforward2 * x_; // DXDforward = 0.0

        return discount_ * temp2;
    }

    Real BlackCalculator::theta(Real spot, Time maturity) const
    {

        QL_REQUIRE(maturity >= 0.0, "maturity (" << maturity << ") must be non-negative");
        if (close(maturity, 0.0))
            return 0.0;
        return -(std::log(discount_) * value() + std::log(forward_ / spot) * spot * delta(spot) +
                 0.5 * variance_ * spot * spot * gamma(spot)) /
               maturity;
    }

    Real BlackCalculator::vega(Time maturity) const
    {
        QL_REQUIRE(maturity >= 0.0, "negative maturity not allowed");

        // Handle zero volatility case, and a zero strike, where the densities vanish too
        if (stdDev_ <= QL_EPSILON || zeroStrike(strike_))
        {
            return 0.0;
        }

        Real temp = std::log(strike_ / forward_) / variance_;
        // actually DalphaDsigma / SQRT(T)
        Real DalphaDsigma = DalphaDd1_ * (temp + 0.5);
        Real DbetaDsigma = DbetaDd2_ * (temp - 0.5);

        Real temp2 = DalphaDsigma * forward_ + DbetaDsigma * x_;

        return discount_ * std::sqrt(maturity) * temp2;
    }

    Real BlackCalculator::rho(Time maturity) const
    {
        QL_REQUIRE(maturity >= 0.0, "negative maturity not allowed");

        // Handle zero volatility case
        if (stdDev_ <= QL_EPSILON)
        {
            // For zero volatility, rho = T * (delta_forward * forward - value/discount)
            Real deltaFwd = deltaForward();
            return maturity * (deltaFwd * forward_ - value());
        }

        // actually DalphaDr / T
        Real DalphaDr = DalphaDd1_ / stdDev_;
        Real DbetaDr = DbetaDd2_ / stdDev_;
        Real temp = DalphaDr * forward_ + alpha_ * forward_ + DbetaDr * x_;

        return maturity * (discount_ * temp - value());
    }

    Real BlackCalculator::dividendRho(Time maturity) const
    {
        QL_REQUIRE(maturity >= 0.0, "negative maturity not allowed");

        // Handle zero volatility case
        if (stdDev_ <= QL_EPSILON)
        {
            // For zero volatility, dividend rho = -T * discount * delta_forward * forward
            Real deltaFwd = deltaForward() / discount_; // Remove discount to get pure delta
            return -maturity * discount_ * deltaFwd * forward_;
        }

        // actually DalphaDq / T
        Real DalphaDq = -DalphaDd1_ / stdDev_;
        Real DbetaDq = -DbetaDd2_ / stdDev_;

        Real temp = DalphaDq * forward_ - alpha_ * forward_ + DbetaDq * x_;

        return maturity * discount_ * temp;
    }

    // initialize() takes a put's probabilities from -d2 and -d1 themselves, so these are the option's own.
    Real BlackCalculator::itmCashProbability() const
    {
        return cum_d2_;
    }

    Real BlackCalculator::itmAssetProbability() const
    {
        return cum_d1_;
    }

    Real BlackCalculator::strikeSensitivity() const
    {

        // Handle zero volatility case, and a zero strike, where the densities vanish too
        if (stdDev_ <= QL_EPSILON || zeroStrike(strike_))
        {
            // Away from the strike alpha and beta don't move with it.
            return discount_ * beta_ * DxDstrike_;
        }

        Real temp = stdDev_ * strike_;
        Real DalphaDstrike = -DalphaDd1_ / temp;
        Real DbetaDstrike = -DbetaDd2_ / temp;

        Real temp2 = DalphaDstrike * forward_ + DbetaDstrike * x_ + beta_ * DxDstrike_;

        return discount_ * temp2;
    }


    Real BlackCalculator::strikeGamma() const
    {

        // Handle zero volatility case, and a zero strike, where the densities vanish too
        if (stdDev_ <= QL_EPSILON || zeroStrike(strike_))
        {
            // With no volatility, or no strike, strike gamma is 0 (no convexity)
            return 0.0;
        }

        Real temp = stdDev_ * strike_;
        Real DalphaDstrike = -DalphaDd1_ / temp;
        Real DbetaDstrike = -DbetaDd2_ / temp;

        Real D2alphaD2strike = -DalphaDstrike / strike_ * (1 - d1_ / stdDev_);
        Real D2betaD2strike = -DbetaDstrike / strike_ * (1 - d2_ / stdDev_);

        Real temp2 = D2alphaD2strike * forward_ + D2betaD2strike * x_ + 2.0 * DbetaDstrike * DxDstrike_;

        return discount_ * temp2;
    }

    //! Sensitivity of vega to spot (Vanna)
    Real BlackCalculator::vanna(Real spot, Time maturity) const
    {
        QL_REQUIRE(spot > 0.0, "positive spot value required: " << spot << " not allowed");
        QL_REQUIRE(maturity >= 0.0, "negative maturity not allowed");

        // Handle zero volatility case, and a zero strike, where the densities vanish too
        if (stdDev_ <= QL_EPSILON || zeroStrike(strike_))
        {
            return 0.0;
        }

        // Vega is -D sqrt(T) / s (F alpha' d2 + x beta' d1), and d1 and d2 move with the spot by 1 / (S s). Writing
        // F alpha' + x beta' as jump_ n(d2) leaves a vanilla option's -d2 / (S s) vega exact.
        const Real a = forward_ * DalphaDd1_, j = jump_ * n_d2_;
        return -discount_ * std::sqrt(maturity) / (spot * stdDev_) * (a * d2_ + j * (1.0 - d1_ * d2_) / stdDev_);
    }

    //! Sensitivity of vega to volatility (Volga/Vomma)
    Real BlackCalculator::volga(Time maturity) const
    {
        QL_REQUIRE(maturity >= 0.0, "negative maturity not allowed");

        // Handle zero volatility case, and a zero strike, where the densities vanish too
        if (stdDev_ <= QL_EPSILON || zeroStrike(strike_))
        {
            return 0.0;
        }

        // The derivative of vega in the volatility, so sqrt(T) times its derivative in s, in which d1 and d2 move by
        // -d2 / s and -d1 / s. For a vanilla option it is vega d1 d2 / sigma.
        const Real a = forward_ * DalphaDd1_, j = jump_ * n_d2_;
        return discount_ * maturity / stdDev_ * (a * d1_ * d2_ - j * (d1_ * d1_ * d2_ - d1_ - d2_) / stdDev_);
    }
}
