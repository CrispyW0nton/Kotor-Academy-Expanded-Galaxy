#pragma once
// Game-thread adapter. Included after ECHANI01. Existing exact-image/VM gates remain owners.
#include "melee_policy_runtime_MELEE01_v001.h"
#include "melee_feat_native_MELEE02_v001.h"
#include "melee_tip_MELEEPOPUP01_v001.h" // The how-to banner shows once per tier (save global KJA_ML_TIP)
#include "../../protocol/kja_kickkey_KICKKEY01_v001.h"
namespace kja_melee_native {
namespace sg = kja_sabergui_native;
namespace tn = kja_testkit_native;
inline wchar_t path[MAX_PATH]{};
inline bool enabled = false;
inline int lesson = 0, challenge = 0;
// The tier banner names the RESOLVED INPUT01 attack/altattack keys (bridge startup sets the labels); kickkey01_enabled
// is input_bridge_INPUT02b_v001.inl's [kja] kickkey01 (0 = the legacy "attack punches, alt kicks" text). v016final
// merge: MELEEPOPUP01 decides WHEN the banner shows (once per tier); KICKKEY01 decides its TEXT.
inline char punch_label[32] = "left mouse", kick_label[32] = "right mouse", hint_text[96]{};
inline int grab_dc = 15, throw_dc = 18, effect_ms = 900;
inline uint32_t player_id = KJA_ITEM_NONE;
inline kja_meleetip::Mode tip_mode = kja_meleetip::Once;
inline kja_meleetip::State tip{};
inline int read(const wchar_t* section, const wchar_t* key, int def, int lo, int hi) {
    const int x = int(GetPrivateProfileIntW(section, key, def, path));
    return x < lo ? lo : x > hi ? hi : x;
}
inline void configure(const wchar_t* dir) {
    swprintf_s(path, L"%s\\kja_melee.ini", dir);
    enabled = read(L"melee", L"enabled", 1, 0, 1) != 0;
    grab_dc = read(L"melee", L"grab_dc", 15, 1, 99);
    throw_dc = read(L"melee", L"throw_dc", 18, 1, 99);
    effect_ms = read(L"melee", L"effect_ms", 900, 100, 2500);
    // MELEEPOPUP01 rollback key: [melee] tip_mode = 1 once per tier (default), 0 never.
    tip_mode = kja_meleetip::Mode(read(L"melee", L"tip_mode", 1, 0, 2));
}
// presentable (MELEEPOPUP01): gameplay is on screen (no GUI, pause or dialogue); a pending tip waits for it.
inline void tick(bool loading, bool presentable = true) {
    auto& er = kja_enemy::runtime;
    if (!enabled || loading || GetCurrentThreadId() != er.thread || er.player == KJA_ITEM_NONE) {
        kja_melee::current_player_tier = 0;
        player_id = KJA_ITEM_NONE;
        lesson = challenge = 0;
        kja_melee_feat_native::reset();
        tip.legacy_tier = 0;
        return;
    }
    if (player_id != er.player) {
        player_id = er.player;
        lesson = challenge = 0;
        kja_melee_feat_native::reset();
    }
    // Fail closed on every failed query, including same-ID save loads and busy VMs. (v016final): a failed query frame
    // keeps the last good tier (bounded); the tip below still decides only from successful samples (f.sample_ok), so a
    // held tier never shows or spends a banner.
    bool sampled = false, held = false;
    const unsigned t = kja_melee_feat_native::sample_held(er.thread, player_id, sampled, held);
    (void)held;
    tn::Vm v{};
    lesson = challenge = 0;
    bool vm_ok = false;
    int stored = 0;
    bool stored_ok = false;
    if (tn::open(v) == tn::Open::ok && sg::globals_handlers(v)) {
        vm_ok = true;
        sg::vm_get_number(v, "003EBO_Hand_Fight", lesson);
        sg::vm_get_number(v, "262TEL_Echani_Fights", challenge);
        if (tip_mode == kja_meleetip::Once) stored_ok = sg::vm_get_number(v, kja_meleetip::global_name, stored);
    }
    kja_meleetip::Frame f{};
    f.loading = false;
    f.presentable = presentable && kja_echani_native::runtime.show != nullptr; // no banner sink: never spend the tip
    f.sample_ok = sampled;
    f.tier = t;
    f.global_ok = stored_ok;
    f.global_value = stored;
    const kja_meleetip::Decision d = kja_meleetip::step(tip, tip_mode, f);
    auto& echani = kja_echani_native::runtime;
    if (d.show && echani.show) {
        if (kickkey01_enabled) {
            kja_kickkey::hint(d.show, punch_label, kick_label, hint_text, sizeof hint_text);
            echani.show(hint_text);
        } // KICKKEY01 text
        else
            echani.show(kja_meleetip::text(d.show)); // kja_kickkey::legacy_hint (kickkey01=0 rollback)
        if (tip_mode == kja_meleetip::Once && echani.log)
            echani.log("MELEEPOPUP01 tip tier=%u stored=%d write=%d value=%d session=%d global_broken=%d", d.show,
                       stored_ok ? stored : -1, int(d.write), d.value, tip.process_seen, int(tip.global_broken));
    }
    if (d.write && vm_ok) {
        int rb = -1;
        const bool ok = sg::vm_set_number(v, kja_meleetip::global_name, d.value) &&
                        sg::vm_get_number(v, kja_meleetip::global_name, rb) && rb == d.value;
        kja_meleetip::wrote(tip, ok);
        if (!ok && echani.log)
            echani.log("MELEEPOPUP01 %s write %d read back %d: no globalcat row? tips stay once per session only",
                       kja_meleetip::global_name, d.value, rb);
    }
    kja_melee::current_player_tier = t;
}
inline void grant(int i, kja_npc_grant& g) {
    kja_echani_native::hook_grant_bits(i, g);
    if (!kja_echani::melee_grant(g) || !kja_enemy03::empty(g.right) || !kja_enemy03::empty(g.left)) return;
    g.flags = kja_melee::npc_flags(g.flags, 0);
    if (!enabled || !kja_echani_native::runtime.rules_now.any()) return;
    int min1 = 0;
    if (!kja_echani_native::runtime.read_min1(g.object_id, min1) || !min1) return;
    char tag[32]{};
    kja_companion_native::tag(g.object_id, tag);
    const bool atris = !_stricmp(tag, "KJA_AtrisDuel"), hm = !_stricmp(tag, "Handmaiden");
    const bool sister = !_stricmp(tag, "SisterDojo") || !_stricmp(tag, "Dojo");
    if (!atris && !hm && !sister) return;
    if (sister && _stricmp(kja_enemy::runtime.module, "262tel")) return;
    // Read the native lesson state now: grants are built before tick in the frame.
    int lesson_now = 0;
    if (hm) {
        tn::Vm v{};
        if (tn::open(v) != tn::Open::ok || !sg::globals_handlers(v) ||
            !sg::vm_get_number(v, "003EBO_Hand_Fight", lesson_now))
            return;
    }
    const int stage = hm       ? int(kja_melee::handmaiden_tier(lesson_now))
                      : sister ? (challenge < 1   ? 1
                                  : challenge > 5 ? 5
                                                  : challenge)
                               : 0;
    wchar_t section[64]{};
    swprintf_s(section, L"%hs.%d", tag, stage);
    const unsigned def = atris ? 3u : hm ? kja_melee::handmaiden_tier(lesson_now) : kja_melee::sister_tier(stage);
    const unsigned tier = atris ? 3u : hm ? def : unsigned(read(section, L"tier", def, 1, 3));
    g.flags = kja_melee::npc_flags(g.flags, tier);
    g.flags = kja_echani::with_bits(g.flags, true, kja_echani::down(g.hp, kja_echani_native::runtime.cfg.yield_hp),
                                    kja_echani_native::runtime.s.player_down, true);
    g.force_mask = 0;
    memset(g.force_level, 0, sizeof(g.force_level));
    g.flags &= ~KJA_NPC_G_FORCE;
    g.aggression = uint8_t(read(section, L"aggression", tier + 2, 1, 5));
    g.reserved[1] =
        (g.reserved[1] & 65535u) | (unsigned(read(section, L"delay_ms", 1100 - int(tier) * 100, 300, 3000)) << 16);
}
inline bool veto(const kja_cb_event& e) {
    if (!kja_melee::tagged(e)) return false;
    // Every sister has her own floor; ECHANI01's single-opponent session is not sufficient for five.
    for (uint32_t id : {e.attacker, e.target}) {
        int m = 0;
        kja_enemy_native::Facts f{};
        if (kja_echani_native::runtime.read_min1(id, m) && m && kja_enemy_native::facts(id, f, false) && f.hp <= 1)
            return true;
    }
    unsigned t = 0;
    if (e.attacker == player_id)
        t = kja_melee::current_player_tier;
    else {
        const int i = kja_enemy::runtime.owner.find_owning(e.attacker);
        if (i >= 0) t = kja_melee::npc(kja_enemy::runtime.slot[i].grant.flags);
    }
    return !kja_melee::shape(e, t);
}
inline void after(const kja_cb_event& e, int result, const kja_cb::NativeVerdict& d) {
    if (!kja_melee::tagged(e) || !d.rolled) return;
    if (result == 0) {
        if (kja_echani_native::runtime.show)
            kja_echani_native::runtime.show(e.target == player_id ? "Blocked - counter during recovery"
                                                                  : "Your attack was defended");
        return;
    }
    if (!kja_melee::effect(kja_melee::move(e), true, false, result, d.rolled)) return;
    // Re-resolve after damage callbacks. LastDamager must be THIS contact's attacker.
    kja_enemy_native::Facts target{};
    if (!kja_enemy_native::facts(e.target, target, false) || target.hp <= 1 || target.last_damager != e.attacker)
        return;
    tn::Vm v{};
    if (tn::open(v) != tn::Open::ok || !sg::globals_handlers(v)) return;
    int oldDC = 0, oldMS = 0;
    sg::vm_get_number(v, "KJA_ML_DC", oldDC);
    sg::vm_get_number(v, "KJA_ML_FX", oldMS);
    const int dc = kja_melee::move(e) == kja_melee::Throw ? throw_dc : grab_dc;
    if (!sg::vm_set_number(v, "KJA_ML_DC", dc) || !sg::vm_set_number(v, "KJA_ML_FX", effect_ms / 100)) {
        sg::vm_set_number(v, "KJA_ML_DC", oldDC);
        sg::vm_set_number(v, "KJA_ML_FX", oldMS);
        return;
    }
    char name[] = "kja_ml_effect";
    tn::ExoStr es{name, 13};
    __try {
        reinterpret_cast<int(__thiscall*)(uintptr_t, tn::ExoStr*, uint32_t, int)>(0x6fd8d0)(v.vm, &es, e.target, 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    sg::vm_set_number(v, "KJA_ML_DC", oldDC);
    sg::vm_set_number(v, "KJA_ML_FX", oldMS);
}
}
