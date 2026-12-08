//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "peragusretail_gate_v001.h"
#include "travelenc01_session_v002.h"

namespace sbint16 {
struct Settings {
    bool travelEncounters = false;
    bool peragusChase = false;
};

class Campaign {
public:
    void configure(Settings flags) { settings = flags; }

    // The native adapter supplies the authenticated visit, exact producer and saved-state boundary on the original game
    // thread. False leaves retail in charge.
    bool offerTravel(so01::host::Trip trip, const so01::host::Install& install, const travelenc01::Key& key,
                     travelenc01::Session::Binding owner, const std::string& ticket, bool nativeComparisonPassed,
                     travelenc01::Session::Flight rust = {}) {
        using namespace travelenc01;
        if (!settings.travelEncounters || !nativeComparisonPassed || busy() || !key.checkpoint || !key.visit ||
            key.visit != trip.visit)
            return false;
        const auto plan = so01::host::plan(trip);
        if (!plan.eligible) return false;
        if (plan.launch) return travel.start(trip, install, key, owner, ticket, rust);
        if (!owner.native.verified || !owner.native.park || !owner.durable.read || !owner.durable.select ||
            !owner.durable.reconcile || !owner.native.verified(owner.native.context, trip, install) ||
            !owner.native.park(owner.native.context, key.visit))
            return false;

        const auto outcome = so01::host::quiet(trip, plan);
        quietKey = key;
        quietOwner = owner.durable;
        quietEffect = {outcome.continuation == so01::host::Continuation::k1Quiet ? Route::k1Quiet : Route::original, 0,
                       outcome.nextCooldown, outcome.nextMisses};
        settleQuiet();
        return true;
    }

    // Offer after the retail post-takeoff edge is identified, with the original action retained in owner. A peer's
    // result never substitutes a waypoint.
    bool offerPeragus(const peragusRetail::Admission& admission, peragusRetail::Owner owner, peragusRetail::Tick now,
                      bool nativeComparisonPassed) {
        return settings.peragusChase && nativeComparisonPassed && !busy() && peragus.offer(admission, owner, now);
    }

    void poll(peragusRetail::Tick now, std::uint64_t peragusReceiptVisit, peragusRetail::Child peragusResult) {
        if (travel.outstanding()) travel.poll();
        settleQuiet();
        peragus.poll(now, peragusReceiptVisit, peragusResult);
    }

    void cancel() {
        if (travel.outstanding()) travel.cancel();
        settleQuiet();
        peragus.cancel();
    }

    void peragusNativeResolved() { peragus.resetAfterNativeResolution(); }

    bool permitSaveOrLoad() const { return !travel.outstanding() && !quietKey.visit && peragus.permitSaveOrLoad(); }

private:
    bool busy() const {
        return travel.outstanding() || quietKey.visit || peragus.stage() != peragusRetail::Stage::idle;
    }

    void settleQuiet() {
        if (quietKey.visit &&
            travelenc01::finish(quietOwner, quietKey, quietEffect) == travelenc01::Commit::committed) {
            quietKey = {};
            quietOwner = {};
            quietEffect = {};
        }
    }

    Settings settings{};
    travelenc01::Session travel;
    peragusRetail::Gate peragus;
    travelenc01::Key quietKey{};
    travelenc01::Boundary quietOwner{};
    travelenc01::Effect quietEffect{};
};

} // namespace sbint16
