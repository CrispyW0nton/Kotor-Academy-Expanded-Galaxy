#pragma once
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <cstring>
// Original feature policy. No engine/Win32 calls. Native harness includes this file unchanged.
namespace kja_mdui13s1 {
inline float unit(float x) {
    return std::isfinite(x) ? (std::max)(0.f, (std::min)(1.f, x)) : 0.f;
}
inline int percent(int x) {
    return (std::max)(0, (std::min)(100, x));
}
struct Gains {
    float effects = 0, voice = 0, music = 0;
};
inline Gains gains(int master, int effects, int voice, int music, bool live) {
    const float m = live ? percent(master) * .01f : 0.f;
    return {m * percent(effects) * .01f, m * percent(voice) * .01f, m * percent(music) * .01f};
}
inline void radial(int x, int y, int dead, float& ox, float& oy) {
    const float fx = float(x) / 32768.f, fy = float(y) / 32768.f;
    const float len = std::sqrt(fx * fx + fy * fy), d = float(dead) / 32768.f;
    ox = oy = 0;
    if (len <= d || !std::isfinite(len)) return;
    const float r = unit((len - d) / (1.f - d));
    ox = fx / len * r;
    oy = fy / len * r;
}
// Quake CmdScale uses the largest axis to determine speed. Map the radial magnitude to that axis so a full diagonal
// stick has the same speed as a full cardinal stick, with no boost.
inline void command_axes(float x, float y, int& forward, int& right) {
    forward = right = 0;
    if (!std::isfinite(x) || !std::isfinite(y)) return;
    const float largest = (std::max)(std::fabs(x), std::fabs(y));
    if (largest <= 0) return;
    const float magnitude = unit(std::sqrt(x * x + y * y));
    right = int(std::lround(x / largest * magnitude * 127.f));
    forward = int(std::lround(y / largest * magnitude * 127.f));
}
constexpr unsigned PadLB = 0x100, PadRB = 0x200, PadY = 0x8000, PadBack = 0x20, PadStart = 0x10;
// The rest of an Xbox pad. Held buttons are published as one mask; the native side maps them onto the player's own key
// bindings. Back / Start stay with the mode-switch chord.
constexpr unsigned PadUp = 0x1, PadDown = 0x2, PadLeft = 0x4, PadRight = 0x8, PadL3 = 0x40, PadR3 = 0x80, PadA = 0x1000,
                   PadB = 0x2000, PadX = 0x4000;
struct PadSample {
    bool connected = false;
    unsigned buttons = 0, rt = 0, lt = 0;
    int lx = 0, ly = 0, rx = 0, ry = 0;
};
struct PadResult {
    bool attack = false, cast = false, toggle = false, guard = false;
    int wheel = 0;
    float x = 0, y = 0, lookx = 0, looky = 0;
    unsigned held = 0;
};
struct Pad {
    bool seen = false, prior_allow = false, prior_world = false, left_ready = false, right_ready = false,
         trigger_ready = false, guard_ready = false;
    unsigned prior_buttons = 0, blocked = 0;
    bool chord_armed = false;
    uint64_t context = 0;
    uint32_t revision = 0, epoch = 0;
    PadResult step(const PadSample& s, bool allow, bool world, uint64_t identity, uint32_t equipment_revision = 0,
                   uint32_t host_epoch = 0) {
        PadResult o{};
        if (!s.connected) {
            *this = {};
            return o;
        }
        const bool entered = !seen || context != identity || revision != equipment_revision || epoch != host_epoch ||
                             allow != prior_allow || world != prior_world;
        if (entered) {
            blocked = s.buttons;
            left_ready = right_ready = trigger_ready = guard_ready = false;
            chord_armed = false;
        }
        blocked &= s.buttons;
        const unsigned edge = entered ? 0 : (s.buttons & ~prior_buttons & ~blocked);
        const bool chord = (s.buttons & (PadBack | PadStart)) == (PadBack | PadStart);
        // No hold-to-toggle/reconnect/foreground-edge activation. Release both chord buttons to arm.
        if (!(s.buttons & (PadBack | PadStart))) chord_armed = true;
        if (world && prior_world && chord && chord_armed) {
            o.toggle = true;
            chord_armed = false;
        }
        if (allow) {
            float x = 0, y = 0;
            radial(s.lx, s.ly, 7849, x, y);
            if (x == 0 && y == 0) left_ready = true;
            if (left_ready) {
                o.x = x;
                o.y = y;
            }
            radial(s.rx, s.ry, 8689, x, y);
            if (x == 0 && y == 0) right_ready = true;
            if (right_ready) {
                o.lookx = x;
                o.looky = y;
            }
            if (s.rt <= 30) trigger_ready = true;
            o.attack = trigger_ready && s.rt > 30;
            if (s.lt <= 30) guard_ready = true;
            o.guard = guard_ready && s.lt > 30;
            // LB = Force, D-pad left / right = Force power; everything held (minus what was down on entry) goes out as
            // a mask.
            o.cast = (edge & PadLB) != 0;
            o.wheel = ((edge & PadRight) ? 1 : 0) - ((edge & PadLeft) ? 1 : 0);
            o.held = s.buttons & ~blocked & ~(PadBack | PadStart);
        }
        seen = true;
        context = identity;
        revision = equipment_revision;
        epoch = host_epoch;
        prior_allow = allow;
        prior_world = world;
        prior_buttons = s.buttons;
        return o;
    }
};
struct EmoteGuard {
    bool live = false, third = false, combat = false, busy = false, input = false, ground = false, healthy = false;
};
inline bool emote_allowed(const EmoteGuard& x) {
    return x.live && x.third && !x.combat && !x.busy && !x.input && x.ground && x.healthy;
}
struct Emote {
    const char* id;
    const char* title;
    uint32_t state;
};
// Retail ActionPlayAnimation cases 104/105/106 -> these states; no NWScript bytecode is emitted.
inline constexpr Emote emotes[] = {{"salute", "Salute", 0x2732}, {"bow", "Bow", 0x2733}, {"greet", "Greeting", 0x272d}};
#pragma pack(push, 4)
struct PadPacket {
    uint32_t seq = 0, magic = 0x3155494d, version = 1, bytes = sizeof(PadPacket);
    uint64_t qpc = 0;
    uint32_t frame = 0, actor = 0, revision = 0, epoch = 0, enabled = 0;
    int32_t forward = 0, right = 0;
};
#pragma pack(pop)
static_assert(sizeof(PadPacket) == 52, "MDUI13S1 packet ABI");
inline bool valid_pad(const PadPacket& p, uint64_t now, uint64_t hz, uint32_t frame, uint32_t actor, uint32_t revision,
                      uint32_t epoch) {
    return p.magic == 0x3155494d && p.version == 1 && p.bytes == sizeof(p) && p.enabled == 1 && p.qpc && hz &&
           now >= p.qpc && now - p.qpc <= hz * 150 / 1000 && uint32_t(frame - p.frame) <= 2 && p.actor == actor &&
           p.revision == revision && p.epoch == epoch && p.forward >= -127 && p.forward <= 127 && p.right >= -127 &&
           p.right <= 127;
}
}
