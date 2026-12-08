#pragma once
#include <cstdint>

namespace kja_forcefix05 {
constexpr uint32_t capability_tag = 0x46350000u;
// NPCMODES Host::pad is in the existing seqlock block and was always zero.
constexpr uint32_t pack_catcher(int wisdom, int jedi_levels) {
    return wisdom >= -32 && wisdom <= 31 && jedi_levels >= 0 && jedi_levels <= 127
               ? capability_tag | (uint32_t(wisdom + 32) << 7) | uint32_t(jedi_levels)
               : 0;
}
constexpr bool catcher_present(uint32_t word) {
    return (word & 0xffffe000u) == capability_tag;
}
constexpr int wisdom(uint32_t word) {
    return int((word >> 7) & 63u) - 32;
}
constexpr int jedi_levels(uint32_t word) {
    return int(word & 127u);
}
constexpr bool jedi_class(unsigned id) {
    return (id >= 3 && id <= 5) || (id >= 11 && id <= 16);
}

// Terminal replies are outside the NPCMODES phase range and require the paid slot's original actor, owner epoch and
// item token before any native dispatch.
constexpr unsigned grenade_returned = 0x463501u;
constexpr unsigned grenade_catch_cancelled = 0x463502u;

constexpr unsigned summon_spell = 318u;
constexpr unsigned summon_look_event = 9u; // appended after kjfd::SaberPose
constexpr unsigned look_window_ms = 5000u;
constexpr unsigned summon_limit = 2u;
constexpr unsigned blade_colour_max = 10u;
constexpr char ward_slot[] = "tutaminis_front_ward";
}
