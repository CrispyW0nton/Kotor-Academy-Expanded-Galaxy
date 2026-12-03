#pragma once
// Included after JA g_local and its combat adapter. No damage or hit decisions.
#include "kja_mesh_contact_MESHCOLL01_v001.h"
namespace kja_mesh_game {
inline kja_mesh_wire::Mapping mapping;
inline kja_mesh_wire::V convert(const float* p,float metres){return {p[0]/metres,p[1]/metres,p[2]/metres};}
inline void stage(const kja_cb_event& event,const kja_cb_ja& out,gentity_t* attacker,gentity_t* target,gentity_t* missile,int saber,int blade,float metres,const float* reflectedOrigin=nullptr,const float* reflectedDirection=nullptr,float reflectedRange=0.f){
    if(!attacker||!target||!(metres>0)||!mapping.open(false))return;
    kja_mesh_wire::Contact c{};c.session=out.producer_session;c.epoch=event.host_epoch;c.sequence=out.head+1;
    c.target=event.target;c.generation=event.target_generation;c.attacker=event.attacker;c.kind=event.kind;c.qpc=event.qpc;
    if(event.kind==KJA_CB_SABER&&attacker->client&&saber>=0&&saber<2&&blade>=0&&blade<attacker->client->ps.saber[saber].numBlades){
        const auto& b=attacker->client->ps.saber[saber].blade[blade];vec3_t tip,oldTip;
        VectorMA(b.muzzlePoint,b.length,b.muzzleDir,tip);VectorMA(b.muzzlePointOld,b.lengthOld,b.muzzleDirOld,oldTip);
        c.shape=kja_mesh_wire::Blade;c.a=convert(b.muzzlePointOld,metres);c.b=convert(oldTip,metres);
        c.c=convert(b.muzzlePoint,metres);c.d=convert(tip,metres);
    }else if(event.kind==KJA_CB_BLASTER){
        vec3_t start,dir,end;
        if(reflectedOrigin&&reflectedDirection){VectorCopy(reflectedOrigin,start);VectorCopy(reflectedDirection,dir);}
        else if(missile){VectorCopy(missile->currentOrigin,start);VectorCopy(missile->s.pos.trDelta,dir);}
        else if(attacker->client){ // hitscan: same eye used by the JA weapon traces
            VectorCopy(attacker->currentOrigin,start);start[2]+=attacker->client->ps.viewheight;
            VectorSet(dir,event.point.x*metres-start[0],event.point.y*metres-start[1],event.point.z*metres-start[2]);
        }else return;
        if(VectorNormalize(dir)<.001f)return;
        // The JA coarse box can stop a bolt BEFORE the visible surface. Confirm
        // along its forward ray through the target, clipped against other solid
        // geometry. Do not extend backward, turn toward the coarse hit, or shoot
        // through a wall. Ignore only the target's coarse entity in this trace.
        const float reach=Distance(start,target->currentOrigin)+Distance(target->mins,target->maxs)+32;
        VectorMA(start,reflectedDirection?std::min(reach,reflectedRange):reach,dir,end);trace_t tr{};
        vec3_t clipFrom;VectorCopy(start,clipFrom);
        // The directed coarse sweep has cleared the segment from the defender to the victim.
        // Only clip the extension beyond the victim's near face, so the defender cannot self-occlude it.
        if(reflectedOrigin)VectorSet(clipFrom,event.point.x*metres,event.point.y*metres,event.point.z*metres);
        gi.trace(&tr,clipFrom,nullptr,nullptr,end,target->s.number,
            reflectedOrigin?(MASK_SHOT & ~CONTENTS_LIGHTSABER):MASK_SHOT,(EG2_Collision)0,0);
        c.shape=kja_mesh_wire::Segment;c.a=convert(start,metres);c.b=convert(tr.endpos,metres);
    }else return;
    kja_mesh_wire::write(mapping.data->contacts[(c.sequence-1)%kja_mesh_wire::Slots],c);
}
}
