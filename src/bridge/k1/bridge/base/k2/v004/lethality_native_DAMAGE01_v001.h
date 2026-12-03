#pragma once
// DAMAGE01 v002/v003/v004 (Claude 2026-10-09): INI glue + periodic status line for the lethality preset (lethality_DAMAGE01_v001.h).
// configure() runs once on the bridge init thread BEFORE BLASTER01/TEMPO01/ENEMY01 configure; status() runs on the CB01 game
// thread. No native K2 call, no hook. The JA levers travel in kja_npc_player.reserved8 (ENEMY01 publish, see ja_bits()).
//
// [kja] keys (all optional; an absent key keeps the preset value, an explicit key always wins = per-lever rollback):
//   kja_lethality            off | native | intense (or 0/1/2). Default when absent: intense. Invalid text = off (logged).
//   combat_lethality         v002 name of the same switch, read only when kja_lethality is absent.
//   lethality_melee_rolls    0/1  default of enemy03_contact_rolls when that ENEMYAI05 key is absent (v004: humanoid-only
//                                 without [kja] capability, every ENEMY03 contact with it)
//   lethality_melee_k2       0/1  v004: non-humanoid melee candidates stay on K2's native AI while neither ENEMYAI05
//                                 enemy_behaviour nor DROIDMELEE01 capability is configured (0 = v015)
//   lethality_player_deflect 0/1  BLASTER01 JA pre-roll deflection while the player defends (1 = v015); 0 also sets the JA
//                                 K2Deflect bit (DEFLPRES01 shows K2's deflect as the JKA block without kja.cfg)
//   lethality_aim_floor      0-5  ENEMY02 accuracy floor for hostile ranged grants (0 = profile value, v015)
//   lethality_pace_in        0-10 TEMPO01 pace for NPC -> party contacts (player + companions; 0 = combat_pace, v015)
//   lethality_status_s       0-3600 seconds between "DAMAGE01 status" lines (0 = off)
//   lethality_k2_parry       0/1  JA: the player's natural parry of an owned hostile NPC swing goes to K2's d20 (0 = v015)
//   lethality_exact_aim      0/1  JA: owned hostile shooters aim at the visible hull point when they fire (0 = v015)
//   lethality_lead           0-3  JA: target lead 0 / 50 / 75 / 100 % of the bolt flight time (0 = v015)
//   lethality_burst_in       1-4  TEMPO01 capacity multiplier for NPC -> party contacts (1 = v015)
//   lethality_min1hp_guard   0-2  0 off, 1 log, 2 clear a player Min1HP clamp outside any duel (0 = v015)
//   lethality_min1hp_skip_modules  v004: modules where the guard never acts (absent = the audit list; "none" = no module)
//   lethality_cooldown_pct   10-100 v004: hostile [tactics.<profile>] burst cooldown percent (100 = v015)
//   lethality_burst_add      0-4  v004: hostile [tactics.<profile>] extra shots per burst (0 = v015)
//   lethality_snap           0/1  v004: JA Snap bit (with exact aim: first shot inside 20 deg after <= 200 ms settle; 0 = v015)
//   lethality_turn_dps       0-180 v004: deliberate turn-rate floor for hostile tactics grants (0 = the INI turn_dps, v015)
#include <windows.h>
#include <cwchar>
#include <cstdint>
#include "lethality_DAMAGE01_v001.h"

