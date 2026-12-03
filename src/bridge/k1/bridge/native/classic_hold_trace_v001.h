#pragma once

#include <cstdint>

namespace kja_classic_hold {
constexpr unsigned forward_scan = 0x11;

struct Events {
    unsigned down = 0;
    unsigned up = 0;
    unsigned zero_stamp_up = 0;
    unsigned timestamp = 0;
    unsigned sequence = 0;
    int last = -1;
    bool valid = false;
};

template<class Event>
Events forward_events(const Event* events, unsigned count) noexcept {
    Events result;
    if (!events || count > 256) return result;
    result.valid = true;
    for (unsigned i = 0; i < count; ++i) {
        const auto& event = events[i];
        if (event.offset != forward_scan) continue;
        result.last = (event.data & 0x80u) != 0;
        result.timestamp = event.timestamp;
        result.sequence = event.sequence;
        if (result.last) {
            ++result.down;
        } else {
            ++result.up;
            if (event.timestamp == 0 && event.sequence == 0) ++result.zero_stamp_up;
        }
    }
    return result;
}

struct Window {
    unsigned polls = 0;
    unsigned empty = 0;
    unsigned invalid = 0;
    Events in;
    Events out;

    static void accumulate(Events& total, const Events& sample) noexcept {
        total.down += sample.down;
        total.up += sample.up;
        total.zero_stamp_up += sample.zero_stamp_up;
        if (sample.last < 0) return;
        total.last = sample.last;
        total.timestamp = sample.timestamp;
        total.sequence = sample.sequence;
    }

    void poll(unsigned original_count, const Events& input, const Events& output) noexcept {
        ++polls;
        if (input.valid && original_count == 0) ++empty;
        if (!input.valid || !output.valid) ++invalid;
        accumulate(in, input);
        accumulate(out, output);
    }
};
}  // namespace kja_classic_hold
