#pragma once
// Versioned copy of grip_effect_GRIP01_v002.h. Only attribute changes: the creator-less candidate status is supplied by
// the caller from the resolved tiers (Choke/Kill 7, Crush 15; kja_force_physics.ini native_status) instead of the fixed
// status 15. Every other attribution rule is unchanged, so an NPC Choke is never captured: the player's own F cast
// record on that exact target within CastMs, the post-rise native last caster/spell pair equal to the player and that
// cast, and a veto for any other valid last caster.
#include <windows.h>
#include "../../protocol/kja_grip_GRIP02_v001.h"
#include "../../protocol/dominion_ground_v001.h"
namespace kja_grip_native {
using namespace kja_grip;
struct GroundEffects {
    kja_dominion_ground::Knockdown knock;
    uint8_t dominant = 0;
};
inline bool read_applied(uintptr_t c, Applied& out, bool dominion_baseline = false, GroundEffects* ground = nullptr) {
    out = {};
    if (ground) *ground = {};
    __try {
        if (!c) return false;
        const uint8_t dominant = *reinterpret_cast<const uint8_t*>(c + 0xff5);
        if (ground) ground->dominant = dominant;
        const int count = *reinterpret_cast<const int*>(c + 0x14c);
        const uintptr_t list = *reinterpret_cast<const uintptr_t*>(c + 0x148);
        if (count < 0 || count > 4096 || (!list && count)) return false;
        for (int i = 0; i < count; ++i) {
            const uintptr_t e = *reinterpret_cast<const uintptr_t*>(list + 4 * i);
            if (!e) continue;
            const auto type = *reinterpret_cast<const uint16_t*>(e + 8);
            if (ground && type == kja_dominion_ground::KnockdownEffect)
                ground->knock.observe(*reinterpret_cast<const uint64_t*>(e));
            if (type != kja_dominion_ground::StatusEffect) continue;
            const int ni = *reinterpret_cast<const int*>(e + 0x30);
            const uintptr_t ints = *reinterpret_cast<const uintptr_t*>(e + 0x34);
            if (ni < 1 || ni > 4096 || !ints) return false;
            const int status = *reinterpret_cast<const int*>(ints);
            // A pre-existing Grip state can sit under a different dominant state. Keep the ordinary dominant-only
            // reader at runtime and for other rows.
            if (dominion_baseline ? (status != 7 && status != 10) : status != dominant) continue;
            Applied a;
            a.status = uint32_t(status);
            a.id = *reinterpret_cast<const uint64_t*>(e);
            a.caster = *reinterpret_cast<const uint32_t*>(e + 0x18);
            a.spell = *reinterpret_cast<const uint32_t*>(e + 0x1c);
            a.valid = true;
            if (out.valid && (out.caster != a.caster || out.spell != a.spell || out.id != a.id)) {
                out.ambiguous = true;
                continue;
            }
            if (!out.valid) out = a;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out = {};
        return false;
    }
}
// ExecuteCommandEffectCrush 0x00672830 never calls SetCreator, so a Crush effect keeps creator 0x7f000000 / spell ~0
// and GRIP01 skipped it. Read the creature's last spell-cast-at pair instead (+0x1fc caster, +0x200 spell: written by
// CSWSCreature::EventHandler case 2, read by GetLastSpellCaster/GetLastSpell 0x006880f0).
constexpr uint32_t ObjectInvalid = 0x7f000000u, CrushStatus = 15;
constexpr uint64_t CastMs = 3000, WindowMs = 500;
inline bool read_cast_at(uintptr_t c, uint32_t& caster, uint32_t& spell) {
    caster = ObjectInvalid;
    spell = ~0u;
    __try {
        if (!c) return false;
        caster = *reinterpret_cast<const uint32_t*>(c + 0x1fc);
        spell = *reinterpret_cast<const uint32_t*>(c + 0x200);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        caster = ObjectInvalid;
        spell = ~0u;
        return false;
    }
}
// Bridge-side key: the last accepted player F-cast of a moving (non-K2Hold) tier, owned target or not.
struct Cast {
    uint32_t spell = ~0u, target = ObjectInvalid;
    uint64_t ms = 0;
};
enum class Attribution { none, wait, ok, veto };
// Pure. Only a creator-less effect of a configured tier status (GRIP02; was status 15 only) on the player's cast target
// within CastMs is a candidate. The native pair is trusted only after the rise tick (SignalEvent runs before the
// save/resist branch, so a resisted earlier player Crush can leave player/spell behind on the rise frame); another
// valid caster vetoes.
inline Attribution attribute(const Applied& e, uint32_t object_id, uint32_t player, const Cast& cast, uint64_t now,
                             bool post_rise, bool native_ok, uint32_t last_caster, uint32_t last_spell,
                             bool status_ok) {
    if (!e.valid || e.ambiguous || !e.id || !status_ok || e.caster != ObjectInvalid || e.spell != ~0u || !cast.ms ||
        cast.target != object_id || now < cast.ms || now - cast.ms > CastMs)
        return Attribution::none;
    if (!post_rise || !native_ok) return Attribution::wait;
    if (player && player != ObjectInvalid && last_caster == player && last_spell == cast.spell) return Attribution::ok;
    if (last_caster && last_caster != ObjectInvalid && last_caster != player) return Attribution::veto;
    return Attribution::wait;
}
// Authorization window keyed on the effect id instead of the single HELPLESS rise frame. Only a rise seen after seeding
// counts (a re-grant's first tick is not a rise, so it cannot re-lift the same effect).
inline bool track_rise(bool seeded, uint32_t previous_mask, uint32_t effects, uint64_t now, uint64_t& rise_ms) {
    const bool helpless = (effects & KJA_NPC_E_HELPLESS) != 0,
               rise = seeded && helpless && !(previous_mask & KJA_NPC_E_HELPLESS);
    if (rise)
        rise_ms = now;
    else if (!helpless)
        rise_ms = 0;
    return rise;
}
inline bool window_open(uint64_t rise_ms, uint64_t now) {
    return rise_ms && now >= rise_ms && now - rise_ms <= WindowMs;
}
inline bool in_window(uint32_t effects, uint64_t effect_id, uint64_t consumed, uint64_t rise_ms, uint64_t now) {
    return (effects & KJA_NPC_E_HELPLESS) && effect_id && effect_id != consumed && window_open(rise_ms, now);
}
// Window closed: consume the effect id so the same native effect can never lift later. True = this rise was never
// resolved (no authorize, no veto), i.e. log the C4 skip once.
inline bool expire(uint64_t& rise_ms, uint64_t& consumed, uint64_t effect_id, uint64_t now) {
    if (!rise_ms || window_open(rise_ms, now)) return false;
    rise_ms = 0;
    if (effect_id && effect_id == consumed) return false;
    if (effect_id) consumed = effect_id;
    return true;
}
}
