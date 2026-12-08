#pragma once
#include <cmath>
#include <cstdint>

// Included after kjfp_wire.h. The existing Force mutex protects these visual-only samples. The host creates the view
// and issues permits. The peer fills them.
namespace forcevisible139 {
struct Point {
    float x, y, z;
};
enum Stage : uint32_t { idle, judgment, repulse, flight, shatter, cancelled };
struct Permit {
    uint32_t pid, area, actor, cast, serial, target, generation, epoch, kind, payload, born;
};
struct Sample {
    uint32_t stage, stamp;
    Point a, b;
    float size;
};
struct Slot {
    Permit permit;
    Sample sample;
};
struct View {
    Slot slots[8];
};
static_assert(sizeof(Permit) == 44 && sizeof(Sample) == 36 && sizeof(View) == 640, "paired visual ABI");

struct CastTarget {
    uint32_t cast, area, actor, target, generation, epoch;
};
inline CastTarget dispatch_target{};
template <class Combat>
inline void remember_target(uint32_t cast, uint32_t target, uint32_t area, uint32_t actor, const Combat& cb) {
    dispatch_target = {cast, area, actor, target, 0, cb.host_epoch};
    if (cb.area_id != area || cb.player_id != actor) return;
    for (unsigned i = 0; i < cb.entity_count && i < sizeof(cb.entities) / sizeof(cb.entities[0]); ++i) {
        if (cb.entities[i].object_id == target) {
            dispatch_target.generation = cb.entities[i].generation;
            return;
        }
    }
}
inline bool target_matches(const kjfp::State& s, uint32_t epoch, uint32_t target, uint32_t generation) {
    const auto& t = dispatch_target;
    return t.cast == s.cast && t.area == s.area && t.actor == s.player && t.epoch == epoch && t.target == target &&
           generation && t.generation == generation;
}

inline bool matches(const Permit& p, const kjfp::State& s, const kjfp::Event& e) {
    return p.pid && p.pid == s.pid && p.area == s.area && p.actor == s.player && p.cast == s.cast && p.area == e.area &&
           p.actor == e.actor && p.cast == e.cast && p.serial == e.serial && p.target == e.target && p.kind == e.kind &&
           p.payload == e.tier;
}
inline bool point_ok(Point a) {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z) && std::fabs(a.x) < 10000.f &&
           std::fabs(a.y) < 10000.f && std::fabs(a.z) < 10000.f;
}
inline bool stage_ok(uint32_t kind, uint32_t stage) {
    return (kind == kjfp::judge && stage == judgment) || (kind == kjfp::repulse && stage == repulse) ||
           (kind == kjfp::hurl && (stage == flight || stage == shatter || stage == cancelled));
}
inline bool sample_ok(const Slot& slot, uint32_t now) {
    const auto& p = slot.permit;
    const auto& x = slot.sample;
    const unsigned life = x.stage == flight ? 150u : x.stage == judgment ? 410u : x.stage == repulse ? 625u : 460u;
    return p.pid && p.serial && p.generation && p.epoch && stage_ok(p.kind, x.stage) && x.stage != cancelled &&
           now - p.born < 2300u && now - x.stamp < life && x.stamp - p.born < 1900u && point_ok(x.a) && point_ok(x.b) &&
           std::isfinite(x.size) && x.size > 0.f && x.size <= 6.f;
}
inline View* view(bool create) {
    struct Mapping {
        HANDLE file = nullptr;
        View* data = nullptr;
        ~Mapping() {
            if (data) UnmapViewOfFile(data);
            if (file) CloseHandle(file);
        }
    };
    static Mapping m;
    if (m.data) return m.data;
    char suffix[48]{}, name[120]{};
    if (GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix) >= sizeof suffix) return nullptr;
    _snprintf(name, sizeof(name) - 1, "Local\\KJA.ForceVisible139.v1.%s", suffix);
    if (!m.file)
        m.file = create ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(View), name)
                        : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
    if (m.file) m.data = static_cast<View*>(MapViewOfFile(m.file, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(View)));
    return m.data;
}
inline void issue_locked(const kjfp::State& s, uint32_t generation, uint32_t epoch) {
    const auto& e = s.events[(s.tail - 1) % 64];
    if (e.kind != kjfp::judge && e.kind != kjfp::repulse && e.kind != kjfp::hurl && e.kind != kjfp::pull &&
        e.kind != kjfp::slam)
        return;
    if (auto* m = view(true))
        m->slots[e.serial % 8] = {
            {s.pid, e.area, e.actor, e.cast, e.serial, e.target, generation, epoch, e.kind, e.tier, GetTickCount()},
            {}};
}
enum class Write { busy, refused, accepted };
inline Write write(const kjfp::Event& e, uint32_t generation, const Sample& sample) {
    auto& c = kjfp::channel();
    if (!c.lock()) return Write::busy;
    const auto& s = *c.p;
    bool ok = false;
    if (kjfp::fresh(s))
        if (auto* m = view(false)) {
            auto& slot = m->slots[e.serial % 8];
            if (matches(slot.permit, s, e) && stage_ok(e.kind, sample.stage) &&
                (e.kind == kjfp::repulse || generation == slot.permit.generation) && slot.sample.stage != shatter &&
                slot.sample.stage != cancelled) {
                slot.sample = sample;
                ok = true;
            }
        }
    c.unlock();
    return ok ? Write::accepted : Write::refused;
}
inline void (*retail_flame)(uint32_t actor, uint32_t target, uint32_t area, uint32_t cast,
                            uint32_t generation) = nullptr;
}
