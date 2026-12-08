//  SPDX-License-Identifier: GPL-2.0-only
//  Combat-only extraction of Raven/OpenJK AI_BobaFett.cpp. Distances here are JA units.
#pragma once
#include "hunter_space.h"
#include "hunterflight256_policy.h"
namespace boba162 {
enum class Tactic { rifle, missile, flame };
struct Combat {
    unsigned target=0, generation=0;
    int seen=-1, selectedUntil=0, thoughtAt=-1, standTime=0;
    Tactic tactic=Tactic::rifle;
    bool visible=false, fire=false, retreat=false;
    float velocity[3]{};
    jetstate241::Station station{};
    jetstate241::Draw draw=jetstate241::Draw::none;
    int planAt=0, lastChoice=-1;
    bool disengage=false, bladeEscape=false, escapeLanded=false;
    int escapePlanAt=0, missedStations=0;
    int bladeContactAt=-1;
    float launchHeightM=0.f;
    jetstate241::Point plannedTarget{};
    bool lifted=false;
};

// Boba_Update's head trace is supplied by the active NPC think. Do not carry
// last sight or the old target's weapon choice across a target lease change.
inline bool update(Combat& c,unsigned target,unsigned gen,int now,bool visible) {
    const bool changed=c.target!=target || c.generation!=gen;
    if (changed) {
        c={};
        c.target=target;
        c.generation=gen;
    }
    c.visible=visible;
    if (visible) c.seen=now;
    c.thoughtAt=now;
    return changed;
}

// Boba_TacticsSelect, combat branches. The stock mission's NPC->count
// (number of escapes) is replaced by the published difficulty roll.
inline Tactic select(float distance,bool recent,bool flameReady,bool rocketReady,int roll) {
    if (distance<128.f) return flameReady ? Tactic::flame : Tactic::rifle;
    return recent && rocketReady && roll>0 ? Tactic::missile : Tactic::rifle;
}

inline bool recent(const Combat& c,int now) {
    return c.seen>=0 && now>=c.seen && now-c.seen<1000;
}

// Boba_FireDecide. KOTOR grants the item, muzzle alignment, finite charge
// and contact independently after this intent has been published.
inline bool fireDecide(Tactic tactic,bool armed,bool delayDone,bool seen,bool missileClear) {
    return armed && delayDone && seen && (tactic!=Tactic::missile || missileClear);
}

inline bool fresh(const Combat& c,unsigned target,unsigned gen,int now) {
    return target && c.target==target && c.generation==gen && c.thoughtAt>=0 &&
        now>=c.thoughtAt && now-c.thoughtAt<=250;
}
}
