/*
 * kja_footstep_FOOTSTEP01_v001.h - FOOTSTEP01 v001 (Claude 2026-10-08): JA foot contacts -> K2 PlayFootstep.
 * Director 2026-10-07: "fix it the same way, i dont hear them in game" (human/player footsteps in JKA mode).
 *
 * JA decides WHEN a foot lands (its own AEV_FOOTSTEP anim events, plus the EV_FALL_* landings); K2 decides WHAT it
 * sounds like (CSWCCreature::PlayFootstep 0x00765E90: appearance.footsteptype, K2 walkmesh surface, 3D, stealth).
 *
 * Transport: kja_pose_block_v2.reserved[0] (offset 88) of each pose slot, unused by every v013 reader and writer and
 * zeroed by both JA writers, so kja_pose_v2.h and the mapping ABI are unchanged. An old JA writes 0 (no tag) and an old
 * K2 ignores the word.
 *   bits  0-15  event count for this slot (+1 per forwarded event, steps and landings), wraps
 *   bits 16-19  kind of the latest event (Kind)
 *   bits 20-23  landing count for this slot (mod 16), so K2 can let a landing through while standing still
 *   bits 24-31  capability tag 0xF5
 * Pure: no Windows, no engine headers. Included by the JA game DLL (x64) and the K2 bridge + tests (x86).
 */
#ifndef KJA_FOOTSTEP_FOOTSTEP01_V001_H
#define KJA_FOOTSTEP_FOOTSTEP01_V001_H

#include <stddef.h>
#include <stdint.h>
#include "kja_pose_v2.h"

namespace kja_footstep {

constexpr uint32_t Tag = 0xF5u;
enum Kind : uint32_t { K_NONE = 0, K_L = 1, K_R = 2, K_HEAVY_L = 3, K_HEAVY_R = 4, K_LAND = 5 };

inline const char* kind_name(uint32_t k) {
    switch (k) { case K_L: return "L"; case K_R: return "R"; case K_HEAVY_L: return "heavyL"; case K_HEAVY_R: return "heavyR";
                 case K_LAND: return "land"; default: return "none"; }
}

struct Word { bool tagged = false; uint16_t count = 0; uint32_t kind = K_NONE; uint8_t lands = 0; };

constexpr uint32_t encode(uint16_t count, uint32_t kind, uint8_t lands) {
    return (Tag << 24) | (uint32_t(lands & 0xFu) << 20) | ((kind & 0xFu) << 16) | uint32_t(count);
}
inline Word decode(uint32_t w) {
    Word d;
    d.tagged = (w >> 24) == Tag;
    if (!d.tagged) return d;
    d.count = uint16_t(w & 0xFFFFu); d.kind = (w >> 16) & 0xFu; d.lands = uint8_t((w >> 20) & 0xFu);
    return d;
}

// JA side: one counter per pose slot (0 = player, i + 1 = KJA_NpcSlotOfNumber() == i).
struct Counter { uint16_t count = 0; uint32_t kind = K_NONE; uint8_t lands = 0; };
inline void note(Counter& c, uint32_t kind) {
    c.count = uint16_t(c.count + 1u);
    c.kind = kind & 0xFu;
    if (kind == K_LAND) c.lands = uint8_t((c.lands + 1u) & 0xFu);
}
inline uint32_t word(const Counter& c) { return encode(c.count, c.kind, c.lands); }

// JA footstepType_t (bg_public.h: FOOTSTEP_R=0, FOOTSTEP_L, FOOTSTEP_HEAVY_R, FOOTSTEP_HEAVY_L) -> Kind.
inline uint32_t from_ja(int ja_type) {
    switch (ja_type) { case 0: return K_R; case 1: return K_L; case 2: return K_HEAVY_R; case 3: return K_HEAVY_L; default: return K_NONE; }
}

#if defined(__cplusplus)
static_assert(offsetof(kja_pose_block_v2, reserved) == 88, "FOOTSTEP01 word = pose v2 reserved[0] at offset 88");
static_assert(offsetof(kja_pose_block_v2, bones) == 96, "FOOTSTEP01 reads the 96-byte block header only");
static_assert(sizeof(kja_pose_block_v2) == 1888, "pose v2 layout unchanged");
#endif

} // namespace kja_footstep

#endif /* KJA_FOOTSTEP_FOOTSTEP01_V001_H */
