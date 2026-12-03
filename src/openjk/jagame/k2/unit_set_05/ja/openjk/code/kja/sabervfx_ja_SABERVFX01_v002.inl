// Inside the existing JA VFX TU. Four total traces / 50 ms across all sources.
// v002 (13m SABERFX13M) = v001 plus, each behind a kja.cfg cvar (default 1; 0 = the v001 behaviour of that part):
//   kja_clash13m_floor               clash / lock / lock tick carry a floor trace below the point (endpoint + KJA_VFX_ALT)
//   kja_clash13m_sweep               clash / lock / lock tick / wall carry the blade sweep at the contact (velocity, m/s)
//   kja_clash13m_lock_ticks          one lock tick (kind 6) every 50 ms per locked pair at the blades' closest point
//   kja_clash13m_scorch_player_first the player's blades are traced every pulse (<= 4 traces, 50 ms debounce), then NPC
//                                    blades round-robin (<= 4 more, the v001 100 ms debounce); wall cap 40/s; a wall contact
//                                    names the same blade's previous contact on the same surface (endpoint + KJA_VFX_ALT)
// Presentation only: JA's saber lock, block and damage state is read, never written.
#include "sabervfx_policy_SABERVFX01_v002.h"
extern qboolean WP_SaberBladeUseSecondBladeStyle(saberInfo_t*,int);
namespace saberfx01_ja {
static kja_sabervfx::Rate contact_rate,wall_rate,tick_rate;
static int last_scan=-1,wall_time[MAX_GENTITIES][2][2]{};
struct Prev {int time;int entity;float p[3],n[3];};
static Prev wall_prev[MAX_GENTITIES][2][2]{};
static unsigned cursor=0,npc_cursor=0,last_reason=~0u,last_tick_state=~0u,last_config=~0u;static uint32_t epoch=0;
static bool active(){return ready()&&(request.flags&0x20000000u)&&request.revision==loadout.revision;}
static bool expanded(){return gi.cvar("kja_score13l_contacts","1",0)->integer!=0;}
struct Switch {const char* name;cvar_t* var;};
static Switch floor_on{"kja_clash13m_floor",nullptr},sweep_on{"kja_clash13m_sweep",nullptr},ticks_on{"kja_clash13m_lock_ticks",nullptr},
    first_on{"kja_clash13m_scorch_player_first",nullptr};
static bool on(Switch& s){if(!s.var)s.var=gi.cvar(s.name,"1",0);return s.var&&s.var->integer!=0;}
static void diagnostic(unsigned why){if(why==last_reason)return;last_reason=why;
    gi.Printf("SCORE13L contacts state=%u traces_cap=4_per_50ms wall_cap=20_per_s\n",why);}
static void config13m(){const unsigned c=unsigned(on(floor_on))|unsigned(on(sweep_on))<<1|unsigned(on(ticks_on))<<2|unsigned(on(first_on))<<3;
    if(c==last_config)return;last_config=c;
    gi.Printf("CLASH13M ja config v002 floor=%u sweep=%u lock_ticks=%u player_first=%u traces=%s player_debounce_ms=%d wall_cap_per_s=%d tick_cap_per_s=40\n",
        c&1u,(c>>1)&1u,(c>>2)&1u,(c>>3)&1u,(c&8u)?"player4+npc4_per_50ms":"4_per_50ms",(c&8u)?50:100,(c&8u)?40:20);}
static void tick_state(unsigned state,unsigned pairs){if(state==last_tick_state)return;last_tick_state=state;
    gi.Printf("CLASH13M ja lock_tick state=%u pairs=%u (0 idle, 1 ticking, 2 off)\n",state,pairs);}
// Contact-point velocity on saber s (JA units/s) from the blade's current and previous frame; 0 when unknown.
static bool sweep(gentity_t* actor,int s,const float* p,float* out){
    out[0]=out[1]=out[2]=0;if(!actor||!actor->client||s<0||s>1||!p)return false;
    const int dt=level.time-level.previousTime;if(dt<=0||dt>200)return false;
    const auto& saber=actor->client->ps.saber[s];float best=1e30f,along=0;int pick=-1;
    for(int b=0;b<saber.numBlades&&b<MAX_BLADES;++b){const auto& bl=saber.blade[b];if(!bl.active||!(bl.length>0))continue;
        vec3_t d,at,e;VectorSubtract(p,bl.muzzlePoint,d);float t=DotProduct(d,bl.muzzleDir);t=t<0?0:t>bl.length?bl.length:t;
        VectorMA(bl.muzzlePoint,t,bl.muzzleDir,at);VectorSubtract(p,at,e);const float dist=VectorLength(e);if(dist<best){best=dist;pick=b;along=t;}}
    if(pick<0)return false;const auto& bl=saber.blade[pick];vec3_t now_p,old_p;
    VectorMA(bl.muzzlePoint,along,bl.muzzleDir,now_p);VectorMA(bl.muzzlePointOld,along,bl.muzzleDirOld,old_p);
    for(int i=0;i<3;++i)out[i]=(now_p[i]-old_p[i])*1000.f/float(dt);
    const float sp=VectorLength(out),cap=40.f*units;if(!std::isfinite(sp)){out[0]=out[1]=out[2]=0;return false;}
    if(sp>cap){const float k=cap/sp;for(int i=0;i<3;++i)out[i]*=k;}return true;
}
// Walkable floor below a point (world and brushes only): up to 2.6 m.
static bool floor_trace(int pass,const float* p,float* out){
    vec3_t start,end;VectorCopy(p,start);VectorCopy(p,end);start[2]+=1.f;end[2]-=2.6f*units;trace_t tr{};
    gi.trace(&tr,start,NULL,NULL,end,pass,CONTENTS_SOLID,(EG2_Collision)0,0);
    if(tr.allsolid||tr.startsolid||!std::isfinite(tr.fraction)||tr.fraction<0||tr.fraction>=1||tr.plane.normal[2]<.6f||!kja_vfx_finite(vec(tr.endpos)))return false;
    VectorCopy(tr.endpos,out);return true;
}
static bool push13m(gentity_t* actor,unsigned kind,const float* p,const float* n,int hand,const float* end,const float* vel){
    if(!active()||!actor||!actor->client||!p||hand<0||hand>1)return false;
    kja_vfx_event e=seed();e.kind=KJA_VFX_SWING;e.flags=hand?KJA_VFX_LEFT:0;
    if(actor->s.number==0){const auto& w=hand?loadout.left:loadout.right;
        e.item_id=w.object_id;e.base_item=w.base_item;e.weapon_class=w.weapon_class;
    }else{kja_npc_attack a{};if(!KJA_NpcAttackInfo(actor,a))return false;
        const auto& w=hand?a.left:a.right;e.owner=a.id;e.revision=a.owner_epoch;
        e.item_id=w.object_id;e.base_item=w.base_item;e.weapon_class=w.weapon_class;}
    if(!kja_vfx_saber(e.weapon_class))return false;
    e.reserved2=kja_sabervfx::tag|kind;e.position=vec(p);
    e.normal=n?kja_vec3{n[0],n[1],n[2]}:kja_vec3{0,0,1};
    if(end){e.endpoint=vec(end);e.flags|=KJA_VFX_ALT;}
    if(vel)e.velocity=vec(vel);
    emit(e);return true;
}
static bool push(gentity_t* actor,unsigned kind,const float* p,const float* n,int hand){return push13m(actor,kind,p,n,hand,nullptr,nullptr);}
// One blade: the v001 checks, trace and refusals unchanged. join=false is exactly the v001 push.
static int scan(unsigned entity,unsigned s,unsigned b,bool all,int debounce,unsigned cap,bool join,bool& contact,bool& limited){
    auto* actor=&g_entities[entity];
    if(!actor->inuse||!actor->client||actor->health<=0||actor->client->ps.weapon!=WP_SABER||actor->client->ps.saberInFlight)return 0;
    if(entity){kja_npc_attack a{};if(!KJA_NpcAttackInfo(actor,a))return 0;}
    auto& saber=actor->client->ps.saber[s];if(b>=unsigned(std::max(0,saber.numBlades)))return 0;
    const auto& blade=saber.blade[b];if(!blade.active||!std::isfinite(blade.length)||blade.length<1||blade.length>128)return 0;
    const bool second=WP_SaberBladeUseSecondBladeStyle(&saber,int(b))!=0;
    if(saber.saberFlags2&(second?SFL2_NO_WALL_MARKS2:SFL2_NO_WALL_MARKS))return 0;
    const auto start=vec(blade.muzzlePoint);double norm=0;for(unsigned j=0;j<3;++j)norm+=double(blade.muzzleDir[j])*blade.muzzleDir[j];
    if(!kja_vfx_finite(start)||!std::isfinite(norm)||norm<.98||norm>1.02)return 0;
    auto& stamp=wall_time[entity][s][b];if(stamp&&level.time>=stamp&&level.time-stamp<debounce)return 0;
    vec3_t tip;VectorMA(blade.muzzlePoint,blade.length+.5f,blade.muzzleDir,tip);trace_t tr{};
    gi.trace(&tr,blade.muzzlePoint,NULL,NULL,tip,int(entity),CONTENTS_SOLID,(EG2_Collision)0,0);
    if(tr.startsolid||tr.allsolid||!std::isfinite(tr.fraction)||tr.fraction<0||tr.fraction>=1||
       (tr.surfaceFlags&SURF_NOIMPACT)||!kja_vfx_finite(vec(tr.endpos)))return 1;
    // Only world or an actual non-character inline brush; never a proxy box,
    // body, saber entity, missile or unqualified creature collision surface.
    if(tr.entityNum!=ENTITYNUM_WORLD){
        if(!all||tr.entityNum<=0||tr.entityNum>=ENTITYNUM_WORLD)return 1;
        const auto& target=g_entities[tr.entityNum];
        if(!target.inuse||target.client||!target.bmodel||(target.contents&CONTENTS_BODY))return 1;
        // A moving brush has no K2 attachment contract yet: drop its mark.
        if(target.s.pos.trType!=TR_STATIONARY||target.s.apos.trType!=TR_STATIONARY)return 1;
    }
    double normal=0;for(unsigned j=0;j<3;++j)normal+=double(tr.plane.normal[j])*tr.plane.normal[j];
    if(!std::isfinite(normal)||normal<.98||normal>1.02)return 1;
    if(!wall_rate.take(uint64_t(level.time)+1,cap)){limited=true;return 3;}
    stamp=level.time;
    if(!join){contact=push(actor,kja_sabervfx::wall,tr.endpos,tr.plane.normal,int(s))||contact;return 2;}
    float vel[3]{};const bool have_vel=on(sweep_on)&&sweep(actor,int(s),tr.endpos,vel);
    auto& prev=wall_prev[entity][s][b];float joined[3]{};bool join_ok=false;
    if(prev.time&&level.time>prev.time&&prev.entity==tr.entityNum&&DotProduct(prev.n,tr.plane.normal)>=.9f){
        vec3_t d;VectorSubtract(tr.endpos,prev.p,d);
        const double dist=VectorLength(d)/units,speed=have_vel?VectorLength(vel)/units:0,age=(level.time-prev.time)*.001;
        if(kja_sabervfx13m::join13m(dist,speed,age)){VectorCopy(prev.p,joined);join_ok=true;}}
    contact=push13m(actor,kja_sabervfx::wall,tr.endpos,tr.plane.normal,int(s),join_ok?joined:nullptr,have_vel?vel:nullptr)||contact;
    prev.time=level.time;prev.entity=tr.entityNum;VectorCopy(tr.endpos,prev.p);VectorCopy(tr.plane.normal,prev.n);
    return 2;
}
// Closest points between any two active blades of a locked pair (JA units). Normal = unit(cross(bladeA, bladeB)).
static bool closest(gentity_t* a,gentity_t* b,float* point,float* normal){
    float best=1e30f;bool ok=false;
    for(int sa=0;sa<MAX_SABERS;++sa){const auto& A=a->client->ps.saber[sa];if(A.type==SABER_NONE)continue;
     for(int ba=0;ba<A.numBlades&&ba<MAX_BLADES;++ba){const auto& x=A.blade[ba];if(!(x.length>0))continue;
      for(int sb=0;sb<MAX_SABERS;++sb){const auto& B=b->client->ps.saber[sb];if(B.type==SABER_NONE)continue;
       for(int bb=0;bb<B.numBlades&&bb<MAX_BLADES;++bb){const auto& y=B.blade[bb];if(!(y.length>0))continue;
        vec3_t d1,d2,r;VectorScale(x.muzzleDir,x.length,d1);VectorScale(y.muzzleDir,y.length,d2);VectorSubtract(x.muzzlePoint,y.muzzlePoint,r);
        const float aa=DotProduct(d1,d1),ee=DotProduct(d2,d2),ff=DotProduct(d2,r);if(aa<1e-4f||ee<1e-4f)continue;
        const float cc=DotProduct(d1,r),bb2=DotProduct(d1,d2),den=aa*ee-bb2*bb2;
        float s=den>1e-6f?(bb2*ff-cc*ee)/den:0;s=s<0?0:s>1?1:s;float t=(bb2*s+ff)/ee;
        if(t<0){t=0;s=-cc/aa;s=s<0?0:s>1?1:s;}else if(t>1){t=1;s=(bb2-cc)/aa;s=s<0?0:s>1?1:s;}
        vec3_t c1,c2,dd;VectorMA(x.muzzlePoint,s,d1,c1);VectorMA(y.muzzlePoint,t,d2,c2);VectorSubtract(c1,c2,dd);const float dist=VectorLength(dd);
        if(!std::isfinite(dist)||dist>=best)continue;best=dist;ok=true;
        for(int i=0;i<3;++i)point[i]=(c1[i]+c2[i])*.5f;
        vec3_t n;CrossProduct(x.muzzleDir,y.muzzleDir,n);float len=VectorLength(n);
        if(!(len>.05f)){const vec3_t up{0,0,1};CrossProduct(x.muzzleDir,up,n);len=VectorLength(n);}
        if(len>1e-4f){for(int i=0;i<3;++i)normal[i]=n[i]/len;}else{normal[0]=normal[1]=0;normal[2]=1;}}}}}
    return ok&&best<=.6f*units&&kja_vfx_finite(vec(point));
}
static bool tick_from(gentity_t* who,const float* p,const float* n,const float* fl,const float* vel){
    return push13m(who,kja_sabervfx13m::lock_tick,p,n,0,fl,vel)||push13m(who,kja_sabervfx13m::lock_tick,p,n,1,fl,vel);
}
// One tick per mutually locked pair (saberLockEnemy both ways, saberLockTime ahead), from the lower entity number
// (or its partner when only that one is an owned saber source). Cap 40/s.
static void lock_ticks(){
    if(!on(ticks_on)){tick_state(2,0);return;}
    unsigned sent=0;
    for(int i=0;i<MAX_GENTITIES;++i){gentity_t* a=&g_entities[i];
        if(!a->inuse||!a->client||a->health<=0||a->client->ps.saberLockTime<=level.time)continue;
        const int j=a->client->ps.saberLockEnemy;if(j<=i||j>=MAX_GENTITIES)continue;gentity_t* b=&g_entities[j];
        if(!b->inuse||!b->client||b->health<=0||b->client->ps.saberLockEnemy!=i||b->client->ps.saberLockTime<=level.time)continue;
        float p[3],n[3];if(!closest(a,b,p,n))continue;
        const int ah=vibrosfx13r_ja::closest_hand(a,p);
        if(ah>=0)KJA_Vibro13RContact(a,b,ah,kja_vibro13r::Grind,p,0); // bounded grains, actual mutual lock only
        if(!tick_rate.take(uint64_t(level.time)+1,40))break;
        float fl[3],vel[3];const bool f=on(floor_on)&&floor_trace(i,p,fl),v=on(sweep_on)&&sweep(a,0,p,vel);
        sent+=(tick_from(a,p,n,f?fl:nullptr,v?vel:nullptr)||tick_from(b,p,n,f?fl:nullptr,nullptr))?1u:0u;}
    tick_state(sent?1:0,sent);
}
static void pulse(){
    if(!active()){diagnostic(4);last_scan=-1;epoch=0;return;}
    if(epoch!=request.epoch){last_scan=-1;cursor=npc_cursor=0;memset(wall_time,0,sizeof wall_time);memset(wall_prev,0,sizeof wall_prev);epoch=request.epoch;}
    if(last_scan>=0&&level.time>=last_scan&&level.time-last_scan<50)return;last_scan=level.time;
    const bool all=expanded();bool contact=false,limited=false;
    static int configured=-1;if(configured!=int(all)){configured=int(all);gi.Printf("SCORE13L contacts config expanded=%d traces_cap=4_per_50ms wall_cap=20_per_s\n",configured);}
    config13m();
    if(!on(first_on)){ // the v001 scan, unchanged
        const unsigned slots=all?MAX_GENTITIES*4u:4u;unsigned traces=0;
        for(unsigned seen=0;seen<slots&&traces<4;++seen){const unsigned index=cursor++%slots;
            if(scan(index/4,(index/2)%2,index%2,all,100,20,false,contact,limited))++traces;}
    }else{
        for(unsigned i=0;i<4;++i)scan(0,i/2,i%2,all,50,40,true,contact,limited); // the player's blades, <= 4 traces
        if(all){const unsigned slots=(MAX_GENTITIES-1)*4u;unsigned traces=0;
            for(unsigned seen=0;seen<slots&&traces<4;++seen){const unsigned index=npc_cursor++%slots;
                if(scan(1+index/4,(index/2)%2,index%2,all,100,40,true,contact,limited))++traces;}}
    }
    if(contact)diagnostic(0);else if(limited)diagnostic(3); // No heartbeat or debounce/miss-edge logging.
    lock_ticks();
}
}
void KJA_SaberFxContact(gentity_t* attacker,int hand,const float* p,const float* n){
    if(!saberfx01_ja::active()||!attacker||!attacker->client||!p)return;
    if(attacker->s.number!=0){kja_npc_attack a{};if(!KJA_NpcAttackInfo(attacker,a))return;}
    saberfx03d_ja::contact(attacker,hand,p,4);
    if(!saberfx01_ja::contact_rate.take(uint64_t(level.time)+1,32))return;
    const unsigned kind=attacker->client->ps.saberLockTime>level.time?kja_sabervfx::lock:kja_sabervfx::clash;
    float fl[3],vel[3];
    const bool f=saberfx01_ja::on(saberfx01_ja::floor_on)&&saberfx01_ja::floor_trace(attacker->s.number,p,fl);
    const bool v=saberfx01_ja::on(saberfx01_ja::sweep_on)&&saberfx01_ja::sweep(attacker,hand,p,vel);
    saberfx01_ja::push13m(attacker,kind,p,n,hand,f?fl:nullptr,v?vel:nullptr);
}
