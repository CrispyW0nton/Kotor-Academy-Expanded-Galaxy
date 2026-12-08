#pragma once
#include <cstdint>

namespace kja_throwfix06 {
constexpr unsigned basic_rank = 1, advanced_rank = 3;
constexpr unsigned contacts = 64;
constexpr uint64_t drain_interval_ms = 100;
constexpr uint64_t contact_bit(unsigned index) {
    return index < contacts ? uint64_t{1} << index : 0;
}
constexpr uint64_t contact_mask(unsigned count) {
    return count >= contacts ? ~uint64_t{0} : contact_bit(count) - 1;
}

struct Button {
    bool previous = false;
    bool claimed = false;
    bool chord = false;

    bool sample(bool eligible, bool down, bool attack) {
        const bool press = down && !previous;
        previous = down;
        if (!down || !eligible) claimed = false;
        if (!down) chord = false;
        if (press && eligible) {
            chord = attack;
            claimed = !attack;
        }
        return press && claimed;
    }
};

struct DrainClock {
    uint64_t due = 0;
    unsigned take(uint64_t now) {
        if (!due) {
            due = now + drain_interval_ms;
            return 0;
        }
        if (now < due) return 0;
        const uint64_t elapsed = (now - due) / drain_interval_ms + 1;
        due += elapsed * drain_interval_ms;
        // Peer freshness and the host frame gate bound valid time gaps.
        return elapsed > 3 ? 3u : static_cast<unsigned>(elapsed);
    }
};
}
