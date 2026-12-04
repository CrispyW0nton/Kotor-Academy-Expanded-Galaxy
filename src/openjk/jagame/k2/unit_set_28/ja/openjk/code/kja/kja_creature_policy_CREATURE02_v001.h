#pragma once
// CREATURE02 v001 pure policy (Claude 2026-10-08, framework lane F1; IMPLEMENTATION_PLAN_v001.md 1.2, FINAL_SPECS C1-C20).
// No Windows, no engine calls, no globals: offline-tested by tests_CREATURE02_v001.cpp (P1-P17, T1-T3, D1-D8, S1-S5).
// Shared by the K2 bridge (rows, NaturalTempo, Ledger) and the JA game (rows, Brain, Coordinator, contact, Mover).
//
//  * Rows: [creature02], [creature.<id>], [attack.<creature>.<id>], [spawn.<arena>.<slot>] sections. The same text is
//    parsed on both sides; rows_hash (FNV-1a over the normalized rows) must match (handshake, kja_creature_CREATURE02).
//  * Brain::step() takes the clock (frame dt) and the RNG (seeded per creature generation) as injected state; timers run
//    on simulation time in 5 ms sub-steps; a frame never advances more than 250 ms (hitch guard).
//  * The attack timeline follows the ACKNOWLEDGED clip phase from K2 (the owned transition's own cursor), never wall
//    time: windows are stored per (segment, clip time), so a late ACK, a jittered frame or a 250 ms spike moves the
//    window with the visual. Clip replacement/interruption cancels with no strike.
//  * Output: intents, clip requests, cue requests, reservations and strikes only. Never HP, damage or native state.
//  * v1 = native clips only. Each attack row carries `authored=` (the v2 clip name that replaces its native clip later).
// Labels in comments: MEASURED (read from game/lane files), DESIGN (our choice), ASSUMED (unverified inference).
#include "kja_creature_CREATURE02_v001.h"
#include "kja_tame_TAME01_v001.h"
#include "kja_pt1creature01_v001.h"
#include "kja_grab_capability_OBERONGRAB_v001.h"
#include "kja_klor_pack_KLOR01_v001.h"
#include "kja_tamefeel_TAMEFEEL_v001.h"
#include <cstdint>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <algorithm>

#include "kja_tank_projectile_TANKDROID02_v001.h"
#include "droidlive53_wire_v001.h" // DROIDLIVE53 peer-local tank controls

