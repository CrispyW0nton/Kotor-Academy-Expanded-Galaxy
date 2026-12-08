// Acrobatics feat chain for the K2-controlled player. Pure: shared by the K2 bridge (x86) and JA (x64).
//
// Three appended feat.2da rows, resolved at runtime by unique label (never a row number).
//   KJA_ACROBATICS level 1 acrobatics tier 2: wall run + flip-off, side wall flips, back flip off a wall
//   KJA_ACROBATICS_ADVANCED level 6 tier 3: run-up wall flip, wall rebound/kick-off; the Force-speed dodge (DODGE01)
//   KJA_ACROBATIC_STRIKES level 12 saber jump specials (flip-over strike, DFA, dual/staff jump attacks, staff back-flip)
// The feats add no d20 numbers. Jump HEIGHT stays with the native Force Jump feats (VERT01).
//
// Formula (replaces the WALLACRO01 force_user_acrobatics_level=3 hack).
//   tier = Advanced ? 3: Acrobatics ? 2: 0 (0 on any failed GetHasFeat: fail closed to the base tier)
//   acro = jump_rank == 0 ? 0: min(max(jump_rank, force_user ? Base: 0, tier), caps)
//   base = [kja] force_user_acrobatics_level, default 1 with FEATS02 (every Jedi keeps the stock level-1 moves)
//   caps = min([global], module) max_acrobatics_level (WALLACRO01, unchanged)
//   override = [kja] acrobatics_override 1..3 replaces max(...)
//
// Wire: no struct or version change. Spare FP02 Request.flags bits beside WALLACRO01 0x100 / 0x600.
//   0x0800 FEATS02 present 0x1000 strikes 0x2000 evasive (Acrobatics/Advanced/Uncanny Dodge 56/57/Evasion 125)
//   0x4000 advanced (owns Advanced Acrobatics and has Force jump) 0x8000 reserved for the S2 tumble bit
// A pre-FEATS02 JA DLL ignores the bits. A FEATS02 JA DLL with an older bridge sees no present bit and keeps the
// WALLACRO01 / stock behaviour (strike gates follow FP_LEVITATION; dodge eligibility from JA state only).
#pragma once
#include <stdint.h>
#include <algorithm>
#include "kja_acro_WALLACRO01_v001.h"
#include "kja_module_core_MOD01b_v001.h"
namespace kja_feats02 {
constexpr const char* label_acro = "KJA_ACROBATICS";
constexpr const char* label_advanced = "KJA_ACROBATICS_ADVANCED";
constexpr const char* label_strikes = "KJA_ACROBATIC_STRIKES";
// Native rows: Uncanny Dodge 1/2 (Scout 4/7), Evasion (Scout 6).
constexpr int feat_uncanny_dodge_1 = 56, feat_uncanny_dodge_2 = 57, feat_evasion = 125;
constexpr uint32_t default_base = 1u;
constexpr uint32_t flag_present = 0x800u, flag_strikes = 0x1000u, flag_evasive = 0x2000u, flag_advanced = 0x4000u,
                   flag_tumble = 0x8000u;
constexpr uint32_t flag_mask = flag_present | flag_strikes | flag_evasive | flag_advanced | flag_tumble;
static_assert((flag_mask & (kja_acro::flag_present | kja_acro::level_mask)) == 0,
              "FEATS02 bits never alias WALLACRO01 0x100/0x600");
static_assert((flag_mask & 7u) == 0, "FEATS02 bits never alias FP02 Enabled/NativeValidated/CostCommitted");
struct Feats {
    bool ok = false, acro = false, advanced = false, strikes = false, uncanny = false, evasion = false;
};
enum Source { SrcOff = 0, SrcFeat, SrcOverride, SrcFail };
inline const char* source_name(Source s) {
    return s == SrcFeat ? "feat" : s == SrcOverride ? "override" : s == SrcFail ? "fail" : "off";
}
inline uint32_t tier(const Feats& f) {
    return !f.ok ? 0u : f.advanced ? 3u : f.acro ? 2u : 0u;
}
inline bool override_valid(int level) {
    return level >= 1 && level <= 3;
}
// Campaign modules always use owned feats and native Force Jump; an empty/unknown module is closed.
inline int arena_override(int requested, const char* module) {
    if (!override_valid(requested) || !module) return 0;
    return kja_modb::arena_module(module) ? requested : 0;
}

inline uint32_t rank(uint32_t jump_rank, bool force_user, uint32_t base, const Feats& f, const kja_acro::Caps& c,
                     int override_level) {
    if (!jump_rank || jump_rank > 3 || !kja_acro::valid(c)) return 0;
    uint32_t r = jump_rank;
    if (override_valid(override_level))
        r = uint32_t(override_level);
    else {
        if (force_user && base <= 3) r = (std::max)(r, base);
        r = (std::max)(r, tier(f));
    }
    return (std::min)(r, kja_acro::cap(c));
}
inline Source source(const Feats& f, int override_level) {
    return override_valid(override_level) ? SrcOverride : f.ok ? SrcFeat : SrcFail;
}
inline bool strikes(const Feats& f, uint32_t jump_rank, uint32_t acro) {
    return f.ok && f.strikes && jump_rank > 0 && acro >= 2;
}
inline bool evasive(const Feats& f) {
    return f.ok && (f.acro || f.advanced || f.uncanny || f.evasion);
}
inline bool advanced(const Feats& f, uint32_t jump_rank) {
    return f.ok && f.advanced && jump_rank > 0;
}
// Bridge: the bits for one frame. The force gate drops strikes/advanced again when it zeroes the jump rank.
inline uint32_t bits(const Feats& f, uint32_t jump_rank, uint32_t acro) {
    return flag_present | (strikes(f, jump_rank, acro) ? flag_strikes : 0u) | (evasive(f) ? flag_evasive : 0u) |
           (advanced(f, jump_rank) ? flag_advanced : 0u);
}
inline uint32_t merge(uint32_t flags, uint32_t feat_bits, uint32_t jump_rank) {
    if (!jump_rank) feat_bits &= ~(flag_strikes | flag_advanced);
    return (flags & ~flag_mask) | (feat_bits & (flag_present | flag_strikes | flag_evasive | flag_advanced));
}
struct Wire {
    bool present = false, strikes = false, evasive = false, advanced = false;
};
inline Wire unpack(uint32_t flags) {
    Wire w;
    if (!(flags & flag_present)) return w;
    w.present = true;
    w.strikes = (flags & flag_strikes) != 0;
    w.evasive = (flags & flag_evasive) != 0;
    w.advanced = (flags & flag_advanced) != 0;
    return w;
}
// JA: level for the bg_panimate saber jump-special gates (stock: FP_LEVITATION > FORCE_LEVEL_1). NPCs, older bridges
// (no WALLACRO01 or no FEATS02 bit): the stock value. No Force jump this frame: 0.
inline int strike_level(bool managed_player, bool acro_present, const Wire& w, uint32_t acro_level, int levitation) {
    if (!managed_player || !acro_present || !w.present) return levitation;
    if (levitation <= 0 || acro_level > 3) return 0;
    return (std::max)(levitation, w.strikes && acro_level >= 2 ? int(acro_level) : 0);
}
} // namespace kja_feats02
