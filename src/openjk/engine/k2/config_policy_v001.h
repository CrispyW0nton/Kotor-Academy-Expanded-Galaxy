#pragma once

#include <cstdint>

namespace peerstall161 {

// Use unsigned elapsed time so Sys_Milliseconds wrap does not skip a write.
class ConfigSchedule {
public:
    bool Ready(std::uint32_t now, bool changed, bool hidden, bool shutdown) {
        if (changed) {
            if (!pending) firstEdit = now;
            lastEdit = now;
            pending = true;
        }
        if (!pending) return false;
        if (shutdown || !hidden) return true;
        if (retry) return now - lastFailure >= retryMs;
        return now - lastEdit >= quietMs || now - firstEdit >= maxDeferMs;
    }

    void Completed(std::uint32_t now, bool success) {
        if (success) {
            pending = false;
            retry = false;
        } else {
            retry = true;
            lastFailure = now;
        }
    }

    static constexpr std::uint32_t quietMs = 1250;
    static constexpr std::uint32_t maxDeferMs = 4000;
    static constexpr std::uint32_t retryMs = 4000;

private:
    bool pending = false;
    bool retry = false;
    std::uint32_t firstEdit = 0;
    std::uint32_t lastEdit = 0;
    std::uint32_t lastFailure = 0;
};

} // namespace peerstall161
