#pragma once
// 13n cause (live.log 01:00:21-01:00:33, stasis on 000000f5): half of the player's contacts were TEMPO01
// "tempo-defended" (no K2 roll), and TEMPO01 presents a no-token contact as MISS + BLADE_DEFENDER, i.e. a K2 FX01 parry
// (parry sparks, both parry sounds, SABERVFX03 / CLASH13M parry flash) plus the JA CB02 bounce off the frozen lit
// blade.
//
// While K2 says a creature is helpless - the ENEMY01 / STUN01 / FORCEPWR13J effect word of that creature: HELPLESS
// (stun, paralysis, stasis, sleep), CHOKED, FEARED (horror / fear), KNOCKDOWN, Whirl (Force Whirlwind) - a melee
// contact on it.
//  - goes to K2's own attack roll when it is the player's or a companion's outgoing contact (no TEMPO01 defended
//    verdict; K2 decides hit, miss and damage; nothing is forced, no damage is added) [kja] stunblock13o_tempo_roll.
//  - never presents as a parry: a K2 miss plays no FX01 parry / dodge reaction, parry sparks, parry sounds or
//    SABERVFX03 / CLASH13M saber contact, and the published verdict carries no BLADE_DEFENDER / K2_PARRY flag (JA
//    proxies glance) [kja] stunblock13o_quiet_miss.
// The guard is read fresh for every contact: normal tempo and parry presentation return with K2's next frame after it
// clears. Bridge game thread only. [kja] stunblock13o=0 restores 13n exactly. Log: one "STUNBLOCK13O k2 target=" line
// per change of a contacted target's guard, plus the config line.
#include <windows.h>
#include <cstdint>
#include "../../protocol/kja_combat_CB01_v001.h"
namespace kja_stunblock13o {
// The NPC effect word bits (static_assert'ed against ENEMY01 / STUN01 / FORCEPWR13J in the compiled root).
constexpr uint32_t Knockdown = 1u, Helpless = 2u, Feared = 16u, Choked = 32u, Whirl = 128u;
constexpr uint32_t GuardMask = Knockdown | Helpless | Feared | Choked | Whirl;
struct Config {
    bool enabled = true, tempo_roll = true, quiet_miss = true;
};
inline Config cfg;
inline uint32_t (*effects_of)(uint32_t id) =
    nullptr; // the creature's K2 effect word (ENEMY01 native detector); set in the root
inline void (*log)(const char*, ...) = nullptr;
inline uint32_t rolled = 0, quieted = 0, stripped = 0;
inline const char* name(uint32_t m) {
    if (m & Choked) return "choke";
    if (m & Helpless) return "stun/paralysis/stasis/sleep";
    if (m & Whirl) return "whirlwind";
    if (m & Feared) return "fear/horror";
    if (m & Knockdown) return "knockdown";
    return "none";
}
struct Seen {
    uint32_t id = 0, mask = 0;
    uint64_t tick = 0;
};
inline Seen seen[16];
inline void configure(const wchar_t* ini, void (*logger)(const char*, ...)) {
    log = logger;
    cfg.enabled = GetPrivateProfileIntW(L"kja", L"stunblock13o", 1, ini) != 0;
    cfg.tempo_roll = GetPrivateProfileIntW(L"kja", L"stunblock13o_tempo_roll", 1, ini) != 0;
    cfg.quiet_miss = GetPrivateProfileIntW(L"kja", L"stunblock13o_quiet_miss", 1, ini) != 0;
    for (auto& s : seen) s = Seen{};
    if (log)
        log("STUNBLOCK13O config v001 enabled=%d tempo_roll=%d quiet_miss=%d guard_mask=0x%x (stun/paralysis/stasis/sleep choke "
            "fear/horror knockdown whirlwind) rolls=k2",
            int(cfg.enabled), int(cfg.tempo_roll), int(cfg.quiet_miss), GuardMask);
}
// Guard bits of one melee contact's target, read fresh from K2. Logs once per change of that target's guard (on change
// only).
inline uint32_t helpless(uint32_t target, uint32_t attacker, bool incoming) {
    if (!cfg.enabled || !effects_of) return 0;
    const uint32_t m = effects_of(target) & GuardMask;
    Seen* hit = nullptr;
    Seen* old = &seen[0];
    for (auto& s : seen) {
        if (s.id == target && s.tick) {
            hit = &s;
            break;
        }
        if (s.tick < old->tick) old = &s;
    }
    if (!hit) {
        if (!m) return 0;
        hit = old;
        *hit = Seen{};
        hit->id = target;
    }
    if (hit->mask != m && log) {
        if (m)
            log("STUNBLOCK13O k2 target=%08x helpless=1 effect=%s mask=0x%x attacker=%08x dir=%s melee=k2_roll tempo=%s parry_fx=%s",
                target, name(m), m, attacker, incoming ? "IN" : "OUT", cfg.tempo_roll && !incoming ? "exempt" : "kept",
                cfg.quiet_miss ? "off" : "kept");
        else
            log("STUNBLOCK13O k2 target=%08x helpless=0 previous=%s restored=normal_defense rolled=%u quiet_misses=%u stripped=%u",
                target, name(hit->mask), rolled, quieted, stripped);
    }
    hit->mask = m;
    hit->tick = GetTickCount64();
    return m;
}
// TEMPO01 exemption: the player's / a companion's contact on a helpless target always reaches K2's roll.
inline bool roll_every(uint32_t guard, bool incoming) {
    if (!guard || incoming || !cfg.tempo_roll) return false;
    ++rolled;
    return true;
}
// A K2 miss (results 4..6) on a helpless target: no FX01 parry / dodge presentation.
inline bool quiet_miss(uint32_t guard, int result) {
    if (!guard || !cfg.quiet_miss || result < KJA_CB_MISS || result > 6) return false;
    ++quieted;
    return true;
}
// The published verdict of a contact on a helpless target names no blade defender and no K2 parry.
inline void strip(kja_cb_verdict& v, uint32_t guard) {
    if (!guard || !cfg.quiet_miss) return;
    const uint8_t before = v.flags;
    v.flags = uint8_t(v.flags & ~uint8_t(KJA_CB_VF_BLADE_DEFENDER | KJA_CB_VF_K2_PARRY));
    if (v.flags != before) ++stripped;
}
}
