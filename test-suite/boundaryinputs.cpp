/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2026 dudleylane

 This file is new in the dudleylane fork of QuantLib and is licensed
 under the GNU Affero General Public License v3.0 or later (AGPL-3.0+).
 See the LICENSE file in the repository root for the full license text.

 This program is distributed in the hope that it will be useful, but WITHOUT
 ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 FOR A PARTICULAR PURPOSE.  See the license for more details.
*/

/*! \file boundaryinputs.cpp
    \brief inputs at the edge of what an engine or a class takes
*/

#include "preconditions.hpp"
#include "toplevelfixture.hpp"
#include "utilities.hpp"
#include <ql/cashflows/capflooredinflationcoupon.hpp>
#include <ql/cashflows/couponpricer.hpp>
#include <ql/cashflows/digitalcmscoupon.hpp>
#include <ql/cashflows/digitaliborcoupon.hpp>
#include <ql/cashflows/fixedratecoupon.hpp>
#include <ql/cashflows/floatingratecoupon.hpp>
#include <ql/cashflows/iborcoupon.hpp>
#include <ql/cashflows/inflationcouponpricer.hpp>
#include <ql/cashflows/lineartsrpricer.hpp>
#include <ql/cashflows/multipleresetscoupon.hpp>
#include <ql/cashflows/rangeaccrual.hpp>
#include <ql/cashflows/simplecashflow.hpp>
#include <ql/currencies/america.hpp>
#include <ql/currencies/europe.hpp>
#include <ql/exercise.hpp>
#include <ql/experimental/basismodels/swaptioncfs.hpp>
#include <ql/experimental/callablebonds/blackcallablebondengine.hpp>
#include <ql/experimental/callablebonds/callablebond.hpp>
#include <ql/experimental/catbonds/catrisk.hpp>
#include <ql/experimental/commodities/commoditycurve.hpp>
#include <ql/experimental/commodities/commoditytype.hpp>
#include <ql/experimental/commodities/paymentterm.hpp>
#include <ql/experimental/commodities/unitofmeasure.hpp>
#include <ql/experimental/coupons/digitalcmsspreadcoupon.hpp>
#include <ql/experimental/coupons/lognormalcmsspreadpricer.hpp>
#include <ql/experimental/credit/basecorrelationstructure.hpp>
#include <ql/experimental/credit/basket.hpp>
#include <ql/experimental/credit/cdo.hpp>
#include <ql/experimental/credit/distribution.hpp>
#include <ql/experimental/credit/integralcdoengine.hpp>
#include <ql/experimental/credit/integralntdengine.hpp>
#include <ql/experimental/credit/lossdistribution.hpp>
#include <ql/experimental/credit/randomdefaultlatentmodel.hpp>
#include <ql/experimental/credit/syntheticcdo.hpp>
#include <ql/experimental/exoticoptions/continuousarithmeticasianvecerengine.hpp>
#include <ql/experimental/finitedifferences/dynprogvppintrinsicvalueengine.hpp>
#include <ql/experimental/finitedifferences/fdextoujumpvanillaengine.hpp>
#include <ql/experimental/finitedifferences/fdmexpextouinnervaluecalculator.hpp>
#include <ql/experimental/finitedifferences/fdornsteinuhlenbeckvanillaengine.hpp>
#include <ql/experimental/finitedifferences/fdsimpleextoustorageengine.hpp>
#include <ql/experimental/math/fireflyalgorithm.hpp>
#include <ql/experimental/math/gaussiancopulapolicy.hpp>
#include <ql/experimental/math/gaussiannoncentralchisquaredpolynomial.hpp>
#include <ql/experimental/math/hybridsimulatedannealingfunctors.hpp>
#include <ql/experimental/math/latentmodel.hpp>
#include <ql/experimental/math/particleswarmoptimization.hpp>
#include <ql/experimental/mcbasket/mcpathbasketengine.hpp>
#include <ql/experimental/mcbasket/pathmultiassetoption.hpp>
#include <ql/experimental/mcbasket/pathpayoff.hpp>
#include <ql/experimental/models/squarerootclvmodel.hpp>
#include <ql/experimental/processes/extendedornsteinuhlenbeckprocess.hpp>
#include <ql/experimental/processes/extouwithjumpsprocess.hpp>
#include <ql/experimental/swaptions/irregularswap.hpp>
#include <ql/experimental/volatility/extendedblackvariancecurve.hpp>
#include <ql/experimental/volatility/extendedblackvariancesurface.hpp>
#include <ql/experimental/volatility/sabrvolsurface.hpp>
#include <ql/experimental/volatility/sviinterpolatedsmilesection.hpp>
#include <ql/indexes/ibor/euribor.hpp>
#include <ql/indexes/inflation/ukrpi.hpp>
#include <ql/indexes/swap/euriborswap.hpp>
#include <ql/instruments/asianoption.hpp>
#include <ql/instruments/assetswap.hpp>
#include <ql/instruments/barrieroption.hpp>
#include <ql/instruments/basketoption.hpp>
#include <ql/instruments/bondforward.hpp>
#include <ql/instruments/bonds/fixedratebond.hpp>
#include <ql/instruments/creditdefaultswap.hpp>
#include <ql/instruments/forwardrateagreement.hpp>
#include <ql/instruments/fxforward.hpp>
#include <ql/instruments/lookbackoption.hpp>
#include <ql/instruments/makevanillaswap.hpp>
#include <ql/instruments/margrabeoption.hpp>
#include <ql/instruments/multiassetoption.hpp>
#include <ql/instruments/multipleresetsswap.hpp>
#include <ql/instruments/oneassetoption.hpp>
#include <ql/instruments/payoffs.hpp>
#include <ql/instruments/swaption.hpp>
#include <ql/instruments/vanillaoption.hpp>
#include <ql/instruments/vanillastorageoption.hpp>
#include <ql/instruments/vanillaswingoption.hpp>
#include <ql/instruments/zerocouponswap.hpp>
#include <ql/legacy/libormarketmodels/lmfixedvolmodel.hpp>
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/math/integrals/discreteintegrals.hpp>
#include <ql/math/integrals/gaussianquadratures.hpp>
#include <ql/math/interpolations/bilinearinterpolation.hpp>
#include <ql/math/linearleastsquaresregression.hpp>
#include <ql/math/matrixutilities/gmres.hpp>
#include <ql/math/matrixutilities/sparsematrix.hpp>
#include <ql/math/matrixutilities/svd.hpp>
#include <ql/math/matrixutilities/tqreigendecomposition.hpp>
#include <ql/math/optimization/constraint.hpp>
#include <ql/math/optimization/method.hpp>
#include <ql/math/optimization/problem.hpp>
#include <ql/math/optimization/simplex.hpp>
#include <ql/math/pascaltriangle.hpp>
#include <ql/math/primenumbers.hpp>
#include <ql/math/randomnumbers/mt19937uniformrng.hpp>
#include <ql/math/randomnumbers/rngtraits.hpp>
#include <ql/math/statistics/histogram.hpp>
#include <ql/math/statistics/sequencestatistics.hpp>
#include <ql/methods/finitedifferences/meshers/uniform1dmesher.hpp>
#include <ql/methods/finitedifferences/operators/fdmlinearoplayout.hpp>
#include <ql/methods/finitedifferences/utilities/localvolrndcalculator.hpp>
#include <ql/methods/lattices/trinomialtree.hpp>
#include <ql/models/equity/gjrgarchmodel.hpp>
#include <ql/models/equity/hestonmodel.hpp>
#include <ql/models/equity/hestonslvmcmodel.hpp>
#include <ql/models/equity/piecewisetimedependenthestonmodel.hpp>
#include <ql/models/marketmodels/browniangenerators/mtbrowniangenerator.hpp>
#include <ql/models/marketmodels/callability/bermudanswaptionexercisevalue.hpp>
#include <ql/models/marketmodels/correlations/expcorrelations.hpp>
#include <ql/models/marketmodels/curvestates/lmmcurvestate.hpp>
#include <ql/models/marketmodels/evolutiondescription.hpp>
#include <ql/models/marketmodels/evolvers/lognormalcmswapratepc.hpp>
#include <ql/models/marketmodels/evolvers/lognormalcotswapratepc.hpp>
#include <ql/models/marketmodels/evolvers/volprocesses/squarerootandersen.hpp>
#include <ql/models/marketmodels/historicalratesanalysis.hpp>
#include <ql/models/marketmodels/models/capletcoterminalperiodic.hpp>
#include <ql/models/marketmodels/models/flatvol.hpp>
#include <ql/models/marketmodels/models/piecewiseconstantabcdvariance.hpp>
#include <ql/models/marketmodels/models/pseudorootfacade.hpp>
#include <ql/models/marketmodels/models/volatilityinterpolationspecifierabcd.hpp>
#include <ql/models/marketmodels/products/multistep/multistepcoinitialswaps.hpp>
#include <ql/models/marketmodels/products/multistep/multistepcoterminalswaps.hpp>
#include <ql/models/marketmodels/products/multistep/multistepcoterminalswaptions.hpp>
#include <ql/models/marketmodels/products/multistep/multistepforwards.hpp>
#include <ql/models/marketmodels/products/multistep/multistepoptionlets.hpp>
#include <ql/models/marketmodels/products/multistep/multistepratchet.hpp>
#include <ql/models/marketmodels/products/multistep/multistepswap.hpp>
#include <ql/models/marketmodels/products/multistep/multisteptarn.hpp>
#include <ql/models/marketmodels/products/onestep/onestepcoinitialswaps.hpp>
#include <ql/models/marketmodels/products/onestep/onestepcoterminalswaps.hpp>
#include <ql/models/marketmodels/products/onestep/onestepforwards.hpp>
#include <ql/models/marketmodels/products/onestep/onestepoptionlets.hpp>
#include <ql/models/shortrate/onefactormodels/gsr.hpp>
#include <ql/models/shortrate/onefactormodels/hullwhite.hpp>
#include <ql/models/shortrate/twofactormodels/g2.hpp>
#include <ql/models/volatility/constantestimator.hpp>
#include <ql/models/volatility/garch.hpp>
#include <ql/models/volatility/garmanklass.hpp>
#include <ql/models/volatility/simplelocalestimator.hpp>
#include <ql/prices.hpp>
#include <ql/pricingengines/asian/analytic_discr_geom_av_price_heston.hpp>
#include <ql/pricingengines/asian/mc_discr_arith_av_price.hpp>
#include <ql/pricingengines/barrier/analyticbinarybarrierengine.hpp>
#include <ql/pricingengines/barrier/fdblackscholesbarrierengine.hpp>
#include <ql/pricingengines/barrier/fdhestonbarrierengine.hpp>
#include <ql/pricingengines/basket/choibasketengine.hpp>
#include <ql/pricingengines/basket/fd2dblackscholesvanillaengine.hpp>
#include <ql/pricingengines/basket/fdndimblackscholesvanillaengine.hpp>
#include <ql/pricingengines/bond/discountingbondengine.hpp>
#include <ql/pricingengines/exotic/everestoption.hpp>
#include <ql/pricingengines/exotic/himalayaoption.hpp>
#include <ql/pricingengines/exotic/pagodaoption.hpp>
#include <ql/pricingengines/forward/discountingfxforwardengine.hpp>
#include <ql/pricingengines/lookback/analyticcontinuouspartialfixedlookback.hpp>
#include <ql/pricingengines/lookback/analyticcontinuouspartialfloatinglookback.hpp>
#include <ql/pricingengines/lookback/mclookbackengine.hpp>
#include <ql/pricingengines/swap/cvaswapengine.hpp>
#include <ql/pricingengines/swap/discountingswapengine.hpp>
#include <ql/pricingengines/swap/treeswapengine.hpp>
#include <ql/pricingengines/swaption/fdg2swaptionengine.hpp>
#include <ql/pricingengines/swaption/fdhullwhiteswaptionengine.hpp>
#include <ql/pricingengines/swaption/gaussian1djamshidianswaptionengine.hpp>
#include <ql/pricingengines/vanilla/analyticcevengine.hpp>
#include <ql/pricingengines/vanilla/analyticdigitalamericanengine.hpp>
#include <ql/pricingengines/vanilla/analyticeuropeanengine.hpp>
#include <ql/pricingengines/vanilla/analyticgjrgarchengine.hpp>
#include <ql/pricingengines/vanilla/analytichestonengine.hpp>
#include <ql/pricingengines/vanilla/exponentialfittinghestonengine.hpp>
#include <ql/pricingengines/vanilla/fdblackscholesvanillaengine.hpp>
#include <ql/pricingengines/vanilla/fdcevvanillaengine.hpp>
#include <ql/pricingengines/vanilla/fdhestonhullwhitevanillaengine.hpp>
#include <ql/pricingengines/vanilla/fdhestonvanillaengine.hpp>
#include <ql/pricingengines/vanilla/fdsabrvanillaengine.hpp>
#include <ql/pricingengines/vanilla/mcamericanengine.hpp>
#include <ql/processes/blackscholesprocess.hpp>
#include <ql/processes/g2process.hpp>
#include <ql/processes/gjrgarchprocess.hpp>
#include <ql/processes/hestonprocess.hpp>
#include <ql/processes/hullwhiteprocess.hpp>
#include <ql/processes/hybridhestonhullwhiteprocess.hpp>
#include <ql/processes/ornsteinuhlenbeckprocess.hpp>
#include <ql/processes/squarerootprocess.hpp>
#include <ql/quotes/deltavolquote.hpp>
#include <ql/quotes/simplequote.hpp>
#include <ql/termstructures/credit/flathazardrate.hpp>
#include <ql/termstructures/inflation/interpolatedyoyinflationcurve.hpp>
#include <ql/termstructures/inflation/seasonality.hpp>
#include <ql/termstructures/volatility/capfloor/capfloortermvolsurface.hpp>
#include <ql/termstructures/volatility/equityfx/andreasenhugelocalvoladapter.hpp>
#include <ql/termstructures/volatility/equityfx/andreasenhugevolatilityadapter.hpp>
#include <ql/termstructures/volatility/equityfx/andreasenhugevolatilityinterpl.hpp>
#include <ql/termstructures/volatility/equityfx/blackconstantvol.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancecurve.hpp>
#include <ql/termstructures/volatility/equityfx/blackvariancesurface.hpp>
#include <ql/termstructures/volatility/equityfx/fixedlocalvolsurface.hpp>
#include <ql/termstructures/volatility/equityfx/gridmodellocalvolsurface.hpp>
#include <ql/termstructures/volatility/equityfx/localconstantvol.hpp>
#include <ql/termstructures/volatility/flatsmilesection.hpp>
#include <ql/termstructures/volatility/inflation/yoyinflationoptionletvolatilitystructure.hpp>
#include <ql/termstructures/volatility/interpolatedsmilesection.hpp>
#include <ql/termstructures/volatility/kahalesmilesection.hpp>
#include <ql/termstructures/volatility/noarbsabrinterpolatedsmilesection.hpp>
#include <ql/termstructures/volatility/optionlet/constantoptionletvol.hpp>
#include <ql/termstructures/volatility/optionlet/strippedoptionlet.hpp>
#include <ql/termstructures/volatility/sabrinterpolatedsmilesection.hpp>
#include <ql/termstructures/volatility/sabrsmilesection.hpp>
#include <ql/termstructures/volatility/swaption/cmsmarket.hpp>
#include <ql/termstructures/volatility/swaption/cmsmarketcalibration.hpp>
#include <ql/termstructures/volatility/swaption/sabrswaptionvolatilitycube.hpp>
#include <ql/termstructures/volatility/swaption/swaptionconstantvol.hpp>
#include <ql/termstructures/volatility/swaption/swaptionvolmatrix.hpp>
#include <ql/termstructures/volatility/zabrinterpolatedsmilesection.hpp>
#include <ql/termstructures/volatility/zabrsmilesection.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/time/calendars/nullcalendar.hpp>
#include <ql/time/calendars/romania.hpp>
#include <ql/time/calendars/target.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/time/daycounters/thirty360.hpp>
#include <ql/time/schedule.hpp>
#include <ql/timegrid.hpp>
#include <ql/timeseries.hpp>
#include <ql/utilities/dataparsers.hpp>
#include <cmath>
#include <complex>
#include <cstring>
#include <functional>
#include <iomanip>
#include <limits>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(BoundaryInputTests)

namespace
{

    // a spot of 100, a risk-free rate of 5 %, a dividend yield of 2 % and a volatility of 20 %, from one day on
    struct EdgeMarket
    {
        Date today;
        DayCounter dayCounter;
        Handle<Quote> spot;
        Handle<YieldTermStructure> riskFree, dividend;
        Handle<BlackVolTermStructure> volatility;

        explicit EdgeMarket(const Date& today = Date(10, November, 2026),
                            const DayCounter& dayCounter = Actual365Fixed(),
                            Integer curvesFrom = 0)
        : today(today), dayCounter(dayCounter), spot(ext::make_shared<SimpleQuote>(100.0)),
          riskFree(flatRate(today + curvesFrom, 0.05, dayCounter)),
          dividend(flatRate(today + curvesFrom, 0.02, dayCounter)),
          volatility(flatVol(today + curvesFrom, 0.20, dayCounter))
        {
            Settings::instance().evaluationDate() = today;
        }

        ext::shared_ptr<GeneralizedBlackScholesProcess> process() const
        {
            return ext::make_shared<BlackScholesMertonProcess>(spot, dividend, riskFree, volatility);
        }

        ext::shared_ptr<HestonModel> heston() const
        {
            return ext::make_shared<HestonModel>(
                ext::make_shared<HestonProcess>(riskFree, dividend, spot, 0.04, 1.0, 0.06, 0.3, -0.5));
        }
    };

    ext::shared_ptr<StrikedTypePayoff> plain(Option::Type type, Real strike)
    {
        return ext::make_shared<PlainVanillaPayoff>(type, strike);
    }

    // an engine that only has results
    template <class Engine>
    class SetResults : public Engine
    {
      public:
        explicit SetResults(const Date& today) : today_(today) {}
        void calculate() const override
        {
            this->results_.value = 5.0;
            this->results_.errorEstimate = 0.5;
            this->results_.valuationDate = today_;
            this->results_.additionalResults["paths"] = Real(1000.0);
        }

      private:
        Date today_;
    };

    // an option on a path that nothing asks for its payoff, with one fixing date
    class OnePathOption : public PathMultiAssetOption
    {
      public:
        explicit OnePathOption(const Date& date) : date_(date) {}

      protected:
        class NoPayoff : public PathPayoff
        {
          public:
            std::string name() const override { return "none"; }
            std::string description() const override { return "none"; }
            void value(const Matrix&,
                       const std::vector<Handle<YieldTermStructure>>&,
                       Array&,
                       Array&,
                       std::vector<Array>&) const override
            {
                QL_FAIL("not to be asked for");
            }
            Size basisSystemDimension() const override { return 0; }
        };
        ext::shared_ptr<PathPayoff> pathPayoff() const override { return ext::make_shared<NoPayoff>(); }
        std::vector<Date> fixingDates() const override { return {date_}; }

      private:
        Date date_;
    };

    // an option's value, or what it says when it has none
    std::string outcome(const Instrument& instrument)
    {
        try
        {
            std::ostringstream value;
            value << std::setprecision(12) << instrument.NPV();
            return value.str();
        }
        catch (const std::exception& e)
        {
            return e.what();
        }
    }

}