namespace kja_cr02 {
// ===================================================================================================== constants
constexpr float PI=3.14159265358979323846f, DEG=PI/180.f;
constexpr float GROUNDED_M=.20f;          // C5 grounded rule
constexpr float MAX_TRAVEL_STEP_M=3.f;    // plan 1.4.2: travel sub-stepped <= 3 m per step, traced every step
constexpr float MAX_FRAME_S=.25f;         // hitch guard (S2)
constexpr float DOWNED_GRACE_S=.6f;       // C6
constexpr float PUNISH_TAIL_S=1.f;        // C7
constexpr float EVADE_DELAY_S=.6f;        // brood rule (5.3)
constexpr float RED_MIN_S=1.f, LOCK_MIN_S=.3f, CUE_MIN_S=.7f; // C2, C3, delayed-lunge cue
constexpr float OFFSCREEN_WINDUP_S=.25f;  // 5.3
constexpr float ACK_TIMEOUT_S=.75f;       // an attack clip K2 never acknowledged cancels (no stuck TELL / claim)
constexpr uint32_t SUBSTEP_US=5000;       // 200 Hz simulation sub-step
constexpr int MAX_SEG=6, MAX_BEAT=3, MAX_VOL=3, MAX_CUE=8, MAX_D=4, MAX_TICK=3;
constexpr uint16_t NO_CLIP=0xffff;
constexpr uint32_t RANCORSCOOP_LEGACY=1u<<19; // host switch OFF, additive grant flag; paired binaries required

// ===================================================================================================== math
struct V3{float x,y,z;};
inline V3 mk(float x,float y,float z){return V3{x,y,z};}
inline V3 operator+(V3 a,V3 b){return V3{a.x+b.x,a.y+b.y,a.z+b.z};}
inline V3 operator-(V3 a,V3 b){return V3{a.x-b.x,a.y-b.y,a.z-b.z};}
inline V3 operator*(V3 a,float s){return V3{a.x*s,a.y*s,a.z*s};}
inline float dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline float len(V3 a){return std::sqrt(dot(a,a));}
inline float len2d(V3 a){return std::sqrt(a.x*a.x+a.y*a.y);}
inline float clampf(float v,float lo,float hi){return v<lo?lo:v>hi?hi:v;}
inline float wrap(float a){a=std::fmod(a+PI,2.f*PI);if(a<0)a+=2.f*PI;return a-PI;}
inline V3 fwd(float yaw){return V3{std::cos(yaw),std::sin(yaw),0.f};}
inline V3 rightv(float yaw){return V3{std::sin(yaw),-std::cos(yaw),0.f};}
// Model space (landmark files, MEASURED convention): +X right, +Y forward, +Z up, metres. World: K2 metres, yaw radians.
inline V3 to_world(V3 feet,float yaw,V3 m){return feet+rightv(yaw)*m.x+fwd(yaw)*m.y+V3{0,0,m.z};}
inline V3 to_local(V3 feet,float yaw,V3 w){V3 d=w-feet;return V3{dot(d,rightv(yaw)),dot(d,fwd(yaw)),d.z};}
inline float bearing(V3 from,float yaw,V3 to){V3 d=to-from;return wrap(std::atan2(d.y,d.x)-yaw);} // + = to the left
inline float seg_seg(V3 p0,V3 p1,V3 q0,V3 q1,V3* cp=nullptr){
    V3 d1=p1-p0,d2=q1-q0,r=p0-q0;const float a=dot(d1,d1),e=dot(d2,d2),f=dot(d2,r);float s=0,t=0;
    if(a<=1e-9f&&e<=1e-9f){s=t=0;}
    else if(a<=1e-9f){s=0;t=clampf(f/e,0,1);}
    else{const float c=dot(d1,r);
        if(e<=1e-9f){t=0;s=clampf(-c/a,0,1);}
        else{const float b=dot(d1,d2),den=a*e-b*b;s=den>1e-9f?clampf((b*f-c*e)/den,0,1):0.f;t=(b*s+f)/e;
            if(t<0){t=0;s=clampf(-c/a,0,1);}else if(t>1){t=1;s=clampf((b-c)/a,0,1);}}}
    const V3 c1=p0+d1*s,c2=q0+d2*t;if(cp)*cp=c1;return len(c1-c2);
}

// ===================================================================================================== RNG (seeded)
inline uint32_t mix32(uint32_t x){x+=0x9e3779b9u;x=(x^(x>>16))*0x85ebca6bu;x=(x^(x>>13))*0xc2b2ae35u;return x^(x>>16);}
inline uint32_t seed_for(uint32_t profile,uint32_t id,uint32_t generation){
    return mix32(profile*0x01000193u^mix32(id)^(generation*0x27d4eb2du));
}
struct Rng{
    uint32_t s=0x2545f491u;
    void seed(uint32_t v){s=mix32(v);if(!s)s=1;}
    uint32_t next(){s^=s<<13;s^=s>>17;s^=s<<5;return s;}
    float unit(){return float(next()>>8)*(1.f/16777216.f);}
    float range(float a,float b){return a+(b-a)*unit();}
    int pick(int n){return n>0?int(next()%uint32_t(n)):0;}
};

// ===================================================================================================== INI rows
struct Kv{std::string k,v;};
struct Sec{std::string name;std::vector<Kv> kv;
    const char* get(const char* key)const{for(auto& e:kv)if(e.k==key)return e.v.c_str();return nullptr;}};
inline std::string trim(const std::string& s){
    const size_t a=s.find_first_not_of(" \t\r\n"),b=s.find_last_not_of(" \t\r\n");
    return a==std::string::npos?std::string():s.substr(a,b-a+1);
}
inline std::string lower(std::string s){for(auto& c:s)if(c>='A'&&c<='Z')c=char(c+32);return s;}
inline std::vector<std::string> split(const std::string& s,char d){
    std::vector<std::string> r;if(trim(s).empty())return r;size_t i=0;
    for(;;){const size_t e=s.find(d,i);r.push_back(trim(s.substr(i,e==std::string::npos?std::string::npos:e-i)));
        if(e==std::string::npos)break;i=e+1;}
    return r;
}
// ';' starts a comment anywhere (values never contain ';'). Keys and section names are case-insensitive.
inline std::vector<Sec> parse_ini(const std::string& text){
    std::vector<Sec> out;size_t i=0;
    while(i<text.size()){
        size_t e=text.find('\n',i);if(e==std::string::npos)e=text.size();
        std::string line=text.substr(i,e-i);i=e+1;
        const size_t c=line.find(';');if(c!=std::string::npos)line=line.substr(0,c);
        line=trim(line);if(line.empty())continue;
        if(line[0]=='['){const size_t r=line.find(']');if(r!=std::string::npos){Sec s;s.name=lower(trim(line.substr(1,r-1)));out.push_back(s);}continue;}
        const size_t q=line.find('=');if(q==std::string::npos||out.empty())continue;
        out.back().kv.push_back(Kv{lower(trim(line.substr(0,q))),trim(line.substr(q+1))});
    }
    return out;
}
inline bool num(const std::string& s0,float& out){
    const std::string s=trim(s0);if(s.empty())return false;char* e=nullptr;out=std::strtof(s.c_str(),&e);
    return e&&*e==0&&std::isfinite(out);
}
// An attack-time value: seconds from commit, optionally "+D" (the per-commit delay variant, e.g. the zakkeg pounce).
struct TV{float base=0;bool d=false;float at(float D)const{return base+(d?D:0.f);}};
inline bool tv(const std::string& s0,TV& out){
    std::string s=trim(s0);out=TV{};size_t p=s.find("+D");if(p==std::string::npos)p=s.find("+d");
    if(p!=std::string::npos){out.d=true;s=trim(s.substr(0,p));if(s.empty())return true;}
    return num(s,out.base);
}
inline bool range(const std::string& s,float& lo,float& hi){
    const size_t p=s.find("..");if(p==std::string::npos){if(!num(s,lo))return false;hi=lo;return true;}
    return num(s.substr(0,p),lo)&&num(s.substr(p+2),hi);
}
inline bool tvrange(const std::string& s,TV& a,TV& b){
    const size_t p=s.find("..");if(p==std::string::npos){if(!tv(s,a))return false;b=a;return true;}
    return tv(s.substr(0,p),a)&&tv(s.substr(p+2),b);
}

enum class Kind:uint8_t{Melee,Charge,Cone};
enum class Shape:uint8_t{None,Arc,Node,Cap,Box,Ring,RingX,Line,Cone};
enum class Tk:uint8_t{Melee,Gap,Red,Pounce,Special};
enum class Wall:uint8_t{Skid,Glance,Daze,Stagger,Stampede};
enum class Route:uint8_t{Claw,Cast,None};
enum class TState:uint8_t{Any,Grounded,Airborne,Down};
enum class Loco:uint8_t{Hold,Perch,Descend,Approach,Creep,Circle,Backstep,Reposition,ChargeTravel,Count};
enum class Att:uint8_t{Ready,Tell,Lock,Active,Recover,Chain,Rest,Bellow,Stagger,Count};
inline const char* loco_name(Loco l){static const char* n[]={"HOLD","PERCH","DESCEND","APPROACH","CREEP","CIRCLE","BACKSTEP",
    "REPOSITION","CHARGE_TRAVEL"};return unsigned(l)<unsigned(Loco::Count)?n[unsigned(l)]:"?";}
inline const char* att_name(Att a){static const char* n[]={"READY","TELL","LOCK","ACTIVE","RECOVER","CHAIN","REST","BELLOW",
    "STAGGER"};return unsigned(a)<unsigned(Att::Count)?n[unsigned(a)]:"?";}

struct Volume{
    Shape shape=Shape::None;char node[24]{},node2[24]{};
    float radius=0,lo=0,hi=0;                 // band, metres above the creature's floor (rings/lines: grounded only)
    float reach_lo=0,reach_hi=0,arc_from=0,arc_to=0; // authored swept sector (deg, + = left of the locked heading)
    float half_x=0,y0=0,y1=0;                 // creature-space box (plow), swept along the travel
    float fwd=0,r0=0,r1=0,width=0;            // ring (static r0..r1) / expanding ring (r0 -> r1 over the window, width)
    float speed=0,length=0,live=0,vdeg=0;     // tremor line(s); vdeg > 0 = two lines in a V (Oberon)
    float range=0,half_deg=0,pitch_lo=0,pitch_hi=0; // cone (ichor)
    bool has_emit=false;float efwd=0,eup=0;      // cone apex fallback (model space) when no landmark track is loaded
    bool sub=false;TV s0,s1;                  // optional sub-window "@a..b" (attack time) inside the beat window
    bool grounded()const{return shape==Shape::Ring||shape==Shape::RingX||shape==Shape::Line;}
    float top()const{return grounded()?GROUNDED_M:hi;}
};
struct Seg{char clip[17]{};TV cut;bool has_cut=false,loop=false;uint32_t ms=0;};
struct Beat{TV lock,a0,a1;Volume vol[MAX_VOL];int nvol=0;uint8_t dc=0,kind=0;uint16_t fx_ms=0;
    uint8_t vdc[MAX_VOL]{},vkind[MAX_VOL]{};uint16_t vfx[MAX_VOL]{};bool vgr[MAX_VOL]{};}; // BOMA-H7: per-volume k2, grounded-only rider
struct CueRow{TV t;uint8_t kind=0;uint16_t index=0;int16_t fwd_cm=0;uint16_t dur_ms=0;uint8_t mode=0;}; // mode 7 = tremor line (repair v002)
struct Attack{
    std::string id,creature,authored,counters;int index=0,cr=-1;Kind kind=Kind::Melee;int stage=1;bool enabled=true;
    Seg seg[MAX_SEG];int nseg=0;
    bool red=false;TV red_on,red_off;
    int souls_damage_milli=1000,souls_knockdown_ms=0; // inert unless the SOULS01 table and host gate are enabled
    Beat beat[MAX_BEAT];int nbeat=0;
    int tempo_cost=1;Tk ticket=Tk::Melee;
    TV rec_hit,rec_whiff;bool open_on_whiff=false;float cooldown=0;
    float rmin=0,rmax=1e9f,arc_lo=-180,arc_hi=180,hmax=1e9f;uint8_t phase_mask=7;float aggr_min=0;TState tstate=TState::Any;
    float weight=1;int strength=1;float hp_below=101,charge_speed=0;int min_difficulty=0;
    // RANCORSCOOP: centre-to-centre metres, independent of contact geometry and damage.
    float commit_min=-1,commit_max=-1,commit_stop=-1,commit_hit_max=-1;
    bool trig=false;float trig_dwell=1e9f,trig_aggr=1e9f,trig_after=0;
    Route route=Route::Claw;
    CueRow cue[MAX_CUE];int ncue=0;
    bool travel=false;TV ta0,ta1;float travel_off=0,travel_max=0,travel_min=0; // phase-driven lunge/pounce translation
    float accel_s=.35f,brake_extra=2.5f,max_dist=16.f,min_range=7.f,steer_dps=0,stop_short=1.2f;int max_passes=1; // charge
    std::string whiff_clip;
    float charge_loop_mps=0, choice_after_attack=1, choice_after_evade=1;
    Seg arrive;bool has_arrive=false;float arrive_r=4.6f,arrive_arc=35.f;TV arrive_a0,arrive_a1;
    float d_val[2][MAX_D]{};float d_w[2][MAX_D]{};int nd[2]={0,0};bool d_norepeat=false;
    TV tick[MAX_TICK];int nticks=0;uint16_t spell=0;
    bool has_cast=false;TV cast_at; // cone: native add_cast time (spray start - conjure time); absent = at commit
    bool area=false,grab_followup=false;
    uint8_t reaction=0; // RANCOR01: 0 none, 1 light stagger, 2 heavy knockdown; K2 validates the row.
    int beats()const{return nbeat;}
    kja_tank02::Fire tank_fire() const {
        using F=kja_tank02::Fire;
        if(creature!="tankdroid")return F::None;
        if(id=="repeater_burst")return F::Burst;
        if(id=="concussion_lob")return F::Lob;
        if(id=="concussion_salvo")return F::Salvo;
        return F::None;
    }
    bool combo()const{return tank_fire()==kja_tank02::Fire::None&&(nbeat>1||tempo_cost>1);}
};
inline void rancor_commit_defaults(Attack& a){
    // Measured native low-hand sweep at 1.40 animation scale; margins are DESIGN.
    if(a.id=="low_scoop"||a.id=="wide_scoop"){a.commit_min=5.5f;a.commit_max=8.f;a.commit_stop=6.5f;a.commit_hit_max=7.5f;}
    else if(a.id=="hammer"||a.id=="rage_hammer"){a.commit_min=4.6f;a.commit_max=7.6f;}
    else if(a.id=="inside_sweep"){a.commit_min=0;a.commit_max=6.5f;}
    else if(a.id=="red_hammerfall"){a.commit_min=2.8f;a.commit_max=7.6f;}
    else if(a.id=="red_lunge"){a.commit_min=8.f;a.commit_max=15.3f;}
    else if(a.id=="red_rush"){a.commit_min=13.f;a.commit_max=18.f;}
}
struct Creature{
    std::string id,match_label,match_tag,match_model,item;uint16_t profile=0;uint32_t model_hash=0;
    float scale=1,hull_r=1,hull_h=2,h_tell=2,walk=1.5f,run=5,charge=8,turn_dps=90,walk_native=1.5f,run_native=5,perception=12;
    int heavy_rank=9;float aggr_start=35,aggr_hit=10,aggr_rear=6,aggr_close_ps=4,aggr_far_ps=5,aggr_phase=20,aggr_red_done=15;
    float phase_hp[2]={66,33};float rest[3][2]={{1.8f,2.6f},{1.4f,2.f},{1.2f,1.8f}};float red_gap[3]={8,6,6};int red_per_60=4;
    int breather_every=0;float breather[2]={2.5f,3.5f};
    // RANCOR01: table pressure after native recovery; no retiming of measured limb contacts.
    int tame_troop_damage_milli=1000; // DESIGN: scale own accepted natural-weapon damage against troops only
    int chain_max=1;float chain_gap=0;std::string choke_clip,shake_clip;
    bool rider_large()const{return (profile>=KJA_CR_P_ZAKKEG&&profile<=KJA_CR_P_BORHEK)||kja_og::extended(profile)||tank();}
    bool tank() const {return profile==KJA_CR_P_TANKDROID;}
    int ichor_vfx_variant=-1; // CREATURE02 integration v001 (rancor hook H-R3): kcr_p_ichor spray VFX variant 0/1; -1 = no local 31
    float unreach_up=2,reposition_s=4,bellow_s=10;uint8_t tempo_a=2;
    std::vector<std::string> clips,sounds;std::vector<uint16_t> vfx;
    std::string landmarks; // optional per-creature track directory; other profiles keep their existing source
    float poise_hp=0, knockdown_hp=0;
    std::string down_clip, get_up_clip;
    std::string loco_clip[6]; // hold, walk, run, bellow, stagger, pivot
    Wall wall=Wall::Skid;float wall_window=2.74f,daze_s=3.2f,stagger_s=1.6f;
    bool coordinated=false;
    int pack=0;               // 0 solo, 1 brood unit, 2 alpha
    float anti_hug_m=0,anti_hug_s=.6f,close_front_m=3.5f,far_m=9.f;
    bool bellow_first=true;float bellow_len=1.67f;
    bool borhek_gp1110=true,face_pressure=false; // gp1110=0 in creature.borhek restores the input rows
    std::vector<std::string> slot_kinds;
    std::vector<int> attacks;
    int clip_index(const char* n)const{for(size_t i=0;i<clips.size();++i)if(!_stricmp_portable(clips[i].c_str(),n))return int(i);return -1;}
    static int _stricmp_portable(const char* a,const char* b){for(;;++a,++b){int x=*a,y=*b;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;
        if(x!=y)return x-y;if(!x)return 0;}}
    // CREATURE02 framework repair v002: match_model may list exact alternatives "top|supermodel" (e.g. kja_rnc140|c_rancor) because
    // whether gob+0x84 names the scaled top model or its supermodel is ASSUMED until L0. Label AND tag stay exact, so a stock
    // creature on the same supermodel never matches. model_hash stays the hash of the whole lower-case list (both sides parse it).
    bool tag_ok(const char* tag)const{
        if(!tag||!*tag)return false;
        if(!tank()&&!kja_cr_profile_stock(profile))return !_stricmp_portable(match_tag.c_str(),tag);
        for(const auto& t:split(match_tag,'|'))if(!t.empty()&&!_stricmp_portable(t.c_str(),tag))return true;
        return false;
    }
    bool model_ok(const char* model)const{if(!model||!*model)return false;size_t b=0;
        for(;;){const size_t e=match_model.find('|',b);const std::string alt=match_model.substr(b,e==std::string::npos?std::string::npos:e-b);
            if(!alt.empty()&&!_stricmp_portable(alt.c_str(),model))return true;if(e==std::string::npos)return false;b=e+1;}}
};
struct SpawnSlot{std::string arena,id,kind;float x=0,y=0,top=0,clear=0;};
struct Global{float recent_action_s=0,circle_step_deg=0,circle_gap_m=0,circle_speed_scale=0;
    bool enabled=false,souls01=false,souls04=false,rancor01=false,klor01=false,sound01=false;int difficulty=1;float spacing[3]={1.f,.75f,.5f};int melee_cap[3]={1,2,2};
    float rest_mult[3]={1.4f,1.f,.82f},cooldown_mult[3]={1.4f,1.f,.85f},aggr_mult[3]={.7f,1.f,1.2f};
    uint32_t strike_grace_ms=250,special_gap_ms=8000,phase_window=6;float decide_hz=4;bool damage_disabled=true;
    bool phase_qualified=false; // L1 gate: until the live phase-observer qualification passes, every strike answers DRY
    uint32_t shake_gap_ms=1500;float shake_range_m=9.f; // C12: shake 6002 at most once per 1.5 s per creature, within 7-10 m
    int tame_player_share_pct=20;float tame_engagement_m=30; // DESIGN, shared JA/K2 threat range
    std::string landmarks;uint16_t ichor_spell=0;};
struct Table{
    Global g;std::vector<Creature> cr;std::vector<Attack> at;std::vector<SpawnSlot> spawn;uint32_t hash=0;std::string error;
    int find_creature(const std::string& id)const{for(size_t i=0;i<cr.size();++i)if(cr[i].id==id)return int(i);return -1;}
    int find_profile(uint16_t p)const{for(size_t i=0;i<cr.size();++i)if(cr[i].profile==p)return int(i);return -1;}
    // Profile match (plan 1.3.1): appearance label AND owned tag AND exact model resref. Unknown = native AI (-1).
    int match(const char* label,const char* tag,const char* model)const{
        if(!label||!tag||!model)return -1;
        for(size_t i=0;i<cr.size();++i){const Creature& c=cr[i];
            if(!Creature::_stricmp_portable(c.match_label.c_str(),label)&&c.tag_ok(tag)
                &&c.model_ok(model)&&kja_cr_profile_known(c.profile)&&live_attacks(i)>0)return int(i);}
        return -1;
    }
    // repair v002: a creature row with no enabled attack (Borhek behind its rebuild gate) never attaches: it stays on native AI
    int live_attacks(size_t c)const{int n=0;if(c<cr.size())for(int a:cr[c].attacks)n+=a>=0&&size_t(a)<at.size()&&at[size_t(a)].enabled;return n;}
};
inline uint16_t profile_id(const std::string& n){
    if(n.size()==8&&n.compare(0,6,"stock_")==0&&n[6]>='0'&&n[6]<='9'&&n[7]>='0'&&n[7]<='9'){
        const uint16_t value=uint16_t((n[6]-'0')*10+n[7]-'0');
        return kja_cr_profile_stock(value)?value:uint16_t(0);
    }
    static const char* names[]={"","zakkeg","boma","rancor","oberon","drexl","drexl_alpha","borhek","klorslug_larva","klorslug","klorslug_queen","boma_young","oberon135","oberon_f"};
    for(uint16_t i=1;i<sizeof(names)/sizeof(names[0]);++i)if(n==names[i])return i;
    if(n=="tankdroid")return KJA_CR_P_TANKDROID;
    return n=="fixture"?uint16_t(KJA_CR_P_FIXTURE):uint16_t(0);
}
// ---- parsing helpers --------------------------------------------------------------------------------------------
inline bool parse_volume(const std::string& s0,Volume& v,std::string& err){
    v=Volume{};std::string s=s0;const size_t at=s0.find('@');
    if(at!=std::string::npos){if(!tvrange(s0.substr(at+1),v.s0,v.s1)){err="volume @window";return false;}v.sub=true;s=s0.substr(0,at);}
    const auto f=split(s,':');if(f.empty()){err="empty volume";return false;}
    const std::string k=lower(f[0]);
    auto nodecpy=[](char* d,const std::string& x){strncpy(d,x.c_str(),23);d[23]=0;};
    if(k=="arc"&&f.size()>=4){v.shape=Shape::Arc;if(!range(f[1],v.reach_lo,v.reach_hi)||!range(f[2],v.arc_from,v.arc_to)
        ||!range(f[3],v.lo,v.hi)){err="arc fields";return false;}if(f.size()>4&&!num(f[4],v.radius)){err="arc pad";return false;}return true;}
    if(k=="node"&&f.size()>=4){v.shape=Shape::Node;nodecpy(v.node,f[1]);if(!num(f[2],v.radius)||!range(f[3],v.lo,v.hi)){err="node fields";return false;}return true;}
    if(k=="cap"&&f.size()>=5){v.shape=Shape::Cap;nodecpy(v.node,f[1]);nodecpy(v.node2,f[2]);
        if(!num(f[3],v.radius)||!range(f[4],v.lo,v.hi)){err="cap fields";return false;}return true;}
    if(k=="box"&&f.size()>=4){v.shape=Shape::Box;if(!num(f[1],v.half_x)||!range(f[2],v.y0,v.y1)||!range(f[3],v.lo,v.hi)){err="box fields";return false;}return true;}
    if(k=="ring"&&f.size()>=3){v.shape=Shape::Ring;if(!num(f[1],v.fwd)||!range(f[2],v.r0,v.r1)){err="ring fields";return false;}v.hi=GROUNDED_M;return true;}
    if(k=="ringx"&&f.size()>=4){v.shape=Shape::RingX;if(!num(f[1],v.fwd)||!range(f[2],v.r0,v.r1)||!num(f[3],v.width)){err="ringx fields";return false;}v.hi=GROUNDED_M;return true;}
    if(k=="line"&&f.size()>=5){v.shape=Shape::Line;if(!num(f[1],v.width)||!num(f[2],v.length)||!num(f[3],v.speed)||!num(f[4],v.live)){err="line fields";return false;}
        if(f.size()>5&&!num(f[5],v.vdeg)){err="line vdeg";return false;}v.hi=GROUNDED_M;return true;}
    if(k=="cone"&&f.size()>=5){v.shape=Shape::Cone;nodecpy(v.node,f[1]);if(!num(f[2],v.range)||!num(f[3],v.half_deg)||!range(f[4],v.pitch_lo,v.pitch_hi)){err="cone fields";return false;}
        if(f.size()>=7){if(!num(f[5],v.efwd)||!num(f[6],v.eup)){err="cone apex";return false;}v.has_emit=true;}
        v.hi=1e9f;return true;}
    if(k=="none"){v.shape=Shape::None;return true;} // e.g. a rampage charge whose hull blocks but never damages
    err="unknown volume '"+s+"'";return false;
}
// Volumes of one beat are joined with '+'; a '+' that starts "+D" (the delay variant inside an @window) is not a separator:
// only a '+' followed by a shape keyword splits.
inline std::vector<std::string> split_volumes(const std::string& s){
    static const char* kw[]={"arc:","node:","cap:","box:","ringx:","ring:","line:","cone:","none"};
    std::vector<std::string> r;size_t start=0;
    for(size_t i=0;i<s.size();++i){if(s[i]!='+')continue;const std::string rest=lower(trim(s.substr(i+1)));bool k=false;
        for(const char* w:kw)if(rest.rfind(w,0)==0){k=true;break;}
        if(k){r.push_back(trim(s.substr(start,i-start)));start=i+1;}}
    r.push_back(trim(s.substr(start)));return r;
}
inline bool parse_segs(const std::string& s,Seg* out,int& n,std::string& err){
    n=0;for(auto& part:split(s,',')){
        if(n>=MAX_SEG){err="too many segments";return false;}Seg g;std::string p=part;
        const size_t at=p.find('@');if(at!=std::string::npos){float ms=0;if(!num(p.substr(at+1),ms)||ms<0){err="segment @ms";return false;}g.ms=uint32_t(ms);p=p.substr(0,at);}
        const size_t c=p.find(':');std::string name=trim(c==std::string::npos?p:p.substr(0,c));
        if(!name.empty()&&name.back()=='~'){g.loop=true;name.pop_back();}
        if(name.empty()||name.size()>16){err="segment clip name '"+name+"'";return false;}
        strncpy(g.clip,name.c_str(),16);g.clip[16]=0;
        if(c!=std::string::npos){if(!tv(p.substr(c+1),g.cut)){err="segment cut";return false;}g.has_cut=true;}
        out[n++]=g;}
    return n>0||(err="no segments",false);
}
inline bool parse_d(const std::string& s,Attack& a,std::string& err){
    const auto groups=split(s,'|');if(groups.empty()||groups.size()>2){err="d groups";return false;}
    for(size_t g=0;g<2;++g){const auto& src=groups[g<groups.size()?g:groups.size()-1];a.nd[g]=0;
        for(auto& it:split(src,',')){if(a.nd[g]>=MAX_D){err="too many d";return false;}float v=0,w=1;const size_t c=it.find(':');
            if(!num(c==std::string::npos?it:it.substr(0,c),v)||(c!=std::string::npos&&!num(it.substr(c+1),w))){err="d value";return false;}
            a.d_val[g][a.nd[g]]=v;a.d_w[g][a.nd[g]]=w;++a.nd[g];}}
    return true;
}
inline bool parse_select(const std::string& s,Attack& a,std::string& err){
    for(auto& kv:split(s,',')){const size_t c=kv.find(':');if(c==std::string::npos){err="select item";return false;}
        const std::string k=lower(trim(kv.substr(0,c))),v=trim(kv.substr(c+1));
        if(k=="range"){if(!range(v,a.rmin,a.rmax)){err="select range";return false;}}
        else if(k=="arc"){if(!range(v,a.arc_lo,a.arc_hi)){err="select arc";return false;}}
        else if(k=="height"){float lo=0;if(!range(v,lo,a.hmax)){err="select height";return false;}}
        else if(k=="phase"){a.phase_mask=0;for(char ch:v)if(ch>='1'&&ch<='3')a.phase_mask|=uint8_t(1u<<(ch-'1'));}
        else if(k=="aggr"){if(!num(v,a.aggr_min)){err="select aggr";return false;}}
        else if(k=="target"){const std::string t=lower(v);a.tstate=t=="grounded"?TState::Grounded:t=="airborne"?TState::Airborne:t=="down"?TState::Down:TState::Any;}
        else {err="select key "+k;return false;}}
    return true;
}
inline bool parse_cues(const std::string& s,const Creature& c,Attack& a,std::string& err){
    a.ncue=0;for(auto& it:split(s,',')){
        if(a.ncue>=MAX_CUE){err="too many cues";return false;}CueRow q;const size_t at=it.find('@');
        if(at==std::string::npos){err="cue needs @t";return false;}
        const std::string head=trim(it.substr(0,at));std::string tail=trim(it.substr(at+1));
        const size_t c1=head.find(':');if(c1==std::string::npos){err="cue kind:id";return false;}
        const std::string kind=lower(head.substr(0,c1)),id=trim(head.substr(c1+1));
        const size_t sl=tail.find('/');if(sl!=std::string::npos){float ms=0;if(!num(tail.substr(sl+1),ms)){err="cue /ms";return false;}q.dur_ms=uint16_t(ms);tail=tail.substr(0,sl);}
        if(!tv(tail,q.t)){err="cue time";return false;}
        if(kind=="sound"){q.kind=uint8_t(KJA_CR_CK_SOUND);int idx=-1;for(size_t i=0;i<c.sounds.size();++i)if(c.sounds[i]==id)idx=int(i);
            if(idx<0){err="cue sound not in the creature allowlist: "+id;return false;}q.index=uint16_t(idx);}
        else if(kind=="tremor"){ // repair v002 (VFX lane hook H-CUE-5): "tremor:<id>[+fwd m][^yaw deg]@t" = kja_cr_cue mode 7 line
            // (scaled KJA_CR_TREMOR_SEG140/135/160 rows). Rides the VFX_AT record: mode byte 7, dur_ms = yaw*10 + 1800 (layout unchanged)
            q.kind=uint8_t(KJA_CR_CK_VFX_AT);q.mode=7;std::string body=id;float yaw=0,f=0,v=0;const size_t cy=body.find('^');
            if(cy!=std::string::npos){if(!num(body.substr(cy+1),yaw)||yaw<-180||yaw>180){err="tremor yaw";return false;}body=body.substr(0,cy);}
            const size_t c2=body.find('+');if(c2!=std::string::npos){if(!num(body.substr(c2+1),f)){err="tremor fwd";return false;}body=body.substr(0,c2);}
            if(!num(body,v)){err="tremor vfx id";return false;}q.fwd_cm=int16_t(f*100.f);q.dur_ms=uint16_t(std::lround(yaw*10.f)+1800);
            int idx=-1;for(size_t i=0;i<c.vfx.size();++i)if(c.vfx[i]==uint16_t(v))idx=int(i);
            if(idx<0){err="cue tremor vfx not in the creature allowlist";return false;}q.index=uint16_t(idx);}
        else if(kind=="vfx"||kind=="shake"){q.kind=uint8_t(kind=="vfx"?KJA_CR_CK_VFX_AT:KJA_CR_CK_SHAKE);float v=0;const size_t c2=id.find('+');
            if(!num(c2==std::string::npos?id:id.substr(0,c2),v)){err="cue vfx id";return false;}
            if(c2!=std::string::npos){float f=0;if(!num(id.substr(c2+1),f)){err="cue vfx fwd";return false;}q.fwd_cm=int16_t(f*100.f);}
            int idx=-1;for(size_t i=0;i<c.vfx.size();++i)if(c.vfx[i]==uint16_t(v))idx=int(i);
            if(idx<0){err="cue vfx not in the creature allowlist";return false;}q.index=uint16_t(idx);}
        else {err="cue kind "+kind;return false;}
        a.cue[a.ncue++]=q;}
    return true;
}
inline void hash_section(uint32_t& h,const Sec& s){
    h=kja_cr_fnv1a("[",h);h=kja_cr_fnv1a(s.name.c_str(),h);h=kja_cr_fnv1a("]\n",h);
    for(auto& e:s.kv){h=kja_cr_fnv1a(e.k.c_str(),h);h=kja_cr_fnv1a("=",h);h=kja_cr_fnv1a(e.v.c_str(),h);h=kja_cr_fnv1a("\n",h);}
}
// Parse every CREATURE02 section of an INI text (other sections, e.g. ENEMYAI05's, are ignored so the rows can live in
// the merged kja_enemy_behaviour file later). Returns false with t.error on the first malformed row.
inline bool parse_table(const std::string& text,Table& t){
    t=Table{};uint32_t h=0;const auto secs=parse_ini(text);
    auto fail=[&](const std::string& where,const std::string& why){t.error=where+": "+why;return false;};
    for(const auto& s:secs){
        const bool g=s.name=="creature02",c=s.name.rfind("creature.",0)==0,a=s.name.rfind("attack.",0)==0,sp=s.name.rfind("spawn.",0)==0;
        if(!(g||c||a||sp))continue;hash_section(h,s);
        if(g){for(auto& e:s.kv){float v=0;
            if(e.k=="enabled")t.g.enabled=e.v=="1";
            else if(e.k=="difficulty"&&num(e.v,v))t.g.difficulty=int(clampf(v,0,2));
            else if(e.k=="damage_disabled")t.g.damage_disabled=e.v!="0";
            else if(e.k=="souls01")t.g.souls01=e.v=="1";
            else if(e.k=="souls04")t.g.souls04=e.v=="1";
            else if(e.k=="rancor01")t.g.rancor01=e.v=="1";
            else if(e.k=="sound01")t.g.sound01=e.v=="1";
            else if(e.k=="klor01")t.g.klor01=e.v=="1";
            else if(e.k=="tame_player_share_pct"){if(!num(e.v,v)||v<0||v>100||v!=int(v))return fail(s.name,e.k);t.g.tame_player_share_pct=int(v);}
            else if(e.k=="tame_engagement_m"){if(!num(e.v,v)||v<1||v>30)return fail(s.name,e.k);t.g.tame_engagement_m=v;}
            else if(e.k=="phase_qualified")t.g.phase_qualified=e.v=="1";
            else if(e.k=="shake_gap_ms"&&num(e.v,v))t.g.shake_gap_ms=uint32_t(clampf(v,1500,60000));
            else if(e.k=="shake_range_m"&&num(e.v,v))t.g.shake_range_m=clampf(v,1,10);
            else if(e.k=="contact_spacing"){auto l=split(e.v,',');for(size_t i=0;i<3&&i<l.size();++i)num(l[i],t.g.spacing[i]);}
            else if(e.k=="recent_action_s"||e.k=="circle_step_deg"||
                    e.k=="circle_gap_m"||e.k=="circle_speed_scale"){
                if(!num(e.v,v)||v<=0||
                   (e.k=="recent_action_s"&&v>5)||(e.k=="circle_step_deg"&&v>60)||
                   (e.k=="circle_gap_m"&&v>5)||(e.k=="circle_speed_scale"&&v>1))
                    return fail(s.name,e.k);
                if(e.k=="recent_action_s")t.g.recent_action_s=v;
                else if(e.k=="circle_step_deg")t.g.circle_step_deg=v;
                else if(e.k=="circle_gap_m")t.g.circle_gap_m=v;
                else t.g.circle_speed_scale=v;
            }
            else if(e.k=="melee_tickets"){auto l=split(e.v,',');for(size_t i=0;i<3&&i<l.size();++i){if(num(l[i],v))t.g.melee_cap[i]=int(v);}}
            else if(e.k=="rest_mult"){auto l=split(e.v,',');for(size_t i=0;i<3&&i<l.size();++i)num(l[i],t.g.rest_mult[i]);}
            else if(e.k=="cooldown_mult"){auto l=split(e.v,',');for(size_t i=0;i<3&&i<l.size();++i)num(l[i],t.g.cooldown_mult[i]);}
            else if(e.k=="aggr_mult"){auto l=split(e.v,',');for(size_t i=0;i<3&&i<l.size();++i)num(l[i],t.g.aggr_mult[i]);}
            else if(e.k=="strike_grace_ms"&&num(e.v,v))t.g.strike_grace_ms=uint32_t(v);
            else if(e.k=="special_gap_ms"&&num(e.v,v))t.g.special_gap_ms=uint32_t(v);
            else if(e.k=="phase_window"&&num(e.v,v))t.g.phase_window=uint32_t(v);
            else if(e.k=="decide_hz"&&num(e.v,v))t.g.decide_hz=clampf(v,1,30);
            else if(e.k=="landmarks")t.g.landmarks=e.v;
            else if(e.k=="ichor_spell"&&num(e.v,v))t.g.ichor_spell=uint16_t(v);}
            continue;}
        if(sp){SpawnSlot z;const auto parts=split(s.name,'.');if(parts.size()<3)return fail(s.name,"spawn name");z.arena=parts[1];z.id=parts[2];
            const char* k=s.get("kind");z.kind=k?lower(k):"";const char* p=s.get("pos");
            if(!p){return fail(s.name,"pos");}auto xy=split(p,',');if(xy.size()<2||!num(xy[0],z.x)||!num(xy[1],z.y))return fail(s.name,"pos");
            if(const char* v=s.get("top"))num(v,z.top);if(const char* v=s.get("clear"))num(v,z.clear);
            if(z.kind!="floor_large"&&z.kind!="platform"&&z.kind!="small"&&z.kind!="floor")return fail(s.name,"kind");
            t.spawn.push_back(z);continue;}
        if(c){Creature r;r.id=s.name.substr(9);
            for(auto& e:s.kv){float v=0;const std::string& x=e.v;
                if(e.k=="profile")r.profile=profile_id(lower(x));
                else if(e.k=="match_label")r.match_label=x;else if(e.k=="match_tag")r.match_tag=x;
                else if(e.k=="match_model"){r.match_model=lower(x);r.model_hash=kja_cr_fnv1a(r.match_model.c_str(),0);}
                else if(e.k=="item")r.item=x;
                else if(e.k=="landmarks")r.landmarks=x;
                else if(e.k=="tame_troop_damage_milli"){if(!num(x,v)||v<1000||v>3000||v!=int(v))return fail(s.name,e.k);r.tame_troop_damage_milli=int(v);}
                else if(e.k=="scale"&&num(x,v))r.scale=v;else if(e.k=="hull_r_m"&&num(x,v))r.hull_r=v;else if(e.k=="hull_h_m"&&num(x,v))r.hull_h=v;
                else if(e.k=="h_tell_m"&&num(x,v))r.h_tell=v;else if(e.k=="walk_mps"&&num(x,v))r.walk=v;else if(e.k=="run_mps"&&num(x,v))r.run=v;
                else if(e.k=="charge_mps"&&num(x,v))r.charge=v;else if(e.k=="turn_dps"&&num(x,v))r.turn_dps=v;
                else if(e.k=="walk_native_mps"&&num(x,v))r.walk_native=v;else if(e.k=="run_native_mps"&&num(x,v))r.run_native=v;
                else if(e.k=="perception_m"&&num(x,v))r.perception=v;else if(e.k=="heavy_rank"&&num(x,v))r.heavy_rank=int(v);
                else if(e.k=="aggr_start"&&num(x,v))r.aggr_start=v;else if(e.k=="aggr_hit"&&num(x,v))r.aggr_hit=v;
                else if(e.k=="aggr_rear"&&num(x,v))r.aggr_rear=v;else if(e.k=="aggr_close_ps"&&num(x,v))r.aggr_close_ps=v;
                else if(e.k=="aggr_far_ps"&&num(x,v))r.aggr_far_ps=v;else if(e.k=="aggr_phase"&&num(x,v))r.aggr_phase=v;
                else if(e.k=="aggr_red_done"&&num(x,v))r.aggr_red_done=v;
                else if(e.k=="ichor_vfx_variant"){if(!num(x,v)||v<0||v>1)return fail(s.name,"ichor_vfx_variant");r.ichor_vfx_variant=int(v);} // H-R3
                else if(e.k=="phase_hp"){auto l=split(x,',');if(l.size()!=2||!num(l[0],r.phase_hp[0])||!num(l[1],r.phase_hp[1]))return fail(s.name,"phase_hp");}
                else if(e.k=="rest_p1"||e.k=="rest_p2"||e.k=="rest_p3"){const int p=e.k[6]-'1';if(!range(x,r.rest[p][0],r.rest[p][1]))return fail(s.name,e.k);}
                else if(e.k=="red_gap"){auto l=split(x,',');for(size_t i=0;i<3&&i<l.size();++i)if(!num(l[i],r.red_gap[i]))return fail(s.name,"red_gap");}
                else if(e.k=="red_per_60s"&&num(x,v))r.red_per_60=int(v);
                else if(e.k=="breather_every"){ // CRCADENCE01: finite integral count; never truncate a fractional cadence.
                    if(!num(x,v)||v<0||v>65535||std::floor(v)!=v)return fail(s.name,"breather_every");r.breather_every=int(v);}
                else if(e.k=="breather"){if(!range(x,r.breather[0],r.breather[1])||r.breather[0]<0||r.breather[1]<r.breather[0])return fail(s.name,"breather");}
                else if(e.k=="chain_max"){if(!num(x,v)||v<1||v>3||std::floor(v)!=v)return fail(s.name,"chain_max");r.chain_max=int(v);}
                else if(e.k=="chain_gap_s"){if(!num(x,v)||v<0||v>2)return fail(s.name,"chain_gap_s");r.chain_gap=v;}
                else if(e.k=="choke_clip")r.choke_clip=x;
                else if(e.k=="shake_clip")r.shake_clip=x;
                else if(e.k=="face_pressure"&&r.id=="tankdroid")r.face_pressure=x=="1";
                else if(e.k=="unreach_up_m"&&num(x,v))r.unreach_up=v;else if(e.k=="reposition_s"&&num(x,v))r.reposition_s=v;
                else if(e.k=="bellow_s"&&num(x,v))r.bellow_s=v;else if(e.k=="tempo_a"&&num(x,v))r.tempo_a=uint8_t(clampf(v,1,8));
                else if(e.k=="clips")r.clips=split(x,',');
                else if(e.k=="sounds")r.sounds=split(x,',');
                else if(e.k=="vfx"){for(auto& it:split(x,',')){if(!num(it,v))return fail(s.name,"vfx");r.vfx.push_back(uint16_t(v));}}

                else if(e.k=="poise_hp"||e.k=="knockdown_hp"){
                    float& threshold=e.k=="poise_hp"?r.poise_hp:r.knockdown_hp;
                    if(threshold||!num(x,v)||v<1||v>1000||v!=std::floor(v))return fail(s.name,e.k);
                    threshold=v;
                }
                else if(e.k=="down_clip"||e.k=="get_up_clip"){
                    auto& name=e.k=="down_clip"?r.down_clip:r.get_up_clip;
                    if(!name.empty()||x.empty()||x.size()>16||
                       x.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos)
                        return fail(s.name,e.k);
                    name=x;
                }
                else if(e.k=="loco"){for(auto& it:split(x,',')){const size_t q=it.find(':');if(q==std::string::npos)return fail(s.name,"loco");
                    static const char* n[6]={"hold","walk","run","bellow","stagger","pivot"};const std::string key=lower(trim(it.substr(0,q)));int idx=-1;
                    for(int i=0;i<6;++i)if(key==n[i])idx=i;if(idx<0)return fail(s.name,"loco key");r.loco_clip[idx]=trim(it.substr(q+1));}}
                else if(e.k=="wall"){const std::string w=lower(x);r.wall=w=="glance"?Wall::Glance:w=="daze"?Wall::Daze:w=="stagger"?Wall::Stagger:w=="stampede"?Wall::Stampede:Wall::Skid;}
                else if(e.k=="wall_window_s"&&num(x,v))r.wall_window=v;else if(e.k=="daze_s"&&num(x,v))r.daze_s=v;else if(e.k=="stagger_s"&&num(x,v))r.stagger_s=v;
                else if(e.k=="coordinated"){
                    if(x!="0"&&x!="1")return fail(s.name,e.k);
                    r.coordinated=x=="1";
                }
                else if(e.k=="pack"){const std::string p=lower(x);r.pack=p=="unit"?1:p=="alpha"?2:p=="stock"?3:0;}
                else if(e.k=="anti_hug_m"&&num(x,v))r.anti_hug_m=v;else if(e.k=="anti_hug_s"&&num(x,v))r.anti_hug_s=v;
                else if(e.k=="close_front_m"&&num(x,v))r.close_front_m=v;else if(e.k=="far_m"&&num(x,v))r.far_m=v;
                else if(e.k=="bellow_first")r.bellow_first=x!="0";else if(e.k=="bellow_len_s"&&num(x,v))r.bellow_len=v;
                else if(e.k=="gp1110"){if(x!="0"&&x!="1")return fail(s.name,"gp1110 must be 0 or 1");r.borhek_gp1110=x=="1";}
                else if(e.k=="spawn")r.slot_kinds=split(lower(x),',');
            }
            if(!kja_cr_profile_known(r.profile)||(r.pack==3&&!kja_cr_profile_stock(r.profile)))return fail(s.name,"unknown profile or stock pack");
            for(const auto& prior:t.cr)if(prior.profile==r.profile)return fail(s.name,"duplicate profile id (grant lookup must be unambiguous)");
            if(r.poise_hp&&(r.loco_clip[4].empty()||r.clip_index(r.loco_clip[4].c_str())<0))
                return fail(s.name,"poise requires a whitelisted stagger clip");
            if((r.knockdown_hp||!r.down_clip.empty()||!r.get_up_clip.empty())&&
               (!r.poise_hp||r.knockdown_hp<=r.poise_hp||r.down_clip.empty()||r.get_up_clip.empty()||
                r.clip_index(r.down_clip.c_str())<0||r.clip_index(r.get_up_clip.c_str())<0||
                !Creature::_stricmp_portable(r.down_clip.c_str(),r.get_up_clip.c_str())))
                return fail(s.name,"knockdown requires a higher threshold and two distinct whitelisted clips");
            if(r.coordinated&&(!t.g.souls04||t.g.circle_step_deg<=0||
                t.g.circle_gap_m<=0||t.g.circle_speed_scale<=0))
                return fail(s.name,"coordinated pack requires Souls and circle tuning");
            if(kja_cr_profile_stock(r.profile)&&!t.g.souls01)return fail(s.name,"stock profiles require Souls JKA scope");
            if(r.match_label.empty()||r.match_tag.empty()||r.match_model.empty())return fail(s.name,"match_label/match_tag/match_model required");
            if(r.clips.empty()||r.clips.size()>64)return fail(s.name,"clips whitelist");
            for(auto& l:r.loco_clip)if(!l.empty()&&r.clip_index(l.c_str())<0)return fail(s.name,"loco clip not whitelisted: "+l);
            if(!r.choke_clip.empty()&&r.clip_index(r.choke_clip.c_str())<0)return fail(s.name,"choke clip not whitelisted");
            if(!r.shake_clip.empty()&&r.clip_index(r.shake_clip.c_str())<0)return fail(s.name,"shake clip not whitelisted");
            if(r.tank()&&(r.match_label!="Droid_Tank"||r.match_model!="c_tankdroid"||
                          r.shake_clip.empty()||r.hull_h<=0.f||r.h_tell<=0.f||r.h_tell>r.hull_h))
                return fail(s.name,"tank identity or support contract");
            if(r.slot_kinds.empty())r.slot_kinds.push_back("floor_large");
            t.cr.push_back(r);continue;}
        // attack.<creature>.<id>
        const auto parts=split(s.name,'.');if(parts.size()<3)return fail(s.name,"attack name");
        const int ci=t.find_creature(parts[1]);if(ci<0)return fail(s.name,"creature row must precede its attacks");
        const Creature& C=t.cr[size_t(ci)];Attack A;A.creature=parts[1];A.id=parts[2];A.cr=ci;std::string err;
        if(C.profile==KJA_CR_P_RANCOR)rancor_commit_defaults(A);
        std::vector<std::string> locks,actives,vols,dcs;
        for(auto& e:s.kv){float v=0;const std::string& x=e.v;
            if(e.k=="kind"){const std::string k=lower(x);A.kind=k=="charge"?Kind::Charge:k=="cone"?Kind::Cone:Kind::Melee;}
            else if(e.k=="stage"&&num(x,v))A.stage=int(v);
            else if(e.k=="enabled")A.enabled=x!="0";
            else if(e.k=="clips"){if(!parse_segs(x,A.seg,A.nseg,err))return fail(s.name,err);}
            else if(e.k=="red"){if(lower(x)!="none"){A.red=true;if(!tvrange(x,A.red_on,A.red_off))return fail(s.name,"red");}}
            else if(e.k=="beats"&&num(x,v))A.nbeat=int(v);
            else if(e.k=="lock")locks=split(x,',');
            else if(e.k=="active")actives=split(x,',');
            else if(e.k=="volume")vols=split(x,'|');
            else if(e.k=="k2"){dcs=split(x,'|');}
            else if(e.k=="tempo_cost"&&num(x,v))A.tempo_cost=int(v);
            else if(e.k=="ticket"){const std::string k=lower(x);A.ticket=k=="red"?Tk::Red:k=="gap"?Tk::Gap:k=="pounce"?Tk::Pounce:k=="special"?Tk::Special:Tk::Melee;}
            else if(e.k=="recover_hit"){if(!tv(x,A.rec_hit))return fail(s.name,"recover_hit");}
            else if(e.k=="recover_whiff"){if(!tv(x,A.rec_whiff))return fail(s.name,"recover_whiff");}
            else if(e.k=="open_on_whiff")A.open_on_whiff=x!="0";
            else if(e.k=="cooldown"&&num(x,v))A.cooldown=v;
            else if(e.k=="select"){if(!parse_select(x,A,err))return fail(s.name,err);}
            else if(e.k=="commit_min_m"||e.k=="commit_max_m"||e.k=="commit_stop_m"||e.k=="commit_hit_max_m"){
                if(!num(x,v)||v<0||v>50)return fail(s.name,e.k);
                if(e.k=="commit_min_m")A.commit_min=v;else if(e.k=="commit_max_m")A.commit_max=v;
                else if(e.k=="commit_stop_m")A.commit_stop=v;else A.commit_hit_max=v;
            }
            else if(e.k=="hp_below"&&num(x,v))A.hp_below=clampf(v,0,101);
            else if(e.k=="min_difficulty"&&num(x,v))A.min_difficulty=int(clampf(v,0,2));
            else if(e.k=="charge_speed"&&num(x,v))A.charge_speed=clampf(v,0,20);
            else if(e.k=="weight"&&num(x,v))A.weight=v;else if(e.k=="strength"&&num(x,v))A.strength=int(v);
            else if(e.k=="trigger"){A.trig=true;for(auto& it:split(x,'|')){const size_t q=it.find(':');if(q==std::string::npos)return fail(s.name,"trigger");
                const std::string k=lower(trim(it.substr(0,q)));if(!num(it.substr(q+1),v))return fail(s.name,"trigger value");
                if(k=="dwell")A.trig_dwell=v;else if(k=="aggr")A.trig_aggr=v;else if(k=="after")A.trig_after=v;else return fail(s.name,"trigger key");}}
            else if(e.k=="route"){const std::string k=lower(x);A.route=k=="cast"?Route::Cast:k=="none"?Route::None:Route::Claw;}
            else if(e.k=="cues"){if(!parse_cues(x,C,A,err))return fail(s.name,err);}
            else if(e.k=="souls_damage_milli"){if(!num(x,v)||v<1000||v>3000||std::floor(v)!=v)return fail(s.name,"souls_damage_milli");A.souls_damage_milli=int(v);}
            else if(e.k=="souls_knockdown_ms"){if(!num(x,v)||(v!=0&&v!=1500))return fail(s.name,"souls_knockdown_ms (0 or qualified 1500)");A.souls_knockdown_ms=int(v);}
            else if(e.k=="authored")A.authored=x;else if(e.k=="counters")A.counters=x;
            else if(e.k=="travel"){auto f=split(x,':');if(f.size()<3||!tvrange(f[0],A.ta0,A.ta1)||!num(f[1],A.travel_off)||!num(f[2],A.travel_max))return fail(s.name,"travel");
                if(f.size()>3&&!num(f[3],A.travel_min))return fail(s.name,"travel min");A.travel=true;}
            else if(e.k=="charge"){for(auto& it:split(x,',')){const size_t q=it.find(':');if(q==std::string::npos)return fail(s.name,"charge");
                const std::string k=lower(trim(it.substr(0,q)));if(!num(it.substr(q+1),v))return fail(s.name,"charge value");
                if(k=="accel")A.accel_s=v;else if(k=="brake")A.brake_extra=v;else if(k=="max")A.max_dist=v;else if(k=="min_range")A.min_range=v;
                else if(k=="steer")A.steer_dps=v;else if(k=="stop_short")A.stop_short=v;else if(k=="passes")A.max_passes=int(v);else return fail(s.name,"charge key");}}
            else if(e.k=="whiff"){
                if(!A.whiff_clip.empty()||x.empty()||x.size()>16||
                   x.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos)
                    return fail(s.name,"whiff requires one plain clip name");
                A.whiff_clip=x;
            }
            else if(e.k=="charge_loop_mps"||e.k=="choice_after_attack"||e.k=="choice_after_evade"){
                if(!num(x,v)||v<=0||v>(e.k=="charge_loop_mps"?20.f:2.f))return fail(s.name,e.k);
                if(e.k=="charge_loop_mps")A.charge_loop_mps=v;
                else if(e.k=="choice_after_attack")A.choice_after_attack=v;
                else A.choice_after_evade=v;
            }
            else if(e.k=="arrive"){auto f=split(x,':');if(f.size()<4)return fail(s.name,"arrive");Seg* tmp=&A.arrive;int one=0;
                if(!parse_segs(f[0],tmp,one,err))return fail(s.name,err);if(!tvrange(f[1],A.arrive_a0,A.arrive_a1)||!num(f[2],A.arrive_r)||!num(f[3],A.arrive_arc))return fail(s.name,"arrive");
                A.has_arrive=true;}
            else if(e.k=="d"){if(!parse_d(x,A,err))return fail(s.name,err);}
            else if(e.k=="d_norepeat")A.d_norepeat=x!="0";
            else if(e.k=="ticks"){A.nticks=0;for(auto& it:split(x,',')){if(A.nticks>=MAX_TICK)return fail(s.name,"ticks <= 3");if(!tv(it,A.tick[A.nticks++]))return fail(s.name,"tick");}}
            else if(e.k=="spell"&&num(x,v))A.spell=uint16_t(v);
            else if(e.k=="cast_at"){if(!tv(x,A.cast_at))return fail(s.name,"cast_at");A.has_cast=true;}
            else if(e.k=="area")A.area=x!="0";
            else if(e.k=="grab_followup")A.grab_followup=x!="0";
            else if(e.k=="reaction"){if(x!="none"&&x!="light"&&x!="heavy")return fail(s.name,"reaction");A.reaction=x=="heavy"?2:x=="light"?1:0;}
        }
        if((A.commit_min>=0)!=(A.commit_max>=0)||A.commit_min>A.commit_max)return fail(s.name,"commit window");
        if(A.commit_stop>=0&&(A.commit_stop<A.commit_min||A.commit_stop>A.commit_max||A.commit_hit_max<A.commit_stop||A.commit_hit_max>A.commit_max))return fail(s.name,"commit closing reach");
        if(kja_cr_profile_stock(C.profile)&&A.red)return fail(s.name,"stock red requires REDFLASH01 host splice");
        if(!A.nseg)return fail(s.name,"clips");
        for(int i=0;i<A.nseg;++i)if(C.clip_index(A.seg[i].clip)<0)return fail(s.name,std::string("clip not whitelisted: ")+A.seg[i].clip);
        if(A.has_arrive&&C.clip_index(A.arrive.clip)<0)return fail(s.name,"arrive clip not whitelisted");
        if(!A.whiff_clip.empty()&&(A.kind!=Kind::Charge||C.clip_index(A.whiff_clip.c_str())<0||
                                   A.rec_whiff.d||A.rec_whiff.base<=0.f||A.rec_whiff.base>=60.f))
            return fail(s.name,"whiff charge clip, whitelist or recovery");
        if(A.charge_loop_mps>0&&(A.kind!=Kind::Charge||!A.seg[A.nseg-1].loop))
            return fail(s.name,"charge_loop_mps requires final charge loop");
        if(A.nbeat<1||A.nbeat>MAX_BEAT)return fail(s.name,"beats 1..3");
        if(int(locks.size())!=A.nbeat||int(actives.size())!=A.nbeat||int(vols.size())!=A.nbeat)return fail(s.name,"lock/active/volume need one entry per beat");
        for(int b=0;b<A.nbeat;++b){Beat& B=A.beat[b];
            if(!tv(locks[size_t(b)],B.lock)||!tvrange(actives[size_t(b)],B.a0,B.a1))return fail(s.name,"lock/active value");
            auto vv=split_volumes(vols[size_t(b)]);if(vv.empty()||vv.size()>MAX_VOL)return fail(s.name,"volumes per beat");
            for(auto& one:vv){if(!parse_volume(one,B.vol[B.nvol],err))return fail(s.name,err);++B.nvol;}
            if(!dcs.empty()){ // BOMA-H7: "[route:]dc:fx[:g]" per beat; the route token (claw/cast/none) is skipped (it was read as the DC,
                              // so every rider parsed as dc 0 / fx = DC); '+' = per-volume entries (last one repeats); ":g" = rider only
                              // while the target is grounded (<= 0.20 m), else the strike rolls damage only
                const auto k2parts=split(dcs[size_t(b)<dcs.size()?size_t(b):dcs.size()-1],'+'); // integration v001: renamed (C4456)
                for(int v=0;v<std::max(1,B.nvol)&&v<MAX_VOL;++v){const auto f=split(k2parts[std::min(size_t(v),k2parts.size()-1)],':');size_t o=0;float dc=0,fx=0;
                    if(!f.empty()&&!num(f[0],dc)){o=1;dc=0;}
                    if(!(f.size()>o&&num(f[o],dc)))dc=0;if(!(f.size()>o+1&&num(f[o+1],fx)))fx=0;
                    B.vdc[v]=uint8_t(clampf(dc,0,60));B.vfx[v]=uint16_t(clampf(fx,0,60000));B.vgr[v]=f.size()>o+2&&lower(trim(f[o+2]))=="g";
                    B.vkind[v]=B.vdc[v]?uint8_t(KJA_CR_EK_KNOCKDOWN):uint8_t(KJA_CR_EK_DAMAGE);}
                B.dc=B.vdc[0];B.fx_ms=B.vfx[0];B.kind=B.vkind[0];}}
        const auto tank_fire=A.tank_fire();
        if(tank_fire!=kja_tank02::Fire::None){
            using F=kja_tank02::Fire;
            const int beats=tank_fire==F::Burst?3:tank_fire==F::Lob?1:2;
            const char* clip=tank_fire==F::Burst?"b0a2":tank_fire==F::Lob?"b0a3":"b0a1";
            if(!C.tank()||A.kind!=Kind::Melee||A.route!=Route::None||A.red||A.area||A.reaction||
               A.grab_followup||A.tempo_cost!=beats||A.nbeat!=beats||A.nseg!=1||A.seg[0].loop||
               A.seg[0].has_cut||std::strcmp(A.seg[0].clip,clip)||A.nd[0]||A.nd[1])
                return fail(s.name,"tank projectile row contract");
        }else if(A.tempo_cost<A.nbeat)A.tempo_cost=A.nbeat;
        if(A.red&&A.ticket!=Tk::Special)A.ticket=Tk::Red; // a red special (ichor) keeps its special ticket; red is A.red
        A.index=int(t.at.size());t.cr[size_t(ci)].attacks.push_back(A.index);t.at.push_back(A);
    }
    // BORHEK_GP1110 v001: scoped source overlay of the effective rows, shared on BOTH sides before hashing.
    // Charger HeadButt montage: 2.10 s whole exchange; contact .811667..1.044886. See REPORT values table.
    // Our OWN rig controls contact: gore m0a1 .37..47, headbutt m0a2 .00..08; no JFO motion is copied.
    const int bi=t.find_creature("borhek");
    if(bi>=0){Creature& c=t.cr[size_t(bi)];
        if(c.borhek_gp1110&&c.profile==KJA_CR_P_BORHEK&&c.match_label=="Creature_Borhek"&&c.match_tag=="KJA_S2_OWNED"&&c.model_ok("c_borhek")){
            c.walk=.65f;c.walk_native=.65f;c.run=5.8f;c.run_native=5.8f;
            c.turn_dps=110.f;c.far_m=4.2f;c.face_pressure=true;c.loco_clip[0]="creadyr";
            for(auto& p:c.rest)p[0]=p[1]=.4f;
            for(int index:c.attacks){Attack& a=t.at[size_t(index)];
                if(a.id!="gore"&&a.id!="headbutt")continue;
                if(a.stage!=1||!a.enabled||a.nbeat!=1||a.red)return fail("creature.borhek","GP1110 baseline melee shape changed; rebase required");
                std::string err;const bool gore=a.id=="gore";
                // The signed-off playtest clip entries retain GP1110's locomotion.
                // All other rows still use the measured baseline combat timing.
                if (a.nseg == 2 && !std::strcmp(a.seg[0].clip, gore ? "kjabor_gore" : "kjabor_butt") &&
                    a.seg[0].has_cut && !a.seg[0].loop && !std::strcmp(a.seg[1].clip, "creadyr") &&
                    a.seg[1].loop) continue;
                if(!parse_segs(gore?"creadyr:0.45,m0a1:0.633333,creadyr~":"creadyr:0.78,m0a2:0.266667,creadyr~",a.seg,a.nseg,err))return fail("creature.borhek",err);
                a.beat[0].lock=TV{gore?.44f:.48f,false};
                a.beat[0].a0=TV{gore?.82f:.78f,false};a.beat[0].a1=TV{gore?.92f:.86f,false};
                a.rec_hit=a.rec_whiff=TV{1.70f,false};a.cooldown=.4f;
            }
            // Tuning is part of protocol identity. Old and new binaries cannot silently agree on different effective rows.
            h=kja_cr_fnv1a("borhek_gp1110_v001",h);
        }
    }
    t.hash=h?h:1u;
    return true;
}
inline bool load_file(const char* path,std::string& text){
    FILE* f=std::fopen(path,"rb");if(!f)return false;char buf[4096];size_t n;text.clear();
    while((n=std::fread(buf,1,sizeof buf,f))>0)text.append(buf,n);std::fclose(f);return true;
}
// Director spawn rule (2026-10-08, overrides plan R1): creatures spawn on the GROUND only (floor large slots), never on
// platforms; humanoids may use platforms. Slots stay data ([spawn.*]) because KIT04 replaces plcaa's layout.
inline bool spawn_allowed(const Creature* c,const SpawnSlot& s){
    if(!c)return s.kind!="small"||true; // humanoids: every kind
    if(s.kind=="platform"||s.kind=="small"||s.top>GROUNDED_M)return false;
    for(auto& k:c->slot_kinds)if(k==s.kind)return true;
    return false;
}
// repair v002 - RUNTIME ground-only gate (K2 attach, before arming). arena = the K2 module resref; (x, y) = the creature's
// feet; above_floor = feet height over the arena floor (NaN = unknown). Returns the slot that refuses the creature, or
// nullptr. CRINT01: a ground-only creature is refused at any measured raised position when this arena has a floor datum.
// Otherwise the authored refusal circles remain applicable. A floor datum returned for global raised admission is not
// the creature's actual spawn position. A creature on the floor beside a dais, or with unknown height/module, is not
// refused. The current merged terminal is the first enforcement; this independently guards attachment.
inline const SpawnSlot* spawn_refusal(const std::vector<SpawnSlot>& slots,const Creature& c,const char* arena,float x,float y,float above_floor){
    if(!arena||!*arena)return nullptr;const SpawnSlot* worst=nullptr;
    // CRINT01: ground-only applies to every raised position, not three hand-entered circles.
    // An arena floor datum and a successful height probe are required; unknown module/height still falls back.
    bool platforms=false;for(const auto& kind:c.slot_kinds)platforms|=kind=="platform";
    if(!platforms&&std::isfinite(above_floor)&&above_floor>=2.f*GROUNDED_M){
        for(const auto& s:slots)if(!Creature::_stricmp_portable(s.arena.c_str(),arena)&&(s.kind=="floor_large"||s.kind=="floor"))return &s;
    }
    for(const SpawnSlot& s:slots){if(Creature::_stricmp_portable(s.arena.c_str(),arena))continue;
        const float ex=x-s.x,ey=y-s.y;if(ex*ex+ey*ey>s.clear*s.clear||spawn_allowed(&c,s))continue;
        const float need=std::max(s.top*.5f,2.f*GROUNDED_M);if(!std::isfinite(above_floor)||above_floor<need)continue;
        if(!worst||s.top>worst->top)worst=&s;}
    return worst;
}

// ===================================================================================================== landmark tracks
// Text format written by tools/landmarks_to_text_v001.py from the landmark sampler JSON (kja.creature02.landmarks.v001,
// 60 Hz, model space, sampled on the SCALED model; never multiplied after sampling):
//   track <clip> <hz> <samples>        then per node:   node <name>   followed by <samples> lines "x y z"
struct Track{
    std::string clip;float hz=60;int n=0;std::vector<std::string> nodes;std::vector<V3> p;
    int node(const char* name)const{for(size_t i=0;i<nodes.size();++i)if(!Creature::_stricmp_portable(nodes[i].c_str(),name))return int(i);return -1;}
    float length()const{return n>1?float(n-1)/hz:0.f;}
    V3 at(int k,float t)const{
        if(k<0||n<1)return V3{0,0,0};const float f=clampf(t*hz,0,float(n-1));const int i=int(f);const float u=f-float(i);
        const V3 a=p[size_t(k*n+i)],b=p[size_t(k*n+std::min(i+1,n-1))];return a+(b-a)*u;
    }
};
struct TrackSet{
    std::vector<Track> tracks;
    const Track* find(const char* clip)const{for(auto& t:tracks)if(!Creature::_stricmp_portable(t.clip.c_str(),clip))return &t;return nullptr;}
    bool load_text(const std::string& text,std::string& err){
        // CRCONTACT01: malformed/truncated data must never become zero-filled contact geometry.
        // Parse atomically. No caller can retain a partly loaded track after a refusal.
        tracks.clear();err.clear();std::vector<Track> parsed;size_t i=0;Track* cur=nullptr;int k=-1,row=0;
        auto fail=[&](const char* why){err=why;tracks.clear();return false;};
        auto complete=[&](){return !cur||(k>=0&&row==cur->n);};
        while(i<text.size()){size_t e=text.find('\n',i);if(e==std::string::npos)e=text.size();const std::string line=trim(text.substr(i,e-i));i=e+1;
            if(line.empty()||line[0]=='#')continue;
            if(line.rfind("track ",0)==0){
                if(!complete())return fail("incomplete node samples");
                Track t;char clip[64]{},extra=0;float hz=0;int n=0;
                if(std::sscanf(line.c_str()+6,"%63s %f %d %c",clip,&hz,&n,&extra)!=3||!std::isfinite(hz)||hz<=0||n<1||n>100000)return fail("bad track line");
                for(const auto& old:parsed)if(!Creature::_stricmp_portable(old.clip.c_str(),clip))return fail("duplicate track");
                t.clip=clip;t.hz=hz;t.n=n;parsed.push_back(t);cur=&parsed.back();k=-1;row=0;continue;}
            if(line.rfind("node ",0)==0){
                if(!cur)return fail("node before track");
                if(k>=0&&row!=cur->n)return fail("incomplete node samples");
                const std::string name=trim(line.substr(5));
                if(name.empty()||name.size()>23||name.find_first_of(" \t")!=std::string::npos)return fail("bad node name");
                if(cur->node(name.c_str())>=0)return fail("duplicate node");
                cur->nodes.push_back(name);cur->p.resize(cur->nodes.size()*size_t(cur->n));k=int(cur->nodes.size())-1;row=0;continue;}
            if(!cur||k<0||row>=cur->n)return fail("sample outside node");
            float x,y,z;char extra=0;
            if(std::sscanf(line.c_str(),"%f %f %f %c",&x,&y,&z,&extra)!=3||!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z))return fail("bad sample");
            cur->p[size_t(k*cur->n+row)]=V3{x,y,z};++row;}
        if(parsed.empty())return fail("empty tracks");
        if(!complete())return fail("incomplete node samples");
        tracks.swap(parsed);return true;
    }
};

