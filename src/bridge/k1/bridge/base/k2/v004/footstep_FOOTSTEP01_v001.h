#pragma once
// Pure policy, no Windows or native calls; the native adapter is footstep_native_FOOTSTEP01_v001.h, the transport the
// protocol header.
//
// One Track per pose slot. Every K2 frame the slot's counter word (JA foot contacts) is compared with the last one
// seen.
//  - a new body identity (object id, entity generation, ownership epoch, client creature id), a missing tag, a stale or
//    not-owned block, or no resolved body = LATCH: take the count, play nothing (never a burst after a gap).
//  - d = new events; K2-state gates (pause, menus, dialogue/cutscene, script hold, JA/K2 death, stun, knockdown,
//    hand-back) consume them silently, so nothing is queued while a gate is closed.
//  - d > resync_over = resync silently (hitch, map load, DLL reload).
//  - a body whose K2 client animation is a K2 locomotion ID (its own snd_footstep events fire) or which plays a native
//    ENEMY01 clip consumes them as skipped_native (no double steps with DROIDSND01's animator feed or LOCO01 K2 mode).
//  - steps need a moving body (speed >= min_mps now or within moving_hold_ms) that is not airborne for >= air_ms;
//    landings pass while standing (a vertical jump lands with zero speed) and are never dropped as airborne.
//  - at most max_burst PlayFootstep calls per slot per frame (no stacking).
#include <cstdint>
#include <cmath>
#include "../../protocol/kja_footstep_FOOTSTEP01_v001.h"

