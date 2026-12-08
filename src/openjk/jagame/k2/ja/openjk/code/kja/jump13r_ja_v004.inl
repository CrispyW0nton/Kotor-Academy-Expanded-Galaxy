//  GPL-2.0-only. Included by kja_game.cpp immediately before KJA_ClientThink.
#include "protocol/jump13r_core_v004.h"
#include "kja_vertical_VERT01_v001.h"
extern const char* KJA_VertJumpBlockReason(gentity_t*,usercmd_t*);
namespace jump13r_ja {
using namespace kja_jump13r;
HANDLE handle=nullptr;Shared* shared=nullptr;Request request{};Pending pending[Count]{};
uint64_t retry=0;uint32_t selected=0,holdId=0;bool negotiated=false,active=false;
int eventBefore=0,groundBefore=ENTITYNUM_NONE;float vzBefore=0;
void report(Pending& p){
    gi.Printf("JUMP13R press id=%u result=%s reason=%s side=ja actor=%08x epoch=%u raw_qpc=%llu\n",
        p.press.id,result_name(p.status.result),reason_name(p.status.reason),p.press.actor,p.press.epoch,
        static_cast<unsigned long long>(p.press.qpc));
    if(!shared)return;Response out{};for(unsigned i=0;i<Count;++i)out.states[i]=pending[i].status;
    auto* seq=(volatile LONG*)&shared->ja.seq;InterlockedIncrement(seq);MemoryBarrier();
    memcpy((char*)&shared->ja+4,(char*)&out+4,sizeof(out)-4);MemoryBarrier();InterlockedIncrement(seq);
}
bool set(Pending& p,Result result,Reason reason,uint64_t now){bool changed=p.set(result,reason,now);if(changed)report(p);return changed;}
bool read(){
    uint64_t now=kja::now();
    if(!shared&&now>=retry){retry=now+kja::frequency()/4;char name[128];kja::mappingName(name,MappingName);
        handle=OpenFileMappingA(FILE_MAP_ALL_ACCESS,FALSE,name);
        if(handle){shared=(Shared*)MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,sizeof(Shared));
            if(!shared){CloseHandle(handle);handle=nullptr;}}}
    if(!shared||shared->magic!=Magic||shared->version!=Version||shared->size!=sizeof(Shared))return false;
    for(int n=0;n<8;++n){auto seq=shared->k2.seq;if(seq&1)continue;MemoryBarrier();Request p;
        memcpy(&p,&shared->k2,sizeof(p));MemoryBarrier();if(seq==shared->k2.seq){request=p;negotiated=true;return true;}}
    return false;
}
Reason rules(gentity_t* ent,usercmd_t* cmd){
    const char* why=KJA_VertJumpBlockReason(ent,cmd);
    if(!why)return Ready;
    if(!strcmp(why,"rules_stale"))return RulesStale;
    if(!strcmp(why,"no_jump_zone_or_normal_disabled"))return NoJumpZone;
    if(!strcmp(why,"ascent_obstructed"))return AscentBlocked;
    if(!strcmp(why,"no_safe_landing"))return NoLanding;
    return InvalidRules;
}
void frame(gentity_t* ent,usercmd_t* cmd){
    selected=0;active=false;if(!ent||!ent->client||!cmd)return;
    static cvar_t* cv=nullptr;if(!cv)cv=gi.cvar("jump13r","1",0);
    const bool have=read();const uint64_t now=kja::now(),freq=kja::frequency();
    if(!cv||!cv->integer||(have&&!request.enabled)){
        holdId=0;
        for(auto& p:pending)if(p.press.id&&!p.terminal())set(p,Refused,Disabled,now);
        return; // exact 13q command path
    }
    if(!negotiated)return; // older bridge compatibility
    const bool flying=KJA_PlayerJetPowered(ent);
    if(flying) holdId=0;
    // Once negotiated, stale/mid-write peers cannot leak a raw jump through a safety gate.
    if(cmd->upmove>0)cmd->upmove=0;
    const bool fresh=have&&request.qpc&&request.qpc<=now&&now-request.qpc<=freq/4;
    kja_loadout load{};kja_get_loadout(&input,&load);
    active=fresh&&request.enabled&&live&&!frozen&&kja::fresh(input)&&!kja_handoff_ja::moving()
        &&input.frame>=request.frame&&kja_valid_loadout(&load)&&load.player_id==request.actor;
    if(!active||request.gate!=Ready||!request.physical_down||request.head!=holdId)holdId=0;
    for(unsigned i=0;i<Count;++i){const auto& e=request.presses[i];if(!e.id)continue;auto& p=pending[i];
        if(p.press.id!=e.id){
            if(p.press.id&&!p.terminal())set(p,Refused,Superseded,now);
            p.receive(e,now);report(p);
        }
        if(p.terminal())continue;
        if(flying){set(p,Refused,Animation,now);continue;}
        Reason why=Reason(request.gate);
        if(!fresh)why=PeerStale;
        else if(request.actor!=e.actor||request.epoch!=e.epoch)why=WorldChanged;
        else if(ent->health<=0||KJA_CombatPlayerDead())why=Dead;
        else if(KJA_NpcHeld(ent)||KJA_NpcFrozen(ent)||KJA_RancorHeld(ent)||PM_InKnockDown(&ent->client->ps))why=Helpless;
        else if(!KJA_DroidCanJump(ent))why=Droid;
        else if(why==Ready&&!active)why=ModuleWait;
        const auto previous=p.status;
        bool eligible=p.gate(why,now,freq,request.actor,request.epoch);
        if(previous.result!=p.status.result||previous.reason!=p.status.reason)report(p);
        if(!eligible)continue;
        usercmd_t check=*cmd;check.upmove=127;Reason rule=rules(ent,&check);
        if(rule!=Ready){set(p,hard(rule)?Refused:Buffered,rule,now);continue;}
        // One first offer supports native wall acrobatics; retries wait for actual ground.
        if(p.offered&&ent->client->ps.groundEntityNum==ENTITYNUM_NONE){set(p,Buffered,Airborne,now);continue;}
        if(!selected||p.press.id<selected)selected=p.press.id;
    }
    if(selected){auto& p=pending[selected%Count];
        // A new physical edge proves release even if JA missed a very short key-up.
        // Never clear any time/knockback/animation/safety bit.
        if(!p.rearmed){ent->client->ps.pm_flags&=~PMF_JUMP_HELD;p.rearmed=true;}
        p.offered=true;cmd->upmove=127;return;
    }
    // Keep stock hold-to-rise only for this exact, successfully acknowledged physical press.
    if(active&&holdId&&request.physical_down&&request.head==holdId){const auto& p=pending[holdId%Count];
        if(p.press.id==request.head&&p.status.result==Jumped)cmd->upmove=127;}
}
}
void KJA_Jump13RBeforeMove(pmove_t* pm,bool duel){
    using namespace jump13r_ja;if(!pm||!pm->gent||pm->gent->s.number||!selected)return;
    auto& p=pending[selected%Count];if(p.terminal())return;
    if(duel||pm->cmd.upmove<=0){set(p,kja_jump13r::Buffered,kja_jump13r::Animation,kja::now());selected=0;return;}
    if(!within(kja::now(),p.press.qpc,kja::frequency())){set(p,Refused,NativePmove,kja::now());pm->cmd.upmove=0;selected=0;return;}
    eventBefore=pm->ps->eventSequence;groundBefore=pm->ps->groundEntityNum;vzBefore=pm->ps->velocity[2];
}
void KJA_Jump13RAfterMove(pmove_t* pm){
    using namespace jump13r_ja;if(!pm||!pm->gent||pm->gent->s.number||!selected)return;
    auto& p=pending[selected%Count];if(p.terminal())return;const uint64_t now=kja::now();
    bool event=false;for(int n=eventBefore;n<pm->ps->eventSequence&&n<eventBefore+MAX_PS_EVENTS;++n)
        if(pm->ps->events[n&(MAX_PS_EVENTS-1)]==EV_JUMP)event=true;
    const bool lift=pm->ps->groundEntityNum==ENTITYNUM_NONE&&pm->ps->velocity[2]>1&&
        (groundBefore!=ENTITYNUM_NONE||((pm->ps->pm_flags&PMF_JUMPING)&&pm->ps->velocity[2]>vzBefore+1));
    if(event||lift){set(p,kja_jump13r::Jumped,kja_jump13r::PmoveTakeoff,now);
        if(request.physical_down&&request.head==selected)holdId=selected;}
    else set(p,kja_jump13r::Buffered,pm->ps->groundEntityNum==ENTITYNUM_NONE?kja_jump13r::Airborne:
        pm->ps->pm_time>0?kja_jump13r::Landing:kja_jump13r::NativePmove,now);
}
