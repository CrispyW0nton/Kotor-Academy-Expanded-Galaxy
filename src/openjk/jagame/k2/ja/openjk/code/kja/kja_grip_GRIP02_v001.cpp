// 2.0-only. Additive GRIP01 consumer, GRIP02 version. Only K2 can authorize displacement.
//  Changes against kja_grip_GRIP01_v002.cpp: GRIP02 mapping (Mapping2/Version2), the GRIP02 body (hover floor, yaw aim with
//  slide, Suspended), the player's yaw pose for the drag, GRIPOBS aim/floor/grab/pitch, a phase-4 (suspended) line,
//  KJA_GripKilled includes Suspended, and three read-only queries for the cast gesture.
#pragma include_alias("kja_companion_COMP01a_v001.h", "protocol/kja_companion_COMP01a_v001.h") // One layered authority
#include "kja_mapping.h"
#include "../game/g_local.h"
#include "../game/g_functions.h"
#include "../game/b_local.h"
#include "../game/wp_saber.h"
#include "kja_grip_GRIP02_v001.h"
#include "kja_grip_body_GRIP02_v001.h"
#include "kja_npc_game_ENEMY01_v002.h"
#include "kja_companion_COMP01a_v001.h"
#include "../../../../protocol/kja_grip_win_GRIP02_v001.h"
#include "../../../../protocol/kja_grip_fresh_GRIP01_v002.h"
#include "../../../../protocol/dominion_return_peer_v001.h"
#include "peer_return_gate_v001.inl"
#include "peer_ground_v001.inl"
#include "peer_body262_v001.inl"
#include "protocol/force_power_wire_PUSHDIST13P_v001.h"
#include "protocol/kja_grip_CRUSH03_v001.h"
#include "protocol/kja_grip_placement_CHOKEKILL13J_v001.h"
extern qboolean PM_InKnockDown(playerState_t*);
namespace {
using namespace kja_grip;
Mapping4 gripMap;Host host{};Peer4 echo{};kja_grip_body::State states[Slots];
bool valid=false,paused=false;uint32_t boundary=Stale,playerEffects=0;
bool dominionInterrupted=false;
kja_npc_grant dominionNpc[Slots]{};
int entities[Slots]={};uint32_t epoch=0;
struct OrdinaryWait { kja_grip::dominion_return::Episode key; bool closed=false; };
OrdinaryWait ordinaryWait[Slots];
// At most 32 samples plus one terminal sample per authorized episode; no per-frame flood.
struct Proof {uint32_t revision=0,phase=Idle,mask=0,stop=0;bool authorized=false,valid=false,touched=false;
    int time=-1;unsigned rows=0;uint32_t generation=0;};
Proof proof[Slots];
kja_rag03_wire::Mapping corpseAim;
}
//  GPL-2.0-only. Included in the existing JA Grip consumer (slot 184).
namespace {
constexpr int GripSightContents = MASK_FORCE_PUSH | CONTENTS_TERRAIN;
static_assert(!(GripSightContents & (CONTENTS_BODY | CONTENTS_PLAYERCLIP)), "Sight is a point query");

struct GripInputSample {
    kja_vec3 feet;
    uint32_t frame;
    uint64_t qpc;
    int dx, dy;
};
GripInputSample gripInput{};

bool gripGeometryActive(bool scoped, const Grant* grant, bool held,
                        uint32_t phase, uint32_t currentRevision) {
    if (!scoped) return true;
    return held && grant && grant->authorized && kja_grip_body::controlled_grip(grant) &&
           (phase == Holding || currentRevision != grant->revision);
}

bool gripBolt(gentity_t* actor, int bolt, vec3_t& point) {
    if (bolt < 0 || actor->playerModel < 0 || actor->playerModel >= actor->ghoul2.size())
        return false;
    mdxaBone_t matrix{};
    vec3_t angles = {0, actor->currentAngles[YAW], 0};
    if (!gi.G2API_GetBoltMatrix(actor->ghoul2, actor->playerModel, bolt, &matrix, angles,
                                actor->client->ps.origin, level.time, nullptr, actor->s.modelScale))
        return false;
    gi.G2API_GiveMeVectorFromMatrix(matrix, ORIGIN, point);
    return std::isfinite(point[0]) && std::isfinite(point[1]) && std::isfinite(point[2]);
}

bool sightBlocked(const trace_t& hit) {
    return hit.startsolid || hit.allsolid || hit.fraction < 1.0f;
}

struct GripRayLog {
    uint32_t epoch, owner, revision;
    uint64_t effect;
    int legacyEnt, forceEnt, flags, time, samples;
};
GripRayLog rayLogs[Slots]{};

void printGripRay(const char* ray, const vec3_t start, const vec3_t end, int mask,
                  const trace_t& hit, gentity_t* player, gentity_t* victim,
                  const kja_npc_grant& g, const Grant& grant) {
    uint32_t id = 0, gen = 0;
    const char* kind = "empty";
    const char* name = "-";
    int bodyContents = 0;
    if (hit.entityNum == ENTITYNUM_WORLD) kind = "world";
    else if (hit.entityNum >= 0 && hit.entityNum < ENTITYNUM_WORLD) {
        auto* body = &g_entities[hit.entityNum];
        kind = "linked";
        if (body->inuse) {
            name = body->classname ? body->classname : "-";
            bodyContents = body->contents;
            if (body == player) { kind = "caster"; id = host.player_id; }
            else if (body == victim) { kind = "victim"; id = g.object_id; gen = g.generation; }
            else if (KJA_CompIdentity(body, id, gen))
                kind = KJA_CompAlly(body) ? "companion" : "fighter";
            else if (body->bmodel) kind = "brush_model";
            else if (body->client) kind = "unmapped_actor";
        }
    }
    gi.Printf("GRIPLOS159 ray=%s epoch=%u target=%08x gen=%u owner=%u rev=%u effect=%016llx sim=%d "
              "space=JA_world ignore=%d mask=%x from=(%.3f,%.3f,%.3f) to=(%.3f,%.3f,%.3f) "
              "hit=%d kind=%s class=%s hit_id=%08x hit_gen=%u fraction=%.6f startsolid=%d allsolid=%d "
              "trace_contents=%x ent_contents=%x at=(%.3f,%.3f,%.3f) normal=(%.3f,%.3f,%.3f)\n",
              ray, epoch, g.object_id, g.generation, g.owner_epoch, grant.revision,
              static_cast<unsigned long long>(grant.effect_id), level.time, player->s.number, mask,
              start[0],start[1],start[2],end[0],end[1],end[2],
              hit.entityNum,kind,name,id,gen,hit.fraction,int(hit.startsolid),int(hit.allsolid),
              hit.contents,bodyContents,hit.endpos[0],hit.endpos[1],hit.endpos[2],
              hit.plane.normal[0],hit.plane.normal[1],hit.plane.normal[2]);
    // SV_ClipMoveToEntities can retain an earlier startsolid bit on another closest hit.
    // Candidates from the broad phase are reported separately from the trace's winning entity.
    if (hit.startsolid || hit.allsolid) {
        gentity_t* candidates[32];
        const int count = gi.EntitiesInBox(start,start,candidates,32);
        for (int i = 0; i < count; ++i) {
            auto* body = candidates[i];
            if (!(body->contents & mask)) continue;
            gi.Printf("GRIPLOS159 overlap_candidate ray=%s sim=%d target=%08x owner=%u ent=%d "
                      "contents=%x min=(%.2f,%.2f,%.2f) max=(%.2f,%.2f,%.2f) list_full=%d\n",
                      ray,level.time,g.object_id,g.owner_epoch,body->s.number,body->contents,
                      body->absmin[0],body->absmin[1],body->absmin[2],
                      body->absmax[0],body->absmax[1],body->absmax[2],count==32);
        }
    }
}

bool gripSight(int slot, gentity_t* player, gentity_t* victim, const kja_npc_grant& g,
               const Grant& grant, const vec3_t eye, kja_grip_body::Aim& pose) {
    vec3_t head;
    const bool handBolt = gripBolt(player, player->handLBolt, pose.hand)
                       && DistanceSquared(pose.hand,eye) < 128.f * 128.f;
    if (!handBolt) VectorCopy(eye,pose.hand);
    pose.handValid = true;
    const auto& root = victim->client->ps.origin;
    bool headBolt = gripBolt(victim, victim->headBolt, head)
                 && DistanceSquared(head,root) < 128.f * 128.f && head[2] > root[2] + 8.f;
    if (headBolt) pose.headOffset = head[2] - root[2];
    else {
        pose.headOffset = 36.f;
        VectorCopy(root,head);
        head[2] += pose.headOffset;
    }

    // A hand projected through a wall must not start the carry on its far side.
    trace_t connector{};
    bool eyeFallback = false;
    if (handBolt) {
        gi.trace(&connector,eye,nullptr,nullptr,pose.hand,player->s.number,GripSightContents,G2_NOCOLLIDE,0);
        eyeFallback = sightBlocked(connector);
    }
    vec3_t boneHand;
    VectorCopy(pose.hand,boneHand);
    if (eyeFallback) VectorCopy(eye,pose.hand);

    trace_t force{};
    gi.trace(&force,pose.hand,nullptr,nullptr,head,player->s.number,GripSightContents,G2_NOCOLLIDE,0);
    const bool blocked = sightBlocked(force);
    static cvar_t* diag = gi.cvar("kja_grip_los_diagnostics","1",CVAR_TEMP);
    if (!diag->integer) return blocked;
    trace_t old{};
    gi.trace(&old,eye,nullptr,nullptr,root,player->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    const bool oldBlocked = old.startsolid || old.allsolid ||
                            (old.fraction < 1.f && old.entityNum != victim->s.number);
    const int flags = int(oldBlocked) | int(blocked)<<1 | int(old.startsolid)<<2 |
                      int(old.allsolid)<<3 | int(eyeFallback)<<4 | int(handBolt)<<5 | int(headBolt)<<6;
    auto& log = rayLogs[slot];
    if (log.epoch != epoch || log.owner != g.owner_epoch || log.revision != grant.revision ||
        log.effect != grant.effect_id) {
        log = {};
        log.epoch = epoch; log.owner = g.owner_epoch; log.revision = grant.revision; log.effect = grant.effect_id;
    }
    const bool changed = log.legacyEnt != old.entityNum || log.forceEnt != force.entityNum || log.flags != flags;
    const bool firstBlock = blocked && (log.samples == 0 || !(log.flags & 2));
    if (firstBlock || (log.samples < 40 && (!log.samples || changed || level.time - log.time >= 250))) {
        ++log.samples; log.time = level.time; log.legacyEnt = old.entityNum; log.forceEnt = force.entityNum; log.flags = flags;
        const auto& raw = player->client->renderInfo.handLPoint;
        const auto& origin = player->client->ps.origin;
        const auto& linked = player->currentOrigin;
        gi.Printf("GRIPLOS159 pose sim=%d epoch=%u target=%08x gen=%u owner=%u rev=%u effect=%016llx "
                  "host_frame=%u host_qpc=%llu grip_qpc=%llu held=%u spell=%u caster_ent=%d victim_ent=%d "
                  "input_mouse=(%d,%d) view_deg=(%.3f,%.3f) host_feet_m=(%.4f,%.4f,%.4f) "
                  "ps_ja=(%.3f,%.3f,%.3f) linked_ja=(%.3f,%.3f,%.3f) render_hand_ja=(%.3f,%.3f,%.3f) "
                  "hand_bolt=%d head_bolt=%d eye_fallback=%d old_stop=%d force_stop=%d\n",
                  level.time,epoch,g.object_id,g.generation,g.owner_epoch,grant.revision,
                  static_cast<unsigned long long>(grant.effect_id),gripInput.frame,
                  static_cast<unsigned long long>(gripInput.qpc),static_cast<unsigned long long>(host.qpc),
                  host.f_held,grant.spell,player->s.number,victim->s.number,gripInput.dx,gripInput.dy,
                  pose.yaw,pose.pitch,gripInput.feet.x,gripInput.feet.y,gripInput.feet.z,
                  origin[0],origin[1],origin[2],linked[0],linked[1],linked[2],raw[0],raw[1],raw[2],
                  handBolt,headBolt,eyeFallback,oldBlocked,blocked);
        printGripRay("legacy_eye_root",eye,root,MASK_PLAYERSOLID,old,player,victim,g,grant);
        printGripRay("force_hand_head",pose.hand,head,GripSightContents,force,player,victim,g,grant);
        if (handBolt) printGripRay("eye_hand",eye,boneHand,GripSightContents,connector,player,victim,g,grant);
    }
    return blocked;
}
} // namespace

bool KJA_DominionCasterInterrupted(gentity_t* ent,uint32_t caster);
namespace {
namespace authority = kja_grip::dominion_sample;
authority::Sample dominionSample;
Host gripSample{};
kja_npc_k2 npcSample{};
authority::Window dominionWindow[Slots];
uint64_t sampleTime=0,sampleHz=0;

// Retain transition totals even when multiple updates at the same sim time are coalesced.
struct SampleLog {
    uint64_t next=0;
    unsigned last=0,transitions=0,reported=0;
    bool record(unsigned value) {
        if(value!=last){last=value;++transitions;}
        if(reported==transitions||sampleTime<next)return false;
        next=sampleTime+sampleHz/10;
        reported=transitions;
        return true;
    }
};
SampleLog frameLog,slotLogs[Slots];
unsigned issueSamples[authority::IssueCount]{};

uint32_t gripInputStop(const kja_k2_block& input) {
    if(input.flags&KJA_K2_GUI_OPEN)return Menu;
    if(!(input.flags&KJA_K2_FOREGROUND))return Focus;
    if(!(input.flags&KJA_K2_PASSTHROUGH)||input.player_owner!=KJA_OWNER_JA)return LiveOff;
    return None;
}

void logGripSample(const kja_k2_block& input,const kja_npc_k2& npc,const KJA_GripNpcSample& source) {
    bool watching=frameLog.reported!=frameLog.transitions;
    for(const auto& s:states)watching|=s.controlled&&s.hold.phase==Holding;
    if(!watching)return;
    for(unsigned i=0;i<authority::IssueCount;++i)
        if(dominionSample.issues&(1u<<i))++issueSamples[i];
    if(!frameLog.record(dominionSample.issues|(dominionSample.stop<<16)))return;
    gi.Printf("DOMINIONSTALE259 sample sim=%d qpc=%llu hz=%llu input_qpc=%llu npc_qpc=%llu grip_qpc=%llu f_qpc=%llu "
        "npc_frame=%u host=%u combat=%u player=%08x controlled=%08x usable=%d issues=%03x stop=%s transitions=%u "
        "counts_map_copy_host_f_npcCopy_npc_input_combat_world_owner_stop=%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",
        level.time,static_cast<unsigned long long>(sampleTime),static_cast<unsigned long long>(sampleHz),
        static_cast<unsigned long long>(input.qpc),static_cast<unsigned long long>(npc.qpc),
        static_cast<unsigned long long>(gripSample.qpc),static_cast<unsigned long long>(gripSample.f_qpc),
        npc.k2_frame,npc.host_epoch,source.combatEpoch,npc.player_id,source.controlledPlayer,int(source.usable),
        dominionSample.issues,reason_name(dominionSample.stop),frameLog.transitions,
        issueSamples[0],issueSamples[1],issueSamples[2],issueSamples[3],issueSamples[4],issueSamples[5],
        issueSamples[6],issueSamples[7],issueSamples[8],issueSamples[9],issueSamples[10]);
}

bool sameNpcActor(const kja_npc_grant& a,const kja_npc_grant& b) {
    return a.object_id==b.object_id&&a.generation==b.generation&&a.owner_epoch==b.owner_epoch;
}
}

namespace {
namespace fresh = kja_dominion_return_fresh262;

void traceReturn(int i,const char* event,const char* why,const recovery::Episode& e) {
    const auto& s=states[i];
    const auto& published=gripSample.grants[i];
    gi.Printf("DOMINIONFRESH262 peer state=%s reason=%s slot=%d host=%u caster=%08x area=%08x target=%08x "
              "gen=%u owner=%u rev=%u effect=%016llx original_edge=%08x word=%08x grip_qpc=%llu "
              "qpc=%llu wait_qpc=%llu original_ms=%llu sim=%d phase=%s\n",event,why,i,e.epoch,e.player,e.area,e.id,
              e.generation,e.owner,e.revision,static_cast<unsigned long long>(e.effect),e.press,
              published.values.reserved[2],static_cast<unsigned long long>(gripSample.qpc),
              static_cast<unsigned long long>(sampleTime),static_cast<unsigned long long>(e.fresh.began),
              static_cast<unsigned long long>(s.hold.started),level.time,phase_name(s.hold.phase));
}

void endReturn(int i,const char* why) {
    auto& e=dominionReturn[i];
    if(e.waiting)traceReturn(i,"dropped",why,e);
    e={};
}

void endReturns(const char* why) {
    for(unsigned i=0;i<kja_grip::Slots;++i)endReturn(int(i),why);
}
}

void KJA_GripFrame(const kja_k2_block& input,const kja_npc_k2& npc,KJA_GripNpcSample source){
    gripInput = {input.player_feet_k2, input.frame, input.qpc, input.mouse_dx_total, input.mouse_dy_total};
    gripSample={};
    const bool mapped=gripMap.open(false);
    const bool copied=mapped&&kja_npc::read(gripMap.data->k2,gripSample);
    sampleTime=kja_npc::now(); // The clock must follow the seqlock copy.
    sampleHz=kja_npc::frequency();
    npcSample=npc;
    const auto inputStop=gripInputStop(input);
    dominionSample=authority::classify(host,gripSample,mapped,copied,npc,
        {source.usable,source.copied,source.combatEpoch,source.controlledPlayer},
        input.qpc,inputStop,sampleTime,sampleHz);
    logGripSample(input,npc,source);

    // Retain the ordinary GRIP02 validity rule for other rows.
    valid=copied&&source.usable&&authority::world_match(gripSample,npc)
        &&kja_npc::fresh(gripSample.qpc,sampleTime,sampleHz)&&kja_npc::fresh(gripSample.f_qpc,sampleTime,sampleHz);
    if(valid){
        host=gripSample;
        if(epoch!=host.host_epoch){
            for(auto& s:states)s={};
            for(auto& p:proof)p={};
            for(auto& w:dominionWindow)w={};
            endReturns("scene_changed");
            echo={};epoch=host.host_epoch;dominionInterrupted=false;
        }
        for(unsigned i=0;i<Slots;++i)dominionNpc[i]=npc.grants[i];
    }
    if(dominionSample.stop)endReturns(reason_name(dominionSample.stop));
    if((valid&&!host.f_held)||dominionSample.stop==FUp)dominionInterrupted=false;
    boundary=valid?host.stop_reason:uint32_t(Stale);
    playerEffects=npc.player.effects;
    paused=(input.flags&KJA_K2_GUI_OPEN)!=0||boundary==Pause||boundary==Menu;
    if(!boundary&&!(input.flags&KJA_K2_FOREGROUND))boundary=Focus;
    if(!boundary&&paused)boundary=Menu;
    if(!boundary&&inputStop==LiveOff)boundary=LiveOff;
    echo.host_epoch=npc.host_epoch;echo.qpc=sampleTime;
}

namespace {
uint32_t dominionTargetStop(const kja_npc_grant& g,const kja_npc_grant& current,
                           uint32_t slot,const kja_grip_body::State& s) {
    if(dominionSample.npcCurrent){
        if(!sameNpcActor(g,current)||current.state!=KJA_NPC_OWNED)return SlotRelease;
        if(current.hp<=0)return Death;
        const bool acceptedGround=s.groundTaken&&s.hold.phase==Holding&&
            kja_grip_body::ground_lift(&host.grants[slot])&&key(host.grants[slot],g,slot)&&
            host.grants[slot].revision==s.hold.revision&&host.grants[slot].effect_id==s.effectId;
        if((current.effects&KJA_NPC_E_KNOCKDOWN)&&!acceptedGround)return PlayerHeld;
    }
    if(dominionSample.gripCurrent){
        const auto& a=gripSample.grants[slot];
        if(!key(a,g,slot))return EffectGone;
        if(a.release_reason)return a.release_reason;
        if(!authority::native_grant(a)||!kja_grip_body::controlled_grip(&a)||
           !same_dominion_hold(a,gripSample.player_id,true,true,s.hold.revision,s.effectId))return EffectGone;
    }
    return None;
}

bool frozenDominion() {
    if(dominionSample.stop||dominionInterrupted)return false;
    for(unsigned i=0;i<Slots;++i){
        const auto& w=dominionWindow[i];
        const auto& s=states[i];
        if(w.frozen&&s.massGrip&&s.hold.phase==Holding&&sampleTime>=w.stamp&&
           sampleTime-w.stamp<sampleHz*authority::WallLimitMs/1000&&
           level.time>=w.sim&&int64_t(level.time)-w.sim<authority::SimLimitMs)return true;
    }
    return false;
}

void logDominionPose(unsigned i,const kja_npc_grant& g,const kja_grip_body::State& s,
                     authority::Pose pose,uint32_t stop,uint64_t now) {
    const unsigned state=static_cast<unsigned>(pose);
    auto& log=slotLogs[i];
    if(!log.record(state|(stop<<8)))return;
    gi.Printf("DOMINIONSTALE259 pose slot=%u id=%08x gen=%u owner=%u rev=%u effect=%016llx sim=%d qpc=%llu "
              "proof_qpc=%llu proof_sim=%d state=%u stop=%s issues=%03x transitions=%u\n",
        i,g.object_id,g.generation,g.owner_epoch,s.hold.revision,static_cast<unsigned long long>(s.effectId),
        level.time,static_cast<unsigned long long>(now),static_cast<unsigned long long>(dominionWindow[i].stamp),
        dominionWindow[i].sim,state,reason_name(stop),dominionSample.issues,log.transitions);
}
}

void KJA_InterruptDominionGrip(){
    if(!dominionSample.stop&&host.f_held){
        dominionInterrupted=true;
        endReturns("caster_interrupted");
    }
}
bool KJA_DominionGripInterrupted(){return dominionInterrupted;}
bool KJA_DominionGripCaster(uint32_t caster){
    return ((valid&&!boundary&&!dominionSample.stop)||frozenDominion())&&host.player_id==caster;
}
// Publish even after an NPC slot has been released. A disabled cvar publishes no live aim.
void KJA_GripCorpseAim(const kja_npc_k2& npc,uint32_t session,bool enabled){
    if(!enabled||!valid||boundary||!session)return;
    auto* player=&g_entities[0];
    if(!player->client||player->health<=0)return;
    const auto& ps=player->client->ps;
    vec3_t eye,hand;
    VectorCopy(ps.origin,eye);
    eye[2]+=ps.viewheight;
    VectorCopy(player->client->renderInfo.handLPoint,hand);
    if(!std::isfinite(hand[0])||!std::isfinite(hand[1])||!std::isfinite(hand[2])||
       DistanceSquared(hand,eye)>=128.f*128.f)VectorCopy(eye,hand);
    kja_rag03_wire::Aim sample{};
    sample.session=session;
    sample.host=npc.host_epoch;
    sample.area=npc.area_id;
    sample.player=npc.player_id;
    sample.qpc=kja_npc::now();
    sample.flags=(PM_InKnockDown(&player->client->ps)||(npc.player.effects&KJA_NPC_E_KNOCKDOWN))
        ?kja_rag03_wire::Knocked:0u;
    static cvar_t* impact=gi.cvar("kja_ragdoll03_impact","0",0);
    if(impact->integer==1)sample.flags|=kja_rag03_wire::Impact;
    VectorCopy(hand,sample.hand);
    VectorCopy(ps.origin,sample.origin);
    sample.yaw=ps.viewangles[YAW];
    sample.pitch=ps.viewangles[PITCH];
    if(corpseAim.open(true))kja_npc::write(corpseAim.data->aim,sample);
}
bool KJA_GripBody(int i,gentity_t* ent,const kja_npc_grant& g,kja_stun_body::State& reaction){
    if(i<0||i>=int(Slots))return false;
    if(!ent||!ent->client){endReturn(i,"entity_missing");return false;}
    auto& s=states[i];entities[i]=ent->s.number;
    if(s.epoch&&(s.id!=g.object_id||s.epoch!=g.owner_epoch||proof[i].generation!=g.generation)){
        if(s.controlled)gi.Printf("GRIPCTRL121 lost epoch=%u target=%08x gen=%u owner=%u rev=%u effect=%016llx sim=%d reason=identity\n",
            epoch,s.id,proof[i].generation,s.epoch,s.hold.revision,static_cast<unsigned long long>(s.effectId),level.time);
        endReturn(i,"actor_identity_changed");
        s={};proof[i]={};dominionWindow[i]={};groundWait[i]={};body262::waits[i]={};body262::traces[i]={};ordinaryWait[i]={};slotLogs[i]={};
    }
    auto& episode=dominionReturn[i];
    const auto& last=host.grants[i];
    const bool exact_slot=key(last,g,uint32_t(i));
    const Grant* a=valid&&exact_slot?&last:nullptr;
    const bool wasControlled=s.controlled;
    const bool heldControlled=wasControlled&&s.hold.phase==Holding;
    const bool controlGrant=kja_grip_body::controlled_grip(a);
    uint32_t stop=boundary;
    bool canFreeze=false;
    const bool localDown=PM_InKnockDown(&ent->client->ps)!=0;
    const bool newGround=!heldControlled&&kja_grip_body::ground_lift(a)&&a->revision!=s.hold.revision;
    auto& pushWait=body262::waits[i];
    const bool newOrdinary=!newGround&&controlGrant&&a->spell==32&&a->status==7&&
        a->values.mode==HoldMove&&a->revision!=s.hold.revision&&authority::native_grant(*a);
    const auto push=newOrdinary&&a->effects_revision==g.effects_revision&&a->caster==host.player_id
        ?KJA_DominionPushBody(i,ent,g):body262::PushProof{};
    const bool handoff=push.state==body262::PushBody::settled&&localDown;
    const bool awaitPush=push.state==body262::PushBody::landing;
    const char* acquisition=nullptr;
    bool localPushTakeover=false;
    if(heldControlled||controlGrant){
        stop=dominionSample.stop;
        if(heldControlled&&!stop)stop=dominionTargetStop(g,npcSample.grants[i],uint32_t(i),s);
        if(heldControlled&&!stop&&dominionSample.gripCurrent&&
           gripSample.grants[i].values.reserved[2]==kja_dominion_return::Broken)stop=FUp;
        canFreeze=heldControlled&&same_dominion_hold(last,host.player_id,exact_slot,true,s.hold.revision,s.effectId);
        if(!dominionSample.moving()){
            a=canFreeze?&last:nullptr;
            if(!stop&&!canFreeze)stop=Stale;
        }else if(!stop&&(!a||!authority::native_grant(*a)||!sameNpcActor(g,npcSample.grants[i])))stop=EffectGone;
        if(g.state!=KJA_NPC_OWNED)stop=SlotRelease;
        if(ent->health<=0)stop=Death;
        if(!stop&&!newGround&&!newOrdinary&&(localDown||push.state==body262::PushBody::busy)){
            stop=PlayerHeld;
            acquisition=push.state==body262::PushBody::busy?"push_owner_busy":"target_local_knockdown";
        }
    }
    const bool wasWaiting=episode.waiting;
    auto originalEdge=fresh::Edge::absent;
    if(episode.press){
        const auto targetStop=dominionTargetStop(g,npcSample.grants[i],uint32_t(i),s);
        const auto& published=gripSample.grants[i];
        const char* contradicted=dominionSample.stop?reason_name(dominionSample.stop):
            targetStop?reason_name(targetStop):nullptr;
        if(!contradicted&&dominionSample.gripCurrent){
            originalEdge=fresh::classify(episode.press,published.values.reserved[2],published.values.reserved[0]);
            if(!episode.sameGrant(gripSample,published,g,ent->s.number))contradicted="grant_identity_changed";
            else if(originalEdge==fresh::Edge::broken)contradicted="original_press_broken";
            else if(originalEdge==fresh::Edge::changed)contradicted="original_press_changed";
            else if(originalEdge==fresh::Edge::absent)contradicted="original_press_unproven";
        }
        if(contradicted)endReturn(i,contradicted);
    }
    if(controlGrant&&dominionSample.gripCurrent&&
       gripSample.grants[i].values.reserved[2]==kja_dominion_return::Broken&&!stop)stop=FUp;
    // Separate seqlocks may be observed out of order. Never start against a different effect revision.
    if(a&&a->authorized&&a->revision!=s.hold.revision&&a->effects_revision!=g.effects_revision){
        if(controlGrant&&!stop)acquisition="effect_revision_skew";
        a=nullptr;
    }
    if(kja_companion::ally(g)||(a&&a->caster!=host.player_id))stop=Invalid;
    const bool returnCandidate=episode.waiting&&s.hold.reason==Stale&&
        (s.hold.phase==Falling||s.hold.phase==Landed)&&dominionSample.moving()&&
        episode.newlyPublished(gripSample,dominionSample.stamp)&&host.f_held&&a&&
        episode.sameGrant(host,*a,g,ent->s.number)&&!paused;
    bool localReturnStop=wasWaiting&&(g.hp<=0||ent->health<=0||g.state!=KJA_NPC_OWNED||
        PM_InKnockDown(&ent->client->ps)||kja_companion::ally(g));
    static cvar_t* mode=gi.cvar("kja_grip_throw_mode","1",CVAR_ARCHIVE);
    static cvar_t* dead=gi.cvar("kja_grip_held_dead","1",CVAR_ARCHIVE);
    const bool scoped=kja_grip_body::controlled_grip(a)||s.controlled;
    const bool deadHold=!scoped&&mode->integer!=0&&dead->integer&&a&&a->authorized&&a->spell!=32&&s.touched
        &&(s.heldDead||(s.hold.phase==Holding&&host.f_held)||a->values.reserved[2]==HeldDeadFlag);
    Grant deathGrant{};
    // HP and grip use separate seqlocks. A current keyed HP-zero observation cannot drop the body for one skewed frame.
    if(g.hp<=0&&deadHold){deathGrant=*a;deathGrant.values.reserved[2]=HeldDeadFlag;a=&deathGrant;}
    if(g.hp<=0&&!deadHold)stop=Death;
    static cvar_t* deathPosition=gi.cvar("kja_choke_death_position","1",CVAR_ARCHIVE);
    static bool deathPositionLogged=false;
    if(!deathPositionLogged){gi.Printf("CHOKEKILL13J JA enabled=%d mapping=v4 native_death=unchanged\n",deathPosition->integer);deathPositionLogged=true;}
    if(!scoped&&deathPosition->integer&&g.hp<=0&&valid&&!boundary&&a&&s.touched&&s.jka)
        kja_grip_body::death_pose(s,ent,level.time);
    else if(g.state!=KJA_NPC_OWNED&&g.state!=KJA_NPC_HOLD)stop=SlotRelease;
    auto* pl=&g_entities[0];vec3_t aim{};kja_grip_body::Aim yaw;
    if(!stop&&((a&&a->spell==32&&a->authorized)||s.massGrip)){
        if(KJA_DominionCasterInterrupted(pl,host.player_id))KJA_InterruptDominionGrip();
        if(dominionInterrupted)stop=PlayerHeld;
    }
    if(!pl->client||pl->health<=0)stop=PlayerHeld;
    if(wasWaiting&&(dominionInterrupted||!pl->client||pl->health<=0||
       (pl->client&&PM_InKnockDown(&pl->client->ps))))localReturnStop=true;
    if(pl->client&&pl->health>0){
        const bool checkHostEffects=!(heldControlled||controlGrant)||dominionSample.npcCurrent;
        if((checkHostEffects&&(kja_stun::held(playerEffects)||(playerEffects&KJA_NPC_E_KNOCKDOWN)))||
           PM_InKnockDown(&pl->client->ps))stop=PlayerHeld;
        const auto& v=a?a->values:s.values;vec3_t eye,forward;
        VectorCopy(pl->client->ps.origin,eye);eye[2]+=pl->client->ps.viewheight;
        AngleVectors(pl->client->ps.viewangles,forward,nullptr,nullptr);
        const float distance=v.reserved[1]==0x314a4647u&&s.hold.phase==Holding?s.grab:v.follow_distance_units;
        VectorMA(eye,distance,forward,aim);
        // The player's yaw pose for YawAim (view pitch is logged, never used for the drag).
        VectorCopy(pl->client->ps.origin,yaw.player);yaw.yaw=pl->client->ps.viewangles[YAW];
        yaw.pitch=pl->client->ps.viewangles[PITCH];
        yaw.valid=std::isfinite(yaw.yaw)&&std::isfinite(yaw.pitch);
        if(!yaw.valid)stop=Invalid;
        VectorCopy(pl->client->renderInfo.handLPoint,yaw.hand);
        yaw.handValid=std::isfinite(yaw.hand[0])&&std::isfinite(yaw.hand[1])&&std::isfinite(yaw.hand[2])
            &&DistanceSquared(yaw.hand,eye)<128.f*128.f;
        if(!yaw.handValid){VectorCopy(eye,yaw.hand);yaw.handValid=true;}
        const float head=ent->client->renderInfo.headPoint[2]-ent->client->ps.origin[2];
        yaw.headOffset=std::isfinite(head)&&head>8.f&&head<128.f?head:36.f;
        const bool geometryActive = returnCandidate||(!awaitPush&&gripGeometryActive(scoped, a, host.f_held != 0, s.hold.phase, s.hold.revision));
        if(!stop&&geometryActive&&DistanceSquared(pl->client->ps.origin,ent->client->ps.origin)>v.range_units*v.range_units)stop=Range;
        if (!stop && geometryActive && (v.require_los||returnCandidate) && scoped) {
            if (gripSight(i, pl, ent, g, *a, eye, yaw)) stop = LOS;
        } else if (!stop && !scoped && v.require_los) {trace_t tr;
            gi.trace(&tr,eye,vec3_origin,vec3_origin,ent->client->ps.origin,pl->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
            if(tr.startsolid||tr.allsolid||(tr.fraction<1.f&&tr.entityNum!=ent->s.number))stop=LOS;
        }
    }
    if(!stop&&returnCandidate&&!returnRootClear(ent))stop=LOS;
    if(pushWait.began&&((stop&&stop!=Stale)||(a&&a->revision==s.hold.revision)))pushWait={};
    if(!stop&&a&&newOrdinary&&(handoff||awaitPush||pushWait.began)){
        const auto now=kja_npc::now(), hz=kja_npc::frequency();
        if(paused)stop=Pause;
        else if(!host.f_held||a->values.reserved[2]==kja_dominion_return::Broken)stop=FUp;
        else if(pushWait.began&&(!pushWait.key.matches(host,*a,g,ent->s.number)||pushWait.push!=push.effect)){
            stop=Invalid;acquisition="push_wait_identity_changed";
        }else if(pushWait.began&&!kja_dominion_ground::wait_open(pushWait.began,now,hz)){
            stop=PlayerHeld;acquisition="push_wait_expired";
        }else if(awaitPush){
            if(!pushWait.began){
                pushWait.key.bind(host,*a,g,ent->s.number);
                if(pushWait.key.press){pushWait.began=now;pushWait.push=push.effect;}
            }
            if(pushWait.began){acquisition="await_push_landing";a=nullptr;}
            else{stop=PlayerHeld;acquisition="push_wait_no_press";}
        }else{
            localPushTakeover=handoff;
        }
        if(a)pushWait={};
    }
    // A local refusal can leave the original native grant pending without
    // running its body step. An explicit stop closes that acquisition even
    // when another publication feature is temporarily unavailable.
    auto& retry=ordinaryWait[i];
    const auto& published=gripSample.grants[i];
    auto press=fresh::Edge::same;
    if(retry.key.press){
        if(a&&a->revision!=retry.key.revision)retry={};
        else{
            if(stop&&stop!=Stale&&stop!=Range&&stop!=LOS)retry.closed=true;
            if(dominionSample.gripCurrent){
                press=fresh::classify(retry.key.press,published.values.reserved[2],published.values.reserved[0]);
                if(!retry.key.sameGrant(gripSample,published,g,ent->s.number)||
                   (press!=fresh::Edge::same&&press!=fresh::Edge::pending))retry.closed=true;
            }
            if(a&&retry.closed){
                if(!stop||stop==Range||stop==LOS)stop=Invalid;
                acquisition="pending_ordinary_closed";
            }
        }
    }
    if(newOrdinary&&a&&(!stop||stop==Range||stop==LOS)){
        const char* waitReason=nullptr;
        if(kja_stun::reaction(g.effects)==kja_stun::FrozenIdle||
           (g.effects&(KJA_NPC_E_KNOCKDOWN|KJA_NPC_E_FEARED|KJA_NPC_E_CRUSHED_PLAYERFX01|kja_forcepwr13_wire::Whirl))){
            stop=PlayerHeld;
            acquisition="target_local_knockdown"; // Preserve the existing hard native refusal.
        }else if(stop){
            waitReason=reason_name(stop);
        }else if(push.state==body262::PushBody::busy){
            waitReason="push_owner_busy";
        }else if(!handoff&&(localDown||reaction.knockdown.phase)){
            waitReason="await_local_getup";
        }else if(KJA_DominionGroundOwner(i,ent,g)!=kja_dominion_ground::Body::clear){
            waitReason="await_movement_owner";
        }else if(const char* block=body262::liftBlock(ent,a->values.lift_units)){
            waitReason=block;
        }else if(press==fresh::Edge::pending){
            waitReason="await_original_press";
        }
        if(waitReason){
            if(!retry.key.press)retry.key.bind(host,*a,g,ent->s.number);
            if(retry.key.press){acquisition=waitReason;a=nullptr;}
            else{stop=PlayerHeld;acquisition="pending_ordinary_no_press";}
        }else if(!stop){
            retry={};
        }
        if(stop&&stop!=Range&&stop!=LOS&&retry.key.press)retry.closed=true;
    }
    if(!a&&localPushTakeover)localPushTakeover=false;

    auto& pending=groundWait[i];
    if(pending.began&&a&&a->revision!=pending.key.revision)pending={};
    if(a&&kja_grip_body::ground_lift(a)&&a->revision!=s.hold.revision){
        const auto now=kja_npc::now(), frequency=kja_npc::frequency();
        if(!stop&&paused)stop=Pause;
        const bool fit=!stop&&groundLiftClear(ent,a->values.lift_units);
        const auto owner=fit?KJA_DominionGroundOwner(i,ent,g):kja_dominion_ground::Body::protected_owner;
        if(!stop&&a->values.reserved[2]==kja_dominion_return::Broken)stop=FUp;
        if(!stop&&!fit)stop=LOS;
        if(!stop&&owner==kja_dominion_ground::Body::protected_owner)stop=Invalid;
        if(!stop&&owner==kja_dominion_ground::Body::landing&&!pending.began){
            pending.key.bind(host,*a,g,ent->s.number);
            if(pending.key.press){pending.began=now;groundTrace("await_landing",host,*a,g,ent->s.number);}
        }
        if(!stop&&pending.began&&(!pending.key.matches(host,*a,g,ent->s.number)||
           !kja_dominion_ground::wait_open(pending.began,now,frequency)))stop=PlayerHeld;
        if(!stop&&owner==kja_dominion_ground::Body::landing){
            if(pending.began)a=nullptr; // Leave the same revision unconsumed while the old transport settles.
            else stop=PlayerHeld;
        }
        if(a){
            if(stop)groundTrace(reason_name(stop),host,*a,g,ent->s.number);
            pending={};
        }
    }
    const auto& offered=dominionSample.gripCurrent?gripSample.grants[i]:last;
    const bool offeredDominion=offered.spell==32&&offered.revision&&offered.effect_id;
    const bool reportAcquisition=!heldControlled&&!s.touched&&(offeredDominion||
        (host.f_held&&(g.effects&(KJA_NPC_E_KNOCKDOWN|KJA_NPC_E_CHOKED_STUN01))));
    if(reportAcquisition&&!acquisition){
        if(offeredDominion){
            if(offered.revision==s.hold.revision)acquisition="revision_consumed";
            else if(stop&&stop!=Stale)acquisition=reason_name(stop);
            else if(!key(offered,g,uint32_t(i)))acquisition="grant_slot_identity";
            else if(!offered.authorized)acquisition="grant_revoked";
            else if(!kja_grip_body::controlled_grip(&offered)||offered.values.mode!=HoldMove)
                acquisition="grant_form_disabled";
            else if(!dominionSample.moving()||!a)acquisition="sample_unavailable";
        }else{
            acquisition=(g.effects&KJA_NPC_E_KNOCKDOWN)?"await_host_while_knocked":"await_host_grant";
        }
    }
    const auto* observed=offeredDominion?&offered:nullptr;
    if(reportAcquisition&&acquisition)
        body262::trace(i,host,observed,g,ent,acquisition,dominionSample.issues,s.hold.revision,localDown,push.effect);
    static cvar_t* airChoke=gi.cvar("kja_choke_air_anim","1",CVAR_ARCHIVE);
    static cvar_t* throwChoke=gi.cvar("kja_choke_throw","1",CVAR_ARCHIVE);
    static bool crush02Logged=false;
    if(!crush02Logged){gi.Printf("CRUSH02 JA air_anim=%d throw=%d knockdown=native_effect\n",airChoke->integer,throwChoke->integer);crush02Logged=true;}
    int anim=s.anim;
    if(a&&a->authorized&&a->revision!=s.hold.revision){
        anim=BOTH_CHOKE1;
        if(airChoke->integer&&a->values.mode==HoldMove){
            const int want=ent->client->ps.weapon==WP_NONE?BOTH_CHOKE1:BOTH_CHOKE3;
            if(PM_HasAnimation(ent,want))anim=want;
        }
        if(a->values.mode==LiftMoveCrush){
            if(memchr(a->values.crush_anim,0,sizeof(a->values.crush_anim)))anim=GetIDForString(animTable,a->values.crush_anim);
            else anim=-1;
            if(anim<0||anim>=MAX_ANIMATIONS){gi.Printf("GRIP01 crush slot=%d reason=missing_animation fallback=kill\n",i);anim=BOTH_CHOKE1;}
        }
    }
    const int preLegs=ent->client->ps.legsAnim,preTorso=ent->client->ps.torsoAnim;
    const uint32_t before=s.hold.phase,rev=s.hold.revision;const uint64_t now=kja_npc::now(),freq=kja_npc::frequency();
    const uint64_t nowMs=freq?now*1000/freq:0;
    // Host grants only this stamped native Dominion effect. Do not classify status 10 globally.
    uint32_t gripEffects=g.effects;
    if(a&&a->authorized&&a->spell==32&&(a->status==7||a->status==10))gripEffects|=KJA_NPC_E_HELPLESS;
    const bool controlled=kja_grip_body::controlled_grip(a);
    if(controlled&&a->authorized)
        gripEffects|=KJA_NPC_E_HELPLESS; // Presentation of the stamped host grant during effect-mask skew.
    const uint64_t current=dominionSample.moving()&&
        kja_npc::fresh(dominionSample.stamp,now,freq)?dominionSample.stamp:0;
    auto& continuity=dominionWindow[i];
    auto pose=authority::Pose::Fresh;
    bool freezeDominion=false, timedOut=false, resumed=false;
    if(heldControlled){
        const bool wasFrozen=continuity.frozen;
        const bool expired=recovery::cap_reached(s.hold,s.values,nowMs);
        if(!stop&&expired)stop=Cap;
        pose=stop?authority::Pose::End:continuity.observe(current,canFreeze,now,freq,level.time);
        if(pose==authority::Pose::End){
            if(!stop){
                timedOut=episode.press&&canFreeze&&
                    recovery::opaque_timeout(continuity,current,now,freq,level.time);
                stop=Stale;
            }
            continuity.frozen=false;
        }else if(current&&episode.press){
            episode.gripQpc=gripSample.qpc;
        }
        freezeDominion=pose==authority::Pose::Frozen;
        if(pose==authority::Pose::Recover||(pose==authority::Pose::End&&(wasFrozen||!current||timedOut)))
            s.lastTime=level.time;
        if(stop&&!timedOut)episode={};
    }else if(episode.waiting){
        if(recovery::cap_reached(s.hold,s.values,nowMs))endReturn(i,"hold_cap");
        else if(level.time<s.lastTime)endReturn(i,"simulation_rewound");
        else if(localReturnStop)endReturn(i,stop&&stop!=Stale?reason_name(stop):"local_actor_stop");
        else if(episode.fresh.expired(now,freq))endReturn(i,"fresh_proof_timeout");
        else if(episode.newlyPublished(gripSample,current)){
            if(stop)endReturn(i,reason_name(stop));
            else if(!returnCandidate)endReturn(i,"return_ineligible");
            else if(a->effects_revision!=g.effects_revision||g.effects_revision!=npcSample.grants[i].effects_revision)
                endReturn(i,"actor_effect_revision_changed");
            else if(originalEdge==fresh::Edge::pending){
                if(episode.fresh.defer(now,gripSample.qpc))traceReturn(i,"deferred","original_press_pending",episode);
            }else if(originalEdge==fresh::Edge::same){
                resumeDominion(s,ent,yaw,level.time);
                continuity={current,level.time,false};
                episode.gripQpc=gripSample.qpc;
                episode.waiting=false;
                traceReturn(i,"resumed","original_press_qualified",episode);
                episode.fresh={};
                resumed=true;
            }else endReturn(i,"original_press_unproven");
        }
    }
    if(!heldControlled&&controlGrant&&!stop&&!current){
        a=nullptr;stop=Stale; // A hole cannot start a hold or consume a pending revision.
    }
    const bool hold_input=(valid||freezeDominion)&&host.f_held!=0;
    const bool gravityFresh=dominionSample.placement(Falling,false,now,freq);
    const bool freeze=(episode.waiting&&episode.fresh.began)||(freezeDominion&&!stop)||(wasControlled&&!gravityFresh)||
        (paused&&!((controlled||s.controlled)&&boundary));
    const bool moving=kja_grip_body::step(s,ent,a,gripEffects,(uint64_t(g.owner_epoch)<<32)|g.effects_revision,
        hold_input,stop,freeze,aim,nowMs,level.time,reaction,anim,&yaw,throwChoke->integer!=0,
        mode->integer!=0,dead->integer!=0,localPushTakeover);
    if(reportAcquisition&&!acquisition){
        const char* result=s.hold.phase==Holding?(localPushTakeover?"accepted_push_handoff":"accepted"):
            !hold_input?"f_not_held":s.hold.phase==Falling||s.hold.phase==Suspended?"grip_body_busy":"body_no_start";
        body262::trace(i,host,observed,g,ent,result,dominionSample.issues,rev,localDown,push.effect);
    }
    if(timedOut&&s.hold.phase==Falling&&s.hold.reason==Stale){
        episode.waiting=true;
        traceReturn(i,"waiting","stale_host",episode);
    }
    if(heldControlled)logDominionPose(unsigned(i),g,s,pose,stop,now);
    if(timedOut||resumed)
        gi.Printf("DOMINIONRETURN260 state=%s slot=%d host=%u target=%08x gen=%u owner=%u rev=%u "
                  "effect=%016llx edge=%08x original_ms=%llu now_ms=%llu grip_qpc=%llu sim=%d stop=%s\n",
            resumed?"resumed":episode.waiting?"waiting":"dropped",i,host.host_epoch,g.object_id,g.generation,
            g.owner_epoch,rev,static_cast<unsigned long long>(s.effectId),episode.press,
            static_cast<unsigned long long>(s.hold.started),static_cast<unsigned long long>(nowMs),
            static_cast<unsigned long long>(gripSample.qpc),level.time,
            reason_name(dominionSample.stop?dominionSample.stop:stop));
    if(!heldControlled&&s.controlled&&s.hold.phase==Holding&&s.hold.revision!=rev){
        continuity={current,level.time,false};
        episode={};
        episode.bind(host,*a,g,ent->s.number);
        if(s.groundTaken||localPushTakeover)KJA_DominionGroundDetach(i,ent,g);
        if(s.groundTaken)groundTrace("accepted",host,*a,g,ent->s.number);
    }
    if(s.hold.revision!=rev&&s.hold.phase==Holding)
        gi.Printf("FORCEPLAY67 stage=grip_hold slot=%d target=%08x gen=%u owner=%u spell=%u rev=%u effect=%016llx provider=%s anim=%d\n",
            i,g.object_id,g.generation,g.owner_epoch,a?a->spell:~0u,s.hold.revision,
            static_cast<unsigned long long>(s.effectId),s.jka?"GRIP02_JA_view":"GRIP02_legacy",s.anim);
    if(before==Holding&&s.hold.phase!=Holding)gi.Printf("GRIP01 release slot=%d reason=%s xy=(%.3f,%.3f) held_ms=%llu\n",
        i,reason_name(s.hold.reason),s.release[0]/KJA_DEFAULT_UNITS_PER_METRE,s.release[1]/KJA_DEFAULT_UNITS_PER_METRE,
        static_cast<unsigned long long>(nowMs-s.hold.started));
    // GRIP02 phase-4 lines: the suspension and its end.
    if(before!=Suspended&&s.hold.phase==Suspended)gi.Printf("GRIP02 suspend slot=%d id=%08x reason=%s z=%.3f floor=%s%.3f anim=%d\n",
        i,g.object_id,reason_name(s.suspendReason),ent->client->ps.origin[2],s.haveFloor?"":"none/",s.floorZ,s.anim);
    if(before==Suspended&&s.hold.phase!=Suspended)gi.Printf("GRIP02 drop slot=%d id=%08x reason=%s suspended_ms=%llu z=%.3f\n",
        i,g.object_id,reason_name(s.hold.reason),static_cast<unsigned long long>(nowMs-s.suspendedAt),ent->client->ps.origin[2]);
    if(before!=Landed&&s.hold.phase==Landed&&s.throwing)gi.Printf("CRUSH02 throw landed slot=%d id=%08x revision=%u state=KnockLease source=native_effect\n",i,g.object_id,s.hold.revision);
    if(before!=Landed&&s.hold.phase==Landed)gi.Printf("GRIP01 landed slot=%d native_choked_bit=%d post_crush=%d\n",
        i,(g.effects&KJA_NPC_E_CHOKED_STUN01)!=0,int(moving&&s.hold.phase==Landed));
    auto& p=proof[i];
    if(p.revision!=s.hold.revision){p={};p.revision=s.hold.revision;}
    p.generation=g.generation;
    const bool auth=a&&a->authorized;
    const bool ended=p.touched&&!s.touched;
    const bool changed=p.time<0||p.phase!=s.hold.phase||p.mask!=g.effects||p.stop!=stop
        ||p.authorized!=auth||p.valid!=valid;
    const bool overwritten=(before==Holding||before==Falling||before==Suspended)&&(preLegs!=s.anim||preTorso!=s.anim);
    if((s.touched||p.touched)&&(ended||(p.rows<32&&(changed||overwritten||level.time<p.time||level.time-p.time>=(controlled?125:500))))){
        const auto& ps=ent->client->ps;const int index=ent->client->clientInfo.animFileIndex;
        int first=-1,frames=0,lerp=0,loop=-2;
        if(index>=0&&index<level.numKnownAnimFileSets&&s.anim>=0&&s.anim<MAX_ANIMATIONS){
            const auto& clip=level.knownAnimFileSets[index].animations[s.anim];
            first=clip.firstFrame;frames=clip.numFrames;lerp=clip.frameLerp;loop=clip.loopFrames;
        }
        gi.Printf("GRIPOBS state t=%d slot=%d id=%08x owner=%u rev=%u effect=%016llx status=%u spell=%u"
            " map=%d grant=%d auth=%d mask=%u held=%d phase=%u reason=%s stop=%s handled=%d post=%d\n",
            level.time,i,g.object_id,g.owner_epoch,s.hold.revision,static_cast<unsigned long long>(a?a->effect_id:s.effectId),
            a?a->status:0,a?a->spell:~0u,int(valid),int(a!=nullptr),int(auth),g.effects,int(hold_input),s.hold.phase,
            reason_name(s.hold.reason),reason_name(stop),int(moving),int(moving&&s.hold.phase==Landed));
        gi.Printf("GRIPOBS pose t=%d slot=%d id=%08x owner=%u rev=%u request=%d set=%d first=%d frames=%d lerp=%d loop=%d"
            " pre=%d/%d out=%d/%d timers=%d/%d pm=%d reaction=%d z=%.3f\n",
            level.time,i,g.object_id,g.owner_epoch,s.hold.revision,s.anim,index,first,frames,lerp,loop,preLegs,preTorso,
            ps.legsAnim,ps.torsoAnim,ps.legsAnimTimer,ps.torsoAnimTimer,int(ps.pm_type),int(reaction.active),ps.origin[2]);
        // Drag diagnostics (aim z, floor z, grab distance, view pitch, flags, phase name).
        gi.Printf("GRIPOBS aim t=%d slot=%d id=%08x rev=%u phase=%s flags=%u aim=(%.1f,%.1f,%.3f) floor=%s%.3f grab=%.1f"
            " pitch=%.1f xy=(%.1f,%.1f)\n",level.time,i,g.object_id,s.hold.revision,phase_name(s.hold.phase),flags(s.values),
            s.aimPoint[0],s.aimPoint[1],s.aimPoint[2],s.haveFloor?"":"none/",s.floorZ,s.grab,s.pitch,ps.origin[0],ps.origin[1]);
        if(controlled||s.controlled)
            gi.Printf("GRIPCTRL121 peer epoch=%u target=%08x gen=%u owner=%u rev=%u effect=%016llx "
                "sim=%d held=%d phase=%s reason=%s yaw=%.3f pitch=%.3f blocked=%d goal=(%.3f,%.3f,%.3f) root=(%.3f,%.3f,%.3f)\n",
                epoch,g.object_id,g.generation,g.owner_epoch,s.hold.revision,static_cast<unsigned long long>(s.effectId),
                level.time,int(valid&&host.f_held),phase_name(s.hold.phase),reason_name(s.hold.reason),yaw.yaw,yaw.pitch,int(s.blocked),
                s.aimPoint[0],s.aimPoint[1],s.aimPoint[2],ps.origin[0],ps.origin[1],ps.origin[2]);
        ++p.rows;p.time=level.time;
        if(p.rows==32&&!ended)gi.Printf("GRIPOBS sample_cap slot=%d id=%08x owner=%u rev=%u limit=32 terminal_reserved=1\n",
            i,g.object_id,g.owner_epoch,s.hold.revision);
    }
    p.phase=s.hold.phase;p.mask=g.effects;p.stop=stop;p.authorized=auth;p.valid=valid;p.touched=s.touched;
    auto& motion=echo.slots[i];motion={};
    motion.id=g.object_id;motion.owner_epoch=g.owner_epoch;motion.revision=s.hold.revision;
    motion.phase=s.hold.phase;motion.reason=s.hold.reason;
    motion.reserved=(s.throwing?MotionThrown:0u)|(s.impact?MotionImpact:0u)|(s.jka?MotionJka:0u)
        |(ent->client->ps.groundEntityNum!=ENTITYNUM_NONE?MotionGround:0u);
    motion.held_dead=s.heldDead?1u:0u;motion.impact_damage=s.impactDamage;
    motion.generation=g.generation;
    motion.placement_feet={ent->client->ps.origin[0]/KJA_DEFAULT_UNITS_PER_METRE,
        ent->client->ps.origin[1]/KJA_DEFAULT_UNITS_PER_METRE,
        (ent->client->ps.origin[2]+ent->mins[2])/KJA_DEFAULT_UNITS_PER_METRE};
    // PlacementProof is issued only from the final NPC status publisher, after render-origin selection.
    for(int k=0;k<3;++k){motion.hold_point[k]=s.holdPoint[k];motion.velocity[k]=ent->client->ps.velocity[k];}
    for(int k=0;k<2;++k)motion.swing[k]=s.swing[k];echo.qpc=now;
    return moving;
}
// Called after statusFor selected the render/server feet and the dedicated owner had its final say.
// Publishing the exact frame/QPC avoids treating two different seqlock samples as agreement.
void KJA_GripPlacement(int i,const kja_npc_status& st,bool ordinary,uint32_t producerSession,float unitsPerMetre){
    if(i<0||i>=int(Slots)||!gripMap.data)return;
    auto& motion=echo.slots[i];const auto& s=states[i];const auto& a=host.grants[i];
    motion.reserved&=~PlacementProof;
    motion.reserved2=0;
    const bool placementCurrent=!s.controlled||
        (a.effect_id==s.effectId&&dominionSample.placement(
            s.hold.phase,dominionWindow[i].frozen||(dominionReturn[i].waiting&&dominionReturn[i].fresh.began),
            kja_npc::now(),sampleHz));
    const bool releasedContact=s.controlled&&s.throwing&&s.impact&&s.hold.reason==FUp&&
        (s.hold.phase==Falling||s.hold.phase==Landed);
    if(ordinary&&valid&&!boundary&&placementCurrent&&s.jka&&(s.touched||releasedContact)&&(s.controlled||gi.cvar("kja_choke_death_position","1",CVAR_ARCHIVE)->integer)
       &&motion.id==st.object_id&&motion.owner_epoch==st.owner_epoch&&motion.generation==st.generation
       &&a.id==s.id&&a.owner_epoch==s.epoch&&a.revision==s.hold.revision&&a.caster==host.player_id){
        const bool entityOk=entities[i]>=0&&entities[i]<ENTITYNUM_WORLD&&uint32_t(entities[i])==st.entity;
        auto* ent=entityOk?&g_entities[entities[i]]:nullptr;
        if(ent&&ent->client&&std::isfinite(unitsPerMetre)&&unitsPerMetre>0.f&&
           std::isfinite(st.feet.x)&&std::isfinite(st.feet.y)&&std::isfinite(st.feet.z)){
            const kja_vec3 traced{ent->client->ps.origin[0]/unitsPerMetre,
                ent->client->ps.origin[1]/unitsPerMetre,(ent->client->ps.origin[2]+ent->mins[2])/unitsPerMetre};
            const float x=st.feet.x-traced.x,y=st.feet.y-traced.y,z=st.feet.z-traced.z;
            // Same 2m captured-render-origin bound as KJA_PublishNpcPoses; never certify an unrelated render sample.
            if(x*x+y*y+z*z<=(s.controlled?.0004f:4.f)){
                motion.placement_feet=s.controlled?traced:st.feet;
                motion.sample_frame=st.frame;motion.sample_qpc=st.qpc;
                // Echo4 reserved2 identifies the NPC process that published this exact frame.
                motion.reserved2=producerSession;
                motion.reserved|=PlacementProof;
                if(s.controlled&&s.massGrip&&s.hold.phase==Holding){
                    static uint64_t next[Slots]{};
                    if(st.qpc>=next[i]){
                        next[i]=st.qpc+kja_npc::frequency()/8;
                        gi.Printf("DOMINION256 feet epoch=%u session=%u target=%08x gen=%u owner=%u rev=%u "
                            "effect=%016llx frame=%u qpc=%llu blocked=%d feet=(%.4f,%.4f,%.4f) "
                            "head_aim=(%.4f,%.4f,%.4f)\n",epoch,producerSession,st.object_id,st.generation,
                            st.owner_epoch,a.revision,static_cast<unsigned long long>(a.effect_id),
                            st.frame,static_cast<unsigned long long>(st.qpc),int(s.blocked),
                            traced.x,traced.y,traced.z,s.aimPoint[0],s.aimPoint[1],s.aimPoint[2]);
                    }
                }
            }
        }
    }
    
}
void KJA_GripForget(int i){
    if(i<0||i>=int(Slots))return;
    const auto& s=states[i];
    if(s.controlled&&s.touched)
        gi.Printf("GRIPCTRL121 lost epoch=%u target=%08x gen=%u owner=%u rev=%u effect=%016llx sim=%d reason=slot_release\n",
            epoch,s.id,proof[i].generation,s.epoch,s.hold.revision,static_cast<unsigned long long>(s.effectId),level.time);
    endReturn(i,"slot_release");
    states[i]={};proof[i]={};dominionWindow[i]={};groundWait[i]={};body262::waits[i]={};body262::traces[i]={};ordinaryWait[i]={};slotLogs[i]={};entities[i]=0;echo.slots[i]={};
}
bool KJA_DominionGripActive(){
    if(frozenDominion())return true;
    if(!valid||boundary||!dominionSample.moving()||!host.f_held||dominionInterrupted)return false;
    for(unsigned i=0;i<Slots;++i){
        const auto& a=host.grants[i];
        const auto& g=dominionNpc[i];
        const auto& s=states[i];
        const auto& outcome=echo.slots[i];
        if(a.spell!=32||!authority::native_grant(a)||a.caster!=host.player_id||
           !key(a,g,i)||g.hp<=0||kja_companion::ally(g)||g.state!=KJA_NPC_OWNED||
           !kja_grip_body::controlled_grip(&a))continue;
        if(outcome.id==a.id&&outcome.owner_epoch==a.owner_epoch&&outcome.revision==a.revision&&
           outcome.generation==g.generation){
            if(outcome.phase==Holding&&s.effectId==a.effect_id)return true;
        }else if(a.effects_revision==g.effects_revision){
            // The host's validated grant may arrive ahead of this slot's next think.
            return true;
        }
    }
    return false;
}
bool KJA_GripGesture(){
    if(!valid||boundary)return false;
    if(KJA_DominionGripActive())return true;
    for(const auto& s:states)if(!s.massGrip&&s.hold.phase==Holding)return true;
    return false;
}
uint32_t KJA_GripWoundRow(){
    if(!valid||boundary||!host.f_held)return 0xfffu;
    for(unsigned i=0;i<Slots;++i){
        const auto& s=states[i];const auto& a=host.grants[i];
        if(s.wound&&s.hold.phase==Holding&&a.authorized&&a.spell==kja_grip_body::WoundRow&&
           a.id==s.id&&a.owner_epoch==s.epoch&&a.revision==s.hold.revision&&a.effect_id==s.effectId)
            return a.spell;
    }
    return 0xfffu;
}
bool KJA_GripKilled(gentity_t* ent){
    if(!ent)return false;
    for(unsigned i=0;i<Slots;++i)if(entities[i]==ent->s.number)dominionReturn[i]={};
    if(valid&&!boundary&&gi.cvar("kja_choke_death_position","1",CVAR_ARCHIVE)->integer){
        for(int i=0;i<int(Slots);++i){auto& s=states[i];const auto& a=host.grants[i];
            if(entities[i]!=ent->s.number||s.controlled||!s.jka||!s.touched||a.id!=s.id||a.owner_epoch!=s.epoch
               ||a.revision!=s.hold.revision||a.caster!=host.player_id||a.values.mode==K2Hold)continue;
            if(s.hold.phase!=Holding&&s.hold.phase!=Falling&&s.hold.phase!=Suspended&&s.hold.phase!=Landed)continue;
            kja_grip_body::death_pose(s,ent,level.time);
            if(s.hold.phase==Holding&&!host.f_held)kja_grip_body::release(s,ent,Death);
            gi.Printf("CHOKEKILL13J killed actor=%d id=%08x revision=%u phase=%s retain_until_native_handoff=1\n",
                ent->s.number,s.id,s.hold.revision,phase_name(s.hold.phase));
            return true;
        }
    }
    for(int i=0;i<int(Slots);++i)if(entities[i]==ent->s.number&&
        (states[i].hold.phase==Holding||states[i].hold.phase==Falling||states[i].hold.phase==Suspended)){
        auto& s=states[i];
        if(s.controlled)return false; // A press-bound grip uses the regular NPC death handback.
        if(s.jka&&valid&&host.grants[i].spell!=32&&host.f_held&&gi.cvar("kja_grip_held_dead","1",CVAR_ARCHIVE)->integer){
            // K2 has already delivered the killed verdict. Do not call JA death/damage or replay K2 death.
            return true; // next keyed host grant marks held_dead and selects the limp clip
        }
        kja_grip_body::release(s,ent,Death);return true;
    }return false;
}
void KJA_GripClose(){corpseAim.close();gripMap.close();host={};echo={};for(auto& s:states)s={};for(auto& p:proof)p={};valid=false;epoch=0;dominionInterrupted=false;dominionSample={};for(auto& w:dominionWindow)w={};endReturns("peer_close");for(auto& p:groundWait)p={};}

bool KJA_GripOwns_CRUSH03(gentity_t* victim){
    if(!valid||boundary||!victim)return false;
    for(int i=0;i<int(Slots);++i)if(entities[i]==victim->s.number&&states[i].jka&&states[i].touched
        &&(states[i].hold.phase==Holding||states[i].hold.phase==Falling||states[i].hold.phase==Suspended))return true;
    return false;
}
void KJA_GripNpcGesture(gentity_t* caster){kja_grip_body::npc_gesture(caster);}
// FORCEJKA: only the marked landed Choke/Kill episode may take transform ownership from a creature brain.
bool KJA_GripJkaSlot(int i){return i>=0&&i<int(Slots)&&states[i].touched&&(states[i].values.reserved[1]==0x314a4647u||states[i].jka);}
bool KJA_GripJkaAirborne(int i){return KJA_GripJkaSlot(i)&&states[i].hold.phase!=Landed;}
bool KJA_GripFHeld(){return (valid||frozenDominion())&&host.f_held!=0;}
bool KJA_GripLinkValid(){return valid;}
uint32_t KJA_GripBoundary(){
    return frozenDominion()?uint32_t(None):boundary;
}

bool KJA_Cr02Body(int);
//  GPL-2.0-only. Draw the granted victim at the collision-resolved body origin.
bool KJA_GripDrawOrigin(int slot, const gentity_t* ent, uint32_t object, uint32_t owner, float* origin) {
    if (slot < 0 || slot >= int(Slots) || !host.f_held ||
        !ent || !ent->client || KJA_Cr02Body(slot)) return false;
    const bool frozen=dominionWindow[slot].frozen&&!dominionSample.stop;
    if(!frozen&&(!valid||boundary))return false;
    const auto& state = states[slot];
    const auto& grant = host.grants[slot];
    const auto& body = dominionNpc[slot];
    if (!state.touched || !state.controlled || !state.jka || state.hold.phase != Holding ||
        !grant.authorized || !grant.effect_id || !kja_grip_body::controlled_grip(&grant) ||
        grant.caster != host.player_id || grant.id != object || grant.owner_epoch != owner ||
        !key(grant, body, uint32_t(slot)) || body.hp <= 0 || kja_companion::ally(body) ||
        state.id != object || state.epoch != owner || state.effectId != grant.effect_id ||
        state.hold.revision != grant.revision || proof[slot].generation != body.generation ||
        entities[slot] != ent->s.number) return false;
    const auto& traced = ent->client->ps.origin;
    for (int axis = 0; axis < 3; ++axis) {
        if (!std::isfinite(traced[axis]) || !std::isfinite(ent->currentOrigin[axis])) return false;
    }
    // GripBody's successful sweep sets both the physics and linked origins.
    if (DistanceSquared(traced,ent->currentOrigin) > .01f) return false;
    VectorCopy(traced,origin);
    return true;
}

void KJA_PublishGripPlacement() {
    if (!gripMap.data) return;
    echo.qpc = kja_npc::now();
    kja_npc::write(gripMap.data->ja,echo);
}
