#pragma once
// K2-side keys of the heavy repeater heat feature. Read once at bridge initialize, BEFORE kja_blaster_native::configure
// (BLASTER01's profile cache applies the d20 family override below). [kja] in kja_bridge.ini: heat01 master switch +
// levers [heat.heavy] [heat.repeater] [heat.npc] in kja_blasters.ini: per-family curves (absent section = built-in
// defaults = design tuning table A; heat_per_shot=0 removes a family's heat) Every value is clamped; garbage keeps the
// default. Pure config (no native calls): included by blasters_native_BLASTER01, combat_tempo_native_TEMPO01 and
// heat_native_HEAT01 (and their CTest builds).
#include <windows.h>
#include <cwchar>
#include <cstdio>
#include "../../protocol/kja_heat_HEAT01_v001.h"
#include "../../protocol/kja_heat_HEAT02_v001.h"
namespace kja_heat_keys {
struct Keys {
    bool enabled = false; // heat01
    bool blaster13l_balance = true, blaster13l_telemetry = true;
    int blaster13l_damage_pct = 115;
    bool fire = true, bloom = true, rapid_heat = true, k2_hull = true, npc = true, npc_spread = true,
         npc_deflect = true, pause_weapon = true;
    bool log = true, vent = false, warn_sound = true, reckless_heavy = true, glance_all = false;
    bool all_ranged = true; // Optional v1 cfg flag, old peers ignore it
    int brace_pct = 75, alt_heat_pct = 150, primary_family = 0, bolt_speed_pct = 190, npc_bolt_speed_pct = 100,
        assist_u = 0;
    int burst_cap = 3, burst_cap_in = 0, echo_ms = 2000, hud = 1, vent_vk = 78, group_ms = 300, group_max_ms = 1000;
    int npc_vent_at = 70, npc_vent_ms = 1600, npc_reckless_lock_ms = 2000;
    int vfx_echo_hit = 4024, vfx_echo_miss = 4032, vfx_block = 4023,
        vfx_vent = 4033; // visualeffects.2da row LABELS (FX01 AreaVfx)
    kja_heat::FamCfg fam[kja_heat::FamCount]{};
    kja_heat::NpcCfg npc_cfg{};
    // Incoming (NPC -> party) TEMPO family Heavy pace / exact bank, player saber-block presentation.
    double pace_in = 0.0;
    int bank_in = 0;
    bool player_saber_block = false;
};
inline Keys& k() {
    static Keys keys;
    return keys;
}
inline bool on() {
    return k().enabled;
}
inline int clampi(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}
// Integer key: empty or non-numeric keeps def (GetPrivateProfileIntW would return 0 for garbage and for negatives);
// clamped.
inline int ini_int(const wchar_t* s, const wchar_t* key, int def, int lo, int hi, const wchar_t* file) {
    wchar_t buf[32]{};
    GetPrivateProfileStringW(s, key, L"", buf, 32, file);
    if (!buf[0]) return def;
    wchar_t* end = nullptr;
    const long v = wcstol(buf, &end, 10);
    if (end == buf) return def;
    return clampi(v < -1000000 ? -1000000 : v > 1000000 ? 1000000 : int(v), lo, hi);
}
// Decimal key: empty, garbage, NaN or out of [lo, hi] keeps def.
inline double ini_dec(const wchar_t* s, const wchar_t* key, double def, double lo, double hi, const wchar_t* file) {
    wchar_t buf[48]{};
    GetPrivateProfileStringW(s, key, L"", buf, 48, file);
    if (!buf[0]) return def;
    wchar_t* end = nullptr;
    const double v = wcstod(buf, &end);
    if (end == buf || !(v >= lo) || !(v <= hi)) return def;
    return v;
}
inline kja_heat::FamCfg read_family(uint32_t fam, const wchar_t* section, const Keys& K, const wchar_t* file) {
    kja_heat::FamCfg c = kja_heat::default_family(fam);
    c.heat_per_shot_x100 =
        int32_t(ini_dec(section, L"heat_per_shot", c.heat_per_shot_x100 * .01, 0.0, 100.0, file) * 100.0 + .5);
    c.cool_delay_ms = ini_int(section, L"cool_delay_ms", c.cool_delay_ms, 0, 5000, file);
    c.cool_per_s_x100 =
        int32_t(ini_dec(section, L"cool_per_s", c.cool_per_s_x100 * .01, 0.1, 1000.0, file) * 100.0 + .5);
    c.overheat_x100 = ini_int(section, L"overheat", c.overheat_x100 / 100, 10, 100, file) * 100;
    c.resume_x100 = ini_int(section, L"resume", c.resume_x100 / 100, 0, 100, file) * 100;
    if (c.resume_x100 > c.overheat_x100) c.resume_x100 = c.overheat_x100;
    c.lockout_ms = ini_int(section, L"lockout_ms", c.lockout_ms, 0, 10000, file);
    c.stretch_from_x100 = ini_int(section, L"stretch_from", c.stretch_from_x100 / 100, 0, 99, file) * 100;
    c.stretch_pct = ini_int(section, L"stretch_pct", c.stretch_pct, 0, 300, file);
    c.spread_min_cdeg = ini_int(section, L"spread_min_cdeg", c.spread_min_cdeg, 0, 1000, file);
    c.spread_max_cdeg = ini_int(section, L"spread_max_cdeg", c.spread_max_cdeg, 0, 1000, file);
    if (c.spread_max_cdeg < c.spread_min_cdeg) c.spread_max_cdeg = c.spread_min_cdeg;
    c.spread_exp_x100 = int32_t(ini_dec(section, L"spread_exp", c.spread_exp_x100 * .01, 0.25, 6.0, file) * 100.0 + .5);
    // [kja] levers shared by both families
    c.alt_pct = K.alt_heat_pct;
    c.brace_pct = K.brace_pct;
    c.bolt_speed_pct = K.bolt_speed_pct;
    return c;
}
inline void configure(const wchar_t* ini, const wchar_t* blasters, void (*log)(const char*, ...)) {
    Keys K;
    K.blaster13l_balance = GetPrivateProfileIntW(L"kja", L"blaster13l_balance", 1, ini) != 0;
    K.blaster13l_telemetry = GetPrivateProfileIntW(L"kja", L"blaster13l_telemetry", 1, ini) != 0;
    K.blaster13l_damage_pct = ini_int(L"kja", L"blaster13l_damage_pct", 115, 100, 120, ini);
    if (log)
        log("BLASTER13L config balance=%d damage_pct=%d saber_damage_pct=100 telemetry_all_ranged=%d heat_unchanged=1 native_roll=1",
            int(K.blaster13l_balance), K.blaster13l_damage_pct, int(K.blaster13l_telemetry));
    K.enabled = GetPrivateProfileIntW(L"kja", L"heat01", 0, ini) != 0;
    K.fire = GetPrivateProfileIntW(L"kja", L"heat01_fire", 1, ini) != 0;
    K.all_ranged = GetPrivateProfileIntW(L"kja", L"heat02_all_ranged", 1, ini) != 0;
    if (log)
        log("HEAT02 bridge config all_ranged=%d wire=v1 pistol=8 rifle=6 sniper=25 power_full=35 rapid=legacy",
            int(K.all_ranged));
    K.bloom = GetPrivateProfileIntW(L"kja", L"heat01_bloom", 1, ini) != 0;
    K.brace_pct = ini_int(L"kja", L"heat01_brace_pct", 75, 10, 100, ini);
    K.alt_heat_pct = ini_int(L"kja", L"heat01_alt_heat_pct", 150, 0, 400, ini);
    K.rapid_heat = GetPrivateProfileIntW(L"kja", L"heat01_rapid_heat", 1, ini) != 0;
    K.primary_family = ini_int(L"kja", L"heat01_primary_family", 0, -1, 3, ini);
    K.bolt_speed_pct = ini_int(L"kja", L"heat01_bolt_speed_pct", 190, 50, 400, ini);
    K.npc_bolt_speed_pct = ini_int(L"kja", L"heat01_npc_bolt_speed_pct", 100, 50, 400, ini);
    K.k2_hull = GetPrivateProfileIntW(L"kja", L"heat01_k2_hull", 1, ini) != 0;
    K.assist_u = ini_int(L"kja", L"heat01_assist_u", 0, 0, 24, ini);
    K.burst_cap = ini_int(L"kja", L"heat01_burst_cap", 3, 1, 4, ini);
    K.burst_cap_in = ini_int(L"kja", L"heat01_burst_cap_in", 0, 0, 4, ini);
    K.pace_in =
        ini_dec(L"kja", L"heat01_pace_in", 0.0, 0.0, 10.0, ini);  // 0 = DAMAGE01 lethality_pace_in (or combat_pace)
    K.bank_in = ini_int(L"kja", L"heat01_bank_in", 0, 0, 4, ini); // 0 = tempo_burst rule (burst_cap_in / burst_in)
    K.player_saber_block = GetPrivateProfileIntW(L"kja", L"heat01_player_saber_block", 0, ini) != 0;
    K.echo_ms = ini_int(L"kja", L"heat01_echo_ms", 2000, 0, 10000, ini);
    K.group_ms = ini_int(L"kja", L"heat01_group_ms", 300, 0, 2000, ini); // 0 = per-bolt TEMPO01 charging
    K.group_max_ms = ini_int(L"kja", L"heat01_group_max_ms", 1000, 100, 5000, ini);
    {
        wchar_t buf[64]{};
        GetPrivateProfileStringW(L"kja", L"heat01_glance_families", L"heavy,repeater", buf, 64, ini);
        K.glance_all = !_wcsicmp(buf, L"all");
    }
    K.npc = GetPrivateProfileIntW(L"kja", L"heat01_npc", 1, ini) != 0;
    K.npc_vent_at = ini_int(L"kja", L"heat01_npc_vent_at", 70, 10, 100, ini);
    K.npc_vent_ms = ini_int(L"kja", L"heat01_npc_vent_ms", 1600, 100, 10000, ini);
    K.npc_reckless_lock_ms = ini_int(L"kja", L"heat01_npc_reckless_lock_ms", 2000, 100, 10000, ini);
    K.npc_spread = GetPrivateProfileIntW(L"kja", L"heat01_npc_spread", 1, ini) != 0;
    K.npc_deflect = GetPrivateProfileIntW(L"kja", L"heat01_npc_deflect", 1, ini) != 0;
    K.hud = ini_int(L"kja", L"heat01_hud", 1, 0, 2, ini);
    K.warn_sound = GetPrivateProfileIntW(L"kja", L"heat01_warn_sound", 1, ini) != 0;
    K.vent = GetPrivateProfileIntW(L"kja", L"heat01_vent", 0, ini) != 0;
    K.vent_vk = ini_int(L"kja", L"heat01_vent_vk", 78, 1, 254, ini);
    K.pause_weapon = GetPrivateProfileIntW(L"kja", L"heat01_pause_weapon", 1, ini) != 0;
    K.log = GetPrivateProfileIntW(L"kja", L"heat01_log", 1, ini) != 0;
    K.vfx_echo_hit = ini_int(L"kja", L"heat01_vfx_echo_hit", 4024, 0, 99999, ini);
    K.vfx_echo_miss = ini_int(L"kja", L"heat01_vfx_echo_miss", 4032, 0, 99999, ini);
    K.vfx_block = ini_int(L"kja", L"heat01_vfx_block", 4023, 0, 99999, ini);
    K.vfx_vent = ini_int(L"kja", L"heat01_vfx_vent", 4033, 0, 99999, ini);
    const wchar_t* file = blasters && blasters[0] ? blasters : ini;
    K.fam[kja_heat::FamHeavy] = read_family(kja_heat::FamHeavy, L"heat.heavy", K, file);
    K.fam[kja_heat::FamRepeater] = read_family(kja_heat::FamRepeater, L"heat.repeater", K, file);
    kja_heat::NpcCfg n = kja_heat::default_npc();
    n.vent_at_x100 = ini_int(L"heat.npc", L"vent_at", K.npc_vent_at, 10, 100, file) * 100;
    n.vent_ms = ini_int(L"heat.npc", L"vent_ms", K.npc_vent_ms, 100, 10000, file);
    n.reckless_lock_ms = ini_int(L"heat.npc", L"reckless_lock_ms", K.npc_reckless_lock_ms, 100, 10000, file);
    n.reckless_resume_x100 = ini_int(L"heat.npc", L"reckless_resume", 30, 0, 100, file) * 100;
    n.burst_shots = ini_int(L"heat.npc", L"burst_shots", 10, 1, 60, file);
    n.burst_gap_ms = ini_int(L"heat.npc", L"burst_gap_ms", 400, 0, 5000, file);
    n.spread_min_base_cdeg = ini_int(L"heat.npc", L"spread_min_base_cdeg", 25, 0, 1000, file);
    n.spread_min_per_aim_cdeg = ini_int(L"heat.npc", L"spread_min_per_aim_cdeg", 20, 0, 200, file);
    n.spread_max_cdeg = ini_int(L"heat.npc", L"spread_max_cdeg", 180, 0, 1000, file);
    n.bolt_speed_pct = K.npc_bolt_speed_pct;
    n.gap_stretch_pct = ini_int(L"heat.npc", L"gap_stretch_pct", 50, 0, 300, file);
    K.reckless_heavy = GetPrivateProfileIntW(L"heat.npc", L"reckless_heavy_brain", 1, file) != 0;
    K.npc_cfg = n;
    k() = K;
    if (log) {
        const auto& h = K.fam[kja_heat::FamHeavy];
        const auto& r = K.fam[kja_heat::FamRepeater];
        log("HEAT01 configured heat01=%d fire=%d bloom=%d brace=%d alt_heat=%d rapid_heat=%d primary_family=%d bolt_speed=%d npc_bolt_speed=%d "
            "k2_hull=%d assist_u=%d burst_cap=%d/%d group_ms=%d/%d echo_ms=%d glance=%s npc=%d npc_spread=%d npc_deflect=%d hud=%d warn=%d vent=%d vent_vk=%d "
            "pause_weapon=%d log=%d",
            int(K.enabled), int(K.fire), int(K.bloom), K.brace_pct, K.alt_heat_pct, int(K.rapid_heat), K.primary_family,
            K.bolt_speed_pct, K.npc_bolt_speed_pct, int(K.k2_hull), K.assist_u, K.burst_cap, K.burst_cap_in, K.group_ms,
            K.group_max_ms, K.echo_ms, K.glance_all ? "all" : "heavy,repeater", int(K.npc), int(K.npc_spread),
            int(K.npc_deflect), K.hud, int(K.warn_sound), int(K.vent), K.vent_vk, int(K.pause_weapon), int(K.log));
        log("HEAT01 families heavy=%.2f/%dms/%.0fps/lock%d/resume%d/s%d-%d repeater=%.2f/%dms/%.0fps/lock%d/resume%d/s%d-%d npc vent_at=%d vent_ms=%d "
            "reckless_lock=%d burst=%d/%dms reckless_heavy=%d",
            h.heat_per_shot_x100 * .01, h.cool_delay_ms, h.cool_per_s_x100 * .01, h.lockout_ms, h.resume_x100 / 100,
            h.spread_min_cdeg, h.spread_max_cdeg, r.heat_per_shot_x100 * .01, r.cool_delay_ms, r.cool_per_s_x100 * .01,
            r.lockout_ms, r.resume_x100 / 100, r.spread_min_cdeg, r.spread_max_cdeg, n.vent_at_x100 / 100, n.vent_ms,
            n.reckless_lock_ms, n.burst_shots, n.burst_gap_ms, int(K.reckless_heavy));
        log("DEFLECT02 hotfix heat01_pace_in=%.2f heat01_bank_in=%d heat01_player_saber_block=%d (0 = v017; NPC heavy/repeater -> party only)",
            K.pace_in, K.bank_in, int(K.player_saber_block));
    }
}
// The cfg block the bridge publishes.
inline kja_heat::Cfg build_cfg(const Keys& K, uint32_t rapid_tier, uint32_t player_family, uint32_t vent_presses,
                               uint32_t host_epoch, uint64_t qpc) {
    kja_heat::Cfg c{};
    c.qpc = qpc;
    c.host_epoch = host_epoch;
    c.player_rapid_tier = rapid_tier;
    c.player_family = player_family;
    c.vent_presses = vent_presses;
    c.echo_ms = uint32_t(K.echo_ms);
    c.hud_mode = uint32_t(K.hud);
    c.assist_u = K.assist_u;
    if (!K.enabled) return c;
    using namespace kja_heat;
    c.flags = F_ENABLED | (K.fire ? F_FIRE : 0u) | (K.bloom ? F_BLOOM : 0u) | (K.rapid_heat ? F_RAPID_HEAT : 0u) |
              (K.k2_hull ? F_K2_HULL : 0u) | (K.npc ? F_NPC : 0u) | (K.npc_spread ? F_NPC_SPREAD : 0u) |
              (K.npc_deflect ? F_NPC_DEFLECT : 0u) | (K.pause_weapon ? F_PAUSE_WEAPON : 0u) | (K.log ? F_LOG : 0u) |
              (K.vent ? F_VENT : 0u) | (K.warn_sound ? F_WARN_SOUND : 0u) | (K.reckless_heavy ? F_RECKLESS_HEAVY : 0u) |
              (K.hud > 0 ? F_HUD : 0u);
    if (K.all_ranged) c.flags |= kja_heat02::AllRanged;
    for (uint32_t f = 0; f < FamCount; ++f) c.fam[f] = K.fam[f];
    c.npc = K.npc_cfg;
    return c;
}
}
// Pure helpers of the incoming heavy-fire rebalance. Bridge only: the protocol header (and with it the JA game DLL) is
// unchanged.
namespace kja_heat {
// Exact incoming Heavy bank (1..4). Unlike tempo_burst (which can only RAISE the DAMAGE01 burst_in), it may lower it:
// intense burst_in 2 + heat01_bank_in 1 = one banked roll per heavy attacker.
inline uint32_t tempo_bank_in(bool on_, bool heat_family, bool incoming, uint32_t prior, int bank_in) {
    if (!on_ || !heat_family || !incoming || bank_in <= 0) return prior;
    return bank_in > 4 ? 4u : uint32_t(bank_in);
}
// Incoming Heavy TEMPO pace (attacks per K2 round): pace_in replaces DAMAGE01 lethality_pace_in for this family only
// (combat_pace_heavy would also slow the player's own repeater). 1.25 = one roll per 2.4 s per heavy at 1 attack/round.
inline float tempo_pace_in(bool on_, bool heat_family, bool incoming, float prior, double pace_in) {
    return on_ && heat_family && incoming && pace_in > 0.0 ? float(pace_in) : prior;
}
// K2's own Deflect needs an equipped lightsaber: single, double-bladed or short (KJA_W_SABER/STAFF/SHORT).
inline bool lightsaber_class(uint32_t c) {
    return c == KJA_W_SABER || c == KJA_W_STAFF || c == KJA_W_SHORT;
}
// heat01_player_saber_block: an incoming over-budget heat-family bolt at the player presents as a saber block (P_BLOCK)
// when the player's published loadout holds a lightsaber in either hand. The verdict flags (kja_tempo::defend) are
// untouched.
inline bool player_saber_block(bool key, bool incoming, uint32_t target, uint32_t player, const kja_loadout& gear) {
    return key && incoming && target == player && gear.player_id == player && kja_valid_loadout(&gear) &&
           (lightsaber_class(gear.right.weapon_class) || lightsaber_class(gear.left.weapon_class));
}
}
