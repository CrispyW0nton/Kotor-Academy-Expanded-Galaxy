// Copy of dism_visual_DISM04_v002.h plus
//  - F6 piece flight (Config::motion13m, set from [kja] dismember_piece_motion after parse; the kja_dismember.ini
//    parser is unchanged and stays strict): XY integrated from the launch velocity, spin about a launch axis,
//    restitution 0.2 (at most two bounces above 1.5 m/s impact), an XY step is taken only where the walkmesh still
//    finds ground within +-0.5 m of the current ground (else the horizontal velocity stops: no wall clipping), at most
//    1.5 m horizontal travel, then a flat settle that keeps the piece's heading (0.25 s).
//  - Entry::weapon[2]: visual ids of the carried-weapon copies (F1) that travel with the severed limb; destroyed with
//    the part.
//  - Request::spin_axis/spin (rad/s) -> Drop.
// Route=subtree: the native corpse keeps drawing; the bridge hides hide_nodes per draw/shadow pass and an optional
// patch visual (body-side remainder of split meshes + caps) replaces the mirror body.
//  - corpse-follow identity policy (follow: phase 0 server corpse -> phase 1 client corpse after K2 deletes the server
//    creature at DestroyObjectDelay; phase 2 corpse-bag placeable is policy-only and never qualified in c007).
//  - every dispose carries a reason (Why), counted per reason and reported through Runtime::on_dispose.
//  - long-lived (phase>=1) entries are capped at kLongLivedCap=16 (oldest disposed with reason=cap).
//  - [dismember] follow_corpse=0|1.
// current(id,Check&) adds reasons/phases.
#pragma once
#include "dism_pose_DISM02b_v003.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include <sstream>
#include <map>
#include <set>
#include <cstdlib>
namespace kja_dism4 {
using namespace kja_dism2;
inline std::string lower(std::string s) {
    for (auto& c : s)
        if (c >= 'A' && c <= 'Z') c += 32;
    return s;
}
inline std::string trim(std::string s) {
    auto a = s.find_first_not_of(" \r\n\t");
    return a == s.npos ? "" : s.substr(a, s.find_last_not_of(" \r\n\t") - a + 1);
}
inline bool resref(const std::string& s) {
    if (s.empty() || s.size() > 16) return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
inline bool hex(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'f') || (c >= '0' && c <= '9'))) return false;
    return true;
}
struct Asset {
    std::string name, mdl_sha, mdx_sha;
    uint32_t mdl_bytes = 0, mdx_bytes = 0;
};
struct Profile {
    std::string family, label, model, hierarchy, source_sha, source_mdx_sha, joint;
    uint32_t source_bytes = 0, source_mdx_bytes = 0, limb = 0;
    bool built = false, reviewed = false, mechanical = false;
    bool joint_enabled = true; // Long skeleton names can be disabled without changing assets
    Asset body, part;
    V pivot;
    float bottom = 0;
    bool integrated = false;
    std::map<std::string, uint32_t> node_map;
    bool posed = false;
    Q rest;
    V com;
    float rest_bottom = 0;
    std::vector<Box> bounds;
    std::vector<SurfaceSample> samples;
    bool queried = false;
    V cut_center{}, cut_axis{};
    float cut_radius = 0; // optional measured joint-local cap
    bool subtree = false, has_patch = false;
    std::vector<std::string> hide_nodes;
    Asset patch;
};
struct Config {
    bool enabled = false;
    float gravity = 9.81f, max_dt = .05f, lifetime = 30;
    unsigned limit = 16;
    std::vector<Profile> profiles;
    bool follow_corpse = true;
    bool creature_joint_names = true;
    // Never parsed from kja_dismember.ini (strict parser unchanged); set by kja_dism4_native::configure13m.
    bool motion13m = false;
    float restitution = .2f, max_travel = 1.5f, step_window = .5f, settle_s = .25f, bounce_min = 1.5f;
    unsigned max_bounces = 2;
};
inline bool number(const std::string& s, float& x) {
    char* end = nullptr;
    x = std::strtof(s.c_str(), &end);
    return !s.empty() && end == s.c_str() + s.size() && std::isfinite(x);
}
inline bool integer(const std::string& s, uint32_t& x) {
    if (s.empty() || s.size() > 10) return false;
    uint64_t v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + c - '0';
        if (v > 0xffffffffu) return false;
    }
    x = uint32_t(v);
    return true;
}
inline bool flag(const std::string& s, bool& b) {
    if (s != "0" && s != "1") return false;
    b = s == "1";
    return true;
}
// Strict, bounded parser: typos and duplicates reject the complete file.
inline bool parse(const std::string& text, Config& result, std::string& why) {
    Config c;
    if (text.size() > 32 * 1024 * 1024) {
        why = "ini_size";
        return false;
    }
    std::map<std::string, std::map<std::string, std::string>> sections;
    std::string section, line;
    std::istringstream input(text);
    while (std::getline(input, line)) {
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line.size() > 1024) {
            why = "line_size";
            return false;
        }
        if (line.front() == '[' && line.back() == ']') {
            section = lower(trim(line.substr(1, line.size() - 2)));
            if (section.empty() || sections.count(section)) {
                why = "duplicate_section";
                return false;
            }
            sections[section];
            continue;
        }
        auto at = line.find('=');
        if (section.empty() || at == line.npos) {
            why = "syntax";
            return false;
        }
        auto key = lower(trim(line.substr(0, at)));
        auto val = lower(trim(line.substr(at + 1)));
        if (!sections[section].emplace(key, val).second) {
            why = "duplicate_key";
            return false;
        }
    }
    if (!sections.count("dismember")) {
        why = "missing_global";
        return false;
    }
    for (auto& sec : sections) {
        auto& m = sec.second;
        if (sec.first == "dismember") {
            for (auto& kv : m) {
                auto& k = kv.first;
                auto& v = kv.second;
                bool ok = false;
                if (k == "enabled")
                    ok = flag(v, c.enabled);
                else if (k == "gravity")
                    ok = number(v, c.gravity) && c.gravity > 0 && c.gravity <= 100;
                else if (k == "max_dt")
                    ok = number(v, c.max_dt) && c.max_dt > 0 && c.max_dt <= .1f;
                else if (k == "lifetime")
                    ok = number(v, c.lifetime) && c.lifetime >= 1 && c.lifetime <= 600;
                else if (k == "limit") {
                    uint32_t n;
                    ok = integer(v, n) && n > 0 && n <= 32;
                    if (ok) c.limit = n;
                } else if (k == "format")
                    ok = v == "1";
                else if (k == "creature_joint_names")
                    ok = flag(v, c.creature_joint_names); // Default on
                else if (k == "follow_corpse")
                    ok = flag(v, c.follow_corpse); // Optional, default 1
                if (!ok) {
                    why = "global_" + k;
                    return false;
                }
            }
            if (m["format"] != "1") {
                why = "format";
                return false;
            }
            continue;
        }
        if (sec.first.rfind("cut ", 0) != 0 || c.profiles.size() >= 4096) {
            why = "section";
            return false;
        }
        Profile p;
        const std::set<std::string> allowed = {"cut_query",      "integrated",
                                               "family",         "label",
                                               "model",          "hierarchy",
                                               "source_sha",     "source_mdx_sha",
                                               "source_bytes",   "source_mdx_bytes",
                                               "limb",           "built",
                                               "reviewed",       "mechanical",
                                               "joint",          "pivot_x",
                                               "pivot_y",        "pivot_z",
                                               "bottom",         "body",
                                               "body_mdl_sha",   "body_mdx_sha",
                                               "body_mdl_bytes", "body_mdx_bytes",
                                               "part",           "part_mdl_sha",
                                               "part_mdx_sha",   "part_mdl_bytes",
                                               "part_mdx_bytes", "route",
                                               "hide_nodes",     "hide_node_count",
                                               "patch",          "patch_mdl_sha",
                                               "patch_mdx_sha",  "patch_mdl_bytes",
                                               "patch_mdx_bytes"};
        for (auto& kv : m)
            if (!allowed.count(kv.first) && kv.first != "rest_qx" && kv.first != "rest_qy" && kv.first != "rest_qz" &&
                kv.first != "rest_qw" && kv.first != "rest_bottom" && kv.first != "com_x" && kv.first != "com_y" &&
                kv.first != "com_z" && kv.first != "bounds_count" && kv.first.rfind("bounds_", 0) != 0 &&
                kv.first.rfind("node_map_", 0) != 0 && kv.first.rfind("sample_", 0) != 0) {
                why = "profile_key";
                return false;
            }
        p.family = m["family"];
        p.model = m["model"];
        p.label = m["label"];
        p.hierarchy = m["hierarchy"];
        p.source_sha = m["source_sha"];
        p.source_mdx_sha = m["source_mdx_sha"];
        p.joint = m["joint"];
        if (p.family.empty() || p.family.size() > 64 || !resref(p.model) || p.label.size() > 128 ||
            !integer(m["limb"], p.limb) || p.limb < 1 || p.limb > 6 || !flag(m["built"], p.built) ||
            !flag(m["reviewed"], p.reviewed) || !flag(m["mechanical"], p.mechanical)) {
            why = "profile_identity";
            return false;
        }
        if (p.reviewed && !p.built) {
            why = "review_without_assets";
            return false;
        }
        if (m.count("cut_query")) {
            std::string values = m["cut_query"];
            std::replace(values.begin(), values.end(), ',', ' ');
            std::istringstream row(values);
            std::string tail;
            if (!p.built ||
                !(row >> p.cut_center.x >> p.cut_center.y >> p.cut_center.z >> p.cut_axis.x >> p.cut_axis.y >>
                  p.cut_axis.z >> p.cut_radius) ||
                (row >> tail) || !finite(p.cut_center) || !finite(p.cut_axis) ||
                std::abs(dot(p.cut_axis, p.cut_axis) - 1) > 1e-4f || !std::isfinite(p.cut_radius) ||
                p.cut_radius <= 0 || p.cut_radius > 10) {
                why = "cut_query_geometry";
                return false;
            }
            p.queried = true;
        }
        if (p.built) {
            if (!hex(p.source_sha) || !hex(p.source_mdx_sha) || !hex(p.hierarchy) ||
                !integer(m["source_bytes"], p.source_bytes) || !integer(m["source_mdx_bytes"], p.source_mdx_bytes) ||
                !node_name_ok(p.joint) || !number(m["pivot_x"], p.pivot.x) || !number(m["pivot_y"], p.pivot.y) ||
                !number(m["pivot_z"], p.pivot.z) || !number(m["bottom"], p.bottom)) {
                why = "profile_geometry";
                return false;
            }
            for (auto pair : {std::make_pair("body", &p.body), std::make_pair("part", &p.part)}) {
                auto prefix = std::string(pair.first);
                auto& a = *pair.second;
                a.name = m[prefix];
                a.mdl_sha = m[prefix + "_mdl_sha"];
                a.mdx_sha = m[prefix + "_mdx_sha"];
                if (!resref(a.name) || a.name.rfind("kja_", 0) != 0 || !hex(a.mdl_sha) || !hex(a.mdx_sha) ||
                    !integer(m[prefix + "_mdl_bytes"], a.mdl_bytes) ||
                    !integer(m[prefix + "_mdx_bytes"], a.mdx_bytes)) {
                    why = "asset";
                    return false;
                }
            }
        }
        if (m.count("route") && m["route"] != "mirror" && m["route"] != "subtree") {
            why = "route";
            return false;
        }
        p.subtree = m.count("route") && m["route"] == "subtree";
        if (!p.subtree && (m.count("hide_nodes") || m.count("hide_node_count") || m.count("patch"))) {
            why = "route_keys";
            return false;
        }
        if (p.subtree) {
            uint32_t count = 0;
            std::string list = m["hide_nodes"];
            std::set<std::string> unique;
            if (!p.built || !integer(m["hide_node_count"], count) || !count || count > 16) {
                why = "hide_nodes";
                return false;
            }
            for (size_t a = 0; a <= list.size();) {
                auto b = list.find(',', a);
                if (b == list.npos) b = list.size();
                auto node = list.substr(a, b - a);
                if (!node_name_ok(node) || !unique.insert(node).second) {
                    why = "hide_node_name";
                    return false;
                }
                p.hide_nodes.push_back(node);
                a = b + 1;
            }
            if (p.hide_nodes.size() != count || p.hide_nodes[0] != p.joint) {
                why = "hide_node_list";
                return false;
            }
            if (m.count("patch")) {
                auto& a = p.patch;
                a.name = m["patch"];
                a.mdl_sha = m["patch_mdl_sha"];
                a.mdx_sha = m["patch_mdx_sha"];
                if (!resref(a.name) || a.name.rfind("kja_", 0) != 0 || !hex(a.mdl_sha) || !hex(a.mdx_sha) ||
                    !integer(m["patch_mdl_bytes"], a.mdl_bytes) || !integer(m["patch_mdx_bytes"], a.mdx_bytes)) {
                    why = "patch_asset";
                    return false;
                }
                p.has_patch = true;
            } else if (m.count("patch_mdl_sha") || m.count("patch_mdx_sha") || m.count("patch_mdl_bytes") ||
                       m.count("patch_mdx_bytes")) {
                why = "patch_asset";
                return false;
            }
        }
        if (m.count("integrated") && !flag(m["integrated"], p.integrated)) {
            why = "integrated_flag";
            return false;
        }
        bool mapped = false;
        for (auto& kv : m)
            if (kv.first.rfind("node_map_", 0) == 0) mapped = true;
        if (mapped) {
            uint32_t count = 0;
            if (!integer(m["node_map_count"], count) || !count || count > 256) {
                why = "node_map_count";
                return false;
            }
            std::set<std::string> allowed_maps = {"node_map_count"};
            std::set<uint32_t> indices;
            for (uint32_t i = 0; i < count; ++i) {
                auto key = "node_map_" + std::to_string(i);
                allowed_maps.insert(key);
                auto value = m[key];
                auto comma = value.find(',');
                uint32_t index;
                auto node = value.substr(0, comma);
                if (comma == value.npos || !node_name_ok(node) || !integer(value.substr(comma + 1), index) ||
                    index >= 256 || !indices.insert(index).second || !p.node_map.emplace(node, index).second) {
                    why = "node_map_value";
                    return false;
                }
            }
            for (auto& kv : m)
                if (kv.first.rfind("node_map_", 0) == 0 && !allowed_maps.count(kv.first)) {
                    why = "node_map_key";
                    return false;
                }
        }
        bool has_bounds = false;
        for (auto& kv : m)
            if (kv.first.rfind("bounds_", 0) == 0 || kv.first.rfind("rest_", 0) == 0 || kv.first.rfind("com_", 0) == 0)
                has_bounds = true;
        if (has_bounds) {
            uint32_t count = 0;
            if (!integer(m["bounds_count"], count) || !count || count > 1024 || !number(m["rest_qx"], p.rest.x) ||
                !number(m["rest_qy"], p.rest.y) || !number(m["rest_qz"], p.rest.z) || !number(m["rest_qw"], p.rest.w) ||
                !unit(p.rest) || !number(m["rest_bottom"], p.rest_bottom) || std::abs(p.rest_bottom) > 20 ||
                !number(m["com_x"], p.com.x) || !number(m["com_y"], p.com.y) || !number(m["com_z"], p.com.z) ||
                std::abs(p.com.x) > 20 || std::abs(p.com.y) > 20 || std::abs(p.com.z) > 20) {
                why = "rest_geometry";
                return false;
            }
            std::set<std::string> keys = {"bounds_count"}, names;
            for (uint32_t i = 0; i < count; ++i) {
                std::string key = "bounds_" + std::to_string(i);
                keys.insert(key);
                auto it = m.find(key);
                if (it == m.end()) {
                    why = "bounds_missing";
                    return false;
                }
                std::string value = it->second;
                std::replace(value.begin(), value.end(), ',', ' ');
                std::istringstream row(value);
                Box box;
                std::string values[6], tail;
                // Several tight boxes can share a bone, avoiding loose whole-arm AABBs.
                if (!(row >> box.node >> values[0] >> values[1] >> values[2] >> values[3] >> values[4] >> values[5]) ||
                    !node_name_ok(box.node)) {
                    why = "bounds_syntax";
                    return false;
                }
                float* out[] = {&box.lo.x, &box.lo.y, &box.lo.z, &box.hi.x, &box.hi.y, &box.hi.z};
                for (int j = 0; j < 6; ++j)
                    if (!number(values[j], *out[j]) || std::abs(*out[j]) > 20) {
                        why = "bounds_value";
                        return false;
                    }
                if (box.lo.x > box.hi.x || box.lo.y > box.hi.y || box.lo.z > box.hi.z) {
                    why = "bounds_order";
                    return false;
                }
                box.centroid = (box.lo + box.hi) * .5f;
                if (row >> tail) {
                    std::string x, y, z, extra;
                    if (!number(tail, box.mass) || box.mass <= 0 || box.mass > 10000 || !(row >> x >> y >> z) ||
                        (row >> extra) || !number(x, box.centroid.x) || !number(y, box.centroid.y) ||
                        !number(z, box.centroid.z) || box.centroid.x < box.lo.x || box.centroid.x > box.hi.x ||
                        box.centroid.y < box.lo.y || box.centroid.y > box.hi.y || box.centroid.z < box.lo.z ||
                        box.centroid.z > box.hi.z) {
                        why = "bounds_mass";
                        return false;
                    }
                }
                p.bounds.push_back(box);
            }
            for (auto& kv : m)
                if (kv.first.rfind("bounds_", 0) == 0 && !keys.count(kv.first)) {
                    why = "bounds_key";
                    return false;
                }
            p.posed = true;
        }
        bool sampled = false;
        for (auto& kv : m)
            if (kv.first.rfind("sample_", 0) == 0) sampled = true;
        if (sampled) {
            uint32_t count = 0;
            if (!p.posed || !integer(m["sample_count"], count) || !count || count > 16384) {
                why = "sample_count";
                return false;
            }
            std::set<std::string> keys = {"sample_count"};
            for (uint32_t i = 0; i < count; ++i) {
                auto key = "sample_" + std::to_string(i);
                keys.insert(key);
                auto value = m[key];
                std::replace(value.begin(), value.end(), ',', ' ');
                std::istringstream row(value);
                SurfaceSample sample;
                std::string mass;
                if (!(row >> mass) || !number(mass, sample.mass) || sample.mass <= 0 || sample.mass > 10000) {
                    why = "sample_mass";
                    return false;
                }
                std::string node;
                float sum = 0;
                std::set<std::string> bones;
                while (row >> node) {
                    Influence influence;
                    influence.node = node;
                    std::string w, x, y, z;
                    if (sample.influences.size() >= 4 || !node_name_ok(node) || !bones.insert(node).second ||
                        !(row >> w >> x >> y >> z) || !number(w, influence.weight) || influence.weight <= 0 ||
                        influence.weight > 1 || !number(x, influence.local.x) || !number(y, influence.local.y) ||
                        !number(z, influence.local.z) || std::abs(influence.local.x) > 20 ||
                        std::abs(influence.local.y) > 20 || std::abs(influence.local.z) > 20) {
                        why = "sample_influence";
                        return false;
                    }
                    sum += influence.weight;
                    sample.influences.push_back(influence);
                }
                if (sample.influences.empty() || std::abs(sum - 1) > 1e-5f) {
                    why = "sample_weights";
                    return false;
                }
                p.samples.push_back(sample);
            }
            for (auto& kv : m)
                if (kv.first.rfind("sample_", 0) == 0 && !keys.count(kv.first)) {
                    why = "sample_key";
                    return false;
                }
        }
        for (auto& old : c.profiles)
            if (old.model == p.model && old.label == p.label && old.limb == p.limb && old.joint == p.joint) {
                why = "ambiguous_profile";
                return false;
            }
        c.profiles.push_back(p);
    }
    // Global settings are read after cut sections in the ordered section map.
    for (auto& p : c.profiles) p.joint_enabled = c.creature_joint_names || resref(p.joint);
    result = std::move(c);
    why = "ok";
    return true;
}
inline const Profile* resolve_legacy(const Config& c, std::string label, std::string model, uint32_t limb) {
    label = lower(label);
    model = lower(model);
    const Profile* best = nullptr;
    for (auto& p : c.profiles)
        if (p.joint_enabled && p.model == model && p.limb == limb && (p.label.empty() || p.label == label))
            if (!best || (!p.label.empty() && best->label.empty())) best = &p;
    return best;
}
inline const Profile* resolve(const Config& c, std::string label, std::string model, uint32_t limb,
                              const std::string* joint = nullptr) {
    label = lower(label);
    model = lower(model);
    const Profile* best = nullptr;
    bool ambiguous = false;
    for (auto& p : c.profiles) {
        if (!p.joint_enabled || p.model != model || p.limb != limb || (!p.label.empty() && p.label != label) ||
            (joint && p.joint != *joint))
            continue;
        if (!best || (!p.label.empty() && best->label.empty())) {
            best = &p;
            ambiguous = false;
        } else if (p.label.empty() == best->label.empty())
            ambiguous = true;
    }
    return ambiguous ? nullptr : best;
}
struct Identity {
    uint32_t area = 0, target = 0, generation = 0, session = 0, epoch = 0;
    uint64_t model_token = 0;
    uint32_t part_slot = 0;
};
inline bool same(const Identity& a, const Identity& b) {
    return a.area == b.area && a.target == b.target && a.generation == b.generation && a.session == b.session &&
           a.epoch == b.epoch && a.model_token == b.model_token && a.part_slot == b.part_slot;
}
struct Request {
    Identity id;
    uint32_t sequence = 0, limb = 0;
    bool lethal = false, saber = false, live = false, party = true, plot = true, immortal = true;
    V origin, velocity;
    const Profile* exact_profile = nullptr;
    bool picked355 = false;
    uint32_t blade_colour = 0xffffffffu;
    const Asset* gore62_part = nullptr;
    const Asset* gore62_stump = nullptr; /* GORE62 kjb_ blood caps */
    V spin_axis{0, 0, 1};
    float spin = 0; // World spin axis, rad/s
    bool checked52 = false;
    V torso52{}, point52{}, blade52{};
    bool droid_break53 = false, droid_live53 = false;
    unsigned droid_weapon_mask53 = 0;
};
struct Drop {
    V position, velocity;
    float ground = 0, bottom = 0, age = 0;
    bool resting = false;
    bool posed = false;
    V com;
    Q spawn, orientation, rest;
    float rest_bottom = 0;
    std::vector<V> points;
    // DISM13M F6 flight state.
    bool motion = false, started = false;
    V spin_axis{0, 0, 1};
    float spin = 0;
    V start;
    Q settle_from, settle_to;
    float settle_age = -1;
    unsigned bounces = 0, blocked = 0, capped = 0;
    bool checked52 = false, wall52 = false;
    V torso52{}, point52{}, blade52{}, witness52[7]{};
};
inline bool pose_drop(Drop& d, std::vector<V> points, Q spawn, const V* supplied_com = nullptr) {
    if (points.empty() || !unit(spawn)) return false;
    V com{};
    for (auto p : points) {
        if (!finite(p)) return false;
        com = com + p;
    }
    com = com * (1.f / points.size());
    if (supplied_com) {
        if (!finite(*supplied_com)) return false;
        com = *supplied_com;
    }
    d.posed = true;
    d.points = std::move(points);
    d.com = com;
    d.spawn = d.orientation = spawn;
    d.rest = rest_orientation(d.points, com);
    d.rest_bottom = posed_bottom(d.points, com, d.rest);
    d.bottom = posed_bottom(d.points, com, spawn);
    d.position = d.position + rotate(spawn, com);
    return std::isfinite(d.bottom) && std::isfinite(d.rest_bottom);
}
inline V draw_origin(const Drop& d) {
    return d.posed ? d.position - rotate(d.orientation, d.com) : d.position;
}
inline bool step(Drop& d, float dt, const Config& c, bool paused) {
    if (!std::isfinite(dt) || dt < 0 || !finite(d.position) || !finite(d.velocity) || !std::isfinite(d.ground) ||
        !std::isfinite(d.bottom))
        return false;
    if (paused) return true;
    dt = std::min(dt, c.max_dt);
    d.age += dt;
    if (d.posed) {
        d.orientation = slerp(d.spawn, d.rest, std::min(d.age / .3f, 1.f));
        d.bottom = posed_bottom(d.points, d.com, d.orientation);
        if (d.resting) d.position.z = d.ground - d.bottom;
    }
    if (!d.resting) {
        d.position.z += d.velocity.z * dt - .5f * c.gravity * dt * dt;
        d.velocity.z -= c.gravity * dt;
        if (d.position.z + d.bottom <= d.ground) {
            d.position.z = d.ground - d.bottom;
            d.velocity = {};
            d.resting = true;
        }
    }
    return d.age < c.lifetime;
}
// DISM13M F6: piece flight. Quaternions XYZW (as kja_dism2). Pure; probe(p,z) is the walkmesh height at p (z <= p.z). ----
inline Q qmul(Q a, Q b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
inline Q qconj(Q a) {
    return {-a.x, -a.y, -a.z, a.w};
}
inline Q axis_angle(V axis, float angle) {
    const float n = std::sqrt(dot(axis, axis));
    if (!(n > 1e-6f) || !std::isfinite(angle)) return {};
    const float s = std::sin(angle * .5f) / n;
    return {axis.x * s, axis.y * s, axis.z * s, std::cos(angle * .5f)};
}
// The flat rest pose turned about world Z so the piece's long axis keeps its current heading (no snap to world +X).
inline Q yawed_rest(const Drop& d) {
    const V local = rotate(qconj(d.rest), {1, 0, 0});
    const V a = rotate(d.orientation, local);
    if (!(a.x * a.x + a.y * a.y > 1e-8f)) return d.rest;
    const float h = std::atan2(a.y, a.x);
    return normalized(qmul({0, 0, std::sin(h * .5f), std::cos(h * .5f)}, d.rest));
}
template <class Probe> inline bool step13m(Drop& d, float dt, const Config& c, bool paused, Probe&& probe) {
    if (!std::isfinite(dt) || dt < 0 || !finite(d.position) || !finite(d.velocity) || !std::isfinite(d.ground) ||
        !std::isfinite(d.bottom))
        return false;
    if (paused) return true;
    dt = std::min(dt, c.max_dt);
    d.age += dt;
    if (!d.started) {
        d.started = true;
        d.start = d.position;
    }
    if (!d.resting) {
        if (d.posed && d.spin > 0) {
            d.orientation = normalized(qmul(axis_angle(d.spin_axis, d.spin * dt), d.orientation));
            d.bottom = posed_bottom(d.points, d.com, d.orientation);
        }
        const float hx = d.velocity.x * dt, hy = d.velocity.y * dt;
        if (hx != 0 || hy != 0) {
            V next{d.position.x + hx, d.position.y + hy, d.position.z};
            const float tx = next.x - d.start.x, ty = next.y - d.start.y, travel = std::sqrt(tx * tx + ty * ty);
            if (travel > c.max_travel) {
                const float k = c.max_travel / travel;
                next.x = d.start.x + tx * k;
                next.y = d.start.y + ty * k;
                d.velocity.x = d.velocity.y = 0;
                ++d.capped;
            }
            float z = 0;
            if (probe(V{next.x, next.y, d.ground + c.step_window}, z) && std::isfinite(z) &&
                z >= d.ground - c.step_window && z <= d.ground + c.step_window) {
                d.position.x = next.x;
                d.position.y = next.y;
                d.ground = z;
            } else {
                d.velocity.x = d.velocity.y = 0;
                ++d.blocked;
            } // no ground there (wall, ledge, other walkmesh level): stop, never clip
        }
        d.position.z += d.velocity.z * dt - .5f * c.gravity * dt * dt;
        d.velocity.z -= c.gravity * dt;
        if (d.position.z + d.bottom <= d.ground) {
            d.position.z = d.ground - d.bottom;
            if (d.velocity.z <= 0) {
                const float impact = -d.velocity.z;
                if (impact > c.bounce_min && d.bounces < c.max_bounces) {
                    ++d.bounces;
                    d.velocity.z = impact * c.restitution;
                    d.velocity.x *= .5f;
                    d.velocity.y *= .5f;
                    d.spin *= .5f;
                } else {
                    d.velocity = {};
                    d.spin = 0;
                    d.resting = true;
                    if (d.posed) {
                        d.settle_from = d.orientation;
                        d.settle_to = yawed_rest(d);
                        d.settle_age = 0;
                    }
                }
            } // rising (spin swept a corner below the floor): pushed out, keeps flying
        }
    }
    if (d.resting && d.posed && d.settle_age >= 0) {
        d.settle_age += dt;
        const float t = c.settle_s > 0 ? std::min(d.settle_age / c.settle_s, 1.f) : 1.f;
        d.orientation = slerp(d.settle_from, d.settle_to, t);
        d.bottom = posed_bottom(d.points, d.com, d.orientation);
        d.position.z = d.ground - d.bottom;
        if (t >= 1) d.settle_age = -1; // settled: flat and still
    }
    return d.age < c.lifetime;
}
// DISM04b: dispose reasons + corpse-follow identity policy. Pure; the native backend supplies observations. ----
enum class Why : uint8_t {
    None,
    ServerGone,
    ClientGone,
    ClientObj,
    Gob,
    Model,
    Root,
    Area,
    Alive,
    ServerBack,
    Move,
    Step,
    Cap,
    Identity,
    Thread,
    Scope,
    Torn,
    Fault,
    Abort,
    Clear,
    Count
};
inline const char* why_name(Why w) {
    static const char* const names[] = {
        "none", "server_gone", "client_gone", "client_obj", "gob",    "model", "root", "area",  "alive", "server_back",
        "move", "step",        "cap",         "identity",   "thread", "scope", "torn", "fault", "abort", "clear"};
    static_assert(sizeof(names) / sizeof(names[0]) == size_t(Why::Count), "why_name table");
    const auto i = size_t(w);
    return i < size_t(Why::Count) ? names[i] : "?";
}
constexpr unsigned kLongLivedCap =
    16; // entries that outlive the server creature (phase>=1); oldest disposed with reason=cap
constexpr bool kBagQualified = false; // phase 2 (corpse=1 body bag placeable) is never accepted in c007
// One tick's view of the target. Pointers are compare-only values; nothing here is dereferenced.
struct Observation {
    bool server = false;
    uint32_t server_area = 0;
    int hp = 0;
    bool client = false;
    uintptr_t client_obj = 0, client_area = 0, gob = 0, model = 0, root = 0;
    bool ring = false;
    uint32_t bag = 0;
};
// Captured at remember, plus the phase: 0 server corpse, 1 client corpse after event 0xB, 2 bag (never in c007).
struct Track {
    uint32_t area = 0;
    uintptr_t client_obj = 0, client_area = 0, gob = 0, model = 0, root = 0;
    uint8_t phase = 0;
    bool ring = false, ring_seen = false, bag_logged = false, area_detached = false;
    uint32_t bag = 0;
    bool droid_live53 = false;
};
struct Check {
    Why why = Why::None;
    uint8_t phase = 0;
    bool rebound = false, ring_changed = false, bag_refused = false, area_detached = false;
};
// Client object ids carry the high bit (ServerToClientObjectId 0x798160); the invalid sentinel 0x7f000000 does not.
inline bool valid_bag(uint32_t id) {
    return (id & 0x80000000u) != 0 && id != 0xffffffffu;
}
// Identity rule for one tick. Fail-safe: any mismatch returns false with a reason and the Runtime disposes.
inline bool follow(Track& t, const Observation& o, bool follow_corpse, Check& k) {
    k = Check{};
    k.phase = t.phase;
    auto fail = [&](Why w) {
        k.why = w;
        return false;
    };
    auto observed = [&]() {
        if (valid_bag(o.bag)) t.bag = o.bag;
        if (o.ring != t.ring) {
            t.ring = o.ring;
            k.ring_changed = true;
        }
        if (o.ring) t.ring_seen = true;
        return true;
    };
    auto triple = [&]() {
        if (!o.gob || o.gob != t.gob) return fail(Why::Gob);
        if (o.model != t.model) return fail(Why::Model);
        if (o.root != t.root) return fail(Why::Root);
        return true;
    };
    if (t.phase == 0) {
        if (o.server) {
            if (o.server_area != t.area) return fail(Why::Area);
            if (o.hp > 0 && !t.droid_live53) return fail(Why::Alive);
            if (o.hp <= 0) t.droid_live53 = false;
            if (!o.client) return fail(Why::ClientGone);
            return triple() && observed();
        }
        if (!follow_corpse || t.droid_live53) return fail(Why::ServerGone);
        t.phase = 1;
        k.phase = 1;
        k.rebound = true; // event 0xB deleted the server creature: follow the client corpse
    }
    if (t.phase != 1) return fail(Why::Identity);
    if (o.server) return fail(Why::ServerBack); // resurrection or server id reuse
    if (!o.client) {
        // corpse=1 bags (Rancor/Krayt) move the model to a placeable and delete the client creature without AddCorpse.
        if (!t.ring_seen && valid_bag(t.bag) && !t.bag_logged) {
            t.bag_logged = true;
            k.bag_refused = true;
        }
        return fail(Why::ClientGone);
    }
    if (o.client_obj != t.client_obj) return fail(Why::ClientObj);
    // A different client area fails. A null area (object detached from its area list) keeps the same live Gob, so the
    // triple still decides; it is reported once (inferred safe: hooks compare pointers, the Gob comes from the live
    // cc).
    if (o.client_area && o.client_area != t.client_area) return fail(Why::Area);
    if (!o.client_area && !t.area_detached) {
        t.area_detached = true;
        k.area_detached = true;
    }
    return triple() && observed();
}
// Phase 2 policy (corpse=1 bags). Accept only a qualified profile whose bag placeable shows the saved triple and whose
// live hierarchy hash equals the profile's. c007 ships kBagQualified=false, so the native path only logs the refusal.
struct BagObservation {
    bool resolved = false, placeable = false;
    uintptr_t gob = 0, model = 0, root = 0;
    std::string hierarchy;
};
inline bool bag_rebind_ok(const Track& t, const BagObservation& b, const std::string& profile_hierarchy, bool qualified,
                          const char*& why) {
    if (!qualified) {
        why = "bag_unqualified";
        return false;
    }
    if (!valid_bag(t.bag) || !b.resolved || !b.placeable) {
        why = "bag_missing";
        return false;
    }
    if (!b.gob || b.gob != t.gob || b.model != t.model || b.root != t.root) {
        why = "bag_triple";
        return false;
    }
    if (b.hierarchy.empty() || b.hierarchy != profile_hierarchy) {
        why = "bag_hierarchy";
        return false;
    }
    why = "ok";
    return true;
}
// phase mirrors the backend; life = unpaused seconds since the cut; born orders entries for the long-lived cap.
struct Entry {
    Identity id;
    uint32_t sequence = 0, body = 0, part = 0;
    const Profile* profile = nullptr;
    Drop drop;
    bool hidden = false;
    uint8_t phase = 0;
    float life = 0;
    uint32_t born = 0;
    uint32_t blade_colour = 0xffffffffu;
    bool droid_live53 = false;
    unsigned droid_weapon_mask53 = 0;
    uint32_t weapon[3]{};
    unsigned carried = 0;
}; // Carried-weapon copy visuals (0 = none) and the carried count
inline bool (*rag01_step_owner)(const Entry&) = nullptr;
// Keep a small set of actual posed exterior points for the room sweeps.
inline void witnesses52(Drop& d) {
    float limits[6]{};
    for (const V p : d.points) {
        const V v = p - d.com;
        const float projection[] = {v.x, -v.x, v.y, -v.y, v.z, -v.z};
        for (unsigned i = 0; i < 6; ++i)
            if (projection[i] > limits[i]) {
                limits[i] = projection[i];
                d.witness52[i] = v;
            }
    }
}
inline bool (*room_clear52)(const Entry&, V, Q, float) = nullptr;
inline void (*flight_log52)(const Entry&, const char*) = nullptr;

template <class Probe> bool step52(Entry& e, float dt, const Config& c, bool paused, Probe&& probe) {
    auto& d = e.drop;
    const V start = d.position;
    const Q orientation = d.orientation;
    const float ground = d.ground, bottom = d.bottom;
    const float vz = d.velocity.z;
    const unsigned bounces = d.bounces, blocked = d.blocked, capped = d.capped;
    const bool resting = d.resting;
    if (!step13m(d, dt, c, paused, probe)) return false;
    if (paused || dt <= 0 || (resting && d.settle_age < 0 && quaternion_error(orientation, d.orientation) < 1e-6f))
        return true;
    if (room_clear52 && room_clear52(e, start, orientation, ground)) {
        if (d.blocked != blocked && flight_log52) flight_log52(e, "walkmesh_stop");
        if (d.resting && !resting && flight_log52) flight_log52(e, "landed");
        return true;
    }
    // Keep the last safe horizontal position and rotation. Try a separately checked fall to that floor.
    dt = std::min(dt, c.max_dt);
    d.position = start;
    d.orientation = orientation;
    d.ground = ground;
    d.bottom = bottom;
    d.bounces = bounces;
    d.capped = capped;
    d.velocity = {0, 0, std::min(0.f, vz) - c.gravity * dt};
    d.spin = 0;
    d.settle_age = -1;
    d.position.z = std::max(ground - bottom, start.z + std::min(0.f, vz) * dt - .5f * c.gravity * dt * dt);
    d.resting = d.position.z + bottom <= ground + 1e-5f;
    if (!room_clear52 || !room_clear52(e, start, orientation, ground)) {
        if (flight_log52) flight_log52(e, "retired_unchecked");
        d.age = c.lifetime;
        return false; // Runtime retires the piece and carried visuals and keeps the capped stump.
    }
    if (!d.wall52 && flight_log52) flight_log52(e, "wall_stop");
    d.wall52 = true;
    if (d.resting) {
        d.velocity = {};
        if (!resting && flight_log52) flight_log52(e, "landed");
    }
    return true;
}
namespace detail {
template <class B> auto current(B& b, const Identity& id, Check& k, int) -> decltype(bool(b.current(id, k))) {
    return b.current(id, k);
}
template <class B> bool current(B& b, const Identity& id, Check& k, long) {
    k = Check{};
    const bool v = b.current(id);
    if (!v) k.why = Why::Identity;
    return v;
}
}
// Backend promises: create objects are hidden until publish; hide is atomic; all operations re-resolve IDs and guard
// exact model identity. No server objects.
template <class Backend> struct Runtime {
    Config config;
    Backend backend;
    std::vector<Entry> entries;
    std::set<std::pair<uint32_t, uint32_t>> seen;
    Entry pending;
    bool pending_active = false;
    uint32_t scope_area = 0, scope_epoch = 0, scope_session = 0;
    uint32_t disposed[size_t(Why::Count)]{};
    uint32_t born_next = 0;                              // Per-reason dispose counters
    void (*on_dispose)(const Entry&, Why) = nullptr;     // The native logs every dispose here
    void (*on_cut)(const Entry&) = nullptr;              // Success only, after push_back
    void (*on_cut_dispose)(const Entry&, Why) = nullptr; // presentation values only
    void (*on_cut_piece_retire)(const Entry&) = nullptr; // Retire the cap before releasing the visual ID
    unsigned long_lived() const {
        unsigned n = 0;
        for (auto& e : entries) n += e.phase >= 1 ? 1u : 0u;
        return n;
    }
    void scope(uint32_t area, uint32_t epoch, uint32_t session) {
        (void)epoch;
        if (area != scope_area || session != scope_session) {
            clear(area == scope_area, Why::Scope);
            seen.clear();
        }
        scope_area = area;
        scope_session = session;
        scope_epoch = 0;
    }
    void dispose(Entry& e, bool same_area, Why why = Why::Clear) {
        ++disposed[size_t(why) < size_t(Why::Count) ? size_t(why) : 0];
        if (on_cut_dispose) {
            try {
                on_cut_dispose(e, why);
            } catch (...) {}
        }
        if (on_dispose) {
            try {
                on_dispose(e, why);
            } catch (...) {}
        }
        // Cleanup calls are independent. A failure restoring the source must not skip destroying either owned visual
        // (native backend guards SEH).
        if (same_area) {
            if (e.hidden) {
                try {
                    backend.restore(e.id);
                } catch (...) {}
            }
            try {
                backend.destroy(e.body);
            } catch (...) {}
            try {
                backend.destroy(e.part);
            } catch (...) {}
            for (auto w : e.weapon)
                if (w) {
                    try {
                        backend.destroy(w);
                    } catch (...) {}
                }
        }
        e = {};
    }
    void abort_pending(bool same_area) {
        if (pending_active) {
            dispose(pending, same_area, Why::Abort);
            pending_active = false;
        }
    }
    void clear(bool same_area, Why why = Why::Clear) {
        abort_pending(same_area);
        for (auto& e : entries) dispose(e, same_area, why);
        entries.clear();
    }
    bool cut(const Request& r, const std::string& label, const std::string& model, std::string& why) {
        auto no = [&](const char* s) {
            why = s;
            return false;
        };
        if (!config.enabled || !r.live) return no("disabled");
        if ((!r.lethal && !r.droid_live53) || (!r.saber && !r.droid_break53)) return no("not_lethal_saber");
        if (r.party || r.plot || r.immortal) return no("protected");
        if (r.id.area != scope_area || r.id.session != scope_session) return no("scope");
        auto key = std::make_pair(r.id.target, r.id.generation);
        if (r.id.part_slot) {
            if (!r.droid_break53 ||
                std::any_of(entries.begin(), entries.end(), [&](const Entry& e) { return same(e.id, r.id); }))
                return no("droidparts53_replay");
            // The caller admits one lethal batch. Additional branches share that receipt.
            if (r.lethal && !seen.count(key)) {
                if (seen.size() >= 4096) return no("receipt_limit");
                seen.insert(key);
            }
        } else {
            if (seen.count(key)) return no("replay");
            if (seen.size() >= 4096) return no("receipt_limit");
            seen.insert(key);
        }
        const auto* p = r.exact_profile ? resolve(config, label, model, r.limb, &r.exact_profile->joint)
                                        : resolve_legacy(config, label, model, r.limb);
        if (!p || (r.exact_profile && r.exact_profile != p)) return no("no_profile");
        if (r.droid_break53 && (!p->mechanical || !r.exact_profile)) return no("not_mechanical_profile");
        if (!p->built || !p->reviewed) return no("assets_unqualified");
        // Live-target (phase 0) entries are never evicted for a newcomer; with no long-lived entry the cut is still
        // refused (limit). c007 integration: the chosen entry is disposed only after the newcomer has passed every
        // later step and was pushed (ground, create, attach, hide, publish). A newcomer that fails late evicts nothing.
        // The vector briefly holds limit+1 entries; nothing else reads it inside cut.
        size_t evict = entries.size();
        if (entries.size() >= config.limit) {
            if (r.exact_profile && !r.picked355)
                return no("ragdism07_piece_capacity"); // A picked cut evicts like a legacy one
            for (size_t i = 0; i < entries.size(); ++i)
                if (entries[i].phase >= 1 && (evict == entries.size() || entries[i].born < entries[evict].born))
                    evict = i;
            if (evict == entries.size()) return no("limit");
        }
        if (!finite(r.origin) || !finite(r.velocity) || !backend.validate(r.id, *p)) return no("identity_or_assets");
        const bool evicting = evict != entries.size(); // L-d remainder: decided now, disposed after push_back
        pending = {};
        pending_active = true;
        Entry& e = pending;
        e.id = r.id;
        e.sequence = r.sequence;
        e.profile = p;
        e.drop.position = r.origin;
        e.drop.velocity = r.velocity;
        e.drop.bottom = p->bottom;
        e.born = ++born_next;
        e.blade_colour = r.blade_colour;
        e.droid_live53 = r.droid_live53;
        e.droid_weapon_mask53 = r.droid_weapon_mask53;
        e.drop.checked52 = r.checked52;
        e.drop.torso52 = r.torso52;
        e.drop.point52 = r.point52;
        e.drop.blade52 = r.blade52;
        e.drop.motion = config.motion13m || r.droid_break53;
        e.drop.spin_axis = r.spin_axis;
        e.drop.spin = std::isfinite(r.spin) ? std::clamp(r.spin, 0.f, 20.f) : 0.f;
        try {
            if (!backend.ground(r.id, r.origin, e.drop.ground) || !std::isfinite(e.drop.ground) ||
                e.drop.ground > r.origin.z) {
                abort_pending(true);
                return no("no_walkmesh");
            }
            if (!p->subtree || p->has_patch) {
                e.body = backend.create(r.gore62_stump ? *r.gore62_stump : (p->subtree ? p->patch : p->body), true,
                                        r.id, r.origin);
                if (!e.body) {
                    abort_pending(true);
                    return no("body_create");
                }
            }
            e.part = backend.create(r.gore62_part ? *r.gore62_part : p->part, false, r.id, r.origin);
            if (!e.part) {
                abort_pending(true);
                return no("part_create");
            }
            if (!backend.attach(e) || !backend.current(r.id)) {
                abort_pending(true);
                return no("attach_or_identity");
            }
            // Arm restoration before hide: a backend may change visibility and then report a fault. Restore is
            // identity-checked and idempotent.
            e.hidden = true;
            if (!backend.hide(r.id)) {
                abort_pending(true);
                return no("hide");
            }
            if (!backend.publish(e)) {
                abort_pending(true);
                return no("publish");
            }
            entries.push_back(e);
            pending = {};
            pending_active = false;
            if (on_cut) {
                try {
                    on_cut(entries.back());
                } catch (...) {}
            } // SABERVFX03 cannot change cut success
            if (evicting) {
                dispose(entries[evict], true, Why::Cap);
                entries.erase(entries.begin() + std::ptrdiff_t(evict));
            } // dispose never throws
            why = "ok";
            return true;
        } catch (...) {
            abort_pending(true);
            return no("backend_exception");
        }
    }
    // At most min(kLongLivedCap, limit) entries may outlive their server creature; the oldest goes first.
    void cap_long_lived() {
        const unsigned cap = std::min<unsigned>(kLongLivedCap, config.limit);
        for (;;) {
            size_t oldest = entries.size();
            unsigned n = 0;
            for (size_t i = 0; i < entries.size(); ++i)
                if (entries[i].phase >= 1) {
                    ++n;
                    if (oldest == entries.size() || entries[i].born < entries[oldest].born) oldest = i;
                }
            if (n <= cap || oldest == entries.size()) return;
            dispose(entries[oldest], true, Why::Cap);
            entries.erase(entries.begin() + std::ptrdiff_t(oldest));
        }
    }
    void tick(float dt, bool paused) {
        for (auto it = entries.begin(); it != entries.end();) {
            Check k;
            bool valid = detail::current(backend, it->id, k, 0);
            it->phase = k.phase;
            Why why = valid ? Why::None : (k.why == Why::None ? Why::Identity : k.why);
            if (valid && !paused && std::isfinite(dt) && dt > 0) it->life += dt;
            // Flight with walkmesh-checked XY steps;
            const bool owns = valid && it->part && rag01_step_owner && rag01_step_owner(*it);
            if (owns) it->drop.age = it->life;
            auto probe = [&](V p, float& z) { return backend.ground(it->id, p, z); };
            const bool stepped =
                !(valid && it->part) || (owns                 ? it->life < config.lifetime
                                         : it->drop.checked52 ? step52(*it, dt, config, paused, probe)
                                         : it->drop.motion    ? step13m(it->drop, dt, config, paused, probe)
                                                              : step(it->drop, dt, config, paused));
            if (!stepped) {
                if (it->drop.age >= config.lifetime) {
                    if (on_cut_piece_retire) {
                        try {
                            on_cut_piece_retire(*it);
                        } catch (...) {}
                    }
                    backend.destroy(it->part);
                    it->part = 0;
                    for (auto& w : it->weapon)
                        if (w) {
                            backend.destroy(w);
                            w = 0;
                        }
                } else {
                    valid = false;
                    why = Why::Step;
                }
            }
            // Retiring the detached part must not regrow the corpse's limb.
            if (valid && !backend.move(*it)) {
                valid = false;
                why = Why::Move;
            }
            if (!valid) {
                dispose(*it, true, why);
                it = entries.erase(it);
            } else
                ++it;
        }
        cap_long_lived();
    }
};
enum class TickResult { Run, Hold, Gap, Torn, Scope, Fault };
struct Lifecycle {
    bool torn = false, holding = false;
    bool begin_hold(bool no_world) {
        const bool entered = !holding;
        holding = true;
        torn = torn || no_world;
        return entered;
    }
};
inline bool hold_resumed(bool was_held, TickResult result) {
    return was_held && result == TickResult::Run;
}
template <class B>
TickResult lifecycle_tick(Runtime<B>& r, Lifecycle& l, uint32_t area, uint32_t session, float dt, bool paused,
                          bool loading, bool no_world, bool fault) {
    if (fault) {
        if (!r.entries.empty() || r.pending_active) r.clear(true, Why::Fault);
        r.backend.reset_records();
        l = {};
        return TickResult::Fault;
    }
    if (loading || no_world) {
        l.begin_hold(no_world);
        return TickResult::Hold;
    }
    if (l.torn) {
        r.clear(false, Why::Torn);
        r.seen.clear();
        r.backend.reset_records();
        l = {};
        return TickResult::Torn;
    }
    if (area == 0x7f000000u) return TickResult::Gap;
    bool held = l.holding;
    l.holding = false;
    if (area != r.scope_area || session != r.scope_session) {
        // A new scope after a loading hold may reuse IDs. Never restore there.
        if (held) r.clear(false, Why::Scope);
        r.scope(area, 0, session);
        r.backend.reset_records();
        return TickResult::Scope;
    }
    r.tick(dt, paused);
    r.backend.prune(r.entries, r.pending, r.pending_active);
    return TickResult::Run;
}
}