BOOST_AUTO_TEST_CASE(testGjrGarchWithNoDaysLeft)
{
    BOOST_TEST_MESSAGE("Testing the GJR-GARCH engine on an option that expires today...");

    const EdgeMarket market;
    Settings::instance().includeReferenceDateEvents() = true;

    const Real omega = 2.0e-6, alpha = 0.024, beta = 0.93, gamma = 0.059, lambda = 0.1, daysPerYear = 365.0;
    const Real above = CumulativeNormalDistribution()(lambda), density = NormalDistribution()(lambda);
    const Real persistence =
        alpha * (1 + lambda * lambda) + beta + gamma * (lambda * density + above + lambda * lambda * above);
    const auto process =
        ext::make_shared<GJRGARCHProcess>(market.riskFree, market.dividend, market.spot, omega / (1 - persistence),
                                          omega, alpha, beta, gamma, lambda, daysPerYear);
    const auto engine = ext::make_shared<AnalyticGJRGARCHEngine>(ext::make_shared<GJRGARCHModel>(process));

    const struct
    {
        Option::Type type;
        Real strike, value;
    } options[] = {{Option::Call, 90.0, 10.0}, {Option::Call, 110.0, 0.0}, {Option::Put, 110.0, 10.0}};
    for (const auto& o : options)
    {
        VanillaOption option(plain(o.type, o.strike), ext::make_shared<EuropeanExercise>(market.today));
        option.setPricingEngine(engine);
        BOOST_CHECK_SMALL(option.NPV() - o.value, 1e-12);
    }
}

BOOST_AUTO_TEST_CASE(testMonteCarloEarlyExerciseWithoutADateToCome)
{
    BOOST_TEST_MESSAGE("Testing early exercise by Monte Carlo without a date to simulate to...");

    const EdgeMarket market;
    Settings::instance().includeReferenceDateEvents() = true;

    VanillaOption option(plain(Option::Put, 110.0),
                         ext::make_shared<BermudanExercise>(std::vector<Date>{market.today}));
    const char* const why = "no exercise date after the process's reference date";
    option.setPricingEngine(
        MakeMCAmericanEngine<PseudoRandom>(market.process()).withSteps(12).withSamples(100).withSeed(42));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage(why));
    option.setPricingEngine(
        MakeMCAmericanEngine<PseudoRandom>(market.process()).withStepsPerYear(12).withSamples(100).withSeed(42));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage(why));
}

BOOST_AUTO_TEST_CASE(testChoiBasketEngineNextToFullCorrelation)
{
    BOOST_TEST_MESSAGE("Testing Choi's basket engine next to a correlation of 1...");

    const EdgeMarket market;
    const std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>> processes(2, market.process());
    const auto exercise = ext::make_shared<EuropeanExercise>(market.today + 365);
    // a call on the difference of two assets that hardly part, and a put on the same, sure to be exercised
    for (const Real apart : {1e-12, 1e-9})
        for (const Option::Type type : {Option::Call, Option::Put})
        {
            Matrix rho(2, 2, 1.0);
            rho[0][1] = rho[1][0] = 1.0 - apart;
            BasketOption option(ext::make_shared<SpreadBasketPayoff>(plain(type, 1.0)), exercise);

            // without a maximum the rule would take more nodes than fit in memory
            option.setPricingEngine(ext::make_shared<ChoiBasketEngine>(processes, rho));
            BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("the integration needs more than"));

            option.setPricingEngine(ext::make_shared<ChoiBasketEngine>(processes, rho, 10.0, 1000));
            const Real certain = type == Option::Call ? 0.0 : market.riskFree->discount(market.today + 365);
            BOOST_CHECK_SMALL(option.NPV() - certain, 1e-3);
        }
}

BOOST_AUTO_TEST_CASE(testPartialFixedLookbackThatStartsAtTheEnd)
{
    BOOST_TEST_MESSAGE("Testing a partial fixed lookback whose lookback starts at its expiry...");

    // over 12 steps a year both the last day and one within half a step of it take the last price alone, so the option
    // is the European one on the same paths
    const EdgeMarket market;
    const Date expiry = market.today + 365;
    const auto exercise = ext::make_shared<EuropeanExercise>(expiry);
    VanillaOption european(plain(Option::Call, 90.0), exercise);
    european.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(market.process()));
    for (const Integer start : {365, 360})
    {
        ContinuousPartialFixedLookbackOption option(market.today + start, plain(Option::Call, 90.0), exercise);
        option.setPricingEngine(
            MakeMCLookbackEngine<ContinuousPartialFixedLookbackOption, PseudoRandom>(market.process())
                .withSteps(12)
                .withSamples(8191)
                .withSeed(42));
        BOOST_CHECK_SMALL(option.NPV() - european.NPV(), 4 * option.errorEstimate());
    }
}

BOOST_AUTO_TEST_CASE(testVecerEngineAtTheEndOfItsMesh)
{
    BOOST_TEST_MESSAGE("Testing Vecer's Asian engine at the end of its mesh...");

    // at no rates a call struck at 0 is worth the spot, and lies on the last node
    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dayCounter = Actual365Fixed();
    const Handle<Quote> spot(ext::make_shared<SimpleQuote>(100.0));
    const Handle<YieldTermStructure> noRate(flatRate(today, 0.0, dayCounter));
    const auto process = ext::make_shared<GeneralizedBlackScholesProcess>(
        spot, noRate, noRate, Handle<BlackVolTermStructure>(flatVol(today, 0.20, dayCounter)));
    ContinuousAveragingAsianOption option(Average::Arithmetic, today, plain(Option::Call, 0.0),
                                          ext::make_shared<EuropeanExercise>(today + 365));
    option.setPricingEngine(ext::make_shared<ContinuousArithmeticAsianVecerEngine>(process, spot, today, 100, 100));
    BOOST_CHECK_SMALL(option.NPV() - 100.0, 1e-6);
}

BOOST_AUTO_TEST_CASE(testFiniteDifferencesBeforeTheRiskFreeCurve)
{
    BOOST_TEST_MESSAGE("Testing finite differences on an option exercised before the risk-free curve starts...");

    const EdgeMarket market;
    const EdgeMarket later(market.today, market.dayCounter, 40);
    const auto exercise = ext::make_shared<EuropeanExercise>(market.today + 10);
    const char* const why = "negative";

    VanillaOption option(plain(Option::Put, 100.0), exercise);
    option.setPricingEngine(ext::make_shared<FdBlackScholesVanillaEngine>(later.process(), 20, 50));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage(why));

    BasketOption basket(ext::make_shared<MaxBasketPayoff>(plain(Option::Put, 100.0)), exercise);
    basket.setPricingEngine(
        ext::make_shared<Fd2dBlackScholesVanillaEngine>(market.process(), later.process(), 0.5, 20, 20, 10));
    BOOST_CHECK_EXCEPTION(basket.NPV(), Error, ExpectedErrorMessage(why));
}

BOOST_AUTO_TEST_CASE(testMethodOfLinesOnBoundariesThatMove)
{
    BOOST_TEST_MESSAGE("Testing the method of lines on boundary conditions that depend on the time...");

    const EdgeMarket market;
    const Handle<YieldTermStructure> curve(flatRate(market.today, 0.03, market.dayCounter));
    VanillaOption option(plain(Option::Call, 1.0), ext::make_shared<EuropeanExercise>(market.today + 365));

    option.setPricingEngine(ext::make_shared<AnalyticCEVEngine>(1.0, 0.3, 0.6, curve));
    const Real cev = option.NPV();
    option.setPricingEngine(ext::make_shared<FdCEVVanillaEngine>(1.0, 0.3, 0.6, curve, 10, 400, 0, 1.0, 1e-4,
                                                                 FdmSchemeDesc::MethodOfLines()));
    BOOST_CHECK_SMALL(option.NPV() - cev, 1e-3);

    option.setPricingEngine(
        ext::make_shared<FdSabrVanillaEngine>(1.0, 0.3, 0.6, 0.4, -0.3, curve, 50, 30, 10, 0, 1.0, 1e-4));
    const Real sabr = option.NPV();
    option.setPricingEngine(ext::make_shared<FdSabrVanillaEngine>(1.0, 0.3, 0.6, 0.4, -0.3, curve, 10, 30, 10, 0, 1.0,
                                                                  1e-4, FdmSchemeDesc::MethodOfLines()));
    BOOST_CHECK_SMALL(option.NPV() - sabr, 1e-5);
}

BOOST_AUTO_TEST_CASE(testSeveralStrikesAfterOneThatFails)
{
    BOOST_TEST_MESSAGE("Testing the Heston engines for several strikes after an option that has no price...");

    // the put struck at twice the spot can't be read off the mesh of so short an option; whatever the engine says of
    // the options after it, it says of them where it hasn't been asked for that one first
    const EdgeMarket market;
    const auto exercise = ext::make_shared<EuropeanExercise>(market.today + 30);
    const std::vector<Real> strikes = {130.0, 165.0, 200.0};
    const auto heston = [&]
    {
        auto engine = ext::make_shared<FdHestonVanillaEngine>(market.heston(), 20, 100, 10);
        engine->enableMultipleStrikesCaching(strikes);
        return ext::shared_ptr<PricingEngine>(engine);
    };
    const auto hybrid = [&]
    {
        auto engine = ext::make_shared<FdHestonHullWhiteVanillaEngine>(
            market.heston(), ext::make_shared<HullWhiteProcess>(market.riskFree, 0.05, 0.01), 0.2, 20, 60, 10, 6);
        engine->enableMultipleStrikesCaching(strikes);
        return ext::shared_ptr<PricingEngine>(engine);
    };
    const auto put = [&](Real strike, const ext::shared_ptr<PricingEngine>& engine)
    {
        VanillaOption option(plain(Option::Put, strike), exercise);
        option.setPricingEngine(engine);
        return outcome(option);
    };
    for (const auto& build : std::vector<std::function<ext::shared_ptr<PricingEngine>()>>{heston, hybrid})
    {
        const auto asked = build(), notAsked = build();
        BOOST_CHECK_NE(put(200.0, asked).find("extrapolation"), std::string::npos);
        for (const Real strike : {165.0, 130.0, 200.0})
            BOOST_CHECK_EQUAL(put(strike, asked), put(strike, notAsked));
    }
}

BOOST_AUTO_TEST_CASE(testAveragesWhoseFixingsAllCountAsToday)
{
    BOOST_TEST_MESSAGE("Testing Monte Carlo averages on fixings that all count as today...");

    // one date given twice, and the 30th and 31st of October on 30/360
    Settings::instance().includeReferenceDateEvents() = true;
    const EdgeMarket twice(Date(30, October, 2026));
    const EdgeMarket counted(Date(30, October, 2026), Thirty360(Thirty360::BondBasis));
    const struct
    {
        const EdgeMarket* market;
        std::vector<Date> fixings;
    } rows[] = {{&twice, {twice.today, twice.today}}, {&counted, {counted.today, counted.today + 1}}};
    for (const auto& row : rows)
    {
        DiscreteAveragingAsianOption option(Average::Arithmetic, 0.0, 0, row.fixings, plain(Option::Call, 95.0),
                                            ext::make_shared<EuropeanExercise>(row.fixings.back()));
        option.setPricingEngine(
            MakeMCDiscreteArithmeticAPEngine<PseudoRandom>(row.market->process()).withSamples(100).withSeed(1));
        BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("all fixings are in the past"));
    }
}

BOOST_AUTO_TEST_CASE(testAndreasenHugeInterpolationFollowsItsQuotes)
{
    BOOST_TEST_MESSAGE("Testing Andreasen and Huge's interpolation after its quotes move...");

    const EdgeMarket market;
    const auto spot = ext::make_shared<SimpleQuote>(100.0);
    std::vector<ext::shared_ptr<SimpleQuote>> volatilities;
    AndreasenHugeVolatilityInterpl::CalibrationSet set;
    for (const Integer days : {182, 365})
        for (const Real strike : {80.0, 100.0, 120.0})
        {
            volatilities.push_back(ext::make_shared<SimpleQuote>(0.20));
            set.emplace_back(ext::make_shared<VanillaOption>(plain(Option::Call, strike),
                                                             ext::make_shared<EuropeanExercise>(market.today + days)),
                             volatilities.back());
        }
    const auto build = [&]
    {
        return ext::make_shared<AndreasenHugeVolatilityInterpl>(set, Handle<Quote>(spot), market.riskFree,
                                                                market.dividend);
    };
    const auto kept = build();
    const auto surface = ext::make_shared<AndreasenHugeVolatilityAdapter>(kept);
    const auto localVolatility = ext::make_shared<AndreasenHugeLocalVolAdapter>(kept);
    Flag surfaceTold, localTold;
    surfaceTold.registerWith(surface);
    localTold.registerWith(localVolatility);

    VanillaOption option(plain(Option::Call, 100.0), ext::make_shared<EuropeanExercise>(market.today + 365));
    option.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(ext::make_shared<BlackScholesMertonProcess>(
        Handle<Quote>(spot), market.dividend, market.riskFree, Handle<BlackVolTermStructure>(surface))));

    const auto compare = [&]
    {
        // each reads the time another read left behind first
        const auto fresh = build();
        for (const Time t : {1.0, 0.9, 1.0})
        {
            BOOST_CHECK_SMALL(kept->optionPrice(t, 100.0, Option::Call) - fresh->optionPrice(t, 100.0, Option::Call),
                              1e-12);
            BOOST_CHECK_SMALL(kept->localVol(t, 100.0) - fresh->localVol(t, 100.0), 1e-12);
        }
        VanillaOption alone(plain(Option::Call, 100.0), ext::make_shared<EuropeanExercise>(market.today + 365));
        alone.setPricingEngine(ext::make_shared<AnalyticEuropeanEngine>(ext::make_shared<BlackScholesMertonProcess>(
            Handle<Quote>(spot), market.dividend, market.riskFree,
            Handle<BlackVolTermStructure>(ext::make_shared<AndreasenHugeVolatilityAdapter>(fresh)))));
        BOOST_CHECK_SMALL(option.NPV() - alone.NPV(), 1e-12);
    };
    compare();

    surfaceTold.lower();
    localTold.lower();
    for (const auto& volatility : volatilities)
        volatility->setValue(0.25);
    BOOST_CHECK(surfaceTold.isUp());
    BOOST_CHECK(localTold.isUp());
    compare();

    surfaceTold.lower();
    localTold.lower();
    spot->setValue(104.0);
    BOOST_CHECK(surfaceTold.isUp());
    BOOST_CHECK(localTold.isUp());
    compare();
}

BOOST_AUTO_TEST_CASE(testKahaleSectionThatInterpolates)
{
    BOOST_TEST_MESSAGE("Testing Kahale's section with interpolation...");

    const Rate forward = 0.03;
    const std::vector<Real> moneyness = {0.0, 0.01, 0.05, 0.10, 0.25, 0.40, 0.50, 0.60, 0.70, 0.80, 0.90,
                                         1.0, 1.25, 1.5,  1.75, 2.0,  5.0,  7.5,  10.0, 15.0, 20.0};

    // an ordinary smile at several expiries, and flat volatilities on which the density from twice to five times the
    // forward goes nearly as the inverse of the strike
    std::vector<ext::shared_ptr<SmileSection>> sources;
    for (const Time t : {0.25, 0.5, 1.0, 1.3, 1.45, 1.5, 1.8, 2.0, 3.0, 5.0, 10.0})
        sources.push_back(ext::make_shared<SabrSmileSection>(t, forward, std::vector<Real>{0.04, 0.5, 0.4, -0.2}));
    sources.push_back(ext::make_shared<FlatSmileSection>(5.0, 1.25, Actual365Fixed(), forward));
    sources.push_back(ext::make_shared<FlatSmileSection>(20.0, 0.65, Actual365Fixed(), forward));

    for (const auto& source : sources)
        for (const bool exponential : {false, true})
        {
            const Time t = source->exerciseTime();
            BOOST_TEST_INFO_SCOPE("expiry " << t << ", exponential wing " << exponential);
            const KahaleSmileSection section(source, forward, true, exponential, false, moneyness);

            // the section has the source's price at each point between its wings
            BOOST_CHECK_LE(section.leftCoreStrike(), 0.85 * forward);
            BOOST_CHECK_GE(section.rightCoreStrike(), 1.95 * forward);
            for (const Real m : moneyness)
                if (m * forward >= section.leftCoreStrike() && m * forward <= section.rightCoreStrike())
                    BOOST_CHECK_SMALL(section.optionPrice(m * forward) - source->optionPrice(m * forward), 1e-12);

            // between them its prices fall, ever more slowly, and its volatility is near the source's: the points are
            // far apart for an expiry within a year
            const Rate step = 0.0005, from = std::max(section.leftCoreStrike(), 0.02);
            Real slope = -step;
            for (Rate strike = section.leftCoreStrike(); strike < 4.0 * forward; strike += step)
            {
                const Real next = section.optionPrice(strike + step) - section.optionPrice(strike);
                BOOST_CHECK_GE(next, slope - 1e-14);
                BOOST_CHECK_LE(next, 1e-14);
                slope = next;
            }
            for (Rate strike = from; strike < 0.04; strike += step)
                BOOST_CHECK_CLOSE(section.volatility(strike), source->volatility(strike), t < 1.0 ? 25.0 : 5.0);
        }

    // where the volatility is low the core goes on to a strike whose price is next to nothing, and the wing falls from
    // the source's price there
    for (const Time t : {1.0 / 12.0, 0.25, 0.5, 1.0, 2.0, 5.0})
        for (const Volatility vol : {0.05, 0.10, 0.15, 0.20, 0.30, 0.50})
            for (const Real shift : {0.0, 0.025})
                for (const bool interpolate : {false, true})
                    for (const bool exponential : {false, true})
                    {
                        BOOST_TEST_INFO_SCOPE("expiry " << t << ", volatility " << vol << ", shift " << shift
                                                        << ", interpolated " << interpolate << ", exponential wing "
                                                        << exponential);
                        const auto source = ext::make_shared<FlatSmileSection>(
                            t, vol, Actual365Fixed(), forward - shift, ShiftedLognormal, shift);
                        const KahaleSmileSection section(source, forward - shift, interpolate, exponential, false,
                                                         moneyness);
                        const Rate last = section.rightCoreStrike() - shift;
                        Real price = section.optionPrice(last);
                        BOOST_CHECK_SMALL(price - source->optionPrice(last), 1e-12);
                        if (exponential)
                            BOOST_CHECK_CLOSE(price, source->optionPrice(last), 1e-9);
                        for (const Real m : {1.0 + 1e-9, 1.001, 1.1, 2.0, 10.0})
                        {
                            const Real next = section.optionPrice(m * (last + shift) - shift);
                            BOOST_CHECK(next >= 0.0 && next <= price);
                            price = next;
                        }
                    }

    // on a smile with a shift it's the same section, its strikes lower by the shift: here down to -2.5 %
    const Real shift = 0.025;
    const std::vector<Real> sabr = {0.04, 0.5, 0.4, -0.2};
    const std::vector<std::pair<ext::shared_ptr<SmileSection>, ext::shared_ptr<SmileSection>>> pairs = {
        {ext::make_shared<SabrSmileSection>(3.0, forward, sabr),
         ext::make_shared<SabrSmileSection>(3.0, forward - shift, sabr, shift)},
        {ext::make_shared<FlatSmileSection>(5.0, 0.4, Actual365Fixed(), forward),
         ext::make_shared<FlatSmileSection>(5.0, 0.4, Actual365Fixed(), forward - shift, ShiftedLognormal, shift)}};
    for (const auto& [source, shiftedSource] : pairs)
        for (const bool interpolate : {false, true})
            for (const bool exponential : {false, true})
            {
                BOOST_TEST_INFO_SCOPE("expiry " << source->exerciseTime() << ", interpolated " << interpolate
                                                << ", exponential wing " << exponential);
                const KahaleSmileSection reference(source, forward, interpolate, exponential, false, moneyness);
                const KahaleSmileSection section(shiftedSource, forward - shift, interpolate, exponential, false,
                                                 moneyness);
                BOOST_CHECK_EQUAL(section.coreIndices().first, reference.coreIndices().first);
                BOOST_CHECK_EQUAL(section.coreIndices().second, reference.coreIndices().second);
                for (Rate strike = 0.0025; strike < 5.0 * forward; strike += 0.0005)
                {
                    BOOST_CHECK_SMALL(section.optionPrice(strike - shift) - reference.optionPrice(strike), 1e-13);
                    BOOST_CHECK_CLOSE(section.volatility(strike - shift), reference.volatility(strike), 1e-5);
                }
            }
}

