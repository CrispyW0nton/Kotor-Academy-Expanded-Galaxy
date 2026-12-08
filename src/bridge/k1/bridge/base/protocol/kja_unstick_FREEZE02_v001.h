// 2.0-only.
//  conversation with Kreia ... switch between kotor mode and JKA mode with f10 to get unstuck."
//  jump; every one starts at a K2-produced hand-back pose; JA's own recovery is switched off for the session by the VERT02
//  safe() latch; the INT04 watchdog never fired).
//
//  A NEW mapping between the K2 bridge and the JA game DLL. No existing protocol block, reserved word or ABI is touched; an
//  old peer never opens this name, so every FREEZE02 behaviour stays off unless both sides are new AND the bridge INI turns it
//  on ([kja] freeze02=1). Single writer per block (seqlock: odd = writing).
//    K2 -> JA (Request): configuration (enabled, JA grace self-check, grace window, nudge radius, hull logging) and nudge
//                        requests (sequence, why, force, minimum distance, the last interaction target to move away from).
//    JA -> K2 (Status):  the last request JA handled and its result (moved / clear / failed / expired), counters, hull bits.
//  Also here: the pure, bounded "nearest free, grounded, mobile spot" search (kja_unstick::search) used by the JA game DLL
//  and driven offline against a synthetic box world by k2/v004/tests_FREEZE02_v001.cpp.
//  Units: the wire carries K2 metres (avoid point) and centimetres (distances); the search works in JA units.
#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace kja_freeze02_wire {
constexpr uint32_t magic = 0x325A5246u, version = 1u; // "FRZ2"
constexpr const char* mapping_name = "Local\\EGTEST01_v002.KotorJABridge.unstick.FREEZE02.v1";
constexpr uint32_t stale_ms = 1000;
enum : uint32_t { cfg_enabled = 1u, cfg_grace = 2u, cfg_hull_log = 4u };
enum class Why : uint32_t { none, watchdog, f10, cycle, handback, grace };
enum class Result : uint32_t { none, moved, clear, failed, expired };
inline const char* why_name(Why w) {
    switch (w) {
        case Why::watchdog: return "watchdog";
        case Why::f10: return "f10";
        case Why::cycle: return "cycle";
        case Why::handback: return "handback";
        case Why::grace: return "grace";
        default: return "none";
    }
}
inline const char* result_name(Result r) {
    switch (r) {
        case Result::moved: return "moved";
        case Result::clear: return "clear";
        case Result::failed: return "failed";
        case Result::expired: return "expired";
        default: return "none";
    }
}
// hull bits (Status::hull, JA log): what JA saw at its last check
enum : uint32_t { hull_solid = 1u, hull_grounded = 2u, hull_wedged = 4u, hull_door = 8u };
struct Request {
    volatile uint32_t seq = 0;
    uint32_t frame = 0;
    uint64_t qpc = 0;
    uint32_t flags = 0;      // cfg_*
    uint32_t grace_ms = 0;   // JA self-check window after each K2->JA hand-back
    uint32_t radius_cm = 0;  // largest nudge
    uint32_t min_cm = 0;     // smallest move of a forced nudge (this request)
    uint32_t max_nudges = 0; // per hand-back (JA's own grace nudges)
    uint32_t nudge_seq = 0;  // +1 per bridge request; JA acknowledges it in Status::ack_seq
    Why why = Why::none;
    uint32_t force = 0;
    float avoid[3]{};
    uint32_t have_avoid = 0; // K2 metres: the last interaction target (move away from it)
    uint32_t reserved[4]{};
};
struct Status {
    volatile uint32_t seq = 0;
    uint32_t frame = 0;
    uint64_t qpc = 0;
    uint32_t ack_seq = 0;
    Result result = Result::none;
    uint32_t nudges = 0, failures = 0, handbacks = 0, checks = 0;
    float moved_m = 0;
    float feet[3]{};
    int32_t ground = -1, touch = -1;
    uint32_t hull = 0;
    uint32_t reserved[3]{};
};
struct Shared {
    uint32_t magic = 0, version = 0, size = 0, reserved = 0;
    Request k2;
    Status ja;
};
static_assert(sizeof(Request) == 80 && sizeof(Status) == 80 && sizeof(Shared) == 176, "FREEZE02 wire ABI");

