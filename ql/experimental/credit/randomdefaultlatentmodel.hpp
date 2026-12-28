/* -*- mode: c++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

/*
 Copyright (C) 2008 Roland Lichters
 Copyright (C) 2009, 2014 Jose Aparicio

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

#ifndef quantlib_randomdefault_latent_model_hpp
#define quantlib_randomdefault_latent_model_hpp

#include <ql/experimental/credit/basket.hpp>
#include <ql/experimental/credit/constantlosslatentmodel.hpp>
#include <ql/experimental/credit/defaultlossmodel.hpp>
#include <ql/experimental/math/gaussiancopulapolicy.hpp>
#include <ql/experimental/math/latentmodel.hpp>
#include <ql/experimental/math/tcopulapolicy.hpp>
#include <ql/math/beta.hpp>
#include <ql/math/randomnumbers/mt19937uniformrng.hpp>
#include <ql/math/randomnumbers/sobolrsg.hpp>
#include <ql/math/solvers1d/brent.hpp>
#include <ql/math/statistics/histogram.hpp>
#include <ql/math/statistics/riskstatistics.hpp>
#include <algorithm>
#include <bit>
#include <tuple>
#include <utility>
#include <vector>

/* Intended to replace
    ql\experimental\credit\randomdefaultmodel.Xpp
*/

namespace QuantLib
{

    /*! Simulation event trait class template forward declaration.
    Each latent model will be modelling different entities according to the
    meaning of the model function which depends on the random \$ Y_i\$
    variables. Still the generation of the factors and variables it is common to
    any model. Only within a given transformation function the model and event
    generated becomes concrete.

    However here these simulations are already made specific to a default event.
    Yet other variables contingent to default can be modelled (recovery,
    market...) So we are placed in a less generic stage where default is
    modelled possibly jointly with other unespecified magnitudes.

    Another role of this trait class is to compact in memory the simulation
    data. The statistic post processing needs to have the results stored in
    memory and simulations can not be consumed at generation time, typically
    because some statistics are conditional on others (e.g. ESF) or/and
    parametric (percentile, etc...)

    Simulation events do not derive from each other, and they are specialized
    for each type; duck typing applies for variable names (see the statistic
    methods)
    */
    // replaces class Loss
    template <class simEventOwner>
    struct simEvent;

    namespace detail
    {
        //! The most names whose shares of a tranche's loss are averaged over their orders
        constexpr Size maxSameDayNamesToAverage = 16;

        /*! What names defaulting on the same day each add to a tranche's
            loss, from the portfolio's loss before that day, into \c shares.

            The tranche's loss is the part of the portfolio's loss over the
            attachment, up to the detachment. Defaults are simulated to the
            day, so nothing orders the day's defaults, and each name takes its
            increment averaged over their orders: its Shapley value in the
            tranche's loss. Where the day's losses take the portfolio's loss
            across neither the attachment nor the detachment, every order
            gives each name the same increment, and the names take theirs in
            turn. Names with no loss take nothing, and names with the same
            loss share equally. Past maxSameDayNamesToAverage names whose
            losses differ, the subsets to average over get too many, and the
            names share in proportion to their losses (#209).
        */
        inline void sameDayTrancheLosses(Real lossBefore,
                                         const std::vector<Real>& losses,
                                         Real attachment,
                                         Real detachment,
                                         std::vector<Real>& shares)
        {
            const auto tranched = [=](Real portfolioLoss)
            { return std::min(std::max(portfolioLoss - attachment, 0.0), detachment - attachment); };

            shares.resize(losses.size());
            Real total = 0.0;
            Size names = 0;
            for (Real loss : losses)
            {
                if (loss != 0.0)
                {
                    total += loss;
                    ++names;
                }
            }
            const Real lossAfter = lossBefore + total;
            const bool acrossTheAttachment = lossBefore < attachment && attachment < lossAfter;
            const bool acrossTheDetachment = lossBefore < detachment && detachment < lossAfter;
            if (names < 2 || (!acrossTheAttachment && !acrossTheDetachment))
            {
                Real portfolioLoss = lossBefore;
                for (Size i = 0; i < losses.size(); ++i)
                {
                    const Real before = tranched(portfolioLoss);
                    portfolioLoss += losses[i];
                    shares[i] = tranched(portfolioLoss) - before;
                }
                return;
            }

            shares.assign(losses.size(), 0.0);
            std::vector<Size> losing;
            for (Size i = 0; i < losses.size(); ++i)
            {
                if (losses[i] != 0.0)
                    losing.push_back(i);
            }
            const Real increment = tranched(lossAfter) - tranched(lossBefore);
            const bool alike =
                std::all_of(losing.begin(), losing.end(), [&](Size i) { return losses[i] == losses[losing.front()]; });
            if (alike || names > maxSameDayNamesToAverage)
            {
                for (Size i : losing)
                    shares[i] = alike ? increment / Real(names) : increment * losses[i] / total;
                return;
            }

            // the tranche's loss once each subset of the names has defaulted
            const Size subsets = Size(1) << names;
            std::vector<Real> tranchedLoss(subsets);
            tranchedLoss[0] = lossBefore;
            for (Size subset = 1; subset < subsets; ++subset)
            {
                const Size lowest = subset & (~subset + 1);
                tranchedLoss[subset] = tranchedLoss[subset ^ lowest] + losses[losing[Size(std::countr_zero(lowest))]];
            }
            for (Real& loss : tranchedLoss)
                loss = tranched(loss);

            // the share of the orders in which a name follows a given s of the others: s! (n - 1 - s)! / n!
            std::vector<Real> weight(names);
            weight[0] = 1.0 / Real(names);
            for (Size s = 1; s < names; ++s)
                weight[s] = weight[s - 1] * Real(s) / Real(names - s);

            for (Size j = 0; j < names; ++j)
            {
                const Size name = Size(1) << j;
                Real share = 0.0;
                for (Size subset = 0; subset < subsets; ++subset)
                {
                    if ((subset & name) == 0)
                        share +=
                            weight[Size(std::popcount(subset))] * (tranchedLoss[subset | name] - tranchedLoss[subset]);
                }
                shares[losing[j]] = share;
            }
        }
    }


