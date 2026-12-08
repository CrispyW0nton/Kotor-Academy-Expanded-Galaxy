#pragma once
// Pure parser for patches/kja_enemy_behaviour_ENEMYAI05_v002.ini and the selection that decides, for every non-humanoid
// candidate, which brain (or the existing ranged path) owns it. No Windows, no game headers. Read by the K2 bridge at
// configure; offline-tested by k2/v004/tests_ENEMYAI05_v002.cpp (selection replay over the three feature surveys: zero
// brawler/weequay/melee_* for any droid or creature, zero fallbacks, zero keep_k2).
//
// Root cause it fixes: kja_enemy_cfg::select_profile keys on the right-hand class only, so a weaponless Mining Droid Mk
// I (106DROID1/2: no weapon, belt Droid_Shield) failed the ranged-only mining_mk1 profile and fell to the humanoid
// catch-all [profile.brawler] (Weequay melee plan, JA Grenadier punch, 0 contacts). Here the selection keys on the
// appearance LABEL (and APPEAR01 family) first, then the live loadout (right hand class, creature weapons, belt and arm
// base items), and humanoid melee profiles are barred from non-humanoids. No non-humanoid is left on K2 combat AI by a
// shipped rule: unarmed device turrets get the stationary HEAVY brain, an armed non-humanoid without a ranged legacy
// profile takes [general] ranged_fallback (else the melee chassis); ranged non-humanoids carry their ranged brain
// (gunner/heavy/hover/turret) in the extension word so the AIDROID02 upgrades apply to them only; [general]
// regrant_backoff_ms; [overlay.venom]; lazy group scans (perf).
#include "kja_brain_ENEMYAI05_v002.h"
#include "kja_enemy_config_ENEMY01_v002.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace kja_eai05_cfg {
using kja_eai05::Params;
enum Right : unsigned { RIGHT_NONE = 0, RIGHT_MELEE = 1, RIGHT_RANGED = 2, RIGHT_ANY = 3 };
inline const char* right_name(unsigned r) {
    static const char* n[] = {"none", "melee", "ranged", "any"};
    return r <= 3 ? n[r] : "?";
}
inline unsigned right_of(uint32_t weapon_class) {
    if (weapon_class == KJA_W_NONE) return RIGHT_NONE;
    if (weapon_class >= KJA_W_PISTOL && weapon_class <= KJA_W_HEAVY) return RIGHT_RANGED;
    return RIGHT_MELEE;
}
constexpr uint32_t BaseNone = 0xffffffffu;
struct Facts {
    char label[128]{}, family[64]{}, tag[32]{};
    unsigned right = RIGHT_NONE;
    bool natural = false; // creature weapon slots 0x4000/0x8000/0x10000
    bool claw1 = false;   // slot 0x4000 holds an item (K2 rolls it; else unarmed dice, Q1 code read)
    uint32_t belt = BaseNone, arm[2]{BaseNone, BaseNone}; // baseitems rows (0x400 belt, 0x80/0x100 arms)
    int same_label_near = 0; // other snapshot creatures with this LABEL within 10 m (PACK fallback)
    // The armed hand. 12 surveyed templates (9 Peragus Mining Droid Mk I among them, diag/utc_dump_v001.json:
    // mininglaser in equip slot 0x20) carry their ranged weapon in the LEFT hand only. The JA shot already uses hand=1
    // when the right hand is empty and kja_enemy02::request rolls the left item, so they are gunners now.
    bool left_armed = false;
    uint32_t armed_class = 0; // armed_class = KJA_W_* of the hand that selects (right, else ranged left)
    // The capability verdict (kja_dm01::judge): -1 = gate off, 0 = no legal strike clip on the model or no melee route
    // (every attacking brain becomes STANDOFF), 1 = melee allowed.
    int melee_live = -1;
};
// Fill right/left_armed/armed_class from the live loadout classes (one place for the bridge and the tests).
inline void set_hands(Facts& f, uint32_t right_class, uint32_t left_class) {
    f.right = right_of(right_class);
    f.armed_class = right_class;
    f.left_armed = false;
    if (f.right == RIGHT_NONE && right_of(left_class) == RIGHT_RANGED) {
        f.right = RIGHT_RANGED;
        f.armed_class = left_class;
        f.left_armed = true;
    }
}
struct Rule {
    char label[400]{}, family[64]{}, tag[32]{};
    unsigned right = RIGHT_ANY;
    int natural = -1;
    uint32_t belt[4]{};
    int nbelt = 0;
    uint32_t arm[4]{};
    int narm = 0;
    int min_group = 0;
    int brain = -1;
    unsigned overlays = 0, overlays_if = 0;
    char variant[24]{};
    bool keep_k2 = false, stationary = false;
};
struct BrainSet { // [brain.<name>] or [brain.<name>.<variant>]; a negative/NaN value = inherit the class default
    char name[40]{};
    int brain = -1;
    int tell = -1, active = -1, rec_hit = -1, rec_whiff = -1, gap = -1, lock = -1, overload = -1, vent = -1;
    float reach = -1.f, arc = -1.f, walk = -1.f, run = -1.f, backstep = -1.f, turn = -1.f, vent_range = -1.f;
    bool reach_body = false, walk_body = false, run_body = false;
    int machine = -1, guard = -1;
};
struct Config {
    bool enabled = true, creatures = true, log_phases = true;
    float tell_scale = 1.f;
    unsigned contact_stagger_ms = 600, hold_max_ms = 4000, status_ms = 5000;
    unsigned regrant_backoff_ms = 1500; // Brain/ENEMYAI05 grants after a non-terminal release (design 6.8: >= 1.5 s)
    unsigned decide_budget = 12;        // Uncached selection decisions per K2 frame (perf; the rest wait one frame)
    char ranged_fallback[32] = "droid_blaster";
    char npc_type[KJA_NPC_TYPE_LEN] = "weequay";
    char nonhumanoid_labels[256] =
        "Droid_*,Lite_Droid_*,Unique_Droid_*,Turret_*,Creature_*,Malachor_Beast_*,Party_NPC_G0T0,Party_NPC_T3M3,Clan_Ordo_Basilisk*,Basilisk_Camp_*";
    char nonhumanoid_families[128] = "droid_*,creature_*";
    char humanoid_labels[160] =
        "Droid_NPC_hk50,Droid_NPC_hk51,Party_NPC_HK47*"; // humanoid rigs (P_HK47): keep the hk profile
    char barred_profiles[128] = "brawler,melee_blade,melee_staff,echani_duel";
    uint32_t shield_bases[4]{75, 46};
    int nshield = 2; // Droid_Shield (belt), Forearm_Bands (HK-51 energy shield bands)
    uint32_t device_bases[4]{76};
    int ndevice = 1; // Droid_Utility_Device (arms)
    uint16_t shield_effects[8]{107};
    int nshield_fx = 1; // K2 effect 107 = ForceShield (OnApplyForceShield 0x00594810)
    unsigned shield_overload_ms = 900, shield_vent_ms = 3000;
    float shield_vent_range_m = 3.5f;
    bool shield_read = true;
    uint16_t poison_effects[8]{35};
    int npoison_fx = 1;
    bool poison_read = true; // K2 internal effect 35 = poison (OnApplyPoison 0x0059fd20)
    kja_eai05::Clips clips{};
    Rule rules[80]{};
    int nrules = 0;
    BrainSet sets[24]{};
    int nsets = 0;
    uint32_t unknown_keys = 0, bad_values = 0;
    char diag[256]{};
};
inline void note(Config& c, const char* what, const char* key) {
    const size_t u = std::strlen(c.diag);
    if (u + std::strlen(what) + std::strlen(key) + 3 < sizeof(c.diag))
        std::snprintf(c.diag + u, sizeof(c.diag) - u, "%s%s; ", what, key);
}
inline bool copy(char* dst, size_t cap, const char* v) {
    if (std::strlen(v) >= cap) return false;
    std::strcpy(dst, v);
    return true;
}
inline bool any_glob(const char* patterns, const char* value) {
    if (!patterns || !*patterns || !value || !*value) return false;
    bool hit = false;
    kja_enemy_cfg::each(patterns, [&](const char* p) {
        if (kja_enemy_cfg::glob(p, value)) hit = true;
        return true;
    });
    return hit;
}
inline bool parse_rows(const char* v, uint32_t* out, int& n) {
    uint32_t t[4]{};
    int k = 0;
    if (!kja_enemy_cfg::each(v, [&](const char* s) {
            uint32_t x;
            if (k >= 4 || !kja_enemy_cfg::parse_u32(s, x)) return false;
            t[k++] = x;
            return true;
        }))
        return false;
    for (int i = 0; i < k; ++i) out[i] = t[i];
    n = k;
    return true;
}
// Class defaults (design 4.2 table); [P] knobs: the INI overrides them per brain and variant.
inline Params class_defaults(unsigned brain) {
    Params p;
    p.brain = brain;
    p.machine = kja_eai05::machine_brain(brain);
    switch (brain) {
        case kja_eai05::B_RAMMER: break; // 600/150/650/900, gap 2000, reach 1.4, arc 70, backstep 0.8, turn 90
        case kja_eai05::B_HOVER:
            p.tell_ms = 550;
            p.arc_deg = 90;
            p.backstep_m = 0;
            p.turn_dps = 150;
            p.strike_gap_ms = 2500;
            break;
        case kja_eai05::B_STALKER:
            p.tell_ms = 550;
            p.active_ms = 200;
            p.recover_hit_ms = 900;
            p.recover_whiff_ms = 900;
            p.strike_gap_ms = 2500;
            p.arc_deg = 70;
            p.backstep_m = 0;
            p.turn_dps = 240;
            p.machine = false;
            break;
        case kja_eai05::B_PACK:
            p.tell_ms = 500;
            p.active_ms = 150;
            p.recover_hit_ms = 650;
            p.recover_whiff_ms = 900;
            p.strike_gap_ms = 2200;
            p.arc_deg = 50;
            p.backstep_m = 0;
            p.turn_dps = 240;
            p.machine = false;
            break;
        case kja_eai05::B_SWARM:
            p.tell_ms = 450;
            p.active_ms = 150;
            p.recover_hit_ms = 650;
            p.recover_whiff_ms = 900;
            p.strike_gap_ms = 2500;
            p.arc_deg = 70;
            p.backstep_m = 0;
            p.turn_dps = 300;
            p.machine = false;
            break;
        case kja_eai05::B_BRUTE:
            p.tell_ms = 900;
            p.active_ms = 250;
            p.recover_hit_ms = 1100;
            p.recover_whiff_ms = 1500;
            p.strike_gap_ms = 2600;
            p.arc_deg = 140;
            p.reach_m = 2.f;
            p.backstep_m = 0;
            p.turn_dps = 90;
            p.machine = false;
            break;
        case kja_eai05::B_NONCOMBATANT:
            p.backstep_m = 0;
            p.turn_dps = 120;
            break;
        case kja_eai05::B_HEAVY:
            p.backstep_m = 0;
            p.turn_dps = 90;
            p.walk_mps = .2f;
            p.run_mps = .2f;
            break; // device turret: never translates
        case kja_eai05::B_STANDOFF:
            p.backstep_m = 0;
            p.turn_dps = 90;
            break; // Machine, walk rate from the body
        default: break;
    }
    return p;
}
inline BrainSet* find_set(Config& c, const char* name) {
    for (int i = 0; i < c.nsets; ++i)
        if (!std::strcmp(c.sets[i].name, name)) return &c.sets[i];
    return nullptr;
}
inline const BrainSet* find_set(const Config& c, const char* name) {
    for (int i = 0; i < c.nsets; ++i)
        if (!std::strcmp(c.sets[i].name, name)) return &c.sets[i];
    return nullptr;
}
inline void apply(Config& c, const char* section, const char* key, const char* v) {
    bool known = true, ok = true;
    uint32_t u = 0;
    float f = 0;
    auto is = [&](const char* k) { return !std::strcmp(key, k); };
    auto U = [&](unsigned lo, unsigned hi, unsigned& dst) {
        ok = kja_enemy_cfg::parse_u32(v, u) && u >= lo && u <= hi;
        if (ok) dst = u;
    };
    auto F = [&](float lo, float hi, float& dst) {
        ok = kja_enemy_cfg::parse_f(v, f) && f >= lo && f <= hi;
        if (ok) dst = f;
    };
    if (!std::strcmp(section, "general")) {
        if (is("enabled")) {
            unsigned b = 0;
            U(0, 1, b);
            if (ok) c.enabled = b != 0;
        } else if (is("creatures")) {
            unsigned b = 0;
            U(0, 1, b);
            if (ok) c.creatures = b != 0;
        } else if (is("log_phases")) {
            unsigned b = 0;
            U(0, 1, b);
            if (ok) c.log_phases = b != 0;
        } else if (is("tell_scale"))
            F(.75f, 2.f, c.tell_scale); // design 4.3: global, timing only, floor 0.75
        else if (is("contact_stagger_ms"))
            U(0, 3000, c.contact_stagger_ms);
        else if (is("ticket_hold_max_ms"))
            U(500, 10000, c.hold_max_ms);
        else if (is("log_status_ms"))
            U(1000, 60000, c.status_ms);
        else if (is("regrant_backoff_ms"))
            U(1500, 5000, c.regrant_backoff_ms); // design 6.8/10: at least 1.5 s
        else if (is("decide_budget"))
            U(1, 64, c.decide_budget);
        else if (is("ranged_fallback"))
            ok = copy(c.ranged_fallback, sizeof c.ranged_fallback, v);
        else if (is("npc_type")) {
            ok = *v && std::strlen(v) < KJA_NPC_TYPE_LEN && kja_enemy_cfg::whitelisted(v);
            if (ok) std::strcpy(c.npc_type, v);
        } else if (is("nonhumanoid_labels"))
            ok = copy(c.nonhumanoid_labels, sizeof c.nonhumanoid_labels, v);
        else if (is("nonhumanoid_families"))
            ok = copy(c.nonhumanoid_families, sizeof c.nonhumanoid_families, v);
        else if (is("humanoid_labels"))
            ok = copy(c.humanoid_labels, sizeof c.humanoid_labels, v);
        else if (is("barred_profiles"))
            ok = copy(c.barred_profiles, sizeof c.barred_profiles, v);
        else if (is("shield_bases"))
            ok = parse_rows(v, c.shield_bases, c.nshield);
        else if (is("device_bases"))
            ok = parse_rows(v, c.device_bases, c.ndevice);
        else
            known = false;
    } else if (!std::strcmp(section, "overlay.shield")) {
        if (is("read")) {
            ok = !std::strcmp(v, "effect") || !std::strcmp(v, "none");
            if (ok) c.shield_read = !std::strcmp(v, "effect");
        } else if (is("effect_types"))
            ok = kja_enemy_cfg::parse_u16_list(v, c.shield_effects, 8, c.nshield_fx);
        else if (is("overload_ms"))
            U(0, 1500, c.shield_overload_ms);
        else if (is("vent_ms"))
            U(0, 3750, c.shield_vent_ms);
        else if (is("vent_range_m"))
            F(0.f, 25.f, c.shield_vent_range_m);
        else if (is("overload_clip") || is("shielded_utility") || is("recast") || is("recast_tell_ms") ||
                 is("recast_clip")) {
        } // documented; K2 native handoff
        else
            known = false;
    } else if (!std::strcmp(section, "overlay.venom")) {
        if (is("read")) {
            ok = !std::strcmp(v, "effect") || !std::strcmp(v, "none");
            if (ok) c.poison_read = !std::strcmp(v, "effect");
        } else if (is("effect_types"))
            ok = kja_enemy_cfg::parse_u16_list(v, c.poison_effects, 8, c.npoison_fx);
        else
            known = false;
    } else if (!std::strcmp(section, "clips")) {
        auto& k = c.clips;
        char* dst = is("hold")         ? k.hold
                    : is("walk")       ? k.walk
                    : is("run")        ? k.run
                    : is("tell")       ? k.tell
                    : is("tell_gap")   ? k.tell_gap
                    : is("tell_heavy") ? k.tell_heavy
                    : is("tell_bash")  ? k.tell_bash
                    : is("strike_a")   ? k.strike_a
                    : is("strike_b")   ? k.strike_b
                    : is("cast")       ? k.cast
                    : is("backstep")   ? k.backstep
                    : is("injured")    ? k.injured
                    : is("stagger")    ? k.stagger
                    : is("stagger_b")  ? k.stagger_b
                    : is("cue")        ? k.cue
                    : is("aim")        ? k.aim
                                       : nullptr;
        if (!dst)
            known = false;
        else {
            ok = std::strlen(v) < 33;
            for (const char* a = v; *a; ++a)
                if (!std::isalnum((unsigned char)*a) && *a != '_') ok = false;
            if (ok) std::strcpy(dst, v);
        }
    } else if (!std::strncmp(section, "select.", 7)) {
        // A new [select.NNN] section starts a rule; keys AND, comma alternatives OR; first match in file order wins.
        if (c.nrules <= 0) {
            ++c.bad_values;
            return;
        }
        Rule& r = c.rules[c.nrules - 1];
        if (is("label"))
            ok = copy(r.label, sizeof r.label, v);
        else if (is("family"))
            ok = copy(r.family, sizeof r.family, v);
        else if (is("tag"))
            ok = copy(r.tag, sizeof r.tag, v);
        else if (is("right")) {
            ok = !std::strcmp(v, "none") || !std::strcmp(v, "melee") || !std::strcmp(v, "ranged") ||
                 !std::strcmp(v, "any");
            if (ok)
                r.right = !std::strcmp(v, "none")     ? RIGHT_NONE
                          : !std::strcmp(v, "melee")  ? RIGHT_MELEE
                          : !std::strcmp(v, "ranged") ? RIGHT_RANGED
                                                      : RIGHT_ANY;
        } else if (is("natural")) {
            unsigned b = 0;
            U(0, 1, b);
            if (ok) r.natural = int(b);
        } else if (is("belt"))
            ok = parse_rows(v, r.belt, r.nbelt);
        else if (is("arm"))
            ok = parse_rows(v, r.arm, r.narm);
        else if (is("min_group")) {
            unsigned g = 0;
            U(0, 7, g);
            if (ok) r.min_group = int(g);
        } else if (is("brain")) {
            if (!std::strcmp(v, "keep_k2")) {
                r.keep_k2 = true;
                r.brain = -1;
            } else {
                const int b = kja_eai05::brain_index(v);
                ok = b > 0;
                if (ok) r.brain = b;
            }
        } else if (is("overlays")) {
            unsigned m = 0, mi = 0;
            ok = kja_enemy_cfg::each(v, [&](const char* t) {
                char w[24]{};
                const size_t n = std::strlen(t);
                if (!n || n >= sizeof w) return false;
                std::strcpy(w, t);
                const bool cond = w[n - 1] == '?';
                if (cond) w[n - 1] = 0;
                const unsigned b = kja_eai05::overlay_bit(w);
                if (!b) return false;
                (cond ? mi : m) |= b;
                return true;
            });
            if (ok) {
                r.overlays = m;
                r.overlays_if = mi;
            }
        } else if (is("variant"))
            ok = copy(r.variant, sizeof r.variant, v);
        else if (is("stationary")) {
            unsigned b = 0;
            U(0, 1, b);
            if (ok) r.stationary = b != 0;
        } else if (is("tactics") || is("hints")) {
        } // documented hints, read by other tables
        else
            known = false;
    } else if (!std::strncmp(section, "brain.", 6)) {
        BrainSet* b = find_set(c, section + 6);
        if (!b) {
            ++c.bad_values;
            return;
        }
        auto I = [&](int lo, int hi, int& dst) {
            ok = kja_enemy_cfg::parse_u32(v, u) && int(u) >= lo && int(u) <= hi;
            if (ok) dst = int(u);
        };
        auto Fb = [&](float lo, float hi, float& dst, bool* body, const char* token) {
            if (body && !std::strcmp(v, token)) {
                *body = true;
                dst = -1.f;
                return;
            }
            F(lo, hi, dst);
        };
        if (is("tell_ms"))
            I(100, 2550, b->tell);
        else if (is("active_ms"))
            I(50, 2550, b->active);
        else if (is("recover_hit_ms"))
            I(0, 2550, b->rec_hit);
        else if (is("recover_whiff_ms"))
            I(0, 2550, b->rec_whiff);
        else if (is("strike_gap_ms"))
            I(0, 12750, b->gap);
        else if (is("lock_pct"))
            I(0, 100, b->lock);
        else if (is("reach_m") || is("reach"))
            Fb(.2f, 5.f, b->reach, &b->reach_body, "prefatckdist");
        else if (is("arc_deg"))
            F(10.f, 360.f, b->arc);
        else if (is("approach_mps") || is("walk_mps"))
            Fb(.2f, 10.f, b->walk, &b->walk_body, "walkdist");
        else if (is("run_mps"))
            Fb(.2f, 10.f, b->run, &b->run_body, "rundist");
        else if (is("backstep_m"))
            F(0.f, 1.f, b->backstep); // design: at most 1 m
        else if (is("turn_dps"))
            F(30.f, 255.f, b->turn);
        else if (is("machine")) {
            unsigned m = 0;
            U(0, 1, m);
            if (ok) b->machine = int(m);
        } else if (is("guard")) {
            unsigned m = 0;
            U(0, 1, m);
            if (ok) b->guard = int(m);
        } else if (is("move") || is("hooks") || is("tell_clip") || is("strike_clips") || is("hurt_hp") ||
                   is("hurt_tell_scale")) {
        } // documented, compiled
        else
            known = false;
    } else
        known = false;
    if (!known) {
        ++c.unknown_keys;
        note(c, "unknown key ", key);
    } else if (!ok) {
        ++c.bad_values;
        note(c, "bad value ", key);
    }
}
inline bool parse(const char* text, Config& c) {
    c = Config{};
    char section[64] = "";
    while (text && *text) {
        char line[512];
        size_t n = 0;
        while (text[n] && text[n] != '\n') ++n;
        const size_t m = n < sizeof(line) - 1 ? n : sizeof(line) - 1;
        std::memcpy(line, text, m);
        line[m] = 0;
        text += n;
        if (*text) ++text;
        for (char* p = line; *p; ++p)
            if (*p == ';' || *p == '#') {
                *p = 0;
                break;
            }
        size_t L = std::strlen(line);
        while (L && (line[L - 1] == '\r' || line[L - 1] == ' ' || line[L - 1] == '\t')) line[--L] = 0;
        const char* s = kja_enemy_cfg::skip(line);
        if (!*s) continue;
        if (*s == '[') {
            const char* e = std::strchr(s, ']');
            if (!e || size_t(e - s - 1) >= sizeof(section)) {
                ++c.bad_values;
                section[0] = 0;
                continue;
            }
            std::memcpy(section, s + 1, size_t(e - s - 1));
            section[e - s - 1] = 0;
            for (char* p = section; *p; ++p) *p = char(std::tolower((unsigned char)*p));
            if (!std::strncmp(section, "select.", 7)) {
                if (c.nrules >= int(sizeof(c.rules) / sizeof(c.rules[0]))) {
                    ++c.bad_values;
                    note(c, "too many rules ", section);
                    section[0] = 0;
                } else
                    c.rules[c.nrules++] = Rule{};
            } else if (!std::strncmp(section, "brain.", 6)) {
                char base[24]{};
                size_t k = 0;
                const char* nm = section + 6;
                while (nm[k] && nm[k] != '.' && k + 1 < sizeof base) {
                    base[k] = nm[k];
                    ++k;
                }
                const int b = kja_eai05::brain_index(base);
                if (b <= 0 || c.nsets >= 24 || std::strlen(nm) >= sizeof(c.sets[0].name) || find_set(c, nm)) {
                    ++c.bad_values;
                    note(c, "bad brain section ", section);
                    section[0] = 0;
                } else {
                    BrainSet& bs = c.sets[c.nsets++];
                    bs = BrainSet{};
                    std::strcpy(bs.name, nm);
                    bs.brain = b;
                }
            }
            continue;
        }
        if (!section[0]) continue;
        const char* eq = std::strchr(s, '=');
        if (!eq) {
            ++c.bad_values;
            continue;
        }
        char key[64]{};
        size_t k = size_t(eq - s);
        while (k && (s[k - 1] == ' ' || s[k - 1] == '\t')) --k;
        if (k >= sizeof(key)) {
            ++c.unknown_keys;
            continue;
        }
        std::memcpy(key, s, k);
        for (char* p = key; *p; ++p) *p = char(std::tolower((unsigned char)*p));
        apply(c, section, key, kja_enemy_cfg::skip(eq + 1));
    }
    return c.bad_values == 0;
}

