#pragma once
// Pure RED contract. No engine pointers, health mutation or random rolls.
#include <algorithm>
#include <cstdint>
#include <string>
#include "kja_protocol.h"
#include "kja_module_core_MOD01b_v001.h"
namespace kja_souls01 {
inline std::string trim(std::string s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
// Narrow TOML gate reader. Only literal integer 0/1 in [kja]; malformed/duplicate gates fail closed.
inline bool key_enabled(const std::string& text, const char* key) {
    bool in = false, found = false, on = false;
    size_t start = 0;
    while (start < text.size()) {
        const auto end = text.find('\n', start);
        auto s = trim(text.substr(start, end - start));
        start = end == std::string::npos ? text.size() : end + 1;
        s = trim(s.substr(0, s.find('#')));
        if (s.empty()) continue;
        if (s[0] == '[') {
            in = s == "[kja]";
            continue;
        }
        if (!in) continue;
        const auto eq = s.find('=');
        if (eq == std::string::npos) continue;
        if (trim(s.substr(0, eq)) != key) continue;
        if (found) return false;
        found = true;
        const auto value = trim(s.substr(eq + 1));
        if (value != "0" && value != "1") return false;
        on = value == "1";
    }
    return found && on;
}
// Canonical key, including a malformed/duplicate OFF result, overrides both legacy gates.
inline bool has_key(const std::string& text, const char* key) {
    bool in = false;
    size_t start = 0;
    while (start < text.size()) {
        const auto end = text.find('\n', start);
        auto s = trim(text.substr(start, end - start));
        start = end == std::string::npos ? text.size() : end + 1;
        s = trim(s.substr(0, s.find('#')));
        if (s.empty()) continue;
        if (s[0] == '[') {
            in = s == "[kja]";
            continue;
        }
        const auto eq = s.find('=');
        if (in && eq != std::string::npos && trim(s.substr(0, eq)) == key) return true;
    }
    return false;
}
inline bool enabled(const std::string& text) {
    return key_enabled(text, has_key(text, "souls_creatures") ? "souls_creatures" : "souls01");
}
inline bool arena_enabled(const std::string& text) {
    return !has_key(text, "souls_creatures") && key_enabled(text, "souls01_arena_plcaa");
}
inline bool allowed(bool global, bool arena, const char* module) {
    if (global) return true;
    if (!arena || !module) return false;
    return kja_modb::arena_module(module);
}
inline bool evading(uint32_t flags) {
    return (flags & (KJA_JA_ACROBATIC | KJA_JA_IN_AIR | KJA_JA_FORCE_JUMP | KJA_JA_WALL_MOVE)) != 0;
}
inline int scaled(int value, int milli) {
    if (value < 0) return value; // native -1 = absent damage type
    return int(std::min<int64_t>(32767, (int64_t(value) * std::clamp(milli, 1000, 3000) + 500) / 1000));
}
struct Guard {
    uint32_t epoch = 0, area = 0, target = 0, generation = 0;
    double hit_after = 0, knockdown_after = 0;
    void bind(uint32_t e, uint32_t a, uint32_t t, uint32_t g) {
        if (e != epoch || a != area || t != target || g != generation) {
            *this = Guard{};
            epoch = e;
            area = a;
            target = t;
            generation = g;
        }
    }
    bool allow(double now, bool fresh, uint32_t flags, bool down) const {
        return fresh && epoch && area && target && !down && !evading(flags) && now >= hit_after;
    }
    bool can_knockdown(double now) const { return now >= knockdown_after; }
    void applied(double now, bool knocked) {
        hit_after = now + 2500.0; // shared across creatures, simulation time; no repeated heavy hit while getting up
        if (knocked) knockdown_after = now + 4000.0;
    }
};
} // namespace kja_souls01
