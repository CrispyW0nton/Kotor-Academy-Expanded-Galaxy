#pragma once
#include <cstdint>

namespace kja_compfollow_wire {
// npc.ja.reserved[1] and [2], and the existing branch byte in the per-slot status.
constexpr uint32_t Capability = 0x43464f31u;
constexpr uint32_t TrailClear = 1u;
constexpr uint32_t Stalled = 0x80u;
}
