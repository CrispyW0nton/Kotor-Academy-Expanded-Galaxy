// GPL-2.0-only. Included once by NPC185, after the creature glue.
// MESHCOLL02 surface v002 = v001 + TOPSTAB13M v001 (Claude 2026-11-14), director after 13l: "Jumping on top of larger creatures and
// stabbing them on the back still doesn't feel as smooth as it could be." Measured: support needed a centre ray within +-8 cm (2.9 %
// of the borhek's resting spots, proof 1), the held path a centre-ray contact every 300 ms, and the stock stab-down lunge moved the
// rider 2.5 m. A1 (kja_footing02): Pmove's own ground contact on this actor (its ground trace stood on the actor and groundEntityNum
// is the actor) admits and refreshes support at the highest walkable point of that actor under the player's support polygon (the
// box bottom face, never an expanded corner; a steep face above it refuses; at least max(.5, .30*hull_h) above the root), still
// through the RIDE13J full-box + path placement. A2 (kja_ride_size): rider tolerances from the row ride_size (default = scale); the
// warned-shake floor from the row rider_ms (default 8 s). B (kja_ride_settle): landing on a creature from the air keeps 35 % of the
// horizontal velocity and halves the move input for 250 ms. C (kja_ride_hold): see MESHCOLLF v002. Root: while a creature top-stab
// of TOPSTAB13M runs, the stock stab-down forward move / speed is zeroed (carry still applies). H: stamped stabs waive the minimum
// ride of the warned shake (KJA_MeshShakeHaste), the 1.2 s tell stays.
// TOPSTAB13M v002 (review v001 fixes): M3 the RIDE13J intent "no support from an expanded box corner over empty space" restated for
// A1: besides the walkable top under the box footprint, a surface of the SAME actor must lie under the box centre within
// max(f_z, 0.75 m) (any normal), for acquisition and the held path; otherwise "support_refused reason=centre_off_actor". S6 the
// footing02 / support_refused lines print on change only. S3 a push from the ridden creature that leaves no walkable skin under the
// rider re-snaps him onto his carried support anchor (bounded, full box + path checked) before any unseat.
#include "kja_mesh_surface_game_MESHCOLL02_v001.h"
#include "kja_topstab_core_TOPSTAB13M_v001.h"
#include "kja_topstab_core_TOPSTAB13N_v001.h" // TOPSTAB13N v001
#include "kja_mesh_surface_wire_MESHCOLL02_v001.h"
#include "kja_mesh_motion_core_MESHCOLL02_v001.h"
#include "kja_mesh_runtime_MESHCOLLD_v001.h"
namespace kja_ms_game {
namespace W=kja_ms_wire;namespace C=kja_cr02_game;
using kja_mesh::V;using kja_mesh::Hit;
// Separate charged work. CLAUDEFIX12R: doubled with the triangle limit (ceiling 131,072 tests per JA frame), so a 4,783-triangle
// body keeps the head-room per query that a 2,400-triangle body had.
constexpr unsigned TestCaps[4]={65536,16384,32768,16384};
uint32_t channel=W::Stand;
unsigned channel_index(){return channel==W::Carry?1:channel==W::Hit?2:channel==W::Camera?3:0;}
const char* channel_name(){return channel==0?"stream":channel==W::Carry?"carry":channel==W::Hit?"hit":channel==W::Camera?"camera":"stand";}
struct Channel {uint32_t old;Channel(uint32_t f):old(channel){channel=f;}~Channel(){channel=old;}};
kja_mc3::Policy policy; kja_mc3::Cadence cadence;
uint32_t slow_us=66667;uint64_t rejection_at[W::Actors][kja_mc3::Count]{};
struct Rate {std::string reason;uint32_t id=0,gate=0;uint64_t next=0;};Rate rates[64];
cvar_t* cvMeshcollf=nullptr;
bool f_on(){
    if(!cvMeshcollf){cvMeshcollf=gi.cvar("kja_meshcollf","1",0);gi.Printf("MESHCOLLF config v001 enabled=%d repair_passes=16 repair_scale_m=1.25 foot_xy_scale_m=.40 foot_z_scale_m=.30 grace_ms=300..800 shake_min_ms=8000 shake_tell_ms=1200 recovery_tests=262144\n",cvMeshcollf?cvMeshcollf->integer:1);}
    return !cvMeshcollf||cvMeshcollf->integer!=0;
}
struct Entry {
    uint32_t id=0,gen=0,owner=0,topology=0,serial=0,used_motion=0;
    uint64_t qpc=0;int entity=ENTITYNUM_NONE,proxy=ENTITYNUM_NONE;bool valid=false;uint32_t disabled=0,model=0;
    kja_mc3::Route route;V origin{},root_delta{};uint64_t previous_qpc=0,retired_at=0;bool teleport=false,paused_hold=false;
    kja_mesh::Surface surface;std::vector<V> old;std::vector<kja_mesh::Bounds> old_bounds;float motion=0,scale=1,ride_speed=0;
    float hull_h=2; // TOPSTAB13M/13N: row hull height (back floor)
};
static char support_class[]="kja_mesh_support";
W::Mapping map;W::Config config{};W::Peer peer{};W::Sample scratch{};Entry entries[W::Actors];
uint64_t cookie=0,query_ticks=0,stream_ticks=0,log_at=0,carry_at=0;
unsigned tests[4]{},queries=0;int frame_time=-1,cost_frames=0;bool in_move=false;int skip_entity=ENTITYNUM_NONE;
struct Support {
    bool valid=false;uint32_t id=0,gen=0,owner=0,topology=0,triangle=0,serial=0;
    int entity=ENTITYNUM_NONE;float u=0,v=0;V point{},safe{};uint64_t qpc=0,refused_since=0;bool teleport_pending=false;const char* refused_reason="-";
    uint64_t since=0,contact_at=0,held_at=0;float carried_m=0;
    float clearance=0; // RIDE13J: collider-qualified height above the center-ray anchor, metres
} support;
uint64_t no_land_before=0,shake_tell_at=0;bool waiting_surface=false;V wait_origin{};
bool f_hold_command=false;int f_previous_pm=0;
// TOPSTAB13M v001 state and switches (cvars, default 1; 0 = the v001 behaviour of that item).
struct GroundCapture{bool valid=false;int entity=ENTITYNUM_NONE;uint32_t id=0,triangle=0;unsigned move=0;float normal_z=0;} ground_capture;
unsigned move_serial=0;uint32_t ts13_haste_id=0;uint64_t ts13_settle_until=0,ts13_refused_at=0;bool ts13_air=false,ts13_pm_valid=false;V ts13_pm_from{};
// v002 S6: support_refused on change of (actor, reason) only (and at most 4 per second); centre gap of the last A1 placement (M3).
uint32_t ts13_ref_id=0;const char* ts13_ref_why="";float ts13_centre_gap=0;bool ts13_a1_logged=false;
constexpr float Ts13CentreDropM=.75f; // M3: the box centre must have this actor's skin within max(f_z, 0.75 m) below the feet
cvar_t *cvFooting02=nullptr,*cvSettle=nullptr,*cvRideHold=nullptr,*cvLimb=nullptr;
void ts13_cvars(){
    if(cvFooting02)return;cvFooting02=gi.cvar("kja_footing02","1",0);cvSettle=gi.cvar("kja_ride_settle","1",0);cvRideHold=gi.cvar("kja_ride_hold","1",0);
    cvLimb=gi.cvar("kja_limbpush","1",0);
    gi.Printf("TOPSTAB13M mesh config v002 footing02=%d settle=%d ride_hold=%d limb_push=%d ride_size=off(13n) support=pmove_contact_under_footprint+centre_on_actor(max(f_z,.75)) back_floor=max(.5,.30*hull_h) settle_vel=.35 settle_ms=250 lift_cap_m=.45 shove_cap_mps=6 resnap_cap_m=.60 resnap_anchor=1 ground_exit_order=lateral,up_capped,repair,horizontal_fan,world_floor,lift\n",
        cvFooting02->integer,cvSettle->integer,cvRideHold->integer,cvLimb->integer);
}
bool ts13_limb_on(){ts13_cvars();return f_on()&&cvLimb->integer!=0;}
// TOPSTAB13N v001 (Claude 2026-11-14). 13m: on the zakkeg the rider stood on the back for seconds with Pmove airborne (moving-triangle
// pushes) or on its skin entity, and support never came (centre ray +-8 cm only; TOPSTAB13M A1 needed Pmove ground). kja_footing13n:
// the footprint top of the actor (exact box bottom, never expanded) admits a landing within [top-0.10, top+0.12] m in the pre AND post
// move, without Pmove ground, when the support polygon (>= 1 of 5 inner probes) is over this actor's skin; a box resting only on its rim
// slides inward 1.5 m/s for at most 0.6 s (kja_topstab13n_settle). kja_topstab13n_lock: from a creature top-stab's first stab to its
// chain end the rider is re-placed every move on the support anchor (triangle frame, upright, world-clipped), velocity / input zeroed,
// grace timers refreshed, no throw-off; safe exits on any invalid anchor. kja_topstab13n_fp_view: in first person the view pitch eases
// to kja_topstab13n_fp_pitch (150 ms), holds, and eases back to the player's pitch after the lock (250 ms); yaw never changes.
cvar_t *cvFooting13n=nullptr,*cvLock13n=nullptr,*cvFp13n=nullptr,*cvFpPitch13n=nullptr,*cvSettle13n=nullptr,*cvThird13n=nullptr;
kja_ts13n::Lock ts13n_lock;int ts13n_fp_start=0,ts13n_fp_end=0;float ts13n_fp_own=0,ts13n_fp_from=0,ts13n_fp_last=0;bool ts13n_fp_in=false,ts13n_fp_out=false;
uint32_t ts13n_edge_id=0;uint64_t ts13n_edge_until=0;V ts13n_edge_dir{};bool ts13n_edge_logged=false;const char* ts13n_source="centre_ray";
void ts13n_cvars(){
    if(cvFooting13n)return;cvFooting13n=gi.cvar("kja_footing13n","1",0);cvLock13n=gi.cvar("kja_topstab13n_lock","1",0);cvFp13n=gi.cvar("kja_topstab13n_fp_view","1",0);
    cvFpPitch13n=gi.cvar("kja_topstab13n_fp_pitch","50",0);cvSettle13n=gi.cvar("kja_topstab13n_settle","1",0);cvThird13n=gi.cvar("cg_thirdPerson","0",0);
    gi.Printf("TOPSTAB13N mesh config v001 footing13n=%d window_m=-%.2f..+%.2f rise_ups=%.0f probes=%d_of_5(frac=%.2f drop_m=max(f_z,%.2f)) settle=%d(%.1fmps,%dms) lock=%d fp_view=%d fp_pitch=%.0f in_ms=%d out_ms=%d\n",
        cvFooting13n->integer,kja_ts13n::Above,kja_ts13n::Below,kja_ts13n::RiseUps,kja_ts13n::NeedProbes,kja_ts13n::ProbeFrac,kja_ts13n::DropM,cvSettle13n->integer,kja_ts13n::SettleMps,kja_ts13n::SettleMs,
        cvLock13n->integer,cvFp13n->integer,cvFpPitch13n->value,kja_ts13n::InMs,kja_ts13n::OutMs);
}
bool ts13n_footing_on(){ts13n_cvars();return cvFooting13n->integer!=0;}
void ts13n_edge(const Entry& e,V centre); // defined before pre()
void ts13n_lock_end(const char* why){
    if(!ts13n_lock.on)return;
    gi.Printf("TOPSTAB13N lock end id=%08x reason=%s ms=%llu max_reanchor_m=%.3f world_clipped=%d\n",ts13n_lock.id,why,(W::now()-ts13n_lock.since)*1000/W::frequency(),ts13n_lock.max_err,ts13n_lock.clipped);
    ts13n_lock=kja_ts13n::Lock{};
    if(ts13n_fp_in){ts13n_fp_in=false;ts13n_fp_out=true;ts13n_fp_end=level.time;ts13n_fp_from=ts13n_fp_last;}
}
float f_xy(const Entry* e){return f_on()&&e?std::min(1.6f,.40f*e->scale+.08f*e->ride_speed):.25f;}
float f_z(const Entry* e){return f_on()&&e?std::min(1.2f,.30f*e->scale+.06f*e->ride_speed):.20f;}
uint64_t f_contact_ticks(){
    for(const auto& e:entries)if(e.id==support.id&&f_on())return uint64_t(std::min(800.f,300.f*e.scale+std::min(200.f,12.f*e.ride_speed)))*W::frequency()/1000;
    return W::frequency()/5;
}
bool f_lease(const Entry& e){
    if(!f_on()||!support.valid||support.id!=e.id||!(config.flags&W::RouteKeep)||!e.valid||!e.model||config.cookie!=cookie||!C::glue.haveK2||config.area!=C::glue.k2.area_id||e.route.key.session!=C::glue.E.ja.producer_session)return false;
    if(!kja_mc3::fresh(C::glue.k2.qpc,W::now(),W::frequency(),slow_us,policy.age_frames+policy.leave))return false;
    for(const auto& g:C::glue.k2.grants)if(g.object_id==e.id&&g.state==KJA_CR_G_ARMED)return true;
    return false;
}
bool foot_mode(){return (config.flags&W::FootSupport)!=0;}
bool retire_window(const Entry& e,uint64_t now){return (config.flags&W::RouteKeep)&&e.retired_at&&now>=e.retired_at&&(now-e.retired_at<=kja_mc3::limit(W::frequency(),slow_us,6)||f_lease(e));}
bool same_physical(const kja_mc3::Identity& a,const kja_mc3::Identity& b){return a.cookie==b.cookie&&a.session==b.session&&a.area==b.area&&a.id==b.id&&a.generation==b.generation&&a.owner==b.owner;}
unsigned query_depth=0;
struct QueryCost {
    uint64_t begin=W::now();bool root=query_depth++==0;
    ~QueryCost(){--query_depth;if(root)query_ticks+=W::now()-begin;}
};
V from(const float* p){return {p[0]/metres,p[1]/metres,p[2]/metres};}
void units(V p,float* out){out[0]=p.x*metres;out[1]=p.y*metres;out[2]=p.z*metres;}
float length(V p){return std::sqrt(kja_mesh::dot(p,p));}
bool granted(uint32_t id){
    for(const auto& g:C::glue.k2.grants)if(g.object_id&&(!id||g.object_id==id)&&g.state==KJA_CR_G_ARMED)return true;return false;
}
uint32_t log_target(uint32_t id){if(id)return granted(id)?id:0;if(support.valid)return support.id;for(const auto& g:C::glue.k2.grants)if(g.object_id&&g.state==KJA_CR_G_ARMED)return g.object_id;return 0;}
void fallback(const char* reason,uint32_t id){
    id=log_target(id);if(!id)return;const auto now=W::now();Rate* free=nullptr;
    for(auto& r:rates){if(r.id==id&&r.gate==channel&&r.reason==reason){if(now<r.next)return;r.next=now+W::frequency();gi.Printf("MESHCOLL01 fallback v003 side=JA target=%08x gate=%s reason=%s\n",id,channel_name(),reason);return;}if(r.reason.empty()||now>=r.next)free=&r;}
    if(!free)return;free->reason=reason;free->id=id;free->gate=channel;free->next=now+W::frequency();
    gi.Printf("MESHCOLL01 fallback v003 side=JA target=%08x gate=%s reason=%s\n",id,channel_name(),reason);
}
void retire_entity(Entry& e){
    if(e.entity>0&&e.entity<ENTITYNUM_WORLD&&g_entities[e.entity].inuse&&g_entities[e.entity].classname==support_class)G_FreeEntity(&g_entities[e.entity]);e.entity=ENTITYNUM_NONE;
}
int ground_entity(Entry& e){
    if(e.entity>0&&e.entity<ENTITYNUM_WORLD&&g_entities[e.entity].inuse&&g_entities[e.entity].classname==support_class)return e.entity;
    auto* ent=G_Spawn();if(!ent)return ENTITYNUM_NONE;ent->classname=support_class;ent->svFlags|=SVF_NOCLIENT;ent->contents=0;
    e.entity=ent->s.number;return e.entity;
}
void route_line(Entry& e,bool from,const char* why){
    if(from!=e.route.mesh&&e.id)gi.Printf("MESHCOLL01 route v004 target=%08x from=%s to=%s reason=%s\n",e.id,from?"mesh":"today",e.route.mesh?"mesh":"today",why);
}
bool charge(Entry& e){if(++tests[channel_index()]<=TestCaps[channel_index()])return true;e.disabled|=channel;fallback("triangle_test_budget",e.id);return false;}
void release(const char* reason){
    if(foot_mode()&&support.valid&&(!strcmp(reason,"jump_or_external_release")||!strcmp(reason,"shake_release")))no_land_before=W::now()+W::frequency()/4;
    if(support.valid&&g_entities[0].client&&g_entities[0].client->ps.groundEntityNum==support.entity)g_entities[0].client->ps.groundEntityNum=ENTITYNUM_NONE;
    if(support.valid)gi.Printf("MESHCOLL01 support_lost v003 target=%08x body=%d tri=%u reason=%s cause=%s\n",support.id,support.entity,support.triangle,reason,support.refused_reason);
    if(support.valid)gi.Printf("TOPSTAB13N support id=%08x state=lost why=%s held_ms=%llu locked=%d\n",support.id,reason,(W::now()-support.since)*1000/W::frequency(),int(ts13n_lock.on&&ts13n_lock.id==support.id));
    if(support.valid&&ts13n_lock.on&&ts13n_lock.id==support.id)ts13n_lock_end(reason); // TOPSTAB13N: safe exit through the existing release
    support=Support{};shake_tell_at=0;peer.support_id=peer.support_generation=0;ts13_haste_id=0;ts13_settle_until=0;
}
bool identity(const Entry& e){
    return e.valid&&e.model&&e.entity>0&&e.entity<ENTITYNUM_WORLD&&g_entities[e.entity].inuse&&g_entities[e.entity].classname==support_class;
}
bool usable(const Entry& e,uint32_t flag){
    const auto t=W::now(),f=W::frequency();return !(e.disabled&flag)&&e.route.mesh&&(config.flags&W::Enabled)&&(config.flags&flag)
        &&C::glue.haveK2&&config.cookie==cookie&&config.area==C::glue.k2.area_id
        &&kja_mc3::fresh(config.qpc,t,f,slow_us,policy.age_frames+policy.leave)
        &&kja_mc3::fresh(C::glue.k2.qpc,t,f,slow_us,policy.age_frames+policy.leave)
        &&!(C::glue.k2.flags&KJA_CR_K_PAUSED)&&e.route.retained(t,f,slow_us,policy)&&identity(e);
}
void acknowledge(){
    if(!map.data)return;peer.cookie=cookie;peer.qpc=W::now();peer.session=C::glue.E.ja.producer_session;
    peer.frame_us=cadence.period();peer.epoch=config.epoch;peer.area=config.area;peer.support_id=support.valid?support.id:0;peer.support_generation=support.valid?support.gen:0;
    W::write(map.data->peer,peer);
}
void update(bool fresh){
    Channel streamGate(0);(void)fresh;(void)f_on();if(frame_time==level.time)return;frame_time=level.time;for(auto& n:tests)n=0;queries=0;
    const auto begin=W::now(),freq=W::frequency();cadence.observe(begin,uint32_t(level.time),freq);
    for(auto& e:entries)e.disabled=0;
    W::Config incoming{};
    if(!map.open(false)||!W::read(map.data->config,incoming)||!incoming.cookie){return;}
    policy.age_frames=std::max(2u,std::min(8u,incoming.age_frames));policy.enter=std::max(1u,std::min(8u,incoming.enter));policy.leave=std::max(2u,std::min(8u,incoming.leave));
    slow_us=kja_mc3::slower(incoming.frame_us,cadence.period());
    const bool scope=C::glue.haveK2&&incoming.area==C::glue.k2.area_id;
    const bool live=scope&&(incoming.flags&W::Enabled)&&!(C::glue.k2.flags&KJA_CR_K_PAUSED)
        &&kja_mc3::fresh(incoming.qpc,begin,freq,slow_us,policy.age_frames+policy.leave)
        &&kja_mc3::fresh(C::glue.k2.qpc,begin,freq,slow_us,policy.age_frames+policy.leave);
    config=incoming;
    if(cookie!=config.cookie){release("host_session_changed");for(auto& e:entries){const bool was=e.route.mesh;e.route.mesh=false;route_line(e,was,"host_session_changed");retire_entity(e);e=Entry{};}peer={};cookie=config.cookie;}
    // Always advertise this consumer session, even before the first sample.
    // Admission runs AFTER E.step so bodyIndex sees this very grant.
    acknowledge();
    if(!live&&(config.flags&W::RouteKeep)&&scope&&((config.flags&W::Paused)||(C::glue.k2.flags&KJA_CR_K_PAUSED))){
        // No stale geometry is queried during GUI pause. Resume must supply a
        // newly admitted same-object/model surface; timestamps are not refreshed.
        for(auto& e:entries)if(e.valid)e.paused_hold=true;
        acknowledge();return;
    }
    if(!live){
        for(auto& e:entries){const bool was=e.route.mesh;e.route.miss(policy,true);route_line(e,was,scope?"stream_expired_or_paused":"scope_changed");e.valid=false;}
        if(support.valid){if(g_entities[0].client)g_entities[0].client->ps.groundEntityNum=ENTITYNUM_NONE;release("stream_expired_or_scope_changed");}
        fallback(scope?"stream_expired_or_paused":"epoch_or_area_mismatch",0);return;
    }
    for(unsigned i=0;i<W::Actors;++i){auto& e=entries[i];bool accepted=false,bad_observation=false;
        if(e.paused_hold){e.paused_hold=false;if(!e.retired_at)e.retired_at=begin;}
        e.proxy=ENTITYNUM_NONE;
        for(int j=0;j<int(KJA_CR_SLOTS);++j)if(C::glue.k2.grants[j].object_id==e.id&&e.id&&C::bodyIndex(j)){
            e.proxy=slots[j].number;e.gen=C::glue.k2.grants[j].generation;e.owner=C::glue.k2.grants[j].owner_epoch;
            if(support.valid&&support.id==e.id){support.gen=e.gen;support.owner=e.owner;}}
        if(e.valid&&!identity(e)){const bool was=e.route.mesh;e.route.miss(policy,true);route_line(e,was,"ground_reference_replaced");if(support.valid&&support.id==e.id)release("ground_reference_replaced");retire_entity(e);e=Entry{};}
        if(!W::read(map.data->actors[i],scratch)){bad_observation=true;fallback("torn_sample",e.id);}
        else if(scratch.serial&&scratch.cookie==cookie&&!scratch.id&&!(scratch.flags&W::Ready)){
            if((config.flags&W::RouteKeep)&&e.valid&&!(scratch.flags&W::HardRetire)){
                if(!e.retired_at)e.retired_at=begin;
                if(!retire_window(e,begin)){const bool was=e.route.mesh;e.route.miss(policy,true);route_line(e,was,"native_retire_timeout");if(support.valid&&support.id==e.id)release("native_retire_timeout");retire_entity(e);e=Entry{};}
            }else {const bool was=e.route.mesh;e.route.miss(policy,true);route_line(e,was,"native_actor_retired");if(support.valid&&support.id==e.id)release("native_actor_retired");retire_entity(e);e=Entry{};}
        }
        else if(scratch.serial!=e.serial||scratch.cookie!=cookie){
            int proxy=ENTITYNUM_NONE,jmatch=-1;
            for(int j=0;j<int(KJA_CR_SLOTS);++j)if(C::glue.k2.grants[j].object_id==scratch.id&&scratch.id){jmatch=j;break;}
            // Physics identity belongs to the native object/model. Grant
            // generation and owner remain metadata for combat, never warm-up.
            kja_mc3::Identity liveid{cookie,C::glue.E.ja.producer_session,config.epoch,config.area,scratch.id,scratch.model,0};
            bool body=scratch.model!=0;
            if(jmatch>=0&&C::bodyIndex(jmatch))proxy=slots[jmatch].number;
            const kja_mc3::Header h{{scratch.cookie,scratch.session,scratch.epoch,scratch.area,scratch.id,scratch.model,0},scratch.serial,scratch.native_frame,scratch.topology,scratch.flags==W::Ready?1u:0u,scratch.verts,scratch.tris,scratch.qpc};
            auto why=kja_mc3::admit(h,liveid,body,begin,freq,slow_us,policy);
            if(why==kja_mc3::OK&&e.valid&&(kja_mc3::same(e.route.key,h.key)||((config.flags&W::RouteKeep)&&same_physical(e.route.key,h.key)))&&int32_t(h.frame-e.route.frame)<=0)why=kja_mc3::Frame;
            if(why==kja_mc3::OK){
                bool good=kja_mesh::finite({scratch.origin.x,scratch.origin.y,scratch.origin.z});
                for(unsigned j=0;j<scratch.verts;++j){const auto p=scratch.vertices[j];if(!kja_mesh::finite({p.x,p.y,p.z}))good=false;}
                for(unsigned j=0;j<scratch.tris;++j){const auto& t=scratch.triangles[j];if(t.a>=scratch.verts||t.b>=scratch.verts||t.c>=scratch.verts)good=false;}
                if(!good)why=kja_mc3::Geometry;
            }
            peer.ack[i]={scratch.serial,why==kja_mc3::OK?W::Accepted:W::Refused,uint32_t(why),scratch.native_frame};
            if(why==kja_mc3::OK){
                // Only a new, fully validated surface may rebind a host epoch.
                // Cookie/consumer session/area/object/model/topology stay exact.
                bool same_indices=e.valid&&same_physical(e.route.key,h.key)&&e.surface.vertices.size()==scratch.verts&&e.surface.triangles.size()==scratch.tris;
                for(unsigned j=0;same_indices&&j<scratch.tris;++j){const auto& a=e.surface.triangles[j];const auto& b=scratch.triangles[j];same_indices=a.a==b.a&&a.b==b.b&&a.c==b.c&&a.node==b.node;}
                if((config.flags&W::RouteKeep)&&same_indices&&(!e.retired_at||retire_window(e,begin))){
                    // A producer slot/cache re-acquire may renumber its topology
                    // token. Preserve barycentrics only after the real indexed
                    // topology has matched exactly, never merely by model name.
                    if(f_on()&&e.retired_at&&support.valid&&support.id==e.id)gi.Printf("MESHCOLLF support_rebind target=%08x gap_ms=%llu indexed_topology=matched\n",e.id,(begin-e.retired_at)*1000/freq);
                    e.route.key.epoch=h.key.epoch;e.route.topology=e.topology=h.topology;
                    if(support.valid&&support.id==e.id)support.topology=h.topology;
                }
                if(e.retired_at&&!retire_window(e,begin)){
                    const bool was=e.route.mesh;e.route.miss(policy,true);route_line(e,was,"native_retire_timeout");
                    if(support.valid&&support.id==e.id)release("native_retire_timeout");e.valid=false;
                }
                e.retired_at=0;
                if(f_on()&&jmatch>=0){const int cr=C::glue.T.find_profile(C::glue.k2.grants[jmatch].profile_id);if(cr>=0){const float scale=C::glue.T.cr[size_t(cr)].scale;if(std::isfinite(scale))e.scale=std::max(1.f,std::min(4.f,scale));}}
                if(jmatch>=0){const int cr=C::glue.T.find_profile(C::glue.k2.grants[jmatch].profile_id); // TOPSTAB13M/13N: hull height (back floor)
                    if(cr>=0){const auto& row=C::glue.T.cr[size_t(cr)];e.hull_h=std::isfinite(row.hull_h)?row.hull_h:2.f;}}
                bool same=e.valid&&kja_mc3::same(e.route.key,h.key)&&e.topology==h.topology&&e.surface.vertices.size()==scratch.verts&&e.surface.triangles.size()==scratch.tris&&scratch.qpc>e.qpc;
                for(unsigned j=0;same&&j<scratch.tris;++j){const auto& a=e.surface.triangles[j];const auto& b=scratch.triangles[j];same=a.a==b.a&&a.b==b.b&&a.c==b.c&&a.node==b.node;}
                if(same)e.old=e.surface.vertices;else{e.old.clear();if(support.valid&&support.id==e.id)release("topology_or_identity_changed");}
                const V root{scratch.origin.x,scratch.origin.y,scratch.origin.z};e.root_delta=same?root-e.origin:V{};
                e.previous_qpc=e.qpc;e.teleport=same&&kja_mc4::root_teleport(length(e.root_delta),double(scratch.qpc-e.qpc)/freq);
                e.surface.vertices.resize(scratch.verts);e.surface.triangles.resize(scratch.tris);e.motion=0;
                for(unsigned j=0;j<scratch.verts;++j){const auto p=scratch.vertices[j];e.surface.vertices[j]={p.x,p.y,p.z};if(same)e.motion=std::max(e.motion,length(e.surface.vertices[j]-e.old[j]));}
                // Large limb/root motion does not revoke a valid static surface.
                // Carry checks only its own barycentric displacement below.
                for(unsigned j=0;j<scratch.tris;++j){const auto t=scratch.triangles[j];e.surface.triangles[j]={t.a,t.b,t.c,t.node};}
                if(same)e.surface.refit();else e.surface.rebuild();
                e.old_bounds.resize(e.surface.branches.size());
                for(size_t k=e.surface.branches.size();k-->0;){const auto& b=e.surface.branches[k];kja_mesh::Bounds box;
                    if(same&&b.count){for(unsigned j=b.begin;j<b.begin+b.count;++j){const auto& t=e.surface.triangles[e.surface.order[j]];box.add(e.old[t.a]);box.add(e.old[t.b]);box.add(e.old[t.c]);}}
                    else if(same){box.add(e.old_bounds[b.left].lo);box.add(e.old_bounds[b.left].hi);box.add(e.old_bounds[b.right].lo);box.add(e.old_bounds[b.right].hi);}
                    else box=b.bounds;e.old_bounds[k]=box;
                }
                e.id=scratch.id;e.gen=scratch.generation;e.owner=scratch.owner;e.topology=scratch.topology;e.serial=scratch.serial;
                e.qpc=scratch.qpc;e.model=scratch.model;e.proxy=proxy;e.origin=root;e.valid=ground_entity(e)!=ENTITYNUM_NONE;
                if(!e.valid){fallback("ground_reference_capacity",e.id);continue;}
                if(support.valid&&support.id==e.id){support.gen=e.gen;support.owner=e.owner;support.entity=e.entity;}
                const bool was=e.route.mesh;
                if(e.route.qpc&&(!kja_mc3::same(e.route.key,h.key)||e.route.topology!=h.topology)){e.route.miss(policy,true);route_line(e,was,"object_model_or_topology_changed");e.route.reset(h.key);}
                const bool before=e.route.mesh;e.route.accept(h,policy);route_line(e,before,"good_samples");accepted=true;
                // Late/refused samples retain the preceding admitted triangles; no extrapolated skin.
            }else if(why!=kja_mc3::Empty){bad_observation=true;fallback(kja_mc3::reason(why),scratch.id);
                if(granted(scratch.id)&&begin>=rejection_at[i][why]){rejection_at[i][why]=begin+freq;
                    gi.Printf("MESHCOLL01 reject v004 target=%08x reason=%s sample_cookie=%llu live_cookie=%llu sample_session=%u live_session=%u sample_epoch=%u live_epoch=%u sample_area=%u live_area=%u sample_id=%08x live_id=%08x sample_model=%08x live_model=%08x grant_generation=%u grant_owner=%u serial=%u native_frame=%u topology=%u body=%d age_us=%llu slow_us=%u age_frames=%u\n",
                        scratch.id,kja_mc3::reason(why),scratch.cookie,liveid.cookie,scratch.session,liveid.session,scratch.epoch,liveid.epoch,scratch.area,liveid.area,scratch.id,liveid.id,scratch.model,liveid.generation,scratch.generation,scratch.owner,scratch.serial,scratch.native_frame,scratch.topology,int(body),begin>=scratch.qpc?(begin-scratch.qpc)*1000000/freq:0,slow_us,policy.age_frames);}
            }
        }
        // One bad observation per JA frame, never one per trace/camera call.
        // A single late/torn/refused packet retains the last good triangles.
        // Keep the physical rider lease through a same-object reload. Stale
        // geometry still fails usable(); pre() holds without querying it.
        if(!accepted&&f_lease(e)&&!e.route.retained(begin,freq,slow_us,policy)&&!e.retired_at){
            e.retired_at=begin;gi.Printf("MESHCOLLF support_wait target=%08x stale_geometry=1 physics_lease=armed\n",e.id);
        }
        if(!accepted&&e.valid&&!retire_window(e,begin)){const bool was=e.route.mesh;
            if(!e.route.retained(begin,freq,slow_us,policy)){e.route.miss(policy,true);e.valid=false;}
            else if(bad_observation||!kja_mc3::fresh(e.qpc,begin,freq,slow_us,policy.age_frames))e.route.miss(policy);
            route_line(e,was,"last_good_expired");}
    }
    acknowledge();stream_ticks+=W::now()-begin;
    if(++cost_frames>=600){gi.Printf("MESHCOLL01 cost v003 side=JA frames=%d stream_ms_per_frame=%.4f query_ms_per_frame=%.4f slow_us=%u test_caps=65536,16384,32768,16384\n",cost_frames,double(stream_ticks)*1000/freq/cost_frames,double(query_ticks)*1000/freq/cost_frames,slow_us);cost_frames=0;stream_ticks=query_ticks=0;}
}
// Broad phase uses refitted current and old node bounds in the carried frame.
// Only overlapping leaf triangles are charged to the query channel.
template<class F> bool each(Entry& e,kja_mesh::Bounds box,bool moving,F visit,V history_shift={},const V* ray_a=nullptr,const V* ray_b=nullptr){
    if(e.surface.branches.empty())return true;uint32_t stack[64]{},n=1;
    while(n){const auto index=stack[--n];const auto& branch=e.surface.branches[index];auto bounds=branch.bounds;
        if(moving&&!e.old.empty()&&index<e.old_bounds.size()){bounds.add(e.old_bounds[index].lo+history_shift);bounds.add(e.old_bounds[index].hi+history_shift);}
        if(!kja_mesh::overlap(box.lo,box.hi,bounds.lo,bounds.hi)||(ray_a&&!kja_mesh::segment_bounds(*ray_a,*ray_b,bounds)))continue;
        if(!branch.count){if(n+2>64){e.disabled|=channel;fallback("query_stack_cap",e.id);return false;}stack[n++]=branch.left;stack[n++]=branch.right;continue;}
        for(unsigned i=branch.begin;i<branch.begin+branch.count;++i){const unsigned ti=e.surface.order[i];const auto& t=e.surface.triangles[ti];
            const V a=e.surface.vertices[t.a],b=e.surface.vertices[t.b],c=e.surface.vertices[t.c];kja_mesh::Bounds tri;tri.add(a);tri.add(b);tri.add(c);
            if(moving&&!e.old.empty()){tri.add(e.old[t.a]+history_shift);tri.add(e.old[t.b]+history_shift);tri.add(e.old[t.c]+history_shift);}
            if(!kja_mesh::overlap(box.lo,box.hi,tri.lo,tri.hi)||(ray_a&&!kja_mesh::segment_bounds(*ray_a,*ray_b,tri)))continue;
            if(!charge(e))return false;if(!visit(ti,t,a,b,c))return true;
        }
    }return true;
}
Hit nearest_surface(Entry& e,V p){
    Hit best;float distance=1e30f;if(e.surface.branches.empty())return best;uint32_t stack[64]{},n=1;
    while(n){const auto& branch=e.surface.branches[stack[--n]];
        if(kja_mesh::bounds_distance2(p,branch.bounds)>distance)continue;
        if(!branch.count){if(n+2>64){e.disabled|=channel;fallback("query_stack_cap",e.id);return {};}
            const auto l=branch.left,r=branch.right;const bool left_first=kja_mesh::bounds_distance2(p,e.surface.branches[l].bounds)<kja_mesh::bounds_distance2(p,e.surface.branches[r].bounds);
            stack[n++]=left_first?r:l;stack[n++]=left_first?l:r;continue;}
        for(unsigned i=branch.begin;i<branch.begin+branch.count;++i){const auto ti=e.surface.order[i];const auto& t=e.surface.triangles[ti];const V a=e.surface.vertices[t.a],b=e.surface.vertices[t.b],c=e.surface.vertices[t.c];
            kja_mesh::Bounds box;box.add(a);box.add(b);box.add(c);if(kja_mesh::bounds_distance2(p,box)>distance)continue;
            if(!charge(e))return {};const V q=kja_mesh::closest(p,a,b,c),normal=kja_mesh::unit(kja_mesh::cross(b-a,c-a));const float d=kja_mesh::dot(q-p,q-p);
            if(d<distance&&kja_mesh::dot(normal,normal)>.5f){distance=d;best.hit=true;best.point=q;best.normal=normal;best.triangle=ti;best.node=t.node;}
        }
    }return best;
}
Hit sweep(Entry& e,V start,V end,V half){
    Hit best;kja_mesh::Bounds box;const V pad{kja_ms::Skin,kja_ms::Skin,kja_ms::Skin};const V expanded=half+pad;
    box.add(start-expanded);box.add(start+expanded);box.add(end-expanded);box.add(end+expanded);
    each(e,box,false,[&](unsigned ti,const kja_mesh::Triangle& t,V a,V b,V c){
        auto h=kja_mesh::swept_box(start,end,expanded,a,b,c);if(!h.hit)return true;
        V face=kja_mesh::unit(kja_mesh::cross(b-a,c-a)),d=end-start;
        if(kja_mesh::dot(face,start-(a+b+c)*(1.f/3))<0)face=face*-1;
        const bool strict=kja_ms::repair_box(start,half,V{start.x,start.y,start.z+.01f},a,b,c).overlap;
        if(h.t<=1e-6f&&!strict){if(kja_mesh::dot(d,face)>=-1e-8f)return true;h.startsolid=false;}
        // Ground slope uses the triangle face, so a steep face's AABB bevel
        // cannot manufacture a standable ledge. PM_GroundTrace owns .7 slope.
        if(d.z<0&&std::fabs(d.x)+std::fabs(d.y)<.01f)h.normal=face;
        h.normal=kja_mesh::unit(h.normal);h.triangle=ti;h.node=t.node;
        h.point=kja_mesh::closest(start+d*h.t,a,b,c);kja_mesh::barycentric(h,a,b,c);
        if(!best.hit||h.t<best.t)best=h;return true;});
    return (e.disabled&channel)?Hit{}:best;
}
// Only player movement queries suppress admitted proxy volumes, transactionally
// for this one engine call. NPC navigation, shots, sabers and lifecycle keep them.
void base_trace(trace_t* tr,const float* a,const float* mins,const float* maxs,const float* b,int pass,int mask,EG2_Collision g2,int lod){
    gentity_t* hidden[W::Actors]{};unsigned count=0;
    for(auto& e:entries)if((usable(e,channel)||(foot_mode()&&support.valid&&support.id==e.id&&(usable(e,W::Carry)||(waiting_surface&&identity(e)&&(retire_window(e,W::now())||(config.flags&W::Paused)||(C::glue.k2.flags&KJA_CR_K_PAUSED))))))&&e.proxy>0&&e.proxy<ENTITYNUM_WORLD&&g_entities[e.proxy].inuse){hidden[count++]=&g_entities[e.proxy];gi.unlinkentity(hidden[count-1]);}
    gi.trace(tr,a,mins,maxs,b,pass,mask,g2,lod);
    for(unsigned i=0;i<count;++i)gi.linkentity(hidden[i]);
}
bool rw13n_ground(trace_t* out,Entry& e,const float* mins); // RIDEWALK13N (3), defined before mesh_footing
void trace(trace_t* out,const float* a,const float* mins,const float* maxs,const float* b,int pass,int mask,EG2_Collision g2,int lod){
    if(!in_move||pass!=0||!(mask&(CONTENTS_BODY|CONTENTS_SOLID|CONTENTS_PLAYERCLIP))){gi.trace(out,a,mins,maxs,b,pass,mask,g2,lod);return;}
    QueryCost cost;++queries;
    V lo=mins?from(mins):V{},hi=maxs?from(maxs):V{},offset=(lo+hi)*.5f,half=(hi-lo)*.5f;
    Hit best;Entry* target=nullptr;
    for(auto& e:entries)if(e.entity!=skip_entity&&usable(e,channel)){
        const auto h=sweep(e,from(a)+offset,from(b)+offset,half);
        if(h.hit&&(!best.hit||h.startsolid||(!best.startsolid&&h.t<best.t))){best=h;target=&e;}}
    // Budget/refusal is known BEFORE removing a proxy. Disabled actors stay in
    // the ordinary engine trace, including the query which exhausted the cap.
    base_trace(out,a,mins,maxs,b,pass,mask,g2,lod);
    // Freshness admitted the surface at this query's start. Keep that result
    // for this engine call even if its retention deadline passes during the trace;
    // dropping it after suppressing the volume would create a one-query hole.
    if(target&&!(target->disabled&channel)&&identity(*target)&&best.hit&&(best.startsolid||(!out->startsolid&&!out->allsolid&&best.t<out->fraction))){
        trace_t result{};result.fraction=best.t;result.startsolid=best.startsolid?qtrue:qfalse;result.allsolid=result.startsolid;
        for(unsigned j=0;j<3;++j)result.endpos[j]=a[j]+(b[j]-a[j])*best.t;
        result.entityNum=target->entity;result.contents=CONTENTS_BODY;
        result.plane.normal[0]=best.normal.x;result.plane.normal[1]=best.normal.y;result.plane.normal[2]=best.normal.z;
        result.plane.dist=DotProduct(result.endpos,result.plane.normal);result.plane.type=3;
        for(unsigned j=0;j<3;++j)if(result.plane.normal[j]<0)result.plane.signbits|=1<<j;
        *out=result;
        // TOPSTAB13M A1: PM_GroundTrace (0.25 u straight down) stood on this actor's skin in this very move.
        if(a[0]==b[0]&&a[1]==b[1]&&b[2]<a[2]&&a[2]-b[2]<=.5f)ground_capture={true,target->entity,target->id,best.triangle,move_serial,best.normal.z};
        if(a[0]==b[0]&&a[1]==b[1]&&b[2]<a[2]&&a[2]-b[2]<=.5f&&out->plane.normal[2]<.7f)rw13n_ground(out,*target,mins); // RIDEWALK13N (3): supported rider on a small ridge
    }
}
Entry* supported(){for(auto& e:entries)if(e.id==support.id&&e.gen==support.gen&&e.owner==support.owner&&e.topology==support.topology&&usable(e,W::Carry))return &e;return nullptr;}
bool repair(V origin,V offset,V half,V safe,V& out,uint32_t flag,
            int clipmask=CONTENTS_SOLID|CONTENTS_TERRAIN|CONTENTS_PLAYERCLIP){
    V candidate=origin;const V strict_half{std::max(0.f,half.x-.0001f),std::max(0.f,half.y-.0001f),std::max(0.f,half.z-.0001f)};
    for(unsigned pass=0;pass<6;++pass){bool found=false;V delta{};float best=1e30f;
        for(auto& e:entries)if(usable(e,flag)){kja_mesh::Bounds box;box.add(candidate+offset-half);box.add(candidate+offset+half);
            each(e,box,false,[&](unsigned,const kja_mesh::Triangle&,V a,V b,V c){
                auto r=kja_ms::repair_box(candidate+offset,strict_half,safe+offset,a,b,c);
                if(r.overlap&&r.depth<best){best=r.depth;delta=r.delta;found=true;}return true;});if(e.disabled&channel)return false;}
        if(!found){out=candidate;return true;}
        const V step=delta+kja_mesh::unit(delta)*kja_ms::Skin;candidate=candidate+step;
        if(length(candidate-origin)>kja_ms::MaxRepair)return false;
        vec3_t s,t,lo,hi;units(origin,s);units(candidate,t);units(offset-half,lo);units(offset+half,hi);trace_t tr;
        // Repair movement is world-clipped; penetrating triangles are resolved
        // by the bounded endpoint loop, never ignored in the final position.
        base_trace(&tr,s,lo,hi,t,0,clipmask,G2_NOCOLLIDE,0);
        if(tr.startsolid||tr.allsolid||tr.fraction<1)return false;
    }return false;
}
// Three non-axis-aligned finite rays; merge shared-edge coincidences. A
// majority inside result refuses an unqualified enclosed starting position.
// This is a recovery guard, not a watertightness claim for arbitrary MDLs.
bool inside(Entry& e,V p){
    if(e.surface.branches.empty())return false;const auto& box=e.surface.branches[0].bounds;
    if(!kja_mesh::overlap(p,p,box.lo,box.hi))return false;
    const V dirs[3]={{1,.173f,.319f},{.237f,1,.113f},{.181f,.293f,1}};unsigned votes=0;
    for(V d:dirs){const V end=p+d*128.f;kja_mesh::Bounds q;q.add(p);q.add(end);std::vector<float> hits;
        each(e,q,false,[&](unsigned,const kja_mesh::Triangle&,V a,V b,V c){auto h=kja_mesh::segment(p,end,a,b,c);if(h.hit&&h.t>1e-7f)hits.push_back(h.t);return true;},{},&p,&end);
        if(e.disabled&channel)return true;std::sort(hits.begin(),hits.end());unsigned count=0;float last=-1;
        for(float t:hits)if(t-last>1e-6f){++count;last=t;}
        votes+=count&1;
    }return votes>=2;
}
bool ts13_resnap(pmove_t*,Entry&,float); // TOPSTAB13M C, defined after mesh_footing
void ts13_limb_line(const Entry& e,float push,float moved,float lift,float shove){
    static uint64_t next=0;const auto now=W::now();if(now<next)return;next=now+W::frequency()/4;
    gi.Printf("MESHCOLLF limb_push v002 target=%08x push_m=%.3f moved_m=%.3f lift_m=%.3f shove_mps=%.2f grounded=1 raw_step=0\n",e.id,push,moved,lift,shove);
}
#include "kja_mesh_recovery_MESHCOLLF_v001.inl" // TOPSTAB13M/13N changes are edits of this file
// Support is sampled directly under the feet, not from the first triangle
// touched by an expanded box corner. No barycentric clamp or inward nudge.
Hit foot_contact(Entry& e,V feet,float reach,float up=.04f,bool walkable_only=true){
    Hit best;const V a=feet+V{0,0,up},b=feet-V{0,0,reach};kja_mesh::Bounds box;box.add(a);box.add(b);
    each(e,box,false,[&](unsigned ti,const kja_mesh::Triangle& t,V x,V y,V z){
        auto h=kja_mesh::segment(a,b,x,y,z);if(!h.hit)return true;
        h.normal=kja_mesh::unit(kja_mesh::cross(y-x,z-x));if(h.normal.z<0)h.normal=h.normal*-1;
        if((!walkable_only||h.normal.z>=.7f)&&(!best.hit||h.t<best.t)){best=h;best.triangle=ti;best.node=t.node;}return true;});return best;
}
// TOPSTAB13M A1: the highest walkable point of this actor under the player's support polygon (the box bottom face), within
// [feet-reach, feet+up]. A steep face rising above it under the same footprint refuses: the box rests on the steep face there.
Hit footprint_contact(Entry& e,V centre,V half,V feet,float reach,float up,const char** why){
    Hit best;float steep=-1e30f;kja_mesh::Bounds box;box.add(V{centre.x-half.x,centre.y-half.y,feet.z-reach});box.add(V{centre.x+half.x,centre.y+half.y,feet.z+up});
    each(e,box,false,[&](unsigned ti,const kja_mesh::Triangle& t,V a,V b,V c){
        const auto top=kja_ts13::footprint_top(a,b,c,centre.x,centre.y,half.x,half.y);if(!top.hit||top.p.z<feet.z-reach||top.p.z>feet.z+up)return true;
        V n=kja_mesh::unit(kja_mesh::cross(b-a,c-a));if(n.z<0)n=n*-1;
        if(n.z<.7f){steep=std::max(steep,top.p.z);return true;}
        if(!best.hit||top.p.z>best.point.z){best=Hit{};best.hit=true;best.point=top.p;best.normal=n;best.u=top.u;best.v=top.v;best.triangle=ti;best.node=t.node;}
        return true;});
    if(e.disabled&channel){if(why)*why="budget";return {};}
    if(best.hit&&steep>best.point.z+.02f){if(why)*why="steep_rest";return {};}
    if(!best.hit&&why)*why=steep>-1e29f?"steep_rest":"no_walkable_under_footprint";
    return best;
}
bool carry_grace(const char* reason){
    if(!support.valid)return false;const auto now=W::now();if(!support.refused_since){support.refused_since=now;support.refused_reason=reason;}
    fallback(reason,support.id);if(kja_mc4::grace(support.refused_since,now,W::frequency()))return true;
    release("carry_grace_expired");return false;
}

// Mesh owns ground while a walkable contact exists, irrespective of the old
// proxy/world ground entity. Snap is vertical, short and world/actor clipped.
bool ride13j_on(){return C::cvRide13j&&C::cvRide13j->integer&&f_on()&&foot_mode();}
// The center ray proves a real walkable back; full-box recovery chooses a safe
// vertical clearance above it. Keep that offset with the triangle instead of
// repeatedly snapping into ridges and then treating recovery as an airborne gap.
bool ride13j_place(pmove_t* pm,Entry& e,V& at,float& clearance){
    const V origin=from(pm->ps->origin),lo=from(pm->gent->mins),hi=from(pm->gent->maxs);
    const V offset=(lo+hi)*.5f,half=(hi-lo)*.5f,base=at;
    const float previous=support.valid&&support.id==e.id?support.clearance:0.f;
    V out{};
    if(!f_escape(at+V{0,0,previous},offset,half,support.valid&&support.id==e.id?support.safe:origin,out,W::Stand,pm->tracemask,true))return false;
    const V d=out-base;
    // A sideways/floor escape is recovery, never a standing contact. Retain all
    // original geometry/freshness/budget/world checks and the recovery height cap.
    if(!kja_mesh::finite(d)||std::fabs(d.x)>.0001f||std::fabs(d.y)>.0001f||d.z<0||d.z>1.5f*e.scale)return false;
    FWork work;
    if(!f_path(origin,out,offset,half,W::Stand,pm->tracemask,work))return false;
    at=out;clearance=d.z;return true;
}
bool foot_place(pmove_t* pm,Entry& e,V at,float* clearance_out=nullptr){
    auto& ps=*pm->ps;auto* pl=pm->gent;vec3_t to;float clearance=0;
    if(ride13j_on()){
        if(!ride13j_place(pm,e,at,clearance))return false;
        units(at,to);
    }else {units(at,to);trace_t tr;
    const int previous_skip=skip_entity;skip_entity=e.entity;
    trace(&tr,ps.origin,pl->mins,pl->maxs,to,0,pm->tracemask,G2_NOCOLLIDE,0);skip_entity=previous_skip;
    if(tr.startsolid||tr.allsolid||tr.fraction<1)return false;}
    if(clearance_out)*clearance_out=clearance;
    VectorCopy(to,ps.origin);VectorCopy(to,pl->currentOrigin);ps.groundEntityNum=e.entity;ps.velocity[2]=0;return true;
}
void held_line(){
    const auto now=W::now();if(!support.valid||now<support.held_at)return;support.held_at=now+W::frequency();
    gi.Printf("MESHCOLL01 support_held v004 target=%08x tri=%u ms=%llu carried_m=%.4f\n",support.id,support.triangle,(now-support.since)*1000/W::frequency(),support.carried_m);
    if(ride13j_on())gi.Printf("RIDE13J held id=%08x tri=%u clearance_m=%.4f carried_m=%.4f full_box=clear\n",support.id,support.triangle,support.clearance,support.carried_m);
}
// RIDEWALK13N v001 (Claude 2026-11-14). Director (Nov 14 ~20:00): "We should improve the platform collision while on top of creatures a
// little but so it is easier to walk around on them, without making us look like we are floating." Measured on the bind poses (proof 1,
// LANES13N/RIDEWALK13N/proof/ridewalk_gap_result_v001.json): the face the box rests on is steeper than asin(100/250) = 23.6 deg on 76 %
// (zakkeg), 76 % (borhek), 38 % (boma), 70 % (rancor) of the admitted resting spots, so walking up the back at 250 u/s gave Pmove a
// velocity z above 100 u/s and mesh_footing released support as "jump_or_external_release" (the 13n footprint path refused it as
// "rising"); 2409 / 2112 / 336 / 4782 resting spots rest on a small steep ridge with walkable skin <= .25 m below (refused steep_rest,
// Pmove slides on the steep facet); a centre-ray hold only ever raises the RIDE13J clearance (ride13j_place starts its escape at the
// previous clearance), so the box kept hovering after a ridge, airborne for Pmove (air acceleration, no friction); and the box bottom
// hangs p50 0.47 / 0.21 / 0.22 / 0.34 m above the skin under the higher K2 foot (the visible float).
// kja_ridewalk13n (a HELD rider on a CREATURE02 actor; acquisition stays TOPSTAB13N's):
//  (1) walking along the ridden skin is not a jump: Pmove stayed grounded on this actor's skin entity (PM_GroundTrace kicks off every real
//      launch: jump, knockback, a push into the plane), no jump held or pressed, no knockback / trigger push / force jump, and
//      vz <= 1.03 x horizontal speed (a walkable plane) and <= 300 u/s;
//  (2) the rest is re-measured every move: the highest point of this actor under the exact box footprint in feet - min(.35, f_z) ..
//      feet + min(.25, f_z) (small gaps, the back moving down, small steps), anchored on the highest walkable face <= .25 m below it (a
//      small ridge or a steep facet of a gentle back; a real steep side has none that close and still slides), with the TOPSTAB13N
//      support polygon and back floor; placed through the RIDE13J full box + path with that EXACT clearance (no ratchet, no hover);
//  (3) Pmove's own ground probe on that supported rest reports the anchor's walkable normal (no slide off a spine or a facet).
// kja_ridewalk13n_feet: the gap between the box bottom and the skin under the higher K2 foot (+-.12 m across the body yaw) lowers the
// displayed K2 body in THIRD PERSON only (both feet stay on or above the skin, 2 cm margin), capped by kja_ridewalk13n_cap (.45 m) and
// eased (1.5 m/s down, 6 m/s up); the K2 position, the cameras, the collision box and first person are unchanged.
cvar_t *cvRw13n=nullptr,*cvRw13nFeet=nullptr,*cvRw13nCap=nullptr;
constexpr float Rw13nDownM=.35f,Rw13nStepM=.25f,Rw13nVzCap=300.f,Rw13nFootM=.12f,Rw13nMarginM=.02f,Rw13nProbeM=1.f,Rw13nLowerMps=1.5f,Rw13nRaiseMps=6.f;
uint32_t rw13n_walk_id=0,rw13n_hold_id=0,rw13n_ground_id=0,rw13n_why_id=0,rw13n_feet_id=0,rw13n_feet_n=0;const char* rw13n_why="";uint64_t rw13n_why_at=0;
float rw13n_target=0,rw13n_drop=0,rw13n_gap_sum=0,rw13n_drop_sum=0,rw13n_drop_max=0;int rw13n_drop_at=0;
void rw13n_cvars(){
    if(cvRw13n)return;cvRw13n=gi.cvar("kja_ridewalk13n","1",0);cvRw13nFeet=gi.cvar("kja_ridewalk13n_feet","1",0);cvRw13nCap=gi.cvar("kja_ridewalk13n_cap",".45",0);
    gi.Printf("RIDEWALK13N config v001 walk=%d snap_down_m=min(%.2f,f_z) step_m=min(%.2f,f_z) ridge_m=%.2f walk_vz=grounded_on_ridden_skin,no_jump,vz<=1.03h,<=%.0f feet=%d cap_m=%.2f foot_m=%.2f margin_m=%.2f lower_mps=%.1f raise_mps=%.1f third_person_only=1\n",
        cvRw13n->integer,Rw13nDownM,Rw13nStepM,Rw13nStepM,Rw13nVzCap,cvRw13nFeet->integer,cvRw13nCap->value,Rw13nFootM,Rw13nMarginM,Rw13nLowerMps,Rw13nRaiseMps);
}
bool rw13n_on(){rw13n_cvars();return cvRw13n->integer!=0&&ride13j_on();}
bool rw13n_creature(const Entry& e){return e.proxy>0&&e.proxy<ENTITYNUM_WORLD;} // CREATURE02-owned actor (the TOPSTAB13N rule)
bool rw13n_walking(const pmove_t* pm,const char* where){ // (1); the caller has velocity z above its limit
    if(!pm||!pm->ps||!support.valid||!rw13n_on())return false;const playerState_t& ps=*pm->ps;Entry* e=supported();
    if(!e||!rw13n_creature(*e)||ps.groundEntityNum!=support.entity||pm->cmd.upmove>0||ps.forceJumpZStart!=0.f
        ||(ps.pm_flags&(PMF_JUMPING|PMF_JUMP_HELD|PMF_TIME_KNOCKBACK|PMF_TRIGGER_PUSHED)))return false;
    const float h=std::sqrt(ps.velocity[0]*ps.velocity[0]+ps.velocity[1]*ps.velocity[1]);
    if(!(ps.velocity[2]<=h*1.03f+1.f)||ps.velocity[2]>Rw13nVzCap)return false;
    if(rw13n_walk_id!=support.id){rw13n_walk_id=support.id;
        gi.Printf("RIDEWALK13N walk_slope id=%08x vz_ups=%.0f h_ups=%.0f at=%s support=kept (13n: jump_or_external_release / rising)\n",support.id,ps.velocity[2],h,where);}
    return true;
}
void rw13n_refused(uint32_t id,const char* why){ // on change of (actor, reason), at most 4 per second
    const auto now=W::now();if((rw13n_why_id==id&&!strcmp(rw13n_why,why))||now<rw13n_why_at)return;
    rw13n_why_id=id;rw13n_why=why;rw13n_why_at=now+W::frequency()/4;gi.Printf("RIDEWALK13N hold_refused id=%08x reason=%s next=13n_rules\n",id,why);
}
bool rw13n_hold(pmove_t* pm,Entry& e,Hit& w,float& top_z){ // (2)
    const auto& ps=*pm->ps;const auto* pl=pm->gent;const V origin=from(ps.origin),lo=from(pl->mins),hi=from(pl->maxs),half=(hi-lo)*.5f;
    const V centre=origin+V{(lo.x+hi.x)*.5f,(lo.y+hi.y)*.5f,0},feet=origin+V{0,0,lo.z};
    const float down=std::min(Rw13nDownM,f_z(&e)),up=std::min(Rw13nStepM,f_z(&e));const char* why=nullptr;
    float top=-1e30f;Hit wk;kja_mesh::Bounds box;box.add(V{centre.x-half.x,centre.y-half.y,feet.z-down-Rw13nStepM});box.add(V{centre.x+half.x,centre.y+half.y,feet.z+up});
    each(e,box,false,[&](unsigned ti,const kja_mesh::Triangle& t,V a,V b,V c){
        const auto ft=kja_ts13::footprint_top(a,b,c,centre.x,centre.y,half.x,half.y);if(!ft.hit||!kja_mesh::finite(ft.p))return true;
        top=std::max(top,ft.p.z);V n=kja_mesh::unit(kja_mesh::cross(b-a,c-a));if(n.z<0)n=n*-1;
        if(n.z>=.7f&&(!wk.hit||ft.p.z>wk.point.z)){wk=Hit{};wk.hit=true;wk.point=ft.p;wk.normal=n;wk.u=ft.u;wk.v=ft.v;wk.triangle=ti;wk.node=t.node;}
        return true;});
    if(e.disabled&channel)why="budget";
    else if(top<feet.z-down)why="gap_beyond_snap";
    else if(top>feet.z+up)why="over_step";
    else if(!wk.hit||top-wk.point.z>Rw13nStepM)why="steep_side";
    else if(top-e.origin.z<kja_ts13::back_floor_m(e.hull_h))why="below_back_floor";
    else{V pr[5];kja_ts13n::probes(V{centre.x,centre.y,top},half,pr);int over=0;
        for(const V& p:pr){const auto q=foot_contact(e,p,std::max(f_z(&e),kja_ts13n::DropM),.05f,false);if(q.hit&&kja_mesh::finite(q.point))++over;}
        if(over<kja_ts13n::NeedProbes)why="edge_over_drop";}
    if(why){rw13n_refused(e.id,why);return false;}
    rw13n_why_id=0;rw13n_why="";w=wk;top_z=top;return true;
}
bool rw13n_ground(trace_t* out,Entry& e,const float* mins){ // (3)
    if(!rw13n_on()||!support.valid||support.id!=e.id||support.entity!=e.entity||!rw13n_creature(e)||ts13n_lock.on)return false;
    if(support.triangle>=e.surface.triangles.size()||support.clearance>Rw13nStepM+.02f)return false;
    const auto& t=e.surface.triangles[support.triangle];const V a=e.surface.vertices[t.a],b=e.surface.vertices[t.b],c=e.surface.vertices[t.c];
    V n=kja_mesh::unit(kja_mesh::cross(b-a,c-a));if(n.z<0)n=n*-1;const V q=kja_ms::anchor(a,b,c,support.u,support.v);
    const float feet=(out->endpos[2]+(mins?mins[2]:0.f))/metres;
    if(!kja_mesh::finite(n)||n.z<.7f||!kja_mesh::finite(q)||std::fabs(feet-(q.z+support.clearance))>.03f+kja_ms::Skin)return false;
    out->plane.normal[0]=n.x;out->plane.normal[1]=n.y;out->plane.normal[2]=n.z;out->plane.dist=DotProduct(out->endpos,out->plane.normal);out->plane.signbits=0;
    for(unsigned j=0;j<3;++j)if(out->plane.normal[j]<0)out->plane.signbits|=1<<j;
    if(rw13n_ground_id!=e.id){rw13n_ground_id=e.id;gi.Printf("RIDEWALK13N ground_normal id=%08x tri=%u facet_normal_z<.70 reported_normal_z=%.3f ridge_m=%.3f\n",e.id,support.triangle,n.z,support.clearance);}
    return true;
}
void rw13n_feet(pmove_t* pm){ // (4) measured after every footing decision; the display drop itself is applied by kja_pose.cpp
    rw13n_cvars();float target=0,gap=-1;Entry* e=support.valid&&ride13j_on()&&cvRw13nFeet->integer?supported():nullptr;
    if(e&&rw13n_creature(*e)&&pm&&pm->ps&&pm->gent){const auto& ps=*pm->ps;const V feet=from(ps.origin)+V{0,0,from(pm->gent->mins).z};
        const float yaw=ps.legsYaw*float(M_PI)/180.f,cap=std::max(0.f,std::min(.6f,cvRw13nCap->value));const V side{-std::sin(yaw)*Rw13nFootM,std::cos(yaw)*Rw13nFootM,0};
        float skin=-1e30f;
        for(V p:{feet+side,feet-side}){const auto q=foot_contact(*e,p,Rw13nProbeM,.05f,false);if(q.hit&&kja_mesh::finite(q.point))skin=std::max(skin,q.point.z);}
        if(skin>-1e29f){gap=std::max(0.f,feet.z-skin);target=std::max(0.f,std::min(cap,gap-Rw13nMarginM));}}
    rw13n_target=target;
    if(e&&gap>=0){
        if(rw13n_feet_id!=e->id){rw13n_feet_id=e->id;rw13n_feet_n=0;rw13n_gap_sum=rw13n_drop_sum=rw13n_drop_max=0;
            gi.Printf("RIDEWALK13N feet id=%08x gap_m=%.3f drop_m=%.3f cap_m=%.2f third_person_only=1\n",e->id,gap,target,cvRw13nCap->value);}
        ++rw13n_feet_n;rw13n_gap_sum+=gap;rw13n_drop_sum+=target;rw13n_drop_max=std::max(rw13n_drop_max,target);}
    if(!support.valid){
        if(rw13n_feet_id)gi.Printf("RIDEWALK13N feet end id=%08x moves=%u gap_m_mean=%.3f drop_m_mean=%.3f drop_m_max=%.3f residual_m_mean=%.3f\n",rw13n_feet_id,rw13n_feet_n,
            rw13n_feet_n?rw13n_gap_sum/rw13n_feet_n:0.f,rw13n_feet_n?rw13n_drop_sum/rw13n_feet_n:0.f,rw13n_drop_max,rw13n_feet_n?(rw13n_gap_sum-rw13n_drop_sum)/rw13n_feet_n:0.f);
        rw13n_feet_id=0;rw13n_walk_id=rw13n_hold_id=rw13n_ground_id=0;}
}
bool mesh_footing(pmove_t* pm,bool allow_grace){
    auto& ps=*pm->ps;auto* pl=pm->gent;const V origin=from(ps.origin),lo=from(pl->mins),feet=origin+V{0,0,lo.z};
    if(ps.velocity[2]>100&&!rw13n_walking(pm,allow_grace?"post_move":"pre_footing")){release("jump_or_external_release");return false;} // RIDEWALK13N (1)
    if(W::now()<no_land_before)return false;
    Entry* chosen=nullptr;Hit best;bool steep=false;const char* a1why="centre_ray_miss";bool a1=false;ts13n_source="centre_ray";uint32_t n13_near=0;
    float rw13n_rest=-1.f; // RIDEWALK13N (2): a held walking rider on a CREATURE02 actor rests exactly on the highest point under his footprint
    if(support.valid&&!ts13n_lock.on&&rw13n_on())for(auto& e:entries)if(e.id==support.id&&rw13n_creature(e)&&usable(e,W::Stand)){
        Hit w;float top=0;
        if(rw13n_hold(pm,e,w,top)){best=w;chosen=&e;a1=true;rw13n_rest=top-w.point.z;ts13n_source="ridewalk";ts13_centre_gap=0;
            if(rw13n_hold_id!=e.id){rw13n_hold_id=e.id;gi.Printf("RIDEWALK13N hold id=%08x tri=%u rest_m=%.2f ridge_m=%.3f normal_z=%.3f window_m=-%.2f..+%.2f\n",
                e.id,w.triangle,top-e.origin.z,top-w.point.z,w.normal.z,std::min(Rw13nDownM,f_z(&e)),std::min(Rw13nStepM,f_z(&e)));}}
        break;}
    if(!chosen)for(auto& e:entries)if(usable(e,W::Stand)){
        const bool held=support.valid&&support.id==e.id;
        const V contact_feet=feet-V{0,0,held&&ride13j_on()?support.clearance:0.f};
        const auto h=foot_contact(e,contact_feet,held&&f_on()?f_z(&e):held?.18f:.08f,held&&f_on()?f_z(&e):.08f,false);
        if(!h.hit||h.startsolid||!usable(e,W::Stand))continue;
        if(h.normal.z<.7f){if(held)steep=true;continue;}
        if(!best.hit||h.point.z>best.point.z){best=h;chosen=&e;}
    }
    const bool n13=ride13j_on()&&ts13n_footing_on(); // TOPSTAB13N footing13n: footprint landing in the pre and post move, no Pmove ground needed
    if(!chosen&&ride13j_on()&&((allow_grace&&cvFooting02&&cvFooting02->integer)||n13)){ // TOPSTAB13M A1 (post-move only: this move's contact)
        const V hi=from(pl->maxs),half=(hi-lo)*.5f,centre=origin+V{(lo.x+hi.x)*.5f,(lo.y+hi.y)*.5f,0};
        for(auto& e:entries)if(usable(e,W::Stand)&&(ps.groundEntityNum==e.entity||(n13&&e.proxy>0&&e.proxy<ENTITYNUM_WORLD))){
            const bool n13=ride13j_on()&&ts13n_footing_on()&&e.proxy>0&&e.proxy<ENTITYNUM_WORLD; // TOPSTAB13N: CREATURE02-owned actors only
            const bool pmove=allow_grace&&ps.groundEntityNum==e.entity&&ground_capture.valid&&ground_capture.move==move_serial&&ground_capture.entity==e.entity;
            if(!n13&&!pmove){a1why="no_pmove_ground_contact";continue;}
            const auto h=n13&&!pmove?footprint_contact(e,centre,half,feet,kja_ts13n::Below,kja_ts13n::Above,&a1why):footprint_contact(e,centre,half,feet,.06f,.03f,&a1why);
            if(n13&&(h.hit||ps.groundEntityNum==e.entity))n13_near=e.id;
            if(!h.hit||!usable(e,W::Stand))continue;
            if(n13&&!pmove&&ps.velocity[2]>kja_ts13n::RiseUps&&!(support.valid&&support.id==e.id&&rw13n_walking(pm,"rising"))){a1why="rising";continue;} // RIDEWALK13N (1)
            if(h.point.z-e.origin.z<kja_ts13::back_floor_m(e.hull_h)){a1why="below_back_floor";continue;}
            if(n13){ // TOPSTAB13N: support polygon over this actor (>= 1 of 5 inner probes with its skin within max(f_z, .75 m)); rim only: inward settle
                V pr[5];kja_ts13n::probes(V{centre.x,centre.y,feet.z},half,pr);int over=0;
                for(const V& p:pr){const auto q=foot_contact(e,p,std::max(f_z(&e),kja_ts13n::DropM),.05f,false);if(q.hit&&kja_mesh::finite(q.point))++over;}
                if(over<kja_ts13n::NeedProbes){a1why="edge_over_drop";ts13n_edge(e,centre);continue;}
                const auto q=foot_contact(e,V{centre.x,centre.y,feet.z},std::max(f_z(&e),kja_ts13n::DropM),.05f,false);
                ts13_centre_gap=q.hit?h.point.z-q.point.z:-1.f;ts13n_source=pmove?"pmove_contact":"footprint";
                best=h;chosen=&e;a1=true;break;}
            // v002 M3 (RIDE13J intent): the box centre must be over this actor, not over empty space beside it: a surface of the same
            // actor (any normal) within max(f_z, 0.75 m) under the centre of the feet. Acquisition and the held path both pass here.
            const auto c=foot_contact(e,V{centre.x,centre.y,feet.z},std::max(f_z(&e),Ts13CentreDropM),.05f,false);
            if(!c.hit||!kja_mesh::finite(c.point)){a1why="centre_off_actor";continue;}
            ts13_centre_gap=h.point.z-c.point.z;ts13n_source="pmove_contact";
            best=h;chosen=&e;a1=true;break;}
    }
    if(chosen){
        const V at{origin.x,origin.y,best.point.z-lo.z+kja_ms::Skin};
        const float keep_clearance=support.clearance;if(a1&&support.valid&&support.id==chosen->id)support.clearance=0; // re-qualified at the resting point
        if(rw13n_rest>=0&&support.valid&&support.id==chosen->id)support.clearance=rw13n_rest; // RIDEWALK13N (2): the exact rest (no ratchet, no hover)
        float clearance=0;const float previous=support.valid&&support.id==chosen->id&&ride13j_on()?support.clearance:0.f;
        if(std::fabs(at.z+previous-origin.z)<=(f_on()?f_z(chosen):.20f)&&foot_place(pm,*chosen,at,&clearance)){
            const bool gained=!support.valid||support.id!=chosen->id;
            if(gained&&support.valid)release("changed_actor");
            const auto now=W::now(),since=gained?now:support.since,held_at=gained?now+W::frequency():support.held_at;
            const float carried=gained?0:support.carried_m;
            support={true,chosen->id,chosen->gen,chosen->owner,chosen->topology,best.triangle,chosen->serial,chosen->entity,best.u,best.v,best.point,at};
            support.qpc=chosen->qpc;support.since=since;support.contact_at=now;support.held_at=held_at;support.carried_m=carried;support.clearance=clearance;support.safe=from(ps.origin);
            if(gained&&ride13j_on())gi.Printf("RIDE13J support id=%08x gen=%u owner=%u tri=%u clearance_m=%.4f full_box=clear path=clear\n",support.id,support.gen,support.owner,support.triangle,support.clearance);
            if(gained)gi.Printf("MESHCOLL01 support_gained v004 target=%08x body=%d tri=%u node=%u normal_z=%.4f bary=%.4f,%.4f\n",chosen->id,chosen->entity,best.triangle,best.node,best.normal.z,best.u,best.v);
            if(gained){ts13_ref_id=0;ts13_ref_why="";ts13_a1_logged=false;} // v002 S6: a new support logs its first A1 use and later refusals again
            if(gained){ts13n_edge_until=0;ts13n_edge_logged=false; // TOPSTAB13N: one line per creature on acquisition
                gi.Printf("TOPSTAB13N support id=%08x state=acquired source=%s tri=%u height_m=%.2f normal_z=%.3f centre_gap_m=%.3f\n",chosen->id,ts13n_source,best.triangle,best.point.z-chosen->origin.z,best.normal.z,a1?ts13_centre_gap:0.f);}
            if(a1&&!ts13_a1_logged){ts13_a1_logged=true; // v002 S6: once per support (gained by A1, or the first A1 refresh of a centre-ray support)
                gi.Printf("TOPSTAB13M footing02 v002 support id=%08x tri=%u source=%s gained=%d height_m=%.2f back_floor_m=%.2f pmove_tri=%u centre_gap_m=%.3f centre_drop_cap_m=%.2f\n",chosen->id,best.triangle,ts13n_source,int(gained),
                    best.point.z-chosen->origin.z,kja_ts13::back_floor_m(chosen->hull_h),ground_capture.triangle,ts13_centre_gap,std::max(f_z(chosen),Ts13CentreDropM));}
            if(gained&&ts13_air&&cvSettle&&cvSettle->integer){ // TOPSTAB13M B: landing settle
                ps.velocity[0]*=kja_ts13::SettleVelocity;ps.velocity[1]*=kja_ts13::SettleVelocity;ts13_settle_until=now+W::frequency()*kja_ts13::SettleMs/1000;
                gi.Printf("TOPSTAB13M landing_settle id=%08x velocity_x=%.2f move_x=%.2f ms=%d\n",chosen->id,kja_ts13::SettleVelocity,kja_ts13::SettleMove,kja_ts13::SettleMs);}
            held_line();return true;
        }
        if(a1){support.clearance=keep_clearance;a1why="full_box_or_path";} // A1 only adds support: a refused A1 placement takes the v001 grace path
        else{if(support.valid)release("foot_world_obstructed");return false;}
    }
    if(allow_grace&&ride13j_on())for(const auto& e:entries)if((ps.groundEntityNum==e.entity||(n13_near&&e.id==n13_near))&&e.valid&&!(support.valid&&support.id==e.id)){ // TOPSTAB13N: also a hovering rider
        if((e.id!=ts13_ref_id||strcmp(a1why,ts13_ref_why))&&W::now()>=ts13_refused_at){ // v002 S6: on change of (actor, reason), <= 4 per second
            ts13_ref_id=e.id;ts13_ref_why=a1why;ts13_refused_at=W::now()+W::frequency()/4;
            gi.Printf("MESHCOLL01 support_refused v002 target=%08x reason=%s centre_ray=miss ground=%d\n",e.id,a1why,ps.groundEntityNum);}
        break;}
    if(!support.valid)return false;
    if(steep&&!f_on()){release("support_slope_below_walkable");return false;}
    Entry* e=supported();const auto now=W::now();const V delta=feet-support.point-V{0,0,ride13j_on()?support.clearance:0.f};
    const bool within_foot_bounds=delta.x*delta.x+delta.y*delta.y<=f_xy(e)*f_xy(e)&&std::fabs(delta.z)<=f_z(e);
    if(allow_grace&&e&&within_foot_bounds&&support.contact_at&&now>=support.contact_at&&now-support.contact_at<=f_contact_ticks()){
        if(foot_place(pm,*e,{origin.x,origin.y,!ride13j_on()&&f_on()&&steep?std::max(origin.z,support.point.z-lo.z+kja_ms::Skin):support.point.z-lo.z+kja_ms::Skin},&support.clearance)){support.safe=from(ps.origin);held_line();return true;}
        release("foot_world_obstructed");return false;
    }
    if(allow_grace)release(!within_foot_bounds?"foot_distance_exceeded":"foot_contact_grace_expired");
    return false;
}
// TOPSTAB13M C: after a push from the ridden actor, put the rider back on that actor's walkable surface under his support polygon
// (reach max(f_z, push+0.10) capped at 0.60 m; RIDE13J full box + path placement). Support and its contact are kept.
bool ts13_resnap(pmove_t* pm,Entry& e,float push_m){
    ts13_cvars();if(!cvRideHold->integer||!ride13j_on()||!support.valid||support.id!=e.id||pm->ps->velocity[2]>100)return false;
    auto& ps=*pm->ps;auto* pl=pm->gent;const V origin=from(ps.origin),lo=from(pl->mins),hi=from(pl->maxs),half=(hi-lo)*.5f,feet=origin+V{0,0,lo.z};
    const float reach=kja_ts13::resnap_reach(f_z(&e),push_m);const char* why="-";const V centre=origin+V{(lo.x+hi.x)*.5f,(lo.y+hi.y)*.5f,0};
    auto h=footprint_contact(e,centre,half,feet,reach,.03f,&why);
    if(h.hit&&h.point.z-e.origin.z<kja_ts13::back_floor_m(e.hull_h))h=Hit{};
    if(h.hit){const auto c=foot_contact(e,V{centre.x,centre.y,feet.z},std::max(f_z(&e),Ts13CentreDropM),.05f,false);if(!c.hit)h=Hit{};} // v002 M3
    const char* source="footprint";V at{origin.x,origin.y,h.hit?h.point.z-lo.z+kja_ms::Skin:0.f};
    if(!h.hit){ // v002 S3: a sideways push left no walkable skin of this actor under the rider: pull him back onto his carried support anchor
        if(support.triangle>=e.surface.triangles.size())return false;
        const auto& t=e.surface.triangles[support.triangle];const V a=e.surface.vertices[t.a],b=e.surface.vertices[t.b],c=e.surface.vertices[t.c];
        const V q=kja_ms::anchor(a,b,c,support.u,support.v);V n=kja_mesh::unit(kja_mesh::cross(b-a,c-a));if(n.z<0)n=n*-1;
        const float dx=q.x-origin.x,dy=q.y-origin.y,pull=std::sqrt(dx*dx+dy*dy),cap=std::min(1.f,std::max(f_xy(&e),push_m+.10f));
        if(!kja_mesh::finite(q)||n.z<.7f||pull>cap||std::fabs(q.z-feet.z)>reach||q.z-e.origin.z<kja_ts13::back_floor_m(e.hull_h))return false;
        h=Hit{};h.hit=true;h.point=q;h.normal=n;h.u=support.u;h.v=support.v;h.triangle=support.triangle;h.node=t.node;
        at=V{q.x-(lo.x+hi.x)*.5f,q.y-(lo.y+hi.y)*.5f,q.z-lo.z+kja_ms::Skin};source="support_anchor";
    }
    const float keep=support.clearance;support.clearance=0;float clearance=0;
    if(!foot_place(pm,e,at,&clearance)){support.clearance=keep;return false;} // RIDE13J full box + path from the pushed origin
    support.triangle=h.triangle;support.u=h.u;support.v=h.v;support.point=h.point;support.serial=e.serial;support.qpc=e.qpc;
    support.contact_at=W::now();support.clearance=clearance;support.safe=from(ps.origin);support.refused_since=0;
    static uint64_t next=0;const auto now=W::now();
    if(now>=next){next=now+W::frequency()/4;gi.Printf("TOPSTAB13M ride_hold resnap v002 target=%08x tri=%u source=%s push_m=%.3f drop_m=%.3f moved_m=%.3f reach_m=%.2f support=kept\n",
        e.id,h.triangle,source,push_m,origin.z-from(ps.origin).z,length(from(ps.origin)-origin),reach);}
    return true;
}

// TOPSTAB13N edge settle: the box rests on this actor's rim with every probe over a drop: slide it inward (toward the root) at most
// kja_ts13n::SettleMs per landing; the slide is an ordinary Pmove velocity (world and mesh traced), never a placement.
void ts13n_edge(const Entry& e,V centre){
    ts13n_cvars();if(!cvSettle13n->integer)return;const auto now=W::now();
    if(ts13n_edge_id!=e.id){ts13n_edge_id=e.id;ts13n_edge_until=now+W::frequency()*kja_ts13n::SettleMs/1000;ts13n_edge_logged=false;}
    ts13n_edge_dir=kja_ts13n::settle_dir(centre,e.origin);
}
void ts13n_settle(playerState_t& ps){
    if(!ts13n_edge_until)return;const auto now=W::now();
    if(support.valid||now>=ts13n_edge_until||ps.groundEntityNum==ENTITYNUM_WORLD){ts13n_edge_until=0;if(ps.groundEntityNum==ENTITYNUM_WORLD)ts13n_edge_id=0;return;}
    if(ts13n_edge_dir.x==0&&ts13n_edge_dir.y==0)return;
    const kja_ts13::Shove s{ts13n_edge_dir.x*kja_ts13n::SettleMps,ts13n_edge_dir.y*kja_ts13n::SettleMps,kja_ts13n::SettleMps};kja_ts13::apply_shove(ps.velocity,s,metres);
    if(!ts13n_edge_logged){ts13n_edge_logged=true;gi.Printf("TOPSTAB13N edge_settle id=%08x mps=%.1f ms=%d dir=%.2f,%.2f reason=edge_over_drop\n",ts13n_edge_id,kja_ts13n::SettleMps,kja_ts13n::SettleMs,ts13n_edge_dir.x,ts13n_edge_dir.y);}
}
// TOPSTAB13N stab lock: rider feet = support anchor frame + upright offset; the re-anchor is world-clipped (never through geometry); the
// ridden skin itself never blocks it (the rider may overlap it until the lock ends, then MESHCOLLF recovery resumes).
bool ts13n_lock_target(Entry& e,V& feet){
    if(ts13n_lock.triangle>=e.surface.triangles.size())return false;const auto& t=e.surface.triangles[ts13n_lock.triangle];
    const auto f=kja_ts13n::frame(e.surface.vertices[t.a],e.surface.vertices[t.b],e.surface.vertices[t.c],ts13n_lock.u,ts13n_lock.v);if(!f.ok)return false;
    feet=kja_ts13n::rider_feet(f,ts13n_lock.hx,ts13n_lock.hy,ts13n_lock.height,ts13n_lock.yaw0);return kja_mesh::finite(feet);
}
bool ts13n_lock_apply(pmove_t* pm,bool zero_cmd){
    if(!ts13n_lock.on)return false;auto& ps=*pm->ps;auto* pl=pm->gent;
    Entry* e=support.valid&&support.id==ts13n_lock.id?supported():nullptr;
    if(!e){ts13n_lock_end(support.valid?"support_changed":"support_stale");return false;}
    V feet{};if(!ts13n_lock_target(*e,feet)){ts13n_lock_end("anchor_invalid");return false;}
    const V lo=from(pl->mins),origin=from(ps.origin),want{feet.x,feet.y,feet.z-lo.z};const float err=length(want-origin);
    if(err>.0005f){vec3_t to;units(want,to);trace_t tr;
        base_trace(&tr,ps.origin,pl->mins,pl->maxs,to,0,CONTENTS_SOLID|CONTENTS_TERRAIN|CONTENTS_PLAYERCLIP,G2_NOCOLLIDE,0);
        if(tr.startsolid||tr.allsolid){ts13n_lock_end("world_obstructed");return false;}
        if(tr.fraction<1){++ts13n_lock.clipped;VectorCopy(tr.endpos,to);}
        VectorCopy(to,ps.origin);VectorCopy(to,pl->currentOrigin);ts13n_lock.max_err=std::max(ts13n_lock.max_err,err);}
    ps.velocity[0]=ps.velocity[1]=ps.velocity[2]=0;ps.groundEntityNum=e->entity;
    if(zero_cmd){pm->cmd.forwardmove=pm->cmd.rightmove=pm->cmd.upmove=0;ps.speed=0;}
    support.contact_at=W::now();support.refused_since=0;support.safe=from(ps.origin);
    return true;
}
// TOPSTAB13N first-person view: pitch only (JA pitch is positive looking down), set through delta_angles against THIS command's angles
// (SetClientViewAngle would use the previous command's), so Pmove's view is exactly the eased value; third person is never touched.
void ts13n_fp(pmove_t* pm){
    if(!ts13n_fp_in&&!ts13n_fp_out)return;ts13n_cvars();auto& ps=*pm->ps;
    if(!cvFp13n->integer||(cvThird13n&&cvThird13n->integer)){ts13n_fp_in=ts13n_fp_out=false;return;}
    float p=ts13n_fp_own;
    if(ts13n_fp_in)p=kja_ts13n::pitch_in(level.time,ts13n_fp_start,ts13n_fp_own,std::max(0.f,std::min(80.f,cvFpPitch13n->value)));
    else if(kja_ts13n::out_done(level.time,ts13n_fp_end))ts13n_fp_out=false;
    else p=kja_ts13n::pitch_out(level.time,ts13n_fp_end,ts13n_fp_from,ts13n_fp_own);
    ts13n_fp_last=p;const vec3_t ang={p,ps.viewangles[YAW],ps.viewangles[ROLL]};
    for(int k=0;k<3;++k)ps.delta_angles[k]=(ANGLE2SHORT(ang[k])-pm->cmd.angles[k])&0xffff;
    VectorCopy(ang,ps.viewangles);
}

void pre(pmove_t* pm){
    if(!pm||!pm->gent||pm->gent->s.number||!pm->gent->client)return;
    QueryCost cost;in_move=true;skip_entity=ENTITYNUM_NONE;waiting_surface=false;f_hold_command=false;
    auto& ps=*pm->ps;auto* pl=pm->gent;
    if(KJA_RancorHeld(pl)||ps.pm_type==PM_DEAD||ps.pm_type==PM_NOCLIP){release("held_or_nonphysical");in_move=false;return;}
    ++move_serial;ground_capture.valid=false;ts13_pm_valid=false;ts13_cvars();
    ts13_air=ps.groundEntityNum==ENTITYNUM_NONE&&!support.valid; // B: landing from the air
    if(C::ts13_rooted()){ // TOPSTAB13M root: no stock stab-down lunge (bg_pangles PM_AdjustAnglesForStabDown forwardmove 127 / speed 150)
        pm->cmd.forwardmove=pm->cmd.rightmove=pm->cmd.upmove=0;ps.speed=0;
        if(support.valid&&support.id==C::ts13_root_id()){ps.velocity[0]=ps.velocity[1]=0;}
    }else if(ts13_settle_until&&W::now()<ts13_settle_until){ // B: half move input for 250 ms after landing on a creature
        pm->cmd.forwardmove=(signed char)(pm->cmd.forwardmove*kja_ts13::SettleMove);pm->cmd.rightmove=(signed char)(pm->cmd.rightmove*kja_ts13::SettleMove);
    }
    C::ts13_freeze_hold(ps); // G: hit-stop holds the stab timers while the body bones are paused
    if(ts13n_lock.on){ps.velocity[0]=ps.velocity[1]=ps.velocity[2]=0;pm->cmd.forwardmove=pm->cmd.rightmove=pm->cmd.upmove=0;ps.speed=0;} // TOPSTAB13N: no jump/knock release while locked
    else ts13n_settle(ps); // TOPSTAB13N edge settle
    if(foot_mode()&&support.valid&&(config.flags&W::RouteKeep)&&((config.flags&W::Paused)||(C::glue.k2.flags&KJA_CR_K_PAUSED))){
        // Some GUI/freeze paths still issue a player Pmove. Hold the paused
        // position against world/other actors, without querying stale skin.
        waiting_surface=true;wait_origin=from(ps.origin);return;
    }
    if(support.valid&&((!foot_mode()&&ps.groundEntityNum!=support.entity)||(ps.velocity[2]>100&&!(foot_mode()&&rw13n_walking(pm,"pre_move")))))release("jump_or_external_release"); // RIDEWALK13N (1)
    if(foot_mode()&&!support.valid)mesh_footing(pm,false);
    const V original=from(ps.origin),lo=from(pl->mins),hi=from(pl->maxs),offset=(lo+hi)*.5f,half=(hi-lo)*.5f;
    V safe=support.valid?support.safe:original,carried_delta{};uint32_t carried_id=0;
    if(support.valid){Entry* e=supported();
        if(!e||support.triangle>=e->surface.triangles.size()){
            // A long GUI pause has no fresh triangles. Preserve the physical
            // lease while the same armed body is freshly advertised; never query/extrapolate old skin.
            Entry* pending=nullptr;for(auto& p:entries)if(p.id==support.id&&identity(p)&&retire_window(p,W::now()))pending=&p;
            if(foot_mode()&&pending){waiting_surface=true;wait_origin=original;return;}
            ps.groundEntityNum=ENTITYNUM_NONE;release("surface_stale_or_replaced");fallback("support_stream_stale",0);
        }
        else if(C::cvRide&&C::cvRide->integer&&support.serial!=e->serial){Channel carryGate(W::Carry);const auto& tri=e->surface.triangles[support.triangle];
            const V point=kja_ms::anchor(e->surface.vertices[tri.a],e->surface.vertices[tri.b],e->surface.vertices[tri.c],support.u,support.v),delta=point-support.point;
            const double seconds=e->qpc>support.qpc?double(e->qpc-support.qpc)/W::frequency():0;
            if(f_on())e->ride_speed=seconds>0?std::min(120.f,float(length(delta)/seconds)):0;
            support.teleport_pending=support.teleport_pending||e->teleport;
            const unsigned steps=support.teleport_pending?0:kja_mc4::carry_steps(length(delta),seconds);
            if(!steps){if(!carry_grace(support.teleport_pending?"carry_root_teleport":"carry_speed_discontinuity"))ps.groundEntityNum=ENTITYNUM_NONE;}
            else {bool blocked=false;V applied{};skip_entity=e->entity;
                // Full barycentric point motion, including turn/deformation,
                // swept in <=10 cm world steps. No 35 cm per-sample rejection.
                for(unsigned step=1;step<=steps;++step){vec3_t to;units(original+delta*(float(step)/steps),to);trace_t tr;
                    trace(&tr,ps.origin,pl->mins,pl->maxs,to,0,pm->tracemask,G2_NOCOLLIDE,0);
                    if(tr.startsolid||tr.allsolid||tr.fraction<1){blocked=true;break;}
                    VectorCopy(to,ps.origin);VectorCopy(to,pl->currentOrigin);applied=delta*(float(step)/steps);}
                skip_entity=ENTITYNUM_NONE;carried_delta=applied;carried_id=e->id;safe=original+applied;support.carried_m+=length(applied);
                if(blocked){support.point=support.point+applied;support.safe=safe;if(!carry_grace("carry_world_obstructed"))ps.groundEntityNum=ENTITYNUM_NONE;}
                else {support.point=point;support.serial=e->serial;support.qpc=e->qpc;support.safe=safe;support.refused_since=0;
                    const auto now=W::now();if(length(delta)>.0001f&&now>=carry_at){carry_at=now+W::frequency();gi.Printf("MESHCOLL01 carry v003 target=%08x tri=%u applied_m=%.4f,%.4f,%.4f distance_m=%.4f sample_dt_ms=%.3f speed_mps=%.3f substeps=%u native_sample=%u\n",e->id,support.triangle,applied.x,applied.y,applied.z,length(applied),seconds*1000,seconds>0?length(applied)/seconds:0,steps,e->serial);}}
            }
        }
    }
    V corrected{};const V current=from(ps.origin);
    if(f_on()){
        // CLAUDEFIX12W: a rider is never frozen by a failed recovery ("I couldn't walk around while on top of the rancor").
        if((!f_moving(pm,carried_id,carried_delta)||!f_recover(pm))&&!support.valid){f_hold_command=true;f_previous_pm=ps.pm_type;ps.pm_type=PM_FREEZE;wait_origin=from(ps.origin);return;}
    }else if(!repair(current,offset,half,safe,corrected,W::Stand,
                     CONTENTS_SOLID|CONTENTS_TERRAIN|(pm->tracemask&CONTENTS_PLAYERCLIP))){
        for(auto& e:entries)if(usable(e,W::Stand)&&!(support.valid&&support.id==e.id))e.disabled|=W::Stand;
        if(!carry_grace("depenetration_6passes_35cm")){ps.groundEntityNum=ENTITYNUM_NONE;release("depenetration_refused");}
    }else if(length(corrected-current)>.0001f){units(corrected,ps.origin);VectorCopy(ps.origin,pl->currentOrigin);
        gi.Printf("MESHCOLL01 depenetration v002 side=player distance_m=%.5f passes_cap=6 distance_cap_m=.35\n",length(corrected-current));}
    // Refuse a wholly enclosed start even when no boundary intersects the
    // box. Never invent a long teleport to a proxy top as depenetration.
    for(auto& e:entries)if(!f_on()&&usable(e,W::Stand)&&e.old.empty()&&inside(e,from(ps.origin)+offset)){
        e.disabled|=W::Stand;ps.groundEntityNum=ENTITYNUM_NONE;release("enclosed_start");fallback("enclosed_start_volume_fallback",e.id);
    }
    // Acquire mesh ground before the conservative crossing guard can restore
    // a coarse volume. A real foot contact takes precedence over a motion hull.
    if(foot_mode()&&!ts13n_lock.on)mesh_footing(pm,false); // TOPSTAB13N: no footing decision (release) while the stab lock holds
    // A surface sweeping through the player's entire box between two admitted
    // poses cannot silently disappear. Refuse that actor for this command and
    // restore its volume if the conservative motion hull crossed the player.
    for(auto& e:entries)if(!f_on()&&usable(e,W::Stand)&&!e.old.empty()&&e.used_motion!=e.serial){
        e.used_motion=e.serial;bool crossing=false;kja_mesh::Bounds box;const V centre=from(ps.origin)+offset;
        // Align the old skin with the rider's carried translation. A coherent
        // back surface stays below the feet; unrelated head/limb motion still
        // gets the crossing guard instead of exempting the entire ridden actor.
        const V shift=e.id==carried_id?carried_delta:V{};
        box.add(centre-half);box.add(centre+half);
        each(e,box,true,[&](unsigned,const kja_mesh::Triangle& t,V a,V b,V c){
            const auto h=kja_ms::motion_box(centre,centre,half,a,b,c,e.old[t.a]+shift,e.old[t.b]+shift,e.old[t.c]+shift);
            if(h.hit&&h.startsolid&&!kja_ms::repair_box(centre,half,safe+offset,a,b,c).overlap){crossing=true;return false;}return true;},shift);
        if(crossing&&foot_mode()&&ps.velocity[2]<=100){
            const V feet=from(ps.origin)+V{0,0,lo.z};const auto foot=foot_contact(e,feet,.20f,.08f);
            // A conservative old/new hull is not a reason to replace a real,
            // reachable walkable landing surface with the legacy push-out box.
            // Pmove still sweeps the complete current skin and world geometry.
            if(foot.hit&&usable(e,W::Stand)){crossing=false;fallback("moving_crossing_walkable_handoff",e.id);}
        }
        if(crossing){if(support.valid&&support.id==e.id){carry_grace("moving_triangle_crossing_support_grace");}
            else {e.disabled|=W::Stand;fallback("moving_triangle_crossing_volume_fallback",e.id);}}
    }
    if(ts13n_lock.on)ts13n_lock_apply(pm,true); // TOPSTAB13N: back on the anchor whatever moved the rider this frame (carry, pushes)
    ts13n_fp(pm); // TOPSTAB13N first-person view ease
    ts13_pm_from=from(ps.origin);ts13_pm_valid=true; // root proof: Pmove-only drift during a creature top-stab
}
void post(pmove_t* pm){
    if(f_hold_command&&pm&&pm->ps&&pm->gent){
        units(wait_origin,pm->ps->origin);VectorCopy(pm->ps->origin,pm->gent->currentOrigin);pm->ps->pm_type=f_previous_pm;f_hold_command=false;
        in_move=false;skip_entity=ENTITYNUM_NONE;acknowledge();return;
    }
    if(foot_mode()){
        if(ts13_pm_valid&&pm&&pm->ps&&C::ts13_rooted()){const V d=from(pm->ps->origin)-ts13_pm_from;C::ts13_drift(std::sqrt(d.x*d.x+d.y*d.y));}ts13_pm_valid=false;
        if(in_move&&pm&&pm->gent&&!pm->gent->s.number&&pm->ps){QueryCost cost;
            if(waiting_surface&&support.valid){
                auto& ps=*pm->ps;const V current=from(ps.origin);vec3_t to;units(wait_origin,to);trace_t tr;
                const int previous_skip=skip_entity;skip_entity=support.entity;
                trace(&tr,ps.origin,pm->gent->mins,pm->gent->maxs,to,0,pm->tracemask,G2_NOCOLLIDE,0);skip_entity=previous_skip;
                if(ps.velocity[2]>100)release("jump_or_external_release");
                else if(length(current-wait_origin)<=.20f&&!tr.startsolid&&!tr.allsolid&&tr.fraction==1){
                    VectorCopy(to,ps.origin);VectorCopy(to,pm->gent->currentOrigin);ps.groundEntityNum=support.entity;ps.velocity[2]=0;
                }else release("resume_hold_world_obstructed");
            }else if(ts13n_lock.on&&ts13n_lock_apply(pm,false))held_line(); // TOPSTAB13N: locked rider: no footing decisions until the lock ends
            else {mesh_footing(pm,true);if(f_on()&&f_recover(pm))mesh_footing(pm,true);}
            rw13n_feet(pm); // RIDEWALK13N (4): gap under the K2 feet (third-person display drop)
        }
        waiting_surface=false;
        in_move=false;skip_entity=ENTITYNUM_NONE;acknowledge();return;
    }
    if(!in_move||!pm||!pm->gent||pm->gent->s.number){in_move=false;return;}
    QueryCost cost;auto& ps=*pm->ps;const V lo=from(pm->mins),hi=from(pm->maxs),offset=(lo+hi)*.5f,half=(hi-lo)*.5f;
    Entry* e=nullptr;for(auto& candidate:entries)if(candidate.entity==ps.groundEntityNum&&usable(candidate,W::Stand))e=&candidate;
    if(support.valid&&support.refused_since&&kja_mc4::grace(support.refused_since,W::now(),W::frequency())){ps.groundEntityNum=support.entity;in_move=false;acknowledge();return;}
    if(e&&ps.velocity[2]<=100){const V feet=from(ps.origin)+V{0,0,lo.z};const auto h=foot_contact(*e,feet,std::min(.8f,.08f+half.x+half.y));
        if(h.hit&&!h.startsolid&&h.normal.z>=.7f&&usable(*e,W::Stand)){
            const bool gained=!support.valid||support.id!=e->id||support.gen!=e->gen||support.owner!=e->owner;
            if(gained&&support.valid)release("changed_actor");
            support={true,e->id,e->gen,e->owner,e->topology,h.triangle,e->serial,e->entity,h.u,h.v,h.point,from(ps.origin)};support.qpc=e->qpc;
            if(gained)gi.Printf("MESHCOLL01 support_gained v003 target=%08x body=%d tri=%u node=%u normal_z=%.4f bary=%.4f,%.4f\n",e->id,e->entity,h.triangle,h.node,h.normal.z,h.u,h.v);
        }else {ps.groundEntityNum=ENTITYNUM_NONE;release("steep_or_missing_triangle");}
    }else release("airborne_or_volume_support");
    in_move=false;skip_entity=ENTITYNUM_NONE;acknowledge();
}

// Endpoint recovery stays on the focus/boom ray. Every candidate's complete
// near-plane cube and path from the focus are checked against world geometry.
bool camera_clear(V p,V focus,float radius){
    const V half{radius,radius,radius};bool clear=true;
    for(const auto& e:entries)if(e.valid&&e.route.mesh&&(e.disabled&W::Camera))return false;
    for(auto& e:entries)if(usable(e,W::Camera)){
        kja_mesh::Bounds box;box.add(p-half);box.add(p+half);
        each(e,box,false,[&](unsigned,const kja_mesh::Triangle&,V a,V b,V c){
            if(kja_ms::repair_box(p,half,p,a,b,c).overlap){clear=false;return false;}return true;});
        if((e.disabled&W::Camera)||!clear||inside(e,p)||(e.disabled&W::Camera))return false;
    }
    vec3_t a,b,lo,hi;units(focus,a);units(p,b);units(half*-1,lo);units(half,hi);trace_t tr;
    gi.trace(&tr,a,lo,hi,b,0,CONTENTS_SOLID|CONTENTS_TERRAIN|CONTENTS_PLAYERCLIP,G2_NOCOLLIDE,0);
    return !tr.startsolid&&!tr.allsolid&&tr.fraction==1;
}
bool camera_resolve(const float* focus,float* endpoint,float radius){
    if(!(config.flags&W::CameraEscape))return true;
    Channel cameraGate(W::Camera);QueryCost cost;
    const V a{focus[0],focus[1],focus[2]},b{endpoint[0],endpoint[1],endpoint[2]},ray=b-a;
    if(!kja_mesh::finite(a)||!kja_mesh::finite(b)||!std::isfinite(radius)||radius<=0)return false;
    if(camera_clear(b,a,radius))return true;
    const float distance=length(ray);if(distance<.002f){if(f_on())return f_camera(endpoint,radius);fallback("camera_ray_escape_unavailable",0);return false;}
    float blocked=1;
    for(unsigned step=1;step<=32;++step){const float t=1-float(step)/32;const V candidate=a+ray*t;
        if(camera_clear(candidate,a,radius)){
            float safe=t;for(unsigned j=0;j<8;++j){const float mid=(safe+blocked)*.5f;
                if(camera_clear(a+ray*mid,a,radius))safe=mid;else blocked=mid;}
            safe=std::max(0.f,safe-.002f/distance);const V out=a+ray*safe;
            if(!camera_clear(out,a,radius))break;
            endpoint[0]=out.x;endpoint[1]=out.y;endpoint[2]=out.z;
            fallback("camera_ray_retracted",0);return true;
        }blocked=t;
    }
    if(f_on()){
        float exterior[3]={b.x,b.y,b.z};
        if(f_camera(exterior,radius)&&camera_clear({exterior[0],exterior[1],exterior[2]},a,radius)){
            endpoint[0]=exterior[0];endpoint[1]=exterior[1];endpoint[2]=exterior[2];return true;
        }
    }
    fallback("camera_ray_escape_unavailable",0);return false;
}

bool camera_eye(float* eye,float radius){
    if(f_on())return f_camera(eye,radius);
    Channel cameraGate(W::Camera);QueryCost cost;V p{eye[0],eye[1],eye[2]},out{};const V half{radius,radius,radius};
    if(!repair(p,{},half,p,out,W::Camera)){fallback("camera_eye_repair_refused",0);return false;}
    for(auto& e:entries)if(usable(e,W::Camera)&&inside(e,out)){
        // At most two candidates, on the nearest actual triangle's two sides.
        // The cube is revalidated against every admitted actor and the world.
        const auto nearest=nearest_surface(e,out);if(!nearest.hit){fallback("camera_eye_nearest_unavailable",e.id);return false;}
        const V point=nearest.point,normal=nearest.normal;
        bool escaped=false;
        const float margin=radius*(std::fabs(normal.x)+std::fabs(normal.y)+std::fabs(normal.z))+kja_ms::Skin;
        for(float sign:{1.f,-1.f}){V candidate=point+normal*(sign*margin),corrected{};
            if(length(candidate-p)>kja_ms::MaxRepair||!repair(candidate,{},half,p,corrected,W::Camera))continue;
            bool clear=length(corrected-p)<=kja_ms::MaxRepair;
            for(auto& other:entries)if(usable(other,W::Camera)&&inside(other,corrected))clear=false;
            vec3_t start,end,lo,hi;units(p,start);units(corrected,end);units(half*-1,lo);units(half,hi);trace_t tr;
            gi.trace(&tr,start,lo,hi,end,0,CONTENTS_SOLID|CONTENTS_TERRAIN|CONTENTS_PLAYERCLIP,G2_NOCOLLIDE,0);
            if(clear&&!tr.startsolid&&!tr.allsolid&&tr.fraction==1){out=corrected;escaped=true;break;}}
        if(!escaped){fallback("camera_eye_inside_mesh",e.id);return false;}
    }
    if(length(out-p)>.0001f){gi.Printf("MESHCOLL01 depenetration v002 side=camera distance_m=%.5f distance_cap_m=.35\n",length(out-p));eye[0]=out.x;eye[1]=out.y;eye[2]=out.z;}
    return true;
}
bool camera(uint32_t id,const float* eye,const float* desired,float radius,float* fraction,bool* solid){
    Channel cameraGate(W::Camera);QueryCost cost;bool any=false,inside=false;float best=1;
    for(auto& e:entries)if((!id||e.id==id)&&usable(e,W::Camera)){
        const auto h=sweep(e,{eye[0],eye[1],eye[2]},{desired[0],desired[1],desired[2]},{radius,radius,radius});
        if(e.disabled&W::Camera){if(id)return false;continue;}
        any=true;best=std::min(best,h.hit?h.t:1.f);inside=inside||(h.hit&&h.startsolid);}
    if(any){*fraction=best;*solid=inside;return true;}
    if(id)fallback("camera_surface_unavailable",id);return false;
}
}
void KJA_MeshFrame(bool fresh){kja_ms_game::update(fresh);}
void KJA_MeshTrace(trace_t* tr,const vec3_t a,const vec3_t lo,const vec3_t hi,const vec3_t b,const int pass,const int mask,const EG2_Collision g2,const int lod){kja_ms_game::trace(tr,a,lo,hi,b,pass,mask,g2,lod);}
void KJA_MeshPreMove(pmove_t* pm){kja_ms_game::pre(pm);}
void KJA_MeshPostMove(pmove_t* pm){kja_ms_game::post(pm);}
void KJA_MeshRelease(const char* why){kja_ms_game::release(why);}
bool KJA_MeshShakeReady(uint32_t id,uint32_t phase_ms){
    using namespace kja_ms_game;if(!f_on()||!support.valid||support.id!=id)return true;
    const auto now=W::now(),freq=W::frequency();
    if(ts13n_lock.on&&ts13n_lock.id==id)return false; // TOPSTAB13N: no throw-off while the rider is locked in a top-stab
    uint64_t min_ms=8000;
    const bool haste=ts13_haste_id==id;if(haste)min_ms=0; // TOPSTAB13M H: two stamped stabs; the 1.2 s tell stays
    if(!shake_tell_at){shake_tell_at=now;gi.Printf("MESHCOLLF shake_telegraph target=%08x ride_ms=%llu min_ride_ms=%llu telegraph_ms=1200 action=rider_roar hastened=%d\n",id,(now-support.since)*1000/freq,min_ms,int(haste));}
    return now>=support.since&&now-support.since>=freq*min_ms/1000&&phase_ms>=1200;
}
// TOPSTAB13M cross-unit entry points (kja_topstab_core_TOPSTAB13M_v001.h)
bool KJA_MeshRideView(){using namespace kja_ms_game;return f_on()&&foot_mode()&&support.valid&&supported()!=nullptr;}
bool KJA_MeshSupportPoint(uint32_t id,float* p,float* n){
    using namespace kja_ms_game;if(!support.valid||support.id!=id)return false;Entry* e=supported();if(!e||support.triangle>=e->surface.triangles.size())return false;
    const auto& t=e->surface.triangles[support.triangle];const V a=e->surface.vertices[t.a],b=e->surface.vertices[t.b],c=e->surface.vertices[t.c];
    const V q=kja_ms::anchor(a,b,c,support.u,support.v);V nn=kja_mesh::unit(kja_mesh::cross(b-a,c-a));if(nn.z<0)nn=nn*-1;
    if(!kja_mesh::finite(q)||kja_mesh::dot(nn,nn)<.5f)return false;units(q,p);n[0]=nn.x;n[1]=nn.y;n[2]=nn.z;return true;
}
// TOPSTAB13N stab lock entry points (kja_topstab_core_TOPSTAB13N_v001.h)
bool KJA_MeshLockBegin(uint32_t id,int slot){
    using namespace kja_ms_game;ts13n_cvars();if(!cvLock13n->integer||!f_on()||!foot_mode()||!support.valid||support.id!=id)return false;
    Entry* e=supported();gentity_t* pl=&g_entities[0];if(!e||!pl->client||support.triangle>=e->surface.triangles.size())return false;
    const auto& t=e->surface.triangles[support.triangle];
    const auto f=kja_ts13n::frame(e->surface.vertices[t.a],e->surface.vertices[t.b],e->surface.vertices[t.c],support.u,support.v);if(!f.ok)return false;
    const V feet=from(pl->client->ps.origin)+V{0,0,from(pl->mins).z};
    ts13n_lock=kja_ts13n::Lock{};ts13n_lock.on=true;ts13n_lock.id=id;ts13n_lock.triangle=support.triangle;ts13n_lock.u=support.u;ts13n_lock.v=support.v;
    ts13n_lock.hx=feet.x-f.o.x;ts13n_lock.hy=feet.y-f.o.y;ts13n_lock.height=feet.z-f.o.z;ts13n_lock.yaw0=kja_ts13n::yaw(f);ts13n_lock.slot=slot;ts13n_lock.since=W::now();
    const bool fp=cvFp13n->integer&&!(cvThird13n&&cvThird13n->integer);
    if(fp){ts13n_fp_in=true;ts13n_fp_out=false;ts13n_fp_start=level.time;ts13n_fp_own=AngleNormalize180(pl->client->ps.viewangles[PITCH]);ts13n_fp_last=ts13n_fp_own;}
    gi.Printf("TOPSTAB13N lock start id=%08x tri=%u offset_m=%.3f,%.3f height_m=%.3f first_person=%d fp_pitch=%.0f own_pitch=%.1f shake=deferred\n",
        id,support.triangle,ts13n_lock.hx,ts13n_lock.hy,ts13n_lock.height,int(fp),cvFpPitch13n->value,ts13n_fp_own);
    return true;
}
void KJA_MeshLockEnd(const char* why){kja_ms_game::ts13n_lock_end(why);}
bool KJA_MeshLocked(uint32_t id){return kja_ms_game::ts13n_lock.on&&kja_ms_game::ts13n_lock.id==id;}
// RIDEWALK13N (4): the displayed K2 body drop for kja_pose.cpp (JA unit 174): eased toward the measured target in third person; 0 at once
// in first person or with kja_ridewalk13n_feet 0 (the first-person view and arms never move).
float KJA_MeshRideDropRW13N(int now_ms,bool third){
    using namespace kja_ms_game;rw13n_cvars();
    const int dt=rw13n_drop_at?std::max(0,std::min(100,now_ms-rw13n_drop_at)):0;rw13n_drop_at=now_ms?now_ms:1;
    if(!third||!cvRw13nFeet->integer){rw13n_drop=0;return 0.f;}
    const float want=std::isfinite(rw13n_target)?rw13n_target:0.f;
    if(want<rw13n_drop)rw13n_drop=std::max(want,rw13n_drop-Rw13nRaiseMps*float(dt)/1000.f);else rw13n_drop=std::min(want,rw13n_drop+Rw13nLowerMps*float(dt)/1000.f);
    return rw13n_drop;
}
void KJA_MeshShakeHaste(uint32_t id){using namespace kja_ms_game;if(support.valid&&support.id==id&&ts13_haste_id!=id){ts13_haste_id=id;
    gi.Printf("TOPSTAB13M shake_haste target=%08x min_ride_ms=0 tell_ms=1200 due_s=2.0\n",id);}}