// selection ---------------------------------------------------------------------------------------------------------
struct Pick {
    bool nonhumanoid = false, keep_k2 = false, fallback = false, stationary = false;
    int brain = -1;
    unsigned overlays = 0;
    int rule = -1;
    char variant[24]{};
    const char* reason = "humanoid";
};
inline bool has_base(const uint32_t* list, int n, uint32_t v) {
    for (int i = 0; i < n; ++i)
        if (list[i] == v) return true;
    return false;
}
inline bool shield_item(const Config& c, const Facts& f) {
    return has_base(c.shield_bases, c.nshield, f.belt) || has_base(c.shield_bases, c.nshield, f.arm[0]) ||
           has_base(c.shield_bases, c.nshield, f.arm[1]);
}
inline bool device_item(const Config& c, const Facts& f) {
    return has_base(c.device_bases, c.ndevice, f.arm[0]) || has_base(c.device_bases, c.ndevice, f.arm[1]);
}
inline bool is_creature_label(const Facts& f) {
    return any_glob("Creature_*,Malachor_Beast_*", f.label) || any_glob("creature_*", f.family);
}
inline bool is_droid_label(const Facts& f) {
    return any_glob(
               "Droid_*,Lite_Droid_*,Unique_Droid_*,Turret_*,Party_NPC_G0T0,Party_NPC_T3M3,Clan_Ordo_Basilisk*,Basilisk_Camp_*",
               f.label) ||
           any_glob("droid_*", f.family);
}
inline bool beast(const Facts& f) {
    return is_creature_label(f) || (f.natural && !is_droid_label(f));
}
inline bool nonhumanoid(const Config& c, const Facts& f) {
    if (any_glob(c.humanoid_labels, f.label)) return false;
    return any_glob(c.nonhumanoid_labels, f.label) || any_glob(c.nonhumanoid_families, f.family) ||
           (f.natural && !f.label[0]);
}
inline bool rule_matches(const Rule& r, const Facts& f, bool ignore_group = false) {
    if (r.label[0] && !any_glob(r.label, f.label)) return false;
    if (r.family[0] && !any_glob(r.family, f.family)) return false;
    if (r.tag[0] && !any_glob(r.tag, f.tag)) return false;
    if (r.right != RIGHT_ANY && r.right != f.right) return false;
    if (r.natural >= 0 && (r.natural != 0) != f.natural) return false;
    if (r.nbelt && !has_base(r.belt, r.nbelt, f.belt)) return false;
    if (r.narm && !has_base(r.arm, r.narm, f.arm[0]) && !has_base(r.arm, r.narm, f.arm[1])) return false;
    if (!ignore_group && r.min_group && f.same_label_near + 1 < r.min_group) return false;
    return true;
}
// Only then does the bridge scan the snapshot (one appearance-label read per nearby entity). True when the first rule
// that matches without the group test has a min_group, or when no rule matches a beast (the PACK/STALKER fallback).
inline bool group_sensitive(const Config& c, const Facts& f) {
    if (!c.enabled || !nonhumanoid(c, f)) return false;
    for (int i = 0; i < c.nrules; ++i)
        if (rule_matches(c.rules[i], f, true)) return c.rules[i].min_group > 0;
    return beast(f);
}
inline Pick select(const Config& c, const Facts& f) {
    Pick p;
    if (!c.enabled || !nonhumanoid(c, f)) return p;
    p.nonhumanoid = true;
    for (int i = 0; i < c.nrules; ++i) {
        const Rule& r = c.rules[i];
        if (!rule_matches(r, f)) continue;
        p.rule = i;
        p.keep_k2 = r.keep_k2;
        p.brain = r.brain;
        p.stationary = r.stationary;
        std::strcpy(p.variant, r.variant);
        p.overlays = r.overlays;
        if ((r.overlays_if & kja_eai05::O_SHIELD) && shield_item(c, f)) p.overlays |= kja_eai05::O_SHIELD;
        if ((r.overlays_if & kja_eai05::O_DEVICE) && device_item(c, f)) p.overlays |= kja_eai05::O_DEVICE;
        p.reason = r.keep_k2 ? "rule_keep_k2" : "rule";
        break;
    }
    if (p.rule < 0) { // design 8.1 fallbacks: nothing ever reaches brawler
        p.fallback = true;
        if (beast(f)) {
            p.brain = f.same_label_near >= 1 ? kja_eai05::B_PACK : kja_eai05::B_STALKER;
            p.reason = "no_rule_creature";
        } else if (f.right == RIGHT_RANGED) {
            p.brain = kja_eai05::B_GUNNER;
            p.reason = "no_rule_armed";
        } else {
            p.brain = kja_eai05::B_RAMMER;
            p.reason = f.right == RIGHT_MELEE ? "no_rule_melee" : "no_weapon";
        }
        if (shield_item(c, f)) p.overlays |= kja_eai05::O_SHIELD;
        if (device_item(c, f)) p.overlays |= kja_eai05::O_DEVICE;
    }
    if (!p.keep_k2 && !c.creatures && beast(f) && p.brain != kja_eai05::B_GUNNER) {
        p.keep_k2 = true;
        p.reason = "creatures_off";
    }
    return p;
}
// The bridge decision for one candidate, given the legacy select_profile index (ENEMY01 table).
enum Kind : int { D_UNCHANGED = 0, D_BRAIN, D_RANGED, D_KEEP_K2 };
inline const char* decision_name(int k) {
    static const char* n[] = {"unchanged", "brain", "ranged", "keep_k2"};
    return k >= 0 && k <= 3 ? n[k] : "?";
}
struct Decision {
    int kind = D_UNCHANGED, profile = -1;
    Pick pick{};
    const char* reason = "humanoid";
    unsigned ranged = kja_eai05::RB_NONE;
};
inline bool barred(const Config& c, const kja_enemy_cfg::Config& ai, int profile) {
    return profile >= 0 && profile < ai.nprofiles && any_glob(c.barred_profiles, ai.profiles[profile].name);
}
inline int profile_named(const kja_enemy_cfg::Config& ai, const char* name) {
    for (int i = 0; i < ai.nprofiles; ++i)
        if (!std::strcmp(ai.profiles[i].name, name)) return i;
    return -1;
}
// The most LABEL-specific parsed ranged profile that lists the armed class (LABEL score >= 1024 only: a droid never
// takes a humanoid trooper profile this way); -1 = none (then [general] ranged_fallback applies).
inline int left_label_profile(const kja_enemy_cfg::Config& ai, const Facts& f) {
    int best = -1, score = -1;
    for (int i = 0; i < ai.nprofiles && i < kja_enemy_cfg::ParsedProfileCap; ++i) {
        const auto& p = ai.profiles[i];
        if (!p.ranged || f.armed_class >= 32 || !(p.weapons & (1u << f.armed_class))) continue;
        const int s = kja_enemy_cfg::label_specificity(p.appearance, f.label);
        if (s >= 1024 && s > score) {
            best = i;
            score = s;
        }
    }
    return best;
}
// The internal brain profile lives in the reserved slot [ParsedProfileCap] (never parsed, never selected), so the
// parsed table keeps all 16 slots for kja_enemy_ai.ini + kja_echani.ini. Returns the profile index.
inline int install_brain_profile(kja_enemy_cfg::Config& ai, const kja_eai05::Clips& clips) {
    kja_enemy_cfg::Profile& p = ai.profiles[kja_enemy_cfg::ParsedProfileCap];
    p = kja_enemy_cfg::Profile{};
    std::strncpy(p.name, "enemyai05", sizeof(p.name) - 1);
    p.weapons = 0;
    std::strcpy(p.appearance, "*");
    p.body_mode = 1;
    p.native_items = true;
    std::strncpy(p.native_idle, clips.hold, sizeof(p.native_idle) - 1);
    std::strncpy(p.native_move, clips.walk, sizeof(p.native_move) - 1);
    std::strncpy(p.native_fire, clips.strike_a, sizeof(p.native_fire) - 1);
    p.arch_default = p.arch_boss = kja_enemy_cfg::A_WEEQUAY;
    p.rank_floor = kja_npc_core::RANK_CREWMAN;
    p.force_auto = p.kicks = p.template_floor = false;
    p.regular_jumps = false;
    return kja_enemy_cfg::ParsedProfileCap;
}
inline unsigned ranged_code(const Pick& p) {
    if (p.stationary) return kja_eai05::RB_TURRET;
    return p.brain == kja_eai05::B_HEAVY   ? kja_eai05::RB_HEAVY
           : p.brain == kja_eai05::B_HOVER ? kja_eai05::RB_HOVER
                                           : kja_eai05::RB_GUNNER;
}
// NONCOMBATANT, the stationary device turret and mines (attacks=false) keep their brain.
inline Decision decide_v004(const Config& c, const kja_enemy_cfg::Config& ai, const Facts& f, int legacy);
inline Decision decide(const Config& c, const kja_enemy_cfg::Config& ai, const Facts& f, int legacy) {
    Decision d = decide_v004(c, ai, f, legacy);
    if (f.melee_live == 0 && d.kind == D_BRAIN && d.pick.brain > 0 &&
        kja_eai05::brain_def(unsigned(d.pick.brain), d.pick.overlays, kja_eai05::machine_brain(unsigned(d.pick.brain)))
            .attacks) {
        d.pick.brain = kja_eai05::B_STANDOFF;
        d.pick.reason = "no_melee_anim";
        d.reason = d.pick.reason;
    }
    return d;
}
inline Decision decide_v004(const Config& c, const kja_enemy_cfg::Config& ai, const Facts& f, int legacy) {
    Decision d;
    d.profile = legacy;
    d.pick = select(c, f);
    if (!d.pick.nonhumanoid) return d; // humanoids: unchanged (legacy profile, incl. Brawler/melee)
    if (d.pick.keep_k2) {
        d.kind = D_KEEP_K2;
        d.profile = -1;
        d.reason = d.pick.reason;
        return d;
    }
    const bool ranged_brain = d.pick.brain == kja_eai05::B_GUNNER || d.pick.brain == kja_eai05::B_HEAVY ||
                              (d.pick.brain == kja_eai05::B_HOVER && !(d.pick.overlays & kja_eai05::O_MINE));
    if (ranged_brain && f.right == RIGHT_RANGED) {
        if (legacy >= 0 && legacy < ai.nprofiles && ai.profiles[legacy].ranged) {
            d.kind = D_RANGED;
            d.reason = "ranged_profile";
            d.ranged = ranged_code(d.pick);
            return d;
        }
        // A left-hand-only weapon never matches a legacy ranged profile (profile_matches keys on the right hand and
        // refuses any left weapon), so take the LABEL-specific ranged profile for the armed class (Mk I -> mining_mk1).
        if (f.left_armed) {
            const int lp = left_label_profile(ai, f);
            if (lp >= 0) {
                d.kind = D_RANGED;
                d.profile = lp;
                d.reason = "ranged_left_label";
                d.ranged = ranged_code(d.pick);
                return d;
            }
        }
        // An armed non-humanoid with no ranged legacy profile takes [general] ranged_fallback, never K2 combat AI.
        const int fb = profile_named(ai, c.ranged_fallback);
        if (fb >= 0 && ai.profiles[fb].ranged) {
            d.kind = D_RANGED;
            d.profile = fb;
            d.reason = "ranged_fallback";
            d.ranged = ranged_code(d.pick);
            return d;
        }
        d.pick.brain = kja_eai05::B_RAMMER;
        d.pick.fallback = true;
        d.pick.reason = "ranged_unprofiled";
        d.kind = D_BRAIN;
        d.profile = -2;
        d.reason = d.pick.reason;
        return d;
    }
    if (d.pick.brain == kja_eai05::B_HEAVY &&
        d.pick.stationary) { // Unarmed device turret = stationary HEAVY brain (K2 owns its device)
        d.kind = D_BRAIN;
        d.profile = -2;
        d.reason = "device_turret";
        return d;
    }
    if (d.pick.brain == kja_eai05::B_GUNNER ||
        d.pick.brain == kja_eai05::B_HEAVY) { // an unarmed 'gunner' rule falls back to the melee chassis
        d.pick.brain = kja_eai05::B_RAMMER;
        d.pick.fallback = true;
        d.pick.reason = "gunner_unarmed";
    }
    d.kind = D_BRAIN;
    d.profile = -2;
    d.reason = d.pick.reason; // 2 = the runtime's brain profile index
    return d;
}
// Effective brain parameters: class defaults <- [brain.<name>] <- [brain.<name>.<variant>]; body tokens from K2 data.
struct Body {
    float walk_mps = 0, run_mps = 0, prefatck_m = 0;
};
inline Params params(const Config& c, const Pick& pick, const Body& body, unsigned kit) {
    Params p = class_defaults(unsigned(pick.brain));
    p.overlays = pick.overlays;
    p.kit = kit;
    const bool fixed = pick.brain == kja_eai05::B_HEAVY;
    if (!fixed && body.walk_mps > .05f) p.walk_mps = body.walk_mps;
    if (!fixed && body.run_mps > .05f) p.run_mps = body.run_mps;
    if (body.prefatck_m > .1f && p.brain != kja_eai05::B_BRUTE) p.reach_m = body.prefatck_m;
    auto over = [&](const BrainSet* b) {
        if (!b) return;
        if (b->tell >= 0) p.tell_ms = unsigned(b->tell);
        if (b->active >= 0) p.active_ms = unsigned(b->active);
        if (b->rec_hit >= 0) p.recover_hit_ms = unsigned(b->rec_hit);
        if (b->rec_whiff >= 0) p.recover_whiff_ms = unsigned(b->rec_whiff);
        if (b->gap >= 0) p.strike_gap_ms = unsigned(b->gap);
        if (b->lock >= 0) p.lock_pct = unsigned(b->lock);
        if (b->reach_body && body.prefatck_m > .1f)
            p.reach_m = body.prefatck_m;
        else if (b->reach > 0.f)
            p.reach_m = b->reach;
        if (b->arc > 0.f) p.arc_deg = b->arc;
        if (b->walk_body && body.walk_mps > .05f)
            p.walk_mps = body.walk_mps;
        else if (b->walk > 0.f)
            p.walk_mps = b->walk;
        if (b->run_body && body.run_mps > .05f)
            p.run_mps = body.run_mps;
        else if (b->run > 0.f)
            p.run_mps = b->run;
        if (b->backstep >= 0.f) p.backstep_m = b->backstep;
        if (b->turn > 0.f) p.turn_dps = b->turn;
        if (b->machine >= 0) p.machine = b->machine != 0;
        if (b->guard >= 0) p.guard = b->guard != 0;
    };
    const char* bn = kja_eai05::brain_name(unsigned(pick.brain));
    over(find_set(c, bn));
    if (pick.variant[0]) {
        char full[48];
        std::snprintf(full, sizeof full, "%s.%s", bn, pick.variant);
        over(find_set(c, full));
    }
    p.tell_ms = unsigned(float(p.tell_ms) * c.tell_scale + .5f);
    p.overload_ms = c.shield_overload_ms;
    p.vent_ms = c.shield_vent_ms;
    p.vent_range_m = c.shield_vent_range_m;
    if (p.run_mps < p.walk_mps) p.run_mps = p.walk_mps;
    return p;
}
inline void overlay_text(unsigned m, char* out, size_t n) {
    out[0] = 0;
    size_t u = 0;
    for (unsigned b = 1; b <= 128; b <<= 1)
        if (m & b) {
            const int w = std::snprintf(out + u, n - u, "%s%s", u ? "," : "", kja_eai05::overlay_name(b));
            if (w > 0) u += size_t(w);
            if (u >= n) break;
        }
    if (!u) std::snprintf(out, n, "none");
}
} // namespace kja_eai05_cfg
