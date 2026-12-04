// GPL-2.0-only. DISM05 (c007, Claude worker 2026-10-06): a JA hand hit proposes the same-side ARM cut.
// Root cause (c006 v003 log): 17 of 19 `DISM01 no_proposal reason=location` lines were hand hits (hit_loc 14/15)
// on owned JA NPCs; the CB01 cut switch dropped them ("hands are not silently promoted to a whole arm").
// Stock JKA already treats a hand as part of its arm for the "limb already gone" test (g_combat.cpp
// G_LimbLost: "hand falls through"), and K2 has no hand-only profile (kja_dismember.ini limbs 1..6).
// Qualification stays on K2: DISM01's lethal gate plus DISM04's reviewed profile (`assets_unqualified`).
// JA has no K2 model identity for a target, so the optional allowlist below is coarse (JA NPC_type).
// Default OFF (kja_dism_hand_arm 0); no protocol change; kinematic box proxies keep DISM03a's region path.
#pragma once
#include <cctype>
#include <cstdint>
#include <cstring>

namespace kja_dism05 {
// game/hitlocs.h values (asserted against the real enum in the game adapter below).
enum : int { LocArmRight=12, LocArmLeft=13, LocHandRight=14, LocHandLeft=15 };
// protocol/kja_dismember_DISM01_v001.h kja_cut_limb values (asserted in the game adapter).
enum : uint32_t { CutLeftArm=2, CutRightArm=3 };
struct Policy {
    bool enabled=false;     // kja_dism_hand_arm
    bool qualified=false;   // target passes the optional JA allowlist (empty list = defer to K2's profiles)
    int dismemberment=0;    // g_dismemberment->integer (arms need >=1, as HL_ARM_* in CB01)
    bool left_blocked=false;// CB01's HL_ARM_LT rule: an entity carrying ent->message keeps its left arm
};
// Pure: the arm limb for a hand cut location, or 0 (non-hand locations are never touched here).
inline uint32_t remap(int cut_loc,const Policy& p){
    if(!p.enabled||!p.qualified||p.dismemberment<1)return 0;
    if(cut_loc==LocHandRight)return CutRightArm;
    if(cut_loc==LocHandLeft)return p.left_blocked?0:CutLeftArm;
    return 0;
}
// Pure: comma/space/semicolon separated, case-insensitive exact names. Empty or null list = everything qualifies.
inline bool listed(const char* list,const char* type){
    if(!list)return true;
    const char* s=list;while(*s&&(*s==','||*s==';'||std::isspace((unsigned char)*s)))++s;
    if(!*s)return true;
    if(!type||!*type)return false;
    const size_t n=std::strlen(type);
    while(*s){
        while(*s&&(*s==','||*s==';'||std::isspace((unsigned char)*s)))++s;
        const char* b=s;while(*s&&*s!=','&&*s!=';'&&!std::isspace((unsigned char)*s))++s;
        const size_t len=size_t(s-b);
        if(len==n){size_t i=0;for(;i<n;++i)if(std::tolower((unsigned char)b[i])!=std::tolower((unsigned char)type[i]))break;
            if(i==n)return true;}
    }
    return false;
}
}

#ifdef KJA_DISM05_GAME_ADAPTER
// Compiles only inside JA (kja_combat_impl_CB01_v001.cpp defines the macro before including this header).
static_assert(HL_ARM_RT==kja_dism05::LocArmRight&&HL_ARM_LT==kja_dism05::LocArmLeft
    &&HL_HAND_RT==kja_dism05::LocHandRight&&HL_HAND_LT==kja_dism05::LocHandLeft,"DISM05 hit locations");
static_assert(KJA_CUT_LEFT_ARM==kja_dism05::CutLeftArm&&KJA_CUT_RIGHT_ARM==kja_dism05::CutRightArm,"DISM05 limbs");
namespace kja_dism05 {
struct Cvars {cvar_t *enabled=nullptr,*types=nullptr;};
inline Cvars& cvars(){static Cvars c;return c;}
inline void configure(){
    if(cvars().enabled)return;
    cvars().enabled=gi.cvar("kja_dism_hand_arm","0",0);       // 1 = hand hits propose the same-side arm
    cvars().types=gi.cvar("kja_dism_hand_arm_types","",0);    // optional JA NPC_type allowlist; empty = K2 decides
}
// Called from the CB01 cut switch's default branch (cut context already allowed, blade, landed, humanoid client).
inline uint32_t game_remap(int cut_loc,gentity_t* target,uint32_t target_id,int dismemberment){
    if(cut_loc!=LocHandRight&&cut_loc!=LocHandLeft)return 0;
    configure();
    Policy p;p.enabled=cvars().enabled&&cvars().enabled->integer!=0;
    if(!p.enabled)return 0;
    p.qualified=target&&listed(cvars().types?cvars().types->string:nullptr,target->NPC_type);
    p.dismemberment=dismemberment;p.left_blocked=target&&target->message;
    const uint32_t limb=remap(cut_loc,p);
    static unsigned prints=0;
    if(prints<64){++prints;
        if(limb)gi.Printf("DISM01 proposal remap hit_loc=%d -> limb=%u target=%08x type=%s n=%u\n",
            cut_loc,limb,target_id,target&&target->NPC_type?target->NPC_type:"-",prints);
        else gi.Printf("DISM01 proposal remap refused hit_loc=%d reason=%s target=%08x type=%s n=%u\n",cut_loc,
            !p.qualified?"type_unlisted":p.dismemberment<1?"level":p.left_blocked?"left_message":"none",
            target_id,target&&target->NPC_type?target->NPC_type:"-",prints);
    }
    return limb;
}
}
#endif
