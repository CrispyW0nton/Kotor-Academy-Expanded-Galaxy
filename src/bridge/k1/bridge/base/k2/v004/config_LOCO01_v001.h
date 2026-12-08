#pragma once
#include "../../protocol/kja_loco_LOCO01_v001.h"
#include <string>
#include <vector>
#include <cstdlib>
#include <cctype>
namespace kja_loco {
struct Profile {
    std::string name;
    bool enabled = true;
};
struct Settings {
    Config config;
    std::vector<Profile> profiles;
    bool enabled(const char* name) const {
        for (auto p = profiles.rbegin(); p != profiles.rend(); ++p)
            if (p->name == name) return p->enabled;
        return true;
    }
};
inline std::string trim(std::string x) {
    const auto b = x.find_first_not_of(" \t\r");
    if (b == std::string::npos) return {};
    return x.substr(b, x.find_last_not_of(" \t\r") - b + 1);
}
inline std::string lower(std::string x) {
    for (auto& c : x) c = char(std::tolower(static_cast<unsigned char>(c)));
    return x;
}
// Consume only LOCO01 keys from the local input buffer before the existing strict ally parser. Unknown/malformed keys
// remain errors; no FOLLOW02/config schema edit is shipped.
inline bool consume(char* text, Settings& out) {
    out = Settings{};
    std::string section;
    bool ok = true;
    for (char* line = text; *line;) {
        char* end = line;
        while (*end && *end != '\n') ++end;
        std::string s(line, size_t(end - line));
        s = trim(s.substr(0, s.find_first_of(";#")));
        bool erase = false;
        if (!s.empty() && s[0] == '[') {
            auto close = s.find(']');
            section = close == std::string::npos ? "" : lower(trim(s.substr(1, close - 1)));
            erase = section == "locomotion";
        } else if (!s.empty()) {
            const auto eq = s.find('=');
            const auto key = lower(trim(s.substr(0, eq)));
            const bool own = section == "locomotion" || (section.rfind("profile.", 0) == 0 && key == "locomotion");
            if (own) {
                erase = true;
                if (eq == std::string::npos)
                    ok = false;
                else {
                    auto value = trim(s.substr(eq + 1));
                    char* tail = nullptr;
                    const double v = std::strtod(value.c_str(), &tail);
                    bool valid = tail != value.c_str() && !*tail && std::isfinite(v);
                    auto& c = out.config;
                    if (section != "locomotion") {
                        valid = valid && (v == 0 || v == 1);
                        if (valid) out.profiles.push_back({section.substr(8), v != 0});
                    } else if (key == "enabled") {
                        valid = valid && (v == 0 || v == 1);
                        if (valid) c.enabled = v != 0;
                    } else if (key == "in_ms" || key == "out_ms" || key == "settle_ms") {
                        valid = valid && v >= 0 && v <= 10000;
                        if (valid) (key == "in_ms" ? c.in_s : key == "out_ms" ? c.out_s : c.settle_s) = v * .001;
                    } else if (key == "idle_mps") {
                        valid = valid && v >= .01 && v <= 1;
                        if (valid) c.idle_mps = float(v);
                    } else if (key == "cadence_min" || key == "cadence_max") {
                        valid = valid && v >= .05 && v <= 4;
                        if (valid) (key == "cadence_min" ? c.cadence_min : c.cadence_max) = float(v);
                    } else
                        valid = false;
                    ok = ok && valid;
                }
            }
        }
        if (erase)
            for (char* p = line; p < end; ++p) *p = ' ';
        line = *end ? end + 1 : end;
    }
    ok = ok && out.config.cadence_min <= out.config.cadence_max;
    if (!ok) out.config.enabled = false;
    return ok;
}
}
