#pragma once
// Game-thread adapter for the acrobatics feat chain. Included by bridge_v004.cpp after MELEE01/MELEE02. Reuses
// MELEE02's guarded GetHasFeat (ACTION 285 at 0x0067e1b0, exact-image byte check, idle VM, SEH, stack restore) and
// RACE01's effective-table label lookup. No pointer survives a call; no grants, globals or saves. Fail closed: any
// failed lookup or query gives Feats{ok=false}, i.e. the base tier with no evasive/strikes/advanced bits.
#include "melee_feat_native_MELEE02_v001.h"
#include "jump_runtime_VERT01_v001.h"
#include "../../protocol/kja_feats_FEATS02_v001.h"
#include "../../protocol/kja_feathold_FEATHOLD01_v001.h" // (v016final)
namespace kja_feats02_native {
struct Runtime {
    bool enabled = true;          // [kja] acrobatics_feats (default 1);
    int override_level = 0;       // [kja] acrobatics_override: 1..3 forces the level; anything else = off
    bool jump_progression = true; // [kja] jump_advanced_feat_progression (default 1)
    int acro_id = -1, advanced_id = -1, strikes_id = -1;
    uint32_t epoch = 0;
    unsigned retry = 0;
    kja_feats02::Feats feats{};
    kja_feats02::Source src = kja_feats02::SrcOff;
    // (v016final): last good Feats of this actor over failed query frames. Feeds the VERT01 acrobatics level and the
    // FP02/DODGE01 bits below.
    kja_feathold::Hold<kja_feats02::Feats> hold{};
    bool held = false;
    void reset() {
        acro_id = advanced_id = strikes_id = -1;
        retry = 0;
        hold.reset();
    }
    // Resolve the appended rows by unique label. A missing or duplicate label fails closed; retried every 120 frames.
    bool resolve(const kja_race_native::Gate& gate) {
        if (acro_id >= 0 && advanced_id >= 0 && strikes_id >= 0) return true;
        if (retry++ % 120) return false;
        int a = -1, b = -1, c = -1;
        if (!kja_race_native::label_id(gate, "feat", kja_feats02::label_acro, a) ||
            !kja_race_native::label_id(gate, "feat", kja_feats02::label_advanced, b) ||
            !kja_race_native::label_id(gate, "feat", kja_feats02::label_strikes, c) || a < 0 || b < 0 || c < 0 ||
            a == b || b == c || a == c)
            return false;
        acro_id = a;
        advanced_id = b;
        strikes_id = c;
        retry = 0;
        return true;
    }
    kja_feats02::Feats sample(DWORD thread, uint32_t actor) {
        kja_feats02::Feats f{};
        // exact=true is supplied only inside bridge_v004's accepted exact-EXE lifetime (as MELEE02).
        kja_race_native::Gate gate{thread, true, true};
        if (!kja_race_native::context(gate) || !resolve(gate)) return f;
        bool x = false;
        if (!kja_melee_feat_native::has(gate, actor, acro_id, x)) return f;
        f.acro = x;
        if (!kja_melee_feat_native::has(gate, actor, advanced_id, x)) return f;
        f.advanced = x;
        if (!kja_melee_feat_native::has(gate, actor, strikes_id, x)) return f;
        f.strikes = x;
        bool u1 = false, u2 = false, ev = false;
        if (!kja_melee_feat_native::has(gate, actor, kja_feats02::feat_uncanny_dodge_1, u1) ||
            !kja_melee_feat_native::has(gate, actor, kja_feats02::feat_uncanny_dodge_2, u2) ||
            !kja_melee_feat_native::has(gate, actor, kja_feats02::feat_evasion, ev))
            return f;
        f.uncanny = u1 || u2;
        f.evasion = ev;
        f.ok = true;
        return f;
    }
    // After kja_vert::Runtime::tick (which computed the WALLACRO01 level and zeroed it when not live): recompute the
    // level with the feat tier and publish the FEATS02 bits for the force gate. Game thread only.
    void apply(kja_vert::Runtime& v, DWORD thread, bool loading) {
        v.feats02_bits = 0;
        feats = {};
        src = kja_feats02::SrcOff;
        held = false;
        // Never hold across loading, death, actor loss or FEATS02 off (the FEATS02 source pin keeps the guard line
        // below).
        if (!enabled || !v.enabled || v.failed || loading || GetCurrentThreadId() != thread || !v.actor.valid ||
            !v.actor.alive)
            hold.reset();
        if (!enabled || !v.enabled || v.failed || loading || GetCurrentThreadId() != thread || !v.actor.valid ||
            !v.actor.alive)
            return;
        if (v.epoch != epoch) {
            epoch = v.epoch;
            reset();
        } // area/rule reload: re-resolve labels (same-module reloads too)
        const int scoped_override = kja_feats02::arena_override(override_level, v.actor.module);
        const kja_feats02::Feats raw = sample(thread, v.actor.id);
        feats = hold.step(raw.ok, raw, v.actor.id, raw, &held);
        src = kja_feats02::source(feats, scoped_override);
        // Height follows K2-owned Advanced Acrobatics, never the arena override. FEATHOLD01 retains its existing
        // bounded, same-actor query policy.
        v.upgrade_jump_from_advanced(jump_progression, feats.ok && feats.advanced);
        v.acro = kja_feats02::rank(v.rank, v.actor.force_user != 0, v.force_user_acro_base, feats, v.acro_caps,
                                   scoped_override);
        v.feats02_bits = kja_feats02::bits(feats, v.rank, v.acro);
    }
};
inline Runtime runtime; // the bridge's single instance (configured from [kja] in kja_bridge.ini)
} // namespace kja_feats02_native
