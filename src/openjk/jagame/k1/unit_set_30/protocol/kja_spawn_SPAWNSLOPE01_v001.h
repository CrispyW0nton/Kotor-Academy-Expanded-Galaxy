// SPAWNSLOPE01 v001 (Claude, 2026-10-07, candidate009 v004): slope-aware JA placement for MOD01b/MODRT01 epochs.
// GPL-2.0-only. Pure policy shared by the x64 JA game DLL and the x86 host tests (k2/v004/tests_SPAWNSLOPE01_v001.cpp).
//
// Finding [C] (native, research/c010_round17_v001/spawnslope01/): the JA epoch placement (entry, F10/engage and every
// retry are MOD01b epochs) tests ONE static player box at K2 feet + feet_offset + 1 unit. At the 233tel IFO entry the
// BSP floor is a 3.5 deg plane (residual 0.02 u); the box is solid up to +1.5 u and free from +1.75 u, a hull dropped
// from above rests at +1.7575 u, so every epoch ends KJA_MOD_SPAWN_SOLID and K2 keeps control. COLL01 G3 drops the
// hull from 0.5 m, so it passes on the same spot. K2 accepts no horizontal candidate (|dxy| <= 1 mm), so the existing
// ring search (spawn_search_m, 0 on every row) cannot help and stays as it is.
//
// place() (only after the unchanged one-unit test failed, and only with [spawnslope] enabled=1):
//   1. lift the box straight up by the smallest of 2 u, step/4, step/2, step (step <= 0.5 m = Pmove STEPSIZE) that is free.
//      Every lift is below the box height (64 u), so the lifted box overlaps the original one: a solid lying above the
//      original box intersects the lifted box and that lift is refused. Nothing is ever crossed; XY never changes.
//   2. sweep the box straight down from there, at most to feet + feet_offset - feet_tol - 1 u. It must land on walkable
//      ground (plane normal z >= 0.7) no lower than feet + feet_offset - feet_tol, and the landed box must be free.
//   3. a point trace from the landed box centre straight down gives the BSP floor under the centre. It must equal the
//      K2 feet within feet_tol (<= 5 cm, K2's own MOD01b/MODCOV01 acceptance), so JA stands on the same surface as K2.
//   The reported feet are (x, y, centre floor): K2's feet semantics (the walkmesh point under the creature). The box
//   origin itself sits higher on a slope (an axis-aligned box rests on its up-slope edge), at most `step`.
//
// INI (kja_modules.ini): section [spawnslope] plus an optional [spawnslope.<module>] override with the same keys.
// The MOD01b parse_ini readers (K2 and JA) read only [defaults]/[module.<m>] and the MODRT01 manifest parser only
// [manifest]/[manifest.<m>]; both skip unknown sections, so binaries without SPAWNSLOPE01 ignore it. No section or
// enabled=0 keeps the MOD01b/MODRT01/DOOR08 placement bit for bit.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
namespace kja_spawnslope {
struct V3 {float x,y,z;};
struct Ground {bool hit=false;float normal_z=0;V3 end{};};
struct Config {
    bool enabled=false;
    float step_m=.5f;     // largest lift above the one-unit start (0..0.5 m; Pmove STEPSIZE is 18 u = 0.5 m)
    float feet_tol_m=.05f;// |BSP floor under the box centre - K2 feet| (0..0.05 m; K2 refuses more than 5 cm)
};
enum class Why : uint32_t { legacy=0, placed, disabled, lift_solid, no_ground, steep, below, end_solid, no_centre_floor, centre_mismatch };
inline const char* why_name(Why w){
    static const char* n[]={"legacy","placed","disabled","lift_solid","no_ground","steep","below","end_solid","no_centre_floor","centre_mismatch"};
    return unsigned(w)<10?n[unsigned(w)]:"?";
}
struct Result {
    bool ok=false;Why why=Why::disabled;
    V3 origin{};       // box origin to teleport to (JA units)
    float feet_z=0;    // feet to report to K2 (JA units): legacy = origin - feet_offset (as before), placed = centre floor
    float lift=0;      // origin.z - (feet.z + feet_offset)
    float centre_dz=0; // centre floor - K2 feet (placed / centre_mismatch)
    int traces=0;
};
// World (JA: gi.trace with the player box and MASK_PLAYERSOLID, the player entity skipped):
//   bool   solid(V3 origin)                     the player box at origin starts solid
//   Ground down(V3 origin,float depth)          the player box swept straight down by depth
//   bool   floor(V3 from,float to_z,float& z)   a point trace straight down to to_z; false if it starts solid or hits nothing
template<class W> Result place(W& w,const V3& feet,float feet_offset,float upm,const Config& c){
    Result r;const float base=feet.z+feet_offset;
    const V3 legacy{feet.x,feet.y,feet.z+feet_offset+1.f}; // the MOD01b placement, same float expression
    ++r.traces;
    if(!w.solid(legacy)){r.ok=true;r.why=Why::legacy;r.origin=legacy;r.feet_z=legacy.z-feet_offset;r.lift=legacy.z-base;return r;}
    if(!c.enabled){r.why=Why::disabled;return r;}
    const float step=c.step_m*upm,tol=c.feet_tol_m*upm;
    const float lifts[4]={std::fmin(2.f,step),step*.25f,step*.5f,step}; // ascending; the lowest free one is used
    V3 q{feet.x,feet.y,base};bool free=false;float tried=1.f;
    for(float l:lifts){
        if(l<=tried)continue; // one unit was the legacy test; skip repeats
        tried=l;q.z=base+l;++r.traces;if(!w.solid(q)){free=true;break;}
    }
    if(!free){r.why=Why::lift_solid;return r;}
    ++r.traces;const Ground g=w.down(q,q.z-base+tol+1.f);
    if(!g.hit){r.why=Why::no_ground;return r;}
    if(g.normal_z<.7f){r.why=Why::steep;return r;}
    const V3 at{feet.x,feet.y,g.end.z};
    if(at.z<base-tol){r.why=Why::below;return r;}
    ++r.traces;if(w.solid(at)){r.why=Why::end_solid;return r;}
    float z=0;++r.traces;
    if(!w.floor(at,feet.z-tol-1.f,z)){r.why=Why::no_centre_floor;return r;}
    r.centre_dz=z-feet.z;r.lift=at.z-base;
    if(std::fabs(r.centre_dz)>tol){r.why=Why::centre_mismatch;return r;}
    r.ok=true;r.why=Why::placed;r.origin=at;r.feet_z=z;return r;
}
inline std::string trim(const std::string& s){const auto a=s.find_first_not_of(" \t\r\n");if(a==s.npos)return {};
    return s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);}
