#pragma once
// CPU-testable presentation state. Seconds, metres and degrees; game dt only.
#include "fp_feel_FP6_v001.h"
#include <algorithm>
namespace kja_fp9 {
using Family=kja_fprun::Family;
struct Settings {
 double draw=.48,holster=.30,drop=.85,back=.08,side=.025,pitch=22,roll=-12,settle=.02,forward=.15;
};
struct Config {bool enabled=true,block_fire=true,draw=true,holster=true;Settings family[4]={{.48,.30,.85,.08,.025,22,-12,.02,.15},{.40,.25,.60,.06,.025,24,-15,.02,0},{.48,.30,.65,.08,.025,22,-12,.02,0},{.65,.35,1.05,.10,.03,18,-10,.01,.30}};};
inline Config config;
enum class Phase {hidden,draw,ready,holster};
struct Pose {double x=0,y=0,z=0,pitch=0,roll=0;};
class Handling {
 uint64_t owner_=0,frame_=0;Family family_=Family::rifle;Phase phase_=Phase::hidden;
 double seconds_=0,weight_=1,start_=1;bool have_=false,drawn_=false;Pose out_{};
public:
 void reset(){*this={};}
 Phase phase()const{return phase_;}
 bool blocks()const{return config.enabled&&config.block_fire&&phase_==Phase::draw;}
 bool hidden()const{return config.enabled&&phase_==Phase::hidden;}
 double weight()const{return weight_;}
 void release(){if(have_&&phase_!=Phase::holster&&phase_!=Phase::hidden){phase_=Phase::holster;seconds_=0;start_=weight_;drawn_=false;}}
 Pose step(uint64_t owner,uint64_t frame,Family family,double dt,bool paused,bool drawn){
  if(!config.enabled){reset();return {};}
  if(!owner||!frame||unsigned(family)>3||!std::isfinite(dt)||dt<0||dt>.1)return out_;
  if(owner_!=owner||family_!=family){reset();owner_=owner;family_=family;}
  if(frame_==frame)return out_;
  if(frame_&&frame<frame_){reset();return {};}
  frame_=frame;
  // Zero-delta/pause must preserve the exact displayed pose, including edges.
  if(paused||dt==0)return out_;
  if(!have_){have_=true;drawn_=drawn;phase_=drawn?Phase::draw:Phase::hidden;seconds_=0;start_=1;weight_=1;}
  else if(drawn!=drawn_){drawn_=drawn;seconds_=0;start_=weight_;phase_=drawn?Phase::draw:Phase::holster;}
  if(phase_==Phase::draw&&!config.draw){phase_=Phase::ready;weight_=0;}
  if(phase_==Phase::holster&&!config.holster){phase_=Phase::hidden;weight_=1;}
  const auto&p=config.family[unsigned(family)];
  if(phase_==Phase::draw){
   const double t=std::clamp(seconds_/p.draw,0.,1.);
   weight_=start_*std::pow(1-t,3)-p.settle*std::sin(kja_fp6::pi*t)*t*t;
   if(t>=1){phase_=Phase::ready;weight_=0;}
  }else if(phase_==Phase::holster){
   const double t=std::clamp(seconds_/p.holster,0.,1.),e=t*t*(3-2*t);
   weight_=start_+(1-start_)*e;
   if(t>=1){phase_=Phase::hidden;weight_=1;}
  }else weight_=phase_==Phase::hidden?1:0;
  seconds_+=dt;
  out_={p.side*weight_,-p.drop*weight_,-p.forward+p.back*weight_,p.pitch*weight_,p.roll*weight_};return out_;
 }
};
// Compose one large handling transform and the inherited small feel transform.
// All held weapons/hands remain one contact group; world aim is untouched.
inline bool compose(const kja_fp6::CameraBytes&base,const kja_fp6::Delta&feel,const Pose&p,kja_fp6::CameraBytes&out){
 using namespace kja_fp6;CameraBytes fine{};if(!kja_fp6::compose(base,feel,fine))return false;
 for(double v:{p.x,p.y,p.z,p.pitch,p.roll})if(!std::isfinite(v))return false;
 if(std::abs(p.x)>.20||std::abs(p.y)>1.6||std::abs(p.z)>.5||std::abs(p.pitch)>65||std::abs(p.roll)>65)return false;
 Q c{fine.a[3],fine.a[4],fine.a[5],fine.a[6]};
 const double pitch=p.pitch*pi/360,roll=p.roll*pi/360;
 Q d=mul({std::cos(roll),0,0,std::sin(roll)},{std::cos(pitch),std::sin(pitch),0,0}),inv=conjugate(d),q=mul(c,inv);
 V shift=rotate(c,rotate(inv,{-p.x,-p.y,-p.z}));
 out={{float(fine.a[0]+shift.x),float(fine.a[1]+shift.y),float(fine.a[2]+shift.z),float(q.w),float(q.x),float(q.y),float(q.z)}};
 for(float v:out.a)if(!std::isfinite(v))return false;return true;
}
class CameraLease {
 kja_fp6::CameraBytes base_{},written_{};bool active_=false;
public:
 template<class API>bool restore(API&api){if(!active_)return true;if(!api.camera_exchange(written_,base_))return false;active_=false;return true;}
 template<class API>bool apply(API&api,const kja_fp6::Delta&d,const Pose&p){if(active_||!api.camera_bytes(base_)||!compose(base_,d,p,written_)||!api.camera_exchange(base_,written_))return false;active_=true;return true;}
};
}
