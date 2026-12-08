// Include only inside SP cgame translation units, after cg_local.h.
#pragma once
#include "bh_view.hpp"
namespace bhgear {
inline const char* screenName(Gear k){
    static const char* names[]={"Gear","Jetpack","Grapnel","Flame projector","Wrist blaster","Wrist rocket"};
    unsigned i=static_cast<unsigned>(k);return i<6?names[i]:names[0];
}
inline void drawMeter(int entity){
    GearView v;if(!readView(entity,v) || (!v.menu && v.selected==Gear::none))return;
    vec4_t ink={.88f,.93f,.94f,1},teal={.41f,.78f,.83f,1},back={.02f,.04f,.06f,.87f};
    const bool usesFuel=v.belt==Gear::jet || v.selected==Gear::flame;
    const bool usesRockets=v.selected==Gear::rocket;
    const bool hasMeter=usesFuel || usesRockets;
    const char* name=screenName(v.selected);
    char label[80];
    if(usesFuel && usesRockets)
        Com_sprintf(label,sizeof label,"%s  %d   Fuel %d",name,v.resources.rockets,static_cast<int>(std::ceil(v.resources.fuel)));
    else if(usesFuel)
        Com_sprintf(label,sizeof label,"%s   Fuel %d",name,static_cast<int>(std::ceil(v.resources.fuel)));
    else if(usesRockets)
        Com_sprintf(label,sizeof label,"%s   Rockets %d",name,v.resources.rockets);
    else
        Com_sprintf(label,sizeof label,"%s",name);
    CG_FillRect(230,414,180,hasMeter?26:18,back);
    CG_DrawStringExt(237,418,label,ink,qtrue,qfalse,6,10);
    if(hasMeter){
        const float fill=usesFuel?v.resources.fuel/100.f:float(v.resources.rockets)/3.f;
        CG_FillRect(237,432,165*std::max(0.f,std::min(1.f,fill)),3,teal);
    }
    if(usesFuel && v.resources.exhausted)
        CG_DrawStringExt(273,400,"Recharge on landing",ink,qtrue,qtrue,6,10);
    if(v.menu){
        int y=317;
        for(int i=1;i<=5;++i){
            if(!(v.learnedAndWorn&(1u<<i)))continue;
            char line[64];Com_sprintf(line,sizeof line,"%c %d  %s",i==static_cast<int>(v.selected)?'>':' ',i,screenName(static_cast<Gear>(i)));
            CG_FillRect(230,y-2,180,16,back);CG_DrawStringExt(237,y,line,ink,qtrue,qfalse,7,11);y+=17;
        }
    }
}
inline bool renderBolt(centity_t* c,const refEntity_t& owner,int bolt,vec3_t& pt){
    auto* a=c->gent;
    if(!a || bolt<0 || a->playerModel<0 || a->playerModel>=a->ghoul2.size())return false;
    mdxaBone_t matrix;
    if(!gi.G2API_GetBoltMatrix(a->ghoul2,a->playerModel,bolt,&matrix,c->lerpAngles,owner.origin,cg.time,cgs.model_draw,c->currentState.modelScale))return false;
    gi.G2API_GiveMeVectorFromMatrix(matrix,ORIGIN,pt);return true;
}
inline void drawProp(centity_t* c,const refEntity_t& owner,Gear k,bool left=false){
    if(k==Gear::none)return;
    static const char* path[]={"","models/kja/bhgear/bhm_jet.md3","models/kja/bhgear/bhm_hook.md3","models/kja/bhgear/bhm_flame.md3","models/kja/bhgear/bhm_bolt.md3","models/kja/bhgear/bhm_rocket.md3"};
    const unsigned idx=static_cast<unsigned>(k);if(idx>=6)return;
    auto* a=c->gent;refEntity_t prop={};vec3_t start,end;
    if(k==Gear::jet){
        if(!renderBolt(c,owner,a->chestBolt,start))return;
        // Mesh X is across the pack, Y points toward the outside back, Z points up.
        VectorScale(owner.axis[0],-1.f,prop.axis[1]);
        VectorCopy(owner.axis[2],prop.axis[2]);
        // Keep a right-handed frame: right cross back is down, so use the actor's left.
        VectorCopy(owner.axis[1],prop.axis[0]);
        VectorMA(start,5.5f,prop.axis[1],prop.origin);
    }else{
        if(!renderBolt(c,owner,left?a->elbowLBolt:a->elbowRBolt,start) ||
           !renderBolt(c,owner,left?a->handLBolt:a->handRBolt,end))return;
        VectorSubtract(end,start,prop.axis[0]);float length=VectorNormalize(prop.axis[0]);
        if(length<1.f || length>48.f)return;
        VectorMA(start,.65f*length,prop.axis[0],prop.origin);
        // Project the actor's up axis onto the perpendicular plane, also while aiming overhead.
        CrossProduct(owner.axis[2],prop.axis[0],prop.axis[1]);
        if(VectorNormalize(prop.axis[1])<.10f){CrossProduct(owner.axis[0],prop.axis[0],prop.axis[1]);VectorNormalize(prop.axis[1]);}
        CrossProduct(prop.axis[0],prop.axis[1],prop.axis[2]);
    }
    prop.reType=RT_MODEL;prop.hModel=cgi_R_RegisterModel(path[idx]);if(!prop.hModel)return;
    prop.renderfx=owner.renderfx;prop.shadowPlane=owner.shadowPlane;prop.nonNormalizedAxes=owner.nonNormalizedAxes;
    VectorCopy(owner.lightingOrigin,prop.lightingOrigin);VectorCopy(prop.origin,prop.oldorigin);
    for(int i=0;i<4;++i)prop.shaderRGBA[i]=owner.shaderRGBA[i];
    cgi_R_AddRefEntityToScene(&prop);
}
inline void drawGear(centity_t* c,const refEntity_t& body){
    if(!c || !c->gent || c->gent->health<=0 || (c->currentState.eFlags&EF_NODRAW))return;
    GearView v;if(!readView(c->currentState.number,v))return;
    if(v.thrust && v.belt==Gear::jet)
        cgi_S_AddLoopingSound(c->currentState.number,c->lerpOrigin,vec3_origin,cgi_S_RegisterSound("sound/kja/bhgear/jet_loop.wav"));
    drawProp(c,body,v.belt);drawProp(c,body,v.left,true);drawProp(c,body,v.right);
}
}
