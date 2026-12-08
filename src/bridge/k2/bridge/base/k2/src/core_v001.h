#pragma once
#include "../../protocol/kja_protocol.h"
#include <windows.h>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>

namespace kja {
static_assert(sizeof(kja_ja_block) == 312 && sizeof(kja_k2_block) == 2456 && sizeof(kja_shared) == 2832, "v1 ABI");
static_assert(offsetof(kja_shared, ja) == 64 && offsetof(kja_shared, k2) == 376, "v1 offsets");
static_assert(offsetof(kja_k2_block, command_text) == 144, "command ABI");
inline uint64_t now() {
    LARGE_INTEGER n;
    QueryPerformanceCounter(&n);
    return n.QuadPart;
}
inline uint64_t frequency() {
    LARGE_INTEGER n;
    QueryPerformanceFrequency(&n);
    return n.QuadPart;
}
inline double age_ms(uint64_t stamp, uint64_t clock, uint64_t freq) {
    // That is fresh (age 0), not stale; only >1 s ahead is bogus.
    if (stamp && freq && clock < stamp) return stamp - clock < freq ? 0.0 : std::numeric_limits<double>::infinity();
    return stamp && clock >= stamp && freq ? 1000.0 * double(clock - stamp) / double(freq)
                                           : std::numeric_limits<double>::infinity();
}
inline bool header(const kja_shared& s) {
    return s.magic == KJA_MAGIC && s.version == KJA_VERSION && s.total_size == sizeof(s) &&
           std::isfinite(s.units_per_metre) && s.units_per_metre > 0 && std::isfinite(s.feet_offset_units);
}
// Windows shared-memory ABI: aligned 32-bit seq, volatile byte copies, full interlocked barriers. Only the owning
// process writes its block. Bounded reads never stall the game thread.
template <class T> bool read(const T& src, T& dst) {
    for (int tries = 0; tries < 8; ++tries) {
        uint32_t a = src.seq;
        MemoryBarrier();
        if (a & 1) continue;
        auto s = reinterpret_cast<const volatile unsigned char*>(&src);
        auto d = reinterpret_cast<unsigned char*>(&dst);
        for (size_t i = 0; i < sizeof(T); ++i) d[i] = s[i];
        MemoryBarrier();
        if (a == src.seq && !(a & 1)) return true;
    }
    return false;
}
template <class T> void write(T& dst, const T& src) {
    auto seq = reinterpret_cast<volatile LONG*>(&dst.seq);
    // A previous owning process may have died midway through its write.
    LONG even = static_cast<LONG>(dst.seq & ~1u);
    InterlockedExchange(seq, static_cast<LONG>(static_cast<uint32_t>(even) + 1u));
    auto d = reinterpret_cast<volatile unsigned char*>(&dst);
    auto s = reinterpret_cast<const unsigned char*>(&src);
    for (size_t i = 4; i < sizeof(T); ++i) d[i] = s[i];
    MemoryBarrier();
    InterlockedExchange(seq, static_cast<LONG>(static_cast<uint32_t>(even) + 2u));
}
inline bool finite(kja_vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
inline float dot(kja_vec3 a, kja_vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline bool valid_pose(const kja_ja_block& j) {
    if (!finite(j.feet_k2) || !finite(j.velocity_k2) || !finite(j.cam_pos_k2) || !finite(j.cam_forward) ||
        !finite(j.cam_left) || !finite(j.cam_up) || !std::isfinite(j.body_yaw_k2))
        return false;
    if (!(j.fov_x_deg > 1 && j.fov_x_deg < 179 && j.fov_y_deg > 1 && j.fov_y_deg < 179)) return false;
    return std::fabs(dot(j.cam_forward, j.cam_forward) - 1) < .05f && std::fabs(dot(j.cam_up, j.cam_up) - 1) < .05f &&
           std::fabs(dot(j.cam_left, j.cam_left) - 1) < .05f && std::fabs(dot(j.cam_forward, j.cam_up)) < .05f &&
           std::fabs(dot(j.cam_forward, j.cam_left)) < .05f && std::fabs(dot(j.cam_left, j.cam_up)) < .05f;
}
enum class Anim { idle, walk, run, air, land };
struct Pose {
    kja_vec3 feet{}, orientation{}, camera{};
    float rotation_w{}, rotation_z{};
    bool visible{};
    Anim anim{};
};
struct Controller {
    bool requested = false, active = false, waiting = false, was_air = false;
    uint32_t command_seq = 0;
    Anim locomotion = Anim::idle;
    uint64_t land_until = 0;
    kja_ja_block last_good{};
    uint64_t last_good_at = 0;
    void enable(kja_k2_block& out, kja_vec3 feet, float yaw) {
        requested = true;
        active = false;
        waiting = true;
        out.command = KJA_CMD_TELEPORT;
        out.command_pos_k2 = feet;
        out.command_yaw_k2 = yaw;
        if (++command_seq == 0) ++command_seq;
        out.command_seq = command_seq;
    }
    void off() {
        requested = active = waiting = was_air = false;
        locomotion = Anim::idle;
        land_until = 0;
        last_good_at = 0;
    }
    bool tick(bool valid_header, bool qualified, bool gui, bool foreground, const kja_ja_block* j, uint64_t clock,
              uint64_t freq, Pose& pose) {
        active = false;
        if (j && age_ms(j->qpc, clock, freq) <= KJA_STALE_MS && (j->flags & KJA_JA_RUNNING) &&
            !(j->flags & KJA_JA_DEAD)) {
            if (valid_pose(*j)) {
                last_good = *j;
                last_good_at = clock;
            } else if (last_good_at && age_ms(last_good_at, clock, freq) <= 100.0)
                j = &last_good;
        }
        if (!requested || !valid_header || !qualified || gui || !foreground || !j ||
            age_ms(j->qpc, clock, freq) > KJA_STALE_MS || !(j->flags & KJA_JA_RUNNING) || (j->flags & KJA_JA_DEAD) ||
            !valid_pose(*j)) {
            was_air = false;
            return false;
        }
        if (waiting) {
            if (j->ack_command_seq != command_seq) return false;
            waiting = false;
        }
        // KJA_JA_PAUSED is intentionally not a hard gate: JA needs PASSTHROUGH to leave its off/GUI pause.
        pose.feet = j->feet_k2; // Already metres. No JA scaling or feet offset on this side.
        pose.orientation = {std::cos(j->body_yaw_k2), std::sin(j->body_yaw_k2), 0};
        pose.rotation_w = std::cos(j->body_yaw_k2 * .5f);
        pose.rotation_z = std::sin(j->body_yaw_k2 * .5f);
        pose.camera = j->cam_pos_k2;
        pose.visible = (j->flags & KJA_JA_THIRD_PERSON) != 0;
        bool air = (j->flags & KJA_JA_IN_AIR) != 0;
        float speed = std::hypot(j->velocity_k2.x, j->velocity_k2.y);
        if (locomotion == Anim::run) {
            if (speed < 2.6f) locomotion = Anim::walk;
        } else if (speed > 3.0f)
            locomotion = Anim::run;
        else if (locomotion == Anim::walk) {
            if (speed < .08f) locomotion = Anim::idle;
        } else if (speed > .15f)
            locomotion = Anim::walk;
        if (was_air && !air) land_until = clock + freq / 5;
        pose.anim = air ? Anim::air : (clock < land_until ? Anim::land : locomotion);
        was_air = air;
        active = true;
        return true;
    }
};
}
