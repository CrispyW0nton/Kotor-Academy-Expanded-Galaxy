#pragma once
// Shared by the x86 DLL and the standalone replay executable.
#include "../../protocol/kja_pose_v2.h"
#include "../../protocol/kja_protocol.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace kja_pose {
constexpr int max_nodes = 128;
constexpr double pi = 3.14159265358979323846;
struct V {
    double x = 0, y = 0, z = 0;
};
inline V operator+(V a, V b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V operator-(V a, V b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V operator*(V a, double b) {
    return {a.x * b, a.y * b, a.z * b};
}
inline double dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double length(V a) {
    return std::sqrt(dot(a, a));
}
inline V unit(V a) {
    return a * (1 / std::max(length(a), 1e-12));
}
inline bool finite(V a) {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}
struct T {
    double r[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    V p{};
};
inline V rotate(const T& a, V v) {
    return {a.r[0] * v.x + a.r[1] * v.y + a.r[2] * v.z, a.r[3] * v.x + a.r[4] * v.y + a.r[5] * v.z,
            a.r[6] * v.x + a.r[7] * v.y + a.r[8] * v.z};
}
inline T mul(const T& a, const T& b) {
    T o;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            o.r[i * 3 + j] = 0;
            for (int k = 0; k < 3; ++k) o.r[i * 3 + j] += a.r[i * 3 + k] * b.r[k * 3 + j];
        }
    o.p = a.p + rotate(a, b.p);
    return o;
}
inline T inverse(const T& a) {
    T o;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) o.r[i * 3 + j] = a.r[j * 3 + i];
    o.p = rotate(o, a.p) * -1;
    return o;
}
inline T yaw(double a) {
    T t;
    t.r[0] = t.r[4] = std::cos(a);
    t.r[1] = -std::sin(a);
    t.r[3] = std::sin(a);
    return t;
}
inline T quaternion(double x, double y, double z, double w) {
    double n = std::sqrt(x * x + y * y + z * z + w * w);
    x /= n;
    y /= n;
    z /= n;
    w /= n;
    T t;
    t.r[0] = 1 - 2 * (y * y + z * z);
    t.r[1] = 2 * (x * y - z * w);
    t.r[2] = 2 * (x * z + y * w);
    t.r[3] = 2 * (x * y + z * w);
    t.r[4] = 1 - 2 * (x * x + z * z);
    t.r[5] = 2 * (y * z - x * w);
    t.r[6] = 2 * (x * z - y * w);
    t.r[7] = 2 * (y * z + x * w);
    t.r[8] = 1 - 2 * (x * x + y * y);
    return t;
}
inline void to_quat(const T& t, float q[4]) { // XYZW; stable largest-diagonal conversion
    const double* m = t.r;
    double x, y, z, w, s, trace = m[0] + m[4] + m[8];
    if (trace > 0) {
        s = 2 * std::sqrt(trace + 1);
        w = s / 4;
        x = (m[7] - m[5]) / s;
        y = (m[2] - m[6]) / s;
        z = (m[3] - m[1]) / s;
    } else if (m[0] > m[4] && m[0] > m[8]) {
        s = 2 * std::sqrt(1 + m[0] - m[4] - m[8]);
        x = s / 4;
        y = (m[1] + m[3]) / s;
        z = (m[2] + m[6]) / s;
        w = (m[7] - m[5]) / s;
    } else if (m[4] > m[8]) {
        s = 2 * std::sqrt(1 + m[4] - m[0] - m[8]);
        y = s / 4;
        x = (m[1] + m[3]) / s;
        z = (m[5] + m[7]) / s;
        w = (m[2] - m[6]) / s;
    } else {
        s = 2 * std::sqrt(1 + m[8] - m[0] - m[4]);
        z = s / 4;
        x = (m[2] + m[6]) / s;
        y = (m[5] + m[7]) / s;
        w = (m[3] - m[1]) / s;
    }
    double n = std::sqrt(x * x + y * y + z * z + w * w);
    q[0] = float(x / n);
    q[1] = float(y / n);
    q[2] = float(z / n);
    q[3] = float(w / n);
}
inline T aim(V a, V b) {
    a = unit(a);
    b = unit(b);
    double c = std::clamp(dot(a, b), -1.0, 1.0);
    T t;
    if (c > .999999) return t;
    if (c < -.999999) {
        V v = unit(cross(a, std::abs(a.x) < .9 ? V{1, 0, 0} : V{0, 1, 0}));
        return quaternion(v.x, v.y, v.z, 0);
    }
    V v = cross(a, b);
    return quaternion(v.x, v.y, v.z, 1 + c);
}
struct Entry {
    const char* name;
    int parent, source;
    T rest, bind, offset;
};
struct Limb {
    int a, b, e, helper, sa, sb, se;
    bool leg;
};
struct FootContact {
    V corners[8];
    double knee_radius = 0;
    bool valid = true;
};
struct Map {
    const char* name;
    int count;
    const Entry* entries;
    Limb limbs[4];
};
struct History {
    V pole[4]{};
    bool valid[4]{};
    bool roll_valid[4]{};
    double roll[4]{};
};
// max_girdle = largest girdle socket correction of the last retarget (m), 0 without a girdle. max_arm_shift = largest
// move of an arm IK hand target by the arm rebase (m), 0 when off.
struct Result {
    T model[max_nodes], local[max_nodes];
    double max_clamp = 0, max_girdle = 0, max_arm_shift = 0;
};
// Optional per-body extras. A non-null extras runs retarget_wk, a copy of it with the WOOKIEE01 steps marked in place.
struct PostureFrame {
    double spine = 0, neck = 0, pelvis = 0, relax = 0, abduct = 0, follow = 0;
}; // radians, radians, m, radians, radians, 0..1
struct Extras {
    const T* offsets =
        nullptr;         // per-entry offsets for the packet's JA scale (nullptr = the unit offsets in Entry::offset)
    double ja_scale = 1; // informational: the scale the offsets were built for
    int leg_mode = 0;    // 0 = JA femur root, 1 = K2 hip socket (ANIM05/BODY01-F anchor), 2 = kap
    double kap_up = .15, kap_down = .15, kap_alpha = 1;
    double* kap_state = nullptr;
    bool* kap_reset = nullptr;
    bool arm_rebase = false; // ARMS02 family fallback (ORed with the caller's arm_rebase)
    PostureFrame posture{};
    int pelvis = -1, spine_lower = -1, spine_upper = -1, neck_lower = -1, neck_upper = -1;
    int head_level =
        -1; // head pivot (Hturn_g): counter-rotated by the applied spine+neck pitch so the face keeps JA's look
    // Left-hand weapon lock: the K2 weapon is human size, so the JA wrist-to-wrist offset is de-scaled by ja_scale and
    // the larger Wookiee palms are added back: lock_hook_r/l = K2 rhand/lhand hook rest offset * (1 - human hook / K2
    // hook).
    bool lhand_lock = false;
    int arm_first = -1;
    V lock_hook_r{}, lock_hook_l{};
    double lift = 0, lift_raw = 0, lock_shift = 0, posture_shift = 0, max_leg_clamp = 0; // diagnostics out
    // hinge_pole: the knee/elbow bends toward cross(root->target axis, JA's hinge axis). JA's knee and elbow are hinges
    // whose axis is the tibia/radius local +Y.
    bool hinge_pole = false;
    int hinge_guard = 0;
    // foot_fix: constant foot-local rotation per leg (limbs 0/2) so that JA's STANDING sole maps onto the K2 bind sole.
    // JA's bind talus is 16-18 deg off its BOTH_STAND1 orientation.
    int foot[2] = {-1, -1};
    T foot_fix[2]{};
    bool foot_fix_on = false;
    // plant_align: a planted foot (JA ankle within plant_gap of the flat-sole height, tilt below plant_tilt) is rotated
    // about the ankle so its sole lies on the floor plane; ramps to 0 at the upper bounds (heel-off, kneeling toes and
    // airborne feet keep JA's pitch).
    bool plant_align = false;
    V foot_up[2]{};
    double plant_gap[2] = {.025, .05}, plant_tilt[2] = {8 * pi / 180, 15 * pi / 180};
    double foot_align[2] = {0, 0};
    // limb_hinge: each IK limb is rebuilt as a pure hinge about the K2 rig's OWN knee/elbow axis. Elbows bicep-local
    // +X). The thigh/bicep is turned about its bone so its hinge lies on the bend-plane normal, and the shin/forearm is
    // the same frame turned about that normal: flexion is positive by construction, so a knee/elbow can never bend
    // backward. JA's hinge maps onto the K2 rig 8.9-9.8 deg (knees) / 3-14 deg (elbows) off K2's own axis. The mid bone
    // turns about that axis by theta from its K2 bind orientation, exactly as KOTOR II animates it (theta solved so the
    // chain reaches the target); the root bone takes the remaining twist so the hinge lies as close as possible to the
    // bend-plane normal. twist_max (legs only): the knee's bend plane may not turn further than this about the
    // hip->ankle line from the hinge the PELVIS carries (zero hip rotation); a pole that would point a knee backward is
    // turned back to the limit. JA's femurYZ carries no thigh twist, so the mapped thigh is not a usable reference.
    // flex_max: the joint never folds further than this past its straightest angle (a target inside |l1-l2| would otherwise fold the
    // mid bone through the root bone to the backward side of the hinge; coverage C: BOTH_FORCE_PROTECT,
    // BOTH_VT_MOUNT_*).
    bool limb_hinge = false;
    V hinge_local[4]{};
    double twist_max = 100 * pi / 180;
    int twist_limited = 0;
    double flex_max = 165 * pi / 180;
    // The right target then sits closer to the hip than the K2 leg can fold (needs ext 0.149 of the leg at the 165 deg
    // fold limit), the solve overshoots along the hip->target line and the thigh follows that line, up to 117 deg from
    // JA's thigh. Every field below defaults to off. kap_fold (leg_mode kap, grounded legs): the lift never puts a
    // leg's target closer to its socket than the K2 leg reaches at this flex (the hip goes above the target by the
    // missing height), so a deep crouch or kneel sits higher instead of folding past what the K2 leg can do; a kneeling
    // foot on its toes can lift the ankle target to hip height (0 = off). thigh_guard (legs, limb_hinge only): when the
    // solved thigh is further than thigh_guard[0] from JA's own thigh direction, the leg blends toward JA's own leg
    // rebuilt in K2 hinge terms (thigh on JA's thigh, K2 knee hinge on JA's hinge, K2 flex = JA's flex), fully at
    // thigh_guard[1]; the ankle leaves the target (counted in max_clamp). Linear weight, so the thigh never ends
    // further from JA's than thigh_guard[0]. Safety net for targets the floor or the K2 socket make unreachable
    // ({pi,pi} = off). forearm_roll (arms, limb_hinge only): this share of the hand's twist about the forearm (from the
    // K2 bind) is moved into the forearm, which turns about its own bone line (elbow and hand positions unchanged). A
    // pure-hinge forearm otherwise leaves all of JA's forearm roll in the wrist; K2's own elbows are not pure hinges
    // either (hinge axis p50 spread 13 deg, analysis/hinge_axes_v001.json). step_floor (legs): JA's ankle
    // step_floor[0]..[1] m below the floor plane lowers that leg's floor to JA's own sole (JA ankle - ja_ankle_h x
    // ja_scale): the foot stands on JA's lower step instead of being lifted onto the plane under the origin
    // (LEGS_*UP2..5 slope stances, BOTH_VT_MOUNT_*). {0,0} = off. ja_ankle_h: JA's standing ankle height at unit scale.
    // knee_clear_turn (legs): the knee floor clearance may turn the knee's bend direction at most this far about the
    // hip->ankle line (it turned n_wookiem's LEGS_S3_RUP5 knee 97 deg, behind the body, for a few cm). The knee may
    // then sit lower than knee_radius above the floor (gate KNEE5 counts it). Pi = off.
    double kap_fold = 0, thigh_guard[2] = {pi, pi}, forearm_roll = 0, step_floor[2] = {0, 0}, ja_ankle_h = .117,
           knee_clear_turn = pi;
    double kap_reach = 0;
    int thigh_guarded = 0;
    double max_thigh_swing = 0;
    int step_lowered = 0, clear_capped = 0; // diagnostics out
    int roll_unwrapped = 0;
};
enum class Reject {
    ok,
    header,
    size,
    schema,
    asset,
    entity,
    flags,
    mask,
    clock,
    frame,
    transform,
    bone,
    owner,
    epoch,
    generation
};
inline const char* reason(Reject r) {
    const char* s[] = {"ok",    "header", "size",      "schema", "asset", "entity", "flags",     "mask",
                       "clock", "frame",  "transform", "bone",   "owner", "epoch",  "generation"};
    return s[int(r)];
}
inline bool header(const kja_pose_shared_v2& h) {
    return h.magic == KJA_POSE_MAGIC && h.version == KJA_POSE_VERSION && h.total_size == sizeof(h) &&
           h.entity_count >= 1 && h.entity_count <= KJA_POSE_MAX_ENTITIES;
}
static_assert(offsetof(kja_pose_block_v2, bones) == 96 && offsetof(kja_pose_shared_v2, entities) == 64 &&
                  sizeof(kja_pose_shared_v2) == 15168,
              "v2 ABI");
inline Reject validate(const kja_pose_block_v2& p, const kja_ja_block& j, uint64_t now, uint64_t freq, uint32_t schema,
                       uint32_t crc, int count) {
    if (p.payload_bytes != sizeof(p)) return Reject::size;
    if (p.skeleton_schema != schema || p.bone_count != uint32_t(count)) return Reject::schema;
    if (p.source_asset_crc != crc) return Reject::asset;
    if (p.k2_object_id != 0) return Reject::entity;
    if ((p.flags & 7) != 7) return Reject::flags;
    uint64_t mask = uint64_t(p.valid_mask_lo) | (uint64_t(p.valid_mask_hi) << 32);
    if (count < 1 || count > 64 || mask != (count == 64 ? ~uint64_t(0) : (uint64_t(1) << count) - 1))
        return Reject::mask;
    if (!freq || !p.qpc || now < p.qpc || now < j.qpc || !j.qpc || double(now - p.qpc) * 1000 / freq > KJA_STALE_MS ||
        double(now - j.qpc) * 1000 / freq > KJA_STALE_MS)
        return Reject::clock;
    if (p.frame != j.frame || p.qpc != j.qpc) return Reject::frame;
    V feet{p.feet_k2[0], p.feet_k2[1], p.feet_k2[2]}, jf{j.feet_k2.x, j.feet_k2.y, j.feet_k2.z};
    if (!finite(feet) || !finite(jf) || length(feet - jf) > 1e-4 || !std::isfinite(p.body_yaw_k2) ||
        !std::isfinite(j.body_yaw_k2) || std::abs(std::remainder(double(p.body_yaw_k2) - j.body_yaw_k2, 2 * pi)) > 1e-4)
        return Reject::transform;
    for (int i = 0; i < count; ++i) {
        const auto& b = p.bones[i];
        double n = 0;
        for (float v : b.q_xyzw) {
            if (!std::isfinite(v)) return Reject::bone;
            n += double(v) * v;
        }
        V v{b.p_m[0], b.p_m[1], b.p_m[2]};
        if (std::abs(n - 1) > .05 || !finite(v) || length(v) > 20) return Reject::bone;
    }
    return Reject::ok;
}
// Disarm on every ownership loss. A new pose must postdate the hand-back AND use a newer producer epoch, so an
// old-but-fresh block cannot reassert authority.
struct Lease {
    // Only a hand-back JA can observe (published owner!=JA or script-blocked) demands a newer epoch; a K2-local visual
    // release (handback=false) keeps just the qpc barrier. epoch_due is also set while unowned, so a visual release
    // that runs first cannot hide a later published hand-back. Fixes the post-LIVEDROP packet_rejected,epoch lock.
    bool owned = false, accepted = false, epoch_due = false;
    uint64_t barrier = 0, last_qpc = 0;
    uint32_t epoch = 0, generation = 0;
    void ownership(bool ja, uint64_t now, bool handback = true) {
        if (!ja) {
            if (owned) barrier = now;
            epoch_due |= handback;
            owned = false;
        } else if (!owned) {
            owned = true;
            barrier = now;
        }
    }
    Reject accept(const kja_pose_block_v2& p) {
        if (!owned) return Reject::owner;
        if (p.qpc < barrier || p.qpc < last_qpc) return Reject::clock;
        if (accepted) {
            if (int32_t(p.ownership_epoch - epoch) < 0) return Reject::epoch;
            if (epoch_due && p.ownership_epoch == epoch)
                return Reject::epoch; // Was barrier>last_qpc (armed by any release)
            if (p.ownership_epoch == epoch && int32_t(p.entity_generation - generation) < 0) return Reject::generation;
        }
        accepted = true;
        epoch_due = false;
        epoch = p.ownership_epoch;
        generation = p.entity_generation;
        last_qpc = p.qpc;
        return Reject::ok;
    }
};
// wire_to_map is explicit: runtime +X-forward feet frame -> authored +Y-forward K2 rest map is +90deg Z. Offline
// fixtures use the inverse for serialization. map_to_gob = inverse(actual Gob world) * feet world *
// inverse(wire_to_map). Girdle[i] (shoulder/neck girdle, see pose_runtime_v004.h girdle_joint) keeps the JA rotation
// but sits at the K2 rest offset from its already-final parent BEFORE the arm IK, so the IK starts at the K2 collar
// socket instead of the copied JA pivot (a 17 cm lever on p_kreia1hbb). Entries are validated parent-before-child below
// (e.parent<i), so old[e.parent] is final here. First-person weapon presentation override for the two arm limbs. Every
// Map lists its limbs as l leg, l arm, r leg, r arm, so an arm's side is li/2 (0 = left, 1 = right), the same index the
// foot contacts use. All points/directions are MAP space (the bridge converts with wire_to_map * inverse(feet));
// barrel/up are hand-local axes of the limb END node (Lhand_g/Rhand_g). Weight blends root/hand/hint and the hand
// rotation from the JA solve (0) to the override (1). Fp=nullptr, weight<=0 or use[side]=false leave every output
// byte-identical. Authored first-person arm pose (pose_readback_v003 rows): bicep/forearm target rotations (map space
// after fp_to_map; only their ROLL about the solved segment axis is applied) and node-local transforms (relative to the
// node's own parent) of the mid joints and fingers, applied after the IK.
struct ArmAuthored {
    bool valid = false, roll = false;
    char body[24]{};      // body: map-name prefix the rows were authored on ("" = any)
    T bicep{}, forearm{}; // target rotations (p unused)
    int n = 0;
    char name[12][16]{};
    T local[12]{}; // node-local transforms, applied in order (parents first); FPANIM02 FPGRIP01: 8 -> 12
    int jn = 0;
    char jname[4][16]{};
    T jlocal[4]{}; // fpj_ ring/pinky node locals (K2 parent space); written by the pose cache
};
struct ArmOverride {
    bool use[2]{}, rotate[2]{};
    bool fitted_support = false;       // Only set by a resolved model-specific foregrip row
    V root[2]{}, hand[2]{}, hint[2]{}; // IK root (bicep), hand target, elbow hint
    V barrel[2]{}, up[2]{};            // hand-local weapon axes (measured once per equip)
    V aim[2]{}, aim_up[2]{};           // desired barrel / weapon-up directions
    double weight = 0, reach = 0,
           stretch[2]{}; // reach: max share of l1+l2 (0 = no clamp); stretch: forearm length factor - 1
    ArmAuthored authored[2]{};
};
// World -> map space for the runtime (map = wire_to_map * inverse(feet) * world, wire_to_map = yaw(pi/2), feet =
// yaw(body_yaw) at the published feet; derived from skin's correction = inverse(gob) * feet * yaw(-pi/2)). Hand-local
// axes are frame independent. False on any non-finite value.
inline bool fp_to_map(ArmOverride& fp, const T& feet) {
    if (!std::isfinite(fp.weight) || !finite(feet.p)) return false;
    const T m = mul(yaw(pi / 2), inverse(feet));
    for (int s = 0; s < 2; ++s) {
        if (!fp.use[s]) continue;
        fp.root[s] = rotate(m, fp.root[s]) + m.p;
        fp.hand[s] = rotate(m, fp.hand[s]) + m.p;
        fp.hint[s] = rotate(m, fp.hint[s]) + m.p;
        fp.aim[s] = rotate(m, fp.aim[s]);
        fp.aim_up[s] = rotate(m, fp.aim_up[s]);
        if (!finite(fp.root[s]) || !finite(fp.hand[s]) || !finite(fp.hint[s]) || !finite(fp.aim[s]) ||
            !finite(fp.aim_up[s]) || !finite(fp.barrel[s]) || !finite(fp.up[s]))
            return false;
        if (fp.authored[s].valid && fp.authored[s].roll) {
            T r = m;
            r.p = {};
            fp.authored[s].bicep = mul(r, fp.authored[s].bicep);
            fp.authored[s].forearm = mul(r, fp.authored[s].forearm);
            fp.authored[s].bicep.p = {};
            fp.authored[s].forearm.p = {};
        }
    } // World -> map rotations
    return true;
}
// Roll cur about axis so it best matches want (swing-twist twist part of want*inverse(cur)); position kept.
inline void fprifle01_twist_to(T& cur, const T& want, V axis) {
    if (length(axis) < 1e-9) return;
    axis = unit(axis);
    T d = mul(want, inverse(cur));
    d.p = {};
    float q[4];
    to_quat(d, q);
    const double tw =
        2 * std::atan2(double(q[0]) * axis.x + double(q[1]) * axis.y + double(q[2]) * axis.z, double(q[3]));
    if (!std::isfinite(tw)) return;
    const double s = std::sin(tw * .5);
    const T r = quaternion(axis.x * s, axis.y * s, axis.z * s, std::cos(tw * .5));
    const V p = cur.p;
    cur = mul(r, cur);
    cur.p = p;
}
inline int fprifle01_find(const Map& m, const char* n) {
    for (int i = 0; i < m.count; ++i) {
        const char* a = m.entries[i].name;
        if (!a) continue;
        int k = 0;
        for (; a[k] && n[k]; ++k) {
            char x = a[k], y = n[k];
            if (x >= 'A' && x <= 'Z') x += 32;
            if (y >= 'A' && y <= 'Z') y += 32;
            if (x != y) break;
        }
        if (!a[k] && !n[k]) return i;
    }
    return -1;
}
inline bool fprifle01_prefix(const char* s, const char* p) {
    if (!p || !p[0]) return true;
    if (!s) return false;
    for (int k = 0; p[k]; ++k) {
        char x = s[k], y = p[k];
        if (!x) return false;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return false;
    }
    return true;
}
// After the arm IK (model in MAP space, before map_to_gob). Side 0 = left, 1 = right; l = that arm limb.
inline void fprifle01_apply(const Map& m, const ArmOverride* fp, int side, const Limb& l, T* model) {
    if (!fp || !fp->use[side] || !(fp->weight > 0)) return;
    const ArmAuthored& a = fp->authored[side];
    if (!a.valid || !fprifle01_prefix(m.name, a.body)) return;
    if (a.roll) {
        fprifle01_twist_to(model[l.a], a.bicep, model[l.b].p - model[l.a].p);
        fprifle01_twist_to(model[l.b], a.forearm, model[l.e].p - model[l.b].p);
    }
    for (int k = 0; k < a.n && k < 12; ++k) {
        const int i = fprifle01_find(m, a.name[k]);
        if (i < 0) continue;
        const int par = m.entries[i].parent;
        if (par < 0) continue;
        model[i] = mul(model[par], a.local[k]);
    }
}
// Rotation taking the orthonormalised hand-local (b,u) pair onto the target (bt,ut) pair. False if degenerate.
inline bool frame_to_frame(V b, V u, V bt, V ut, T& out) {
    if (length(b) < 1e-9 || length(bt) < 1e-9) return false;
    b = unit(b);
    bt = unit(bt);
    u = u - b * dot(u, b);
    ut = ut - bt * dot(ut, bt);
    if (length(u) < 1e-6 || length(ut) < 1e-6) return false;
    u = unit(u);
    ut = unit(ut);
    const V from[3] = {b, u, cross(b, u)}, to[3] = {bt, ut, cross(bt, ut)}; // R = sum_k to_k (outer) from_k
    auto c = [](const V& v, int i) { return i == 0 ? v.x : i == 1 ? v.y : v.z; };
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            double v = 0;
            for (int k = 0; k < 3; ++k) v += c(to[k], i) * c(from[k], j);
            out.r[i * 3 + j] = v;
        }
    out.p = {};
    return true;
}
// Shorter-arc nlerp of two rotations (positions untouched); w=0 -> a, w=1 -> b.
inline T blend_rotation(const T& a, const T& b, double w) {
    if (!(w > 0)) return a;
    float qa[4], qb[4];
    to_quat(a, qa);
    to_quat(b, qb);
    double d = 0;
    for (int i = 0; i < 4; ++i) d += double(qa[i]) * qb[i];
    const double s = d < 0 ? -1 : 1, k = std::min(1.0, w);
    double q[4], n = 0;
    for (int i = 0; i < 4; ++i) {
        q[i] = qa[i] * (1 - k) + qb[i] * s * k;
        n += q[i] * q[i];
    }
    if (n < 1e-12) return b;
    T t = quaternion(q[0], q[1], q[2], q[3]);
    t.p = a.p;
    return t;
}
// Extras != nullptr runs retarget_wk with the same fp, so a Wookiee body keeps the first-person weapon presentation.
inline bool retarget_wk(const Map& m, const kja_pose_block_v2& p, const T& wire_to_map, const T& map_to_gob,
                        History& hist, Result& out, const FootContact* contacts, const double* floor_z,
                        const bool* girdle, bool arm_rebase, Extras& x, const ArmOverride* fp = nullptr);
