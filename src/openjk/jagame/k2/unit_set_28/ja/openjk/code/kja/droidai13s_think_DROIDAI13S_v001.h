#pragma once
// GPL-2.0-only. Original DROIDAI13S policy over existing AIDROID02 state/LOS/goal interfaces.
// Include after kja_brainfire_ENEMYAI05_v003.h. K2 owns damage and saves.
#include "protocol/kja_droidai13s_DROIDAI13S_v001.h"
#include "kja_hk50ai_HK50AI01_v001.h"
#include "hk50ai02_policy_v001.h"
namespace kja_d13_think {
enum Reason { AIM=0,BURST,COOLDOWN,RANGE_RECOVERY,ADVANCE,LOS_REPOSITION,SPREAD,SIDE_STEP,BLOCKED,HEAT_OR_WEAPON,TICKET_WAIT };
inline const char* reason_name(int r){static const char* n[]={"aim","suppress_burst","cooldown","range_recovery","advance_step","los_reposition","spread_step","strafe_step","blocked_retry","heat_or_weapon","ticket_wait"};return r>=0&&r<=TICKET_WAIT?n[r]:"unknown";}
struct Memory {uint32_t id=0,epoch=0;int target=-1,last=0,reason=AIM,logged_reason=-1,log_at=0;};
inline bool identity(Memory& m,uint32_t id,uint32_t epoch,int target){
 if(m.id==id&&m.epoch==epoch&&m.target==target)return false;
 m=Memory{};m.id=id;m.epoch=epoch;m.target=target;return true;
}
inline void params(kja_aid02::Params& p,const kja_d13::Profile& d,unsigned tier){
 const auto& t=kja_d13::skill(tier);p.base.range_m=d.range_m;p.base.band_m=d.band_m;
 p.base.burst=d.burst+t.burst_add;p.base.cooldown_ms=unsigned(float(d.cooldown_ms)*t.cooldown_scale+.5f);
 p.base.spacing_m=d.spacing_m;p.base.react=false;p.turn_dps=d.turn_dps;p.stance_ms=d.stance_ms;p.move_mps=d.move_mps;
 p.point_blank_m=0;p.burst_cone_deg=18.f;p.settle_ms=t.settle_ms;
}
inline float score(const kja_aid02::Params& p,int why,const kja_aid02::Cand& c,const kja_aid02::In& in,const kja_aid02::Neighbor* claimed,int n){
 float sc=kja_aid02::score(p,why,c,in,claimed,n);if(sc<=-1e8f)return sc;
 // Travel no longer requires turning the torso away. Undo the legacy turn-around penalty.
 sc+=std::fabs(kja_aid02::wrap180(kja_aid02::bearing_deg(c.x,c.y)-in.yaw))/90.f*1.5f;
 const float d=std::sqrt(in.tx*in.tx+in.ty*in.ty),leg=std::sqrt(c.x*c.x+c.y*c.y);
 if((why==kja_aid02::W_LANE||why==kja_aid02::W_CROWD)&&d>.01f){
  const float radial=std::fabs((c.x*in.tx+c.y*in.ty)/d);
  if(radial>leg*.55f)return -1e9f; // purposeful lateral steps, never a forward charge disguised as a strafe
 }
 return sc;
}
inline void end_burst(kja_aid02::State& st,kja_bfire::State& fs){st.shots=0;fs.ticket=false;fs.target=-1;}
inline kja_bfire::Out think(const kja_aid02::Params& p,const kja_aid02::In& in,kja_aid02::State& st,
                          kja_bfire::State& fs,const kja_bfire::Ctx& c,Memory& mem,
                          const kja_hk50ai::Order& hk={}){
 using namespace kja_aid02;
 kja_bfire::Out r;auto& o=r.o;const int now=c.now;
 const float d=std::sqrt(in.tx*in.tx+in.ty*in.ty),close=hk.advanced?kja_hkai01::close_m:close_m(p.base),far_d=p.base.range_m+kja_eai04::band(p.base);
 // Dormant agents discard pending goals/tickets rather than resuming an old shot after a hold/pause.
 if(mem.last&&now-mem.last>500){st=State{};fs=kja_bfire::State{};o.leg_ended=true;}
 mem.last=now;
 if(!st.init){st.init=true;st.mode=M_STANCE;st.mode_since=now;st.settle_until=now+p.settle_ms;fs.entered=now;}
 o.prior=st.mode;st.last_hp=in.hp;
 if(in.visible||!st.have_bearing){st.last_bearing=bearing_deg(in.tx,in.ty);st.have_bearing=true;}
 if(d<close){if(st.close_since<0)st.close_since=now;}else if(d>close+.5f)st.close_since=-1;
 if(d>far_d){if(st.far_since<0)st.far_since=now;}else if(d<far_d-.5f)st.far_since=-1;
 if(!in.visible){if(st.hidden_since<0)st.hidden_since=now;}else st.hidden_since=-1;
 bool crowd=false,lane=false;const float ux=d>.001f?in.tx/d:1.f,uy=d>.001f?in.ty/d:0.f;
 for(int k=0;k<in.nnb&&k<8;++k){const auto& n=in.nb[k];
  if(std::sqrt(n.x*n.x+n.y*n.y)<p.base.spacing_m)crowd=true;
  const float along=n.x*ux+n.y*uy,lat=std::fabs(-n.x*uy+n.y*ux);
  if(along>.5f&&along<d-.5f&&lat<1.f)lane=true;
 }
 if(crowd){if(st.crowd_since<0)st.crowd_since=now;}else st.crowd_since=-1;
 if(lane){if(st.lane_since<0)st.lane_since=now;}else st.lane_since=-1;
 if(st.mode==M_LEG){
  const float g=in.goal?std::sqrt(in.gx*in.gx+in.gy*in.gy):0.f;
  if(!in.goal||g<GoalReachedM||now>=st.leg_until||in.blocked||(st.why==W_LOS&&in.visible)){
   if(in.blocked){++st.blocked;st.search_at=now+500;mem.reason=BLOCKED;}
   st.mode=M_STANCE;st.mode_since=now;st.settle_until=now+p.settle_ms;o.leg_ended=true;
   end_burst(st,fs);
  }else{
   o.mode=M_LEG;o.face=st.last_bearing;o.move=true;o.mx=in.gx/g;o.my=in.gy/g;o.speed_mps=p.move_mps;
   o.block_fire=true;end_burst(st,fs);return r; // backwards/lateral ground movement; no acrobatic velocity
  }
 }
 o.mode=M_STANCE;o.face=st.last_bearing;
 const bool aligned=std::fabs(wrap180(st.last_bearing-in.yaw))<=kja_hkai01::aim_cone(hk.advanced,st.shots!=0);
 if(aligned&&!st.aligned)st.settle_until=std::max(st.settle_until,now+p.settle_ms);
 st.aligned=aligned;
 // A broken weapon/LOS/target must not leave a partly open burst blocking range recovery forever.
 if(st.shots&&((st.hidden_since>=0&&now-st.hidden_since>=800)||now-fs.last_shot>1500))end_burst(st,fs);
 const bool interrupt_close=st.close_since>=0&&now-st.close_since>=900;
 int why=W_NONE;
 if(hk.shelter&&!in.visible){
  o.block_fire=true;end_burst(st,fs);mem.reason=COOLDOWN;return r;
 }
 if(hk.close_step&&now>=st.search_at)why=W_CLOSE;
 else if(!hk.close_fire&&now>=st.search_at&&now-st.mode_since>=350){
  if(hk.retreat)why=W_CLOSE;
  else if(st.close_since>=0&&now-st.close_since>=350&&(!st.shots||interrupt_close))why=W_CLOSE;
  else if(st.hidden_since>=0&&now-st.hidden_since>=800)why=W_LOS;
  else if(!st.shots&&st.far_since>=0&&now-st.far_since>=700)why=W_FAR;
  else if(!st.shots&&st.lane_since>=0&&now-st.lane_since>=600&&(!hk.squad||hk.voluntary))why=W_LANE;
  else if(!st.shots&&st.crowd_since>=0&&now-st.crowd_since>=600&&(!hk.squad||hk.voluntary))why=W_CROWD;
  else if(!st.shots&&in.visible&&hk.voluntary&&now-st.mode_since>=int(p.stance_ms)&&
          (hk.squad||now>=st.cooldown_until))why=W_LANE;
 }
 if(why!=W_NONE){
  st.stance_ms_total+=uint64_t(std::max(0,now-st.mode_since));++st.stances;
  o.want_goal=why;o.block_fire=true;end_burst(st,fs);
  // An unsuccessful search remains planted and can fire between bounded search attempts.
  st.search_at=now+700;
  mem.reason=why==W_CLOSE?RANGE_RECOVERY:why==W_FAR?ADVANCE:why==W_LOS?LOS_REPOSITION:why==W_CROWD?SPREAD:SIDE_STEP;
  return r;
 }
 if(fs.ticket&&(fs.target!=c.target||now-fs.since>kja_bfire::FireTicketMaxMs))fs.ticket=false;
 const bool ready=in.hp>0&&in.visible&&aligned&&d<=kja_bfire::max_range_m(p)&&now>=st.settle_until&&now>=st.cooldown_until&&now-fs.last_shot>=c.gap;
 mem.reason=now<st.cooldown_until?COOLDOWN:AIM;
 bool want=ready&&c.weapon_ready;
 if(ready&&!c.weapon_ready){++fs.not_ready_weapon;mem.reason=HEAT_OR_WEAPON;}
 if(want&&!fs.ticket){
  if(c.holders<kja_bfire::FireTickets&&c.holders+std::max(0,c.pressure)<kja_bfire::SharedAttackCap){fs.ticket=true;fs.target=c.target;fs.since=now;r.ticket_taken=true;}
  else{want=false;++fs.denied;r.denied=true;mem.reason=TICKET_WAIT;}
 }
 if(want){
  r.press=true;o.shot=true;++st.shots;++st.shots_total;++fs.presses;fs.last_shot=now;mem.reason=BURST;
  if(fs.first_shot<0){fs.first_shot=now;r.first=true;r.first_ms=now-fs.entered;}
  if(st.shots>=int(p.base.burst)){++st.bursts;o.burst_end=true;end_burst(st,fs);st.cooldown_until=now+int(p.base.cooldown_ms);st.settle_until=st.cooldown_until+p.settle_ms;}
 }
 o.block_fire=!r.press;r.settling=in.visible&&aligned&&now<st.settle_until&&now>=st.cooldown_until;
 if(r.settling&&!fs.settling)++fs.settles;fs.settling=r.settling;
 return r;
}
} // kja_d13_think
