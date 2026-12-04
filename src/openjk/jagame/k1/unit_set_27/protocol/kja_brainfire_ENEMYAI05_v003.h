#pragma once
// ENEMYAI05 v003 (Claude 2026-10-08, behaviour-lens repair): the ENEMYAI05 ranged brains OWN the fire decision.
// Shared pure header: driven by the JA glue (kja_enemyai_AIDROID02_v002.inl for GUNNER/HEAVY/HOVER grants,
// kja_enemyai05_ENEMYAI05_v003.inl for TURRET grants) and by k2/v004/tests_ENEMYAI05_v003.cpp. No engine, no globals.
//
// Why (v002 behaviour lens): AIDROID02 v001/v002 only FILTERED the stock JKA attack bit (in.fire_request = cmd->buttons &
// BUTTON_ATTACK), so a GUNNER fired only when NPC_BehaviorSet_Stormtrooper decided to shoot. Against the T3-M4 body the
// stock AI never did (shots=0 on every 103per/106per status line, MEASURED v013), and nothing in v002 proved it would.
// v003: for an ENEMYAI05 ranged grant the stock bit is ignored. Each think the brain decides itself:
//   ready  = stance, LOS (kja_brainlos v003), aligned (fire cone), aim settle / spin-up over, burst cooldown over, not
//            flinching, inside max range, the JA weapon can fire (weaponTime/fireDelay/raise), per-shot gap elapsed,
//            HOVER: not darting and fewer than 2 shots since the last dart;
//   ticket = the first shot of a burst takes one of the target's 3 fire tickets (held to the end of the burst, <= 2.5 s);
//   press  = kja_aid02::step() accepts the request (same burst/cooldown/flinch/leg rules as v001) -> the glue sets
//            BUTTON_ATTACK for exactly that think and aims yaw+pitch at the visible LOS point (NPC refire: JA PM_Weapon fires
//            once per think with the bit set; NPCs never raise weaponTime, so the brain's gap is the cadence).
// The burst size/cooldown/range come from the K2 [tactics.<profile>] grant (kja_eai04 bits). An ENEMYAI05 ranged grant without
// a deliberate tactics entry (trooper_blaster war droids) uses the AIDROID02 defaults: 8 m, 3-shot bursts, 1.5 s cooldown.
// K2 keeps the d20: a shot is a JA projectile; a hit reaches the bridge as a BLASTER01 contact and K2 rolls it.
#include "kja_enemyai_AIDROID02_v001.h"
#include <cstdint>
#include <cmath>

