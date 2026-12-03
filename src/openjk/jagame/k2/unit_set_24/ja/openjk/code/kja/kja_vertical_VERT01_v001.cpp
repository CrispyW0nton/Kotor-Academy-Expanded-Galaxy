// GPL-2.0-only. Rules/collision only: FP02 remains the Force level writer.
#include "kja_mapping.h"
#include "../game/g_local.h"
#include "../game/bg_local.h"
#include "kja_vertical_VERT01_v001.h"
#include "kja_game.h"
#include "../../../../protocol/kja_vertical_VERT01_v001.h"
#include "../../../../protocol/kja_equipment_v001.h"
extern float forceJumpHeight[4];
extern float forceJumpHeightMax[4]; // WALLACRO01 reach guard
namespace {
HANDLE handle=nullptr;kja_vert::Shared* shared=nullptr;
kja_vert::Packet packet{};bool coherent=false,bridge=false,seen=false;float scale=36;
uint64_t retry_at=0,opened_at=0;
const kja_vert::Rules& rules(){static const kja_vert::Rules defaults;
    static const kja_vert::Rules closed=[](){kja_vert::Rules r;r.normal_scale=0;r.global_cap=r.module_cap=0;return r;}();
    return coherent?packet.rules:seen?closed:defaults;}
bool controlled(gentity_t* e){return bridge&&seen&&e&&e->client&&e->s.number==0;}
}
void KJA_VertClose(){if(shared)UnmapViewOfFile(shared);if(handle)CloseHandle(handle);shared=nullptr;handle=nullptr;coherent=bridge=false;packet={};}
void KJA_VertFrame(const kja_k2_block& input,float units){
    bridge=true;coherent=false;uint64_t now=kja::now(),freq=kja::frequency();
    if(!std::isfinite(units)||units<=0)return;scale=units;
    if(!handle&&now>=retry_at){retry_at=now+freq/4;char name[128];kja::mappingName(name,kja_vert::mapping_name);
        handle=OpenFileMappingA(FILE_MAP_READ,FALSE,name);
        if(handle){shared=(kja_vert::Shared*)MapViewOfFile(handle,FILE_MAP_READ,0,0,sizeof(*shared));opened_at=now;
            if(!shared){CloseHandle(handle);handle=nullptr;}}
    }
    if(!shared)return;
    seen=true; // Once negotiated, an absent/stale rules peer closes jumping.
    if(shared->magic!=kja_vert::magic||shared->version!=kja_vert::version||shared->size!=sizeof(*shared)){KJA_VertClose();bridge=true;return;}
    bool have=false;
    for(int i=0;i<8;++i){auto seq=shared->k2.seq;if(seq&1)continue;MemoryBarrier();kja_vert::Packet p;
        memcpy(&p,&shared->k2,sizeof(p));MemoryBarrier();if(seq==shared->k2.seq){packet=p;have=true;break;}}
    uint64_t heard=packet.qpc>opened_at?packet.qpc:opened_at;
    if(heard<=now&&now-heard>2*freq){KJA_VertClose();bridge=true;return;}
    kja_loadout gear{};kja_get_loadout(&input,&gear);
    coherent=have&&packet.enabled&&packet.epoch&&packet.qpc&&packet.qpc<=now&&now-packet.qpc<=freq/4
        &&kja::fresh(input)&&kja_valid_loadout(&gear)&&gear.player_id==packet.actor
        &&packet.module[31]==0&&input.module_name[31]==0&&!strcmp(packet.module,input.module_name)
        &&kja_vert::valid(packet.rules);
}
bool KJA_VertRankAuthorized(uint32_t actor,uint32_t epoch){return coherent&&packet.actor==actor&&packet.epoch==epoch;}
bool KJA_VertForceJumpAllowed(gentity_t* e){
    if(!KJA_DroidCanJump(e))return false;
    if(!controlled(e))return true;
    usercmd_t cmd=e->client->usercmd;cmd.upmove=127;return KJA_VertCanJump(e,&cmd);
}
unsigned KJA_VertNpcRank(bool a,bool b,bool c){return coherent?kja_vert::jump_rank(a,b,c,packet.rules):0;}
float KJA_VertReachUnits(){if(!coherent)return 0;const unsigned cap=packet.rules.global_cap<packet.rules.module_cap?packet.rules.global_cap:packet.rules.module_cap;return cap>=1&&cap<=3?forceJumpHeightMax[cap]:0.f;}
float KJA_VertNormalVelocity(gentity_t* e,float v){return controlled(e)?v*std::sqrt(rules().normal_scale):v;}
const char* KJA_VertJumpBlockReason(gentity_t* e,usercmd_t* cmd){
    if(!controlled(e)||!cmd||cmd->upmove<=0)return nullptr;
    if(!coherent)return "rules_stale";
    const auto& r=rules();auto& ps=e->client->ps;
    kja_vec3 feet{ps.origin[0]/scale,ps.origin[1]/scale,(ps.origin[2]+e->mins[2])/scale};
    const float radius=std::max(std::max(std::fabs(e->mins[0]),std::fabs(e->mins[1])),std::max(e->maxs[0],e->maxs[1]))/scale;
    if(kja_vert::no_jump(feet,radius,(e->maxs[2]-e->mins[2])/scale,r))return "no_jump_zone_or_normal_disabled";
    if(!r.safe_landing_only||ps.groundEntityNum==ENTITYNUM_NONE)return nullptr;
    // Conservative permission check, not a promise about later steering or a
    // moving platform. Sweep the real hull to a proposed apex, then down to an
    // actual JA walkable landing. Reject obstructed ascent and deep/no landing.
    const unsigned rank=unsigned(ps.forcePowerLevel[FP_LEVITATION]);
    if(rank>3||ps.gravity<=0)return "invalid_rules";
    const float rise=rank?forceJumpHeight[rank]:JUMP_VELOCITY*JUMP_VELOCITY*r.normal_scale/(2.f*ps.gravity);
    const float ascent=std::sqrt(2.f*rise/ps.gravity);
    vec3_t angles={0,ps.viewangles[YAW],0},forward,right;AngleVectors(angles,forward,right,nullptr);
    float vx=ps.velocity[0],vy=ps.velocity[1];
    if(cmd->forwardmove||cmd->rightmove){float n=std::sqrt(float(cmd->forwardmove*cmd->forwardmove+cmd->rightmove*cmd->rightmove));
        vx=(forward[0]*cmd->forwardmove+right[0]*cmd->rightmove)*ps.speed/n;
        vy=(forward[1]*cmd->forwardmove+right[1]*cmd->rightmove)*ps.speed/n;}
    vec3_t apex={ps.origin[0]+vx*ascent,ps.origin[1]+vy*ascent,ps.origin[2]+rise};
    trace_t tr;vec3_t prev;VectorCopy(ps.origin,prev);
    const int steps=int(std::ceil(ascent/r.trace_step_s));if(steps<1||steps>800||ascent>r.trace_seconds)return "invalid_rules";
    for(int i=1;i<=steps;++i){float t=ascent*i/steps;vec3_t next={ps.origin[0]+vx*t,ps.origin[1]+vy*t,
        ps.origin[2]+(ps.gravity*ascent)*t-0.5f*ps.gravity*t*t};
        gi.trace(&tr,prev,e->mins,e->maxs,next,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
        if(tr.startsolid||tr.allsolid)return "ascent_obstructed";
        if(tr.fraction<1){ // JUMP357: a ceiling or a wall ends the rise there, as Jedi Academy's own physics does; the landing below it is still checked
            if(i==1&&tr.endpos[2]-ps.origin[2]<1.f&&tr.plane.normal[2]<-.5f)return "ascent_obstructed";
            VectorCopy(tr.endpos,apex);break;}
        VectorCopy(next,prev);}
    vec3_t down={apex[0],apex[1],apex[2]-r.landing_depth*scale};
    gi.trace(&tr,apex,e->mins,e->maxs,down,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    return !tr.startsolid&&!tr.allsolid&&tr.fraction<1&&tr.plane.normal[2]>=MIN_WALK_NORMAL?nullptr:"no_safe_landing";
}

bool KJA_VertCanJump(gentity_t* e,usercmd_t* cmd){return KJA_VertJumpBlockReason(e,cmd)==nullptr;}
namespace {
bool jumpPointAllowed(gentity_t* e,const vec3_t origin){
 if(!coherent)return false;
 kja_vec3 feet{origin[0]/scale,origin[1]/scale,(origin[2]+e->mins[2])/scale};
 const float radius=std::max(std::max(std::fabs(e->mins[0]),std::fabs(e->mins[1])),std::max(e->maxs[0],e->maxs[1]))/scale;
 return !kja_vert::no_jump(feet,radius,(e->maxs[2]-e->mins[2])/scale,rules());
}
}

bool KJA_MDMovePointAllowed(gentity_t* e,const vec3_t origin){
 return controlled(e)&&jumpPointAllowed(e,origin);
}

bool KJA_VertNpcJumpPointAllowed(gentity_t* e,const vec3_t origin){
 return e&&e->client&&e->s.number!=0&&KJA_DroidCanJump(e)&&jumpPointAllowed(e,origin);
}

#include "mdforce13s1_move_v002.inl"
