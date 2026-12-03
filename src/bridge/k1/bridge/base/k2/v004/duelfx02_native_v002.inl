// DUELFX02 bridge adapter, DUEL13M receiver v002 (supersedes duelfx02_native_v001.inl). Included in the CURRENT JR01
// root, game thread only. Transport v5. duelfx13m_admit=0 restores the 13l receiver behaviour and log lines.
#include "../../protocol/kja_duelfx02_mapping_v002.h"
#include "../../protocol/kja_duelnpc13p_v001.h"
#include "unarmed_retail_blend268_policy_v001.h"
namespace duelfx02_native {
using namespace kja_duelfx02;
Mapping mapping;Cfg cfg{};Status status{};Request request{};Controller controller{};
bool enabled=true,faulted=false;bool trace13k=true;const char* resolve_why="unresolved";uint64_t gate_next=0;uint32_t producer=0;unsigned required=3;
struct Resolved {kja_pose::Cache* cache=nullptr;uintptr_t gob=0,server=0;Actor actor{};uint64_t build=0;bool fp=false;};
struct Side {Key key{};unsigned shape=0;char clip[8]{};kja_runown::Lease lease{};float initial=0,cursor=0,engine_weight=0;uint32_t pose_generation=0;uint64_t build=0;bool progressed=false,fp=false;uint32_t animated_frame=~0u;uint64_t animated_ms=0;};
Side sides[2];
bool duelhand355=true; // DUELHAND355: [kja] duelhand355
uint32_t npc13p_admitted=0,npc13p_finished=0,npc13p_refused=0;
bool npc13p_pair(){return kja_duelnpc13p::npc(request,polled_equipment.player_id);}
// Recheck both full current grant keys, helpless/choke bits and directed K2 hostility at preflight, continuation and damage.
// No new round hook: resolve() still proves the existing suppress predicate for BOTH server actors.
const char* npc13p_reason(){
 if(!npc13p_pair())return nullptr;if(!cfg.npc_pairs)return "npc_pairs_off";
 auto& rt=kja_enemy::runtime;
 for(unsigned j=0;j<2;++j){const auto& k=request.side[j].key;const int i=rt.owner.find_owning(k.id);if(i<0)return "npc_owner";
  const auto& r=rt.slot[i];const auto& g=r.grant;const Key current{g.object_id,g.generation,g.owner_epoch,g.loadout_revision};
  if(!(current==k)||g.state!=KJA_NPC_OWNED||!r.active_echo||rt.native09_owned(k.id))return "npc_identity_or_native_round";
  if(g.hp<=0)return "fighter_died";if(g.effects&(1u|2u|16u|32u|128u))return "npc_helpless_or_choked";
  if(r.cast.active)return "npc_cast";
 }
 if(kja_companion_native::member(request.side[0].key.id)&&kja_companion_native::member(request.side[1].key.id))return "party_on_party";
 const auto srv=kja_cb_native::server();if(!srv||!kja_cb_native::is_enemy(srv,request.side[1].key.id,request.side[0].key.id))return "npc_not_hostile";
 return nullptr;
}
void npc13p_status(const char* reason){if(cfg.trace)log("DUELNPC13P status side=k2 npc_pairs=%u active=%u max=1 admitted=%u refused=%u finished=%u reason=%s",
 cfg.npc_pairs,unsigned(controller.stage!=Stage::idle&&npc13p_pair()),npc13p_admitted,npc13p_refused,npc13p_finished,reason);}
// Bounded seven-row / 42-relation publication; no heap, locks, waits or native round dependency.
void npc13p_peers(){
 if(!cfg.npc_pairs||!cfg.contact_start||!cfg.on)return;
 auto& rt=kja_enemy::runtime;const auto srv=kja_cb_native::server();if(!srv)return;
 for(unsigned i=0;i<KJA_NPC_SLOTS&&cfg.count<Actors;++i){const auto& r=rt.slot[i];const auto& g=r.grant;
  if(g.state!=KJA_NPC_OWNED||!r.active_echo||g.hp<=0||r.transform_only||rt.native09_owned(g.object_id)||rt.owner.find_owning(g.object_id)!=int(i))continue;
  Actor a{};a.key={g.object_id,g.generation,g.owner_epoch,g.loadout_revision};a.flags=kja_duelnpc13p::MatrixTag;
  if(a.key.valid())cfg.actors[cfg.count++]=a;
 }
 for(unsigned i=0;i<cfg.count;++i)for(unsigned j=0;j<cfg.count;++j)if(i!=j){const auto a=cfg.actors[i].key.id,b=cfg.actors[j].key.id;
  if(!(kja_companion_native::member(a)&&kja_companion_native::member(b))&&kja_cb_native::is_enemy(srv,b,a))
   cfg.actors[i].flags|=1u<<(kja_duelnpc13p::HostileShift+j);
 }
}
// DUEL13M: feet/yaw = the lock targets (JA origins + slot, walkmesh z). Display blends from what K2 showed at the first
// transform after the lock (from/yaw0, captured at blend time t0) to the targets on the producer's QPC clock.
struct Motion {bool active=false;kja_vec3 feet[2]{};float yaw[2]{};kja_vec3 from[2]{};float yaw0[2]{};double t0[2]{};bool captured[2]{};uint64_t qpc0=0;double stretch[2]{1,1};} motion;
// SLIDE41 (director Nov 30: "malak was sliding around a bit animation wise"; his fight: 3 of 22 exchanges carried a fighter 0.45-0.74 m
// in the 100 ms blend). A side that has to travel gets a longer blend: at most duel41_slide_cm_per_s (default 250, 0 = off), up to
// duel41_slide_max_ms (default 350). stretch = that side's blend time / the configured one, set when its start is captured.
unsigned slide41_cm_s=250,slide41_max_ms=350;
const char* acquire_why="none";const char* start_why="none";char why_buf[96]{};float lock_delta_u[2]{},lock_slot_u[2]{};bool lock_walk[2]{};
double blend_t(){if(!cfg.in_ms)return 1.0;const auto now=kja::now(),f=kja::frequency();return !f||now<motion.qpc0?0.0:double(now-motion.qpc0)*1000.0/double(f)/double(cfg.in_ms);}
const char* sample_why="none";
// DUEL13N (build 13n), kja_bridge.ini [kja], 0 restores 13m:
//  duel13n_creature=1  : a creature/droid grant (transform-only, ENEMYAI05 beast or machine brain) never resolves into a pair.
//  duel13n_return_ms=200: after an end/abort the player's displayed body yaw returns from the exchange's last shown yaw to JA's
//                        over this time (JA kja_duel13n_camera no longer turns the JA view/body, so the two differ by the turn).
bool creature13n=true;unsigned return13n_ms=200;
struct Return13n {uint32_t id=0;float yaw=0;uint64_t qpc0=0;bool active=false;} ret13n;
float shown_yaw[2]{};bool shown[2]{};
// DUEL13N2 (build 13n; "make sure duels always play to the end and don't get cancelled"), kja_bridge.ini [kja], default on, 0 = 13n:
//  duel13n2_pause=1        : a K2 pause / menu / background (scope terms paused, gui, background) during an exchange freezes it (pose
//                            weight held, no expiry or cursor test, Cfg.on kept, JA deadline pushed); when the pause ends within
//                            duel13n2_pause_hold_ms (0 = duelfx01_duration_ms) both clocks shift by the paused time and it resumes,
//                            else it ends as menu_pause.
//  duel13n2_buffer=1       : an F-cast press during an exchange is held and fired when it ends (force_DROIDWHEEL01 hold path).
//  duel13n2_replay_ms=350  : that held F-cast is dropped when older than duelfx01_duration_ms + this.
//  duel13n2_reasons=1      : every early end names its own reason (scope.<term>, area_change, fighter_died, ja_released, ...).
bool pause13n2=true,buffer13n2=true,reasons13n2=true;unsigned pause13n2_ms=0,replay13n2_ms=350;
uint64_t hold13n2_ms0=0,hold13n2_q0=0,hold13n2_lock0=0,grace13n2_until=0;uint32_t hold13n2_total=0;bool holding13n2=false;const char* hold13n2_term="none";
char why13n2[64]{};
bool return13n(uint32_t id,float& yaw){
 if(!ret13n.active||id!=ret13n.id||!return13n_ms)return false;
 const auto now=kja::now(),f=kja::frequency();const double t=!f||now<ret13n.qpc0?1.0:double(now-ret13n.qpc0)*1000.0/double(f)/double(return13n_ms);
 if(t>=1.0||!std::isfinite(yaw)){ret13n.active=false;return false;}
 yaw=wrap_pi(ret13n.yaw+wrap_pi(yaw-ret13n.yaw)*float(smooth01(t)));return true;
}
void end(const char*,bool);
const char* live_reason();
bool resolve(const Key&,Resolved&,bool);
bool transform(uint32_t id,kja_vec3& feet,float& yaw){
 if(!motion.active||controller.stage==Stage::idle)return return13n(id,yaw); // DUEL13N: player yaw return blend (feet untouched)
 if(const char* why=live_reason()){end(why,false);return false;}
 for(unsigned i=0;i<2;++i)if(sides[i].key.id==id){
  if(!cfg.admit){feet=motion.feet[i];yaw=motion.yaw[i];shown_yaw[i]=yaw;shown[i]=true;return true;}
  const double t=blend_t();
  if(!motion.captured[i]){motion.captured[i]=true;motion.t0[i]=t;
   if(kja::finite(feet)&&std::isfinite(yaw)){motion.from[i]=feet;motion.yaw0[i]=yaw;}else {motion.from[i]=motion.feet[i];motion.yaw0[i]=motion.yaw[i];}
   {const double gx=double(motion.feet[i].x)-motion.from[i].x,gy=double(motion.feet[i].y)-motion.from[i].y,gap=std::sqrt(gx*gx+gy*gy);motion.stretch[i]=1.0; // SLIDE41
    if(slide41_cm_s&&cfg.in_ms&&t<.95){const double want=std::fmin(double(slide41_max_ms),gap*100000.0/double(slide41_cm_s));
     motion.stretch[i]=std::fmax(1.0,want/(double(cfg.in_ms)*(1.0-std::fmax(0.0,t))));}}
   if(cfg.trace){const float dx=motion.feet[i].x-motion.from[i].x,dy=motion.feet[i].y-motion.from[i].y;
    log("DUEL13M blend event=%u side=%u t0=%.2f yaw0=%.3f yaw1=%.3f turn_deg=%.0f display_gap_m=%.3f in_ms=%u",request.event,i,t,double(motion.yaw0[i]),double(motion.yaw[i]),
     double(std::abs(wrap_pi(motion.yaw[i]-motion.yaw0[i]))*180.f/Pi),double(std::sqrt(dx*dx+dy*dy)),cfg.in_ms);
    if(motion.stretch[i]>1.0)log("SLIDE41 event=%u side=%u blend_ms=%.0f",request.event,i,double(cfg.in_ms)*(1.0-std::fmax(0.0,t))*motion.stretch[i]);}}
  const float f=float(rebased(motion.t0[i]+(t-motion.t0[i])/motion.stretch[i],motion.t0[i])); // SLIDE41
  feet={motion.from[i].x+(motion.feet[i].x-motion.from[i].x)*f,motion.from[i].y+(motion.feet[i].y-motion.from[i].y)*f,motion.from[i].z+(motion.feet[i].z-motion.from[i].z)*f};
  yaw=wrap_pi(motion.yaw0[i]+wrap_pi(motion.yaw[i]-motion.yaw0[i])*f);shown_yaw[i]=yaw;shown[i]=true;return true;}
 return false;
}
bool acquire_motion(){
 if(!cfg.pair_lock)return true;
 const auto* a=find(status.actors,status.count,request.side[0].key);const auto* b=find(status.actors,status.count,request.side[1].key);
 if(!a||!b||!locked_pair(status,request,*a,*b)){acquire_why="lock_receipt";return false;}
 Resolved r[2];kja_vec3 k2[2]{};for(unsigned i=0;i<2;++i){if(!resolve(sides[i].key,r[i],true)){acquire_why=resolve_why;return false;}k2[i]=kja_vfx_native::at<kja_vec3>(r[i].server,0x94);if(!kja::finite(k2[i])){acquire_why="feet_nonfinite";return false;}}
 const float units=shared?shared->units_per_metre:0;if(!(units>0)){acquire_why="units";return false;}
 const bool v2=cfg.admit&&status.admit>=2;motion={};
 if(v2){const auto& l=status.lock;if(l.event!=request.event){acquire_why="lock_block_event";return false;}
  // DUEL13M: ONE feet source per actor at the lock tick = the JA origin it froze at (+ the validated slot), with K2's
  // walkmesh height. The K2 server feet are only compared (they can be one K2/JA frame old).
  for(unsigned i=0;i<2;++i){const float jx=l.origin[i][0]/units,jy=l.origin[i][1]/units;
   lock_delta_u[i]=std::sqrt((k2[i].x-jx)*(k2[i].x-jx)+(k2[i].y-jy)*(k2[i].y-jy))*units;
   if(!(lock_delta_u[i]<=32.f)){acquire_why="feet_delta";return false;}
   kja_vec3 t{l.target[i][0]/units,l.target[i][1]/units,(l.target[i][2]+l.feet_dz[i])/units};if(!kja::finite(t)){acquire_why="feet_nonfinite";return false;}
   const float mx=l.target[i][0]-l.origin[i][0],my=l.target[i][1]-l.origin[i][1];lock_slot_u[i]=std::sqrt(mx*mx+my*my);
   float z=0;lock_walk[i]=kja_enemy_native::walk_height(sides[i].key.id,t,z)&&std::isfinite(z)&&std::abs(z-t.z)*units<=18.f;
   if(lock_walk[i])t.z=z;else if(lock_slot_u[i]>.25f){acquire_why="slot_blocked";if(cfg.trace)log("DUEL13M receiver slot_blocked event=%u side=%u test=k2_walkmesh slot_u=%.1f",request.event,i,double(lock_slot_u[i]));return false;}else t.z=k2[i].z;
   motion.feet[i]=t;}
 }else for(unsigned i=0;i<2;++i)motion.feet[i]=k2[i];
 const kja_vec3 delta{motion.feet[1].x-motion.feet[0].x,motion.feet[1].y-motion.feet[0].y,motion.feet[1].z-motion.feet[0].z};
 if(!fit(a->shape,b->shape,(delta.x*delta.x+delta.y*delta.y+delta.z*delta.z)*units*units)){acquire_why="fit";return false;}
 if(std::abs(delta.z)*units>18){acquire_why="height";return false;}
 for(unsigned i=0;i<2;++i)motion.yaw[i]=std::atan2(motion.feet[1-i].y-motion.feet[i].y,motion.feet[1-i].x-motion.feet[i].x);
 motion.qpc0=v2?status.lock.qpc:kja::now();
 motion.active=true;cfg.ack_state|=4;cfg.lock_until_qpc=kja::now()+kja::frequency()*cfg.duration/1000;
 for(unsigned i=0;i<2;++i){const auto cl=kja_vfx_native::client();const auto cc=cl?kja_blaster02_native::Runtime::client_creature(cl,sides[i].key.id):0;
  float q[4]={std::cos((motion.yaw[i]-1.5707963f)*.5f),0,0,std::sin((motion.yaw[i]-1.5707963f)*.5f)};
  if(!kja_enemy_native::write_server_raw(r[i].server,motion.feet[i],motion.yaw[i])){acquire_why="server_write";return false;}
  if(!kja_enemy_native::write_client(cc,motion.feet[i],motion.yaw[i])){acquire_why="client_write";return false;}
  if(!kja_enemy_native::write_gob(r[i].gob,motion.feet[i],q)){acquire_why="gob_write";return false;}
 }
 if(cfg.trace){if(v2)log("DUEL13M lock event=%u feet_source=ja_origin k2_vs_ja_u=%.1f/%.1f slot_u=%.1f/%.1f walkmesh=%d/%d dist_u=%.1f turn_blend_ms=%u",request.event,double(lock_delta_u[0]),double(lock_delta_u[1]),double(lock_slot_u[0]),double(lock_slot_u[1]),int(lock_walk[0]),int(lock_walk[1]),
   double(std::sqrt(delta.x*delta.x+delta.y*delta.y+delta.z*delta.z)*units),cfg.in_ms);
  else log("DUELFX13L lock event=%u both=1 positions=unchanged wait_frames=0 blend_ms=%u/%u",request.event,cfg.in_ms,cfg.out_ms);}
 return true;
}
// Hit's cdecl callback consumes client attack data at stack argument 3.
// Exact installed-EXE pin; sounds/Contact/HitParry/Clash retain their original callbacks.
uintptr_t hit_trampoline=0;bool hit_gate_ready=false;uint32_t hit_suppressed=0,hit_at_begin=0;
struct RetiredHit {uint32_t id=0;uint64_t until=0;} retired_hit[4];unsigned retired_next=0;
void retire_hit(uint32_t id){retired_hit[retired_next++%4]={id,GetTickCount64()+4000};}
bool __cdecl block_hit(uintptr_t context){
 if(GetCurrentThreadId()!=game_thread)return false;
 const auto now=GetTickCount64();const bool active=controller.stage!=Stage::idle;
 bool guard=active;for(const auto& r:retired_hit)guard=guard||(r.until>now);
 if(!guard)return false;
 uint32_t id=0;const bool readable=context&&kja_pose::copy_read(context+4,&id,4);
 bool block=block_native_hit(active,readable,id,sides[0].key.id,sides[1].key.id);
 for(const auto& r:retired_hit)if(r.until>now)block=block||block_native_hit(true,readable,id,r.id,r.id);
 if(block)++hit_suppressed;return block;
}
__declspec(naked) void hit_dispatch(){
 __asm {
  pushfd
  pushad
  mov eax, dword ptr [esp+48]
  push eax
  call block_hit
  add esp, 4
  test eax, eax
  jz forward_hit
  popad
  popfd
  xor eax, eax
  ret
 forward_hit:
  popad
  popfd
  jmp dword ptr [hit_trampoline]
 }
}
bool install_hit_gate(){
 if(hit_trampoline){uint8_t current[5]{};if(!kja_pose::copy_read(0x7631d0,current,5)||current[0]!=0xe9)return false;int32_t rel=0;memcpy(&rel,current+1,4);return uintptr_t(0x7631d5+rel)==reinterpret_cast<uintptr_t>(&hit_dispatch);}
 const uintptr_t site=0x7631d0;
 if(!kja_run_generation_native::exact_hash(site,0x603,"98c2e3a392fd3e29cf9145a5a92899a07c49449ad6024000feaf2fa6955ef870"))return false;
 const uint8_t bytes[5]={0x55,0x8b,0xec,0x6a,0xff};
 if(memcmp(reinterpret_cast<void*>(site),bytes,5))return false;
 auto* code=static_cast<uint8_t*>(VirtualAlloc(nullptr,16,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));if(!code)return false;
 memcpy(code,bytes,5);code[5]=0xe9;const uint32_t back=uint32_t(site+5-reinterpret_cast<uintptr_t>(code+10));memcpy(code+6,&back,4);
 DWORD old=0;if(!VirtualProtect(code,16,PAGE_EXECUTE_READ,&old)){VirtualFree(code,0,MEM_RELEASE);return false;}
 FlushInstructionCache(GetCurrentProcess(),code,16);
 if(!VirtualProtect(reinterpret_cast<void*>(site),5,PAGE_EXECUTE_READWRITE,&old)){VirtualFree(code,0,MEM_RELEASE);return false;}
 hit_trampoline=reinterpret_cast<uintptr_t>(code);uint8_t jump[5]={0xe9};const uint32_t delta=uint32_t(reinterpret_cast<uintptr_t>(&hit_dispatch)-(site+5));memcpy(jump+1,&delta,4);
 memcpy(reinterpret_cast<void*>(site),jump,5);DWORD ignored=0;VirtualProtect(reinterpret_cast<void*>(site),5,old,&ignored);FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(site),5);return true;
}
// DUEL13M: the same conjunction as the 13l scope(), term by term, so the first failing term can be logged.
const char* scope_term(){
 if(!enabled)return "disabled";if(faulted)return "faulted";if(GetCurrentThreadId()!=game_thread)return "thread";
 if(!control.active)return "control_inactive";if(!control.requested)return "control_unrequested";if(control.combat_mode!=KJA_COMBAT_ACTION)return "combat_mode";
 if(output.player_owner!=KJA_OWNER_JA)return "player_owner";if(host.paused)return "paused";if(host.gui)return "gui";if(!host.foreground)return "background";
 if(!host.player_valid)return "player_invalid";if(k2_scripted_scene)return "scripted_scene";if(module_rt.held())return "module_held";
 if((cfg.contact_start||cfg.pair_lock)&&!(pose_stream.paired.flags&KJA_JA_THIRD_PERSON)&&!cfg.npc_pairs)return "first_person"; // DUELNPC13P: NPC-only in FP; player requests still refuse below
 if(kja_script_blocked(&output))return "script_blocked";if(control.script_hold)return "script_hold";if(control.resume_wait)return "resume_wait";
 if(control.lease_now())return "lease";if(kja_force02::yielding())return "force_yield";if(kja_item_runtime::animation.live())return "item_animation";
 return nullptr;}
