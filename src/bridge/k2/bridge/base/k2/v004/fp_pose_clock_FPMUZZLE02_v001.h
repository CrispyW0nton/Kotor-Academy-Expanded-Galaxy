#pragma once
#include <cstdint>
#include <cmath>
namespace kja_fppose {
// Ops belongs exclusively to one independent GUI scene. No engine/global timer or world Gob is changed. Native
// implementation validates that exact graph.
struct Key {
    uint64_t owner = 0, frame = 0;
    bool operator==(const Key& b) const { return owner == b.owner && frame == b.frame; }
    bool valid() const { return owner && frame; }
};
template <class Ops> class Clock {
    Ops& ops;
    Key prepared_{};
    bool ready_ = false, fault_ = false, drawn_ = false, posed_ = false;
    uint32_t prepared_serial_ = 0;
    uint64_t last_pass_ = 0;
    bool fail() {
        fault_ = true;
        ready_ = false;
        return false;
    }

public:
    explicit Clock(Ops& o) : ops(o) {}
    bool faulted() const { return fault_; }
    bool prepared(Key k) const { return ready_ && !fault_ && prepared_ == k; }
    bool prepare(Key k, float dt, bool paused) {
        if (fault_ || !k.valid() || !std::isfinite(dt) || dt < 0 || dt > .1f) return false;
        if (ready_ && prepared_ == k) return true; // duplicate render pass never advances time
        if (ops.count() < 2 || ops.count() > 4 || !ops.same(k.owner)) return fail();
        if (paused || dt == 0) {
            if (!posed_ || prepared_.owner != k.owner) return false;
        } else {
            uint32_t serial = 0;
            if (!ops.read_serial(serial) || serial >= 0xfffffffeu) return fail();
            // One shared generation is essential: dependency Control recursively calls Animate(parent,dt), which must observe
            // the parent's already consumed stamp.
            if (!ops.write_serial(serial, serial + 1)) return fail();
            for (unsigned i = 0; i < ops.count(); ++i) {
                if (!ops.same(k.owner) || !ops.animate(i, dt) || !ops.stamp_is(i, serial + 1)) return fail();
            }
            posed_ = true;
        }
        if (!ops.same(k.owner) || !ops.read_serial(prepared_serial_)) return fail();
        prepared_ = k;
        ready_ = true;
        drawn_ = false;
        last_pass_ = 0;
        return true;
    }
    // draw_owned bypasses Scene::Update. Camera::Render invokes exactly one Scene::Render; that increments its serial
    // before OR after drawing.
    bool draw(Key k, uint64_t pass = 0) {
        if (!pass) pass = k.frame;
        if (!prepared(k) || pass <= last_pass_) return false;
        if (!ops.same(k.owner)) return fail();
        uint32_t serial = 0;
        bool deferred = false;
        if (!ops.read_serial(serial) || serial != prepared_serial_ || !ops.deferred(deferred) || serial >= 0xfffffffeu)
            return fail();
        const uint32_t expected = serial + (deferred ? 0u : 1u);
        uint32_t saved[4]{};
        unsigned leased = 0;
        for (; leased < ops.count(); ++leased) {
            if (!ops.read_stamp(leased, saved[leased]) || !ops.write_stamp(leased, saved[leased], expected)) break;
        }
        bool rendered = false;
        if (leased == ops.count() && ops.same(k.owner)) rendered = ops.draw_owned();
        // Restore only exact writes into still-owned live allocations. A failure quarantines the scene; never poke a
        // changed/freed graph for cleanup.
        bool restored = ops.same(k.owner);
        if (restored)
            for (unsigned n = leased; n > 0; --n)
                if (!ops.write_stamp(n - 1, expected, saved[n - 1])) restored = false;
        uint32_t after = 0;
        bool mode_after = false;
        if (!rendered || !restored || !ops.read_serial(after) || after != serial + 1 || !ops.deferred(mode_after) ||
            mode_after != deferred)
            return fail();
        prepared_serial_ = after;
        last_pass_ = pass;
        drawn_ = true;
        return true;
    }
};
}
