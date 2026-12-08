//  GPL-2.0-only. Native K2 cached awareness is the acquisition/retention authority.
#include "../game/g_local.h"
#include "../game/b_local.h"
#include "kja_npc_game_ENEMY01_v002.h"
#include "kja_stealth_STEALTH01_v004.h"
#include "kja_stealth_win_STEALTH01_v003.h"
#include <cstring>
extern bool KJA_Aj328Body(const gentity_t*);
extern bool KJA_Aj328Audience(gentity_t*,gentity_t*);
extern void G_ClearEnemy(gentity_t*);
extern void WP_ForcePowerStop(gentity_t*,forcePowers_t);
namespace {
kja_stealth::Mapping map;
kja_stealth::Snapshot sample{};
kja_npc_k2 keys{};
bool strict=false,valid=false;uint32_t hostSession=0,session=0,torn=0,denied=0,suppressed=0;
uint64_t logWindow=0;unsigned logBudget=0;
void clearTarget(gentity_t* e){
    if(!e)return;
    // G_SetEnemy(e,nullptr) is a NO-OP. G_ClearEnemy honours LOCKEDENEMY only if
    // G_ValidEnemy passes, which now includes this native gate.
    G_ClearEnemy(e);e->enemy=nullptr;
    if(e->NPC){e->NPC->goalEntity=nullptr;e->NPC->lastGoalEntity=nullptr;
        e->NPC->enemyLastSeenTime=0;VectorClear(e->NPC->enemyLastSeenLocation);}
    if(e->client){
        for(int p:{int(FP_GRIP),int(FP_LIGHTNING),int(FP_DRAIN)})
            if(e->client->ps.forcePowersActive&(1u<<p))WP_ForcePowerStop(e,forcePowers_t(p));
    }
}
void diagnostic(gentity_t* e,uint32_t id,uint32_t target,uint32_t epoch,kja_stealth::Reason why){
    struct Memo{uint32_t id=0,target=0,epoch=0,reason=~0u;};static Memo memo[KJA_NPC_SLOTS];
    int slot=KJA_NpcSlotOf(e);if(slot<0||slot>=int(KJA_NPC_SLOTS))return;
    auto& m=memo[slot];if(m.id==id&&m.target==target&&m.epoch==epoch&&m.reason==uint32_t(why))return;
    m={id,target,epoch,uint32_t(why)};
    auto now=kja_stealth::clock();auto freq=kja_stealth::frequency();
    if(!logWindow||now-logWindow>=freq){logWindow=now;logBudget=8;}
    uint32_t raw=0,state=0,refresh=0,roll=0;
    for(uint32_t i=0;i<sample.count&&i<kja_stealth::MaxPairs;++i)if(sample.pairs[i].observer==id&&sample.pairs[i].target==target){
        raw=sample.pairs[i].native_bits;state=sample.pairs[i].sample;refresh=sample.pairs[i].native_refresh_ms;roll=sample.pairs[i].native_roll_ms;break;}
    if(logBudget){--logBudget;gi.Printf("STEALTH01 target observer=%08x target=%08x area=%08x host=%u owner=%u reason=%u sample=%u raw=%02x seen=%u heard=%u native_refresh_ms=%u native_roll_ms=%u source_qpc=%llu frame=%u suppressed=%u\n",
        id,target,keys.area_id,keys.host_epoch,epoch,unsigned(why),state,raw,raw&1u,(raw>>1)&1u,refresh,roll,sample.qpc,sample.frame,suppressed);}
    else ++suppressed;
}
}
void KJA_StealthFrame(const kja_npc_k2& input,bool usable){
    keys=input;valid=false;sample={};
    if(!map.open(false))return;
    // A recognized mapping negotiates support. From here, malformed/stale input
    // denies owned AI until K2 explicitly publishes a fresh disabled snapshot.
    strict=true;
    if(!kja_stealth::read(map.data->k2,sample)){++torn;return;}
    const auto now=kja_stealth::clock(),freq=kja_stealth::frequency();
    if(!kja_stealth::fresh(sample.qpc,now,freq))return;
    if(!sample.enabled){strict=false;return;}
    if(!usable||!sample.session||sample.host_epoch!=input.host_epoch||sample.area!=input.area_id||sample.player!=input.player_id)return;
    hostSession=sample.session;
    if(!session){session=uint32_t(now)^(GetCurrentProcessId()<<16)^kja_stealth::Capability;if(!session)session=1;}
    kja_stealth::Ack ack{};ack.session=session;ack.qpc=now;ack.capability=kja_stealth::Capability;
    ack.host_session=sample.session;ack.host_epoch=sample.host_epoch;ack.area=sample.area;ack.player=sample.player;
    ack.observed_frame=sample.frame;
    KJA_StealthContactFence(ack.contact_session,ack.contact_head);
    for(unsigned i=0;i<KJA_NPC_SLOTS;++i){const auto& g=input.grants[i];
        auto& f=ack.flights[i];f.id=g.object_id;f.generation=g.generation;f.owner_epoch=g.owner_epoch;
        f.count=KJA_StealthFlights(f.id,f.generation,f.owner_epoch);
        gentity_t* e=nullptr;uint32_t id=0,gen=0;
        if(KJA_NpcTargetSlot(int(i),e,id,gen)&&id==f.id&&gen==f.generation&&e&&e->client&&e->client->ps.saberInFlight)++f.count;
    }
    kja_stealth::write(map.data->ja,ack);
    valid=sample.count<=kja_stealth::MaxPairs&&!sample.overflow;
}
bool KJA_StealthAllows(gentity_t* a,gentity_t* b){
    if(KJA_Aj328Body(a))return KJA_Aj328Audience(a,b);
    if(KJA_Aj328Body(b)){
        if(!KJA_Aj328Audience(a,b))return false;
        b=&g_entities[0]; // A hostile must already have native awareness of this caster.
    }
    uint32_t id=0,gen=0,epoch=0;
    if(!a||!KJA_NpcStealthKey(a,id,gen,epoch))return true; // includes spawning bodies
    if(!strict)return true;
    uint32_t target=0,tgen=0;
    kja_stealth::Reason why=kja_stealth::MissingPair;
    if(b&&KJA_CompIdentity(b,target,tgen)){
        why=valid?kja_stealth::lookup(sample,kja_stealth::clock(),kja_stealth::frequency(),hostSession,
            keys.host_epoch,keys.area_id,keys.player_id,id,gen,epoch,target,tgen):kja_stealth::Stale;
    }
    diagnostic(a,id,target,epoch,why);
    if(why!=kja_stealth::Known)++denied;
    return why==kja_stealth::Known;
}
bool KJA_StealthBehavior(gentity_t* e,usercmd_t* cmd){
    if(!strict||!KJA_NpcBody(e))return false;
    if(e->enemy&&!KJA_StealthAllows(e,e->enemy))clearTarget(e);
    if(!e->enemy){
        auto* alternate=KJA_CompEnemyFor(e); // nearest native-known opponent; no global cloak
        if(alternate)G_SetEnemy(e,alternate);
    }
    if(e->enemy)return false;
    // Native-known empty: companion follow remains available. K2 releases enemies
    // via its normal ownership handshake and existing regrant backoff.
    if(e->client&&e->client->playerTeam==TEAM_PLAYER)return false;
    if(cmd){cmd->buttons=0;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;}
    return true;
}
void KJA_StealthCmd(gentity_t* e,usercmd_t* cmd){
    if(!strict||!KJA_NpcBody(e)||!cmd)return;
    if(e->enemy&&!KJA_StealthAllows(e,e->enemy)){
        clearTarget(e);cmd->buttons=0;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
    }
    if(!e->enemy){cmd->buttons=0;
        if(e->client&&e->client->playerTeam!=TEAM_PLAYER)cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
    }
}
void KJA_StealthClose(){map.close();sample={};keys={};valid=false;strict=false;hostSession=session=0;}

float KJA_StealthSpeed(gentity_t* e,float requested){
    if(!strict||!e||(!e->s.number&&!KJA_StealthPlayerMotion()))return requested;
    uint32_t id=keys.player_id,gen=0,epoch=keys.host_epoch;
    if(e->s.number&&!KJA_NpcStealthKey(e,id,gen,epoch))return requested;
    if(!valid||!kja_stealth::fresh(sample.qpc,kja_stealth::clock(),kja_stealth::frequency()))return 0.f;
    for(const auto& m:sample.motion)if(m.id==id&&m.generation==gen&&m.owner_epoch==epoch&&m.area==keys.area_id)
        return kja_stealth::capped_speed(m,requested,36.f);
    return 0.f; // K2's native read failure requests existing safe Live OFF hand-back.
}
