#pragma once
#include "../../protocol/kja_enemy_devices_ENEMYAI08_v001.h"
#include "playdroid_native_DROIDWHEEL01_v001.h"
// Reuses PLAYDROID01's exact-image native inventory/property/CanUse APIs and DROIDWHEEL01's direct
// QueueItemSpellActions ABI. NPC dispatch qualification is incomplete; [enemyai08] devices remains 0. No pointer
// survives a call.
namespace kja_e08_native {
inline bool faulted = false;
inline int equipped(uintptr_t c, kja_e08::Item (&out)[32], bool hkRocket = false, bool expanded53 = false) {
    if (faulted || !c) return 0;
    __try {
        using kja_cb_native::field;
        int count = 0;
        uint32_t seen[20]{};
        int ns = 0;
        const auto inv = field<uintptr_t>(c, 0x1150);
        if (!inv) return 0;
        for (unsigned slot = 0; slot < 20 && count < 32; ++slot) {
            const auto it = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x6d0620)(inv, 1u << slot);
            if (!it) continue;
            const auto id = field<uint32_t>(it, 0x14);
            bool duplicate = false;
            for (int j = 0; j < ns; ++j) duplicate |= seen[j] == id;
            if (duplicate) continue;
            seen[ns++] = id;
            for (unsigned p = 0; p < 256 && count < 32; ++p) {
                const auto prop = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x604260)(it, int(p));
                if (!prop) break;
                if (field<uint16_t>(prop, 0) != 10) continue;
                const auto spell = field<uint16_t>(prop, 2);
                const auto family = kja_e08::family(spell);
                if (family == kja_e08::NoFamily && !(hkRocket && spell == 190)) continue;
                if (!expanded53 && kja_e08::expanded(family)) continue;
                const uint8_t sub = field<uint8_t>(prop, 17);
                const auto cost = field<uint16_t>(prop, 6);
                if (!field<uint8_t>(prop, 12) || (sub != 255 && !(field<uint32_t>(it, 0x2d4) & (1u << (sub & 31)))))
                    continue;
                const auto uses = reinterpret_cast<uint16_t(__thiscall*)(uintptr_t, uint8_t)>(0x603b50)(it, uint8_t(p));
                if (cost != 7 && cost != 13 && !uses) continue;
                if (!reinterpret_cast<bool(__thiscall*)(uintptr_t, uintptr_t, int, int)>(0x5d2f80)(c, it, 0, 0))
                    continue;
                out[count++] = {id, p, spell, true};
            }
        }
        return count;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return 0;
    }
}
inline bool dispatch(uintptr_t c, const kja_e08::Item& wanted, uint32_t target, bool hkRocket = false,
                     bool expanded53 = false) {
    // Re-enumerate live equipment after ownership release: charge depletion, transfers, upgrades and changed property
    // indices invalidate the request.
    kja_e08::Item current[32]{};
    const int n = equipped(c, current, hkRocket, expanded53);
    bool found = false;
    for (int i = 0; i < n; ++i)
        found |= current[i].item == wanted.item && current[i].property == wanted.property &&
                 current[i].spell == wanted.spell;
    if (!found || faulted) return false;
    __try {
        return reinterpret_cast<kja_droidwheel_exec::Queue>(0x5648d0)(c, wanted.item, wanted.property, 0, 0.f, 0.f, 0.f,
                                                                      target, 0, 0, 0, 1) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
}
