#pragma once
// LS_DUAL_SPIN_PROTECT = BOTH_A6_SABERPROTECT (909). Stock and form GLA 0x36a37a69 have byte-identical binds and all
// 4293 kata bone samples. Constants are inverse(hand bind) * hang bind from the stock _humanoid.gla, orthonormalized as
// kja_pose.cpp does. Positions are metres, never a made-up circle.
#include "saber_grip_SABERGRIP01_v001.h"
namespace kja_orbit_pose {
using namespace kja_pose;
// Exact Force power append. The bind records and all original samples match.
constexpr bool accepts_asset(uint32_t crc) {
    return crc == KJA_POSE_STOCK_GLA_CRC_V001 || crc == 0x36a37a69u || crc == 0xdf9437d8u;
}
static_assert(accepts_asset(KJA_POSE_STOCK_GLA_CRC_V001) && accepts_asset(0x36a37a69u) && accepts_asset(0xdf9437d8u) &&
                  !accepts_asset(0) && !accepts_asset(0xdf9437d9u),
              "ORBIT01 requires an exact reviewed animation asset");
inline bool enabled = true;
inline bool (*allowed)() = nullptr;
inline uint32_t (*actor)() = nullptr;
struct Sample {
    uint64_t qpc = 0;
    uint32_t frame = 0, epoch = 0, generation = 0, actor_id = 0;
    T world[2];
};
inline Sample sample{};
inline const T bind_delta[2] = {
    {{-0.20451608316403264, -0.97626288996606236, 0.071301762968066659, -0.95992933754697685, 0.21428484837351716,
      0.18060362862955207, -0.19159550789062066, -0.031508307359340258, -0.98096808710757},
     {0.084861771655668772, -0.024695948015848623, 0.0013590883135503884}},
    {{0.20451626436920514, -0.97626285618052955, 0.071301705804981935, -0.95992937556577806, -0.21428500317898902,
      -0.18060324287917842, 0.19159512398378054, -0.031508301363537258, -0.98096816228194883},
     {0.084862099193216245, 0.02469552377045714, 0.0013591486526032606}}};
inline bool bone(const kja_pose_block_v2& p, int i, T& t) {
    if (i < 0 || unsigned(i) >= p.bone_count || !kja_sabergrip::unit_quat(p.bones[i].q_xyzw, t)) return false;
    const auto& v = p.bones[i].p_m;
    t.p = {v[0], v[1], v[2]};
    return finite(t.p) && length(t.p) < 20;
}
inline bool apply(const Map& m, const kja_pose_block_v2& p, Result& r, const T& correction, const T& gob) {
    sample = {};
    if (!enabled || !allowed || !allowed() || p.torso_anim != 909 || p.legs_anim != 909 ||
        !accepts_asset(p.source_asset_crc) || !m.entries || m.count < 1 || m.count > max_nodes)
        return false;
    const auto b = kja_sabergrip::bind(m);
    T next[2];
    for (int s = 0; s < 2; ++s) {
        const int hook = b.hook[s], hand = b.hand_g[s];
        if (hook < 0 || hand < 0) return false;
        T hang;
        if (!bone(p, kja_sabergrip::ja_hang[s], hang)) return false;
        const T hand_bind = mul(m.entries[hand].bind, inverse(m.entries[hand].offset));
        const T hang_bind = mul(hand_bind, bind_delta[s]);
        const T src = mul(yaw(pi / 2), hang);
        next[s] = mul(correction, mul(mul(src, inverse(hang_bind)), m.entries[hook].bind));
        const V direction = unit(rotate(mul(correction, src), kja_sabergrip::w_hang[s]));
        const T turn = kja_sabergrip::swing(rotate(next[s], {0, 0, 1}), direction, 1.0);
        const V position = next[s].p;
        next[s] = mul(turn, kja_sabergrip::rotation_of(next[s]));
        next[s].p = position;
        if (!finite(position) || length(position) > 20 || !finite(direction)) return false;
    }
    // All-or-nothing: a missing left hook never leaves a half-detached pair.
    for (int s = 0; s < 2; ++s) {
        const int hook = b.hook[s];
        const int parent = m.entries[hook].parent;
        r.model[hook] = next[s];
        r.local[hook] = parent < 0 ? next[s] : mul(inverse(r.model[parent]), next[s]);
        bool moved[max_nodes]{};
        moved[hook] = true;
        for (int i = hook + 1; i < m.count; ++i) {
            const int par = m.entries[i].parent;
            if (par >= 0 && moved[par]) {
                moved[i] = true;
                r.model[i] = mul(r.model[par], r.local[i]);
            }
        }
        sample.world[s] = mul(gob, next[s]);
    }
    sample.actor_id = actor ? actor() : 0;
    sample.qpc = p.qpc;
    sample.frame = p.frame;
    sample.epoch = p.ownership_epoch;
    sample.generation = p.entity_generation;
    return true;
}
}