bool scope(){return scope_term()==nullptr;}
// DUEL13N2: freeze the exchange through a short K2 pause/menu. 0 = not holding, 1 = holding, 2 = the pause outlasted the exchange.
void hold13n2_resume(const char* next){
 const uint64_t ms=GetTickCount64(),q=kja::now(),d=ms>=hold13n2_ms0?ms-hold13n2_ms0:0,dq=q>=hold13n2_q0?q-hold13n2_q0:0;
 if(controller.stage!=Stage::idle){controller.began+=d;motion.qpc0+=dq;if(hold13n2_lock0)cfg.lock_until_qpc=hold13n2_lock0+dq;
  hold13n2_total+=uint32_t(d);cfg.reserved13m=hold13n2_total;grace13n2_until=ms+300;
  if(cfg.trace)log("DUEL13N2 resume event=%u term=pause.%s paused_ms=%llu total_ms=%u next=%s verdict=resume_clean",request.event,hold13n2_term,d,hold13n2_total,next);}
 hold13n2_ms0=0;holding13n2=false;cfg.receiver_state&=~1u;
}
int hold13n2_step(){
 if(!pause13n2||controller.stage==Stage::idle||!motion.active){if(hold13n2_ms0)hold13n2_resume("idle");holding13n2=false;return 0;}
 const char* t=scope_term();const bool p=t&&(!std::strcmp(t,"paused")||!std::strcmp(t,"gui")||!std::strcmp(t,"background"));
 if(!p){if(hold13n2_ms0)hold13n2_resume(t?t:"ok");return 0;}
 const uint64_t ms=GetTickCount64(),q=kja::now();const unsigned limit=pause13n2_ms?pause13n2_ms:cfg.duration;
 if(!hold13n2_ms0){hold13n2_ms0=ms;hold13n2_q0=q;hold13n2_lock0=cfg.lock_until_qpc;hold13n2_term=t;
  if(cfg.trace)log("DUEL13N2 hold event=%u term=pause.%s limit_ms=%u verdict=exchange_frozen",request.event,t,limit);}
 if(ms-hold13n2_ms0>limit){holding13n2=false;return 2;}
 holding13n2=true;cfg.on=1;cfg.receiver_state|=1u;cfg.reserved13m=hold13n2_total+uint32_t(ms-hold13n2_ms0);
 if(hold13n2_lock0)cfg.lock_until_qpc=hold13n2_lock0+(q-hold13n2_q0);
 return 1;
}
const char* why13n2_fmt(const char* a,const char* b){sprintf_s(why13n2,"%s.%s",a,b?b:"unknown");return why13n2;}
// DUEL13N2: the JA continuation flag dropped; name why (K2 HP first, then a JA release, whose JA line names its reason).
const char* continuation13n2(){
 if(combat_stream.state.player_hp<=0)return "fighter_died";
 for(const auto& s:sides)if(s.key.id&&s.key.id!=polled_equipment.player_id){const int i=kja_enemy::runtime.owner.find_owning(s.key.id);
  if(i>=0&&kja_enemy::runtime.slot[i].grant.hp<=0)return "fighter_died";}
 if(status.request.event!=request.event||status.lock_event!=request.event)return "ja_released";
 return "actor_unsafe";
}
void gate(const char* why){
 static char last[96]{};static uint32_t a=0,b=0;
 if(!cfg.trace)return;
 if(trace13k){if(!std::strcmp(last,why)&&a==request.side[0].key.id&&b==request.side[1].key.id)return;
  strcpy_s(last,why);a=request.side[0].key.id;b=request.side[1].key.id;
 }else {const auto now=GetTickCount64();if(now<gate_next)return;gate_next=now+1000;}
 log("DUELTRIG13K receiver reason=%s pair=%08x:%08x event=%u keep_ja=1 native_damage_guard=required",why,request.side[0].key.id,request.side[1].key.id,request.event);
}
bool resolve(const Key& key,Resolved& o,bool safety=true){
 using namespace kja_vfx_native;
 o={};const auto now=kja::now(),freq=kja::frequency();const uint32_t area=combat_stream.state.area_id;
 if(!key.valid()||!area||areaId(key.id)!=area){resolve_why="area_or_key";return false;}
 const uintptr_t cl=client(),cc=cl?kja_blaster02_native::Runtime::client_creature(cl,key.id):0;
 if(!cc||(at<uint32_t>(cc,4)&0x7fffffffu)!=key.id){resolve_why="native_creature_identity";return false;}
 const uintptr_t anim=at<uintptr_t>(cc,0x68);if(!anim||at<uint8_t>(anim,0xc6)!=1||at<uintptr_t>(at<uintptr_t>(anim),0x4c)!=0x860ac0){resolve_why="native_animation_owner";return false;}
 o.gob=at<uintptr_t>(anim,0xb8);if(!o.gob){resolve_why="native_body_missing";return false;}
 unsigned right=0,left=0;bool bare355=false;
 if(key.id==polled_equipment.player_id){
  const Key current{polled_equipment.player_id,pose_stream.packet.entity_generation,pose_stream.packet.ownership_epoch+1u,polled_equipment.revision};
  if(!(current==key)||!pose_stream.lease.owned||!pose_stream.enabled||pose_stream.faulted||pose_stream.cache.gob!=o.gob){resolve_why="player_pose_key_lease";return false;}
  if(safety&&(combat_stream.state.player_hp<=0||!fresh(pose_stream.packet.qpc,now,freq)||pose_stream.blend<.999f||pose_stream.flourish_upper>0||pose_stream.cast_upper>0||flourish.withhold())){resolve_why="player_hp_freshness_or_native_layer";return false;}
  o.cache=&pose_stream.cache;o.build=pose_stream.cache_builds+1;o.fp=(pose_stream.paired.flags&KJA_JA_THIRD_PERSON)==0;
  right=polled_equipment.right.weapon_class;left=polled_equipment.left.weapon_class;
  bare355=polled_equipment.right.object_id==KJA_ITEM_NONE&&polled_equipment.left.object_id==KJA_ITEM_NONE;
 }else {auto& rt=kja_enemy::runtime;const int i=rt.owner.find_owning(key.id);if(i<0){resolve_why="npc_owner_missing";return false;}
  auto& r=rt.slot[i];const auto& g=r.grant;const Key current{g.object_id,g.generation,g.owner_epoch,g.loadout_revision};
  if(creature13n&&((g.flags&KJA_NPC_G_TRANSFORM_ONLY)||(kja_eai05::tagged(g)&&(kja_eai05::beast_brain(kja_eai05::brain(g))||kja_eai05::machine_brain(kja_eai05::brain(g)))))){resolve_why="npc_creature_or_droid";return false;} // DUEL13N
  if(!(current==key)||r.gob!=o.gob||!r.pose.lease.owned||r.transform_only||!r.active_echo||!rt.live()||!rt.peer_fresh){resolve_why="npc_pose_key_lease";return false;}
  if(safety&&(g.hp<=0||r.cast.active||!fresh(r.pose.packet.qpc,now,freq)||r.pose.blend<.999f||r.arms.lease.active)){resolve_why="npc_hp_freshness_or_native_layer";return false;}
  o.cache=&r.pose.cache;o.build=r.pose.builds+1;right=g.right.weapon_class;left=g.left.weapon_class;
  bare355=g.right.object_id==KJA_ITEM_NONE&&g.left.object_id==KJA_ITEM_NONE;
 }
 if(!o.cache->map||o.cache->wk.prof||!o.cache->identity()||o.cache->gob!=o.gob){resolve_why="pose_map_identity";return false;}
 const float scale=at<float>(o.gob,0x1e0);if(!std::isfinite(scale)||std::abs(scale-1.f)>.001f){resolve_why="native_scale";return false;}
 o.actor.key=key;o.actor.shape=unsigned(kja_duelfx::shape(right,left));
 if(!o.actor.shape&&duelhand355&&right==KJA_W_NONE&&left==KJA_W_NONE&&bare355)o.actor.shape=unsigned(kja_duelfx::Shape::unarmed); // DUELHAND355
 if(!o.actor.shape){resolve_why="weapon_shape";return false;}
 o.actor.flags=Ready;if(right==KJA_W_MELEE||right==KJA_W_MELEE_STAFF||left==KJA_W_MELEE||left==KJA_W_MELEE_STAFF)o.actor.flags|=Melee;
 o.server=kja_enemy_native::creature(key.id);
 // The installed round gate must suppress damage for BOTH current owned actors.
 // This is an authority check, not a running-round/round-pose readiness test.
 // Native09/waived rounds, Force-cast windows and unowned actors still refuse.
 if(safety&&(!o.server||!kja_cb_gate::original||!kja_cb_gate::suppress||!kja_cb_gate::suppress(o.server))){resolve_why="native_damage_authority";return false;}
 return true;
}
uintptr_t lookup(uintptr_t gob,const char* name){using Find=uintptr_t(__cdecl*)(uintptr_t,const char*);
 for(unsigned off:{0x90u,0x84u}){const auto m=kja_vfx_native::at<uintptr_t>(gob,off);const auto clip=m?reinterpret_cast<Find>(0x4dcf50)(m,name):0;
  if(clip&&!_stricmp(reinterpret_cast<const char*>(clip+8),name))return clip;}return 0;
}
// DUELSYNC13O (build 13o; director: "the enemy character sinks into the ground when the duel animation plays and almost like the
// animation plays too fast"), kja_bridge.ini [kja], default on, 0 = 13n:
//  duelsync13o=1           : the exchange window is sized from the clips (preflight pins every cNaV/cNpV at 1.466670 s) and both
//                            clips play at their authored rate on one uniform clock, as K2 plays them (13n squeezed the whole clip
//                            into duelfx01_duration_ms=1000: 1.39x..1.67x). duelfx01_duration_ms is used only with duelsync13o=0.
//  duelsync13o_rate_pct=100: playback in percent of the authored rate (100..150); window = 1466.67 ms * 100 / rate_pct.
//  duelsync13o_ground=1    : both fighters keep the clip's own rootdummy height (its crouch, authored with its legs) over the gob on
//                            the walkmesh; JA keeps the horizontal root (13n kept the JA root height under the native legs).
//  duelsync13o_cursor=1    : the native-cursor phase test reads QPC stamps (not GetTickCount64 ticks of ~15.6 ms) and accepts the
//                            lead K2's first Animate gives a new run (measured once per side at the first progressed draw, at most
//                            50 ms); a cursor behind the clock by more than 25 ms, or ahead by more than that lead + 25 ms, still ends it.
constexpr double clip13o_s=1.466670; // == the preflight clip_length_pin
bool sync13o=true,cursor13o=true;unsigned rate13o_pct=100,base13o_ms=1000;float speed13o[2]{},length13o[2]{},lead13o[2]{-1.f,-1.f};
uint64_t began13o_q=0,began13o_ms=0,anim13o_q[2]{};bool ground13o_logged[2]{};
kja_duelfx::Timeline timeline13o(unsigned variant,unsigned shape,bool attack){auto t=timeline(variant,shape,attack);
 if(sync13o)for(unsigned i=1;i<4;++i)t.source[i]=t.target[i]*t.source[4];return t;}
