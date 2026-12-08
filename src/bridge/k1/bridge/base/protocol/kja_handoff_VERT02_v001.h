#pragma once
#include "kja_vertical_VERT01_v001.h"
#include <cstddef>
namespace kja_handoff {
constexpr uint32_t magic = 0x32485256u, version = 1;
constexpr const char* mapping_name = "Local\\EGTEST01_v002.KotorJABridge.Handoff.VERT02.v1";
enum class Mode : uint32_t { idle, landing, move, follow, resume, refused };
enum class Reason : uint32_t {
    none,
    classic_switch,
    classic_round,
    dialogue,
    cutscene,
    stunt,
    menu,
    pause,
    area_exit,
    save,
    load,
    death,
    off,
    stale,
    fault,
    reverse
};
inline const char* name(Reason r) {
    static const char* names[] = {"none", "classic-switch", "classic-round", "dialogue", "cutscene", "stunt",
                                  "menu", "pause",          "area-exit",     "save",     "load",     "death",
                                  "off",  "stale",          "fault",         "reverse"};
    const auto n = unsigned(r);
    return n < sizeof(names) / sizeof(*names) ? names[n] : "invalid";
}
inline const char* name(Mode m) {
    static const char* names[] = {"idle", "landing", "move", "follow", "resume", "refused"};
    return unsigned(m) < 7 ? names[unsigned(m)] : "invalid";
}
// Separate seqlocks/single writers; no pointer or main-protocol reserved-word use.
struct Request {
    volatile uint32_t seq = 0;
    uint32_t frame = 0;
    uint64_t qpc = 0;
    uint32_t enabled = 0, epoch = 0, token = 0, actor = 0, area = 0;
    Mode mode = Mode::idle;
    Reason reason = Reason::none;
    kja_vec3 target{};
    float yaw = 0, speed = 2.5f;
    uint32_t host_frame = 0, reserved = 0;
};
enum : uint32_t { ready = 1, grounded = 2, clear = 4, following = 8, blocked = 16 };
struct Status {
    volatile uint32_t seq = 0;
    uint32_t frame = 0;
    uint64_t qpc = 0;
    uint32_t epoch = 0, token = 0, actor = 0, area = 0, flags = 0, host_frame = 0;
    kja_vec3 feet{};
    float yaw = 0;
};
struct Shared {
    uint32_t magic = 0, version = 0, size = 0, reserved = 0;
    Request k2;
    Status ja;
};
static_assert(sizeof(Request) == 72 && sizeof(Status) == 56 && sizeof(Shared) == 144, "VERT02 wire ABI");
inline bool matching(const Request& r, const Status& s) {
    return r.epoch && r.token && r.epoch == s.epoch && r.token == s.token && r.actor == s.actor && r.area == s.area &&
           int32_t(s.host_frame - r.host_frame) >= 0;
}
inline bool same(kja_vec3 a, kja_vec3 b, float epsilon = .002f) {
    return kja_vert::finite(a) && kja_vert::finite(b) && std::fabs(a.x - b.x) <= epsilon &&
           std::fabs(a.y - b.y) <= epsilon && std::fabs(a.z - b.z) <= epsilon;
}
inline bool reverse_same(kja_vec3 native, kja_vec3 ja, float floor_epsilon) {
    return kja_vert::finite(native) && kja_vert::finite(ja) && std::isfinite(floor_epsilon) && floor_epsilon > 0 &&
           floor_epsilon <= .03f && std::fabs(native.x - ja.x) <= .002f && std::fabs(native.y - ja.y) <= .002f &&
           ja.z >= native.z - .002f && ja.z <= native.z + floor_epsilon + .0001f;
}
struct Config {
    kja_vert::Rules rules{};
    float speed = 2.5f;
    uint32_t move_timeout_ms = 4000;
};
// Planner/executor transaction shared by bridge and offline integration tests. Commit callbacks must re-resolve
// identity, project/clear again, and use native SetPosition.
struct Transaction {
    kja_vert::Handoff planner;
    Request request{};
    bool pending = false, walking = false;
    uint64_t started = 0;
    uint32_t serial = 0;
    void cancel() {
        pending = walking = false;
        planner.reset();
        request.mode = Mode::idle;
    }
    void begin(Reason why, uint32_t epoch, uint32_t actor, uint32_t area, uint64_t now) {
        planner.reset();
        pending = true;
        walking = false;
        started = now;
        if (++serial == 0) ++serial;
        request.epoch = epoch;
        request.token = serial;
        request.actor = actor;
        request.area = area;
        request.reason = why;
        request.mode = Mode::landing;
    }
    template <class Query>
    kja_vert::Decision step(Query& q, kja_vec3 feet, bool ground, bool forced, uint32_t epoch, uint64_t now,
                            const Config& config) {
        using namespace kja_vert;
        if (!pending || epoch != request.epoch) {
            cancel();
            return {Action::refuse, kja_vert::Reason::world_changed, {}};
        }
        // VERT01's timer also covered walking. An ordinary platform transfer must never silently turn into a teleport
        // after spending time on the ledge.
        if (walking && !forced && now - started >= config.move_timeout_ms) {
            request.mode = Mode::refused;
            return {};
        }
        if (walking && !forced) {
            Surface current;
            if (ground && exact(q, feet, config.rules, current) &&
                std::fabs(current.point.z - feet.z) <= config.rules.ground_tolerance) {
                planner.reset();
                return {Action::release, kja_vert::Reason::ground, current};
            }
            Surface target;
            if (exact(q, request.target, config.rules, target) && same(target.point, request.target)) {
                request.mode = Mode::move;
                return {Action::move, kja_vert::Reason::off_mesh, target};
            }
            // Obstructed target is replanned with the original deadline frozen. Airborne replan waits for contact; it
            // cannot turn into a teleport.
        }
        auto d = planner.step(q, feet, ground, forced, epoch, walking ? planner.since_ms : now, config.rules);
        if (d.action == Action::move) {
            walking = true;
            request.mode = Mode::move;
            request.target = d.target.point;
            request.speed = config.speed;
        } else if (d.action == Action::wait)
            request.mode = Mode::landing;
        else if (d.action == Action::refuse)
            request.mode = Mode::refused;
        return d;
    }
    template <class Query> bool commit(Query& q, const kja_vert::Decision& d, const Config& c) {
        if (d.action != kja_vert::Action::release) return false;
        kja_vert::Surface fresh;
        if (!kja_vert::exact(q, d.target.point, c.rules, fresh) || !same(fresh.point, d.target.point) ||
            fresh.room != d.target.room || fresh.face != d.target.face || !q.commit(fresh)) {
            request.mode = Mode::refused;
            return false;
        }
        request.target = fresh.point;
        request.mode = Mode::follow;
        pending = walking = false;
        return true;
    }
};
}