inline bool retarget(const Map& m, const kja_pose_block_v2& p, const T& wire_to_map, const T& map_to_gob, History& hist,
                     Result& out, const FootContact* contacts = nullptr, const double* floor_z = nullptr,
                     const bool* girdle = nullptr, bool arm_rebase = false, const ArmOverride* fp = nullptr,
                     Extras* extras = nullptr) {
    if (extras)
        return retarget_wk(m, p, wire_to_map, map_to_gob, hist, out, contacts, floor_z, girdle, arm_rebase, *extras,
                           fp);
    if (m.count < 1 || m.count > max_nodes || !m.entries || p.bone_count < 1 || p.bone_count > 64) return false;
    T src[64], old[max_nodes];
    bool special[max_nodes]{};
    for (unsigned i = 0; i < p.bone_count; ++i) {
        const auto& b = p.bones[i];
        T t = quaternion(b.q_xyzw[0], b.q_xyzw[1], b.q_xyzw[2], b.q_xyzw[3]);
        t.p = {b.p_m[0], b.p_m[1], b.p_m[2]};
        src[i] = mul(wire_to_map, t);
    }
    out.max_girdle = 0;
    out.max_arm_shift = 0;
    for (int i = 0; i < m.count; ++i) {
        const auto& e = m.entries[i];
        if (e.parent < -1 || e.parent >= i || e.source < -1 || e.source >= int(p.bone_count)) return false;
        old[i] = e.source >= 0 ? mul(src[e.source], e.offset) : mul(e.parent < 0 ? T{} : old[e.parent], e.rest);
        if (girdle && e.parent >= 0 && e.source >= 0 && girdle[i]) { // JA rotation kept, K2 rest offset to the parent
            const V socket = mul(old[e.parent], e.rest).p;
            out.max_girdle = std::max(out.max_girdle, length(old[i].p - socket));
            old[i].p = socket;
        }
        out.model[i] = old[i];
    }
    out.max_clamp = 0;
    for (int li = 0; li < 4; ++li) {
        const auto& l = m.limbs[li];
        // A disabled chain never reaches source, target, contact or history indexing.
        if (l.a == -1 && l.b == -1 && l.e == -1 && l.helper == -1 && l.sa == -1 && l.sb == -1 && l.se == -1) {
            hist.valid[li] = false;
            continue;
        }
        if (l.a < 0 || l.a >= m.count || l.b < 0 || l.b >= m.count || l.e < 0 || l.e >= m.count || l.helper < -1 ||
            l.helper >= m.count || l.sa < 0 || l.sa >= int(p.bone_count) || l.sb < 0 || l.sb >= int(p.bone_count) ||
            l.se < 0 || l.se >= int(p.bone_count))
            return false;
        const bool contact_valid = contacts && contacts[li / 2].valid;
        V a = l.leg ? src[l.sa].p : old[l.a].p, end = src[l.se].p, hint = src[l.sb].p;
        // JA's shoulder->hand/elbow vectors re-based on the K2 shoulder
        //  and scaled by K2/JA arm length, instead of JA's absolute hand (17 cm too close to PFBAM's lower shoulder).
        if (arm_rebase && !l.leg) {
            const V s0 = src[l.sa].p;
            const double ja = length(src[l.sb].p - s0) + length(src[l.se].p - src[l.sb].p);
            const double k2 = length(m.entries[l.b].bind.p - m.entries[l.a].bind.p) +
                              length(m.entries[l.e].bind.p - m.entries[l.b].bind.p);
            if (ja > 1e-6 && k2 > 1e-6) {
                const double sc = k2 / ja;
                const V moved = a + (end - s0) * sc;
                out.max_arm_shift = std::max(out.max_arm_shift, length(moved - end));
                end = moved;
                hint = a + (hint - s0) * sc;
            }
        }
        // First-person presentation targets, blended from the JA solve by weight.
        const int fps = li / 2;
        const bool fpa = fp && !l.leg && fp->weight > 0 && fp->use[fps];
        const double fpw = fpa ? std::min(1.0, fp->weight) : 0;
        if (fpa) {
            a = a + (fp->root[fps] - a) * fpw;
            end = end + (fp->hand[fps] - end) * fpw;
            hint = hint + (fp->hint[fps] - hint) * fpw;
        }
        if (l.leg) {
            if (contacts) {
                // Track JA's ankle, with a sole volume that rotates with the K2 foot. Never subtract the old
                // upright-only 6.4 cm offset.
                if (floor_z && contact_valid) {
                    double bottom = 1e30;
                    for (V corner : contacts[li / 2].corners) bottom = std::min(bottom, rotate(old[l.e], corner).z);
                    end.z = std::max(end.z, *floor_z - bottom);
                }
            } else
                end.z -= .064; // immutable ANIM01 parity mode, not the live path
        }
        V ra = m.entries[l.a].bind.p, rb = m.entries[l.b].bind.p, re = m.entries[l.e].bind.p;
        double l1 = length(rb - ra), l2 = length(re - rb), dist = length(end - a);
        if (l1 < 1e-6 || l2 < 1e-6) return false;
        if (fpa) { // Optional forearm stretch (two-handed only, bridge-gated), then the reach clamp toward the root
            l2 *= 1 + std::clamp(fp->stretch[fps], 0.0, .5) * fpw;
            if (fp->reach > 0 && dist > 1e-8) {
                const double r = std::clamp(fp->reach, .5, .999) * (l1 + l2);
                if (dist > r) {
                    if (fps == 0 && fp->fitted_support) {
                        // Move the presented shoulder only as far as the unreachable portion of the authored grip,
                        // bounded by half the upper arm and existing pose weight.
                        const double shift = std::min(dist - r, .5 * l1 * fpw);
                        a = a + unit(end - a) * shift;
                        dist = length(end - a);
                    }
                    if (dist > r) {
                        end = a + unit(end - a) * r;
                        dist = r;
                    }
                }
            }
        }
        V axis = dist > 1e-8 ? unit(end - a) : unit(old[l.e].p - old[l.a].p);
        if (length(axis) < .5) axis = {0, 0, 1};
        double used = std::clamp(dist, std::abs(l1 - l2) + 1e-5, l1 + l2 - 1e-5);
        double along = (l1 * l1 - l2 * l2 + used * used) / (2 * used),
               height = std::sqrt(std::max(0.0, l1 * l1 - along * along));
        V perp = hint - a - axis * dot(hint - a, axis);
        if (length(perp) < 1e-8 && hist.valid[li]) perp = hist.pole[li] - axis * dot(hist.pole[li], axis);
        if (length(perp) < 1e-8) perp = cross(axis, std::abs(axis.y) < .9 ? V{0, 1, 0} : V{1, 0, 0});
        perp = unit(perp);
        if (l.leg && contact_valid && contacts[li / 2].knee_radius > 0 && floor_z && height > 1e-8) {
            // Constrain the knee on the two-bone solution circle, preserving both segment lengths. Foot-only contact
            // can push a kneeling source pole below the floor when K2's proportions differ.
            V up = V{0, 0, 1} - axis * axis.z;
            double vertical = length(up);
            double need = (*floor_z + contacts[li / 2].knee_radius - (a + axis * along).z) / height;
            if (vertical > 1e-8 && perp.z < need) {
                up = unit(up);
                double c = std::clamp(need / vertical, -1.0, 1.0);
                V side = perp - up * dot(perp, up);
                if (length(side) < 1e-8 && hist.valid[li])
                    side = hist.pole[li] - axis * dot(hist.pole[li], axis) - up * dot(hist.pole[li], up);
                if (length(side) < 1e-8) side = cross(axis, up);
                perp = up * c + unit(side) * std::sqrt(std::max(0.0, 1 - c * c));
            }
        }
        hist.pole[li] = perp;
        hist.valid[li] = true;
        V knee = a + axis * along + perp * height;
        V solved = a + axis * used;
        V adir = rotate(mul(old[l.a], inverse(m.entries[l.a].bind)), rb - ra);
        V bdir = rotate(mul(old[l.b], inverse(m.entries[l.b].bind)), re - rb);
        out.model[l.a] = mul(aim(adir, knee - a), old[l.a]);
        out.model[l.a].p = a;
        out.model[l.b] = mul(aim(bdir, solved - knee), old[l.b]);
        out.model[l.b].p = knee;
        out.model[l.e].p = solved;
        special[l.a] = special[l.b] = special[l.e] = true;
        if (fpa && fp->rotate[fps]) {
            T want; // Weapon barrel onto the aim direction, weapon up onto the canted view up
            if (frame_to_frame(fp->barrel[fps], fp->up[fps], fp->aim[fps], fp->aim_up[fps], want)) {
                out.model[l.e] = blend_rotation(old[l.e], want, fpw);
                out.model[l.e].p = solved;
            }
        }
        if (l.helper >= 0) {
            out.model[l.helper] = mul(out.model[l.a], m.entries[l.helper].rest);
            special[l.helper] = true;
        }
        out.max_clamp = std::max(out.max_clamp, std::abs(dist - used));
    }
    for (int i = 0; i < m.count; ++i) {
        int parent = m.entries[i].parent;
        if (parent >= 0 && !special[i]) out.model[i] = mul(mul(out.model[parent], inverse(old[parent])), old[i]);
    }
    if (fp)
        for (int li = 0; li < 4; ++li) {
            const auto& l = m.limbs[li];
            if (!l.leg && l.a >= 0 && l.b >= 0 && l.e >= 0 && l.a < m.count && l.b < m.count && l.e < m.count)
                fprifle01_apply(m, fp, li / 2, l, out.model);
        }
    for (int i = 0; i < m.count; ++i) {
        out.model[i] = mul(map_to_gob, out.model[i]);
        if (!finite(out.model[i].p)) return false;
    }
    for (int i = 0; i < m.count; ++i) {
        int parent = m.entries[i].parent;
        out.local[i] = parent < 0 ? out.model[i] : mul(inverse(out.model[parent]), out.model[i]);
    }
    return true;
}
// A template, so a literal nullptr 11th argument (FPWEAP01 and WOOKIEE01 tests) still selects the plain retarget above.
template <class X, typename std::enable_if<std::is_same<X, Extras>::value, int>::type = 0>
inline bool retarget(const Map& m, const kja_pose_block_v2& p, const T& wire_to_map, const T& map_to_gob, History& hist,
                     Result& out, const FootContact* contacts, const double* floor_z, const bool* girdle,
                     bool arm_rebase, X* extras) {
    return retarget(m, p, wire_to_map, map_to_gob, hist, out, contacts, floor_z, girdle, arm_rebase,
                    static_cast<const ArmOverride*>(nullptr), extras);
}
// retarget with the per-body extras.
inline T axis_angle(V axis, double angle) {
    const double h = angle * .5, s = std::sin(h);
    axis = unit(axis);
    return quaternion(axis.x * s, axis.y * s, axis.z * s, std::cos(h));
}
inline T about(const T& r, V pivot) {
    T t = r;
    t.p = pivot - rotate(r, pivot);
    return t;
} // rotation r about a model-space pivot
inline V xform(const T& t, V v) {
    return rotate(t, v) + t.p;
}
// Rotation R with R*u0 = u and R*h0' = n' (h0', n' orthogonalised against u0, u); rows of [u n w][u0 h0 w0]^T.
inline T frame_to(V u0, V h0, V u, V n) {
    u0 = unit(u0);
    h0 = unit(h0 - u0 * dot(h0, u0));
    u = unit(u);
    n = unit(n - u * dot(n, u));
    const V w0 = cross(u0, h0), w = cross(u, n);
    const double A[3][3] = {{u.x, n.x, w.x}, {u.y, n.y, w.y}, {u.z, n.z, w.z}},
                 B[3][3] = {{u0.x, u0.y, u0.z}, {h0.x, h0.y, h0.z}, {w0.x, w0.y, w0.z}};
    T t;
    for (int ri = 0; ri < 3; ++ri)
        for (int ci = 0; ci < 3; ++ci) {
            double s = 0;
            for (int ki = 0; ki < 3; ++ki) s += A[ri][ki] * B[ki][ci];
            t.r[ri * 3 + ci] = s;
        }
    return t;
}
inline bool retarget_wk(const Map& m, const kja_pose_block_v2& p, const T& wire_to_map, const T& map_to_gob,
                        History& hist, Result& out, const FootContact* contacts, const double* floor_z,
                        const bool* girdle, bool arm_rebase, Extras& x, const ArmOverride* fp) {
    if (m.count < 1 || m.count > max_nodes || !m.entries || p.bone_count < 1 || p.bone_count > 64) return false;
    T src[64], old[max_nodes];
    bool special[max_nodes]{};
    for (unsigned i = 0; i < p.bone_count; ++i) {
        const auto& b = p.bones[i];
        T t = quaternion(b.q_xyzw[0], b.q_xyzw[1], b.q_xyzw[2], b.q_xyzw[3]);
        t.p = {b.p_m[0], b.p_m[1], b.p_m[2]};
        src[i] = mul(wire_to_map, t);
    }
    out.max_girdle = 0;
    out.max_arm_shift = 0;
    x.lift = x.lift_raw = x.lock_shift = x.posture_shift = x.max_leg_clamp = 0;
    x.hinge_guard = 0;
    x.foot_align[0] = x.foot_align[1] = 0;
    x.twist_limited = 0;
    x.kap_reach = 0;
    x.thigh_guarded = 0;
    x.max_thigh_swing = 0;
    x.step_lowered = 0;
    x.clear_capped = 0;
    x.roll_unwrapped = 0;
    arm_rebase = arm_rebase || x.arm_rebase;
    for (int i = 0; i < m.count; ++i) {
        const auto& e = m.entries[i];
        if (e.parent < -1 || e.parent >= i || e.source < -1 || e.source >= int(p.bone_count)) return false;
        old[i] = e.source >= 0 ? mul(src[e.source], x.offsets ? x.offsets[i] : e.offset)
                               : mul(e.parent < 0 ? T{} : old[e.parent], e.rest); // Scale-aware offsets
        if (x.foot_fix_on && e.source >= 0 && (i == x.foot[0] || i == x.foot[1]))
            old[i] = mul(old[i], x.foot_fix[i == x.foot[0] ? 0 : 1]); // JA standing sole -> K2 bind sole
        if (girdle && e.parent >= 0 && e.source >= 0 && girdle[i]) {
            const V socket = mul(old[e.parent], e.rest).p;
            out.max_girdle = std::max(out.max_girdle, length(old[i].p - socket));
            old[i].p = socket;
        }
    }
    // Equals *floor_z unless JA's own ankle is below the floor plane.
    double floor_leg[2] = {0, 0};
    if (floor_z)
        for (int s = 0; s < 2; ++s) {
            floor_leg[s] = *floor_z;
            const auto& l = m.limbs[s * 2];
            if (x.step_floor[1] > x.step_floor[0] && l.leg && l.se >= 0 && l.se < int(p.bone_count)) {
                const double d = *floor_z - src[l.se].p.z,
                             w = std::clamp((d - x.step_floor[0]) / (x.step_floor[1] - x.step_floor[0]), 0.0, 1.0);
                if (w > 0) {
                    floor_leg[s] = *floor_z - w * (d + x.ja_ankle_h * x.ja_scale);
                    ++x.step_lowered;
                }
            }
        }
    // WOOKIEE01 posture: pitch the upper body about the spine and neck pivots, about the pelvis's current lateral axis
    // (K2 maps face +Y, +X is the body's right). Subtrees rotate rigidly, so girdle sockets stay attached.
    V lateral{1, 0, 0}, forward{0, 1, 0};
    if (x.pelvis >= 0 && x.pelvis < m.count) {
        const T d = mul(old[x.pelvis], inverse(m.entries[x.pelvis].bind));
        lateral = unit(rotate(d, V{1, 0, 0}));
        forward = unit(rotate(d, V{0, 1, 0}));
    }
    T upper{}; // rigid transform the posture applied to the chest subtree (hand targets follow it by posture.follow)
    auto pitch = [&](int node, double angle, bool chest) {
        if (node < 0 || node >= m.count || std::abs(angle) < 1e-12) return;
        const T r = about(axis_angle(lateral, -angle), old[node].p);
        bool sub[max_nodes]{};
        for (int i = node; i < m.count; ++i) {
            const int par = m.entries[i].parent;
            sub[i] = i == node || (par >= 0 && sub[par]);
            if (sub[i]) old[i] = mul(r, old[i]);
        }
        if (chest) upper = mul(r, upper);
    };
    pitch(x.spine_lower, x.posture.spine * .4, true);
    pitch(x.spine_upper, x.posture.spine * .6, true);
    pitch(x.neck_lower, x.posture.neck * .5, false);
    pitch(x.neck_upper, x.posture.neck * .5, false);
    // WOOKIEE01 build: K2's own Wookiee walk thrusts the head forward with the eyes level. All pitches share one
    // lateral axis, so this restores JA's head orientation exactly while the head keeps the forward position of the
    // lean.
    pitch(x.head_level, -(x.posture.spine + x.posture.neck), false);
    // Gap = JA ankle height above the height the ankle has when this K2 sole is flat on the floor. The same weight
    // pulls a planted foot DOWN onto the floor (below): JA's standing ankle (0.116-0.118 m x S) is higher than a flat
    // Wookiee F sole needs (0.109 m), so the sole raise alone left her flat foot hovering 1-2.3 cm.
    double plant_w[2] = {0, 0};
    if (x.plant_align && contacts && floor_z)
        for (int s = 0; s < 2; ++s) {
            const auto& l = m.limbs[s * 2];
            if (!l.leg || !contacts[s].valid || l.e < 0 || l.e >= m.count || l.se < 0 || l.se >= int(p.bone_count) ||
                length(x.foot_up[s]) < .5)
                continue;
            T& f = old[l.e];
            const V up = unit(rotate(f, x.foot_up[s]));
            const double tilt = std::acos(std::clamp(up.z, -1.0, 1.0));
            double flat = 1e30;
            for (V c : contacts[s].corners) flat = std::min(flat, dot(unit(x.foot_up[s]), c));
            const double gap = src[l.se].p.z - (floor_leg[s] - flat);
            auto ramp = [](double v, double lo, double hi) {
                return v <= lo ? 1.0 : v >= hi ? 0.0 : (hi - v) / (hi - lo);
            };
            const double w = ramp(gap, x.plant_gap[0], x.plant_gap[1]) * ramp(tilt, x.plant_tilt[0], x.plant_tilt[1]);
            plant_w[s] = w;
            const V ax = cross(up, V{0, 0, 1});
            if (w <= 0 || length(ax) < 1e-12) continue;
            const V keep = f.p;
            f = mul(axis_angle(ax, tilt * w), f);
            f.p = keep;
            x.foot_align[s] = tilt * w;
        }
    // WOOKIEE01 kap: one vertical lift so each leg keeps JA's own hip->ankle extension ratio from the K2 socket.
    auto leg_end = [&](int li) {
        const auto& l = m.limbs[li];
        V end = src[l.se].p; // the same sole raise the leg solve applies below
        if (contacts && floor_z && contacts[li / 2].valid) {
            double bottom = 1e30;
            for (V c : contacts[li / 2].corners) bottom = std::min(bottom, rotate(old[l.e], c).z);
            end.z = std::max(end.z, floor_leg[li / 2] - bottom);
            end.z -= (end.z - (floor_leg[li / 2] - bottom)) * plant_w[li / 2];
        }
        return end;
    };
    double lift = x.posture.pelvis;
    if (x.leg_mode == 2) {
        double best = 1e30;
        bool any = false;
        double reach = -1e30;
        for (int li = 0; li < 4; li += 2) {
            const auto& l = m.limbs[li];
            if (l.a < 0 || l.b < 0 || l.e < 0 || l.sa < 0 || l.sb < 0 || l.se < 0 || l.a >= m.count || l.b >= m.count ||
                l.e >= m.count || l.sa >= int(p.bone_count) || l.sb >= int(p.bone_count) || l.se >= int(p.bone_count))
                continue;
            const int parent = m.entries[l.a].parent;
            if (parent < 0) return false;
            const V a0 = mul(old[parent], m.entries[l.a].rest).p, e = leg_end(li);
            if (x.kap_fold > 0 && contacts && floor_z && contacts[li / 2].valid) {
                const double k1 = length(m.entries[l.b].bind.p - m.entries[l.a].bind.p),
                             k2 = length(m.entries[l.e].bind.p - m.entries[l.b].bind.p);
                const double dmin2 = std::max(0.0, k1 * k1 + k2 * k2 + 2 * k1 * k2 * std::cos(x.kap_fold)),
                             dx = e.x - a0.x, dy = e.y - a0.y, hz2 = dx * dx + dy * dy;
                if (dmin2 > hz2) reach = std::max(reach, std::sqrt(dmin2 - hz2) - (a0.z - e.z));
            }
            const double ja = length(src[l.sb].p - src[l.sa].p) + length(src[l.se].p - src[l.sb].p);
            if (ja < 1e-6) continue;
            const double r = std::min(1.0, length(src[l.se].p - src[l.sa].p) / ja);
            const double L = length(m.entries[l.b].bind.p - m.entries[l.a].bind.p) +
                             length(m.entries[l.e].bind.p - m.entries[l.b].bind.p),
                         want = r * L;
            const V d = e - a0;
            const double h2 = d.x * d.x + d.y * d.y;
            if (want * want < h2) continue;
            best = std::min(best, std::sqrt(want * want - h2) - (a0.z - e.z));
            any = true;
        }
        double want = (any ? best : 0.0) + x.posture.pelvis;
        if (reach > want) {
            x.kap_reach = reach - want;
            want = reach;
        }
        double raw = std::clamp(want, -x.kap_down, x.kap_up);
        x.lift_raw = raw;
        if (x.kap_state) {
            if (!x.kap_reset || *x.kap_reset) {
                *x.kap_state = raw;
                if (x.kap_reset) *x.kap_reset = false;
            } else
                *x.kap_state += (raw - *x.kap_state) * std::clamp(x.kap_alpha, 0.0, 1.0);
            lift = *x.kap_state;
        } else
            lift = raw;
    }
    if (lift != 0)
        for (int i = 0; i < m.count; ++i) old[i].p.z += lift;
    x.lift = lift;
    for (int i = 0; i < m.count; ++i) out.model[i] = old[i];
    out.max_clamp = 0;
    // The weapon-hand arm (arm_first) is solved before the other arm so the left-hand lock can follow it.
    int order[4] = {0, 1, 2, 3};
    if (x.arm_first == 1) {
        order[1] = 2;
        order[2] = 1;
        order[3] = 3;
    } else if (x.arm_first == 3) {
        order[1] = 2;
        order[2] = 3;
        order[3] = 1;
    }
    V solved_hand[4]{};
    bool hand_done[4]{};
    for (int k = 0; k < 4; ++k) {
        const int li = order[k];
        const auto& l = m.limbs[li];
        if (l.a == -1 && l.b == -1 && l.e == -1 && l.helper == -1 && l.sa == -1 && l.sb == -1 && l.se == -1) {
            hist.valid[li] = false;
            hist.roll_valid[li] = false;
            continue;
        }
        if (l.a < 0 || l.a >= m.count || l.b < 0 || l.b >= m.count || l.e < 0 || l.e >= m.count || l.helper < -1 ||
            l.helper >= m.count || l.sa < 0 || l.sa >= int(p.bone_count) || l.sb < 0 || l.sb >= int(p.bone_count) ||
            l.se < 0 || l.se >= int(p.bone_count))
            return false;
        const bool contact_valid = contacts && contacts[li / 2].valid;
        V a = l.leg ? src[l.sa].p : old[l.a].p, end = src[l.se].p, hint = src[l.sb].p;
        V hinge{src[l.sb].r[1], src[l.sb].r[4], src[l.sb].r[7]}; // JA knee/elbow hinge axis (tibia/radius local +Y)
        V ra = m.entries[l.a].bind.p, rb = m.entries[l.b].bind.p, re = m.entries[l.e].bind.p;
        double l1 = length(rb - ra), l2 = length(re - rb);
        if (l1 < 1e-6 || l2 < 1e-6) return false;
        if (l.leg) {
            if (x.leg_mode >= 1) {
                const int parent = m.entries[l.a].parent;
                if (parent < 0) return false;
                a = mul(old[parent], m.entries[l.a].rest).p;
            } // K2 socket
            hint.z += lift;
            if (contacts) {
                if (floor_z && contact_valid) {
                    double bottom = 1e30;
                    for (V corner : contacts[li / 2].corners) bottom = std::min(bottom, rotate(old[l.e], corner).z);
                    end.z = std::max(end.z, floor_leg[li / 2] - bottom);
                    end.z -= (end.z - (floor_leg[li / 2] - bottom)) *
                             plant_w[li / 2]; // A planted foot sits on the floor, not at JA's ankle height
                }
            } else
                end.z -= .064;
        } else {
            // WOOKIEE01 arm targets: JA hand (ARMS02-rebased when asked), posture-follow blend, kap lift, left-hand
            // lock.
            const V s0 = src[l.sa].p;
            const double f = std::clamp(x.posture.follow, 0.0, 1.0);
            if (f > 0)
                hinge = hinge + (rotate(upper, hinge) - hinge) * f; // The hinge follows the posture like the targets
            if (arm_rebase) {
                const double ja = length(src[l.sb].p - s0) + length(src[l.se].p - src[l.sb].p), k2 = l1 + l2;
                if (ja > 1e-6 && k2 > 1e-6) {
                    const double sc = k2 / ja;
                    V ve = (end - s0) * sc, vh = (hint - s0) * sc;
                    if (f > 0) {
                        ve = ve + (rotate(upper, ve) - ve) * f;
                        vh = vh + (rotate(upper, vh) - vh) * f;
                    }
                    const V moved = a + ve;
                    out.max_arm_shift = std::max(out.max_arm_shift, length(moved - end));
                    end = moved;
                    hint = a + vh;
                }
            } else {
                if (f > 0) {
                    end = end + (xform(upper, end) - end) * f;
                    hint = hint + (xform(upper, hint) - hint) * f;
                }
                end.z += lift;
                hint.z += lift;
            }
            if (x.lhand_lock && li != x.arm_first && x.arm_first >= 0 && x.arm_first < 4 && hand_done[x.arm_first]) {
                const auto& fl = m.limbs[x.arm_first];
                const double ds = 1.0 / std::max(x.ja_scale, .5);
                const V locked = solved_hand[x.arm_first] + (src[l.se].p - src[fl.se].p) * ds +
                                 rotate(old[fl.e], x.lock_hook_r) - rotate(old[l.e], x.lock_hook_l);
                x.lock_shift = std::max(x.lock_shift, length(locked - end));
                end = locked;
            }
            x.posture_shift = std::max(x.posture_shift, length(end - src[l.se].p));
            if (x.posture.relax > 0 && f > 0) { // straighten the elbow toward K2's own run arm carriage
                const double d = std::clamp(length(end - a), std::abs(l1 - l2) + 1e-5, l1 + l2 - 1e-5);
                const double inner = std::acos(std::clamp((l1 * l1 + l2 * l2 - d * d) / (2 * l1 * l2), -1.0, 1.0)),
                             flex = pi - inner;
                const double want = std::max(flex - x.posture.relax * f, 5 * pi / 180);
                const double dn = std::sqrt(std::max(0.0, l1 * l1 + l2 * l2 - 2 * l1 * l2 * std::cos(pi - want)));
                if (length(end - a) > 1e-8) end = a + unit(end - a) * dn;
            }
            if (std::abs(x.posture.abduct) > 1e-9 &&
                f > 0) { // lateral swing about the body's forward axis, away from the body
                const double side = m.entries[l.a].bind.p.x < 0 ? 1.0 : -1.0;
                const T r = about(axis_angle(forward, side * x.posture.abduct * f), a);
                end = xform(r, end);
                hint = xform(r, hint);
                hinge = rotate(r, hinge);
            }
        }
        const int fps = li / 2;
        const bool fpa = fp && !l.leg && fp->weight > 0 && fp->use[fps];
        const double fpw = fpa ? std::min(1.0, fp->weight) : 0;
        if (fpa) {
            a = a + (fp->root[fps] - a) * fpw;
            end = end + (fp->hand[fps] - end) * fpw;
            hint = hint + (fp->hint[fps] - hint) * fpw;
            l2 *= 1 + std::clamp(fp->stretch[fps], 0.0, .5) * fpw;
        }
        double dist = length(end - a);
        if (fpa && fp->reach > 0 && dist > 1e-8) {
            const double r = std::clamp(fp->reach, .5, .999) * (l1 + l2);
            if (dist > r) {
                end = a + unit(end - a) * r;
                dist = r;
            }
        }
        V axis = dist > 1e-8 ? unit(end - a) : unit(old[l.e].p - old[l.a].p);
        if (length(axis) < .5) axis = {0, 0, 1};
        double used = std::clamp(dist, std::abs(l1 - l2) + 1e-5, l1 + l2 - 1e-5);
        double along = (l1 * l1 - l2 * l2 + used * used) / (2 * used),
               height = std::sqrt(std::max(0.0, l1 * l1 - along * along));
        V perp = hint - a - axis * dot(hint - a, axis);
        if (x.hinge_pole && length(hinge) > .5) {
            // Bend toward cross(axis, JA hinge), i.e. the side JA's own knee/elbow bends to, wherever the K2 root sits.
            // Guard (never seen on the canonical packets): if JA's limb is clearly bent (>= ~11 deg) to the other side
            // of its hinge, the packet's bone convention differs from the measured one, so JA's own bend offset
            // (relative, not absolute) is used.
            hinge = unit(hinge);
            V bend = cross(axis, hinge);
            const V jax = src[l.se].p - src[l.sa].p, jth = src[l.sb].p - src[l.sa].p;
            if (length(jax) > 1e-8) {
                const V ju = unit(jax), joff = jth - ju * dot(jth, ju);
                if (length(joff) > .1 * length(jth) && dot(cross(ju, hinge), joff) < 0) {
                    bend = joff;
                    ++x.hinge_guard;
                }
            }
            perp = bend - axis * dot(bend, axis);
        }
        if (fpa) {
            const V ph = hint - a - axis * dot(hint - a, axis);
            if (length(ph) > 1e-8) perp = (length(perp) > 1e-8 ? unit(perp) : ph * 0.0) * (1 - fpw) + unit(ph) * fpw;
        }
        if (length(perp) < 1e-8 && hist.valid[li]) perp = hist.pole[li] - axis * dot(hist.pole[li], axis);
        if (length(perp) < 1e-8) perp = cross(axis, std::abs(axis.y) < .9 ? V{0, 1, 0} : V{1, 0, 0});
        perp = unit(perp);
        // Usable when it is not along either bone.
        V h0w{};
        bool k2h = false;
        if (x.limb_hinge && length(x.hinge_local[li]) > .5) {
            h0w = unit(rotate(m.entries[l.a].bind, x.hinge_local[li]));
            const V u0 = unit(rb - ra), u0b = unit(re - rb);
            k2h = length(h0w - u0 * dot(h0w, u0)) > .5 && length(h0w - u0b * dot(h0w, u0b)) > .5;
        }
        if (k2h && l.leg && x.pelvis >= 0 &&
            x.pelvis < m.count) { // knee twist limit against the hinge the pelvis carries (n = perp x axis)
            const V he0 = rotate(mul(old[x.pelvis], inverse(m.entries[x.pelvis].bind)), h0w);
            V he = he0 - axis * dot(he0, axis);
            if (length(he) > 1e-6) {
                he = unit(he);
                const V n = cross(perp, axis);
                const double ang = std::acos(std::clamp(dot(n, he), -1.0, 1.0));
                if (ang > x.twist_max) {
                    const double s = dot(cross(he, n), axis) >= 0 ? 1.0 : -1.0;
                    const V nn = rotate(axis_angle(axis, s * x.twist_max), he);
                    perp = unit(cross(axis, nn));
                    ++x.twist_limited;
                }
            }
        }
        if (l.leg && contact_valid && contacts[li / 2].knee_radius > 0 && floor_z && height > 1e-8) {
            V up = V{0, 0, 1} - axis * axis.z;
            double vertical = length(up);
            double need = (floor_leg[li / 2] + contacts[li / 2].knee_radius - (a + axis * along).z) / height;
            if (vertical > 1e-8 && perp.z < need) {
                const V p0 = perp;
                up = unit(up);
                double c = std::clamp(need / vertical, -1.0, 1.0);
                V side = perp - up * dot(perp, up);
                if (length(side) < 1e-8 && hist.valid[li])
                    side = hist.pole[li] - axis * dot(hist.pole[li], axis) - up * dot(hist.pole[li], up);
                if (length(side) < 1e-8) side = cross(axis, up);
                perp = up * c + unit(side) * std::sqrt(std::max(0.0, 1 - c * c));
                if (x.knee_clear_turn < pi) {
                    const double turn = std::acos(std::clamp(dot(p0, perp), -1.0, 1.0));
                    if (turn > x.knee_clear_turn) {
                        const double sg = dot(cross(p0, perp), axis) >= 0 ? 1.0 : -1.0;
                        perp = unit(rotate(axis_angle(axis, sg * x.knee_clear_turn), p0));
                        ++x.clear_capped;
                    }
                }
            }
        }
        hist.pole[li] = perp;
        hist.valid[li] = true;
        V knee = a + axis * along + perp * height;
        V solved = a + axis * used;
        T hand = old[l.e];
        bool fp_hand = false;
        if (fpa && fp->rotate[fps]) {
            T want;
            if (frame_to_frame(fp->barrel[fps], fp->up[fps], fp->aim[fps], fp->aim_up[fps], want)) {
                hand = blend_rotation(old[l.e], want, fpw);
                fp_hand = true;
            }
        }
        if (k2h) { // The K2 joint itself. N = perp x axis is the wanted positive-flex axis.
            const V n = unit(cross(perp, axis)), a1 = unit(rb - ra), b1 = unit(re - rb);
            // |l1 a1 + l2 R(h0,theta) b1|^2 = l1^2 + l2^2 + 2 l1 l2 (K + E cos theta + S sin theta) (Rodrigues). The flexing branch
            // (theta >= phi, the straightest angle) and theta >= 0: the joint only flexes from its K2 bind, as K2's own
            // animations do.
            const double K = dot(h0w, a1) * dot(h0w, b1), E = dot(a1, b1) - K, Sx = dot(a1, cross(h0w, b1)),
                         R0 = std::sqrt(E * E + Sx * Sx), phi = std::atan2(Sx, E);
            const double g = (used * used - l1 * l1 - l2 * l2) / (2 * l1 * l2),
                         c = R0 > 1e-9 ? std::clamp((g - K) / R0, std::cos(x.flex_max), 1.0) : 1.0;
            double theta = std::max(phi + std::acos(c), 0.0);
            T Rh = axis_angle(h0w, theta);
            const V w = a1 * l1 + rotate(Rh, b1) * l2;          // bind-frame root->end for that theta
            T Da = frame_to(w, h0w, axis, n), Db = mul(Da, Rh); // root->end onto the target line, hinge toward n
            const V tj = src[l.sb].p - src[l.sa].p, tje = src[l.se].p - src[l.sb].p;
            if (l.leg && x.thigh_guard[0] < pi && length(tj) > 1e-8 && length(tje) > 1e-8) {
                const double ang = std::acos(std::clamp(dot(unit(rotate(Da, a1)), unit(tj)), -1.0, 1.0));
                if (ang > x.thigh_guard[0]) {
                    const double wt =
                        x.thigh_guard[1] > x.thigh_guard[0]
                            ? std::clamp((ang - x.thigh_guard[0]) / (x.thigh_guard[1] - x.thigh_guard[0]), 0.0, 1.0)
                            : 1.0;
                    // JA's leg in K2 hinge terms: thigh on JA's thigh, K2 hinge on JA's hinge (n is JA's hinge off the
                    // target line), JA's flex
                    const double jflex = std::acos(std::clamp(dot(unit(tj), unit(tje)), -1.0, 1.0));
                    const double th_ja = std::clamp(phi + jflex, 0.0, phi + x.flex_max);
                    const T Fa = frame_to(a1, h0w, tj, length(cross(unit(tj), hinge)) > 1e-6 ? hinge : n);
                    T rel = mul(inverse(Da), Fa);
                    rel.p = V{};
                    float q[4];
                    to_quat(rel, q);
                    if (q[3] < 0)
                        for (int qi = 0; qi < 4; ++qi) q[qi] = -q[qi];
                    const double s = std::sqrt(double(q[0]) * q[0] + double(q[1]) * q[1] + double(q[2]) * q[2]),
                                 om = 2 * std::atan2(s, double(q[3]));
                    if (s > 1e-9)
                        Da = mul(Da, axis_angle(V{q[0] / s, q[1] / s, q[2] / s},
                                                om * wt)); // slerp Da -> Fa (axis in Da's frame)
                    theta += (th_ja - theta) * wt;
                    Rh = axis_angle(h0w, theta);
                    Db = mul(Da, Rh);
                    ++x.thigh_guarded;
                    x.max_thigh_swing = std::max(x.max_thigh_swing, ang);
                }
            }
            knee = a + rotate(Da, a1) * l1;
            solved = knee + rotate(Db, b1) * l2; // a + axis*used unless the K2 joint cannot reach it (or the guard ran)
            out.model[l.a] = mul(Da, m.entries[l.a].bind);
            out.model[l.a].p = a;
            T Dr = Db;
            bool rolled = false;
            if (!l.leg && x.forearm_roll > 0) {
                T De = mul(hand, inverse(m.entries[l.e].bind));
                De.p = V{};
                T rel = mul(inverse(Db), De);
                rel.p = V{};
                float q[4];
                to_quat(rel, q);
                double tw =
                    std::remainder(2 * std::atan2(q[0] * b1.x + q[1] * b1.y + q[2] * b1.z, double(q[3])), 2 * pi);
                if (std::isfinite(tw)) {
                    // r4: continuity across the +-180 wrap. Take the branch nearest the last frame's twist while it
                    // stays within 180 + 45 deg (a hand twist that keeps turning past that falls back to the principal
                    // value).
                    if (hist.roll_valid[li] && std::isfinite(hist.roll[li])) {
                        const double u = hist.roll[li] + std::remainder(tw - hist.roll[li], 2 * pi);
                        if (std::abs(u - tw) > pi && std::abs(u) <= 1.25 * pi) {
                            tw = u;
                            ++x.roll_unwrapped;
                        }
                    } // other branch only (u = tw + 2 pi k, k != 0)
                    hist.roll[li] = tw;
                    hist.roll_valid[li] = true;
                    rolled = true;
                    Dr = mul(axis_angle(rotate(Db, b1), tw * std::clamp(x.forearm_roll, 0.0, 1.0)), Db);
                }
            }
            if (!l.leg && !rolled) hist.roll_valid[li] = false;
            out.model[l.b] = mul(Dr, m.entries[l.b].bind);
            out.model[l.b].p = knee;
            out.max_clamp = std::max(out.max_clamp, length(solved - (a + axis * used)));
            if (l.leg) x.max_leg_clamp = std::max(x.max_leg_clamp, length(solved - (a + axis * used)));
        } else {
            hist.roll_valid[li] = false;
            V adir = rotate(mul(old[l.a], inverse(m.entries[l.a].bind)), rb - ra);
            V bdir = rotate(mul(old[l.b], inverse(m.entries[l.b].bind)), re - rb);
            out.model[l.a] = mul(aim(adir, knee - a), old[l.a]);
            out.model[l.a].p = a;
            out.model[l.b] = mul(aim(bdir, solved - knee), old[l.b]);
            out.model[l.b].p = knee;
        }
        if (fp_hand) out.model[l.e] = hand;
        out.model[l.e].p = solved;
        special[l.a] = special[l.b] = special[l.e] = true;
        if (l.helper >= 0) {
            out.model[l.helper] = mul(out.model[l.a], m.entries[l.helper].rest);
            special[l.helper] = true;
        }
        out.max_clamp = std::max(out.max_clamp, std::abs(dist - used));
        if (l.leg)
            x.max_leg_clamp = std::max(x.max_leg_clamp, std::abs(dist - used));
        else {
            solved_hand[li] = solved;
            hand_done[li] = true;
        }
    }
    for (int i = 0; i < m.count; ++i) {
        int parent = m.entries[i].parent;
        if (parent >= 0 && !special[i]) out.model[i] = mul(mul(out.model[parent], inverse(old[parent])), old[i]);
    }
    if (fp)
        for (int li = 0; li < 4; ++li) {
            const auto& l = m.limbs[li];
            if (!l.leg && l.a >= 0 && l.b >= 0 && l.e >= 0 && l.a < m.count && l.b < m.count && l.e < m.count)
                fprifle01_apply(m, fp, li / 2, l, out.model);
        }
    for (int i = 0; i < m.count; ++i) {
        out.model[i] = mul(map_to_gob, out.model[i]);
        if (!finite(out.model[i].p)) return false;
    }
    for (int i = 0; i < m.count; ++i) {
        int parent = m.entries[i].parent;
        out.local[i] = parent < 0 ? out.model[i] : mul(inverse(out.model[parent]), out.model[i]);
    }
    return true;
}
// Native Part payload at +08: XYZ, WXYZ, uniform scale. No pointers or flags.
struct PartTRS {
    float p[3], q[4], scale;
};
static_assert(sizeof(PartTRS) == 32, "Part TRS span");
inline PartTRS native(const T& t, const PartTRS* previous = nullptr) {
    PartTRS a{};
    a.p[0] = float(t.p.x);
    a.p[1] = float(t.p.y);
    a.p[2] = float(t.p.z);
    float q[4];
    to_quat(t, q);
    a.q[0] = q[3];
    a.q[1] = q[0];
    a.q[2] = q[1];
    a.q[3] = q[2];
    a.scale = 1;
    if (previous) {
        double d = 0;
        for (int i = 0; i < 4; ++i) d += a.q[i] * previous->q[i];
        if (d < 0)
            for (float& v : a.q) v = -v;
    }
    return a;
}
inline T from_native(const PartTRS& a) {
    T t = quaternion(a.q[1], a.q[2], a.q[3], a.q[0]);
    t.p = {a.p[0], a.p[1], a.p[2]};
    return t;
}
}