void begin13o(){began13o_q=kja::now();began13o_ms=controller.began;anim13o_q[0]=anim13o_q[1]=0;lead13o[0]=lead13o[1]=-1.f;ground13o_logged[0]=ground13o_logged[1]=false;}
double phase13o(unsigned i){const auto f=kja::frequency();if(!cursor13o||!f||!began13o_q||!anim13o_q[i]||!cfg.duration)return -1;
 const double origin=double(began13o_q)+(double(controller.began)-double(began13o_ms))*double(f)/1000.0; // follows DUEL13N2 pause shifts
 return (double(anim13o_q[i])-origin)*1000.0/double(f)/double(cfg.duration);}
bool cursor13o_ok(unsigned i,double err_ms){if(!cursor13o)return std::abs(err_ms)<=25;
 if(lead13o[i]<0){lead13o[i]=float(std::clamp(err_ms,0.0,50.0));
  if(cfg.trace)log("DUELSYNC13O lead event=%u side=%u lead_ms=%.1f err_ms=%.1f clock=qpc allowed_ms=-25..%.0f",request.event,i,double(lead13o[i]),err_ms,25.0+double(lead13o[i]));}
 return err_ms>=-25.0&&err_ms<=25.0+double(lead13o[i]);}
void note13o(unsigned i,float speed,float length){speed13o[i]=speed;length13o[i]=length;if(i!=1)return;
 log("DUELSYNC13O exchange event=%u clips=%s/%s native_s=%.6f/%.6f window_ms=%u rate=%.3f/%.3f timeline=%s",request.event,sides[0].clip,sides[1].clip,
  double(length13o[0]),double(length13o[1]),cfg.duration,double(speed13o[0]),double(speed13o[1]),sync13o?"uniform_authored":"13n_markers");}
