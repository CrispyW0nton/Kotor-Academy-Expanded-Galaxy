//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "sblive01_producers_v001.h"
#include "sbseam01_follow_on_v002.h"
#include "space_campaign158_packs_v001.h"

namespace kja::space_campaign158 {
namespace flight = kja::space_return;

inline bool routeContains(std::string_view routes, std::string_view world) {
    while (!routes.empty()) {
        const auto end = routes.find('|');
        if (routes.substr(0, end) == world) return true;
        if (end == routes.npos) return false;
        routes.remove_prefix(end + 1);
    }
    return false;
}

inline const PackRow* selectPack(flight::StoryScene scene, bool travel) {
    if (!scene.id || !scene.from || !scene.to) return nullptr;
    for (const auto& pack : packs) {
        if (pack.ready && pack.travel == travel && pack.mission == scene.id &&
            (!travel || pack.credits == scene.credits) && routeContains(pack.from, scene.from) &&
            routeContains(pack.to, scene.to))
            return &pack;
    }
    return nullptr;
}

// A route may only supply a named encounter, or supply one of the two K2 factions. Probe catalogue availability without
// changing the deterministic result of this visit.
inline bool routeHasReadyTravel(const so01::host::Trip& trip, const so01::host::Plan& plan) {
    if (!plan.eligible) return false;
    auto probe = plan;
    probe.launch = true;
    probe.contact = travelenc01::contact(trip.campaign, trip.seed, trip.partyLevel, false);
    for (const auto faction : {so01::Faction::sith, so01::Faction::exchange, so01::Faction::pirates}) {
        probe.contact.faction = faction;
        probe.hunter = false;
        if (selectPack(flight::travelScene(trip, probe), true)) return true;
        auto named = probe;
        named.hunter = true;
        named.contact.count = 1;
        if (selectPack(flight::travelScene(trip, named), true)) return true;
    }
    return false;
}

inline so01::host::Outcome settleQuietTravel(const so01::host::Trip& trip, so01::host::Plan plan) {
    if (plan.launch) {
        // A winning number with no matching ship has the same settlement as a quiet roll. No encounter means no XP and
        // no cooldown is charged.
        plan.nextMisses = trip.misses < travelenc01::maxMisses ? trip.misses + 1 : trip.misses;
        plan.nextCooldown = trip.cooldown;
    }
    return so01::host::quiet(trip, plan);
}

// The ordinary Play owner's verified session nonce is supplied by the native producer. Cache one product for the
// anticipated edge off the game thread. The edge repeats the selection before moving that lease into the peer.
struct Prepared {
    std::string mission;
    std::string from;
    std::string to;
    int travelCredits = -1;
    std::unique_ptr<flight::VerifiedProduct> product;
};

inline Prepared prepare(const flight::fs::path& hostRoot, const std::string& sessionNonce, flight::StoryScene scene,
                        bool travel) {
    if (!scene.id || !scene.from || !scene.to) return {};
    std::unique_ptr<flight::VerifiedProduct> product;
    if (!travel && std::string_view(scene.id) == "k2.dxun_first_arrival.v1" &&
        std::string_view(scene.from) == "003ebo" && std::string_view(scene.to) == "421dxn") {
        product = flight::openPublishedProduct(hostRoot, sessionNonce);
    } else if (const auto* row = selectPack(scene, travel)) {
        const flight::PackPin pin{row->target, row->archiveSha, row->sceneSha};
        product = flight::openPublishedProduct(hostRoot, sessionNonce, &pin);
    }
    if (!product) return {};
    return {scene.id, scene.from, scene.to, travel ? scene.credits : -1, std::move(product)};
}

inline flight::StoryScene storyScene(flight::camp::Story story, unsigned level, const std::string& to) {
    auto scene = flight::scene(story, level);
    if (!scene.id || (to != scene.to && to != scene.alternateTo)) return {};
    scene.to = to.c_str();
    return scene;
}

inline bool arm(flight::Peer& peer, Prepared&& prepared, flight::Offer& offer, flight::StoryScene scene, bool travel) {
    const auto options = sboption01::current();
    if (!peer.strict() || !sbcampaign01::rustModeEnabled || !sbcampaign01::rustModeEnabled() ||
        !options.kja_space_battles_enabled() || (travel && !options.kja_space_encounters_enabled()) || !scene.id ||
        prepared.mission != scene.id || prepared.from != scene.from || prepared.to != offer.destination ||
        prepared.to != scene.to || prepared.travelCredits != (travel ? scene.credits : -1))
        return false;
    return peer.arm(std::move(offer), std::move(prepared.product));
}

// These entry points run at an already-qualified native producer's committed edge. Its persistent peer is constructed
// on the owner thread with strict Rust selection. The original checkpoint dispatcher performs settlement.
template <class Dispatch>
inline sbseam01::Decision story(flight::Peer& peer, Prepared&& prepared, flight::Offer offer,
                                sbseam01::StoryHandoff& handoff, Dispatch&& dispatch) {
    const auto key = offer.key;
    const auto scene = storyScene(offer.story, offer.level, offer.destination);
    if (handoff.existingOnly(key) == sbseam01::Decision::reconcile) return sbseam01::Decision::reconcile;
    if (!arm(peer, std::move(prepared), offer, scene, false)) return sbseam01::Decision::original;
    return dispatch(key, &peer);
}

inline sbseam01::Decision travel(flight::Peer& peer, Prepared&& prepared, flight::Offer offer,
                                 sbseam01::TravelHandoff& handoff, sblive01::CommittedTravel action,
                                 const wchar_t* ini) {
    auto trip = action.trip;
    trip.options = sboption01::current();
    trip.exactProducer = sbcampaign01::verified(action.evidence);
    const auto plan = so01::host::plan(trip);
    const auto scene = flight::travelScene(trip, plan);
    const bool sameVisit = offer.key == action.key && offer.level == static_cast<unsigned>(trip.partyLevel);
    const bool ready = sameVisit && arm(peer, std::move(prepared), offer, scene, true);
    action.rust = ready ? &peer : nullptr;
    action.rustOnly = true;
    return handoff.confirm(action, ini);
}
} // namespace kja::space_campaign158
