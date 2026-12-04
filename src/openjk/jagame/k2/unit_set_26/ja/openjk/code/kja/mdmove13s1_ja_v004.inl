// Original MDMOVE13S1; included by kja_game.cpp after the jump adapter.
#include "protocol/mdmove13s1_wire_v002.h"
#include "kja_vertical_VERT01_v001.h"
#include "kungfu01_game_v001.h"
extern qboolean PM_HasAnimation(gentity_t*,int);
extern qboolean PM_InRoll(playerState_t*);
extern qboolean PM_InKnockDown(playerState_t*);
extern bool KJA_MDMovePointAllowed(gentity_t*,const vec3_t);
extern bool KJA_CompOpponents(gentity_t*,gentity_t*);
extern bool KJA_CombatDamage(gentity_t*,gentity_t*,const vec3_t,int,int,int,int,int,gentity_t*,int);
extern bool KJA_MdcOwns();
extern bool KJA_MdcDashCost(bool air);
namespace mdmove13s1_ja {
using namespace mdmove13s1;
HANDLE handle=nullptr;Shared* wire=nullptr;K2 k{};uint64_t retry=0;
uint32_t actor=0,epoch=0,probe_serial=0;uint64_t session=0;
Op pending=None;int pending_at=0,air_since=-1,next_action=0;bool air_used=false;
bool guided=false;int guided_until=0;float guide_x=0,guide_y=0;
JA probe{};int armed_until=0,armed_at=0;bool armed_contact=false,shoving=false;
uint32_t armed_revision=0;int armed_weapon=0,armed_target=-1;
void close(){if(wire)UnmapViewOfFile(wire);if(handle)CloseHandle(handle);wire=nullptr;handle=nullptr;k={};}
bool read_peer(){
 const auto now=kja::now();if(!wire&&now>=retry){retry=now+kja::frequency();char name[128];kja::mappingName(name,Mapping);
  handle=OpenFileMappingA(FILE_MAP_ALL_ACCESS,FALSE,name);if(handle){wire=static_cast<Shared*>(MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,0));
   if(!wire){CloseHandle(handle);handle=nullptr;}}}
 if(!wire)return false;
 if(wire->magic!=Magic||wire->version!=Version||wire->size!=sizeof(Shared)){close();return false;}
 if(!read(wire->k2,k))return false;
 return fresh(k.qpc,now,kja::frequency());
}
void clear(){pending=None;probe={};guided=false;armed_until=0;air_used=false;air_since=-1;next_action=0;}
bool context(gentity_t* e){
 if(!e||!e->client||e->s.number||!live||frozen||!kja::fresh(input)||!kja::live(input)||
  input.combat_mode!=KJA_COMBAT_ACTION||kja_script_blocked(&input)||kja_classic::cursor(input)||kja_handoff_ja::moving()||
  e->health<=0||KJA_CombatPlayerDead()||KJA_NpcHeld(e)||KJA_NpcFrozen(e)||KJA_RancorHeld(e)||
  PM_InKnockDown(&e->client->ps)||PM_InRoll(&e->client->ps)||e->client->noclip||e->client->ps.pm_time>0)return false;
 kja_loadout load{};kja_get_loadout(&input,&load);
 return kja_valid_loadout(&load)&&load.player_id==k.actor&&KJA_VertRankAuthorized(k.actor,k.epoch);
}
bool receive(const char* text){
 Op op=!strcmp(text,"mdmove13s1 dash")?DashJump:!strcmp(text,"mdmove13s1 airdash")?DashAir:
  !strcmp(text,"mdmove13s1 double")?DoubleJump:!strcmp(text,"mdmove13s1 kick")?ArmedKick:
  !strcmp(text,"mdmove13s1 shove")?ArmedShove:None;
 if(strncmp(text,"mdmove13s1",10))return false;
 if((op==DashJump||op==DashAir||op==DoubleJump) && KJA_PlayerJetPowered(&g_entities[0]))return true;
 if(!op||!read_peer()||!context(&g_entities[0])||pending||level.time<next_action){
  gi.Printf("MDMOVE13S1 refuse command stale_busy_or_disabled=1\n");return true;}
 if(session!=k.session||actor!=k.actor||epoch!=k.epoch){clear();session=k.session;actor=k.actor;epoch=k.epoch;
 if(g_entities[0].client->ps.groundEntityNum==ENTITYNUM_NONE){air_used=true;air_since=level.time;}}
 pending=op;pending_at=level.time;probe={};return true;
}
bool path(gentity_t* e,const vec3_t velocity,kja_vec3& landing,float& flight){
 auto& ps=e->client->ps;const float units=mapping.data->units_per_metre;
 if(!std::isfinite(units)||units<=0||ps.gravity<=0||!std::isfinite(velocity[0])||!std::isfinite(velocity[1])||!std::isfinite(velocity[2]))return false;
 const float elapsed=air_since<0?0.f:float(level.time-air_since)/1000.f;
 const float maximum=std::min(1.8f,float(k.timeout_ms)/1000.f-elapsed-.1f);
 if(maximum<.02f||!KJA_MDMovePointAllowed(e,ps.origin))return false;
 const int steps=int(std::ceil(maximum/.01f));vec3_t prev;VectorCopy(ps.origin,prev);
 for(int i=1;i<=steps;++i){const float t=maximum*i/steps;
  vec3_t next={ps.origin[0]+velocity[0]*t,ps.origin[1]+velocity[1]*t,ps.origin[2]+velocity[2]*t-.5f*ps.gravity*t*t};
  if(!KJA_MDMovePointAllowed(e,next))return false;
  trace_t tr;gi.trace(&tr,prev,e->mins,e->maxs,next,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
  if(tr.startsolid||tr.allsolid)return false;
  if(tr.fraction<1){
   // Only static world ground on the descending half is an admissible landing.
   if(velocity[2]-ps.gravity*t>=0||tr.entityNum!=ENTITYNUM_WORLD||tr.plane.normal[2]<MIN_WALK_NORMAL)return false;
   flight=maximum*(i-1+tr.fraction)/steps;
   landing={tr.endpos[0]/units,tr.endpos[1]/units,(tr.endpos[2]+e->mins[2])/units};
   return landed_in_time(elapsed,flight,k.timeout_ms)&&KJA_MDMovePointAllowed(e,tr.endpos);
  }VectorCopy(next,prev);
 }return false;
}
void finish(const char* why){gi.Printf("MDMOVE13S1 action op=%u result=%s\n",unsigned(pending),why);pending=None;probe={};}
void frame(gentity_t* e,usercmd_t* cmd){
 if(!cmd)return;
 if(KJA_PlayerJetPowered(e)){
  if(pending==DashJump||pending==DashAir||pending==DoubleJump){pending=None;probe={};}
  guided=false;
 }
 if(!read_peer()||!context(e)){pending=None;probe={};guided=false;armed_until=0;
  /* Keep air_since and air_used: a paused console must neither refresh nor consume a flight. */ return;}
 if(session!=k.session||actor!=k.actor||epoch!=k.epoch){clear();session=k.session;actor=k.actor;epoch=k.epoch;if(e->client->ps.groundEntityNum==ENTITYNUM_NONE){air_used=true;air_since=level.time;}}
 auto& ps=e->client->ps;const bool ground=ps.groundEntityNum!=ENTITYNUM_NONE;
 if(ground){air_since=-1;air_used=false;guided=false;}
 else if(air_since<0)air_since=level.time;
 // Existing VERT01 safety boundary may shorten this further; never restart its two-second flight window.
 if(!ground&&level.time-air_since>=int(k.timeout_ms)){guided=false;if(pending)finish("air_budget_expired");}
 if(guided){
  if(level.time>=guided_until)guided=false;
  else {ps.velocity[0]=guide_x;ps.velocity[1]=guide_y;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;}
 }
 kja_loadout load{};kja_get_loadout(&input,&load);
 if(armed_until&&(!kja_input_ja02::state.drawn||load.revision!=armed_revision||ps.weapon!=armed_weapon))armed_until=0;
 if(armed_until>level.time){
  cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);cmd->generic_cmd=0;
  if(!armed_contact&&level.time>=armed_at+180){
   armed_contact=true;vec3_t start,angles={0,ps.viewangles[YAW],0},forward,end;
   VectorCopy(ps.origin,start);start[2]+=8;AngleVectors(angles,forward,nullptr,nullptr);
   VectorMA(start,mapping.data->units_per_metre*1.2f,forward,end);
   vec3_t lo={-4,-4,-4},hi={4,4,4};trace_t tr;
   gi.trace(&tr,start,lo,hi,end,e->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
   if(!tr.startsolid&&!tr.allsolid&&tr.fraction<1&&tr.entityNum>0&&tr.entityNum<ENTITYNUM_WORLD){
    auto* target=&g_entities[tr.entityNum];if(target->inuse&&target->client&&KJA_CompOpponents(e,target))
     KJA_CombatDamage(target,e,tr.endpos,1,0,MOD_MELEE,HL_CHEST,0,nullptr,0);
   }
  }return;
 }
 if(!pending)return;
 if(level.time-pending_at>150){finish("probe_expired");return;}
 if((pending<=DoubleJump&&(ps.forcePowerLevel[FP_LEVITATION]<1||!(ps.forcePowersKnown&(1<<FP_LEVITATION))))||!allowed(k,pending,ground,air_used)||ps.weaponTime>0||ps.saberLockTime>level.time||ps.saberInFlight){finish("eligibility");return;}
 if(pending==ArmedKick||pending==ArmedShove){
  const auto c=load.right.weapon_class;const bool weapon=c!=KJA_W_NONE&&(load.right.object_id!=KJA_ITEM_NONE||load.left.object_id!=KJA_ITEM_NONE);
  if(!weapon||!kja_input_ja02::state.drawn){finish("weapon_not_drawn");return;}
  const int anim=pending==ArmedKick?BOTH_A7_KICK_F:BOTH_A7_HILT;
  if(!PM_HasAnimation(e,anim)){finish("animation_missing");return;}
  shoving=pending==ArmedShove;armed_at=level.time;armed_until=level.time+650;armed_contact=false;armed_target=-1;
  armed_revision=load.revision;armed_weapon=ps.weapon;
  NPC_SetAnim(e,SETANIM_BOTH,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
  ps.saberMove=shoving?LS_HILT_BASH:LS_KICK_F;ps.weaponTime=650;next_action=level.time+850;
  finish("armed_started_K2_contact_pending");return;
 }
 const float units=mapping.data->units_per_metre;vec3_t velocity;VectorCopy(ps.velocity,velocity);
 if(pending!=DoubleJump){vec3_t angles={0,ps.viewangles[YAW],0},forward;AngleVectors(angles,forward,nullptr,nullptr);
  velocity[0]=forward[0]*4.f*units;velocity[1]=forward[1]*4.f*units;}
 if(pending!=DashAir)velocity[2]=std::min(5.f*units,KJA_VertReachUnits()>0?std::sqrt(2.f*ps.gravity*KJA_VertReachUnits()):0.f);
 kja_vec3 landing{};float flight=0;
 if(!path(e,velocity,landing,flight)){finish("no_walkable_trajectory");return;}
 if(KJA_MdcOwns() && pending==DashJump)cmd->upmove=0;
 if(!probe.probe_id){
  if(!++probe_serial)++probe_serial;probe.probe_id=probe_serial;probe.actor=k.actor;probe.epoch=k.epoch;probe.area=k.area;
  probe.session=k.session;probe.qpc=kja::now();probe.landing=landing;
  probe.origin={ps.origin[0]/units,ps.origin[1]/units,(ps.origin[2]+e->mins[2])/units};
  write(wire->ja,probe);return;
 }
 if(k.probe_id!=probe.probe_id)return;
 if(!k.probe_ok||!fresh(probe.qpc,kja::now(),kja::frequency())||kja_vert::distance2(landing,k.probe_point)>.0025f){finish("K2_landing_refused_or_changed");return;}
 if((pending==DashJump||pending==DashAir) && KJA_MdcOwns() &&
    ((pending==DashAir && k.jump_rank!=3) || !KJA_MdcDashCost(pending==DashAir))){finish("rank_or_stamina");return;}
 VectorCopy(velocity,ps.velocity);ps.groundEntityNum=ENTITYNUM_NONE;ps.pm_flags|=PMF_JUMPING;
 if(air_since<0)air_since=level.time;air_used=pending!=DashJump;guided=true;guide_x=velocity[0];guide_y=velocity[1];
 guided_until=level.time+int(flight*1000)+50;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
 if(KJA_MdcOwns() && (pending==DashJump||pending==DashAir))
     kja_md_game::CertifiedLaunch(e,pending==DashAir);
 next_action=level.time+300;finish("launched_K2_landing_certified");
}
}
bool KJA_MDMoveWallBounce(gentity_t* e,int saber){
 using namespace mdmove13s1_ja;
 if(!fresh(k.qpc,kja::now(),kja::frequency())||!(k.switches&Wall)||!context(e)||e->client->ps.saberInFlight||saber<0||saber>1)return false;
 kja_loadout l{};kja_get_loadout(&input,&l);const auto c=saber?l.left.weapon_class:l.right.weapon_class;
 return c==KJA_W_SABER||c==KJA_W_SHORT||c==KJA_W_STAFF;
}
bool KJA_MDMoveTimingEnabled(gentity_t* e){using namespace mdmove13s1_ja;
 // Blade growth is presentation: a roll, flinch or knockback must not change its sound clock.
 kja_loadout load{};kja_get_loadout(&input,&load);
 return e&&e->client&&e->s.number==0&&live&&!frozen&&kja::live(input)&&kja::fresh(input)&&
  !kja_script_blocked(&input)&&kja_valid_loadout(&load)&&load.player_id==k.actor&&
  fresh(k.qpc,kja::now(),kja::frequency())&&(k.switches&Timing)&&KJA_VertRankAuthorized(k.actor,k.epoch);}
bool KJA_MDMoveArmedActive(gentity_t* e){using namespace mdmove13s1_ja;
 kja_loadout load{};kja_get_loadout(&input,&load);
 return e&&e->client&&e->s.number==0&&armed_until>level.time&&context(e)&&
  load.revision==armed_revision&&e->client->ps.weapon==armed_weapon&&
  (e->client->ps.legsAnim==(shoving?BOTH_A7_HILT:BOTH_A7_KICK_F)||e->client->ps.torsoAnim==(shoving?BOTH_A7_HILT:BOTH_A7_KICK_F))&&
  fresh(k.qpc,kja::now(),kja::frequency())&&(k.switches&(shoving?Shove:Kick));}

uint32_t KJA_MDMoveArmedTag(gentity_t* e){using namespace mdmove13s1_ja;
 return KJA_MDMoveArmedActive(e)?ArmedToken|(shoving?ShoveToken:0u):0u;}
bool KJA_MDMoveContactAllowed(gentity_t* e,int target){return !KJA_MDMoveArmedActive(e)||
 mdmove13s1_ja::armed_target<0||mdmove13s1_ja::armed_target==target;}
void KJA_MDMoveContactSent(gentity_t* e,int target){if(KJA_MDMoveArmedActive(e))mdmove13s1_ja::armed_target=target;}

extern qboolean G_StandardHumanoid(gentity_t*);
namespace {
cvar_t* kungfuEnable=nullptr;
cvar_t* kungfuMode=nullptr;
int kungfuOverride() {
    if(!kungfuEnable) {
        kungfuEnable=gi.cvar("kja_kungfu01","1",CVAR_ARCHIVE);
        kungfuMode=gi.cvar("kja_kungfu01_mode","inherit",CVAR_ARCHIVE);
    }
    if(!Q_stricmp(kungfuMode->string,"inherit")) return 0;
    return -1;
}
uint32_t kungfuBits(const gentity_t* e) {
    using namespace mdmove13s1_ja;
    if(!e||e->s.number!=0||!e->inuse||!e->client||e->health<=0||
       !live||frozen||follow||e->client->ps.pm_type==PM_DEAD||!kja::fresh(input)||!kja::live(input)||
       input.combat_mode!=KJA_COMBAT_ACTION||kja_script_blocked(&input)||
       kja_classic::cursor(input)||kja_handoff_ja::moving()||
       kja_droid_ja::active||KJA_NpcHeld(e)||KJA_NpcFrozen(e)||KJA_RancorHeld(e)||
       KJA_CombatPlayerDead()||e->client->noclip||!G_StandardHumanoid(const_cast<gentity_t*>(e))) return 0;
    const auto cast=kja_get_throw(&input);
    if(kja_throw_busy(&cast)||KJA_GripGesture()||
       (!kja_input_ja02::state.drawn&&!(input.flags&KJA_K2_IN_COMBAT))) return 0;
    kungfuOverride();
    if(!kungfuEnable->integer||!k.session||
       !fresh(k.qpc,kja::now(),kja::frequency())) return 0;
    kja_loadout gear{};
    kja_get_loadout(&input,&gear);
    if(!kja_valid_loadout(&gear)||gear.player_id!=k.actor||
       input.player_owner!=KJA_OWNER_JA||!KJA_VertRankAuthorized(k.actor,k.epoch)||
       !kja_kungfu01::bareHands(gear.right.object_id,gear.left.object_id,
           gear.right.weapon_class,gear.left.weapon_class,KJA_ITEM_NONE)) return 0;
    return k.switches;
}
}
int KJA_KungFuTier(const gentity_t* e) {
    const auto bits=kungfuBits(e);
    static cvar_t* spec355=nullptr;if(!spec355)spec355=gi.cvar("kja_unarmspec355","1",CVAR_ARCHIVE);
    const int tier=bits?kja_kungfu01::gate(bits,true,kungfuOverride()):-1;
    return tier>=0&&spec355->integer?2:tier; // UNARMSPEC355: every bare-handed player has the kicks and grabs; the feats still shorten the punches
}
bool KJA_KungFuKick(const gentity_t* e) {
    return e&&e->client&&e->client->ps.weapon==WP_MELEE&&KJA_KungFuTier(e)>=1;
}
void KJA_KungFuMove(const gentity_t* e,const char* move,int anim) {
    const int tier=KJA_KungFuTier(e);
    if(tier<0) return;
    const auto& k=mdmove13s1_ja::k;
    static uint32_t lastActor=0, lastEpoch=0;
    static const char* lastMove=nullptr;
    static int lastAnim=-1, lastTime=0;
    if(k.actor==lastActor&&k.epoch==lastEpoch&&lastMove==move&&lastAnim==anim&&
       level.time>=lastTime&&level.time-lastTime<150) return;
    lastActor=k.actor;lastEpoch=k.epoch;lastMove=move;lastAnim=anim;lastTime=level.time;
    gi.Printf("KUNGFU01 tier=%d feats=0x%04x move=%s anim_or_move=%d actor=%08x\n",
              tier,kja_kungfu01::unpack(k.switches),move,anim,k.actor);
}
int KJA_KungFuPunchRecovery(const gentity_t* e,int stock) {
    const auto bits=kungfuBits(e);
    return (bits&kja_kungfu01::present)?kja_kungfu01::punchRecovery(stock,kja_kungfu01::unpack(bits)):stock;
}