void ground13o_seen(uintptr_t body,float ja_z,float clip_z,float w){if(w<.999f)return;
 for(unsigned i=0;i<2;++i)if(sides[i].lease.gob==body&&!ground13o_logged[i]){ground13o_logged[i]=true;
  if(cfg.trace)log("DUELSYNC13O ground event=%u side=%u id=%08x clip=%s root_z_ja=%.3f root_z_clip=%.3f shown=clip shift_m=%+.3f (13n: + = sank by it, - = floated)",
   request.event,i,sides[i].key.id,sides[i].clip,double(ja_z),double(clip_z),double(clip_z-ja_z));}}
// DUEL13J: contact requests resolve CURRENT native actors directly; no K2 round pose is read or awaited.
bool preflight(unsigned i){auto& s=sides[i];Resolved r{};
 if(const char* why=npc13p_reason()){gate(why);return false;} // DUELNPC13P
 if(!hit_gate_ready){gate("native_hit_guard");return false;}
 if(!resolve(request.side[i].key,r)){gate(resolve_why);return false;}
 if(r.actor.shape!=request.side[i].shape){gate("native_weapon_shape");return false;}
 s={};s.key=request.side[i].key;s.shape=r.actor.shape;s.pose_generation=r.cache->generation;s.build=r.build;s.fp=r.fp;
 const auto names=kja_duelfx::clips(kja_duelfx::Shape(s.shape),request.variant);const char* wanted=i?names.parry:names.attack;if(!wanted){gate("clip_family");return false;}strcpy_s(s.clip,wanted);
 const auto clip=lookup(r.gob,s.clip);if(!clip){gate("clip_missing");return false;}const float length=kja_vfx_native::at<float>(clip,0x50);
 if(!std::isfinite(length)||std::abs(length-1.466670f)>.002f){gate("clip_length_pin");return false;}
 kja_blaster02_native::NativeRuns op;if(!op.available()){gate("native_run_capability");return false;}const auto scan=kja_runown::Lease::scan(op,r.gob,s.clip,0x4b);
 if(!scan.valid||scan.names){gate("native_run_conflict");return false;}
 if(kja_vfx_native::at<uintptr_t>(kja_vfx_native::at<uintptr_t>(r.gob),0x18)!=0x4e3270){gate("native_start_pin");return false;}return true;
}
bool start(unsigned i){auto& s=sides[i];Resolved r{};if(!resolve(s.key,r)){start_why=resolve_why;return false;}if(r.build!=s.build||r.cache->generation!=s.pose_generation){start_why="pose_build_or_generation";return false;}
 const auto clip=lookup(r.gob,s.clip);if(!clip){start_why="clip_lookup";return false;}kja_blaster02_native::NativeRuns op;
 const auto prior=kja_runown::Lease::scan(op,r.gob,s.clip,0x4b);if(!prior.valid||prior.names){start_why="prior_run";return false;}
 const auto model=kja_vfx_native::at<uintptr_t>(r.gob,0x84),root=kja_vfx_native::at<uintptr_t>(r.gob,0x98);
 const auto t=timeline13o(request.variant,s.shape,i==0);const float speed=rate(t,0,cfg.duration); // DUELSYNC13O: uniform authored clock
 kja_vfx_native::vf<void(__thiscall*)(void*,const char*,float,unsigned,float)>(r.gob,0x18)(reinterpret_cast<void*>(r.gob),s.clip,speed,0x4b,.001f);
 if(!s.lease.capture(op,r.gob,model,root,clip,s.clip,0x4b)){start_why="lease_capture";return false;}
 s.initial=s.cursor=kja_vfx_native::at<float>(s.lease.run,0x10);if(!(std::isfinite(s.cursor)&&s.cursor>=0&&s.cursor<.05f)){start_why="cursor_initial";return false;}note13o(i,speed,kja_vfx_native::at<float>(clip,0x50));return true;
}
bool release(unsigned i){auto& s=sides[i];if(!s.lease.valid())return true;
 // Release through a freshly resolved CURRENT native actor/body even after JA pose ownership was withdrawn.
 // This avoids orphaning a run on pause/handback/weapon changes. A departed/replaced tree is never chased.
 using namespace kja_vfx_native;
 uintptr_t current=0;
 if(combat_stream.state.host_epoch==request.host&&combat_stream.state.area_id==request.area&&areaId(s.key.id)==request.area){
  const auto cl=client(),cc=cl?kja_blaster02_native::Runtime::client_creature(cl,s.key.id):0;
  if(cc&&(at<uint32_t>(cc,4)&0x7fffffffu)==s.key.id){const auto anim=at<uintptr_t>(cc,0x68);
   if(anim&&at<uint8_t>(anim,0xc6)==1&&at<uintptr_t>(at<uintptr_t>(anim),0x4c)==0x860ac0)current=at<uintptr_t>(anim,0xb8);}
 }
 if(!current||current!=s.lease.gob){s.lease.clear();return false;}
 kja_blaster02_native::NativeRuns op;const bool was_owned=s.lease.presence(op,current,s.clip)==kja_runown::Presence::owned;
 const bool ok=s.lease.release(op,current,s.clip);if(was_owned&&!ok)faulted=true;s.lease.clear();return ok;
}
#include "dueldmg_DUELDMG13O_v001.inl" // DUELDMG13O: one K2 attack outcome per exchange
void end(const char* why,bool normal=false){if(controller.stage==Stage::idle)return;
 const bool npc13p_start_failed=npc13p_pair()&&(!dmg13o.active||dmg13o.event!=request.event);
 bool a=false,b=false;__try{a=release(0);b=release(1);}__except(EXCEPTION_EXECUTE_HANDLER){sides[0].lease.clear();sides[1].lease.clear();}
 if(!a)retire_hit(sides[0].key.id);if(!b)retire_hit(sides[1].key.id);
 ret13n.active=false; // DUEL13N: the player's displayed yaw returns from the last shown exchange yaw
 if(return13n_ms&&motion.active)for(unsigned i=0;i<2;++i)if(shown[i]&&sides[i].key.id==polled_equipment.player_id){ret13n={sides[i].key.id,shown_yaw[i],kja::now(),true};
  if(cfg.trace)log("DUEL13N return event=%u side=%u yaw=%.3f ms=%u reason=%s",request.event,i,double(shown_yaw[i]),return13n_ms,why?why:"none");}
 shown[0]=shown[1]=false;
 hold13n2_ms0=0;holding13n2=false;grace13n2_until=0;cfg.receiver_state&=~1u; // DUEL13N2
 motion.active=false;cfg.ack_state=(cfg.ack_state|2)&~4u;cfg.lock_until_qpc=0;
 if(mapping.data){cfg.qpc=kja::now();write(mapping.data->cfg,cfg);} // same-call revocation, including render-time aborts
 if(cfg.trace)log("DUELFX13L unlock event=%u frame=%u reason=%s both=1",request.event,frame,why);
 if(normal)log("DUELFX01 end pair=%08x:%08x event=%u reason=complete elapsed_ms=%llu release_a=%s release_b=%s",sides[0].key.id,sides[1].key.id,request.event,GetTickCount64()-controller.began,a?"ack":"retired_or_fault",b?"ack":"retired_or_fault");
 else log("DUELFX01 abort pair=%08x:%08x event=%u reason=%s keep_ja=1 release_a=%s release_b=%s",sides[0].key.id,sides[1].key.id,request.event,why,a?"ack":"retired_or_fault",b?"ack":"retired_or_fault");
 if(npc13p_start_failed){++npc13p_refused;if(cfg.trace)log("DUELNPC13P refuse side=k2 event=%u pair=%08x:%08x damage=0 reason=%s",request.event,request.side[0].key.id,request.side[1].key.id,why?why:"native_start_rollback");npc13p_status("start_rollback");}
 dmg13o_end(why,normal); // DUELDMG13O
 log("DUELFX01 events event=%u native_hit_events_suppressed=%u damage_dispatch_added=%u contact_parry_clash_sounds=original",request.event,hit_suppressed-hit_at_begin,dmg13o_added());
 controller.reset();
}
const char* live_reason(){
 Status latest{};if(mapping.data&&read(mapping.data->status,latest))status=latest;
 const int h13n2=hold13n2_step();if(h13n2==2)return "menu_pause"; // DUEL13N2: a short K2 pause/menu holds the exchange
 if(h13n2!=1){if(const char* t=scope_term())return reasons13n2?why13n2_fmt("scope",t):"scope_or_view";}
 if(status.host!=combat_stream.state.host_epoch||status.area!=combat_stream.state.area_id)return reasons13n2?"area_change":"host_or_area";
 if(status.session!=producer||(!fresh(status.qpc,kja::now(),kja::frequency())&&!holding13n2&&GetTickCount64()>=grace13n2_until))return "stale_producer"; // DUEL13N2: JA pauses with K2
 const Actor* a=find(status.actors,status.count,sides[0].key);const Actor* b=find(status.actors,status.count,sides[1].key);
 if(!a||!b)return "actor_key_or_equipment";
 if(const char* why=npc13p_reason())return why; // DUELNPC13P
 if(!continuation(cfg,*a)||!continuation(cfg,*b))return reasons13n2?continuation13n2():"actor_pain_lock_hold_or_death";
 if(a->shape!=sides[0].shape||b->shape!=sides[1].shape)return "weapon_shape";
 if(motion.active){if(!locked_pair(status,request,*a,*b))return "pair_lock_lost";}
 else if(!geometry(*a,*b))return "contact_fit_facing_or_motion";
 return nullptr;
}
// KjaPoseBeforeSkin is after ordinary native Animate. Cull and tick are not.
void animated(uintptr_t body,uint32_t f){for(auto& s:sides)if(s.lease.gob==body&&s.animated_frame!=f){s.animated_frame=f;s.animated_ms=GetTickCount64();anim13o_q[&s-sides]=kja::now();}}
double phase_at(const kja_duelfx::Timeline& t,float cursor){for(unsigned j=1;j<5;++j)if(cursor<=t.source[j])
 return t.target[j-1]+(cursor-t.source[j-1])*(t.target[j]-t.target[j-1])/(t.source[j]-t.source[j-1]);return 1;}