// ===================================================================================================== world services
struct Collider{V3 feet{0,0,0};float radius=.45f,height=1.78f,above_floor=0;}; // the player's REAL collider (K2 metres)
struct Services{
    void* ctx=nullptr;
    bool (*los)(void*,V3 from,V3 to)=nullptr;                          // MASK_SOLID world trace is clear
    float (*step)(void*,V3 from,V3 to,float radius,V3* landed)=nullptr; // one traced travel step: fraction 0..1
    float (*lane)(void*,V3 from,float yaw,float dist,float radius)=nullptr; // free distance along a hull-width lane
    int trace_calls=0,steps=0;float max_step=0;
    float (*floor)(void*,V3)=nullptr;
    bool (*on_screen)(void*,V3)=nullptr; // per actor, existing JA view-angle check; not a wire field
    bool (*rider)(void*,int)=nullptr; // RANCOR01: actual ground entity, never inferred from target height
    bool v105_ai=true,v105_red=true;
    float poise_scale=1.f;
    bool creature_knockdown=true;
};
struct MoveResult{V3 end{0,0,0};bool blocked=false;int steps=0;};
// Sub-stepped, traced travel: every step <= 3 m and traced. It never climbs: z stays on the traced floor.
inline MoveResult travel(Services& s,V3 from,V3 to,float radius){
    MoveResult r;r.end=from;const V3 d=to-from;const float L=len2d(d);if(L<1e-5f){r.end=V3{to.x,to.y,from.z};return r;}
    const int n=std::max(1,int(std::ceil(L/MAX_TRAVEL_STEP_M-1e-6f)));
    for(int i=1;i<=n;++i){
        const V3 a=r.end,b=from+d*(float(i)/float(n));V3 landed=V3{b.x,b.y,from.z};
        const float frac=s.step?s.step(s.ctx,a,V3{b.x,b.y,from.z},radius,&landed):1.f;
        ++s.trace_calls;++s.steps;++r.steps;s.max_step=std::max(s.max_step,len2d(b-a));
        if(frac<1.f){r.end=landed;r.blocked=true;return r;}
        r.end=V3{b.x,b.y,landed.z};
    }
    return r;
}

// ===================================================================================================== contact
struct ContactCtx{V3 feet{0,0,0};float yaw=0;float floor_z=0;const Track* track=nullptr;float clip_t0=0,clip_t1=0;
    float frac0=0,frac1=0;V3 travel_from{0,0,0},travel_to{0,0,0};float chest=2.f;};
inline bool band_ok(const Volume& v,const Collider& c,float floor_z){const float f=c.feet.z-floor_z;return f<=v.hi&&f+c.height>=v.lo;}
inline bool los_ok(Services& s,V3 a,V3 b){++s.trace_calls;return !s.los||s.los(s.ctx,a,b);}
// One volume, swept over the interval the caller passes (clip times for node/cap, window fractions for arc/ring/line,
// travel endpoints for box). true = qualified; *point = contact point (K2 metres).
inline bool hit_volume(const Volume& v,const ContactCtx& x,const Collider& c,Services& svc,V3* point){
    const V3 axis_lo=c.feet+V3{0,0,c.radius},axis_hi=c.feet+V3{0,0,std::max(c.radius,c.height-c.radius)};
    const V3 centre=c.feet+V3{0,0,c.height*.5f};
    switch(v.shape){
    case Shape::Arc:{
        if(!band_ok(v,c,x.floor_z))return false;
        const V3 loc=to_local(x.feet,x.yaw,c.feet);const float d=len2d(loc);
        if(d<v.reach_lo-c.radius-v.radius||d>v.reach_hi+c.radius+v.radius)return false;
        const float ang=std::atan2(-loc.x,loc.y)/DEG;
        float a0=v.arc_from+(v.arc_to-v.arc_from)*x.frac0,a1=v.arc_from+(v.arc_to-v.arc_from)*x.frac1;if(a0>a1)std::swap(a0,a1);
        const float pad=(c.radius+v.radius)/std::max(d,.1f)/DEG;
        if(ang<a0-pad||ang>a1+pad)return false;
        if(point)*point=V3{c.feet.x,c.feet.y,x.floor_z+clampf(c.feet.z-x.floor_z+c.height*.5f,v.lo,v.hi)};
        return los_ok(svc,x.feet+V3{0,0,x.chest},centre);}
    case Shape::Node:case Shape::Cap:{
        if(!band_ok(v,c,x.floor_z)||!x.track)return false;
        const int a=x.track->node(v.node),b=v.shape==Shape::Cap?x.track->node(v.node2):a;if(a<0||b<0)return false;
        // CRCONTACT02: Track::at is piecewise linear at k/hz. An arbitrary phase
        // start plus 1/hz may straddle a corner and invent a chord through it.
        if(!std::isfinite(x.track->hz)||x.track->hz<=0||!std::isfinite(x.clip_t0)||!std::isfinite(x.clip_t1)||x.clip_t1<x.clip_t0)return false;
        float t=clampf(x.clip_t0,0,x.track->length()),end=clampf(x.clip_t1,0,x.track->length());
        V3 pa=to_world(x.feet,x.yaw,x.track->at(a,t)),pb=to_world(x.feet,x.yaw,x.track->at(b,t));
        int knot=int(std::floor(t*x.track->hz))+1;
        for(int guard=0;guard<100000;++guard){
            // A float product can round to the previous key. Advance until the
            // next representable key is strictly later, preserving knot order.
            while(knot<x.track->n&&float(knot)/x.track->hz<=t)++knot;
            const float tn=std::min(end,knot<x.track->n?float(knot)/x.track->hz:end);
            const V3 na=to_world(x.feet,x.yaw,x.track->at(a,tn)),nb=to_world(x.feet,x.yaw,x.track->at(b,tn));
            V3 cp{0,0,0};float dist;
            if(v.shape==Shape::Node)dist=seg_seg(pa,na,axis_lo,axis_hi,&cp); // sphere centre swept between samples
            else{const V3 ma=(pa+na)*.5f,mb=(pb+nb)*.5f;V3 mid,end_point;
                dist=seg_seg(pa,pb,axis_lo,axis_hi,&cp);
                const float d2=seg_seg(ma,mb,axis_lo,axis_hi,&mid),d3=seg_seg(na,nb,axis_lo,axis_hi,&end_point);
                // Retain the witness belonging to the minimum distance.
                if(d2<dist){dist=d2;cp=mid;}if(d3<dist){dist=d3;cp=end_point;}}
            if(dist<=v.radius+c.radius){if(point)*point=cp;return los_ok(svc,x.feet+V3{0,0,x.chest},centre);}
            if(tn>=end)break;t=tn;pa=na;pb=nb;++knot;
        }
        return false;}
    case Shape::Box:{
        if(!band_ok(v,c,x.floor_z))return false;
        const V3 loc=to_local(x.travel_from,x.yaw,c.feet);const float moved=len2d(x.travel_to-x.travel_from);
        if(std::fabs(loc.x)>v.half_x+c.radius||loc.y<v.y0-c.radius||loc.y>v.y1+moved+c.radius)return false;
        if(point)*point=c.feet+V3{0,0,c.height*.5f};
        return los_ok(svc,x.travel_to+V3{0,0,x.chest},centre);}
    case Shape::Ring:case Shape::RingX:{
        if(c.above_floor>GROUNDED_M)return false; // grounded only, never a z-band (C5)
        const V3 ctr=x.feet+fwd(x.yaw)*v.fwd;const float d=len2d(c.feet-ctr);
        float r0=v.r0,r1=v.r1;
        if(v.shape==Shape::RingX){const float ra=v.r0+(v.r1-v.r0)*x.frac0,rb=v.r0+(v.r1-v.r0)*x.frac1;r0=std::min(ra,rb)-v.width*.5f;r1=std::max(ra,rb)+v.width*.5f;}
        if(d<r0-c.radius||d>r1+c.radius)return false;
        if(point)*point=c.feet;
        return los_ok(svc,ctr+V3{0,0,.3f},c.feet+V3{0,0,.3f});}
    case Shape::Line:{
        if(c.above_floor>GROUNDED_M)return false;
        const float s0=v.speed*x.frac0,s1=v.speed*x.frac1; // frac carries seconds since the window opened for lines
        const float lo=std::max(0.f,s0-v.speed*v.live),hi=std::min(v.length,s1);if(hi<lo)return false;
        const int lines=v.vdeg>0?2:1;
        for(int k=0;k<lines;++k){const float yaw=x.yaw+(lines==2?(k?.5f:-.5f)*v.vdeg*DEG:0.f);
            const V3 loc=to_local(x.feet,yaw,c.feet);
            if(std::fabs(loc.x)<=v.width*.5f+c.radius&&loc.y>=lo-c.radius&&loc.y<=hi+c.radius){if(point)*point=c.feet;
                return los_ok(svc,x.feet+fwd(yaw)*loc.y+V3{0,0,.3f},c.feet+V3{0,0,.3f});}}
        return false;}
    case Shape::Cone:{
        // A missing head landmark cannot silently move an 8 m breath cone to the chest.
        // A measured, explicitly authored fallback remains supported for fixture/legacy rows.
        V3 emit{0,0,0};bool emitter_valid=false;
        if(x.track){const int a=x.track->node(v.node);if(a>=0){emit=to_world(x.feet,x.yaw,x.track->at(a,x.clip_t1));emitter_valid=true;}}
        if(!emitter_valid&&v.has_emit){emit=to_world(x.feet,x.yaw,V3{0,v.efwd,v.eup});emitter_valid=true;}
        if(!emitter_valid)return false;
        const V3 to=centre-emit;const float d=len(to);if(d>v.range+c.radius||d<1e-4f)return false;
        const float pitch=-std::atan2(-to.z,len2d(to))/DEG; // actual elevation of the target from the emitter
        const float down=-pitch;                              // degrees below horizontal
        const float horiz=std::fabs(bearing(emit,x.yaw,c.feet))/DEG;
        const float pad=std::atan2(c.radius,d)/DEG;
        if(horiz>v.half_deg+pad)return false;
        if(down<v.pitch_lo-v.half_deg-pad||down>v.pitch_hi+v.half_deg+pad)return false;
        if(point)*point=centre;
        return los_ok(svc,emit,centre);}
    default:return false;
    }
}

