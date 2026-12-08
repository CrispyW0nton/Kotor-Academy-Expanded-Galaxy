//  SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "sblive01_producers_v001.h"
#include "sbseam01_checkpoint_v001.h"

namespace sbseam01 {

struct StoryRoute {
    Beat beat;
    sblive01::Story story;
    so01::Campaign campaign;
    const wchar_t* holdKey;
};

inline constexpr StoryRoute followOnStories[] = {
    {Beat::dxun, sblive01::Story::dxun, so01::Campaign::k2, L"sbseam01_hold_dxun"},
    {Beat::telos, sblive01::Story::telosRavager, so01::Campaign::k2, L"sbseam01_hold_telos"},
};

inline bool followOnHeld(const wchar_t* ini, const wchar_t* holdKey) {
    wchar_t value[4]{};
    return !ini || !*ini || GetPrivateProfileStringW(L"kja", holdKey, L"1", value, 4, ini) != 1 || value[0] != L'0';
}

// Use the same owner, journal and peer for all story offers in a host. The caller provides the exact
// DLG/argument/branch witness.
inline Decision offerFollowOnStory(CheckpointOwner& owner, CheckpointJournal& journal, sblive01::StoryPeer& peer,
                                   const sblive01::Evidence& evidence, sblive01::Story scene, const wchar_t* ini,
                                   const Key& key) {
    if (!sboption01::current().kja_space_battles_enabled()) return Decision::original;
    for (const auto& route : followOnStories) {
        if (route.story != scene || route.campaign != evidence.campaign) continue;
        return owner.offer(
            journal, key, route.beat, true, sblive02::qualification.allows(sblive01::qualificationBeat(scene), true),
            followOnHeld(ini, route.holdKey), [&] { return sblive01::onStoryCommitted(evidence, scene, key, peer); });
    }
    return Decision::original;
}

// This synchronous park binding feeds the same journal to travelenc01's existing quiet/flight settlement. It lives
// through that settlement.
class TravelHandoff {
public:
    using Verify = decltype(so01::host::Native::verified);

    TravelHandoff(NativeCheckpoint& native, std::filesystem::path root, void* context, Verify verify)
        : native_(native), owner_(native), journal_(std::move(root), owner_.binding()), verifierContext_(context),
          verify_(verify), thread_(GetCurrentThreadId()) {}
    TravelHandoff(const TravelHandoff&) = delete;
    TravelHandoff& operator=(const TravelHandoff&) = delete;

    Decision confirm(sblive01::CommittedTravel action, const wchar_t* ini) {
        if (GetCurrentThreadId() != thread_) return Decision::original;
        auto durable = journal_.boundary();
        Record existing;
        if (action.key.checkpoint && action.key.visit &&
            durable.read(durable.context, action.key, existing) != Status::absent)
            return Decision::reconcile;
        if (!sboption01::current().kja_space_encounters_enabled()) return Decision::original;
        const bool k1 = action.evidence.campaign == so01::Campaign::k1;
        const auto beat = k1 ? Beat::travelK1 : Beat::travelK2;
        const auto flag = k1 ? sblive02::Beat::travelK1 : sblive02::Beat::travelK2;
        const auto* holdKey = k1 ? L"sbseam01_hold_travel_k1" : L"sbseam01_hold_travel_k2";
        return owner_.offer(journal_, action.key, beat, true, sblive02::qualification.allows(flag, true),
                            followOnHeld(ini, holdKey), [&] {
                                key_ = action.key;
                                action.owner.native = {this, verifyMount, park, nullptr};
                                action.owner.durable = journal_.boundary();
                                return sblive01::onGalaxyConfirmed(action);
                            });
    }

    // The authenticated checkpoint supplies its stored pre-roll state.
    Commit recover(const Key& key, int cooldown, int misses) {
        if (GetCurrentThreadId() != thread_ || !key.checkpoint || !key.visit ||
            !sbcampaign01::callbacks.permitSaveOrLoad() || !native_.owns(key) || cooldown < 0 || misses < 0)
            return Commit::deferred;
        return travelenc01::Session::recover(journal_.boundary(), key, cooldown, misses);
    }

private:
    static bool verifyMount(void* context, const so01::host::Trip& trip, const so01::host::Install& install) {
        auto& self = *static_cast<TravelHandoff*>(context);
        return self.verify_ && self.verify_(self.verifierContext_, trip, install);
    }

    static bool park(void* context, unsigned long long visit) {
        auto& self = *static_cast<TravelHandoff*>(context);
        return visit == self.key_.visit && self.journal_.park(self.key_);
    }

    NativeCheckpoint& native_;
    CheckpointOwner owner_;
    CheckpointJournal journal_;
    void* verifierContext_;
    Verify verify_;
    const DWORD thread_;
    Key key_{};
};

} // namespace sbseam01
