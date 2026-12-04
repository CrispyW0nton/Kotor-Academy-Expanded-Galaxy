#include "paths347.h"
// GPL-2.0-only. CRSABER13N v001 (Claude 2026-11-14), JA side. Included once by NPC185 right after
// kja_mesh_surface_game_MESHCOLL02_v001.inl (uses kja_ms_game: entries, usable, each, from, units).
// Director (Nov 14): "fighting creatures with lightsabers doesn't feel right still, its hard to slice them".
// 13m measured cause: CREATURE02 bodySaber proposed a contact as soon as the blade touched the coarse cylinder
// (zakkeg: 58 u radius, 97 u top), the bridge's triangle confirm then missed about half of them, and every miss
// cost a JA->K2->JA round trip during which the swing was never tested again.
// This gate makes the visible K2 mesh (MESHCOLL02 stream, already used for standing/carry) the hitbox for the
// proposal itself: the blade quad that CB01 stages for the bridge (muzzlePointOld..oldTip -> muzzlePoint..tip,
// kja_mesh_contact_game_MESHCOLL01_v001.h) is tested here first against the same triangles, every call, with the
// visible blade core radius. No roll, no damage, no presentation: K2 still rolls every proposal and the bridge
// still confirms it against its own current capture. No usable surface = -1 = the legacy cylinder route.
#include "kja_crsaber_CRSABER13N_v001.h"
#include "kja_blade_contact_CRSABER13N_v001.h"
namespace kja_crsaber13n_game {
bool configured=false,enabled=true,gate=true;int radius_mm=20;
struct Window {int start=0;uint32_t target=0;unsigned tests=0,hits=0,misses=0,legacy=0;};
Window win;
void configure(){
    if(configured)return;configured=true;
    const char* ini=gi.cvar("kja_orbit_ini","",0)->string;
    const kja_paths347::Profile orbit(ini, L"\\game\\patches\\kja_bridge.ini");
    enabled=orbit.get("crsaber13n", L"crsaber13n", 1)!=0;
    gate=orbit.get("crsaber13n_mesh_gate", L"crsaber13n_mesh_gate", 1)!=0;
    radius_mm=std::clamp(int(orbit.get("crsaber13n_blade_radius_mm", L"crsaber13n_blade_radius_mm", 20)),0,40);
    kja_crsaber::radius_m=enabled?float(radius_mm)*.001f:0.f;
    gi.Printf("CRSABER13N ja config v001 enabled=%d mesh_gate=%d blade_radius_mm=%d proposal=visible_K2_stream_swept_blade no_surface=legacy_cylinder ini=%s\n",
        int(enabled),int(gate),radius_mm,orbit.label());
}
// One line per 10 s while creature blade tests run (summed over creatures; target = the last one tested).
void flush(){
    if(!win.tests&&!win.legacy)return;if(level.time>=win.start&&level.time-win.start<10000)return;
    gi.Printf("CRSABER13N ja v001 window_ms=%d target=%08x tests=%u mesh_hit=%u mesh_miss_no_proposal=%u legacy_cylinder=%u blade_radius_mm=%d\n",
        level.time-win.start,win.target,win.tests,win.hits,win.misses,win.legacy,radius_mm);
    win=Window{};
}
void note(uint32_t id){if(!win.tests&&!win.legacy)win.start=level.time;win.target=id;}
}
int KJA_Crsaber13nBlade(uint32_t id,const float* oldBase,const float* oldTip,const float* base,const float* tip,float* point){
    namespace G=kja_crsaber13n_game;G::configure();
    if(!G::enabled||!G::gate||!id)return -1;
    using namespace kja_ms_game;Channel hitGate(W::Hit);QueryCost cost;
    for(auto& e:entries)if(e.id==id){
        G::note(id);
        if(!kja_ms_game::usable(e,W::Hit)){++G::win.legacy;G::flush();return -1;}
        const V a=from(oldBase),b=from(oldTip),c=from(base),d=from(tip);const float r=kja_crsaber::radius_m;
        kja_mesh::Bounds box;for(V p:{a,b,c,d})box.add(p);const V pad{r,r,r};box.lo=box.lo-pad;box.hi=box.hi+pad;Hit best;
        const bool complete=each(e,box,false,[&](unsigned ti,const kja_mesh::Triangle& t,V x,V y,V z){
            auto h=kja_crsaber::blade_near(a,b,c,d,x,y,z,r);
            if(h.hit&&(!best.hit||h.t<best.t)){best=h;best.triangle=ti;best.node=t.node;}return true;});
        // A charged-test cap or BVH stack refusal disables the Hit channel this frame: keep the legacy route.
        if(!complete||(e.disabled&W::Hit)){++G::win.legacy;G::flush();return -1;}
        ++G::win.tests;
        if(best.hit){units(best.point,point);++G::win.hits;G::flush();return 1;}
        ++G::win.misses;G::flush();return 0;
    }
    return -1; // not a streamed creature (the stream carries the nearest big creatures only)
}