// ===================================================================================================== natural TEMPO
// TEMPO01 family `natural` (C8): A tokens per 3 s on UNPAUSED time; free tokens are capped at A minus the outstanding
// reservations, so reservations never raise the rate. A combo reserves all beat tokens at commit (never truncated);
// a single reserves one at lock. A reserved token is always paid (a reserved sequence never reaches VF_TEMPO, D4); an
// unreserved strike with an empty bucket is a forced MISS (VF_TEMPO, no die). New reservation auto-refunds the old one.
struct NaturalTempo{
    float a=2.f;uint32_t round_ms=3000;double free=2.0,clock_ms=0;
    struct Res{uint32_t seq=0;uint8_t n=0,used=0;bool live=false;};Res res{};
    uint32_t granted=0,refused=0,forced_miss=0,refunds=0;
    void reset(float a_){a=a_;free=a_;clock_ms=0;res=Res{};}
    int outstanding()const{return res.live?int(res.n-res.used):0;}
    void advance(double ms,bool paused){
        if(paused||!(ms>0))return;if(ms>250)ms=250;clock_ms+=ms;free+=ms*double(a)/double(round_ms);
        const double cap=std::max(0.0,double(a)-double(outstanding()));if(free>cap)free=cap;
    }
    bool reserve(uint32_t seq,uint8_t n){
        if(res.live&&res.seq!=seq)refund(res.seq);
        if(res.live&&res.seq==seq)return true;
        if(n<1||free+1e-6<double(n)){++refused;return false;}
        free-=n;if(free<0)free=0;res=Res{seq,n,0,true};++granted;return true;
    }
    bool live(uint32_t seq)const{return res.live&&res.seq==seq;}
    bool consume(uint32_t seq){if(!live(seq)||res.used>=res.n)return false;++res.used;if(res.used>=res.n)res.live=false;return true;}
    void refund(uint32_t seq){if(!live(seq))return;free+=double(res.n-res.used);res.live=false;++refunds;
        const double cap=double(a);if(free>cap)free=cap;}
    bool take_single(){if(free+1e-6>=1.0){free-=1.0;if(free<0)free=0;return true;}++forced_miss;return false;}
    // repair v002: a token already PAID (consume or take_single) for a strike that then made no roll (R_ITEM / R_NATIVE) goes
    // back to the free pool, capped at A minus the outstanding reservation (never raises the rate, never adds a roll)
    void give_back(){free+=1.0;const double cap=std::max(0.0,double(a)-double(outstanding()));if(free>cap)free=cap;++refunds;}
    uint16_t free_milli()const{return uint16_t(clampf(float(free*1000.0),0,65535));}
};

// ===================================================================================================== K2 strike ledger
// Validates JA strikes before any token or roll (D2): producer session, host epoch, slot identity (object, generation,
// owner epoch), target identity, monotonic sequence, the (owner epoch, clip_seq, beat) key once only, the clip lease the
// contact was qualified on, the phase window, and the unpaused age. Pure: the K2 layer supplies the context.
struct LedgerSlot{uint32_t object_id=0,generation=0,owner_epoch=0,clip_seq=0,phase_seq=0;bool armed=false;uint16_t profile=0;bool custom_target=false;uint32_t target=0,target_generation=0;};
struct LedgerCtx{uint32_t host_epoch=0,player_id=0,player_generation=0;LedgerSlot slot[KJA_CR_SLOTS];double unpaused_ms=0;
    double strike_unpaused_ms=0;uint32_t grace_ms=250,phase_window=6;};
struct Ledger{
    uint32_t session=0,last_seq=0;uint64_t keys[64]{};int nkeys=0,next=0;uint32_t rejects=0;
    void reset(){*this=Ledger{};}
    // (owner epoch, slot, clip lease, beat): owner epochs are per slot, so the slot is part of the key (two creatures with the
    // same epoch and clip counter must never collide; found by P02's mixed encounter, 2026-10-09).
    static uint64_t key(uint32_t epoch,uint8_t slot,uint32_t clip_seq,uint8_t beat){
        return (uint64_t(epoch)<<32)|(uint64_t(clip_seq&0xFFFFFFu)<<8)|(uint64_t(slot&15u)<<4)|uint64_t(beat&15u);}
    bool seen(uint64_t k)const{for(int i=0;i<nkeys;++i)if(keys[i]==k)return true;return false;}
    void remember(uint64_t k){keys[next]=k;next=(next+1)%64;if(nkeys<64)++nkeys;}
    uint16_t check(const kja_cr_strike& s,uint32_t ja_session,const LedgerCtx& c){
        auto rej=[&](uint16_t r){++rejects;return r;};
        if(!ja_session||s.producer_session!=ja_session)return rej(KJA_CR_VS_R_SESSION);
        if(session!=ja_session){session=ja_session;last_seq=0;nkeys=0;next=0;}
        if(s.seq<=last_seq)return rej(s.seq==last_seq?uint16_t(KJA_CR_VS_R_DUPLICATE):uint16_t(KJA_CR_VS_R_REORDER));
        last_seq=s.seq; // consumed even when rejected below: a stale record can never be retried
        if(!c.host_epoch||s.host_epoch!=c.host_epoch)return rej(KJA_CR_VS_R_EPOCH);
        if(s.slot>=KJA_CR_SLOTS)return rej(KJA_CR_VS_R_SLOT);
        const LedgerSlot& L=c.slot[s.slot];
        if(!L.armed||L.object_id!=s.attacker)return rej(KJA_CR_VS_R_SLOT);
        if(L.generation!=s.attacker_generation)return rej(KJA_CR_VS_R_GENERATION);
        if(L.owner_epoch!=s.owner_epoch)return rej(KJA_CR_VS_R_EPOCH);
        if(L.profile!=s.profile_id)return rej(KJA_CR_VS_R_PROFILE);
        if(s.target!=(L.custom_target?L.target:c.player_id)||s.target_generation!=(L.custom_target?L.target_generation:c.player_generation))return rej(KJA_CR_VS_R_TARGET);
        if(s.flags&KJA_CR_SF_AREA_SECONDARY)return rej(KJA_CR_VS_R_AREA_SECONDARY); // D7: presentation only
        const unsigned shot=s.flags&kja_tank02::ImpactMask;
        if(shot&&(L.profile!=KJA_CR_P_TANKDROID||(s.flags!=kja_tank02::Release&&s.flags!=kja_tank02::Impact)||
                  s.beat>=MAX_BEAT))return rej(KJA_CR_VS_R_PHASE);
        const uint8_t beat=uint8_t(s.beat|(shot==kja_tank02::Impact?kja_tank02::ImpactKeyBit:0));
        const uint64_t k=key(s.owner_epoch,s.slot,s.clip_seq,beat);
        if(seen(k))return rej(KJA_CR_VS_R_DUPLICATE);
        if(s.clip_seq!=L.clip_seq)return rej(KJA_CR_VS_R_CLIP);
        if(s.phase_seq>L.phase_seq||L.phase_seq-s.phase_seq>c.phase_window)return rej(KJA_CR_VS_R_PHASE);
        if(c.unpaused_ms-c.strike_unpaused_ms>double(c.grace_ms))return rej(KJA_CR_VS_R_LATE);
        remember(k);
        return KJA_CR_VS_ROLLED;
    }
};

// ===================================================================================================== coordinator
// One instance for the whole encounter (Game AI Uncovered p.47, centralised tokens). Pure; the JA glue steps creatures
// in HEAVY rank order (1 = rancor first) so the higher priority creature always asks first.
struct Coordinator{
    kja_klor::Pack klor; // KLOR01: one hostile arena pack, distinct from brood/alpha tickets
    struct Claim{bool live=false;int rank=9;uint32_t target=0;bool red=false,pounce=false,melee=false,special=false,in_red=false;
        double contact=-1;};
    struct TState2{uint32_t id=0;double last_contact=-1e9,evade_until=-1e9,getup_until=-1e9;double punish_until[KJA_CR_SLOTS];
        bool down=false;};
    int difficulty=1;float spacing[3]={1.f,.75f,.5f};int melee_cap[3]={1,2,2};
    Claim claim[KJA_CR_SLOTS];TState2 tgt[4];int red_slot=-1;bool alpha_present=false;
    uint32_t refused[16]{};
    enum Why{OK=0,DOWNED,EVADE,PUNISH,RED_BUSY,RED_OFFSCREEN,RED_ALPHA,POUNCE_BUSY,POUNCE_OFFSCREEN,HEAVY_RED,MELEE_CAP,SPACING,SPECIAL_BUSY};
    void configure(const Global& g){difficulty=g.difficulty;for(int i=0;i<3;++i){spacing[i]=g.spacing[i];melee_cap[i]=g.melee_cap[i];}}
    TState2& t(uint32_t id){for(auto& x:tgt)if(x.id==id)return x;for(auto& x:tgt)if(!x.id){x=TState2{};x.id=id;for(auto& p:x.punish_until)p=-1e9;return x;}
        tgt[0]=TState2{};tgt[0].id=id;for(auto& p:tgt[0].punish_until)p=-1e9;return tgt[0];}
    void reset(){klor=kja_klor::Pack{};for(auto& c:claim)c=Claim{};for(auto& x:tgt)x=TState2{};red_slot=-1;}
    // Downed immunity (C6): K2 knocked the player down; no new contact until get-up + 0.6 s.
    void player_down(uint32_t id,bool down,double now){TState2& s=t(id);if(down){s.down=true;s.getup_until=1e18;}
        else if(s.down){s.down=false;s.getup_until=now;}}
    bool downed(uint32_t id,double now){TState2& s=t(id);return s.down||now<s.getup_until+DOWNED_GRACE_S;}
    void evade(uint32_t id,double now){t(id).evade_until=now+EVADE_DELAY_S;}
    int why(int slot,int rank,bool red,bool pounce,bool melee,bool special,int pack,uint32_t target,double now,double eta,
            bool on_screen,bool followup=false,bool coordinated=false){
        TState2& s=t(target);
        if(!followup&&downed(target,now))return DOWNED;
        if(now<s.evade_until)return EVADE;
        for(int i=0;i<int(KJA_CR_SLOTS);++i)if(i!=slot&&now<s.punish_until[i])return PUNISH; // C7: 0 melee and 0 gap tickets
        if(red){if(red_slot>=0&&red_slot!=slot)return RED_BUSY;if(!on_screen)return RED_OFFSCREEN;if(pack==1&&alpha_present)return RED_ALPHA;}
        if(pounce){if(!on_screen)return POUNCE_OFFSCREEN;for(int i=0;i<int(KJA_CR_SLOTS);++i)if(i!=slot&&claim[i].live&&claim[i].pounce&&claim[i].target==target)return POUNCE_BUSY;}
        if(special)for(int i=0;i<int(KJA_CR_SLOTS);++i)if(i!=slot&&claim[i].live&&claim[i].special)return SPECIAL_BUSY;
        int holders=0;
        for(int i=0;i<int(KJA_CR_SLOTS);++i){if(i==slot||!claim[i].live||claim[i].target!=target)continue;
            if(claim[i].in_red&&claim[i].rank<=rank+8)return HEAVY_RED; // any creature's red TELL..ACTIVE: 0 melee tickets for others
            if(claim[i].melee)++holders;
            if(claim[i].contact>=0&&std::fabs(claim[i].contact-eta)<spacing[difficulty])return SPACING;}
        if(melee&&holders>=((pack==3||coordinated)?1:melee_cap[difficulty]))return MELEE_CAP;
        if(eta-s.last_contact<spacing[difficulty])return SPACING;
        return OK;
    }
    void take(int slot,int rank,bool red,bool pounce,bool melee,bool special,uint32_t target,double eta){
        Claim& c=claim[slot];c=Claim{};c.live=true;c.rank=rank;c.red=red;c.pounce=pounce;c.melee=melee;c.special=special;c.target=target;c.contact=eta;c.in_red=red;
        if(red)red_slot=slot;
    }
    void red_phase_done(int slot){claim[slot].in_red=false;} // after ACTIVE: others may take melee again; red slot held to recovery end
    void contact(int slot,uint32_t target,double now){t(target).last_contact=now;claim[slot].contact=-1;}
    void punish(int slot,uint32_t target,double until){t(target).punish_until[slot]=until;}
    void release(int slot){klor.release(slot);if(red_slot==slot)red_slot=-1;claim[slot]=Claim{};}
    int melee_holders(uint32_t target)const{int n=0;for(auto& c:claim)if(c.live&&c.melee&&c.target==target)++n;return n;}
};

// ===================================================================================================== brain
struct Target{bool valid=false,weapon_firing=false;uint32_t id=0,generation=0;Collider col;float floor_z=0;bool down=false,held=false,evaded=false,
    guarding=false,on_screen=true,reachable=true,airborne=false,follow_only=false,covered=false;};
struct StrikeOut{bool valid=false;int beat=0,attack_id=-1;uint32_t token=0,sequence_id=0,clip_seq=0,phase_ms=0,phase_seq=0;V3 contact{0,0,0};
    uint8_t dc=0,kind=0;uint16_t fx_ms=0,clip_id=NO_CLIP;uint32_t flags=0;};
struct CueOut{uint16_t seq=0;uint8_t kind=0,mode=0;uint16_t index=0;int16_t fwd_cm=0;uint16_t dur_ms=0;};
enum Ev{EV_NONE=0,EV_COMMIT,EV_LOCK,EV_QUALIFY,EV_WHIFF,EV_RECOVER,EV_REST,EV_CANCEL_STATUS,EV_CANCEL_CLIP,EV_CANCEL_TARGET,
    EV_CANCEL_LIFECYCLE,EV_RESERVE_REFUSED,EV_BELLOW,EV_WALL,EV_REPOSITION,EV_DOWNED_SKIP,EV_PASS,EV_ITEM_CHANGED,EV_POISE_BREAK,EV_CREATURE_DOWN,EV_CREATURE_GETUP,EV_COUNT};
inline const char* ev_name(int e){static const char* n[]={"none","commit","lock","qualify","whiff","recover","rest","cancel_status",
    "cancel_clip","cancel_target","cancel_lifecycle","reserve_refused","bellow","wall","reposition","downed_skip","pass","item_changed","poise_break","creature_down","creature_getup"};
    return e>=0&&e<EV_COUNT?n[e]:"?";}
struct StepIn{
    float poise_scale=1.f;
    bool creature_knockdown=true, scripted_target=false;
    float dt=0;bool paused=false;kja_cr_ack ack{};bool ack_fresh=false;Target tgt;const TrackSet* tracks=nullptr;
    bool armed=true,rider=false,rancor_commit_window=true,oberon_tracking=true,playfix12v_rancor=false;
    bool klor_member=false,klor_retreat=false;float klor_angle=0;bool v105_ai=true,v105_red=true;}; // K2 grant ARMED (gates live): only then may the brain commit an attack
struct TankShotView{
    V3 from{},to{};
    uint8_t hand=0,beat=0,pulse=0;
    kja_tank02::Fire fire=kja_tank02::Fire::None;
    uint16_t attack_id=0,clip_id=0;
    uint32_t clip_seq=0,phase_ms=0;
    float yaw=0.f;
};
struct TankShotViews{
    TankShotView shot[MAX_BEAT*3]{};
    int count=0;
};
struct StepOut{
    TankShotViews tank_views;
    Loco loco=Loco::Hold;Att att=Att::Ready;int attack=-1;V3 feet{0,0,0};float yaw=0,speed=0;
    uint16_t clip_id=NO_CLIP;uint32_t clip_seq=0,clip_ms=0;bool loop=false,stop_clip=false;bool red=false,open=false;
    uint32_t reserve_seq=0;uint8_t reserve_tokens=0;bool reserve_cancel=false;
    CueOut cue[KJA_CR_CUES];StrikeOut strike[2];int nstrike=0;uint32_t special_seq=0;uint8_t special_ticks=0;
    int event=EV_NONE;
};
struct SegAt{int seg=0;float t=0;};
struct Exec{
    uint32_t souls_target=0,souls_target_generation=0;
    bool closing=false;V3 close_target{0,0,0}; // committed point, never updated after the tell starts
    double travel_move_clock=-1; // one gait budget per simulation frame, including repeated windows() calls
    V3 tank_aim{};
    uint8_t tank_pulses_sent=0;
    uint16_t tank_views_sent=0;
    int a=-1;int seg=-1;uint32_t seg_clip_seq=0;bool acked=false;float phase=0,p_prev=0,seg_start=0;uint32_t phase_seq=0;
    bool done=false;double done_clock=0;float clip_len=0;
    float D=0,aim_offset=0;float nominal[MAX_SEG+1]{};int nseg=0;Seg seg_row[MAX_SEG+1];
    SegAt lock[MAX_BEAT],w0[MAX_BEAT],w1[MAX_BEAT],red0,red1,rec_hit,rec_whiff,ta0,ta1,tick[MAX_TICK],cue[MAX_CUE];
    uint8_t locked=0,closed=0,hit=0,cue_done=0,tick_done=0,tick_hit=0;bool heading_locked=false;float lock_yaw=0;
    uint32_t token=0;uint8_t tokens=0;bool reserved=false,reserve_pending=false;uint32_t reserve_req=0;
    bool any_hit=false,whiff=false,recovering=false,whiff_pose=false;double recover_until=-1;float rec_t=0;
    float lock_dist=0,traveled=0,travel_total=0;bool travel_done=false;
    bool traveling=false;float speed=0;float charge_dist=0;int pass=0;bool arrived=false,arrive_seg=false;int wall=-1;
    double special_start=-1;uint32_t item_rev=0;SegAt cast;bool cast_done=false;
    float pe_last=0;bool red_hold=false,windup=false;int travel_seg=-1;double wall_until=-1;double commit_clock=0;
    SegAt vw0[MAX_BEAT][MAX_VOL],vw1[MAX_BEAT][MAX_VOL];
};
struct Brain{
    const Table* T=nullptr;int cr=-1,slot=-1;uint32_t id=0,generation=0,owner_epoch=0;uint16_t profile=0;
    Rng rng;uint64_t clock_us=0,acc_us=0;double clock()const{return double(clock_us)*1e-6;}
    V3 feet{0,0,0};float yaw=0,speed=0;Loco loco=Loco::Hold;Att att=Att::Ready;int difficulty=1;
    uint32_t action_target=0,action_generation=0;
    double action_until=-1;
    bool action_is_evade=false;
    float aggression=35;int phase=1;double frenzy_until=-1;uint32_t last_damage_seq=0;bool damage_init=false;int hp_bucket=100;
    double red_t[16]{};int nred=0;bool last_was_red=false;double last_red_t=-1e9;
    int last_attack=-1,prev_attack=-1,plan=-1;double cooldown_until[64]{};double next_decide=0;int sequences=0;
    double rest_until=-1;double punish_protect_until=-1;double open_until=-1;double stagger_until=-1;double bellow_until=-1;
    bool first_sight_done=false;int roars_pending=0;double engaged_at=-1;
    bool oberon_tracking=true;
    bool rancor_commit_window=true;
    bool commit_window(const Attack& a)const{return rancor_commit_window&&T->g.rancor01&&(C().profile==KJA_CR_P_RANCOR||kja_og::extended(C().profile))&&a.commit_min>=0&&a.commit_max>=0;}
    int chain_count=0;bool chain_wait=false,status_pose=false;
    double rider_since=-1,rider_due=-1;uint32_t rider_damage=0,shake_seq=0,shake_clip_seq=0;
    bool shaking=false,shake_sent=false;
    float dwell[16]{};double dwell_t=0;int dwell_i=0;double hug_since=-1,close_since=-1;
    double unreach_since=-1;bool unreach_bellowed=false;int last_d=-1;double windup_until=-1;
    bool perched=false,descended=false;
    uint32_t clip_seq=0,reserve_seq=0,special_seq=0;uint16_t cue_seq=0;uint16_t cur_clip=NO_CLIP;uint32_t cur_ms=0;bool cur_loop=false;
    double clip_req_at=0;
    // CRCUE01: fixed FIFO; two protocol slots are retransmitted until the native consumer acknowledges them.
    // One attack has <= MAX_CUE rows, plus one offscreen warning and <= two older in-flight cues.
    static constexpr int CUE_PENDING_CAP=MAX_CUE+int(KJA_CR_CUES)+1;
    bool res_cancel=false;uint8_t res_tokens=0;CueOut cues[CUE_PENDING_CAP];uint8_t cue_count=0;
    uint8_t special_ticks=0;bool stop_req=false;
    bool red_flag=false,open_flag=false;uint32_t item_rev=0;bool item_seen=false;
    float lane_free=1e9f,want_yaw=0,want_speed=0;V3 move_dir{0,0,0};bool pivoting=false,confused=false,offscreen_waited=false;
    int pending=-1;uint32_t pending_seq=0;double pending_since=0;float last_dv=-1.f;double reposition_until=-1;
    uint32_t pending_target=0,pending_target_generation=0;
    // PT1CREATURE01: generation-scoped follow hysteresis and leader travel direction.
    uint32_t follow_id=0,follow_gen=0;V3 follow_at{0,0,0},follow_dir{1,0,0};bool follow_moving=false;
    double pain_after=-1;
    enum class Reaction { None, Stagger, Down, GetUp };
    Reaction reaction=Reaction::None;
    uint32_t reaction_seq=0;
    double reaction_until=0, poise_until=0;
    float poise_paid=0;
    void play_reaction(Reaction next, const char* clip, double timeout);
    bool tick_reaction(const StepIn& in);
    V3 klor_peer[KJA_CR_SLOTS]{};
    Exec x;int last_event=EV_NONE;uint32_t counters[EV_COUNT]{};
    const Creature& C()const{return T->cr[size_t(cr)];}
    void init(const Table* t,int creature,int slot_,uint32_t id_,uint32_t gen,uint32_t epoch,V3 f,float y,int diff,uint32_t seed,uint32_t slot_kind=0){
        *this=Brain{};T=t;cr=creature;slot=slot_;id=id_;generation=gen;owner_epoch=epoch;feet=f;yaw=y;difficulty=diff;
        profile=C().profile;rng.seed(seed?seed:seed_for(profile,id_,gen));aggression=C().aggr_start;
        perched=slot_kind==1&&false; // director spawn rule: creatures never perch (grants from platform slots are refused upstream)
        for(auto& c:cooldown_until)c=-1;
    }
    // Lifecycle (S3/S4/S5, plan 1.3.11): brain state is never saved; load/area/owner change = a fresh READY brain.
    void reset_ready(){const Table* t=T;int c=cr,s=slot;uint32_t i=id,g=generation,e=owner_epoch;V3 f=feet;float y=yaw;int d=difficulty;
        const uint32_t cs=clip_seq,rs=reserve_seq,ss=special_seq;const uint16_t q=cue_seq;init(t,c,s,i,g,e,f,y,d,rng.s);clip_seq=cs;reserve_seq=rs;special_seq=ss;cue_seq=q;}
    void emit(int ev){last_event=ev;if(ev>0&&ev<EV_COUNT)++counters[ev];}
    void request_clip(const char* name,uint32_t ms,bool loop){
        const int id_=C().clip_index(name);if(id_<0)return;
        if(uint16_t(id_)==cur_clip&&loop&&cur_loop&&ms==cur_ms)return;
        cur_clip=uint16_t(id_);cur_ms=ms;cur_loop=loop;++clip_seq;stop_req=false;clip_req_at=clock();
    }
    bool push_cue(uint8_t kind,uint16_t index,int16_t fwd_cm,uint16_t dur,uint8_t mode=0){
        if(cue_count>=CUE_PENDING_CAP)return false; // backpressure; never overwrite an unacknowledged effect
        CueOut q;q.seq=++cue_seq;if(!q.seq)q.seq=++cue_seq;
        q.kind=kind;q.index=index;q.fwd_cm=fwd_cm;q.dur_ms=dur;q.mode=mode;cues[cue_count++]=q;return true;
    }
    void acknowledge_cues(uint16_t done){
        // Only the published prefix may be acknowledged. Exact equality also handles 65535 -> 1,
        // and rejects stale/ahead ACKs without clearing effects that K2 has never seen.
        for(int i=0;i<std::min<int>(cue_count,KJA_CR_CUES);++i)if(done&&cues[i].seq==done){
            const int n=i+1;for(int j=n;j<cue_count;++j)cues[j-n]=cues[j];
            cue_count=uint8_t(cue_count-n);return;
        }
    }
    void reserve(uint8_t n){++reserve_seq;res_tokens=n;res_cancel=false;x.reserve_req=reserve_seq;x.reserve_pending=true;}
    void refund(){if(x.reserved||x.reserve_pending){res_cancel=true;x.reserved=false;x.reserve_pending=false;}}
    float rest_mult()const{return T->g.rest_mult[difficulty];}
    // ---- time conversion at commit (D applied): attack-time value -> (segment, clip time)
    SegAt conv(const TV& v)const{
        const float t=v.at(x.D);int k=0;for(int i=0;i<x.nseg;++i)if(t>=x.nominal[i]-1e-6f)k=i;
        return SegAt{k,t-x.nominal[k]};
    }
    bool reached(const SegAt& s)const{
        if(x.seg>s.seg)return true;if(x.seg<s.seg||!x.acked)return false;return phase_eff()>=s.t-1e-6f;
    }
    float phase_eff()const{return x.done?x.clip_len+float(clock()-x.done_clock):x.phase;}
    float att_time()const{return x.seg_start+phase_eff();}
    bool seg_loop()const{return x.seg>=0&&x.seg<x.nseg&&x.seg_row[x.seg].loop;}
    // ---- the step ----------------------------------------------------------------------------------------------
    StepOut step(const StepIn& in,Services& svc,Coordinator& co);
    int select(const StepIn& in,Coordinator& co,float dist,float brg);
    bool valid_attack(int a,const StepIn& in,Coordinator& co,float dist,float brg,bool check_coord,bool paid_combo=false);
    void commit(int a,const StepIn& in,Coordinator& co);
    void exec(const StepIn& in,Services& svc,Coordinator& co,StepOut& o);
    void finish(Coordinator& co,bool whiff);
    void cancel(Coordinator& co,int ev,bool stagger=false);
    void locomotion(const StepIn& in,Services& svc,float dist,float brg,float dt);
    bool contact(int b,const StepIn& in,Services& svc,Coordinator& co,StepOut& o,float t0,float t1,V3 from,V3 to);
    void idle(const StepIn& in,Services& svc,Coordinator& co,float dist,float brg,float dt);
    void substep(const StepIn& in,float dist,float brg);
    void windows(const StepIn& in,Services& svc,Coordinator& co,StepOut& o,float pe0,float pe1);
    void exec_charge(const StepIn& in,Services& svc,Coordinator& co,StepOut& o,float dt);
    void start_bellow();
    void klor_locomotion(const StepIn& in,Services& svc,Coordinator& co,float dt);
    void wall_outcome(Coordinator& co,const StepIn& in);
    void fill(StepOut& o)const;
    int phase_of(int hp)const{return hp>=C().phase_hp[0]?1:hp>=C().phase_hp[1]?2:3;} // P2 below 66 %, P3 below 33 % (FINAL_SPECS 2.4)
    bool in_punish()const{return clock()<punish_protect_until;}
    float dwell_total()const{float s=0;for(float d:dwell)s+=d;return s;}
};