template <class T> inline void put(T& dst, const T& src) {
    uint32_t s = dst.seq;
    if (s & 1u) ++s;
    dst.seq = s + 1u;
    std::atomic_thread_fence(std::memory_order_seq_cst);
    std::memcpy(reinterpret_cast<char*>(&dst) + 4, reinterpret_cast<const char*>(&src) + 4, sizeof(T) - 4);
    std::atomic_thread_fence(std::memory_order_seq_cst);
    dst.seq = s + 2u;
}
template <class T> inline bool get(const T& src, T& out) {
    for (int i = 0; i < 8; ++i) {
        const uint32_t a = src.seq;
        if (a & 1u) continue;
        std::atomic_thread_fence(std::memory_order_seq_cst);
        std::memcpy(reinterpret_cast<char*>(&out), reinterpret_cast<const char*>(&src), sizeof(T));
        std::atomic_thread_fence(std::memory_order_seq_cst);
        if (a == src.seq) return true;
    }
    return false;
}
// A suffix as the other mappings use it (KJA_TEST_SHM_SUFFIX: hidden-JA selftests); false = refuse a malformed suffix.
inline bool name(char (&out)[160], const char* suffix, unsigned n) {
    size_t k = 0;
    for (; mapping_name[k] && k + 1 < sizeof(out); ++k) out[k] = mapping_name[k];
    out[k] = 0;
    if (n >= 48) return false;
    for (unsigned i = 0; i < n; ++i) {
        const char c = suffix[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_')) return false;
    }
    if (n) {
        const size_t l = std::strlen(out);
        if (l + 1 + n >= sizeof(out)) return false;
        out[l] = '.';
        std::memcpy(out + l + 1, suffix, n);
        out[l + 1 + n] = 0;
    }
    return true;
}
}

