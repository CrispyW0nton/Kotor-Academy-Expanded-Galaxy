// Included after SABERVFX01 in the sole compiled x86 root. Presentation only.
#include "blade_emitters_SABERVFX03C_v001.h"
#include "sabervfx_policy_SABERVFX03C_v001.h"
#include "sabervfx_policy_SABERVFX04_v001.h"
#include "sabervfx_hilt_SABERVFX04_v001.h"
#include "sabervfx_geometry_SABERVFX05_v001.h"
#include "sabervfx_assets_SABERVFX05_v001.h"
#include "sabervfx_gl_SABERVFX05_v001.h"
#include "sabervfx_motion_SABERVFX06_v001.h"
namespace sabervfx03c {
using V=kja_fpmuzzle::V;using kja_pose::T;
bool staff=true,npc_trail=true,thrown=false;
float staff_gain=1,npc_gain=1,throw_gain=1;
kja_sabervfx05::Settings look05{};
bool playfix12v_dual_throw=true;unsigned configured_look12v=3;

bool staff_enabled(){return staff&&staff_gain>0;}
float staff_opacity(){return staff_gain;}uint64_t barrier=0,logged[3]{};
struct Weapon {kja_saber_emitters::Pair geometry{};T world{};double out_ms=0,back_ms=0;};
struct Frame {uint64_t qpc=0;uint32_t frame=0;V base[4]{},tip[4]{},center[2]{};unsigned mask=0;float weight=0;};
struct Ring {Frame frames[32]{};unsigned head=0,count=0;uint32_t actor=0,epoch=0,generation=0,revision=0;uintptr_t gob=0;kja_sabervfx02::Gate gate{};
 void clear(){head=count=0;actor=epoch=generation=revision=0;gob=0;gate.clear();}
};
Ring npc[KJA_NPC_SLOTS];
kja_sabervfx_pose::Sample hand{};Weapon hand_weapon[2]{};
void pass_tick();
void prepare_launch06();void reset_motion06();
struct Flight {bool active=false,out_cue=false,return_cue=false;uint32_t sequence=0;uint64_t start=0;
 V origin[2]{},target{},normal{},base_offset[4]{},tip_offset[4]{};
 unsigned mask=0,handmask=0;uint32_t colour[2]{},item[2]{};double out_ms=0,back_ms=0;
 Frame frames[32]{};unsigned head=0,count=0;};
V hand_socket{};Flight flight{};uint32_t seen_throw=0,launch_sequence=0;uint64_t launch_qpc=0;unsigned object_candidates=0;
void select_look12v(){
 if(flight.active&&flight.start)return; // pin one renderer through launch/catch
 const auto blade=[](unsigned c){return c==KJA_W_SABER||c==KJA_W_SHORT;};
 const bool dual=blade(polled_equipment.right.weapon_class)&&blade(polled_equipment.left.weapon_class);
 const unsigned selected=playfix12v_dual_throw&&configured_look12v==2&&dual?3u:configured_look12v;
 if(selected!=look05.look){look05.look=selected;
  log("PLAYFIX12V dual_throw route configured=%u effective=%u dual=%d primary=%08x offhand=%08x primary_class=%u offhand_class=%u hands=primary_only offhand=held",configured_look12v,selected,int(dual),polled_equipment.right.object_id,polled_equipment.left.object_id,polled_equipment.right.weapon_class,polled_equipment.left.weapon_class);}
}

bool due(unsigned family){const auto t=GetTickCount64();if(logged[family]&&t-logged[family]<250)return false;logged[family]=t;return true;}
bool saber(unsigned cls){return cls==KJA_W_SABER||cls==KJA_W_SHORT||cls==KJA_W_STAFF;}
// All pointers are re-resolved inside this existing exact-image/game-thread path.
// The only native calls are already used by STANCE01, NPC/VFX01 and BRAINMOTION01.
bool weapon(uint32_t actor,const kja_equipped_weapon& w,unsigned side,Weapon& out){
 out={};if(!saber(w.weapon_class)||w.object_id==KJA_ITEM_NONE)return false;
 __try{
  using namespace kja_vfx_native;
  const auto srv=kja_cb_native::server();const auto c=srv?kja_cb_native::creature(srv,actor):0;
  const auto cc=c?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x58ae90)(c):0;
  if(!cc||(at<uint32_t>(cc,4)&0x7fffffffu)!=(actor&0x7fffffffu))return false;
  const uint32_t equipped=reinterpret_cast<uint32_t(__thiscall*)(void*,int)>(0x76e610)(ptr(cc),side?0x20:0x10);
  if((equipped&0x7fffffffu)!=(w.object_id&0x7fffffffu))return false;
  const auto it=item(client(),equipped);
  if(!it||(at<uint32_t>(it,0x14)&0x7fffffffu)!=(equipped&0x7fffffffu)||
     (at<uint32_t>(it,0x160)&0x7fffffffu)!=(actor&0x7fffffffu)||at<int>(it,0x19c)!=1)return false;
  const auto animation=at<uintptr_t>(it,0x78);if(!animation)return false;
  const auto gob=vf<uintptr_t(__thiscall*)(uintptr_t,int)>(animation,8)(animation,0xff);if(!gob)return false;
  const auto model=at<uint32_t>(gob,0x84);if(!model)return false;
  auto reader=[](uint32_t a,void* p,size_t n){return kja_stance_length::native_read(a,p,n);};
  out.geometry=kja_saber_emitters::measure(reader,model);
  const unsigned expected=w.weapon_class==KJA_W_STAFF?2:1;
  if(!out.geometry.valid||out.geometry.count!=expected)return false;
  float q[4]{};kja_vec3 pos{};memcpy(q,ptr(gob+0xb0),sizeof(q));memcpy(&pos,ptr(gob+0xa4),sizeof(pos));
  double n=0;for(float v:q)n+=double(v)*v;
  const float scale=at<float>(gob,0x1e0);
  if(!std::isfinite(n)||std::fabs(n-1)>.02||!std::isfinite(scale)||std::fabs(scale-1)>.001)return false;
  out.world=kja_pose::quaternion(q[1],q[2],q[3],q[0]);out.world.p={pos.x,pos.y,pos.z};if(!kja_pose::finite(out.world.p))return false;
  return true;
 }__except(EXCEPTION_EXECUTE_HANDLER){out={};return false;}
}
void measured(kja_sabervfx_pose::Sample& s,unsigned side,const Weapon& w){
 s.mask&=~(3u<<(2*side));
 for(unsigned i=0;i<w.geometry.count;++i){const auto& b=w.geometry.blade[i];T local{};
  for(unsigned j=0;j<9;++j)local.r[j]=b.model.r[j];local.p={b.model.p.x,b.model.p.y,b.model.p.z};
  const unsigned index=2*side+i;s.world[index]=kja_pose::mul(w.world,local);s.length[index]=float(b.length);s.mask|=1u<<index;}
}
void capture(kja_sabervfx_pose::Sample& s){
 const auto now=kja::now(),freq=kja::frequency();hand_socket={s.world[0].p.x,s.world[0].p.y,s.world[0].p.z};
 for(unsigned side=0;side<2;++side){const auto& w=side?polled_equipment.left:polled_equipment.right;
  if(!saber(w.weapon_class))continue;
  const bool is_staff=w.weapon_class==KJA_W_STAFF;
  if(is_staff)s.mask&=~(3u<<(2*side));
  const bool duel=kja_duelfx02_pose::presenting&&kja_duelfx02_pose::presenting(polled_equipment.player_id);
  if((is_staff&&!staff)||(!duel&&!sabervfx02::state.append(s.qpc,now,freq)))continue;
  Weapon measured_weapon{};if(!weapon(polled_equipment.player_id,w,side,measured_weapon))continue;
  measured(s,side,measured_weapon);
  if(is_staff&&due(0))log("SABERVFX03C event kind=staff actor=%08x hand=%u emitters=2 node0=%s/%u node1=%s/%u lengths=%.3f,%.3f route=live_model",
   polled_equipment.player_id,side,measured_weapon.geometry.blade[0].name,measured_weapon.geometry.blade[0].node_id,
   measured_weapon.geometry.blade[1].name,measured_weapon.geometry.blade[1].node_id,measured_weapon.geometry.blade[0].length,measured_weapon.geometry.blade[1].length);
 }
 hand=s;for(auto& w:hand_weapon)w={};
 if(thrown&&!kja_throw::yielding())for(unsigned side=0;side<2;++side)
  weapon(polled_equipment.player_id,side?polled_equipment.left:polled_equipment.right,side,hand_weapon[side]);
}
void release(kja_npc_pose::Slot* p){for(unsigned i=0;i<KJA_NPC_SLOTS;++i)if(p==&kja_enemy::runtime.slot[i].pose){npc[i].clear();return;}}
void clear(){
 pass_tick();reset_motion06();barrier=kja::now();for(auto& r:npc)r.clear();for(auto& s:kja_enemy::runtime.slot)s.pose.saber_sample={};
 hand={};for(auto& w:hand_weapon)w={};hand_socket={};flight={};launch_sequence=0;launch_qpc=0;seen_throw=kja_throw::rt.st.sequence;object_candidates=0;
}
void color(uint32_t packed,float alpha){
 static const float rgb[11][3]={{.15f,.45f,1.f},{1.f,.08f,.04f},{1.f,.4f,.05f},{1.f,.9f,.1f},
        {.1f,1.f,.2f},{.15f,.35f,1.f},{.65f,.15f,1.f},{.2f,1.f,1.f},{.85f,.9f,1.f},{.4f,1.f,.65f},{.8f,.45f,.15f}};
 const unsigned c=KJA_COLOR_ENUM(packed);const auto& v=rgb[c<=KJA_COLOR_LAST&&c<11?c:0];glColor4f(v[0],v[1],v[2],alpha);
}
V point(kja_pose::V v){return {v.x,v.y,v.z};}
void draw(const Frame* frames,unsigned head,unsigned count,uint64_t now,uint64_t freq,const kja_equipped_weapon& right,const kja_equipped_weapon& left,double end_fade=1,double opacity_gain=1){
 if(!freq)return;
 glBlendFunc(GL_SRC_ALPHA,GL_ONE);
 for(unsigned i=1;i<count;++i){const auto& a=frames[(head+32-count+i-1)%32];const auto& b=frames[(head+32-count+i)%32];
  if(b.qpc<=a.qpc||now<a.qpc)continue;const double dt=double(b.qpc-a.qpc)/freq,age=double(now-a.qpc)*1000/freq;
  if(dt<=0||dt>.1)continue;
  for(unsigned blade=0;blade<4;++blade){if(!(a.mask&b.mask&(1u<<blade)))continue;
   const double speed=kja_fpmuzzle::length(b.tip[blade]-a.tip[blade])/dt;
   const auto& w=blade<2?right:left;
   const double effect_gain=opacity_gain*(w.weapon_class==KJA_W_STAFF?staff_gain:1);
   const float alpha=float(std::min(.8,kja_sabervfx::trail_alpha(age,120,speed,sabervfx01::trail.gain)*effect_gain*std::min(a.weight,b.weight)*end_fade));
   if(alpha<=0)continue;
   glBegin(GL_QUADS);color(w.color,alpha*.15f);sabervfx01::vertex(a.base[blade]);sabervfx01::vertex(b.base[blade]);
   color(w.color,alpha);sabervfx01::vertex(b.tip[blade]);sabervfx01::vertex(a.tip[blade]);glEnd();
  }
 }
}
void npcs(uint64_t now,uint64_t freq){
 auto& rt=kja_enemy::runtime;
 for(unsigned i=0;i<KJA_NPC_SLOTS;++i){auto& history=npc[i];auto& r=rt.slot[i];const auto& g=r.grant;const auto& os=rt.owner.slot[i];
  const auto& p=r.pose;auto s=p.saber_sample;const auto& st=p.status;
  if(!npc_trail||npc_gain<=0||!rt.live()||!rt.peer_fresh||rt.in.paused||rt.in.gui||rt.in.loading||rt.in.scripted||
   os.state!=KJA_NPC_OWNED||g.state!=KJA_NPC_OWNED||g.hp<=0||os.object_id!=g.object_id||os.owner_epoch!=g.owner_epoch||
   !p.ready||!p.lease.owned||!s.qpc||s.qpc<=barrier||s.qpc>now||!freq||(now-s.qpc)*1000/freq>100||
   s.frame!=p.packet.frame||s.epoch!=g.owner_epoch||s.generation!=g.generation||p.packet.k2_object_id!=g.object_id||
   st.qpc!=s.qpc||st.object_id!=g.object_id||st.owner_epoch!=g.owner_epoch||
   (st.flags&(KJA_NPC_S_HELD|KJA_NPC_S_KNOCKDOWN|KJA_NPC_S_FOLLOW|KJA_NPC_S_KICKING))){history.clear();continue;}
  if(history.actor!=g.object_id||history.epoch!=g.owner_epoch||history.generation!=g.generation||history.revision!=g.loadout_revision||history.gob!=r.gob){
   history.clear();history.actor=g.object_id;history.epoch=g.owner_epoch;history.generation=g.generation;history.revision=g.loadout_revision;history.gob=r.gob;}
  bool action=(st.flags&KJA_NPC_S_ATTACKING)&&kja_sabervfx03c::blade_attack(st.saber_move);
  const bool duel=kja_duelfx02_pose::presenting&&kja_duelfx02_pose::presenting(g.object_id);
  if(kja_eai05_k2::rt.motion_selected(int(i))){auto& m=kja_eai05_k2::rt.motion;action=m.permits(int(i),g,m.peer.slot[i].key.sequence,s.qpc);}
  action=action||duel; // DUELFX02: native exchange beats keep trails alive after the authoritative JA bounce
  unsigned mask=0;if(st.flags&KJA_NPC_S_SABER_R)mask|=g.right.weapon_class==KJA_W_STAFF?3u:1u;
  if(st.flags&KJA_NPC_S_SABER_L)mask|=g.left.weapon_class==KJA_W_STAFF?12u:4u;
  const uint32_t word=kja_sabervfx02::tag|(mask<<10)|(action?kja_sabervfx02::action_bit:0);
  const bool edge=!(history.gate.word&kja_sabervfx02::action_bit)&&action;
  history.gate.accept(word,s.qpc);
  if(edge)history.head=history.count=0;
  const auto& gate=history.gate;
  const auto last=history.count?history.frames[(history.head+31)%32].qpc:0;
  if(gate.append(s.qpc,now,freq)&&(!last||(s.qpc>last&&double(s.qpc-last)*1000/freq>=33))){
   Frame f{};f.qpc=s.qpc;f.frame=s.frame;f.weight=float(gate.weight(s.qpc,now,freq));
   for(unsigned side=0;side<2;++side){const auto& w=side?g.left:g.right;if(!(mask&(3u<<(2*side)))||!saber(w.weapon_class))continue;
    if(w.weapon_class==KJA_W_STAFF&&!staff)continue;Weapon native{};if(!weapon(g.object_id,w,side,native))continue;measured(s,side,native);
    for(unsigned b=0;b<native.geometry.count;++b){const unsigned index=2*side+b;const auto& t=s.world[index];
     f.base[index]=point(t.p);f.tip[index]=f.base[index]+point(kja_pose::rotate(t,{0,0,1}))*s.length[index];f.mask|=1u<<index;}
   }
   if(last){const auto& previous=history.frames[(history.head+31)%32];bool jump=double(s.qpc-last)/freq>.1;
    for(unsigned b=0;b<4;++b)if((f.mask&previous.mask&(1u<<b))&&kja_fpmuzzle::length(f.base[b]-previous.base[b])>2)jump=true;
    if(jump)history.head=history.count=0;}
   history.frames[history.head]=f;history.head=(history.head+1)%32;if(history.count<32)++history.count;
   if(f.mask&&due(1))log("SABERVFX03C event kind=npc_trail slot=%u actor=%08x epoch=%u move=%d blades=%u route=%s",
    i,g.object_id,g.owner_epoch,st.saber_move,f.mask,kja_eai05_k2::rt.motion_selected(int(i))?"accepted_native_window":"JA_move");
  }
  const double fade=(gate.word&kja_sabervfx02::action_bit)?1:gate.weight(last,now,freq);
  draw(history.frames,history.head,history.count,now,freq,g.right,g.left,fade,npc_gain);
 }
}
// Route (a) uses only the qualified server area ID list and VFX01 client object
// resolver/projectile vtable. A projectile candidate is never presumed to be a
// saber: no qualified owner/target/birth-to-throw identity exists in this API.
unsigned probe_objects(uint32_t actor){
 __try{using namespace kja_vfx_native;const auto srv=kja_cb_native::server();const auto c=srv?kja_cb_native::creature(srv,actor):0;
  const auto area=c?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(c):0;if(!area)return 0;
  const auto ids=at<uintptr_t>(area,0x194);const int count=at<int>(area,0x198);if(count<0||count>65536||(!ids&&count))return 0;
  unsigned found=0;for(int i=0;i<std::min(count,256);++i)if(projectile(at<uint32_t>(ids,size_t(i)*4)))++found;return found;
 }__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
bool cue(const char* resource,V p){__try{return kja_vfx_native::sound_gain(resource,kja_fpmuzzle::native(p),15,throw_gain);}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
// 005A8ED2..005A8EE7 speed = total_path / CastTime * 2000;
// 005A915B..005A916C leg_ms = leg_distance / speed * 2000.
// The factors cancel: total flight is the loaded CastTime, NOT throwback's
// zero-length hold clip. The analytic two-leg presentation divides it equally.
double flight_time(uint32_t spell){__try{const auto r=kja_throw::spell_row(spell);const int t=r?kja_cb_native::field<int>(r,0xb4):-1;return t>=100&&t<=8000?double(t):-1;}__except(EXCEPTION_EXECUTE_HANDLER){return -1;}}
void observe_launch(uintptr_t creature,uintptr_t item){
 // Invoked by the already installed exact-byte-gated SABERTHROW01 hook, after
 // the handler has scheduled the outgoing visual. Copies only; no sound/GL.
 __try{using namespace kja_vfx_native;const auto& rt=kja_throw::rt;
  if(!thrown||!sabervfx01::live()||!kja_throw::yielding()||rt.st.result!=1||!rt.st.sequence||rt.presentation_qpc<=barrier||
   !creature||!item||at<uint32_t>(creature,4)!=polled_equipment.player_id||
   (at<uint32_t>(item,0x14)&0x7fffffffu)!=(polled_equipment.right.object_id&0x7fffffffu))return;
  if(launch_sequence==rt.st.sequence)return;select_look12v();launch_sequence=rt.st.sequence;launch_qpc=kja::now();
  if(look05.look==3)prepare_launch06(); // value-only, actual native scheduling witness
 }__except(EXCEPTION_EXECUTE_HANDLER){} // observer faults cannot reach damage authority
}
// Procedural spinning stand-in. No engine model, renderer registry or GL resource.
V spin_tip(V v,V normal,double phase){
 const double c=std::cos(phase),s=std::sin(phase);
 return v*c+sabervfx01::cross(normal,v)*s+normal*(kja_fpmuzzle::dot(normal,v)*(1-c));
}
void soft_band(V a,V b,V across,double wa,double wb,float aa,float ab,uint32_t colour,bool white=false){
 // Four strips: zero alpha on BOTH lateral boundaries, no opaque polygon edge.
 static const double x[5]={-1,-.5,0,.5,1};
 glBegin(GL_QUADS);
 for(unsigned k=0;k<4;++k){
  auto v=[&](V p,double w,float alpha,unsigned j){
   const float opacity=alpha*float(kja_sabervfx04::edge_alpha(x[j]));
   if(white)glColor4f(1,1,1,opacity);else color(colour,opacity);
   sabervfx01::vertex(p+across*(w*x[j]));
  };
  v(a,wa,aa,k);v(b,wb,ab,k);v(b,wb,ab,k+1);v(a,wa,aa,k+1);
 }
 glEnd();
}
void standin(const Frame& f,const kja_fpmuzzle::Camera& cam,float fade,const uint32_t* colours=nullptr){
 for(unsigned hand_index=0;hand_index<2;++hand_index){
  const unsigned first=hand_index*2;if(!(f.mask&(1u<<first)))continue;
  const V axis=sabervfx01::unit(f.tip[first]-f.base[first]);
  const V side=sabervfx01::unit(sabervfx01::cross(axis,std::fabs(axis.z)>.9?V{0,1,0}:V{0,0,1}));
  const V other=sabervfx01::cross(axis,side);
  // A solid, capped twelve-sided grip, pommel and emitter collar. Staff spans
  // the TWO measured roots; a single hilt extends back 24 cm from its root.
  const V start=(f.mask&(1u<<(first+1)))?f.base[first+1]:f.base[first]-axis*.24;
  const V end=f.base[first]-axis*.012;
  glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  for(unsigned band=0;band<kja_sabervfx04_hilt::hilt_rings-1;++band){
   const auto& a=kja_sabervfx04_hilt::hilt_profile[band];const auto& b=kja_sabervfx04_hilt::hilt_profile[band+1];
   glBegin(GL_QUADS);
   for(unsigned k=0;k<12;++k){
    const auto vertex=[&](unsigned j,const double* ring){
     const auto& p=kja_sabervfx04_hilt::hilt_circle[j%12];
     const float shade=float(.24+.40*(p[0]*.5+.5));glColor4f(shade,shade*.98f,shade*.93f,fade);
     sabervfx01::vertex(start+(end-start)*ring[0]+(side*p[0]+other*p[1])*ring[1]);
    };
    vertex(k,a);vertex(k,b);vertex(k+1,b);vertex(k+1,a);
   }glEnd();
  }
  glBlendFunc(GL_SRC_ALPHA,GL_ONE);
  for(unsigned blade=first;blade<first+2;++blade){if(!(f.mask&(1u<<blade)))continue;
   const V delta=f.tip[blade]-f.base[blade];
   const V across=sabervfx01::unit(sabervfx01::cross(delta,cam.forward));
   // Split along the span: each polygon is at most 1/8 blade length long.
   for(unsigned k=0;k<8;++k){const double t0=k/8.,t1=(k+1)/8.;
    const V a=f.base[blade]+delta*t0,b=f.base[blade]+delta*t1;
    const float aa=fade*float(std::min(1.,t0*8.)*std::min(1.,(1-t0)*8.));
    const float ab=fade*float(std::min(1.,t1*8.)*std::min(1.,(1-t1)*8.));
    soft_band(a,b,across,std::min(.035,kja_fpmuzzle::length(delta)*.05),std::min(.035,kja_fpmuzzle::length(delta)*.05),aa*.65f,ab*.65f,colours?colours[hand_index]:flight.colour[hand_index]);
    soft_band(a,b,across,std::min(.009,kja_fpmuzzle::length(delta)*.015),std::min(.009,kja_fpmuzzle::length(delta)*.015),aa,ab,colours?colours[hand_index]:flight.colour[hand_index],true);
   }
  }
 }
}
void tip_ribbons(uint64_t now,uint64_t freq,const kja_fpmuzzle::Camera& cam){
 glBlendFunc(GL_SRC_ALPHA,GL_ONE);
 if(flight.count<3)return;
 unsigned used=std::min(flight.count,kja_sabervfx04::ribbon_samples);
 while(used>1){const auto stamp=flight.frames[(flight.head+32-used)%32].qpc;
  if(now>=stamp&&double(now-stamp)*1000/freq<=kja_sabervfx04::ribbon_ms)break;--used;}
 if(used<3)return;
 for(unsigned blade=0;blade<4;++blade){
  for(unsigned i=1;i<used;++i){
   const auto& a=flight.frames[(flight.head+32-used+i-1)%32];
   const auto& b=flight.frames[(flight.head+32-used+i)%32];
   if(!(a.mask&b.mask&(1u<<blade))||b.qpc<=a.qpc||now<a.qpc)continue;
   const double age_a=double(now-a.qpc)*1000/freq,age_b=double(now-b.qpc)*1000/freq;
   if(age_a>kja_sabervfx04::ribbon_ms)continue;
   const double length=kja_fpmuzzle::length(b.tip[blade]-b.base[blade]);
   const V travel=b.tip[blade]-a.tip[blade];
   // A hitch/teleport drops a segment instead of making a broad fan.
   if(!kja_sabervfx04::short_segment(kja_fpmuzzle::length(travel),length))continue;
   const double ta=double(i-1)/(used-1),tb=double(i)/(used-1);
   const V across=sabervfx01::unit(sabervfx01::cross(travel,cam.forward));
   const double wa=length*kja_sabervfx04::tail_width(ta),wb=length*kja_sabervfx04::tail_width(tb);
   const float aa=float(kja_sabervfx04::end_alpha(ta)*(1-age_a/kja_sabervfx04::ribbon_ms)*a.weight*throw_gain*.7);
   const float ab=float(kja_sabervfx04::end_alpha(tb)*(1-age_b/kja_sabervfx04::ribbon_ms)*b.weight*throw_gain*.7);
   soft_band(a.tip[blade],b.tip[blade],across,wa,wb,aa,ab,flight.colour[blade/2]);
  }
 }
}

#include "sabervfx_look_SABERVFX05_v001.inl"
#include "sabervfx_look_SABERVFX06_v001.inl"

void throws(uint64_t now,uint64_t freq,const kja_fpmuzzle::Camera& camera){
 if(kja_throw::original){flight={};reset_motion06();return;} // guard every legacy look, including look 3
 select_look12v();
 if(look05.look==3){throws06(now,freq,camera);return;}
 const auto& st=kja_throw::rt.st;
 if(!thrown||throw_gain<=0||!freq){flight={};return;}
 if(st.sequence!=seen_throw){
  seen_throw=st.sequence;flight={};object_candidates=probe_objects(polled_equipment.player_id);
  const double duration=flight_time(st.spell);
  if(st.result!=1||!st.busy_ms||!kja_throw::yielding()||kja_throw::rt.presentation_qpc<=barrier||
   !hand.qpc||hand.qpc>now||(now-hand.qpc)*1000/freq>150||!hand_weapon[0].geometry.valid||
   !kja_saberthrow::installed||kja_saberthrow::faulted||duration<=0)return;
  flight.active=true;flight.sequence=st.sequence;flight.out_ms=duration*.5;flight.back_ms=duration*.5;
  flight.target=kja_fpmuzzle::vec(kja_throw::rt.presentation_target);
  for(unsigned side=0;side<2;++side){if(!kja_sabervfx05::thrown_hand(look05.look,side))continue;const auto& w=hand_weapon[side];if(!w.geometry.valid)continue;
   flight.origin[side]=point(w.world.p);flight.colour[side]=(side?polled_equipment.left:polled_equipment.right).color;
   if(look05.look==2&&!native_colour05(side,flight.colour[side])){
    log("SABERVFX05 admission_refused seq=%u reason=native_item_colour_unavailable",flight.sequence);flight={};return;
   }
   flight.item[side]=(side?polled_equipment.left:polled_equipment.right).object_id;
   flight.handmask|=1u<<side;
   for(unsigned i=0;i<w.geometry.count;++i){const auto& blade=w.geometry.blade[i];T local{};
    for(unsigned j=0;j<9;++j)local.r[j]=blade.model.r[j];local.p={blade.model.p.x,blade.model.p.y,blade.model.p.z};
    const T world=kja_pose::mul(w.world,local);const unsigned b=side*2+i;
    flight.base_offset[b]=point(world.p)-flight.origin[side];
    flight.tip_offset[b]=flight.base_offset[b]+point(kja_pose::rotate(world,{0,0,1}))*blade.length;
    flight.mask|=1u<<b;
   }
  }
  const V path=flight.target-flight.origin[0];
  flight.normal=sabervfx01::unit(sabervfx01::cross(path,{0,0,1}));
  if(kja_fpmuzzle::length(sabervfx01::cross(path,{0,0,1}))<.01)flight.normal={0,1,0};
  if(look05.look==2){
   // Rotate the frozen measured assembly into the spin plane as one rigid unit.
   // A blade parallel to the spin axis must not collapse to a stationary line.
   const V original_axis=sabervfx01::unit(flight.tip_offset[0]-flight.base_offset[0]);
   V projected=original_axis-flight.normal*kja_fpmuzzle::dot(original_axis,flight.normal);
   if(kja_fpmuzzle::length(projected)<.001)projected=sabervfx01::unit(path);
   projected=sabervfx01::unit(projected);
   const V rotation=sabervfx01::cross(original_axis,projected);const double sine=kja_fpmuzzle::length(rotation);
   if(sine>.00001){const V axis=rotation*(1/sine);const double angle=std::atan2(sine,kja_fpmuzzle::dot(original_axis,projected));
    for(unsigned b=0;b<4;++b)if(flight.mask&(1u<<b)){
     flight.base_offset[b]=spin_tip(flight.base_offset[b],axis,angle);flight.tip_offset[b]=spin_tip(flight.tip_offset[b],axis,angle);
    }
   }
  }
 }
 if(!flight.active)return;
 if(!st.busy_ms||!kja_throw::yielding()||kja_saberthrow::faulted){flight={};return;}
 if(!flight.start){if(launch_sequence!=flight.sequence||launch_qpc<=barrier||launch_qpc>now)return;flight.start=launch_qpc;object_candidates=probe_objects(polled_equipment.player_id);}
 const double age=now>=flight.start?double(now-flight.start)*1000/freq:-1;
 if(age<0)return;
 if(!kja_sabervfx03c::flight_live(age,flight.out_ms,flight.back_ms)){flight={};return;}
 const double fraction=kja_sabervfx03c::flight_fraction(age,flight.out_ms,flight.back_ms);
 const V center=flight.origin[0]+(flight.target-flight.origin[0])*fraction;
 if(!flight.out_cue){flight.out_cue=true;const bool ok=cue("cb_ls_swinglong1",center);
  if(look05.look==1){
   log("SABERVFX03C event kind=throw v002 seq=%u route=spinning_standin phase=out timing=K2_CastTime out_ms=%.1f back_ms=%.1f object_candidates=%u object_bound=0 hands=%u blades=%u ribbon=tip_history samples=12 tail_width=0 spin_ms=180 audio=%d",
    flight.sequence,flight.out_ms,flight.back_ms,object_candidates,flight.handmask,flight.mask,int(ok));
  }else{
   log("SABERVFX03C event kind=throw v003 seq=%u route=lightsaber_standin look=2 phase=out timing=K2_CastTime out_ms=%.1f back_ms=%.1f object_candidates=%u object_bound=0 hands=%u blades=%u colour=%u texture=%s blade_m=%.3f ribbon=travel_center samples=32 ribbon_half_width_m=%.3f spin_ms=%.1f audio=%d",
    flight.sequence,flight.out_ms,flight.back_ms,object_candidates,flight.handmask,flight.mask,KJA_COLOR_ENUM(flight.colour[0]),
    kja_sabervfx05_assets::textures[kja_sabervfx05::texture_family(flight.colour[0])].name,kja_fpmuzzle::length(flight.tip_offset[0]-flight.base_offset[0]),look05.ribbon_width,look05.spin_ms,int(ok));
  }}
 if(age>=flight.out_ms&&!flight.return_cue){flight.return_cue=true;const bool ok=cue("cb_ls_swinglong2",center);
  if(look05.look==1)log("SABERVFX03C event kind=throw v002 seq=%u route=spinning_standin phase=return audio=%d",flight.sequence,int(ok));
  else log("SABERVFX03C event kind=throw v003 seq=%u route=lightsaber_standin look=2 phase=return audio=%d",flight.sequence,int(ok));}
 Frame current{};current.qpc=now;current.mask=flight.mask;
 current.weight=float(std::min(kja_sabervfx03c::clamp01(age/20),kja_sabervfx03c::clamp01((flight.out_ms+flight.back_ms-age)/60)));
 V catch_home[2]={flight.origin[0],flight.origin[1]};
 if(age>=flight.out_ms)for(unsigned side=0;side<2;++side)if(flight.handmask&(1u<<side)){
  Weapon w{};if(weapon(polled_equipment.player_id,side?polled_equipment.left:polled_equipment.right,side,w))catch_home[side]=point(w.world.p);
 }
 for(unsigned blade=0;blade<4;++blade){if(!(flight.mask&(1u<<blade)))continue;
  const unsigned side=blade/2;
  // Each hand starts at its own hilt, converging to two separated lanes. The
  // return follows the current held hilt when available, avoiding a stale catch.
  const V home=catch_home[side];
  const V lane=flight.normal*((flight.handmask==3?(side?-.12:.12):0)*fraction);
  const V c=home+(flight.target-home)*fraction+lane;
  current.center[side]=c;
  const double phase=age*6.283185307179586/(look05.look==2?look05.spin_ms:180.)+(side?3.141592653589793:0);
  current.base[blade]=c+spin_tip(flight.base_offset[blade],flight.normal,phase);
  current.tip[blade]=c+spin_tip(flight.tip_offset[blade],flight.normal,phase);
 }
 const auto last=flight.count?flight.frames[(flight.head+31)%32].qpc:0;
 if(!last||double(now-last)*1000/freq>=8){
  if(last&&double(now-last)*1000/freq>100)flight.head=flight.count=0;
  flight.frames[flight.head]=current;flight.head=(flight.head+1)%32;if(flight.count<32)++flight.count;
 }
 if(look05.look==1){standin(current,camera,current.weight*std::min(1.f,throw_gain));tip_ribbons(now,freq,camera);}
 else render_look05(current,camera,now,freq);
}

// The existing FPV02/DISM04 paired draw/shadow hooks own the transaction.
// Hide only freshly re-resolved equipped weapon Gobs, never a body or native
// flying visual. Visibility is restored at the matching pass end and swept at
// the next game tick if an inherited end callback was missed.
struct HidePass {uintptr_t gob=0,model=0,root=0,bp=0;bool shadow=false;unsigned count=0;uintptr_t part[256]{};};
HidePass hide_passes[8]{};
bool away(){
 const auto now=kja::now(),freq=kja::frequency();
 return !kja_throw::original&&flight.active&&flight.start&&now>=flight.start&&freq&&sabervfx01::live()&&
  kja_sabervfx03c::flight_live(double(now-flight.start)*1000/freq,flight.out_ms,flight.back_ms);
}
uintptr_t held_gob(unsigned side){
 using namespace kja_vfx_native;const auto& w=side?polled_equipment.left:polled_equipment.right;
 if(!(flight.handmask&(1u<<side))||w.object_id!=flight.item[side])return 0;
 const auto it=item(client(),w.object_id);
 if(!it||(at<uint32_t>(it,0x160)&0x7fffffffu)!=(polled_equipment.player_id&0x7fffffffu))return 0;
 const auto animation=at<uintptr_t>(it,0x78);return animation?vf<uintptr_t(__thiscall*)(uintptr_t,int)>(animation,8)(animation,0xff):0;
}
bool collect_hide(uintptr_t gob,uintptr_t part,unsigned depth,HidePass& s){
 using kja_vfx_native::at;
 if(!part||depth>=128||s.count>=256||at<uintptr_t>(part,0x40)!=gob)return false;
 // Collect before writing: an incomplete traversal must not half-hide a saber.
 if(at<uint8_t>(part,0x2c)==1)s.part[s.count++]=part;
 const auto children=at<uintptr_t>(part,0x30);const auto count=at<unsigned>(part,0x34);
 if(count>128||(!children&&count))return false;
 for(unsigned i=0;i<count;++i)if(!collect_hide(gob,at<uintptr_t>(children,4*i),depth+1,s))return false;
 return true;
}

// One independent world-space stand-in for the accepted peer image. Store only
// one host-frame's draw information. Native stock placement is the fallback
// when we cannot qualify the assembled source, geometry, colour or overlay.
struct PaidVisual {
    uint32_t frame=~0u;
    kja_throwfix02::SaberImage image{};
    Frame draw{};
    uint32_t colour[2]{};
    uintptr_t gob[5]{},model[5]{},root[5]{};
    unsigned count=0,revision=0;
    kja_saber_emitters::Pair geometry{};
};
PaidVisual paid_visual{};
bool throw_contact_display(uint64_t host,uint32_t token,uint32_t actor,uint32_t item,uint32_t area,
                           unsigned blade,kja_vec3& hilt,kja_vec3& root,kja_vec3& tip,
                           uint64_t& qpc,uint32_t& entity) {
    const auto& image=paid_visual.image;
    const auto& shown=paid_visual.draw;
    if (image.host!=host||image.token!=token||image.player!=actor||image.item!=item||
        image.area!=area||!image.entity||!shown.qpc||blade>=4||!(shown.mask&(1u<<blade))) return false;
    qpc=shown.qpc;
    entity=image.entity;
    hilt={image.origin.x,image.origin.y,image.origin.z};
    const auto point=[](V p){return kja_vec3{float(p.x),float(p.y),float(p.z)};};
    root=point(shown.base[blade]);
    tip=point(shown.tip[blade]);
    return true;
}
bool paid_ready() {
    return paid_visual.frame==frame && paid_visual.count &&
        sabervfx01::live() && saberthrow02::same_paid_image(paid_visual.image);
}
bool arm_paid(const kja_throwfix02::SaberImage& image,uintptr_t main,const T& world) {
    if(!sabervfx01::hooked||!sabervfx01::live()||!wglGetCurrentContext()||
       !saberthrow02::same_paid_image(image))return false;
    if(paid_visual.frame==frame&&paid_visual.image.token==image.token&&paid_visual.gob[0]==main)
        return paid_ready();

    using kja_vfx_native::at;
    PaidVisual next{};
    next.gob[0]=main;
    const int children=kja_dism4_native::BackendImpl::subs(main,next.gob+1);
    if(children<0)return false;
    next.count=unsigned(children+1);
    for(unsigned i=0;i<next.count;++i){
        next.model[i]=at<uintptr_t>(next.gob[i],0x84);
        next.root[i]=at<uintptr_t>(next.gob[i],0x98);
        if(!next.model[i]||!next.root[i]||at<uintptr_t>(next.root[i],0x40)!=next.gob[i])return false;
        HidePass validation{};
        if(!collect_hide(next.gob[i],next.root[i],0,validation))return false;
    }
    next.revision=polled_equipment.revision;
    if(paid_visual.image.host==image.host&&paid_visual.image.token==image.token&&
       paid_visual.image.item==image.item&&paid_visual.gob[0]==main&&
       paid_visual.model[0]==next.model[0]&&paid_visual.revision==next.revision){
        next.geometry=paid_visual.geometry;
        next.colour[0]=paid_visual.colour[0];
    }else{
        Weapon source{};
        if(!weapon(image.player,polled_equipment.right,0,source)||!native_colour05(0,next.colour[0]))return false;
        next.geometry=source.geometry;
    }
    GLint vp[4]{};
    glGetIntegerv(GL_VIEWPORT,vp);
    kja_fpmuzzle::Camera cam{};
    if(!gunworld01::camera(vp[2],vp[3],cam))return false;
    for(unsigned i=0;i<next.geometry.count;++i){
        const auto& blade=next.geometry.blade[i];
        T local{};
        for(unsigned j=0;j<9;++j)local.r[j]=blade.model.r[j];
        local.p={blade.model.p.x,blade.model.p.y,blade.model.p.z};
        const auto emitter=kja_pose::mul(world,local);
        const auto tip=emitter.p+kja_pose::rotate(emitter,{0,0,1})*blade.length;
        if(!kja_pose::finite(emitter.p)||!kja_pose::finite(tip)||!std::isfinite(blade.length)||
           blade.length<=0.||blade.length>2.)return false;
        next.draw.base[i]=point(emitter.p);next.draw.tip[i]=point(tip);next.draw.mask|=1u<<i;
    }
    if(!next.draw.mask)return false;
    next.draw.center[0]=point(world.p);
    next.draw.qpc=kja_cb::now();
    next.frame=frame;next.image=image;
    paid_visual=next;
    return true;
}

bool paid_source_gob(uintptr_t gob) {
    if(paid_visual.frame!=frame||!gob)return false;
    for(unsigned i=0;i<paid_visual.count;++i){
        if(gob==paid_visual.gob[i] && kja_vfx_native::at<uintptr_t>(gob,0x84)==paid_visual.model[i] &&
           kja_vfx_native::at<uintptr_t>(gob,0x98)==paid_visual.root[i])return paid_ready();
    }
    return false;
}

void render_paid(const kja_fpmuzzle::Camera& cam) {
    if(!paid_ready())return;
    // Clear only the primary's held world ribbon while its one world image
    // owns presentation. Preserve any genuinely held off-hand blade/history.
    kja_sabervfx_pose::sample.mask&=~3u;
    for(auto& held:sabervfx01::history)held.mask&=~3u;
    static uint64_t last_host=0;
    static uint32_t last_token=0,last_frame=~0u;
    static unsigned draws=0;
    if(last_host!=paid_visual.image.host||last_token!=paid_visual.image.token){
        last_host=paid_visual.image.host;last_token=paid_visual.image.token;draws=0;last_frame=~0u;
    }
    if(last_frame==frame)return;
    last_frame=frame;
    standin(paid_visual.draw,cam,1.f,paid_visual.colour);
    if(++draws==1||draws%12==0){
        const auto& p=paid_visual.image.origin;
        V ndc{};
        const bool projected=kja_fpmuzzle::divide(kja_fpmuzzle::transform(cam.clip,{p.x,p.y,p.z,1}),ndc);
        log("SABERDRAW140 submit token=%u item=%08x peer_entity=%u colour=%u blade_mask=%u gobs=%u frame=%u draws=%u xyz=%.3f,%.3f,%.3f ndc_ok=%d ndc=%.3f,%.3f",
            paid_visual.image.token,paid_visual.image.item,paid_visual.image.entity,
            KJA_COLOR_ENUM(paid_visual.colour[0]),paid_visual.draw.mask,paid_visual.count,frame,draws,p.x,p.y,p.z,
            int(projected),ndc.x,ndc.y);
    }
}

void restore_hide(HidePass& s){
 using kja_vfx_native::at;
 if(!s.bp)return;
 if(at<uintptr_t>(s.gob,0x84)==s.model&&at<uintptr_t>(s.gob,0x98)==s.root)
  for(unsigned i=0;i<s.count;++i)if(at<uintptr_t>(s.part[i],0x40)==s.gob&&at<uint8_t>(s.part[i],0x2c)==0)at<uint8_t>(s.part[i],0x2c)=1;
 s={};
}
void pass_tick(){if(GetCurrentThreadId()!=game_thread)return;
 for(auto& s:hide_passes){__try{restore_hide(s);}__except(EXCEPTION_EXECUTE_HANDLER){s={};}}
}
void pass_begin_impl(uintptr_t gob,uintptr_t bp,bool shadow){
 using kja_vfx_native::at;
 if(!gob||!bp)return;
 const bool paid=paid_source_gob(gob);
 if(!paid&&(!away()||(gob!=held_gob(0)&&gob!=held_gob(1))))return;
 const auto root=at<uintptr_t>(gob,0x98);
 if(shadow&&at<uintptr_t>(bp,8)!=root)return;
 for(const auto& s:hide_passes)if(s.bp==bp&&s.shadow==shadow)return;
 HidePass* slot=nullptr;for(auto& s:hide_passes)if(!s.bp){slot=&s;break;}if(!slot)return;
 HidePass s{};s.gob=gob;s.model=at<uintptr_t>(gob,0x84);s.root=root;s.bp=bp;s.shadow=shadow;
 if(!collect_hide(gob,root,0,s))return;
 *slot=s;for(unsigned i=0;i<s.count;++i)at<uint8_t>(s.part[i],0x2c)=0;
 if(paid&&!shadow&&s.count&&gob==paid_visual.gob[0]){
  static uint32_t last_frame=~0u;
  static uint32_t last_token=0;
  if(last_frame!=frame&&(last_token!=paid_visual.image.token||frame%12==0)){
   last_frame=frame;
   last_token=paid_visual.image.token;
   log("SABERDRAW140 held_pass_hidden token=%u item=%08x frame=%u parts=%u",
       paid_visual.image.token,paid_visual.image.item,frame,s.count);
  }
 }
}
void pass_begin(uintptr_t gob,uintptr_t bp,bool shadow){if(GetCurrentThreadId()!=game_thread)return;
 __try{pass_begin_impl(gob,bp,shadow);}__except(EXCEPTION_EXECUTE_HANDLER){}
}
void pass_end(uintptr_t bp,bool shadow){if(GetCurrentThreadId()!=game_thread)return;
 for(auto& s:hide_passes)if(s.bp==bp&&s.shadow==shadow){__try{restore_hide(s);}__except(EXCEPTION_EXECUTE_HANDLER){s={};}return;}
}

void render(uint64_t,const kja_fpmuzzle::Camera& camera){
 if(!sabervfx01::live()||!sabervfx01::trail.on||sabervfx01::trail.gain<=0){clear();return;}
 const auto now=kja::now(),freq=kja::frequency();npcs(now,freq);throws(now,freq,camera);
}
void configure(const wchar_t* ini){
 staff=GetPrivateProfileIntW(L"kja",L"sabervfx_staff",1,ini)!=0;
 npc_trail=GetPrivateProfileIntW(L"kja",L"sabervfx_npc_trail",1,ini)!=0;
 // The existing native observer is mandatory. Disabled damage-floor hooks
 // cannot supply this observation; no independent detour is installed.
 thrown=!kja_throw::original&&GetPrivateProfileIntW(L"kja",L"sabervfx_throw",1,ini)!=0&&kja_saberthrow::installed&&!kja_saberthrow::faulted; // native K2 flight has no analytic stand-in, ribbon, extra audio or hand hiding
 auto read_gain=[&](const wchar_t* key){wchar_t text[48]{};GetPrivateProfileStringW(L"kja",key,L"1",text,48,ini);const double v=wcstod(text,nullptr);return std::isfinite(v)?float(std::clamp(v,0.,2.)):0.f;};
 staff_gain=read_gain(L"sabervfx_staff_gain");npc_gain=read_gain(L"sabervfx_npc_trail_gain");throw_gain=read_gain(L"sabervfx_throw_gain");
 kja_sabervfx_pose::extend=capture;kja_npc_pose::saber_release=release;kja_saberthrow::presentation=observe_launch;clear();
 log("SABERVFX03C config v001 staff=%d/%.2f npc_trail=%d/%.2f throw=%d/%.2f throw_route=configured_by_SABERVFX05 legacy_ribbon_samples=12 legacy_ribbon_ms=80 hand_hide=paired_pass",int(staff),staff_gain,int(npc_trail),npc_gain,int(thrown),throw_gain);
}
}
