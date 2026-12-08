#pragma once
#include "kja_npcmodes_NPCMODES01_v001.h"
// Implementer K: pure parser for patches/kja_enemy_ai.ini (design 7.2) and the grant planner (saber skill, archetype,
// rank floor, stats, JA force levels). No Windows, no game headers. The built-in defaults equal the shipped data file,
// so a missing file behaves exactly like the default data. Unknown keys are counted and named in diag; numbers are
// bounded. Offline-tested by k2/v004/tests_ENEMY01_v002.cpp (T4).
#include "kja_npc_core_ENEMY01_v002.h"
#include "kja_enemy03_ENEMY03_v001.h"
#include "kja_vertical_VERT01_v001.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace kja_enemy_cfg {
using namespace kja_npc_core;
enum Arch {
    A_ACROBAT = 0,
    A_FORCEUSER,
    A_FENCER,
    A_BOSS,
    A_MASTER,
    A_TROOPER,
    A_IMPERIAL,
    A_RODIAN,
    A_WEEQUAY,
    A_DROID,
    A_DESANN,
    A_TAVION,
    A_COUNT
};
inline const char* arch_name(int a) {
    static const char* n[] = {"acrobat",  "forceuser", "fencer",  "boss",  "master", "trooper",
                              "imperial", "rodian",    "weequay", "droid", "desann", "tavion"};
    return a >= 0 && a < A_COUNT ? n[a] : "?";
}
// Stock JA templates (C: player's assets1.pk3 ext_data/npcs/*.npc, read-only, design 6.1 table).
struct Template {
    const char* name;
    uint8_t rank, style, def, off, lev, push, pull, speed, grip, thrw, agg, eva, intel, rea, move;
    int hp;
};
inline const Template templates[] = {
    {"RebornAcrobat", RANK_CREWMAN, 2, 1, 1, 2, 0, 0, 1, 0, 0, 3, 3, 5, 3, 5, 100},
    {"RebornForceUser", RANK_ENSIGN, 2, 1, 1, 1, 2, 1, 1, 0, 0, 2, 2, 5, 3, 5, 100},
    {"RebornFencer", RANK_LT_JG, 1, 3, 2, 0, 2, 0, 1, 0, 2, 4, 2, 5, 3, 5, 100},
    {"RebornBoss", RANK_LT, 1, 3, 3, 2, 2, 1, 2, 2, 2, 4, 3, 5, 3, 5, 150},
    {"reborn_new2", RANK_LT, 1, 2, 3, 3, 2, 1, 1, 2, 2, 4, 4, 5, 5, 5, 175},
    {"reborn_new", RANK_LT_COMM, 1, 3, 3, 3, 3, 2, 3, 3, 2, 5, 5, 5, 5, 5, 300},
    // Owned assets1.pk3 desann.npc/tavion.npc; Force still comes from K2 facts below.
    {"Desann", RANK_CAPTAIN, 4, 3, 3, 3, 3, 3, 3, 3, 3, 3, 5, 5, 3, 5, 500},
    {"Tavion", RANK_COMMANDER, 5, 3, 3, 3, 3, 2, 3, 2, 3, 3, 4, 5, 3, 5, 300},
};
inline const Template generic_template = {"", RANK_LT, 2, 1, 1, 1, 0, 0, 0, 0, 0, 3, 3, 3, 3, 3, 100};
inline const Template* find_template(const char* n) {
    for (const auto& t : templates) {
        const char* a = t.name;
        const char* b = n;
        while (*a && *b && std::tolower((unsigned char)*a) == std::tolower((unsigned char)*b)) {
            ++a;
            ++b;
        }
        if (!*a && !*b) return &t;
    }
    return nullptr;
}
// JA whitelist (design 6.1): reborn, jedi, tavion, desann, alora, rosh. No kyle (Force Pull disarm ignores the flag).
inline bool whitelisted(const char* n) {
    static const char* p[] = {"reborn", "jedi", "tavion", "desann", "alora", "rosh"};
    for (const char* w : p) {
        size_t i = 0;
        while (w[i] && n[i] && std::tolower((unsigned char)n[i]) == w[i]) ++i;
        if (!w[i]) return true;
    }
    static const char* exact[] = {"stormtrooper",   "imperial", "rodian", "weequay",
                                  "assassin_droid", "rancor",   "howler", "wampa"};
    for (const char* w : exact) {
        size_t i = 0;
        while (w[i] && n[i] && std::tolower((unsigned char)n[i]) == w[i]) ++i;
        if (!w[i] && !n[i]) return true;
    }
    return false;
}
struct LevelMap { // key:value list, e.g. "1:1,9:2,15:3" (levels) or "55:2" (feat rows)
    uint32_t key[16]{};
    uint8_t val[16]{};
    int n = 0;
    uint8_t by_level(uint32_t level) const {
        uint8_t v = 0;
        for (int i = 0; i < n; ++i)
            if (level >= key[i] && val[i] > v) v = val[i];
        return v;
    }
};
struct Profile {
    char name[24]{};
    uint32_t weapons = 0; // bit per KJA_W_* class
    char tag[160]{"*"};   // Was [32]; a comma list of creature-tag globs (any match)
    // Match the loaded appearance LABEL, never its row number.
    char appearance[128]{};
    uint8_t body_mode = 0; // 0 legacy, 1 native transform, 2 map-or-transform
    bool native_items = false;
    char native_idle[33]{}, native_fire[33]{}, native_move[33]{};
    uint32_t native_fire_ms = 250;
    bool ranged = false, regular_jumps = true, melee = false;
    bool dual_pistols = false, solid_blades = false, dual_melee = false; // Explicit profile opt-ins
    bool solid_blade_force = false;      // A solid-blade (vibroblade) grant keeps K2-known powers (Kreia only)
    LevelMap damage_styles, form_styles; // Native form -> JA style, data only
    uint16_t flurry_feats[16]{}, power_feats[16]{};
    int nflurry = 0, npower = 0;
    uint8_t flurry_style = SS_FAST, power_style = SS_STRONG;
    bool prefer_power = false;
    uint32_t normal_cadence = 1000, flurry_cadence = 1200, power_cadence = 850;
    uint32_t normal_delay = 700, flurry_delay = 450, power_delay = 1000;
    LevelMap accuracy_levels, aggression_levels, cover_levels, accuracy_class, aggression_class, cover_class;
    uint16_t classes[16]{};
    int nclasses = 0;
    uint32_t strafe_ms = 600, tactics_ms = 1600, cover_radius_cm = 400;
    uint32_t cls[24]{};
    uint8_t cls_arch[24]{};
    int ncls = 0;
    uint8_t arch_default = A_FENCER, arch_boss = A_BOSS;
    uint32_t boss_level_delta = 4;
    uint8_t rank_floor = RANK_LT;
    bool template_floor = true, stats_template = true;
    uint8_t stats[5]{3, 3, 3, 3, 3}; // agg, eva, int, rea, move
    uint8_t aggression_low_hp = 5;
    uint32_t low_hp_percent = 35;
    uint8_t default_style = SS_MEDIUM;
    bool force_auto = true;
    Gesture gestures[4]{};
    int ngest = 0;
    uint32_t force_cooldown_ms = 2500, force_refused_cooldown_ms = 6000, cast_lease_ms = 800;
    // Optional subtractive filter, never grants an unknown native power.
    uint32_t force_allow = 0xffffffffu;
    bool kicks = true;
    bool kick_damage_auto = true;
    bool kick_miss_stagger = false;
    uint32_t roll_min_interval_ms = 0;
};
// 16 parsed profiles (PROFILE16) plus ONE internal slot at index ParsedProfileCap that only the K2 bridge fills (the
// ENEMYAI05 brain profile). select_profile walks [0, nprofiles) and never sees it; the parser never writes it.
constexpr int ParsedProfileCap = 32, ProfileSlots = ParsedProfileCap + 1; // Was 16
struct Config {
    uint32_t slot_min_owned_ms = 1500;
    float slot_distance_margin_m = 3.f;
    uint8_t spskill = 2;
    Lists lists{};
    LevelMap def_feats, def_levels, off_feats, off_levels;
    int defense_rank_step = 0;
    uint16_t knockdown_types[8]{};
    int nknock = 0;
    uint16_t slowed_types[8]{};
    int nslow = 0;
    uint16_t hasted_types[8]{};
    int nhaste = 0;
    uint16_t helpless_sub[16]{};
    int nhelpless = 0;
    uint16_t feared_sub[16]{};
    int nfeared = 0;
    uint16_t player_crush_status = 15; // [effects] player_crush_status.
    float slow_scale = .5f, haste_scale = 1.5f;
    uint32_t k2_knockdown_throw = 150;
    uint32_t push_knockback[4]{0, 150, 250, 350};
    char archetype[A_COUNT][KJA_NPC_TYPE_LEN]{};
    Profile profiles[ProfileSlots]{};
    int nprofiles = 0; // [ParsedProfileCap] = internal
    uint32_t unknown_keys = 0, bad_values = 0;
    char diag[256]{};
};
// tiny tokenizer helpers ----
inline const char* skip(const char* s) {
    while (*s == ' ' || *s == '\t') ++s;
    return s;
}
inline bool parse_u32(const char* s, uint32_t& out) {
    s = skip(s);
    if (!*s) return false;
    char* e = nullptr;
    const unsigned long v = std::strtoul(s, &e, 0);
    if (e == s) return false;
    e = const_cast<char*>(skip(e));
    if (*e) return false;
    out = uint32_t(v);
    return true;
}
inline bool parse_f(const char* s, float& out) {
    s = skip(s);
    char* e = nullptr;
    const float v = std::strtof(s, &e);
    if (e == s) return false;
    e = const_cast<char*>(skip(e));
    if (*e || !std::isfinite(v)) return false;
    out = v;
    return true;
}
// Calls item(token) for each comma-separated, trimmed token. Returns false if any item fails.
template <class F> inline bool each(const char* v, F item) {
    char tok[64];
    while (*v) {
        v = skip(v);
        size_t n = 0;
        while (v[n] && v[n] != ',') ++n;
        size_t m = n;
        while (m && (v[m - 1] == ' ' || v[m - 1] == '\t')) --m;
        if (m >= sizeof(tok)) return false;
        memcpy(tok, v, m);
        tok[m] = 0;
        if (m && !item(tok)) return false;
        v += n;
        if (*v == ',') ++v;
    }
    return true;
}
inline bool parse_set(const char* v, ActionSet& s) {
    ActionSet t;
    if (!each(v, [&](const char* k) {
            uint32_t a;
            if (!parse_u32(k, a) || a > 255) return false;
            t.add(a);
            return true;
        }))
        return false;
    s = t;
    return true;
}
inline bool parse_map(const char* v, LevelMap& m, uint32_t max_val) {
    LevelMap t;
    if (!each(v, [&](const char* k) {
            const char* c = std::strchr(k, ':');
            if (!c || t.n >= 16) return false;
            char a[32]{};
            const size_t n = size_t(c - k);
            if (n >= sizeof(a)) return false;
            memcpy(a, k, n);
            uint32_t key = 0, val = 0;
            if (!parse_u32(a, key) || !parse_u32(c + 1, val) || val > max_val) return false;
            t.key[t.n] = key;
            t.val[t.n] = uint8_t(val);
            ++t.n;
            return true;
        }))
        return false;
    m = t;
    return true;
}
inline bool parse_u16_list(const char* v, uint16_t* out, int cap, int& n) {
    uint16_t t[16]{};
    int c = 0;
    if (!each(v, [&](const char* k) {
            uint32_t a;
            if (!parse_u32(k, a) || a > 0xffff || c >= cap || c >= 16) return false;
            t[c++] = uint16_t(a);
            return true;
        }))
        return false;
    for (int i = 0; i < c; ++i) out[i] = t[i];
    n = c;
    return true;
}
inline int arch_index(const char* s) {
    for (int a = 0; a < A_COUNT; ++a) {
        const char* n = arch_name(a);
        size_t i = 0;
        while (n[i] && std::tolower((unsigned char)s[i]) == n[i]) ++i;
        if (!n[i] && !s[i]) return a;
    }
    return -1;
}
inline const char* rank_name(int r) {
    static const char* n[] = {"civilian", "crewman", "ensign", "lt_jg", "lt", "ltcomm", "commander", "captain"};
    return r >= 0 && r < 8 ? n[r] : "?";
}
inline int rank_index(const char* s) {
    static const char* n[] = {"civilian", "crewman", "ensign", "lt_jg", "lt", "ltcomm", "commander", "captain"};
    for (int r = 0; r < 8; ++r) {
        size_t i = 0;
        while (n[r][i] && std::tolower((unsigned char)s[i]) == n[r][i]) ++i;
        if (!n[r][i] && !s[i]) return r;
    }
    if (!std::strcmp(s, "ltjg")) return RANK_LT_JG;
    return -1;
}
inline int style_index(const char* s) {
    static const char* n[] = {"none", "fast", "medium", "strong", "desann", "tavion", "dual", "staff"};
    for (int r = 0; r < 8; ++r)
        if (!std::strcmp(s, n[r])) return r;
    return -1;
}
inline int power_index(const char* s) {
    static const char* n[] = {
        "heal",       "levitation",    "speed",         "push", "pull",    "telepathy", "grip",  "lightning",
        "saberthrow", "saber_defense", "saber_offense", "rage", "protect", "absorb",    "drain", "see"};
    for (int r = 0; r < int(NUM_FP); ++r)
        if (!std::strcmp(s, n[r])) return r;
    return -1;
}
inline uint32_t weapon_bit(const char* s) {
    if (!std::strcmp(s, "saber")) return 1u << KJA_W_SABER;
    if (!std::strcmp(s, "short")) return 1u << KJA_W_SHORT;
    if (!std::strcmp(s, "staff")) return 1u << KJA_W_STAFF;
    if (!std::strcmp(s, "melee")) return 1u << KJA_W_MELEE;
    if (!std::strcmp(s, "melee_staff")) return 1u << KJA_W_MELEE_STAFF;
    if (!std::strcmp(s, "unarmed")) return 1u << KJA_W_NONE;
    if (!std::strcmp(s, "pistol")) return 1u << KJA_W_PISTOL;
    if (!std::strcmp(s, "rifle")) return 1u << KJA_W_RIFLE;
    if (!std::strcmp(s, "repeater")) return 1u << KJA_W_REPEATER;
    if (!std::strcmp(s, "sniper")) return 1u << KJA_W_SNIPER;
    if (!std::strcmp(s, "heavy")) return 1u << KJA_W_HEAVY;
    return 0;
}
inline void note(Config& c, const char* what, const char* key) {
    if (std::strlen(c.diag) + std::strlen(what) + std::strlen(key) + 4 < sizeof(c.diag)) {
        std::strcat(c.diag, what);
        std::strcat(c.diag, key);
        std::strcat(c.diag, "; ");
    }
}
inline void set_type(char* dst, const char* v) {
    size_t i = 0;
    for (; v[i] && i + 1 < KJA_NPC_TYPE_LEN; ++i) dst[i] = v[i];
    dst[i] = 0;
}
inline void defaults(Config& c) {
    c = Config{};
    for (uint32_t a : {0x18u, 0x2Fu, 0x06u, 0x0Eu, 0x21u}) c.lists.release.add(a);
    for (uint32_t a : {0x06u, 0x2Fu}) c.lists.effect_keep.add(a);
    for (uint32_t a : {0x3Fu, 0x0Fu, 0x13u, 0x11u, 0x12u, 0x31u}) c.lists.cast_keep.add(a);
    for (uint32_t a : {0x2Eu, 0x0Fu}) c.lists.native_defer.add(a); // kja_enemy_ai.ini native_defer_actions
    for (uint32_t a : {0x01u, 0x02u, 0x03u, 0x0Au, 0x11u, 0x12u, 0x2Cu, 0x2Du, 0x13u, 0x31u, 0x0Cu,
                       0x0Fu, 0x10u, 0x1Eu, 0x3Fu, 0x44u, 0x45u, 0x2Eu, 0x08u, 0x0Bu, 0x47u, 0x3Eu})
        c.lists.clear.add(a);
    parse_map("55:2", c.def_feats, 3);
    parse_map("1:1,9:2,15:3", c.def_levels, 3);
    parse_map("1:1,9:2,15:3", c.off_levels, 3);
    c.knockdown_types[0] = 0x14;
    c.nknock = 1;
    // Applied type-8/type-9 integer[0], mirrored at creature+0xFF5.
    parse_u16_list("3,4,5,6,7", c.helpless_sub, 16, c.nhelpless);
    parse_u16_list("2,8", c.feared_sub, 16, c.nfeared);
    set_type(c.archetype[A_ACROBAT], "RebornAcrobat");
    set_type(c.archetype[A_FORCEUSER], "RebornForceUser");
    set_type(c.archetype[A_FENCER], "RebornFencer");
    set_type(c.archetype[A_BOSS], "RebornBoss");
    set_type(c.archetype[A_MASTER], "reborn_new");
    set_type(c.archetype[A_DESANN], "Desann");
    set_type(c.archetype[A_TAVION], "Tavion");
    Profile& p = c.profiles[0];
    std::strcpy(p.name, "sith_saber");
    p.weapons = (1u << KJA_W_SABER) | (1u << KJA_W_SHORT) | (1u << KJA_W_STAFF);
    const uint32_t cls[] = {3, 4, 5, 11, 12, 13, 14, 15, 16};
    const uint8_t arch[] = {A_FENCER,  A_FORCEUSER, A_ACROBAT,   A_FENCER, A_FORCEUSER,
                            A_ACROBAT, A_FENCER,    A_FORCEUSER, A_ACROBAT};
    for (int i = 0; i < 9; ++i) {
        p.cls[i] = cls[i];
        p.cls_arch[i] = arch[i];
    }
    p.ncls = 9;
    p.gestures[0].ja_power = FP_GRIP;
    p.gestures[0].spell = 29;
    p.ngest = 1;
    const char* types[] = {"stormtrooper", "imperial", "rodian", "weequay", "assassin_droid"};
    for (int i = 0; i < 5; ++i) set_type(c.archetype[A_TROOPER + i], types[i]);
    const char* names[] = {"trooper_blaster", "heavy_repeater", "sniper", "droid_blaster"};
    for (int i = 0; i < 4; ++i) {
        Profile& q = c.profiles[i + 1];
        std::strcpy(q.name, names[i]);
        q.ranged = true;
        q.force_auto = q.kicks = q.template_floor = false;
        q.rank_floor = RANK_CREWMAN;
        q.arch_default = q.arch_boss = uint8_t(i == 2 ? A_RODIAN : i == 3 ? A_DROID : A_TROOPER);
        q.weapons = i == 0   ? ((1u << KJA_W_PISTOL) | (1u << KJA_W_RIFLE))
                    : i == 1 ? ((1u << KJA_W_REPEATER) | (1u << KJA_W_HEAVY))
                    : i == 2 ? (1u << KJA_W_SNIPER)
                             : ((1u << KJA_W_PISTOL) | (1u << KJA_W_RIFLE) | (1u << KJA_W_REPEATER) |
                                (1u << KJA_W_SNIPER) | (1u << KJA_W_HEAVY));
        parse_map(i == 2 ? "1:3,9:4,15:5" : "1:2,9:3,15:4", q.accuracy_levels, 5);
        parse_map(i == 1 ? "1:3,9:4,15:5" : "1:2,9:3,15:4", q.aggression_levels, 5);
        parse_map(i == 2 ? "1:70,9:80,15:90" : "1:40,9:55,15:70", q.cover_levels, 100);
        parse_map("0:1,6:1", q.accuracy_class, 5);
        parse_map("0:1,6:1", q.aggression_class, 5);
        parse_map("1:10,7:10", q.cover_class, 100);
        if (i == 0) {
            q.ncls = 3;
            q.cls[0] = 0;
            q.cls_arch[0] = A_TROOPER;
            q.cls[1] = 1;
            q.cls_arch[1] = A_IMPERIAL;
            q.cls[2] = 2;
            q.cls_arch[2] = A_WEEQUAY;
        }
        if (i == 3) {
            q.classes[0] = 6;
            q.classes[1] = 7;
            q.nclasses = 2;
        }
    }
    const char* melee_names[] = {"melee_blade", "melee_staff", "brawler"};
    const unsigned melee_classes[] = {KJA_W_MELEE, KJA_W_MELEE_STAFF, KJA_W_NONE};
    for (int i = 0; i < 3; ++i) {
        Profile& q = c.profiles[5 + i];
        std::strcpy(q.name, melee_names[i]);
        q.melee = true;
        q.weapons = 1u << melee_classes[i];
        q.force_auto = q.kicks = q.template_floor = q.regular_jumps = false;
        q.arch_default = q.arch_boss = i == 2 ? A_WEEQUAY : A_FENCER;
        q.rank_floor = RANK_LT_JG;
        q.default_style = i == 1 ? SS_STAFF : SS_MEDIUM;
        if (i == 1) q.flurry_style = q.power_style = SS_STAFF;
        parse_u16_list("11,91", q.flurry_feats, 16, q.nflurry);
        parse_u16_list("28,17,83", q.power_feats, 16, q.npower);
        // Baseitems damage flags: bludgeoning=1, piercing=2, slashing=4.
        parse_map(i == 1 ? "1:7,2:7,4:7" : "1:3,2:1,4:2", q.damage_styles, 7);
    }
    c.nprofiles = 11;
    for (int i = 0; i < 3; ++i) {
        Profile& q = c.profiles[8 + i];
        q = c.profiles[4];
        q.nclasses = 0;
        q.ncls = 0;
        std::strcpy(q.name, i == 0 ? "mining_mk1" : i == 1 ? "mining_mk2" : "hk");
        std::strcpy(q.appearance, i == 0   ? "Droid_Mining_Mark_One_*"
                                  : i == 1 ? "Droid_Mining_Mark_Two_*"
                                           : "Droid_NPC_hk50,Droid_NPC_hk51");
        q.arch_default = q.arch_boss = i == 2 ? A_TROOPER : A_DROID;
        q.regular_jumps = false;
        q.body_mode = i == 2 ? 2 : 1;
        q.native_items = true;
        std::strcpy(q.native_idle, i == 2 ? "g6r1" : "cpause1");
        std::strcpy(q.native_fire, i == 2 ? "b6a1" : "b0a1");
        std::strcpy(q.native_move, i == 2 ? "walk" : "cwalk");
        if (i < 2) {
            q.cover_levels = LevelMap{};
            q.cover_class = LevelMap{};
            q.strafe_ms = 0;
        }
    }
}
// Applies one key of the current section. Returns false for an unknown key or a bad value (counted, logged).
inline void apply(Config& c, const char* section, const char* key, const char* v) {
    bool known = true, ok = true;
    uint32_t u = 0;
    float f = 0;
    auto is = [&](const char* k) { return !std::strcmp(key, k); };
    if (!std::strcmp(section, "npc_modes")) {
        known = kja_npcmodes::key(key);
        ok = parse_u32(v, u);
    } else if (!std::strcmp(section, "locomotion")) { // Schema recognition for all strict config consumers
        // Values are consumed by config_LOCO01_v001.h in Runtime::configure; no shared layout change.
        if (is("enabled"))
            ok = parse_u32(v, u) && u <= 1;
        else if (is("in_ms") || is("out_ms") || is("settle_ms"))
            ok = parse_f(v, f) && f >= 0 && f <= 10000;
        else if (is("idle_mps"))
            ok = parse_f(v, f) && f >= .01f && f <= 1.f;
        else if (is("cadence_min") || is("cadence_max"))
            ok = parse_f(v, f) && f >= .05f && f <= 4.f;
        else
            known = false;
    } else if (!std::strcmp(section, "general")) {
        if (is("profiles")) { /* profile sections are discovered by name; kept for documentation */
        } else if (is("slot_min_owned_ms")) {
            ok = parse_u32(v, u) && u <= 60000;
            if (ok) c.slot_min_owned_ms = u;
        } else if (is("slot_distance_margin_m")) {
            ok = parse_f(v, f) && f >= 0.f && f <= 40.f;
            if (ok) c.slot_distance_margin_m = f;
        } else if (is("spskill")) {
            ok = parse_u32(v, u) && u <= 3;
            if (ok) c.spskill = uint8_t(u);
        } else if (is("release_actions"))
            ok = parse_set(v, c.lists.release);
        else if (is("effect_keep_actions"))
            ok = parse_set(v, c.lists.effect_keep);
        else if (is("cast_keep_actions"))
            ok = parse_set(v, c.lists.cast_keep);
        else if (is("native_defer_actions"))
            ok = parse_set(v, c.lists.native_defer);
        else if (is("clear_actions"))
            ok = parse_set(v, c.lists.clear);
        else if (is("saber_defense_feats"))
            ok = parse_map(v, c.def_feats, 3);
        else if (is("saber_defense_levels"))
            ok = parse_map(v, c.def_levels, 3);
        else if (is("saber_offense_feats"))
            ok = parse_map(v, c.off_feats, 3);
        else if (is("saber_offense_levels"))
            ok = parse_map(v, c.off_levels, 3);
        else if (is("defense_rank_step")) {
            ok = parse_u32(v, u) && u <= 3;
            if (ok) c.defense_rank_step = int(u);
        } else
            known = false;
    } else if (!std::strcmp(section, "effects")) {
        if (is("knockdown_types"))
            ok = parse_u16_list(v, c.knockdown_types, 8, c.nknock);
        else if (is("helpless_types"))
            ok = parse_u16_list(v, c.helpless_sub, 16, c.nhelpless);
        else if (is("helpless_status_subtypes")) {
            if (*skip(v)) ok = parse_u16_list(v, c.helpless_sub, 16, c.nhelpless);
        } // old empty placeholder keeps defaults
        else if (is("feared_types"))
            ok = parse_u16_list(v, c.feared_sub, 16, c.nfeared);
        else if (is("feared_status_subtypes")) {
            if (*skip(v)) ok = parse_u16_list(v, c.feared_sub, 16, c.nfeared);
        } else if (is("slowed_types"))
            ok = parse_u16_list(v, c.slowed_types, 8, c.nslow);
        else if (is("hasted_types"))
            ok = parse_u16_list(v, c.hasted_types, 8, c.nhaste);
        else if (is("slow_scale")) {
            ok = parse_f(v, f) && f >= .1f && f <= 1.f;
            if (ok) c.slow_scale = f;
        } else if (is("haste_scale")) {
            ok = parse_f(v, f) && f >= 1.f && f <= 3.f;
            if (ok) c.haste_scale = f;
        } else if (is("k2_knockdown_throw")) {
            ok = parse_u32(v, u) && u <= 1000;
            if (ok) c.k2_knockdown_throw = u;
        } else if (is("player_crush_status")) {
            ok = parse_u32(v, u) && u <= 255;
            if (ok) c.player_crush_status = uint16_t(u);
        } else if (is("push_knockback")) {
            uint32_t t[4]{};
            int n = 0;
            ok = each(v,
                      [&](const char* k) {
                          uint32_t a;
                          if (n >= 4 || !parse_u32(k, a) || a > 1000) return false;
                          t[n++] = a;
                          return true;
                      }) &&
                 n == 4;
            if (ok)
                for (int i = 0; i < 4; ++i) c.push_knockback[i] = t[i];
        } else
            known = false;
    } else if (!std::strcmp(section, "archetypes")) {
        const int a = arch_index(key);
        if (a < 0)
            known = false;
        else {
            ok = *v && std::strlen(v) < KJA_NPC_TYPE_LEN && whitelisted(v);
            if (ok) set_type(c.archetype[a], v);
        }
    } else if (!std::strncmp(section, "profile.", 8)) {
        const char* name = section + 8;
        int idx = -1;
        for (int i = 0; i < c.nprofiles; ++i)
            if (!std::strcmp(c.profiles[i].name, name)) idx = i;
        if (idx < 0) {
            if (c.nprofiles >= ParsedProfileCap) {
                ++c.bad_values;
                note(c, "too many profiles: ", name);
                return;
            }
            idx = c.nprofiles++;
            c.profiles[idx] = Profile{};
            std::strncpy(c.profiles[idx].name, name, sizeof(c.profiles[idx].name) - 1);
        }
        Profile& p = c.profiles[idx];
        if (is("weapons")) {
            uint32_t m = 0;
            ok = each(v,
                      [&](const char* k) {
                          const uint32_t b = weapon_bit(k);
                          m |= b;
                          return b != 0;
                      }) &&
                 m;
            if (ok) p.weapons = m;
        } else if (is("locomotion")) {
            ok = parse_u32(v, u) && u <= 1;
        } // LOCO01 per-profile opt-out, consumed by Runtime
        else if (is("appearance")) {
            ok = std::strlen(v) < sizeof(p.appearance) && each(v, [](const char*) { return true; });
            if (ok) std::strcpy(p.appearance, v);
        } else if (is("body_mode")) {
            ok = !std::strcmp(v, "legacy") || !std::strcmp(v, "transform") || !std::strcmp(v, "map_or_transform");
            if (ok) p.body_mode = !std::strcmp(v, "transform") ? 1 : !std::strcmp(v, "map_or_transform") ? 2 : 0;
        } else if (is("native_items")) {
            ok = parse_u32(v, u) && u <= 1;
            if (ok) p.native_items = u != 0;
        } else if (is("native_idle") || is("native_fire") || is("native_move")) {
            ok = std::strlen(v) < 33;
            for (const char* a = v; *a; ++a)
                if (!std::isalnum((unsigned char)*a) && *a != '_') ok = false;
            if (ok)
                std::strcpy(is("native_idle") ? p.native_idle : is("native_fire") ? p.native_fire : p.native_move, v);
        } else if (is("native_fire_ms")) {
            ok = parse_u32(v, u) && u >= 50 && u <= 3000;
            if (ok) p.native_fire_ms = u;
        } else if (is("dual_pistols")) {
            ok = parse_u32(v, u) && u <= 1;
            if (ok) p.dual_pistols = u != 0;
        } else if (is("dual_melee")) {
            ok = parse_u32(v, u) && u <= 1;
            if (ok) p.dual_melee = u != 0;
        } else if (is("solid_blades")) {
            ok = parse_u32(v, u) && u <= 1;
            if (ok) p.solid_blades = u != 0;
        } else if (is("solid_blade_force")) {
            ok = parse_u32(v, u) && u <= 1;
            if (ok) p.solid_blade_force = u != 0;
        } else if (is("melee")) {
            ok = parse_u32(v, u) && u <= 1;
            if (ok) p.melee = u != 0;
        } else if (is("form_styles"))
            ok = parse_map(v, p.form_styles, 7);
        else if (is("damage_styles"))
            ok = parse_map(v, p.damage_styles, 7);
        else if (is("flurry_feats"))
            ok = parse_u16_list(v, p.flurry_feats, 16, p.nflurry);
        else if (is("power_feats"))
            ok = parse_u16_list(v, p.power_feats, 16, p.npower);
        else if (is("prefer_power")) {
            ok = parse_u32(v, u) && u <= 1;
            if (ok) p.prefer_power = u != 0;
        } else if (is("flurry_style") || is("power_style")) {
            const int s = style_index(v);
            ok = s >= SS_FAST && s <= SS_STAFF;
            if (ok) {
                if (is("flurry_style"))
                    p.flurry_style = uint8_t(s);
                else
                    p.power_style = uint8_t(s);
            }
        } else if (is("normal_cadence") || is("flurry_cadence") || is("power_cadence")) {
            ok = parse_u32(v, u) && u >= 500 && u <= 1500;
            if (ok) {
                if (is("normal_cadence"))
                    p.normal_cadence = u;
                else if (is("flurry_cadence"))
                    p.flurry_cadence = u;
                else
                    p.power_cadence = u;
            }
        } else if (is("normal_delay_ms") || is("flurry_delay_ms") || is("power_delay_ms")) {
            ok = parse_u32(v, u) && u >= 100 && u <= 3000;
            if (ok) {
                if (is("normal_delay_ms"))
                    p.normal_delay = u;
                else if (is("flurry_delay_ms"))
                    p.flurry_delay = u;
                else
                    p.power_delay = u;
            }
        } else if (is("ranged")) {
            ok = parse_u32(v, u) && u <= 1;
            if (ok) p.ranged = u != 0;
        } else if (is("classes"))
            ok = parse_u16_list(v, p.classes, 16, p.nclasses);
        else if (is("accuracy_levels"))
            ok = parse_map(v, p.accuracy_levels, 5);
        else if (is("aggression_levels"))
            ok = parse_map(v, p.aggression_levels, 5);
        else if (is("cover_levels"))
            ok = parse_map(v, p.cover_levels, 100);
        else if (is("accuracy_class"))
            ok = parse_map(v, p.accuracy_class, 5);
        else if (is("aggression_class"))
            ok = parse_map(v, p.aggression_class, 5);
        else if (is("cover_class"))
            ok = parse_map(v, p.cover_class, 100);
        else if (is("regular_jumps")) {
            ok = parse_u32(v, u) && u <= 1;
            if (ok) p.regular_jumps = u != 0;
        } else if (is("strafe_ms")) {
            ok = parse_u32(v, u) && u <= 3000;
            if (ok) p.strafe_ms = u;
        } else if (is("tactics_ms")) {
            ok = parse_u32(v, u) && u >= 250 && u <= 10000;
            if (ok) p.tactics_ms = u;
        } else if (is("cover_radius_cm")) {
            ok = parse_u32(v, u) && u >= 50 && u <= 800;
            if (ok) p.cover_radius_cm = u;
        } else if (is("tag")) {
            ok = std::strlen(v) < sizeof(p.tag);
            if (ok) std::strcpy(p.tag, v);
        } else if (is("archetype_by_class")) {
            Profile t = p;
            t.ncls = 0;
            ok = each(v, [&](const char* k) {
                const char* col = std::strchr(k, ':');
                if (!col || t.ncls >= 24) return false;
                char a[16]{};
                const size_t n = size_t(col - k);
                if (n >= sizeof(a)) return false;
                memcpy(a, k, n);
                uint32_t cl;
                const int ar = arch_index(col + 1);
                if (!parse_u32(a, cl) || ar < 0) return false;
                t.cls[t.ncls] = cl;
                t.cls_arch[t.ncls] = uint8_t(ar);
                ++t.ncls;
                return true;
            });
            if (ok) {
                std::memcpy(p.cls, t.cls, sizeof(p.cls));
                std::memcpy(p.cls_arch, t.cls_arch, sizeof(p.cls_arch));
                p.ncls = t.ncls;
            }
        } else if (is("archetype_default")) {
            const int a = arch_index(v);
            ok = a >= 0;
            if (ok) p.arch_default = uint8_t(a);
        } else if (is("archetype_boss")) {
            const int a = arch_index(v);
            ok = a >= 0;
            if (ok) p.arch_boss = uint8_t(a);
        } else if (is("boss_level_delta")) {
            ok = parse_u32(v, u) && u <= 50;
            if (ok) p.boss_level_delta = u;
        } else if (is("rank_floor")) {
            const int r = rank_index(v);
            ok = r >= 0;
            if (ok) p.rank_floor = uint8_t(r);
        } else if (is("npc_template_floor")) {
            ok = parse_u32(v, u) && u <= 1;
            if (ok) p.template_floor = u != 0;
        } else if (is("stats")) {
            ok = !std::strcmp(v, "template");
            if (ok) p.stats_template = true;
        } else if (is("aggression") || is("evasion") || is("intelligence") || is("reactions") || is("move")) {
            const int k = is("aggression") ? 0 : is("evasion") ? 1 : is("intelligence") ? 2 : is("reactions") ? 3 : 4;
            ok = parse_u32(v, u) && u >= 1 && u <= 5;
            if (ok) {
                p.stats[k] = uint8_t(u);
                p.stats_template = false;
            }
        } else if (is("aggression_low_hp")) {
            ok = parse_u32(v, u) && u >= 1 && u <= 5;
            if (ok) p.aggression_low_hp = uint8_t(u);
        } else if (is("low_hp_percent")) {
            ok = parse_u32(v, u) && u <= 100;
            if (ok) p.low_hp_percent = u;
        } else if (is("default_style")) {
            const int s = style_index(v);
            ok = s >= SS_FAST && s <= SS_STAFF;
            if (ok) p.default_style = uint8_t(s);
        } else if (is("force")) {
            ok = !std::strcmp(v, "auto") || !std::strcmp(v, "none");
            if (ok) p.force_auto = !std::strcmp(v, "auto");
        } else if (is("force_allow")) {
            uint32_t mask = 0;
            if (!std::strcmp(v, "all"))
                mask = 0xffffffffu;
            else if (!std::strcmp(v, "none"))
                mask = 0;
            else {
                ok = *v && each(v, [&](const char* k) {
                    const int pw = power_index(k);
                    if (pw < 0 || !requestable(uint32_t(pw))) return false;
                    mask |= 1u << pw;
                    return true;
                });
            }
            if (ok) p.force_allow = mask;
        } else if (is("gesture_map")) {
            Profile t = p;
            t.ngest = 0;
            ok = each(v, [&](const char* k) {
                const char* col = std::strchr(k, ':');
                if (!col || t.ngest >= 4) return false;
                char a[24]{};
                const size_t n = size_t(col - k);
                if (n >= sizeof(a)) return false;
                memcpy(a, k, n);
                uint32_t sp;
                const int pw = power_index(a);
                if (pw < 0 || !requestable(uint32_t(pw)) || !parse_u32(col + 1, sp) || sp >= kja_force::spell_count)
                    return false;
                t.gestures[t.ngest].ja_power = uint32_t(pw);
                t.gestures[t.ngest].spell = sp;
                ++t.ngest;
                return true;
            });
            if (ok) {
                std::memcpy(p.gestures, t.gestures, sizeof(p.gestures));
                p.ngest = t.ngest;
            }
        } else if (is("force_cooldown_ms")) {
            ok = parse_u32(v, u) && u <= 60000;
            if (ok) p.force_cooldown_ms = u;
        } else if (is("force_refused_cooldown_ms")) {
            ok = parse_u32(v, u) && u <= 60000;
            if (ok) p.force_refused_cooldown_ms = u;
        } else if (is("cast_lease_ms")) {
            ok = parse_u32(v, u) && u >= 100 && u <= 5000;
            if (ok) p.cast_lease_ms = u;
        } else if (is("kicks")) {
            ok = parse_u32(v, u) && u <= 1;
            if (ok) p.kicks = u != 0;
        } else if (is("kick_damage")) {
            ok = !std::strcmp(v, "auto") || !std::strcmp(v, "none");
            if (ok) p.kick_damage_auto = !std::strcmp(v, "auto");
        } else if (is("kick_miss")) {
            ok = !std::strcmp(v, "none") || !std::strcmp(v, "stagger");
            if (ok) p.kick_miss_stagger = !std::strcmp(v, "stagger");
        } else if (is("roll_min_interval_ms")) {
            ok = parse_u32(v, u) && u <= 5000;
            if (ok) p.roll_min_interval_ms = u;
        } else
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
// Parses the whole file text over the defaults. Returns true when no value was rejected.
inline bool parse(const char* text, Config& c, bool reset = true) {
    if (reset) defaults(c);
    char section[48] = "";
    while (text && *text) {
        char line[512];
        size_t n = 0;
        while (text[n] && text[n] != '\n') ++n;
        const size_t m = n < sizeof(line) - 1 ? n : sizeof(line) - 1;
        memcpy(line, text, m);
        line[m] = 0;
        text += n;
        if (*text) ++text;
        // strip comments (';' or '#') and trailing CR/space
        for (char* p = line; *p; ++p)
            if (*p == ';' || *p == '#') {
                *p = 0;
                break;
            }
        size_t L = std::strlen(line);
        while (L && (line[L - 1] == '\r' || line[L - 1] == ' ' || line[L - 1] == '\t')) line[--L] = 0;
        const char* s = skip(line);
        if (!*s) continue;
        if (*s == '[') {
            const char* e = std::strchr(s, ']');
            if (!e || size_t(e - s - 1) >= sizeof(section)) {
                ++c.bad_values;
                section[0] = 0;
                continue;
            }
            memcpy(section, s + 1, size_t(e - s - 1));
            section[e - s - 1] = 0;
            for (char* p = section; *p; ++p) *p = char(std::tolower((unsigned char)*p));
            continue;
        }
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
        memcpy(key, s, k);
        for (char* p = key; *p; ++p) *p = char(std::tolower((unsigned char)*p));
        apply(c, section, key, skip(eq + 1));
    }
    return c.bad_values == 0;
}

// grant planning (design 6.1, 6.2, 7.3) -------------------------------------------------------------------------
inline bool glob(const char* p, const char* s) {
    if (!*p) return !*s;
    if (*p == '*') return glob(p + 1, s) || (*s && glob(p, s + 1));
    return *s && (*p == '?' || std::tolower((unsigned char)*p) == std::tolower((unsigned char)*s)) &&
           glob(p + 1, s + 1);
}
inline bool profile_matches(const Profile& p, uint32_t right_class, uint32_t left_class, const char* tag) {
    if (p.melee != (kja_enemy03::melee_class(right_class)) &&
        !(p.solid_blades && (right_class == KJA_W_MELEE || right_class == KJA_W_MELEE_STAFF)))
        return false;
    if (right_class >= 32 || !(p.weapons & (1u << right_class))) return false;
    if (p.ranged != (right_class >= KJA_W_PISTOL && right_class <= KJA_W_HEAVY)) return false;
    if (left_class != KJA_W_NONE && !(p.dual_pistols && right_class == KJA_W_PISTOL && left_class == KJA_W_PISTOL) &&
        !(p.dual_melee && p.melee && right_class == KJA_W_MELEE && left_class == KJA_W_MELEE))
        return false;
    if (std::strcmp(p.tag, "*")) { // One glob or a comma list of globs
        bool hit = false;
        if (tag)
            each(p.tag, [&](const char* k) {
                if (glob(k, tag)) hit = true;
                return !hit;
            });
        return hit;
    }
    return true;
}
// LABEL restrictions beat class fallbacks; exact LABELs beat wildcard LABELs. No LABEL supplied/readable means only
// legacy profiles can match.
inline int label_specificity(const char* patterns, const char* label) {
    if (!*patterns) return 0;
    if (!label || !*label) return -1;
    int best = -1;
    each(patterns, [&](const char* p) {
        if (glob(p, label)) {
            int literal = 0;
            bool exact = true;
            for (const char* a = p; *a; ++a) {
                if (*a == '*' || *a == '?')
                    exact = false;
                else
                    ++literal;
            }
            const int score = 1024 + (exact ? 256 : 0) + literal;
            if (score > best) best = score;
        }
        return true;
    });
    return best;
}
inline int select_profile(const Config& c, uint32_t right, uint32_t left, const char* tag, const uint32_t* cls,
                          int ncls, const char* appearance = nullptr) {
    int best = -1, score = -1;
    for (int i = 0; i < c.nprofiles; ++i) {
        const auto& p = c.profiles[i];
        if (!profile_matches(p, right, left, tag)) continue;
        bool matches = p.nclasses == 0;
        for (int j = 0; j < p.nclasses; ++j)
            for (int k = 0; k < ncls; ++k)
                if (p.classes[j] == cls[k]) matches = true;
        const int label = label_specificity(p.appearance, appearance);
        if (!matches || label < 0) continue;
        // An explicit creature-tag glob beats a class filter and the catch-all (every shipped profile before
        // echani_duel is tag=*, so their selection is unchanged); LABELs still dominate (>= 1024).
        const int rank = label + (p.nclasses ? 1 : 0) + (std::strcmp(p.tag, "*") ? 2 : 0);
        if (rank > score) {
            best = i;
            score = rank;
        }
    }
    return best;
}
inline int class_value(const LevelMap& m, const uint32_t* cls, int ncls) {
    int v = 0;
    for (int i = 0; i < m.n; ++i)
        for (int j = 0; j < ncls; ++j)
            if (m.key[i] == cls[j] && m.val[i] > v) v = m.val[i];
    return v;
}
// One function for the player and every owned NPC: max over feat tiers and level tiers, clamped 1..3.
inline uint8_t saber_skill(const LevelMap& feats, const LevelMap& levels, uint32_t level, const uint16_t* owned,
                           int nowned) {
    uint8_t v = levels.by_level(level);
    for (int i = 0; i < feats.n; ++i)
        for (int j = 0; j < nowned; ++j)
            if (owned[j] == feats.key[i] && feats.val[i] > v) v = feats.val[i];
    return uint8_t(v < 1 ? 1 : v > 3 ? 3 : v);
}
struct NpcFacts {
    uint32_t cls[8]{};
    int ncls = 0;
    uint32_t level = 1, player_level = 1, damage_flags = 0;
    uint16_t feats[96]{};
    int nfeats = 0;
    bool boss_flag = false;
    uint8_t vert_rank = 0;
    uint8_t known_level[NUM_FP]{}; // known_levels over the creature's HasSpell results
    bool known_gesture[4]{};       // per profile gesture: spell known
};
struct Plan {
    int arch = A_FENCER;
    const Template* tpl = &generic_template;
    char npc_type[KJA_NPC_TYPE_LEN]{};
    bool boss = false;
    uint8_t rank = RANK_LT, style = SS_MEDIUM, styles_known = 0, stats[5]{};
    uint8_t def = 1, off = 1, lev = 1, k2_def = 1, k2_off = 1;
    uint8_t force_level[NUM_FP]{};
    uint32_t force_mask = 0;
    bool kicks = true;
    uint8_t accuracy = 0, cover = 0;
    uint32_t technique = 0, cadence = 1000, delay = 700;
};
inline Plan plan(const Config& c, const Profile& p, const NpcFacts& f, bool stage2_force,
                 bool force_companion = false) {
    Plan r;
    r.boss = f.boss_flag || (f.level >= f.player_level && f.level - f.player_level >= p.boss_level_delta);
    int arch = p.arch_default;
    if (r.boss)
        arch = p.arch_boss;
    else if (f.ncls > 0)
        for (int i = 0; i < p.ncls; ++i)
            if (p.cls[i] == f.cls[0]) {
                arch = p.cls_arch[i];
                break;
            }
    r.arch = arch;
    set_type(r.npc_type, c.archetype[arch][0] ? c.archetype[arch] : "RebornFencer");
    if (const Template* t = find_template(r.npc_type)) r.tpl = t;
    r.rank = uint8_t(r.tpl->rank > p.rank_floor ? r.tpl->rank : p.rank_floor);
    r.style = p.default_style;
    r.styles_known = uint8_t(1u << r.style);
    if (p.stats_template) {
        r.stats[0] = r.tpl->agg;
        r.stats[1] = r.tpl->eva;
        r.stats[2] = r.tpl->intel;
        r.stats[3] = r.tpl->rea;
        r.stats[4] = r.tpl->move;
    } else
        std::memcpy(r.stats, p.stats, 5);
    r.k2_def = saber_skill(c.def_feats, c.def_levels, f.level, f.feats, f.nfeats);
    r.k2_off = saber_skill(c.off_feats, c.off_levels, f.level, f.feats, f.nfeats);
    r.def = r.k2_def;
    r.off = r.k2_off;
    if (p.template_floor) {
        if (r.tpl->def > r.def) r.def = r.tpl->def;
        if (r.tpl->off > r.off) r.off = r.tpl->off;
    }
    r.lev = uint8_t(f.vert_rank > 1 ? (f.vert_rank > 3 ? 3 : f.vert_rank) : 1);
    if (p.template_floor && r.tpl->lev > r.lev) r.lev = r.tpl->lev;
    if (p.force_auto)
        for (int i = 0; i < int(NUM_FP); ++i)
            if (requestable(uint32_t(i))) r.force_level[i] = f.known_level[i];
    if (stage2_force && p.force_auto) {
        for (int g = 0; g < p.ngest; ++g)
            if (f.known_gesture[g]) {
                const uint32_t pw = p.gestures[g].ja_power;
                if (pw < NUM_FP && !r.force_level[pw]) r.force_level[pw] = 1;
            }
        for (int i = 0; i < int(NUM_FP); ++i)
            if (requestable(uint32_t(i)) && r.force_level[i]) r.force_mask |= 1u << i;
    }
    // Apply after both native known-power and native-known gesture mapping. Subtractive only.
    r.force_mask &= p.force_allow;
    for (int i = 0; i < int(NUM_FP); ++i)
        if (requestable(uint32_t(i)) && !(p.force_allow & (1u << i))) r.force_level[i] = 0;
    r.force_level[FP_SABER_DEFENSE] = r.def;
    r.force_level[FP_SABER_OFFENSE] = r.off;
    r.force_level[FP_LEVITATION] = r.lev;
    r.kicks = p.kicks;
    if (p.ranged) {
        // Weapon choice cannot erase native-known, profile-authorized ally powers.
        const bool keep = force_companion && p.force_auto && stage2_force;
        r.def = r.off = r.lev = 0;
        r.kicks = false;
        if (!keep) {
            r.force_mask = 0;
            std::memset(r.force_level, 0, sizeof(r.force_level));
        }
        r.force_level[FP_SABER_DEFENSE] = r.force_level[FP_SABER_OFFENSE] = r.force_level[FP_LEVITATION] = 0;
        auto bound = [](int v, int hi) { return uint8_t(v < 0 ? 0 : v > hi ? hi : v); };
        r.accuracy = bound(p.accuracy_levels.by_level(f.level) + class_value(p.accuracy_class, f.cls, f.ncls), 5);
        r.stats[0] = bound(p.aggression_levels.by_level(f.level) + class_value(p.aggression_class, f.cls, f.ncls), 5);
        if (!r.stats[0]) r.stats[0] = 1;
        r.cover = bound(p.cover_levels.by_level(f.level) + class_value(p.cover_class, f.cls, f.ncls), 100);
        // Ranged actors never acquire Reborn rank/Force floors from the generic template.
        r.rank = p.rank_floor;
    }
    if (p.melee) {
        // Kreia (solid_blades+solid_blade_force) keeps her K2-known requestable powers on a vibroblade (was force=0:
        // Consular with FP but no JA power). Lev, saber throw and kicks stay 0; others unchanged.
        const bool keep = ((p.solid_blades && p.solid_blade_force) || force_companion) && p.force_auto && stage2_force;
        uint8_t lv[NUM_FP];
        std::memcpy(lv, r.force_level, sizeof lv);
        const uint32_t m = r.force_mask;
        r.force_mask = 0;
        r.lev = 0;
        r.kicks = false;
        std::memset(r.force_level, 0, sizeof(r.force_level));
        if (keep) {
            r.force_mask = m;
            for (int i = 0; i < int(NUM_FP); ++i)
                if (requestable(uint32_t(i)) && ((m >> i) & 1u)) r.force_level[i] = lv[i];
        }
        r.rank = p.rank_floor;
        r.boss = false;
        r.force_level[FP_SABER_DEFENSE] = r.def;
        r.force_level[FP_SABER_OFFENSE] = r.off;
        for (int i = 0; i < p.damage_styles.n; ++i)
            if ((f.damage_flags & p.damage_styles.key[i]) && p.damage_styles.val[i]) {
                r.style = p.damage_styles.val[i];
                break;
            }
        auto has = [&](const uint16_t* wanted, int n) {
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < f.nfeats; ++j)
                    if (wanted[i] == f.feats[j]) return true;
            return false;
        };
        const bool flurry = has(p.flurry_feats, p.nflurry), power = has(p.power_feats, p.npower);
        r.technique = power && (p.prefer_power || !flurry) ? kja_enemy03::Power
                      : flurry                             ? kja_enemy03::Flurry
                                                           : kja_enemy03::Normal;
        r.cadence = r.technique == 1 ? p.flurry_cadence : r.technique == 2 ? p.power_cadence : p.normal_cadence;
        r.delay = r.technique == 1 ? p.flurry_delay : r.technique == 2 ? p.power_delay : p.normal_delay;
        if (r.technique == 1)
            r.style = p.flurry_style;
        else if (r.technique == 2)
            r.style = p.power_style;
        // A staff always retains staff geometry/moves; feats still tune its cadence.
        if (p.weapons == (1u << KJA_W_MELEE_STAFF)) r.style = SS_STAFF;
        r.styles_known = uint8_t(1u << r.style);
    }
    // JKA-owned Jedi keep levitation through the weapon profile's Force filter. The actor's native class slots and
    // Force Jump feats already exist in saves.
    if (p.ranged || p.melee)
        for (int i = 0; i < f.ncls; ++i) {
            if (!kja_vert::force_user_class(f.cls[i])) continue;
            r.lev = std::clamp<uint8_t>(f.vert_rank, 1, 3);
            r.force_level[FP_LEVITATION] = r.lev;
            break;
        }
    return r;
}
} // namespace kja_enemy_cfg