BOOST_AUTO_TEST_CASE(testThetaWithADateBeforeTheStart)
{
    BOOST_TEST_MESSAGE("Testing theta of an option with an exercise date, or a dividend, before its curves start...");

    // a date that has gone changes neither the value nor theta
    const EdgeMarket market;
    const Date gone = market.today - 30, first = market.today + 180, expiry = market.today + 365;
    const auto exercise = ext::make_shared<BermudanExercise>(std::vector<Date>{first, expiry});
    const auto withGone = ext::make_shared<BermudanExercise>(std::vector<Date>{gone, first, expiry});
    const auto put = plain(Option::Put, 105.0);
    const auto process = market.process();
    const auto heston = market.heston();

    const auto same = [](auto& option, auto& reference)
    {
        BOOST_CHECK_SMALL(option.NPV() - reference.NPV(), 1e-10);
        BOOST_CHECK_SMALL(option.theta() - reference.theta(), 1e-8);
    };
    const std::vector<ext::shared_ptr<PricingEngine>> engines = {
        ext::make_shared<FdBlackScholesVanillaEngine>(process, 20, 40),
        ext::make_shared<FdHestonVanillaEngine>(heston, 20, 30, 12),
        ext::make_shared<FdHestonHullWhiteVanillaEngine>(
            heston, ext::make_shared<HullWhiteProcess>(market.riskFree, 0.05, 0.01), 0.2, 10, 20, 8, 6)};
    for (const auto& engine : engines)
    {
        VanillaOption option(put, withGone), reference(put, exercise);
        option.setPricingEngine(engine);
        reference.setPricingEngine(engine);
        same(option, reference);
    }

    Matrix rho(2, 2, 1.0);
    rho[0][1] = rho[1][0] = 0.3;
    const auto average = ext::make_shared<AverageBasketPayoff>(put, 2);
    BasketOption basket(average, withGone), basketReference(average, exercise);
    const auto twoAssets = ext::make_shared<Fd2dBlackScholesVanillaEngine>(process, process, 0.3, 20, 20, 10);
    basket.setPricingEngine(twoAssets);
    basketReference.setPricingEngine(twoAssets);
    same(basket, basketReference);
    // this one gives no theta
    const auto anyAssets = ext::make_shared<FdndimBlackScholesVanillaEngine>(
        std::vector<ext::shared_ptr<GeneralizedBlackScholesProcess>>{process, process}, rho, std::vector<Size>{20, 20},
        10);
    basket.setPricingEngine(anyAssets);
    basketReference.setPricingEngine(anyAssets);
    BOOST_CHECK_SMALL(basket.NPV() - basketReference.NPV(), 1e-10);

    const DividendSchedule paid = DividendVector({gone, market.today + 90}, {1.0, 1.0});
    const DividendSchedule toCome = DividendVector({market.today + 90}, {1.0});
    BarrierOption option(Barrier::DownOut, 80.0, 0.0, put, ext::make_shared<EuropeanExercise>(expiry));
    BarrierOption reference(Barrier::DownOut, 80.0, 0.0, put, ext::make_shared<EuropeanExercise>(expiry));
    option.setPricingEngine(ext::make_shared<FdBlackScholesBarrierEngine>(process, paid, 20, 40));
    reference.setPricingEngine(ext::make_shared<FdBlackScholesBarrierEngine>(process, toCome, 20, 40));
    same(option, reference);
    option.setPricingEngine(ext::make_shared<FdHestonBarrierEngine>(heston, paid, 20, 30, 12));
    reference.setPricingEngine(ext::make_shared<FdHestonBarrierEngine>(heston, toCome, 20, 30, 12));
    same(option, reference);
}

BOOST_AUTO_TEST_CASE(testPartialLookbacksAreEuropean)
{
    BOOST_TEST_MESSAGE("Testing the partial lookback options on another exercise and another payoff...");

    const EdgeMarket market;
    const Date expiry = market.today + 365, middle = market.today + 180;
    const auto european = ext::make_shared<EuropeanExercise>(expiry);
    const std::vector<ext::shared_ptr<Exercise>> others = {
        ext::make_shared<AmericanExercise>(market.today, expiry),
        ext::make_shared<BermudanExercise>(std::vector<Date>{middle, expiry})};
    const auto floatingEngine = ext::make_shared<AnalyticContinuousPartialFloatingLookbackEngine>(market.process());
    const auto fixedEngine = ext::make_shared<AnalyticContinuousPartialFixedLookbackEngine>(market.process());
    const auto floating = ext::make_shared<FloatingTypePayoff>(Option::Call);
    for (const auto& other : others)
    {
        ContinuousPartialFloatingLookbackOption first(100.0, 1.0, middle, floating, other);
        first.setPricingEngine(floatingEngine);
        BOOST_CHECK_EXCEPTION(first.NPV(), Error, ExpectedErrorMessage("not a European option"));
        ContinuousPartialFixedLookbackOption second(middle, plain(Option::Call, 100.0), other);
        second.setPricingEngine(fixedEngine);
        BOOST_CHECK_EXCEPTION(second.NPV(), Error, ExpectedErrorMessage("not a European option"));
    }
}

BOOST_AUTO_TEST_CASE(testFiniteDifferenceSwaptionsOnAnAmericanExercise)
{
    BOOST_TEST_MESSAGE("Testing the finite-difference swaption engines on an American exercise...");

    const EdgeMarket market;
    const Handle<YieldTermStructure> curve(flatRate(market.today, 0.03, market.dayCounter));
    const ext::shared_ptr<VanillaSwap> swap =
        MakeVanillaSwap(Period(5, Years), ext::make_shared<Euribor6M>(curve), 0.03)
            .withEffectiveDate(TARGET().advance(market.today, 1, Years));
    const Date first = TARGET().advance(swap->fixedSchedule()[0], -2, Days);
    const Date last = TARGET().advance(swap->fixedSchedule()[4], -2, Days);
    Swaption swaption(swap, ext::make_shared<AmericanExercise>(first, last));
    const std::vector<ext::shared_ptr<PricingEngine>> engines = {
        ext::make_shared<FdHullWhiteSwaptionEngine>(ext::make_shared<HullWhite>(curve, 0.03, 0.01), 20, 20),
        ext::make_shared<FdG2SwaptionEngine>(ext::make_shared<G2>(curve, 0.03, 0.01, 0.1, 0.002, -0.5), 10, 10, 10)};
    for (const auto& engine : engines)
    {
        swaption.setPricingEngine(engine);
        BOOST_CHECK_EXCEPTION(swaption.NPV(), Error, ExpectedErrorMessage("American exercise isn't supported"));
    }
}

BOOST_AUTO_TEST_CASE(testJamshidianSwaptionWithoutACouponToCome)
{
    BOOST_TEST_MESSAGE("Testing the Gaussian Jamshidian engine on an exercise after which no fixed coupon starts...");

    const EdgeMarket market;
    const Handle<YieldTermStructure> curve(flatRate(market.today, 0.03, market.dayCounter));
    const ext::shared_ptr<VanillaSwap> swap =
        MakeVanillaSwap(Period(2, Years), ext::make_shared<Euribor6M>(curve), 0.03)
            .withEffectiveDate(TARGET().advance(market.today, 1, Years));
    const auto engine = ext::make_shared<Gaussian1dJamshidianSwaptionEngine>(
        ext::make_shared<Gsr>(curve, std::vector<Date>(), std::vector<Real>(1, 0.01), 0.03));

    // the last period can still be exercised on the day it starts
    const Date last = swap->fixedSchedule()[1];
    Swaption onTheLastPeriod(swap, ext::make_shared<EuropeanExercise>(last));
    onTheLastPeriod.setPricingEngine(engine);
    BOOST_CHECK_GT(onTheLastPeriod.NPV(), 0.0);

    for (const Integer days : {1, 30, 200})
    {
        Swaption swaption(swap, ext::make_shared<EuropeanExercise>(last + days));
        swaption.setPricingEngine(engine);
        BOOST_CHECK_EXCEPTION(swaption.NPV(), Error,
                              ExpectedErrorMessage("no fixed coupon starts on or after the exercise date"));
    }
}

BOOST_AUTO_TEST_CASE(testBinaryEnginesOnAnotherPayoff)
{
    BOOST_TEST_MESSAGE("Testing the engines for binary options on a payoff that isn't binary...");

    const EdgeMarket market;
    const Date expiry = market.today + 365;
    const auto process = market.process();
    const char* const why = "non-binary payoff given";
    const std::vector<ext::shared_ptr<StrikedTypePayoff>> payoffs = {
        plain(Option::Call, 110.0), ext::make_shared<GapPayoff>(Option::Call, 110.0, 105.0)};
    for (const auto& payoff : payoffs)
    {
        for (const bool atExpiry : {false, true})
        {
            VanillaOption option(payoff, ext::make_shared<AmericanExercise>(market.today, expiry, atExpiry));
            option.setPricingEngine(ext::make_shared<AnalyticDigitalAmericanEngine>(process));
            BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage(why));
        }
        VanillaOption knockOut(payoff, ext::make_shared<AmericanExercise>(market.today, expiry, true));
        knockOut.setPricingEngine(ext::make_shared<AnalyticDigitalAmericanKOEngine>(process));
        BOOST_CHECK_EXCEPTION(knockOut.NPV(), Error, ExpectedErrorMessage(why));

        BarrierOption barrier(Barrier::DownIn, 90.0, 0.0, payoff,
                              ext::make_shared<AmericanExercise>(market.today, expiry, true));
        barrier.setPricingEngine(ext::make_shared<AnalyticBinaryBarrierEngine>(process));
        BOOST_CHECK_EXCEPTION(barrier.NPV(), Error, ExpectedErrorMessage(why));
    }
}

BOOST_AUTO_TEST_CASE(testRandomLossModelAtTheEndsOfItsLosses)
{
    BOOST_TEST_MESSAGE("Testing the random default model's percentile and shortfall at levels near 0 and 1...");

    const EdgeMarket market;
    const Date horizon = market.today + 365;
    const Size paths = 1000;
    std::vector<std::string> names;
    std::vector<Real> notionals;
    const auto pool = ext::make_shared<Pool>();
    const DefaultProbKey key = NorthAmericaCorpDefaultKey(EURCurrency(), SeniorSec, Period(), 1.);
    for (Size i = 0; i < 10; ++i)
    {
        const Handle<DefaultProbabilityTermStructure> hazard(
            ext::make_shared<FlatHazardRate>(market.today, 0.05 + 0.01 * i, market.dayCounter));
        names.push_back("name " + std::to_string(i));
        notionals.push_back(10.0);
        pool->add(names.back(), Issuer(std::vector<Issuer::key_curve_pair>(1, {key, hazard})), key);
    }
    const auto basket = ext::make_shared<Basket>(market.today, names, notionals, pool, 0.0, 1.0);
    const auto latent = ext::make_shared<GaussianConstantLossLM>(
        Handle<Quote>(ext::make_shared<SimpleQuote>(0.3)), std::vector<Real>(10, 0.4),
        LatentModelIntegrationType::GaussianQuadrature, 10, GaussianCopulaPolicy::initTraits());
    basket->setLossModel(ext::make_shared<RandomDefaultLM<GaussianCopulaPolicy>>(latent, paths));

    // on 1,000 paths a level of less than 0.001 is the smallest loss's, and one of more than 0.999 the largest's
    const Real smallest = basket->percentile(horizon, 0.0), largest = basket->percentile(horizon, 1.0);
    BOOST_CHECK_EQUAL(smallest, 0.0);
    BOOST_CHECK_GT(largest, 6.0);
    BOOST_CHECK_LE(largest, 60.0);
    BOOST_CHECK_EQUAL(basket->percentile(horizon, 0.0005), smallest);
    BOOST_CHECK_EQUAL(basket->percentile(horizon, 0.9995), largest);
    BOOST_CHECK_CLOSE(basket->expectedShortfall(horizon, 0.9995), largest, 1e-8);
    BOOST_CHECK_CLOSE(basket->expectedShortfall(horizon, 0.999), largest, 1e-8);
    BOOST_CHECK_EXCEPTION(basket->expectedShortfall(horizon, 1.0), Error, ExpectedErrorMessage("Incorrect percentile"));

    basket->setLossModel(ext::make_shared<RandomDefaultLM<GaussianCopulaPolicy>>(latent, 0));
    BOOST_CHECK_EXCEPTION(basket->percentile(horizon, 0.5), Error, ExpectedErrorMessage("no simulations"));
    BOOST_CHECK_EXCEPTION(basket->expectedShortfall(horizon, 0.5), Error, ExpectedErrorMessage("no simulations"));
}

BOOST_AUTO_TEST_CASE(testHistogramOfDataBesideAnOutlier)
{
    BOOST_TEST_MESSAGE("Testing the number of a histogram's bins on data that lie close together beside an outlier...");

    const auto data = [](Real spacing)
    {
        std::vector<Real> values = {1.0};
        for (Integer i = 0; i < 9; ++i)
            values.push_back(i * spacing);
        return values;
    };
    // the middle half spans about 5.2 spacings, and the rule's width is 2 / 10^(1/3) of that
    const std::vector<Real> wide = data(1e-3);
    BOOST_CHECK_LT(Histogram(wide.begin(), wide.end(), Histogram::FD).bins(), Size(1000));
    const char* const why = "give their number or the breaks";
    for (const Real spacing : {1e-9, 1e-15})
    {
        const std::vector<Real> values = data(spacing);
        BOOST_CHECK_EXCEPTION(Histogram(values.begin(), values.end(), Histogram::FD), Error, ExpectedErrorMessage(why));
    }
    // one bin where the middle half are alike, as the rule then gives no width
    const std::vector<Real> alike = data(0.0);
    const Histogram one(alike.begin(), alike.end(), Histogram::FD);
    BOOST_CHECK_EQUAL(one.bins(), Size(1));
    BOOST_CHECK_EQUAL(one.counts(0), alike.size());
    // each quartile lies between two of the data, whatever lies above them
    const auto bins = [](const std::vector<Real>& values)
    { return Histogram(values.begin(), values.end(), Histogram::FD).bins(); };
    BOOST_CHECK_EQUAL(bins({1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 100.0, 100.0}), Size(13));
    BOOST_CHECK_EQUAL(bins({1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 50.0, 60.0}), Size(8));
    BOOST_CHECK_EQUAL(bins({1.7, 1.7, 1.7, 1.7, 1.7, 1.7, 1.7, 5.0}), Size(1));
    const std::vector<Real> constant(10, 3.0);
    for (const auto rule : {Histogram::FD, Histogram::Scott, Histogram::Sturges})
    {
        const Histogram histogram(constant.begin(), constant.end(), rule);
        Size counted = 0;
        for (Size i = 0; i < histogram.bins(); ++i)
            counted += histogram.counts(i);
        BOOST_CHECK_EQUAL(counted, constant.size());
    }
}

BOOST_AUTO_TEST_CASE(testTrinomialTreeWithoutVariance)
{
    BOOST_TEST_MESSAGE("Testing the trinomial tree on a process with next to no variance...");

    const TimeGrid grid(5.0, 20);
    const TrinomialTree ordinary(ext::make_shared<OrnsteinUhlenbeckProcess>(0.1, 0.01, 0.05, 0.03), grid);
    BOOST_CHECK_GT(ordinary.size(20), Size(1));
    for (const Volatility volatility : {1e-30, 1e-170})
        BOOST_CHECK_EXCEPTION(
            TrinomialTree(ext::make_shared<OrnsteinUhlenbeckProcess>(0.1, volatility, 0.05, 0.03), grid), Error,
            ExpectedErrorMessage("is too small for the tree"));
}

BOOST_AUTO_TEST_CASE(testResultsStartAtNull)
{
    BOOST_TEST_MESSAGE("Testing that an option's results are null until an engine sets them...");

    // built over memory whose every bit is set, so that a member the constructor leaves alone would read as a NaN
    using Results = OneAssetOption::results;
    alignas(Results) unsigned char memory[sizeof(Results)];
    std::memset(memory, 0xFF, sizeof(memory));
    Results& results = *new (memory) Results;
    const Real null = Null<Real>();
    for (const Real result : {results.value, results.errorEstimate, results.delta, results.gamma, results.theta,
                              results.vega, results.rho, results.dividendRho, results.itmCashProbability,
                              results.deltaForward, results.elasticity, results.thetaPerDay, results.strikeSensitivity})
        BOOST_CHECK_EQUAL(result, null);
    results.~Results();
}

BOOST_AUTO_TEST_CASE(testSharedTablesFromSeveralThreads, *boost::unit_test::label("threads"))
{
    BOOST_TEST_MESSAGE("Testing the tables that several objects share from several threads...");

    // Each thread grows or fills every table itself, before the main thread has read any. Its engine has a model of its
    // own, since an engine registers with its model, which by default several threads can't do at once.
    struct Read
    {
        BigNatural prime = 0, coefficient = 0;
        Real moment = 0.0;
        std::string codes;
    };
    const auto read = []
    {
        Read r;
        for (Size i = 0; i < 3000; i += 7)
            r.prime = PrimeNumbers::get(i);
        const std::vector<BigNatural>& third = PascalTriangle::get(3);
        for (Size i = 4; i < 40; ++i)
            r.coefficient = PascalTriangle::get(i)[i / 2];
        r.coefficient += third[1];
        r.moment = GaussNonCentralChiSquaredPolynomial(4.0, 1.0).moment(3);
        const Date today(10, November, 2026);
        const auto flat = [&](Rate rate)
        { return Handle<YieldTermStructure>(flatRate(today, rate, Actual365Fixed())); };
        const ExponentialFittingHestonEngine engine(ext::make_shared<HestonModel>(ext::make_shared<HestonProcess>(
            flat(0.05), flat(0.02), Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), 0.04, 1.0, 0.06, 0.3, -0.5)));
        r.codes = CommodityType("crude", "WTI").code() + UnitOfMeasure("barrel", "BBL", UnitOfMeasure::Volume).code() +
                  PaymentTerm("in five days", PaymentTerm::TradeDate, 5, NullCalendar()).name();
        return r;
    };
    std::vector<Read> reads(4);
    std::vector<std::thread> threads;
    threads.reserve(reads.size());
    for (auto& r : reads)
        threads.emplace_back([&r, &read] { r = read(); });
    for (auto& thread : threads)
        thread.join();

    const Read expected = read();
    BOOST_CHECK_EQUAL(expected.prime, BigNatural(27427));
    BOOST_CHECK_EQUAL(expected.coefficient, BigNatural(68923264410) + 3);
    for (const auto& r : reads)
    {
        BOOST_CHECK_EQUAL(r.prime, expected.prime);
        BOOST_CHECK_EQUAL(r.coefficient, expected.coefficient);
        BOOST_CHECK_EQUAL(r.moment, expected.moment);
        BOOST_CHECK_EQUAL(r.codes, expected.codes);
    }
}

