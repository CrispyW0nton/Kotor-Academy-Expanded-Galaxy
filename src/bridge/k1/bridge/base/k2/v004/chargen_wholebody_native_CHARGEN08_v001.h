#pragma once
#include "chargen_wholebody_CHARGEN08_v001.h"
#include "items_native_IT01_v001.h"
#include "testkit_kit01_KIT01_v001.h"
#include "wholebody_preview_cleanup_WHOLEBODY_REACH01_v001.h"

namespace kja_wholebody_native {
using Equip = int(__thiscall*)(uintptr_t, uint32_t, uint32_t, int);
inline Equip original_equip = nullptr;
inline bool installed = false;
inline unsigned char equip_jump[9]{};
inline volatile LONG pending_actor = LONG(0x7f000000u);
inline volatile LONG pending_reason = 0;
inline bool entry_owned() {
    return installed && !memcmp(reinterpret_cast<const void*>(0x566650), equip_jump, 9);
}
// Plain arrays and scalars keep this leaf compatible with MSVC's SEH rules.
inline bool prepare_update(uintptr_t who, uintptr_t desired, uint8_t& mask, unsigned char (&copy)[60]) {
    __try {
        if (!who || !desired) return false;
        const auto current = *reinterpret_cast<const uintptr_t*>(who + 0x224);
        if (!current) return false;
        const auto from = *reinterpret_cast<const uint16_t*>(current + 0x18);
        const auto to = *reinterpret_cast<const uint16_t*>(desired + 0x18);
        const bool source = kja_wholebody::find(from) != nullptr, target = kja_wholebody::find(to) != nullptr;
        mask = kja_wholebody::update_mask(source, target, mask);
        if (target) {
            memcpy(copy, reinterpret_cast<const void*>(desired), 60);
            copy[0x34] = 0xff;
            return true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return false;
}
inline bool energy_shield(uint32_t item) {
    const auto server = kja_item_native::server();
    const auto it = server ? kja_item_native::resolve(server, item, true) : 0;
    if (!it || kja_item_native::field<uint32_t>(it, 0x14) != item || kja_item_native::field<uint32_t>(it, 0xc) != 46)
        return false;
    const int count = kja_item_native::field<int>(it, 0x288);
    if (count < 0 || count > 256) return false;
    for (int i = 0; i < count; ++i) {
        const auto prop = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x604260)(it, i);
        if (!prop || kja_item_native::field<uint16_t>(prop, 0) != 10) continue;
        const auto spell = kja_item_native::field<uint16_t>(prop, 2);
        const auto row = kja_wholebody::shield_spell(spell) ? kja_item_native::row(spell) : 0;
        if (row && kja_item_native::script_is(row, "k_sup_bands")) return true;
    }
    return false;
}
inline int refusal(uintptr_t creature, uint32_t item, uint32_t slot) {
    __try {
        const auto stats = creature ? kja_item_native::field<uintptr_t>(creature, 0x1198) : 0;
        if (!stats || !kja_wholebody::find(kja_item_native::field<uint16_t>(stats, 0x94))) return 0;
        const bool shield = (slot == 0x80 || slot == 0x100) && energy_shield(item);
        return int(kja_wholebody::equipment(true, slot, shield));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return int(kja_wholebody::EquipmentRefusal::slot);
    }
}
inline int __fastcall equip(uintptr_t creature, void*, uint32_t item, uint32_t slot, int flags) {
    if (installed) {
        const int why = refusal(creature, item, slot);
        if (why) {
            __try {
                InterlockedExchange(&pending_reason, why);
                InterlockedExchange(&pending_actor, LONG(kja_item_native::field<uint32_t>(creature, 4)));
            } __except (EXCEPTION_EXECUTE_HANDLER) {}
            return 0;
        }
    }
    return original_equip(creature, item, slot, flags);
}
// No nested VM entry from the equip detour. A refusal keeps its message pending until the existing game-thread frame
// reaches an idle VM with stock handlers.
inline void feedback() {
    if (!installed || InterlockedCompareExchange(&pending_actor, 0, 0) == LONG(0x7f000000u)) return;
    kja_testkit_native::Vm vm;
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok || !kja_kit01_native::qualified(vm)) return;
    const auto actor = uint32_t(InterlockedExchange(&pending_actor, LONG(0x7f000000u)));
    const auto why = kja_wholebody::EquipmentRefusal(InterlockedCompareExchange(&pending_reason, 0, 0));
    __try {
        const auto server = kja_item_native::server();
        const auto creature = server ? kja_item_native::resolve(server, actor) : 0;
        if (creature && kja_item_native::field<uint32_t>(creature, 4) == actor)
            kja_kit01_native::message(vm, actor, kja_wholebody::reason(why));
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
}
