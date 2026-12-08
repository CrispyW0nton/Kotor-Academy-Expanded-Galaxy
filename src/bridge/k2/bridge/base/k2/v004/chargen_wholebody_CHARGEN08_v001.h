#pragma once
#include <cstdint>
#include <cstring>
#include "chargen_wholebody_rows_CHARGEN08_v001.h"

namespace kja_wholebody {
// A body-only destination never reaches RebuildHeadAppearance. Leaving an F controller for a modular body must rebuild
// the body before rebuilding its head.
constexpr uint8_t update_mask(bool current_wholebody, bool desired_wholebody, uint8_t mask) {
    if (!(mask & 3)) return mask;
    if (desired_wholebody) return uint8_t((mask | 1u) & ~2u);
    return current_wholebody ? uint8_t(mask | 3u) : mask;
}
constexpr bool shield_spell(unsigned spell) {
    return (spell >= 99 && spell <= 107) || spell == 132 || spell == 257;
}
enum class EquipmentRefusal { none, slot, shield_required };
constexpr EquipmentRefusal equipment(bool wholebody, uint32_t slot, bool energy_shield) {
    if (!wholebody) return EquipmentRefusal::none;
    switch (slot) {
        case 0x10:
        case 0x20:
        case 0x40000:
        case 0x80000: // active and alternate weapons
        case 0x200:
        case 0x400: return EquipmentRefusal::none; // implant and belt
        case 0x80:
        case 0x100: return energy_shield ? EquipmentRefusal::none : EquipmentRefusal::shield_required;
        default: return EquipmentRefusal::slot; // exact slots only, never a mixed mask
    }
}
inline const char* reason(EquipmentRefusal why) {
    return why == EquipmentRefusal::none ? ""
           : why == EquipmentRefusal::shield_required
               ? "Whole-body species can equip energy shields on their arms; other arm gear is unavailable."
               : "Whole-body species can equip only belts, energy shields, implants and weapons. Their appearance is fixed.";
}
// The outfit adapter may recognize this owner's exact detour, without accepting another mod's changed prologue or
// bypassing the equipment restriction.
inline bool (*equip_entry_owned)() = nullptr;
}
