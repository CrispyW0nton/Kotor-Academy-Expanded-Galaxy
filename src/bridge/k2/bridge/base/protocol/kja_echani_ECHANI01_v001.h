#pragma once
// The Echani challenge
//  match (Atris, 262TEL dojo) and every K2 forfeit duel, played in JKA mode. Shared pure header: K2 bridge (session,
//  rules, vetoes) and JA game (stand-down). No engine, no Windows, no globals. GPL-2.0-only.
//
// Design:
//   * K2 stays the authority. HP, the d20, damage, Min1HP, the end threshold, the dialogue and the forfeit are K2's.
//     The vanilla dojo (262TEL a_dojo_fight / k_dojo_ud / a_set_forfeit) ends a spar when a fighter's HP reaches the
//     Min1HP floor (GetCurrentHitPoints == 1 in user events 1001-1006) and posts the rules with SetForfeitConditions
//     (1|2|4|16 = no Force, no items, no weapons, no armour). ECHANI01 mirrors exactly those two native facts.
//   * Rules: the K2 forfeit flags (PartyTable+0x250, written by SetForfeitConditions 0x00694980) are enforced on the
//     JKA-mode input paths K2's own forfeit check never sees (bridge-originated casts, FP02 Force ranks, CB01 weapon
//     contacts). K2's GUI casts and equips keep the native forfeit (CSWSMessage::HandleInput / equip path).
//   * Stand-down: inside a duel session the JA NPC stops attacking once a fighter sits on the K2 floor (HP <= yield
//     HP), so K2's own threshold script (OnDamaged -> user event -> dialogue) takes over cleanly; contacts in both
//     directions are refused from that moment (no beating a fighter who has yielded, no race after a loss).
//   * Transport (no ABI change; kja_npc_ENEMY01_v002.h stays frozen): bits 24-27 of kja_npc_grant.flags of a MELEE
//     grant (ENEMY03 tag). ENEMYAI04 uses bits 6-31 only with its Tactics bit (6) on ranged grants, allies use
//     flags>>16 only with the Ally bit (32); neither can be set on a melee grant, so the bits are free there.
//     An old JA ignores them (= ENEMY03 brawler); an old bridge never sets them.
#include <cstdint>
#include <cstring>
#include "kja_enemy03_ENEMY03_v001.h"

