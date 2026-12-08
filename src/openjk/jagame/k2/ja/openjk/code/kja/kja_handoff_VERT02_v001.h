//  GPL-2.0-only: included in kja_game.cpp after its mapping/game globals.
#pragma once
#include "../../../../../protocol/kja_handoff_VERT02_v001.h"
namespace kja_handoff_ja {
inline double age_ms(uint64_t stamp,uint64_t now,uint64_t frequency){return stamp&&now>=stamp&&frequency?1000.0*double(now-stamp)/double(frequency):1e30;}
template<class T> bool wire_read(const T& src,T& dst){for(int i=0;i<8;++i){uint32_t a=src.seq;MemoryBarrier();if(a&1)continue;
    memcpy(&dst,&src,sizeof(T));MemoryBarrier();if(a==src.seq)return true;}return false;}
template<class T> void wire_write(T& dst,const T& src){const uint32_t a=dst.seq&~1u;
    InterlockedExchange((volatile LONG*)&dst.seq,a+1);memcpy((char*)&dst+4,(const char*)&src+4,sizeof(T)-4);
    InterlockedExchange((volatile LONG*)&dst.seq,a+2);}
static HANDLE handle=nullptr;static kja_handoff::Shared* shared=nullptr;
static kja_handoff::Request request{};static bool negotiated=false;
static uint64_t attempted=0;
inline void close(){if(shared)UnmapViewOfFile(shared);if(handle)CloseHandle(handle);shared=nullptr;handle=nullptr;}
inline void read(){
    const auto now=kja::now();
    if(!shared&&age_ms(attempted,now,kja::frequency())>250){
        attempted=now;char name[160]{};strcpy_s(name,kja_handoff::mapping_name);char suffix[48]{};
        const DWORD n=GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX",suffix,sizeof(suffix));
        if(n>=sizeof(suffix))return;
        for(DWORD i=0;i<n;++i)if(!isalnum(static_cast<unsigned char>(suffix[i]))&&suffix[i]!='_')return;
        if(n){strcat_s(name,".");strcat_s(name,suffix);}
        handle=OpenFileMappingA(FILE_MAP_ALL_ACCESS,FALSE,name);
        if(handle){shared=(kja_handoff::Shared*)MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,sizeof(*shared));if(!shared)close();}
    }
    if(!shared)return;
    if(shared->magic!=kja_handoff::magic||shared->version!=kja_handoff::version||shared->size!=sizeof(*shared)){close();return;}
    kja_handoff::Request p{};
    if(wire_read(shared->k2,p)&&age_ms(p.qpc,now,kja::frequency())<=KJA_STALE_MS
        &&unsigned(p.mode)<=unsigned(kja_handoff::Mode::refused)&&kja_vert::finite(p.target)
        &&std::isfinite(p.yaw)&&std::isfinite(p.speed)&&p.speed>=.5f&&p.speed<=5.f){request=p;if(p.enabled)negotiated=true;}
}
inline bool safe(){return negotiated;}
inline bool fresh(){return shared&&request.enabled&&request.epoch&&age_ms(request.qpc,kja::now(),kja::frequency())<=KJA_STALE_MS;}
inline bool moving(){return fresh()&&(request.mode==kja_handoff::Mode::landing||request.mode==kja_handoff::Mode::move);}
inline bool hold(){return safe()&&(!fresh()||request.mode==kja_handoff::Mode::refused);}
inline bool box(gentity_t* e,const vec3_t p){trace_t t;gi.trace(&t,p,e->mins,e->maxs,p,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);return !t.startsolid&&!t.allsolid;}
inline bool exact_clear(gentity_t* e){return box(e,e->client->ps.origin);}
inline void floor_clearance(gentity_t* e){
    if(!fresh()||request.mode!=kja_handoff::Mode::resume||exact_clear(e))return;
    // SP's one-unit brush-plane margin only. Prove a walkable support trace.
    // never search upward through a prop, change XY, or hide a deep overlap.
    vec3_t exact,start;VectorCopy(e->client->ps.origin,exact);VectorCopy(exact,start);start[2]+=1.f;
    if(!box(e,start))return;
    trace_t t;gi.trace(&t,start,e->mins,e->maxs,exact,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    if(t.startsolid||t.allsolid||t.fraction>=1.f||t.plane.normal[2]<.7f
        ||t.endpos[2]<exact[2]||t.endpos[2]>exact[2]+1.f||!box(e,t.endpos))return;
    VectorCopy(t.endpos,e->client->ps.origin);e->client->ps.groundEntityNum=t.entityNum;
}
inline void steer(gentity_t* e,usercmd_t* cmd){
    if(!moving()||!cmd)return;
    cmd->buttons=0;cmd->generic_cmd=0;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
    if(request.mode!=kja_handoff::Mode::move)return; // retain gravity until actual landing
    const float scale=mapping.data->units_per_metre;
    const float x=request.target.x*scale-e->client->ps.origin[0],y=request.target.y*scale-e->client->ps.origin[1];
    const float d=std::sqrt(x*x+y*y);if(d<.02f*scale)return;
    const float yaw=e->client->ps.viewangles[YAW]*float(M_PI)/180;
    // Pmove owns all displacement, stepping, sliding and gravity. Cap desired
    // input by the remaining distance; never write an interpolated target pose.
    const float nativeSpeed=float(std::max(1,e->client->ps.speed));
    const float speed=std::min(request.speed*scale,d*5.f);
    const float amount=std::min(100.f,127.f*speed/nativeSpeed);
    cmd->forwardmove=static_cast<signed char>(amount*(std::cos(yaw)*x+std::sin(yaw)*y)/d);
    cmd->rightmove=static_cast<signed char>(amount*(std::sin(yaw)*x-std::cos(yaw)*y)/d);
    e->client->ps.forceJumpCharge=0;
}
inline void publish(gentity_t* e){
    if(!fresh()||!e||!e->client)return;
    kja_handoff::Status s{};s.frame=frame;s.qpc=kja::now();s.epoch=request.epoch;s.token=request.token;
    s.actor=request.actor;s.area=request.area;s.host_frame=input.frame;s.flags=kja_handoff::ready;
    const auto& ps=e->client->ps;const float scale=mapping.data->units_per_metre;
    s.feet={ps.origin[0]/scale,ps.origin[1]/scale,(ps.origin[2]-mapping.data->feet_offset_units)/scale};
    s.yaw=ps.legsYaw*float(M_PI)/180;
    if(ps.groundEntityNum!=ENTITYNUM_NONE)s.flags|=kja_handoff::grounded;
    if(exact_clear(e))s.flags|=kja_handoff::clear;
    if(follow)s.flags|=kja_handoff::following;
    wire_write(shared->ja,s);
}
}
