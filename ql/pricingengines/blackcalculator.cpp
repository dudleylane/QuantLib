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
        outOfTheMoney_ = Null<Real>();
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
                // d1 and d2 by QL_EPSILON / (2 s).  Where F and K are within a factor 2 of each other F - K is exact,
                // and log1p of (F - K) / K keeps the log-moneyness x to its last digits (#633 below
                // detail::blackNearForwardStdDev, #639 at every standard deviation).  Further out the logarithm's
                // rounding is a small part of x, and log1p would carry that of (F - K) / K into it below K / 2, where
                // (F - K) / K nears -1; below detail::blackNearForwardStdDev, where #633 took log1p at any strike, d1
                // and d2 are beyond the densities' range there either way.
                const bool nearForward = stdDev_ < detail::blackNearForwardStdDev;
                const bool withinTwo = 0.5 * strike_ <= forward_ && forward_ <= 2.0 * strike_;
                const Real x = withinTwo ? std::log1p((forward_ - strike_) / strike_) : std::log(forward_ / strike_);
                d1_ = x / stdDev_ + 0.5 * stdDev_;
                d2_ = d1_ - stdDev_;
                CumulativeNormalDistribution f;
                cum_d1_ = f(put ? -d1_ : d1_);
                cum_d2_ = f(put ? -d2_ : d2_);
                n_d1_ = f.derivative(d1_);
                n_d2_ = f.derivative(d2_);
                // Out of the money, from 2 standard deviations to the strike, F N(d1) - K N(d2) is the difference of
                // two terms about z / s times the value, and where only one of them lies past the cut, the other was
                // the value (#660, #669). Below a standard deviation of 64 both of the function's forms need
                // |x| >= 2 s: with a margin for the roundings, the test leaves the call out nearer the forward, and
                // changes no value.
                if ((put ? forward_ > strike_ : forward_ < strike_) &&
                    (std::fabs(x) >= 1.75 * stdDev_ || stdDev_ >= 64.0))
                    outOfTheMoney_ = detail::blackValueOutOfTheMoney(std::min(forward_, strike_), x, stdDev_);
                // N(d1) - N(d2) is n(x / s) times the integral of exp(-x t / s - t^2 / 2) over [-s / 2, s / 2].  Below
                // detail::blackNearForwardStdDev exp(-t^2 / 2) is 1 to within s^2 / 8 <= QL_EPSILON / 8, which leaves
                // s n(x / s) sinh(x / 2) / (x / 2), and n(x / s) is n(d2) sqrt(K / F) to the same order.  Where n(d2)
                // isn't 0, |x| < 37.2 s, so sinh(x / 2) / (x / 2) is 1 + x^2 / 24 to the last digit.  Further up, to
                // detail::blackSeriesStdDev, the value's two terms, about F / 2 each near the forward, kept their
                // rounding (#645), and within a factor 2 the integral is the series around the midpoint c = x / s,
                // but where n(c) is 0: there N(d2) of a put needn't be, as d2 lies s / 2 nearer the mean, and the value
                // would fall below zero, so it keeps the two terms, which more than 37 standard deviations out are the
                // value without volatility or below 1e-300 of the forward.
                if (nearForward)
                    cumBetween_ =
                        n_d2_ == 0.0 ? 0.0 : stdDev_ * std::sqrt(strike_ / forward_) * (1.0 + x * x / 24.0) * n_d2_;
                else if (withinTwo && stdDev_ < detail::blackSeriesStdDev)
                {
                    const Real c = x / stdDev_;
                    const Real density = f.derivative(c);
                    if (density > 0.0)
                        cumBetween_ = stdDev_ * density * detail::normalDifferenceSeries(c * c, variance_);
                }
                // Where the far argument lies past the cut and the near one doesn't, which happens only out of the
                // money, the cut took the far probability and density as 0, and the outputs that read them were off;
                // a put's rho was right only as its value was off by the same term (#669). F n(d1) = K n(d2) gives
                // the far density, and the far probability is that times the Mills ratio at the far argument, from
                // Laplace's continued fraction, as detail::blackValueOutOfTheMoney() takes it.
                if (put ? (cum_d1_ == 0.0 && n_d2_ > 0.0) : (cum_d2_ == 0.0 && n_d1_ > 0.0))
                {
                    const Real far = put ? d1_ : -d2_;
                    Real ratio = 0.0;
                    for (int m = 24; m >= 1; --m)
                        ratio = Real(m) / (far + ratio);
                    if (put)
                    {
                        n_d1_ = n_d2_ * (strike_ / forward_);
                        cum_d1_ = n_d2_ / (far + ratio) * (strike_ / forward_);
                    }
                    else
                    {
                        n_d2_ = n_d1_ * (forward_ / strike_);
                        cum_d2_ = n_d1_ / (far + ratio) * (forward_ / strike_);
                    }
                }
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
        black_.cumBetween_ = black_.outOfTheMoney_ = Null<Real>();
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
        black_.cumBetween_ = black_.outOfTheMoney_ = Null<Real>();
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
        // most (#633).  A plain or gap payoff takes the second from QL_EPSILON to detail::blackNearForwardStdDev, and
        // on to detail::blackSeriesStdDev where the forward and the strike are within a factor 2 of each other (#645).
        // Out of the money F alpha + x beta is the plain option's value struck at strike_, plus (x - strike_) beta
        // (#660).
        if (outOfTheMoney_ != Null<Real>())
            return discount_ * (outOfTheMoney_ + (x_ - strike_) * beta_);
        if (cumBetween_ != Null<Real>())
            return discount_ * (forward_ * cumBetween_ + (x_ - forward_) * beta_);
        Real result = discount_ * (forward_ * alpha_ + x_ * beta_);
        return result;
    }

    Real BlackCalculator::delta(Real spot) const
    {

        QL_REQUIRE(spot > 0.0, "positive spot value required: " << spot << " not allowed");

        // Without volatility, below QL_EPSILON as in initialize() (#639)
        if (stdDev_ < QL_EPSILON)
        {
            // Away from the strike alpha and beta don't move with the forward.
            return discount_ * alpha_ * forward_ / spot;
        }

        // d1 and d2 move with the spot by 1 / (S s), so the delta is D [(F alpha' + x beta') / (S s) + alpha F / S +
        // beta x'], and F alpha' + x beta' is jump_ n(d2).  Taken as the sum, a vanilla option's two terms cancel to
        // their rounding, about QL_EPSILON F n(d1), which divided by s outweighed the delta near the forward at small
        // standard deviations (#639).
        return discount_ * (jump_ * n_d2_ / (stdDev_ * spot) + alpha_ * forward_ / spot + beta_ * DxDs_);
    }

    Real BlackCalculator::deltaForward() const
    {

        // Without volatility, below QL_EPSILON as in initialize() (#639)
        if (stdDev_ < QL_EPSILON)
        {
            // Away from the strike alpha and beta don't move with the forward.
            return discount_ * alpha_;
        }

        // D [alpha + (F alpha' + x beta') / (F s)], with F alpha' + x beta' as jump_ n(d2), as in delta() (#639).
        return discount_ * (alpha_ + jump_ * n_d2_ / (stdDev_ * forward_));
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

        // Without volatility, below QL_EPSILON as in initialize() (#639), or without a strike, where the densities
        // vanish too
        if (stdDev_ < QL_EPSILON || zeroStrike(strike_))
        {
            // With no volatility, or no strike, gamma is 0 (no convexity)
            return 0.0;
        }

        // The derivative of delta(): D [(F alpha' (1 - d1 / s) - x beta' (1 + d2 / s)) / (s S^2) + 2 beta' x' / (s S)],
        // whose first two terms are each about F n(d1) d1 / s and cancel near the forward.  Since F alpha' is jump_
        // n(d2) less x beta', and d1 = d2 + s, they come to -x beta' - jump_ n(d2) d2 / s (#639).
        const Real j = jump_ * n_d2_;
        return discount_ * ((-x_ * DbetaDd2_ - j * d2_ / stdDev_) / (stdDev_ * spot * spot) +
                            2.0 * DbetaDd2_ * DxDs_ / (stdDev_ * spot));
    }

    Real BlackCalculator::gammaForward() const
    {

        // Without volatility, below QL_EPSILON as in initialize() (#639), or without a strike, where the densities
        // vanish too
        if (stdDev_ < QL_EPSILON || zeroStrike(strike_))
        {
            // With no volatility, or no strike, gamma is 0 (no convexity)
            return 0.0;
        }

        // As gamma(), with the forward for the spot (#639).
        return discount_ * (-x_ * DbetaDd2_ - jump_ * n_d2_ * d2_ / stdDev_) / (stdDev_ * forward_ * forward_);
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

        // Without volatility, below QL_EPSILON as in initialize() (#639), or without a strike, where the densities
        // vanish too
        if (stdDev_ < QL_EPSILON || zeroStrike(strike_))
        {
            return 0.0;
        }

        // d1 and d2 move with s by -d2 / s and -d1 / s, so vega is -D sqrt(T) (F alpha' d2 + x beta' d1) / s, whose
        // terms cancel near the forward as gamma()'s do.  Since F alpha' is jump_ n(d2) less x beta', vega is D sqrt(T)
        // (-x beta' - jump_ n(d2) d2 / s), with no logarithm of K / F: near the forward that was off by QL_EPSILON / 2
        // (#639).
        return discount_ * std::sqrt(maturity) * (-x_ * DbetaDd2_ - jump_ * n_d2_ * d2_ / stdDev_);
    }

    Real BlackCalculator::rho(Time maturity) const
    {
        QL_REQUIRE(maturity >= 0.0, "negative maturity not allowed");

        // Without volatility, below QL_EPSILON as in initialize() (#639)
        if (stdDev_ < QL_EPSILON)
        {
            // For zero volatility, rho = T * (delta_forward * forward - value/discount)
            Real deltaFwd = deltaForward();
            return maturity * (deltaFwd * forward_ - value());
        }

        // T (D [(F alpha' + x beta') / s + alpha F] - value()), with F alpha' + x beta' as jump_ n(d2) (#639).  Where
        // value() takes the plain option's value out of the money, which is D (F alpha + x beta), rho is taken as
        // T D (jump_ n(d2) / s - x beta), without the value: a put's alpha there is its far probability, which past the
        // cut comes from the near density and lies below the least normal double from about -37.5, and where a call's
        // d1 lies above the mean its alpha F and value cancel (#669).
        if (outOfTheMoney_ != Null<Real>())
            return maturity * discount_ * (jump_ * n_d2_ / stdDev_ - x_ * beta_);
        return maturity * (discount_ * (jump_ * n_d2_ / stdDev_ + alpha_ * forward_) - value());
    }

    Real BlackCalculator::dividendRho(Time maturity) const
    {
        QL_REQUIRE(maturity >= 0.0, "negative maturity not allowed");

        // Without volatility, below QL_EPSILON as in initialize() (#639)
        if (stdDev_ < QL_EPSILON)
        {
            // For zero volatility, dividend rho = -T * discount * delta_forward * forward
            Real deltaFwd = deltaForward() / discount_; // Remove discount to get pure delta
            return -maturity * discount_ * deltaFwd * forward_;
        }

        // -T D [(F alpha' + x beta') / s + alpha F], with F alpha' + x beta' as jump_ n(d2) (#639).
        return -maturity * discount_ * (jump_ * n_d2_ / stdDev_ + alpha_ * forward_);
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

        // Without volatility, below QL_EPSILON as in initialize() (#639), or without a strike, where the densities
        // vanish too
        if (stdDev_ < QL_EPSILON || zeroStrike(strike_))
        {
            // Away from the strike alpha and beta don't move with it.
            return discount_ * beta_ * DxDstrike_;
        }

        // d1 and d2 move with the strike by -1 / (K s): D [-(F alpha' + x beta') / (K s) + beta x'], with F alpha' + x
        // beta' as jump_ n(d2) (#639).
        return discount_ * (-jump_ * n_d2_ / (stdDev_ * strike_) + beta_ * DxDstrike_);
    }


    Real BlackCalculator::strikeGamma() const
    {

        // Without volatility, below QL_EPSILON as in initialize() (#639), or without a strike, where the densities
        // vanish too
        if (stdDev_ < QL_EPSILON || zeroStrike(strike_))
        {
            // With no volatility, or no strike, strike gamma is 0 (no convexity)
            return 0.0;
        }

        // The derivative of strikeSensitivity(): D [(F alpha' (1 - d1 / s) + x beta' (1 - d2 / s)) / (s K^2) - 2 beta'
        // x' / (s K)], whose first two terms cancel near the forward as gamma()'s do.  Since F alpha' is jump_ n(d2)
        // less x beta', and d1 = d2 + s, they come to x beta' - jump_ n(d2) d2 / s (#639).
        return discount_ * ((x_ * DbetaDd2_ - jump_ * n_d2_ * d2_ / stdDev_) / (stdDev_ * strike_ * strike_) -
                            2.0 * DbetaDd2_ * DxDstrike_ / (stdDev_ * strike_));
    }

    //! Sensitivity of vega to spot (Vanna)
    Real BlackCalculator::vanna(Real spot, Time maturity) const
    {
        QL_REQUIRE(spot > 0.0, "positive spot value required: " << spot << " not allowed");
        QL_REQUIRE(maturity >= 0.0, "negative maturity not allowed");

        // Without volatility, below QL_EPSILON as in initialize() (#639), or without a strike, where the densities
        // vanish too
        if (stdDev_ < QL_EPSILON || zeroStrike(strike_))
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

        // Without volatility, below QL_EPSILON as in initialize() (#639), or without a strike, where the densities
        // vanish too
        if (stdDev_ < QL_EPSILON || zeroStrike(strike_))
        {
            return 0.0;
        }

        // The derivative of vega in the volatility, so sqrt(T) times its derivative in s, in which d1 and d2 move by
        // -d2 / s and -d1 / s. For a vanilla option it is vega d1 d2 / sigma.
        const Real a = forward_ * DalphaDd1_, j = jump_ * n_d2_;
        return discount_ * maturity / stdDev_ * (a * d1_ * d2_ - j * (d1_ * d1_ * d2_ - d1_ - d2_) / stdDev_);
    }
}
