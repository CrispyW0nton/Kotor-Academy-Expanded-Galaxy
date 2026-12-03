// GPL-2.0-only. Included after KNOCK01, before FORCEPWR13J.
#include "pushdist_policy_PUSHDIST13P_v001.h"
struct Push13State { kja_push13::Flight f; kja_push13::Corridor corridor; uint32_t host=0,id=0,gen=0,owner=0;
 uint64_t effect=0; unsigned kind=0; int entity=-1,last=0;bool acknowledged=false,stopLogged=false,reported=false,clipLogged=false,jet=false; int deadline=0; };
Push13State push13state[8]{};
cvar_t *push13cv=nullptr,*push13push=nullptr,*push13wave=nullptr;
unsigned push13started=0,push13landed=0,push13clipped=0,push13refused=0;
void push13Config(){if(push13cv)return;
 push13cv=gi.cvar("kja_pushdist13p","1",CVAR_ARCHIVE);
 push13push=gi.cvar("kja_push48_push_m","6",CVAR_ARCHIVE); // PUSH48: new names, the old cvars are archived at 4 / 7 in existing configs
 push13wave=gi.cvar("kja_push48_wave_m","10",CVAR_ARCHIVE);
 gi.Printf("PUSHDIST13P config enabled=%d push_m=%.2f wave_m=%.2f air=OpenJK_G_Throw walkmesh=corridor\n",push13cv->integer,double(push13push->value),double(push13wave->value));
}
bool push13Flying(const gentity_t* e){if(!e)return false;for(auto& s:push13state)
 if((s.f.active||(s.f.landed&&!s.acknowledged))&&s.entity==e->s.number&&s.host==k2.host_epoch)return true;return false;}
