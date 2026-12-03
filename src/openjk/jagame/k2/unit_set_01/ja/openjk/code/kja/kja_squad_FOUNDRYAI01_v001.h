#pragma once
// FOUNDRYAI01 v001 (Claude lane, 2026-11-07): squad tactics for JA-owned HOSTILE blaster grants that carry no ENEMYAI04 /
// AIDROID02 tactics flags (the humanoid Sith soldier / trooper / heavy / sniper profiles). Pure header: no engine, no Windows,
// no globals, so the offline simulation compiles exactly this file.
//
// Why (director Nov 7: "blaster weilding AI in the foundry ... stay in one place"): the stock JKA squad commander moves troopers
// ONLY to authored combat points (AI_Stormtrooper.cpp ST_Commander -> NPC_FindCombatPointRetry) and the converted KJA maps have
// none (kja_kja_foundry.bsp = worldspawn + info_player_start), so nobody gets a move goal; the ENEMY02 v001 fallback strafe
// writes a usercmd but never a speed, and NPC speed only comes from STEER under USENEWNAVSYSTEM (g_active.cpp ClientAlterSpeed
// is skipped for NPCs), so PM_CmdScale is 0 and the squad stands still. This controller replaces that fallback for those
// grants: it derives tactical points at run time from traces (works on every KJA arena / Telos module without map edits),
// keeps role range bands, takes cover with peek spots, flanks, advances, retreats, evades a saber in reach, falls back once
// when hurt and asks NPCMODES01 for Power shots. The stock JKA stormtrooper behaviour still picks the enemy, faces, aims and
// presses fire; K2 keeps the d20, damage, death and loot.
// Difficulty (PACE01: aggression + concurrency, never HP) = JA g_spskill 0..3 -> Tier.
#include <cmath>
#include <cstdint>