namespace kja_echani {
// grant flag bits (melee grants only) ----
constexpr uint32_t Duel = 0x01000000u;       // the creature is the opponent of a live duel session
constexpr uint32_t Yield = 0x02000000u;      // the opponent sits on the K2 floor: stand down
constexpr uint32_t PlayerDown = 0x04000000u; // the player sits on the K2 floor: stand down (K2 scores the loss)
constexpr uint32_t Footwork = 0x08000000u;   // Echani footwork: short side-steps after a strike (presentation)
constexpr uint32_t Mask = Duel | Yield | PlayerDown | Footwork;
constexpr uint32_t TacticsBit = 0x40u, AllyBit = 32u; // kja_eai04::Tactics, kja_companion::Ally (asserted in the tests)

inline bool melee_grant(const kja_npc_grant& g) {
    return kja_enemy03::tagged(g) && !(g.flags & (TacticsBit | AllyBit));
}
inline bool duel(const kja_npc_grant& g) {
    return melee_grant(g) && (g.flags & Duel) != 0;
}
inline bool stand_down(const kja_npc_grant& g) {
    return duel(g) && (g.flags & (Yield | PlayerDown)) != 0;
}
inline bool footwork(const kja_npc_grant& g) {
    return duel(g) && (g.flags & Footwork) != 0 && !stand_down(g);
}
// Clear-then-set: the bridge calls this every frame on every owned grant (never touches bits outside Mask).
inline uint32_t with_bits(uint32_t flags, bool is_duel, bool yield, bool player_down, bool foot) {
    flags &= ~Mask;
    if (!is_duel) return flags;
    return flags | Duel | (yield ? Yield : 0u) | (player_down ? PlayerDown : 0u) | (foot ? Footwork : 0u);
}

// K2 forfeit rules (nwscript FORFEIT_*, PartyTable+0x250) ----
enum Forfeit : uint32_t {
    NoForce = 1u,
    NoItems = 2u,
    NoWeapons = 4u,
    SwordOnly = 8u,
    NoArmor = 16u,
    NoRanged = 32u,
    NoSaber = 64u,
    NoItemButShield = 128u
};
constexpr uint32_t KnownForfeit = 0xffu;
struct Rules {
    uint32_t flags = 0;
    bool from_k2 = false; // flags actually enforced; from_k2 = K2's own SetForfeitConditions
    bool no_force() const { return (flags & NoForce) != 0; }
    bool any() const { return flags != 0; }
};
// K2 flags win when set (they are the duel's own rules). A live Echani session with no K2 flags uses the profile
// default (INI echani01_default_rules. Unknown bits are ignored (logged by the caller).
inline Rules rules(uint32_t k2_flags, bool echani_session, uint32_t default_rules) {
    Rules r;
    k2_flags &= KnownForfeit;
    if (k2_flags) {
        r.flags = k2_flags;
        r.from_k2 = true;
    } else if (echani_session)
        r.flags = default_rules & KnownForfeit;
    return r;
}

// weapon classes (protocol/kja_equipment_v001.h KJA_W_*) ----
inline bool saber_class(uint32_t w) {
    return w == KJA_W_SABER || w == KJA_W_STAFF || w == KJA_W_SHORT;
}
inline bool ranged_class(uint32_t w) {
    return w >= KJA_W_PISTOL && w <= KJA_W_HEAVY;
}
inline bool armed(uint32_t w) {
    return w != KJA_W_NONE;
}

// vetoes ----
enum Veto : uint8_t { V_NONE = 0, V_WEAPON, V_RANGED, V_SABER, V_YIELD, V_PLAYER_DOWN, V_FORCE, V_COUNT };
inline const char* veto_name(Veto v) {
    static const char* const n[V_COUNT] = {"none",  "no_weapons",  "no_ranged", "no_lightsaber",
                                           "yield", "player_down", "no_force"};
    return v < V_COUNT ? n[v] : "?";
}
// Player text on the DOORBASH01 prompt line (shown once per session and veto).
inline const char* veto_text(Veto v) {
    switch (v) {
        case V_WEAPON: return "Echani duel: fight unarmed";
        case V_RANGED: return "Duel rules: no ranged weapons";
        case V_SABER: return "Duel rules: no lightsaber";
        case V_FORCE: return "Duel rules: no Force powers";
        case V_YIELD: return "Your opponent yields";
        case V_PLAYER_DOWN: return "You are beaten";
        default: return "";
    }
}
// A player OUT contact (CB01 request after routing). weapon_class = the player's hand class of this contact (KJA_W_NONE
// for fists and kicks). Opponent = the target is the live session's opponent.
inline Veto player_out(const Rules& r, uint32_t weapon_class, bool opponent, bool yield, bool player_down) {
    if (opponent && player_down) return V_PLAYER_DOWN;
    if (opponent && yield) return V_YIELD;
    if (!armed(weapon_class)) return V_NONE;
    if (r.flags & NoWeapons) return V_WEAPON;
    if ((r.flags & NoRanged) && ranged_class(weapon_class)) return V_RANGED;
    if ((r.flags & NoSaber) && saber_class(weapon_class)) return V_SABER;
    return V_NONE;
}
// An NPC IN contact from the session opponent: refused once either fighter is down.
inline Veto npc_in(bool from_opponent, bool yield, bool player_down) {
    if (!from_opponent) return V_NONE;
    return player_down ? V_PLAYER_DOWN : yield ? V_YIELD : V_NONE;
}
// AddCastSpellActions by the player: only casts that the bridge itself issued (INPUT02b Q, THROWNATIVE, FP02) are
// locked out; K2's own GUI path keeps its native forfeit (the caller decides from the return address).
inline bool lock_cast(const Rules& r, bool caster_is_player, bool from_bridge) {
    return r.no_force() && caster_is_player && from_bridge;
}

// session state machine (one opponent at a time) ----
enum End : uint8_t {
    E_NONE = 0,
    E_NOT_HOSTILE,
    E_DEAD,
    E_GONE,
    E_AREA,
    E_LOAD,
    E_DISABLED,
    E_FAULT,
    E_REPLACED,
    E_COUNT
};
inline const char* end_name(End e) {
    static const char* const n[E_COUNT] = {"none", "not_hostile", "dead",  "gone",    "area",
                                           "load", "disabled",    "fault", "replaced"};
    return e < E_COUNT ? n[e] : "?";
}
struct Min1 {
    bool known = false, forced = false;
    int original = 0;
}; // forced = ECHANI01 wrote 1 over an original 0
struct Session {
    bool active = false, echani = false;
    uint32_t opponent = 0x7f000000u, player = 0x7f000000u, area = 0x7f000000u, serial = 0;
    Min1 npc_min1, player_min1;
    bool yield = false, player_down = false;
    uint64_t began_ms = 0, yield_ms = 0, down_ms = 0;
    uint32_t shown = 0; // shown: bit per Veto already put on the prompt line
};
// Inputs observed this frame for the session opponent (or a candidate).
struct Observe {
    bool exists = false, hostile = false, owned = false;
    int hp = 0, max_hp = 0;
    int min1 = 0;
    uint32_t area = 0x7f000000u;
};
// Who may open a session: the configured Echani profile (Atris) when K2 marks the fight non-lethal (Min1HP on the
// opponent) or posts duel rules; or (generic) any owned melee grant with Min1HP while K2 duel rules are posted (the
// vanilla dojo sisters).
inline bool qualifies(bool echani_profile, bool generic_enabled, bool melee, int npc_min1, uint32_t k2_forfeit) {
    if (!melee) return false;
    if (echani_profile) return npc_min1 != 0 || (k2_forfeit & KnownForfeit) != 0;
    return generic_enabled && npc_min1 != 0 && (k2_forfeit & KnownForfeit) != 0;
}
// Session end (checked every frame, owned or not): JA release alone does NOT end it (the end dialogue releases first;
// K2's own AI must never fight a lethal round in between). The fight is over when the opponent is no longer hostile
// (the vanilla end: ChangeToStandardFaction 5), dead, gone, or the area/load changes.
inline End step_end(const Session& s, const Observe& o, uint32_t area_now, bool loading) {
    if (!s.active) return E_NONE;
    if (loading) return E_LOAD;
    if (area_now != s.area) return E_AREA;
    if (!o.exists) return E_GONE;
    if (o.hp <= 0) return E_DEAD;
    if (!o.hostile) return E_NOT_HOSTILE;
    return E_NONE;
}
// Floors: a fighter is down when its K2 HP is at or below the configured floor (1 = the Min1HP floor).
inline bool down(int hp, int floor_hp) {
    return hp > 0 && hp <= floor_hp;
}
// Restore decision for one Min1HP flag at session end: write the original back only if ECHANI01 forced it and the value
// is still the one ECHANI01 wrote (a K2 script that changed it meanwhile wins).
inline bool restore_needed(const Min1& m, int current) {
    return m.known && m.forced && current == 1 && m.original == 0;
}
} // namespace kja_echani
