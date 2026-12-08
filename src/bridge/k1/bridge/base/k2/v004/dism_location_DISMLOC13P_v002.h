//  GPL-2.0-only. DISMLOC13P: value-only contact selection; K2 retains all damage authority.
#pragma once
#include "mesh_collision_contact_MESHCOLL01_v001.h"
#include <cmath>
#include <cstring>
#include <vector>
namespace kja_dismloc13p {
inline bool enabled = true;
inline bool exchange_lethal(bool on, bool rolled, unsigned result, int damage, int before, int after) {
    return on && rolled && result >= 1 && result <= 3 && damage > 0 && before > 0 && after <= 0;
}
enum Part { Unknown, Head, LeftUpperArm, LeftLowerArm, RightUpperArm, RightLowerArm, LeftLeg, RightLeg, Waist };
inline const char* part_name(Part p) {
    static const char* n[] = {"unknown",         "head",     "left_upper_arm", "left_lower_arm", "right_upper_arm",
                              "right_lower_arm", "left_leg", "right_leg",      "waist"};
    return p >= Unknown && p <= Waist ? n[p] : n[0];
}
inline unsigned limb(Part p) {
    switch (p) {
        case Head: return 1;
        case LeftUpperArm:
        case LeftLowerArm: return 2;
        case RightUpperArm:
        case RightLowerArm: return 3;
        case LeftLeg: return 4;
        case RightLeg: return 5;
        case Waist: return 6;
        default: return 0;
    }
}
inline bool has(const char* s, const char* token) {
    return s && std::strstr(s, token) != nullptr;
}
// Exact native names and common G2 names.
inline Part bone_part(const char* s) {
    if (!s) return Unknown;
    if (has(s, "head") || has(s, "neck") || has(s, "cranium")) return Head;
    const bool left = s[0] == 'l' || has(s, "_left") || has(s, "_l_");
    const bool right = s[0] == 'r' || has(s, "_right") || has(s, "_r_");
    if (left == right)
        return has(s, "torso") || has(s, "pelvis") || has(s, "abdomen") || has(s, "waist") ? Waist : Unknown;
    if (has(s, "leg") || has(s, "thigh") || has(s, "shin") || has(s, "foot") || has(s, "calf"))
        return left ? LeftLeg : RightLeg;
    if (has(s, "forearm") || has(s, "lowerarm") || has(s, "lwrarm") || has(s, "hand") || has(s, "wrist") ||
        has(s, "finger"))
        return left ? LeftLowerArm : RightLowerArm;
    if (has(s, "arm") || has(s, "shoulder") || has(s, "bicep") || has(s, "clav"))
        return left ? LeftUpperArm : RightUpperArm;
    return Unknown;
}
inline Part profile_part(unsigned l, const char* joint) {
    const Part p = bone_part(joint);
    if (l == 2) return p == LeftLowerArm ? LeftLowerArm : LeftUpperArm;
    if (l == 3) return p == RightLowerArm ? RightLowerArm : RightUpperArm;
    return l == 1 ? Head : l == 4 ? LeftLeg : l == 5 ? RightLeg : l == 6 ? Waist : Unknown;
}
inline kja_vec3 sub(kja_vec3 a, kja_vec3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline float dot(kja_vec3 a, kja_vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline kja_vec3 cross(kja_vec3 a, kja_vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline bool unit(kja_vec3 v, kja_vec3& out) {
    const float d = dot(v, v);
    if (!kja_cb::finite(v) || !std::isfinite(d) || d < 1e-10f) return false;
    const float n = 1 / std::sqrt(d);
    out = {v.x * n, v.y * n, v.z * n};
    return true;
}
inline bool blade_plane(const kja_mesh_contact::Surface& s, kja_vec3& out) {
    if (!s.blade) return false;
    const auto axis = sub(s.blade_b, s.blade_a), da = sub(s.blade_a, s.old_a), db = sub(s.blade_b, s.old_b);
    return unit(cross({(da.x + db.x) * .5f, (da.y + db.y) * .5f, (da.z + db.z) * .5f}, axis), out);
}
inline int depth(const std::vector<int>& parents, int n) {
    int d = 0;
    for (; n >= 0 && n < int(parents.size()) && d < 256; n = parents[size_t(n)]) ++d;
    return d;
}
inline bool ancestor(const std::vector<int>& parents, int joint, int bone) {
    for (int n = 0; bone >= 0 && bone < int(parents.size()) && n < 256; ++n, bone = parents[size_t(bone)])
        if (joint == bone) return true;
    return false;
}
struct Candidate {
    Part part = Unknown;
    int joint = -1;
    float distance2 = 0;
};
struct Choice {
    int index = -1;
    Part requested = Unknown;
    bool matched = false;
    const char* why = "no_valid_part";
};
inline Choice choose(const std::vector<Candidate>& parts, const std::vector<int>& parents, int bone, Part requested) {
    Choice c;
    c.requested = requested;
    int rank = -1, deep = -1;
    float nearest = INFINITY;
    for (size_t i = 0; i < parts.size(); ++i) {
        const auto& p = parts[i];
        if (!std::isfinite(p.distance2) || p.distance2 < 0) continue;
        const bool branch = bone >= 0 && ancestor(parents, p.joint, bone);
        // A waist ancestor must never win over an arm/leg hit simply because that limb has no asset.
        const bool semantic = requested != Unknown && p.part == requested;
        const int r = semantic ? (branch ? 3 : 2) : (requested == Unknown && branch ? 1 : 0),
                  d = branch ? depth(parents, p.joint) : 0;
        if (r > rank || (r == rank && (r > 0 && d > deep)) ||
            (r == rank && (r == 0 || d == deep) && p.distance2 < nearest)) {
            c.index = int(i);
            rank = r;
            deep = d;
            nearest = p.distance2;
        }
    }
    c.matched = c.index >= 0 && rank > 0;
    if (c.index >= 0) c.why = c.matched ? "contact_part" : "nearest_valid_part";
    return c;
}
inline bool same_contact(uint32_t session, const kja_cut_event& a, uint32_t other, const kja_cut_event& b) {
    return session == other && a.host_epoch == b.host_epoch && a.hit_sequence == b.hit_sequence &&
           a.target == b.target && a.target_generation == b.target_generation && a.attacker == b.attacker &&
           a.qpc == b.qpc;
}
struct Selection {
    uint32_t session = 0;
    kja_cut_event key{};
    Part requested = Unknown, part = Unknown;
    bool matched = false, plane = false, triangle = false, duel = false;
    char bolt[65]{};
    kja_vec3 normal{};
};
inline Selection selection;
struct SavedSurface {
    uint32_t session = 0;
    kja_cut_event key{};
    kja_mesh_contact::Surface surface{};
    bool used = false;
};
// Presentation data only, captured with the accepted contact.
struct Witness52 {
    kja_vec3 blade{};
    bool head = false;
    const char* source = "outward";
};
inline SavedSurface flight_surface52; // paid throw blade endpoints, never a triangle receipt
inline Witness52 witness52(const kja_mesh_contact::Surface& s) {
    Witness52 w{};
    if (!s.blade) return w;
    const auto a = sub(s.blade_a, s.old_a), b = sub(s.blade_b, s.old_b);
    if (unit({(a.x + b.x) * .5f, (a.y + b.y) * .5f, 0}, w.blade))
        w.source = "blade_sweep";
    else if (unit({s.blade_b.x - s.blade_a.x, s.blade_b.y - s.blade_a.y, 0}, w.blade))
        w.source = "blade_axis";
    return w;
}
inline SavedSurface exchange_surface;
inline void (*sample_exchange)(uint32_t, uint32_t, uint32_t) = nullptr;
inline bool (*read_exchange)(uint32_t, const kja_cb_event&, kja_mesh_contact::Surface&) = nullptr;
inline bool surface(uint32_t session, const kja_cut_event& cut, kja_mesh_contact::Surface& out) {
    if (exchange_surface.used && same_contact(session, cut, exchange_surface.session, exchange_surface.key)) {
        out = exchange_surface.surface;
        return true;
    }
    if (kja_mesh_contact::read_cut && kja_mesh_contact::read_cut(session, cut, out)) return true;
    return kja_mesh_contact::read_blade && kja_mesh_contact::read_blade(session, cut, out);
}
inline void selected(uint32_t session, const kja_cut_event& cut, const Choice& choice, Part part,
                     const kja_mesh_contact::Surface& s, bool plane) {
    selection = {};
    selection.session = session;
    selection.key = cut;
    selection.requested = choice.requested;
    selection.part = part;
    selection.matched = choice.matched && s.triangle;
    selection.triangle = s.triangle;
    selection.plane = plane;
    selection.normal = cut.normal;
    selection.duel =
        exchange_surface.used && same_contact(session, cut, exchange_surface.session, exchange_surface.key);
    const char* bolt = s.bone_name[0] ? s.bone_name : s.node_name[0] ? s.node_name : "segment";
    std::strncpy(selection.bolt, bolt, sizeof(selection.bolt) - 1);
}
struct Stats {
    unsigned matched = 0, fallback = 0, blade_planes = 0, authored_planes = 0;
};
inline Stats stats, logged;
inline void cut_log(uint32_t session, const kja_cut_event& cut, void (*log)(const char*, ...)) {
    if (!enabled || !same_contact(session, cut, selection.session, selection.key)) return;
    if (selection.matched)
        ++stats.matched;
    else
        ++stats.fallback;
    if (selection.plane)
        ++stats.blade_planes;
    else
        ++stats.authored_planes;
    if (log)
        log("DISMLOC13P cut victim=%08x part=%s source=%s contact_bolt=%s requested=%s hit=%u attacker=%08x context=%s matched=%d fallback=%s plane=%.4f,%.4f,%.4f plane_source=%s mesh_plane=authored_cap",
            cut.target, part_name(selection.part), selection.triangle ? "blade" : "fallback", selection.bolt,
            part_name(selection.requested), cut.hit_sequence, cut.attacker,
            selection.duel ? "duel_exchange" : "JA_contact", int(selection.matched),
            selection.matched    ? "none"
            : selection.triangle ? "nearest_valid_part"
                                 : "no_triangle_receipt",
            double(cut.normal.x), double(cut.normal.y), double(cut.normal.z),
            selection.plane ? "blade" : "authored_cap");
}
inline void status(void (*log)(const char*, ...)) {
    if (!enabled || !log || std::memcmp(&stats, &logged, sizeof stats) == 0) return;
    logged = stats;
    log("DISMLOC13P status contact_matched=%u fallback=%u blade_planes=%u authored_planes=%u", stats.matched,
        stats.fallback, stats.blade_planes, stats.authored_planes);
}
}
