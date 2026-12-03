#pragma once
// ENEMY01 v002, implementer K (K2 bridge): pure core. No Windows, no game headers, no native calls, no allocation.
// Everything here is deterministic and offline-tested by k2/v004/tests_ENEMY01_v002.cpp (Win32 Release).
// Native reads/writes live in k2/v004/enemy_native_ENEMY01_v002.h; orchestration in k2/v004/enemy_runtime_ENEMY01_v002.h.
// Design: research/claude_wf_v007/ENEMY01_DESIGN_v002.md (section numbers below refer to it).
// Consumes the FROZEN contract kja_npc_ENEMY01_v002.h / kja_npc_shared_ENEMY01_v002.h unchanged.
#include "kja_npc_shared_ENEMY01_v002.h"
#include "npclease141_wire_v001.h"
#include "kja_combat_core_CB01_v001.h"
#include "kja_force_map_FP02_v001.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace kja_npc_core {
constexpr uint32_t HEAD_EMPTY=0xffffffffu;
constexpr uint32_t NO_SPELL=0xffffffffu;
// JA SP enums (C: JA/qcommon/q_shared.h:738-761 forcePowers_t, :927-934 saber styles; JA/game/ai.h:53-63 rank_t).
enum JaPower { FP_HEAL=0,FP_LEVITATION,FP_SPEED,FP_PUSH,FP_PULL,FP_TELEPATHY,FP_GRIP,FP_LIGHTNING,FP_SABERTHROW,
    FP_SABER_DEFENSE,FP_SABER_OFFENSE,FP_RAGE,FP_PROTECT,FP_ABSORB,FP_DRAIN,FP_SEE,NUM_FP };
static_assert(NUM_FP==KJA_NPC_FORCE_POWERS,"JA power count = grant.force_level[]");
enum JaRank { RANK_CIVILIAN=0,RANK_CREWMAN,RANK_ENSIGN,RANK_LT_JG,RANK_LT,RANK_LT_COMM,RANK_COMMANDER,RANK_CAPTAIN };
enum JaStyle { SS_NONE=0,SS_FAST,SS_MEDIUM,SS_STRONG,SS_DESANN,SS_TAVION,SS_DUAL,SS_STAFF };

inline const char* reason_name(uint32_t r){
    static const char* n[]={"none","death","scripted","live_off","area","range","hostility","fault","load","pressure",
        "ja_refused","ja_timeout","ja_stale","loadout","disabled","no_map","destroyed"};
    return r<17?n[r]:"?";
}
inline const char* state_name(uint32_t s){
    static const char* n[]={"free","granting","owned","hold","releasing"};return s<5?n[s]:"?";
}
inline const char* cast_name(uint32_t s){
    static const char* n[]={"?","queued","started","effect","resisted","immune","refused_unknown","refused_fp",
        "refused_range","refused_state","timeout","fault","cancelled","done"};
    return s<14?n[s]:"?";
}

// ---- K2 action ids 0..255 (RunActions 0x005D56B0 case ids; lists are data, design 7.2 [general]) -----------------
struct ActionSet {
    uint32_t bits[8]{};
    void add(uint32_t a){if(a<256)bits[a>>5]|=1u<<(a&31);}
    bool has(uint32_t a)const{return a<256&&((bits[a>>5]>>(a&31))&1u);}
    bool empty()const{for(uint32_t b:bits)if(b)return false;return true;}
};

// ---- timing (kja_bridge.ini [kja], design 7.1) ----------------------------------------------------------------------
struct Timing {
    uint32_t grant_timeout_ms=1500,release_ack_ms=500,regrant_backoff_ms=5000,ja_stale_release_ms=1000;
    uint32_t uncommandable_grace_ms=250,max_timeouts=3,cast_started_timeout_ms=1500,cast_hard_timeout_ms=6000;
};

