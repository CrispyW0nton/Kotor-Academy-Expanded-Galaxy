#pragma once
// ENEMY01 v002 L7 (design 5.2): the IT01 detours on UseItemPropertyAction-select 0x0057B4C0 and AIActionItemCastSpell
// 0x005B8000 (items_runtime_IT01_v002.h, exact 5-byte entry check 55 8B EC 6A FF) become a shared module: installed
// when IT01 OR npc_takeover is enabled. With IT01 disabled, IT01's own routing is inert (authorized() is false, so
// every call goes to vanilla), and only the owned-NPC branch acts.
#include "items_runtime_IT01_v002.h"
namespace kja_item_hooks {
inline bool install(bool (*owned)(uintptr_t),bool (*grenade_refused)(uintptr_t,uint32_t)=nullptr){
    kja_item_runtime::npc_owned=owned;
    kja_item_runtime::npc_grenade_refused=grenade_refused;
    if(kja_item_runtime::original&&kja_item_runtime::original_select)return true;
    __try{return kja_item_runtime::install();}__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline void disarm(){kja_item_runtime::npc_owned=nullptr;kja_item_runtime::npc_grenade_refused=nullptr;}
inline uint32_t refused(){return kja_item_runtime::npc_refused;}
} // namespace kja_item_hooks