    /*! Base class for latent model monte carlo simulation. Independent of the
    copula type and the generator.
    Generates the factors and variable samples and determines event threshold
    but it is not responsible for actual event specification; thats the derived
    classes responsibility according to what they model.
    Derived classes need mainly to implement nextSample (Worker::nextSample in
    the multithreaded version) to compute the simulation event generated, if
    any, from the latent variables sample. They also have the accompanying
    event trait to specify.
    */
    /* CRTP used for performance to avoid virtual table resolution in the Monte
    Carlo. Not only in sample generation but access; quite an amount of time can
    go into statistics computation, for a portfolio of tens of thousands
    positions that part of the problem will be starting to overtake the
    simulation costs.

    \todo: someone with sound experience on cache misses look into this, the
    statistics will be getting memory in and out of the cpu heavily and it
    might be possible to get performance out of that.
    \todo: parallelize the statistics computation, things like Var/ESF splits
    are very expensive.
    \todo: consider another design, taking the statistics outside the models.
    */
    template <template <class, class> class derivedRandomLM, class copulaPolicy, class USNG = SobolRsg>
    class RandomLM : public virtual LazyObject, public virtual DefaultLossModel
    {
      private:
        // Takes the parents type, all children have the same type, the
        // random generation is performed in this class only.
        typedef typename LatentModel<copulaPolicy>::template FactorSampler<USNG> copulaRNG_type;

      protected:
        RandomLM(Size numFactors, Size numLMVars, copulaPolicy copula, Size nSims, BigNatural seed)
        : seed_(seed), numFactors_(numFactors), numLMVars_(numLMVars), nSims_(nSims), copula_(std::move(copula))
        {
        }

        void update() override
        {
            simsBuffer_.clear();
            // tells the baskets to notify instruments, etc, we are invalid
            LazyObject::update();
        }

        /* What's simulated depends on the credit curves of the basket's names. A
        curve stays registered when the basket leaves, at the cost of a simulation
        if it moves: this can run as a curve notifies, and unregistering then could
        erase from the set it's going through.
        */
        void registerWithCurves()
        {
            const ext::shared_ptr<Pool>& pool = basket_->pool();
            for (const std::string& name : pool->names())
                registerWith(pool->get(name).defaultProbability(pool->defaultKey(name)));
        }

        void performCalculations() const override
        {
            /* Each name's days count from its default curve's reference date, stored as from the earliest of them
            among the names left, so that a day is the same date for every name (#232). */
            const Date today = Settings::instance().evaluationDate();
            horizon_ = today + Period(maxHorizon_, Days);
            origin_ = today;
            const ext::shared_ptr<Pool>& pool = basket_->pool();
            const std::vector<Size>& live = basket_->liveList();
            for (Size i = 0; i < live.size(); i++)
            {
                const Date curveDate = pool->get(pool->names()[live[i]])
                                           .defaultProbability(basket_->defaultKeys()[live[i]])
                                           ->referenceDate();
                if (i == 0 || curveDate < origin_)
                    origin_ = curveDate;
            }
            static_cast<const derivedRandomLM<copulaPolicy, USNG>*>(this)->initDates(); // in update?
            copulasRng_ = ext::make_shared<copulaRNG_type>(copula_, seed_);
            simsBuffer_.clear();
            performSimulations();
        }

        void performSimulations() const
        {
            // Next sequence should determine the event and push it into buffer
            for (Size i = nSims_; i != 0U; i--)
            {
                const std::vector<Real>& sample = copulasRng_->nextSequence().value;
                static_cast<const derivedRandomLM<copulaPolicy, USNG>*>(this)->nextSample(sample);
                // alternatively make call an explicit local method...
            }
        }

        /* Method to access simulation results and avoiding a copy of
        each thread results buffer. PerformCalculations should have been called.
        Here in the monothread version this method is redundant/trivial but
        serves to detach the statistics access to the way the simulations are
        stored.
        */
        const std::vector<simEvent<derivedRandomLM<copulaPolicy, USNG>>>& getSim(const Size iSim) const
        {
            return simsBuffer_[iSim];
        }

        /* Allows statistics to be written generically for fixed and random
        recovery rates. */
        Real getEventRecovery(const simEvent<derivedRandomLM<copulaPolicy, USNG>>& evt) const
        {
            return static_cast<const derivedRandomLM<copulaPolicy, USNG>*>(this)->getEventRecovery(evt);
        }

        //! \name Statistics, DefaultLossModel interface.
        // These are virtual and allow for children-specific optimization and
        //   variance reduction. The virtual table is ok, they are not part
        //   of the simulation.
        //@{
        /*! Returns the probaility of having a given or larger number of
        defaults in the basket portfolio at a given time.

        The paths count each default from its curve's reference date, as the
        latent models do (#232), so for n > 0 it's 0 on or before the
        earliest of those dates among the names left (#207).
        */
        Probability probAtLeastNEvents(Size n, const Date& d) const override;
        /*! One per name, in the pool's order, and 0 for the names that
        defaulted before the evaluation date.
        Defaults are simulated to the day: where the nth default falls among
        names defaulting on the same day, each takes an equal share of the
        path, and the entries add up to probAtLeastNEvents(n, d), so they're
        all 0 on or before the earliest reference date of the default curves
        of the names left, and for n above the names left. Before #251 a
        rank above the pool's names threw where none had defaulted.
        Notice that this statistic suffers from heavy dispersion. To see
        techniques to improve it (not implemented here) see:
        Joshi, M., D. Kainth. 2004. Rapid and accurate development of prices
        and Greeks for nth to default credit swaps in the Li model. Quantitative
        Finance, Vol. 4. Institute of Physics Publishing, London, UK, 266-275
        and:
        Chen, Z., Glasserman, P. 'Fast pricing of basket default swaps' in
        Operations Research Vol. 56, No. 2, March/April 2008, pp. 286-303
        */
        std::vector<Probability> probsBeingNthEvent(Size n, const Date& d) const override;
        /*! The probability of each name being the nth default among the
        names left, and defaulting after d0 and by d. It comes from the paths
        probsBeingNthEvent counts, split the same way among names defaulting
        on the same day, so name by name it's probsBeingNthEvent(n, d) less
        probsBeingNthEvent(n, d0), but for rounding, and the entries add up
        to probAtLeastNEvents(n, d) less probAtLeastNEvents(n, d0). One per
        name, in the pool's order; all 0 for n above the names left, and for
        a period that ends on or before the earliest reference date of their
        default curves. Before #231 the model didn't give it, so
        IntegralNtdEngine threw on it where the names' recoveries differ.
        */
        std::vector<Probability> probsBeingNthEventBetween(Size n, const Date& d0, const Date& d) const override;
        //! Pearsons' default probability correlation.
        Real defaultCorrelation(const Date& d, Size iName, Size jName) const override;
        Real expectedTrancheLoss(const Date& d) const override;
        virtual std::pair<Real, Real> expectedTrancheLossInterval(const Date& d, Probability confidencePerc) const;
        std::map<Real, Probability> lossDistribution(const Date& d) const override;
        virtual Histogram computeHistogram(const Date& d) const;
        Real expectedShortfall(const Date& d, Real percent) const override;
        Real percentile(const Date& d, Real percentile) const override;
        /*! Returns the VaR value for a given percentile and the 95 confidence
        interval of that value. */
        virtual std::tuple<Real, Real, Real> percentileAndInterval(const Date& d, Real percentile) const;
        /*! Distributes the total VaR amount along the portfolio counterparties.
            The passed loss amount is in loss units.

            On each path whose tranche loss is over the amount, each name
            takes what its default adds to the tranche's loss, as a share of
            that loss. Names defaulting on the same day take what their
            defaults add averaged over their orders, as
            detail::sameDayTrancheLosses says (#209).
        */
        std::vector<Real> splitVaRLevel(const Date& date, Real loss) const override;
        /*! Distributes the total VaR amount along the portfolio
            counterparties, as splitVaRLevel does.

            Provides confidence interval for split so that portfolio
            optimization can be performed outside those limits.

            The passed loss amount is in loss units.
        */
        virtual std::vector<std::vector<Real>>
        splitVaRAndError(const Date& date, Real loss, Probability confInterval) const;
        //@}
      public:
        ~RandomLM() override = default;

