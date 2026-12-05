#if defined(KJA_K1_CAMPAIGN)
// GPL-2.0-only. Included only by the effective kja_game.cpp TU.
#include "console01_wire_CONSOLE01_v001.h"
namespace kja_console_ja {
namespace W=kja_console_wire;
static W::Channel channel;
static W::Request lease{};
static W::Response result{};
static bool ownNoclip=false,oldNoclip=false;
static constexpr uint32_t HeldNoclip=2;
static int ranks[NUM_FORCE_POWERS],saved[NUM_FORCE_POWERS],written[NUM_FORCE_POWERS];
static bool ready=false,applied=false;static int savedKnown=0;
static void init(){if(!ready){for(auto& r:ranks)r=-1;ready=true;}}
static void restore(gentity_t* e){
 if(!applied||!e||!e->client)return;auto& ps=e->client->ps;
 for(int i=0;i<NUM_FORCE_POWERS;++i)if(written[i]>=0&&ps.forcePowerLevel[i]==written[i]){
   ps.forcePowerLevel[i]=saved[i];ps.forcePowersKnown=(ps.forcePowersKnown&~(1<<i))|(savedKnown&(1<<i));}
 applied=false;
}
static void release(gentity_t* e){
 restore(e);if(ownNoclip&&e&&e->client){e->client->noclip=oldNoclip;VectorClear(e->client->ps.velocity);}
 ownNoclip=false;init();for(auto& r:ranks)r=-1;
}
static bool valid(const W::Request& r,const kja_k2_block& in){
 if(!r.enabled||!r.requested||!W::fresh(r.qpc)||!kja::fresh(in)||!g_entities[0].client
     ||g_entities[0].health<=0||strncmp(r.module,in.module_name,32))return false;
 kja_loadout l{};kja_get_loadout(&in,&l);
 if(kja_valid_loadout(&l))return r.actor==l.player_id;
 // Modal snapshots can omit equipment. Only an existing same-world lease may survive them.
 return r.enabled==HeldNoclip&&ownNoclip&&W::scope(lease,r)&&kja_script_blocked(&in);
}
static bool exitClear(gentity_t* e,float scale){
 trace_t t;gi.trace(&t,e->client->ps.origin,e->mins,e->maxs,e->client->ps.origin,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
 if(t.startsolid||t.allsolid)return false;
 vec3_t down;VectorCopy(e->client->ps.origin,down);down[2]-=.12f*scale;
 gi.trace(&t,e->client->ps.origin,e->mins,e->maxs,down,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
 return !t.startsolid&&!t.allsolid&&t.fraction<1&&t.plane.normal[2]>.7f;
}
// NOCLIP49 (director Nov 30 2026: "can you make noclip automatically put you on the ground when trying to toggle it off instead of
// asking you to move to the ground?"): K2 sends the landing point it found on its walkmesh; the player is put there, settled on this
// side's floor with his own box (from a little above the K2 floor down to 1.5 m below it), and noclip ends.
static bool land(gentity_t* e,const W::Request& r,float scale){
 float x=0,y=0,z=0;if(!e||!e->client||!mapping.data||!W::unpack_landing(r.a,r.b,x,y,z))return false;
 vec3_t at={x*scale,y*scale,z*scale+mapping.data->feet_offset_units},top,bottom;trace_t t;
 for(int lift=0;lift<=4;++lift){
   VectorCopy(at,top);top[2]+=(.25f+.5f*lift)*scale;VectorCopy(at,bottom);bottom[2]-=1.5f*scale;
   gi.trace(&t,top,e->mins,e->maxs,bottom,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
   if(t.startsolid||t.allsolid||t.fraction>=1||t.plane.normal[2]<=.7f)continue;
   playerState_t& ps=e->client->ps;gi.unlinkentity(e);
   VectorCopy(t.endpos,ps.origin);ps.groundEntityNum=ENTITYNUM_NONE;VectorCopy(ps.origin,e->currentOrigin);VectorClear(ps.velocity);
   ps.forceJumpZStart=0;ps.pm_time=0;ps.pm_flags&=~(PMF_TIME_KNOCKBACK|PMF_JUMP_HELD);
   PlayerStateToEntityState(&ps,&e->s);gi.linkentity(e);return true;
 }
 return false;
}
static void pulse(const kja_k2_block& in,float scale){
 init();auto* e=&g_entities[0];const bool opening=!channel.data;if(!channel.open(false)){release(e);return;}
 W::Request r{};if(!W::read(channel.data->k2,r))return;
 if(!valid(r,in)){release(e);if(!W::fresh(r.qpc))channel.close();return;}
 if(!W::scope(lease,r)){
   release(e);lease=r;result={};result.session=r.session;
   result.actor=r.actor;result.area=r.area;result.epoch=r.epoch;
 }
 if(opening){result.serial=r.serial;result.actor=r.actor;result.area=r.area;result.epoch=r.epoch;result.code=W::Refused;} // never replay a pending command after a JA restart
 lease=r; // refresh the level/noclip lease even when there is no new command
 if(r.enabled!=HeldNoclip&&r.serial&&r.serial!=result.serial){
   result={};result.session=r.session;result.serial=r.serial;result.actor=r.actor;result.area=r.area;result.epoch=r.epoch;
   result.code=W::Refused;
   const auto script=kja_get_script(&in);
   const bool safe=script.tag==KJA_SCRIPT_TAG&&(script.reason==KJA_SCRIPT_NONE||script.reason==KJA_SCRIPT_GUI||script.reason==KJA_SCRIPT_PAUSE||script.reason==KJA_SCRIPT_RESUME);
   if(safe&&r.qpc>=in.qpc&&W::executable(r))switch(r.op){
   case W::Noclip:
     if(!ownNoclip){oldNoclip=e->client->noclip!=0;e->client->noclip=qtrue;ownNoclip=true;result.code=W::Ok;}
     else if(exitClear(e,scale)){e->client->noclip=oldNoclip;ownNoclip=false;VectorClear(e->client->ps.velocity);result.code=W::Ok;}
     else if(land(e,r,scale)){e->client->noclip=oldNoclip;ownNoclip=false;result.code=W::Ok;} // NOCLIP49
     else result.code=W::UnsafeExit;
     break;
   case W::Kill:{
     // Same camera ray the crosshair represents; first solid hit wins, never an angular nearest-NPC search.
     // CAM01/CAM02/FPV05 can adjust the exported camera after cg.refdef. Use the last camera K2 actually received.
     kja_ja_block camera{};
     if(!mapping.data||!W::read(mapping.data->ja,camera)||!W::fresh(camera.qpc)||!kja::finite(camera.cam_pos_k2)||!kja::finite(camera.cam_forward))break;
     vec3_t start={camera.cam_pos_k2.x*scale,camera.cam_pos_k2.y*scale,camera.cam_pos_k2.z*scale};
     vec3_t direction={camera.cam_forward.x,camera.cam_forward.y,camera.cam_forward.z},end;
     if(VectorNormalize(direction)<.5f)break;
     VectorMA(start,4096.f,direction,end);trace_t t;
     gi.trace(&t,start,nullptr,nullptr,end,0,MASK_SHOT,G2_NOCOLLIDE,0);
     result.code=W::NoTarget;
     if(!t.startsolid&&!t.allsolid&&t.entityNum>0&&t.entityNum<ENTITYNUM_WORLD){
       auto* hit=&g_entities[t.entityNum];uint32_t id=0,gen=0;
       if(hit->inuse&&hit->client&&hit->health>0&&KJA_CompIdentity(hit,id,gen)&&id!=r.actor){
         result.target=id;result.generation=gen;result.code=W::Target;}
     }break;}
   case W::SetForce:
     if(r.a==-2){restore(e);for(auto& x:ranks)x=-1;result.code=W::Ok;}
     else if(r.b>=0&&r.b<=3&&r.a>=-1&&r.a<NUM_FORCE_POWERS){
       for(int i=0;i<NUM_FORCE_POWERS;++i)if(r.a==-1||r.a==i){if(!r.b)WP_ForcePowerStop(e,forcePowers_t(i));ranks[i]=r.b;}result.code=W::Ok;}
     break;
   default:break;}
   gi.Printf("CONSOLE01 JA serial=%u op=%u result=%d actor=%08x target=%08x generation=%u noclip=%d\n",r.serial,r.op,result.code,r.actor,result.target,result.generation,int(ownNoclip));
 }
 result.qpc=W::now();result.noclip=ownNoclip;
 VectorCopy(e->client->ps.origin,result.origin);W::write(channel.data->ja,result);
}
static void apply(gentity_t* e){
 if(!ready||!e||!e->client||!W::fresh(lease.qpc))return;
 auto& ps=e->client->ps;savedKnown=ps.forcePowersKnown;
 for(int i=0;i<NUM_FORCE_POWERS;++i){written[i]=-1;if(ranks[i]<0)continue;
   saved[i]=ps.forcePowerLevel[i];written[i]=ranks[i];ps.forcePowerLevel[i]=ranks[i];
   if(ranks[i])ps.forcePowersKnown|=1<<i;else ps.forcePowersKnown&=~(1<<i);applied=true;}
}
}
#else
// GPL-2.0-only. Included only by the effective kja_game.cpp TU.
#include "console01_wire_CONSOLE01_v001.h"
namespace kja_console_ja {
namespace W=kja_console_wire;
static W::Channel channel;
static W::Request lease{};
static W::Response result{};
static bool ownNoclip=false,oldNoclip=false;
static int ranks[NUM_FORCE_POWERS],saved[NUM_FORCE_POWERS],written[NUM_FORCE_POWERS];
static bool ready=false,applied=false;static int savedKnown=0;
static void init(){if(!ready){for(auto& r:ranks)r=-1;ready=true;}}
static void restore(gentity_t* e){
 if(!applied||!e||!e->client)return;auto& ps=e->client->ps;
 for(int i=0;i<NUM_FORCE_POWERS;++i)if(written[i]>=0&&ps.forcePowerLevel[i]==written[i]){
   ps.forcePowerLevel[i]=saved[i];ps.forcePowersKnown=(ps.forcePowersKnown&~(1<<i))|(savedKnown&(1<<i));}
 applied=false;
}
static void release(gentity_t* e){
 restore(e);if(ownNoclip&&e&&e->client){e->client->noclip=oldNoclip;VectorClear(e->client->ps.velocity);}
 ownNoclip=false;init();for(auto& r:ranks)r=-1;
}
static bool valid(const W::Request& r,const kja_k2_block& in){
 kja_loadout l{};kja_get_loadout(&in,&l);
 return r.enabled&&r.requested&&W::fresh(r.qpc)&&kja::fresh(in)&&kja_valid_loadout(&l)
   &&r.actor==l.player_id&&!strncmp(r.module,in.module_name,32)&&g_entities[0].client&&g_entities[0].health>0;
}
static bool exitClear(gentity_t* e,float scale){
 trace_t t;gi.trace(&t,e->client->ps.origin,e->mins,e->maxs,e->client->ps.origin,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
 if(t.startsolid||t.allsolid)return false;
 vec3_t down;VectorCopy(e->client->ps.origin,down);down[2]-=.12f*scale;
 gi.trace(&t,e->client->ps.origin,e->mins,e->maxs,down,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
 return !t.startsolid&&!t.allsolid&&t.fraction<1&&t.plane.normal[2]>.7f;
}
// NOCLIP49 (director Nov 30 2026: "can you make noclip automatically put you on the ground when trying to toggle it off instead of
// asking you to move to the ground?"): K2 sends the landing point it found on its walkmesh; the player is put there, settled on this
// side's floor with his own box (from a little above the K2 floor down to 1.5 m below it), and noclip ends.
static bool land(gentity_t* e,const W::Request& r,float scale){
 float x=0,y=0,z=0;if(!e||!e->client||!mapping.data||!W::unpack_landing(r.a,r.b,x,y,z))return false;
 vec3_t at={x*scale,y*scale,z*scale+mapping.data->feet_offset_units},top,bottom;trace_t t;
 for(int lift=0;lift<=4;++lift){
   VectorCopy(at,top);top[2]+=(.25f+.5f*lift)*scale;VectorCopy(at,bottom);bottom[2]-=1.5f*scale;
   gi.trace(&t,top,e->mins,e->maxs,bottom,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
   if(t.startsolid||t.allsolid||t.fraction>=1||t.plane.normal[2]<=.7f)continue;
   playerState_t& ps=e->client->ps;gi.unlinkentity(e);
   VectorCopy(t.endpos,ps.origin);ps.groundEntityNum=ENTITYNUM_NONE;VectorCopy(ps.origin,e->currentOrigin);VectorClear(ps.velocity);
   ps.forceJumpZStart=0;ps.pm_time=0;ps.pm_flags&=~(PMF_TIME_KNOCKBACK|PMF_JUMP_HELD);
   PlayerStateToEntityState(&ps,&e->s);gi.linkentity(e);return true;
 }
 return false;
}
static void pulse(const kja_k2_block& in,float scale){
 init();auto* e=&g_entities[0];const bool opening=!channel.data;if(!channel.open(false)){release(e);return;}
 W::Request r{};if(!W::read(channel.data->k2,r))return;
 if(!valid(r,in)){release(e);if(!W::fresh(r.qpc))channel.close();return;}
 if(!W::scope(lease,r)){release(e);lease=r;result={};result.session=r.session;}
 if(opening){result.serial=r.serial;result.actor=r.actor;result.area=r.area;result.epoch=r.epoch;result.code=W::Refused;} // never replay a pending command after a JA restart
 lease=r; // refresh the level/noclip lease even when there is no new command
 if(r.serial&&r.serial!=result.serial){
   result={};result.session=r.session;result.serial=r.serial;result.actor=r.actor;result.area=r.area;result.epoch=r.epoch;
   result.code=W::Refused;
   const auto script=kja_get_script(&in);
   const bool safe=script.tag==KJA_SCRIPT_TAG&&(script.reason==KJA_SCRIPT_NONE||script.reason==KJA_SCRIPT_GUI||script.reason==KJA_SCRIPT_PAUSE||script.reason==KJA_SCRIPT_RESUME);
   if(safe&&r.qpc>=in.qpc&&W::executable(r))switch(r.op){
   case W::Noclip:
     if(!ownNoclip){oldNoclip=e->client->noclip!=0;e->client->noclip=qtrue;ownNoclip=true;result.code=W::Ok;}
     else if(exitClear(e,scale)){e->client->noclip=oldNoclip;ownNoclip=false;VectorClear(e->client->ps.velocity);result.code=W::Ok;}
     else if(land(e,r,scale)){e->client->noclip=oldNoclip;ownNoclip=false;result.code=W::Ok;} // NOCLIP49
     else result.code=W::UnsafeExit;
     break;
   case W::Kill:{
     // Same camera ray the crosshair represents; first solid hit wins, never an angular nearest-NPC search.
     // CAM01/CAM02/FPV05 can adjust the exported camera after cg.refdef. Use the last camera K2 actually received.
     kja_ja_block camera{};
     if(!mapping.data||!W::read(mapping.data->ja,camera)||!W::fresh(camera.qpc)||!kja::finite(camera.cam_pos_k2)||!kja::finite(camera.cam_forward))break;
     vec3_t start={camera.cam_pos_k2.x*scale,camera.cam_pos_k2.y*scale,camera.cam_pos_k2.z*scale};
     vec3_t direction={camera.cam_forward.x,camera.cam_forward.y,camera.cam_forward.z},end;
     if(VectorNormalize(direction)<.5f)break;
     VectorMA(start,4096.f,direction,end);trace_t t;
     gi.trace(&t,start,nullptr,nullptr,end,0,MASK_SHOT,G2_NOCOLLIDE,0);
     result.code=W::NoTarget;
     if(!t.startsolid&&!t.allsolid&&t.entityNum>0&&t.entityNum<ENTITYNUM_WORLD){
       auto* hit=&g_entities[t.entityNum];uint32_t id=0,gen=0;
       if(hit->inuse&&hit->client&&hit->health>0&&KJA_CompIdentity(hit,id,gen)&&id!=r.actor){
         result.target=id;result.generation=gen;result.code=W::Target;}
     }break;}
   case W::SetForce:
     if(r.a==-2){restore(e);for(auto& x:ranks)x=-1;result.code=W::Ok;}
     else if(r.b>=0&&r.b<=3&&r.a>=-1&&r.a<NUM_FORCE_POWERS){
       for(int i=0;i<NUM_FORCE_POWERS;++i)if(r.a==-1||r.a==i){if(!r.b)WP_ForcePowerStop(e,forcePowers_t(i));ranks[i]=r.b;}result.code=W::Ok;}
     break;
   default:break;}
   gi.Printf("CONSOLE01 JA serial=%u op=%u result=%d actor=%08x target=%08x generation=%u noclip=%d\n",r.serial,r.op,result.code,r.actor,result.target,result.generation,int(ownNoclip));
 }
 result.qpc=W::now();result.noclip=ownNoclip;
 VectorCopy(e->client->ps.origin,result.origin);W::write(channel.data->ja,result);
}
static void apply(gentity_t* e){
 if(!ready||!e||!e->client||!W::fresh(lease.qpc))return;
 auto& ps=e->client->ps;savedKnown=ps.forcePowersKnown;
 for(int i=0;i<NUM_FORCE_POWERS;++i){written[i]=-1;if(ranks[i]<0)continue;
   saved[i]=ps.forcePowerLevel[i];written[i]=ranks[i];ps.forcePowerLevel[i]=ranks[i];
   if(ranks[i])ps.forcePowersKnown|=1<<i;else ps.forcePowersKnown&=~(1<<i);applied=true;}
}
}
#endif
