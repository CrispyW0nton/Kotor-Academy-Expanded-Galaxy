#pragma once
// GPL-2.0-only. GRIP02 (c007 F5, 2026-10-06): versioned copy of kja_grip_body_GRIP01_v002.h. Compiled both against JKA and
// API doubles. No ForceGrip/G_Damage/FP API calls. With Values flags == 0 every path below is the GRIP01 v002 behaviour.
// Flags (protocol/kja_grip_GRIP02_v001.h):
//  HoverFloor        hold height = box-traced floor under the victim + lift_units, at any camera pitch. The begin lift is
//                    absolute, so STUN01's earlier Choke lift (+24) is never added a second time.
//  YawAim            drag target = player origin + yaw direction * grab distance (horizontal player->victim distance at the
//                    hold begin, clamped to [48, range_units]). View pitch is ignored.
//  (either flag)     xy and z move as separate traces and xy slides once along a blocking plane, so floor or wall contact
//                    cannot freeze the drag. follow_speed_units caps xy and z separately.
//  SuspendOnRelease  soft ends (F-up, tap, cap, range, LOS, player held, pause, menu, focus) -> Suspended: zero velocity, the
//                    choke/crush pose and STUN01 gates are kept and think/Pmove stay skipped. EffectGone, Death or a hard
//                    boundary -> Falling -> Landed. The landed post-crush presentation is not used.
#include "../../../../protocol/kja_grip_GRIP02_v001.h"
#include "kja_stun_body_GRIP01_v002.h"
#include <cmath>
#include "kja_grip_motion_CRUSH03_v001.h"
#include "dominion_camera_v001.h"
#include "../../../../protocol/dominion_ground_v001.h"
namespace kja_grip_body {
using namespace kja_grip;
constexpr uint32_t WoundRow=50, CrushRow=177; // Paired native spell rows.
inline bool controlled_grip(const Grant* grant){
    return grant&&grant->values.reserved[1]==0x314a4647u&&
        (((grant->spell==9||grant->spell==WoundRow)&&grant->status==7)||
         (grant->spell==32&&(grant->status==7||grant->status==10))||
         (grant->spell==CrushRow&&grant->status==15));
}
inline bool ground_lift(const Grant* grant){
    return controlled_grip(grant)&&grant->authorized&&grant->spell==32&&grant->status==7&&
        (grant->values.reserved[0]&kja_dominion_ground::GroundLift)!=0;
}
constexpr float MinGrab=48.f,FloorProbe=512.f,DegToRad=0.0174532925199433f;
// Player pose for YawAim, sampled by the caller. valid=false falls back to the legacy view aim.
struct Aim {float player[3]{};float yaw=0,pitch=0;bool valid=false;
    float hand[3]{},headOffset=0;bool handValid=false;};
struct State {
    bool massGrip=false,wound=false,groundTaken=false;unsigned groupSlot=0;
    Hold hold;Values values{};uint32_t id=0,epoch=0;int lastTime=-1,anim=BOTH_CHOKE1;
    float fallVelocity=0;bool touched=false;vec3_t release{};uint64_t effectId=0;
    bool throwing=false;float throwXY[2]{}; // CRUSH02: one release; existing KnockLease
    bool jka=false,controlled=false,blocked=false,heldDead=false,impact=false;int deadAt=0;unsigned impactDamage=0;
    float motion[3]{},holdPoint[3]{},headOffset=0,swing[2]{},swingRate[2]{};
    float releaseSpeed=0,releaseDirection[3]{};
    // GRIP02 diagnostics and drag state.
    float grab=0,floorZ=0,aimPoint[3]{},pitch=0;bool haveFloor=false;uint64_t suspendedAt=0;uint32_t suspendReason=None;
    int airAnimAt=-1;unsigned airLoops=0; // CHOKEAIR13N: restart clock of the non-looping JKA air choke
};
inline void move(gentity_t* e,const vec3_t end,trace_t& tr){
    auto& ps=e->client->ps;
    gi.trace(&tr,ps.origin,e->mins,e->maxs,end,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    if(tr.startsolid||tr.allsolid)return;
    G_SetOrigin(e,tr.endpos);VectorCopy(tr.endpos,ps.origin);VectorCopy(tr.endpos,e->currentOrigin);gi.linkentity(e);
}
// Resting origin z under (x,y) at the body's current height: a downward box trace with the body's own bounds.
inline bool floor_under(gentity_t* e,float probe,float& z){
    auto& ps=e->client->ps;vec3_t end;VectorCopy(ps.origin,end);end[2]-=probe;trace_t tr;
    gi.trace(&tr,ps.origin,e->mins,e->maxs,end,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    if(tr.startsolid||tr.allsolid||tr.fraction>=1.f)return false;
    z=tr.endpos[2];return true;
}
// Horizontal move with one slide along the blocking plane.
inline void slide_xy(gentity_t* e,const float dx,const float dy){
    auto& ps=e->client->ps;vec3_t end;VectorCopy(ps.origin,end);end[0]+=dx;end[1]+=dy;trace_t tr;move(e,end,tr);
    if(tr.startsolid||tr.allsolid||tr.fraction>=1.f)return;
    float rest[2]={dx*(1.f-tr.fraction),dy*(1.f-tr.fraction)};
    const float n0=tr.plane.normal[0],n1=tr.plane.normal[1],nn=n0*n0+n1*n1;
    if(nn<1e-6f)return; // floor/ceiling contact: nothing left to project horizontally
    const float into=(rest[0]*n0+rest[1]*n1)/nn;rest[0]-=n0*into;rest[1]-=n1*into;
    if(rest[0]*rest[0]+rest[1]*rest[1]<1e-6f)return;
    VectorCopy(ps.origin,end);end[0]+=rest[0];end[1]+=rest[1];trace_t second;move(e,end,second);
}
inline void move_z(gentity_t* e,float dz){
    if(dz==0)return;auto& ps=e->client->ps;vec3_t end;VectorCopy(ps.origin,end);end[2]+=dz;trace_t tr;move(e,end,tr);
}
inline float clampf(float v,float lo,float hi){return v<lo?lo:v>hi?hi:v;}
inline void release(State& s,gentity_t* e,uint32_t why){
    if(s.hold.phase!=Holding&&s.hold.phase!=Suspended)return;
    s.hold.phase=Falling;s.hold.reason=why;s.fallVelocity=0;
    VectorCopy(e->client->ps.origin,s.release);
}
// K2 already killed this victim. Retain only its physics/presentation, without a damage/death replay.
inline void death_pose(State& s,gentity_t* e,int time){
    if(s.heldDead)return;
    s.heldDead=true;s.deadAt=time;
    // A body already down must keep that down pose; restarting a standing death would pop upright.
    if(s.hold.phase==Landed||s.impact){
        s.anim=e->client->ps.legsAnim;
    }else s.anim=PM_HasAnimation(e,BOTH_DEATH17)?BOTH_DEATH17:PM_HasAnimation(e,BOTH_DEATH1)?BOTH_DEATH1:s.anim;
}
inline void suspend(State& s,gentity_t* e,uint32_t why,uint64_t now){
    if(s.hold.phase!=Holding)return;
    s.hold.phase=Suspended;s.hold.reason=why;s.suspendReason=why;s.suspendedAt=now;s.fallVelocity=0;
    VectorCopy(e->client->ps.origin,s.release);VectorClear(e->client->ps.velocity);
}
// Post-drop Crush is a presentation of the SAME live native effect, not a new effect/timer.
// Status 15 intentionally remains HELPLESS in STUN01; globally making it CHOKED would
// cause STUN01's cosmetic lift before the separately authorized Crush lift.
inline bool post_release_crush(const State& s,const Grant* a,uint32_t mask,uint32_t stop){
    // These three conditions end displacement only; they do not remove K2's victim effect.
    const bool movementOnly=stop==None||stop==Range||stop==LOS||stop==PlayerHeld;
    return s.touched&&s.hold.phase==Landed&&s.values.mode==LiftMoveCrush&&movementOnly
        &&!has(s.values,SuspendOnRelease) // GRIP02: the victim is suspended until the effect ends; no landed replay
        &&a&&a->authorized&&a->release_reason==None&&a->effect_id&&a->effect_id==s.effectId
        &&a->id==s.id&&a->owner_epoch==s.epoch&&a->revision==s.hold.revision
        &&(mask&KJA_NPC_E_HELPLESS);
}
inline bool landed_reaction(State& s,gentity_t* e,const Grant* a,uint32_t mask,uint64_t token,
                            uint32_t stop,kja_stun_body::State& reaction){
    if(s.heldDead){
        // A corpse never gets up or resumes AI in the frame before K2 takes back its native body.
        kja_stun::hold_input(e->client->usercmd);VectorClear(e->client->ps.velocity);
        if(e->client->ps.legsAnim!=s.anim||e->client->ps.torsoAnim!=s.anim)
            NPC_SetAnim(e,SETANIM_BOTH,s.anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
        return true;
    }
    if((mask&KJA_NPC_E_KNOCKDOWN)||reaction.knockdown.phase){
        const uint32_t presentation=mask|((s.jka&&s.throwing&&(mask&KJA_NPC_E_KNOCKDOWN))?KJA_NPC_E_HELPLESS:0u);
        kja_stun_body::apply(e,presentation,reaction,token);return true; // shared held KnockLease owns down/getup, never a second timer
    }
    const bool crush=e->health>0&&post_release_crush(s,a,mask,stop);
    kja_stun_body::apply(e,crush?mask|KJA_NPC_E_CHOKED_STUN01:mask,reaction,token);
    if(!(mask&KJA_NPC_E_HELPLESS))s.touched=false;
    // ENEMY01 must not overwrite this presentation with generic HELPLESS idle in the same tick.
    return crush;
}
// GRIP02 hover lift at the hold begin: floor + lift, absolute. Returns false when no floor is found (no lift then).
inline bool hover_lift(State& s,gentity_t* e){
    float z=0;s.haveFloor=floor_under(e,s.values.lift_units+FloorProbe,z);if(!s.haveFloor)return false;
    s.floorZ=z;move_z(e,z+s.values.lift_units-e->client->ps.origin[2]);return true;
}
// True means this adapter handled motion OR the authorized post-drop reaction.
// ENEMY01 skips its generic reaction writer and normal NPC AI/Pmove for that body.
inline bool step(State& s,gentity_t* e,const Grant* authorization,uint32_t mask,uint64_t token,
                 bool held,uint32_t stop,bool paused,const vec3_t aim,uint64_t now,int time,
                 kja_stun_body::State& reaction,int crushAnim=BOTH_CHOKE1,const Aim* yaw=nullptr,bool throwEnabled=false,bool jkaMode=false,bool heldDeadEnabled=false,bool localPushTakeover=false){
    if(!e||!e->client)return false;auto& ps=e->client->ps;
    const bool airborne=s.hold.phase==Holding||s.hold.phase==Falling||s.hold.phase==Suspended;
    // Consume a pending authorization at a boundary; resuming must not replay it.
    if(stop&&authorization&&!airborne)
        s.hold.revision=authorization->revision;
    const bool scoped=controlled_grip(authorization);
    if(authorization&&(authorization->spell==WoundRow||authorization->spell==CrushRow)&&!scoped)authorization=nullptr;
    if(authorization&&authorization->authorized&&authorization->revision!=s.hold.revision&&!stop&&(!scoped||held)
       &&(mask&KJA_NPC_E_HELPLESS)&&authorization->values.mode!=K2Hold&&!airborne){
        s.controlled=scoped;s.wound=authorization->spell==WoundRow;
        s.jka=jkaMode||s.controlled;s.heldDead=false;s.impact=false;s.impactDamage=0;
        for(float& v:s.motion)v=0;for(float& v:s.swing)v=0;for(float& v:s.swingRate)v=0;
        s.headOffset=yaw&&yaw->headOffset>0?yaw->headOffset:36.f;
        s.values=authorization->values;s.massGrip=authorization->spell==32&&(!scoped||authorization->status==7);s.groupSlot=s.controlled?(authorization->values.reserved[0]>>8)&3u:authorization->slot;
        if(s.jka)s.values.reserved[0]=0; // full 3D view/hand carry, no world-floor suspension
        s.id=authorization->id;s.epoch=authorization->owner_epoch;s.effectId=authorization->effect_id;
        s.hold.begin(authorization->revision,held,now);s.lastTime=time;s.touched=true;
        s.groundTaken=ground_lift(authorization);
        if(s.groundTaken||localPushTakeover)reaction.knockdown={};
        s.anim=!scoped&&s.massGrip&&PM_HasAnimation(e,BOTH_FD_GRIPHOLD)?BOTH_FD_GRIPHOLD:crushAnim;
        s.suspendedAt=0;s.suspendReason=None;s.haveFloor=false;
        s.throwing=false;s.throwXY[0]=s.throwXY[1]=0;s.airAnimAt=-1;s.airLoops=0; // CHOKEAIR13N
        // GRIP02: grab distance = horizontal player->victim distance now, clamped to [48, range].
        if(yaw&&yaw->valid){const float dx=ps.origin[0]-yaw->player[0],dy=ps.origin[1]-yaw->player[1];
            const float hi=s.values.range_units>MinGrab?s.values.range_units:MinGrab;
            s.grab=clampf(std::sqrt(dx*dx+dy*dy),MinGrab,hi);
            if(scoped&&yaw->handValid){
                const float offset[3]={ps.origin[0]-yaw->hand[0],ps.origin[1]-yaw->hand[1],
                                       ps.origin[2]+s.headOffset-yaw->hand[2]};
                s.grab=kja_grip_motion::clamp(kja_grip_motion::length(offset),128.f,256.f);
            }
        }
        else s.grab=s.values.follow_distance_units;
        // STUN01 may have seen the status one frame before this separate mapping. Never lift twice.
        const bool alreadyLifted=reaction.active==kja_stun::Choke&&reaction.haveLiftToken&&reaction.liftedToken==token;
        reaction.haveLiftToken=true;reaction.liftedToken=token;
        kja_stun_body::apply(e,s.groundTaken?mask&~KJA_NPC_E_KNOCKDOWN:mask,reaction,token,true,s.anim);
        ps.pm_type=PM_NORMAL;
        if(has(s.values,HoverFloor)){if(s.values.lift_units>0)hover_lift(s,e);}
        else if(!alreadyLifted&&s.values.lift_units>0){vec3_t end;VectorCopy(ps.origin,end);end[2]+=s.values.lift_units;
            trace_t tr;move(e,end,tr);}
        ps.groundEntityNum=ENTITYNUM_NONE;

    }
    if(!s.touched)return false;
    // Any mask revision within this grip episode must not retrigger STUN01's cosmetic lift.
    reaction.haveLiftToken=true;reaction.liftedToken=token;
    if(!s.controlled&&heldDeadEnabled&&s.jka&&authorization&&authorization->authorized
       &&authorization->values.reserved[2]==0x33444847u&&!s.heldDead){
        s.heldDead=true;s.deadAt=time;
        s.anim=PM_HasAnimation(e,BOTH_DEATH17)?BOTH_DEATH17:PM_HasAnimation(e,BOTH_DEATH1)?BOTH_DEATH1:s.anim;
        gi.Printf("CRUSH03 held_dead actor=%d animation=%d ragdoll=pose_swing native_death=unchanged\n",e->s.number,s.anim);
    }
    const bool applied=authorization&&authorization->authorized&&((mask&KJA_NPC_E_HELPLESS)||s.heldDead);
    const uint32_t boundary=stop?stop:authorization?authorization->release_reason:uint32_t(Stale);
    if(s.hold.phase==Holding){
        uint32_t why=stop2(s.hold,s.values,held,applied,boundary,now);
        if(s.jka&&s.heldDead&&!boundary&&held&&applied)why=None; // corpse stays until F-up; safety boundaries still win
        if(s.jka&&!s.controlled&&paused&&(why==Pause||why==Menu))why=None;
        if(why){if(has(s.values,SuspendOnRelease)&&soft(why))suspend(s,e,why,now);else release(s,e,why);
            if(s.jka&&s.hold.phase==Falling){
                const bool viewGrip=s.values.reserved[1]==0x314a4647u;
                const bool deliberate=!s.hold.automatic&&((s.massGrip||viewGrip)?why==FUp:
                    (why==FUp||why==EffectGone||why==Cap||why==AutoHold));
                if(!s.controlled&&(s.massGrip||(viewGrip&&throwEnabled))&&deliberate&&yaw&&yaw->valid){
                    const float p=yaw->pitch*DegToRad,r=yaw->yaw*DegToRad;
                    s.motion[0]=420.f*std::cos(p)*std::cos(r);s.motion[1]=420.f*std::cos(p)*std::sin(r);
                    s.motion[2]=80.f-420.f*std::sin(p);
                    if(s.massGrip&&!s.heldDead&&PM_HasAnimation(e,BOTH_FD_GRIPFLY))s.anim=BOTH_FD_GRIPFLY;
                }
                float velocity[3]{};s.releaseSpeed=kja_grip_motion::length(s.motion);
                for(int k=0;k<3;++k)s.releaseDirection[k]=s.releaseSpeed>0?s.motion[k]/s.releaseSpeed:0.f;
                s.throwing=kja_grip_motion::release(s.motion,velocity,(throwEnabled||s.massGrip)&&deliberate);
                s.throwXY[0]=velocity[0];s.throwXY[1]=velocity[1];s.fallVelocity=velocity[2];
                gi.Printf("CRUSH03 release actor=%d speed=%.3f direction=(%.4f,%.4f,%.4f) result=%s cap=500 held_dead=%d reason=%s\n",
                    e->s.number,s.releaseSpeed,s.releaseDirection[0],s.releaseDirection[1],s.releaseDirection[2],
                    s.throwing?"thrown":"dropped",int(s.heldDead),reason_name(why));
            }
            // Mode 0 is the exact 13g fixed-facing throw.
            float floor=0;
            if(!s.jka&&throwEnabled&&why==FUp&&s.hold.phase==Falling&&s.values.mode==HoldMove&&yaw&&yaw->valid
                &&floor_under(e,FloorProbe,floor)&&ps.origin[2]-floor>4.f){
                const float v=clampf(s.values.throw_strength>0?s.values.throw_strength:240.f,1.f,600.f);
                const float r=yaw->yaw*DegToRad;s.throwXY[0]=std::cos(r)*v;s.throwXY[1]=std::sin(r)*v;
                s.fallVelocity=clampf(s.values.up_velocity,0.f,300.f);s.throwing=true;
            }
            if(!s.jka){const float speed=std::sqrt(s.throwXY[0]*s.throwXY[0]+s.throwXY[1]*s.throwXY[1]+s.fallVelocity*s.fallVelocity);
                gi.Printf("CRUSH03 release actor=%d speed=%.3f direction=(%.4f,%.4f,%.4f) result=%s mode=0 reason=%s\n",
                    e->s.number,speed,speed>0?s.throwXY[0]/speed:0.f,speed>0?s.throwXY[1]/speed:0.f,
                    speed>0?s.fallVelocity/speed:0.f,s.throwing?"thrown":"dropped",reason_name(why));}

        }
    }
    else if(s.hold.phase==Suspended){
        const uint32_t why=suspended_end(applied,boundary);
        if(why)release(s,e,why);
    }
    if(s.hold.phase!=Holding&&s.hold.phase!=Falling&&s.hold.phase!=Suspended){
        return landed_reaction(s,e,authorization,mask,token,stop,reaction);
    }
    // Retain all STUN01 attack/Force/saber gates, then yield only physics and the presentation anim.
    const uint32_t presentMask=s.groundTaken&&s.hold.phase==Holding?mask&~KJA_NPC_E_KNOCKDOWN:mask;
    const uint32_t presentation=s.heldDead?KJA_NPC_E_HELPLESS:
        presentMask|((s.jka&&s.throwing&&s.impact&&(presentMask&KJA_NPC_E_KNOCKDOWN))?KJA_NPC_E_HELPLESS:0u);
    kja_stun_body::apply(e,presentation,reaction,token,true,s.anim);ps.pm_type=PM_NORMAL;
    if(s.groundTaken&&s.hold.phase==Holding&&(mask&KJA_NPC_E_KNOCKDOWN))
        reaction.knockdown.latched=true; // This native knockdown preceded the lift. Do not replay it on drop.
    kja_stun::hold_input(e->client->usercmd);VectorClear(ps.velocity);VectorClear(ps.moveDir);
    const float dt=s.lastTime<0||time<s.lastTime?0.f:float(time-s.lastTime)*.001f;s.lastTime=time;
    s.blocked=false;
    const bool split=has(s.values,HoverFloor)||has(s.values,YawAim);
    if(!paused&&dt>0&&s.hold.phase!=Suspended){
        // Small bounded substeps avoid long-frame tunnelling. This is an integration step, not a balance timer.
        float remain=dt<.25f?dt:.25f;
        while(remain>0){const float h=remain<.02f?remain:.02f;remain-=h;
            if(s.jka&&remain<.000001f)remain=0; // do not erase motion with a floating-point tail substep
            vec3_t end;VectorCopy(ps.origin,end);
            if(s.hold.phase==Holding&&s.jka&&yaw&&yaw->valid){
                const float* hand=yaw->handValid?yaw->hand:yaw->player;
                float head[3]={ps.origin[0],ps.origin[1],ps.origin[2]+s.headOffset};
                float delta[3]={head[0]-hand[0],head[1]-hand[1],head[2]-hand[2]};
                const float distance=s.controlled?s.grab:kja_grip_motion::clamp(kja_grip_motion::length(delta),128.f,256.f);
                const float p=(yaw->pitch-10.f)*DegToRad,r=yaw->yaw*DegToRad;
                float target[3]={hand[0]+std::cos(p)*std::cos(r)*distance,
                    hand[1]+std::cos(p)*std::sin(r)*distance,hand[2]-std::sin(p)*distance};
                // Each member follows the same hand ray and response as Wound.
                // Spread by the ordinal of its native grant so targets have room to move.
                if(s.massGrip&&s.groupSlot){
                    const float side=float((s.groupSlot+1)/2)*38.f*(s.groupSlot%2?1.f:-1.f);
                    target[0]-=std::sin(r)*side;target[1]+=std::cos(r)*side;
                    target[2]+=float(s.groupSlot/3)*10.f;
                }
                for(int k=0;k<3;++k){s.aimPoint[k]=target[k];delta[k]=target[k]-head[k];}
                float velocity[3]{};
                kja_grip_motion::follow(delta,h,velocity);
                vec3_t from;VectorCopy(ps.origin,from);
                for(int k=0;k<3;++k)end[k]+=velocity[k]*h;
                trace_t tr;move(e,end,tr);int ground=ENTITYNUM_NONE;
                s.blocked|=tr.startsolid||tr.allsolid||tr.fraction<1.f;
                if(!tr.startsolid&&!tr.allsolid&&tr.fraction<1.f){
                    if(tr.plane.normal[2]>=.7f)ground=tr.entityNum;
                    vec3_t rest;for(int k=0;k<3;++k)rest[k]=end[k]-ps.origin[k];
                    const float into=rest[0]*tr.plane.normal[0]+rest[1]*tr.plane.normal[1]+rest[2]*tr.plane.normal[2];
                    for(int k=0;k<3;++k)end[k]=ps.origin[k]+rest[k]-tr.plane.normal[k]*into;
                    trace_t slide;move(e,end,slide);
                    if(!slide.startsolid&&!slide.allsolid&&slide.fraction<1.f&&slide.plane.normal[2]>=.7f)ground=slide.entityNum;
                }
                for(int k=0;k<3;++k)s.motion[k]=(ps.origin[k]-from[k])/h;
                if(s.heldDead)kja_grip_motion::swing(s.motion,h,s.swing,s.swingRate);
                ps.groundEntityNum=ground;
            }else if(s.hold.phase==Holding&&!split){
                float d[3]={aim[0]-end[0],aim[1]-end[1],aim[2]-end[2]};
                const float len=std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
                const float max=s.values.follow_speed_units*h;
                const float scale=len>max&&len>0?max/len:1.f;
                for(int j=0;j<3;++j)end[j]+=d[j]*scale;
                trace_t tr;move(e,end,tr);ps.groundEntityNum=ENTITYNUM_NONE;
            }else if(s.hold.phase==Holding){
                // GRIP02: xy toward the yaw (or legacy view) target, then z toward floor+lift (or the legacy aim z).
                float target[3]={aim[0],aim[1],aim[2]};
                if(s.values.reserved[1]!=0x314a4647u&&has(s.values,YawAim)&&yaw&&yaw->valid){const float r=yaw->yaw*DegToRad;
                    target[0]=yaw->player[0]+std::cos(r)*s.grab;target[1]=yaw->player[1]+std::sin(r)*s.grab;
                    if(!has(s.values,HoverFloor))target[2]=end[2];}
                const float max=s.values.follow_speed_units*h;
                float dx=target[0]-end[0],dy=target[1]-end[1];const float len=std::sqrt(dx*dx+dy*dy);
                if(len>max&&len>0){dx*=max/len;dy*=max/len;}
                if(dx!=0||dy!=0)slide_xy(e,dx,dy);
                if(has(s.values,HoverFloor)){float z=0;
                    if(floor_under(e,s.values.lift_units+FloorProbe,z)){s.haveFloor=true;s.floorZ=z;target[2]=z+s.values.lift_units;}
                    else target[2]=ps.origin[2]; // no floor found: keep the current height
                }
                move_z(e,clampf(target[2]-ps.origin[2],-max,max));
                VectorCopy(target,s.aimPoint);ps.groundEntityNum=ENTITYNUM_NONE;
            }else{
                const float gravity=ps.gravity>0?float(ps.gravity):0.f;
                if(s.throwing&&s.jka){
                    end[0]+=s.throwXY[0]*h;end[1]+=s.throwXY[1]*h;
                    end[2]+=s.fallVelocity*h-.5f*gravity*h*h;
                    s.fallVelocity-=gravity*h;trace_t hit;move(e,end,hit);
                    if(!hit.startsolid&&!hit.allsolid&&hit.fraction<1.f){
                        if(!s.impact){
                            s.impact=true;
                            const float speed=std::sqrt(s.throwXY[0]*s.throwXY[0]+s.throwXY[1]*s.throwXY[1]+s.fallVelocity*s.fallVelocity);
                            const float magnitude=speed*float(e->mass)/50.f;
                            // DoImpact's nonvehicle self-injury branch; native K2 effect is optional.
                            if((s.massGrip&&magnitude>=80.f)||(ps.weapon!=WP_SABER&&((magnitude>=100.f+float(e->health))||magnitude>=700.f)))
                                s.impactDamage=unsigned(magnitude/80.f);
                        }
                        float v[3]={s.throwXY[0],s.throwXY[1],s.fallVelocity};
                        const float into=v[0]*hit.plane.normal[0]+v[1]*hit.plane.normal[1]+v[2]*hit.plane.normal[2];
                        if(into<0)for(int k=0;k<3;++k)v[k]-=hit.plane.normal[k]*into;
                        s.throwXY[0]=v[0];s.throwXY[1]=v[1];s.fallVelocity=v[2];
                        if(hit.plane.normal[2]>=.7f){s.hold.phase=Landed;s.fallVelocity=0;ps.groundEntityNum=hit.entityNum;break;}
                    }
                    ps.groundEntityNum=ENTITYNUM_NONE;continue;
                }
                if(s.throwing){slide_xy(e,s.throwXY[0]*h,s.throwXY[1]*h);VectorCopy(ps.origin,end);}
                else{end[0]=s.release[0];end[1]=s.release[1];}
                end[2]+=s.fallVelocity*h-.5f*gravity*h*h;
                s.fallVelocity-=gravity*h;trace_t tr;move(e,end,tr);
                if(!tr.startsolid&&!tr.allsolid&&tr.fraction<1.f&&tr.plane.normal[2]>=.7f){
                    s.hold.phase=Landed;s.fallVelocity=0;ps.groundEntityNum=tr.entityNum;break;
                }
                ps.groundEntityNum=ENTITYNUM_NONE;
            }
        }
    }
    if(s.jka){
        if(s.hold.phase==Holding){
            if(paused)for(float& v:s.motion)v=0;
            VectorCopy(s.motion,ps.velocity);
        }else if(s.hold.phase==Falling){
            ps.velocity[0]=s.throwXY[0];ps.velocity[1]=s.throwXY[1];ps.velocity[2]=s.fallVelocity;
        }
        // Keep the corpse pose pivot attached to the body during flight, rather than its old world-space hold point.
        for(int k=0;k<3;++k)s.holdPoint[k]=ps.origin[k];s.holdPoint[2]+=s.headOffset;
    }
    if(s.hold.phase==Suspended)ps.groundEntityNum=ENTITYNUM_NONE;
    if(yaw&&yaw->valid)s.pitch=yaw->pitch;
    if((s.hold.phase==Holding||s.hold.phase==Falling||s.hold.phase==Suspended)&&!reaction.knockdown.phase){
        if(ps.torsoAnim!=s.anim||ps.legsAnim!=s.anim)NPC_SetAnim(e,SETANIM_BOTH,s.anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
        else if(!s.heldDead)kja_stun_body::air_loop(e,s.anim,s.airAnimAt,s.airLoops); // CHOKEAIR13N: the JKA air choke keeps kicking
    }
    if(s.hold.phase==Landed)return landed_reaction(s,e,authorization,mask,token,stop,reaction);
    // PM_FREEZE may not pin a held/falling/suspended body, even when K2's status is still active.
    ps.pm_type=PM_NORMAL;return true;
}
inline void npc_gesture(gentity_t* caster){
    NPC_SetAnim(caster,SETANIM_TORSO,BOTH_FORCEGRIP_HOLD,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
}
}
