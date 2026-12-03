#pragma once
// SGROLL03 v001 (Claude 2026-10-07, round 19; director, v013 live ~19:40: "it should stay horizontal and roll, like the
// lightsaber is spiraling. Not moving like a turntable moving the blade around in a circular wide arc").
// Pure maths for the SABERGUI02 roll preview (no windows.h, no engine pointer; offline suite tests_saber_gui_SGROLL03_v001.cpp).
//
// Root cause of v010..v013 (research/c010_round19_v001/sgroll03/DIAG_v001.md): the roll branch built a correct body-frame spin
// in Q4 {x,y,z,w} maths and handed those 16 bytes unchanged to Gob::SetOrientation (vt+0x60, 0x004614E0, a raw store into
// Gob+0xB0). The engine keeps Gob orientations as {w,x,y,z}, so the spin {0,0,sin t/2,cos t/2} was read as a 180 deg turn
// about (0, sin t/2, cos t/2): the whole saber revolved about the camera's line of sight (the "turntable ... wide arc") and
// never rolled. Engine layout [C, exact EXE 306f3cf9 / engine analysis]:
//   Gob::Gob 0x00458B70 stores +0xB0 = 1.0f, +0xB4..+0xBC = 0 (the identity, w first);
//   SetQuaternionFromAxisAngle 0x005195A0 writes cos(a/2) to [0] and axis*sin(a/2) to [1..3];
//   CSWGuiUpgrade::Draw 0x008CCE70 (vanilla workbench spin) multiplies Gob vt+0x68 (raw copy of +0xB0) in that layout;
//   BuildTransformMatrixFromQuaternion 0x00518390 builds the rotation from [0]=w, [1]=x, [2]=y, [3]=z.
// So Q4 (the bridge's own maths) never crosses the engine boundary: to_engine()/from_engine() are the only conversions.
//
// The wanted motion: each saber lies HORIZONTAL in the view (pommel left, blade to the right), its long axis fixed on screen,
// and turns continuously only about that axis (emitter, pommel and tip stay put; the surface turns), clockwise as seen from the
// pommel for a positive rate. The mouse drag orbits the camera round the group (yaw about screen-up, then pitch about
// screen-right), the dual pair lies parallel and side by side (offset along screen-up), the staff turns about its centre.
// Composition (world = the upgitem_light Gob frame, identity):
//   orientation  q   = O * B * S(spin)          S = spin about the model hilt axis (body frame, applied first)
//   position     pos = G + O * (off - B * axis * z_mid)
//   B = rest: the shortest turn taking the model hilt axis onto screen-right (rotated by screen_roll about the line of sight);
//   O = Rot(right, pitch) * Rot(up, yaw); G = eye - back * dist (the group centre on the optical axis); off = +-dual * up.
// The model point axis*z_mid (the saber's middle) lands on G + O*off, every point on the axis is independent of spin.
#include <cmath>
#include "saber_gui_core_SABERGUI02_v001.h"

