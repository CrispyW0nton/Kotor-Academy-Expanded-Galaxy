// Included once at global scope, at the end of the combat translation unit.
#include "protocol/kja_npcmodes_NPCMODES01_v001.h"
#include "kja_npcmodes_game_NPCMODES01_v001.h"
#include "droidgear53_peer_api_v001.h"
#include "forcefix05_contract_v001.h"
#include "jetstate241_owner_v001.h"
extern gentity_t* WP_DropThermal(gentity_t*);
bool KJA_Hk147Owns(const gentity_t*);
bool KJA_Hk147AllowsShot(const gentity_t*);
int KJA_DroidAI53Mode(gentity_t*);
void KJA_DroidAI53Shot(gentity_t*);

bool KJA_SquadPowerRequest(gentity_t* e); // (kja_squad_FOUNDRYAI01_v001.inl): squad-scheduled Power window
int KJA_Grenade13nNpcFuse(int flight_ms);int KJA_Grenade13nNpcHoldMs(); // (kja_items_IT01_v001.cpp): kjk bounce/fuse + wind-up hold
#include "kja_grenade_FOUNDRYAI01_v001.h" // Ballistic lob solver (over cover, predicted landing)
namespace kja_nmja {
using namespace kja_npcmodes;
Mapping mapping;Host input{};Peer output{};bool live=false,launching=false;int retryAt=0;
struct Slot {
 unsigned id=0,epoch=0,token=0,phase=G_IDLE;int projectile=-1,flight_ms=0,hold_since=0; // Retain the accepted arc duration; Wind-up hold start (level.time)
 ModeState mode{};uint64_t tell_at=0,ack_at=0;vec3_t start{},velocity{},landing{};
 int power57_next=0; // Level.time of the next allowed power blast
 unsigned catch_area=0; bool catch_rolled=false, catch_claimed=false;
 int gear_enemy=-1,gear_aim_at=-1,gear_rapid_at=0,gear_rapid_until=0;
 unsigned gear_target=KJA_ITEM_NONE,gear_target_generation=0;
 bool gear_aligned=false,gear_ready=false,gear_controller=false;
};
Slot slots[KJA_NPC_SLOTS];
constexpr int kPower57Ms=6000; // One charged power blast per NPC per 6 s at most
inline kja_vec3 point(const float* p){return {p[0]/metres,p[1]/metres,p[2]/metres};}
void publish_modes(){if(!mapping.data)return;output.qpc=kja_cb::now();output.host_epoch=input.host_epoch;output.area=input.area;
 kja_heat::write_block(mapping.data->peer,output);}
int index(gentity_t* e,kja_npc_attack* info=nullptr){
 kja_npc_attack a{};if(!e||!e->client||e->s.number==0||!KJA_NpcAttackInfo(e,a)||a.slot<0||a.slot>=int(KJA_NPC_SLOTS))return -1;
 const auto& h=input.actors[a.slot];if(!live||h.id!=a.id||h.epoch!=a.owner_epoch)return -1;
 if(info)*info=a;return a.slot;
}
int projectile(const gentity_t* e){if(!e)return -1;for(int i=0;i<int(KJA_NPC_SLOTS);++i)
 if(slots[i].projectile==e->s.number)return i;return -1;}
void cancel(int i){auto& s=slots[i];const int n=s.projectile;s.projectile=-1;
 if(n>0&&n<MAX_GENTITIES&&g_entities[n].inuse)G_FreeEntity(&g_entities[n]);
 s={};output.actors[i]={};}
bool friends(gentity_t* self,const vec3_t at){
 const float radius=input.cfg.blast_cm*.01f*metres;
 if(DistanceSquared(self->currentOrigin,at)<=radius*radius)return false;
 for(int n=0;n<ENTITYNUM_WORLD;++n){auto* e=&g_entities[n];
  if(!e->inuse||!e->client||e->health<=0||e==self||e==self->enemy)continue;
  if(!KJA_CompOpponents(self,e)&&DistanceSquared(e->currentOrigin,at)<=radius*radius)return false;
 }
 return true;
}
// Same hull and gravity as the native thermal. Every segment is traced BEFORE
// commit and again at launch. No wall penetration or untraced lob fallback.
// No straight weapon->eye LOS requirement (a clear ARC is the gate, so the squad lobs over cover / around a
// corner), up to four arc heights, the landing led by the target's velocity (<= 2.5 m), bodies other than the target block
// the arc (MASK_SOLID|CONTENTS_BODY: the target's saber never does), and every rejection is logged with its reason.
int rejectLogAt[KJA_NPC_SLOTS];
int planWhy=0;float planDist=0.f;bool planQuiet=false; // Last plan refusal; quiet while a wind-up hold may absorb it
bool reject(int i,int why,float dist){
 planWhy=why;planDist=dist;if(planQuiet)return false;
 if(i>=0&&i<int(KJA_NPC_SLOTS)&&level.time>=rejectLogAt[i]){rejectLogAt[i]=level.time+1000;
  gi.Printf("NPCMODES01 throw_reject id=%08x why=%s dist=%.1f\n",slots[i].id,kja_fai01_gren::why_name(why),dist);}
 return false;
}
// (kjk: a begun throw is not cancelled). Once the bridge acknowledged the wind-up (throwgren plays), a TRANSIENT
// refusal - an ally in the blast, a blocked arc, self in the blast - holds the throw (no READY, no launch, the NPC stays in its
// wind-up) for up to npc_hold_ms past the tell, re-planning every frame, instead of rejecting it at once. Every plan test still
// passes before any launch; identity / range / start refusals reject as before.
bool hold(int i,Slot& s){
 (void)i;const int ms=KJA_Grenade13nNpcHoldMs();
 const bool transient=planWhy==kja_fai01_gren::W_FRIENDS||planWhy==kja_fai01_gren::W_ARC||planWhy==kja_fai01_gren::W_SELF;
 if(ms>0&&s.ack_at&&transient&&uint64_t(level.time)<=s.ack_at+uint64_t(input.cfg.tell_ms)+uint64_t(ms)){
  if(!s.hold_since){s.hold_since=level.time>0?level.time:1;
   gi.Printf("GRENADE13N npc_hold id=%08x token=%u why=%s max_ms=%d (kjk: a begun throw waits, it is not cancelled)\n",s.id,s.token,kja_fai01_gren::why_name(planWhy),ms);}
  return true;
 }
 if(s.hold_since){gi.Printf("GRENADE13N npc_hold_end id=%08x token=%u result=rejected why=%s held_ms=%d\n",s.id,s.token,kja_fai01_gren::why_name(planWhy),level.time-s.hold_since);s.hold_since=0;}
 return false;
}
bool plan(gentity_t* e,Slot& s){
 unsigned target=0,generation=0;const int i=index(e);
 if(i<0||!e->enemy||!e->enemy->client||!KJA_CompIdentity(e->enemy,target,generation)||target!=input.actors[i].target)return reject(i,kja_fai01_gren::W_IDENTITY,0.f);
 const float dist=Distance(e->currentOrigin,e->enemy->currentOrigin)/metres;
 GrenadeGate gate{bool(input.cfg.grenades),true,true,true,true,live,true,unsigned(dist*100.f),input.cfg.grenade_min_cm,input.cfg.grenade_max_cm,input.cfg.blast_cm,unsigned(dist*100.f),0,0,false};
 if(!grenade_allowed(gate))return reject(i,kja_fai01_gren::W_RANGE,dist);
 CalcEntitySpot(e,SPOT_WEAPON,s.start);
 {trace_t st;vec3_t eye;VectorCopy(e->currentOrigin,eye);eye[2]+=e->client->ps.viewheight;
  gi.trace(&st,eye,nullptr,nullptr,s.start,e->s.number,MASK_SOLID,G2_NOCOLLIDE,0);if(st.startsolid||st.allsolid||st.fraction<1.f)return reject(i,kja_fai01_gren::W_START,dist);}
 const float g=float(g_gravity->value);const vec3_t mn={-4,-4,-4},mx={4,4,4};
 int fl[4];const int nf=kja_fai01_gren::flights(int(input.cfg.grenade_flight_ms),fl);
 bool arc=false;vec3_t end{};
 for(int f=0;f<nf&&!arc;++f){
  const float dt=fl[f]*.001f;float tgt[3]={e->enemy->currentOrigin[0],e->enemy->currentOrigin[1],e->enemy->currentOrigin[2]+4.f},led[3];
  const float vel[3]={e->enemy->client->ps.velocity[0],e->enemy->client->ps.velocity[1],0.f};
  kja_fai01_gren::lead(tgt,vel,dt,2.5f*metres,led);
  {trace_t dn;vec3_t a={led[0],led[1],led[2]+48.f},b={led[0],led[1],led[2]-96.f}; // land on the floor under the led point
   gi.trace(&dn,a,mn,mx,b,e->s.number,MASK_SOLID,G2_NOCOLLIDE,0);if(!dn.startsolid&&dn.fraction<1.f){led[0]=dn.endpos[0];led[1]=dn.endpos[1];led[2]=dn.endpos[2]+4.f;}}
  float v[3];kja_fai01_gren::velocity(s.start,led,dt,g,v);
  vec3_t prev;VectorCopy(s.start,prev);bool ok=true;VectorCopy(led,end);
  for(int k=1;k<=48;++k){const float tt=dt*k/48.f;vec3_t next;
   for(int a=0;a<3;++a)next[a]=s.start[a]+v[a]*tt;next[2]-=.5f*g*tt*tt;
   trace_t tr;gi.trace(&tr,prev,mn,mx,next,e->s.number,MASK_SOLID|CONTENTS_BODY,G2_NOCOLLIDE,0);
   if(tr.startsolid||tr.allsolid){ok=false;break;}
   if(tr.fraction<1.f){
    const bool onTarget=tr.entityNum==e->enemy->s.number&&k>=24;
    const bool onFloor=tr.entityNum==ENTITYNUM_WORLD&&tr.plane.normal[2]>=.7f&&k>=36&&Distance(tr.endpos,led)<=2.5f*metres;
    if(!onTarget&&!onFloor){ok=false;break;}
    VectorCopy(tr.endpos,end);break;
   }
   VectorCopy(next,prev);
  }
  if(ok){arc=true;s.flight_ms=fl[f];for(int a=0;a<3;++a)s.velocity[a]=v[a];}
 }
 if(!arc)return reject(i,kja_fai01_gren::W_ARC,dist);
 VectorCopy(end,s.landing);gate.friends=friends(e,s.landing);gate.self_cm=unsigned(Distance(e->currentOrigin,s.landing)/metres*100.f);
 if(!gate.friends)return reject(i,kja_fai01_gren::W_FRIENDS,dist);
 if(!grenade_allowed(gate))return reject(i,kja_fai01_gren::W_SELF,dist);
 return true;
}
void launch(gentity_t* e,int i){
 auto& s=slots[i];auto& r=output.actors[i];
 if(KJA_JetstateAttackLocked(e))return;
 planQuiet=KJA_Grenade13nNpcHoldMs()>0;const bool planned=plan(e,s);const bool quiet=planQuiet;planQuiet=false;
 if(!planned&&hold(i,s))return; // READY + committed, transient refusal: try again next frame inside the hold window
 if(!planned){if(quiet)reject(i,planWhy,planDist);s.phase=G_REJECTED;r.phase=G_REJECTED;return;}
 if(s.hold_since){gi.Printf("GRENADE13N npc_hold_end id=%08x token=%u result=thrown held_ms=%d\n",s.id,s.token,level.time-s.hold_since);s.hold_since=0;}
 const int charge=e->client->ps.weaponChargeTime;e->client->ps.weaponChargeTime=level.time-1000;
 launching=true;auto* bolt=WP_DropThermal(e);launching=false;e->client->ps.weaponChargeTime=charge;
 if(!bolt){s.phase=G_REJECTED;r.phase=G_REJECTED;return;}
 s.projectile=bolt->s.number;s.phase=G_THROWN;
 s.catch_area=input.area;s.catch_rolled=false;s.catch_claimed=false;
 // IT01 physical projectile; native K2 Event 8 remains the only effect authority.
 bolt->damage=bolt->splashDamage=0;bolt->splashRadius=0;bolt->s.loopSound=0;
 bolt->s.pos.trType=TR_GRAVITY;bolt->s.pos.trTime=level.time;
 VectorCopy(s.start,bolt->s.pos.trBase);VectorCopy(s.start,bolt->currentOrigin);VectorCopy(s.velocity,bolt->s.pos.trDelta);
 const int fuse=KJA_Grenade13nNpcFuse(s.flight_ms); // Lands on the planned arc, then bounces / rests to the kjk fuse (bounce on)
 bolt->count=1;bolt->nextthink=level.time+fuse;gi.linkentity(bolt); // Same duration as the traced arc (GRENADE13N: or the fuse)
 if(fuse!=s.flight_ms)gi.Printf("GRENADE13N npc_launch id=%08x token=%u flight_ms=%d fuse_ms=%d bounce=1 (a body hit sets it off)\n",s.id,s.token,s.flight_ms,fuse);
 r.phase=G_THROWN;r.point=point(s.start);r.endpoint=point(s.landing);r.cue=C_NONE;
 gi.Printf("NPCMODES01 throw id=%08x ep=%u token=%u spell=%u red=0 native=IT01\n",s.id,s.epoch,s.token,input.actors[i].spell);
}
}
#include "enemykit01_ja_v001.inl"
namespace kja_nmja {
bool grenade(gentity_t* e,int i){
 auto& s=slots[i];const auto& a=input.actors[i];auto& r=output.actors[i];
 if(KJA_JetstateAttackLocked(e))return false;
 if(!a.token){if(s.token){if(s.projectile>=0)cancel(i);s.token=0;s.phase=G_IDLE;}return false;}
 if(s.token!=a.token){s.token=a.token;s.phase=G_TELL;s.tell_at=level.time;s.ack_at=0;s.hold_since=0;
  r.token=a.token;r.phase=G_TELL;r.cue_seq=0x80000000u|a.token;r.cue=C_GRENADE;
 }
 if(s.phase==G_THROWN||s.phase==G_DONE||s.phase==G_REJECTED||
    s.phase==kja_forcefix05::grenade_returned||s.phase==kja_forcefix05::grenade_catch_cancelled){dropEnemyKitSeat(i,a.token,kja_enemykit01::grenade);return false;}
 if(enemyKitEnabled()&&!KJA_CaloOwned(e)&&(a.target!=r.target||
    !takeEnemyKitSeat(e,i,a.token,kja_enemykit01::grenade,enemyKitDifficulty()))){
    s.phase=r.phase=G_REJECTED;r.cue=C_NONE;dropEnemyKitSeat(i,a.token,kja_enemykit01::grenade);return false;
 }
 planQuiet=s.ack_at!=0&&KJA_Grenade13nNpcHoldMs()>0;const bool valid=plan(e,s);const bool quiet=planQuiet;planQuiet=false;
 if(!valid&&hold(i,s))return true; // Hold the wind-up while the refusal is transient (no READY / launch meanwhile)
 if(valid&&s.hold_since){gi.Printf("GRENADE13N npc_hold_end id=%08x token=%u result=resumed held_ms=%d\n",s.id,s.token,level.time-s.hold_since);s.hold_since=0;}
 if(!valid){if(quiet)reject(i,planWhy,planDist);s.phase=r.phase=G_REJECTED;r.cue=C_NONE;return false;}
 r.point=point(s.start);r.endpoint=point(s.landing);
 if(a.cue_ack==r.cue_seq&&!s.ack_at)s.ack_at=level.time;
 if(s.phase==G_TELL&&s.ack_at&&uint64_t(level.time)>=s.ack_at+input.cfg.tell_ms){s.phase=r.phase=G_READY;}
 if(s.phase==G_READY&&a.commit==a.token)launch(e,i);
 return s.phase==G_TELL||s.phase==G_READY;
}
}
jetstate241::Retirement KJA_JetstateRetireGrenade(gentity_t* actor,const jetstate241::Cancel& key) {
 using namespace kja_nmja;
 using jetstate241::Retirement;
 kja_npc_attack guard{};
 const int i=index(actor,&guard);
 unsigned id=0,generation=0;
 if(i<0 || key.host!=input.host_epoch || key.area!=input.area ||
    !KJA_CompIdentity(actor,id,generation) || id!=key.actor || generation!=key.generation ||
    guard.owner_epoch!=key.epoch) return Retirement::none;
 auto& s=slots[i]; auto& r=output.actors[i];
 const auto& offer=input.actors[i];
 if(!s.token || s.token!=offer.token || s.id!=key.actor || s.epoch!=key.epoch)
    return Retirement::none;
 if(s.phase==G_THROWN || s.phase==G_DONE || s.phase==kja_forcefix05::grenade_returned ||
    s.phase==kja_forcefix05::grenade_catch_cancelled) return Retirement::released;
 if(s.phase!=G_TELL && s.phase!=G_READY) return Retirement::none;
 s.phase=r.phase=G_REJECTED;
 r.token=s.token;
 r.cue=C_NONE;
 gi.Printf("JETSTATE241 thermal_retired id=%08x gen=%u epoch=%u cue=%u token=%u paid=%d\n",
           key.actor,key.generation,key.epoch,key.flightCue,s.token,int(offer.commit==s.token));
 publish_modes();
 return offer.commit==s.token?Retirement::paidRetired:Retirement::unpaidRetired;
}
#include "kja_ranged_modes_RANGEDAI02_v001.inl"
#include "droidgear53_modes_v001.inl"

