// GPL-2.0-only. Included once by the combat translation unit (shares its guards).
#include "kja_enemy02_ENEMY02_v001.h"
#include "kja_blaster02_runtime_BLASTER02_v002.h"
#include "kja_npc_hands_NPCARMS01_v001.h"
#include <atomic>
#include <cmath>
#include <cstring>
#include <cstddef>
#include "protocol/kja_heat_HEAT01_v001.h"
// CLAUDEFIX18: HEAT02 includes HEAT01 as a sibling. In the official layered JA build that sibling is found only in the root protocol folder,
// a second path of this pragma-once header (C2374 in unit 180). The alias sends it to the JA010 copy included above.
#pragma include_alias("kja_heat_HEAT01_v001.h", "protocol/kja_heat_HEAT01_v001.h")
#include "protocol/kja_heat_HEAT02_v001.h"
#include "kja_fire_charge_GUNPLAY01_v001.h"
int KJA_HunterAimHand(const gentity_t*);
bool KJA_Hk147Owns(const gentity_t*);
bool KJA_Hk148Projectile(gentity_t*);
bool KJA_Calofix01Owned(const gentity_t* owner);
namespace {
kja_blaster::Mapping blasterMap;kja_blaster::State blasterState{};
static int modes02_holdStart=0,modes02_charge=0,modes02_pendingCharge=0;static bool modes02_held=false;   // JABUILD01: moved up (MODES02 never compiled: used at rangedSeed/KJA_BlasterBegin before this declaration)
struct RangedShot { bool valid=false,used=false,deflectable=false;uint32_t epoch=0,actor=0,generation=0,metadata=0,token=0;
    int birth=0;unsigned droidWeapon50=0;uint32_t sourceEpoch=0;int sourceSlot=-1,hunterHand=-1;kja_loadout load{}; };
RangedShot rangedShots[MAX_GENTITIES],beamShot{};
struct DroidVolley50 {uint32_t token=0;bool used=false;};
DroidVolley50 droidVolleys50[512]{};
gentity_t* droidExplosives50[8]{};
unsigned droidExplosiveCount50=0;
bool droidExtra50(unsigned weapon){
    return weapon==WP_FLECHETTE||weapon==WP_DEMP2||weapon==WP_CONCUSSION||weapon==WP_ROCKET_LAUNCHER;
}
bool droidContact50(unsigned weapon,int mod){
    switch(weapon){
        case WP_FLECHETTE:return mod==MOD_FLECHETTE;
        case WP_DEMP2:return mod==MOD_DEMP2;
        case WP_CONCUSSION:return mod==MOD_CONC;
        case WP_ROCKET_LAUNCHER:return mod==MOD_ROCKET||mod==MOD_ROCKET_ALT;
        default:return false;
    }
}

struct SaberGate { int time=-1,defender=-1,result=-1;bool reflect=false; } saberGates[MAX_GENTITIES];
kja_npc_hands::Toggle npcHands[MAX_GENTITIES];
kja_npc_hands::Toggle caloHandsByEntity[MAX_GENTITIES];
bool npcHandCalo=false;
int npcHandEntity=-1;uint32_t npcHandId=0,npcHandEpoch=0;
uint32_t shotToken=0;bool fireContext=false;bool fireAlt=false;
bool inputAlt=false;int inputTime=-1;
bool blasterReady(){return active&&blasterState.enabled&&blasterState.epoch==host.host_epoch
    &&blasterState.player==host.player_id&&blasterState.revision==gear.revision
    &&kja_cb::fresh(blasterState.qpc,kja_cb::now(),kja_cb::frequency());}
void blasterFrame(){blasterState.enabled=0;
    if(blasterMap.open()){kja_blaster::State next{};if(kja_cb::read(blasterMap.data->state,next)
        &&next.count<=KJA_CB_ENTITIES+1&&kja_blaster::profile_ok(next.profile))blasterState=next;}}
RangedShot rangedSeed(gentity_t* actor,bool allocate=true){RangedShot s{};
    if(!blasterReady()||!actor||!actor->client||KJA_NpcHeld(actor)||KJA_NpcFrozen(actor))return s;
    s.epoch=host.host_epoch;kja_blaster::Profile p=blasterState.profile;
    if(actor->s.number==0){s.actor=gear.player_id;s.load=gear;s.deflectable=blasterState.deflectable!=0;}
    else {kja_npc_attack a{};if(!KJA_NpcAttackInfo(actor,a))return s;
        kja_npc_grant g{};memcpy(g.reserved,a.ranged_policy,sizeof(g.reserved));
        const unsigned family50=(g.reserved[0]>>12)&15u;
        g.reserved[0]&=~0xf000u;
        if(family50>8||!kja_enemy02::valid(g))return s;
        if(family50&&droidExtra50(actor->s.weapon))s.droidWeapon50=actor->s.weapon;
        s.actor=a.id;s.generation=a.generation;s.sourceEpoch=a.owner_epoch;s.sourceSlot=a.slot;
        s.load.tag=KJA_EQUIP_TAG;s.load.flags=KJA_EQUIP_VALID;s.load.player_id=a.id;s.load.revision=a.revision;
        s.load.right=a.right;s.load.left=a.left;p=kja_enemy02::profile(g);s.deflectable=kja_enemy02::deflectable(g);}
    const auto& w=s.load.right.weapon_class==KJA_W_NONE?s.load.left:s.load.right;
    if(!kja_blaster::ranged(w.weapon_class))return RangedShot{};
    s.hunterHand=KJA_HunterAimHand(actor);
    s.valid=true;unsigned family=fireAlt?p.alternate:p.primary;
    unsigned charge=0;if(actor->s.number>0){family=KJA_NpcModeFamily(actor,family);charge=KJA_NpcModeCharge(actor);if(family==kja_blaster::Power&&charge<3)family=kja_blaster::Normal;}
    if(s.hunterHand>=0) { family=kja_blaster::Normal; charge=0; }
    if(actor->s.number==0&&family==kja_blaster::Power&&modes02_pendingCharge<3)family=kja_blaster::Normal;   // MODES02: a tap in Power mode is a normal shot
    s.metadata=s.sourceSlot>=0?kja_enemy02::metadata(s.sourceSlot,family,fireAlt,false,family==kja_blaster::Power?charge:0):kja_blaster::Tag|family|(fireAlt?kja_blaster::Alt:0);
    if (allocate) {
        if (++shotToken==0) ++shotToken;
        s.token=shotToken;
        if(s.droidWeapon50)droidVolleys50[s.token%512]={s.token,false};
    }
    return s;
}
bool rangedSourceLive(const RangedShot& s){
    if(s.sourceSlot<0)return s.load.revision==gear.revision&&s.load.player_id==gear.player_id
        &&s.load.right.object_id==gear.right.object_id&&s.load.left.object_id==gear.left.object_id;
    gentity_t* e=nullptr;uint32_t id=0,gen=0;kja_npc_attack a{};
    return KJA_NpcTargetSlot(s.sourceSlot,e,id,gen)&&id==s.load.player_id&&KJA_NpcAttackInfo(e,a)
        &&a.owner_epoch==s.sourceEpoch&&a.revision==s.load.revision
        &&a.right.object_id==s.load.right.object_id&&a.left.object_id==s.load.left.object_id;
}
// A K2 result-9 authorizes one directed return trace. Its first opposed body requests
// a separate ENEMY02 reflected attack roll. JA never writes HP or rolls for either contact.
void mdc_return(const MdcReturn& r,const kja_cb_verdict& v,const vec3_t start,int submitted){
    if(!active||!blasterReady()||host.player_id!=r.actor||level.time<submitted||level.time-submitted>250||
       !KJA_MdcReturnLive(r.actor,r.area,r.epoch,r.session)||host.host_epoch!=v.host_epoch||out.producer_session!=v.producer_session)return;
    const unsigned slot=kja_enemy02::source_slot(r.source.reserved);
    gentity_t* shooter=nullptr;uint32_t shooterId=0,generation=0;kja_npc_attack grant{};
    if(slot>=KJA_NPC_SLOTS||!KJA_NpcTargetSlot(int(slot),shooter,shooterId,generation)||
       shooterId!=r.source.attacker||generation!=r.source.attack_token||!KJA_NpcAttackInfo(shooter,grant)||
       grant.owner_epoch!=r.source.loadout_revision)return;
    vec3_t dir={r.direction.x,r.direction.y,r.direction.z},end;
    // The first ray stopped at this body's near face. Allow one JA unit for trace quantisation.
    const float reach=std::min(12.f*metres,r.range*metres+1.f);
    VectorMA(start,reach,dir,end);trace_t trace;
    gi.trace(&trace,start,nullptr,nullptr,end,0,MASK_SHOT & ~CONTENTS_LIGHTSABER,G2_NOCOLLIDE,0);
    if(trace.startsolid||trace.allsolid||trace.fraction>=1||trace.entityNum<=0||trace.entityNum>=ENTITYNUM_WORLD)return;
    auto* victim=&g_entities[trace.entityNum];
    if(!victim->inuse||!KJA_CompOpponents(&g_entities[0],victim))return;
    kja_cb_event e=r.source;
    if(!KJA_CompIdentity(victim,e.target,e.target_generation)||
       !mdcombat01::same_return_body(r.actor,r.victim,r.generation,e.target,e.target_generation))return;
    e.attacker=r.actor;e.attack_token=0;e.sequence=0;e.qpc=kja_cb::now();
    e.reserved=kja_enemy02::metadata(kja_enemy02::source_slot(r.source.reserved),0,false,true);
    e.location=KJA_CB_TORSO;e.critical_hint=0;
    e.point={trace.endpos[0]/metres,trace.endpos[1]/metres,trace.endpos[2]/metres};
    kja_mesh_game::stage(e,out,&g_entities[0],victim,nullptr,int(e.hand),0,metres,start,dir,12.f*metres);
    if(!kja_cb::push(out,host,e))return;
    Pending& q=pending[(out.head-1)%KJA_CB_EVENTS];q={};q.key=kja_cb::pending_key(e,out.head,out.producer_session);
    q.mdcSecondary=true;q.mdcOriginal=v.event_sequence;
    q.ranged=true;q.kind=e.kind;q.time=level.time;VectorCopy(trace.endpos,q.point);
    publish();gi.Printf("MDCOMBAT01 return original=%u followup=%u target=%08x\n",v.event_sequence,out.head,e.target);
}
void rangedCreated(gentity_t* missile,gentity_t* owner){if(!missile||missile->s.number<=0||missile->s.number>=MAX_GENTITIES)return;
    auto& s=rangedShots[missile->s.number];s={};saberGates[missile->s.number]={};
    if(fireContext&&owner){
        if(KJA_Hk147Owns(owner)) {
            if (!KJA_Hk148Projectile(owner)) return;
            gi.Printf("HKREALTIME148 gun_projectile sim=%d qpc=%llu actor=%08x gen=%u ep=%u token=%u missile=%d\n",
                level.time,kja_cb::now(),beamShot.actor,beamShot.generation,beamShot.sourceEpoch,
                beamShot.token,missile->s.number);
        }
        if(beamShot.hunterHand>=0)gi.Printf("HUNTERAIM03 projectile actor=%08x gen=%u epoch=%u tick=%u hand=%d token=%u entity=%d\n",
            beamShot.actor,beamShot.generation,beamShot.sourceEpoch,uint32_t(level.time),beamShot.hunterHand,beamShot.token,missile->s.number);
        s=beamShot;s.used=false;s.birth=missile->s.pos.trTime;
        if((s.droidWeapon50==WP_CONCUSSION||s.droidWeapon50==WP_ROCKET_LAUNCHER)&&droidExplosiveCount50<8)
            droidExplosives50[droidExplosiveCount50++]=missile;
        if(npcHandCalo&&owner->s.number==npcHandEntity&&KJA_Calofix01Owned(owner)&&
           s.load.right.base_item==13&&s.load.left.base_item==13&&kja_blaster02::dual(s.load))
            gi.Printf("CALOFIX01 ability=dual_heavy_blasters id=%08x gen=%u epoch=%u hand=%u stage=projectile\n",
                      s.actor,s.generation,s.sourceEpoch,caloHandsByEntity[npcHandEntity].hand);
    }
}
bool rangedDamage(gentity_t* target,gentity_t* attacker,gentity_t* missile,const vec3_t point,int mod,int hitLoc,int localHit=0){
    if(!blasterReady()||!target||!attacker)return false;
    const bool beam=mod==MOD_DISRUPTOR||mod==MOD_SNIPER;
    const bool bolt=mod==MOD_BRYAR||mod==MOD_BRYAR_ALT||mod==MOD_BLASTER||mod==MOD_BLASTER_ALT||mod==MOD_REPEATER;
    const bool extra=!beam&&!bolt&&missile&&missile->s.number>0&&missile->s.number<MAX_GENTITIES&&
        droidContact50(rangedShots[missile->s.number].droidWeapon50,mod);
    if(!beam&&!bolt&&!extra)return false;
    Proxy* p=lookup(target);if(!p)p=lookupOwned(target);
    const bool player=target->s.number==0;
    if(!p&&!player&&!localHit)return false;
    RangedShot* s=beam&&fireContext?&beamShot:missile&&missile->s.number>0&&missile->s.number<MAX_GENTITIES
        ?&rangedShots[missile->s.number]:nullptr;
    if(!s||!s->valid||s->used||!rangedSourceLive(*s)||s->epoch!=host.host_epoch||(!beam&&s->birth!=missile->s.pos.trTime))return true;
    if(s->actor==host.player_id){if(attacker->s.number!=0||player)return true;}
    else {kja_npc_attack a{};if(!KJA_NpcAttackInfo(attacker,a)||a.id!=s->actor||a.generation!=s->generation)return true;}
    const unsigned hand=s->hunterHand>=0?unsigned(s->hunterHand):s->load.right.weapon_class==KJA_W_NONE?1:0;const auto& w=hand?s->load.left:s->load.right;
    if(!kja_blaster::ranged(w.weapon_class))return true;
    if(beam&&s->sourceSlot>=0&&target->client){
        const kja_blaster::Skill* skill=nullptr;const unsigned defender=(player||localHit)?host.player_id:p->id;
        for(unsigned i=0;i<blasterState.count;++i)if(blasterState.actors[i].id==defender)skill=&blasterState.actors[i];
        vec3_t toward,forward;VectorSubtract(attacker->currentOrigin,target->currentOrigin,toward);VectorNormalize(toward);
        AngleVectors(target->client->ps.viewangles,forward,nullptr,nullptr);
        const bool lit=target->client->ps.weapon==WP_SABER&&target->client->ps.SaberActive()&&!target->client->ps.saberInFlight;
        if(skill&&s->deflectable&&kja_blaster::deflect(*skill,blasterState.config,active,lit,KJA_SaberNonBlocking(target),DotProduct(toward,forward),Q_irand(0,99))){
            s->used=true;vec3_t at;VectorCopy(point?point:target->currentOrigin,at);WP_SaberBlockNonRandom(target,at,qtrue);return true;}
    }
    s->used=true; // at most one target contact per bolt/beam, including ring pressure
    if(extra){
        auto& volley=droidVolleys50[s->token%512];
        if(volley.token!=s->token||volley.used)return true;
        volley.used=true; // one K2 proposal for the flechette volley as well as each other shot
    }
    kja_cb_event e{};e.host_epoch=s->epoch;e.attacker=s->actor;e.target=(player||localHit)?host.player_id:p->id;
    e.target_generation=(player||localHit)?0:p->generation;e.item_id=w.object_id;e.weapon_class=w.weapon_class;
    e.loadout_revision=s->sourceSlot>=0?s->sourceEpoch:s->load.revision;e.kind=KJA_CB_BLASTER;e.location=location(hitLoc);e.hand=hand;
    e.attack_token=(s->sourceSlot>=0||(s->metadata&kja_blaster::Reflected))?s->generation:s->token;e.reserved=s->metadata;
    e.qpc=kja_cb::now();const float* at=point?point:target->currentOrigin;e.point={at[0]/metres,at[1]/metres,at[2]/metres};
    if(localHit){
        if(s->sourceSlot>=0 && KJA_Aj328Incoming(e,host))KJA_Aj328Hit(localHit);
        return true;
    }
    kja_mesh_game::stage(e,out,attacker,target,missile,int(hand),0,metres);
    if(kja_cb::push(out,host,e)){
        Pending& q=pending[(out.head-1)%KJA_CB_EVENTS];q={};q.key=kja_cb::pending_key(e,out.head,out.producer_session);
        q.ranged=true;q.rangedFamily=e.reserved&255u;q.kind=KJA_CB_BLASTER;q.time=level.time;
        if(extra)gi.Printf("DROIDFX50 contact id=%08x ep=%u target=%08x wp=%u token=%u seq=%u rolls=kotor\n",
            s->actor,s->sourceEpoch,e.target,s->droidWeapon50,s->token,out.head);
        q.incoming=kja_companion::direction(host,e.attacker,e.target)==2;VectorCopy(at,q.point);
        vec3_t toward{};
        if(missile)VectorScale(missile->s.pos.trDelta,-1.f,toward);
        if(!beam && player && KJA_GuardRuntime149Facing(target,toward) && s->sourceSlot>=0 && s->deflectable && !(s->metadata&kja_blaster::Reflected) &&
           KJA_MdcGuard(target)){
            mdcombat01::Contact c{};c.combatSession=out.producer_session;c.combatEpoch=e.host_epoch;c.event=out.head;
            c.shooter=e.attacker;c.defender=e.target;
            const auto family=e.reserved&255u;
            c.aimed=guard_runtime149::stamp(family==kja_blaster::Power||family==kja_blaster::Sniper?2u:0u,false,false);
            vec3_t dir,end;AngleVectors(target->client->ps.viewangles,dir,nullptr,nullptr);
            VectorMA(at,12.f*metres,dir,end);trace_t trace;
            gi.trace(&trace,at,nullptr,nullptr,end,target->s.number,MASK_SHOT & ~CONTENTS_LIGHTSABER,G2_NOCOLLIDE,0);
            c.distance=trace.startsolid||trace.allsolid?0.f:12.f*trace.fraction;
            c.direction={dir[0],dir[1],dir[2]};
            if(KJA_MdcVfxId(missile,c)&&KJA_MdcContact(c)){
                q.mdcManual=true;
                KJA_MdcMarkEnd(missile);
                if((c.aimed&guard_runtime149::Aimed) && !trace.startsolid && !trace.allsolid && trace.fraction<1 &&
                   trace.entityNum>0 && trace.entityNum<ENTITYNUM_WORLD){
                    auto* hit=&g_entities[trace.entityNum];
                    if(hit->inuse && KJA_CompOpponents(target,hit) &&
                       KJA_CompIdentity(hit,q.mdc.victim,q.mdc.generation)){
                        q.mdc.actor=e.target;q.mdc.source=e;q.mdc.direction=c.direction;
                        q.mdc.range=c.distance;q.mdc.session=c.session;
                        q.mdc.epoch=c.moveEpoch;q.mdc.area=c.moveArea;
                    }
                }
                if(debug&&debug->integer)gi.Printf("MDCOMBAT01 contact t=%d seq=%u projectile=%u aim=%u range_m=%.3f candidate=%08x\n",
                    level.time,c.event,c.projectile,c.aimed,c.distance,q.mdc.victim);
            }
        }
        if(s->hunterHand>=0)gi.Printf("HUNTERAIM03 contact actor=%08x gen=%u epoch=%u target=%08x tgen=%u hand=%u token=%u seq=%u\n",
            e.attacker,s->generation,s->sourceEpoch,e.target,e.target_generation,hand,s->token,out.head);
        if(KJA_Hk147Owns(attacker))
            gi.Printf("HKREALTIME148 gun_contact sim=%d qpc=%llu actor=%08x gen=%u ep=%u target=%08x tgen=%u token=%u seq=%u\n",
                level.time,e.qpc,e.attacker,s->generation,s->sourceEpoch,e.target,e.target_generation,s->token,out.head);
        if(debug&&debug->integer)gi.Printf("BLASTER01 contact seq=%u attacker=%08x target=%08x reflected=%d token=%u\n",out.head,e.attacker,e.target,(e.reserved&kja_blaster::Reflected)!=0,e.attack_token);
    }
    publish();return true;
}
}
namespace kja_heat_ja { static void shot(gentity_t* pl,uint32_t family,int charge); }   // JABUILD01: used by KJA_BlasterBegin before the MODES02 block
bool KJA_HunterAimContext(){return fireContext&&beamShot.hunterHand>=0;}
unsigned KJA_NpcBlasterHand(int entity,unsigned id,unsigned epoch,unsigned fallback){
    if(fireContext&&beamShot.hunterHand>=0&&beamShot.actor==id&&beamShot.sourceEpoch==epoch)
        return unsigned(beamShot.hunterHand);
    return fireContext&&entity>0&&entity<MAX_GENTITIES&&npcHandEntity==entity&&npcHandId==id&&npcHandEpoch==epoch
        ?(npcHandCalo?caloHandsByEntity[entity].hand:npcHands[entity].hand):fallback;
}
float KJA_Blaster13LSpread(gentity_t* actor,float spread){
    static cvar_t* enabled=gi.cvar("kja_blaster13l_balance","1",0);
    static cvar_t* setting=gi.cvar("kja_blaster13l_spread_pct","85",0);
    if(!actor||!fireContext||!beamShot.valid||!rangedSourceLive(beamShot)||
        !kja_companion::party(host,beamShot.actor))return spread;
    if(actor->s.number==0){if(beamShot.actor!=host.player_id)return spread;}
    else {kja_npc_attack a{};if(!KJA_NpcAttackInfo(actor,a)||a.id!=beamShot.actor||a.generation!=beamShot.generation)return spread;}
    const int percent=!enabled->integer?100:setting->integer<80?80:setting->integer>100?100:setting->integer;
    static uint32_t priorActor=KJA_ITEM_NONE;static int priorPercent=-1;
    if(priorActor!=beamShot.actor||priorPercent!=percent){priorActor=beamShot.actor;priorPercent=percent;
        gi.Printf("BLASTER13L JA spread actor=%08x pct=%d party=1 heat_unchanged=1\n",priorActor,percent);}
    return spread*(float(percent)*.01f);
}
int KJA_BlasterWeapon(unsigned revision,unsigned cls,int fallback){
    if(!blasterReady()||revision!=blasterState.revision||!kja_blaster::ranged(cls))return fallback;
    switch(blasterState.profile.simulation){case kja_blaster::Pistol:return WP_BLASTER_PISTOL;
    case kja_blaster::Rifle:return WP_BLASTER;case kja_blaster::Repeater:return WP_REPEATER;
    case kja_blaster::Disruptor:return WP_DISRUPTOR;default:return fallback;}
}
bool KJA_BlasterBegin(gentity_t* actor,bool alt){
    if(KJA_BlasterChargeEnabled()&&actor&&actor->s.number==0&&!KJA_BlasterChargeTake(actor))return false;
    fireAlt=alt||(actor&&actor->s.number==0&&inputTime==level.time&&inputAlt);
    beamShot=rangedSeed(actor);fireContext=beamShot.valid;
    if(fireContext&&actor&&actor->s.number==0){modes02_charge=modes02_pendingCharge;modes02_pendingCharge=0;kja_heat_ja::shot(actor,beamShot.metadata&255u,modes02_charge);}else {modes02_charge=fireContext?int(kja_enemy02::charge(beamShot.metadata)):0;if(fireContext)KJA_NpcModeShot(actor);}   // NPCMODES01
    npcHandEntity=-1;
    const bool npcHandsEnabled=gi.cvar("kja_npc_dual_hands","0",0)->integer!=0;
    const bool caloHands=fireContext&&actor&&KJA_CaloOwned(actor);
    npcHandCalo=caloHands;
    if(!npcHandsEnabled)for(auto& choice:npcHands)choice={};
    if((npcHandsEnabled||caloHands)&&fireContext&&actor&&actor->s.number>0&&actor->s.number<MAX_GENTITIES&&KJA_NpcTrooper(actor)){
        npcHandEntity=actor->s.number;npcHandId=beamShot.actor;npcHandEpoch=beamShot.sourceEpoch;
        (caloHands?caloHandsByEntity[npcHandEntity]:npcHands[npcHandEntity]).take(npcHandId,npcHandEpoch,kja_blaster02::dual(beamShot.load),
            beamShot.load.right.weapon_class==KJA_W_NONE);
    }
    kja_blaster02_ja::fire_context=fireContext&&actor&&actor->s.number==0;
    kja_blaster02_ja::shot_hand=kja_blaster02_ja::fire_context?
        kja_blaster02_ja::hands.take(gear,host.host_epoch):0;
    if(fireContext)kja_blaster02_ja::frames.mark(kja_blaster02::fire,unsigned(actor->s.weapon));
    if(fireContext&&actor&&actor->s.number==0&&gi.cvar("kja_blaster13j_trace","1",0)->integer){
        static unsigned shots=0;if(++shots<=16||shots%100==0)gi.Printf("BLASTER13J JA native_fire actor=%08x rev=%u mode=%u hand=%u shots=%u\n",
            gear.player_id,gear.revision,beamShot.metadata&255u,kja_blaster02_ja::shot_hand,shots);}
    return fireContext;
}

