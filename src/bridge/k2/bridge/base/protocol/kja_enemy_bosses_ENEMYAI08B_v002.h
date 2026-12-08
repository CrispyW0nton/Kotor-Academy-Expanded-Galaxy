#pragma once
// Bounded source-only encounter inventory and native-HP-floor policy. No engine ABI.
#include "kja_enemy_behaviour_ENEMYAI05_v002.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <sstream>
#include <set>
#include <cctype>
namespace kja_e08b {
constexpr unsigned BossCap = 160, TurnCap = 66, FlyCap = 32, FamilyCap = 9;
struct Identity {
    char family[32]{}, module[32]{}, tag[32]{};
    unsigned appearance = 0;
    bool floor = false;
    unsigned family_index = 0;
};
struct Config {
    bool enabled = false, observe = true, floor_guard = true, turned_enabled = false;
    unsigned bad = 0, nboss = 0, nturned = 0, nfly = 0;
    Identity bosses[BossCap]{}, turned[TurnCap]{}, flyers[FlyCap]{};
};
inline std::string trim(std::string s) {
    auto a = s.find_first_not_of(" \t\r\n");
    return a == s.npos ? std::string{} : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
inline std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
inline bool token(const std::string& s) {
    if (s.empty() || s.size() > 31) return false;
    for (char c : s)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') return false;
    return true;
}
inline bool copy(char (&b)[32], const std::string& s) {
    if (!token(s)) return false;
    std::memcpy(b, s.c_str(), s.size() + 1);
    return true;
}
inline bool number(const std::string& s, unsigned& n) {
    if (s.empty()) return false;
    unsigned x = 0;
    for (char c : s) {
        if (c < '0' || c > '9' || x > 6553) return false;
        x = x * 10 + unsigned(c - '0');
        if (x > 65535) return false;
    }
    n = x;
    return true;
}
inline bool boolean(const std::string& s, bool& b) {
    if (s != "0" && s != "1") return false;
    b = s == "1";
    return true;
}
inline bool parse(const char* text, Config& c) {
    c = Config{};
    std::istringstream in(text ? text : "");
    std::string s, section;
    Identity* row = nullptr;
    std::set<std::string> sections, keys;
    while (std::getline(in, s)) {
        s = trim(s.substr(0, s.find_first_of(";#")));
        if (s.empty()) continue;
        if (s.front() == '[' && s.back() == ']') {
            section = lower(s.substr(1, s.size() - 2));
            row = nullptr;
            keys.clear();
            if (!sections.insert(section).second) {
                ++c.bad;
                continue;
            }
            if (section.compare(0, 5, "boss.") == 0) {
                if (c.nboss < BossCap)
                    row = &c.bosses[c.nboss++];
                else
                    ++c.bad;
            } else if (section.compare(0, 7, "turned.") == 0) {
                if (c.nturned < TurnCap)
                    row = &c.turned[c.nturned++];
                else
                    ++c.bad;
            } else if (section.compare(0, 6, "flyer.") == 0) {
                if (c.nfly < FlyCap)
                    row = &c.flyers[c.nfly++];
                else
                    ++c.bad;
            } else if (section != "general")
                ++c.bad;
            continue;
        }
        auto at = s.find('=');
        if (at == s.npos) {
            ++c.bad;
            continue;
        }
        auto key = lower(trim(s.substr(0, at))), value = lower(trim(s.substr(at + 1)));
        if (!keys.insert(key).second) {
            ++c.bad;
            continue;
        }
        bool ok = false;
        if (section == "general") {
            if (key == "enabled")
                ok = boolean(value, c.enabled);
            else if (key == "turned")
                ok = boolean(value, c.turned_enabled);
            else if (key == "observe")
                ok = boolean(value, c.observe);
            else if (key == "floor_guard")
                ok = boolean(value, c.floor_guard);
        } else if (row) {
            if (key == "family")
                ok = copy(row->family, value);
            else if (key == "module")
                ok = copy(row->module, value);
            else if (key == "tag")
                ok = copy(row->tag, value);
            else if (key == "appearance")
                ok = number(value, row->appearance);
            else if (key == "floor")
                ok = boolean(value, row->floor);
        }
        if (!ok) ++c.bad;
    }
    for (unsigned k = 0; k < c.nboss; ++k)
        if (!c.bosses[k].family[0] || !c.bosses[k].module[0] || !c.bosses[k].tag[0]) ++c.bad;
    char names[FamilyCap][32]{};
    unsigned nf = 0;
    for (unsigned i = 0; i < c.nboss; ++i) {
        auto& r = c.bosses[i];
        unsigned f = 0;
        for (; f < nf; ++f)
            if (!std::strcmp(names[f], r.family)) break;
        if (f == nf) {
            if (nf >= FamilyCap) {
                ++c.bad;
                continue;
            }
            std::strcpy(names[nf++], r.family);
        }
        r.family_index = f;
        for (unsigned j = 0; j < i; ++j)
            if (r.appearance == c.bosses[j].appearance && !std::strcmp(r.module, c.bosses[j].module) &&
                !std::strcmp(r.tag, c.bosses[j].tag))
                ++c.bad;
    }
    if (c.bad) c.enabled = false;
    return c.bad == 0;
}
inline bool equal(const char* a, const char* b) {
    if (!a || !b) return false;
    for (; *a && *b; ++a, ++b)
        if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b))) return false;
    return *a == *b;
}
inline int match(const Config& c, const char* module, const char* tag, unsigned appearance) {
    if (!c.enabled) return -1;
    for (unsigned k = 0; k < c.nboss; ++k) {
        const auto& r = c.bosses[k];
        if (r.appearance == appearance && equal(r.module, module) && equal(r.tag, tag)) return int(k);
    }
    return -1;
}
inline unsigned families(const Config& c) {
    std::set<std::string> s;
    for (unsigned i = 0; i < c.nboss; ++i) s.insert(c.bosses[i].family);
    return unsigned(s.size());
}
enum Phase : unsigned { Script = 0, Combat = 1, Floor = 2, Dead = 3, Neutral = 4 };
struct Observe {
    int hp = 0;
    bool hostile = false, min1 = false, scripted = false, commandable = true, dialogue = false, echani = false;
};
inline Phase phase(const Observe& o) {
    if (o.hp <= 0) return Dead;
    if (o.scripted || !o.commandable || o.dialogue) return Script;
    if (o.min1 && o.hp == 1) return Floor;
    return o.hostile ? Combat : Neutral;
}
inline const char* cause(Phase p) {
    return p == Script   ? "native_script"
           : p == Floor  ? "native_hp_floor"
           : p == Dead   ? "native_dead"
           : p == Combat ? "native_hostile"
                         : "native_neutral";
}
inline bool yield_floor(const Config& c, const Identity& r, const Observe& o) {
    return c.enabled && c.floor_guard && r.floor && o.hostile && !o.echani && o.min1 && o.hp == 1;
}
// These phase numbers describe observations, never quest globals or authored revival counts. The native script alone
// advances its encounter/plot phase.
struct State {
    uint32_t id = 0, generation = 0, epoch = 0;
    unsigned seen = ~0u;
};