      private:
        BigNatural seed_;

      protected:
        const Size numFactors_;
        const Size numLMVars_;

        const Size nSims_;

        mutable std::vector<std::vector<simEvent<derivedRandomLM<copulaPolicy, USNG>>>> simsBuffer_;

        mutable copulaPolicy copula_;
        mutable ext::shared_ptr<copulaRNG_type> copulasRng_;

        /* The date the paths' days count from: the earliest reference date of
        the default curves of the names left (#232). Set by each simulation,
        as is the last date the paths reach, maxHorizon_ days after today. */
        mutable Date origin_, horizon_;

        /* Each name's share of the paths whose nth default falls on a day k,
        counted from origin_, with from <= k < to, the names defaulting on
        that day sharing it equally; in the pool's order. */
        std::vector<Probability> nthEventShares(Size n, Natural from, Natural to) const;
        /* Each name's mean recovery on the paths nthEventShares counts it on,
        weighted by its share of each, from the recovery its default drew
        there; 0 where it has no share. In the pool's order. */
        std::vector<Real> nthEventRecoveries(Size n, Natural from, Natural to) const;
        /* Calls f(name, share, event) for each name's share of each path
        nthEventShares counts, with the event of that name's default. */
        template <class F>
        void forEachNthEventShare(Size n, Natural from, Natural to, F f) const;
        /* nthEventRecoveries over a period, with probsBeingNthEventBetween's
        checks and its zeros, for a model whose recoveries are drawn (#250). */
        std::vector<Real> pathRecoveriesBeingNthEventBetween(Size n, const Date& d0, const Date& d) const;

        // Maximum time inversion horizon
        static const Size maxHorizon_ = 4050; // over 11 years
        // Inversion probability limits are computed by children in initdates()
    };


    /* ---- Statistics ---------------------------------------------------  */

    template <template <class, class> class D, class C, class URNG>
    Probability RandomLM<D, C, URNG>::probAtLeastNEvents(Size n, const Date& d) const
    {
        calculate();

        if (n == 0)
            return 1.;
        // the paths' days count from origin_ (#232): no default on or before it (#207)
        if (d <= origin_)
            return 0.;
        // casted to natural to avoid warning, d being after origin_
        Natural val = d.serialNumber() - origin_.serialNumber();

        Real counts = 0.;
        for (Size iSim = 0; iSim < nSims_; iSim++)
        {
            Size simCount = 0;
            const std::vector<simEvent<D<C, URNG>>>& events = getSim(iSim);
            for (Size iEvt = 0; iEvt < events.size(); iEvt++)
                // duck type on the members:
                if (val > events[iEvt].dayFromRef)
                    simCount++;
            if (simCount >= n)
                counts++;
        }
        return counts / nSims_;
        // \todo Provide confidence interval
    }

    template <template <class, class> class D, class C, class URNG>
    template <class F>
    void RandomLM<D, C, URNG>::forEachNthEventShare(Size n, Natural from, Natural to, F f) const
    {
        // (day, name, place on the path) of each default within the time horizon
        std::vector<std::tuple<Size, Size, Size>> namesDefaulting;
        for (Size iSim = 0; iSim < nSims_; iSim++)
        {
            const std::vector<simEvent<D<C, URNG>>>& events = getSim(iSim);
            namesDefaulting.clear();
            for (Size iEvt = 0; iEvt < events.size(); iEvt++)
            {
                if (to > events[iEvt].dayFromRef)
                    namesDefaulting.emplace_back(Size(events[iEvt].dayFromRef), Size(events[iEvt].nameIdx), iEvt);
            }
            if (namesDefaulting.size() >= n)
            {
                // a name defaults once on a path at most, so they sort by day and name
                std::sort(namesDefaulting.begin(), namesDefaulting.end());
                /* The defaults are simulated to the day, so nothing orders
                names defaulting on the same day: where the nth default falls
                among them, each is the nth in an equal share of the orders. */
                const Size day = std::get<0>(namesDefaulting[n - 1]);
                if (day < from)
                    continue;
                Size first = n - 1, last = n;
                while (first > 0 && std::get<0>(namesDefaulting[first - 1]) == day)
                    --first;
                while (last < namesDefaulting.size() && std::get<0>(namesDefaulting[last]) == day)
                    ++last;
                for (Size i = first; i < last; i++)
                    f(std::get<1>(namesDefaulting[i]), 1. / Real(last - first),
                      events[std::get<2>(namesDefaulting[i])]);
            }
        }
    }

    template <template <class, class> class D, class C, class URNG>
    std::vector<Probability> RandomLM<D, C, URNG>::nthEventShares(Size n, Natural from, Natural to) const
    {
        std::vector<Probability> hitsByDate(basket_->size(), 0.);
        forEachNthEventShare(n, from, to,
                             [&](Size iName, Real share, const simEvent<D<C, URNG>>&) { hitsByDate[iName] += share; });
        std::transform(hitsByDate.begin(), hitsByDate.end(), hitsByDate.begin(), [this](Real x) { return x / nSims_; });
        return hitsByDate;
    }

    template <template <class, class> class D, class C, class URNG>
    std::vector<Real> RandomLM<D, C, URNG>::nthEventRecoveries(Size n, Natural from, Natural to) const
    {
        std::vector<Real> shares(basket_->size(), 0.), recoveries(basket_->size(), 0.);
        forEachNthEventShare(n, from, to,
                             [&](Size iName, Real share, const simEvent<D<C, URNG>>& event)
                             {
                                 shares[iName] += share;
                                 recoveries[iName] += share * getEventRecovery(event);
                             });
        for (Size i = 0; i < recoveries.size(); i++)
            if (shares[i] > 0.)
                recoveries[i] /= shares[i];
        return recoveries;
    }

