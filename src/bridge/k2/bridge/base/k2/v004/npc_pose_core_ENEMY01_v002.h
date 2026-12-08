#pragma once
// (design 4.3): validate_npc for pose v2 slots 1..7. Pure (offline-tested, T11). It replaces the player-only rules of
// kja_pose::validate (pose_core_v004.h:64,69-71): k2_object_id and ownership_epoch equal the grant's, frame/qpc equal
// the same JA frame's status record, feet/yaw agree with the status within 1e-4; schema, CRC, flags, mask, bones and
// staleness exactly as validate.
#include "pose_core_v004.h"
#include "../../protocol/kja_npc_ENEMY01_v002.h"
namespace kja_npc_pose {
using kja_pose::Reject;
inline Reject validate_npc(const kja_pose_block_v2& p, const kja_npc_status& st, const kja_npc_grant& g, uint64_t now,
                           uint64_t freq, uint32_t schema, uint32_t crc, int count, bool ignore_clock = false) {
    using namespace kja_pose;
    if (p.payload_bytes != sizeof(p)) return Reject::size;
    if (p.skeleton_schema != schema || p.bone_count != uint32_t(count)) return Reject::schema;
    if (p.source_asset_crc != crc) return Reject::asset;
    if (p.k2_object_id != g.object_id || st.object_id != g.object_id) return Reject::entity;
    if (p.ownership_epoch != g.owner_epoch || st.owner_epoch != g.owner_epoch) return Reject::epoch;
    if (st.generation != g.generation) return Reject::generation;
    if ((p.flags & 7) != 7) return Reject::flags;
    const uint64_t mask = uint64_t(p.valid_mask_lo) | (uint64_t(p.valid_mask_hi) << 32);
    if (count < 1 || count > 64 || mask != (count == 64 ? ~uint64_t(0) : (uint64_t(1) << count) - 1))
        return Reject::mask;
    if (!ignore_clock &&
        (!freq || !p.qpc || !st.qpc || now < p.qpc || now < st.qpc ||
         double(now - p.qpc) * 1000 / freq > KJA_STALE_MS || double(now - st.qpc) * 1000 / freq > KJA_STALE_MS))
        return Reject::clock;
    if (p.frame != st.frame || p.qpc != st.qpc) return Reject::frame;
    const V feet{p.feet_k2[0], p.feet_k2[1], p.feet_k2[2]}, sf{st.feet.x, st.feet.y, st.feet.z};
    if (!finite(feet) || !finite(sf) || length(feet - sf) > 1e-4 || !std::isfinite(p.body_yaw_k2) ||
        !std::isfinite(st.yaw) || std::abs(std::remainder(double(p.body_yaw_k2) - st.yaw, 2 * pi)) > 1e-4)
        return Reject::transform;
    for (int i = 0; i < count; ++i) {
        const auto& b = p.bones[i];
        double n = 0;
        for (float v : b.q_xyzw) {
            if (!std::isfinite(v)) return Reject::bone;
            n += double(v) * v;
        }
        const V v{b.p_m[0], b.p_m[1], b.p_m[2]};
        if (std::abs(n - 1) > .05 || !finite(v) || length(v) > 20) return Reject::bone;
    }
    return Reject::ok;
}
} // namespace kja_npc_pose
