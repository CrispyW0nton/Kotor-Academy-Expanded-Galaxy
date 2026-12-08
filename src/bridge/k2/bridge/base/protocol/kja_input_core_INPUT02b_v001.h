#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>
#include <cmath>
namespace kja_input02 {
constexpr uint32_t none = 0x7f000000u;
// Edges are observed even behind barriers; entering a context with a held input never fires.
struct Edge {
    bool was = false, active = false;
    bool step(bool down, bool eligible) {
        const bool fire = eligible && active && down && !was;
        was = down;
        active = eligible;
        return fire;
    }
};
struct Wheel {
    std::vector<uint32_t> ids;
    uint32_t selected = none, last_total = 0, epoch = 0;
    int remainder = 0;
    bool active = false;
    uint64_t shown = 0;
    void list(std::vector<uint32_t> next, uint32_t context) {
        std::sort(next.begin(), next.end());
        next.erase(std::unique(next.begin(), next.end()), next.end());
        next.erase(std::remove_if(next.begin(), next.end(),
                                  [](uint32_t id) { return id == none || (id >= 258 && id <= 268); }),
                   next.end());
        if (epoch != context) {
            selected = none;
            remainder = 0;
            shown = 0;
            active = false;
            epoch = context;
        }
        ids = std::move(next);
        if (!std::binary_search(ids.begin(), ids.end(), selected)) selected = ids.empty() ? none : ids.front();
    }
    bool step(uint32_t total, bool eligible, uint64_t ms) {
        const int32_t delta = int32_t(total - last_total);
        last_total = total;
        if (!eligible || !active) {
            remainder = 0;
            active = eligible;
            shown = 0;
            return false;
        }
        if (ids.empty() || delta > 120 * 128 || delta < -120 * 128) {
            remainder = 0;
            return false;
        }
        remainder += delta;
        const int steps = remainder / 120;
        remainder %= 120;
        if (!steps) return false;
        auto at = std::lower_bound(ids.begin(), ids.end(), selected);
        int i = at == ids.end() ? 0 : int(at - ids.begin());
        int n = int(ids.size());
        i = ((i + steps) % n + n) % n;
        selected = ids[size_t(i)];
        shown = ms;
        return true;
    }
    float alpha(uint64_t ms, uint32_t fade_ms = 1200) const {
        if (!active || !shown || ms < shown || !fade_ms || ms - shown >= fade_ms) return 0;
        const float remain = float(fade_ms - (ms - shown)) / float(fade_ms);
        return std::min(1.f, remain * 3.f);
    }
};
struct Selection {
    uint32_t id = none, epoch = 0, pending = none;
    bool manual = false;
    uint64_t since = 0;
    void reset(uint32_t e) {
        id = pending = none;
        manual = false;
        since = 0;
        epoch = e;
    }
    void pick(uint32_t value, uint32_t e) {
        if (epoch != e) reset(e);
        id = value;
        manual = value != none;
        pending = none;
        since = 0;
    }
    uint32_t choose(uint32_t e, bool valid, bool drawn, uint32_t automatic, bool deliberate, uint64_t ms) {
        if (epoch != e) reset(e);
        if (id != none && !valid) {
            id = none;
            manual = false;
            pending = none;
        }
        if (manual) {
            if (!drawn || !deliberate || automatic == none || automatic == id) {
                pending = none;
                return id;
            }
            if (pending != automatic) {
                pending = automatic;
                since = ms;
            } else if (ms >= since && ms - since >= 120) {
                id = automatic;
                manual = false;
                pending = none;
            }
            return id;
        }
        id = automatic;
        return id;
    }
};
enum class Click { none, interact, attack };
inline Click route(bool active, bool drawn, bool edge, bool down, bool toggling) {
    if (!active || toggling) return Click::none;
    return drawn ? (down ? Click::attack : Click::none) : (edge ? Click::interact : Click::none);
}
// Excluded = a resolved target the row's type mask refuses (UA9: Kill on droid 2 read no_target dist=1.57). Appended
// last in both lists so the index stays aligned; check never returns it (inspect maps it).
enum class Refusal { ok, context, unknown, no_target, busy, cost, forbidden, required, range, native, excluded };
inline const char* reason(Refusal r) {
    static const char* names[] = {"ok",    "context", "unknown",        "no_target",
                                  "busy",  "cost",    "forbidden_item", "required_item",
                                  "range", "native",  "invalid_target"};
    return unsigned(r) < sizeof(names) / sizeof(*names) ? names[unsigned(r)] : "?";
}
struct CastCheck {
    bool active = false, known = false, self = false, target_valid = false, busy = false, payable = false;
    uint32_t item_mask = 0, forbidden = 0, required = 0;
    bool in_range = false;
};
inline Refusal check(const CastCheck& c) {
    if (!c.active) return Refusal::context;
    if (!c.known) return Refusal::unknown;
    if (!c.self && !c.target_valid) return Refusal::no_target;
    if (c.busy) return Refusal::busy;
    if (c.item_mask & c.forbidden) return Refusal::forbidden;
    if ((c.item_mask & c.required) != c.required) return Refusal::required;
    if (!c.in_range) return Refusal::range;
    if (!c.payable) return Refusal::cost;
    return Refusal::ok;
}
template <class Dispatch> Refusal cast_once(const CastCheck& c, Dispatch dispatch) {
    const auto r = check(c);
    if (r != Refusal::ok) return r;
    return dispatch() ? Refusal::ok : Refusal::native;
}
// JA state is input-independent for attacks: only the toggle edge changes drawn.
struct Drawn {
    bool drawn = false, initialized = false;
    uint32_t player = none, right = none, left = none;
    Edge toggle;
    void equipment(uint32_t p, uint32_t r, uint32_t l) {
        if (!initialized || p != player || r != right || l != left) {
            drawn = false;
            initialized = true;
            player = p;
            right = r;
            left = l;
        }
    }
    bool step(bool key, bool eligible, bool busy) {
        if (toggle.step(key, eligible) && !busy) {
            drawn = !drawn;
            return true;
        }
        return false;
    }
};
}