#include "kja_creatureai_CREATUREAI01_v001.h"
#include "kja_creatureai_CREATUREAI02_v001.h"

inline void Brain::cancel(Coordinator& co,int ev,bool stagger){
    if(x.a>=0){refund();co.release(slot);stop_req=true;}
    x=Exec{};chain_wait=false;chain_count=0;cue_count=0;red_flag=false;open_flag=false;att=stagger?Att::Stagger:Att::Ready;
    // Anti-starvation (boss-encounter-quality skill): a cancel never extends cooldowns or the decision clock.
    emit(ev);
}
inline void Brain::finish(Coordinator& co,bool whiff){
    const Attack& A=T->at[size_t(x.a)];
    refund();co.release(slot);
    if(A.red){last_was_red=true;last_red_t=clock();red_t[nred%16]=clock();++nred;aggression=clampf(aggression-C().aggr_red_done,0,100);}
    else last_was_red=false;
    cooldown_until[x.a&63]=clock()+A.cooldown*T->g.cooldown_mult[difficulty];
    float lo=C().rest[phase-1][0],hi=C().rest[phase-1][1];
    float rest=rng.range(lo,hi)*rest_mult();
    ++sequences;if(C().breather_every>0&&sequences%C().breather_every==0)rest=std::max(rest,rng.range(C().breather[0],C().breather[1]));
    if(frenzy_until>clock()){rest=hi*rest_mult();frenzy_until=-1;aggression=45;} // FRENZY ends in a maximum REST
    ++chain_count;
    chain_wait=T->g.rancor01&&chain_count<C().chain_max;
    if(chain_wait){rest=C().chain_gap;att=Att::Chain;}else{chain_count=0;att=Att::Rest;}
    rest_until=clock()+rest;x=Exec{};red_flag=false;open_flag=clock()<open_until;
    (void)whiff;emit(EV_REST);
}
inline bool Brain::valid_attack(int a,const StepIn& in,Coordinator& co,float dist,float brg,bool check_coord,bool paid_combo){
    const Attack& A=T->at[size_t(a)];const double now=clock();
    if(cue_count>KJA_CR_CUES)return false; // reserve space for the complete next attack before committing
    if(!A.enabled||A.stage!=1)return false;
    if(hp_bucket>=A.hp_below||difficulty<A.min_difficulty)return false;                     // v2 rows ship disabled until their authored clips exist
    const bool bounded=commit_window(A);
    // RANCORSCOOP own-model sweep: do not commit the closing gamble beyond
    // the already required hit range. All contact, phase and turn gates remain.
    if(in.playfix12v_rancor&&bounded&&C().profile==KJA_CR_P_RANCOR&&
       (A.id=="low_scoop"||A.id=="wide_scoop")&&dist>A.commit_hit_max)return false;
    if(dist<(bounded?A.commit_min:A.rmin)||dist>(bounded?A.commit_max:A.rmax))return false;
    const auto fire=A.tank_fire();
    if(fire!=kja_tank02::Fire::None){
        if(in.rider||(fire==kja_tank02::Fire::Burst&&in.tgt.covered))return false;
        if(!in.tgt.covered&&kja_tank02::bomb(fire)&&dist<(fire==kja_tank02::Fire::Lob?
            kja_tank02::CoverRangeMetres:kja_tank02::SalvoRangeMetres))return false;
    }
    if(in.v105_ai&&(creatureai01::applies(C().profile)||kja_cr_profile_stock(C().profile))&&!creatureai01::front_attack(brg))return false;
    const float bd=brg/DEG;if(bd<A.arc_lo||bd>A.arc_hi)return false;
    // The low hand crosses a close victim only after we face it. Turn at the existing
    // turn_dps during TELL; never snap or extend tracking beyond the lock.
    if(bounded&&(A.id=="low_scoop"||A.id=="wide_scoop")&&
       std::fabs(bd)>C().turn_dps*std::max(0.f,A.beat[0].lock.base))return false;
    if(in.tgt.col.feet.z-feet.z>A.hmax)return false;
    if(!(A.phase_mask&(1u<<(phase-1))))return false;
    if(aggression<A.aggr_min)return false;
    if(now<cooldown_until[a&63])return false;
    switch(A.tstate){case TState::Airborne:if(in.tgt.col.above_floor<.3f)return false;break;
        case TState::Grounded:if(in.tgt.col.above_floor>GROUNDED_M)return false;break;
        case TState::Down:if(!in.tgt.down)return false;break;default:break;}
    if(A.red){
        if(!in.v105_red)return false;
        if(last_was_red)return false;                                 // no two reds in a row
        if(now-last_red_t<C().red_gap[phase-1])return false;
        int n60=0;for(int i=0;i<std::min(nred,16);++i)if(now-red_t[i]<60.0)++n60;if(n60>=C().red_per_60)return false;
        if(aggression<30)return false;                                // WARY: singles only
        if(A.trig){const bool t1=dwell_total()>=A.trig_dwell,t2=aggression>=A.trig_aggr;if(!(t1||t2))return false;
            if(engaged_at<0||now-engaged_at<A.trig_after)return false;}
    }
    if(A.combo()&&!paid_combo&&in.ack.tempo_milli<uint16_t(A.tempo_cost*1000))return false; // P3: a granted combo already paid
    if(A.kind==Kind::Charge){if(lane_free<std::min(dist,A.max_dist)-.5f)return false;if(dist<A.min_range)return false;}
    if(check_coord){
        if(in.klor_member&&!co.klor.can(slot))return false;
        const float eta=float(now)+A.beat[0].a0.at(0);
        const int w=co.why(slot,C().heavy_rank,A.red,A.ticket==Tk::Pounce,true,A.ticket==Tk::Special,C().pack,in.tgt.id,now,eta,in.tgt.on_screen,A.grab_followup,C().coordinated);
        if(w!=Coordinator::OK){++co.refused[w&15];return false;}
    }
    return true;
}
// Utility over the valid rows (FINAL_SPECS 2.4): weight x range fit x arc fit x repeat penalty (-35 % last, -15 % the one
// before) x mood (RAGING reds x1.5) + 0.15 for the current plan. FRENZY forces the strongest VALID row (P7: a red is
// valid only when no-two-reds and the encounter red slot allow it).
inline int Brain::select(const StepIn& in,Coordinator& co,float dist,float brg){
    const Creature& c=C();int best=-1,strongest=-1,sv=-1;float bs=-1;const bool frenzy=frenzy_until>clock();
    // JKA Rancor_Swing(tryGrab) takes a qualifying free victim without a second
    // coin toss. Prefer its measured counterpart only when already close/facing.
    // Preserve FRENZY, cooldown, phase, target, coordinator and token admission.
    if(in.playfix12v_rancor&&!frenzy&&c.profile==KJA_CR_P_RANCOR&&
       dist>=5.5f&&dist<=7.5f&&std::fabs(brg)<=20.f*DEG){
        for(const char* name:{"low_scoop","wide_scoop"})for(int a:c.attacks)
            if(T->at[size_t(a)].id==name&&commit_window(T->at[size_t(a)])&&valid_attack(a,in,co,dist,brg,true))return a;
    }
    for(int a:c.attacks){
        if(!valid_attack(a,in,co,dist,brg,true))continue;
        const Attack& A=T->at[size_t(a)];
        if(frenzy){if(A.strength>sv){sv=A.strength;strongest=a;}continue;}
        const float rmin=commit_window(A)?A.commit_min:A.rmin;
        const float rmax=std::min(commit_window(A)?A.commit_max:A.rmax,rmin+20.f),mid=(rmin+rmax)*.5f,half=std::max(.5f,(rmax-rmin)*.5f);
        const float rf=1.f-.5f*clampf(std::fabs(dist-mid)/half,0,1);
        const float amid=(A.arc_lo+A.arc_hi)*.5f,ahalf=std::max(5.f,(A.arc_hi-A.arc_lo)*.5f);
        const float af=1.f-.5f*clampf(std::fabs(brg/DEG-amid)/ahalf,0,1);
        const float rep=a==last_attack?.65f:a==prev_attack?.85f:1.f;
        const float mood=(A.red&&aggression>=60)?1.5f:1.f;
        const float cover= in.tgt.covered&&kja_tank02::bomb(A.tank_fire())?2.4f:1.f;
        const float reaction=clock()<action_until&&in.tgt.id==action_target&&
            in.tgt.generation==action_generation?(action_is_evade?A.choice_after_evade:A.choice_after_attack):1.f;
        const float s=A.weight*rf*af*rep*mood*cover*reaction+(a==plan?.15f:0.f)+rng.unit()*1e-3f; // seeded jitter: deterministic tie break
        if(s>bs){bs=s;best=a;}
    }
    return frenzy?strongest:best;
}
inline void Brain::commit(int a,const StepIn& in,Coordinator& co){
    const Attack& A=T->at[size_t(a)];const double now=clock();x=Exec{};x.a=a;x.commit_clock=now;
    if(in.klor_member)co.klor.take(slot);
    x.souls_target=in.tgt.id;x.souls_target_generation=in.tgt.generation;
    // A side/rear attack keeps its admitted bearing throughout the pre-lock tell.
    // Front attacks still aim at the target; after lock every attack retains its heading.
    if(T->g.souls04&&(A.arc_lo>0||A.arc_hi<0)&&in.tgt.valid)x.aim_offset=bearing(feet,yaw,in.tgt.col.feet);
    const int g=phase>1?1:0;
    if(A.nd[g]>0){ // D variant; d_norepeat: the same D never twice in a row (P16 zakkeg pounce)
        float tot=0;for(int i=0;i<A.nd[g];++i)if(!(A.d_norepeat&&A.nd[g]>1&&A.d_val[g][i]==last_dv))tot+=A.d_w[g][i];
        float r=rng.unit()*tot;int pick=-1;
        for(int i=0;i<A.nd[g];++i){if(A.d_norepeat&&A.nd[g]>1&&A.d_val[g][i]==last_dv)continue;pick=i;if(r<A.d_w[g][i])break;r-=A.d_w[g][i];}
        if(pick<0)pick=0;x.D=A.d_val[g][pick];last_dv=x.D;}
    x.nseg=A.nseg;float t=0;
    for(int i=0;i<A.nseg;++i){x.seg_row[i]=A.seg[i];x.nominal[i]=t;t+=A.seg[i].has_cut?A.seg[i].cut.at(x.D):1000.f;
        if(A.seg[i].loop&&x.travel_seg<0)x.travel_seg=i;}
    x.nominal[A.nseg]=t;
    for(int b=0;b<A.nbeat;++b){x.lock[b]=conv(A.beat[b].lock);x.w0[b]=conv(A.beat[b].a0);x.w1[b]=conv(A.beat[b].a1);
        if(x.w1[b].seg!=x.w0[b].seg)x.w1[b]=SegAt{x.w0[b].seg,1e6f};
        for(int v=0;v<A.beat[b].nvol;++v){const Volume& V=A.beat[b].vol[v];
            if(V.sub){x.vw0[b][v]=conv(V.s0);x.vw1[b][v]=conv(V.s1);if(x.vw1[b][v].seg!=x.vw0[b][v].seg)x.vw1[b][v]=SegAt{x.vw0[b][v].seg,1e6f};}
            else{x.vw0[b][v]=x.w0[b];x.vw1[b][v]=x.w1[b];}}}
    if(A.red){x.red0=conv(A.red_on);x.red1=conv(A.red_off);}
    x.rec_hit=conv(A.rec_hit);x.rec_whiff=conv(A.rec_whiff);
    if(A.travel){x.ta0=conv(A.ta0);x.ta1=conv(A.ta1);}
    for(int i=0;i<A.ncue;++i)x.cue[i]=conv(A.cue[i].t);
    for(int i=0;i<A.nticks;++i)x.tick[i]=conv(A.tick[i]);
    if(A.has_cast)x.cast=conv(A.cast_at);
    x.item_rev=item_rev;x.lock_dist=in.tgt.valid?len2d(in.tgt.col.feet-feet):0.f;
    if(C().tank())speed=want_speed=0;
    if(commit_window(A)){
        speed=want_speed=0;loco=Loco::Hold; // do not retain the previous CIRCLE label or velocity
        const bool scoop=A.id=="low_scoop"||A.id=="wide_scoop"||(kja_og::extended(C().profile)&&A.id=="scoop");
        if(scoop&&A.commit_stop>=0&&A.nseg>1&&A.seg[0].has_cut&&!A.seg[0].loop&&
           (!std::strncmp(A.seg[1].clip,"kjr_grab_",9)||kja_og::extended(C().profile))&&!C().loco_clip[1].empty()&&
           len2d(in.tgt.col.feet-feet)>A.commit_stop+.01f){
            x.closing=true;x.close_target=in.tgt.col.feet;
            std::strncpy(x.seg_row[0].clip,C().loco_clip[1].c_str(),sizeof(x.seg_row[0].clip)-1);
            x.seg_row[0].ms=0; // real native walk, cut at the existing tell duration
        }
    }
    x.seg=0;request_clip(x.seg_row[0].clip,x.seg_row[0].ms,x.seg_row[0].loop);x.seg_clip_seq=clip_seq;
    const float eta=float(now)+A.beat[0].a0.at(x.D);
    co.take(slot,C().heavy_rank,A.red,A.ticket==Tk::Pounce,A.ticket!=Tk::Special,A.ticket==Tk::Special,in.tgt.id,eta);
    if(A.kind==Kind::Cone){x.special_start=now;if(!A.has_cast){++special_seq;special_ticks=0;x.cast_done=true;}} // one native add_cast per spray
    if(engaged_at<0)engaged_at=now;
    att=Att::Tell;plan=-1;prev_attack=last_attack;last_attack=a;offscreen_waited=false;emit(EV_COMMIT);
}
inline bool Brain::contact(int b,const StepIn& in,Services& svc,Coordinator& co,StepOut& o,float t0,float t1,V3 from,V3 to){
    (void)co;const Attack& A=T->at[size_t(x.a)];const Beat& B=A.beat[b];
    // SOULS01: actual roll/dodge or airborne physics defeats a RED window; no block/parry input.
    // This is sampled throughout ACTIVE. Landing back inside the volume before it closes can still be hit.
    if(T->g.souls01&&A.red&&(in.tgt.evaded||in.tgt.airborne))return false;
    if(T->g.souls01&&svc.los){
        V3 origin=feet;origin.z+=std::min(C().hull_h*.6f,3.f);
        V3 target=in.tgt.col.feet;target.z+=in.tgt.col.height*.5f;++svc.trace_calls;
        if(!svc.los(svc.ctx,origin,target))return false; // a ring/limb origin beyond a wall cannot create a hit through it
    }
    ContactCtx cx;cx.feet=feet;cx.yaw=x.heading_locked?x.lock_yaw:yaw;cx.floor_z=feet.z;cx.chest=std::min(C().hull_h*.6f,3.f);
    cx.track=in.tracks?in.tracks->find(x.seg_row[x.seg].clip):nullptr;cx.clip_t0=t0;cx.clip_t1=t1;
    const float w0=x.w0[b].t,w1=x.w1[b].t,span=std::max(1e-4f,w1-w0);
    cx.frac0=clampf((t0-w0)/span,0,1);cx.frac1=clampf((t1-w0)/span,0,1);cx.travel_from=from;cx.travel_to=to;
    V3 pt{0,0,0};bool hit=false;int vh=0;
    for(int v=0;v<B.nvol&&!hit;++v){ContactCtx c2=cx;
        if(B.vol[v].sub&&A.kind!=Kind::Charge){ // a volume's own sub-window inside the beat window (e.g. the crush tremor at 1.31 s)
            if(x.vw0[b][v].seg!=x.seg)continue;const float a=std::max(t0,x.vw0[b][v].t),z=std::min(t1,x.vw1[b][v].t);if(z<a)continue;
            const float sw=std::max(1e-4f,x.vw1[b][v].t-x.vw0[b][v].t);c2.clip_t0=a;c2.clip_t1=z;
            c2.frac0=clampf((a-x.vw0[b][v].t)/sw,0,1);c2.frac1=clampf((z-x.vw0[b][v].t)/sw,0,1);
            if(B.vol[v].shape==Shape::Line){c2.frac0=a-x.vw0[b][v].t;c2.frac1=z-x.vw0[b][v].t;}}
        else if(B.vol[v].shape==Shape::Line){c2.frac0=t0-w0;c2.frac1=t1-w0;}
        hit=hit_volume(B.vol[v],c2,in.tgt.col,svc,&pt);if(hit)vh=v;}
    if(!hit||o.nstrike>=2)return false;
    StrikeOut& s=o.strike[o.nstrike++];s=StrikeOut{};s.valid=true;s.beat=b;s.attack_id=x.a;
    const bool combo=A.combo();s.token=(combo||x.reserved)?x.token:0u;s.sequence_id=combo?x.token:0u;
    s.clip_seq=x.seg_clip_seq;s.phase_ms=uint32_t(std::max(0.f,phase_eff())*1000.f+.5f);s.phase_seq=x.phase_seq;s.contact=pt;
    s.dc=B.vdc[vh];s.kind=B.vkind[vh];s.fx_ms=B.vfx[vh];s.clip_id=cur_clip; // BOMA-H7: the volume that qualified
    if(B.vgr[vh]&&in.tgt.col.above_floor>GROUNDED_M){s.dc=0;s.kind=uint8_t(KJA_CR_EK_DAMAGE);} // BOMA-H7: grounded-only rider
    s.flags=(A.area?uint32_t(KJA_CR_SF_AREA_PRIMARY):0u)|(A.grab_followup?uint32_t(KJA_CR_SF_GRAB_FOLLOWUP):0u);
    if(!combo)x.reserved=false; // K2 consumes the single's reservation with this strike
    emit(EV_QUALIFY);return true;
}
inline void Brain::windows(const StepIn& in,Services& svc,Coordinator& co,StepOut& o,float pe0,float pe1){
    const Attack& A=T->at[size_t(x.a)];const double now=clock();if(!x.acked)return;
    for(int b=0;b<A.nbeat;++b)if(!(x.locked&(1u<<b))&&reached(x.lock[b])){
        x.locked|=uint8_t(1u<<b);if(!x.heading_locked){x.heading_locked=true;x.lock_yaw=yaw;}
        if(in.tgt.valid){
            x.lock_dist=len2d(in.tgt.col.feet-feet);
            if(b==0&&A.tank_fire()!=kja_tank02::Fire::None){
                x.tank_aim=in.tgt.col.feet;
                x.tank_aim.z=kja_tank02::bomb(A.tank_fire())?in.tgt.floor_z:
                    in.tgt.col.feet.z+in.tgt.col.height*.52f;
            }
        }
        if(b==0&&!A.combo()&&A.route==Route::Claw&&!x.reserved&&!x.reserve_pending)reserve(1); // a single reserves at lock (C8)
        emit(EV_LOCK);}
    for(int i=0;i<A.ncue;++i)if(!(x.cue_done&(1u<<i))&&reached(x.cue[i])){
        const CueRow& q=A.cue[i];if(!push_cue(q.kind,q.index,q.fwd_cm,q.dur_ms,q.mode))break;
        x.cue_done|=uint8_t(1u<<i);
    }
    const auto fire=A.tank_fire();
    if(fire!=kja_tank02::Fire::None){
        const bool burst=fire==kja_tank02::Fire::Burst;
        if(in.ack_fresh&&!in.paused)for(int b=0;b<A.nbeat;++b){
            const uint8_t bit=uint8_t(1u<<b);
            if(x.closed&bit||pe1+1e-6f<x.w0[b].t)continue;
            for(int pulse=0;pulse<(burst?2:1);++pulse){
                const uint8_t mask=uint8_t(1u<<(b*2+pulse));
                const float start=x.w0[b].t+float(pulse)*.04f;
                if(x.tank_pulses_sent&mask||pe1+1e-6f<start)continue;
                x.tank_pulses_sent|=mask; // a hitch spends past pulses instead of replaying them
                if(!(x.locked&bit)||in.ack.clip_seq!=x.seg_clip_seq||in.ack.clip_state!=KJA_CR_CS_PLAYING||
                   pe1>x.w1[b].t+1e-6f||(burst&&pe1-start>=.04f)||
                   !in.tgt.valid||co.downed(in.tgt.id,now))continue;
                const V3 offset=rightv(x.lock_yaw)*(fire==kja_tank02::Fire::Salvo&&b==1?
                    kja_tank02::BombFollowupOffsetMetres:0.f);
                auto& view=o.tank_views.shot[o.tank_views.count++];
                view={feet,x.tank_aim+offset,uint8_t(burst&&b==1),uint8_t(b),uint8_t(pulse),
                      fire,uint16_t(x.a),cur_clip,x.seg_clip_seq,uint32_t(pe1*1000.f+.5f),x.lock_yaw};
                emit(EV_QUALIFY);
            }
            if(pe1>=x.w1[b].t)x.closed|=bit;
        }
        const uint8_t all=uint8_t((1u<<A.nbeat)-1);
        att=(x.closed&all)==all?Att::Recover:x.closed?Att::Chain:
            x.heading_locked?Att::Lock:Att::Tell;
        return; // projectile attacks never qualify overlap volumes or synthesize hitscan visuals
    }
    if(C().tank()&&x.heading_locked&&in.ack_fresh&&
       in.ack.clip_seq==x.seg_clip_seq&&in.ack.clip_state==KJA_CR_CS_PLAYING){
        const int shots_per_beat=A.id=="suppression_sweep"?3:1;
        for(int b=0;b<A.nbeat;++b)if(x.w0[b].seg==x.seg&&x.locked&(1u<<b)){
            const auto& volume=A.beat[b].vol[0];
            for(int p=0;p<shots_per_beat;++p){
                const float fraction=shots_per_beat==1?0.f:float(p)*.5f;
                const float time=x.w0[b].t+(x.w1[b].t-x.w0[b].t)*fraction;
                const uint16_t bit=uint16_t(1u<<(b*3+p));
                if(pe1+1e-6f<time||x.tank_views_sent&bit)continue;
                x.tank_views_sent|=bit;
                // Respect an animation hitch without replaying old muzzle/audio events in a burst.
                if(pe1-time>.10f||o.tank_views.count>=MAX_BEAT*3)continue;
                const uint8_t hand=uint8_t((b+p)&1);
                const V3 muzzle=to_world(feet,x.lock_yaw,hand?V3{-.359f,1.821f,2.127f}:V3{.249f,1.837f,2.124f});
                const float sweeps=shots_per_beat==1?0.f:(-26.f+52.f*fraction)*DEG;
                const float length=std::max(.5f,(volume.shape==Shape::Box?volume.y1:volume.reach_hi)-1.5f);
                V3 endpoint=muzzle+fwd(x.lock_yaw+sweeps)*length;
                endpoint.z=in.tgt.valid?std::max(feet.z+.15f,in.tgt.col.feet.z+in.tgt.col.height*.5f):feet.z+.9f;
                o.tank_views.shot[o.tank_views.count++]={muzzle,endpoint,hand};
            }
        }
    }
    red_flag=A.red&&(x.red_hold||(reached(x.red0)&&!reached(x.red1)));
    if(A.travel&&!x.travel_done&&reached(x.ta0)){
        if(x.travel_total<=0)x.travel_total=clampf(x.lock_dist-A.travel_off,A.travel_min,A.travel_max);
        float f=1.f;if(x.seg==x.ta0.seg&&x.ta1.seg==x.ta0.seg&&x.ta1.t>x.ta0.t)f=clampf((phase_eff()-x.ta0.t)/(x.ta1.t-x.ta0.t),0,1);
        float delta=f*x.travel_total-x.traveled;
        if(commit_window(A)){
            const float elapsed=x.travel_move_clock<0?in.dt:float(std::max(0.,clock()-x.travel_move_clock));
            const float seconds=in.ack_fresh?std::min(clampf(in.dt,0,MAX_FRAME_S),elapsed):0.f;
            delta=std::min(delta,std::min(C().run,C().run_native)*seconds);
            x.travel_move_clock=clock(); // no accumulated catch-up displacement after a stale phase
        }
        if(delta>1e-4f){const MoveResult m=travel(svc,feet,feet+fwd(x.lock_yaw)*delta,C().hull_r);x.traveled+=len2d(m.end-feet);feet=m.end;if(m.blocked)x.travel_done=true;}
        if(f>=1.f)x.travel_done=true;}
    if(A.kind==Kind::Cone&&!x.cast_done&&reached(x.cast)){x.cast_done=true;++special_seq;special_ticks=0;} // K2 queues add_cast now
    for(int i=0;i<A.nticks;++i)if(x.cast_done&&!(x.tick_done&(1u<<i))&&reached(x.tick[i])){
        x.tick_done|=uint8_t(1u<<i);
        ContactCtx cx;cx.feet=feet;cx.yaw=x.heading_locked?x.lock_yaw:yaw;cx.floor_z=feet.z;cx.chest=C().h_tell;
        cx.track=in.tracks?in.tracks->find(x.seg_row[x.seg].clip):nullptr;cx.clip_t1=phase_eff();
        bool hit=false;V3 pt{0,0,0};
        if(in.tgt.valid&&!co.downed(in.tgt.id,now))for(int v=0;v<A.beat[0].nvol&&!hit;++v)
            if(A.beat[0].vol[v].shape==Shape::Cone)hit=hit_volume(A.beat[0].vol[v],cx,in.tgt.col,svc,&pt);
        if(hit){x.tick_hit|=uint8_t(1u<<i);special_ticks=x.tick_hit;x.any_hit=true;emit(EV_QUALIFY);}
        else if(x.tick_hit){for(int j=i+1;j<A.nticks;++j)x.tick_done|=uint8_t(1u<<j);} // left the cone: later ticks void
    }
    for(int b=0;b<A.nbeat;++b){
        const uint8_t bit=uint8_t(1u<<b);if(x.closed&bit)continue;
        if(A.kind==Kind::Cone){if(x.seg>x.w1[b].seg||(x.seg==x.w1[b].seg&&pe1>=x.w1[b].t))x.closed|=bit;continue;}
        if(A.kind==Kind::Charge&&(x.w0[b].seg==x.travel_seg||(b>0&&!x.arrive_seg)))continue; // plow: exec_charge; arrival: appended
        if(x.seg>x.w0[b].seg){x.closed|=bit;if(!(x.hit&bit)){emit(EV_WHIFF);if(!A.combo())refund();}continue;}
        if(x.seg<x.w0[b].seg)continue;
        const float lo=std::max(pe0,x.w0[b].t),hi=std::min(pe1,x.w1[b].t);
        if(pe1>=x.w0[b].t&&hi>=lo&&in.tgt.valid){
            if(co.downed(in.tgt.id,now)&&!A.grab_followup)emit(EV_DOWNED_SKIP);
            else if(contact(b,in,svc,co,o,lo,hi,feet,feet)){x.hit|=bit;x.closed|=bit;x.any_hit=true;co.contact(slot,in.tgt.id,now);}
        }
        if(pe1>=x.w1[b].t&&!(x.closed&bit)){x.closed|=bit;emit(EV_WHIFF);if(!A.combo())refund();}
    }
    const uint8_t all=uint8_t((1u<<A.nbeat)-1);
    if(A.red&&(x.closed&all)==all)co.red_phase_done(slot);
    if((x.closed&all)==all)att=Att::Recover;else if(x.closed)att=Att::Chain;
    else if(x.locked&&x.seg==x.w0[0].seg&&pe1>=x.w0[0].t)att=Att::Active;else if(x.locked)att=Att::Lock;else att=Att::Tell;
}
inline void Brain::wall_outcome(Coordinator& co,const StepIn& in){
    const Creature& c=C();const Attack& A=T->at[size_t(x.a)];const double now=clock();
    x.traveling=false;x.speed=0;x.closed=uint8_t((1u<<A.nbeat)-1);emit(EV_WALL);float window=A.rec_whiff.base;bool open=false;
    switch(c.wall){
    case Wall::Glance:yaw=wrap(yaw+20.f*DEG);window=c.wall_window;open=true;break;   // zakkeg plate glance: never a stun
    case Wall::Daze:window=c.daze_s;open=true;break;                                // borhek: the 3.2 s daze (Borhek only)
    case Wall::Stagger:window=c.stagger_s;open=false;break;                          // rancor: 1.6 s cspasm, no OPEN
    default:break;}
    if(A.whiff_clip.empty()&&!c.loco_clip[4].empty()&&c.wall!=Wall::Skid&&c.wall!=Wall::Stampede)request_clip(c.loco_clip[4].c_str(),0,false);
    x.wall=int(c.wall);x.wall_until=now+window;
    if(in.tgt.valid)co.punish(slot,in.tgt.id,x.wall_until);
    punish_protect_until=x.wall_until+PUNISH_TAIL_S;if(open)open_until=x.wall_until;
}
inline void Brain::exec_charge(const StepIn& in,Services& svc,Coordinator& co,StepOut& o,float dt){
    const Attack& A=T->at[size_t(x.a)];const Creature& c=C();const double now=clock();
    if(x.wall>=0||x.arrive_seg||x.recovering)return;
    if(x.seg!=x.travel_seg||!x.acked)return;
    loco=Loco::ChargeTravel;x.traveling=true;
    float remaining=dt,go=0;
    while(remaining>1e-7f){const float h=std::min(remaining,float(SUBSTEP_US)*1e-6f);remaining-=h;
        const float vmax=A.charge_speed>0?A.charge_speed:c.charge;
        x.speed=std::min(vmax,x.speed+vmax/std::max(.05f,A.accel_s)*h);go+=x.speed*h;}
    speed=x.speed;x.lock_yaw=yaw; // after the lock the charge steers at <= steer_dps (sub-step turn rate)
    bool wall=false;
    if(svc.lane){++svc.trace_calls;const float free=svc.lane(svc.ctx,feet,yaw,go+A.stop_short+.5f,c.hull_r);
        if(free<go+A.stop_short){go=std::max(0.f,free-A.stop_short);wall=true;}}
    // CRENC01: a charge whose travel has no damage volume must brake into its authored arrival strike.
    // Otherwise it runs past the target, then the forward-only arrival test can never succeed.
    bool arrival_only=A.has_arrive&&A.nbeat>1;
    for(int v=0;v<A.beat[0].nvol;++v)arrival_only&=A.beat[0].vol[v].shape==Shape::None;
    if(arrival_only&&in.tgt.valid&&!wall){
        const V3 loc=to_local(feet,yaw,in.tgt.col.feet);
        const float side_limit=A.arrive_r*std::sin(clampf(A.arrive_arc,0,89.f)*DEG);
        if(loc.y>=0&&std::fabs(loc.x)<=side_limit){
            const float edge=std::sqrt(std::max(0.f,A.arrive_r*A.arrive_r-loc.x*loc.x));
            go=std::min(go,std::max(0.f,loc.y-edge));
        }
    }
    const V3 from=feet;
    if(go>1e-5f){const MoveResult m=travel(svc,feet,feet+fwd(yaw)*go,c.hull_r);feet=m.end;if(m.blocked)wall=true;}
    x.charge_dist+=len2d(feet-from);
    if(!(x.hit&1u)&&in.tgt.valid&&phase_eff()>=x.w0[0].t-1e-6f){ // the plow goes live at its window start (>= 0.30 s after the lock)
        if(co.downed(in.tgt.id,now))emit(EV_DOWNED_SKIP);
        else if(contact(0,in,svc,co,o,0,0,from,feet)){x.hit|=1u;x.any_hit=true;co.contact(slot,in.tgt.id,now);
            x.closed=uint8_t((1u<<A.nbeat)-1);x.traveling=false;x.speed=0;return;}
    }
    if(wall&&c.wall!=Wall::Stampede){wall_outcome(co,in);return;}       // boma Stampede brakes short and never ends in a wall
    const bool passed=in.tgt.valid&&to_local(feet,yaw,in.tgt.col.feet).y<-A.brake_extra;
    const bool arrival_ready=arrival_only&&in.tgt.valid&&len2d(in.tgt.col.feet-feet)<=A.arrive_r+1e-3f
        &&std::fabs(bearing(feet,yaw,in.tgt.col.feet))/DEG<=A.arrive_arc;
    if(!(wall||passed||arrival_ready||x.charge_dist>=A.max_dist-1e-3f))return;
    x.traveling=false;x.speed=0;emit(EV_PASS);
    if(A.has_arrive&&in.tgt.valid&&A.nbeat>1){
        const float d=len2d(in.tgt.col.feet-feet),br=std::fabs(bearing(feet,yaw,in.tgt.col.feet))/DEG;
        if(d<=A.arrive_r+1e-3f&&br<=A.arrive_arc&&x.nseg<MAX_SEG+1){
            x.seg_row[x.nseg]=A.arrive;x.w0[1]=SegAt{x.nseg,A.arrive_a0.at(x.D)};x.w1[1]=SegAt{x.nseg,A.arrive_a1.at(x.D)};
            x.closed|=1u;++x.nseg;x.seg_start+=phase_eff();x.seg=x.nseg-1;x.acked=false;x.done=false;x.phase=0;x.pe_last=0;x.arrive_seg=true;
            request_clip(A.arrive.clip,A.arrive.ms,false);x.seg_clip_seq=clip_seq;return;}
    }
    if(c.wall==Wall::Stampede&&x.pass+1<A.max_passes&&in.tgt.valid){ // re-charge only on a clear lane at >= min_range
        const float d=len2d(in.tgt.col.feet-feet);float free=1e9f;
        if(svc.lane){++svc.trace_calls;free=svc.lane(svc.ctx,feet,wrap(yaw+bearing(feet,yaw,in.tgt.col.feet)),d,c.hull_r);}
        if(d>=A.min_range&&free>=d-.5f){++x.pass;x.red_hold=A.red;x.charge_dist=0;x.heading_locked=false;x.locked=0;x.closed=0;x.hit=0;
            x.seg_start+=phase_eff();x.seg=0;x.acked=false;x.done=false;x.phase=0;x.pe_last=0;
            request_clip(x.seg_row[0].clip,x.seg_row[0].ms,x.seg_row[0].loop);x.seg_clip_seq=clip_seq;return;}
    }
    x.closed=uint8_t((1u<<A.nbeat)-1);emit(EV_WHIFF);refund();
}
inline void Brain::exec(const StepIn& in,Services& svc,Coordinator& co,StepOut& o){
    const Attack& A=T->at[size_t(x.a)];const kja_cr_ack& k=in.ack;const double now=clock();
    if((T->g.souls01||in.tgt.follow_only)&&(!in.tgt.valid||in.tgt.follow_only||in.tgt.id!=x.souls_target||in.tgt.generation!=x.souls_target_generation)){
        cancel(co,EV_CANCEL_TARGET);return; // commitment cannot transfer across a party/control swap, even after lock
    }
    const float dt=in.paused?0.f:clampf(in.dt,0,MAX_FRAME_S);
    if(in.ack_fresh&&(k.creature_status&KJA_CR_ST_FREEZE)){cancel(co,EV_CANCEL_STATUS,true);stagger_until=now+.3;return;} // C19
    if(in.ack_fresh&&k.item_revision!=x.item_rev){cancel(co,EV_ITEM_CHANGED);return;}                                   // D8
    if(C().tank()&&in.rider&&A.tank_fire()!=kja_tank02::Fire::None){
        cancel(co,EV_CANCEL_TARGET);return;
    }
    if(!in.tgt.valid&&!x.heading_locked){cancel(co,EV_CANCEL_TARGET);return;}
    if(!x.acked&&!x.traveling&&now-clip_req_at>double(ACK_TIMEOUT_S)){cancel(co,EV_CANCEL_CLIP);return;} // K2 never played it
    if(in.ack_fresh&&x.reserve_pending&&k.reserve_seq==x.reserve_req){
        if(k.reserve_result==KJA_CR_RR_GRANTED){x.reserved=true;x.token=x.reserve_req;x.reserve_pending=false;}
        else if(k.reserve_result==KJA_CR_RR_REFUSED){x.reserve_pending=false;emit(EV_RESERVE_REFUSED);}}
    if(in.ack_fresh&&k.owner_epoch==owner_epoch){
        if(k.clip_seq==x.seg_clip_seq){
            if(k.clip_state==KJA_CR_CS_INTERRUPTED||k.clip_state==KJA_CR_CS_REPLACED||k.clip_state==KJA_CR_CS_REFUSED){cancel(co,EV_CANCEL_CLIP);return;}
            if(k.clip_state!=KJA_CR_CS_NONE){
                if(seg_loop()&&!x.whiff_pose){if(!x.acked){x.acked=true;x.phase=0;x.pe_last=0;}else x.phase+=dt;x.phase_seq=k.phase_seq;}
                else{const float ph=float(k.phase_ms)*.001f;
                    if(x.acked&&!x.done&&ph+.002f<x.phase){cancel(co,EV_CANCEL_CLIP);return;} // rewound: replaced by a restart
                    if(!x.acked){x.acked=true;x.pe_last=0;}
                    if(!x.done)x.phase=ph;x.phase_seq=k.phase_seq;
                    if(k.clip_state==KJA_CR_CS_DONE&&!x.done){x.done=true;x.done_clock=now;x.clip_len=std::max(ph,float(k.clip_len_ms)*.001f);x.phase=x.clip_len;}}
            }
        }else if(k.clip_seq>x.seg_clip_seq){cancel(co,EV_CANCEL_CLIP);return;}
    }
    if(x.whiff_pose){
        speed=want_speed=0;loco=Loco::Hold;red_flag=false;
        if(x.done){finish(co,true);return;}
        if(in.ack_fresh&&k.owner_epoch==owner_epoch&&k.clip_seq==x.seg_clip_seq&&
           k.clip_state==KJA_CR_CS_PLAYING&&k.clip_len_ms&&x.clip_len==0){
            x.clip_len=float(k.clip_len_ms)*.001f;
            open_until=now+std::max(0.f,x.clip_len-x.phase);
            co.punish(slot,x.souls_target,open_until);
            punish_protect_until=open_until+PUNISH_TAIL_S;
        }
        open_flag=true;
        return; // No damage windows run during the stop clip.
    }
    if(commit_window(A)){
        speed=want_speed=0;loco=Loco::Hold;
        if(x.closing&&x.seg==0&&x.acked&&in.ack_fresh){
            const float end=x.seg_row[0].cut.at(x.D);
            const float seconds=std::min(dt,std::max(0.f,std::min(phase_eff(),end)-x.pe_last));
            const float distance=len2d(x.close_target-feet);
            const float go=std::min(std::max(0.f,distance-A.commit_stop),std::min(C().walk,C().walk_native)*seconds);
            if(go>0){
                const V3 dir=fwd(x.heading_locked?x.lock_yaw:yaw);
                if(dot(x.close_target-feet,dir)>0){
                    const V3 old=feet;const MoveResult m=travel(svc,feet,feet+dir*go,C().hull_r);feet=m.end;
                    speed=want_speed=dt>0?len2d(feet-old)/dt:0.f;loco=speed>0?Loco::Creep:Loco::Hold;
                }
            }
        }
    }
    for(int guard=0;guard<MAX_SEG+1&&x.a>=0;++guard){ // segment cuts: sweep up to the cut, then the next clip starts at frame 0
        if(x.seg<0||x.seg>=x.nseg||!x.acked)break;const Seg& S=x.seg_row[x.seg];if(!S.has_cut||S.loop)break;
        if(phase_eff()<S.cut.at(x.D)-1e-6f)break;
        if(commit_window(A)&&x.seg==0&&A.commit_stop>=0&&(!std::strncmp(A.seg[1].clip,"kjr_grab_",9)||kja_og::extended(C().profile))){
            const float distance=in.tgt.valid?len2d(in.tgt.col.feet-feet):1e9f;
            if(distance<A.commit_min||distance>A.commit_hit_max){cancel(co,EV_CANCEL_TARGET);next_decide=clock();return;}
        }
        windows(in,svc,co,o,x.pe_last,phase_eff());if(x.a<0)return;
        x.closing=false;x.seg_start+=phase_eff();++x.seg;x.acked=false;x.done=false;x.phase=0;x.pe_last=0;
        if(x.seg<x.nseg){request_clip(x.seg_row[x.seg].clip,x.seg_row[x.seg].ms,x.seg_row[x.seg].loop);x.seg_clip_seq=clip_seq;}
    }
    if(x.a<0)return;
    if(A.kind==Kind::Charge){exec_charge(in,svc,co,o,dt);if(x.a<0)return;}
    windows(in,svc,co,o,x.pe_last,phase_eff());if(x.a<0)return;
    x.pe_last=phase_eff();
    const uint8_t all=uint8_t((1u<<A.nbeat)-1);
    if((x.closed&all)==all){
        if(!x.recovering){x.recovering=true;x.whiff=!x.any_hit;
            if(A.kind==Kind::Charge&&x.whiff&&!A.whiff_clip.empty()){
                refund();co.red_phase_done(slot);
                x.whiff_pose=true;x.acked=x.done=false;x.phase=x.pe_last=x.clip_len=0;
                speed=want_speed=0;loco=Loco::Hold;att=Att::Recover;red_flag=false;open_flag=true;
                open_until=now+A.rec_whiff.base;
                co.punish(slot,x.souls_target,open_until);
                punish_protect_until=open_until+PUNISH_TAIL_S;
                request_clip(A.whiff_clip.c_str(),0,false);x.seg_clip_seq=clip_seq;
                emit(EV_RECOVER);return;
            }
            if(A.kind==Kind::Charge){x.recover_until=x.wall_until>0?x.wall_until:now+double(x.any_hit?A.rec_hit.base:A.rec_whiff.base);
                if(x.whiff&&x.wall_until<0&&in.tgt.valid){co.punish(slot,in.tgt.id,x.recover_until);punish_protect_until=x.recover_until+PUNISH_TAIL_S;
                    if(A.open_on_whiff)open_until=x.recover_until;}}
            else if(x.whiff&&in.tgt.valid){const double until=now+std::max(0.f,A.rec_whiff.at(x.D)-att_time());
                co.punish(slot,in.tgt.id,until);punish_protect_until=until+PUNISH_TAIL_S;if(A.open_on_whiff)open_until=until;}
            emit(EV_RECOVER);}
        const bool done=A.kind==Kind::Charge?now>=x.recover_until:reached(x.any_hit?x.rec_hit:x.rec_whiff);
        if(done)finish(co,x.whiff);
    }
}
inline void Brain::start_bellow(){
    const Creature& c=C();if(!c.loco_clip[3].empty())request_clip(c.loco_clip[3].c_str(),0,false);
    att=Att::Bellow;bellow_until=clock()+c.bellow_len;want_speed=0;emit(EV_BELLOW);
}
inline void Brain::locomotion(const StepIn& in,Services& svc,float dist,float brg,float dt){
    const Creature& c=C();const double now=clock();want_speed=0;move_dir=V3{0,0,0};pivoting=false;loco=Loco::Hold;
    const char* clip=c.loco_clip[0].c_str();
    // DROIDLIVE53: dedicated tanks pivot first and travel on the existing trace/clip path.
    const auto& tune=kja_droidlive::profiles[kja_droidlive::Tank];
    const double cycle=2.15;
    const double phase53=double(now)+.12*(id&3u); // no fmod on doubles: the KOTOR I link keeps the library's import list unchanged
    const bool movingTime=att==Att::Rest||(phase53>=0&&(phase53-cycle*double((long long)(phase53/cycle)))<double(tune.strafe)*.001);
    const bool liveTank=c.tank()&&(kja_droidlive::tankControls&kja_droidlive::Move)&&
        movingTime&&in.armed&&!in.rider&&!in.scripted_target&&in.tgt.valid&&!in.tgt.follow_only&&
        unreach_since<0&&!in_punish()&&!(in.ack.creature_status&(KJA_CR_ST_FREEZE|KJA_CR_ST_CONFUSION|KJA_CR_ST_HELD));
    if(liveTank) {
        const float aim=wrap(yaw+brg);
        const float side=((id+unsigned(now/(2*cycle)))&1u)?-1.f:1.f;
        const bool backing=dist<tune.range-tune.band;
        const bool closing=dist>tune.range+tune.band||in.tgt.covered;
        const float offset=backing?side*2.70f:closing?side*.36f:side*1.25f;
        want_yaw=wrap(aim+offset);
        pivoting=std::fabs(wrap(want_yaw-yaw))>18.f*DEG;
        loco=pivoting?Loco::Reposition:backing?Loco::Backstep:closing?Loco::Creep:Loco::Circle;
        if(!pivoting){move_dir=fwd(yaw);want_speed=c.walk;}
    }else if(in.tgt.valid&&in.tgt.follow_only){
        want_yaw=wrap(yaw+brg);
        if(c.profile==KJA_CR_P_RANCOR){
            const auto band=kja_pt1cr::follow_band(c.hull_r,in.tgt.col.radius);
            const V3 leader=in.tgt.col.feet;const bool same=follow_id==in.tgt.id&&follow_gen==in.tgt.generation;
            const V3 delta=leader-follow_at;const float moved=len2d(delta);
            if(!same){follow_id=in.tgt.id;follow_gen=in.tgt.generation;follow_dir=fwd(want_yaw);follow_moving=false;}
            else if(moved>.05f){follow_dir=delta*(1.f/moved);follow_at=leader;}
            if(!same)follow_at=leader;
            // Trail the measured leader direction; cap travel at the goal so a hitch cannot run through the party.
            V3 goal=leader-follow_dir*band.stop;
            // A leader walking into the beast owns the near space. Retreat on the current side
            // before trying to take the trailing slot; never walk through the leader to get behind.
            if(dist<band.stop-.5f)goal=dist>.001f?leader+(feet-leader)*(band.stop/dist):feet-fwd(yaw)*band.stop;
            // A turn can put the trailing goal across the party. Take a wide side waypoint.
            V3 to=goal-feet;to.z=0;V3 leader_delta=leader-feet;leader_delta.z=0;
            const float sq=dot(to,to),along=sq>0?clampf(dot(leader_delta,to)/sq,0,1):0;
            const float clearance=c.hull_r+in.tgt.col.radius+.5f;
            if(dist>=band.stop-.5f&&len2d(leader_delta-to*along)<clearance&&dist>.001f){
                V3 n=(feet-leader)*(1.f/dist);n.z=0;V3 side{-n.y,n.x,0};
                if(dot(side,goal-leader)<0)side=side*-1.f;
                goal=leader+(n+side)*band.stop;to=goal-feet;to.z=0;
            }
            const float gap=len2d(to);
            if(follow_moving?gap<=.15f:gap>band.resume-band.stop)follow_moving=!follow_moving;
            if(follow_moving&&gap>.001f){move_dir=to*(1.f/gap);want_yaw=std::atan2(move_dir.y,move_dir.x);
                loco=dist>band.run?Loco::Approach:Loco::Creep;
                want_speed=dist>band.run?c.run:c.walk;
                if(dt>0)want_speed=std::min(want_speed,gap/dt);}
        }else if(dist>4.f+c.hull_r){loco=dist>9.f?Loco::Approach:Loco::Creep;move_dir=fwd(want_yaw);want_speed=dist>9.f?c.run:c.walk;
            if(dt>0)want_speed=std::min(want_speed,(dist-4.f-c.hull_r)/dt);}
    }else if(in.tgt.valid){
        want_yaw=wrap(yaw+brg);
        float close_reach=0;for(int a:c.attacks){const Attack& A=T->at[size_t(a)];if(A.stage==1&&A.enabled&&A.kind!=Kind::Charge&&!(kja_cr_profile_stock(c.profile)&&A.travel))close_reach=std::max(close_reach,std::min(A.rmax,12.f));}
        if(close_reach<=0)close_reach=3.f;
        // A long-range row must not make pursuit stop outside every ready close attack.
        if(T->g.rancor01){float ready_reach=0;for(int a:c.attacks){const Attack& A=T->at[size_t(a)];
            if(A.enabled&&A.stage==1&&A.kind!=Kind::Charge&&!(kja_cr_profile_stock(c.profile)&&A.travel)&&clock()>=cooldown_until[a&63]&&
                (A.phase_mask&(1u<<(phase-1))))ready_reach=std::max(ready_reach,std::min(A.rmax,12.f));}
            if(ready_reach>0)close_reach=ready_reach;}
        if(rancor_commit_window&&T->g.rancor01&&(c.profile==KJA_CR_P_RANCOR||kja_og::extended(c.profile))){
            float approach=0;for(int a:c.attacks){const Attack& row=T->at[size_t(a)];
                if(row.enabled&&row.stage==1&&!row.red&&commit_window(row)&&(row.phase_mask&(1u<<(phase-1))))
                    approach=std::max(approach,row.commit_max);}
            if(approach>0)close_reach=approach; // long-range reds do not set the ordinary orbit distance
        }
        const float bd=std::fabs(brg)/DEG;
        if(reposition_until>now){loco=Loco::Reposition;hug_since=-1;
            if(!c.tank()){move_dir=rightv(yaw);want_speed=c.walk;}}
        else if(unreach_since>=0){hug_since=-1;
            if(T->g.rancor01&&dist>close_reach){loco=Loco::Creep;move_dir=fwd(want_yaw);want_speed=c.walk;}
            else loco=Loco::Hold;}                         // pace facing the player; never climbs
        else if(c.anti_hug_m>0&&dist<c.anti_hug_m&&bd<35){if(hug_since<0)hug_since=now;
            if(now-hug_since>=c.anti_hug_s){loco=Loco::Backstep;move_dir=fwd(yaw)*-1.f;want_speed=2.5f;pivoting=true;}}
        // repair v002: hugged OFF-axis inside the dead zone, the circle branch strafed sideways faster than the 40 deg/s turn,
        // so a x1.40 rancor / x1.35 oberon orbited a player at 3.5 m for 60 s without one commit (integration's anti-hug check,
        // added after its CTest run, failed). Pivot in place to face first; the backstep above then opens the scoop range.
        else if(c.anti_hug_m>0&&dist<c.anti_hug_m){hug_since=-1;loco=Loco::Reposition;pivoting=true;}
        else if(bd>115){hug_since=-1;loco=Loco::Reposition;pivoting=true;}
        else if((c.face_pressure||(oberon_tracking&&kja_og::extended(c.profile)))&&bd>35){hug_since=-1;loco=Loco::Reposition;pivoting=true;} // face before advancing
        else if(dist>c.far_m){hug_since=-1;loco=Loco::Approach;move_dir=fwd(want_yaw);want_speed=c.run;}
        else if(dist>close_reach){hug_since=-1;loco=Loco::Creep;move_dir=fwd(want_yaw);want_speed=c.walk;}
        else if(c.face_pressure||(oberon_tracking&&kja_og::extended(c.profile))){hug_since=-1;loco=Loco::Hold;} // no sideways cwalk while the feet are planted
        else{hug_since=-1;loco=Loco::Circle;move_dir=rightv(want_yaw);want_speed=c.walk*.5f;}
    }
    const V3 before=feet;const bool wanted_move=want_speed>0;
    if(wanted_move&&dt>0){const MoveResult m=travel(svc,feet,feet+move_dir*(want_speed*dt),c.hull_r);feet=m.end;}
    // PT1CREATURE01: collision/ledge refusal is zero speed, never the requested run speed.
    speed=dt>0?len2d(feet-before)/dt:0.f;
    if(speed<=kja_pt1cr::StoppedMps){speed=want_speed=0;if(wanted_move)loco=Loco::Hold;}
    if(c.face_pressure&&speed==0&&!c.loco_clip[0].empty())clip=c.loco_clip[0].c_str();
    if(loco==Loco::Approach&&!c.loco_clip[2].empty())clip=c.loco_clip[2].c_str();
    else if(c.tank()&&loco==Loco::Reposition&&pivoting&&c.clip_index("chturnr")>=0&&c.clip_index("chturnl")>=0)
        clip=brg>=0?"chturnl":"chturnr";
    else if(!liveTank&&(loco==Loco::Reposition||loco==Loco::Backstep)&&!c.loco_clip[5].empty())clip=c.loco_clip[5].c_str();
    else if(want_speed>0&&!c.loco_clip[1].empty())clip=c.loco_clip[1].c_str();
    if(*clip)request_clip(clip,0,true); // K2 sets the loop's playback rate from speed (playback = speed x length / stride)
}
// KLOR01: distribute fixed cohort sectors around the moving player. World traces remain
// Services::travel-owned; packmates add a conservative swept-disc exclusion.
inline void Brain::klor_locomotion(const StepIn& in,Services& svc,Coordinator& co,float dt){
    const Creature& c=C();want_speed=speed=0;loco=Loco::Hold;
    if(!in.armed||!in.tgt.valid||!in.tgt.reachable||in.tgt.follow_only)return;
    float reach=0;for(int a:c.attacks)if(T->at[size_t(a)].enabled&&T->at[size_t(a)].stage==1)
        reach=std::max(reach,T->at[size_t(a)].rmax);
    if(reach<=0)return;
    const float radius=in.klor_retreat?reach+4*c.hull_r:co.klor.turn==slot?.8f*reach:
        co.klor.closing()?reach:reach+c.hull_r;
    const V3 radial=feet-in.tgt.col.feet;const float dist=len2d(radial);
    const V3 desired=in.tgt.col.feet+fwd(in.klor_angle)*radius;
    V3 dir=desired-feet;const float gap=len2d(dir);
    want_yaw=wrap(yaw+bearing(feet,yaw,in.tgt.col.feet));
    if(gap>.15f){
        const float angle=std::atan2(radial.y,radial.x),err=wrap(in.klor_angle-angle);
        if(dist>0.01f&&dist<radius+1.f&&std::fabs(err)>.35f){
            const V3 unit=radial*(1.f/dist),tangent=V3{-unit.y,unit.x,0}*(err>0?1.f:-1.f);
            dir=tangent+unit*clampf(radius-dist,-1.f,1.f);
        }
        const float n=len2d(dir);if(n>.001f){dir=dir*(1.f/n);
            const V3 to=feet+dir*std::min(gap,c.walk*dt);bool clear=true;
            // No interpenetrating pack orbit. Each peer's actual current brain feet
            // are supplied in the prepass; world/step/floor checks still run below.
            for(int j=0;j<kja_klor::Slots;++j)if(j!=slot&&co.klor.m[j].present&&!co.klor.m[j].dead){
                const V3 peer=klor_peer[j];const float d=seg_seg(feet,to,peer,peer);
                const float old=len2d(feet-peer);
                if(d<2*c.hull_r+.1f&&len2d(to-peer)<old-.001f){clear=false;break;}}
            if(clear&&dt>0){const MoveResult m=travel(svc,feet,to,c.hull_r);const float moved=len2d(m.end-feet);
                feet=m.end;speed=want_speed=moved/dt;if(moved>.001f)loco=in.klor_retreat?Loco::Backstep:Loco::Circle;}
        }
    }
    const std::string& clip=c.loco_clip[speed>0?1:0];if(!clip.empty())request_clip(clip.c_str(),0,true);
}
inline void Brain::idle(const StepIn& in,Services& svc,Coordinator& co,float dist,float brg,float dt){
    const Creature& c=C();const kja_cr_ack& k=in.ack;const double now=clock();
    confused=in.ack_fresh&&(k.creature_status&KJA_CR_ST_CONFUSION); // C19: confusion freezes new commits
    if(in.ack_fresh&&(k.creature_status&KJA_CR_ST_FREEZE)){att=Att::Stagger;stagger_until=now+.3;if(pending>=0){res_cancel=true;pending=-1;}}
    const bool natural=in.v105_ai&&(creatureai01::applies(c.profile)||kja_cr_profile_stock(c.profile));
    if(natural&&in.tgt.valid)brg=bearing(feet,yaw,in.tgt.col.feet); // substeps already advanced yaw
    // OBERONGRAB: height alone cannot veto a real limb contact on a ledge/back.
    // The normal clip/volume/LOS and K2 d20 gates still decide whether it reaches.
    const bool reach_height=oberon_tracking&&kja_og::capability(c.profile)&&in.tgt.valid&&
        in.tgt.col.feet.z-feet.z<=c.hull_h&&dist<=c.hull_r+6.f;
    const bool unreach=in.tgt.valid&&!reach_height&&(!in.tgt.reachable||in.tgt.col.feet.z-feet.z>c.unreach_up);
    if(pending>=0){ // combo: commit only after K2 reserved every beat token (P3)
        if(in.ack_fresh&&k.reserve_seq==pending_seq&&k.reserve_result==KJA_CR_RR_GRANTED){
            const int a=pending;pending=-1;
            const Attack& attack=T->at[size_t(a)];
            const bool setup_lost=natural&&(!in.armed||!in.tgt.valid||in.tgt.follow_only||unreach||confused||
                in.tgt.id!=pending_target||in.tgt.generation!=pending_target_generation||k.reserve_tokens!=attack.tempo_cost);
            if(setup_lost||((natural||commit_window(attack))&&!valid_attack(a,in,co,dist,brg,true,natural))){
                res_cancel=true;plan=-1;next_decide=now;
                if(natural)creatureai01::plant(*this);
                return;
            }
            if(natural)creatureai01::plant(*this);
            commit(a,in,co);x.reserved=true;x.token=pending_seq;x.tokens=uint8_t(attack.tempo_cost);return;}
        if(in.ack_fresh&&k.reserve_seq==pending_seq&&k.reserve_result==KJA_CR_RR_REFUSED){pending=-1;emit(EV_RESERVE_REFUSED);}
        else if(now-pending_since>.5){res_cancel=true;pending=-1;emit(EV_RESERVE_REFUSED);}
        if(pending>=0){want_speed=0;speed=0;return;}
    }
    if(att==Att::Stagger){if(now<stagger_until){want_speed=0;speed=0;loco=Loco::Hold;return;}att=Att::Ready;}
    if(att==Att::Bellow){if(now<bellow_until){want_speed=0;speed=0;loco=Loco::Hold;return;}att=Att::Ready;}
    if(chain_wait){if(now<rest_until){want_speed=speed=0;loco=Loco::Hold;return;}chain_wait=false;att=Att::Ready;next_decide=now;}
    if(att==Att::Rest&&now>=rest_until)att=Att::Ready;
    if(!T->g.sound01&&!c.bellow_first)first_sight_done=true;
    if(att==Att::Ready&&in.tgt.valid&&!in.tgt.follow_only&&!in_punish()){ // phase roars wait until the punish window ends (C7)
        if(!first_sight_done&&dist<=c.perception&&(!T->g.sound01||
           los_ok(svc,feet+V3{0,0,c.h_tell*.5f},in.tgt.col.feet+V3{0,0,in.tgt.col.height*.5f}))){
            first_sight_done=true;
            // CRSOUND01: reliable FIFO mode2 is an actor-scoped first-sight event,
            // including creatures whose existing behavior has no bellow animation.
            if(T->g.sound01&&!c.sounds.empty())push_cue(KJA_CR_CK_SOUND,0,0,0,2);
            if(c.bellow_first){start_bellow();return;}}
        if(roars_pending>0){--roars_pending;start_bellow();return;}
    }
    if(unreach){if(unreach_since<0){unreach_since=now;unreach_bellowed=false;}
        const double u=now-unreach_since;
        if(u>=c.bellow_s&&!unreach_bellowed&&att==Att::Ready){unreach_bellowed=true;start_bellow();return;}
        if(u>=c.reposition_s&&reposition_until<0){reposition_until=now+1.5;emit(EV_REPOSITION);}
    }else{unreach_since=-1;reposition_until=-1;}
    const bool waiting_refund=natural&&res_cancel&&k.reserve_seq==reserve_seq&&k.reserve_result==KJA_CR_RR_GRANTED;
    if(att==Att::Ready&&in.armed&&in.tgt.valid&&!in.tgt.follow_only&&!unreach&&!confused&&now>=next_decide&&now>=windup_until&&
       (!natural||(in.ack_fresh&&!waiting_refund))){
        const bool liveTank=c.tank()&&(kja_droidlive::tankControls&kja_droidlive::On);
        const double decideHz=liveTank?std::max(2.0,double(T->g.decide_hz)):double(T->g.decide_hz);
        next_decide=now+1.0/decideHz;
        const int a=select(in,co,dist,brg);
        if(a>=0){const Attack& A=T->at[size_t(a)];
            if(!in.tgt.on_screen&&!offscreen_waited){offscreen_waited=true;windup_until=now+OFFSCREEN_WINDUP_S;plan=a;next_decide=windup_until;
                if(!c.sounds.empty())push_cue(KJA_CR_CK_SOUND,0,0,0,1);} // off-screen: +0.25 s wind-up and a directional snarl
            else if(A.combo()){pending=a;++reserve_seq;pending_seq=reserve_seq;res_tokens=uint8_t(A.tempo_cost);res_cancel=false;pending_since=now;plan=a;
                pending_target=in.tgt.id;pending_target_generation=in.tgt.generation;
                if(natural)creatureai01::plant(*this);else want_speed=speed=0;
                return;}
            else{if(natural)creatureai01::plant(*this);commit(a,in,co);return;}
        }
    }
    if(c.coordinated&&!unreach&&!confused&&in.armed&&in.tgt.valid&&!in.tgt.follow_only&&
       dt>0&&!in_punish()&&co.melee_holders(in.tgt.id)>0){
        V3 radial=feet-in.tgt.col.feet;radial.z=0;
        const float radius=c.hull_r+in.tgt.col.radius+T->g.circle_gap_m;
        if(dist>0&&dist<=radius+T->g.circle_gap_m){
            radial=radial*(1.f/dist);
            const float angle=T->g.circle_step_deg*DEG*((slot&1)?1.f:-1.f);
            const V3 tangent{-radial.y,radial.x,0};
            const V3 goal=in.tgt.col.feet+(radial*std::cos(angle)+tangent*std::sin(angle))*radius;
            const V3 delta=goal-feet;
            const float forward=dot(fwd(yaw),delta);
            const bool at_edge=dist<=radius&&forward<=0;
            const float desired=at_edge?wrap(yaw+brg):std::atan2(delta.y,delta.x);
            const float error=wrap(desired-yaw);
            if(std::fabs(error)>T->g.circle_step_deg*DEG){creatureai01::turn(*this,error);return;}
            want_yaw=desired;pivoting=false;move_dir=fwd(yaw);
            const V3 previous=feet;
            if(!at_edge&&forward>0)
                feet=travel(svc,feet,feet+move_dir*std::min(forward,c.walk*T->g.circle_speed_scale*dt),c.hull_r).end;
            speed=want_speed=len2d(feet-previous)/dt;loco=speed>0?Loco::Circle:Loco::Hold;
            const auto& clip=c.loco_clip[speed>0?1:0];
            if(!clip.empty())request_clip(clip.c_str(),0,true);
            return;
        }
    }
    if(in.v105_ai&&!unreach&&!confused&&in.armed&&creatureai02::orbit(*this,in,svc,co,dist,dt))return;
    if(natural&&in.armed&&in.tgt.valid&&!in.tgt.follow_only&&!unreach&&!confused&&
       std::fabs(brg)>15.f*DEG){creatureai01::turn(*this,brg);return;}
    if(in.klor_member)klor_locomotion(in,svc,co,dt);else locomotion(in,svc,dist,brg,dt);
}
inline void Brain::substep(const StepIn& in,float dist,float brg){
    const Creature& c=C();const float h=float(SUBSTEP_US)*1e-6f,mult=T->g.aggr_mult[difficulty];
    if(in.tgt.valid){const bool cf=dist<c.close_front_m&&std::fabs(brg)<35*DEG;
        if(cf){if(close_since<0)close_since=clock();if(clock()-close_since>1.0)aggression+=c.aggr_close_ps*h*mult;}else close_since=-1;
        if(dist>c.far_m)aggression-=c.aggr_far_ps*h;
        dwell_t+=h;if(dwell_t>=.25){dwell_t-=.25;dwell_i=(dwell_i+1)%16;dwell[dwell_i]=0;}if(cf)dwell[dwell_i]+=h;}
    aggression=clampf(aggression,0,100);
    if(aggression>=85&&frenzy_until<0)frenzy_until=clock()+6.0;
    if(frenzy_until>0&&clock()>frenzy_until&&x.a<0){frenzy_until=-1;aggression=45;}
    const float turn=c.tank()&&(kja_droidlive::tankControls&kja_droidlive::On)?
        std::max(c.turn_dps,kja_droidlive::profiles[kja_droidlive::Tank].turn):c.turn_dps;
    float rate=turn*(pivoting?1.5f:1.f);
    if(x.a>=0){if(x.heading_locked){const Attack& A=T->at[size_t(x.a)];rate=(A.kind==Kind::Charge&&x.traveling)?A.steer_dps:0.f;} // C3: no tracking after the lock
        if(in.tgt.valid&&rate>0)want_yaw=wrap(yaw+bearing(feet,yaw,in.tgt.col.feet)-x.aim_offset);}
    const float d=wrap(want_yaw-yaw),mx=rate*DEG*h;yaw=wrap(yaw+clampf(d,-mx,mx));
}
inline void Brain::fill(StepOut& o)const{
    o.loco=loco;o.att=att;o.attack=x.a;o.feet=feet;o.yaw=yaw;o.speed=speed;
    o.clip_id=cur_clip;o.clip_seq=clip_seq;o.clip_ms=cur_ms;o.loop=cur_loop;o.stop_clip=stop_req;
    o.red=red_flag;o.open=open_flag||clock()<open_until;
    o.reserve_seq=reserve_seq;o.reserve_tokens=res_tokens;o.reserve_cancel=res_cancel;
    for(int i=0;i<int(KJA_CR_CUES);++i)o.cue[i]=i<cue_count?cues[i]:CueOut{};
    o.special_seq=special_seq;o.special_ticks=special_ticks;o.event=last_event;
}
// These are owned poses for a living beast. Native statuses and corpse ownership stay with the host.
inline void Brain::play_reaction(Reaction next, const char* clip, double timeout){
    cur_clip=NO_CLIP;
    request_clip(clip,0,false);
    reaction=next;
    reaction_seq=clip_seq;
    reaction_until=clock()+timeout;
    att=Att::Stagger;
    speed=want_speed=0;
    loco=Loco::Hold;
    switch(next){
    case Reaction::Stagger:emit(EV_POISE_BREAK);break;
    case Reaction::Down:emit(EV_CREATURE_DOWN);break;
    case Reaction::GetUp:emit(EV_CREATURE_GETUP);break;
    default:break;
    }
}
inline bool Brain::tick_reaction(const StepIn& in){
    if(reaction==Reaction::None)return false;
    const auto& ack=in.ack;
    const bool ours=in.ack_fresh&&ack.owner_epoch==owner_epoch;
    const bool matching=ours&&ack.clip_seq==reaction_seq&&ack.clip_id==cur_clip;
    if(in.armed&&(!ours||!(ack.creature_status&(KJA_CR_ST_FREEZE|KJA_CR_ST_DEAD|KJA_CR_ST_CONFUSION)))){
        if(matching&&ack.clip_state==KJA_CR_CS_DONE&&reaction==Reaction::Down){
            play_reaction(Reaction::GetUp,C().get_up_clip.c_str(),3.0);
            return true;
        }
        const bool finished=matching&&(ack.clip_state==KJA_CR_CS_DONE||ack.clip_state==KJA_CR_CS_REFUSED||
            ack.clip_state==KJA_CR_CS_INTERRUPTED||ack.clip_state==KJA_CR_CS_REPLACED);
        if(!finished&&clock()<reaction_until){
            speed=want_speed=0;loco=Loco::Hold;
            return true;
        }
    }
    reaction=Reaction::None;
    cur_clip=NO_CLIP;cur_loop=false;stop_req=true;
    att=Att::Stagger;
    // One cooldown beat before next decision. Native status handling may extend this.
    stagger_until=clock()+.20;
    pain_after=stagger_until+.80;
    return false;
}
inline StepOut Brain::step(const StepIn& in,Services& svc,Coordinator& co){
    rancor_commit_window=in.rancor_commit_window;oberon_tracking=in.oberon_tracking;
    StepOut o;const Creature& c=C();last_event=EV_NONE;const kja_cr_ack& k=in.ack;
    const float dt=in.paused?0.f:clampf(in.dt,0,MAX_FRAME_S);
    if(in.ack_fresh&&!in.paused&&k.owner_epoch==owner_epoch){
        acknowledge_cues(k.cue_seq_done);
        const int hp=k.hp_bucket,ph=phase_of(hp);
        if(ph>phase){if(!in_punish())aggression=clampf(aggression+c.aggr_phase*T->g.aggr_mult[difficulty],0,100);roars_pending+=ph-phase;phase=ph;}
        hp_bucket=hp; // P12: phases come from the K2 HP bucket only and never go back (it never heals)
        if(!damage_init){damage_init=true;last_damage_seq=k.damage_seq;}
        else if(k.damage_seq!=last_damage_seq){const uint32_t n=std::min<uint32_t>(k.damage_seq-last_damage_seq,4u);last_damage_seq=k.damage_seq;
            if(!in_punish()){const bool rear=in.tgt.valid&&std::fabs(bearing(feet,yaw,in.tgt.col.feet))>115*DEG;   // C7
                aggression=clampf(aggression+float(n)*(c.aggr_hit+(rear?c.aggr_rear:0.f))*T->g.aggr_mult[difficulty],0,100);}
            // PT1CREATURE01: JA-style damage-weighted pain, only over an idle pose.
            // Do not interrupt a paid attack, roar, native status or held/captured body.
            const uint32_t choice=((k.damage_seq*1664525u+id*1013904223u)>>8)%201u;
            const bool stop_open=x.a>=0&&x.whiff_pose&&clock()<open_until;
            const bool idle_pain=(c.profile==KJA_CR_P_RANCOR||c.tank())&&x.a<0&&!in_punish()&&
                (att==Att::Ready||att==Att::Rest);
            const bool reactive=c.poise_hp>0&&in.poise_scale>0;
            const bool safe_gap=(x.a<0&&(att==Att::Ready||att==Att::Rest))||stop_open||
                (x.a>=0&&x.recovering&&x.whiff&&!red_flag);
            const bool paid=reactive&&safe_gap&&reaction==Reaction::None&&in.armed&&!in.rider&&
                !in.scripted_target&&!in.klor_retreat&&in.tgt.valid&&!in.tgt.follow_only&&
                pending<0&&!chain_wait&&!shaking&&roars_pending==0&&clock()>=pain_after&&
                !(k.creature_status&(KJA_CR_ST_FREEZE|KJA_CR_ST_DEAD|KJA_CR_ST_CONFUSION));
            if(paid&&k.damage_last){
                const bool linked=clock()<=poise_until;
                const float prior_hp=linked?poise_paid:0;
                poise_paid=prior_hp+float(k.damage_last);
                poise_until=clock()+1.05;
                const float threshold=c.poise_hp*in.poise_scale;
                if(poise_paid>=threshold){
                    const bool down=in.creature_knockdown&&c.knockdown_hp>0&&
                        poise_paid>=c.knockdown_hp*in.poise_scale;
                    poise_paid=0;open_until=-1;
                    if(x.a>=0)cancel(co,EV_CANCEL_STATUS,true);
                    play_reaction(down?Reaction::Down:Reaction::Stagger,
                        down?c.down_clip.c_str():c.loco_clip[4].c_str(),down?3.0:std::max(.25f,c.stagger_s));
                }
            }
            if(reaction==Reaction::None&&!reactive&&(stop_open||idle_pain)&&pending<0&&!chain_wait&&!(k.creature_status&KJA_CR_ST_FREEZE)&&
               clock()>=pain_after&&(c.tank()?k.damage_last>0:choice<std::min<uint32_t>(k.damage_last,200u))&&!c.loco_clip[4].empty()){
                if(stop_open)cancel(co,EV_CANCEL_STATUS,true);
                const bool liveTank=c.tank()&&(kja_droidlive::tankControls&kja_droidlive::React);
                const float hitHold=!liveTank?c.stagger_s:k.damage_last>=4?std::max(.26f,c.stagger_s):.16f;
                request_clip(c.loco_clip[4].c_str(),0,false);att=Att::Stagger;stagger_until=clock()+hitHold;
                pain_after=stagger_until+(liveTank?.35:2.0);speed=want_speed=0;loco=Loco::Hold;
            }
        }
        if(!item_seen){item_seen=true;}item_rev=k.item_revision;
    }
    if(!in.paused&&in.tgt.valid&&T->g.recent_action_s>0&&(in.tgt.evaded||in.tgt.weapon_firing)){
        action_target=in.tgt.id;action_generation=in.tgt.generation;
        action_is_evade=in.tgt.evaded;action_until=clock()+T->g.recent_action_s;
    }
    if(in.tgt.valid){co.player_down(in.tgt.id,in.tgt.down||(in.ack_fresh&&(k.player_status&KJA_CR_PS_KNOCKDOWN)),clock());
        if(in.tgt.evaded&&!in.paused)co.evade(in.tgt.id,clock());}
    if(in.paused){fill(o);return o;} // S1: pause freezes the simulation clock, phase use and cue timers
    const float dist=in.tgt.valid?len2d(in.tgt.col.feet-feet):1e9f,brg=in.tgt.valid?bearing(feet,yaw,in.tgt.col.feet):0.f;
    if(in.tgt.valid&&svc.lane){lane_free=svc.lane(svc.ctx,feet,wrap(yaw+brg),std::min(dist,30.f),c.hull_r);++svc.trace_calls;}
    acc_us+=uint64_t(std::llround(double(dt)*1e6));
    while(acc_us>=SUBSTEP_US){acc_us-=SUBSTEP_US;clock_us+=SUBSTEP_US;substep(in,dist,brg);}
    if(in.klor_member&&in.klor_retreat&&!(k.creature_status&KJA_CR_ST_FREEZE)){
        if(x.a>=0||pending>=0){cancel(co,EV_CANCEL_TARGET);pending=-1;res_cancel=true;}
        chain_wait=false;chain_count=0;att=Att::Ready;
        if(!(k.creature_status&KJA_CR_ST_FREEZE))klor_locomotion(in,svc,co,dt);
        else{want_speed=speed=0;loco=Loco::Hold;}
        fill(o);return o;
    }
    if(T->g.rancor01){
        // K2 applied status owns the whole pose. Native duration, damage and death remain K2's.
        if(in.ack_fresh&&(k.creature_status&KJA_CR_ST_FREEZE)){
            if(x.a>=0||pending>=0){cancel(co,EV_CANCEL_STATUS);pending=-1;res_cancel=true;}
            if(!status_pose)emit(EV_CANCEL_STATUS);
            reaction=Reaction::None;poise_paid=0;poise_until=0;
            status_pose=true;chain_wait=false;chain_count=0;shaking=false;rider_since=rider_due=-1;
            want_speed=speed=0;loco=Loco::Hold;att=Att::Stagger;
            const char* victim=nullptr;
            if(k.creature_status&KJA_CR_ST_HELD){
                if(!c.choke_clip.empty())victim=c.choke_clip.c_str();
                else for(const char* clip:{"choke","cpain1","cpain","pain1","pain","cgethit","cdamages","cspasm"})
                    if(c.clip_index(clip)>=0){victim=clip;break;}
            }
            if(victim)request_clip(victim,0,true); // FORCEJKA: own whitelisted pain/grab clip, never a humanoid default
            else{cur_clip=NO_CLIP;cur_loop=false;stop_req=true;}
            fill(o);return o;
        }
        if(status_pose){status_pose=false;cur_clip=NO_CLIP;cur_loop=false;att=Att::Ready;stagger_until=-1;next_decide=clock();}
        // ack.reserved is host-qualified ride milliseconds (0 = feature off), no wire layout change.
        const uint32_t ride_ms=k.reserved;
        const bool riding=in.armed&&in.ack_fresh&&in.rider&&c.rider_large()&&ride_ms>=1000&&ride_ms<=60000;
        if(riding){
            if(rider_since<0){rider_since=clock();rider_due=clock()+double(ride_ms)*.001;rider_damage=k.damage_seq;}
            if(k.damage_seq!=rider_damage){rider_damage=k.damage_seq;rider_due=std::min(rider_due+.35,rider_since+double(ride_ms)*.001+2.0);}
            if(!shaking&&clock()>=rider_due){
                if(x.a>=0||pending>=0){cancel(co,EV_CANCEL_TARGET);pending=-1;res_cancel=true;}
                shaking=true;shake_sent=false;shake_clip_seq=0;
                att=Att::Bellow;bellow_until=clock()+std::max(.7f,c.bellow_len);want_speed=0;emit(EV_BELLOW);
                // An empty/missing roar must never reuse an unrelated old clip's acknowledged cursor.
                if(!c.shake_clip.empty()){
                    const uint32_t before=clip_seq;request_clip(c.shake_clip.c_str(),0,false);
                    if(clip_seq!=before)shake_clip_seq=clip_seq;
                }
            }
            if(shaking){
                want_speed=speed=0;loco=Loco::Hold;
                // Throw only after the visible roar has advanced 600 ms on K2's owned cursor.
                if(!shake_sent&&shake_clip_seq&&k.clip_seq==shake_clip_seq&&
                   k.clip_id==uint16_t(c.clip_index(c.shake_clip.c_str()))&&k.clip_state==KJA_CR_CS_PLAYING&&k.phase_ms>=600){++shake_seq;shake_sent=true;}
                if(clock()>=bellow_until){shaking=false;rider_since=clock();rider_due=clock()+double(ride_ms)*.001;}
                fill(o);return o;
            }
            if(c.tank()&&(att==Att::Ready||att==Att::Rest)){
                // Move out from underneath the rider along the checked floor path. Existing BODY02 carries the rider.
                const V3 from=feet;
                if(dt>0.f)feet=travel(svc,feet,feet+fwd(yaw)*(c.walk*dt),c.hull_r).end;
                speed=dt>0.f?len2d(feet-from)/dt:0.f;
                if(speed<=kja_pt1cr::StoppedMps)speed=0.f;
                want_speed=speed;want_yaw=yaw;pivoting=false;loco=speed>0.f?Loco::Creep:Loco::Hold;
                request_clip(c.loco_clip[speed>0.f?1:0].c_str(),0,true);
                fill(o);return o;
            }
        }else{rider_since=rider_due=-1;shaking=false;}
    }
    if(tick_reaction(in)){fill(o);return o;}
    if(x.a>=0)exec(in,svc,co,o);
    if(x.a<0)idle(in,svc,co,dist,brg,dt);
    // PT1CREATURE01: reservation/chain waits must not retain a previous gait loop.
    // Attack segments, roar, native status and capture poses retain their own clocks.
    if(x.a<0&&cur_loop&&speed<=kja_pt1cr::StoppedMps&&
       (att==Att::Ready||att==Att::Rest||pending>=0||chain_wait)&&cur_clip<c.clips.size()){
        const auto& name=c.clips[cur_clip];
        if((name==c.loco_clip[1]||name==c.loco_clip[2])&&!c.loco_clip[0].empty())
            request_clip(c.loco_clip[0].c_str(),0,true);
    }
    fill(o);return o;
}