bool sample(unsigned i,uint64_t ms,bool tune){auto& s=sides[i];Resolved r{};
 if(!resolve(s.key,r)){sample_why=resolve_why;return false;}
 if(s.fp!=r.fp||r.build!=s.build||r.cache->generation!=s.pose_generation){sample_why="pose_identity_changed";return false;}
 kja_blaster02_native::NativeRuns op;if(s.lease.presence(op,r.gob,s.clip)!=kja_runown::Presence::owned){sample_why="native_run_owner_lost";return false;}
 const float cursor=kja_vfx_native::at<float>(s.lease.run,0x10),native_weight=kja_vfx_native::at<float>(s.lease.run,0x14);
 const float previous=s.cursor;const int probe=native_probe(s.initial,previous,cursor,native_weight);if(probe<0){sample_why="native_cursor_invalid_or_reversed";return false;}
 s.cursor=cursor;s.engine_weight=native_weight;if(probe>0)s.progressed=true;
 if(controller.stage==Stage::playing&&native_weight<=.001f){sample_why="native_weight_zero";return false;}
 const auto t=timeline13o(request.variant,s.shape,i==0);const double phase=double(ms-controller.began)/cfg.duration;
 // Only a proven post-Animate body draw supplies a current native cursor.
 // Cull/tick keep all identity/ownership/cursor/weight checks, but cannot compare
 // a previous animation tick to the new frame's wall clock.
 const double q13o=phase13o(i);const double sampled_phase=cfg.cursor_phase?(q13o>=0?q13o:double(s.animated_ms-controller.began)/cfg.duration):phase; // DUELSYNC13O: QPC
 if((!cfg.cursor_phase||(!tune&&s.animated_frame==frame))&&s.progressed&&!cursor13o_ok(i,(phase_at(t,cursor)-sampled_phase)*cfg.duration)){
  sample_why="native_cursor_phase";
  if(cfg.trace)log("DUELFX13L sample event=%u side=%u frame=%u phase=%.4f cursor=%.4f previous=%.4f weight=%.3f reason=%s",request.event,i,frame,sampled_phase,double(cursor),double(previous),double(native_weight),sample_why);
  return false;
 }
 if(tune){const float correction=float((t.cursor(phase)-cursor)*5);kja_vfx_native::at<float>(s.lease.run,4)=std::clamp(rate(t,phase,cfg.duration)+correction,.5f,2.5f);}
 return true;
}
float weight_raw(uintptr_t body,uint32_t render_frame){if(controller.stage==Stage::idle)return 0;
 unsigned side=2;for(unsigned i=0;i<2;++i)if(sides[i].lease.gob==body)side=i;if(side==2)return 0;
 const auto now=GetTickCount64();if(const char* why=live_reason()){end(why);return 0;}
 if(holding13n2)return sides[side].fp?0.f:controller.weight(cfg,hold13n2_ms0); // DUEL13N2: frozen through a short pause
 if(controller.expired(now,cfg.duration)){end("complete",true);return 0;}
 if(!sample(0,now,false)||!sample(1,now,false)){end(sample_why);return 0;}
 controller.progress(sides[0].progressed,sides[1].progressed,now);
 if(controller.timed_out(now)){end("progress_timeout");return 0;}
 if(sides[side].fp)return 0; // first version: ordinary FP arms, no camera ownership
 return controller.weight(cfg,now);
}
float weight(uintptr_t body,uint32_t f){__try{return weight_raw(body,f);}__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;end("sample_exception");return 0;}}
bool presenting(uint32_t actor){if(controller.stage!=Stage::playing||controller.render_frame!=frame||controller.weight(cfg,GetTickCount64())<=0)return false;
 for(unsigned i=0;i<2;++i)if(sides[i].key.id==actor&&!sides[i].fp&&(controller.rendered&(1u<<i)))return true;return false;
}
void applied(uintptr_t body,uint32_t f,float w){if(!(w>0)||controller.stage!=Stage::playing)return;
 // Native attachment Gobs are world-space. Refresh them NOW, before SABERVFX's measured emitter callback overwrites its sample.
 const auto sent=dependents_sent,faults=dependents_faults;update_dependents(body);
 if(dependents_sent==sent||dependents_faults!=faults){Resolved r{};bool have=false;for(unsigned i=0;i<2;++i)if(sides[i].lease.gob==body)have=resolve(sides[i].key,r,false);
  end("attachment_update");if(have&&r.cache&&r.cache->identity()){uint64_t ignored=0;r.cache->restore();r.cache->apply(ignored);}return;}
 for(unsigned i=0;i<2;++i)if(sides[i].lease.gob==body&&controller.applied(i,f,required)){
  cfg.ack_state|=1;
  log("DUELFX01 commit pair=%08x/%u/%u:%08x/%u/%u event=%u phase=%.3f native_cursors=%.4f,%.4f native_weights=%.3f,%.3f rendered=%u camera=unchanged hit_source=existing",
   sides[0].key.id,sides[0].key.generation,sides[0].key.owner_epoch,sides[1].key.id,sides[1].key.generation,sides[1].key.owner_epoch,request.event,
   double(GetTickCount64()-controller.began)/cfg.duration,double(sides[0].cursor),double(sides[1].cursor),double(sides[0].engine_weight),double(sides[1].engine_weight),required);
 }
}
void ready(){cfg.count=0;if(!hit_gate_ready)return;Resolved r{};Key k{polled_equipment.player_id,pose_stream.packet.entity_generation,pose_stream.packet.ownership_epoch+1u,polled_equipment.revision};
 if(resolve(k,r))cfg.actors[cfg.count++]=r.actor;
 auto& rt=kja_enemy::runtime;for(unsigned i=0;i<KJA_NPC_SLOTS&&cfg.count<Actors;++i){const auto& g=rt.slot[i].grant;
  k={g.object_id,g.generation,g.owner_epoch,g.loadout_revision};if(resolve(k,r))cfg.actors[cfg.count++]=r.actor;}
}
// DUEL13M: transport state, scope term and producer summary, each logged on change only.
Wire wire_last=Wire(0xff);unsigned wire_logs=0;uint64_t stale_since=0,probe_next=0;bool legacy_seen=false;const char* scope_last="init";
void wire(Wire w,uint32_t age_ms){const auto now=GetTickCount64();
 if(w==Wire::status_stale||w==Wire::mapping_open_fail){if(!stale_since)stale_since=now;
  if(now-stale_since>2000&&now>=probe_next){probe_next=now+5000;legacy_seen=Mapping::legacy_peer();}
  if(legacy_seen)w=Wire::legacy_peer;}else {stale_since=0;legacy_seen=false;}
 if(w==Wire::status_stale&&age_ms<500&&wire_last==Wire::ok)return; // one late JA frame is not a transport state
 if(w==wire_last)return;wire_last=w;++wire_logs;
 if(wire_logs<=30||wire_logs%100==0)log("DUEL13M transport side=k2 state=%s age_ms=%u local=%u seen=%u transitions=%u",wire_name(w),age_ms,Version,mapping.seen_version,wire_logs);
}
Counters sum_last{};uint64_t sum_next=0;uint32_t sum_area=0,sum_session=0;
void summary(bool force){
 if(!cfg.summary_s||!cfg.admit)return;const auto now=GetTickCount64();if(!force&&now<sum_next)return;sum_next=now+uint64_t(cfg.summary_s)*1000;
 const Counters& c=status.counters;if(!std::memcmp(&c,&sum_last,sizeof c))return;
 if(sum_session!=status.session){sum_last={};sum_session=status.session;}
 auto d=[](uint32_t now_v,uint32_t then_v){return now_v>=then_v?now_v-then_v:now_v;};
 uint32_t contacts=0,src[Sources]{};for(unsigned i=0;i<Sources;++i){src[i]=d(c.contacts[i],sum_last.contacts[i]);contacts+=src[i];}
 char refused[256]{},released[192]{};unsigned used[6]{};unsigned nused=0;
 for(unsigned k=0;k<6;++k){unsigned best=0;uint32_t bv=0;for(unsigned i=1;i<Reasons;++i){bool taken=false;for(unsigned j=0;j<nused;++j)taken=taken||used[j]==i;
   const uint32_t v=d(c.refused[i],sum_last.refused[i]);if(!taken&&v>bv){bv=v;best=i;}}
  if(!best)break;used[nused++]=best;char one[48];sprintf_s(one,"%s%s:%u",k?",":"",reason_names()[best],bv);strcat_s(refused,one);}
 for(unsigned i=0;i<Releases;++i){const uint32_t v=d(c.released[i],sum_last.released[i]);if(v&&release_names()[i][0]){char one[64];sprintf_s(one,"%s%s:%u",released[0]?",":"",release_names()[i],v);strcat_s(released,one);}}
 log("DUEL13M producer_summary window_s=%u contacts=%u src=%u/%u/%u/%u refused{%s} rolls=%u accepts=%u forced=%u locks=%u releases{%s}%s",cfg.summary_s,contacts,src[0],src[1],src[2],src[3],refused,
  d(c.rolls,sum_last.rolls),d(c.accepts,sum_last.accepts),d(c.forced,sum_last.forced),d(c.locks,sum_last.locks),released,force?" flush=area_or_session":"");
 sum_last=c;
}
const char* sub(const char* step,const char* why){sprintf_s(why_buf,"%s.%s",step,why?why:"unknown");return why_buf;}
void tick_raw(){dmg13o_service(); /* DUELDMG13O */if(!mapping.open()){wire(mapping.state,0);return;}cfg.qpc=kja::now();cfg.host=combat_stream.state.host_epoch;cfg.area=combat_stream.state.area_id;
 // DUELNPC13P: bit 1 is NPC-only first-person scope (bit 0 remains the DUEL13N2 pause hold).
 if(cfg.npc_pairs&&!(pose_stream.paired.flags&KJA_JA_THIRD_PERSON))cfg.receiver_state|=2u;else cfg.receiver_state&=~2u;
 const char* term=scope_term();cfg.on=term?0:1;const int h13n2=hold13n2_step();if(h13n2==2)end("menu_pause"); // DUEL13N2: keeps Cfg.on, receiver_state and the deadline while holding
 if(cfg.admit&&cfg.trace&&std::strcmp(term?term:"ok",scope_last)){scope_last=term?term:"ok";log("DUEL13M scope on=%u term=%s",cfg.on,scope_last);}
 if(cfg.area!=sum_area){if(sum_area)summary(true);sum_area=cfg.area;}
 Status next{};const bool got=read(mapping.data->status,next);const auto qnow=kja::now(),qf=kja::frequency();
 wire(!got?Wire::status_torn:!fresh(next.qpc,qnow,qf)?Wire::status_stale:(next.host!=cfg.host||next.area!=cfg.area)?Wire::host_area:Wire::ok,
  got&&qf&&next.qpc&&qnow>=next.qpc?uint32_t(std::min<uint64_t>((qnow-next.qpc)*1000/qf,0xffffffffu)):0xffffffffu);
 if(controller.stage!=Stage::idle&&(h13n2==1||GetTickCount64()<grace13n2_until)&&(!got||!fresh(next.qpc,kja::now(),kja::frequency()))&&(!got||(next.host==cfg.host&&next.area==cfg.area))){write(mapping.data->cfg,cfg);return;} // DUEL13N2
 if(!got||!fresh(next.qpc,kja::now(),kja::frequency())||next.host!=cfg.host||next.area!=cfg.area){if(controller.stage!=Stage::idle)end(!reasons13n2?"stale_or_area_load":got&&(next.host!=cfg.host||next.area!=cfg.area)?"area_change":"stale_producer");cfg.count=0;write(mapping.data->cfg,cfg);return;}
 if(producer!=next.session){end("producer_session");controller.seen=0;producer=next.session;}
 status=next;summary(false);
 if(controller.stage!=Stage::idle){const auto ms=GetTickCount64();
  if(const char* why=live_reason())end(why);
  else if(holding13n2){} // DUEL13N2: frozen through a short pause (no expiry, no cursor test)
  else if(controller.expired(ms,cfg.duration))end("complete",true);
  else if(!sample(0,ms,true)||!sample(1,ms,true))end(sample_why);
  else if(controller.timed_out(ms))end("progress_timeout");
  else dmg13o_step(); // DUELDMG13O: the attack clip reached its Hit event
 }
 const auto& q=status.request;
 if(q.event&&q.event!=controller.seen&&controller.stage==Stage::idle){request=q;cfg.ack_event=q.event;cfg.ack_session=status.session;cfg.ack_state=0;
  const char* why=(!npc13p_pair()&&(cfg.receiver_state&2u))?"first_person":request_reason(cfg,status,q,kja::now(),kja::frequency());
  const bool ok=!why&&preflight(0)&&preflight(1)&&(!npc13p_pair()||dmg13o.on); // DUELNPC13P: no damage-free NPC presentation
  if(!controller.begin(q.event,GetTickCount64(),ok)){cfg.ack_state=2;if(why)gate(why);
   if(npc13p_pair()){++npc13p_refused;if(cfg.trace)log("DUELNPC13P refuse side=k2 event=%u pair=%08x:%08x damage=0 reason=%s",
    q.event,q.side[0].key.id,q.side[1].key.id,why?why:!dmg13o.on?"damage_off":"native_preflight");npc13p_status("refused");}
   if(cfg.admit&&cfg.trace)log("DUEL13M receiver refused event=%u reason=%s first_failing=%s",q.event,why?why:"preflight",why?"request":"preflight");}
  else {begin13o();hit_at_begin=hit_suppressed;required=3;hold13n2_total=0;hold13n2_ms0=0;holding13n2=false;grace13n2_until=0;cfg.reserved13m=0;cfg.receiver_state&=~1u;for(unsigned i=0;i<2;++i)if(sides[i].fp)required&=~(1u<<i);
   if(!acquire_motion())end(cfg.admit?sub("pair_lock_acquire",acquire_why):"pair_lock_acquire");
   else if(!start(0))end(cfg.admit?sub("native_start_rollback.a",start_why):"native_start_rollback");
   else if(!start(1))end(cfg.admit?sub("native_start_rollback.b",start_why):"native_start_rollback");
   else {dmg13o_begin(); /* DUELDMG13O */if(npc13p_pair()){++npc13p_admitted;if(cfg.trace)log("DUELNPC13P admit side=k2 event=%u pair=%08x:%08x damage=0 reason=native_pair_ready max=1 round_gate=both_verified camera=unchanged",q.event,sides[0].key.id,sides[1].key.id);npc13p_status("admit");}gate("preflight_pass");if(cfg.contact_start)log("DUEL13J contact_start event=%u source=JA_contact readiness=direct_native_pair k2_round_pose=unused third_person=1 hit_guard=%d",q.event,int(hit_gate_ready));log("DUELFX01 prepare pair=%08x:%08x event=%u a=%s b=%s pins=ok contact_fit=ok result=ready pin_scope=name_length_model_run contact_fit_basis=offline_estimate",sides[0].key.id,sides[1].key.id,q.event,sides[0].clip,sides[1].clip);}
  }
 }
 if(cfg.contact_start){cfg.count=0;npc13p_peers();}else ready();if(!cfg.contact_start&&cfg.on&&cfg.count<2&&GetTickCount64()>=gate_next){gate_next=GetTickCount64()+5000;log("DUELFX01 gate reason=readiness pair=none detail=pose_or_round_suppression ready_actors=%u keep_ja=1",cfg.count);}write(mapping.data->cfg,cfg);
}
void tick(){__try{tick_raw();}__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;end("tick_exception");}}
unsigned integer(const wchar_t* ini,const wchar_t* key,int def,int lo,int hi){wchar_t s[32]{},d[32]{};_snwprintf_s(d,32,_TRUNCATE,L"%d",def);GetPrivateProfileStringW(L"kja",key,d,s,32,ini);return unsigned(std::clamp(_wtoi(s),lo,hi));}
// DUELSYNC13O: switches, the clip-sized window and the pose-composition seam (one config line per configure).
void configure13o(const wchar_t* ini){base13o_ms=cfg.duration;sync13o=integer(ini,L"duelsync13o",1,0,1)!=0;rate13o_pct=integer(ini,L"duelsync13o_rate_pct",100,100,150);
 cursor13o=integer(ini,L"duelsync13o_cursor",1,0,1)!=0;kja_duelfx02_pose::ground13o_on=integer(ini,L"duelsync13o_ground",1,0,1)!=0;kja_duelfx02_pose::ground13o=ground13o_seen;
 if(sync13o)cfg.duration=std::clamp(unsigned(clip13o_s*100000.0/double(rate13o_pct)+.5),600u,1600u);
 log("DUELSYNC13O config on=%d clip_s=%.6f rate_pct=%u window_ms=%u duelfx01_duration_ms=%u%s timeline=%s ground=%d cursor=%d clock=%s",int(sync13o),clip13o_s,rate13o_pct,cfg.duration,
  base13o_ms,sync13o?"(unused)":"(used)",sync13o?"uniform_authored":"13n_markers",int(kja_duelfx02_pose::ground13o_on),int(cursor13o),cursor13o?"qpc_first_lead":"tick");}
