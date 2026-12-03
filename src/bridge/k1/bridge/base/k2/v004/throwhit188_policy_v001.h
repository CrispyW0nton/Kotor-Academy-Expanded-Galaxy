#pragma once
#include <cstdint>

namespace kja_throwhit188 {
struct ContactState {
    bool coherent_owner;
    bool live_target;
    bool finite_point;
};

constexpr bool valid_contact(ContactState state, uint64_t started_qpc, uint64_t contact_qpc,
                             uint64_t host_qpc, uint64_t frequency) {
    return state.coherent_owner && state.live_target && state.finite_point &&
        started_qpc && frequency && contact_qpc >= started_qpc && host_qpc >= contact_qpc &&
        host_qpc - contact_qpc <= frequency / 4;
}
}
