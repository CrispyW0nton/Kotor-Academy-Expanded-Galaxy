#pragma once
#include "../../protocol/kja_equipment_v001.h"
#include "../../protocol/kja_baton_BATON01_runtime_v001.h"
#include "blade_native_STANCE01_v003.h"
// Exact-executable gate and game-thread scheduling belong to bridge_v004. No game writes, cached creature pointers,
// hooks or item resource loads here.
namespace kja_equip {
// (R16 item 3): JA reach of the Stun_Baton family (plasma torch, stun batons: baseitems row 1, weaponwield 1). 0 =
// kja_vibro's 40 units (c009). [kja] baton_blade_mm; 331 = the w_stunbaton_005 model beyond rhand (~12 JA units).
inline uint32_t baton_blade_mm = 0;
// [kja] saber_mv_colours=1 publishes each lightsaber's ModelVariation and blade colour (0 = off: JA keeps DEFAULT =
// blue and the class .sab, exactly as before).
inline bool saber_mv_colours = false;
inline kja_equipped_weapon empty_weapon() {
    kja_equipped_weapon w{};
    w.object_id = KJA_ITEM_NONE;
    w.base_item = KJA_BASE_NONE;
    return w;
}
inline bool weapon(uintptr_t inventory, uint32_t slot, kja_equipped_weapon& w, kja_baton::Row* row = nullptr) {
    using GetSlot = uintptr_t(__thiscall*)(void*, uint32_t);
    using GetBase = uintptr_t(__thiscall*)(void*);
    w = empty_weapon();
    if (row) *row = {};
    uintptr_t item = reinterpret_cast<GetSlot>(0x006d0620)(reinterpret_cast<void*>(inventory), slot);
    if (!item) return true;
    uintptr_t base = reinterpret_cast<GetBase>(0x006d6e30)(reinterpret_cast<void*>(item));
    if (!base) return false;
    w.object_id = *reinterpret_cast<uint32_t*>(item + 0x14);
    w.base_item = *reinterpret_cast<uint32_t*>(item + 0xc);
    w.weapon_class = kja_classify_weapon(w.base_item, *reinterpret_cast<uint8_t*>(base + 0xac),
                                         *reinterpret_cast<uint8_t*>(base + 8), *reinterpret_cast<uint8_t*>(base + 9),
                                         *reinterpret_cast<uint8_t*>(base + 0x1a));
    // Copy semantics from the SAME resolved effective row; no new call.
    if (row)
        *row = {w.object_id,
                w.base_item,
                *reinterpret_cast<uint8_t*>(base + 0xac),
                *reinterpret_cast<uint8_t*>(base + 8),
                *reinterpret_cast<uint8_t*>(base + 9),
                *reinterpret_cast<uint8_t*>(base + 0x1a)};
    // Crystal property layout has not been qualified. DEFAULT is explicitly blue on JA; short/staff length comes from
    // their .sab definitions, never a guess. K2 draws a lightsaber by ModelVariation (item+0x2A4, filled from the UTI
    // by LoadFromTemplate
    // 0x00601740; model = GetModelResRef 0x006D5000 "%s_%03d"), so the same byte gives JA the blade colour and, for
    // the KJA MV block, the JKA hilt. Read inside read's __try like every other field here.
    if (saber_mv_colours &&
        (w.weapon_class == KJA_W_SABER || w.weapon_class == KJA_W_SHORT || w.weapon_class == KJA_W_STAFF)) {
        const uint32_t mv = *reinterpret_cast<uint8_t*>(item + 0x2a4);
        w.color = KJA_COLOR_PACK(kja_saber_mv_colour(w.weapon_class, mv), mv);
    }
    return true;
}
inline void read_form(uintptr_t creature, kja_loadout& e) {
    kja_set_form(&e, 0, 0);
    // Called only from the exact-EXE-gated game-thread reader. The creature is resolved anew by player every frame. No
    // native writes or pointer cache.
    __try {
        const uint32_t raw = *reinterpret_cast<const uint32_t*>(creature + 0x1110);
        using SaberEligible = int(__thiscall*)(void*);
        const int eligible = reinterpret_cast<SaberEligible>(0x005763e0)(reinterpret_cast<void*>(creature));
        kja_set_form(&e, raw, KJA_FORM_READ_VALID | (eligible ? KJA_FORM_SABER_ELIGIBLE : 0));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        kja_set_form(&e, 0, 0);
    }
}
inline bool read(uintptr_t creature, uint32_t id, kja_loadout& e, kja_baton::Observation* observed = nullptr) {
    if (observed) *observed = {};
    kja_baton::Observation local{};
    e = {};
    e.tag = KJA_EQUIP_TAG;
    e.player_id = id;
    e.right = e.left = e.spare_right = e.spare_left = empty_weapon();
    __try {
        uintptr_t inv = *reinterpret_cast<uintptr_t*>(creature + 0x1150);
        uintptr_t stats = *reinterpret_cast<uintptr_t*>(creature + 0x1198);
        if (!inv || !stats) return false;
        const auto sex = *reinterpret_cast<uint8_t*>(stats + 0x64);
        e.gender = sex == 0 ? KJA_SEX_MALE : sex == 1 ? KJA_SEX_FEMALE : KJA_SEX_UNKNOWN;
        if (!weapon(inv, 0x10, e.right, &local.hands[0]) || !weapon(inv, 0x20, e.left, &local.hands[1]) ||
            !weapon(inv, 0x40000, e.spare_right, &local.hands[2]) ||
            !weapon(inv, 0x80000, e.spare_left, &local.hands[3]))
            return false;
        e.flags = KJA_EQUIP_VALID | KJA_EQUIP_ACTIVE_NORMALIZED;
        // Single right-hand saber only; native loaded resources preserve Override precedence.
        if ((e.right.weapon_class == KJA_W_SABER || e.right.weapon_class == KJA_W_SHORT) &&
            e.left.weapon_class == KJA_W_NONE)
            e.right.blade_length_mm = kja_stance_length::equipped(e.right.object_id);
        // JA ConfigureBlade/STANCE01 apply a published length to any WP_SABER blade (lengthMax = mm * .036).
        if (baton_blade_mm) {
            if (e.right.weapon_class == KJA_W_MELEE && e.right.base_item == 1) e.right.blade_length_mm = baton_blade_mm;
            if (e.left.weapon_class == KJA_W_MELEE && e.left.base_item == 1) e.left.blade_length_mm = baton_blade_mm;
        }
        read_form(creature, e);
        if (observed) {
            local.actor = id;
            local.area = *reinterpret_cast<uint32_t*>(creature + 0x90);
            local.valid = true;
            *observed = local;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        e.flags = 0;
        return false;
    }
}
inline void publish(kja_k2_block& output, kja_loadout next) {
    kja_loadout old{};
    kja_get_loadout(&output, &old);
    next.revision = old.revision;
    if (memcmp(&old, &next, sizeof(next)) != 0) {
        if (++next.revision == 0) ++next.revision;
    }
    kja_put_loadout(&output, &next);
}
}
