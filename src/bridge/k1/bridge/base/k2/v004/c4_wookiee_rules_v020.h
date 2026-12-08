#pragma once
#include <cstdint>
// Player rows only. Vanilla NPCs and later clothing allocations are not included.
namespace kja_c4_wookiee {
inline constexpr unsigned player_rows[] = {1625, 1626, 1627, 1628, 1629, 1630, 1631, 1632, 1656, 1657, 1658, 1659};
inline constexpr uint16_t starting_feats[] = {95, 231};
inline bool player(unsigned row) {
    for (auto n : player_rows)
        if (n == row) return true;
    return false;
}
struct Ownership {
    bool added[2]{};
    bool saved_subrace = false;
    uint8_t original_subrace = 0;
};
// Store reads the permanent feat list, not feats contributed by equipped items. Reopening Accept is idempotent.
// Switching race removes only our own additions.
template <class Store> bool accept(Store& store, unsigned row, Ownership& own) {
    if (!player(row) && !own.added[0] && !own.added[1] && !own.saved_subrace) return true;
    uint8_t previous = 0;
    if (!store.get_subrace(previous)) return false;
    bool present[2]{};
    for (unsigned i = 0; i < 2; ++i)
        if (!store.has(starting_feats[i], present[i])) return false;
    if (!player(row)) {
        for (unsigned i = 0; i < 2; ++i)
            if (own.added[i]) {
                if (present[i] && !store.remove(starting_feats[i])) return false;
                bool after = true;
                if (!store.has(starting_feats[i], after) || after) return false;
                own.added[i] = false;
            }
        if (own.saved_subrace) {
            uint8_t after = 0;
            if (!store.set_subrace(own.original_subrace) || !store.get_subrace(after) || after != own.original_subrace)
                return false;
            own.saved_subrace = false;
        }
        return true;
    }
    const bool previously_saved = own.saved_subrace;
    if (!own.saved_subrace) {
        own.original_subrace = previous;
        own.saved_subrace = true;
    }
    bool fresh[2]{};
    bool ok = true;
    for (unsigned i = 0; i < 2; ++i)
        if (!present[i]) {
            // A native fault can occur after mutation. Retain ownership of the previously absent feat even when its
            // immediate readback fails.
            fresh[i] = true;
            own.added[i] = true;
            const bool called = store.add(starting_feats[i]);
            bool after = false;
            const bool read = store.has(starting_feats[i], after);
            if (!called || !read || !after) {
                ok = false;
                break;
            }
        }
    if (ok) {
        uint8_t after = 0;
        ok = store.set_subrace(1) && store.get_subrace(after) && after == 1;
    }
    if (!ok)
        for (unsigned i = 0; i < 2; ++i)
            if (fresh[i]) {
                bool after = true;
                if (store.remove(starting_feats[i]) && store.has(starting_feats[i], after) && !after)
                    own.added[i] = false;
            }
    if (!ok) {
        uint8_t after = 0;
        const bool restored = store.set_subrace(previous) && store.get_subrace(after) && after == previous;
        if (restored && !previously_saved && !own.added[0] && !own.added[1]) own.saved_subrace = false;
    }
    return ok;
}
// Existing pure IO adapters remain source compatible; NativeIO implements the hook.
template <class IO> auto accept_io(IO& io, uint16_t row, int) -> decltype(io.accept_race(row)) {
    return io.accept_race(row);
}
template <class IO> bool accept_io(IO&, uint16_t, long) {
    return true;
}
}
