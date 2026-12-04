// GPL-2.0-only. STUNBLOCK13O v001 (Claude 2026-11-15, build 13o). Included ONLY by the NPC owner
// (kja_npc_ENEMY01_v002_STEALTH01_v005.cpp), after g_local.h, the FORCEPWR13J wire header and kja_stasis_body_STASIS13K_v001.h.
// Director (Nov 15): "in stasis or stunned they are still blocking melee attacks".
// An owned NPC is GUARDED while K2's effect word says it is helpless (HELPLESS = stun / paralysis / stasis / sleep, CHOKED,
// FEARED = horror / fear, KNOCKDOWN, FORCEPWR13J Whirl), while a grip holds it, while STASIS13K froze it, or while JA has it in a
// knockdown. A guarded body gets every STASIS13K defense-off site (KJA_Stasis13KHeld: no parry selection, no saber lock, no
// blade-box or blade-crossing contact, no missile block, no JKA AI block decision, cannot deflect), its lit blade never makes the
// player's swing bounce (CB02 glance, no block sound), it never parries a companion's swing, WP_SaberParry is refused and
// DUEL13M refuses or releases the pair. K2 still rolls every contact and owns damage. The guard is re-evaluated every frame
// from the current grant, so normal defense returns the frame K2 clears it. cvar kja_stunblock13o (default 1; 0 = 13n exactly).
// Log: one "STUNBLOCK13O ja guard" line per change (on, reason, body) of a slot or the player.
#pragma once
extern qboolean PM_InKnockDown(playerState_t*); // same declaration as the owner unit (line 68 there)
namespace kja_stunblock13o_ja {
constexpr uint32_t Knockdown=1u,Helpless=2u,Feared=16u,Choked=32u,Whirl=128u;
constexpr uint32_t GuardMask=Knockdown|Helpless|Feared|Choked|Whirl;
constexpr uint32_t Grip=0x100u,Stasis=0x200u,JaKnockdown=0x400u; // JA-side reasons above the K2 bits
static_assert(Knockdown==uint32_t(KJA_NPC_E_KNOCKDOWN)&&Helpless==uint32_t(KJA_NPC_E_HELPLESS)&&Feared==uint32_t(KJA_NPC_E_FEARED),
    "STUNBLOCK13O: ENEMY01 effect bits");
static_assert(Choked==uint32_t(KJA_NPC_E_CHOKED_STUN01),"STUNBLOCK13O: STUN01 choke bit");
static_assert(Whirl==kja_forcepwr13_wire::Whirl,"STUNBLOCK13O: FORCEPWR13J whirlwind bit");
struct Guard { bool on=false;int number=-1,at=-100000;uint32_t id=0,why=0; };
static Guard slot[KJA_NPC_SLOTS];
static Guard player;
static cvar_t* cv=nullptr;
static bool enabled(){if(!cv)cv=gi.cvar("kja_stunblock13o","1",CVAR_ARCHIVE);return cv&&cv->integer!=0;}
static const char* name(uint32_t w){
    if(w&Choked)return "choke";
    if(w&Helpless)return "stun/paralysis/stasis/sleep";
    if(w&Whirl)return "whirlwind";
    if(w&Feared)return "fear/horror";
    if(w&Knockdown)return "knockdown";
    if(w&Grip)return "grip";
    if(w&Stasis)return "stasis13k";
    if(w&JaKnockdown)return "ja_knockdown";
    return "none";
}
static bool knocked(const gentity_t* e){return e&&e->client&&PM_InKnockDown(const_cast<playerState_t*>(&e->client->ps));}
// Every frame for an active owned slot, after STASIS13K maintain (kja_npc_ENEMY01 effects()).
static void step(int i,const gentity_t* e,uint32_t id,uint32_t bits,bool held,bool stasis){
    if(i<0||i>=int(KJA_NPC_SLOTS))return;
    Guard& g=slot[i];
    uint32_t w=0;
    if(enabled()&&e&&e->client&&e->health>0){
        w=bits&GuardMask;
        if(held&&!(bits&(Helpless|Feared)))w|=Grip;
        if(stasis)w|=Stasis;
        if(knocked(e))w|=JaKnockdown;
    }
    const bool on=w!=0;const int n=e?e->s.number:-1;
    if(on!=g.on||(on&&(w!=g.why||n!=g.number||id!=g.id))){
        if(on)gi.Printf("STUNBLOCK13O ja guard slot=%d actor=%08x ent=%d on=1 reason=%s mask=0x%x why=0x%x parry=off lock=off blade_box=off "
            "bounce=glance duel=refused rolls=k2\n",i,id,n,name(w),bits,w);
        else gi.Printf("STUNBLOCK13O ja guard slot=%d actor=%08x ent=%d on=0 previous=%s restored=normal_defense\n",i,g.id,g.number,name(g.why));
    }
    g.on=on;g.why=w;g.number=n;g.id=id;g.at=level.time;
}
// Guard of the body in slot i, only while it is the same body and was evaluated within the last 250 ms of game time.
static bool slot_on(int i,const gentity_t* e){
    if(i<0||i>=int(KJA_NPC_SLOTS)||!e||!enabled())return false;
    const Guard& g=slot[i];const int age=level.time-g.at;
    return g.on&&g.number==e->s.number&&age>=0&&age<=250;
}
// The player: K2's hold (STUN01 HELPLESS / FEARED) or knockdown / whirlwind bits, or a JA knockdown. Logged on change.
static bool player_on(const gentity_t* pl,bool held,uint32_t bits){
    uint32_t w=0;
    if(enabled()&&pl&&pl->client&&pl->health>0){w=bits&GuardMask;if(held&&!w)w|=Grip;if(knocked(pl))w|=JaKnockdown;}
    const bool on=w!=0;
    if(on!=player.on||(on&&w!=player.why)){
        if(on)gi.Printf("STUNBLOCK13O ja guard player on=1 reason=%s mask=0x%x why=0x%x parry=off bounce=glance duel=refused rolls=k2\n",name(w),bits,w);
        else gi.Printf("STUNBLOCK13O ja guard player on=0 previous=%s restored=normal_defense\n",name(player.why));
    }
    player.on=on;player.why=w;player.at=level.time;
    return on;
}
}
