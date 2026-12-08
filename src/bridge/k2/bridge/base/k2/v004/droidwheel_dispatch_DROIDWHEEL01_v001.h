#pragma once
// Execute one droid wheel entry through K2's own action for the CONTROLLED creature. The caller
// (kja_playdroid_native::dispatch) owns game-thread pinning, SEH, the controlled-actor/area/player checks and the
// INPUT02b revalidation (inspect + same_source). Nothing is retained; no script, charge or FP is touched here: the
// queued native action owns timing, impact scripts and charge/FP consumption.
//  item_spell 0x005648D0 QueueItemSpellActions direct chain
//                 11 stack words, ret 0x2c: (item, property, 0, x, y, z, target, 0, 0, 0, 1)
//  feat_spell AddCastSpellActions 0x00565310 with class 0 - the native menu's ExecuteSpellMenuAction (0x007791A0) sends
//                 spells 0xc9/0x10d with class byte 0, and HandleInput 0x11 (0x0065D4FE..0x0065D5CE) calls CanAffordSpell
//                 then AddCastSpellActions with exactly kja_cast_native::add's argument words 1-18; only word 19 (route)
//                 selects the direct cast-action chain the bridge uses for every live F-cast.
//  stealth_toggle 0x0057B940(c,1) native stealth toggle; success = the mode byte c+0x511 actually changed.
#include "droidwheel_core_DROIDWHEEL01_v001.h"
#include "cast_native_THROWNATIVE03_v001.h"
#ifndef KJA_DROIDWHEEL_TEST_BIAS
#define KJA_DROIDWHEEL_TEST_BIAS 0
#endif
namespace kja_droidwheel_exec {
constexpr uintptr_t address(uintptr_t value) {
    return value + KJA_DROIDWHEEL_TEST_BIAS;
}
using Queue = int(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, float, float, float, uint32_t, uint32_t,
                               uint32_t, uint32_t, uint32_t);
using Toggle = int(__thiscall*)(uintptr_t, uint8_t);
inline bool execute(uintptr_t c, const kja_playdroid::Item& item, uint32_t target) {
    using kja_droidwheel::Route;
    switch (kja_droidwheel::route(item)) {
        case Route::stealth_toggle: {
            const auto before = *reinterpret_cast<const uint8_t*>(c + 0x511);
            if (!reinterpret_cast<Toggle>(address(0x57b940))(c, 1)) return false;
            return *reinterpret_cast<const uint8_t*>(c + 0x511) !=
                   before; // native may refuse combat/death; report actual change
        }
        case Route::item_spell:
            return reinterpret_cast<Queue>(address(0x5648d0))(c, item.item, item.property, 0, 0.f, 0.f, 0.f, target, 0,
                                                              0, 0, 1) != 0;
        case Route::feat_spell:
            return kja_cast_native::add(c, item.spell, 0, target, kja_cast_native::Route::cast_actions) != 0;
        default: return false;
    }
}
}
