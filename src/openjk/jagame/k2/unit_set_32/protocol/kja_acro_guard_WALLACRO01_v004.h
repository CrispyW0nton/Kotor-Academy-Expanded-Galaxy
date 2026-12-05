// WALLACRO01 v004 (Claude 2026-10-08). Reach guard for the K2-controlled player's JKA wall acrobatics.
// Pure arithmetic + a small take-off record: no game types, so the x86 offline tests run the same code the JA DLL runs.
// Supersedes kja_acro_guard_WALLACRO01_v003.h. v004 change (review of v003, lens 2: every way of starting a flight):
//   * relocation epoch: the take-off record is only valid where the player took off. Pmove reports where it left the
//     player (pmove_end); at its next frame FP02 compares (relocated). Any move outside Pmove (KJA TELEPORT command, K2
//     follow / handback, ReleaseFollow / Unstick, trigger_teleport, a mover push, being held by a creature) drops the record
//     and the flight: nothing gains height until the next live frame on WORLD ground (Closed). MEASURED in the v004 harness
//     on the v003 stage: a record carried to a lower airborne pose let wall kicks rise up to 386 u with no world ground there.
// v003 changes (review of v002):
//   * world ground only: the take-off record is refreshed only while the player stands on the world (ENTITYNUM_WORLD).
//     Standing on a dynamic standable (an NPC's head, a prop, a mover) drops the record and closes every acrobatic height
//     gain, so the plcaa ring bound depends on the static brush tops alone (180 + 226 = 406 < 432).
//   * per-frame hold: an acrobatic push arms the record for the rest of that flight (until ground); Pmove then re-clamps
//     the upward speed at EVERY frame entry with the gravity that Pmove itself is about to use. The clamps made outside
//     Pmove (G_CheckClampUcmd, which reads ps.gravity) no longer decide safety, so the guard does not depend on
//     ClientThink_real resetting ps.gravity before G_CheckClampUcmd, nor on ps.gravity staying constant mid-flight.
//
// Rule (unchanged): a guarded acrobatic may lift the feet no higher than a capped Force jump could reach,
//     ledge_top <= last_world_ground_feet + reach,     reach = forceJumpHeightMax[min(VERT01 global cap, module cap)].
// forceJumpHeightMax is stock JA's own "ledge reach" (wp_saber.cpp: jump height + stepheight 18 + crouchdiff 24), so the
// guard reserves both stock terms inside the reach:
//   * the mid-air crouch tuck (bg_pmove PM_CheckDuck raises the origin, and the feet, by standheight - crouchheight)
//     unless the player is already tucked in the air (then the origin already carries it);
//   * one step-up (STEPSIZE 18; PM_StepSlideMove may step onto a ledge in the air once the climb has stopped).
// Gravity: Pmove halves gravity while PMF_SLOW_MO_FALL is set (bg_pmove Pmove start/end). Every wall move sets that flag or
// may fly with it set, so the guard always uses the lowest gravity a flight can have: half of the unhalved base gravity.
// The stock force-jump height cut (bg_pmove PM_AirMove) only ever lowers a flight further; the guard does not rely on it
// (it is off whenever FP02 fails closed to Force Jump 0).
#pragma once
#include <cmath>
namespace kja_acro_guard {
constexpr float slow_mo_factor=0.5f; // bg_pmove: pm->ps->gravity *= 0.5 while PMF_SLOW_MO_FALL
constexpr float stock_step=18.f;     // bg_public.h STEPSIZE
constexpr float relocate_eps=0.5f;   // v004: farther than this from where Pmove left the player = relocated outside Pmove
inline float flight_gravity(float base_gravity){return base_gravity*slow_mo_factor;}
// Height an upward speed still gains at the given gravity (infinite when there is no gravity: never "within reach").
inline float rise(float vz,float g){if(!(vz>0))return 0.f;return g>0?vz*vz/(2.f*g):INFINITY;}
// Rise allowed above origin z for a take-off at ground_z (origin) with this reach and the reserved tuck/step terms.
inline float room(float z,float ground_z,float reach,float tuck,float step){return ground_z+reach-tuck-step-z;}
inline bool apex_ok(float apex_z,float ground_z,float reach,float tuck,float step){
    return reach>0&&std::isfinite(apex_z)&&room(apex_z,ground_z,reach,tuck,step)>=0;
}
// Largest upward speed whose apex (at the lowest flight gravity) stays inside the room. Falling speeds pass unchanged.
inline float clamp_up(float z,float vz,float ground_z,float reach,float base_gravity,float tuck,float step){
    if(!(vz>0))return vz;
    const float g=flight_gravity(base_gravity);
    if(!(g>0)||!(reach>0))return 0.f;
    const float r=room(z,ground_z,reach,tuck,step);if(!(r>0))return 0.f;
    const float limit=std::sqrt(2.f*g*r);return vz<limit?vz:limit;
}
// Take-off record, owned by FP02 (the only writer of the player's Force levels).
//   begin_frame: every FP02 frame before any early return. On the ground the record and the flight are dropped (nothing
//                can start without a live frame: FP_LEVITATION is 0). In the air both are KEPT, so a move already under
//                way stays clamped when FP02 stops being live (GUI, Classic, peer loss) instead of flying unguarded.
//   live_frame:  live FP02 frame whose request carries the WALLACRO01 bit: refresh the take-off height while standing on
//                the WORLD (v003), and the module reach while the record is valid. reach_now 0 (VERT01 closed/incoherent)
//                closes every move. Standing on anything else (NPC, prop, mover) leaves the record dropped: Closed.
//   note_push:   an acrobatic push asked for upward speed: guard every following frame of this flight (v003).
//   hold_up:     Pmove frame entry: re-clamp the upward speed of a guarded flight with this frame's base gravity (v003).
//   reset:       new actor/area epoch: no stale take-off height.
//   pmove_end:   Pmove end, after the move and the on-ground reset (v004): where Pmove left the player.
//   relocated:   every FP02 frame, before any early return (v004): moved since pmove_end (or a non-finite origin) -> reset;
//                the new position becomes the comparison point, so a relocation is counted once.
// Mode: Enforce with a valid record; Closed once a WALLACRO01 bridge has been seen but no take-off height is known
// (no height gain at all); Stock only for a pre-WALLACRO01 bridge (stock JKA behaviour, v013 pairing).
struct Guard {
    enum Mode{Stock,Enforce,Closed};
    bool valid=false,seen=false,flight=false,have_end=false;float ground_z=0,reach=0,end[3]={0,0,0};
    void reset(){valid=false;flight=false;}
    void begin_frame(bool on_ground){if(on_ground){valid=false;flight=false;}}
    void live_frame(bool on_ground,bool on_world,float origin_z,float reach_now){
        seen=true;if(on_ground&&on_world&&std::isfinite(origin_z)){valid=true;ground_z=origin_z;}
        if(valid)reach=std::isfinite(reach_now)&&reach_now>0?reach_now:0.f;
    }
    void note_push(float vz){if(vz>0)flight=true;}
    Mode mode()const{return valid?Enforce:(seen?Closed:Stock);}
    bool reach_ok(float apex_z,float tuck,float step=stock_step)const{
        switch(mode()){case Stock:return true;case Closed:return false;default:return apex_ok(apex_z,ground_z,reach,tuck,step);}
    }
    float clamp_up(float z,float vz,float base_gravity,float tuck,float step=stock_step)const{
        switch(mode()){case Stock:return vz;case Closed:return vz>0?0.f:vz;
        default:return kja_acro_guard::clamp_up(z,vz,ground_z,reach,base_gravity,tuck,step);}
    }
    float hold_up(float z,float vz,float base_gravity,float tuck,float step=stock_step)const{
        return flight?clamp_up(z,vz,base_gravity,tuck,step):vz;
    }
    void pmove_end(const float* o){have_end=true;end[0]=o[0];end[1]=o[1];end[2]=o[2];}
    bool relocated(const float* o){
        if(!have_end)return false;
        const float dx=o[0]-end[0],dy=o[1]-end[1],dz=o[2]-end[2];
        if(dx*dx+dy*dy+dz*dz<=relocate_eps*relocate_eps)return false;
        reset();pmove_end(o);return true;
    }
};
} // namespace kja_acro_guard
