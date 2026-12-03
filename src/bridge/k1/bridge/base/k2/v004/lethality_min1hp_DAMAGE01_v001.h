#pragma once
// DAMAGE01 v003/v004 (Claude 2026-10-09): native half of the [kja] lethality_min1hp_guard lever. Included by bridge_v004.cpp right
// after echani_duel_ECHANI01_v001.h (global scope). The CB01 game thread calls hook() once per ROLLED K2 hit on the player
// (combat_runtime_CB01_v001.h, after the native damage applied); it never rolls, never changes damage and never touches an
// NPC. It reuses the ECHANI01 natives (SEH-guarded, live-qualified): Min1HP = CSWSCreature +0x22C, forfeit flags = party
// table +0x250 (read_forfeit), and the ECHANI01 session state.
//
// Why (MEASURED, research/damage01_v001): Oct 5 plcaa sessions show the player pinned at 1 HP while K2 rolled 8-42 damage hits
// from arena droids/Sith with no ECHANI01 session (0 sessions in every log). Arena/duel scripts set the player's Min1HP
// (kja_atr_duel.nss, kxar_d_clean.nss restores from a local) and a save made mid-duel keeps the flag. The ECHANI01 floors are
// meant for Echani duels only.
// Decision (pure, CTest-covered): kja_lethality::min1_action(). A clamp outside any duel (no ECHANI01 session, K2 forfeit
// rules 0, the attacker itself without Min1HP) is logged (guard 1) or logged and cleared once (guard 2) so the NEXT lethal K2
// hit can kill.
// v004 (verifier issue 5, MEASURED audit repair_v002/measure/min1hp_audit_v001.json): vanilla K2 has scripted non-lethal scenes
// that set ONLY the player's Min1HP with no forfeit rules (711kor visions, 003ebo hand fight, 851/852nih, 902-909mal, ...).
// The bridge publishes the current module name every frame (set_module, game thread, before combat_stream.tick); the guard
// never acts in a module of the skip list ([kja] lethality_min1hp_skip_modules, default the audit list) or with no module name.
#include "lethality_native_DAMAGE01_v001.h"
namespace kja_lethality_min1 {
inline void (*sink)(const char*,...)=nullptr;inline uint32_t kept=0;
inline char module[32]{};       // current K2 module resref (game thread)
inline void set_module(const char* m){if(!m){module[0]=0;return;}strncpy_s(module,m,_TRUNCATE);}
inline void hook(uint32_t attacker,uint32_t player,int hp_before,int hp_after,int damage){
    using namespace kja_lethality;
    if(cfg.min1hp_guard==GuardOff)return;
    auto& er=kja_echani_native::runtime;
    Min1Facts f{};f.hp_before=hp_before;f.hp_after=hp_after;f.damage=damage;
    if(!clamped(f))return;                                            // the common case: no native read at all
    f.player_known=er.read_min1(player,f.player_min1);
    f.attacker_known=er.read_min1(attacker,f.attacker_min1);
    uint32_t violation=0;f.forfeit_known=er.read_forfeit(f.forfeit_flags,violation);
    f.duel_active=er.s.active;
    f.module_known=module[0]!=0;f.module_scripted=module_listed(kja_lethality_native::min1_skip,module);
    const Min1Action a=min1_action(cfg.min1hp_guard,f);
    if(a==M1_NONE){
        if(sink&&f.player_known&&f.player_min1&&++kept<=8)sink("DAMAGE01 min1hp kept player=%08x attacker=%08x hp=%d->%d dmg=%d module=%s why=%s duel=%d forfeit=0x%x(%d) attacker_min1=%d(%d)",
            player,attacker,hp_before,hp_after,damage,module[0]?module:"?",min1_reason(f),int(f.duel_active),f.forfeit_flags,int(f.forfeit_known),
            f.attacker_min1,int(f.attacker_known));
        return;
    }
    bool cleared=false;
    if(a==M1_CLEAR){cleared=er.write_min1(player,0);if(cleared)++funnel.min1_cleared;}
    ++funnel.min1_logged;
    if(sink)sink("DAMAGE01 min1hp outside_duel player=%08x attacker=%08x hp=%d->%d dmg=%d module=%s forfeit=0x0 attacker_min1=0 action=%s%s",
        player,attacker,hp_before,hp_after,damage,module,a==M1_CLEAR?"clear":"log",a==M1_CLEAR?(cleared?" cleared=1":" cleared=0 (write failed)"):"");
}
inline void install(void(*logger)(const char*,...)){sink=logger;kja_lethality::after_in_hit=kja_lethality::cfg.min1hp_guard?hook:nullptr;}
}
