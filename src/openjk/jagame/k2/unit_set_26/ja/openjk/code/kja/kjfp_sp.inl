/* Included from kja_game.cpp after game and cgame declarations. */
#include "../../../../protocol/kjfp_wire.h"
#include "kja_npc_game_ENEMY01_v002.h"
#include "../cgame/cg_camera.h"
extern void CG_KJRepulseImpact(const vec3_t origin,float radius);
#include "slamheld242_policy_v001.h"
#include "slam349_caster_v001.inl"
#define FORCEFIX01_RENDER_RING
#include "forcefix01_ja_v001.inl"
#undef FORCEFIX01_RENDER_RING
namespace kjfp {
inline gentity_t* actor(uint32_t id,uint32_t player) {
    if(!id || id==0x7f000000u)return 0;
    if(id==player)return &g_entities[0];
    for(int i=0;i<(int)KJA_NPC_SLOTS;++i){
        gentity_t* ent=0;::uint32_t object=0,generation=0;
        if(KJA_NpcTargetSlot(i,ent,object,generation) && object==id && generation && ent && ent->inuse)return ent;
    }
    return 0;
}
inline void burst(const char* name,const vec3_t p,const vec3_t dir){G_PlayEffect(name,p,dir);}
inline void segment(const char* name,const vec3_t from,const vec3_t to,float stride){
    vec3_t dir;VectorSubtract(to,from,dir);float d=VectorNormalize(dir);if(d<1)return;
    for(int i=0;i<12 && i*stride<d;++i){
        vec3_t p;VectorMA(from,(float)i*stride,dir,p);burst(name,p,dir);
    }
}
inline void bendBolt(const vec3_t from,const vec3_t hand,float scale) {
    vec3_t control,last;
    for(int i=0;i<3;++i)control[i]=(from[i]+hand[i])*.5f;
    control[2]+=scale*.52f;
    float dx=hand[0]-from[0],dy=hand[1]-from[1],flat=sqrtf(dx*dx+dy*dy);
    if(flat>1){control[0]-=dy/flat*.34f*scale;control[1]+=dx/flat*.34f*scale;}
    VectorCopy(from,last);
    for(int i=1;i<=6;++i){
        float t=i/6.f,u=1.f-t;vec3_t p,d;
        for(int j=0;j<3;++j)p[j]=u*u*from[j]+2*u*t*control[j]+t*t*hand[j];
        VectorSubtract(p,last,d);if(VectorNormalize(d)>0)burst("kja/force/tuta",p,d);
        VectorCopy(p,last);
    }
}
inline void presentation(gentity_t* player,bool live,float scale) {
    static uint32_t serial=0,pid=0,area=0,owner=0,lastCast=0,chainTarget=0,chainActor=0;
    static int levelStamp=0,glowAt=0,absorptions=0,lastChainAt=-1000;
    State s={};
    if(!live || !player || !player->client || scale<=0){
        ff01_sp::reset();absorptions=0;return;
    }
    // Mutex contention is not a new session. Preserve the event cursor until a coherent read.
    if(!snapshot(s))return;
    if(s.pid!=pid || s.area!=area || s.player!=owner || level.time<levelStamp || s.tail-serial>64u){
        pid=s.pid;area=s.area;owner=s.player;serial=s.tail;chainTarget=0;absorptions=0;
    }
    levelStamp=level.time;
    ff01_sp::frame(s,player,scale);
    bool ward=s.held && s.armedCast && s.cast==s.armedCast && s.selection==s.armedRow && s.armedActor==owner;
    if(!ward){absorptions=0;glowAt=0;}
    else if(level.time>=glowAt){
        vec3_t forward;AngleVectors(player->client->ps.viewangles,forward,0,0);
        const char* grade=absorptions>=4?"kja/force/tuta_high":absorptions>=2?"kja/force/tuta_mid":"kja/force/tuta";
        burst(grade,player->client->renderInfo.handLPoint,forward);
        glowAt=level.time+220-25*(absorptions>5?5:absorptions);
    }
    while(serial!=s.tail){
        Event e=s.events[serial%64];++serial;
        if(e.serial!=serial || e.area!=area)continue;
        if(ff01_sp::event(s,e,player,scale))continue;
        gentity_t* a=actor(e.actor,owner);gentity_t* b=actor(e.target,owner);
        if(!b||!b->client)continue;
        vec3_t up={0,0,1},foot,dir,start,end;
        VectorCopy(b->currentOrigin,foot);foot[2]+=b->mins[2]+1;
        VectorCopy(b->currentOrigin,end);
        if(a&&a->client)VectorCopy(a->client->renderInfo.handLPoint,start);else VectorCopy(end,start);
        VectorSubtract(end,start,dir);if(VectorNormalize(dir)<.01f)VectorCopy(up,dir);
        if(e.phase==raiseCaster || e.phase==raiseVictim){
            int anim=e.phase==raiseCaster?BOTH_KJ_SLAMCAST:e.tier==1?BOTH_KJ_SLAMLOW:BOTH_KJ_SLAMHIGH;
            NPC_SetAnim(b,SETANIM_BOTH,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);continue;
        }
        if(e.phase==absorbHit){
            if(b==player && ward){++absorptions;glowAt=0;}
            if(a&&a->client)bendBolt(start,b->client->renderInfo.handLPoint,scale);
            continue;
        }
        switch(e.kind){
        case pull: if(a&&a->client)segment("kja/force/pull",end,start,1.6f*scale);break;
        case repulse: burst("kja/force/repulse",foot,up);::CG_KJRepulseImpact(foot,(e.tier==1?4.f:6.f)*scale);break;
        case tuta: burst("kja/force/tuta",b->client->renderInfo.handLPoint,dir);break;
        case judge:{
            if(e.cast==lastCast && e.actor==chainActor && chainTarget && level.time-lastChainAt>=0 && level.time-lastChainAt<=100){
                gentity_t* prev=actor(chainTarget,owner);if(prev)VectorCopy(prev->currentOrigin,start);
            }
            if(a)segment("kja/force/judge",start,end,1.6f*scale);
            chainTarget=e.target;chainActor=e.actor;lastCast=e.cast;lastChainAt=level.time;break;
        }
        case slam:
            burst("kja/force/slam",foot,up);
            if(Distance(player->currentOrigin,foot)<7*scale)CGCam_Shake(.55f,110);
            break;
        case flame:
            if(a&&a->client){AngleVectors(a->client->ps.viewangles,dir,0,0);burst("kja/shared/bh_flame",start,dir);}
            break;
        case hurl: if(a)segment("kja/force/hurl",start,end,2.3f*scale);break;
        case shatter: burst("kja/force/shatter",end,dir);G_Sound(b,G_SoundIndex("sound/kja/force/kjf_fracture.wav"));break;
        }
    }
}
}