    template <template <class, class> class D, class C, class URNG>
    std::vector<Probability> RandomLM<D, C, URNG>::probsBeingNthEvent(Size n, const Date& d) const
    {
        QL_REQUIRE(n >= 1, "the rank of a default has to be at least 1");
        calculate();
        // no nth default among fewer names left (#251), and the paths' days count from origin_ (#232): no default
        // on or before it (#207)
        if (n > basket_->liveList().size() || d <= origin_)
            return std::vector<Probability>(basket_->size(), 0.);
        // casted to natural to avoid warning, d being after origin_
        return nthEventShares(n, 0, d.serialNumber() - origin_.serialNumber());
        // \todo Provide confidence interval
    }

    template <template <class, class> class D, class C, class URNG>
    std::vector<Probability>
    RandomLM<D, C, URNG>::probsBeingNthEventBetween(Size n, const Date& d0, const Date& d) const
    {
        QL_REQUIRE(n >= 1, "the rank of a default has to be at least 1");
        QL_REQUIRE(d0 <= d, "the period's start, " << d0 << ", is after its end, " << d);
        calculate();
        // the paths' days count from origin_ (#232), with no default on or before it, so a period from before it
        // counts from it
        if (n > basket_->liveList().size() || d <= origin_)
            return std::vector<Probability>(basket_->size(), 0.);
        const Natural from = d0 <= origin_ ? 0 : d0.serialNumber() - origin_.serialNumber();
        return nthEventShares(n, from, d.serialNumber() - origin_.serialNumber());
    }

    template <template <class, class> class D, class C, class URNG>
    std::vector<Real>
    RandomLM<D, C, URNG>::pathRecoveriesBeingNthEventBetween(Size n, const Date& d0, const Date& d) const
    {
        QL_REQUIRE(n >= 1, "the rank of a default has to be at least 1");
        QL_REQUIRE(d0 <= d, "the period's start, " << d0 << ", is after its end, " << d);
        calculate();
        // as probsBeingNthEventBetween
        if (n > basket_->liveList().size() || d <= origin_)
            return std::vector<Real>(basket_->size(), 0.);
        const Natural from = d0 <= origin_ ? 0 : d0.serialNumber() - origin_.serialNumber();
        return nthEventRecoveries(n, from, d.serialNumber() - origin_.serialNumber());
    }


    template <template <class, class> class D, class C, class URNG>
    Real RandomLM<D, C, URNG>::defaultCorrelation(const Date& d, Size iName, Size jName) const
    {
        // a control variate with the probabilities is possible
        calculate();
        Date today = Settings::instance().evaluationDate();

        QL_REQUIRE(d > today, "Date for statistic must be in the future.");
        // the paths' days count from origin_ (#232), which can be after today
        const Date::serial_type val = d.serialNumber() - origin_.serialNumber();

        Real expectedDefiDefj = 0.; // E[1_i 1_j]
        // the rest of magnitudes have known values (probabilities) but that
        //   would distort the simulation results.
        Real expectedDefi = 0.;
        Real expectedDefj = 0.;
        for (Size iSim = 0; iSim < nSims_; iSim++)
        {
            const std::vector<simEvent<D<C, URNG>>>& events = getSim(iSim);
            Real imatch = 0., jmatch = 0.;
            for (Size iEvt = 0; iEvt < events.size(); iEvt++)
            {
                if ((val > events[iEvt].dayFromRef) && (events[iEvt].nameIdx == iName))
                    imatch = 1.;
                if ((val > events[iEvt].dayFromRef) && (events[iEvt].nameIdx == jName))
                    jmatch = 1.;
            }
            expectedDefiDefj += imatch * jmatch;
            expectedDefi += imatch;
            expectedDefj += jmatch;
        }
        expectedDefiDefj = expectedDefiDefj / (nSims_ - 1); // unbiased
        expectedDefi = expectedDefi / nSims_;
        expectedDefj = expectedDefj / nSims_;

        return (expectedDefiDefj - expectedDefi * expectedDefj) /
               std::sqrt((expectedDefi * expectedDefj * (1. - expectedDefi) * (1. - expectedDefj)));
        // \todo Provide confidence interval
    }


    template <template <class, class> class D, class C, class URNG>
    Real RandomLM<D, C, URNG>::expectedTrancheLoss(const Date& d) const
    {
        return expectedTrancheLossInterval(d, 0.95).first;
    }


    template <template <class, class> class D, class C, class URNG>
    std::pair<Real, Real> RandomLM<D, C, URNG>::expectedTrancheLossInterval(const Date& d,
                                                                            Probability confidencePerc) const
    {
        calculate();
        // the paths' days count from origin_ (#232)
        Date::serial_type val = d.serialNumber() - origin_.serialNumber();

        Real attachAmount = basket_->remainingAttachmentAmount();
        Real detachAmount = basket_->remainingDetachmentAmount();

        // Real trancheLoss= 0.;
        GeneralStatistics lossStats;
        for (Size iSim = 0; iSim < nSims_; iSim++)
        {
            const std::vector<simEvent<D<C, URNG>>>& events = getSim(iSim);

            Real portfSimLoss = 0.;
            for (Size iEvt = 0; iEvt < events.size(); iEvt++)
            {
                // if event is within time horizon...
                if (val > static_cast<Date::serial_type>(events[iEvt].dayFromRef))
                {
                    Size iName = events[iEvt].nameIdx;
                    // ...and is contained in the basket.
                    portfSimLoss += basket_->exposure(basket_->names()[iName],
                                                      Date(events[iEvt].dayFromRef + origin_.serialNumber())) *
                                    (1. - getEventRecovery(events[iEvt]));
                }
            }
            lossStats.add(std::min(std::max(portfSimLoss - attachAmount, 0.), detachAmount - attachAmount));
        }
        return std::make_pair(lossStats.mean(), lossStats.errorEstimate() * InverseCumulativeNormal::standard_value(
                                                                                0.5 * (1. + confidencePerc)));
    }


    template <template <class, class> class D, class C, class URNG>
    std::map<Real, Probability> RandomLM<D, C, URNG>::lossDistribution(const Date& d) const
    {

        Histogram hist = computeHistogram(d);
        std::map<Real, Probability> distrib;

        // prob of losses less or equal to
        Real suma = hist.frequency(0);
        distrib.insert(std::make_pair(0., suma));
        for (Size i = 1; i < hist.bins(); i++)
        {
            suma += hist.frequency(i);
            distrib.insert(std::make_pair(hist.breaks()[i - 1], suma));
        }
        return distrib;
    }


