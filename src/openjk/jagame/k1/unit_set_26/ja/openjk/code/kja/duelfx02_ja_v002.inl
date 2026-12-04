// DUELFX02 JA half, DUEL13M admission v002 (supersedes duelfx02_ja_v001.inl; same exports plus KJA_DuelFxLiveContactSrc).
// Included at end of combat implementation, beside its current identities. Cfg.admit==0 (kja_bridge.ini
// duelfx13m_admit=0) restores the 13l admission, lock and log lines exactly.
#pragma include_alias("kja_duelfx_policy_DUELFX01_v002.h", "protocol/kja_duelfx_policy_DUELFX01_v002.h") // DUEL13J layered dependency
#pragma include_alias("kja_duelfx02_protocol_v002.h", "protocol/kja_duelfx02_protocol_v002.h") // DUEL13M: one layered protocol authority
#include "protocol/kja_duelfx02_mapping_v002.h"
#include "protocol/kja_duelnpc13p_v001.h" // DUELNPC13P
extern bool KJA_DuelFxPoseIdentity(uint32_t&,uint32_t&);
extern qboolean PM_LockedAnim(int);
extern qboolean PM_SaberLockBreakAnim(int);
extern qboolean PM_SuperBreakLoseAnim(int);
extern qboolean PM_SuperBreakWinAnim(int);
extern qboolean PM_RollingAnim(int);
float KJA_MdMobilityScale(gentity_t* ent);  // MDFEATURES dash 2.20 / sprint 1.45, player only
float KJA_PlayerSpeedScale(gentity_t* ent); // SPEED01 K2 Force Speed scale x MDFEATURES, player only
bool KJA_Cr02Body(int slot); // DUEL13N: CREATURE02 Souls body (a creature) for an ENEMY01 slot
namespace duelfx02_ja {
using namespace kja_duelfx02;
Mapping mapping;Cfg cfg{};Status status{};kja_duelfx::Ledger ledger;kja_duelfx::Contact reserved{};
uint64_t bridge_session=0;uint32_t serial=0;bool pending=false,committed=false;uint64_t pending_ms=0;
cvar_t* enabled=nullptr; cvar_t* contact_mode=nullptr; cvar_t* duelhand=nullptr; // DUELHAND355: kja_duelhand355
unsigned source=0; // DUEL13M: S1..S4 of the current contact call
uint32_t npc13p_admitted=0,npc13p_refused=0,npc13p_finished=0;
void npc13p_status(){char s[160];Com_sprintf(s,sizeof(s),"on=%u active=%u max=1 admitted=%u refused=%u finished=%u",cfg.npc_pairs,
 unsigned(pending&&kja_duelnpc13p::npc(status.request,host.player_id)),npc13p_admitted,npc13p_refused,npc13p_finished);gi.cvar_set("kja_duelnpc13p_status",s);}
bool npc13p_pair(gentity_t* a,gentity_t* b){return a&&b&&a->s.number!=0&&b->s.number!=0;}
// Range + both sides in the player's view cone + unobstructed sight. Two native draws are still required by the receiver.
bool npc13p_view(gentity_t* a,gentity_t* b){
 if(!a||!b||!a->inuse||!b->inuse||!a->client||!b->client)return false;
 auto* pl=&g_entities[0];if(!pl->inuse||!pl->client)return false;
 static cvar_t* range=nullptr;if(!range)range=gi.cvar("kja_duelnpc13p_range_m","12",CVAR_ARCHIVE);
 const float m=range?std::fmin(20.f,std::fmax(1.f,range->value)):12.f;
 if(!kja_duelnpc13p::range_ok(DistanceSquared(pl->currentOrigin,a->currentOrigin),DistanceSquared(pl->currentOrigin,b->currentOrigin),metres,m))return false;
 for(auto* e:{a,b}){if(!InFOV(pl,e,100,160))return false;vec3_t eye,at;VectorCopy(pl->currentOrigin,eye);eye[2]+=pl->client->ps.viewheight;
  VectorCopy(e->currentOrigin,at);at[2]+=e->client->ps.viewheight*.5f;trace_t tr{};
  gi.trace(&tr,eye,nullptr,nullptr,at,pl->s.number,MASK_SOLID,G2_NOCOLLIDE,0);if(tr.allsolid||tr.startsolid||tr.fraction<1.f)return false;}
 return true;
}
// DUEL13M: v002 admission needs the pair lock (it is what makes both fighters still and facing).
bool admit2(){return cfg.admit!=0&&cfg.pair_lock!=0;}
// DUEL13N (build 13n): JA cvars (kja.cfg), default on; 0 restores the 13m behaviour of that term exactly.
//  kja_duel13n_camera   : an exchange never writes the player's view angles, view command or position (the JA view IS the camera
//                         K2 shows, third and first person); only K2's displayed body turns (bridge transform). The opponent takes
//                         the whole slot-in correction, toward the inner band window instead of the midpoint.
//  kja_duel13n_input    : the opponent NPC's AI command bytes never release an exchange (JA ignores an NPC's usercmd weapon,
//                         g_active.cpp `pm.cmd.weapon = ent->client->ps.weapon`; a K2-granted Force start still releases through
//                         KJA_NpcForceStarted -> KJA_DuelFxCancel); the player's LMB/RMB are consumed; the player's Force keys, a
//                         weapon switch or a generic command still release.
//  kja_duel13n_replay_ms: an LMB consumed during the exchange is pressed once right after it (dropped when older than
//                         duration + this window; 0 = off).
//  kja_duel13n_creature : creatures and droids never enter a pair (named body_scope refusal before identity).
//  kja_duel13n_slot     : a blocked slot-in path falls back to no move when the pair already fits the band where it stands.
cvar_t* n13c[5]{};
int n13v(unsigned i){static const char* const name[5]={"kja_duel13n_camera","kja_duel13n_input","kja_duel13n_creature","kja_duel13n_slot","kja_duel13n_replay_ms"};
 static const char* const def[5]={"1","1","1","1","350"};if(i>4)return 0;if(!n13c[i])n13c[i]=gi.cvar(name[i],def[i],CVAR_ARCHIVE);return n13c[i]?n13c[i]->integer:0;}
bool n13_camera(){return n13v(0)!=0;}bool n13_input(){return n13v(1)!=0;}bool n13_creature(){return n13v(2)!=0;}bool n13_slot(){return n13v(3)!=0;}
bool n13_logged=false,n13_click=false,n13_neutral=false,n13_fallback=false;int n13_click_time=0;float n13_npc_move=0;
uint32_t n13_input_event=0;unsigned n13_input_seen=0;
// DUEL13N2 (build 13n; director Nov 14 ~20:00: "make sure duels always play to the end and don't get cancelled"). JA cvars
// (kja.cfg), default on; 0 restores the 13n behaviour of that term exactly.
//  kja_duel13n2_hold   : nobody else interrupts an exchange. A third-party NPC whose enemy is a fighter keeps its attack buttons
//                        up until the release (its AI presses again right after). A K2 verdict that hits a fighter and would
//                        have interrupted (a foreign or second hit) is held whole and presented right after the release (K2
//                        already rolled it and applied its damage; nothing is dropped). Pain on a fighter no longer breaks the
//                        pair (hard safety still does). A killing hit ends it (fighter_died). A slot path blocked mid-blend
//                        stops at the last validated point instead of ending the exchange.
//  kja_duel13n2_buffer : the player's Force buttons, weapon switch and generic command are taken off the command during an
//                        exchange; the newest one is pressed on the first command after the release (dropped when older than
//                        duration + kja_duel13n_replay_ms). The newer of it and a consumed LMB wins. The bridge holds a K2
//                        F-cast press the same way (duel13n2_buffer).
//  kja_duel13n2_force  : an NPC fighter, or a third party whose enemy is a fighter, gets no Force use and sends no K2 cast request
//                        until the release (KJA_ForceAllowed false; the AI's own timers retry), so a K2-granted start waits.
//  kja_duel13n2_pause  : while the bridge holds an exchange through a short K2 pause/menu (Cfg.receiver_state bit 0) the JA lock
//                        survives a combat-inactive JA frame and the exchange clocks shift by the paused time (Cfg.reserved13m,
//                        total ms for the current event).
//  kja_duel13n2_reasons: every remaining early end names its own reason (fighter_died, area_change, actor_invalid.*,
//                        fighter_unsafe.*, displaced, k2_scope_off, ja_combat_inactive, npc_force_start_unheld).
cvar_t* n13b_c[5]{};
int n13b(unsigned i){static const char* const name[5]={"kja_duel13n2_hold","kja_duel13n2_buffer","kja_duel13n2_force","kja_duel13n2_pause","kja_duel13n2_reasons"};
 if(i>4)return 0;if(!n13b_c[i])n13b_c[i]=gi.cvar(name[i],"1",CVAR_ARCHIVE);return n13b_c[i]?n13b_c[i]->integer:0;}
bool n13b_hold(){return n13b(0)!=0;}bool n13b_buffer(){return n13b(1)!=0;}bool n13b_force(){return n13b(2)!=0;}
bool n13b_pause(){return n13b(3)!=0;}bool n13b_reasons(){return n13b(4)!=0;}
bool n13b_logged=false;uint32_t n13b_shift=0,n13b_event=0;unsigned n13b_seen=0;
struct N13bAction {bool live=false;unsigned terms=0;int buttons=0,weapon=0,generic=0,time=0;uint32_t event=0;} n13b_act{};
struct N13bOnce {int ent=-1;unsigned term=0;uint32_t event=0;} n13b_once[16]{};unsigned n13b_once_next=0;
bool n13b_first(int ent,unsigned term){for(auto& x:n13b_once)if(x.ent==ent&&x.term==term&&x.event==status.request.event)return false;
 n13b_once[n13b_once_next++%16]={ent,term,status.request.event};return true;}
// The bridge holds this exchange through a short K2 pause/menu (it keeps Cfg.on and pushes the deadline).
bool n13b_pause_ok(const Cfg& c){return n13b_pause()&&pending&&(c.receiver_state&1u)&&c.ack_event==status.request.event&&c.ack_session==status.session;}
const char* n13b_cfg_why(bool got,bool fresh_cfg,const Cfg& n){
 if(!got||!fresh_cfg)return "config_stale";if(n.host!=host.host_epoch||n.area!=host.area_id)return "area_change";
 if(!active)return playerDead?"fighter_died":"ja_combat_inactive";if(!enabled||!enabled->integer)return "off";return "k2_scope_off";}
// DUEL13N2: the player's explicit actions during an exchange are buffered (newest one only), never a release.
unsigned n13b_store(gentity_t* e,usercmd_t* cmd,unsigned force,bool weapon,bool generic){
 N13bAction a{};a.live=true;a.time=level.time;a.event=status.request.event;unsigned terms=0;
 if(cmd->buttons&force){terms|=16;a.buttons=int(cmd->buttons&force);cmd->buttons&=~int(force);}
 if(weapon){terms|=32;a.weapon=cmd->weapon;cmd->weapon=static_cast<decltype(cmd->weapon)>(e->client->ps.weapon);}
 if(generic){terms|=64;a.generic=cmd->generic_cmd;cmd->generic_cmd=0;}
 if(cmd->buttons&BUTTON_ATTACK){n13_click=true;n13_click_time=level.time;terms|=128;}
 if(cmd->buttons&BUTTON_ALT_ATTACK)terms|=256;
 cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
 a.terms=terms&112u;n13b_act=a;
 if(cfg.trace&&(n13b_event!=a.event||(n13b_seen&a.terms)!=a.terms)){if(n13b_event!=a.event){n13b_event=a.event;n13b_seen=0;}n13b_seen|=a.terms;
  gi.Printf("DUEL13N2 buffer event=%u terms=%s%s%s buttons=0x%x weapon=%d generic=%d verdict=buffered_newest\n",a.event,
   (terms&16)?"player_force,":"",(terms&32)?"player_weapon_switch,":"",(terms&64)?"player_generic,":"",unsigned(a.buttons),a.weapon,a.generic);}
 return terms;
}
bool n13b_replay(gentity_t* e,usercmd_t* cmd);void n13b_apply_shift(uint64_t freq);const char* n13b_lock_why(gentity_t* e,bool id_ok,const char* hard,bool moved);
// DUELTRIG13K: exact unordered JA entity pair, reason changes only. No frame spam.
struct Refusal {int lo=-1,hi=-1;const char* why=nullptr;} refusals[Actors]{};unsigned refusal_next=0;
struct Diag {float dist=0,lo=0,hi=0,dz=0,spd[2]{},turn[2]{};int pain[2]{};} diag{};
void note(gentity_t* a,gentity_t* b,const char* why,const char* verdict){
 if(!cfg.trace)return;const int ai=a?a->s.number:-1,bi=b?b->s.number:-1,lo=std::min(ai,bi),hi=std::max(ai,bi);
 Refusal* r=nullptr;for(auto& x:refusals)if(x.lo==lo&&x.hi==hi){r=&x;break;}
 if(!r)r=&refusals[refusal_next++%Actors];
 if(r->lo==lo&&r->hi==hi&&r->why&& !std::strcmp(r->why,why))return;
 *r={lo,hi,why};
 if(npc13p_pair(a,b)){uint32_t ai2=0,ag=0,bi2=0,bg=0;KJA_CompIdentity(a,ai2,ag);KJA_CompIdentity(b,bi2,bg);
  gi.Printf("DUELNPC13P %s side=ja pair=%08x:%08x pair_ja=%d:%d event=%u damage=0 reason=%s active=%u max=1 damage_authority=k2\n",
   !std::strcmp(verdict,"refuse")?"refuse":"candidate",ai2,bi2,ai,bi,status.request.event,why,unsigned(pending));}
 if(!admit2()){gi.Printf("DUELTRIG13K gate pair_ja=%d:%d reason=%s frame=%d keep_ja=1\n",lo,hi,why,level.framenum);return;}
 gi.Printf("DUEL13M admit pair_ja=%d:%d src=%s verdict=%s reason=%s dist=%.1f band=%.0f..%.0f dz=%.1f spd=%.0f/%.0f turn=%.0f/%.0f pain_ms=%d/%d frame=%d\n",
  ai,bi,source_name(source),verdict,why,diag.dist,diag.lo,diag.hi,diag.dz,diag.spd[0],diag.spd[1],diag.turn[0],diag.turn[1],diag.pain[0],diag.pain[1],level.framenum);
}
void refuse(gentity_t* a,gentity_t* b,const char* why){if(admit2())++status.counters.refused[reason_id(why)];
 if(npc13p_pair(a,b)){++npc13p_refused;npc13p_status();}note(a,b,why,"refuse");}
bool broad(){return contact_mode&&contact_mode->integer!=0;}
float body_yaw(gentity_t* e){return e->client->ps.legsYaw*float(3.141592653589793/180.0);} // the body yaw K2 displays (kja_game.cpp / kja_npc status)
float hspeed(gentity_t* e){const auto& v=e->client->ps.velocity;return std::sqrt(v[0]*v[0]+v[1]*v[1]);}
void diagnose(gentity_t* a,gentity_t* b){diag={};if(!a||!b||!a->client||!b->client)return;
 diag.dist=std::sqrt(DistanceSquared(a->currentOrigin,b->currentOrigin));diag.dz=a->currentOrigin[2]-b->currentOrigin[2];
 diag.spd[0]=hspeed(a);diag.spd[1]=hspeed(b);diag.pain[0]=level.time-a->painDebounceTime;diag.pain[1]=level.time-b->painDebounceTime;
 const float line=std::atan2(b->currentOrigin[1]-a->currentOrigin[1],b->currentOrigin[0]-a->currentOrigin[0]);
 diag.turn[0]=std::abs(wrap_pi(line-body_yaw(a)))*180.f/Pi;diag.turn[1]=std::abs(wrap_pi(line+Pi-body_yaw(b)))*180.f/Pi;
}

PairPain pair_pain{};bool pain_logged[2]{};
// DUELFX13L: contact reservation owns motion immediately; no added handshake/wait.
// DUEL13M: each side blends origin->target (slot-in) and yaw0->yaw1 (bounded turn) over cfg.in_ms from motion_qpc.
struct MotionSide {gentity_t* ent=nullptr;Key key{};float origin[3]{},yaw=0;float target[3]{},applied[3]{};float yaw0=0;bool moves=false;} motion[2];
bool motion_live=false;uint64_t motion_qpc=0;
void release(const char*);
bool motion_side(gentity_t* e){return motion_live&&pending&&status.lock_event==status.request.event&&(motion[0].ent==e||motion[1].ent==e);}
void face_stop(gentity_t* e,float yaw){
 VectorClear(e->client->ps.velocity);
 if(e->s.number==0&&n13_camera())return; // DUEL13N: the player's view is the camera; K2's displayed body turns (bridge transform)
 vec3_t angles;VectorCopy(e->client->ps.viewangles,angles);angles[YAW]=yaw;
 SetClientViewAngle(e,angles);VectorCopy(angles,e->currentAngles);
 if(e->NPC)e->NPC->desiredYaw=yaw;
}
double blend_t(uint64_t now){if(!cfg.in_ms||!admit2())return 1.0;const auto f=kja_cb::frequency();
 return now<motion_qpc||!f?0.0:double(now-motion_qpc)*1000.0/double(f)/double(cfg.in_ms);}
float side_yaw(const MotionSide& m,uint64_t now){if(!admit2())return m.yaw;
 const float r=turn_yaw(m.yaw0*float(3.141592653589793/180.0),m.yaw*float(3.141592653589793/180.0),blend_t(now));return r*float(180.0/3.141592653589793);}
// One blend step: slot position (traced from the last applied point with the actor's own hull) and turned yaw.
bool step(MotionSide& m,uint64_t now){
 gentity_t* e=m.ent;if(!e||!e->client)return false;
 if(m.moves){const float s=float(smooth01(blend_t(now)));vec3_t pos;for(int i=0;i<3;++i)pos[i]=m.origin[i]+(m.target[i]-m.origin[i])*s;
  if(DistanceSquared(pos,m.applied)>.0001f){trace_t tr{};
   gi.trace(&tr,m.applied,e->mins,e->maxs,pos,e->s.number,e->clipmask?e->clipmask:MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
   if(tr.allsolid||tr.startsolid||tr.fraction<1.f)return false;
   G_SetOrigin(e,pos);VectorCopy(pos,e->client->ps.origin);gi.linkentity(e);VectorCopy(pos,m.applied);}}
 face_stop(e,side_yaw(m,now));return true;
}
// DUEL13M slot validation: the whole path with the actor's hull, then a ground probe under the target.
bool slot_clear(gentity_t* e,const float* target){
 if(DistanceSquared(target,e->currentOrigin)<.0625f)return true;
 trace_t tr{};const int mask=e->clipmask?e->clipmask:MASK_PLAYERSOLID;
 gi.trace(&tr,e->currentOrigin,e->mins,e->maxs,target,e->s.number,mask,G2_NOCOLLIDE,0);
 if(tr.allsolid||tr.startsolid||tr.fraction<1.f)return false;
 vec3_t down;VectorCopy(target,down);down[2]-=24.f;trace_t g{};
 gi.trace(&g,target,e->mins,e->maxs,down,e->s.number,mask,G2_NOCOLLIDE,0);
 return !g.allsolid&&!g.startsolid&&g.fraction<1.f&&g.plane.normal[2]>=float(MIN_WALK_NORMAL);
}
// DUEL13N camera-neutral slot-in: with the player in the pair the player never moves (the chase camera follows the player's
// origin); the opponent moves along the horizontal pair line by the whole correction, toward the inner band window
// [lo+m, hi-m] (m = a quarter of the band; inside it nothing moves), capped at 2 x duelfx13m_slot_max_units (the old two-side
// total). Only band/slot outcomes are re-planned (no reason, distance_low, distance_high); identity, height, turn refusals stand.
void n13_reslot(Plan& p,gentity_t* a,gentity_t* b){
 n13_neutral=false;n13_npc_move=0;
 if(!n13_camera()||!cfg.slot||(a->s.number!=0&&b->s.number!=0))return;
 if(p.why&&std::strcmp(p.why,"distance_low")&&std::strcmp(p.why,"distance_high"))return;
 if(!std::isfinite(body_yaw(a))||!std::isfinite(body_yaw(b))||!(p.hi>p.lo))return;
 const float* oa=a->currentOrigin;const float* ob=b->currentOrigin;
 const float dx=ob[0]-oa[0],dy=ob[1]-oa[1],h=std::sqrt(dx*dx+dy*dy);if(!(h>1))return;
 const float m=.25f*(p.hi-p.lo),want=std::fmin(std::fmax(p.dist,p.lo+m),p.hi-m);
 const float wh=want*want>p.dz*p.dz?std::sqrt(want*want-p.dz*p.dz):0.f;
 float t=h-wh;const float cap=2.f*float(cfg.slot_max_units);if(t>cap)t=cap;if(t<-cap)t=-cap;if(std::abs(t)<.25f)t=0;
 for(int i=0;i<3;++i){p.target[0][i]=oa[i];p.target[1][i]=ob[i];}
 const float ux=dx/h,uy=dy/h,line=std::atan2(dy,dx);
 if(a->s.number==0){p.target[1][0]=ob[0]-ux*t;p.target[1][1]=ob[1]-uy*t;}else {p.target[0][0]=oa[0]+ux*t;p.target[0][1]=oa[1]+uy*t;}
 p.yaw1[0]=line;p.yaw1[1]=wrap_pi(line+Pi);p.move=t;const float nh=h-t;p.after=std::sqrt(nh*nh+p.dz*p.dz);
 p.why=p.after<p.lo?"distance_low":p.after>p.hi?"distance_high":nullptr;n13_neutral=true;n13_npc_move=t;
}
// DUEL13N: the slot path is blocked, but the pair already fits the band where it stands: play it there (no move to validate).
bool n13_fallback_fit(Plan& p,gentity_t* a,gentity_t* b){
 n13_fallback=false;if(!n13_slot()||p.why||!(p.dist>=p.lo&&p.dist<=p.hi)||std::abs(p.dz)>18)return false;
 for(int i=0;i<3;++i){p.target[0][i]=a->currentOrigin[i];p.target[1][i]=b->currentOrigin[i];}
 p.move=0;p.after=p.dist;n13_npc_move=0;n13_fallback=true;return true;
}
// DUEL13N: creatures and droids never enter a duel pair (humanoid saber/melee wielders only). Terms from the existing K2 grant
// and JA body: CREATURE02 Souls body, transform-only grant (no biped pose map), ENEMYAI05 beast or machine brain, non-standard
// humanoid JA body. Logged once per pair and term.
const char* n13_creature_one(gentity_t* e){
 if(!e||e->s.number==0||!e->client)return nullptr;
 kja_npc_attack n{};
 if(KJA_NpcAttackInfo(e,n)){
  if(n.slot>=0&&KJA_Cr02Body(n.slot))return "creature_body";
  if(n.flags&KJA_NPC_G_TRANSFORM_ONLY)return "transform_only";
  const uint32_t w=n.ranged_policy[0];
  if((w&0xffff0000u)==kja_eai05::GrantTag){const unsigned br=w&15u;if(kja_eai05::beast_brain(br))return "beast_brain";if(kja_eai05::machine_brain(br))return "machine_brain";}
 }
 if(!G_StandardHumanoid(e))return "not_humanoid";
 return nullptr;
}
struct N13Pair {int lo=-1,hi=-1;const char* term=nullptr;} n13_creature_last{};
const char* n13_creature_term(gentity_t* a,gentity_t* b){
 if(!n13_creature())return nullptr;const char* t=n13_creature_one(a);if(!t)t=n13_creature_one(b);if(!t)return nullptr;
 const int lo=std::min(a->s.number,b->s.number),hi=std::max(a->s.number,b->s.number);
 if(cfg.trace&&!(n13_creature_last.lo==lo&&n13_creature_last.hi==hi&&n13_creature_last.term==t))
  gi.Printf("DUEL13N creature_refused pair_ja=%d:%d term=%s reason=body_scope\n",lo,hi,t);
 n13_creature_last={lo,hi,t};return t;
}
// DUEL13N input during an exchange: a release reason for an explicit owner action, else null (player clicks consumed).
const char* n13_action(gentity_t* e,usercmd_t* cmd){
 const unsigned force=BUTTON_USE_FORCE|BUTTON_FORCEGRIP|BUTTON_FORCE_LIGHTNING|BUTTON_FORCE_DRAIN,other=BUTTON_ALT_ATTACK|force;
 const bool weapon=cmd->weapon!=e->client->ps.weapon,generic=cmd->generic_cmd!=0,buttons=(cmd->buttons&other)!=0;
 if(!n13_input())return generic||buttons||weapon?"owner_different_action":nullptr; // the 13m rule
 const bool player=e->s.number==0;unsigned terms=0;const char* why=nullptr;
 if(!player)terms=(weapon?1u:0u)|((cmd->buttons&BUTTON_ALT_ATTACK)?2u:0u)|((cmd->buttons&force)?4u:0u)|(generic?8u:0u); // AI bytes: observed only
 else if(n13b_buffer()&&((cmd->buttons&force)||weapon||generic))terms=n13b_store(e,cmd,force,weapon,generic); // DUEL13N2: buffered, never a release
 else if(cmd->buttons&force){why="owner_different_action";terms=16;}
 else if(weapon){why="owner_different_action";terms=32;}
 else if(generic){why="owner_different_action";terms=64;}
 else if(cmd->buttons&(BUTTON_ATTACK|BUTTON_ALT_ATTACK)){terms=((cmd->buttons&BUTTON_ATTACK)?128u:0u)|((cmd->buttons&BUTTON_ALT_ATTACK)?256u:0u);
  if(cmd->buttons&BUTTON_ATTACK){n13_click=true;n13_click_time=level.time;}cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);}
 if(why)n13_click=false;
 if(terms&&cfg.trace&&(n13_input_event!=status.request.event||(n13_input_seen&terms)!=terms)){
  if(n13_input_event!=status.request.event){n13_input_event=status.request.event;n13_input_seen=0;}n13_input_seen|=terms;
  gi.Printf("DUEL13N input event=%u actor=%s terms=%s%s%s%s%s%s%s%s%s verdict=%s\n",status.request.event,player?"player":"npc",
   (terms&1)?"npc_weapon_byte,":"",(terms&2)?"npc_alt,":"",(terms&4)?"npc_force_button,":"",(terms&8)?"npc_generic,":"",
   (terms&16)?"player_force,":"",(terms&32)?"player_weapon_switch,":"",(terms&64)?"player_generic,":"",(terms&128)?"player_lmb,":"",
   (terms&256)?"player_rmb,":"",why?"release":player?"kept_consumed":"kept_ignored");}
 return why;
}
// DUEL13N: the LMB consumed during an exchange becomes one attack press on the player's first command after it.
void n13_replay(gentity_t* e,usercmd_t* cmd){
 if(n13b_buffer()&&n13b_replay(e,cmd))return; // DUEL13N2: the newest buffered action (it beats an older click)
 if(!n13_click||e!=&g_entities[0]||motion_live)return;n13_click=false;
 const int win=n13v(4),age=level.time-n13_click_time;
 if(win<=0||!e->client||e->health<=0||age<0||age>int(cfg.duration)+win)return;
 cmd->buttons|=BUTTON_ATTACK;
 if(cfg.trace)gi.Printf("DUEL13N input event=%u replay=lmb click_age_ms=%d window_ms=%d\n",serial,age,win);
}
uint64_t rng=0;
uint32_t random32(){if(!rng)rng=kja_cb::now()^(uint64_t(GetCurrentProcessId())<<32)^0xD0E1F002A31C59B7ull;
 rng^=rng>>12;rng^=rng<<25;rng^=rng>>27;return uint32_t((rng*2685821657736338717ull)>>32);}
unsigned sample(){uint32_t r;do{r=random32();}while(r>=4294967200u);return r%100u;}
struct Swing {gentity_t* ent=nullptr;uint32_t token=1;int anim=-1,timer=0;bool attacking=false;} swings[Actors];
uint32_t swing(gentity_t* e,unsigned slot){auto& t=swings[slot];auto& ps=e->client->ps;const bool a=PM_SaberInAttack(ps.saberMove)!=0;
 if(t.ent!=e){t={};t.ent=e;}
 if(a&&(!t.attacking||t.anim!=ps.torsoAnim||ps.torsoAnimTimer>t.timer)){if(!++t.token)++t.token;}
 t.attacking=a;t.anim=ps.torsoAnim;t.timer=ps.torsoAnimTimer;return t.token;
}
// DUEL13M: painDebounceTime stamps written while a pain animation plays (NPC_reactions / player pain) get the short
// duelfx13m_pain_window_ms tail. Every other stamp (saber-lock loser, Kyle grab, Force rage / scepter) keeps 1000 ms.
int pain_stamp[MAX_GENTITIES]{};
void observe_pain(gentity_t* e){const int n=e->s.number;if(n>=0&&n<MAX_GENTITIES&&PM_PainAnim(e->client->ps.torsoAnim))pain_stamp[n]=e->painDebounceTime;}
bool pain_window(gentity_t* e){const int pd=e->painDebounceTime;
 if(!admit2())return pd>level.time-1000;
 const int n=e->s.number;const bool pain=n>=0&&n<MAX_GENTITIES&&pd&&pain_stamp[n]==pd;
 return pd>level.time-(pain?int(cfg.pain_window_ms):1000);
}
const char* safety_reason(gentity_t* e,bool own_pain=false){
 if(!e||!e->inuse||!e->client)return "entity";
 observe_pain(e);
 if(e->health<=0)return "dead";
 if(!G_StandardHumanoid(e)||e->client->NPC_class==CLASS_SABER_DROID)return "body_scope";
 auto& ps=e->client->ps;
 if(ps.weapon!=WP_SABER&&ps.weapon!=WP_MELEE&&ps.weapon!=WP_NONE)return "weapon"; // DUELHAND355: bare hands; the shape decides the family
 if(ps.saberInFlight)return "saber_in_flight";
 if(ps.groundEntityNum==ENTITYNUM_NONE)return "airborne";
 if(!own_pain&&pain_window(e))return "pain_debounce";
 if(ps.saberLockTime>=level.time)return "real_saber_lock";
 if(PM_LockedAnim(ps.torsoAnim)||PM_SaberLockBreakAnim(ps.torsoAnim)||PM_SuperBreakLoseAnim(ps.torsoAnim)||PM_SuperBreakWinAnim(ps.torsoAnim))return "lock_break_or_superbreak";
 if(PM_InKnockDown(&ps))return "knockdown";
 if(!own_pain&&PM_PainAnim(ps.torsoAnim))return "pain_animation";
 if(ps.torsoAnim==BOTH_A2_STABBACK1&&ps.torsoAnimTimer>300)return "stabback";
 if(KJA_NpcHeld(e))return "held";
 if(KJA_SaberNonBlocking(e))return "yielding_or_nonblocking";
 if(KJA_StunBlock13O(e))return "helpless_guard"; // STUNBLOCK13O v001: K2 knockdown / whirlwind not yet held in JA
 return nullptr;
}
// DUEL13M: what the 13l <=36 u/s gate excluded implicitly, named exactly. The lock freezes everything else.
const char* motion_reason(gentity_t* e){auto& ps=e->client->ps;
 const float md=KJA_MdMobilityScale(e);
 if(md>1.001f)return "dash_or_sprint";
 if((ps.forcePowersActive&(1<<FP_SPEED))||(md>0&&KJA_PlayerSpeedScale(e)/md>1.001f))return "force_speed";
 if(PM_InRoll(&ps)||PM_RollingAnim(ps.legsAnim))return "roll";
 if(PM_InCartwheel(ps.legsAnim))return "cartwheel";
 if(PM_KickingAnim(ps.legsAnim)||PM_KickingAnim(ps.torsoAnim))return "kick"; // = KJA_NPC_S_KICKING (legsAnim) for NPCs
 if(PM_FlippingAnim(ps.legsAnim)||PM_InSpecialJump(ps.legsAnim))return "flip_or_special_jump";
 if(ps.pm_flags&PMF_TIME_KNOCKBACK)return "knockback";
 if(hspeed(e)>float(cfg.speed_cap))return "speed_high";
 return nullptr;
}
bool safe(gentity_t* e,bool own_pain=false){return safety_reason(e,own_pain)==nullptr;}
bool actor(gentity_t* e,Actor& a){
 if(!e||!e->client||!e->inuse)return false;unsigned slot=0;uint32_t right=0,left=0;
 if(e->s.number==0){a.key.id=gear.player_id;a.key.equipment_revision=gear.revision;
  if(!KJA_DuelFxPoseIdentity(a.key.generation,a.key.owner_epoch))return false;
  right=gear.right.weapon_class;left=gear.left.weapon_class;
 }else {kja_npc_attack n{};if(!KJA_NpcAttackInfo(e,n)||n.slot<0||n.slot>=int(Actors-1))return false;
  a.key={n.id,n.generation,n.owner_epoch,n.revision};slot=unsigned(n.slot)+1;right=n.right.weapon_class;left=n.left.weapon_class;}
 a.shape=unsigned(kja_duelfx::shape(right,left));
 if(!a.shape&&right==KJA_W_NONE&&left==KJA_W_NONE&&(!duelhand||duelhand->integer))a.shape=unsigned(kja_duelfx::Shape::unarmed); // DUELHAND355
 if(!a.shape||!a.key.valid())return false;
 a.flags=safe(e)?Safe:0;
 if(cfg.contact_start&&pending){for(unsigned i=0;i<2;++i)if(a.key==status.request.side[i].key){
  const auto ms=kja_cb::now()*1000/kja_cb::frequency();
  if(pair_pain.allow(i,pending,true,pending_ms,ms,cfg.duration,safe(e,true),(a.flags&Safe)!=0||n13b_hold())){ // DUEL13N2: pain never breaks the pair (hard safety still does)
   a.flags|=ExchangeSafe;
   if(!(a.flags&Safe)&&!pain_logged[i]){pain_logged[i]=true;if(cfg.trace)gi.Printf("DUEL13J pain_continue event=%u actor=%08x first_paired_hit=1 damage_authority=existing\n",status.request.event,a.key.id);}
  }
 }}
 if(right==KJA_W_MELEE||right==KJA_W_MELEE_STAFF||left==KJA_W_MELEE||left==KJA_W_MELEE_STAFF)a.flags|=Melee;
 if(motion_side(e))a.flags|=MotionLocked;
 a.swing=swing(e,slot);for(int i=0;i<3;++i)a.origin[i]=e->currentOrigin[i];
 a.yaw=e->client->ps.viewangles[1]*float(3.141592653589793/180.0);
 a.speed=std::sqrt(e->client->ps.velocity[0]*e->client->ps.velocity[0]+e->client->ps.velocity[1]*e->client->ps.velocity[1]);return true;
}
void publish(){status.frame=uint32_t(level.time);status.qpc=kja_cb::now();status.session=out.producer_session;
 status.host=host.host_epoch;status.area=host.area_id;status.count=0;status.admit=admit2()?2:1;Actor a{};
 if(actor(&g_entities[0],a))status.actors[status.count++]=a;
 for(auto& o:owned){a={};if(status.count<Actors&&o.ent&&KJA_NpcOwned(o.ent)&&actor(o.ent,a))status.actors[status.count++]=a;}
 if(mapping.data)write(mapping.data->status,status);
}
// DUEL13M first-contact guarantee: per unordered pair, until one exchange commits (at most 3 forced attempts).
struct First {Key lo{},hi{};unsigned tries=0;bool done=false,used=false;} firsts[32];unsigned first_next=0;uint64_t first_scene=0;
First* first_find(const kja_duelfx::Contact& x,bool create){const kja_duelfx::Pair p(x);
 for(auto& f:firsts)if(f.used&&f.lo==p.lo&&f.hi==p.hi)return &f;if(!create)return nullptr;
 auto& f=firsts[first_next++%32];f={};f.used=true;f.lo=p.lo;f.hi=p.hi;return &f;}
bool first_open(const kja_duelfx::Contact& x){
 if(first_scene!=x.scene_epoch){for(auto& f:firsts)f={};first_next=0;first_scene=x.scene_epoch;}
 const First* f=first_find(x,false);return !f||(!f->done&&f->tries<3);}
bool forced_pending=false;
void release(const char* why="producer_release"){
 const bool held=motion_live;motion_live=false;status.lock_event=0;status.lock={};
 if(held&&cfg.trace)gi.Printf("DUELFX13L unlock event=%u frame=%d reason=%s both=1\n",status.request.event,level.framenum,why);
 if(pending){++status.counters.released[release_id(why)];
  if(kja_duelnpc13p::npc(status.request,host.player_id)){++npc13p_finished;
   if(cfg.trace)gi.Printf("DUELNPC13P release side=ja event=%u pair=%08x:%08x committed=%d reason=%s restore=ordinary_ai_compai_follow\n",
    status.request.event,status.request.side[0].key.id,status.request.side[1].key.id,int(committed),why);}
 if(cfg.trace)gi.Printf("DUELTRIG13K release event=%u committed=%d reason=%s damage_authority=existing\n",status.request.event,int(committed),why);
 ledger.release(reserved);}
pending=committed=false;forced_pending=false;status.request={};pair_pain.reset();pain_logged[0]=pain_logged[1]=false;npc13p_status();
 if(mapping.data){status.qpc=kja_cb::now();write(mapping.data->status,status);} // revoke before this command can move
}
bool motion_valid(){
 if(!motion_live)return false;
 if(kja_duelnpc13p::npc(status.request,host.player_id)){
  if(!cfg.npc_pairs){release("npc_pairs_off");return false;}
  if(!npc13p_view(motion[0].ent,motion[1].ent)){release("npc_view");return false;}
  if(!KJA_CompOpponents(motion[0].ent,motion[1].ent)){release("npc_hostility_changed");return false;}
 }
 if(!pending||!cfg.pair_lock||!cfg.on||(!active&&!n13b_pause_ok(cfg))||pair_pain.interrupted){release(!n13b_reasons()?"lock_scope_or_hit":!cfg.on?"k2_scope_off":
  !active?(playerDead?"fighter_died":"ja_combat_inactive"):pair_pain.interrupted?"foreign_or_second_hit":"lock_scope_or_hit");return false;} // DUEL13N2: named
 const auto now=kja_cb::now();
 if(cfg.ack_event==status.request.event&&cfg.ack_session==status.session&&
   ((cfg.ack_state&2)||((cfg.ack_state&4)&&now>=cfg.lock_until_qpc+kja_cb::frequency()/10))){release("receiver_end_or_deadline");return false;}
 for(unsigned i=0;i<2;++i){auto& m=motion[i];Actor a{};
  // DUEL13M: displacement is measured from the last point THIS lock applied (== origin when there is no slot).
  const bool id_ok=actor(m.ent,a)&&a.key==m.key;const char* hard=id_ok?safety_reason(m.ent,true):nullptr; // DUEL13N2: the same terms, named
  const bool moved=id_ok&&!hard&&(DistanceSquared(m.ent->currentOrigin,m.applied)>.01f||DistanceSquared(m.ent->client->ps.origin,m.applied)>.01f);
  if(!id_ok||hard||moved){release(n13b_reasons()?n13b_lock_why(m.ent,id_ok,hard,moved):"lock_identity_safety_or_displacement");return false;}
 }
 return true;
}
const char* acquire_motion(gentity_t* a,gentity_t* b,const Plan* p){
 Actor aa{},bb{};if(!actor(a,aa)||!actor(b,bb)||(!p&&!geometry(aa,bb)))return "lock_acquire";
 gentity_t* pair[2]={a,b};const auto now=kja_cb::now();
 for(unsigned i=0;i<2;++i){auto& m=motion[i];m.ent=pair[i];m.key=status.request.side[i].key;
  VectorCopy(pair[i]->currentOrigin,m.origin);VectorCopy(m.origin,m.applied);
  if(p){for(int j=0;j<3;++j)m.target[j]=p->target[i][j];m.moves=DistanceSquared(m.target,m.origin)>.0625f;
   m.yaw=p->yaw1[i]*float(180.0/3.141592653589793);m.yaw0=pair[i]->client->ps.viewangles[YAW];}
  else {VectorCopy(m.origin,m.target);m.moves=false;
   m.yaw=std::atan2(pair[1-i]->currentOrigin[1]-m.origin[1],pair[1-i]->currentOrigin[0]-m.origin[0])*float(180.0/3.141592653589793);m.yaw0=m.yaw;}
 }
 motion_live=true;motion_qpc=now;status.lock_event=status.request.event;
 if(p){auto& l=status.lock;l={};l.event=status.request.event;l.qpc=now;l.in_ms=cfg.in_ms;l.forced=forced_pending?1:0;
  l.flags=(motion[0].moves||motion[1].moves?1u:0u)|2u;
  for(unsigned i=0;i<2;++i){for(int j=0;j<3;++j){l.origin[i][j]=motion[i].origin[j];l.target[i][j]=motion[i].target[j];}
   l.yaw0[i]=body_yaw(pair[i]);l.yaw1[i]=p->yaw1[i];l.feet_dz[i]=pair[i]->mins[2];}
  ++status.counters.locks;}
 for(auto& m:motion)if(!step(m,now)){motion_live=false;status.lock_event=0;status.lock={};return "slot_blocked";}
 if(cfg.trace){if(p)gi.Printf("DUEL13M lock event=%u frame=%d turn=%.0f/%.0f dist=%.1f after=%.1f band=%.0f..%.0f slot=%.1f first=%d in_ms=%u\n",status.request.event,level.framenum,p->turn[0],p->turn[1],p->dist,p->after,p->lo,p->hi,p->move,int(forced_pending),cfg.in_ms);
  else gi.Printf("DUELFX13L lock event=%u frame=%d both=1 positions=unchanged wait_frames=0\n",status.request.event,level.framenum);}
 return nullptr;
}
// DUEL13M transport state on transitions (never silent on a v4/v5 mix).
Wire wire_last=Wire(0xff);unsigned wire_logs=0;uint64_t stale_since=0,probe_next=0;bool legacy_seen=false;
void wire(Wire w,uint64_t now,uint64_t freq){
 if(w==Wire::status_stale||w==Wire::mapping_open_fail){if(!stale_since)stale_since=now;
  if(now-stale_since>2*freq&&now>=probe_next){probe_next=now+5*freq;legacy_seen=Mapping::legacy_peer();}
  if(legacy_seen)w=Wire::legacy_peer;}
 else {stale_since=0;legacy_seen=false;}
 if(w==wire_last)return;wire_last=w;++wire_logs;
 if(wire_logs<=30||wire_logs%100==0)gi.Printf("DUEL13M transport side=ja state=%s local=%u seen=%u transitions=%u\n",wire_name(w),Version,mapping.seen_version,wire_logs);
}
void frame(){if(!contact_mode){contact_mode=gi.cvar("kja_dueltrig13k","1",CVAR_ARCHIVE);gi.Printf("DUELTRIG13K producer contact_mode=%d sources=clash_parry_melee dedup=contact_frame damage_guard=required\n",contact_mode->integer);}
 if(!enabled){enabled=gi.cvar("kja_duelfx01","1",CVAR_ARCHIVE);gi.Printf("DUELFX01 producer on=%d rng=presentation_only camera=unchanged authority=existing capability=pair_v1 transport=5\n",enabled->integer);}
 if(!n13_logged){n13_logged=true;gi.Printf("DUEL13N producer camera=%d input=%d creature=%d slot=%d replay_ms=%d player_view_writes=%s\n",n13v(0),n13v(1),n13v(2),n13v(3),n13v(4),n13v(0)?"none":"13m");}
 if(!n13b_logged){n13b_logged=true;gi.Printf("DUEL13N2 producer hold=%d buffer=%d force=%d pause=%d reasons=%d third_party=wait fighter_hits=present_after_release npc_force=wait\n",n13b(0),n13b(1),n13b(2),n13b(3),n13b(4));}
 const auto now=kja_cb::now(),freq=kja_cb::frequency();
 if(!mapping.open()){wire(mapping.state,now,freq);return;}
 Cfg next{};const bool got=read(mapping.data->cfg,next);
 wire(!got?Wire::status_torn:!fresh(next.qpc,now,freq,1000)?Wire::status_stale:(next.host!=host.host_epoch||next.area!=host.area_id)?Wire::host_area:Wire::ok,now,freq);
 if(!got||!fresh(next.qpc,now,freq,1000)||next.host!=host.host_epoch||next.area!=host.area_id||(!active&&!(got&&n13b_pause_ok(next)))||!enabled->integer||!next.on){cfg.on=0;release(n13b_reasons()&&pending?n13b_cfg_why(got,fresh(next.qpc,now,freq,1000),next):"config_scope_or_stale");status.count=0;status.qpc=now;status.session=out.producer_session;status.host=host.host_epoch;status.area=host.area_id;write(mapping.data->status,status);return;}
 if(bridge_session!=next.session){release("bridge_session");ledger.reset();for(auto& s:swings)s={};for(auto& r:refusals)r={};refusal_next=0;bridge_session=next.session;
  if(next.admit&&next.pair_lock)gi.Printf("DUEL13M producer admit=2 max_turn_deg=%u speed_cap=%u pain_window_ms=%u slot=%u slot_max_units=%u first_per_opponent=%u npc_pairs=%u in_ms=%u\n",next.max_turn_deg,next.speed_cap,next.pain_window_ms,next.slot,next.slot_max_units,next.first_per_opponent,next.npc_pairs,next.in_ms);
  else gi.Printf("DUEL13M producer admit=1 (13l admission restored)\n");}
 cfg=next;n13b_apply_shift(freq); // DUEL13N2: a held short pause shifts the exchange clocks
 if(pending){const uint64_t ms=now*1000/freq;
  if(cfg.ack_session==status.session&&cfg.ack_event==status.request.event){
   if((cfg.ack_state&1)&&!committed){reserved.now_ms=ms;committed=ledger.commit(reserved);
    if(committed&&admit2()){if(First* f=first_find(reserved,false))f->done=true;}}
   if(cfg.ack_state&2)release("receiver_end_or_refusal");}
  if(pending&&(ms<pending_ms||ms-pending_ms>cfg.duration+600))release("request_timeout");
 }
 if(motion_live)motion_valid();
 publish();
}
void contact(gentity_t* a,gentity_t* b,const vec3_t point,const vec3_t normal){
 frame();
 if(admit2()&&source>=1&&source<=Sources)++status.counters.contacts[source-1];
 diagnose(a,b);
 if(!a||!b||!a->client||!b->client){refuse(a,b,"entity");return;}
 if(n13_creature_term(a,b)){refuse(a,b,"body_scope");return;} // DUEL13N: creatures/droids never pair
 if(npc13p_pair(a,b)&&!(admit2()&&cfg.npc_pairs)){refuse(a,b,"player_pair_required");return;} // DUELNPC13P: also fail closed with legacy contact mode
 if(!active||!enabled||!enabled->integer||!cfg.on){refuse(a,b,"scope_view_or_off");return;}
 if(!npc13p_pair(a,b)&&(cfg.receiver_state&2u)){refuse(a,b,"first_person");return;} // player duels keep their existing 3P scope
 if(pending){const bool overlap=motion[0].ent==a||motion[1].ent==a||motion[0].ent==b||motion[1].ent==b;
  refuse(a,b,npc13p_pair(a,b)?kja_duelnpc13p::capacity(true,overlap):"exchange_pending");return;}
 if(npc13p_pair(a,b)&&!npc13p_view(a,b)){refuse(a,b,"npc_view");return;}
 if(!mapping.data||!fresh(cfg.qpc,kja_cb::now(),kja_cb::frequency(),1000)){refuse(a,b,"stale_config");return;}
 if(!broad()&&!PM_SaberInAttack(a->client->ps.saberMove)&&!PM_SaberInAttack(b->client->ps.saberMove)){refuse(a,b,"legacy_attack_required");return;}
 if(!PM_SaberInAttack(a->client->ps.saberMove)&&PM_SaberInAttack(b->client->ps.saberMove)){std::swap(a,b);diagnose(a,b);}
 Actor aa{},bb{};
 if(!duelhand)duelhand=gi.cvar("kja_duelhand355","1",CVAR_ARCHIVE);
 if(!actor(a,aa)||!actor(b,bb)){refuse(a,b,"identity_or_weapon_shape");return;}
 if(aa.shape!=bb.shape&&(aa.shape==unsigned(kja_duelfx::Shape::unarmed)||bb.shape==unsigned(kja_duelfx::Shape::unarmed))){refuse(a,b,"identity_or_weapon_shape");return;}
 if(aa.shape!=unsigned(kja_duelfx::Shape::unarmed)&&(a->client->ps.weapon!=WP_SABER||b->client->ps.weapon!=WP_SABER)){refuse(a,b,"weapon");return;} // DUELHAND355: armed rows as before
 if(const char* why=safety_reason(a)){refuse(a,b,why);return;}
 if(const char* why=safety_reason(b)){refuse(a,b,why);return;}
 if(!KJA_CompOpponents(a,b)){refuse(a,b,"not_hostile");return;}
 Plan p{};const bool v2=admit2();
 if(v2){
  if(const char* why=motion_reason(a)){refuse(a,b,why);return;}
  if(const char* why=motion_reason(b)){refuse(a,b,why);return;}
  p=plan(aa.shape,bb.shape,a->currentOrigin,b->currentOrigin,body_yaw(a),body_yaw(b),cfg.max_turn_deg,cfg.slot!=0,float(cfg.slot_max_units));
  n13_fallback=false;n13_reslot(p,a,b); // DUEL13N camera-neutral slot-in (the player never moves)
  diag.lo=p.lo;diag.hi=p.hi;diag.turn[0]=p.turn[0];diag.turn[1]=p.turn[1];
  if(p.why){refuse(a,b,p.why);return;}
  if((!slot_clear(a,p.target[0])||!slot_clear(b,p.target[1]))&&!n13_fallback_fit(p,a,b)){refuse(a,b,"slot_blocked");return;}
 }else {
  if(!InFOV(a,b,40,180)||!InFOV(b,a,40,180)){refuse(a,b,"facing");return;}
  if(!geometry(aa,bb)){refuse(a,b,"contact_fit_facing_or_motion");return;}
 }
 const bool melee=((aa.flags|bb.flags)&Melee)!=0;if(melee&&!cfg.melee){refuse(a,b,"melee_off");return;}
 if(!melee&&aa.shape!=unsigned(kja_duelfx::Shape::unarmed)){for(auto* e:{a,b}){auto& ps=e->client->ps;
  if((ps.saber[0].saberFlags&SFL_NOT_LOCKABLE)||(ps.dualSabers&&ps.saber[1].Active()&&(ps.saber[1].saberFlags&SFL_NOT_LOCKABLE))){refuse(a,b,"not_lockable");return;}}}
 if(!contact_ready(cfg,aa,bb)){refuse(a,b,"legacy_native_ready");return;}
 kja_duelfx::Contact x{};x.a=aa.key;x.b=bb.key;x.session=bridge_session;x.scene_epoch=(uint64_t(host.host_epoch)<<32)|host.area_id;
 x.now_ms=kja_cb::now()*1000/kja_cb::frequency();x.swing_a=aa.swing;x.swing_b=bb.swing;
 // Every real contact frame is eligible after cooldown, even in sustained parry/deflect.
 // Same-frame reports from either hand/body share the canonical ledger key.
 if(broad())x.swing_a=x.swing_b=uint32_t(level.framenum)+1u;
 x.shape_a=kja_duelfx::Shape(aa.shape);x.shape_b=kja_duelfx::Shape(bb.shape);
 x.distance_squared=DistanceSquared(a->currentOrigin,b->currentOrigin);x.height_delta=a->currentOrigin[2]-b->currentOrigin[2];
 if(v2)x.distance_squared=double(p.after)*p.after; // the slot-in distance the rows play at
 x.action_mode=x.authoritative_contact=x.alive=x.hostile=x.grounded=x.facing=x.pain_ready=x.lock_free=x.animation_free=x.in_hand=true;
 x.attack_or_auto_parry=x.lockable_or_qualified_melee=x.ownership_fresh=x.leases_available=x.native_hits_suppressed=x.assets_ready=x.contact_fit=true;x.contains_melee=melee;
 const unsigned drawn=sample();const bool forced=v2&&cfg.first_per_opponent&&first_open(x);const unsigned roll=forced?0u:drawn;
 const auto g=ledger.roll(policy(cfg),x,roll);if(g!=kja_duelfx::Gate::ok&&g!=kja_duelfx::Gate::roll){refuse(a,b,kja_duelfx::name(g));return;}
 if(v2){++status.counters.rolls;if(g==kja_duelfx::Gate::ok){++status.counters.accepts;if(forced)++status.counters.forced;}else ++status.counters.refused[reason_id("chance_reject")];}
 note(a,b,g==kja_duelfx::Gate::ok?"roll_accept":"chance_reject",g==kja_duelfx::Gate::ok?(forced?"forced_accept":"roll_accept"):"roll_reject");
 // K2CLIPS13N: weighted pick over the five K2 stock exchange rows (cNaV/cNpV), no immediate repeat; kja_k2clips13n 0 = the 13m 1/3 coin.
 static cvar_t* k2clips_on=nullptr;static cvar_t* k2clips_w=nullptr;static unsigned k2clips_last=0,k2clips_count[5]{};
 if(!k2clips_on){k2clips_on=gi.cvar("kja_k2clips13n","1",CVAR_ARCHIVE);k2clips_w=gi.cvar("kja_k2clips13n_weights","3 2 3 3 2",CVAR_ARCHIVE);
  gi.Printf("K2CLIPS13N config on=%d weights=\"%s\" rows=cNaV+cNpV V=1..5 shapes=single,staff,dual no_repeat=1 timing=unchanged authority=existing\n",k2clips_on->integer,k2clips_w->string);}
 const bool k2clips=k2clips_on->integer!=0;
 const unsigned variant=k2clips?kja_duelfx::pick_variant(k2clips_w->string,k2clips_last,random32()):((random32()&1)?3:1);
 if(k2clips&&g==kja_duelfx::Gate::ok){const unsigned prior=k2clips_last;k2clips_last=variant;++k2clips_count[variant-1];
  gi.Printf("K2CLIPS13N pick event=%u shapes=%u/%u variant=%u prior=%u clips=c%ua%u/c%up%u accepted=%u,%u,%u,%u,%u\n",serial+1,aa.shape,bb.shape,variant,prior,
   aa.shape,variant,bb.shape,variant,k2clips_count[0],k2clips_count[1],k2clips_count[2],k2clips_count[3],k2clips_count[4]);}
 if(cfg.trace)gi.Printf("DUELFX01 roll pair=%08x/%u/%u:%08x/%u/%u swings=%u/%u event=%u pct=%u sample=%02u result=%s set=%u reason=chance source=authoritative_contact\n",x.a.id,x.a.generation,x.a.owner_epoch,x.b.id,x.b.generation,x.b.owner_epoch,x.swing_a,x.swing_b,serial+1,cfg.chance,roll,g==kja_duelfx::Gate::ok?"accept":"reject",variant==3?1:0);
 if(g!=kja_duelfx::Gate::ok)return;
 if(forced){First* f=first_find(x,true);++f->tries;if(cfg.trace)gi.Printf("DUEL13M first_contact pair=%08x:%08x event=%u drawn=%02u try=%u chance_skipped=1 cooldowns=kept\n",x.a.id,x.b.id,serial+1,drawn,f->tries);}
 reserved=x;pair_pain.reset();pain_logged[0]=pain_logged[1]=false;pending=true;committed=false;pending_ms=x.now_ms;forced_pending=forced;n13b_shift=0;
 Request r{};if(!++serial)++serial;r.event=serial;r.variant=variant;r.source_frame=uint32_t(level.framenum);r.producer_session=out.producer_session;r.host=host.host_epoch;r.area=host.area_id;r.config_revision=cfg.revision;r.chance_pct=cfg.chance;r.config_session=cfg.session;r.qpc=kja_cb::now();r.side[0]=aa;r.side[1]=bb;
 for(int i=0;i<3;++i){r.point[i]=point[i];r.normal[i]=normal[i];}status.request=r;
 if(cfg.pair_lock)if(const char* why=acquire_motion(a,b,v2?&p:nullptr)){release(why);return;}
 n13_click=false;n13_input_event=0;n13_input_seen=0;
 if(npc13p_pair(a,b)){++npc13p_admitted;npc13p_status();
  if(cfg.trace)gi.Printf("DUELNPC13P admit side=ja event=%u pair=%08x:%08x pair_ja=%d:%d damage=0 reason=contact slot_share=both max=1 camera=player_untouched\n",
   r.event,aa.key.id,bb.key.id,a->s.number,b->s.number);}
 if(v2&&cfg.trace&&(n13_neutral||n13_fallback))gi.Printf("DUEL13N lock event=%u player_view=%s player_moved=0 opponent_move=%.1f fallback_in_band=%d dist=%.1f after=%.1f band=%.0f..%.0f\n",
  status.request.event,n13_camera()?"untouched":"13m",n13_npc_move,int(n13_fallback),p.dist,p.after,p.lo,p.hi);
 publish();
}
// ---- DUEL13N2 (switches above, after the DUEL13N block) ----
// On the first player command after the release, press the newest buffered action (it beats an older LMB click).
bool n13b_replay(gentity_t* e,usercmd_t* cmd){
 if(!n13b_act.live||e!=&g_entities[0]||motion_live)return false;const N13bAction a=n13b_act;n13b_act={};
 const int win=n13v(4)>0?n13v(4):0,age=level.time-a.time;
 const char* name=(a.terms&16)?"player_force":(a.terms&32)?"player_weapon_switch":"player_generic";
 if(n13_click&&n13_click_time>a.time){if(cfg.trace)gi.Printf("DUEL13N2 replay event=%u term=%s verdict=dropped_newer_click\n",a.event,name);return false;}
 n13_click=false;
 if(!e->client||e->health<=0||age<0||age>int(cfg.duration)+win){
  if(cfg.trace)gi.Printf("DUEL13N2 replay event=%u term=%s age_ms=%d window_ms=%d verdict=dropped_old\n",a.event,name,age,int(cfg.duration)+win);return true;}
 if(a.buttons)cmd->buttons|=a.buttons;
 if((a.terms&32)&&cmd->weapon==e->client->ps.weapon)cmd->weapon=static_cast<decltype(cmd->weapon)>(a.weapon);
 if((a.terms&64)&&!cmd->generic_cmd)cmd->generic_cmd=static_cast<decltype(cmd->generic_cmd)>(a.generic);
 if(cfg.trace)gi.Printf("DUEL13N2 replay event=%u term=%s age_ms=%d window_ms=%d verdict=pressed\n",a.event,name,age,int(cfg.duration)+win);
 return true;
}
void n13b_apply_shift(uint64_t freq){
 if(!n13b_pause()||!pending||cfg.ack_event!=status.request.event||cfg.ack_session!=status.session||cfg.reserved13m<=n13b_shift)return;
 const uint32_t d=cfg.reserved13m-n13b_shift;n13b_shift=cfg.reserved13m;pending_ms+=d;motion_qpc+=uint64_t(d)*freq/1000;
 if(cfg.trace)gi.Printf("DUEL13N2 pause_shift event=%u shift_ms=%u total_ms=%u verdict=resume_clean\n",status.request.event,d,n13b_shift);
}
const char* n13b_lock_why(gentity_t* e,bool id_ok,const char* hard,bool moved){
 if(!e||!e->inuse||!e->client)return "actor_invalid.entity";
 if(e->health<=0||(hard&&!std::strcmp(hard,"dead")))return "fighter_died";
 if(!id_ok)return "actor_invalid.identity_or_equipment";
 if(hard)return (!std::strcmp(hard,"entity")||!std::strcmp(hard,"body_scope"))?va("actor_invalid.%s",hard):va("fighter_unsafe.%s",hard);
 return moved?"displaced":"lock_identity_safety_or_displacement";
}
// Third parties wait: an NPC whose enemy is a fighter keeps its attack buttons up while the pair is locked.
void n13b_third_party(gentity_t* e,usercmd_t* cmd){
 if(!cmd||!e||!e->client||!e->NPC||!motion_live||!pending||status.lock_event!=status.request.event||!n13b_hold())return;
 if(motion[0].ent==e||motion[1].ent==e)return;
 gentity_t* t=e->enemy;if(!t||(t!=motion[0].ent&&t!=motion[1].ent)||!(cmd->buttons&(BUTTON_ATTACK|BUTTON_ALT_ATTACK)))return;
 cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
 if(cfg.trace&&n13b_first(e->s.number,1))gi.Printf("DUEL13N2 hold event=%u term=third_party_attack actor_ja=%d target_ja=%d verdict=waits_for_release\n",status.request.event,e->s.number,t->s.number);
}
// A K2 verdict that hits a fighter and would interrupt is held whole (K2 rolled it and applied its damage already).
kja_cb_verdict n13b_q[16]{};unsigned n13b_qn=0;uint32_t n13b_q_event=0;
bool n13b_hold_verdict(const kja_cb_verdict& v){
 if(!n13b_hold()||!pending||!cfg.contact_start||v.status!=KJA_CB_VS_ROLLED||v.result<1||v.result>3||(v.flags&KJA_CB_VF_KILLED))return false;
 for(unsigned i=0;i<2;++i){const auto& key=status.request.side[i].key;
  if(v.target!=key.id||(key.id!=host.player_id&&v.target_generation!=key.generation))continue;
  const bool partner=v.attacker==status.request.side[1-i].key.id;
  if(partner&&!pair_pain.first[i])return false; // the first paired hit keeps its grace (presented now)
  if(n13b_qn>=16){if(cfg.trace)gi.Printf("DUEL13N2 hold event=%u term=queue_full seq=%u verdict=presented_now\n",status.request.event,v.event_sequence);return false;}
  n13b_q[n13b_qn++]=v;n13b_q_event=status.request.event;
  if(cfg.trace)gi.Printf("DUEL13N2 hold event=%u term=%s seq=%u attacker=%08x target=%08x result=%u dmg=%d queued=%u verdict=present_after_release damage_authority=existing\n",
   status.request.event,partner?"second_paired_hit":"third_party_hit",v.event_sequence,v.attacker,v.target,unsigned(v.result),int(v.damage),n13b_qn);
  return true;}
 return false;
}
// What still reaches the duel observer while held: the first paired hit (grace), a killing hit (ends it), a queue overflow.
bool n13b_verdict(const kja_cb_verdict& v,unsigned i){
 if(v.flags&KJA_CB_VF_KILLED){release(n13b_reasons()?"fighter_died":"foreign_or_second_hit");return true;}
 const bool partner=v.attacker==status.request.side[1-i].key.id,first=partner&&!pair_pain.first[i];
 if(first)pair_pain.hit(i,true);
 if(cfg.trace)gi.Printf("DUEL13N2 paired_hit event=%u actor=%08x partner=%d first=%d verdict=%s authority=existing\n",status.request.event,v.target,int(partner),int(first),first?"grace":"kept_unheld");
 return true;
}
// A slot path that becomes blocked mid-blend (someone walked in) stops at the last validated point; the exchange plays on.
bool n13b_slot_stop(MotionSide& m){
 if(!n13b_hold()||!m.moves||!m.ent||!m.ent->client)return false;
 m.moves=false;VectorCopy(m.applied,m.target);face_stop(m.ent,side_yaw(m,kja_cb::now()));
 if(cfg.trace)gi.Printf("DUEL13N2 hold event=%u term=slot_path_blocked actor_ja=%d verdict=stop_at_last_point\n",status.request.event,m.ent->s.number);
 return true;
}
// NPC Force waits: a fighter, or a third party whose enemy is a fighter, may not start or request a Force power until the release.
bool n13b_force_hold(gentity_t* self,int p){
 if(!n13b_force()||!self||self->s.number==0||!self->client||!pending||!motion_live||status.lock_event!=status.request.event)return false;
 if(p==FP_SABER_OFFENSE||p==FP_SABER_DEFENSE||p==FP_LEVITATION)return false;
 const bool fighter=motion[0].ent==self||motion[1].ent==self;
 const bool third=!fighter&&self->enemy&&(self->enemy==motion[0].ent||self->enemy==motion[1].ent);
 if(!fighter&&!third)return false;
 if(cfg.trace&&n13b_first(self->s.number,2))gi.Printf("DUEL13N2 hold event=%u term=%s actor_ja=%d power=%d verdict=waits_for_release\n",status.request.event,fighter?"npc_force_fighter":"npc_force_third_party",self->s.number,p);
 return true;
}
}
// DUELFX13L: invoked immediately before Pmove, after all normal command routers.
// The temporary PM_FREEZE is restored by the caller in the same stack frame.
// DUEL13M: the only position write is the validated slot-in blend (<= duelfx13m_slot_max_units per side).
// Observe explicit action changes before KJA_ClientThink/ForceFrame or stock
// WP_ForcePowersUpdate can execute them. Preserve the command for its new owner.
bool KJA_MdcDuelOwns(gentity_t* e){return duelfx02_ja::motion_side(e)!=0;}
void KJA_DuelFxCommand(gentity_t* e,const usercmd_t* cmd){
 using namespace duelfx02_ja;if(!cmd||!e)return;
 usercmd_t* live=const_cast<usercmd_t*>(cmd); // DUEL13N: ClientThink's own mutable ucmd (g_active.cpp ClientThink(int,usercmd_t*))
 n13_replay(e,live);
 if(!motion_side(e))return;
 frame();if(!motion_valid())return;
 if(const char* why=n13_action(e,live))release(why);
}
bool KJA_DuelFxMove(gentity_t* e,usercmd_t* cmd){
 using namespace duelfx02_ja;
 n13b_third_party(e,cmd); // DUEL13N2: third parties wait during an exchange
 if(!motion_side(e))return false;
 frame();if(!motion_valid())return false;
 if(const char* why=n13_action(e,cmd)){release(why);return false;} // DUEL13N input rule (13m rule when kja_duel13n_input 0)
 for(auto& m:motion)if(m.ent==e){if(!step(m,kja_cb::now())&&!n13b_slot_stop(m)){release("slot_blocked");return false;}
  cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
  if(!(e->s.number==0&&n13_camera())) // DUEL13N: the player's view command (mouse look = camera) is never overwritten
  for(int j=0;j<3;++j)cmd->angles[j]=ANGLE2SHORT(e->client->ps.viewangles[j])-e->client->ps.delta_angles[j];
 }
 return true;
}
void KJA_DuelFxAfterMove(gentity_t* e){using namespace duelfx02_ja;
 if(motion_side(e)&&motion_valid())for(auto& m:motion)if(m.ent==e)face_stop(e,side_yaw(m,kja_cb::now()));
}
void KJA_DuelFxCancel(gentity_t* e){using namespace duelfx02_ja;if(motion_side(e))release(n13b_reasons()?"npc_force_start_unheld":"owner_force_action");} // DUEL13N2: kja_duel13n2_force keeps this from happening
// Observes the consumed, authoritative CB verdict before its existing pain presentation.
// No damage, reaction, timer, input or gameplay RNG is changed.
void KJA_DuelFxVerdict(const kja_cb_verdict& v,bool melee){
 using namespace duelfx02_ja;
 if(!cfg.contact_start||!duelfx02_ja::pending||v.status!=KJA_CB_VS_ROLLED||v.result<1||v.result>3)return;
 const auto ms=kja_cb::now()*1000/kja_cb::frequency();if(ms<pending_ms||ms-pending_ms>=uint64_t(cfg.duration)+250)return;
 for(unsigned i=0;i<2;++i){const auto& key=status.request.side[i].key;
  if(v.target!=key.id||(key.id!=host.player_id&&v.target_generation!=key.generation))continue;
  if(n13b_hold()&&n13b_verdict(v,i))return; // DUEL13N2: a held exchange is never interrupted by a hit (a killing hit ends it)
  const bool own=melee&&!(v.flags&KJA_CB_VF_KILLED)&&v.attacker==status.request.side[1-i].key.id;
  const bool first=pair_pain.hit(i,own);
  if(cfg.trace)gi.Printf("DUEL13J paired_hit event=%u actor=%08x own=%d first=%d interrupted=%d authority=existing\n",status.request.event,key.id,int(own),int(first),int(pair_pain.interrupted));
  if(pair_pain.interrupted){release("foreign_or_second_hit");return;}
 }
}
// Called only at real collision/block/damage-contact seams; never from a VFX pulse.
// DUEL13M source tags: S1 in-hand collision (wp_saber KJA_DuelFxContact), S2 trace contact (wp_saber
// KJA_DuelFxLiveContact), S3 qualified damage contact and S4 natural parry (combat implementation, Src form).
void KJA_DuelFxLiveContactSrc(gentity_t* a,gentity_t* b,const vec3_t p,const vec3_t n,int src){
 duelfx02_ja::frame();if(duelfx02_ja::broad()){duelfx02_ja::source=unsigned(src);duelfx02_ja::contact(a,b,p,n);duelfx02_ja::source=0;}
}
void KJA_DuelFxLiveContact(gentity_t* a,gentity_t* b,const vec3_t p,const vec3_t n){KJA_DuelFxLiveContactSrc(a,b,p,n,2);}
void KJA_DuelFxFrame(){duelfx02_ja::frame();}
// K2's live reputation matrix extends the AI selector beyond COMP01's party split. Full owner/equipment keys prevent reuse.
bool KJA_DuelNpc13pOpponents(gentity_t* a,gentity_t* b){
 using namespace duelfx02_ja;if(!npc13p_pair(a,b)||!cfg.on||!active||cfg.host!=host.host_epoch||cfg.area!=host.area_id||
  !fresh(cfg.qpc,kja_cb::now(),kja_cb::frequency(),250))return false;
 Actor aa{},bb{};return actor(a,aa)&&actor(b,bb)&&kja_duelnpc13p::hostile(cfg,aa.key,bb.key);
}
#include "kja_duelcam_query_DUELCAM13O_v001.inl" // DUELCAM13O v001: read-only duel query for the third-person camera
void KJA_DuelFxContact(gentity_t* a,gentity_t* b,const vec3_t p,const vec3_t n){duelfx02_ja::source=1;duelfx02_ja::contact(a,b,p,n);duelfx02_ja::source=0;}
// DUEL13N2 exports (declared in kja_combat_impl_CB01_v001.cpp and kja_force_FP02_v002.cpp).
bool KJA_DuelFxHoldVerdict(const kja_cb_verdict& v){return duelfx02_ja::n13b_hold_verdict(v);}
void KJA_DuelFxHeldFlush(){
 if(!duelfx02_ja::n13b_qn||duelfx02_ja::pending)return;
 kja_cb_verdict q[16];const unsigned n=duelfx02_ja::n13b_qn;for(unsigned i=0;i<n;++i)q[i]=duelfx02_ja::n13b_q[i];duelfx02_ja::n13b_qn=0;
 unsigned stale=0;
 for(unsigned i=0;i<n;++i){const auto& k=::pending[(q[i].event_sequence-1)%KJA_CB_EVENTS].key;if(!k.valid||k.sequence!=q[i].event_sequence)++stale;::applyVerdict(q[i]);}
 if(duelfx02_ja::cfg.trace)gi.Printf("DUEL13N2 flush event=%u held=%u presented=%u stale=%u when=after_release\n",duelfx02_ja::n13b_q_event,n,n-stale,stale);
}
bool KJA_DuelFxHoldForce(gentity_t* self,int p){return duelfx02_ja::n13b_force_hold(self,p);}
