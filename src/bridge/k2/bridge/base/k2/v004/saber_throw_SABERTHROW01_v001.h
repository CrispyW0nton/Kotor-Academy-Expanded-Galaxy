#pragma once
// SABERTHROW01 v001 (Claude 2026-10-10, v018 live fix; director: combat must feel right, fast hotfixes approved).
// MEASURED (DEFLECT02 v001 live session 20261010T110959, [kja] throw_trace=1): every native saber throw logged
// "THROWNATIVE03 level ... level=1 adjusted=0" and "THROWNATIVE02 dice ... count=0 sides=6 raw=0", native_total=0; the
// throws at 18:52:28 and 18:58:28 UTC left the target at hp 9 -> 9. Nothing was lost in delivery: the roll itself is 0.
// Root cause (retail bytes, SHA 306f3cf9; decomp v013 CSWSEffectListHandler::OnApplyBouncingWeaponProjectile 0x005A8860,
// the effect-100 apply handler behind EffectLightsaberThrow, spells.2da rows 49 and 4):
//   0x005A9271 stats = creature+0x1198
//   0x005A928A AL = CSWSCreatureStats::GetEffectiveTotalLevel 0x006A4E00(stats, 0); 0x005A9292 [ebp-0x1EC] = level
//   0x005A9298 count = _ftol(level * 0.5)  (fmul qword [0x00987F08] = 0.5, _ftol 0x0091C860)
//   0x005A92B0 RollDiceByteCounts 0x006A2000(count, 6)   (ECX = [0x00A1B4D0], ret 8, sum in AX)
//   0x005A92B5 movzx edx,ax / 0x005A92B8 mov [ebp-0x74],edx -> resistance/immunity (vtable +0xA8/+0xAC, energy 0x1000)
//                -> damage effect 0x26 integers 0xC/0xE, delivered as a delayed event per target.
//   K2's throw damage is floor(level/2)d6 and ignores the thrown weapon: levels 0/1 roll 0d6 = 0 (vanilla engine rule),
//   although the installed spells.2da row 49 lets every class take Saber Throw at level 0. The KJA player is level 1.
// Fix ([kja] saber_throw_damage, code default 1): the two instructions at 0x005A92B5 (0F B7 D0 89 55 8C) become
// CALL thunk + NOP. The thunk reads the handler's own frame (EBP): [ebp-0x10] the caster creature, [ebp-0x14] the slot-0x10
// weapon the handler already required (0x005A891F/0x005A8926), [ebp-0x1EC] the level byte native just used. The weapon
// dice are its baseitems NumDice/DieToRoll (CSWItem::GetBaseItem 0x006D6E30 -> entry +0x1C/+0x1D, the same bytes
// CSWSCreatureStats::GetDamageRoll 0x006ADEC0 rolls for a melee hit).
//   1 floor (default): roll the weapon's own dice with native RollDice when their mean beats floor(level/2)d6, otherwise
//     keep the native roll unchanged (vanilla level scaling from the crossover up: 2d10 saber vs 4d6 at level 8).
//   2 add: native floor(level/2)d6 + the weapon dice.
//   0 ROLLBACK: no patch at all (v017 behaviour, 0 damage at levels 0/1).
// Everyone who throws (player, party, enemies) gets the same rule. Native resistance, delivery, VFX and the THROWNATIVE02/03
// observers (CALL sites 0x005A928A/0x005A92B0, bytes untouched) keep running; the trace's native_total shows the new value.
// Exact-byte gated (another patch on these bytes refuses the install, logged); a read fault forwards native from then on.
#include <windows.h>
#include <cstdint>
#include <cstring>
#ifndef KJA_SABERTHROW_LOG
#define KJA_SABERTHROW_LOG(...) ((void)0)
#endif
#ifndef KJA_SABERTHROW_TEST_BIAS
#define KJA_SABERTHROW_TEST_BIAS 0
#endif
namespace kja_saberthrow {
constexpr uintptr_t address(uintptr_t value){return value+KJA_SABERTHROW_TEST_BIAS;}
constexpr uintptr_t site_va=0x5a92b5;
constexpr uint8_t expected[6]={0x0f,0xb7,0xd0,0x89,0x55,0x8c}; // movzx edx,ax ; mov [ebp-0x74],edx
enum : int {mode_vanilla=0,mode_floor=1,mode_add=2};
inline int mode=mode_floor;
inline bool installed=false,faulted=false;
inline void (*presentation)(uintptr_t,uintptr_t)=nullptr; // SABERVFX03 read-only scheduling witness
inline void notify_presentation(uintptr_t creature,uintptr_t item){
    __try{if(presentation)presentation(creature,item);}__except(EXCEPTION_EXECUTE_HANDLER){}
}
inline unsigned log_budget=64; // per session: one line per scheduled throw hit
inline volatile uint32_t weapon_hits=0,native_hits=0,faults=0;
struct Dice{unsigned count=0,sides=0;};
// == _ftol(level * 0.5) for the byte range the native reads.
inline unsigned vanilla_count(unsigned level){return (level&255u)/2u;}
inline bool usable(Dice d){return d.count>=1&&d.count<=50&&d.sides>=2&&d.sides<=100;}
// Twice the mean of NdS is N*(S+1): integer compare, no FPU state touched inside the handler.
inline unsigned twice_mean(Dice d){return d.count*(d.sides+1);}
enum class Pick{native,weapon,sum};
inline Pick choose(int m,unsigned level,Dice weapon){
    if(m!=mode_floor&&m!=mode_add)return Pick::native;
    if(!usable(weapon))return Pick::native;
    if(m==mode_add)return Pick::sum;
    return twice_mean(weapon)>twice_mean(Dice{vanilla_count(level),6})?Pick::weapon:Pick::native;
}
inline unsigned combine(Pick p,unsigned native,unsigned weapon_roll){
    native&=0xffffu;weapon_roll&=0xffffu;
    if(p==Pick::weapon)return weapon_roll;
    if(p==Pick::sum){const unsigned s=native+weapon_roll;return s>0xffffu?0xffffu:s;}
    return native;
}
inline const char* pick_name(Pick p){return p==Pick::weapon?"weapon":p==Pick::sum?"sum":"native";}
// Key value -> mode: 0/1/2, anything else is the default 1.
inline int parse(unsigned key){return key<=2u?int(key):mode_floor;}
using Roll=int16_t(__thiscall*)(uintptr_t,uint32_t,uint32_t);
using BaseItem=uintptr_t(__thiscall*)(uintptr_t);
} // namespace kja_saberthrow
// handler_ebp = the handler's EBP; native = the RollDiceByteCounts result. Returns the damage stored to [ebp-0x74].
extern "C" inline uint32_t __stdcall kja_saberthrow_adjust(uintptr_t handler_ebp,uint32_t native){
    using namespace kja_saberthrow;
    native&=0xffffu;
    if(faulted||(mode!=mode_floor&&mode!=mode_add))return native;
    __try{
        const unsigned level=*reinterpret_cast<const uint32_t*>(handler_ebp-0x1ec)&255u;
        const uintptr_t creature=*reinterpret_cast<const uintptr_t*>(handler_ebp-0x10);
        const uintptr_t item=*reinterpret_cast<const uintptr_t*>(handler_ebp-0x14);
        Dice weapon{};int row=-1;
        if(item){
            row=*reinterpret_cast<const int*>(item+0xc);
            const uintptr_t base=reinterpret_cast<BaseItem>(address(0x6d6e30))(item);
            if(base){weapon.count=*reinterpret_cast<const uint8_t*>(base+0x1c);weapon.sides=*reinterpret_cast<const uint8_t*>(base+0x1d);}
        }
        const Pick p=choose(mode,level,weapon);
        unsigned roll=0;
        if(p!=Pick::native)
            roll=uint16_t(reinterpret_cast<Roll>(address(0x6a2000))(*reinterpret_cast<const uintptr_t*>(address(0xa1b4d0)),weapon.count,weapon.sides));
        const unsigned result=combine(p,native,roll);
        notify_presentation(creature,item); // SABERVFX03: never changes result or native timing
        if(p==Pick::native)++native_hits;else ++weapon_hits;
        if(log_budget){--log_budget;
            KJA_SABERTHROW_LOG("SABERTHROW01 caster=%08x level=%u vanilla=%ud6 native=%u weapon_row=%d weapon=%ud%u mode=%d pick=%s roll=%u final=%u",
                creature?*reinterpret_cast<const uint32_t*>(creature+4):0x7f000000u,level,vanilla_count(level),native,row,
                weapon.count,weapon.sides,mode,pick_name(p),roll,result);}
        return result;
    }__except(EXCEPTION_EXECUTE_HANDLER){
        faulted=true;++faults;
        KJA_SABERTHROW_LOG("SABERTHROW01 read fault; native throw damage forwarded unchanged from now on");
        return native;
    }
}
namespace kja_saberthrow {
// Entered by CALL from 0x005A92B5: [esp] = 0x005A92BA (our NOP), EBP = the handler frame, AX = the native roll.
// EAX/ECX/EDX and the flags are dead at 0x005A92BB (all reloaded before use); stdcall keeps EBX/ESI/EDI/EBP.
__declspec(naked) inline void thunk(){
    __asm{
        movzx eax,ax
        push eax
        push ebp
        call kja_saberthrow_adjust
        movzx edx,ax
        mov dword ptr [ebp-74h],edx
        ret
    }
}
inline bool write(uintptr_t s,const uint8_t* bytes){
    DWORD old=0;if(!VirtualProtect(reinterpret_cast<void*>(s),6,PAGE_EXECUTE_READWRITE,&old))return false;
    memcpy(reinterpret_cast<void*>(s),bytes,6);
    DWORD ignored=0;VirtualProtect(reinterpret_cast<void*>(s),6,old,&ignored);
    FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(s),6);return true;
}
inline void call_bytes(uintptr_t s,uint8_t out[6]){
    out[0]=0xe8;const int32_t rel=int32_t(reinterpret_cast<uintptr_t>(&thunk)-(s+5));memcpy(out+1,&rel,4);out[5]=0x90;
}
// Game thread at bridge initialization (same point as the THROWNATIVE02 install). Idempotent.
inline bool install(){
    if(installed)return true;
    const uintptr_t s=address(site_va);
    if(memcmp(reinterpret_cast<const void*>(s),expected,6))return false;
    uint8_t b[6];call_bytes(s,b);
    return installed=write(s,b);
}
// The bridge DLL is pinned and never unloads; kept for an explicit future shutdown path and the unit test.
inline bool uninstall(){
    if(!installed)return true;
    const uintptr_t s=address(site_va);uint8_t b[6];call_bytes(s,b);
    if(memcmp(reinterpret_cast<const void*>(s),b,6)||!write(s,expected))return false;
    installed=false;return true;
}
} // namespace kja_saberthrow
