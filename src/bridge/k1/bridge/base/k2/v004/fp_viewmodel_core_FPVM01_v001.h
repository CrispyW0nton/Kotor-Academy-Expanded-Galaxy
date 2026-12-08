#pragma once
#include <cstdint>
#include <cmath>
namespace kja_fpvm {
struct Identity {
    uint64_t load = 0, appearance = 0, asset_revision = 0;
    uint32_t actor = 0, area = 0, main_item = 0, off_item = 0;
    bool operator==(const Identity& b) const {
        return load == b.load && appearance == b.appearance && asset_revision == b.asset_revision && actor == b.actor &&
               area == b.area && main_item == b.main_item && off_item == b.off_item;
    }
};
struct Frame {
    Identity id{};
    bool enabled = false, first_person = false, actor_alive = false, loading = false, dialogue = false, menu = false,
         paused = false;
    int width = 0, height = 0;
    float dt = 0;
    bool visible() const {
        return enabled && first_person && actor_alive && !loading && !dialogue && !menu && id.load && id.actor &&
               id.area && id.asset_revision && width > 0 && height > 0 && width <= 16384 && height <= 16384 &&
               std::isfinite(dt) && dt >= 0;
    }
};
enum class Cleanup { done, deferred, fault };
enum class Result { hidden, created, drawn, deferred, fault };
enum class Viewport { balanced, pop_owned, uncertain };
inline Viewport viewport_recovery(int before, int after, bool gate_clear) {
    if (!gate_clear || before < 0) return Viewport::uncertain;
    if (after == before) return Viewport::balanced;
    return after == before + 1 ? Viewport::pop_owned : Viewport::uncertain;
}
// Ops owns native storage. A fault is terminal, including partial ctor/dtor faults; no destructor automatically retries
// an uncertain engine destructor or frees storage.
template <class Ops> class Owner {
    Ops& ops;
    Identity key{};
    bool held = false, poisoned = false;

public:
    explicit Owner(Ops& o) : ops(o) {}
    Owner(const Owner&) = delete;
    Owner& operator=(const Owner&) = delete;
    bool faulted() const { return poisoned; }
    bool owns_storage() const { return held; }
    Result hide() {
        if (poisoned) return Result::fault;
        if (!held) return Result::hidden;
        const auto r = ops.destroy();
        if (r == Cleanup::deferred) return Result::deferred;
        if (r == Cleanup::fault) {
            poisoned = true;
            return Result::fault;
        }
        held = false;
        key = {};
        return Result::hidden;
    }
    Result tick(const Frame& f) {
        if (poisoned) return Result::fault;
        if (!f.visible()) return hide();
        if (held && !(key == f.id)) {
            const auto r = hide();
            if (r != Result::hidden) return r;
        }
        bool made = false;
        if (!held) {
            // create failure may leave native callbacks referencing allocated storage.
            held = true;
            key = f.id;
            if (!ops.create(f.id)) {
                poisoned = true;
                return Result::fault;
            }
            made = true;
        }
        if (!ops.draw(f.width, f.height, f.paused ? 0.f : (f.dt > 0.1f ? 0.1f : f.dt))) {
            poisoned = true;
            return Result::fault;
        }
        return made ? Result::created : Result::drawn;
    }
};
}
