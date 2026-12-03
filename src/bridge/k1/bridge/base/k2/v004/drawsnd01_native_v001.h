#pragma once

#include "drawsnd01_policy_v001.h"

namespace kja_drawsnd01 {
// Same executable gate, dispatch trampoline and game thread used by saber mirroring.
inline bool powered_melee(const kja_equipped_weapon& weapon) {
    if (weapon.weapon_class != KJA_W_MELEE && weapon.weapon_class != KJA_W_MELEE_STAFF)
        return false;
    if (weapon.object_id == KJA_ITEM_NONE || weapon.base_item == KJA_BASE_NONE ||
        !kja_saber_gate::original)
        return false;
    __try {
        const auto base = kja_vfx_native::base(weapon.base_item);
        return base && native_power(true, kja_vfx_native::at<int>(base, 0x90));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool same_item(uintptr_t item, const kja_equipped_weapon& weapon) {
    if (!item) return false;
    __try {
        return kja_vfx_native::item(kja_vfx_native::client(), weapon.object_id) == item &&
               kja_vfx_native::at<uint32_t>(item, 0x0c) == weapon.base_item;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// The engine chooses the sound from the effective base-item row and positions
// it on the item. It also checks whether its own transition has already run.
inline bool set_power(uintptr_t item, int want, bool edge) {
    if (!kja_saber_gate::original) return false;
    __try {
        kja_saber_gate::bridge_call = true;
        const bool quiet = !edge || kja_saber_gate::force_quiet;
        kja_saber_gate::original(item, want, 1, int(edge), int(quiet));
        kja_saber_gate::bridge_call = false;
        return !quiet && kja_vfx_native::at<int>(item, 0x19c) == want;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        kja_saber_gate::bridge_call = false;
        return false;
    }
}
}
