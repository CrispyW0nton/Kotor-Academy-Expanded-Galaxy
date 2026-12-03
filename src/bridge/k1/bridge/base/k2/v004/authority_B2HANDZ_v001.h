#pragma once
// B2HANDZ v002 (Claude 2026-10-08, telos BLOCKER 2 review fix "K2->JA gate only in Runtime::to_ja"). GPL-2.0-only.
// Production v013 runs plain mode (live.log "GUI03 safe_handoff=0"): handoff_step() returns at once to this Authority, so
// Runtime::to_ja (and its v001 B2HANDZ gate) runs only on VERT05 live-on attempts. Every other K2->JA hand-back is decided
// here, at K2's feet, with no ground test on either side (JA's RESUME_SAFE / exact_clear is a box test: a box at z=0 in the
// void is "clear"):
//   - the DL13 resume after a dialogue, cutscene, GUI or pause (strict ack, INT04 yaw-only accept, MODRT02 1.5 s fallback);
//   - the INT04 lease release and the CM01 classic-round release (JA follows K2, then owns from that pose);
//   - the need_sync TELEPORT re-sync (motion.enable at K2's feet; the INT04 D2 heal re-sync).
// This Authority = kja_int04::Authority + a ground gate evaluated on exactly those frames: K2 drives the body
// (script_hold / resume_wait / classic_hold / !synced) and nothing native blocks a release (no GUI, pause, dialogue,
// cutscene, script reason, classic round or lease). The bridge hook (handback_bridge_B2HANDZ_v002.inl b2z_authority_check)
// tests K2's feet with kja_b2z (handback_z_B2HANDZ_v002.h): kept -> unchanged INT04 behaviour; repaired (K2 SetPosition onto
// the reference floor) or not K2-valid -> this frame runs as a DL13 script hold (reason RESUME: BLOCKED, owner K2, JA
// following K2), so no path above can hand JA a groundless point. When the gate clears, the ordinary DL13 resume (new epoch,
// strict ack incl. JA's RESUME_SAFE at the now valid feet) hands the body back. Unchanged when the hook is unset (tests of
// the INT04 header keep their own Authority) or when the gate keeps the feet. The bridge ends Live honestly if a hold lasts
// [kja] handback_z_hold_ms (unsafe-ground).
#include "authority_INT04_v001.h"

namespace kja_b2z {
struct Authority:kja_int04::Authority {
    // Returns true = hold this frame. May repair h.feet (a committed K2 SetPosition) before holding.
    bool (*ground_check)(kja::HostState& h)=nullptr;
    bool ground_hold=false;
    uint32_t ground_checks=0,ground_hold_frames=0,ground_hold_episodes=0;
    // K2 drives the body and JA may take it over at K2's feet on this or a following frame.
    bool k2_owned()const{return script_hold||resume_wait||classic_hold||!synced;}
    bool release_possible(const kja::HostState& h)const{
        return h.player_valid&&h.native_qualified&&h.foreground&&!h.gui&&!h.paused&&!h.dialogue&&!h.cutscene
            &&!h.scripted_reason&&!(combat_mode==KJA_COMBAT_CLASSIC&&h.classic_round)&&!lease;
    }
    void step(const kja::HostState& h,bool header_ok,const kja_ja_block* j,uint64_t clock,uint64_t freq,kja_k2_block& k,kja::Pose& pose){
        const bool was=ground_hold;ground_hold=false;
        kja::HostState hh=h;
        if(ground_check&&requested&&k2_owned()&&release_possible(h)){++ground_checks;ground_hold=ground_check(hh);}
        if(ground_hold){++ground_hold_frames;if(!was)++ground_hold_episodes;hh.scripted_reason=KJA_SCRIPT_RESUME;}
        kja_int04::Authority::step(hh,header_ok,j,clock,freq,k,pose);
    }
};
} // namespace kja_b2z
