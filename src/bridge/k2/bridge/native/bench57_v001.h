#pragma once
// The hosted-K1 Upgrade Workbench lists every eligible item. Otherwise it maps baseitems itemtype: 0-2 Melee, 3-5
// Ranged, 31-38 Armor, 39-41 Lightsaber. Its only callers are the workbench GUIs (CSWGuiUpgradeSelection /
// CSWGuiUpgradeItemSelect). K1 weapon templates and every existing K1 instance carry tier 0, so the bench hides them.
// Melee / Ranged tabs filter by itemtype. The upgrade screen enables a component when component tier <= item tier; K1
// upgrade items are tier 0, so a tier-0 item takes every K1 upgrade. Fix: in the K1 campaign only, NOP the jle so the
// category comes from itemtype alone. No save or template is edited: existing saves and fresh pickups list alike.
// [bench57] enabled=0 turns it off.
#include <windows.h>
#include <cstdint>
#include <cstring>

namespace kja_bench57 {
inline const char* reason = "not_run";
inline bool installed = false;

inline const char* install(bool k1Campaign, bool enabled) {
    if (installed) return reason;
    if (!k1Campaign) return reason = "not_k1";
    if (!enabled) return reason = "disabled";
    auto* site = reinterpret_cast<uint8_t*>(0x6076E7);
    const uint8_t before[6] = {0x0f, 0x8e, 0x8f, 0x00, 0x00, 0x00};
    const uint8_t around[7] = {0x83, 0xb8, 0xf0, 0x02, 0x00, 0x00, 0x00}; // cmp dword [eax+0x2f0],0
    const uint8_t after[6] = {0x90, 0x90, 0x90, 0x90, 0x90, 0x90};
    __try {
        if (!std::memcmp(site, after, 6) && !std::memcmp(site - 7, around, 7)) {
            installed = true;
            return reason = "already";
        }
        if (std::memcmp(site, before, 6) || std::memcmp(site - 7, around, 7)) return reason = "bytes_differ";
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return reason = "unreadable";
    }
    DWORD old = 0;
    if (!VirtualProtect(site, 6, PAGE_EXECUTE_READWRITE, &old)) return reason = "protect_failed";
    std::memcpy(site, after, 6);
    VirtualProtect(site, 6, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 6);
    installed = true;
    return reason = "ok";
}
// The slot view shows an installed upgrade only when its tier <= the item's (cmp eax,[ebp-0x14c] / jg at 0x8CC8FE).
// KOTOR I upgrades carry UpgradeLevel 1-4 and KOTOR I items are tier 0, so every real K1 upgrade was refused. K1
// campaign only: both jg -> NOP (KOTOR I had no upgrade tiers). [bench57] upgrades=0 turns it off.
inline const char* upgrades = "not_run";
inline bool upgrades_installed = false;
inline const char* install_upgrades(bool k1Campaign, bool enabled) {
    if (upgrades_installed) return upgrades;
    if (!k1Campaign) return upgrades = "not_k1";
    if (!enabled) return upgrades = "disabled";
    static const uintptr_t at[2] = {0x8CF52D, 0x8CC8FE};
    static const uint8_t cmp_list[6] = {0x3b, 0x85, 0xd0, 0xfe, 0xff, 0xff}; // cmp eax,[ebp-0x130]
    static const uint8_t cmp_slot[6] = {0x3b, 0x85, 0xb4, 0xfe, 0xff, 0xff}; // cmp eax,[ebp-0x14c]
    static const uint8_t jg_list[2] = {0x7f, 0x20}, jg_slot[2] = {0x7f, 0x43}, nop2[2] = {0x90, 0x90};
    const uint8_t* cmps[2] = {cmp_list, cmp_slot};
    const uint8_t* jgs[2] = {jg_list, jg_slot};
    int done = 0;
    __try {
        for (int i = 0; i < 2; ++i) {
            const auto* p = reinterpret_cast<const uint8_t*>(at[i]);
            if (std::memcmp(p - 6, cmps[i], 6)) return upgrades = "bytes_differ";
            if (!std::memcmp(p, nop2, 2)) {
                ++done;
                continue;
            }
            if (std::memcmp(p, jgs[i], 2)) return upgrades = "bytes_differ";
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return upgrades = "unreadable";
    }
    if (done == 2) {
        upgrades_installed = true;
        return upgrades = "already";
    }
    for (int i = 0; i < 2; ++i) {
        auto* p = reinterpret_cast<uint8_t*>(at[i]);
        if (!std::memcmp(p, nop2, 2)) continue;
        DWORD old = 0;
        if (!VirtualProtect(p, 2, PAGE_EXECUTE_READWRITE, &old)) return upgrades = "protect_failed";
        std::memcpy(p, nop2, 2);
        VirtualProtect(p, 2, old, &old);
        FlushInstructionCache(GetCurrentProcess(), p, 2);
    }
    upgrades_installed = true;
    return upgrades = "ok";
}
} // namespace kja_bench57