inline bool setting(Config& c,const std::string& k,const std::string& v){
    char* end=nullptr;
    if(k=="enabled"){if(v!="0"&&v!="1")return false;c.enabled=v=="1";return true;}
    if(k=="step_m"||k=="feet_tol_m"){
        const float n=strtof(v.c_str(),&end);
        if(!end||end==v.c_str()||*end||!std::isfinite(n)||n<0||n>(k=="step_m"?.5f:.05f))return false;
        (k=="step_m"?c.step_m:c.feet_tol_m)=n;return true;
    }
    return false;
}
// [spawnslope] then [spawnslope.<module>]. Any bad line, key or value in those sections: false (the caller keeps the
// placement off for the epoch and logs it; MOD01b settings are unaffected). Other sections are not inspected.
inline bool parse_ini(const std::string& text,const char* module,Config& out){
    Config c;std::vector<std::pair<std::string,std::string>> base,over;
    const std::string mine=std::string("spawnslope.")+(module?module:"");
    std::stringstream in(text);std::string line,section;
    while(std::getline(in,line)){
        line=trim(line);if(line.empty()||line[0]==';'||line[0]=='#')continue;
        if(line[0]=='['){if(line.back()!=']')return false;section=line.substr(1,line.size()-2);continue;}
        if(section!="spawnslope"&&section!=mine)continue;
        const auto eq=line.find('=');if(eq==line.npos)return false;
        (section=="spawnslope"?base:over).push_back({trim(line.substr(0,eq)),trim(line.substr(eq+1))});
    }
    for(const auto& kv:base)if(!setting(c,kv.first,kv.second))return false;
    for(const auto& kv:over)if(!setting(c,kv.first,kv.second))return false;
    out=c;return true;
}
}