    template <template <class, class> class D, class C, class URNG>
    Histogram RandomLM<D, C, URNG>::computeHistogram(const Date& d) const
    {
        std::vector<Real> data;
        std::set<Real> keys; // attainable loss values
        keys.insert(0.);
        Date today = Settings::instance().evaluationDate();
        // redundant test? should have been tested by the basket caller?
        QL_REQUIRE(d >= today, "Requested percentile date must lie after computation date.");
        calculate();
        // the paths' days count from origin_ (#232)
        Date::serial_type val = d.serialNumber() - origin_.serialNumber();

        Real attachAmount = basket_->remainingAttachmentAmount();
        Real detachAmount = basket_->remainingDetachmentAmount();

        for (Size iSim = 0; iSim < nSims_; iSim++)
        {
            const std::vector<simEvent<D<C, URNG>>>& events = getSim(iSim);

            Real portfSimLoss = 0.;
            for (Size iEvt = 0; iEvt < events.size(); iEvt++)
            {
                if (val > static_cast<Date::serial_type>(events[iEvt].dayFromRef))
                {
                    Size iName = events[iEvt].nameIdx;
                    // test needed (here and the others) to reuse simulations:
                    //          if(basket_->pool()->has(copula_->pool()->names()[iName]))
                    portfSimLoss += basket_->exposure(basket_->names()[iName],
                                                      Date(events[iEvt].dayFromRef + origin_.serialNumber())) *
                                    (1. - getEventRecovery(events[iEvt]));
                }
            }
            data.push_back(std::min(std::max(portfSimLoss - attachAmount, 0.), detachAmount - attachAmount));
            keys.insert(data.back());
        }
        // avoid using as many points as in the simulation.
        Size nPts = std::min<Size>(data.size(), 150); // fix
        return Histogram(data.begin(), data.end(), nPts);
    }


    template <template <class, class> class D, class C, class URNG>
    Real RandomLM<D, C, URNG>::expectedShortfall(const Date& d, Real percent) const
    {

        const Date today = Settings::instance().evaluationDate();
        QL_REQUIRE(d >= today, "Requested percentile date must lie after computation date.");
        QL_REQUIRE(percent < 1., "Incorrect percentile");
        QL_REQUIRE(nSims_ > 0, "no simulations");
        calculate();

        Real attachAmount = basket_->remainingAttachmentAmount();
        Real detachAmount = basket_->remainingDetachmentAmount();

        // the paths' days count from origin_ (#232)
        Date::serial_type val = d.serialNumber() - origin_.serialNumber();
        if (val <= 0)
            return 0.; // plus basket realized losses

        // GenericRiskStatistics<GeneralStatistics> statsX;
        std::vector<Real> losses;
        for (Size iSim = 0; iSim < nSims_; iSim++)
        {
            const std::vector<simEvent<D<C, URNG>>>& events = getSim(iSim);
            Real portfSimLoss = 0.;
            for (Size iEvt = 0; iEvt < events.size(); iEvt++)
            {
                if (val > static_cast<Date::serial_type>(events[iEvt].dayFromRef))
                {
                    Size iName = events[iEvt].nameIdx;
                    // ...and is contained in the basket.
                    // if(basket_->pool()->has(copula_->pool()->names()[iName]))
                    portfSimLoss += basket_->exposure(basket_->names()[iName],
                                                      Date(events[iEvt].dayFromRef + origin_.serialNumber())) *
                                    (1. - getEventRecovery(events[iEvt]));
                }
            }
            portfSimLoss = std::min(std::max(portfSimLoss - attachAmount, 0.), detachAmount - attachAmount);
            losses.push_back(portfSimLoss);
        }

        std::sort(losses.begin(), losses.end());
        Real posit = std::ceil(percent * nSims_);
        posit = posit >= 0. ? posit : 0.;
        // the largest loss for a level within the last path's share
        Size position = std::min(static_cast<Size>(posit), nSims_ - 1);
        Real perctlInf = losses[position]; // q_{\alpha}

        // the prob of values strictly larger than the quantile value.
        Probability probOverQ =
            static_cast<Real>(std::distance(losses.begin() + position, losses.end())) / static_cast<Real>(nSims_);

        return (perctlInf * (1. - percent - probOverQ) + //<-correction term
                std::accumulate(losses.begin() + position, losses.end(), Real(0.)) / nSims_) /
               (1. - percent);

        /* Alternative ESF definition; find the first loss larger than the
        one of the percentile. Notice the choice here, the expected shortfall
        is understood in the sense that we are looking for the average given
        than losses are above a certain value rather than above a certain
        probability:
        (Unlikely to be the algorithm of choice)*/
        /*
        std::vector<Real>::iterator itPastPerc =
            std::find_if(losses.begin() + position, losses.end(),
                         [=](Real x){ return x >= perctlInf; });
        // notice if the sample is flat at the end this might be zero
        Size pointsOverVal = nSims_ - std::distance(itPastPerc, losses.end());
        return pointsOverVal == 0 ? 0. :
            std::accumulate(itPastPerc, losses.end(), 0.) / pointsOverVal;
        */

        /* For the definition of ESF see for instance: 'Quantitative Risk
        Management' by A.J. McNeil, R.Frey and P.Embrechts, princeton series in
        finance, 2005; equations on page 39 sect 2.12:
        $q_{\alpha}(F) = inf{x \in R : F(x) \le \alpha}$
        and equation 2.25 on p. 45:
        $ESF_{\alpha} = \frac{1}{1-\alpha} [E(L; L \ge q_{\alpha} ) +
            q_{\alpha} (1-\alpha-P(L \ge q_{\alpha})) ]$
        The second term accounts for non continuous distributions.
        */
    }


    template <template <class, class> class D, class C, class URNG>
    Real RandomLM<D, C, URNG>::percentile(const Date& d, Real perc) const
    {
        // need to specify return type in tuples' get is parametric
        return std::get<0>(percentileAndInterval(d, perc));
    }


