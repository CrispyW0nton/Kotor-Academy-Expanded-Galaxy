#pragma once
#include "kja_equipment_v001.h"
#include <string>
#include <sstream>
#include <set>
#include <map>
#include <array>
#include <algorithm>
#include <cstdlib>
// FORM02 pure policy. No native calls, wire changes, or compiled balance defaults.
namespace kja_form_rules {
enum Shape { none = 0, single = 1, staff = 2, dual = 4, single_left = 8, mixed = 16 };
inline const char* name(Shape s) {
    switch (s) {
        case single: return "single";
        case single_left: return "single_left";
        case staff: return "staff";
        case dual: return "dual";
        case mixed: return "mixed";
        default: return "none";
    }
}
inline bool one(unsigned c) {
    return c == KJA_W_SABER || c == KJA_W_SHORT;
}
inline Shape classify(unsigned r, unsigned l) {
    if (one(r) && l == KJA_W_NONE) return single;
    if (r == KJA_W_NONE && one(l)) return single_left;
    if ((r == KJA_W_STAFF && l == KJA_W_NONE) || (l == KJA_W_STAFF && r == KJA_W_NONE)) return staff;
    if ((one(r) && (one(l) || l == KJA_W_MELEE)) || (one(l) && r == KJA_W_MELEE)) return dual;
    return one(r) || one(l) || r == KJA_W_STAFF || l == KJA_W_STAFF ? mixed : none;
}
inline bool pair(unsigned r, unsigned l) {
    return r == KJA_W_SABER && l == KJA_W_SABER;
}
inline unsigned permission(Shape s) {
    return s == single_left ? 1 : s == mixed ? 4 : unsigned(s);
}
enum Profile { automatic, swing, tempo };
inline const char* profile_name(Profile p) {
    return p == tempo ? "tempo" : p == swing ? "swing" : "auto";
}
enum Term {
    attack,
    attack_main,
    attack_offhand,
    pair_attack_main,
    damage,
    defense,
    deflection,
    force_saves,
    speed_attack,
    speed_attack_main,
    speed_damage,
    soresu_damage,
    term_count
};
inline const char* term_name(int t) {
    static const char* names[] = {"attack",       "attack_main",       "attack_offhand", "pair_attack_main",
                                  "damage",       "defense",           "deflection",     "force_saves",
                                  "speed_attack", "speed_attack_main", "speed_damage",   "soresu_damage"};
    return names[t];
}
struct Table {
    unsigned mask[7]{}, stances[7]{};
    bool valid = false, legacy = true, buffs = false, soresu_stack = false;
    Profile profile = automatic;
    int terms[2][2][term_count]{};
    bool suspend_none = false, restore = false, announce = false, defer = false;
    unsigned settle_ms = 0;
};
inline std::string trim(std::string s) {
    auto a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
inline bool integer(const std::string& s, int& n) {
    if (s.empty()) return false;
    size_t i = (s[0] == '-' || s[0] == '+') ? 1 : 0;
    if (i == s.size() || s.size() > 7) return false;
    for (; i < s.size(); ++i)
        if (s[i] < '0' || s[i] > '9') return false;
    n = std::atoi(s.c_str());
    return true;
}
inline bool mask_value(const std::string& v, unsigned& mask) {
    mask = 0;
    if (v == "none") return true;
    if (v.empty() || v.back() == ',') return false;
    std::istringstream in(v);
    std::string s;
    while (std::getline(in, s, ',')) {
        s = trim(s);
        unsigned m = s == "single" ? 1 : s == "staff" ? 2 : s == "dual" ? 4 : 0;
        if (!m || (mask & m)) return false;
        mask |= m;
    }
    return true;
}
inline bool parse(const std::string& text, Table& output, std::string& error) {
    Table t;
    std::set<std::string> sections, keys;
    std::string section, line;
    unsigned seen = 0, stance_seen = 0;
    auto reject = [&](const char* why) {
        error = why;
        return false;
    };
    if (text.size() > 16384 || text.find('\0') != std::string::npos) return reject("size_or_nul");
    std::istringstream in(text);
    while (std::getline(in, line)) {
        line = trim(line.substr(0, line.find_first_of(";#")));
        if (line.empty()) continue;
        if (line.front() == '[') {
            if (line.back() != ']') return reject("section");
            section = line.substr(1, line.size() - 2);
            if (section != "forms" && section != "stances" && section != "style_buffs" && section != "behavior")
                return reject("unknown_section");
            if (!sections.insert(section).second) return reject("duplicate_section");
            continue;
        }
        auto eq = line.find('=');
        if (section.empty() || eq == std::string::npos) return reject("key_equals_value");
        auto k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
        if (!keys.insert(section + "." + k).second) return reject("duplicate_key");
        if (section == "forms" || section == "stances") {
            int f = 0;
            unsigned m = 0;
            if (k.size() != 3 || !integer(k, f) || f < 258 || f > 264 || !mask_value(v, m)) return reject("form_mask");
            if (section == "forms") {
                t.mask[f - 258] = m;
                seen |= 1u << (f - 258);
            } else {
                t.stances[f - 258] = m;
                stance_seen |= 1u << (f - 258);
            }
            continue;
        }
        int n = 0;
        if (section == "behavior") {
            if (k == "no_saber") {
                if (v != "suspend" && v != "drop") return reject("no_saber");
                t.suspend_none = v == "suspend";
            } else if (k == "settle_ms") {
                if (!integer(v, n) || n < 0 || n > 2000) return reject("settle_ms");
                t.settle_ms = unsigned(n);
            } else {
                if (!integer(v, n) || (n != 0 && n != 1)) return reject("boolean");
                if (k == "restore_on_single")
                    t.restore = n != 0;
                else if (k == "announce_style")
                    t.announce = n != 0;
                else if (k == "defer_in_inventory")
                    t.defer = n != 0;
                else
                    return reject("unknown_behavior");
            }
            continue;
        }
        if (k == "enabled") {
            if (!integer(v, n) || (n != 0 && n != 1)) return reject("boolean");
            t.buffs = n != 0;
            continue;
        }
        if (k == "profile") {
            if (v != "auto" && v != "swing" && v != "tempo") return reject("profile");
            t.profile = v == "auto" ? automatic : v == "swing" ? swing : tempo;
            continue;
        }
        if (k == "soresu_mode") {
            if (v != "replace" && v != "stack") return reject("soresu_mode");
            t.soresu_stack = v == "stack";
            continue;
        }
        auto a = k.find('.'), b = a == std::string::npos ? a : k.find('.', a + 1);
        if (a == std::string::npos || b == std::string::npos) return reject("style_key");
        auto p = k.substr(0, a), s = k.substr(a + 1, b - a - 1), term = k.substr(b + 1);
        int ix = -1;
        for (int i = 0; i < term_count; ++i)
            if (term == term_name(i)) ix = i;
        if ((p != "swing" && p != "tempo") || (s != "dual" && s != "staff") || ix < 0 ||
            (s == "staff" && ix == pair_attack_main))
            return reject("style_key");
        int limit = (ix == damage || ix >= speed_attack) ? 5 : ix == force_saves ? 0 : 10;
        if (!integer(v, n) || n < -limit || n > limit) return reject("style_range");
        t.terms[p == "tempo"][s == "staff"][ix] = n;
    }
    if (seen != 127) return reject("need_all_seven_forms");
    for (int i = 0; i < 7; ++i) {
        if (!(stance_seen & (1u << i))) t.stances[i] = t.mask[i];
        if (t.stances[i] & ~t.mask[i]) return reject("stance_subset");
    }
    t.legacy = sections.count("style_buffs") == 0 && sections.count("behavior") == 0;
    t.valid = true;
    output = t;
    error.clear();
    return true;
}
inline bool weapon_form(unsigned f) {
    return f >= 258 && f <= 264;
}
inline bool allowed(const Table& t, unsigned f, Shape s) {
    return !t.valid || !weapon_form(f) || (t.mask[f - 258] & permission(s)) != 0;
}
enum Decision { pass, refuse, cancel, suspend };
inline Decision decide(const Table& t, bool enabled, bool readable, bool activation, unsigned f, Shape s) {
    if (!enabled || !readable || !t.valid || !weapon_form(f)) return pass;
    // FORM01 treated saber+melee/other mixed setups as unsupported, not dual.
    if (s == none && t.suspend_none) return activation ? pass : suspend;
    if (allowed(t, f, s)) return pass;
    return activation ? refuse : cancel;
}
inline Shape classify_for(const Table& t, unsigned r, unsigned l) {
    Shape s = classify(r, l);
    if (t.legacy && ((s == dual && !(one(r) && one(l))) || s == mixed)) return none;
    return s;
}
inline Profile choose_profile(const Table& t, Shape s, bool live, bool tempo_active, bool offhand_active) {
    return t.profile != automatic                                        ? t.profile
           : (!live || (tempo_active && (s != staff || offhand_active))) ? tempo
                                                                         : swing;
}
struct Setup {
    Shape shape = none;
    bool pair = false;
    bool operator==(const Setup& o) const { return shape == o.shape && pair == o.pair; }
    bool operator!=(const Setup& o) const { return !(*this == o); }
};
struct Settler {
    Setup pending{}, settled{};
    uint64_t since = 0;
    bool seen = false, valid = false, inventory = false;
    void reset() { *this = Settler{}; }
    bool update(Setup s, uint64_t now, const Table& t, bool gui) {
        if (!seen || s != pending) {
            pending = s;
            since = now;
            seen = true;
        }
        bool closing = inventory && !gui;
        inventory = gui;
        if (gui && t.defer) return false;
        // Closing the inventory evaluates the final setup once; no intermediate action.
        if (!(closing && t.defer) && now - since < t.settle_ms) return false;
        settled = pending;
        valid = true;
        return true;
    }
};
inline std::string identity(bool pc, int npc, const std::string& tag) {
    if (pc) return "PC";
    if (npc >= 0 && npc < 12) return "NPC:" + std::to_string(npc);
    return tag.empty() ? std::string() : "TAG:" + tag;
}
struct Memory {
    std::map<std::string, unsigned> forms;
    unsigned get(const std::string& key) const {
        auto i = forms.find(key);
        return i == forms.end() ? 0 : i->second;
    }
    void remember(const std::string& key, unsigned form) {
        if (!key.empty() && weapon_form(form)) forms[key] = form;
    }
    void forget(const std::string& key) { forms.erase(key); }
};
}
