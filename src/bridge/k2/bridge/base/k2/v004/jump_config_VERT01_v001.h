#pragma once
#include "../../protocol/kja_vertical_VERT01_v001.h"
#include "../../protocol/kja_acro_WALLACRO01_v001.h"
#include <string>
#include <vector>
#include <set>
#include <sstream>
#include <cstdlib>
namespace kja_vert {
inline std::string trim(std::string s) {
    auto a = s.find_first_not_of(" \t\r");
    if (a == s.npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
}
inline bool resref(const std::string& s) {
    if (s.empty() || s.size() > 16) return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
inline bool scalar(const std::string& s, float& f) {
    char* end = nullptr;
    f = std::strtof(s.c_str(), &end);
    return end != s.c_str() && *end == 0 && std::isfinite(f);
}
inline bool setting(Rules& r, const std::string& key, const std::string& value, bool global) {
    if (key == "no_jump") {
        if (global || r.volume_count >= max_volumes) return false;
        Box b{};
        char extra;
        std::istringstream in(value);
        if (!(in >> b.lo.x >> b.lo.y >> b.lo.z >> b.hi.x >> b.hi.y >> b.hi.z) || (in >> extra)) return false;
        r.volumes[r.volume_count++] = b;
        return valid(r);
    }
    float f;
    if (!scalar(value, f)) return false;
    if (key == "max_force_jump_level") {
        if (f < 0 || f > 3 || f != std::floor(f)) return false;
        (global ? r.global_cap : r.module_cap) = uint32_t(f);
    } else if (key == "mastery_level") {
        if (f < 2 || f > 3 || f != std::floor(f)) return false;
        r.mastery_level = uint32_t(f);
    } else if (key == "safe_landing_only") {
        if (f != 0 && f != 1) return false;
        r.safe_landing_only = uint32_t(f);
    } else if (key == "normal_jump_height_scale")
        r.normal_scale = f;
    else if (key == "ground_tolerance_m")
        r.ground_tolerance = f;
    else if (key == "search_radius_m")
        r.search_radius = f;
    else if (key == "search_step_m")
        r.search_step = f;
    else if (key == "airborne_timeout_ms") {
        if (f < 1 || f > 10000 || f != std::floor(f)) return false;
        r.airborne_timeout_ms = uint32_t(f);
    } else if (key == "landing_depth_m")
        r.landing_depth = f;
    else if (key == "trace_step_s")
        r.trace_step_s = f;
    else if (key == "trace_seconds")
        r.trace_seconds = f;
    else
        return false;
    return valid(r);
}
// The acrobatics caps sit beside the jump caps in the same file and layers, but outside the 820-byte VERT01 Rules ABI
// (JA never needs them; the bridge sends the finished level through FP02 flags).
inline bool acro_key(const std::string& key) {
    return key == "max_acrobatics_level";
}
inline bool acro_setting(kja_acro::Caps& c, const std::string& key, const std::string& value, bool global) {
    float f;
    if (!acro_key(key) || !scalar(value, f) || f < 0 || f > 3 || f != std::floor(f)) return false;
    (global ? c.global_cap : c.module_cap) = uint32_t(f);
    return kja_acro::valid(c);
}
// Whole-file bounded validation, then order-independent global/default/module layers. Malformed files close jumping;
// missing files use the documented conservative defaults. A malformed file also closes acrobatics (caps 0); callers
// without acro keep the old signature.
inline bool load_rules(std::istream& in, const std::string& module, Rules& out, std::string& error,
                       kja_acro::Caps* acro = nullptr) {
    struct Row {
        std::string section, key, value;
    };
    std::vector<Row> rows;
    std::set<std::string> seen;
    std::string line, section;
    unsigned count = 0;
    size_t bytes = 0;
    auto fail = [&](const char* why) {
        error = why;
        out = Rules{};
        out.global_cap = out.module_cap = 0;
        out.normal_scale = 0;
        if (acro) {
            acro->global_cap = acro->module_cap = 0;
        }
        return false;
    };
    if (!resref(module)) return fail("invalid module resref");
    while (std::getline(in, line)) {
        bytes += line.size();
        if (++count > 2048 || bytes > 65536 || line.size() > 512) return fail("file bound exceeded");
        auto c = line.find_first_of(";#");
        if (c != line.npos) line.resize(c);
        line = trim(line);
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') {
            section = line.substr(1, line.size() - 2);
            if (!resref(section)) return fail("invalid section");
            continue;
        }
        auto eq = line.find('=');
        if (section.empty() || eq == line.npos) return fail("expected section and key=value");
        Row r{section, trim(line.substr(0, eq)), trim(line.substr(eq + 1))};
        if (r.key != "no_jump" && !seen.insert(section + ":" + r.key).second) return fail("duplicate scalar key");
        if (acro_key(r.key)) {
            kja_acro::Caps check;
            if (!acro_setting(check, r.key, r.value, section == "global")) return fail("invalid acrobatics rule");
        } else {
            Rules check;
            if (!setting(check, r.key, r.value, section == "global")) return fail("unknown or invalid rule");
        }
        rows.push_back(r);
    }
    if (in.bad()) return fail("file read failed");
    out = Rules{};
    kja_acro::Caps caps{};
    for (const std::string& layer : std::vector<std::string>{"global", "default", module})
        for (const auto& r : rows)
            if (r.section == layer && !(acro_key(r.key) ? acro_setting(caps, r.key, r.value, layer == "global")
                                                        : setting(out, r.key, r.value, layer == "global")))
                return fail("invalid combined rules");
    if (acro) *acro = caps;
    error.clear();
    return true;
}
} // namespace kja_vert
