#pragma once
// FPV07 v002 (Claude integrator, C008A-FIX 2026-10-06): review REVIEW_director-items-fidelity.md D1 (HIGH).
// The c007 v002 blips at 17:56:16.28 and 17:56:26.28 were INVALID-POSE blips, not stale-block blips: no LIVEDROP was
// logged at either (live control stayed on), so the JA block was fresh (age <= KJA_STALE_MS) and running, and the term
// that failed PeerSample::good() was valid_pose (JA logged FPV05 eye collision_limited=1 beside both). The Authority and
// the Controller already bridge an invalid pose for 100 ms with the last valid-pose block (core_v001.h Controller::tick),
// but v001 of this debounce released at once on !pose_ok, so the flash would recur.
// v002 adds that same bridge in front of the v001 Debounce (unchanged):
//   - a valid-pose block is remembered with the K2 clock it was seen at;
//   - an invalid-pose block that is itself fresh is replaced by the remembered block when that one was seen no more than
//     min(100 ms, hold_ms) ago, exactly like Controller::tick, and the Debounce then sees pose_ok=true with the
//     substituted block's age (so the FP hold can never outlive control.active, which the Authority keeps for the same
//     100 ms and drops after it);
//   - past that window, or on a stale invalid block, pose_ok=false releases at once (v001);
//   - hold_ms 0 disables the bridge too: the c007 behaviour exactly.
// Pure: no Windows, no game memory. The bridge (first_person_bridge_FPV01_v003.inl) and tests_FPV07_v002.cpp share
// boundary_bridged().
#include <algorithm>
#include "first_person_debounce_FPV07_v001.h"
#include "handoff_peer_VERT04_v001.h"
namespace kja_fpv07 {
constexpr double pose_bridge_max_ms=100.0; // the Authority/Controller invalid-pose bridge (core_v001.h:79-80)
struct PoseBridge {
    kja_ja_block good{};double good_at=0;bool have=false;
    bool bridging=false;double bridge_since=0;     // inside one invalid-pose episode that is being bridged
    // Edge counters for the bridge's KjaFrame report (never logged from render paths).
    uint32_t episodes=0,recovered=0,refused=0;unsigned last_errors=0;double last_bridged_ms=0,max_bridged_ms=0;
    void reset(){have=bridging=false;good_at=bridge_since=0;}
    // j: this evaluation's whole JA block; age_ms its age. Returns pose_ok for the Debounce. On true, j is the current
    // valid-pose block or the remembered one.
    bool step(kja_ja_block& j,double age_ms,double hold_ms,double now_ms){
        if(kja::valid_pose(j)){
            if(bridging){++recovered;last_bridged_ms=now_ms>bridge_since?now_ms-bridge_since:0;
                if(last_bridged_ms>max_bridged_ms)max_bridged_ms=last_bridged_ms;bridging=false;}
            good=j;good_at=now_ms;have=true;return true;
        }
        const double window=std::min(pose_bridge_max_ms,hold_ms);
        if(have&&window>0&&age_ms<=KJA_STALE_MS&&now_ms>=good_at&&now_ms-good_at<=window){
            if(!bridging){bridging=true;bridge_since=now_ms;++episodes;last_errors=kja_handoff::pose_errors(j);}
            j=good;return true;
        }
        if(bridging){++refused;last_bridged_ms=now_ms>bridge_since?now_ms-bridge_since:0;bridging=false;}
        else if(have)++refused;
        last_errors=kja_handoff::pose_errors(j);have=false; // the next valid pose starts a new memory
        return false;
    }
};
// fpv01_boundary's composition in v003 of the bridge .inl: pose bridge, then the v001 freshness debounce.
inline bool boundary_bridged(Debounce& d,PoseBridge& p,kja_ja_block j,bool live,bool active,bool action,bool owner,
                             bool focus,bool paused,bool gui,bool scripted,bool alive,uint64_t clock,uint64_t freq){
    const double now=freq?1000.0*double(clock)/double(freq):0.0;
    const bool pose_ok=p.step(j,kja::age_ms(j.qpc,clock,freq),d.hold_ms,now);
    return boundary(d,live,active,action,owner,focus,paused,gui,scripted,alive,kja::age_ms(j.qpc,clock,freq),pose_ok,
                    j.flags,now);
}
}
