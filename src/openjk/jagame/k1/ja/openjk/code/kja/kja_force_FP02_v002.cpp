//  GPL-2.0-only. K2 authorizes casts; native SP Force code owns selection/physics/pose.
#include "kja_mapping.h"
#include "../game/g_local.h"
#include "../game/wp_saber.h"
#include "kja_force_FP02_v001.h"
#include "kja_vertical_VERT01_v001.h"
#include "kja_npc_game_ENEMY01_v002.h" // Owned NPC casters ask K2 (design 6.8)
#include "../../../../protocol/kja_force_FP02_v001.h"
#include "../../../../protocol/kja_acro_WALLACRO01_v001.h"
#include "kja_acro_WALLACRO01_v004.h"
#include "kja_feats_FEATS02_v001.h" // Acrobatic Strikes gate + DODGE01 feat bits
#include "kja_game.h"
extern void NPC_SetAnim(gentity_t*,int,int,int,int blend=SETANIM_BLEND_DEFAULT);
extern void ForceHeal(gentity_t*);
extern void ForceGrip(gentity_t*);
extern void ForceLightning(gentity_t*);
extern void ForceDrain(gentity_t*,qboolean);
extern void ForceProtect(gentity_t*);
extern void ForceAbsorb(gentity_t*);
extern void ForceRage(gentity_t*);
extern void ForceSeeing(gentity_t*);
extern void WP_ForcePowerStop(gentity_t*,forcePowers_t);
namespace {
using namespace kja_force;
HANDLE handle=nullptr; Shared* shared=nullptr;
uint64_t retryAt=0,openedAt=0; // stack verify: OpenFileMapping retry throttle, time of the current open
Request request={}; Response response={};
bool managed=false,live=false,dispatching=false;
uint32_t epoch=0,ack=0,cast=0,spell=0,actor=0; int power=-1,until=0;
bool started=false; uint32_t seen[KJA_MAX_ENTITIES]={}; unsigned seenCount=0;
float scale=KJA_DEFAULT_UNITS_PER_METRE;
// Acrobatics level from the K2 bridge (FP02 flag bits), the reach-guard take-off record
// non-live frames while airborne) and the stock third-person decision recorded by cg_view before the KJA override.
bool acroPresent=false,stockThirdPerson=false; uint32_t acroLevel=0; kja_acro_guard::Guard acroGuard;
kja_feats02::Wire featsWire; // This frame's feat bits (fail closed together with acroPresent)
cvar_t* fpAcroCvar(){static cvar_t* c=nullptr;if(!c)c=gi.cvar("kja_fp_acrobatics","1",0);return c;}
const int powers[15]={-1,-1,-1,FP_PUSH,FP_PULL,FP_LIGHTNING,FP_GRIP,FP_SPEED,
    FP_HEAL,FP_DRAIN,FP_LEVITATION,FP_PROTECT,FP_ABSORB,FP_RAGE,FP_SEE};
struct Binding { gentity_t* ent; uint32_t id,generation,epoch; int lease; uint32_t cast; };
Binding bindings[KJA_MAX_ENTITIES]={};
Binding* binding(gentity_t* e) {
    for(auto& b:bindings) if(b.ent==e && e && e->inuse && b.epoch==epoch) return &b;
    return nullptr;
}
kja_vec3 vec(const vec3_t v) { return {v[0]/scale,v[1]/scale,v[2]/scale}; }
bool push(EventKind kind,Result result,gentity_t* target=nullptr) {
    if (response.last_event-request.event_ack>=KJA_FORCE_EVENTS) {response.overflow=1;return false;}
    Event e={};e.sequence=++response.last_event;e.epoch=epoch;e.cast=cast;e.spell=spell;
    e.kind=kind;e.result=result;e.actor=actor;e.ja_power=power;e.ja_time=level.time;
    const Spell* s=lookup(spell);e.ja_rank=s?s->rank:0;
    Binding* b=binding(target);
    if (target && target->s.number==0) {e.target=actor;e.target_generation=request.actor_generation;}
    else if(b) {e.target=b->id;e.target_generation=b->generation;}
    if(target) {
        e.feet=vec(target->currentOrigin);e.feet.z+=target->mins[2]/scale;
        if(target->client)e.velocity=vec(target->client->ps.velocity);
    }
    response.events[(e.sequence-1)%KJA_FORCE_EVENTS]=e;return true;
}
void stop(Result why=Ok) {
    if(cast && g_entities[0].client) {
        if(power>=0 && (g_entities[0].client->ps.forcePowersActive&(1<<power)))
            WP_ForcePowerStop(&g_entities[0],(forcePowers_t)power);
        push(Finished,why);
    }
    cast=0;power=-1;until=0;started=false;seenCount=0;
    for(auto& b:bindings)b.lease=0;
}
bool open() {
    if(!handle) {
        // Stack verify: K2 creates this mapping only with [kja] force_throw_gate=1 (default 0). Retry at most 4x per
        // second instead of one failing OpenFileMappingA per ClientThink and per rendered frame.
        const uint64_t t=kja::now();if(t<retryAt)return false;retryAt=t+kja::frequency()/4;
        char name[128];kja::mappingName(name,KJA_FORCE_NAME);
        handle=OpenFileMappingA(FILE_MAP_ALL_ACCESS,FALSE,name);
        if(!handle)return false;
        shared=(Shared*)MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,sizeof(Shared));
        if(!shared){CloseHandle(handle);handle=nullptr;return false;}
        if(shared->magic!=KJA_FORCE_MAGIC||shared->version!=KJA_FORCE_VERSION||shared->size!=sizeof(Shared)) {
            UnmapViewOfFile(shared);CloseHandle(handle);shared=nullptr;handle=nullptr;return false;
        }
        // Preserve acknowledged command/event cursor over a JA DLL restart.
        memcpy(&response,&shared->ja,sizeof(response));ack=response.ack_command;epoch=response.epoch;openedAt=t;
    }
    return shared->magic==KJA_FORCE_MAGIC&&shared->version==KJA_FORCE_VERSION&&shared->size==sizeof(Shared);
}
void release() { if(shared)UnmapViewOfFile(shared);if(handle)CloseHandle(handle);shared=nullptr;handle=nullptr; }
bool read() {
    for(int i=0;i<8;++i) {
        uint32_t seq=shared->k2.seq;if(seq&1)continue;MemoryBarrier();
        Request copy;memcpy(&copy,&shared->k2,sizeof(copy));MemoryBarrier();
        if(seq==shared->k2.seq){request=copy;return true;}
    }
    return false;
}
void testBind(const kja_k2_block& input) {
    // Explicitly test-only: cannot bind native NPCs in an unsuffixed production process.
    char suffix[48]={};GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX",suffix,sizeof(suffix));
    if(strncmp(suffix,"FP02_",5)||!gi.cvar("kja_force_test","0",0)->integer)return;
    for(uint32_t i=0;i<input.entity_count && i<KJA_MAX_ENTITIES;++i) {
        const auto& src=input.entities[i];char name[40];sprintf_s(name,"fp01_%u",src.k2_object_id);
        for(int j=1;j<ENTITYNUM_WORLD;++j) {
            gentity_t* e=&g_entities[j];if(!e->inuse||!e->client||!e->targetname||strcmp(e->targetname,name))continue;
            if(!binding(e))KJA_ForceBind(e,src.k2_object_id,1,epoch);
            if(!KJA_ForceMotionOwned(e)) {
                vec3_t p={src.feet_k2.x*scale,src.feet_k2.y*scale,src.feet_k2.z*scale-e->mins[2]};
                G_SetOrigin(e,p);VectorCopy(p,e->client->ps.origin);VectorClear(e->client->ps.velocity);gi.linkentity(e);
            }
        }
    }
}
void targetTrace(gentity_t* self) {
    vec3_t forward,end;AngleVectors(self->client->ps.viewangles,forward,nullptr,nullptr);
    VectorMA(self->client->renderInfo.eyePoint,720.f,forward,end);trace_t t;
    gi.trace(&t,self->client->renderInfo.eyePoint,nullptr,nullptr,end,0,MASK_SHOT,G2_NOCOLLIDE,0);
    if(t.entityNum>0&&t.entityNum<ENTITYNUM_WORLD)KJA_ForceTarget(self,&g_entities[t.entityNum],-1);
}
}
bool KJA_ForceBind(gentity_t* ent,uint32_t id,uint32_t generation,uint32_t ownerEpoch) {
    if(!ent||!ent->inuse||!id||id==0x7f000000u||!generation||ownerEpoch!=epoch)return false;
    for(auto& b:bindings)if(b.ent==ent || (b.id==id&&b.epoch==ownerEpoch)) {
        if(b.ent==ent&&b.id==id&&b.generation==generation&&b.epoch==ownerEpoch)return true;
        b={ent,id,generation,ownerEpoch,0,0};return true;
    }
    for(auto& b:bindings)if(!b.ent){b={ent,id,generation,ownerEpoch,0,0};return true;}
    return false;
}
void KJA_ForceUnbind(gentity_t* ent){for(auto& b:bindings)if(b.ent==ent)b={};}
bool KJA_ForceMotionOwned(gentity_t* ent){Binding* b=binding(ent);return live&&b&&b->lease>level.time;}
bool KJA_ForceManaged(gentity_t* self){return managed&&self&&self->s.number==0;}
// Saber jump specials (bg_panimate Force Jump >= 2 gates) follow max(FP_LEVITATION, strikes ? Acro: 0) for the
// K2-managed player; NPCs and older bridges keep FP_LEVITATION.
int KJA_AcroStrikeLevel(gentity_t* ent,int levitation){
    return kja_feats02::strike_level(KJA_ForceManaged(ent)&&ent->client,acroPresent,featsWire,acroLevel,levitation);
}
KJA_DodgeFeats KJA_PlayerDodgeFeats(){
    KJA_DodgeFeats f;f.force_user=g_entities[0].client&&g_entities[0].client->ps.forcePowerLevel[FP_LEVITATION]>0; // VERT01 rank
    f.present=acroPresent&&featsWire.present;if(!f.present)return f;
    f.evasive=featsWire.evasive;f.advanced=featsWire.advanced&&f.force_user;f.acro=acroLevel;return f;
}
int KJA_AcroLevel(gentity_t* ent,int levitation){
    return kja_acro::effective(KJA_ForceManaged(ent)&&ent->client,acroPresent,acroLevel,levitation);
}
void KJA_AcroSetStockThirdPerson(bool stock){stockThirdPerson=stock;}
static bool acroViewAllowed(){
    if(!stockThirdPerson||!KJA_GameEnabled())return false;
    cvar_t* c=fpAcroCvar();return c&&c->integer!=0;
}
// The first-person exception is for the K2-managed player only; NPCs keep the stock view test.
bool KJA_AcroViewAllowedFor(gentity_t* ent){return KJA_ForceManaged(ent)&&ent->client&&acroViewAllowed();}
// Stock mid-air crouch tuck still available to this player (bg_pmove PM_CheckDuck raises the origin by
// standheight - crouchheight); 0 once tucked in the air, because the origin already carries it.
static float acroTuck(gentity_t* ent){
    const auto& ps=ent->client->ps;
    if((ps.pm_flags&PMF_DUCKED)&&ps.groundEntityNum==ENTITYNUM_NONE)return 0.f;
    const float t=float(ent->client->standheight-ent->client->crouchheight);return t>0?t:0.f;
}
bool KJA_AcroReachOk(gentity_t* ent,float apexZ){
    if(!KJA_ForceManaged(ent)||!ent->client)return true; // NPCs: stock JKA limits only
    return acroGuard.reach_ok(apexZ,acroTuck(ent),float(STEPSIZE)); // pre-WALLACRO01 bridge: Stock mode, true
}
float KJA_AcroClampUp(gentity_t* ent,float z,float vz,float baseGravity){
    if(!KJA_ForceManaged(ent)||!ent->client)return vz;
    acroGuard.note_push(vz); // Guard the rest of this flight at every Pmove entry
    return acroGuard.clamp_up(z,vz,baseGravity,acroTuck(ent),float(STEPSIZE));
}
float KJA_AcroPmoveHold(gentity_t* ent,float z,float vz,float baseGravity){
    if(!KJA_ForceManaged(ent)||!ent->client)return vz;
    return acroGuard.hold_up(z,vz,baseGravity,acroTuck(ent),float(STEPSIZE));
}
// Pmove end; FP02 compares at its next frame (a relocation outside Pmove drops the take-off record).
void KJA_AcroPmoveEnd(gentity_t* ent,const float* origin){if(KJA_ForceManaged(ent)&&ent->client&&origin)acroGuard.pmove_end(origin);}
bool KJA_DuelFxHoldForce(gentity_t*,int); // (duelfx02_ja_v002.inl): no NPC Force use or K2 cast request during a duel exchange
bool KJA_ForceAllowed(gentity_t* self,int p) {
    if(KJA_NpcHeld(self))return false; // STUN01 also gates player Force and jump before FP02 dispatch
    if(self&&self->s.number!=0)return !KJA_DuelFxHoldForce(self,p)&&KJA_NpcForceAllowed(self,p); // True for non-owned NPCs; Waits during an exchange
    if(!KJA_ForceManaged(self))return true;
    if(p==FP_SABER_OFFENSE||p==FP_SABER_DEFENSE)return true; // EQUIP01/CB01 own saber mechanics.
    if(p==FP_SABERTHROW)return live&&throw_rank(request)>0;
    return live && ((cast&&p==power&&dispatching) || (p==FP_LEVITATION&&request.jump_rank>0&&request.jump_rank<=3
        &&KJA_VertRankAuthorized(request.actor,request.epoch)&&KJA_VertForceJumpAllowed(self)));
}
void KJA_ForceStarted(gentity_t* self,int p) {
    if(self&&self->s.number!=0){KJA_NpcForceStarted(self,p);return;} // Consume the K2 lease
    if(!KJA_ForceManaged(self)||!cast||p!=power||started)return;
    started=true;++response.native_starts;push(Started,Ok);
    const Spell* s=lookup(spell);if(s&&s->self_target)KJA_ForceTarget(self,self,p);
}
bool KJA_JetpackPullKnown() {
    uint32_t learned[15]{};
    if (!live) return false;
    kja_force::ranks(request, learned);
    return learned[kja_force::Pull] != 0;
}

