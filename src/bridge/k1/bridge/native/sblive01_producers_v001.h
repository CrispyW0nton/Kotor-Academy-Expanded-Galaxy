//  SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "sblive01_story_peer_v001.h"
#include "space_return_v001.h"
#include "sblive02_native_observation_v002.h"
#include "tariscut01_host_v001.h"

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
    if (scene == Story::tarisEscape) return false;
    if (!sblive02::qualification.allows(qualificationBeat(scene), sboption01::current().kja_space_battles_enabled()))
        return false;
    return submitStory(evidence, scene, key, peer, rust);
}

// Called by the registered native owner after the opening movie queue is consumed. That owner retains the exclusive
// retail transition, save and turret clear.
inline bool onTarisTurretCommitted(const Evidence& evidence, const tariscut01::TurretEdge& edge, const wchar_t* ini,
                                   const Key& key, StoryPeer& peer, kja::space_return::Peer* rust = nullptr) {
    if (!ini || !*ini || evidence.campaign != so01::Campaign::k1 ||
        evidence.branch != sbcampaign01::Branch::tarisEscape || !sbcampaign01::equal(evidence.module, "stunt_07") ||
        !sbcampaign01::equal(evidence.script, "k_ren_taris03"))
        return false;

    const bool option = sboption01::current().kja_space_battles_enabled();
    if (!sblive02::qualification.allows(sblive02::Beat::taris, option)) return false;
    wchar_t value[4]{};
    const auto length = GetPrivateProfileStringW(L"kja", L"tariscut01_hold", L"1", value, 4, ini);
    const bool held = length != 1 || value[0] != L'0';
    if (!tariscut01::admission(option, true, held, edge)) return false;

    return submitStory(evidence, Story::tarisEscape, key, peer, rust);
}

} // namespace sblive01

#define SBSEAM01_K1_HOST
#include "sbseam01_priority_v001.h"
#undef SBSEAM01_K1_HOST
#include "sbseam02_native_checkpoint_v001.h"
