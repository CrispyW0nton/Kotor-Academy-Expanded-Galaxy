// GP1110 SABERVFX03 cut caps, policy v002 (SABERBODY13M, Nov 14 2026). Value-only presentation state; no native object ownership.
// v002 vs v001: the authored cap TRIANGLES are drawn (CAPFACE: charred crust + additive embers flickering with value noise, JKA
// `rgbGen wave noise 1 0.5 0 2`), the pool holds 16 cuts (DISM04 [dismember] limit=16) instead of 8, a cut lives up to the
// configured life (default 30 s = DISM04 piece lifetime, JKA keeps cap embers for the limb's life) instead of a fixed 4 s, and
// each side (stump / piece) expires on its own (the piece is destroyed by DISM04 at its lifetime while the stump stays).
#pragma once
#include <cstdint>
#include <cmath>
#include <type_traits>
namespace kja_sabervfx03b2 {
constexpr unsigned cut_limit=16,edge_limit=128,point_limit=256,face_limit=256;
constexpr float life_default_s=30.f,life_min_s=1.f,life_max_s=600.f,onset_default_s=.25f;
struct V {float x=0,y=0,z=0;
    constexpr V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    constexpr V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    constexpr V operator*(float b)const{return {x*b,y*b,z*b};}
};
inline bool finite(V p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
constexpr float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
constexpr V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float length(V p){return std::sqrt(dot(p,p));}
constexpr float clamp01(float v){return v<0?0:v>1?1:v;}
// v001 rim (2.5 s) and smoke column (4 s) envelopes, unchanged.
constexpr float glow(float seconds){return seconds>=0&&seconds<2.5f?1-seconds/2.5f:0;}
constexpr float smoke(float seconds){return seconds>=0&&seconds<4?1-seconds/4:0;}
// White-hot onset at the cut moment (KJA addition), linear to 0 over onset seconds.
constexpr float onset(float seconds,float span){return span>0&&seconds>=0&&seconds<span?1-seconds/span:0;}
// Face envelope: full for the life, 0.5 s fade-out at its end (JKA pops; the fade avoids a visible pop of the embers).
constexpr float face(float seconds,float life){return seconds<0||seconds>=life?0:(life-seconds<.5f?(life-seconds)/.5f:1);}
inline float clamp_life(float s){return std::isfinite(s)?(s<life_min_s?life_min_s:s>life_max_s?life_max_s:s):life_default_s;}
constexpr bool alive(uint64_t born,uint64_t now,uint64_t freq,float life){return born&&now>=born&&freq&&double(now-born)/double(freq)<double(life);}
constexpr bool fresh(uint64_t stamp,uint64_t now,uint64_t freq){return stamp&&now>=stamp&&freq&&double(now-stamp)/double(freq)<=.1;}
// Value noise in [-1,1] (smoothstep between hashed integer lattice values); flicker = 1 + 0.5 * noise(2 Hz * t) in [0.5,1.5].
constexpr uint32_t hash(uint32_t n){n=(n<<13)^n;return n*(n*n*15731u+789221u)+1376312589u;}
constexpr float hash01(uint32_t n){return float(hash(n)&0x7fffffu)/float(0x7fffffu);}
inline float value_noise(float t,uint32_t seed){
    if(!std::isfinite(t))return 0;const float f=std::floor(t);const uint32_t i=uint32_t(int64_t(f));const float u=t-f,s=u*u*(3-2*u);
    const float a=hash01(i*1013u+seed*7919u),b=hash01((i+1u)*1013u+seed*7919u);return (a+(b-a)*s)*2-1;}
inline float flicker(float seconds,uint32_t seed){return 1.f+.5f*value_noise(seconds*2.f,seed);}
struct Key {uint32_t entry=0,source=0,generation=0,area=0,session=0;};
constexpr bool same(Key a,Key b){return a.entry==b.entry&&a.source==b.source&&a.generation==b.generation&&a.area==b.area&&a.session==b.session;}
struct Cap {V centre{},axis{};float radius=0;}; // metres, visible K2 world space
struct Record {Key key{};uint32_t corpse=0,blade_colour=0,cap_count=0;uint64_t qpc=0;Cap cap[2]{};};
static_assert(std::is_trivially_copyable<Record>::value,"fixed cut export must contain values only");
static_assert(sizeof(Record)==96,"SABERVFX03 fixed record layout (unchanged from v001)");
struct Influence {const char* bone=nullptr;V local{};float weight=0;};
struct Point {unsigned count=0;Influence influence[4]{};};
struct Edge {unsigned a=0,b=0;};
struct Face {unsigned a=0,b=0,c=0;};
struct Asset {const char* name;const char* mdl_sha;const char* mdx_sha;const Point* points;unsigned point_count;const Edge* edges;unsigned edge_count;
    const Face* faces;unsigned face_count;};
// Posed cap points of one side, this frame. Edges/faces index points through the immutable asset.
struct Frame {Cap cap{};V p[point_limit]{};unsigned count=0;uint32_t frame=0;uint64_t qpc=0;float gob_scale=1;};
// node[] caches, per point influence, the index of its bone in the live node tree (resolved once, re-verified by name every read).
struct Binding {uintptr_t gob=0,model=0,root=0;const Asset* asset=nullptr;uint32_t object=0;bool cached=false,piece=false;uint8_t node[point_limit][4]{};};
struct Slot {Record event{};Binding binding[2]{};Frame drawn[2]{};bool side_alive[2]{};uint32_t seed=0;uint64_t first_visible[2]{};bool mechanical=false;
    uint8_t misses[2]{};uint32_t visible_frames[2]{},last_visible_frame[2]{};}; // DISM53
struct Pool {
    Slot slots[cut_limit]{};
    void clear(){for(auto& s:slots)s=Slot{};}
    void release(Key k){for(auto& s:slots)if(s.event.qpc&&same(s.event.key,k))s=Slot{};}
    unsigned insertion()const{unsigned chosen=0;for(unsigned i=0;i<cut_limit;++i){if(!slots[i].event.qpc)return i;if(slots[i].event.qpc<slots[chosen].event.qpc)chosen=i;}return chosen;}
    unsigned size()const{unsigned n=0;for(const auto& s:slots)n+=s.event.qpc?1u:0u;return n;}
};
static_assert(sizeof(Pool)<256u*1024u,"SABERVFX03 v002 fixed pool stays below 256 KiB");
// Planar texture coordinate of a cap point: the cap plane basis from its axis, radius-normalised into one atlas tile.
struct Plane {V u{},v{};};
inline Plane plane(V axis,uint32_t seed){
    const V ref=std::fabs(axis.z)<.9f?V{0,0,1}:V{1,0,0};V u=cross(axis,ref);const float n=length(u);if(!(n>1e-6f))return {{1,0,0},{0,1,0}};u=u*(1/n);
    const V v=cross(axis,u);const float a=6.2831853f*hash01(seed),c=std::cos(a),s=std::sin(a); // per-cut rotation so caps differ
    return {u*c+v*s,v*c-u*s};}
inline void tile_uv(const Plane& b,V centre,float radius,V p,float& s,float& t){
    const float r=radius>1e-4f?radius:1e-4f;const V d=p-centre;
    s=clamp01(.5f+.47f*dot(d,b.u)/r);t=clamp01(.5f+.47f*dot(d,b.v)/r);}
}
