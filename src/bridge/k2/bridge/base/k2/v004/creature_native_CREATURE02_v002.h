#pragma once
#include "mdcomp13s1_difficulty_v001.h"
// CREATURE02 v002 = v001 + CREATURE13M (Claude 2026-11-14, director 13l: borhek "didn't really hit me or knock me down once",
// zakkeg "died way too quickly", "improve their combat in our souls style"). Changes, each behind a compiled-root switch (default 1):
//  * red13m: a red-flash row whose evasion guard was NOT passed is an AUTOMATIC K2 hit (souls01_red: record 0x5c=3, K2's own
//    damage path scaled by the row's souls_damage_milli) instead of RANCOR01's ordinary d20 (v001 :551), then the KNOCK
//    knockdown (large creatures only, 6 s attacker cooldown, victim immunity) - the director's rule. `RED13M auto_hit` / `evaded`.
//  * knock_hit diagnostics: every refusal names its gate once (`KNOCK02 refused ... reason=`), v001 was silent.
//  * ride13m: per-creature rider dwell from the rows key rider_ms (ack.reserved, the wire field JA already reads), a red-flash
//    buck tell on the creature when it rears with the player on its back (`RIDE13M buck_tell`), and the throw-off knockdown
//    refused while the player evades (acrobatic / in air / Force jump / wall move) or inside the knockdown cooldown.
//  * CRSOUND01 v002 per-bank readiness (live_bank) and TOUGH01 v002 rules.
//  CREATURE13M delivery v002 (review_v001 must-fix 1-2 + should-fix):
//  * a red auto-hit (K2 result 3) reaches RANCOR02's capture hook like a d20 hit (result 1/2) did: red_lunge first_bite /
//    combo_continue and the red_rush smack work again (`RED13M capture`).
//  * buck tell gate = min(dwell-250, buck_tell_floor_ms 1000): TOPSTAB13M's hastened shake (2.0 s after two stamped stabs)
//    is told too (`RIDE13M buck_tell ... gate_ms= hastened=`).
//  * `RED13M evaded ... reason=evading|down|stale|hit_cooldown|unbound|no_guard` (only `evading` is a real evasion).
//  * a red non-final beat of a multi-beat row never knocks down (the final bite does): `RED13M knock_deferred`.
//  * tamed / allied beasts keep the v001 d20 + TAMEFEEL route for their reds (the red rule concerns hostile creatures).
// CREATURE02 v001 K2 native layer (Claude 2026-10-08, framework lane F2; IMPLEMENTATION_PLAN_v001.md 1.3 items 1-12).
// Two parts:
//  * kja_cr02_native::Layer: the portable, offline-tested core. Every native action goes through Ops (function pointers
//    + ctx), so tests_CREATURE02_v001.cpp drives it with a mock native world (the mock-native harness) and the bridge
//    binds the real engine calls below. It never stores a native pointer: only object ids, clip names and counters.
//  * kja_cr02_bridge (only with KJA_CREATURE02_BRIDGE, i.e. inside bridge_v004.cpp): the real Ops, the per-frame driver
//    and the refuse/suppress/clip-owner predicates. Off unless [kja] creature02=<rows file> names a file.
// Safety order (FEASIBILITY, unchanged): acquire -> suppress native queued attacks -> confirm clip -> arm (the LIVE
// refuse/suppress/round gates must already refuse this creature) -> qualify (JA) -> consume token -> K2 roll ->
// recover. Any failure cancels tokens and cues BEFORE ownership is released.
// K2 owns d20, HP, damage, saves, status and death (C1). One accepted strike = at most one native roll.
#include "../../protocol/kja_creature_policy_CREATURE02_v001.h"
#include "../../protocol/kja_souls01_v001.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include "creature_sound_CRSOUND01_v002.h"   // CREATURE13M: per-bank readiness, own c_borhek bank
#include "creature_toughness_TOUGH01_v002.h" // CREATURE13M: donor rows by live base (zakkeg v001 70 / v002 264)
#include "hitfx_policy_HITFX01_v001.h"
#include "creature_knock_KNOCK01_v001.h"

