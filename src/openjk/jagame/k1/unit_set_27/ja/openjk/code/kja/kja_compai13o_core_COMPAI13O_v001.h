#pragma once
// GPL-2.0-only. COMPAI13O v001 (Claude, Nov 14 2026): companion combat policy for JKA mode, PURE (no engine, no Windows, no globals).
// Director, Nov 14 ~21:25: "Make sure our companions get good AI combat behavior as well".
// Used by kja_compai13o_COMPAI13O_v001.inl (JA unit 185, kja_npc_ENEMY01_v002_STEALTH01_v005.cpp) and compiled unchanged by the offline
// 1-v-3 simulation (LANES13O/COMPAI13O/sim_v001/sim_compai13o_v001.cpp), so the simulated decisions ARE the shipped decisions.
// K2 owns every roll, power, item and Force decision: this header only picks WHO an ally fights, WHERE it stands and WHICH of its own
// K2-granted powers it ASKS K2 for (the request still goes through ENEMY01 request() -> K2 pick_spell/knows_spell/fp/range).
#include <cmath>
#include <cstdint>
namespace kja_cai13o {
// JA forcePowers_t order (q_shared.h:745); the engine glue static_asserts these against FP_*.
enum Fp : int { F_HEAL=0,F_LEVITATION,F_SPEED,F_PUSH,F_PULL,F_TELEPATHY,F_GRIP,F_LIGHTNING,F_SABERTHROW,F_SABER_DEFENSE,F_SABER_OFFENSE,
    F_RAGE,F_PROTECT,F_ABSORB,F_DRAIN,F_SEE,F_COUNT };
enum Role : int { R_NONE=0,R_ASSIST,R_DEFEND,R_PLAYER_TARGET,R_SPREAD,R_NEAREST,R_RETREAT,R_PROTECT,R_COUNT };
enum Band : int { B_NONE=0,B_MELEE,B_CLOSING,B_CLOSE,B_HOLD,B_FAR,B_COUNT };
enum Move : int { M_NONE=0,M_EVADE,M_GRENADE,M_RETREAT,M_UNBLOCK,M_LOF,M_BACKOFF,M_ADVANCE,M_STRAFE,M_GETUP,M_COUNT };
inline const char* role_name(int r){static const char* n[]={"none","assist","defend","player_target","spread","nearest","retreat","protect_ally"};
    return r>=0&&r<R_COUNT?n[r]:"?";}
inline const char* band_name(int b){static const char* n[]={"none","melee","closing","close","hold","far"};return b>=0&&b<B_COUNT?n[b]:"?";}
inline const char* move_name(int m){static const char* n[]={"none","evade","grenade","retreat","unblock","lof","backoff","advance","strafe","getup"};
    return m>=0&&m<M_COUNT?n[m]:"?";}
struct Cfg {
    // targeting (scores in metres; lower wins)
    float assist_m=6.f;          // enemy attacking the player
    float player_target_m=4.f;   // the enemy the player is fighting / aiming at
    float threat_radius_m=8.f;   // enemies nearer the player than this score up to threat_weight*(radius-d)
    float threat_weight=.5f;
    float crowd_m=4.f;           // per other ally already on this enemy, only while another enemy is near (spread)
    float spread_radius_m=25.f;    // other opponents this close to the ally make spreading worth it (grant range is 30 m)
    float ranged_near_weight=.3f;  // a gun ally pays little for distance inside its band, full price beyond range_max_m
    float hidden_m=10.f;         // no line of sight
    float stick_m=1.f;           // keep the current target unless another is clearly better
    // ranged
    float range_min_m=6.f,range_max_m=15.f,melee_threat_m=4.f,lof_radius_m=.9f;
    int strafe_ms=900,still_ms=1500;
    // melee
    float melee_m=2.5f;
    // safety
    int retreat_pct=30,recover_pct=50,retreat_max_ms=8000,retreat_cooldown_ms=4000;
    float protect_m=5.f;           // enemy fighting an ally that is retreating / at or below protect_pct
    int protect_pct=35;
    float grenade_margin_m=1.5f;   // keep fleeing until this far outside the blast (no backing into it)
    float blast_m=4.5f,unblock_front_m=2.5f,unblock_side_m=1.1f,unblock_player_mps=1.f;
    float red_reach_m=5.f,red_half_arc_deg=75.f;int evade_ms=700,evade_cooldown_ms=2000;
    // Force (ask K2; K2 decides)
    int heal_self_pct=45,heal_player_pct=40,fp_reserve_pct=15,group_n=2;float group_m=6.f,force_range_m=12.f,push_m=5.f;
};
// ---- targeting ----------------------------------------------------------------------------------------------------------
struct Cand {
    float d_ally_m=0,d_player_m=0;bool visible=true,attacking_player=false,player_target=false,current=false;
    bool ranged=false;      // the ALLY fights with a gun (ENEMY02 grant)
    bool attacking_weak_ally=false; // its enemy is another ally that is retreating or low
    int crowd=0;            // OTHER allies whose current enemy is this candidate
    int others_near=0;      // other opponents within spread_radius_m of the ally (spread only matters when >0)
};
inline float rank(const Cand& c,const Cfg& k,int* why=nullptr){
    float s=c.ranged?k.ranged_near_weight*c.d_ally_m+(c.d_ally_m>k.range_max_m?c.d_ally_m-k.range_max_m:0.f):c.d_ally_m;int w=R_NEAREST;
    // The FIRST ally on an enemy gets the help bonuses; once another ally already fights it and other enemies are near, the rest spread.
    const bool crowded=c.crowd>0&&c.others_near>0;
    if(c.attacking_player&&!crowded){s-=k.assist_m;w=R_DEFEND;}
    if(c.player_target&&!crowded){s-=k.player_target_m;if(w==R_NEAREST)w=R_PLAYER_TARGET;else w=R_ASSIST;}
    if(c.d_player_m<k.threat_radius_m)s-=k.threat_weight*(k.threat_radius_m-c.d_player_m);   // nearer the player = more urgent
    if(c.attacking_weak_ally){s-=k.protect_m;if(w==R_NEAREST)w=R_PROTECT;}
    if(crowded)s+=k.crowd_m*float(c.crowd);
    else if(c.others_near>0&&c.crowd==0&&w==R_NEAREST)w=R_SPREAD;
    if(!c.visible)s+=k.hidden_m;
    if(c.current)s-=k.stick_m;
    if(why)*why=w;
    return s;
}
// ---- range bands --------------------------------------------------------------------------------------------------------
inline int band(float d_m,bool ranged,const Cfg& k){
    if(d_m<0)return B_NONE;
    if(!ranged)return d_m<=k.melee_m?B_MELEE:B_CLOSING;
    return d_m<k.range_min_m?B_CLOSE:d_m>k.range_max_m?B_FAR:B_HOLD;
}
// ---- geometry -----------------------------------------------------------------------------------------------------------
struct V3{float x=0,y=0,z=0;};
inline V3 sub(V3 a,V3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline float dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline float len(V3 a){return std::sqrt(dot(a,a));}
inline float len2d(V3 a){return std::sqrt(a.x*a.x+a.y*a.y);}
// Distance from point p to segment a-b, only for the inner part of the segment (t in [t0,t1]); returns -1 outside.
inline float seg_dist(V3 a,V3 b,V3 p,float t0=.04f,float t1=.97f){
    const V3 ab=sub(b,a);const float l2=dot(ab,ab);if(l2<1e-6f)return -1.f;
    const float t=dot(sub(p,a),ab)/l2;if(t<t0||t>t1)return -1.f;
    const V3 q={a.x+ab.x*t,a.y+ab.y*t,a.z+ab.z*t};return len(sub(p,q));
}
// true = the shot muzzle->target passes within radius of the friend (player or another ally): hold fire.
inline bool lof_blocked(V3 muzzle,V3 target,V3 friend_chest,float radius){
    const float d=seg_dist(muzzle,target,friend_chest);return d>=0.f&&d<radius;
}
// side (+1 right / -1 left of the shot direction, 2D) that moves AWAY from the friend that blocks the shot.
inline int lof_side(V3 muzzle,V3 target,V3 friend_chest){
    const V3 f=sub(target,muzzle),p=sub(friend_chest,muzzle);const float cross=f.x*p.y-f.y*p.x; // >0: friend on the left
    return cross>0.f?+1:-1;
}
// true = the ally stands in the moving player's path (corridor body-block).
inline bool blocks_player(V3 player,V3 player_vel_mps,V3 ally,const Cfg& k,V3 ally_vel_mps=V3{}){
    const float v=len2d(player_vel_mps);if(v<k.unblock_player_mps)return false;
    const V3 dir={player_vel_mps.x/v,player_vel_mps.y/v,0};const V3 d=sub(ally,player);
    if(ally_vel_mps.x*dir.x+ally_vel_mps.y*dir.y>=.8f*v)return false; // running ahead the same way: not in the way
    const float ahead=d.x*dir.x+d.y*dir.y;if(ahead<=0.f||ahead>k.unblock_front_m)return false;
    const float side=std::fabs(d.x*-dir.y+d.y*dir.x);return side<k.unblock_side_m;
}
// side step away from the player's path (+1 = to the player's right).
inline int unblock_side(V3 player,V3 player_vel_mps,V3 ally){
    const float cross=player_vel_mps.x*(ally.y-player.y)-player_vel_mps.y*(ally.x-player.x); // >0: ally on the player's left
    return cross>0.f?-1:+1;
}
// true = the ally stands in the front arc of an attacker that is in a red (unblockable) tell.
inline bool in_red_arc(V3 attacker,float attacker_yaw_rad,V3 ally,const Cfg& k){
    const V3 d=sub(ally,attacker);const float r=len2d(d);if(r>k.red_reach_m)return false;if(r<.05f)return true;
    float a=std::atan2(d.y,d.x)-attacker_yaw_rad;while(a>3.14159265f)a-=6.2831853f;while(a<-3.14159265f)a+=6.2831853f;
    return std::fabs(a)<=k.red_half_arc_deg*3.14159265f/180.f;
}
inline bool grenade_threat(float d_m,const Cfg& k){return d_m<k.blast_m+k.grenade_margin_m;}
// ---- retreat ------------------------------------------------------------------------------------------------------------
struct Retreat{bool on=false;int since=0,cooldown_until=0;};
// returns true on a change. hp_pct from K2's HP mirror.
inline bool retreat_update(Retreat& r,int now_ms,int hp_pct,const Cfg& k){
    if(!r.on){if(hp_pct>0&&hp_pct<=k.retreat_pct&&now_ms>=r.cooldown_until){r.on=true;r.since=now_ms;return true;}return false;}
    if(hp_pct>=k.recover_pct||now_ms-r.since>=k.retreat_max_ms||hp_pct<=0){r.on=false;r.cooldown_until=now_ms+k.retreat_cooldown_ms;return true;}
    return false;
}
// ---- Force requests (K2 decides) ----------------------------------------------------------------------------------------
struct ForceIn {
    bool ready=false;                 // owned ally, K2 Force channel on, K2 granted Force (G_FORCE), not held, no duel hold
    int hp=0,max_hp=0,fp=0,max_fp=0;  // K2 mirrors
    int player_hp=0,player_max_hp=0;  // K2 mirror (0/0 = unknown)
    uint32_t available=0;             // low16 permission & force_level>0
    uint32_t active=0;                // high16 COMPPOWER01 native active buffs (K2)
    bool opponent=false,los=false;float dist_m=-1;int group=0;bool enemy_force=false;bool retreating=false;
};
enum Why : int { W_NONE=0,W_HEAL_SELF,W_HEAL_PLAYER,W_BUFF,W_GROUP,W_SINGLE,W_SHOVE,W_COUNT };
inline const char* why_name(int w){static const char* n[]={"none","heal_self","heal_player","buff","group","single","shove"};return w>=0&&w<W_COUNT?n[w]:"?";}
inline int pct(int v,int m){return m>0?int(int64_t(v)*100/m):100;}
inline int force_choose(const ForceIn& in,const Cfg& k,int* why=nullptr){
    if(why)*why=W_NONE;
    if(!in.ready||in.max_hp<=0||in.hp<=0||in.max_fp<=0||in.fp<=0)return -1;
    const auto has=[&](int p){return ((in.available>>p)&1u)&&!((in.active>>p)&1u);};
    if(has(F_HEAL)&&(pct(in.hp,in.max_hp)<=k.heal_self_pct||(in.player_max_hp>0&&pct(in.player_hp,in.player_max_hp)<=k.heal_player_pct))){
        if(why)*why=pct(in.hp,in.max_hp)<=k.heal_self_pct?W_HEAL_SELF:W_HEAL_PLAYER;return F_HEAL;}
    if(in.retreating||!in.opponent||!in.los||!(in.dist_m>=0.f)||in.dist_m>k.force_range_m||pct(in.fp,in.max_fp)<k.fp_reserve_pct)return -1;
    if(in.enemy_force&&has(F_ABSORB)){if(why)*why=W_BUFF;return F_ABSORB;}
    if(has(F_PROTECT)){if(why)*why=W_BUFF;return F_PROTECT;}
    if(in.group>=k.group_n){
        if(in.dist_m<=k.push_m&&has(F_PUSH)){if(why)*why=W_GROUP;return F_PUSH;}
        if(has(F_LIGHTNING)){if(why)*why=W_GROUP;return F_LIGHTNING;}
        if(has(F_DRAIN)){if(why)*why=W_GROUP;return F_DRAIN;}
    }
    if(pct(in.hp,in.max_hp)<=75&&has(F_DRAIN)){if(why)*why=W_SINGLE;return F_DRAIN;}
    if(has(F_GRIP)&&in.dist_m<=8.f){if(why)*why=W_SINGLE;return F_GRIP;}
    if(has(F_LIGHTNING)){if(why)*why=W_SINGLE;return F_LIGHTNING;}
    if(in.dist_m<=k.melee_m+1.f&&has(F_PUSH)){if(why)*why=W_SHOVE;return F_PUSH;}
    return -1;
}
// ---- movement priority (one owner per think; the engine glue applies it to the JA usercmd) ------------------------------
struct MoveIn {
    bool solo=false,ranged=false,in_combat=false;
    bool evade=false;V3 evade_dir;                 // a red / heavy tell has this ally in its arc (engine keeps it evade_ms)
    bool grenade=false;V3 grenade_at;              // nearest live grenade within blast_m
    bool retreat=false;V3 safe_point;              // behind the player
    bool blocks_player=false;int unblock_side=1;V3 player_vel;
    bool lof=false;int lof_side=1;                 // shot line crosses the player / another ally
    int band=B_NONE;V3 me,enemy;bool enemy_visible=true;bool melee_threat=false;V3 threat_at;
    bool idle=false;                               // no movement for still_ms
    bool strafe=false;int strafe_sign=1;           // strafe pulse live (HOLD band)
};
struct MoveOut{int move=M_NONE;V3 dir;bool hold_fire=false,roll=false,override_ai=false;};
inline V3 norm2(V3 a){const float l=len2d(a);return l>1e-4f?V3{a.x/l,a.y/l,0}:V3{0,0,0};}
inline V3 right_of(V3 d){const V3 n=norm2(d);return {n.y,-n.x,0};}  // right-hand side of a heading (x fwd, y left)
inline MoveOut decide_move(const MoveIn& in){
    MoveOut o;o.hold_fire=in.lof;
    if(in.evade){o.move=M_EVADE;o.dir=norm2(in.evade_dir);o.hold_fire=true;o.roll=true;o.override_ai=true;}
    else if(in.grenade){V3 g=sub(in.me,in.grenade_at);                  // landed on us: run behind the player, else away from the enemy
        if(len2d(g)<.25f)g=sub(in.safe_point,in.me);if(len2d(g)<.25f)g=sub(in.me,in.enemy);if(len2d(g)<.25f)g=V3{1,0,0};
        o.move=M_GRENADE;o.dir=norm2(g);o.override_ai=true;}
    else if(in.retreat&&in.in_combat){
        const V3 home=norm2(sub(in.safe_point,in.me)),away=norm2(sub(in.me,in.enemy));
        o.move=M_RETREAT;o.dir=norm2(V3{home.x+.6f*away.x,home.y+.6f*away.y,0});o.override_ai=true;if(!in.ranged)o.hold_fire=true;}
    else if(in.blocks_player&&in.in_combat){const V3 r=right_of(in.player_vel);o.move=M_UNBLOCK;o.dir={r.x*float(in.unblock_side),r.y*float(in.unblock_side),0};o.override_ai=true;}
    else if(in.ranged&&in.in_combat&&in.lof){const V3 r=right_of(sub(in.enemy,in.me));o.move=M_LOF;o.dir={r.x*float(in.lof_side),r.y*float(in.lof_side),0};o.override_ai=true;}
    else if(in.ranged&&in.in_combat&&(in.band==B_CLOSE||in.melee_threat)){
        const V3 away=norm2(sub(in.me,in.melee_threat?in.threat_at:in.enemy)),r=right_of(away);
        o.move=M_BACKOFF;o.dir=norm2(V3{away.x+.35f*r.x*float(in.strafe_sign),away.y+.35f*r.y*float(in.strafe_sign),0});o.override_ai=true;}
    else if(in.in_combat&&((in.ranged&&in.band==B_FAR)||(in.idle&&!in.ranged&&in.band==B_CLOSING&&in.enemy_visible))){o.move=M_ADVANCE;o.dir=norm2(sub(in.enemy,in.me));}
    else if(in.ranged&&in.in_combat&&in.band==B_HOLD&&in.strafe){const V3 r=right_of(sub(in.enemy,in.me));o.move=M_STRAFE;o.dir={r.x*float(in.strafe_sign),r.y*float(in.strafe_sign),0};}
    if(in.solo){o.move=M_NONE;o.dir={};o.roll=false;o.override_ai=false;} // K2 solo/stay: never move; still never shoot through a friend
    return o;
}
// ---- one decision record (logged on change) -----------------------------------------------------------------------------
struct State{uint32_t target=0xffffffffu;int role=R_NONE,band=B_NONE,move=M_NONE;bool retreat=false,lof=false;
    bool operator==(const State& o)const{return target==o.target&&role==o.role&&band==o.band&&move==o.move&&retreat==o.retreat&&lof==o.lof;}
    bool operator!=(const State& o)const{return !(*this==o);}};
}
