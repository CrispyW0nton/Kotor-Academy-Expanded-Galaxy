#pragma once
// DAMAGE01 v002/v003/v004 (Claude 2026-10-09): JKA-mode lethality preset, [kja] kja_lethality = off | native | intense
// (v002 name combat_lethality is still read when kja_lethality is absent; both absent = intense, the shipped default).
// Pure policy (no Windows, no native calls), offline-testable; the INI glue is lethality_native_DAMAGE01_v001.h.
//
// Why (research/damage01_v001, MEASURED from the director's playtest captures 2026-10-05..08, tools/damage_funnel_v002.py):
//   * 20261008T195153 (Peragus 102per, K2 level 1-2, pistol, Defense 15): 1692 owned-NPC seconds (~564 native K2 attacks at
//     one per 3 s round), 345 JA bolts -> 38 K2 contacts (11 %), 94 melee contacts -> 0 K2 rolls (CB01 metadata gate, ENEMY03
//     tag), 34 rolls, 4 hits, 9 HP. Native expectation for the same droid time: ~137 HP.
//   * plcaa arena sessions (K2 level 15, Defense 24): 0.27-0.47 K2 rolls per native round, damage 0.36-0.42 x native; 6 of 54
//     Sith swings ended as final JA saber blocks that K2 never rolled; Oct 5: player HP pinned at 1 under 8-42 damage hits
//     against arena droids/Sith (player Min1HP set outside any ECHANI01 duel).
//   * TEMPO01 forced MISS on 15 of 254 incoming contacts (5.9 %, 21 % in the Oct 6 101per session): saber combos and blaster
//     bursts on a capacity-1 bucket.
//   * v004 (repair_v002, verifier issue 1): the AIDROID02 controller HOLDS most of the JKA trigger presses. Session 195153,
//     14 gunners: 289 shots, 455 held presses (1.57 per shot), 90 bursts (3.2 shots each) on [tactics.mining_mk1] burst=3
//     burst_cooldown_ms=1750: 345 bolts in 1193 owned s = 0.87 per K2 round, below one attack per round even at 100 % contact.
//   * ECHANI01 duel sessions: 0 (Min1HP/yield never armed by ECHANI01). DODGE01 lines: 0. Difficulty: Normal (swkotor2.ini 1).
//
// Rule (director 2026-10-08): K2's d20 stays authoritative. The preset only restores how many attacks REACH K2's own attack
// roll 0x006e0b10 and how often one attacker may attack / be rolled. It never adds HP damage, never skips the roll, and never
// changes K2's damage, Defense, Deflect/Reflect results or the difficulty multiplier. The Echani floors stay duel-only.
//
// Levers (each one also has its own [kja] key; an explicit key always wins over the preset):
//   melee_rolls        ENEMY03 melee contacts reach the d20 (ENEMYAI05 v004 decision D8, [kja] enemy03_contact_rolls default).
//                      v004: without the DROIDMELEE01 capability gate only POSE-MAPPED HUMANOID attackers roll (real strike
//                      animations); see melee_k2 for the rest. With [kja] capability set every ENEMY03 contact rolls.
//   melee_k2           v004: while neither ENEMYAI05 enemy_behaviour nor DROIDMELEE01 capability is configured, a NON-HUMANOID body
//                      (ENEMYAI05 label globs: Droid_*, Lite_Droid_*, Creature_*, ...) that would take a humanoid melee profile
//                      (brawler / melee_*) stays on K2's native combat AI: K2's own round, animation and d20 (exactly native) instead
//                      of an owned JA brawler whose invisible punches could never be rolled. The same rule DROIDMELEE01 G0 and the
//                      ENEMYAI05 selection apply when they are configured (then this lever is inert).
//   player_deflect     0 = no BLASTER01 JA pre-roll deflection while the PLAYER defends; the bolt reaches the body and K2's own
//                      Deflect (results 8/9 inside 0x006e0b10) decides. NPC defenders keep the pre-roll (outgoing unchanged).
//                      v004: also sets the JA K2Deflect bit, so DEFLPRES01 shows K2's deflect as the stock block without a cfg line.
//   aim_floor          floor for the ENEMY02 accuracy (JA NPC stats.aim 0..5) of HOSTILE ranged grants; allies unchanged
//   pace_in            TEMPO01 pace for NPC -> PARTY contacts (the player and companions; kja_companion::direction==2),
//                      attacks per K2 round x capacity; 0 = combat_pace
//   status_s           "DAMAGE01 status" funnel line period (s); 0 = off
//   k2_parry           JA: the player's natural parry of an owned hostile NPC swing goes to K2's d20 (kja_leth::K2Parry)
//   exact_aim          JA: owned hostile shooters aim at the visible hull point on the shot, currentAim pinned (kja_leth::ExactAim)
//   lead               JA: 0..3 = 0 / 50 / 75 / 100 % target lead over the bolt flight time
//   burst_in           TEMPO01 bucket capacity multiplier for NPC -> party contacts (1 = v001; the refill rate is unchanged)
//   min1hp_guard       0 off, 1 log, 2 clear: a player Min1HP clamp that saves the player from a K2 hit outside any duel
//                      (no ECHANI01 session, no K2 forfeit rules, the attacker itself without Min1HP) is logged / cleared once.
//                      v004: never in a module whose scripts set Min1HP for a scripted non-lethal scene (audit list, min1_skip).
//   cooldown_pct       v004: burst cooldown of HOSTILE [tactics.<profile>] grants in percent (100 = the INI value)
//   burst_add          v004: extra shots per burst of HOSTILE [tactics.<profile>] grants (0 = the INI value, cap 15)
//   snap               v004: JA Snap bit (needs exact_aim): first shot of a burst inside 20 deg after <= 200 ms aim settle
//   turn_floor_dps     v004: floor for the deliberate turn rate of HOSTILE tactics grants (0 = the INI value; table 45..180)
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cctype>
#include "../../protocol/kja_lethality_DAMAGE01_v001.h"

