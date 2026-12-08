#pragma once
#include "kja_handoff_VERT02_v001.h"
#include "kja_equipment_v001.h"
#include "kja_scripted_DLG01_v001.h"
#include "kja_companion_COMP01a_v001.h"

// PARTY02 opt-in extension of VERT02 v1; wire sizes/versions unchanged.
// Request.reserved was unused on both peers. The marker is valid ONLY with
// enabled=1/mode=idle/reason=none and JA cvar kja_party_continuous=1 (default 0).
// Old JA ignores it. It uses the existing plain-mode probe capability; never sets FOLLOWING.
// Status uses the exact view/pose frame+qpc and echoes the request identity.
namespace kja_party02 {
constexpr uint32_t marker=0x32595450u;
constexpr uint64_t deadline_ms=500;
constexpr uint32_t ack_flag=1u<<5; // previously unused Status.flags; explicit PARTY02-capable acknowledgement
inline bool fresh(uint64_t stamp,uint64_t now,uint64_t freq){
    return stamp&&freq&&now>=stamp&&double(now-stamp)*1000.0/double(freq)<=KJA_STALE_MS;
}
inline float error(kja_vec3 a,kja_vec3 b){
    if(!kja_vert::finite(a)||!kja_vert::finite(b))return INFINITY;
    const double x=double(a.x)-b.x,y=double(a.y)-b.y,z=double(a.z)-b.z;
    return float(std::sqrt(x*x+y*y+z*z));
}
inline bool request_valid(const kja_handoff::Request& r,const kja_k2_block& k,
                          bool option,uint64_t now,uint64_t freq){
    kja_loadout load{};kja_get_loadout(&k,&load);
    return option&&r.reserved==marker&&r.enabled==1&&r.mode==kja_handoff::Mode::idle
        &&r.reason==kja_handoff::Reason::none&&r.token&&r.epoch
        &&fresh(r.qpc,now,freq)&&fresh(k.qpc,now,freq)
        &&kja_valid_loadout(&load)&&r.actor==load.player_id
        &&int32_t(k.frame-r.host_frame)>=0&&k.qpc>=r.qpc
        &&k.player_owner==KJA_OWNER_JA&&k.combat_mode==KJA_COMBAT_ACTION
        &&(k.flags&(KJA_K2_RUNNING|KJA_K2_PASSTHROUGH|KJA_K2_FOREGROUND))
            ==(KJA_K2_RUNNING|KJA_K2_PASSTHROUGH|KJA_K2_FOREGROUND)
        &&!(k.flags&KJA_K2_GUI_OPEN)&&!kja_script_blocked(&k)
        &&error(r.target,k.player_feet_k2)<=.002f&&std::isfinite(k.player_yaw_k2);
}
struct Rebind {
    bool pending=false;uint32_t from=0,revision=0;unsigned hostiles=0;
    uint64_t started=0,barrier=0;float feet_error=INFINITY;
    kja_handoff::Request request{};
    void begin(uint32_t old,uint32_t actor,uint32_t area,uint32_t epoch,uint32_t token,
               uint32_t host_frame,uint64_t ticks,uint64_t qpc,kja_vec3 feet,float yaw){
        if(!pending)started=ticks; // repeated Tab never extends the 500-ms bound
        pending=true;from=old;barrier=qpc;revision=0;feet_error=INFINITY;
        request={};request.reserved=marker;request.actor=actor;request.area=area;
        request.epoch=epoch;request.token=token;request.host_frame=host_frame;
        request.target=feet;request.yaw=yaw;request.qpc=qpc;request.frame=host_frame;
    }
    bool expired(uint64_t now)const{return pending&&(now<started||now-started>=deadline_ms);}
    bool ack(const kja_handoff::Status& s,const kja_ja_block& j,uint64_t now,uint64_t freq){
        feet_error=error(request.target,s.feet);
        kja_equipment_status e{};memcpy(&e,j.reserved,sizeof(e));
        return pending&&kja_handoff::matching(request,s)
            &&(s.flags&(kja_handoff::ready|kja_handoff::clear|ack_flag))==(kja_handoff::ready|kja_handoff::clear|ack_flag)
            &&fresh(s.qpc,now,freq)&&fresh(j.qpc,now,freq)&&s.qpc>barrier
            &&s.frame==j.frame&&s.qpc==j.qpc&&feet_error<=.002f
            &&error(request.target,j.feet_k2)<=.002f
            &&e.tag==KJA_EQUIP_TAG&&e.valid&&e.revision==revision
            &&(j.flags&KJA_JA_RUNNING)&&!(j.flags&(KJA_JA_DEAD|KJA_JA_FOLLOWING));
    }
};
// Shared actual integration operation, instantiated with the native Runtime and
// with offline Owner fixtures. Same-area only; all other resets stay native.
template<class Runtime> unsigned party_only(Runtime& rt,uint32_t next){
    unsigned kept=0;
    for(int i=0;i<int(KJA_NPC_SLOTS);++i){
        if(!rt.owner.busy(i))continue;
        if(kja_companion::ally(rt.slot[i].grant))rt.release(i,KJA_NPC_R_LOAD);
        else ++kept;
    }
    rt.player=next;rt.player_profile=false;return kept;
}
}