namespace kja_bfire {
// ENEMYAI05 ranged brain ids (kja_brain_ENEMYAI05_v002.h RangedBrain; repeated so this header stays standalone).
enum Rb : unsigned { RB_NONE=0,RB_GUNNER=1,RB_HEAVY=2,RB_HOVER=3,RB_TURRET=4 };
constexpr int FireTickets=3,FireTicketMaxMs=2500,HeavySpinUpMs=800,DartMinMs=1500,DartMaxMs=2500,DartMs=400,DartShots=2;
// v004 (v017 lane): one attack-token pool per target shared with the melee coordinator (kja_brainnav_ENEMYAI05_v004.h
// kja_bpool): fire holders + committed melee weight stay below SharedAttackCap.
constexpr int SharedAttackCap=4;
constexpr float HeavySweepDps=30.f,HeavyBurstConeDeg=45.f,DartMps=2.5f,LowHpRangeBonusM=2.f;
// Per-shot gap inside a burst [P] (JA weaponData fireTime when longer): GUNNER 350 ms (3 shots in 0.7 s), HEAVY 250 ms
// (the sweep), HOVER 300 ms, TURRET 300 ms.
constexpr int GunnerGapMs=350,HeavyGapMs=250,HoverGapMs=300,TurretGapMs=300;
// The first shot must come within this window after the target is visible and in range on a fresh grant (test bound):
// turn to face (180 deg / turn_dps) + settle/spin-up + one think of slack.
inline int first_shot_window_ms(float turn_dps,int settle_ms){return int(180.f/(turn_dps>1.f?turn_dps:1.f)*1000.f)+settle_ms+200;}
inline int gap_ms(unsigned rb,int weapon_fire_ms){
    const int g=rb==RB_HEAVY?HeavyGapMs:rb==RB_HOVER?HoverGapMs:rb==RB_TURRET?TurretGapMs:GunnerGapMs;
    return weapon_fire_ms>g?weapon_fire_ms:g;
}
// v002 ranged knobs (moved here from the AIDROID02 glue so the tests run the same numbers).
inline void apply_knobs(kja_aid02::Params& p,unsigned rb,int hp,int max_hp){
    if(rb==RB_NONE)return;
    if(max_hp>0&&hp*100<max_hp*35)p.base.range_m+=LowHpRangeBonusM;   // below 35 % HP keep 2 m further out (droids never flee)
    p.point_blank_m=0.f;                                               // player inside 3 m: a backstep leg (turn, then walk)
    if(rb==RB_HEAVY){p.settle_ms=HeavySpinUpMs;p.burst_cone_deg=HeavyBurstConeDeg;} // spin-up, then a sweep
}
// HEAVY sweep: an open burst turns at most 30 deg/s.
inline float turn_cap(const kja_aid02::Params& p,unsigned rb,const kja_aid02::State& st){return rb==RB_HEAVY&&st.shots>0?HeavySweepDps:p.turn_dps;}
// Effective range: beyond range + 2 band AIDROID02 closes in (W_FAR) instead of shooting.
inline float max_range_m(const kja_aid02::Params& p){return p.base.range_m+2.f*kja_eai04::band(p.base);}

struct State {
    bool ticket=false;int target=-1,since=0;
    int last_shot=-100000,first_shot=-1,entered=-1;
    uint32_t denied=0,presses=0,settles=0,not_ready_weapon=0;bool settling=false;
    int dart_at=0,dart_until=0,dart_side=1,dart_shots=0;uint32_t darts=0;
};
struct Ctx {
    int now=0;int target=-1;          // target entity number (ticket pool key)
    int holders=0;                    // OTHER live brains holding a fire ticket on this target
    int pressure=0;                   // v004: committed melee weight of the ENEMYAI05 brains on this target (shared pool)
    bool weapon_ready=true;           // JA weapon can fire this think
    int gap=GunnerGapMs;float dist_m=0.f;
};
struct Out { kja_aid02::Out o;bool press=false,ticket_taken=false,denied=false,settling=false,first=false;int first_ms=-1; };

inline bool ready(const kja_aid02::Params& p,unsigned rb,const kja_aid02::In& in,const kja_aid02::State& st,const State& s,const Ctx& c){
    if(!in.visible||!st.init||st.mode!=kja_aid02::M_STANCE)return false;
    if(c.now<st.flinch_until||c.now<st.cooldown_until||c.now<st.settle_until||!st.aligned)return false;
    if(c.dist_m>max_range_m(p)||c.now-s.last_shot<c.gap)return false;
    if(rb==RB_HOVER&&(c.now<s.dart_until||s.dart_shots>=DartShots))return false;
    return true;
}
// One think. `in` is the AIDROID02 input WITHOUT the stock fire bit (fire_request is decided here).
// DAMAGE01 v004: fire_cone_deg = first-shot facing cone passed to kja_aid02::step (default = v003 behaviour; the JA lethality
// Snap lever widens it for GUNNER grants while ExactAim aims each bolt at the hull).
inline Out think(const kja_aid02::Params& p,unsigned rb,kja_aid02::In in,kja_aid02::State& st,State& s,const Ctx& c,float fire_cone_deg=kja_aid02::FireConeDeg){
    Out r;if(s.entered<0)s.entered=c.now;
    // Settle before EVERY burst (design 6.6): the cooldown ends into a fresh aim settle / spin-up.
    if(st.cooldown_until>0&&c.now>=st.cooldown_until&&st.shots==0&&st.settle_until<st.cooldown_until+p.settle_ms)
        st.settle_until=st.cooldown_until+p.settle_ms;
    if(s.ticket&&(s.target!=c.target||c.now-s.since>FireTicketMaxMs)){s.ticket=false;s.target=-1;}
    bool want=ready(p,rb,in,st,s,c);
    if(want&&!c.weapon_ready){want=false;++s.not_ready_weapon;}
    if(want&&!s.ticket){
        if(c.holders<FireTickets&&c.holders+(c.pressure>0?c.pressure:0)<SharedAttackCap){s.ticket=true;s.target=c.target;s.since=c.now;r.ticket_taken=true;}
        else{want=false;++s.denied;r.denied=true;}
    }
    in.fire_request=want;
    r.o=kja_aid02::step(p,in,st,fire_cone_deg);
    if(r.o.shot){r.press=true;s.last_shot=c.now;++s.presses;if(rb==RB_HOVER)++s.dart_shots;
        if(s.first_shot<0){s.first_shot=c.now;r.first=true;r.first_ms=c.now-s.entered;}}
    if(r.o.burst_end||r.o.flinched||r.o.mode==kja_aid02::M_LEG){s.ticket=false;s.target=-1;}
    r.settling=r.o.mode==kja_aid02::M_STANCE&&st.aligned&&in.visible&&c.now<st.settle_until&&c.now>=st.cooldown_until;
    if(r.settling&&!s.settling)++s.settles;s.settling=r.settling;
    return r;
}
// HOVER darts (design 7.1): every 1.5-2.5 s a 0.4 s lateral dart (the tell), then a 2-shot window. A dart closes the open
// burst (counts as a burst) and frees the fire ticket. Returns true while darting; side = -1|+1.
inline bool dart_tick(State& s,kja_aid02::State& st,int now,float r1,bool stance_visible,int& side){
    side=s.dart_side;if(!stance_visible)return now<s.dart_until;
    if(!s.dart_at)s.dart_at=now+DartMinMs+int(r1*float(DartMaxMs-DartMinMs));
    if(now>=s.dart_at&&now>=s.dart_until){
        s.dart_until=now+DartMs;s.dart_side=r1<.5f?-1:1;s.dart_shots=0;++s.darts;
        s.dart_at=now+DartMs+DartMinMs+int(r1*float(DartMaxMs-DartMinMs));
        if(st.shots>0){st.shots=0;++st.bursts;}s.ticket=false;s.target=-1;
    }
    side=s.dart_side;return now<s.dart_until;
}

// ---- TURRET (stationary ENEMYAI05 ranged grants): 700 ms laser lock, 3-shot bursts, 1.5 s cool, 90 deg/s turn cap -------
constexpr int TurretLockMs=700,TurretBurst=3,TurretCoolMs=1500;constexpr float TurretTurnDps=90.f,TurretConeDeg=12.f;
struct Turret {
    int lock_until=0,cool_until=0,shots=0,last_shot=-100000,first_shot=-1,entered=-1;bool locked=false;
    uint32_t bursts=0,held=0,presses=0,hidden=0;
};
struct TurretOut { bool press=false,first=false,aiming=false;int first_ms=-1; };
// err_deg = facing error after this think's turn; visible = kja_brainlos verdict; weapon_ready as above.
inline TurretOut turret_think(Turret& z,int now,float err_deg,bool visible,bool weapon_ready,int gap){
    TurretOut r;if(z.entered<0){z.entered=now;z.lock_until=now+TurretLockMs;}
    const bool aligned=std::fabs(err_deg)<=TurretConeDeg;
    if(!aligned||!visible){z.locked=false;if(z.lock_until<now+TurretLockMs)z.lock_until=now+TurretLockMs;if(!visible)++z.hidden;} // re-acquire
    else z.locked=true;
    const bool allow=z.locked&&now>=z.lock_until&&now>=z.cool_until&&weapon_ready&&now-z.last_shot>=gap;
    if(allow){r.press=true;z.last_shot=now;++z.presses;if(z.first_shot<0){z.first_shot=now;r.first=true;r.first_ms=now-z.entered;}
        if(++z.shots>=TurretBurst){z.shots=0;z.cool_until=now+TurretCoolMs;z.lock_until=z.cool_until+TurretLockMs;++z.bursts;}}
    else if(z.locked&&now>=z.lock_until&&now>=z.cool_until)++z.held;
    r.aiming=now<z.lock_until;
    return r;
}
}
