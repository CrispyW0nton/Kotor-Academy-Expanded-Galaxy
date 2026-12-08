#pragma once
// Pure presentation-close policy. No ownership or MODRT01 readiness grant.
#include <cstdint>
namespace kja_engine13s {
enum class Result { wait, ready, timeout, cancelled };
inline bool reached(uint32_t seen, uint32_t target) {
    return uint32_t(seen - target) < 0x80000000u;
}
struct Hold {
    bool active = false, live_seen = false;
    uint64_t ticket = 0, started_ms = 0;
    uint32_t first_live_frame = 0, limit_ms = 4000;
    void begin(uint64_t now, uint64_t token, uint32_t limit) {
        active = true;
        live_seen = false;
        ticket = token;
        started_ms = now;
        limit_ms = limit;
    }
    Result poll(uint64_t now, uint64_t token, bool wanted, bool gate, bool proof, uint32_t host_frame,
                uint32_t proof_frame) {
        if (!active || !wanted || token != ticket) return Result::cancelled;
        // The cap is absolute and never restarts on repeated native close calls.
        if (now < started_ms || now - started_ms >= limit_ms) return Result::timeout;
        if (!gate) {
            live_seen = false;
            return Result::wait;
        }
        if (!live_seen) {
            live_seen = true;
            first_live_frame = host_frame;
        }
        return proof && reached(proof_frame, first_live_frame) ? Result::ready : Result::wait;
    }
};
}