    /* See Appendix-A of "Evaluating value-at-risk methodologies: Accuracy
        versus computational time.", M. Pritsker, Wharton FIC, November 1996
    Strictly speaking this gives the interval with a 95% probability of
    the true value being within the interval; which is different to the error
    of the stimator just computed. See the reference for a discussion.
    */
    template <template <class, class> class D, class C, class URNG>
    std::tuple<Real, Real, Real> RandomLM<D, C, URNG>::percentileAndInterval(const Date& d, Real percentile) const
    {

        QL_REQUIRE(percentile >= 0. && percentile <= 1., "Incorrect percentile");
        QL_REQUIRE(nSims_ > 0, "no simulations");
        calculate();

        Real attachAmount = basket_->remainingAttachmentAmount();
        Real detachAmount = basket_->remainingDetachmentAmount();

        std::vector<Real> rankLosses;
        // the paths' days count from origin_ (#232)
        Date::serial_type val = d.serialNumber() - origin_.serialNumber();
        for (Size iSim = 0; iSim < nSims_; iSim++)
        {
            const std::vector<simEvent<D<C, URNG>>>& events = getSim(iSim);
            Real portfSimLoss = 0.;
            for (Size iEvt = 0; iEvt < events.size(); iEvt++)
            {
                if (val > static_cast<Date::serial_type>(events[iEvt].dayFromRef))
                {
                    Size iName = events[iEvt].nameIdx;
                    //   if(basket_->pool()->has(copula_->pool()->names()[iName]))
                    portfSimLoss += basket_->exposure(basket_->names()[iName],
                                                      Date(events[iEvt].dayFromRef + origin_.serialNumber())) *
                                    (1. - getEventRecovery(events[iEvt]));
                }
            }
            portfSimLoss = std::min(std::max(portfSimLoss - attachAmount, 0.), detachAmount - attachAmount);
            // update dataset for rank stat:
            rankLosses.push_back(portfSimLoss);
        }

        std::sort(rankLosses.begin(), rankLosses.end());
        Size quantilePosition = std::min(static_cast<Size>(floor(nSims_ * percentile)), nSims_ - 1);
        Real quantileValue = rankLosses[quantilePosition];

        // compute confidence interval:
        const Probability confInterval = 0.95; // as an argument?
        Real lowerPercentile, upperPercentile;
        Size r = quantilePosition - 1;
        Size s = quantilePosition + 1;
        bool rLocked = false, sLocked = false;
        // Size rfinal = 0,
        //      sfinal = 0;
        for (Size delta = 1; delta < quantilePosition; delta++)
        {
            Real cached = incompleteBetaFunction(Real(s), Real(nSims_ + 1 - s), percentile, 1.e-8, 500);
            Real pMinus =
                /* There was a fix in the repository on the gammadistribution. It
                might impact these, it might be neccesary to multiply these values
                by '-1'*/
                incompleteBetaFunction(Real(r + 1), Real(nSims_ - r), percentile, 1.e-8, 500) - cached;
            Real pPlus = incompleteBetaFunction(Real(r), Real(nSims_ - r + 1), percentile, 1.e-8, 500) - cached;
            if ((pMinus > confInterval) && !rLocked)
            {
                // rfinal = r + 1;
                rLocked = true;
            }
            if ((pPlus >= confInterval) && !sLocked)
            {
                // sfinal = s;
                sLocked = true;
            }
            if (rLocked && sLocked)
                break;
            r--;
            s++;
            s = std::min(nSims_ - 1, s);
        }
        // the smallest and the largest loss where the loop stops at once, next to either end
        lowerPercentile = rankLosses[quantilePosition == 0 ? 0 : r];
        upperPercentile = rankLosses[std::min(s, nSims_ - 1)];

        return std::make_tuple(quantileValue, lowerPercentile, upperPercentile);
    }


    template <template <class, class> class D, class C, class URNG>
    std::vector<Real> RandomLM<D, C, URNG>::splitVaRLevel(const Date& date, Real loss) const
    {
        std::vector<Real> varLevels = splitVaRAndError(date, loss, 0.95)[0];
        // turn relative units into absolute:
        std::transform(varLevels.begin(), varLevels.end(), varLevels.begin(), [=](Real x) -> Real { return x * loss; });
        return varLevels;
    }


    // parallelize this one(if possible), it is really expensive
    template <template <class, class> class D, class C, class URNG>
    /* FIX ME: some trouble on limit cases, like zero loss or no losses over the
    requested level.*/
    std::vector<std::vector<Real>>
    RandomLM<D, C, URNG>::splitVaRAndError(const Date& date, Real loss, Probability confInterval) const
    {
        /* Check 'loss' value integrity: i.e. is within tranche limits? (should
            have been done basket...)*/
        calculate();

        Real attachAmount = basket_->remainingAttachmentAmount();
        Real detachAmount = basket_->remainingDetachmentAmount();
        Size numLiveNames = basket_->remainingSize();

        // the results go by the names left, the events by all of them
        std::vector<Size> livePosition(basket_->size());
        const std::vector<Size>& live = basket_->liveList();
        for (Size i = 0; i < numLiveNames; i++)
            livePosition[live[i]] = i;

        std::vector<Real> split(numLiveNames, 0.);
        std::vector<Real> dayLosses, dayShares;
        std::vector<GeneralStatistics> splitStats(numLiveNames, GeneralStatistics());
        // the paths' days count from origin_ (#232)
        Date::serial_type val = date.serialNumber() - origin_.serialNumber();

        for (Size iSim = 0; iSim < nSims_; iSim++)
        {
            const std::vector<simEvent<D<C, URNG>>>& events = getSim(iSim);
            Real portfSimLoss = 0.;
            // std::vector<Real> splitBuffer(numLiveNames_, 0.);
            std::vector<simEvent<D<C, URNG>>> splitEventsBuffer;

            for (Size iEvt = 0; iEvt < events.size(); iEvt++)
            {
                if (val > static_cast<Date::serial_type>(events[iEvt].dayFromRef))
                {
                    Size iName = events[iEvt].nameIdx;
                    // if(basket_->pool()->has(copula_->pool()->names()[iName])) {
                    portfSimLoss += basket_->exposure(basket_->names()[iName],
                                                      Date(events[iEvt].dayFromRef + origin_.serialNumber())) *
                                    (1. - getEventRecovery(events[iEvt]));
                    // and will sort later if buffer applies:
                    splitEventsBuffer.push_back(events[iEvt]);
                }
            }
            portfSimLoss = std::min(std::max(portfSimLoss - attachAmount, 0.), detachAmount - attachAmount);

            /* second pass; split is conditional to total losses within target
            losses/percentile:  */
            Real ptflCumulLoss = 0.;
            if (portfSimLoss > loss)
            {
                // by day, and by name on a day, so that a path gives the same split whatever the sort
                std::sort(
                    splitEventsBuffer.begin(), splitEventsBuffer.end(),
                    [](const simEvent<D<C, URNG>>& x, const simEvent<D<C, URNG>>& y)
                    { return x.dayFromRef < y.dayFromRef || (x.dayFromRef == y.dayFromRef && x.nameIdx < y.nameIdx); });
                split.assign(numLiveNames, 0.);
                /* each day's defaults share what they add to the tranche's
                loss, as detail::sameDayTrancheLosses says (#209) */
                for (Size first = 0; first < splitEventsBuffer.size();)
                {
                    Size last = first + 1;
                    while (last < splitEventsBuffer.size() &&
                           splitEventsBuffer[last].dayFromRef == splitEventsBuffer[first].dayFromRef)
                        ++last;
                    dayLosses.clear();
                    for (Size i = first; i < last; i++)
                        dayLosses.push_back(
                            // allows amortizing (others should be like this)
                            // basket_->remainingNotionals(Date(simsBuffer_[i].dayFromRef +
                            //      today.serialNumber()))[iName] *
                            basket_->exposure(basket_->names()[splitEventsBuffer[i].nameIdx],
                                              Date(splitEventsBuffer[i].dayFromRef + origin_.serialNumber())) *
                            (1. - getEventRecovery(splitEventsBuffer[i])));
                    if (last - first == 1)
                    {
                        // alone on its day, as most are, a default adds what it does
                        Real tranchedLossBefore =
                            std::min(std::max(ptflCumulLoss - attachAmount, 0.), detachAmount - attachAmount);
                        ptflCumulLoss += dayLosses[0];
                        Real tranchedLossAfter =
                            std::min(std::max(ptflCumulLoss - attachAmount, 0.), detachAmount - attachAmount);
                        split[livePosition[splitEventsBuffer[first].nameIdx]] += tranchedLossAfter - tranchedLossBefore;
                    }
                    else
                    {
                        detail::sameDayTrancheLosses(ptflCumulLoss, dayLosses, attachAmount, detachAmount, dayShares);
                        for (Size i = first; i < last; i++)
                        {
                            ptflCumulLoss += dayLosses[i - first];
                            split[livePosition[splitEventsBuffer[i].nameIdx]] += dayShares[i - first];
                        }
                    }
                    first = last;
                }
                for (Size iName = 0; iName < numLiveNames; iName++)
                {
                    splitStats[iName].add(split[iName] / std::min(std::max(ptflCumulLoss - attachAmount, 0.),
                                                                  detachAmount - attachAmount));
                }
            }
        }

        // Compute error in VaR split
        std::vector<Real> means, rangeUp, rangeDown;
        Real confidFactor = InverseCumulativeNormal()(0.5 + confInterval / 2.);
        for (Size iName = 0; iName < numLiveNames; iName++)
        {
            means.push_back(splitStats[iName].mean());
            Real error = confidFactor * splitStats[iName].errorEstimate();
            rangeDown.push_back(means.back() - error);
            rangeUp.push_back(means.back() + error);
        }

        std::vector<std::vector<Real>> results;
        results.push_back(means);
        results.push_back(rangeDown);
        results.push_back(rangeUp);

        return results;
    }