BOOST_AUTO_TEST_CASE(testClassesBuiltOnNoData)
{
    BOOST_TEST_MESSAGE("Testing classes that are built on no data...");

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const DayCounter dayCounter = Actual365Fixed();
    const Calendar calendar = NullCalendar();
    const std::vector<Date> noDates, dates = {today + 365, today + 730};
    const std::vector<Real> none, two = {1.0, 2.0};
    const std::vector<Period> noTenors, tenors = {Period(1, Years), Period(2, Years)};
    const std::vector<std::vector<Handle<Quote>>> noQuotes;
    const std::vector<ext::shared_ptr<std::vector<Real>>> noStrikes;
    const auto noMatrix = ext::make_shared<Matrix>();
    // not a constant: where GCC sees the 0 it warns of the mesher's loop, which the refusal keeps from running
    Size noNodes = 0;

    struct Row
    {
        const char* what;
        std::function<void()> build;
        const char* why;
    };
    const std::vector<Row> rows = {
        {"commodity curve",
         [&]
         {
             static_cast<void>(CommodityCurve("curve", CommodityType("crude", "WTI"), USDCurrency(),
                                              UnitOfMeasure("barrel", "BBL", UnitOfMeasure::Volume), calendar, noDates,
                                              none, dayCounter));
         },
         "too few dates"},
        {"base correlations",
         [&]
         {
             static_cast<void>(BaseCorrelationTermStructure<BilinearInterpolation>(0, calendar, Following, noTenors,
                                                                                   none, noQuotes, dayCounter));
         },
         "no tranche tenors given"},
        {"latent model by names and factors",
         [&] { static_cast<void>(LatentModel<GaussianCopulaPolicy>(std::vector<std::vector<Real>>())); },
         "no factor weights given"},
        {"latent model by names", [&] { static_cast<void>(LatentModel<GaussianCopulaPolicy>(none)); },
         "no factor weights given"},
        {"variance curve", [&] { static_cast<void>(BlackVarianceCurve(today, noDates, none, dayCounter)); },
         "no dates given"},
        {"variance surface",
         [&] { static_cast<void>(BlackVarianceSurface(today, calendar, noDates, two, Matrix(2, 0), dayCounter)); },
         "no dates given"},
        {"variance curve on quotes", [&]
         { static_cast<void>(ExtendedBlackVarianceCurve(today, noDates, std::vector<Handle<Quote>>(), dayCounter)); },
         "no dates given"},
        {"variance surface on quotes",
         [&]
         {
             static_cast<void>(
                 ExtendedBlackVarianceSurface(today, calendar, noDates, two, std::vector<Handle<Quote>>(), dayCounter));
         },
         "no dates given"},
        {"local volatilities by date",
         [&] { static_cast<void>(FixedLocalVolSurface(today, noDates, two, noMatrix, dayCounter)); }, "no dates given"},
        {"local volatilities by time",
         [&] { static_cast<void>(FixedLocalVolSurface(today, none, two, noMatrix, dayCounter)); }, "no times given"},
        {"local volatilities by time, each on its strikes", [&]
         { static_cast<void>(FixedLocalVolSurface(today, none, noStrikes, noMatrix, dayCounter)); }, "no times given"},
        {"local volatilities to calibrate",
         [&] { static_cast<void>(GridModelLocalVolSurface(today, dates, noStrikes, dayCounter)); }, "no strikes given"},
        {"cap volatilities on a fixed date",
         [&] { static_cast<void>(CapFloorTermVolSurface(today, calendar, Following, tenors, two, noQuotes)); },
         "number of volatility rows (0)"},
        {"cap volatilities",
         [&] { static_cast<void>(CapFloorTermVolSurface(0, calendar, Following, tenors, two, noQuotes)); },
         "number of volatility rows (0)"},
        {"swaption volatilities on a fixed date",
         [&]
         {
             static_cast<void>(
                 SwaptionVolatilityMatrix(today, calendar, Following, tenors, tenors, noQuotes, dayCounter));
         },
         "number of rows (0) in the vol matrix"},
        {"swaption volatilities", [&]
         { static_cast<void>(SwaptionVolatilityMatrix(calendar, Following, tenors, tenors, noQuotes, dayCounter)); },
         "number of rows (0) in the vol matrix"},
        {"Himalaya option", [&] { static_cast<void>(HimalayaOption(noDates, 100.0)); }, "no fixing dates given"},
        {"pagoda option", [&] { static_cast<void>(PagodaOption(noDates, 0.2, 0.5)); }, "no fixing dates given"},
        {"credit default swap", [&]
         { static_cast<void>(CreditDefaultSwap(Protection::Buyer, 100.0, 0.01, Schedule(), Following, dayCounter)); },
         "needs a non-empty schedule"},
        {"credit default swap with an upfront payment",
         [&]
         {
             static_cast<void>(
                 CreditDefaultSwap(Protection::Buyer, 100.0, 0.02, 0.01, Schedule(), Following, dayCounter));
         },
         "needs a non-empty schedule"},
        {"callable bond", [&] { static_cast<void>(CallableFixedRateBond(2, 100.0, Schedule(), {0.05}, dayCounter)); },
         "no end date"},
        {"year-on-year inflation curve",
         [&] { static_cast<void>(YoYInflationCurve(today, dates, none, Monthly, dayCounter)); }, "count mismatch"},
        {"quadrature in no dimension",
         [&]
         {
             static_cast<void>(MultiDimGaussianIntegration(
                 {}, [](Size n) { return ext::shared_ptr<GaussianQuadrature>(new GaussHermiteIntegration(n)); }));
         },
         "no quadrature orders given"},
        {"volatility process", [&] { static_cast<void>(SquareRootAndersen(0.04, 1.0, 0.3, 0.04, none, 2, 0.5, 0.5)); },
         "no evolution times given"},
        {"market model on pseudo-roots",
         [&] { static_cast<void>(PseudoRootFacade(std::vector<Matrix>(), two, {0.03}, {0.0})); },
         "mismatch between number of rates (0)"},
        {"analysis of past rates",
         [&]
         {
             SequenceStatistics statistics;
             std::vector<Date> skipped;
             std::vector<std::string> why;
             historicalRatesAnalysis(statistics, skipped, why, today - 30, today, Period(1, Days), {});
         },
         "no indexes given"},
        {"probability of n defaults among no names",
         [&]
         {
             std::vector<Real> probabilities;
             LossDist::binomialProbabilityOfNEvents(1, probabilities);
         },
         "no probabilities given"},
        {"probability of at least n defaults among no names",
         [&]
         {
             std::vector<Real> probabilities;
             LossDist::binomialProbabilityOfAtLeastNEvents(1, probabilities);
         },
         "no probabilities given"},
        {"mesh of no nodes", [&] { static_cast<void>(Uniform1dMesher(0.0, 1.0, noNodes)); },
         "a mesh needs at least one node"},
        {"layout of no dimension", [&] { static_cast<void>(FdmLinearOpLayout(std::vector<Size>())); },
         "a layout needs at least one dimension"},
        {"loss distribution of no buckets", [&] { static_cast<void>(Distribution(0, 0.0, 1.0)); },
         "a distribution needs at least one bucket"},
        {"swaption volatilities on no tenors", [&]
         { static_cast<void>(SwaptionVolatilityMatrix(calendar, Following, noTenors, tenors, noQuotes, dayCounter)); },
         "no option tenors given"},
        {"swaption volatilities on no dates",
         [&]
         {
             static_cast<void>(
                 SwaptionVolatilityMatrix(today, calendar, Following, noDates, tenors, Matrix(0, 2), dayCounter));
         },
         "no option dates given"},
        {"swaption volatilities on no swap tenors", [&]
         { static_cast<void>(SwaptionVolatilityMatrix(calendar, Following, tenors, noTenors, noQuotes, dayCounter)); },
         "no swap tenors given"},
        {"trapezoid rule on one point", [&] { static_cast<void>(DiscreteTrapezoidIntegrator(1)); },
         "at least two evaluations required"},
        {"Simpson's rule on one point", [&] { static_cast<void>(DiscreteSimpsonIntegrator(1)); },
         "at least two evaluations required"},
        {"Heston model on no times",
         [&]
         {
             const Handle<YieldTermStructure> curve(flatRate(today, 0.05, dayCounter));
             const ConstantParameter constant(0.5, PositiveConstraint());
             static_cast<void>(
                 PiecewiseTimeDependentHestonModel(curve, curve, Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)),
                                                   0.04, constant, constant, constant, constant, TimeGrid()));
         },
         "no times given"},
    };
    for (const Row& row : rows)
        BOOST_TEST_CONTEXT(row.what)
    BOOST_CHECK_EXCEPTION(row.build(), Error, ExpectedErrorMessage(row.why));

    // a model of one factor, by its weight in each name
    const LatentModel<GaussianCopulaPolicy> model(std::vector<Real>{0.3, 0.4});
    BOOST_CHECK_EQUAL(model.size(), Size(2));
    BOOST_CHECK_EQUAL(model.numFactors(), Size(1));
    BOOST_CHECK_EQUAL(model.copula().numFactors(), Size(3));
}

BOOST_AUTO_TEST_CASE(testRowsOfUnequalLength)
{
    BOOST_TEST_MESSAGE("Testing matrices of quotes whose rows aren't of one length...");

    const EdgeMarket market;
    const Calendar calendar = NullCalendar();
    const std::vector<Period> tenors = {Period(1, Years), Period(2, Years)};
    const Handle<Quote> quote(ext::make_shared<SimpleQuote>(0.2));
    using Quotes = std::vector<std::vector<Handle<Quote>>>;
    const Quotes full = {{quote, quote}, {quote, quote}}, shortRow = {{quote, quote}, {quote}};
    const Quotes oneRow(1, std::vector<Handle<Quote>>(2, quote));
    const std::vector<std::vector<Real>> shifts = {{0.01, 0.01}, {0.01}};
    const std::vector<Real> levels = {0.03, 0.07};

    BOOST_CHECK_EXCEPTION(SwaptionVolatilityMatrix(calendar, Following, tenors, tenors, shortRow, market.dayCounter),
                          Error, ExpectedErrorMessage("the 2nd row of volatilities has 1 columns instead of 2"));
    BOOST_CHECK_EXCEPTION(
        SwaptionVolatilityMatrix(market.today, calendar, Following, tenors, tenors, shortRow, market.dayCounter), Error,
        ExpectedErrorMessage("the 2nd row of volatilities has 1 columns instead of 2"));
    BOOST_CHECK_EXCEPTION(SwaptionVolatilityMatrix(calendar, Following, tenors, tenors, full, market.dayCounter, false,
                                                   ShiftedLognormal, shifts),
                          Error, ExpectedErrorMessage("the 2nd row of shifts has 1 columns instead of 2"));
    BOOST_CHECK_EXCEPTION(BaseCorrelationTermStructure<BilinearInterpolation>(0, calendar, Following, tenors, levels,
                                                                              shortRow, market.dayCounter),
                          Error, ExpectedErrorMessage("the 2nd row of correlations has 1 columns instead of 2"));

    const auto ibor = ext::make_shared<Euribor6M>(market.riskFree);

    // here each date may have strikes of its own number, which go up
    BOOST_CHECK_EXCEPTION(StrippedOptionlet(0, calendar, Following, ibor, {market.today + 180, market.today + 360},
                                            std::vector<std::vector<Rate>>{{0.01}, {0.02, 0.03, 0.025}},
                                            Quotes{{quote}, {quote, quote, quote}}, market.dayCounter),
                          Error, ExpectedErrorMessage("at date 1: 2nd is 3.000000 %, 3rd is 2.500000 %"));
    BOOST_CHECK_EXCEPTION(StrippedOptionlet(0, calendar, Following, ibor, {market.today + 180, market.today + 360},
                                            std::vector<std::vector<Rate>>{{0.01}, {0.02, 0.03}},
                                            Quotes{{quote}, {quote}}, market.dayCounter),
                          Error, ExpectedErrorMessage("strikes (2) and number of vol columns (1) at date 1"));

    const auto tenYears = ext::make_shared<EuriborSwapIsdaFixA>(Period(10, Years), market.riskFree);
    const auto twoYears = ext::make_shared<EuriborSwapIsdaFixA>(Period(2, Years), market.riskFree);
    BOOST_CHECK_EXCEPTION(CmsMarket(tenors, {tenYears}, ibor, shortRow, {}, market.riskFree), Error,
                          ExpectedErrorMessage("bidAskSpreads columns() (1)"));
    BOOST_CHECK_EXCEPTION(SabrVolSurface(ibor, Handle<BlackAtmVolCurve>(), tenors, {-0.01, 0.01}, oneRow), Error,
                          ExpectedErrorMessage("number of rows (1)"));

    const Handle<SwaptionVolatilityStructure> atTheMoney(
        ext::make_shared<ConstantSwaptionVolatility>(0, calendar, Following, 0.2, market.dayCounter));
    const auto cube = [&](const Quotes& guess, const std::vector<bool>& fixed)
    {
        static_cast<void>(SabrSwaptionVolatilityCube(atTheMoney, tenors, tenors, {-0.01, 0.0, 0.01},
                                                     Quotes(4, std::vector<Handle<Quote>>(3, quote)), tenYears,
                                                     twoYears, false, guess, fixed, false));
    };
    const std::vector<bool> fixed = {false, true, false, false};
    const Quotes guess(4, std::vector<Handle<Quote>>(4, quote));
    BOOST_CHECK_NO_THROW(cube(guess, fixed));
    BOOST_CHECK_EXCEPTION(cube(Quotes(3, guess[0]), fixed), Error,
                          ExpectedErrorMessage("number of rows of the parameters' guess (3)"));
    BOOST_CHECK_EXCEPTION(cube(Quotes(4, std::vector<Handle<Quote>>(3, quote)), fixed), Error,
                          ExpectedErrorMessage("a guess of 3 parameters for a model with 4"));
}

BOOST_AUTO_TEST_CASE(testSparseMatrixWithMoreRowsThanColumns)
{
    BOOST_TEST_MESSAGE("Testing the product of a sparse matrix with more rows than columns...");

    SparseMatrix matrix(40, 2);
    for (Size i = 0; i < matrix.size1(); ++i)
        matrix(i, i % 2) = static_cast<Real>(i + 1);
    const Array product = prod(matrix, Array(2, 2.0));
    BOOST_REQUIRE_EQUAL(product.size(), matrix.size1());
    for (Size i = 0; i < product.size(); ++i)
        BOOST_CHECK_EQUAL(product[i], 2.0 * static_cast<Real>(i + 1));
}

BOOST_AUTO_TEST_CASE(testCallableBondWhoseCallHasPassed)
{
    BOOST_TEST_MESSAGE("Testing Black's engine for callable bonds after the bond's one call date...");

    const EdgeMarket market;
    const Schedule schedule =
        MakeSchedule().from(market.today).to(market.today + Period(5, Years)).withFrequency(Annual);
    const CallabilitySchedule call = {
        ext::make_shared<Callability>(Bond::Price(100.0, Bond::Price::Clean), Callability::Call, schedule[2])};
    const Handle<YieldTermStructure> curve(ext::make_shared<FlatForward>(0, NullCalendar(), 0.03, Actual365Fixed()));
    const Handle<Quote> volatility(ext::make_shared<SimpleQuote>(0.2));

    // an engine that has priced nothing before, on the day of the call and a month after it
    for (const Integer after : {0, 30})
    {
        Settings::instance().evaluationDate() = schedule[2] + after;
        CallableFixedRateBond bond(0, 100.0, schedule, {0.04}, Actual365Fixed(), Unadjusted, 100.0, Date(), call);
        bond.setPricingEngine(ext::make_shared<BlackCallableFixedRateBondEngine>(volatility, curve));
        BOOST_CHECK_EXCEPTION(bond.NPV(), Error, ExpectedErrorMessage("must have exercise Date >= settlement Date"));
    }
}

BOOST_AUTO_TEST_CASE(testSwarmAndFireflyOptimizers)
{
    BOOST_TEST_MESSAGE("Testing several runs of the swarm and firefly optimizers, and their smallest populations...");

    class SquaredDistance : public CostFunction
    {
      public:
        explicit SquaredDistance(Real centre) : centre_(centre) {}
        Real value(const Array& x) const override { return DotProduct(x - centre_, x - centre_); }
        Array values(const Array& x) const override { return Array(1, value(x)); }

      private:
        Real centre_;
    };
    const Size steps = 100;
    const unsigned long seed = 42;
    const auto run = [&](OptimizationMethod& method, Size n, Real centre, Real largest)
    {
        SquaredDistance function(centre);
        NonhomogeneousBoundaryConstraint box(Array(n, -5.0), Array(n, 7.0));
        Problem problem(function, box, Array(n, 1.0));
        method.minimize(problem, EndCriteria(steps, steps - 1, 1e-10, 1e-10, 1e-10));
        BOOST_REQUIRE_EQUAL(problem.currentValue().size(), n);
        BOOST_CHECK_EQUAL(problem.functionValue(), function.value(problem.currentValue()));
        BOOST_CHECK_LT(problem.functionValue(), largest);
    };

    // the same object on another function, on more variables, then on fewer
    const auto still = ext::make_shared<TrivialInertia>();
    ParticleSwarmOptimization swarm(40, ext::make_shared<KNeighbors>(5), still, 2.05, 2.05, seed);
    FireflyAlgorithm fireflies(40, ext::make_shared<ExponentialIntensity>(1.0, 0.0, 0.01),
                               ext::make_shared<GaussianWalk>(0.1, 0.97, seed), 20, 0.7, 0.8, seed);
    for (const auto& [n, centre] : std::vector<std::pair<Size, Real>>{{2, 0.0}, {2, 3.0}, {12, 0.0}, {3, -1.0}})
    {
        run(swarm, n, centre, 0.1);
        run(fireflies, n, centre, 10.0);
    }

    // the inertia falls from the one given to its threshold, and starts again with each run
    class RecordedInertia : public DecreasingInertia
    {
      public:
        std::vector<Real> factors;
        RecordedInertia() : DecreasingInertia(0.5) {}
        void setValues() override
        {
            const Real before = sum();
            DecreasingInertia::setValues();
            factors.push_back(sum() / before);
        }

      private:
        Real sum() const
        {
            Real total = 0.0;
            for (const Array& v : *V_)
                total += Norm2(v);
            return total;
        }
    };
    const auto falling = ext::make_shared<RecordedInertia>();
    ParticleSwarmOptimization slowing(40, ext::make_shared<KNeighbors>(5), falling, 0.75, 1.5, 1.5, seed);
    for (Size k = 0; k < 2; ++k)
    {
        falling->factors.clear();
        run(slowing, 2, 0.0, 1e-6);
        BOOST_REQUIRE_EQUAL(falling->factors.size(), steps);
        for (Size i = 0; i < steps; ++i)
            BOOST_CHECK_CLOSE(falling->factors[i], 0.75 * (1.0 - 0.5 * static_cast<Real>(i) / steps), 1e-10);
    }

    // fewer clubs than particles, as many and more
    for (const Size clubs : {10, 40, 200})
    {
        ParticleSwarmOptimization inClubs(40, ext::make_shared<ClubsTopology>(3, clubs, 6, 1, 5, seed), still, 2.05,
                                          2.05, seed);
        run(inClubs, 2, 0.0, 1e-4);
    }
    BOOST_CHECK_EXCEPTION(ClubsTopology(0, 0, 0, 0, 5, seed), Error, ExpectedErrorMessage("no clubs given"));

    ParticleSwarmOptimization none(0, ext::make_shared<GlobalTopology>(), still, 2.05, 2.05, seed);
    BOOST_CHECK_EXCEPTION(run(none, 2, 0.0, 1.0), Error, ExpectedErrorMessage("no particles given"));
    const auto evolved = [&](Size agents, Size evolution)
    {
        FireflyAlgorithm(agents, ext::make_shared<ExponentialIntensity>(1.0, 0.0, 0.01),
                         ext::make_shared<GaussianWalk>(0.1, 0.97, seed), evolution, 0.7, 0.8, seed);
    };
    BOOST_CHECK_EXCEPTION(evolved(0, 0), Error, ExpectedErrorMessage("no agents given"));
    for (const Size evolution : {1, 2})
        BOOST_CHECK_EXCEPTION(evolved(40, evolution), Error, ExpectedErrorMessage("at least 3 needed"));
    evolved(40, 3);
}

