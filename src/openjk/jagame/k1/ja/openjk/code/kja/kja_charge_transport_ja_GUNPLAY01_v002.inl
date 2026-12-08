//  GPL-2.0-only. Fixed Windows boundary; full native compile/game qualification pending.
#include "kja_charge_mapping_GUNPLAY01_v002.h"
namespace {
kja_charge_feedback::Map gunplay01_feedback_map;
int gunplay01_feedback_retry=0;
}
bool KJA_GunplayReadConfig(kja_charge_feedback::Config& out){
    if(!gunplay01_feedback_map.data){if(level.time<gunplay01_feedback_retry)return false;gunplay01_feedback_retry=level.time+1000;if(!gunplay01_feedback_map.open(false))return false;}
    return kja_charge_feedback::read(gunplay01_feedback_map.data->config,out);
}
void KJA_GunplayPublishStatus(const kja_charge_feedback::Status& value){
    if(gunplay01_feedback_map.data)kja_charge_feedback::publish(gunplay01_feedback_map.data->status,value);
}
void KJA_GunplayCloseFeedback(){gunplay01_feedback_map.close();gunplay01_feedback_retry=0;}
bool KJA_GunplayAimEndpoint(gentity_t* actor,float(&point)[3]){
    if(!actor||!actor->client||actor->s.number!=0||actor->health<=0||!std::isfinite(metres)||metres<=0)return false;
    // Read-only JA aim trace. This is an endpoint, NOT a claim that the JA eye is
    // the visible K2 muzzle. Host must resolve its current prepared native muzzle.
    vec3_t start,forward,end;VectorCopy(actor->currentOrigin,start);start[2]+=actor->client->ps.viewheight;
    AngleVectors(actor->client->ps.viewangles,forward,nullptr,nullptr);VectorMA(start,8192.f,forward,end);
    trace_t tr{};gi.trace(&tr,start,nullptr,nullptr,end,actor->s.number,MASK_SHOT,G2_RETURNONHIT,0);
    for(unsigned n=0;n<3;++n){point[n]=tr.endpos[n]/metres;if(!std::isfinite(point[n]))return false;}
    // No target hint/dodge/damage/event call. Actual release retains native
    // WP_FireDisruptor and its own trace/target-hint/evasion policy exactly.
    return true;
}