namespace kja_sabergui {

// Gob+0xB0 memory order. Everything passed to Gob vt+0x60 / Scene::AddRoom or returned by QuaternionFromYawPitchRollDegrees
// 0x00515620 is an EngineQuat.
struct EngineQuat {float w,x,y,z;};
static_assert(sizeof(EngineQuat)==16,"Gob+0xB0..+0xBC");
inline EngineQuat to_engine(const Q4& q){return {q.w,q.x,q.y,q.z};}
inline Q4 from_engine(const EngineQuat& e){return {e.x,e.y,e.z,e.w};}

struct V3 {float x,y,z;};
inline V3 v3(float x,float y,float z){return {x,y,z};}
inline V3 operator+(const V3& a,const V3& b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline V3 operator-(const V3& a,const V3& b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline V3 operator*(const V3& a,float s){return {a.x*s,a.y*s,a.z*s};}
inline float dot(const V3& a,const V3& b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V3 cross(const V3& a,const V3& b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline V3 rotate(const Q4& q,const V3& v){
    const Q4 r=quat_mul(quat_mul(q,Q4{v.x,v.y,v.z,0.f}),Q4{-q.x,-q.y,-q.z,q.w});return {r.x,r.y,r.z};}
inline Q4 axis_angle(const V3& unit,float deg){const float h=deg*0.00872664626f,s=std::sin(h);return {unit.x*s,unit.y*s,unit.z*s,std::cos(h)};}
inline Q4 normalised(const Q4& q){const float n=std::sqrt(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);
    return n>0.f?Q4{q.x/n,q.y/n,q.z/n,q.w/n}:Q4{0.f,0.f,0.f,1.f};}
// Shortest turn taking unit a onto unit b (a == -b: half turn about any axis perpendicular to a).
inline Q4 shortest_arc(const V3& a,const V3& b){
    const float c=dot(a,b);
    if(c<-0.99999f){V3 p=cross(a,v3(1.f,0.f,0.f));if(dot(p,p)<1e-6f)p=cross(a,v3(0.f,1.f,0.f));
        const float n=std::sqrt(dot(p,p));return {p.x/n,p.y/n,p.z/n,0.f};}
    const V3 x=cross(a,b);return normalised(Q4{x.x,x.y,x.z,1.f+c});
}

// ------------------------------------------------------------------------------------------------ the preview camera
// MEASURED (upgitem_light.mdl in the K2 Override, read-only node dump nodes_v001.json): camerahook41 (single) (0.9,0,-0.05),
// camerahook40 (short) (0.9,0,0.10), camerahook39 (staff) (1.4,0,0.175), all oriented q_xyzw (0.6533,0.2706,0.6533,0.2706):
// hook x -> (0,k,k), y -> (0,-k,k), z -> (1,0,0). The camera is attached to the upgitem_light Gob (CSWGuiScene slot 0, added by
// CSWGuiScene::AddModel_2 0x00418360 -> CreateAreaSunModel 0x00462320 -> Gob::Gob identity; nothing reorients it) [C].
// Camera::Render 0x0047F320 calls gluPerspective(field_of_view_degrees, viewport w/h): the 22.73 deg is VERTICAL [C].
// ASSUMED: the eye looks along hook -Z with hook +Y up (GL; hook +Z points away from the saber) -> view case A below.
// Case B (INI saber01_gui_orbit_flip=1) is the same camera turned 180 deg about Z: the reading in which the hooks inherit the
// gui3D_room AddRoom bytes {0,0,0,1} (a 180 deg turn in {w,x,y,z}). A wrong case shows the saber VERTICAL (not diagonal), so the
// first live frame settles it; both rest pose and orbit axes follow the one basis.
struct ViewBasis {V3 right,up,back,eye;};   // back = towards the eye; (right, up, back) is right-handed in both cases
inline ViewBasis preview_view(Family f,bool case_b){
    const float k=0.70710678f,hx=f==Family::staff?1.4f:0.9f,hz=f==Family::single?-0.05f:(f==Family::short_blade?0.10f:0.175f);
    if(!case_b)return {v3(0.f,k,k),v3(0.f,-k,k),v3(1.f,0.f,0.f),v3(hx,0.f,hz)};
    return {v3(0.f,-k,k),v3(0.f,k,k),v3(-1.f,0.f,0.f),v3(-hx,0.f,hz)};
}
constexpr float preview_fov_deg=22.7299995f;   // Camera vt+0x44 argument 0x41B5CED9 (UpdateItemPreview 0x008CD716) [C]
constexpr float preview_aspect=732.f/262.f;    // the v2 3D_SABER view at 1920x1040 (v013 live log "view=993,255 732x262")

// Pommel-to-blade-tip extent along the model hilt axis z (MEASURED, model space): single -0.224..1.103 (SBC v005 hilts:
// pommels -0.185..-0.224, blade glow planes 0.078..1.103), short -0.156..0.913 (K2 BIF w_shortsbr_001..004), staff
// -1.031..1.387 (centre 0.178 = the staff hilt centre). One span per family, so a hilt change keeps the framing.
struct Span {float lo,hi;};
inline Span saber_span(Family f){
    return f==Family::single?Span{-0.224f,1.103f}:(f==Family::short_blade?Span{-0.156f,0.913f}:Span{-1.031f,1.387f});}

struct ScrewView {
    float spin_deg=0.f, yaw_deg=0.f, pitch_deg=0.f;   // spin: + = clockwise seen from the pommel; yaw/pitch: the drag orbit
    float screen_roll_deg=0.f;                         // extra rest turn about the line of sight (0 = horizontal, pommel left)
    float fov_deg=preview_fov_deg, aspect=preview_aspect;
    float margin=1.08f, dist_m=0.f;                    // dist 0 = fit the whole saber into the view width
    float dual_offset=0.045f; int roll_axis=2; bool case_b=false;
};
struct ScrewPose {Q4 q; V3 pos; float dist; V3 centre;};
inline V3 model_axis(int a){return a==0?v3(1.f,0.f,0.f):(a==1?v3(0.f,1.f,0.f):v3(0.f,0.f,1.f));}
inline float fit_distance(Family f,const ScrewView& v,int hands){
    if(std::isfinite(v.dist_m)&&v.dist_m>0.f)return v.dist_m<0.25f?0.25f:(v.dist_m>8.f?8.f:v.dist_m);
    const Span s=saber_span(f);const float half=0.5f*(s.hi-s.lo);
    const float fov=std::isfinite(v.fov_deg)&&v.fov_deg>1.f&&v.fov_deg<170.f?v.fov_deg:preview_fov_deg;
    const float asp=std::isfinite(v.aspect)&&v.aspect>0.2f&&v.aspect<20.f?v.aspect:preview_aspect;
    const float m=std::isfinite(v.margin)&&v.margin>=1.f&&v.margin<=2.f?v.margin:1.08f;
    const float t=std::tan(fov*0.00872664626f);
    const float dh=half*m/(t*asp), dv=((hands==2?v.dual_offset:0.f)+0.06f)*m/t;   // 0.06 m: hilt radius + blade core glow
    const float d=dh>dv?dh:dv;return d<0.25f?0.25f:(d>8.f?8.f:d);
}
// The rest turn B (model hilt axis -> screen-right rolled by screen_roll about the line of sight).
inline Q4 rest_turn(const ViewBasis& b,const ScrewView& v){
    const V3 right=rotate(axis_angle(b.back,std::isfinite(v.screen_roll_deg)?v.screen_roll_deg:0.f),b.right);
    return shortest_arc(model_axis(v.roll_axis),right);
}
// The drag orbit O: a camera orbit round the group (yaw about screen-up first, then pitch about screen-right). Dragging right
// (+yaw) moves the near side of the saber right, dragging down (+pitch) moves it down.
inline Q4 orbit_turn(const ViewBasis& b,float yaw_deg,float pitch_deg){
    return quat_mul(axis_angle(b.right,std::isfinite(pitch_deg)?pitch_deg:0.f),axis_angle(b.up,std::isfinite(yaw_deg)?yaw_deg:0.f));}
inline ScrewPose screw_pose(Family f,const ScrewView& v,int hand,int hands){
    const ViewBasis b=preview_view(f,v.case_b);
    const V3 axis=model_axis(v.roll_axis);
    const Q4 S=axis_angle(axis,std::isfinite(v.spin_deg)?v.spin_deg:0.f);
    const Q4 B=rest_turn(b,v),O=orbit_turn(b,v.yaw_deg,v.pitch_deg);
    const float d=fit_distance(f,v,hands);
    const V3 G=b.eye-b.back*d;
    const Span s=saber_span(f);const float zmid=0.5f*(s.lo+s.hi);
    const V3 off=hands==2?b.up*(hand?-v.dual_offset:v.dual_offset):v3(0.f,0.f,0.f);   // main hand on top
    const V3 pos=G+rotate(O,off-rotate(B,axis*zmid));
    return {normalised(quat_mul(O,quat_mul(B,S))),pos,d,G};
}
// The continuous spin: + rate = clockwise seen from the pommel; dt in (0, 0.25] and finite, else no advance; wraps [0,360).
inline float advance_spin(float spin,float rate_deg_s,float dt){
    if(!(dt>0.f)||!std::isfinite(dt)||dt>0.25f||!std::isfinite(rate_deg_s)||!std::isfinite(spin))return std::isfinite(spin)?spin:0.f;
    float s=std::fmod(spin+rate_deg_s*dt,360.f);if(s<0.f)s+=360.f;return s;
}
// The engine's own matrix from the 16 bytes at Gob+0xB0 (BuildTransformMatrixFromQuaternion 0x00518390, [0]=w), applied to v:
// what the renderer does with an EngineQuat. Used by the offline suite to pin the byte order end to end.
inline V3 engine_apply(const float mem[4],const V3& p){
    const float w=mem[0],x=mem[1],y=mem[2],z=mem[3];
    return {(1-2*(y*y+z*z))*p.x+2*(x*y-w*z)*p.y+2*(x*z+w*y)*p.z,
            2*(x*y+w*z)*p.x+(1-2*(x*x+z*z))*p.y+2*(y*z-w*x)*p.z,
            2*(x*z-w*y)*p.x+2*(y*z+w*x)*p.y+(1-2*(x*x+y*y))*p.z};
}

} // namespace kja_sabergui