// ===================================================================================================== JA encounter
// The whole JA side minus engine services: grant handling (unknown profile / rows mismatch = refused, new owner epoch or
// K2 host epoch = a fresh READY brain), rank-ordered stepping (HEAVY priority asks first), intent + strike assembly,
// verdict bookkeeping. kja_creature_CREATURE02_v001.inl only adds traces, the player's collider and the proxy body.
struct Encounter{
    bool playfix12v_rancor=false; // local policy choice, never a shared wire field
    const Table* T=nullptr;Brain brain[KJA_CR_SLOTS];bool live[KJA_CR_SLOTS]{};Coordinator co;kja_cr_ja ja{};
    uint32_t host_epoch=0,verdicts_seen=0;uint32_t strikes_sent=0,verdicts_read=0,resets=0,refused=0;
    TankShotViews tank_views[KJA_CR_SLOTS]{};
    uint32_t vcount[32]{};const TrackSet* tracks[KJA_CR_P_COUNT]{};
    uint32_t klor_target=0,klor_target_gen=0;float klor_base_angle=0;
    void init(const Table* t,uint32_t session){T=t;ja=kja_cr_ja{};ja.producer_session=session?session:1u;co=Coordinator{};co.configure(t->g);
        for(auto& l:live)l=false;host_epoch=0;verdicts_seen=0;}
    void drop(int i){if(live[i]){co.release(i);live[i]=false;}ja.intents[i]=kja_cr_intent{};}
    void reset_all(){for(int i=0;i<int(KJA_CR_SLOTS);++i)drop(i);co.reset();++resets;}
    static void to_intent(const Brain& b,const StepOut& o,kja_cr_intent& in){
        in.object_id=b.id;in.generation=b.generation;in.owner_epoch=b.owner_epoch;in.loco_state=uint16_t(o.loco);in.attack_state=uint16_t(o.att);
        in.attack_id=uint16_t(o.attack<0?0xffff:o.attack);
        // Protocol v2. Zero means no execution; delay is an integer ms table variant.
        in.reserved16=uint16_t(b.x.a>=0?b.x.seg+1:0);
        in.reserved[0]=uint32_t(std::max(0.f,b.x.D)*1000.f+.5f);
        in.flags=uint16_t((o.red?KJA_CR_IF_RED:0)|(o.open?KJA_CR_IF_OPEN:0)|KJA_CR_IF_TRANSFORM|KJA_CR_IF_BRAIN|(o.loop?KJA_CR_IF_LOOP:0)|(o.stop_clip?KJA_CR_IF_STOP_CLIP:0));
        in.feet=kja_vec3{o.feet.x,o.feet.y,o.feet.z};in.yaw=o.yaw;in.speed_cms=uint16_t(clampf(o.speed*100.f,0,65535));
        in.clip_id=o.clip_id;in.clip_seq=o.clip_seq;in.clip_ms=o.clip_ms;in.reserve_seq=o.reserve_seq;in.reserve_tokens=o.reserve_tokens;
        in.reserve_cancel=o.reserve_cancel?1:0;
        for(int k=0;k<int(KJA_CR_CUES);++k){kja_cr_cue& q=in.cues[k];const CueOut& c=o.cue[k];q=kja_cr_cue{};if(!c.seq)continue;
            q.cue_seq=c.seq;q.kind=c.kind;q.mode=c.mode;q.fwd_cm=c.fwd_cm;q.dur_ms=c.dur_ms;
            if(c.kind==KJA_CR_CK_SOUND)q.sound_id=c.index;else q.vfx_id=c.index;}
        in.special_seq=o.special_seq;in.special_kind=o.special_seq?1:0;in.special_ticks=o.special_ticks;
    }
    // One step of every live creature. k2 is the latest K2 block copy (seqlock read); `player` is the JA-measured target
    // (id/generation from K2). Returns the number of strikes emitted.
    int step(const kja_cr_k2& k2,bool k2_fresh,float dt,bool paused,Target player,Services& svc,uint64_t qpc){
        for(auto& views:tank_views)views=TankShotViews{};
        ja.version=KJA_CR_VERSION;ja.caps=KJA_CR_CAPS_V001;ja.rows_hash=T?T->hash:0u;ja.qpc=qpc;++ja.ja_frame;ja.flags=KJA_CR_J_ACTIVE;
        // K2 silent (hitch, focus loss, autosave, a stale npc mapping): HOLD. Brains keep their identity and state but no
        // simulation time passes and nothing new is emitted (S1/S2); a load shows up as a new host epoch (S3) when K2 returns.
        if(!k2_fresh){for(int i=0;i<int(KJA_CR_SLOTS);++i)if(live[i])ja.intents[i].flags&=uint16_t(~(KJA_CR_IF_RED|KJA_CR_IF_OPEN));return 0;}
        const bool peer=kja_cr_peer_ok(k2.version,k2.caps);
        const bool rows=peer&&T&&k2.rows_hash==T->hash;
        if(peer&&!rows)ja.flags|=KJA_CR_J_ROWS_REFUSED;
        if(rows&&host_epoch&&k2.host_epoch!=host_epoch)reset_all();   // load: brain state is never saved (S3)
        if(rows)host_epoch=k2.host_epoch;
        player.id=k2.player_id;player.generation=k2.player_generation;
        ja.refused_slots=0;co.alpha_present=false;
        for(int i=0;i<int(KJA_CR_SLOTS);++i){const kja_cr_grant& g=k2.grants[i];
            const bool granted=g.object_id&&(g.state==KJA_CR_G_ARMED||g.state==KJA_CR_G_ACQUIRED)&&!(g.flags&KJA_CR_GF_NATIVE_FALLBACK);
            if(!rows||!granted){if(live[i])drop(i);continue;}
            const int cr=kja_cr_profile_known(g.profile_id)?T->find_profile(g.profile_id):-1;
            if(cr<0||g.rows_hash!=T->hash||g.model_hash!=T->cr[size_t(cr)].model_hash){ja.refused_slots|=1u<<i;++refused;if(live[i])drop(i);continue;} // P14
            Brain& b=brain[i];
            if(!live[i]||b.id!=g.object_id||b.owner_epoch!=g.owner_epoch||b.generation!=g.generation){
                if(live[i])co.release(i);
                b.init(T,cr,i,g.object_id,g.generation,g.owner_epoch,V3{g.feet.x,g.feet.y,g.feet.z},g.yaw,g.difficulty,g.seed,g.slot_kind);live[i]=true;}
            if(T->cr[size_t(cr)].pack==2)co.alpha_present=true;
        }
        if(T->g.klor01){
            if(klor_target!=player.id||klor_target_gen!=player.generation){co.klor=kja_klor::Pack{};
                klor_target=player.id;klor_target_gen=player.generation;}
            // Identity replacement is a new cohort, never an inherited death count.
            for(int i=0;i<int(KJA_CR_SLOTS);++i)if(live[i]&&brain[i].profile==KJA_CR_P_KLORSLUG&&co.klor.m[i].id&&
                (co.klor.m[i].id!=brain[i].id||co.klor.m[i].generation!=brain[i].generation||co.klor.m[i].epoch!=brain[i].owner_epoch))co.klor=kja_klor::Pack{};
            co.klor.begin(dt,paused||(k2.flags&KJA_CR_K_PAUSED));
            int count=0;for(int i=0;i<int(KJA_CR_SLOTS);++i)count+=live[i]&&brain[i].profile==KJA_CR_P_KLORSLUG;
            const int sectors=std::max(count,co.klor.initial);
            for(int i=0;i<int(KJA_CR_SLOTS);++i){const kja_cr_ack& ack=k2.acks[i];
                if(ack.creature_status&KJA_CR_ST_DEAD)co.klor.death(i,ack.owner_epoch);
                if(!live[i]||brain[i].profile!=KJA_CR_P_KLORSLUG||(k2.grants[i].flags&kja_tame::TargetOverride))continue;
                Brain& b=brain[i];if(b.C().pack!=1)continue;
                const V3 radial=b.feet-player.col.feet;const float d=len2d(radial);
                if(co.klor.initial==0&&co.klor.ordinal(i)==0)klor_base_angle=std::atan2(radial.y,radial.x);
                const float dx=d>.001f?radial.x/d:1.f,dy=d>.001f?radial.y/d:0.f;
                float reach=0;for(int a:b.C().attacks)if(T->at[size_t(a)].enabled)reach=std::max(reach,T->at[size_t(a)].rmax);
                const float angle=klor_base_angle+2*PI*co.klor.ordinal(i)/float(std::max(1,sectors));
                const bool ready=player.valid&&player.reachable&&k2.grants[i].state==KJA_CR_G_ARMED&&
                    ack.owner_epoch==b.owner_epoch&&!(ack.creature_status&(KJA_CR_ST_FREEZE|KJA_CR_ST_CONFUSION|KJA_CR_ST_DEAD))&&
                    b.x.a<0&&b.pending<0&&b.clock()>=b.rest_until&&d<=reach+2*b.C().hull_r&&
                    dx*std::cos(angle)+dy*std::sin(angle)>.7071067f;
                co.klor.observe(i,b.id,b.generation,b.owner_epoch,ack.damage_seq,ready,dx,dy);
            }
            co.klor.end();
        }
        int order[KJA_CR_SLOTS];int n=0;for(int i=0;i<int(KJA_CR_SLOTS);++i)if(live[i])order[n++]=i;
        std::sort(order,order+n,[&](int a,int b){const int ra=brain[a].C().heavy_rank,rb=brain[b].C().heavy_rank;return ra!=rb?ra<rb:a<b;});
        int sent=0;
        for(int k=0;k<n;++k){const int i=order[k];Brain& b=brain[i];const kja_cr_grant& g=k2.grants[i];
            StepIn in;in.v105_ai=svc.v105_ai;in.v105_red=svc.v105_red;in.dt=dt;in.paused=paused||(k2.flags&KJA_CR_K_PAUSED);in.ack=k2.acks[i];in.ack_fresh=k2_fresh&&k2.acks[i].owner_epoch==b.owner_epoch;
            in.poise_scale=svc.poise_scale;
            in.creature_knockdown=svc.creature_knockdown;
            in.scripted_target=(g.flags&kja_tame::TargetOverride)!=0;
            in.armed=g.state==KJA_CR_G_ARMED;in.rider=svc.rider&&svc.rider(svc.ctx,i);
            in.playfix12v_rancor=playfix12v_rancor;in.rancor_commit_window=(g.flags&RANCORSCOOP_LEGACY)==0;in.oberon_tracking=(g.flags&kja_og::TrackingOff)==0;
            in.tgt=player;
            if(g.flags&kja_tame::TargetOverride){
                const auto t=kja_tame::decode(g);in.tgt=Target{};
                if(t.valid){
                    if(t.id==k2.player_id)in.tgt=player;
                    else {in.tgt.col.feet=V3{t.x,t.y,t.z};in.tgt.col.radius=t.radius;in.tgt.col.height=t.height;
                        in.tgt.floor_z=svc.floor?svc.floor(svc.ctx,in.tgt.col.feet):t.z-100.f;
                        in.tgt.col.above_floor=std::max(0.f,t.z-in.tgt.floor_z);in.tgt.airborne=in.tgt.col.above_floor>GROUNDED_M;}
                    in.tgt.id=t.id;in.tgt.generation=t.generation;in.tgt.valid=true;in.tgt.follow_only=t.follow;
                }
            }
            in.klor_member=T->g.klor01&&co.klor.m[i].present&&!(g.flags&kja_tame::TargetOverride);
            if(in.klor_member){in.klor_retreat=co.klor.retreating();
                in.klor_angle=klor_base_angle+2*PI*co.klor.ordinal(i)/float(std::max(1,co.klor.initial));
                for(int j=0;j<int(KJA_CR_SLOTS);++j)b.klor_peer[j]=brain[j].feet;}
            if(svc.on_screen)in.tgt.on_screen=svc.on_screen(svc.ctx,b.feet);
            if(b.C().tank()&&in.tgt.valid&&svc.los){
                const V3 origin=b.feet+V3{0,0,2.15f};
                const V3 chest=in.tgt.col.feet+V3{0,0,in.tgt.col.height*.52f};
                in.tgt.covered=!svc.los(svc.ctx,origin,chest);++svc.trace_calls;
            }
            in.tracks=tracks[b.profile<KJA_CR_P_COUNT?b.profile:0];
            const StepOut o=b.step(in,svc,co);to_intent(b,o,ja.intents[i]);
            const bool may_strike=g.state==KJA_CR_G_ARMED&&!(g.flags&KJA_CR_GF_PHASE_ONLY);
            if(may_strike&&!in.paused)tank_views[i]=o.tank_views;
            for(int s=0;s<o.nstrike;++s){const StrikeOut& so=o.strike[s];if(!so.valid||!may_strike)continue;
                kja_cr_strike& st=ja.strikes[(ja.strike_head+1)%KJA_CR_STRIKES];st=kja_cr_strike{};
                st.seq=++ja.strike_head;st.producer_session=ja.producer_session;st.host_epoch=k2.host_epoch;st.attacker=b.id;
                st.attacker_generation=b.generation;st.owner_epoch=b.owner_epoch;st.target=in.tgt.id;st.target_generation=in.tgt.generation;
                st.token=so.token;st.sequence_id=so.sequence_id;st.profile_id=b.profile;st.clip_id=so.clip_id;st.attack_id=uint16_t(so.attack_id<0?0xffff:so.attack_id);
                st.beat=uint8_t(so.beat);st.slot=uint8_t(i);st.clip_seq=so.clip_seq;st.phase_ms=so.phase_ms;st.phase_seq=so.phase_seq;
                st.contact=kja_vec3{so.contact.x,so.contact.y,so.contact.z};st.expected_item=k2.acks[i].item_id;st.item_revision=k2.acks[i].item_revision;
                st.dc=so.dc;st.effect_kind=so.kind;st.fx_ms=so.fx_ms;st.flags=so.flags;st.qpc=qpc;++sent;++strikes_sent;}
        }
        if(k2_fresh)for(uint32_t q=verdicts_seen+1;q<=k2.verdict_head&&q-verdicts_seen<=KJA_CR_VERDICTS;++q){
            const kja_cr_verdict& v=k2.verdicts[q%KJA_CR_VERDICTS];if(v.ordinal!=q)continue;++verdicts_read;++vcount[v.status&31];}
        if(k2_fresh&&k2.verdict_head>=verdicts_seen)verdicts_seen=k2.verdict_head;
        ja.verdict_seen=verdicts_seen;
        return sent;
    }
};