BOOST_AUTO_TEST_CASE(testDigitalLegsWithoutTheNakedOption)
{
    BOOST_TEST_MESSAGE("Testing that digital legs pay their underlying coupons' rates unless told otherwise...");

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Actual365Fixed dc;
    const Handle<YieldTermStructure> curve(flatRate(today, 0.03, dc));
    const Schedule schedule(Date(16, November, 2026), Date(16, November, 2028), Period(6, Months), TARGET(), Following,
                            Following, DateGeneration::Backward, false);
    const auto euribor = ext::make_shared<Euribor6M>(curve);
    const auto tenYears = ext::make_shared<EuriborSwapIsdaFixA>(10 * Years, curve);
    const auto twoYears = ext::make_shared<EuriborSwapIsdaFixA>(2 * Years, curve);
    const auto spreadIndex = ext::make_shared<SwapSpreadIndex>("10y less 2y", tenYears, twoYears);

    const auto iborPricer = ext::make_shared<BlackIborCouponPricer>(Handle<OptionletVolatilityStructure>(
        ext::make_shared<ConstantOptionletVolatility>(today, TARGET(), Following, 0.2, dc)));
    const auto cmsPricer = ext::make_shared<LinearTsrPricer>(
        Handle<SwaptionVolatilityStructure>(
            ext::make_shared<ConstantSwaptionVolatility>(today, TARGET(), Following, 0.0075, dc, Normal)),
        Handle<Quote>(ext::make_shared<SimpleQuote>(0.01)), curve);
    const auto spreadPricer = ext::make_shared<LognormalCmsSpreadPricer>(
        cmsPricer, Handle<Quote>(ext::make_shared<SimpleQuote>(0.6)), curve, 32);

    // a leg made on memory that holds zeros, or ones, before
    const auto rates =
        [&](auto* type, const auto& index, const auto& pricer, int memory, const ext::optional<bool>& naked)
    {
        using LegType = std::remove_pointer_t<decltype(type)>;
        alignas(LegType) unsigned char room[sizeof(LegType)];
        std::memset(room, memory, sizeof room);
        auto* leg = new (room) LegType(schedule, index);
        leg->withNotionals(100.0).withPaymentDayCounter(Actual360()).withSpreads(0.01);
        leg->withCallStrikes(0.02).withCallPayoffs(0.01);
        if (naked)
            leg->withNakedOption(*naked);
        const Leg coupons = *leg;
        leg->~LegType();
        setCouponPricer(coupons, pricer);
        std::vector<Rate> result;
        for (const auto& c : coupons)
            result.push_back(ext::dynamic_pointer_cast<Coupon>(c)->rate());
        return result;
    };
    const auto check = [&](auto* type, const auto& index, const auto& pricer)
    {
        const std::vector<Rate> whole = rates(type, index, pricer, 0, false);
        const std::vector<Rate> option = rates(type, index, pricer, 0, true);
        for (int memory : {0, 1})
        {
            const std::vector<Rate> byDefault = rates(type, index, pricer, memory, ext::nullopt);
            BOOST_REQUIRE_EQUAL(byDefault.size(), whole.size());
            for (Size i = 0; i < whole.size(); ++i)
            {
                BOOST_CHECK_EQUAL(byDefault[i], whole[i]);
                BOOST_CHECK_GT(std::fabs(whole[i] - option[i]), 1e-5);
            }
        }
    };
    check(static_cast<DigitalIborLeg*>(nullptr), euribor, iborPricer);
    check(static_cast<DigitalCmsLeg*>(nullptr), tenYears, cmsPricer);
    check(static_cast<DigitalCmsSpreadLeg*>(nullptr), spreadIndex, spreadPricer);
}

BOOST_AUTO_TEST_CASE(testResultsOfExpiredInstruments)
{
    BOOST_TEST_MESSAGE("Testing what instruments report once they have expired...");

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Actual365Fixed dc;
    const Handle<YieldTermStructure> curve(flatRate(today, 0.03, dc));
    const Handle<DefaultProbabilityTermStructure> credit(ext::make_shared<FlatHazardRate>(today, 0.01, dc));
    const Schedule schedule(today - 400, today - 35, Period(6, Months), NullCalendar(), Unadjusted, Unadjusted,
                            DateGeneration::Backward, false);
    const auto gone = ext::make_shared<EuropeanExercise>(today - 35);

    // each made on memory that holds the byte before
    const auto on = [&](auto make, const auto& check)
    {
        using T = std::remove_pointer_t<decltype(make(nullptr))>;
        for (int memory : {0, 0x40})
        {
            alignas(T) unsigned char room[sizeof(T)];
            std::memset(room, memory, sizeof room);
            const std::unique_ptr<T, void (*)(T*)> instrument(make(room), [](T* made) { made->~T(); });
            BOOST_CHECK_EQUAL(instrument->NPV(), 0.0);
            check(*instrument);
        }
    };

    on([&](void* room) { return new (room) MargrabeOption(1, 1, gone); },
       [](const MargrabeOption& option)
       {
           for (Real greek : {option.delta1(), option.delta2(), option.gamma1(), option.gamma2(), option.theta()})
               BOOST_CHECK_EQUAL(greek, 0.0);
       });
    on([&](void* room) { return new (room) EverestOption(100.0, 0.0, gone); }, [](const EverestOption& option)
       { BOOST_CHECK_EXCEPTION(option.yield(), Error, ExpectedErrorMessage("yield not provided")); });
    on(
        [&](void* room)
        {
            return new (room)
                CreditDefaultSwap(Protection::Buyer, 1e6, 0.01, schedule, Following, Actual360(), true, true);
        },
        [](const CreditDefaultSwap& swap)
        {
            BOOST_CHECK_EQUAL(swap.accrualRebateNPV(), 0.0);
            BOOST_CHECK_EQUAL(swap.defaultLegNPV(), 0.0);
        });
    on(
        [&](void* room)
        {
            return new (room) CDO(0.0, 0.1, {100.0}, {credit}, Handle<OneFactorCopula>(), true, schedule, 0.05, dc, 0.4,
                                  0.0, curve, 10);
        },
        [](const CDO& cdo)
        {
            BOOST_CHECK_CLOSE(cdo.lgd(), 60.0, 1e-12);
            BOOST_CHECK_EQUAL(cdo.premiumValue(), 0.0);
            BOOST_CHECK_EQUAL(cdo.protectionValue(), 0.0);
            BOOST_CHECK_EQUAL(cdo.error(), 0);
            BOOST_CHECK_EXCEPTION(cdo.fairPremium(), Error, ExpectedErrorMessage("no fair premium for an expired CDO"));
        });
    const auto pool = ext::make_shared<Pool>();
    const auto key = NorthAmericaCorpDefaultKey(EURCurrency(), SeniorSec, Period(0, Weeks), 10.0);
    pool->add("issuer", Issuer({{key, credit}}, DefaultEventSet()), key);
    const auto basket = ext::make_shared<Basket>(schedule.startDate(), std::vector<std::string>{"issuer"},
                                                 std::vector<Real>{100.0}, pool, 0.0, 0.1);
    on([&](void* room)
       { return new (room) SyntheticCDO(basket, Protection::Seller, schedule, 0.0, 0.05, Actual360(), Following); },
       [](const SyntheticCDO& cdo)
       {
           BOOST_CHECK_EQUAL(cdo.protectionLegNPV(), 0.0);
           BOOST_CHECK_EQUAL(cdo.error(), 0);
       });
    // a forward rate agreement still knows what it paid
    const auto euribor = ext::make_shared<Euribor6M>(curve);
    const Date value(5, October, 2026), end = euribor->maturityDate(value);
    euribor->addFixing(euribor->fixingDate(value), 0.035);
    const Time years = Actual360().yearFraction(value, end);
    on([&](void* room) { return new (room) ForwardRateAgreement(euribor, value, Position::Long, 0.03, 100.0, curve); },
       [&](const ForwardRateAgreement& fra)
       {
           BOOST_CHECK_CLOSE(fra.forwardRate().rate(), 0.035, 1e-12);
           BOOST_CHECK_CLOSE(fra.amount(), 100.0 * 0.005 * years / (1.0 + 0.035 * years), 1e-9);
       });

    // a bond forward whose delivery comes before its settlement, and an asset swap on a bond that has been repaid
    const auto halfYears = [](const Date& from, const Date& to)
    {
        return Schedule(from, to, Period(6, Months), NullCalendar(), Unadjusted, Unadjusted, DateGeneration::Backward,
                        false);
    };
    const auto bond = [&](const Schedule& coupons)
    {
        const auto fixed = ext::make_shared<FixedRateBond>(0, 100.0, coupons, std::vector<Rate>{0.04}, dc);
        fixed->setPricingEngine(ext::make_shared<DiscountingBondEngine>(curve));
        return fixed;
    };
    const Schedule past = halfYears(today - 800, today - 35);
    const auto running = bond(halfYears(today - 100, today + 1000)), repaid = bond(past);
    const auto forwardOn = [&](void* room, const Date& delivery)
    {
        return new (room) BondForward(today, delivery, Position::Long, 90.0, 3, dc, NullCalendar(), Unadjusted, running,
                                      curve, curve);
    };
    const auto noForward = [](const BondForward& forward)
    {
        for (const auto price : {&BondForward::forwardPrice, &BondForward::cleanForwardPrice})
            BOOST_CHECK_EXCEPTION((forward.*price)(), Error, ExpectedErrorMessage("forward value not available"));
    };
    on([&](void* room) { return forwardOn(room, today + 2); }, noForward);
    for (const bool par : {true, false})
        on([&](void* room) { return new (room) AssetSwap(true, repaid, 95.0, euribor, 0.001, past, Actual360(), par); },
           [](const AssetSwap& swap)
           {
               BOOST_CHECK_EXCEPTION(swap.fairCleanPrice(), Error,
                                     ExpectedErrorMessage("fair clean price not available"));
               BOOST_CHECK_EXCEPTION(swap.fairNonParRepayment(), Error,
                                     ExpectedErrorMessage("fair non par repayment not available"));
           });

    on(
        [&](void* room)
        {
            return new (room) ZeroCouponSwap(Swap::Payer, 100.0, past.startDate(), past.endDate(), 104.0, euribor,
                                             NullCalendar(), Unadjusted);
        },
        [&](const ZeroCouponSwap& swap)
        {
            const std::string none = "fair fixed payment not available";
            BOOST_CHECK_EXCEPTION(swap.fairFixedPayment(), Error, ExpectedErrorMessage(none));
            BOOST_CHECK_EXCEPTION(swap.fairFixedRate(dc), Error, ExpectedErrorMessage(none));
        });

    // nor does an instrument keep what it was worth before
    const auto resultsOf = [&](Instrument& option, auto engine)
    {
        option.setPricingEngine(engine);
        BOOST_CHECK_EQUAL(option.NPV(), 5.0);
        BOOST_CHECK_EQUAL(option.errorEstimate(), 0.5);
        BOOST_CHECK_EQUAL(option.result<Real>("paths"), 1000.0);
        BOOST_CHECK(option.valuationDate() == today);
        Settings::instance().evaluationDate() = today + 91;
        BOOST_CHECK_EQUAL(option.NPV(), 0.0);
        BOOST_CHECK_EQUAL(option.errorEstimate(), 0.0);
        BOOST_CHECK(option.additionalResults().empty());
        BOOST_CHECK_THROW(static_cast<void>(option.valuationDate()), Error);
        Settings::instance().evaluationDate() = today;
    };
    MultiAssetOption onSeveral(plain(Option::Call, 100.0), ext::make_shared<EuropeanExercise>(today + 90));
    resultsOf(onSeveral, ext::make_shared<SetResults<MultiAssetOption::engine>>(today));
    OnePathOption onPaths(today + 90);
    resultsOf(onPaths, ext::make_shared<SetResults<PathMultiAssetOption::engine>>(today));

    alignas(BondForward) unsigned char room[sizeof(BondForward)];
    const std::unique_ptr<BondForward, void (*)(BondForward*)> delivery(
        forwardOn(room, today + 90), [](BondForward* made) { made->~BondForward(); });
    BOOST_CHECK_GT(delivery->forwardPrice(), 50.0);
    Settings::instance().evaluationDate() = today + 91;
    noForward(*delivery);
    Settings::instance().evaluationDate() = today;

    FxForward forward(100.0, EURCurrency(), USDCurrency(), 1.12, today + 90, true);
    forward.setPricingEngine(
        ext::make_shared<DiscountingFxForwardEngine>(curve, curve, Handle<Quote>(ext::make_shared<SimpleQuote>(1.1))));
    BOOST_CHECK_CLOSE(forward.fairForwardRate(), 1.1, 1e-12);
    BOOST_CHECK_GT(forward.npvSourceCurrency(), 1.0);
    BOOST_CHECK_GT(forward.npvTargetCurrency(), 1.0);
    Settings::instance().evaluationDate() = today + 91;
    BOOST_CHECK_EQUAL(forward.NPV(), 0.0);
    BOOST_CHECK_EQUAL(forward.npvSourceCurrency(), 0.0);
    BOOST_CHECK_EQUAL(forward.npvTargetCurrency(), 0.0);
    BOOST_CHECK_EXCEPTION(forward.fairForwardRate(), Error, ExpectedErrorMessage("fair forward rate not available"));
}

BOOST_AUTO_TEST_CASE(testInspectorsBeforeThereIsAnythingToInspect)
{
    BOOST_TEST_MESSAGE("Testing inspectors of objects that haven't been given their data yet...");

    const Date today(10, November, 2026);
    Settings::instance().evaluationDate() = today;
    const Actual365Fixed dc;
    const Handle<YieldTermStructure> curve(flatRate(today, 0.03, dc));

    // the forward measure needs its time
    const auto rate = ext::make_shared<HullWhiteForwardProcess>(curve, 0.1, 0.01);
    const G2ForwardProcess two(0.1, 0.01, 0.2, 0.01, -0.5);
    const auto heston = ext::make_shared<HestonProcess>(curve, Handle<YieldTermStructure>(flatRate(today, 0.0, dc)),
                                                        Handle<Quote>(ext::make_shared<SimpleQuote>(100.0)), 0.04, 1.0,
                                                        0.04, 0.3, -0.5);
    const std::string noTime = "no time given for the forward measure";
    BOOST_CHECK_EXCEPTION(rate->getForwardMeasureTime(), Error, ExpectedErrorMessage(noTime));
    BOOST_CHECK_EXCEPTION(rate->drift(1.0, 0.03), Error, ExpectedErrorMessage(noTime));
    BOOST_CHECK_EXCEPTION(rate->expectation(1.0, 0.03, 1.0), Error, ExpectedErrorMessage(noTime));
    BOOST_CHECK_EXCEPTION(two.drift(1.0, Array(2, 0.0)), Error, ExpectedErrorMessage(noTime));
    BOOST_CHECK_EXCEPTION(two.expectation(1.0, Array(2, 0.0), 1.0), Error, ExpectedErrorMessage(noTime));
    BOOST_CHECK_EXCEPTION(HybridHestonHullWhiteProcess(heston, rate, 0.0), Error, ExpectedErrorMessage(noTime));
    rate->setForwardMeasureTime(5.0);
    BOOST_CHECK_EQUAL(rate->getForwardMeasureTime(), 5.0);
    BOOST_CHECK_NO_THROW(rate->drift(1.0, 0.03));

    BOOST_CHECK_EXCEPTION(MultiplicativePriceSeasonality().seasonalityFactor(today), Error,
                          ExpectedErrorMessage("no seasonality factors given"));
    BOOST_CHECK_EQUAL(DeltaVolQuote(Handle<Quote>(ext::make_shared<SimpleQuote>(0.1)), DeltaVolQuote::Spot, 1.0,
                                    DeltaVolQuote::AtmFwd)
                          .delta(),
                      Null<Real>());

    // an option frozen before its first price has none, and no Greeks
    VanillaOption option(ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0),
                         ext::make_shared<EuropeanExercise>(today + 365));
    option.freeze();
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("NPV not provided"));
    BOOST_CHECK_EXCEPTION(option.delta(), Error, ExpectedErrorMessage("delta not provided"));
    BOOST_CHECK_EXCEPTION(option.vega(), Error, ExpectedErrorMessage("vega not provided"));

    // a capped year-on-year coupon that has its rate, on a pricer that no coupon has used yet
    const Handle<YoYInflationTermStructure> inflation(ext::make_shared<InterpolatedYoYInflationCurve<Linear>>(
        today, std::vector<Date>{Date(1, August, 2026), Date(1, August, 2036)}, std::vector<Rate>{0.02, 0.05}, Monthly,
        dc));
    const auto index = ext::make_shared<YYUKRPI>(inflation);
    const auto coupon = [&](const ext::shared_ptr<YoYInflationCouponPricer>& pricer)
    {
        const Date start(10, November, 2027), end(10, November, 2028);
        const auto result = ext::make_shared<CappedFlooredYoYInflationCoupon>(
            end, 100.0, start, end, 0, index, 3 * Months, CPI::Flat, dc, 1.0, 0.0, 0.03);
        result->setPricer(pricer);
        return result;
    };
    const auto pricer = [&](Volatility v)
    {
        return ext::make_shared<BlackYoYInflationCouponPricer>(
            Handle<YoYOptionletVolatilitySurface>(ext::make_shared<ConstantYoYOptionletVolatility>(
                v, 0, TARGET(), ModifiedFollowing, dc, 3 * Months, Monthly, false)),
            curve);
    };
    const auto moved = coupon(pricer(0.10));
    const Rate before = moved->rate();
    moved->setPricer(pricer(0.40));
    BOOST_CHECK_LT(moved->rate(), before);
    BOOST_CHECK_EQUAL(moved->rate(), coupon(pricer(0.40))->rate());
}

