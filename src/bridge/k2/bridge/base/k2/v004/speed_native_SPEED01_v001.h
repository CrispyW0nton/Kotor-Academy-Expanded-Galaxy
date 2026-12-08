#pragma once
// Reads the K2 player's native movement factor and active Force Speed tier for JA. v1 = movement multiplier only. Game
// thread only; every call re-resolves the player under SEH and keeps no pointer; a fault latches SPEED01 off. Evidence
// (retail EXE sha256 306f3cf9..., disassembly; C = code or bytes read, I = inferred).
//   0x00576610 CSWSCreature::GetMovementRateFactor thiscall(int) ret 4 -> float: fld [ecx+0x112C], +0.1 for feat 0xC3 when
//     the arg != 0, clamp .125..1.5 (C). Called with 1 like GetRunRate 0x00576100 and the walk-rate helper, so mods that
//     grant feat 195 match K2's own movement (CHALLENGE). Covers Force Speed (type 28, +99 -> 199%), Haste (41 -> 150).
//     MovementSpeedDecrease (29) and Slow (42 -> 50%): apply 0x0059E970 / 0x0059EB80, remove rebuild 0x0059EA10 (C).
//   object+0x148 CGameEffect** / +0x14C count (HasEffectType 0x0058BBE0) (C). CGameEffect +0x08 u16 type, +0x1C spell id
//     (HasSpellEffect 0x005476C0) (C); linked children get +0x1C via PropagateLinkedEffectProperties 0x005E5290 (C).
//   k_sp1_generic.ncs: Burst (8) / Knight (34) / Master (37) all apply EffectMovementSpeedIncrease(99) (C) -> factor 1.5.
#include <windows.h>
#include <cwchar>
#include "combat_native_CB01_v001.h"
#include "../../protocol/kja_speed_SPEED01_v001.h"
namespace kja_speed_native {
using kja_cb_native::field;
struct Config {
    bool enabled = true;
    uint16_t spell[8]{8, 34, 37}; // spells.2da rows ([kja] speed01_spells; Override rows are data, rule 8)
    uint8_t tier[8]{1, 2, 3};
    int n = 3;
};
struct Sample {
    bool valid = false;
    float factor = 1.f;
    uint32_t tier = 0, spell = 0;
};
inline bool faulted = false;
inline uint32_t faults = 0;

// "8:1,34:2,37:3" -> rows and tiers. Malformed text keeps the defaults.
inline void parse(const wchar_t* text, Config& c) {
    Config d = c;
    d.n = 0;
    const wchar_t* p = text;
    while (p && *p && d.n < 8) {
        wchar_t* e = nullptr;
        const unsigned long s = wcstoul(p, &e, 10);
        if (e == p || *e != L':' || s > 0xffff) break;
        p = e + 1;
        const unsigned long t = wcstoul(p, &e, 10);
        if (e == p || t < 1 || t > 3) break;
        d.spell[d.n] = uint16_t(s);
        d.tier[d.n] = uint8_t(t);
        ++d.n;
        p = e;
        while (*p == L',' || *p == L' ') ++p;
    }
    if (d.n) c = d;
}
inline Sample read(const Config& cfg) {
    Sample s;
    if (!cfg.enabled || faulted) return s;
    __try {
        const uintptr_t srv = kja_cb_native::server();
        if (!srv) return s;
        const uint32_t id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(srv); // GetPlayerCreatureId
        const uintptr_t c = id != 0x7f000000u ? kja_cb_native::creature(srv, id) : 0;
        if (!c) return s;
        float f = reinterpret_cast<float(__thiscall*)(uintptr_t, int)>(0x576610)(c, 1); // native, clamped
        if (!(f > 0.f && f < 100.f)) f = 1.f;                                           // garbage/NaN: neutral
        s.factor = f < .125f ? .125f : f > 1.5f ? 1.5f : f;
        s.valid = true;
        const int n = field<int>(c, 0x14c);
        const uintptr_t list = field<uintptr_t>(c, 0x148);
        if (n <= 0 || n > 4096 || !list) return s;
        for (int i = 0; i < n; ++i) {
            const uintptr_t e = field<uintptr_t>(list, unsigned(i) * 4);
            if (!e || field<uint16_t>(e, 8) != 28) continue;
            const uint32_t spell = field<uint32_t>(e, 0x1c);
            uint32_t tier = 0;
            for (int k = 0; k < cfg.n; ++k)
                if (cfg.spell[k] == spell) tier = cfg.tier[k];
            if (tier > s.tier) {
                s.tier = tier;
                s.spell = spell;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        ++faults;
        s = Sample{};
    }
    return s;
}
} // namespace kja_speed_native
