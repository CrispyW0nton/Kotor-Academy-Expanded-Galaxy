#pragma once
// Source-only ENEMYAI06: additive selection, never a capability/plot/area gate override.
#include "../../protocol/kja_enemy_behaviour_ENEMYAI05_v002.h"
#include "../../protocol/kja_enemy_policy_ENEMYAI07_v001.h"
#include "../../protocol/kja_enemy_devices_ENEMYAI08_v001.h"
#include <map>
#include <set>
#include <sstream>
#include <string>
namespace kja_eai06 {
enum Kind { Humanoid, Droid, Floating, Turret, Small, Large, Swarm, Preserve };
inline const char* kinds[] = {"humanoid",    "droid",       "floating", "turret",
                              "small_beast", "large_beast", "swarm",    "preserve"};
inline std::string trim(std::string s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == s.npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
inline std::string lower(std::string s) {
    for (auto& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
struct Config {
    kja_e07::Settings enemyai07{};
    kja_e08::Settings enemyai08{};
    bool enabled = false;
    std::map<unsigned, Kind> rows;
    std::map<std::string, std::string> identities;
    std::map<std::string, std::string> profiles;
    unsigned bad = 0;
};
inline bool parse(const char* text, Config& c) {
    c = {};
    std::istringstream in(text ? text : "");
    std::string line, section;
    while (std::getline(in, line)) {
        line = trim(line.substr(0, line.find_first_of(";#")));
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') {
            section = lower(line.substr(1, line.size() - 2));
            continue;
        }
        auto eq = line.find('=');
        if (eq == line.npos) {
            ++c.bad;
            continue;
        }
        auto key = lower(trim(line.substr(0, eq))), value = lower(trim(line.substr(eq + 1)));
        if (section == "general" && key == "enabled") {
            if (value == "1" || value == "0")
                c.enabled = value == "1";
            else
                ++c.bad;
        } else if (section == "enemyai07") {
            uint32_t n = 0;
            float v = 0;
            if (key == "enabled" || key == "rotation") {
                if (value != "0" && value != "1")
                    ++c.bad;
                else if (key == "enabled")
                    c.enemyai07.enabled = value == "1";
                else
                    c.enemyai07.rotation = value == "1";
            } else if (key == "dwell_ms" || key == "long_stun_ms" || key == "uncovered") {
                if (!kja_enemy_cfg::parse_u32(value.c_str(), n) || n > 60000 || ((key != "uncovered") && n < 1500))
                    ++c.bad;
                else if (key == "dwell_ms")
                    c.enemyai07.dwell_ms = n;
                else if (key == "long_stun_ms")
                    c.enemyai07.long_stun_ms = n;
                else
                    c.enemyai07.uncovered = n;
            } else if (key == "distance_margin_m") {
                if (!kja_enemy_cfg::parse_f(value.c_str(), v) || v < 1.f || v > 20.f)
                    ++c.bad;
                else
                    c.enemyai07.distance_margin_m = v;
            } else
                ++c.bad;
        } else if (section == "enemyai08") {
            uint32_t n = 0;
            if (key == "enabled" || key == "devices") {
                if (value != "0" && value != "1")
                    ++c.bad;
                else if (key == "enabled")
                    c.enemyai08.enabled = value == "1";
                else
                    c.enemyai08.devices = value == "1";
            } else if (key == "uncovered") {
                if (!kja_enemy_cfg::parse_u32(value.c_str(), n) || n > 60000)
                    ++c.bad;
                else
                    c.enemyai08.uncovered = n;
            } else
                ++c.bad;
        } else if (section == "identities") {
            auto it = c.identities.find(key);
            if (it != c.identities.end() && it->second != value)
                it->second = "unknown";
            else
                c.identities[key] = value;
        } else if (section == "defaults")
            c.profiles[key] = value;
        else if (section.compare(0, 11, "appearance.") == 0 && key == "kind") {
            uint32_t n = 0;
            int kind = -1;
            for (int k = 0; k < 8; ++k)
                if (value == kinds[k]) kind = k;
            if (kind < 0 || !kja_enemy_cfg::parse_u32(section.c_str() + 11, n) || n > 65535 || c.rows.count(n))
                ++c.bad;
            else
                c.rows[n] = Kind(kind);
        } else
            ++c.bad;
    }
    if (c.bad) c.enabled = false;
    return c.bad == 0;
}
inline Config cfg;
inline Kind kind(unsigned row) {
    auto it = cfg.rows.find(row);
    return it == cfg.rows.end() ? Humanoid : it->second;
}
inline bool pair(unsigned r, unsigned l) {
    return (r == KJA_W_PISTOL && l == KJA_W_PISTOL) || (r == KJA_W_MELEE && l == KJA_W_MELEE) ||
           ((r == KJA_W_SABER || r == KJA_W_SHORT) && (l == KJA_W_SABER || l == KJA_W_SHORT));
}
inline const char* archetype(unsigned row, const kja_eai05_cfg::Facts& f) {
    switch (kind(row)) {
        case Droid: return f.right == kja_eai05_cfg::RIGHT_RANGED ? "droid_ranged" : "droid_melee";
        case Floating: return "floating_droid";
        case Turret: return "turret";
        case Small: return "small_beast";
        case Large: return "large_beast";
        case Swarm: return "swarm";
        default:
            return f.right == kja_eai05_cfg::RIGHT_RANGED ? "blaster_humanoid"
                   : (f.armed_class == KJA_W_SABER || f.armed_class == KJA_W_SHORT || f.armed_class == KJA_W_STAFF)
                       ? "saber_force"
                       : "melee_humanoid";
    }
}
inline void prepare(unsigned row, kja_eai05_cfg::Facts& f) {
    if (!cfg.enabled) return;
    const Kind k = kind(row);
    if (k == Humanoid || k == Preserve) return;
    // Existing exact LABEL rules still win; family only fills unknown-label classification.
    std::strcpy(f.family, k == Droid || k == Floating || k == Turret ? "droid_enemyai06" : "creature_enemyai06");
}
// Preserve every existing match; only recognized, supported two-hand combinations which the legacy selector rejects may
// omit the offhand for profile selection. The authoritative loadout (both real items) is still published unchanged.
inline int select_profile(const kja_enemy_cfg::Config& ai, const kja_eai05_cfg::Config& behaviour, unsigned row,
                          unsigned right, unsigned left, const char* tag, const uint32_t* classes, int nclasses,
                          const char* label) {
    const int legacy = kja_enemy_cfg::select_profile(ai, right, left, tag, classes, nclasses, label);
    if (legacy >= 0 || !cfg.enabled || kind(row) != Humanoid || !pair(right, left)) return legacy;
    kja_eai05_cfg::Facts f;
    std::strncpy(f.label, label ? label : "", sizeof(f.label) - 1);
    if (kja_eai05_cfg::nonhumanoid(behaviour, f)) return legacy;
    return kja_enemy_cfg::select_profile(ai, right, KJA_W_NONE, tag, classes, nclasses, label);
}
inline kja_eai05_cfg::Decision finish(unsigned row, const kja_eai05_cfg::Facts& f, const kja_enemy_cfg::Config& ai,
                                      kja_eai05_cfg::Decision d, unsigned right, unsigned left) {
    if (!cfg.enabled || kind(row) == Preserve) return d;
    if (d.kind == kja_eai05_cfg::D_UNCHANGED && d.profile >= 0 && kind(row) == Humanoid && pair(right, left) &&
        !kja_enemy_cfg::profile_matches(ai.profiles[d.profile], right, left, f.tag)) {
        d.reason = "enemyai06_pair";
        d.pick.fallback = true;
    }
    // Only genuinely unmatched rules use the new defaults. Explicit tuned rules, STANDOFF and NONCOMBATANT remain
    // intact; capability is never fabricated.
    if (d.pick.fallback && d.kind == kja_eai05_cfg::D_RANGED) {
        const auto it = cfg.profiles.find(archetype(row, f));
        if (it != cfg.profiles.end()) {
            const int p = kja_eai05_cfg::profile_named(ai, it->second.c_str());
            if (p >= 0 && ai.profiles[p].ranged) d.profile = p;
        }
    }
    if (d.pick.fallback && d.kind == kja_eai05_cfg::D_BRAIN && f.melee_live != 0 &&
        d.pick.brain != kja_eai05::B_STANDOFF && d.pick.brain != kja_eai05::B_NONCOMBATANT) {
        const auto it = cfg.profiles.find(archetype(row, f));
        if (it != cfg.profiles.end())
            for (unsigned b = 1; b < kja_eai05::B_COUNT; ++b)
                if (it->second == kja_eai05::brain_name(b) && kja_eai05::melee_brain(b) && b != kja_eai05::B_STANDOFF &&
                    b != kja_eai05::B_NONCOMBATANT)
                    d.pick.brain = int(b);
    }
    return d;
}
inline std::string identity(const char* module, unsigned row, const char* tag) {
    auto key = lower(std::string(module ? module : "") + "|" + std::to_string(row) + "|" + (tag ? tag : ""));
    auto it = cfg.identities.find(key);
    return it == cfg.identities.end() ? "unknown" : it->second;
}
} // namespace kja_eai06