// ---- per-creature regrant backoff (kept across slots, design 3.1) --------------------------------------------------
struct Backoff {
    static constexpr int N=32;
    uint32_t id[N]{};uint64_t until[N]{};
    void arm(uint32_t who,uint64_t t){
        int slot=-1;
        for(int i=0;i<N&&slot<0;++i)if(until[i]&&id[i]==who)slot=i;
        for(int i=0;i<N&&slot<0;++i)if(!until[i])slot=i;
        if(slot<0){slot=0;for(int i=1;i<N;++i)if(until[i]<until[slot])slot=i;}
        id[slot]=who;until[slot]=t;
    }
    bool active(uint32_t who,uint64_t now)const{
        for(int i=0;i<N;++i)if(until[i]&&id[i]==who&&now<until[i])return true;return false;
    }
    void clear(uint32_t who){
        for(int i=0;i<N;++i)if(id[i]==who)until[i]=0;
    }
    void clear(){*this=Backoff{};}
};

// ---- ownership state machine, one machine per slot (design 3.1) ----------------------------------------------------
struct Slot {
    uint32_t state=KJA_NPC_FREE,object_id=KJA_ITEM_NONE,generation=0,owner_epoch=0,reason=KJA_NPC_R_NONE;
    uint64_t since_ms=0,stale_since_ms=0;
    bool spawn_echo=false;
};
enum Step { ST_NONE=0,ST_ACTIVE,ST_REFUSED,ST_FAULT,ST_TIMEOUT,ST_FREED,ST_STALE };
inline bool owning(uint32_t s){return s==KJA_NPC_GRANTING||s==KJA_NPC_OWNED||s==KJA_NPC_HOLD;}
struct Owner {
    Slot slot[KJA_NPC_SLOTS];Backoff backoff;Timing t;
    uint32_t epoch=0,consecutive_timeouts=0,grants=0,releases=0,timeouts=0;bool disabled=false;
    bool busy(int i)const{return slot[i].state!=KJA_NPC_FREE;}
    int find(uint32_t id)const{for(int i=0;i<int(KJA_NPC_SLOTS);++i)if(busy(i)&&slot[i].object_id==id)return i;return -1;}
    int find_owning(uint32_t id)const{
        for(int i=0;i<int(KJA_NPC_SLOTS);++i)if(owning(slot[i].state)&&slot[i].object_id==id)return i;return -1;
    }
    bool owns(uint32_t id)const{return id!=KJA_ITEM_NONE&&find_owning(id)>=0;}
    uint32_t count()const{uint32_t n=0;for(int i=0;i<int(KJA_NPC_SLOTS);++i)n+=busy(i);return n;}
    int free_slot(uint32_t max_owned)const{
        const int cap=int(max_owned<1?1:max_owned>KJA_NPC_SLOTS?KJA_NPC_SLOTS:max_owned);
        for(int i=0;i<cap;++i)if(!busy(i))return i;return -1;
    }
    // FREE -> GRANTING. owner_epoch = next_epoch() (never 0, equality only).
    bool grant(int i,uint32_t id,uint32_t gen,uint64_t now,bool loadout_reoffer=false){
        if(disabled||i<0||i>=int(KJA_NPC_SLOTS)||busy(i)||id==KJA_ITEM_NONE||find(id)>=0||
           (!loadout_reoffer&&backoff.active(id,now)))return false;
        epoch=kja_npc::next_epoch(epoch);
        slot[i]=Slot{KJA_NPC_GRANTING,id,gen,epoch,KJA_NPC_R_NONE,now,0};++grants;return true;
    }
    void recover_peer(){disabled=false;consecutive_timeouts=0;}
    // GRANTING/OWNED/HOLD -> RELEASING with a new epoch.
    // A delivered spawn can fail locally. Only silence counts against peer health.
    bool release(int i,uint32_t reason,uint64_t now){
        if(i<0||i>=int(KJA_NPC_SLOTS))return false;
        Slot& s=slot[i];if(!owning(s.state))return false;
        epoch=kja_npc::next_epoch(epoch);
        s.state=KJA_NPC_RELEASING;s.owner_epoch=epoch;s.reason=reason;s.since_ms=now;s.stale_since_ms=0;++releases;
        if(reason==KJA_NPC_R_JA_TIMEOUT){
            ++timeouts;
            if(!s.spawn_echo&&++consecutive_timeouts>=t.max_timeouts)disabled=true;
        }
        return true;
    }
    // RELEASING -> FREE; arms the regrant backoff for every non-terminal reason.
    void finish(int i,uint64_t now){
        Slot& s=slot[i];if(s.state!=KJA_NPC_RELEASING)return;
        if(!kja_npc::terminal(s.reason))backoff.arm(s.object_id,now+t.regrant_backoff_ms);
        const uint32_t r=s.reason,e=s.owner_epoch;s=Slot{};s.reason=r;s.owner_epoch=e;s.since_ms=now;
    }
    void hold(int i,bool on){
        Slot& s=slot[i];if(on&&s.state==KJA_NPC_OWNED)s.state=KJA_NPC_HOLD;else if(!on&&s.state==KJA_NPC_HOLD)s.state=KJA_NPC_OWNED;
    }
    // JA status handling. st = this slot's status record when the JA block is fresh and coherent, else nullptr.
    // K2 accepts ACTIVE/REFUSED/FAULT/RELEASED only from an exact echo of {object_id, generation, owner_epoch}.
    // M1FIX B6 (Claude 2026-10-05): held = K2 gui/pause/!focus (the owner.hold() condition). JA's world is frozen then
    // (KJA_PauseWorld), so a deferred ally NPC_Begin cannot run; the 1.5 s grant clock restarts instead of timing out.
    Step step(int i,const kja_npc_status* st,uint64_t now,bool held=false){
        Slot& s=slot[i];
        kja_npc_grant key{};key.object_id=s.object_id;key.generation=s.generation;key.owner_epoch=s.owner_epoch;
        const bool echo=st&&kja_npc::echoes(*st,key);
        const uint32_t js=echo?st->state:KJA_NPC_JA_NONE;
        switch(s.state){
        case KJA_NPC_GRANTING:
            if(js==KJA_NPC_JA_SPAWNING&&st->reason==KJA_NPC_JR_OK)s.spawn_echo=true;
            if(js==KJA_NPC_JA_ACTIVE){s.state=KJA_NPC_OWNED;s.since_ms=now;s.stale_since_ms=0;consecutive_timeouts=0;return ST_ACTIVE;}
            if(js==KJA_NPC_JA_REFUSED){release(i,KJA_NPC_R_JA_REFUSED,now);return ST_REFUSED;}
            if(js==KJA_NPC_JA_FAULT||js==KJA_NPC_JA_RELEASED){release(i,KJA_NPC_R_FAULT,now);return ST_FAULT;}
            if(held){s.since_ms=now;return ST_NONE;} // M1FIX B6: only the timeout waits; REFUSED/FAULT above still release
            if(now-s.since_ms>=t.grant_timeout_ms){release(i,KJA_NPC_R_JA_TIMEOUT,now);return ST_TIMEOUT;}
            return ST_NONE;
        case KJA_NPC_OWNED:case KJA_NPC_HOLD:
            if(js==KJA_NPC_JA_REFUSED){release(i,KJA_NPC_R_JA_REFUSED,now);return ST_REFUSED;}
            if(js==KJA_NPC_JA_FAULT||js==KJA_NPC_JA_RELEASED){release(i,KJA_NPC_R_FAULT,now);return ST_FAULT;}
            if(js==KJA_NPC_JA_ACTIVE||s.state==KJA_NPC_HOLD){s.stale_since_ms=0;return ST_NONE;}
            // OWNED without an ACTIVE echo: stale/foreign JA. Transform writes stop at once (runtime);
            // release after npc_ja_stale_release_ms.
            if(!s.stale_since_ms)s.stale_since_ms=now?now:1;
            else if(now-s.stale_since_ms>=t.ja_stale_release_ms){release(i,KJA_NPC_R_JA_STALE,now);return ST_STALE;}
            return ST_NONE;
        case KJA_NPC_RELEASING:
            if(js==KJA_NPC_JA_RELEASED||now-s.since_ms>=t.release_ack_ms){finish(i,now);return ST_FREED;}
            return ST_NONE;
        default:return ST_NONE;
        }
    }
    void publish(int i,kja_npc_grant& g)const{
        const Slot& s=slot[i];g.object_id=s.object_id;g.generation=s.generation;g.owner_epoch=s.owner_epoch;
        g.state=s.state;g.release_reason=s.reason;
    }
};

