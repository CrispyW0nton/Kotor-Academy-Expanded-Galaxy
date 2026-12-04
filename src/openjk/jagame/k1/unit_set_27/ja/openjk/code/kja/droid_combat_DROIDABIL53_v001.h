#pragma once
// DROIDABIL53: additive bits in the existing NPC mailboxes.
#include <cstdint>

namespace kja_droid53 {
enum Event : unsigned { Burst, Hunt, Stagger, Count };
inline constexpr uint32_t host_bit(unsigned event) { return 0x100u << event; }
inline constexpr uint32_t status_bit(unsigned event) { return 0x100000u << event; }
inline constexpr const char* event_name[] = {"burst", "hunt", "stagger"};
}
