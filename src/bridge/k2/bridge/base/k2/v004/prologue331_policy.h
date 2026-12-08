#pragma once
#include <cstdint>

namespace prologue331 {
struct NativeIdle {
    bool sameDestination, worldQuiet, playerIdle, areaIdle, vmIdle, bridgeQuiet, ending;
    int pending, transfer, saving, queuedMovies, restoringMovie;
    bool allows() const {
        return sameDestination && worldQuiet && playerIdle && areaIdle && vmIdle && bridgeQuiet && ending &&
               pending == 0 && transfer == 0 && saving == 0 && queuedMovies == 0 && restoringMovie == 0;
    }
};
struct Visit {
    uint32_t epoch{}, speaker{};
    bool terminal{}, requested{}, spent{};
    uint64_t since{}, previous{};

    void enter(uint32_t current) {
        if (current != epoch) {
            *this = {};
            epoch = current;
        }
    }
    void cancel() {
        terminal = requested = false;
        since = previous = 0;
    }
    void destination(bool stockTerminal) {
        requested = epoch && terminal && stockTerminal;
        terminal = false;
        since = previous = 0;
    }
    bool consumer(unsigned site, uintptr_t caller, bool peragus) const {
        return requested && ((site == 2 && caller == 0x0052fff4) ||
                             (peragus && ((site == 1 && caller == 0x00530158) || (site == 3 && caller == 0x005302d1))));
    }
    bool recover(uint64_t now, bool quiet) {
        if (!requested || spent || !quiet) {
            since = previous = 0;
            return false;
        }
        // Time spent suspended, in a modal loop or between samples is not idle time.
        if (!previous || now < previous || now - previous > 500) since = now;
        previous = now;
        if (now - since < 5000) return false;
        spent = true; // before the native call, also on failure or re-entry
        return true;
    }
};
}