    // --------- The day of a simulated default: ------------------------------

    namespace detail
    {
        /*! The day of a default drawn at probability \f$ p \f$ on a default
        curve: the \f$ k \f$, counted from the curve's reference date, with
        \f$ P(k) \le p < P(k + 1) \f$, where \f$ P(k) \f$ is the probability
        of default within \f$ k \f$ days of it; at most \c lastDay. A binary
        search over whole days. Before #247 Brent solved \f$ P(t) = p \f$
        on the curve read at whole days, a step function, and recorded about
        half of each day's defaults on the next day.
        */
        inline Size defaultDay(const DefaultProbabilityTermStructure& curve, Probability p, Size lastDay)
        {
            const Date reference = curve.referenceDate();
            // P(lo) <= p, and either hi == lastDay or p < P(hi + 1)
            Size lo = 0, hi = lastDay;
            while (lo < hi)
            {
                const Size mid = lo + (hi - lo + 1) / 2;
                if (curve.defaultProbability(reference + Period(static_cast<Integer>(mid), Days), true) <= p)
                    lo = mid;
                else
                    hi = mid - 1;
            }
            return lo;
        }
    }

    /*
    ---------------------------------------------------------------------------
    ---------------------------------------------------------------------------
    */

    // move this one to a separte file?
    /*! Random default with deterministic recovery event type.\par
    Stores sims results in a bitfield buffer for lean memory storage.
    Although strictly speaking this is not guaranteed by the compiler it
    amounts to reducing the memory storage by half.
    Some computations, like conditional statistics, precise that all sims
    results be available.
    */
    template <class, class>
    class RandomDefaultLM;
    template <class copulaPolicy, class USNG>
    struct simEvent<RandomDefaultLM<copulaPolicy, USNG>>
    {
        // RandomDefaultLM checks that its names and days fit (#244)
        static constexpr unsigned int nameBits = 16, dayBits = 16;
        simEvent(unsigned int n, unsigned int d) : nameIdx(n), dayFromRef(d) {}
        unsigned int nameIdx : nameBits;   // can index up to 65535 names
        unsigned int dayFromRef : dayBits; // up to 65535 days ~179 years from origin_
        bool operator<(const simEvent& evt) const { return dayFromRef < evt.dayFromRef; }
    };

    /*! Default only latent model simulation with trivially fixed recovery
        amounts.

        Each default is recorded with its name in 16 bits and its day in 16,
        counted from the earliest reference date of the default curves of the
        names left. The paths reach 4050 days after today, so the model
        refuses a basket of over 65536 names, or one whose curves start over
        61485 days before today (#244).
    */
    template <class copulaPolicy, class USNG = SobolRsg>
    class RandomDefaultLM : public RandomLM<RandomDefaultLM, copulaPolicy, USNG>
    {
      private:
        typedef simEvent<RandomDefaultLM> defaultSimEvent;

        // \todo Consider this to be only a ConstantLossLM instead
        const ext::shared_ptr<DefaultLatentModel<copulaPolicy>> model_;
        const std::vector<Real> recoveries_;

      public:
        /*! \c accuracy is unused: a default's day is found among whole days,
            exactly (#247).
        */
        // \todo: Allow a constructor building its own default latent model.
        explicit RandomDefaultLM(const ext::shared_ptr<DefaultLatentModel<copulaPolicy>>& model,
                                 const std::vector<Real>& recoveries = std::vector<Real>(),
                                 Size nSims = 0, // stats will crash on div by zero, FIX ME.
                                 [[maybe_unused]] Real accuracy = 1.e-6,
                                 BigNatural seed = 2863311530UL)
        : RandomLM<::QuantLib::RandomDefaultLM, copulaPolicy, USNG>(
              model->numFactors(), model->size(), model->copula(), nSims, seed),
          model_(model), recoveries_(recoveries.empty() ? std::vector<Real>(model->size(), 0.) : recoveries)
        {
            // redundant through basket?
            this->registerWith(Settings::instance().evaluationDate());
            this->registerWith(model_);
        }
        //! \c accuracy is unused (#247).
        explicit RandomDefaultLM(const ext::shared_ptr<ConstantLossLatentmodel<copulaPolicy>>& model,
                                 Size nSims = 0, // stats will crash on div by zero, FIX ME.
                                 [[maybe_unused]] Real accuracy = 1.e-6,
                                 BigNatural seed = 2863311530UL)
        : RandomLM<::QuantLib::RandomDefaultLM, copulaPolicy, USNG>(
              model->numFactors(), model->size(), model->copula(), nSims, seed),
          model_(model), recoveries_(model->recoveries())
        {
            // redundant through basket?
            this->registerWith(Settings::instance().evaluationDate());
            this->registerWith(model_);
        }