// the nudge search (pure) ----
// From a hull origin (JA units, origin = hull centre line at the box's z origin), find the nearest spot where the
// player box
//  - is not solid,
//  - stands on walkable ground (normal z >= 0.7) found by a downward hull sweep of at most max_drop below the start
//    height, never more than max_drop below or max_up above the origin (no ledge drops, no climbs past one stair step).
//  - can move: at least min_open of 8 horizontal probe sweeps are free (a wedge has none or one).
//  - is reached without crossing a solid surface: the straight lines from the origin at knee and chest height are clear
//    ("never through walls"; a line that starts inside the brush the hull is wedged in may leave it).
//  - is at least min_radius away (a forced nudge must really move the body; 0 = settling in place is allowed).
// Rings 0..108 units (36 units = 1 m), 1/8/16 directions, lifts 1 (SP's one-unit clearance), 9 and max_up. Score =
// horizontal distance + door_penalty if the box overlaps a door brush (prefer away from door brushes) - avoid_weight *
// (direction. Away-from-the-interaction-target). The search stops once no farther ring can win, or at max_traces
// (bounded).
namespace kja_unstick {
struct V3 {
    float x, y, z;
};
struct Box {
    V3 mins, maxs;
}; // absolute AABB (a door brush)
struct Ground {
    bool hit = false;
    float normal_z = 0;
    V3 end{};
    int entity = -1;
};
struct Config {
    float min_radius = 0, max_radius = 54; // JA units (54 = 1.5 m)
    float max_up = 18, max_drop = 18;      // one stair step (Pmove STEPSIZE)
    float door_pad = 2, door_penalty = 16, avoid_weight = 4;
    float probe = 8;
    int min_open = 2;
    int max_traces = 2000;
};
struct Result {
    bool ok = false, in_door = false, budget = false;
    V3 at{};
    float distance = 0, score = 0;
    int ground = -1, open = 0, tried = 0, traces = 0;
};
constexpr float rings[] = {0, 2, 4, 8, 12, 16, 20, 24, 32, 40, 48, 56, 64, 72, 80, 96, 108};
inline int popcount8(int m) {
    int n = 0;
    for (int i = 0; i < 8; ++i) n += (m >> i) & 1;
    return n;
}
inline bool overlaps(const Box& b, const V3& p, const V3& mins, const V3& maxs, float pad) {
    return p.x + maxs.x + pad > b.mins.x && p.x + mins.x - pad < b.maxs.x && p.y + maxs.y + pad > b.mins.y &&
           p.y + mins.y - pad < b.maxs.y && p.z + maxs.z > b.mins.z && p.z + mins.z < b.maxs.z;
}
// World concept (JA: gi.trace with the player box / MASK_PLAYERSOLID; crossing uses world/brush solids only).
//   bool solid(V3 p) the player box at p starts solid
//   bool crossing(V3 a,V3 b) a solid surface lies on the knee or chest line from a to b
//   Ground down(V3 from,float depth) player box sweep straight down by depth
//   float sweep(V3 a,V3 b) player box sweep fraction a->b (0 when it starts solid)
template <class W> int open_dirs(W& w, const V3& p, float probe, int& traces) {
    int mask = 0;
    for (int i = 0; i < 8; ++i) {
        const float a = .78539816f * float(i);
        const V3 s{p.x, p.y, p.z + 2.f}, e{s.x + probe * std::cos(a), s.y + probe * std::sin(a), s.z};
        ++traces;
        if (w.sweep(s, e) >= .99f) mask |= 1 << i;
    }
    return mask;
}
template <class W>
Result search(W& w, const V3& origin, const V3& mins, const V3& maxs, const Config& c, const Box* doors, int door_count,
              const V3* avoid) {
    Result best;
    int traces = 0, tried = 0;
    float ax = 0, ay = 0;
    if (avoid) {
        const float vx = origin.x - avoid->x, vy = origin.y - avoid->y, l = std::sqrt(vx * vx + vy * vy);
        if (l > 1e-3f) {
            ax = vx / l;
            ay = vy / l;
        }
    }
    const float lifts[3] = {1.f, 9.f, c.max_up > 9.f ? c.max_up : 9.f};
    for (float r : rings) {
        if (r + .5f < c.min_radius) continue;
        if (r > c.max_radius + 1e-3f) break;
        if (best.ok && best.score <= r - c.avoid_weight) break; // no farther ring can beat it
        const int dirs = r == 0.f ? 1 : r <= 4.f ? 8 : 16;
        for (int i = 0; i < dirs; ++i) {
            const float a = 6.2831853f * float(i) / float(dirs), ux = r == 0.f ? 0.f : std::cos(a),
                        uy = r == 0.f ? 0.f : std::sin(a);
            const V3 p{origin.x + r * ux, origin.y + r * uy, origin.z};
            for (int li = 0; li < 3; ++li) {
                if (traces >= c.max_traces) {
                    best.budget = true;
                    best.tried = tried;
                    best.traces = traces;
                    return best;
                }
                ++tried;
                const float lift = lifts[li];
                const V3 q{p.x, p.y, p.z + lift};
                ++traces;
                if (w.solid(q)) continue;
                if (r > 0.f) {
                    traces += 2;
                    if (w.crossing(origin, q)) continue;
                }
                ++traces;
                const Ground g = w.down(q, lift + c.max_drop);
                if (!g.hit || g.normal_z < .7f) continue;
                if (g.end.z < origin.z - c.max_drop || g.end.z > origin.z + c.max_up) continue;
                ++traces;
                if (w.solid(g.end)) continue;
                const float moved = std::sqrt((g.end.x - origin.x) * (g.end.x - origin.x) +
                                              (g.end.y - origin.y) * (g.end.y - origin.y));
                if (moved + .5f < c.min_radius) continue;
                const int open = popcount8(open_dirs(w, g.end, c.probe, traces));
                if (open < c.min_open) continue;
                bool door = false;
                for (int d = 0; d < door_count && !door; ++d) door = overlaps(doors[d], g.end, mins, maxs, c.door_pad);
                const float score = moved + (door ? c.door_penalty : 0.f) - c.avoid_weight * (ux * ax + uy * ay);
                if (!best.ok || score < best.score) {
                    best.ok = true;
                    best.at = g.end;
                    best.distance = moved;
                    best.score = score;
                    best.ground = g.entity;
                    best.open = open;
                    best.in_door = door;
                }
                break; // the lowest valid lift at this point
            }
        }
    }
    best.tried = tried;
    best.traces = traces;
    return best;
}
}
