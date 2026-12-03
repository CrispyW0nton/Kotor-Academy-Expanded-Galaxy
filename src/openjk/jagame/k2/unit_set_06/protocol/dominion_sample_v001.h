#pragma once
#include "kja_grip_read_continuity_v001.h"

namespace kja_grip::dominion_sample {
constexpr uint64_t WallLimitMs = 400; // 363.14 ms recorded outage, rounded up with bounded margin
constexpr int SimLimitMs = 150;
enum Issue : unsigned {
    GripMap, GripCopy, HostClock, FClock, NpcCopy, NpcClock, InputClock, CombatMissing,
    WorldMismatch, OwnerMismatch, ExplicitStop, IssueCount
};

struct NpcSample {
    bool usable, copied;
    uint32_t combatEpoch, controlledPlayer;
};

struct Sample {
    unsigned issues = 0;
    uint32_t stop = None;
    uint64_t stamp = 0;
    bool npcCurrent = false, gripCurrent = false;

    void note(Issue issue) { issues |= 1u << issue; }
    void reject(uint32_t reason, Issue issue) {
        if (!stop) stop = reason;
        note(issue);
    }
    bool moving() const { return !issues; }
    bool opaque() const { return issues && !stop; }
    bool placement(uint32_t phase, bool frozen, uint64_t now, uint64_t hz) const {
        if (frozen || !kja_npc::fresh(stamp, now, hz)) return false;
        if (phase == Holding) return moving();
        // The host already qualifies terminal gravity placements, including a fresh F-up.
        return (phase == Falling || phase == Landed) && !(issues & ~(1u << ExplicitStop));
    }
};

inline bool world_match(const Host& grip, const kja_npc_k2& npc) {
    return grip.host_epoch && grip.host_epoch == npc.host_epoch &&
        grip.player_id == npc.player_id && grip.area_id == npc.area_id;
}

inline Sample classify(const Host& last, const Host& next, bool mapped, bool copied,
                       const kja_npc_k2& npc, NpcSample source, uint64_t inputQpc, uint32_t inputStop,
                       uint64_t now, uint64_t hz) {
    Sample result;
    if (!mapped) result.note(GripMap);
    else if (!copied) result.note(GripCopy);
    const bool hostFresh = copied && kja_npc::fresh(next.qpc, now, hz);
    const bool fFresh = copied && kja_npc::fresh(next.f_qpc, now, hz);
    const bool npcFresh = kja_npc::fresh(npc.qpc, now, hz);
    const bool inputFresh = kja_npc::fresh(inputQpc, now, hz);
    if (copied && !hostFresh) result.note(HostClock);
    if (copied && !fFresh) result.note(FClock);
    if (!source.copied) result.note(NpcCopy);
    if (!npcFresh) result.note(NpcClock);
    if (!inputFresh) result.note(InputClock);
    if (!source.combatEpoch) result.note(CombatMissing);

    // Honor the fresh stop lanes even when another mapping is unreadable or unusable.
    if (inputFresh && inputStop) result.reject(inputStop, ExplicitStop);
    if (source.copied && npcFresh && (npc.flags & KJA_NPC_K_FAULTED))
        result.reject(LiveOff, ExplicitStop);
    const auto& expected = last.host_epoch ? last : next;
    result.npcCurrent = source.copied && npcFresh && world_match(expected, npc);
    result.gripCurrent = hostFresh &&
        next.host_epoch == expected.host_epoch && next.area_id == expected.area_id &&
        next.player_id == expected.player_id;
    if ((source.copied && npcFresh && !world_match(expected, npc)) ||
        (source.combatEpoch && source.combatEpoch != expected.host_epoch))
        result.reject(Area, WorldMismatch);
    if (inputFresh && source.controlledPlayer != expected.player_id)
        result.reject(PartySwitch, OwnerMismatch);
    if ((hostFresh || fFresh) &&
        (next.host_epoch != expected.host_epoch || next.area_id != expected.area_id ||
         next.player_id != expected.player_id))
        result.reject(Area, WorldMismatch);
    if (result.gripCurrent && next.stop_reason) result.reject(next.stop_reason, ExplicitStop);
    if (fFresh && next.host_epoch == expected.host_epoch && next.area_id == expected.area_id &&
        next.player_id == expected.player_id && !next.f_held)
        result.reject(FUp, ExplicitStop);
    if (!source.usable && !result.issues) result.note(CombatMissing);

    if (!(result.issues & ~(1u << ExplicitStop))) {
        result.stamp = inputQpc < next.qpc ? inputQpc : next.qpc;
        if (next.f_qpc < result.stamp) result.stamp = next.f_qpc;
        if (npc.qpc < result.stamp) result.stamp = npc.qpc;
    }
    return result;
}

inline bool native_grant(const Grant& grant) {
    return !grant.release_reason && same_dominion_hold(grant,grant.caster,true,true,grant.revision,grant.effect_id);
}

enum class Pose { Fresh, Frozen, Recover, End };
struct Window {
    uint64_t stamp = 0;
    int sim = 0;
    bool frozen = false;

    Pose observe(uint64_t current, bool opaque, uint64_t now, uint64_t hz, int time) {
        if (current && (!stamp || (current >= stamp && current - stamp <= hz * KJA_STALE_MS / 1000 && !frozen))) {
            stamp = current;
            sim = time;
            return Pose::Fresh;
        }
        if (!stamp || !hz || now < stamp || now - stamp >= hz * WallLimitMs / 1000 ||
            time < sim || int64_t(time) - sim >= SimLimitMs) {
            frozen = false;
            return Pose::End;
        }
        if (current >= stamp) {
            stamp = current;
            sim = time;
            frozen = false;
            return Pose::Recover;
        }
        frozen = opaque;
        return opaque ? Pose::Frozen : Pose::End;
    }
};
}
