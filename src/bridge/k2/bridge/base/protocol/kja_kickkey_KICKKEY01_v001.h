#pragma once
// "Alt doesn't actually initialize a
// Left mouse punch, right mouse kick."
//  GPL-2.0-only, pure C++14 (shared by the x64 JA game, the Win32 K2 bridge and the offline tests). No wire layout change.
//
// Root cause:
//   * Alt was never a kick key. kja_keymap.ini / kja_binds.cfg bind attack=MOUSE1 and altattack=MOUSE2 and nothing on ALT;
//     LOG08 cannot even log Alt (not an INPUT01 role). The MELEE01 tier banner said "attack punches, alt kicks": "alt" meant
//     JKA's alt-attack (RMB), read as the Alt key.
//   * JKA's unarmed control scheme is already in the JA fork (bg_pmove.cpp PM_Weapon WP_MELEE, g_debugMelee replaced by the
//     MELEE02 feat tier): attack = punch (BOTH_MELEE1/2), alt-attack = PM_CheckKick, both = PM_TryGrab (+fwd/back throw).
//   * But with the weapon holstered / fists lowered (PARTY01 drawn=0) the bridge (input02_mask_attacks) AND JA
//     (kja_input_ja02::apply) strip BOTH attack buttons, so RMB did nothing in that state.
//   * A neutral RMB (no W/A/S/D) only kicks when an enemy is inside PM_PickAutoMultiKick's reach (stock JA SP; JA MP has no
//     neutral kick at all), so a test kick into empty air shows nothing.
//
//  KICKKEY01 keeps the JKA mapping (attack=LMB punch, alt-attack=RMB kick) and makes RMB the kick in every non-armed state:
//   * drawn / fists up, empty hands: unchanged JKA (LMB punch, RMB kick, both grab).
//   * holstered (fists lowered, saber off, gun holstered): RMB kicks when the K2 feat tier allows (Unarmed II+); LMB stays
// INT03's holstered interaction. The JA player is presented as
//     WP_MELEE for the kick only, so the stock PM_CheckKick picks the move (direction, auto-kick, air kick).
//   * armed (saber lit / gun drawn): untouched (single saber RMB = K2 Lightsaber Throw, staff/dual/solid melee RMB = JKA saber
//     kick, gun RMB = the K2 alt feat shot).
//  K2 stays the authority for every hit: an empty-hand kick is a MELEE01 contact (move=Kick, K2 feat veto + unarmed d20); a
//  kick with a weapon still equipped in K2 is the ENEMY01 kick (hand=2, d20 with hand 0's bonus, kick_damage policy), because
//  K2 refuses a class-NONE contact while its right hand holds a weapon (kja_cb::request).
//  Rollback: [kja] kickkey01=0 in kja_bridge.ini (the bridge masks holstered RMB again, the banner text reverts).
//
//   1. Holstered blaster: EQUIP01 (KJA_EquipmentApply) runs BLASTER01's KJA_BlasterInput BEFORE INPUT02b, and that rewrites a
//      ranged gear's RMB into LMB for the K2 alt-feat shot with no drawn test, so the holstered hook never saw RMB. Holstered,
//      the gun cannot fire: the hook gives the command its physical buttons back first (restore_buttons).
//   2. A droid body (PLAYDROID01) cannot kick: the bridge keeps holstered RMB masked for it (holstered_rmb), so the droid
//      locomotion animation (kja_playdroid_native::animate busy test) is not held by a forwarded RMB.
//   3. KJA_PrepareView calls INPUT02b once per RENDER frame with no usercmd: that call changes no hook state (no press edge,
//      no presentation change), so one RMB press logs one line (Hook / step).
//   4. The end-of-kick saberMove cleanup now runs when the presentation ends (rest_move); C4459 parameter names fixed.
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace kja_kickkey {
constexpr unsigned version = 2;
// The feat tier that unlocks kicks (MELEE01 kja_melee::permits(t, Kick)).
constexpr unsigned kick_tier = 2;

enum Reason : unsigned { NoAlt = 0, AttackHeld = 1, Busy = 2, NoTier = 3, Stale = 4, Kick = 5, Follow = 6 };
inline const char* reason_name(unsigned r) {
    static const char* n[] = {"no_alt", "attack_held", "busy", "tier", "stale", "kick", "follow"};
    return r < sizeof(n) / sizeof(n[0]) ? n[r] : "?";
}

// JA side, one usercmd while PARTY01 says holstered (drawn=0) in live Action mode.
struct Holstered {
    bool alt = false;     // BUTTON_ALT_ATTACK in this command (RMB, after the bridge's masks)
    bool attack = false;  // BUTTON_ATTACK in this command (LMB: INT03's holstered click, never an attack)
    bool busy = false;    // saber in flight / native K2 throw window
    bool kicking = false; // a kick this policy presented is still playing (kick saberMove or kicking legs anim)
    unsigned tier = 0;    // the player's MELEE02 feat tier from the fresh K2 combat stream; 0 = unknown/stale/disabled
};
struct Decision {
    bool keep_alt = false; // false: strip BUTTON_ALT_ATTACK (the pre-KICKKEY01 behaviour)
    bool present_melee =
        false; // true: present WP_MELEE for this command so PM_Weapon runs JKA's unarmed alt-attack path
    unsigned why = NoAlt;
};
inline Decision holstered(const Holstered& h) {
    Decision d{};
    if (h.kicking) {
        d.present_melee = true;
        d.keep_alt = h.alt && !h.attack;
        d.why = Follow;
        return d;
    } // finish the kick as WP_MELEE
    if (!h.alt) {
        d.why = NoAlt;
        return d;
    }
    if (h.attack) {
        d.why = AttackHeld;
        return d;
    } // LMB is INT03's while holstered: no holstered grab/kata
    if (h.busy) {
        d.why = Busy;
        return d;
    }
    if (h.tier == 0) {
        d.why = Stale;
        return d;
    } // no fresh K2 tier: fail closed exactly as before
    if (h.tier < kick_tier) {
        d.why = NoTier;
        return d;
    }
    d.keep_alt = true;
    d.present_melee = true;
    d.why = Kick;
    return d;
}

// (KJA_BlasterInput, run by EQUIP01 before INPUT02b) turns a ranged gear's RMB into LMB (the K2 alt-feat shot) without
// a drawn test. Holstered there is no gun to fire, so the hook restores this command's physical attack bits.
inline int restore_buttons(int cmd_bits, int physical_bits, int attack_mask) {
    return (cmd_bits & ~attack_mask) | (physical_bits & attack_mask);
}

// The JA hook's state machine (kja_melee_MELEE01_v001.inl KJA_KickKeyHolstered), pure so the offline tests run it.
constexpr int stale_ms = 250; // a presentation not renewed by a server command for this long is over (never latches)
struct Hook {
    bool presented = false;  // the last SERVER command presented WP_MELEE for a holstered kick
    bool alt_was = false;    // RMB in the last server command (press edge: one log line per real press)
    int last_call = -100000; // level.time of the last server command that consulted the hook
};
inline bool hook_active(const Hook& hs, int time_ms) {
    return hs.presented && time_ms - hs.last_call >= 0 && time_ms - hs.last_call <= stale_ms;
}
struct HookIn {
    bool command = false; // a server usercmd; false = KJA_PrepareView's per-render-frame call (cmd == nullptr)
    bool alt = false, attack = false, busy = false;
    bool kick_move = false; // PM_KickMove(ps.saberMove)
    bool kick_anim = false; // PM_KickingAnim(ps.legsAnim)
    unsigned tier = 0;
    int time = 0; // level.time
};
struct HookOut {
    Decision d;
    bool present = false; // present WP_MELEE now
    bool press = false;   // a fresh RMB press in a server command (log once)
    bool cleanup = false; // a presentation ended in this server command (rest_move)
};
inline HookOut step(Hook& hs, const HookIn& hin) {
    HookOut o{};
    const bool was = hook_active(hs, hin.time);
    if (!hin.command) { // render frame: no buttons and no edge; keep what the last server command decided
        o.present = o.d.present_melee = was;
        o.d.why = was ? Follow : NoAlt;
        return o;
    }
    Holstered h{};
    h.alt = hin.alt;
    h.attack = hin.attack;
    h.busy = hin.busy;
    h.kicking = was && (hin.kick_move || hin.kick_anim);
    h.tier = hin.tier;
    o.d = holstered(h);
    o.present = o.d.present_melee;
    o.press = hin.alt && !hs.alt_was;
    hs.alt_was = hin.alt;
    o.cleanup = hs.presented && !o.present;
    hs.presented = o.present;
    hs.last_call = hin.time;
    return o;
}
// When a presentation ends, a kick move (or JKA's WP_MELEE idle LS_NONE) becomes the restored holstered weapon's rest
// move (INPUT02b's holster uses LS_READY for a saber); any other move is left alone.
inline int rest_move(bool cleanup, bool saber, int move, bool kick_move, int ls_none, int ls_ready) {
    return cleanup && (kick_move || move == ls_none) ? (saber ? ls_ready : ls_none) : move;
}

// Bridge side (input_bridge_INPUT02b_v001.inl). I: 0 = attack, 1 = altattack. A press is blocked (masked until
// released) when it starts in a state that does not own it.
inline bool block_press(bool enabled, unsigned i, bool drawn, bool drawn_changed, bool active, bool toggle_down,
                        bool draw_down, bool force_yield, bool throw_yield) {
    const bool holstered_ok = enabled && i == 1u;
    return (!drawn && !holstered_ok) || drawn_changed || !active || toggle_down || draw_down || force_yield ||
           throw_yield;
}
// Whether the bridge removes the button from the JA block this frame.
inline bool mask(bool enabled, unsigned i, bool party_valid, bool drawn, bool toggle_down, bool blocked) {
    const bool holstered_ok = enabled && i == 1u;
    return !party_valid || (!drawn && !holstered_ok) || toggle_down || blocked;
}
// THROWNATIVE sees alt-attack only from a drawn lightsaber: a holstered or unarmed RMB is the kick, never a throw
// refusal line ("weapon holstered" / "no lightsaber equipped"). THROWNATIVE itself still requires JA's SABER_LIT for
// any cast.
inline uint32_t throw_buttons(bool enabled, uint32_t attack_bits, bool drawn, bool saber) {
    return enabled && (!drawn || !saber) ? (attack_bits & ~2u) : attack_bits;
}
// Whether holstered RMB is forwarded at all. That also keeps the droid locomotion animation from treating a held RMB as
// "busy".
inline bool holstered_rmb(bool enabled, bool droid) {
    return enabled && !droid;
}

// Player-facing label of a resolved INPUT01 code (256..260 = MOUSE1..5). Keys use the INPUT01 name passed in.
inline const char* mouse_label(int code) {
    switch (code) {
        case 256: return "left mouse";
        case 257: return "right mouse";
        case 258: return "middle mouse";
        case 259: return "mouse 4";
        case 260: return "mouse 5";
        default: return nullptr;
    }
}
// MELEE01 tier banner (doorbash banner: 95 characters + NUL). Returns the written length.
inline int hint(unsigned tier, const char* punch, const char* kick, char* out, size_t size) {
    if (!out || !size) return 0;
    if (!punch || !*punch) punch = "attack";
    if (!kick || !*kick) kick = "alt-attack";
    (void)tier; // Every bare-handed character has the kicks and the specials
    int n = snprintf(out, size, "%s punches, %s kicks, hold %s + press %s: special move", punch, kick, kick, punch);
    if (n < 0) {
        out[0] = 0;
        return 0;
    }
    return n < int(size) ? n : int(size) - 1;
}
// The pre-KICKKEY01 text (rollback).
inline const char* legacy_hint(unsigned tier) {
    return tier == 3   ? "Unarmed III: attack punches, alt kicks, both grabs; forward/back throws"
           : tier == 2 ? "Unarmed II: attack punches, alt kicks"
                       : "Unarmed I: attack punches; select Unarmed Combat at level-up for kicks";
}

// JA kick press diagnostic: what PM_CheckKick did with one fresh alt-attack press as WP_MELEE.
enum Outcome : unsigned { Kicked = 0, RefusedTier = 1, NoTarget = 2, Ducked = 3, Busy2 = 4 };
inline const char* outcome_name(unsigned o) {
    static const char* n[] = {"kick", "refused_tier", "no_kick_no_direction_no_enemy_in_reach", "no_kick_ducked",
                              "no_kick_already_kicking"};
    return o < sizeof(n) / sizeof(n[0]) ? n[o] : "?";
}
inline unsigned outcome(bool kick_after, unsigned tier, bool ducked, bool already) {
    if (kick_after && !already) return Kicked;
    if (tier && tier < kick_tier) return RefusedTier;
    if (already) return Busy2;
    if (ducked) return Ducked;
    return NoTarget;
}
inline const char* direction_name(int fwd, int right) {
    return right > 0 ? "right" : right < 0 ? "left" : fwd > 0 ? "forward" : fwd < 0 ? "back" : "none";
}
}