namespace kja_lethality_native {
inline char min1_skip[512]{};   // v004: the effective skip list (ASCII), read by lethality_min1hp_DAMAGE01_v001.h
// True when [kja] key is present with a non-empty value (GetPrivateProfileStringW returns the sentinel when absent).
inline bool has_key(const wchar_t* key,const wchar_t* ini){
    wchar_t b[16]{};GetPrivateProfileStringW(L"kja",key,L"\x1f",b,16,ini);
    return b[0]!=0&&!(b[0]==L'\x1f'&&b[1]==0);
}
inline int int_key(const wchar_t* key,int def,int lo,int hi,const wchar_t* ini){
    if(!has_key(key,ini))return def;
    const int v=int(GetPrivateProfileIntW(L"kja",key,def,ini));return v<lo?lo:v>hi?hi:v;
}
// Decimal key; garbage, NaN, negative or above hi keeps the default (TEMPO01 pace_key rule).
inline float dec_key(const wchar_t* key,float def,float hi,const wchar_t* ini){
    wchar_t b[32]{};GetPrivateProfileStringW(L"kja",key,L"",b,32,ini);if(!b[0])return def;
    wchar_t* end=nullptr;const double v=wcstod(b,&end);
    if(end==b||!(v>=0.0)||v>double(hi))return def;
    return float(v);
}
inline kja_lethality::Config configure(const wchar_t* ini,void(*log)(const char*,...)){
    using namespace kja_lethality;
    // kja_lethality is the switch; the v002 name combat_lethality is the fallback; neither = intense (shipped default).
    const wchar_t* key=has_key(L"kja_lethality",ini)?L"kja_lethality":has_key(L"combat_lethality",ini)?L"combat_lethality":nullptr;
    wchar_t w[32]{};if(key)GetPrivateProfileStringW(L"kja",key,L"",w,32,ini);
    char a[32]{};for(int i=0;i<31&&w[i];++i)a[i]=w[i]<128?char(w[i]):'?';
    uint8_t p=key?parse_preset(a):uint8_t(Intense);const bool bad=p>=PresetCount;if(bad)p=Off;
    Config c=defaults(p);
    c.melee_rolls=int_key(L"lethality_melee_rolls",c.melee_rolls?1:0,0,1,ini)!=0;
    c.player_preroll_deflect=int_key(L"lethality_player_deflect",c.player_preroll_deflect?1:0,0,1,ini)!=0;
    c.aim_floor=uint8_t(int_key(L"lethality_aim_floor",c.aim_floor,0,5,ini));
    c.pace_in=dec_key(L"lethality_pace_in",c.pace_in,10.f,ini);
    c.status_s=uint32_t(int_key(L"lethality_status_s",int(c.status_s),0,3600,ini));
    c.k2_parry=int_key(L"lethality_k2_parry",c.k2_parry?1:0,0,1,ini)!=0;
    c.exact_aim=int_key(L"lethality_exact_aim",c.exact_aim?1:0,0,1,ini)!=0;
    c.lead=uint8_t(int_key(L"lethality_lead",c.lead,0,3,ini));
    c.burst_in=uint8_t(int_key(L"lethality_burst_in",c.burst_in,1,4,ini));
    c.min1hp_guard=uint8_t(int_key(L"lethality_min1hp_guard",c.min1hp_guard,0,2,ini));
    c.melee_k2=int_key(L"lethality_melee_k2",c.melee_k2?1:0,0,1,ini)!=0;
    c.cooldown_pct=uint8_t(int_key(L"lethality_cooldown_pct",c.cooldown_pct,10,100,ini));
    c.burst_add=uint8_t(int_key(L"lethality_burst_add",c.burst_add,0,4,ini));
    c.snap=int_key(L"lethality_snap",c.snap?1:0,0,1,ini)!=0;
    c.turn_floor_dps=uint8_t(int_key(L"lethality_turn_dps",c.turn_floor_dps,0,180,ini));
    {   // v004 Min1HP guard skip list: absent = the audit list; "none" = act in every module
        wchar_t s[512]{};GetPrivateProfileStringW(L"kja",L"lethality_min1hp_skip_modules",L"\x1f",s,512,ini);
        const bool absent=s[0]==0||(s[0]==L'\x1f'&&s[1]==0);
        char t[512]{};for(int i=0;i<511&&s[i];++i)t[i]=s[i]<128?char(s[i]):'?';
        if(absent)strncpy_s(min1_skip,min1_skip_default(),_TRUNCATE);
        else if(!_stricmp(t,"none"))min1_skip[0]=0;
        else strncpy_s(min1_skip,t,_TRUNCATE);
    }
    cfg=c;funnel=Funnel{};melee=Melee{};
    if(log)log("DAMAGE01 config v004 preset=%s key=%s%s melee_rolls=%d melee_k2=%d player_deflect=%d aim_floor=%u pace_in=%.2f status_s=%u "
        "k2_parry=%d exact_aim=%d lead=%u burst_in=%u min1hp_guard=%u cooldown_pct=%u burst_add=%u snap=%d turn_dps=%u ja_bits=0x%02x",
        preset_name(c.preset),key?(key[0]==L'k'?"kja_lethality":"combat_lethality"):"default",bad?" (invalid value, off)":"",
        int(c.melee_rolls),int(c.melee_k2),int(c.player_preroll_deflect),unsigned(c.aim_floor),double(c.pace_in),c.status_s,
        int(c.k2_parry),int(c.exact_aim),unsigned(c.lead),unsigned(c.burst_in),unsigned(c.min1hp_guard),unsigned(c.cooldown_pct),
        unsigned(c.burst_add),int(c.snap),unsigned(c.turn_floor_dps),unsigned(ja_bits(c)));
    if(log&&c.min1hp_guard)log("DAMAGE01 min1hp skip_modules=%s",min1_skip[0]?min1_skip:"none");
    return c;
}
// ENEMYAI05 v004 reads enemy03_contact_rolls with default 0. Call AFTER kja_enemy::runtime.configure (and ENEMYAI05 configure).
// An explicit enemy03_contact_rolls (0 or 1) is left exactly as ENEMYAI05 read it (mode All / Off). Otherwise the preset decides:
//   [kja] capability set (DROIDMELEE01 gate: no-strike bodies never melee) -> every ENEMY03 contact rolls (global 1, mode All);
//   capability absent -> global stays 0 and mode Humanoid: CB01 rolls an ENEMY03 contact only when the owned attacker is a
//   pose-mapped humanoid (kja_lethality::humanoid_body), and melee_k2 keeps non-humanoid melee candidates on K2's native AI
//   unless ENEMYAI05 enemy_behaviour (eai05_enabled) already owns that selection.
// v004 repair (verifier issue 2): v003 held EVERY ENEMY03 contact at 0 without the capability key, humanoid brawlers included.
inline bool melee_default(const wchar_t* ini,bool& rolls,void(*log)(const char*,...),bool eai05_enabled=false){
    using namespace kja_lethality;
    melee=Melee{};
    if(has_key(L"enemy03_contact_rolls",ini)){melee.mode=rolls?MeleeAll:MeleeOff;
        // v016final: say so when an explicit key overrides the preset (an enemy03_contact_rolls=0 left in [kja] keeps the melee repair off).
        if(log)log("DAMAGE01 enemy03_contact_rolls=%d (explicit [kja] key; preset %s melee lever ignored%s)",int(rolls),preset_name(cfg.preset),
            rolls?"":"; ENEMY03 melee contacts stay dropped at the CB01 gate: remove the key for the DAMAGE01 repair");
        return false;}
    const bool gate=has_key(L"capability",ini);
    if(!cfg.melee_rolls){rolls=false;melee.mode=MeleeOff;
        if(log&&cfg.preset!=Off)log("DAMAGE01 enemy03_contact_rolls=0 (preset %s; key absent; lethality_melee_rolls=0)",preset_name(cfg.preset));
        return true;}
    if(gate){rolls=true;melee.mode=MeleeAll;}
    else{rolls=false;melee.mode=MeleeHumanoid;melee.k2_fallback=cfg.melee_k2&&!eai05_enabled;}
    if(log){
        if(gate)log("DAMAGE01 enemy03_contact_rolls=1 (preset %s; key absent; [kja] capability set: DROIDMELEE01 decides which bodies melee)",preset_name(cfg.preset));
        else log("DAMAGE01 enemy03_contact_rolls=humanoid (preset %s; key absent; [kja] capability (DROIDMELEE01) not set: pose-mapped humanoid "
            "attackers roll; non-humanoid melee candidates %s; set enemy03_contact_rolls=1 to roll every ENEMY03 contact)",preset_name(cfg.preset),
            melee.k2_fallback?"stay on K2 native AI (lethality_melee_k2=1)":eai05_enabled?"follow ENEMYAI05 enemy_behaviour":"are held (lethality_melee_k2=0)");
    }
    return true;
}
// Game thread, once per CB01 tick. Prints only when the funnel moved since the last line.
inline void status(uint64_t qpc,uint64_t freq,int player_hp,int player_max_hp,void(*log)(const char*,...)){
    using namespace kja_lethality;
    funnel.last_hp=player_hp;funnel.last_max=player_max_hp;
    static uint64_t last=0;
    if(!cfg.status_s||!log||!freq)return;
    if(last&&qpc>last&&qpc-last<uint64_t(cfg.status_s)*freq)return;
    last=qpc;
    if(!funnel.changed())return;
    char b[560];funnel.describe(b,sizeof b,cfg,melee.held,melee.kept_k2);log("%s",b);
    funnel.printed_seen=funnel.n[S_SEEN];funnel.printed_rolled=funnel.n[S_ROLLED];
}
}