namespace kja_fai01 {
enum Role : int { R_ASSAULT=0,R_SUPPORT=1,R_MARKSMAN=2,R_COUNT };
inline const char* role_name(int r){static const char* n[]={"assault","support","marksman"};return r>=0&&r<R_COUNT?n[r]:"?";}
// kja_blaster simulation: 1 pistol, 2 rifle, 3 repeater (heavy), 4 disruptor (sniper)
inline int role_for(unsigned simulation){return simulation==3u?R_SUPPORT:simulation==4u?R_MARKSMAN:R_ASSAULT;}
enum Phase : int { P_ENGAGE=0,P_COVER,P_HIDE,P_PEEK,P_FLANK,P_ADVANCE,P_RETREAT,P_EVADE,P_REPOSITION,P_FALLBACK,P_POWER,P_COUNT };
inline const char* phase_name(int p){
    static const char* n[]={"engage","cover","hide","peek","flank","advance","retreat","evade","reposition","fallback","power"};
    return p>=0&&p<P_COUNT?n[p]:"?";}
// Phases that travel to a planned point and therefore hold a squad mover token.
inline bool moving(int p){return p==P_COVER||p==P_FLANK||p==P_ADVANCE||p==P_REPOSITION||p==P_FALLBACK;}
enum Kind : int { K_NONE=-1,K_COVER=0,K_FLANK,K_ADVANCE,K_RETREAT,K_VISIBLE,K_FALLBACK,K_EVADE,K_COUNT };
inline const char* kind_name(int k){static const char* n[]={"cover","flank","advance","retreat","visible","fallback","evade"};
    return k>=0&&k<K_COUNT?n[k]:"none";}
inline int phase_of(int k){static const int p[]={P_COVER,P_FLANK,P_ADVANCE,P_RETREAT,P_REPOSITION,P_FALLBACK,P_EVADE};
    return k>=0&&k<K_COUNT?p[k]:P_ENGAGE;}

struct Tier {
    int movers;                 // squad members allowed to travel at once (bounding overwatch: the rest shoot)
    int plan_min_ms,plan_max_ms;// decision window
    float cover_pct,flank_pct;  // chance per decision to seek cover / flank when in band
    int power_cd_ms;            // per-NPC Power shot cooldown
    int power_concurrent;       // squad members charging Power at once
    float evade_m;              // a saber user this close -> evade
    int hide_ms,peek_ms;        // cover cycle
    float press;                // forward bias while engaging (0 = hold range)
    int evade_cd_ms;            // minimum gap between evades (a trooper backs off, it does not kite forever)
};
inline int clampi(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
inline Tier tier(int skill){
    static const Tier t[4]={
        {1,2600,4200,35.f,15.f,15000,1,3.5f,1900,2300,0.00f,4000},   // easy: one mover, slow decisions, rare Power
        {2,1900,3300,45.f,30.f,10000,1,4.0f,1600,2100,0.05f,3000},   // normal
        {3,1400,2600,50.f,45.f, 7500,1,4.5f,1300,1900,0.10f,2200},   // hard (K2 difficulty 2 = g_spskill 2)
        {4,1100,2100,55.f,55.f, 6000,2,5.0f,1100,1700,0.15f,1800}};  // very hard
    return t[clampi(skill,0,3)];
}
struct Band { float range_m,band_m; };
inline Band band_for(int role){return role==R_MARKSMAN?Band{20.f,4.f}:role==R_SUPPORT?Band{13.f,3.5f}:Band{9.f,3.f};}

// ---- tactical point scoring ---------------------------------------------------------------------------------------
// Every position is in metres in the world XY plane relative to the NPC itself. The glue fills Cand from traces.
struct Cand { float x=0,y=0;bool ok=false,hidden=false,peek=false,visible=false; };
struct Mate { float x=0,y=0; };
struct Ctx { float tx=0,ty=0;Band band{9.f,3.f};Mate mates[8];int nmates=0; };
inline float len(float x,float y){return std::sqrt(x*x+y*y);}
// Smallest angle (degrees) at the target between the candidate and any squadmate: flanking spreads the squad around the target.
inline float spread_deg(const Cand& c,const Ctx& x){
    const float ax=c.x-x.tx,ay=c.y-x.ty,al=len(ax,ay);if(al<1e-3f)return 0.f;float best=180.f;
    for(int k=0;k<x.nmates&&k<8;++k){const float bx=x.mates[k].x-x.tx,by=x.mates[k].y-x.ty,bl=len(bx,by);if(bl<1e-3f)continue;
        float c0=(ax*bx+ay*by)/(al*bl);c0=c0>1.f?1.f:c0<-1.f?-1.f:c0;const float a=std::acos(c0)*57.29578f;if(a<best)best=a;}
    return best;
}
inline float score(int kind,const Cand& c,const Ctx& x){
    if(!c.ok)return -1e9f;
    const float dT=len(x.tx-c.x,x.ty-c.y),travel=len(c.x,c.y);
    float s=-.35f*travel;
    const float off=std::fabs(dT-x.band.range_m),over=off>x.band.band_m?off-x.band.band_m:0.f;
    const float rangeW=(kind==K_ADVANCE||kind==K_RETREAT||kind==K_FLANK)?2.f:1.f;
    s-=over*1.2f*rangeW;
    for(int k=0;k<x.nmates&&k<8;++k){
        const float mx=x.mates[k].x,my=x.mates[k].y,d=len(c.x-mx,c.y-my);
        if(d<3.f)s-=(3.f-d)*3.f;                                  // squad spacing
        // no line-ups: a mate within 1.2 m of my candidate->target lane, between us
        const float lx=x.tx-c.x,ly=x.ty-c.y,ll=len(lx,ly);
        if(ll>1e-3f){const float along=((mx-c.x)*lx+(my-c.y)*ly)/ll,lat=std::fabs((mx-c.x)*ly-(my-c.y)*lx)/ll;
            if(along>0.f&&along<ll&&lat<1.2f)s-=4.f;}
    }
    const float sep=x.nmates?spread_deg(c,x):90.f,sepN=(sep>90.f?90.f:sep)/90.f;
    switch(kind){
    case K_COVER:   s+=c.hidden?(c.peek?9.f:3.f):-6.f;s+=sepN*1.5f;break;
    case K_FLANK:   s+=sepN*8.f+(c.visible?2.f:-3.f)+(c.hidden&&c.peek?2.f:0.f);break;
    case K_ADVANCE:
    case K_RETREAT: s+=(c.visible?3.f:-1.f)+(c.hidden&&c.peek?2.5f:0.f)+sepN*2.f;
                    if(kind==K_RETREAT&&dT<x.band.range_m-x.band.band_m)s-=4.f;break;
    case K_VISIBLE: if(!c.visible)return -1e9f;s+=4.f+sepN*2.f;break;
    case K_FALLBACK:s+=(dT>=x.band.range_m+3.f?4.f:-4.f)+(c.hidden?6.f:0.f)+(c.peek?2.f:0.f);break;
    case K_EVADE:   s+=(dT<8.f?dT:8.f)*1.5f+(c.visible?1.f:0.f)-.15f*travel;break;
    default: break;
    }
    return s;
}

// ---- per-think decision -------------------------------------------------------------------------------------------
struct In {
    int now=0;float tx=0,ty=0;          // target relative to the NPC (m)
    bool visible=true;                   // the NPC has a line of fire to the target
    int hp=0,max_hp=0;                   // K2 HP mirror
    bool target_saber=false;             // target holds a lit saber
    bool goal=false;float gx=0,gy=0;     // current goal relative to the NPC (glue-owned absolute point)
    bool peek=false;float px=0,py=0;     // peek spot of the current cover goal (relative)
    int movers=0,squad=1,power_busy=0;   // squad state (others only)
    bool blocked=false;                  // the glue could not step toward the goal this think
    float r1=.5f,r2=.5f,r3=.5f;          // uniform draws in [0,1)
};
struct Out {
    int phase=P_ENGAGE,prior=P_ENGAGE;bool changed=false;
    int plan=K_NONE;                     // kind the glue must search this think
    float mx=0,my=0,speed=0;             // unit world direction and speed fraction (1 run, ~.45 walk)
    bool duck=false,hold_fire=false,power=false,goal_done=false;
};
constexpr int ReactMs=350,HiddenMs=700,GoalMinMs=900,GoalMaxMs=4500,PowerWindowMs=2600,RetryMs=600;
constexpr float ReachM=.5f,WalkSpeed=.45f;
struct State {
    uint32_t id=0,epoch=0;bool init=false;
    int phase=P_ENGAGE,phase_since=0,next_plan=0;
    bool goal=false;int goal_kind=K_NONE,goal_until=0;
    int strafe_sign=1,strafe_until=0,next_strafe=0;
    int last_hp=0,react_until=0,react_sign=1;bool fell_back=false;
    int hidden_since=-1,cycle_until=0;bool in_cover=false;
    int power_at=0,power_until=0,evade_at=0;
    uint32_t plans=0,covers=0,flanks=0,advances=0,retreats=0,evades=0,repositions=0,fallbacks=0,powers=0,fails=0,blocked=0;
};
inline int draw_ms(int lo,int hi,float r){return lo+int(float(hi-lo)*r);}
// The glue found a point for the requested kind (or not).
inline void planned(State& s,int now,int kind,bool found,float travel_m){
    if(!found){++s.fails;s.goal=false;s.goal_kind=K_NONE;if(s.next_plan>now+RetryMs)s.next_plan=now+RetryMs;return;}
    s.goal=true;s.goal_kind=kind;s.goal_until=now+clampi(int(travel_m*600.f)+GoalMinMs,GoalMinMs,GoalMaxMs);++s.plans;
    switch(kind){case K_COVER:++s.covers;break;case K_FLANK:++s.flanks;break;case K_ADVANCE:++s.advances;break;
        case K_RETREAT:++s.retreats;break;case K_EVADE:++s.evades;break;case K_VISIBLE:++s.repositions;break;
        case K_FALLBACK:++s.fallbacks;break;default:break;}
}
inline Out step(const Tier& t,const Band& b,const In& in,State& s){
    Out o;const int now=in.now;o.prior=s.phase;
    const float d=len(in.tx,in.ty),ux=d>1e-3f?in.tx/d:1.f,uy=d>1e-3f?in.ty/d:0.f,px=-uy,py=ux;
    if(!s.init){s.init=true;s.last_hp=in.hp;s.strafe_sign=in.r1<.5f?-1:1;s.next_plan=now+draw_ms(300,1200,in.r2);
        s.phase_since=now;s.power_at=now+draw_ms(2500,6000,in.r3);}
    int phase=s.phase;
    auto set=[&](int p){if(p!=phase){phase=p;s.phase_since=now;}};
    // Hit reaction: a short side-step, never a stun lock; re-plan soon (a hit means the current spot is bad).
    if(in.hp<s.last_hp){s.react_until=now+ReactMs;s.react_sign=in.r2<.5f?-1:1;if(s.next_plan>now+400)s.next_plan=now+400;}
    s.last_hp=in.hp;
    if(in.visible){s.hidden_since=-1;}else if(s.hidden_since<0)s.hidden_since=now;
    const bool hurt=in.max_hp>0&&in.hp*100<in.max_hp*35;
    // 1. A saber in reach: evade (always allowed, no token).
    if(d<t.evade_m&&in.target_saber&&s.goal_kind!=K_EVADE&&now>=s.evade_at){s.evade_at=now+t.evade_cd_ms;s.power_until=0;s.goal=false;s.in_cover=false;o.plan=K_EVADE;set(P_EVADE);}
    // 2. Hurt once: fall back to cover farther away (no token).
    else if(hurt&&!s.fell_back&&s.goal_kind!=K_FALLBACK&&s.goal_kind!=K_EVADE){s.fell_back=true;s.power_until=0;s.goal=false;o.plan=K_FALLBACK;set(P_FALLBACK);}
    // Goal travel.
    if(o.plan==K_NONE&&s.goal){
        const float g=in.goal?len(in.gx,in.gy):0.f;
        if(!in.goal||g<ReachM||now>=s.goal_until||in.blocked){
            const bool arrived=in.goal&&g<ReachM*2.f;
            if(in.blocked)++s.blocked;
            const int k=s.goal_kind;s.goal=false;s.goal_kind=K_NONE;o.goal_done=true;
            s.in_cover=arrived&&(k==K_COVER||k==K_FALLBACK)&&in.peek;
            if(s.next_plan>now+draw_ms(t.plan_min_ms/2,t.plan_min_ms,in.r1))s.next_plan=now+draw_ms(t.plan_min_ms/2,t.plan_min_ms,in.r1);
            if(s.in_cover){set(P_HIDE);s.cycle_until=now+t.hide_ms;s.next_plan=now+t.hide_ms+t.peek_ms+400;}else set(P_ENGAGE); // one full hide+peek cycle
        }else{
            o.mx=in.gx/g;o.my=in.gy/g;o.speed=1.f;set(phase_of(s.goal_kind));
            o.phase=phase;o.changed=phase!=o.prior;s.phase=phase;return o;
        }
    }
    if(o.plan!=K_NONE){o.phase=phase;o.changed=phase!=o.prior;s.phase=phase;
        // until the glue answers: back off from a saber, else hold
        if(o.plan==K_EVADE){o.mx=-ux*.8f+px*float(s.strafe_sign)*.6f;o.my=-uy*.8f+py*float(s.strafe_sign)*.6f;
            const float l=len(o.mx,o.my);o.mx/=l;o.my/=l;o.speed=1.f;}
        return o;}
    // 3. Lost sight: reposition to a visible point (token, unless blind for 2 s: a blind trooper is useless).
    if(!in.visible&&s.hidden_since>=0&&now-s.hidden_since>=HiddenMs&&!(s.in_cover&&phase==P_HIDE)&&now>=s.next_plan
        &&(in.movers<t.movers||now-s.hidden_since>=2000)){
        o.plan=K_VISIBLE;s.next_plan=now+RetryMs;s.power_until=0;set(P_REPOSITION);o.phase=phase;o.changed=phase!=o.prior;s.phase=phase;return o;}
    // 4. Power window (NPCMODES01 charges and fires; stay planted and readable).
    if(now<s.power_until){
        if(!in.visible){s.power_until=0;}else{set(P_POWER);o.power=true;o.phase=phase;o.changed=phase!=o.prior;s.phase=phase;return o;}
    }
    // 5. Cover cycle: hide (duck, hold fire), then peek (step out to the peek spot and shoot), then re-plan.
    if(s.in_cover){
        if(d>b.range_m+b.band_m*2.f||d<b.range_m-b.band_m*1.5f)s.in_cover=false;
        else if(phase==P_HIDE){o.duck=true;o.hold_fire=true;
            if(now>=s.cycle_until){set(P_PEEK);s.cycle_until=now+t.peek_ms;}}
        else if(phase==P_PEEK){
            if(in.peek){const float l=len(in.px,in.py);if(l>.35f){o.mx=in.px/l;o.my=in.py/l;o.speed=WalkSpeed;}}
            if(now>=s.cycle_until){if(in.r1<.6f){set(P_HIDE);s.cycle_until=now+t.hide_ms;if(s.next_plan<now+t.hide_ms+t.peek_ms)s.next_plan=now+t.hide_ms+t.peek_ms;}
                else{s.in_cover=false;set(P_ENGAGE);}}}
        else s.in_cover=false;
        if(s.in_cover&&now<s.next_plan){
            if(phase==P_PEEK&&in.visible&&now>=s.power_at&&in.power_busy<t.power_concurrent&&d>=6.f&&d<=24.f&&in.r3<.35f){
                s.power_at=now+int(float(t.power_cd_ms)*(.8f+.4f*in.r2));s.power_until=now+PowerWindowMs;++s.powers;set(P_POWER);o.power=true;}
            o.phase=phase;o.changed=phase!=o.prior;s.phase=phase;return o;}
        s.in_cover=false;
    }
    // 6. Decision window.
    if(now>=s.next_plan){
        s.next_plan=now+draw_ms(t.plan_min_ms,t.plan_max_ms,in.r2);
        const bool tokens=in.movers<t.movers;
        int want=K_NONE;
        if(d>b.range_m+b.band_m)want=K_ADVANCE;
        else if(d<b.range_m-b.band_m)want=K_RETREAT;
        else{const float roll=in.r1*100.f;
            if(roll<t.cover_pct)want=K_COVER;else if(roll<t.cover_pct+t.flank_pct&&in.squad>=2)want=K_FLANK;}
        if(want==K_RETREAT||(want!=K_NONE&&tokens)){o.plan=want;set(phase_of(want));o.phase=phase;o.changed=phase!=o.prior;s.phase=phase;return o;}
        if(want!=K_NONE)s.next_plan=now+RetryMs+draw_ms(0,500,in.r3); // token busy: shoot now, ask again soon
        // Power from a planted engage stance.
        if(in.visible&&now>=s.power_at&&in.power_busy<t.power_concurrent&&d>=6.f&&d<=24.f&&in.r3<.5f){
            s.power_at=now+int(float(t.power_cd_ms)*(.8f+.4f*in.r2));s.power_until=now+PowerWindowMs;++s.powers;set(P_POWER);
            o.power=true;o.phase=phase;o.changed=phase!=o.prior;s.phase=phase;return o;}
    }
    // 7. Engage: strafe steps between planted windows; a small press toward the band centre.
    set(P_ENGAGE);
    if(now<s.react_until){o.mx=px*float(s.react_sign)-ux*.3f;o.my=py*float(s.react_sign)-uy*.3f;o.speed=1.f;}
    else{
        if(now>=s.next_strafe){if(in.r1<.55f)s.strafe_sign=-s.strafe_sign;
            const int run=draw_ms(500,1100,in.r2),plant=draw_ms(400,900,in.r3);s.strafe_until=now+run;s.next_strafe=s.strafe_until+plant;}
        const float centre=d>b.range_m+b.band_m*.5f?1.f:d<b.range_m-b.band_m*.5f?-1.f:t.press;
        if(now<s.strafe_until){o.mx=px*float(s.strafe_sign)+ux*centre*.5f;o.my=py*float(s.strafe_sign)+uy*centre*.5f;o.speed=WalkSpeed;}
        else if(centre!=0.f&&std::fabs(centre)>=1.f){o.mx=ux*centre;o.my=uy*centre;o.speed=WalkSpeed;}
    }
    const float l=len(o.mx,o.my);if(l>1e-3f){o.mx/=l;o.my/=l;}else{o.mx=o.my=0.f;o.speed=0.f;}
    o.phase=phase;o.changed=phase!=o.prior;s.phase=phase;return o;
}

// ---- deflection aim (player saber -> shooter) -----------------------------------------------------------------------
// Spread in degrees for a KJA-gated deflection: aimed = K2 skill reflect roll passed; active = the auto-block parry/reflect
// move is up (timed block); swinging = caught mid-attack; level = the player's K2-derived FP_SABER_DEFENSE (0..3).
inline float deflect_spread(bool aimed,bool active,bool swinging,int level,float aimed_deg,float wild_deg){
    float s=aimed?aimed_deg:wild_deg;
    if(active)s*=.5f;
    if(swinging)s*=1.6f;
    s*=1.3f-.15f*float(clampi(level,0,3));
    return s<.25f?.25f:s>30.f?30.f:s;
}
}
