//  Generated MODRT01 launch status reader. GPL-2.0-only.
#pragma once
#include "kja_module_core_MOD01b_v001.h"
#include <set>
#include <utility>

namespace kja_modrt_status {
enum class Result { ok, missing, malformed };

struct Row {
    std::string status, map, profile, frame, legacy, bsp, objects2;
};

inline bool map_matches(const Row& row, const std::string& expected) {
    return !expected.empty() && row.map == expected;
}

inline Result select(const std::string& text, const char* module, Row& out) {
    out = {};
    if (!module || !kja_table01::valid_text(text) || !kja_modb::name_valid(module)) return Result::malformed;
    const std::string wanted = std::string("module.") + module;
    std::set<std::string> modules, fields;
    std::string section, line, protocol;
    bool launch = false;
    Row row;
    std::istringstream stream(text);
    while (std::getline(stream, line)) {
        line = kja_modb::trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[') {
            if (line.size() < 3 || line.back() != ']') return Result::malformed;
            section = line.substr(1, line.size() - 2);
            if (section == "launch") {
                if (launch) return Result::malformed;
                launch = true;
            } else if (section.compare(0, 7, "module.") != 0 ||
                       !kja_modb::name_valid(section.c_str() + 7) ||
                       !modules.insert(section).second || modules.size() > kja_table01::MaxIdentities) {
                return Result::malformed;
            }
            continue;
        }
        const auto eq = line.find('=');
        if (section.empty() || eq == std::string::npos) return Result::malformed;
        if (section != "launch" && section != wanted) continue;
        const auto key = kja_modb::trim(line.substr(0, eq));
        if (key.empty() || !fields.insert(section + "." + key).second) return Result::malformed;
        const auto value = kja_modb::trim(line.substr(eq + 1));
        if (section == "launch") {
            if (key == "protocol") protocol = value;
        } else if (key == "status") row.status = value;
        else if (key == "map") row.map = value;
        else if (key == "profile") row.profile = value;
        else if (key == "frame") row.frame = value;
        else if (key == "legacy") row.legacy = value;
        else if (key == "map_sha256") row.bsp = value;
        else if (key == "objects2_sha256") row.objects2 = value;
    }
    if (!launch || protocol != "2") return Result::malformed;
    if (!modules.count(wanted)) return Result::missing;
    if (row.status.empty() || row.status.size() >= 32 ||
        (!row.legacy.empty() && row.legacy != "0" && row.legacy != "1")) return Result::malformed;
    out = std::move(row);
    return Result::ok;
}
}
