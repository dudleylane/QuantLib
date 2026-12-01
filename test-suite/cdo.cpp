/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2008 Roland Lichters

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

#include "preconditions.hpp"
#include "toplevelfixture.hpp"
#include "utilities.hpp"
#include <ql/cashflows/cashflows.hpp>
#include <ql/cashflows/fixedratecoupon.hpp>
#include <ql/currencies/europe.hpp>
#include <ql/experimental/credit/basecorrelationlossmodel.hpp>
#include <ql/experimental/credit/basecorrelationstructure.hpp>
#include <ql/experimental/credit/binomiallossmodel.hpp>
#include <ql/experimental/credit/cdo.hpp>
#include <ql/experimental/credit/defaultevent.hpp>
#include <ql/experimental/credit/defaultprobabilitylatentmodel.hpp>
#include <ql/experimental/credit/gaussianlhplossmodel.hpp>
#include <ql/experimental/credit/homogeneouspooldef.hpp>
#include <ql/experimental/credit/inhomogeneouspooldef.hpp>
#include <ql/experimental/credit/integralcdoengine.hpp>
#include <ql/experimental/credit/midpointcdoengine.hpp>
#include <ql/experimental/credit/pool.hpp>
#include <ql/experimental/credit/randomdefaultlatentmodel.hpp>
#include <ql/experimental/credit/randomlosslatentmodel.hpp>
#include <ql/experimental/credit/recursivelossmodel.hpp>
#include <ql/experimental/credit/saddlepointlossmodel.hpp>
#include <ql/experimental/credit/spotlosslatentmodel.hpp>
#include <ql/math/distributions/normaldistribution.hpp>
#include <ql/math/integrals/gaussianquadratures.hpp>
#include <ql/math/interpolations/backwardflatinterpolation.hpp>
#include <ql/quotes/simplequote.hpp>
#include <ql/termstructures/credit/flathazardrate.hpp>
#include <ql/termstructures/credit/interpolatedhazardratecurve.hpp>
#include <ql/termstructures/yield/flatforward.hpp>
#include <ql/termstructures/yield/forwardcurve.hpp>
#include <ql/time/calendars/target.hpp>
#include <ql/time/daycounters/actual360.hpp>
#include <ql/time/daycounters/actual365fixed.hpp>
#include <ql/time/daycounters/actualactual.hpp>
#include <ql/time/daycounters/thirty360.hpp>
#include <boost/mpl/vector.hpp>
#include <algorithm>
#include <cmath>
#include <functional>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <sstream>
#include <tuple>

using namespace QuantLib;
using namespace boost::unit_test_framework;

BOOST_FIXTURE_TEST_SUITE(QuantLibTests, TopLevelFixture)

BOOST_AUTO_TEST_SUITE(CdoTests)

#ifndef QL_PATCH_SOLARIS

Real hwAttachment[] = {0.00, 0.03, 0.06, 0.10};
Real hwDetachment[] = {0.03, 0.06, 0.10, 1.00};

struct hwDatum
{
    Real correlation;
    Integer nm;
    Integer nz;
    Real trancheSpread[4];
};

// HW Table 7
// corr, Nm, Nz, 0-3, 3-6, 6-10, 10-100
hwDatum hwData7[] = {{0.1, -1, -1, {2279, 450, 89, 1}},
                     {0.3, -1, -1, {1487, 472, 203, 7}},
                     // Opening the T, T&G tests too. The convolution is analytical
                     //   now so it runs it a time comparable to the gaussian tests and
                     //   has enough precission to pass the tests.
                     // Below the T models are integrated with a quadrature, even if this
                     //   is incorrect the test pass good enough, the quadrature gets to
                     //   be worst as the kernel deviates from a normal, this is low
                     //   orders of the T; here 5 is enough, 3 would not be.
                     {0.3, -1, 5, {1766, 420, 161, 6}},
                     {0.3, 5, -1, {1444, 408, 171, 10}},
                     {0.3, 5, 5, {1713, 359, 136, 9}}};

void check(int i, int j, const std::string& desc, Real found, Real expected, Real bpTolerance, Real relativeTolerance)
{
    /* Uncomment to display the full show if your debugging:
       std::cout<< "Case: "<< i << " " << j << " " << found << " :: "
       << expected  <<  " ("<< desc << ") " << std::endl;
    */
    Real absDiff = found - expected;
    Real relDiff = absDiff / expected;
    BOOST_CHECK_MESSAGE(fabs(relDiff) < relativeTolerance || fabs(absDiff) < bpTolerance,
                        "case " << i << " " << j << " (" << desc << "): " << found << " vs. " << expected);
}


struct dataSetOne
{
    static const int dataset{0};
};
struct dataSetTwo
{
    static const int dataset{1};
};
struct dataSetThree
{
    static const int dataset{2};
};
struct dataSetFour
{
    static const int dataset{3};
};
struct dataSetFive
{
    static const int dataset{4};
};

void testHullWhiteValues(const int dataSet)
{
    BOOST_TEST_MESSAGE("Testing CDO premiums against Hull-White values"
                       " for data set "
                       << dataSet << "...");

    Size poolSize = 100;
    Real lambda = 0.01;

    // nBuckets and period determine the computation time
    Size nBuckets = 200;
    // Period period = 1*Months;
    // for MC engines
    Size numSims = 5000;

    Real rate = 0.05;
    DayCounter daycount = Actual360();
    Compounding cmp = Continuous; // Simple;

    Real recovery = 0.4;
    std::vector<Real> nominals(poolSize, 100.0);
    Real premium = 0.02;
    Period maxTerm(5, Years);
    Schedule schedule = MakeSchedule()
                            .from(Date(1, September, 2006))
                            .to(Date(1, September, 2011))
                            .withTenor(Period(3, Months))
                            .withCalendar(TARGET());

    Date asofDate = Date(31, August, 2006);

    Settings::instance().evaluationDate() = asofDate;

    ext::shared_ptr<YieldTermStructure> yieldPtr(new FlatForward(asofDate, rate, daycount, cmp));
    Handle<YieldTermStructure> yieldHandle(yieldPtr);

    Handle<Quote> hazardRate(ext::shared_ptr<Quote>(new SimpleQuote(lambda)));
    std::vector<Handle<DefaultProbabilityTermStructure>> basket;
    ext::shared_ptr<DefaultProbabilityTermStructure> ptr(
        new FlatHazardRate(asofDate, hazardRate, ActualActual(ActualActual::ISDA)));
    ext::shared_ptr<Pool> pool(new Pool());
    std::vector<std::string> names;
    // probability key items
    std::vector<Issuer> issuers;
    std::vector<std::pair<DefaultProbKey, Handle<DefaultProbabilityTermStructure>>> probabilities;
    probabilities.emplace_back(NorthAmericaCorpDefaultKey(EURCurrency(), SeniorSec, Period(0, Weeks), 10.),
                               Handle<DefaultProbabilityTermStructure>(ptr));

    for (Size i = 0; i < poolSize; ++i)
    {
        std::ostringstream o;
        o << "issuer-" << i;
        names.push_back(o.str());
        basket.emplace_back(ptr);
        issuers.emplace_back(probabilities);
        pool->add(names.back(), issuers.back(),
                  NorthAmericaCorpDefaultKey(EURCurrency(), QuantLib::SeniorSec, Period(), 1.));
    }

    ext::shared_ptr<SimpleQuote> correlation(new SimpleQuote(0.0));
    Handle<Quote> hCorrelation(correlation);
    QL_REQUIRE(std::size(hwAttachment) == std::size(hwDetachment), "data length does not match");

    ext::shared_ptr<PricingEngine> midPCDOEngine(new MidPointCDOEngine(yieldHandle));
    ext::shared_ptr<PricingEngine> integralCDOEngine(new IntegralCDOEngine(yieldHandle));

    const Size i = dataSet;
    correlation->setValue(hwData7[i].correlation);
    QL_REQUIRE(std::size(hwAttachment) == std::size(hwData7[i].trancheSpread), "data length does not match");
    std::vector<ext::shared_ptr<DefaultLossModel>> basketModels;
    std::vector<std::string> modelNames;
    std::vector<Real> relativeToleranceMidp, relativeTolerancePeriod, absoluteTolerance;

    if (hwData7[i].nm == -1 && hwData7[i].nz == -1)
    {
        ext::shared_ptr<GaussianConstantLossLM> gaussKtLossLM(new GaussianConstantLossLM(
            hCorrelation, std::vector<Real>(poolSize, recovery), LatentModelIntegrationType::GaussianQuadrature,
            poolSize, GaussianCopulaPolicy::initTraits()));

        // 1.-Inhomogeneous gaussian
        modelNames.emplace_back("Inhomogeneous gaussian");
        basketModels.push_back(
            ext::shared_ptr<DefaultLossModel>(new IHGaussPoolLossModel(gaussKtLossLM, nBuckets, 5., -5, 15)));
        absoluteTolerance.push_back(1.);
        relativeToleranceMidp.push_back(0.04);
        relativeTolerancePeriod.push_back(0.04);
        // 2.-homogeneous gaussian
        modelNames.emplace_back("Homogeneous gaussian");
        basketModels.push_back(
            ext::shared_ptr<DefaultLossModel>(new HomogGaussPoolLossModel(gaussKtLossLM, nBuckets, 5., -5, 15)));
        absoluteTolerance.push_back(1.);
        relativeToleranceMidp.push_back(0.04);
        relativeTolerancePeriod.push_back(0.04);
        // 3.-random default gaussian
        modelNames.emplace_back("Random default gaussian");
        basketModels.push_back(
            ext::shared_ptr<DefaultLossModel>(new RandomDefaultLM<GaussianCopulaPolicy>(gaussKtLossLM, numSims)));
        absoluteTolerance.push_back(1.);
        relativeToleranceMidp.push_back(0.07);
        relativeTolerancePeriod.push_back(0.07);
        // SECOND MC
        // gaussian LHP
        modelNames.emplace_back("Gaussian LHP");
        basketModels.push_back(ext::shared_ptr<DefaultLossModel>(
            new GaussianLHPLossModel(hCorrelation, std::vector<Real>(poolSize, recovery))));
        absoluteTolerance.push_back(10.);
        relativeToleranceMidp.push_back(0.5);
        relativeTolerancePeriod.push_back(0.5);
        // Binomial...
        // Saddle point...
        // Recursive ...
    }
    else if (hwData7[i].nm > 0 && hwData7[i].nz > 0)
    {
        TCopulaPolicy::initTraits initTG;
        initTG.tOrders.push_back(hwData7[i].nm);
        initTG.tOrders.push_back(hwData7[i].nz);
        ext::shared_ptr<TConstantLossLM> TKtLossLM(
            new TConstantLossLM(hCorrelation, std::vector<Real>(poolSize, recovery),
                                LatentModelIntegrationType::GaussianQuadrature, poolSize, initTG));
        /* On t factors the pool models take their steps in the factor's normal quantile (#259), here and below. At
           15 steps set 3's 6-10 % tranche comes out 1.7 % under its value at 170, and fails; 50 is their default. */
        // 1.-inhomogeneous studentT
        modelNames.emplace_back("Inhomogeneous student");
        basketModels.push_back(
            ext::shared_ptr<DefaultLossModel>(new IHStudentPoolLossModel(TKtLossLM, nBuckets, 5., -5., 50)));
        absoluteTolerance.push_back(1.);
        relativeToleranceMidp.push_back(0.04);
        relativeTolerancePeriod.push_back(0.04);
        // 2.-homogeneous student T
        modelNames.emplace_back("Homogeneous student");
        basketModels.push_back(
            ext::shared_ptr<DefaultLossModel>(new HomogTPoolLossModel(TKtLossLM, nBuckets, 5., -5., 50)));
        absoluteTolerance.push_back(1.);
        relativeToleranceMidp.push_back(0.04);
        relativeTolerancePeriod.push_back(0.04);
        // 3.-random default student T
        modelNames.emplace_back("Random default studentT");
        basketModels.push_back(
            ext::shared_ptr<DefaultLossModel>(new RandomDefaultLM<TCopulaPolicy>(TKtLossLM, numSims)));
        absoluteTolerance.push_back(1.);
        relativeToleranceMidp.push_back(0.07);
        relativeTolerancePeriod.push_back(0.07);
        // SECOND MC
        // Binomial...
        // Saddle point...
        // Recursive ...
    }
    else if (hwData7[i].nm > 0 && hwData7[i].nz == -1)
    {
        TCopulaPolicy::initTraits initTG;
        initTG.tOrders.push_back(hwData7[i].nm);
        initTG.tOrders.push_back(45);
        /* T_{55} is pretty close to a gaussian. Probably theres no need to
        be this conservative as the polynomial convolution gets shorter and
        faster as the order decreases.
        */
        ext::shared_ptr<TConstantLossLM> TKtLossLM(
            new TConstantLossLM(hCorrelation, std::vector<Real>(poolSize, recovery),
                                LatentModelIntegrationType::GaussianQuadrature, poolSize, initTG));
        // 1.-inhomogeneous
        modelNames.emplace_back("Inhomogeneous student-gaussian");
        basketModels.push_back(
            ext::shared_ptr<DefaultLossModel>(new IHStudentPoolLossModel(TKtLossLM, nBuckets, 5., -5., 50)));
        absoluteTolerance.push_back(1.);
        relativeToleranceMidp.push_back(0.04);
        relativeTolerancePeriod.push_back(0.04);
        // 2.-homogeneous
        modelNames.emplace_back("Homogeneous student-gaussian");
        basketModels.push_back(
            ext::shared_ptr<DefaultLossModel>(new HomogTPoolLossModel(TKtLossLM, nBuckets, 5., -5., 50)));
        absoluteTolerance.push_back(1.);
        relativeToleranceMidp.push_back(0.04);
        relativeTolerancePeriod.push_back(0.04);
        // 3.-random default
        modelNames.emplace_back("Random default student-gaussian");
        basketModels.push_back(
            ext::shared_ptr<DefaultLossModel>(new RandomDefaultLM<TCopulaPolicy>(TKtLossLM, numSims)));
        absoluteTolerance.push_back(1.);
        relativeToleranceMidp.push_back(0.07);
        relativeTolerancePeriod.push_back(0.07);
        // SECOND MC
        // Binomial...
        // Saddle point...
        // Recursive ...
    }
    else if (hwData7[i].nm == -1 && hwData7[i].nz > 0)
    {
        TCopulaPolicy::initTraits initTG;
        initTG.tOrders.push_back(45); // pretty close to gaussian
        initTG.tOrders.push_back(hwData7[i].nz);
        ext::shared_ptr<TConstantLossLM> TKtLossLM(
            new TConstantLossLM(hCorrelation, std::vector<Real>(poolSize, recovery),
                                LatentModelIntegrationType::GaussianQuadrature, poolSize, initTG));
        // 1.-inhomogeneous gaussian
        modelNames.emplace_back("Inhomogeneous gaussian-student");
        basketModels.push_back(
            ext::shared_ptr<DefaultLossModel>(new IHStudentPoolLossModel(TKtLossLM, nBuckets, 5., -5., 50)));
        absoluteTolerance.push_back(1.);
        relativeToleranceMidp.push_back(0.04);
        relativeTolerancePeriod.push_back(0.04);
        // 2.-homogeneous gaussian
        modelNames.emplace_back("Homogeneous gaussian-student");
        basketModels.push_back(
            ext::shared_ptr<DefaultLossModel>(new HomogTPoolLossModel(TKtLossLM, nBuckets, 5., -5., 50)));
        absoluteTolerance.push_back(1.);
        relativeToleranceMidp.push_back(0.04);
        relativeTolerancePeriod.push_back(0.04);
        // 3.-random default gaussian
        modelNames.emplace_back("Random default gaussian-student");
        basketModels.push_back(
            ext::shared_ptr<DefaultLossModel>(new RandomDefaultLM<TCopulaPolicy>(TKtLossLM, numSims)));
        absoluteTolerance.push_back(1.);
        relativeToleranceMidp.push_back(0.07);
        relativeTolerancePeriod.push_back(0.07);
        // SECOND MC
        // Binomial...
        // Saddle point...
        // Recursive ...
    }
    else
    {
        return;
    }

    for (Size j = 0; j < std::size(hwAttachment); j++)
    {
        ext::shared_ptr<Basket> basketPtr(
            new Basket(asofDate, names, nominals, pool, hwAttachment[j], hwDetachment[j]));
        std::ostringstream trancheId;
        trancheId << "[" << hwAttachment[j] << " , " << hwDetachment[j] << "]";
        SyntheticCDO cdoe(basketPtr, Protection::Seller, schedule, 0.0, premium, daycount, Following);

        for (Size im = 0; im < basketModels.size(); im++)
        {

            basketPtr->setLossModel(basketModels[im]);

            cdoe.setPricingEngine(midPCDOEngine);
            check(i, j, modelNames[im] + std::string(" with midp integration on ") + trancheId.str(),
                  cdoe.fairPremium() * 1e4, hwData7[i].trancheSpread[j], absoluteTolerance[im],
                  relativeToleranceMidp[im]);

            cdoe.setPricingEngine(integralCDOEngine);
            check(i, j, modelNames[im] + std::string(" with step integration on ") + trancheId.str(),
                  cdoe.fairPremium() * 1e4, hwData7[i].trancheSpread[j], absoluteTolerance[im],
                  relativeTolerancePeriod[im]);
        }
    }
}

// The Gaussian data sets take about 2 s each, and those with a Student t factor about 10 s.
using gaussianDataSets = boost::mpl::vector<dataSetOne, dataSetTwo>;
using studentTDataSets = boost::mpl::vector<dataSetThree, dataSetFour, dataSetFive>;

BOOST_TEST_DECORATOR(*precondition(if_speed(Fast)))
BOOST_AUTO_TEST_CASE_TEMPLATE(testHW, T, gaussianDataSets)
{
    testHullWhiteValues(T::dataset);
}

BOOST_TEST_DECORATOR(*precondition(if_speed(Slow)))
BOOST_AUTO_TEST_CASE_TEMPLATE(testHWStudentT, T, studentTDataSets)
{
    testHullWhiteValues(T::dataset);
}
#endif

struct SharedModelVars
{
    static constexpr Size poolSize = 20;
    static constexpr Real recovery = 0.4;

    Date today{31, August, 2006};
    ext::shared_ptr<SimpleQuote> correlation, hazard, lastNameHazard;
    Handle<Quote> hCorrelation;
    ext::shared_ptr<Pool> pool;
    std::vector<std::string> names;
    Handle<YieldTermStructure> discountCurve;
    Schedule schedule;

    explicit SharedModelVars(Real correlationValue,
                             const Date& defaultDate = Date(),
                             Real hazardValue = 0.01,
                             bool bankruptcy = false)
    : correlation(ext::make_shared<SimpleQuote>(correlationValue)), hazard(ext::make_shared<SimpleQuote>(hazardValue)),
      lastNameHazard(ext::make_shared<SimpleQuote>(hazardValue)), hCorrelation(correlation),
      pool(ext::make_shared<Pool>()), discountCurve(ext::make_shared<FlatForward>(today, 0.05, Actual360(), Continuous))
    {
        Handle<DefaultProbabilityTermStructure> hazardCurve(
            ext::make_shared<FlatHazardRate>(today, Handle<Quote>(hazard), ActualActual(ActualActual::ISDA)));
        Handle<DefaultProbabilityTermStructure> lastNameCurve(
            ext::make_shared<FlatHazardRate>(today, Handle<Quote>(lastNameHazard), ActualActual(ActualActual::ISDA)));
        for (Size i = 0; i < poolSize; ++i)
        {
            names.push_back("issuer-" + std::to_string(i));
            std::vector<std::pair<DefaultProbKey, Handle<DefaultProbabilityTermStructure>>> probabilities;
            probabilities.emplace_back(NorthAmericaCorpDefaultKey(EURCurrency(), SeniorSec, Period(0, Weeks), 10.),
                                       i + 1 == poolSize ? lastNameCurve : hazardCurve);
            DefaultEventSet events;
            if (i == 3 && defaultDate != Date() && bankruptcy)
                events.insert(ext::make_shared<BankruptcyEvent>(defaultDate, EURCurrency(), SeniorSec, defaultDate + 5,
                                                                recovery));
            else if (i == 3 && defaultDate != Date())
                events.insert(ext::make_shared<FailureToPayEvent>(defaultDate, EURCurrency(), SeniorSec, 10.0,
                                                                  defaultDate + 5, recovery));
            pool->add(names.back(), Issuer(probabilities, events),
                      NorthAmericaCorpDefaultKey(EURCurrency(), SeniorSec, Period(), 1.));
        }
        schedule = MakeSchedule()
                       .from(Date(1, September, 2006))
                       .to(Date(1, September, 2011))
                       .withTenor(Period(3, Months))
                       .withCalendar(TARGET());
    }

    void moveHazard(Real value) const
    {
        hazard->setValue(value);
        lastNameHazard->setValue(value);
    }

    ext::shared_ptr<GaussianConstantLossLM> latentModel() const
    {
        return ext::make_shared<GaussianConstantLossLM>(hCorrelation, std::vector<Real>(poolSize, recovery),
                                                        LatentModelIntegrationType::GaussianQuadrature, poolSize,
                                                        GaussianCopulaPolicy::initTraits());
    }

    ext::shared_ptr<DefaultLossModel> lhpModel() const
    {
        return ext::make_shared<GaussianLHPLossModel>(hCorrelation, std::vector<Real>(poolSize, recovery));
    }

    ext::shared_ptr<DefaultLossModel> homogeneousModel() const
    {
        return ext::make_shared<HomogGaussPoolLossModel>(latentModel(), 100, 5., -5., 15);
    }

    ext::shared_ptr<DefaultLossModel> inhomogeneousModel() const
    {
        return ext::make_shared<IHGaussPoolLossModel>(latentModel(), 100, 5., -5., 15);
    }

    ext::shared_ptr<DefaultLossModel> binomialModel() const
    {
        return ext::make_shared<GaussianBinomialLossModel>(latentModel());
    }

    ext::shared_ptr<DefaultLossModel> recursiveModel() const
    {
        return ext::make_shared<RecursiveGaussLossModel>(latentModel());
    }

    ext::shared_ptr<DefaultLossModel> saddlePointModel() const
    {
        return ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(latentModel());
    }

    ext::shared_ptr<DefaultLossModel> randomDefaultModel() const
    {
        return ext::make_shared<RandomDefaultLM<GaussianCopulaPolicy>>(latentModel(), 2000);
    }

    ext::shared_ptr<DefaultLossModel> randomLossModel() const
    {
        const std::vector<std::vector<Real>> weights(2 * poolSize,
                                                     std::vector<Real>(1, std::sqrt(correlation->value())));
        auto latent = ext::make_shared<GaussianSpotLossLM>(weights, std::vector<Real>(poolSize, recovery), 2.2,
                                                           LatentModelIntegrationType::GaussianQuadrature,
                                                           GaussianCopulaPolicy::initTraits());
        return ext::make_shared<RandomLossLM<GaussianCopulaPolicy>>(latent, 2000, 1.0e-6, 2863311530UL);
    }

    ext::shared_ptr<DefaultLossModel> baseCorrelationModel() const
    {
        const std::vector<std::vector<Handle<Quote>>> quotes(2, std::vector<Handle<Quote>>(2, hCorrelation));
        auto surface = ext::make_shared<BaseCorrelationTermStructure<BilinearInterpolation>>(
            0, TARGET(), Unadjusted, std::vector<Period>{Period(1, Years), Period(10, Years)},
            std::vector<Real>{0.03, 0.5}, quotes, Actual365Fixed());
        surface->enableExtrapolation();
        return ext::make_shared<GaussianLHPFlatBCLM>(
            Handle<BaseCorrelationTermStructure<BilinearInterpolation>>(surface), std::vector<Real>(poolSize, recovery),
            GaussianCopulaPolicy::initTraits());
    }

    ext::shared_ptr<Basket> basket(Real attachment, Real detachment) const
    {
        return basket(attachment, detachment, std::vector<Real>(poolSize, 100.0));
    }

    ext::shared_ptr<Basket> basket(Real attachment, Real detachment, const std::vector<Real>& notionals) const
    {
        return ext::make_shared<Basket>(today, names, notionals, pool, attachment, detachment);
    }

    ext::shared_ptr<SyntheticCDO> cdo(const ext::shared_ptr<Basket>& onBasket) const
    {
        auto tranche =
            ext::make_shared<SyntheticCDO>(onBasket, Protection::Seller, schedule, 0.0, 0.02, Actual360(), Following);
        tranche->setPricingEngine(ext::make_shared<MidPointCDOEngine>(discountCurve));
        return tranche;
    }
};

using LossModelFactory = ext::shared_ptr<DefaultLossModel> (SharedModelVars::*)() const;

struct LossModelCase
{
    std::string name;
    LossModelFactory factory;
    bool followsCorrelationQuote;
};

std::vector<LossModelCase> everyLossModel()
{
    return {{"LHP", &SharedModelVars::lhpModel, true},
            {"homogeneous", &SharedModelVars::homogeneousModel, true},
            {"inhomogeneous", &SharedModelVars::inhomogeneousModel, true},
            {"binomial", &SharedModelVars::binomialModel, true},
            {"recursive", &SharedModelVars::recursiveModel, true},
            {"saddle point", &SharedModelVars::saddlePointModel, true},
            {"random default", &SharedModelVars::randomDefaultModel, true},
            {"random loss", &SharedModelVars::randomLossModel, false},
            {"base correlation", &SharedModelVars::baseCorrelationModel, true}};
}

Real premiumOnNewModel(LossModelFactory factory, Real correlation, Real hazard, Real attachment, Real detachment)
{
    SharedModelVars vars(correlation, Date(), hazard);
    auto basket = vars.basket(attachment, detachment);
    basket->setLossModel((vars.*factory)());
    return vars.cdo(basket)->fairPremium();
}

BOOST_AUTO_TEST_CASE(testRandomDefaultModelOnTwoTranches)
{
    BOOST_TEST_MESSAGE("Testing two tranches on one random-default loss model...");

    SharedModelVars vars(0.3);
    Settings::instance().evaluationDate() = vars.today;

    auto first = vars.basket(0.0, 0.1);
    auto second = vars.basket(0.1, 0.3);
    auto model = vars.randomDefaultModel();
    first->setLossModel(model);
    second->setLossModel(model);
    auto firstTranche = vars.cdo(first);
    auto secondTranche = vars.cdo(second);

    auto premiumOnItsOwnModel = [](const SharedModelVars& onVars, Real attachment, Real detachment)
    {
        auto basket = onVars.basket(attachment, detachment);
        basket->setLossModel(onVars.randomDefaultModel());
        return onVars.cdo(basket)->fairPremium();
    };

    const Real tolerance = 1.0e-12;

    const Real firstPremium = firstTranche->fairPremium();
    const Real secondPremium = secondTranche->fairPremium();
    BOOST_CHECK_SMALL(firstPremium - premiumOnItsOwnModel(vars, 0.0, 0.1), tolerance);
    BOOST_CHECK_SMALL(secondPremium - premiumOnItsOwnModel(vars, 0.1, 0.3), tolerance);

    // The second tranche has the model now, so the first has to take it back.
    firstTranche->setPricingEngine(ext::make_shared<MidPointCDOEngine>(vars.discountCurve));
    BOOST_CHECK_SMALL(firstTranche->fairPremium() - firstPremium, tolerance);
    secondTranche->setPricingEngine(ext::make_shared<MidPointCDOEngine>(vars.discountCurve));
    BOOST_CHECK_SMALL(secondTranche->fairPremium() - secondPremium, tolerance);

    // A move in the correlation has to reach both of them, whichever has the model.
    vars.correlation->setValue(0.6);
    SharedModelVars moved(0.6);
    BOOST_CHECK_SMALL(firstTranche->fairPremium() - premiumOnItsOwnModel(moved, 0.0, 0.1), tolerance);
    BOOST_CHECK_SMALL(secondTranche->fairPremium() - premiumOnItsOwnModel(moved, 0.1, 0.3), tolerance);
}

BOOST_AUTO_TEST_CASE(testBasketDoesNotInvalidateItselfTakingItsModel)
{
    BOOST_TEST_MESSAGE("Testing that a basket isn't invalidated by taking its loss model...");

    SharedModelVars vars(0.3);
    Settings::instance().evaluationDate() = vars.today;

    auto basket = vars.basket(0.0, 0.2);
    auto model = vars.randomDefaultModel();
    basket->setLossModel(model);
    auto tranche = vars.cdo(basket);
    const Real premium = tranche->fairPremium();

    // The model is calculated and the basket isn't, so the model tells its baskets as it resets.
    basket->setLossModel(model);
    Flag flag;
    flag.registerWith(basket);

    BOOST_CHECK_SMALL(tranche->fairPremium() - premium, 1.0e-12);
    BOOST_CHECK(!flag.isUp());
}

BOOST_AUTO_TEST_CASE(testLossModelsAfterANameDefaults)
{
    BOOST_TEST_MESSAGE("Testing that loss models follow their basket when a name defaults...");

    const Date defaultDate(15, September, 2006);
    const Date afterDefault(1, November, 2006);

    using ModelFactory = ext::shared_ptr<DefaultLossModel> (SharedModelVars::*)() const;
    const std::vector<std::pair<std::string, ModelFactory>> models = {
        {"LHP", &SharedModelVars::lhpModel},
        {"homogeneous", &SharedModelVars::homogeneousModel},
        {"binomial", &SharedModelVars::binomialModel},
        {"recursive", &SharedModelVars::recursiveModel},
        {"saddle point", &SharedModelVars::saddlePointModel},
        {"random default", &SharedModelVars::randomDefaultModel},
        {"random loss", &SharedModelVars::randomLossModel}};

    for (const auto& model : models)
    {
        BOOST_TEST_CONTEXT(model.first)
        {
            SharedModelVars vars(0.3, defaultDate);
            Settings::instance().evaluationDate() = vars.today;
            auto basket = vars.basket(0.0, 0.2);
            basket->setLossModel((vars.*model.second)());
            auto tranche = vars.cdo(basket);
            const Real before = tranche->fairPremium();

            Settings::instance().evaluationDate() = afterDefault;
            const Real after = tranche->fairPremium();

            SharedModelVars freshVars(0.3, defaultDate);
            auto freshBasket = freshVars.basket(0.0, 0.2);
            freshBasket->setLossModel((freshVars.*model.second)());
            BOOST_CHECK_SMALL(after - freshVars.cdo(freshBasket)->fairPremium(), 1.0e-12);
            BOOST_CHECK_GT(std::fabs(after - before), 1.0e-4);
        }
    }
}

BOOST_AUTO_TEST_CASE(testEveryLossModelOnTwoTranches)
{
    BOOST_TEST_MESSAGE("Testing two tranches on one loss model, for every model...");

    const Real tolerance = 1.0e-12;

    for (const auto& model : everyLossModel())
    {
        BOOST_TEST_CONTEXT(model.name)
        {
            SharedModelVars vars(0.3);
            Settings::instance().evaluationDate() = vars.today;
            auto first = vars.basket(0.0, 0.1);
            auto second = vars.basket(0.1, 0.3);
            auto shared = (vars.*model.factory)();
            first->setLossModel(shared);
            second->setLossModel(shared);
            auto firstTranche = vars.cdo(first);
            auto secondTranche = vars.cdo(second);

            const Real firstPremium = premiumOnNewModel(model.factory, 0.3, 0.01, 0.0, 0.1);
            const Real secondPremium = premiumOnNewModel(model.factory, 0.3, 0.01, 0.1, 0.3);
            BOOST_CHECK_SMALL(firstTranche->fairPremium() - firstPremium, tolerance);
            BOOST_CHECK_SMALL(secondTranche->fairPremium() - secondPremium, tolerance);

            // The second tranche has the model now, so the first has to take it back.
            firstTranche->setPricingEngine(ext::make_shared<MidPointCDOEngine>(vars.discountCurve));
            BOOST_CHECK_SMALL(firstTranche->fairPremium() - firstPremium, tolerance);
            secondTranche->setPricingEngine(ext::make_shared<MidPointCDOEngine>(vars.discountCurve));
            BOOST_CHECK_SMALL(secondTranche->fairPremium() - secondPremium, tolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testCorrelationMoveOnModelSharedByTwoTranches)
{
    BOOST_TEST_MESSAGE("Testing a move in the correlation on two tranches sharing a loss model...");

    for (const auto& model : everyLossModel())
    {
        if (!model.followsCorrelationQuote)
            continue;
        BOOST_TEST_CONTEXT(model.name)
        {
            SharedModelVars vars(0.3);
            Settings::instance().evaluationDate() = vars.today;
            auto first = vars.basket(0.0, 0.1);
            auto second = vars.basket(0.1, 0.3);
            auto shared = (vars.*model.factory)();
            first->setLossModel(shared);
            second->setLossModel(shared);
            auto firstTranche = vars.cdo(first);
            auto secondTranche = vars.cdo(second);
            firstTranche->fairPremium();
            secondTranche->fairPremium();

            vars.correlation->setValue(0.6);

            BOOST_CHECK_SMALL(firstTranche->fairPremium() - premiumOnNewModel(model.factory, 0.6, 0.01, 0.0, 0.1),
                              1.0e-12);
            BOOST_CHECK_SMALL(secondTranche->fairPremium() - premiumOnNewModel(model.factory, 0.6, 0.01, 0.1, 0.3),
                              1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testEveryLossModelOnTwoPools)
{
    BOOST_TEST_MESSAGE("Testing baskets on two pools sharing a loss model, for every model...");

    const Real tolerance = 1.0e-12;

    for (const auto& model : everyLossModel())
    {
        BOOST_TEST_CONTEXT(model.name)
        {
            SharedModelVars safer(0.3, Date(), 0.01);
            SharedModelVars riskier(0.3, Date(), 0.03);
            Settings::instance().evaluationDate() = safer.today;
            auto saferBasket = safer.basket(0.0, 0.2);
            auto riskierBasket = riskier.basket(0.0, 0.2);
            auto shared = (safer.*model.factory)();
            saferBasket->setLossModel(shared);
            riskierBasket->setLossModel(shared);
            auto saferTranche = safer.cdo(saferBasket);
            auto riskierTranche = riskier.cdo(riskierBasket);

            const Real saferPremium = premiumOnNewModel(model.factory, 0.3, 0.01, 0.0, 0.2);
            BOOST_CHECK_SMALL(saferTranche->fairPremium() - saferPremium, tolerance);
            BOOST_CHECK_SMALL(riskierTranche->fairPremium() - premiumOnNewModel(model.factory, 0.3, 0.03, 0.0, 0.2),
                              tolerance);

            saferTranche->setPricingEngine(ext::make_shared<MidPointCDOEngine>(safer.discountCurve));
            BOOST_CHECK_SMALL(saferTranche->fairPremium() - saferPremium, tolerance);
        }
    }
}

BOOST_AUTO_TEST_CASE(testEveryLossModelOnTwoSetsOfNotionals)
{
    BOOST_TEST_MESSAGE("Testing baskets with different notionals sharing a loss model, for every model...");

    std::vector<Real> notionals;
    for (Size i = 0; i < SharedModelVars::poolSize; ++i)
        notionals.push_back(50.0 + 15.0 * i);

    for (const auto& model : everyLossModel())
    {
        BOOST_TEST_CONTEXT(model.name)
        {
            SharedModelVars vars(0.3);
            Settings::instance().evaluationDate() = vars.today;
            auto equal = vars.basket(0.0, 0.2);
            auto different = vars.basket(0.0, 0.2, notionals);
            auto shared = (vars.*model.factory)();
            equal->setLossModel(shared);
            different->setLossModel(shared);
            vars.cdo(equal)->fairPremium();
            const Real premium = vars.cdo(different)->fairPremium();

            SharedModelVars freshVars(0.3);
            auto freshBasket = freshVars.basket(0.0, 0.2, notionals);
            freshBasket->setLossModel((freshVars.*model.factory)());
            BOOST_CHECK_SMALL(premium - freshVars.cdo(freshBasket)->fairPremium(), 1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testBasketRefusedByASharedModel)
{
    BOOST_TEST_MESSAGE("Testing that a model refusing a basket leaves the other baskets to take it back...");

    SharedModelVars vars(0.3);
    Settings::instance().evaluationDate() = vars.today;
    auto basket = vars.basket(0.0, 0.2);
    auto shared = vars.binomialModel();
    basket->setLossModel(shared);
    auto tranche = vars.cdo(basket);
    const Real premium = tranche->fairPremium();

    auto smallerPool = ext::make_shared<Pool>();
    const std::vector<std::string> smallerNames(vars.names.begin(), vars.names.begin() + 10);
    for (const auto& name : smallerNames)
        smallerPool->add(name, vars.pool->get(name), vars.pool->defaultKey(name));
    auto smaller =
        ext::make_shared<Basket>(vars.today, smallerNames, std::vector<Real>(10, 100.0), smallerPool, 0.0, 0.2);
    smaller->setLossModel(shared);
    BOOST_CHECK_EXCEPTION(smaller->expectedTrancheLoss(vars.schedule.dates().back()), Error,
                          ExpectedErrorMessage("Incompatible new basket and model sizes"));

    tranche->setPricingEngine(ext::make_shared<MidPointCDOEngine>(vars.discountCurve));
    BOOST_CHECK_SMALL(tranche->fairPremium() - premium, 1.0e-12);
}

BOOST_AUTO_TEST_CASE(testCorrelationMoveOnOneBasket)
{
    BOOST_TEST_MESSAGE("Testing that a move in the correlation reaches a tranche, for every model...");

    for (const auto& model : everyLossModel())
    {
        if (!model.followsCorrelationQuote)
            continue;
        BOOST_TEST_CONTEXT(model.name)
        {
            SharedModelVars vars(0.3);
            Settings::instance().evaluationDate() = vars.today;
            auto basket = vars.basket(0.0, 0.2);
            basket->setLossModel((vars.*model.factory)());
            auto tranche = vars.cdo(basket);
            const Real before = tranche->fairPremium();

            Flag flag;
            flag.registerWith(tranche);
            vars.correlation->setValue(0.6);

            BOOST_CHECK(flag.isUp());
            const Real after = tranche->fairPremium();
            BOOST_CHECK_SMALL(after - premiumOnNewModel(model.factory, 0.6, 0.01, 0.0, 0.2), 1.0e-12);
            BOOST_CHECK_GT(std::fabs(after - before), 1.0e-4);
        }
    }
}

BOOST_AUTO_TEST_CASE(testCorrelationMoveAfterABasketHasGone)
{
    BOOST_TEST_MESSAGE("Testing a move in the correlation when the basket a loss model last held has gone...");

    // Reading the basket that has gone would show under a sanitizer, not in the values.
    for (const auto& model : everyLossModel())
    {
        if (!model.followsCorrelationQuote)
            continue;
        BOOST_TEST_CONTEXT(model.name)
        {
            SharedModelVars vars(0.3);
            Settings::instance().evaluationDate() = vars.today;
            auto staying = vars.basket(0.0, 0.2);
            auto shared = (vars.*model.factory)();
            staying->setLossModel(shared);
            auto tranche = vars.cdo(staying);
            tranche->fairPremium();
            {
                auto going = vars.basket(0.1, 0.3);
                going->setLossModel(shared);
                vars.cdo(going)->fairPremium();
            }

            vars.correlation->setValue(0.6);

            BOOST_CHECK_SMALL(tranche->fairPremium() - premiumOnNewModel(model.factory, 0.6, 0.01, 0.0, 0.2), 1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testBaseCorrelationModelBeforeItsFirstBasket)
{
    BOOST_TEST_MESSAGE("Testing a base-correlation model told of a move before any basket has taken it...");

    SharedModelVars vars(0.3);
    Settings::instance().evaluationDate() = vars.today;
    auto model = vars.baseCorrelationModel();

    BOOST_CHECK_NO_THROW(vars.correlation->setValue(0.6));

    auto basket = vars.basket(0.0, 0.2);
    basket->setLossModel(model);
    BOOST_CHECK_SMALL(vars.cdo(basket)->fairPremium() -
                          premiumOnNewModel(&SharedModelVars::baseCorrelationModel, 0.6, 0.01, 0.0, 0.2),
                      1.0e-12);
}

BOOST_AUTO_TEST_CASE(testHazardMoveOnEveryLossModel)
{
    BOOST_TEST_MESSAGE("Testing a move in the credit curves on every loss model...");

    for (const auto& model : everyLossModel())
    {
        for (Real hazard : {0.03, 0.004})
        {
            BOOST_TEST_CONTEXT(model.name << " moving to a hazard rate of " << hazard)
            {
                SharedModelVars vars(0.3);
                Settings::instance().evaluationDate() = vars.today;
                auto basket = vars.basket(0.0, 0.2);
                basket->setLossModel((vars.*model.factory)());
                auto tranche = vars.cdo(basket);
                const Real before = tranche->fairPremium();

                vars.moveHazard(hazard);

                const Real after = tranche->fairPremium();
                BOOST_CHECK_SMALL(after - premiumOnNewModel(model.factory, 0.3, hazard, 0.0, 0.2), 1.0e-12);
                BOOST_CHECK_GT(std::fabs(after - before), 1.0e-4);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testHazardMoveOfOneNameOnEveryLossModel)
{
    BOOST_TEST_MESSAGE("Testing a move in the credit curve of one name on every loss model...");

    for (const auto& model : everyLossModel())
    {
        BOOST_TEST_CONTEXT(model.name)
        {
            SharedModelVars vars(0.3);
            Settings::instance().evaluationDate() = vars.today;
            auto basket = vars.basket(0.0, 0.2);
            basket->setLossModel((vars.*model.factory)());
            auto tranche = vars.cdo(basket);
            const Real before = tranche->fairPremium();

            vars.lastNameHazard->setValue(0.2);

            SharedModelVars freshVars(0.3);
            freshVars.lastNameHazard->setValue(0.2);
            auto freshBasket = freshVars.basket(0.0, 0.2);
            freshBasket->setLossModel((freshVars.*model.factory)());

            const Real after = tranche->fairPremium();
            BOOST_CHECK_SMALL(after - freshVars.cdo(freshBasket)->fairPremium(), 1.0e-12);
            BOOST_CHECK_GT(std::fabs(after - before), 1.0e-4);
        }
    }
}

BOOST_AUTO_TEST_CASE(testHazardMoveOfAPoolALossModelHasLeft)
{
    BOOST_TEST_MESSAGE("Testing a move in the credit curves of a pool a loss model has left...");

    for (const auto& model : everyLossModel())
    {
        BOOST_TEST_CONTEXT(model.name)
        {
            SharedModelVars left(0.3, Date(), 0.01);
            SharedModelVars holding(0.3, Date(), 0.03);
            Settings::instance().evaluationDate() = left.today;
            auto shared = (left.*model.factory)();
            auto leftBasket = left.basket(0.0, 0.2);
            auto holdingBasket = holding.basket(0.0, 0.2);
            leftBasket->setLossModel(shared);
            holdingBasket->setLossModel(shared);
            auto leftTranche = left.cdo(leftBasket);
            auto holdingTranche = holding.cdo(holdingBasket);
            leftTranche->fairPremium();
            const Real held = holdingTranche->fairPremium();

            left.moveHazard(0.004);

            BOOST_CHECK_SMALL(holdingTranche->fairPremium() - held, 1.0e-12);
            BOOST_CHECK_SMALL(leftTranche->fairPremium() - premiumOnNewModel(model.factory, 0.3, 0.004, 0.0, 0.2),
                              1.0e-12);
            BOOST_CHECK_SMALL(holdingTranche->fairPremium() - held, 1.0e-12);
        }
    }
}

// Twenty names, or the nineteen left once name 3 has defaulted, as a pool on its own. Name 3 can
// also be joined by all the others, or not default at all. They differ in what a model reads per
// name, so that reading one name's data for another's shows. The homogeneous models need every
// name to lose the same on default.
struct NamesAroundADefault
{
    static constexpr Size poolSize = 20;
    static constexpr Size defaultedName = 3;

    enum Defaults
    {
        oneName,
        everyName,
        noName
    };

    Date inception{31, August, 2006};
    Date beforeTheDefault{1, September, 2006};
    Date defaultDate{15, September, 2006};
    Date afterTheDefault{1, November, 2006};
    Date horizon{1, September, 2011};

    Handle<Quote> correlation;
    ext::shared_ptr<Pool> pool;
    std::vector<std::string> names;
    std::vector<Real> notionals, hazards, recoveries;
    std::vector<std::vector<Real>> factors;

    // Under twoKeys every third name is on a key of its own, with a far-off curve under the other one.
    // Names here don't sort as they're added: "issuer-10" comes before "issuer-2".
    NamesAroundADefault(bool sameLossOnDefault, bool onlyWhatIsLeft, Defaults defaults = oneName, bool twoKeys = false)
    : correlation(ext::make_shared<SimpleQuote>(0.3)), pool(ext::make_shared<Pool>())
    {
        const NorthAmericaCorpDefaultKey curveKey(EURCurrency(), SeniorSec, Period(0, Weeks), 10.);
        const NorthAmericaCorpDefaultKey poolKey(EURCurrency(), SeniorSec, Period(), 1.);
        const NorthAmericaCorpDefaultKey otherCurveKey(EURCurrency(), SubUpperTier2, Period(0, Weeks), 10.);
        const NorthAmericaCorpDefaultKey otherPoolKey(EURCurrency(), SubUpperTier2, Period(), 1.);
        for (Size i = 0; i < poolSize; ++i)
        {
            if (onlyWhatIsLeft && i == defaultedName)
                continue;
            names.push_back("issuer-" + std::to_string(i));
            notionals.push_back(sameLossOnDefault ? 100.0 : 100.0 + 8.0 * i);
            hazards.push_back(0.004 + 0.002 * i);
            recoveries.push_back(sameLossOnDefault ? 0.4 : 0.2 + 0.025 * i);
            factors.emplace_back(1, std::sqrt(0.05 + 0.04 * i));

            const bool onTheOtherKey = twoKeys && i % 3 == 0;
            std::vector<std::pair<DefaultProbKey, Handle<DefaultProbabilityTermStructure>>> probabilities;
            probabilities.emplace_back(
                onTheOtherKey ? otherCurveKey : curveKey,
                Handle<DefaultProbabilityTermStructure>(ext::make_shared<FlatHazardRate>(
                    inception, makeQuoteHandle(hazards.back()), ActualActual(ActualActual::ISDA))));
            if (twoKeys)
                probabilities.emplace_back(onTheOtherKey ? curveKey : otherCurveKey,
                                           Handle<DefaultProbabilityTermStructure>(ext::make_shared<FlatHazardRate>(
                                               inception, makeQuoteHandle(0.5), ActualActual(ActualActual::ISDA))));
            DefaultEventSet events;
            if ((i == defaultedName && defaults == oneName) || defaults == everyName)
                events.insert(ext::make_shared<FailureToPayEvent>(defaultDate, EURCurrency(),
                                                                  onTheOtherKey ? SubUpperTier2 : SeniorSec, 10.0,
                                                                  defaultDate + 5, recoveries.back()));
            pool->add(names.back(), Issuer(probabilities, events), onTheOtherKey ? otherPoolKey : poolKey);
        }
    }

    ext::shared_ptr<GaussianConstantLossLM> latentModel() const
    {
        return ext::make_shared<GaussianConstantLossLM>(
            factors, recoveries, LatentModelIntegrationType::GaussianQuadrature, GaussianCopulaPolicy::initTraits());
    }

    static TCopulaPolicy::initTraits tTraits()
    {
        TCopulaPolicy::initTraits traits;
        traits.tOrders = std::vector<Integer>(2, 3);
        return traits;
    }

    // Under a T copula each name has a distribution of its own, where the Gaussian one is shared.
    ext::shared_ptr<TConstantLossLM> tLatentModel() const
    {
        return ext::make_shared<TConstantLossLM>(factors, recoveries, LatentModelIntegrationType::GaussianQuadrature,
                                                 tTraits());
    }

    ext::shared_ptr<DefaultLossModel> lhpModel() const
    {
        return ext::make_shared<GaussianLHPLossModel>(correlation, recoveries);
    }

    // With an odd number of buckets, so that no tranche limit used here falls on an edge
    // between two, where the last bit of the limit would decide the bucket.
    ext::shared_ptr<DefaultLossModel> homogeneousModel() const
    {
        return ext::make_shared<HomogGaussPoolLossModel>(latentModel(), 101, 5., -5., 15);
    }

    ext::shared_ptr<DefaultLossModel> inhomogeneousModel() const
    {
        return ext::make_shared<IHGaussPoolLossModel>(latentModel(), 101, 5., -5., 15);
    }

    ext::shared_ptr<DefaultLossModel> binomialModel() const
    {
        return ext::make_shared<GaussianBinomialLossModel>(latentModel());
    }

    ext::shared_ptr<DefaultLossModel> recursiveModel() const
    {
        return ext::make_shared<RecursiveGaussLossModel>(latentModel(), 4);
    }

    ext::shared_ptr<DefaultLossModel> saddlePointModel() const
    {
        return ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(latentModel());
    }

    ext::shared_ptr<DefaultLossModel> tHomogeneousModel() const
    {
        return ext::make_shared<HomogTPoolLossModel>(tLatentModel(), 101, 5., -5., 15);
    }

    ext::shared_ptr<DefaultLossModel> tInhomogeneousModel() const
    {
        return ext::make_shared<IHStudentPoolLossModel>(tLatentModel(), 101, 5., -5., 15);
    }

    ext::shared_ptr<DefaultLossModel> randomDefaultModel() const
    {
        return ext::make_shared<RandomDefaultLM<GaussianCopulaPolicy>>(latentModel(), 2000);
    }

    ext::shared_ptr<DefaultLossModel> randomLossModel() const
    {
        std::vector<std::vector<Real>> doubled(factors);
        doubled.insert(doubled.end(), factors.begin(), factors.end());
        const auto latent = ext::make_shared<GaussianSpotLossLM>(doubled, recoveries, 2.2,
                                                                 LatentModelIntegrationType::GaussianQuadrature,
                                                                 GaussianCopulaPolicy::initTraits());
        return ext::make_shared<RandomLossLM<GaussianCopulaPolicy>>(latent, 2000, 1.0e-6, 2863311530UL);
    }

    ext::shared_ptr<DefaultLossModel> tBinomialModel() const
    {
        return ext::make_shared<TBinomialLossModel>(tLatentModel());
    }

    ext::shared_ptr<DefaultLossModel> tRecursiveModel() const
    {
        return ext::make_shared<RecursiveLossModel<TCopulaPolicy>>(tLatentModel(), 4);
    }

    ext::shared_ptr<DefaultLossModel> tSaddlePointModel() const
    {
        return ext::make_shared<SaddlePointLossModel<TCopulaPolicy>>(tLatentModel());
    }

    // By default correlation goes up with the loss level, so that the levels a model reads show
    // in what it says.
    template <class Model>
    ext::shared_ptr<DefaultLossModel> baseCorrelationModel(const typename Model::copulaType::initTraits& traits,
                                                           Real atLowLevel = 0.2,
                                                           Real atHighLevel = 0.4) const
    {
        const Handle<Quote> low = makeQuoteHandle(atLowLevel);
        const Handle<Quote> high = makeQuoteHandle(atHighLevel);
        const std::vector<std::vector<Handle<Quote>>> quotes = {{low, low}, {high, high}};
        auto surface = ext::make_shared<BaseCorrelationTermStructure<BilinearInterpolation>>(
            0, TARGET(), Unadjusted, std::vector<Period>{Period(1, Years), Period(10, Years)},
            std::vector<Real>{0.03, 0.5}, quotes, Actual365Fixed());
        surface->enableExtrapolation();
        return ext::make_shared<BaseCorrelationLossModel<Model, BilinearInterpolation>>(
            Handle<BaseCorrelationTermStructure<BilinearInterpolation>>(surface), recoveries, traits);
    }

    ext::shared_ptr<DefaultLossModel> baseCorrelationOnLhp() const
    {
        return baseCorrelationModel<GaussianLHPLossModel>(GaussianCopulaPolicy::initTraits());
    }

    ext::shared_ptr<DefaultLossModel> baseCorrelationOnBinomial() const
    {
        return baseCorrelationModel<GaussianBinomialLossModel>(GaussianCopulaPolicy::initTraits());
    }

    ext::shared_ptr<DefaultLossModel> baseCorrelationOnTBinomial() const
    {
        return baseCorrelationModel<TBinomialLossModel>(tTraits());
    }

    ext::shared_ptr<DefaultLossModel> baseCorrelationOnInhomogeneous() const
    {
        return baseCorrelationModel<IHGaussPoolLossModel>(GaussianCopulaPolicy::initTraits());
    }

    ext::shared_ptr<Basket> basket(Real attachment, Real detachment) const
    {
        return ext::make_shared<Basket>(inception, names, notionals, pool, attachment, detachment);
    }
};

// What a model expects a basket to lose, leaving out what it has lost already.
Real lossOnLiveNames(const Basket& basket, const Date& d)
{
    return basket.expectedTrancheLoss(d) - (basket.trancheNotional() - basket.remainingTrancheNotional());
}

struct ModelAroundADefault
{
    std::string name;
    ext::shared_ptr<DefaultLossModel> (NamesAroundADefault::*factory)() const;
    bool needsTheSameLossOnDefault;
};

std::vector<ModelAroundADefault> modelsAroundADefault()
{
    return {{"LHP", &NamesAroundADefault::lhpModel, false},
            {"homogeneous", &NamesAroundADefault::homogeneousModel, true},
            {"binomial", &NamesAroundADefault::binomialModel, false},
            {"recursive", &NamesAroundADefault::recursiveModel, false},
            {"saddle point", &NamesAroundADefault::saddlePointModel, false},
            {"inhomogeneous", &NamesAroundADefault::inhomogeneousModel, false},
            {"T homogeneous", &NamesAroundADefault::tHomogeneousModel, true},
            {"T binomial", &NamesAroundADefault::tBinomialModel, false},
            {"T recursive", &NamesAroundADefault::tRecursiveModel, false},
            {"T saddle point", &NamesAroundADefault::tSaddlePointModel, false},
            {"T inhomogeneous", &NamesAroundADefault::tInhomogeneousModel, false}};
}

// These have no percentile or shortfall to ask for.
std::vector<ModelAroundADefault> baseCorrelationModels()
{
    return {{"base correlation on LHP", &NamesAroundADefault::baseCorrelationOnLhp, false},
            {"base correlation on binomial", &NamesAroundADefault::baseCorrelationOnBinomial, false},
            {"base correlation on T binomial", &NamesAroundADefault::baseCorrelationOnTBinomial, false},
            {"base correlation on inhomogeneous", &NamesAroundADefault::baseCorrelationOnInhomogeneous, false}};
}

BOOST_AUTO_TEST_CASE(testBasketDataOnTheNamesLeftAfterADefault)
{
    BOOST_TEST_MESSAGE("Testing what a basket says about the names left after a default...");

    const NamesAroundADefault all(false, false);
    const NamesAroundADefault left(false, true);
    Settings::instance().evaluationDate() = all.afterTheDefault;

    const auto basket = all.basket(0.0, 0.1);
    const std::vector<Real> notionals = basket->remainingNotionals(all.afterTheDefault);
    const std::vector<Probability> probabilities = basket->remainingProbabilities(all.horizon);

    BOOST_REQUIRE_EQUAL(notionals.size(), left.notionals.size());
    BOOST_REQUIRE_EQUAL(probabilities.size(), left.notionals.size());
    for (Size i = 0; i < notionals.size(); ++i)
    {
        BOOST_TEST_CONTEXT("name " << left.names[i])
        {
            BOOST_CHECK_EQUAL(basket->remainingNames(all.afterTheDefault)[i], left.names[i]);
            BOOST_CHECK_EQUAL(basket->remainingNotionals()[i], left.notionals[i]);
            BOOST_CHECK_EQUAL(notionals[i], left.notionals[i]);
            const Probability expected = left.pool->get(left.names[i])
                                             .defaultProbability(left.pool->defaultKey(left.names[i]))
                                             ->defaultProbability(all.horizon, true);
            BOOST_CHECK_EQUAL(probabilities[i], expected);
        }
    }
}

BOOST_AUTO_TEST_CASE(testLossModelsOnTheNamesLeftAfterADefault)
{
    BOOST_TEST_MESSAGE("Testing loss models on the names left after a default...");

    for (const auto& model : modelsAroundADefault())
    {
        for (bool sameLoss : {true, false})
        {
            if (model.needsTheSameLossOnDefault && !sameLoss)
                continue;
            for (auto tranche : {std::make_pair(0.0, 0.1), std::make_pair(0.1, 0.3)})
            {
                BOOST_TEST_CONTEXT(model.name << (sameLoss ? ", the same loss on default" : ", different names")
                                              << ", tranche " << tranche.first << " to " << tranche.second)
                {
                    const NamesAroundADefault all(sameLoss, false);
                    const NamesAroundADefault left(sameLoss, true);
                    Settings::instance().evaluationDate() = all.afterTheDefault;

                    const auto basket = all.basket(tranche.first, tranche.second);
                    const Date today = all.afterTheDefault;
                    const Real notional = basket->remainingNotional(today);
                    const auto reference = left.basket(basket->remainingAttachmentAmount(today) / notional,
                                                       basket->remainingDetachmentAmount(today) / notional);

                    basket->setLossModel((all.*model.factory)());
                    reference->setLossModel((left.*model.factory)());

                    const Real tolerance = 1.0e-9;
                    BOOST_CHECK_SMALL(lossOnLiveNames(*basket, all.horizon) - lossOnLiveNames(*reference, all.horizon),
                                      tolerance);
                    // What an engine asks for a coupon that started before the default.
                    BOOST_CHECK_SMALL(lossOnLiveNames(*basket, all.beforeTheDefault) -
                                          lossOnLiveNames(*reference, all.beforeTheDefault),
                                      tolerance);
                    BOOST_CHECK_SMALL(basket->percentile(all.horizon, 0.95) - reference->percentile(all.horizon, 0.95),
                                      tolerance);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testLossModelsBeforeADefaultStillToCome)
{
    BOOST_TEST_MESSAGE("Testing loss models with a default dated after the evaluation date...");

    // A failure to pay doesn't match a key until it has happened, so a bankruptcy shows this.
    const Date defaultDate(15, September, 2006);

    for (const auto& model : everyLossModel())
    {
        BOOST_TEST_CONTEXT(model.name)
        {
            SharedModelVars programmed(0.3, defaultDate, 0.01, true);
            SharedModelVars none(0.3);
            Settings::instance().evaluationDate() = none.today;

            auto withEvent = programmed.basket(0.0, 0.2);
            withEvent->setLossModel((programmed.*model.factory)());
            auto withoutEvent = none.basket(0.0, 0.2);
            withoutEvent->setLossModel((none.*model.factory)());

            BOOST_CHECK_EQUAL(withEvent->remainingSize(programmed.schedule.endDate()), Size(19));
            BOOST_CHECK_SMALL(programmed.cdo(withEvent)->fairPremium() - none.cdo(withoutEvent)->fairPremium(),
                              1.0e-12);
        }
    }

    using Factory = ext::shared_ptr<DefaultLossModel> (SharedModelVars::*)() const;
    const std::vector<std::pair<std::string, Factory>> withStatistics = {
        {"LHP", &SharedModelVars::lhpModel},
        {"homogeneous", &SharedModelVars::homogeneousModel},
        {"inhomogeneous", &SharedModelVars::inhomogeneousModel},
        {"binomial", &SharedModelVars::binomialModel},
        {"recursive", &SharedModelVars::recursiveModel},
        {"saddle point", &SharedModelVars::saddlePointModel}};
    for (const auto& model : withStatistics)
    {
        BOOST_TEST_CONTEXT(model.first)
        {
            SharedModelVars programmed(0.3, defaultDate, 0.01, true);
            SharedModelVars none(0.3);
            Settings::instance().evaluationDate() = none.today;

            auto withEvent = programmed.basket(0.0, 0.2);
            withEvent->setLossModel((programmed.*model.second)());
            auto withoutEvent = none.basket(0.0, 0.2);
            withoutEvent->setLossModel((none.*model.second)());

            const Date horizon = programmed.schedule.endDate();
            BOOST_CHECK_SMALL(withEvent->percentile(horizon, 0.95) - withoutEvent->percentile(horizon, 0.95), 1.0e-9);
            BOOST_CHECK_SMALL(
                withEvent->expectedShortfall(horizon, 0.95) - withoutEvent->expectedShortfall(horizon, 0.95), 1.0e-9);
        }
    }
}

BOOST_AUTO_TEST_CASE(testLhpProbabilityOverALossBeforeADefaultStillToCome)
{
    BOOST_TEST_MESSAGE("Testing the LHP model's probability of a loss with a default still to come...");

    SharedModelVars programmed(0.3, Date(15, September, 2006), 0.01, true);
    SharedModelVars none(0.3);
    Settings::instance().evaluationDate() = none.today;

    auto withEvent = programmed.basket(0.0, 0.2);
    withEvent->setLossModel(programmed.lhpModel());
    auto withoutEvent = none.basket(0.0, 0.2);
    withoutEvent->setLossModel(none.lhpModel());

    const Date horizon = programmed.schedule.endDate();
    BOOST_CHECK_SMALL(withEvent->probOverLoss(horizon, 0.5) - withoutEvent->probOverLoss(horizon, 0.5), 1.0e-12);
}

// A tranche of NamesAroundADefault's basket, with what the default leaves it worked out by
// hand. Name 3 of 20 costs 100 * (1 - 0.4) = 60 of 2000 with the same loss on default, and
// 124 * (1 - 0.275) = 89.9 of 3520 with different names.
struct TrancheAfterADefault
{
    Real attachment, detachment;
    Real remainingAttachment, remainingDetachment, realized;
};

std::vector<TrancheAfterADefault> tranchesAfterADefault(bool sameLossOnDefault)
{
    if (sameLossOnDefault)
        return {{0.0, 0.02, 0.0, 0.0, 40.0},   // wiped out
                {0.0, 0.1, 0.0, 140.0, 60.0},  // the first to lose
                {0.02, 0.1, 0.0, 140.0, 20.0}, // the default reaches into it
                {0.05, 0.1, 40.0, 140.0, 0.0}, // the default falls short of it
                {0.1, 0.3, 140.0, 540.0, 0.0}};
    return {{0.0, 0.02, 0.0, 0.0, 70.4},
            {0.0, 0.1, 0.0, 262.1, 89.9},
            {0.02, 0.1, 0.0, 262.1, 19.5},
            {0.05, 0.1, 86.1, 262.1, 0.0},
            {0.1, 0.3, 262.1, 966.1, 0.0}};
}

// The tranche as it stands on the names left, with no default among them. Null if it's wiped out. The basket sums its
// amounts name by name, so limits given as their ratios to the notional can come out a double or two off: 140 and 540
// of 1,900 come out as 139.99999999999997 and 540.00000000000011. Where names lose alike, P(L >= y) steps at each
// multiple of their loss, 540 among them, so the probability of losing a whole tranche that detaches a double above
// one leaves out its step; the saddle point's does since #309, and the recursive model's distribution does too. So
// the ratio within two doubles of its own that gives the amount the default leaves is taken, and on names that lose
// alike one must.
ext::shared_ptr<Basket> whatIsLeftOf(const TrancheAfterADefault& tranche, const NamesAroundADefault& left)
{
    if (tranche.remainingDetachment == 0.0)
        return nullptr;
    const Real notional = std::accumulate(left.notionals.begin(), left.notionals.end(), Real(0.0));
    bool alike = true;
    for (Size i = 1; i < left.notionals.size(); ++i)
        alike =
            alike && left.notionals[i] * (1.0 - left.recoveries[i]) == left.notionals[0] * (1.0 - left.recoveries[0]);
    const auto ratioFor = [&](Real amount, bool attachment)
    {
        const Real ratio = amount / notional;
        for (int k : {0, 1, -1, 2, -2})
        {
            Real moved = ratio;
            for (int j = 0; j < std::abs(k); ++j)
                moved = std::nextafter(moved, k > 0 ? 1.0 : 0.0);
            const auto basket = attachment ? left.basket(moved, 1.0) : left.basket(0.0, moved);
            if ((attachment ? basket->attachmentAmount() : basket->detachmentAmount()) == amount)
                return moved;
        }
        QL_REQUIRE(!alike, "no ratio within two doubles of " << ratio << " gives the amount " << amount);
        return ratio;
    };
    return left.basket(ratioFor(tranche.remainingAttachment, true), ratioFor(tranche.remainingDetachment, false));
}

BOOST_AUTO_TEST_CASE(testBasketAmountsAfterADefault)
{
    BOOST_TEST_MESSAGE("Testing the amounts a default leaves a tranche...");

    const Real tolerance = 1.0e-9;
    for (bool sameLoss : {true, false})
    {
        const NamesAroundADefault all(sameLoss, false);
        const Date today = all.afterTheDefault;
        Settings::instance().evaluationDate() = today;
        for (const auto& tranche : tranchesAfterADefault(sameLoss))
        {
            BOOST_TEST_CONTEXT((sameLoss ? "the same loss on default" : "different names")
                               << ", tranche " << tranche.attachment << " to " << tranche.detachment)
            {
                const auto basket = all.basket(tranche.attachment, tranche.detachment);

                // Before anything is calculated, with no model.
                BOOST_CHECK_SMALL(basket->remainingAttachmentAmount() - tranche.remainingAttachment, tolerance);
                BOOST_CHECK_SMALL(basket->remainingDetachmentAmount() - tranche.remainingDetachment, tolerance);

                BOOST_CHECK_SMALL(basket->remainingAttachmentAmount(today) - tranche.remainingAttachment, tolerance);
                BOOST_CHECK_SMALL(basket->remainingDetachmentAmount(today) - tranche.remainingDetachment, tolerance);

                // Nothing was lost before the default.
                BOOST_CHECK_EQUAL(basket->remainingAttachmentAmount(all.beforeTheDefault), basket->attachmentAmount());
                BOOST_CHECK_EQUAL(basket->remainingDetachmentAmount(all.beforeTheDefault), basket->detachmentAmount());

                basket->setLossModel(all.lhpModel());
                BOOST_CHECK_SMALL(basket->remainingTrancheNotional() -
                                      (tranche.remainingDetachment - tranche.remainingAttachment),
                                  tolerance);
                BOOST_CHECK_SMALL(basket->trancheNotional() - basket->remainingTrancheNotional() - tranche.realized,
                                  tolerance);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testExpectedTrancheLossAfterADefault)
{
    BOOST_TEST_MESSAGE("Testing what loss models expect a tranche to lose after a default...");

    const Real tolerance = 1.0e-9;
    for (const auto& model : modelsAroundADefault())
    {
        for (bool sameLoss : {true, false})
        {
            if (model.needsTheSameLossOnDefault && !sameLoss)
                continue;
            for (const auto& tranche : tranchesAfterADefault(sameLoss))
            {
                BOOST_TEST_CONTEXT(model.name << (sameLoss ? ", the same loss on default" : ", different names")
                                              << ", tranche " << tranche.attachment << " to " << tranche.detachment)
                {
                    const NamesAroundADefault all(sameLoss, false);
                    const NamesAroundADefault left(sameLoss, true);
                    Settings::instance().evaluationDate() = all.afterTheDefault;

                    const auto basket = all.basket(tranche.attachment, tranche.detachment);
                    basket->setLossModel((all.*model.factory)());
                    const auto reference = whatIsLeftOf(tranche, left);
                    if (reference != nullptr)
                        reference->setLossModel((left.*model.factory)());

                    // At the second date, as an engine asks for a coupon that started before the default.
                    for (const Date& d : {all.horizon, all.beforeTheDefault})
                    {
                        const Real onNamesLeft = reference != nullptr ? reference->expectedTrancheLoss(d) : 0.0;
                        BOOST_CHECK_SMALL(basket->expectedTrancheLoss(d) - tranche.realized - onNamesLeft, tolerance);
                    }

                    // These are of what the tranche can still lose.
                    const Real percentile = reference != nullptr ? reference->percentile(all.horizon, 0.95) : 0.0;
                    BOOST_CHECK_SMALL(basket->percentile(all.horizon, 0.95) - percentile, tolerance);
                    if (reference == nullptr)
                        BOOST_CHECK_EQUAL(basket->expectedShortfall(all.horizon, 0.95), 0.0);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testProbabilityOverALossAfterADefault)
{
    BOOST_TEST_MESSAGE("Testing the probability of a tranche losing an amount after a default...");

    using Factory = ext::shared_ptr<DefaultLossModel> (NamesAroundADefault::*)() const;
    const std::vector<std::pair<std::string, Factory>> models = {
        {"LHP", &NamesAroundADefault::lhpModel}, {"saddle point", &NamesAroundADefault::saddlePointModel}};
    for (const auto& model : models)
    {
        for (bool sameLoss : {true, false})
        {
            const Real settledLoss = sameLoss ? 60.0 : 89.9;
            for (const auto& tranche : tranchesAfterADefault(sameLoss))
            {
                for (Real fraction : {0.0, 0.1, 0.25, 0.5, 0.75, 1.0})
                {
                    BOOST_TEST_CONTEXT(model.first << (sameLoss ? ", the same loss on default" : ", different names")
                                                   << ", tranche " << tranche.attachment << " to " << tranche.detachment
                                                   << ", a fraction " << fraction << " of it")
                    {
                        const NamesAroundADefault all(sameLoss, false);
                        const NamesAroundADefault left(sameLoss, true);
                        Settings::instance().evaluationDate() = all.afterTheDefault;

                        const auto basket = all.basket(tranche.attachment, tranche.detachment);
                        basket->setLossModel((all.*model.second)());

                        const Real level = basket->attachmentAmount() +
                                           fraction * (basket->detachmentAmount() - basket->attachmentAmount());
                        Probability expected = 1.0;
                        if (level > settledLoss)
                        {
                            const auto reference = whatIsLeftOf(tranche, left);
                            reference->setLossModel((left.*model.second)());
                            expected = reference->probOverLoss(
                                all.horizon, (level - settledLoss - tranche.remainingAttachment) /
                                                 (tranche.remainingDetachment - tranche.remainingAttachment));
                        }
                        BOOST_CHECK_SMALL(basket->probOverLoss(all.horizon, fraction) - expected, 1.0e-9);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSaddlePointProbabilityOverALossOnNamesThatDiffer)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's probability of a loss on names that differ...");

    // Before #160 the saddle point's search was bracketed by bounds worked out from the name
    // with the largest loss alone, which aren't bounds where names differ: on the 19 names left
    // after a default, which lose 80 to 99 each, the probability of a loss on 0 to 10 % came
    // out at up to 1.88e7, and the percentile at 0.3 at 87.45. Up to the smallest loss, the
    // loss reaches a level if any name defaults, so the probability is exact there.
    const NamesAroundADefault left(false, true);
    Settings::instance().evaluationDate() = left.afterTheDefault;
    const auto basket = left.basket(0.0, 0.1);
    basket->setLossModel(left.saddlePointModel());

    const auto latent = left.latentModel();
    std::vector<Real> inverse = basket->remainingProbabilities(left.horizon);
    for (Size i = 0; i < inverse.size(); ++i)
        inverse[i] = latent->inverseCumulativeY(inverse[i], i);
    const Probability anyLoss = latent->integratedExpectedValue(
        [&](const std::vector<Real>& factor)
        {
            Probability none = 1.0;
            for (Size i = 0; i < inverse.size(); ++i)
                none *= 1.0 - latent->conditionalDefaultProbabilityInvP(inverse[i], i, factor);
            return 1.0 - none;
        });
    Real smallestLoss = QL_MAX_REAL;
    for (Size i = 0; i < left.notionals.size(); ++i)
        smallestLoss = std::min(smallestLoss, left.notionals[i] * (1.0 - left.recoveries[i]));

    Probability previous = 1.0;
    for (Real fraction : {0.0025, 0.01, 0.05, 0.1, 0.25, 0.5, 0.75, 1.0})
    {
        BOOST_TEST_CONTEXT("a fraction " << fraction << " of the tranche")
        {
            const Probability probability = basket->probOverLoss(left.horizon, fraction);
            BOOST_CHECK_GE(probability, 0.0);
            BOOST_CHECK_LE(probability, previous);
            if (fraction * basket->remainingDetachmentAmount() <= smallestLoss)
                BOOST_CHECK_CLOSE_FRACTION(probability, anyLoss, 1.0e-12);
            previous = probability;
        }
    }
    // the probability of no loss is 1 - anyLoss, about 0.45
    BOOST_CHECK_EQUAL(basket->percentile(left.horizon, 0.3), 0.0);
}

// Four names with the hazards given, and recoveries of 0.4, loadings of sqrt(0.3) and notionals of 100 unless given,
// on one factor, Gaussian copula; a saddle-point model on the whole pool, and the exact probability of a loss of at
// least y.
struct FourNames
{
    Date today{31, August, 2006};
    Date horizon{1, September, 2011};
    std::vector<std::string> names;
    std::vector<Real> notionals;
    std::vector<Real> recoveries;
    ext::shared_ptr<Pool> pool = ext::make_shared<Pool>();
    ext::shared_ptr<GaussianConstantLossLM> latent;
    ext::shared_ptr<SaddlePointLossModel<GaussianCopulaPolicy>> model;
    ext::shared_ptr<Basket> basket;
    Real trancheNotional;

    FourNames(const std::vector<Real>& hazards,
              std::vector<Real> recoveries = std::vector<Real>(4, 0.4),
              const std::vector<Real>& loadings = std::vector<Real>(4, std::sqrt(0.3)),
              std::vector<Real> notionals = std::vector<Real>(4, 100.0))
    : notionals(std::move(notionals)), recoveries(std::move(recoveries))
    {
        Settings::instance().evaluationDate() = today;
        const NorthAmericaCorpDefaultKey key(EURCurrency(), SeniorSec, Period(), 1.);
        for (Size i = 0; i < hazards.size(); ++i)
        {
            names.push_back("issuer-" + std::to_string(i));
            const Handle<DefaultProbabilityTermStructure> curve(
                ext::make_shared<FlatHazardRate>(today, makeQuoteHandle(hazards[i]), ActualActual(ActualActual::ISDA)));
            pool->add(names.back(), Issuer(std::vector<Issuer::key_curve_pair>(1, std::make_pair(key, curve))), key);
        }
        std::vector<std::vector<Real>> factors;
        for (Real loading : loadings)
            factors.emplace_back(1, loading);
        const auto latentModel = [&]
        {
            return ext::make_shared<GaussianConstantLossLM>(factors, this->recoveries,
                                                            LatentModelIntegrationType::GaussianQuadrature,
                                                            GaussianCopulaPolicy::initTraits());
        };
        latent = latentModel();
        model = ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(latentModel());
        basket = ext::make_shared<Basket>(today, names, this->notionals, pool, 0.0, 1.0);
        basket->setLossModel(model);
        // the basket hands itself to the model as it first calculates, which the model's own statistics need
        trancheNotional = basket->remainingTrancheNotional();
    }

    // P(L >= y) at the horizon, exact: over the 16 sets of defaults given the factor, integrated on the latent
    // model's own rule
    Probability exactOver(Real y) const
    {
        std::vector<Real> inverse = basket->remainingProbabilities(horizon);
        for (Size i = 0; i < inverse.size(); ++i)
            inverse[i] = latent->inverseCumulativeY(inverse[i], i);
        return latent->integratedExpectedValue(
            [&](const std::vector<Real>& factor)
            {
                Probability over = 0.0;
                for (unsigned set = 0; set < 16; ++set)
                {
                    Probability p = 1.0;
                    Real loss = 0.0;
                    for (Size i = 0; i < 4; ++i)
                    {
                        const Probability pi = latent->conditionalDefaultProbabilityInvP(inverse[i], i, factor);
                        if (set & (1U << i))
                        {
                            p *= pi;
                            loss += notionals[i] * (1.0 - recoveries[i]);
                        }
                        else
                            p *= 1.0 - pi;
                    }
                    if (loss >= y)
                        over += p;
                }
                return over;
            });
    }
};

BOOST_AUTO_TEST_CASE(testSaddlePointWhereTheFactorMakesNamesCertain)
{
    BOOST_TEST_MESSAGE("Testing the saddle point where the factor makes names certain to default...");

    /* At a factor node where names default with a probability of 1.0 in double, the loss they make is certain, and a
       level within rounding of it reached the saddle-point search, though K' is flat there. The tail probability and
       the density came out NaN, and the percentile and shortfall threw (#280). The certain names are now a fixed
       loss, the exact regions apply to the others, and the regions are tested in amounts summed with compensation,
       not in fractions of the notional, so that a level that is a sum of the names' losses falls on the right side
       of it. */

    // the issue's pool: 20 names that each lose 60, before any default
    {
        const NamesAroundADefault all(true, false, NamesAroundADefault::noName);
        Settings::instance().evaluationDate() = all.inception;
        for (const auto& [attachment, detachment] :
             {std::pair<Real, Real>(0.0, 0.06), std::pair<Real, Real>(0.03, 0.06), std::pair<Real, Real>(0.06, 0.09),
              std::pair<Real, Real>(0.0, 1.0)})
        {
            BOOST_TEST_CONTEXT("names alike, tranche [" << attachment << ", " << detachment << "]")
            {
                const auto basket = all.basket(attachment, detachment);
                basket->setLossModel(all.saddlePointModel());
                const Probability atDetachment = basket->probOverLoss(all.horizon, 1.0);
                BOOST_CHECK_GE(atDetachment, 0.0); // false for NaN
                BOOST_CHECK_LE(atDetachment, basket->probOverLoss(all.horizon, 0.5));
                Real percentile = -1.0, shortfall = -1.0;
                BOOST_CHECK_NO_THROW(percentile = basket->percentile(all.horizon, 0.95));
                BOOST_CHECK_NO_THROW(shortfall = basket->expectedShortfall(all.horizon, 0.95));
                BOOST_CHECK_GE(percentile, 0.0);
                BOOST_CHECK_LE(percentile, basket->remainingTrancheNotional());
                BOOST_CHECK_GE(shortfall, percentile);
            }
        }
        const auto model = ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(all.latentModel());
        const auto basket = all.basket(0.0, 1.0);
        basket->setLossModel(model);
        // the basket hands itself to the model as it first calculates, which the model's own statistics need
        BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 2000.0);
        // a step of one double in the level moves the tail probability by less than its rounding, which can put it
        // an ulp above the previous level's, so the order is checked to 1e-12
        Probability previous = 1.0;
        for (Real defaults : {1.0, 2.0, 3.0, 4.0})
        {
            for (Real y :
                 {std::nextafter(60.0 * defaults, 0.0), 60.0 * defaults, std::nextafter(60.0 * defaults, QL_MAX_REAL)})
            {
                BOOST_TEST_CONTEXT("names alike, a loss of " << std::setprecision(17) << y)
                {
                    const Probability p = model->probOverPortfLoss(all.horizon, y);
                    BOOST_CHECK_GE(p, 0.0);
                    BOOST_CHECK_LE(p, previous + 1.0e-12);
                    BOOST_CHECK(std::isfinite(model->probDensity(all.horizon, y)));
                    previous = p;
                }
            }
        }
    }

    // the same names that differ, losing 80 to 99: within rounding of the loss of the names with the largest
    // loadings, which the lowest nodes make certain
    {
        const NamesAroundADefault differ(false, false, NamesAroundADefault::noName);
        Settings::instance().evaluationDate() = differ.inception;
        const auto model = ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(differ.latentModel());
        const auto basket = differ.basket(0.0, 1.0);
        basket->setLossModel(model);
        BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 3520.0);
        Real certain = 0.0;
        for (Size i = NamesAroundADefault::poolSize; i-- > NamesAroundADefault::poolSize - 3;)
        {
            certain += differ.notionals[i] * (1.0 - differ.recoveries[i]);
            Real y = certain;
            for (int k = 0; k < 2; ++k)
                y = std::nextafter(y, 0.0);
            Probability previous = 1.0;
            for (int k = 0; k < 5; ++k, y = std::nextafter(y, QL_MAX_REAL))
            {
                BOOST_TEST_CONTEXT("names that differ, a loss of " << std::setprecision(17) << y)
                {
                    const Probability p = model->probOverPortfLoss(differ.horizon, y);
                    BOOST_CHECK_GE(p, 0.0);
                    BOOST_CHECK_LE(p, previous + 1.0e-12);
                    BOOST_CHECK(std::isfinite(model->probDensity(differ.horizon, y)));
                    previous = p;
                }
            }
        }
        // every loss but the smallest, and every loss, summed in the names' order: 1767.0000000000005 and
        // 1847.0000000000005, where their real sums are 1,767 and 1,847 less 0.375 of an ulp. Only all 20 defaults
        // reach the first, and nothing reaches the second
        {
            Real total = 0.0, smallest = QL_MAX_REAL;
            for (Size i = 0; i < NamesAroundADefault::poolSize; ++i)
            {
                const Real loss = differ.notionals[i] * (1.0 - differ.recoveries[i]);
                total += loss;
                smallest = std::min(smallest, loss);
            }
            const auto latent = differ.latentModel();
            std::vector<Real> inverse = basket->remainingProbabilities(differ.horizon);
            for (Size i = 0; i < inverse.size(); ++i)
                inverse[i] = latent->inverseCumulativeY(inverse[i], i);
            const Probability all = latent->integratedExpectedValue(
                [&](const std::vector<Real>& factor)
                {
                    Probability p = 1.0;
                    for (Size i = 0; i < inverse.size(); ++i)
                        p *= latent->conditionalDefaultProbabilityInvP(inverse[i], i, factor);
                    return p;
                });
            BOOST_TEST_CONTEXT("names that differ, a loss of " << std::setprecision(17) << total - smallest)
            {
                BOOST_CHECK_CLOSE_FRACTION(model->probOverPortfLoss(differ.horizon, total - smallest), all, 1.0e-12);
                BOOST_CHECK_EQUAL(model->probDensity(differ.horizon, total - smallest), 0.0);
            }
            BOOST_TEST_CONTEXT("names that differ, a loss of " << std::setprecision(17) << total)
            {
                BOOST_CHECK_EQUAL(model->probOverPortfLoss(differ.horizon, total), 0.0);
                BOOST_CHECK_EQUAL(model->probDensity(differ.horizon, total), 0.0);
            }
        }
    }

    // two names certain at every node (a hazard of 10), two not: every level is in an exact region once the certain
    // loss, 120, is taken out
    {
        const FourNames four({10.0, 0.01, 10.0, 0.02});
        for (Real y : {60.0, std::nextafter(120.0, 0.0), 120.0, std::nextafter(120.0, QL_MAX_REAL), 150.0, 180.0, 210.0,
                       240.0, 241.0})
        {
            BOOST_TEST_CONTEXT("two names certain, a loss of " << std::setprecision(17) << y)
            {
                BOOST_CHECK_SMALL(four.model->probOverPortfLoss(four.horizon, y) - four.exactOver(y), 1.0e-12);
            }
        }
        // no loss falls strictly between the certain 120 and the next default
        for (Real y : {120.0, 150.0})
            BOOST_CHECK_EQUAL(four.model->probDensity(four.horizon, y), 0.0);
        // P jumps across 1 - p at the certain loss, 120, and at 180, and the percentile is the atom (#307)
        BOOST_CHECK_SMALL(four.basket->percentile(four.horizon, 0.5) - 120.0, 1.0e-9);
        BOOST_CHECK_SMALL(four.basket->percentile(four.horizon, 0.97) - 180.0, 1.0e-9);
    }

    // three names certain: in fractions of the notional, three losses of 0.15 sum to 0.44999999999999996, below
    // 180 / 400 = 0.45, so a loss of 180 looked beyond any three names, and only all four defaults reached it
    {
        const FourNames four({10.0, 10.0, 10.0, 0.01});
        for (Real y : {std::nextafter(180.0, 0.0), 180.0, std::nextafter(180.0, QL_MAX_REAL), 240.0, 241.0})
        {
            BOOST_TEST_CONTEXT("three names certain, a loss of " << std::setprecision(17) << y)
            {
                BOOST_CHECK_SMALL(four.model->probOverPortfLoss(four.horizon, y) - four.exactOver(y), 1.0e-12);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSaddlePointWithANameThatLosesNothing)
{
    BOOST_TEST_MESSAGE("Testing the saddle point on a pool with a name that loses nothing...");

    /* A name with a recovery of 1 loses nothing on default, and it set the smallest loss of a name, which bounds the
       regions where the distribution given the factor is exact, to 0. Neither region was left, and the expansion ran
       from no loss to the total, across a distribution of four atoms (#283). The name is now left out of the
       limits: it adds nothing to any loss. */
    const FourNames four({0.01, 0.02, 0.03, 0.05}, {0.4, 0.4, 0.4, 1.0});
    for (Real y : {30.0, 60.0, 150.0, std::nextafter(180.0, 0.0), 180.0, std::nextafter(180.0, QL_MAX_REAL)})
    {
        BOOST_TEST_CONTEXT("a loss of " << std::setprecision(17) << y)
        {
            BOOST_CHECK_SMALL(four.model->probOverPortfLoss(four.horizon, y) - four.exactOver(y), 1.0e-12);
        }
    }
    // the losses are 0, 60, 120 and 180, and the levels here are outside the region searched, from 60 to 120
    for (Real y : {30.0, 150.0, 179.9})
        BOOST_CHECK_EQUAL(four.model->probDensity(four.horizon, y), 0.0);
    BOOST_CHECK_EQUAL(four.basket->percentile(four.horizon, 0.5), 0.0);
    // P jumps across 1 - p at 120, and the percentile is the atom (#307)
    BOOST_CHECK_SMALL(four.basket->percentile(four.horizon, 0.99) - 120.0, 1.0e-9);
}

BOOST_AUTO_TEST_CASE(testSaddlePointWhereNoNameIsLikelyToDefault)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's probability of a loss where no name is likely to default...");

    /* Below the smallest loss of a name, a loss reaches the level if any name defaults. That probability was taken as
       1 - prod(1 - p), which keeps only the digits of the product above the rounding of 1: with hazards of 1e-12 it
       was 1.2e-6 below the exact one, relative, and with 1e-16 by 1e-3 (#306). It's now taken from the logarithm of
       the product. */
    for (Real hazard : {1.0e-12, 1.0e-16})
    {
        const FourNames four(std::vector<Real>(4, hazard));
        BOOST_TEST_CONTEXT("hazards of " << hazard)
        {
            BOOST_CHECK_CLOSE_FRACTION(four.model->probOverPortfLoss(four.horizon, 30.0), four.exactOver(30.0),
                                       1.0e-12);
        }
    }
}

// The saddle point's tail given the market factor, which the model keeps to itself: P(L >= y | M) and
// E[L 1{L >= y} | M] on the whole pool, the tail itself, P(L >= y | M) and E[(L - y)^+ | M], the density, and the
// limits of the loss that bound its exact regions.
template <class CP>
class SaddlePointTailGivenTheFactor : public SaddlePointLossModel<CP>
{
  public:
    using SaddlePointLossModel<CP>::SaddlePointLossModel;
    using SaddlePointLossModel<CP>::probOverLossPortfCond;
    using SaddlePointLossModel<CP>::expectedShortfallFullPortfolioCond;
    using SaddlePointLossModel<CP>::tailCond;
    using SaddlePointLossModel<CP>::probDensityCond;
    using SaddlePointLossModel<CP>::lossLimitsCond;
};

BOOST_AUTO_TEST_CASE(testSaddlePointTailFarAboveTheLikelyLosses)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's tail far above the losses the factor makes likely...");

    /* Given the factor, the tail probability was the first-order saddle-point form times a series in the saddle
       point, and E[L 1{L >= y}] Martin's formula on it and on the density. Far above the losses the factor made
       likely the series grew without bound: on #159's pool, 20 names that each lose 60, at a loss of 1,000 and a
       factor of 0 it multiplied the probability by about 1,140, and E[L 1{L >= y}] came out at 0.03 of y P(L >= y),
       which no distribution allows. A tranche's expected loss beyond a level came out negative there, and was floored
       at 0, so the shortfall on 50 to 100 % was 42 % low at five years and 63 % at one (#204). Both now come from one
       tilted normal approximation, which keeps E[L 1{L >= y}] at least y P(L >= y). Where the names that might
       default lose alike, as on #159's pool, both come from the number of defaults since #309, so the approximation
       is checked on the notionals of testEveryLossModelOnTwoSetsOfNotionals too, where the names lose 30 to 201. */
    SharedModelVars vars(0.3);
    Settings::instance().evaluationDate() = vars.today;
    const auto latent = vars.latentModel();
    std::vector<Real> notionals;
    for (Size i = 0; i < SharedModelVars::poolSize; ++i)
        notionals.push_back(50.0 + 15.0 * i);
    const auto model = ext::make_shared<SaddlePointTailGivenTheFactor<GaussianCopulaPolicy>>(latent),
               differ = ext::make_shared<SaddlePointTailGivenTheFactor<GaussianCopulaPolicy>>(latent);
    const auto basket = vars.basket(0.0, 1.0), differing = vars.basket(0.0, 1.0, notionals);
    basket->setLossModel(model);
    differing->setLossModel(differ);
    // the basket hands itself to the model as it first calculates, which the model's tail given the factor needs
    BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 2000.0);
    BOOST_REQUIRE_EQUAL(differing->remainingTrancheNotional(), 3850.0);
    const Date fiveYears = vars.schedule.endDate();
    const auto inverted = [&](const Date& d)
    {
        std::vector<Real> inverse = basket->remainingProbabilities(d);
        for (Size i = 0; i < inverse.size(); ++i)
            inverse[i] = latent->inverseCumulativeY(inverse[i], i);
        return inverse;
    };

    // 960 is 16 defaults on #159's pool, and 1,000 lies between 16 and 17
    const std::vector<Real> inverse = inverted(fiveYears);
    for (const auto& [pool, tail] :
         {std::make_pair(std::string("#159's pool"), model), std::make_pair(std::string("names that differ"), differ)})
    {
        for (Real factor : {-4.0, -3.0, -2.0, -1.0, 0.0})
        {
            for (Real y : {960.0, 1000.0})
            {
                BOOST_TEST_CONTEXT(pool << ", a factor of " << factor << ", a loss of " << y)
                {
                    const std::vector<Real> m(1, factor);
                    const Probability over = tail->probOverLossPortfCond(inverse, y, m);
                    BOOST_CHECK_GT(over, 0.0);
                    BOOST_CHECK_GE(tail->expectedShortfallFullPortfolioCond(inverse, y, m), y * over);
                }
            }
        }
    }

    /* The 50 to 100 % tranche's shortfall against the exact one, from the number of defaults given the factor. A loss
       reaches the tranche with a probability of 3.2e-5 at five years, so its percentile at 0.99 is 0, and the
       shortfall is its expected loss over 0.01. The model's was 9.4 % low at five years and 12.1 % at one, the error
       of a smooth approximation far in the tail of a lattice of 20 losses; it now takes the tail from the number of
       defaults, and is exact but for rounding (#309). */
    const auto tranche = vars.basket(0.5, 1.0);
    tranche->setLossModel(vars.saddlePointModel());
    for (const Date& d : {Date(31, August, 2007), fiveYears})
    {
        const std::vector<Real> inverseAtD = inverted(d);
        const Real expectedLoss = latent->integratedExpectedValue(
            [&](const std::vector<Real>& m)
            {
                std::vector<Probability> defaults(1, 1.0);
                for (Size i = 0; i < inverseAtD.size(); ++i)
                {
                    const Probability p = latent->conditionalDefaultProbabilityInvP(inverseAtD[i], i, m);
                    defaults.push_back(defaults.back() * p);
                    for (Size k = defaults.size() - 2; k > 0; --k)
                        defaults[k] = defaults[k] * (1.0 - p) + defaults[k - 1] * p;
                    defaults[0] *= 1.0 - p;
                }
                Real loss = 0.0;
                for (Size k = 0; k < defaults.size(); ++k)
                    loss += defaults[k] * std::max(60.0 * k - 1000.0, 0.0);
                return loss;
            });
        BOOST_TEST_CONTEXT("50 to 100 %, " << d)
        {
            BOOST_REQUIRE_EQUAL(tranche->percentile(d, 0.99), 0.0);
            BOOST_CHECK_SMALL(tranche->expectedShortfall(d, 0.99) / (expectedLoss / 0.01) - 1.0, 1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testSaddlePointTailWhereEveryNameIsAlmostCertainToDefault)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's tail where every name is almost certain to default...");

    /* Below a factor's expected loss the tail probability was 1 less e^x Phi(-u) times the series, with
       x = K - s y + u^2/2, and it returned 0 wherever x passed 700. Below the expected loss K - s y is at most 0, so
       x passes 700 only through u^2/2, and there the term taken from 1 is tiny. Under a T copula of order 3 the
       quadrature's two deepest factors make each of the 20 names that differ almost certain to default, and given
       them the probability of a loss of 1,100 to 1,320 was 0, where it is 1 to 16 digits (#281). The term is now
       e^{K - s y} times e^{u^2/2} Phi(-u), and neither is more than 1. */
    const NamesAroundADefault differ(false, false, NamesAroundADefault::noName);
    Settings::instance().evaluationDate() = differ.inception;
    const auto latent = differ.tLatentModel();
    const auto model = ext::make_shared<SaddlePointTailGivenTheFactor<TCopulaPolicy>>(latent);
    const auto basket = differ.basket(0.0, 1.0);
    basket->setLossModel(model);
    // the basket hands itself to the model as it first calculates, which the model's tail given the factor needs
    BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 3520.0);

    std::vector<Real> factors;
    latent->integratedExpectedValue(
        [&](const std::vector<Real>& m)
        {
            factors.push_back(m[0]);
            return 0.0;
        });
    std::sort(factors.begin(), factors.end());
    BOOST_REQUIRE_LT(factors[1], -1000.0);
    std::vector<Real> inverse = basket->remainingProbabilities(differ.horizon);
    for (Size i = 0; i < inverse.size(); ++i)
        inverse[i] = latent->inverseCumulativeY(inverse[i], i);
    for (Size k = 0; k < 2; ++k)
    {
        for (Real y : {1100.0, 1212.0, 1320.0})
        {
            BOOST_TEST_CONTEXT("a factor of " << factors[k] << ", a loss of " << y)
            {
                BOOST_CHECK_SMALL(1.0 - model->probOverLossPortfCond(inverse, y, std::vector<Real>(1, factors[k])),
                                  1.0e-12);
            }
        }
    }
}

// Integrated over the factor: the probability that every name defaults, then that each name alone survives.
template <class LatentModel>
std::vector<Probability> atMostOneSurvivor(const ext::shared_ptr<LatentModel>& latent,
                                           std::vector<Probability> probabilities)
{
    for (Size i = 0; i < probabilities.size(); ++i)
        probabilities[i] = latent->inverseCumulativeY(probabilities[i], i);
    return latent->integratedExpectedValueV(
        [&](const std::vector<Real>& factor)
        {
            const Size n = probabilities.size();
            std::vector<Probability> p(n), result(n + 1, 1.0);
            for (Size i = 0; i < n; ++i)
            {
                p[i] = latent->conditionalDefaultProbabilityInvP(probabilities[i], i, factor);
                result[0] *= p[i];
            }
            for (Size i = 0; i < n; ++i)
            {
                result[i + 1] = 1.0 - p[i];
                for (Size j = 0; j < n; ++j)
                {
                    if (j != i)
                        result[i + 1] *= p[j];
                }
            }
            return result;
        });
}

BOOST_AUTO_TEST_CASE(testSaddlePointWhereAtMostOneNameSurvives)
{
    BOOST_TEST_MESSAGE("Testing the saddle point where a loss needs every name but one to default...");

    /* Every set of defaults that leaves out two names or more loses at most the total less the two smallest losses,
       so above that a level is reached only if at most one name survives, and the distribution given the factor is a
       few atoms. The model searched there, where K'(s) = y needs every name but one to default under the tilt; its
       cumulants overflowed or cancelled, and on the issue's three rows the density came out NaN, and on two of them
       the tail probability too (#282). With the tail from its first-order form the density was still NaN, and the
       tail probability on or just below an atom 0.28 to 0.58 of the exact one. The distribution there is now exact,
       and the density 0. */

    // 20 names alike, each losing 60: up to 1,140 a loss needs 19 defaults, and above it all 20
    {
        const NamesAroundADefault alike(true, false, NamesAroundADefault::noName);
        Settings::instance().evaluationDate() = alike.inception;
        const auto latent = alike.latentModel();
        const auto model = ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(latent);
        const auto basket = alike.basket(0.0, 1.0);
        basket->setLossModel(model);
        BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 2000.0);
        for (const Date& d : {Date(31, August, 2007), Date(31, August, 2008)})
        {
            const std::vector<Probability> exact = atMostOneSurvivor(latent, basket->remainingProbabilities(d));
            const Probability nineteen = std::accumulate(exact.begin(), exact.end(), Real(0.0));
            Real y = 1140.0;
            for (int k = 0; k < 4; ++k)
                y = std::nextafter(y, 0.0);
            for (int k = 0; k < 7; ++k, y = std::nextafter(y, QL_MAX_REAL))
            {
                BOOST_TEST_CONTEXT("names alike, " << d << ", a loss of " << std::setprecision(17) << y)
                {
                    BOOST_CHECK_CLOSE_FRACTION(model->probOverPortfLoss(d, y), y <= 1140.0 ? nineteen : exact[0],
                                               1.0e-12);
                    BOOST_CHECK_EQUAL(model->probDensity(d, y), 0.0);
                }
            }
        }
    }

    /* 20 names that differ, losing 80 to 99: below 1,767 every name but the one losing 80 reaches a level. The real
       sum of their losses is 0.375 of an ulp below 1,767 (testSaddlePointWhereTheFactorMakesNamesCertain), so 1,767
       itself is within rounding of it, and the probability there lies between the two values. So does a tranche's
       from 0 to 1,767 at its detachment, where the model takes 1,767. */
    {
        const NamesAroundADefault differ(false, false, NamesAroundADefault::noName);
        Settings::instance().evaluationDate() = differ.inception;
        const auto latent = differ.latentModel();
        const auto model = ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(latent);
        const auto basket = differ.basket(0.0, 1.0);
        basket->setLossModel(model);
        BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 3520.0);
        const auto tranche = differ.basket(0.0, 1767.0 / 3520.0);
        tranche->setLossModel(differ.saddlePointModel());
        for (const Date& d : {Date(31, August, 2007), Date(31, August, 2009), differ.horizon})
        {
            const std::vector<Probability> exact = atMostOneSurvivor(latent, basket->remainingProbabilities(d));
            const Probability withTheAtom = exact[0] + exact[1];
            Real y = 1767.0;
            for (int k = 0; k < 4; ++k)
            {
                y = std::nextafter(y, 0.0);
                BOOST_TEST_CONTEXT("names that differ, " << d << ", a loss of " << std::setprecision(17) << y)
                {
                    BOOST_CHECK_CLOSE_FRACTION(model->probOverPortfLoss(d, y), withTheAtom, 1.0e-12);
                    BOOST_CHECK_EQUAL(model->probDensity(d, y), 0.0);
                }
            }
            BOOST_TEST_CONTEXT("names that differ, " << d << ", a loss of 1,767")
            {
                for (Probability p : {model->probOverPortfLoss(d, 1767.0), tranche->probOverLoss(d, 1.0)})
                {
                    BOOST_CHECK_GE(p, exact[0] * (1.0 - 1.0e-12));
                    BOOST_CHECK_LE(p, withTheAtom * (1.0 + 1.0e-12));
                }
                BOOST_CHECK_EQUAL(model->probDensity(d, 1767.0), 0.0);
            }
            y = std::nextafter(1767.0, QL_MAX_REAL);
            BOOST_TEST_CONTEXT("names that differ, " << d << ", a loss of " << std::setprecision(17) << y)
            {
                BOOST_CHECK_CLOSE_FRACTION(model->probOverPortfLoss(d, y), exact[0], 1.0e-12);
            }
        }
    }

    // four names losing 60, the fourth at a loading of sqrt(0.999): at the factors where its default probability is
    // tiny, the three others saturate under the tilt, and K' stays within rounding of 180, three defaults
    {
        const Real low = std::sqrt(0.3);
        const FourNames four({0.01, 0.02, 0.03, 0.05}, std::vector<Real>(4, 0.4), {low, low, low, std::sqrt(0.999)});
        for (Real y : {std::nextafter(180.0, 0.0), 180.0, std::nextafter(180.0, QL_MAX_REAL)})
        {
            BOOST_TEST_CONTEXT("four names, a loss of " << std::setprecision(17) << y)
            {
                BOOST_CHECK_CLOSE_FRACTION(four.model->probOverPortfLoss(four.horizon, y), four.exactOver(y), 1.0e-12);
                BOOST_CHECK_EQUAL(four.model->probDensity(four.horizon, y), 0.0);
            }
        }
    }
}

// Given the factor: the probability that k names default, for every k, and that each name alone defaults.
struct DefaultsGivenTheFactor
{
    std::vector<Probability> count, alone;

    explicit DefaultsGivenTheFactor(const std::vector<Probability>& p) : count(1, 1.0), alone(p)
    {
        for (Probability pi : p)
        {
            count.push_back(count.back() * pi);
            for (Size k = count.size() - 2; k > 0; --k)
                count[k] = count[k] * (1.0 - pi) + count[k - 1] * pi;
            count[0] *= 1.0 - pi;
        }
        for (Size i = 0; i < p.size(); ++i)
        {
            for (Size j = 0; j < p.size(); ++j)
            {
                if (j != i)
                    alone[i] *= 1.0 - p[j];
            }
        }
    }

    // P(L >= y) for a level up to the two smallest losses together: any two defaults reach it, and one alone if its
    // loss does
    Probability over(const std::vector<Real>& losses, Real y) const
    {
        Probability result = std::accumulate(count.begin() + 2, count.end(), Real(0.0));
        for (Size i = 0; i < losses.size(); ++i)
        {
            if (losses[i] >= y)
                result += alone[i];
        }
        return result;
    }
};

// Integrated over the factor on the latent model's own rule: P(L >= y) at each level, every one of them up to the two
// smallest losses together.
template <class LatentModel>
std::vector<Probability> overWhereAnyTwoDefaultsReach(const ext::shared_ptr<LatentModel>& latent,
                                                      std::vector<Probability> probabilities,
                                                      const std::vector<Real>& losses,
                                                      const std::vector<Real>& levels)
{
    for (Size i = 0; i < probabilities.size(); ++i)
        probabilities[i] = latent->inverseCumulativeY(probabilities[i], i);
    return latent->integratedExpectedValueV(
        [&](const std::vector<Real>& factor)
        {
            std::vector<Probability> p;
            for (Size i = 0; i < probabilities.size(); ++i)
                p.push_back(latent->conditionalDefaultProbabilityInvP(probabilities[i], i, factor));
            const DefaultsGivenTheFactor defaults(p);
            std::vector<Probability> result;
            for (Real y : levels)
                result.push_back(defaults.over(losses, y));
            return result;
        });
}

BOOST_AUTO_TEST_CASE(testSaddlePointWhereAnyTwoDefaultsReachTheLevel)
{
    BOOST_TEST_MESSAGE("Testing the saddle point where any two defaults reach the level...");

    /* Up to the two smallest losses of one default together, any two defaults reach a level, and one alone if its
       loss does, so given the factor the distribution there is known from the probabilities that no name and that
       only one name defaults. The model took it exactly only up to the smallest loss, and from its approximation
       above that: on #159's pool, 20 names that each lose 60, P(L >= 61) was 0.044 at one year where it is 0.038,
       and 0.247 at five where it is 0.226 (#205). It's now exact up to 120, and the density, which was the
       approximation's there too, is 0 between the atoms. */

    // 20 names alike, each losing 60: from 60 to 120 a level needs two defaults
    {
        SharedModelVars vars(0.3);
        Settings::instance().evaluationDate() = vars.today;
        const auto latent = vars.latentModel();
        const auto model = ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(latent);
        const auto basket = vars.basket(0.0, 1.0);
        basket->setLossModel(model);
        // the basket hands itself to the model as it first calculates, which the model's own statistics need
        BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 2000.0);
        const std::vector<Real> losses(SharedModelVars::poolSize, 60.0), levels = {61.0, 90.0, 119.0, 120.0};
        for (const Date& d : {Date(31, August, 2007), vars.schedule.endDate()})
        {
            const std::vector<Probability> exact =
                overWhereAnyTwoDefaultsReach(latent, basket->remainingProbabilities(d), losses, levels);
            for (Size j = 0; j < levels.size(); ++j)
            {
                BOOST_TEST_CONTEXT("names alike, " << d << ", a loss of " << levels[j])
                {
                    BOOST_CHECK_CLOSE_FRACTION(model->probOverPortfLoss(d, levels[j]), exact[j], 1.0e-12);
                }
            }
            // given the factor, these levels lie on or between the atoms at nothing, one name's 60 and two names'
            // 120, so the density, which leaves the atoms out, is 0 at them
            for (Real y : {60.0, 61.0, 90.0, 119.0, 120.0})
            {
                BOOST_TEST_CONTEXT("names alike, " << d << ", the density at " << y)
                {
                    BOOST_CHECK_EQUAL(model->probDensity(d, y), 0.0);
                }
            }
        }
    }

    // 20 names that differ, losing 80 to 99: from 80 to 161.9, the two smallest losses together, a level needs two
    // defaults, or one of a name that loses at least as much
    {
        const NamesAroundADefault differ(false, false, NamesAroundADefault::noName);
        Settings::instance().evaluationDate() = differ.inception;
        const auto latent = differ.latentModel();
        const auto model = ext::make_shared<SaddlePointTailGivenTheFactor<GaussianCopulaPolicy>>(latent);
        const auto basket = differ.basket(0.0, 1.0);
        basket->setLossModel(model);
        BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 3520.0);
        std::vector<Real> losses;
        for (Size i = 0; i < differ.notionals.size(); ++i)
            losses.push_back(differ.notionals[i] * (1.0 - differ.recoveries[i]));
        const std::vector<Real> levels = {80.5, 85.0, 90.0, 95.0, 99.5, 120.0, 161.0};
        for (const Date& d : {Date(31, August, 2007), differ.horizon})
        {
            const std::vector<Probability> exact =
                overWhereAnyTwoDefaultsReach(latent, basket->remainingProbabilities(d), losses, levels);
            for (Size j = 0; j < levels.size(); ++j)
            {
                BOOST_TEST_CONTEXT("names that differ, " << d << ", a loss of " << levels[j])
                {
                    BOOST_CHECK_CLOSE_FRACTION(model->probOverPortfLoss(d, levels[j]), exact[j], 1.0e-12);
                    // below the two smallest losses together, 161.9, the loss given the factor is nothing or one
                    // name's, 80 to 99: atoms, with nothing between them
                    BOOST_CHECK_EQUAL(model->probDensity(d, levels[j]), 0.0);
                }
            }
        }

        // and E[L 1{L >= y}] given the factor: the expected loss, less what a default alone short of y loses
        std::vector<Real> inverse = basket->remainingProbabilities(differ.horizon);
        for (Size i = 0; i < inverse.size(); ++i)
            inverse[i] = latent->inverseCumulativeY(inverse[i], i);
        for (Real factor : {-2.0, -1.0, 0.0, 1.0, 2.0})
        {
            const std::vector<Real> m(1, factor);
            std::vector<Probability> p;
            for (Size i = 0; i < inverse.size(); ++i)
                p.push_back(latent->conditionalDefaultProbabilityInvP(inverse[i], i, m));
            const DefaultsGivenTheFactor defaults(p);
            for (Real y : levels)
            {
                Real exact = 0.0;
                for (Size i = 0; i < p.size(); ++i)
                    exact += losses[i] * (p[i] - (losses[i] < y ? defaults.alone[i] : 0.0));
                BOOST_TEST_CONTEXT("names that differ, a factor of " << factor << ", a loss of " << y)
                {
                    BOOST_CHECK_CLOSE_FRACTION(model->expectedShortfallFullPortfolioCond(inverse, y, m), exact, 1.0e-9);
                }
            }
        }
    }
}

// Given the factor, on names that each lose 60: the saddle point's excess at each level against the exact one, from the
// probabilities that k names default, at factors from -2 to 8.5, the last node of the model's rule for a Gaussian
// factor.
void checkTheExcessOnNamesThatLose60(const ext::shared_ptr<SaddlePointTailGivenTheFactor<GaussianCopulaPolicy>>& model,
                                     const ext::shared_ptr<GaussianConstantLossLM>& latent,
                                     const ext::shared_ptr<Basket>& basket,
                                     const Date& d,
                                     const std::vector<Real>& levels)
{
    std::vector<Real> inverse = basket->remainingProbabilities(d);
    for (Size i = 0; i < inverse.size(); ++i)
        inverse[i] = latent->inverseCumulativeY(inverse[i], i);
    for (int step = -4; step <= 17; ++step)
    {
        const std::vector<Real> m(1, 0.5 * step);
        std::vector<Probability> p;
        for (Size i = 0; i < inverse.size(); ++i)
            p.push_back(latent->conditionalDefaultProbabilityInvP(inverse[i], i, m));
        const DefaultsGivenTheFactor defaults(p);
        for (Real y : levels)
        {
            // a recursion that only adds
            Real exact = 0.0;
            for (Size k = 0; k < defaults.count.size(); ++k)
                exact += defaults.count[k] * std::max(60.0 * k - y, 0.0);
            BOOST_TEST_CONTEXT(d << ", a factor of " << m[0] << ", a loss of " << std::setprecision(17) << y)
            {
                BOOST_CHECK_CLOSE_FRACTION(model->tailCond(inverse, y, m).excess, exact, 1.0e-13);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSaddlePointExcessAtTheTwoSmallestLossesTogether)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's excess at the two smallest losses together...");

    /* Up to the two smallest losses together, the model takes the tail given the factor exactly (#205). With N the
       number of defaults, U what they lose and r the level, the excess there was E[U 1{N >= 2}] - r P(N >= 2), plus
       what single defaults add. Where three defaults are far rarer than two and most pairs lose about r, that
       difference kept no digits of its own: on #159's pool, 20 names that each lose 60, the excess at 120 given the
       factor one year out was off by 1.3e-13 of itself at a factor of 0.5 and by 5.3e-9 at 4, and at 8.5 it came out
       below 0 (#311). It now comes from parts that can't be negative. */
    SharedModelVars vars(0.3);
    Settings::instance().evaluationDate() = vars.today;
    const auto latent = vars.latentModel();
    const auto model = ext::make_shared<SaddlePointTailGivenTheFactor<GaussianCopulaPolicy>>(latent);
    const auto basket = vars.basket(0.0, 1.0);
    basket->setLossModel(model);
    // the basket hands itself to the model as it first calculates, which the model's tail given the factor needs
    BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 2000.0);
    // at 120, which any two defaults reach with nothing to spare, and at 1e-9 of a loss below it, from factors where
    // three defaults or more are likely to those where no name is
    for (const Date& d : {Date(31, August, 2007), vars.schedule.endDate()})
        checkTheExcessOnNamesThatLose60(model, latent, basket, d, {120.0, 120.0 - 6.0e-8});

    // and four names that each lose 60, at factors from 25 to 35: there the probability that three default falls from
    // 4e-231 one year out, and 4e-208 five years out, through the subnormal numbers to 0, while that of two stays
    // above 1e-280. At 120 the excess is 60 times the first, and it came out below 0 at nearly half of these factors
    {
        const FourNames four({0.01, 0.02, 0.03, 0.05});
        const auto fourModel = ext::make_shared<SaddlePointTailGivenTheFactor<GaussianCopulaPolicy>>(four.latent);
        const auto fourBasket = ext::make_shared<Basket>(four.today, four.names, four.notionals, four.pool, 0.0, 1.0);
        fourBasket->setLossModel(fourModel);
        BOOST_REQUIRE_EQUAL(fourBasket->remainingTrancheNotional(), 400.0);
        for (const Date& d : {Date(31, August, 2007), four.horizon})
        {
            std::vector<Real> inverse = fourBasket->remainingProbabilities(d);
            for (Size i = 0; i < inverse.size(); ++i)
                inverse[i] = four.latent->inverseCumulativeY(inverse[i], i);
            Size below = 0;
            for (int step = 0; step <= 10000; ++step)
            {
                if (fourModel->tailCond(inverse, 120.0, std::vector<Real>(1, 25.0 + 0.001 * step)).excess < 0.0)
                    ++below;
            }
            BOOST_TEST_CONTEXT("four names, " << d << ", factors from 25 to 35")
            {
                BOOST_CHECK_EQUAL(below, 0U);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSaddlePointExcessUpToTheSmallestLoss)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's excess up to the smallest loss and at the certain one...");

    /* Up to the smallest loss of one default, and at or below the loss of the names certain to default, the model
       takes the tail given the factor exactly. With N the number of the other names' defaults, U what they lose and r
       the level less the certain loss, the excess up to the smallest loss was E[U] - r P(N >= 1), and at or below the
       certain loss E[U] - r, both from totals that held the certain loss. Near the smallest loss, where two defaults
       are far rarer than one, the first kept no digits of its own: on #159's pool, 20 names that each lose 60, the
       excess at 60 given the factor one year out was off by 0.11 of itself at a factor of 8 and by 0.70 at 8.5, and
       on four names, two of them certain to default, the excess at 180 five years out was below 0 at 8. Both kept the
       rounding of the certain loss too: 6e-8 below it the excess was off by 2e-7 of itself (#313). They now come from
       parts that can't be negative. */
    {
        SharedModelVars vars(0.3);
        Settings::instance().evaluationDate() = vars.today;
        const auto latent = vars.latentModel();
        const auto model = ext::make_shared<SaddlePointTailGivenTheFactor<GaussianCopulaPolicy>>(latent);
        const auto basket = vars.basket(0.0, 1.0);
        basket->setLossModel(model);
        BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 2000.0);
        // at 60, the smallest loss, and at 1e-9 of it below
        for (const Date& d : {Date(31, August, 2007), vars.schedule.endDate()})
            checkTheExcessOnNamesThatLose60(model, latent, basket, d, {60.0, 60.0 - 6.0e-8});

        // and at factors from 8.5 to 60, past the end of the model's rule, where two defaults become far rarer than
        // one and then underflow: of these 5,151 factors, the excess at 60 was below 0 at 1,932 one year out and at
        // 1,941 five years out
        for (const Date& d : {Date(31, August, 2007), vars.schedule.endDate()})
        {
            std::vector<Real> inverse = basket->remainingProbabilities(d);
            for (Size i = 0; i < inverse.size(); ++i)
                inverse[i] = latent->inverseCumulativeY(inverse[i], i);
            Size below = 0;
            for (int step = 0; step <= 5150; ++step)
            {
                if (model->tailCond(inverse, 60.0, std::vector<Real>(1, 8.5 + 0.01 * step)).excess < 0.0)
                    ++below;
            }
            BOOST_TEST_CONTEXT(d << ", factors from 8.5 to 60")
            {
                BOOST_CHECK_EQUAL(below, 0U);
            }
        }
    }

    // four names that lose 60, two of them certain to default five years out: at their loss and 1e-9 of a loss below,
    // and from there up to the smallest loss above it
    {
        const FourNames four({10.0, 0.01, 10.0, 0.02});
        const auto model = ext::make_shared<SaddlePointTailGivenTheFactor<GaussianCopulaPolicy>>(four.latent);
        const auto basket = ext::make_shared<Basket>(four.today, four.names, four.notionals, four.pool, 0.0, 1.0);
        basket->setLossModel(model);
        BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 400.0);
        checkTheExcessOnNamesThatLose60(model, four.latent, basket, four.horizon,
                                        {120.0 - 6.0e-8, 120.0, 121.0, 150.0, 180.0 - 6.0e-8, 180.0});
    }
}

// The step in the saddle point's E[(L - y)^+] given the factor from the smallest loss and from each join of its regions
// to a level a little above it, on the 20 names that differ, at every node of the latent model's rule where no name is
// certain to default or to survive. The exact excess falls at P(L > y) <= P(L >= join) there.
template <class CP, class LatentModel>
void checkTheExcessAcrossTheJoins(const NamesAroundADefault& differ,
                                  const ext::shared_ptr<LatentModel>& latent,
                                  const std::string& copula)
{
    const auto model = ext::make_shared<SaddlePointTailGivenTheFactor<CP>>(latent);
    const auto basket = differ.basket(0.0, 1.0);
    basket->setLossModel(model);
    BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 3520.0);

    std::vector<Real> losses;
    for (Size i = 0; i < differ.notionals.size(); ++i)
        losses.push_back(differ.notionals[i] * (1.0 - differ.recoveries[i]));
    std::vector<Real> sorted = losses;
    std::sort(sorted.begin(), sorted.end());
    const Real total = std::accumulate(losses.begin(), losses.end(), Real(0.0));
    // the smallest loss, the two smallest together, and the total less the two smallest
    const std::vector<Real> joins = {sorted[0], sorted[0] + sorted[1], total - sorted[0] - sorted[1]};
    const Real step = 1.0e-6 * sorted[0], tolerance = 1.0e-9;

    std::vector<std::vector<Real>> factors;
    latent->integratedExpectedValue(
        [&](const std::vector<Real>& m)
        {
            factors.push_back(m);
            return 0.0;
        });
    const auto excess = [&](const std::vector<Real>& inverse, Real y, const std::vector<Real>& m)
    {
        return model->expectedShortfallFullPortfolioCond(inverse, y, m) -
               y * model->probOverLossPortfCond(inverse, y, m);
    };
    for (const Date& d : {Date(31, August, 2007), differ.horizon})
    {
        std::vector<Real> inverse = basket->remainingProbabilities(d);
        for (Size i = 0; i < inverse.size(); ++i)
            inverse[i] = latent->inverseCumulativeY(inverse[i], i);
        Size nodes = 0;
        for (const std::vector<Real>& m : factors)
        {
            bool uncertain = true;
            for (Size i = 0; i < inverse.size(); ++i)
            {
                const Probability p = latent->conditionalDefaultProbabilityInvP(inverse[i], i, m);
                uncertain = uncertain && p > 0.0 && p < 1.0;
            }
            if (!uncertain)
                continue;
            ++nodes;
            for (Real join : joins)
            {
                const Probability over = model->probOverLossPortfCond(inverse, join, m);
                const Real atTheJoin = excess(inverse, join, m), aboveIt = excess(inverse, join + step, m);
                BOOST_TEST_CONTEXT(copula << ", " << d << ", a factor of " << m[0] << ", from " << join << " to "
                                          << join + step)
                {
                    BOOST_CHECK_LE(aboveIt - atTheJoin, tolerance);
                    BOOST_CHECK_LE(atTheJoin - aboveIt, step * over + tolerance);
                }
            }
        }
        BOOST_CHECK_GT(nodes, Size(10));
    }
}

BOOST_AUTO_TEST_CASE(testSaddlePointExcessWhereItsRegionsMeet)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's expected excess where its regions meet...");

    /* Given the factor the expected excess over a level, E[(L - y)^+], falls as the level rises, at P(L > y). The model
       takes it exactly up to the two smallest losses together and above the total less the two smallest, and in between
       from its approximation, held between the lines through the exact excesses at the two joins whose slopes are the
       joins' own probabilities. Until #205 the regions didn't meet: the exact part ended at the smallest loss, 80 here,
       and across it the excess rose at 33 to 59 of the factors for each copula and date, by up to 2.1, and fell faster
       than P(L >= y) at 42 to 63, by up to 1.5 more. Across the smallest loss and both joins it now neither rises nor
       falls faster than P(L >= y). With the probability that any name defaults as the lower line's slope, it would fall
       faster than that just above the two smallest losses together, where that line holds it. */
    const NamesAroundADefault differ(false, false, NamesAroundADefault::noName);
    Settings::instance().evaluationDate() = differ.inception;
    checkTheExcessAcrossTheJoins<GaussianCopulaPolicy>(differ, differ.latentModel(), "Gaussian");
    checkTheExcessAcrossTheJoins<TCopulaPolicy>(differ, differ.tLatentModel(), "T");

    /* Through the public statistics: the expected shortfall on 0 to 10 % of #159's pool, 20 names that each lose 60,
       at five years, against the exact one from the number of defaults. From 0.80 to 0.815 the exact percentile is
       two defaults' loss, 120, where the regions meet. The model's was within 0.01 of it, and its shortfall 1.2 to
       1.8 % above the exact one; without the lines it would have been 1.8 to 1.9 % above, and with them it came within
       0.03 %. From 0.82 the model's percentile left 120 before the exact one did, since its probability above 120
       came from the approximation, and the shortfall was up to 2 % above the exact one. Where the names that might
       default lose alike the model takes the tail from the number of defaults since #309, and both are the exact ones
       but for rounding. */
    SharedModelVars vars(0.3);
    Settings::instance().evaluationDate() = vars.today;
    const auto latent = vars.latentModel();
    const auto tranche = vars.basket(0.0, 0.1);
    tranche->setLossModel(ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(latent));
    BOOST_REQUIRE_EQUAL(tranche->remainingTrancheNotional(), 200.0);
    const Date fiveYears = vars.schedule.endDate();
    std::vector<Real> inverse = tranche->remainingProbabilities(fiveYears);
    for (Size i = 0; i < inverse.size(); ++i)
        inverse[i] = latent->inverseCumulativeY(inverse[i], i);
    const std::vector<Probability> count = latent->integratedExpectedValueV(
        [&](const std::vector<Real>& m)
        {
            std::vector<Probability> p;
            for (Size i = 0; i < inverse.size(); ++i)
                p.push_back(latent->conditionalDefaultProbabilityInvP(inverse[i], i, m));
            return DefaultsGivenTheFactor(p).count;
        });
    const Real mass = std::accumulate(count.begin(), count.end(), Real(0.0));
    const auto trancheLoss = [](Size k) { return std::min(60.0 * k, 200.0); };
    for (Real p : {0.8, 0.805, 0.81, 0.815, 0.82, 0.85, 0.9, 0.95, 0.99})
    {
        // the exact percentile: the least tranche loss whose distribution reaches p
        Real cumulative = 0.0, percentile = 200.0;
        for (Size k = 0; k < count.size(); ++k)
        {
            cumulative += count[k];
            if (cumulative >= p * mass)
            {
                percentile = trancheLoss(k);
                break;
            }
        }
        Real excess = 0.0;
        for (Size k = 0; k < count.size(); ++k)
            excess += count[k] * std::max(trancheLoss(k) - percentile, 0.0);
        BOOST_TEST_CONTEXT("0 to 10 %, " << fiveYears << ", at " << p)
        {
            BOOST_CHECK_SMALL(tranche->percentile(fiveYears, p) - percentile, 1.0e-9);
            BOOST_CHECK_CLOSE_FRACTION(tranche->expectedShortfall(fiveYears, p), percentile + excess / mass / (1.0 - p),
                                       1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testSaddlePointTrancheFractionOnABasketOfSmallNotionals)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's tranche statistics on a basket whose notionals add up to 1...");

    /* NamesAroundADefault's 19 names left after its default, alike, under T of order 3, on 0 to 10 %, once with their
       notionals, 100 each, and once scaled to add up to 1. Each statistic below is of a fraction of the tranche, so
       the two baskets give the same. The model returned a probability of 0 for any fraction at or above the tranche's
       detachment amount, in the basket's notional, so on the small basket for every fraction from 0.1: probOverLoss
       at 0.2 was 0 against 0.62, and the percentile at 0.9 a tenth of the tranche against all of it (#316). */
    const NamesAroundADefault left(true, true);
    Settings::instance().evaluationDate() = left.afterTheDefault;
    std::vector<Real> scaled;
    for (Real x : left.notionals)
        scaled.push_back(x / 1900.0);
    const auto big = ext::make_shared<Basket>(left.inception, left.names, left.notionals, left.pool, 0.0, 0.1);
    const auto small = ext::make_shared<Basket>(left.inception, left.names, scaled, left.pool, 0.0, 0.1);
    big->setLossModel(left.tSaddlePointModel());
    small->setLossModel(left.tSaddlePointModel());
    BOOST_REQUIRE_LT(small->detachmentAmount(), 1.0);
    for (Real f : {0.2, 1.0})
    {
        BOOST_TEST_CONTEXT("probOverLoss at " << f)
        {
            BOOST_CHECK_SMALL(small->probOverLoss(left.horizon, f) - big->probOverLoss(left.horizon, f), 1.0e-12);
        }
    }
    const Real smallWidth = small->remainingTrancheNotional(), bigWidth = big->remainingTrancheNotional();
    BOOST_CHECK_SMALL(small->percentile(left.horizon, 0.9) / smallWidth - big->percentile(left.horizon, 0.9) / bigWidth,
                      1.0e-12);
}

BOOST_AUTO_TEST_CASE(testSaddlePointPercentileAtAJumpOfItsDistribution)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's percentile and shortfall at a jump of its loss distribution...");

    /* NamesAroundADefault's 19 names left after its default, alike, under T of order 3: each loses 60, so the pool
       loses 1,140 at most. Given the factor the model takes its distribution exactly up to the two smallest losses
       together, 120, and from the total less those two, 1,020, and since #309 from the number of defaults in between,
       so P(L >= y) jumps at every multiple of 60. Where 1 - p lies inside a jump, the percentile is the atom, and the
       shortfall the atom plus the tranche's expected loss beyond it over 1 - p, which the recursive model gives exactly
       given the factor. The percentile was solved across the jump to 1e-4 of the tranche, and came out on either side
       of the atom, by up to 0.09 here; at the top it was above the most the tranche can lose, and at a probability of 1
       it was the whole tranche, 1,900 on 0 to 100 % (#307). */
    const NamesAroundADefault left(true, true);
    Settings::instance().evaluationDate() = left.afterTheDefault;
    const Date& d = left.horizon;
    const auto model = ext::make_shared<SaddlePointLossModel<TCopulaPolicy>>(left.tLatentModel());
    const auto whole = left.basket(0.0, 1.0);
    whole->setLossModel(model);
    BOOST_REQUIRE_EQUAL(whole->remainingNotional(), 1900.0);
    whole->expectedTrancheLoss(d); // the basket links its model when it calculates
    const Real total = 1140.0;
    for (Real a : {0.0, 0.5})
    {
        const auto tranche = left.basket(a, 1.0);
        tranche->setLossModel(left.tSaddlePointModel());
        const Real attachment = 1900.0 * a;
        for (int k = 1; k <= 19; ++k)
        {
            const Real z = 60.0 * k;
            if (z <= attachment)
                continue;
            // the model sums the losses its own way, so its jump is read a little either side of the atom
            const Probability over = model->probOverPortfLoss(d, z + 1.0e-6),
                              atOrOver = model->probOverPortfLoss(d, z - 1.0e-6);
            BOOST_REQUIRE_GT(atOrOver - over, 1.0e-6);
            const Probability p = 1.0 - (over + atOrOver) / 2.0;
            // the excess beyond the atom, exact given the factor on losses of 60
            const auto beyond = left.basket(z / 1900.0, 1.0);
            beyond->setLossModel(ext::make_shared<RecursiveLossModel<TCopulaPolicy>>(left.tLatentModel(), 1));
            BOOST_TEST_CONTEXT(a * 100 << " to 100 %, at the atom " << z << ", at " << std::setprecision(12) << p)
            {
                BOOST_CHECK_SMALL(tranche->percentile(d, p) - (z - attachment), 1.0e-9);
                BOOST_CHECK_SMALL(tranche->expectedShortfall(d, p) -
                                      (z - attachment + beyond->expectedTrancheLoss(d) / (1.0 - p)),
                                  1.0e-9);
            }
        }
        BOOST_TEST_CONTEXT(a * 100 << " to 100 %, at a probability of 1")
        {
            BOOST_CHECK_SMALL(tranche->percentile(d, 1.0) - (total - attachment), 1.0e-9);
            BOOST_CHECK_SMALL(tranche->expectedShortfall(d, 1.0) - (total - attachment), 1.0e-9);
        }
    }

    /* A name that can't default by the date, at a hazard rate of 0, puts no atom anywhere: of four names that lose 60
       each, the pool can lose at most what the other three lose, 180, and at a probability of 1 that is the
       percentile and the shortfall. Until #307 both were the whole tranche, 400; with the name counted they would be
       240. */
    const FourNames four({0.05, 0.04, 0.03, 0.0});
    BOOST_TEST_CONTEXT("a name that can't default, at a probability of 1")
    {
        BOOST_CHECK_SMALL(four.basket->percentile(four.horizon, 1.0) - 180.0, 1.0e-9);
        BOOST_CHECK_SMALL(four.basket->expectedShortfall(four.horizon, 1.0) - 180.0, 1.0e-9);
    }

    /* Where the others lose 60, 70 and 80 and that name 100, P(L >= y) jumps at the others' top, 210, and the check
       at the top reads it at half the smallest loss below it, 180, inside the region at the top, which starts at 210
       less the two smallest losses, 80: the percentile and the shortfall are 210. Until #318 the model counted the
       name as one that might default, the region started at 310 less 130, 180, and the check, at a level not inside
       it, was skipped. The percentile was solved, and came out within the solver's accuracy of 210, on either side:
       209.985 halfway across the jump and 210.008 at 0.999, the shortfall 210.015 and 210.008; #307 takes it at the
       jump. */
    const FourNames apart({0.05, 0.04, 0.03, 0.0}, {0.4, 0.3, 0.2, 0.0});
    const Probability over = apart.model->probOverPortfLoss(apart.horizon, 210.0 + 1.0e-6),
                      atOrOver = apart.model->probOverPortfLoss(apart.horizon, 210.0 - 1.0e-6);
    BOOST_REQUIRE_GT(atOrOver - over, 1.0e-6);
    for (Probability p : {1.0 - (over + atOrOver) / 2.0, 0.999})
    {
        BOOST_TEST_CONTEXT("names that lose 60, 70 and 80 beside one that can't default, at " << std::setprecision(12)
                                                                                              << p)
        {
            BOOST_CHECK_SMALL(apart.basket->percentile(apart.horizon, p) - 210.0, 1.0e-9);
            BOOST_CHECK_SMALL(apart.basket->expectedShortfall(apart.horizon, p) - 210.0, 1.0e-9);
        }
    }

    /* Where the others lose 20, 30 and 40, 90 in all, the region at the top starts at 90 less 50, 40, and the check at
       the top reads P(L >= 80) inside it, 0.022: from 0.978 on, the percentile and the shortfall are 90, the most the
       tranche can lose. Until #318 the region started at 190 less 50, 140, and below 90 the model's tail came from
       its expansion, in which the name counted. At 0.99 the percentile was solved there, at 86.1, and the shortfall,
       which adds the expansion's excess beyond it, came out at 91.38; at 0.995 and 0.999 the percentile came out at
       90.024 and 90.010, and the shortfall with it. #307 holds those above 90 to 90. */
    const FourNames small({0.05, 0.04, 0.03, 0.0}, {0.8, 0.7, 0.6, 0.0});
    for (Probability p : {0.99, 0.995, 0.999})
    {
        BOOST_TEST_CONTEXT("names that lose 20, 30 and 40 beside one that can't default, at " << p)
        {
            BOOST_CHECK_SMALL(small.basket->percentile(small.horizon, p) - 90.0, 1.0e-9);
            BOOST_CHECK_SMALL(small.basket->expectedShortfall(small.horizon, p) - 90.0, 1.0e-9);
        }
    }

    /* With the name that loses 60 rare, the exact percentile at 0.99 is 150, and above it the pool loses only 210.
       The check at the top reads P(L >= 180) inside the region at the top, 0.0041, and leaves the percentile to be
       solved, on a distribution exact at every level, and taken at the jump at 150 (#307). Until #318 the region
       started at 180, where the model's P(L >= 180) was 0.0103: had the check read it, it would have taken the
       percentile to 210. It was skipped, and the percentile was solved, at 179.99, the shortfall 192.36 against an
       exact 174.31. */
    const FourNames rare({0.001, 0.2, 0.2, 0.0}, {0.4, 0.3, 0.2, 0.0});
    // 150, and what the pool loses beyond it on average, 60 at 210, over 0.01
    const Real shortfall = 150.0 + 60.0 * rare.exactOver(151.0) / 0.01;
    BOOST_TEST_CONTEXT("a rare name beside one that can't default, at 0.99")
    {
        BOOST_CHECK_SMALL(rare.basket->percentile(rare.horizon, 0.99) - 150.0, 1.0e-9);
        BOOST_CHECK_SMALL(rare.basket->expectedShortfall(rare.horizon, 0.99) - shortfall, 1.0e-9);
    }
}

BOOST_AUTO_TEST_CASE(testSaddlePointPercentileWithTheDetachmentJustAboveAJump)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's percentile where the tranche detaches just above a jump...");

    /* NamesAroundADefault's 19 names left after its default, alike, under T of order 3: each loses 60. A basket sums
       its tranche's amounts name by name, so 0 to 1,080/1,900 detaches at 1,080.0000000000002, a double above the
       jump at 18 defaults, and 0 to 540/1,900 at 540.0000000000001, a double above the jump at 9 (#309). The
       percentile returned the whole tranche where 1 - p was at most the probability of losing all of it, and
       otherwise solved for it up to 1 - QL_EPSILON of it, whose level is at or below the jump. With 1 - p inside
       the jump the solve then had no root, and threw (#464). */
    const NamesAroundADefault left(true, true);
    Settings::instance().evaluationDate() = left.afterTheDefault;
    const Date& d = left.horizon;
    const auto model = ext::make_shared<SaddlePointLossModel<TCopulaPolicy>>(left.tLatentModel());
    const auto whole = left.basket(0.0, 1.0);
    whole->setLossModel(model);
    BOOST_REQUIRE_EQUAL(whole->remainingNotional(), 1900.0);
    whole->expectedTrancheLoss(d); // the basket links its model when it calculates
    for (Real z : {1080.0, 540.0})
    {
        const auto tranche = left.basket(0.0, z / 1900.0);
        tranche->setLossModel(left.tSaddlePointModel());
        BOOST_TEST_CONTEXT("0 to " << z << "/1,900")
        {
            BOOST_REQUIRE_GT(tranche->detachmentAmount(), z);
            BOOST_REQUIRE_LT(tranche->detachmentAmount(), z + 1.0e-12);
            // the model sums the losses its own way, so its jump is read a little either side of the loss
            const Probability over = model->probOverPortfLoss(d, z + 1.0e-6),
                              atOrOver = model->probOverPortfLoss(d, z - 1.0e-6);
            BOOST_REQUIRE_GT(atOrOver - over, 1.0e-6);
            const Probability p = 1.0 - (over + atOrOver) / 2.0;
            BOOST_TEST_CONTEXT("at " << std::setprecision(12) << p)
            {
                BOOST_CHECK_SMALL(tranche->percentile(d, p) - z, 1.0e-9);
                BOOST_CHECK_SMALL(tranche->expectedShortfall(d, p) - z, 1.0e-9);
            }
        }
    }
}

// P(L = z) at the date for every loss z four names can make, exact: over the 16 sets of their defaults given the
// factor, integrated on the latent model's own rule
template <class LatentModel>
std::map<Real, Probability> exactLossesOfFourNames(const LatentModel& latent,
                                                   const std::vector<Probability>& probabilities,
                                                   const std::vector<Real>& losses)
{
    std::vector<Real> inverse(4);
    for (Size i = 0; i < 4; ++i)
        inverse[i] = latent.inverseCumulativeY(probabilities[i], i);
    std::map<Real, Probability> distribution;
    for (unsigned set = 0; set < 16; ++set)
    {
        Real loss = 0.0;
        for (Size i = 0; i < 4; ++i)
            if ((set & (1U << i)) != 0U)
                loss += losses[i];
        distribution[loss] += latent.integratedExpectedValue(
            [&](const std::vector<Real>& factor)
            {
                Probability p = 1.0;
                for (Size i = 0; i < 4; ++i)
                {
                    const Probability pi = latent.conditionalDefaultProbabilityInvP(inverse[i], i, factor);
                    p *= (set & (1U << i)) != 0U ? pi : 1.0 - pi;
                }
                return p;
            });
    }
    return distribution;
}

BOOST_AUTO_TEST_CASE(testSaddlePointBesideANameThatCantDefault)
{
    BOOST_TEST_MESSAGE("Testing the saddle-point model beside a name that can't default...");

    /* Given the factor, the model takes its distribution exactly below the two smallest losses of the names that might
       default, taken together, and above their total less those two. It counted a name that can't default among them,
       so its regions ended and started off the losses the others make (#318). Beside names that lose 60, 70 and 80,
       such a name losing 100 started the region at the top at 310 less 130, 180, rather than at 210 less 130, 80, and
       between 130 and 180 the model's tail came from its expansion: P(L >= 151) was 0.0443 against an exact 0.0222,
       with a density between the atoms, where there is none. One losing 10 ended the region below at 10 and 60
       together, 70, rather than at 130, and started the one at the top at 150: P(L >= 81) was 0.2018 against 0.1205.
       The percentile and the shortfall followed: at 0.95, 146.25 and 177.64 against 140 and 175.71 beside the one
       losing 100. Now the model leaves such a name out; with three names left every level lies in an exact region, on
       Gaussian factors and on t factors alike. */
    TCopulaPolicy::initTraits t5;
    t5.tOrders = std::vector<Integer>(2, 5);
    for (Real recovery : {0.0, 0.9})
    {
        const FourNames four({0.05, 0.04, 0.03, 0.0}, {0.4, 0.3, 0.2, recovery});
        std::vector<Real> losses(4);
        for (Size i = 0; i < 4; ++i)
            losses[i] = four.notionals[i] * (1.0 - four.recoveries[i]);
        const std::vector<Probability> probabilities = four.basket->remainingProbabilities(four.horizon);
        const auto tLatent = [&]
        {
            return ext::make_shared<TConstantLossLM>(
                std::vector<std::vector<Real>>(4, std::vector<Real>(1, std::sqrt(0.3))), four.recoveries,
                LatentModelIntegrationType::GaussianQuadrature, t5);
        };
        const auto tModel = ext::make_shared<SaddlePointLossModel<TCopulaPolicy>>(tLatent());
        const auto tBasket = ext::make_shared<Basket>(four.today, four.names, four.notionals, four.pool, 0.0, 1.0);
        tBasket->setLossModel(tModel);
        // the basket hands itself to the model as it first calculates, which the model's own statistics need
        BOOST_REQUIRE_EQUAL(tBasket->remainingTrancheNotional(), 400.0);
        const auto tExact = tLatent();
        const auto check = [&](const char* factors, const auto& model, const ext::shared_ptr<Basket>& basket,
                               const std::map<Real, Probability>& exact)
        {
            BOOST_TEST_CONTEXT("one that can't default losing " << std::setprecision(12) << losses[3]
                                                                << " beside 60, 70 and 80, on " << factors)
            {
                for (Real y : {61.0, 71.0, 81.0, 131.0, 141.0, 151.0, 171.0, 209.0})
                {
                    Probability over = 0.0;
                    for (const auto& [z, q] : exact)
                        if (z >= y)
                            over += q;
                    BOOST_TEST_CONTEXT("at " << y)
                    {
                        BOOST_CHECK_SMALL(model->probOverPortfLoss(four.horizon, y) - over, 1.0e-12);
                        BOOST_CHECK_SMALL(model->probDensity(four.horizon, y), 1.0e-12);
                    }
                }
                for (Probability p : {0.85, 0.9, 0.95, 0.97})
                {
                    // the least loss z with P(L > z) <= 1 - p, and the shortfall as the model takes it: z and what
                    //   the pool loses beyond it on average, over 1 - p
                    Probability above = 0.0;
                    for (const auto& [z, q] : exact)
                        above += q;
                    Real percentile = 0.0;
                    for (const auto& [z, q] : exact)
                    {
                        above -= q;
                        if (above <= 1.0 - p)
                        {
                            percentile = z;
                            break;
                        }
                    }
                    Real beyond = 0.0;
                    for (const auto& [z, q] : exact)
                        beyond += std::max(z - percentile, 0.0) * q;
                    const Real shortfall = percentile + beyond / (1.0 - p);
                    BOOST_TEST_CONTEXT("at " << std::setprecision(12) << p)
                    {
                        BOOST_CHECK_SMALL(basket->percentile(four.horizon, p) - percentile, 1.0e-9);
                        BOOST_CHECK_SMALL(basket->expectedShortfall(four.horizon, p) - shortfall, 1.0e-9);
                    }
                }
            }
        };
        check("Gaussian factors", four.model, four.basket, exactLossesOfFourNames(*four.latent, probabilities, losses));
        check("t factors of order 5", tModel, tBasket, exactLossesOfFourNames(*tExact, probabilities, losses));
    }
}

// P(L >= y) from a loss distribution, and the shortfall at p of the tranche between attachment and detachment whose
// percentile there is given
Probability probabilityAtOrOver(const std::map<Real, Probability>& distribution, Real y)
{
    Probability over = 0.0;
    for (const auto& [z, q] : distribution)
        if (z >= y)
            over += q;
    return over;
}

Real trancheShortfall(
    const std::map<Real, Probability>& distribution, Real attachment, Real detachment, Real percentile, Probability p)
{
    Real excess = 0.0;
    for (const auto& [z, q] : distribution)
        excess += q * std::max(std::min(z, detachment) - attachment - percentile, 0.0);
    return percentile + excess / (1.0 - p);
}

BOOST_AUTO_TEST_CASE(testSaddlePointPercentileAtJumpsOfTheFactorsNodes)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's percentile at the jumps of names certain to default, or unable to, "
                       "given the factor...");

    /* At a node of the factor the model takes its distribution exactly below the two smallest losses of the names that
       might default there, taken together, and above their total less those two. With the loss c of the names certain
       to default there, P(L >= y) jumps at c, at c plus each of those names' losses up to the two smallest together,
       plus the two together, plus their total less each of these, and plus their total. The percentile is the loss
       at a jump wherever 1 - p lies inside it (#307), but it took the jumps from the losses of the names that can
       default by the date, which are a node's only where no name is certain to default there or unable to; at a jump
       elsewhere it was solved, to 1e-4 of the tranche, and came out on either side of it, by up to 0.039 here (#317).
       With 1 - p a tenth, half and nine tenths of the way down the part of each jump that the model and the exact
       distribution share, from every set of defaults on the latent model's own rule, the percentile is the loss there,
       and where the model's distribution is exact on both sides of it, so is the shortfall. */
    const Real fivePercent = -std::log(0.95) / 5.0, onePercent = -std::log(0.99) / 5.0;
    TCopulaPolicy::initTraits t5;
    t5.tOrders = std::vector<Integer>(2, 5);
    const auto check = [](const std::string& pool, const auto& model, const ext::shared_ptr<Basket>& basket,
                          const Date& d, const std::map<Real, Probability>& exact, Real z,
                          const std::vector<Real>& downs, bool shortfall)
    {
        // the model sums the losses its own way, so its jump is read a little either side of the loss
        const Probability atOrOver =
                              std::min(model->probOverPortfLoss(d, z - 1.0e-6), probabilityAtOrOver(exact, z - 1.0e-6)),
                          over =
                              std::max(model->probOverPortfLoss(d, z + 1.0e-6), probabilityAtOrOver(exact, z + 1.0e-6));
        BOOST_REQUIRE_GT(atOrOver - over, 1.0e-5);
        const Real attachment = basket->attachmentAmount();
        for (Real down : downs)
        {
            const Probability p = 1.0 - (atOrOver - down * (atOrOver - over));
            BOOST_TEST_CONTEXT(pool << ", at the jump at " << z << ", " << down << " of the way down")
            {
                BOOST_CHECK_SMALL(basket->percentile(d, p) - (z - attachment), 1.0e-9);
                if (shortfall)
                    BOOST_CHECK_SMALL(basket->expectedShortfall(d, p) - trancheShortfall(exact, attachment,
                                                                                         basket->detachmentAmount(),
                                                                                         z - attachment, p),
                                      1.0e-9);
            }
        }
    };
    const std::vector<Real> everywhere = {0.1, 0.5, 0.9};

    /* A name at a hazard rate of 10 defaults by the date with a probability that rounds to 1, so it is certain to
       default at every node, under Gaussian factors and t factors of order 5 alike, and with three names left the
       regions cover every level, on 10 beside 20, 40 and 70 since the model takes the others given the outcome of 70,
       which loses more than 20 and 40 together (#308); until then the levels between 70 and 80 came from its expansion.
       The jumps off the list: on 100 certain beside 10, 20 and 30, at 100, c alone, and 110 and 120, c plus a loss; on
       10 certain beside 20, 40 and 70, at 50, c plus a loss, 70, c plus the two smallest, 80, c plus the total less
       those two, and 100, c plus the total less 40; on #317's 60 certain beside 70, 80 and 90, at 140, c plus 80, and
       150. The second pool, with a jump of four of those kinds, is checked under t factors of order 5 too. */
    struct Certain
    {
        std::string pool;
        std::vector<Real> hazards, recoveries, jumps;
        bool tFactors;
    };
    for (const Certain& c : {Certain{"100 certain beside 10, 20 and 30",
                                     {10.0, fivePercent, fivePercent, fivePercent},
                                     {0.0, 0.9, 0.8, 0.7},
                                     {100.0, 110.0, 120.0},
                                     false},
                             Certain{"10 certain beside 20, 40 and 70",
                                     {10.0, fivePercent, fivePercent, fivePercent},
                                     {0.9, 0.8, 0.6, 0.3},
                                     {50.0, 70.0, 80.0, 100.0},
                                     true},
                             Certain{"60 certain beside 70, 80 and 90",
                                     {10.0, 0.05, 0.05, 0.05},
                                     {0.4, 0.3, 0.2, 0.1},
                                     {140.0, 150.0},
                                     false}})
    {
        const FourNames four(c.hazards, c.recoveries);
        std::vector<Real> losses(4);
        for (Size i = 0; i < 4; ++i)
            losses[i] = four.notionals[i] * (1.0 - four.recoveries[i]);
        const std::vector<Probability> probabilities = four.basket->remainingProbabilities(four.horizon);
        const std::map<Real, Probability> gaussianExact = exactLossesOfFourNames(*four.latent, probabilities, losses);
        for (Real z : c.jumps)
            check(c.pool + ", Gaussian factors", four.model, four.basket, four.horizon, gaussianExact, z, everywhere,
                  true);
        if (!c.tFactors)
            continue;
        const auto tLatent = [&]
        {
            return ext::make_shared<TConstantLossLM>(
                std::vector<std::vector<Real>>(4, std::vector<Real>(1, std::sqrt(0.3))), four.recoveries,
                LatentModelIntegrationType::GaussianQuadrature, t5);
        };
        const auto tModel = ext::make_shared<SaddlePointLossModel<TCopulaPolicy>>(tLatent());
        const auto tBasket = ext::make_shared<Basket>(four.today, four.names, four.notionals, four.pool, 0.0, 1.0);
        tBasket->setLossModel(tModel);
        // the basket hands itself to the model as it first calculates, which the model's own statistics need
        BOOST_REQUIRE_EQUAL(tBasket->remainingTrancheNotional(), 400.0);
        const std::map<Real, Probability> tExact = exactLossesOfFourNames(*tLatent(), probabilities, losses);
        for (Real z : c.jumps)
            check(c.pool + ", t factors of order 5", tModel, tBasket, four.horizon, tExact, z, everywhere, true);
    }

    /* The jumps off the list on a tranche from 10 % up, 40 to 400, as the attachment is taken from them. */
    {
        const FourNames four({10.0, fivePercent, fivePercent, fivePercent}, {0.9, 0.8, 0.6, 0.3});
        std::vector<Real> losses(4);
        for (Size i = 0; i < 4; ++i)
            losses[i] = four.notionals[i] * (1.0 - four.recoveries[i]);
        const auto latent = ext::make_shared<GaussianConstantLossLM>(
            std::vector<std::vector<Real>>(4, std::vector<Real>(1, std::sqrt(0.3))), four.recoveries,
            LatentModelIntegrationType::GaussianQuadrature, GaussianCopulaPolicy::initTraits());
        const auto model = ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(latent);
        const auto tranche = ext::make_shared<Basket>(four.today, four.names, four.notionals, four.pool, 0.1, 1.0);
        tranche->setLossModel(model);
        BOOST_REQUIRE_EQUAL(tranche->remainingTrancheNotional(), 360.0);
        const std::map<Real, Probability> exact =
            exactLossesOfFourNames(*four.latent, four.basket->remainingProbabilities(four.horizon), losses);
        for (Real z : {50.0, 70.0, 80.0, 100.0})
            check("10 certain beside 20, 40 and 70, from 10 %", model, tranche, four.horizon, exact, z, everywhere,
                  true);
    }

    /* A name at a hazard rate of 1 on a loading of 0.9, beside the other three of #317's names, is certain to default
       at 73 of the rule's 171 nodes; there the regions jump at 140 and 150 too. Between those nodes and the others the
       model's distribution comes from its expansion, so only the percentile is checked. */
    {
        const FourNames four({1.0, 0.05, 0.05, 0.05}, {0.4, 0.3, 0.2, 0.1},
                             {0.9, std::sqrt(0.3), std::sqrt(0.3), std::sqrt(0.3)});
        std::vector<Real> losses(4);
        for (Size i = 0; i < 4; ++i)
            losses[i] = four.notionals[i] * (1.0 - four.recoveries[i]);
        const std::map<Real, Probability> exact =
            exactLossesOfFourNames(*four.latent, four.basket->remainingProbabilities(four.horizon), losses);
        for (Real z : {140.0, 150.0})
            check("60 certain at some nodes beside 70, 80 and 90", four.model, four.basket, four.horizon, exact, z,
                  everywhere, false);
    }

    /* A name that loses 100 on a loading of sqrt(0.999), defaulting by the date with a probability of 1 %, can't
       default given the factor at 97 of the nodes and is certain to at 60. Beside three names that lose 30, 40 and 50
       on a loading of 0.5, the regions there jump at 80 and 90, the others' total less 40 and 30, at 100, c alone, at
       120, the others' total, and at 130 and 140, c plus a loss; beside 60, 70 and 80 at 140 and 150, the others'
       total less 70 and 60, and at 160 and 170, c plus a loss. At the 14 nodes between, the fourth name's probability
       given the factor is neither 0 nor 1. Beside 60, 70 and 80 the model's distribution there comes from its
       expansion, so only the percentile is checked. Beside 30, 40 and 50 the fourth name loses more than the two
       smallest together, and the model takes the others' distribution given its default and given its survival
       (#308), which is exact: so the percentile is checked all the way down each jump, and the shortfall too. */
    for (const auto& [pool, recoveries, jumps, exactThere] :
         std::vector<std::tuple<std::string, std::vector<Real>, std::vector<Real>, bool>>{
             {"100 on a loading of sqrt(0.999) beside 30, 40 and 50",
              {0.7, 0.6, 0.5, 0.0},
              {80.0, 90.0, 100.0, 120.0, 130.0, 140.0},
              true},
             {"100 on a loading of sqrt(0.999) beside 60, 70 and 80",
              {0.4, 0.3, 0.2, 0.0},
              {140.0, 150.0, 160.0, 170.0},
              false}})
    {
        const FourNames four({fivePercent, fivePercent, fivePercent, onePercent}, recoveries,
                             {0.5, 0.5, 0.5, std::sqrt(0.999)});
        std::vector<Real> losses(4);
        for (Size i = 0; i < 4; ++i)
            losses[i] = four.notionals[i] * (1.0 - four.recoveries[i]);
        const std::map<Real, Probability> exact =
            exactLossesOfFourNames(*four.latent, four.basket->remainingProbabilities(four.horizon), losses);
        for (Real z : jumps)
            check(pool, four.model, four.basket, four.horizon, exact, z, everywhere, exactThere);
    }
}

BOOST_AUTO_TEST_CASE(testSaddlePointBesideANameThatLosesMoreThanTheTwoSmallestTogether)
{
    BOOST_TEST_MESSAGE("Testing the saddle point beside a name that loses more than the two smallest together...");

    /* Given the factor, between the two smallest losses of the names that might default, taken together, and their
       total less those two, the model's distribution comes from its expansion. A name that loses more than the two
       smallest together has two atoms there, its own loss and the total less it, and the expansion smeared them
       (#308): beside three names that lose 60 on a loading of sqrt(0.3), a name that loses 150 on a loading of
       sqrt(0.999) gave P(L >= 180) by the horizon as 0.12869 against an exact 0.124836, put the percentile up to 24
       off the jumps at 150 and 180, and given the factor its P(L >= y) rose with y. Where at most four names might
       default and lose that much, the model now takes the others' distribution given each of their outcomes, all of
       them defaulting or not. Here that is exact, as three names alike have no levels between their regions, and so
       are P(L >= y), the percentile and the shortfall. */
    const FourNames four({0.01, 0.02, 0.03, 0.05}, std::vector<Real>(4, 0.4),
                         {std::sqrt(0.3), std::sqrt(0.3), std::sqrt(0.3), std::sqrt(0.999)},
                         {100.0, 100.0, 100.0, 250.0});
    const std::vector<Real> losses = {60.0, 60.0, 60.0, 150.0};
    for (const Date& d : {Date(31, August, 2007), four.horizon})
    {
        const std::map<Real, Probability> exact =
            exactLossesOfFourNames(*four.latent, four.basket->remainingProbabilities(d), losses);
        for (Real y : {121.0, 135.0, 149.0, 151.0, 165.0, 179.0, 181.0, 195.0, 209.0})
        {
            BOOST_TEST_CONTEXT(d << ", a loss of " << y)
            {
                BOOST_CHECK_SMALL(four.model->probOverPortfLoss(d, y) - probabilityAtOrOver(exact, y), 1.0e-12);
            }
        }
        // 1 - p a tenth, half and nine tenths of the way down each jump between the two smallest losses together and
        // the total less those two
        for (const auto& [z, next] : std::vector<std::pair<Real, Real>>{{120.0, 150.0}, {150.0, 180.0}, {180.0, 210.0}})
        {
            const Probability atOrOver = probabilityAtOrOver(exact, z), over = probabilityAtOrOver(exact, next);
            for (Real down : {0.1, 0.5, 0.9})
            {
                const Probability p = 1.0 - (atOrOver - down * (atOrOver - over));
                BOOST_TEST_CONTEXT(d << ", at the jump at " << z << ", " << down << " of the way down")
                {
                    BOOST_CHECK_SMALL(four.basket->percentile(d, p) - z, 1.0e-9);
                    BOOST_CHECK_SMALL(four.basket->expectedShortfall(d, p) -
                                          trancheShortfall(exact, 0.0, four.basket->detachmentAmount(), z, p),
                                      1.0e-9);
                }
            }
        }
    }

    /* Given the factor the density is 0 between the atoms of a distribution with no levels between its exact regions.
       The model conditions on the name that loses 150, and given each of its outcomes the three names that lose 60
       have none: so at every node, at the levels above, the density is 0, where the expansion put mass between the
       atoms. */
    {
        const auto model = ext::make_shared<SaddlePointTailGivenTheFactor<GaussianCopulaPolicy>>(four.latent);
        const auto basket = ext::make_shared<Basket>(four.today, four.names, four.notionals, four.pool, 0.0, 1.0);
        basket->setLossModel(model);
        // the basket hands itself to the model as it first calculates, which the model's density given the factor needs
        BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 550.0);
        std::vector<Real> factors;
        four.latent->integratedExpectedValue(
            [&](const std::vector<Real>& m)
            {
                factors.push_back(m[0]);
                return 0.0;
            });
        for (const Date& d : {Date(31, August, 2007), four.horizon})
        {
            std::vector<Real> inverse = basket->remainingProbabilities(d);
            for (Size i = 0; i < inverse.size(); ++i)
                inverse[i] = four.latent->inverseCumulativeY(inverse[i], i);
            for (Real y : {121.0, 135.0, 149.0, 151.0, 165.0, 179.0, 181.0, 195.0, 209.0})
            {
                Size notZero = 0;
                for (Real m : factors)
                {
                    if (model->probDensityCond(inverse, y, std::vector<Real>(1, m)) != 0.0)
                        ++notZero;
                }
                BOOST_TEST_CONTEXT("the density, " << d << ", at a loss of " << y)
                {
                    BOOST_CHECK_EQUAL(notZero, 0U);
                    BOOST_CHECK_EQUAL(model->probDensity(d, y), 0.0);
                }
            }
        }
    }

    /* Beside two names that lose 30, the names that lose 100 and 150 both lose more than the two together, and the
       model takes the two that lose 30 given each of the four outcomes of the others, which leaves them no levels
       between their regions either. */
    const FourNames two({0.01, 0.02, 0.03, 0.05}, {0.7, 0.7, 0.0, 0.4}, std::vector<Real>(4, std::sqrt(0.3)),
                        {100.0, 100.0, 100.0, 250.0});
    const std::vector<Real> twoLosses = {30.0, 30.0, 100.0, 150.0};
    for (const Date& d : {Date(31, August, 2007), two.horizon})
    {
        const std::map<Real, Probability> exact =
            exactLossesOfFourNames(*two.latent, two.basket->remainingProbabilities(d), twoLosses);
        for (Real y : {61.0, 99.0, 101.0, 129.0, 131.0, 149.0, 151.0, 159.0, 161.0, 179.0, 181.0, 209.0, 211.0, 249.0})
        {
            BOOST_TEST_CONTEXT("beside two names that lose 30, " << d << ", a loss of " << y)
            {
                BOOST_CHECK_SMALL(two.model->probOverPortfLoss(d, y) - probabilityAtOrOver(exact, y), 1.0e-12);
            }
        }
        for (const auto& [z, next] : std::vector<std::pair<Real, Real>>{
                 {100.0, 130.0}, {130.0, 150.0}, {150.0, 160.0}, {160.0, 180.0}, {180.0, 210.0}, {210.0, 250.0}})
        {
            const Probability atOrOver = probabilityAtOrOver(exact, z), over = probabilityAtOrOver(exact, next);
            for (Real down : {0.1, 0.5, 0.9})
            {
                const Probability p = 1.0 - (atOrOver - down * (atOrOver - over));
                BOOST_TEST_CONTEXT("beside two names that lose 30, " << d << ", at the jump at " << z << ", " << down
                                                                     << " of the way down")
                {
                    BOOST_CHECK_SMALL(two.basket->percentile(d, p) - z, 1.0e-9);
                    BOOST_CHECK_SMALL(two.basket->expectedShortfall(d, p) -
                                          trancheShortfall(exact, 0.0, two.basket->detachmentAmount(), z, p),
                                      1.0e-9);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSaddlePointDensityIsFiniteAndNotNegative)
{
    BOOST_TEST_MESSAGE("Testing that the saddle point's density is finite and not negative...");

    /* Given the factor, between the two smallest losses of the names that might default, taken together, and their
       total less those two, the density was the expansion's second-order form, its terms sums of powers of p e^{l s}
       over 1 - p + p e^{l s}, name by name, at the saddle point s (#308). Beside two names that lose 40 and 50 on a
       loading of sqrt(0.3), two that lose 60 and 80 on a loading of sqrt(0.999) can all but never default at the
       factor's nodes from -1.4 to -0.8 a year out, and from -0.5 to 0 by the horizon, with probabilities from 1.9e-16
       down to 1.3e-259. There a loss of 95 needs one of them, and s runs from 167.5 to 1,845. At the furthest node the
       powers overflowed and the density was -inf; at the others the second-order factor was negative, as it is where
       one name decides the level and defaults under the tilt with a probability of 1/16, and so was the density.
       Integrated, it was -inf at every level from 91 to 139 off the losses the names make. Each name's terms are now
       a Bernoulli variable's under the tilt, as the tail's are, and where the second-order factor's correction is
       larger than the leading term the density is that term alone. */
    const FourNames four({0.01, 0.02, 0.03, 0.05}, {0.6, 0.5, 0.4, 0.2},
                         {std::sqrt(0.3), std::sqrt(0.3), std::sqrt(0.999), std::sqrt(0.999)});
    const auto model = ext::make_shared<SaddlePointTailGivenTheFactor<GaussianCopulaPolicy>>(four.latent);
    const auto basket = ext::make_shared<Basket>(four.today, four.names, four.notionals, four.pool, 0.0, 1.0);
    basket->setLossModel(model);
    // the basket hands itself to the model as it first calculates, which the model's density given the factor needs
    BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 400.0);
    std::vector<Real> factors;
    four.latent->integratedExpectedValue(
        [&](const std::vector<Real>& m)
        {
            factors.push_back(m[0]);
            return 0.0;
        });
    for (const Date& d : {Date(31, August, 2007), four.horizon})
    {
        std::vector<Real> inverse = basket->remainingProbabilities(d);
        for (Size i = 0; i < inverse.size(); ++i)
            inverse[i] = four.latent->inverseCumulativeY(inverse[i], i);
        for (Real y = 91.0; y < 140.0; y += 1.0)
        {
            if (std::fmod(y, 10.0) == 0.0)
                continue;
            Size failing = 0;
            for (Real m : factors)
            {
                const Real density = model->probDensityCond(inverse, y, std::vector<Real>(1, m));
                if (!std::isfinite(density) || density < 0.0)
                    ++failing;
            }
            const Real density = model->probDensity(d, y);
            BOOST_TEST_CONTEXT(d << ", a loss of " << y)
            {
                BOOST_CHECK_EQUAL(failing, 0U);
                BOOST_CHECK(std::isfinite(density));
                BOOST_CHECK_GE(density, 0.0);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSaddlePointDensityNextToAnAtom)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's density next to an atom of the loss...");

    /* Five names that each lose 60, the last two on a loading of sqrt(0.999), made an atom at 180, three defaults, of
       0.0126 a year out and 0.0771 by the horizon. At nodes of the factor where, under the saddle point's tilt, three
       names are all but certain to default and two to survive, the tilted distribution closes on the atom as the level
       nears it, and its variance K2 falls with the distance. The density there was negative from 0.1 below the atom,
       and not a number at it a year out (#308). With its terms taken name by name, the expansion's second-order factor,
       1 + K4/(8 K2^2) - 5 K3^2/(24 K2^3), grows like 1/K2 there, to 3e12, and kept wherever it isn't negative it put 21
       times the atom's mass a year out, and 54 times by the horizon, between 1e-13 and 0.1 below it. It is kept only
       where its correction is no larger than the leading term (#324). Where names lose alike the model takes the loss
       from the number of defaults between the exact regions since #309, and has no density there, so here the last name
       loses 60.00006: three defaults among the first four make an atom at 180 of 2.1e-4 and 2.58e-3. Taken everywhere,
       the factor makes the density negative at every level below it measured here; kept wherever it isn't negative, it
       puts 0.26 and 3.5 of probability within 0.1 below it. The density now holds 6.5e-6 and 2.85e-5 there, though it
       still rises toward the atom (#324). */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const NorthAmericaCorpDefaultKey key(EURCurrency(), SeniorSec, Period(), 1.);
    const std::vector<Real> hazards = {0.01, 0.02, 0.03, 0.05, 0.04};
    auto pool = ext::make_shared<Pool>();
    std::vector<std::string> names;
    std::vector<std::vector<Real>> factors;
    for (Size i = 0; i < hazards.size(); ++i)
    {
        names.push_back("issuer-" + std::to_string(i));
        const Handle<DefaultProbabilityTermStructure> curve(
            ext::make_shared<FlatHazardRate>(today, makeQuoteHandle(hazards[i]), ActualActual(ActualActual::ISDA)));
        pool->add(names.back(), Issuer(std::vector<Issuer::key_curve_pair>(1, std::make_pair(key, curve))), key);
        factors.emplace_back(1, i < 3 ? std::sqrt(0.3) : std::sqrt(0.999));
    }
    const auto latent = ext::make_shared<GaussianConstantLossLM>(factors, std::vector<Real>(5, 0.4),
                                                                 LatentModelIntegrationType::GaussianQuadrature,
                                                                 GaussianCopulaPolicy::initTraits());
    const auto model = ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(latent);
    std::vector<Real> notionals(5, 100.0);
    notionals[4] = 100.0001;
    const auto basket = ext::make_shared<Basket>(today, names, notionals, pool, 0.0, 1.0);
    basket->setLossModel(model);
    // the basket hands itself to the model as it first calculates, which the model's own statistics need
    const Real notional = basket->remainingTrancheNotional();
    BOOST_REQUIRE_SMALL(notional - 500.0001, 1.0e-9);
    for (const Date& d : {Date(31, August, 2007), Date(1, September, 2011)})
    {
        // P(L = 180), exact: three of the first four names default and the last survives given the factor, integrated
        // on the latent model's own rule
        std::vector<Real> inverse = basket->remainingProbabilities(d);
        for (Size i = 0; i < inverse.size(); ++i)
            inverse[i] = latent->inverseCumulativeY(inverse[i], i);
        const Probability atom = latent->integratedExpectedValue(
            [&](const std::vector<Real>& factor)
            {
                std::vector<Probability> p;
                for (Size i = 0; i < 4; ++i)
                    p.push_back(latent->conditionalDefaultProbabilityInvP(inverse[i], i, factor));
                return DefaultsGivenTheFactor(p).count[3] *
                       (1.0 - latent->conditionalDefaultProbabilityInvP(inverse[4], 4, factor));
            });
        // the density is of the loss as a fraction of the notional: over the loss, within 0.1 below the atom and from
        // 1e-13 below it, by the trapezoid rule on 40 points a decade, its integral over the notional is a probability
        Probability mass = 0.0;
        Real previousDistance = 0.0, previousDensity = 0.0;
        Size failing = 0;
        for (int k = 480; k >= 0; --k)
        {
            const Real distance = 0.1 * std::pow(10.0, -k / 40.0), density = model->probDensity(d, 180.0 - distance);
            if (!std::isfinite(density) || density < 0.0)
                ++failing;
            if (k < 480)
                mass += 0.5 * (density + previousDensity) * (distance - previousDistance) / notional;
            previousDistance = distance;
            previousDensity = density;
        }
        BOOST_TEST_CONTEXT(d)
        {
            BOOST_CHECK_EQUAL(failing, 0U);
            BOOST_CHECK_LT(mass, atom);
        }
    }
}

BOOST_AUTO_TEST_CASE(testCdoAfterADefault)
{
    BOOST_TEST_MESSAGE("Testing a CDO tranche after a default...");

    const Date firstCouponStillToPay(1, November, 2006);
    const Date firstCouponPaid(15, January, 2007);
    const Real tolerance = 1.0e-8;

    const Schedule schedule = MakeSchedule()
                                  .from(Date(1, September, 2006))
                                  .to(Date(1, September, 2011))
                                  .withFrequency(Quarterly)
                                  .withCalendar(TARGET())
                                  .withConvention(Following)
                                  .withRule(DateGeneration::Backward);
    const Handle<YieldTermStructure> discountCurve(
        ext::make_shared<FlatForward>(Date(31, August, 2006), 0.05, Actual360(), Continuous));

    using Factory = ext::shared_ptr<DefaultLossModel> (NamesAroundADefault::*)() const;
    const std::vector<std::pair<std::string, Factory>> models = {
        {"LHP", &NamesAroundADefault::lhpModel},
        {"binomial", &NamesAroundADefault::binomialModel},
        {"base correlation", &NamesAroundADefault::baseCorrelationOnLhp}};
    const auto price = [&](const ext::shared_ptr<Basket>& basket, const ext::shared_ptr<PricingEngine>& engine)
    {
        auto tranche =
            ext::make_shared<SyntheticCDO>(basket, Protection::Seller, schedule, 0.02, 0.05, Actual360(), Following);
        tranche->setPricingEngine(engine);
        return tranche;
    };

    for (const auto& model : models)
    {
        for (bool sameLoss : {true, false})
        {
            for (const auto& tranche : tranchesAfterADefault(sameLoss))
            {
                for (const Date& today : {firstCouponStillToPay, firstCouponPaid})
                {
                    for (bool midPoint : {true, false})
                    {
                        BOOST_TEST_CONTEXT(model.first
                                           << (sameLoss ? ", the same loss on default" : ", different names")
                                           << ", tranche " << tranche.attachment << " to " << tranche.detachment
                                           << ", today " << today << (midPoint ? ", mid-point" : ", integral")
                                           << " engine")
                        {
                            const NamesAroundADefault all(sameLoss, false);
                            const NamesAroundADefault left(sameLoss, true);
                            Settings::instance().evaluationDate() = today;

                            ext::shared_ptr<PricingEngine> engine;
                            if (midPoint)
                                engine = ext::make_shared<MidPointCDOEngine>(discountCurve);
                            else
                                engine = ext::make_shared<IntegralCDOEngine>(discountCurve);

                            const auto basket = all.basket(tranche.attachment, tranche.detachment);
                            basket->setLossModel((all.*model.second)());
                            const auto cdo = price(basket, engine);

                            BOOST_CHECK_SMALL(cdo->remainingNotional() -
                                                  (tranche.remainingDetachment - tranche.remainingAttachment),
                                              tolerance);
                            // The protection starts from the expected tranche loss today (#228). On these default
                            // curves from inception that's what has been lost and what the names left were
                            // expected to lose by today. Until #228's fix it started from what had been lost once
                            // the first coupon was paid, so the losses expected before today were protection
                            // still to come, and from the expected tranche loss on its accrual start before that.
                            BOOST_CHECK_SMALL(cdo->expectedTrancheLoss().front() - basket->expectedTrancheLoss(today),
                                              tolerance);

                            const auto reference = whatIsLeftOf(tranche, left);
                            if (reference == nullptr)
                            {
                                BOOST_CHECK_EQUAL(cdo->premiumValue(), 0.0);
                                BOOST_CHECK_EQUAL(cdo->protectionValue(), 0.0);
                                BOOST_CHECK_EQUAL(cdo->NPV(), 0.0);
                                BOOST_CHECK_EXCEPTION(cdo->fairUpfrontPremium(), Error,
                                                      ExpectedErrorMessage("no remaining notional"));
                            }
                            else
                            {
                                reference->setLossModel((left.*model.second)());
                                const auto expected = price(reference, engine);
                                BOOST_CHECK_SMALL(cdo->premiumValue() - expected->premiumValue(), tolerance);
                                BOOST_CHECK_SMALL(cdo->protectionValue() - expected->protectionValue(), tolerance);
                                BOOST_CHECK_SMALL(cdo->NPV() - expected->NPV(), tolerance);
                                BOOST_CHECK_SMALL(cdo->fairPremium() - expected->fairPremium(), tolerance);
                                BOOST_CHECK_SMALL(cdo->fairUpfrontPremium() - expected->fairUpfrontPremium(),
                                                  tolerance);
                            }
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testUpfront)
{
    BOOST_TEST_MESSAGE("Testing a CDO tranche's upfront...");

    // The engines take the upfront as paid on the first coupon's accrual start, on the tranche's
    // remaining notional, and count it only if that's on or after today and the discount curve's
    // reference date. Before #206, inside the first coupon on a discount curve as of today, they
    // discounted the upfront from before the curve's reference date, and threw.
    const Date accrualStart(1, September, 2006);
    const Date insideTheFirstCoupon(1, November, 2006);
    const Date afterTheFirstPayment(4, December, 2006);
    const Rate upfront = 0.02;
    const NamesAroundADefault names(true, false, NamesAroundADefault::noName);

    const Schedule schedule = MakeSchedule()
                                  .from(accrualStart)
                                  .to(names.horizon)
                                  .withFrequency(Quarterly)
                                  .withCalendar(TARGET())
                                  .withConvention(Following)
                                  .withRule(DateGeneration::Backward);
    const auto curveFrom = [](const Date& referenceDate)
    { return Handle<YieldTermStructure>(ext::make_shared<FlatForward>(referenceDate, 0.05, Actual360(), Continuous)); };
    const auto price = [&](Rate upfrontRate, const Handle<YieldTermStructure>& discountCurve, bool midPoint)
    {
        const auto basket = names.basket(0.0, 0.1);
        basket->setLossModel(names.lhpModel());
        auto tranche = ext::make_shared<SyntheticCDO>(basket, Protection::Seller, schedule, upfrontRate, 0.05,
                                                      Actual360(), Following);
        if (midPoint)
            tranche->setPricingEngine(ext::make_shared<MidPointCDOEngine>(discountCurve));
        else
            tranche->setPricingEngine(ext::make_shared<IntegralCDOEngine>(discountCurve));
        return tranche;
    };

    struct Valuation
    {
        Date today, curveDate;
        bool upfrontCounts;
    };
    // Inside the first coupon the upfront has been paid, so it doesn't count on either curve. Until
    // #227's fix it still counted on a curve from inception, until the first coupon was paid.
    const Valuation valuations[] = {
        {names.inception, names.inception, true},       {accrualStart, accrualStart, true},
        {insideTheFirstCoupon, names.inception, false}, {insideTheFirstCoupon, insideTheFirstCoupon, false},
        {afterTheFirstPayment, names.inception, false}, {afterTheFirstPayment, afterTheFirstPayment, false}};
    for (const auto& valuation : valuations)
    {
        for (bool midPoint : {true, false})
        {
            BOOST_TEST_CONTEXT("today " << valuation.today << ", curve from " << valuation.curveDate
                                        << (midPoint ? ", mid-point" : ", integral") << " engine")
            {
                Settings::instance().evaluationDate() = valuation.today;
                const auto curve = curveFrom(valuation.curveDate);
                const auto with = price(upfront, curve, midPoint);
                const auto without = price(0.0, curve, midPoint);
                if (valuation.upfrontCounts)
                    BOOST_CHECK_CLOSE_FRACTION(with->NPV() - without->NPV(),
                                               200.0 * upfront * curve->discount(accrualStart), 1.0e-12);
                else
                    BOOST_CHECK_EQUAL(with->NPV(), without->NPV());
            }
        }
    }

    // Inside the first coupon, the value on a discount curve as of today is the one on a curve from
    // inception, carried forward to today, as both engines take the same dates on either curve.
    // Until #228's fix the mid-point engine took its first period's losses as of the middle of
    // what was left of it after the curve's reference date.
    Settings::instance().evaluationDate() = insideTheFirstCoupon;
    const auto fromInception = curveFrom(names.inception);
    const auto asOfToday = curveFrom(insideTheFirstCoupon);
    for (bool midPoint : {true, false})
    {
        BOOST_TEST_CONTEXT((midPoint ? "mid-point" : "integral") << " engine")
        {
            const auto today = price(upfront, asOfToday, midPoint);
            const auto reference = price(0.0, fromInception, midPoint);
            const DiscountFactor carry = fromInception->discount(insideTheFirstCoupon);
            BOOST_CHECK_CLOSE_FRACTION(today->premiumValue(), reference->premiumValue() / carry, 1.0e-12);
            BOOST_CHECK_CLOSE_FRACTION(today->NPV(), reference->NPV() / carry, 1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testTopTrancheAfterADefault)
{
    BOOST_TEST_MESSAGE("Testing a tranche reaching beyond what's left of the basket after a default...");

    using Factory = ext::shared_ptr<DefaultLossModel> (NamesAroundADefault::*)() const;
    const std::vector<std::pair<std::string, Factory>> models = {
        {"LHP", &NamesAroundADefault::lhpModel},
        {"binomial", &NamesAroundADefault::binomialModel},
        {"recursive", &NamesAroundADefault::recursiveModel},
        {"saddle point", &NamesAroundADefault::saddlePointModel},
        {"base correlation on LHP", &NamesAroundADefault::baseCorrelationOnLhp},
        {"base correlation on binomial", &NamesAroundADefault::baseCorrelationOnBinomial},
        {"base correlation on T binomial", &NamesAroundADefault::baseCorrelationOnTBinomial},
        {"base correlation on inhomogeneous", &NamesAroundADefault::baseCorrelationOnInhomogeneous}};
    for (const auto& model : models)
    {
        BOOST_TEST_CONTEXT(model.first)
        {
            const NamesAroundADefault all(true, false);
            const NamesAroundADefault left(true, true);
            Settings::instance().evaluationDate() = all.afterTheDefault;

            // 600 to 2000, less the 60 lost, on the 1900 left. No loss on those can reach 1900.
            const auto basket = all.basket(0.3, 1.0);
            BOOST_CHECK_SMALL(basket->remainingAttachmentAmount() - 540.0, 1.0e-9);
            BOOST_CHECK_SMALL(basket->remainingDetachmentAmount() - 1940.0, 1.0e-9);
            basket->setLossModel((all.*model.second)());
            const auto reference = left.basket(540.0 / 1900.0, 1.0);
            reference->setLossModel((left.*model.second)());

            BOOST_CHECK_SMALL(basket->expectedTrancheLoss(all.horizon) - reference->expectedTrancheLoss(all.horizon),
                              1.0e-9);

            // 1980 to 2000, less the 60, starts above the 1900 left, so it can't lose anything.
            const auto beyond = all.basket(0.99, 1.0);
            BOOST_CHECK_SMALL(beyond->remainingAttachmentAmount() - 1920.0, 1.0e-9);
            beyond->setLossModel((all.*model.second)());
            BOOST_CHECK_SMALL(beyond->expectedTrancheLoss(all.horizon), 1.0e-9);
        }
    }
}

BOOST_AUTO_TEST_CASE(testTopTranchePercentileAfterADefault)
{
    BOOST_TEST_MESSAGE("Testing the percentile of a tranche reaching beyond what's left of the basket...");

    using Factory = ext::shared_ptr<DefaultLossModel> (NamesAroundADefault::*)() const;
    const std::vector<std::pair<std::string, Factory>> models = {
        {"LHP", &NamesAroundADefault::lhpModel},
        {"binomial", &NamesAroundADefault::binomialModel},
        {"recursive", &NamesAroundADefault::recursiveModel},
        {"saddle point", &NamesAroundADefault::saddlePointModel}};
    for (const auto& model : models)
    {
        BOOST_TEST_CONTEXT(model.first)
        {
            const NamesAroundADefault all(true, false);
            const NamesAroundADefault left(true, true);
            Settings::instance().evaluationDate() = all.afterTheDefault;

            // 540 to 1940 on the 1900 left loses what 540 to 1900 does, as in testTopTrancheAfterADefault.
            // The saddle point took the percentile as a fraction of the first and returned it of the
            // second (#159).
            const auto basket = all.basket(0.3, 1.0);
            basket->setLossModel((all.*model.second)());
            const auto reference = left.basket(540.0 / 1900.0, 1.0);
            reference->setLossModel((left.*model.second)());
            for (Real level : {0.999, 0.9999})
            {
                BOOST_TEST_CONTEXT("level " << level)
                {
                    BOOST_CHECK_SMALL(
                        basket->percentile(all.horizon, level) - reference->percentile(all.horizon, level), 1.0e-9);
                    BOOST_CHECK_SMALL(basket->expectedShortfall(all.horizon, level) -
                                          reference->expectedShortfall(all.horizon, level),
                                      1.0e-9);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testTrancheWithNoNamesLeft)
{
    BOOST_TEST_MESSAGE("Testing a tranche once every name in its basket has defaulted...");

    struct NoNamesLeft
    {
        Real attachment, detachment, remaining, realized;
    };
    // Each name has cost 60 of its 100, so the basket has lost 1200 of 2000.
    const Real settledLoss = 1200.0;
    const std::vector<NoNamesLeft> tranches = {
        {0.0, 0.1, 0.0, 200.0}, {0.5, 1.0, 800.0, 200.0}, {0.7, 1.0, 600.0, 0.0}};
    const Real tolerance = 1.0e-9;

    const Schedule schedule = MakeSchedule()
                                  .from(Date(1, September, 2006))
                                  .to(Date(1, September, 2011))
                                  .withFrequency(Quarterly)
                                  .withCalendar(TARGET())
                                  .withConvention(Following)
                                  .withRule(DateGeneration::Backward);
    const Handle<YieldTermStructure> discountCurve(
        ext::make_shared<FlatForward>(Date(31, August, 2006), 0.05, Actual360(), Continuous));

    std::vector<ModelAroundADefault> models = modelsAroundADefault();
    models.push_back({"random default", &NamesAroundADefault::randomDefaultModel, false});
    models.push_back({"random loss", &NamesAroundADefault::randomLossModel, false});
    for (const auto& model : baseCorrelationModels())
        models.push_back(model);
    for (const auto& model : models)
    {
        for (const auto& tranche : tranches)
        {
            BOOST_TEST_CONTEXT(model.name << ", tranche " << tranche.attachment << " to " << tranche.detachment)
            {
                const NamesAroundADefault all(true, false, NamesAroundADefault::everyName);
                const Date today = all.afterTheDefault;
                Settings::instance().evaluationDate() = today;

                const auto basket = all.basket(tranche.attachment, tranche.detachment);
                basket->setLossModel((all.*model.factory)());

                BOOST_CHECK_EQUAL(basket->remainingSize(), Size(0));
                BOOST_CHECK_EQUAL(basket->remainingNotional(), 0.0);
                BOOST_CHECK_SMALL(basket->remainingTrancheNotional() - tranche.remaining, tolerance);
                BOOST_CHECK_SMALL(basket->expectedTrancheLoss(all.horizon) - tranche.realized, tolerance);
                BOOST_CHECK_EQUAL(basket->percentile(all.horizon, 0.95), 0.0);
                BOOST_CHECK_EQUAL(basket->expectedShortfall(all.horizon, 0.95), 0.0);
                for (Real fraction : {0.0, 0.25, 0.5, 0.75, 1.0})
                {
                    const Real level = basket->attachmentAmount() +
                                       fraction * (basket->detachmentAmount() - basket->attachmentAmount());
                    BOOST_CHECK_EQUAL(basket->probOverLoss(all.horizon, fraction), level <= settledLoss ? 1.0 : 0.0);
                }

                // The legs run from today (#228), so the first coupon counts from today, and the upfront,
                // paid on its accrual start before today, doesn't count (#227).
                Real annuity = 0.0;
                for (Size i = 1; i < schedule.size(); ++i)
                    if (schedule[i] > today)
                        annuity += Actual360().yearFraction(std::max(schedule[i - 1], today), schedule[i]) *
                                   discountCurve->discount(schedule[i]);
                const Real upfront = 0.0;

                for (bool midPoint : {true, false})
                {
                    ext::shared_ptr<PricingEngine> engine;
                    if (midPoint)
                        engine = ext::make_shared<MidPointCDOEngine>(discountCurve);
                    else
                        engine = ext::make_shared<IntegralCDOEngine>(discountCurve);
                    const auto cdo = ext::make_shared<SyntheticCDO>(basket, Protection::Seller, schedule, 0.02, 0.05,
                                                                    Actual360(), Following);
                    cdo->setPricingEngine(engine);

                    // Each engine discounts a coupon's premium from its payment date. Until #276's fix the integral
                    // engine discounted each step's from the step's end, and the two coupons here longer than three
                    // months take two steps.
                    BOOST_CHECK_SMALL(cdo->remainingNotional() - tranche.remaining, tolerance);
                    BOOST_CHECK_SMALL(cdo->protectionValue(), tolerance);
                    BOOST_CHECK_SMALL(cdo->premiumValue() - tranche.remaining * 0.05 * annuity, tolerance);
                    BOOST_CHECK_SMALL(cdo->NPV() - (tranche.remaining * 0.05 * annuity + upfront), tolerance);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testRandomLossModelsAfterADefault)
{
    BOOST_TEST_MESSAGE("Testing random loss models on what a default leaves of a tranche...");

    using Factory = ext::shared_ptr<DefaultLossModel> (NamesAroundADefault::*)() const;
    const std::vector<std::pair<std::string, Factory>> models = {
        {"random default", &NamesAroundADefault::randomDefaultModel},
        {"random loss", &NamesAroundADefault::randomLossModel}};
    const Real tolerance = 1.0e-9;

    for (const auto& model : models)
    {
        for (bool sameLoss : {true, false})
        {
            for (const auto& tranche : tranchesAfterADefault(sameLoss))
            {
                BOOST_TEST_CONTEXT(model.first << (sameLoss ? ", the same loss on default" : ", different names")
                                               << ", tranche " << tranche.attachment << " to " << tranche.detachment)
                {
                    const NamesAroundADefault all(sameLoss, false);
                    const Date horizon = all.horizon;
                    Settings::instance().evaluationDate() = all.afterTheDefault;

                    const auto basket = all.basket(tranche.attachment, tranche.detachment);
                    basket->setLossModel((all.*model.second)());

                    // Second to default among all twenty is the first among the names left, and
                    // the one gone can't be that.
                    BOOST_CHECK_EQUAL(basket->probsBeingNthEvent(2, horizon)[NamesAroundADefault::defaultedName], 0.0);

                    if (tranche.remainingDetachment <= tranche.remainingAttachment)
                    {
                        BOOST_CHECK_SMALL(basket->expectedTrancheLoss(horizon) - tranche.realized, tolerance);
                        BOOST_CHECK_EQUAL(basket->percentile(horizon, 0.95), 0.0);
                        BOOST_CHECK_EQUAL(basket->expectedShortfall(horizon, 0.95), 0.0);
                        continue;
                    }

                    // The same draws on the same twenty names, with none defaulted and nothing
                    // to lose on the one that did.
                    const NamesAroundADefault noDefault(sameLoss, false, NamesAroundADefault::noName);
                    std::vector<Real> notionals = noDefault.notionals;
                    notionals[NamesAroundADefault::defaultedName] = 0.0;
                    const Real left = std::accumulate(notionals.begin(), notionals.end(), Real(0.0));
                    const auto reference = ext::make_shared<Basket>(noDefault.inception, noDefault.names, notionals,
                                                                    noDefault.pool, tranche.remainingAttachment / left,
                                                                    tranche.remainingDetachment / left);
                    reference->setLossModel((noDefault.*model.second)());

                    BOOST_CHECK_SMALL(basket->expectedTrancheLoss(horizon) - tranche.realized -
                                          reference->expectedTrancheLoss(horizon),
                                      tolerance);
                    BOOST_CHECK_SMALL(basket->percentile(horizon, 0.95) - reference->percentile(horizon, 0.95),
                                      tolerance);
                    BOOST_CHECK_SMALL(basket->expectedShortfall(horizon, 0.95) -
                                          reference->expectedShortfall(horizon, 0.95),
                                      tolerance);

                    const auto distribution = basket->lossDistribution(horizon);
                    const auto expectedDistribution = reference->lossDistribution(horizon);
                    BOOST_REQUIRE_EQUAL(distribution.size(), expectedDistribution.size());
                    auto expectedPoint = expectedDistribution.begin();
                    for (const auto& point : distribution)
                    {
                        BOOST_CHECK_SMALL(point.first - expectedPoint->first, tolerance);
                        BOOST_CHECK_SMALL(point.second - expectedPoint->second, tolerance);
                        ++expectedPoint;
                    }

                    // The split comes as fractions of the level, so a level of 0 would say nothing.
                    const std::vector<Real> split = basket->splitVaRLevel(horizon, 1.0);
                    const std::vector<Real> expected = reference->splitVaRLevel(horizon, 1.0);
                    const std::vector<Size>& live = basket->liveList();
                    BOOST_REQUIRE_EQUAL(split.size(), live.size());
                    for (Size i = 0; i < live.size(); ++i)
                        BOOST_CHECK_SMALL(split[i] - expected[live[i]], tolerance);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testRandomModelsNthDefaultOnTheSameDay)
{
    BOOST_TEST_MESSAGE("Testing the random models' nth default where names default on the same day...");

    // Before #162 a path's defaults were kept in a map keyed by the day, so a second name
    // defaulting on a day was dropped and every later default moved up a place. At a
    // correlation of 0.9 the twenty names often default together: on RandomDefaultLM's paths
    // the probabilities of each being the 20th to default added up to 0.0057, where twenty
    // defaults have a probability of 0.0102. Every path with n defaults or more now counts once
    // across the names, in equal shares where the nth falls on a day with others.
    const NamesAroundADefault all(true, false, NamesAroundADefault::noName);
    Settings::instance().evaluationDate() = all.afterTheDefault;
    const Size names = NamesAroundADefault::poolSize;
    const std::vector<std::vector<Real>> weights(names, std::vector<Real>(1, std::sqrt(0.9)));
    const std::vector<std::vector<Real>> doubled(2 * names, std::vector<Real>(1, std::sqrt(0.9)));
    const std::vector<std::pair<std::string, ext::shared_ptr<DefaultLossModel>>> models = {
        {"random default", ext::make_shared<RandomDefaultLM<GaussianCopulaPolicy>>(
                               ext::make_shared<GaussianConstantLossLM>(weights, all.recoveries,
                                                                        LatentModelIntegrationType::GaussianQuadrature,
                                                                        GaussianCopulaPolicy::initTraits()),
                               20000)},
        {"random loss", ext::make_shared<RandomLossLM<GaussianCopulaPolicy>>(
                            ext::make_shared<GaussianSpotLossLM>(doubled, all.recoveries, 2.2,
                                                                 LatentModelIntegrationType::GaussianQuadrature,
                                                                 GaussianCopulaPolicy::initTraits()),
                            20000, 1.0e-6, 2863311530UL)}};

    for (const auto& model : models)
    {
        const auto basket = all.basket(0.0, 0.1);
        basket->setLossModel(model.second);
        for (Size n : {2, 5, 12, 20})
        {
            BOOST_TEST_CONTEXT(model.first << ", n = " << n)
            {
                const std::vector<Probability> nth = basket->probsBeingNthEvent(n, all.horizon);
                BOOST_CHECK_SMALL(std::accumulate(nth.begin(), nth.end(), Real(0.0)) -
                                      basket->probAtLeastNEvents(n, all.horizon),
                                  1.0e-12);
            }
        }
    }
}

// Names of 100 at the given hazard rates and recoveries, with a random default model at a correlation
// so close to 1 that, on its paths up to Sep 1, 2011, names with the same hazard rate default on the
// same day or not at all.
ext::shared_ptr<Basket> basketDefaultingTogether(const std::vector<Real>& hazards,
                                                 const std::vector<Real>& recoveries,
                                                 Real attachment,
                                                 Real detachment)
{
    const Date today = Settings::instance().evaluationDate();
    const NorthAmericaCorpDefaultKey key(EURCurrency(), SeniorSec, Period(), 1.);
    auto pool = ext::make_shared<Pool>();
    std::vector<std::string> names;
    for (Real hazard : hazards)
    {
        names.push_back("name-" + std::to_string(names.size()));
        std::vector<std::pair<DefaultProbKey, Handle<DefaultProbabilityTermStructure>>> curves;
        curves.emplace_back(key, Handle<DefaultProbabilityTermStructure>(ext::make_shared<FlatHazardRate>(
                                     today, makeQuoteHandle(hazard), ActualActual(ActualActual::ISDA))));
        pool->add(names.back(), Issuer(curves, DefaultEventSet()), key);
    }
    const Real notional = 100.0 * Real(hazards.size());
    auto basket = ext::make_shared<Basket>(today, names, std::vector<Real>(hazards.size(), 100.0), pool,
                                           attachment / notional, detachment / notional);
    basket->setLossModel(ext::make_shared<RandomDefaultLM<GaussianCopulaPolicy>>(
        ext::make_shared<GaussianConstantLossLM>(makeQuoteHandle(1.0 - 1.0e-15), recoveries,
                                                 LatentModelIntegrationType::GaussianQuadrature, hazards.size(),
                                                 GaussianCopulaPolicy::initTraits()),
        2000));
    return basket;
}

BOOST_AUTO_TEST_CASE(testRandomDefaultModelSplitOnTheSameDay)
{
    BOOST_TEST_MESSAGE("Testing the random default model's split of a tranche's loss among names defaulting on the "
                       "same day...");

    // Before #209 a path's defaults were sorted by the day alone, and whichever of a day's names
    // std::sort put first took the loss up to the detachment, or from the attachment. Each now takes
    // what it adds to the tranche's loss averaged over the orders of the day's defaults. Names of 100
    // at recoveries of 20 %, 40 % and 60 % lose 80, 60 and 40. Up to a detachment of 100, in the
    // order 80, 60, 40 the first two take 80 and 20; over the six orders, 43 1/3, 33 1/3 and 23 1/3.
    // Every path whose tranche loss is over the level has all three default on one day, so the split
    // of the level is that, in proportion.
    Settings::instance().evaluationDate() = Date(1, November, 2006);
    const Date horizon(1, September, 2011);
    const Real level = 50.0;
    const Real tolerance = 1.0e-10;
    const std::vector<Real> recoveries = {0.2, 0.4, 0.6};

    struct Case
    {
        std::string what;
        Real attachment, detachment;
        std::vector<Real> shares;
    };
    const std::vector<Case> cases = {{"the detachment among their losses", 0.0, 100.0, {130.0, 100.0, 70.0}},
                                     {"the attachment among their losses", 100.0, 200.0, {110.0, 80.0, 50.0}},
                                     {"both among their losses", 50.0, 150.0, {155.0, 95.0, 50.0}}};
    for (const Case& c : cases)
    {
        BOOST_TEST_CONTEXT(c.what)
        {
            const auto basket =
                basketDefaultingTogether(std::vector<Real>(3, 0.05), recoveries, c.attachment, c.detachment);
            const std::vector<Real> split = basket->splitVaRLevel(horizon, level);
            const Real total = std::accumulate(c.shares.begin(), c.shares.end(), Real(0.0));
            BOOST_REQUIRE_EQUAL(split.size(), c.shares.size());
            for (Size i = 0; i < split.size(); ++i)
                BOOST_CHECK_SMALL(split[i] - level * c.shares[i] / total, tolerance);
        }
    }

    // At hazard rates of 30 %, 10 % and 3 % each name defaults on a day of its own, in that order, and
    // takes what it adds: losing 50, 80 and 60 up to a detachment of 100, the first two take 50 each
    // on every path whose tranche loss is over the level.
    BOOST_TEST_CONTEXT("names alone on their days")
    {
        const auto basket = basketDefaultingTogether({0.3, 0.1, 0.03}, {0.5, 0.2, 0.4}, 0.0, 100.0);
        const std::vector<Real> split = basket->splitVaRLevel(horizon, level);
        const std::vector<Real> expected = {level / 2.0, level / 2.0, 0.0};
        BOOST_REQUIRE_EQUAL(split.size(), expected.size());
        for (Size i = 0; i < split.size(); ++i)
            BOOST_CHECK_SMALL(split[i] - expected[i], tolerance);
    }

    // Two names at 30 % lose 50 each on a day before the three, so the three's day starts from the
    // attachment of 100. The two take nothing, and the three the same as from 0 to a detachment of 100.
    BOOST_TEST_CONTEXT("the three defaulting after two others")
    {
        const auto basket =
            basketDefaultingTogether({0.3, 0.3, 0.03, 0.03, 0.03}, {0.5, 0.5, 0.2, 0.4, 0.6}, 100.0, 200.0);
        const std::vector<Real> split = basket->splitVaRLevel(horizon, level);
        const std::vector<Real> expected = {0.0, 0.0, level * 130.0 / 300.0, level * 100.0 / 300.0,
                                            level * 70.0 / 300.0};
        BOOST_REQUIRE_EQUAL(split.size(), expected.size());
        for (Size i = 0; i < split.size(); ++i)
            BOOST_CHECK_SMALL(split[i] - expected[i], tolerance);
    }
}

BOOST_AUTO_TEST_CASE(testSameDayTrancheLosses)
{
    BOOST_TEST_MESSAGE("Testing the shares of a tranche's loss among names defaulting on the same day...");

    const Real tolerance = 1.0e-12;
    std::vector<Real> shares;

    // Up to detachment 30, below every loss, the first name in each order takes all 30. Each is first
    // in as many orders, so they share equally, though one loses 80 and the others 60, up to
    // detail::maxSameDayNamesToAverage names. Past that the names share in proportion to their losses.
    for (Size names : {detail::maxSameDayNamesToAverage, detail::maxSameDayNamesToAverage + 1})
    {
        BOOST_TEST_CONTEXT(names << " names")
        {
            std::vector<Real> losses(names, 60.0);
            losses[0] = 80.0;
            detail::sameDayTrancheLosses(0.0, losses, 0.0, 30.0, shares);
            const Real total = 80.0 + 60.0 * Real(names - 1);
            for (Size i = 0; i < names; ++i)
            {
                const Real expected =
                    names <= detail::maxSameDayNamesToAverage ? 30.0 / Real(names) : 30.0 * losses[i] / total;
                BOOST_CHECK_SMALL(shares[i] - expected, tolerance);
            }
        }
    }

    // A name with no loss takes nothing, and leaves the others theirs: 80, 60 and 40 from 0 to 100,
    // as in testRandomDefaultModelSplitOnTheSameDay. Nor does it count among the names.
    BOOST_TEST_CONTEXT("a name with no loss")
    {
        detail::sameDayTrancheLosses(0.0, {80.0, 0.0, 60.0, 40.0}, 0.0, 100.0, shares);
        const std::vector<Real> expected = {130.0 / 3.0, 0.0, 100.0 / 3.0, 70.0 / 3.0};
        for (Size i = 0; i < expected.size(); ++i)
            BOOST_CHECK_SMALL(shares[i] - expected[i], tolerance);

        std::vector<Real> losses(detail::maxSameDayNamesToAverage, 60.0);
        losses[0] = 80.0;
        losses.push_back(0.0);
        detail::sameDayTrancheLosses(0.0, losses, 0.0, 30.0, shares);
        for (Size i = 0; i < detail::maxSameDayNamesToAverage; ++i)
            BOOST_CHECK_SMALL(shares[i] - 30.0 / Real(detail::maxSameDayNamesToAverage), tolerance);
        BOOST_CHECK_EQUAL(shares.back(), 0.0);
    }

    // Where the day's losses cross neither the attachment nor the detachment, each name's loss is in
    // full in the tranche, or none of it is.
    BOOST_TEST_CONTEXT("within the tranche")
    {
        detail::sameDayTrancheLosses(120.0, {80.0, 60.0, 40.0}, 100.0, 400.0, shares);
        const std::vector<Real> expected = {80.0, 60.0, 40.0};
        for (Size i = 0; i < expected.size(); ++i)
            BOOST_CHECK_SMALL(shares[i] - expected[i], tolerance);
        detail::sameDayTrancheLosses(400.0, {80.0, 60.0, 40.0}, 100.0, 400.0, shares);
        for (Real share : shares)
            BOOST_CHECK_EQUAL(share, 0.0);
    }
}

// Names of 100 on flat hazard rates from their own curves' dates, at recoveries of 40 %, for the random models' days
// and records (#232, #244-#247). Each name's default, and its recovery under RandomLossLM, takes one factor of
// sqrt(0.05 + 0.04 (i % 8)), as NamesAroundADefault's do, and ConstantLossModel on the same factors gives the
// probabilities the random models' paths should show. Given noHazardFrom, each name whose curve's date is later is on
// a curve from that date instead, with no hazard up to its own date and the same hazard after it (#331).
struct NamesOnCurves
{
    ext::shared_ptr<Pool> pool = ext::make_shared<Pool>();
    std::vector<std::string> names;
    std::vector<Handle<DefaultProbabilityTermStructure>> curves;
    std::vector<std::vector<Real>> factors;

    NamesOnCurves(const std::vector<Date>& curveDates, Real hazard, const Date& noHazardFrom = Date())
    {
        const NorthAmericaCorpDefaultKey curveKey(EURCurrency(), SeniorSec, Period(0, Weeks), 10.);
        const NorthAmericaCorpDefaultKey poolKey(EURCurrency(), SeniorSec, Period(), 1.);
        for (const Date& curveDate : curveDates)
        {
            const Size i = names.size();
            names.push_back("issuer-" + std::to_string(i));
            factors.emplace_back(1, std::sqrt(0.05 + 0.04 * Real(i % 8)));
            if (noHazardFrom != Date() && curveDate > noHazardFrom)
                curves.emplace_back(ext::make_shared<InterpolatedHazardRateCurve<BackwardFlat>>(
                    std::vector<Date>{noHazardFrom, curveDate, Date(1, September, 2012)},
                    std::vector<Rate>{0.0, 0.0, hazard}, ActualActual(ActualActual::ISDA)));
            else
                curves.emplace_back(ext::make_shared<FlatHazardRate>(curveDate, makeQuoteHandle(hazard),
                                                                     ActualActual(ActualActual::ISDA)));
            std::vector<std::pair<DefaultProbKey, Handle<DefaultProbabilityTermStructure>>> probabilities;
            probabilities.emplace_back(curveKey, curves.back());
            pool->add(names.back(), Issuer(probabilities, DefaultEventSet()), poolKey);
        }
    }

    ext::shared_ptr<Basket> basket(const Date& inception,
                                   const ext::shared_ptr<DefaultLossModel>& model = nullptr,
                                   Real attachment = 0.0,
                                   Real detachment = 1.0) const
    {
        auto basket = ext::make_shared<Basket>(inception, names, std::vector<Real>(names.size(), 100.0), pool,
                                               attachment, detachment);
        if (model)
            basket->setLossModel(model);
        return basket;
    }

    ext::shared_ptr<ConstantLossModel<GaussianCopulaPolicy>> latentModel() const
    {
        return ext::make_shared<ConstantLossModel<GaussianCopulaPolicy>>(factors, std::vector<Real>(names.size(), 0.4),
                                                                         LatentModelIntegrationType::GaussianQuadrature,
                                                                         GaussianCopulaPolicy::initTraits());
    }

    ext::shared_ptr<DefaultLossModel> randomDefaultModel(Size paths) const
    {
        return ext::make_shared<RandomDefaultLM<GaussianCopulaPolicy>>(latentModel(), paths);
    }

    ext::shared_ptr<GaussianSpotLossLM> spotLossModel(Real recovery = 0.4) const
    {
        std::vector<std::vector<Real>> doubled(factors);
        doubled.insert(doubled.end(), factors.begin(), factors.end());
        return ext::make_shared<GaussianSpotLossLM>(doubled, std::vector<Real>(names.size(), recovery), 2.2,
                                                    LatentModelIntegrationType::GaussianQuadrature,
                                                    GaussianCopulaPolicy::initTraits());
    }

    ext::shared_ptr<DefaultLossModel> randomLossModel(Size paths, Real recovery = 0.4) const
    {
        return ext::make_shared<RandomLossLM<GaussianCopulaPolicy>>(spotLossModel(recovery), paths);
    }

    // RandomDefaultLM's and RandomLossLM's baskets, both on that many paths
    std::vector<std::pair<std::string, ext::shared_ptr<Basket>>> randomModels(const Date& inception, Size paths) const
    {
        return {{"random default", basket(inception, randomDefaultModel(paths))},
                {"random loss", basket(inception, randomLossModel(paths))}};
    }
};

// A probability on the paths, within three binomial standard errors of the expected one.
void checkOnPaths(Probability onPaths, Probability expected, Size paths)
{
    BOOST_CHECK_SMALL(onPaths - expected, 3.0 * std::sqrt(expected * (1.0 - expected) / Real(paths)));
}

BOOST_AUTO_TEST_CASE(testRandomModelsOnTheirFirstDays)
{
    BOOST_TEST_MESSAGE("Testing the random models' defaults over their first days...");

    // A path's default falls on the day k after its curve's date with P(k) <= p < P(k + 1), where P(k) is the
    // probability of a default within k days and p the path's draw. Before #247 Brent's solver looked for P(t) = p
    // on P read at whole days, a step function, and recorded about half of each day's defaults on the next: at a
    // hazard rate of 1 on 20,000 paths, both models gave a probability of 0.0107 of a default within a day, against
    // ConstantLossModel's 0.0210, 10.2 standard errors low, and within two days 6.4 low. They now find k itself.
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const Size paths = 20000;
    const NamesOnCurves names(std::vector<Date>(8, today), 1.0);
    const auto latent = names.basket(today, names.latentModel());
    for (const auto& [model, random] : names.randomModels(today, paths))
    {
        for (Integer days : {1, 2, 7, 30})
        {
            BOOST_TEST_CONTEXT(model << ", " << days << " days on")
            {
                checkOnPaths(random->probAtLeastNEvents(1, today + days), latent->probAtLeastNEvents(1, today + days),
                             paths);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testRandomModelsOnCurvesOfTwoDates)
{
    BOOST_TEST_MESSAGE("Testing the random models on default curves of two dates...");

    // The paths count each default's day from its curve's date, and ConstantLossModel counts the probability of a
    // default by a date from it too. Before #232 the statistics read the paths' days as from today: on curves of
    // September 30th and October 15th, with today November 1st, they gave no default by today, where
    // ConstantLossModel gives 0.0954, and 0.114 by December 1st against 0.192. They now read them from the earliest
    // curve date, with each name's offset from it; without the offsets they'd be 6.4 to 11.9 standard errors high.
    const Date today(1, November, 2006);
    Settings::instance().evaluationDate() = today;
    const Size paths = 20000;
    std::vector<Date> curveDates(4, Date(30, September, 2006));
    curveDates.insert(curveDates.end(), 4, Date(15, October, 2006));
    const NamesOnCurves names(curveDates, 0.2);
    const auto latent = names.basket(curveDates.front(), names.latentModel());
    for (const auto& [model, random] : names.randomModels(curveDates.front(), paths))
    {
        for (const Date& d : {today, today + 30})
        {
            for (Size n : {1, 2})
            {
                BOOST_TEST_CONTEXT(model << ", at " << d << ", n = " << n)
                {
                    checkOnPaths(random->probAtLeastNEvents(n, d), latent->probAtLeastNEvents(n, d), paths);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testRandomModelsAsTodayMoves)
{
    BOOST_TEST_MESSAGE("Testing the random models' statistics as today moves...");

    // With no default between, moving today on from the curves' date leaves what the names can lose by a later date
    // as it was, and so every statistic there, on the same paths. Before #232 the statistics read the paths' days,
    // counted from the curves' date, as from today: a month on, 31 of RandomDefaultLM's 42 values here moved, by up
    // to 60, and 33 of RandomLossLM's.
    // RandomLossLM's paths reach 4050 days after today, so 4112 days after the curves' date two months on: before
    // #244 a default after its 4095th day there wrapped round to an early one, and 28 of its values moved.
    const Date curveDate(31, August, 2006);
    const NamesOnCurves names(std::vector<Date>(8, curveDate), 0.05);
    const std::vector<Date> dates = {Date(1, December, 2006), Date(1, March, 2007), Date(1, September, 2011)};
    for (Integer daysOn : {31, 62})
    {
        for (bool loss : {false, true})
        {
            BOOST_TEST_CONTEXT((loss ? "random loss" : "random default") << ", today " << daysOn << " days on")
            {
                std::vector<Real> values[2];
                for (Integer k : {0, 1})
                {
                    Settings::instance().evaluationDate() = curveDate + k * daysOn;
                    const auto basket =
                        names.basket(curveDate, loss ? names.randomLossModel(2000) : names.randomDefaultModel(2000));
                    for (const Date& d : dates)
                    {
                        values[k].push_back(basket->probAtLeastNEvents(1, d));
                        values[k].push_back(basket->probAtLeastNEvents(3, d));
                        values[k].push_back(basket->expectedTrancheLoss(d));
                        values[k].push_back(basket->percentile(d, 0.99));
                        values[k].push_back(basket->expectedShortfall(d, 0.99));
                        const std::vector<Probability> second = basket->probsBeingNthEvent(2, d);
                        values[k].insert(values[k].end(), second.begin(), second.end());
                        values[k].push_back(basket->defaultCorrelation(d, 0, 7));
                    }
                }
                BOOST_REQUIRE_EQUAL(values[0].size(), values[1].size());
                for (Size i = 0; i < values[0].size(); ++i)
                    BOOST_CHECK_EQUAL(values[0][i], values[1][i]);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testRandomModelsOnCurvesFromAfterToday)
{
    BOOST_TEST_MESSAGE("Testing the random models on default curves starting after today...");

    // On curves from two days after today, no name defaults on or before then. Before #232 the statistics read the
    // paths' days as from today, so the curves' first day's defaults came by tomorrow: RandomDefaultLM gave a
    // probability of 0.0038 of a default by then, and 0.0083 by the curves' date. Both models now give none by
    // that date, and ConstantLossModel's probabilities after it.
    const Date today(31, August, 2006), curveDate = today + 2;
    Settings::instance().evaluationDate() = today;
    const Size paths = 20000;
    const NamesOnCurves names(std::vector<Date>(8, curveDate), 0.2);
    const auto latent = names.basket(today, names.latentModel());
    for (const auto& [model, random] : names.randomModels(today, paths))
    {
        for (const Date& d : {today + 1, curveDate})
        {
            BOOST_TEST_CONTEXT(model << ", at " << d)
            {
                BOOST_CHECK_EQUAL(random->probAtLeastNEvents(1, d), 0.0);
                BOOST_CHECK_EQUAL(random->expectedTrancheLoss(d), 0.0);
            }
        }
        BOOST_TEST_CONTEXT(model << ", a week after the curves' date")
        {
            checkOnPaths(random->probAtLeastNEvents(1, curveDate + 7), latent->probAtLeastNEvents(1, curveDate + 7),
                         paths);
        }
    }
}

BOOST_AUTO_TEST_CASE(testRandomModelsRefuseWhatTheirRecordsCannotHold)
{
    BOOST_TEST_MESSAGE("Testing that the random models refuse what their records of a default can't hold...");

    // RandomLossLM records a default's name in 11 bits and its day in 13, counted from the earliest reference date of
    // the default curves of the names left, and its paths reach 4050 days after today. RandomDefaultLM takes 16
    // bits for each. Before #244 RandomLossLM took 12 for each, unchecked, so a day past the 4095th wrapped round to
    // an early one. Each model now refuses, as it simulates, a basket whose names or days it can't record.
    const Date today(1, November, 2006);
    Settings::instance().evaluationDate() = today;
    for (Size n : {2048, 2049})
    {
        BOOST_TEST_CONTEXT(n << " names")
        {
            const NamesOnCurves names(std::vector<Date>(n, today), 0.01);
            const auto basket = names.basket(today, names.randomLossModel(10));
            if (n == 2048)
                BOOST_CHECK_NO_THROW(basket->expectedTrancheLoss(today + 365));
            else
                BOOST_CHECK_EXCEPTION(basket->expectedTrancheLoss(today + 365), Error,
                                      ExpectedErrorMessage("RandomLossLM records up to 2048 names, not 2049"));
        }
    }
    for (Integer age : {4141, 4142})
    {
        BOOST_TEST_CONTEXT("curves " << age << " days before today")
        {
            const NamesOnCurves names(std::vector<Date>(8, today - age), 0.01);
            BOOST_CHECK_NO_THROW(
                names.basket(today - age, names.randomDefaultModel(10))->expectedTrancheLoss(today + 365));
            const auto basket = names.basket(today - age, names.randomLossModel(10));
            if (age == 4141)
                BOOST_CHECK_NO_THROW(basket->expectedTrancheLoss(today + 365));
            else
                BOOST_CHECK_EXCEPTION(basket->expectedTrancheLoss(today + 365), Error,
                                      ExpectedErrorMessage("RandomLossLM records a default's day in 13 bits"));
        }
    }
    // RandomDefaultLM's days reach 65535 days after the earliest curve date, so curves up to 61485 days old.
    const Date farOff(1, January, 2180);
    Settings::instance().evaluationDate() = farOff;
    for (Integer age : {61485, 61486})
    {
        BOOST_TEST_CONTEXT("today " << farOff << ", curves " << age << " days before")
        {
            const NamesOnCurves names(std::vector<Date>(8, farOff - age), 0.01);
            const auto basket = names.basket(farOff - age, names.randomDefaultModel(10));
            if (age == 61485)
                BOOST_CHECK_NO_THROW(basket->expectedTrancheLoss(farOff + 365));
            else
                BOOST_CHECK_EXCEPTION(basket->expectedTrancheLoss(farOff + 365), Error,
                                      ExpectedErrorMessage("RandomDefaultLM records a default's day in 16 bits"));
        }
    }
}

BOOST_AUTO_TEST_CASE(testRandomLossModelRecordOfADefault)
{
    BOOST_TEST_MESSAGE("Testing the random loss model's record of a default...");

    // A default's name, day and recovery share 32 bits, 11, 13 and 8 of them. Before #244 the day took 12, and the
    // 8191st day came back as the 4095th. The recovery is kept to the nearest 1/256, at most 255/256: before #245 one
    // above 255.5/256 overflowed its 8 bits and came back as 0, a total loss.
    using Event = simEvent<RandomLossLM<GaussianCopulaPolicy>>;
    BOOST_CHECK_EQUAL(sizeof(Event), 4U);
    const Event last(2047, 8191, 0.5);
    BOOST_CHECK_EQUAL(unsigned(last.nameIdx), 2047U);
    BOOST_CHECK_EQUAL(unsigned(last.dayFromRef), 8191U);
    BOOST_CHECK_EQUAL(last.recovery(), 0.5);
    for (Real recovery : {0.4, 0.998, 0.999, 1.0})
    {
        BOOST_TEST_CONTEXT("recovery " << recovery)
        {
            BOOST_CHECK_EQUAL(Event(0, 0, recovery).recovery(), std::min(std::round(256.0 * recovery), 255.0) / 256.0);
        }
    }
}

BOOST_AUTO_TEST_CASE(testRandomLossModelRecoveriesAtTheirDefaults)
{
    BOOST_TEST_MESSAGE("Testing the random loss model's recoveries at their defaults...");

    // A default's recovery is the spot recovery model's at the default's own probability, which the path draws.
    // Before #246 the model read that probability on the curve at the default's day, at its start, so a default on
    // the curve's first day had none, and a recovery of 0. At a hazard rate of 3 on 20,000 paths the first day's
    // defaults lost 6.555, 67 % more than the 3.929 their probabilities give at recoveries of 40 %. At recoveries of
    // 98 % such a default lost 50 times its share, and a year's defaults at hazard rates of 20 % lost 14 % more than
    // their probabilities give.
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const Size paths = 20000;
    struct Case
    {
        Real hazard, recovery;
        Date d;
    };
    for (const Case& c : {Case{3.0, 0.4, today + 1}, Case{0.2, 0.98, today + 365}})
    {
        BOOST_TEST_CONTEXT("hazard rate " << c.hazard << ", recoveries " << c.recovery << ", at " << c.d)
        {
            const NamesOnCurves names(std::vector<Date>(8, today), c.hazard);
            const auto random = names.basket(today, names.randomLossModel(paths, c.recovery));
            Real expected = 0.0;
            for (const auto& curve : names.curves)
                expected += 100.0 * curve->defaultProbability(c.d, true) * (1.0 - c.recovery);
            BOOST_CHECK_SMALL(random->expectedTrancheLoss(c.d) / expected - 1.0, 0.05);
        }
    }
}

BOOST_AUTO_TEST_CASE(testSpotRecoveryAtADate)
{
    BOOST_TEST_MESSAGE("Testing the spot recovery model's recovery at a date...");

    // conditionalRecovery reads a default's probability on its curve at a date. At the curve's own date no default
    // has one, and before #246 it returned a recovery of 0 there, which isn't the formula's limit; it now refuses
    // the date. After it, it's conditionalRecoveryAtDefault at the latent value of that probability, as RandomLossLM
    // takes it from its path.
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const NamesOnCurves names(std::vector<Date>(8, today), 0.2);
    const auto spot = names.spotLossModel();
    spot->resetBasket(names.basket(today));
    for (Size i : {0, 7})
    {
        for (Real y : {-1.0, 0.0, 1.0})
        {
            BOOST_TEST_CONTEXT("name " << i << ", latent value " << y)
            {
                BOOST_CHECK_EXCEPTION(spot->conditionalRecovery(y, i, today), Error,
                                      ExpectedErrorMessage("so no recovery from one"));
                const Probability p = names.curves[i]->defaultProbability(today + 1, true);
                BOOST_CHECK_EQUAL(spot->conditionalRecovery(y, i, today + 1),
                                  spot->conditionalRecoveryAtDefault(y, i, spot->inverseCumulativeY(p, i)));
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSpotRecoveryMeanGivenADefault)
{
    BOOST_TEST_MESSAGE("Testing the spot recovery model's mean recovery given a default...");

    // Li's spot recovery (eq. 42) keeps a name's mean recovery given a default at its expected recovery Rbar,
    // whatever the default's latent value x, on the Gaussian copula: given X = x, the recovery variable Y is normal
    // with mean rho x and variance 1 - rho^2, rho being the correlation of X and Y, the sum over the factors of the
    // two loadings' products. That keeps the single-name loss p (1 - Rbar) on RandomLossLM's paths. Before #253 the
    // model took sqrt(sum_k bd_k^2 bl_k^2) for rho, the correlation only with one factor whose loadings have one
    // sign: given a default at x = -3, the mean came out at 0.357 on two factors at 0.15 each, 0.449 on the loadings
    // that differ, and 0.600 on loadings of opposite signs. InverseCumulativeNormal is good to about 1e-9, which sets
    // the tolerance; the rule's own error is below 1e-15 here.
    struct Case
    {
        const char* description;
        std::vector<Real> defaultLoadings, recoveryLoadings;
    };
    const std::vector<Case> cases = {
        {"one factor", {std::sqrt(0.3)}, {std::sqrt(0.3)}},
        {"two factors", {std::sqrt(0.15), std::sqrt(0.15)}, {std::sqrt(0.15), std::sqrt(0.15)}},
        {"two factors, loadings that differ", {0.5, 0.2}, {0.3, -0.4}},
        {"one factor, loadings of opposite signs", {0.5}, {-0.4}}};
    const Real recovery = 0.4;
    const GaussHermiteIntegration hermite(64);
    for (const auto& c : cases)
    {
        const GaussianSpotLossLM model({c.defaultLoadings, c.recoveryLoadings}, {recovery}, 2.2,
                                       LatentModelIntegrationType::GaussianQuadrature,
                                       GaussianCopulaPolicy::initTraits());
        const Real rho = std::inner_product(c.defaultLoadings.begin(), c.defaultLoadings.end(),
                                            c.recoveryLoadings.begin(), Real(0.0));
        for (Real x : {-3.0, -1.5, 0.0, 1.0})
        {
            BOOST_TEST_CONTEXT(c.description << ", a default at a latent value of " << x)
            {
                // the recovery's mean over Y = rho x + sqrt(1 - rho^2) Z, Z standard normal, Z = sqrt(2) t; the
                // rule integrates f over the line, from nodes and weights for exp(-t^2)
                const Real mean = hermite(
                                      [&](Real t)
                                      {
                                          return model.conditionalRecoveryAtDefault(
                                                     rho * x + std::sqrt(1.0 - rho * rho) * M_SQRT2 * t, 0, x) *
                                                 std::exp(-t * t);
                                      }) /
                                  M_SQRTPI;
                BOOST_CHECK_SMALL(mean - recovery, 1.0e-9);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSpotRecoveryExpectedGivenTheFactors)
{
    BOOST_TEST_MESSAGE("Testing the spot recovery model's expected recovery given the factors...");

    // expCondRecoveryInvPinvRR(x, invRR, i, m) is the expected spot recovery of a default at the latent value x,
    // given the factors m (Li's eq. 44): the mean of conditionalRecoveryAtDefault over the recovery variable Y,
    // which given m is normal with mean bl . m and variance 1 - bl . bl, and independent of the default variable.
    // Before #254 its mean came from the default variable's loadings, bd . m; with bd^2 = 0.3 and bl^2 = 0.1, at x =
    // -2 and m = 2, the member gave 0.639 where the mean is 0.563, and it was off in all eight points at m = 2 or -2
    // where the loadings differ. They're the same in the first case, which passed before too, as did m = 0.
    struct Case
    {
        const char* description;
        std::vector<Real> defaultLoadings, recoveryLoadings;
    };
    const std::vector<Case> cases = {{"one factor, the same loadings", {std::sqrt(0.3)}, {std::sqrt(0.3)}},
                                     {"one factor, loadings that differ", {std::sqrt(0.3)}, {std::sqrt(0.1)}},
                                     {"two factors, loadings that differ", {0.5, 0.2}, {0.3, -0.4}}};
    const Real recovery = 0.4;
    const GaussHermiteIntegration hermite(64);
    for (const auto& c : cases)
    {
        const GaussianSpotLossLM model({c.defaultLoadings, c.recoveryLoadings}, {recovery}, 2.2,
                                       LatentModelIntegrationType::GaussianQuadrature,
                                       GaussianCopulaPolicy::initTraits());
        const Real invRR = model.inverseCumulativeY(recovery, 1);
        const Real spread = std::sqrt(1.0 - std::inner_product(c.recoveryLoadings.begin(), c.recoveryLoadings.end(),
                                                               c.recoveryLoadings.begin(), Real(0.0)));
        for (Real m : {-2.0, 0.0, 2.0})
        {
            const std::vector<Real> factors(c.defaultLoadings.size(), m);
            const Real mean =
                std::inner_product(c.recoveryLoadings.begin(), c.recoveryLoadings.end(), factors.begin(), Real(0.0));
            for (Real x : {-2.0, 0.0})
            {
                BOOST_TEST_CONTEXT(c.description << ", factors at " << m << ", a default at " << x)
                {
                    // the rule integrates f over the line, from nodes and weights for exp(-t^2)
                    const Real expected =
                        hermite(
                            [&](Real t)
                            {
                                return model.conditionalRecoveryAtDefault(mean + spread * M_SQRT2 * t, 0, x) *
                                       std::exp(-t * t);
                            }) /
                        M_SQRTPI;
                    BOOST_CHECK_SMALL(model.expCondRecoveryInvPinvRR(x, invRR, 0, factors) - expected, 1.0e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSpotRecoveryExpectedLoss)
{
    BOOST_TEST_MESSAGE("Testing the spot recovery model's expected loss...");

    /* Given the factors m, a default by the date at the latent value x <= invP loses 1 - E[R | X = x, m] (#248). X and
       Y are independent given m, so that's the paths' recovery averaged over Y given m, and the loss is its integral
       over X given m below invP. The default and recovery variables' loadings differ. */
    const Real recovery = 0.4;
    const GaussHermiteIntegration hermite(64);
    const GaussLegendreIntegration legendre(200);
    const NormalDistribution phi;
    const auto norm2 = [](const std::vector<Real>& b)
    { return std::inner_product(b.begin(), b.end(), b.begin(), Real(0.0)); };
    struct Case
    {
        const char* description;
        std::vector<Real> defaultLoadings, recoveryLoadings;
    };
    const std::vector<Case> cases = {
        {"one factor, loadings that differ", {std::sqrt(0.3)}, {std::sqrt(0.1)}},
        {"one factor, loadings of opposite signs", {std::sqrt(0.3)}, {-std::sqrt(0.2)}},
        {"one factor, a small idiosyncratic default part", {std::sqrt(0.99)}, {std::sqrt(0.5)}},
        {"two factors, loadings that differ", {0.5, 0.2}, {0.3, -0.4}}};
    for (const auto& c : cases)
    {
        const GaussianSpotLossLM model({c.defaultLoadings, c.recoveryLoadings}, {recovery}, 2.2,
                                       LatentModelIntegrationType::GaussianQuadrature,
                                       GaussianCopulaPolicy::initTraits());
        const Real invRR = model.inverseCumulativeY(recovery, 1);
        const Real defaultSpread = std::sqrt(1.0 - norm2(c.defaultLoadings));
        const Real recoverySpread = std::sqrt(1.0 - norm2(c.recoveryLoadings));
        for (Real m : {-2.0, 0.0, 2.0})
        {
            const std::vector<Real> factors(c.defaultLoadings.size(), m);
            const Real defaultMean =
                std::inner_product(c.defaultLoadings.begin(), c.defaultLoadings.end(), factors.begin(), Real(0.0));
            const Real recoveryMean =
                std::inner_product(c.recoveryLoadings.begin(), c.recoveryLoadings.end(), factors.begin(), Real(0.0));
            // 1 - E[R | X = x, m]; the rule integrates f over the line, from nodes and weights for exp(-t^2)
            const auto lossAt = [&](Real x)
            {
                return 1.0 - hermite(
                                 [&](Real t)
                                 {
                                     return model.conditionalRecoveryAtDefault(
                                                recoveryMean + recoverySpread * M_SQRT2 * t, 0, x) *
                                            std::exp(-t * t);
                                 }) /
                                 M_SQRTPI;
            };
            for (Probability p : {0.001, 0.05, 0.3})
            {
                BOOST_TEST_CONTEXT(c.description << ", factors at " << m << ", default probability " << p)
                {
                    const Real invP = model.inverseCumulativeY(p, 0);
                    // over x <= invP against X's density given m, from where that's negligible
                    const Real from = std::min(defaultMean - 12.0 * defaultSpread, invP - 1.0);
                    const Real expected =
                        legendre(
                            [&](Real u)
                            {
                                const Real x = from + (invP - from) * (u + 1.0) / 2.0;
                                return lossAt(x) * phi((x - defaultMean) / defaultSpread) / defaultSpread;
                            }) *
                        (invP - from) / 2.0;
                    // to 1e-12 relative, and 1e-15 absolute where the factors leave next to no default
                    BOOST_CHECK_SMALL(model.conditionalExpLossRRInv(invP, invRR, 0, factors) - expected,
                                      std::max(1.0e-12 * expected, 1.0e-15));
                }
            }
        }
    }

    /* The factors integrated out, a name's expected loss is the single name loss p (1 - Rbar), on one factor and on
       two, the two with recovery loadings that differ from the default ones. */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    std::vector<std::vector<Real>> twoFactors(8, std::vector<Real>{0.5, 0.2});
    twoFactors.resize(16, std::vector<Real>{0.3, -0.4});
    for (Real hazard : {0.004, 0.018, 0.2})
    {
        const NamesOnCurves names(std::vector<Date>(8, today), hazard);
        const auto basket = names.basket(today);
        const auto oneFactor = names.spotLossModel(recovery);
        oneFactor->resetBasket(basket);
        const auto twoFactor = ext::make_shared<GaussianSpotLossLM>(twoFactors, std::vector<Real>(8, recovery), 2.2,
                                                                    LatentModelIntegrationType::GaussianQuadrature,
                                                                    GaussianCopulaPolicy::initTraits());
        twoFactor->resetBasket(basket);
        for (Size i : {0, 7})
        {
            for (Integer days : {1, 7, 30, 365})
            {
                const Date d = today + days;
                const Probability p = names.curves[i]->defaultProbability(d, true);
                const Real single = p * (1.0 - recovery);
                for (const auto& model : {oneFactor, twoFactor})
                {
                    BOOST_TEST_CONTEXT("hazard " << hazard << ", name " << i << ", " << days << " days, "
                                                 << (model == oneFactor ? "one factor" : "two factors"))
                    {
                        // the factors' 25-point Gauss-Hermite rule gives it to 5e-8 here
                        BOOST_CHECK_SMALL(model->expectedLoss(d, i) / single - 1.0, 1.0e-6);
                        // given the factors, the loss from the date's default probability and the recovery
                        const std::vector<Real> factors(model->numFactors(), -1.0);
                        BOOST_CHECK_CLOSE_FRACTION(
                            model->conditionalExpLossRR(d, i, factors),
                            model->conditionalExpLossRRInv(model->inverseCumulativeY(p, i),
                                                           model->inverseCumulativeY(recovery, i + 8), i, factors),
                            1.0e-14);
                    }
                }
            }
            // on the curves' reference date there's no default, so no loss
            BOOST_CHECK_EQUAL(oneFactor->expectedLoss(today, i), 0.0);
            BOOST_CHECK_EQUAL(oneFactor->conditionalExpLossRR(today, i, std::vector<Real>(1, -2.0)), 0.0);
        }
    }

    /* On the T copula the model's recovery given a default doesn't average the name's expected recovery (#255), and
       the expected loss is refused. */
    const NamesOnCurves names(std::vector<Date>(8, today), 0.2);
    TCopulaPolicy::initTraits orders;
    orders.tOrders = std::vector<Integer>(2, 3);
    std::vector<std::vector<Real>> doubled(names.factors);
    doubled.insert(doubled.end(), names.factors.begin(), names.factors.end());
    const auto tModel = ext::make_shared<TSpotLossLM>(doubled, std::vector<Real>(8, recovery), 2.2,
                                                      LatentModelIntegrationType::GaussianQuadrature, orders);
    tModel->resetBasket(names.basket(today));
    BOOST_CHECK_EXCEPTION(tModel->expectedLoss(today + 365, 0), Error,
                          ExpectedErrorMessage("expected loss on the Gaussian copula only"));
    BOOST_CHECK_EXCEPTION(tModel->conditionalExpLossRR(today + 365, 0, std::vector<Real>(1, 0.0)), Error,
                          ExpectedErrorMessage("expected loss on the Gaussian copula only"));
}

BOOST_AUTO_TEST_CASE(testBaseCorrelationAfterADefault)
{
    BOOST_TEST_MESSAGE("Testing base correlation models on what a default leaves of a tranche...");

    const Real tolerance = 1.0e-9;
    for (const auto& model : baseCorrelationModels())
    {
        for (bool sameLoss : {true, false})
        {
            for (const auto& tranche : tranchesAfterADefault(sameLoss))
            {
                BOOST_TEST_CONTEXT(model.name << (sameLoss ? ", the same loss on default" : ", different names")
                                              << ", tranche " << tranche.attachment << " to " << tranche.detachment)
                {
                    const NamesAroundADefault all(sameLoss, false);
                    const NamesAroundADefault left(sameLoss, true);
                    Settings::instance().evaluationDate() = all.afterTheDefault;

                    const auto basket = all.basket(tranche.attachment, tranche.detachment);
                    basket->setLossModel((all.*model.factory)());
                    const auto reference = whatIsLeftOf(tranche, left);
                    if (reference != nullptr)
                        reference->setLossModel((left.*model.factory)());

                    // At the second date, as an engine asks for a coupon that started before the default.
                    for (const Date& d : {all.horizon, all.beforeTheDefault})
                    {
                        const Real onNamesLeft = reference != nullptr ? reference->expectedTrancheLoss(d) : 0.0;
                        BOOST_CHECK_SMALL(basket->expectedTrancheLoss(d) - tranche.realized - onNamesLeft, tolerance);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBaseCorrelationAsANameDefaults)
{
    BOOST_TEST_MESSAGE("Testing base correlation models when a name defaults under them...");

    const Real tolerance = 1.0e-9;
    for (const auto& model : baseCorrelationModels())
    {
        for (bool sameLoss : {true, false})
        {
            for (const auto& tranche : tranchesAfterADefault(sameLoss))
            {
                BOOST_TEST_CONTEXT(model.name << (sameLoss ? ", the same loss on default" : ", different names")
                                              << ", tranche " << tranche.attachment << " to " << tranche.detachment)
                {
                    const NamesAroundADefault all(sameLoss, false);
                    const NamesAroundADefault left(sameLoss, true);

                    // The model sets its own models up on all twenty, and then again on the names left.
                    Settings::instance().evaluationDate() = all.inception;
                    const auto basket = all.basket(tranche.attachment, tranche.detachment);
                    basket->setLossModel((all.*model.factory)());
                    BOOST_CHECK_GE(basket->expectedTrancheLoss(all.horizon), 0.0);

                    Settings::instance().evaluationDate() = all.afterTheDefault;
                    const auto reference = whatIsLeftOf(tranche, left);
                    if (reference != nullptr)
                        reference->setLossModel((left.*model.factory)());
                    const Real onNamesLeft = reference != nullptr ? reference->expectedTrancheLoss(all.horizon) : 0.0;
                    BOOST_CHECK_SMALL(basket->expectedTrancheLoss(all.horizon) - tranche.realized - onNamesLeft,
                                      tolerance);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBaseCorrelationOnAFlatSurface)
{
    BOOST_TEST_MESSAGE("Testing base correlation models against the models under them on a flat surface...");

    using Factory = std::function<ext::shared_ptr<DefaultLossModel>(const NamesAroundADefault&)>;
    const Handle<Quote> correlation = makeQuoteHandle(0.3);
    const auto integration = LatentModelIntegrationType::GaussianQuadrature;
    const GaussianCopulaPolicy::initTraits gaussian{};
    const TCopulaPolicy::initTraits t = NamesAroundADefault::tTraits();

    struct FlatCase
    {
        std::string name;
        Factory onSurface, onItsOwn;
    };
    const std::vector<FlatCase> models = {
        {"LHP", [&](const NamesAroundADefault& names)
         { return names.baseCorrelationModel<GaussianLHPLossModel>(gaussian, 0.3, 0.3); },
         [&](const NamesAroundADefault& names) -> ext::shared_ptr<DefaultLossModel>
         { return ext::make_shared<GaussianLHPLossModel>(correlation, names.recoveries); }},
        {"binomial", [&](const NamesAroundADefault& names)
         { return names.baseCorrelationModel<GaussianBinomialLossModel>(gaussian, 0.3, 0.3); },
         [&](const NamesAroundADefault& names) -> ext::shared_ptr<DefaultLossModel>
         {
             return ext::make_shared<GaussianBinomialLossModel>(ext::make_shared<GaussianConstantLossLM>(
                 correlation, names.recoveries, integration, names.recoveries.size(), gaussian));
         }},
        {"T binomial",
         [&](const NamesAroundADefault& names) { return names.baseCorrelationModel<TBinomialLossModel>(t, 0.3, 0.3); },
         [&](const NamesAroundADefault& names) -> ext::shared_ptr<DefaultLossModel>
         {
             return ext::make_shared<TBinomialLossModel>(ext::make_shared<TConstantLossLM>(
                 correlation, names.recoveries, integration, names.recoveries.size(), t));
         }},
        {"inhomogeneous", [&](const NamesAroundADefault& names)
         { return names.baseCorrelationModel<IHGaussPoolLossModel>(gaussian, 0.3, 0.3); },
         [&](const NamesAroundADefault& names) -> ext::shared_ptr<DefaultLossModel>
         {
             return ext::make_shared<IHGaussPoolLossModel>(
                 ext::make_shared<GaussianConstantLossLM>(correlation, names.recoveries, integration,
                                                          names.recoveries.size(), gaussian),
                 500);
         }}};
    const std::vector<std::pair<Real, Real>> tranches = {{0.0, 0.03}, {0.0, 0.1}, {0.03, 0.1}, {0.1, 0.3}, {0.0, 1.0}};

    for (const auto& model : models)
    {
        for (bool sameLoss : {true, false})
        {
            for (const auto& tranche : tranches)
            {
                BOOST_TEST_CONTEXT(model.name << (sameLoss ? ", the same loss on default" : ", different names")
                                              << ", tranche " << tranche.first << " to " << tranche.second)
                {
                    const NamesAroundADefault names(sameLoss, false, NamesAroundADefault::noName);
                    Settings::instance().evaluationDate() = names.afterTheDefault;

                    const auto basket = names.basket(tranche.first, tranche.second);
                    basket->setLossModel(model.onSurface(names));

                    // What base correlation is: the difference of two tranches from zero.
                    const auto expectedOnFirstLoss = [&](Real detachment)
                    {
                        const auto firstLoss = names.basket(0.0, detachment);
                        firstLoss->setLossModel(model.onItsOwn(names));
                        return firstLoss->expectedTrancheLoss(names.horizon);
                    };
                    const Real expected = expectedOnFirstLoss(tranche.second) -
                                          (tranche.first > 0.0 ? expectedOnFirstLoss(tranche.first) : 0.0);
                    BOOST_CHECK_SMALL(basket->expectedTrancheLoss(names.horizon) - expected, 1.0e-9);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testPoolKeysInTheOrderOfItsNames)
{
    BOOST_TEST_MESSAGE("Testing that a pool's keys come in the order of its names...");

    const NorthAmericaCorpDefaultKey senior(EURCurrency(), SeniorSec, Period(), 1.);
    const NorthAmericaCorpDefaultKey subordinated(EURCurrency(), SubUpperTier2, Period(), 1.);

    Pool pool;
    pool.add("zeta", Issuer(), senior);
    pool.add("alpha", Issuer(), subordinated);
    pool.add("mike", Issuer(), senior);
    // a name that's already there keeps its key
    pool.add("alpha", Issuer(), senior);

    BOOST_REQUIRE_EQUAL(pool.defaultKeys().size(), pool.names().size());
    BOOST_CHECK(pool.defaultKeys()[0] == senior);
    BOOST_CHECK(pool.defaultKeys()[1] == subordinated);
    BOOST_CHECK(pool.defaultKeys()[2] == senior);
    for (Size i = 0; i < pool.size(); ++i)
        BOOST_CHECK(pool.defaultKeys()[i] == pool.defaultKey(pool.names()[i]));

    pool.clear();
    BOOST_CHECK(pool.defaultKeys().empty());

    pool.add("beta", Issuer(), subordinated);
    BOOST_REQUIRE_EQUAL(pool.defaultKeys().size(), Size(1));
    BOOST_CHECK(pool.defaultKeys()[0] == subordinated);
}

BOOST_AUTO_TEST_CASE(testBasketOnKeysThatDiffer)
{
    BOOST_TEST_MESSAGE("Testing that a basket reads each name on its own key...");

    const NamesAroundADefault onOneKey(false, false);
    const NamesAroundADefault onTwoKeys(false, false, NamesAroundADefault::oneName, true);
    Settings::instance().evaluationDate() = onOneKey.afterTheDefault;

    const auto basket = onTwoKeys.basket(0.0, 0.1);
    const auto reference = onOneKey.basket(0.0, 0.1);

    BOOST_CHECK_EQUAL(basket->remainingSize(), Size(NamesAroundADefault::poolSize - 1));
    BOOST_CHECK(basket->liveList() == reference->liveList());
    BOOST_CHECK_EQUAL(basket->settledLoss(), reference->settledLoss());
    BOOST_CHECK_EQUAL(basket->remainingNotional(), reference->remainingNotional());

    const std::vector<Probability> probabilities = basket->probabilities(onOneKey.horizon);
    const std::vector<Probability> expected = reference->probabilities(onOneKey.horizon);
    const std::vector<Probability> left = basket->remainingProbabilities(onOneKey.horizon);
    const std::vector<Probability> expectedLeft = reference->remainingProbabilities(onOneKey.horizon);
    BOOST_REQUIRE_EQUAL(probabilities.size(), expected.size());
    BOOST_REQUIRE_EQUAL(left.size(), expectedLeft.size());
    for (Size i = 0; i < probabilities.size(); ++i)
        BOOST_CHECK_EQUAL(probabilities[i], expected[i]);
    for (Size i = 0; i < left.size(); ++i)
        BOOST_CHECK_EQUAL(left[i], expectedLeft[i]);
}

BOOST_AUTO_TEST_CASE(testEveryLossModelOnKeysThatDiffer)
{
    BOOST_TEST_MESSAGE("Testing that every loss model reads each name on its own key...");

    std::vector<ModelAroundADefault> models = modelsAroundADefault();
    const std::vector<ModelAroundADefault> onSurfaces = baseCorrelationModels();
    models.insert(models.end(), onSurfaces.begin(), onSurfaces.end());
    models.push_back({"random default", &NamesAroundADefault::randomDefaultModel, false});
    models.push_back({"random loss", &NamesAroundADefault::randomLossModel, false});

    for (const auto& model : models)
    {
        for (bool sameLoss : {true, false})
        {
            if (model.needsTheSameLossOnDefault && !sameLoss)
                continue;
            for (auto defaults : {NamesAroundADefault::noName, NamesAroundADefault::oneName})
            {
                BOOST_TEST_CONTEXT(model.name << (sameLoss ? ", the same loss on default" : ", different names")
                                              << (defaults == NamesAroundADefault::oneName ? ", one default" : ""))
                {
                    const NamesAroundADefault onOneKey(sameLoss, false, defaults);
                    const NamesAroundADefault onTwoKeys(sameLoss, false, defaults, true);
                    Settings::instance().evaluationDate() = onOneKey.afterTheDefault;

                    const auto basket = onTwoKeys.basket(0.0, 0.1);
                    basket->setLossModel((onTwoKeys.*model.factory)());
                    const auto reference = onOneKey.basket(0.0, 0.1);
                    reference->setLossModel((onOneKey.*model.factory)());

                    BOOST_CHECK_SMALL(basket->expectedTrancheLoss(onOneKey.horizon) -
                                          reference->expectedTrancheLoss(onOneKey.horizon),
                                      1.0e-9);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testCdoObservesEachNameOnItsOwnKey)
{
    BOOST_TEST_MESSAGE("Testing that a CDO tranche observes each name's curve on its own key...");

    const NamesAroundADefault all(false, false, NamesAroundADefault::noName, true);
    Settings::instance().evaluationDate() = all.inception;

    const NorthAmericaCorpDefaultKey senior(EURCurrency(), SeniorSec, Period(), 1.);
    const NorthAmericaCorpDefaultKey subordinated(EURCurrency(), SubUpperTier2, Period(), 1.);

    const Schedule schedule = MakeSchedule()
                                  .from(Date(1, September, 2006))
                                  .to(Date(1, September, 2011))
                                  .withFrequency(Quarterly)
                                  .withCalendar(TARGET())
                                  .withConvention(Following)
                                  .withRule(DateGeneration::Backward);
    const auto basket = all.basket(0.0, 0.1);
    basket->setLossModel(all.lhpModel());
    auto cdo = ext::make_shared<SyntheticCDO>(basket, Protection::Seller, schedule, 0.02, 0.05, Actual360(), Following);
    cdo->setPricingEngine(ext::make_shared<MidPointCDOEngine>(
        Handle<YieldTermStructure>(ext::make_shared<FlatForward>(all.inception, 0.05, Actual360(), Continuous))));

    Flag priceMayHaveMoved;
    priceMayHaveMoved.registerWith(cdo);
    for (const std::string& name : all.names)
    {
        BOOST_TEST_CONTEXT("name " << name)
        {
            const Issuer& issuer = all.pool->get(name);
            const DefaultProbKey& own = all.pool->defaultKey(name);

            cdo->NPV();
            priceMayHaveMoved.lower();
            issuer.defaultProbability(own)->update();
            BOOST_CHECK(priceMayHaveMoved.isUp());

            cdo->NPV();
            priceMayHaveMoved.lower();
            issuer.defaultProbability(own == senior ? subordinated : senior)->update();
            BOOST_CHECK(!priceMayHaveMoved.isUp());
        }
    }
}

BOOST_AUTO_TEST_CASE(testExpectedShortfallBetweenPercentileAndTranche)
{
    BOOST_TEST_MESSAGE("Testing that expected shortfall lies between the percentile and the tranche...");

    // The mean of the losses beyond a level is at least the level's and at most the tranche,
    // and it can't fall as the level rises. Before #159 the saddle point returned 80 above a
    // percentile of 400 and 117 on a tranche of 100, and the binomial and recursive models read
    // before their first point below the probability of no loss, 3307 on a tranche of 400.
    // Before #160 the saddle point's percentile didn't solve below about 0.26 on an equity
    // tranche. Until #204 its shortfall fell a little where the level crosses the loss of one
    // default, by 0.20 between 0.6 and 0.605 on 0 to 10 %, and until #205, where the two parts of
    // its distribution didn't meet there, it rose by 3.58 between 0.605 and 0.61, where the exact
    // one rises by 0.74; it now rises by 0.74 too. Before #203 the pool models' shortfall was a
    // bucket below the percentile at the top, 396 on a tranche of 400. Where the names that might
    // default lose alike, as here, the saddle point's tail comes from the number of defaults since
    // #309, so its approximation is checked on the notionals of
    // testEveryLossModelOnTwoSetsOfNotionals too.
    SharedModelVars vars(0.3);
    Settings::instance().evaluationDate() = vars.today;
    const Date horizon = vars.schedule.endDate();

    using Factory = ext::shared_ptr<DefaultLossModel> (SharedModelVars::*)() const;
    const std::vector<std::pair<std::string, Factory>> models = {
        {"homogeneous", &SharedModelVars::homogeneousModel},
        {"inhomogeneous", &SharedModelVars::inhomogeneousModel},
        {"binomial", &SharedModelVars::binomialModel},
        {"recursive", &SharedModelVars::recursiveModel},
        {"saddle point", &SharedModelVars::saddlePointModel}};
    const std::vector<std::pair<Real, Real>> tranches = {{0.0, 0.03}, {0.0, 0.1}, {0.05, 0.1}, {0.0, 0.2},
                                                         {0.1, 0.3},  {0.3, 0.6}, {0.5, 1.0}};
    const std::vector<Real> levels = {0.05, 0.1, 0.2, 0.3, 0.5, 0.6, 0.8, 0.9, 0.95, 0.975, 0.99, 0.999, 1.0};
    const Real tolerance = 1.0e-9;
    for (const auto& model : models)
    {
        for (const auto& tranche : tranches)
        {
            const auto basket = vars.basket(tranche.first, tranche.second);
            basket->setLossModel((vars.*model.second)());
            const Real trancheAmount = basket->remainingTrancheNotional();
            Real previous = 0.0;
            for (Real level : levels)
            {
                BOOST_TEST_CONTEXT(model.first << ", tranche " << tranche.first << " to " << tranche.second
                                               << ", level " << level)
                {
                    const Real percentile = basket->percentile(horizon, level);
                    const Real shortfall = basket->expectedShortfall(horizon, level);
                    BOOST_CHECK_GE(shortfall, percentile - tolerance);
                    BOOST_CHECK_LE(shortfall, trancheAmount + tolerance);
                    BOOST_CHECK_GE(shortfall, previous - tolerance);
                    previous = shortfall;
                }
            }
            // Nothing more is lost by today. The pool models are left out: their percentile there
            // isn't 0 at every level (#288, #259).
            if (model.first != "homogeneous" && model.first != "inhomogeneous")
            {
                BOOST_TEST_CONTEXT(model.first << ", tranche " << tranche.first << " to " << tranche.second)
                {
                    BOOST_CHECK_EQUAL(basket->expectedShortfall(vars.today, 0.95), 0.0);
                }
            }
        }
    }
    std::vector<Real> notionals;
    for (Size i = 0; i < SharedModelVars::poolSize; ++i)
        notionals.push_back(50.0 + 15.0 * i);
    for (const auto& tranche : tranches)
    {
        const auto basket = vars.basket(tranche.first, tranche.second, notionals);
        basket->setLossModel(vars.saddlePointModel());
        const Real trancheAmount = basket->remainingTrancheNotional();
        Real previous = 0.0;
        for (Real level : levels)
        {
            BOOST_TEST_CONTEXT("saddle point on names that differ, tranche " << tranche.first << " to "
                                                                             << tranche.second << ", level " << level)
            {
                const Real percentile = basket->percentile(horizon, level);
                const Real shortfall = basket->expectedShortfall(horizon, level);
                BOOST_CHECK_GE(shortfall, percentile - tolerance);
                BOOST_CHECK_LE(shortfall, trancheAmount + tolerance);
                BOOST_CHECK_GE(shortfall, previous - tolerance);
                previous = shortfall;
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testExpectedShortfallOfALossDistribution)
{
    BOOST_TEST_MESSAGE("Testing expected shortfall against the mean of the percentiles beyond it...");

    // The binomial and recursive models give the tranche's loss at a level from points of the
    // portfolio's loss distribution, linear in the probability in between. Their shortfall is
    // the mean of that above the level, taken here on a fine grid. Before #159 it drew a chord
    // where the portfolio's loss crosses the attachment or the detachment, and the recursive
    // model's percentile returned probabilities at levels 0 and 1, and the binomial model's the
    // portfolio's loss at 1.
    SharedModelVars vars(0.3);
    Settings::instance().evaluationDate() = vars.today;
    const Date horizon = vars.schedule.endDate();

    using Factory = ext::shared_ptr<DefaultLossModel> (SharedModelVars::*)() const;
    const std::vector<std::pair<std::string, Factory>> models = {{"binomial", &SharedModelVars::binomialModel},
                                                                 {"recursive", &SharedModelVars::recursiveModel}};
    const std::vector<std::pair<Real, Real>> tranches = {{0.0, 0.1}, {0.05, 0.1}, {0.0, 0.2}, {0.1, 0.3}};
    for (const auto& model : models)
    {
        for (const auto& tranche : tranches)
        {
            BOOST_TEST_CONTEXT(model.first << ", tranche " << tranche.first << " to " << tranche.second)
            {
                const auto basket = vars.basket(tranche.first, tranche.second);
                basket->setLossModel((vars.*model.second)());
                const Real attachment = basket->remainingAttachmentAmount();
                const Real detachment = basket->remainingDetachmentAmount();
                auto trancheLoss = [&](Real loss)
                { return std::min(std::max(loss - attachment, 0.0), detachment - attachment); };

                std::vector<std::pair<Probability, Real>> points;
                for (const auto& point : basket->lossDistribution(horizon))
                    points.emplace_back(std::min(point.second, 1.0), point.first);
                auto lossAt = [&](Probability level)
                {
                    if (level <= points.front().first)
                        return trancheLoss(points.front().second);
                    for (Size i = 1; i < points.size(); ++i)
                    {
                        if (points[i].first > level)
                            return trancheLoss(points[i - 1].second + (points[i].second - points[i - 1].second) *
                                                                          (level - points[i - 1].first) /
                                                                          (points[i].first - points[i - 1].first));
                    }
                    return trancheLoss(points.back().second);
                };

                BOOST_CHECK_EQUAL(basket->percentile(horizon, 0.0), trancheLoss(points.front().second));
                BOOST_CHECK_EQUAL(basket->percentile(horizon, 1.0), trancheLoss(points.back().second));
                for (Real level : {0.3, 0.5, 0.9, 0.95, 0.99})
                {
                    BOOST_TEST_CONTEXT("level " << level)
                    {
                        BOOST_CHECK_SMALL(basket->percentile(horizon, level) - lossAt(level), 1.0e-9);

                        const Size steps = 100000;
                        Real mean = 0.0;
                        for (Size i = 0; i < steps; ++i)
                            mean += lossAt(level + (i + 0.5) * (1.0 - level) / steps);
                        mean /= steps;
                        BOOST_CHECK_SMALL(basket->expectedShortfall(horizon, level) - mean, 1.0e-5);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testDistributionExpectedShortfallAtLevelsWithinBuckets)
{
    BOOST_TEST_MESSAGE("Testing a distribution's expected shortfall at levels within its buckets...");

    // Four buckets of width 1 holding 0.1, 0.2, 0.3 and 0.4: confidenceLevel() is 1 below 0.1,
    // then 2, 3 and 4. The shortfall is its mean over the levels above (#203). It used to sum
    // from the bucket after the level's, wherever the level fell in its bucket, weighting each
    // bucket by its lower edge, and divide by less than the probability it summed: 2.857 at
    // levels 0 and 0.05, 4.5 at 0.2, and 3 from 0.6 up.
    Distribution dist(4, 0.0, 4.0);
    for (Size i = 0; i < 4; ++i)
        dist.addDensity(i, 0.1 * (i + 1));
    const Real tolerance = 1.0e-12;
    const std::vector<std::pair<Real, Real>> shortfalls = {{0.0, 3.0},
                                                           {0.05, (0.05 * 1 + 0.2 * 2 + 0.3 * 3 + 0.4 * 4) / 0.95},
                                                           {0.2, (0.1 * 2 + 0.3 * 3 + 0.4 * 4) / 0.8},
                                                           {0.6, 4.0},
                                                           {0.9, 4.0},
                                                           {1.0, 4.0}};
    for (const auto& s : shortfalls)
    {
        BOOST_TEST_CONTEXT("level " << s.first)
        {
            BOOST_CHECK_SMALL(dist.expectedShortfall(s.first) - s.second, tolerance);
        }
    }

    // The tranche from 1.5 to 3.5 loses 0, 0.5, 1.5 and 2 at those levels, and taking the tranche
    // leaves the distribution as it is.
    const std::vector<std::pair<Real, Real>> trancheShortfalls = {{0.0, 0.2 * 0.5 + 0.3 * 1.5 + 0.4 * 2},
                                                                  {0.05, (0.2 * 0.5 + 0.3 * 1.5 + 0.4 * 2) / 0.95},
                                                                  {0.2, (0.1 * 0.5 + 0.3 * 1.5 + 0.4 * 2) / 0.8},
                                                                  {0.6, 2.0},
                                                                  {1.0, 2.0}};
    for (const auto& s : trancheShortfalls)
    {
        BOOST_TEST_CONTEXT("level " << s.first)
        {
            BOOST_CHECK_SMALL(dist.trancheExpectedShortfall(s.first, 1.5, 3.5) - s.second, tolerance);
        }
    }
    BOOST_CHECK_SMALL(dist.trancheExpectedShortfall(0.2, 0.0, 4.0) - dist.expectedShortfall(0.2), tolerance);
    BOOST_CHECK_SMALL(dist.expectedShortfall(0.05) - shortfalls[1].second, tolerance);
}

BOOST_AUTO_TEST_CASE(testDistributionCumulativeDensityInItsFirstBucket)
{
    BOOST_TEST_MESSAGE("Testing a distribution's cumulative density in its first bucket...");

    // It grows from 0 at the first bucket's lower edge, as within the other buckets from the
    // probability below them.
    Distribution dist(4, 0.0, 4.0);
    for (Size i = 0; i < 4; ++i)
        dist.addDensity(i, 0.1 * (i + 1));
    const Real tolerance = 1.0e-12;
    BOOST_CHECK_SMALL(dist.cumulativeDensity(0.25) - 0.025, tolerance);
    BOOST_CHECK_SMALL(dist.cumulativeDensity(0.5) - 0.05, tolerance);
    BOOST_CHECK_SMALL(dist.cumulativeDensity(1.0) - 0.1, tolerance);
    BOOST_CHECK_SMALL(dist.cumulativeDensity(1.5) - 0.2, tolerance);

    // and is 0 below the first bucket
    Distribution shifted(4, 1.0, 5.0);
    for (Size i = 0; i < 4; ++i)
        shifted.addDensity(i, 0.1 * (i + 1));
    BOOST_CHECK_EQUAL(shifted.cumulativeDensity(0.5), 0.0);
    BOOST_CHECK_SMALL(shifted.cumulativeDensity(1.5) - 0.05, tolerance);
}

BOOST_AUTO_TEST_CASE(testDistributionLocatesValuesAtItsEdges)
{
    BOOST_TEST_MESSAGE("Testing which bucket a distribution puts values at its edges in...");

    // A value within rounding below the first edge, which locate() accepts, belongs to the first
    // bucket.
    Distribution dist(4, 1.0, 5.0);
    BOOST_CHECK_EQUAL(dist.locate(std::nextafter(1.0, 0.0)), 0);
    BOOST_CHECK_EQUAL(dist.locate(1.0), 0);
    BOOST_CHECK_EQUAL(dist.locate(2.5), 1);
    BOOST_CHECK_EQUAL(dist.locate(5.0), 3);
    BOOST_CHECK_THROW(dist.locate(0.5), Error);
}

BOOST_AUTO_TEST_CASE(testDistributionTrancheKeepsEachBucketsFigures)
{
    BOOST_TEST_MESSAGE("Testing the figures of each bucket a tranche of a distribution keeps...");

    // Buckets of width 1 holding 0.1, 0.2, 0.3 and 0.4, tranched from 1 to 3: the first bucket
    // kept holds what's below the attachment too, 0.3, and the last, at the tranche's top, the
    // 0.4 past the detachment. Each bucket's density, excess probability and cumulative excess
    // probability come from the cumulative probabilities, as normalize() has them. The last
    // bucket's density and excess probability were 0, and the cumulative excess probabilities
    // weren't kept.
    Distribution dist(4, 0.0, 4.0);
    for (Size i = 0; i < 4; ++i)
        dist.addDensity(i, 0.1 * (i + 1));
    dist.tranche(1.0, 3.0);
    const Real tolerance = 1.0e-12;
    BOOST_REQUIRE_EQUAL(dist.size(), Size(3));
    const std::vector<Real> x = {0.0, 1.0, 2.0}, probabilities = {0.3, 0.3, 0.4}, excess = {1.0, 0.7, 0.4},
                            cumulativeExcess = {0.0, 1.0, 1.7};
    Real total = 0.0;
    for (Size i = 0; i < 3; ++i)
    {
        BOOST_TEST_CONTEXT("bucket " << i)
        {
            BOOST_CHECK_SMALL(dist.x(i) - x[i], tolerance);
            BOOST_CHECK_SMALL(dist.density(i) * dist.dx(i) - probabilities[i], tolerance);
            BOOST_CHECK_SMALL(dist.excess(i) - excess[i], tolerance);
            BOOST_CHECK_SMALL(dist.cumulativeExcess(i) - cumulativeExcess[i], tolerance);
            total += dist.density(i) * dist.dx(i);
        }
    }
    BOOST_CHECK_SMALL(total - 1.0, tolerance);
}

// A pool model that hands a test its loss distribution.
template <class Model>
class PoolModelWithDistribution : public Model
{
  public:
    using Model::Model;
    Distribution distribution(const Date& d) const { return this->lossDistrib(d); }
};

BOOST_AUTO_TEST_CASE(testPoolModelsExpectedShortfallIsTheMeanOfTheirPercentile)
{
    BOOST_TEST_MESSAGE("Testing the pool models' expected shortfall against the mean of their percentile...");

    // The homogeneous and inhomogeneous pool models take a tranche's percentile at a level from
    // the upper edge of the bucket of their loss distribution that holds it (#288). Their
    // shortfall is the mean of that over the levels above, taken here on a fine grid, by today
    // and by the horizon (#203). It came from the tranched distribution, a step function of the
    // level a bucket below the percentile at the top: 396 on a tranche of 400.
    SharedModelVars vars(0.3);
    Settings::instance().evaluationDate() = vars.today;
    const Date horizon = vars.schedule.endDate();

    using Homogeneous = PoolModelWithDistribution<HomogGaussPoolLossModel>;
    using Inhomogeneous = PoolModelWithDistribution<IHGaussPoolLossModel>;
    const std::vector<std::pair<Real, Real>> tranches = {{0.0, 0.1}, {0.05, 0.1}, {0.0, 0.2}, {0.03, 0.12}};
    for (Size m = 0; m < 2; ++m)
    {
        for (const auto& tranche : tranches)
        {
            const auto basket = vars.basket(tranche.first, tranche.second);
            const ext::shared_ptr<DefaultLossModel> model =
                m == 0 ? ext::shared_ptr<DefaultLossModel>(
                             ext::make_shared<Homogeneous>(vars.latentModel(), 100, 5., -5., 15)) :
                         ext::shared_ptr<DefaultLossModel>(
                             ext::make_shared<Inhomogeneous>(vars.latentModel(), 100, 5., -5., 15));
            basket->setLossModel(model);
            const Real attachment = basket->remainingAttachmentAmount();
            const Real detachment = basket->remainingDetachmentAmount();
            for (const Date& d : {vars.today, horizon})
            {
                BOOST_TEST_CONTEXT((m == 0 ? "homogeneous" : "inhomogeneous")
                                   << ", tranche " << tranche.first << " to " << tranche.second << ", by " << d)
                {
                    const Real top = basket->percentile(d, 1.0);
                    Distribution dist = m == 0 ? ext::dynamic_pointer_cast<Homogeneous>(model)->distribution(d) :
                                                 ext::dynamic_pointer_cast<Inhomogeneous>(model)->distribution(d);
                    auto lossAt = [&](Probability level)
                    {
                        return std::min(std::max(dist.confidenceLevel(level) - attachment, 0.0),
                                        detachment - attachment);
                    };

                    BOOST_CHECK_EQUAL(top, lossAt(1.0));
                    BOOST_CHECK_EQUAL(basket->expectedShortfall(d, 1.0), top);
                    for (Real level : {0.0, 0.3, 0.5, 0.9, 0.95, 0.99})
                    {
                        BOOST_TEST_CONTEXT("level " << level)
                        {
                            BOOST_CHECK_EQUAL(basket->percentile(d, level), lossAt(level));

                            // the percentile rises by at most the tranche over the levels above,
                            // so the midpoints' mean is within the tranche over the number of steps
                            const Size steps = 200000;
                            Real mean = 0.0;
                            for (Size i = 0; i < steps; ++i)
                                mean += lossAt(level + (i + 0.5) * (1.0 - level) / steps);
                            mean /= steps;
                            BOOST_CHECK_SMALL(basket->expectedShortfall(d, level) - mean,
                                              (detachment - attachment) / steps);
                        }
                    }
                }
            }
        }
    }
}

// A t copula for names alike (#230): the orders of its factors and of the idiosyncratic variable, and the factors'
// loadings.
struct TCopulaCase
{
    const char* description;
    std::vector<Integer> orders;
    std::vector<Real> loadings;
};

TCopulaPolicy::initTraits tTraitsOf(const TCopulaCase& c)
{
    TCopulaPolicy::initTraits traits;
    traits.tOrders = c.orders;
    return traits;
}

BOOST_AUTO_TEST_CASE(testTFactorsIntegrateOverTheirTails)
{
    BOOST_TEST_MESSAGE("Testing that a t copula's factors integrate over their tails...");

    /* A t factor's density falls off as a power of the factor, and Gauss-Hermite's 25 nodes, which stop at 6.2, left
       its tails out: 1.4e-3 of a t3 factor's mass, so that at correlation 0.3 a name's integrated default probability
       of 0.0488 came out 1.4 % low (#230). Each t factor now takes the trapezoid rule in its normal quantile, from
       -6.5 to 6.5: the factors' mass is 1 but for 8.3e-11 a factor, and a name's integrated probability is its
       curve's to 3e-7. The vector form, which the loss models use, gives what the scalar one does, name by name. */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const NamesOnCurves names(std::vector<Date>(4, today), 0.01);
    const std::vector<TCopulaCase> cases = {{"one t3 factor at correlation 0.3", {3, 3}, {std::sqrt(0.3)}},
                                            {"one t3 factor at correlation 0.6", {3, 3}, {std::sqrt(0.6)}},
                                            {"t3 and t7 factors", {3, 7, 5}, {0.5, 0.4}}};
    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.description)
        {
            const auto model =
                ext::make_shared<TDefProbLM>(std::vector<std::vector<Real>>(names.names.size(), c.loadings),
                                             LatentModelIntegrationType::GaussianQuadrature, tTraitsOf(c));
            const Real mass = model->integratedExpectedValue([](const std::vector<Real>&) { return 1.0; });
            BOOST_CHECK_SMALL(mass - 1.0, c.loadings.size() * 1.0e-10);

            model->resetBasket(names.basket(today));
            for (const Period& tenor : {Period(1, Years), Period(5, Years)})
            {
                const Date d = today + tenor;
                const Probability p = names.curves[0]->defaultProbability(d);
                std::vector<Real> inverses;
                for (Size i = 0; i < names.names.size(); ++i)
                    inverses.push_back(model->inverseCumulativeY(p, i));
                const std::vector<Real> asVector = model->integratedExpectedValueV(
                    [&](const std::vector<Real>& m)
                    {
                        std::vector<Real> q;
                        for (Size i = 0; i < inverses.size(); ++i)
                            q.push_back(model->conditionalDefaultProbabilityInvP(inverses[i], i, m));
                        return q;
                    });
                for (Size i = 0; i < names.names.size(); ++i)
                {
                    BOOST_TEST_CONTEXT("name " << i << " by " << d)
                    {
                        const Real integrated = model->integratedExpectedValue(
                            [&](const std::vector<Real>& m)
                            { return model->conditionalDefaultProbabilityInvP(inverses[i], i, m); });
                        BOOST_CHECK_SMALL(integrated / p - 1.0, 1.0e-6);
                        BOOST_CHECK_EQUAL(asVector[i], integrated);
                        // the model's own probability of default integrates the same function
                        BOOST_CHECK_SMALL(model->probOfDefault(i, d) / p - 1.0, 1.0e-6);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testTCopulaProbabilitiesOfNDefaults)
{
    BOOST_TEST_MESSAGE("Testing a t copula's probabilities of n defaults...");

    /* Given the factor, the defaults of names alike are binomial, so the probability of at least n of them is the
       binomial tail at the conditional probability q(m), integrated over the factor. The reference integrates it by
       the trapezoid rule in the factor's normal quantile s too, but at a step of 0.005 on [-8.5, 8.5]. Before #230 the
       model left out the factor's tails, and with the lower one most of the paths where every name defaults: on t3
       factors at correlation 0.3, the probabilities of at least one to eight defaults by a year were each short by
       7.0e-4, and that of ten by 79 %. What the rule leaves is largest by a year on t3 factors, where the step of a
       name's conditional default probability lies far in the factor's tail: 6e-5 at correlation 0.3, 4.4e-4 at 0.6.
     */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const NamesOnCurves names(std::vector<Date>(10, today), 0.01);
    const Size n = names.names.size();
    const CumulativeNormalDistribution Phi;
    const NormalDistribution phi;
    // with the relative tolerances by one year and by five
    const std::vector<std::tuple<TCopulaCase, Real, Real>> cases = {
        {{"one t3 factor at correlation 0.3", {3, 3}, {std::sqrt(0.3)}}, 1.0e-4, 1.0e-6},
        {{"one t3 factor at correlation 0.6", {3, 3}, {std::sqrt(0.6)}}, 1.0e-3, 1.0e-6},
        {{"one t5 factor at correlation 0.3", {5, 5}, {std::sqrt(0.3)}}, 1.0e-6, 1.0e-6}};
    for (const auto& [c, byOneYear, byFiveYears] : cases)
    {
        BOOST_TEST_CONTEXT(c.description)
        {
            const auto model = ext::make_shared<ConstantLossModel<TCopulaPolicy>>(
                std::vector<std::vector<Real>>(n, c.loadings), std::vector<Real>(n, 0.4),
                LatentModelIntegrationType::GaussianQuadrature, tTraitsOf(c));
            const auto basket = names.basket(today, model);
            for (const Period& tenor : {Period(1, Years), Period(5, Years)})
            {
                const Date d = today + tenor;
                const Real inverse = model->inverseCumulativeY(names.curves[0]->defaultProbability(d), 0);
                // the reference: atLeast[k] is the probability of at least k defaults
                std::vector<Real> atLeast(n + 1, 0.0);
                const Real h = 0.005;
                for (Integer j = -1700; j <= 1700; ++j)
                {
                    const Real s = h * j;
                    const Real lower = model->inverseCumulativeDensity(Phi(-std::fabs(s)), 0);
                    const Real q = model->conditionalDefaultProbabilityInvP(
                        inverse, 0, std::vector<Real>(1, s <= 0.0 ? lower : -lower));
                    std::vector<Real> pmf(n + 1, 0.0);
                    pmf[0] = 1.0;
                    for (Size name = 0; name < n; ++name)
                    {
                        for (Size k = name + 1; k > 0; --k)
                            pmf[k] = pmf[k] * (1.0 - q) + pmf[k - 1] * q;
                        pmf[0] *= 1.0 - q;
                    }
                    Real tail = 0.0;
                    const Real w = (std::abs(j) == 1700 ? 0.5 : 1.0) * h * phi(s);
                    for (Size k = n; k >= 1; --k)
                    {
                        tail += pmf[k];
                        atLeast[k] += w * tail;
                    }
                }
                for (Size k = 1; k <= n; ++k)
                {
                    BOOST_TEST_CONTEXT("at least " << k << " by " << d)
                    {
                        BOOST_CHECK_SMALL(basket->probAtLeastNEvents(k, d) / atLeast[k] - 1.0,
                                          tenor == Period(1, Years) ? byOneYear : byFiveYears);
                    }
                }
            }
        }
    }
}

// Ten names of 10 at hazards of 0.2 % + 0.4 % i from today, but for name 5's, recovery 0.4, on the [3 %, 12 %] tranche.
struct TenNamesFromToday
{
    std::vector<std::string> names;
    ext::shared_ptr<Pool> pool = ext::make_shared<Pool>();

    TenNamesFromToday(const Date& today, Real fifthHazard)
    {
        const NorthAmericaCorpDefaultKey key(EURCurrency(), SeniorSec, Period(), 1.);
        for (Size i = 0; i < 10; ++i)
        {
            names.push_back("issuer-" + std::to_string(i));
            const Real hazard = i == 5 ? fifthHazard : 0.002 + 0.004 * Real(i);
            const Handle<DefaultProbabilityTermStructure> curve(
                ext::make_shared<FlatHazardRate>(today, makeQuoteHandle(hazard), Actual365Fixed()));
            pool->add(names.back(), Issuer(std::vector<Issuer::key_curve_pair>(1, std::make_pair(key, curve))), key);
        }
    }

    ext::shared_ptr<Basket> basket(const Date& today, const ext::shared_ptr<DefaultLossModel>& model) const
    {
        auto basket = ext::make_shared<Basket>(today, names, std::vector<Real>(10, 10.0), pool, 0.03, 0.12);
        basket->setLossModel(model);
        return basket;
    }
};

struct TFactorLossModel
{
    const char* name;
    std::function<ext::shared_ptr<DefaultLossModel>()> make;
    // whether its distribution leaves no mass at a loss no name can make (the pool models' doesn't, #259)
    bool exact;
};

// The loss models on one t5 factor at correlation 0.3, each on a latent model of its own.
std::vector<TFactorLossModel> tFactorLossModels()
{
    const auto latent = []
    {
        TCopulaPolicy::initTraits traits;
        traits.tOrders = std::vector<Integer>(2, 5);
        return ext::make_shared<TConstantLossLM>(
            std::vector<std::vector<Real>>(10, std::vector<Real>(1, std::sqrt(0.3))), std::vector<Real>(10, 0.4),
            LatentModelIntegrationType::GaussianQuadrature, traits);
    };
    return {
        {"recursive", [=] { return ext::make_shared<RecursiveLossModel<TCopulaPolicy>>(latent(), 1); }, true},
        {"binomial", [=] { return ext::make_shared<TBinomialLossModel>(latent()); }, true},
        {"saddle point", [=] { return ext::make_shared<SaddlePointLossModel<TCopulaPolicy>>(latent()); }, true},
        {"homogeneous pool", [=] { return ext::make_shared<HomogTPoolLossModel>(latent(), 101, 5., -5., 15); }, false},
        {"inhomogeneous pool", [=] { return ext::make_shared<IHStudentPoolLossModel>(latent(), 101, 5., -5., 15); },
         false}};
}

BOOST_AUTO_TEST_CASE(testTFactorsInvertTheEndsOfTheirRange)
{
    BOOST_TEST_MESSAGE("Testing that a t copula inverts probabilities at the ends of their range...");

    /* A latent variable's quantile on t factors is solved by Brent on a bracket that starts from the normal quantile
       of the probability on its upper side. Where that probability rounds to 1, at 0 and 1 and up to 2^-54, the
       bracket started at QL_MAX_REAL, past its end, and the inverse threw (#269). It gives -QL_MAX_REAL and
       QL_MAX_REAL there now, as InverseCumulativeNormal does at 0 and 1, and the cumulative, which gave NaN at
       those, takes them back to 0 and 1. */
    const std::vector<TCopulaCase> cases = {{"one t3 factor at correlation 0.3", {3, 3}, {std::sqrt(0.3)}},
                                            {"one t5 factor at correlation 0.8", {5, 5}, {std::sqrt(0.8)}}};
    for (const auto& c : cases)
    {
        BOOST_TEST_CONTEXT(c.description)
        {
            const TCopulaPolicy policy(std::vector<std::vector<Real>>(1, c.loadings), tTraitsOf(c));
            BOOST_CHECK_EQUAL(policy.inverseCumulativeY(0.0, 0), -QL_MAX_REAL);
            BOOST_CHECK_EQUAL(policy.inverseCumulativeY(std::ldexp(1.0, -60), 0), -QL_MAX_REAL);
            BOOST_CHECK_EQUAL(policy.inverseCumulativeY(1.0, 0), QL_MAX_REAL);
            BOOST_CHECK_EQUAL(policy.cumulativeY(-QL_MAX_REAL, 0), 0.0);
            BOOST_CHECK_EQUAL(policy.cumulativeY(QL_MAX_REAL, 0), 1.0);
            BOOST_CHECK_THROW(policy.inverseCumulativeY(-0.1, 0), Error);
            BOOST_CHECK_THROW(policy.inverseCumulativeY(1.1, 0), Error);
            // from 2^-53, whose complement is the double below 1, the quantile is finite, and beyond 1e-15's
            const Real first = policy.inverseCumulativeY(std::ldexp(1.0, -53), 0);
            BOOST_CHECK(first > -QL_MAX_REAL && first < policy.inverseCumulativeY(1.0e-15, 0));
            BOOST_CHECK_EQUAL(policy.inverseCumulativeY(1.0 - std::ldexp(1.0, -53), 0), -first);
            /* Within the range the inverse is what it was. The cumulative resolves probabilities near 0 and 1 to about
               1e-16, 1e-6 of the 1e-10 below, and the solver works to 1e-6 in the variable. */
            for (Probability q : {1.0e-10, 0.25, 1.0 - 1.0e-10})
            {
                BOOST_TEST_CONTEXT("at " << q)
                {
                    const Probability back = policy.cumulativeY(policy.inverseCumulativeY(q, 0), 0);
                    BOOST_CHECK_SMALL(q < 0.5 ? back / q - 1.0 : (1.0 - back) / (1.0 - q) - 1.0, 1.0e-5);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testTFactorLossModelsAtTheEvaluationDate)
{
    BOOST_TEST_MESSAGE("Testing loss models on t factors at the evaluation date...");

    /* No name can default by today, on default curves as of today. On t factors every loss model below inverted each
       name's probability of 0 and threw, and so did both CDO engines on a tranche whose first coupon starts today,
       from the expected tranche loss on that date (#269). */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const TenNamesFromToday names(today, 0.022);
    const Handle<YieldTermStructure> discountCurve(ext::make_shared<FlatForward>(today, 0.03, Actual365Fixed()));
    const Schedule schedule = MakeSchedule()
                                  .from(today)
                                  .to(today + 5 * Years)
                                  .withFrequency(Quarterly)
                                  .withCalendar(TARGET())
                                  .withConvention(Following)
                                  .withRule(DateGeneration::Forward);
    for (const auto& model : tFactorLossModels())
    {
        BOOST_TEST_CONTEXT(model.name)
        {
            const auto basket = names.basket(today, model.make());
            const Real expectedLoss = basket->expectedTrancheLoss(today);
            if (model.exact)
            {
                BOOST_CHECK_EQUAL(expectedLoss, 0.0);
                BOOST_CHECK_EQUAL(basket->percentile(today, 0.99), 0.0);
                BOOST_CHECK_EQUAL(basket->expectedShortfall(today, 0.95), 0.0);
            }
            for (bool integral : {false, true})
            {
                BOOST_TEST_CONTEXT((integral ? "integral engine" : "midpoint engine"))
                {
                    SyntheticCDO tranche(basket, Protection::Seller, schedule, 0.0, 0.05, Actual365Fixed(), Following);
                    if (integral)
                        tranche.setPricingEngine(ext::make_shared<IntegralCDOEngine>(discountCurve));
                    else
                        tranche.setPricingEngine(ext::make_shared<MidPointCDOEngine>(discountCurve));
                    BOOST_CHECK(std::isfinite(tranche.NPV()));
                    BOOST_CHECK_EQUAL(tranche.expectedTrancheLoss().front(), expectedLoss);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testTFactorLossModelsOnANameThatCantDefault)
{
    BOOST_TEST_MESSAGE("Testing loss models on t factors with a name that can't default...");

    /* Name 5 at hazard 0 has probability 0 of defaulting, and so 0 given the factor: the models give what they give
       with it at hazard 1e-14, whose probability inverts as it is. On t factors each of them threw (#269). */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const Date d = today + 1 * Years;
    const TenNamesFromToday atZero(today, 0.0), almostZero(today, 1.0e-14);
    for (const auto& model : tFactorLossModels())
    {
        BOOST_TEST_CONTEXT(model.name)
        {
            const auto basket = atZero.basket(today, model.make());
            const auto reference = almostZero.basket(today, model.make());
            BOOST_CHECK_SMALL(basket->expectedTrancheLoss(d) - reference->expectedTrancheLoss(d), 1.0e-10);
            BOOST_CHECK_SMALL(basket->percentile(d, 0.99) - reference->percentile(d, 0.99), 1.0e-10);
            BOOST_CHECK_SMALL(basket->expectedShortfall(d, 0.95) - reference->expectedShortfall(d, 0.95), 1.0e-10);
        }
    }
}

BOOST_AUTO_TEST_CASE(testDefaultCorrelationOfANameThatCantDefault)
{
    BOOST_TEST_MESSAGE("Testing the default correlation of a name that can't default...");

    /* A name that can't default by the date has no default correlation with another: it was NaN on Gaussian factors
       (#270), and on t factors the inverse threw (#269). The model says so now. */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const Date d = today + 1 * Years;
    const TenNamesFromToday names(today, 0.0);
    const std::vector<std::vector<Real>> loadings(10, std::vector<Real>(1, std::sqrt(0.3)));
    TCopulaPolicy::initTraits t5;
    t5.tOrders = std::vector<Integer>(2, 5);
    const std::vector<std::pair<const char*, ext::shared_ptr<DefaultLossModel>>> models = {
        {"Gaussian factor", ext::make_shared<ConstantLossModel<GaussianCopulaPolicy>>(
                                loadings, std::vector<Real>(10, 0.4), LatentModelIntegrationType::GaussianQuadrature,
                                GaussianCopulaPolicy::initTraits())},
        {"t5 factor", ext::make_shared<ConstantLossModel<TCopulaPolicy>>(
                          loadings, std::vector<Real>(10, 0.4), LatentModelIntegrationType::GaussianQuadrature, t5)}};
    for (const auto& [description, model] : models)
    {
        BOOST_TEST_CONTEXT(description)
        {
            const auto basket = names.basket(today, model);
            BOOST_CHECK_THROW(basket->defaultCorrelation(d, 0, 5), Error);
            BOOST_CHECK_THROW(basket->defaultCorrelation(d, 5, 0), Error);
            BOOST_CHECK_THROW(basket->defaultCorrelation(d, 5, 5), Error);
            BOOST_CHECK_THROW(basket->defaultCorrelation(today, 0, 1), Error);
            const Real correlation = basket->defaultCorrelation(d, 0, 1);
            BOOST_CHECK(correlation > 0.0 && correlation < 1.0);
            BOOST_CHECK_CLOSE_FRACTION(basket->defaultCorrelation(d, 1, 1), 1.0, 1.0e-12);
        }
    }
}

// Ten names of the given notionals at hazard 1 % from today but for the last one's, recovery 0.4.
struct NamesAtOnePercent
{
    std::vector<std::string> names;
    std::vector<Real> notionals;
    ext::shared_ptr<Pool> pool = ext::make_shared<Pool>();

    NamesAtOnePercent(const Date& today, std::vector<Real> notionals, Real lastHazard) : notionals(std::move(notionals))
    {
        const NorthAmericaCorpDefaultKey key(EURCurrency(), SeniorSec, Period(), 1.);
        for (Size i = 0; i < this->notionals.size(); ++i)
        {
            names.push_back("issuer-" + std::to_string(i));
            const Real hazard = i + 1 == this->notionals.size() ? lastHazard : 0.01;
            const Handle<DefaultProbabilityTermStructure> curve(
                ext::make_shared<FlatHazardRate>(today, makeQuoteHandle(hazard), Actual365Fixed()));
            pool->add(names.back(), Issuer(std::vector<Issuer::key_curve_pair>(1, std::make_pair(key, curve))), key);
        }
    }

    ext::shared_ptr<Basket> basket(const Date& today,
                                   const ext::shared_ptr<DefaultLossModel>& model,
                                   Real attachment = 0.0,
                                   Real detachment = 1.0) const
    {
        auto basket = ext::make_shared<Basket>(today, names, notionals, pool, attachment, detachment);
        basket->setLossModel(model);
        return basket;
    }
};

// A recursive model on one factor at correlation 0.3, Gaussian or t5, and its latent model's count of defaults.
struct RecursiveOnOneFactor
{
    ext::shared_ptr<DefaultLossModel> model;
    std::function<Probability(Size, const Date&)> probAtLeastNEvents;

    RecursiveOnOneFactor(bool t5, Size buckets)
    {
        const std::vector<std::vector<Real>> loadings(10, std::vector<Real>(1, std::sqrt(0.3)));
        const std::vector<Real> recoveries(10, 0.4);
        if (t5)
        {
            TCopulaPolicy::initTraits traits;
            traits.tOrders = std::vector<Integer>(2, 5);
            const auto latent = ext::make_shared<TConstantLossLM>(
                loadings, recoveries, LatentModelIntegrationType::GaussianQuadrature, traits);
            model = ext::make_shared<RecursiveLossModel<TCopulaPolicy>>(latent, buckets);
            probAtLeastNEvents = [latent](Size n, const Date& d) { return latent->probAtLeastNEvents(n, d); };
        }
        else
        {
            const auto latent = ext::make_shared<GaussianConstantLossLM>(loadings, recoveries,
                                                                         LatentModelIntegrationType::GaussianQuadrature,
                                                                         GaussianCopulaPolicy::initTraits());
            model = ext::make_shared<RecursiveLossModel<GaussianCopulaPolicy>>(latent, buckets);
            probAtLeastNEvents = [latent](Size n, const Date& d) { return latent->probAtLeastNEvents(n, d); };
        }
    }
};

BOOST_AUTO_TEST_CASE(testRecursiveLossDistributionOnItsAttainableLosses)
{
    BOOST_TEST_MESSAGE("Testing that the recursive model's loss distribution is on its attainable losses...");

    /* The recursive model's attainable losses are the sums of the names' losses in loss units, the smallest loss
       given default over the buckets. With more than one bucket, or with losses that aren't multiples of the
       smallest, they aren't every count of units, but the loss distribution put the i-th of them at i units. With
       four buckets on names alike every loss, percentile and shortfall from it came out a quarter of its size, and on
       one name of 1 and nine of 10 the largest loss was 11.4 of 54.6 (#261). */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const Date d = today + 5 * Years;

    // the attainable losses: b times a name of 10's loss of 6, and a times a name of 1's 0.6
    std::vector<Real> alike, mixed;
    for (Size b = 0; b <= 10; ++b)
        alike.push_back(6.0 * Real(b));
    for (Size b = 0; b < 10; ++b)
        for (Size a = 0; a < 2; ++a)
            mixed.push_back(6.0 * Real(b) + 0.6 * Real(a));
    std::vector<Real> oneSmall(10, 10.0);
    oneSmall[0] = 1.0;
    struct PoolCase
    {
        const char* description;
        std::vector<Real> notionals;
        Real lastHazard;
        const std::vector<Real>& losses;
    };
    const std::vector<PoolCase> pools = {
        {"ten names of 10", std::vector<Real>(10, 10.0), 0.01, alike},
        {"a name of 1 and nine of 10", oneSmall, 0.01, mixed},
        {"ten names of 10, the last at hazard 0", std::vector<Real>(10, 10.0), 0.0, alike}};
    for (const auto& pool : pools)
    {
        const NamesAtOnePercent names(today, pool.notionals, pool.lastHazard);
        for (bool t5 : {false, true})
        {
            BOOST_TEST_CONTEXT(pool.description << (t5 ? ", one t5 factor" : ", one Gaussian factor"))
            {
                std::map<Real, Probability> oneBucket;
                for (Size buckets : {Size(1), Size(4)})
                {
                    BOOST_TEST_CONTEXT(buckets << " bucket(s)")
                    {
                        const RecursiveOnOneFactor recursive(t5, buckets);
                        // the latent model counts defaults on the basket it was last given
                        const auto basket = names.basket(today, recursive.model);
                        const auto distribution = basket->lossDistribution(d);
                        BOOST_REQUIRE_EQUAL(distribution.size(), pool.losses.size());
                        auto expected = pool.losses.begin();
                        for (const auto& point : distribution)
                            BOOST_CHECK_SMALL(point.first - *expected++, 1.0e-12);
                        // short of 1 by the mass the factor's integration rule leaves out: 8.2e-13 Gaussian, 8.3e-11 t5
                        BOOST_CHECK_SMALL(distribution.rbegin()->second - 1.0, 1.0e-10);
                        if (buckets == 1)
                        {
                            oneBucket = distribution;
                        }
                        else
                        {
                            // the same distribution as one bucket's, whose loss unit is the losses' own
                            auto other = oneBucket.begin();
                            for (const auto& point : distribution)
                            {
                                BOOST_CHECK_SMALL(point.first - other->first, 1.0e-12);
                                BOOST_CHECK_SMALL(point.second - other->second, 1.0e-14);
                                ++other;
                            }
                        }
                        if (&pool.losses == &alike)
                        {
                            /* At the loss of k defaults, the probability of at most k: with that of k + 1 or more it
                               makes the total, which the factor's integration rule leaves short of 1 */
                            Size k = 0;
                            for (const auto& point : distribution)
                            {
                                if (k < 10)
                                    BOOST_CHECK_SMALL(point.second + recursive.probAtLeastNEvents(k + 1, d) -
                                                          distribution.rbegin()->second,
                                                      1.0e-14);
                                ++k;
                            }
                        }
                    }
                }
            }
        }
    }

    // on the [3 %, 12 %] tranche, losses of 0, 3 and 9: at 99 %, the loss of two defaults or more
    const NamesAtOnePercent names(today, std::vector<Real>(10, 10.0), 0.01);
    const auto one = names.basket(today, RecursiveOnOneFactor(false, 1).model, 0.03, 0.12);
    const auto four = names.basket(today, RecursiveOnOneFactor(false, 4).model, 0.03, 0.12);
    BOOST_CHECK_CLOSE(four->percentile(d, 0.99), 9.0, 1.0e-10);
    BOOST_CHECK_CLOSE(four->expectedShortfall(d, 0.95), one->expectedShortfall(d, 0.95), 1.0e-10);
}

BOOST_AUTO_TEST_CASE(testConstantLossModelDefaultsItsCopulaTraits)
{
    BOOST_TEST_MESSAGE("Testing that a constant loss model's copula traits can be left out...");

    /* Both constructors default the copula's traits, but the default had no typename, so a call that left them out
       didn't compile (#272). It compiles now, and gives what the explicit default gives. */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const Date d = today + 5 * Years;
    const NamesAtOnePercent names(today, std::vector<Real>(10, 10.0), 0.01);
    const std::vector<std::vector<Real>> loadings(10, std::vector<Real>(1, std::sqrt(0.3)));
    const std::vector<Real> recoveries(10, 0.4);
    const auto integration = LatentModelIntegrationType::GaussianQuadrature;
    using Model = ConstantLossModel<GaussianCopulaPolicy>;
    const auto left = names.basket(today, ext::make_shared<Model>(loadings, recoveries, integration));
    const auto given = names.basket(
        today, ext::make_shared<Model>(loadings, recoveries, integration, GaussianCopulaPolicy::initTraits()));
    BOOST_CHECK_EQUAL(left->probAtLeastNEvents(2, d), given->probAtLeastNEvents(2, d));
    const auto leftFromAQuote =
        names.basket(today, ext::make_shared<Model>(makeQuoteHandle(0.3), recoveries, integration, Size(10)));
    const auto givenFromAQuote =
        names.basket(today, ext::make_shared<Model>(makeQuoteHandle(0.3), recoveries, integration, Size(10),
                                                    GaussianCopulaPolicy::initTraits()));
    BOOST_CHECK_EQUAL(leftFromAQuote->probAtLeastNEvents(2, d), givenFromAQuote->probAtLeastNEvents(2, d));
}

BOOST_AUTO_TEST_CASE(testGaussianFactorIntegratesTheTranchesOfNamesAlike)
{
    BOOST_TEST_MESSAGE("Testing that a Gaussian factor integrates the tranches of names alike...");

    /* Gauss-Hermite of order 25 left Hull-White's tranche spreads of a homogeneous pool 2.4 % off at correlation 0.6
       and 12.5 % at 0.9 (#258). A Gaussian factor now takes the trapezoid rule at step 0.1 on [-8.5, 8.5], whose ends
       leave out 1.9e-17 of its mass. Given the factor, the recursive model's loss distribution on names alike is the
       binomial one, so its expected tranche losses differ from the binomial ones integrated at step 0.005 on
       [-10, 10] only by its rule: by 5e-15 at correlations 0.3 and 0.6, where Gauss-Hermite was up to 2.6e-4 and
       2.7e-2 off and the same rule on [-6.5, 6.5] 6e-9, and by 1.6e-5 at 0.9, where the factor's step is narrow next
       to the rule's. */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const Date d = today + 5 * Years;
    const Size n = 100;
    const Real notional = 100.0, recovery = 0.4;
    const NamesAtOnePercent names(today, std::vector<Real>(n, notional), 0.01);
    const Probability p = FlatHazardRate(today, makeQuoteHandle(0.01), Actual365Fixed()).defaultProbability(d);
    const Real threshold = InverseCumulativeNormal::standard_value(p);
    const CumulativeNormalDistribution Phi;
    const NormalDistribution phi;
    const std::vector<std::pair<Real, Real>> tranches = {{0.0, 0.03}, {0.03, 0.06}, {0.06, 0.10}, {0.10, 1.0}};
    const std::vector<std::pair<Real, Real>> correlations = {{0.3, 1.0e-12}, {0.6, 1.0e-12}, {0.9, 5.0e-5}};
    for (const auto& [rho, tolerance] : correlations)
    {
        std::vector<Real> reference(tranches.size(), 0.0);
        const Real h = 0.005;
        const Integer last = 2000;
        for (Integer j = -last; j <= last; ++j)
        {
            const Real m = h * j;
            const Real q = Phi((threshold - std::sqrt(rho) * m) / std::sqrt(1.0 - rho));
            std::vector<Real> defaults(n + 1, 0.0);
            defaults[0] = 1.0;
            for (Size name = 0; name < n; ++name)
            {
                for (Size k = name + 1; k > 0; --k)
                    defaults[k] = defaults[k] * (1.0 - q) + defaults[k - 1] * q;
                defaults[0] *= 1.0 - q;
            }
            const Real w = (j == -last || j == last ? 0.5 : 1.0) * h * phi(m);
            for (Size t = 0; t < tranches.size(); ++t)
            {
                const Real attachment = tranches[t].first * n * notional;
                const Real width = (tranches[t].second - tranches[t].first) * n * notional;
                Real loss = 0.0;
                for (Size k = 0; k <= n; ++k)
                    loss += defaults[k] * std::min(std::max(k * notional * (1.0 - recovery) - attachment, 0.0), width);
                reference[t] += w * loss;
            }
        }
        for (Size t = 0; t < tranches.size(); ++t)
        {
            BOOST_TEST_CONTEXT("correlation " << rho << ", tranche [" << tranches[t].first << ", " << tranches[t].second
                                              << "]")
            {
                const auto latent = ext::make_shared<GaussianConstantLossLM>(
                    std::vector<std::vector<Real>>(n, std::vector<Real>(1, std::sqrt(rho))),
                    std::vector<Real>(n, recovery), LatentModelIntegrationType::GaussianQuadrature,
                    GaussianCopulaPolicy::initTraits());
                const auto basket =
                    names.basket(today, ext::make_shared<RecursiveLossModel<GaussianCopulaPolicy>>(latent),
                                 tranches[t].first, tranches[t].second);
                BOOST_CHECK_SMALL(basket->expectedTrancheLoss(d) / reference[t] - 1.0, tolerance);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testBinomialModelWhereDefaultIsNearlyCertain)
{
    BOOST_TEST_MESSAGE("Testing the binomial model where a default given the factor is nearly certain...");

    /* The binomial model built its distribution given the factor by a forward recursion from (1 - p)^n, which
       underflowed where a default was nearly certain, on 100 names once 1 - p was below 5.8e-4, and left the
       distribution there all zeros (#273). On 100 names alike the tranche losses came out 1.5 % to 5.9 % low at
       correlation 0.9, and up to 0.19 % low on t5 factors at 0.3. The distribution now starts from its mode. */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const Date d = today + 5 * Years;
    const auto latentModel = [](Size n, Real rho, const std::vector<Real>& recoveries)
    {
        return ext::make_shared<GaussianConstantLossLM>(
            std::vector<std::vector<Real>>(n, std::vector<Real>(1, std::sqrt(rho))), recoveries,
            LatentModelIntegrationType::GaussianQuadrature, GaussianCopulaPolicy::initTraits());
    };

    /* names alike: given the factor the distribution is the binomial one, as the recursive model's is. On t5 factors,
       whose heavier tails reach a nearly certain default at 0.3 already, the binomial model's losses are scaled by the
       weight the factor's rule integrates, short of 1 by 8.3e-11, and the recursive model's aren't. */
    const Size n = 100;
    const NamesAtOnePercent alike(today, std::vector<Real>(n, 100.0), 0.01);
    const std::vector<Real> recoveries(n, 0.4);
    const std::vector<std::pair<Real, Real>> tranches = {{0.0, 0.03}, {0.03, 0.06}, {0.06, 0.10}, {0.10, 1.0}};
    struct AlikeCase
    {
        bool t5;
        Real rho, tolerance;
    };
    for (const auto& [t5, rho, tolerance] : {AlikeCase{false, 0.3, 1.0e-12}, AlikeCase{false, 0.6, 1.0e-12},
                                             AlikeCase{false, 0.9, 1.0e-12}, AlikeCase{true, 0.3, 1.0e-9}})
    {
        for (const auto& [attachment, detachment] : tranches)
        {
            BOOST_TEST_CONTEXT("names alike, " << (t5 ? "t5" : "Gaussian") << " factor, correlation " << rho
                                               << ", tranche [" << attachment << ", " << detachment << "]")
            {
                ext::shared_ptr<DefaultLossModel> binomialModel, recursiveModel;
                if (t5)
                {
                    TCopulaPolicy::initTraits traits;
                    traits.tOrders = std::vector<Integer>(2, 5);
                    const auto tLatentModel = [&]
                    {
                        return ext::make_shared<TConstantLossLM>(
                            std::vector<std::vector<Real>>(n, std::vector<Real>(1, std::sqrt(rho))), recoveries,
                            LatentModelIntegrationType::GaussianQuadrature, traits);
                    };
                    binomialModel = ext::make_shared<TBinomialLossModel>(tLatentModel());
                    recursiveModel = ext::make_shared<RecursiveLossModel<TCopulaPolicy>>(tLatentModel());
                }
                else
                {
                    binomialModel = ext::make_shared<GaussianBinomialLossModel>(latentModel(n, rho, recoveries));
                    recursiveModel =
                        ext::make_shared<RecursiveLossModel<GaussianCopulaPolicy>>(latentModel(n, rho, recoveries));
                }
                const auto binomial = alike.basket(today, binomialModel, attachment, detachment);
                const auto recursive = alike.basket(today, recursiveModel, attachment, detachment);
                BOOST_CHECK_SMALL(binomial->expectedTrancheLoss(d) / recursive->expectedTrancheLoss(d) - 1.0,
                                  tolerance);
            }
        }
    }

    /* names that differ in hazard, notional and recovery: the adjusted binomial keeps the expected loss given the
       factor, so the whole basket's is the sum of the names' but for the factor rule's error in their probabilities,
       8.2e-8 at most, and the loss distribution sums to 1. On 1,000 names a default given the factor underflowed once
       it was more likely than about 0.52. */
    for (const auto& [size, rho] : {std::pair<Size, Real>(100, 0.9), std::pair<Size, Real>(1000, 0.3)})
    {
        BOOST_TEST_CONTEXT(size << " names that differ, correlation " << rho)
        {
            const NorthAmericaCorpDefaultKey key(EURCurrency(), SeniorSec, Period(), 1.);
            auto pool = ext::make_shared<Pool>();
            std::vector<std::string> names;
            std::vector<Real> notionals, recoveries;
            Real expectedLoss = 0.0;
            for (Size i = 0; i < size; ++i)
            {
                names.push_back("issuer-" + std::to_string(i));
                const Real hazard = 0.005 + 0.015 * Real(i) / Real(size - 1);
                notionals.push_back(50.0 + 100.0 * Real((37 * i) % size) / Real(size));
                recoveries.push_back(0.2 + 0.4 * Real((61 * i) % size) / Real(size));
                const Handle<DefaultProbabilityTermStructure> curve(
                    ext::make_shared<FlatHazardRate>(today, makeQuoteHandle(hazard), Actual365Fixed()));
                pool->add(names.back(), Issuer(std::vector<Issuer::key_curve_pair>(1, std::make_pair(key, curve))),
                          key);
                expectedLoss += notionals.back() * (1.0 - recoveries.back()) * curve->defaultProbability(d);
            }
            auto basket = ext::make_shared<Basket>(today, names, notionals, pool, 0.0, 1.0);
            basket->setLossModel(ext::make_shared<GaussianBinomialLossModel>(latentModel(size, rho, recoveries)));
            BOOST_CHECK_SMALL(basket->expectedTrancheLoss(d) / expectedLoss - 1.0, 1.0e-7);
            BOOST_CHECK_SMALL(basket->lossDistribution(d).rbegin()->second - 1.0, 1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testTrancheInsideACoupon)
{
    BOOST_TEST_MESSAGE("Testing a CDO tranche inside a coupon against one starting today...");

    /* Both engines value both legs from today (#228). So inside a coupon a tranche is worth what one whose first
       coupon starts today is, on the same dates from then on: its premium leg holds the coupon less what has accrued,
       and its protection runs from the expected tranche loss today, or on the default curves' reference date if
       that's later. Before, inside the first coupon the protection ran from the expected tranche loss on its accrual
       start, which threw on default curves as of today, and on curves from before it counted the part of the coupon
       that had passed, as the premium leg counted the whole coupon. Once the first coupon was paid, the protection
       ran from the losses realised so far, so on default curves from before today the losses expected before today
       were protection still to come. And on default curves dated after today, while the first coupon was unpaid,
       the expected tranche loss on its accrual start threw if that was before their reference date. */
    const Date inception(31, August, 2006), accrualStart(1, September, 2006);
    const auto scheduleFrom = [](const Date& start) -> Schedule
    {
        return MakeSchedule()
            .from(start)
            .to(Date(1, September, 2011))
            .withFrequency(Quarterly)
            .withCalendar(TARGET())
            .withConvention(Following)
            .withRule(DateGeneration::Backward);
    };
    // inside the first coupon, and inside the second, once the first is paid
    for (const Date& today : {Date(1, November, 2006), Date(15, January, 2007)})
    {
        Settings::instance().evaluationDate() = today;
        // default curves from inception, as of today, and from two days after today, as with settlement days; the
        // discount curve from inception with the first, and as of today otherwise
        for (const Date& curveDate : {inception, today, today + 2})
        {
            const TenNamesFromToday names(curveDate, 0.022);
            const Handle<YieldTermStructure> discountCurve(
                ext::make_shared<FlatForward>(std::min(curveDate, today), 0.05, Actual360()));
            for (bool midPoint : {true, false})
            {
                BOOST_TEST_CONTEXT("today " << today << ", default curves from " << curveDate
                                            << (midPoint ? ", mid-point" : ", integral") << " engine")
                {
                    const auto tranche = [&](const Date& start)
                    {
                        const auto latent = ext::make_shared<GaussianConstantLossLM>(
                            std::vector<std::vector<Real>>(10, std::vector<Real>(1, std::sqrt(0.3))),
                            std::vector<Real>(10, 0.4), LatentModelIntegrationType::GaussianQuadrature,
                            GaussianCopulaPolicy::initTraits());
                        auto cdo = ext::make_shared<SyntheticCDO>(
                            names.basket(inception,
                                         ext::make_shared<RecursiveLossModel<GaussianCopulaPolicy>>(latent, 1)),
                            Protection::Seller, scheduleFrom(start), 0.0, 0.05, Actual360(), Following);
                        if (midPoint)
                            cdo->setPricingEngine(ext::make_shared<MidPointCDOEngine>(discountCurve));
                        else
                            cdo->setPricingEngine(ext::make_shared<IntegralCDOEngine>(discountCurve));
                        return cdo;
                    };
                    const auto inside = tranche(accrualStart);
                    const auto fresh = tranche(today);
                    BOOST_CHECK_SMALL(inside->expectedTrancheLoss().front() -
                                          inside->basket()->expectedTrancheLoss(std::max(curveDate, today)),
                                      1.0e-12);
                    BOOST_CHECK_CLOSE_FRACTION(inside->premiumLegNPV(), fresh->premiumLegNPV(), 1.0e-12);
                    BOOST_CHECK_CLOSE_FRACTION(inside->protectionLegNPV(), fresh->protectionLegNPV(), 1.0e-12);
                    BOOST_CHECK_CLOSE_FRACTION(inside->fairPremium(), fresh->fairPremium(), 1.0e-12);
                }
            }
        }
    }
}

// An Unadjusted quarterly schedule on TARGET, generated backward from its end.
Schedule unadjustedQuarterly(const Date& from, const Date& to)
{
    return MakeSchedule()
        .from(from)
        .to(to)
        .withFrequency(Quarterly)
        .withCalendar(TARGET())
        .withConvention(Unadjusted)
        .withTerminationDateConvention(Unadjusted)
        .withRule(DateGeneration::Backward);
}

// An Unadjusted quarterly schedule from 2006-09-01 to 2011-09-01. Its coupon from 2007-06-01 accrues to Saturday 09-01
// and is paid on Monday 09-03 under Following, and on Friday 08-31 under Preceding.
Schedule weekendAccrualEnds()
{
    return unadjustedQuarterly(Date(1, September, 2006), Date(1, September, 2011));
}

BOOST_AUTO_TEST_CASE(testIntegralEngineCouponsOnTheirAccrualDates)
{
    BOOST_TEST_MESSAGE("Testing the integral CDO engine's coupons on their accrual dates...");

    /* A coupon accrues over its accrual period and is paid on its payment date (#276). So the protection runs to each
       coupon's accrual end, whenever the coupon is paid. And at its default step of three months the engine takes
       each of these three-month coupons in one step, as MidPointCDOEngine takes it: its premium is the mid-point
       engine's, and so are the expected tranche losses it reports at the coupons' ends. Until #276's fix the engine
       ran each coupon to its payment, so the days between an accrual end and a later payment counted in that coupon
       and again in the next, and the days between an earlier payment and the accrual end counted in neither. */
    const NamesAroundADefault names(true, false, NamesAroundADefault::noName);
    Settings::instance().evaluationDate() = names.inception;
    const Handle<YieldTermStructure> discountCurve(ext::make_shared<FlatForward>(names.inception, 0.05, Actual360()));
    const auto price = [&](BusinessDayConvention payments, bool midPoint)
    {
        const auto basket = names.basket(0.0, 0.1);
        basket->setLossModel(names.lhpModel());
        auto cdo = ext::make_shared<SyntheticCDO>(basket, Protection::Seller, weekendAccrualEnds(), 0.0, 0.05,
                                                  Actual360(), payments);
        if (midPoint)
            cdo->setPricingEngine(ext::make_shared<MidPointCDOEngine>(discountCurve));
        else
            cdo->setPricingEngine(ext::make_shared<IntegralCDOEngine>(discountCurve));
        return cdo;
    };

    const auto unadjusted = price(Unadjusted, false);
    for (BusinessDayConvention payments : {Following, Preceding})
    {
        BOOST_TEST_CONTEXT("payments " << payments)
        {
            const auto integral = price(payments, false);
            const auto midPoint = price(payments, true);
            BOOST_CHECK_EQUAL(integral->protectionValue(), unadjusted->protectionValue());
            BOOST_CHECK_CLOSE_FRACTION(integral->premiumValue(), midPoint->premiumValue(), 1.0e-12);
            const std::vector<Real>& losses = integral->expectedTrancheLoss();
            const std::vector<Real>& midPointLosses = midPoint->expectedTrancheLoss();
            BOOST_CHECK_EQUAL_COLLECTIONS(losses.begin(), losses.end(), midPointLosses.begin(), midPointLosses.end());
        }
    }
}

BOOST_AUTO_TEST_CASE(testIntegralEngineOnADiscountCurveDatedAfterToday)
{
    BOOST_TEST_MESSAGE("Testing the integral CDO engine on a discount curve dated after today...");

    /* A discount curve dated after today, as one built with settlement days, doesn't discount before its reference
       date: a loss before that date is paid as at it, as in MidPointCDOEngine. So the engine prices on such a curve as
       on one from today that doesn't discount up to that date and discounts as it does after. Here the coupon from
       2007-06-01 accrues to Saturday 09-01 and is paid on Monday 09-03. On Thursday 08-30 the curve is dated two
       business days later, on Monday; on Friday it's dated two days later, on Sunday; and on Saturday, the accrual end
       itself, on Monday. Each time the coupon's accrual ends before the curve's date and its payment doesn't. Since
       #276's fix the coupon's steps end at its accrual end, and discounting their losses from before the curve's date
       would throw. */
    const NamesAroundADefault names(true, false, NamesAroundADefault::noName);
    const auto price = [&](const ext::shared_ptr<YieldTermStructure>& discountCurve)
    {
        const auto basket = names.basket(0.0, 0.1);
        basket->setLossModel(names.lhpModel());
        auto cdo = ext::make_shared<SyntheticCDO>(basket, Protection::Seller, weekendAccrualEnds(), 0.0, 0.05,
                                                  Actual360(), Following);
        cdo->setPricingEngine(ext::make_shared<IntegralCDOEngine>(Handle<YieldTermStructure>(discountCurve)));
        return cdo;
    };

    const std::pair<Date, Date> valuations[] = {{Date(30, August, 2007), Date(3, September, 2007)},
                                                {Date(31, August, 2007), Date(2, September, 2007)},
                                                {Date(1, September, 2007), Date(3, September, 2007)}};
    for (const auto& [today, curveDate] : valuations)
    {
        BOOST_TEST_CONTEXT("today " << today << ", discount curve from " << curveDate)
        {
            Settings::instance().evaluationDate() = today;
            const auto onTheCurve = price(ext::make_shared<FlatForward>(curveDate, 0.05, Actual360()));
            const auto fromToday =
                price(ext::make_shared<ForwardCurve>(std::vector<Date>{today, curveDate, Date(1, September, 2012)},
                                                     std::vector<Rate>{0.0, 0.0, 0.05}, Actual360()));
            BOOST_CHECK_CLOSE_FRACTION(onTheCurve->premiumValue(), fromToday->premiumValue(), 1.0e-12);
            BOOST_CHECK_CLOSE_FRACTION(onTheCurve->protectionValue(), fromToday->protectionValue(), 1.0e-12);
            BOOST_CHECK_CLOSE_FRACTION(onTheCurve->NPV(), fromToday->NPV(), 1.0e-12);
            BOOST_CHECK_CLOSE_FRACTION(onTheCurve->fairPremium(), fromToday->fairPremium(), 1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testIntegralEnginePremiumOnATrancheThatCantLose)
{
    BOOST_TEST_MESSAGE("Testing the integral CDO engine's premium on a tranche that can't lose...");

    /* On names alike that recover 40 %, the pool loses at most 60 %, so the tranche above that can't lose, and its
       premium leg is the value of its coupons: each accrues over its accrual period and is paid on its payment date
       (#276). At any integration step, and whatever the payments' convention, the engine's premium leg is then the
       leg's NPV on the discount curve: it takes each coupon's premium once, over the coupon's accrual period (#335),
       where until then it added up each step's, as Actual/360 allows. Until #276's fix the engine ran each coupon to
       its payment and discounted each step's premium from the step's end. So at steps shorter than a coupon part of its
       premium was paid early, and an adjusted payment counted the days between it and the accrual end twice, or not at
       all. */
    const NamesAroundADefault names(true, false, NamesAroundADefault::noName);
    Settings::instance().evaluationDate() = names.inception;
    const Handle<YieldTermStructure> discountCurve(ext::make_shared<FlatForward>(names.inception, 0.05, Actual360()));
    const Schedule schedule = weekendAccrualEnds();
    const auto basket = names.basket(0.6, 1.0);
    basket->setLossModel(names.lhpModel());
    BOOST_CHECK_SMALL(basket->expectedTrancheLoss(names.horizon), 1.0e-12);

    for (BusinessDayConvention payments : {Unadjusted, Following, Preceding})
    {
        const Leg coupons = FixedRateLeg(schedule)
                                .withNotionals(basket->trancheNotional())
                                .withCouponRates(0.05, Actual360())
                                .withPaymentAdjustment(payments);
        const Real value = CashFlows::npv(coupons, **discountCurve, false);
        for (const Period& step : {3 * Months, 1 * Months, 1 * Weeks, 1 * Days})
        {
            BOOST_TEST_CONTEXT("payments " << payments << ", step " << step)
            {
                SyntheticCDO cdo(basket, Protection::Seller, schedule, 0.0, 0.05, Actual360(), payments);
                cdo.setPricingEngine(ext::make_shared<IntegralCDOEngine>(discountCurve, step));
                BOOST_CHECK_CLOSE_FRACTION(cdo.premiumValue(), value, 1.0e-12);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testIntegralEnginePremiumWhateverTheStep)
{
    BOOST_TEST_MESSAGE("Testing that the integral CDO engine's premium doesn't move with its step...");

    /* The integral engine pays each coupon's premium on the notional left at its accrual end, whatever the step, as
       MidPointCDOEngine does (#335). So at steps of three months, a month, a week and a day the premium is the same, to
       the bit, and it's the mid-point engine's. That holds where a coupon takes two steps of three months, as the one
       from 2007-06-01 to Monday 09-03 does on the Following schedule; on 30/360, over which a week's steps ending on a
       31st don't add up to the coupon: 2007-05-24 to 05-31 counts seven days and 05-31 to 06-01 one, where 05-24 to
       06-01 counts seven; and from inside a coupon. Until #335's fix each step paid its premium on the notional left at
       its end, so steps shorter than a coupon paid on more notional: at a day's steps the premium was about 2 % above
       the one at three months. */
    const NamesAroundADefault names(true, false, NamesAroundADefault::noName);
    const Schedule following = MakeSchedule()
                                   .from(Date(1, September, 2006))
                                   .to(Date(1, September, 2011))
                                   .withFrequency(Quarterly)
                                   .withCalendar(TARGET())
                                   .withConvention(Following)
                                   .withTerminationDateConvention(Following)
                                   .withRule(DateGeneration::Backward);
    for (const Date& today : {names.inception, Date(15, October, 2007)})
    {
        Settings::instance().evaluationDate() = today;
        const Handle<YieldTermStructure> discountCurve(ext::make_shared<FlatForward>(today, 0.05, Actual360()));
        for (bool onFollowing : {false, true})
        {
            for (const DayCounter& dayCounter : {DayCounter(Actual360()), DayCounter(Thirty360(Thirty360::BondBasis))})
            {
                BOOST_TEST_CONTEXT("today " << today << ", " << (onFollowing ? "Following" : "Unadjusted")
                                            << " schedule, " << dayCounter.name())
                {
                    const auto price = [&](const ext::shared_ptr<PricingEngine>& engine)
                    {
                        const auto basket = names.basket(0.0, 0.1);
                        basket->setLossModel(names.lhpModel());
                        auto cdo = ext::make_shared<SyntheticCDO>(basket, Protection::Seller,
                                                                  onFollowing ? following : weekendAccrualEnds(), 0.0,
                                                                  0.05, dayCounter, Following);
                        cdo->setPricingEngine(engine);
                        return cdo->premiumValue();
                    };
                    const Real midPoint = price(ext::make_shared<MidPointCDOEngine>(discountCurve));
                    const Real threeMonths = price(ext::make_shared<IntegralCDOEngine>(discountCurve, 3 * Months));
                    BOOST_CHECK_CLOSE_FRACTION(threeMonths, midPoint, 1.0e-12);
                    for (const Period& step : {1 * Months, 1 * Weeks, 1 * Days})
                        BOOST_CHECK_EQUAL(price(ext::make_shared<IntegralCDOEngine>(discountCurve, step)), threeMonths);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testIntegralEngineProtectionAtEachStepsMiddle)
{
    BOOST_TEST_MESSAGE("Testing the integral CDO engine's protection against the mid-point engine's...");

    /* The integral engine counts each step's losses as at its middle in time (#335), and MidPointCDOEngine each
       coupon's as at the date in its middle. On coupons of an even number of days, each taken in one step, those are
       the same, so the two engines value the tranche alike, to rounding. Here the coupons are 90 days long and the
       steps six months, and the tranche is valued from the first coupon's start and from inside a coupon, 44 days
       before its end. Until #335's fix the integral engine counted each step's losses as at its end, which left its
       protection about 0.6 % below the mid-point engine's at a step of three months. */
    const NamesAroundADefault names(true, false, NamesAroundADefault::noName);
    std::vector<Date> dates;
    for (Date d(1, September, 2006); d <= Date(1, September, 2011); d += 90)
        dates.push_back(d);
    const Schedule ninetyDays(dates);
    for (const Date& today : {names.inception, Date(14, July, 2007)})
    {
        BOOST_TEST_CONTEXT("today " << today)
        {
            Settings::instance().evaluationDate() = today;
            const Handle<YieldTermStructure> discountCurve(ext::make_shared<FlatForward>(today, 0.05, Actual360()));
            const auto price = [&](const ext::shared_ptr<PricingEngine>& engine)
            {
                const auto basket = names.basket(0.0, 0.1);
                basket->setLossModel(names.lhpModel());
                auto cdo = ext::make_shared<SyntheticCDO>(basket, Protection::Seller, ninetyDays, 0.0, 0.05,
                                                          Actual360(), Unadjusted);
                cdo->setPricingEngine(engine);
                return cdo;
            };
            const auto integral = price(ext::make_shared<IntegralCDOEngine>(discountCurve, 6 * Months));
            const auto midPoint = price(ext::make_shared<MidPointCDOEngine>(discountCurve));
            BOOST_CHECK_CLOSE_FRACTION(integral->protectionValue(), midPoint->protectionValue(), 1.0e-12);
            BOOST_CHECK_CLOSE_FRACTION(integral->premiumValue(), midPoint->premiumValue(), 1.0e-12);
            BOOST_CHECK_CLOSE_FRACTION(integral->NPV(), midPoint->NPV(), 1.0e-12);
            BOOST_CHECK_CLOSE_FRACTION(integral->fairPremium(), midPoint->fairPremium(), 1.0e-12);
        }
    }
}

BOOST_AUTO_TEST_CASE(testEnginesOnDefaultCurvesDatedAfterToday)
{
    BOOST_TEST_MESSAGE("Testing the CDO engines on default curves dated after today...");

    /* Default curves dated after today, as ones built with settlement days, don't reach back before their reference
       dates. The loss models take each name to have no hazard before its own curve's date (#331), so a tranche on
       them is worth what it is on curves from today with no hazard up to that date and the same hazards after it, and
       reports the same losses. Here the coupon from 2007-06-01 accrues to Saturday 09-01 and is paid on Monday 09-03.
       On Thursday 08-30 the default curves are dated two business days later, on Monday; on Friday, two days later,
       on Sunday; and on Saturday, the accrual end itself, two days later, on Monday. Each time the coupon's accrual
       ends before the curves' date, and the next coupon's first integration step, of three months, a month or a week,
       runs across it; steps of a day end before it, on it and after it. Until #275's fix MidPointCDOEngine took the
       coupon's loss at its accrual end and the model threw, and IntegralCDOEngine took each step's at the step's end.
       That threw at steps of a day; at longer steps the coupon's last step ended at its payment, until #276's fix
       ended it at the accrual end. From #275's fix until #331's, both engines took every expected tranche loss on the
       later of its date and the curves' date. */
    const Date inception(31, August, 2006);
    std::vector<std::string> names;
    for (Size i = 0; i < 10; ++i)
        names.push_back("issuer-" + std::to_string(i));
    // ten names on default curves from the given date, or from today with no hazard up to it
    const auto pool = [&](const Date& today, const Date& curvesDate, bool fromToday)
    {
        const NorthAmericaCorpDefaultKey key(EURCurrency(), SeniorSec, Period(), 1.);
        auto pool = ext::make_shared<Pool>();
        for (Size i = 0; i < 10; ++i)
        {
            const Real hazard = 0.01 + 0.004 * Real(i);
            ext::shared_ptr<DefaultProbabilityTermStructure> curve;
            if (fromToday)
                curve = ext::make_shared<InterpolatedHazardRateCurve<BackwardFlat>>(
                    std::vector<Date>{today, curvesDate, Date(1, September, 2012)}, std::vector<Rate>{0.0, 0.0, hazard},
                    Actual365Fixed());
            else
                curve = ext::make_shared<FlatHazardRate>(curvesDate, makeQuoteHandle(hazard), Actual365Fixed());
            pool->add(names[i],
                      Issuer(std::vector<Issuer::key_curve_pair>(
                          1, std::make_pair(key, Handle<DefaultProbabilityTermStructure>(curve)))),
                      key);
        }
        return pool;
    };
    // the loss models on one factor at correlation 0.3
    const char* const modelNames[] = {"large homogeneous pool", "binomial", "recursive"};
    const auto lossModel = [](Size which) -> ext::shared_ptr<DefaultLossModel>
    {
        if (which == 0)
            return ext::make_shared<GaussianLHPLossModel>(0.3, std::vector<Real>(10, 0.4));
        const auto latent = ext::make_shared<GaussianConstantLossLM>(
            std::vector<std::vector<Real>>(10, std::vector<Real>(1, std::sqrt(0.3))), std::vector<Real>(10, 0.4),
            LatentModelIntegrationType::GaussianQuadrature, GaussianCopulaPolicy::initTraits());
        if (which == 1)
            return ext::make_shared<GaussianBinomialLossModel>(latent);
        return ext::make_shared<RecursiveLossModel<GaussianCopulaPolicy>>(latent, 1);
    };

    const std::pair<Date, Date> valuations[] = {{Date(30, August, 2007), Date(3, September, 2007)},
                                                {Date(31, August, 2007), Date(2, September, 2007)},
                                                {Date(1, September, 2007), Date(3, September, 2007)}};
    for (const auto& [today, curvesDate] : valuations)
    {
        Settings::instance().evaluationDate() = today;
        const Handle<YieldTermStructure> discountCurve(ext::make_shared<FlatForward>(today, 0.05, Actual360()));
        for (Size model = 0; model < 3; ++model)
        {
            // the premium, protection, NPV and fair premium, then the expected tranche losses reported
            const auto check =
                [&](const std::string& engine, const std::function<ext::shared_ptr<PricingEngine>()>& makeEngine)
            {
                const auto figures = [&](bool fromToday)
                {
                    const auto basket = ext::make_shared<Basket>(inception, names, std::vector<Real>(10, 10.0),
                                                                 pool(today, curvesDate, fromToday), 0.0, 0.1);
                    basket->setLossModel(lossModel(model));
                    SyntheticCDO cdo(basket, Protection::Seller, weekendAccrualEnds(), 0.0, 0.05, Actual360(),
                                     Following);
                    cdo.setPricingEngine(makeEngine());
                    std::vector<Real> values = {cdo.premiumValue(), cdo.protectionValue(), cdo.NPV(),
                                                cdo.fairPremium()};
                    const std::vector<Real>& losses = cdo.expectedTrancheLoss();
                    values.insert(values.end(), losses.begin(), losses.end());
                    return values;
                };
                BOOST_TEST_CONTEXT("today " << today << ", default curves from " << curvesDate << ", "
                                            << modelNames[model] << " model, " << engine)
                {
                    std::vector<Real> onTheCurves;
                    BOOST_CHECK_NO_THROW(onTheCurves = figures(false));
                    const std::vector<Real> fromToday = figures(true);
                    for (Size k = 0; k < onTheCurves.size(); ++k)
                        BOOST_CHECK_SMALL(onTheCurves[k] - fromToday[k],
                                          1.0e-12 * std::max(std::fabs(fromToday[k]), 1.0));
                }
            };
            check("mid-point engine", [&] { return ext::make_shared<MidPointCDOEngine>(discountCurve); });
            // Where the engine takes a loss doesn't depend on the model, so the shorter steps are taken on the large
            // homogeneous pool model alone, the cheapest.
            const std::vector<Period> steps = model == 0 ?
                                                  std::vector<Period>{3 * Months, 1 * Months, 1 * Weeks, 1 * Days} :
                                                  std::vector<Period>{3 * Months};
            for (const Period& step : steps)
            {
                std::ostringstream engine;
                engine << "integral engine at steps of " << step;
                check(engine.str(), [&] { return ext::make_shared<IntegralCDOEngine>(discountCurve, step); });
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testEnginesOnDefaultCurvesStartingOnDifferentDates)
{
    BOOST_TEST_MESSAGE("Testing the CDO engines on default curves that start on different dates...");

    /* The loss models take each name to have no hazard before its own default curve's date (#331), so a tranche on
       curves that start on different dates is worth what it is on curves from today with no hazard up to each name's
       date and the same hazard after it, and reports the same expected losses. Here five of ten names are on curves
       from today and five on curves from two days or 30 days later, valued on Thursday 2006-11-30, the day before a
       coupon's accrual end, on every loss model that reads the curves. RandomDefaultLM and RandomLossLM counted each
       name from its own curve's date already (#232, #247), and few of their paths have a default within two days, so
       on them the curves 30 days later are the test. Until #331's fix both engines took every expected tranche loss
       on the later of its date and the latest of the curves' dates (#275), so the defaults of the names on today's
       curves before that date counted as before the protection started. */
    const Date today(30, November, 2006);
    Settings::instance().evaluationDate() = today;
    const Handle<YieldTermStructure> discountCurve(ext::make_shared<FlatForward>(today, 0.05, Actual360()));
    const std::vector<Real> recoveries(10, 0.4);
    TCopulaPolicy::initTraits t5;
    t5.tOrders = std::vector<Integer>(2, 5);
    const char* const modelNames[] = {
        "large homogeneous pool", "binomial",           "t binomial",           "recursive",      "saddle point",
        "homogeneous pool",       "inhomogeneous pool", "t inhomogeneous pool", "random default", "random loss"};
    // each model on its own latent model, as a latent model takes the basket of the model it's in
    const auto lossModel = [&](Size which, const NamesOnCurves& names) -> ext::shared_ptr<DefaultLossModel>
    {
        const auto latent = names.latentModel();
        const auto tLatent = ext::make_shared<TConstantLossLM>(names.factors, recoveries,
                                                               LatentModelIntegrationType::GaussianQuadrature, t5);
        switch (which)
        {
            case 0:
                return ext::make_shared<GaussianLHPLossModel>(0.3, recoveries);
            case 1:
                return ext::make_shared<GaussianBinomialLossModel>(latent);
            case 2:
                return ext::make_shared<TBinomialLossModel>(tLatent);
            case 3:
                return ext::make_shared<RecursiveLossModel<GaussianCopulaPolicy>>(latent, 1);
            case 4:
                return ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(latent);
            case 5:
                return ext::make_shared<HomogGaussPoolLossModel>(latent, 50);
            case 6:
                return ext::make_shared<IHGaussPoolLossModel>(latent, 50);
            case 7:
                return ext::make_shared<IHStudentPoolLossModel>(tLatent, 50);
            case 8:
                return names.randomDefaultModel(2000);
            default:
                return names.randomLossModel(2000);
        }
    };
    for (Integer lag : {2, 30})
    {
        std::vector<Date> curveDates(10, today);
        std::fill(curveDates.begin() + 5, curveDates.end(), today + lag);
        const NamesOnCurves onTheCurves(curveDates, 0.02), fromToday(curveDates, 0.02, today);
        for (Size which = 0; which < std::size(modelNames); ++which)
        {
            const auto onTheCurvesBasket =
                onTheCurves.basket(Date(31, August, 2006), lossModel(which, onTheCurves), 0.0, 0.1);
            const auto fromTodayBasket =
                fromToday.basket(Date(31, August, 2006), lossModel(which, fromToday), 0.0, 0.1);
            for (bool integral : {false, true})
            {
                BOOST_TEST_CONTEXT("half the curves from " << today + lag << ", " << modelNames[which] << " model, "
                                                           << (integral ? "integral" : "mid-point") << " engine")
                {
                    // the premium, protection, NPV and fair premium, then the expected tranche losses reported
                    const auto figures = [&](const ext::shared_ptr<Basket>& basket)
                    {
                        SyntheticCDO cdo(basket, Protection::Seller, weekendAccrualEnds(), 0.0, 0.05, Actual360(),
                                         Following);
                        if (integral)
                            cdo.setPricingEngine(ext::make_shared<IntegralCDOEngine>(discountCurve, 3 * Months));
                        else
                            cdo.setPricingEngine(ext::make_shared<MidPointCDOEngine>(discountCurve));
                        std::vector<Real> values = {cdo.premiumValue(), cdo.protectionValue(), cdo.NPV(),
                                                    cdo.fairPremium()};
                        const std::vector<Real>& losses = cdo.expectedTrancheLoss();
                        values.insert(values.end(), losses.begin(), losses.end());
                        return values;
                    };
                    std::vector<Real> values;
                    BOOST_CHECK_NO_THROW(values = figures(onTheCurvesBasket));
                    const std::vector<Real> expected = figures(fromTodayBasket);
                    BOOST_CHECK_EQUAL(values.size(), expected.size());
                    for (Size k = 0; k < std::min(values.size(), expected.size()); ++k)
                        BOOST_CHECK_SMALL(values[k] - expected[k], 1.0e-12 * std::max(std::fabs(expected[k]), 1.0));
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testModelsBeforeADefaultCurvesDate)
{
    BOOST_TEST_MESSAGE("Testing the loss models before a name's default curve's date...");

    /* A default curve dated after today doesn't reach back before its reference date, and the basket and the latent
       models take the name to have no hazard there (#331): what a curve from today with no hazard up to that date
       gives. Until #331's fix each of these reads threw on the curve itself. Here the sixth of eight names is on a
       curve from 30 days after today and the others on curves from today, and each statistic is taken ten days after
       today, or between today and then. The sixth name can't default by then, so it has no default correlation with
       another (#270), and a default by then has no recovery (#246). */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const Date d = today + 10;
    std::vector<Date> curveDates(8, today);
    curveDates[5] = today + 30;
    const NamesOnCurves onTheCurves(curveDates, 0.2), fromToday(curveDates, 0.2, today);
    const auto reads = [&](const NamesOnCurves& names)
    {
        std::vector<std::pair<std::string, Real>> values;
        const auto latent = names.latentModel();
        const auto basket = names.basket(today, latent);
        values.emplace_back("Basket::probabilities", basket->probabilities(d)[5]);
        values.emplace_back("Basket::remainingProbabilities", basket->remainingProbabilities(d)[5]);
        // the basket hands itself to its model when it's first calculated, as it is here
        values.emplace_back("probAtLeastNEvents", basket->probAtLeastNEvents(1, d));
        values.emplace_back("probOfDefault", latent->probOfDefault(5, d));
        const std::vector<Probability> first = basket->probsBeingNthEventBetween(1, today, d);
        for (Size i = 0; i < first.size(); ++i)
            values.emplace_back("probsBeingNthEventBetween, name " + std::to_string(i), first[i]);
        const auto spot = names.spotLossModel();
        spot->resetBasket(names.basket(today));
        for (Real y : {-1.0, 0.0, 1.0})
        {
            const std::vector<Real> factor(1, y);
            const std::string at = " at " + std::to_string(y);
            values.emplace_back("conditionalDefaultProbability" + at,
                                spot->conditionalDefaultProbability(d, 5, factor));
            values.emplace_back("expCondRecovery" + at, spot->expCondRecovery(d, 5, factor));
            values.emplace_back("conditionalExpLossRR" + at, spot->conditionalExpLossRR(d, 5, factor));
        }
        values.emplace_back("expectedLoss", spot->expectedLoss(d, 5));
        return values;
    };
    std::vector<std::pair<std::string, Real>> values;
    BOOST_CHECK_NO_THROW(values = reads(onTheCurves));
    const std::vector<std::pair<std::string, Real>> expected = reads(fromToday);
    BOOST_CHECK_EQUAL(values.size(), expected.size());
    for (Size k = 0; k < std::min(values.size(), expected.size()); ++k)
    {
        BOOST_TEST_CONTEXT(values[k].first)
        {
            BOOST_CHECK_EQUAL(values[k].second, expected[k].second);
        }
    }
    // the sixth name's own probabilities and losses are 0, and its expected recovery given the factor is the
    // formula's limit at a probability of 0: 1, as its default and recovery variables are positively correlated
    for (const auto& [read, value] : expected)
    {
        BOOST_TEST_CONTEXT(read)
        {
            if (read.starts_with("Basket::") || read == "probOfDefault" || read.ends_with("name 5") ||
                read.starts_with("conditionalDefaultProbability") || read.starts_with("conditionalExpLossRR") ||
                read == "expectedLoss")
                BOOST_CHECK_EQUAL(value, 0.0);
            else if (read.starts_with("expCondRecovery"))
                BOOST_CHECK_EQUAL(value, 1.0);
        }
    }
    for (const NamesOnCurves* names : {&onTheCurves, &fromToday})
    {
        BOOST_TEST_CONTEXT((names == &onTheCurves ? "on the curves" : "from today"))
        {
            const auto basket = names->basket(today, names->latentModel());
            const ExpectedErrorMessage noCorrelation("issuer-5's default probability is 0");
            BOOST_CHECK_EXCEPTION(basket->defaultCorrelation(d, 0, 5), Error, noCorrelation);
            BOOST_CHECK_EXCEPTION(basket->defaultCorrelation(d, 5, 0), Error, noCorrelation);
            const auto spot = names->spotLossModel();
            spot->resetBasket(names->basket(today));
            BOOST_CHECK_EXCEPTION(spot->conditionalRecovery(0.0, 5, d), Error,
                                  ExpectedErrorMessage("so no recovery from one"));
        }
    }
}

namespace
{
    // The pool models on one factor at correlation 0.3: Gaussian, or t of the given order for both variables. The
    // rule defaults to [-5, 5] in 50 steps here, the models' own default until #278.
    ext::shared_ptr<DefaultLossModel> poolModel(
        Integer tOrder, bool homogeneous, Size names, Size buckets, Real max = 5.0, Real min = -5.0, Size steps = 50)
    {
        const std::vector<std::vector<Real>> loadings(names, std::vector<Real>(1, std::sqrt(0.3)));
        const std::vector<Real> recoveries(names, 0.4);
        if (tOrder == 0)
        {
            const auto latent = ext::make_shared<GaussianConstantLossLM>(loadings, recoveries,
                                                                         LatentModelIntegrationType::GaussianQuadrature,
                                                                         GaussianCopulaPolicy::initTraits());
            if (homogeneous)
                return ext::make_shared<HomogGaussPoolLossModel>(latent, buckets, max, min, steps);
            return ext::make_shared<IHGaussPoolLossModel>(latent, buckets, max, min, steps);
        }
        TCopulaPolicy::initTraits traits;
        traits.tOrders = std::vector<Integer>(2, tOrder);
        const auto latent = ext::make_shared<TConstantLossLM>(loadings, recoveries,
                                                              LatentModelIntegrationType::GaussianQuadrature, traits);
        if (homogeneous)
            return ext::make_shared<HomogTPoolLossModel>(latent, buckets, max, min, steps);
        return ext::make_shared<IHStudentPoolLossModel>(latent, buckets, max, min, steps);
    }
}

// The fixture's 0-10 % tranche on its LHP model, protection sold at a running 5 % on Actual/360, valued by
// IntegralCDOEngine at steps of three months (engine 0) or of a day (1), or by MidPointCDOEngine (2).
ext::shared_ptr<SyntheticCDO> lhpTranche(const NamesAroundADefault& names,
                                         const Schedule& schedule,
                                         BusinessDayConvention payments,
                                         const Handle<YieldTermStructure>& discountCurve,
                                         Size engine)
{
    const auto basket = names.basket(0.0, 0.1);
    basket->setLossModel(names.lhpModel());
    auto cdo = ext::make_shared<SyntheticCDO>(basket, Protection::Seller, schedule, 0.0, 0.05, Actual360(), payments);
    if (engine == 2)
        cdo->setPricingEngine(ext::make_shared<MidPointCDOEngine>(discountCurve));
    else
        cdo->setPricingEngine(ext::make_shared<IntegralCDOEngine>(discountCurve, engine == 0 ? 3 * Months : 1 * Days));
    return cdo;
}

const char* const lhpTrancheEngines[] = {"integral engine at steps of 3M", "integral engine at steps of a day",
                                         "mid-point engine"};

BOOST_AUTO_TEST_CASE(testEnginesBetweenAPaymentAndALaterAccrualEnd)
{
    BOOST_TEST_MESSAGE("Testing the CDO engines between a coupon's payment and its later accrual end...");

    /* Under Preceding payments the coupon from 2007-06-01, which accrues to Saturday 09-01, is paid on Friday 08-31;
       under Unadjusted ones it's paid on its accrual end. The protection runs to the accrual end whenever the coupon
       is paid (#276), so the protection and the expected tranche losses the engines report are the same under both,
       on the day of the early payment too (#329). That day the coupon has been paid and has no premium left, so the
       premium is the one of the coupons from 09-01. The fourth name defaulted in 2006, so every expected loss includes
       what the basket has lost already. Until #329's fix both engines left the coupon out once it was paid: on 08-31
       under Preceding payments the protection, and the losses reported, started on 09-01. */
    const NamesAroundADefault names(true, false);
    for (const Date& today : {Date(30, August, 2007), Date(31, August, 2007), Date(1, September, 2007)})
    {
        Settings::instance().evaluationDate() = today;
        const Handle<YieldTermStructure> discountCurve(ext::make_shared<FlatForward>(today, 0.05, Actual360()));
        for (Size engine = 0; engine < 3; ++engine)
        {
            BOOST_TEST_CONTEXT("today " << today << ", " << lhpTrancheEngines[engine])
            {
                const auto preceding = lhpTranche(names, weekendAccrualEnds(), Preceding, discountCurve, engine);
                const auto unadjusted = lhpTranche(names, weekendAccrualEnds(), Unadjusted, discountCurve, engine);
                BOOST_CHECK_EQUAL(preceding->protectionValue(), unadjusted->protectionValue());
                const std::vector<Real>& losses = preceding->expectedTrancheLoss();
                const std::vector<Real>& unadjustedLosses = unadjusted->expectedTrancheLoss();
                BOOST_CHECK_EQUAL_COLLECTIONS(losses.begin(), losses.end(), unadjustedLosses.begin(),
                                              unadjustedLosses.end());
                if (today == Date(31, August, 2007))
                {
                    const Schedule fromSeptember =
                        unadjustedQuarterly(Date(1, September, 2007), Date(1, September, 2011));
                    BOOST_CHECK_EQUAL(
                        preceding->premiumValue(),
                        lhpTranche(names, fromSeptember, Preceding, discountCurve, engine)->premiumValue());
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testTrancheBetweenItsLastPaymentAndItsMaturity)
{
    BOOST_TEST_MESSAGE("Testing a CDO tranche between its last payment and its maturity...");

    /* The last coupon accrues to Saturday 2007-09-01, the tranche's maturity, and under Preceding payments it's paid on
       Friday 08-31. Its protection runs to its accrual end (#329), so the tranche lives until its maturity under both
       conventions, and its protection is the same under both, on the day of the early payment too (#334). On its
       maturity it has expired under both. Until #334's fix it expired on its last payment, so on 08-31 under Preceding
       payments it was worth nothing. */
    const NamesAroundADefault names(true, false);
    const Schedule toSeptember = unadjustedQuarterly(Date(1, September, 2006), Date(1, September, 2007));
    for (const Date& today : {Date(30, August, 2007), Date(31, August, 2007), Date(1, September, 2007)})
    {
        Settings::instance().evaluationDate() = today;
        const Handle<YieldTermStructure> discountCurve(ext::make_shared<FlatForward>(today, 0.05, Actual360()));
        const bool expired = today == Date(1, September, 2007);
        for (Size engine = 0; engine < 3; ++engine)
        {
            BOOST_TEST_CONTEXT("today " << today << ", " << lhpTrancheEngines[engine])
            {
                const auto preceding = lhpTranche(names, toSeptember, Preceding, discountCurve, engine);
                const auto unadjusted = lhpTranche(names, toSeptember, Unadjusted, discountCurve, engine);
                BOOST_CHECK_EQUAL(preceding->isExpired(), expired);
                BOOST_CHECK_EQUAL(unadjusted->isExpired(), expired);
                BOOST_CHECK_EQUAL(preceding->protectionValue(), unadjusted->protectionValue());
                if (!expired)
                    BOOST_CHECK_GT(preceding->protectionValue(), 0.0);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testEnginesOnADiscountCurveDatedAfterToday)
{
    BOOST_TEST_MESSAGE("Testing the CDO engines on a discount curve dated after today...");

    /* A discount curve dated after today, as one built with settlement days, doesn't discount before its reference
       date. Both engines run each coupon's period from the later of its accrual start and today, and discount the
       losses in it no earlier than that date (#333). So they price on such a curve as on one from today that doesn't
       discount up to that date and discounts as it does after. Here the curve is dated two TARGET business days after
       today. The coupon from 2007-06-01 accrues to Saturday 09-01, and it's paid on Monday 09-03 under Following
       payments and on Friday 08-31 under Preceding ones; on the shorter schedule it's the last. Until #333's fix
       MidPointCDOEngine ran its periods from the curve's date too: a coupon whose accrual ended before that date took
       its losses up to it, after the contract's end on the shorter schedule, and the period across it took its losses
       as of the middle of what was left after it. On 05-31 under both conventions, on 08-30 under Preceding payments
       and from 08-31 on under Following ones, a coupon is paid after today but before the curve's date: both engines
       count its premium as paid on that date (#328), and until #328's fix they threw. */
    const NamesAroundADefault names(true, false);
    const std::pair<BusinessDayConvention, Date> valuations[] = {
        {Following, Date(31, May, 2007)},      {Preceding, Date(31, May, 2007)},
        {Following, Date(30, August, 2007)},   {Preceding, Date(30, August, 2007)},
        {Following, Date(31, August, 2007)},   {Preceding, Date(31, August, 2007)},
        {Following, Date(1, September, 2007)}, {Preceding, Date(1, September, 2007)},
        {Following, Date(2, September, 2007)}, {Preceding, Date(2, September, 2007)}};
    const Schedule schedules[] = {weekendAccrualEnds(),
                                  unadjustedQuarterly(Date(1, September, 2006), Date(1, September, 2007))};
    for (const auto& [payments, today] : valuations)
    {
        Settings::instance().evaluationDate() = today;
        const Date curveDate = TARGET().advance(today, 2, Days);
        const Handle<YieldTermStructure> onTheCurve(ext::make_shared<FlatForward>(curveDate, 0.05, Actual360()));
        const Handle<YieldTermStructure> fromToday(
            ext::make_shared<ForwardCurve>(std::vector<Date>{today, curveDate, Date(1, September, 2012)},
                                           std::vector<Rate>{0.0, 0.0, 0.05}, Actual360()));
        for (const Schedule& schedule : schedules)
        {
            for (Size engine = 0; engine < 3; ++engine)
            {
                BOOST_TEST_CONTEXT("payments " << payments << ", today " << today << ", schedule to "
                                               << schedule.endDate() << ", " << lhpTrancheEngines[engine])
                {
                    const auto figures = [&](const Handle<YieldTermStructure>& discountCurve)
                    {
                        const auto tranche = lhpTranche(names, schedule, payments, discountCurve, engine);
                        return std::vector<Real>{tranche->premiumValue(), tranche->protectionValue(), tranche->NPV()};
                    };
                    std::vector<Real> values;
                    BOOST_CHECK_NO_THROW(values = figures(onTheCurve));
                    const std::vector<Real> expected = figures(fromToday);
                    for (Size k = 0; k < values.size(); ++k)
                        BOOST_CHECK_CLOSE_FRACTION(values[k], expected[k], 1.0e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testEnginesOnAPaymentBeforeTheDiscountCurveDate)
{
    BOOST_TEST_MESSAGE("Testing the CDO engines on a payment before the discount curve's reference date...");

    /* On Thursday 2007-08-30 the discount curve is dated two TARGET business days later, on Monday 09-03. The last
       coupon accrues to Saturday 09-01 and is paid on 09-03 under Following payments, and on Friday 08-31, before the
       curve's date, under Preceding ones. Both engines count a premium paid before that date as paid on it, as they
       count the protection over those days (#328), so the tranche is worth the same under both conventions, to the
       bit. Until #328's fix both engines threw under Preceding payments, as the curve doesn't discount before its
       date. */
    const NamesAroundADefault names(true, false);
    Settings::instance().evaluationDate() = Date(30, August, 2007);
    const Handle<YieldTermStructure> discountCurve(
        ext::make_shared<FlatForward>(Date(3, September, 2007), 0.05, Actual360()));
    const Schedule toSeptember = unadjustedQuarterly(Date(1, September, 2006), Date(1, September, 2007));
    for (Size engine = 0; engine < 3; ++engine)
    {
        BOOST_TEST_CONTEXT(lhpTrancheEngines[engine])
        {
            const auto following = lhpTranche(names, toSeptember, Following, discountCurve, engine);
            const auto preceding = lhpTranche(names, toSeptember, Preceding, discountCurve, engine);
            Real premium = Null<Real>(), protection = Null<Real>();
            BOOST_CHECK_NO_THROW(premium = preceding->premiumValue());
            BOOST_CHECK_NO_THROW(protection = preceding->protectionValue());
            BOOST_CHECK_EQUAL(premium, following->premiumValue());
            BOOST_CHECK_EQUAL(protection, following->protectionValue());
        }
    }
}

BOOST_AUTO_TEST_CASE(testPoolModelsIntegrateTFactorsOverTheirTails)
{
    BOOST_TEST_MESSAGE("Testing that the pool models integrate t factors over their tails...");

    /* The pool models integrated their factor by the midpoint rule on [-5, 5] in the factor itself. That leaves out
       3.2e-3 of a t3 factor's mass and 1.3e-3 of a t5 one's, and the loss distribution counted what it left out as a
       loss beyond every bucket. On [-5, 5] in 50 steps, ten names' expected loss by a year came out 41 % high on t3
       factors and 18 % on t5 ones, where 60 p is exact (#259). The rule's bounds and steps are now in the factor's
       normal quantile, and [-5, 5] leaves out 5.7e-7 of any factor's mass. What is left is the rule's, 4e-5 of p on t3
       factors, now that the buckets are out of the tranche's loss (#260). */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const Date d = today + 1 * Years;
    const NamesAtOnePercent names(today, std::vector<Real>(10, 10.0), 0.01);
    const Real exact = 60.0 * FlatHazardRate(today, makeQuoteHandle(0.01), Actual365Fixed()).defaultProbability(d);
    for (Integer tOrder : {0, 3, 5})
    {
        for (bool homogeneous : {true, false})
        {
            BOOST_TEST_CONTEXT((tOrder == 0 ? std::string("Gaussian") : "t" + std::to_string(tOrder))
                               << (homogeneous ? " factor, homogeneous model" : " factor, inhomogeneous model"))
            {
                const auto basket = names.basket(today, poolModel(tOrder, homogeneous, 10, 12000));
                BOOST_CHECK_SMALL(basket->expectedTrancheLoss(d) / exact - 1.0, 1.0e-4);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testPoolModelsTakeTheirBoundsInTheNormalQuantile)
{
    BOOST_TEST_MESSAGE("Testing that the pool models take their bounds in the factor's normal quantile...");

    /* On t factors the bounds and steps of the pool models' rule are in the factor's normal quantile u (#259). Past
       |u| of about 37.5, Phi(-|u|) underflows and the factor's quantile overflows, so the nodes there, whose weights
       are below 1e-305, are skipped. [-40, 40] in 800 steps has [-8.5, 8.5]'s 170 nodes inside it, and its other
       ones hold 1.9e-17 of the mass; in the factor itself, the two rules differed by the factor's tails. Now that a
       tranche's expected loss is integrated node by node (#260), the two rules agree to about 1e-14. */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const Date d = today + 1 * Years;
    const NamesAtOnePercent names(today, std::vector<Real>(100, 1.0), 0.01);
    for (Integer tOrder : {3, 5})
    {
        for (bool homogeneous : {true, false})
        {
            for (const auto& [a, b] : std::vector<std::pair<Real, Real>>{{0.03, 0.06}, {0.06, 0.10}, {0.10, 1.0}})
            {
                BOOST_TEST_CONTEXT("t" << tOrder << (homogeneous ? ", homogeneous" : ", inhomogeneous")
                                       << " model, tranche [" << a << ", " << b << "]")
                {
                    const Real wide =
                        names.basket(today, poolModel(tOrder, homogeneous, 100, 200, 40.0, -40.0, 800), a, b)
                            ->expectedTrancheLoss(d);
                    const Real narrow =
                        names.basket(today, poolModel(tOrder, homogeneous, 100, 200, 8.5, -8.5, 170), a, b)
                            ->expectedTrancheLoss(d);
                    BOOST_CHECK_SMALL(wide / narrow - 1.0, 1.0e-12);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testPoolModelsTrancheLossOnTheirRule)
{
    BOOST_TEST_MESSAGE("Testing the pool models' expected tranche losses on their own factor rule...");

    /* The pool models took a tranche's expected loss from the excess probabilities of their integrated loss
       distribution, a sum that counts each loss as reaching the top of its bucket. On Hull-White's pool at 200
       buckets the senior tranche's came out 16 % high by five years, and the others up to 0.39 % (#260). They now
       integrate, node by node, the tranche's expected loss given the factor: the homogeneous model from the
       probability of each number of defaults, the inhomogeneous one at each bucket's average loss, which on names of
       equal losses and buckets narrower than one loss is that loss. Both are then the binomial loss integrated by the
       same rule, [-5, 5] in 15 steps of a Gaussian factor. */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const Date d = today + 5 * Years;
    const Size n = 100;
    const Real rho = 0.3, recovery = 0.4;
    const NamesAtOnePercent names(today, std::vector<Real>(n, 1.0), 0.01);
    const Probability p = FlatHazardRate(today, makeQuoteHandle(0.01), Actual365Fixed()).defaultProbability(d);
    const Real threshold = InverseCumulativeNormal::standard_value(p);
    const CumulativeNormalDistribution Phi;
    const NormalDistribution phi;
    const std::vector<std::pair<Real, Real>> tranches = {{0.0, 0.03}, {0.03, 0.06}, {0.06, 0.10}, {0.10, 1.0}};
    std::vector<Real> reference(tranches.size(), 0.0);
    const Size steps = 15;
    const Real h = 10.0 / steps;
    for (Size i = 0; i < steps; ++i)
    {
        const Real m = -5.0 + (i + 0.5) * h;
        const Real q = Phi((threshold - std::sqrt(rho) * m) / std::sqrt(1.0 - rho));
        std::vector<Real> defaults(n + 1, 0.0);
        defaults[0] = 1.0;
        for (Size name = 0; name < n; ++name)
        {
            for (Size k = name + 1; k > 0; --k)
                defaults[k] = defaults[k] * (1.0 - q) + defaults[k - 1] * q;
            defaults[0] *= 1.0 - q;
        }
        for (Size t = 0; t < tranches.size(); ++t)
        {
            const Real attachment = tranches[t].first * n, width = (tranches[t].second - tranches[t].first) * n;
            Real loss = 0.0;
            for (Size k = 0; k <= n; ++k)
                loss += defaults[k] * std::min(std::max(k * (1.0 - recovery) - attachment, 0.0), width);
            reference[t] += h * phi(m) * loss;
        }
    }
    const auto latent = ext::make_shared<GaussianConstantLossLM>(
        std::vector<std::vector<Real>>(n, std::vector<Real>(1, std::sqrt(rho))), std::vector<Real>(n, recovery),
        LatentModelIntegrationType::GaussianQuadrature, GaussianCopulaPolicy::initTraits());
    for (bool homogeneous : {true, false})
    {
        for (Size t = 0; t < tranches.size(); ++t)
        {
            BOOST_TEST_CONTEXT((homogeneous ? "homogeneous" : "inhomogeneous")
                               << " model, tranche [" << tranches[t].first << ", " << tranches[t].second << "]")
            {
                ext::shared_ptr<DefaultLossModel> model;
                if (homogeneous)
                    model = ext::make_shared<HomogGaussPoolLossModel>(latent, 200, 5.0, -5.0, steps);
                else
                    model = ext::make_shared<IHGaussPoolLossModel>(latent, 200, 5.0, -5.0, steps);
                const auto basket = names.basket(today, model, tranches[t].first, tranches[t].second);
                BOOST_CHECK_SMALL(basket->expectedTrancheLoss(d) / reference[t] - 1.0, 1.0e-12);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testHullWhiteBucketingFillsItsTopBucket)
{
    BOOST_TEST_MESSAGE("Testing that Hull-White bucketing puts a loss below its maximum in its top bucket...");

    /* LossDistBucketing looked for a loss's bucket only up to its top bucket's lower edge, so no loss landed in the
       top bucket, and every loss in it left the grid, to be counted as one at the maximum (#323). One name losing
       3.25 with probability 0.3, on [0, 4] in four buckets: the top bucket holds 0.3 at 3.25. A loss of 3.5, the top
       bucket's middle, where trancheExpectedValue, which takes each bucket at its middle, is exact: a 1-4 tranche's
       expected loss is 0.3 times 2.5, where the loss counted at the maximum gave 0.3 times 3. A loss equal to the
       maximum still leaves the grid. */
    const LossDistBucketing bucketing(4, 4.0);
    const Size bottom = 0, top = 3;
    Distribution below = bucketing(std::vector<Real>(1, 3.25), std::vector<Real>(1, 0.3));
    BOOST_CHECK_SMALL(below.density(bottom) * below.dx(bottom) - 0.7, 1.0e-15);
    BOOST_CHECK_SMALL(below.density(top) * below.dx(top) - 0.3, 1.0e-15);
    BOOST_CHECK_SMALL(below.average(top) - 3.25, 1.0e-15);
    BOOST_CHECK_SMALL(below.cumulativeDensity(4.0) - 1.0, 1.0e-15);
    Distribution middle = bucketing(std::vector<Real>(1, 3.5), std::vector<Real>(1, 0.3));
    BOOST_CHECK_SMALL(middle.trancheExpectedValue(1.0, 4.0) - 0.75, 1.0e-15);
    Distribution atTheMaximum = bucketing(std::vector<Real>(1, 4.0), std::vector<Real>(1, 0.3));
    BOOST_CHECK_SMALL(atTheMaximum.density(top) * atTheMaximum.dx(top), 1.0e-15);
    BOOST_CHECK_SMALL(atTheMaximum.cumulativeDensity(4.0) - 0.7, 1.0e-15);
    BOOST_CHECK_SMALL(atTheMaximum.trancheExpectedValue(1.0, 4.0) - 0.9, 1.0e-15);
}

BOOST_AUTO_TEST_CASE(testInhomogeneousPoolModelOnUnequalLosses)
{
    BOOST_TEST_MESSAGE("Testing the inhomogeneous pool model's expected tranche losses on names of unequal losses...");

    /* Where a bucket holds several losses, the inhomogeneous model takes them at their average, and its bucketing
       moves them as one, so some can land on the other side of the tranche's attachment or detachment from their own
       losses (#260). On twelve names of unequal losses, against the 4,096 sets of defaults counted on the model's
       rule, at 200 buckets the 0-12, 5-17 and 11.3-31 % tranches' expected losses are the reference's to rounding,
       and the 20-50 % tranche's is 6.6e-7 low, from probability carried across its attachment. At other recovery
       rates it is more: between 0.38 and 0.42, up to 8.5e-8 on the 11.3-31 % tranche and 5.3e-4 on the 20-50 %
       (#475). Until #323 no loss landed in the top bucket, and every loss there was counted as one at the detachment:
       four names lose 6.174 together, just below the 5-17 % tranche's detachment of 6.1914, and that tranche came out
       2.8e-5 high by five years. The excess probabilities used before #260 gave up to 10 %. */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const Size n = 12;
    const Real rho = 0.3, recovery = 0.4;
    std::vector<Real> notionals;
    for (Size i = 0; i < n; ++i)
        notionals.push_back(1.0 + 0.37 * i);
    const Real total = std::accumulate(notionals.begin(), notionals.end(), 0.0);
    const NamesAtOnePercent names(today, notionals, 0.01);
    const auto latent = ext::make_shared<GaussianConstantLossLM>(
        std::vector<std::vector<Real>>(n, std::vector<Real>(1, std::sqrt(rho))), std::vector<Real>(n, recovery),
        LatentModelIntegrationType::GaussianQuadrature, GaussianCopulaPolicy::initTraits());
    const CumulativeNormalDistribution Phi;
    const NormalDistribution phi;
    /* at 200 buckets over each detachment the 5-17 and 11.3-31 % tranches attach inside a bucket, the 20-50 % one at
       a bucket's edge; the bounds are over what the model gives, about 1e-14 for the first three and 6.6e-7 for the
       last, where #323's top bucket gave 2.8e-5 */
    const std::vector<std::tuple<Real, Real, Real>> tranches = {
        {0.0, 0.12, 1.0e-12}, {0.05, 0.17, 1.0e-12}, {0.113, 0.31, 1.0e-12}, {0.2, 0.5, 1.0e-6}};
    for (Integer years : {1, 5})
    {
        const Date d = today + years * Years;
        const Probability p = FlatHazardRate(today, makeQuoteHandle(0.01), Actual365Fixed()).defaultProbability(d);
        const Real threshold = InverseCumulativeNormal::standard_value(p);
        for (const auto& [a, b, tolerance] : tranches)
        {
            BOOST_TEST_CONTEXT("tranche [" << a << ", " << b << "] by " << years << (years == 1 ? " year" : " years"))
            {
                // the rule the model is given, [-5, 5] in 50 steps
                Real reference = 0.0;
                const Real h = 0.2;
                for (Size i = 0; i < 50; ++i)
                {
                    const Real m = -5.0 + (i + 0.5) * h;
                    const Real q = Phi((threshold - std::sqrt(rho) * m) / std::sqrt(1.0 - rho));
                    Real loss = 0.0;
                    for (unsigned long set = 0; set < (1UL << n); ++set)
                    {
                        Real probability = 1.0, amount = 0.0;
                        for (Size name = 0; name < n; ++name)
                        {
                            if ((set & (1UL << name)) != 0U)
                            {
                                probability *= q;
                                amount += notionals[name] * (1.0 - recovery);
                            }
                            else
                                probability *= 1.0 - q;
                        }
                        loss += probability * std::min(std::max(amount - a * total, 0.0), (b - a) * total);
                    }
                    reference += h * phi(m) * loss;
                }
                const auto basket =
                    names.basket(today, ext::make_shared<IHGaussPoolLossModel>(latent, 200, 5.0, -5.0, 50), a, b);
                BOOST_CHECK_SMALL(basket->expectedTrancheLoss(d) / reference - 1.0, tolerance);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testPoolModelsOnTheirDefaultRule)
{
    BOOST_TEST_MESSAGE("Testing the pool models' expected tranche losses on their default factor rule...");

    /* The pool models' rule defaulted to [-5, 5] in 50 steps of the factor's normal quantile u. At a low correlation a
       senior tranche takes its losses at short horizons beyond u = -5: on a Gaussian factor at 0.1, 100 names at
       hazard 1 %, the 10-100 % tranche's expected loss by a year came out 4.0 % low, and the 6-10 % tranche's 0.12 %
       low. On t3 factors at 0.3 a step of 0.2 put the 6-10 % tranche's 1.8 % high and the 10-100 % tranche's 0.31 %
       low. The default is now [-8.5, 8.5] in 170 steps (#278), within 3.3e-10 of the references on the Gaussian factor
       and 3.0e-4 on the t3 ones. The references take each tranche's expected loss given the factor from the binomial
       probability of each number of defaults, and integrate it on [-12, 12] in 2400 steps of the Gaussian factor, and
       by the midpoint rule in the t3 factor's probability in 20,000 steps, which shares nothing with the models' rule
       in u. */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const Date d = today + 1 * Years;
    const Size n = 100;
    const Real recovery = 0.4;
    const NamesAtOnePercent names(today, std::vector<Real>(n, 1.0), 0.01);
    const Probability p = FlatHazardRate(today, makeQuoteHandle(0.01), Actual365Fixed()).defaultProbability(d);
    const std::vector<std::pair<Real, Real>> tranches = {{0.06, 0.10}, {0.10, 1.0}};
    // each tranche's expected loss given the factor, at the probability q of each name's default given it
    const auto lossesGiven = [&](Real q)
    {
        std::vector<Real> defaults(n + 1, 0.0);
        defaults[0] = 1.0;
        for (Size name = 0; name < n; ++name)
        {
            for (Size k = name + 1; k > 0; --k)
                defaults[k] = defaults[k] * (1.0 - q) + defaults[k - 1] * q;
            defaults[0] *= 1.0 - q;
        }
        std::vector<Real> losses(tranches.size(), 0.0);
        for (Size t = 0; t < tranches.size(); ++t)
        {
            const Real attachment = tranches[t].first * n, width = (tranches[t].second - tranches[t].first) * n;
            for (Size k = 0; k <= n; ++k)
                losses[t] += defaults[k] * std::min(std::max(k * (1.0 - recovery) - attachment, 0.0), width);
        }
        return losses;
    };
    for (Integer tOrder : {0, 3})
    {
        const Real rho = tOrder == 0 ? 0.1 : 0.3;
        const std::vector<std::vector<Real>> loadings(n, std::vector<Real>(1, std::sqrt(rho)));
        std::vector<Real> reference(tranches.size(), 0.0);
        // a model on the default rule, one for each basket
        std::function<ext::shared_ptr<DefaultLossModel>(bool)> model;
        if (tOrder == 0)
        {
            const auto latent = ext::make_shared<GaussianConstantLossLM>(loadings, std::vector<Real>(n, recovery),
                                                                         LatentModelIntegrationType::GaussianQuadrature,
                                                                         GaussianCopulaPolicy::initTraits());
            const Real threshold = InverseCumulativeNormal::standard_value(p);
            const CumulativeNormalDistribution Phi;
            const NormalDistribution phi;
            const Size steps = 2400;
            const Real h = 24.0 / steps;
            for (Size i = 0; i < steps; ++i)
            {
                const Real m = -12.0 + (i + 0.5) * h;
                const auto losses = lossesGiven(Phi((threshold - std::sqrt(rho) * m) / std::sqrt(1.0 - rho)));
                for (Size t = 0; t < tranches.size(); ++t)
                    reference[t] += h * phi(m) * losses[t];
            }
            model = [latent](bool homogeneous) -> ext::shared_ptr<DefaultLossModel>
            {
                if (homogeneous)
                    return ext::make_shared<HomogGaussPoolLossModel>(latent, 200);
                return ext::make_shared<IHGaussPoolLossModel>(latent, 200);
            };
        }
        else
        {
            TCopulaPolicy::initTraits traits;
            traits.tOrders = std::vector<Integer>(2, tOrder);
            const auto latent = ext::make_shared<TConstantLossLM>(
                loadings, std::vector<Real>(n, recovery), LatentModelIntegrationType::GaussianQuadrature, traits);
            const Real inverse = latent->inverseCumulativeY(p, 0);
            const Size steps = 20000;
            for (Size j = 0; j < steps; ++j)
            {
                const std::vector<Real> m(1, latent->inverseCumulativeDensity((j + 0.5) / steps, 0));
                const auto losses = lossesGiven(latent->conditionalDefaultProbabilityInvP(inverse, 0, m));
                for (Size t = 0; t < tranches.size(); ++t)
                    reference[t] += losses[t] / steps;
            }
            model = [latent](bool homogeneous) -> ext::shared_ptr<DefaultLossModel>
            {
                if (homogeneous)
                    return ext::make_shared<HomogTPoolLossModel>(latent, 200);
                return ext::make_shared<IHStudentPoolLossModel>(latent, 200);
            };
        }
        for (Size t = 0; t < tranches.size(); ++t)
        {
            for (bool homogeneous : {true, false})
            {
                BOOST_TEST_CONTEXT((tOrder == 0 ? "Gaussian factor" : "t3 factors")
                                   << (homogeneous ? ", homogeneous" : ", inhomogeneous") << " model, tranche ["
                                   << tranches[t].first << ", " << tranches[t].second << "]")
                {
                    const auto basket = names.basket(today, model(homogeneous), tranches[t].first, tranches[t].second);
                    BOOST_CHECK_SMALL(basket->expectedTrancheLoss(d) / reference[t] - 1.0,
                                      tOrder == 0 ? 1.0e-8 : 1.0e-3);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSaddlePointTailOnNamesThatLoseAlike)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's tail given the factor on names that lose alike...");

    /* Where names each lose h, the loss given the factor is h times the number of defaults, so P(L >= y) steps at
       every multiple of h, and E[(L - y)^+] bends there. Between the exact regions, above two defaults' loss and up to
       all but two, the tail came from the approximation, which does neither: on #159's pool, 20 names that each lose
       60, at a factor of 0 a year out, it put P(L >= 180) at 0.24 of the count's and P(L > 180) at 21 times it, and
       E[(L - 180)^+] at 4.7 times. It now comes from the number of defaults (#309). Here against the count of defaults
       at a year and at five, at every multiple of h, a double either side of it and halfway to the next, at factors
       across the latent model's range, on #159's pool and on 100 names at 1 % that each lose 6. Where most of the names
       default, the count's probability is 1 less that of the defaults short of the level, which can't pass 1: summed
       from the level up, a double above two defaults' loss, it passed 1 by up to 6e-15 at 2 % to 11 % of the factors
       every 0.01 from -8 to 8, which are checked there too. Up to two defaults' loss the exact region's probability
       can pass 1, by a double (#465). */
    const auto check = [](const std::string& pool, const ext::shared_ptr<GaussianConstantLossLM>& latent,
                          const ext::shared_ptr<SaddlePointTailGivenTheFactor<GaussianCopulaPolicy>>& model,
                          const ext::shared_ptr<Basket>& basket, Real h)
    {
        for (const Date& d : {Date(31, August, 2007), Date(1, September, 2011)})
        {
            std::vector<Real> inverse = basket->remainingProbabilities(d);
            for (Size i = 0; i < inverse.size(); ++i)
                inverse[i] = latent->inverseCumulativeY(inverse[i], i);
            for (Real factor : {-6.0, -4.0, -2.0, -1.0, 0.0, 1.0, 2.0, 4.0, 6.0})
            {
                const std::vector<Real> m(1, factor);
                std::vector<Probability> p;
                for (Size i = 0; i < inverse.size(); ++i)
                    p.push_back(latent->conditionalDefaultProbabilityInvP(inverse[i], i, m));
                const std::vector<Probability> count = DefaultsGivenTheFactor(p).count;
                for (Size k = 1; k + 1 < count.size(); ++k)
                {
                    const Real atom = h * k;
                    for (Real y : {std::nextafter(atom, 0.0), atom, std::nextafter(atom, QL_MAX_REAL), atom + h / 2.0})
                    {
                        Probability over = 0.0;
                        Real excess = 0.0;
                        for (Size j = 0; j < count.size(); ++j)
                        {
                            if (h * j >= y)
                            {
                                over += count[j];
                                excess += count[j] * (h * j - y);
                            }
                        }
                        BOOST_TEST_CONTEXT(pool << ", " << d << ", a factor of " << factor << ", a loss of "
                                                << std::setprecision(17) << y)
                        {
                            const auto tail = model->tailCond(inverse, y, m);
                            if (y > 2.0 * h)
                                BOOST_CHECK_LE(tail.over, 1.0);
                            BOOST_CHECK_SMALL(tail.over - over, 1.0e-12 * over + 1.0e-300);
                            BOOST_CHECK_SMALL(tail.excess - excess, 1.0e-12 * excess + 1.0e-300);
                        }
                    }
                }
            }
            // a double above two defaults' loss, where the defaults short of the level are least likely, at factors
            // every 0.01 across the latent model's range
            const Real y = std::nextafter(2.0 * h, QL_MAX_REAL);
            for (int j = -800; j <= 800; ++j)
            {
                const std::vector<Real> m(1, j / 100.0);
                BOOST_TEST_CONTEXT(pool << ", " << d << ", a factor of " << m[0] << ", a loss of "
                                        << std::setprecision(17) << y)
                {
                    BOOST_CHECK_LE(model->tailCond(inverse, y, m).over, 1.0);
                }
            }
        }
    };

    SharedModelVars vars(0.3);
    Settings::instance().evaluationDate() = vars.today;
    const auto latent = vars.latentModel();
    const auto model = ext::make_shared<SaddlePointTailGivenTheFactor<GaussianCopulaPolicy>>(latent);
    const auto basket = vars.basket(0.0, 1.0);
    basket->setLossModel(model);
    // the basket hands itself to the model as it first calculates, which the model's tail given the factor needs
    BOOST_REQUIRE_EQUAL(basket->remainingTrancheNotional(), 2000.0);
    check("#159's pool", latent, model, basket, 60.0);

    const NamesAtOnePercent hundred(vars.today, std::vector<Real>(100, 10.0), 0.01);
    const auto latent100 = ext::make_shared<GaussianConstantLossLM>(
        std::vector<std::vector<Real>>(100, std::vector<Real>(1, std::sqrt(0.3))), std::vector<Real>(100, 0.4),
        LatentModelIntegrationType::GaussianQuadrature, GaussianCopulaPolicy::initTraits());
    const auto model100 = ext::make_shared<SaddlePointTailGivenTheFactor<GaussianCopulaPolicy>>(latent100);
    const auto basket100 = hundred.basket(vars.today, model100);
    BOOST_REQUIRE_EQUAL(basket100->remainingTrancheNotional(), 1000.0);
    check("100 names", latent100, model100, basket100, 6.0);
}

BOOST_AUTO_TEST_CASE(testSaddlePointTailOnNamesThatLoseAlmostAlike)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's tail given the factor on names whose losses lie doubles apart...");

    /* Losses meant to be equal can come out doubles apart, as N (1 - R) does from rounded N and R. The model takes
       the tail from the number of defaults where the losses of the names that might default lie within 16 QL_EPSILON
       of the smallest (#309): 30 doubles of 60, and not 31. Here 20 names lose 60 to 30 doubles more, or to 31, with
       no recovery, at #159's hazard and loading. On the first, between the exact regions the density is 0 and,
       halfway between multiples of 60, the tail is the count's. Just above the two smallest losses together the
       count lumps the sums of two losses, which lie a few doubles apart there, at twice the smallest: its excess
       falls from the exact one at the join by twice the probability over a double, faster than any distribution's
       can, and is held to the lines through the exact excesses at the joins, as the approximation's is. On the
       second the approximation runs, and its density is positive. */
    SharedModelVars vars(0.3);
    Settings::instance().evaluationDate() = vars.today;
    const auto latent = ext::make_shared<GaussianConstantLossLM>(
        vars.hCorrelation, std::vector<Real>(SharedModelVars::poolSize, 0.0),
        LatentModelIntegrationType::GaussianQuadrature, SharedModelVars::poolSize, GaussianCopulaPolicy::initTraits());
    for (int spread : {30, 31})
    {
        std::vector<Real> notionals;
        for (Size i = 0; i < SharedModelVars::poolSize; ++i)
            notionals.push_back(60.0 + std::ldexp(static_cast<Real>(std::lround(i * spread / 19.0)), -47));
        const auto model = ext::make_shared<SaddlePointTailGivenTheFactor<GaussianCopulaPolicy>>(latent);
        const auto basket = vars.basket(0.0, 1.0, notionals);
        basket->setLossModel(model);
        // the basket hands itself to the model as it first calculates, which the model's tail given the factor needs
        BOOST_REQUIRE_GT(basket->remainingTrancheNotional(), 1200.0);
        BOOST_REQUIRE_EQUAL(notionals.back() - notionals.front(), std::ldexp(static_cast<Real>(spread), -47));
        for (const Date& d : {Date(31, August, 2007), vars.schedule.endDate()})
        {
            std::vector<Real> inverse = basket->remainingProbabilities(d);
            for (Size i = 0; i < inverse.size(); ++i)
                inverse[i] = latent->inverseCumulativeY(inverse[i], i);
            for (Real factor : {-6.0, -4.0, -2.0, 0.0, 2.0, 4.0, 6.0, 8.0})
            {
                const std::vector<Real> m(1, factor);
                BOOST_TEST_CONTEXT(spread << " doubles apart, " << d << ", a factor of " << factor)
                {
                    const Real density = model->probDensityCond(inverse, 150.0, m);
                    if (spread == 31)
                    {
                        BOOST_CHECK_GT(density, 0.0);
                        continue;
                    }
                    BOOST_CHECK_EQUAL(density, 0.0);
                    std::vector<Probability> p;
                    for (Size i = 0; i < inverse.size(); ++i)
                        p.push_back(latent->conditionalDefaultProbabilityInvP(inverse[i], i, m));
                    const std::vector<Probability> count = DefaultsGivenTheFactor(p).count;
                    for (Size k = 1; k < 19; ++k)
                    {
                        const Real y = 60.0 * k + 30.0;
                        Probability over = 0.0;
                        Real excess = 0.0;
                        for (Size j = k + 1; j < count.size(); ++j)
                        {
                            over += count[j];
                            excess += count[j] * (60.0 * j - y);
                        }
                        BOOST_TEST_CONTEXT("a loss of " << y)
                        {
                            const auto tail = model->tailCond(inverse, y, m);
                            BOOST_CHECK_SMALL(tail.over - over, 1.0e-12 * over + 1.0e-300);
                            BOOST_CHECK_SMALL(tail.excess - excess, 1.0e-12 * excess + 1.0e-300);
                        }
                    }
                    // From a level a to the next double, the excess falls by the integral of P(L > y) over them: by
                    // at least P(L >= a + D) D and at most P(L >= a) D. At the joins of the exact regions.
                    const auto limits = model->lossLimitsCond(inverse, m);
                    for (Real a : {limits.certain + limits.smallest + limits.second,
                                   limits.certain + limits.total - limits.smallest - limits.second})
                    {
                        const Real b = std::nextafter(a, QL_MAX_REAL), D = b - a;
                        const auto at = model->tailCond(inverse, a, m), next = model->tailCond(inverse, b, m);
                        const Real fall = at.excess - next.excess, t = 1.0e-12 * std::abs(at.excess) + 1.0e-300;
                        BOOST_TEST_CONTEXT("from " << std::setprecision(17) << a << " to the next double")
                        {
                            BOOST_CHECK_GE(fall, next.over * D - t);
                            BOOST_CHECK_LE(fall, at.over * D + t);
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(testSaddlePointExpectedTrancheLossFromItsTail)
{
    BOOST_TEST_MESSAGE("Testing the saddle point's expected tranche loss from its tail...");

    /* Given the factor, the saddle-point model took a tranche's loss as the expected loss tranched,
       min((E[L] - a)^+, d - a), where it is the tranche's expected loss, E[min((L - a)^+, d - a)] (#262). It now takes
       it as E[(L - a)^+] - E[(L - d)^+], from its tail. On ten names alike that each lose 6 % of the pool, the tail is
       exact up to two defaults' loss (#205), so on tranches below 12 % the model's expected loss is the recursive
       model's, which is exact given the factor on names alike, but for rounding. Tranched, the expected loss was off
       by 6.3 % to 105 % there. On 100 names alike that each lose 0.6 %, a tranche from 3 % to 6 % lay where the tail
       came from the approximation: the model was 1.1 % above the recursive model there, where it was 15 % below. Where
       the names that might default lose alike the tail comes from the number of defaults since #309, and the model is
       the recursive model's there too, but for rounding. The approximation is checked on 100 names of which half lose
       6 and half 6.6, on which the recursive model is exact with its loss unit a tenth of the smaller loss: the model
       is 0.75 % above it there. */
    const Date today(31, August, 2006);
    Settings::instance().evaluationDate() = today;
    const auto latentModels = [](Size n)
    {
        const std::vector<std::vector<Real>> loadings(n, std::vector<Real>(1, std::sqrt(0.3)));
        const std::vector<Real> recoveries(n, 0.4);
        TCopulaPolicy::initTraits t3;
        t3.tOrders = std::vector<Integer>(2, 3);
        return std::make_pair(ext::make_shared<GaussianConstantLossLM>(loadings, recoveries,
                                                                       LatentModelIntegrationType::GaussianQuadrature,
                                                                       GaussianCopulaPolicy::initTraits()),
                              ext::make_shared<TConstantLossLM>(loadings, recoveries,
                                                                LatentModelIntegrationType::GaussianQuadrature, t3));
    };
    const auto check = [&](const NamesAtOnePercent& names, const std::string& copula,
                           const ext::shared_ptr<DefaultLossModel>& saddlePoint,
                           const ext::shared_ptr<DefaultLossModel>& recursive, const Date& d, Real attachment,
                           Real detachment, Real tolerance)
    {
        BOOST_TEST_CONTEXT(names.names.size() << " names, " << copula << ", " << d << ", tranche [" << attachment
                                              << ", " << detachment << "]")
        {
            const Real saddle = names.basket(today, saddlePoint, attachment, detachment)->expectedTrancheLoss(d);
            const Real exact = names.basket(today, recursive, attachment, detachment)->expectedTrancheLoss(d);
            BOOST_CHECK_CLOSE_FRACTION(saddle, exact, tolerance);
        }
    };

    const NamesAtOnePercent ten(today, std::vector<Real>(10, 10.0), 0.01);
    const auto [gaussian, t] = latentModels(10);
    const std::vector<std::pair<Real, Real>> tranches = {{0.0, 0.03}, {0.03, 0.06}, {0.06, 0.09}, {0.09, 0.12}};
    for (const auto& horizon : {Period(1, Years), Period(5, Years)})
    {
        for (const auto& [attachment, detachment] : tranches)
        {
            check(ten, "Gaussian", ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(gaussian),
                  ext::make_shared<RecursiveLossModel<GaussianCopulaPolicy>>(gaussian, 1), today + horizon, attachment,
                  detachment, 1.0e-12);
            check(ten, "t3", ext::make_shared<SaddlePointLossModel<TCopulaPolicy>>(t),
                  ext::make_shared<RecursiveLossModel<TCopulaPolicy>>(t, 1), today + horizon, attachment, detachment,
                  1.0e-12);
        }
    }

    const NamesAtOnePercent hundred(today, std::vector<Real>(100, 10.0), 0.01);
    const auto gaussian100 = latentModels(100).first;
    check(hundred, "Gaussian", ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(gaussian100),
          ext::make_shared<RecursiveLossModel<GaussianCopulaPolicy>>(gaussian100, 1), today + 1 * Years, 0.03, 0.06,
          1.0e-12);
    std::vector<Real> tenAndEleven;
    for (Size i = 0; i < 100; ++i)
        tenAndEleven.push_back(i % 2 == 0 ? 10.0 : 11.0);
    const NamesAtOnePercent mixed(today, tenAndEleven, 0.01);
    check(mixed, "Gaussian", ext::make_shared<SaddlePointLossModel<GaussianCopulaPolicy>>(gaussian100),
          ext::make_shared<RecursiveLossModel<GaussianCopulaPolicy>>(gaussian100, 10), today + 1 * Years, 0.03, 0.06,
          0.02);
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
