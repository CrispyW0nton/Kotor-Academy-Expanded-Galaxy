// Included at file scope from kjfp_sp.inl after the SP game/camera declarations.
#include "forcefix01_wire_v001.h"
#include "slamheld242_policy_v001.h"
#include "forcevisible139_wire_v001.h"
#include "castvis141_policy_v001.h"
#include "forcedest_ja_v001.h"
#include "kja_jetfall_game_v001.h" // K1BOSS03 must be composed first.
#include "castcontrol241_pull_v001.h"
#ifdef KJA_CASTCONTROL241_JETSTATE
#include "kja_jet_control_v001.h"
#endif
#ifdef KJA_CASTCONTROL241_JETSTATE
#include "jetstate241_owner_v001.h"
#endif
extern qboolean JET_Flying(gentity_t*);
#include "../cgame/FxUtil.h"
#include "../cgame/FxScheduler.h"
#include <algorithm>

#include "protocol/animwire01_policy_v001.h"
#include "protocol/animwire02_models_v001.h"
#include "../cgame/cg_camera.h"
unsigned KJA_Animwire02Model(int);
bool KJA_Animwire02Ack(int,uint32_t,bool);
uint32_t KJA_AnimwireGrantFlags(int);
uint32_t KJA_AnimwireActorEpoch(int);
gentity_t* KJA_CastVisNativeProxy(uint32_t area, uint32_t actor, uint32_t host_epoch,
                                uint32_t target, uint32_t generation);
extern void CG_Chunks(int, vec3_t, const vec3_t, const vec3_t, const vec3_t, float, int, material_t, int, float, int);
extern qboolean PM_HasAnimation(gentity_t*, int);
extern qboolean PM_InGetUp(playerState_t*);
extern void WP_ForceKnockdown(gentity_t*, gentity_t*, qboolean, qboolean, qboolean);

