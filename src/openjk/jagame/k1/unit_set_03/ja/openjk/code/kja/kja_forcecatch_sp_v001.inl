// Included once in SP combat, after the game and actor identity declarations.
#include "kja_forcecatch_sp_v001.h"
#include "wristvis233_peer_v001.h"
#include "surfaceflags.h"

#include "trackrocket243_wire_v001.h"
extern void G_MissileImpacted(gentity_t*,gentity_t*,vec3_t,vec3_t,int);
#include <optional>

namespace kja_forcecatch_sp {
using namespace kja_forcefix03;
constexpr float return_speed=840.f; // JA units per second
constexpr float offer_radius=96.f;  // JA units from the actual hand sample
struct Active {
    std::optional<CatchReceiver> state;
    ProjectileKey key{};
    SpSettlement settlement{};
    int missile=-1, catcher=-1, thrower=-1, last_time=0;
    vec3_t velocity{};
};
Active heldProjectile;

bool identity(gentity_t* actor,uint32_t id,uint32_t generation) {
    uint32_t actual=0,revision=0;
    return actor&&actor->inuse&&actor->client&&actor->health>0&&
           KJA_CompIdentity(actor,actual,revision)&&actual==id&&(actor->s.number==0 ? generation!=0 : revision==generation);
}
bool hand_sample(gentity_t* actor,vec3_t hand) {
    if(!actor||!actor->client) return false;
    VectorCopy(actor->client->renderInfo.handLPoint,hand);
    return finite({hand[0],hand[1],hand[2]})&&DistanceSquared(hand,actor->currentOrigin)<96.f*96.f&&
           DistanceSquared(hand,actor->currentOrigin)>1.f;
}
bool launch_vector(gentity_t* missile,gentity_t* catcher,gentity_t* thrower,const vec3_t hand,
                   vec3_t velocity,int fuse) {
    vec3_t target,dir;
    CalcEntitySpot(thrower,SPOT_CHEST,target);
    VectorSubtract(target,hand,dir);
    const float distance=VectorNormalize(dir);
    if(!(distance>1.f)||distance*1000.f/return_speed>=fuse||
       distance*1000.f/return_speed>=kja_forcefix02::return_timeout_ms) return false;
    trace_t trace;
    gi.trace(&trace,hand,missile->mins,missile->maxs,target,catcher->s.number,
             MASK_SOLID|CONTENTS_BODY,G2_NOCOLLIDE,0);
    if(trace.startsolid||trace.allsolid||trace.entityNum!=thrower->s.number) return false;
    VectorScale(dir,return_speed,velocity);
    return true;
}
void pose(gentity_t* actor,int anim) {
    NPC_SetAnim(actor,SETANIM_TORSO,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|SETANIM_FLAG_RESTART);
}
void move(gentity_t* missile,const vec3_t at) {
    G_SetOrigin(missile,at);
    gi.linkentity(missile);
}
void finish(gentity_t* missile,ReturnImpact outcome) {
    const auto action=heldProjectile.settlement;
    const auto key=heldProjectile.key;
    const auto& at=missile->currentOrigin;
    const Point point{at[0],at[1],at[2]};
    heldProjectile.state.reset();heldProjectile.missile=-1;
    gi.Printf("FORCEFIX04 catch phase=terminal token=%u owner=%08x time_ms=%d\n",
        key.launch,outcome.damage_owner,level.time);
    action.terminal(key,outcome,point);
}
}