// ---- eligibility (design 5.1; evaluated per snapshot entity not yet owned) -----------------------------------------
struct Gates { bool takeover=false,module=false,requested=false,action=false,cb_active=false,faulted=false,
    disabled=false,scripted=false; };
struct Candidate {
    uint32_t id=KJA_ITEM_NONE;bool in_snapshot=false,alive=false,hostile=false;
    int commandable=0;uint32_t dialog_owner=0;uint32_t head=HEAD_EMPTY;int combat_state=0;float distance=1e9f;
    bool profile=false,pose_map=false,require_pose_map=true,allow_transform_only=false,backoff=false,slot_free=false;
    bool scripted_queue=false; // native ActionDoCommand anywhere in the queue owns the whole sequence
};
enum Ineligible { E_OK=0,E_OFF,E_MODULE,E_LIVE,E_CB,E_FAULT,E_SCRIPTED,E_HOSTILE,E_COMMANDABLE,E_DIALOG,E_HEAD,
    E_ENGAGE,E_PROFILE,E_MAP,E_SLOT,E_RANGE,E_BACKOFF };
inline const char* ineligible_name(int e){
    static const char* n[]={"ok","off","module","live","cb01","fault","scripted","hostile","commandable","dialog",
        "head","engage","profile","no_map","slot","range","backoff"};
    return e>=0&&e<17?n[e]:"?";
}
// M1FIX B9 (Claude 2026-10-05): consider()'s early skips get named reasons (codes above the Ineligible range), and the refusal
// log is memoised per creature (was one global last_ineligible: a reason repeated by another id was hidden, alternating
// reasons spammed every frame). Names stay [a-z_] for the plan_UA "not granted: <name>" counters.
enum SkipReason { W_OUT_OF_RANGE=100,W_ALLY_GATE,W_NO_FACTS,W_DEAD,W_NATIVE_DEFER,W_RANGED_BACKEND,W_APPEAR };
inline const char* skip_name(uint32_t w){
    static const char* n[]={"out_of_range","ally_gate","no_facts","dead","native_item_head","ranged_backend","appear"};
    return w>=W_OUT_OF_RANGE&&w<=W_APPEAR?n[w-W_OUT_OF_RANGE]:ineligible_name(int(w));
}
struct WhyMemo {
    static constexpr int N=int(KJA_CB_ENTITIES);
    uint32_t id[N]{},why[N]{};uint64_t at[N]{};bool used[N]{};
    // true = log now: first refusal of this id, a changed reason, or the same reason again after relog_ms (0 = never),
    // so a persistent refusal still appears in later log segments after rotation. Full table: the oldest entry is reused.
    bool note(uint32_t who,uint32_t reason,uint64_t now,uint32_t relog_ms){
        int k=-1;for(int i=0;i<N&&k<0;++i)if(used[i]&&id[i]==who)k=i;
        if(k>=0&&why[k]==reason&&(!relog_ms||now-at[k]<relog_ms))return false;
        if(k<0)for(int i=0;i<N&&k<0;++i)if(!used[i])k=i;
        if(k<0){k=0;for(int i=1;i<N;++i)if(at[i]<at[k])k=i;}
        used[k]=true;id[k]=who;why[k]=reason;at[k]=now;return true;
    }
    void forget(uint32_t who){for(int i=0;i<N;++i)if(used[i]&&id[i]==who)used[i]=false;}
    void clear(){for(int i=0;i<N;++i)used[i]=false;}
};
constexpr uint32_t DIALOG_NONE=0x7f000000u; // creature +0x54 when no dialog owner
// Returns E_OK when granting is allowed. transform_only = granted without a pose map (Tier A, opt-in only).
inline Ineligible eligible(const Gates& g,const Candidate& c,const ActionSet& release_set,float grant_range_m,
        float engage_range_m,bool& transform_only){
    transform_only=false;
    if(!g.takeover)return E_OFF;
    if(!g.module)return E_MODULE;
    if(!g.requested||!g.action)return E_LIVE;
    if(!g.cb_active)return E_CB;
    if(g.faulted||g.disabled)return E_FAULT;
    if(g.scripted)return E_SCRIPTED;
    if(!c.in_snapshot||!c.alive||!c.hostile)return E_HOSTILE;
    if(c.commandable!=1)return E_COMMANDABLE;
    if(c.dialog_owner!=DIALOG_NONE)return E_DIALOG;
    if(c.scripted_queue)return E_SCRIPTED;
    if(c.head!=HEAD_EMPTY&&release_set.has(c.head))return E_HEAD;
    if(!(c.combat_state!=0||(std::isfinite(c.distance)&&c.distance<=engage_range_m)))return E_ENGAGE;
    if(!c.profile)return E_PROFILE;
    if(!c.pose_map){if(c.allow_transform_only||!c.require_pose_map)transform_only=true;else return E_MAP;}
    if(!c.slot_free)return E_SLOT;
    if(!std::isfinite(c.distance)||c.distance>grant_range_m)return E_RANGE;
    if(c.backoff)return E_BACKOFF;
    return E_OK;
}
// Slot pressure (npc_slot_pressure=1): a candidate closer by more than 3 m evicts the farthest owned slot.
inline int pressure_victim(const float* owned_distance,const bool* evictable,int n,float candidate){
    int v=-1;for(int i=0;i<n;++i)if(evictable[i]&&(v<0||owned_distance[i]>owned_distance[v]))v=i;
    return v>=0&&std::isfinite(candidate)&&candidate+3.f<owned_distance[v]?v:-1;
}