// ---- MODES02 (Claude 2026-11-01): Power charge, per-mode cadence/heat, HEAT01 JA half -------------------------------------
static uint32_t modes02_selected(){return blasterState.profile.primary;}   // RMODE01: primary == alternate == the selected mode
namespace kja_heat_ja {
    static HANDLE handle=nullptr;static kja_heat::Shared* data=nullptr;static int openNext=0;
    static kja_heat::Cfg cfg{};static bool cfgLive=false;static kja_heat::Gun gun{};static kja_heat::Tune tune{};static uint32_t fam=0;
    static kja_heat::Status status{};static int lastTime=-1,dryAt=-100000;static uint32_t ventSeen=0;static bool ventSynced=false;
    static kja_heat::Shot last{};static bool lastValid=false;
    static kja_heat::Tune lockedTune{};
    static bool allRanged=false;static uint32_t weaponClass=KJA_W_NONE;
    static bool heat02Enabled(){
        static cvar_t* sw=gi.cvar("kja_heat02_all_ranged","1",0);static int logged=-1;
        const int on=sw->integer!=0;if(logged!=on){logged=on;gi.Printf("HEAT02 JA config all_ranged=%d wire=v1 pistol=8 rifle=6 sniper=25 power_full=35 rapid=legacy\n",on);}
        return on!=0;
    }
    static bool open(){
        if(data)return true;if(level.time<openNext)return false;openNext=level.time+1000;
        handle=OpenFileMappingA(FILE_MAP_ALL_ACCESS,FALSE,KJA_HEAT_NAME);if(!handle)return false;   // K2 creates and initialises it; never create it here
        data=static_cast<kja_heat::Shared*>(MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,sizeof(kja_heat::Shared)));
        if(!data||data->magic!=kja_heat::Magic||data->version!=kja_heat::Version||data->bytes!=sizeof(kja_heat::Shared)){
            if(data)UnmapViewOfFile(data);CloseHandle(handle);data=nullptr;handle=nullptr;return false;}
        return true;}
    static void push(uint32_t kind,gentity_t* pl,int value_ms){
        kja_heat::Event e{};e.seq=++status.event_head;e.kind=kind;e.k2_id=gear.player_id;e.fam=fam;
        vec3_t p,f;VectorCopy(pl->currentOrigin,p);p[2]+=pl->client->ps.viewheight;AngleVectors(pl->client->ps.viewangles,f,nullptr,nullptr);VectorMA(p,24.f,f,p);
        e.point[0]=p[0]/metres;e.point[1]=p[1]/metres;e.point[2]=p[2]/metres;e.heat_x100=int(gun.heat*100.f);e.value_ms=value_ms;e.entity=pl->s.number;
        status.events[(e.seq-1u)%kja_heat::EventRing]=e;}
    static uint32_t family_for(uint32_t weapon_class,uint32_t mode){
        return kja_heat02::family(weapon_class,mode,allRanged);}
    static void frame(gentity_t* pl){
        if(!pl||!pl->client||!open())return;
        kja_heat::Cfg c{};const uint64_t now=kja_cb::now(),freq=kja_cb::frequency();
        cfgLive=kja_heat::read_block(data->cfg,c)&&kja_heat::live(c,now,freq)&&(c.flags&kja_heat::F_ENABLED)!=0;if(cfgLive)cfg=c;
        const int msec=lastTime<0?0:level.time-lastTime;lastTime=level.time;
        const auto& w=gear.right.weapon_class==KJA_W_NONE?gear.left:gear.right;
        allRanged=cfgLive&&kja_heat02::enabled(cfg,heat02Enabled());weaponClass=w.weapon_class;
        fam=cfgLive&&kja_valid_loadout(&gear)?family_for(weaponClass,modes02_selected()):0u;
        if(fam){tune=kja_heat02::frame_tune(cfg,weaponClass,modes02_selected(),allRanged);
            kja_heat::step(gun,gun.locked?lockedTune:tune,KJA_BlasterChargeCoolingDelta(float(msec)));}
        else{gun.heat=0.f;gun.locked=false;gun.venting=false;gun.lock_left_ms=0.f;gun.vent_left_ms=0.f;gun.since_shot_ms=kja_heat::IdleMs;}
        if(!modes02_held)kja_heat::release(gun);
        if(!ventSynced){ventSeen=cfg.vent_presses;ventSynced=true;}
        if(fam&&cfg.vent_presses!=ventSeen){ventSeen=cfg.vent_presses;const int r=kja_heat::vent_press(gun,tune);if(r==1||r==2)push(kja_heat::EV_VENT,pl,int(gun.vent_left_ms));}
        status.frame=uint32_t(level.time);status.qpc=now;status.fam=fam;status.state=fam?kja_heat::state_of(gun):uint32_t(kja_heat::S_NONE);
        status.heat_x100=int(gun.heat*100.f);status.lockout_remaining_ms=int(gun.lock_left_ms);status.lockout_ms=fam?int(gun.locked?lockedTune.lockout:tune.lockout):0;
        status.shots_in_pull=gun.shots_in_pull;status.spread_cdeg=fam?int(kja_heat::spread_deg(tune,gun.heat,false)*100.f):0;
        status.shots_total=gun.shots;status.overheats=gun.overheats;status.dry_fires=gun.dry;status.heat_max_x100=int(gun.heat_max*100.f);
        status.locked_ms_total=uint32_t(gun.locked_ms);status.pulls=gun.pulls;status.vents=gun.vents;status.flags_seen=cfgLive?cfg.flags:0u;
        kja_heat::write_block(data->status,status);}
    static bool can_fire(){return !fam||!(cfg.flags&kja_heat::F_FIRE)||kja_heat::can_fire(gun);}
    static void dry(gentity_t* pl){if(!fam||level.time-dryAt<kja_heat::DryClickMs)return;dryAt=level.time;++gun.dry;push(kja_heat::EV_DRY,pl,0);
        G_Sound(pl,G_SoundIndex("sound/weapons/noammo.wav"));}
    static void shot(gentity_t* pl,uint32_t family,int charge){
        lastValid=false;if(!fam)return;kja_heat::Tune t=tune;
        float mul=family==kja_blaster::Power?1.f+.5f*float(charge<1?1:charge):family==kja_blaster::Sniper?1.3f:1.f;
        const bool newRapid=KJA_BlasterChargeEnabled()&&pl&&pl->s.number==0&&family==kja_blaster::Rapid;
        if(newRapid)mul*=KJA_BlasterRapidHeatMultiplier();
        if(KJA_BlasterChargeEnabled()&&pl&&pl->s.number==0&&family==kja_blaster::Power)mul*=KJA_BlasterPowerHeatMultiplier();
        t=kja_heat02::shot_tune(t,weaponClass,family,charge,allRanged,mul);
        last=kja_heat::fire(gun,t,50.f,false,cfg.player_rapid_tier,family==kja_blaster::Rapid&&!newRapid&&(cfg.flags&kja_heat::F_RAPID_HEAT)!=0,false,(cfg.flags&kja_heat::F_FIRE)!=0);
        lastValid=true;if(last.overheated){lockedTune=t;push(kja_heat::EV_OVERHEAT,pl,int(t.lockout));
            if(allRanged)gi.Printf("HEAT02 lock class=%u mode=%u charge=%d shots=%u lock_ms=%d\n",weaponClass,family,charge,gun.shots,int(t.lockout));}else if(last.warn)push(kja_heat::EV_WARN,pl,0);}
    static float interval_mul(){return lastValid&&fam?last.interval_ms/50.f:1.f;}
    static float spread(){return lastValid&&fam?last.spread_deg:0.f;}
}
int KJA_BlasterFireCharge(){return fireContext?modes02_charge:0;}
float KJA_BlasterHeatInterval(){return kja_heat_ja::interval_mul();}
float KJA_BlasterHeatSpread(){return kja_heat_ja::spread();}
void KJA_BlasterHeatFrame(gentity_t* pl){kja_heat_ja::frame(pl);}
#include "kja_fire_charge_ja_GUNPLAY01_v001.inl"
#include "kja_charge_transport_ja_GUNPLAY01_v002.inl"
bool KJA_BlasterInput(gentity_t* actor,int& buttons){
    // New policy must run AFTER INPUT02 draw/context filtering in ClientThink.
    if(KJA_BlasterChargeEnabled())return actor&&actor->s.number==0;
    if(!blasterReady()||!actor||actor->s.number!=0
        ||!kja_blaster::ranged((gear.right.weapon_class==KJA_W_NONE?gear.left:gear.right).weapon_class)){modes02_holdStart=0;modes02_held=false;return false;}
    inputTime=level.time;inputAlt=(buttons&BUTTON_ALT_ATTACK)!=0;
    if(inputAlt)buttons=(buttons&~BUTTON_ALT_ATTACK)|BUTTON_ATTACK;
    modes02_held=(buttons&BUTTON_ATTACK)!=0;
    if(modes02_selected()==kja_blaster::Power){   // MODES02: hold = charge (200 ms per level, 5 levels), release = the shot
        if(modes02_held){if(!modes02_holdStart)modes02_holdStart=level.time;buttons&=~BUTTON_ATTACK;}
        else if(modes02_holdStart){const int lvl=(level.time-modes02_holdStart)/200;modes02_holdStart=0;modes02_pendingCharge=lvl<1?1:lvl>5?5:lvl;buttons|=BUTTON_ATTACK;}
    } else modes02_holdStart=0;
    if((buttons&BUTTON_ATTACK)&&!kja_heat_ja::can_fire()){buttons&=~BUTTON_ATTACK;kja_heat_ja::dry(actor);}   // overheated: the trigger does nothing
    return true;
}
float KJA_BlastFeel01Interval(int family,float inherited){
    if(!fireContext)return inherited;
    const auto& weapon=beamShot.load.right.weapon_class==KJA_W_NONE?beamShot.load.left:beamShot.load.right;
    const auto* tune=kja_blastfeel01::mode(unsigned(family));
    return tune&&kja_blastfeel01::starter_row(weapon.base_item)?tune->interval_percent/100.f:inherited;
}
int KJA_BlasterFireFamily(){return fireContext?int(beamShot.metadata&255u):-1;} // RAPID01: the shot's mode family
void KJA_BlasterEnd(){
    // WP_Fire* assigns splash after CreateMissile. Retain the direct missile and
    // stock JA presentation, with a single contact for the K2 roll.
    for(unsigned i=0;i<droidExplosiveCount50;++i){
        auto* missile=droidExplosives50[i];
        const auto& shot=rangedShots[missile->s.number];
        if(missile->inuse&&missile->s.eType==ET_MISSILE&&shot.token==beamShot.token&&
           shot.birth==missile->s.pos.trTime&&shot.droidWeapon50==unsigned(missile->s.weapon)){
            missile->splashDamage=0;missile->splashRadius=0;
        }
        droidExplosives50[i]=nullptr;
    }
    droidExplosiveCount50=0;
    npcHandEntity=-1;fireContext=false;beamShot={};kja_blaster02_ja::fire_context=false;}