BOOST_AUTO_TEST_CASE(testPeriodsAndDatesFromText)
{
    BOOST_TEST_MESSAGE("Testing periods and dates from text of any length...");

    BOOST_CHECK_EQUAL(PeriodParser::parse("1Y6M"), Period(18, Months));
    BOOST_CHECK_EQUAL(PeriodParser::parse("2w+3D"), Period(17, Days));

    // one period after the other, as long as the text goes on
    const Integer n = 500000;
    std::string days;
    for (Integer i = 0; i < n; ++i)
        days += "1d";
    BOOST_CHECK_EQUAL(PeriodParser::parse(days), Period(n, Days));

    // a text that doesn't end with a unit is refused, however long it is
    for (const std::string& text : {std::string("1Y6"), std::string("6!"), std::string(4000000, '1')})
        BOOST_CHECK_EXCEPTION(PeriodParser::parse(text), Error, ExpectedErrorMessage("' unit"));

    // the sum, and the numbers it is made of, stay within an integer
    BOOST_CHECK_EQUAL(PeriodParser::parse("100Y1200M"), Period(2400, Months));
    BOOST_CHECK_EQUAL(PeriodParser::parse("100000000D100000000D"), Period(200000000, Days));
    BOOST_CHECK_EQUAL(PeriodParser::parse("200000000W1D"), Period(1400000001, Days));
    BOOST_CHECK_EQUAL(PeriodParser::parse("2147483647D0W"), Period(QL_MAX_INTEGER, Days));
    BOOST_CHECK_EQUAL(PeriodParser::parse("178956970Y7M"), Period(QL_MAX_INTEGER, Months));
    for (const char* text :
         {"2147483647D2147483647D", "2147483647D1D", "-2147483647W-1D", "200000000Y1M", "178956970Y8M", "8M178956970Y"})
        BOOST_CHECK_EXCEPTION(PeriodParser::parse(text), Error, ExpectedErrorMessage("too long"));

    const std::string format = "%Y-%m-%d";
    BOOST_CHECK_EQUAL(DateParser::parseFormatted("2026-11-10", format), Date(10, November, 2026));
    for (const char* text : {"", "today", "2026-13-10"})
        BOOST_CHECK_EXCEPTION(DateParser::parseFormatted(text, format), Error,
                              ExpectedErrorMessage("is not a date in the format '" + format + "'"));
}

BOOST_AUTO_TEST_CASE(testExtendedBlackVarianceSurfaceKeepsItsQuotes)
{
    BOOST_TEST_MESSAGE("Testing a volatility surface on a list of quotes that is gone...");

    const EdgeMarket market;
    const auto quote = ext::make_shared<SimpleQuote>(0.20);
    ext::shared_ptr<ExtendedBlackVarianceSurface> surface;
    {
        const std::vector<Handle<Quote>> quotes(4, Handle<Quote>(quote));
        surface = ext::make_shared<ExtendedBlackVarianceSurface>(
            market.today, NullCalendar(), std::vector<Date>{market.today + 182, market.today + 365},
            std::vector<Real>{90.0, 110.0}, quotes, market.dayCounter);
    }
    // other quotes, where the memory of the first ones may have been
    const std::vector<Handle<Quote>> others(4, Handle<Quote>(ext::make_shared<SimpleQuote>(0.50)));
    for (Volatility v : {0.30, 0.25})
    {
        quote->setValue(v);
        for (Integer days : {100, 182, 300, 365})
            BOOST_CHECK_CLOSE(surface->blackVol(market.today + days, 100.0), v, 1e-10);
    }
}

BOOST_AUTO_TEST_CASE(testGmresWhereFewVectorsHoldTheSolution)
{
    BOOST_TEST_MESSAGE("Testing GMRES where one or two vectors hold the solution...");

    const auto diagonal = [](const Array& d) { return GMRES::MatrixMult([d](const Array& x) { return d * x; }); };
    const auto check = [](const GMRESResult& result, const Array& expected, Size steps)
    {
        BOOST_CHECK_EQUAL(result.errors.size(), steps + 1);
        BOOST_CHECK_LT(result.errors.back(), 1e-14);
        for (Size i = 0; i < expected.size(); ++i)
            BOOST_CHECK_SMALL(result.x[i] - expected[i], 1e-14);
    };

    const Array ones(4, 1.0), two = {1.0, 1.0, 3.0, 3.0}, half = {1.0, 1.0, 0.0, 0.0}, inHalf = {0.0, 2.0, 0.0, 0.0};
    const Array inverse = ones / two;
    for (Size maxIter : {1, 2, 10})
        check(GMRES(diagonal(Array(4, 2.0)), maxIter, 1e-10).solve(ones), Array(4, 0.5), 1);
    check(GMRES(diagonal(two), 10, 1e-10).solve(ones), inverse, 2);
    check(GMRES(diagonal(two), 10, 1e-10).solveWithRestart(3, ones), inverse, 2);
    check(GMRES(diagonal(two), 10, 1e-10, diagonal(inverse)).solve(ones), inverse, 1);

    // a singular matrix has a solution where the right side is one of its images
    check(GMRES(diagonal(half), 10, 1e-10).solve(inHalf), inHalf, 1);
    BOOST_CHECK_EXCEPTION(GMRES(diagonal(Array(4, 0.0)), 10, 1e-10).solve(ones), Error,
                          ExpectedErrorMessage("the matrix is singular"));
    const GMRES ofRankOne([](const Array& x) { return Array({x[0] + 3.0 * x[1], 3.0 * x[0] + 9.0 * x[1]}); }, 10, 1e-8);
    check(ofRankOne.solve({1.0, 3.0}), {0.1, 0.3}, 1);

    // where it isn't there is none, though rounding may leave another vector
    for (Integer p = 1; p <= 4; ++p)
        for (Integer q = 1; q <= 4; ++q)
        {
            const GMRES::MatrixMult times = [p, q](const Array& x)
            { return Array({p * p * x[0] + p * q * x[1], p * q * x[0] + q * q * x[1]}); };
            for (Integer i = -3; i <= 3; ++i)
                for (Integer j = -3; j <= 3; ++j)
                    if (i * q != j * p)
                        for (Size maxIter : {2, 10, 100})
                            for (Size cycles : {1, 3})
                                BOOST_CHECK_THROW(
                                    GMRES(times, maxIter, 1e-8)
                                        .solveWithRestart(cycles, {static_cast<Real>(i), static_cast<Real>(j)}),
                                    Error);
        }

    // nor is there one where a number that is given isn't finite, or the right side's norm isn't
    const auto refuses = [&](const Array& d, const Array& b, const Array& x0)
    {
        const GMRES gmres(diagonal(d), 10, 1e-10);
        BOOST_CHECK_EXCEPTION(gmres.solve(b, x0), Error, ExpectedErrorMessage("could not converge"));
        BOOST_CHECK_EXCEPTION(gmres.solveWithRestart(3, b, x0), Error, ExpectedErrorMessage("could not converge"));
    };
    for (Real number : {std::numeric_limits<Real>::quiet_NaN(), std::numeric_limits<Real>::infinity()})
    {
        const Array with = {1.0, number, 1.0, 1.0};
        refuses(two, with, Array());
        refuses(with, ones, Array());
        refuses(two, ones, with);
    }
    refuses(two, Array(4, 1e200), Array());

    // a solution is worth what its last error says, on matrices whose entries lie decades apart
    const MersenneTwisterUniformRng random(42);
    Size solved = 0;
    const Size systems = 1000;
    for (Size k = 0; k < systems; ++k)
    {
        const Size n = 2 + k % 7;
        Matrix matrix(n, n);
        Array b(n);
        for (Size i = 0; i < n; ++i)
        {
            b[i] = random.nextReal() - 0.5;
            for (Size j = 0; j < n; ++j)
                matrix[i][j] = (random.nextReal() - 0.5) * std::pow(10.0, -6.0 * random.nextReal());
        }
        const Real tolerance = 1e-12;
        try
        {
            const GMRESResult result = GMRES([&](const Array& x) { return matrix * x; }, 30, tolerance).solve(b);
            ++solved;
            BOOST_CHECK_LT(Norm2(b - matrix * result.x), 1.5 * tolerance * Norm2(b));
        }
        catch (const Error&)
        {
        }
    }
    BOOST_CHECK_GT(solved, 8 * systems / 10);
}

BOOST_AUTO_TEST_CASE(testTwoAssetEngineOnAnotherPayoff)
{
    BOOST_TEST_MESSAGE("Testing the finite-difference engine for two assets on a payoff that isn't a basket's...");

    const EdgeMarket market;
    MultiAssetOption option(plain(Option::Call, 100.0), ext::make_shared<EuropeanExercise>(market.today + 365));
    option.setPricingEngine(
        ext::make_shared<Fd2dBlackScholesVanillaEngine>(market.process(), market.process(), 0.5, 10, 10, 5));
    BOOST_CHECK_EXCEPTION(option.NPV(), Error, ExpectedErrorMessage("payoff not a basket payoff"));
}

BOOST_AUTO_TEST_CASE(testRangeAccrualCouponsByTheirObservationDates)
{
    BOOST_TEST_MESSAGE("Testing range accrual coupons by the number of their observation dates...");

    const EdgeMarket market;
    const auto index = ext::make_shared<Euribor6M>(market.riskFree);
    const Date start = market.today + 30, end = start + 180;
    const auto coupon = [&](const std::vector<Date>& dates)
    {
        return ext::make_shared<RangeAccrualFloatersCoupon>(end, 1.0, index, dates.front(), dates.back(), 2,
                                                            Actual360(), 1.0, 0.0, dates.front(), dates.back(),
                                                            Schedule(dates), 0.01, 0.05);
    };
    BOOST_CHECK_EXCEPTION(coupon({start}), Error, ExpectedErrorMessage("needs a start and an end date"));

    // without a date in between there is a coupon, but no rate
    const auto smile = ext::make_shared<FlatSmileSection>(0.5, 0.2, Actual365Fixed(), 0.03);
    const auto pricer = ext::make_shared<RangeAccrualPricerByBgm>(1.0, smile, smile, false, false);
    const auto none = coupon({start, end}), one = coupon({start, start + 90, end});
    BOOST_CHECK_EQUAL(none->observationsNo(), 0);
    BOOST_CHECK_EQUAL(one->observationsNo(), 1);
    BOOST_CHECK_EQUAL(none->priceWithoutOptionality(market.riskFree), one->priceWithoutOptionality(market.riskFree));
    none->setPricer(pricer);
    one->setPricer(pricer);
    BOOST_CHECK_EXCEPTION(none->rate(), Error,
                          ExpectedErrorMessage("no observation date between the start and the end date"));
    BOOST_CHECK(std::isfinite(one->rate()));

    // a leg is made of its coupons alone
    const Schedule schedule(start, start + 2 * Years, 6 * Months, NullCalendar(), Unadjusted, Unadjusted,
                            DateGeneration::Forward, false);
    const Leg leg = RangeAccrualLeg(schedule, index)
                        .withNotionals(100.0)
                        .withPaymentDayCounter(Actual360())
                        .withLowerTriggers(0.01)
                        .withUpperTriggers(0.05)
                        .withObservationTenor(1 * Months);
    BOOST_CHECK_EQUAL(leg.size(), schedule.size() - 1);
    for (const auto& flow : leg)
        BOOST_CHECK(flow != nullptr);
}

BOOST_AUTO_TEST_CASE(testNullDateIsADayOf1899)
{
    BOOST_TEST_MESSAGE("Testing a null date's year, month and day...");

    const Date none;
    BOOST_CHECK_EQUAL(none.year(), 1899);
    BOOST_CHECK_EQUAL(none.month(), December);
#ifndef QL_HIGH_RESOLUTION_DATE
    BOOST_CHECK_EQUAL(none.dayOfMonth(), 31);
    BOOST_CHECK_EQUAL(none.dayOfYear(), 365);
    for (const Calendar& calendar : {Calendar(TARGET()), Calendar(Romania())})
        BOOST_CHECK(!calendar.isBusinessDay(none));
#endif

    // the end-of-month convention moves the dates a schedule generates, and this rule generates none
    const Date from(31, January, 2025), to(30, January, 2026);
    const auto zeroSchedule = [&](bool endOfMonth)
    { return Schedule(from, to, 3 * Months, TARGET(), Following, Following, DateGeneration::Zero, endOfMonth); };
    BOOST_CHECK_EXCEPTION(zeroSchedule(true), Error,
                          ExpectedErrorMessage("endOfMonth convention incompatible with Zero date generation rule"));
    BOOST_CHECK(zeroSchedule(false).dates() == (std::vector<Date>{from, to}));
}

BOOST_AUTO_TEST_CASE(testObjectsOfAnotherType)
{
    BOOST_TEST_MESSAGE("Testing classes given an object of another type than they need...");

    const EdgeMarket market;
    const auto refused = [](const std::function<void()>& f, const std::string& message)
    { BOOST_CHECK_EXCEPTION(f(), Error, ExpectedErrorMessage(message)); };

    // the payoff of an option on one asset
    OneAssetOption option(ext::make_shared<NullPayoff>(), ext::make_shared<EuropeanExercise>(market.today + 365));
    option.setPricingEngine(ext::make_shared<FdOrnsteinUhlenbeckVanillaEngine>(
        ext::make_shared<OrnsteinUhlenbeckProcess>(1.0, 0.2, 1.0, 1.0), market.riskFree.currentLink(), 10, 10));
    refused([&] { option.NPV(); }, "non-striked payoff given");

    // the flows of a swap's legs
    const auto index = ext::make_shared<Euribor6M>(market.riskFree);
    const Schedule schedule = MakeSchedule()
                                  .from(Date(15, December, 2026))
                                  .to(Date(15, December, 2028))
                                  .withTenor(6 * Months)
                                  .withCalendar(TARGET());
    const Leg fixed = FixedRateLeg(schedule).withNotionals(100.0).withCouponRates(0.05, market.dayCounter);
    const Leg floating = IborLeg(schedule, index).withNotionals(100.0);
    const Leg redemption(1, ext::make_shared<Redemption>(100.0, schedule.endDate()));
    const auto irregular = [&](const Leg& fixedLeg, const Leg& floatingLeg)
    {
        IrregularSwap::arguments arguments;
        IrregularSwap(IrregularSwap::Payer, fixedLeg, floatingLeg).setupArguments(&arguments);
        return arguments.fixedCoupons.size() + arguments.floatingCoupons.size();
    };
    BOOST_CHECK_EQUAL(irregular(fixed, floating), 8);
    refused([&] { irregular(redemption, floating); }, "the fixed leg's flow 0 is not a fixed-rate coupon");
    refused([&] { irregular(fixed, redemption); }, "the floating leg's flow 0 is not an Ibor coupon");
    refused([&] { IborLegCashFlows(redemption, market.riskFree); }, "FloatingLeg CashFlow is no Coupon.");
    refused([&] { IborLegCashFlows(Leg(), market.riskFree); }, "no floating-rate cash flow given");

    // a bond's flows end with what it repays
    const auto bond = ext::make_shared<FixedRateBond>(0, 100.0, schedule, std::vector<Rate>{0.05}, market.dayCounter);
    const AssetSwap assetSwap(true, bond, 100.0, index, 0.0);
    AssetSwap::arguments assetSwapArguments;
    refused([&] { assetSwap.setupArguments(&assetSwapArguments); }, "is not a fixed-rate coupon");

    // the state a market model's rates start from
    const std::vector<Time> rateTimes = {1.0, 2.0, 3.0, 4.0};
    const std::vector<Rate> rates(3, 0.05);
    const EvolutionDescription evolution(rateTimes);
    const auto model = ext::make_shared<FlatVol>(std::vector<Volatility>(3, 0.1),
                                                 ext::make_shared<ExponentialForwardCorrelation>(rateTimes, 0.5, 0.2),
                                                 evolution, 3, rates, std::vector<Spread>(3, 0.0));
    LMMCurveState state(rateTimes);
    state.setOnForwardRates(rates);
    const MTBrownianGeneratorFactory generators(42);
    LogNormalCotSwapRatePc coterminal(model, generators, terminalMeasure(evolution));
    refused([&] { coterminal.setInitialState(state); }, "the state has no coterminal swap rates");
    LogNormalCmSwapRatePc constantMaturity(2, model, generators, terminalMeasure(evolution));
    refused([&] { constantMaturity.setInitialState(state); }, "the state has no constant-maturity swap rates");

    // the volatilities a calibration to constant-maturity swaps moves
    Handle<SwaptionVolatilityStructure> constant(ext::make_shared<ConstantSwaptionVolatility>(
        market.today, NullCalendar(), ModifiedFollowing, 0.20, market.dayCounter));
    const Handle<Quote> spread(ext::make_shared<SimpleQuote>(0.0));
    const auto pricer = ext::make_shared<LinearTsrPricer>(constant, Handle<Quote>(ext::make_shared<SimpleQuote>(0.01)));
    auto cmsMarket = ext::make_shared<CmsMarket>(
        std::vector<Period>{5 * Years},
        std::vector<ext::shared_ptr<SwapIndex>>{ext::make_shared<EuriborSwapIsdaFixA>(10 * Years, market.riskFree)},
        index, std::vector<std::vector<Handle<Quote>>>(1, std::vector<Handle<Quote>>(2, spread)),
        std::vector<ext::shared_ptr<CmsCouponPricer>>{pricer}, market.riskFree);
    CmsMarketCalibration calibration(constant, cmsMarket, Matrix(1, 1, 1.0), CmsMarketCalibration::OnSpread);
    refused(
        [&]
        {
            calibration.compute(ext::make_shared<EndCriteria>(10, 5, 1e-6, 1e-6, 1e-6), ext::make_shared<Simplex>(0.1),
                                Array({0.5, 0.01}), true);
        },
        "a CMS calibration needs a SABR swaption volatility cube");
}

BOOST_AUTO_TEST_CASE(testPriceShapesThatEndBeforeTheOption)
{
    BOOST_TEST_MESSAGE(
        "Testing the engines for power and storage options on a price shape that ends before the option...");

    const EdgeMarket market;
    const Integer life = 40;
    const auto curve = market.riskFree.currentLink();
    const auto ouProcess = ext::make_shared<ExtendedOrnsteinUhlenbeckProcess>(1.0, 0.5, 3.0, [](Real) { return 3.0; });
    const auto shapeTo = [&](Integer days)
    {
        auto shape = ext::make_shared<FdmExpExtOUInnerValueCalculator::Shape>();
        for (Integer day = 1; day <= days; ++day)
            shape->emplace_back(market.dayCounter.yearFraction(market.today, market.today + day), 0.01 * day);
        return shape;
    };

    // an option on a price that jumps takes the shape at its expiry, and a storage on each day it can be filled or
    // emptied
    VanillaOption option(plain(Option::Call, 20.0), ext::make_shared<EuropeanExercise>(market.today + life));
    std::vector<Date> lastDays;
    for (Integer day = life - 5; day <= life; ++day)
        lastDays.push_back(market.today + day);
    VanillaStorageOption storage(ext::make_shared<BermudanExercise>(lastDays), 3.0, 1.0, 1.0);
    const auto onTheOption = [&](Integer days)
    {
        option.setPricingEngine(ext::make_shared<FdExtOUJumpVanillaEngine>(
            ext::make_shared<ExtOUWithJumpsProcess>(ouProcess, 0.0, 5.0, 1.0, 2.0), curve, 5, 20, 5, shapeTo(days)));
        return option.NPV();
    };
    const auto onTheStorage = [&](Integer days)
    {
        storage.setPricingEngine(
            ext::make_shared<FdSimpleExtOUStorageEngine>(ouProcess, curve, 5, 20, Null<Size>(), shapeTo(days)));
        return storage.NPV();
    };
    const std::vector<std::function<Real(Integer)>> prices = {onTheOption, onTheStorage};
    for (const auto& price : prices)
    {
        const Real expected = price(life);
        BOOST_CHECK_GT(expected, 0.0);
        BOOST_CHECK_EQUAL(price(life + 20), expected);
        for (const Integer days : {0, 1, life - 1})
            BOOST_CHECK_EXCEPTION(price(days), Error,
                                  ExpectedErrorMessage("no value of the shape given at or after time"));
    }
}