bool KJA_MeshManaged(uint32_t id,uint32_t gen,uint32_t owner,int body){for(const auto& e:kja_ms_game::entries)if(e.id==id&&(kja_ms_game::usable(e,kja_ms_wire::Stand)||kja_ms_game::usable(e,kja_ms_wire::Carry)))return true;return false;}
bool KJA_MeshStand(uint32_t id,uint32_t gen,uint32_t owner,int body){const auto& s=kja_ms_game::support;return s.valid&&s.id==id&&(!kja_ms_game::foot_mode()||(s.contact_at&&kja_ms_wire::now()>=s.contact_at&&kja_ms_wire::now()-s.contact_at<=kja_ms_game::f_contact_ticks()))&&(!s.refused_since||kja_mc4::grace(s.refused_since,kja_ms_wire::now(),kja_ms_wire::frequency()))&&KJA_MeshManaged(id,gen,owner,body);}
bool KJA_MeshCamera(uint32_t id,const float* a,const float* b,float radius,float* fraction,bool* solid){return kja_ms_game::camera(id,a,b,radius,fraction,solid);}

void KJA_MeshClose(){using namespace kja_ms_game;release("close");peer={};if(map.data)W::write(map.data->peer,peer);map.close();for(auto& e:entries){retire_entity(e);e=Entry{};}config={};cookie=0;frame_time=-1;in_move=false;no_land_before=0;waiting_surface=false;}
bool KJA_MeshCameraEye(float* eye,float radius){return kja_ms_game::camera_eye(eye,radius);}
bool KJA_MeshCameraEscapeEnabled(){return (kja_ms_game::config.flags&kja_ms_wire::CameraEscape)!=0;}
bool KJA_MeshCameraResolve(const float* focus,float* eye,float radius){return kja_ms_game::camera_resolve(focus,eye,radius);}

// A support contact outside the legacy cylinder still needs a real blade
// proposal. This does not roll damage or bypass stage A's native confirmation.
bool KJA_MeshBlade(uint32_t id,uint32_t gen,uint32_t owner,const float* oldBase,const float* oldTip,const float* base,const float* tip,float* point){
    using namespace kja_ms_game;Channel hitGate(W::Hit);QueryCost cost;
    for(auto& e:entries)if(e.id==id&&kja_ms_game::usable(e,W::Hit)){
        const V a=from(oldBase),b=from(oldTip),c=from(base),d=from(tip);kja_mesh::Bounds box;
        for(V p:{a,b,c,d})box.add(p);Hit best;
        each(e,box,false,[&](unsigned ti,const kja_mesh::Triangle& t,V x,V y,V z){
            auto hit=kja_mesh::blade_surface(a,b,c,d,x,y,z);
            if(hit.hit&&(!best.hit||hit.t<best.t)){best=hit;best.triangle=ti;best.node=t.node;}return true;});
        if(!(e.disabled&W::Hit)&&best.hit){units(best.point,point);return true;}return false;
    }return false;
}

bool KJA_MeshRecoveryEnabled(){return kja_ms_game::f_on();}
