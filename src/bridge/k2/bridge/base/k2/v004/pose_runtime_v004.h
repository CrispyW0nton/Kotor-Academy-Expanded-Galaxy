#pragma once
#include "fp_perf327.h"
#include "dialogue_pose_DLGPOSE13S_v001.h"
#include "duelfx02_pose_seam_v001.h"
#include "fp_super_clips_FPSUPER_v001.h"
#include "fp_super_pins_FPSUPER_v001.h"
#include "third_person_actions_TPACTION01_v001.h"
#include "cloth_ownership_CLOTH13R_v001.h"
#include "native_cast_source_CASTOBS02_v002.h"
#include "maps_ENEMY02_v001.h"
#include "../../protocol/kja_pose_schema_v001.h"
#include "../src/core_v001.h"
#include "pose_resume_v001.h"
#include <cstdio>
#include "appearance_map_APPEAR01_v001.h"
#include "fp_joint_FPJOINT01_v001.h" // Reserved fpj_ joints, skipped by every lookup walker
#include "arm_rebase_ARMS02_v001.h"  // [kja] arms02_rebase / arms02_maps
#include "wookiee_WOOKIEE01_v001.h"  // [kja] wookiee01 per-body profiles (default off)
#include "orbit_pose_ORBIT01_v001.h"
#include "sabervfx_pose_SABERVFX01_v001.h"
#include "saber_grip_SABERGRIP01_v001.h" // [kja] saber_grip reverse grip
#include "../../protocol/kja_blaster02_BLASTER02_v002.h"
#include "head_aim_HEADAIM01_v001.h"
#include "formstance_core_FORMSTANCE01_v009.h"
#include "unarmed355_v001.h"
#include "force_hand_fx_FORCEFX01_v001.h"
#include "saber_eye_probe_SABERFP03_v001.h" // Read-only eye-to-hook measurement

#include "cloth13s_pose_v003.h"
#include "exar_cape164_v001.h"