void KJA_NpcModesFrame(){
 using namespace kja_nmja;
 if(!mapping.data&&level.time>=retryAt){retryAt=level.time+1000;mapping.open(false);}
 Host next{};live=mapping.data&&kja_heat::read_block(mapping.data->host,next)
  &&fresh(next.qpc,kja_cb::now(),kja_cb::frequency())&&next.host_epoch==KJA_CombatHostEpoch()
  &&next.active&&next.cfg.enabled;
 if(mapping.data&&fresh(next.qpc,kja_cb::now(),kja_cb::frequency())&&next.host_epoch==KJA_CombatHostEpoch())input=next;
 for(int i=0;i<int(KJA_NPC_SLOTS);++i){
  if(!live||slots[i].id!=input.actors[i].id||slots[i].epoch!=input.actors[i].epoch){
   cancel(i);if(live){slots[i].id=input.actors[i].id;slots[i].epoch=input.actors[i].epoch;}
  }
  auto& s=slots[i];auto& r=output.actors[i];r.id=s.id;r.epoch=s.epoch;
  if(s.projectile>0&&g_entities[s.projectile].inuse){
      const auto& missile=g_entities[s.projectile];
      r.point=point(missile.currentOrigin);
      if(s.catch_claimed&&missile.owner&&missile.owner->inuse)
          r.endpoint=point(missile.owner->currentOrigin);
  }
 }
 publish_modes();
}
void KJA_NpcModesCmd(gentity_t* e,usercmd_t* cmd){
 using namespace kja_nmja;
 if(!cmd)return;kja_npc_attack a{};const int i=index(e,&a);if(i<0)return;
 auto& s=slots[i];auto& r=output.actors[i];
 const int droidMode=KJA_DroidAI53Mode(e);
 const bool gearSeat=droidGearSeat53(i);
 const bool gear=droidMode==-1&&gearSeat;
 if(s.gear_controller!=gear){droidGearCancel53(s);s.gear_controller=gear;r.cue=C_NONE;}
 if(input.frozen){
  if(gear||droidMode!=-1){droidGearCancel53(s);r.cue=C_NONE;publish_modes();}
  cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);cmd->forwardmove=cmd->rightmove=cmd->upmove=0;return;
 }
 const bool blocked=KJA_NpcHeld(e)||KJA_NpcFrozen(e)||PM_InKnockDown(&e->client->ps)||!e->enemy||!e->enemy->client;
 if(blocked){
  if(gear||droidMode!=-1)droidGearCancel53(s);
  r.target=KJA_ITEM_NONE;s.mode.pending=s.mode.armed=false;r.cue=C_NONE;if(s.phase==G_TELL||s.phase==G_READY)s.phase=r.phase=G_REJECTED;cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);publish_modes();return;
 }
 unsigned enemy_id=KJA_ITEM_NONE,enemy_generation=0;
 if(!KJA_CompIdentity(e->enemy,enemy_id,enemy_generation)||!KJA_CompOpponents(e,e->enemy)){
  if(gear||droidMode!=-1){droidGearCancel53(s);r.cue=C_NONE;}
  r.target=KJA_ITEM_NONE;cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);publish_modes();return;
 }
 r.target=enemy_id;
 if(KJA_Hk147Owns(e)){
  s.mode={};r.mode=r.charge=0;r.cue=C_NONE;publish_modes();return;
 }
  if(droidMode==-2) { // Enhanced path has no current ranged authorization.
    s.mode.pending=s.mode.armed=false;s.mode.ack_at=0;
    r.cue=C_NONE;
    cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    publish_modes();return;
  }
 if(input.actors[i].token)KJA_CaloModes(e,cmd,true);
 if(droidMode==-1&&grenade(e,i)){cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);cmd->forwardmove=cmd->rightmove=cmd->upmove=0;publish_modes();return;}
 if(KJA_CaloModes(e,cmd,input.actors[i].token!=0)){r.cue=C_NONE;publish_modes();return;}
 if(!KJA_NpcTrooper(e)){publish_modes();return;}
 vec3_t eye;VectorCopy(e->enemy->currentOrigin,eye);eye[2]+=e->enemy->client->ps.viewheight;
 vec3_t start;CalcEntitySpot(e,SPOT_WEAPON,start);trace_t tr;
 gi.trace(&tr,start,nullptr,nullptr,eye,e->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
 const bool los=!tr.startsolid&&!tr.allsolid&&(tr.fraction>=1.f||tr.entityNum==e->enemy->s.number);
 const auto& w=a.right.weapon_class==KJA_W_NONE?a.left:a.right;
 unsigned target=enemy_id;
 kja_npc_grant g{};memcpy(g.reserved,a.ranged_policy,sizeof(g.reserved));
 Input in{};in.now=uint64_t(level.time);in.target=target;in.mask=kja_enemy02::mode_mask(g);in.weapon=w.weapon_class;
 in.distance_cm=unsigned(Distance(e->currentOrigin,e->enemy->currentOrigin)/metres*100.f);in.los=los;
 // The player's power blast at a sensible rate - target holding still (cover) or at mid range
 // (2 x rapid_min_cm.. sniper_min_cm), at most once per kPower57Ms; the FOUNDRYAI01 squad window is kept as it was.
 {const bool squad57=KJA_SquadPowerRequest(e);
  const bool still57=VectorLength(e->enemy->client->ps.velocity)/metres*100.f<=input.cfg.stationary_cmps;
  const bool mid57=in.distance_cm>=2u*unsigned(input.cfg.rapid_min_cm)&&in.distance_cm<unsigned(input.cfg.sniper_min_cm);
  in.stationary=squad57||(level.time>=s.power57_next&&(still57||mid57));}
 in.trigger=(cmd->buttons&(BUTTON_ATTACK|BUTTON_ALT_ATTACK))!=0;
 Config cfg=gearSeat?droidGearConfig53(input.cfg):input.cfg;
  if(droidMode>=0) {
    if(gearSeat&&droidMode>=Sniper) {
      // The enhanced strong decision already owns the planted window. Keep the
      // request live through native cadence. Power waits for the native cue.
      in.trigger=true;
      if(droidMode==Power)cfg.stationary_ms=0;
    }
    in.mask&=droidMode ? (1u<<droidMode) : 0u;
    if(droidMode==Power)in.stationary=true;
    if(droidMode>=Sniper&&select(cfg,in.mask,in.weapon,in.distance_cm,in.los,in.stationary)!=droidMode) {
      s.mode.pending=s.mode.armed=false;s.mode.ack_at=0;
      r.cue=C_NONE;
      cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
      publish_modes();return;
    }
  }
 if(gear){
  in.blocked=!droidGearIntent53(s,e);
  if(in.blocked||!in.los)droidGearCancel53(s);
  if(s.mode.pending&&in.now>s.mode.tell_at+std::max(cfg.tell_ms,cfg.power_step_ms*cfg.power_levels)+750){
   droidGearCancel53(s);s.mode.next=in.now+500;
  }
 }
 in.cue_ack=s.mode.pending&&input.actors[i].cue_ack==s.mode.cue_seq;
 const auto d=s.mode.update(cfg,in);r.mode=s.mode.mode;r.charge=s.mode.charge;
 r.point=point(start);r.endpoint=point(eye);
 if(d.telling){r.cue_seq=s.mode.cue_seq;r.cue=s.mode.mode==Power?C_POWER:C_SNIPER;
  cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
 }else if(d.venting){r.cue_seq=0x40000000u|s.mode.gun.vents;r.cue=C_VENT;
  cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
 }else r.cue=C_NONE;
 cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
 if(d.fire&&(!gear||s.gear_ready))cmd->buttons|=BUTTON_ATTACK;
 else if(gear&&d.fire)s.mode.armed=false;
 publish_modes();
}
bool KJA_HunterAimFlight(const gentity_t*);
bool KJA_BobaFlightFiring(const gentity_t*);
bool KJA_NpcModeAllow(gentity_t* e){using namespace kja_nmja;const int i=index(e);
 if(!KJA_NpcTrooper(e)||KJA_CompAlly(e))return true;
 if(input.frozen&&input.active)return false;
 if(input.active&&input.cfg.enabled&&(!live||i<0))return false;
 if(KJA_Hk147Owns(e))return KJA_Hk147AllowsShot(e)&&rangedSeed(e,false).valid;
 if(KJA_CaloOwned(e)||KJA_BobaFlightFiring(e)||KJA_HunterAimFlight(e))return KJA_CaloShotAllowed(e);
 return i<0||(slots[i].mode.armed&&slots[i].mode.ready());}
