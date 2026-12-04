#pragma once
// HEAT01 v001 (Claude 2026-10-09, director Oct 9 20:30/20:35: "balancing to heavy repeater blasters for their fire rate, like an
// overheat system" + "the heavy repeaters seem to be missing way too much"). Pure C++14: no Windows, no JA, no K2; shared by the
// JA x64 game DLL (fire gate, bloom, bolt speed, K2 hull, NPC discipline: the STATUS writer), the K2 Win32 bridge (keys, TEMPO
// burst, d20 family, verdict echo, HUD arc: the CFG writer) and tests_HEAT01_v001.cpp.
//
// Design: research/heat01_v001 (design markdown in the workflow output). Per 100 live arena heavy shots (MEASURED v016): 67 JA
// physical misses, 30 TEMPO01 rate-defended contacts shown as MISS, 1 d20 miss, 1.5 hits. HEAT01 keeps K2's d20 as the only
// random hit decision and fixes the JA side: tight cool-barrel spread that blooms with heat, faster player bolts, a K2-sized hull
// on owned transform_only stand-in bodies, a 3-deep TEMPO bank for heat families, verdict echo instead of MISS text for
// unbudgeted contacts, and the Normal d20 family for repeater/heavy LMB. Sustained spray is limited by heat (cadence stretch,
// overheat lockout). NPCs use the same per-shot heat (disciplined vent at 70, or reckless lockout at 100).
//
// Transport: mapping KJA_HEAT_NAME (+ "." KJA_TEST_SHM_SUFFIX in tests), 896 bytes, two single-writer seqlocked blocks on
// separate 64-byte lines: cfg (K2 writes every bridge frame) and status (JA writes every JA frame). No existing ABI changes
// (kja_blaster::State, kja_ja_block.reserved, ENEMY01 grants untouched). A JA build without HEAT01 never opens it; a bridge
// without HEAT01 never writes cfg, so JA sees no fresh cfg and runs v016 exactly. [kja] heat01=0 publishes flags=0 (same).
#include "kja_equipment_v001.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <atomic>

#define KJA_HEAT_NAME "Local\\EGTEST01_v002.KotorJABridge.heat.HEAT01.v1"