namespace kja_cr02_native {
using kja_cr02::V3;
struct Facts{bool valid=false;uint32_t area=0;int hp=0,max_hp=0;uint32_t status=0;V3 feet{0,0,0};float yaw=0;};
enum Cursor{CUR_FAULT=-1,CUR_NONE=0,CUR_PLAYING=1};
enum CueMode{CUE_RED_ON=1,CUE_OPEN_ON=2,CUE_CLEAR=3,CUE_VFX_AT=4,CUE_SHAKE=5,CUE_TREMOR=7}; // 7: repair v002 (kja_cr_cue mode 7, ms = yaw*10+1800)
// ICHOR contract with kcr_p_ichor.nss (rancor lane build_v001/rancor/nss, MEASURED from that source): local number 30 on
// the CASTER = (seq << 3) | tick bits 0-2, seq 1..15 (never 0 while armed), 0 = disarmed; engine-faithful (index <= 31,
// value 0..127). Written BEFORE the native add_cast; the impact script polls it every 0.15 s for 3 s, applies each tick
// bit once (<= 3 per spray, Reflex DC 15 acid 3d6) and stops on another seq or 0. One special ticket, >= 8 s apart.
constexpr int ICH_LOCAL=30;
inline uint8_t ich_seq(uint32_t special_seq){return uint8_t(((special_seq-1u)%15u)+1u);}
inline int ich_value(uint32_t special_seq,uint8_t ticks){return int((uint32_t(ich_seq(special_seq))<<3)|(ticks&7u));}
// CREATURE02 integration v001, rancor hook H-R3 (kcr_p_ichor v003): local 31 on the caster = variant | (phase_index << 1), values
// 0..5 (phase_index 0..2 = P1..P3 from the same K2 HP bucket the JA brain uses, never going back inside one grant). Written
// BEFORE local 30 and the add_cast; cleared to 0 with local 30. A row without ichor_vfx_variant never writes it (NSS reads P1).
constexpr int ICH_LOCAL_VFX=31;
inline int ich_pack31(int variant,int phase_index){return (variant&1)|((phase_index<0?0:phase_index>2?2:phase_index)<<1);}
inline int ich_phase_index(int hp,int max_hp,const float phase_hp[2]){
    const int b=int(uint8_t(max_hp>0?kja_cr02::clampf(float(hp)*100.f/float(max_hp),0,100):100));return b>=phase_hp[0]?0:b>=phase_hp[1]?1:2;}
struct Ops{
    bool (*capture_busy)(void*,uint32_t)=nullptr; // RANCOR02 single held-victim owner
    void (*capture_release)(void*,uint32_t,const char*)=nullptr;
    bool (*capture_filter)(void*,const kja_cr_strike&)=nullptr;
    bool (*capture_combo)(void*,const kja_cr_strike&)=nullptr;
    bool (*capture_contact)(void*,const kja_cr_strike&,const kja_cr02::Attack*,bool)=nullptr;
    bool (*opposition)(void*,const kja_cr_strike&)=nullptr;
    bool (*knock)(void*,uint32_t,unsigned)=nullptr; // KNOCK01: native timed EffectKnockdown
    bool (*hit_feedback)(void*,const kja_cr_strike&,int,bool)=nullptr; // HITFX01: post-K2 player hit, true = owns the impact sound
    void* ctx=nullptr;
    bool (*tank_ready)(void*,uint32_t)=nullptr;
    bool (*facts)(void*,uint32_t id,Facts&)=nullptr;
    bool (*identity)(void*,uint32_t id,char* label,size_t nl,char* tag,size_t nt,char* model,size_t nm)=nullptr;
    float (*length)(void*,uint32_t id,const char* clip)=nullptr;            // native clip length, 0 = no such clip
    bool (*play)(void*,uint32_t id,const char* clip,uint32_t ms)=nullptr;   // creature-gated DROID01 play (0 = native length)
    bool (*stop)(void*,uint32_t id)=nullptr;                                // removes only our owned run
    int  (*cursor)(void*,uint32_t id,const char* clip,float* t,float* len)=nullptr; // owned transition's own cursor
    bool (*creature_item)(void*,uint32_t id,uint32_t* item)=nullptr;        // the engine-selected creature weapon
    int  (*roll)(void*,const kja_cr_strike&,uint8_t* result,uint8_t* natural,int16_t* damage,bool* killed)=nullptr; // 1 hit 0 miss -1 rejected
    int (*red_roll)(void*,const kja_cr_strike&,int scale_milli,uint8_t*,uint8_t*,int16_t*,bool*)=nullptr;
    bool (*red_effect)(void*,uint32_t target)=nullptr;
    bool (*stagger)(void*,uint32_t target)=nullptr; // RANCOR01 short K2 status; no damage
    bool (*effect)(void*,uint32_t attacker,uint32_t target,int dc,int fx_ms)=nullptr; // MELEE01 kja_ml_effect, per strike
    bool (*cue)(void*,uint32_t id,int mode,int vfx,int ms,int fwd_cm)=nullptr;        // kja_cr_cue through RunScript
    bool (*sound)(void*,const char* resref,V3 at)=nullptr;                           // VFX01 sound() 0x70ba90
    int  (*add_cast)(void*,int slot,uint32_t caster,uint32_t spell,uint32_t target)=nullptr; // >0 queued (ENEMY01 pending cast)
    bool (*near_player)(void*,uint32_t id,float range_m)=nullptr;                     // shake range check (C12)
    bool (*set_local)(void*,uint32_t id,int index,int value)=nullptr;          // SetLocalNumber (routine 682), 0..127
    bool (*suppress_native)(void*,uint32_t id)=nullptr;
    bool (*gates_installed)(void*)=nullptr;
    bool (*gate_probe)(void*,uint32_t id,bool* refuse,bool* suppress)=nullptr;       // the LIVE predicates on this creature
    uint32_t (*player)(void*,uint32_t* status)=nullptr;
    void (*log)(void*,const char*)=nullptr;
    bool (*retime_loop)(void*,uint32_t id,const char* clip,uint32_t ms)=nullptr; // preserve the gait cursor on speed changes
    bool (*present_death)(void*,uint32_t id,uint32_t generation,uint32_t owner_epoch)=nullptr; // BORHEK_GP1110 presentation only
    bool (*seed_pose)(void*,uint32_t,uint32_t,uint32_t,V3&,float&)=nullptr; // EPOCHKEEP01 before acquisition
    void (*toughness)(void*,uint32_t,const kja_cr02::Creature&)=nullptr; // TOUGH01, matched KJA pool before facts/grant
    bool (*above_floor)(void*,uint32_t id,float* metres)=nullptr; // repair v002: feet over the arena floor (spawn gate); absent = unknown
};
// Validate the advertised contact against the parsed row and acknowledged native clip.
// The first SOULS01 table has one beat and no variable-delay/loop segments (checked at intake).
inline bool souls_window(const kja_cr02::Attack& a,const kja_cr02::Creature& c,const kja_cr_strike& st){
    if(st.beat>=a.nbeat||st.clip_id>=c.clips.size())return false;
    float offset=0;
    for(int i=0;i<a.nseg;++i){const auto& seg=a.seg[i];
        if(!kja_cr02::Creature::_stricmp_portable(seg.clip,c.clips[st.clip_id].c_str())){
            const float at=offset+float(st.phase_ms)*.001f;
            if(at>=a.beat[st.beat].a0.base-.0011f&&at<=a.beat[st.beat].a1.base+.0011f)return true;}
        if(!seg.has_cut||seg.loop)break;offset+=seg.cut.base;
    }
    return false;
}
// SOULS04 v2 validates the selected execution against the exact owned clip lease.
// No widening over all delay variants, repeated clip names, or unrelated segments.
inline bool souls04_window(const kja_cr02::Attack& a,const kja_cr02::Creature& c,const kja_cr_strike& st,int segment,float delay){
    if(!a.enabled||a.stage!=1||st.beat>=a.nbeat||st.clip_id>=c.clips.size()||!std::isfinite(delay))return false;
    bool delay_ok=a.nd[0]==0&&a.nd[1]==0&&delay==0;
    for(int g=0;g<2;++g)for(int i=0;i<a.nd[g];++i)if(std::fabs(a.d_val[g][i]-delay)<.0006f)delay_ok=true;
    if(!delay_ok||segment<0||segment>a.nseg)return false;
    if(segment==a.nseg){ // The runtime appends the charge's explicit arrival clip.
        return a.kind==kja_cr02::Kind::Charge&&a.has_arrive&&st.beat==1&&
            !kja_cr02::Creature::_stricmp_portable(a.arrive.clip,c.clips[st.clip_id].c_str())&&
            st.phase_ms*.001f>=a.arrive_a0.at(delay)-.0011f&&st.phase_ms*.001f<=a.arrive_a1.at(delay)+.0011f;
    }
    if(kja_cr02::Creature::_stricmp_portable(a.seg[segment].clip,c.clips[st.clip_id].c_str()))return false;
    float offset=0;
    for(int i=0;i<segment;++i){if(!a.seg[i].has_cut||a.seg[i].loop)return false;offset+=a.seg[i].cut.at(delay);}
    const float at=offset+st.phase_ms*.001f;
    return at>=a.beat[st.beat].a0.at(delay)-.0011f&&at<=a.beat[st.beat].a1.at(delay)+.0011f;
}
enum class St:uint8_t{Free,Acquired,Suppressed,ClipConfirmed,Armed};
inline const char* st_name(St s){static const char* n[]={"free","acquired","suppressed","clip_confirmed","armed"};return n[unsigned(s)];}
struct TankPermit{ kja_cr_strike release{}; double at_ms=0; };
struct Slot{ // ids and counters only (S3: no raw pointers persist)
    TankPermit tank_permits[kja_cr02::MAX_BEAT]{};
    uint32_t tank_blast_clip=0;
    double knock_after=0; // KNOCK01 attacker cooldown, simulation milliseconds
    uint32_t buck_clip=0;double on_back_since=-1; // RIDE13M: buck tell once per shake clip; player-on-back clock (unpaused)
    kja_crsound::State audio; // CRSOUND01 scoped to this exact owner/generation
    St st=St::Free;int cr=-1;uint32_t id=0,generation=0,owner_epoch=0;
    uint16_t souls_attack=0xffff;int souls_segment=-1;float souls_delay=0;
    uint16_t shake_done=0; // RANCOR01 intent reserved2, scoped by owner/generation as every intent
    uint32_t clip_seq_handled=0,clip_seq=0;uint16_t clip_id=kja_cr02::NO_CLIP;bool loop=false,playing=false;uint32_t loop_ms=0;
    float phase=0,len=0;uint32_t phase_seq=0;uint16_t clip_state=KJA_CR_CS_NONE;
    kja_cr02::NaturalTempo tempo;uint32_t res_seq=0;bool res_cancel=false;uint8_t res_result=0,res_tokens=0;double res_idle_ms=0;
    uint16_t cue_done=0;bool red=false,open=false;uint32_t special_handled=0;uint8_t special_ticks=0;double special_at=-1e9;
    bool special_armed=false;double special_until=-1;double shake_at=-1e9;uint8_t ich_phase=0; // ich_phase: H-R3, max phase index seen
    uint32_t item=0,item_rev=0;int hp_last=-1;uint32_t damage_seq=0;uint16_t damage_last=0;uint32_t status=0;int hp=0,max_hp=0;
    V3 feet{0,0,0};float yaw=0;uint32_t confirm_seq=0;uint32_t frames=0;float rate=1,last_dt=0;
};
struct Counters{uint32_t rolls=0,dry=0,tempo=0,rejects=0,cues=0,sounds=0,plays=0,refused_clips=0,casts=0,cancels=0,releases=0,
    arm_refused=0,effects=0,attaches=0,clears=0,lost_strikes=0,rows_refused=0,token_refunds=0,specials_refused=0,
    shakes_refused=0,disarms=0,spawn_refused=0,identity_refused=0;};
struct Layer{
    kja_cr_ack klor_dead[KJA_CR_SLOTS]{}; // KLOR01 epoch-scoped death tombstones, cleared on reuse/reset
    bool knock01=true; kja_knock01::Victim knock_victims[32]{};
    bool red13m=true;  // CREATURE13M: failed red evasion = automatic K2 heavy hit + KNOCK knockdown, no d20 (compiled-root switch)
    bool ride13m=true; // CREATURE13M: rows rider_ms dwell, buck red tell, evasion / cooldown on the throw-off knockdown
    uint32_t rider_row_ms[64]{}; // per Table::cr row (rows key rider_ms, 1000..60000), 0 = [kja] creature_rider_ms
    uint32_t red_autos=0,red_evades=0,knock_refusals=0,bucks=0,bucks_evaded=0;
    double knock_log_after[KJA_CR_SLOTS]{};int knock_log_why[KJA_CR_SLOTS]{};
    uint32_t rider_for(int cr)const{return ride13m&&cr>=0&&cr<64&&rider_row_ms[cr]?rider_row_ms[cr]:rider_ms;}
    // CREATURE13M v002: on-back time before a shake-clip Bellow is told. JA shakes at the dwell OR, with TOPSTAB13M's haste,
    // 2.0 s after the second stamped stab; JA never shakes before 1.0 s (ride_ms clamp 1000). 0 = the v001 gate (dwell-250).
    uint32_t buck_tell_floor_ms=1000;
    double buck_tell_gate_ms(int cr)const{const double dwell=double(rider_for(cr))-250.0;
        return buck_tell_floor_ms&&double(buck_tell_floor_ms)<dwell?double(buck_tell_floor_ms):dwell;}
    uint32_t red_captures=0,red_deferred=0;
    void knock_refused(int slot,const kja_cr_strike& st,const kja_cr02::Attack& a,int why,const char* name){
        ++knock_refusals;if(slot<0||slot>=int(KJA_CR_SLOTS))return;
        if(knock_log_why[slot]==why&&unpaused_ms<knock_log_after[slot])return; // same gate again inside 1 s: counted, not logged
        knock_log_why[slot]=why;knock_log_after[slot]=unpaused_ms+1000.;
        log("KNOCK02 refused attacker=%08x target=%08x move=%s reason=%s refusals=%u",st.attacker,st.target,a.id.c_str(),name,knock_refusals);
    }
    bool knock_hit(Slot&,const kja_cr_strike&,const kja_cr02::Attack&,kja_cr_verdict&);
    bool testfix12l_logs=true;
    bool epochkeep01=true; // compiled-root switch; OFF preserves the published frame behavior
    bool oberon_grab=true,oberon_tracking=true; // compiled-root keys, default ON
    bool rancor_commit_window=true; // compiled-root switch, default ON
    bool sound_enabled=false; // CRSOUND01 opt-in from compiled root
    bool feelbook_hammerfall = false;
    kja_cr02::Table T;bool enabled=false;Ops ops;
    bool borhek_gp1110=false; // native root INI setup
    bool souls_enabled=false,souls_target_fresh=false;uint32_t souls_target_flags=0;
    uint32_t rider_ms=0; // RANCOR01 configured in compiled native root, zero disables
    bool ride13j=true; // [kja] ride13j: native shake receipts require current hostile, untamed ownership
    bool tamefeel=false; // opt-in from native root; advertised per live grant
    bool tame_override=false;bool tame_allied[KJA_CR_SLOTS]{};kja_tame::Target tame_targets[KJA_CR_SLOTS];
    kja_souls01::Guard npc_guards[KJA_CR_SLOTS];
    kja_souls01::Guard souls_guard;uint32_t souls_hits=0,souls_evades=0,souls_effect_failures=0;Slot s[KJA_CR_SLOTS];kja_cr02::Ledger ledger;kja_cr_k2 out{};
    uint64_t tank_pause_qpc=0;
    uint32_t host_epoch=0,area=0,player_id=0,player_gen=1,player_status=0,frame_no=0,verdict_head=0,ack_strike=0,ja_session=0;
    double unpaused_ms=0,last_frame_ms=0;bool paused=false;uint64_t freq=1;Counters n;
    char arena[33]{}; // repair v002: K2 module resref (bridge sets it each frame from output.module_name); "" = no spawn gate
    struct Stamp{uint64_t qpc=0;double unpaused=0;};Stamp stamps[64];int nst=0,ist=0;
    void log(const char* fmt,...){if(!ops.log)return;char b[512];va_list a;va_start(a,fmt);vsnprintf(b,sizeof b,fmt,a);va_end(a);ops.log(ops.ctx,b);}
    bool sound_event(Slot& x,kja_crsound::Event e,const char* cause){
        using namespace kja_crsound;
        if(e==Death){
            log("K1COMBAT01 audio event=death id=%08x generation=%u owner=retail_sound_set slot=16 synthetic=0 cause=%s",
                x.id,x.generation,cause);
            return false;
        }
        if(!sound_enabled||paused||x.cr<0||!ops.sound)return false;
        const Bank* b=live_bank(T.cr[size_t(x.cr)].id.c_str());if(!b||!b->file[int(e)])return false;
        if(e!=Death&&(x.hp<=0||(e!=Pain&&(x.status&KJA_CR_ST_FREEZE))))return false;
        const double gap=e==Idle?8000:e==Pain?900:e==Roar?3000:100;
        if(!x.audio.permit(e,unpaused_ms,gap))return false;
        const char* file=b->file[int(e)];
        if(e==Idle&&(!strcmp(b->id,"rancor")||!strcmp(b->id,"oberon"))){
            static const char* snort[]={"kjac_rc_idle1","kjac_rc_idle2","kjac_rc_idle3","kjac_rc_idle4"};
            file=snort[(x.id+x.audio.idle_variant++)%4];}
        const bool ok=ops.sound(ops.ctx,file,x.feet);if(ok)++n.sounds;
        log("CRSOUND01 event=%s id=%08x generation=%u owner=%u profile=%s file=%s cause=%s ok=%d",
            event_name(e),x.id,x.generation,x.owner_epoch,b->id,file,cause,int(ok));return ok;
    }
    void sound_intent(Slot& x,const kja_cr_intent& in){
        using namespace kja_crsound;
        if(!sound_enabled||paused||x.st!=St::Armed||x.cr<0||!live_bank(T.cr[size_t(x.cr)].id.c_str())||
           (x.status&KJA_CR_ST_FREEZE)||x.hp<=0)return;
        const bool bellow=in.attack_state==uint16_t(kja_cr02::Att::Bellow);
        if(bellow&&in.clip_seq!=x.audio.bellow&&x.playing){
            x.audio.bellow=in.clip_seq;sound_event(x,Roar,"bellow_or_rider_roar");}
        const bool idle=in.attack_state==uint16_t(kja_cr02::Att::Ready)||in.attack_state==uint16_t(kja_cr02::Att::Rest);
        if(x.audio.first&&idle&&in.speed_cms==0&&x.playing&&unpaused_ms>=x.audio.idle_after){
            sound_event(x,Idle,"quiet_idle");x.audio.idle_after=unpaused_ms+8000+((x.id+x.audio.idle_variant*997)%5000);}
        x.audio.attack_state=in.attack_state;
    }
    void sound_phase(Slot& x){
        using namespace kja_crsound;
        if(!sound_enabled||paused||x.st!=St::Armed||x.cr<0||!x.playing||x.hp<=0||
           (x.status&KJA_CR_ST_FREEZE)||!live_bank(T.cr[size_t(x.cr)].id.c_str()))return;
        const auto& c=T.cr[size_t(x.cr)];if(x.clip_id>=c.clips.size())return;
        auto& a=x.audio;
        if(a.clip!=x.clip_seq){a.clip=x.clip_seq;a.phase=-.001f;a.steps=a.swings=0;}
        if(x.phase+.001f<a.phase){a.phase=-.001f;a.steps=0;} // native loop wrap; never reset attack swings here
        const char* clip=c.clips[x.clip_id].c_str();
        const bool run=!strcmp(clip,"crun"),walk=!strcmp(clip,"cwalk")||!strcmp(clip,"cwalkinj");
        if((run||walk)&&x.len>0){float at[6]{};const int count=steps(c.id.c_str(),clip,at);
            for(int k=0;k<count;++k){const float t=at[k]*x.len;const uint16_t bit=uint16_t(1u<<k);
                if(!(a.steps&bit)&&x.phase>=t&&a.phase<t){a.steps|=bit;
                    if(x.phase-t<=.25f)sound_event(x,Step,"native_foot_phase");}}}
        if(x.souls_attack<T.at.size()&&x.souls_segment>=0){const auto& move=T.at[x.souls_attack];
            if(move.cr==x.cr&&move.tank_fire()==kja_tank02::Fire::None&&x.souls_segment<move.nseg){float offset=0;
                for(int j=0;j<x.souls_segment;++j)offset+=move.seg[j].cut.at(x.souls_delay);
                for(int k=0;k<move.nbeat;++k){const float t=move.beat[k].a0.at(x.souls_delay)-offset;
                    const uint16_t bit=uint16_t(1u<<k);
                    if(t>=0&&!(a.swings&bit)&&x.phase>=t&&a.phase<t){a.swings|=bit;
                        if(x.phase-t<=.25f)sound_event(x,move.id=="breath"?Breath:Swing,"native_active_frame");}}}}
        if(x.souls_attack<T.at.size()){const auto& move=T.at[x.souls_attack];
            if(move.cr==x.cr&&x.souls_segment==move.nseg&&move.has_arrive&&
               !strcmp(clip,move.arrive.clip)){
                const float t=move.arrive_a0.at(x.souls_delay);
                if(!(a.swings&2u)&&x.phase>=t&&a.phase<t){a.swings|=2u;
                    if(x.phase-t<=.25f)sound_event(x,Swing,"native_arrival_damage_frame");}}}
        a.phase=x.phase;
    }
    bool configure(const std::string& text,std::string& err){
        if(!kja_cr02::parse_table(text,T)){err=T.error;enabled=false;return false;}
        const auto bad=kja_cr02::check_contract(T);if(!bad.empty()){err="contract: "+bad[0];enabled=false;return false;}
        enabled=T.g.enabled;return true;
    }
    int match(uint32_t id){
        if(!ops.identity)return -1;char label[128]{},tag[33]{},model[33]{};
        if(!ops.identity(ops.ctx,id,label,sizeof label,tag,sizeof tag,model,sizeof model))return -1;
        // Exact original Borhek baseline: dedicated new Souls kit is unqualified.
        if(!kja_cr02::Creature::_stricmp_portable(label,"KJA_Creature_Borhek_S2_Current")&&
           !kja_cr02::Creature::_stricmp_portable(tag,"KJA_S2_OWNED")&&
           !kja_cr02::Creature::_stricmp_portable(model,"c_borhek"))return -1;
        int m=T.match(label,tag,model);
        if(oberon_grab){
            struct Variant {const char* model;uint16_t profile;};
            static constexpr Variant variants[]={{"kja_obr135",KJA_CR_P_OBERON135},{"kja_obr160",KJA_CR_P_OBERON_F}};
            for(const auto& v:variants)if(!kja_cr02::Creature::_stricmp_portable(v.model,model)){
                const int q=T.find_profile(v.profile);
                if(q>=0){const auto& c=T.cr[size_t(q)];if(!kja_cr02::Creature::_stricmp_portable(c.match_label.c_str(),label)&&
                    !kja_cr02::Creature::_stricmp_portable(c.match_tag.c_str(),tag)&&c.model_ok(model)&&T.live_attacks(size_t(q))>0)m=q;}
            }
        }else if(m>=0&&kja_og::extended(T.cr[size_t(m)].profile))m=-1;
        // P14: unknown = -1 = stays on native AI
        if(m<0)for(const kja_cr02::Creature& c:T.cr)if(!kja_cr02::Creature::_stricmp_portable(c.match_label.c_str(),label)){ // repair v002: say WHY (L0/L1b)
            log("CREATURE02 identity refused id=%08x label=%s tag=%s model=%s (row %s wants tag=%s model=%s, live attacks %d): stays native",
                id,label,tag,model,c.id.c_str(),c.match_tag.c_str(),c.match_model.c_str(),T.live_attacks(size_t(&c-T.cr.data())));break;}
        return m;
    }
    bool owns(uint32_t id)const{if(!enabled||!id)return false;for(auto& x:s)if(x.st!=St::Free&&x.id==id)return true;return false;}
    int slot_of(uint32_t id)const{for(int i=0;i<int(KJA_CR_SLOTS);++i)if(s[i].st!=St::Free&&s[i].id==id)return i;return -1;}
    bool attach(int i,uint32_t id,uint32_t gen,uint32_t epoch){
        if(!enabled||i<0||i>=int(KJA_CR_SLOTS)||s[i].st!=St::Free||!epoch)return false;
        const int cr=match(id);if(cr<0){++n.identity_refused;return false;}
        if(T.cr[size_t(cr)].tank()&&(!T.g.souls01||!T.g.souls04||!T.g.rancor01||
                                     !ops.tank_ready||!ops.tank_ready(ops.ctx,id))){
            ++n.identity_refused;return false;
        }
        if(arena[0]&&ops.facts){Facts f{};float h=NAN;  // repair v002: director ground-only rule at RUN time (not only in the tests)
            if(ops.facts(ops.ctx,id,f)&&f.valid){if(ops.above_floor&&!ops.above_floor(ops.ctx,id,&h))h=NAN;
                if(const kja_cr02::SpawnSlot* z=kja_cr02::spawn_refusal(T.spawn,T.cr[size_t(cr)],arena,f.feet.x,f.feet.y,h)){++n.spawn_refused;
                    log("CREATURE02 spawn refused slot=%s.%s kind=%s top=%.1f id=%08x profile=%s feet=(%.2f,%.2f) above_floor=%.2f: creatures spawn on the ground only",
                        z->arena.c_str(),z->id.c_str(),z->kind.c_str(),double(z->top),id,T.cr[size_t(cr)].id.c_str(),double(f.feet.x),double(f.feet.y),double(h));return false;}}}
        V3 seed_feet{};float seed_yaw=0;Facts seed{};
        if(ops.facts&&ops.facts(ops.ctx,id,seed)&&seed.valid){seed_feet=seed.feet;seed_yaw=seed.yaw;}
        if(epochkeep01&&ops.seed_pose&&(!seed.valid||!ops.seed_pose(ops.ctx,id,gen,epoch,seed_feet,seed_yaw))){
            ++n.spawn_refused;log("EPOCHKEEP01 seed_refused slot=%d id=%08x why=ground_or_identity",i,id);return false;}
        if(ops.toughness)ops.toughness(ops.ctx,id,T.cr[size_t(cr)]); // idempotent native base-HP change; no player damage change
        if(ops.facts&&ops.facts(ops.ctx,id,seed)&&seed.valid){seed_feet=seed.feet;seed_yaw=seed.yaw;}
        klor_dead[i]=kja_cr_ack{};
        Slot& x=s[i];x=Slot{}; // fresh owner epoch = fresh sequence space (stale intents fail the identity echo)
        x.st=St::Acquired;x.cr=cr;x.id=id;x.generation=gen;x.owner_epoch=epoch;x.tempo.reset(float(T.cr[size_t(cr)].tempo_a));
        // CRSPAWN01 v001 (Claude 2026-11-10; s12rc3 driven test): the slot started at (0,0,0), the grant carried that to JA and the Souls
        // brain began at the map origin; K2 then refused every position ("ja transform rejected jump=50.39m") and the body idled at its
        // spawn. Seed the slot from the K2 object, which is where the body stands when the native AI is suppressed.
        if(seed.valid){x.feet=seed_feet;x.yaw=seed_yaw;
            log("CREATURE02 seed slot=%d id=%08x feet=(%.2f,%.2f,%.2f) yaw=%.2f (CRSPAWN01)",i,id,double(x.feet.x),double(x.feet.y),double(x.feet.z),double(x.yaw));}
        ++n.attaches;log("CREATURE02 acquire slot=%d id=%08x profile=%s epoch=%u",i,id,T.cr[size_t(cr)].id.c_str(),epoch);return true;
    }
    // Cancel tokens and cues FIRST, then release (plan 1.3.11 / 12). The native clip/death/AI takes over again.
    void release(int i,const char* why){
        Slot& x=s[i];if(x.st==St::Free)return;
        if(ops.capture_release)ops.capture_release(ops.ctx,x.id,why);
        if(T.g.klor01&&x.cr>=0&&T.cr[size_t(x.cr)].profile==KJA_CR_P_KLORSLUG&&!strcmp(why,"death")){
            klor_dead[i]=kja_cr_ack{};klor_dead[i].owner_epoch=x.owner_epoch;
            klor_dead[i].creature_status=KJA_CR_ST_DEAD;klor_dead[i].hp_bucket=0;
            log("KLOR01 death_ack slot=%d id=%08x epoch=%u",i,x.id,x.owner_epoch);
        }
        // ENEMY01 may release before this layer sees its last K2 frame.
        // Confirm death from live facts; never invent a death sound on despawn/load.
        if(sound_enabled&&!x.audio.dead&&(!strcmp(why,"death")||!strcmp(why,"enemy01"))&&ops.facts){
            Facts dead{};if(ops.facts(ops.ctx,x.id,dead)&&dead.valid&&dead.area==area&&
               (dead.hp<=0||(dead.status&KJA_CR_ST_DEAD))){x.audio.dead=true;sound_event(x,kja_crsound::Death,"confirmed_death_on_release");}}
        if(x.tempo.res.live){x.tempo.refund(x.tempo.res.seq);++n.token_refunds;}
        if(ops.cue){ops.cue(ops.ctx,x.id,CUE_CLEAR,0,0,0);++n.clears;}
        if(x.playing&&ops.stop)ops.stop(ops.ctx,x.id);
        if(x.special_armed&&ops.set_local){ops.set_local(ops.ctx,x.id,ICH_LOCAL,0);clear31(x);++n.disarms;} // ichor disarmed first
        if(borhek_gp1110&&x.cr>=0&&T.cr[size_t(x.cr)].profile==KJA_CR_P_BORHEK&&T.cr[size_t(x.cr)].borhek_gp1110&&
           (!std::strcmp(why,"death")||!std::strcmp(why,"enemy01"))&&ops.present_death)
            ops.present_death(ops.ctx,x.id,x.generation,x.owner_epoch);
        if(epochkeep01)log("EPOCHKEEP01 release why=%s slot=%d id=%08x",why,i,x.id);
        log("CREATURE02 release slot=%d id=%08x why=%s state=%s",i,x.id,why,st_name(x.st));
        x=Slot{};++n.releases;
    }
    void release_all(const char* why){for(int i=0;i<int(KJA_CR_SLOTS);++i)release(i,why);for(auto& d:klor_dead)d=kja_cr_ack{};ledger.reset();
        for(auto& v:knock_victims)v={};
        // RANCORSCOOP: ownership retirement is not a producer-ring restart.
        // Keep the consumed ordinal; strikes() resets it only on an actual producer session/head reset.
        if(testfix12l_logs&&ack_strike)log("RANCORSCOOP ring_watermark reason=%s session=%u consumed=%u",why,ja_session,ack_strike);
    }
    double unpaused_at(uint64_t qpc)const{ // map a JA qpc onto the K2 unpaused clock (strike age, S1/S2)
        if(!nst)return unpaused_ms;const Stamp* best=nullptr;
        for(int k=0;k<nst;++k){const Stamp& st=stamps[k];if(st.qpc<=qpc&&(!best||st.qpc>best->qpc))best=&st;}
        if(!best){const Stamp* old=&stamps[0];for(int k=0;k<nst;++k)if(stamps[k].qpc<old->qpc)old=&stamps[k];return old->unpaused-1e9;}
        double extra=paused?0.0:double(qpc-best->qpc)*1000.0/double(freq?freq:1);
        return best->unpaused+extra;
    }
    void clear31(const Slot& x){if(x.cr>=0&&size_t(x.cr)<T.cr.size()&&T.cr[size_t(x.cr)].ichor_vfx_variant>=0)ops.set_local(ops.ctx,x.id,ICH_LOCAL_VFX,0);} // H-R3
    void disarm_special(Slot& x,const char* why){
        if(!x.special_armed)return;x.special_armed=false;if(ops.set_local){ops.set_local(ops.ctx,x.id,ICH_LOCAL,0);clear31(x);}++n.disarms;
        log("CREATURE02 ichor disarm id=%08x seq=%u why=%s",x.id,x.special_handled,why);}
    bool live_damage()const{return !T.g.damage_disabled&&T.g.phase_qualified;} // L1 gate (plan 1.3.4)
    void frame(const kja_cr_ja* ja,bool ja_fresh,double dt_ms,bool is_paused,uint64_t qpc,uint64_t qpc_freq,uint32_t epoch,uint32_t area_id);
    void ladder(int i);
    void apply_intent(int i,const kja_cr_intent& in);
    void observe(int i);
    void strikes(const kja_cr_ja& ja);
    void publish(uint64_t qpc);
};
}
namespace kja_cr02_native {
inline void Layer::ladder(int i){
    Slot& x=s[i];const kja_cr02::Creature& C=T.cr[size_t(x.cr)];
    switch(x.st){
    case St::Acquired: // suppress native queued attacks (ENEMY01 already refuses rounds for owned bodies; clear the queue too)
        if(!ops.suppress_native||ops.suppress_native(ops.ctx,x.id))x.st=St::Suppressed;break;
    case St::Suppressed:{ // confirm the clip wrapper on THIS body: play the hold clip, then see the owned cursor
        const std::string& hold=C.loco_clip[0].empty()?C.clips[0]:C.loco_clip[0];
        if(!x.confirm_seq){if(ops.play&&ops.play(ops.ctx,x.id,hold.c_str(),0)){x.playing=true;x.loop=true;x.clip_id=uint16_t(C.clip_index(hold.c_str()));
                x.phase=0;x.len=ops.length?ops.length(ops.ctx,x.id,hold.c_str()):0.f;x.confirm_seq=1;++n.plays;}}
        else{float t=0,l=0;const int r=ops.cursor?ops.cursor(ops.ctx,x.id,hold.c_str(),&t,&l):CUR_NONE;
            if(r==CUR_PLAYING){x.st=St::ClipConfirmed;x.clip_state=KJA_CR_CS_PLAYING;}else x.confirm_seq=0;}
        break;}
    case St::ClipConfirmed:{ // arm only when the LIVE gates already refuse this creature's native attacks/rounds
        bool refuse=false,suppress=false;
        const bool ok=ops.gates_installed&&ops.gates_installed(ops.ctx)&&ops.gate_probe&&ops.gate_probe(ops.ctx,x.id,&refuse,&suppress)&&refuse&&suppress;
        if(ok){x.st=St::Armed;log("CREATURE02 armed slot=%d id=%08x live_damage=%d (damage_disabled=%d phase_qualified=%d)",i,x.id,
            int(live_damage()),int(T.g.damage_disabled),int(T.g.phase_qualified));}
        else{++n.arm_refused;if(n.arm_refused==1||!(n.arm_refused%600))log("CREATURE02 arm refused slot=%d id=%08x refuse=%d suppress=%d",i,x.id,int(refuse),int(suppress));}
        break;}
    default:break;
    }
}
inline void Layer::observe(int i){
    Slot& x=s[i];if(!x.playing)return;const kja_cr02::Creature& C=T.cr[size_t(x.cr)];
    if(x.clip_id>=C.clips.size()){x.playing=false;return;}
    const char* name=C.clips[x.clip_id].c_str();float t=0,l=0;
    const int r=ops.cursor?ops.cursor(ops.ctx,x.id,name,&t,&l):CUR_FAULT;
    if(r==CUR_PLAYING){
        if(l>0)x.len=l;
        if(t+.002f<x.phase){ // rewound
            if(x.loop){x.phase_seq++;x.phase=t;x.clip_state=KJA_CR_CS_PLAYING;}
            else{x.clip_state=KJA_CR_CS_REPLACED;x.playing=false;disarm_special(x,"replaced");}
            return;}
        if(t>x.phase+1e-4f)++x.phase_seq; // advanced: paused frames never bump phase_seq
        if(x.clip_state==KJA_CR_CS_STARTED){
            const bool lane_clip=!std::strncmp(name,"zk_",3)||!std::strncmp(name,"kja_drx_",8)||
                !std::strncmp(name,"kja_bom_",8)||!std::strncmp(name,"kja_obr_ramp",12);
            if(lane_clip){
                bool stop=false;
                for(int a:C.attacks){
                    if(!kja_cr02::Creature::_stricmp_portable(name,T.at[size_t(a)].whiff_clip.c_str())){
                        stop=true;break;
                    }
                }
                log("CREATUREAI03 %s id=%08x epoch=%u clip=%s seq=%u phase_ms=%u length_ms=%u loop=%d",
                    stop?"whiff":"play",x.id,x.owner_epoch,name,x.clip_seq,
                    unsigned(t*1000.f+.5f),unsigned(l*1000.f+.5f),int(x.loop));
            }
        }
        x.phase=t;x.clip_state=KJA_CR_CS_PLAYING;return;
    }
    if(r==CUR_NONE&&x.loop){ // loops are replayed on completion (locomotion)
        if(ops.play&&ops.play(ops.ctx,x.id,name,x.loop_ms)){x.phase=0;x.phase_seq++;x.clip_state=KJA_CR_CS_PLAYING;++n.plays;}
        else{x.playing=false;x.clip_state=KJA_CR_CS_INTERRUPTED;}
        return;}
    // a natural end inside this frame (ASSUMED engine behaviour: a finished 0x4B run leaves the list) vs a replacement
    if(r==CUR_NONE&&x.len>0&&x.phase+x.last_dt*x.rate>=x.len-.06f){x.phase=x.len;x.clip_state=KJA_CR_CS_DONE;x.playing=false;++x.phase_seq;return;}
    x.clip_state=KJA_CR_CS_INTERRUPTED;x.playing=false; // replaced by a native clip (knockdown, death, ...) or faulted
    disarm_special(x,"interrupted");
}
inline void Layer::apply_intent(int i,const kja_cr_intent& in){
    if(ops.capture_busy&&ops.capture_busy(ops.ctx,s[i].id))return;
    Slot& x=s[i];const kja_cr02::Creature& C=T.cr[size_t(x.cr)];
    if(in.object_id!=x.id||in.generation!=x.generation||in.owner_epoch!=x.owner_epoch)return;
    x.feet=V3{in.feet.x,in.feet.y,in.feet.z};x.yaw=in.yaw;
    x.souls_attack=in.attack_id;x.souls_segment=int(in.reserved16)-1;x.souls_delay=in.reserved[0]*.001f;
    if(!C.tank()&&!paused&&T.g.rancor01&&in.reserved2&&in.reserved2!=x.shake_done){
        x.shake_done=in.reserved2;
        Facts pl{};const bool rider_known=ops.facts&&ops.facts(ops.ctx,player_id,pl)&&pl.valid&&pl.hp>0;
        const float dx=pl.feet.x-x.feet.x,dy=pl.feet.y-x.feet.y;
        const bool hostile=(x.status&KJA_CR_ST_HOSTILE)&&!(x.status&kja_tame::StatusTamed)&&!(tame_override&&tame_allied[i]);
        if(ride13j&&!hostile){++n.shakes_refused;log("RIDE13J native_shake_refused id=%08x seq=%u hostile=%d tamed=%d ally=%d knockdown=0",x.id,unsigned(in.reserved2),int((x.status&KJA_CR_ST_HOSTILE)!=0),int((x.status&kja_tame::StatusTamed)!=0),int(tame_override&&tame_allied[i]));}
        else if(rider_ms&&C.rider_large()&&rider_known&&pl.area==area&&!(x.status&KJA_CR_ST_FREEZE)&&
           pl.feet.z>x.feet.z+C.h_tell*.5f&&dx*dx+dy*dy<(C.hull_r+2.f)*(C.hull_r+2.f)){
            sound_event(x,kja_crsound::Shake,"accepted_shake_release");
            // RIDE13M: the buck is a red-flash attack: a rider who evades (jumps / rolls / Force jumps / wall-runs off) is not
            // knocked down, and knockdowns never chain (attacker 6 s cooldown + the shared Souls get-up guard).
            const bool evaded=ride13m&&kja_souls01::evading(souls_target_flags);
            const bool cooling=ride13m&&(unpaused_ms<x.knock_after||!souls_guard.can_knockdown(unpaused_ms));
            const bool fx=!evaded&&!cooling&&live_damage()&&ops.red_effect&&ops.red_effect(ops.ctx,player_id);
            if(ride13m){++bucks;if(evaded)++bucks_evaded;if(fx){x.knock_after=unpaused_ms+6000.;souls_guard.applied(unpaused_ms,true);++n.effects;}}
            log("RANCOR01 shake id=%08x player=%08x seq=%u knockdown=%d damage=0 dwell_ms=%u evaded=%d cooldown=%d",x.id,player_id,
                unsigned(in.reserved2),int(fx),rider_for(x.cr),int(evaded),int(cooling));
        }
    }
    // RIDE13M buck tell: the player has been on this creature's back for its dwell and it rears (Bellow on its shake clip):
    // a red flash (the K2 red-tell VFX through the same cue route as every red row) so the throw-off reads as a red attack.
    if(!C.tank()&&ride13m&&rider_ms&&T.g.rancor01&&C.rider_large()&&!paused&&(x.status&KJA_CR_ST_HOSTILE)&&!(x.status&kja_tame::StatusTamed)&&!(tame_override&&tame_allied[i])){
        Facts pl{};const bool on_back=ops.facts&&ops.facts(ops.ctx,player_id,pl)&&pl.valid&&pl.hp>0&&pl.area==area&&
            pl.feet.z>in.feet.z+C.h_tell*.5f&&(pl.feet.x-in.feet.x)*(pl.feet.x-in.feet.x)+(pl.feet.y-in.feet.y)*(pl.feet.y-in.feet.y)<(C.hull_r+2.f)*(C.hull_r+2.f);
        if(!on_back)x.on_back_since=-1;else if(x.on_back_since<0)x.on_back_since=unpaused_ms;
        if(on_back&&!C.shake_clip.empty()&&in.clip_seq&&in.clip_seq!=x.buck_clip&&in.attack_state==uint16_t(kja_cr02::Att::Bellow)&&
           in.clip_id<C.clips.size()&&!kja_cr02::Creature::_stricmp_portable(C.clips[in.clip_id].c_str(),C.shake_clip.c_str())&&
           unpaused_ms-x.on_back_since>=buck_tell_gate_ms(x.cr)){
            x.buck_clip=in.clip_seq;const bool cue=ops.cue&&ops.cue(ops.ctx,x.id,CUE_RED_ON,0,800,0);if(cue)++n.cues;
            const double on_ms=unpaused_ms-x.on_back_since;
            log("RIDE13M buck_tell id=%08x clip=%s dwell_ms=%u on_back_ms=%u gate_ms=%u hastened=%d red=%d",x.id,C.shake_clip.c_str(),rider_for(x.cr),
                unsigned(on_ms),unsigned(buck_tell_gate_ms(x.cr)),int(on_ms<double(rider_for(x.cr))-250.0),int(cue));
        }
    }
    // clip wrapper: whitelisted names per profile; v1 attacks play at native length; loops take their rate from speed
    const kja_cr02::Attack* authored_move=in.attack_id<T.at.size()&&T.at[in.attack_id].cr==x.cr
        ? &T.at[in.attack_id] : nullptr;
    const bool authored_run=authored_move&&authored_move->charge_loop_mps>0&&
        in.clip_id<C.clips.size()&&(in.flags&KJA_CR_IF_LOOP)&&
        !kja_cr02::Creature::_stricmp_portable(C.clips[in.clip_id].c_str(),
            authored_move->seg[authored_move->nseg-1].clip);
    if(in.clip_seq&&in.clip_seq!=x.clip_seq_handled){
        x.clip_seq_handled=in.clip_seq;x.clip_seq=in.clip_seq;x.clip_id=in.clip_id;x.phase=0;x.playing=false;
        if(in.clip_id>=C.clips.size()){x.clip_state=KJA_CR_CS_REFUSED;++n.refused_clips;}
        else{const char* name=C.clips[in.clip_id].c_str();const bool loop=(in.flags&KJA_CR_IF_LOOP)!=0;uint32_t ms=in.clip_ms;
            const float len=ops.length?ops.length(ops.ctx,x.id,name):0.f;
            if(authored_run&&len>0){
                const float rate=kja_cr02::clampf(float(in.speed_cms)*.01f/authored_move->charge_loop_mps,.4f,2.5f);
                ms=uint32_t(len/rate*1000.f+.5f);
            }else if(loop&&in.speed_cms>0&&len>0){const float native=(!kja_cr02::Creature::_stricmp_portable(name,C.loco_clip[2].c_str()))?C.run_native:C.walk_native;
                ms=uint32_t(kja_cr02::clampf(len*native/(float(in.speed_cms)*.01f),len*.4f,len*2.5f)*1000.f);}
            if(len<=0||!ops.play||!ops.play(ops.ctx,x.id,name,ms)){x.clip_state=KJA_CR_CS_REFUSED;++n.refused_clips;}
            else{x.playing=true;x.loop=loop;x.loop_ms=ms;x.len=len;x.rate=ms?len/(float(ms)*.001f):1.f;x.clip_state=KJA_CR_CS_STARTED;++n.plays;}}
    }else if((in.flags&KJA_CR_IF_STOP_CLIP)&&x.playing){if(ops.stop)ops.stop(ops.ctx,x.id);x.playing=false;x.clip_state=KJA_CR_CS_DONE;}
    if(authored_run&&x.playing&&x.loop&&x.len>0&&in.speed_cms&&ops.retime_loop){
        const float rate=kja_cr02::clampf(float(in.speed_cms)*.01f/authored_move->charge_loop_mps,.4f,2.5f);
        const uint32_t ms=uint32_t(x.len/rate*1000.f+.5f);
        if(std::fabs(rate-x.rate)>std::max(.02f,x.rate*.05f)&&
           ops.retime_loop(ops.ctx,x.id,C.clips[x.clip_id].c_str(),ms)){
            x.loop_ms=ms;x.rate=rate;
        }
    }
    // BORHEK_GP1110: request_clip deliberately deduplicates loops, so speed changes used to leave the FIRST rate forever.
    // Retime only genuine gaits; a looping ready/recovery pose never inherits walk speed.
    if(borhek_gp1110&&C.borhek_gp1110&&C.profile==KJA_CR_P_BORHEK&&x.playing&&x.loop&&x.clip_id<C.clips.size()&&x.len>0&&in.speed_cms){
        const char* name=C.clips[x.clip_id].c_str();const bool run=!kja_cr02::Creature::_stricmp_portable(name,C.loco_clip[2].c_str());
        const bool walk=!kja_cr02::Creature::_stricmp_portable(name,C.loco_clip[1].c_str());
        if(run||walk){const float native=run?C.run_native:C.walk_native;
            const uint32_t ms=uint32_t(kja_cr02::clampf(x.len*native/(in.speed_cms*.01f),x.len*.4f,x.len*2.5f)*1000.f);
            const float rate=x.len/(std::max(1u,ms)*.001f);
            if(std::fabs(rate-x.rate)>std::max(.02f,x.rate*.05f)&&ops.retime_loop&&ops.retime_loop(ops.ctx,x.id,name,ms)){
                x.loop_ms=ms;x.rate=rate;
                log("BORHEK_GP1110 gait id=%08x clip=%s speed_cms=%u native_mps=%.2f rate=%.3f duration_ms=%u",x.id,name,unsigned(in.speed_cms),double(native),double(rate),ms);
            }
        }
    }
    // Reservation lease (safety net): a live reservation while JA reports no attack in flight (READY/REST/BELLOW/STAGGER)
    // for > 1 s is refunded (combo reservations precede their commit by <= 0.5 s).
    {const bool in_flight=in.attack_state>=uint16_t(kja_cr02::Att::Tell)&&in.attack_state<=uint16_t(kja_cr02::Att::Chain);
     if(x.tempo.res.live&&!in_flight){x.res_idle_ms+=paused?0.0:last_frame_ms;if(x.res_idle_ms>1000.0){x.tempo.refund(x.tempo.res.seq);++n.token_refunds;x.res_idle_ms=0;
         log("CREATURE02 reservation lease expired id=%08x",x.id);}}
     else x.res_idle_ms=0;}
    // TEMPO natural: sequence reservation (a combo commits only when tokens >= beats) and refunds
    if(in.reserve_seq&&(in.reserve_seq!=x.res_seq||(in.reserve_cancel&&!x.res_cancel))){
        if(in.reserve_seq!=x.res_seq){x.res_seq=in.reserve_seq;x.res_cancel=false;
            if(in.reserve_cancel){x.res_result=KJA_CR_RR_REFUNDED;x.res_cancel=true;}
            else{x.res_tokens=in.reserve_tokens;x.res_result=uint8_t(x.tempo.reserve(in.reserve_seq,in.reserve_tokens)?KJA_CR_RR_GRANTED:KJA_CR_RR_REFUSED);}}
        else{x.tempo.refund(in.reserve_seq);x.res_cancel=true;x.res_result=KJA_CR_RR_REFUNDED;}
    }
    // cue wrapper: red/open level flags (temporary duration effects, cleared by creator when they fall)
    const bool red=(in.flags&KJA_CR_IF_RED)!=0,open=(in.flags&KJA_CR_IF_OPEN)!=0;
    const bool hammerfall = feelbook_hammerfall && T.g.souls01 && C.id == "rancor" &&
        in.attack_id < T.at.size() && T.at[in.attack_id].cr == x.cr &&
        T.at[in.attack_id].id == "red_hammerfall";
    if(red!=x.red||open!=x.open){if(ops.cue){ops.cue(ops.ctx,x.id,CUE_CLEAR,0,0,0);++n.clears;
            if (red && (!hammerfall || !x.red)) {
                const int tell_ms = hammerfall ? 1450 : (T.g.souls01 ? 800 : 3000);
                const bool cue = ops.cue(ops.ctx, x.id, CUE_RED_ON, 0, tell_ms, 0);
                ++n.cues;
                if (hammerfall) log("FEELBOOK01 hammerfall id=%08x cue_accepted=%d duration_ms=%d",
                                    x.id, int(cue), tell_ms);
            }if(open){ops.cue(ops.ctx,x.id,CUE_OPEN_ON,0,4000,0);++n.cues;}}
        x.red=red;x.open=open;}
    sound_intent(x,in); // CRSOUND01: state edges after native clip acceptance
    for(const kja_cr_cue& q:in.cues){if(!q.cue_seq||int16_t(uint16_t(q.cue_seq-x.cue_done))<=0)continue;
        if((sound_enabled||hammerfall)&&paused&&q.kind==KJA_CR_CK_SOUND)break; // leave FIFO unacknowledged until resume
        x.cue_done=q.cue_seq;
        if(q.kind==KJA_CR_CK_SOUND){if(q.sound_id<C.sounds.size()&&ops.sound){
            const auto& name=C.sounds[q.sound_id];
            // Reuse the move's time-zero FIFO cue and its sequence acknowledgement.
            if (hammerfall && q.mode == 0 && name == "kjs_red01" &&
                ops.sound(ops.ctx, name.c_str(), x.feet)) {
                ++n.sounds;
                log("FEELBOOK01 hammerfall id=%08x red_audio=%s seq=%u", x.id, name.c_str(),
                    unsigned(q.cue_seq));
                continue;
            }
            if(sound_enabled&&kja_crsound::live_bank(C.id.c_str())&&(name=="kjs_red01"||name=="kjs_atk01")){
                const kja_cr02::Attack* move=in.attack_id<T.at.size()&&T.at[in.attack_id].cr==x.cr?&T.at[in.attack_id]:nullptr;
                // Red tell wins; delayed generic attack cue is not another roar during a red.
                if(q.mode==2){if(!x.audio.first){x.audio.first=true;
                    sound_event(x,kja_crsound::Roar,"first_sight_los");x.audio.idle_after=unpaused_ms+8000+(x.id%5000);}}
                else if(!move&&q.mode==1)sound_event(x,kja_crsound::Tell,"offscreen_warning");
                else if(move&&(name=="kjs_red01"||!move->red))sound_event(x,
                    move->id=="breath"?kja_crsound::BreathTell:kja_crsound::Tell,"brain_cue_once");
            }else{ops.sound(ops.ctx,name.c_str(),x.feet);++n.sounds;}}}
        else if(q.kind==KJA_CR_CK_SHAKE){ // C12: one shake per gap per creature, only within range of the player
            if(q.vfx_id<C.vfx.size()&&ops.cue&&unpaused_ms-x.shake_at>=double(T.g.shake_gap_ms)
                &&(!ops.near_player||ops.near_player(ops.ctx,x.id,T.g.shake_range_m))){
                x.shake_at=unpaused_ms;ops.cue(ops.ctx,x.id,CUE_SHAKE,C.vfx[q.vfx_id],int(T.g.shake_range_m*1000.f),0);++n.cues;}
            else ++n.shakes_refused;}
        else if(q.kind==KJA_CR_CK_VFX_AT){if(q.vfx_id<C.vfx.size()&&ops.cue){
            ops.cue(ops.ctx,x.id,q.mode==7?CUE_TREMOR:CUE_VFX_AT,C.vfx[q.vfx_id],q.dur_ms,q.fwd_cm);++n.cues;}}}
    // special queue (director exception, Oberon ichor): one native add_cast per spray, >= special_gap_ms apart, paid by
    // ONE natural token at spray start (rancor lane k2.tempo_cost=1; an empty bucket = presentation-only spray, C8).
    // Order: the local is armed BEFORE add_cast; a refused cast disarms it again. Tick bits go through the same local.
    if(in.special_seq&&in.special_seq!=x.special_handled&&in.special_kind==1){
        x.special_handled=in.special_seq;x.special_ticks=0;disarm_special(x,"new_spray");
        const bool gap=unpaused_ms-x.special_at>=double(T.g.special_gap_ms);
        const uint32_t cast_target=tame_override?tame_targets[i].id:player_id;
        kja_cr_strike cast_check{};cast_check.attacker=x.id;cast_check.target=cast_target;
        const bool valid_target=(!tame_override||(tame_targets[i].valid&&!tame_targets[i].follow))
            &&(!ops.opposition||ops.opposition(ops.ctx,cast_check));
        if(valid_target&&gap&&T.g.ichor_spell&&ops.add_cast&&ops.set_local&&x.st==St::Armed&&live_damage()&&x.tempo.take_single()){
            const kja_cr02::Creature& Cv=T.cr[size_t(x.cr)]; // H-R3: phase + variant for kcr_p_ichor v003, written before local 30
            x.ich_phase=uint8_t(std::max(int(x.ich_phase),ich_phase_index(x.hp,x.max_hp,Cv.phase_hp)));
            const bool v31=Cv.ichor_vfx_variant<0||ops.set_local(ops.ctx,x.id,ICH_LOCAL_VFX,ich_pack31(Cv.ichor_vfx_variant,x.ich_phase));
            if(v31&&ops.set_local(ops.ctx,x.id,ICH_LOCAL,ich_value(in.special_seq,0))){x.special_armed=true;
                if(ops.add_cast(ops.ctx,i,x.id,T.g.ichor_spell,cast_target)>0){x.special_at=unpaused_ms;x.special_until=unpaused_ms+3500.0;++n.casts;
                    log("CREATURE02 ichor cast id=%08x seq=%u spell=%u local=%d local31=%d",x.id,in.special_seq,T.g.ichor_spell,ich_value(in.special_seq,0),
                        Cv.ichor_vfx_variant<0?-1:ich_pack31(Cv.ichor_vfx_variant,x.ich_phase));}
                else{disarm_special(x,"cast_refused");x.tempo.give_back();++n.token_refunds;++n.specials_refused;}}
            else{ // A local write can partly succeed before reporting failure; clear both pieces before refunding.
                ops.set_local(ops.ctx,x.id,ICH_LOCAL,0);clear31(x);x.special_armed=false;
                x.tempo.give_back();++n.token_refunds;++n.specials_refused;}}
        else ++n.specials_refused;
    }
    if(x.special_armed&&in.special_seq==x.special_handled&&(in.special_ticks&7)!=x.special_ticks&&ops.set_local){
        x.special_ticks=uint8_t((x.special_ticks|in.special_ticks)&7); // bits only ever accumulate; <= 3 ticks per spray
        ops.set_local(ops.ctx,x.id,ICH_LOCAL,ich_value(in.special_seq,x.special_ticks));}
    if(x.special_armed&&unpaused_ms>x.special_until)disarm_special(x,"spray_over");
}
inline bool Layer::knock_hit(Slot& x,const kja_cr_strike& st,const kja_cr02::Attack& a,kja_cr_verdict& v){
    const unsigned ms=kja_knock01::duration(T.cr[size_t(x.cr)],a);const int si=int(&x-s);
    if(!ms)return false; // light / small / non-claw row: never a knockdown by design (not a refusal)
    if(!ops.knock){knock_refused(si,st,a,1,"no_route");return false;}
    if(unpaused_ms<x.knock_after){knock_refused(si,st,a,2,"attacker_cooldown");return false;}
    Facts f{};if(!ops.facts||!ops.facts(ops.ctx,st.target,f)||!f.valid||f.hp<=0||f.area!=area){knock_refused(si,st,a,3,"target_facts");return false;}
    const bool down=(f.status&KJA_CR_ST_FREEZE)!=0||
        (st.target==player_id&&(player_status&(KJA_CR_PS_KNOCKDOWN|KJA_CR_PS_HELD|KJA_CR_PS_DEAD)));
    kja_knock01::Victim* victim=nullptr;
    for(auto& g:knock_victims)if(g.host==host_epoch&&g.area==area&&g.id==st.target&&g.gen==st.target_generation){victim=&g;break;}
    if(!victim)for(auto& g:knock_victims)if(!g.id||g.recovery.allow(unpaused_ms,g.recovery.was_down)){victim=&g;break;}
    if(!victim){knock_refused(si,st,a,4,"victim_table_full");return false;}
    if(down){knock_refused(si,st,a,5,"target_down");return false;}
    if(victim->id==st.target&&victim->gen==st.target_generation&&!victim->recovery.allow(unpaused_ms,down)){knock_refused(si,st,a,6,"victim_immunity");return false;}
    if(!ops.knock(ops.ctx,st.target,ms)){knock_refused(si,st,a,7,"native_effect_absent");return false;}
    *victim={host_epoch,area,st.target,st.target_generation,{}};victim->recovery.start(unpaused_ms,ms);
    x.knock_after=unpaused_ms+6000.;v.flags|=uint8_t(KJA_CR_VF_KNOCKDOWN|((ms-1500u)/500u<<3));v.reserved=st.target_generation;v.qpc=st.qpc;++n.effects;
    log("KNOCK01 hit attacker=%08x target=%08x profile=%u move=%s ms=%u cooldown_ms=6000 immunity_ms=1500 d20=%u damage=%d red=%d route=knock02",
        st.attacker,st.target,unsigned(T.cr[size_t(x.cr)].profile),a.id.c_str(),ms,unsigned(v.natural),int(v.damage),int(a.red));
    return true;
}
inline bool tank_permit_matches(const TankPermit& permit,const kja_cr_strike& hit,
                                kja_tank02::Fire fire,double impact_at){
    const auto& r=permit.release;
    return r.seq&&hit.seq>r.seq&&hit.sequence_id==r.seq&&
        hit.producer_session==r.producer_session&&hit.host_epoch==r.host_epoch&&hit.owner_epoch==r.owner_epoch&&
        hit.attacker==r.attacker&&hit.attacker_generation==r.attacker_generation&&
        hit.target==r.target&&hit.target_generation==r.target_generation&&hit.clip_seq==r.clip_seq&&
        hit.clip_id==r.clip_id&&hit.attack_id==r.attack_id&&hit.beat==r.beat&&
        hit.expected_item==r.expected_item&&hit.item_revision==r.item_revision&&
        kja_tank02::live_age(fire,impact_at-permit.at_ms);
}
inline void Layer::strikes(const kja_cr_ja& ja){
    if(T.g.souls01&&(paused||!souls_enabled)){
        for(auto& slot:s)for(auto& permit:slot.tank_permits)permit={};
        ack_strike=ja.strike_head;return;
    }
    if(ja.producer_session!=ja_session){ja_session=ja.producer_session;ack_strike=0;}
    if(ja.strike_head<ack_strike)ack_strike=0;
    if(ja.strike_head-ack_strike>KJA_CR_STRIKES){n.lost_strikes+=ja.strike_head-ack_strike-KJA_CR_STRIKES;ack_strike=ja.strike_head-KJA_CR_STRIKES;}
    kja_cr02::LedgerCtx c;c.host_epoch=host_epoch;c.player_id=player_id;c.player_generation=player_gen;c.unpaused_ms=unpaused_ms;
    c.grace_ms=T.g.strike_grace_ms;c.phase_window=T.g.phase_window;
    for(int i=0;i<int(KJA_CR_SLOTS);++i){const Slot& x=s[i];c.slot[i].armed=x.st==St::Armed&&(!T.g.rancor01||!(x.status&KJA_CR_ST_FREEZE))&&(!ops.capture_busy||!ops.capture_busy(ops.ctx,x.id));c.slot[i].object_id=x.id;c.slot[i].generation=x.generation;
        c.slot[i].owner_epoch=x.owner_epoch;c.slot[i].clip_seq=x.clip_seq;c.slot[i].phase_seq=x.phase_seq;c.slot[i].profile=x.cr>=0?T.cr[size_t(x.cr)].profile:0;
        c.slot[i].custom_target=tame_override;c.slot[i].target=tame_targets[i].id;c.slot[i].target_generation=tame_targets[i].generation;}
    for(uint32_t q=ack_strike+1;q<=ja.strike_head;++q){
        const kja_cr_strike& st=ja.strikes[q%KJA_CR_STRIKES];ack_strike=q;
        if(st.seq!=q){++n.lost_strikes;continue;}
        kja_cr_verdict v{};v.strike_seq=st.seq;v.producer_session=st.producer_session;v.owner_epoch=st.owner_epoch;v.attacker=st.attacker;
        v.target=st.target;v.token=st.token;v.slot=st.slot;
        c.strike_unpaused_ms=unpaused_at(st.qpc);
        uint16_t status=ledger.check(st,ja.producer_session,c);
        if(status==KJA_CR_VS_R_EPOCH&&testfix12l_logs)
            log("RANCORSCOOP epoch_reject strike=%u host=%u/%u owner=%u/%u watermark=%u",st.seq,st.host_epoch,host_epoch,st.owner_epoch,st.slot<KJA_CR_SLOTS?s[st.slot].owner_epoch:0u,ack_strike);
        if(status==KJA_CR_VS_ROLLED&&(st.flags&kja_tank02::ImpactMask)&&(!T.g.souls01||!T.g.souls04))
            status=KJA_CR_VS_R_PHASE;
        if(status==KJA_CR_VS_ROLLED&&ops.opposition&&!ops.opposition(ops.ctx,st))status=KJA_CR_VS_R_TARGET;
        if(status==KJA_CR_VS_ROLLED&&ops.capture_busy&&ops.capture_busy(ops.ctx,st.attacker))status=KJA_CR_VS_R_GATE;
        if(status==KJA_CR_VS_ROLLED&&ops.capture_filter&&!ops.capture_filter(ops.ctx,st))status=KJA_CR_VS_R_PHASE;
        bool paid=false; // paid: hoisted so a no-roll reject can give the token back
        if(status==KJA_CR_VS_ROLLED){
            Slot& x=s[st.slot];
            if(T.g.souls01){
                const bool row=st.attack_id<T.at.size()&&T.at[st.attack_id].cr==x.cr&&st.clip_id==x.clip_id;
                const auto fire=row?T.at[st.attack_id].tank_fire():kja_tank02::Fire::None;
                const bool projectile=fire!=kja_tank02::Fire::None;
                const bool release=st.flags==kja_tank02::Release;
                const bool impact=st.flags==kja_tank02::Impact;
                if(projectile||release||impact){
                    if(!projectile||(!release&&!impact)||!T.g.souls04||!T.cr[size_t(x.cr)].tank()||
                       st.beat>=T.at[st.attack_id].nbeat||st.attack_id!=x.souls_attack||
                       st.token||st.dc||st.fx_ms||st.effect_kind||
                       !(x.status&KJA_CR_ST_HOSTILE)||(x.status&(KJA_CR_ST_DEAD|KJA_CR_ST_CONFUSION))||
                       !std::isfinite(st.contact.x)||!std::isfinite(st.contact.y)||!std::isfinite(st.contact.z)||
                       (x.clip_state!=KJA_CR_CS_PLAYING&&x.clip_state!=KJA_CR_CS_DONE)||
                       st.target!=player_id||!souls_target_fresh||st.qpc<=tank_pause_qpc||
                       (player_status&(KJA_CR_PS_KNOCKDOWN|KJA_CR_PS_HELD|KJA_CR_PS_DEAD)))status=KJA_CR_VS_R_PHASE;
                    else if(!live_damage()){status=KJA_CR_VS_DRY;++n.dry;}
                    else{
                        auto& permit=x.tank_permits[st.beat];
                        if(release){
                            uint32_t item=0;
                            const float age=x.phase-st.phase_ms*.001f;
                            if(st.sequence_id||!souls04_window(T.at[st.attack_id],T.cr[size_t(x.cr)],st,
                                x.souls_segment,x.souls_delay)||age<-.002f||age>.25f)status=KJA_CR_VS_R_PHASE;
                            else if(!ops.creature_item||!ops.creature_item(ops.ctx,x.id,&item)||
                                item!=st.expected_item||st.item_revision!=x.item_rev)status=KJA_CR_VS_R_ITEM;
                            else{
                                permit={st,c.strike_unpaused_ms};
                                log("TANKDROID02 armed release=%u slot=%u beat=%u move=%u",st.seq,
                                    unsigned(st.slot),unsigned(st.beat),unsigned(st.attack_id));
                                continue; // acknowledged by the strike watermark, no damage or tempo debit
                            }
                        }else if(!tank_permit_matches(permit,st,fire,c.strike_unpaused_ms))status=KJA_CR_VS_R_PHASE;
                        else{
                            permit={}; // spend the flight permit before any native callback
                            if(kja_tank02::bomb(fire)&&x.tank_blast_clip==st.clip_seq)status=KJA_CR_VS_R_GATE;
                        }
                    }
                }else if(!row)status=KJA_CR_VS_R_PHASE;
                else if(T.g.souls04){if(st.attack_id!=x.souls_attack||!souls04_window(T.at[st.attack_id],T.cr[size_t(x.cr)],st,x.souls_segment,x.souls_delay))status=KJA_CR_VS_R_PHASE;}
                else if(!souls_window(T.at[st.attack_id],T.cr[size_t(x.cr)],st))status=KJA_CR_VS_R_PHASE;
                else if(st.target==player_id&&!souls_target_fresh)status=KJA_CR_VS_R_TARGET;
                if(status==KJA_CR_VS_ROLLED&&T.g.souls04&&T.at[st.attack_id].combo()&&(!st.token||st.sequence_id!=st.token))status=KJA_CR_VS_R_TOKEN;
            }
            if(status!=KJA_CR_VS_ROLLED){v.status=status;v.ordinal=++verdict_head;out.verdicts[v.ordinal%KJA_CR_VERDICTS]=v;++n.rejects;continue;}
            if(st.token){if(x.tempo.live(st.token))paid=x.tempo.consume(st.token);else status=KJA_CR_VS_R_TOKEN;}
            else paid=x.tempo.take_single();
            if(status==KJA_CR_VS_ROLLED&&!paid){status=KJA_CR_VS_TEMPO;v.result=4;v.natural=0;v.flags|=KJA_CR_VF_TEMPO;++n.tempo;} // forced MISS
            else if(status==KJA_CR_VS_ROLLED){
                uint32_t item=0;
                if(!live_damage()){status=KJA_CR_VS_DRY;++n.dry;} // damage_disabled or phase not yet qualified (L1)
                else if(!ops.creature_item||!ops.creature_item(ops.ctx,x.id,&item)||item!=st.expected_item||st.item_revision!=x.item_rev)status=KJA_CR_VS_R_ITEM;
                else{uint8_t result=0,natural=0;int16_t damage=0;bool killed=false;
                    const kja_cr02::Attack* move=T.g.souls01?&T.at[size_t(st.attack_id)]:nullptr;
                    const bool red=move&&souls_enabled&&move->red;
                    // CREATURE13M v002: the automatic red route is for hostile creatures; a tamed / allied beast's red keeps
                    // the v001 d20 + TAMEFEEL troop scale (CB01 forbids combining souls01_red with the tame scale).
                    const bool auto_red=red13m&&!((x.status&kja_tame::StatusTamed)||(tame_override&&st.slot<KJA_CR_SLOTS&&tame_allied[st.slot]));
                    auto* guard=&souls_guard;
                    if(st.target!=player_id){guard=nullptr;
                        for(auto& z:npc_guards)if(z.epoch==host_epoch&&z.area==area&&z.target==st.target&&z.generation==st.target_generation){guard=&z;break;}
                        if(!guard)for(auto& z:npc_guards)if(!z.target||(unpaused_ms>=z.hit_after&&unpaused_ms>=z.knockdown_after)){
                            z.bind(host_epoch,area,st.target,st.target_generation);guard=&z;break;}}
                    Facts defender{};const bool npc_ok=st.target!=player_id&&ops.facts&&ops.facts(ops.ctx,st.target,defender)&&defender.valid;
                    int r=-1;
                    if(red){
                        result=4; // evasion/cooldown miss; RANCOR01 accepted contacts use the ordinary K2 d20 route
                        const bool down=st.target==player_id?(player_status&(KJA_CR_PS_KNOCKDOWN|KJA_CR_PS_HELD))!=0:
                            (defender.status&(KJA_CR_ST_KNOCKDOWN|KJA_CR_ST_HELD|KJA_CR_ST_STUN))!=0;
                        const bool continuation=ops.capture_combo&&ops.capture_combo(ops.ctx,st);
                        const bool target_fresh=st.target==player_id?souls_target_fresh:npc_ok;
                        const uint32_t evasion=st.target==player_id?souls_target_flags:0u;
                        if(!guard||!(continuation?(target_fresh&&!kja_souls01::evading(evasion)):guard->allow(unpaused_ms,target_fresh,evasion,down))){r=0;++souls_evades;
                            if(auto_red){++red_evades; // v002: only reason=evading is a real evasion; the others are guard refusals
                                const char* why=!guard?"no_guard":kja_souls01::evading(evasion)?"evading":(!continuation&&down)?"down":
                                    !target_fresh?"stale":(!continuation&&unpaused_ms<guard->hit_after)?"hit_cooldown":"unbound";
                                log("RED13M evaded attacker=%08x target=%08x move=%s seq=%u flags=%08x down=%d reason=%s",st.attacker,st.target,move->id.c_str(),st.seq,evasion,int(down),why);}}
                        else if(T.g.rancor01&&!auto_red){r=ops.roll?ops.roll(ops.ctx,st,&result,&natural,&damage,&killed):-1;++n.rolls;}
                        else if(ops.red_roll){r=ops.red_roll(ops.ctx,st,move->souls_damage_milli,&result,&natural,&damage,&killed);
                            // CREATURE13M: no d20 for a designated red move; K2's damage path with its mitigation, scaled by the row.
                            if(auto_red&&r>=0){++red_autos;log("RED13M auto_hit attacker=%08x target=%08x move=%s seq=%u result=%u damage=%d scale_milli=%d killed=%d",
                                st.attacker,st.target,move->id.c_str(),st.seq,unsigned(result),int(damage),move->souls_damage_milli,int(killed));}}
                    }else{r=ops.roll?ops.roll(ops.ctx,st,&result,&natural,&damage,&killed):-1;++n.rolls;}
                    if(r<0)status=KJA_CR_VS_R_NATIVE;
                    else{v.result=result;v.natural=natural;v.damage=damage;if(killed)v.flags|=KJA_CR_VF_KILLED;
                        if(r==1&&damage>0&&st.flags==kja_tank02::Impact&&move&&kja_tank02::bomb(move->tank_fire())){
                            x.tank_blast_clip=st.clip_seq; // at most one damaging bomb per committed salvo
                            v.qpc=st.qpc;
                        }
                        const bool hit_audio=kja_hitfx::accepted(r,result,damage,st.target,player_id)&&ops.hit_feedback
                            &&ops.hit_feedback(ops.ctx,st,int(damage),killed);
                        if(!hit_audio&&r==1&&damage>0&&move&&move->id!="breath"){
                             const bool bite=move->id.find("bite")!=std::string::npos||move->id.find("chomp")!=std::string::npos;
                             sound_event(x,bite?kja_crsound::Chomp:kja_crsound::Hit,"accepted_k2_damage");
                         }
                         if(r==1&&red){
                            bool knocked=false;++souls_hits;
                            if(!knock01&&!T.g.rancor01&&!killed&&move->souls_knockdown_ms&&guard->can_knockdown(unpaused_ms)){
                                knocked=ops.red_effect&&ops.red_effect(ops.ctx,st.target);
                                if(knocked){v.flags|=KJA_CR_VF_KNOCKDOWN;++n.effects;}else ++souls_effect_failures;}
                            guard->applied(unpaused_ms,knocked);
                            log("SOULS01 red hit attacker=%08x target=%08x move=%s seq=%u damage=%d knockdown=%d",st.attacker,st.target,move->id.c_str(),st.seq,int(damage),
                                knock01?-1:int(knocked)); // -1: decided by the KNOCK route below (its own KNOCK01 hit / KNOCK02 refused line)
                        }
                        // CREATURE13M v002 (review must-fix 1): a red auto-hit is K2 result 3 (souls01_red record 0x5c=3); it is a
                        // landed contact exactly like a d20 hit, so RANCOR02 sees it (red_lunge first_bite, red_rush smack).
                        const bool red_auto_hit=red&&auto_red&&result==3;
                        const bool captured=r==1&&(result==1||result==2||red_auto_hit)&&ops.capture_contact&&ops.capture_contact(ops.ctx,st,move,killed);
                        if(red_auto_hit&&ops.capture_contact){++red_captures;
                            log("RED13M capture attacker=%08x target=%08x move=%s seq=%u beat=%u result=3 captured=%d calls=%u",st.attacker,st.target,move->id.c_str(),st.seq,unsigned(st.beat),int(captured),red_captures);}
                        // v002: a red non-final beat never knocks down (the final bite does; the continuation bite skips the guard).
                        const bool knock_beat=!(red&&move&&int(st.beat)+1<move->beats());
                        if(!knock_beat&&r==1&&knock01&&!killed&&!captured){++red_deferred;
                            log("RED13M knock_deferred attacker=%08x target=%08x move=%s seq=%u beat=%u beats=%d",st.attacker,st.target,move->id.c_str(),st.seq,unsigned(st.beat),move->beats());}
                        if(r==1&&T.g.rancor01&&move&&!killed&&!captured){
                            bool reacted=false;
                            const bool down=st.target==player_id?(player_status&(KJA_CR_PS_KNOCKDOWN|KJA_CR_PS_HELD))!=0:
                                (defender.status&KJA_CR_ST_FREEZE)!=0;
                            if(!knock01&&move->reaction==2&&!down){
                                reacted=ops.red_effect&&ops.red_effect(ops.ctx,st.target);
                                if(reacted){v.flags|=KJA_CR_VF_KNOCKDOWN;++n.effects;}
                            }else if(move->reaction==1){reacted=ops.stagger&&ops.stagger(ops.ctx,st.target);if(reacted)++n.effects;}
                            if(guard)guard->applied(unpaused_ms,move->reaction==2&&reacted);
                            log("RANCOR01 reaction attacker=%08x target=%08x move=%s d20=%u damage=%d reaction=%u applied=%d",
                                st.attacker,st.target,move->id.c_str(),unsigned(natural),int(damage),unsigned(move->reaction),int(reacted));
                        }
                        if(knock01&&knock_beat&&r==1&&(result==1||result==2||result==3)&&move&&!killed&&!captured){
                            const bool kd=knock_hit(x,st,*move,v);
                            if(kd&&red&&guard)guard->applied(unpaused_ms,true);} // CREATURE13M: the red knockdown arms the shared get-up guard
                        const bool borhek_heavy=!knock01&&!T.g.rancor01&&borhek_gp1110&&move&&T.cr[size_t(x.cr)].borhek_gp1110&&
                            T.cr[size_t(x.cr)].profile==KJA_CR_P_BORHEK&&move->id=="gore";
                        if(r==1&&!red&&borhek_heavy&&!killed&&guard&&guard->can_knockdown(unpaused_ms)){
                            // Successful K2 d20 hit first. Reuse the checked native knockdown route, with its 4 s get-up guard.
                            const bool down=st.target==player_id?(player_status&(KJA_CR_PS_KNOCKDOWN|KJA_CR_PS_HELD))!=0:
                                (defender.status&(KJA_CR_ST_KNOCKDOWN|KJA_CR_ST_HELD|KJA_CR_ST_STUN))!=0;
                            const bool knocked=!down&&ops.red_effect&&ops.red_effect(ops.ctx,st.target);
                            if(knocked){v.flags|=KJA_CR_VF_KNOCKDOWN;++n.effects;guard->applied(unpaused_ms,true);}
                            log("BORHEK_GP1110 heavy id=%08x target=%08x result=%u d20=%u damage=%d knockdown=%d",st.attacker,st.target,unsigned(result),unsigned(natural),int(damage),int(knocked));
                        }
                        if(r==1&&!knock01&&!T.g.rancor01&&!red&&!borhek_heavy&&st.effect_kind==KJA_CR_EK_KNOCKDOWN&&st.dc&&!killed&&ops.effect){
                            const int dc=int(kja_cr02::clampf(float(st.dc),1,60)),fx=int(kja_cr02::clampf(float(st.fx_ms),100,2500)); // MELEE01 clamp
                            if(ops.effect(ops.ctx,st.attacker,st.target,dc,fx)){v.flags|=KJA_CR_VF_KNOCKDOWN;++n.effects;}}}}
            }
        }
        if(status>=10){++n.rejects; // only the originating live lease may receive a rejected strike's token
            const bool same_owner=st.slot<KJA_CR_SLOTS&&st.producer_session==ja_session&&st.host_epoch==host_epoch&&
                s[st.slot].st!=St::Free&&s[st.slot].id==st.attacker&&s[st.slot].generation==st.attacker_generation&&s[st.slot].owner_epoch==st.owner_epoch;
            if(same_owner&&st.token&&s[st.slot].tempo.live(st.token)){s[st.slot].tempo.refund(st.token);++n.token_refunds;}
            if(paid&&same_owner){s[st.slot].tempo.give_back();++n.token_refunds;}} // repair v002: R_ITEM/R_NATIVE after the token was paid
        v.status=status;v.ordinal=++verdict_head;out.verdicts[v.ordinal%KJA_CR_VERDICTS]=v;
    }
}
inline void Layer::frame(const kja_cr_ja* ja,bool ja_fresh,double dt_ms,bool is_paused,uint64_t qpc,uint64_t qpc_freq,uint32_t epoch,uint32_t area_id){
    ++frame_no;freq=qpc_freq?qpc_freq:1;paused=is_paused;last_frame_ms=is_paused?0.0:std::min(std::max(dt_ms,0.0),250.0);
    if(!is_paused&&dt_ms>0)unpaused_ms+=std::min(dt_ms,250.0);
    stamps[ist]=Stamp{qpc,unpaused_ms};ist=(ist+1)%64;if(nst<64)++nst;
    if(!enabled)return;
    if(host_epoch&&epoch!=host_epoch){
        {static unsigned long long tfx12n_last=0ull;if(testfix12l_logs&&area_id!=0x7f000000u&&(qpc-tfx12n_last)>=freq){tfx12n_last=qpc;log("TESTFIX12L creature_epoch old=%u next=%u area=%08x/%08x paused=%d cause=combat_host_epoch (not a load detector)",host_epoch,epoch,area,area_id,int(is_paused));}}
        release_all("host_epoch"); // also changes when CB01 loses/regains JA ownership or a modal opens
    }
    if(area&&area_id!=area)release_all("area");                   // S4
    host_epoch=epoch;area=area_id;
    uint32_t pst=0;const uint32_t pid=ops.player?ops.player(ops.ctx,&pst):0;
    if(pid!=player_id){player_id=pid;++player_gen;}player_status=pst;
    souls_guard.bind(epoch,area_id,player_id,player_gen);
    if(knock01&&!paused)for(auto& g:knock_victims)if(g.id){
        Facts f{};
        if(g.host!=host_epoch||g.area!=area||!ops.facts||!ops.facts(ops.ctx,g.id,f)||!f.valid||f.area!=area||f.hp<=0){g={};continue;}
        const bool down=(f.status&KJA_CR_ST_KNOCKDOWN)!=0;
        g.recovery.observe(unpaused_ms,down);
    }
    for(int i=0;i<int(KJA_CR_SLOTS);++i){Slot& x=s[i];if(x.st==St::Free)continue;++x.frames;
        Facts f{};const bool ok=ops.facts&&ops.facts(ops.ctx,x.id,f);
        if(!ok||!f.valid){release(i,"lost");continue;}
        if(f.hp<=0||(f.status&KJA_CR_ST_DEAD)){if(!x.audio.dead){x.audio.dead=true;sound_event(x,kja_crsound::Death,"k2_death_once");}release(i,"death");continue;}      // S5: native death plays
        if(f.area!=area_id){release(i,"area");continue;}
        if(!(f.status&(KJA_CR_ST_HOSTILE|kja_tame::StatusTamed))){release(i,"hostility");continue;}
        x.status=f.status;x.hp=f.hp;x.max_hp=f.max_hp;x.last_dt=is_paused?0.f:float(std::min(dt_ms,250.0)*.001);
        if(f.status&KJA_CR_ST_FREEZE)disarm_special(x,"status"); // C19: knockdown/stun/... ends the spray
        if(x.hp_last>=0&&f.hp<x.hp_last){++x.damage_seq;x.damage_last=uint16_t(std::min(65535,x.hp_last-f.hp));sound_event(x,kja_crsound::Pain,"k2_hp_decrease");}
        x.hp_last=f.hp;
        uint32_t item=0;if(ops.creature_item&&ops.creature_item(ops.ctx,x.id,&item)&&item!=x.item){x.item=item;++x.item_rev;}
        if(x.st!=St::Armed&&(!epochkeep01||!is_paused))ladder(i);
    }
    const bool ja_ok=(!epochkeep01||!is_paused)&&ja&&ja_fresh&&kja_cr_peer_ok(ja->version,ja->caps)&&ja->rows_hash==T.hash;
    if(is_paused){
        tank_pause_qpc=qpc;
        for(auto& slot:s)for(auto& permit:slot.tank_permits)permit={};
    }
    if(ja&&ja_fresh&&ja->rows_hash!=T.hash)++n.rows_refused;
    if(ja_ok)strikes(*ja);   // strikes FIRST: they were qualified on the lease that is current before JA's newest clip request
    for(int i=0;i<int(KJA_CR_SLOTS);++i){Slot& x=s[i];if(x.st==St::Free)continue;
        if(ja_ok&&(x.st==St::Armed||x.st==St::ClipConfirmed))apply_intent(i,ja->intents[i]);
        if((!epochkeep01||!is_paused)&&(!ops.capture_busy||!ops.capture_busy(ops.ctx,x.id)))observe(i);
        if(ja_ok)sound_phase(x); // CRSOUND01: owned K2 cursor, never a wall-clock attack timer
        x.tempo.advance(is_paused?0.0:dt_ms,is_paused);}
    publish(qpc);
}
inline void Layer::publish(uint64_t qpc){
    out.host_epoch=host_epoch;out.qpc=qpc;out.caps=KJA_CR_CAPS_V001;out.version=KJA_CR_VERSION;out.area_id=area;out.player_id=player_id;
    out.player_generation=player_gen;out.k2_frame=frame_no;out.flags=(enabled?KJA_CR_K_ENABLED:0u)|(paused?KJA_CR_K_PAUSED:0u);
    out.rows_hash=T.hash;out.verdict_head=verdict_head;out.ack_session=ja_session;out.ack_strike=ack_strike;
    for(int i=0;i<int(KJA_CR_SLOTS);++i){const Slot& x=s[i];kja_cr_grant& g=out.grants[i];kja_cr_ack& a=out.acks[i];
        if(x.st==St::Free){g=kja_cr_grant{};a=T.g.klor01?klor_dead[i]:kja_cr_ack{};continue;}
        const kja_cr02::Creature& C=T.cr[size_t(x.cr)];
        g.object_id=x.id;g.generation=x.generation;g.owner_epoch=x.owner_epoch;g.area_id=area;g.profile_id=C.profile;
        g.state=uint16_t(x.st==St::Armed?KJA_CR_G_ARMED:KJA_CR_G_ACQUIRED);g.model_hash=C.model_hash;g.rows_hash=T.hash;
        g.scale_milli=uint16_t(C.scale*1000.f+.5f);g.hull_radius_cm=uint16_t(C.hull_r*100.f+.5f);g.hull_height_cm=uint16_t(C.hull_h*100.f+.5f);
        g.h_tell_cm=uint16_t(C.h_tell*100.f+.5f);g.walk_cms=uint16_t(C.walk*100.f);g.run_cms=uint16_t(C.run*100.f);g.charge_cms=uint16_t(C.charge*100.f);
        g.tempo_a=C.tempo_a;g.difficulty=uint8_t(kja_mdcomp13s1::difficulty?(kja_mdcomp13s1::difficulty_raw>=0?kja_mdcomp13s1::difficulty_raw:1):T.g.difficulty);g.seed=kja_cr02::seed_for(C.profile,x.id,x.generation);
        g.flags=(live_damage()?0u:uint32_t(KJA_CR_GF_DAMAGE_DISABLED))|(tamefeel? kja_tamefeel::Grant:0u);
        if(!rancor_commit_window)g.flags|=kja_cr02::RANCORSCOOP_LEGACY;
        if(!oberon_tracking)g.flags|=kja_og::TrackingOff;
        if(tame_override)kja_tame::encode(g,tame_targets[i],tame_allied[i]);g.feet=kja_vec3{x.feet.x,x.feet.y,x.feet.z};g.yaw=x.yaw;
        // RIDE13M: rows rider_ms per creature (JA: ack.reserved = ride ms). A tamed / allied beast never bucks its rider (director
        // Nov 13: 'hard to stay on the zakkeg while it was tamed ... it was still shaking me off'): 0 = no shake on the JA side.
        a.reserved=T.g.rancor01&&rider_ms&&!(ride13m&&((x.status&kja_tame::StatusTamed)||(tame_override&&tame_allied[i])))?rider_for(x.cr):0;
        a.owner_epoch=x.owner_epoch;a.clip_seq=x.clip_seq;a.clip_id=x.clip_id;a.clip_state=x.clip_state;a.phase_ms=uint32_t(std::max(0.f,x.phase)*1000.f+.5f);
        a.clip_len_ms=uint32_t(x.len*1000.f+.5f);a.phase_seq=x.phase_seq;a.creature_status=x.status;a.player_status=player_status;
        if(ops.capture_busy&&ops.capture_busy(ops.ctx,x.id))a.creature_status|=KJA_CR_ST_HELD; // cancels/refunds JA attack, no native effect invented
        if(tame_override&&tame_targets[i].id!=player_id){
            a.player_status=0;Facts defender{};
            if(tame_targets[i].valid&&ops.facts&&ops.facts(ops.ctx,tame_targets[i].id,defender)&&defender.valid){
                if(defender.status&KJA_CR_ST_KNOCKDOWN)a.player_status|=KJA_CR_PS_KNOCKDOWN;
                if(defender.status&(KJA_CR_ST_HELD|KJA_CR_ST_STUN|KJA_CR_ST_PARALYSIS))a.player_status|=KJA_CR_PS_HELD;
            }
        }
        a.tempo_milli=x.tempo.free_milli();a.hp_bucket=uint8_t(x.max_hp>0?kja_cr02::clampf(float(x.hp)*100.f/float(x.max_hp),0,100):100);
        a.flags=uint8_t((paused?KJA_CR_AF_PAUSED:0)|(live_damage()?0:KJA_CR_AF_DAMAGE_DISABLED));
        a.reserve_seq=x.res_seq;a.reserve_result=x.res_result;a.reserve_tokens=x.res_tokens;a.cue_seq_done=x.cue_done;
        a.damage_seq=x.damage_seq;a.damage_last=x.damage_last;a.special_done=uint16_t(x.special_handled);a.item_id=x.item;a.item_revision=x.item_rev;}
}
} // namespace kja_cr02_native
