//  GPL-2.0-only. PLAYFIX12V source-only safeguards. Include after g_local.h.
#pragma once
namespace kja_playfix12v {
inline bool hull_on(){
    static cvar_t* v=nullptr;
    if(!v){v=gi.cvar("kja_playfix12v_hull","1",0);
        gi.Printf("PLAYFIX12V hull config v001 enabled=%d bounds=seed_before_Pmove rollback=12v\n",v?v->integer!=0:0);}
    return v&&v->integer!=0;
}
inline bool rancor_on(){
    static cvar_t* v=nullptr;
    if(!v){v=gi.cvar("kja_playfix12v_rancor","1",0);
        gi.Printf("PLAYFIX12V rancor JA config v001 enabled=%d held=skip_stock_ClientThink selection=measured_scoop\n",v?v->integer!=0:0);}
    return v&&v->integer!=0;
}
// Pmove returns before PM_SetBounds for PM_FREEZE/NOCLIP/INTERMISSION.
// Its caller still copies all these outputs back. Seed the actual current hull.
// including legitimate droid/crouch/acrobat bounds; never invent a default hull.
template<class Move,class Entity> inline void seed(Move& pm,const Entity& e){
    for(int i=0;i<3;++i){pm.mins[i]=e.mins[i];pm.maxs[i]=e.maxs[i];}
    pm.waterlevel=e.waterlevel;pm.watertype=e.watertype;
}
inline void handback(gentity_t* e,float native_feet_z,float units,float offset){
    if(!hull_on()||!e||!e->client||units<=0)return;
    const auto& ps=e->client->ps;vec3_t up,down;
    VectorCopy(ps.origin,up);VectorCopy(ps.origin,down);up[2]+=1.f;down[2]-=2.f;
    trace_t t;gi.trace(&t,up,e->mins,e->maxs,down,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    const bool ground=!t.startsolid&&!t.allsolid&&t.fraction<1.f&&t.plane.normal[2]>=.7f;
    gi.Printf("PLAYFIX12V handback v001 k2_feet_z=%.5f origin_z=%.5f mins_z=%.3f maxs_z=%.3f hull_feet_z=%.5f exported_feet_z=%.5f origin_above_k2=%d ground=%d ground_ent=%d normal_z=%.3f gap_u=%.4f\n",
        double(native_feet_z),double(ps.origin[2]/units),double(e->mins[2]),double(e->maxs[2]),
        double((ps.origin[2]+e->mins[2])/units),double((ps.origin[2]-offset)/units),
        int(ps.origin[2]+.001f>=native_feet_z*units),int(ground),ground?t.entityNum:-1,
        ground?double(t.plane.normal[2]):0.,ground?double(ps.origin[2]-t.endpos[2]):-1.);
}
}
