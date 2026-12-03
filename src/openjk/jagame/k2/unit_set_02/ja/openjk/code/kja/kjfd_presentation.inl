#include "aj324_visual.h"
// Included in the JA game translation unit, after g_local.h.
#include "kjfd_shared.h"
#include "forcefix05_contract_v001.h"
namespace kjfd_fx {
static float kjfd_min(float a,float b){return a<b?a:b;}
// Hosts outside the normal JA NPC ownership roster still use the current JA map for physical contacts.
// Sweeps cover the feet, body and head against solid world geometry. Odyssey keeps each original creature.
static void kjfd_overflow(gentity_t* player,float scale,kjfd::State& s){
    static_assert(kjfd::BodyCount>=MAX_GENTITIES,"pool must cover the JA entity space");
    if(!s.used)return;
    const DWORD now=GetTickCount();vec3_t dir,right,up;
    AngleVectors(player->client->ps.viewangles,dir,right,up);
    vec3_t eye;VectorCopy(player->client->ps.origin,eye);eye[2]+=player->client->ps.viewheight;
    for(unsigned i=0;i<s.used;++i){
        kjfd::Body& b=s.body[i];
        if(!b.ticket||b.phase>=kjfd::Hit)continue;
        const float dt=kjfd_min(.12f,float(now-b.last)*.001f);b.last=now;
        if(now-b.started>8200){b.phase=kjfd::Cancelled;continue;}
        if(!dt)continue;
        vec3_t position;for(int k=0;k<3;++k)position[k]=b.pos[k]*scale;
        position[2]+=.5f; // box origin is the feet. Rest just above the native walk surface.
        vec3_t mins={-.26f*scale,-.26f*scale,0},maxs={.26f*scale,.26f*scale,1.56f*scale};
        bool timeout=now-b.started>=6000;
        if(b.phase==kjfd::Carrying&&(!s.held||timeout)){
            b.phase=kjfd::Flying;
            for(int k=0;k<3;++k)b.vel[k]=timeout?0.f:dir[k]*11.0f;
            if(!timeout)b.vel[2]+=1.7f;
        }
        float remaining=dt;
        while(remaining>.00001f){
            const float h=kjfd_min(.018f,remaining);remaining-=h;vec3_t end;
            if(b.phase==kjfd::Carrying){
                // Stagger overflow on successive arcs. Seats never alias the centre slots.
                const float angle=float(b.ordinal)*2.39996323f;
                const float radius=kjfd_min(2.9f,.55f+.31f*std::sqrt(float(b.ordinal)+1.f));
                const float side=std::cos(angle)*radius*scale;
                const float z=std::sin(angle)*radius*scale*.52f;
                vec3_t delta;
                for(int k=0;k<3;++k)delta[k]=eye[k]+dir[k]*(3.6f*scale)+right[k]*side+up[k]*z-position[k];
                float dist=VectorNormalize(delta);
                VectorMA(position,kjfd_min(dist,11.5f*scale*h),delta,end);
            }else{
                b.vel[2]-=20.f*h;
                for(int k=0;k<3;++k)end[k]=position[k]+b.vel[k]*scale*h;
            }
            trace_t tr;gi.trace(&tr,position,mins,maxs,end,player->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
            if(tr.startsolid||tr.allsolid){b.phase=kjfd::Cancelled;break;}
            VectorCopy(tr.endpos,position);
            if(tr.fraction<1.f&&b.phase==kjfd::Flying){
                float into=DotProduct(b.vel,tr.plane.normal);
                if(into<-4.f)b.hard=1;
                if(tr.plane.normal[2]>.55f)b.phase=b.hard?kjfd::Hit:kjfd::Settled;
                if(into<0)VectorMA(b.vel,-into,tr.plane.normal,b.vel);
                if(b.phase>=kjfd::Hit)break;
            }
        }
        for(int k=0;k<3;++k)b.pos[k]=position[k]/scale;b.pos[2]-=.5f/scale;
    }
    kjfd::reply(s.body,s.used);
}

// Included within the game's kjfd_fx namespace. Original host actors own all attacks.
struct AllyDisplay {unsigned id,kind,caster;int number,seen,mode,bladeAt;unsigned bladeColour,ticket;int weapon,muzzle;float yaw;vec3_t target;};
static AllyDisplay ally[32];
static bool mine(const AllyDisplay& a){
    return a.id&&a.number>0&&a.number<ENTITYNUM_MAX_NORMAL&&PInUse(a.number)&&g_entities[a.number].classname&&
        !strcmp(g_entities[a.number].classname,"kjfd_ally_visual")&&unsigned(g_entities[a.number].count)==a.id;
}
static bool capacity();
static void retire(AllyDisplay& a){if(mine(a)){
    auto* ent=&g_entities[a.number];
    if(a.kind==kjfd::SpiritPose && a.muzzle>=0 && capacity()) G_Sound(ent,G_SoundIndex("sound/weapons/saber/enemy_saber_off.wav"));
    G_FreeEntity(ent);
}a=AllyDisplay();}
static void retireAll(){for(auto& a:ally)retire(a);}
static bool capacity(){
    if(globals.num_entities<ENTITYNUM_MAX_NORMAL)return true;
    for(int i=MAX_CLIENTS;i<globals.num_entities;++i)if(!PInUse(i))return true;
    return false;
}
#include "forcefix05_summon_ja_v001.inl"
static void poseAlly(const kjfd::Event& e,float scale,unsigned ticket=0){
    AllyDisplay* b=NULL;AllyDisplay* vacant=NULL;
    const bool spirit=e.kind==kjfd::SpiritPose;
    if (spirit) {
        const auto validId = [](unsigned id) { return id && id != 0x7f000000u && id != 0xffffffffu; };
        if (!validId(e.caster) || !validId(e.target) || e.caster == e.target) return;
        for (auto& a : ally) {
            if (a.kind != kjfd::SpiritPose) continue;
            const bool recast = a.caster == e.caster && a.id != e.target;
            const bool recycled = a.id == e.target && a.caster != e.caster;
            if (a.id==e.target && a.caster==e.caster && !a.ticket && ticket && mine(a))
                a.ticket=ticket; // The native and paid samples describe the same display.
            if (recast || recycled || (a.id==e.target && a.ticket!=ticket)) retire(a);
        }
    }
    for(auto& a:ally){
        if(a.id==e.target&&mine(a)){
            if (a.kind != e.kind) return;
            b=&a;break;
        }
        if(!vacant&&(!a.id||!mine(a)))vacant=&a;
    }
    if(!b){
        if(!vacant||!capacity())return;
        b=vacant;*b=AllyDisplay();b->ticket=ticket;b->weapon=b->muzzle=-1;gentity_t* ent=G_Spawn();
        ent->classname=G_NewString("kjfd_ally_visual");ent->count=int(e.target);ent->s.eType=ET_GENERAL;
        ent->contents=0;ent->clipmask=0;ent->takedamage=qfalse;
        const char* path=spirit?"models/players/reborn/model.glm":"models/weapons2/saber/saber_w.glm";
        const bool mounted=spirit && gi.FS_ReadFile("models/players/ajunta/model.glm",nullptr)>0 &&
            gi.FS_ReadFile("models/players/ajunta/model_kjfd_spirit.skin",nullptr)>0;
        if(mounted) path="models/players/ajunta/model.glm";
        ent->s.modelindex=G_ModelIndex(path);
        ent->playerModel=gi.G2API_InitGhoul2Model(ent->ghoul2,path,ent->s.modelindex,NULL_HANDLE,NULL_HANDLE,0,0);
        if(ent->playerModel<0){G_FreeEntity(ent);return;}
        if(spirit){
            const char* skin="models/players/reborn/model_kjfd_spirit.skin";
            if(mounted) skin="models/players/ajunta/model_kjfd_spirit.skin";
            gi.G2API_SetSkin(&ent->ghoul2[ent->playerModel],G_SkinIndex(skin),gi.RE_RegisterSkin(skin));
            const char* saber="models/weapons2/saber/saber_w.glm";
            int bolt=gi.G2API_AddBolt(&ent->ghoul2[ent->playerModel],"*r_hand");
            int weapon=gi.G2API_InitGhoul2Model(ent->ghoul2,saber,G_ModelIndex(saber),0,0,0,0);
            if(bolt>=0 && weapon>=0 && gi.G2API_AttachG2Model(&ent->ghoul2[weapon],&ent->ghoul2[ent->playerModel],bolt,ent->playerModel)){
                b->weapon=weapon;
                b->muzzle=gi.G2API_AddBolt(&ent->ghoul2[weapon],"*flash");
            }
        }
        ent->s.radius=92;VectorSet(ent->s.modelScale,1,1,1);
        b->id=e.target;b->kind=e.kind;b->caster=e.caster;b->number=ent->s.number;b->mode=-1;
        b->bladeColour=spirit ? 0 : summonBlade05(e);
        vec3_t p={e.pos[0]*scale,e.pos[1]*scale,e.pos[2]*scale+(spirit?0.f:1.04f*scale)};
        G_SetOrigin(ent,p);
        if(spirit && b->muzzle>=0){
            ent->s.loopSound=G_SoundIndex("sound/weapons/saber/saberhum3.wav");
            if(capacity()) G_Sound(ent,G_SoundIndex("sound/weapons/saber/enemy_saber_on.wav"));
        }
    }
    gentity_t* ent=&g_entities[b->number];b->seen=level.time;b->yaw=e.face;
    for(int k=0;k<3;++k)b->target[k]=e.pos[k]*scale;
    if(!spirit)b->target[2]+=1.04f*scale;
    const int mode=e.fighting?1:0;
    if(spirit&&mode!=b->mode){
        // Frame numbers are pinned to the packaged humanoid animation.cfg.
        int first=mode?99:13052,after=mode?107:13054;
        gi.G2API_SetBoneAnim(&ent->ghoul2[ent->playerModel],"model_root",first,after,BONE_ANIM_OVERRIDE_LOOP,
                             mode?.70f:1.f,level.time,-1,100);
    }
    b->mode=mode;ent->e_ThinkFunc=thinkF_G_FreeEntity;ent->nextthink=level.time+950;
}
// The weapon's muzzle bolt uses the same negative-Y axis as the JA saber.
static bool spiritBlade(AllyDisplay& a, gentity_t* ent, const vec3_t angles, const vec3_t position) {
    if (a.weapon < 0 || a.muzzle < 0) return false;
    mdxaBone_t matrix{};
    if (!gi.G2API_GetBoltMatrix(ent->ghoul2, a.weapon, a.muzzle, &matrix, angles,
                                position, level.time, nullptr, ent->s.modelScale)) return false;
    vec3_t start, direction;
    gi.G2API_GiveMeVectorFromMatrix(matrix, ORIGIN, start);
    gi.G2API_GiveMeVectorFromMatrix(matrix, NEGATIVE_Y, direction);
    if (VectorNormalize(direction) < 0.5f) return false;
    G_PlayEffect("kja/aj324/spectral", start, direction);
    return true;
}

static void tickAllies(float scale,bool paidOnly=false){
    for(auto& a:ally){
        if(!a.id || (paidOnly && !a.ticket))continue;
        if(!mine(a)||level.time<a.seen||level.time-a.seen>850){retire(a);continue;}
        auto* ent=&g_entities[a.number];vec3_t delta,p,angles={0,a.yaw,0};
        VectorSubtract(a.target,ent->currentOrigin,delta);VectorMA(ent->currentOrigin,.32f,delta,p);
        if(a.kind==kjfd::SaberPose){
            float swing=std::sin(level.time*.010f+float(a.id&15));
            angles[0]=-64.f+float(a.mode)*swing*62.f;angles[1]+=swing*(a.mode?42.f:6.f);angles[2]=12.f;
        }
        G_SetOrigin(ent,p);G_SetAngles(ent,angles);gi.linkentity(ent);
        if(level.time>=a.bladeAt){
            a.bladeAt=level.time+48;
            if(a.kind==kjfd::SpiritPose){spiritBlade(a,ent,angles,p);continue;}
            vec3_t start,forward,right,up;AngleVectors(angles,forward,right,up);VectorCopy(p,start);
            if(a.kind==kjfd::SpiritPose){
                VectorMA(start,.23f*scale,right,start);start[2]+=.93f*scale;
                forward[2]+=.90f;VectorNormalize(forward);
            }
            if (a.bladeColour) {
                char effect[56]{};
                Com_sprintf(effect,sizeof(effect),"kja/forcefix05/blade_%02u",a.bladeColour);
                G_PlayEffect(effect,start,forward);
            } else G_PlayEffect("kja/dark/allyblade",start,forward);
        }
    }
}

static aj324_visual::Channel paidChannel;
static void paidPoses(float scale) {
    aj324_visual::Snapshot snap{};
    const auto now=GetTickCount();
    const auto epoch=KJA_CombatHostEpoch();
    const auto player=KJA_CombatPlayerId();
    const bool live=epoch && player && KJA_CombatActive() && paidChannel.open(false);
    if(live && !kja_throwfix02::read(*paidChannel.slot,snap)) return; // writer between copies
    for(auto& a:ally){
        if(!a.ticket) continue;
        bool found=false;
        for(const auto& r:snap.rows)
            if(r.epoch==epoch && r.player==player && now-r.stamp<=700 &&
               r.ticket==a.ticket && r.actor==a.id && r.caster==a.caster) found=true;
        if(!found) retire(a);
    }
    for(const auto& r:snap.rows){
        if(!r.ticket || !r.epoch || r.epoch!=epoch || r.player!=player || now-r.stamp>700 ||
           !std::isfinite(r.x) || !std::isfinite(r.y) || !std::isfinite(r.z) || !std::isfinite(r.yaw)) continue;
        kjfd::Event pose{};
        pose.caster=r.caster;pose.target=r.actor;pose.kind=kjfd::SpiritPose;pose.face=r.yaw;pose.fighting=r.fighting;
        pose.pos[0]=r.x;pose.pos[1]=r.y;pose.pos[2]=r.z;
        poseAlly(pose,scale,r.ticket);
    }
}

struct Flight {bool active;int last,deadline;vec3_t pos,dest;unsigned target;};
static Flight orb={};
static unsigned cursor=0,pid=0,area=0,world=0,playerId=0;
static int last=0;
inline void tick(gentity_t* player,bool enabled,float scale) {
    static kjfd::State s;
    if(!enabled||!player||!player->client||player->health<=0||scale<=0){
        summonLook05={};orb.active=false;retireAll();pid=0;return;
    }
    paidPoses(scale);
    if(!kjfd::snapshot(s)){tickAllies(scale,true);return;}
    kjfd_overflow(player,scale,s);
    if(pid!=s.pid||area!=s.area||world!=s.world||playerId!=s.player||level.time<last||s.tail-cursor>kjfd::Queue){
        // Skip stale arcs after load and overrun.
        summonLook05={};for(auto& a:ally) if(!a.ticket) retire(a);cursor=s.tail;pid=s.pid;area=s.area;world=s.world;playerId=s.player;orb.active=false;
    }
    last=level.time;
    while(cursor!=s.tail){
        kjfd::Event e=s.events[cursor%kjfd::Queue];++cursor;
        if(e.serial!=cursor||e.world!=s.world||e.area!=s.area||GetTickCount()-e.stamp>650)continue;
        vec3_t p={e.pos[0]*scale,e.pos[1]*scale,e.pos[2]*scale},up={0,0,1};
        const char* names[]={"","grip","spirit","sabers","dread","destroy","orb"};
        if (e.kind==kja_forcefix05::summon_look_event) {
            if (e.caster==s.player) summonLook05={e.stamp,e.caster,e.target,e.fighting,{}};
            continue;
        }
        if(e.kind==kjfd::SpiritPose){
            // Keep the 309 presentation when the observer has no sample for this spirit.
            bool covered=false;
            for (const auto& a:ally)
                if (a.ticket && (a.id==e.target || a.caster==e.caster)) covered=true;
            if (!covered) poseAlly(e,scale);
            continue;
        }
        if(e.kind==kjfd::SaberPose){poseAlly(e,scale);continue;}
        if(e.kind<kjfd::Grasp||e.kind>kjfd::Orb)continue;
        if(e.kind==kjfd::Orb){
            VectorCopy(player->client->renderInfo.handLPoint,orb.pos);VectorCopy(p,orb.dest);orb.dest[2]+=.8f*scale;
            orb.active=true;orb.last=level.time;orb.deadline=level.time+2200;orb.target=e.target;continue;
        }
        if(e.kind==kjfd::Destruction&&(!e.target||e.target==orb.target))orb.active=false;
        char effect[48];Com_sprintf(effect,sizeof(effect),"kja/dark/%s",names[e.kind]);G_PlayEffect(effect,p,up);
    }
    tickAllies(scale);
    if(!orb.active)return;
    if(level.time>=orb.deadline){orb.active=false;return;}
    if(level.time-orb.last<30)return;
    float dt=(level.time-orb.last)*.001f;orb.last=level.time;
    vec3_t d,end;VectorSubtract(orb.dest,orb.pos,d);float dist=VectorNormalize(d);
    float step=9.f*scale*dt;if(step>dist)step=dist;
    VectorMA(orb.pos,step,d,end);trace_t hit;vec3_t lo={-2,-2,-2},hi={2,2,2};
    gi.trace(&hit,orb.pos,lo,hi,end,player->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
    if(hit.startsolid||hit.allsolid){orb.active=false;return;}
    VectorCopy(hit.endpos,orb.pos);G_PlayEffect("kja/dark/orb",orb.pos,d);
    if(hit.fraction<1||step>=dist)orb.active=false;
}
}
