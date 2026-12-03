// GRENADE01 v001 (Claude, 2026-11-07). GPL-2.0-only (OpenJK).
// ONE shared JA grenade projectile path for the player (IT01 / bridge G key) and NPCs (NPCMODES01, FOUNDRYAI01):
//   kja_grenade_ja::velocity()  - launch start + velocity from a view (player aim) with the type's speed
//   kja_grenade_ja::trace_arc() - the same hull/gravity flight traced segment by segment (aim preview, NPC planning)
//   kja_grenade_ja::launch()    - native WP_THERMAL entity (WP_DropThermal), JA damage zeroed, flight/fuse/contact per type
//   kja_grenade_ja::aim_frame() - player aim preview: reads the bridge's aim, publishes the predicted arc, aim/throw pose
// Effects stay K2's (IT01 Event 8 -> k_sup_grenade); JA never applies grenade damage or status.
// Include after g_local.h / b_local.h / w_local.h. Header-only (inline): one definition in every translation unit.
#pragma once
#include "../../../../protocol/kja_grenade_GRENADE01_v001.h"
#include "../game/g_functions.h"
extern gentity_t* WP_DropThermal(gentity_t* ent);
#include "kja_grenade_hold_GUNPLAY01_v001.h"
#include "kja_grenade13n_ja_GRENADE13N_v001.h" // GRENADE13N v001: settings (GRENADE01 Aim reserved words), throw speed, bounce, fuse
#include "kja_npc_game_ENEMY01_v002.h" // GRENADE13N: KJA_NpcHeld / KJA_NpcFrozen (GUNPLAY01 hold pose) declared here, so unit 177 also builds from s3 (source_dependency_v001 put it in the .cpp)
namespace kja_grenade_ja {
using kja_grenade::Spec;
struct Channel {
    HANDLE handle=nullptr;kja_grenade::Block* data=nullptr;int retry_at=0;
    // OpenFileMapping only: the K2 bridge owns the mapping (same rule as HEAT01's JA half).
    bool open(){
        if(data)return true;if(level.time<retry_at)return false;retry_at=level.time+1000;
        handle=OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,KJA_GRENADE01_MAPPING);if(!handle)return false;
        data=static_cast<kja_grenade::Block*>(MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,sizeof(kja_grenade::Block)));
        if(!data){CloseHandle(handle);handle=nullptr;}
        return data!=nullptr;
    }
};
inline Channel& channel(){static Channel c;return c;}
inline bool aim(kja_grenade::Aim& out){
    Channel& c=channel();if(!c.open())return false;
    return kja_grenade::read(c.data->aim,out);
}
// Throw start + velocity from a view (JA units). Same start as WP_DropThermal (weapon spot, traced out of walls).
inline void velocity(gentity_t* ent,const vec3_t view_angles,float power,const Spec* s,vec3_t start,vec3_t vel,bool charge=false){ // GRENADE13N: charge = 900 x strength
    vec3_t fwd,right,up;AngleVectors(view_angles,fwd,right,up);
    CalcEntitySpot(ent,SPOT_WEAPON,start);
    const vec3_t mn={-4,-4,-4},mx={4,4,4};WP_TraceSetStart(ent,start,mn,mx);
    VectorScale(fwd,kja_g13n_ja::speed(power,s,charge),vel);vel[2]+=kja_grenade::LobZ; // LobZ 120
}
struct Flight { vec3_t points[kja_grenade::ArcPoints];unsigned count=0;vec3_t landing{},normal{};float seconds=0;int hit_entity=-1;bool hit=false; };
// Native thermal hull (+-4) and MASK_SHOT minus corpses, 25 ms steps, up to max_s (the fuse for an airburst).
inline void trace_arc(const vec3_t start,const vec3_t vel,int ignore,float max_s,Flight& f){
    f=Flight{};const float g=g_gravity?g_gravity->value:800.f;const vec3_t mn={-4,-4,-4},mx={4,4,4};
    const int steps=int(max_s/.025f)>1?int(max_s/.025f):1;const int stride=steps/int(kja_grenade::ArcPoints-1)+1;
    vec3_t prev;VectorCopy(start,prev);VectorCopy(start,f.points[f.count++]);
    for(int k=1;k<=steps;++k){
        const float t=.025f*k;vec3_t next;for(int a=0;a<3;++a)next[a]=start[a]+vel[a]*t;next[2]-=.5f*g*t*t;
        trace_t tr;gi.trace(&tr,prev,mn,mx,next,ignore,MASK_SHOT&~CONTENTS_CORPSE,G2_NOCOLLIDE,0);
        if(tr.startsolid||tr.allsolid||tr.fraction<1.f){
            VectorCopy(tr.startsolid?prev:tr.endpos,f.landing);VectorCopy(tr.plane.normal,f.normal);f.hit=true;
            f.hit_entity=tr.entityNum;f.seconds=t;break;
        }
        VectorCopy(next,prev);f.seconds=t;
        if(k%stride==0&&f.count<kja_grenade::ArcPoints-1)VectorCopy(next,f.points[f.count++]);
    }
    if(!f.hit){VectorCopy(prev,f.landing);VectorSet(f.normal,0,0,1);}
    VectorCopy(f.landing,f.points[f.count++]);
}
// Native WP_THERMAL entity owned by `owner`: JA damage/splash/loop sound zeroed (K2 owns the impact), flight set from
// start/vel, contact or fuse per type. `launching` is the caller's own "this spawn is ours" flag (IT01/NPCMODES01 hooks).
inline gentity_t* launch(gentity_t* owner,const vec3_t start,const vec3_t vel,const Spec* s,int fuse_ms,bool& launching){
    if(!owner||!owner->client)return nullptr;
    const int charge=owner->client->ps.weaponChargeTime;owner->client->ps.weaponChargeTime=level.time-TD_VELOCITY;
    launching=true;gentity_t* bolt=WP_DropThermal(owner);launching=false;owner->client->ps.weaponChargeTime=charge;
    if(!bolt)return nullptr;
    bolt->damage=bolt->splashDamage=0;bolt->splashRadius=0;bolt->s.loopSound=0;
    bolt->s.pos.trType=TR_GRAVITY;bolt->s.pos.trTime=level.time;
    VectorCopy(start,bolt->s.pos.trBase);VectorCopy(start,bolt->currentOrigin);VectorCopy(vel,bolt->s.pos.trDelta);
    bolt->count=1; // exact fuse: IT01/NPC detonate hooks skip the native 800 ms warning stage
    if(!s||(s->impact&&!kja_g13n_ja::bounces(s))){ // GRENADE13N: grenade13n_bounce sends every hand grenade but adhesive to the bounce + fuse branches
        // Contact grenade: the alt-fire thermal path explodes on its first impact (G_MissileImpact -> freeAfterEvent ->
        // KJA_ItemsFree reports Detonated there); the fuse is only the airburst limit.
        bolt->alt_fire=qtrue;bolt->s.eFlags&=~(EF_BOUNCE|EF_BOUNCE_HALF);
        bolt->e_ThinkFunc=thinkF_thermalDetonatorExplode;bolt->nextthink=level.time+fuse_ms;
    }else if(owner->s.number==0){
        bolt->delay=level.time+fuse_ms; // player thermal: native bounce + proximity think, cooked fuse
    }else{bolt->e_ThinkFunc=thinkF_thermalDetonatorExplode;bolt->nextthink=level.time+fuse_ms;}
    gi.linkentity(bolt);
    return bolt;
}
// Player pose while aiming / throwing (JA torso anim; the K2 model follows through the pose stream; legs keep moving).
inline void pose(gentity_t* p,int anim){
    if(!p||!p->client||p->health<=0)return;
    if(p->client->ps.torsoAnim==anim&&p->client->ps.torsoAnimTimer>50)return;
    NPC_SetAnim(p,SETANIM_TORSO,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|(anim==BOTH_THERMAL_THROW?SETANIM_FLAG_RESTART:0));
}
struct AimState { uint32_t revision=0;int throw_until=0;bool aiming=false; kja_grenade_hold::Pose held_pose; };
inline AimState& aim_state(){static AimState a;return a;}
inline bool held_pose_enabled(){return gi.cvar("kja_grenade_hold01","0",0)->integer!=0;}
inline void player_held_pose(const kja_grenade::Aim& a,bool allowed,bool aiming){
    auto& st=aim_state();auto* p=&g_entities[0];if(!p->client){st.held_pose.reset();return;}
    auto& ps=p->client->ps;kja_grenade_hold::Input in{};in.owner={a.actor,a.revision};in.ms=level.time;
    in.allowed=allowed&&p->health>0;in.aiming=aiming;in.ready_anim=ps.torsoAnim==BOTH_THERMAL_READY;
    in.ready_timer=ps.torsoAnimTimer;in.hard_interrupt=KJA_NpcHeld(p)||KJA_NpcFrozen(p);
    const auto out=st.held_pose.step(in);
    if(out.release&&ps.torsoAnim==BOTH_THERMAL_READY)ps.torsoAnimTimer=0;
    if(out.begin)NPC_SetAnim(p,SETANIM_TORSO,BOTH_THERMAL_READY,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|SETANIM_FLAG_RESTART);
    if(out.hold&&ps.torsoAnim==BOTH_THERMAL_READY&&ps.torsoAnimTimer<out.timer_floor)ps.torsoAnimTimer=out.timer_floor;
}
// Every IT01 pulse. allowed = live Action mode with JA owning the player.
inline void aim_frame(float metres,bool allowed,uint32_t expected_actor=0){
    kja_g13n_ja::refresh(); // GRENADE13N: the bridge's knob words (once per frame)
    Channel& c=channel();if(!c.open()||!std::isfinite(metres)||metres<=0){if(held_pose_enabled())player_held_pose({},false,false);return;}
    kja_grenade::Aim a{};AimState& st=aim_state();
    const bool aiming=allowed&&kja_grenade::read(c.data->aim,a)&&a.aiming
        &&(expected_actor&&a.actor==expected_actor)
        &&kja_grenade::fresh(a.qpc,kja::now(),kja::frequency())&&g_entities[0].client&&g_entities[0].health>0;
    if(held_pose_enabled())player_held_pose(a,allowed,aiming);
    if(!aiming){if(st.aiming){st.aiming=false;kja_grenade::Arc off{};off.magic=kja_grenade::Magic;off.revision=a.revision;
        off.qpc=kja::now();kja_grenade::publish(c.data->arc,off);}return;}
    st.aiming=true;gentity_t* p=&g_entities[0];const Spec* s=kja_grenade::spec(a.spell);
    vec3_t start,vel;velocity(p,p->client->ps.viewangles,a.power,s,start,vel,kja_g13n_ja::charged(a)); // GRENADE13N: same speed as the throw
    Flight f;trace_arc(start,vel,p->s.number,kja_g13n_ja::fuse(s,a.cook_ms)*.001f,f);
    kja_grenade::Arc arc{};arc.magic=kja_grenade::Magic;arc.valid=1;arc.count=f.count;arc.revision=a.revision;arc.spell=a.spell;
    for(unsigned i=0;i<f.count;++i)arc.points[i]={f.points[i][0]/metres,f.points[i][1]/metres,f.points[i][2]/metres};
    arc.landing={f.landing[0]/metres,f.landing[1]/metres,f.landing[2]/metres};arc.normal={f.normal[0],f.normal[1],f.normal[2]};
    arc.flight_s=f.seconds;arc.qpc=kja::now();kja_grenade::publish(c.data->arc,arc);
    if(!held_pose_enabled()&&level.time>=st.throw_until)pose(p,BOTH_THERMAL_READY);
}
// IT01 player launch for one accepted K2 token: aim parameters when the bridge's GRENADE01 aim names this token
// (G key), otherwise the K2 quick-slot default (full power, no cook). Plays the throw pose.
inline gentity_t* launch_player(gentity_t* p,uint32_t token,unsigned spell,bool& launching,float& power_out,uint32_t& cook_out,uint32_t actor,uint32_t item){
    const Spec* s=kja_grenade::spec(spell);kja_grenade::Aim a{};float power=1.f;uint32_t cook=0;bool charge=false;kja_g13n_ja::refresh();
    if(aim(a)&&a.token==token&&a.spell==spell){power=kja_grenade::clamp01(a.power);cook=a.cook_ms;charge=kja_g13n_ja::charged(a);}
    vec3_t angles;
    VectorCopy(p->client->ps.viewangles,angles);
    kja_grenade::Release shot{};
    auto& c=channel();
    if (c.open() && kja_grenade::read(c.data->release,shot) &&
        shot.token==token && shot.spell==spell && shot.actor==actor && shot.item==item &&
        kja_grenade::fresh(shot.qpc,kja::now(),kja::frequency(),1000) &&
        std::isfinite(shot.yaw) && std::isfinite(shot.pitch) && std::isfinite(shot.power)) {
        VectorSet(angles,shot.pitch,shot.yaw,0.f);
        power=kja_grenade::clamp01(shot.power);
        cook=0;
        charge=kja_grenade13n::valid(shot.word) && (shot.word & kja_grenade13n::F_CHARGE_SPEED);
    }
    vec3_t start,vel;velocity(p,angles,power,s,start,vel,charge);
    const int fuse=kja_g13n_ja::fuse(s,cook); // GRENADE13N: fuse minus the cook when the grenade bounces
    gentity_t* bolt=launch(p,start,vel,s,fuse,launching);
    if(bolt){aim_state().throw_until=level.time+450;pose(p,BOTH_THERMAL_THROW);}
    if(bolt&&kja_g13n_ja::knobs().valid)gi.Printf("GRENADE13N ja_throw token=%u spell=%u charged=%d power=%.2f speed=%.0f bounce=%d fuse_ms=%d cook_ms=%u\n",
        token,spell,int(charge),power,kja_g13n_ja::speed(power,s,charge),int(kja_g13n_ja::bounces(s)),fuse,cook);
    power_out=power;cook_out=cook;return bolt;
}
// NPC helper (NPCMODES01 / FOUNDRYAI01): planned start/velocity (their own lob solve), shared spawn + per-type contact.
inline gentity_t* launch_npc(gentity_t* npc,const vec3_t start,const vec3_t vel,unsigned spell,int fuse_ms,bool& launching){
    return launch(npc,start,vel,kja_grenade::spec(spell),fuse_ms,launching);
}
}