// Insert only at the explicit NONCOMBATANT rule, preserving every earlier rule. New rows remain inert until the native
// adapter supplies an actually hostile exact identity. The existing decide capability gate still decides attacks.
inline void marker(unsigned i, char (&out)[24]) {
    std::snprintf(out, sizeof out, "e08b_t%02u", i);
}
inline bool install_turned(const Config& c, kja_eai05_cfg::Config& b) {
    if (!c.enabled || !c.turned_enabled || !c.nturned) return true;
    const int cap = int(sizeof(b.rules) / sizeof(b.rules[0]));
    if (b.nrules + int(c.nturned) > cap) return false;
    int at = -1;
    for (int i = 0; i < b.nrules; ++i)
        if (b.rules[i].brain == kja_eai05::B_NONCOMBATANT && b.rules[i].right == kja_eai05_cfg::RIGHT_NONE) {
            at = i;
            break;
        }
    if (at < 0) return false;
    for (int i = b.nrules - 1; i >= at; --i) b.rules[i + c.nturned] = b.rules[i];
    for (unsigned i = 0; i < c.nturned; ++i) {
        auto& r = b.rules[at + i];
        r = kja_eai05_cfg::Rule{};
        std::strcpy(r.tag, c.turned[i].tag);
        std::strcpy(r.label, "__e08b_inactive__");
        r.right = kja_eai05_cfg::RIGHT_NONE;
        r.brain = kja_eai05::B_RAMMER;
        char m[24]{};
        marker(i, m);
        std::strcpy(r.variant, m);
    }
    b.nrules += int(c.nturned);
    return true;
}
inline bool sync_turned(const Config& c, kja_eai05_cfg::Config& b, const char* const* labels) {
    bool changed = false;
    for (unsigned k = 0; k < c.nturned; ++k) {
        char m[24]{};
        marker(k, m);
        const char* want = c.enabled && c.turned_enabled && labels && labels[k] ? labels[k] : "__e08b_inactive__";
        for (int j = 0; j < b.nrules; ++j)
            if (!std::strcmp(b.rules[j].variant, m)) {
                if (std::strcmp(b.rules[j].label, want)) {
                    std::strncpy(b.rules[j].label, want, sizeof(b.rules[j].label) - 1);
                    b.rules[j].label[sizeof(b.rules[j].label) - 1] = 0;
                    changed = true;
                }
            }
    }
    return changed;
}

} // namespace kja_e08b
