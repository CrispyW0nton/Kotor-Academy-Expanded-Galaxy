#pragma once
#include "pose_core_v004.h"
#include "../../protocol/kja_blaster02_BLASTER02_v002.h"
#include "fp_live_policy_FP4_v001.h"
// Final-local pose layer: the JA mapping remains read-only. Native arms have already been composed before this runs;
// their model transforms are retained.
namespace kja_head_aim {
using namespace kja_pose;
struct Policy {
    bool enabled = true;
    double yaw_deg = 70, pitch_deg = 35, ease_ms = 120;
};
struct Frame {
    bool allowed = false, drawn = false, third_person = false;
    unsigned right_class = KJA_W_NONE, left_class = KJA_W_NONE, ja_flags = 0;
    int torso_anim = -1, legs_anim = -1;
    uint32_t frame = 0;
    double now_s = 0, body_yaw = 0, view_yaw = 0, pitch = 0;
    T gob{};
};
inline bool eligible(const Frame& f) {
    return f.allowed && f.drawn && f.third_person && kja_fp4::ranged(f.right_class) &&
           (f.left_class == KJA_W_NONE || (f.right_class == KJA_W_PISTOL && f.left_class == KJA_W_PISTOL)) &&
           (f.ja_flags & KJA_JA_RUNNING) && (f.ja_flags & KJA_JA_THIRD_PERSON) &&
           !(f.ja_flags & (KJA_JA_DEAD | KJA_JA_PAUSED | KJA_JA_FOLLOWING)) &&
           // FP4's normal-animation allowlist excludes pain/Force gestures too; its held class alone covers only
           // knockdown/choke, not every reaction.
           kja_fp4_anim::kind(f.torso_anim) == 1 && kja_fp4_anim::kind(f.legs_anim) == 1;
}
struct State {
    bool active = false;
    uint32_t frame = 0;
    double now_s = 0, world_yaw = 0, pitch = 0;
    void reset() { *this = {}; }
};
inline int named(const Map& m, const char* name) {
    for (int i = 0; i < m.count; ++i)
        if (kja_blaster02::eq(m.entries[i].name, name)) return i;
    return -1;
}
inline int head_node(const Map& m) {
    for (const char* n : {"head_g", "hturn_g"}) /* Never headhook (turning it swung the neck ring off the collar) */ {
        const int i = named(m, n);
        if (i >= 0 && m.entries[i].parent >= 0) return i;
    }
    return -1;
}
inline bool apply(const Map& map, PartTRS* locals, int head, const T& face_offset, const Frame& f, const Policy& p,
                  State& s, bool native_arms) {
    if (!p.enabled || !eligible(f) || head < 0 || head >= map.count || !std::isfinite(f.now_s) ||
        !std::isfinite(f.view_yaw) || !std::isfinite(f.body_yaw) || !std::isfinite(f.pitch)) {
        s.reset();
        return false;
    }
    T old[max_nodes], out[max_nodes];
    bool changed[max_nodes]{};
    for (int i = 0; i < map.count; ++i) {
        const int par = map.entries[i].parent;
        const T local = from_native(locals[i]);
        old[i] = out[i] = par < 0 ? local : mul(old[par], local);
    }
    const T current_face = mul(mul(f.gob, old[head]), face_offset);
    const V forward = rotate(current_face, {0, 1, 0});
    if (!s.active || f.now_s < s.now_s) {
        s.active = true;
        s.frame = f.frame;
        s.now_s = f.now_s;
        s.world_yaw = std::atan2(forward.y, forward.x);
        s.pitch = std::atan2(-forward.z, std::hypot(forward.x, forward.y));
    }
    const double yaw_limit = std::clamp(p.yaw_deg, 0., 70.) * pi / 180,
                 pitch_limit = std::clamp(p.pitch_deg, 0., 35.) * pi / 180;
    const double wanted =
        f.body_yaw + std::clamp(std::remainder(f.view_yaw - f.body_yaw, 2 * pi), -yaw_limit, yaw_limit);
    const double wanted_pitch = std::clamp(f.pitch, -pitch_limit, pitch_limit);
    if (s.frame != f.frame) {
        const double dt = std::max(0., f.now_s - s.now_s), ease = std::max(.001, p.ease_ms * .001);
        const double a = 1 - std::exp(-4 * dt / ease); // 98% settled at the configured easing interval.
        s.world_yaw += std::remainder(wanted - s.world_yaw, 2 * pi) * a;
        s.pitch += (wanted_pitch - s.pitch) * a;
        s.frame = f.frame;
        s.now_s = f.now_s;
    }
    s.world_yaw = f.body_yaw + std::clamp(std::remainder(s.world_yaw - f.body_yaw, 2 * pi), -yaw_limit, yaw_limit);
    s.pitch = std::clamp(s.pitch, -pitch_limit, pitch_limit);
    const T target_world =
        mul(yaw(s.world_yaw - pi / 2), quaternion(std::sin(-s.pitch * .5), 0, 0, std::cos(s.pitch * .5)));
    T target = mul(mul(inverse(f.gob), target_world), inverse(face_offset));
    target.p = old[head].p;
    out[head] = target;
    changed[head] = true;
    const double correction_yaw = std::remainder(s.world_yaw - std::atan2(forward.y, forward.x), 2 * pi);
    const double correction_pitch = s.pitch - std::atan2(-forward.z, std::hypot(forward.x, forward.y));
    auto twist = [&](int i, double fraction, bool pitch) {
        if (i < 0 || i == head) return;
        const T turn_world =
            mul(yaw(correction_yaw * fraction),
                pitch ? mul(mul(yaw(s.world_yaw - pi / 2), quaternion(std::sin(-correction_pitch * fraction * .5), 0, 0,
                                                                      std::cos(correction_pitch * fraction * .5))),
                            yaw(-s.world_yaw + pi / 2))
                      : T{});
        T turned = mul(mul(mul(inverse(f.gob), turn_world), f.gob), old[i]);
        turned.p = old[i].p;
        out[i] = turned;
        changed[i] = true;
    };
    // With the native dual-pistol chest, feather only the lower torso. The authored chest and every arm joint keep
    // exactly their composed model pose.
    twist(named(map, native_arms ? "torso_g" : "torsoUpr_g"), .15, false);
    twist(named(map, "necklwr_g"), .15, true);
    twist(named(map, "neck_g"), .25, true);
    for (int i = 0; i < map.count; ++i) {
        const int par = map.entries[i].parent;
        if (!changed[i] && (par < 0 || !changed[par])) continue;
        const T local = par < 0 ? out[i] : mul(inverse(out[par]), out[i]);
        const float scale = locals[i].scale;
        locals[i] = native(local, &locals[i]);
        locals[i].scale = scale;
    }
    return true;
}
} // namespace kja_head_aim
