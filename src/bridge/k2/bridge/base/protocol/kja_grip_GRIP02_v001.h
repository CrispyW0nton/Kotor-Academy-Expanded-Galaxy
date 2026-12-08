#pragma once
// Additive extension of the GRIP01 value-only ABI. Values/Grant/Host/Peer sizes are unchanged (the GRIP01
// static_asserts still hold). Values.reserved[0] becomes a flags word and the echo phase gains Suspended=4. The mapping
// moves to a new name and version 2, so a GRIP01-only peer never maps a GRIP02 peer: a mixed install fails closed to
// the STUN01 path on both sides instead of misreading phase 4 or the flags.
#include "kja_grip_GRIP01_v001.h"
namespace kja_grip {
constexpr uint32_t Version2 = 2;
constexpr const char* Name2 = "Local\\EGTEST01_v002.KotorJABridge.grip.GRIP02.v2";
// Phase extension. Holding ended softly (F-up, tap, cap, range, LOS, player held, pause, menu, focus): the victim keeps
// its choke/crush pose in the air with zero velocity until the native effect ends, then Falling -> Landed.
constexpr uint32_t Suspended = 4;
// Values.reserved[0]. Zero = the GRIP01 behaviour, byte for byte.
enum Flag : uint32_t {
    HoverFloor = 1u,       // hold height = traced floor under the victim + lift_units (absolute, never additive)
    SuspendOnRelease = 2u, // soft ends suspend instead of dropping; the post-drop crush presentation is not used
    YawAim = 4u            // drag target = player + yaw direction * grab distance (view pitch ignored)
};
constexpr uint32_t KnownFlags = HoverFloor | SuspendOnRelease | YawAim;
inline uint32_t flags(const Values& v) {
    return v.reserved[0] & KnownFlags;
}
inline bool has(const Values& v, uint32_t f) {
    return (flags(v) & f) != 0;
}
inline const char* phase_name(uint32_t p) {
    static const char* n[] = {"idle", "holding", "falling", "landed", "suspended"};
    return p < sizeof(n) / sizeof(*n) ? n[p] : "invalid";
}
// Soft ends of a hold. Everything else (EffectGone, Death, Dialogue, LiveOff, PartySwitch, Area, Save, SlotRelease,
// Stale, Invalid) is hard and always drops.
inline bool soft(uint32_t why) {
    switch (why) {
        case FUp:
        case Cap:
        case AutoHold:
        case Range:
        case LOS:
        case PlayerHeld:
        case Pause:
        case Menu:
        case Focus: return true;
        default: return false;
    }
}
// K2 side: host stops that must not withdraw a SuspendOnRelease authorization (the native effect is still running).
inline bool host_soft(uint32_t why) {
    return why == Pause || why == Menu || why == Focus || why == PlayerHeld;
}
// The host stop that withdraws an authorization: soft host stops are ignored for SuspendOnRelease tiers.
inline uint32_t host_stop(const Values& v, uint32_t stop) {
    return stop && has(v, SuspendOnRelease) && host_soft(stop) ? uint32_t(None) : stop;
}
// Holding rule with suspension. A tap (F already up when K2 authorized) suspends at once instead of waiting
// auto_hold_ms. Boundaries and a missing effect are still decided by GRIP01's Hold::stop first.
inline uint32_t stop2(const Hold& h, const Values& v, bool held, bool applied, uint32_t boundary, uint64_t now) {
    if (has(v, SuspendOnRelease) && h.automatic && !boundary && applied) return AutoHold;
    return h.stop(v, held, applied, boundary, now);
}
// Suspended rule: None = stay suspended; otherwise the drop reason. Soft boundaries never drop a suspended victim.
inline uint32_t suspended_end(bool applied, uint32_t boundary) {
    if (boundary && !soft(boundary)) return boundary;
    return applied ? uint32_t(None) : uint32_t(EffectGone);
}
}
