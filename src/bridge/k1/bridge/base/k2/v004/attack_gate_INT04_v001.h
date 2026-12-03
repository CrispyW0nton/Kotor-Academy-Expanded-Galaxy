#pragma once
// INT04 v001 (Claude 2026-10-06, c009 round 15): SUPERSEDES attack_gate_v004v.h in the bridge (include exactly one; both
// define namespace kja_attack_gate). Byte-for-byte the v004v detour plus ONE target-scoped exception:
//   refuse(attacker) && !waive(attacker, target)
// where target is QueueAttackActions' first stack argument (0x00568540 param_2 = target object id; decomp v013
// engine analysis: GetGameObjectByGameObjectID(param_2), AddAction(0xc,..,&param_2,..)). The bridge's waive() is
// kja_int04::waive(): true only while INT04 holds a Bash it dispatched on that door/placeable for that player
// (plasma torch on the 101PER Damaged Door: CSWCDoor::OnAttackAction 0x87BD10 -> message 6/2 -> QueueAttackActions).
//
// v004v text: 0x00568540 is the native add-attack-action on a creature (thiscall on the attacker, 15 stack arguments,
// ret 0x3C, returns 1/0). While Action mode owns the player, a call whose attacker is the player creature is refused
// (returns 0, nothing queued), so K2 never starts its own round-based attacks for the player; JA decides contact and CB01
// rolls K2's d20 per contact. Enemies and allies are untouched.
// Same exact-entry detour contract as kja_cb_gate: stolen bytes push ebp; mov ebp,esp; push -1 (no relative operands).
#include <windows.h>
#include <cstdint>
#include <cstring>
#define KJA_ATTACK_GATE_INT04 1
namespace kja_attack_gate {
using Add=int(__thiscall*)(uintptr_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,
    uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
inline Add original=nullptr;
inline bool (*refuse_self)(uintptr_t attacker,uint32_t target)=nullptr;
inline bool (*refuse)(uintptr_t attacker)=nullptr;
inline bool (*waive)(uintptr_t attacker,uint32_t target)=nullptr; // INT04: target-scoped exception (null = v004v)
inline uint32_t refused=0,waived=0;
// The decision, separate from the detour so it is testable offline.
inline bool block(uintptr_t self,uint32_t target){
    if(!refuse||!refuse(self))return false;
    if(waive&&waive(self,target)){++waived;return false;}
    ++refused;return true;
}
inline int __fastcall dispatch(uintptr_t self,uintptr_t,uint32_t a1,uint32_t a2,uint32_t a3,uint32_t a4,uint32_t a5,
    uint32_t a6,uint32_t a7,uint32_t a8,uint32_t a9,uint32_t a10,uint32_t a11,uint32_t a12,uint32_t a13,uint32_t a14,
    uint32_t a15){
    if((refuse_self&&refuse_self(self,a1))||block(self,a1))return 0;
    return original(self,a1,a2,a3,a4,a5,a6,a7,a8,a9,a10,a11,a12,a13,a14,a15);
}
inline bool install(uintptr_t site){
    if(original)return true;
    const uint8_t expected[5]={0x55,0x8b,0xec,0x6a,0xff};
    if(memcmp(reinterpret_cast<void*>(site),expected,5))return false;
    auto code=static_cast<uint8_t*>(VirtualAlloc(nullptr,16,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    if(!code)return false;
    memcpy(code,expected,5);code[5]=0xe9;
    const uint32_t back=uint32_t(site+5-reinterpret_cast<uintptr_t>(code+10));memcpy(code+6,&back,4);
    DWORD old=0;
    if(!VirtualProtect(code,16,PAGE_EXECUTE_READ,&old)){VirtualFree(code,0,MEM_RELEASE);return false;}
    FlushInstructionCache(GetCurrentProcess(),code,16);
    if(!VirtualProtect(reinterpret_cast<void*>(site),5,PAGE_EXECUTE_READWRITE,&old)){VirtualFree(code,0,MEM_RELEASE);return false;}
    original=reinterpret_cast<Add>(code);
    uint8_t jump[5]={0xe9};const uint32_t offset=uint32_t(reinterpret_cast<uintptr_t>(&dispatch)-(site+5));
    memcpy(jump+1,&offset,4);memcpy(reinterpret_cast<void*>(site),jump,5);
    DWORD ignored=0;VirtualProtect(reinterpret_cast<void*>(site),5,old,&ignored);
    FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(site),5);return true;
}
}
