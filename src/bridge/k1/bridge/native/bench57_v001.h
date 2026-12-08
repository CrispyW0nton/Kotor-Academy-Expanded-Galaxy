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
} // namespace kja_bench57