// ===================================================================================================== contract checker
// Roster contracts (FINAL_SPECS C2/C3 + the delayed-lunge cue): red onset -> earliest contact >= 1.00 s (charges: the
// earliest contact at min range from the plow front and the acceleration), every beat's lock >= 0.30 s before its
// active window, rings/lines grounded only, delayed-lunge sound cue >= 0.70 s before contact, <= 3 cone ticks, special
// cooldown >= 8 s, v1 rows on native clip lengths (no @ms), and an authored v2 hook name on every attack row.
inline std::vector<std::string> check_contract(const Table& t){
    std::vector<std::string> bad;char buf[256];
    for(const Attack& A:t.at){
        if(t.g.souls04&&(!A.enabled||A.stage!=1))continue; // parsed but unarmed asset dependencies
        const std::string row="attack."+A.creature+"."+A.id;
        float Dmin=0;bool hasD=A.nd[0]>0||A.nd[1]>0;if(hasD){Dmin=1e9f;for(int g=0;g<2;++g)for(int i=0;i<A.nd[g];++i)Dmin=std::min(Dmin,A.d_val[g][i]);}
        for(int b=0;b<A.nbeat;++b){const float gap=A.beat[b].a0.at(Dmin)-A.beat[b].lock.at(Dmin);
            if(gap<LOCK_MIN_S-1e-4f){std::snprintf(buf,sizeof buf,"%s: beat %d lock->active %.3f s < 0.30",row.c_str(),b+1,gap);bad.push_back(buf);}
            for(int v=0;v<A.beat[b].nvol;++v){const Volume& V=A.beat[b].vol[v];
                if(V.grounded()&&V.hi>GROUNDED_M+1e-6f){bad.push_back(row+": ring/line must be grounded only");}}}
        if(A.red){float first=A.beat[0].a0.at(Dmin);
            if(A.kind==Kind::Cone&&A.nticks){first=1e9f;for(int i=0;i<A.nticks;++i)first=std::min(first,A.tick[i].at(Dmin));}
            if(A.kind==Kind::Charge){float launch=0;for(int i=0;i<A.nseg;++i){if(A.seg[i].loop)break;launch+=A.seg[i].has_cut?A.seg[i].cut.at(Dmin):0.f;}
                float front=0;for(int v=0;v<A.beat[0].nvol;++v)if(A.beat[0].vol[v].shape==Shape::Box)front=std::max(front,A.beat[0].vol[v].y1);
                const float d=std::max(0.f,A.min_range-front),vmax=t.cr[size_t(A.cr)].charge,acc=std::max(.05f,A.accel_s);
                const float ramp=.5f*vmax*acc;const float tt=d<=ramp?std::sqrt(2.f*d*acc/vmax):acc+(d-ramp)/vmax;first=std::max(first,launch+tt);}
            const float gap=first-A.red_on.at(Dmin);
            if(gap<RED_MIN_S-1e-4f){std::snprintf(buf,sizeof buf,"%s: red onset->contact %.3f s < 1.00",row.c_str(),gap);bad.push_back(buf);}}
        if(hasD){for(int i=0;i<A.ncue;++i)if(A.cue[i].kind==KJA_CR_CK_SOUND){const float gap=A.beat[0].a0.at(Dmin)-A.cue[i].t.at(Dmin);
            if(gap>0&&gap<CUE_MIN_S-1e-4f){std::snprintf(buf,sizeof buf,"%s: delayed-lunge cue->contact %.3f s < 0.70",row.c_str(),gap);bad.push_back(buf);}break;}}
        if(A.nticks>MAX_TICK)bad.push_back(row+": more than 3 ticks");
        if(A.kind==Kind::Cone&&A.cooldown<8.f-1e-4f)bad.push_back(row+": special cooldown < 8 s");
        if(A.kind==Kind::Cone){ // director exception (ichor): <= 3 ticks, all inside the active window, cast before the first tick
            if(A.nticks<1)bad.push_back(row+": cone without ticks");if(A.ticket!=Tk::Special)bad.push_back(row+": cone must hold the special ticket");
            for(int i=0;i<A.nticks;++i){const float tt=A.tick[i].at(Dmin);if(tt<A.beat[0].a0.at(Dmin)-1e-4f||tt>A.beat[0].a1.at(Dmin)+1e-4f)bad.push_back(row+": tick outside the active window");
                if(A.has_cast&&A.cast_at.at(Dmin)>tt+1e-4f)bad.push_back(row+": cast_at after a tick");}}
        if(A.stage==1)for(int i=0;i<A.nseg;++i)if(A.seg[i].ms&&!A.seg[i].loop)bad.push_back(row+": v1 attack segment with a non-native duration");
        if(t.g.souls01){
            if(!t.g.souls04&&(A.nbeat!=1||hasD||A.kind!=Kind::Melee))bad.push_back(row+": SOULS01 v001 supports one non-delayed melee window");
            if(t.g.souls04&&(A.kind!=Kind::Melee&&A.kind!=Kind::Charge))bad.push_back(row+": SOULS04 supports melee/charge native damage only");
            if(!A.red&&(A.souls_damage_milli!=1000||A.souls_knockdown_ms))bad.push_back(row+": normal attacks retain K2 damage and d20");
            if(A.red){const float flash=A.red_off.base-A.red_on.base;
                if(std::fabs(A.red_on.base)>1e-5f||flash<.5f||flash>.8f)bad.push_back(row+": RED onset/flash must be 0 and 0.5..0.8 s");
                if(!A.ncue||A.cue[0].kind!=KJA_CR_CK_SOUND||A.cue[0].t.base!=0)bad.push_back(row+": RED requires sound at windup start");}
        }
        if(A.authored.empty())bad.push_back(row+": missing authored= v2 clip hook");
        if(A.tempo_cost<A.nbeat)bad.push_back(row+": tempo_cost < beats");
    }
    return bad;
}
} // namespace kja_cr02
