#pragma once
// IT01 native adapter v002 (BH13M, Claude 2026-11-14): v001 UNCHANGED plus Mira's wrist launcher (K2's own kit) in JKA mode.
// v001 stays the only definition of every existing function (SHIELD01 / CHARGEN08 keep including it); this file only ADDS:
//  - launcher_ready(): an itemtype-48 item in slot 0x100 or 0x80 (the exact test of 00576430 / 005B8000) AND feat 208;
//  - read_v002(): read() first, byte-for-byte v001; only when v001 refuses, a rocket/dart (itemtype 49, rows 185/190..199,
//    k_sup_grenade) aimed at another object by a launcher wearer is the Grenade kind. Mines, plot and mod scripts stay vanilla.
// [kja] bh13m_launcher=0 makes read_v002 identical to read (launcher_rows=false).
#include "items_native_IT01_v001.h"
namespace kja_mdbh13s1 { inline bool read_tool(uintptr_t,uint32_t,unsigned,uint32_t,kja_item_native::Use&); }
#include "bh13m_launcher_BH13M_v001.h"
namespace kja_item_native {
inline bool launcher_rows=true;
inline uint8_t item_type(uintptr_t item){
    const auto base=item?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x6d6e30)(item):0; // CSWItem::GetBaseItem
    return base?field<uint8_t>(base,0xac):0xff;
}
// Same slot order and itemtype test as CSWSCreature::RemapItemSpellForEquipment 00576430; CSWInventory::GetItemInSlot 0x6D0620
// on creature +0x1150 (INT04 / DROIDMELEE01); CSWSCreatureStats::HasFeat 0x6B83F0 on creature +0x1198 (ENEMY01 has_feat).
inline bool launcher_worn(uintptr_t c){
    const auto inv=c?field<uintptr_t>(c,0x1150):0;if(!inv)return false;
    using Slot=uintptr_t(__thiscall*)(uintptr_t,uint32_t);
    for(uint32_t slot:{uint32_t(kja_bh13m::SlotForearmRight),uint32_t(kja_bh13m::SlotForearmLeft)}){
        const auto item=reinterpret_cast<Slot>(0x6d0620)(inv,slot);
        if(item&&item_type(item)==kja_bh13m::ItemtypeLauncher)return true;
    }
    return false;
}
inline bool wrist_feat(uintptr_t c){
    const auto stats=c?field<uintptr_t>(c,0x1198):0;
    return stats&&reinterpret_cast<int(__thiscall*)(uintptr_t,uint16_t)>(0x6b83f0)(stats,kja_bh13m::FeatWristMounted)!=0;
}
inline bool launcher_ready(uintptr_t c){
    __try{return launcher_worn(c)&&wrist_feat(c);}__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// The same qualification steps as read() v001 (lines 36-50 and 55-56), then ONLY kja_bh13m::launcher_case.
inline bool read_launcher(uintptr_t c,uint32_t item,uint32_t property,uint32_t target,Use& u){
    Use v{};v.actor=field<uint32_t>(c,4);v.area=field<uint32_t>(c,0x90);
    v.item=item;v.property=property;v.target=target;
    if(v.property>255||v.target==KJA_ITEM_NONE||v.target==v.actor)return false;
    auto s=server();auto it=s?resolve(s,v.item,true):0;if(!it)return false;
    if(item_type(it)!=kja_bh13m::ItemtypeRocket)return false; // cheap reject before any native qualification
    using CanUse=bool(__thiscall*)(uintptr_t,uintptr_t,int,int);
    if(!reinterpret_cast<CanUse>(0x5d2f80)(c,it,0,0))return false;
    auto prop=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,int)>(0x604260)(it,v.property);
    if(!prop||field<uint16_t>(prop,0)!=10||!field<uint8_t>(prop,12))return false;
    const uint8_t subtype=field<uint8_t>(prop,17);
    if(subtype!=255&&!(field<uint32_t>(it,0x2d4)&(1u<<(subtype&31))))return false;
    auto charges=reinterpret_cast<uint16_t(__thiscall*)(uintptr_t,uint8_t)>(0x603b50)(it,uint8_t(v.property));
    const auto cost=field<uint16_t>(prop,6);
    if(!charges&&cost!=7&&cost!=13)return false;
    v.spell=field<uint16_t>(prop,2);auto r=row(v.spell);if(!r)return false;
    kja_bh13m::ItemFacts f{kja_bh13m::ItemtypeRocket,uint16_t(v.spell),script_is(r,"k_sup_grenade"),false,v.actor,v.target,false};
    if(!kja_bh13m::launcher_spell(f.spell)||!f.grenade_script)return false;
    f.launcher_ready=launcher_ready(c);
    if(!kja_bh13m::launcher_case(f))return false;
    v.kind=kja_items::Grenade;
    auto hpfn=field<uintptr_t>(field<uintptr_t>(c,0),0x9c);
    if(reinterpret_cast<int16_t(__thiscall*)(uintptr_t,int)>(hpfn)(c,0)<=0)return false;
    u=v;return true;
}
inline bool read_v002(uintptr_t c,uint32_t item,uint32_t property,uint32_t target,Use& u){
    if(read(c,item,property,target,u))return true; // v001, unchanged
    if(kja_mdbh13s1::read_tool(c,item,property,target,u))return true; // MDBH13S1: native item lease only
    return launcher_rows&&read_launcher(c,item,property,target,u);
}
}
#include "mdbh13s1_native_MDBH13S1_v002.h"
