#pragma once
#include <cstdint>
namespace kja_fpcont01 {
struct Owner {
    uintptr_t module = 0, creature = 0;
    uint32_t actor = 0, area = 0;
    bool valid() const { return module && creature && actor && actor != 0x7f000000u; }
    bool same(const Owner& o) const {
        return valid() && module == o.module && creature == o.creature && actor == o.actor && area == o.area;
    }
};
struct Anchor {
    Owner owner{};
    int o1 = -1, o2 = -1;
    bool ready = false;
    uint64_t last = 0;
    bool note(const Owner& o, int a, int b, uint64_t now) {
        if (!o.valid() || a < 0) return false;
        owner = o;
        o1 = a;
        o2 = b;
        ready = true;
        last = now;
        return true;
    }
    bool usable(const Owner& o) const { return ready && owner.same(o); }
    float tolerance() const { return o1 == 0x68 && o2 == 0xb8 ? 1.f : .05f; }
};
// Scene duration is unbounded. Only time AFTER the scene counts towards return expiry.
struct Owed {
    bool on = false;
    Owner owner{};
    uint64_t at = 0;
    void step(bool was_fp, bool scene, bool invalid, const Owner& cur, uint64_t now, uint32_t return_ms = 3000) {
        if (invalid || !cur.valid() || (on && !owner.same(cur))) {
            on = false;
            return;
        }
        if (scene && (on || was_fp)) {
            on = true;
            owner = cur;
            at = now;
        } else if (on && now >= at && now - at > return_ms)
            on = false;
    }
};
inline bool grace(bool enabled, bool active, bool ja, bool action, bool blocked, bool third, bool have, uint32_t now,
                  uint32_t handback, uint32_t count) {
    return enabled && active && ja && action && !blocked && !third && have && count && now - handback <= count;
}
struct Episode {
    bool on = false;
    uint32_t fp = 0, scene = 0, lost = 0, run = 0, max_run = 0;
    void sample(bool rendered, bool deliberate) {
        if (!on) return;
        if (rendered) {
            ++fp;
            run = 0;
        } else if (deliberate) {
            ++scene;
            run = 0;
        } else {
            ++lost;
            ++run;
            if (run > max_run) max_run = run;
        }
    }
};
}
