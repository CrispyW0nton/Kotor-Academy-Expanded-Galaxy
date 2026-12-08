#pragma once
#include "saber_grip_SABERGRIP01_v001.h"
namespace kja_sabervfx_pose {
using namespace kja_pose;
inline bool (*allowed)() = nullptr;
struct Sample {
    uint64_t qpc = 0;
    uint32_t frame = 0, epoch = 0, generation = 0;
    T world[4];
    float length[4]{};
    unsigned mask = 0;
};
inline Sample sample{};
inline void (*extend)(Sample&) = nullptr;
inline void capture_into(Sample& out, const Map& m, const kja_pose_block_v2& p, const Result& r, const T& gob) {
    out = {};
    const auto b = kja_sabergrip::bind(m);
    for (unsigned side = 0; side < 2; ++side) {
        const int n = b.hook[side];
        if (n < 0 || n >= m.count) continue;
        const T t = mul(gob, r.model[n]);
        if (!finite(t.p)) continue;
        out.world[2 * side] = t;
        out.mask |= 1u << (2 * side);
    }
    out.qpc = p.qpc;
    out.frame = p.frame;
    out.epoch = p.ownership_epoch;
    out.generation = p.entity_generation;
}
inline void capture(const Map& m, const kja_pose_block_v2& p, const Result& r, const T& gob) {
    sample = {};
    if (!allowed || !allowed() || p.torso_anim == 909) return; // ORBIT owns its fan, exclusively.
    capture_into(sample, m, p, r, gob);
    if (extend) extend(sample);
}
}
