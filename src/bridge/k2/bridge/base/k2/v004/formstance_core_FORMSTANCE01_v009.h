#pragma once
#include "pose_core_v004.h"
#include "fp_live_anim_FP4_v001.h"
#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>
#include <cctype>
// Original K2-space rows. No GLA, Movie Duels data, native clip or camera writes. Optional female cells
// [form.N.class.f] (used when the live body map is a PF body), and head rows head_neck_g / head_head_g = qx,qy,qz,qw:
// rotation deltas in head-model space for the head model's own Parts (HEADTURN01). When the head model takes the turn
// (Frame::head_parts) the headhook row is ignored and the hook stays on its bind; otherwise the headhook row is the
// fallback that carries the whole turn.
namespace kja_formstance {
using namespace kja_pose;
struct Row {
    std::string name;
    T rest{}, pose{};
    bool have_rest = false, have_pose = false;
};
struct Pose {
    double ref_leg = 0, pelvis_height = 0;
    std::vector<Row> rows;
    T head_turn[2]{};
    bool have_head[2]{};
};
struct Table {
    Pose pose[7][3];
    Pose female[7][3];
};
struct Config {
    bool enabled = true, npc = true, diagnostics = true, form01_loop = true, frame_continuity = true;
    double in_ms = 220, out_ms = 120;
};
struct Frame {
    bool allowed = false, grounded = false, lit = false, attacking = false, blocking = false, hit = false,
         moving = false, head_parts = false;
    const char* form_gate = nullptr;
    const char* allowed_gate = nullptr;
    const char* body = "unknown"; // diagnostics only
    unsigned form = 0;
    int cls = -1, legs = -1, torso = -1;
    double speed = 0, now = 0, floor_z = 0;
    uint32_t actor = 0, epoch = 0, generation = 0;
};
// FORM01's append-only loop contract: SINGLE=1545+9*form, STAFF=+3, DUAL=+6. Recognize only the settled loop for THIS
// form/class, never its IN/OUT or another form.
inline bool stance_anim(int a, unsigned form = 0, int cls = -1, bool custom = true) {
    return a == kja_fp4_anim::BOTH_STAND2 || a == kja_fp4_anim::BOTH_SABERFAST_STANCE ||
           a == kja_fp4_anim::BOTH_SABERSLOW_STANCE || a == kja_fp4_anim::BOTH_SABERDUAL_STANCE ||
           a == kja_fp4_anim::BOTH_SABERSTAFF_STANCE ||
           (custom && form >= 1 && form <= 7 && cls >= 0 && cls < 3 &&
            a == 1545 + 9 * int(form - 1) +
                     (cls == 2   ? 3
                      : cls == 1 ? 6
                                 : 0));
}
inline bool eligible(const Frame& f, bool custom = true) {
    return f.allowed && f.grounded && f.lit && !f.attacking && !f.blocking && !f.hit && !f.moving && f.form >= 1 &&
           f.form <= 7 && f.cls >= 0 && f.cls < 3 && std::isfinite(f.speed) && f.speed <= .45 && f.speed >= 0 &&
           stance_anim(f.torso, f.form, f.cls, custom) && stance_anim(f.legs, f.form, f.cls, custom);
}
inline const char* frame_refusal(const Config& cfg, const Frame& f) {
    if (!cfg.enabled) return "disabled";
    if (f.form_gate) return f.form_gate;
    if (!f.allowed) return f.allowed_gate ? f.allowed_gate : "scene_or_presentation";
    if (!f.grounded) return "not_grounded";
    if (!f.lit) return "saber_unlit";
    if (f.attacking) return "attacking_or_weapon_time";
    if (f.blocking) return "automatic_parry_or_mouse2";
    if (f.hit) return "recent_hit";
    if (f.moving) return "moving";
    if (f.form < 1 || f.form > 7) return "not_saber_form";
    if (f.cls < 0 || f.cls >= 3) return "weapon_class";
    if (!std::isfinite(f.speed) || f.speed < 0 || f.speed > .45) return "speed";
    if (!stance_anim(f.torso, f.form, f.cls, cfg.form01_loop)) return "torso_anim";
    if (!stance_anim(f.legs, f.form, f.cls, cfg.form01_loop)) return "legs_anim";
    return f.torso >= 1544 && f.legs >= 1544 ? "ready_form01_loop" : "ready";
}
inline const char* class_name(int c) {
    return c == 0 ? "single" : c == 1 ? "dual" : c == 2 ? "staff" : "none";
}
inline std::string trim(std::string s) {
    auto a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == s.npos ? std::string() : s.substr(a, b - a + 1);
}
inline std::string lower(std::string s) {
    for (auto& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
inline bool numbers(std::string s, double* v, int count) {
    for (char& c : s)
        if (c == ',') c = ' ';
    const char* p = s.c_str();
    for (int i = 0; i < count; ++i) {
        char* end = nullptr;
        v[i] = std::strtod(p, &end);
        if (end == p || !std::isfinite(v[i])) return false;
        p = end;
    }
    while (*p && std::isspace(static_cast<unsigned char>(*p))) ++p;
    return !*p;
}
inline bool transform(const std::string& s, T& out) {
    double v[7]{};
    if (!numbers(s, v, 7)) return false;
    const double n = v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3];
    if (std::abs(n - 1) > .05) return false;
    out = quaternion(v[0], v[1], v[2], v[3]);
    out.p = {v[4], v[5], v[6]};
    return length(out.p) < 5;
}
// Parse transactionally: malformed file leaves the previous table untouched. Empty/missing entries are legal and have
// no overlay. No allocations occur in the solve.
inline bool parse(const std::string& text, Table& out, std::string& why) {
    if (text.size() > 1024 * 1024) {
        why = "file_too_large";
        return false;
    }
    Table temp;
    Pose* current = nullptr;
    bool seen[2][7][3]{};
    std::istringstream input(text);
    std::string line;
    int ln = 0;
    auto bad = [&](const char* reason) {
        why = std::to_string(ln) + ":" + reason;
        return false;
    };
    while (std::getline(input, line)) {
        ++ln;
        const auto comment = line.find_first_of(";#");
        if (comment != line.npos) line.resize(comment);
        line = trim(line);
        if (line.empty()) continue;
        if (line[0] == '[') {
            if (line.size() < 10 || line.back() != ']') return bad("section");
            const auto s = lower(line.substr(1, line.size() - 2));
            if (s.size() < 8 || s.compare(0, 5, "form.") || s[5] < '1' || s[5] > '7' || s[6] != '.') return bad("form");
            auto c = s.substr(7);
            const bool fem = c.size() > 2 && c.compare(c.size() - 2, 2, ".f") == 0;
            if (fem) c.resize(c.size() - 2);
            const int cls = c == "single" ? 0 : c == "dual" ? 1 : c == "staff" ? 2 : -1;
            const int f = s[5] - '1';
            if (cls < 0 || seen[fem][f][cls]) return bad("class_or_duplicate_section");
            seen[fem][f][cls] = true;
            current = fem ? &temp.female[f][cls] : &temp.pose[f][cls];
            continue;
        }
        const auto eq = line.find('=');
        if (!current || eq == line.npos) return bad("key_outside_section");
        const auto key = lower(trim(line.substr(0, eq))), value = trim(line.substr(eq + 1));
        if (key == "ref_leg_m" || key == "pelvis_height_m") {
            double v = 0;
            if (!numbers(value, &v, 1) || v <= .05 || v > 3) return bad("dimension");
            double& dest = key == "ref_leg_m" ? current->ref_leg : current->pelvis_height;
            if (dest != 0) return bad("duplicate_dimension");
            dest = v;
            continue;
        }
        if (key == "head_neck_g" || key == "head_head_g") {
            const int k = key == "head_neck_g" ? 0 : 1;
            double v[4]{};
            if (current->have_head[k] || !numbers(value, v, 4) ||
                std::abs(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3] - 1) > .05)
                return bad("head_turn");
            current->head_turn[k] = quaternion(v[0], v[1], v[2], v[3]);
            current->have_head[k] = true;
            continue;
        }
        const bool rest = key.compare(0, 5, "rest_") == 0, pose = key.compare(0, 5, "node_") == 0;
        if (!rest && !pose) return bad("unknown_key");
        const auto name = key.substr(5);
        if (name.empty() || name.size() > 32) return bad("bone_name");
        for (char c : name)
            if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') return bad("bone_name");
        Row* row = nullptr;
        for (auto& r : current->rows)
            if (r.name == name) {
                row = &r;
                break;
            }
        if (!row) {
            if (current->rows.size() >= max_nodes) return bad("row_limit");
            current->rows.push_back(Row{});
            row = &current->rows.back();
            row->name = name;
        }
        bool& have = rest ? row->have_rest : row->have_pose;
        if (have || !transform(value, rest ? row->rest : row->pose)) return bad("duplicate_or_transform");
        have = true;
    }
    for (auto* set : {&temp.pose, &temp.female})
        for (auto& form : *set)
            for (auto& p : form) {
                // Incomplete bone pairs are absent rows, rather than an uninitialized pose.
                p.rows.erase(std::remove_if(p.rows.begin(), p.rows.end(),
                                            [](const Row& r) { return !r.have_rest || !r.have_pose; }),
                             p.rows.end());
                if (!p.rows.empty() && (!(p.ref_leg > 0) || !(p.pelvis_height > 0))) return bad("missing_dimensions");
            }
    out = std::move(temp);
    why = "ok";
    return true;
}
inline T interpolate(const T& a, const T& b, double w) {
    w = std::clamp(w, 0., 1.);
    float qa[4], qb[4];
    to_quat(a, qa);
    to_quat(b, qb);
    double d = 0;
    for (int i = 0; i < 4; ++i) d += qa[i] * qb[i];
    const double sign = d < 0 ? -1. : 1.;
    T t = quaternion(qa[0] * (1 - w) + qb[0] * sign * w, qa[1] * (1 - w) + qb[1] * sign * w,
                     qa[2] * (1 - w) + qb[2] * sign * w, qa[3] * (1 - w) + qb[3] * sign * w);
    t.p = a.p + (b.p - a.p) * w;
    return t;
}
struct State {
    T from[max_nodes]{}, to[max_nodes]{};
    double start = 0, last = 0, duration = 0;
    unsigned form = 0;
    int cls = -1, rows = 0;
    const char* refusal = "ready";
    const char* observed_refusal = "unobserved";
    unsigned observed_form = ~0u, observed_overlay_form = ~0u;
    int observed_class = -2, observed_overlay_class = -2, observed_rows = -1;
    uint32_t observed_actor = ~0u, observed_epoch = ~0u, observed_generation = ~0u;
    bool observed_on = false, observed_female = false, observed_settled = true;
    char observed_body[33]{}; // event history survives State::reset
    T head_from[2]{}, head_to[2]{}, head_cur[2]{};
    bool head_parts = false, head_live = false, female = false; // HEADTURN01 deltas, eased like the rows
    uint32_t actor = 0, epoch = 0, generation = 0;
    bool initialized = false, on = false, settled = true;
    void reset() {
        initialized = false;
        on = false;
        settled = true;
        form = 0;
        cls = -1;
        rows = 0;
        head_live = false;
        for (int k = 0; k < 2; ++k) head_from[k] = head_to[k] = head_cur[k] = T{};
    }
    double fraction(double now) const {
        const double x = duration > 0 ? std::clamp((now - start) / duration, 0., 1.) : 1.;
        return x * x * (3 - 2 * x);
    }
};
inline void compose(const Map& m, Result& r) {
    for (int i = 0; i < m.count; ++i) {
        const int p = m.entries[i].parent;
        r.model[i] = p < 0 ? r.local[i] : mul(r.model[p], r.local[i]);
    }
}
inline bool same(const char* a, const char* b) {
    for (; *a && *b; ++a, ++b)
        if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b))) return false;
    return *a == *b;
}
inline int index(const Map& m, const char* name) {
    int found = -1;
    for (int i = 0; i < m.count; ++i)
        if (same(m.entries[i].name, name)) {
            if (found >= 0) return -1;
            found = i;
        }
    return found;
}
inline double leg_length(const Map& m) {
    double sum = 0;
    int n = 0;
    for (const auto& l : m.limbs)
        if (l.leg && l.a >= 0 && l.b >= 0 && l.e >= 0 && l.a < m.count && l.b < m.count && l.e < m.count) {
            sum += length(m.entries[l.b].bind.p - m.entries[l.a].bind.p) +
                   length(m.entries[l.e].bind.p - m.entries[l.b].bind.p);
            ++n;
        }
    return n == 2 ? sum / n : 0;
}
// Preserve the authored footprint on JA's ground contact, solving with this body's measured bind lengths. The pelvis is
// adjusted only when the authored height is physically unreachable. No Gob scale or model-root motion is added.

