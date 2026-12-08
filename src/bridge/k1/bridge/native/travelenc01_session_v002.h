//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "spaceopen01_win_host_v002.h"
#include "travelenc01_commit_v002.h"
#include "sbc_story_policy_v001.h"

namespace travelenc01 {
class Session {
public:
    struct Binding {
        so01::host::Native native{}; // verified + park, on the game thread
        Boundary durable{};
    };

    struct Flight {
        void* context{};
        bool (*prepare)(void*, const so01::host::Trip&, const so01::host::Plan&, const Key&, const std::string&){};
        bool (*launch)(void*){};
        bool (*poll)(void*, so01::Result&, int&){};
        void (*stop)(void*){};
        bool (*returned)(void*){};
        bool required{};
        bool bound() const { return prepare && launch && poll && stop && returned; }
    };

    bool start(const so01::host::Trip& trip, const so01::host::Install& install, const Key& key, Binding binding,
               const std::string& token) {
        return start(trip, install, key, binding, token, {});
    }

    bool start(const so01::host::Trip& trip, const so01::host::Install& install, const Key& key, Binding binding,
               const std::string& token, Flight flight) {
        if (pending.visit || !key.checkpoint || !key.visit || key.visit != trip.visit || !binding.native.park ||
            !binding.durable.read || !binding.durable.select || !binding.durable.reconcile)
            return false;
        pending = key;
        native = binding;
        selected = {Route::original, 0, trip.cooldown, trip.misses};
        const auto draw = so01::host::plan(trip);
        if (flight.bound() && flight.prepare(flight.context, trip, draw, key, token)) {
            if (binding.native.park(binding.native.context, key.visit)) {
                rust = flight;
                rustTrip = trip;
                rustPlan = draw;
                deadline = GetTickCount64() + 15ull * 60 * 1000;
                rustRunning = rust.launch(rust.context);
                if (!rustRunning) finishRust(so01::Result::aborted, -1);
                return true;
            }
            flight.stop(flight.context);
        }
        pending = {};
        native = {};
        return false;
    }

    void poll() {
        if (rustRunning) {
            so01::Result outcome = so01::Result::aborted;
            int credits = -1;
            if (GetTickCount64() >= deadline || rust.poll(rust.context, outcome, credits)) finishRust(outcome, credits);
        }
        if (rustRunning) return;
        if (pending.visit) settle();
    }

    void cancel() {
        if (rustRunning) finishRust(so01::Result::aborted, -1);
        if (pending.visit) settle();
    }

    bool outstanding() const { return pending.visit != 0; }

    //  Recover a parked flight with its original roll and zero additional credit.
    //  A selected durable record keeps its already chosen result.
    static Commit recover(Boundary durable, const Key& key, int previousCooldown, int previousMisses) {
        return finish(durable, key, sbcCutscene01::retry(previousCooldown, previousMisses));
    }

    // The adapter first parks the exact quiet continuation under this visit and key.
    static Commit finishQuiet(Boundary durable, const Key& key, const so01::host::Trip& trip) {
        const auto accepted = so01::host::plan(trip);
        if (!accepted.eligible || accepted.launch || key.visit != trip.visit) return Commit::deferred;
        return finish(durable, key, toEffect(so01::host::quiet(trip, accepted)));
    }

private:
    static Effect toEffect(const so01::host::Outcome& result) {
        using so01::host::Continuation;
        Route route = Route::original;
        switch (result.continuation) {
            case Continuation::k1RandomClear: route = Route::k1RandomReturn; break;
            case Continuation::k1RandomLoss: route = Route::k1RandomLoss; break;
            case Continuation::k1Quiet: route = Route::k1Quiet; break;
            case Continuation::reloadCheckpoint: route = Route::reloadCheckpoint; break;
            case Continuation::original: break;
        }
        return {route, result.xp, result.nextCooldown, result.nextMisses};
    }

    void finishRust(so01::Result outcome, int credits) {
        rust.stop(rust.context);
        rustRunning = false;
        const auto result = so01::host::resolve(rustTrip, rustPlan, outcome, credits);
        selected = result.result == so01::Result::aborted
                       ? Effect{Route::original, 0, rustTrip.cooldown, rustTrip.misses}
                       : toEffect(result);
    }

    void settle() {
        if (rust.bound()) {
            if (!rust.returned(rust.context)) return;
            rust = {};
        }
        if (finish(native.durable, pending, selected) == Commit::committed) {
            pending = {};
            native = {};
        }
    }

    Flight rust{};
    bool rustRunning{};
    ULONGLONG deadline{};
    so01::host::Trip rustTrip{};
    so01::host::Plan rustPlan{};
    Binding native{};
    Key pending{};
    Effect selected{};
};
}