bool KJA_ForceCatchOffer(gentity_t* missile,gentity_t* catcher,gentity_t* thrower,
                        const kja_forcefix03::ProjectileKey& key,const kja_forcefix03::CatchOffer& facts,
                        kja_forcefix03::CatchReceiver& state,kja_forcefix03::CatchCooldown& cooldown,
                        const kja_forcefix03::SpSettlement& settlement,int* drawn_roll) {
    using namespace kja_forcecatch_sp;
    if(heldProjectile.state||!missile||!missile->inuse||missile->s.eType!=ET_MISSILE||missile->owner!=thrower||
       !settlement.current||!settlement.claim||!settlement.terminal||
       !identity(catcher,key.catcher,key.catcher_generation)||!identity(thrower,key.thrower,key.thrower_generation)||
       !KJA_CompOpponents(catcher,thrower)||!settlement.current(key,missile)||
       KJA_NpcHeld(catcher)||KJA_NpcFrozen(catcher)) return false;
    vec3_t hand,to_hand,velocity,incoming;
    if(!hand_sample(catcher,hand)) return false;
    VectorSubtract(hand,missile->currentOrigin,to_hand);
    EvaluateTrajectoryDelta(&missile->s.pos,level.time,incoming);
    if(DotProduct(to_hand,incoming)<=0.f||DotProduct(to_hand,to_hand)>offer_radius*offer_radius||
       !launch_vector(missile,catcher,thrower,hand,velocity,facts.fuse_ms-kja_forcefix02::catch_hold_ms)) return false;
    trace_t reach;
    gi.trace(&reach,missile->currentOrigin,nullptr,nullptr,hand,catcher->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
    if(reach.startsolid||reach.allsolid||reach.fraction<1.f) return false;
    if(!state.offer(key,facts,cooldown,uint64_t(level.time),[&](const ProjectileKey& paid){
        if(!settlement.claim(paid,missile)) return false;
        pose(catcher,BOTH_FORCEGRIP_HOLD);
        move(missile,hand); // publishes the original entity at the left hand
        return true;
    }, drawn_roll ? +[] { return Q_irand(1, 20); } : nullptr, drawn_roll)) return false;
    heldProjectile.state.emplace(state);heldProjectile.key=key;heldProjectile.settlement=settlement;
    heldProjectile.missile=missile->s.number;heldProjectile.catcher=catcher->s.number;heldProjectile.thrower=thrower->s.number;
    heldProjectile.last_time=level.time;
    KJA_VfxWristMove(missile,vec3_origin);
    gi.Printf("FORCEFIX04 catch phase=held token=%u catcher=%08x thrower=%08x kind=%u time_ms=%d fuse_ms=%d\n",
        key.launch,key.catcher,key.thrower,unsigned(key.kind),level.time,facts.fuse_ms);
    return true;
}

bool KJA_ForceCatchRunMissile(gentity_t* missile) {
    using namespace kja_forcecatch_sp;
    if(!heldProjectile.state||missile->s.number!=heldProjectile.missile) return false;
    auto* catcher=&g_entities[heldProjectile.catcher];
    auto* thrower=&g_entities[heldProjectile.thrower];
    const auto& key=heldProjectile.key;
    const int elapsed=level.time-heldProjectile.last_time;
    if(elapsed<0||!identity(catcher,key.catcher,key.catcher_generation)||
       !identity(thrower,key.thrower,key.thrower_generation)||!KJA_CompOpponents(catcher,thrower)||
       !heldProjectile.settlement.current(key,missile)||
       (heldProjectile.state->state()==Flight::held&&(KJA_NpcHeld(catcher)||KJA_NpcFrozen(catcher)))) {
        finish(missile,{});G_FreeEntity(missile);return true;
    }
    heldProjectile.last_time=level.time;
    if(heldProjectile.state->state()==Flight::held) {
        vec3_t hand;
        if(!hand_sample(catcher,hand)) {finish(missile,{});G_FreeEntity(missile);return true;}
        move(missile,hand);
        const bool released=heldProjectile.state->release(key,uint64_t(level.time),[&](const ProjectileKey&,int fuse){
            if(!launch_vector(missile,catcher,thrower,hand,heldProjectile.velocity,fuse)) return false;
            pose(catcher,BOTH_FORCEGRIP_RELEASE);
            gi.Printf("FORCEFIX04 catch phase=release token=%u time_ms=%d return_units_s=%.0f\n",
                key.launch,level.time,double(return_speed));
            return true;
        });
        if(heldProjectile.state->state()==Flight::retired) {finish(missile,{});G_FreeEntity(missile);}
        else if (released) KJA_VfxWristDeflect(missile,vec3_origin,heldProjectile.velocity);
        else KJA_VfxWristMove(missile,vec3_origin);
        return true;
    }
    const auto now=uint64_t(level.time);
    if(heldProjectile.state->return_expired(now)) {finish(missile,{});G_FreeEntity(missile);return true;}
    if(!elapsed) return true;
    vec3_t next;
    VectorMA(missile->currentOrigin,float(elapsed)*.001f,heldProjectile.velocity,next);
    trace_t trace;
    gi.trace(&trace,missile->currentOrigin,missile->mins,missile->maxs,next,catcher->s.number,
             MASK_SOLID|CONTENTS_BODY,G2_NOCOLLIDE,0);
    if(!trace.startsolid&&!trace.allsolid&&trace.fraction>=1.f) {
        move(missile,next);
        KJA_VfxWristMove(missile,heldProjectile.velocity);
        return true;
    }
    // Route a returned authored rocket through the same stock impact as an
    // outbound hit. Catch's existing swept return owns the original entity.
    if (key.kind==Ordnance::rocket && missile->classname &&
        (!Q_stricmp(missile->classname,"kja_wrist_rocket") ||
         !Q_stricmp(missile->classname,"kja_player_wrist_rocket")) &&
        gi.cvar("kja_trackrocket243","0",CVAR_INIT)->integer &&
        trackrocket243::channel().open(false) &&
        !trace.startsolid && !trace.allsolid && !(trace.surfaceFlags&SURF_NOIMPACT)) {
        missile->owner=catcher;
        move(missile,trace.endpos);
        G_MissileImpacted(missile,&g_entities[trace.entityNum],trace.endpos,trace.plane.normal,HL_NONE);
        finish(missile,{});
        return true;
    }
    if(!trace.startsolid&&!trace.allsolid) {
        move(missile,trace.endpos);
        if (!(trace.surfaceFlags&SURF_NOIMPACT))
            KJA_VfxWristImpact(missile,trace.endpos,trace.plane.normal,heldProjectile.velocity);
    }
    const auto impact=heldProjectile.state->arrive(key,now,trace.entityNum==thrower->s.number,
                                           !trace.startsolid&&!trace.allsolid);
    finish(missile,impact);G_FreeEntity(missile);return true;
}

void KJA_ForceCatchFree(gentity_t* missile) {
    using namespace kja_forcecatch_sp;
    if(heldProjectile.state&&missile->s.number==heldProjectile.missile) finish(missile,{});
}