BOOST_AUTO_TEST_CASE(testFixedVolatilityOfARateThatIsFixed)
{
    BOOST_TEST_MESSAGE("Testing the fixed volatility model on rates that are fixed already...");

    const std::vector<Time> times = {0.0, 0.5, 1.0, 1.5};
    const LmFixedVolatilityModel model(Array({0.20, 0.18, 0.16, 0.14}), times);
    for (const Time t : {0.0, 0.25, 0.5, 0.75, 1.0, 1.25, 1.5})
    {
        const Array expected = model.volatility(t);
        for (Size i = 0; i < times.size(); ++i)
            BOOST_CHECK_EQUAL(model.volatility(i, t, Array()), expected[i]);
    }
}

BOOST_AUTO_TEST_CASE(testSwapEnginesAfterTheLastPayment)
{
    BOOST_TEST_MESSAGE("Testing engines for swaps whose curves start after the swap's last payment...");

    // a year's swap that ends tomorrow
    const EdgeMarket market;
    const Date last = market.today + 1;
    const auto index = ext::make_shared<Euribor6M>(market.riskFree);
    const ext::shared_ptr<VanillaSwap> swap =
        MakeVanillaSwap(Period(1, Years), index, 0.03).withEffectiveDate(Date(11, November, 2025));
    BOOST_REQUIRE(swap->maturityDate() == last);
    for (const auto& flow : swap->floatingLeg())
        index->addFixing(ext::dynamic_pointer_cast<FloatingRateCoupon>(flow)->fixingDate(), 0.025);

    // the payments of a tree's first day count where the settings ask for them, and there are none after it
    Settings::instance().includeTodaysCashFlows() = true;
    const auto onATreeFrom = [&](const Date& start)
    {
        const Handle<YieldTermStructure> curve(flatRate(start, 0.03, market.dayCounter));
        swap->setPricingEngine(
            ext::make_shared<TreeVanillaSwapEngine>(ext::make_shared<HullWhite>(curve), TimeGrid(1.0, 10)));
        return swap->NPV();
    };
    BOOST_CHECK_SMALL(onATreeFrom(last) - (swap->floatingLeg().back()->amount() - swap->fixedLeg().back()->amount()),
                      1.0e-12);
    BOOST_CHECK_EXCEPTION(onATreeFrom(last + 1), Error,
                          ExpectedErrorMessage("no reset or payment on or after November 12th, 2026"));

    // nor is there anything to lose by a default once the default curve starts
    swap->setPricingEngine(ext::make_shared<DiscountingSwapEngine>(market.riskFree));
    const Real withoutDefault = swap->NPV();
    BOOST_CHECK(withoutDefault != 0.0);
    for (const Date& start : {last, last + 1})
    {
        swap->setPricingEngine(ext::make_shared<CounterpartyAdjSwapEngine>(
            market.riskFree, 0.2,
            Handle<DefaultProbabilityTermStructure>(ext::make_shared<FlatHazardRate>(start, 0.02, market.dayCounter)),
            0.4));
        BOOST_CHECK_EQUAL(swap->NPV(), withoutDefault);
    }
}

BOOST_AUTO_TEST_CASE(testDensitiesAndMapsOutsideTheirTimes)
{
    BOOST_TEST_MESSAGE(
        "Testing a local volatility's density before its start and a collocating model after its end...");

    const EdgeMarket market;
    const Real x = std::log(100.0);
    const LocalVolRNDCalculator density(
        market.spot.currentLink(), market.riskFree.currentLink(), market.dividend.currentLink(),
        ext::make_shared<LocalConstantVol>(market.today, 0.2, market.dayCounter), ext::make_shared<TimeGrid>(1.0, 10));
    BOOST_CHECK_CLOSE(density.cdf(density.invcdf(0.5, 0.5), 0.5), 0.5, 0.1);
    BOOST_CHECK_EXCEPTION(density.cdf(x, -0.1), Error, ExpectedErrorMessage("negative time (-0.1) given"));
    BOOST_CHECK_EXCEPTION(density.invcdf(0.5, -0.1), Error, ExpectedErrorMessage("negative time (-0.1) given"));

    const auto process = ext::make_shared<SquareRootProcess>(0.06, 1.0, 0.2, 0.09);
    const std::vector<Date> maturities = {market.today + 180, market.today + 365};
    const SquareRootCLVModel model(market.process(), process, maturities, 5);
    const auto mapping = model.g();
    for (const Date& maturity : maturities)
        BOOST_CHECK_CLOSE(
            mapping(market.dayCounter.yearFraction(market.today, maturity), model.collocationPointsX(maturity)[2]),
            model.collocationPointsY(maturity)[2], 1.0e-8);
    const char* const outside = "extrapolation to large or small t is not allowed";
    for (const Time t : {0.1, 1.1, 50.0})
        BOOST_CHECK_EXCEPTION(mapping(t, 4.0), Error, ExpectedErrorMessage(outside));
    const auto withoutMaturities = SquareRootCLVModel(market.process(), process, {}, 5).g();
    for (const Time t : {0.0, 1.0})
        BOOST_CHECK_EXCEPTION(withoutMaturities(t, 4.0), Error, ExpectedErrorMessage(outside));
}

BOOST_AUTO_TEST_CASE(testSizesOfZero)
{
    BOOST_TEST_MESSAGE("Testing classes and functions given a size or a step of 0...");

    const EdgeMarket market;
    const auto refused = [](const std::function<void()>& f, const std::string& message)
    { BOOST_CHECK_EXCEPTION(f(), Error, ExpectedErrorMessage(message)); };

    // the resets of a coupon
    const auto index = ext::make_shared<Euribor3M>(market.riskFree);
    const Schedule schedule = MakeSchedule()
                                  .from(Date(15, December, 2026))
                                  .to(Date(15, December, 2028))
                                  .withTenor(3 * Months)
                                  .withCalendar(TARGET());
    refused([&] { MultipleResetsLeg(schedule, index, 0); }, "no resets per coupon provided");
    refused([&] { MultipleResetsSwap(Swap::Payer, 100.0, schedule, 0.03, market.dayCounter, schedule, index, 0); },
            "no resets per coupon provided");

    // the bins of a model's paths
    const Handle<LocalVolTermStructure> localVol(
        ext::make_shared<LocalConstantVol>(market.today, 0.2, market.dayCounter));
    refused(
        [&]
        {
            HestonSLVMCModel(localVol, Handle<HestonModel>(market.heston()),
                             ext::make_shared<MTBrownianGeneratorFactory>(42), market.today + 30, 365, 20, 19);
        },
        "at least a path for each of the 20 bins needed, 19 given");

    // the short rates in a long one
    const std::vector<Time> shortTimes = {0.5, 1.0, 1.5, 2.0, 2.5}, longTimes = {0.5, 1.5, 2.5};
    std::vector<PiecewiseConstantAbcdVariance> variances;
    for (Size i = 0; i < 2; ++i)
        variances.emplace_back(0.0, 0.2, 1.0, 0.15, i, longTimes);
    refused([&] { VolatilityInterpolationSpecifierabcd(0, 0, variances, shortTimes); }, "no period given");
    refused([&] { VolatilityInterpolationSpecifierabcd(5, 0, {}, shortTimes); }, "no variances given");
    VolatilityInterpolationSpecifierabcd specifier(2, 0, variances, shortTimes);
    const EvolutionDescription evolution(shortTimes);
    auto state = ext::make_shared<LMMCurveState>(shortTimes);
    state->setOnForwardRates(std::vector<Rate>(4, 0.05));
    const auto calibrate = [&](Size period, Size iterations, const std::vector<Volatility>& capletVols)
    {
        Real deformation, swaptionError, improvement;
        Size iterationsDone;
        std::vector<Matrix> pseudoRoots;
        std::vector<Real> scales;
        Matrix volatilities;
        capletSwaptionPeriodicCalibration(
            evolution, ext::make_shared<ExponentialForwardCorrelation>(shortTimes, 0.5, 0.2), specifier, capletVols,
            state, 0.0, 1.0, 2, period, 100, 1e-8, 10, 1e-5, iterations, 1e-5, deformation, swaptionError, pseudoRoots,
            scales, iterationsDone, improvement, volatilities);
    };
    refused([&] { calibrate(0, 30, std::vector<Volatility>(4, 0.2)); }, "no period given");
    refused([&] { calibrate(2, 0, std::vector<Volatility>(4, 0.2)); }, "no iterations for the period given");
    refused([&] { calibrate(2, 30, {}); }, "no caplet volatilities given");

    // the time between two exercises, and an engine's step
    refused([&] { SwingExercise(market.today, market.today + 1, 0); }, "no time between two exercises given");
    BOOST_CHECK_EQUAL(SwingExercise(market.today, market.today + 1, 3600 * 6).dates().size(), 8);
    refused([&] { IntegralCDOEngine(market.riskFree, 0 * Days); }, "positive integration step expected, 0D given");
    refused([&] { IntegralNtdEngine(0 * Months, market.riskFree); }, "positive integration step expected, 0M given");
    const Handle<DefaultProbabilityTermStructure> credit(
        ext::make_shared<FlatHazardRate>(market.today, 0.02, market.dayCounter));
    const auto cdo = [&](const std::vector<Real>& nominals, const Schedule& premiums, const Period& step)
    {
        CDO(0.0, 0.1, nominals, {credit}, Handle<OneFactorCopula>(), true, premiums, 0.05, market.dayCounter, 0.4, 0.0,
            market.riskFree, 10, step);
    };
    refused([&] { cdo({100.0}, schedule, 0 * Years); }, "positive integration step expected, 0Y given");
    refused([&] { cdo({}, schedule, 1 * Months); }, "no nominals given");
    refused([&] { cdo({100.0}, Schedule(), 1 * Months); }, "no premium schedule given");
}

BOOST_AUTO_TEST_CASE(testListsOfDifferentLengths)
{
    BOOST_TEST_MESSAGE("Testing classes given lists of different lengths for the same strikes, hours or rates...");

    const EdgeMarket market;
    const auto refused = [](const std::function<void()>& f, const std::string& message)
    { BOOST_CHECK_EXCEPTION(f(), Error, ExpectedErrorMessage(message)); };
    const auto accepted = [](const std::function<void()>& f) { BOOST_CHECK_NO_THROW(f()); };

    // a smile's volatilities, one for each strike, as numbers and as quotes
    const Date expiry = market.today + 180;
    const Real forward = 0.03;
    const auto strikes = [](Size n)
    {
        std::vector<Rate> s;
        for (Size i = 0; i < n; ++i)
            s.push_back(0.01 + 0.01 * i);
        return s;
    };
    const Handle<Quote> forwardQuote = makeQuoteHandle(forward), atm = makeQuoteHandle(0.2);
    using Section = std::function<void(Size, Size)>;
    const std::vector<Section> sections = {
        [&](Size s, Size v)
        {
            SabrInterpolatedSmileSection(expiry, forward, strikes(s), false, 0.2, std::vector<Volatility>(v, 0.2), 0.1,
                                         0.5, 0.3, 0.0);
        },
        [&](Size s, Size v)
        {
            SabrInterpolatedSmileSection(expiry, forwardQuote, strikes(s), false, atm,
                                         std::vector<Handle<Quote>>(v, atm), 0.1, 0.5, 0.3, 0.0);
        },
        [&](Size s, Size v)
        {
            NoArbSabrInterpolatedSmileSection(expiry, forward, strikes(s), false, 0.2, std::vector<Volatility>(v, 0.2),
                                              0.1, 0.5, 0.3, 0.0);
        },
        [&](Size s, Size v)
        {
            NoArbSabrInterpolatedSmileSection(expiry, forwardQuote, strikes(s), false, atm,
                                              std::vector<Handle<Quote>>(v, atm), 0.1, 0.5, 0.3, 0.0);
        },
        [&](Size s, Size v)
        {
            ZabrInterpolatedSmileSection<ZabrShortMaturityLognormal>(
                expiry, forward, strikes(s), false, 0.2, std::vector<Volatility>(v, 0.2), 0.1, 0.5, 0.3, 0.0, 1.0);
        },
        [&](Size s, Size v)
        {
            ZabrInterpolatedSmileSection<ZabrShortMaturityLognormal>(expiry, forwardQuote, strikes(s), false, atm,
                                                                     std::vector<Handle<Quote>>(v, atm), 0.1, 0.5, 0.3,
                                                                     0.0, 1.0);
        },
        [&](Size s, Size v)
        {
            SviInterpolatedSmileSection(expiry, forward, strikes(s), false, 0.2, std::vector<Volatility>(v, 0.2), 0.04,
                                        0.1, 0.1, 0.0, 0.0, false, false, false, false, false);
        },
        [&](Size s, Size v)
        {
            SviInterpolatedSmileSection(expiry, forwardQuote, strikes(s), false, atm,
                                        std::vector<Handle<Quote>>(v, atm), 0.04, 0.1, 0.1, 0.0, 0.0, false, false,
                                        false, false, false);
        }};
    for (const Section& section : sections)
    {
        accepted([&] { section(5, 5); });
        refused([&] { section(5, 4); }, "5 strikes and 4 volatilities given");
        refused([&] { section(4, 5); }, "4 strikes and 5 volatilities given");
    }
    const std::vector<Section> interpolated = {
        [&](Size s, Size v) { InterpolatedSmileSection<Linear>(0.5, strikes(s), std::vector<Real>(v, 0.1), forward); },
        [&](Size s, Size v)
        { InterpolatedSmileSection<Linear>(0.5, strikes(s), std::vector<Handle<Quote>>(v, atm), forwardQuote); },
        [&](Size s, Size v)
        { InterpolatedSmileSection<Linear>(expiry, strikes(s), std::vector<Real>(v, 0.1), forward); },
        [&](Size s, Size v)
        { InterpolatedSmileSection<Linear>(expiry, strikes(s), std::vector<Handle<Quote>>(v, atm), forwardQuote); }};
    for (const Section& section : interpolated)
    {
        accepted([&] { section(5, 5); });
        refused([&] { section(5, 4); }, "5 strikes and 4 standard deviations given");
        refused([&] { section(4, 5); }, "4 strikes and 5 standard deviations given");
    }

    // a plant's prices of fuel, one for each of power
    const auto plant = [&](Size fuel, Size power)
    {
        DynProgVPPIntrinsicValueEngine(std::vector<Real>(fuel, 20.0), std::vector<Real>(power, 40.0), 1.0,
                                       market.riskFree.currentLink());
    };
    accepted([&] { plant(48, 48); });
    accepted([&] { plant(49, 48); });
    refused([&] { plant(47, 48); }, "48 fuel prices needed, 47 given");

    // market models: what goes with three rates
    const std::vector<Time> rateTimes = {0.5, 1.0, 1.5, 2.0};
    const auto times = [&](Size n) { return std::vector<Time>(rateTimes.begin() + 1, rateTimes.begin() + 1 + n); };
    const auto halves = [](Size n) { return std::vector<Real>(n, 0.5); };
    const auto payoffs = [](Size n)
    { return std::vector<ext::shared_ptr<Payoff>>(n, ext::make_shared<PlainVanillaPayoff>(Option::Call, 0.05)); };
    const auto strikedPayoffs = [](Size n)
    {
        return std::vector<ext::shared_ptr<StrikedTypePayoff>>(
            n, ext::make_shared<PlainVanillaPayoff>(Option::Call, 0.05));
    };
    const Handle<YieldTermStructure> curve = market.riskFree;
    accepted([&] { FlatVolFactory(0.5, 0.2, times(3), halves(3), curve, 0.0); });
    refused([&] { FlatVolFactory(0.5, 0.2, times(3), halves(2), curve, 0.0); }, "3 times and 2 volatilities given");
    refused([&] { FlatVolFactory(0.5, 0.2, times(2), halves(3), curve, 0.0); }, "2 times and 3 volatilities given");
    const std::vector<Matrix> pseudoRoots(3, Matrix(3, 1, 0.1));
    accepted([&] { PseudoRootFacade(pseudoRoots, rateTimes, halves(3), halves(3)); });
    refused([&] { PseudoRootFacade(pseudoRoots, rateTimes, halves(2), halves(3)); },
            "mismatch between number of rates (3) and initial rates (2)");
    accepted([&] { BermudanSwaptionExerciseValue(rateTimes, payoffs(3)); });
    refused([&] { BermudanSwaptionExerciseValue(rateTimes, payoffs(2)); }, "3 payoffs needed, 2 given");
    const auto redemption = [&](Size multipliers)
    {
        MultiStepTarn(rateTimes, halves(3), halves(3), times(3), times(3), 0.1, halves(3), halves(multipliers),
                      halves(3));
    };
    accepted([&] { redemption(3); });
    refused([&] { redemption(2); }, "missized multipliers");

    // swaps, by the lengths of the fixed accruals, the floating ones and the payment times
    const std::vector<std::function<void(Size, Size, Size)>> swaps = {
        [&](Size a, Size b, Size c) { MultiStepSwap(rateTimes, halves(a), halves(b), times(c), 0.05); },
        [&](Size a, Size b, Size c) { MultiStepCoinitialSwaps(rateTimes, halves(a), halves(b), times(c), 0.05); },
        [&](Size a, Size b, Size c) { MultiStepCoterminalSwaps(rateTimes, halves(a), halves(b), times(c), 0.05); },
        [&](Size a, Size b, Size c) { OneStepCoinitialSwaps(rateTimes, halves(a), halves(b), times(c), 0.05); },
        [&](Size a, Size b, Size c) { OneStepCoterminalSwaps(rateTimes, halves(a), halves(b), times(c), 0.05); }};
    for (const auto& swap : swaps)
    {
        accepted([&] { swap(3, 3, 3); });
        refused([&] { swap(2, 3, 3); }, "3 fixed accruals needed, 2 given");
        refused([&] { swap(3, 2, 3); }, "3 floating accruals needed, 2 given");
        refused([&] { swap(3, 3, 2); }, "3 payment times needed, 2 given");
    }

    // caplets and forwards, by the lengths of the accruals, the payment times and the payoffs or strikes
    const std::vector<std::function<void(Size, Size, Size)>> oneByOne = {
        [&](Size a, Size b, Size c) { MultiStepOptionlets(rateTimes, halves(a), times(b), payoffs(c)); },
        [&](Size a, Size b, Size c) { OneStepOptionlets(rateTimes, halves(a), times(b), payoffs(c)); },
        [&](Size a, Size b, Size c) { MultiStepForwards(rateTimes, halves(a), times(b), halves(c)); },
        [&](Size a, Size b, Size c) { OneStepForwards(rateTimes, halves(a), times(b), halves(c)); }};
    for (const auto& product : oneByOne)
    {
        accepted([&] { product(3, 3, 3); });
        accepted([&] { product(3, 3, 2); });
        refused([&] { product(2, 3, 3); }, "3 accruals needed, 2 given");
        refused([&] { product(3, 2, 3); }, "3 payment times needed, 2 given");
        refused([&] { product(3, 3, 4); }, "5 rate times needed, 4 given");
    }
    const auto swaptions = [&](Size b, Size c)
    { MultiStepCoterminalSwaptions(rateTimes, times(b), strikedPayoffs(c)); };
    accepted([&] { swaptions(3, 3); });
    refused([&] { swaptions(2, 3); }, "3 payment times needed, 2 given");
    refused([&] { swaptions(3, 2); }, "3 payoffs needed, 2 given");
    const auto ratchet = [&](Size a, Size b)
    { MultiStepRatchet(rateTimes, halves(a), times(b), 1.0, 1.0, 0.0, 0.0, 0.05); };
    accepted([&] { ratchet(3, 3); });
    refused([&] { ratchet(2, 3); }, "3 accruals needed, 2 given");
    refused([&] { ratchet(3, 2); }, "3 payment times needed, 2 given");
}

