// JKA acrobatics level for the K2-controlled player.
//
// Why: JKA ties every wall move to FP_LEVITATION (wall run / wall flips need Force Jump 2, wall jump / run-up flip /
// staff butterfly need 3). VERT01 deliberately keeps the Force Jump HEIGHT low (feats, Jedi base 1, global cap 2),
// which silently removed all wall acrobatics. WALLACRO01 carries a separate acrobatics level so height and acrobatics
// are gated independently.
//   acro = 0 when the actor has no Force Jump (jump rank 0: "none = a normal jump")
//   acro = min(max(jump_rank, base), caps) otherwise; base applies to Jedi (force-user) classes only
// caps = min([global] max_acrobatics_level, module max_acrobatics_level) from kja_jump_rules.ini.
//
// Wire: no struct or version change. The acrobatics level rides in spare FP02 Request.flags bits: 0x100 = WALLACRO01
// present, bits 9-10 = level 0..3. Pre-WALLACRO01 JA DLLs ignore the bits; a WALLACRO01 JA DLL paired with an older
// bridge sees no present bit and keeps the stock JKA tie.
#pragma once
#include <stdint.h>
#include <algorithm>
#include <cmath>
namespace kja_acro {
constexpr uint32_t flag_present = 0x100u, level_shift = 9u, level_mask = 0x600u;
constexpr uint32_t default_base = 3u; // [kja] force_user_acrobatics_level (kja_bridge.ini)
struct Caps {
    uint32_t global_cap = 3, module_cap = 2;
}; // code defaults when kja_jump_rules.ini has no acrobatics keys
inline bool valid(const Caps& c) {
    return c.global_cap <= 3 && c.module_cap <= 3;
}
inline uint32_t cap(const Caps& c) {
    return valid(c) ? (std::min)(c.global_cap, c.module_cap) : 0u;
}
inline uint32_t rank(uint32_t jump_rank, bool force_user, uint32_t base, const Caps& c) {
    if (!jump_rank || jump_rank > 3 || !valid(c)) return 0;
    uint32_t r = jump_rank;
    if (force_user && base <= 3) r = (std::max)(r, base);
    return (std::min)(r, cap(c));
}
inline uint32_t pack(uint32_t flags, uint32_t level) {
    return (flags & ~(flag_present | level_mask)) | flag_present | ((level <= 3 ? level : 0u) << level_shift);
}
inline bool present(uint32_t flags) {
    return (flags & flag_present) != 0;
}
inline uint32_t level(uint32_t flags) {
    return (flags & level_mask) >> level_shift;
}
// JA side. NPCs and pre-WALLACRO01 bridges keep the stock JKA rule (acrobatics = Force Jump level).
inline int effective(bool managed_player, bool is_present, uint32_t acro_level, int levitation) {
    if (!managed_player || !is_present) return levitation;
    if (levitation <= 0 || acro_level > 3) return 0; // no Force Jump this frame: no Force acrobatics
    return int(acro_level);
}
// Reach guard for the height-gaining level-3 moves (wall jump, run-up wall flip): their apex may not rise more above
// the last ground height than the module's capped Force jump could (forceJumpHeightMax[cap]).
inline bool reach_ok(float apex_z, float ground_z, float reach_units) {
    return reach_units > 0 && apex_z - ground_z <= reach_units;
}
// Upward speed allowed so that the apex z + vz^2/(2g) stays within ground_z + reach_units (JA units, gravity > 0).
inline float clamp_up(float z, float vz, float ground_z, float reach_units, float gravity) {
    if (!(gravity > 0) || !(reach_units > 0)) return vz < 0 ? vz : 0.f;
    const float room = ground_z + reach_units - z;
    if (!(room > 0)) return vz < 0 ? vz : 0.f;
    const float limit = std::sqrt(2.f * gravity * room);
    return vz < limit ? vz : limit;
}
} // namespace kja_acro