bool KJA_BhfxBlockWrist(gentity_t* source,gentity_t* defender,const vec3_t point) {
    if (!blasterReady() || !source || !defender || !defender->client ||
        KJA_MeleeCannotDeflect(defender) || !KJA_CompOpponents(source,defender)) return false;
    uint32_t id=0,generation=0;
    if (!KJA_CompIdentity(defender,id,generation)) return false;
    const kja_blaster::Skill* skill=nullptr;
    for (uint32_t i=0;i<blasterState.count;++i) {
        if (blasterState.actors[i].id==id && blasterState.actors[i].generation==generation) {
            skill=&blasterState.actors[i];
            break;
        }
    }
    if (!skill) return false;
    vec3_t toward,forward;
    VectorSubtract(source->currentOrigin,defender->currentOrigin,toward);
    if (VectorNormalize(toward)<1.f) return false;
    AngleVectors(defender->client->ps.viewangles,forward,nullptr,nullptr);
    auto& ps=defender->client->ps;
    const bool lit=ps.weapon==WP_SABER && ps.SaberActive() && !ps.saberInFlight;
    if (!lit || KJA_SaberNonBlocking(defender) ||
        !kja_blaster::deflect(*skill,blasterState.config,active,lit,false,
                            DotProduct(toward,forward),Q_irand(0,99))) return false;
    vec3_t contact;
    VectorCopy(point,contact);
    WP_SaberBlockNonRandom(defender,contact,qtrue);
    return true;
}
bool KJA_MdcPassSaber(gentity_t* missile,gentity_t* saber){
    if(!saber || !KJA_MdcGuard(saber->owner) || !blasterReady() || !missile ||
       missile->s.number<=0 || missile->s.number>=MAX_GENTITIES || missile->splashDamage || missile->splashRadius)return false;
    const int w=missile->s.weapon;
    if(w!=WP_BLASTER_PISTOL && w!=WP_BRYAR_PISTOL && w!=WP_BLASTER && w!=WP_REPEATER)return false;
    const auto& shot=rangedShots[missile->s.number];
    mdcombat01::Contact track{};track.shooter=shot.actor;
    return shot.valid && !shot.used && shot.deflectable && shot.sourceSlot>=0 && KJA_MdcVfxId(missile,track) &&
           shot.birth==missile->s.pos.trTime && shot.epoch==host.host_epoch &&
           !(shot.metadata&kja_blaster::Reflected) && rangedSourceLive(shot);
}
int KJA_BlasterSaberGate(gentity_t* missile,gentity_t* saber){
    if(saber&&KJA_MeleeCannotDeflect(saber->owner))return 0;
    if(!blasterReady()||!missile||missile->s.number<=0||missile->s.number>=MAX_GENTITIES||!saber||!saber->owner||!saber->owner->client)return -1;
    auto* d=saber->owner;uint32_t id=host.player_id,gen=0;
    if(d->s.number!=0){auto* p=lookupOwned(d);if(!p)p=lookup(d);if(!p)return -1;id=p->id;gen=p->generation;}
    if(missile->splashDamage||missile->splashRadius)return -1;
    if(missile->s.weapon!=WP_BLASTER_PISTOL&&missile->s.weapon!=WP_BRYAR_PISTOL
        &&missile->s.weapon!=WP_BLASTER&&missile->s.weapon!=WP_REPEATER)return -1;
    auto& gate=saberGates[missile->s.number];if(gate.time==level.time&&gate.defender==d->s.number)return gate.result;
    gate={level.time,d->s.number,0,false};
    const bool tank=KJA_TankProjectile(missile)&&!missile->alt_fire;
    const auto& shot=rangedShots[missile->s.number];if(!tank&&(!shot.valid||shot.used||shot.birth!=missile->s.pos.trTime||!rangedSourceLive(shot)||!shot.deflectable))return 0;
    // A held guard on a tracked incoming bolt lets the ordinary body trace request the K2 roll.
    if(KJA_MdcPassSaber(missile,saber))return 0;
    const kja_blaster::Skill* skill=nullptr;for(uint32_t i=0;i<blasterState.count;++i)
        if(blasterState.actors[i].id==id&&blasterState.actors[i].generation==gen)skill=&blasterState.actors[i];
    if(!skill)return 0;
    vec3_t toward,forward;VectorSubtract(missile->currentOrigin,d->currentOrigin,toward);VectorNormalize(toward);
    AngleVectors(d->client->ps.viewangles,forward,nullptr,nullptr);
    const bool lit=d->client->ps.weapon==WP_SABER&&d->client->ps.SaberActive()&&!d->client->ps.saberInFlight;
    gate.result=kja_blaster::deflect(*skill,blasterState.config,active,lit,KJA_SaberNonBlocking(d),DotProduct(toward,forward),Q_irand(0,99))?1:0;
    gate.reflect=gate.result&&kja_blaster::reflect(*skill,blasterState.config,Q_irand(0,99));return gate.result;
}
bool KJA_BlasterAimReflect(gentity_t* missile){return missile&&saberGates[missile->s.number].reflect;}
void KJA_BlasterReflected(gentity_t* missile,gentity_t* defender){
    if(!missile||!defender)return;auto& s=rangedShots[missile->s.number];
    if(s.valid&&!s.used&&rangedSourceLive(s)&&s.epoch==host.host_epoch){s.used=false;s.birth=missile->s.pos.trTime;
        if(defender->s.number==0){s.actor=host.player_id;s.generation=0;s.metadata=s.sourceSlot>=0?kja_enemy02::metadata(s.sourceSlot,0,false,true):kja_blaster::Tag;}
        else {auto* p=lookupOwned(defender);if(!p)p=lookup(defender);
            if(p){s.actor=p->id;s.generation=p->generation;s.metadata=s.sourceSlot>=0?kja_enemy02::metadata(s.sourceSlot,0,false,true):kja_blaster::Tag|kja_blaster::Reflected;}else s.valid=false;}}
    if(debug&&debug->integer)gi.Printf("BLASTER01 deflection defender=%08x reflected=%d shot=%u no_roll=1\n",s.actor,KJA_BlasterAimReflect(missile),s.token);
}
