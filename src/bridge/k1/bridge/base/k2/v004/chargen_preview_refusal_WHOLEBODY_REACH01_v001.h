#pragma once
#include <array>
#include <cstdint>
namespace kja_chargen5 {
// Every distinct refused row/species/reason is visible immediately. Repeated failures of the same key are limited to
// one per second, with bounded storage.
struct PreviewRefusalThrottle {
    struct Entry {
        int row = -2, species = -1, reason = -1;
        uint64_t at = 0;
        bool used = false;
    };
    std::array<Entry, 256> entries{};
    unsigned next = 0;
    bool admit(int row, int species, int reason, uint64_t now) {
        for (auto& e : entries)
            if (e.used && e.row == row && e.species == species && e.reason == reason) {
                if (now >= e.at && now - e.at < 1000) return false;
                e.at = now;
                return true;
            }
        entries[next] = {row, species, reason, now, true};
        next = (next + 1) % unsigned(entries.size());
        return true;
    }
};
// Existing third-party/offline IO implementations need no new required method.
template <class IO, class Choice, class Recipe, class Refusal>
inline auto preview_refusal_event(IO& io, const Choice& choice, const Recipe* r, Refusal why, const char* stage, int)
    -> decltype(io.preview_refusal(choice, r, why, stage), void()) {
    io.preview_refusal(choice, r, why, stage);
}
template <class IO, class Choice, class Recipe, class Refusal>
inline void preview_refusal_event(IO&, const Choice&, const Recipe*, Refusal, const char*, long) {}
}