namespace ff01_sp {
struct Motion {
    kjfp::Event event{};
    unsigned generation = 0, epoch = 0;
    unsigned model = 0;
    kja_animwire01::Slam slam = kja_animwire01::Slam::none;
    bool presented = false, impact = false;
    int began = 0, changed = 0, stage = 0;
    float start_z = 0, peak = 0, gap = 0;
    unsigned pull_epoch = 0;
    int pull_last = 0;
    bool pull_applied = false;
};
struct Rock {
    kjfp::Event event{};
    unsigned generation = 0;
    int number = 0, began = 0, last = 0;
    vec3_t position{}, touch{}, direction{};
    bool contact=false;
    uint32_t native_proxy_epoch=0;
    float visible_radius=0;
};
static Motion motions[KJA_NPC_SLOTS]{};
static Rock rock;
static unsigned session = 0, area = 0, owner = 0;
static int last_time = 0;
static int ward_until = 0, ward_next = 0;
static unsigned ward_rank = 0;
#include "forcevisible139_peer_v001.inl"
#include "forcefix08_presentation_v001.inl"
#include "castvis141_peer_v001.inl"

static gentity_t* body(unsigned id, unsigned& generation, unsigned& slot, bool allow_dead=false) {
    for (unsigned i = 0; i < KJA_NPC_SLOTS; ++i) {
        gentity_t* ent = nullptr;
        uint32_t native = 0, gen = 0;
        if (KJA_NpcTargetSlot(int(i), ent, native, gen) && native == id &&
            gen && ent && ent->inuse && ent->client && (allow_dead || ent->health > 0)) {
            generation = gen;
            slot = i;
            return ent;
        }
    }
    return nullptr;
}

static gentity_t* rock_entity() {
    if (rock.number <= 0 || rock.number >= ENTITYNUM_MAX_NORMAL || !PInUse(rock.number)) return nullptr;
    auto* e = &g_entities[rock.number];
    return e->classname && !strcmp(e->classname, "kja_forcefix01_rock") &&
        unsigned(e->count) == rock.event.serial ? e : nullptr;
}

static void release_rock() {
    if (auto* e = rock_entity()) G_FreeEntity(e);
    rock = {};
}

namespace held_slam { static void clear(); }

static void reset() {
    held_slam::clear();
    slam349::reset();
    for(auto& p:visual_pending)p={};
    native_rock_request={};
    CG_ForceDestClear();
    ward_until = ward_next = 0;
    ward_rank = 0;
    for (auto& m : motions) {
#ifdef KJA_CASTCONTROL241_JETSTATE
        unsigned generation=0,slot=0;
        if (m.event.serial && m.event.kind==kjfp::pull)
            if (auto* e=body(m.event.target,generation,slot); e && generation==m.generation)
                KJA_JetstateEndControl(e,KJA_JetControl::Pull,m.event.serial,false);
#endif
        m={};
    }
    release_rock();
}

static void sweep(trace_t& tr, gentity_t* e, const vec3_t end, int mask) {
    gi.trace(&tr, e->currentOrigin, e->mins, e->maxs, end, e->s.number, mask, G2_NOCOLLIDE, 0);
}

static void start_rock(const kjfp::Event& e, unsigned generation, gentity_t* player, float units, uint32_t native_proxy_epoch=0) {
    if (rock.number || globals.num_entities >= ENTITYNUM_MAX_NORMAL) {
        gi.Printf("FORCEPLAY67 stage=hurl_spawn cast=%u target=%08x reason=prop_capacity\n",unsigned(e.cast),unsigned(e.target));
        return;
    }
    // The donor MD3 is about 7.5 JA units wide. Scale it to a plainly visible 0.6–1 m stone.
    const float size = 3.f + 2.f * (float(ff01::value(e.tier)) - 7.f) / 25.f;
    const float radius = .11f * size * units;
    vec3_t lo = {-radius, -radius, -radius}, hi = {radius, radius, radius}, start;
    constexpr float back[] = {1.25f, .85f, .85f};
    constexpr float side[] = {0.f, .45f, -.45f};
    unsigned lane=0;
    for(;lane<3;++lane){
        VectorMA(cg.refdef.vieworg,-back[lane]*units,cg.refdef.viewaxis[0],start);
        VectorMA(start,side[lane]*units,cg.refdef.viewaxis[1],start);
        trace_t route{}, clearance{};
        gi.trace(&route,cg.refdef.vieworg,nullptr,nullptr,start,player->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
        gi.trace(&clearance,start,lo,hi,start,player->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
        if(!route.startsolid&&!route.allsolid&&route.fraction==1.f&&!clearance.startsolid&&!clearance.allsolid)break;
    }
    float from_behind=lane<3?back[lane]:0.f;
    if(lane==3){ // HURL357: no room behind the camera; the stone comes from beside or above the caster
        vec3_t flat={0,player->client->ps.viewangles[YAW],0},ahead,right,eye;AngleVectors(flat,ahead,right,nullptr);
        VectorCopy(player->currentOrigin,eye);eye[2]+=player->maxs[2]*.7f;
        constexpr float beside[]={.9f,-.9f,.55f,-.55f,0.f};constexpr float over[]={.5f,.5f,.35f,.35f,.6f};
        for(lane=0;lane<5;++lane){
            VectorMA(eye,beside[lane]*units,right,start);start[2]+=over[lane]*units;
            trace_t route{},clearance{};
            gi.trace(&route,eye,nullptr,nullptr,start,player->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
            gi.trace(&clearance,start,lo,hi,start,player->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
            if(!route.startsolid&&!route.allsolid&&route.fraction==1.f&&!clearance.startsolid&&!clearance.allsolid)break;
        }
        if(lane==5)VectorCopy(eye,start);
        gi.Printf("HURL357 spawn cast=%u target=%08x place=%u\n",unsigned(e.cast),unsigned(e.target),lane);
    }
    const char* provider="models/chunks/rock/rock1_1.md3";
    if(gi.FS_ReadFile(provider,nullptr)<=0||!cgi_R_RegisterModel(provider)){
        gi.Printf("FORCEPLAY67 stage=hurl_spawn cast=%u target=%08x reason=model_provider provider=%s\n",
                  unsigned(e.cast),unsigned(e.target),provider);
        return;
    }
    const int model=G_ModelIndex(provider);
    if(!model){
        gi.Printf("FORCEPLAY67 stage=hurl_spawn cast=%u target=%08x reason=model_index\n",unsigned(e.cast),unsigned(e.target));
        return;
    }
    auto* prop = G_Spawn();
    prop->classname = G_NewString("kja_forcefix01_rock");
    prop->count = int(e.serial);
    prop->s.eType = ET_GENERAL;
    prop->s.modelindex = model;
    VectorSet(prop->s.modelScale, size, size, size);
    VectorCopy(lo, prop->mins);
    VectorCopy(hi, prop->maxs);
    prop->s.radius = 32;
    prop->contents = 0;
    prop->clipmask = 0;
    prop->takedamage = qfalse;
    prop->e_ThinkFunc = thinkF_G_FreeEntity;
    prop->nextthink = level.time + 1425;
    G_SetOrigin(prop, start);
    forcevfx05_rock_pose(prop, 0);
    gi.linkentity(prop);
    rock.event = e;
    rock.generation = generation;
    rock.native_proxy_epoch = native_proxy_epoch;
    rock.number = prop->s.number;
    rock.last = rock.began = level.time;
    VectorCopy(start, rock.position);
    rock.visible_radius=size*3.75f/units;
    visible_sample(e,generation,forcevisible139::flight,start,start,units,rock.visible_radius);
    gi.Printf("FORCEPLAY67 stage=hurl_body cast=%u target=%08x gen=%u ticket=%u provider=%s scale=%.3f behind_m=%.2f\n",
              unsigned(e.cast),unsigned(e.target),generation,ff01::ticket(e.tier),provider,double(size),double(from_behind));
}

static void try_native_rock(const kjfp::State& state, gentity_t* player, float units) {
    const auto& e = native_rock_request.event;
    if (!e.serial) return;
    if (e.cast != state.cast || e.area != state.area || e.actor != state.player ||
        int32_t(GetTickCount()-native_rock_request.deadline) >= 0 || rock.number) {
        native_rock_request={};
        return;
    }
    const auto permit = rock_permit(e);
    if (!permit.serial || !KJA_CastVisNativeProxy(e.area,e.actor,permit.epoch,e.target,permit.generation)) return;
    start_rock(e,permit.generation,player,units,permit.epoch);
    native_rock_request={};
}

static void rock_tick(const kjfp::State& state, gentity_t* player, float units) {
    if (!rock.number) return;
    auto* prop = rock_entity();
    unsigned generation = 0, index = 0;
    const bool proxy = rock.native_proxy_epoch != 0;
    auto* target = proxy ? KJA_CastVisNativeProxy(rock.event.area,rock.event.actor,
        rock.native_proxy_epoch,rock.event.target,rock.generation) : body(rock.event.target,generation,index);
    if (proxy) generation = rock.generation;
    if (!prop || !target || generation != rock.generation || (!proxy && !KJA_CompOpponents(player,target)) ||
        rock.event.cast != state.cast ||
        level.time - rock.began >= 1400) {
        gi.Printf("FORCEPLAY67 stage=hurl_flight cast=%u target=%08x reason=%s\n",unsigned(rock.event.cast),
                  unsigned(rock.event.target),!prop?"model_entity_lost":!target||generation!=rock.generation?"target_stale":
                  rock.event.cast!=state.cast?"cast_replaced":level.time-rock.began>=1400?"timeout":"not_hostile");
        visible_sample(rock.event,rock.generation,forcevisible139::cancelled,rock.position,rock.position,units,rock.visible_radius);
        release_rock(); return;
    }
    if(rock.contact){
        if(ff01::confirm(state,rock.event)){
            visible_sample(rock.event,rock.generation,forcevisible139::shatter,rock.touch,rock.direction,units,rock.visible_radius,true);
            forcevfx05_hurl_contact(rock.touch,rock.direction,rock.event);
            release_rock();
        }
        return;
    }
    const int elapsed = level.time - rock.last;
    if (elapsed <= 0) return;
    rock.last = level.time;
    vec3_t direction, end, chest;
    VectorCopy(target->currentOrigin,chest);
    chest[2]+=(target->mins[2]+target->maxs[2])*.5f;
    VectorSubtract(chest, rock.position, direction);
    const float distance = VectorNormalize(direction);
    const float advance = std::min(distance, 18.f * units * (.001f * std::min(80, elapsed)));
    VectorMA(rock.position, advance, direction, end);
    trace_t hit;
    gi.trace(&hit, rock.position, prop->mins, prop->maxs, end, player->s.number,
             MASK_SHOT, G2_NOCOLLIDE, 0);
    if (proxy && castvis141::proxy_impact(target->s.number,hit.entityNum,
            hit.fraction,hit.startsolid,hit.allsolid)) {
        visible_sample(rock.event,generation,forcevisible139::shatter,hit.endpos,direction,units,rock.visible_radius,true);
        gi.Printf("CASTVIS141 hurl_proxy_impact cast=%u serial=%u target=%08x gen=%u entity=%d fraction=%.4f visual_only=1\n",
            unsigned(rock.event.cast),unsigned(rock.event.serial),unsigned(rock.event.target),
            generation,hit.entityNum,double(hit.fraction));
        release_rock();
        return;
    }
    if (!proxy && hit.entityNum == target->s.number) {
        rock.contact=true;
        VectorCopy(hit.endpos,rock.touch);
        VectorCopy(direction,rock.direction);
        if(ff01::confirm(state,rock.event)){
            visible_sample(rock.event,rock.generation,forcevisible139::shatter,rock.touch,rock.direction,units,rock.visible_radius,true);
            forcevfx05_hurl_contact(rock.touch,rock.direction,rock.event);
            release_rock();
        }
        return;
    }
    if(hit.startsolid||hit.allsolid||hit.fraction<1.f||advance==distance){
        gi.Printf("FORCEPLAY67 stage=hurl_flight cast=%u target=%08x blocker=%d reason=%s\n",
                  unsigned(rock.event.cast),unsigned(rock.event.target),hit.entityNum,
                  hit.startsolid||hit.allsolid?"startsolid":hit.fraction<1.f?"blocked":"no_target_contact");
        visible_sample(rock.event,rock.generation,forcevisible139::cancelled,rock.position,rock.position,units,rock.visible_radius);
        release_rock();
        return;
    }
    VectorCopy(hit.endpos, rock.position);
    G_SetOrigin(prop, rock.position);
    visible_sample(rock.event,generation,forcevisible139::flight,rock.position,rock.position,units,rock.visible_radius);
    forcevfx05_rock_pose(prop, level.time - rock.began);
    gi.linkentity(prop);
}

static void down(gentity_t* target, gentity_t* player, bool inward) {
    WP_ForceKnockdown(target, player, inward ? qtrue : qfalse, qtrue, qfalse);
    target->forcePushTime = level.time + 600; // ENEMY01 already recognizes this displacement.
}

#include "animwire02_slam_ja_v001.inl"

static void pull_log(const Motion& m, const char* stage, const char* reason, float gap) {
    gi.Printf("CASTCONTROL241 pull %s cast=%u target=%08x gen=%u reason=%s before_m=%.3f after_m=%.3f ms=%d\n",
              stage,unsigned(m.event.cast),unsigned(m.event.target),m.generation,reason,
              double(m.gap),double(gap),level.time-m.began);
}

static bool pull_path(gentity_t* e, castcontrol241::Point delta, float units, bool airborne,
                      trace_t& result, const char*& reason) {
    const int mask=MASK_PLAYERSOLID|e->clipmask;
    const auto trace=[&](trace_t& tr,const vec3_t start,const vec3_t end) {
        gi.trace(&tr,start,e->mins,e->maxs,end,e->s.number,mask,G2_NOCOLLIDE,0);
    };
    const auto clear=[](const trace_t& tr) {
        return !tr.startsolid&&!tr.allsolid&&tr.fraction==1.f;
    };
    const auto& origin=e->currentOrigin;
    vec3_t end={origin[0]+delta.x,origin[1]+delta.y,origin[2]+delta.z};
    if(airborne){
        trace(result,origin,end);
        reason="obstruction";
        return clear(result);
    }

    // Match the ordinary step height before the horizontal swept hull and
    // require a walkable surface under the entire new endpoint.
    vec3_t raised_start,raised_end;
    VectorCopy(origin,raised_start);VectorCopy(end,raised_end);
    const float lift=.22f*units;
    raised_start[2]+=lift;raised_end[2]+=lift;
    trace_t lift_trace{},travel{};
    trace(lift_trace,origin,raised_start);
    if(clear(lift_trace))trace(travel,raised_start,raised_end);
    if(!clear(lift_trace)||!clear(travel)){
        // Flat clearance under a low ceiling can still be valid.
        trace(travel,origin,end);
        if(!clear(travel)){reason="obstruction";return false;}
        VectorCopy(end,raised_end);
    }
    end[2]-=.30f*units;
    trace(result,raised_end,end);
    reason="no_walkable_ground";
    return !result.startsolid&&!result.allsolid&&result.fraction<1.f&&
           result.plane.normal[2]>=MIN_WALK_NORMAL;
}

static bool pull_tick(Motion& m,const kjfp::State& state,gentity_t* e,gentity_t* player,float units) {
    using castcontrol241::pull_step;
    using castcontrol241::Step;
    const auto finish=[&](const char* stage,const char* reason,float gap) {
        pull_log(m,stage,reason,gap);
#ifdef KJA_CASTCONTROL241_JETSTATE
        KJA_JetstateEndControl(e,KJA_JetControl::Pull,m.event.serial,false);
#endif
        return false;
    };
    const auto epoch=KJA_CombatHostEpoch();
    if(!epoch||(m.pull_epoch&&m.pull_epoch!=epoch))
        return finish("skip","owner_changed",m.gap);
    if(!m.pull_epoch){
        auto& channel=kjfp::channel();
        if(!channel.lock())return level.time-m.began<castcontrol241::timeout_ms||
            finish("skip","permit_channel_busy",m.gap);
        const auto* view=forcevisible139::view(false);
        const auto slot=m.event.serial%8;
        const auto permit=view?view->slots[slot].permit:forcevisible139::Permit{};
        const auto& current=*channel.p;
        const bool admitted=kjfp::fresh(current)&&current.pid==state.pid&&
            forcevisible139::matches(permit,current,m.event)&&
            permit.generation==m.generation&&permit.epoch==epoch&&
            GetTickCount()-permit.born<=1300u;
        channel.unlock();
        if(!admitted)return finish("skip","permit_missing_or_stale",m.gap);
        m.pull_epoch=epoch;
    }
    auto& ps=e->client->ps;
    const bool airborne=ps.groundEntityNum==ENTITYNUM_NONE;
#ifdef KJA_CASTCONTROL241_JETSTATE
    KJA_JetstateKeepControl(e,KJA_JetControl::Pull,m.event.serial);
#endif
    const auto& a=e->currentOrigin;
    const auto& b=player->client->ps.origin;
    const auto step=pull_step({a[0],a[1],a[2]},{b[0],b[1],b[2]},units,airborne,level.time-m.pull_last);
    if(step.status==Step::invalid)return finish("skip","invalid_position",m.gap);
    if(!m.pull_applied)m.gap=step.gap_m;
    if(level.time-m.began>=castcontrol241::timeout_ms&&step.status!=Step::arrived)
        return finish("stop","timeout",step.gap_m);
    if(step.status==Step::wait)return true;
    trace_t end{};
    const char* reason=nullptr;
    if(step.status==Step::move&&!pull_path(e,step.delta,units,airborne,end,reason))
        return finish(m.pull_applied?"stop":"skip",reason,step.gap_m);

    if(!m.pull_applied&&airborne){
        const bool powered=JET_Flying(e)!=qfalse;
        vec3_t before;
        VectorCopy(a,before);
#ifdef KJA_CASTCONTROL241_JETSTATE
        const bool cut=KJA_JetstateBeginControl(e,player,KJA_JetControl::Pull,m.event.serial);
#else
        const bool cut=KJA_JetpackForceFall(e,player,KJA_JetpackHit::Pull);
#endif
        if(powered&&!cut)return finish("skip","flight_owner_refused",step.gap_m);
        if(cut){
            pull_log(m,"flight","powered_flight_interrupted",step.gap_m);
            if(!VectorCompare(before,a))return finish("stop","flight_origin_changed",step.gap_m);
        }
    }
    if(step.status==Step::arrived)return finish("arrive","stand_off",step.gap_m);
    if(!m.pull_applied)pull_log(m,"start",airborne?"air":"ground",step.gap_m);
    m.pull_applied=true;
    m.pull_last=level.time;

    // The peer owns this actor. Commit only the swept endpoint; retain
    // gravity in air and carry no Pull velocity across cancellation.
    gi.unlinkentity(e);
    VectorCopy(end.endpos,ps.origin);
    VectorCopy(end.endpos,e->currentOrigin);
    ps.velocity[0]=ps.velocity[1]=0.f;
    VectorClear(ps.moveDir);
    if(!airborne){ps.velocity[2]=0.f;ps.groundEntityNum=end.entityNum;}
    e->forcePushTime=level.time+120;
    PlayerStateToEntityState(&ps,&e->s);
    gi.linkentity(e);
    return true;
}

#include "slamheld242_peer_v001.inl"

static void motion_tick(const kjfp::State& state, gentity_t* player, float units) {
    for (auto& m : motions) {
        if (!m.event.serial) continue;
        unsigned generation = 0, slot = 0;
        auto* e = body(m.event.target, generation, slot);
        if (!e || generation != m.generation || e->flags & FL_NO_KNOCKBACK || !KJA_CompOpponents(player, e) ||
            (m.event.kind != ff01::Grasp && m.event.cast != state.cast)) {
#ifdef KJA_CASTCONTROL241_JETSTATE
            if (e && generation==m.generation && m.event.kind==kjfp::pull)
                KJA_JetstateEndControl(e,KJA_JetControl::Pull,m.event.serial,false);
#endif
            if(m.event.kind==kjfp::pull)
                pull_log(m,"stop",!e?"body_missing_or_dead":generation!=m.generation?"generation_changed":
                    m.event.cast!=state.cast?"cast_changed":"target_ineligible",m.gap);
            m = {};
            continue;
        }
        if (m.slam!=kja_animwire01::Slam::none) {
            if (m.epoch!=KJA_AnimwireActorEpoch(int(slot))) { m={}; continue; }
            authored_slam_tick(m,state,e,player,slot,KJA_AnimwireGrantFlags(int(slot)),units);
            continue;
        }
        auto& ps = e->client->ps;
        const int elapsed = level.time - m.began;
        const unsigned kind = m.event.kind;
        if (kind == kjfp::pull) {
            if(!pull_tick(m,state,e,player,units))m={};
        }
    }
}

static void frame(const kjfp::State& state, gentity_t* player, float units) {
    if (session != state.pid || area != state.area || owner != state.player || level.time < last_time) {
        reset();
        session = state.pid;
        area = state.area;
        owner = state.player;
    }
    last_time = level.time;
    if (player->health <= 0) { reset(); return; }
    if (ward_rank && level.time < ward_until && trial_art() && level.time >= ward_next) {
        ward_helix(player, units, ward_rank);
        ward_next = level.time + 55;
    }
    visible_flush(state);
    rock_tick(state, player, units);
    try_native_rock(state,player,units);
    motion_tick(state, player, units);
    held_slam::tick(state,player,units);
    const auto& v=held_slam::victim;
    slam349::observe(state,player,v.event.serial && v.event.cast==state.cast && !v.release);
}

static bool event(const kjfp::State& state, const kjfp::Event& e, gentity_t* player, float units) {
    if (held_slam::receive(state,e,player,units)) return true;
    if (e.phase == 27u && e.kind == kjfp::tuta) {
        if (e.actor == state.player && e.target == state.player && e.tier <= 2) {
            const bool start = e.tier && (!ward_rank || level.time >= ward_until);
            ward_rank = e.tier;
            ward_until = level.time + 350;
            if (start && trial_art()) G_Sound(player, G_SoundIndex("sound/weapons/force/absorb.mp3"));
        }
        return true;
    }
    if (e.phase == ff01::Contact || e.kind == kjfp::judge) return true;
    if (e.kind == kjfp::flame) {
        if (e.phase != ff01::Request || e.actor != state.player || e.cast != state.cast ||
            !ff01::payload_valid(e.kind, e.tier) || !player->client || player->health <= 0) return true;
        unsigned generation = 0, slot = 0;
        auto* target = body(e.target, generation, slot);
        if (target && !KJA_CompOpponents(player, target)) return true;
        gi.Printf("FORCEVISIBLE139 flame cast=%u target=%08x presentation=KOTOR_native\n",unsigned(e.cast),unsigned(e.target));
        return true;
    }
    if (e.phase != ff01::Request) return false;
    if (e.actor != state.player || e.cast != state.cast || !ff01::payload_valid(e.kind, e.tier)) {
        gi.Printf("FORCEPLAY67 stage=peer_request cast=%u target=%08x kind=%u reason=%s\n",
                  unsigned(e.cast),unsigned(e.target),unsigned(e.kind),
                  e.actor!=state.player?"actor_changed":e.cast!=state.cast?"cast_changed":"invalid_payload");
        return true;
    }

    unsigned generation = 0, slot = 0;
    auto* target = e.target == state.player ? player : body(e.target,generation,slot);
    if (!target || target->health <= 0) {
        if (e.kind == kjfp::hurl && !rock.number && !native_rock_request.event.serial) {
            native_rock_request={e,GetTickCount()+160u};
            try_native_rock(state,player,units);
        }
        gi.Printf("FORCEPLAY67 stage=peer_request cast=%u target=%08x kind=%u reason=body_missing_or_dead\n",
                  unsigned(e.cast),unsigned(e.target),unsigned(e.kind));
        return true;
    }
    vec3_t up = {0, 0, 1}, feet;
    VectorCopy(target->currentOrigin, feet);
    feet[2] += target->mins[2] + 1.f;
    if (e.kind == kjfp::repulse && target == player) {
        const float radius = ff01::value(e.tier) == 17 ? 4.f : 6.f;
        trace_t ground{};
        vec3_t start,end;
        VectorMA(feet,.25f*units,up,start);
        VectorMA(feet,-1.5f*units,up,end);
        gi.trace(&ground,start,nullptr,nullptr,end,player->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
        if(ground.startsolid||ground.allsolid||ground.fraction>=1.f){
            gi.Printf("FORCEPLAY67 stage=repulse_ground cast=%u target=%08x reason=floor_unavailable\n",unsigned(e.cast),unsigned(e.target));
            return true;
        }
        VectorMA(ground.endpos,1.f,up,feet);
        visible_sample(e,0,forcevisible139::repulse,feet,ground.plane.normal,units,radius,true);
        forcevfx05_repulse(feet,ground.plane.normal,radius*units,e);
#ifdef FORCEFIX01_RENDER_RING
        CG_KJRepulseImpact(feet, radius * units);
#endif
        gi.Printf("FORCEPLAY67 stage=repulse_ground cast=%u target=%08x radius_m=%.2f at=%.2f,%.2f,%.2f\n",
                  unsigned(e.cast),unsigned(e.target),double(radius),double(feet[0]),double(feet[1]),double(feet[2]));
        return true;
    }
    if (e.kind == ff01::Destruction) {
        const unsigned stage = ff01::value(e.tier) - 32;
        if ((stage != 3 && target != player) ||
            (target != player && !KJA_CompOpponents(player, target))) return true;
        const float metres = .1f * ff01::ticket(e.tier);
        CG_ForceDestStage(e.cast, stage, feet, metres * units);
        gi.Printf("FORCEDEST01 phase=ja_effect cast=%u stage=%u anchor=%08x radius_m=%.1f\n",
                  unsigned(e.cast), stage, unsigned(e.target), double(metres));
        return true;
    }
    if (target == player || !KJA_CompOpponents(player, target)) {
        gi.Printf("FORCEPLAY67 stage=peer_request cast=%u target=%08x kind=%u reason=target_not_opponent\n",
                  unsigned(e.cast),unsigned(e.target),unsigned(e.kind));
        return true;
    }
    if (e.kind == kjfp::hurl) {
        start_rock(e, generation, player, units);
        return true;
    }
    if (target->flags & FL_NO_KNOCKBACK || motions[slot].event.serial) {
        if(e.kind==kjfp::pull)
            gi.Printf("CASTCONTROL241 pull skip cast=%u target=%08x gen=%u reason=%s\n",
                unsigned(e.cast),unsigned(e.target),generation,
                (target->flags&FL_NO_KNOCKBACK)?"no_knockback":"motion_busy");
        if(e.kind==kjfp::slam)gi.Printf("FORCEPLAY67 stage=slam_victim cast=%u target=%08x reason=%s\n",
            unsigned(e.cast),unsigned(e.target),(target->flags&FL_NO_KNOCKBACK)?"no_knockback":"motion_busy");
        return true;
    }
    Motion next;
    next.event = e;
    next.generation = generation;
    next.began = next.pull_last = level.time;
    next.start_z = target->currentOrigin[2];
    vec3_t horizontal;
    VectorSubtract(target->currentOrigin, player->currentOrigin, horizontal);
    horizontal[2] = 0.f;
    next.gap = VectorLength(horizontal) / units;
    motions[slot] = next;
    return true;
}
}

uint32_t KJA_AnimwireSlamFlags(int slot,uint32_t actor,uint32_t generation,uint32_t epoch) {
    if (slot<0||slot>=int(KJA_NPC_SLOTS)) return 0;
    const auto& m=ff01_sp::motions[slot];
    if (!m.event.serial||m.event.target!=actor||m.generation!=generation||m.epoch!=epoch||
        level.time-ff01_sp::last_time>150||level.time<ff01_sp::last_time) return 0;
    return kja_animwire01::slamBits(m.slam);
}

uint32_t KJA_Animwire02Serial(int slot){
    return slot>=0 && slot<int(KJA_NPC_SLOTS) ? ff01_sp::motions[slot].event.serial : 0;
}