// ---- queue sweep L4 (design 5.3) -----------------------------------------------------------------------------------
enum Head { H_KEEP=0,H_CLEAR,H_CLEAR_CANCEL,H_RELEASE };
// M1FIX B3 (Claude 2026-10-05): native_defer = heads a native_items (DROID01) candidate waits on before a grant: the native item
// (0x2E AIActionItemCastSpell) or cast (0x0F AIActionCastSpell) action, RunActions 0x005D56B0 (engine analysis,15783).
// cast_keep is only meaningful while a bridge cast is pending on an OWNED slot; at grant time it vetoed 0x3F (combat) forever.
struct Lists { ActionSet release,effect_keep,cast_keep,clear,native_defer; };
inline Head classify_head(uint32_t head,bool cast_pending,bool effect_active,const Lists& l,bool scripted_queue=false){
    if(scripted_queue)return H_RELEASE; // do not erase a saved script situation behind an ordinary combat/wait prefix
    if(head==HEAD_EMPTY)return H_KEEP;
    if(effect_active&&l.effect_keep.has(head))return H_KEEP;
    if(l.release.has(head))return H_RELEASE;
    if(cast_pending)return l.cast_keep.has(head)?H_KEEP:H_CLEAR_CANCEL;
    if(l.clear.has(head))return H_CLEAR;
    return H_RELEASE; // anything else is a plot/scripted action: release, never delete silently
}
enum Uncmd { U_OK=0,U_EXPLAINED,U_WAIT,U_RELEASE };
// +0xEC < 1: knockdown/helpless explains it (keep, skip the sweep); otherwise release after the grace period.
inline Uncmd uncommandable_step(int commandable,bool effect_active,uint64_t& since_ms,uint64_t now,uint32_t grace_ms){
    if(commandable>=1){since_ms=0;return U_OK;}
    if(effect_active){since_ms=0;return U_EXPLAINED;}
    if(!since_ms){since_ms=now?now:1;return U_WAIT;}
    return now-since_ms>=grace_ms?U_RELEASE:U_WAIT;
}

