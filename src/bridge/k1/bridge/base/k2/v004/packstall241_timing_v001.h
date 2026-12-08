#pragma once
#include <cstdint>

namespace packstall241 {

enum Phase : unsigned {
    diagnostic,
    frame_start,
    input,
    player,
    world,
    combat,
    pose,
    droid_sound,
    bridge_sound,
    actions,
    enemy,
    combat_stream,
    presentation,
    hud,
    mdjet_pack,
    companion,
    hunter_pack,
    classic_pack,
    effects,
    publish,
    hunter_av,
    telemetry,
    frame_tail,
    native_gap,
    pre_render,
    pre_cull,
    native_droid_disarm,
    phase_count
};

inline const char* name(Phase p) {
    static constexpr const char* names[] = {"diagnostic",   "frame_start", "input",
                                            "player",       "world",       "combat",
                                            "pose",         "droid_sound", "bridge_sound",
                                            "actions",      "enemy",       "combat_stream",
                                            "presentation", "hud",         "mdjet_pack",
                                            "companion",    "hunter_pack", "classic_pack",
                                            "effects",      "publish",     "hunter_av",
                                            "telemetry",    "frame_tail",  "native_gap",
                                            "pre_render",   "pre_cull",    "native_droid_disarm"};
    static_assert(sizeof(names) / sizeof(*names) == phase_count, "phase labels");
    return p < phase_count ? names[p] : "none";
}

struct Interval {
    Phase phase = phase_count;
    Phase prior = phase_count;
    uint64_t begin = 0, end = 0;
    uint64_t ticks() const { return end - begin; }
};

struct Cycle {
    unsigned frame = 0;
    uint64_t begin = 0, since = 0, threshold = 0;
    Phase phase = phase_count, last = phase_count;
    Interval crossing{}, longest{};
    uint64_t totals[phase_count]{};

    void start(unsigned id, uint64_t now, uint64_t slowTicks) {
        *this = {};
        frame = id;
        begin = since = now;
        phase = diagnostic;
        threshold = slowTicks;
    }
    void enter(Phase next, uint64_t now) {
        if (!begin || now < since || phase == phase_count) return;
        const Interval interval{phase, last, since, now};
        totals[phase] += interval.ticks();
        if (longest.phase == phase_count || interval.ticks() > longest.ticks()) longest = interval;
        if (crossing.phase == phase_count && now - begin >= threshold) crossing = interval;
        last = phase;
        phase = next;
        since = now;
    }
};

enum Detail : unsigned { pack_probe, pack_bind, pack_release, pack_place, hunter_sound, detail_count };
struct Work {
    uint64_t ticks = 0, max = 0;
    unsigned calls = 0;
    void add(uint64_t start, uint64_t end) {
        const auto duration = end - start;
        ticks += duration;
        if (duration > max) max = duration;
        ++calls;
    }
};

struct PackCounters {
    uint64_t modelProbes = 0, kept = 0, attached = 0, disposed = 0, forgotten = 0;
    uint64_t held = 0, parked = 0, bodyChanges = 0, invalidLinks = 0, refused = 0;
};

} // namespace packstall241