namespace kja_footstep_policy {
using kja_footstep::Word;

struct Config {
    bool enabled = true;      // [kja] footstep01 (0 = inert: no mapping view, no native call)
    bool npc = true;          // [kja] footstep01_npc (0 = player slot only)
    bool native_skip = true;  // [kja] footstep01_native_skip (0 = play even over a K2 locomotion animation; diagnostic)
    int max_burst = 2;        // [kja] footstep01_max_burst (1..4)
    uint32_t resync_over = 8; // a jump larger than this is a resync, never played
    float min_mps = 0.30f;    // [kja] footstep01_min_cms / 100: slower than this = standing
    uint32_t moving_hold_ms = 250; // the last step of a walk still plays after the body stopped
    uint32_t air_ms = 120;         // airborne this long = in the air (stairs and ledge flicker do not count)
    uint32_t stale_ms = 250;
};

// K2-state gate reasons (bitmask). Any bit set = the events of this frame are consumed silently.
enum Gate : uint32_t {
    G_NONE = 0,
    G_PAUSED = 1u << 0,
    G_MENU = 1u << 1,
    G_SCENE = 1u << 2,
    G_SCRIPT = 1u << 3,
    G_JA_DEAD = 1u << 4,
    G_K2_DEAD = 1u << 5,
    G_STUN = 1u << 6,
    G_KNOCKDOWN = 1u << 7,
    G_HANDBACK = 1u << 8,
    G_PEER = 1u << 9,
    G_DEBILITATED = 1u << 10,
    G_COUNT = 11
};
inline const char* gate_name(int bit) {
    static const char* n[G_COUNT] = {"paused", "menu",      "scene",    "script", "ja_dead",    "k2_dead",
                                     "stun",   "knockdown", "handback", "peer",   "debilitated"};
    return bit >= 0 && bit < int(G_COUNT) ? n[bit] : "?";
}
inline int first_gate(uint32_t g) {
    for (int b = 0; b < int(G_COUNT); ++b)
        if (g & (1u << b)) return b;
    return -1;
}

// K2 client animation IDs of the locomotion family (UpdateRollingSound switch, DROIDSND01 native_mode): walk 0x2712,
// 0x2713.
// 0x276D, 0x2795; run 0x2714, 0x276E. While one of these plays, K2's own snd_footstep events fire on the body.
inline bool k2_locomotion(uint16_t anim) {
    return anim == 0x2712 || anim == 0x2713 || anim == 0x2714 || anim == 0x276D || anim == 0x276E || anim == 0x2795;
}

struct Key { // body = client creature object id (+0x4), ptr = client creature pointer (x86): an area reload re-keys too
    uint32_t object_id = 0, generation = 0, epoch = 0, body = 0, ptr = 0;
    bool operator==(const Key& o) const {
        return object_id == o.object_id && generation == o.generation && epoch == o.epoch && body == o.body &&
               ptr == o.ptr;
    }
    bool operator!=(const Key& o) const { return !(*this == o); }
};

struct Frame {
    bool present = false; // block header read (seqlock) and the mapping header valid
    bool owned = false;
    bool fresh = false; // qpc age <= stale_ms
    uint32_t word = 0;  // reserved[0]
    Key key;
    bool body = false;        // the bridge resolved the client creature for this slot (and it is a JA-driven Live body)
    uint32_t gate = G_NONE;   // K2-state gates
    bool native_loco = false; // K2 locomotion animation on the body, or a native ENEMY01 clip
    bool airborne = false;
    float speed_mps = 0.f;
    uint64_t now_ms = 0;
};

enum class Why {
    none,
    off,
    absent,
    not_owned,
    stale,
    untagged,
    no_body,
    arm,
    rearm,
    idle,
    gated,
    resync,
    native,
    play,
    still_air
};

struct Counters {
    uint32_t events = 0, played = 0, lands = 0, skipped_native = 0, gated = 0, still = 0, air = 0, burst = 0,
             resync = 0, faults = 0;
    uint32_t gate_bits[G_COUNT] = {};
};

struct Track {
    bool armed = false;
    Key key;
    uint16_t last = 0;
    uint8_t last_lands = 0;
    uint64_t moving_until = 0, air_since = 0;
    bool air = false, prev_moving = false;
    uint32_t last_kind = kja_footstep::K_NONE;
    Counters c;
};

// disarmed: the previous body's summary is in prev/prev_key (a re-key reports the old body before arming the new one).
struct Out {
    int play = 0;
    int lands = 0;
    Why why = Why::none;
    bool disarmed = false;
    bool armed_now = false;
    Counters prev;
    Key prev_key;
};

inline void disarm(Track& t) {
    t.armed = false;
    t.air = false;
    t.prev_moving = false;
    t.moving_until = 0;
}

inline Out step(Track& t, const Frame& f, const Config& cfg) {
    Out o;
    const Word w = kja_footstep::decode(f.word);
    auto drop = [&](Why why) {
        if (t.armed) {
            o.prev = t.c;
            o.prev_key = t.key;
            disarm(t);
            o.disarmed = true;
        }
        o.why = why;
        return o;
    };
    if (!cfg.enabled) return drop(Why::off);
    if (!f.present) return drop(Why::absent);
    if (!f.owned) return drop(Why::not_owned);
    if (!f.fresh) return drop(Why::stale);
    if (!w.tagged) return drop(Why::untagged);
    if (!f.body) return drop(Why::no_body);
    if (!t.armed || t.key != f.key) { // latch: a new body never replays counts from before it was armed
        const bool rearm = t.armed;
        if (rearm) {
            o.prev = t.c;
            o.prev_key = t.key;
            o.disarmed = true;
        }
        t.c = Counters{};
        t.armed = true;
        t.key = f.key;
        t.last = w.count;
        t.last_lands = w.lands;
        t.last_kind = w.kind;
        t.air = f.airborne;
        t.air_since = f.now_ms;
        t.prev_moving = f.speed_mps >= cfg.min_mps;
        t.moving_until = t.prev_moving ? f.now_ms + cfg.moving_hold_ms : 0;
        o.armed_now = true;
        o.why = rearm ? Why::rearm : Why::arm;
        return o;
    }
    // Movement memory, updated every frame (also while gated) from this frame's JA state. A body that was moving on the
    // previous K2 frame still owns the contacts that arrived since (a low K2 frame rate or a hitch must not drop the
    // last step of a walk); after that the moving_hold_ms window decides.
    const bool moving_now = std::isfinite(f.speed_mps) && f.speed_mps >= cfg.min_mps;
    const bool moving_prev = t.prev_moving;
    t.prev_moving = moving_now;
    if (moving_now) t.moving_until = f.now_ms + cfg.moving_hold_ms;
    if (f.airborne) {
        if (!t.air) {
            t.air = true;
            t.air_since = f.now_ms;
        }
    } else
        t.air = false;
    const uint32_t d = uint32_t(uint16_t(w.count - t.last));
    uint32_t dl = uint32_t((w.lands - t.last_lands) & 0xFu);
    t.last = w.count;
    t.last_lands = w.lands;
    t.last_kind = w.kind;
    if (d == 0) {
        o.why = Why::idle;
        return o;
    }
    if (d > cfg.resync_over) {
        ++t.c.resync;
        o.why = Why::resync;
        return o;
    }
    t.c.events += d;
    if (dl > d) dl = d;
    if (f.gate) {
        t.c.gated += d;
        for (int b = 0; b < int(G_COUNT); ++b)
            if (f.gate & (1u << b)) ++t.c.gate_bits[b];
        o.why = Why::gated;
        return o;
    }
    if (f.native_loco && cfg.native_skip) {
        t.c.skipped_native += d;
        o.why = Why::native;
        return o;
    }
    uint32_t steps = d - dl;
    const bool moving = moving_now || moving_prev || f.now_ms < t.moving_until;
    const bool in_air = t.air && f.now_ms - t.air_since >= cfg.air_ms;
    if (steps && in_air) {
        t.c.air += steps;
        steps = 0;
    } else if (steps && !moving) {
        t.c.still += steps;
        steps = 0;
    }
    const uint32_t want = steps + dl;
    const uint32_t cap = uint32_t(cfg.max_burst < 1 ? 1 : cfg.max_burst);
    const uint32_t play = want < cap ? want : cap;
    t.c.burst += want - play;
    const uint32_t lands_played = dl < play ? dl : play;
    o.play = int(play);
    o.lands = int(lands_played);
    o.why = play ? Why::play : Why::still_air;
    return o;
}

// The adapter calls this after PlayFootstep returned (or faulted) for each requested play.
inline void played(Track& t, bool land, bool faulted) {
    if (faulted) {
        ++t.c.faults;
        return;
    }
    ++t.c.played;
    if (land) ++t.c.lands;
}
// K2 body checks the adapter makes only when a play is due (dead / debilitated natives): consume as gated.
inline void gated_late(Track& t, uint32_t bits, int n) {
    if (n <= 0) return;
    t.c.gated += uint32_t(n);
    for (int b = 0; b < int(G_COUNT); ++b)
        if (bits & (1u << b)) ++t.c.gate_bits[b];
}

inline const char* why_name(Why w) {
    switch (w) {
        case Why::off: return "off";
        case Why::absent: return "absent";
        case Why::not_owned: return "not_owned";
        case Why::stale: return "stale";
        case Why::untagged: return "untagged";
        case Why::no_body: return "no_body";
        case Why::arm: return "arm";
        case Why::rearm: return "rearm";
        case Why::idle: return "idle";
        case Why::gated: return "gated";
        case Why::resync: return "resync";
        case Why::native: return "native";
        case Why::play: return "play";
        case Why::still_air: return "still_air";
        default: return "none";
    }
}
} // namespace kja_footstep_policy