unsigned KJA_NpcModeFamily(gentity_t* e,unsigned fallback){using namespace kja_nmja;const int i=index(e);return i<0||KJA_CaloOwned(e)||KJA_Hk147Owns(e)?fallback:slots[i].mode.mode;}
unsigned KJA_NpcModeCharge(gentity_t* e){using namespace kja_nmja;const int i=index(e);return i<0||KJA_CaloOwned(e)||KJA_Hk147Owns(e)?0:slots[i].mode.charge;}
bool KJA_RangedAI01GrenadePreparing(gentity_t* e){
    using namespace kja_nmja;
    const int i=index(e);if(i<0)return false;
    const auto& h=input.actors[i];const auto& s=slots[i];
    return h.token&&(h.token!=s.token||s.phase==G_TELL||s.phase==G_READY);
}
void KJA_RangedAI01Shot(gentity_t*);
void KJA_NpcModeShot(gentity_t* e){
 if(KJA_Hk147Owns(e))return;
 KJA_RangedAI01Shot(e);
 if(KJA_BobaFlightFiring(e)){KJA_CaloShot(e);return;}
 using namespace kja_nmja;const int i=index(e);if(i<0)return;
 if(KJA_CaloOwned(e)||KJA_HunterAimFlight(e)||KJA_BobaFlightFiring(e)){KJA_CaloShot(e);return;}
 const int droidMode=KJA_DroidAI53Mode(e);
 auto& s=slots[i];
 const bool fired=s.mode.armed&&s.mode.ready();
 if(droidMode==-1&&droidGearSeat53(i))droidGearShot53(s,e,droidGearConfig53(input.cfg));
 else{const bool power57=fired&&s.mode.mode==Power;s.mode.shot(input.cfg,uint64_t(level.time));
  if(power57)s.power57_next=level.time+kPower57Ms;}
 output.actors[i].cue=C_NONE;
 if(fired)KJA_DroidAI53Shot(e);
 publish_modes();}