namespace kja_pose {
inline float (*crush_player357)(uintptr_t) = nullptr; // Share of K2's own crush clip on the player's body
inline bool crush_lenient357 = false;
// In jet flight the whole body leans into its travel about chest height, so the legs trail behind it, and sways a
// little while it hovers. Third person only; eased in and out. The jet host stamps jet_flight50 (bridge clock) every
// frame the jet is lit.
inline uint64_t jet_flight50 = 0;
struct JetLean50 {
    double x = 0, y = 0, phase = 0;
    uint64_t stamp = 0;
    uint32_t frame = 0xffffffffu;
    T lean{};
    bool on = false;
};
inline JetLean50 jet_lean50;
inline bool jet_lean50_frame(const kja_ja_block& j, T feet, uint32_t frame, T& out) {
    auto& l = jet_lean50;
    if (l.frame != frame) {
        l.frame = frame;
        const uint64_t now = kja::now(), frequency = kja::frequency();
        double dt = l.stamp && now > l.stamp && frequency ? double(now - l.stamp) / double(frequency) : 0.;
        if (dt > .1) dt = .1;
        l.stamp = now;
        const bool lit = jet_flight50 && frequency && now >= jet_flight50 && now - jet_flight50 < frequency / 4 &&
                         (j.flags & KJA_JA_THIRD_PERSON) && !(j.flags & KJA_JA_ON_GROUND) &&
                         std::isfinite(j.velocity_k2.x) && std::isfinite(j.velocity_k2.y);
        double wantX = 0,
               wantY = 0; // the tilt as a horizontal vector: direction = where the head goes, length = radians
        if (lit) {
            const double speed = std::hypot(double(j.velocity_k2.x), double(j.velocity_k2.y));
            const double share = std::clamp(speed / 12., 0., 1.);
            const double angle = .27 * share * share * (3. - 2. * share); // up to 15.5 degrees at 12 m/s and faster
            if (speed > .05) {
                wantX = j.velocity_k2.x / speed * angle;
                wantY = j.velocity_k2.y / speed * angle;
            }
            const double still = 1. - std::clamp(speed / 4., 0., 1.); // hovering: a slow sway
            l.phase += dt;
            wantX += still * .024 * std::sin(l.phase * 1.9);
            wantY += still * .019 * std::sin(l.phase * 1.3 + 1.1);
        }
        const double ease = 1. - std::exp(-dt * (lit ? 4.5 : 7.));
        l.x += (wantX - l.x) * ease;
        l.y += (wantY - l.y) * ease;
        const double angle = std::hypot(l.x, l.y);
        l.on = angle > 2e-4;
        if (l.on) {
            // rotate about the horizontal axis a = up x tilt, through a point 1.25 m above the feet
            const double ax = -l.y / angle, ay = l.x / angle, c = std::cos(angle), s = std::sin(angle), k = 1. - c;
            T r;
            r.r[0] = c + k * ax * ax;
            r.r[1] = k * ax * ay;
            r.r[2] = s * ay;
            r.r[3] = k * ax * ay;
            r.r[4] = c + k * ay * ay;
            r.r[5] = -s * ax;
            r.r[6] = -s * ay;
            r.r[7] = s * ax;
            r.r[8] = c;
            const V pivot{feet.p.x, feet.p.y, feet.p.z + 1.25};
            r.p = pivot + rotate(r, pivot) * -1;
            l.lean = r;
        }
    }
    if (!l.on) return false;
    out = mul(l.lean, feet);
    return true;
}
inline uint32_t form01_crc = 0;
inline uint32_t form01_expected(uint32_t crc) {
    return form01_crc && crc == form01_crc ? form01_crc : asset_crc;
}
inline void form01_configure(const wchar_t* directory) {
    wchar_t p[MAX_PATH];
    swprintf_s(p, L"%s\\kja_form_asset.ini", directory);
    form01_crc = GetPrivateProfileIntW(L"asset", L"crc32", 0, p);
    wchar_t cloth_ini[MAX_PATH];
    swprintf_s(cloth_ini, L"%s\\kja_bridge.ini", directory);
    kja_cloth_kit03c::enabled = GetPrivateProfileIntW(L"kja", L"kit03c_preserve_cloth", 0, cloth_ini) != 0;
    kja_cloth_kit03c::cloth13r = GetPrivateProfileIntW(L"kja", L"cloth13r", 1, cloth_ini) != 0;
    kja_cloth13s::enabled = GetPrivateProfileIntW(L"kja", L"cloth13s", 1, cloth_ini) != 0;
    kja_exar_cape164::enabled = GetPrivateProfileIntW(L"kja", L"exar_cape164", 1, cloth_ini) == 1;
    kja_cloth13s::final_robe_pose = GetPrivateProfileIntW(L"kja", L"clothjka01", 1, cloth_ini) != 0;
}

static_assert(schema_id == KJA_POSE_SCHEMA_V001 && asset_crc == KJA_POSE_STOCK_GLA_CRC_V001 &&
                  source_count == KJA_POSE_BONE_COUNT_V001,
              "ANIM02 agreement");
// Offline replay of this retarget on _humanoid.gla frames.
// - Fingers: every K2 finger joint sits 7-10 cm from the JA joint it copies (map offset translation). JA's open-hand
//   clips (BOTH_SABERPULL = the torso clip while a thrown saber is in the air, BOTH_LOSE_SABER, force pulls,
//   flourishes) swing that lever, so K2 finger bases left the palm by up to 9.1 cm (13.5 cm in BOTH_FORCEPULL) and the
//   RArm/LArm skin sheared. Saber grips stay at the calibration pose (< 0.1 cm), which is why the throw showed it
//   first. Finger joints now keep JA's rotation with K2's own rest offset from their parent (rotation-only finger
//   retarget).
// - Head: the head Gob (PMHC04 & co.) is placed at headhook (CAurBehaviorAttach 0x005047B0 copies the socket's world
//   transform). Vanilla K2 keeps headhook rigid on torsoUpr_g (S_Male02/S_Female02 key it with identity rotations only,
//   never position) and moves the head through the head model's own neck_g/head_g. Headhook copied JA's cervical
//   instead: 2-5 cm off the neck stump and 9-52 deg tilted against the K2 chest (37 deg in BOTH_SABERPULL, plus JA's
//   look overrides live), so the head slid off the neck. Headhook is rigid on torsoUpr_g again ([kja] rigid_head=1);
//   head_follow_pct (default 0) keeps that share of JA's neck rotation, soft-limited to head_max_deg (default 30).
//   Non-rigid children of a corrected node (female necklwr_g/neck_g) keep their JA local transform.
// rigid_girdle ([kja] rigid_girdle, default 1) attaches the shoulder and neck girdle (girdle_joint) to its K2 parent
// before the arm IK (retarget(..., girdle) in pose_core_v004.h); girdle_m = largest socket correction since the last
// report. torsoUpr_g stays out: 193 of 205 maps hang the JA-sourced headhook on it, and adding torsoUpr_g+headhook
// raised the STANCE01 guard reach clamp 8.8 -> 25 mm.
struct RigPolicy {
    bool rigid_fingers = true, rigid_head = true, rigid_girdle = true;
    double head_follow = 0, head_max = 30 * pi / 180;
};
struct RigStats {
    double finger_m = 0, head_m = 0, head_deg = 0, head_kept_deg = 0, girdle_m = 0, arm_shift_m = 0;
    int32_t torso_anim = -1, legs_anim = -1;
}; // arm_shift_m
// The NPC/ally JA pose path (npc_pose_ENEMY01_v002.h) shares the player's rigid_* switches through this copy.
inline RigPolicy npc_rig_policy{};
inline bool finger_joint(const char* n) {
    char low[33]{};
    for (int c = 0; c < 32 && n[c]; ++c) low[c] = char(n[c] >= 'A' && n[c] <= 'Z' ? n[c] + 32 : n[c]);
    return strstr(low, "fngr") || strstr(low, "thumb");
}
// Shoulder and neck girdle, case-insensitive exact names (n_jedimalek spells Lbicep_g/Rbicep_g).
inline bool girdle_joint(const char* n) {
    for (const char* g :
         {"lcollar_dum", "rcollar_dum", "lcollar_g", "rcollar_g", "lbicep_g", "rbicep_g", "necklwr_g", "neck_g"})
        if (!_stricmp(n, g)) return true;
    return false;
}
inline double rotation_angle(const T& t, V& axis) {
    float q[4];
    to_quat(t, q);
    double w = q[3];
    V v{q[0], q[1], q[2]};
    if (w < 0) {
        w = -w;
        v = v * -1;
    }
    const double s = length(v);
    axis = s > 1e-12 ? v * (1 / s) : V{0, 0, 1};
    return 2 * std::atan2(s, w);
}
// Runs on the final (Gob-space) model transforms of retarget; rebuilds every local. Head<0 leaves the head as solved.
inline void constrain_throwanim(const Map& m, Result& r, const bool* finger, int head, const RigPolicy& pol,
                                RigStats* stats = nullptr, const ArmOverride* wook_fp = nullptr) {
    // Resolve each authored row once for this solve. The map and rows are borrowed only here, so switching actors, gear
    // or pose maps needs no invalidation.
    const T* finger_local[max_nodes];
    const bool authored = pol.rigid_fingers && wook_fp && wook_fp->weight > 0;
    if (authored) {
        std::fill_n(finger_local, m.count, nullptr);
        for (int side = 0; side < 2; ++side) {
            const auto& arm = wook_fp->authored[side];
            if (!wook_fp->use[side] || !arm.valid || !fprifle01_prefix(m.name, arm.body)) continue;
            // The original loop picked the first valid row on each side; the second side had the last write if the two
            // sides overlapped.
            for (int k = (std::min)(arm.n, 12); k > 0;) {
                --k;
                const int i = fprifle01_find(m, arm.name[k]);
                if (i < 0 || !finger[i] || i == head || m.entries[i].parent < 0) continue;
                const auto& local = arm.local[k];
                if (finite(local.p) && length(local.p - m.entries[i].rest.p) <= .0400001) finger_local[i] = &local;
            }
        }
    }
    T pre[max_nodes];
    bool moved[max_nodes]{};
    for (int i = 0; i < m.count; ++i) pre[i] = r.model[i];
    for (int i = 0; i < m.count; ++i) {
        const int p = m.entries[i].parent;
        if (p < 0) continue;
        if (i == head || (pol.rigid_fingers && finger[i])) {
            const T socket = mul(r.model[p], m.entries[i].rest); // K2 rest offset from the (already corrected) parent
            if (i == head) {
                V axis;
                const double dev = rotation_angle(mul(inverse(socket), pre[i]), axis);
                double kept = dev * pol.head_follow;
                if (pol.head_max > 1e-6) kept = pol.head_max * std::tanh(kept / pol.head_max);
                const double half = kept / 2, s = std::sin(half);
                r.model[i] =
                    kept > 1e-9 ? mul(socket, quaternion(axis.x * s, axis.y * s, axis.z * s, std::cos(half))) : socket;
                r.model[i].p = socket.p;
                if (stats) {
                    stats->head_m = std::max(stats->head_m, length(pre[i].p - socket.p));
                    if (dev * 180 / pi > stats->head_deg) {
                        stats->head_deg = dev * 180 / pi;
                        stats->head_kept_deg = kept * 180 / pi;
                    }
                }
            } else {
                if (stats) stats->finger_m = std::max(stats->finger_m, length(pre[i].p - socket.p));
                r.model[i].p = socket.p; // JA rotation, K2 bone length
                // READY authored finger translations survive the native rest-offset guard (up to 40 mm).
                if (authored && finger_local[i]) r.model[i].p = mul(r.model[p], *finger_local[i]).p;
            }
            moved[i] = true;
        } else if (moved[p]) {
            r.model[i] = mul(mul(r.model[p], inverse(pre[p])), pre[i]);
            moved[i] = true;
        }
    }
    for (int i = 0; i < m.count; ++i) {
        const int p = m.entries[i].parent;
        r.local[i] = p < 0 ? r.model[i] : mul(inverse(r.model[p]), r.model[i]);
    }
}
inline bool copy_read(uintptr_t a, void* out, size_t n) {
    __try {
        memcpy(out, reinterpret_cast<const void*>(a), n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
template <class T> inline T field(uintptr_t a, size_t off) {
    T t{};
    if (!copy_read(a + off, &t, sizeof(t))) return {};
    return t;
}
inline bool writable(uintptr_t a, size_t n) {
    if (a < 0x10000 || a + n < a) return false;
    uintptr_t end = a + n;
    while (a < end) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(reinterpret_cast<void*>(a), &m, sizeof(m)) || m.State != MEM_COMMIT ||
            (m.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
            return false;
        DWORD p = m.Protect & 255;
        if (p != PAGE_READWRITE && p != PAGE_WRITECOPY && p != PAGE_EXECUTE_READWRITE && p != PAGE_EXECUTE_WRITECOPY)
            return false;
        uintptr_t next = reinterpret_cast<uintptr_t>(m.BaseAddress) + m.RegionSize;
        if (next <= a) return false;
        a = next;
    }
    return true;
}
inline bool copy_write(uintptr_t a, const void* in, size_t n) {
    __try {
        memcpy(reinterpret_cast<void*>(a), in, n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// W = JA share. Position and scale lerp, rotation nlerp in the shorter hemisphere. A K2 value that is not a finite unit
// TRS keeps ja.
inline bool unit_trs(const PartTRS& t) {
    double n2 = 0;
    for (float v : t.q) n2 += double(v) * v;
    return std::isfinite(n2) && std::abs(n2 - 1) <= .1 && std::isfinite(t.p[0]) && std::isfinite(t.p[1]) &&
           std::isfinite(t.p[2]) && std::isfinite(t.scale);
}
inline PartTRS mix(const PartTRS& k2, const PartTRS& ja, float w) {
    if (!(w < 1.f)) return ja;
    if (!(w > 0.f)) w = 0.f;
    if (!unit_trs(k2)) return ja;
    PartTRS o{};
    for (int c = 0; c < 3; ++c) o.p[c] = k2.p[c] + (ja.p[c] - k2.p[c]) * w;
    float d = 0;
    for (int c = 0; c < 4; ++c) d += k2.q[c] * ja.q[c];
    const float s = d < 0 ? -1.f : 1.f;
    float n = 0;
    for (int c = 0; c < 4; ++c) {
        o.q[c] = k2.q[c] * (1.f - w) + ja.q[c] * s * w;
        n += o.q[c] * o.q[c];
    }
    if (n > 1e-12f) {
        n = 1.f / std::sqrt(n);
        for (float& v : o.q) v *= n;
    } else
        memcpy(o.q, ja.q, sizeof(o.q));
    o.scale = k2.scale + (ja.scale - k2.scale) * w;
    return o;
}
struct Handle {
    uintptr_t part = 0, node = 0, parent = 0, children = 0;
    uint32_t count = 0;
    PartTRS saved{}, written{}, previous{};
    bool touched = false, has_previous = false;
};
using NameResolver = const char*(__thiscall*)(void*);
// The bridge sets them from blaster02_model_aim/blaster02_spine_split_pct.
struct BlasterMask {
    float weight = 0;
    bool firing = false;
    unsigned hand = 0;
    float yaw = 0, pitch = 0;
    uint32_t clip = 0;
    float transition = 1;
    bool model_aim = false;
    float spine_split = 0;
    bool spine = true;
    bool both = false;
}; // Both = both arms follow the fire clip (long guns)
struct Cache {
    uintptr_t gob = 0, root = 0, model = 0;
    const Map* map = nullptr;
    Handle h[max_nodes]{};
    // K2 draws the powered blade at the body's LightsaberHook/DeflectHook, root-level dummies that K2's own animations
    // move with the hand. The JA pose held them at rest (blade standing beside the hip), so after each solve they are
    // pinned to the posed rhand.
    int rhand = -1, saber_hook = -1, deflect_hook = -1, lhand_hook = -1; // Lhand = left weapon hook (dual spin)
    unsigned char arm_group[max_nodes]{};
    double dlgpose13s_resume = -1.;
    float dlgpose13s_weight = 1.f;
    float flourish_mask[max_nodes]{};
    uint32_t cloth13r_stamp = 0xffffffffu; // Per bound Gob; diagnostic only after a committed pose.
    kja_cloth13s::State cloth13s_state{};
    bool exar_cape_bound = false;
    unsigned exar_cape_log_state = 0;
    uint64_t exar_cape_log_frame = 0;
    const kja_cloth13s::Profile* clothjka01_profile = nullptr;
    bool native_cloth_helper[max_nodes]{};
    uint32_t native_cloth_stamp = 0xffffffffu;
    uint64_t cloth13s_log_frame = 0;
    const char* cloth13s_refusal = nullptr;

    bool cast_applied = false; // Actual pose transaction, separate from run-list proof
    Result duelfx_composed{};
    bool duelfx_composed_valid = false; // explicit displayed hierarchy for blades/trails
    PartTRS guard[max_nodes]{}, clip_from[max_nodes]{};
    bool guard_valid = false;
    uint32_t arm_clip = 0;
    int spine = -1; // The arm_group 3 node (torsoUpr_g); its map parent is the lower spine (torso_g)
    // FPSUPER chest pin (see fps_pin). fps_hand = rhand_g; fps_ref = the started clip's first-frame hand in chest
    // space.
    int fps_hand = -1;
    uint32_t fps_serial = 0;
    bool fps_ref_ok = false;
    T fps_ref{};
    float fps_shift_cm = 0, fps_turn_deg = 0;
    uint32_t fps_refused = 0;
    const char* fps_why = "none"; // Last pin result
    kja_head_aim::State head_aim_state{};
    NameResolver head_name = reinterpret_cast<NameResolver>(0x44b350);
    int head = -1;
    bool finger[max_nodes]{}; // THROWANIM: headhook index and rotation-only finger joints
    bool girdle[max_nodes]{}; // JA-sourced girdle joints attached to their K2 parent socket
    uint32_t generation = 0;
    History history{};
    Result result{};
    char name[33]{};
    char appear_stamp[65]{};
    NameResolver appear_name = reinterpret_cast<NameResolver>(0x44b350);
    // The 8 fpj_ joint Parts of the bound body (never map entries). Active only after fpj_bind's self-check; targets
    // are set per solve by fpj_frame; written inside apply's transaction; rest locals restored on release.
    struct FpjJoint {
        uintptr_t part = 0, node = 0, parent = 0;
        PartTRS rest{}, written{};
        bool touched = false;
    };
    FpjJoint fpj[kja_fpj::joint_count]{};
    T fpj_target[kja_fpj::joint_count]{};
    bool fpj_want[kja_fpj::joint_count]{};
    bool fpj_active = false, fpj_yield[2]{}, appear_exact = false;
    const char* fpj_reason = "off";
    kja_formstance::State formstance{}; // per Gob/generation; reset with pose ownership
    kja_unarmed355::State unarmed355{};
    kja_wookiee::BodyState wk{}; // Bound profile (prof==nullptr unless [kja] wookiee01=1 and the map is listed)
    bool identity() const {
        if (!map || field<uintptr_t>(gob, 0x98) != root || field<uintptr_t>(gob, 0x84) != model) return false;
        if (kja_appear::active()) {
            kja_appear::Tree tree;
            if (!kja_appear::snapshot(gob, tree, appear_name) || tree.stamp != appear_stamp) return false;
        }
        for (int i = 0; i < map->count; ++i) {
            const auto& n = h[i];
            if (!n.part || field<uintptr_t>(n.part, 4) != n.node || field<uintptr_t>(n.part, 0x3c) != n.parent ||
                field<uintptr_t>(n.part, 0x40) != gob || field<uintptr_t>(n.part, 0x30) != n.children ||
                field<uint32_t>(n.part, 0x34) != n.count)
                return false;
            int p = map->entries[i].parent;
            if (p >= 0) {
                bool linked = false;
                for (uint32_t j = 0; j < h[p].count; ++j)
                    if (field<uintptr_t>(h[p].children, j * 4) == n.part) {
                        linked = true;
                        break;
                    }
                if (!linked) return false;
            }
        }
        return true;
    }
    bool build(uintptr_t g, uint32_t gen, NameResolver get_name = reinterpret_cast<NameResolver>(0x44b350)) {
        *this = {};
        head_name = get_name;
        gob = g;
        generation = gen;
        root = field<uintptr_t>(g, 0x98);
        model = field<uintptr_t>(g, 0x84);
        if (!root || !model || !copy_read(model + 8, name, 32)) return false;
        name[32] = 0;
        // Armor/custom bodies (e.g. BetterArmor outfits built on the vanilla rig) keep the stock player skeleton under
        // a different model name. Try the named map first, otherwise male then female; accept the first map whose every
        // node exists with the expected parent links.
        const Map* candidates[2]{};
        int nc = 0;
        kja_appear::Tree tree;
        bool by_index = false; // APPEAR01 maps bind by native preorder index (bind_tree)
        if (kja_appear::active()) {
            if (!kja_appear::snapshot(g, tree, get_name)) return false;
            const auto choice = kja_appear::map_for(tree);
            if (!choice.map) return false;
            candidates[nc++] = choice.map;
            strcpy_s(appear_stamp, tree.stamp.c_str());
            appear_name = get_name;
            by_index = true;
            appear_exact =
                choice.tier ==
                kja_appear::Tier::exact; // FPJOINT01 self-check: the record matches the (fpj_-filtered) skeleton
        } else if (!_stricmp(name, pmbom_map.name))
            candidates[nc++] = &pmbom_map;
        else if (!_stricmp(name, pmbem_map.name))
            candidates[nc++] = &pmbem_map;
        else if (!_stricmp(name, male_map.name))
            candidates[nc++] = &male_map;
        else if (!_stricmp(name, female_map.name))
            candidates[nc++] = &female_map;
        else if (const Map* npc = enemy02_map_for(name))
            candidates[nc++] = npc; // NPC bodies JA drives (N_SithAppren)
        else {
            candidates[nc++] = &male_map;
            candidates[nc++] = &female_map;
        }
        for (int ci = 0; ci < nc; ++ci) {
            map = candidates[ci];
            for (auto& e : h) e = Handle{};
            if ((by_index ? bind_tree(tree) : traverse(get_name)) && identity()) {
                int rhand_driven =
                    -1; // PFBIM also has a root-level "Rhand" mesh; prefer the hook under a JA-driven node
                for (int i = 0; i < map->count; ++i) {
                    const char* n = map->entries[i].name;
                    if (!_stricmp(n, "rhand")) {
                        rhand = i;
                        const int p = map->entries[i].parent;
                        if (rhand_driven < 0 && p >= 0 && map->entries[p].source >= 0) rhand_driven = i;
                    } else if (!_stricmp(n, "LightsaberHook"))
                        saber_hook = i;
                    else if (!_stricmp(n, "DeflectHook"))
                        deflect_hook = i;
                    if (map->entries[i].parent >= 0 && map->entries[i].source >= 0 && finger_joint(n)) finger[i] = true;
                    if (map->entries[i].parent >= 0 && map->entries[i].source >= 0 && girdle_joint(n)) girdle[i] = true;
                    if (!_stricmp(n, "rhand_g") && map->entries[i].parent >= 0) fps_hand = i;
                    if (!_stricmp(n, "lhand") && map->entries[i].parent >= 0) lhand_hook = i;
                    if (!_stricmp(n, "headhook") && map->entries[i].parent >= 0) head = i;
                }
                if (rhand_driven >= 0) rhand = rhand_driven; // unique-name maps: the same (only) rhand as before
                for (int i = 0; i < map->count; ++i) {
                    const int p = map->entries[i].parent;
                    arm_group[i] = static_cast<unsigned char>(kja_blaster02::anchor(map->entries[i].name));
                    if (!arm_group[i] && p >= 0 && (arm_group[p] == 1 || arm_group[p] == 2))
                        arm_group[i] = arm_group[p];
                    if (arm_group[i] == 3 && p > 0) spine = i;
                }
                if (spine > 0) {
                    flourish_mask[map->entries[spine].parent] = .35f; // feather the lower spine into locomotion
                    for (int i = 0; i < map->count; ++i) {
                        const int p = map->entries[i].parent;
                        if (i == spine || (p >= 0 && flourish_mask[p] == 1.f)) flourish_mask[i] = 1.f;
                    }
                }
                if (kja_wookiee::enabled)
                    kja_wookiee::bind(wk, *map);
                else
                    wk = kja_wookiee::BodyState{}; // Never keep a stale profile
                if (kja_cloth13s::final_robe_pose) {
                    char supermodel[33]{};
                    if (copy_read(model + 0x88, supermodel, 32))
                        clothjka01_profile =
                            kja_cloth13s::jedi_profile(name, supermodel, *map, [this](unsigned i, T& rest) {
                                return kja_appear::rest(h[i].node, rest);
                            });
                    for (int i = 0; i < map->count; ++i)
                        native_cloth_helper[i] = kja_cloth13s::native_helper(map->entries[i]);
                }
                if (kja_exar_cape164::enabled && !_stricmp(name, "PMBOM")) {
                    char supermodel[33]{};
                    exar_cape_bound = copy_read(model + 0x88, supermodel, 32) &&
                                      kja_exar_cape164::bind(*map, name, supermodel, [this](unsigned i, T& rest) {
                                          return kja_appear::rest(h[i].node, rest);
                                      });
                }
                fpj_bind(get_name); // Self-check + log; inactive = no fpj_ write (h26e)
                return true;
            }
        }
        map = nullptr;
        return false;
    }
    // Under APPEAR01 every chosen map is index-aligned with the native preorder snapshot it was chosen from (map_for:
    // matches compares name + parent index + rest/bind per index; a fallback map is built from that same snapshot), so
    // each Part binds to the entry with its preorder index. For unique names this is the same binding as traverse (one
    // Part per name, parent links checked); for bodies that repeat a node name (Override PFBCM's second lhand_g chain,
    // PFBIM's root-level Lhand/Rhand) traverse refused the second occurrence, so no JKA pose could bind.
    bool bind_tree(const kja_appear::Tree& t) {
        if (!map || map->count < 1 || int(t.nodes.size()) != map->count || t.root != root || t.gob != gob) return false;
        for (int i = 0; i < map->count; ++i) {
            const auto& n = t.nodes[i];
            if (n.parent_index != map->entries[i].parent) return false;
            h[i].part = n.part;
            h[i].node = n.node;
            h[i].parent = n.parent;
            h[i].children = n.children;
            h[i].count = n.count;
        }
        for (int i = 0; i < map->count; ++i) {
            int parent = map->entries[i].parent;
            if (h[i].parent != (parent < 0 ? uintptr_t(0) : h[parent].part) ||
                !writable(h[i].part + 8, sizeof(PartTRS)))
                return false;
        }
        return true;
    }
    bool traverse(NameResolver get_name) {
        uintptr_t pending[256]{}, seen[256]{};
        int pending_count = 1, seen_count = 0, found = 0;
        pending[0] = root;
        while (pending_count) {
            uintptr_t part = pending[--pending_count];
            if (!part) return false;
            for (int i = 0; i < seen_count; ++i)
                if (seen[i] == part) return false;
            if (seen_count >= 256) return false;
            seen[seen_count++] = part;
            // Separate attached head/weapon model subtrees are never retargeted.
            if (field<uintptr_t>(part, 0x40) != gob) continue;
            // Part vtable +0x2C is "AsMesh" (0x00458940 returns this for every mesh class, 0x004558A0 returns 0 for
            // dummies). 004B1215 uses it to test the mesh node's render flag (+0x189); it does not mark attached Gobs
            // (those are separate Gobs on CAurBehaviorAttach). Skipping such Parts dropped every "_g" mesh bone
            // (pelvis_g, torso_g,...), so no body ever matched live. Every Part's +04 is its Node, exactly as the
            // native FindPart 0x00456B00 walks the tree.
            uintptr_t node = field<uintptr_t>(part, 4);
            if (!node) return false;
            // Native Node::GetName (same ABI used by FindPart 00456B00).
            const char* raw = get_name(reinterpret_cast<void*>(node));
            char n[65]{};
            if (!raw) return false;
            bool terminated = false;
            for (int c = 0; c < 64; ++c) {
                if (!copy_read(reinterpret_cast<uintptr_t>(raw) + c, n + c, 1)) return false;
                if (!n[c]) {
                    terminated = true;
                    break;
                }
            }
            if (!terminated) return false;
            uint32_t count = field<uint32_t>(part, 0x34);
            uintptr_t children = field<uintptr_t>(part, 0x30);
            if (count > 128 || pending_count + count > 256 || (count && !children)) return false;
            for (int i = 0; i < map->count; ++i)
                if (!_stricmp(n, map->entries[i].name) || (kja_appear::active() && i == 0 && part == root)) {
                    if (h[i].part) return false;
                    h[i].part = part;
                    h[i].node = node;
                    h[i].parent = field<uintptr_t>(part, 0x3c);
                    h[i].children = children;
                    h[i].count = count;
                    ++found;
                    break;
                }
            for (uint32_t i = 0; i < count; ++i) pending[pending_count++] = field<uintptr_t>(children, i * 4);
        }
        if (found != map->count) return false;
        for (int i = 0; i < map->count; ++i) {
            int parent = map->entries[i].parent;
            if (h[i].parent != (parent < 0 ? uintptr_t(0) : h[parent].part) ||
                !writable(h[i].part + 8, sizeof(PartTRS)))
                return false;
        }
        return true;
    }
    // Read the current attached head's own animation; never write its Parts. CAurBehaviorAttach's qualified
    // UpdateDependentPosition handler identifies a direct headhook attachment. All parent/owner links must remain
    // intact. Every head's neck ring is skinned ~83% to the HEAD model's own necklwr_g, whose parents rootdummy /
    // torso_g / torsoupr_g all sit at the head's origin (= the body's headhook). The game keeps animating those head
    // nodes on its own while JA poses the body, and any rotation they carry swings the ring off a collar welded to
    // torsoUpr_g. They go back to the head model's rest on every posed frame; neck_g / hturn_g / head_g (where the head
    // looks) are untouched.
    uintptr_t necklock_child364 = 0;
    unsigned necklock_writes364 = 0, necklock_nodes364 = 0;
    float necklock_deg364 = 0, necklock_cm364 = 0;
    uint64_t necklock_tick364 = 0;
    void neck_lock364() {
        if (head < 0 || head >= map->count || !h[head].part) return;
        const uintptr_t entries = field<uintptr_t>(gob, 0x1bc);
        const int count = field<int>(gob, 0x1c0);
        if (!entries || count < 0 || count > 512) return;
        for (int i = 0; i < count; ++i) {
            const uintptr_t e = field<uintptr_t>(entries, i * 4);
            if (!e || field<uintptr_t>(e, 0x20) != 0x5045e0) continue;
            const uintptr_t b = field<uintptr_t>(e, 0x24);
            if (!b || field<uintptr_t>(b, 0x14) != gob || field<uintptr_t>(b, 0x18) != h[head].part) continue;
            const uintptr_t child = field<uintptr_t>(b, 0x10), root = child ? field<uintptr_t>(child, 0x98) : 0;
            if (!child || !root) continue;
            uintptr_t pending[16]{root};
            int todo = 1, visited = 0;
            unsigned nodes = 0;
            bool wrote = false;
            while (todo && visited < 32) {
                const uintptr_t part = pending[--todo];
                ++visited;
                if (!part || field<uintptr_t>(part, 0x40) != child) break;
                const uintptr_t node = field<uintptr_t>(part, 4);
                if (!node) break;
                const char* raw = head_name(reinterpret_cast<void*>(node));
                char nm[33]{};
                bool end = false;
                for (int k = 0; k < 32 && raw; ++k) {
                    if (!copy_read(reinterpret_cast<uintptr_t>(raw) + k, nm + k, 1)) break;
                    if (!nm[k]) {
                        end = true;
                        break;
                    }
                }
                if (!end) break;
                bool lock = false;
                for (const char* n : {"rootdummy", "torso_g", "torsoupr_g", "necklwr_g"})
                    if (!_stricmp(nm, n)) lock = true;
                if (!lock && part != root && _stricmp(nm, "cutscenedummy"))
                    continue; // only the chain from the head's root down to necklwr_g
                if (lock) {
                    float r[7]{};
                    PartTRS cur{};
                    if (copy_read(node + 0x10, r, sizeof r) && copy_read(part + 8, &cur, sizeof cur) && unit_trs(cur)) {
                        PartTRS rest = cur;
                        std::memcpy(rest.p, r, 3 * sizeof(float));
                        std::memcpy(rest.q, r + 3, 4 * sizeof(float));
                        if (unit_trs(rest)) {
                            ++nodes;
                            double dot = 0;
                            for (int c = 0; c < 4; ++c) dot += double(rest.q[c]) * cur.q[c];
                            const float deg = float(2 * std::acos(std::min(1.0, std::fabs(dot))) * 180 / pi);
                            float cm = 0;
                            for (int c = 0; c < 3; ++c) cm = std::max(cm, 100.f * std::fabs(rest.p[c] - cur.p[c]));
                            if ((deg > .05f || cm > .05f) && copy_write(part + 8, &rest, sizeof rest)) {
                                wrote = true;
                                ++necklock_writes364;
                                necklock_deg364 = std::max(necklock_deg364, deg);
                                necklock_cm364 = std::max(necklock_cm364, cm);
                            }
                        }
                    }
                    if (!_stricmp(nm, "necklwr_g")) continue; // its children (neck_g...) keep the game's own animation
                }
                const unsigned n = field<unsigned>(part, 0x34);
                const uintptr_t kids = field<uintptr_t>(part, 0x30);
                if (n <= 64 && kids)
                    for (unsigned k = 0; k < n && todo < 16; ++k) pending[todo++] = field<uintptr_t>(kids, k * 4);
            }
            if (wrote) {
                const unsigned char dirty = 1;
                copy_write(child + 0x13, &dirty, 1);
            }
            const uint64_t now = GetTickCount64();
            if (kja_cloth_kit03c::logger &&
                (child != necklock_child364 || nodes != necklock_nodes364 || now - necklock_tick364 >= 10000)) {
                kja_cloth_kit03c::logger(
                    "NECKLOCK364 body=%s head=%p locked_nodes=%u writes=%u worst_deg=%.2f worst_cm=%.2f", map->name,
                    reinterpret_cast<void*>(child), nodes, necklock_writes364, necklock_deg364, necklock_cm364);
                necklock_child364 = child;
                necklock_nodes364 = nodes;
                necklock_tick364 = now;
                necklock_writes364 = 0;
                necklock_deg364 = necklock_cm364 = 0;
            }
            return;
        }
    }
    bool head_face_offset(int target, T& offset) const {
        if (target < 0) return false;
        if (target != head) {
            offset = inverse(map->entries[target].bind);
            offset.p = {};
            return true;
        }
        const uintptr_t entries = field<uintptr_t>(gob, 0x1bc);
        const int count = field<int>(gob, 0x1c0);
        if (!entries || count < 0 || count > 512) return false;
        uintptr_t child = 0;
        for (int i = 0; i < count; ++i) {
            const uintptr_t e = field<uintptr_t>(entries, i * 4);
            if (!e || field<uintptr_t>(e, 0x20) != 0x5045e0) continue;
            const uintptr_t b = field<uintptr_t>(e, 0x24);
            if (!b || field<uintptr_t>(b, 0x14) != gob || field<uintptr_t>(b, 0x18) != h[head].part) continue;
            const uintptr_t c = field<uintptr_t>(b, 0x10);
            if (!c || child) return false;
            child = c;
        }
        const uintptr_t face_root = field<uintptr_t>(child, 0x98), face_model = field<uintptr_t>(child, 0x84);
        if (!child || !face_root || !face_model) return false;
        uintptr_t pending[max_nodes]{face_root}, seen[max_nodes]{};
        int todo = 1, nseen = 0;
        uintptr_t face = 0, fallback = 0;
        while (todo) {
            const uintptr_t part = pending[--todo];
            if (!part || field<uintptr_t>(part, 0x40) != child) return false;
            for (int i = 0; i < nseen; ++i)
                if (seen[i] == part) return false;
            if (nseen >= max_nodes) return false;
            seen[nseen++] = part;
            const uintptr_t node = field<uintptr_t>(part, 4);
            if (!node) return false;
            const char* raw = head_name(reinterpret_cast<void*>(node));
            char face_name[65]{};
            bool end = false;
            for (int k = 0; k < 64 && raw; ++k) {
                if (!copy_read(reinterpret_cast<uintptr_t>(raw) + k, face_name + k, 1)) return false;
                if (!face_name[k]) {
                    end = true;
                    break;
                }
            }
            if (!end) return false;
            if (!_stricmp(face_name, "head_g")) {
                if (face) return false;
                face = part;
            }
            if (!_stricmp(face_name, "hturn_g")) fallback = part;
            const unsigned n = field<unsigned>(part, 0x34);
            const uintptr_t kids = field<uintptr_t>(part, 0x30);
            if (n > max_nodes || todo + int(n) > max_nodes || (n && !kids)) return false;
            for (unsigned k = 0; k < n; ++k) {
                const uintptr_t c = field<uintptr_t>(kids, k * 4);
                if (field<uintptr_t>(c, 0x3c) != part) return false;
                pending[todo++] = c;
            }
        }
        if (!face) face = fallback;
        if (!face) return false;
        T local{};
        uintptr_t part = face;
        int depth = 0;
        while (part && depth++ < max_nodes) {
            if (field<uintptr_t>(part, 0x40) != child) return false;
            PartTRS trs{};
            if (!copy_read(part + 8, &trs, sizeof(trs)) || !unit_trs(trs)) return false;
            local = mul(from_native(trs), local);
            if (part == face_root) {
                part = 0;
                break;
            }
            part = field<uintptr_t>(part, 0x3c);
            if (!part) return false;
        }
        if (part || field<uintptr_t>(child, 0x98) != face_root || field<uintptr_t>(child, 0x84) != face_model)
            return false;
        offset = local;
        offset.p = {};
        return true;
    }

    void restore(bool frame_boundary = false) {
        if (!frame_boundary) kja_cloth13s::reset(cloth13s_state); // real ownership loss, not per-frame byte restoration
        // Native byte restoration is per frame; stance lifetime is per owner/model.
        if (!frame_boundary || !kja_formstance::config.frame_continuity) formstance.reset();
        head_aim_state.reset();
        // Never chase an old tree after a model/area/equipment replacement.
        if (!identity()) {
            for (auto& n : h) n.touched = false;
            for (auto& j : fpj) j.touched = false;
            return;
        }
        fpj_restore(); // Rest locals back (only joints this cache wrote)
        for (int i = 0; i < map->count; ++i) {
            auto& n = h[i];
            if (!n.touched) continue;
            PartTRS cur{};
            // Preserve a later native writer instead of clobbering it with a snapshot.
            if (copy_read(n.part + 8, &cur, sizeof(cur)) && writable(n.part + 8, sizeof(cur))) {
                if (kja_dlgpose13s::enabled) {
                    const auto out = kja_dlgpose13s::restore_channels(cur, n.written, n.saved);
                    copy_write(n.part + 8, &out, sizeof(out));
                } else if (!memcmp(&cur, &n.written, sizeof(cur)))
                    copy_write(n.part + 8, &n.saved, sizeof(cur));
            }
            n.touched = false;
        }
        if (writable(gob + 0x13, 1)) {
            const unsigned char dirty = 1;
            copy_write(gob + 0x13, &dirty, 1);
        }
    }
    // FLOURISH verification: model transform of node i from a set of locals (parents precede children in every Map).
    T chain(const PartTRS* l, int i, const bool* valid, bool& ok) const {
        T m = from_native(l[i]);
        ok = !valid || valid[i];
        for (int p = map->entries[i].parent, g = 0; p >= 0 && g < max_nodes; p = map->entries[p].parent, ++g) {
            m = mul(from_native(l[p]), m);
            if (valid && !valid[p]) ok = false;
        }
        return m;
    }
    // FLOURISH verification: mixing the root-level LightsaberHook/DeflectHook locals on their own moved the blade on a
    // straight line from K2's hook to the JA rhand pin while rhand followed the blended joint chain, so the blade could
    // leave the hand during the 0.2/0.25 s blends. Re-pin each hook to the BLENDED rhand with K2's own hook-from-rhand
    // offset faded toward the JA pin (identity) by the same weight: w=0 is K2's hook. Invalid K2 locals keep the plain
    // mix.
    void pin_hooks(PartTRS* next, float w) const {
        if (!(w < 1.f) || !map || rhand < 0) return;
        PartTRS k2[max_nodes];
        bool valid[max_nodes]{};
        for (int i = 0; i < map->count; ++i) {
            k2[i] = h[i].saved;
            valid[i] = unit_trs(k2[i]);
        }
        bool ok = true, ok_b = true;
        const T k2_rhand = chain(k2, rhand, valid, ok);
        const T rhand_b = chain(next, rhand, nullptr, ok_b);
        if (!ok) return;
        const float a = 1.f - (w > 0.f ? w : 0.f); // K2 share
        for (int hook : {saber_hook, deflect_hook})
            if (hook >= 0) {
                bool ok_h = true;
                const T off = mul(inverse(k2_rhand), chain(k2, hook, valid, ok_h));
                if (!ok_h) continue;
                float q[4];
                to_quat(off, q);
                if (q[3] < 0)
                    for (float& c : q) c = -c; // XYZW, nlerp toward identity
                float r[4] = {q[0] * a, q[1] * a, q[2] * a, q[3] * a + (1.f - a)};
                float n = 0;
                for (float c : r) n += c * c;
                if (!(n > 1e-12f)) continue;
                n = 1.f / std::sqrt(n);
                T faded = quaternion(r[0] * n, r[1] * n, r[2] * n, r[3] * n);
                faded.p = off.p * double(a);
                const T target = mul(rhand_b, faded);
                const int parent = map->entries[hook].parent;
                bool ok_p = true;
                next[hook] = native(parent < 0 ? target : mul(inverse(chain(next, parent, nullptr, ok_p)), target),
                                    h[hook].has_previous ? &h[hook].previous : nullptr);
            }
    }
    // K2's g6r1/b6a1 (S_Male02, the only supermodel holding them) aim the pistols along model +Y only through the WHOLE
    // chain: rootdummy is turned -45 deg and torso_g -15.5 deg, and the arms reach back across the chest by about +55
    // deg. It also stacked the full view yaw and pitch on JA's lower_lumbar, which already carries 45% of the yaw and
    // 40% of the pitch (cg_players.cpp ~2163-2169). This solves the chest in MODEL space instead: chest = aim(view yaw
    // - body yaw, view pitch) * K2's own model-space chest, so the arms are exactly K2's authored aim turned onto the
    // crosshair whatever the JA lower body does. spine_split of the remaining heading twist goes to the lower spine
    // (yaw about model up only) so the waist does not carry it all; non-arm chest children (headhook, neck, Impact)
    // keep their JA model rotation so the head still looks where JA looks. Targets are written to out/use for the lower
    // spine and chest children; the chest target goes to chest. All of them are then blended exactly like the arm
    // groups (weight, clip transition). FPSUPER keys only the 28 arm nodes, so a clip rode on whatever chest JA posed.
    // With a long gun the JA stance turns the chest away and the whole clip (arms + weapon) left the picture: on the
    // human with the heavy repeater the weapon vanished during idle. While a clip owns the arms the chest (torsoUpr_g)
    // is placed so that the clip's right hand AT ITS FIRST FRAME is exactly this frame's first-person READY hand of the
    // JA / IK solve; the clip then moves relative to READY for every body, stance and view pitch. Only the arm meshes
    // are drawn in first person, and the other chest children keep their JA model transform. The reference is captured
    // once per started clip (serial); serial 0 = pin off. A refusal leaves the 12y behaviour (arms on the JA chest).
    bool fps_chain_local(const PartTRS* next, int k,
                         T& out) const { // The local this frame draws: clip on arm nodes, JA on the collars
        const PartTRS& l = kja_fpsuper::arm_node(map->entries[k].name) ? h[k].saved : next[k];
        if (!unit_trs(l)) return false;
        out = from_native(l);
        return true;
    }
    bool fps_native_hand(
        const PartTRS* next,
        T& out) { // rhand_g in chest space as drawn (hand <- forearm <- bicepL <- bicep <- rcollar_g <- rcollar_dum <- chest)
        if (!map || spine <= 0 || fps_hand < 0) {
            fps_why = "map";
            return false;
        }
        T m{};
        if (!fps_chain_local(next, fps_hand, m)) {
            fps_why = "hand_local";
            return false;
        }
        int p = map->entries[fps_hand].parent, g = 0;
        for (; p >= 0 && p != spine && g < 12; p = map->entries[p].parent, ++g) {
            T l{};
            if (!fps_chain_local(next, p, l)) {
                fps_why = "chain_local";
                return false;
            }
            m = mul(l, m);
        }
        if (p != spine) {
            fps_why = "chain_spine";
            return false;
        }
        if (!finite(m.p)) {
            fps_why = "chain_finite";
            return false;
        }
        out = m;
        return true;
    }
    bool fps_arm_branch(
        int i) const { // A chest child that carries an arm (rcollar_dum / lcollar_dum) follows the pinned chest
        for (int k = 0; k < map->count; ++k)
            if (kja_fpsuper::arm_node(map->entries[k].name)) {
                int p = k, g = 0;
                for (; p >= 0 && p != i && g < 16; p = map->entries[p].parent, ++g) {}
                if (p == i) return true;
            }
        return false;
    }
    bool fps_pin(PartTRS* next, float share, uint32_t serial) {
        if (!serial) {
            fps_serial = 0;
            fps_ref_ok = false;
            return false;
        }
        T rel{};
        if (!fps_native_hand(next, rel)) {
            ++fps_refused;
            return false;
        }
        if (serial != fps_serial) {
            fps_serial = serial;
            fps_ref = rel;
            fps_ref_ok = true;
        }
        if (!fps_ref_ok) {
            fps_why = "ref";
            return false;
        }
        const int lower = map->entries[spine].parent;
        if (lower < 0) {
            fps_why = "lower";
            ++fps_refused;
            return false;
        }
        bool ok = true;
        const T parent = chain(next, lower, nullptr, ok);
        const T ja_chest = mul(parent, from_native(next[spine]));
        const T ready_hand =
            chain(next, fps_hand, nullptr, ok); // the JA / IK solve of this frame, before the arm locals are replaced
        T want = mul(ready_hand, inverse(fps_ref));
        { // Keep only motion_now of the clip hand motion since the reference (1 = all of it, 0 = the hand stays on READY)
            const double k = std::clamp(double(kja_fpsuper::motion_now), 0., 1.);
            if (k < .999) {
                T d = mul(inverse(fps_ref), rel);
                float q[4];
                to_quat(d, q);
                if (q[3] < 0)
                    for (float& c : q) c = -c;
                const double half = std::acos(std::clamp(double(q[3]), -1., 1.)), s = std::sin(half);
                T ds = quaternion(0, 0, 0, 1);
                if (s > 1e-9) {
                    const double a = half * k, f = std::sin(a) / s;
                    ds = quaternion(q[0] * f, q[1] * f, q[2] * f, std::cos(a));
                }
                ds.p = d.p * k;
                want = mul(mul(ready_hand, ds), inverse(rel));
            }
        }
        if (!finite(want.p) || !finite(ja_chest.p)) {
            fps_why = "solve";
            ++fps_refused;
            return false;
        }
        {
            const T d = mul(inverse(ja_chest), want);
            const double tr = (std::max)(-1., (std::min)(1., (d.r[0] + d.r[4] + d.r[8] - 1.) * .5));
            const V s = want.p - ja_chest.p;
            fps_turn_deg = float(std::acos(tr) * 180. / pi);
            fps_shift_cm = float(std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z) * 100.);
        }
        for (int i = 0; i < map->count; ++i)
            if (map->entries[i].parent == spine && !kja_fpsuper::arm_node(map->entries[i].name) && !fps_arm_branch(i) &&
                (!kja_dlgpose13s::enabled || kja_dlgpose13s::gaze_branch(map->entries[i].name))) {
                const T kept = mul(inverse(want), mul(ja_chest, from_native(next[i])));
                next[i] = mix(next[i], native(kept, h[i].has_previous ? &h[i].previous : nullptr), share);
            }
        next[spine] =
            mix(next[spine], native(mul(inverse(parent), want), h[spine].has_previous ? &h[spine].previous : nullptr),
                share);
        fps_why = "ok";
        return true;
    }
    bool aim_spine(const PartTRS* ja, const BlasterMask& m, PartTRS& chest, PartTRS* out, bool* use,
                   const PartTRS* source = nullptr) const {
        if (!map || spine <= 0) return false;
        const int lower = map->entries[spine].parent;
        if (lower <= 0) return false;
        PartTRS k2[max_nodes];
        bool valid[max_nodes]{};
        for (int i = 0; i < map->count; ++i) {
            k2[i] = source ? source[i] : h[i].saved;
            valid[i] = unit_trs(k2[i]);
        }
        k2[0] = ja[0];
        valid[0] = true; // the map root is the same Part in both chains: measure both below JA's written root
        bool ok = true;
        const T native_chest = chain(k2, spine, valid, ok);
        if (!ok) return false;
        bool ok_j = true;
        const T ja_lower = chain(ja, lower, nullptr, ok_j);
        const T ja_chest = mul(ja_lower, from_native(ja[spine]));
        const T aim = mul(yaw(m.yaw), quaternion(std::sin(-m.pitch * .5), 0, 0, std::cos(m.pitch * .5)));
        const T want = mul(aim, native_chest); // rotation is the target; positions stay the locals' own
        auto heading = [](const T& t, double& a) {
            const double x = t.r[1], y = t.r[4];
            if (!(x * x + y * y > .04)) return false;
            a = std::atan2(y, x);
            return true;
        };
        T lower_model = ja_lower;
        double hw = 0, hl = 0;
        const double s = std::clamp(double(m.spine_split), 0.0, 1.0);
        if (s > 0 && heading(want, hw) && heading(ja_lower, hl)) {
            T turned = mul(yaw(std::remainder(hw - hl, 2 * pi) * s), ja_lower);
            turned.p = ja_lower.p;
            const int up = map->entries[lower].parent;
            bool ok_p = true;
            const T parent = up < 0 ? T{} : chain(ja, up, nullptr, ok_p);
            T local = mul(inverse(parent), turned);
            local.p = from_native(ja[lower]).p;
            out[lower] = native(local, h[lower].has_previous ? &h[lower].previous : nullptr);
            use[lower] = true;
            lower_model = turned;
        }
        T local = mul(inverse(lower_model), want);
        local.p = from_native(source ? source[spine] : h[spine].saved).p;
        chest = native(local, h[spine].has_previous ? &h[spine].previous : nullptr);
        for (int i = 0; i < map->count; ++i)
            if (map->entries[i].parent == spine && !arm_group[i] &&
                (!kja_dlgpose13s::enabled || kja_dlgpose13s::gaze_branch(map->entries[i].name))) {
                const T l = from_native(ja[i]);
                T kept = mul(inverse(want), mul(ja_chest, l));
                kept.p = l.p;
                out[i] = native(kept, h[i].has_previous ? &h[i].previous : nullptr);
                use[i] = true;
            }
        return true;
    }
    // Preserve the observed native cast's chest orientation below the JA root, independent of the locomotion
    // pelvis/lower-spine rotation. Local offsets stay attached to their parent; no native root translation enters
    // locomotion. The lower spine feathers the seam; upper descendants retain the native clip. A malformed native chain
    // refuses the entire upper layer.
    bool cast_pose(PartTRS* next, float weight) const {
        if (!map || spine <= 0 || !(weight > 0.f) || !std::isfinite(weight)) return false;
        const int lower = map->entries[spine].parent;
        if (lower <= 0) return false;
        PartTRS k2[max_nodes]{}, composed[max_nodes]{};
        bool valid[max_nodes]{};
        for (int i = 0; i < map->count; ++i) {
            k2[i] = h[i].saved;
            valid[i] = unit_trs(k2[i]);
            composed[i] = next[i];
            if (flourish_mask[i] > 0.f && !valid[i]) return false;
        }
        k2[0] = next[0];
        valid[0] = unit_trs(next[0]);
        bool ok = true;
        const T native_chest = chain(k2, spine, valid, ok);
        if (!ok) return false;
        const T ja_chest = chain(next, spine, nullptr, ok);
        const float w = std::clamp(weight, 0.f, 1.f);
        for (int i = 0; i < map->count; ++i)
            if (flourish_mask[i] > 0.f) composed[i] = mix(k2[i], next[i], 1.f - w * flourish_mask[i]);
        const T target = from_native(mix(native(native_chest), native(ja_chest), 1.f - w));
        T local = mul(inverse(chain(composed, lower, nullptr, ok)), target);
        local.p = from_native(composed[spine]).p;
        composed[spine] = native(local, h[spine].has_previous ? &h[spine].previous : nullptr);
        for (int i = 0; i < map->count; ++i)
            if (!unit_trs(composed[i])) return false;
        memcpy(next, composed, map->count * sizeof(PartTRS));
        return true;
    }
    // 1 = the JA pose alone.
    unsigned compose_blaster(PartTRS* next, const BlasterMask& mask, const PartTRS* shot_source = nullptr,
                             const PartTRS* ready_source = nullptr, const float* hand_weight = nullptr) {
        const auto* arms = &mask;
        if (!shot_source && arm_clip != arms->clip) {
            arm_clip = arms->clip;
            for (int i = 0; i < map->count; ++i) clip_from[i] = h[i].has_previous ? h[i].previous : next[i];
        }
        bool capture = !ready_source && !arms->firing;
        for (int i = 0; i < map->count; ++i)
            if (arm_group[i] && !unit_trs(h[i].saved)) capture = false;
        if (capture) {
            for (int i = 0; i < map->count; ++i) guard[i] = h[i].saved;
            guard_valid = true;
        }
        // Model-space chest (see aim_spine); the lower spine and chest children get blended targets too.
        PartTRS spine_target{}, extra_target[max_nodes];
        bool extra[max_nodes]{};
        const bool model_spine =
            arms->spine && arms->model_aim && aim_spine(next, *arms, spine_target, extra_target, extra, ready_source);
        if (ready_source && arms->spine && !model_spine) return 0;
        unsigned applied = 0;
        for (int i = 0; i < map->count; ++i) {
            const unsigned group = arm_group[i];
            if (!group || (group == 3 && !arms->spine)) continue;
            const float w = hand_weight
                                ? (group == 3 ? std::min(hand_weight[0], hand_weight[1]) : hand_weight[group - 1])
                                : arms->weight;
            if (w <= 0.f) continue;
            PartTRS source = shot_source ? shot_source[i] : h[i].saved;
            if (arms->firing && !arms->both && group != 3 && group != arms->hand + 1) {
                if (!ready_source && !guard_valid) continue;
                source = ready_source ? ready_source[i] : guard[i];
            }
            if (!unit_trs(source)) continue;
            if (group == 3 && model_spine)
                source = spine_target;
            else if (group == 3) {
                // Upper spine: native posture plus JA view yaw/pitch. Root, pelvis, legs and lower spine remain the
                // exact JA solve.
                T src = from_native(source),
                  aim = mul(yaw(arms->yaw), quaternion(std::sin(-arms->pitch * .5), 0, 0, std::cos(arms->pitch * .5)));
                const V pos = src.p;
                src = mul(aim, src);
                src.p = pos;
                source = native(src);
            }
            next[i] = mix(source, next[i], 1.f - std::clamp(w, 0.f, 1.f));
            if (group <= 2) applied |= 1u << (group - 1);
            if (arms->transition < 1 && arms->clip)
                next[i] = mix(clip_from[i], next[i], std::clamp(arms->transition, 0.f, 1.f));
        }
        if (model_spine)
            for (int i = 0; i < map->count; ++i)
                if (extra[i] && !arm_group[i] && unit_trs(extra_target[i])) {
                    const float w = hand_weight ? std::min(hand_weight[0], hand_weight[1]) : arms->weight;
                    next[i] = mix(extra_target[i], next[i], 1.f - std::clamp(w, 0.f, 1.f));
                    if (arms->transition < 1 && arms->clip)
                        next[i] = mix(clip_from[i], next[i], std::clamp(arms->transition, 0.f, 1.f));
                }
        return applied;
    }
    using FinalLayer = void (*)(Cache&, PartTRS*, void*);
    inline static FinalLayer player_wrist_layer = nullptr;
    const char* apply(uint64_t& reposed, float blend = 1.f, const BlasterMask* arms = nullptr,
                      float flourish_upper = 0.f, float cast_upper = 0.f,
                      const kja_cast_source::Key* cast_source = nullptr, uint32_t cast_frame = 0,
                      uint64_t cast_incarnation = 0, float crush_body = 0.f, float action_upper = 0.f,
                      const kja_head_aim::Frame* head_aim = nullptr, const kja_head_aim::Policy* head_policy = nullptr,
                      float fp_super = 0.f, uint32_t fp_super_serial = 0, float duel_body = 0.f,
                      bool native_throw = false, FinalLayer final_layer = nullptr, void* final_context = nullptr) {
        cast_applied = false;
        duelfx_composed_valid = false;
        if (kja_dlgpose13s::enabled && kja_dlgpose13s::native_control) return "dlgpose13s_native_owner";
        if (!identity()) return "changed_tree";
        const kja_cast_source::Key current_cast_source{gob, model, root, generation, cast_frame, cast_incarnation};
        if (cast_upper > 0.f && (!cast_source || !cast_source->same(current_cast_source))) cast_upper = 0.f;
        PartTRS next[max_nodes]{};
        if (!writable(gob + 0x13, 1)) return "unwritable_gob";
        // The complete transaction is validated before the first write. The standalone replay uses this exact path
        // against its synthetic Parts.
        for (int i = 0; i < map->count; ++i) {
            auto& n = h[i];
            PartTRS cur{};
            if (!writable(n.part + 8, sizeof(cur)) || !copy_read(n.part + 8, &cur, sizeof(cur)))
                return "unwritable_part";
            next[i] = native(result.local[i], n.has_previous ? &n.previous : nullptr);
            if (!n.touched)
                n.saved = cur;
            else if (memcmp(&cur, &n.written, sizeof(cur))) {
                ++reposed;
                if (kja_dlgpose13s::enabled)
                    kja_dlgpose13s::observe_channels(n.saved, cur, n.written);
                else
                    n.saved = cur;
            }
            if (blend < 1.f)
                next[i] = mix(n.saved, next[i], blend);
            else if (flourish_upper > 0.f && flourish_mask[i] > 0.f)
                next[i] = mix(n.saved, next[i], 1.f - std::clamp(flourish_upper, 0.f, 1.f) * flourish_mask[i]);
        }
        // CRUSH02 keeps actual native victim articulation; JA retains root translation/physics.
        if (crush_body > 0.f) {
            bool root_found = false;
            for (int i = 0; i < map->count; ++i) {
                if (!unit_trs(h[i].saved)) {
                    if (crush_lenient357) continue;
                    return "crush_native_invalid";
                }
                if (map->entries[i].parent < 0) continue;
                const PartTRS ja = next[i];
                next[i] = mix(h[i].saved, ja, 1.f - std::clamp(crush_body, 0.f, 1.f));
                if (!_stricmp(map->entries[i].name, "rootdummy")) {
                    memcpy(next[i].p, ja.p, sizeof(ja.p));
                    root_found = true;
                }
            }
            if (!root_found) return "crush_root_missing";
        }
        if (cast_upper > 0.f && blend == 1.f && flourish_upper <= 0.f) cast_applied = cast_pose(next, cast_upper);
        if (arms && arms->weight > 0 && blend == 1.f && flourish_upper <= 0.f && cast_upper <= 0.f) {
            compose_blaster(next, *arms);
        } else
            guard_valid = false;
        // Current native run, arms/upper spine only, lowest priority. No head, face, pelvis, leg, root or cloth
        // ownership is borrowed.
        if (action_upper > 0.f) {
            for (int i = 0; i < map->count; ++i)
                if (kja_tpaction::lower_priority(arm_group[i], blend, flourish_upper, cast_upper,
                                                 arms ? arms->weight : 0.f, 0.f) &&
                    unit_trs(h[i].saved))
                    next[i] = mix(h[i].saved, next[i], 1.f - std::clamp(action_upper, 0.f, 1.f));
        }
        // FPSUPER: only player call supplies this share. Exact arm-name mask; root/pelvis/torso/head/legs remain the
        // existing JA/IK transaction.
        if (fp_super > 0.f && !kja_fpsuper::proc) { // In proc mode the arms keep the ready IK
            if (blend < 1.f || flourish_upper > 0.f || cast_upper > 0.f || crush_body > 0.f)
                return "fpsuper_owner_conflict";
            if (fps_hand >= 0 && !unit_trs(h[fps_hand].saved))
                return "fpsuper_native_invalid"; // With mixed-case names matched, an arm node without a valid native local keeps its JA local instead of refusing the clip
            fps_pin(next, std::clamp(fp_super, 0.f, 1.f),
                    fp_super_serial); // Reads the READY hand, so before the arm locals change
            for (int i = 0; i < map->count; ++i)
                if (kja_fpsuper::arm_node(map->entries[i].name) && unit_trs(h[i].saved)) {
                    next[i] = mix(h[i].saved, next[i], 1.f - std::clamp(fp_super, 0.f, 1.f));
                }
        }
        kja_fpsuper::delta_ok =
            false; // Proc mode, the clip right-hand motion since the settled reference, for the READY presentation
        if (fp_super > 0.f && kja_fpsuper::proc && kja_fpsuper::proc_clip && fp_super_serial) {
            T rel{};
            if (fps_native_hand(next, rel)) {
                if (kja_fpsuper::delta_frame == 1 && spine > 0 && unit_trs(h[spine].saved))
                    rel = mul(from_native(h[spine].saved), rel); // Pelvis frame, the clip chest motion counts
                if (fp_super_serial != fps_serial) {
                    fps_serial = fp_super_serial;
                    fps_ref = rel;
                    fps_ref_ok = true;
                }
                if (fps_ref_ok) {
                    const T d = mul(inverse(fps_ref), rel);
                    if (finite(d.p)) {
                        for (int k = 0; k < 9; ++k) kja_fpsuper::delta_r[k] = d.r[k];
                        kja_fpsuper::delta_p[0] = d.p.x;
                        kja_fpsuper::delta_p[1] = d.p.y;
                        kja_fpsuper::delta_p[2] = d.p.z;
                        kja_fpsuper::delta_ok = true;
                    }
                }
            }
        }
        if (kja_fpsuper::spin != 0. && rhand >= 0 &&
            unit_trs(next[rhand])) { // Pistol flourish, the weapon turns in the hand about the trigger finger
            const T hk = from_native(next[rhand]);
            T piv = quaternion(0, 0, 0, 1);
            piv.p = V{0, kja_fpsuper::spin_pivot_y, kja_fpsuper::spin_pivot_z};
            T back = quaternion(0, 0, 0, 1);
            back.p = V{0, -kja_fpsuper::spin_pivot_y, -kja_fpsuper::spin_pivot_z};
            const T spun = mul(hk, mul(piv, mul(axis_angle(V{1, 0, 0}, kja_fpsuper::spin), back)));
            if (finite(spun.p)) next[rhand] = native(spun, h[rhand].has_previous ? &h[rhand].previous : nullptr);
        }
        if (kja_fpsuper::spin != 0. && kja_fpsuper::proc_family == 2 && lhand_hook >= 0 &&
            unit_trs(next[lhand_hook])) { // Dual pistols, the left weapon spins too
            const T hk = from_native(next[lhand_hook]);
            T piv = quaternion(0, 0, 0, 1);
            piv.p = V{0, kja_fpsuper::spin_pivot_y, kja_fpsuper::spin_pivot_z};
            T back = quaternion(0, 0, 0, 1);
            back.p = V{0, -kja_fpsuper::spin_pivot_y, -kja_fpsuper::spin_pivot_z};
            const T spun = mul(hk, mul(piv, mul(axis_angle(V{1, 0, 0}, kja_fpsuper::spin), back)));
            if (finite(spun.p))
                next[lhand_hook] = native(spun, h[lhand_hook].has_previous ? &h[lhand_hook].previous : nullptr);
        }
        // Native articulation over the current JA solve; keep JA root translation.
        if (duel_body > 0.f) {
            if (blend < .999f || flourish_upper > 0.f || cast_upper > 0.f || crush_body > 0.f || action_upper > 0.f ||
                fp_super > 0.f || (arms && arms->weight > 0.f))
                return "duelfx_owner_conflict";
            for (int i = 0; i < map->count; ++i) {
                if (map->entries[i].parent < 0) continue;
                if (!unit_trs(h[i].saved)) return "duelfx_native_invalid";
                const PartTRS ja = next[i];
                next[i] = mix(h[i].saved, ja, 1.f - std::clamp(duel_body, 0.f, 1.f));
                if (!_stricmp(map->entries[i].name, "rootdummy")) {
                    const float z13o = next[i].p[2];
                    memcpy(next[i].p, ja.p, sizeof(ja.p)); // Clip height, JA x/y
                    if (kja_duelfx02_pose::ground13o_on) {
                        next[i].p[2] = z13o;
                        if (kja_duelfx02_pose::ground13o)
                            kja_duelfx02_pose::ground13o(gob, ja.p[2], h[i].saved.p[2], duel_body);
                    }
                }
            }
            pin_hooks(next, 1.f - std::clamp(duel_body, 0.f, 1.f));
        }
        if (native_throw)
            pin_hooks(next, 0.f); // Full native release/catch hook offset; JA root/legs retained
        else if (blend < 1.f)
            pin_hooks(next, blend);
        else if (flourish_upper > 0.f)
            pin_hooks(next, 1.f - std::clamp(flourish_upper, 0.f, 1.f));
        else if (cast_applied)
            pin_hooks(next, 1.f - std::clamp(cast_upper, 0.f, 1.f));
        // Head aim composes inside this validated write/restore transaction, after arms/cast/FP priority is known.
        // Missing head identity yields.
        if (head_aim && head_policy) {
            auto aim = *head_aim;
            aim.allowed = aim.allowed && blend == 1.f && flourish_upper <= 0.f && cast_upper <= 0.f &&
                          crush_body <= 0.f && action_upper <= 0.f && duel_body <= 0.f;
            const int target = kja_head_aim::head_node(*map);
            T offset{};
            if (!head_policy->enabled || !kja_head_aim::eligible(aim) || !head_face_offset(target, offset))
                head_aim_state.reset();
            else
                kja_head_aim::apply(*map, next, target, offset, aim, *head_policy, head_aim_state,
                                    arms && arms->weight > 0.f);
        } else
            head_aim_state.reset();
        const bool new_cloth = kja_cloth13s::final_robe_pose;
        const auto* cloth_profile =
            kja_cloth13s::enabled ? (clothjka01_profile ? clothjka01_profile : kja_cloth13s::profile(name)) : nullptr;
        kja_cloth13s::State cloth_pending = cloth13s_state;
        kja_cloth13s::Report cloth_report{};
        uint64_t cloth_frame = 0;
        bool cloth_solved = false;
        unsigned native_matched = 0, native_kept = 0;
        const bool cloth_loaded = kja_cloth_kit03c::enabled && GetModuleHandleW(L"cloth-dynamics-k2.dll") != nullptr;
        unsigned cloth13r_matched = 0, cloth13r_kept = 0;
        auto compose_cloth = [&]() {
            if (cloth_profile) {
                float p[3]{}, q[4]{}, scale = 0;
                LARGE_INTEGER counter{}, frequency{};
                const bool source = kja_cloth13s::frame_id && copy_read(gob + 0xa4, p, sizeof(p)) &&
                                    copy_read(gob + 0xb0, q, sizeof(q)) &&
                                    copy_read(gob + 0x1e0, &scale, sizeof(scale)) &&
                                    QueryPerformanceCounter(&counter) && QueryPerformanceFrequency(&frequency) &&
                                    frequency.QuadPart > 0;
                double norm = 0;
                for (float v : q) norm += double(v) * v;
                if (source && std::isfinite(norm) && std::fabs(norm - 1.) <= .01) {
                    T actor = quaternion(q[1], q[2], q[3], q[0]);
                    actor.p = {p[0], p[1], p[2]};
                    cloth_frame = kja_cloth13s::frame_id();
                    PartTRS staged[max_nodes];
                    const size_t bytes = map->count * sizeof(PartTRS);
                    std::memcpy(staged, next, bytes);
                    cloth_solved =
                        kja_cloth13s::apply(*map, *cloth_profile, staged, cloth_pending, actor, scale, cloth_frame,
                                            double(counter.QuadPart) / double(frequency.QuadPart), cloth_report,
                                            kja_cloth13s::paused && kja_cloth13s::paused());
                    if (cloth_solved) std::memcpy(next, staged, bytes);
                } else
                    cloth_report.reset = "source_refused";
                if (cloth_solved) return true;
                if (kja_cloth_kit03c::logger && cloth13s_refusal != cloth_report.reset) {
                    cloth13s_refusal = cloth_report.reset;
                    kja_cloth_kit03c::logger(
                        "CLOTH13S model=%s solver=refused pose_source=final_JA colliders=%u reset=%s committed=0", name,
                        cloth_report.colliders, cloth_report.reset);
                }
                if (!new_cloth) return false;
                if (cloth_pending.valid) kja_cloth13s::reset(cloth_pending);
            }
            const auto* old_profile = kja_cloth_kit03c::profile_for(name);
            for (int i = 0; i < map->count; ++i) {
                if (new_cloth && native_cloth_helper[i]) {
                    ++native_matched;
                    if (unit_trs(h[i].saved) && h[i].saved.scale > 0.f) {
                        next[i] = h[i].saved;
                        ++native_kept;
                    }
                } else {
                    cloth13r_matched += kja_cloth_kit03c::matches(old_profile, map->entries[i].name);
                    cloth13r_kept +=
                        kja_cloth_kit03c::preserve(name, map->entries[i].name, cloth_loaded, h[i].saved.q, next[i].q);
                }
            }
            return true;
        };
        if (!new_cloth && !compose_cloth()) return "cloth13s_refused";
        // Same final locals / hook binder as the held weapons. This runs after native cast, FP, IK and cloth
        // composition, on every apply.
        PartTRS force_native[max_nodes]{};
        if (kja_forcefx::enabled && cast_applied)
            for (int i = 0; i < map->count; ++i) force_native[i] = h[i].saved;
        const auto force_binding = kja_sabergrip::bind(*map);
        const auto force_correction =
            kja_forcefx::pin(*map, next, cast_applied ? force_native : nullptr, force_binding.hook, cast_applied);
        // Compose the entire native-to-gameplay transition after every IK, action, head, cloth and hook layer. It
        // cannot be bypassed by an arm mask.
        if (kja_dlgpose13s::enabled) {
            if (dlgpose13s_resume < 0.) dlgpose13s_resume = kja_dlgpose13s::now_s;
            const float w = kja_dlgpose13s::share(kja_dlgpose13s::now_s - dlgpose13s_resume);
            dlgpose13s_weight = w;
            if (w < 1.f)
                for (int i = 0; i < map->count; ++i) next[i] = mix(h[i].saved, next[i], w);
        }
        // Use the same body pose the renderer will display, including dialogue hand-back blend.
        if (new_cloth) compose_cloth();
        if (final_layer && crush_body <= 0.f && duel_body <= 0.f &&
            (!kja_dlgpose13s::enabled || dlgpose13s_weight >= .999f))
            final_layer(*this, next, final_context);
        kja_exar_cape164::Result exar_cape{};
        if (exar_cape_bound) {
            PartTRS native_cape[6]{};
            for (unsigned i = 0; i < 6; ++i) native_cape[i] = h[kja_exar_cape164::cape_joints[i]].saved;
            exar_cape = kja_exar_cape164::apply(native_cape, next);
        }
        if (!identity()) return "changed_tree";
        if (cast_applied && (!cast_source || !cast_source->same(current_cast_source))) {
            cast_applied = false;
            return "changed_cast_source";
        }
        // Headhook is the body model's own authored rest under torsoUpr_g after every layer (the collar is welded
        // there).
        if (head >= 0 && head < map->count && map->entries[head].parent >= 0 && h[head].node) {
            float r[7]{};
            PartTRS rest = next[head];
            if (copy_read(h[head].node + 0x10, r, sizeof r)) {
                std::memcpy(rest.p, r, 3 * sizeof(float));
                std::memcpy(rest.q, r + 3, 4 * sizeof(float));
                if (unit_trs(rest)) next[head] = rest;
            }
        }
        for (int i = 0; i < map->count; ++i) {
            auto& n = h[i];
            if (wk.prof && wk.masked[i]) {
                n.touched = false;
                continue;
            } // WOOKIEE01 face mask: K2 keeps animating these locals
            n.written = next[i];
            n.touched = true;
            if (!copy_write(n.part + 8, &next[i], sizeof(PartTRS))) {
                if (identity() && writable(n.part + 8, sizeof(PartTRS)))
                    copy_write(n.part + 8, &n.saved, sizeof(PartTRS));
                n.touched = false;
                restore();
                return "write_fault";
            }
            n.previous = next[i];
            n.has_previous = true;
        }
        if (duel_body > 0.f || (kja_dlgpose13s::enabled && dlgpose13s_weight < 1.f)) {
            duelfx_composed = result;
            for (int i = 0; i < map->count; ++i) {
                bool ok = true;
                duelfx_composed.local[i] = from_native(next[i]);
                duelfx_composed.model[i] = chain(next, i, nullptr, ok);
            }
            duelfx_composed_valid = true;
        }
        if (fpj_active && fp_super <= 0.f)
            fpj_write(); // Ring/pinky locals (a fault disables FPJOINT01 only, never the pose)
        const unsigned char dirty = 1;
        if (!copy_write(gob + 0x13, &dirty, 1)) {
            restore();
            return "write_fault";
        }
        neck_lock364();
        if (kja_exar_cape164::enabled && !_stricmp(name, "PMBOM") && kja_cloth_kit03c::logger &&
            kja_cloth13s::frame_id) {
            const uint64_t frame = kja_cloth13s::frame_id();
            const unsigned state = !exar_cape_bound ? 1 : !exar_cape.accepted ? 2 : 3;
            if (exar_cape_log_state != state || frame - exar_cape_log_frame >= 120) {
                exar_cape_log_state = state;
                exar_cape_log_frame = frame;
                kja_cloth_kit03c::logger(
                    "EXARCLOTH164 model=PMBOM gob=%p generation=%u state=%u before_mm=%.2f after_mm=%.2f committed=1",
                    reinterpret_cast<void*>(gob), generation, state, exar_cape.before * 1000., exar_cape.after * 1000.);
            }
        }
        kja_forcefx::committed(gob, generation,
                               force_correction); // after the complete successful write/dirty transaction
        if (cloth_solved) {
            const bool first = !cloth13s_state.valid;
            cloth13s_state = cloth_pending;
            cloth13s_refusal = nullptr;
            if (kja_cloth_kit03c::logger &&
                (first || std::strcmp(cloth_report.reset, "none") || cloth_frame - cloth13s_log_frame >= 600)) {
                cloth13s_log_frame = cloth_frame;
                kja_cloth_kit03c::logger(
                    "CLOTH13S model=%s solver=%s pose_source=final_JA colliders=%u reset=%s steps=%u duplicate=%d frame=%llu committed=1 writers=%u elapsed_ms=%.3f actor_delta_m=%.4f anchor_delta_m=%.4f projections=%u",
                    name, cloth_report.solver, cloth_report.colliders, cloth_report.reset, cloth_report.substeps,
                    int(cloth_report.duplicate), static_cast<unsigned long long>(cloth_frame), cloth_report.writers,
                    cloth_report.elapsed * 1000., cloth_report.actor_delta, cloth_report.anchor_delta,
                    cloth_report.projections);
            }
        } else if (new_cloth && native_matched) {
            cloth13s_state = cloth_pending;
            const uint32_t stamp = native_matched | (native_kept << 8) | (uint32_t(cloth_profile != nullptr) << 16);
            if (kja_cloth_kit03c::logger && stamp != native_cloth_stamp) {
                native_cloth_stamp = stamp;
                kja_cloth_kit03c::logger(
                    "CLOTHJKA01 model=%s solver=native_local helpers=%u kept=%u profile=%d committed=1", name,
                    native_matched, native_kept, int(cloth_profile != nullptr));
            }
        } else
            kja_cloth_kit03c::committed(name, cloth13r_stamp, cloth_loaded, cloth13r_matched, cloth13r_kept);
        return nullptr;
    }
    // FPJOINT01 ----
    void fpj_note(const char* state) const {
        static uintptr_t last_model = 0;
        static const char* last_state = nullptr;
        static const char* last_reason = nullptr;
        if (!kja_fpj::logger || (last_model == model && last_state == state && last_reason == fpj_reason)) return;
        last_model = model;
        last_state = state;
        last_reason = fpj_reason;
        int found = 0;
        for (const auto& j : fpj) found += j.part != 0;
        int rest = 0;
        for (bool b : kja_fpj::rest_ok) rest += b;
        kja_fpj::logger(
            "FPJOINT01 bind model=%s state=%s reason=%s joints=%d/8 appear01_exact=%d rest_rows=%d/8 switch=%d (fallback/off = fpj_ never written)",
            name, state, fpj_reason, found, int(appear_exact), rest, int(kja_fpj::enabled));
    }
    bool fpj_fail(const char* why, bool any) {
        fpj_active = false;
        fpj_reason = why;
        if (any) fpj_note("fallback");
        for (auto& j : fpj)
            if (!j.touched) j = FpjJoint{};
        return false;
    }
    void fpj_bind(NameResolver get_name) {
        fpj_active = false;
        fpj_reason = "off";
        for (auto& j : fpj) j = FpjJoint{};
        if (!map) return;
        int any = 0;
        for (int k = 0; k < kja_fpj::joint_count; ++k) {
            const int pi = fprifle01_find(*map, kja_fpj::joint_parent[k]);
            if (pi < 0 || !h[pi].part) continue;
            const uint32_t cnt = h[pi].count;
            if (cnt > 128 || !h[pi].children) continue;
            for (uint32_t c = 0; c < cnt; ++c) {
                const uintptr_t part = field<uintptr_t>(h[pi].children, c * 4);
                if (!part) continue;
                const uintptr_t node = field<uintptr_t>(part, 4);
                if (!node) continue;
                const char* raw = get_name(reinterpret_cast<void*>(node));
                char n[65]{};
                bool term = false;
                if (raw)
                    for (int i = 0; i < 64; ++i) {
                        if (!copy_read(reinterpret_cast<uintptr_t>(raw) + i, n + i, 1)) break;
                        if (!n[i]) {
                            term = true;
                            break;
                        }
                    }
                if (!term || !kja_fpj::same_name(n, kja_fpj::joint_name[k])) continue;
                ++any;
                if (fpj[k].part) return void(fpj_fail("duplicate_joint", true));
                float r[7]{};
                if (field<uintptr_t>(part, 0x40) != gob || field<uintptr_t>(part, 0x3c) != h[pi].part ||
                    field<uint32_t>(part, 0x34) != 0 || !writable(part + 8, sizeof(PartTRS)) ||
                    !copy_read(node + 0x10, r, sizeof(r)))
                    return void(fpj_fail("joint_links", true));
                if (!kja_fpj::rest_matches(k, r))
                    return void(fpj_fail(kja_fpj::rest_ok[k] ? "rest_mismatch" : "no_rest_rows", true));
                auto& j = fpj[k];
                j.part = part;
                j.node = node;
                j.parent = h[pi].part;
                memcpy(j.rest.p, r, 3 * sizeof(float));
                memcpy(j.rest.q, r + 3, 4 * sizeof(float));
                j.rest.scale = 1;
            }
        }
        if (!any && !kja_fpj::enabled) return; // body without fpj_ joints, switch off: silent (h26e)
        if (!kja_fpj::enabled) {
            fpj_reason = "switch_off";
            fpj_note("off");
            return;
        }
        if (!any) {
            fpj_reason = "no_joints";
            fpj_note("fallback");
            return;
        }
        if (!appear_exact) return void(fpj_fail("appear01_not_exact", true));
        for (const auto& j : fpj)
            if (!j.part) return void(fpj_fail("missing_joint", true));
        fpj_active = true;
        fpj_reason = "ok";
        fpj_note("active");
    }
    void
    fpj_frame(const ArmOverride*
                  fp) { // per solve: authored ring/pinky locals for the sides the FPRIFLE01 authored step applies to
        fpj_yield[0] = fpj_yield[1] = false;
        for (bool& w : fpj_want) w = false;
        if (!fpj_active || !fp || !(fp->weight > 0) || !map) return;
        for (int sd = 0; sd < 2; ++sd) {
            if (!fp->use[sd]) continue;
            const ArmAuthored& a = fp->authored[sd];
            if (!a.valid || !fprifle01_prefix(map->name, a.body)) continue;
            if (a.n > 0 || a.jn > 0) fpj_yield[sd] = true;
            for (int r = 0; r < a.jn && r < 4; ++r) {
                const int k = kja_fpj::joint_index(a.jname[r]);
                if (k < 0 || kja_fpj::side_of(k) != sd || !finite(a.jlocal[r].p)) continue;
                fpj_target[k] = a.jlocal[r];
                fpj_want[k] = true;
            }
        }
    }
    bool fpj_same(const FpjJoint& j) const {
        return j.part && field<uintptr_t>(j.part, 4) == j.node && field<uintptr_t>(j.part, 0x3c) == j.parent &&
               field<uintptr_t>(j.part, 0x40) == gob && field<uint32_t>(j.part, 0x34) == 0;
    }
    void fpj_write() {
        for (int k = 0; k < kja_fpj::joint_count; ++k) {
            auto& j = fpj[k];
            if (!fpj_want[k] && !j.touched) continue; // K2's own rest local stays untouched
            if (!fpj_same(j)) {
                fpj_restore();
                fpj_fail("changed_joint", true);
                return;
            }
            PartTRS next = fpj_want[k] ? native(fpj_target[k], j.touched ? &j.written : nullptr) : j.rest;
            if (kja_dlgpose13s::enabled && dlgpose13s_weight < 1.f) next = mix(j.rest, next, dlgpose13s_weight);
            if (!unit_trs(next) || !writable(j.part + 8, sizeof(PartTRS)) ||
                !copy_write(j.part + 8, &next, sizeof(PartTRS))) {
                fpj_restore();
                fpj_fail("write_fault", true);
                return;
            }
            j.written = next;
            j.touched = fpj_want[k];
        }
    }
    void fpj_restore() {
        for (auto& j : fpj) {
            if (!j.touched) continue;
            PartTRS cur{};
            if (fpj_same(j) && copy_read(j.part + 8, &cur, sizeof(cur)) && writable(j.part + 8, sizeof(cur))) {
                if (kja_dlgpose13s::enabled) {
                    const auto out = kja_dlgpose13s::restore_channels(cur, j.written, j.rest);
                    copy_write(j.part + 8, &out, sizeof(out));
                } else if (!memcmp(&cur, &j.written, sizeof(cur)))
                    copy_write(j.part + 8, &j.rest, sizeof(cur));
            }
            j.touched = false;
        }
    }
};
struct Runtime {
    bool enabled = false, ready = false, faulted = false;
    HANDLE mapping = nullptr;
    const kja_pose_shared_v2* shared = nullptr;
    uint64_t next_open = 0;
    Lease lease{};
    Cache cache{};
    kja_pose_block_v2 packet{}, last_packet{};
    kja_ja_block paired{}, last_pair{};
    bool have_last = false;
    uintptr_t scene = 0, player_gob = 0;
    uint32_t render_frame = 0;
    uint64_t calls = 0, writes = 0, reposed = 0, restores = 0, cache_builds = 0, rejects = 0;
    double retarget_us = 0, max_clamp = 0;
    uint32_t solved_frame = 0xffffffffu; // The cull-entry solve is reused by the body's render hook in the same frame
    BlasterMask blaster_mask{};
    kja_head_aim::Policy head_aim_policy{};
    kja_head_aim::Frame head_aim_frame{};
    float action_upper = 0.f;      // Refreshed after native Animate and cleared on release.
    kja_wookiee::Equip wk_equip{}; // The player's K2 weapon classes, set by the bridge each frame
    float blend = 1.f;
    float flourish_upper = 0.f;         // native upper-body share; lower body stays the exact JA solve
    kja_cast_source::Key cast_source{}; // Bound observation, checked again by actual cache transaction.
    bool native_throw = false;          // Player-only native hook ownership for whole throw window
    float cast_upper = 0.f;             // Only populated after an actual native casting run advances
    // WORLD-space first-person arm targets for this render frame, supplied by the bridge
    // (first_person_weapon_native_FPWEAP02_v001.inl). fp_weight = the share used by this frame's solve; while it is > 0
    // the BLASTER02 native arm mask yields (local copy, weight 0, no spine) in cache.apply.
    bool (*fp_arms)(const kja_ja_block& paired, uint32_t render_frame, ArmOverride& world) = nullptr;
    float (*fp_super)(uintptr_t body, uint32_t render_frame) = nullptr; // player-only native arm lease
    uint32_t (*fp_super_serial)() = nullptr; // Id of the started clip for the chest pin (0 = pin off)
    void (*fp_super_stop)() = nullptr;       // stop owned runs before replacing the old player cache
    void (*fp_super_applied)(uintptr_t, uint32_t, float) = nullptr; // observed successful player transaction
    float fp_weight = 0.f;
    Reject rejection = Reject::owner;
    const char* state = "disabled";
    // Handback=false for a K2-local visual release JA never sees (see Lease::ownership).
    void (*feedback_log)(const char*, ...) = nullptr;
    uint32_t feedback_actor = 0, feedback_frame = 0, reported = 0;
    kja_pose_resume::Echo last_echo{};
    void owner(bool ja, bool handback = true) {
        const bool was_owned = lease.owned, was_due = lease.epoch_due;
        lease.ownership(enabled && !faulted && ja, kja::now(), handback);
        if (was_owned != lease.owned || was_due != lease.epoch_due) {
            reported = 0;
            if (feedback_log)
                feedback_log(
                    "POSERESUME159 lease host=%u actor=%08x owned=%u due=%u handback=%u last_epoch=%u last_gen=%u barrier=%llu",
                    feedback_frame, feedback_actor, unsigned(lease.owned), unsigned(lease.epoch_due),
                    unsigned(handback), lease.epoch, lease.generation, lease.barrier);
        }
        if (!lease.owned) {
            cache.formstance.reset();
            if (fp_super_stop) fp_super_stop();
            ready = have_last = false;
            solved_frame = 0xffffffffu;
        }
    }
    bool read_player(kja_pose_block_v2& p, kja_pose_resume::Echo& echo) const {
        return kja::read(shared->entities[0], p) && kja_pose_resume::read_echo(*shared, p.seq, echo);
    }
    void sample_transition(const kja_pose_block_v2& p, const kja_pose_resume::Echo& e, Reject why) {
        const uint32_t bit = 1u << unsigned(why);
        if (reported & bit) return;
        reported |= bit;
        if (feedback_log)
            feedback_log(
                "POSERESUME159 sample host=%u actor=%08x echo_actor=%08x echo_frame=%u echo_qpc=%llu flags=%08x tag=%08x seq=%u frame=%u qpc=%llu epoch=%u gen=%u crc=%08x lease_epoch=%u lease_gen=%u due=%u barrier=%llu result=%s",
                feedback_frame, feedback_actor, e.actor, e.host_frame, e.host_qpc, e.flags, e.version, p.seq, p.frame,
                p.qpc, p.ownership_epoch, p.entity_generation, p.source_asset_crc, lease.epoch, lease.generation,
                unsigned(lease.epoch_due), lease.barrier, reason(why));
    }
    void finish(bool frame_boundary = false) {
        cache.restore(frame_boundary);
        ++restores;
        ready = false;
        scene = player_gob = 0;
    }
    RigPolicy policy{};
    RigStats rig{}; // THROWANIM: finger/head constraints and their largest corrections since the last report
    void configure(const wchar_t* ini) {
        head_aim_policy.enabled = GetPrivateProfileIntW(L"kja", L"head_aim", 1, ini) != 0;
        head_aim_policy.yaw_deg = std::clamp(int(GetPrivateProfileIntW(L"kja", L"head_aim_yaw_deg", 70, ini)), 0, 70);
        head_aim_policy.pitch_deg =
            std::clamp(int(GetPrivateProfileIntW(L"kja", L"head_aim_pitch_deg", 35, ini)), 0, 35);
        head_aim_policy.ease_ms =
            std::clamp(int(GetPrivateProfileIntW(L"kja", L"head_aim_ease_ms", 120, ini)), 1, 1000);
        policy.rigid_fingers = GetPrivateProfileIntW(L"kja", L"rigid_fingers", 1, ini) != 0;
        policy.rigid_head = GetPrivateProfileIntW(L"kja", L"rigid_head", 1, ini) != 0;
        policy.head_follow = std::clamp(int(GetPrivateProfileIntW(L"kja", L"head_follow_pct", 0, ini)), 0, 100) / 100.0;
        policy.head_max = std::clamp(int(GetPrivateProfileIntW(L"kja", L"head_max_deg", 30, ini)), 0, 90) * pi / 180;
        // rigid_girdle reaches the NPC/ally path too (companion Kreia, the PC in an NPC slot), so the A/B switch covers
        // every JA-posed body. Only the rigid_* keys are shared; NPC head_follow/head_max stay default.
        policy.rigid_girdle = GetPrivateProfileIntW(L"kja", L"rigid_girdle", 1, ini) != 0;
        npc_rig_policy.rigid_fingers = policy.rigid_fingers;
        npc_rig_policy.rigid_head = policy.rigid_head;
        npc_rig_policy.rigid_girdle = policy.rigid_girdle;
        kja_arms02::configure(ini);
        kja_wookiee::configure(ini, kja_appear::logger);
        kja_sabergrip::configure(ini);
    }
    // Used to derive the fixed grip offset for the hook pin.
    bool hook_offset(T& off) const {
        if (!cache.map || cache.rhand < 0 || cache.saber_hook < 0 || !cache.identity()) return false;
        T model[max_nodes];
        for (int i = 0; i < cache.map->count; ++i) {
            PartTRS cur{};
            if (!copy_read(cache.h[i].part + 8, &cur, sizeof(cur))) return false;
            const T l = from_native(cur);
            const int par = cache.map->entries[i].parent;
            model[i] = par < 0 ? l : mul(model[par], l);
        }
        off = mul(inverse(model[cache.rhand]), model[cache.saber_hook]);
        return true;
    }
    // Gob-space model transform of map node `node` composed from the LIVE Part locals (as hook_offset does). The weapon
    // gob is attached from these, so the bridge measures the barrel axis against them right after update_dependents.
    // arm_end(side): the hand node of the arm limb (side 0 = left limb 1, 1 = right limb 3).
    int arm_end(int side) const {
        if (!cache.map) return -1;
        const auto& l = cache.map->limbs[side ? 3 : 1];
        return !l.leg && l.e >= 0 && l.e < cache.map->count ? l.e : -1;
    }
    bool live_model(int node, T& out) const {
        if (!cache.map || node < 0 || node >= cache.map->count || !cache.identity()) return false;
        T model[max_nodes];
        for (int i = 0; i <= node; ++i) {
            PartTRS cur{};
            if (!copy_read(cache.h[i].part + 8, &cur, sizeof(cur)) || !unit_trs(cur)) return false;
            const T l = from_native(cur);
            const int par = cache.map->entries[i].parent;
            model[i] = par < 0 ? l : mul(model[par], l);
        }
        out = model[node];
        return true;
    }
    bool open() {
        if (shared) return true;
        uint64_t now = kja::now();
        if (now < next_open) return false;
        next_open = now + kja::frequency();
        mapping = OpenFileMappingA(FILE_MAP_READ, FALSE, KJA_POSE_SHM_NAME);
        if (!mapping) return false;
        shared = static_cast<const kja_pose_shared_v2*>(switch08::ipc::map_slot(
            mapping, shared, FILE_MAP_READ, 0, 0, sizeof(kja_pose_shared_v2), "pose_runtime_v004.h:793"));
        if (!shared) {
            CloseHandle(mapping);
            mapping = nullptr;
            return false;
        }
        return true;
    }
    void close() {
        if (shared) UnmapViewOfFile(shared);
        if (mapping) CloseHandle(mapping);
        shared = nullptr;
        mapping = nullptr;
        have_last = false;
    }
    bool prepare(kja_shared* v1, kja_ja_block& j) {
        ready = false;
        if (!enabled || faulted || !lease.owned) {
            state = "disabled_or_K2_owner";
            return false;
        }
        if (!open()) {
            state = "mapping_absent";
            return false;
        }
        if (!header(*shared)) {
            rejection = Reject::header;
            state = "packet_rejected";
            ++rejects;
            return false;
        }
        bool transient = true;
        for (int tries = 0; tries < 3; ++tries) {
            kja_ja_block before{}, after{};
            kja_pose_block_v2 p{};
            kja_pose_resume::Echo echo{};
            if (!kja::read(v1->ja, before) || !read_player(p, echo) || !kja::read(v1->ja, after) ||
                before.seq != after.seq)
                continue;
            rejection = validate(p, before, kja::now(), kja::frequency(), schema_id,
                                 form01_expected(p.source_asset_crc), source_count);
            if (rejection == Reject::frame) continue;
            transient = false;
            if (rejection != Reject::ok) {
                sample_transition(p, echo, rejection);
                break;
            }
            if (!kja::valid_pose(before) || !(before.flags & KJA_JA_RUNNING) || (before.flags & KJA_JA_DEAD)) {
                rejection = Reject::owner;
                break;
            }
            if (!kja_pose_resume::bound(echo, feedback_actor, lease.barrier, p.qpc, kja::now(), kja::frequency())) {
                rejection = Reject::entity;
                sample_transition(p, echo, rejection);
                break;
            }
            const bool new_epoch = lease.accepted && p.ownership_epoch != lease.epoch;
            if (lease.accepted && last_echo.version == kja_pose_resume::tag && last_echo.actor == echo.actor &&
                int32_t(p.entity_generation - lease.generation) < 0) {
                rejection = Reject::generation;
                sample_transition(p, echo, rejection);
                break;
            }
            auto candidate = lease;
            rejection = candidate.accept(p);
            sample_transition(p, echo, rejection); // log the pre-commit epoch, even on success
            if (rejection != Reject::ok) break;
            lease = candidate;
            last_echo = echo;
            if (new_epoch) {
                solved_frame = 0xffffffffu;
                cache.history = {};
                for (auto& n : cache.h) n.has_previous = false;
            }
            last_packet = packet = p;
            last_pair = paired = before;
            j = before;
            have_last = true;
            ready = true;
            state = "paired";
            return true;
        }
        if (!transient) have_last = false; // a later torn read cannot revive a contradicted sample
        if (transient && have_last &&
            kja_pose_resume::bound(last_echo, feedback_actor, lease.barrier, last_packet.qpc, kja::now(),
                                   kja::frequency()) &&
            validate(last_packet, last_pair, kja::now(), kja::frequency(), schema_id,
                     form01_expected(last_packet.source_asset_crc), source_count) == Reject::ok &&
            lease.accept(last_packet) == Reject::ok) {
            packet = last_packet;
            paired = last_pair;
            j = last_pair;
            ready = true;
            state = "paired_cached";
            return true;
        }
        ++rejects;
        state = "packet_rejected";
        if (rejection == Reject::clock) close();
        return false;
    }
    void arm(uintptr_t s, uintptr_t g, uint32_t frame) {
        scene = s;
        player_gob = g;
        render_frame = frame;
        if (!s || !g) ready = false;
    }
    void skin(uintptr_t g, bool ja, uintptr_t current_player) {
        ++calls;
        if (!ready || !enabled || faulted || !ja || !lease.owned || g != player_gob || g != current_player || !g)
            return;
        if (field<uintptr_t>(0xa20020, 0) != scene || field<uintptr_t>(g, 0x94) != scene) {
            state = "scene_mismatch";
            return;
        }
        if (validate(packet, paired, kja::now(), kja::frequency(), schema_id, form01_expected(packet.source_asset_crc),
                     source_count) != Reject::ok) {
            if (fp_super_stop) fp_super_stop();
            cache.restore();
            ready = false;
            state = "stale_at_skin";
            return;
        }
        if (cache.gob != g || cache.generation != packet.entity_generation || !cache.identity()) {
            if (fp_super_stop) fp_super_stop(); // FPSUPER: old tree is still qualified here
            cache.restore();
            ++cache_builds;
            solved_frame = 0xffffffffu;
            if (!cache.build(g, packet.entity_generation)) {
                cache.map = nullptr;
                ready = false;
                state = "unsupported_or_incomplete_model";
                return;
            }
        }
        // Only unit-scale Gobs are mapped by the supplied calibrated maps.
        float scale = field<float>(g, 0x1e0);
        if (!std::isfinite(scale) || std::abs(scale - 1.f) > .001f) {
            state = "unsupported_gob_scale";
            ready = false;
            return;
        }
        float q[4];
        kja_vec3 pos{};
        if (!copy_read(g + 0xb0, q, sizeof(q)) || !copy_read(g + 0xa4, &pos, sizeof(pos))) return;
        double norm = 0;
        for (float v : q) norm += double(v) * v;
        if (!std::isfinite(norm) || std::abs(norm - 1) > .02) return;
        T gob = quaternion(q[1], q[2], q[3], q[0]);
        gob.p = {pos.x, pos.y, pos.z};
        if (!finite(gob.p)) return;
        T feet = yaw(packet.body_yaw_k2);
        feet.p = {packet.feet_k2[0], packet.feet_k2[1], packet.feet_k2[2]};
        {
            T leaned;
            if (jet_lean50_frame(paired, feet, render_frame, leaned)) feet = leaned;
        }
        T correction = mul(mul(inverse(gob), feet), yaw(-pi / 2));
        uint64_t start = kja::now();
        const float super_share = !native_throw && fp_super ? fp_super(g, render_frame) : 0.f;
        if (solved_frame != render_frame) {
            const double floor_z = -double(paired.ground_below_m);
            const bool grounded =
                (paired.flags & KJA_JA_ON_GROUND) && std::isfinite(floor_z) && paired.ground_below_m >= 0;
            ArmOverride fp{};
            const ArmOverride* fpp = nullptr;
            fp_weight = 0.f; // FP presentation targets (world -> map)
            if (!native_throw && fp_arms && fp_arms(paired, render_frame, fp) && fp.weight > 0 && fp_to_map(fp, feet)) {
                fpp = &fp;
                fp_weight = float(std::min(1.0, fp.weight));
            }
            // Extras only for a bound profile;
            Extras wx{};
            Extras* wxp = nullptr;
            if (cache.wk.prof) {
                kja_wookiee::Inputs in{};
                in.legs_anim = packet.legs_anim;
                in.torso_anim = packet.torso_anim;
                in.equip = wk_equip;
                in.dt = cache.wk.last_qpc && packet.qpc > cache.wk.last_qpc
                            ? double(packet.qpc - cache.wk.last_qpc) / double(kja::frequency())
                            : 0;
                in.reset = !cache.wk.last_qpc;
                cache.wk.last_qpc = packet.qpc;
                kja_wookiee::prepare(cache.wk, *cache.map, packet,
                                     kja_appear::pack.gla_bound ? kja_appear::pack.gla_source : nullptr, in, wx);
                wxp = &wx;
            }
            if (!fp327::timed(fp327::retarget_body, [&] {
                    return retarget(*cache.map, packet, yaw(pi / 2), correction, cache.history, cache.result,
                                    kja_appear::active() ? kja_appear::contacts_for_map(*cache.map)
                                                         : enemy02_contacts_for(*cache.map),
                                    grounded ? &floor_z : nullptr, policy.rigid_girdle ? cache.girdle : nullptr,
                                    kja_arms02::player(*cache.map, (paired.flags & KJA_JA_THIRD_PERSON) != 0), fpp,
                                    wxp);
                })) {
                state = "retarget_failed";
                return;
            } // Girdle before arm IK; ARMS02 arm rebase; FPWEAP02 fpp; WOOKIEE01 wxp
            if (wxp) kja_wookiee::after(cache.wk, wx);
            rig.arm_shift_m = std::max(rig.arm_shift_m, cache.result.max_arm_shift);
            solved_frame = render_frame;
            retarget_us = double(kja::now() - start) * 1e6 / kja::frequency();
            rig.girdle_m =
                std::max(rig.girdle_m, cache.result.max_girdle); // Largest girdle socket correction, for the rig: line
            {
                RigStats s{};
                fp327::timed(fp327::fingers, [&] {
                    return constrain_throwanim(*cache.map, cache.result, cache.finger,
                                               policy.rigid_head ? cache.head : -1, policy, &s,
                                               kja_fpsuper::body_class_w(cache.map->name) ? fpp : nullptr);
                });
                if (s.finger_m > rig.finger_m) {
                    rig.finger_m = s.finger_m;
                    rig.torso_anim = packet.torso_anim;
                    rig.legs_anim = packet.legs_anim;
                }
                rig.head_m = std::max(rig.head_m, s.head_m);
                if (s.head_deg > rig.head_deg) {
                    rig.head_deg = s.head_deg;
                    rig.head_kept_deg = s.head_kept_deg;
                }
            }
            cache.fpj_frame(super_share > 0.f ? nullptr : fpp); // Ring/pinky targets (inactive = none, no yield)
            if (cache.wk.prof) {
                const bool gr = cache.wk.grip_right, gl = cache.wk.grip_left;
                cache.wk.grip_right = gr && !cache.fpj_yield[1];
                cache.wk.grip_left = gl && !cache.fpj_yield[0];
                kja_wookiee::grip(cache.wk, *cache.map, cache.result);
                cache.wk.grip_right = gr;
                cache.wk.grip_left = gl;
            } // WOOKIEE01 grip curl bias (FPJOINT01: yields where authored fingers apply)
            {
                kja_formstance::Frame stance{};
                stance.now = double(kja::now()) / double(kja::frequency());
                if (kja_formstance::player_sample) kja_formstance::player_sample(paired, packet, stance);
                if (stance.allowed && (fp_weight > 0.f || super_share > 0.f))
                    stance.allowed_gate = "first_person_presentation";
                stance.allowed = stance.allowed && fp_weight <= 0.f && super_share <= 0.f;
                kja_formstance::run(cache.formstance, *cache.map, cache.result, correction, stance, "player",
                                    kja_appear::active() ? kja_appear::contacts_for_map(*cache.map)
                                                         : enemy02_contacts_for(*cache.map));
            }
            kja_unarmed355::run(cache.unarmed355, *cache.map, cache.result, correction, packet.torso_anim,
                                packet.torso_time_s, double(kja::now()) / double(kja::frequency()), 0,
                                fp_weight <= 0.f && super_share <= 0.f && !native_throw &&
                                    (paired.flags & KJA_JA_THIRD_PERSON) != 0 && cast_upper <= 0.f &&
                                    flourish_upper <= 0.f);
            kja_sabergrip::player(*cache.map, packet, cache.result, fp_weight,
                                  cache.wk.prof !=
                                      nullptr); // JA hang-tag reverse grip on the weapon dummies, before the hook pin
            kja_orbit_pose::apply(*cache.map, packet, cache.result, correction,
                                  gob); // Full detached tag transform; hook pin follows it
            if (kja_saberfp03::probe.want && cache.head >= 0)
                kja_saberfp03::probe.sample(mul(gob, cache.result.model[cache.head]).p, paired); // Measurement only
            if (cache.rhand >= 0)
                for (int hook : {cache.saber_hook, cache.deflect_hook})
                    if (hook >= 0) {
                        const int parent = cache.map->entries[hook].parent;
                        const T m = cache.result.model[cache.rhand];
                        cache.result.model[hook] = m;
                        cache.result.local[hook] = parent < 0 ? m : mul(inverse(cache.result.model[parent]), m);
                    }
        }
        const float w = blend < 0.f ? 0.f : (blend > 1.f ? 1.f : blend);
        BlasterMask arms = blaster_mask;
        if (fp_weight > 0.f) {
            arms.weight = 0.f;
            arms.spine = false;
        } // g6r1/b6a1 yield to the FP presentation
        auto aim = head_aim_frame;
        aim.gob = gob;
        aim.frame = render_frame;
        aim.now_s = double(kja::now()) / double(kja::frequency());
        aim.body_yaw = packet.body_yaw_k2;
        aim.view_yaw = paired.view_yaw_k2;
        aim.pitch = double(paired.view_pitch_deg) * pi / 180;
        aim.ja_flags = paired.flags;
        aim.torso_anim = packet.torso_anim;
        aim.legs_anim = packet.legs_anim;
        aim.allowed = aim.allowed && fp_weight <= 0.f && !native_throw;
        const float duel_share =
            !native_throw && kja_duelfx02_pose::weight ? kja_duelfx02_pose::weight(g, render_frame) : 0.f;
        const float crush357 = crush_player357 && w >= .999f && fp_weight <= 0.f && super_share <= 0.f &&
                                       duel_share <= 0.f && !native_throw
                                   ? crush_player357(g)
                                   : 0.f;
        const bool crushed357 = crush357 > 0.f;
        crush_lenient357 = crushed357;
        if (crushed357) {
            arms.weight = 0.f;
            arms.spine = false;
            aim.allowed = false;
        }
        if (const char* error = cache.apply(
                reposed, w, &arms, crushed357 ? 0.f : flourish_upper, crushed357 ? 0.f : cast_upper, &cast_source,
                render_frame, cache_builds + 1, crush357, fp_weight > 0.f || crushed357 ? 0.f : action_upper, &aim,
                &head_aim_policy, super_share, super_share > 0.f && fp_super_serial ? fp_super_serial() : 0u,
                duel_share, native_throw,
                fp_weight <= 0.f && super_share <= 0.f && !native_throw && cast_upper <= 0.f && flourish_upper <= 0.f
                    ? Cache::player_wrist_layer
                    : nullptr,
                &render_frame)) {
            cache.restore();
            ready = false;
            state = error;
            if (!strcmp(error, "write_fault")) faulted = true;
            return;
        }
        if (super_share > 0.f && fp_super_applied) fp_super_applied(g, render_frame, super_share);
        if (duel_share > 0.f && kja_duelfx02_pose::applied) kja_duelfx02_pose::applied(g, render_frame, duel_share);
        if (w >= .999f)
            kja_sabervfx_pose::capture(*cache.map, packet,
                                       cache.duelfx_composed_valid ? cache.duelfx_composed : cache.result, gob);
        else
            kja_sabervfx_pose::sample = {};
        ++writes;
        max_clamp = cache.result.max_clamp;
        state = w < 1.f ? "blended" : "written";
    }
};
}
