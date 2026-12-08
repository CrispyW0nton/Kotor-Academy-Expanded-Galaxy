#pragma once
// GRIP01 additive, value-only ABI. K2 owns k2; JA owns ja. Npc.v2 is frozen.
#include "kja_stun_STUN01_v001.h"
namespace kja_grip {
constexpr uint32_t Magic = 0x31505247u, Version = 1, Slots = KJA_NPC_SLOTS;
constexpr const char* Name = "Local\\EGTEST01_v002.KotorJABridge.grip.GRIP01.v1";
enum Mode : uint32_t { K2Hold, HoldMove, LiftMoveCrush };
enum Phase : uint32_t { Idle, Holding, Falling, Landed };
enum Reason : uint32_t {
    None,
    FUp,
    Cap,
    AutoHold,
    EffectGone,
    Death,
    PlayerHeld,
    Range,
    LOS,
    Pause,
    Menu,
    Focus,
    Dialogue,
    LiveOff,
    PartySwitch,
    Area,
    Save,
    SlotRelease,
    Stale,
    Invalid
};
inline const char* reason_name(uint32_t r) {
    static const char* n[] = {"none",  "f_up",        "hold_cap",     "auto_hold", "effect_removed",
                              "death", "player_held", "range",        "los",       "pause",
                              "menu",  "focus",       "dialogue",     "live_off",  "party_switch",
                              "area",  "save",        "slot_release", "stale",     "invalid"};
    return r < sizeof(n) / sizeof(*n) ? n[r] : "invalid";
}
#pragma pack(push, 8)
struct Values {
    uint32_t mode, tier, hold_cap_ms, auto_hold_ms;
    float lift_units, follow_distance_units, follow_speed_units, range_units;
    uint32_t require_los;
    char crush_anim[64];
    // Stage b schema space, inert in stage a. No existing knockback cvar is republished.
    float throw_strength, up_velocity, knockdown_strength, spin_degrees;
    uint32_t spin_hold_ms, reserved[3];
};
struct Grant {
    uint32_t slot, id, owner_epoch, spell, revision, effects_revision, caster, status;
    uint64_t effect_id;
    uint32_t authorized, release_reason;
    Values values;
};
struct Host {
    volatile uint32_t seq;
    uint32_t host_epoch;
    uint64_t qpc;
    uint32_t player_id, area_id, f_held, stop_reason;
    uint64_t f_qpc;
    Grant grants[Slots];
};
struct Echo {
    uint32_t id, owner_epoch, revision, phase, reason, reserved;
};
struct Peer {
    volatile uint32_t seq;
    uint32_t host_epoch;
    uint64_t qpc;
    Echo slots[Slots];
};
struct Shared {
    uint32_t magic, version, size, reserved;
    Host k2;
    Peer ja;
};
#pragma pack(pop)
static_assert(sizeof(Values) == 132 && sizeof(Grant) == 184, "GRIP01 tier / grant ABI");
static_assert(offsetof(Host, grants) == 40 && sizeof(Host) == 1328, "GRIP01 host ABI");
static_assert(sizeof(Peer) == 184 && offsetof(Shared, k2) == 16 && sizeof(Shared) == 1528, "GRIP01 mapping ABI");
inline bool key(const Grant& a, const kja_npc_grant& b, uint32_t slot) {
    return a.slot == slot && a.id == b.object_id && a.owner_epoch == b.owner_epoch && a.owner_epoch != 0;
}
// Native effect values, never a retained K2 pointer. Read type 8 only: implementation type 9 is derived.
struct Applied {
    uint64_t id = 0;
    uint32_t caster = 0, spell = ~0u, status = 0;
    bool valid = false, ambiguous = false;
};
inline bool authorize(const kja_npc_grant& g, uint32_t previous_mask, uint32_t previous_rev, const Applied& a,
                      uint32_t player, bool hostile) {
    return g.state == KJA_NPC_OWNED && g.hp > 0 && hostile && g.owner_epoch && g.effects_revision != previous_rev &&
           (g.effects & KJA_NPC_E_HELPLESS) && !(previous_mask & KJA_NPC_E_HELPLESS) && a.valid && !a.ambiguous &&
           a.id && a.caster == player && player != 0x7f000000u && a.spell != ~0u;
}
// Window overload. The caller's per-effect-id window (500 ms after a seeded HELPLESS rise, effect id not yet consumed)
// replaces the single rise-frame clauses (effects_revision!=previous_rev, previous HELPLESS clear), so a one-frame stop
// or a lagging attribution at the rise no longer loses the cast. Every other condition is kept.
inline bool authorize(const kja_npc_grant& g, const Applied& a, uint32_t player, bool hostile, bool window) {
    return window && g.state == KJA_NPC_OWNED && g.hp > 0 && hostile && g.owner_epoch &&
           (g.effects & KJA_NPC_E_HELPLESS) && a.valid && !a.ambiguous && a.id && a.caster == player &&
           player != 0x7f000000u && a.spell != ~0u;
}
struct Hold {
    uint32_t phase = Idle, revision = 0, reason = None;
    uint64_t started = 0;
    bool automatic = false;
    void begin(uint32_t rev, bool held, uint64_t now) {
        phase = Holding;
        revision = rev;
        reason = None;
        started = now;
        automatic = !held;
    }
    uint32_t stop(const Values& v, bool held, bool applied, uint32_t boundary, uint64_t now) const {
        if (boundary) return boundary;
        if (!applied) return EffectGone;
        const uint64_t elapsed = now >= started ? now - started : 0;
        if (elapsed >= v.hold_cap_ms) return Cap;
        if (automatic) return elapsed >= v.auto_hold_ms ? AutoHold : None;
        return held ? None : FUp;
    }
};
}
