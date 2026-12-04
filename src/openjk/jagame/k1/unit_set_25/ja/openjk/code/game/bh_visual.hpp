#pragma once
#include "bh_sp.hpp"

// Public SP cgame signatures from cg_local.h and FxUtil.h. Game and cgame
// are linked into the same jagame module in the target checkout.
qhandle_t cgi_R_RegisterShader(const char* name);
void FX_AddLine(vec3_t start,vec3_t end,float stScale,float width,float dwidth,
                float sAlpha,float eAlpha,vec3_t sRGB,vec3_t eRGB,
                int life,qhandle_t shader,int flags);

extern void G_SoundAtSpot(vec3_t org,int index,qboolean broadcast);
namespace bhgear {
inline bool socketOrigin(gentity_t* actor,int bolt,vec3_t& result){
    if(!actor || !actor->client || bolt<0 || actor->playerModel<0 ||
       actor->playerModel>=actor->ghoul2.size()) return false;
    mdxaBone_t matrix;
    vec3_t angles={0,actor->client->ps.viewangles[YAW],0};
    if(!gi.G2API_GetBoltMatrix(actor->ghoul2,actor->playerModel,bolt,&matrix,angles,
                               actor->currentOrigin,level.time,nullptr,actor->s.modelScale)) return false;
    gi.G2API_GiveMeVectorFromMatrix(matrix,ORIGIN,result);
    return true;
}
inline void gearLine(vec3_t start,vec3_t end,bool cable){
    vec3_t rgb={cable?.50f:.32f,cable?.64f:.82f,cable?.69f:1.f};
    FX_AddLine(start,end,1.f,cable?.68f:1.15f,0.f,1.f,cable?.9f:0.f,rgb,rgb,
               cable?52:68,cgi_R_RegisterShader("gfx/misc/whiteline2"),0);
}
inline void emitCue(gentity_t* actor,Cue cue,Vec a,Vec b,bool leftHook,bool npcKit,bool mounted){
    vec3_t start,end,dir;store(a,start);store(b,end);
    Vec aim=unit(b-a);store(aim,dir);
    const bool kit = npcKit || gi.cvar("kja_calokit01", "0", CVAR_ARCHIVE)->integer != 0;
    if(cue==Cue::rocketTrail || cue==Cue::rocketImpact || cue==Cue::latch){
        if(kit && cue!=Cue::latch){
            if(cue==Cue::rocketTrail) VectorScale(dir,-1.f,dir);
            G_PlayEffect(cue==Cue::rocketTrail ? "kja/calokit01/rocket_trail" :
                         "kja/calokit01/rocket_impact",start,dir);
            return;
        }
        const char* name=cue==Cue::rocketTrail?"kja/bh/rocket_trail":
                         cue==Cue::rocketImpact?"kja/bh/rocket_impact":"kja/bh/grapple_latch";
        if(cue==Cue::rocketImpact || cue==Cue::latch){
            const char* s=cue==Cue::latch?"sound/kja/bhgear/grapple_latch.wav":"sound/kja/bhgear/rocket_impact.wav";
            G_SoundAtSpot(start,G_SoundIndex(s),qfalse);
        }
        G_PlayEffect(name,start,dir);return;
    }
    if(cue==Cue::jet){
        if(!socketOrigin(actor,actor->chestBolt,start))return;
        vec3_t angles={0,actor->client->ps.viewangles[YAW],0},forward,right,down={0,0,-1};
        AngleVectors(angles,forward,right,nullptr);
        for(int side:{-1,1}){
            vec3_t nozzle;VectorMA(start,-5.5f,forward,nozzle);
            VectorMA(nozzle,3.4f*side,right,nozzle);nozzle[2]-=2;
            G_PlayEffect("kja/bh/jet_plume",nozzle,down);
        }
        return;
    }
    const int bolt=(cue==Cue::flame || (cue==Cue::cable && leftHook))?actor->handLBolt:actor->handRBolt;
    if(!mounted && !socketOrigin(actor,bolt,start))return;
    if(cue==Cue::flame){
        G_SoundOnEnt(actor,CHAN_AUTO,kit ? "sound/kja/calokit01/flame.mp3" : "sound/kja/bhgear/flame.wav");
        G_PlayEffect("kja/shared/bh_flame",start,dir);
    }else if(cue==Cue::bolt){
        G_SoundOnEnt(actor,CHAN_AUTO,kit ? "sound/kja/calokit01/bolt.mp3" : "sound/kja/bhgear/bolt.wav");
        G_PlayEffect(kit ? "kja/calokit01/bolt_flash" : "kja/bh/bolt_flash",start,dir);
        if(kit) G_PlayEffect("kja/calokit01/bolt_trail",end,dir);
        gearLine(start,end,false);
    }else if(cue==Cue::rocketLaunch){
        G_SoundOnEnt(actor,CHAN_AUTO,kit ? "sound/kja/calokit01/rocket_launch.mp3" : "sound/kja/bhgear/rocket_launch.wav");
        G_PlayEffect(kit ? "kja/calokit01/rocket_trail" : "kja/bh/rocket_trail",start,dir);
    }else if(cue==Cue::cable){
        gearLine(start,end,true);
    }
}
inline void emitCue(gentity_t* actor,Cue cue,Vec a,Vec b,bool leftHook,bool npcKit=false) {
    emitCue(actor,cue,a,b,leftHook,npcKit,false);
}
} // namespace bhgear
