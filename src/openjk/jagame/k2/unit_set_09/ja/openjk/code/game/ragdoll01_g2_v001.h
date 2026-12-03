// Post-v100 SP stock-Ghoul2 presentation. K2 proxy hits return before this G_Damage path.
#pragma once
namespace rag01_g2 {
inline bool enabled(){return KJA_RagdollEnabled();}
struct Sweep {const float *a=nullptr,*b=nullptr,*c=nullptr,*d=nullptr;};
inline Sweep current;
struct Scope {
    Sweep previous;
    Scope(const float* a,const float* b,const float* c,const float* d):previous(current){current={a,b,c,d};}
    ~Scope(){current=previous;}
};
struct Contact {gentity_t* target=nullptr;const float* point=nullptr;vec3_t travel{},normal{},seam{};float speed=0;bool selected=false,wasAlive=false;};
inline Contact hit;
struct Victim {
    Contact previous;
    Victim(gentity_t* e,const float* p):previous(hit){hit={};hit.target=e;hit.point=p;hit.wasAlive=e&&e->health>0;}
    ~Victim(){hit=previous;}
};
inline int choose(gentity_t* ent,int levelValue,int time){
    if(!ent||!ent->client||!hit.wasAlive||ent->health>0||!current.a||hit.target!=ent||!hit.point||ent->playerModel<0||
       size_t(ent->playerModel)>=ent->ghoul2.size())return HL_NONE;
    struct Seam {int loc,minLevel;const char *tag,*opposite,*end;float radius;};
    static const Seam seams[]={{HL_ARM_RT,1,"*torso_cap_r_arm","*r_arm_cap_torso","rradius",4},{HL_ARM_LT,1,"*torso_cap_l_arm","*l_arm_cap_torso","lradius",4},
        {HL_HAND_RT,1,"*r_arm_cap_r_hand","*r_hand_cap_r_arm","rhand",2.5f},{HL_HAND_LT,1,"*l_arm_cap_l_hand","*l_hand_cap_l_arm","lhand",2.5f},
        {HL_LEG_RT,2,"*hips_cap_r_leg","*r_leg_cap_hips","rtibia",5},{HL_LEG_LT,2,"*hips_cap_l_leg","*l_leg_cap_hips","ltibia",5},{HL_HEAD,3,"*torso_cap_head","*head_cap_torso","cranium",4},{HL_WAIST,3,"*hips_cap_torso","*torso_cap_hips","upper_lumbar",6}};
    vec3_t yaw={0,ent->currentAngles[YAW],0},da,db;
    VectorSubtract(current.c,current.a,da);VectorSubtract(current.d,current.b,db);
    const float travel=std::max(VectorLength(da),VectorLength(db));
    if(!std::isfinite(travel)||travel<.01f||travel>160)return HL_NONE;
    const int steps=std::max(1,int(std::ceil(travel)));float best=1e30f;int selected=HL_NONE;
    for(auto s:seams){
        if(levelValue<s.minLevel)continue;
        auto* model=&ent->ghoul2[ent->playerModel];
        if(gi.G2API_GetSurfaceIndex(model,s.tag)<0||gi.G2API_GetSurfaceIndex(model,s.opposite)<0)continue;
        const int bolt=gi.G2API_AddBolt(model,s.tag);mdxaBone_t matrix;
        if(bolt<0)continue;
        const bool obtained=gi.G2API_GetBoltMatrix(ent->ghoul2,ent->playerModel,bolt,&matrix,yaw,ent->currentOrigin,time,NULL,ent->s.modelScale)!=0;
        gi.G2API_RemoveBolt(model,bolt);
        if(!obtained)continue;
        vec3_t seam;gi.G2API_GiveMeVectorFromMatrix(matrix,ORIGIN,seam);
        const int distal=gi.G2API_AddBolt(model,s.end);if(distal<0)continue;
        const bool hasDistal=gi.G2API_GetBoltMatrix(ent->ghoul2,ent->playerModel,distal,&matrix,yaw,ent->currentOrigin,time,nullptr,ent->s.modelScale)!=0;
        gi.G2API_RemoveBolt(model,distal);if(!hasDistal)continue;
        vec3_t tip,limb,toContact,close;gi.G2API_GiveMeVectorFromMatrix(matrix,ORIGIN,tip);
        VectorSubtract(tip,seam,limb);VectorSubtract(hit.point,seam,toContact);
        const float limbLength2=VectorLengthSquared(limb);
        const float fraction=limbLength2>1.e-5f?std::clamp(DotProduct(limb,toContact)/limbLength2,0.f,1.f):0.f;
        VectorMA(seam,fraction,limb,close);if(Distance(close,hit.point)>s.radius+2)continue;
        const float fromHit=Distance(seam,hit.point);if(fromHit>12)continue;
        for(int i=0;i<=steps;++i){float t=float(i)/steps;vec3_t p,q,axis,delta,on,motion,norm;
            VectorMA(current.a,t,da,p);VectorMA(current.b,t,db,q);VectorSubtract(q,p,axis);
            const float len2=VectorLengthSquared(axis);if(len2<.0001f)continue;
            VectorSubtract(seam,p,delta);const float u=std::clamp(DotProduct(delta,axis)/len2,0.f,1.f);
            VectorMA(p,u,axis,on);const float dist=Distance(seam,on);if(dist>4)continue;
            for(int k=0;k<3;++k)motion[k]=(1-u)*da[k]+u*db[k];CrossProduct(axis,motion,norm);
            const float segmentTravel=VectorNormalize(motion);
            if(VectorNormalize(norm)<.0001f||segmentTravel<.001f)continue;
            VectorSubtract(seam,hit.point,delta);const float plane=std::abs(DotProduct(delta,norm));
            if(plane>4)continue;const float rank=plane*4+fromHit+dist*.25f;
            if(rank<best){
                best=rank;selected=s.loc;
                const int frameMsec=std::clamp(level.time-level.previousTime,8,100);
                hit.speed=std::clamp(segmentTravel*200.f/frameMsec,25.f,200.f);
                VectorCopy(motion,hit.travel);VectorCopy(norm,hit.normal);VectorCopy(seam,hit.seam);
            }
        }
    }
    hit.selected=selected!=HL_NONE;return selected;
}

struct Hinge {
    const char *bone=nullptr,*tip=nullptr;
    int localAxis=-1;
    float angle=0,velocity=0;
};
struct Piece {
    const char *rootName=nullptr,*limbTag=nullptr,*bodyTag=nullptr;
    gentity_t *owner=nullptr;
    int born=0,last=0;
    float accumulator=0;
    Hinge hinge[4]{};
};
inline Piece pieces[MAX_GENTITIES];
inline Piece* piece(gentity_t* e){
    if(!e||!e->inuse||e->s.number<0||e->s.number>=MAX_GENTITIES)return nullptr;
    auto& r=pieces[e->s.number];
    if(!r.rootName||r.rootName!=e->target2||r.owner!=e->owner||level.time<r.born||
       e->playerModel<0||size_t(e->playerModel)>=e->ghoul2.size())return nullptr;
    return &r;
}
inline bool matrix(gentity_t* e,const char* name,int time,mdxaBone_t& m){
    if(!e||!name||!e->inuse||e->playerModel<0||size_t(e->playerModel)>=e->ghoul2.size())return false;
    auto* model=&e->ghoul2[e->playerModel];const int bolt=gi.G2API_AddBolt(model,name);
    if(bolt<0)return false;
    const bool valid=gi.G2API_GetBoltMatrix(e->ghoul2,e->playerModel,bolt,&m,e->currentAngles,e->currentOrigin,time,nullptr,e->s.modelScale)!=0;
    gi.G2API_RemoveBolt(model,bolt);return valid;
}
inline void start_piece(gentity_t* e,int loc,const char* limbTag,const char* bodyTag){
    if(!e||e->s.number<0||e->s.number>=MAX_GENTITIES)return;
    auto& r=pieces[e->s.number];r={};r.rootName=e->target2;r.owner=e->owner;
    r.limbTag=limbTag;r.bodyTag=bodyTag;r.born=r.last=level.time;
    if(loc==HL_ARM_RT||loc==HL_WAIST)r.hinge[0]={"rradius","rhand"};
    if(loc==HL_ARM_LT||loc==HL_WAIST)r.hinge[1]={"lradius","lhand"};
    if(loc==HL_LEG_RT)r.hinge[0]={"rtibia","rtalus"};
    if(loc==HL_LEG_LT)r.hinge[0]={"ltibia","ltalus"};
    if(loc==HL_WAIST){r.hinge[2]={"lower_lumbar","upper_lumbar"};r.hinge[3]={"cervical","cranium"};}
}
inline void advance_piece(gentity_t* e){
    auto* r=piece(e);if(!r)return;
    if(!enabled()){for(auto& h:r->hinge)if(h.bone&&h.localAxis>=0)gi.G2API_StopBoneAngles(&e->ghoul2[e->playerModel],h.bone);
        *r={};return;}
    constexpr float step=1.f/120;
    if(level.time<=r->last)return;
    r->accumulator+=std::min((level.time-r->last)*.001f,8*step);r->last=level.time;
    const int steps=std::min(8,int((r->accumulator+1.e-7f)/step));r->accumulator=std::max(0.f,r->accumulator-steps*step);
    for(auto& h:r->hinge){
        if(!h.bone||!steps)continue;
        mdxaBone_t joint,tip;if(!matrix(e,h.bone,level.time,joint)||!matrix(e,h.tip,level.time,tip))continue;
        vec3_t p,q,lever,axis{},tangent;gi.G2API_GiveMeVectorFromMatrix(joint,ORIGIN,p);
        gi.G2API_GiveMeVectorFromMatrix(tip,ORIGIN,q);VectorSubtract(q,p,lever);
        const float length2=VectorLengthSquared(lever);if(length2<1)continue;
        if(h.localAxis<0){float maxTorque=-1;
            for(int k=0;k<3;++k){for(int j=0;j<3;++j)axis[j]=joint.matrix[j][k];VectorNormalize(axis);
                CrossProduct(axis,lever,tangent);const float torque=std::abs(tangent[2]);
                if(torque>maxTorque){maxTorque=torque;h.localAxis=k;}}}
        for(int j=0;j<3;++j)axis[j]=joint.matrix[j][h.localAxis];VectorNormalize(axis);
        CrossProduct(axis,lever,tangent);
        const float start=h.angle;
        for(int j=0;j<steps;++j){h.velocity=std::clamp((h.velocity-800.f*tangent[2]/length2*step)*.982f,-7.f,7.f);
            const float next=std::clamp(h.angle+h.velocity*step,-1.32f,1.32f);
            if(std::abs(next-h.angle)<1.e-6f)h.velocity=0;h.angle=next;}
        vec3_t end,lo={-1,-1,-1},hi={1,1,1};VectorMA(q,h.angle-start,tangent,end);
        trace_t tr;gi.trace(&tr,q,lo,hi,end,e->s.number,MASK_SOLID,(EG2_Collision)0,0);
        if(tr.startsolid||tr.allsolid){h.angle=start;h.velocity=0;}
        else if(tr.fraction<1){h.angle=start+(h.angle-start)*tr.fraction;h.velocity=0;}
        mdxaBone_t m{};for(int j=0;j<3;++j)m.matrix[j][j]=1;
        const int a=(h.localAxis+1)%3,b=(h.localAxis+2)%3;
        m.matrix[a][a]=m.matrix[b][b]=std::cos(h.angle);m.matrix[b][a]=std::sin(h.angle);m.matrix[a][b]=-m.matrix[b][a];
        gi.G2API_SetBoneAnglesMatrix(&e->ghoul2[e->playerModel],h.bone,m,BONE_ANGLES_POSTMULT,nullptr,0,level.time);
    }
}
inline unsigned cap_lights(gentity_t* e,int time,vec3_t points[2],float& heat){
    auto* r=piece(e);if(!r||time<r->born||time-r->born>=850||!enabled())return 0;
    heat=1.f-(time-r->born)/850.f;heat*=heat;unsigned count=0;
    for(int i=0;i<2;++i){mdxaBone_t m;if(matrix(i?e->owner:e,i?r->bodyTag:r->limbTag,time,m))
        gi.G2API_GiveMeVectorFromMatrix(m,ORIGIN,points[count++]);}
    return count;
}
}
