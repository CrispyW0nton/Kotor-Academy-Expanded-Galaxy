//  SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "sblive01_story_peer_v001.h"
#include "space_return_v001.h"
#include "sblive02_native_observation_v002.h"
#include "teloscut01_host_v001.h"
#include "peraguscut01_host_v001.h"
#include "dxuncut01_host_v001.h"

namespace sblive01 {

// The engine owner calls these at the verified commit, with stable save and continuation identity already captured.
// False leaves the original action runnable.
struct CommittedTravel {
    Evidence evidence;
    so01::host::Trip trip;
    so01::host::Install install;
    Key key;
    travelenc01::Session::Binding owner;
    kja::space_return::Peer* rust = nullptr;
    bool rustOnly = false;
};

inline sblive02::Beat qualificationBeat(Story story) {
    using sblive02::Beat;
    switch (story) {
        case Story::tarisEscape: return Beat::taris;
        case Story::peragus: return Beat::peragus;
        case Story::dxun: return Beat::dxun;
        case Story::starForgeLight: return Beat::starForgeLight;
        case Story::starForgeDark: return Beat::starForgeDark;
        case Story::telosRavager: return Beat::telos;
    }
    return Beat::count;
}

inline bool onGalaxyConfirmed(CommittedTravel& action) {
    using sblive02::Beat;
    const auto beat = action.evidence.campaign == so01::Campaign::k1 ? Beat::travelK1 : Beat::travelK2;
    if (!sblive02::qualification.allows(beat, sboption01::current().kja_space_encounters_enabled())) return false;
    auto token = action.rust ? action.rust->ticket(action.key) : std::string{};
    if (token.empty()) token = ticket();
    return !token.empty() && sbcampaign01::callbacks.onTravel(
                                 action.evidence, action.trip, action.install, action.key, action.owner, token,
                                 action.rust ? action.rust->travelBinding()
                                             : travelenc01::Session::Flight{nullptr, nullptr, nullptr, nullptr, nullptr,
                                                                            nullptr, action.rustOnly});
}

inline bool submitStory(const Evidence& evidence, Story story, const Key& key, StoryPeer& peer,
                        kja::space_return::Peer* rust) {
    auto token = rust ? rust->ticket(key) : std::string{};
    if (token.empty()) token = ticket();
    return !token.empty() &&
           sbcampaign01::callbacks.onStory(evidence, story, key, peer.binding(), token, GetTickCount64(),
                                           rust ? rust->binding() : sbcampaign01::FlightPeer{});
}

inline bool onStoryCommitted(const Evidence& evidence, Story scene, const Key& key, StoryPeer& peer,
                             kja::space_return::Peer* rust = nullptr) {
    if (scene == Story::telosRavager) return false;
    if (scene == Story::peragus || scene == Story::dxun) return false;
    if (!sblive02::qualification.allows(qualificationBeat(scene), sboption01::current().kja_space_battles_enabled()))
        return false;
    return submitStory(evidence, scene, key, peer, rust);
}

// The registered retail dialogue owner supplies this on its game thread. Its CheckpointJournal must park this movie
// plus the original DLG cursor, then reconcile that same movie/reply transaction for storySuccess.
inline bool onPeragusMovieCommitted(const Evidence& evidence, const prcut01::MovieEdge& edge, const wchar_t* ini,
                                    const Key& key, StoryPeer& peer, kja::space_return::Peer* rust = nullptr) {
    if (!ini || !*ini || evidence.campaign != so01::Campaign::k2 || evidence.branch != sbcampaign01::Branch::peragus ||
        !sbcampaign01::equal(evidence.module, "003ebo") || !sbcampaign01::equal(evidence.script, "a_playpermov"))
        return false;
    const auto options = sboption01::current();
    const bool qualified = sblive02::qualification.allows(sblive02::Beat::peragus, true);
    const bool held = GetPrivateProfileIntW(L"kja", L"peraguscut01_hold", 1, ini) != 0;
    if (!prcut01::admission(options.kja_space_battles_enabled(), qualified, held, edge)) return false;

    // The inherited dispatcher identifies the continuation by its original reply.
    auto continuation = evidence;
    continuation.script = "a_next_scene";
    return submitStory(continuation, Story::peragus, key, peer, rust);
}

// The caller supplies an exact provider and the original, parkable entry/reply owner. Success restores both native
// calls via the same checkpoint journal. The VM observation hook is evidence only and never supplies this edge.
inline bool onTelosBriefingCommitted(const Evidence& evidence, const tcut01::Briefing& edge, const wchar_t* ini,
                                     const Key& key, StoryPeer& peer, kja::space_return::Peer* rust = nullptr) {
    if (!ini || !*ini || !sblive02::ownerThread || GetCurrentThreadId() != sblive02::ownerThread ||
        evidence.campaign != so01::Campaign::k2 || evidence.branch != sbcampaign01::Branch::telosRavager ||
        !sbcampaign01::equal(evidence.module, "222tel") || !sbcampaign01::equal(evidence.script, "a_to851"))
        return false;

    const auto options = sboption01::current();
    const bool qualified = sblive02::qualification.allows(sblive02::Beat::telos, true);
    auto released = [ini](const wchar_t* keyName) {
        wchar_t value[4]{};
        return GetPrivateProfileStringW(L"kja", keyName, L"1", value, 4, ini) == 1 && value[0] == L'0';
    };
    if (!tcut01::permits(options.kja_space_battles_enabled(), qualified,
                         !released(L"teloscut01_hold") || !released(L"sbseam01_hold_telos"), edge))
        return false;

    return submitStory(evidence, Story::telosRavager, key, peer, rust);
}

// The registered dialogue/transition owner calls this only on the native game thread.
inline bool onDxunFightCommitted(const Evidence& evidence, const dxuncut01::FightEdge& edge, const wchar_t* ini,
                                 const Key& key, StoryPeer& peer, kja::space_return::Peer* rust = nullptr) {
    if (!ini || !*ini || !sblive02::ownerThread || GetCurrentThreadId() != sblive02::ownerThread ||
        evidence.campaign != so01::Campaign::k2 || evidence.branch != sbcampaign01::Branch::dxun ||
        !sbcampaign01::equal(evidence.module, "003ebo") || !sbcampaign01::equal(evidence.script, "a_to_421dxn"))
        return false;

    const bool option = sboption01::current().kja_space_battles_enabled();
    if (!sblive02::qualification.allows(sblive02::Beat::dxun, option)) return false;
    const auto released = [ini](const wchar_t* name) {
        wchar_t value[4]{};
        return GetPrivateProfileStringW(L"kja", name, L"1", value, 4, ini) == 1 && value[0] == L'0';
    };
    const bool held = !released(L"dxuncut01_hold") || !released(L"sbseam01_hold_dxun");
    if (!dxuncut01::admits(option, true, held, edge)) return false;

    return submitStory(evidence, Story::dxun, key, peer, rust);
}

} // namespace sblive01

#define SBSEAM01_K2_HOST
#include "sbseam01_priority_v001.h"
#undef SBSEAM01_K2_HOST
#include "sbseam02_native_checkpoint_v001.h"