bool KJA_NpcGrenadeOwns(gentity_t* e){return kja_nmja::launching||kja_nmja::projectile(e)>=0;}
bool KJA_NpcGrenadeDetonate(gentity_t* e){using namespace kja_nmja;const int i=projectile(e);if(i<0)return false;
 auto& s=slots[i];auto& r=output.actors[i];s.projectile=-1;s.phase=r.phase=G_DONE;r.point=point(e->currentOrigin);r.cue=C_NONE;
 publish_modes();G_FreeEntity(e);return true;}
void KJA_NpcGrenadeFree(gentity_t* e){using namespace kja_nmja;const int i=projectile(e);if(i<0)return;
 auto& s=slots[i];auto& r=output.actors[i];s.projectile=-1;s.phase=r.phase=e->freeAfterEvent?G_DONE:G_REJECTED;
 r.point=point(e->currentOrigin);r.cue=C_NONE;publish_modes();}

int KJA_NpcModeCadenceMs(gentity_t* e){using namespace kja_nmja;const int i=index(e);
 if(i<0||KJA_CompAlly(e)||KJA_HunterAimFlight(e)||KJA_Hk147Owns(e))return 0;
 return int(cadence(input.cfg,shot_family(slots[i].mode.mode,slots[i].mode.charge)));
}

#include "forcefix05_grenade_ja_v001.inl"
