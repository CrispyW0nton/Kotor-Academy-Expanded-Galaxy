#pragma once
#include <cmath>
#include <cstdint>

namespace hk147 {
constexpr unsigned flame_ready = 4u; // Only Calo feature, existing ready 1/2
constexpr unsigned rocket_ready = 2u;
constexpr unsigned bolt_ready = 1u << 27; // The HK utility's wrist blaster (333) has a use and its rearm passed
constexpr float bolt_min_m = 2.8f, bolt_max_m = 8.5f;
constexpr int bolt_rearm_ms = 6000;
constexpr int settle_ms = 220;
constexpr int leg_ms = 1150;
constexpr int check_ms = 350;
constexpr int retry_ms = 2300;
constexpr int tell_marker_ms = 400;
constexpr int wrist_recovery_ms = 500;
constexpr int flame_in_ms = 333;
constexpr int flame_loop_ms = 500;
constexpr int flame_out_ms = 400;
constexpr int flame_offer_ms = 1450;
constexpr int flame_retry_ms = 2600;
constexpr float rifle_max_m = 14.f;

enum class Move { hold, approach, sidestep, gun, flame, rocket };
inline const char* name(Move move) {
    switch (move) {
        case Move::approach: return "approach";
        case Move::sidestep: return "sidestep";
        case Move::gun: return "gun";
        case Move::flame: return "flame";
        case Move::rocket: return "rocket";
        default: return "hold";
    }
}

inline bool flame_range(float distance) {
    return distance >= 2.f && distance <= 3.f;
}
inline bool rocket_range(float distance) {
    return distance >= 8.f && distance <= 12.f;
}

struct Input {
    bool grounded = false, visible = false, aimed = false, settled = false;
    bool flame = false, rocket = false;
    float range = 0.f;
};

inline Move choose(const Input& in) {
    if (!in.grounded || !std::isfinite(in.range)) return Move::hold;
    if (!in.visible) return Move::sidestep;
    if (in.range > rifle_max_m || (in.flame && in.range > 3.f && in.range <= 5.f)) return Move::approach;
    if (in.aimed && in.settled) {
        if (in.flame && flame_range(in.range)) return Move::flame;
        if (in.rocket && rocket_range(in.range)) return Move::rocket;
    }
    return Move::gun;
}

struct Lane {
    int attempts = 0, retry_at = 0, started = 0, check_at = 0;
    float target_x = 0.f, target_y = 0.f, remaining = 0.f;
    bool visible = false;
    void observe(int now, float x, float y, bool clear) {
        const float dx = x - target_x, dy = y - target_y;
        if (clear != visible || dx * dx + dy * dy >= .36f || (attempts >= 2 && retry_at && now >= retry_at)) {
            target_x = x;
            target_y = y;
            visible = clear;
            attempts = retry_at = 0;
        }
    }
    bool offer(int now) {
        if (attempts >= 2 || now < retry_at) return false;
        ++attempts;
        return true;
    }
    void start(int now, float distance) {
        started = now;
        check_at = now + check_ms;
        remaining = distance;
    }
    void failed(int now) { retry_at = now + (attempts >= 2 ? retry_ms : check_ms); }
    bool stalled(int now, float distance) {
        if (now - started >= leg_ms) return true;
        if (now < check_at) return false;
        if (remaining - distance < .10f) return true;
        check_at = now + check_ms;
        remaining = distance;
        return false;
    }
};

struct FlameOffer {
    int started = -1, retry_at = 0;
    bool update(int now, bool eligible) {
        if (!eligible) {
            if (started >= 0) retry_at = now + flame_retry_ms;
            started = -1;
            return false;
        }
        if (now < retry_at) return false;
        if (started < 0) started = now;
        if (now - started < flame_offer_ms) return true;
        started = -1;
        retry_at = now + flame_retry_ms;
        return false;
    }
};
}