// ---- combat v4 routing for ENEMY01 (design 4.4, 5.6, 5.7) ----------------------------------------------------------
inline bool common_gates(const kja_cb_event& e,const kja_cb_k2& hb,uint64_t now,uint64_t freq){
    return (hb.flags&KJA_CB_ENABLED)&&hb.combat_mode==KJA_COMBAT_ACTION&&kja_cb::fresh(hb.qpc,now,freq)
        &&kja_cb::fresh(e.qpc,now,freq)&&e.host_epoch==hb.host_epoch&&e.location<=KJA_CB_LEG&&e.critical_hint<=1
        &&e.result==KJA_CB_LANDED&&kja_cb::finite(e.point)&&hb.entity_count<=KJA_CB_ENTITIES;
}
inline const kja_cb_entity* snapshot_entity(const kja_cb_k2& hb,uint32_t id){
    for(uint32_t i=0;i<hb.entity_count&&i<KJA_CB_ENTITIES;++i)
        if(hb.entities[i].object_id==id&&kja_cb::valid(hb.entities[i]))return &hb.entities[i];
    return nullptr;
}
inline bool kick_shape(const kja_cb_event& e){
    return e.hand==KJA_NPC_HAND_KICK&&e.item_id==KJA_ITEM_NONE&&e.weapon_class==KJA_W_NONE&&e.kind==KJA_CB_MELEE;
}
// NPC -> player contact (saber or kick). Attacker = a grant in OWNED or HOLD whose generation equals the attacker's
// current combat entity generation. Target = the player (target_generation 0).
inline bool request_incoming(const kja_cb_event& e,const kja_cb_k2& hb,const kja_npc_grant* grants,uint32_t n,
        uint64_t now,uint64_t freq,kja_cb::DamageRequest& out){
    if(!common_gates(e,hb,now,freq)||e.attacker==hb.player_id||e.target!=hb.player_id
        ||e.target_generation!=0||hb.player_id==KJA_ITEM_NONE)return false;
    const kja_npc_grant* g=nullptr;
    for(uint32_t i=0;i<n&&i<KJA_NPC_SLOTS;++i)
        if(grants[i].object_id==e.attacker&&(grants[i].state==KJA_NPC_OWNED||grants[i].state==KJA_NPC_HOLD)){g=&grants[i];break;}
    if(!g)return false;
    const kja_cb_entity* a=snapshot_entity(hb,e.attacker);if(!a||a->generation!=g->generation)return false;
    if(e.hand<=1){
        const kja_equipped_weapon& w=e.hand?g->left:g->right;
        if(e.item_id==KJA_ITEM_NONE||e.item_id!=w.object_id||e.loadout_revision!=g->loadout_revision
            ||e.weapon_class!=w.weapon_class||!kja_cb::kind(w.weapon_class)||e.kind!=kja_cb::kind(w.weapon_class))return false;
    }else if(!kick_shape(e)||!(g->flags&KJA_NPC_G_KICKS)||e.loadout_revision!=g->loadout_revision)return false;
    out={e.attacker,e.target,e.item_id,e.hand,e.critical_hint,e.kind,e.location,e.point,0u,KJA_W_NONE};
    return true;
}
// Player kick -> any snapshot target (owned or kinematic). Same freshness/epoch gates as CB01's request().
inline bool request_kick(const kja_cb_event& e,const kja_cb_k2& hb,const kja_loadout& gear,uint64_t now,uint64_t freq,
        kja_cb::DamageRequest& out){
    if(!common_gates(e,hb,now,freq)||!kja_valid_loadout(&gear)||e.attacker!=hb.player_id||gear.player_id!=e.attacker
        ||e.target==e.attacker||!kick_shape(e)||e.loadout_revision!=gear.revision)return false;
    const kja_cb_entity* t=snapshot_entity(hb,e.target);if(!t||t->generation!=e.target_generation)return false;
    out={e.attacker,e.target,e.item_id,e.hand,e.critical_hint,e.kind,e.location,e.point,t->flags,t->weapon_class};
    return true;
}

