#pragma once
// Bridge game thread only (called from kja_cb_native::Runtime::tick). No new native function is called: it reuses
// kja_equip::read (EQUIP01), kja_fb::Runtime::play (FX01) and kja_blaster_native::miss_text (BLASTER01), each already
// SEH-guarded and live-qualified. K2's own attack count 0x005905f0 stays unqualified (tempo_src=fallback).
#include "combat_tempo_TEMPO01_v001.h"
#include "blasterfeel01_tunables_v001.h"
#include "combat_feedback_FX01_v001.h"
#include "lethality_DAMAGE01_v001.h" // Incoming pace
#include "heat_keys_HEAT01_v001.h"   // Heat-family bucket capacity (heat01_burst_cap)
#include <cwchar>
namespace kja_tempo_native {
inline bool (*droidgear53_mode)(uint32_t, unsigned, bool) = nullptr;
// Decimal INI value; empty, garbage, NaN, negative or > 10 keeps the default.
inline float pace_key(const wchar_t* key, float def, const wchar_t* ini) {
    wchar_t buf[32]{};
    GetPrivateProfileStringW(L"kja", key, L"", buf, 32, ini);
    if (!buf[0]) return def;
    wchar_t* end = nullptr;
    const double v = wcstod(buf, &end);
    if (end == buf || !(v >= 0.0) || v > 10.0) return def;
    return float(v);
}
inline void configure(kja_tempo::Tempo& t, const wchar_t* ini, void (*log)(const char*, ...)) {
    auto& c = t.cfg;
    kja_tempo::saberforms_juyo = GetPrivateProfileIntW(L"kja", L"saberforms_rounds", 1, ini) != 0;
    if (log)
        log("SABERFORMS01 rounds enabled=%d Juyo_extra=1 source=005905f0 transport=TEMPO01",
            int(kja_tempo::saberforms_juyo));
    c.enabled = GetPrivateProfileIntW(L"kja", L"combat_tempo", 0, ini) != 0;
    c.log = GetPrivateProfileIntW(L"kja", L"tempo_log", 1, ini) != 0;
    c.feedback = GetPrivateProfileIntW(L"kja", L"tempo_feedback", 1, ini) != 0;
    c.pace = pace_key(L"combat_pace", 1.5f, ini);
    static const wchar_t* keys[kja_tempo::FamCount] = {nullptr,
                                                       L"combat_pace_baton",
                                                       L"combat_pace_blade",
                                                       L"combat_pace_twohand",
                                                       L"combat_pace_saber",
                                                       L"combat_pace_staff",
                                                       L"combat_pace_unarmed",
                                                       L"combat_pace_blaster",
                                                       L"combat_pace_heavy"};
    for (unsigned f = 1; f < kja_tempo::FamCount; ++f) c.family_pace[f] = pace_key(keys[f], 1.f, ini);
    if (log)
        log("TEMPO01 configured combat_tempo=%d pace=%.2f baton=%.2f blade=%.2f twohand=%.2f saber=%.2f staff=%.2f "
            "unarmed=%.2f blaster=%.2f heavy=%.2f round_ms=%u log=%d feedback=%d src=fallback",
            int(c.enabled), double(c.pace), double(c.family_pace[1]), double(c.family_pace[2]),
            double(c.family_pace[3]), double(c.family_pace[4]), double(c.family_pace[5]), double(c.family_pace[6]),
            double(c.family_pace[7]), double(c.family_pace[8]), c.round_ms, int(c.log), int(c.feedback));
}
// The attacker's equipped pair: the player's from the published loadout, anyone else's read natively (SEH).
inline bool loadout(uint32_t id, const kja_cb_k2& s, const kja_loadout& gear, kja_loadout& out) {
    if (id == s.player_id && gear.player_id == id && kja_valid_loadout(&gear)) {
        out = gear;
        return true;
    }
    __try {
        const uintptr_t srv = kja_cb_native::server();
        const uintptr_t c = srv ? kja_cb_native::creature(srv, id) : 0;
        return c && kja_equip::read(c, id, out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// One valid contact about to be rolled. Reflected bolts are K2 Deflect (no attack of the deflector's round): exempt.
// And [kja] lethality_burst_in as the bucket capacity multiplier.
inline kja_tempo::Charge charge(kja_tempo::Tempo& t, const kja_cb_event& e, const kja_cb::DamageRequest& r,
                                const kja_cb_k2& s, const kja_loadout& gear, bool kick, bool incoming = false) {
    if (!t.cfg.enabled || r.source != KJA_ITEM_NONE) return kja_tempo::Charge{};
    kja_loadout l{};
    const bool have = loadout(r.attacker, s, gear, l);
    const auto& w = r.hand == 1 ? l.left : l.right;
    const auto fam = kja_tempo::family(kick ? KJA_W_NONE : e.weapon_class, have && !kick ? w.base_item : KJA_BASE_NONE,
                                       r.kind, kick);
    // Incoming Heavy contacts take [kja] heat01_pace_in and the exact bank heat01_bank_in.
    const bool heat_heavy = fam == kja_tempo::Heavy;
    const auto& HK = kja_heat_keys::k();
    const auto* feel = kja_blastfeel01::mode(r.ranged_family);
    const bool starter = have && !incoming && r.attacker == s.player_id && r.kind == KJA_CB_BLASTER &&
                         fam == kja_tempo::Blaster && kja_blastfeel01::starter_row(w.base_item) && feel;
    const float normal_pace = kja_lethality::pace(0.f, kja_lethality::cfg, incoming);
    const float base_pace = starter && kja_heat_keys::k().blaster13l_balance
                                ? std::max(std::max(normal_pace, t.cfg.pace), float(feel->rolls_per_round))
                                : normal_pace;
    const unsigned attacks = have ? kja_tempo::attacks_fallback(l) : 1u;
    const bool extra = incoming && have && r.kind == KJA_CB_BLASTER && r.ranged_family == kja_blaster::Rapid &&
                       (w.weapon_class == KJA_W_PISTOL || w.weapon_class == KJA_W_RIFLE) && droidgear53_mode &&
                       droidgear53_mode(r.attacker, kja_blaster::Rapid, false);
    return t.charge(
        r.attacker, fam, attacks + unsigned(extra),
        kja_heat::tempo_pace_in(kja_heat_keys::on(), heat_heavy, incoming, base_pace, HK.pace_in),
        // Repeater/heavy (TEMPO family Heavy) bank heat01_burst_cap rolls (outgoing; heat01_burst_cap_in incoming, 0 =
        // DAMAGE01 burst_in); the refill stays attacks x pace per round, so the long-run roll rate is unchanged.
        // heat01=0: DAMAGE01 burst exactly.
        kja_heat::tempo_bank_in(kja_heat_keys::on(), heat_heavy, incoming,
                                kja_heat::tempo_burst(kja_heat_keys::on(), heat_heavy, incoming,
                                                      kja_lethality::burst(kja_lethality::cfg, incoming),
                                                      uint32_t(HK.burst_cap), uint32_t(HK.burst_cap_in)),
                                HK.bank_in));
}
// Every frame, before contacts: unpaused clock; a new area starts every attacker full (status line for the grader).
inline void frame(kja_tempo::Tempo& t, uint64_t qpc, uint64_t freq, uint32_t area, void (*log)(const char*, ...)) {
    const uint32_t old = t.area;
    if (t.advance(qpc, freq, t.paused, area) && t.cfg.enabled && log)
        log("TEMPO01 status area=%08x->%08x granted=%u defended=%u exempt=%u clock_ms=%.0f", old, area, t.granted,
            t.defended, t.exempt, t.clock_ms);
}
// The no-token contact is shown, never lost: K2 FX01 plays K2's own MISS (parry for a blade wielder, else dodge) on a
// K2-rendered defender; a bolt also gets K2's native "miss" text. Same contact fields as the rolled path.
inline void present(const kja_tempo::Tempo& t, const kja_cb::DamageRequest& r, const kja_cb_event& e,
                    const kja_cb_k2& s, const kja_loadout& gear, bool kick, bool posed) {
    if (!t.cfg.feedback) return;
    const auto& w = r.hand ? gear.left : gear.right;
    const uint32_t src = r.source == KJA_ITEM_NONE ? r.attacker : r.source;
    const uint32_t base =
        kick ? KJA_BASE_NONE
        : src == s.player_id
            ? w.base_item
            : (kja_cb_native::enemy.base_item ? kja_cb_native::enemy.base_item(src, r.hand) : KJA_BASE_NONE);
    kja_fb::Contact k{r.attacker,          r.target, r.hand,          r.kind, r.item_id, base,
                      e.target_generation, r.point,  int(KJA_CB_MISS)};
    k.posed = posed;
    k.audio_token = e.sequence;
    kja_fb::runtime.play(k, s.area_id);
    if (r.kind == KJA_CB_BLASTER) kja_blaster_native::miss_text(r.target, s.area_id);
}
}
