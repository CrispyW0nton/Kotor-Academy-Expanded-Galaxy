#pragma once
// MELEE02 reuses the exact-image bridge owner and native table / controlled-actor helpers.
#include "race_package_native_RACE01_v005.h"
#include "../../protocol/kja_feathold_FEATHOLD01_v001.h" // (v016final): hold the last good tier over failed query frames
namespace kja_melee_feat_native {
namespace tn = kja_testkit_native;
inline int kick_id = -1, grapple_id = -1;
// The player's last good unarmed tier (MELEE01 tick); [kja] feat_hold_frames sets max_hold.
inline kja_feathold::Hold<unsigned> tier_hold{};
inline void reset() {
    kick_id = grapple_id = -1;
    tier_hold.reset();
}
// No pointer survives a call. No script installation, save mirror, grant or VM re-entry.
inline bool has(const kja_race_native::Gate& gate, uint32_t actor, int feat, bool& owned) {
    owned = false;
    if (feat < 0 || feat > 32767 || !kja_race_native::actor_matches(gate, actor)) return false;
    tn::Vm v{};
    if (tn::open(v) != tn::Open::ok) return false;
    bool ok = false;
    __try {
        if (tn::depth(v) != 0) return false;
        if (reinterpret_cast<uintptr_t*>(v.table)[285] != 0x67e1b0 ||
            memcmp(reinterpret_cast<void*>(0x67e1b0), "\x55\x8b\xec\x83\xec\x2c\x89\x4d", 8) != 0)
            return false;
        int result = 0;
        if (tn::push_object(v, actor) && tn::push_int(v, feat) && tn::run(v, 285, 2) == 0 &&
            kja_race_native::pop_int(v, result) && tn::depth(v) == 0) {
            owned = result != 0;
            ok = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return kja_race_native::finish_stack(v) && ok;
}
inline bool sample_checked(DWORD thread, uint32_t actor, unsigned& out, unsigned* explicitFeats = nullptr) {
    out = 1;
    if (explicitFeats) *explicitFeats = 0;
    // exact=true is supplied only inside bridge_v004's accepted exact-EXE lifetime.
    kja_race_native::Gate gate{thread, true, true};
    if (!kja_race_native::context(gate)) return false;
    if (kick_id < 0 || grapple_id < 0) {
        // Resolve appended rows by unique label, never a fixed row number. A duplicate fails closed.
        int k = -1, g = -1;
        if (!kja_race_native::label_id(gate, "feat", "KJA_UNARMED_KICKS", k) ||
            !kja_race_native::label_id(gate, "feat", "KJA_UNARMED_GRAPPLES", g) || k == g)
            return false;
        kick_id = k;
        grapple_id = g;
    }
    bool kicks = false, grapples = false;
    if (!has(gate, actor, kick_id, kicks) || !has(gate, actor, grapple_id, grapples)) return false;
    out = kja_melee::tier(kicks, grapples);
    if (explicitFeats) *explicitFeats = unsigned(kicks) | (unsigned(grapples) << 1);
    return true;
}
inline unsigned sample(DWORD thread, uint32_t actor) {
    unsigned t = 1;
    return sample_checked(thread, actor, t) ? t : 1u;
}
// (v016final): the gameplay tier. A failed frame keeps this actor's last good tier for up to tier_hold.max_hold
// consecutive frames (then, or with no good sample yet, tier 1 as before). Sampled = this frame's queries all
// succeeded.
inline unsigned sample_held(DWORD thread, uint32_t actor, bool& sampled, bool& held) {
    unsigned raw = 1;
    sampled = sample_checked(thread, actor, raw);
    return tier_hold.step(sampled, raw, actor, 1u, &held);
}
}