        // grant access to static polymorphism:
        /* While this works on g++, VC9 refuses to compile it.
        Not completely sure whos right; individually making friends of the
        calling members or writing explicitly the derived class T parameters
        throws the same errors.
        The access is then open to the member fucntions.
        Another solution is to use this http://accu.org/index.php/journals/296

        It might well be that gcc is allowing some c11 features silently, which
        wont pass on a lower gcc version.
        */
        friend class RandomLM<::QuantLib::RandomDefaultLM, copulaPolicy, USNG>;

      protected:
        void nextSample(const std::vector<Real>& values) const;
        void initDates() const
        {
            /* Precalculate horizon time default probabilities (used to
              determine if the default took place and subsequently compute its
              event time)
            */
            QL_REQUIRE(this->basket_->size() <= (Size(1) << defaultSimEvent::nameBits),
                       "RandomDefaultLM records up to " << (Size(1) << defaultSimEvent::nameBits) << " names, not "
                                                        << this->basket_->size());
            QL_REQUIRE(this->horizon_ - this->origin_ < (Date::serial_type(1) << defaultSimEvent::dayBits),
                       "RandomDefaultLM records a default's day in "
                           << defaultSimEvent::dayBits << " bits, up to "
                           << (Date::serial_type(1) << defaultSimEvent::dayBits) - 1
                           << " days after the earliest reference date of the default curves of the names left, "
                           << this->origin_ << "; its paths reach " << this->horizon_ << ", "
                           << this->horizon_ - this->origin_ << " days after it");
            Date today = Settings::instance().evaluationDate();
            Date maxHorizonDate = today + Period(this->maxHorizon_, Days);

            horizonDefaultPs_.clear();
            const ext::shared_ptr<Pool>& pool = this->basket_->pool();
            for (Size iName = 0; iName < this->basket_->size(); ++iName) // use'live'
                horizonDefaultPs_.push_back(pool->get(pool->names()[iName])
                                                .defaultProbability(this->basket_->defaultKeys()[iName])
                                                ->defaultProbability(maxHorizonDate, true));
        }
        Real getEventRecovery(const defaultSimEvent& evt) const { return recoveries_[evt.nameIdx]; }
        Real expectedRecovery(const Date&, Size iName, const DefaultProbKey&) const override
        {
            // deterministic
            return recoveries_[iName];
        }

        Real latentVarValue(const std::vector<Real>& factorsSample, Size iVar) const
        {
            return model_->latentVarValue(factorsSample, iVar);
        }
        // allows statistics to know the portfolio size (could be moved to parent
        // invoking duck typing on the variable name or a handle to the basket)
        Size basketSize() const { return model_->size(); }

      private:
        void resetModel() override /*const*/
        {
            /* Explore: might save recalculation if the basket is the same
            (some situations, like BC or control variates) in that case do not
            update, only reset the model's basket.
            */
            model_->resetBasket(this->basket_.currentLink());

            QL_REQUIRE(this->basket_->size() == model_->size(), "Incompatible basket and model sizes.");
            QL_REQUIRE(recoveries_.size() == this->basket_->size(), "Incompatible basket and recovery sizes.");
            this->registerWithCurves();
            // invalidate current calculations if any and notify observers
            // NOLINTNEXTLINE(bugprone-parent-virtual-call)
            LazyObject::update();
        }
        // This one and the buffer might be moved to the parent, only some
        //   dates might be specific to a particular model.
        // Default probabilities for each name at the time of the maximun
        //   horizon date. Cached for perf.
        mutable std::vector<Probability> horizonDefaultPs_;
    };


    template <class C, class URNG>
    void RandomDefaultLM<C, URNG>::nextSample(const std::vector<Real>& values) const
    {
        const ext::shared_ptr<Pool>& pool = this->basket_->pool();
        // starts with no events
        this->simsBuffer_.push_back(std::vector<defaultSimEvent>());

        // a name that has defaulted can't again; it's in what the basket has lost
        for (Size iName : this->basket_->liveList())
        {
            Real latentVarSample = model_->latentVarValue(values, iName);
            Probability simDefaultProb = model_->cumulativeY(latentVarSample, iName);
            // If the default simulated lies before the max date:
            if (horizonDefaultPs_[iName] >= simDefaultProb)
            {
                const Handle<DefaultProbabilityTermStructure>& dfts =
                    pool->get(pool->names()[iName])
                        . // use 'live' names
                    defaultProbability(this->basket_->defaultKeys()[iName]);
                // the default's day from its curve's reference date (#247), stored as from origin_ (#232)
                const Date curveDate = dfts->referenceDate();
                const Size day = detail::defaultDay(**dfts, simDefaultProb, Size(this->horizon_ - curveDate));
                /*
                // value if one approximates to a flat HR;
                //   faster (>x2) but it introduces an error:..
                // \todo: see how to include this 'polymorphically'.
                // While not the case in pricing in risk metrics/real
                //   probabilities the curves are often flat
                 static_cast<Size>(ceil(maxHorizon_ *
                                     std::log(1.-simDefaultProb)
                 /std::log(1.-data_.horizonDefaultPs_[iName])));
                */
                this->simsBuffer_.back().push_back(defaultSimEvent(iName, Size(curveDate - this->origin_) + day));
                // emplace_back
            }
            /* Used to remove sims with no events. Uses less memory, faster
            post-statistics. But only if all names in the portfolio have low
            default probability, otherwise is more expensive and sim access has
            to be modified. However low probability is also an indicator that
            variance reduction is needed. */
        }
    }


    // Common usage typedefs (notice they vary in the multithread version)
    // ---------- Gaussian default generators options ------------------------
    /* Uses copula direct normal inversion and MT generator
    typedef RandomDefaultLM<GaussianCopulaPolicy,
        RandomSequenceGenerator<MersenneTwisterUniformRng> >
            GaussianRandomDefaultLM;
    */
    /* Uses BoxMuller for gaussian generation, bypassing copula inversions
    typedef RandomDefaultLM<GaussianCopulaPolicy, RandomSequenceGenerator<
        BoxMullerGaussianRng<MersenneTwisterUniformRng> > >
            GaussianRandomDefaultLM;
    */
    /* Default case, uses the copula inversion directly and sobol sequence */
    typedef RandomDefaultLM<GaussianCopulaPolicy> GaussianRandomDefaultLM;

    // ---------- T default generators options ----------------------------
    /* Uses copula inversion and MT base generation
    typedef RandomDefaultLM<TCopulaPolicy,
      RandomSequenceGenerator<MersenneTwisterUniformRng> > TRandomDefaultLM;
    */
    /* Uses MT and polar direct strudent-T generation
    typedef RandomDefaultLM<TCopulaPolicy,
        RandomSequenceGenerator<PolarStudentTRng<MersenneTwisterUniformRng> > >
            TRandomDefaultLM;
    */
    /* Default case, uses sobol sequence and copula inversion */
    typedef RandomDefaultLM<TCopulaPolicy> TRandomDefaultLM;

}

#endif
