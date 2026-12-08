#pragma once
#include "kja_brain_motion_BRAINMOTION01_v001.h"
// K2 keeps every d20, damage die, shield, device, save and script. JA decides position, timing and tells; each
// committed strike produces AT MOST ONE K2 roll (the existing combat v4 event ring -> ENEMY01 route -> TEMPO01 token ->
// K2 attack 0x006e0b10).
//
// Pure shared header: no engine, no Windows, no globals. Used by the K2 bridge (grant pack, contact request, clip
// channel), the JA game (kja_enemyai05_ENEMYAI05_v002.inl drives it) and k2/v004/tests_ENEMYAI05_v002.cpp.
//
//  * off-screen rule (design 4.3): an attacker outside the player's +-70 deg camera cone commits only light strikes
//    (and beast lunges), only after a K2 audio cue >= 600 ms earlier, with +300 ms on the tell, at most one per 3 s per
//    target.
//  * concurrent-commit cap (4.3): TELL..ACTIVE weights (heavy/gap/special/charge/bash/ring count 2) <= the kit cap.
//  * one coordinator per target (4.4): brains fight the player AND party companions; contacts carry the real target.
//  * STALKER feints, rear circling, growl cue, break-off when faced; PACK pinner/flanker roles, leader howl, regroup on
//    a packmate death, scatter on the leader's death or half the pack down; LEADER/VENOM/REGEN/BOSS behaviours.
//  * BRUTE charge only at 5-12 m with LOS, 8 s cooldown, ctaunt roar tell; droid BRUTE = ring slam, no beast charge.
//  * RAMMER anti-kite gap closer (every melee brain, 4.5); guard wall bash lunge (2 m), interpose hook toward gunners.
//  * mines activate within 6 m with a 1200/600/300 ms beep cadence (cue pulses); stationary device turrets (HEAVY
//    brain).
//  * contact stagger is computed inside step for the exact planned contact time (no glue estimate).
//
// Transport (no ABI change; kja_npc_ENEMY01_v002.h stays frozen). A brain grant is neither an ENEMY02 (ranged) nor an
// ENEMY03 (melee) grant; it carries its own reserved-word tag so neither old path (Grenadier punch, AIDROID02) can
// claim it.
//   reserved[0] GrantTag | brain (bits 0-3) | kit tier (4-5) | shield state (6-7) | overlays (8-15)
//   reserved[1] tell/10 ms (0-7) | recover-on-contact/10 (8-15) | recover-on-whiff/10 (16-23) | strike gap/50 (24-31)
//   reserved[2] reach cm/2 (0-7) | arc deg (8-15, 255 = 360) | walk cm/s /4 (16-23) | active/10 ms (24-31)
//   reserved[3] lock % (0-6) | machine (7) | backstep cm/4 (8-15) | turn deg/s (16-23) | vent range dm (24-31)
//   flags bits 8-11 shield overload/100 ms, 12-15 vent/250 ms, 16-23 run cm/s /4. Bits 0-5 stay ENEMY01/ally, bit 6
//                (ENEMYAI04 Tactics) and 7 are never set, 24-31 belong to ECHANI01/MELEE01 on melee grants and stay 0 here.
//   profile_id the ENEMYAI05 extension word on brain grants and on
//                Selected ranged grants: tag 0xA5 (24-31) | profile index (0-7) | ranged brain (8-10) | guard (11)
//                | player poisoned (12, dynamic). No tag = not an ENEMYAI05 grant.
//   A brain contact is a kja_cb_event with reserved=ContactTag, attack_token=strike sequence, loadout_revision=owner epoch.
//   target = the K2 id of the player or a party member (target_generation = that member's snapshot generation).
//   JA reports the brain state in kja_npc_status.saber_move (status_word; a brain NPC has no saber move).
// Knowledge: Game AI Uncovered (Roberts ed.) p.46-47 resume by priority / attack tokens, p.54-56 sixth sense, hook
// points, non-adjacent assignment and swap cooldown, p.209-210 coordinator writes data, agents decide; Level Up!
// (Rogers) p.421 move/fight/hurt, p.425 blocker (shield) rhythm, p.428-433 chasers, p.443 tells ("growls or yells
// before swinging or charging", "laser sight has to acquire target", "charges up before firing"), p.483 laser-sight
// sweep then fire, p.484 boss push-away; Game Anim (Cooper) p.55 longer anticipation for bigger damage, p.184 contact
// frame, p.190 small damage does not interrupt; boss-encounter-quality skill: committed strikes never track after the
// lock, recovery covers the flank, adds never consume a punish window, stale attack tokens rejected while a newer
// attack is active.
#include "kja_npc_core_ENEMY01_v002.h" // kja_npc_grant (frozen ABI), common_gates, snapshot_entity, kja_cb::DamageRequest
#include "kja_capability_DROIDMELEE01_v001.h" // Contact floor / standoff geometry, grant capability bits
#include <cstdint>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <algorithm>

