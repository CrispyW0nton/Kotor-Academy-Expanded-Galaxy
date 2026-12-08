#pragma once
// Per-body retarget profile for the large humanoid K2 bodies (Wookiee M/F, Hanharr, the kja_wook*_pc player bodies).
//  - scale-aware offsets: JA's uniform modelScale is read back from the packet's own bone lengths (JA scales exported
//    translations by modelScale about the feet: cg_players.cpp 7216-7219 lifts the origin by 24*(s-1) before
//    KJA_PosePlayerEntity captures it), so K2 never needs a wire field and a JA build without the scale stays correct.
//  - kap legs (knee-angle preserving): legs start at the K2 hip socket and one vertical body lift per frame keeps each
//    knee at JA's own extension ratio (smaller lift of the two legs, clamped, first-order damped).
//  - a posture layer measured from KOTOR II's own Wookiee animations (design 4.1/4.2), weighted by the JA animation
//    state (acrobatics 0, attacks 0.25, weapon ready 0.5, free locomotion 1) and blended critically damped.
//  - face write mask (talkdummy/eyes/teeth keep K2's own animation), grip curl bias, left-hand weapon lock for
//    two-handed weapons, and the ARMS02 rebase as a family fallback while the packet is at unit scale.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "pose_core_v004.h"
#include "../../protocol/kja_anim_class_WOOKIEE01_v001.h"
#include "../../protocol/kja_equipment_v001.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace kja_wookiee {
using namespace kja_pose;
constexpr double deg = pi / 180;
struct PostureVec {
    double spine = 0, neck = 0, pelvis = 0, relax = 0, abduct = 0;
}; // degrees, degrees, metres, degrees, degrees
struct Posture {
    std::string id;
    PostureVec idle, walk, run, brawl;
    double blend_ms = 150;
};
struct GripAxis {
    std::string node;
    V axis{};
};
struct Grip {
    std::string id;
    std::vector<GripAxis> axes;
};
struct Profile {
    std::string id;
    std::vector<std::string> maps; // lower-case globs on the bound map name
    int leg_mode = 2;
    double kap_up = .15, kap_down = .15, kap_tau_ms = 60;
    int arm_rebase = 1; // 0 off, 1 only while the packet is at unit scale, 2 always
    std::string posture_id, grip_id;
    double posture_pct = 100;
    const Posture* posture = nullptr;
    const Grip* grip = nullptr;
    std::vector<std::string> face_mask;            // subtree roots, lower case
    double curl_a = 0, curl_c = 0, curl_thumb = 0; // degrees per finger joint
    bool lhand_lock = true;
    double human_hook_r = .0921, human_hook_l = .0836;
    bool npc_floor = true; // human hooks = pmbbm (JA's male proportions)
    std::string hull;
    double configured_scale = 0; // PLAYDROID [organic_large] <hull>_scale, for the mismatch log only
    // (adversarial verify 1 + 4).
    int pole = 1;          // 0 = position, 1 = hinge
    bool foot_flat = true; // JA standing sole -> K2 bind sole (constant foot-local rotation)
    // JA's bind talus is 16.3-17.6 deg away from it.
    V ja_sole_up[2]{{-0.5763, -0.0435, 0.8161}, {-0.6134, 0.0220, 0.7894}};
    bool plant_align = true;
    double plant_gap_m[2] = {.025, .05}, plant_tilt_deg[2] = {8, 15};
    // limb_hinge=k2 rebuilds knees/elbows as pure hinges about the rig's own axis (pose_core Extras::limb_hinge).
    bool limb_hinge = false;
    V hinge_axis[4]{};
    bool hinge_axis_set[4]{};
    double twist_max_deg = 100; // l_knee, r_knee, l_elbow, r_elbow; twist: knees only
    // Defaults = off.
    double kap_fold_deg = 0, thigh_guard_deg[2] = {180, 180}, forearm_roll_pct = 0, step_floor_m[2] = {0, 0},
           knee_clear_turn_deg = 180;
};
struct Registry {
    std::vector<Profile> profiles;
    std::vector<Posture> postures;
    std::vector<Grip> grips;
    std::string error;
};
inline bool enabled = false;
inline Registry registry;
inline void (*logger)(const char*, ...) = nullptr;

inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c + 32);
    return s;
}
inline std::string trim(const std::string& s) {
    auto a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
inline void need(bool v, const char* why) {
    if (!v) throw std::runtime_error(why);
}
inline bool glob(const std::string& pattern, const std::string& text) {
    size_t p = 0, t = 0, star = std::string::npos, retry = 0;
    while (t < text.size()) {
        if (p < pattern.size() && (pattern[p] == '?' || pattern[p] == text[t])) {
            ++p;
            ++t;
        } else if (p < pattern.size() && pattern[p] == '*') {
            star = p++;
            retry = t;
        } else if (star != std::string::npos) {
            p = star + 1;
            t = ++retry;
        } else
            return false;
    }
    while (p < pattern.size() && pattern[p] == '*') ++p;
    return p == pattern.size();
}
inline std::vector<std::string> csv(const std::string& v) {
    std::vector<std::string> out;
    std::istringstream in(v);
    std::string x;
    while (std::getline(in, x, ',')) {
        x = trim(x);
        if (!x.empty()) out.push_back(lower(x));
    }
    return out;
}
inline double num(const std::string& v, double lo, double hi, const char* why) {
    char* end = nullptr;
    const std::string t = trim(v);
    const double d = strtod(t.c_str(), &end);
    need(!t.empty() && end == t.c_str() + t.size() && std::isfinite(d) && d >= lo && d <= hi, why);
    return d;
}
inline std::vector<double> nums(const std::string& v, size_t n, double lo, double hi, const char* why) {
    std::vector<double> out;
    std::istringstream in(v);
    std::string x;
    while (std::getline(in, x, ',')) out.push_back(num(x, lo, hi, why));
    need(out.size() == n, why);
    return out;
}
inline bool node_token(const std::string& s) {
    if (s.empty() || s.size() > 63) return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
// Strict, bounded parse: unknown sections/keys, duplicates, dangling references and out-of-range values refuse the
// file.
inline bool parse(const std::string& text, Registry& out) {
    out = Registry{};
    try {
        need(text.size() <= 256 * 1024, "profile INI size");
        std::istringstream in(text);
        std::string line, sec;
        bool version = false;
        Profile* pr = nullptr;
        Posture* po = nullptr;
        Grip* gr = nullptr;
        std::vector<std::string> sections, keys;
        // Pointers into vectors are re-taken after every push_back below (the vectors are reserved first).
        out.profiles.reserve(16);
        out.postures.reserve(16);
        out.grips.reserve(16);
        while (std::getline(in, line)) {
            const auto c = line.find(';');
            if (c != std::string::npos) line.resize(c);
            line = trim(line);
            if (line.empty()) continue;
            if (line.front() == '[') {
                need(line.back() == ']', "section syntax");
                sec = lower(trim(line.substr(1, line.size() - 2)));
                need(std::find(sections.begin(), sections.end(), sec) == sections.end(), "duplicate section");
                sections.push_back(sec);
                keys.clear();
                pr = nullptr;
                po = nullptr;
                gr = nullptr;
                auto id = [&](size_t n) {
                    const std::string s = sec.substr(n);
                    need(node_token(s), "section id");
                    return s;
                };
                if (sec.rfind("profile.", 0) == 0) {
                    need(out.profiles.size() < 16, "profile count");
                    out.profiles.push_back(Profile{});
                    pr = &out.profiles.back();
                    pr->id = id(8);
                } else if (sec.rfind("posture.", 0) == 0) {
                    need(out.postures.size() < 16, "posture count");
                    out.postures.push_back(Posture{});
                    po = &out.postures.back();
                    po->id = id(8);
                } else if (sec.rfind("grip.", 0) == 0) {
                    need(out.grips.size() < 16, "grip count");
                    out.grips.push_back(Grip{});
                    gr = &out.grips.back();
                    gr->id = id(5);
                } else
                    need(sec == "format", "unknown section");
                continue;
            }
            const auto eq = line.find('=');
            need(eq != std::string::npos, "assignment");
            const std::string k = lower(trim(line.substr(0, eq))), v = trim(line.substr(eq + 1));
            need(std::find(keys.begin(), keys.end(), k) == keys.end(), "duplicate key");
            keys.push_back(k);
            if (sec == "format") {
                if (k == "version") {
                    need(v == "1", "version");
                    version = true;
                } else if (k == "units")
                    need(v == "metres_degrees", "units");
                else
                    need(false, "format key");
            } else if (pr) {
                if (k == "maps") {
                    pr->maps = csv(v);
                    need(!pr->maps.empty() && pr->maps.size() <= 16, "maps");
                    for (auto& m : pr->maps) need(m.size() <= 32, "map glob");
                } else if (k == "leg_mode") {
                    need(v == "default" || v == "anchored" || v == "kap", "leg_mode");
                    pr->leg_mode = v == "kap" ? 2 : v == "anchored" ? 1 : 0;
                } else if (k == "kap_up_m")
                    pr->kap_up = num(v, 0, .5, "kap_up_m");
                else if (k == "kap_down_m")
                    pr->kap_down = num(v, 0, .5, "kap_down_m");
                else if (k == "kap_tau_ms")
                    pr->kap_tau_ms = num(v, 0, 1000, "kap_tau_ms");
                else if (k == "arm_rebase") {
                    need(v == "off" || v == "fallback" || v == "always", "arm_rebase");
                    pr->arm_rebase = v == "always" ? 2 : v == "fallback" ? 1 : 0;
                } else if (k == "posture") {
                    pr->posture_id = lower(v);
                    need(pr->posture_id == "off" || node_token(pr->posture_id), "posture id");
                } else if (k == "posture_pct")
                    pr->posture_pct = num(v, 0, 150, "posture_pct");
                else if (k == "face_mask") {
                    pr->face_mask = csv(v);
                    need(pr->face_mask.size() <= 16, "face_mask");
                    for (auto& n : pr->face_mask) need(node_token(n), "face_mask node");
                } else if (k == "grip_curl_bias_deg") {
                    auto a = nums(v, 3, -30, 30, "grip_curl_bias_deg");
                    pr->curl_a = a[0];
                    pr->curl_c = a[1];
                    pr->curl_thumb = a[2];
                } else if (k == "grip") {
                    pr->grip_id = lower(v);
                    need(pr->grip_id == "off" || node_token(pr->grip_id), "grip id");
                } else if (k == "lhand_lock") {
                    need(v == "0" || v == "1", "lhand_lock");
                    pr->lhand_lock = v == "1";
                } else if (k == "human_hooks_m") {
                    auto a = nums(v, 2, .02, .2, "human_hooks_m");
                    pr->human_hook_r = a[0];
                    pr->human_hook_l = a[1];
                } else if (k == "npc_floor") {
                    need(v == "0" || v == "1", "npc_floor");
                    pr->npc_floor = v == "1";
                } else if (k == "hull") {
                    pr->hull = lower(v);
                    need(pr->hull.empty() || node_token(pr->hull), "hull");
                } else if (k == "pole") {
                    need(v == "hinge" || v == "position", "pole");
                    pr->pole = v == "hinge" ? 1 : 0;
                } else if (k == "foot_flat") {
                    need(v == "0" || v == "1", "foot_flat");
                    pr->foot_flat = v == "1";
                } else if (k == "ja_sole_up_l" || k == "ja_sole_up_r") {
                    auto a = nums(v, 3, -1.0001, 1.0001, "ja_sole_up");
                    V u{a[0], a[1], a[2]};
                    need(std::abs(length(u) - 1) < .01, "ja_sole_up unit");
                    pr->ja_sole_up[k.back() == 'l' ? 0 : 1] = unit(u);
                } else if (k == "plant_align") {
                    need(v == "0" || v == "1", "plant_align");
                    pr->plant_align = v == "1";
                } else if (k == "plant_gap_m") {
                    auto a = nums(v, 2, -.1, .2, "plant_gap_m");
                    need(a[0] < a[1], "plant_gap_m order");
                    pr->plant_gap_m[0] = a[0];
                    pr->plant_gap_m[1] = a[1];
                } else if (k == "plant_tilt_deg") {
                    auto a = nums(v, 2, 0, 45, "plant_tilt_deg");
                    need(a[0] < a[1], "plant_tilt_deg order");
                    pr->plant_tilt_deg[0] = a[0];
                    pr->plant_tilt_deg[1] = a[1];
                } else if (k == "limb_hinge") {
                    need(v == "k2" || v == "off", "limb_hinge");
                    pr->limb_hinge = v == "k2";
                } else if (k == "hinge_axis_l_knee" || k == "hinge_axis_r_knee" || k == "hinge_axis_l_elbow" ||
                           k == "hinge_axis_r_elbow") {
                    const int i = (k[11] == 'l' ? 0 : 1) + (k.find("elbow") != std::string::npos ? 2 : 0);
                    auto a = nums(v, 3, -1.0001, 1.0001, "hinge_axis");
                    V u{a[0], a[1], a[2]};
                    need(std::abs(length(u) - 1) < .01, "hinge_axis unit");
                    pr->hinge_axis[i] = unit(u);
                    pr->hinge_axis_set[i] = true;
                } else if (k == "twist_max_deg")
                    pr->twist_max_deg = num(v, 10, 180, "twist_max_deg");
                else if (k == "kap_fold_deg")
                    pr->kap_fold_deg = num(v, 0, 170, "kap_fold_deg");
                else if (k == "thigh_guard_deg") {
                    auto a = nums(v, 2, 30, 180, "thigh_guard_deg");
                    need(a[0] <= a[1], "thigh_guard_deg order");
                    pr->thigh_guard_deg[0] = a[0];
                    pr->thigh_guard_deg[1] = a[1];
                } else if (k == "forearm_roll_pct")
                    pr->forearm_roll_pct = num(v, 0, 100, "forearm_roll_pct");
                else if (k == "knee_clear_turn_deg")
                    pr->knee_clear_turn_deg = num(v, 0, 180, "knee_clear_turn_deg");
                else if (k == "step_floor_m") {
                    auto a = nums(v, 2, 0, .5, "step_floor_m");
                    need(a[0] < a[1], "step_floor_m order");
                    pr->step_floor_m[0] = a[0];
                    pr->step_floor_m[1] = a[1];
                } else
                    need(false, "profile key");
            } else if (po) {
                auto vec = [&](PostureVec& p) {
                    auto a = nums(v, 5, -60, 60, "posture vector");
                    need(std::abs(a[2]) <= .2, "posture pelvis");
                    need(a[3] >= 0 && a[3] <= 90 && std::abs(a[4]) <= 20, "posture arm");
                    p = {a[0], a[1], a[2], a[3], a[4]};
                };
                if (k == "idle")
                    vec(po->idle);
                else if (k == "walk")
                    vec(po->walk);
                else if (k == "run")
                    vec(po->run);
                else if (k == "brawl")
                    vec(po->brawl);
                else if (k == "blend_ms")
                    po->blend_ms = num(v, 10, 2000, "blend_ms");
                else
                    need(false, "posture key");
            } else if (gr) {
                need(node_token(k), "grip node");
                auto a = nums(v, 3, -1.0001, 1.0001, "grip axis");
                V ax{a[0], a[1], a[2]};
                need(std::abs(length(ax) - 1) < .01, "grip axis unit");
                need(gr->axes.size() < 24, "grip count");
                gr->axes.push_back({k, unit(ax)});
            } else
                need(false, "key outside a section");
        }
        need(version, "missing version");
        need(!out.profiles.empty(), "no profiles");
        for (auto& p : out.profiles) {
            need(!p.maps.empty(), "profile without maps");
            if (!p.posture_id.empty() && p.posture_id != "off") {
                for (auto& q : out.postures)
                    if (q.id == p.posture_id) p.posture = &q;
                need(p.posture != nullptr, "unknown posture");
            }
            if (!p.grip_id.empty() && p.grip_id != "off") {
                for (auto& g : out.grips)
                    if (g.id == p.grip_id) p.grip = &g;
                need(p.grip != nullptr, "unknown grip");
            }
            if (p.limb_hinge)
                for (bool s : p.hinge_axis_set) need(s, "limb_hinge=k2 needs all four hinge_axis keys");
        }
        for (size_t i = 0; i < out.profiles.size(); ++i)
            for (size_t j = i + 1; j < out.profiles.size(); ++j)
                for (auto& a : out.profiles[i].maps)
                    for (auto& b : out.profiles[j].maps) need(a != b, "map listed in two profiles");
        return true;
    } catch (const std::exception& e) {
        const std::string why = e.what();
        out = Registry{};
        out.error = why;
        return false;
    }
}
inline const Profile* profile_for(const char* map_name) {
    if (!enabled || !map_name) return nullptr;
    const std::string n = lower(map_name);
    for (const auto& p : registry.profiles)
        for (const auto& g : p.maps)
            if (glob(g, n)) return &p;
    return nullptr;
}
inline std::string read_text(const wchar_t* path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    std::ostringstream s;
    s << f.rdbuf();
    return s.str();
}
inline void configure(const wchar_t* ini, void (*log)(const char*, ...)) {
    logger = log;
    registry = Registry{};
    enabled = GetPrivateProfileIntW(L"kja", L"wookiee01", 0, ini) != 0;
    if (!enabled) return;
    wchar_t dir[MAX_PATH]{};
    wcsncpy_s(dir, ini, _TRUNCATE);
    if (wchar_t* s = wcsrchr(dir, L'\\'))
        *s = 0;
    else
        dir[0] = 0;
    wchar_t def[MAX_PATH]{}, path[MAX_PATH]{};
    swprintf_s(def, L"%s\\kja_wookiee_WOOKIEE01_v005.ini", dir);
    GetPrivateProfileStringW(L"kja", L"wookiee01_profiles", def, path, MAX_PATH, ini);
    const std::string text = read_text(path);
    if (text.empty() || !parse(text, registry)) {
        enabled = false;
        if (logger)
            logger("WOOKIEE01 configured enabled=0 reason=%s",
                   text.empty() ? "profiles_absent" : registry.error.c_str());
        return;
    }
    wchar_t pd[MAX_PATH]{};
    swprintf_s(pd, L"%s\\kja_playdroid_PLAYDROID01_v001.ini", dir);
    for (auto& p : registry.profiles)
        if (!p.hull.empty()) {
            wchar_t key[96]{}, buf[64]{};
            swprintf_s(key, L"%hs_scale", p.hull.c_str());
            GetPrivateProfileStringW(L"organic_large", key, L"", buf, 64, pd);
            wchar_t* end = nullptr;
            const double v = wcstod(buf, &end);
            p.configured_scale = (end != buf && !*end && std::isfinite(v) && v > .5 && v < 2) ? v : 0;
        }
    if (logger)
        logger("WOOKIEE01 configured enabled=1 profiles=%u postures=%u grips=%u", unsigned(registry.profiles.size()),
               unsigned(registry.postures.size()), unsigned(registry.grips.size()));
}

// scale and offsets
struct ScaleEstimate {
    double s = 1, spread = 0;
    int samples = 0;
    bool ok = false;
};
// JA scales every exported joint translation by the entity modelScale about the feet, and _humanoid limb segments are
// rigid (translation keys are not animated below the root), so packet segment length / bind segment length is the
// scale.
inline ScaleEstimate estimate_scale(const Map& m, const kja_pose_block_v2& p, const T* source53) {
    ScaleEstimate e;
    if (!source53) return e;
    double r[16];
    int n = 0;
    for (const auto& l : m.limbs) {
        if (l.sa < 0 || l.sb < 0 || l.se < 0 || l.sa >= int(p.bone_count) || l.sb >= int(p.bone_count) ||
            l.se >= int(p.bone_count) || l.sa >= 53 || l.sb >= 53 || l.se >= 53)
            continue;
        const int seg[2][2] = {{l.sa, l.sb}, {l.sb, l.se}};
        for (const auto& s : seg) {
            const V a{p.bones[s[0]].p_m[0], p.bones[s[0]].p_m[1], p.bones[s[0]].p_m[2]},
                b{p.bones[s[1]].p_m[0], p.bones[s[1]].p_m[1], p.bones[s[1]].p_m[2]};
            const double c = length(source53[s[1]].p - source53[s[0]].p), w = length(b - a);
            if (c > .05 && std::isfinite(w) && n < 16) r[n++] = w / c;
        }
    }
    e.samples = n;
    if (n < 4) return e;
    std::sort(r, r + n);
    e.s = n % 2 ? r[n / 2] : .5 * (r[n / 2 - 1] + r[n / 2]);
    // Gate 4 %: the non-uniform HB01 proxies (0.96/0.96/1.22) spread > 20 % and keep unit offsets.
    e.spread = (r[n - 1] - r[0]) / std::max(e.s, 1e-9);
    e.ok = e.spread < .04 && e.s > .5 && e.s < 2;
    return e;
}
struct OffsetSet {
    const Map* map = nullptr;
    int milli = 1000;
    std::vector<T> off;
};
inline std::vector<OffsetSet> offset_cache;
// offset = inverse(S * source) * K2_bind with S a uniform scale about the feet-frame origin (rotation unchanged).
inline const T* offsets_for(const Map& m, int milli, const T* source53) {
    if (!source53 || milli == 1000) return nullptr;
    for (auto& o : offset_cache)
        if (o.map == &m && o.milli == milli) return o.off.data();
    if (offset_cache.size() >= 16) offset_cache.erase(offset_cache.begin());
    OffsetSet o;
    o.map = &m;
    o.milli = milli;
    o.off.resize(m.count);
    const double s = milli / 1000.0;
    for (int i = 0; i < m.count; ++i) {
        const auto& e = m.entries[i];
        if (e.source < 0 || e.source >= 53) {
            o.off[i] = T{};
            continue;
        }
        T src = source53[e.source];
        src.p = src.p * s;
        o.off[i] = mul(inverse(src), e.bind);
    }
    offset_cache.push_back(std::move(o));
    return offset_cache.back().off.data();
}

// per body state
struct Equip {
    bool valid = false;
    uint32_t right = KJA_W_NONE, left = KJA_W_NONE;
};
struct Inputs {
    int32_t legs_anim = -1, torso_anim = -1;
    Equip equip{};
    double dt = 0;
    bool reset = false;
    bool npc = false;
};
struct Spring {
    double x = 0, v = 0;
    // Exact critically damped step toward t (omega in 1/s); unconditionally stable for any dt.
    void step(double t, double omega, double dt) {
        const double d = x - t, e = std::exp(-omega * dt), k = v + omega * d;
        x = t + (d + k * dt) * e;
        v = (v - omega * k * dt) * e;
    }
};
struct BodyState {
    const Profile* prof = nullptr;
    const Map* map = nullptr;
    bool masked[max_nodes]{};
    int masked_count = 0;
    int finger[24]{};
    V finger_axis[24]{};
    double finger_bias[24]{};
    bool finger_right[24]{};
    int finger_count = 0;
    int pelvis = -1, spine_lower = -1, spine_upper = -1, neck_lower = -1, neck_upper = -1, head_level = -1,
        right_arm = -1, left_arm = -1;
    double lift = 0;
    bool lift_reset = true;
    Spring post[5];
    Spring follow;
    bool post_valid = false;
    int milli = 1000;
    int mismatch = 0;
    bool mismatch_logged = false;
    uint64_t last_qpc = 0;
    uint32_t last_epoch = 0;
    bool grip_right = false, grip_left = false;
    V hook_r{}, hook_l{}; // left-hand lock palm corrections (hand-local), see Extras::lock_hook_r
    int foot[2] = {-1, -1};
    T foot_fix[2]{};
    V foot_up[2]{};
    bool foot_ok = false;
    int hinge_guards = 0;
    bool hinge_logged = false;
    V hinge_local[4]{};
    int twist_limits = 0;
    bool twist_logged = false; // Per limb index, from the profile by limb-root name
    int thigh_guards = 0;
    bool thigh_logged = false;
    // diagnostics since the last report
    double max_lift = 0, min_lift = 0, max_lock = 0, max_post = 0;
    int state = 0;
};
inline int index_of(const Map& m, const char* name) {
    for (int i = 0; i < m.count; ++i)
        if (m.entries[i].name && !_stricmp(m.entries[i].name, name)) return i;
    return -1;
}
inline bool bind(BodyState& b, const Map& m) {
    b = BodyState{};
    b.prof = profile_for(m.name);
    if (!b.prof) return false;
    b.map = &m;
    for (int i = 0; i < m.count; ++i) {
        const std::string n = lower(m.entries[i].name ? m.entries[i].name : "");
        const int p = m.entries[i].parent;
        bool root = false;
        for (const auto& f : b.prof->face_mask)
            if (n == f) root = true;
        b.masked[i] = root || (p >= 0 && b.masked[p]);
        if (b.masked[i]) ++b.masked_count;
    }
    b.pelvis = index_of(m, "pelvis_g");
    b.spine_lower = index_of(m, "torso_g");
    b.spine_upper = index_of(m, "torsoupr_g");
    b.neck_lower = index_of(m, "necklwr_g");
    b.neck_upper = index_of(m, "neck_g");
    b.head_level = index_of(m, "hturn_g");
    if (b.head_level < 0) b.head_level = index_of(m, "head_g");
    for (int li = 0; li < 4; ++li) {
        const auto& l = m.limbs[li];
        if (l.leg || l.e < 0 || l.e >= m.count) continue;
        if (!_stricmp(m.entries[l.e].name, "rhand_g"))
            b.right_arm = li;
        else if (!_stricmp(m.entries[l.e].name, "lhand_g"))
            b.left_arm = li;
    }
    // Palm correction: the K2 rhand/lhand weapon hooks (children of rhand_g/lhand_g) minus the same direction at human
    // length.
    auto hook = [&](const char* node, const char* hand, double human) -> V {
        const int i = index_of(m, node);
        if (i < 0) return V{};
        const int p = m.entries[i].parent;
        if (p < 0 || _stricmp(m.entries[p].name, hand)) return V{};
        const V r = m.entries[i].rest.p;
        const double n = length(r);
        return n > 1e-6 ? r * (1 - std::min(human / n, 1.0)) : V{};
    };
    b.hook_r = hook("rhand", "rhand_g", b.prof->human_hook_r);
    b.hook_l = hook("lhand", "lhand_g", b.prof->human_hook_l);
    b.foot_ok = true;
    for (int s = 0; s < 2; ++s) {
        const auto& l = m.limbs[s * 2];
        if (!l.leg || l.e < 0 || l.e >= m.count || m.entries[l.e].source < 0) {
            b.foot_ok = false;
            continue;
        }
        const auto& e = m.entries[l.e];
        b.foot[s] = l.e;
        b.foot_up[s] = unit(rotate(inverse(e.bind), V{0, 0, 1}));
        b.foot_fix[s] = aim(b.foot_up[s], rotate(inverse(e.offset), unit(b.prof->ja_sole_up[s])));
    }
    // K2 hinge per limb index, chosen by the limb root's node name (a limb with another root keeps the old solve)
    if (b.prof->limb_hinge)
        for (int li = 0; li < 4; ++li) {
            const auto& l = m.limbs[li];
            if (l.a < 0 || l.a >= m.count || !m.entries[l.a].name) continue;
            const char* n = m.entries[l.a].name;
            const int k = !_stricmp(n, "lthigh_g")   ? 0
                          : !_stricmp(n, "rthigh_g") ? 1
                          : !_stricmp(n, "lbicep_g") ? 2
                          : !_stricmp(n, "rbicep_g") ? 3
                                                     : -1;
            if (k >= 0) b.hinge_local[li] = b.prof->hinge_axis[k];
        }
    if (b.prof->grip)
        for (const auto& g : b.prof->grip->axes) {
            const int i = index_of(m, g.node.c_str());
            if (i < 0 || b.finger_count >= 24) continue;
            const std::string n = lower(m.entries[i].name);
            const double bias = n.find("thumb") != std::string::npos   ? b.prof->curl_thumb
                                : n.find("afngr") != std::string::npos ? b.prof->curl_a
                                : n.find("cfngr") != std::string::npos ? b.prof->curl_c
                                                                       : 0;
            if (std::abs(bias) < 1e-9) continue;
            b.finger[b.finger_count] = i;
            b.finger_axis[b.finger_count] = g.axis;
            b.finger_bias[b.finger_count] = bias * deg;
            b.finger_right[b.finger_count] = n[0] == 'r';
            ++b.finger_count;
        }
    static const Map* logged = nullptr;
    int hinged = 0;
    for (const V& h : b.hinge_local) hinged += length(h) > .5;
    if (logger && logged != &m) {
        logged = &m;
        logger(
            "WOOKIEE01 bind map=%s profile=%s leg=%s posture=%s face_mask=%d fingers=%d lhand_lock=%d npc_floor=%d pole=%s foot_flat=%d plant_align=%d limb_hinge=%d",
            m.name, b.prof->id.c_str(),
            b.prof->leg_mode == 2   ? "kap"
            : b.prof->leg_mode == 1 ? "anchored"
                                    : "default",
            b.prof->posture ? b.prof->posture->id.c_str() : "off", b.masked_count, b.finger_count,
            int(b.prof->lhand_lock), int(b.prof->npc_floor), b.prof->pole ? "hinge" : "position",
            int(b.prof->foot_flat && b.foot_ok), int(b.prof->plant_align && b.foot_ok), hinged);
    }
    return true;
}
inline bool two_handed_class(uint32_t c) {
    return c == KJA_W_STAFF || c == KJA_W_MELEE_STAFF || c == KJA_W_RIFLE || c == KJA_W_REPEATER || c == KJA_W_SNIPER ||
           c == KJA_W_HEAVY;
}
// Posture target for this frame (design 4.2 table). Follow = hands follow the posture; pelvis term only where the legs
// are free. Unknown/cinematic classes get the attack weight (small, hands fixed).
struct Target {
    PostureVec v;
    double follow = 0;
    double weight = 0;
    int state = 0;
};
inline Target target(const Profile& pr, const Inputs& in) {
    Target t;
    if (!pr.posture) return t;
    const Posture& P = *pr.posture;
    const int lc = kja_anim_class::kind(in.legs_anim), tc = kja_anim_class::kind(in.torso_anim);
    const uint8_t tf = kja_anim_class::of(in.torso_anim);
    const bool unarmed = in.equip.valid && in.equip.right == KJA_W_NONE && in.equip.left == KJA_W_NONE;
    const PostureVec& loco = lc == kja_anim_class::run ? P.run : lc == kja_anim_class::walk ? P.walk : P.idle;
    const PostureVec* base = &loco;
    double w = 1;
    bool hands = true, pelvis = true;
    int st = lc == kja_anim_class::run ? 3 : lc == kja_anim_class::walk ? 2 : 1;
    using namespace kja_anim_class;
    if (lc == acro || tc == acro) {
        w = 0;
        hands = false;
        pelvis = false;
        st = 6;
    } else if (lc == attack || tc == attack) {
        w = .25;
        hands = false;
        pelvis = false;
        if (unarmed) base = &P.brawl;
        st = 5;
    } else if (lc == other || tc == other) {
        w = .25;
        hands = false;
        pelvis = false;
        st = 7;
    } else if (tc == ready || lc == ready) {
        w = .5;
        hands = false;
        st = 4;
    } else if (unarmed && (tf & unarmed_idle) && lc != walk && lc != run) {
        base = &P.brawl;
        hands = false;
        st = 8;
    }
    const double k = w * pr.posture_pct / 100;
    t.v = {base->spine * k, base->neck * k, pelvis ? base->pelvis * k : 0, hands ? base->relax : 0,
           hands ? base->abduct : 0};
    t.follow = hands ? 1 : 0;
    t.weight = k;
    t.state = st;
    return t;
}
// Fills x for this frame. source53 = the APPEAR01 bind source (nullptr disables scale-aware offsets).
inline void prepare(BodyState& b, const Map& m, const kja_pose_block_v2& p, const T* source53, const Inputs& in,
                    Extras& x) {
    x = Extras{};
    const Profile& pr = *b.prof;
    const bool reset = in.reset || b.last_epoch != p.ownership_epoch;
    b.last_epoch = p.ownership_epoch;
    const double dt = reset ? 0 : std::clamp(in.dt, 0.0, .25);
    // Scale: the packet's own bone lengths. A non-uniform proxy (spread >= 2 %) keeps unit offsets.
    const ScaleEstimate e = estimate_scale(m, p, source53);
    // The estimate is noisy by ~0.3 %: snap to the configured player scale (within 2 %) or to unit scale (within 1.5 %)
    // so the offsets are exact in both expected cases; anything else uses the estimate (and the player logs
    // scale_mismatch below).
    double s_use = e.ok ? e.s : 1.0;
    if (e.ok) {
        if (!in.npc && pr.configured_scale > 0 && std::abs(e.s - pr.configured_scale) <= .02 * pr.configured_scale)
            s_use = pr.configured_scale;
        else if (std::abs(e.s - 1) <= .015)
            s_use = 1.0;
    }
    const int milli = int(std::lround(s_use * 1000));
    if (std::abs(milli - b.milli) > 2 || reset)
        b.milli = milli; // hysteresis: float noise never thrashes the offset cache
    x.offsets = offsets_for(m, b.milli, source53);
    x.ja_scale = b.milli / 1000.0;
    if (!in.npc && pr.configured_scale > 0) {
        if (std::abs(x.ja_scale - pr.configured_scale) > .02 * pr.configured_scale) {
            if (++b.mismatch >= 10 && !b.mismatch_logged) {
                b.mismatch_logged = true;
                if (logger)
                    logger(
                        "WOOKIEE01 scale_mismatch map=%s configured=%.3f packet=%.3f spread=%.4f (using the packet scale)",
                        m.name, pr.configured_scale, e.s, e.spread);
            }
        } else
            b.mismatch = 0;
    }
    x.leg_mode = pr.leg_mode;
    x.kap_up = pr.kap_up;
    x.kap_down = pr.kap_down;
    x.kap_state = &b.lift;
    x.kap_reset = &b.lift_reset;
    if (reset) b.lift_reset = true;
    x.kap_alpha = pr.kap_tau_ms <= 0 ? 1.0 : 1.0 - std::exp(-dt * 1000 / pr.kap_tau_ms);
    x.arm_rebase = pr.arm_rebase == 2 || (pr.arm_rebase == 1 && std::abs(x.ja_scale - 1) < .01);
    // Posture
    const Target t = target(pr, in);
    b.state = t.state;
    const double omega = pr.posture ? 4.75 / (pr.posture->blend_ms / 1000) : 30;
    const double goal[5] = {t.v.spine, t.v.neck, t.v.pelvis, t.v.relax, t.v.abduct};
    if (reset || !b.post_valid) {
        for (int i = 0; i < 5; ++i) b.post[i] = {goal[i], 0};
        b.follow = {t.follow, 0};
        b.post_valid = true;
    } else {
        for (int i = 0; i < 5; ++i) b.post[i].step(goal[i], omega, dt);
        b.follow.step(t.follow, omega, dt);
    }
    x.posture.spine = b.post[0].x * deg;
    x.posture.neck = b.post[1].x * deg;
    x.posture.pelvis = b.post[2].x;
    x.posture.relax = std::max(0.0, b.post[3].x) * deg;
    x.posture.abduct = b.post[4].x * deg;
    x.posture.follow = std::clamp(b.follow.x, 0.0, 1.0);
    x.pelvis = b.pelvis;
    x.spine_lower = b.spine_lower;
    x.spine_upper = b.spine_upper;
    x.neck_lower = b.neck_lower;
    x.neck_upper = b.neck_upper;
    x.head_level = b.head_level;
    // Left-hand weapon lock: only while JA itself holds the weapon with both hands (a two-handed torso clip: weapon
    // ready/firing, staff stances and runs) AND the equipped weapon is two-handed (when equipment is known).
    const uint8_t tf = kja_anim_class::of(in.torso_anim);
    const bool pose_two = (tf & kja_anim_class::two_handed) != 0;
    const bool two = pose_two && (!in.equip.valid || (two_handed_class(in.equip.right) && in.equip.left == KJA_W_NONE));
    const bool acro = kja_anim_class::kind(in.legs_anim) == kja_anim_class::acro ||
                      kja_anim_class::kind(in.torso_anim) == kja_anim_class::acro;
    x.lhand_lock = pr.lhand_lock && two && !acro && b.right_arm >= 0 && b.left_arm >= 0;
    x.arm_first = b.right_arm;
    x.lock_hook_r = b.hook_r;
    x.lock_hook_l = b.hook_l;
    // Grip curl only on a hand that holds something.
    const int tk = kja_anim_class::kind(in.torso_anim);
    b.grip_right =
        in.equip.valid ? (in.equip.right != KJA_W_NONE) : (tk == kja_anim_class::ready || tk == kja_anim_class::attack);
    b.grip_left = in.equip.valid ? (in.equip.left != KJA_W_NONE || x.lhand_lock) : x.lhand_lock;
    // Hinge pole + sole plane
    x.hinge_pole = pr.pole == 1;
    x.foot_fix_on = pr.foot_flat && b.foot_ok;
    x.plant_align = pr.plant_align && b.foot_ok;
    for (int s = 0; s < 2; ++s) {
        x.foot[s] = b.foot[s];
        x.foot_fix[s] = b.foot_fix[s];
        x.foot_up[s] = b.foot_up[s];
    }
    x.plant_gap[0] = pr.plant_gap_m[0];
    x.plant_gap[1] = pr.plant_gap_m[1];
    x.plant_tilt[0] = pr.plant_tilt_deg[0] * deg;
    x.plant_tilt[1] = pr.plant_tilt_deg[1] * deg;
    // K2-hinge limbs
    x.limb_hinge = pr.limb_hinge;
    for (int li = 0; li < 4; ++li) x.hinge_local[li] = b.hinge_local[li];
    x.twist_max = pr.twist_max_deg * deg;
    x.kap_fold = pr.kap_fold_deg * deg;
    x.forearm_roll = pr.forearm_roll_pct / 100;
    x.knee_clear_turn = pr.knee_clear_turn_deg >= 180 ? pi : pr.knee_clear_turn_deg * deg;
    for (int i = 0; i < 2; ++i) {
        x.thigh_guard[i] = pr.thigh_guard_deg[i] >= 180 ? pi : pr.thigh_guard_deg[i] * deg;
        x.step_floor[i] = pr.step_floor_m[i];
    }
}
inline void after(BodyState& b, const Extras& x) {
    b.max_lift = std::max(b.max_lift, x.lift);
    b.min_lift = std::min(b.min_lift, x.lift);
    b.max_lock = std::max(b.max_lock, x.lock_shift);
    b.max_post = std::max(b.max_post, x.posture_shift);
    b.hinge_guards += x.hinge_guard; // JA bent against the measured hinge convention (expected never)
    if (x.hinge_guard && !b.hinge_logged && logger) {
        b.hinge_logged = true;
        logger(
            "WOOKIEE01 hinge_guard map=%s limbs=%d (JA bend disagrees with the tibia/radius +Y hinge; using JA's own bend offset)",
            b.map ? b.map->name : "?", x.hinge_guard);
    }
    b.twist_limits += x.twist_limited; // Bend plane turned back to twist_max (expected never on JA's own clips)
    if (x.twist_limited && !b.twist_logged && logger) {
        b.twist_logged = true;
        logger("WOOKIEE01 twist_limit map=%s limbs=%d", b.map ? b.map->name : "?", x.twist_limited);
    }
    b.thigh_guards += x.thigh_guarded;
    if (x.thigh_guarded && !b.thigh_logged && logger) {
        b.thigh_logged = true;
        logger("WOOKIEE01 thigh_guard map=%s legs=%d thigh_vs_ja_deg=%.1f", b.map ? b.map->name : "?", x.thigh_guarded,
               x.max_thigh_swing / deg);
    }
}
// Grip curl bias: rotate finger joints about their measured local curl axis (positive = toward the palm), then rebuild
// the finger subtrees. Runs after constrain_throwanim (rigid fingers keep JA rotation at the K2 bone length).
inline void grip(const BodyState& b, const Map& m, Result& r) {
    if (!b.finger_count) return;
    bool dirty[max_nodes]{};
    for (int k = 0; k < b.finger_count; ++k) {
        if (b.finger_right[k] ? !b.grip_right : !b.grip_left) continue;
        const int i = b.finger[k];
        const double h = b.finger_bias[k] * .5, s = std::sin(h);
        const V a = b.finger_axis[k];
        r.local[i] = mul(r.local[i], quaternion(a.x * s, a.y * s, a.z * s, std::cos(h)));
        dirty[i] = true;
    }
    for (int i = 0; i < m.count; ++i) {
        const int p = m.entries[i].parent;
        if (p >= 0 && dirty[p]) dirty[i] = true;
        if (dirty[i]) r.model[i] = p < 0 ? r.local[i] : mul(r.model[p], r.local[i]);
    }
}
inline void describe(const BodyState& b, char* out, size_t n) {
    if (!b.prof) {
        std::snprintf(out, n, "wookiee01=none");
        return;
    }
    int hinged = 0;
    for (const V& h : b.hinge_local) hinged += length(h) > .5;
    std::snprintf(out, n,
                  "wookiee01=%s leg=%s posture=%s mask=%d fingers=%d pole=%s foot_flat=%d plant=%d limb_hinge=%d",
                  b.prof->id.c_str(),
                  b.prof->leg_mode == 2   ? "kap"
                  : b.prof->leg_mode == 1 ? "anchored"
                                          : "default",
                  b.prof->posture ? b.prof->posture->id.c_str() : "off", b.masked_count, b.finger_count,
                  b.prof->pole ? "hinge" : "position", int(b.prof->foot_flat && b.foot_ok),
                  int(b.prof->plant_align && b.foot_ok), hinged);
}
} // namespace kja_wookiee
