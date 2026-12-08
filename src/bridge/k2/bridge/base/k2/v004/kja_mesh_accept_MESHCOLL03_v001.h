#pragma once
//  GPL-2.0-only. The production JA admission state machine, also compiled by the
//  host replay. All times are caller-supplied QPC ticks, never wall/level time.
#include <algorithm>
#include <cstdint>
namespace kja_mc3 {
struct Policy {
    uint32_t age_frames = 4, enter = 2, leave = 3;
};
struct Cadence {
    uint64_t last = 0;
    uint32_t marker = 0, pos = 0, count = 0, us[8]{};
    void observe(uint64_t now, uint32_t frame, uint64_t frequency) {
        if (last && frame != marker && now > last && frequency) {
            const auto dt = uint32_t(std::min<uint64_t>(100000, (now - last) * 1000000 / frequency));
            us[pos++ % 8] = std::max(16667u, dt);
            count = std::min(8u, count + 1);
        }
        if (!last || frame != marker) {
            last = now;
            marker = frame;
        }
    }
    uint32_t period() const {
        uint32_t p = count ? 16667u : 66667u;
        for (uint32_t i = 0; i < count; ++i) p = std::max(p, us[i]);
        return p;
    }
};
inline uint32_t slower(uint32_t host_us, uint32_t ja_us) {
    return std::max(16667u, std::min(100000u, std::max(host_us, ja_us)));
}
inline uint64_t limit(uint64_t f, uint32_t us, uint32_t frames) {
    return f * uint64_t(us) * frames / 1000000;
}
inline bool fresh(uint64_t stamp, uint64_t now, uint64_t f, uint32_t us, uint32_t frames) {
    return stamp && stamp <= now && now - stamp <= limit(f, us, frames);
}
enum Reason : uint32_t {
    OK,
    Empty,
    Cookie,
    Session,
    Epoch,
    Area,
    Id,
    Generation,
    Owner,
    NotReady,
    Counts,
    Future,
    Age,
    NoBody,
    Geometry,
    Frame,
    Topology,
    Count
};
inline const char* reason(Reason r) {
    const char* names[] = {"accepted",          "empty_slot",     "cookie_mismatch", "session_mismatch",
                           "epoch_mismatch",    "area_mismatch",  "id_mismatch",     "generation_mismatch",
                           "owner_mismatch",    "not_ready",      "geometry_counts", "future_qpc",
                           "sample_age_frames", "body_not_ready", "sample_geometry", "native_frame_order",
                           "topology_changed"};
    return r < Count ? names[r] : "unknown";
}
struct Identity {
    uint64_t cookie = 0;
    uint32_t session = 0, epoch = 0, area = 0, id = 0, generation = 0, owner = 0;
};
inline bool same(const Identity& a, const Identity& b) {
    return a.cookie == b.cookie && a.session == b.session && a.epoch == b.epoch && a.area == b.area && a.id == b.id &&
           a.generation == b.generation && a.owner == b.owner;
}
struct Header {
    Identity key;
    uint32_t serial = 0, frame = 0, topology = 0, ready = 0, verts = 0, tris = 0;
    uint64_t qpc = 0;
};
inline Reason admit(const Header& h, const Identity& live, bool body, uint64_t now, uint64_t f, uint32_t slow,
                    const Policy& p) {
    if (!h.key.id || !h.serial) return Empty;
    if (h.key.cookie != live.cookie) return Cookie;
    if (h.key.session != live.session) return Session;
    if (h.key.epoch != live.epoch) return Epoch;
    if (h.key.area != live.area) return Area;
    if (h.key.id != live.id) return Id;
    if (h.key.generation != live.generation) return Generation;
    if (h.key.owner != live.owner) return Owner;
    if (!h.ready) return NotReady;
    if (!h.verts || h.verts > 49152 || !h.tris || h.tris > 32768 || !h.topology) return Counts; // The wire limits
    if (h.qpc > now) return Future;
    // A late sample is refused; the route keeps its preceding good surface.
    if (!fresh(h.qpc, now, f, slow, p.age_frames)) return Age;
    if (!body) return NoBody;
    return OK;
}
struct Route {
    Identity key;
    bool mesh = false;
    uint32_t good = 0, bad = 0, serial = 0, frame = 0, topology = 0;
    uint64_t qpc = 0;
    void reset(const Identity& id) {
        *this = Route{};
        key = id;
    }
    bool accept(const Header& h, const Policy& p) {
        if (!same(key, h.key)) reset(h.key);
        if (h.serial == serial) return false;
        serial = h.serial;
        frame = h.frame;
        topology = h.topology;
        qpc = h.qpc;
        bad = 0;
        good = std::min(p.enter, good + 1);
        const bool edge = !mesh && good >= p.enter;
        if (edge) mesh = true;
        return edge;
    }
    bool miss(const Policy& p, bool hard = false) {
        good = 0;
        bad = std::min(p.leave, bad + 1);
        const bool edge = mesh && (hard || bad >= p.leave);
        if (edge) mesh = false;
        return edge;
    }
    bool retained(uint64_t now, uint64_t f, uint32_t slow, const Policy& p) const {
        return qpc && fresh(qpc, now, f, slow, p.age_frames + p.leave);
    }
};
// ACKs are telemetry/consumer identity, never a lock on the latest-wins slot.
inline bool publish_after_ack_loss() {
    return true;
}
}
