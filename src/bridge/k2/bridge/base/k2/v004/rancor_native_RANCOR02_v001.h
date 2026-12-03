#pragma once
// Included inside kja_cr02_bridge, after Ops. All addresses reuse qualified retail primitives.
namespace r2 {
using namespace kja_r2;
inline bool requested=false,on=false,new_capture=false,control_ok=false;
inline Settings cfg;inline Mapping map;inline Host host;inline Peer peer;inline Owner owner;
inline bool playfix12v_rancor=true;
inline uint32_t serial=0,event_serial=0;inline double event_at=0,next_grab=0;inline uint32_t landed_done=0;
inline uint32_t last_peer_session=0;
inline uint32_t escape_seen=0;inline double escape_at=-1e9;
inline kja_cr_strike first_bite[KJA_CR_SLOTS]{};
inline bool combo_continue(void*,const kja_cr_strike& st){
 if(!on||st.slot>=KJA_CR_SLOTS||st.attack_id>=layer.T.at.size()||layer.T.at[st.attack_id].id!="red_lunge"||!same_combo(first_bite[st.slot],st))return false;
 first_bite[st.slot]={};return true; // ledger/window/token checks have already passed; only this second beat uses this lease
}
inline bool fallback_logged[KJA_CR_SLOTS][12]{};
struct Bound {char requested[33]{},actual[33]{};float real_len=0,virtual_len=0;};inline Bound bindings[KJA_CR_SLOTS];
inline uint64_t random_state=0x52414e434f523032ull;
inline float random(){random_state^=random_state<<13;random_state^=random_state>>7;random_state^=random_state<<17;return float(random_state&0xffffff)/16777216.f;}
inline bool busy(uint32_t id){return on&&owner.blocks(id);}
inline bool oberon_on=true,slice_on=true;inline int slice_threshold=20;
inline kja_og::LimbDamage limb_damage;inline bool hand_cut=false;
inline uint32_t pain_id=0,pain_gen=0,pain_epoch=0;inline double pain_until=0;
inline const kja_og::Capability* capability(uint32_t id){
 const int i=slot_of(id);return i>=0&&layer.s[i].cr>=0?kja_og::capability(layer.T.cr[size_t(layer.s[i].cr)].profile,oberon_on):nullptr;
}
inline bool is_rancor(uint32_t id){return capability(id)!=nullptr;}
inline float radius(uint32_t id,bool jaw){const auto* c=capability(id);const float base=jaw?cfg.jaw_radius_m:cfg.hand_radius_m;
 return c&&c->extended?base*c->scale/1.4f:base;}
inline const char* hand_node(uint32_t id){const auto* c=capability(id);return c&&c->extended?c->hand:cfg.hand.c_str();}
inline const char* jaw_node(uint32_t id){const auto* c=capability(id);return c&&c->extended?c->jaw:cfg.jaw.c_str();}
inline const char* resolve(int i,const char* name){
 if(!on||i<0||i>=int(KJA_CR_SLOTS)||!is_rancor(layer.s[i].id))return name;
 const auto* cap=capability(layer.s[i].id);const int mapped=alias(name);
 if(cap&&cap->extended&&mapped>=0)return cap->clip[mapped];
 if(!std::strcmp(name,"kjr_grab_lo")){
  const uint32_t target=layer.tame_override?layer.tame_targets[i].id:layer.player_id;nat::Facts f{};
  if(nat::facts(target,f,false)){float z=f.feet.z-layer.s[i].feet.z;if(z>=cfg.grab_hi_height_m)name="kjr_grab_hi";else if(z>=cfg.grab_mid_height_m)name="kjr_grab_mid";}
 }
 const int a=alias(name);if(a<0||clip_length_raw(gob_for(layer.s[i].id),name)>0)return name;
 const char* fb=clips[a].fallback;
 // PT1CREATURE01: installed release gesture when the throw retarget is absent.
 // Existing owned cursor/release edge still drives the damage-free impulse.
 if(a==7&&clip_length_raw(gob_for(layer.s[i].id),"kjr_hold_drop")>0)fb="kjr_hold_drop";
 if(!fallback_logged[i][a]){fallback_logged[i][a]=true;if(logf)logf("RANCOR02 clip_fallback id=%08x wanted=%s fallback=%s present=%d",layer.s[i].id,name,fb,int(clip_length_raw(gob_for(layer.s[i].id),fb)>0));}
 return fb; // exact lookup downstream still refuses DEFAULT, including a missing fallback.
}
inline float length(int i,const char* requested_name){
 const char* actual=resolve(i,requested_name);const float real=clip_length_raw(i>=0?gob_for(layer.s[i].id):0,actual);
 return on&&i>=0&&alias(requested_name)==10&&std::strcmp(actual,requested_name)&&real>0?std::max(real,cfg.lunge_fallback_ms*.001f):real;
}
inline void bind(int i,const char* requested_name,const char* actual){if(i>=0&&i<int(KJA_CR_SLOTS)){
 auto& b=bindings[i];strncpy_s(b.requested,requested_name,_TRUNCATE);strncpy_s(b.actual,actual,_TRUNCATE);
 b.real_len=clip_length_raw(gob_for(layer.s[i].id),actual);b.virtual_len=length(i,requested_name);
}}
inline uint32_t play_ms(int i,uint32_t ms){return !ms&&i>=0&&bindings[i].virtual_len>bindings[i].real_len?uint32_t(bindings[i].virtual_len*1000.f):ms;}
inline void cursor(int i,float* t,float* len){if(i>=0&&bindings[i].real_len>0&&bindings[i].virtual_len>bindings[i].real_len){
 const auto& b=bindings[i];*t*=b.virtual_len/b.real_len;*len=b.virtual_len; // linear map of the CURRENT owned run cursor, never a wall clock
}}
inline const char* cursor_name(int i,const char* requested_name){return i>=0&&i<int(KJA_CR_SLOTS)&&!_stricmp(bindings[i].requested,requested_name)?bindings[i].actual:requested_name;}
// Fresh live Part locals, not a rest map or offline clip sample. Named nodes must be unique in this Gob.
inline bool node_impl(uintptr_t g,const char* wanted,kja_pose::T& out){
 if(!g)return false;uintptr_t pending[256]{},parents[256]{},seen[256]{};kja_pose::T chain[256];float scales[256]{};
 unsigned count=1,visited=0,found=0;pending[0]=rd<uintptr_t>(g,0x98);parents[0]=uintptr_t(-1);kja_pose::T result;
 float gq[4];memcpy(gq,reinterpret_cast<void*>(g+0xb0),sizeof gq);const auto gp=rd<kja_vec3>(g,0xa4);
 const float gs=rd<float>(g,0x1e0);double qn=0;for(float v:gq)qn+=v*v;
 if(!std::isfinite(gs)||gs<=0||gs>10||!std::isfinite(qn)||std::fabs(qn-1)>.1||!std::isfinite(gp.x)||!std::isfinite(gp.y)||!std::isfinite(gp.z))return false;
 auto world=kja_pose::quaternion(gq[1],gq[2],gq[3],gq[0]);world.p={gp.x,gp.y,gp.z};
 while(count){--count;const uintptr_t p=pending[count],par=parents[count];if(!p||visited>=256||rd<uintptr_t>(p,0x40)!=g)return false;
  for(unsigned j=0;j<visited;++j)if(seen[j]==p)return false;
  if(par!=uintptr_t(-1)&&rd<uintptr_t>(p,0x3c)!=seen[par])return false;
  const uintptr_t n=rd<uintptr_t>(p,4);if(!n)return false;
  const char* raw=reinterpret_cast<const char*(__thiscall*)(uintptr_t)>(0x44b350)(n);if(!raw||strnlen(raw,65)>64)return false;
  auto trs=rd<kja_pose::PartTRS>(p,8);if(!kja_pose::unit_trs(trs)||trs.scale<=0||trs.scale>10)return false;
  auto local=kja_pose::from_native(trs);float scale=trs.scale;
  if(par!=uintptr_t(-1)){local.p=local.p*scales[par];local=kja_pose::mul(chain[par],local);scale*=scales[par];}
  chain[visited]=local;scales[visited]=scale;seen[visited]=p;const auto index=visited++;
  if(!_stricmp(raw,wanted)){if(++found>1)return false;local.p=local.p*gs;result=kja_pose::mul(world,local);}
  const uint32_t nc=rd<uint32_t>(p,0x34);const uintptr_t children=rd<uintptr_t>(p,0x30);
  if(nc>128||count+nc>256||(nc&&!children))return false;
  for(uint32_t j=0;j<nc;++j){pending[count]=rd<uintptr_t>(children,4*j);parents[count++]=index;}
 }
 if(found!=1)return false;out=result;return true;
}
inline bool node(uint32_t id,const char* name,kja_pose::T& t){__try{return node_impl(gob_for(id),name,t);}__except(EXCEPTION_EXECUTE_HANDLER){++seh;return false;}}
inline kja_vec3 anchor(const kja_pose::T& t,bool jaw){
 const auto p=kja_pose::rotate(t,{jaw?cfg.jaw_offset_x_m:cfg.hand_offset_x_m,jaw?cfg.jaw_offset_y_m:cfg.hand_offset_y_m,jaw?cfg.jaw_offset_z_m:cfg.hand_offset_z_m})+t.p;
 return {float(p.x),float(p.y),float(p.z)};
}
inline uint64_t run_token(uint32_t id,const kja_droid_native::Clip& l){
 __try{return uint64_t(kja_droid_native::owned_run(gob_for(id),l));}__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
inline bool live_target(uint32_t id,uint32_t gen,int* slot=nullptr){
 auto& rt=kja_enemy::runtime;int i=rt.owner.find_owning(id);if(slot)*slot=i;
 if(id==layer.player_id)return gen==layer.player_gen;
 return i>=0&&rt.owner.slot[i].generation==gen&&(rt.owner.slot[i].state==KJA_NPC_OWNED||rt.owner.slot[i].state==KJA_NPC_HOLD);
}
inline bool peer_ok(uint64_t qpc,uint64_t freq){return peer.version==1&&peer.rows==layer.T.hash&&peer.settings==cfg.hash&&peer.host==layer.host_epoch&&peer.area==layer.area&&peer.session!=0&&
 peer.qpc&&freq&&qpc>=peer.qpc&&double(qpc-peer.qpc)*1000.0/double(freq)<=cfg.heartbeat_ms;}
inline bool held_peer(){return peer.serial==owner.serial&&peer.attacker==owner.attacker&&peer.target==owner.target&&peer.target_gen==owner.target_gen&&(peer.flags&Pinned);}
inline void impulse(uint32_t target,uint32_t gen,uint32_t slot,float yaw,bool thrown){
 if(host.event&&layer.unpaused_ms-event_at<cfg.landing_timeout_ms)return; // one bounded physical event, never overwrite a pending landing
 host.event=++event_serial;if(!host.event)host.event=++event_serial;host.event_target=target;host.event_gen=gen;host.event_slot=slot;
 host.event_kind=thrown?1u:2u;const float v=thrown?cfg.throw_speed_mps:cfg.smack_speed_mps;
 host.event_velocity={std::cos(yaw)*v,std::sin(yaw)*v,thrown?cfg.throw_up_mps:cfg.smack_up_mps};event_at=layer.unpaused_ms;
}
inline void release(const char* reason,bool thrown=false){
 if(!owner.release())return;
 const int i=int(owner.slot);if(i>=0&&i<int(KJA_CR_SLOTS)&&layer.s[i].id==owner.attacker&&layer.s[i].generation==owner.generation&&layer.s[i].owner_epoch==owner.epoch){
  op_stop(nullptr,owner.attacker);layer.s[i].playing=false;layer.s[i].clip_state=KJA_CR_CS_INTERRUPTED;}
 if(thrown){impulse(owner.target,owner.target_gen,owner.slot,host.yaw,true);if(logf)logf("RANCOR02 throw serial=%u victim=%08x event=%u damage=0",owner.serial,owner.target,host.event);}
 owner.release_at=layer.unpaused_ms;next_grab=layer.unpaused_ms+cfg.grab_cooldown_ms;
 if(logf)logf("RANCOR02 release reason=%s serial=%u attacker=%08x victim=%08x launch=%d",reason,owner.serial,owner.attacker,owner.target,int(thrown));
}
inline void release_owner(void*,uint32_t id,const char* why){if(on&&(owner.attacker==id||owner.target==id))release(why);}
inline bool blocked(void*,uint32_t id){return busy(id)||(on&&id==pain_id&&layer.unpaused_ms<pain_until);}
inline bool grab_move(const kja_cr02::Attack* a){return a&&(a->id=="low_scoop"||a->id=="wide_scoop"||(a->cr>=0&&kja_og::extended(layer.T.cr[size_t(a->cr)].profile)&&a->id=="scoop"));}
inline bool testfix12l_filter_no(const kja_cr_strike& st,const char* why){
 if(kja_enemy::testfix12l_diagnostics&&logf)logf("TESTFIX12L rancor_contact attacker=%08x victim=%08x strike=%u move=%s reason=%s",st.attacker,st.target,st.seq,st.attack_id<layer.T.at.size()?layer.T.at[st.attack_id].id.c_str():"?",why);
 return false;
}
inline bool filter(void*,const kja_cr_strike& st){
 if(!on||!is_rancor(st.attacker)||st.attack_id>=layer.T.at.size())return true;
 const auto& move=layer.T.at[st.attack_id];const bool lunge=move.id=="red_lunge";
 if(!grab_move(&move)&&!lunge)return true;
 // The JA swept volume/LOS already qualified this strike. Further require a CURRENT native hand/collider overlap.
 kja_pose::T hand,jaw;if(!node(st.attacker,hand_node(st.attacker),hand)||!node(st.attacker,jaw_node(st.attacker),jaw))return testfix12l_filter_no(st,"native_hand_or_jaw_missing");
 nat::Facts f{};if(!nat::facts(st.target,f,false)||!f.valid)return testfix12l_filter_no(st,"target_facts");
 float h=1.8f,r=.35f;const auto& ctx=kja_enemy::runtime.combat_context;
 for(unsigned i=0;i<ctx.entity_count&&i<KJA_CB_ENTITIES;++i)if(ctx.entities[i].object_id==st.target){h=ctx.entities[i].height;r=ctx.entities[i].radius;break;}
 const auto& point=lunge?jaw:hand;const float radius=r2::radius(st.attacker,lunge);
 const double z=std::max(double(f.feet.z),std::min(double(f.feet.z+h),point.p.z));
 const double dx=point.p.x-f.feet.x,dy=point.p.y-f.feet.y,dz=point.p.z-z;
 const bool overlap=dx*dx+dy*dy+dz*dz<=double(radius+r)*(radius+r);
 if(kja_enemy::testfix12l_diagnostics&&logf)logf("RANCORSCOOP native_contact strike=%u move=%s phase_ms=%u hand=%.3f,%.3f,%.3f victim=%.3f,%.3f,%.3f separation=%.3f radius=%.3f overlap=%d",st.seq,move.id.c_str(),st.phase_ms,double(point.p.x),double(point.p.y),double(point.p.z),double(f.feet.x),double(f.feet.y),double(f.feet.z),std::sqrt(dx*dx+dy*dy+dz*dz),double(radius+r),int(overlap));
 if(!overlap)return testfix12l_filter_no(st,"native_overlap_missing");return true;
}
inline bool contact(void*,const kja_cr_strike& st,const kja_cr02::Attack* a,bool killed){
 if(!on||!a||killed||!is_rancor(st.attacker))return false;
 if(a->id=="red_lunge"&&st.beat==0)first_bite[st.slot]=st;
 if(a->id=="red_lunge"&&logf)logf("RANCOR02 bite lunge attacker=%08x victim=%08x beat=%u accepted_k2=1",st.attacker,st.target,unsigned(st.beat));
 if(grab_move(a)){
  const char* why=owner.state!=Free?"owner_busy":layer.owns(st.target)?"creature_victim":!peer_ok(kja_cr_win::now(),kja_cr_win::frequency())?"peer_stale":layer.unpaused_ms<next_grab?"cooldown":nullptr;
  float chance=cfg.grab_chance;
  if(playfix12v_rancor&&st.slot<KJA_CR_SLOTS&&st.profile_id==KJA_CR_P_RANCOR){
   nat::Facts attacker{},victim{};
   if(nat::facts(st.attacker,attacker,false)&&nat::facts(st.target,victim,false)){
    const kja_cr02::V3 from{attacker.feet.x,attacker.feet.y,attacker.feet.z},to{victim.feet.x,victim.feet.y,victim.feet.z};
    const float distance=kja_cr02::len2d(to-from),angle=std::fabs(kja_cr02::bearing(from,layer.s[st.slot].yaw,to));
    if(distance>=5.5f&&distance<=7.5f&&angle<=20.f*kja_cr02::DEG)chance=1.f;
   }
  }
  float choice=-1;if(!why&&(choice=random())>=chance)why="chance";
  if(!why&&!live_target(st.target,st.target_generation))why="victim_not_live_owned";
  if(kja_enemy::testfix12l_diagnostics&&logf)logf("TESTFIX12L grab_candidate attacker=%08x victim=%08x strike=%u move=%s reason=%s random=%.6f chance=%.6f",st.attacker,st.target,st.seq,a->id.c_str(),why?why:"native_acquire",double(choice),double(chance));
  if(!why){
  nat::Facts f{},v{};kja_pose::T hand;
  if(!nat::facts(st.attacker,f,false)||!nat::facts(st.target,v,false)||!node(st.attacker,hand_node(st.attacker),hand))return false;
  const auto victim=nat::creature(st.target);
  if(!victim||!nat::clear_actions(victim)||!nat::flush_round(victim)){
   if(logf)logf("RANCORSCOOP grab_refused strike=%u reason=victim_queue_clear_or_flush",st.seq);return false;
  }
  owner={};limb_damage={};hand_cut=false;owner.state=Hold;owner.serial=++serial;if(!owner.serial)owner.serial=++serial;
  owner.slot=st.slot;owner.attacker=st.attacker;owner.generation=layer.s[st.slot].generation;owner.epoch=st.owner_epoch;
  owner.target=st.target;owner.target_gen=st.target_generation;live_target(st.target,st.target_generation,&owner.target_slot);
  owner.area=f.area;owner.host=layer.host_epoch;owner.player=layer.player_id;owner.session=peer.session;owner.started=layer.unpaused_ms;owner.last_hp=f.hp;
  host.feet=anchor(hand,false);host.yaw=layer.s[st.slot].yaw;new_capture=true;escape_seen=peer.escape_seq;
  if(logf)logf("RANCOR02 grab accepted serial=%u attacker=%08x victim=%08x slot=%u damage=k2_d20",owner.serial,st.attacker,st.target,unsigned(st.slot));return true;
 }
 }
 if(!owner.live()&&(a->id=="hammer"||a->id=="inside_sweep"||a->id=="rage_hammer"||a->id=="red_rush")){
  impulse(st.target,st.target_generation,st.slot,layer.s[st.slot].yaw,false);
  if(logf)logf("RANCOR02 smack attacker=%08x victim=%08x hand=%s accepted_k2=1",st.attacker,st.target,a->id=="inside_sweep"?"left":"right");
  return host.event_target==st.target;
 }
 return false;
}
inline bool play(State state,const char* clip,float duration){
 const int i=int(owner.slot);op_stop(nullptr,owner.attacker);
 if(!op_play(nullptr,owner.attacker,resolve(i,clip),uint32_t(duration)))return false;
 owner.state=state;owner.duration=duration;owner.last_phase=-1;owner.hit=false;owner.jaw=state==Bite||state==Eat;owner.clip_token=run_token(owner.attacker,lease[i]);
 return owner.clip_token!=0;
}
// CLAUDEFIX12Q (Claude 2026-11-11): the hand anchor moves metres in ONE frame when the hold / bite / eat / throw clip starts (measured: scoop hand
// (42.90,42.05,3.88) -> hold hand (44.42,40.62,6.43), 3.3 m). The 1 m check in pin() then released every accepted grab in its second frame
// (release reason=node_or_pin_lost, 9 of 9). host.feet is now the CARRIED point: it follows the live anchor at 12 m/s, at most 0.25 m per frame
// (the check allows 1 m and the JA side answers one to three frames late). rancor_hold_carry=0 restores the published behaviour.
inline bool carry12q_on=true,carry12q_far=false;inline double carry12q_ms=0;inline uint32_t carry12q_serial=0;inline const char* pin12q_why="-";inline float pin12q_d=0;
inline void carry12q(const kja_vec3& from){
 if(!carry12q_on)return;
 const double now=double(layer.unpaused_ms);double dt=carry12q_serial==owner.serial?(now-carry12q_ms)/1000.0:0.016;
 if(carry12q_serial!=owner.serial){carry12q_serial=owner.serial;carry12q_far=false;}carry12q_ms=now;
 dt=std::min(0.05,std::max(0.004,dt));const float step=std::min(0.25f,float(12.0*dt));
 const float dx=host.feet.x-from.x,dy=host.feet.y-from.y,dz=host.feet.z-from.z,d=std::sqrt(dx*dx+dy*dy+dz*dz);
 if(d>step){const float k=step/d;host.feet={from.x+dx*k,from.y+dy*k,from.z+dz*k};}
 const bool jumped=d>1.f;
 if(jumped&&!carry12q_far&&logf)logf("CLAUDEFIX12Q carry serial=%u state=%u anchor_jump_m=%.2f step_m=%.3f (victim carried to the hand, grab kept)",owner.serial,unsigned(owner.state),double(d),double(step));
 carry12q_far=jumped;
}
inline bool pin(){
 kja_pose::T t,jaw;if(!node(owner.attacker,hand_node(owner.attacker),t)||!node(owner.attacker,jaw_node(owner.attacker),jaw)){pin12q_why="node";return false;}
 const kja_vec3 carried_from=host.feet;host.feet=anchor(t,false);
 if(owner.jaw){float cursor=0,len=0;const int i=int(owner.slot);
  if(cursor_raw(gob_for(owner.attacker),lease[i],lease[i].name,&cursor,&len)!=N::CUR_PLAYING||len<=0){pin12q_why="jaw_clip_cursor";return false;}
  const float f=cfg.transfer_ms>0?std::min(1.f,cursor/len*owner.duration/cfg.transfer_ms):1.f;const auto to=anchor(jaw,true);
  host.feet={host.feet.x+(to.x-host.feet.x)*f,host.feet.y+(to.y-host.feet.y)*f,host.feet.z+(to.z-host.feet.z)*f};
 }
 carry12q(carried_from);
 if(!held_peer()){pin12q_why="ja_peer_cleared_this_serial";return peer.serial!=owner.serial||!(peer.flags&Clear);}
 const float dx=host.feet.x-peer.feet.x,dy=host.feet.y-peer.feet.y,dz=host.feet.z-peer.feet.z;
 if(dx*dx+dy*dy+dz*dz>cfg.release_clearance_m*cfg.release_clearance_m){pin12q_why="victim_farther_than_clearance";pin12q_d=std::sqrt(dx*dx+dy*dy+dz*dz);return false;}
 const auto c=nat::creature(owner.target),cc=nat::client_creature(c);const auto g=nat::gob_of(cc);
 if(!c||!cc||!g){pin12q_why="victim_object";return false;}
 // JA presents BOTH_CHOKE1 through the normal pose route. Do not run a second native pose owner.
 // The victim's old queue was cleared ONCE on acceptance. Keep new native Force casts alive for counterplay.
 if(!nat::write_server_raw(c,peer.feet,host.yaw)){pin12q_why="write_server";return false;}
 if(!nat::write_client(cc,peer.feet,host.yaw)){pin12q_why="write_client";return false;}
 float q[4];kja_enemy::runtime.gob_quat(host.yaw,q);if(!nat::write_gob(g,peer.feet,q)){pin12q_why="write_gob";return false;}return true;
}
inline void escape(){
 if(peer.escape_seq==escape_seen)return;escape_seen=peer.escape_seq;
 if(!owner.live()||owner.target!=layer.player_id||!held_peer()||layer.unpaused_ms-escape_at<cfg.escape_attack_gap_ms)return;
 escape_at=layer.unpaused_ms;kja_loadout gear{};if(!nat::loadout(owner.target,gear))return;
 const bool left=gear.right.object_id==KJA_ITEM_NONE;const auto& w=left?gear.left:gear.right;
 if(w.object_id==KJA_ITEM_NONE||!kja_blade_class(w.weapon_class))return;
 kja_cb::DamageRequest req{};req.attacker=owner.target;req.target=owner.attacker;req.item_id=w.object_id;req.hand=left?1u:0u;
 req.kind=KJA_CB_MELEE;req.source=KJA_ITEM_NONE;req.point=host.feet;kja_cb_native::DamageOptions opt{};opt.target_posed=true;opt.rancor02_escape=true;
 kja_cb::NativeVerdict v{};bool fault=false;const int r=kja_cb_native::damage(req,owner.area,fault,v,opt);if(fault){faulted=true;release("escape_fault");}
 if(logf)logf("RANCOR02 escape serial=%u d20=%u result=%u damage=%d route=%d",owner.serial,unsigned(v.natural),unsigned(v.result),int(v.damage),r);
}
inline bool held_saber(uint32_t attacker,uint32_t target){
 return on&&slice_on&&!layer.paused&&layer.live_damage()&&owner.live()&&owner.target==layer.player_id&&attacker==owner.target&&target==owner.attacker&&held_peer()&&peer_ok(kja_cr_win::now(),kja_cr_win::frequency());
}
inline void slice(uint32_t session,const kja_cb_event& e,int route,bool fault,const kja_cb::NativeVerdict& v){
 if(!held_saber(e.attacker,e.target)||e.kind!=KJA_CB_SABER||fault||route!=1||!v.rolled||
    (v.result!=1&&v.result!=2)||e.target_generation!=owner.generation||e.host_epoch!=kja_enemy::runtime.combat_context.host_epoch)return;
 const auto* cap=capability(owner.attacker);if(!cap)return;
 const auto& r=kja_mesh_native::receipts[e.sequence%KJA_CB_EVENTS];
 const bool triangle=r.hit.hit&&r.session==session&&r.sequence==e.sequence&&r.epoch==e.host_epoch&&r.target==e.target&&
     r.generation==e.target_generation&&r.attacker==e.attacker&&r.qpc==e.qpc;
 const bool hand=triangle&&kja_og::limb(*cap,r.bone.c_str());
 if(!hand){if(logf)logf("OBERONGRAB slice serial=%u hits=%u threshold=%d result=%s bone=%s",owner.serial,limb_damage.hits,slice_threshold,triangle?"other_limb":"no_triangle",triangle?r.bone.c_str():"-");return;}
 const bool cut=limb_damage.hit(owner.serial,session,e.sequence,int(v.damage),slice_threshold);
 if(logf)logf("OBERONGRAB slice serial=%u hits=%u threshold=%d result=%s limb_damage=%d damage=%d bone=%s d20=%u",owner.serial,limb_damage.hits,slice_threshold,cut?"hand_cut":v.damage>0?"damaged":"zero_damage",limb_damage.damage,int(v.damage),r.bone.c_str(),unsigned(v.natural));
 if(!cut)return;
 const uint32_t id=owner.attacker,gen=owner.generation,epoch=owner.epoch;const char* pain=cap->pain;
 hand_cut=true;host.event=0;release("hand_cut"); // a pending smack landing cannot knock down the escaped player
 const float seconds=clip_length_raw(gob_for(id),pain);
 nat::Facts alive{};if(seconds>0&&nat::facts(id,alive,false)&&alive.valid&&alive.hp>0&&op_play(nullptr,id,pain,uint32_t(seconds*1000.f))){pain_id=id;pain_gen=gen;pain_epoch=epoch;pain_until=layer.unpaused_ms+seconds*1000.f;}
}
// Extended morphologies can reach the jaw after the nominal bite edge while carry is still catching up.
// Wait on the SAME owned cursor and live jaw predicate, never retry a paid native roll.
inline bool mouth_ready(){
 if(!owner.live()||!held_peer())return false;kja_pose::T jaw;
 if(!node(owner.attacker,jaw_node(owner.attacker),jaw))return false;
 const double dx=peer.feet.x-jaw.p.x,dy=peer.feet.y-jaw.p.y,dz=peer.feet.z+.9-jaw.p.z;
 const double r=radius(owner.attacker,true);return dx*dx+dy*dy+dz*dz<=r*r;
}
inline uint32_t bite_wait_serial=0;inline State bite_wait_state=Free;
inline bool damage(bool eat){
 if(!layer.live_damage()||!owner.live()||!held_peer()||!live_target(owner.target,owner.target_gen))return false;
 kja_pose::T jaw;if(!node(owner.attacker,jaw_node(owner.attacker),jaw))return false;
 const double dx=peer.feet.x-jaw.p.x,dy=peer.feet.y-jaw.p.y,dz=peer.feet.z+.9-jaw.p.z;
 if(dx*dx+dy*dy+dz*dz>double(radius(owner.attacker,true))*radius(owner.attacker,true))return false;
 auto& x=layer.s[owner.slot];if(!x.tempo.take_single()){if(logf)logf("RANCOR02 %s tempo_miss serial=%u",eat?"eat":"bite",owner.serial);return true;}
 kja_cb::DamageRequest req{};req.attacker=owner.attacker;req.target=owner.target;req.item_id=x.item;req.hand=0;req.kind=KJA_CB_MELEE;req.point=host.feet;req.source=KJA_ITEM_NONE;
 kja_cb_native::DamageOptions opt{};opt.incoming=true;opt.target_posed=true;opt.creature=true;opt.rancor02_damage_milli=eat?int(cfg.eat_damage_milli):1000;
 kja_cb::NativeVerdict v{};bool fault=false;const int r=kja_cb_native::damage(req,owner.area,fault,v,opt);
 if(r<0)x.tempo.give_back();if(fault)faulted=true;
 if(logf)logf("RANCOR02 %s serial=%u victim=%08x d20=%u result=%u damage=%d killed=%d",eat?"eat":"bite",owner.serial,owner.target,unsigned(v.natural),unsigned(v.result),int(v.damage),int((v.flags&KJA_CB_VF_KILLED)!=0));
 if(fault||r<0)return false;if(v.flags&KJA_CB_VF_KILLED)release("victim_death");return true;
}
inline bool sync_on=true;inline uint64_t sync_at[KJA_CR_SLOTS]{};inline uint32_t sync_id[KJA_CR_SLOTS]{};
inline void sync_frame(bool paused,bool allowed,uint64_t qpc,uint64_t freq){
 if(!sync_on||paused||!allowed||!freq)return;
 for(int i=0;i<int(KJA_CR_SLOTS);++i){const auto& x=layer.s[i];if(x.st!=N::St::Armed||x.cr<0)continue;
  if(sync_id[i]!=x.id){sync_id[i]=x.id;sync_at[i]=0;}if(qpc<sync_at[i])continue;sync_at[i]=qpc+freq;
  nat::Facts facts{};if(!nat::facts(x.id,facts,false)||!facts.valid||facts.hp<=0)continue;
  const auto jp=x.feet;const auto g=gob_for(x.id);kja_vec3 drawn{};const bool have_draw=g&&kja_mesh_native::read(g+0xa4,&drawn,sizeof drawn);
  const kja_mesh_native::Component* mesh=nullptr;
  for(const auto& a:kja_mesh_native::actors)if(a.id==x.id&&a.generation==x.generation)
   for(const auto& c:a.parts)if(c.gob==g&&c.ready&&c.asset&&qpc>=c.qpc&&qpc-c.qpc<=kja_mesh_native::mesh_age_ticks())mesh=&c;
  auto distance=[](float a,float b,float c){return std::sqrt(a*a+b*b+c*c);};
  const float kj=distance(facts.feet.x-jp.x,facts.feet.y-jp.y,facts.feet.z-jp.z);
  kja_pose::T body;const bool have_body=node(x.id,"Rootdummy",body);
  if(mesh&&have_draw){const auto mp=mesh->origin;
   const float d=std::max({kj,distance(mp.x-jp.x,mp.y-jp.y,mp.z-jp.z),distance(mp.x-facts.feet.x,mp.y-facts.feet.y,mp.z-facts.feet.z),distance(mp.x-drawn.x,mp.y-drawn.y,mp.z-drawn.z)});
   if(logf)logf("OBERONGRAB sync k2=(%.3f,%.3f,%.3f) ja=(%.3f,%.3f,%.3f) mesh=(%.3f,%.3f,%.3f) d_m=%.4f id=%08x drawn=(%.3f,%.3f,%.3f) body_root=(%.3f,%.3f,%.3f) body_valid=%d mesh_age_ms=%.2f limit_m=.10",double(facts.feet.x),double(facts.feet.y),double(facts.feet.z),double(jp.x),double(jp.y),double(jp.z),double(mp.x),double(mp.y),double(mp.z),double(d),x.id,double(drawn.x),double(drawn.y),double(drawn.z),have_body?body.p.x:0.,have_body?body.p.y:0.,have_body?body.p.z:0.,int(have_body),double(qpc-mesh->qpc)*1000./double(freq));
  }else if(logf)logf("OBERONGRAB sync k2=(%.3f,%.3f,%.3f) ja=(%.3f,%.3f,%.3f) mesh=unavailable d_m=-1 id=%08x k2_ja_m=%.4f drawn_valid=%d reason=no_fresh_native_draw",double(facts.feet.x),double(facts.feet.y),double(facts.feet.z),double(jp.x),double(jp.y),double(jp.z),x.id,double(kj),int(have_draw));
 }
}
inline void frame(bool paused,bool allowed,uint64_t qpc,uint64_t freq){
 sync_frame(paused,allowed,qpc,freq);
 if(pain_id){const int i=slot_of(pain_id);
  if(!allowed||i<0||layer.s[i].generation!=pain_gen||layer.s[i].owner_epoch!=pain_epoch||layer.unpaused_ms>=pain_until){
   if(i>=0&&layer.s[i].generation==pain_gen&&layer.s[i].owner_epoch==pain_epoch)op_stop(nullptr,pain_id);pain_id=0;pain_until=0;}}
 if(!on)return;if(!map.open()){release("mapping_lost");return;}
 if(!allowed||(host.host&&(host.host!=layer.host_epoch||host.area!=layer.area||host.player!=layer.player_id))){
  host.event=0;for(auto& first:first_bite)first={};release(!allowed?"mode_or_control_swap":"module_or_control_change");
 }
 Peer p{};if(kja_cr_win::read(map.data->ja,p))peer=p;
 const bool fresh=peer_ok(qpc,freq);
 const bool resuming=epochkeep01&&now_ms()<epochkeep_resume_until;
 if(fresh&&epochkeep01)epochkeep_resume_until=0;
 if((!fresh&&!paused&&!resuming)||(fresh&&last_peer_session&&last_peer_session!=peer.session)){
  host.event=0;for(auto& first:first_bite)first={};
 }
 if(fresh)last_peer_session=peer.session;
 if(host.event&&fresh&&peer.event==host.event&&(peer.event_flags&Landed)&&landed_done!=host.event){
  landed_done=host.event;if(live_target(host.event_target,host.event_gen))op_red_effect(nullptr,host.event_target);
  if(logf)logf("RANCOR02 landing event=%u victim=%08x knockdown=k2_effect",host.event,host.event_target);host.event=0;
 }
 if(host.event&&layer.unpaused_ms-event_at>=cfg.landing_timeout_ms)host.event=0;
 if(owner.live()){
  auto& x=layer.s[owner.slot];N::Facts f{},v{};
  const bool owner_ok=x.id==owner.attacker&&x.generation==owner.generation&&x.owner_epoch==owner.epoch&&x.st==N::St::Armed;
  if(!allowed)release("mode_or_control_swap");
  else if(owner.host!=layer.host_epoch||owner.area!=layer.area)release("module_change");
  else if(owner.player!=layer.player_id)release("control_swap");
  else if(!owner_ok)release("despawn");
  else if(!op_facts(nullptr,owner.attacker,f)||f.hp<=0)release("rancor_death");
  else if(f.status&(KJA_CR_ST_FREEZE|KJA_CR_ST_CONFUSION))release("stagger_or_force");
  else if(!op_facts(nullptr,owner.target,v)||v.hp<=0)release("victim_death");
  else if(v.area!=owner.area||!live_target(owner.target,owner.target_gen))release("victim_despawn");
  else if((!fresh&&!paused&&!resuming)||(fresh&&owner.session!=peer.session))release("peer_stale");
  else if(layer.unpaused_ms-owner.started>=cfg.max_hold_ms)release("hold_timeout");
  else {owner.damage+=std::max(0,owner.last_hp-f.hp);owner.last_hp=f.hp;if(owner.damage>=cfg.damage_escape_hp)release("damage_threshold");}
  if(owner.live()&&!paused&&(!epochkeep01||fresh)){
   escape();N::Facts after{};
   if(owner.live()&&op_facts(nullptr,owner.attacker,after)){owner.damage+=std::max(0,owner.last_hp-after.hp);owner.last_hp=after.hp;
    if(after.hp<=0)release("rancor_death");else if(owner.damage>=cfg.damage_escape_hp)release("damage_threshold");}
   if(new_capture){new_capture=false;
    if(!play(Hold,"kjr_hold_sniff",cfg.hold_ms+cfg.sniff_extra_max_ms+cfg.hold_tail_ms))release("hold_clip_missing");
    owner.next=cfg.hold_ms+cfg.sniff_extra_min_ms+random()*(cfg.sniff_extra_max_ms-cfg.sniff_extra_min_ms);
    if(logf)logf("RANCOR02 hold serial=%u sniff_ms=%.0f extra_ms=%.0f",owner.serial,double(cfg.hold_ms),owner.next-cfg.hold_ms);
   }
   if(owner.live()&&!pin()){if(logf)logf("CLAUDEFIX12Q pin_lost serial=%u state=%u why=%s d_m=%.2f host=(%.2f,%.2f,%.2f) peer=(%.2f,%.2f,%.2f) peer_serial=%u peer_flags=0x%x",owner.serial,unsigned(owner.state),pin12q_why,double(pin12q_d),double(host.feet.x),double(host.feet.y),double(host.feet.z),double(peer.feet.x),double(peer.feet.y),double(peer.feet.z),peer.serial,peer.flags);release("node_or_pin_lost");}
   if(owner.live()){
    float t=0,len=0;const int i=int(owner.slot);const char* clip=lease[i].name;const auto tok=run_token(owner.attacker,lease[i]);
    const int cr=cursor_raw(gob_for(owner.attacker),lease[i],clip,&t,&len);
    if(cr!=N::CUR_PLAYING||tok!=owner.clip_token||len<=0)release("clip_interrupted");
    else {const float phase=t/len*owner.duration;
     if(owner.state==Hold&&phase>=owner.next){
      const float choice=random();const State next=random()<cfg.drop_chance?Drop:choice<cfg.throw_chance&&!host.event?Throw:choice<cfg.throw_chance+(1-cfg.throw_chance)*cfg.bite_chance?Bite:Eat;
      const char* name=next==Drop?"kjr_hold_drop":next==Throw?"kjr_throw":next==Bite?"kjr_bite":"kjr_eat";
      if(!play(next,name,next==Drop?cfg.drop_ms:next==Throw?cfg.throw_ms:next==Bite?cfg.bite_ms:cfg.eat_ms))release("sequence_clip_missing");
     }else if(owner.state==Bite||owner.state==Eat){
      if(owner.state==Eat&&due(owner.last_phase,phase,cfg.eat_jaw_ms)&&logf)logf("RANCOR02 eat chew serial=%u jaw=live damage=0",owner.serial);
      const float at=owner.state==Eat?cfg.eat_hit_ms:cfg.bite_hit_ms;
      const auto* cap=capability(owner.attacker);const bool extended=cap&&cap->extended;
      if(!owner.hit&&(due(owner.last_phase,phase,at)||(extended&&phase>=at))){
       if(!extended||mouth_ready()){
        owner.hit=true;if(!damage(owner.state==Eat))release("damage_refused");
       }else if(bite_wait_serial!=owner.serial||bite_wait_state!=owner.state){
        bite_wait_serial=owner.serial;bite_wait_state=owner.state;
        if(logf)logf("OBERONGRAB bite_wait serial=%u state=%u phase_ms=%.0f reason=carrying_to_live_jaw damage=0",owner.serial,unsigned(owner.state),double(phase));
       }
      }
      if(owner.live()&&phase>=owner.duration-cfg.end_epsilon_ms)release(owner.state==Eat?"eat_end":"bite_end");
     }else if(owner.state==Drop&&phase>=cfg.drop_release_ms)release("drop");
     else if(owner.state==Throw&&phase>=cfg.throw_release_ms)release("throw",true);
     if(owner.clip_token==tok)owner.last_phase=phase;
    }
   }
  }
 }
 if(owner.state==Releasing&&((fresh&&peer.serial==owner.serial&&(peer.flags&Clear))||layer.unpaused_ms-owner.release_at>=cfg.heartbeat_ms*2))owner={};
 host.qpc=qpc;host.rows=layer.T.hash;host.settings=cfg.hash;host.host=layer.host_epoch;host.area=layer.area;host.flags=Enabled|(paused?Paused:0u)|(slice_on?kja_og::SliceEnabled:0u)|(hand_cut?kja_og::HandCut:0u);
 host.state=owner.state;host.serial=owner.serial;host.attacker=owner.attacker;host.generation=owner.generation;host.epoch=owner.epoch;
 host.target=owner.target;host.target_gen=owner.target_gen;host.player=layer.player_id;host.slot=owner.slot;host.escape_gap_ms=cfg.escape_attack_gap_ms;
 host.session=uint32_t(GetCurrentProcessId());if(owner.jaw)host.flags|=Jaw;
 kja_cr_win::write(map.data->k2,host);
}
inline void configure(const std::string& text){
 if(on)release("reconfigure");on=false;std::string err;if(!requested)return;
 if(!rancor01||!parse(text,layer.T,cfg,err)){if(logf)logf("RANCOR02 refused rows=%s rancor01=%d",err.c_str(),int(rancor01));return;}
 on=true;random_state^=GetTickCount64();layer.ops.capture_busy=blocked;layer.ops.capture_release=release_owner;
 layer.ops.capture_filter=filter;layer.ops.capture_contact=contact;layer.ops.capture_combo=combo_continue;
 if(logf)logf("RANCOR02 config source_v001 enabled=1 settings=%08x hand=%s jaw=%s damage=k2_d20 owner=single heartbeat_ms=%.0f",cfg.hash,cfg.hand.c_str(),cfg.jaw.c_str(),double(cfg.heartbeat_ms));
}
} // namespace r2
