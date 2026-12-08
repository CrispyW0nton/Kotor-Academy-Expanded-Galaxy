// Original KJA movement adapter; included once at the end of VERT01.cpp.
#include "mdforce13s1_wire_v002.h"
extern bool KJA_MdcOwns();
extern bool KJA_MdcFallCost();
extern bool KJA_MdcFallHeld();
extern void KJA_MdcFallSound(gentity_t*);
namespace kja_mdforce13s1_move {
using namespace kja_mdforce13s1;
Mapping mapping;Flight flight;uint32_t bridgeEpoch=0;uint64_t lastHeard=0;
vec3_t dashDirection={0,0,0};bool wasFall=false,wasDash=false;
// Predict the actual hull path with the candidate descent cap and require a
// walkable world floor BEFORE this flight's deadline. Pmove still owns motion.
bool landing(gentity_t* e,float vx,float vy,float vz,float terminal,int remainingMs){
    if(!coherent||!e||!e->client||remainingMs<=50||remainingMs>FlightLimitMs||scale<=0)return false;
    const auto& ps=e->client->ps;const auto& r=packet.rules;
    if(ps.gravity<=0||!std::isfinite(vx)||!std::isfinite(vy)||!std::isfinite(vz))return false;
    const float dt=.025f;const int steps=(remainingMs-50)/25;
    vec3_t previous;VectorCopy(ps.origin,previous);
    for(int n=0;n<steps;++n){
        vz-=float(ps.gravity)*dt;if(terminal<0&&vz<terminal)vz=terminal;
        vec3_t next={previous[0]+vx*dt,previous[1]+vy*dt,previous[2]+vz*dt};trace_t tr;
        gi.trace(&tr,previous,e->mins,e->maxs,next,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
        if(tr.startsolid||tr.allsolid)return false;
        if(tr.fraction<1){
            if(tr.entityNum!=ENTITYNUM_WORLD||tr.plane.normal[2]<MIN_WALK_NORMAL||vz>0)return false;
            const kja_vec3 feet{tr.endpos[0]/scale,tr.endpos[1]/scale,(tr.endpos[2]+e->mins[2])/scale};
            const float radius=std::max(std::max(std::fabs(e->mins[0]),std::fabs(e->mins[1])),std::max(e->maxs[0],e->maxs[1]))/scale;
            return !kja_vert::no_jump(feet,radius,(e->maxs[2]-e->mins[2])/scale,r);
        }
        VectorCopy(next,previous);
    }
    return false;
}
}
void KJA_MdForce13S1Frame(gentity_t* e,usercmd_t* cmd,const kja_k2_block& in,bool eligible,bool dashKey){
    using namespace kja_mdforce13s1_move;
    if(!e||!e->client||!cmd)return;
    Packet settings;const uint64_t now=kja::now(),freq=kja::frequency();
    const bool heard=mapping.open(false)&&read(mapping.data,settings)&&fresh(settings,packet.actor,packet.area,now,freq);
    if(heard)lastHeard=now;
    else if(mapping.data){
        if(!lastHeard)lastHeard=now;
        if(freq&&(now<lastHeard||now-lastHeard>freq*2)){mapping.close();lastHeard=0;}
    }
    if(bridgeEpoch!=settings.epoch){flight.clear();bridgeEpoch=settings.epoch;}
    auto& ps=e->client->ps;const int rank=ps.forcePowerLevel[FP_LEVITATION];
    const kja_vec3 feet{ps.origin[0]/scale,ps.origin[1]/scale,(ps.origin[2]+e->mins[2])/scale};
    const float radius=std::max(std::max(std::fabs(e->mins[0]),std::fabs(e->mins[1])),std::max(e->maxs[0],e->maxs[1]))/scale;
    const bool allowed=eligible&&heard&&coherent&&e->s.number==0&&e->health>0&&rank>=1&&rank<=3
        &&ps.pm_type==PM_NORMAL&&!e->client->noclip&&!e->s.m_iVehicleNum&&e->waterlevel<2
        &&packet.rules.airborne_timeout_ms>=2000&&KJA_VertRankAuthorized(packet.actor,packet.epoch)
        &&!kja_vert::no_jump(feet,radius,(e->maxs[2]-e->mins[2])/scale,packet.rules);
    bool press=false;
    const bool flying=flight.step(packet.actor,packet.epoch,packet.area,level.time,allowed,
        ps.groundEntityNum!=ENTITYNUM_NONE,dashKey,press);
    const int remaining=flight.remaining(level.time);
    bool falling=false,dashing=false;
    if(flying){
        if(KJA_MdcOwns()||!(settings.features&AirDash)||rank!=3)flight.dashUntil=0;
        if(!KJA_MdcOwns()&&(settings.features&AirDash)&&rank==3&&press&&remaining>DashMs+100&&(cmd->forwardmove||cmd->rightmove)){
            flight.spent=true; // A refused edge is consumed too; no queued launch after a wall clears.
            vec3_t forward,right,angles={0,ps.viewangles[YAW],0};AngleVectors(angles,forward,right,nullptr);
            vec3_t direction;VectorScale(forward,float(cmd->forwardmove),direction);VectorMA(direction,float(cmd->rightmove),right,direction);
            if(VectorNormalize(direction)>0){
                const float speed=std::min(float(ps.speed)*1.6f,scale*10.f);
                if(speed>0&&landing(e,direction[0]*speed,direction[1]*speed,ps.velocity[2],0,remaining)){
                    VectorCopy(direction,dashDirection);flight.dashUntil=level.time+DashMs;
                    gi.Printf("MDFORCE13S1 air_dash begin actor=%08x rank=3 duration_ms=180 remaining_ms=%d\n",packet.actor,remaining);
                }
            }
        }
        if(flight.dashUntil>level.time){
            const float speed=std::min(float(ps.speed)*1.6f,scale*10.f);
            if(speed>0&&landing(e,dashDirection[0]*speed,dashDirection[1]*speed,ps.velocity[2],0,remaining)){
                ps.velocity[0]=dashDirection[0]*speed;ps.velocity[1]=dashDirection[1]*speed;dashing=true;
            }else flight.dashUntil=0;
        }
        // No hover, upward lift, or deadline renewal. Decline tall/unsafe falls.
        const float terminal=-scale*4.5f;
        if((settings.features&Fall)&&(!KJA_MdcOwns()||KJA_MdcFallHeld())&&ps.velocity[2]<terminal&&
            landing(e,ps.velocity[0],ps.velocity[1],terminal,terminal,remaining)&&(!KJA_MdcOwns()||KJA_MdcFallCost())){
            ps.velocity[2]=terminal;falling=true;
        }
    }
    // One cloth cue per held descent. A marginal velocity sample may briefly uncap the fall.
    static bool fallCueLatched=false;
    if(!KJA_MdcOwns()||!flying||!KJA_MdcFallHeld())fallCueLatched=false;
    if(KJA_MdcOwns()&&falling&&!fallCueLatched){KJA_MdcFallSound(e);fallCueLatched=true;}
    if(falling!=wasFall)gi.Printf("MDFORCE13S1 force_fall active=%d actor=%08x remaining_ms=%d limit_ms=1800\n",int(falling),packet.actor,remaining);
    if(wasDash&&!dashing)gi.Printf("MDFORCE13S1 air_dash end actor=%08x remaining_ms=%d\n",packet.actor,remaining);
    wasFall=falling;wasDash=dashing;
}
