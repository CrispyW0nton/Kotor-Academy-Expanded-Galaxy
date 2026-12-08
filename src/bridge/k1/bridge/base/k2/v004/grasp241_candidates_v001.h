#pragma once
#include <cstddef>
#include <cstdint>
#include "dominion_lease258_v001.h"

namespace kja_grasp241 {

// Combat generations identify actors before and after a peer lease changes. The lease key itself still has to match at
// authorization and movement.
struct Candidate {
    uint32_t id = 0, generation = 0, owner = 0;
    int slot = -1;
    uint64_t before = 0;
    bool readable = false, consumed = false;
    unsigned trace = 0;
    uintptr_t actor = 0;
    kja_dominion_lease258::Ticket rebind;
    uint64_t knockdown = 0;

    constexpr bool fresh(uint64_t handle) const { return readable && handle && handle != before; }
};

template <std::size_t Capacity> struct CandidateSet {
    Candidate entries[Capacity]{};
    std::size_t count = 0;

    constexpr Candidate* find(uint32_t id, uint32_t generation) {
        if (!generation) return nullptr;
        for (std::size_t i = 0; i < count; ++i)
            if (entries[i].id == id && entries[i].generation == generation) return &entries[i];
        return nullptr;
    }

    constexpr Candidate* remember(Candidate sample) {
        if (!sample.id || !sample.generation) return nullptr;
        for (std::size_t i = 0; i < count; ++i) {
            auto& existing = entries[i];
            if (existing.id == sample.id) return existing.generation == sample.generation ? &existing : nullptr;
        }
        if (count == Capacity) return nullptr;
        entries[count] = sample;
        return &entries[count++];
    }
};

} // namespace kja_grasp241