// ---- Force (design 5.9) ---------------------------------------------------------------------------------------------
inline int route_power(kja_force::Route r){
    switch(r){
    case kja_force::Push:return FP_PUSH;case kja_force::Pull:return FP_PULL;case kja_force::Lightning:return FP_LIGHTNING;
    case kja_force::Grip:return FP_GRIP;case kja_force::Speed:return FP_SPEED;case kja_force::Heal:return FP_HEAL;
    case kja_force::Drain:return FP_DRAIN;case kja_force::Protect:return FP_PROTECT;case kja_force::Absorb:return FP_ABSORB;
    case kja_force::Rage:return FP_RAGE;case kja_force::Sight:return FP_SEE;default:return -1; // Jump = VERT01 levitation
    }
}
inline bool requestable(uint32_t p){return p<NUM_FP&&p!=FP_LEVITATION&&p!=FP_SABERTHROW&&p!=FP_SABER_DEFENSE&&p!=FP_SABER_OFFENSE;}
// Integration v001: JA (kja_npc_logic::self_power) sends target = the caster for these powers; K2 accepts that form.
inline bool self_power(uint32_t p){return p==FP_HEAL||p==FP_SPEED||p==FP_RAGE||p==FP_PROTECT||p==FP_ABSORB||p==FP_SEE;}
// A cast request targets the player, or the caster itself for a self power.
inline bool cast_target_ok(uint32_t power,uint32_t caster,uint32_t target,uint32_t player){
    return target==player||(target==caster&&self_power(power));
}
struct Gesture { uint32_t ja_power=0,spell=NO_SPELL; };
enum PickStatus { PK_OK=0,PK_UNKNOWN,PK_FP };
struct Pick { uint32_t spell=NO_SPELL;int cls=-1;PickStatus status=PK_UNKNOWN;bool gesture=false; };
// known(spell) -> bool; castable(spell) -> class index (>=0) or -1. Highest FP02 rank of the routed spells wins;
// the profile gesture_map (e.g. grip:29 = Stasis) is the fallback.
template<class Known,class Castable>
inline Pick pick_spell(uint32_t ja_power,const Gesture* g,int ng,Known known,Castable castable){
    Pick best;uint32_t best_rank=0;bool any=false;
    for(uint32_t i=0;i<kja_force::spell_count;++i){const kja_force::Spell& s=kja_force::spells[i];
        if(s.disabled||route_power(s.route)!=int(ja_power)||!known(s.id))continue;
        any=true;const int cls=castable(s.id);if(cls<0)continue;
        if(best.status!=PK_OK||s.rank>best_rank){best.spell=s.id;best.cls=cls;best.status=PK_OK;best_rank=s.rank;}
    }
    if(best.status==PK_OK)return best;
    for(int i=0;i<ng;++i)if(g[i].ja_power==ja_power&&g[i].spell!=NO_SPELL&&known(g[i].spell)){
        any=true;const int cls=castable(g[i].spell);
        if(cls>=0){best.spell=g[i].spell;best.cls=cls;best.status=PK_OK;best.gesture=true;return best;}
    }
    best.status=any?PK_FP:PK_UNKNOWN;return best;
}
// JA levels of the K2-known powers: max FP02 rank per route (1..3).
template<class Known> inline void known_levels(Known known,uint8_t level[NUM_FP]){
    for(uint32_t i=0;i<kja_force::spell_count;++i){const kja_force::Spell& s=kja_force::spells[i];
        const int p=route_power(s.route);if(p<0||s.disabled||!known(s.id))continue;
        const uint8_t r=uint8_t(s.rank<1?1:s.rank>3?3:s.rank);if(r>level[p])level[p]=r;}
}
// Mirror of ComputeSpellRange 0x005642D0 (never called: ret 0xC with a CExoString by value):
// range + (caster personal space - 0.1) + (target personal space - 0.1).
inline bool in_range(float dist,float range_m,float caster_r,float target_r){
    if(!std::isfinite(dist)||!std::isfinite(range_m))return false;
    auto r=[](float v){return std::isfinite(v)&&v>0.f&&v<5.f?v:0.f;};
    return dist<=range_m+(r(caster_r)-.1f)+(r(target_r)-.1f);
}
// Pending bridge cast, one per slot. STARTED on an FP drop or 0xF at the head for two consecutive frames; EFFECT when
// the spell effect is on the target inside the impact window, RESISTED when the window ends; DONE once 0xF/0x3F have
// left the queue after a decision. Started/hard timeouts give TIMEOUT.
struct Pending {
    bool active=false,started=false,decided=false;
    uint32_t sequence=0,epoch=0,caster=0,target=0,spell=NO_SPELL,ja_power=0,slot=0;int cls=-1;
    int fp_at_queue=0,fp_after=0;uint32_t head_frames=0,window_ms=3000;uint64_t t_queued=0,t_started=0;
    uint16_t decision=0;
};
struct CastObs { int fp=0;bool f_at_head=false,f_queued=false,combat_queued=false,has_effect=false; };
enum CastEvent { CE_NONE=0,CE_STARTED,CE_EFFECT,CE_RESISTED,CE_DONE,CE_TIMEOUT };
inline CastEvent cast_step(Pending& p,const CastObs& o,uint64_t now,const Timing& t){
    if(!p.active)return CE_NONE;
    if(!p.started){
        p.head_frames=o.f_at_head?p.head_frames+1:0;
        if(o.fp<p.fp_at_queue||p.head_frames>=2){p.started=true;p.t_started=now;p.fp_after=o.fp;return CE_STARTED;}
        if(now-p.t_queued>=t.cast_started_timeout_ms||now-p.t_queued>=t.cast_hard_timeout_ms){p.active=false;return CE_TIMEOUT;}
        return CE_NONE;
    }
    if(!p.decided){
        if(o.has_effect){p.decided=true;p.decision=KJA_NPC_C_EFFECT;return CE_EFFECT;}
        if(now-p.t_started>=p.window_ms){p.decided=true;p.decision=KJA_NPC_C_RESISTED;return CE_RESISTED;}
        if(now-p.t_queued>=t.cast_hard_timeout_ms){p.active=false;return CE_TIMEOUT;}
        return CE_NONE;
    }
    const bool window_over=now-p.t_started>=p.window_ms;
    if((!o.f_queued&&!o.combat_queued&&window_over)||now-p.t_queued>=t.cast_hard_timeout_ms){p.active=false;return CE_DONE;}
    return CE_NONE;
}