BOOST_AUTO_TEST_CASE(testIterationsOnAnyNumbers)
{
    BOOST_TEST_MESSAGE("Testing that iterations end on numbers that aren't finite and in boxes without a width...");

    const auto refused = [](const std::function<void()>& f, const std::string& message)
    { BOOST_CHECK_EXCEPTION(f(), Error, ExpectedErrorMessage(message)); };
    const Real notANumber = std::numeric_limits<Real>::quiet_NaN();

    // singular values, by themselves and in a regression, and eigenvalues
    Matrix matrix(4, 2, 1.0);
    for (Size i = 0; i < 4; ++i)
        matrix[i][1] = Real(i);
    BOOST_CHECK_CLOSE(SVD(matrix).cond(), std::sqrt((9.0 + std::sqrt(61.0)) / (9.0 - std::sqrt(61.0))), 1.0e-10);
    matrix[2][1] = notANumber;
    refused([&] { SVD svd(matrix); }, "a singular value hasn't converged");
    refused([&]
            { LinearRegression(std::vector<Real>{1.0, 2.0, notANumber, 4.0}, std::vector<Real>{1.0, 2.5, 3.0, 4.5}); },
            "a singular value hasn't converged");
    refused(
        [&]
        {
            LinearRegression(std::vector<Real>{1.0, 2.0, std::numeric_limits<Real>::infinity(), 4.0},
                             std::vector<Real>{1.0, 2.5, 3.0, 4.5});
        },
        "a singular value hasn't converged");
    Matrix besideZeros(3, 2, 0.0), large(2, 2, 0.0);
    besideZeros[0][1] = 2.0;
    besideZeros[1][1] = 1.0;
    besideZeros[2][1] = notANumber;
    refused([&] { SVD svd(besideZeros); }, "a singular value hasn't converged");
    large[0][1] = 1.0e307;
    large[1][0] = 1.0e308;
    large[1][1] = 1.5e308;
    refused([&] { SVD svd(large); }, "a singular value hasn't converged");
    const Matrix nothing;
    refused([&] { SVD svd(nothing); }, "null matrix given");
    // the powers up to the eleventh, over and over: a matrix of rank 12, whose singular values take more steps
    Matrix powers(200, 200);
    Real sumOfSquares = 0.0;
    for (Size i = 0; i < powers.rows(); ++i)
        for (Size j = 0; j < powers.columns(); ++j)
        {
            powers[i][j] = std::pow((i + 1.0) / Real(powers.rows()), Integer(j % 12));
            sumOfSquares += powers[i][j] * powers[i][j];
        }
    const Array singularValues = SVD(powers).singularValues();
    BOOST_CHECK_CLOSE(DotProduct(singularValues, singularValues), sumOfSquares, 1.0e-10);
    BOOST_CHECK_SMALL(singularValues[12] / singularValues[0], 1.0e-12);
    BOOST_CHECK_CLOSE(TqrEigenDecomposition(Array({2.0, 2.0}), Array({1.0})).eigenvalues()[0], 3.0, 1.0e-10);
    refused([&] { TqrEigenDecomposition(Array({1.0e-170, 2.0e-170}), Array({1.0e-170})); },
            "an eigenvalue hasn't converged");
    refused([&] { TqrEigenDecomposition(Array({2.0, 2.0, 2.0}), Array({1.0, notANumber})); },
            "an element isn't finite");

    // a matrix of very small elements, and a rule whose first eigenvalue takes thousands of steps
    matrix = Matrix(2, 2, 0.0);
    matrix[0][0] = -1.3e-309;
    matrix[0][1] = -3.0e-308;
    matrix[1][1] = 1.5e-306;
    BOOST_CHECK_CLOSE(SVD(matrix).singularValues()[0], 1.5e-306, 0.1);
    BOOST_CHECK_CLOSE(GaussLegendreIntegration(128)([](Real x) { return x * x; }), 2.0 / 3.0, 1.0e-10);

    // a history of prices without a price, and one too short for an estimate
    BOOST_CHECK(SimpleLocalEstimator(1.0 / 252).calculate(TimeSeries<Real>()).empty());
    BOOST_CHECK(GarmanKlassSigma1(1.0 / 252, 0.3).calculate(TimeSeries<IntervalPrice>()).empty());
    BOOST_CHECK(ConstantEstimator(20).calculate(TimeSeries<Volatility>()).empty());
    Garch11 garch(0.2, 0.3, 0.4);
    BOOST_CHECK(garch.calculate(TimeSeries<Volatility>()).empty());
    TimeSeries<Volatility> history;
    history[Date(10, November, 2026)] = 0.2;
    BOOST_CHECK(ConstantEstimator(20).calculate(history).empty());
    BOOST_CHECK(garch.calculate(history).empty());
    history[Date(11, November, 2026)] = 0.2;
    BOOST_CHECK_EQUAL(ConstantEstimator(1).calculate(history).size(), 1);
    BOOST_CHECK_EQUAL(garch.calculate(history).size(), 2);

    // a parameter with one value it can take, one with two, and others in boxes a point leaves by many widths; from
    // inside the boxes and from outside, at temperatures down to 0, with bounds for more parameters than there are
    const Array lower = {1.0, 1.0, 0.0, -1.0e-9, 0.0}, upper = {1.0, 1.0 + QL_EPSILON, 1.0, 1.0e-9, 1.0};
    const std::vector<Array> currents = {{1.0, 1.0, 0.5, 0.0}, {1.5, 1.0 + 3.0 * QL_EPSILON, 3.0, -2.0}};
    SamplerRingGaussian ring(lower, upper, 42);
    SamplerMirrorGaussian mirror(lower, upper, 42);
    SamplerVeryFastAnnealing annealing(lower, upper, 42);
    for (const Array& current : currents)
        for (const Real t : {4.0, 1.0e-10, 1.0e-310, 0.0})
            for (Size draw = 0; draw < 100; ++draw)
            {
                const Array temperature(4, t);
                Array points[3] = {Array(4), Array(4), Array(4)};
                ring(points[0], current, temperature);
                mirror(points[1], current, temperature);
                annealing(points[2], current, temperature);
                for (Size sampler = 0; sampler < 3; ++sampler)
                    for (Size i = 0; i < 4; ++i)
                        BOOST_CHECK_MESSAGE(points[sampler][i] >= lower[i] && points[sampler][i] <= upper[i],
                                            "sampler " << sampler << " puts parameter " << i << " at "
                                                       << points[sampler][i] << ", outside [" << lower[i] << ", "
                                                       << upper[i] << "], from " << current[i]
                                                       << " at a temperature of " << t);
            }
    const Array farApart(1, 1.7e308);
    refused([&] { SamplerVeryFastAnnealing(-1.0 * farApart, farApart, 42); }, "bounds a finite distance apart needed");
    refused([&] { SamplerRingGaussian(upper, lower, 42); }, "above the upper bound");
    refused([&] { SamplerMirrorGaussian(upper, lower, 42); }, "above the upper bound");
    refused([&] { SamplerVeryFastAnnealing(upper, lower, 42); }, "above the upper bound");
    Array point(6), six(6, 0.5);
    refused([&] { ring(point, six, six); }, "Incompatible input");
    refused([&] { mirror(point, six, six); }, "Incompatible input");
    refused([&] { annealing(point, six, six); }, "Incompatible input");
}

namespace
{
    //! leaves a calibration at its first guess
    class StaysAtTheGuess : public OptimizationMethod
    {
      public:
        EndCriteria::Type minimize(Problem& P, const EndCriteria&) override
        {
            P.setFunctionValue(P.value(P.currentValue()));
            return EndCriteria::StationaryPoint;
        }
    };
}

BOOST_AUTO_TEST_CASE(testGuessesOfAGarchCalibration)
{
    BOOST_TEST_MESSAGE("Testing that each guess of a GARCH calibration keeps the mean of the squared returns...");

    StaysAtTheGuess method;
    for (unsigned long seed = 1; seed <= 300; ++seed)
    {
        PseudoRandom::rng_type draws{PseudoRandom::urng_type(seed)};
        TimeSeries<Volatility> returns;
        Date d(2, January, 2026);
        for (Size i = 0; i < 20; ++i)
            returns[d++] = 0.01 * draws.next().value;
        const std::vector<Volatility> values = returns.values();
        std::vector<Volatility> squares;
        const Real mean = Garch11::to_r2(values.begin(), values.end(), squares);

        for (const Garch11::Mode mode :
             {Garch11::MomentMatchingGuess, Garch11::GammaGuess, Garch11::BestOfTwo, Garch11::DoubleOptimization})
        {
            Garch11 garch(returns, mode);
            garch.calibrate(returns, method, EndCriteria(3, 2, 0.0, 0.0, 0.0));
            BOOST_CHECK_MESSAGE(std::fabs(garch.ltVol() - mean) <= 1.0e-6 * mean,
                                "returns drawn from seed " << seed << ", mode " << Integer(mode)
                                                           << ": the variance in the long term is " << garch.ltVol()
                                                           << " for a mean of the squares of " << mean);
        }
    }
}

BOOST_AUTO_TEST_CASE(testEventsOfABetaRisk)
{
    BOOST_TEST_MESSAGE("Testing the number and the order of the events a beta risk simulates...");

    // five events expected in five years: their number has a mean and a variance of 5
    const EdgeMarket market;
    const Date end = market.today + 5 * Years;
    const auto simulation = BetaRisk(100.0, 1.0, 10.0, 15.0).newSimulation(market.today, end);
    const Size paths = 20000;
    std::vector<std::pair<Date, Real>> events;
    Real sum = 0.0, squares = 0.0, sumOfDays = 0.0;
    Size outOfOrder = 0, outside = 0;
    for (Size path = 0; path < paths; ++path)
    {
        BOOST_REQUIRE(simulation->nextPath(events));
        sum += Real(events.size());
        squares += Real(events.size() * events.size());
        for (Size i = 0; i < events.size(); ++i)
        {
            sumOfDays += Real(events[i].first - market.today);
            outside += events[i].first < market.today || events[i].first > end ? 1 : 0;
            outOfOrder += i > 0 && events[i].first < events[i - 1].first ? 1 : 0;
        }
    }
    const Real mean = sum / paths, variance = squares / paths - mean * mean;
    // four standard deviations of each
    BOOST_CHECK_SMALL(mean - 5.0, 4.0 * std::sqrt(5.0 / paths));
    BOOST_CHECK_SMALL(variance - 5.0, 4.0 * std::sqrt((5.0 + 2.0 * 25.0) / paths));
    BOOST_CHECK_SMALL(sumOfDays / sum / Real(end - market.today) - 0.5, 4.0 * std::sqrt(1.0 / 12.0 / sum));
    BOOST_CHECK_EQUAL(outOfOrder, 0);
    BOOST_CHECK_EQUAL(outside, 0);

    BOOST_CHECK_EXCEPTION(BetaRisk(100.0, 0.0, 10.0, 15.0), Error, ExpectedErrorMessage("must be positive"));
}

BOOST_AUTO_TEST_CASE(testHestonAverageFunctionAtItsOwnTimes)
{
    BOOST_TEST_MESSAGE(
        "Testing the function behind the geometric average's price in Heston's model at the times it is given...");

    typedef AnalyticDiscreteGeometricAveragePriceAsianHestonEngine Engine;
    struct Fixings
    {
        std::vector<Date> dates;
        std::vector<Time> times;
    };

    const EdgeMarket market;
    const auto process = market.heston()->process();

    const auto fixings = [&](Integer n, Integer daysApart)
    {
        Fixings result;
        for (Integer i = 1; i <= n; ++i)
        {
            result.dates.push_back(market.today + i * daysApart);
            result.times.push_back(market.dayCounter.yearFraction(market.today, result.dates.back()));
        }
        return result;
    };
    // the start stands after the kStar times before it, and the expiry at the end
    const auto withEnds = [](std::vector<Time> times, Time start, Size kStar, Time expiry)
    {
        times.insert(times.begin() + std::ptrdiff_t(kStar), start);
        times.push_back(expiry);
        return times;
    };
    const auto engineThatPriced = [&](const std::vector<Fixings>& before)
    {
        const auto engine = ext::make_shared<Engine>(process);
        for (const auto& f : before)
        {
            DiscreteAveragingAsianOption option(Average::Geometric, 1.0, 0, f.dates, plain(Option::Call, 100.0),
                                                ext::make_shared<EuropeanExercise>(f.dates.back()));
            option.setPricingEngine(engine);
            option.NPV();
        }
        return engine;
    };
    const auto value = [&](const Engine& engine, const Fixings& f, Real s, Real w)
    {
        const Time expiry = f.times.back();
        return engine.Phi(s, w, 0.0, expiry, 0, f.times, withEnds(f.times, 0.0, 0, expiry));
    };

    // the function depends on the times it is given, not on what the engine has priced before
    const Fixings monthly = fixings(12, 30), weekly = fixings(12, 7), one = fixings(1, 360);
    const auto reference = engineThatPriced({monthly});
    const auto asAfterTheSameFixings = [&](const Engine& engine, const std::string& before)
    {
        for (const Real s : {0.0, 0.5, 1.0})
        {
            const std::complex<Real> calculated = value(engine, monthly, s, 1.0 - s),
                                     expected = value(*reference, monthly, s, 1.0 - s);
            BOOST_CHECK_MESSAGE(calculated == expected, "the engine had priced " << before << ": " << calculated
                                                                                 << " at " << s << ", expected "
                                                                                 << expected);
        }
    };
    asAfterTheSameFixings(*engineThatPriced({weekly}), "weekly fixings");
    asAfterTheSameFixings(*engineThatPriced({weekly, monthly}), "weekly and monthly fixings");

    // on one day the average is that day's spot, so its mean and the spot's at the expiry are both forwards
    const std::vector<Time> oneDay(12, 0.5);
    for (const Time start : {0.0, 0.3})
    {
        const auto forwardTo = [&](Time t)
        {
            return market.spot->value() * market.dividend->discount(t) / market.dividend->discount(start) *
                   market.riskFree->discount(start) / market.riskFree->discount(t);
        };
        const std::vector<Time> times = withEnds(oneDay, start, 0, 1.0);
        BOOST_CHECK_CLOSE(reference->Phi(1.0, 0.0, start, 1.0, 0, oneDay, times).real(), forwardTo(0.5), 1e-10);
        BOOST_CHECK_CLOSE(reference->Phi(0.0, 1.0, start, 1.0, 0, oneDay, times).real(), forwardTo(1.0), 1e-10);
    }

    // the curves are flat, so seen from a later start only the times since then count
    const Time start = 0.3, expiry = monthly.times.back();
    std::vector<Time> since = monthly.times;
    for (Time& t : since)
        t -= start;
    for (const Real s : {0.5, 1.0})
    {
        const std::complex<Real> later = reference->Phi(s, 1.0 - s, start, expiry, 3, monthly.times,
                                                        withEnds(monthly.times, start, 3, expiry)),
                                 now = reference->Phi(s, 1.0 - s, 0.0, expiry - start, 3, since,
                                                      withEnds(since, 0.0, 3, expiry - start));
        BOOST_CHECK_SMALL(std::abs(later / now - 1.0), 1e-12);
    }

    // lists that don't go together
    const std::vector<Time> tauK = withEnds(monthly.times, 0.0, 0, expiry);
    const auto mean = [&](Size kStar, const std::vector<Time>& times, const std::vector<Time>& withStartAndExpiry)
    { return reference->Phi(1.0, 0.0, 0.0, withStartAndExpiry.back(), kStar, times, withStartAndExpiry); };
    BOOST_CHECK_EXCEPTION(mean(13, monthly.times, tauK), Error,
                          ExpectedErrorMessage("kStar (13) exceeds the number of fixings (12)"));
    BOOST_CHECK_EXCEPTION(mean(0, monthly.times, std::vector<Time>(tauK.begin(), tauK.end() - 1)), Error,
                          ExpectedErrorMessage("at least 14 times needed in tauK, 13 given"));
    BOOST_CHECK_EXCEPTION(mean(0, {}, {0.0, expiry}), Error, ExpectedErrorMessage("no fixing times given"));
    const std::vector<Time> falling(monthly.times.rbegin(), monthly.times.rend());
    std::vector<Time> early = monthly.times;
    early.front() = -0.1;
    const ExpectedErrorMessage inOrder("tauK must have the start, the fixing times from kStar on and the expiry");
    BOOST_CHECK_EXCEPTION(mean(0, weekly.times, tauK), Error, inOrder);
    BOOST_CHECK_EXCEPTION(mean(0, falling, withEnds(falling, 0.0, 0, expiry)), Error, inOrder);
    BOOST_CHECK_EXCEPTION(mean(0, early, withEnds(early, 0.0, 0, expiry)), Error, inOrder);
    BOOST_CHECK_EXCEPTION(mean(3, monthly.times, tauK), Error, inOrder);
    BOOST_CHECK_EXCEPTION(reference->Phi(0.0, 1.0, 0.0, 1.0, 0, monthly.times, tauK), Error, inOrder);

    // an engine that has priced fewer fixings, or nothing
    asAfterTheSameFixings(*engineThatPriced({one}), "one fixing");
    const auto unused = engineThatPriced({});
    asAfterTheSameFixings(*unused, "nothing");
    const Real forward = market.spot->value() * market.dividend->discount(expiry) / market.riskFree->discount(expiry);
    BOOST_CHECK_CLOSE(value(*unused, monthly, 0.0, 1.0).real(), forward, 1e-10);
}

BOOST_AUTO_TEST_CASE(testHestonAverageOfManyFixings)
{
    BOOST_TEST_MESSAGE("Testing geometric averages over very many fixings in Heston's model...");

    const EdgeMarket market;
    const auto engine =
        ext::make_shared<AnalyticDiscreteGeometricAveragePriceAsianHestonEngine>(market.heston()->process());
    const Date date = market.today + 30;
    const Time time = market.dayCounter.yearFraction(market.today, date);

    // on one day the average is that day's spot, so its mean is the forward, however many fixings there are
    const std::vector<Time> times(100000, time);
    std::vector<Time> withStartAndExpiry(times.size() + 2, time);
    withStartAndExpiry.front() = 0.0;
    const Real forward = market.spot->value() * market.dividend->discount(time) / market.riskFree->discount(time);
    BOOST_CHECK_CLOSE(engine->Phi(1.0, 0.0, 0.0, time, 0, times, withStartAndExpiry).real(), forward, 1e-9);

    // the number of fixings before today is given to the option as a number, with nothing to compare it with, and the
    // results list a time for each fixing
    const auto optionWith = [&](Size pastFixings, const Date& lastFixing)
    {
        const auto option = ext::make_shared<DiscreteAveragingAsianOption>(
            Average::Geometric, 1.0, pastFixings, std::vector<Date>(1, lastFixing), plain(Option::Call, 100.0),
            ext::make_shared<EuropeanExercise>(date));
        option->setPricingEngine(engine);
        return option;
    };
    const ExpectedErrorMessage tooMany("more than 1000000 fixings given");
    BOOST_CHECK_EXCEPTION(optionWith(1000000, date)->NPV(), Error, tooMany);
    BOOST_CHECK_EXCEPTION(optionWith(std::numeric_limits<Size>::max() - 1, date)->NPV(), Error, tooMany);
    // one fewer is priced: here the last is today, so the average is known
    const auto most = optionWith(999999, market.today);
    BOOST_CHECK_EQUAL(most->result<std::vector<Time>>("fixingTimes").size(), Size(1000000));
    BOOST_CHECK_EQUAL(most->result<std::vector<Time>>("tauK").size(), Size(1000002));
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