bool KJA_ForceTarget(gentity_t* self,gentity_t* target,int p) {
    if(self&&self->s.number!=0)return KJA_NpcForceTarget(self,target,p); // K2 applies owned casts
    if(!KJA_ForceManaged(self))return false;
    if(!live||!cast||p!=power||!target)return true;
    Binding* b=binding(target);if(!b && target->s.number!=0)return true;
    uint32_t id=b?b->id:actor;
    for(unsigned i=0;i<seenCount;++i)if(seen[i]==id)return true;
    if(seenCount>=KJA_MAX_ENTITIES){response.overflow=1;return true;}
    seen[seenCount++]=id;++response.native_targets;push(Target,Ok,target);
    if(b&&(p==FP_PUSH||p==FP_PULL||p==FP_GRIP)){b->lease=until;b->cast=cast;}
    return true; // native JA health/FP damage is never the authority for a K2 cast.
}
bool KJA_ForceNoDamage(gentity_t* target,gentity_t* attacker) {
    return managed && (binding(target) || (target && target->s.number==0 && cast && attacker==target));
}
bool KJA_ForceHeal(gentity_t* self) {
    if(!KJA_ForceManaged(self))return false;
    if(KJA_ForceAllowed(self,FP_HEAL)) {
        NPC_SetAnim(self,SETANIM_TORSO,BOTH_FORCEHEAL_START,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
        self->client->ps.torsoAnimTimer=500;KJA_ForceStarted(self,FP_HEAL);
    }
    return true;
}
void KJA_ForceFrame(const kja_k2_block& input,usercmd_t* cmd,float units_per_metre) {
    KJA_VertFrame(input,units_per_metre);
    // Fail closed before every early return; FP02 is still the ONLY level writer.
    if(g_entities[0].client){auto& ps=g_entities[0].client->ps;
        ps.forcePowerLevel[FP_LEVITATION]=0;ps.forcePowersKnown&=~(1<<FP_LEVITATION);}
    acroPresent=false;acroLevel=0; // Fail closed with FP_LEVITATION on every early return
    featsWire={}; // Fail closed with the WALLACRO01 level
    // On the ground without a live frame the take-off record is dropped; in the air it is KEPT, so a
    // move already under way stays clamped through non-live frames (fail closed instead of unguarded).
    acroGuard.begin_frame(g_entities[0].client&&g_entities[0].client->ps.groundEntityNum!=ENTITYNUM_NONE);
    // Moved outside Pmove since the last Pmove (KJA TELEPORT, K2 follow/handback, Unstick, trigger_teleport.
    // a mover push): no take-off record carries over to a place the player did not take off from.
    if(g_entities[0].client)acroGuard.relocated(g_entities[0].client->ps.origin);
    managed=true; // Missing Force peer must not expose JA cheat/default powers.
    if(!open()){live=false;stop(Inactive);return;}
    if(!std::isfinite(units_per_metre)||units_per_metre<=0){live=false;stop(BadRequest);return;}
    scale=units_per_metre;
    bool have=read();uint64_t now=kja::now();
    // Stack verify (FP02 H3): K2's gate CREATES this mapping and latches failed=1 when it already exists. Drop our view
    // once the producer has been silent for 2 s (K2 closed/crashed, or "kja force off") so a restarted K2 can create it
    // again instead of losing Saber Throw until JA restarts. A reopened view restores ack/epoch/event cursors.
    {const uint64_t heard=request.qpc>openedAt?request.qpc:openedAt;
     if(heard<=now&&now-heard>2*kja::frequency()){live=false;stop(Inactive);release();return;}}
    live=have&&request.qpc&&request.qpc<=now&&now-request.qpc<=kja::frequency()/4
        &&(request.flags&Enabled)&&kja::live(input); // Classic locomotion may also jump; K2 publishes no cast rows there.
    if(have&&request.epoch!=epoch) {
        acroGuard.reset(); // New actor/area epoch, no stale take-off height
        stop(Inactive);epoch=request.epoch;ack=0;memset(bindings,0,sizeof(bindings));
        // Event sequences stay monotonic over epochs so acknowledgements remain unambiguous.
    }
    if(request.event_ack>response.last_event){live=false;response.overflow=1;}
    if(response.overflow)live=false;
    if(!live){stop(Inactive);if(have)ack=request.command_seq;return;}
    if(cast) {
        Request active=request;active.spell=spell;
        if(active.actor!=actor || validate(active)!=Ok)stop(Inactive);
    }
    gentity_t* self=&g_entities[0];auto& ps=self->client->ps;
    uint32_t mapped[15];ranks(request,mapped);
    if(!KJA_VertRankAuthorized(request.actor,request.epoch))mapped[Jump]=0;
    {static uint32_t old_rank=~0u,old_actor=~0u;
     if(old_rank!=mapped[Jump]||old_actor!=request.actor){old_rank=mapped[Jump];old_actor=request.actor;
        gi.Printf("KJA VERT01 jump actor=%08x epoch=%u rank=%u\n",old_actor,request.epoch,old_rank);}}
    // Level for the JKA acrobatics gates; 0 whenever the jump rank is 0 or not VERT01-authorized.
    acroPresent=kja_acro::present(request.flags);acroLevel=acroPresent&&mapped[Jump]?kja_acro::level(request.flags):0;
    featsWire=acroPresent?kja_feats02::unpack(request.flags):kja_feats02::Wire{};
    {static int old_bits=-1;static uint32_t old_actor=~0u,old_acro=~0u;
     const int bits=(featsWire.present?1:0)|(featsWire.strikes?2:0)|(featsWire.evasive?4:0)|(featsWire.advanced?8:0);
     if(bits!=old_bits||request.actor!=old_actor||acroLevel!=old_acro){old_bits=bits;old_actor=request.actor;old_acro=acroLevel;
        gi.Printf("KJA FEATS02 actor=%08x epoch=%u acro=%u present=%d strikes=%d evasive=%d advanced=%d strike_lev=%d\n",request.actor,
            request.epoch,acroLevel,featsWire.present,featsWire.strikes,featsWire.evasive,featsWire.advanced,
            kja_feats02::strike_level(true,acroPresent,featsWire,acroLevel,int(mapped[Jump])));}}
    // Only world ground refreshes the take-off record (NPC heads, props, movers close the guard).
    if(acroPresent)acroGuard.live_frame(ps.groundEntityNum!=ENTITYNUM_NONE,ps.groundEntityNum==ENTITYNUM_WORLD,ps.origin[2],KJA_VertReachUnits());
    {static int old_level=-1,old_fp=-1;static uint32_t old_actor=~0u;
     const int lvl=kja_acro::effective(true,acroPresent,acroLevel,int(mapped[Jump]));cvar_t* c=fpAcroCvar();const int fp=c?c->integer:-1;
     if(lvl!=old_level||fp!=old_fp||request.actor!=old_actor){old_level=lvl;old_fp=fp;old_actor=request.actor;
        gi.Printf("KJA WALLACRO01 actor=%08x epoch=%u jump=%u acro=%d src=%s reach=%.0f fp_acro=%d\n",old_actor,request.epoch,
            mapped[Jump],lvl,acroPresent?"k2":"stock",KJA_VertReachUnits(),fp);}}
    for(int i=3;i<15;++i){ps.forcePowerLevel[powers[i]]=mapped[i];if(mapped[i])ps.forcePowersKnown|=1<<powers[i];else ps.forcePowersKnown&=~(1<<powers[i]);}
    ps.forcePowerLevel[FP_SABERTHROW]=throw_rank(request);
    if(throw_rank(request))ps.forcePowersKnown|=1<<FP_SABERTHROW;else ps.forcePowersKnown&=~(1<<FP_SABERTHROW);
    ps.forcePower=ps.forcePowerMax=100; // finite native representation, replenished with no drain.
    // JA HP is a simulation sentinel; K2 death/ownership revokes Enabled.
    // CB01 owns the diagnostic HP sentinel and native death/reaction state.
    ps.forcePowersForced=0;
    testBind(input);
    if(cast&&level.time>=until)stop();
    if(cmd)cmd->buttons&=~(BUTTON_FORCEGRIP|BUTTON_FORCE_LIGHTNING|BUTTON_FORCE_DRAIN);
    if(request.command_seq!=ack && cmd) {
        ack=request.command_seq;
        if(request.command==Cancel){stop();}
        else if(request.command==Begin) {
            Result result=validate(request);
            char suffix[48]={};GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX",suffix,sizeof(suffix));
            if(strncmp(suffix,"FP02_",5)||!gi.cvar("kja_force_test","0",0)->integer)result=NotCommitted;
            if(cast)result=Busy;
            if(result!=Ok){uint32_t oldCast=cast,oldSpell=spell,oldActor=actor;int oldPower=power;
                cast=request.command_seq;spell=request.spell;actor=request.actor;power=-1;push(Rejected,result);
                cast=oldCast;spell=oldSpell;power=oldPower;actor=oldActor;
            } else {
                cast=request.command_seq;spell=request.spell;actor=request.actor;seenCount=0;started=false;
                const Spell* s=lookup(spell);power=powers[s->route];until=level.time+request.duration_ms;
                // Use the selected K2 tier, not the highest known tier of this JA family.
                if(power>=0)ps.forcePowerLevel[power]=s->rank;
                dispatching=true;
                switch(s->route) {
                case Push:ForceThrow(self,qfalse);break;
                case Pull:ForceThrow(self,qtrue);break;
                case Lightning:ForceLightning(self);break;
                case Grip:ForceGrip(self);break;
                case Speed:ForceSpeed(self,request.duration_ms);break;
                case Heal:ForceHeal(self);break;
                case Drain:ForceDrain(self,qtrue);break;
                case Protect:ForceProtect(self);break;
                case Absorb:ForceAbsorb(self);break;
                case Rage:ForceRage(self);break;
                case Sight:ForceSeeing(self);break;
                case K2Only:
                    if(!native_body(spell))NPC_SetAnim(self,SETANIM_TORSO,BOTH_FORCEPUSH,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
                    started=true;push(Started,Ok);if(s->self_target)KJA_ForceTarget(self,self,-1);else targetTrace(self);break;
                default:break;
                }
                dispatching=false;
                if(!started){push(Rejected,NativeRefused);stop(NativeRefused);}
            }
        }
    }
    if(cast) {
        const Spell* s=lookup(spell);if(power>=0&&s)ps.forcePowerLevel[power]=s->rank;
        if(cmd) {
            if(power==FP_GRIP)cmd->buttons|=BUTTON_FORCEGRIP;
            if(power==FP_LIGHTNING)cmd->buttons|=BUTTON_FORCE_LIGHTNING;
            if(power==FP_DRAIN)cmd->buttons|=BUTTON_FORCE_DRAIN;
        }
    }
}
void KJA_ForcePublish() {
    if(!shared)return;
    response.qpc=kja::now();++response.frame;response.epoch=epoch;response.ack_command=ack;
    response.active_cast=cast;response.active_spell=cast?spell:0xffffffffu;
    if(g_entities[0].client) {
        auto& ps=g_entities[0].client->ps;response.force_pool=ps.forcePower;response.active_bits=ps.forcePowersActive;
        response.ranks[0]=ps.forcePowerLevel[FP_SABERTHROW];response.ranks[1]=ps.saberInFlight;
        for(int i=3;i<15;++i)response.ranks[i]=ps.forcePowerLevel[powers[i]];
    }
    response.motion_count=0;
    for(auto& b:bindings)if(b.ent && b.ent->inuse && b.epoch==epoch && response.motion_count<KJA_MAX_ENTITIES) {
        Motion& m=response.motions[response.motion_count++];m={};m.object_id=b.id;m.generation=b.generation;m.epoch=epoch;m.cast=b.cast;
        m.lease_ms=live&&b.lease>level.time?b.lease-level.time:0;m.feet=vec(b.ent->currentOrigin);m.feet.z+=b.ent->mins[2]/scale;
        if(b.ent->client)m.velocity=vec(b.ent->client->ps.velocity);
    }
    auto* seq=(volatile LONG*)&shared->ja.seq;InterlockedIncrement(seq);MemoryBarrier();
    memcpy((char*)&shared->ja+4,(char*)&response+4,sizeof(response)-4);MemoryBarrier();InterlockedIncrement(seq);
}
void KJA_ForceClose() {KJA_VertClose();
    acroGuard.reset();acroPresent=false;acroLevel=0; // No take-off record survives a closed Force mapping
    stop(Inactive);if(shared)UnmapViewOfFile(shared);if(handle)CloseHandle(handle);
    shared=nullptr;handle=nullptr;managed=live=false;memset(bindings,0,sizeof(bindings));
}