namespace kja_heat {
constexpr uint32_t Magic=0x31305448u;   // bytes 'H','T','0','1'
constexpr uint32_t Version=1u;
constexpr float StockSpreadDeg=1.4f;    // JA weapons.h REPEATER_SPREAD (v016 player and non-trooper NPC spread)
constexpr float StockBoltUps=1600.f;    // JA weapons.h REPEATER_VELOCITY
constexpr float WarnHeat=85.f,WarmHeat=60.f;
constexpr int DryClickMs=250;           // dry-fire click at most once per 250 ms
constexpr uint32_t CfgStaleMs=1000;     // JA ignores a cfg older than this (bridge gone -> v016 behaviour)

enum Fam : uint32_t { FamNone=0u, FamHeavy=1u, FamRepeater=2u, FamCount=3u };
inline const char* fam_name(uint32_t f){return f==FamHeavy?"heavy":f==FamRepeater?"repeater":"none";}
// K2 weapon class -> heat family: baseitems 24 Heavy_Repeater -> KJA_W_HEAVY, 23 Repeating_Blaster -> KJA_W_REPEATER
// (kja_equipment_v001.h kja_weapon_class). Pistols, rifles, sniper/disruptor: no heat (350-600 ms native fireTime).
inline uint32_t family_of(uint32_t weapon_class){
    return weapon_class==KJA_W_HEAVY?FamHeavy:weapon_class==KJA_W_REPEATER?FamRepeater:FamNone;
}
enum Flag : uint32_t {
    F_ENABLED=1u<<0,      // [kja] heat01 master switch (0 = every other bit ignored)
    F_FIRE=1u<<1,         // heat01_fire: cadence stretch + overheat lockout (player)
    F_BLOOM=1u<<2,        // heat01_bloom: heat-driven spread replaces REPEATER_SPREAD
    F_RAPID_HEAT=1u<<3,   // heat01_rapid_heat: Rapid Shot tiers cut heat per shot
    F_K2_HULL=1u<<4,      // heat01_k2_hull: player bolts vs owned transform_only bodies use the K2 radius/height box
    F_NPC=1u<<5,          // heat01_npc: NPC heat (AIDROID02/ENEMYAI05 fire owners + stock-trooper ShootThink)
    F_NPC_SPREAD=1u<<6,   // heat01_npc_spread: unified owned-NPC spread formula
    F_NPC_DEFLECT=1u<<7,  // heat01_npc_deflect: heat-family player bolts skip BLASTER01's JA pre-roll deflect on NPCs
    F_PAUSE_WEAPON=1u<<8, // heat01_pause_weapon: stale KJA_W_HEAVY fallback = WP_REPEATER (not WP_ROCKET_LAUNCHER)
    F_LOG=1u<<9,          // heat01_log: HEAT01 lines on both sides
    F_VENT=1u<<10,        // heat01_vent: optional active vent key
    F_WARN_SOUND=1u<<11,  // heat01_warn_sound: one warning cue per cycle at heat 85
    F_RECKLESS_HEAVY=1u<<12, // [heat.npc] reckless_heavy_brain: ENEMYAI05 HEAVY brains fire to the lockout
    F_HUD=1u<<13          // heat01_hud > 0 (K2 side only; JA ignores)
};
constexpr uint32_t DefaultFlags=F_ENABLED|F_FIRE|F_BLOOM|F_RAPID_HEAT|F_K2_HULL|F_NPC|F_NPC_SPREAD|F_NPC_DEFLECT|F_PAUSE_WEAPON|
    F_LOG|F_WARN_SOUND|F_RECKLESS_HEAVY|F_HUD;

#pragma pack(push,8)
struct FamCfg {                 // 80 bytes; fixed point so x86 and x64 read identical numbers
    int32_t heat_per_shot_x100; //  0 300 = 3.0 heat per shot (0 = family has no heat)
    int32_t cool_delay_ms;      //  4 300: no cooling until this long after the last shot
    int32_t cool_per_s_x100;    //  8 6000 = 60 heat per second
    int32_t overheat_x100;      // 12 10000
    int32_t resume_x100;        // 16 3000: heat when the lockout ends
    int32_t lockout_ms;         // 20 2000
    int32_t stretch_from_x100;  // 24 5000: cadence stretch starts here
    int32_t stretch_pct;        // 28 60: interval x (1 + 0.60 at heat 100)
    int32_t spread_min_cdeg;    // 32 25 = 0.25 deg
    int32_t spread_max_cdeg;    // 36 180
    int32_t spread_exp_x100;    // 40 200: spread = min + (max - min) * (h/100)^exp
    int32_t alt_pct;            // 44 150: RMB (Power Blast family) heat per shot
    int32_t rapid_pct[3];       // 48 85 75 65: Rapid Shot / Improved / Master heat per shot
    int32_t brace_pct;          // 60 75: spread max while crouched and still
    int32_t bolt_speed_pct;     // 64 190: player bolt speed (REPEATER_VELOCITY x pct)
    int32_t base_fire_ms;       // 68 50 (JA weaponData fireTime; informational, JA uses its own table)
    int32_t reserved[2];        // 72
};
struct NpcCfg {                 // 64 bytes
    int32_t vent_at_x100;       //  0 7000: disciplined NPC vents here
    int32_t vent_ms;            //  4 1600: no fire, heat drains to 0
    int32_t reckless_lock_ms;   //  8 2000
    int32_t reckless_resume_x100; // 12 3000
    int32_t burst_shots;        // 16 10: stock-trooper ShootThink override burst
    int32_t burst_gap_ms;       // 20 400
    int32_t spread_min_base_cdeg;    // 24 25: s_min(aim) = base + (5 - min(aim,5)) * per_aim
    int32_t spread_min_per_aim_cdeg; // 28 20
    int32_t spread_max_cdeg;    // 32 180
    int32_t bolt_speed_pct;     // 36 100 (NPC bolts stay dodgeable)
    int32_t gap_stretch_pct;    // 40 50: ENEMYAI05 per-shot gap x (1 + 0.5 h/100)
    int32_t reserved[5];        // 44
};
struct Cfg {                    // K2 writes (seqlock). 384 bytes
    volatile uint32_t seq;      //   0
    uint32_t host_epoch;        //   4 = combat v4 host_epoch (diagnostic; JA does not require it)
    uint64_t qpc;               //   8 QueryPerformanceCounter at publish
    uint32_t flags;             //  16 Flag bits; 0 = HEAT01 off (v016)
    uint32_t player_rapid_tier; //  20 0 none, 1 Rapid Shot (feat 30), 2 Improved (92), 3 Master (26)
    uint32_t player_family;     //  24 family of the player's equipped ranged weapon (diagnostic)
    uint32_t hud_mode;          //  28 heat01_hud 0/1/2
    int32_t  assist_u;          //  32 heat01_assist_u: hull padding (JA units) for the first 3 bolts of a cool burst
    uint32_t vent_presses;      //  36 ++ per vent key press (heat01_vent=1); JA acts on the delta
    uint32_t echo_ms;           //  40 heat01_echo_ms (diagnostic)
    uint32_t reserved0;         //  44
    FamCfg   fam[FamCount];     //  48 index 0 unused (all zero)
    NpcCfg   npc;               // 288
    uint32_t reserved[8];       // 352
};
enum EventKind : uint32_t { EV_NONE=0u, EV_OVERHEAT=1u, EV_VENT=2u, EV_NPC_VENT=3u, EV_NPC_LOCK=4u, EV_DRY=5u, EV_WARN=6u,
    EV_RESUME=7u };
inline const char* event_name(uint32_t k){
    static const char* n[]={"none","overheat","vent","npc_vent","npc_lock","dry","warn","resume"};return k<8u?n[k]:"?";
}
struct Event {                  // 40 bytes. JA -> K2 cue (K2 plays the visual at `point`; JA plays the sound)
    uint32_t seq;               //  0 = status.event_head when written (0 = empty)
    uint32_t kind;              //  4 EventKind
    uint32_t k2_id;             //  8 K2 object of the actor (player id or owned NPC id), 0x7f000000 unknown
    uint32_t fam;               // 12
    float    point[3];          // 16 K2 metres (JA units / units_per_metre), muzzle of the actor
    int32_t  heat_x100;         // 28
    int32_t  value_ms;          // 32 lockout/vent length
    int32_t  entity;            // 36 JA entity number (diagnostic)
};
constexpr unsigned EventRing=8u;
enum State : uint32_t { S_NONE=0u, S_COOL=1u, S_WARM=2u, S_HOT=3u, S_LOCKED=4u, S_VENTING=5u };
inline const char* state_name(uint32_t s){static const char* n[]={"none","cool","warm","hot","locked","venting"};return s<6u?n[s]:"?";}
struct Status {                 // JA writes (seqlock). 448 bytes
    volatile uint32_t seq;      //   0
    uint32_t frame;             //   4 JA level.time (ms)
    uint64_t qpc;               //   8
    uint32_t fam;               //  16 family of the drawn player weapon (0 = no heat weapon drawn)
    uint32_t state;             //  20 State
    int32_t  heat_x100;         //  24 0..10000
    int32_t  lockout_remaining_ms; // 28
    int32_t  lockout_ms;        //  32
    uint32_t shots_in_pull;     //  36
    int32_t  spread_cdeg;       //  40 spread of the next shot (centi-degrees)
    uint32_t shots_total;       //  44 player heat-family shots since JA start
    uint32_t overheats;         //  48
    uint32_t dry_fires;         //  52
    int32_t  heat_max_x100;     //  56 since the last status window reset by K2 (monotonic max; K2 diffs)
    uint32_t locked_ms_total;   //  60
    uint32_t event_head;        //  64 last Event.seq written
    uint32_t npc_vents;         //  68
    uint32_t npc_locks;         //  72
    uint32_t pulls;             //  76
    uint32_t vents;             //  80 player active vents
    uint32_t npc_shots;         //  84
    uint32_t flags_seen;        //  88 cfg flags JA acted on this frame (0 = cfg missing/stale/off)
    uint32_t reserved0;         //  92
    Event    events[EventRing]; //  96
    uint32_t reserved[8];       // 416
};
struct Shared {                 // 896 bytes
    uint32_t magic,version,bytes;uint32_t reserved[13]; // 0
    Cfg cfg;                    //  64
    Status status;              // 448
};
#pragma pack(pop)
static_assert(sizeof(FamCfg)==80&&sizeof(NpcCfg)==64&&sizeof(Event)==40,"HEAT01 record ABI");
static_assert(sizeof(Cfg)==384&&offsetof(Cfg,qpc)==8&&offsetof(Cfg,fam)==48&&offsetof(Cfg,npc)==288,"HEAT01 cfg ABI");
static_assert(sizeof(Status)==448&&offsetof(Status,qpc)==8&&offsetof(Status,events)==96,"HEAT01 status ABI");
static_assert(sizeof(Shared)==896&&offsetof(Shared,cfg)==64&&offsetof(Shared,status)==448,"HEAT01 mapping ABI");
static_assert(offsetof(Shared,cfg)%64==0&&offsetof(Shared,status)%64==0,"HEAT01 blocks on separate cache lines");

// ---- seqlock (single writer per block; same protocol as kja_mapping.h publish/read) --------------------------------------
template<class T> inline void write_block(T& dst,const T& src){
    uint32_t s=dst.seq;if(s&1u)++s;                     // recover an odd sequence left by a terminated writer
    dst.seq=s+1u;std::atomic_thread_fence(std::memory_order_seq_cst);
    std::memcpy(reinterpret_cast<char*>(&dst)+4,reinterpret_cast<const char*>(&src)+4,sizeof(T)-4);
    std::atomic_thread_fence(std::memory_order_seq_cst);dst.seq=s+2u;
}
template<class T> inline bool read_block(const T& src,T& out){
    for(int i=0;i<16;++i){
        const uint32_t s=src.seq;std::atomic_thread_fence(std::memory_order_seq_cst);
        if(s&1u)continue;
        std::memcpy(static_cast<void*>(&out),reinterpret_cast<const void*>(&src),sizeof(T));
        std::atomic_thread_fence(std::memory_order_seq_cst);
        if(s==src.seq){out.seq=s;return true;}
    }
    return false;
}

// ---- defaults (design tuning table A) ---------------------------------------------------------------------------------
inline FamCfg default_family(uint32_t fam){
    FamCfg c{};if(fam!=FamHeavy&&fam!=FamRepeater)return c;
    c.heat_per_shot_x100=fam==FamHeavy?300:200;c.cool_delay_ms=300;c.cool_per_s_x100=6000;c.overheat_x100=10000;
    c.resume_x100=3000;c.lockout_ms=fam==FamHeavy?2000:1500;c.stretch_from_x100=5000;c.stretch_pct=60;
    c.spread_min_cdeg=25;c.spread_max_cdeg=fam==FamHeavy?180:150;c.spread_exp_x100=200;c.alt_pct=150;
    c.rapid_pct[0]=85;c.rapid_pct[1]=75;c.rapid_pct[2]=65;c.brace_pct=75;c.bolt_speed_pct=190;c.base_fire_ms=50;
    return c;
}
inline NpcCfg default_npc(){
    NpcCfg n{};n.vent_at_x100=7000;n.vent_ms=1600;n.reckless_lock_ms=2000;n.reckless_resume_x100=3000;n.burst_shots=10;
    n.burst_gap_ms=400;n.spread_min_base_cdeg=25;n.spread_min_per_aim_cdeg=20;n.spread_max_cdeg=180;n.bolt_speed_pct=100;
    n.gap_stretch_pct=50;return n;
}
inline Cfg default_cfg(){
    Cfg c{};c.flags=DefaultFlags;c.hud_mode=1;c.echo_ms=2000;
    c.fam[FamHeavy]=default_family(FamHeavy);c.fam[FamRepeater]=default_family(FamRepeater);c.npc=default_npc();return c;
}
// A JA reader accepts a cfg only from a live bridge: fresh qpc and F_ENABLED. Anything else = v016 behaviour.
inline bool live(const Cfg& c,uint64_t now,uint64_t freq){
    return (c.flags&F_ENABLED)&&c.qpc&&c.qpc<=now&&freq&&(now-c.qpc)<=freq*CfgStaleMs/1000u;
}
inline bool on(const Cfg* c,uint32_t flag){return c&&(c->flags&F_ENABLED)&&(c->flags&flag);}
inline bool has_heat(const Cfg* c,uint32_t fam){
    return c&&(c->flags&F_ENABLED)&&fam>FamNone&&fam<FamCount&&c->fam[fam].heat_per_shot_x100>0&&c->fam[fam].overheat_x100>0;
}

// ---- float view of one family -------------------------------------------------------------------------------------------
struct Tune { float hps=0,cool_delay=300,cool_per_s=60,overheat=100,resume=30,lockout=2000,stretch_from=50,stretch_pct=60,
    s_min=.25f,s_max=1.8f,s_exp=2,alt_mul=1.5f,rapid_mul[3]={.85f,.75f,.65f},brace_mul=.75f,bolt_mul=1.9f; };
inline float clampf(float v,float lo,float hi){return v<lo?lo:v>hi?hi:v;}
inline Tune tune(const FamCfg& c){
    Tune t;t.hps=c.heat_per_shot_x100*.01f;t.cool_delay=float(c.cool_delay_ms);t.cool_per_s=c.cool_per_s_x100*.01f;
    t.overheat=c.overheat_x100>0?c.overheat_x100*.01f:100.f;t.resume=clampf(c.resume_x100*.01f,0.f,t.overheat);
    t.lockout=float(c.lockout_ms>0?c.lockout_ms:1);t.stretch_from=clampf(c.stretch_from_x100*.01f,0.f,99.f);
    t.stretch_pct=float(c.stretch_pct);t.s_min=c.spread_min_cdeg*.01f;t.s_max=c.spread_max_cdeg*.01f;if(t.s_max<t.s_min)t.s_max=t.s_min;
    t.s_exp=c.spread_exp_x100>0?c.spread_exp_x100*.01f:1.f;t.alt_mul=c.alt_pct*.01f;
    for(int i=0;i<3;++i)t.rapid_mul[i]=c.rapid_pct[i]*.01f;t.brace_mul=c.brace_pct>0?c.brace_pct*.01f:1.f;
    t.bolt_mul=c.bolt_speed_pct>0?c.bolt_speed_pct*.01f:1.f;return t;
}
// Fire interval: base x (1 + stretch_pct/100 x max(0, h - from) / (100 - from)) -> 50 ms up to 80 ms at heat 100.
inline float interval_ms(const Tune& t,float base_ms,float heat){
    float s=0.f;if(heat>t.stretch_from)s=(heat-t.stretch_from)/(100.f-t.stretch_from)*t.stretch_pct*.01f;
    return base_ms*(1.f+s);
}
// Bloom: s_min + (s_max - s_min) x (h/100)^exp; crouched and still: s_max x brace.
inline float spread_deg(const Tune& t,float heat,bool braced){
    const float smax=t.s_max*(braced?t.brace_mul:1.f);const float lo=t.s_min<smax?t.s_min:smax;
    return lo+(smax-lo)*std::pow(clampf(heat,0.f,100.f)/100.f,t.s_exp);
}
inline float heat_mul(const Tune& t,bool alt,uint32_t rapid_tier,bool rapid_on){
    float m=alt?t.alt_mul:1.f;if(rapid_on&&rapid_tier>=1u&&rapid_tier<=3u)m*=t.rapid_mul[rapid_tier-1u];return m;
}

// Passive cooling over one step: only the part of `msec` that lies beyond cool_delay since the last shot cools (frame-rate
// independent: 8 ms player frames and 100 ms NPC thinks cool the same heat over the same time). Advances since_shot_ms.
// since_shot_ms saturates at IdleMs (a float sentinel like 1e9 would swallow 8 ms steps: 1e9f + 8 == 1e9f).
constexpr float IdleMs=1e6f;
inline float cool(float heat,float& since_shot_ms,const Tune& t,float msec){
    const float prev=since_shot_ms,next=prev+msec;since_shot_ms=next>IdleMs?IdleMs:next;
    if(next<=t.cool_delay)return heat;
    const float ms=prev>=t.cool_delay?msec:next-t.cool_delay;
    heat-=t.cool_per_s*ms*.001f;return heat<0.f?0.f:heat;
}
// ---- player gun (JA PM_Weapon clock: pmove msec, frozen while K2 pauses) --------------------------------------------------
struct Gun {
    float heat=0.f,since_shot_ms=IdleMs,lock_left_ms=0.f,lock_age_ms=0.f,vent_left_ms=0.f,locked_ms=0.f,heat_max=0.f;
    bool locked=false,warned=false,venting=false;
    uint32_t shots=0,shots_in_pull=0,overheats=0,vents=0,dry=0,pulls=0;
};
inline uint32_t state_of(const Gun& g){
    return g.locked?S_LOCKED:g.venting?S_VENTING:g.heat>=WarnHeat?S_HOT:g.heat>=WarmHeat?S_WARM:S_COOL;
}
inline bool can_fire(const Gun& g){return !g.locked&&!g.venting;}
// Advance one frame BEFORE the fire check (model order: lockout drain / cooling, then the trigger).
inline void step(Gun& g,const Tune& t,float msec){
    if(!(msec>0.f))return;
    if(g.locked){
        g.lock_left_ms-=msec;g.lock_age_ms+=msec;g.locked_ms+=msec;
        if(g.lock_left_ms<=0.f){g.locked=false;g.lock_left_ms=0.f;g.heat=t.resume;g.warned=false;g.since_shot_ms=IdleMs;}
        else g.heat=clampf(t.resume+(t.overheat-t.resume)*g.lock_left_ms/t.lockout,t.resume,t.overheat);
        return;
    }
    if(g.venting){
        g.vent_left_ms-=msec;
        if(g.vent_left_ms<=0.f){g.venting=false;g.vent_left_ms=0.f;g.heat=0.f;g.warned=false;g.since_shot_ms=IdleMs;}
        return;
    }
    g.heat=cool(g.heat,g.since_shot_ms,t,msec);
    if(g.heat<50.f)g.warned=false;      // the warning re-arms for the next heat cycle
}
struct Shot { float interval_ms=0.f,spread_deg=0.f,heat_before=0.f;bool overheated=false,warn=false; };
// One accepted shot. Spread and interval use the heat BEFORE this shot (first shot from cold = s_min, base cadence).
// lockout_on=false (heat01_fire=0): heat still builds for the bloom but caps at overheat without a lockout.
inline Shot fire(Gun& g,const Tune& t,float base_ms,bool alt,uint32_t rapid_tier,bool rapid_on,bool braced,bool lockout_on=true){
    Shot s;s.heat_before=g.heat;s.spread_deg=spread_deg(t,g.heat,braced);s.interval_ms=interval_ms(t,base_ms,g.heat);
    g.heat+=t.hps*heat_mul(t,alt,rapid_tier,rapid_on);g.since_shot_ms=0.f;++g.shots;++g.shots_in_pull;
    if(g.heat>g.heat_max)g.heat_max=g.heat;
    if(g.heat>=t.overheat){
        g.heat=t.overheat;
        if(lockout_on){g.locked=true;g.lock_left_ms=t.lockout;g.lock_age_ms=0.f;++g.overheats;s.overheated=true;g.warned=true;}
    }
    if(!s.overheated&&!g.warned&&g.heat>=WarnHeat){g.warned=true;s.warn=true;}
    return s;
}
inline void release(Gun& g){if(g.shots_in_pull){++g.pulls;g.shots_in_pull=0;}}
// Optional active vent (heat01_vent=1). 0 nothing, 1 vent started (0.6 + h/100 s, then heat 0), 2 perfect vent ended the
// lockout (press 500-800 ms after it began; heat = resume), 3 mistimed press during a lockout (+500 ms).
inline int vent_press(Gun& g,const Tune& t){
    if(g.locked){
        if(g.lock_age_ms>=500.f&&g.lock_age_ms<=800.f){g.locked=false;g.lock_left_ms=0.f;g.heat=t.resume;g.since_shot_ms=IdleMs;++g.vents;return 2;}
        g.lock_left_ms+=500.f;return 3;
    }
    if(g.venting||g.heat<20.f)return 0;
    g.venting=true;g.vent_left_ms=(.6f+g.heat/100.f)*1000.f;++g.vents;return 1;
}

// ---- NPC gun (same per-shot heat; level.time clock of the NPC think) -----------------------------------------------------
struct NpcTune { float vent_at=70,vent_ms=1600,lock_ms=2000,resume=30,s_min_base=.25f,s_min_per_aim=.2f,s_max=1.8f,bolt_mul=1,
    gap_stretch=.5f;int burst_shots=10,burst_gap_ms=400; };
inline NpcTune npc_tune(const NpcCfg& n){
    NpcTune t;t.vent_at=n.vent_at_x100>0?n.vent_at_x100*.01f:70.f;t.vent_ms=float(n.vent_ms>0?n.vent_ms:1);
    t.lock_ms=float(n.reckless_lock_ms>0?n.reckless_lock_ms:1);t.resume=n.reckless_resume_x100*.01f;
    t.s_min_base=n.spread_min_base_cdeg*.01f;t.s_min_per_aim=n.spread_min_per_aim_cdeg*.01f;t.s_max=n.spread_max_cdeg*.01f;
    t.bolt_mul=n.bolt_speed_pct>0?n.bolt_speed_pct*.01f:1.f;t.gap_stretch=n.gap_stretch_pct*.01f;
    t.burst_shots=n.burst_shots>0?n.burst_shots:10;t.burst_gap_ms=n.burst_gap_ms>=0?n.burst_gap_ms:400;return t;
}
struct NpcGun {
    float heat=0.f,since_shot_ms=IdleMs,vent_left_ms=0.f,vent_from=0.f,lock_left_ms=0.f,heat_max=0.f;
    bool reckless=false;uint32_t shots=0,vents=0,locks=0,burst=0;
};
enum NpcEvent { NE_NONE=0, NE_VENT=1, NE_LOCK=2 };
inline bool npc_ready(const NpcGun& g){return g.vent_left_ms<=0.f&&g.lock_left_ms<=0.f;}
inline void npc_step(NpcGun& g,const Tune& t,const NpcTune& n,float msec){
    if(!(msec>0.f))return;
    if(g.lock_left_ms>0.f){
        g.lock_left_ms-=msec;
        if(g.lock_left_ms<=0.f){g.lock_left_ms=0.f;g.heat=n.resume;g.since_shot_ms=IdleMs;}
        else g.heat=clampf(n.resume+(t.overheat-n.resume)*g.lock_left_ms/n.lock_ms,n.resume,t.overheat);
        return;
    }
    if(g.vent_left_ms>0.f){
        g.vent_left_ms-=msec;
        if(g.vent_left_ms<=0.f){g.vent_left_ms=0.f;g.heat=0.f;g.since_shot_ms=IdleMs;}
        else g.heat=g.vent_from*g.vent_left_ms/n.vent_ms;
        return;
    }
    g.heat=cool(g.heat,g.since_shot_ms,t,msec);
}
// One NPC shot. Disciplined: vent at vent_at (vent_ms, heat drains to 0). Reckless: lockout at overheat (lock_ms, resume).
inline int npc_fire(NpcGun& g,const Tune& t,const NpcTune& n){
    g.heat+=t.hps;g.since_shot_ms=0.f;++g.shots;if(g.heat>g.heat_max)g.heat_max=g.heat;
    if(g.reckless){
        if(g.heat>=t.overheat){g.heat=t.overheat;g.lock_left_ms=n.lock_ms;++g.locks;g.burst=0;return NE_LOCK;}
    }else if(g.heat>=n.vent_at){g.vent_from=g.heat;g.vent_left_ms=n.vent_ms;++g.vents;g.burst=0;return NE_VENT;}
    return NE_NONE;
}
inline float npc_gap_scale(const NpcGun& g,const NpcTune& n){return 1.f+n.gap_stretch*clampf(g.heat,0.f,100.f)/100.f;}
// Stock humanoid trooper ShootThink override: delay before the next ShootThink after this shot (10-shot bursts at the think
// rate, 400 ms gaps; a vent or lockout holds fire for its length).
inline int npc_trooper_delay(NpcGun& g,const NpcTune& n,int ev){
    if(ev==NE_VENT)return int(n.vent_ms);if(ev==NE_LOCK)return int(n.lock_ms);
    if(++g.burst>=uint32_t(n.burst_shots)){g.burst=0;return n.burst_gap_ms;}
    return 0;
}
// Unified owned-NPC spread: s_min(aim) = base + (5 - min(aim, 5)) x per_aim (aim 5 -> 0.25, aim 2 -> 0.85), same h^exp curve.
inline float npc_spread_deg(const NpcTune& n,const Tune& t,int aim,float heat){
    const int a=aim<0?0:aim>5?5:aim;const float lo=n.s_min_base+float(5-a)*n.s_min_per_aim;const float hi=n.s_max>lo?n.s_max:lo;
    return lo+(hi-lo)*std::pow(clampf(heat,0.f,100.f)/100.f,t.s_exp);
}
// v016 JA spread for comparison (wp_repeater.cpp): troopers 0.7 + (6 - aim) x 0.25, everyone else 1.4.
inline float stock_npc_spread_deg(bool trooper,int aim){return trooper?.7f+float(6-aim)*.25f:StockSpreadDeg;}

// ---- policies the glue calls (cfg == nullptr or flags == 0: the v016 value, byte for byte) --------------------------------
inline float player_spread(const Cfg* c,uint32_t fam,float next_spread){return has_heat(c,fam)&&on(c,F_BLOOM)?next_spread:StockSpreadDeg;}
inline float bolt_speed(const Cfg* c,uint32_t fam,bool player,float stock){
    if(!has_heat(c,fam))return stock;
    const int32_t pct=player?c->fam[fam].bolt_speed_pct:c->npc.bolt_speed_pct;
    return pct>0&&pct<=400?stock*float(pct)*.01f:stock;
}
inline bool hull_on(const Cfg* c,bool player_blaster_bolt){return on(c,F_K2_HULL)&&player_blaster_bolt;}
inline bool npc_on(const Cfg* c,uint32_t fam){return on(c,F_NPC)&&has_heat(c,fam);}
inline bool npc_spread_on(const Cfg* c,uint32_t fam){return on(c,F_NPC_SPREAD)&&has_heat(c,fam);}
// BLASTER01 pre-roll JA deflection: skip it (return true) for a heat-family PLAYER bolt on an NPC saber defender.
inline bool skip_preroll_deflect(const Cfg* c,uint32_t fam,bool player_shot,bool npc_defender){
    return on(c,F_NPC_DEFLECT)&&fam>FamNone&&fam<FamCount&&player_shot&&npc_defender;
}
// KJA_W_HEAVY fallback while the BLASTER01 policy is stale (K2 paused / GUI): v016 = WP_ROCKET_LAUNCHER.
inline int pause_weapon(bool sticky_on,uint32_t weapon_class,int stock,int repeater){
    return sticky_on&&weapon_class==KJA_W_HEAVY?repeater:stock;
}
// TEMPO01 bucket capacity multiplier for one contact (DAMAGE01 v003 `burst` path; refill rate unchanged).
inline uint32_t tempo_burst(bool on_,bool heat_family,bool incoming,uint32_t lethality_burst,uint32_t cap_out,uint32_t cap_in){
    uint32_t b=lethality_burst<1u?1u:lethality_burst>4u?4u:lethality_burst;if(!on_||!heat_family)return b;
    const uint32_t cap=incoming?cap_in:cap_out;if(cap>b)b=cap>4u?4u:cap;return b;
}
// d20 family of repeater/heavy LMB under HEAT01 (BLASTER01 Profile.primary). key -1 = keep kja_blasters.ini.
inline uint32_t primary_family(bool on_,int key,uint32_t weapon_class,uint32_t ini_primary){
    return on_&&key>=0&&key<=3&&family_of(weapon_class)!=FamNone?uint32_t(key):ini_primary;
}
// K2 TLK attack penalty of the owned Rapid Shot tier (feats 30/92/26: -4 / -2 / 0); no tier = family 1 falls back to Normal.
inline int rapid_attack_penalty(uint32_t tier){static const int p[4]={0,4,2,0};return tier<4u?p[tier]:0;}
inline uint32_t rapid_tier_of(bool rapid,bool improved,bool master){return master?3u:improved?2u:rapid?1u:0u;}

// ---- verdict echo (unbudgeted contacts of heat families never show MISS text) ---------------------------------------------
enum Present : uint32_t { P_NATIVE=0u, P_ECHO_HIT=1u, P_ECHO_MISS=2u, P_GLANCE=3u, P_BLOCK=4u };
inline const char* present_name(uint32_t p){static const char* n[]={"native","echo_hit","echo_miss","glance","block"};return p<5u?n[p]:"?";}
inline bool present_text(uint32_t p){return p==P_NATIVE;}      // only the v016 path shows the native MISS text
inline bool present_damage(uint32_t){return false;}            // no presentation ever damages (only a K2 roll does)
struct Echo {
    struct V { uint32_t attacker=0,target=0;int32_t result=0;double ms=-1e18;bool live=false; };
    V v[32];unsigned next=0;
    void reset(){for(auto& x:v)x=V{};next=0;}
    void note(uint32_t a,uint32_t t,int result,double ms){
        for(auto& x:v)if(x.live&&x.attacker==a&&x.target==t){x.result=result;x.ms=ms;return;}
        V& x=v[next++%32u];x.attacker=a;x.target=t;x.result=result;x.ms=ms;x.live=true;
    }
    // window_ms 0 = v016 (native MISS presentation). Saber defender: block visual. Recent verdict: its echo. Else a glance.
    uint32_t classify(uint32_t a,uint32_t t,double ms,double window_ms,bool saber_defender)const{
        if(!(window_ms>0))return P_NATIVE;
        if(saber_defender)return P_BLOCK;
        for(const auto& x:v)if(x.live&&x.attacker==a&&x.target==t&&ms>=x.ms&&ms-x.ms<=window_ms)
            return x.result>=1&&x.result<=3?P_ECHO_HIT:P_ECHO_MISS;
        return P_GLANCE;
    }
};

// ---- roll groups: one K2 roll per burst group of a heat-family attacker (design model "per-group charging") ------------------
// A contact joins its attacker's open group when it comes within gap_ms of that group's last contact and within max_ms of its
// first; otherwise it opens a new group. Only the first contact of a group charges TEMPO01; once a group has rolled, its later
// contacts are verdict echoes (no charge, no text, no damage), so the 3-deep bank serves three bursts instead of one.
// gap_ms 0 = per-bolt charging (v016 TEMPO01 rule with the larger bank only).
struct Groups {
    struct G { uint32_t attacker=0;double start=-1e18,last=-1e18;bool rolled=false,live=false; };
    G g[16];unsigned next=0;uint32_t opened=0,skipped=0;
    void reset(){for(auto& x:g)x=G{};next=0;}
    G* find(uint32_t a){for(auto& x:g)if(x.live&&x.attacker==a)return &x;return nullptr;}
    // true = this contact belongs to a group that already rolled (do not charge TEMPO01).
    bool rolled(uint32_t attacker,double ms,double gap_ms,double max_ms){
        if(!(gap_ms>0))return false;
        G* x=find(attacker);
        if(x&&ms>=x->last&&ms-x->last<=gap_ms&&ms-x->start<=max_ms){x->last=ms;if(x->rolled)++skipped;return x->rolled;}
        if(!x)x=&g[next++%16u];
        *x=G{};x->attacker=attacker;x->start=x->last=ms;x->live=true;++opened;return false;
    }
    void mark(uint32_t attacker){G* x=find(attacker);if(x)x->rolled=true;}
};

// ---- K2 hull for owned transform_only stand-in bodies (missile traces only) ----------------------------------------------
struct Box { float mn[3],mx[3]; };
inline bool hull_ok(float radius_m,float height_m){
    return std::isfinite(radius_m)&&std::isfinite(height_m)&&radius_m>=.05f&&radius_m<=10.f&&height_m>=.1f&&height_m<=30.f;
}
// feet = JA feet point (units), xy centre of the JA body; radius/height = K2 kja_cb_entity metres; pad_u = assist padding.
inline Box k2_hull(const float feet[3],float radius_m,float height_m,float upm,float pad_u){
    Box b;const float r=radius_m*upm+pad_u,h=height_m*upm+pad_u;
    b.mn[0]=feet[0]-r;b.mn[1]=feet[1]-r;b.mn[2]=feet[2]-(pad_u>0?pad_u:0.f);
    b.mx[0]=feet[0]+r;b.mx[1]=feet[1]+r;b.mx[2]=feet[2]+h;return b;
}
// Segment a->b against an AABB (slab test). frac in [0,1] of the first entry; normal = the entry face. Start inside: frac 0.
inline bool segment_box(const float a[3],const float b[3],const Box& x,float& frac,float normal[3]){
    float t0=0.f,t1=1.f;int axis=-1;float sign=0.f;
    for(int i=0;i<3;++i){
        const float d=b[i]-a[i];
        if(std::fabs(d)<1e-9f){if(a[i]<x.mn[i]||a[i]>x.mx[i])return false;continue;}
        float ta=(x.mn[i]-a[i])/d,tb=(x.mx[i]-a[i])/d;
        if(ta>tb){const float tmp=ta;ta=tb;tb=tmp;}
        if(ta>t0){t0=ta;axis=i;sign=d>0?-1.f:1.f;}
        if(tb<t1)t1=tb;
        if(t0>t1)return false;
    }
    frac=t0;normal[0]=normal[1]=normal[2]=0.f;if(axis>=0)normal[axis]=sign;
    return true;
}

// ---- physical first-shot model (design 4.2 table; perfect aim at the target's position when fired) -----------------------
// Uniform yaw error in [-range*tan(spread), +range*tan(spread)] plus the lateral drift during the flight; contact when the
// lateral miss stays inside the hull half-width.
inline float contact_fraction(float range_m,float lateral_mps,float spread_deg,float bolt_mps,float hull_half_m){
    const float drift=std::fabs(lateral_mps)*range_m/(bolt_mps>1e-3f?bolt_mps:1e-3f);
    const float e=range_m*std::tan(spread_deg*3.14159265f/180.f);
    if(e<=1e-6f)return drift<=hull_half_m?1.f:0.f;
    float lo=-e,hi=e;if(-hull_half_m-drift>lo)lo=-hull_half_m-drift;if(hull_half_m-drift<hi)hi=hull_half_m-drift;
    return hi>lo?(hi-lo)/(2.f*e):0.f;
}

// ---- HUD arc (K2 GL overlay, window pixels, y up) ------------------------------------------------------------------------
struct Arc { float cx=0,cy=0,radius=0,thickness=0,a0=-40,a1=40,gap=1.6f,scale=1;int segments=10;float box[4]{}; };
// A thin 10-segment arc over 80 deg hugging the right of the aim reticle at (W/2, cy). First person: the FPV08 cross at the
// screen centre (arms 3..7 px x scale). Round 2 (UX verify r1): third person: CAM03's reticle circle (r 6 px x scale) at
// reticle_cy(H, reticle_y), which moves with the aim pitch (cam03_pitch_policy=window, cam03_reticle=auto); the arc follows it.
// reticle_cy is cam03_overlay's own y: viewport[3] * (1 - clampf(reticle_y, .02, .98)), GL y up, reticle_y 0 top .. 1 bottom.
inline float reticle_cy(float H,float reticle_y){return std::isfinite(reticle_y)?H*(1.f-clampf(reticle_y,.02f,.98f)):H*.5f;}
inline Arc arc_layout_at(float W,float H,float cy){
    Arc a;a.scale=clampf(H/1080.f,.75f,1.5f);a.cx=W*.5f;a.cy=cy;a.radius=22.f*a.scale;a.thickness=3.f*a.scale;
    const float rad=3.14159265f/180.f,outer=a.radius+a.thickness*.5f,inner=a.radius-a.thickness*.5f;
    a.box[0]=a.cx+inner*std::cos(a.a1*rad);a.box[2]=a.cx+outer;
    a.box[1]=a.cy-outer*std::sin(-a.a0*rad);a.box[3]=a.cy+outer*std::sin(a.a1*rad);
    return a;
}
inline Arc arc_layout(float W,float H){return arc_layout_at(W,H,H*.5f);} // first person: the screen-centre cross
// Segment i (0 = bottom) spans [start, end] degrees (0 = right, counter-clockwise).
inline void segment_span(const Arc& a,int i,float& start,float& end){
    const float step=(a.a1-a.a0)/float(a.segments);start=a.a0+step*float(i)+a.gap*.5f;end=a.a0+step*float(i+1)-a.gap*.5f;
}
inline int lit_segments(float heat){const int n=int(std::ceil(clampf(heat,0.f,100.f)/10.f-1e-3f));return n<0?0:n>10?10:n;}
struct Rgba { float r,g,b,a; };
// KOTOR HUD neutral below 60, amber from 60, red from 85 with a 2 Hz pulse; locked: solid red (the lit count shows the drain).
inline Rgba arc_colour(float heat,bool locked,uint32_t ms){
    if(locked)return {1.f,.22f,.16f,1.f};
    if(heat>=WarnHeat){const float ph=float(ms%500u)/500.f;const float p=.5f+.5f*std::cos(ph*6.2831853f);return {1.f,.22f,.16f,.55f+.45f*p};}
    if(heat>=WarmHeat)return {1.f,.70f,.16f,.95f};
    return {.80f,.92f,.92f,.85f};
}
inline Rgba unlit_colour(){return {.55f,.62f,.62f,.30f};}
inline float crosshair_alpha(bool locked){return locked?.4f:1.f;}
// Visible only while a heat weapon is drawn; fades out 1.0-1.25 s after heat reaches 0; frozen while paused.
struct Fade { float zero_ms=0.f,alpha=0.f; };
inline float hud_alpha(Fade& f,bool heat_weapon,float heat,float msec,bool paused){
    if(!heat_weapon){f=Fade{};return 0.f;}
    if(paused)return f.alpha;
    if(heat>.5f){f.zero_ms=0.f;f.alpha=1.f;return 1.f;}
    f.zero_ms+=msec>0.f?msec:0.f;
    f.alpha=f.zero_ms<=1000.f?(f.alpha>0.f?1.f:0.f):clampf(1.f-(f.zero_ms-1000.f)/250.f,0.f,1.f);
    return f.alpha;
}
}
