// GPL-2.0-only. Include after JKA game/b_local headers. K2 decides the lifetime; JA only presents it.
#pragma once
#include "kja_stun_STUN01_v001.h"
#include "kja_groundclip_GROUNDCLIP13Q_v002.h"
#include "kja_choke_air_CHOKEAIR13O_v001.h" // CHOKEAIR13O: one air/ground truth + choke status transform
extern void WP_ForcePowerStop(gentity_t*,forcePowers_t);
extern void WP_SaberCatch(gentity_t*,gentity_t*,qboolean);
extern qboolean PM_HasAnimation(gentity_t*,int);
extern int PM_AnimLength(int,animNumber_t);
namespace kja_stun_body {
// CRUSH02/KNOCK seam: native KJA_NPC_E_KNOCKDOWN is the request; no local HP or damage authority.
// Absolute JA time advances even when the held-body path skips Pmove. New effects during recovery are consumed, never queued.
struct KnockLease {
    int phase=0,until=0,guardUntil=0,lastTime=-1;bool latched=false;
    int downAnim=BOTH_KNOCKDOWN1,getupAnim=BOTH_GETUP1;bool frozen13q=false;
    bool step(gentity_t* ent,uint32_t mask,bool enabled,bool motion=false){
        const int now=level.time;auto& ps=ent->client->ps;
        if(lastTime>now){phase=0;until=guardUntil=0;latched=false;}lastTime=now;
        const bool request=(mask&KJA_NPC_E_KNOCKDOWN)!=0;
        if(!enabled||ent->health<=0){phase=0;latched=request;return false;}
        if(!request)latched=false;
        const bool q13=ent->NPC&&kja_groundclip13q_ja::on();
        const bool freeze=q13&&!motion&&kja_stun::reaction(mask)==kja_stun::FrozenIdle;
        // Transfer an already-lying KNOCK01 / push landing into the held-body lease,
        // even when the native KNOCKDOWN bit expired just before Stasis arrived.
        if(freeze&&!phase&&kja_groundclip13q_ja::down_anim(ps.legsAnim)){
            downAnim=ps.legsAnim;getupAnim=kja_groundclip13q_ja::getup(downAnim);
            phase=1;until=now+std::max(100,ps.legsAnimTimer);
        }
        // A new stasis during the manual get-up must return to its recorded lying
        // pose instead of finishing a standing animation on a held body.
        if(freeze&&phase==2){
            phase=1;until=now+100;
            NPC_SetAnim(ent,SETANIM_BOTH,downAnim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
        }
        if(q13&&phase&&freeze!=frozen13q){
            gi.Printf("GROUNDCLIP13Q pose actor=%d cause=stasis_%s phase=%d down=%d\n",ent->s.number,freeze?"enter":"exit",phase,downAnim);
        }
        frozen13q=freeze;
        // Stock ground stab leases noGetUpStraight. The manual lease skips Pmove,
        // so it must obey that same timer; do not introduce damage or attack authority.
        const bool stabHold=q13&&phase==1&&!TIMER_Done(ent,"noGetUpStraight");
        if(q13&&phase&&(freeze||stabHold))until=std::max(until,now+100);
        if(request&&!latched){latched=true;
            if(!phase&&now>=guardUntil&&PM_HasAnimation(ent,BOTH_KNOCKDOWN1)&&PM_HasAnimation(ent,BOTH_GETUP1)){
                downAnim=BOTH_KNOCKDOWN1;getupAnim=BOTH_GETUP1;
                phase=1;until=now+2500;NPC_SetAnim(ent,SETANIM_BOTH,BOTH_KNOCKDOWN1,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
                gi.Printf("CRUSH02 KnockLease actor=%d phase=down duration_ms=2500 source=native_effect\n",ent->s.number);
            }
        }
        if(phase==1&&now>=until){
            phase=2;const int duration=PM_AnimLength(ent->client->clientInfo.animFileIndex,static_cast<animNumber_t>(q13?getupAnim:BOTH_GETUP1));
            until=now+(duration>0&&duration<=5000?duration:1000);
            NPC_SetAnim(ent,SETANIM_BOTH,q13?getupAnim:BOTH_GETUP1,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
            gi.Printf("CRUSH02 KnockLease actor=%d phase=getup duration_ms=%d\n",ent->s.number,until-now);
        }
        if(phase==2&&now>=until){phase=0;guardUntil=now+1000;
            gi.Printf("CRUSH02 KnockLease actor=%d phase=ready guard_ms=1000\n",ent->s.number);
        }
        if(!phase)return false;
        const int anim=q13?(phase==1?downAnim:getupAnim):(phase==1?BOTH_KNOCKDOWN1:BOTH_GETUP1);
        if(ps.legsAnim!=anim||ps.torsoAnim!=anim)NPC_SetAnim(ent,SETANIM_BOTH,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
        ps.legsAnimTimer=ps.torsoAnimTimer=until-now;return true;
    }
};
struct State {
    kja_stun::Reaction active=kja_stun::Free;int anim=-1,savedPm=0,since=0;
    uint64_t liftedToken=0;bool haveLiftToken=false;KnockLease knockdown;
    int animAt=-1,legs=-1;unsigned loops=0; // CHOKEAIR13N
    kja_chokeair13o::Air air13o; // CHOKEAIR13O: real height above the floor, hysteresis
};
// CHOKEAIR13N (Claude, Nov 14 2026): length of a NON-looping clip of this body, 0 when it loops or is unknown. JKA's BOTH_CHOKE3 has
// loopFrames -1 (70 frames x 50 ms, animation.cfg): a held armed victim froze on its last frame (knees ~165/149 deg, standing legs)
// 3.5 s into the hold, because the held body skips Pmove and NPC_SetAnim never restarts the same clip.
inline int once_ms(gentity_t* ent,int anim){
    if(!ent||!ent->client||anim<0||anim>=MAX_ANIMATIONS)return 0;
    const int index=ent->client->clientInfo.animFileIndex;
    if(index<0||index>=level.numKnownAnimFileSets)return 0;
    const animation_t& a=level.knownAnimFileSets[index].animations[anim];
    if(a.loopFrames!=-1||a.numFrames<2)return 0;
    const int ms=int(a.numFrames)*(a.frameLerp<0?-int(a.frameLerp):int(a.frameLerp));
    return ms>0&&ms<=10000?ms:0;
}
// CHOKEAIR13N (kja_choke_air_loop): restart a finished non-looping JKA air choke while the victim is still up. True when restarted.
inline bool air_loop(gentity_t* ent,int anim,int& at,unsigned& loops){
    static cvar_t* loop=gi.cvar("kja_choke_air_loop","1",CVAR_ARCHIVE);
    if(!loop->integer||!ent||!ent->client||(anim!=BOTH_CHOKE3&&anim!=BOTH_CHOKE1))return false;
    const auto& ps=ent->client->ps;
    if(ps.legsAnim!=anim||ps.torsoAnim!=anim){at=-1;return false;}
    const int ms=once_ms(ent,anim);
    if(!ms||at<0||level.time<at){at=level.time;return false;}
    if(level.time-at<ms)return false;
    NPC_SetAnim(ent,SETANIM_BOTH,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|SETANIM_FLAG_RESTART);
    at=level.time;
    if(++loops==1)gi.Printf("CHOKEAIR13N JA air_loop actor=%d anim=%d clip_ms=%d\n",ent->s.number,anim,ms);
    return true;
}
inline void apply(gentity_t* ent,uint32_t mask,State& state,uint64_t token=0,bool motion=false,int motionAnim=-1) {
    if(!ent||!ent->client){state={};return;}
    playerState_t& ps=ent->client->ps;
    static cvar_t* air=gi.cvar("kja_choke_air_anim","1",CVAR_ARCHIVE);
    static cvar_t* grounded=gi.cvar("kja_choke_ground","1",CVAR_ARCHIVE);
    static cvar_t* downEnabled=gi.cvar("kja_choke_knockdown","1",CVAR_ARCHIVE);
    static bool logged=false;if(!logged){gi.Printf("CRUSH02 held config ground=%d air=%d knockdown=%d state=KnockLease\n",grounded->integer,air->integer,downEnabled->integer);logged=true;}
    // Use this manual timer only while a native hold owns the body (or its recovery is already in progress).
    const bool hold=kja_stun::held(mask)||state.knockdown.phase!=0;
    const bool down=hold&&state.knockdown.step(ent,mask,downEnabled->integer!=0,motion);
    const auto next=ent->health>0?kja_stun::reaction(down?mask|KJA_NPC_E_HELPLESS:mask):kja_stun::Free;
    if(next==kja_stun::Free) {
        if(state.active!=kja_stun::Free) {
            if(ps.pm_type==PM_FREEZE)ps.pm_type=static_cast<pmtype_t>(state.savedPm);
            if(ps.legsAnim==state.anim||(state.legs>=0&&ps.legsAnim==state.legs))ps.legsAnimTimer=0; // CHOKEAIR13N split legs
            if(ps.torsoAnim==state.anim)ps.torsoAnimTimer=0;
            ps.weaponTime=0;ps.weaponChargeTime=0;ent->client->fireDelay=0;
            ps.saberMove=ps.saberBounceMove=LS_READY;ps.saberBlocked=BLOCKED_NONE;
            VectorClear(ps.velocity);VectorClear(ps.moveDir);
        }
        // Remember this effect's lift across a stale heartbeat/recovery; no upward ratchet.
        const uint64_t lifted=state.liftedToken;const bool have=state.haveLiftToken;
        const auto recovery=state.knockdown;state={};state.liftedToken=lifted;state.haveLiftToken=have;state.knockdown=recovery;return;
    }
    const bool entered=state.active==kja_stun::Free;
    if(entered){state.savedPm=int(ps.pm_type);state.since=level.time;}
    for(int p=0;p<NUM_FORCE_POWERS;++p)
        if(ps.forcePowersActive&(1<<p))WP_ForcePowerStop(ent,forcePowers_t(p));
    if(ps.saberInFlight&&ps.saberEntityNum>0&&ps.saberEntityNum<ENTITYNUM_WORLD) {
        gentity_t* saber=&g_entities[ps.saberEntityNum];
        if(saber->inuse&&saber->owner==ent)WP_SaberCatch(ent,saber,qfalse);
    }
    ps.saberLockTime=0;ps.saberLockEnemy=ENTITYNUM_NONE;
    ps.saberMove=ps.saberBounceMove=LS_READY;ps.saberBlocked=BLOCKED_NONE;
    ps.weaponstate=WEAPON_READY;ps.weaponTime=0;ps.weaponChargeTime=0;ent->client->fireDelay=0;
    ps.forceJumpCharge=0;ps.forceJumpZStart=0;ps.forcePowersForced=0;
    ps.pm_time=0;ps.pm_flags&=~(PMF_TIME_KNOCKBACK|PMF_JUMP_HELD);
    VectorClear(ps.velocity);VectorClear(ps.moveDir);
    ent->client->buttons=ent->client->oldbuttons=ent->client->latched_buttons=0;
    kja_stun::hold_input(ent->client->usercmd);
    // The real saber entity must stop intercepting hits even though the NPC's think is skipped.
    const int sn=ps.saberEntityNum;
    if(sn>0&&sn<ENTITYNUM_WORLD&&g_entities[sn].inuse&&g_entities[sn].owner==ent) {
        g_entities[sn].contents=0;gi.linkentity(&g_entities[sn]);
    }
    if(!grounded->integer&&!motion&&next==kja_stun::Choke&&state.active!=kja_stun::Choke&&(!state.haveLiftToken||state.liftedToken!=token)) {
        state.liftedToken=token;state.haveLiftToken=true;
        // Collision-traced cosmetic lift, once per choke transition. No impulse, damage or JA grip timer.
        const float lift=gi.cvar("kja_stun_choke_lift_units","24",CVAR_ARCHIVE)->value;
        if(std::isfinite(lift)&&lift>0&&lift<=72) {
            vec3_t end;VectorCopy(ps.origin,end);end[2]+=lift;trace_t tr;
            gi.trace(&tr,ps.origin,ent->mins,ent->maxs,end,ent->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
            if(!tr.startsolid&&!tr.allsolid&&tr.fraction>0) {
                G_SetOrigin(ent,tr.endpos);VectorCopy(tr.endpos,ps.origin);VectorCopy(tr.endpos,ent->currentOrigin);
                ps.groundEntityNum=ENTITYNUM_NONE;gi.linkentity(ent);
            }
        }
    }
    // CHOKEAIR13O: one air/ground truth for a choked NPC (its real height above the floor, kja_choke_air_trace) for the CHOKE3/CHOKE1
    // pick, the grounded torso-only rule below and the GROUND status the bridge's CRUSH02 reads; the player keeps groundEntityNum.
    const bool airChoke=next==kja_stun::Choke&&ent->s.number!=0?kja_chokeair13o::airborne(ent,state.air13o):ps.groundEntityNum==ENTITYNUM_NONE;
    const int anim=down?(ent->NPC&&kja_groundclip13q_ja::on()?(state.knockdown.phase==1?state.knockdown.downAnim:state.knockdown.getupAnim):(state.knockdown.phase==1?BOTH_KNOCKDOWN1:BOTH_GETUP1)):motion&&motionAnim>=0?motionAnim:next==kja_stun::Choke?(air->integer&&airChoke&&ps.weapon!=WP_NONE&&PM_HasAnimation(ent,BOTH_CHOKE3)?BOTH_CHOKE3:BOTH_CHOKE1):next==kja_stun::Cower?BOTH_COWER1:BOTH_STAND1;
    // CHOKEAIR13N (kja_choke_ground_torso): JKA's own grip rule (game/wp_saber.cpp ForceGrip: "still on ground, only set anim on
    // torso" / "in air, set on whole body"). A grounded NPC victim keeps standing legs under the choke torso; in the air the whole
    // body plays the JKA air choke with kicking legs. The bridge's K2 standing clip (CRUSH02) still owns a qualified grounded victim.
    static cvar_t* torsoOnly=gi.cvar("kja_choke_ground_torso","1",CVAR_ARCHIVE);
    static bool airLogged=false;
    if(!airLogged){gi.Printf("CHOKEAIR13N JA config ground_torso=%d air_loop=%d\n",torsoOnly->integer,
        gi.cvar("kja_choke_air_loop","1",CVAR_ARCHIVE)->integer);airLogged=true;}
    const bool groundTorso=!down&&!motion&&next==kja_stun::Choke&&ent->s.number!=0&&torsoOnly->integer
        &&!airChoke&&PM_HasAnimation(ent,BOTH_STAND1); // CHOKEAIR13O
    const int legs=groundTorso?BOTH_STAND1:anim;
    if(!down&&(state.active!=next||ps.legsAnim!=legs||ps.torsoAnim!=anim)){
        if(legs==anim)NPC_SetAnim(ent,SETANIM_BOTH,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
        else{NPC_SetAnim(ent,SETANIM_LEGS,legs,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
            NPC_SetAnim(ent,SETANIM_TORSO,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);}
        const bool wasSplit=state.legs>=0&&state.legs!=state.anim;
        if(next==kja_stun::Choke&&ent->s.number!=0&&(state.active!=next||groundTorso!=wasSplit))
            gi.Printf("CHOKEAIR13N JA choke actor=%d mode=%s torso=%d legs=%d\n",ent->s.number,groundTorso?"ground_torso":"air_body",anim,legs);
    }
    if(!down&&!motion&&next==kja_stun::Choke&&ent->s.number!=0&&legs==anim)air_loop(ent,anim,state.animAt,state.loops);
    // Keep the loop owned even across HP feedback; no saved old attack is replayed on release.
    ps.legsAnimTimer=ps.legsAnimTimer<100?100:ps.legsAnimTimer;
    ps.torsoAnimTimer=ps.torsoAnimTimer<100?100:ps.torsoAnimTimer;
    ps.pm_type=motion?PM_NORMAL:PM_FREEZE;state.active=next;state.anim=anim;state.legs=legs; // CHOKEAIR13N
}
}
