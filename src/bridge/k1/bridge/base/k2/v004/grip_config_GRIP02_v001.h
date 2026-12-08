#pragma once
// Versioned copy of grip_config_GRIP01_v001.h. The ten GRIP01 keys stay required.
//   native_status K2 status (+0xFF5 dominant subtype) a creator-less effect must carry to be attributed to this tier.
//                       Default 15 (Crush), i.e. the GRIP01 rule. Choke/Kill effects are status 7.
//   hover_floor 0/1 -> Values flag HoverFloor (hold height = floor + lift_units).
//   suspend_on_release 0/1 -> Values flag SuspendOnRelease.
//   yaw_aim 0/1 -> Values flag YawAim (drag along the player's yaw at the grab distance; pitch ignored).
#include "../../protocol/kja_grip_GRIP02_v001.h"
#include "force_tiers_core_FORCETIER01_v001.h"
#include <map>
#include <set>
#include <sstream>
#include <cmath>
#include <cstdlib>
namespace kja_grip_config {
constexpr uint32_t DefaultNativeStatus = 15;
struct Tier {
    std::string label;
    kja_grip::Values v{};
    uint32_t row = ~0u;
    uint32_t native_status = DefaultNativeStatus;
};
struct Config {
    std::vector<Tier> tiers;
    bool valid = false;
};
inline std::string trim(std::string s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == s.npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
inline bool number(const std::string& s, float& out, float lo, float hi) {
    char* end = nullptr;
    out = strtof(s.c_str(), &end);
    return !s.empty() && end && !*end && std::isfinite(out) && out >= lo && out <= hi;
}
// All GRIP01 tier keys required. No partial state is committed, including on duplicate/unknown keys.
inline bool parse(std::istream& in, Config& dest, std::string& why) {
    Config next;
    Tier* t = nullptr;
    std::set<std::string> sections, keys;
    std::string line;
    const std::set<std::string> required = {"mode",
                                            "tier",
                                            "lift_units",
                                            "hold_cap_ms",
                                            "auto_hold_ms",
                                            "follow_distance_units",
                                            "follow_speed_units",
                                            "range_units",
                                            "require_los",
                                            "crush_anim"};
    auto complete = [&]() {
        for (const auto& k : required)
            if (!keys.count(k)) return false;
        return true;
    };
    while (std::getline(in, line)) {
        line = trim(line.substr(0, line.find_first_of(";#")));
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') {
            if (t && !complete()) {
                why = "missing tier key";
                return false;
            }
            auto label = trim(line.substr(1, line.size() - 2));
            if (label.empty() || !sections.insert(kja_force_tiers::lower(label)).second) {
                why = "duplicate/empty label";
                return false;
            }
            next.tiers.push_back({});
            t = &next.tiers.back();
            t->label = label;
            keys.clear();
            continue;
        }
        auto eq = line.find('=');
        if (!t || eq == line.npos) {
            why = "expected LABEL section/key=value";
            return false;
        }
        auto k = trim(line.substr(0, eq)), s = trim(line.substr(eq + 1));
        if (!keys.insert(k).second) {
            why = "duplicate key";
            return false;
        }
        if (k == "mode") {
            if (s == "k2_hold")
                t->v.mode = kja_grip::K2Hold;
            else if (s == "hold_move")
                t->v.mode = kja_grip::HoldMove;
            else if (s == "lift_move_crush")
                t->v.mode = kja_grip::LiftMoveCrush;
            else {
                why = "bad mode";
                return false;
            }
            continue;
        }
        if (k == "crush_anim") {
            if (s.empty() || s.size() >= sizeof(t->v.crush_anim)) {
                why = "bad animation";
                return false;
            }
            for (char c : s)
                if (!isalnum(static_cast<unsigned char>(c)) && c != '_') {
                    why = "bad animation name";
                    return false;
                }
            memcpy(t->v.crush_anim, s.c_str(), s.size() + 1);
            continue;
        }
        float value = 0, lo = 0, hi = 0;
        float* f = nullptr;
        uint32_t* u = nullptr;
        uint32_t flag = 0;
        if (k == "tier") {
            u = &t->v.tier;
            lo = 1;
            hi = 3;
        } else if (k == "hold_cap_ms") {
            u = &t->v.hold_cap_ms;
            lo = 1;
            hi = 60000;
        } else if (k == "auto_hold_ms") {
            u = &t->v.auto_hold_ms;
            hi = 60000;
        } else if (k == "lift_units") {
            f = &t->v.lift_units;
            hi = 360;
        } else if (k == "follow_distance_units") {
            f = &t->v.follow_distance_units;
            lo = 1;
            hi = 2160;
        } else if (k == "follow_speed_units") {
            f = &t->v.follow_speed_units;
            lo = 1;
            hi = 1000;
        } else if (k == "range_units") {
            f = &t->v.range_units;
            lo = 1;
            hi = 2160;
        } else if (k == "require_los") {
            u = &t->v.require_los;
            hi = 1;
        } else if (k == "throw_strength") {
            f = &t->v.throw_strength;
            hi = 2000;
        } else if (k == "up_velocity") {
            f = &t->v.up_velocity;
            hi = 2000;
        } else if (k == "knockdown_strength") {
            f = &t->v.knockdown_strength;
            hi = 2000;
        } else if (k == "spin_degrees") {
            f = &t->v.spin_degrees;
            hi = 3600;
        } else if (k == "spin_hold_ms") {
            u = &t->v.spin_hold_ms;
            hi = 60000;
        }
        // GRIP02 optional keys.
        else if (k == "native_status") {
            u = &t->native_status;
            lo = 1;
            hi = 255;
        } else if (k == "hover_floor")
            flag = kja_grip::HoverFloor;
        else if (k == "suspend_on_release")
            flag = kja_grip::SuspendOnRelease;
        else if (k == "yaw_aim")
            flag = kja_grip::YawAim;
        else {
            why = "unknown key: " + k;
            return false;
        }
        if (flag) {
            if (s == "1")
                t->v.reserved[0] |= flag;
            else if (s == "0")
                t->v.reserved[0] &= ~flag;
            else {
                why = "bad value: " + k;
                return false;
            }
            continue;
        }
        if (!number(s, value, lo, hi) || (u && value != std::floor(value))) {
            why = "bad value: " + k;
            return false;
        }
        if (u)
            *u = uint32_t(value);
        else
            *f = value;
    }
    if (!t || !complete()) {
        why = "empty/incomplete data";
        return false;
    }
    for (const auto& x : next.tiers)
        if (x.v.auto_hold_ms > x.v.hold_cap_ms || x.v.follow_distance_units > x.v.range_units) {
            why = "tier limits";
            return false;
        }
    next.valid = true;
    dest = next;
    why.clear();
    return true;
}
inline void resolve(Config& c, const std::vector<kja_force_tiers::Row>& rows) {
    for (auto& t : c.tiers) {
        t.row = ~0u;
        unsigned matches = 0;
        for (const auto& r : rows)
            if (kja_force_tiers::lower(r.label) == kja_force_tiers::lower(t.label) && !r.form) {
                t.row = r.id;
                ++matches;
            }
        if (matches != 1) t.row = ~0u;
    }
}
inline const Tier* find(const Config& c, uint32_t row) {
    if (c.valid && row != ~0u)
        for (const auto& t : c.tiers)
            if (t.row == row) return &t;
    return nullptr;
}
// An ok attribution also needs the tier of the native last spell to name the effect's status.
inline const Tier* attributed_tier(const Config& c, uint32_t last_spell, uint32_t status) {
    const Tier* t = find(c, last_spell);
    return t && t->v.mode != kja_grip::K2Hold && t->native_status == status ? t : nullptr;
}
// A creator-less native status is a candidate only if some resolved moving tier names it.
inline bool accepts_status(const Config& c, uint32_t status) {
    if (c.valid)
        for (const auto& t : c.tiers)
            if (t.row != ~0u && t.v.mode != kja_grip::K2Hold && t.native_status == status) return true;
    return false;
}
}