inline bool plant(const Map& m, Result& r, const Result& ja, int carrier, const FootContact* contacts, double floor) {
    T planted[2]{};
    double low = -10, high = 10;
    int legs = 0;
    for (int li = 0; li < 4; ++li) {
        const auto& l = m.limbs[li];
        if (!l.leg || l.a < 0 || l.b < 0 || l.e < 0 || l.a >= m.count || l.b >= m.count || l.e >= m.count) continue;
        const int side = li / 2;
        planted[side] = r.model[l.e];
        planted[side].p.z = ja.model[l.e].p.z;
        // Authored footprint/yaw survives. Ground height comes from JA's current walkmesh contact, raised only if this
        // rotated sole would penetrate it.
        if (contacts && contacts[side].valid) {
            double bottom = 1e30;
            for (V c : contacts[side].corners) {
                const double z = rotate(planted[side], c).z;
                if (!std::isfinite(z)) return false;
                bottom = std::min(bottom, z);
            }
            planted[side].p.z = std::max(planted[side].p.z, floor - bottom);
        }
        const double l1 = length(m.entries[l.b].bind.p - m.entries[l.a].bind.p),
                     l2 = length(m.entries[l.e].bind.p - m.entries[l.b].bind.p);
        const V d = r.model[l.a].p - planted[side].p;
        const double reach = l1 + l2, xy = d.x * d.x + d.y * d.y;
        if (l1 < 1e-6 || l2 < 1e-6 || xy >= reach * reach) return false;
        const double maxz = std::sqrt(reach * reach - xy), minreach = std::abs(l1 - l2);
        const double minz = std::sqrt(std::max(0., minreach * minreach - xy));
        low = std::max(low, minz - d.z);
        high = std::min(high, maxz - d.z);
        ++legs;
    }
    if (legs != 2 || low > high) return false;
    const double dz = std::clamp(0., low, high);
    if (dz != 0) {
        const int p = m.entries[carrier].parent;
        V d{0, 0, dz};
        if (p >= 0) d = rotate(inverse(r.model[p]), d);
        r.local[carrier].p = r.local[carrier].p + d;
        compose(m, r);
    }
    for (int li = 0; li < 4; ++li) {
        const auto& l = m.limbs[li];
        if (!l.leg || l.a < 0 || l.b < 0 || l.e < 0 || l.a >= m.count || l.b >= m.count || l.e >= m.count) continue;
        const double l1 = length(m.entries[l.b].bind.p - m.entries[l.a].bind.p),
                     l2 = length(m.entries[l.e].bind.p - m.entries[l.b].bind.p);
        const T olda = r.model[l.a], oldb = r.model[l.b];
        const V a = olda.p, end = planted[li / 2].p;
        const double dist = length(end - a);
        if (dist < 1e-8) return false;
        const V axis = unit(end - a);
        V pole = oldb.p - a - axis * dot(oldb.p - a, axis);
        if (length(pole) < 1e-6) pole = ja.model[l.b].p - a - axis * dot(ja.model[l.b].p - a, axis);
        if (length(pole) < 1e-6) pole = cross(axis, {1, 0, 0});
        if (length(pole) < 1e-6) pole = cross(axis, {0, 1, 0});
        pole = unit(pole);
        const double along = (l1 * l1 - l2 * l2 + dist * dist) / (2 * dist),
                     height = std::sqrt(std::max(0., l1 * l1 - along * along));
        const V knee = a + axis * along + pole * height;
        T ta = mul(aim(oldb.p - a, knee - a), olda);
        ta.p = a;
        T tb = mul(aim(r.model[l.e].p - oldb.p, end - knee), oldb);
        tb.p = knee;
        const int pa = m.entries[l.a].parent;
        r.local[l.a] = pa < 0 ? ta : mul(inverse(r.model[pa]), ta);
        r.model[l.a] = ta;
        for (int i = l.a + 1; i < m.count; ++i) {
            const int p = m.entries[i].parent;
            if (i == l.b) {
                r.model[i] = tb;
                r.local[i] = p < 0 ? tb : mul(inverse(r.model[p]), tb);
            } else if (i == l.e) {
                r.model[i] = planted[li / 2];
                r.local[i] = p < 0 ? r.model[i] : mul(inverse(r.model[p]), r.model[i]);
            } else
                r.model[i] = p < 0 ? r.local[i] : mul(r.model[p], r.local[i]);
        }
    }
    return true;
}
// Return matched row count while entering/holding/releasing, zero at identity.
inline int apply(const Table& table, const Config& cfg, State& s, const Map& m, Result& result, const T& map_to_gob,
                 const Frame& f, const FootContact* contacts = nullptr) {
    s.refusal = frame_refusal(cfg, f);
    if (m.count < 1 || m.count > max_nodes || !m.entries || !std::isfinite(f.now) || !std::isfinite(f.floor_z)) {
        s.reset();
        s.refusal = "map_or_time";
        return 0;
    }
    Result ja = result;
    const T inv = inverse(map_to_gob);
    for (int i = 0; i < m.count; ++i) {
        const int p = m.entries[i].parent;
        if (p < -1 || p >= i) {
            s.reset();
            s.refusal = "map_parent";
            return 0;
        }
        ja.model[i] = mul(inv, result.model[i]);
        ja.local[i] = p < 0 ? ja.model[i] : mul(inverse(ja.model[p]), ja.model[i]);
    }
    if (!s.initialized || s.actor != f.actor || s.epoch != f.epoch || s.generation != f.generation || f.now < s.last) {
        s.reset();
        for (int i = 0; i < m.count; ++i) s.from[i] = s.to[i] = T{};
        s.actor = f.actor;
        s.epoch = f.epoch;
        s.generation = f.generation;
        s.initialized = true;
        s.start = f.now;
    }
    s.last = f.now;
    const bool female = m.name && (m.name[0] == 'p' || m.name[0] == 'P') && (m.name[1] == 'f' || m.name[1] == 'F');
    const Pose* pose = nullptr;
    if (cfg.enabled && eligible(f, cfg.form01_loop)) {
        const Pose* fp = &table.female[f.form - 1][f.cls];
        pose = female && !fp->rows.empty() ? fp : &table.pose[f.form - 1][f.cls];
    }
    if (pose) {
        bool matched = false;
        for (const auto& row : pose->rows) {
            const int i = index(m, row.name.c_str());
            if (i >= 0 && m.entries[i].parent >= 0) {
                matched = true;
                break;
            }
        }
        if (!matched) {
            s.refusal = pose->rows.empty() ? "no_pose_rows" : "no_matching_bones";
            pose = nullptr;
        }
    }
    const bool want = pose != nullptr;
    const bool change =
        want != s.on ||
        (want && (s.form != f.form || s.cls != f.cls || s.head_parts != f.head_parts || s.female != female));
    const int pelvis = index(m, "pelvis_g");
    const double size = leg_length(m);
    if (pelvis < 0 || size <= 0) {
        s.reset();
        s.refusal = "pelvis_or_leg_map";
        return 0;
    }
    int carrier = index(m, "rootdummy");
    bool ancestor = false;
    if (carrier >= 0)
        for (int p = pelvis; p >= 0; p = m.entries[p].parent)
            if (p == carrier) {
                ancestor = true;
                break;
            }
    if (!ancestor || m.entries[carrier].parent < 0) carrier = pelvis;
    if (change) {
        const double a = s.fraction(f.now);
        for (int i = 0; i < m.count; ++i) {
            s.from[i] = interpolate(s.from[i], s.to[i], a);
            s.to[i] = T{};
        }
        for (int k = 0; k < 2; ++k) {
            s.head_from[k] = interpolate(s.head_from[k], s.head_to[k], a);
            s.head_to[k] = T{};
        }
        s.start = f.now;
        s.duration = std::max(0., want ? cfg.in_ms : cfg.out_ms) * .001;
        s.on = want;
        s.settled = false;
        if (want) {
            Result target = ja;
            const double scale = size / pose->ref_leg;
            int rows = 0;
            const bool head_carried =
                f.head_parts && (pose->have_head[0] || pose->have_head[1]); // the head model's own neck takes the turn
            for (const auto& row : pose->rows) {
                const int i = index(m, row.name.c_str());
                if (i < 0 || m.entries[i].parent < 0) continue;
                // Transfer local deviations from the authored bind onto the live K2 bind.
                target.local[i] = mul(m.entries[i].rest, mul(inverse(row.rest), row.pose));
                target.local[i].p = m.entries[i].rest.p + (row.pose.p - row.rest.p) * scale;
                ++rows;
                if (head_carried && same(row.name.c_str(), "headhook"))
                    target.local[i] = m.entries[i].rest; // the row is only the fallback
            }
            compose(m, target);
            const double z = pose->pelvis_height * scale;
            const int p = m.entries[carrier].parent;
            V offset{0, 0, z - target.model[pelvis].p.z};
            if (p >= 0) offset = rotate(inverse(target.model[p]), offset);
            target.local[carrier].p = target.local[carrier].p + offset;
            if (rows) {
                for (int i = 0; i < m.count; ++i) s.to[i] = mul(target.local[i], inverse(ja.local[i]));
                s.rows = rows;
                s.form = f.form;
                s.cls = f.cls;
                s.head_parts = f.head_parts;
                s.female = female;
                if (head_carried)
                    for (int k = 0; k < 2; ++k)
                        if (pose->have_head[k]) s.head_to[k] = pose->head_turn[k];
            } else {
                s.on = false;
                s.rows = 0;
            }
        }
    }
    const double a = s.fraction(f.now);
    s.head_live = false;
    for (int k = 0; k < 2; ++k) {
        s.head_cur[k] = interpolate(s.head_from[k], s.head_to[k], a);
        float q[4];
        to_quat(s.head_cur[k], q);
        if (std::abs(q[3]) < .9999995f) s.head_live = true;
    }
    if (a >= 1) {
        s.settled = true;
        if (!s.on) {
            s.rows = 0;
            return 0;
        }
    }
    if (!s.rows) return 0;
    Result next = ja;
    for (int i = 0; i < m.count; ++i) next.local[i] = mul(interpolate(s.from[i], s.to[i], a), ja.local[i]);
    compose(m, next);
    if (!plant(m, next, ja, carrier, contacts, f.floor_z)) {
        s.reset();
        s.refusal = "foot_plant";
        return 0;
    }
    for (int i = 0; i < m.count; ++i) {
        if (!finite(next.model[i].p)) {
            s.reset();
            s.refusal = "nonfinite_pose";
            return 0;
        }
        next.model[i] = mul(map_to_gob, next.model[i]);
        const int p = m.entries[i].parent;
        next.local[i] = p < 0 ? next.model[i] : mul(inverse(next.model[p]), next.model[i]);
    }
    result = next;
    return s.rows;
}
inline Table table{};
inline Config config{};
inline bool (*player_sample)(const kja_ja_block&, const kja_pose_block_v2&, Frame&) = nullptr;
// Forward-independent NPC ABI: the native adapter supplies a coherent status/grant read.
inline bool (*npc_sample)(const kja_pose_block_v2&, Frame&) = nullptr;
inline void (*changed)(State&, int, const Frame&, const char*) = nullptr;
inline void run(State& state, const Map& m, Result& r, const T& correction, Frame f, const char* who,
                const FootContact* contacts = nullptr) {
    f.body = m.name ? m.name : "unknown";
    const int used = apply(table, config, state, m, r, correction, f, contacts);
    const bool refusal_changed = config.diagnostics && strcmp(state.observed_refusal, state.refusal) != 0;
    state.observed_refusal = state.refusal;
    const bool observed = state.observed_form != f.form || state.observed_class != f.cls ||
                          state.observed_actor != f.actor || state.observed_epoch != f.epoch ||
                          state.observed_generation != f.generation || state.observed_on != state.on ||
                          state.observed_overlay_form != state.form || state.observed_overlay_class != state.cls ||
                          state.observed_rows != used || state.observed_settled != state.settled ||
                          state.observed_female != state.female || strcmp(state.observed_body, f.body) != 0;
    state.observed_form = f.form;
    state.observed_class = f.cls;
    state.observed_actor = f.actor;
    state.observed_epoch = f.epoch;
    state.observed_generation = f.generation;
    state.observed_on = state.on;
    state.observed_overlay_form = state.form;
    state.observed_overlay_class = state.cls;
    state.observed_rows = used;
    state.observed_settled = state.settled;
    state.observed_female = state.female;
    std::strncpy(state.observed_body, f.body, sizeof(state.observed_body) - 1);
    state.observed_body[sizeof(state.observed_body) - 1] = 0;
    if (changed && (refusal_changed || observed)) changed(state, used, f, who);
}
}
