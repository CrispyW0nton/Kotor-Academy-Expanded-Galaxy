// Included in kja_cr02_game after world services. No native HP, automatic kill, visibility or deletion writes.
namespace r2 {
using namespace kja_r2;
inline Mapping map;inline Host host;inline Peer out;inline Settings cfg;inline bool on=false,holding=false;
inline uint32_t held_id=0,held_gen=0,held_serial=0,seen_event=0;inline int saved_pm=0,escape_next=0;
inline uint32_t held_host=0,held_area=0;
inline int launch_number=-1,launch_started=0;inline uint32_t launch_id=0,launch_gen=0,launch_event=0;
inline uint64_t last_host=0;inline bool event_air=false;
inline int slice_until=0,slice_next=0;inline bool slice_alternate=false;
inline bool slice_allowed(gentity_t* e){return e&&e->s.number==0&&e->client&&!playerHeld&&
 (host.flags&kja_og::SliceEnabled)&&e->client->ps.weapon==WP_SABER&&!e->client->ps.saberInFlight&&e->client->ps.SaberActive();}
inline gentity_t* entity(uint32_t id,uint32_t gen){
 if(id==glue.k2.player_id&&gen==glue.k2.player_generation){auto* e=&g_entities[0];return e->inuse&&e->client&&e->health>0?e:nullptr;}
 for(auto& s:slots)if(s.id==id&&s.generation==gen&&live(s)&&s.ent&&s.ent->client&&s.ent->health>0)return s.ent;
 return nullptr;
}
inline bool held(const gentity_t* e){return holding&&e&&e==entity(held_id,held_gen);}
inline void clear(const char* why="state_change"){
 if(holding&&kja_playfix12v::rancor_on())gi.Printf("PLAYFIX12V JA_unpin serial=%u reason=%s host=%u/%u area=%u/%u\n",held_serial,why,held_host,glue.k2.host_epoch,held_area,glue.k2.area_id);
 auto* e=held_host==glue.k2.host_epoch&&held_area==glue.k2.area_id?entity(held_id,held_gen):nullptr;if(holding&&e){auto& ps=e->client->ps;
  const int i=slotIndex(e);const bool native_hold=e->s.number==0?playerHeld:i>=0&&slots[i].held;
  if(!native_hold&&ps.pm_type==PM_FREEZE)ps.pm_type=static_cast<pmtype_t>(saved_pm);
  if(!native_hold){if(ps.legsAnim==BOTH_CHOKE1)ps.legsAnimTimer=0;if(ps.torsoAnim==BOTH_CHOKE1||slice_until>0)ps.torsoAnimTimer=0;
   if(host.flags&kja_og::HandCut){ps.pm_time=0;ps.pm_flags&=~PMF_TIME_KNOCKBACK;ps.saberMove=LS_READY;
    NPC_SetAnim(e,SETANIM_BOTH,BOTH_STAND1,SETANIM_FLAG_OVERRIDE);}}
  slice_until=0;
  VectorClear(ps.velocity);VectorClear(ps.moveDir);ps.groundEntityNum=ENTITYNUM_NONE;
 }
 holding=false;held_id=held_gen=held_serial=0;out.flags=Clear;
}
inline bool valid(uint64_t qpc,uint64_t freq){
 if(!on||host.version!=1||host.rows!=glue.T.hash||host.settings!=cfg.hash||host.host!=glue.k2.host_epoch||host.area!=glue.k2.area_id||
  !(host.flags&Enabled)||host.slot>=KJA_CR_SLOTS||!host.qpc||qpc<host.qpc||!freq||double(qpc-host.qpc)*1000.0/double(freq)>cfg.heartbeat_ms)return false;
 if(host.state!=Free&&host.state!=Releasing){const auto& g=glue.k2.grants[host.slot];
  if(g.object_id!=host.attacker||g.generation!=host.generation||g.owner_epoch!=host.epoch||g.state!=KJA_CR_G_ARMED)return false;}
 return true;
}
inline bool move(gentity_t* e,kja_vec3 feet){
 vec3_t to={feet.x*metres,feet.y*metres,feet.z*metres-e->mins[2]};trace_t tr;
 // The rancor proxy is intentionally excluded; terrain, architecture and playerclip still block the carried collider.
 gi.trace(&tr,e->client->ps.origin,e->mins,e->maxs,to,e->s.number,CONTENTS_SOLID|CONTENTS_TERRAIN|CONTENTS_PLAYERCLIP,G2_NOCOLLIDE,0);
 if(tr.startsolid||tr.allsolid||tr.fraction<1.f)return false;
 G_SetOrigin(e,to);VectorCopy(to,e->client->ps.origin);VectorCopy(to,e->currentOrigin);gi.linkentity(e);out.feet=feet;return true;
}
inline void apply_pose(gentity_t* e){
 auto& ps=e->client->ps;if(!holding)saved_pm=int(ps.pm_type);
 VectorClear(ps.velocity);VectorClear(ps.moveDir);ps.groundEntityNum=ENTITYNUM_NONE;ps.pm_type=PM_FREEZE;
 ps.saberBlocked=BLOCKED_NONE;ps.weaponTime=0;ps.forceJumpCharge=0;
 const bool slicing=slice_allowed(e)&&level.time<slice_until;
 if(slicing)ps.torsoAnimTimer=std::max(0,slice_until-level.time); // PM_FREEZE skips PM_DropTimers
 if(!slicing){ps.saberMove=LS_READY;slice_until=0;
  if(ps.legsAnim!=BOTH_CHOKE1||ps.torsoAnim!=BOTH_CHOKE1)NPC_SetAnim(e,SETANIM_BOTH,BOTH_CHOKE1,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
  ps.torsoAnimTimer=std::max(100,ps.torsoAnimTimer);}
 ps.legsAnimTimer=std::max(100,ps.legsAnimTimer);
}
inline void launch(){
 if(!host.event||host.event==seen_event)return;seen_event=host.event;
 auto* e=entity(host.event_target,host.event_gen);if(!e)return;
 if(held(e))clear();auto& ps=e->client->ps;
 // Short clearance sweep before giving velocity; no teleport through an obstacle.
 vec3_t to;VectorCopy(ps.origin,to);const float d=std::max(1.f,std::sqrt(host.event_velocity.x*host.event_velocity.x+host.event_velocity.y*host.event_velocity.y));
 to[0]+=host.event_velocity.x/d*cfg.release_clearance_m*metres;to[1]+=host.event_velocity.y/d*cfg.release_clearance_m*metres;trace_t tr;
 gi.trace(&tr,ps.origin,e->mins,e->maxs,to,e->s.number,CONTENTS_SOLID|CONTENTS_TERRAIN|CONTENTS_PLAYERCLIP,G2_NOCOLLIDE,0);
 if(tr.startsolid||tr.allsolid||tr.fraction<.1f){out.event=host.event;out.event_flags=Landed;return;}
 ps.velocity[0]=host.event_velocity.x*metres*tr.fraction;ps.velocity[1]=host.event_velocity.y*metres*tr.fraction;ps.velocity[2]=host.event_velocity.z*metres;
 ps.groundEntityNum=ENTITYNUM_NONE;ps.pm_flags|=PMF_TIME_KNOCKBACK;ps.pm_time=int(cfg.launch_lock_ms);
 launch_number=e->s.number;launch_id=host.event_target;launch_gen=host.event_gen;launch_event=host.event;launch_started=level.time;event_air=false;
 gi.Printf("RANCOR02 launch event=%u victim=%08x kind=%u damage=0\n",host.event,host.event_target,host.event_kind);
}
inline void init(const std::string& text){
 clear();on=false;bool present=false;for(const auto& s:kja_cr02::parse_ini(text))if(s.name=="rancor02")present=true;
 if(!present)return;std::string err;if(!parse(text,glue.T,cfg,err)){gi.Printf("RANCOR02 JA refused %s\n",err.c_str());return;}
 gi.Printf("OBERONGRAB JA source_v001 counter_input=host_flag torso=owned native_hold=authoritative\n");
 out=Peer{};out.session=uint32_t(GetCurrentProcessId())^uint32_t(kja_cr_win::now());if(!out.session)out.session=1;on=true;
 gi.Printf("RANCOR02 JA source_v001 settings=%08x held=BOTH_CHOKE1 escape=K2_roll force=native\n",cfg.hash);
}
inline void frame(bool usable,uint64_t qpc,uint64_t freq){
 if(!on)return;if(!map.open()){clear();return;}Host h{};if(kja_cr_win::read(map.data->k2,h))host=h;
 out.qpc=qpc;out.rows=glue.T.hash;out.settings=cfg.hash;out.host=glue.k2.host_epoch;out.area=glue.k2.area_id;
 out.serial=host.serial;out.attacker=host.attacker;out.target=host.target;out.target_gen=host.target_gen;
 if(!valid(qpc,freq)||(!usable&&!(host.flags&Paused))){clear("host_invalid_or_npc_unusable");launch_number=-1;}
 else if(host.flags&Paused){if(host.state==Free||host.state==Releasing||held_serial!=host.serial)clear();}
 else{
  const bool wants=host.state!=Free&&host.state!=Releasing;
  if(holding&&(!wants||held_serial!=host.serial||held_id!=host.target||held_gen!=host.target_gen))clear();
  if(wants){auto* e=entity(host.target,host.target_gen);
   if(!e||!move(e,host.feet)){clear(e?"world_carry_trace":"target_not_live");}
   else{apply_pose(e);holding=true;held_id=host.target;held_gen=host.target_gen;held_serial=host.serial;held_host=host.host;held_area=host.area;out.flags=Pinned;}
  }else clear();
  launch();
  if(launch_number>=0){auto* e=entity(launch_id,launch_gen);
   if(!e||e->s.number!=launch_number||level.time<launch_started){launch_number=-1;}
   else{auto& ps=e->client->ps;if(ps.groundEntityNum==ENTITYNUM_NONE)event_air=true;
    if(event_air&&ps.groundEntityNum!=ENTITYNUM_NONE){out.event=launch_event;out.event_flags=Landed;launch_number=-1;}
    else if(level.time-launch_started>int(cfg.landing_timeout_ms))launch_number=-1;
   }
  }
 }
 kja_cr_win::write(map.data->ja,out);
}
inline void cmd(gentity_t* e,usercmd_t* cmd){
 if(!cmd||!held(e))return;
 if(!valid(kja_cr_win::now(),kja_cr_win::frequency())){clear();return;}
 if((cmd->buttons&BUTTON_ATTACK)&&level.time>=escape_next){++out.escape_seq;if(!out.escape_seq)++out.escape_seq;escape_next=level.time+int(cfg.escape_attack_gap_ms);}
 // PM_FREEZE skips PM_Weapon, so own only the attack torso while the hand carries the legs.
 if((cmd->buttons&BUTTON_ATTACK)&&slice_allowed(e)&&level.time>=slice_next){
  const auto move=slice_alternate?LS_A_BR2TL:LS_A_T2B;slice_alternate=!slice_alternate;
  NPC_SetAnim(e,SETANIM_TORSO,saberMoveData[move].animToUse,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
  if(e->client->ps.torsoAnim==saberMoveData[move].animToUse){e->client->ps.saberMove=move;
   slice_until=level.time+std::max(100,e->client->ps.torsoAnimTimer);slice_next=slice_until+50;}
 }
 // Force buttons and selected power are preserved: the existing K2 FP/save route decides escape powers.
 cmd->forwardmove=cmd->rightmove=cmd->upmove=0;cmd->buttons&=BUTTON_USE_FORCE|BUTTON_FORCEGRIP|BUTTON_FORCE_LIGHTNING|BUTTON_FORCE_DRAIN;
 apply_pose(e);
}
inline void close(){clear();if(map.data){out.qpc=kja_cr_win::now();out.flags=Clear;kja_cr_win::write(map.data->ja,out);}map.close();on=false;launch_number=-1;}
} // namespace r2
