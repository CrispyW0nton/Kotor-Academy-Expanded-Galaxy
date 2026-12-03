// GPL-2.0-only.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kja_compfollow {
using kja_follow::detail::copy3;
using kja_follow::detail::dist2d;
using kja_follow::detail::dist3d;
using kja_follow::detail::len2;

struct Config {
    float start_m = 3.5f;
    float close_stop_m = 2.0f;
    float slot_stop_m = .6f;
    float catch_m = 6.f;
    float catch_gain_mps = 1.8f;
    float max_mps = 12.f;
};
constexpr float lane_clearance_m = 1.1f;
constexpr float vertical_gap_m = 1.1f;
constexpr unsigned trail_capacity = 72;

struct State {
    uint32_t area = 0, leader = 0, last_ms = 0, progress_ms = 0;
    bool valid = false, have_anchor = false, moving = false, running = false;
    unsigned head = 0, count = 0;
    float anchor[3]{}, heading[2]{}, progress[3]{};
    float trail[trail_capacity][3]{};
};

inline const float* point(const State& s, unsigned age) {
    return s.trail[(s.head + trail_capacity - age) % trail_capacity];
}

inline void observe(State& s, const kja_follow::In& in) {
    const float* p = in.leader_pos;
    if (!in.leader_ground || in.leader_k2_owned) return;
    if (!s.have_anchor) {
        s.heading[0] = std::cos(in.leader_yaw);
        s.heading[1] = std::sin(in.leader_yaw);
    } else {
        const float d = dist2d(p, s.anchor);
        if (d >= .06f) {
            s.heading[0] = (p[0] - s.anchor[0]) / d;
            s.heading[1] = (p[1] - s.anchor[1]) / d;
        }
    }
    copy3(s.anchor, p);
    s.have_anchor = true;
    if (s.count && dist3d(p, point(s, 0)) < .55f) return;
    if (s.count) s.head = (s.head + 1) % trail_capacity;
    copy3(s.trail[s.head], p);
    s.count = std::min(s.count + 1, trail_capacity);
}

inline void slot(const State& s, unsigned index, bool mirror, float out[3]) {
    const float back = index == 1 ? 2.2f : 2.9f;
    const float side = (index == 1 ? .8f : -.8f) * (mirror ? -1.f : 1.f);
    out[0] = s.anchor[0] - back * s.heading[0] + side * s.heading[1];
    out[1] = s.anchor[1] - back * s.heading[1] - side * s.heading[0];
    out[2] = s.anchor[2];
}

// Guard the player cylinder before the sweep. An ally already inside it may move away.
inline bool clear_player(const float from[3], const float to[3], const float player[3]) {
    if (std::fabs(from[2] - player[2]) > 1.5f && std::fabs(to[2] - player[2]) > 1.5f &&
        (from[2] - player[2]) * (to[2] - player[2]) > 0.f) return true;
    const float dx = to[0] - from[0], dy = to[1] - from[1];
    const float ll = dx * dx + dy * dy;
    if (ll < 1e-6f) return true;
    const float px = player[0] - from[0], py = player[1] - from[1];
    const float t = std::clamp((px * dx + py * dy) / ll, 0.f, 1.f);
    return t <= 0.f || len2(px - t * dx, py - t * dy) >= lane_clearance_m;
}

inline kja_follow::Out step(State& s, const kja_follow::In& in, unsigned index, bool in_door, const Config& cfg) {
    using namespace kja_follow;
    Out o;
    o.src = SOURCE_K2;
    o.index = uint8_t(index);
    o.mirror = (in.k2_bits & PARTY_MIRROR) != 0;
    o.desired_yaw = in.ally_yaw;
    o.dist_leader_m = dist2d(in.ally_pos, in.leader_pos);
    copy3(o.target, in.ally_pos);
    if (in.solo || in.leader_k2_owned) {
        s = {};
        o.branch = in.solo ? BRANCH_SOLO : BRANCH_STOP;
        return o;
    }
    if (!s.valid) o.reset = RESET_INIT;
    else if (in.area_id != s.area) o.reset = RESET_AREA;
    else if (in.leader_id != s.leader) o.reset = RESET_LEADER;
    else if (in.now_ms < s.last_ms || in.now_ms - s.last_ms > 500) o.reset = RESET_INIT;
    else if (in.leader_ground && s.have_anchor && dist3d(in.leader_pos, s.anchor) > 24.f) o.reset = RESET_TELEPORT;
    if (o.reset != RESET_NONE) s = {};
    s.valid = true;
    s.area = in.area_id;
    s.leader = in.leader_id;
    s.last_ms = in.now_ms;
    observe(s, in);
    if (!s.have_anchor) { o.branch = BRANCH_AIR; return o; }

    slot(s, index, o.mirror, o.slot);
    copy3(o.target, o.slot);
    o.want_m = dist2d(s.anchor, o.slot);
    o.dist_slot_m = dist2d(in.ally_pos, o.slot);
    o.trail_points = uint16_t(s.count);
    const float leader_speed = len2(in.leader_vel[0], in.leader_vel[1]);
    o.leader_moving = in.leader_ground && leader_speed > .30f;
    const bool different_floor = std::fabs(in.ally_pos[2] - s.anchor[2]) > vertical_gap_m;
    const float grounded_gap = dist2d(in.ally_pos, s.anchor);
    const bool clear_door = in_door;
    if (!s.moving)
        s.moving = grounded_gap > cfg.start_m || different_floor || clear_door;
    else if (!different_floor && !clear_door)
        s.moving = grounded_gap > cfg.close_stop_m &&
            (o.dist_slot_m > cfg.slot_stop_m || o.leader_moving);

    if (!s.moving) {
        s.running = false;
        return o;
    }
    const float walk = std::clamp(in.walk_rate_mps > .1f ? in.walk_rate_mps : 1.7f, 1.f, 2.f);
    const float run = in.run_rate_mps > .1f ? in.run_rate_mps : 5.4f;
    const float pace = o.leader_moving ? leader_speed : walk;
    const bool catch_up = grounded_gap >= cfg.catch_m || different_floor;
    float desired = pace + std::clamp((grounded_gap - o.want_m) * 1.5f, 0.f, cfg.catch_gain_mps);
    if (catch_up) desired = std::max(run, pace + cfg.catch_gain_mps);
    if (!o.leader_moving && !catch_up) desired = std::min(desired, 2.f);
    if (!o.leader_moving && !clear_door && !different_floor && o.dist_slot_m < 1.1f)
        desired = std::min(desired, std::max(.65f, o.dist_slot_m * 2.f));
    s.running = catch_up || (s.running ? desired >= 1.7f : desired > 2.05f);
    o.moving = true;
    o.run = s.running;
    o.speed_mps = std::min(desired, cfg.max_mps);
    o.run_cap_mps = std::max(run, o.speed_mps);
    o.branch = o.leader_moving ? BRANCH_TRAIL : BRANCH_IDLE;
    return o;
}

// Record displacement, including when the navigator reports success but the body never moves.
inline bool no_progress(State& s, const kja_follow::In& in, bool watching, uint32_t stall_ms) {
    if (!watching || !s.progress_ms || in.now_ms < s.progress_ms || dist3d(s.progress, in.ally_pos) >= .35f) {
        copy3(s.progress, in.ally_pos);
        s.progress_ms = in.now_ms;
        return false;
    }
    return in.now_ms - s.progress_ms >= stall_ms;
}
} // namespace kja_compfollow
