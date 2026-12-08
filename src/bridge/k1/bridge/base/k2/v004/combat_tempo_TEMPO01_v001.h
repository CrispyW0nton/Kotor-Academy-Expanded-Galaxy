#pragma once
// Pure policy: no Windows, no native calls, offline-testable.
//
// Rule: every hit keeps K2's own d20 and damage, but the NUMBER of rolls follows K2's rounds, scaled by a pace.
// - Each attacker (player, party member, JA-driven NPC) owns a token bucket of capacity A = K2 attacks per round.
// - It refills A * pace tokens per 3 s round, on UNPAUSED time only (the caller passes paused frames as paused).
// - A contact that finds a token rolls exactly as before. A contact without one is NOT rolled and NOT damaged; it is
//   presented as defended (verdict = MISS with natural 0 and VF_TEMPO, so the existing JA CB02/ENEMY01 MISS
//   presentation and the K2 FX01 parry/dodge play it; nothing is lost silently).
// - pace = combat_pace * combat_pace_<family>; a pace <= 0 exempts the family.
// - A (tempo_src=fallback): 1 + one off-hand attack for dual wield or a double weapon. K2's own count 0x005905f0
//   (Flurry/Rapid Shot/Juyo/Force Speed) needs a qualification run first (FINDINGS 6) and is NOT called here.
#include "../../protocol/kja_combat_CB01_v001.h"
#include <cstdint>
#include <cstdio>
namespace kja_tempo {
enum Family : uint8_t { FamNone = 0, Baton, Blade, TwoHand, Saber, Staff, Unarmed, Blaster, Heavy, FamCount };
inline const char* family_name(unsigned f) {
    static const char* n[FamCount] = {"none",  "baton",   "blade",   "twohand", "saber",
                                      "staff", "unarmed", "blaster", "heavy"};
    return f < FamCount ? n[f] : "none";
}
constexpr uint32_t BASE_STUN_BATON =
    1;                             // baseitems.2da row 1 Stun_Baton, the only weaponwield-1 row [C torch FINDINGS 2]
constexpr uint8_t VF_TEMPO = 0x40; // kja_cb_verdict.flags bit: rate-defended presentation, never a d20 roll
static_assert((VF_TEMPO & (KJA_CB_VF_BLADE_DEFENDER | KJA_CB_VF_KILLED | KJA_CB_VF_K2_PARRY | KJA_CB_VF_K2_DODGE |
                           KJA_CB_VF_INCOMING)) == 0,
              "TEMPO01 flag must not alias a CB02 verdict flag");
// Family of ONE contact: the weapon class of the hand that made it, the hand's base item (Stun_Baton -> baton), the
// contact kind for empty hands (fists/kicks -> unarmed, untagged bolts -> blaster). Grenades/unknown: not bucketed.
inline Family family(uint32_t weapon_class, uint32_t base_item, uint32_t kind, bool kick) {
    if (kick) return Unarmed;
    switch (weapon_class) {
        case KJA_W_SABER:
        case KJA_W_SHORT: return Saber;
        case KJA_W_STAFF: return Staff;
        case KJA_W_MELEE: return base_item == BASE_STUN_BATON ? Baton : Blade;
        case KJA_W_BATON_PENDING: return Baton;
        case KJA_W_MELEE_STAFF: return TwoHand;
        case KJA_W_PISTOL:
        case KJA_W_RIFLE:
        case KJA_W_SNIPER: return Blaster;
        case KJA_W_REPEATER:
        case KJA_W_HEAVY: return Heavy;
        case KJA_W_NONE: return kind == KJA_CB_BLASTER ? Blaster : kind == KJA_CB_MELEE ? Unarmed : FamNone;
        default: return FamNone;
    }
}
// [I] K2 grants an off-hand attack to a second weapon and to double weapons: the double-bladed saber (class STAFF) and
// the wield-3 rows 6 Double_Bladed_Sword / 7 Vibro_Double_Blade (quarterstaff, warblade, pike are two-handed single
// weapons). Baseitems rows [C research/equipment_design_v001/batons/baseitems_override.csv].
inline bool double_weapon(const kja_equipped_weapon& w) {
    return w.weapon_class == KJA_W_STAFF ||
           (w.weapon_class == KJA_W_MELEE_STAFF && (w.base_item == 6 || w.base_item == 7));
}
inline bool saberforms_juyo = true; // [kja] saberforms_rounds, native 005905f0 Juyo +1
inline uint32_t attacks_fallback(const kja_loadout& l) {
    const bool off = l.right.weapon_class != KJA_W_NONE && l.left.weapon_class != KJA_W_NONE &&
                     l.left.weapon_class != KJA_W_GRENADE && l.left.weapon_class != KJA_W_UNKNOWN;
    // Native 005905f0 adds exactly one attack for Juyo with a native-eligible saber. Transport that round-count term
    // into TEMPO01; never add damage or duplicate a d20 modifier.
    const unsigned juyo = saberforms_juyo && kja_form_valid(&l) && kja_active_form(&l) == 264 &&
                                  (kja_form_read_flags(&l) & KJA_FORM_SABER_ELIGIBLE)
                              ? 1u
                              : 0u;
    return 1u + ((off || double_weapon(l.right)) ? 1u : 0u) + juyo;
}
struct Config {
    bool enabled = false; // [kja] combat_tempo
    bool log = true;      // [kja] tempo_log: tempo= field on combat: lines + combat: tempo-defended lines
    bool feedback = true; // [kja] tempo_feedback: K2 FX01 MISS presentation (+ native "miss" text for bolts)
    float pace = 1.5f;    // [kja] combat_pace: attacks per K2 round multiplier (1.0 = KOTOR rate)
    float family_pace[FamCount] = {0.f, 1.f, 1.f, 1.f, 1.f,
                                   1.f, 1.f, 1.f, 1.f}; // [kja] combat_pace_<family>; <=0 exempt
    uint32_t round_ms = 3000;                           // K2 round [C MATCHUPS_design_v001.md:208]
    uint32_t max_step_ms = 250;                         // one frame never refills more than this (hitch/load guard)
    float effective(unsigned f) const { return f > FamNone && f < FamCount ? pace * family_pace[f] : 0.f; }
};
struct Charge {
    bool bucketed = false, granted = true;
    uint8_t family = FamNone;
    uint32_t capacity = 0, next_ms = 0;
    float tokens = 0.f, pace = 0.f; // tokens left after this contact
};
struct Bucket {
    uint32_t attacker = 0;
    uint32_t capacity = 0;
    double tokens = 0, clock = 0;
    uint64_t used = 0;
    bool live = false;
};
struct Tempo {
    static constexpr unsigned Slots = 32;
    Config cfg;
    Bucket slots[Slots];
    double clock_ms = 0; // unpaused milliseconds since the first frame
    uint64_t last_qpc = 0, stamp = 0;
    uint32_t area = KJA_ITEM_NONE;
    bool paused = false; // set by the bridge each frame (host.paused||host.gui)
    uint32_t granted = 0, defended = 0, exempt = 0, resets = 0;
    bool active() const { return cfg.enabled; }
    void reset() {
        for (auto& b : slots) b = {};
    }
    // Advance the unpaused clock. Returns true when a new area discarded every bucket (all attackers start full).
    bool advance(uint64_t qpc, uint64_t freq, bool is_paused, uint32_t area_id) {
        if (last_qpc && freq && qpc > last_qpc && !is_paused) {
            double step = double(qpc - last_qpc) * 1000.0 / double(freq);
            if (step > double(cfg.max_step_ms)) step = double(cfg.max_step_ms);
            clock_ms += step;
        }
        last_qpc = qpc;
        if (area_id != KJA_ITEM_NONE && area_id != area) {
            const bool had = area != KJA_ITEM_NONE;
            area = area_id;
            reset();
            if (had) ++resets;
            return had;
        }
        return false;
    }
    // A new attacker starts with a full bucket (the first swing of a fight is always rolled). Full table: the least
    // recently charged attacker is forgotten.
    Bucket& find(uint32_t attacker, uint32_t capacity) {
        for (auto& b : slots)
            if (b.live && b.attacker == attacker) return b;
        Bucket* pick = nullptr;
        for (auto& b : slots) {
            if (!b.live) {
                pick = &b;
                break;
            }
            if (!pick || b.used < pick->used) pick = &b;
        }
        *pick = {};
        pick->attacker = attacker;
        pick->capacity = capacity;
        pick->tokens = capacity;
        pick->clock = clock_ms;
        pick->live = true;
        return *pick;
    }
    // One contact by attacker with the given family and K2 attacks per round. base_pace > 0 replaces combat_pace for
    // this contact (the family multiplier and its <= 0 exemption stay); Burst (1..4) multiplies the bucket CAPACITY
    // only (a combo or a burst can spend banked tokens back to back); the refill rate stays attacks x pace per round,
    // so the long-run roll rate is unchanged.
    Charge charge(uint32_t attacker, unsigned fam, uint32_t attacks, float base_pace = 0.f, uint32_t burst = 1) {
        Charge c{};
        c.family = uint8_t(fam < FamCount ? fam : FamNone);
        const float pace = base_pace > 0.f
                               ? (c.family > FamNone && c.family < FamCount && cfg.family_pace[c.family] > 0.f
                                      ? base_pace * cfg.family_pace[c.family]
                                      : 0.f)
                               : cfg.effective(c.family);
        if (!cfg.enabled || pace <= 0.f) {
            if (cfg.enabled) ++exempt;
            return c;
        }
        if (attacks < 1) attacks = 1;
        if (attacks > 8) attacks = 8;
        if (burst < 1) burst = 1;
        if (burst > 4) burst = 4;
        uint32_t cap = attacks * burst;
        if (cap > 8) cap = 8;
        Bucket& b = find(attacker, cap);
        if (b.capacity != cap) {
            if (b.tokens > cap) b.tokens = cap;
            b.capacity = cap;
        }                                                                          // loadout change mid-fight
        const double rate = double(attacks) * double(pace) / double(cfg.round_ms); // tokens per unpaused ms
        b.tokens += (clock_ms - b.clock) * rate;
        if (b.tokens > b.capacity) b.tokens = b.capacity;
        b.clock = clock_ms;
        b.used = ++stamp;
        c.bucketed = true;
        c.capacity = b.capacity;
        c.pace = pace;
        if (b.tokens >= 1.0 - 1e-6) {
            b.tokens -= 1.0;
            if (b.tokens < 0) b.tokens = 0;
            c.granted = true;
            ++granted;
        } else {
            c.granted = false;
            ++defended;
            c.next_ms = uint32_t((1.0 - b.tokens) / rate + 0.999);
        }
        c.tokens = float(b.tokens);
        return c;
    }
};
// The no-token verdict: ROLLED + MISS + natural 0 + VF_TEMPO. Old and new JA builds present a K2 MISS as defended (CB02
// parry/bounce/glance, ENEMY01 plan_out/plan_in parry/bounce/glance); natural 0 marks that no die was rolled.
inline void defend(kja_cb_verdict& v, uint32_t target_flags, int target_hp) {
    v.status = KJA_CB_VS_ROLLED;
    v.result = KJA_CB_MISS;
    v.natural = 0;
    v.bonus = 0;
    v.defense = 0;
    v.damage = 0;
    v.target_hp = int16_t(target_hp < -32768 ? -32768 : target_hp > 32767 ? 32767 : target_hp);
    v.flags = uint8_t(((target_flags & KJA_CB_SABER_DEFENDER) ? KJA_CB_VF_BLADE_DEFENDER : 0) | VF_TEMPO);
}
inline bool tempo_verdict(const kja_cb_verdict& v) {
    return (v.flags & VF_TEMPO) != 0 && v.natural == 0;
}
inline int target_hp(const kja_cb_k2& s, uint32_t id) {
    if (id == s.player_id) return s.player_hp;
    for (uint32_t i = 0; i < s.entity_count && i < KJA_CB_ENTITIES; ++i)
        if (s.entities[i].object_id == id) return s.entities[i].hp;
    return 0;
}
// Log field appended to combat: lines (grader: with combat_tempo=1 every combat: line carries tempo=). Empty when
// TEMPO01 is off or tempo_log=0, so the c009 lines stay byte-identical by default.
inline const char* describe(const Config& cfg, const Charge& c, char* out, size_t n) {
    if (!n) return out;
    if (!cfg.enabled || !cfg.log)
        out[0] = 0;
    else if (!c.bucketed)
        snprintf(out, n, " tempo=exempt family=%s", family_name(c.family));
    else
        snprintf(out, n, " tempo=%.2f/%u family=%s pace=%.2f next_ms=%u src=fallback", double(c.tokens), c.capacity,
                 family_name(c.family), double(c.pace), c.granted ? 0u : c.next_ms);
    return out;
}
}