// ---- effects and unexplained HP drops (design 5.8) -----------------------------------------------------------------
struct EffectTrack {
    uint32_t mask=0,revision=0;
    void reset(){mask=0;revision=0;}
    void update(uint32_t now_mask){if(now_mask&~mask)++revision;mask=now_mask;}
};
struct HpTrack {
    bool have=false;int prev=0;uint32_t sequence=0,source=KJA_ITEM_NONE;int amount=0;
    void reset(){*this=HpTrack{};}
    // explained = sum of CB01 verdict damage applied to this creature this frame.
    bool update(int hp,int explained,uint32_t last_damager){
        bool drop=false;
        if(have){const long long d=(long long)prev-hp-(explained>0?explained:0);
            if(d>0){++sequence;amount=int(d>32767?32767:d);source=last_damager;drop=true;}}
        prev=hp;have=true;return drop;
    }
};

// ---- placement on release (design 5.10) ----------------------------------------------------------------------------
enum Place { PL_KEEP=0,PL_FIND };
inline Place place_policy(bool alive,bool ja_on_ground,bool have_walk,float walk_z,float feet_z){
    if(!alive)return have_walk?PL_KEEP:PL_FIND;
    return ja_on_ground&&have_walk&&std::isfinite(walk_z)&&std::isfinite(feet_z)&&std::fabs(walk_z-feet_z)<=.25f?PL_KEEP:PL_FIND;
}