struct Push13Env {
 gentity_t* e;
 bool sweep(kja_push13::V a,kja_push13::V b,kja_push13::V& out,kja_push13::V& n){
  vec3_t from={a.x*metres,a.y*metres,a.z*metres-e->mins[2]},to={b.x*metres,b.y*metres,b.z*metres-e->mins[2]};
  trace_t t;gi.trace(&t,from,e->mins,e->maxs,to,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
  out=a;n={};if(t.startsolid||t.allsolid)return false;
  if(t.fraction<1.f){const float skin=std::max(0.f,t.fraction-.002f);out=kja_push13::add(a,kja_push13::mul(kja_push13::sub(b,a),skin));
   n={t.plane.normal[0],t.plane.normal[1],t.plane.normal[2]};return false;}
  out=b;return true;
 }
 bool free(kja_push13::V p){kja_push13::V out,n;return sweep(p,p,out,n);}
 void commit(const kja_push13::Flight& f){
  vec3_t at={f.at.x*metres,f.at.y*metres,f.at.z*metres-e->mins[2]};
  G_SetOrigin(e,at);VectorCopy(at,e->client->ps.origin);VectorCopy(at,e->currentOrigin);
  e->client->ps.velocity[0]=f.velocity.x*metres;e->client->ps.velocity[1]=f.velocity.y*metres;e->client->ps.velocity[2]=f.velocity.z*metres;
  e->client->ps.groundEntityNum=f.landed?ENTITYNUM_WORLD:ENTITYNUM_NONE;gi.linkentity(e);
 }
};
void push13Status(){unsigned active=0;for(const auto& s:push13state)if(s.f.active||(s.f.landed&&!s.acknowledged))++active;gi.Printf("PUSHDIST13P status started=%u landed=%u clipped=%u refused=%u active=%u\n",push13started,push13landed,push13clipped,push13refused,active);}
void push13Tick(gentity_t* e,unsigned i){auto& s=push13state[i];if(!s.f.active&&!s.f.landed)return;
 const bool key=s.host==k2.host_epoch&&s.entity==e->s.number&&e->health>0&&
  (i==7?s.id==k2.player_id:slots[i].id==s.id&&slots[i].generation==s.gen&&slots[i].epoch==s.owner);
 if(!key){s={};return;}
 // Soft stops freeze this owned flight. Do not accrue a large catch-up step during pause or stale transport.
 const int elapsed=level.time-s.last;s.last=level.time;
 if(!usable||!force13host.enabled||!kja_npc::fresh(force13host.qpc,kja_npc::now(),kja_npc::frequency())||elapsed<=0)return;
 const auto& r=force13host.records[i];
 if(s.jet && (level.time>s.deadline || r.effect!=s.effect || r.target!=s.id)){
  KJA_JetstateEndControl(e,KJA_JetControl::Push,s.effect,false);s={};return;
 }
 if(r.effect!=s.effect||r.target!=s.id)return;
 if(s.jet)KJA_JetstateKeepControl(e,KJA_JetControl::Push,s.effect);
 if(r.transport_landed){if(!s.acknowledged){s.acknowledged=true;++push13landed;if(s.f.clipped)++push13clipped;
  gi.Printf("PUSHDIST13P throw victim=%08x power=%s dist_m=%.3f landed=1 clipped=%d effect=%llu\n",s.id,s.kind==kja_forcepwr13_wire::Wave?"wave":"push",double(kja_push13::xy(kja_push13::sub(s.f.at,s.f.start))),int(s.f.clipped),s.effect);push13Status();
  if(s.jet)KJA_JetstateEndControl(e,KJA_JetControl::Push,s.effect,false);}return;}
 if(r.transport_stop){s.f.velocity.x=s.f.velocity.y=0;s.f.clipped=true;
  if(!s.stopLogged){s.stopLogged=true;gi.Printf("PUSHDIST13P landing_wait victim=%08x reason=k2_transport_refused\n",s.id);push13Status();}}
 e->client->ps.legsAnimTimer=std::max(0,e->client->ps.legsAnimTimer-elapsed);
 e->client->ps.torsoAnimTimer=std::max(0,e->client->ps.torsoAnimTimer-elapsed);
 Push13Env env{e};kja_push13::step(s.f,s.corridor,std::min(.25f,float(elapsed)*.001f),g_gravity->value/metres,env);env.commit(s.f);
 if(s.f.landed&&!s.reported){kja_forcepwr13_wire::Landing l{};l.epoch=s.host;l.id=s.id;l.gen=s.gen;l.owner=s.owner;l.phase=2;l.effect=s.effect;l.feet[0]=s.f.at.x;l.feet[1]=s.f.at.y;l.feet[2]=s.f.at.z;
  kja_forcepwr13_wire::publish_landing(force13map.data,i,l);s.reported=true;}
 if(s.f.clipped&&!s.clipLogged){s.clipLogged=true;
  gi.Printf("PUSHDIST13P throw victim=%08x power=%s dist_m=%.3f landed=0 clipped=1 effect=%llu\n",s.id,s.kind==kja_forcepwr13_wire::Wave?"wave":"push",double(kja_push13::xy(kja_push13::sub(s.f.at,s.f.start))),s.effect);push13Status();}
 if(auto* l=knock01Lease(e)){if(!s.acknowledged)l->until=std::max(l->until,level.time+100);knock01Hold(e);}

}
bool push13Begin(gentity_t* e,unsigned i,const kja_forcepwr13_wire::Record& r){
 push13Config();if(!push13cv->integer||!force13host.pushdist)return false;
 auto refuse=[&](const char* why){++push13refused;gi.Printf("PUSHDIST13P refused victim=%08x power=%u reason=%s\n",r.target,r.kind,why);push13Status();return true;};
 if(!r.corridor.count||r.corridor.count>kja_push13::Samples)return refuse("k2_walkmesh_or_crowd");
 if(e->flags&FL_NO_KNOCKBACK)return refuse("no_knockback");
 if(e->client->NPC_class==CLASS_ATST||e->client->NPC_class==CLASS_RANCOR||e->client->NPC_class==CLASS_SAND_CREATURE)return refuse("jka_large_body_immunity");
 if(push13state[i].f.active)return refuse("flight_busy");
 auto& ps=e->client->ps;
 if(!std::isfinite(ps.velocity[0])||!std::isfinite(ps.velocity[1])||!std::isfinite(ps.velocity[2])||!std::isfinite(g_gravity->value)||g_gravity->value<=0)return refuse("invalid_velocity_or_gravity");
 Push13State s;s.host=k2.host_epoch;s.id=r.target;s.gen=r.generation;s.owner=r.owner;s.effect=r.effect;s.kind=r.kind;s.entity=e->s.number;s.last=level.time;s.corridor=r.corridor;s.jet=(r.padding&0x80000000u)!=0;s.deadline=level.time+3200;
 s.f.at={ps.origin[0]/metres,ps.origin[1]/metres,(ps.origin[2]+e->mins[2])/metres};s.f.start=s.f.at;
 float floor=0;if(!kja_push13::support(s.corridor,s.f.at,floor))return refuse("start_outside_k2_corridor");
 const bool air=ps.groundEntityNum==ENTITYNUM_NONE&&s.f.at.z-floor>.10f;
 vec3_t dir={r.direction[0],r.direction[1],r.direction[2]};float separation=r.separation_m*metres;
 gentity_t* caster=r.caster==k2.player_id?&g_entities[0]:nullptr;
 if(!caster)for(auto& body:slots)if(body.id==r.caster&&live(body)){caster=body.ent;break;}
 if(!s.jet&&caster&&caster!=e){VectorSubtract(e->currentOrigin,caster->currentOrigin,dir);separation=VectorNormalize(dir);}
 if(!air||s.jet)dir[2]=0; // the approved aircraft response sends the body away with gravity
 if(!std::isfinite(dir[0])||!std::isfinite(dir[1])||!std::isfinite(dir[2])||VectorNormalize(dir)<.9f)return refuse("invalid_direction");
 float desired=r.kind==kja_forcepwr13_wire::Wave?push13wave->value:push13push->value;
 if(!std::isfinite(desired)||desired<.5f||desired>12.f)desired=r.kind==kja_forcepwr13_wire::Wave?10.f:6.f;
 const auto* d13=i<KJA_NPC_SLOTS?droid13Profile(slots[i].grant):nullptr;
 if(d13){desired=kja_d13::push_distance(*d13,desired);
  gi.Printf("DROIDAI13S npc=%08x profile=%s tier=%u reason=push_weight power=%s scale=%.3f desired_m=%.3f saves=k2\n",r.target,d13->name,kja_d13::tier_word(slots[i].grant.reserved[2]),r.kind==kja_forcepwr13_wire::Wave?"wave":"push",double(d13->push_scale),double(desired));}
 // PUSH48: fit the arc to the safe corridor (plus 2 m of carry into its end), so a short corridor gives a lower, shorter throw
 // instead of a long one that is cut off in the air.
 {const float room=float(r.corridor.count-1)*kja_push13::Spacing+2.f;if(desired>room)desired=std::max(.5f,room);}
 const float strength=air?kja_push13::air_strength(r.kind==kja_forcepwr13_wire::Wave?3:1,separation)*(d13?std::sqrt(d13->push_scale):1.f):kja_push13::ground_strength(desired,metres,g_gravity->value,g_knockback->value);
 if(!std::isfinite(strength)||strength<=0||strength>2000)return refuse("invalid_physics");
 vec3_t before;VectorCopy(ps.velocity,before);if(s.jet)ps.velocity[0]=ps.velocity[1]=0.f;
 G_Throw(e,dir,strength);
 if(s.jet && (!std::isfinite(ps.velocity[0]*dir[0]+ps.velocity[1]*dir[1]) ||
    ps.velocity[0]*dir[0]+ps.velocity[1]*dir[1]<=0.f)){
  VectorCopy(before,ps.velocity);return refuse("no_away_velocity");
 }
 const uint32_t row=r.padding&0x7fffffffu;
 const bool repulse=r.kind==kja_forcepwr13_wire::Wave&&r.caster==k2.player_id&&(row==304||row==305);
 if(repulse){
  // Scale the horizontal impulse only. Keep incoming motion, grounded lift and knockdown clocks.
  for(int axis=0;axis<2;++axis){
   const float baseline=s.jet?0.f:before[axis];
   ps.velocity[axis]=baseline+1.2f*(ps.velocity[axis]-baseline);
  }
  gi.Printf("POWERSET147 peer_repulse spell=%u victim=%08x effect=%llu scale_xy=1.20 air=%d\n",row,r.target,
     static_cast<unsigned long long>(r.effect),int(air));
 }
 if(!air&&!s.jet&&ps.velocity[2]<strength)ps.velocity[2]=strength; // OpenJK ForceThrow's grounded lift
 if(DistanceSquared(before,ps.velocity)<.01f)return refuse("jka_throw_refused");
 if(s.jet){ps.velocity[2]=std::min(0.f,ps.velocity[2]);}
 s.f.velocity={ps.velocity[0]/metres,ps.velocity[1]/metres,ps.velocity[2]/metres};s.f.active=true;
 ps.groundEntityNum=ENTITYNUM_NONE;e->forcePushTime=level.time+600;push13state[i]=s;++push13started;
 kja_forcepwr13_wire::Landing launch{};launch.epoch=s.host;launch.id=s.id;launch.gen=s.gen;launch.owner=s.owner;launch.phase=1;launch.effect=s.effect;
 launch.feet[0]=s.f.at.x;launch.feet[1]=s.f.at.y;launch.feet[2]=s.f.at.z;kja_forcepwr13_wire::publish_landing(force13map.data,i,launch);
 gi.Printf("PUSHDIST13P throw victim=%08x power=%s dist_m=0.000 landed=0 clipped=0 air=%d strength=%.2f velocity=%.2f,%.2f,%.2f\n",r.target,r.kind==kja_forcepwr13_wire::Wave?"wave":"push",int(air),double(strength),double(ps.velocity[0]),double(ps.velocity[1]),double(ps.velocity[2]));push13Status();return true;
}
