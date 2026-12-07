
# QuantLib — dudleylane fork

[![Licensed under AGPL-3.0](https://img.shields.io/badge/License-AGPL--3.0--or--later-red.svg)](https://github.com/dudleylane/QuantLib/blob/master/LICENSE)
[![Upstream BSD-3-Clause](https://img.shields.io/badge/Upstream-BSD--3--Clause-blue.svg)](https://github.com/dudleylane/QuantLib/blob/master/LICENSE.TXT)

> **This is a personal fork of [lballabio/QuantLib](https://github.com/lballabio/QuantLib).**
> It was taken from upstream's master on 2026-04-19 and does not track
> upstream: nothing upstream has merged since, including its 1.43 and 1.44
> releases, has come across. Several correctness fixes have been applied
> that are **not** in upstream. Master history has been rewritten to remove a
> 79 MB legacy binary blob (2014), so every commit from upstream's
> `51d4bb377` on has a different SHA here.
>
> **License note:** this fork's *combined work* and all *new* files introduced in
> the fork (e.g. `ql/indexes/fallbackiborindex.{hpp,cpp}`) are distributed under
> the **GNU Affero General Public License v3.0 or later (AGPL-3.0+)**. Upstream
> QuantLib files retain their original **BSD-3-Clause** license — see the
> [License](#license) section for the full picture.

---

## About upstream QuantLib

The QuantLib project (<https://www.quantlib.org>) is aimed at providing a
comprehensive software framework for quantitative finance. QuantLib is
a free/open-source library for modeling, trading, and risk management
in real-life.

QuantLib is Non-Copylefted Free Software and OSI Certified Open Source
Software. License is BSD-3-Clause (unchanged in this fork).

Upstream documentation: <https://www.quantlib.org/docs.shtml>.
Upstream release history: <https://www.quantlib.org/reference/history.html>.

## Is this fork right for you?

See **[USE_CASES.md](./USE_CASES.md)** for honest per-use-case verdicts
and effort-to-production estimates: quant-model prototyping, vanilla
/ common-exotic pricing, desk-level risk + XVA, bank-wide regulatory
capital, and HFT / low-latency. The summary one-liner:
production-ready for model prototyping and vanilla pricing; partial
foundations for risk/XVA (expect 2–4 engineer-months on top); MVP for
FRTB-SA GIRR; not a target for HFT.

## What's different in this fork

### Toolchain floor (raised vs. upstream)

Enforced at configure time in `CMakeLists.txt` and `acinclude.m4`:

- **GCC ≥ 15.2.1**
- **C++ ≥ 23**
- **Boost ≥ 1.83.0**

Upstream still accepts GCC 9+, C++17, and Boost 1.58. This fork will
refuse to configure on an older toolchain.

### Supported platform

RHEL/CentOS 10 and later is the only supported platform, and the only
one CI builds. The Windows and macOS build files are upstream's:
`QuantLib.sln`, the `*.vcxproj` files, and the `windows-*` and
`apple-arm64-*` presets in `CMakePresets.json`. The project files stay
in the tree, but the file-list gate (`tools/check_filelists_diffs.py`)
no longer checks them, and no CI job builds any of them.

### Correctness fixes applied (not in upstream)

| ID | File | Fix |
|---|---|---|
| F1 | `ql/models/shortrate/onefactormodels/hullwhite.cpp` | Bond-option volatility in a numerically stable factored form, the spot-start volatility times `e^{-a(S-M)}` (Brigo-Mercurio; factored by #113) — no more flooring at 0 |
| F2 | `ql/processes/gsrprocesscore.cpp` | Out-of-range `time2()` now validates `T_ ≥ times_.back()` on demand |
| F3 | `ql/models/volatility/garch.cpp` | GARCH(1,1) calibration now checks optimizer `EndCriteria::Type` |
| FE1 | `ql/pricingengines/vanilla/baroneadesiwhaleyengine.cpp` | BAW Newton loop bounded (`maxIterations = 100`) — fixes infinite-loop on pathological inputs |
| FE2 | `ql/pricingengines/vanilla/baroneadesiwhaleyengine.cpp` | BAW negative-rate error message now points users to `BjerksundStenslandApproximationEngine`, which handles negative rates natively |
| FE3 | `ql/pricingengines/vanilla/baroneadesiwhaleyengine.cpp`, `juquadraticengine.cpp` | T → 0⁺ short-circuit to the value of the best deterministic exercise time; until #37 it was European + intrinsic, in BAW only |
| #36 | `ql/pricingengines/vanilla/baroneadesiwhaleyengine.cpp`, `juquadraticengine.cpp` | BAW and Ju return the European value wherever early exercise is never optimal. Calls with r < q ≤ 0 no longer get the European value, which can fall below intrinsic (they get FE2's error), puts at negative rates no longer throw, and Ju no longer returns NaN at r = 0 |
| #37 | `ql/pricingengines/vanilla/baroneadesiwhaleyengine.{hpp,cpp}`, `juquadraticengine.cpp` | BAW and Ju no longer throw at low volatility where the carry works against early exercise (puts with r > q, calls with q > r): the critical-price seed falls back to the perpetual critical price when it leaves its range. Ju no longer throws at zero volatility |
| FE6 | `ql/termstructures/volatility/sabr.hpp` | Public `sabrIsRiskyRegime()` detector (Doust 2012 absorption threshold) + documentation pointing to `NoArbSabrSmileSection` for arbitrage-free pricing |
| FE11 | `ql/pricingengines/asian/analytic_discr_geom_av_price_heston.{hpp,cpp}` | Moved out of `ql/experimental/`; the public Heston-Asian MC engine no longer transitively imports experimental code |
| #41 | `ql/time/date.cpp` | `Date::todaysDate()` is thread-safe: `localtime_r` replaces `std::localtime`, whose buffer every thread shared. A time-zone change made while the program runs now applies once the program calls `tzset()` |
| #84, #125, #126 | `ql/indexes/iborindex.hpp`, `ql/indexes/fallbackiborindex.{hpp,cpp}`, `ql/experimental/coupons/proxyibor.{hpp,cpp}` | Coupons on a `FallbackIborIndex` use the fallback, where after cessation they priced off the legacy curve with no spread, and coupons on a `ProxyIbor` forecast through the proxied index, where they threw. `IborIndex`'s three-argument `forecastFixing` is protected and virtual now, which changes its ABI |
| #85 | `ql/pricingengines/blackformulatemplate.hpp` | `blackFormulaT<T>` computes as `blackFormula` does, with no subtraction of normal tails, so a put no longer cancels, down to a negative price, once N(d) nears 1 |
| #46, #47, #108, #128 | `ql/pricingengines/vanilla/` | BAW and Ju are floored at the European value, the intrinsic value and the value of exercising at any fixed time, and Ju's correction saturates rather than reaching its pole, so Ju departs from the published formula there. The QD engines are floored at intrinsic, and FD at the payoff where the option can be exercised today. Bjerksund-Stensland no longer returns NaN, and takes the best flat trigger where the value still rises above the 1993 paper's, where it collapsed to the European value under negative carry |
| #114 | `ql/cashflows/cashflows.{hpp,cpp}`, `ql/time/daycounters/actualactual.cpp`, `ql/interestrate.cpp`, `ql/time/period.cpp`, `ql/time/schedule.cpp` | `modifiedDuration`, `simpleDuration` and `convexity` at a yield are the npv's derivatives under every compounding rule, which changes them for plain `Simple` on any leg of more than one flow. `BondFunctions::yield` costs 75.5 % fewer instructions, `basisPointValue`'s second-order term is the right size, and Act/Act ISMA keeps its dates on a long first coupon with an irregular last one |
| #86, #87, #123 | `ql/indexes/indexmanager.{hpp,cpp}`, `ql/index.hpp`, `ql/time/daycounters/business252.cpp` | Threads pricing their own graphs no longer race on `IndexManager`, whose fixing lookups stop writing to it and whose notifier map takes a lock, or on `Business252`'s caches. Writes of fixings still need the caller to serialize them, and building one index from several threads still needs thread-safe observers |
| #109–#113, #115–#118, #129, #138, #141, #142 | see `FORK_CHANGES.md` | Barrier, digital, lookback, Asian and exotic engines, trees, short-rate models, swaps, FX forwards, convertible and callable bonds, and out-of-bounds accesses. Upstream also fixed most of these after the fork point; each is the fork's own fix, written against a case that fails here. `FORK_CHANGES.md` says what changes in each, values included |
| #120, #163–#169 | `ql/time/calendars/` | **The default `Israel()` opens on Fridays**: it follows the Bank of Israel's Zahav settlement system, Sunday to Friday, and no longer equals `Israel(TASE)`, which trades Monday to Friday from January 4th, 2026. India follows NSE Clearing's settlement holidays from 2012, Saudi Arabia the exchange's notices and sessions, and Indonesia has its holidays from 2015. France's Ascension and Whit Monday move with Easter, and South Korea, Hong Kong, Singapore, South Africa, Romania, Botswana, Italy and Taiwan gain or move holidays. Schedules built on these calendars move |
| #121, #156–#158 | `ql/experimental/credit/` | Loss models shared between baskets no longer give a tranche the other basket's numbers. Once a name defaults, baskets and their models keep each name's data with it, where they read a neighbour's, read past a vector, or refused, as base correlation did. `Pool::defaultKeys()` follows `names()`. Layouts change on `Basket`, `Pool` and every loss model |
| #119 | `ql/pricingengines/blackformula.cpp` | Li-RS and the RS approximation keep their digits near the money, far out of it and at intrinsic value, where they threw or gave NaN, and Bachelier's inversion takes prices on their intrinsic value. In-the-money probabilities have their limits at zero volatility |
| #118, #147 | `ql/math/`, `ql/experimental/math/` | **`ZigguratGaussianRng`'s sequence changes**, since its wedge test had a misplaced parenthesis. `InverseCumulativePoisson`, the non-central chi-square, `modifiedBesselFunction_k`, Dr78's bivariate normal, Gauss weights at high orders, Gauss-Jacobi near its singular parameters, and the Farlie-Gumbel-Morgenstern and Clayton copulas no longer give wrong values or NaN, and `GaussKronrodAdaptive` stops where an interval can't be split, where it overflowed the stack |
| #118, #119, #121, #155 | see `FORK_CHANGES.md` | Smile sections at large strikes and forwards, swaption cubes, CMS calibration and spread pricing, YoY optionlets, inflation volatility surfaces, Heston SLV's Monte Carlo calibration, default-curve jumps, ZABR strike lists, GARCH calibration, `AlphaFinder`, hybrid simulated annealing, float-float swaptions and cat bonds. `FORK_CHANGES.md` says what changes in each, values included |
| #131, #174–#178 | short-rate processes and pricers | Hull-White, hybrid Heston-Hull-White, G2, Ornstein-Uhlenbeck and Geman-Roncoroni processes, the arithmetic-averaged overnight pricer, `AnalyticBSMHullWhiteEngine` and `LinearTsrPricer` stay right at small mean reversions, where they gave wrong values, NaN or infinity. **Negative mean reversions move at ordinary sizes** in `HullWhiteForwardProcess` and the generalized Hull-White classes |
| #135, #136, #180–#185, #187, #189 | `ql/pricingengines/barrier/`, `ql/pricingengines/exotic/`, `ql/pricingengines/americanpayoffathit.cpp`, `ql/math/distributions/bivariatenormaldistribution.cpp` | Soft barriers are priced by their definition, where Haug's formula was wrong past the strike or the spot. Partial-time, two-asset and compound options use the double-precision bivariate normal, and partial-time, two-asset and double-barrier binary options price at low and zero volatility. Rebates and at-hit digitals price where a negative rate made them NaN. Some partial-time options are now refused (a spot past the barrier, a cover date passed). `BivariateCumulativeNormalDistributionWe04DP::logValue()` is new |
| #134, #137, #140, #144, #145, #152, #153, #172 | see `FORK_CHANGES.md` | The perturbative barrier engine is thread-safe, the XABR interpolations no longer keep a dangling forward, and implied standard deviations below the forward and at tiny prices are solved properly. Also partial lookbacks, the Choi basket engine, Lagrange derivatives and ZABR's FD prices |
| #188 | `ql/pricingengines/barrier/analyticdoublebarrierengine.cpp` | Double knock-outs and knock-ins stay right where the volatility is wide against the corridor, where five images left errors of up to 3.0e-2 on options worth almost nothing; the engine sums the eigenfunction expansion there |
| #139, #194 | `ql/pricingengines/bacheliercalculator.cpp` | `BachelierCalculator` values cash-or-nothing, asset-or-nothing and gap payoffs, which it valued as vanilla options, and its vanna, volga and theta are right for vanilla options too |
| #179 | `ql/math/distributions/normaldistribution.cpp` | `CumulativeNormalDistribution` keeps its relative accuracy in the lower tail, where it was off by up to 1.2e-7 of itself |
| #143 | `ql/pricingengines/vanilla/analyticeuropeanvasicekengine.cpp` | Black-Vasicek with a volatility curve and a correlation takes the stock's instantaneous volatility in the term it shares with the rate, where it took the volatility to maturity as flat and was off by up to 1.8e-2 of the value. **With the volatility on Business/252 and the rate on Actual/365 Fixed, the stock now covaries with the rate on business days only**, a variance that falls between two dates is refused, and a price costs about 500 instructions a day to maturity (#197) |
| #146 | `ql/math/integrals/kronrodintegral.cpp` | `GaussKronrodAdaptive` holds its tables to full precision, so it converges to within a few ulps where it threw, and throws at once where a tolerance is below what an interval's value can resolve |
| #199 | `ql/math/distributions/poissondistribution.hpp` | `InverseCumulativePoisson` returns 1, not 0, just above `exp(-lambda)`, where its sums' rounding had put the step |
| #150 | `ql/math/distributions/gammadistribution.cpp` | `GammaFunction::logValue` takes `lgamma_r`, within 2 ulps where a six-term fit drifted to 2e-10, so `value()`, `Factorial::get` and the functions built on them lose that drift |
| #186 | `ql/math/integrals/gaussianquadratures.cpp` | `TabulatedGaussLegendre`'s nodes and weights are rounded to the nearest double, not given to 15 decimals, so its rules integrate polynomials to within the sum's own rounding, not up to 33 eps off |
| #193 | `ql/pricingengines/blackcalculator.cpp` | `BlackCalculator`'s vanna and volga are right for cash-or-nothing, asset-or-nothing and gap payoffs, and volga is taken in the volatility, not off by √T |
| #201 | `ql/pricingengines/blackcalculator.cpp` | `BlackCalculator`'s gamma, theta, vega, strike Greeks, vanna and volga have their limits at a zero strike, not NaN |
| #200 | `ql/math/incompletegamma.cpp`, `ql/math/distributions/gammadistribution.cpp`, `ql/math/distributions/poissondistribution.hpp` | The incomplete gamma function and the gamma, chi-square and Poisson CDFs no longer throw near the mean from shapes in the hundreds; the gamma CDF is good to about 1e-16, where it was off by up to 1.3e-6; and the Poisson CDF keeps its relative accuracy in its left tail |
| #151 | `ql/math/modifiedbessel.cpp` | The modified Bessel functions I and K are right at large orders, in the third quadrant past \|z\| = 13, and from x = 710 while I still fits in a `Real`, where they were off by any amount or infinite, and within a small multiple of their conditioning everywhere |
| #154 | `ql/math/optimization/simplex.cpp` | `Simplex` no longer stays put until its iteration limit when all its vertices cost the same, as near a smooth minimum at a tight tolerance; GARCH calibrations from a guess are no longer refused there |
| #159 | `ql/experimental/credit/` | `Basket::expectedShortfall` lies between the percentile and the tranche on the saddle-point, binomial and recursive loss models, where it returned a fraction of the tranche, the portfolio's tail, or a read before the distribution; the saddle point's was still low on senior tranches until #309 where the names lose alike (#462 where they differ) |
| #160 | `ql/experimental/credit/saddlepointlossmodel.hpp` | The saddle-point loss model's probabilities stay in [0, 1] where names differ, where they reached 2e7, and below one default's loss its percentile and shortfall are exact, where the percentile threw |
| #161 | `ql/experimental/credit/{basket.cpp,defaultprobabilitylatentmodel.hpp,integralntdengine.cpp}` | An nth to default after a default prices as the lower rank it now is on the names left, where its fair premium was up to 2.4 times too low, and one the defaults have triggered has no fair premium |
| #162 | `ql/experimental/credit/randomdefaultlatentmodel.hpp` | The random models' probabilities of each name being the nth to default add up to the probability of n defaults or more, where names defaulting on the same day were dropped (44 % short at the 20th of twenty names at correlation 0.9) |
| #191 | `ql/experimental/barrieroption/suowangdoublebarrierengine.cpp` | Suo and Wang's double knock-outs and knock-ins are right at low, zero and wide volatility, where they gave NaN or errors up to 8.1e-4 on options worth almost nothing, and struck beyond the far barrier, where knock-outs priced below zero |
| #192 | `ql/experimental/barrieroption/vannavolgadoublebarrierengine.hpp` | Vanna-Volga double-barrier prices weight the smile adjustment by the right probability of no touch where the volatility is wide against the corridor, where it was off by orders of magnitude |
| #171 | `ql/time/calendars/saudiarabia.cpp` | Saudi Arabia's exchange opens on Thursdays from May 1994 to June 2006, National Day is a holiday only from 2005, and the Eid holidays of 2002 to 2007 follow the sessions held, so schedules on those dates move |
| #170 | `ql/time/calendars/israel.cpp` | Israel's exchange and settlement calendars close on the election days of 2003 to 2018, so schedules on those dates move |
| #215, #216, #217 | `ql/time/calendars/israel.cpp` | Israel's Tishrei holidays of 2001 and Independence Day of 2038 move to their days, TASE closes on the strike days of February 2012, and SHIR closes on election days and on two more days of 2026, so schedules on those dates move |
| #210 | `ql/pricingengines/barrier/analyticdoublebarrierengine.cpp`, `ql/experimental/barrieroption/suowangdoublebarrierengine.cpp`, `ql/experimental/barrieroption/vannavolgadoublebarrierengine.hpp` | The closed-form and Vanna-Volga double-barrier engines price the rebate, paid at the first touch for a knock-out and at expiry for a knock-in, where they left it out |
| #213 | `ql/experimental/barrieroption/vannavolgabarrierengine.cpp` | The Vanna-Volga barrier engine's survival probability stays finite at low volatility, where it was NaN and a knock-out the forward crosses was priced at the vanilla |
| #212 | `ql/experimental/barrieroption/vannavolgadoublebarrierengine.hpp` | The Vanna-Volga double-barrier engine reads its smile at the forward, where it took the spot as the forward, and prices the vanilla, the caps and the knock-in from it |
| #202 | `ql/experimental/forward/analytichestonforwardeuropeanengine.cpp` | The analytic Heston forward-start engine prices resets within weeks, where it returned NaN, and integrates the variance's density where it is |
| #122 | `ql/time/daycounters/business252.cpp`, `ql/time/calendar.cpp` | Business/252 counts across months follow holidays added or removed after first use, and no longer mix up calendars of the same name |
| #206 | `ql/experimental/credit/{integralntdengine,integralcdoengine,midpointcdoengine}.cpp` | An upfront due before the discount curve's date no longer makes the nth-to-default and CDO engines throw inside the first coupon, and an nth to default's upfront is on its own notional, not the basket's |
| #229 | `ql/experimental/math/multidimquadrature.hpp` | The latent models' vector integration counts its first node, the factor's most adverse value, at its weight, so the binomial and recursive models' loss distributions and the saddle point's VaR split no longer overweight their tail |
| #208 | `ql/experimental/credit/integralntdengine.cpp`, `defaultprobabilitylatentmodel.hpp` | An nth to default pays its protection at the recovery of the name that triggers it, not the pool's first name's, so its protection is no longer 35-40 % high on names whose recoveries differ; models that can't give each name's probability of being the nth default refuse those baskets; the random default model gives it since #231 |
| #209 | `ql/experimental/credit/randomdefaultlatentmodel.hpp` | The random models' loss split gives names defaulting on the same day their part of a tranche's loss averaged over their orders, not in whatever order the standard library's sort leaves them, which moved a name's split by up to 5 % |
| #207 | `ql/experimental/credit/randomdefaultlatentmodel.hpp` | An nth to default prices on the random default model inside a coupon, where it threw; on default curves dated before today its values carried the shift of #232 until PR #252 |
| #195 | `ql/pricingengines/bacheliercalculator.hpp` | `BachelierCalculator::itmAssetProbability` gives the asset-or-nothing value over the discounted forward, as `BlackCalculator`'s does for a call, where it gave the cash probability |
| #225 | `ql/experimental/forward/analytichestonforwardeuropeanengine.cpp` | The analytic Heston forward-start engine integrates P1 and P2 out to where they decay, where it cut them at phi = 100 and priced resets near expiry up to 43 % low; at rho = -1 or 1 it threw at the forward and on one side of it, where the integrand doesn't decay, until #238's own row |
| #224 | `ql/experimental/forward/analytichestonforwardeuropeanengine.cpp` | The analytic Heston forward-start engine integrates the variance's density where the Feller condition fails, where it was up to 14.8 % off |
| #223, #237 | `ql/experimental/forward/analytichestonforwardeuropeanengine.cpp` | The analytic Heston forward-start engine prices at v0 = 0, at kappa - rho sigma = 0, at a vol of vol at or below 0.1, at long resets where the density's Bessel function underflowed, and resets within hours through its integral, where it returned NaN or 0, threw, or priced a vanilla option; it refused the band of resets where the density still underflowed until #237's own row |
| #221 | `ql/experimental/barrieroption/vannavolgabarrierengine.cpp` | The Vanna-Volga barrier engine adds the rebate at the ATM volatility outside its smile adjustment, where a knock-in lost it and the cap clipped a knock-out's |
| #220 | `ql/pricingengines/barrier/analyticdoublebarrierbinaryengine.cpp` | The double-barrier binary engine pays the rebate, where it left it out, for all four barrier types |
| #222 | `ql/experimental/barrieroption/vannavolgainterpolation.hpp` | The Vanna-Volga interpolation's update() no longer keeps the old quotes' premia, and it says why it can't interpolate rather than returning NaN |
| #241 | `ql/pricingengines/barrier/analyticbarrierengine.cpp`, `ql/pricingengines/barrier/discretizedbarrieroption.cpp`, `ql/experimental/barrieroption/discretizeddoublebarrieroption.cpp` | The analytic barrier engine and the Derman-Kani lattices pay a negative rebate, where the one dropped it and the other floored it at 0 |
| #247 | `ql/experimental/credit/randomdefaultlatentmodel.hpp`, `randomlosslatentmodel.hpp` | The random default and loss models record each default on its own day, where about half of a day's defaults came on the next, so a statistic at today + D was about 0.5/D low |
| #232 | `ql/experimental/credit/randomdefaultlatentmodel.hpp`, `randomlosslatentmodel.hpp` | The random models' statistics count each default's day from its curve's date, as their paths do, where they read it from today and moved every default later by the curves' age |
| #244 | `ql/experimental/credit/randomlosslatentmodel.hpp`, `randomdefaultlatentmodel.hpp` | The random models refuse a basket or curves their records can't hold, where the loss model wrapped a day past 4095 round to an early one; it now takes up to 2048 names, where 2049 to 4096 fitted before |
| #245 | `ql/experimental/credit/randomlosslatentmodel.hpp` | The random loss model keeps a recovery of 0.998 or more at 255/256, where it stored it as 0 |
| #246 | `ql/experimental/credit/randomlosslatentmodel.hpp`, `spotlosslatentmodel.hpp` | The random loss model takes each default's recovery at its own probability, where a default on a curve's first day recovered nothing |
| #233 | `ql/experimental/credit/basket.cpp` | `Basket::probsBeingNthEvent` gives one probability per name in the pool once the defaults so far reach n, where it gave one per name left |
| #231 | `ql/experimental/credit/randomdefaultlatentmodel.hpp` | An nth to default on the random default model prices where the names' recoveries differ, where the engine threw; the random models give each name's probability of being the nth default in a period |
| #234 | `ql/experimental/credit/randomlosslatentmodel.hpp` | The random loss model says why it gives no expected recovery |
| #251 | `ql/experimental/credit/randomdefaultlatentmodel.hpp` | The random models give 0s for each name's probability of being the nth default at a rank above the names left, where a rank above the pool threw while no name had defaulted |
| #253 | `ql/experimental/credit/spotlosslatentmodel.hpp` | The spot recovery model takes the correlation of a name's default and recovery variables on several factors and on loadings of opposite signs, so the random loss model keeps the single-name loss there, where it lost up to 12.5 % more |
| #254 | `ql/experimental/credit/spotlosslatentmodel.hpp` | The spot recovery model's expected recovery given the factors takes the recovery's loadings, where it took the default's |
| #248 | `ql/experimental/credit/spotlosslatentmodel.hpp` | The spot recovery model's expected loss compiles, and gives the single-name loss on the Gaussian copula; it refuses the T copula (#255) |
| #265 | `ql/experimental/credit/defaultprobabilitylatentmodel.hpp` | The default latent model inverts each name's probability once a call and counts the defaults one name at a time, where it repeated both at every node |
| #264 | `ql/experimental/credit/defaultprobabilitylatentmodel.hpp` | The probability of at least n defaults counts on 64 names or more, where it gave 0, so an nth to default there had no protection value |
| #266 | `ql/experimental/credit/saddlepointlossmodel.hpp` | The saddle-point loss model takes each name's probability and loss once a node in its search, where it took them at every step |
| #230 | `ql/experimental/math/latentmodel.hpp` | Latent models on t factors integrate over the factors' tails, where Gauss-Hermite of order 25 left them out: a name's default probability came out 1.4 % low on t3 factors at correlation 0.3 |
| #261 | `ql/experimental/credit/recursivelossmodel.hpp` | The recursive loss model's loss distribution, percentiles and expected shortfall put each probability at its loss, where they put the i-th attainable loss at i units: with four buckets every loss came out a quarter of its size |
| #269 | `ql/experimental/math/convolvedstudentt.cpp` | Loss models on t factors take a default probability of 0, at the evaluation date, on curves as of today or at hazard 0, where they and both CDO engines threw |
| #270 | `ql/experimental/credit/defaultprobabilitylatentmodel.hpp` | The default correlation refuses a name whose default probability is 0 or 1, where it gave NaN |
| #272 | `ql/experimental/credit/constantlosslatentmodel.hpp` | The constant loss model builds without its copula traits, where leaving them out didn't compile |
| #255 | `ql/experimental/credit/spotlosslatentmodel.hpp` | The spot recovery model's class doc says it keeps the single-name loss only on the Gaussian copula |
| #258 | `ql/experimental/math/latentmodel.hpp` | Latent models on Gaussian factors integrate by the trapezoid rule on [−8.5, 8.5], where Gauss-Hermite of order 25 left Hull-White's tranche spreads 12.5 % off at correlation 0.9 |
| #273 | `ql/experimental/credit/binomiallossmodel.hpp` | The binomial loss model's distribution given the factor no longer underflows to zeros where a default is nearly certain, which left tranche losses up to 83 % low on 1,000 names |
| #227 | `ql/experimental/credit/{integralntdengine,integralcdoengine,midpointcdoengine}.cpp` | The nth-to-default and CDO engines count an upfront only if it's paid on or after today, where they counted one paid on the first coupon's accrual start until that coupon was paid |
| #228 | `ql/experimental/credit/{integralntdengine,integralcdoengine,midpointcdoengine}.cpp` | Inside a coupon the nth-to-default and CDO engines count both legs from today, where the CDO engines threw inside the first coupon on default curves as of today and an nth to default's fair premium dipped until the coupon was paid |
| #250 | `ql/experimental/credit/{defaultlossmodel.hpp,basket.cpp,randomlosslatentmodel.hpp,integralntdengine.cpp}` | An nth to default prices on the random loss model, each trigger paying at the mean of the recoveries its defaults drew, where the engine threw; `DefaultLossModel::recoveriesBeingNthEventBetween` is new |
| #280 | `ql/experimental/credit/saddlepointlossmodel.hpp` | Where a factor makes names certain to default, the saddle-point model counts their loss as certain, so within rounding of it its tail probabilities and densities are no longer NaN and its percentile and shortfall no longer throw |
| #283 | `ql/experimental/credit/saddlepointlossmodel.hpp` | A name that loses nothing no longer takes the saddle-point model's exact regions away from the whole pool |
| #226 | `ql/time/daycounters/business252.cpp`, `ql/time/calendar.cpp`, `ql/time/calendars/{jointcalendar,bespokecalendar}.cpp` | Business/252 counts share figures between joint, null and bespoke calendars built alike, so calendars built for each instrument no longer count by walking, and keep them when other calendars change; a calendar implementation that depends on another calendar must append its key (`Calendar::Impl::appendBusinessDaysKey`) |
| #203 | `ql/experimental/credit/distribution.cpp`, `ql/experimental/credit/{homogeneouspooldef,inhomogeneouspooldef}.hpp` | `Distribution::expectedShortfall` is the mean of the percentile over the levels above, and so the homogeneous and inhomogeneous pool models' tranche shortfall is the mean of their percentile, where it was a step function of the level and, at the top, a bucket below the percentile; `cumulativeDensity` grows from 0 in the first bucket, and `tranche` keeps each bucket's figures |
| #235 | `ql/pricingengines/blackcalculator.cpp` | `BlackCalculator` gives a put its own in-the-money probabilities, N(-d2) and N(-d1), where it gave the call's, and so do `AnalyticEuropeanEngine` and, where early exercise is never optimal, the Barone-Adesi-Whaley and Ju engines |
| #242 | `ql/experimental/barrieroption/vannavolgainterpolation.hpp` | `VannaVolgaInterpolation`'s doc says where the Vanna/Volga method holds, and where its call price leaves a call's bounds the interpolation says the method doesn't hold for the smile, where the implied volatility's message blamed the price |
| #243 | `ql/pricingengines/barrier/discretizedbarrieroption.cpp`, `ql/experimental/barrieroption/discretizeddoublebarrieroption.cpp`, `ql/pricingengines/vanilla/discretizedvanillaoption.cpp` | The binomial barrier engines keep a European payoff's negative part, a gap payoff's or a negative cash-or-nothing's, where their lattices floored it at 0 at expiry |
| #239 | `ql/pricingengines/vanilla/analytichestonengine.cpp` | `AnalyticHestonEngine`'s Gauss-Lobatto prices rho = -1 and 1, where every rule that takes an integration limit threw, and the rules that map their nodes through c_inf refuse there instead of returning a wrong price; the control variate's average variance keeps its precision at small kappa t |
| #237 | `ql/experimental/forward/analytichestonforwardeuropeanengine.cpp` | The analytic Heston forward-start engine prices the band of resets where, at R in the hundreds and more, the density's Bessel function underflows over its bulk, from the density's Poisson sum, where it refused |
| #238 | `ql/experimental/forward/analytichestonforwardeuropeanengine.cpp` | The analytic Heston forward-start engine prices rho = -1 and 1 on either side of the forward, where it threw at the forward and on one side of it; at -1 and 1 next to the atom it can still refuse (#304), and just inside them where its line isn't tilted (#303) |
| #306 | `ql/experimental/credit/saddlepointlossmodel.hpp` | Below one default's loss the saddle-point model's probability of some default keeps its digits where every name's default probability given the factor is tiny, where it came out 0 |
| #281 | `ql/experimental/credit/saddlepointlossmodel.hpp` | The saddle-point model takes its tail probability and expected excess given the factor from one first-order approximation, so its shortfall on senior tranches is no longer half the exact one (#204; what was left at one year went with #309), and its probability below a factor's expected loss isn't 0 where it's near 1 |
| #282 | `ql/experimental/credit/saddlepointlossmodel.hpp` | Where at most one name survives, the saddle-point model takes its loss distribution given the factor exactly, where its density was NaN and its tail probability split the atom |
| #205 | `ql/experimental/credit/saddlepointlossmodel.hpp` | The saddle-point model takes its loss distribution given the factor exactly up to the two smallest losses together and holds its expected excess between the exact regions beyond, so the excess, and the shortfall with it, no longer steps where the level crosses one default's loss |
| #311 | `ql/experimental/credit/saddlepointlossmodel.hpp` | From one default's loss to the two smallest together, the saddle-point model takes its expected excess given the factor from terms that can't be negative, where it was a difference that kept no digits of its own and could come out below 0 |
| #313 | `ql/experimental/credit/saddlepointlossmodel.hpp` | The same up to one default's smallest loss and at or below the loss of the names certain to default |
| #314 | `ql/experimental/credit/saddlepointlossmodel.hpp` | The saddle-point model computes its expected loss given the factor only where its tail uses it, where it computed it on every call |
| #267 | `ql/experimental/credit/saddlepointlossmodel.hpp` | The saddle-point model takes each name's default probability and recovery given the factor once a node, for every function it computes there, with its loss limits and the exact tails at its joins (#267 stays open for the percentile's calls) |
| #316 | `ql/experimental/credit/saddlepointlossmodel.hpp` | The saddle-point model compares its tranche fraction with 1, so on a basket whose notionals add up to 1 its probability over a loss isn't 0 above the detachment amount, and its percentile reaches the whole tranche |
| #307 | `ql/experimental/credit/saddlepointlossmodel.hpp` | Where 1 - p lies inside a jump of the saddle-point model's exact regions, its percentile is the loss the jump is at, and neither it nor the shortfall is above the most the tranche can lose |
| #318 | `ql/experimental/credit/saddlepointlossmodel.hpp` | A name that can't default given the factor no longer moves the saddle-point model's exact regions off the losses the other names make |
| #317 | `ql/experimental/credit/saddlepointlossmodel.hpp` | The saddle-point model's percentile takes the losses its exact regions jump at from each node of the factor, so it is the loss a jump is at also where names certain to default at a node, or unable to, move the jumps off the losses of the names that can default by the date (#320 stays open for the Trapezoid integration type) |
| #308 | `ql/experimental/credit/saddlepointlossmodel.hpp` | The saddle-point model's density given the factor is finite and not negative, and beside at most four names that lose more than the two smallest together its tail, percentile, shortfall and density are exact given the factor wherever the other names have no levels between their exact regions (#324 stays open for the density next to an atom, #325 for five or more such names) |
| #262 | `ql/experimental/credit/saddlepointlossmodel.hpp` | The saddle-point model's expected tranche loss takes the tranche's expected loss given the factor from the model's tail, where it tranched the expected loss given the factor, which was off by up to 105 % on 10 names alike; it is exact where the tail is, at 17.8 times the cost of a price on 100 names alike (#325, #462 and #463 stay open for the tail's approximation, #326 for the cost) |
| #259 | `ql/experimental/credit/{homogeneouspooldef,inhomogeneouspooldef}.hpp` | The pool models take their factor rule in the factor's normal quantile, so on t factors they integrate the tails, which the expected tranche loss counted as a loss beyond every bucket: the whole pool's by a year came out 41 % high on t3 factors |
| #260 | `ql/experimental/credit/{homogeneouspooldef,inhomogeneouspooldef}.hpp` | The pool models integrate the tranche's expected loss given the factor node by node, where a sum over their integrated distribution counted each loss up to the top of its bucket: a senior tranche came out 16 % high at 200 buckets. On names of unequal losses the inhomogeneous model's is reduced, not removed (#475; #323's row records a defect behind part of it) |
| #278 | `ql/experimental/credit/{homogeneouspooldef,inhomogeneouspooldef}.hpp` | The pool models' factor rule defaults to [−8.5, 8.5] in 170 steps, where [−5, 5] in 50 put a senior tranche's expected loss by a year 4 % low on a Gaussian factor, and base correlation's expected losses below 0 |
| #276 | `ql/experimental/credit/integralcdoengine.cpp` | `IntegralCDOEngine` ends each coupon's steps at its accrual end and discounts its premium from its payment date, as `MidPointCDOEngine` does, where it stepped each coupon to its payment and discounted each step's premium from the step's end, so its premium leg was 0.59 % high on Following payments on #276's example, and high wherever a coupon took more than one step |
| #275 | `ql/experimental/credit/basket.{hpp,cpp}`, `ql/experimental/credit/{integralcdoengine,integralntdengine,midpointcdoengine}.cpp` | The CDO and nth-to-default engines price on default curves dated after today, as with settlement days, where they threw "negative time": #275 took every statistic on the later of its date and the latest reference date of the default curves, which #331's fix replaced by counting each name from its own curve's date |
| #329 | `ql/experimental/credit/{integralcdoengine,midpointcdoengine}.cpp` | The CDO engines count the protection of a coupon paid before its accrual end up to that end, where they counted none over the days between |
| #334 | `ql/experimental/credit/syntheticcdo.cpp` | A CDO tranche expires once both its last payment and its maturity have passed, where it expired on its last payment and so priced no protection over a last coupon's days after it |
| #333 | `ql/experimental/credit/midpointcdoengine.cpp` | `MidPointCDOEngine` runs its periods from today on a discount curve dated after today, and discounts their losses no earlier than the curve's date, where the curve's date moved the periods, so its protection on #333's case was twice the integral engine's |
| #328 | `ql/experimental/credit/{integralcdoengine,midpointcdoengine}.cpp` | The CDO engines count a premium paid before the discount curve's date as paid on that date, where they threw "negative time" |
| #330 | `ql/experimental/credit/integralntdengine.cpp` | `IntegralNtdEngine` ends a coupon's last step on its accrual end, where it took the rest of the coupon a day at a time, so its value followed the valuation day's place in its coupon |
| #336 | `ql/experimental/credit/integralntdengine.cpp` | `IntegralNtdEngine` values both legs from today on a discount curve dated after today, as the CDO engines do, where it started the protection on the curve's date and left out a coupon paid by then |
| #294 | `ql/pricingengines/vanilla/analytichestonengine.{hpp,cpp}` | `AnalyticHestonEngine::Integration::simpson` and `trapezoid` stop by default, after 24 estimates (8,388,609 evaluations an integral), where their default bound of 1000 estimates bounded nothing and a call that never converged didn't return; the bound is renamed `maxIterations` |
| #299 | `ql/pricingengines/vanilla/analytichestonengine.cpp` | `AnalyticHestonEngine`'s Andersen-Piterbarg integration limit searches its root between bounds on either side of it, where it threw "unable to bracket root" wherever log(u) at the root was more than 68 % of -log(epsilon), as at a loosened `andersenPiterbargEpsilon` |
| #339 | `ql/pricingengines/vanilla/analytichestonengine.{hpp,cpp}` | `AnalyticHestonEngine`'s Andersen-Piterbarg integration limit takes its Gaussian part at the average variance, where it took v0 and lay orders of magnitude past the integrand's decay below theta (Gauss-Kronrod came back up to 97.9 off) and short of it above |
| #343 | `ql/pricingengines/vanilla/analytichestonengine.cpp` | The deprecated `AnalyticHestonEngine::doCalculation` scales its Andersen-Piterbarg correction by F / pi, as `calculate()` does, where it took sqrt(K F) / pi and came back off away from the forward, up to 3,539 with AsymptoticChF |
| #340, #347 | `ql/pricingengines/vanilla/analytichestonengine.{hpp,cpp}` | `AnalyticHestonEngine`'s Andersen-Piterbarg integration limit is read off the characteristic function where the closed form's root leaves the integrand above the caller's `andersenPiterbargEpsilon`, where it stopped short and prices came back up to 35 times that epsilon off; at the default epsilon nothing moves |
| #352 | `ql/pricingengines/vanilla/analytichestonengine.cpp` | `AnalyticHestonEngine::Integration::calculate` works out its integration limit once a price, where it worked it out twice |
| #344 | `ql/pricingengines/vanilla/analyticptdhestonengine.cpp` | `AnalyticPTDHestonEngine`'s Andersen-Piterbarg integration limit takes its Gaussian part at the control variate's variance and is then read off the characteristic function, as `AnalyticHestonEngine`'s is, where it stopped short and prices on piecewise parameters came back up to 0.084 off |
| #348, #355 | `ql/pricingengines/vanilla/analytichestonengine.{hpp,cpp}`, `ql/experimental/forward/analytichestonforwardeuropeanengine.cpp` | `AnalyticHestonEngine::chF` takes `lnChF`'s form at small sigma, where an expansion's rounding put the default engine's prices up to 0.019 off at small kappa, and `lnChF` takes sigma = 0's limit at and below sigma 1e-100, where its general form was NaN; the forward engine reads `lnChF` too |
| #349, #350, #361 | `ql/pricingengines/vanilla/analytichestonengine.{hpp,cpp}`, `ql/pricingengines/vanilla/coshestonengine.cpp` | `AnalyticHestonEngine`'s Gatheral and BranchCorrection forms and `COSHestonEngine` take the characteristic function in `lnChF`'s form, where a difference that cancels at small sigma, and an expansion past where it holds, put prices up to 28.4 off and `BatesEngine`'s at 6.2e106 or NaN; the BranchCorrection form is now Gatheral's, to the bit, and is no longer NaN on the discrete rules |
| #362 | `ql/pricingengines/vanilla/analytichestonengine.{hpp,cpp}` | `AnalyticHestonEngine`'s integrand at phi = 0 takes the add-on term's slope, which it left out, so `BatesEngine` and its variants and the Hull-White engines took a wrong value at that node on Gauss-Lobatto, 0.14 to 1.38 off at small kappa and 1e-8, and the test's add-on term on the discrete rules up to 2.0e-2 off at 1,000 nodes |
| #365 | `ql/math/integrals/gausslobattointegral.{hpp,cpp}` | `GaussLobattoIntegral`, given both tolerances, takes the relative one against its estimate's magnitude, where a negative estimate dropped the absolute one: -e^x's integral over [0, 10] came back 3.0e-8 off at 1e-8, and an AsymptoticChF call on `AnalyticHestonEngine::Integration::gaussLobatto(1e-8, 1e-8)` 2.5e-6 off; at that rule's default budget of 1,000, 174 AsymptoticChF prices on #342's grids that came within 1e-6, and 359 further off, now throw (the commit's message has 172 and 361) |
| #341 | `ql/math/integrals/gausslobattointegral.{hpp,cpp}`, `ql/pricingengines/vanilla/analytichestonengine.{hpp,cpp}`, `ql/pricingengines/vanilla/analyticptdhestonengine.hpp` | `AnalyticHestonEngine::Integration::gaussLobatto`, which the Heston, Bates and Hull-White engines' (relTolerance, maxEvaluations) constructors take, splits every panel twice before accepting any, where two estimates that agreed on a panel whose nodes miss the integrand's shape put ten-year calls 6.9e-4 and 5.0e-6 off at 1e-8; `GaussLobattoIntegral` gains the minimum depth, 0 by default, and code compiled against its old header must be rebuilt; at depth 2 an integral takes at least 230 evaluations, and prices that took 890 to 980 now take 1,010 to 1,100 and throw at the default budget of 1,000 (#374) |
| #363 | `ql/pricingengines/vanilla/analytichestonengine.cpp` | `AnalyticHestonEngine`'s integrand at phi = 0 takes the Heston part of its limit from expm1 and a series, where differences of exponentials put it up to 2.1e-5 off near kappa = rho sigma, and the worst Gatheral price on #363's grid on Gauss-Lobatto at 1e-12 was 7.1e-11 off, against 1.7e-11 now |
| #367 | `ql/pricingengines/vanilla/batesengine.cpp` | `BatesDetJumpEngine` and `BatesDoubleExpDetJumpEngine` take their intensity's average through `detail::decayRatio`, where two differences of exponentials divided by kappaLambda t put calls up to 1.4e-4 off at kappaLambda 1e-12; at thetaLambda = lambda they now give their constant-intensity engines' prices, bit for bit |
| #369 | `ql/pricingengines/vanilla/analytich1hwengine.cpp` | `AnalyticH1HWEngine`'s correlation term divides by neither the Hull-White a nor c - a, where calls were NaN at a Hull-White a equal to the variance fit's rate c, and a month's call 0.19 off at an a of 1e-8 and NaN at 1e-10 |
| #368 | `ql/pricingengines/vanilla/analytich1hwengine.cpp` | `AnalyticH1HWEngine`'s variance-fit series stops once a term is below `QL_EPSILON` times its sum, where it stopped at float epsilon, so below about 1.35e-7 in 4 kappa theta / sigma^2 the fit took the logarithm of a negative number and prices were NaN; the engine refuses a sum that overflows, from λ(1/kappa) about 1413, where it refused from about 725 (#372) |
| #342 | `ql/pricingengines/vanilla/analytichestonengine.{hpp,cpp}` | `AnalyticHestonEngine` refuses an explicit AsymptoticChF where Re psi is 0.1 or more, OptimalCV's own bound, where its control variate's closed form, which carries e^{Re psi}, took a rule's error into the price multiplied by it: Gauss-Laguerre at 128 nodes was up to 0.012 off at Re psi 7 to 10, and `ExponentialFittingHestonEngine` up to 4.4; 19,281 explicit AsymptoticChF prices on four rules on #342's grids that came within their bar are now refused, and AngledContour or OptimalCV price all but 27 of them within it |
| #346 | `ql/math/integrals/kronrodintegral.{hpp,cpp}`, `ql/pricingengines/vanilla/analytichestonengine.{hpp,cpp}` | `AnalyticHestonEngine::Integration::gaussKronrod` splits every range three times before accepting an interval, where two estimates that agreed on an interval the integrand isn't resolved on put an AngledContour call three days out 1.1e-5 off at 1e-8 and `AnalyticPTDHestonEngine` up to 3.6e-5; `GaussKronrodAdaptive` gains the minimum depth, 0 by default, and code compiled against its old header must be rebuilt; an integral takes at least 120 evaluations at depth 3 (#346 stays open for short-dated prices away from the money) |
| #380 | `ql/pricingengines/vanilla/analytichestonengine.cpp` | `AnalyticHestonEngine` scales exp-sinh's integral by the form OptimalCV resolves to, where it left OptimalCV unscaled though OptimalCV prices with AngledContour at 0.15 years and less: at the money at v0 1e-4, where the scale is at its cap, OptimalCV on exp-sinh was up to 0.41 % off at 1e-8 and 1e-13 alike, and it now prices as AngledContour does, to the bit |
| #300 | `ql/pricingengines/vanilla/analytichestonengine.{hpp,cpp}` | `AnalyticHestonEngine`'s OptimalCV, and so the default engine and `ExponentialFittingHestonEngine`, takes AngledContour at rho = -1 and 1 with every rule, where AsymptoticChF's control variate vanishes: past 0.15 years exponential fitting was more than 1e-6 off on 247 of 288 calls on #300's grid and is on 25, and at sigma 1e-7 to 1e-5 the default, exponential fitting and exp-sinh's OptimalCV threw or were NaN on all 360 one- and ten-year calls and now price them within 3.2e-14 (#300 stays open for short maturities, an explicit AsymptoticChF at rho = -1 and 1, and the band just inside them) |
| #382 | `ql/pricingengines/vanilla/{analytichestonengine,analyticptdhestonengine}.cpp` | The deprecated `AnalyticHestonEngine::doCalculation` and `AnalyticPTDHestonEngine` scale exp-sinh's integral as `calculate()` does, where they passed no scale: `doCalculation` was up to 0.41 % off at the money at v0 1e-4, where `calculate()` is within 9.4e-12, and `AnalyticPTDHestonEngine` on constant parameters at a day to a week was more than 1e-6 off on 79 of 316 calls and priced calls worth less than 1e-9 between -3.6e-4 and 1.3e-3, where it now equals `AnalyticHestonEngine`'s AndersenPiterbarg within 5.9e-12 (#383 has what exp-sinh's refinement cap leaves) |
| #360 | `ql/pricingengines/vanilla/analyticptdhestonengine.cpp` | `AnalyticPTDHestonEngine` solves each interval about the root D_- = nu / (t1 + d), with expm1 and log1p, where t1 - d cancelled at small sigma and 1 / sigma^2 carried the rounding into the exponent: at sigma 1e-7 and kappa 1 ten-year calls were up to 0.089 off on the default rule, models with a small sigma on some intervals up to 37, and prices NaN where sigma^2 underflows; they now come within 3.5e-13, 6.1e-10 and 1.35e-10 of references in 40 digits, and at ordinary sigma prices move by rounding |
| #385 | `ql/pricingengines/asian/analytic_discr_geom_av_price_heston.cpp` | `AnalyticDiscreteGeometricAveragePriceAsianHestonEngine` takes its F at small tau temp from the series of sinh(x) / x, where a special case tested \|kappa^2 - 2 sigma^2\| < 1e-8, the wrong quantity, and dropped tau: on the line kappa^2 = 2 sigma^2, and in the corner kappa < 1e-4, sigma < 7.07e-5, prices were wrong, from -48.52 to 10.464 in the corner against Black-Scholes's 5.1272, and the MC engine that takes this price as its control variate priced 0 on the line; at kappa = 0 the engine priced NaN. Prices elsewhere keep their bits. |
| #93 | `ql/pricingengines/vanilla/{baroneadesiwhaleyengine,juquadraticengine}.{hpp,cpp}` | Barone-Adesi-Whaley and Ju keep the last critical price they solved for and reuse it when only the spot has moved, the same price to the bit in about 0.68 and 0.71 of the instructions at the median; both engines grow from 352 to 408 bytes, so dependants must be rebuilt |
| #88 | `ql/pricingengines/vanilla/analyticeuropeanengine.{hpp,cpp}` | `AnalyticEuropeanEngine` writes its additional results into its last calculation's entries: a recalculation after a spot tick takes 2 allocations where it took 11, in about 0.73 of the instructions; the engine grows by one `std::map`, so dependants must be rebuilt |
| #91 | `ql/pricingengines/vanilla/bjerksundstenslandengine.{hpp,cpp}`, `ql/pricingengines/blackcalculator.cpp` | Bjerksund-Stensland reprices with 1 allocation, where a put took 10 and a call 9, in about 0.93 and 0.95 of the instructions; `BlackCalculator`'s option-type constructor no longer allocates; the engine grows by one `std::map`, so dependants must be rebuilt |
| #96 | `ql/event.{hpp,cpp}`, 25 instruments, `ql/pricingengines/credit/isdacdsengine.cpp` | `detail::hasOccurred()` checks an expiry without building an `Event`, which allocated 11 times a check under `QL_ENABLE_THREAD_SAFE_OBSERVER_PATTERN`; instruments' `isExpired()` and the ISDA engine's coupons use it |
| #98 | `ql/processes/blackscholesprocess.{hpp,cpp}` | `GeneralizedBlackScholesProcess` keeps the local volatility of a `BlackConstantVol` or a `BlackVarianceCurve` across ticks that leave it unchanged, where it rebuilt it after every notification: a spot tick and a read of it take no allocation where they took 9, and the geometric Asian engine's NPV takes 6 where it took 15; a `BlackVarianceSurface`'s is still rebuilt; the process grows by 48 bytes, so dependants must be rebuilt |
| #90 | `ql/termstructures/{bootstraphelper,iterativebootstrap}.hpp`, ten helper sources | A bootstrapped curve's rebuild relinks a helper's handles only to another curve and keeps the bootstrap's per-pass vectors, the same nodes to the bit: a quote tick and a discount factor on 3 deposits and 6 swaps make 30 allocations where they made 42; `IterativeBootstrap` and the piecewise curves grow by 96 bytes, so dependants must be rebuilt |
| #89 | `ql/cashflows/overnightindexedcouponpricer.cpp`, `ql/instruments/overnightindexfuture.cpp`, `ql/indexes/indexmanager.hpp` | Overnight coupons and averaging futures look up an index's history only where a fixing is due, and `IndexManager` upper-cases only the characters that differ when it compares names: a quote tick on a curve of 9 OIS helpers makes no allocation where it made 432, and a `hasHistoricalFixing` takes 1,010 instructions where it took 2,938; every lookup returns what it did |
| #102 | `ql/time/daycounters/actualactual.{hpp,cpp}` | Act/Act ISMA keeps its schedule's period dates from construction while no calendar changes, and skips the periods outside the interval: a year fraction over a coupon period makes no allocation and runs 306 instructions where it made 1 and ran 2,246, every value the same to the bit; a calendar change sends day counters built before it to the slow path for good (#410) |
| #97 | `ql/cashflows/{couponpricer.{hpp,cpp},iborcoupon.cpp}`, `ql/instruments/swap.cpp` | An Ibor swap's reprice no longer works out each coupon's forecast discount factor, casts a coupon's pricer before finding its dates worked out, copies the swap's legs when the engine's arguments already hold them, or assigns an index a pricer already holds: the Euribor ticks measured take 9.1 to 14.7 % fewer instructions; an Ibor coupon paid after its forecast curve's last date now has a rate; `BlackIborCouponPricer` shrinks by 16 bytes, so dependants must be rebuilt |
| #412 | `ql/cashflow.hpp`, `ql/cashflows/{coupon.hpp,cashflows.cpp}` | `CashFlows` tells a coupon from another cash flow with a virtual, `CashFlow::asCoupon()`, where it cast at 16 places: on top of #97, the Euribor ticks measured take 23.5 to 40.4 % fewer instructions and the ESTR ones 24.2 to 37.1 %, every value the same to the bit; every cash flow's vtable changes, so dependants must be rebuilt |
| #414 | `ql/cashflows/{floatingratecoupon.hpp,overnightindexedcoupon.{hpp,cpp},overnightindexedcouponpricer.cpp,blackovernightindexedcouponpricer.cpp}` | An overnight coupon's pricer finds the coupon it prices with a virtual, `FloatingRateCoupon::overnightIndexedCoupon()`, and the coupon's index as the `OvernightIndex` the coupon keeps, where it cast both: on top of #412, a compounded ESTR OIS's NPV and its curve's tick take 9.8 to 11.8 % fewer instructions and a compounded leg capped and floored on the Black pricer 3.6 to 7.3 %, while an averaged or lookback leg, whose daily forecasts take almost all of its instructions (#416), takes 0.1 to 0.2 % fewer; every value the probes print is the same to the bit; every floating coupon's vtable changes and `OvernightIndexedCoupon` grows by 16 bytes, so dependants must be rebuilt |
| #417 | `ql/cashflows/{overnightindexedcoupon.cpp,overnightindexedcouponpricer.hpp,blackovernightindexedcouponpricer.cpp}` | A capped or floored overnight coupon on the Black pricers works its underlying's rate out once where the two share a pricer, tells the pricer by its type rather than casting it, and its caps and floors on each day's rate read the index's history once rather than through `pastFixing` for each day: on top of #414, a 5-year ESTR swap's NPV with a capped and floored leg takes 30.95 to 68.67 % fewer instructions and 1 to 4 allocations a tick where it took 12 to 138; every value the probes print is the same to the bit, except that on an index whose `pastFixing` gives other rates than it stores, the daily caps and floors now bound the stored fixings, as the swaplet does; no class's size or vtable changes |
| #428 | `ql/cashflows/overnightindexedcoupon.cpp` | `OvernightIndexedCoupon::effectiveIndexFixing()` and `effectiveSpread()` fail with messages that name the method that failed and what it needs, where one named the other method and a class every overnight pricer is; nothing else changes |
| #420 | `ql/cashflows/{overnightindexedcouponpricer,blackovernightindexedcouponpricer}.cpp` | With `Settings::enforcesTodaysHistoricFixings()` on, the overnight pricers refuse a missing fixing for today with the index's message, where a compounded coupon without a lookback and an averaged one priced by approximation forecast it; with the fixing stored, or the setting off, no value moves |
| #421 | `ql/cashflows/overnightindexedcouponpricer.cpp` | On the day a compounded overnight coupon's lockout fixes, the compounding pricer takes today's stored fixing at each fixing date that is today, where it took it for the first only and threw without a forwarding curve |
| #430 | `ql/cashflows/blackovernightindexedcouponpricer.cpp` | On the day a compounded overnight coupon's lockout fixes, the Black compounding pricer's cap or floor on each day's rate takes today's stored fixing at each fixing date that is today, where it priced the lockout's days from the curve with an option over them: on #430's coupon the rate capped at 2.8 % on each day's rate was 1.0e-3 high, and with today's fixing stored the effective volatilities, which were infinite, are `Null<Real>()` (#431 has the last fixing day's forecast) |
| #419 | `ql/cashflows/{overnightindexedcoupon.{hpp,cpp},overnightindexedcouponpricer.cpp}` | A compounded overnight coupon that compounds a nonzero spread daily forecasts each day still to fix with the spread, where the telescopic formula dropped it: #419's coupon's rate was 5.02e-3 low before it started; such a coupon builds all its value dates and costs what a lookback coupon does (#416) |
| #422 | `ql/cashflows/overnightindexedcoupon.cpp` | A coupon's telescopic value dates keep the business day before its lockout, so the lockout repeats that day's fixing, where it repeated the front stub's last: its rates are the same coupon's on dense value dates, to the bit, and `testOvernightLegNPV`'s pinned NPV moves from 34883.949669756257 to 34638.786842593545 |
| #435 | `ql/instruments/overnightindexfuture.cpp` | A compounded `OvernightIndexFuture` compounds its stored fixings only up to its maturity, where on a maturity that isn't a business day it compounded past it and divided by the curve's growth: the compounded rate of SOFR's quarterly contract from 20 March to 19 June 2024, priced on its maturity with reference-date events included, was 3.3 bp low |
| #427 | `ql/instruments/overnightindexfuture.cpp` | Both of an `OvernightIndexFuture`'s rates take its fixings by `InterestRateIndex::fixing`'s rule and read the forwarding curve only where a day is left to forecast: the compounded rate takes a stored fixing on its value date and prices without a curve where every fixing is stored, both refuse a missing fixing for today where it is enforced, and curves bootstrapped from the futures' helpers move with the rates |
| #436 | `ql/instruments/overnightindexfuture.cpp` | On an evaluation date that isn't a business day, the compounded rate of an `OvernightIndexFuture` that has started takes the index's stored fixings only up to the evaluation date and forecasts the next business day's, as its averaged rate does, where it compounded a fixing stored for that day: on #436's future from 2 March to 1 April 2026, priced on Saturday 7 March with Monday's fixing stored at 3 % on a curve of 5 %, the compounded rate was 6.7 bp low |
| #432 | `ql/cashflows/{overnightindexedcouponpricer.{hpp,cpp},blackovernightindexedcouponpricer.cpp}` | Every overnight pricer refuses a coupon of the other averaging method, naming itself, where the arithmetic pricer averaged a compounded coupon's fixings and the compounding pricers compounded an averaged coupon's: such a coupon, which priced, now throws; a coupon on a pricer of its own method prices as before, to the bit, at 150 instructions a tick more on a five-year overnight swap's NPV (0.65 %); the two plain pricers' vtables change, so dependants must be rebuilt |
| #408 | `ql/math/randomnumbers/sobolrsg.{hpp,cpp}` | `SobolRsg` at seed 0, the default of `LowDiscrepancy` engines and of `SobolBrownianGeneratorFactory`, draws its direction integers above its table (32 dimensions by default) from a fixed seed array, where it took them from the clock, so such a sequence repeats, and the price of a `LowDiscrepancy` engine on one no longer moves between calculations at unchanged inputs; every nonzero seed draws as before, to the bit. Upstream keeps the clock at seed 0 by decision, so the fork departs from it here |
| #425 | `ql/cashflows/{overnightindexedcoupon.hpp,overnightindexedcouponpricer.cpp,blackovernightindexedcouponpricer.cpp}` | An overnight coupon's rate is annualised on its index's day counter, as its fixings are, by both vanilla pricers and by the Black pricers' daily caps and floors, so its own day counter scales its amount, as an `IborCoupon`'s does, where a day counter other than the index's rescaled the rate; where the coupon's day counter is its index's, as by default, nothing moves for a coupon's rate and accrued amounts on a day counter that reads no reference period, and `EquityTotalReturnSwap`'s interest leg and `AssetSwap` on an overnight index given a floating day counter now pay their index's rate over their own day count fraction |
| #424 | `ql/cashflows/{overnightindexedcoupon.{hpp,cpp},overnightindexedcouponpricer.cpp,blackovernightindexedcouponpricer.cpp}` | Under the observation shift with a lookback, an overnight coupon's rate is its fixings' growth annualised over the periods they are for, the observation period on an index fixing on the day it applies, and an accrued amount counts the fixings of the days accrued, where the rate was annualised over the accrual period and an accrued amount ran ahead of the accrual; curves bootstrapped from `OISRateHelper`s with a lookback and the shift move, by up to 4.49 bp on `OvernightIndexedSwapTests`' €STR quotes |
| #434 | `ql/cashflows/overnightindexedcouponpricer.cpp` | An averaged overnight coupon forecasts the period that contains the date only up to the date, as its known fixings are counted, where an accrued amount at a date that isn't a value date, and the rate of a coupon whose accrual end isn't a fixing day, counted the forecast up to the next value date; at an interest date nothing changes |
| #438 | `ql/cashflows/blackovernightindexedcouponpricer.cpp` | The Black overnight pricers' daily caps and floors take the fixings as the coupon's own rate takes them, where they accrued the last fixing past an accrual end that isn't a fixing day, the option part an eighth over on a coupon to Friday 25 December 2026 capped daily; the suite's 649 cap and floor rates come out the same, bitwise |
| #444 | `ql/cashflows/blackovernightindexedcouponpricer.cpp` | With a lookback and no observation shift, the Black compounding pricer's daily caps and floors accrue the fixings between the interest dates, and with a lockout it, and on an index fixing a day or more before the day it applies the Black averaging pricer, annualise over the accrual period, where they followed the value dates |
| #423 | `ql/cashflows/{overnightindexedcoupon.{hpp,cpp},overnightindexedcouponpricer.cpp,blackovernightindexedcouponpricer.cpp}` | An overnight coupon's rate is worked out over its rate computation period, as an `OvernightLeg` gives a coupon fixed in advance or over a last recent period, where both priced as though in arrears over their accrual periods; without the observation shift, a coupon starting on a day that isn't a fixing day accrues from its start at the fixing of the fixing day before it, which it now needs; a rate computation period that doesn't end after it starts, or ends after the accrual end, is refused |
| #426 | `ql/cashflows/overnightindexedcouponpricer.cpp` | A compounded overnight coupon with a lockout accrues as it would without one until a locked-out fixing is due, where an accrued amount before its lockout ended threw "negative time" on a forwarding curve starting today, or counted the interest up to the next fixing day at a weekend or a holiday; no coupon's rate moves |
| #433 | `ql/cashflows/overnightindexedcouponpricer.cpp` | With telescopic value dates, a compounded overnight coupon's accrued amount between the stubs is the dense coupon's, where it took the front stub's last forecast past that stub: short without the observation shift, and under it high at first and, over a long period, short later; no coupon's rate moves |
| #431 | `ql/cashflows/blackovernightindexedcouponpricer.cpp` | The Black overnight pricers' daily caps and floors report the volatility their standard deviation was taken at where no time is left from the volatility's reference date to the coupon's last fixing date, where their effective volatility was infinite, or NaN; no rate moves |
| #449 | `ql/cashflows/blackovernightindexedcouponpricer.cpp` | A cap or floor on an overnight coupon's rate on the Black pricers reports the volatility its standard deviation was taken at where the volatility's reference date is the coupon's last fixing date, where its effective volatility was NaN, and is refused with a message naming both dates where the reference date is after it, where it threw; no rate moves |
| #443 | `ql/cashflows/{overnightindexedcoupon.{hpp,cpp},overnightindexedcouponpricer.{hpp,cpp}}` | The arithmetic overnight pricer without its approximation, and so the Black averaging pricer, forecasts a coupon with telescopic value dates day by day on its dense dates, built on first use, where every day between the stubs took the first one's forecast; `OvernightIndexedCoupon` grows from 464 to 488 bytes |
| #445 | `ql/cashflows/{overnightindexedcoupon.hpp,overnightindexedcouponpricer.cpp}` | The split of a compounded overnight coupon's rate whose spread is compounded daily, `effectiveIndexFixing()` and `effectiveSpread()`, is annualised over the rate's period, where it took the value dates' span; the rate doesn't move |
| #447 | `ql/cashflows/{overnightindexedcoupon.{hpp,cpp},overnightindexedcouponpricer.cpp,blackovernightindexedcouponpricer.cpp}` | An overnight coupon with telescopic value dates is priced on its dense dates once the fixing of the period between its stubs is due, where the pricers took that one fixing for the whole period |
| #450 | `ql/cashflows/overnightindexedcoupon.{hpp,cpp}` | `CappedFlooredOvernightIndexedCoupon::setPricer` gives the underlying the pricer too, as `CappedFlooredCoupon::setPricer` does |
| #452 | `ql/cashflows/{blackovernightindexedcouponpricer.cpp,overnightindexedcoupon.hpp}` | The Black overnight pricers' caps and floors on each day's rate take the days still to fix at the rate the swaplet's forecasts of them compound, or add up, to over their periods, on the coupon's dense dates, so a cap or floor certain to bind pays its strike; they took the curve's continuously compounded average, which the compounding pricer compounded by calendar day, and were 2.17e-7 to 1.191e-5 over on #452's coupons |
| #396 | `ql/instruments/asianoption.cpp` | A geometric `DiscreteAveragingAsianOption` refuses a running product of past fixings that isn't a normal double, where the engines priced it at inf, NaN or a wrong number |
| #309 | `ql/experimental/credit/saddlepointlossmodel.hpp` | Given the factor, where the names that might default lose alike, the saddle-point model takes its tail from the number of defaults, so its shortfall and expected tranche losses on such pools are exact but for rounding, where they were off by up to 12 % (#462, #463 and #465 stay open) |
| #464 | `ql/experimental/credit/saddlepointlossmodel.hpp` | The saddle-point model's percentile is the tranche where 1 - p lies inside a jump of the tail a double below the detachment, where it threw "root not bracketed" |
| #211 | `ql/experimental/barrieroption/vannavolgabarrierengine.{hpp,cpp}`, `ql/experimental/barrieroption/vannavolgadoublebarrierengine.hpp` | The Vanna/Volga barrier engines time their smile adjustment to the exercise date, as the barrier option is, where they took it to the quotes' maturity, read on each curve's day counter, and their prices moved with the quotes' maturity by up to 3.5e-2; an option on its exercise date is refused (#471), and the inner engines read each structure on its own day counter since #468 and #469 |
| #292 | `ql/pricingengines/vanilla/discretizedvanillaoption.cpp`, `ql/pricingengines/barrier/discretizedbarrieroption.cpp`, `ql/experimental/barrieroption/discretizeddoublebarrieroption.cpp` | The binomial barrier engines count a European payoff's jump in proportion to where it falls among the nodes, where a digital's value swung with where the number of steps put the nodes, by up to 0.95 on an asset-or-nothing call; next to a knock-out barrier some values were worse, until #473's fix: a cash-or-nothing worth 0 came out at up to 0.048 at about 100 steps, and a no-touch moved by as much |
| #323 | `ql/experimental/credit/lossdistribution.cpp` | Hull and White's bucketing lands a loss below its maximum in its top bucket, where every loss there left the grid and counted as one at the maximum, so in the inhomogeneous pool model a tranche whose detachment such losses fall just below no longer comes out high (2.8e-5 at 200 buckets on twelve names); the bucketing's own error, mostly at the attachment, stays (#475), and the experimental `CDO`'s figures move by up to 9.6e-4 of their value, some further from it (#476) |
| #331 | `ql/experimental/credit/basket.{hpp,cpp}`, `ql/experimental/credit/{defaultprobabilitylatentmodel,spotlosslatentmodel}.hpp`, `ql/experimental/credit/{integralcdoengine,integralntdengine,midpointcdoengine}.cpp` | The CDO and nth-to-default engines count each name from its own default curve's date, with no hazard before it, where they took every statistic on the latest of the curves' dates (#275), so on curves that start on different dates the defaults of the names on earlier curves before it paid no protection (a first to default's was 1.2e-2 low on `RandomDefaultLM` with half the names' curves 30 days later); a model statistic at a date before a name's curve's date, which threw, gives what it would with no hazard before that date: 0 for the name's probability of default and expected losses |
| #335 | `ql/experimental/credit/{integralcdoengine,integralntdengine}.cpp` | `IntegralCDOEngine` and `IntegralNtdEngine` count each step's defaults as at its middle in time, where they took them at its end, so at steps of three months the protection was 0.6 % low and an nth to default's premium accrued on a default nearly twice its value; `IntegralCDOEngine` pays each coupon's premium on the notional left at its accrual end, as `MidPointCDOEngine` does, where each step paid on the notional left at its end, so its premium moved with the step, by about 2 % from steps of three months to a day (#483 records the term both leave out, #484 the nth to default's claim date) |
| #373 | `ql/pricingengines/vanilla/exponentialfittinghestonengine.cpp` | `ExponentialFittingHestonEngine`'s default, with no scaling given and alpha -0.5, takes AngledContour where `optimalControlVariate` takes AsymptoticChF and c_inf times AngledContour's scaling is at least 0.05, where it took AsymptoticChF on a rule fitted at a scaling of 1 and came out up to 4.0e-4 off on a spot of 100 (#486 records the rows below the bound, #487 the alpha, #488 AngledContour's own fit) |
| #378 | `ql/pricingengines/vanilla/{analytichestonengine,batesengine,analytichestonhullwhiteengine,analytich1hwengine}.{hpp,cpp}` | The four Bates engines' defaults take AndersenPiterbarg and `AnalyticHestonHullWhiteEngine`'s takes AngledContour, through the add-on terms' complex form, `AnalyticHestonEngine::complexAddOnTerm`, where they took Gatheral's form on 144 nodes, which, where moments of order just above 1 explode within the option's life, put the Bates engines up to 0.97 off and the Hull-White one 0.89 off, and with up-jumps of mean 0.9, whose moments explode from order 1.11, the Bates engines up to 4.8 off; a class derived from them that overrides `addOnTerm` alone is refused by its default (#490 records the rows where the defaults are further off than Gatheral's form, #491 the relative-tolerance constructors, #492 `AnalyticH1HWEngine`) |
| #387 | `ql/methods/finitedifferences/utilities/hestonrndcalculator.{hpp,cpp}`, `ql/pricingengines/vanilla/analyticpdfhestonengine.{hpp,cpp}` | `AnalyticPDFHestonEngine` prices on the density and tails of log(S_T / F_T), inverted from Heston's characteristic function by the new `detail::HestonLogMoneynessDistribution`, over that distribution's own range, split where its mass ends near rho = -1 or 1, where it integrated Dragulescu and Yakovenko's density over a lognormal's range centred 2 (r - q) t below log F: ten-year calls were 1.25e-2 low at kappa 1 and 1.97 low at kappa 0.01, small sigma threw or was up to 96 off (#386), strong correlation up to 8.34 off, and an option expiring today was 0; `HestonRNDCalculator::pdf` returns the new density. Options needing more than the default order of 10,000 are refused, saying so, and 90 the parent priced within 1e-6 are refused at every order, 53 of them worth more than 1e-6, all at rho = -1 or 1 (#497-#502 record what's left) |
| #496 | `ql/methods/finitedifferences/utilities/hestonrndcalculator.{hpp,cpp}` | `HestonRNDCalculator::cdf`, and so `invcdf` and `AnalyticPDFHestonEngine::cdf`, take the tails of the log-moneyness distribution #387 added, where they took Dragulescu and Yakovenko's integral over Gatheral's form: 3.8e-6 off at the defaults at kappa 0.01, 0.14 off at rho = -1 or 1, cancelling as sigma goes to 0 (#386), and wrong or throwing where the expected integrated variance is 0. On 8,064 points it is off by more than 1e-6 on 28, where the parent was on 574, by up to 0.252, and it refuses 1,032, mostly at \|rho\| = 1, where the parent returned a value at 265 (#497, #498) |
| #473 | `ql/pricingengines/vanilla/discretizedvanillaoption.cpp`, `ql/pricingengines/barrier/discretizedbarrieroption.cpp`, `ql/experimental/barrieroption/discretizeddoublebarrieroption.cpp` | The binomial knock-outs' cells stop at the barrier, and the one next to it weighs each point by its distance to the barrier: a cash-or-nothing worth 0, which #292's averaging priced at up to 0.048 at about 100 steps, prices at 0, a no-touch struck at its barrier prices as one struck far past it, and a call struck at 119.5 under 120 is within 1.4e-5 where no node lies on the barrier, from 0.0046 (#507 and #514 stay open) |
| #472 | `ql/methods/lattices/bsmlattice.hpp`, `ql/pricingengines/vanilla/binomialengine.hpp`, `ql/pricingengines/barrier/binomialbarrierengine.hpp`, `ql/experimental/barrieroption/binomialdoublebarrierengine.hpp`, `ql/pricingengines/bond/binomialconvertibleengine.hpp` | The binomial engines on Leisen-Reimer and Joshi trees price an even number of steps as one more, the number the tree is built for, where the lattice took one step fewer than the tree: an at-the-money call at 1,000 steps from 0.0093 off to 3.8e-7 (Leisen-Reimer) and 8.6e-12 (Joshi); a lattice refuses a tree built for another number of steps |
| #458 | `ql/pricingengines/asian/mc_discr_arith_av_price_heston.hpp`, `ql/pricingengines/forward/mcforwardeuropeanhestonengine.hpp`, `ql/pricingengines/forward/mcforwardeuropeanbsengine.hpp` | `withControlVariate()` and `withBrownianBridge()` on the three Monte Carlo builders that defaulted their argument to false turn the feature on, as on every other builder (#509 stays open) |
| #511 | `ql/pricingengines/barrier/discretizedbarrieroption.{hpp,cpp}`, `ql/experimental/barrieroption/discretizeddoublebarrieroption.{hpp,cpp}` | An American knock-out on the binomial barrier lattices is exercised as it reaches its barrier where that pays more than the rebate, and at a first exercise time after today a knocked-out node holds the mean of the two: an up-and-out call struck at 100 at 110 from up to 0.29 and 0.57 below its value on the plain and Derman-Kani lattices to within 0.091 and 0.010, and a double knock-out call struck at 100 inside 90 and 110 from 0.17 and 0.67 to within 0.081 and 0.011 (#512, #513 and #514 stay open) |
| #506 | `ql/experimental/barrieroption/{binomialdoublebarrierengine.hpp,discretizeddoublebarrieroption.cpp}` | `BinomialDoubleBarrierEngine<T>` prices on Derman and Kani's lattice by default, which now prices KIKO and KOKI options where it threw: a double knock-out call struck at 100 inside 80 and 120 from up to 0.1356 above its value to within 0.0173 on every binomial tree; code built against the old header keeps the plain lattice until it is rebuilt (#507 and #514 stay open) |
| #468, #469 | `ql/pricingengines/riskfreeclock.{hpp,cpp}` (new), `ql/pricingengines/barrier/{analyticbarrierengine,analyticdoublebarrierengine,analyticsoftbarrierengine}.cpp`, `ql/pricingengines/barrier/analyticpartialtimebarrieroptionengine.{hpp,cpp}`, `ql/experimental/barrieroption/{suowangdoublebarrierengine.cpp,vannavolgabarrierengine.hpp,vannavolgadoublebarrierengine.hpp}`, `ql/pricingengines/lookback/analyticcontinuous{fixed,floating,partialfixed,partialfloating}lookback.cpp`, `ql/pricingengines/exotic/{analyticcomplexchooserengine,analyticholderextensibleoptionengine}.{hpp,cpp}`, `ql/pricingengines/asian/continuousarithmeticasianlevyengine.cpp`, `ql/pricingengines/vanilla/{qdplusamericanengine,cashdividendeuropeanengine}.cpp` | Fifteen analytic engines on a `GeneralizedBlackScholesProcess` read the dividend curve and the volatility where their own day counters put each date, so where those are proportional, as Actual360 and Actual365Fixed are, an option's price depends on how its curves count days only through their discount factors: on curves that discount alike on Actual360 or Actual365Fixed, prices up to 2.2e-2 apart, relatively, agree to 2.2e-14, and a double knock-out the spot can't leave is the European option, where it was up to 0.063 off |
| #519, #523 | `ql/pricingengines/barrier/{analyticdoublebarrierbinaryengine,analytictwoassetbarrierengine}.cpp`, `ql/pricingengines/exotic/analyticcompoundoptionengine.{hpp,cpp}`, `ql/pricingengines/exotic/{analyticsimplechooserengine,analytictwoassetcorrelationengine}.cpp`, `ql/pricingengines/asian/{analytic_cont_geom_av_price,analytic_discr_geom_av_price}.cpp`, `ql/pricingengines/vanilla/analyticdividendeuropeanengine.cpp`, `ql/pricingengines/forward/replicatingvarianceswapengine.hpp`, `ql/experimental/barrieroption/perturbativebarrieroptionengine.{hpp,cpp}`, `ql/experimental/exoticoptions/continuousarithmeticasianvecerengine.cpp`, `ql/experimental/variancegamma/fftvanillaengine.cpp` | Ten more analytic engines on a `GeneralizedBlackScholesProcess` read the dividend curve and the volatility where their own day counters put each date, and `AnalyticDividendEuropeanEngine`'s theta is per year of the volatility's day counter, so where those are proportional, as Actual360 and Actual365Fixed are, a result depends on how the curves count days only through their discount factors: results up to 2.3e-2 apart, relatively, agree to 4.9e-15. The variance swap's fair variance is per year of the volatility's day counter, and the simple chooser prices curves that count days otherwise and a zero volatility |
| #526 | `ql/pricingengines/barrier/analyticpartialtimebarrieroptionengine.{hpp,cpp}`, `ql/pricingengines/lookback/analyticcontinuouspartial{fixed,floating}lookback.cpp` | The partial-time barrier and both partial lookbacks run on the volatility's clock, so where its day counter isn't proportional to the curves', as Thirty360 isn't to Actual365Fixed, the variances to the cover date and to the exercise, and the correlation between the underlying at the two, are the volatility's: with no rates each option has one price whatever the curves' day counters, where the partial-time barrier's had been up to 5.9e-2 apart, relatively |
| #527 | `ql/pricingengines/exotic/analyticcompoundoptionengine.{hpp,cpp}` | The compound option prices on curves and volatilities that aren't flat, from each curve's discount factors and the total variances to the two expiries, where on a volatility rising from 15 % to 25 % between the expiries it had been up to 1.05 off on a spot of 100, and takes the limit at zero volatility, where its gamma, and with a put daughter its vega and theta, had been NaN |
| #529, #530 | `ql/pricingengines/barrier/analyticpartialtimebarrieroptionengine.{hpp,cpp}` | The partial-time barrier prices on curves and volatilities that aren't flat, from each curve's discount factors and the volatility's variances at the cover date and the exercise, where on a volatility rising at the cover date it had been up to 1.15 off, relatively, and on a falling one below zero; exact where the forward rates and the forward volatility are flat over the watched window, and an approximation where they change inside it (#532) |
| #529, #530 | `ql/pricingengines/lookback/analyticcontinuouspartial{fixed,floating}lookback.{hpp,cpp}` | The partial lookbacks price on curves and volatilities that aren't flat, from each curve's discount factors and the volatility's variances at the first date and the exercise, where on five such markets they had been up to 3.6 off on a spot of 100; exact where the forward rates and the forward volatility are flat over the lookback period, and an approximation where they change inside it (#532); and a fixed lookback's call struck at 0, and both engines at no volatility or when exercised today, are no longer NaN (#516 stays open for the lookbacks over the whole life) |
| #520 | `ql/processes/{blackscholesprocess,stochasticprocessarray}.{hpp,cpp}`, `ql/pricingengines/vanilla/binomialengine.hpp`, `ql/pricingengines/barrier/binomialbarrierengine.hpp`, `ql/experimental/barrieroption/binomialdoublebarrierengine.hpp`, `ql/pricingengines/bond/binomialconvertibleengine.hpp` | The trees and the Monte Carlo paths on a `GeneralizedBlackScholesProcess` read the dividend curve and the volatility at their own times of each date, so where those count days otherwise than the risk-free curve, as Actual360 and Actual365Fixed do, a price depends on how the curves count days only through their discount factors: the binomial and Monte Carlo engines' prices, up to 1.6 % apart, agree to 8.7e-12 |
| #486 | `ql/pricingengines/vanilla/{analytichestonengine,exponentialfittinghestonengine}.{hpp,cpp}` | `ExponentialFittingHestonEngine` with AsymptoticChF and no scaling given checks its price against AsymptoticChF's control variate corrected so that the integrand has no singularity where its denominator vanishes, integrated at scalings of 1 and 2/3: it keeps its price where the corrected one at 1 is within 1e-9 times the spot of it and of the corrected one at 2/3, takes the corrected price where only the two corrected prices agree, and falls back to `AnalyticHestonEngine` on exp-sinh, with AngledContour and then OptimalCV, where they don't. Calls on a spot of 100 that were up to 1.6e-4 off with the default below #373's bound, and up to 4.6e-4 with an explicit AsymptoticChF, are within 2.1e-7 on six samples (#547 records the rows at rho = -1 and 1 where both fallbacks throw) |
| #520 | `ql/methods/finitedifferences/operators/{fdmblackscholesop,fdmblackscholesfwdop,fdm2dblackscholesop,fdmcirop}.{hpp,cpp}`, `ql/methods/finitedifferences/meshers/{fdmblackscholesmesher,fdmblackscholesmultistrikemesher}.cpp`, `ql/methods/finitedifferences/utilities/{escroweddividendadjustment,fdmshoutloginnervaluecalculator}.{hpp,cpp}`, the finite-difference engines in `ql/pricingengines/{asian,basket,vanilla}/`, `ql/processes/blackscholesprocess.{hpp,cpp}` | The finite-difference engines on a `GeneralizedBlackScholesProcess` read the dividend curve and the volatility between their own times of each step's dates, through the process's maps, so they price an option alike on curves that discount alike, however those curves count days: up to 0.93 % apart on curves on Actual365Fixed and Actual360, they agree to what a grid on Actual360's time rounds to, and to 3.5e-15 where only the dividend curve's day counter differs (#542 to #545 record what's left nearby) |
| #384 | `ql/pricingengines/asian/analytic_discr_geom_av_price_heston.{hpp,cpp}` | `AnalyticDiscreteGeometricAveragePriceAsianHestonEngine` forms its exponent without the published terms in 1/sigma^2, which grew and cancelled as the volatility of variance fell: on #385's market calls that were up to 0.151 off Black-Scholes's limit at sigma 1e-7 are within 4.7e-7, and the Monte Carlo arithmetic engine's control variate prices at small sigma as at ordinary ones (#553 and #552 record what's left) |
| #525 | `ql/pricingengines/exotic/analytictwoassetcorrelationengine.{hpp,cpp}` | `AnalyticTwoAssetCorrelationEngine` reads the second asset's volatility at the second asset's strike, X2, where it read the first's, X1: on a skew of 10 points per 100 in the strike, options struck apart priced 3.3 % to 29 % off the formula at zero correlation, and are within 5.3e-15 of it |
| #524 | `ql/pricingengines/greeks.{hpp,cpp}`, `ql/pricingengines/asian/analytic_discr_geom_av_price.cpp`, `ql/pricingengines/vanilla/binomialengine.hpp` | `blackScholesTheta` has an overload taking the expiry, which takes the rates and the local variance per year of the volatility's day counter, as `AnalyticEuropeanEngine`'s theta is; the discrete geometric Asian engine and the binomial vanilla engines call it, so their theta no longer depends on how the curves count days, where it was up to 1.4 % apart (2.3 % at zero volatility) (#550 records the finite-difference engines' and the binomial barrier engines') |
| #518 | `ql/pricingengines/riskfreeclock.{hpp,cpp}`, `ql/pricingengines/greeks.cpp` and 30 engine files | The analytic engines, the trees and `blackScholesTheta`'s expiry overload read a dividend curve or a volatility from its own reference date, with none of it before, as `AnalyticEuropeanEngine` does: where one started after the risk-free curve they priced up to 1.3e-2 apart and refused options exercised before it, and where it starts before, as beside a risk-free curve built with settlement days, they now count what it ran before the risk-free curve's reference date (#554 to #559 record what's left) |

### New in this fork

These are classes added by the fork that do not exist upstream. All
ship with regression tests, full build-system integration, and
AGPL-3.0+ file headers. Each module's header carries a `\warning MVP
scope` block listing what is explicitly out of scope for the first
cut.

- **`FallbackIborIndex`** (`ql/indexes/fallbackiborindex.hpp`) — ISDA
  2020 IBOR Fallbacks Protocol wrapper. Pre-cessation: delegates
  fixings to the wrapped legacy IBOR index. Post-cessation: compounds
  the replacement RFR (e.g. SOFR for USD LIBOR) over the legacy tenor
  using the RFR's discount curve, plus a fixed spread adjustment.
  Regression test in `test-suite/indexes.cpp`.

- **`CurveBucketer`** (`ql/risk/curvebucketer.hpp`) — tenor-bucketed
  sensitivities for curves built from `SimpleQuote` handles.
  `bucketedDelta()` and `bucketedGamma()` centered-difference each
  quote one at a time through the observer chain; `parallelDelta()`
  gives the sum-of-shocks as a sanity check. RAII-guarded quote
  restore so an exception inside the pricing engine can't leave stale
  state. MVP: tenor (1D) only, no cross-gamma, no vol-surface (2D)
  bucketing yet. Primitive for future FRTB / SIMM sensitivities.

- **`AutocallableNote` + `MCAutocallableNoteEngine`**
  (`ql/instruments/autocallablenote.hpp`,
  `ql/pricingengines/autocallable/mcautocallablenoteengine.hpp`) —
  single-underlying step-down autocallable with fixed coupons and a
  European-style maturity protection barrier, priced by Monte Carlo
  on a Black-Scholes process. MVP: one underlying, one MC engine; no
  worst-of / best-of, no memory coupons, no stochastic-vol engine yet.

- **`XvaCalculator`** (`ql/risk/xvacalculator.hpp`) — exposure-driven
  XVA adjustment layer (CVA/DVA/FVA/KVA/MVA) for any instrument whose
  EPE/ENE profile the caller can produce. Designed to plug on top of
  `CurveBucketer` (bump-and-reprice exposures) or an MC forward-
  valuation framework, without committing the fork to one exposure-
  simulation architecture. MVP: no wrong-way risk, no collateral
  thresholds or netting aggregation, MVA needs a user-supplied IM
  profile.

- **`aad.hpp` + `QL_ENABLE_AAD`** (`ql/math/aad.hpp`) — opt-in reverse-
  mode AAD via [CoDi-Pack](https://github.com/SciCompKL/CoDiPack).
  Configure with `-DQL_ENABLE_AAD=ON`; CoDi-Pack is auto-fetched by
  CMake if no installed copy is found. Exposes `AADReal` (=
  `codi::RealReverse`) and a single tested utility `aadDerivative(f, x)`
  that computes df/dx via the CoDi tape. MVP: scalar wrapper only; a
  full retrofit of the QuantLib pricing stack to AAD types is a
  multi-week follow-up. Default build does not depend on CoDi-Pack.

- **`CsvQuoteLoader`** (`ql/marketdata/csvquoteloader.hpp`) — minimum
  viable market-data snapshot loader. Reads a two-column
  `id,value` CSV into a `std::map<std::string,
  ext::shared_ptr<SimpleQuote>>` that plugs directly into the
  existing `RateHelper` pipeline. Supports comments, blank lines, and
  an optional header row.

- **`JsonQuoteLoader`** (`ql/marketdata/jsonquoteloader.hpp`) — JSON
  companion to `CsvQuoteLoader`. Auto-detects two schemas: a flat
  `{"id": value, …}` object and a `{"quotes": [{"id": …, "value": …}]}`
  array. Gated on CMake option **`QL_ENABLE_JSON_MARKETDATA`**
  (default `ON`) which either picks up an installed nlohmann/json or
  pulls v3.12.0 via `FetchContent`. When the flag is off, the header
  still compiles and the loader throws a clear message pointing at
  the flag. Follow-ups: Arrow/Parquet, multi-column quotes (bid/ask/
  mid + timestamps), streaming loaders, vendor formats.

- **`blackFormulaT<T>`** (`ql/pricingengines/blackformulatemplate.hpp`)
  — engine-level AAD proof-of-concept. A scalar-templated Black-1976
  call/put formula that instantiates with `T=Real` to match the
  existing `blackFormula()` at machine precision, or with
  `T=AADReal` to propagate derivatives through the CoDi-Pack tape.
  First file in the fork demonstrating the template-parameterise-Real
  pattern; generalising to BlackCalculator, `AnalyticEuropeanEngine`,
  and the process/curve hierarchy is an explicit follow-up.

- **`FrtbSaGirrDelta`** (`ql/risk/frtbsagirr.hpp`) — first regulatory
  calculator, sitting on top of `CurveBucketer`. Computes the BCBS
  d457 FRTB-SA General-Interest-Rate-Risk delta bucket charge
  `K_b = sqrt(sum_i WS_i² + 2·sum_{i<j} ρ_{ij}·WS_i·WS_j)` with the
  standard intra-bucket correlation `max(exp(−θ|dT|/min(T_i,T_j)),
  φ_floor)`. Risk weights, θ, and φ_floor are caller-supplied so
  users can match their jurisdiction's current BCBS / CRR / PRA
  guidance. Single bucket, delta only; vega / curvature / other risk
  classes / cross-bucket aggregation are follow-ups.

### Verified on this fork

The three case counts are from CI's full run 41806352468 on 2026-11-04, with no failures, and the names in parentheses are that run's jobs. They grow as tests are added, so CI's latest run has the current figure for the first, in its CMake release job. Since 2026-11-23 the `tsan` job runs only the test cases that start threads, so no CI job runs the whole suite built with Clang. CI no longer builds the third preset (since 2026-11-21); its non-default job stacks the same flags through autotools.

- **GCC 15.2.1 + C++23 + Boost 1.83** (`linux / Default`): 1,331 cases
- **Clang 22.1.8 + C++23 + Boost 1.83** (the `tsan` job, CI's only Clang build, with sessions and the thread-safe observer on; it ran the whole suite until 2026-11-23): 1,333 cases
- **`linux-ci-build-with-nonstandard-options` preset** (`cmake-linux-with-options`: sessions on, thread-safe observer on, `QL_FASTER_LAZY_OBJECTS=OFF`, `QL_THROW_IN_CYCLES=ON`, high-res date on, indexed coupons, warnings-as-errors): 1,337 cases
- **`QL_ENABLE_AAD=ON`** (GCC 15.2.1, CoDi-Pack v2.2.0 auto-fetched): `AadTests/*` pass end-to-end. That run used v2.2.0. The pin moved to v3.1.0 in `d742765be`, and no build with AAD on has been verified since; no CI job builds one.

CI runs on four self-hosted runners on one machine, which take a run's
jobs as each comes free. Every pull request and every push to master
runs three workflows, eight jobs in all, each with a time limit:
*Format Check* (clang-format and actionlint); *Build & Test* (the CMake
release build with its tests, an install smoke test and the benchmark;
one autotools build with the non-default `QL_*` flags stacked; the
autotools Unity build, compiled but not run; and the file-list,
standalone-header and doxygen checks); and *Sanitizers* (ASan, UBSan,
and TSan on the test cases that start threads). A test case that skips
fails its job, except the four that can't hold under indexed coupons
and, in the TSan job, the cases its filter leaves out. *Coverage* runs
on pushes to master, for Coveralls, and markdown-only commits run
nothing. Test times and the benchmark's throughput are checked only by
hand (`gh workflow run benchmark.yml --ref <branch>`): they compare
absolute wall-clock time against fixed limits, and the runners share
the machine with each other and with other repositories' runners.

### Language bindings

**There are currently no language bindings for this fork.** They lived in
a sibling repository, `dudleylane/QuantLib-SWIG`, which was deleted on
2026-08-15.

That repository held a `SWIG/dudleylane_fork.i` scaffold with full Python
bindings for `CsvQuoteLoader` and TODO markers for the remaining
fork-specific classes: `FallbackIborIndex`, `CurveBucketer`,
`XvaCalculator`, `AutocallableNote` + `MCAutocallableNoteEngine`,
`FrtbSaGirrDelta`, `JsonQuoteLoader`, `blackFormulaT` and the `aad.hpp`
helpers, plus include-path adjustments for the promoted no-arb SABR,
Heston Asian control variate and CDS option.

Reviving that work means either a new bindings repository or moving it
into this one. See *Sibling repositories* in `FORK_CHANGES.md` for what
was preserved from the deleted repository and where.

## Build, test, run

The compiler floor is GCC 15.2.1. On RHEL/CentOS Stream 10, whose
default `g++` is GCC 14, configuration stops with "QuantLib requires
GCC 15.2.1 or higher", under CMake and autotools alike, unless
gcc-toolset-15 comes first on the path. CI sets it the same way:

```bash
export PATH=/opt/rh/gcc-toolset-15/root/usr/bin:$PATH
export LD_LIBRARY_PATH=/opt/rh/gcc-toolset-15/root/usr/lib64
export CC=/opt/rh/gcc-toolset-15/root/usr/bin/gcc
export CXX=/opt/rh/gcc-toolset-15/root/usr/bin/g++

cmake --preset linux-gcc-ninja-release
cmake --build build/linux-gcc-ninja-release -j
./build/linux-gcc-ninja-release/test-suite/quantlib-test-suite --log_level=message
```

The test suite is a single Boost.Test binary. Select a suite or a case
with `--run_test`. QuantLib's own speed flags go after `--`:

```bash
T=./build/linux-gcc-ninja-release/test-suite/quantlib-test-suite
$T --list_content                                        # every suite and case
$T --run_test=QuantLibTests/CurveBucketerTests           # one suite
$T --run_test=QuantLibTests/CurveBucketerTests/testBucketedDeltaSign
$T --log_level=message -- --faster                       # skip cases tagged Slow or Fast
```

The `linux-ci-build-with-nonstandard-options` preset builds the stacked
non-default configuration that CI tests. It turns on sessions,
thread-safe observers, high-resolution dates and indexed coupons, among
others. The autotools build (`./autogen.sh && ./configure && make`) is
supported too, and most CI jobs use it. `CONTRIBUTING.md` has the checks
to run before pushing.

## Issues and questions

- **Fork-specific issues, PRs, and discussions:** <https://github.com/dudleylane/QuantLib/issues>
- **Upstream general questions / the wider QuantLib community:** [quantlib-users mailing list](https://www.quantlib.org/mailinglists.shtml) — maintained by the upstream project, not this fork.
- **Upstream bugs / patches:** report to [lballabio/QuantLib/issues](https://github.com/lballabio/QuantLib/issues). A fix merged there does not reach this fork, which does not track upstream, so if the bug affects the fork too, open an issue here as well.

## License

This fork applies a **dual-license** arrangement. The combined work is
distributed under the more restrictive of the two.

- **`LICENSE`** — GNU Affero General Public License v3.0 or later
  (AGPL-3.0+). Governs the *combined distribution* of this repository and
  any *new* files introduced in the fork. This is the license GitHub
  classifies the repository under. Full text: [LICENSE](./LICENSE).
- **`LICENSE.TXT`** — BSD-3-Clause. Governs the original upstream QuantLib
  files retained in this fork. Per the BSD-3-Clause redistribution terms,
  the original copyright notice and license text **must** remain with those
  files; this fork has not modified any upstream BSD header. Full text:
  [LICENSE.TXT](./LICENSE.TXT).

### Practical summary

- **If you redistribute this fork** (source or binary, modified or not), your
  distribution is governed by AGPL-3.0+ as the aggregate license.
- **If you offer this fork over a network** (e.g. as a service), the AGPL-3.0+
  network-use clause requires you to make the corresponding source available
  to users of that network service.
- **If you extract individual upstream files** (e.g. copy
  `ql/pricingengines/vanilla/analyticeuropeanengine.cpp` into your own
  project), those files remain under BSD-3-Clause per their file header, and
  BSD terms continue to apply to your use of them in isolation.
- **If you extract files that are new in this fork**, they are AGPL-3.0+
  only. Each one says so in its header, and
  `git grep -l 'new in the dudleylane fork'` lists them.

Upstream copyright holders are not altered by this fork. BSD-3-Clause and
AGPL-3.0 are legally compatible in the BSD → AGPL direction, which is what
this arrangement relies on. For anything at the edge of this policy consult
a lawyer — I am not one.