// ---- Rule R: re-resolve every native pointer every frame (design 5.5) ----------------------------------------------
enum Resolve { RR_DESTROYED=0,RR_WAIT,RR_REBUILD,RR_SAME };
inline Resolve rule_r(uintptr_t creature,uintptr_t gob,bool gob_valid,uintptr_t slot_gob){
    if(!creature)return RR_DESTROYED;      // drop every handle WITHOUT dereferencing
    if(!gob||!gob_valid)return RR_WAIT;   // nothing written this frame
    return gob==slot_gob?RR_SAME:RR_REBUILD; // never write to the old Gob
}
// Always-draw byte +0x12 bookkeeping: originals per attachment pointer, restored only to pointers present in the
// current frame's walk of the current Gob.
struct DrawSave {
    static constexpr int N=32;uintptr_t ptr[N]{};uint8_t saved[N]{};int n=0;
    int find(uintptr_t p)const{for(int i=0;i<n;++i)if(ptr[i]==p)return i;return -1;}
    bool remember(uintptr_t p,uint8_t v){if(!p||find(p)>=0)return false;if(n>=N)return false;ptr[n]=p;saved[n]=v;++n;return true;}
    template<class Write> int restore(const uintptr_t* current,int nc,Write write){
        int done=0;for(int i=0;i<n;++i)for(int j=0;j<nc;++j)if(current[j]==ptr[i]){write(ptr[i],saved[i]);++done;break;}
        n=0;return done;
    }
    void drop(){n=0;}
};
} // namespace kja_npc_core
