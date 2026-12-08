#pragma once
#include "../src/core_v001.h"

namespace kja_handoff {
// Health belongs to the ownership lease, not to the animation slot table.
struct PeerSample {
    double age = INFINITY;
    bool header = false, have = false, pose = false, run = false, dead = false;
    unsigned pose_errors = 0;
    bool good() const { return header && have && age <= KJA_STALE_MS && pose && run; }
};
// Diagnostic subterms mirror valid_pose; never relax the actual validator.
inline unsigned pose_errors(const kja_ja_block& j) {
    unsigned e = 0;
    if (!kja::finite(j.feet_k2) || !kja::finite(j.velocity_k2) || !std::isfinite(j.body_yaw_k2)) e |= 1;
    if (!kja::finite(j.cam_pos_k2) || !kja::finite(j.cam_forward) || !kja::finite(j.cam_left) || !kja::finite(j.cam_up))
        e |= 2;
    if (!(j.fov_x_deg > 1 && j.fov_x_deg < 179 && j.fov_y_deg > 1 && j.fov_y_deg < 179)) e |= 4;
    if (!(std::fabs(kja::dot(j.cam_forward, j.cam_forward) - 1) < .05f &&
          std::fabs(kja::dot(j.cam_left, j.cam_left) - 1) < .05f &&
          std::fabs(kja::dot(j.cam_up, j.cam_up) - 1) < .05f && std::fabs(kja::dot(j.cam_forward, j.cam_left)) < .05f &&
          std::fabs(kja::dot(j.cam_forward, j.cam_up)) < .05f && std::fabs(kja::dot(j.cam_left, j.cam_up)) < .05f))
        e |= 8;
    return e;
}
inline PeerSample inspect_peer(bool header, const kja_ja_block* j, uint64_t clock, uint64_t freq) {
    PeerSample p;
    p.header = header;
    p.have = j != nullptr;
    if (j) {
        p.age = kja::age_ms(j->qpc, clock, freq);
        p.pose = kja::valid_pose(*j);
        p.run = (j->flags & KJA_JA_RUNNING) != 0;
        p.dead = (j->flags & KJA_JA_DEAD) != 0;
        p.pose_errors = pose_errors(*j);
    }
    return p;
}
struct PeerHealth {
    uint32_t stale_ms = 250, retake_ms = 500;
    bool bad = false, cooling = false;
    uint64_t bad_since = 0, released_at = 0;
    PeerSample sample{};
    void reset() {
        bad = cooling = false;
        bad_since = released_at = 0;
        sample = {};
    }
    void observe(PeerSample p, uint64_t ticks) {
        sample = p;
        if (p.good()) {
            bad = false;
            bad_since = 0;
        } else if (!bad) {
            bad = true;
            bad_since = ticks;
        }
    }
    uint64_t bad_ms(uint64_t ticks) const { return bad && ticks >= bad_since ? ticks - bad_since : 0; }
    bool expired(uint64_t ticks) const { return bad && bad_ms(ticks) >= stale_ms; }
    void released(uint64_t ticks) {
        cooling = true;
        released_at = ticks;
    }
    bool retake_hold(uint64_t ticks) const {
        return cooling && (ticks < released_at || ticks - released_at < retake_ms);
    }
};
}