void configure(const wchar_t* ini){end("configure");cfg={};cfg.session=kja::now();if(!cfg.session)cfg.session=1;
 // DUELNPC13P: default NPC pairs on; single existing controller bounds all exchanges to one pair.
 cfg.admit=integer(ini,L"duelfx13m_admit",1,0,1);cfg.max_turn_deg=integer(ini,L"duelfx13m_max_turn_deg",100,0,180);cfg.speed_cap=integer(ini,L"duelfx13m_speed_cap",275,0,2000);
 cfg.pain_window_ms=integer(ini,L"duelfx13m_pain_window_ms",250,0,1000);cfg.slot=integer(ini,L"duelfx13m_slot",1,0,1);cfg.slot_max_units=integer(ini,L"duelfx13m_slot_max_units",16,0,16);
 cfg.first_per_opponent=integer(ini,L"duelfx13m_first_per_opponent",1,0,1);cfg.npc_pairs=integer(ini,L"duelfx13m_npc_pairs",1,0,1);kja_enemy::duelnpc13p=cfg.npc_pairs!=0;cfg.summary_s=integer(ini,L"duelfx13m_summary_s",10,0,600);
 creature13n=integer(ini,L"duel13n_creature",1,0,1)!=0;return13n_ms=integer(ini,L"duel13n_return_ms",200,0,1000);ret13n={};shown[0]=shown[1]=false; // DUEL13N
 pause13n2=integer(ini,L"duel13n2_pause",1,0,1)!=0;pause13n2_ms=integer(ini,L"duel13n2_pause_hold_ms",0,0,5000);buffer13n2=integer(ini,L"duel13n2_buffer",1,0,1)!=0; // DUEL13N2
 replay13n2_ms=integer(ini,L"duel13n2_replay_ms",350,0,2000);reasons13n2=integer(ini,L"duel13n2_reasons",1,0,1)!=0;hold13n2_ms0=0;holding13n2=false;hold13n2_total=0;grace13n2_until=0;
 wire_last=Wire(0xff);scope_last="init";sum_last={};sum_next=0;
 cfg.pair_lock=integer(ini,L"duelfx13l_lock",1,0,1);cfg.cursor_phase=integer(ini,L"duelfx13l_cursor_phase",1,0,1);
 dmg13o_configure(ini); // DUELDMG13O
 trace13k=integer(ini,L"dueltrig13k_trace",1,0,1)!=0;enabled=integer(ini,L"duelfx01",1,0,1)!=0;cfg.contact_start=integer(ini,L"duelfx13j_contact",1,0,1);faulted=false;cfg.chance=integer(ini,L"duelfx01_chance_pct",40,0,100);
 cfg.pair_cd=integer(ini,L"duelfx01_pair_cooldown_ms",3000,1000,30000);cfg.roll_cd=integer(ini,L"duelfx01_roll_cooldown_ms",600,100,5000);
 cfg.duration=integer(ini,L"duelfx01_duration_ms",1000,600,1600);configure13o(ini); /* DUELSYNC13O: may size cfg.duration from the clips */cfg.in_ms=integer(ini,L"duelfx01_blend_in_ms",100,0,int(cfg.duration/2)-1);slide41_cm_s=integer(ini,L"duel41_slide_cm_per_s",250,0,2000);slide41_max_ms=integer(ini,L"duel41_slide_max_ms",350,0,800);cfg.out_ms=integer(ini,L"duelfx01_blend_out_ms",120,0,int(cfg.duration/2)-1);
 cfg.melee=integer(ini,L"duelfx01_melee",1,0,1);cfg.trace=integer(ini,L"duelfx01_trace",1,0,1);const unsigned fp_requested=integer(ini,L"duelfx01_fp_arms",0,0,1);cfg.fp_arms=0; // qualified FP arm mask is deferred; use ordinary FP arms
 bool hit_guard=false;__try{hit_guard=install_hit_gate();}__except(EXCEPTION_EXECUTE_HANDLER){hit_guard=false;}hit_gate_ready=hit_guard;const bool generation=kja_run_generation_native::bind();if(!generation)gate("run_generation_capability");
 kja_duelfx02_pose::animated=animated;kja_duelfx02_pose::transform=transform;kja_duelfx02_pose::weight=weight;kja_duelfx02_pose::applied=applied;kja_duelfx02_pose::presenting=presenting;
 log("DUELFX13L config lock=%u cursor_phase=%u transport=5 positions=%s wait_frames=0",cfg.pair_lock,cfg.cursor_phase,cfg.admit&&cfg.slot?"slot_in":"unchanged");
 npc13p_status("configure");
 log("DUEL13M config admit=%u transport=5 max_turn_deg=%u speed_cap=%u pain_window_ms=%u slot=%u slot_max_units=%u first_per_opponent=%u npc_pairs=%u summary_s=%u turn_blend_ms=%u feet_source=ja_origin",
  cfg.admit,cfg.max_turn_deg,cfg.speed_cap,cfg.pain_window_ms,cfg.slot,cfg.slot_max_units,cfg.first_per_opponent,cfg.npc_pairs,cfg.summary_s,cfg.in_ms);
 log("DUEL13J config contact_start=%u transport=5 third_person_only=%u first_paired_hit_grace=%u readiness=%s native_damage_guard=required",cfg.contact_start,cfg.contact_start,cfg.contact_start,cfg.contact_start?"JA_contact_then_native_preflight":"legacy_ready_list");
 log("DUELFX01 config on=%d chance_pct=%u pair_cd_ms=%u roll_cd_ms=%u duration_ms=%u blend_ms=%u/%u melee=%u fp_arms=0 camera=unchanged authority=existing capability=pair_v1 generation=%d fp_arms_requested=%u hit_guard=%d",int(enabled),cfg.chance,cfg.pair_cd,cfg.roll_cd,cfg.duration,cfg.in_ms,cfg.out_ms,cfg.melee,int(generation),fp_requested,int(hit_guard));
 log("DUEL13N config creature=%d return_ms=%u chance_pct=%u pair_cd_ms=%u roll_cd_ms=%u pain_window_ms=%u camera_owner=player (JA kja_duel13n_camera)",
  int(creature13n),return13n_ms,cfg.chance,cfg.pair_cd,cfg.roll_cd,cfg.pain_window_ms);
 log("DUEL13N2 config pause=%d pause_hold_ms=%u buffer=%d replay_ms=%u reasons=%d third_party=wait(JA kja_duel13n2_hold) npc_force=wait(JA kja_duel13n2_force)",
  int(pause13n2),pause13n2_ms?pause13n2_ms:cfg.duration,int(buffer13n2),replay13n2_ms,int(reasons13n2));
}
}
// Calibration only. This does not allocate or start a native run.
namespace unarmed_retail268_probe {
bool enabled = false;
uint64_t last_pose_qpc = 0;
unsigned samples = 0;

void configure(const wchar_t* ini) {
    enabled = GetPrivateProfileIntW(L"kja", L"unarmed_retail_blend268", 0, ini) == 1;
    last_pose_qpc = 0;
    samples = 0;
    if (enabled)
        log("UNARMEDRETAIL268 state=calibration_only fitted_rows=0 native_runs=0");
}

void tick() {
    if (!enabled || samples >= 96 || duelfx02_native::scope_term() ||
        !(pose_stream.paired.flags & KJA_JA_THIRD_PERSON) || !pose_stream.ready ||
        !pose_stream.lease.owned || pose_stream.faulted || combat_stream.state.player_hp <= 0 ||
        polled_equipment.right.weapon_class != KJA_W_NONE ||
        polled_equipment.left.weapon_class != KJA_W_NONE ||
        polled_equipment.right.object_id != KJA_ITEM_NONE ||
        polled_equipment.left.object_id != KJA_ITEM_NONE)
        return;
    const auto& packet = pose_stream.packet;
    if (!kja_unarmed_retail268::punch_anim(packet.torso_anim) ||
        !std::isfinite(packet.torso_time_s) || packet.torso_time_s < 0.f ||
        packet.qpc == last_pose_qpc ||
        !kja_duelfx02::fresh(packet.qpc, kja::now(), kja::frequency()))
        return;
    last_pose_qpc = packet.qpc;
    ++samples;
    log("UNARMEDRETAIL268 JA_pose host=%u area=%08x actor=%08x gen=%u owner_epoch=%u "
        "gear_rev=%u ja_frame=%u qpc=%llu torso=%d torso_s=%.6f gla=%08x model=%s",
        combat_stream.state.host_epoch, combat_stream.state.area_id, polled_equipment.player_id,
        packet.entity_generation, packet.ownership_epoch, polled_equipment.revision,
        packet.frame, packet.qpc, packet.torso_anim, double(packet.torso_time_s),
        packet.source_asset_crc, pose_stream.cache.name);
}
}
void duelfx02_configure(const wchar_t* ini){duelfx02_native::configure(ini);unarmed_retail268_probe::configure(ini);}
void duelfx02_tick(){duelfx02_native::tick();unarmed_retail268_probe::tick();}
void duelfx02_stop(){duelfx02_native::end("lifecycle");}
// DUEL13N2: force_DROIDWHEEL01 asks whether an F-cast press must wait for the end of a duel exchange, and for how long at most.
bool duelfx02_buffer_cast(){return duelfx02_native::buffer13n2&&duelfx02_native::controller.stage!=kja_duelfx02::Stage::idle&&kja_duelnpc13p::includes(duelfx02_native::request,polled_equipment.player_id);}
unsigned duelfx02_buffer_window_ms(){return duelfx02_native::cfg.duration+duelfx02_native::replay13n2_ms;}