namespace kja_eai05 {
constexpr uint32_t GrantTag = 0xe5050000u, ContactTag = 0xc5050000u, StatusMagic = 0x17u; // StatusMagic: 5 bits
constexpr uint32_t AllyBit = 32u, TacticsBit = 0x40u;
constexpr uint32_t Enemy03ContactTag = 0xc3030000u; // kja_enemy03::ContactTag (the tests assert equality)
// [kja] enemy03_contact_rolls. 1 lets ENEMY03 humanoid melee contacts skip the BLASTER01 metadata gate that drops them.
inline bool& enemy03_contact_rolls() {
    static bool v = false;
    return v;
} // C++14-safe single instance (JA builds C++14)
// combat_runtime: does this routed melee contact skip the BLASTER01 metadata gate? Brain contacts always (route already
// validated grant, epoch, generation, item and the stale guard); ENEMY03 contacts only with enemy03_contact_rolls=1.
inline bool skips_metadata_gate(uint32_t reserved, bool enemy03_rolls) {
    return reserved == ContactTag || (enemy03_rolls && reserved == Enemy03ContactTag);
}
// Stationary (bit 22) on an ENEMY02 (ranged) grant WITHOUT the ENEMYAI04 Tactics bit: a turret. JA keeps the stock aim
// but zeroes every translation and gates the trigger behind a 700 ms laser-sight lock, 3-shot bursts and a 1500 ms
// cool.
constexpr uint32_t Stationary = 0x00400000u;
inline bool stationary(const kja_npc_grant& g) {
    return (g.reserved[0] & 0xffff0000u) == 0xe2020000u && !(g.flags & (TacticsBit | AllyBit)) &&
           (g.flags & Stationary);
}
// B_STANDOFF = a no-melee, no-gun body (no legal strike clip or no melee route): holds a 4-6 m hook, never translates
// inward under standoff_min, never contacts. It runs on the chassis (melee_brain) and is a machine.
enum Brain : unsigned {
    B_NONE = 0,
    B_RAMMER,
    B_GUNNER,
    B_HEAVY,
    B_HOVER,
    B_STALKER,
    B_PACK,
    B_SWARM,
    B_BRUTE,
    B_NONCOMBATANT,
    B_STANDOFF,
    B_COUNT
};
enum Overlay : unsigned {
    O_SHIELD = 1u,
    O_DEVICE = 2u,
    O_GRENADIER = 4u,
    O_BOSS = 8u,
    O_LEADER = 16u,
    O_VENOM = 32u,
    O_REGEN = 64u,
    O_MINE = 128u
};
enum Shield : unsigned { SH_UNKNOWN = 0, SH_UP = 1, SH_DOWN = 2 };
enum Kit : unsigned { K0 = 0, K1 = 1, K2 = 2, K3 = 3 };
enum Loco : int { L_HOLD = 0, L_APPROACH, L_CIRCLE, L_RETREAT, L_BACKSTEP, L_FLEE, L_HOOK, L_COUNT };
enum Atk : int { A_READY = 0, A_TELL, A_LOCK, A_ACTIVE, A_RECOVER, A_COOLDOWN, A_STAGGER, A_COUNT };
// Attack kinds. GAP/CHARGE/BASH/FEINT are locked dashes; RING is a 360-degree slam; HOWL is a taunt with no contact
// (leader howl, boss transition presentation); AIM is a ranged aim-settle / spin-up / laser lock.
enum Kind : int { K_LIGHT = 0, K_HEAVY, K_GAP, K_SPECIAL, K_CHARGE, K_BASH, K_RING, K_FEINT, K_HOWL, K_AIM, K_COUNT };
enum ShieldPhase : int { SP_NONE = 0, SP_PRESS, SP_OVERLOAD, SP_VENT };
enum Role : int { ROLE_NONE = 0, ROLE_PINNER, ROLE_FLANKER };
enum HookPref : int { HP_NONE = 0, HP_FRONT, HP_REAR, HP_SIDE, HP_GUARD };
enum RangedBrain : unsigned { RB_NONE = 0, RB_GUNNER = 1, RB_HEAVY = 2, RB_HOVER = 3, RB_TURRET = 4 };
inline const char* brain_name(unsigned b) {
    static const char* n[] = {"none", "rammer", "gunner", "heavy",        "hover",   "stalker",
                              "pack", "swarm",  "brute",  "noncombatant", "standoff"};
    return b < B_COUNT ? n[b] : "?";
}
inline int brain_index(const char* s) {
    if (!s) return -1;
    for (unsigned b = 0; b < B_COUNT; ++b)
        if (!std::strcmp(s, brain_name(b))) return int(b);
    return -1;
}
inline const char* overlay_name(unsigned bit) {
    switch (bit) {
        case O_SHIELD: return "shield";
        case O_DEVICE: return "device";
        case O_GRENADIER: return "grenadier";
        case O_BOSS: return "boss";
        case O_LEADER: return "leader";
        case O_VENOM: return "venom";
        case O_REGEN: return "regen";
        case O_MINE: return "mine";
        default: return "?";
    }
}
inline unsigned overlay_bit(const char* s) {
    for (unsigned b = 1; b <= 128; b <<= 1)
        if (!std::strcmp(s, overlay_name(b))) return b;
    return 0;
}
inline const char* loco_name(int l) {
    static const char* n[] = {"hold", "approach", "circle", "retreat", "backstep", "flee", "hook"};
    return l >= 0 && l < L_COUNT ? n[l] : "?";
}
inline const char* atk_name(int a) {
    static const char* n[] = {"READY", "TELL", "LOCK", "ACTIVE", "RECOVER", "COOLDOWN", "STAGGER"};
    return a >= 0 && a < A_COUNT ? n[a] : "?";
}
inline const char* kind_name(int k) {
    static const char* n[] = {"light", "heavy", "gap", "special", "charge", "bash", "ring", "feint", "howl", "aim"};
    return k >= 0 && k < K_COUNT ? n[k] : "?";
}
inline const char* shield_name(unsigned s) {
    static const char* n[] = {"unknown", "up", "down"};
    return s <= 2 ? n[s] : "?";
}
inline const char* role_name(int r) {
    static const char* n[] = {"none", "pinner", "flanker"};
    return r >= 0 && r <= 2 ? n[r] : "?";
}
inline const char* ranged_name(unsigned r) {
    static const char* n[] = {"none", "gunner", "heavy", "hover", "turret"};
    return r <= 4 ? n[r] : "?";
}
inline bool machine_brain(unsigned b) {
    return b == B_RAMMER || b == B_GUNNER || b == B_HEAVY || b == B_HOVER || b == B_NONCOMBATANT || b == B_STANDOFF;
} // + standoff
// Brains that run on the JA chassis (step). B_HEAVY on the chassis = a stationary device turret (no gun: K2 owns its
// device).
inline bool melee_brain(unsigned b) {
    return b == B_RAMMER || b == B_HOVER || b == B_STALKER || b == B_PACK || b == B_SWARM || b == B_BRUTE ||
           b == B_NONCOMBATANT || b == B_HEAVY || b == B_STANDOFF;
} // + standoff (chassis, never attacks)
inline bool beast_brain(unsigned b) {
    return b == B_STALKER || b == B_PACK || b == B_SWARM || b == B_BRUTE;
}
inline bool gap_kind(int k) {
    return k == K_GAP || k == K_CHARGE || k == K_BASH || k == K_FEINT;
}
// Concurrent-commit weight (design 4.3): heavy and special attacks count double; a howl/taunt or aim settle counts 0.
inline int kind_weight(int k) {
    return k == K_LIGHT || k == K_FEINT ? 1 : k == K_HOWL || k == K_AIM ? 0 : 2;
}

// extension word (kja_npc_grant.profile_id) -------------------------------------------------------------------------
constexpr uint32_t ExtTag = 0xA5000000u;
// (bits 13-23, all 0 without [kja] capability): cap (13) = the capability gate covers this grant; noanim (14) = no
// legal strike clip or no melee route (JA never starts a melee tell, K2 refuses its contacts with R_NOANIM, the legacy
// brawler path refuses it); floor_q (15-21) = body-contact floor vs the player in 4 cm steps; standoff_k (22-23) =
// standoff_min_m - 2.5 m.
struct Ext {
    unsigned profile = 0, ranged = RB_NONE;
    bool guard = false, poisoned = false;
    bool cap = false, noanim = false;
    unsigned floor_q = 0, standoff_k = 0;
};
inline bool ext_tagged(uint32_t w) {
    return (w & 0xff000000u) == ExtTag;
}
inline uint32_t ext_pack(const Ext& x) {
    return ExtTag | (x.profile & 255u) | ((x.ranged & 7u) << 8) | (x.guard ? 0x800u : 0u) |
           (x.poisoned ? 0x1000u : 0u) | (x.cap ? 0x2000u : 0u) | (x.noanim ? 0x4000u : 0u) |
           ((x.floor_q & 127u) << 15) | ((x.standoff_k & 3u) << 22);
}
inline Ext ext_unpack(uint32_t w) {
    Ext x;
    if (!ext_tagged(w)) return x;
    x.profile = w & 255u;
    x.ranged = (w >> 8) & 7u;
    x.guard = (w & 0x800u) != 0;
    x.poisoned = (w & 0x1000u) != 0;
    x.cap = (w & 0x2000u) != 0;
    x.noanim = (w & 0x4000u) != 0;
    x.floor_q = (w >> 15) & 127u;
    x.standoff_k = (w >> 22) & 3u;
    return x;
}
inline float ext_floor_m(const Ext& x) {
    return x.cap ? kja_dm01::floor_of_q(x.floor_q) : 0.f;
}
inline float ext_standoff_m(const Ext& x) {
    return x.cap ? kja_dm01::standoff_min(ext_floor_m(x), kja_dm01::standoff_cfg_of_k(x.standoff_k)) : 0.f;
}
inline unsigned ranged_brain(const kja_npc_grant& g) {
    return ext_unpack(g.profile_id).ranged;
}
inline void ext_set_poisoned(kja_npc_grant& g, bool on) {
    if (ext_tagged(g.profile_id)) g.profile_id = (g.profile_id & ~0x1000u) | (on ? 0x1000u : 0u);
}

// parameters (the bridge packs the INI values; JA unpacks) -------------------------------------------------------
struct Params {
    unsigned brain = B_NONE, overlays = 0, kit = K1, shield = SH_UNKNOWN;
    unsigned tell_ms = 600, active_ms = 150, recover_hit_ms = 650, recover_whiff_ms = 900, strike_gap_ms = 2000,
             lock_pct = 70;
    float reach_m = 1.4f, arc_deg = 70.f, walk_mps = 1.5f, run_mps = 1.5f, backstep_m = .8f, turn_dps = 90.f,
          vent_range_m = 3.5f;
    unsigned overload_ms = 900, vent_ms = 3000;
    bool machine = true;
    bool guard = false, poisoned = false; // From the extension word (guard wall variant; the player is poisoned by K2)
};
inline unsigned clampu(unsigned v, unsigned lo, unsigned hi) {
    return v < lo ? lo : v > hi ? hi : v;
}
inline unsigned q(float v, float unit, unsigned hi) {
    if (!std::isfinite(v) || v <= 0.f) return 0;
    const unsigned x = unsigned(v / unit + .5f);
    return x > hi ? hi : x;
}
inline bool tagged(const kja_npc_grant& g) {
    return (g.reserved[0] & 0xffff0000u) == GrantTag;
}
inline unsigned brain(const kja_npc_grant& g) {
    return tagged(g) ? g.reserved[0] & 15u : B_NONE;
}
inline void pack(kja_npc_grant& g, const Params& p) {
    g.reserved[0] =
        GrantTag | (p.brain & 15u) | ((p.kit & 3u) << 4) | ((p.shield & 3u) << 6) | ((p.overlays & 255u) << 8);
    g.reserved[1] = q(float(p.tell_ms), 10, 255) | (q(float(p.recover_hit_ms), 10, 255) << 8) |
                    (q(float(p.recover_whiff_ms), 10, 255) << 16) | (q(float(p.strike_gap_ms), 50, 255) << 24);
    const unsigned arc = p.arc_deg >= 359.f ? 255u : q(p.arc_deg, 1, 254);
    g.reserved[2] = q(p.reach_m * 100.f, 2, 255) | (arc << 8) | (q(p.walk_mps * 100.f, 4, 255) << 16) |
                    (q(float(p.active_ms), 10, 255) << 24);
    g.reserved[3] = clampu(p.lock_pct, 0, 100) | (p.machine ? 0x80u : 0u) | (q(p.backstep_m * 100.f, 4, 255) << 8) |
                    (q(p.turn_dps, 1, 255) << 16) | (q(p.vent_range_m * 10.f, 1, 255) << 24);
    g.flags = (g.flags & ~0x00ffff00u) | (q(float(p.overload_ms), 100, 15) << 8) |
              (q(float(p.vent_ms), 250, 15) << 12) | (q(p.run_mps * 100.f, 4, 255) << 16);
    Ext x = ext_unpack(g.profile_id);
    if (!ext_tagged(g.profile_id)) x.profile = g.profile_id & 255u;
    x.guard = p.guard;
    x.poisoned = p.poisoned;
    g.profile_id = ext_pack(x);
}
inline Params unpack(const kja_npc_grant& g) {
    Params p;
    if (!tagged(g)) return p;
    const uint32_t* r = g.reserved;
    p.brain = r[0] & 15u;
    p.kit = (r[0] >> 4) & 3u;
    p.shield = (r[0] >> 6) & 3u;
    p.overlays = (r[0] >> 8) & 255u;
    p.tell_ms = (r[1] & 255u) * 10u;
    p.recover_hit_ms = ((r[1] >> 8) & 255u) * 10u;
    p.recover_whiff_ms = ((r[1] >> 16) & 255u) * 10u;
    p.strike_gap_ms = (r[1] >> 24) * 50u;
    p.reach_m = float(r[2] & 255u) * .02f;
    const unsigned arc = (r[2] >> 8) & 255u;
    p.arc_deg = arc == 255u ? 360.f : float(arc);
    p.walk_mps = float((r[2] >> 16) & 255u) * .04f;
    p.active_ms = (r[2] >> 24) * 10u;
    p.lock_pct = r[3] & 127u;
    p.machine = (r[3] & 0x80u) != 0;
    p.backstep_m = float((r[3] >> 8) & 255u) * .04f;
    p.turn_dps = float((r[3] >> 16) & 255u);
    p.vent_range_m = float(r[3] >> 24) * .1f;
    p.overload_ms = ((g.flags >> 8) & 15u) * 100u;
    p.vent_ms = ((g.flags >> 12) & 15u) * 250u;
    p.run_mps = float((g.flags >> 16) & 255u) * .04f;
    if (p.turn_dps < 1.f) p.turn_dps = 90.f;
    if (p.run_mps < p.walk_mps) p.run_mps = p.walk_mps;
    const Ext x = ext_unpack(g.profile_id);
    p.guard = x.guard;
    p.poisoned = x.poisoned;
    return p;
}
inline bool valid(const kja_npc_grant& g) {
    if (!tagged(g) || (g.flags & (AllyBit | TacticsBit | 0x80u))) return false;
    const Params p = unpack(g);
    return p.brain > B_NONE && p.brain < B_COUNT && p.shield <= SH_DOWN && p.lock_pct <= 100 && p.walk_mps > 0.f;
}
// Dynamic bits refreshed by the bridge every frame (kit follows the player's live loadout; shield follows K2's effect).
inline void set_dynamic(kja_npc_grant& g, unsigned kit, unsigned shield) {
    if (!tagged(g)) return;
    g.reserved[0] = (g.reserved[0] & ~0xf0u) | ((kit & 3u) << 4) | ((shield & 3u) << 6);
}

// player kit tier (design 4.3) ------------------------------------------------------------------------------------
// K0 = T3-M4 body (PLAYDROID01), K1 = no lightsaber, K2 = lightsaber (or saber + Force), K3 = level 15+ with a
// lightsaber.
inline unsigned kit_tier(bool droid_body, bool saber, unsigned level) {
    if (droid_body) return K0;
    if (!saber) return K1;
    return level >= 15 ? K3 : K2;
}
struct KitKnobs {
    float tell_mult = 1.f;
    unsigned melee_tickets = 2, committed_cap = 2;
    bool feints = false;
};
inline KitKnobs kit_knobs(unsigned kit) {
    static const KitKnobs t[4] = {{1.10f, 2, 2, false}, {1.00f, 2, 2, false}, {.90f, 3, 2, true}, {.80f, 3, 3, true}};
    return t[kit & 3u];
}
// Feints (design 4.3 table): K0 never, K1 stalkers only, K2+ every beast brain that lunges. Machines never feint.
inline bool feints_allowed(unsigned kit, unsigned brain) {
    if (machine_brain(brain) || !(brain == B_STALKER || brain == B_PACK)) return false;
    return (kit & 3u) == K1 ? brain == B_STALKER : kit_knobs(kit).feints;
}
// Tell floors (design 4.3 invariants): light 350, heavy/gap/charge/bash/ring 700, special 900 ms; tell_scale floor
// 0.75.
inline unsigned tell_floor(int kind) {
    return kind == K_LIGHT || kind == K_FEINT ? 350u
           : kind == K_SPECIAL                ? 900u
           : kind == K_HOWL || kind == K_AIM  ? 0u
                                              : 700u;
}
inline unsigned effective_tell(unsigned base_ms, int kind, unsigned kit, bool hurt_machine) {
    float t = float(base_ms) * kit_knobs(kit).tell_mult;
    if (hurt_machine) t *= .85f;
    const unsigned v = unsigned(t + .5f), f = tell_floor(kind);
    return v < f ? f : v;
}

// per-brain behaviour constants (compiled; numbers from the design tables, [P] knobs) -----------------------------
struct BrainDef {
    int kind = K_LIGHT;        // default strike class inside reach
    float gap_m = 0.f;         // telegraphed gap closer distance (0 = none): lunge / charge / anti-kite dash
    float gap_trigger_m = 0.f; // start the gap closer only within this distance (0 = gap_m + reach)
    float gap_min_m = 0.f;     // And only beyond this distance (BRUTE charge 5 m)
    int gap_cooldown_ms = 0;   // between two gap closers (BRUTE charge 8 s)
    bool gap_native =
        false; // the gap closer is a primary attack (stalker/pack lunge, brute charge); else anti-kite only
    float wait_r = 3.f;
    bool circle = false;         // beasts circle while waiting; machines hold
    float flee_hp = 0.f;         // flee below this HP fraction (0 = never)
    float disengage_hp = 0.f;    // one disengage to a far hook below this fraction (0 = never)
    float retreat_after_m = 0.f; // swarm: retreat this far after every strike
    bool pincer = false;         // second holder takes a hook 120-180 deg away
    bool attacks = true;         // NONCOMBATANT / mine / device turret never attack
    bool stationary = false;     // device turret: never translates
    bool breakoff = false;       // stalker: breaks off when faced during the approach
    float approach_run_m = 4.f;  // beasts run beyond this distance, walk inside
};
constexpr float GuardBashM = 2.f, RammerGapM = 2.f, ChargeMinM = 5.f, ChargeTriggerM = 12.f, MineActivateM = 6.f,
                RingStompReachM = 3.5f;
constexpr int ChargeCooldownMs = 8000;
// His hounds ran for good under 20 % health. False = no beast flees, disengages, scatters, steps back after a
// packmate's death, darts away after a bite or stands off while its poison runs. Circling, feints and lunges stay.
constexpr bool BeastsRunAway = false;
inline BrainDef brain_def(unsigned b, unsigned overlays, bool machine = false) {
    BrainDef d;
    switch (b) {
        case B_RAMMER:
            d.pincer = true;
            d.wait_r = 3.f;
            d.gap_m = RammerGapM;
            break; // anti-kite ram lunge (design 4.5)
        case B_HOVER:
            if (overlays & O_MINE) {
                d.attacks = false;
                d.wait_r = 1.5f;
            } else {
                d.wait_r = 4.f;
                d.gap_m = 2.5f;
            }
            break;
        case B_STALKER:
            d.gap_m = 2.5f;
            d.gap_trigger_m = 4.5f;
            d.gap_native = true;
            d.wait_r = 6.f;
            d.circle = true;
            d.flee_hp = BeastsRunAway ? .15f : 0.f;
            d.disengage_hp = BeastsRunAway ? .40f : 0.f;
            d.breakoff = true;
            break;
        case B_PACK:
            d.gap_m = 4.f;
            d.gap_trigger_m = 5.5f;
            d.gap_native = true;
            d.wait_r = 4.f;
            d.circle = true;
            d.flee_hp = BeastsRunAway ? .20f : 0.f;
            break;
        case B_SWARM:
            d.wait_r = 4.f;
            d.circle = true;
            d.flee_hp = BeastsRunAway ? .50f : 0.f;
            d.retreat_after_m = BeastsRunAway ? 3.5f : 0.f;
            d.gap_m = 2.f;
            break;
        case B_BRUTE:
            if (machine) {
                d.kind = K_RING;
                d.gap_m = RammerGapM;
                d.wait_r = 3.5f;
            } // droid BRUTE: ground slam ring + anti-kite step-in
            else {
                d.kind = K_HEAVY;
                d.gap_m = 9.f;
                d.gap_trigger_m = ChargeTriggerM;
                d.gap_min_m = ChargeMinM;
                d.gap_cooldown_ms = ChargeCooldownMs;
                d.gap_native = true;
                d.wait_r = 3.5f;
            }
            break;
        case B_NONCOMBATANT:
            d.attacks = false;
            d.wait_r = 6.f;
            break;
        case B_HEAVY:
            d.attacks = false;
            d.stationary = true;
            d.wait_r = 0.f;
            break; // device turret: K2 owns the device (native handoff)
        case B_STANDOFF:
            d.attacks = false;
            d.wait_r = kja_dm01::DefaultStandoffRadiusM;
            break; // 5 m hook, no contact
        default: break;
    }
    if (overlays & O_DEVICE)
        d.wait_r = std::min(d.wait_r > 0.f ? d.wait_r : 3.f, 3.f); // DEVICE: wait in the 3 m device band, front hook
    return d;
}
inline BrainDef brain_def(const struct Params& p) {
    return brain_def(p.brain, p.overlays, p.machine);
}

// the chassis: locomotion + attack machines (design 4.1, 4.2) ----------------------------------------------------
constexpr int PauseRestartMs =
    1000; // a tell interrupted by a K2 pause longer than this restarts from zero (design 4.7)
constexpr float TurnFirstDeg = 30.f;  // machines translate only within this of the travel direction
constexpr float StrikeFaceDeg = 25.f; // a tell starts only when facing the target this well
constexpr int TicketHoldMaxMs = 4000;
constexpr int OutOfReachMs = 2500; // anti-kite: gap closer after this long out of reach
constexpr int CircleFlipMinMs = 2000, CircleFlipMaxMs = 4000;
constexpr int DisengageMs = 3000;
constexpr float SixthSenseM = 1.5f;   // 360 deg awareness (Game AI Uncovered p.54)
constexpr float GapSpeedScale = 1.6f; // lunge travel speed = run x this (dash)
constexpr int ChargeWallStaggerMs = 1500, GapWallExtraMs = 600, ChargeOvershootRecoverMs = 1600;
constexpr int OffscreenCueMs = 600, OffscreenBonusMs = 300, OffscreenGapMs = 3000, CueStaleMs = 2500, CueShowMs = 700;
constexpr float FeintChance = .4f;
constexpr int FeintRecoverMs = 300, FeintGapMs = 900;
constexpr float FeintBackM = 1.f;
constexpr int BreakoffFacedMs = 300, BreakoffMs = 1500;
constexpr int HowlMs = 800, HowlConvergeMs = 4000;
constexpr float HowlRangeM = 15.f;
constexpr int BossWindowMs = 2500;
constexpr float BossP2 = .66f, BossP3 = .33f, BossP3Reach = 1.2f, BossP3Recover = .85f, BossP2Tell = .9f;
constexpr int RegroupMs = 1500, ScatterMinMs = 3000, ScatterMaxMs = 5000;
constexpr float ScatterR = 8.f, RegroupBackM = 1.f;
constexpr float RegenRestHp = .5f, RegenRejoinHp = .75f;
constexpr int RegenRestMaxMs = 8000, RegenCooldownMs = 10000;
constexpr float VenomMinR = 4.f, VenomMaxR = 6.f;
constexpr int RecoverFloorMs = 650;
constexpr float HookRouteDeg = 50.f; // a holder further than this around the target walks its hook ring first (pincer)
constexpr float PI = 3.14159265358979f;
inline float wrap180(float a) {
    while (a > 180.f) a -= 360.f;
    while (a < -180.f) a += 360.f;
    return a;
}
inline float bearing_deg(float x, float y) {
    return std::atan2(y, x) * 180.f / PI;
}
inline float turn_step(float cur, float want, float dps, int dt_ms) {
    const float err = wrap180(want - cur);
    if (std::fabs(err) <= 2.f) return cur;
    const int dt = dt_ms < 0 ? 0 : dt_ms > 200 ? 200 : dt_ms;
    const float maxd = dps * float(dt) * .001f;
    return wrap180(cur + (err > maxd ? maxd : err < -maxd ? -maxd : err));
}
inline int boss_phase(float hp_frac) {
    return hp_frac <= BossP3 ? 3 : hp_frac <= BossP2 ? 2 : 1;
}

constexpr int MaxOthers = 8;
struct In {
    int now = 0;               // ms, JA level.time (stops while K2 pauses the JA world)
    int wall_gap_ms = 0;       // wall-clock ms since the previous think (a K2 pause shows here, not in now)
    float tx = 0, ty = 0;      // target relative to me, metres (world axes)
    float target_hull_m = .4f; // the target's hull radius (T3-M4 0.4 m, PLAYDROID01)
    float yaw = 0;             // my facing, deg (world)
    bool has_target = true, visible = true;
    bool in_view = true;      // I am inside the PLAYER's camera cone (+-70 deg); party-companion targets: always true
    float view_rel_deg = 0.f; // signed angle target-facing -> (target->me), deg: 0 = in front of it, +-180 = behind it
    int hp = 1, max_hp = 1;
    bool held = false;        // K2 stun / knockdown / helpless (effects mask) or JA knockdown
    bool target_down = false; // the target is down / held: no new tells (no lock-down chains)
    bool ticket = false;
    bool contact_ok = true; // extra veto (tests); the stagger itself is checked against other_contact
    int other_contact[MaxOthers]{};
    int nother = 0;
    int stagger_ms = 600; // planned / last contacts of other attackers on my target
    int committed_others = 0;
    unsigned commit_cap = 2;  // coordinator: committed weights of others on my target
    bool offscreen_ok = true; // coordinator: no off-screen commit on my target in the last OffscreenGapMs
    bool have_hook = false;
    float hdx = 1.f, hdy = 0.f; // unit direction target -> my hook (world)
    int role = ROLE_NONE;
    bool pinner_telling = false; // PACK roles (coordinator)
    uint32_t pack_deaths = 0;
    bool leader_dead = false, half_down = false; // PACK morale events on my target (coordinator)
    bool howl_heard = false;                     // the pack leader howled recently (converge)
    bool target_poisoned = false; // VENOM: K2 reports the target poisoned (player only; bridge reads effect 35 at 1 Hz)
    bool blocked = false;         // the glue could not take the last step (wall)
    float floor_m = 0.f;          // Body-contact floor vs the target
    float standoff_min_m = 0.f;   // STANDOFF never translates inward closer than this (0 = 2.5 m default)
    float standoff_r_m = 0.f;     // STANDOFF hook radius (0 = brain_def wait_r)
    bool native_required = false;
    bool native_cue_ready = false;
    int native_gate = kja_bmotion::Wait; // optional BRAINMOTION01 cursor handshake
    bool melee_ok = true;                // False = the grant carries noanim: never start a melee tell
    float r1 = .5f;                      // uniform [0,1)
};
struct Out {
    float face = 0;
    bool move = false;
    float mx = 0, my = 0;
    float speed = 0;
    bool backward = false;
    bool want_ticket = false, release_ticket = false;
    int planned_contact = -1;
    bool emit = false, whiff = false, feint = false;
    int atk_changed = -1, loco_changed = -1; // new phase this think (-1 none)
    int shield_changed = -1;                 // new shield phase this think
    bool cue = false;                        // an audio cue started this think (off-screen warning, growl, mine beep)
    bool offscreen_commit = false; // a tell committed under the off-screen rule (coordinator stamps the 3 s gap)
    bool howl = false;             // the leader howl started (coordinator: converge)
    int boss_window_ms = 0;        // a boss phase transition opened a window of this length
    bool first = false;
    int weight = 0; // my committed weight right now (TELL..ACTIVE)
    int hook_pref = HP_NONE;
    bool rehook = false;
    bool breakoff = false, regroup = false, scatter = false;
};
struct State {
    uint32_t id = 0, epoch = 0;
    bool init = false;
    int loco = L_HOLD, atk = A_READY, atk_since = 0, loco_since = 0, kind = K_LIGHT;
    uint32_t seq = 0;
    bool emitted = false;
    float lock_face = 0.f;
    int tell_ms = 0, active_ms = 0, recover_ms = 0, stagger_until = 0;
    float gap_left = 0.f;
    bool gap_wall = false;
    int next_strike_ok = 0, held_since = -1, out_of_reach_since = -1, ticket_since = -1;
    float backstep_left = 0.f, retreat_left = 0.f;
    int circle_sign = 1, circle_flip_at = 0;
    unsigned shield_seen = SH_UNKNOWN;
    int shield_phase = SP_NONE, shield_until = 0;
    bool disengaged = false;
    int disengage_until = 0;
    bool fleeing = false;
    int last_hp = 0;
    int last_think = -1;
    int cue_at = -1;
    bool cue_on = false;
    bool offscreen = false; // off-screen cue / mine beep
    bool feint_last = false;
    int gap_ready_at = 0;
    int strikes = 0;
    int faced_since = -1, breakoff_until = 0;
    int samp_t = -1;
    float samp_d = 0.f;
    bool closing = false; // anti-kite: is the brain still closing in?
    bool howl_done = false;
    int boss_phase = 1;
    uint32_t deaths_seen = 0;
    int regroup_until = 0, scatter_until = 0;
    int regen_until = -1, regen_next_ok = 0;
    uint32_t attempts = 0, contacts = 0, whiffs = 0, tells = 0, feints = 0, staggers = 0, restarts = 0, denied = 0,
             overloads = 0;
    uint32_t cues = 0, offscreen_commits = 0, cap_denied = 0, breakoffs = 0, howls = 0, boss_windows = 0, regroups = 0,
             scatters = 0, venom_waits = 0, regen_rests = 0, charges = 0;
};
inline void reset(State& s, uint32_t id, uint32_t epoch, int now, float r) {
    s = State{};
    s.id = id;
    s.epoch = epoch;
    s.init = true;
    s.atk_since = s.loco_since = now;
    s.circle_sign = r < .5f ? -1 : 1;
    s.circle_flip_at = now + CircleFlipMinMs + int(r * float(CircleFlipMaxMs - CircleFlipMinMs));
    s.next_strike_ok = now + 400; // a fresh grant reads first
}
inline void set_atk(State& s, Out& o, int a, int now) {
    if (s.atk != a) {
        s.atk = a;
        s.atk_since = now;
        o.atk_changed = a;
    }
}
inline void set_loco(State& s, Out& o, int l, int now) {
    if (s.loco != l) {
        s.loco = l;
        s.loco_since = now;
        o.loco_changed = l;
    }
}
inline float hp_frac(const In& in) {
    return in.max_hp > 0 ? float(in.hp) / float(in.max_hp) : 1.f;
}
inline bool committed(int a) {
    return a == A_TELL || a == A_LOCK || a == A_ACTIVE;
}
inline bool contact_free(const In& in, int t) {
    if (!in.contact_ok) return false;
    for (int k = 0; k < in.nother && k < MaxOthers; ++k)
        if (std::abs(in.other_contact[k] - t) < in.stagger_ms) return false;
    return true;
}
inline float gap_distance(int kind, const BrainDef& d) {
    return kind == K_BASH ? GuardBashM : kind == K_FEINT ? d.gap_m * .5f : d.gap_m;
}
// Base tell per kind (before kit multiplier, hurt and floors). Boss phase 2+ shortens 10 % (floors still hold).
inline unsigned base_tell(int kind, const Params& p) {
    switch (kind) {
        case K_HEAVY: return std::max(900u, p.tell_ms);
        case K_GAP:
        case K_FEINT: return std::max(650u, p.tell_ms);
        case K_CHARGE: return 1000u;
        case K_BASH: return std::max(900u, p.tell_ms);
        case K_RING: return std::max(p.machine ? 1000u : 1200u, p.tell_ms);
        case K_SPECIAL: return std::max(1200u, p.tell_ms);
        case K_LIGHT: return p.guard ? std::max(550u, p.tell_ms * 2u / 3u) : p.tell_ms;
        default: return p.tell_ms;
    }
}
// One think. The glue applies Out.face through turn_step(turn_dps) and Out.move/speed through the usercmd.
inline Out step(const Params& p, const In& in, State& s) {
    Out o;
    const BrainDef d = brain_def(p);
    const int now = in.now;
    const float dist = std::sqrt(in.tx * in.tx + in.ty * in.ty);
    const float bearing = bearing_deg(in.tx, in.ty);
    const float hf = hp_frac(in);
    // BOSS (design 7.2): phases from live K2 HP only; P3 ranges +20 %, recovery -15 % (floor 650); never HP/damage.
    const int phase = (p.overlays & O_BOSS) ? boss_phase(hf) : 1;
    const float reach = (p.reach_m * (phase >= 3 ? BossP3Reach : 1.f)) + in.target_hull_m;
    const float ring_reach = (p.machine ? p.reach_m : RingStompReachM) + in.target_hull_m;
    o.face = in.has_target ? bearing : in.yaw;
    o.first = false;
    // Pause: a K2 pause longer than PauseRestartMs restarts an unfinished tell from zero (whole tell always visible).
    if (in.wall_gap_ms > PauseRestartMs && (s.atk == A_TELL || s.atk == A_LOCK)) {
        s.atk = A_TELL;
        s.atk_since = now;
        ++s.restarts;
        o.atk_changed = A_TELL;
    }
    const int dt = s.last_think < 0 ? 0
                                    : (now - s.last_think < 0     ? 0
                                       : now - s.last_think > 200 ? 200
                                                                  : now - s.last_think);
    s.last_think = now;
    if (in.native_required && in.wall_gap_ms > PauseRestartMs) {
        s.cue_at = -1;
        s.cue_on = false;
    }
    if (s.cue_on && (s.cue_at < 0 || now - s.cue_at >= CueShowMs)) s.cue_on = false;
    // Hurt / morale (beasts), from live K2 HP only (resume by priority: no step state survives a re-grant).
    const bool hurt_machine = p.machine && hf <= .30f;
    if (d.flee_hp > 0.f && hf < d.flee_hp && !s.fleeing) {
        if (p.brain == B_SWARM) {
            if (in.hp < s.last_hp || s.last_hp == 0) s.fleeing = true;
        } else
            s.fleeing = true;
    }
    s.last_hp = in.hp;
    if (d.disengage_hp > 0.f && !s.disengaged && hf <= d.disengage_hp && !committed(s.atk)) {
        s.disengaged = true;
        s.disengage_until = now + DisengageMs;
    }
    // REGEN (design 7.2): a wounded member rotates to a rear hook while K2 regenerates it (the heal stays K2's).
    if ((p.overlays & O_REGEN) && s.regen_until < 0 && hf < RegenRestHp && now >= s.regen_next_ok &&
        !committed(s.atk)) {
        s.regen_until = now + RegenRestMaxMs;
        ++s.regen_rests;
    }
    if (s.regen_until >= 0 && (hf >= RegenRejoinHp || now >= s.regen_until)) {
        s.regen_until = -1;
        s.regen_next_ok = now + RegenCooldownMs;
    }
    const bool resting = s.regen_until >= 0;
    // PACK morale (design 7.1): a packmate died -> backstep and re-hook for 1.5 s; the leader died or half the pack is
    // down -> scatter to 8 m for 3-5 s, then regroup. Driven by coordinator counters (keyed by K2 id + epoch, cleared
    // on release_all), never by stored step state.
    if (p.brain == B_PACK && in.pack_deaths > s.deaths_seen) {
        s.deaths_seen = in.pack_deaths;
        if (!committed(s.atk)) {
            if (in.leader_dead || in.half_down) {
                if (BeastsRunAway) {
                    s.scatter_until = now + ScatterMinMs + int(in.r1 * float(ScatterMaxMs - ScatterMinMs));
                    o.scatter = true;
                    ++s.scatters;
                }
            } else {
                s.regroup_until = now + RegroupMs;
                s.retreat_left = BeastsRunAway ? RegroupBackM : 0.f;
                o.regroup = true;
                o.rehook = true;
                ++s.regroups;
            }
            o.release_ticket = true;
        }
    }
    // K2 holds (stun, knockdown, helpless) cancel the attack machine into STAGGER (K2 decided them; no JA effect).
    if (in.held) {
        if (s.held_since < 0) s.held_since = now;
        if (s.atk != A_STAGGER) {
            if (committed(s.atk) && !s.emitted && s.kind != K_HOWL) ++s.whiffs;
            set_atk(s, o, A_STAGGER, now);
            ++s.staggers;
        }
        s.stagger_until = now;
        s.cue_at = -1;
        s.cue_on = false;
        o.release_ticket = true;
        set_loco(s, o, L_HOLD, now);
        o.face = in.yaw;
        return o;
    }
    s.held_since = -1;
    // SHIELD overlay (design 6.4; Level Up! P.425/p.443): only with a readable K2 shield state. Unknown = plain base
    // brain.
    if ((p.overlays & O_SHIELD) && p.shield != SH_UNKNOWN) {
        if (p.shield == SH_UP) {
            if (s.shield_phase != SP_PRESS && s.shield_phase != SP_OVERLOAD) {
                s.shield_phase = SP_PRESS;
                o.shield_changed = SP_PRESS;
            }
        } else if (s.shield_seen == SH_UP && p.shield == SH_DOWN &&
                   !committed(s.atk)) { // the K2 shield just dropped: overload, then vent
            s.shield_phase = SP_OVERLOAD;
            s.shield_until = now + int(p.overload_ms);
            o.shield_changed = SP_OVERLOAD;
            ++s.overloads;
            set_atk(s, o, A_STAGGER, now);
            s.stagger_until = s.shield_until;
            o.release_ticket = true;
        } else if (s.shield_seen == SH_UP && p.shield == SH_DOWN) {
            s.shield_phase = SP_OVERLOAD;
            s.shield_until = -1;
        } // after this strike
        if (s.shield_phase == SP_OVERLOAD && s.shield_until < 0 && !committed(s.atk)) {
            s.shield_until = now + int(p.overload_ms);
            o.shield_changed = SP_OVERLOAD;
            ++s.overloads;
            set_atk(s, o, A_STAGGER, now);
            s.stagger_until = s.shield_until;
            o.release_ticket = true;
        }
        if (s.shield_phase == SP_OVERLOAD && s.shield_until >= 0 && now >= s.shield_until) {
            s.shield_phase = SP_VENT;
            s.shield_until = now + int(p.vent_ms);
            o.shield_changed = SP_VENT;
            if (s.atk == A_STAGGER) set_atk(s, o, A_READY, now);
        }
        if (s.shield_phase == SP_VENT && now >= s.shield_until) {
            s.shield_phase = SP_NONE;
            o.shield_changed = SP_NONE;
        }
        s.shield_seen = p.shield;
    } else {
        if (s.shield_phase != SP_NONE) {
            s.shield_phase = SP_NONE;
            o.shield_changed = SP_NONE;
        }
        s.shield_seen = p.shield;
    }
    const bool pressing = s.shield_phase == SP_PRESS, venting = s.shield_phase == SP_VENT;
    o.first = pressing || (p.overlays & O_LEADER) != 0;
    // The explicit native owner can veto contact, never supply damage. Missing/faulted animation cancels into a visible
    // recovery.
    if (in.native_required && committed(s.atk) && s.kind != K_HOWL && s.kind != K_FEINT &&
        (in.native_gate == kja_bmotion::Refused ||
         ((s.atk == A_TELL || s.atk == A_LOCK) && now - s.atk_since > s.tell_ms + 2000) ||
         (s.atk == A_ACTIVE && now - s.atk_since > 2000))) {
        if (!s.emitted) {
            o.whiff = true;
            ++s.whiffs;
        }
        s.recover_ms = int(p.recover_whiff_ms);
        set_atk(s, o, A_RECOVER, now);
    }
    // attack machine ----
    const unsigned kit = p.kit;
    switch (s.atk) {
        case A_STAGGER:
            if (now >= s.stagger_until) set_atk(s, o, A_READY, now);
            o.face = in.yaw;
            break;
        case A_TELL:
        case A_LOCK: {
            const int el = now - s.atk_since;
            const int lock_at = int(float(s.tell_ms) * float(p.lock_pct) * .01f);
            if (s.kind == K_HOWL) {
                o.face = in.has_target ? bearing : in.yaw; // a howl/taunt has no contact: it ends into COOLDOWN
                if (el >= s.tell_ms) {
                    set_atk(s, o, A_COOLDOWN, now);
                    if (s.next_strike_ok < now + 300) s.next_strike_ok = now + 300;
                }
                break;
            }
            if (s.atk == A_TELL && el >= lock_at) {
                s.lock_face = in.yaw;
                set_atk(s, o, A_LOCK, s.atk_since);
                s.atk_since = now - el;
            }
            if (s.atk == A_LOCK) o.face = s.lock_face; // committed: no tracking after the lock point
            if (el >= s.tell_ms && (!in.native_required || s.kind == K_FEINT || in.native_gate == kja_bmotion::Window ||
                                    in.native_gate == kja_bmotion::Passed)) {
                if (s.atk == A_TELL) s.lock_face = in.yaw;
                set_atk(s, o, A_ACTIVE, now);
                s.emitted = false;
                // A native hit already observed in this think can contact now; deferring one more think would lose the
                // entire short window at low frame rates. Still at most one roll per sequence.
                if (in.native_required && in.native_gate == kja_bmotion::Window && s.kind != K_FEINT && in.has_target) {
                    const bool ring = s.kind == K_RING;
                    const float arc = ring ? 360.f : p.arc_deg;
                    if (dist <= (ring ? ring_reach : reach) &&
                        (arc >= 359.f || std::fabs(wrap180(bearing - s.lock_face)) <= arc * .5f)) {
                        o.emit = true;
                        s.emitted = true;
                        ++s.contacts;
                    }
                }
                if (gap_kind(s.kind)) {
                    s.gap_left = gap_distance(s.kind, d);
                    s.gap_wall = false;
                }
            }
            break;
        }
        case A_ACTIVE: {
            o.face = s.lock_face;
            const float rel = std::fabs(wrap180(bearing - s.lock_face));
            const bool ring = s.kind == K_RING;
            const float arc = ring ? 360.f : p.arc_deg;
            const float rr = ring ? ring_reach : reach;
            const bool in_arc = arc >= 359.f || rel <= arc * .5f;
            // Contact test on the first frame of overlap: exactly one attack event per strike sequence. A feint never
            // contacts.
            if (s.kind != K_FEINT && !s.emitted && in.has_target && dist <= rr && in_arc &&
                (!in.native_required || in.native_gate == kja_bmotion::Window)) {
                o.emit = true;
                s.emitted = true;
                ++s.contacts;
            }
            const int el = now - s.atk_since;
            bool done =
                in.native_required && s.kind != K_FEINT ? in.native_gate == kja_bmotion::Passed : el >= s.active_ms;
            if (gap_kind(s.kind)) { // locked straight dash along lock_face; it never tracks the target
                if (in.blocked && s.gap_left > 0.f) {
                    s.gap_wall = true;
                    s.gap_left = 0.f;
                }
                const float spd = p.run_mps * GapSpeedScale;
                if (in.floor_m > 0.f && s.gap_left > 0.f && !s.emitted && dist - spd * float(dt) * .001f < in.floor_m)
                    s.gap_left = 0.f; // Stop at the floor
                if (s.gap_left > 0.f && !s.emitted) {
                    const float a = s.lock_face * PI / 180.f;
                    o.move = true;
                    o.mx = std::cos(a);
                    o.my = std::sin(a);
                    o.speed = spd;
                    s.gap_left -= spd * float(dt) * .001f;
                }
                const int travel_cap =
                    int(gap_distance(s.kind, d) / (spd > .1f ? spd : .1f) * 1000.f) + s.active_ms + 250;
                done = in.native_required && s.kind != K_FEINT
                           ? in.native_gate == kja_bmotion::Passed
                           : (s.emitted ? el >= s.active_ms : (s.gap_left <= 0.f || el >= travel_cap));
            }
            if (done) {
                if (s.kind == K_FEINT) {
                    o.feint = true;
                    s.recover_ms = FeintRecoverMs;
                } else {
                    if (!s.emitted) {
                        o.whiff = true;
                        ++s.whiffs;
                    }
                    s.recover_ms = int(s.emitted ? p.recover_hit_ms : p.recover_whiff_ms);
                    if (s.kind == K_CHARGE && !s.emitted && s.recover_ms < ChargeOvershootRecoverMs)
                        s.recover_ms = ChargeOvershootRecoverMs;
                    if (gap_kind(s.kind) && s.gap_wall) {
                        s.recover_ms += s.kind == K_CHARGE ? ChargeWallStaggerMs : GapWallExtraMs;
                    }
                    if (phase >= 3) {
                        s.recover_ms = int(float(s.recover_ms) * BossP3Recover);
                        if (s.recover_ms < RecoverFloorMs) s.recover_ms = RecoverFloorMs;
                    }
                }
                set_atk(s, o, A_RECOVER, now);
            }
            break;
        }
        case A_RECOVER:
            o.face = s.lock_face; // no turning during the punish window
            if (now - s.atk_since >= s.recover_ms) {
                o.release_ticket = true;
                s.ticket_since = -1;
                if (s.kind == K_FEINT)
                    s.retreat_left = FeintBackM;
                else if (d.retreat_after_m > 0.f)
                    s.retreat_left = d.retreat_after_m;
                else if (p.machine && !pressing && p.backstep_m > 0.f)
                    s.backstep_left = p.backstep_m;
                set_atk(s, o, A_COOLDOWN, now);
            }
            break;
        case A_COOLDOWN:
            if (now >= s.next_strike_ok) set_atk(s, o, A_READY, now);
            break;
        default: break;
    }
    if (committed(s.atk) || s.atk == A_RECOVER || s.atk == A_STAGGER) {
        if (!(s.atk == A_ACTIVE && o.move)) set_loco(s, o, L_HOLD, now);
        if (s.atk != A_STAGGER && s.kind != K_HOWL) o.want_ticket = true; // keep holding it through the strike
        o.weight = committed(s.atk) ? kind_weight(s.kind) : 0;
        return o;
    }
    // READY / COOLDOWN: locomotion and strike selection ----
    if (!in.has_target) {
        set_loco(s, o, L_HOLD, now);
        s.cue_at = -1;
        return o;
    }
    if (dist > reach)
        s.out_of_reach_since = s.out_of_reach_since < 0 ? now : s.out_of_reach_since;
    else
        s.out_of_reach_since = -1;
    // Kiting = out of reach for 2.5 s while the gap no longer shrinks (> 0.5 m per 1 s sample means the brain is still
    // closing).
    if (s.samp_t < 0 || now - s.samp_t >= 1000) {
        s.closing = s.samp_t >= 0 && (s.samp_d - dist) > .5f;
        s.samp_d = dist;
        s.samp_t = now;
    }
    // STALKER break-off (design 7.1): faced for > BreakoffFacedMs during the approach -> back to circling for 1.5 s.
    if (d.breakoff) {
        if (in.in_view && dist > reach) {
            if (s.faced_since < 0) s.faced_since = now;
        } else
            s.faced_since = -1;
        if (in.ticket && s.faced_since >= 0 && now - s.faced_since >= BreakoffFacedMs && now >= s.breakoff_until) {
            s.breakoff_until = now + BreakoffMs;
            o.breakoff = true;
            o.release_ticket = true;
            ++s.breakoffs;
            s.cue_at = -1;
        }
    }
    const bool breaking = d.breakoff && now < s.breakoff_until;
    const bool venom_wait =
        BeastsRunAway && (p.overlays & O_VENOM) && in.target_poisoned && in.in_view; // design 7.2: let K2's poison run
    if (venom_wait && s.loco != L_CIRCLE && s.loco != L_RETREAT) ++s.venom_waits;
    const bool morale_hold = now < s.regroup_until || now < s.scatter_until;
    // Leader howl (design 7.2 LEADER): once per grant at first sight, ctaunt 800 ms; the pack converges (coordinator).
    if ((p.overlays & O_LEADER) && !s.howl_done && in.visible && dist <= HowlRangeM && s.atk == A_READY) {
        s.howl_done = true;
        s.kind = K_HOWL;
        s.tell_ms = HowlMs;
        s.emitted = true;
        ++s.howls;
        o.howl = true;
        set_atk(s, o, A_TELL, now);
        set_loco(s, o, L_HOLD, now);
        return o;
    }
    // BOSS transition (design 7.2): 2.5 s window (ctaunt, then a K2-rolled 360-degree push-away swipe at its end); A
    // burst across two thresholds runs ONE window and lands in the lower phase.
    if ((p.overlays & O_BOSS) && phase > s.boss_phase && s.atk == A_READY) {
        const int t = now + BossWindowMs;
        if (contact_free(in, t)) {
            s.boss_phase = phase;
            ++s.boss_windows;
            o.boss_window_ms = BossWindowMs;
            s.kind = K_RING;
            s.tell_ms = BossWindowMs;
            s.active_ms = int(p.active_ms < 50 ? 50 : p.active_ms);
            ++s.seq;
            s.emitted = false;
            ++s.tells;
            ++s.attempts;
            s.next_strike_ok = t + int(p.strike_gap_ms);
            o.planned_contact = t;
            set_atk(s, o, A_TELL, now);
            set_loco(s, o, L_HOLD, now);
            o.weight = kind_weight(K_RING);
            return o;
        }
    }
    const bool may_attack =
        d.attacks && !s.fleeing && !venting && !(s.disengaged && now < s.disengage_until) && !in.target_down &&
        in.visible && !breaking && !venom_wait && !morale_hold && !resting && in.melee_ok &&
        (!in.native_required || in.native_gate != kja_bmotion::Refused); // + melee_ok (no legal strike clip = no tell)
    // Strike selection (READY only).
    if (s.atk == A_READY && may_attack && now >= s.next_strike_ok) {
        const float err = std::fabs(wrap180(bearing - in.yaw));
        const bool kited = s.out_of_reach_since >= 0 && now - s.out_of_reach_since >= OutOfReachMs && !s.closing;
        int kind = -1;
        const float gap_reach = d.gap_m + reach;
        const bool gap_window = d.gap_m > 0.f && dist > reach && dist <= gap_reach &&
                                (d.gap_trigger_m <= 0.f || dist <= d.gap_trigger_m) && dist >= d.gap_min_m &&
                                now >= s.gap_ready_at;
        if (p.brain == B_BRUTE && p.machine) { // droid BRUTE: ground slam ring; anti-kite step-in only
            if (dist <= ring_reach)
                kind = K_RING;
            else if (gap_window && kited)
                kind = K_GAP;
        } else if (p.brain == B_RAMMER && p.guard) { // guard wall: chop inside reach, shield-bash lunge in the 2 m band
            if (dist <= reach * .75f)
                kind = K_LIGHT;
            else if (dist <= reach + GuardBashM)
                kind = K_BASH;
        } else if (dist <= reach) {
            kind = d.kind;
            // BOSS P2+ "one new attack": a beast brute boss alternates its swipe with a ground stomp ring.
            if (phase >= 2 && p.brain == B_BRUTE && !p.machine && (s.strikes & 1)) kind = K_RING;
        } else if (gap_window && (d.gap_native || kited)) {
            if (p.brain == B_BRUTE)
                kind = in.visible ? K_CHARGE : -1; // charge only with LOS, 5-12 m, 8 s cooldown
            else
                kind = K_GAP;
        }
        // PACK flankers lunge only while the pinner's tell is visible, or under the off-screen rule.
        if (kind >= 0 && in.role == ROLE_FLANKER && in.in_view && !in.pinner_telling) kind = -1;
        // Off-screen rule (design 4.3): outside the player's camera cone only light strikes (and beast lunges), after a
        // >= 600 ms audio cue, with +300 ms on the tell, at most one per 3 s per target.
        bool offscreen = false;
        if (kind >= 0 && !in.in_view) {
            const bool eligible = kind == K_LIGHT || ((kind == K_GAP || kind == K_FEINT) && !p.machine);
            if (!eligible || !in.offscreen_ok || !in.ticket)
                kind = -1;
            else if (s.cue_at < 0 || now - s.cue_at > CueStaleMs) {
                s.cue_at = now;
                s.cue_on = true;
                o.cue = true;
                ++s.cues;
                kind = -1;
            } else if (now - s.cue_at < OffscreenCueMs || (in.native_required && !in.native_cue_ready))
                kind = -1;
            else
                offscreen = true;
        } else if (in.in_view && kind >= 0)
            s.cue_at = -1;
        if (kind == K_GAP && feints_allowed(kit, p.brain) && !s.feint_last && in.r1 < FeintChance) kind = K_FEINT;
        if (kind >= 0) {
            o.want_ticket = true;
            if (in.ticket && err <= StrikeFaceDeg) {
                const int w = kind_weight(kind);
                if (in.committed_others + w > int(in.commit_cap)) {
                    ++s.cap_denied;
                } else {
                    unsigned base = base_tell(kind, p);
                    if (phase >= 2) base = unsigned(float(base) * BossP2Tell + .5f);
                    const unsigned tell =
                        effective_tell(base, kind, kit, hurt_machine) + (offscreen ? unsigned(OffscreenBonusMs) : 0u);
                    const int t = now + int(tell);
                    if (kind == K_FEINT || contact_free(in, t)) {
                        s.kind = kind;
                        s.tell_ms = int(tell);
                        s.active_ms = int(p.active_ms < 50 ? 50 : p.active_ms);
                        ++s.seq;
                        s.emitted = false;
                        ++s.tells;
                        if (kind == K_FEINT) {
                            ++s.feints;
                            s.next_strike_ok = t + FeintGapMs;
                        } else {
                            ++s.attempts;
                            ++s.strikes;
                            s.next_strike_ok = now + int(p.strike_gap_ms);
                            o.planned_contact = t;
                        } // gap: tell start to tell start
                        if (kind == K_CHARGE) {
                            s.gap_ready_at = now + d.gap_cooldown_ms;
                            ++s.charges;
                        }
                        s.feint_last = kind == K_FEINT;
                        if (offscreen) {
                            o.offscreen_commit = true;
                            ++s.offscreen_commits;
                        }
                        s.cue_at = -1;
                        s.cue_on = false;
                        set_atk(s, o, A_TELL, now);
                        set_loco(s, o, L_HOLD, now);
                        o.weight = w;
                        return o;
                    }
                    ++s.denied;
                }
            }
        }
    }
    // While an off-screen cue plays, the attacker holds and faces the target (the K2 clip carries the sound).
    if (s.cue_at >= 0 && !in.in_view &&
        (now - s.cue_at < OffscreenCueMs || (in.native_required && !in.native_cue_ready)) && d.attacks) {
        set_loco(s, o, L_HOLD, now);
        o.face = bearing;
        o.want_ticket = in.ticket;
        return o;
    }
    // Locomotion.
    auto go = [&](float x, float y, float spd, int loco) {
        const float n = std::sqrt(x * x + y * y);
        if (n < 1e-3f) {
            set_loco(s, o, L_HOLD, now);
            return;
        }
        const float want = bearing_deg(x, y);
        o.face = want;
        set_loco(s, o, loco, now);
        if (p.machine && std::fabs(wrap180(want - in.yaw)) > TurnFirstDeg)
            return; // turn first, then walk (no moonwalk)
        o.move = true;
        o.mx = x / n;
        o.my = y / n;
        o.speed = spd;
    };
    // A point at radius r on my hook bearing, routed around the target (never walk through it): when my bearing from
    // the target is more than 90 deg off the hook, aim 90 deg around first.
    auto hook_point = [&](float r, float& x, float& y) {
        const float my_b = bearing_deg(-in.tx, -in.ty), hook_b = bearing_deg(in.hdx, in.hdy);
        const float off = wrap180(hook_b - my_b);
        float aim_b = hook_b;
        if (std::fabs(off) > 90.f) aim_b = my_b + (off > 0.f ? 90.f : -90.f);
        const float a = aim_b * PI / 180.f;
        x = in.tx + std::cos(a) * r;
        y = in.ty + std::sin(a) * r;
        return std::fabs(off);
    };
    if (d.stationary) {
        set_loco(s, o, L_HOLD, now);
        o.face = bearing;
        return o;
    } // device turret: never translates
    if (s.fleeing) {
        go(-in.tx, -in.ty, p.run_mps, L_FLEE);
        return o;
    }
    if (s.backstep_left > 0.f) { // at most backstep_m, facing kept (cdodgeg); a wall ends it
        if (in.blocked)
            s.backstep_left = 0.f;
        else {
            const float n = dist > 1e-3f ? dist : 1.f;
            o.move = true;
            o.backward = true;
            o.mx = -in.tx / n;
            o.my = -in.ty / n;
            o.speed = p.walk_mps;
            o.face = bearing;
            s.backstep_left -= p.walk_mps * float(dt) * .001f;
            set_loco(s, o, L_BACKSTEP, now);
            return o;
        }
    }
    if (s.retreat_left > 0.f) {
        if (in.blocked)
            s.retreat_left = 0.f;
        else {
            s.retreat_left -= p.run_mps * float(dt) * .001f;
            go(-in.tx, -in.ty, p.run_mps, L_RETREAT);
            return o;
        }
    }
    if (venting || (s.disengaged && now < s.disengage_until) || now < s.scatter_until || venom_wait) {
        const float want_r = venting                 ? p.vent_range_m
                             : now < s.scatter_until ? ScatterR
                             : venom_wait            ? VenomMinR
                                                     : std::max(6.f, d.wait_r);
        if (dist < want_r - .25f) {
            go(-in.tx, -in.ty, venting ? p.walk_mps : p.run_mps, L_RETREAT);
            return o;
        }
        if (venom_wait && dist <= VenomMaxR && d.circle) { // circle at 4-6 m while K2's poison runs
            const float n = dist > 1e-3f ? dist : 1.f;
            o.move = true;
            o.mx = -in.ty / n * float(s.circle_sign);
            o.my = in.tx / n * float(s.circle_sign);
            o.speed = p.walk_mps;
            o.face = bearing;
            set_loco(s, o, L_CIRCLE, now);
            return o;
        }
        set_loco(s, o, L_HOLD, now);
        o.face = bearing;
        return o;
    }
    if (p.brain == B_STANDOFF) { // Hold a non-adjacent hook at 4-6 m, face the target, never move inward under smin
        const float smin = in.standoff_min_m > 0.f ? in.standoff_min_m : kja_dm01::DefaultStandoffMinM;
        const float want_r = std::max(in.standoff_r_m > 0.f ? in.standoff_r_m : d.wait_r, smin);
        auto keep_out = [&]() {
            if (o.move && o.speed > 0.f && dist < smin + .5f)
                kja_dm01::inward_clamp(o.mx, o.my, in.tx, in.ty, o.speed * float(dt > 0 ? dt : 50) * .001f, smin);
        };
        if (dist <
            smin -
                .25f) { // pressed: back off at the walk rate facing the target (a 180 deg turn first would let it close 2+ m)
            const float n = dist > 1e-3f ? dist : 1.f;
            o.move = true;
            o.backward = true;
            o.mx = -in.tx / n;
            o.my = -in.ty / n;
            o.speed = p.walk_mps;
            o.face = bearing;
            set_loco(s, o, L_BACKSTEP, now);
            return o;
        } // K2 body: the backstep clip chain (cdodgeg, walkback, cwalk)
        if (in.have_hook) {
            float hx = 0, hy = 0;
            hook_point(want_r, hx, hy);
            const float hd = std::sqrt(hx * hx + hy * hy);
            if (hd > .5f) {
                go(hx, hy, p.walk_mps, L_HOOK);
                keep_out();
                if (!o.move) o.face = bearing;
                return o;
            }
        }
        if (dist > want_r + .5f)
            go(in.tx, in.ty, p.walk_mps, L_APPROACH);
        else {
            set_loco(s, o, L_HOLD, now);
            o.face = bearing;
        }
        keep_out();
        return o;
    }
    if (!d.attacks) {              // NONCOMBATANT / mine
        if (p.overlays & O_MINE) { // drift at <= 1 m/s only within 6 m; beep cadence 1200 -> 600 -> 300 ms (cue pulses)
            if (dist > MineActivateM) {
                set_loco(s, o, L_HOLD, now);
                s.cue_at = -1;
                return o;
            }
            const int every = dist >= 4.f ? 1200 : dist >= 2.f ? 600 : 300;
            if (s.cue_at < 0 || now - s.cue_at >= every) {
                s.cue_at = now;
                s.cue_on = true;
                o.cue = true;
                ++s.cues;
            }
            if (dist > std::max(1.f, in.floor_m + .1f))
                go(in.tx, in.ty, std::min(1.f, p.walk_mps), L_APPROACH);
            else
                set_loco(s, o, L_HOLD, now);
            return o;
        } // Floor + 0.1
        if (dist < d.wait_r)
            go(-in.tx, -in.ty, p.run_mps, L_FLEE);
        else
            set_loco(s, o, L_HOLD, now);
        return o;
    }
    if (morale_hold && now < s.regroup_until) {
        set_loco(s, o, L_HOLD, now);
        o.face = bearing;
        o.hook_pref = HP_SIDE;
        return o;
    }
    // Hook preferences for the glue's ring assignment (design 4.4 / 7.1 / 7.2).
    o.hook_pref = resting                   ? HP_REAR
                  : (p.overlays & O_DEVICE) ? HP_FRONT
                  : in.role == ROLE_PINNER  ? HP_FRONT
                  : in.role == ROLE_FLANKER ? HP_SIDE
                  : p.guard                 ? HP_GUARD
                  : p.brain == B_STALKER    ? HP_REAR
                                            : HP_NONE;
    const bool holder = in.ticket && !breaking && !resting;
    if (holder || (dist <= SixthSenseM && !resting)) {
        if (dist > std::max(reach * .85f, in.floor_m)) { // Never approach inside the floor (tests: reach*0.85 >= floor)
            const float spd = (!p.machine && dist > d.approach_run_m) ? p.run_mps : p.walk_mps;
            float x = in.tx, y = in.ty;
            if (in.have_hook && dist > SixthSenseM) { // pincer: approach along my hook bearing, around the target first
                float hx = 0, hy = 0;
                const float off = hook_point(reach * .8f, hx, hy);
                if (off > HookRouteDeg) {
                    hook_point(std::max(d.wait_r, reach + .6f), hx, hy);
                }
                x = hx;
                y = hy;
            } else if (!p.machine && dist > 2.f) {
                const float a = float(s.circle_sign) * .35f;
                const float c = std::cos(a), sn = std::sin(a);
                const float nx = x * c - y * sn, ny = x * sn + y * c;
                x = nx;
                y = ny;
            }
            go(x, y, spd, L_APPROACH);
        } else {
            set_loco(s, o, L_HOLD, now);
            o.face = bearing;
        }
        o.want_ticket = !resting;
        return o;
    }
    // A pressing (shielded) droid waits closer; a resting (REGEN) member waits further back; after a howl the pack
    // converges from any distance.
    o.want_ticket = !resting && !breaking && (dist <= std::max(8.f, d.wait_r + 3.f) || in.howl_heard);
    const float wait_r = resting ? d.wait_r + 1.5f : pressing ? d.wait_r * .75f : d.wait_r;
    // STALKER (design 7.1): circles in looping arcs outside the view cone; steer toward the target's rear while faced.
    if (p.brain == B_STALKER && dist < wait_r + 2.f) {
        if (in.in_view)
            s.circle_sign = in.view_rel_deg > 0.f ? -1 : 1;
        else if (now >= s.circle_flip_at) {
            s.circle_sign = -s.circle_sign;
            s.circle_flip_at = now + CircleFlipMinMs + int(in.r1 * float(CircleFlipMaxMs - CircleFlipMinMs));
        }
        const float n = dist > 1e-3f ? dist : 1.f;
        const float tx = -in.ty / n * float(s.circle_sign), ty = in.tx / n * float(s.circle_sign);
        const float radial = (dist - wait_r) * .5f;
        o.move = true;
        o.mx = tx + in.tx / n * radial;
        o.my = ty + in.ty / n * radial;
        const float m = std::sqrt(o.mx * o.mx + o.my * o.my);
        o.mx /= m;
        o.my /= m;
        o.speed = breaking ? p.run_mps : p.walk_mps;
        o.face = bearing;
        set_loco(s, o, L_CIRCLE, now);
        return o;
    }
    if (in.have_hook) {
        float hx = 0, hy = 0;
        hook_point(wait_r, hx, hy);
        const float hd = std::sqrt(hx * hx + hy * hy);
        if (hd > .5f) {
            go(hx, hy, (!p.machine && hd > d.approach_run_m) ? p.run_mps : p.walk_mps, L_HOOK);
            if (!o.move) o.face = bearing;
            return o;
        }
    }
    if (d.circle && dist < wait_r + 2.f) {
        if (now >= s.circle_flip_at) {
            s.circle_sign = -s.circle_sign;
            s.circle_flip_at = now + CircleFlipMinMs + int(in.r1 * float(CircleFlipMaxMs - CircleFlipMinMs));
        }
        const float n = dist > 1e-3f ? dist : 1.f;
        const float tx = -in.ty / n * float(s.circle_sign), ty = in.tx / n * float(s.circle_sign);
        const float radial = (dist - wait_r) * .5f;
        o.move = true;
        o.mx = tx + in.tx / n * radial;
        o.my = ty + in.ty / n * radial;
        const float m = std::sqrt(o.mx * o.mx + o.my * o.my);
        o.mx /= m;
        o.my /= m;
        o.speed = p.walk_mps;
        o.face = bearing;
        set_loco(s, o, L_CIRCLE, now);
        return o;
    }
    if (dist > wait_r + .5f)
        go(in.tx, in.ty, (!p.machine && dist > d.approach_run_m) ? p.run_mps : p.walk_mps, L_APPROACH);
    else {
        set_loco(s, o, L_HOLD, now);
        o.face = bearing;
    }
    return o;
}

// coordinator: one per target (design 4.4; JA side, 4 Hz) ---------------------------------------------------------
constexpr int Slots = int(KJA_NPC_SLOTS), Hooks = 8, MaxTargets = 4, CoordTickMs = 250;
struct Coord {
    struct Entry {
        bool active = false;
        uint32_t id = 0, epoch = 0;
        bool want = false, holder = false;
        int wait_since = -1, hold_since = -1;
        bool in_view = false;
        int weight = 0;
        bool first = false;
        int hook = -1, hook_since = -100000;
        int planned = -1;
        bool pincer = false;
        int committed = 0;
        bool pack = false, leader = false, boss = false;
        int role = ROLE_NONE;
        int pref = HP_NONE;
        float pref_deg = 0.f;
        int last_hp = 1;
    };
    Entry e[Slots];
    int last_contact_at[Slots]{};
    uint32_t key = 0; // target key (JA entity number + 1); 0 = free
    int last_offscreen = -100000, boss_window_until = -1, howl_until = -1, last_tick = -100000;
    uint32_t pack_deaths = 0;
    bool leader_dead = false;
    int pack_peak = 0;
    float view_yaw = 0.f;
    bool have_view = false;
    uint32_t granted = 0, expired = 0, stagger_denied = 0, boss_denied = 0, offscreen_commits = 0, deaths = 0;
    Coord() {
        for (int i = 0; i < Slots; ++i) last_contact_at[i] = -100000;
    }
};
inline int coord_pack_count(const Coord& c) {
    int n = 0;
    for (const auto& x : c.e)
        if (x.active && x.pack) ++n;
    return n;
}
inline void coord_join(Coord& c, int slot, uint32_t id, uint32_t epoch) {
    auto& x = c.e[slot];
    if (x.active && x.id == id && x.epoch == epoch) return;
    x = Coord::Entry{};
    x.active = true;
    x.id = id;
    x.epoch = epoch;
    c.last_contact_at[slot] = -100000;
}
// died: the K2 release reason was death (or the last K2 HP mirror was <= 0). Pack members dying drive the morale
// events.
inline void coord_leave(Coord& c, int slot, bool died = false) {
    const Coord::Entry x = c.e[slot];
    if (x.active && died) {
        ++c.deaths;
        if (x.pack) {
            ++c.pack_deaths;
            if (x.leader) c.leader_dead = true;
        }
    }
    c.e[slot] = Coord::Entry{};
    c.last_contact_at[slot] = -100000;
}
inline void coord_note_pack(Coord& c) {
    const int n = coord_pack_count(c);
    if (n > c.pack_peak) c.pack_peak = n;
}
inline bool coord_half_down(const Coord& c) {
    return c.pack_peak >= 2 && int(c.pack_deaths) * 2 >= c.pack_peak;
}
inline int coord_holders(const Coord& c) {
    int n = 0;
    for (const auto& x : c.e)
        if (x.active && x.holder) ++n;
    return n;
}
// While a BOSS window is open only the boss is granted.
constexpr int FirstTicketBonusMs = 1000;
inline void coord_tick(Coord& c, int now, unsigned cap, int hold_max_ms = TicketHoldMaxMs) {
    c.last_tick = now;
    const bool window = c.boss_window_until >= 0 && now < c.boss_window_until;
    if (window)
        for (auto& x : c.e)
            if (x.active && x.holder && !x.boss && x.committed == 0) {
                x.holder = false;
                x.hold_since = -1;
                ++c.boss_denied;
            }
    for (auto& x : c.e)
        if (x.active && x.holder && (!x.want || now - x.hold_since > hold_max_ms)) {
            if (x.want) {
                ++c.expired;
                x.wait_since = now;
            }
            x.holder = false;
            x.hold_since = -1;
        }
    for (auto& x : c.e)
        if (x.active && x.want && !x.holder && x.wait_since < 0) x.wait_since = now;
    for (auto& x : c.e)
        if (x.active && !x.want && !x.holder) x.wait_since = -1;
    while (coord_holders(c) < int(cap)) {
        int best = -1;
        int bw = 0;
        for (int i = 0; i < Slots; ++i) {
            const auto& x = c.e[i];
            if (!x.active || !x.want || x.holder) continue;
            if (window && !x.boss) {
                continue;
            }
            const int w = now - x.wait_since + (x.first ? FirstTicketBonusMs : 0);
            if (best < 0) {
                best = i;
                bw = w;
                continue;
            }
            const auto& b = c.e[best];
            if (w != bw) {
                if (w > bw) {
                    best = i;
                    bw = w;
                }
                continue;
            }
            if (x.in_view != b.in_view) {
                if (x.in_view) {
                    best = i;
                    bw = w;
                }
                continue;
            }
            if (x.weight > b.weight) {
                best = i;
                bw = w;
            }
        }
        if (best < 0) break;
        auto& w = c.e[best];
        w.holder = true;
        w.hold_since = now;
        w.wait_since = -1;
        ++c.granted;
    }
    if (window)
        for (const auto& x : c.e)
            if (x.active && x.want && !x.holder && !x.boss) ++c.boss_denied;
}
inline int coord_committed_others(const Coord& c, int slot) {
    int n = 0;
    for (int i = 0; i < Slots; ++i)
        if (i != slot && c.e[i].active) n += c.e[i].committed;
    return n;
}
inline bool coord_offscreen_ok(const Coord& c, int now) {
    return now - c.last_offscreen >= OffscreenGapMs;
}
// Contacts of other attackers on this target (planned and last), for In.other_contact.
inline int coord_others(const Coord& c, int slot, int* out, int max) {
    int n = 0;
    for (int i = 0; i < Slots && n < max; ++i) {
        if (i == slot || !c.e[i].active) continue;
        if (c.e[i].planned >= 0 && n < max) out[n++] = c.e[i].planned;
        if (c.last_contact_at[i] > -100000 && n < max) out[n++] = c.last_contact_at[i];
    }
    return n;
}
// May slot plan a contact at time t? Contacts from different attackers on one target stay >= stagger_ms apart.
inline bool coord_contact_ok(const Coord& c, int slot, int t, int stagger_ms) {
    for (int i = 0; i < Slots; ++i) {
        if (i == slot || !c.e[i].active) continue;
        if (c.e[i].planned >= 0 && std::abs(c.e[i].planned - t) < stagger_ms) return false;
        if (std::abs(c.last_contact_at[i] - t) < stagger_ms) return false;
    }
    return true;
}
inline void coord_plan(Coord& c, int slot, int t) {
    c.e[slot].planned = t;
}
inline void coord_contact(Coord& c, int slot, int now) {
    c.last_contact_at[slot] = now;
    c.e[slot].planned = -1;
}
inline float hook_angle(int h) {
    return float(h) * 45.f;
}
// PACK roles: the pack member whose hook is nearest the target's facing is the pinner; the others flank. Recomputed
// each tick.
inline void coord_roles(Coord& c) {
    int pin = -1;
    float best = 1e9f;
    for (int i = 0; i < Slots; ++i) {
        auto& x = c.e[i];
        if (!x.active || !x.pack) {
            x.role = ROLE_NONE;
            continue;
        }
        const float sc = x.hook >= 0 && c.have_view ? std::fabs(wrap180(hook_angle(x.hook) - c.view_yaw))
                         : x.holder                 ? 90.f
                                                    : 180.f;
        if (sc < best || (sc == best && x.leader)) {
            best = sc;
            pin = i;
        }
    }
    for (int i = 0; i < Slots; ++i) {
        auto& x = c.e[i];
        if (x.active && x.pack) x.role = i == pin ? ROLE_PINNER : ROLE_FLANKER;
    }
}
inline bool coord_pinner_telling(const Coord& c) {
    for (const auto& x : c.e)
        if (x.active && x.pack && x.role == ROLE_PINNER && x.committed > 0) return true;
    return false;
}
// Hook ring: 8 points fixed in world space around the target (not rotating with its facing). Returns hook index.
// Non-adjacent first (the first four take every other point), pincer brains prefer >= 120 deg from another pincer
// holder and the first pincer claims the free hook nearest the player's view cone (design 6.3 step 2), swaps at most
// every swap_ms (Talliss, Game AI Uncovered p.55-56). Preferences: front (pinner, device), rear (stalker, resting
// regen), side (flankers), guard (between the target and the nearest allied gunner).
inline int coord_hook(Coord& c, int slot, float bearing_from_target_deg, int now, int swap_ms = 1500,
                      bool force = false) {
    auto& me = c.e[slot];
    if (!me.active) return -1;
    if (!force && me.hook >= 0 && now - me.hook_since < swap_ms) return me.hook;
    bool used[Hooks]{};
    int nused = 0, first = -1;
    float pincer_at = -1000.f;
    for (int i = 0; i < Slots; ++i) {
        if (i == slot || !c.e[i].active || c.e[i].hook < 0) continue;
        used[c.e[i].hook] = true;
        ++nused;
        if (first < 0) first = c.e[i].hook;
        if (c.e[i].pincer) pincer_at = hook_angle(c.e[i].hook);
    }
    int best = -1;
    float bs = 1e9f;
    for (int h = 0; h < Hooks; ++h) {
        if (used[h]) continue;
        float sc = std::fabs(wrap180(hook_angle(h) - bearing_from_target_deg));
        const bool adj = used[(h + 1) % Hooks] || used[(h + Hooks - 1) % Hooks];
        if (adj && nused < 4) sc += 400.f;
        if (nused > 0 && nused < 4 && ((h - first) & 1))
            sc += 300.f; // keep the first four on one parity: every other point stays free
        if (me.pincer && pincer_at > -999.f && std::fabs(wrap180(hook_angle(h) - pincer_at)) < 120.f) sc += 250.f;
        if (c.have_view) {
            const float fv = std::fabs(wrap180(hook_angle(h) - c.view_yaw));
            if (me.pincer && pincer_at < -999.f) sc += .3f * fv; // the first pincer: nearest the view cone
            if (me.pref == HP_FRONT)
                sc += 1.2f * fv;
            else if (me.pref == HP_REAR)
                sc += 1.2f * (180.f - fv);
            else if (me.pref == HP_SIDE)
                sc += 1.2f * std::fabs(fv - 90.f);
        }
        if (me.pref == HP_GUARD) sc += 1.2f * std::fabs(wrap180(hook_angle(h) - me.pref_deg));
        if (h == me.hook) sc -= 20.f; // hysteresis
        if (sc < bs) {
            bs = sc;
            best = h;
        }
    }
    if (best != me.hook) {
        me.hook = best;
        me.hook_since = now;
    }
    return me.hook;
}
// Per-target coordinator set (player + party companions). Key = JA entity number + 1.
struct CoordSet {
    Coord c[MaxTargets];
    int find(uint32_t key) const {
        for (int i = 0; i < MaxTargets; ++i)
            if (c[i].key == key && key) return i;
        return -1;
    }
    int get(uint32_t key) {
        int i = find(key);
        if (i >= 0) return i;
        for (int k = 0; k < MaxTargets; ++k)
            if (!c[k].key) {
                c[k] = Coord{};
                c[k].key = key;
                return k;
            }
        // all in use: recycle the coordinator with no active entries, else the oldest tick
        int victim = -1;
        for (int k = 0; k < MaxTargets; ++k) {
            bool any = false;
            for (const auto& x : c[k].e) any = any || x.active;
            if (!any) {
                victim = k;
                break;
            }
        }
        if (victim < 0) {
            victim = 0;
            for (int k = 1; k < MaxTargets; ++k)
                if (c[k].last_tick < c[victim].last_tick) victim = k;
        }
        c[victim] = Coord{};
        c[victim].key = key;
        return victim;
    }
    // A brain belongs to one coordinator: leave every other one.
    void leave_others(int slot, int keep) {
        for (int k = 0; k < MaxTargets; ++k)
            if (k != keep && c[k].e[slot].active) coord_leave(c[k], slot, false);
    }
    void leave_all(int slot, bool died) {
        for (int k = 0; k < MaxTargets; ++k)
            if (c[k].e[slot].active) coord_leave(c[k], slot, died);
    }
    void clear() {
        for (auto& x : c) x = Coord{};
    }
};

// K2 bridge: brain contact request with the stale-event guard -----------------------------------------------------
enum Req : int {
    R_OK = 0,
    R_NOT_TAGGED,
    R_GATES,
    R_SHAPE,
    R_GRANT,
    R_EPOCH,
    R_STALE,
    R_ITEM,
    R_HELD,
    R_TARGET,
    R_NOANIM
}; // + R_NOANIM
inline const char* req_name(int r) {
    static const char* n[] = {"rolled", "not_tagged", "gates", "shape",  "grant", "epoch",
                              "stale",  "item",       "held",  "target", "noanim"};
    return r >= 0 && r <= 10 ? n[r] : "?";
}
struct Guard {
    uint32_t epoch[KJA_NPC_SLOTS]{}, last[KJA_NPC_SLOTS]{}, active[KJA_NPC_SLOTS]{};
    uint32_t stale = 0, accepted = 0;
    void reset(unsigned i, uint32_t ep) {
        if (i < KJA_NPC_SLOTS) {
            epoch[i] = ep;
            last[i] = 0;
            active[i] = 0;
        }
    }
    // The JA status word names the strike currently in progress; an event older than it is stale.
    void observe(unsigned i, uint32_t ep, uint32_t seq) {
        if (i < KJA_NPC_SLOTS && epoch[i] == ep && seq > active[i]) active[i] = seq;
    }
};
inline bool contact(const kja_cb_event& e) {
    return e.reserved == ContactTag;
}
// The target is the player or a party member (snapshot Party flag, live generation, alive). The attacker must be an
// owned brain grant that is not itself a party member.
inline int request(const kja_cb_event& e, const kja_cb_k2& h, const kja_npc_grant* grants, uint64_t now, uint64_t freq,
                   Guard& guard, kja_cb::DamageRequest& out) {
    if (!contact(e)) return R_NOT_TAGGED;
    if (!kja_npc_core::common_gates(e, h, now, freq)) return R_GATES;
    if (e.attacker == h.player_id || e.attacker == e.target || e.hand != 0 || e.kind != KJA_CB_MELEE) return R_SHAPE;
    const kja_cb_entity* t = nullptr;
    if (e.target == h.player_id) {
        if (e.target_generation || h.player_hp <= 0) return R_TARGET;
    } else {
        t = kja_npc_core::snapshot_entity(h, e.target);
        if (!t || t->generation != e.target_generation || t->hp <= 0 || !(t->flags & 4u)) return R_TARGET;
    } // 4u = kja_companion::Party
    int slot = -1;
    for (unsigned i = 0; i < KJA_NPC_SLOTS; ++i)
        if (grants[i].object_id == e.attacker) {
            slot = int(i);
            break;
        }
    if (slot < 0) return R_GRANT;
    const kja_npc_grant& g = grants[slot];
    if (!valid(g) || g.state != KJA_NPC_OWNED || g.hp <= 0) return R_GRANT;
    if (ext_unpack(g.profile_id).noanim)
        return R_NOANIM; // A body with no legal strike clip never rolls a brain contact
    if (g.effects & (KJA_NPC_E_KNOCKDOWN | KJA_NPC_E_HELPLESS | KJA_NPC_E_FEARED)) return R_HELD;
    if (g.owner_epoch != e.loadout_revision) return R_EPOCH;
    auto* a = kja_npc_core::snapshot_entity(h, e.attacker);
    if (!a || a->generation != g.generation || (a->flags & 4u)) return R_GRANT;
    if (e.weapon_class != g.right.weapon_class || e.item_id != g.right.object_id) return R_ITEM;
    if (guard.epoch[slot] != g.owner_epoch) guard.reset(unsigned(slot), g.owner_epoch);
    const uint32_t seq = e.attack_token;
    if (!seq || seq <= guard.last[slot] || seq < guard.active[slot]) {
        ++guard.stale;
        return R_STALE;
    }
    guard.last[slot] = seq;
    ++guard.accepted;
    out = {e.attacker,        e.target,
           e.item_id,         0,
           e.critical_hint,   e.kind,
           e.location,        e.point,
           t ? t->flags : 0u, t ? t->weapon_class : uint32_t(KJA_W_NONE)};
    return R_OK;
}

// JA -> K2 brain state word (kja_npc_status.saber_move of a brain slot) ------------------------------------------
inline int32_t word_of(int atk, int loco, int kind, bool cue, uint32_t seq) {
    return int32_t((StatusMagic << 27) | (cue ? 1u << 26 : 0u) | ((uint32_t(kind) & 15u) << 22) |
                   ((uint32_t(loco) & 7u) << 19) | ((uint32_t(atk) & 7u) << 16) | (seq & 0xffffu));
}
inline int32_t status_word(const State& s) {
    return word_of(s.atk, s.loco, s.kind, s.cue_on, s.seq);
}
struct Word {
    bool ok = false, cue = false;
    int atk = A_READY, loco = L_HOLD, kind = K_LIGHT;
    uint32_t seq = 0;
};
inline Word decode(int32_t w) {
    Word r;
    const uint32_t u = uint32_t(w);
    if ((u >> 27) != StatusMagic) return r;
    r.ok = true;
    r.seq = u & 0xffffu;
    r.atk = int((u >> 16) & 7u);
    r.loco = int((u >> 19) & 7u);
    r.kind = int((u >> 22) & 15u);
    r.cue = ((u >> 26) & 1u) != 0;
    return r;
}
// Strike sequences travel as 16 bits in the status word; widen against the last full value.
inline uint32_t widen(uint32_t last_full, uint32_t seq16) {
    uint32_t v = (last_full & 0xffff0000u) | seq16;
    if (v + 0x8000u < last_full) v += 0x10000u;
    return v;
}

// K2 body clip choice (design 4.6); names are bridge INI data, fallbacks tried in order -----------------------------
struct Clips {
    char hold[33] = "cpause1", walk[33] = "cwalk", run[33] = "crun", tell[33] = "creadyr", tell_gap[33] = "creadyrtw",
         tell_heavy[33] = "ctaunt", tell_bash[33] = "ctaunt2", strike_a[33] = "g0a1", strike_b[33] = "g0a2",
         cast[33] = "castout1", backstep[33] = "cdodgeg", injured[33] = "cwalkinj", stagger[33] = "cspasm",
         stagger_b[33] = "cdamages", cue[33] = "ctaunt", aim[33] = "creadyr";
};
// Returns the wanted clip and its fallback for a decoded word. Strike = a one-shot clip keyed by the strike sequence.
// Cue = a one-shot cue clip (off-screen warning / growl / beep) keyed by the cue edge.
inline void clip_for(const Clips& c, const Word& w, float speed_mps, float run_mps, bool injured, const char*& want,
                     const char*& fallback, bool& strike) {
    strike = false;
    fallback = c.hold;
    if (!w.ok) {
        want = c.hold;
        return;
    }
    switch (w.atk) {
        case A_TELL:
        case A_LOCK:
            switch (w.kind) {
                case K_GAP:
                case K_FEINT:
                    want = c.tell_gap;
                    fallback = c.tell;
                    return;
                case K_HEAVY:
                case K_CHARGE:
                case K_RING:
                case K_HOWL:
                    want = c.tell_heavy;
                    fallback = c.tell;
                    return; // roar / slam wind-up
                case K_BASH:
                    want = c.tell_bash;
                    fallback = c.tell_heavy;
                    return; // guard shield bash
                case K_SPECIAL:
                    want = c.cast;
                    fallback = c.tell;
                    return;
                case K_AIM:
                    want = c.aim;
                    fallback = c.hold;
                    return;
                default:
                    want = c.tell;
                    fallback = c.hold;
                    return;
            }
        case A_ACTIVE:
        case A_RECOVER:
            if (w.kind == K_HOWL || w.kind == K_FEINT) {
                want = w.kind == K_FEINT ? c.tell_gap : c.hold;
                fallback = c.hold;
                return;
            }
            want = (w.seq & 1u) ? c.strike_a : c.strike_b;
            fallback = c.strike_a;
            strike = true;
            return;
        case A_STAGGER:
            want = c.stagger;
            fallback = c.stagger_b;
            return;
        default: break;
    }
    if (w.cue) {
        want = c.cue;
        fallback = c.tell;
        return;
    }
    switch (w.loco) {
        case L_BACKSTEP:
            want = c.backstep;
            fallback = c.walk;
            return;
        case L_APPROACH:
        case L_CIRCLE:
        case L_RETREAT:
        case L_FLEE:
        case L_HOOK:
            if (speed_mps < .05f) {
                want = c.hold;
                return;
            }
            if (injured) {
                want = c.injured;
                fallback = c.walk;
                return;
            }
            want = speed_mps > .6f * run_mps && run_mps > 0.f && speed_mps > 1.6f ? c.run : c.walk;
            fallback = c.walk;
            return;
        default: want = c.hold; return;
    }
}

// perf ring (design 13): qpc-bracketed think cost, median / p95 / max per window, no heap ---------------------------
struct Perf {
    static constexpr int N = 256;
    float us[N]{};
    int n = 0, head = 0;
    float worst = 0.f;
    uint32_t samples = 0;
    void add(float v) {
        us[head] = v;
        head = (head + 1) % N;
        if (n < N) ++n;
        if (v > worst) worst = v;
        ++samples;
    }
    // nth-order statistics over a copy (the ring itself stays in arrival order)
    void summary(float& median, float& p95, float& maxv) const {
        median = p95 = maxv = 0.f;
        if (!n) return;
        float t[N];
        for (int i = 0; i < n; ++i) t[i] = us[i];
        std::sort(t, t + n);
        median = t[n / 2];
        p95 = t[std::min(n - 1, int(float(n) * .95f))];
        maxv = t[n - 1];
    }
    void clear() { *this = Perf{}; }
};
} // namespace kja_eai05