namespace kja_lethality {
enum Preset : uint8_t { Off=0, Native=1, Intense=2, PresetCount=3 };
inline const char* preset_name(unsigned p){static const char* const n[PresetCount]={"off","native","intense"};return p<PresetCount?n[p]:"invalid";}
// "off"/"0", "native"/"1", "intense"/"2", case-insensitive, surrounding blanks ignored. Anything else = PresetCount (invalid).
inline uint8_t parse_preset(const char* v){
    if(!v)return PresetCount;
    while(*v==' '||*v=='\t')++v;
    char b[16]{};size_t n=0;
    while(*v&&*v!=' '&&*v!='\t'&&*v!=';'&&*v!='\r'&&*v!='\n'){if(n+1>=sizeof b)return PresetCount;b[n++]=char(std::tolower(static_cast<unsigned char>(*v)));++v;}
    while(*v==' '||*v=='\t')++v;
    if(*v&&*v!=';'&&*v!='\r'&&*v!='\n')return PresetCount;
    if(!std::strcmp(b,"off")||!std::strcmp(b,"0"))return Off;
    if(!std::strcmp(b,"native")||!std::strcmp(b,"1"))return Native;
    if(!std::strcmp(b,"intense")||!std::strcmp(b,"2"))return Intense;
    return PresetCount;
}
enum Min1Guard : uint8_t { GuardOff=0, GuardLog=1, GuardClear=2 };
struct Config {
    uint8_t preset=Off;
    bool melee_rolls=false;          // -> enemy03_contact_rolls default (v004: humanoid-only without [kja] capability)
    bool player_preroll_deflect=true;// BLASTER01 pre-roll deflection for the player-defender (true = v015)
    uint8_t aim_floor=0;             // 0 = profile accuracy (v015)
    float pace_in=0.f;               // 0 = combat_pace (v015)
    uint32_t status_s=0;             // 0 = no status line (v015)
    bool k2_parry=false;             // v003 JA lever (false = v015)
    bool exact_aim=false;            // v003 JA lever (false = v015)
    uint8_t lead=0;                  // v003 JA lever 0..3 (0 = v015)
    uint8_t burst_in=1;              // v003 TEMPO01 incoming capacity multiplier 1..4 (1 = v015)
    uint8_t min1hp_guard=GuardOff;   // v003 (0 = v015)
    bool melee_k2=false;             // v004 non-humanoid melee candidates stay on K2 AI without ENEMYAI05/DROIDMELEE01 (false = v015)
    uint8_t cooldown_pct=100;        // v004 hostile tactics burst cooldown percent 10..100 (100 = v015)
    uint8_t burst_add=0;             // v004 hostile tactics extra shots per burst 0..4 (0 = v015)
    bool snap=false;                 // v004 JA Snap bit (false = v015)
    uint8_t turn_floor_dps=0;        // v004 deliberate turn-rate floor, deg/s (0 = v015)
};
// Preset values chosen from the CTest fire model (tests_DAMAGE01_v001.cpp "fire volume"), which is calibrated on the MEASURED
// AIDROID02 counters of session 195153 (1.57 held presses per shot, 3.2 shots per burst, 0.87 bolts per round):
//   off     = v015 (+ ENEMYAI05 v004) exactly.
//   native  = every NPC attack native K2 would roll reaches the roll about once per round: melee contacts roll (humanoids;
//             non-humanoid brawlers stay native K2), no non-d20 blade defence for the player (bolts: K2 Deflect; swings: K2
//             parry), hostile shooters aim at the hull with 75 % lead and Snap (20 deg / 200 ms), turn >= 120 deg/s, burst
//             cooldown 50 % + 1 shot per burst, incoming TEMPO capacity 2 at combat_pace (refill unchanged), leaked Min1HP
//             cleared outside scripted modules. Model: ~1.0 K2 rolls per native round for an engaged droid gunner.
//   intense = native + no JA spread (aim floor 5), turn >= 150 deg/s, burst cooldown 35 % + 2 shots per burst, and up to 2
//             rolls per K2 round per attacker with a 2-deep burst (Fallen Order pressure; every contact is still K2's own d20
//             and damage). Model: ~1.3 K2 rolls per native round. Lead stays 75 %: the movement model shows 100 % lead is no
//             better once the player reverses or stops.
inline Config defaults(uint8_t preset){
    Config c{};c.preset=preset<PresetCount?preset:uint8_t(Off);
    if(c.preset>=Native){c.melee_rolls=true;c.player_preroll_deflect=false;c.aim_floor=4;c.status_s=30;
        c.k2_parry=true;c.exact_aim=true;c.lead=2;c.min1hp_guard=GuardClear;c.melee_k2=true;c.cooldown_pct=50;c.burst_add=1;
        c.snap=true;c.turn_floor_dps=120;c.burst_in=2;}
    if(c.preset==Intense){c.aim_floor=5;c.pace_in=2.0f;c.burst_in=2;c.cooldown_pct=35;c.burst_add=2;c.turn_floor_dps=150;}
    return c;
}
// The byte published to JA in kja_npc_player.reserved8 (protocol/kja_lethality_DAMAGE01_v001.h). v004: K2Deflect follows the
// player pre-roll lever, so the presentation of K2's deflect never depends on a separate kja.cfg line.
inline uint8_t ja_bits(const Config& c){return kja_leth::pack(c.k2_parry,c.exact_aim,c.lead,!c.player_preroll_deflect,c.snap);}
// ENEMY02 accuracy actually packed into a grant. Allies (COMP01) and a zero floor keep the profile value; the cap stays 5.
inline uint8_t aim(uint8_t accuracy,const Config& c,bool ally){
    if(ally||!c.aim_floor)return accuracy;
    const uint8_t f=c.aim_floor>5?uint8_t(5):c.aim_floor;
    return accuracy<f?f:accuracy;
}
// TEMPO01 base pace for one contact: NPC -> party contacts use pace_in when it is set.
inline float pace(float base,const Config& c,bool incoming){return incoming&&c.pace_in>0.f?c.pace_in:base;}
// TEMPO01 capacity multiplier for one contact: NPC -> party contacts use burst_in (1..4); everything else 1 (v001).
inline uint32_t burst(const Config& c,bool incoming){return incoming&&c.burst_in>1?(c.burst_in>4?4u:uint32_t(c.burst_in)):1u;}

// ---- v004 fire volume: the ENEMYAI04/AIDROID02 tactics flags of a HOSTILE grant (protocol/kja_enemyai_ENEMYAI04_v001.h:
// bits 22-25 shots per burst, 0 = no limit; bits 26-29 cooldown in 250 ms units). Applied by enemy_runtime after
// kja_enemyai04::apply(); allies, grants without tactics (flags 0) and an unlimited burst are returned unchanged. The JKA trigger
// cadence (NPC shotTime) and the K2 d20 are untouched: only how many of the JKA presses the deliberate controller lets through.
// AIDROID02 style=deliberate: bit 12, turn code in bits 13-15 (protocol/kja_enemyai_AIDROID02_v001.h TurnTable).
enum : uint32_t { BurstShift=22u, BurstMask=0xfu<<22, CoolShift=26u, CoolMask=0xfu<<26, DeliberateBit=0x1000u, TurnShift=13u, TurnMask=7u<<13 };
inline unsigned turn_code_floor(unsigned dps){static const unsigned t[8]={45,60,75,90,105,120,150,180};
    for(unsigned k=0;k<8;++k)if(t[k]>=dps)return k;return 7u;}
inline uint32_t fire_flags(uint32_t flags,const Config& c,bool ally){
    if(ally||!flags)return flags;
    uint32_t out=flags;
    const uint32_t burst=(flags&BurstMask)>>BurstShift,cool=(flags&CoolMask)>>CoolShift;
    if(burst&&(c.cooldown_pct<100||c.burst_add)){              // no burst limit (0): nothing to shorten
        uint32_t nb=burst+c.burst_add;if(nb>15u)nb=15u;
        const uint32_t pct=c.cooldown_pct<10?10u:c.cooldown_pct>100?100u:c.cooldown_pct;
        uint32_t nc=(cool*pct+50u)/100u;if(cool&&!nc)nc=1u;    // never below one 250 ms step when the INI had a cooldown
        out=(out&~(BurstMask|CoolMask))|(nb<<BurstShift)|(nc<<CoolShift);}
    if(c.turn_floor_dps&&(flags&DeliberateBit)){                // raise, never lower, the INI turn rate
        const unsigned cur=(flags&TurnMask)>>TurnShift,want=turn_code_floor(c.turn_floor_dps);
        if(want>cur)out=(out&~TurnMask)|(want<<TurnShift);}
    return out;
}

// ---- v004 melee routing (verifier issue 2) ----------------------------------------------------------------------------
// Runtime state written once by kja_lethality_native::melee_default (bridge init thread, after ENEMYAI05 configure).
enum MeleeMode : uint8_t { MeleeOff=0, MeleeHumanoid=1, MeleeAll=2 };
struct Melee { uint8_t mode=MeleeOff;bool k2_fallback=false;uint32_t held=0,kept_k2=0; };
inline Melee melee;
// CB01: does this ENEMY03-tagged contact roll? global = kja_eai05::enemy03_contact_rolls() (explicit key or capability preset).
inline bool enemy03_rolls(bool global,uint8_t mode,bool humanoid_body){return global||mode==MeleeAll||(mode==MeleeHumanoid&&humanoid_body);}
// ENEMY01 selection: keep a non-humanoid candidate on K2's native AI instead of a humanoid melee profile (brawler / melee_*).
// selection_owner = ENEMYAI05 enemy_behaviour or DROIDMELEE01 capability decides non-humanoid melee (then never here).
inline bool keep_k2_melee(bool fallback,bool selection_owner,bool ally,bool melee_profile,bool ranged_profile,bool nonhumanoid_label){
    return fallback&&!selection_owner&&!ally&&melee_profile&&!ranged_profile&&nonhumanoid_label;
}
// Native seam (set by enemy_runtime wire_cb01): true when the owned attacker's body shows JKA strikes (pose-mapped, humanoid label).
inline bool(*humanoid_body)(uint32_t attacker)=nullptr;

// ---- v003 Min1HP guard decision for ONE rolled K2 hit on the player (after the native damage applied) ---------------------
// Clamp = the player is alive at exactly 1 HP after a hit whose damage reached or passed the HP it had: Min1HP saved it.
// Outside a duel = no ECHANI01 session, K2 forfeit conditions 0 (vanilla/KJA non-lethal fights set them), and the attacker
// itself has no Min1HP (a sparring partner is protected too). Anything unknown (a failed native read) = leave it alone.
// v004 (verifier issue 5): MEASURED audit of every compiled script of the installed KOTOR II (tools/min1hp_audit_v001.py: 612
// chitin + 9786 module + 428 Override NCS; 205 call SetMinOneHP, 14 put it on GetFirstPC with no forfeit rules, all in
// scripted vision/cutscene fights) found vanilla scripted non-lethal scenes that set ONLY the player's Min1HP. The guard
// therefore never acts in a module of the audit list (min1_skip, [kja] lethality_min1hp_skip_modules) or when the module
// name is unknown; elsewhere it still clears the leaked KJA arena flag (Oct 5 plcaa).
enum Min1Action : uint8_t { M1_NONE=0, M1_LOG=1, M1_CLEAR=2 };
struct Min1Facts {
    bool player_known=false;int player_min1=0;     // CSWSCreature +0x22C of the player (ECHANI01 read_min1)
    bool attacker_known=false;int attacker_min1=0;
    bool duel_active=false;                        // ECHANI01 session open
    bool forfeit_known=false;uint32_t forfeit_flags=0;
    int hp_before=0,hp_after=0,damage=0;
    bool module_known=true;bool module_scripted=false; // v004: current module name read / on the scripted-Min1HP list
};
inline bool clamped(const Min1Facts& f){return f.damage>0&&f.hp_after==1&&f.hp_before>0&&f.damage>=f.hp_before;}
inline Min1Action min1_action(uint8_t guard,const Min1Facts& f){
    if(guard==GuardOff||!f.player_known||f.player_min1==0||!clamped(f))return M1_NONE;
    if(f.duel_active||!f.forfeit_known||f.forfeit_flags!=0||!f.attacker_known||f.attacker_min1!=0)return M1_NONE;
    if(!f.module_known||f.module_scripted)return M1_NONE;
    return guard>=GuardClear?M1_CLEAR:M1_LOG;
}
inline const char* min1_reason(const Min1Facts& f){
    return f.duel_active?"echani_duel":!f.forfeit_known?"forfeit_unread":f.forfeit_flags?"forfeit_rules":!f.attacker_known?"attacker_unread":
        f.attacker_min1?"attacker_min1":!f.module_known?"module_unknown":f.module_scripted?"scripted_module":"none";
}
// Modules of the MEASURED audit (repair_v002/measure/min1hp_audit_v001.json + min1hp_dlg_audit_v001.json): their scripts or
// dialogues set Min1HP to 1 on the player or a script variable without SetForfeitConditions in the same script (vision fights,
// hand-to-hand bouts, cutscene fights, Sion), plus the KJA Xaria tease module. plcaa is NOT listed: its KJA duels put Min1HP
// on both fighters (attacker check) and the leaked flag of Oct 5 was measured there.
inline const char* min1_skip_default(){
    return "003ebo,103per,202tel,203tel,207tel,208tel,209tel,262tel,299tel,305nar,403dxn,410dxn,411dxn,504ond,506ond,"
           "711kor,851nih,852nih,902mal,903mal,907mal,909mal,xartease";
}
// Case-insensitive membership in a comma/space separated module list ("" never matches).
inline bool module_listed(const char* list,const char* module){
    if(!list||!module||!*module)return false;
    const size_t n=std::strlen(module);
    for(const char* s=list;*s;){
        while(*s==','||*s==' '||*s=='\t')++s;
        const char* e=s;while(*e&&*e!=','&&*e!=' '&&*e!='\t')++e;
        if(size_t(e-s)==n){size_t k=0;while(k<n&&std::tolower((unsigned char)s[k])==std::tolower((unsigned char)module[k]))++k;if(k==n)return true;}
        s=e;
    }
    return false;
}
// Native seam (set by bridge_v004.cpp after ECHANI01 is configured; null = no guard): one rolled K2 hit on the player.
inline void(*after_in_hit)(uint32_t attacker,uint32_t player,int hp_before,int hp_after,int damage)=nullptr;

// Incoming funnel: every JA contact event whose target is the player and whose attacker is not, counted once at the first
// stage that refuses it (or at the roll). seen = route + gate + veto + identity + tempo + rolled + fault + inactive.
enum Stage : uint8_t { S_SEEN=0,S_ROUTE,S_GATE,S_VETO,S_IDENTITY,S_TEMPO,S_ROLLED,S_HIT,S_DEFLECT,S_MISS,S_FAULT,S_INACTIVE,StageCount };
inline const char* stage_name(unsigned s){
    static const char* const n[StageCount]={"seen","route_drop","gate_drop","veto_drop","identity_drop","tempo_miss","rolled","hit",
        "k2_deflect","k2_miss","fault","inactive"};
    return s<StageCount?n[s]:"?";
}
struct Funnel {
    uint32_t n[StageCount]{};int64_t dmg=0;int last_hp=0,last_max=0;uint32_t printed_seen=0,printed_rolled=0; // 0/0: silent until a contact
    uint32_t min1_logged=0,min1_cleared=0;                                                                     // v003 guard
    // One finished incoming event. route/gate/veto/identity: true = that stage let it through (the first false one refused it).
    // dispatch: native damage ran (false with every stage passed = CB01 native damage off/faulted: "inactive");
    // rolled/result/damage: the K2 verdict (result 1-3 hit, 8-10 K2 deflect/reflect, anything else a miss).
    void note(bool route_ok,bool gate_ok,bool veto_ok,bool identity_ok,bool tempo_miss,bool dispatch,bool fault,
              bool rolled,int result,int damage){
        ++n[S_SEEN];
        if(!route_ok){++n[S_ROUTE];return;}
        if(!gate_ok){++n[S_GATE];return;}
        if(!veto_ok){++n[S_VETO];return;}
        if(!identity_ok){++n[S_IDENTITY];return;}
        if(tempo_miss){++n[S_TEMPO];return;}
        if(!dispatch){++n[S_INACTIVE];return;}
        if(fault||!rolled){++n[S_FAULT];return;}
        ++n[S_ROLLED];
        if(result>=1&&result<=3){++n[S_HIT];if(damage>0)dmg+=damage;}
        else if(result>=8&&result<=10)++n[S_DEFLECT];
        else ++n[S_MISS];
    }
    bool balanced()const{
        return n[S_SEEN]==n[S_ROUTE]+n[S_GATE]+n[S_VETO]+n[S_IDENTITY]+n[S_TEMPO]+n[S_ROLLED]+n[S_FAULT]+n[S_INACTIVE]
            &&n[S_ROLLED]==n[S_HIT]+n[S_DEFLECT]+n[S_MISS];
    }
    bool changed()const{return n[S_SEEN]!=printed_seen||n[S_ROLLED]!=printed_rolled;}
    // v004: melee_held = gate drops of ENEMY03 contacts from non-humanoid bodies (humanoid-only mode); kept_k2 = non-humanoid
    // melee candidates left on K2's native AI (melee_k2).
    int describe(char* out,size_t size,const Config& c,uint32_t melee_held=0,uint32_t kept_k2=0)const{
        return std::snprintf(out,size,"DAMAGE01 status preset=%s seen=%u route_drop=%u gate_drop=%u veto_drop=%u identity_drop=%u "
            "tempo_miss=%u inactive=%u fault=%u rolled=%u hit=%u k2_deflect=%u k2_miss=%u dmg=%lld player_hp=%d/%d min1_logged=%u min1_cleared=%u"
            " melee_held=%u kept_k2=%u",
            preset_name(c.preset),n[S_SEEN],n[S_ROUTE],n[S_GATE],n[S_VETO],n[S_IDENTITY],n[S_TEMPO],n[S_INACTIVE],n[S_FAULT],
            n[S_ROLLED],n[S_HIT],n[S_DEFLECT],n[S_MISS],static_cast<long long>(dmg),last_hp,last_max,min1_logged,min1_cleared,
            melee_held,kept_k2);
    }
};
inline Config cfg;      // set once by kja_lethality_native::configure on the bridge init thread, read on the game thread
inline Funnel funnel;   // game thread only (kja_cb_native::Runtime::tick)
}
