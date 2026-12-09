#pragma once
#include "kill364.h"
#include "walker_balance_v001.h"
#include "../../protocol/kja_tank_projectile_TANKDROID02_v001.h"
#include "../../protocol/kja_combat_win_CB01_v001.h"
#include "equipment_v001.h"
#include "../../protocol/kja_souls01_v001.h"
#include "blasters_native_BLASTER01_v001.h"
#include "../../protocol/kja_verdict_CB02_v001.h"
#include "combat_round_gate_CB01_v001.h"
#include "blaster_balance_BLASTER13L_v001.h"
#include "blasterfeel01_tunables_v001.h"
#include "kja_forcefix02_v001.h"
#include "../../protocol/guard_runtime_GUARDRUNTIME149_v001.h"
#include "../../protocol/manual_block_core_MANBLOCK01_v003.h"
#include "enemy_cb_hooks_ENEMY01_v002.h" // DamageOptions + hooks (null when npc_takeover=0)
// Exact retail SHA/thread guard belongs to bridge. All calls below are on that thread under SEH. See
// research/cb01_v001: symbols are descriptive, not exports.
namespace kja_cb_native {
template <class T> T& field(uintptr_t p, unsigned o) {
    return *reinterpret_cast<T*>(p + o);
}
inline uintptr_t server() {
    auto app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
    return app ? field<uintptr_t>(app, 8) : 0;
}
inline uintptr_t creature(uintptr_t srv, uint32_t id) {
    return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x51c100)(srv, id);
}
inline int hp(uintptr_t c, bool maximum = false) {
    auto fn = field<uintptr_t>(field<uintptr_t>(c, 0), maximum ? 0x98 : 0x9c);
    return reinterpret_cast<int16_t(__thiscall*)(uintptr_t, int)>(fn)(c, maximum ? 1 : 0);
}
// Mirrors NWScript GetIsEnemy(oTarget,oSource), handler 0x0067c430 routine 235: object lookup 0x51c080/0x53dfb0,
// creature +0x398 gate, reputation 0x005e13c0(target as SWS object, source,0) <= 10.
inline bool is_enemy(uintptr_t srv, uint32_t target, uint32_t source) {
    const uintptr_t arr = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x51c080)(srv);
    if (!arr) return false;
    uintptr_t obj = 0;
    if (reinterpret_cast<char(__thiscall*)(uintptr_t, uint32_t, uintptr_t*)>(0x53dfb0)(arr, target, &obj) !=
            *reinterpret_cast<char*>(0x99447f) ||
        !obj)
        return false;
    const uintptr_t vt = field<uintptr_t>(obj, 0);
    const uintptr_t so = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(field<uintptr_t>(vt, 0x10))(obj);
    if (!so) return false;
    const uintptr_t cr = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(field<uintptr_t>(vt, 0x48))(obj);
    if (cr && !field<int>(cr, 0x398)) return false;
    return reinterpret_cast<int(__thiscall*)(uintptr_t, uint32_t, int)>(0x5e13c0)(so, source, 0) <= 10;
}
// Last native attack roll, for the bridge log (d20, attack bonus, defense, result).
struct RollInfo {
    uint32_t count;
    int natural, bonus, defense, result, total, target;
    uint32_t attacker;
    bool incoming, kick;
    int hp;
    uint32_t form;
    bool form_eligible;
}; // Dir/kick/target hp
inline RollInfo last_roll{};
inline uint16_t meleefeat57_feat = 0;
inline uint32_t meleefeat57_player = 0; // The player's Z-selected melee feat (Live Combat), else 0
inline uint16_t featduel57_melee = 0;   // Melee feat ID for the duel exchange roll in progress (record +0x64), else 0
inline uint32_t guard149_rng = 0;
inline uint32_t guard149_next() {
    if (!guard149_rng) {
        guard149_rng = uint32_t(kja_cb::now()) ^ GetCurrentProcessId();
        if (!guard149_rng) guard149_rng = 1;
    }
    guard149_rng ^= guard149_rng << 13;
    guard149_rng ^= guard149_rng >> 17;
    guard149_rng ^= guard149_rng << 5;
    return guard149_rng;
}
inline bool guard149_saber(unsigned weapon) {
    return weapon == KJA_W_SABER || weapon == KJA_W_STAFF || weapon == KJA_W_SHORT;
}
inline bool guard149_blade63(unsigned weapon) {
    return weapon == KJA_W_MELEE || weapon == KJA_W_MELEE_STAFF;
}                                   // Melee blades guard melee
inline bool miss_parry_cfg = false; // [kja] combat_miss_parry, native-faithful default
// A blade or bolt that JA saw touch a Souls creature body is a K2 automatic hit; K2 still calculates the damage (weapon
// dice, resistances, immunities). With the roll, a level 1 character had d20-5 against defense 32 (rancor) and 22
// (Borhek): every contact a miss. [kja] creature_contact_autohit=0 restores the roll.
inline bool creature_autohit_cfg = false; // bridge030: off by default
// JA stamps a creature slot while the stab-down the player does standing on that creature runs. The blade contact of
// that stab is a K2 automatic hit (K2 still calculates the damage) and takes no tempo token. [kja] creature_top_stab=0
// turns it off.
inline bool top_stab_cfg = true;
inline bool (*creature_top_stab)(uint32_t) = nullptr; // reads the JA creature block (set in bridge_v004.cpp)
inline bool top_stab_now = false; // set by the combat runtime around the damage call of a stamped contact
// A blade contact made while the player's special saber move plays is a K2 automatic hit; K2 still calculates the
// damage. [kja] special_swing_autohit=0 = roll.
inline bool special48_cfg = true;
inline bool (*special48_swing)() = nullptr; // reads the JA player's torso animation (set in the root file)
inline bool special48_now = false;          // set by the combat runtime around the damage call
// A blade contact made while the player's JA stab-down clip plays (BOTH_STABDOWN / _STAFF / _DUAL; JA picks it at an
// enemy on the ground) is a K2 automatic hit through special48_now; K2 still calculates the damage. Other swings keep
// the roll. [kja] ground_stab_autohit=0 = roll.
inline bool stabdown56_cfg = true;
inline bool (*stabdown56_swing)() = nullptr; // reads the JA player's torso animation (set in the root file)
inline bool stabdown56_anim(int a) {
    return a == 906 || a == 907 || a == 908;
} // BOTH_STABDOWN, _STAFF, _DUAL (JA animNumber_t)
inline bool special48_anim(int a) {
    switch (a) { // JA animNumber_t values (anims.h)
        case 909:
        case 910:
        case 911:
        case 912:
        case 913: // A1 / A2 / A3_SPECIAL
        case 1209:
        case 1210:
        case 1258:
        case 1259: // BUTTERFLY_LEFT / RIGHT / FR1 / FL1
        case 861:
        case 862:
        case 863:
        case 864: // JUMPATTACK6 / 7, SPINATTACK6 / 7
        case 1264:
        case 1265:
        case 1273:
        case 854:
        case 855:
        case 856:
        case 857:
        case 858:
        case 859:
        case 860:
        case 870: // back stabs, flip slash / stab, leap, lunge, long leap
        case 899:
        case 902:
        case 903:
        case 914:
        case 1252:
        case 1253: // PULL_IMPALE_STAB / SWING, ROLL_STAB, FJSS
            return true;
        default: return false;
    }
}
inline bool (*tank_roof_target)(uint32_t) = nullptr;
inline bool (*creature_body)(uint32_t) = nullptr; // CREATURE02 slot ownership (set in bridge_v004.cpp)
inline void apply(uintptr_t target, uintptr_t effect) {
    // ApplyEffect consumes/owns effect even when the immediate dispatcher deletes it.
    reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t, int, int)>(0x544210)(target, effect, 0, 1);
}
inline void destroy_effect(uintptr_t e) {
    if (e) {
        reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x5e4ca0)(e);
        reinterpret_cast<void(__cdecl*)(uintptr_t)>(0x9196fd)(e);
    }
}
inline uintptr_t effect(uint32_t attacker, const kja_cb::DamageEffect& data) {
    auto mem = reinterpret_cast<uintptr_t(__cdecl*)(size_t)>(0x919723)(0x8c);
    if (!mem) return 0;
    reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x5e4920)(mem, 1);
    field<uint16_t>(mem, 8) = 0x26;
    field<uint16_t>(mem, 10) &= ~uint16_t(7);
    reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t)>(0x5e5ea0)(mem, attacker);
    reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(0x5e4dd0)(mem, 22);
    for (int i = 0; i < 22; ++i)
        reinterpret_cast<void(__thiscall*)(uintptr_t, int, int)>(0x5e4e80)(mem, i, data.ints[i]);
    return mem;
}
// Candidate only: the stock calculator requires an attack record. A short-lived, constructed native round isolates that
// record from vanilla's queued attacks. It is restored BEFORE effects can run scripts. No pointer enters shared memory.
// Returns 1 = hit and damage applied, 0 = K2's d20 roll missed (no damage), -1 = rejected.
#include "kja_forcefix02_cb01_v001.inl"
inline int damage_body(const kja_cb::DamageRequest& req, uint32_t area_id, kja_cb::NativeVerdict& verdict,
                       const DamageOptions& opt) {
    if (opt.tank_projectile_cap &&
        (!opt.incoming || opt.creature || opt.unarmed || opt.souls01_red || req.kind != KJA_CB_BLASTER ||
         req.hand != 0 || req.source != KJA_ITEM_NONE || opt.tank_projectile_cap < 3 || opt.tank_projectile_cap > 10))
        return -1;
    if (opt.tame_troop_damage_milli != 1000 &&
        (!opt.creature || !opt.incoming || opt.unarmed || opt.souls01_red || opt.tame_troop_damage_milli < 1000 ||
         opt.tame_troop_damage_milli > 3000))
        return -1;
    if (opt.rancor02_damage_milli < 1000 || opt.rancor02_damage_milli > 3000 ||
        (opt.rancor02_damage_milli != 1000 && (!opt.creature || !opt.incoming || opt.souls01_red)))
        return -1;
    if (opt.tank_red_blaster && (!opt.souls01_red || !opt.incoming || opt.creature || opt.unarmed ||
                                 req.kind != KJA_CB_BLASTER || req.hand != 0 || req.source != KJA_ITEM_NONE))
        return -1;
    if (opt.souls01_red && ((!opt.creature && !opt.tank_red_blaster) || !opt.incoming || opt.unarmed ||
                            opt.souls01_damage_milli < 1000 || opt.souls01_damage_milli > 3000))
        return -1;
    const uintptr_t srv = server();
    if (!srv) return -1;
    const uintptr_t a = creature(srv, req.attacker), t = creature(srv, req.target);
    if (!a || !t || a == t || field<uint32_t>(a, 0x90) != area_id || field<uint32_t>(t, 0x90) != area_id ||
        hp(t) <= 0 || hp(a) <= 0)
        return -1;
    const auto generation364 = enemy.generation ? enemy.generation(req.target) : 0u;
    auto recipient364 = [&](uintptr_t current) {
        return current && current == t && field<uint32_t>(current, 0x90) == area_id &&
               (!enemy.generation || enemy.generation(req.target) == generation364);
    };
    const bool reflected = req.source != KJA_ITEM_NONE;
    const uintptr_t source = reflected ? creature(srv, req.source) : a;
    if (!source || field<uint32_t>(source, 0x90) != area_id) return -1;
    kja_loadout equipped{};
    if (!kja_equip::read(source, reflected ? req.source : req.attacker, equipped)) return -1;
    if (opt.creature) { // (H-K2-3): claws. Ordinary hands empty and the left creature weapon (inventory 0x4000)
        // is the item JA saw: 0x591FD0 selects category 3 for it, 0x591E10(0) returns it (FEASIBILITY 6). Never the
        // kick path.
        if (opt.unarmed || equipped.right.object_id != KJA_ITEM_NONE || equipped.left.object_id != KJA_ITEM_NONE)
            return -1;
        const uintptr_t inv = field<uintptr_t>(a, 0x1150);
        const uintptr_t claw =
            inv ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x6d0620)(inv, 0x4000) : 0;
        if (!claw || field<uint32_t>(claw, 0x14) != req.item_id) return -1;
    } else if (!opt.unarmed && (req.hand ? equipped.left : equipped.right).object_id != req.item_id)
        return -1; // Kicks carry no item
    const uintptr_t stats = field<uintptr_t>(a, 0x1198), target_stats = field<uintptr_t>(t, 0x1198);
    if (!stats || !target_stats) return -1;
    // NPC->player falls back to is_enemy(npc, player), the direction CB01 proved live.
    if (!is_enemy(srv, req.target, req.attacker) && !(opt.incoming && is_enemy(srv, req.attacker, req.target)))
        return -1;
    // Re-read defender equipment at roll time, not from a cached native pointer.
    kja_loadout target_gear{};
    const bool bl13_target_known = kja_equip::read(t, req.target, target_gear);
    if (bl13_target_known &&
        (kja_blade_class(target_gear.right.weapon_class) || kja_blade_class(target_gear.left.weapon_class)))
        verdict.flags |= KJA_CB_VF_BLADE_DEFENDER;
    verdict.target_hp = int16_t(hp(t));
    alignas(8) unsigned char round[0xb30]{}, inventory[256]{};
    const uintptr_t original_inventory = field<uintptr_t>(a, 0x1150);
    if ((reflected || opt.hk_punch) &&
        !kja_blaster_native::reflection_inventory(a, source, inventory, sizeof(inventory)))
        return -1;
    if (opt.hk_punch) {
        using Slot = uint32_t*(__thiscall*)(uintptr_t, uint32_t);
        const auto slot = reinterpret_cast<Slot>(0x6d0670);
        *slot(reinterpret_cast<uintptr_t>(inventory), 0x10) = KJA_ITEM_NONE;
        *slot(reinterpret_cast<uintptr_t>(inventory), 0x20) = KJA_ITEM_NONE;
    }
    const uintptr_t r = reinterpret_cast<uintptr_t>(round), record = r + 4;
    const uintptr_t original = field<uintptr_t>(a, 0x10dc);
    bool constructed = false, switched = false, inventory_switched = false, ok = false, missed = false;
    uintptr_t dmg = 0;
    unsigned enemykit_channels = 0;
    Forcefix02Hit ward_hit{};
    uintptr_t extra[32]{};
    int extras = 0;
    __try {
        reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uintptr_t)>(0x58e230)(r, a);
        constructed = true;
        reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x58cd80)(record);
        field<uintptr_t>(a, 0x10dc) = r;
        switched = true;
        field<uint32_t>(r, 0xac0) =
            (opt.unarmed || opt.creature)
                ? 0u
                : req.hand; // Kicks roll with hand 0's attack bonus (K-RE3 open); CREATURE02 claws: hand 0
        field<uint32_t>(record, 0xc) = req.target;
        field<uint32_t>(record, 0x40) = req.kind == KJA_CB_BLASTER;
        if (reflected || opt.hk_punch) {
            field<uintptr_t>(a, 0x1150) = reinterpret_cast<uintptr_t>(inventory);
            inventory_switched = true;
        }
        // Native special attack consumers (006acec0, 006ad1a0, 006afa60.
        // 006afcd0) read the feat ID at attack record +0x64.
        field<uint16_t>(record, 0x64) =
            req.kind == KJA_CB_BLASTER
                ? kja_blaster::best_feat(req.ranged_family,
                                         [&](uint16_t f) { return kja_blaster_native::has(stats, f); })
            : featduel57_melee                                                                       ? featduel57_melee
            : (!opt.incoming && !opt.unarmed && !opt.creature && req.attacker == meleefeat57_player) ? meleefeat57_feat
                                                                                                     : uint16_t(0);
        // JA decides that the blade or bolt made contact; K2's own attack roll 0x006e0b10(target,0,0) then rolls d20 +
        // attack bonus vs defense, natural 1/20, threat range and confirmation (forms 0x104/0x105/0x108), and Jedi
        // deflection 0x006e1c60. Results 1 hit, 2 critical, 3 automatic; anything else deals no damage. The trampoline
        // bypasses the ordinary-player-round gate for this JA-authorized contact.
        auto roll = kja_cb_gate::original ? kja_cb_gate::original : reinterpret_cast<kja_cb_gate::Roll>(0x6e0b10);
        const bool body_contact = !opt.souls01_red && !opt.incoming && !opt.unarmed && !opt.creature && !reflected &&
                                  creature_autohit_cfg && creature_body && creature_body(req.target);
        if (opt.summon && (!aj328::validate || !aj328::validate(*opt.summon, aj328::dispatch, a, t))) __leave;
        if (opt.aj308) {
            if (area_id != opt.aj308->area || req.attacker != opt.aj308->attacker || req.target != opt.aj308->target ||
                req.item_id != opt.aj308->item || req.kind != KJA_CB_SABER || req.hand || reflected || opt.unarmed ||
                opt.incoming || opt.creature || opt.souls01_red || body_contact || top_stab_now ||
                !aj308_sink::check(*opt.aj308, aj308_sink::Stage::roll, a, t))
                __leave;
            roll(a, t, 0, 0);
        } else if (opt.souls01_red || (!opt.rancor02_escape && (body_contact || top_stab_now || special48_now))) {
            field<uint8_t>(record, 0x5c) = 3;
            field<uint8_t>(record, 0xc1) = 0;
        } // K2 automatic hit; no attack/parry roll
        else
            roll(a, t, 0, 0);
        const int result = field<uint8_t>(record, 0x5c);
        last_roll.natural = field<uint8_t>(record, 0xc1);
        last_roll.bonus = int8_t(field<uint8_t>(record, 0xc2));
        last_roll.defense = field<uint8_t>(record, 0x104);
        last_roll.result = result;
        last_roll.total = 0;
        last_roll.target = int(req.target);
        last_roll.attacker = req.attacker;
        last_roll.incoming = opt.incoming;
        last_roll.kick = opt.unarmed;
        ++last_roll.count;
        last_roll.form = field<uint32_t>(a, 0x1110);
        last_roll.form_eligible =
            reinterpret_cast<int(__thiscall*)(uintptr_t)>(0x5763e0)(a) != 0; // Record at the actual native roll
        verdict.rolled = !opt.souls01_red;
        verdict.result = uint8_t(result);
        verdict.natural = uint8_t(last_roll.natural);
        verdict.bonus = int8_t(last_roll.bonus);
        verdict.defense = uint8_t(last_roll.defense);
        const bool guard149_saber_ready =
            opt.manual_guard149 && bl13_target_known &&
            (guard149_saber(target_gear.right.weapon_class) || guard149_saber(target_gear.left.weapon_class) ||
             (req.kind != KJA_CB_BLASTER &&
              (guard149_blade63(target_gear.right.weapon_class) || guard149_blade63(target_gear.left.weapon_class))));
        if (guard_runtime149::qualified(opt.manual_guard149) && !reflected && !opt.unarmed && !opt.creature &&
            !opt.rancor02_escape && !top_stab_now &&
            guard_runtime149::can_guard(result, opt.souls01_red, false, guard149_saber_ready)) {
            const int guard_level = reinterpret_cast<uint8_t(__thiscall*)(uintptr_t, int)>(0x6a4e00)(target_stats, 0);
            if (guard_level >= 1 && guard_level <= 60) {
                const int threshold = kja_manblock01::threshold(
                    int(verdict.defense), guard_level, int(verdict.bonus),
                    int(guard_runtime149::grade(opt.manual_guard149)),
                    (opt.manual_guard149 & (guard_runtime149::Timed | guard_runtime149::Aimed)) != 0);
                const int die = kja_manblock01::d20(guard149_next);
                if (guard_runtime149::guarded_roll(die, threshold)) verdict.flags |= guard_runtime149::Verdict;
            }
        }
        if (verdict.flags & guard_runtime149::Verdict) {
            ok = true;
            verdict.damage = 0;
        } // Skip native damage and on-hit effects.
        else if (result < 1 || result > 3) {
            missed = true;
        } else if (opt.unarmed && !opt.unarmed_damage) {
            ok = true;
            verdict.damage = 0;
        } // ENEMY01 kick_damage=none: the roll decides the knockdown only
        else {
            // The damage-only wrapper does NOT roll a hit. It honors plot/god-mode exclusions, calls 006adec0, adds the
            // final total to the attack record, and constructs native on-hit/save and visual effects.
            reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t, int, int)>(0x6e1540)(a, t, 0, 0);
            int total = field<int16_t>(record, 0x38);
            const bool roof_bonus = top_stab_now && !opt.incoming && !opt.unarmed && !reflected &&
                                    req.kind != KJA_CB_BLASTER && tank_roof_target && tank_roof_target(req.target);
            if (opt.souls01_red || opt.rancor02_damage_milli != 1000 || roof_bonus) {
                const int damage_scale = opt.souls01_red ? opt.souls01_damage_milli
                                         : roof_bonus    ? 1250
                                                         : opt.rancor02_damage_milli;
                // Native calculation/mitigation and immunities run first. Scale only its accepted damage channels.
                auto types = reinterpret_cast<int16_t*>(record + 0x1c);
                for (int i = 0; i < 15; ++i) types[i] = int16_t(kja_souls01::scaled(types[i], damage_scale));
                total = kja_souls01::scaled(total, damage_scale);
                field<int16_t>(record, 0x38) = int16_t(total);
            }
            if (opt.tame_troop_damage_milli != 1000) {
                auto types = reinterpret_cast<int16_t*>(record + 0x1c);
                for (int i = 0; i < 15; ++i)
                    types[i] = int16_t(kja_tamefeel::scaled(types[i], opt.tame_troop_damage_milli));
                total = kja_tamefeel::scaled(total, opt.tame_troop_damage_milli);
                field<int16_t>(record, 0x38) = int16_t(total);
            }
            // Only an already accepted, mitigated party shot at a non-blade defender. Never rewrite a roll, natural1/20,
            // Jedi Deflect/Reflect or reflected shot.
            const auto& bl13 = kja_heat_keys::k();
            const bool bl13_boost = kja_blaster13l::eligible(
                bl13.blaster13l_balance, opt.blaster13l_party && bl13_target_known, opt.incoming, reflected,
                opt.unarmed, opt.creature, req.kind == KJA_CB_BLASTER, (verdict.flags & KJA_CB_VF_BLADE_DEFENDER) != 0);
            if (bl13_boost) {
                auto* channels = reinterpret_cast<int16_t*>(record + 0x1c);
                const auto& used = req.hand ? equipped.left : equipped.right;
                const auto* feel = kja_blastfeel01::mode(req.ranged_family);
                const bool in_scope = feel && kja_blastfeel01::starter_row(used.base_item);
                if (in_scope)
                    total = kja_blastfeel01::scale_channels(channels, total, feel->damage_percent);
                else
                    total = kja_blaster13l::damage(channels, total, bl13.blaster13l_damage_pct);
            }
            if (opt.tank_projectile_cap) {
                total =
                    kja_tank02::cap_damage(reinterpret_cast<int16_t*>(record + 0x1c), total, opt.tank_projectile_cap);
                field<int16_t>(record, 0x38) = int16_t(total);
            }
            last_roll.total = total;
            verdict.damage = int16_t(total);
            kja_cb::DamageEffect formatted{};
            if (kja_cb::format_damage(reinterpret_cast<int16_t*>(record + 0x1c), total, formatted)) {
                ward_hit = forcefix02_prepare(t, req.target, area_id, req, opt, reflected, formatted);
                if (ward_hit.absorbed) {
                    total -= ward_hit.absorbed;
                    last_roll.total = total;
                    verdict.damage = int16_t(total);
                }
                if (!reflected && !opt.incoming && req.kind == KJA_CB_BLASTER && total > 0 &&
                    walker_balance::walker.matches(req.target, area_id, t)) {
                    const auto& weapon = req.hand ? equipped.left : equipped.right;
                    const auto family = walker_balance::weapon_family(weapon.base_item);
                    const float scale = walker_balance::multiplier(family, 1.f);
                    if (scale > 1.f) {
                        walker_balance::scale_channels(formatted.ints, scale);
                        if (walker_balance::weapon_log)
                            walker_balance::weapon_log(family, req.attacker, weapon.base_item, total,
                                                       formatted.ints[14], scale);
                        total = formatted.ints[14];
                        last_roll.total = total;
                        verdict.damage = int16_t(total);
                    }
                }
                for (int channel = 0; channel < 14; ++channel)
                    if (formatted.ints[channel] > 0) enemykit_channels |= 1u << channel;
                dmg = effect(req.attacker, formatted);
                int count = field<int>(record, 0x8c);
                if (count >= 0 && count <= 32) {
                    auto list = field<uintptr_t>(record, 0x88);
                    for (int i = 0; i < count; ++i) {
                        extra[extras++] = field<uintptr_t>(list, i * 4);
                        field<uintptr_t>(list, i * 4) = 0;
                    }
                    field<int>(record, 0x8c) = 0;
                    ok = dmg != 0;
                }
            }
        }
    } __finally {
        if (inventory_switched) field<uintptr_t>(a, 0x1150) = original_inventory;
        if (switched) field<uintptr_t>(a, 0x10dc) = original;
        if (constructed) reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x58e520)(r);
    }
    if (!missed && !ok) {
        destroy_effect(dmg);
        for (int i = 0; i < extras; ++i) destroy_effect(extra[i]);
        return -1;
    }
    // Re-resolve both objects after calculation. Applying effects can dispatch scripts, so do not reuse a pointer after
    // an ApplyEffect call.
    for (int i = -1; !missed && i < extras; ++i) {
        uintptr_t s = server();
        uintptr_t target = s ? creature(s, req.target) : 0;
        uintptr_t eff = i < 0 ? dmg : extra[i];
        if (eff && !recipient364(target)) {
            kill364::Body lost{req.target, generation364, area_id, t};
            kill364::refused("effect_recipient", lost, "actor_or_generation_changed");
            destroy_effect(eff); // Only entries still privately owned by this round.
            for (int j = i + 1; j < extras; ++j) destroy_effect(extra[j]);
            if (i < 0) return -1; // Primary effect was never transferred.
            break;
        }
        if (opt.summon && eff &&
            (!target || !aj328::validate(*opt.summon, aj328::effect, creature(s, req.attacker), target))) {
            destroy_effect(eff);
            for (int j = i + 1; j < extras; ++j) destroy_effect(extra[j]);
            return -1;
        }
        if (opt.aj308 && eff &&
            (!target || !aj308_sink::check(*opt.aj308, aj308_sink::Stage::effect, creature(s, req.attacker), target))) {
            destroy_effect(eff);
            for (int j = i + 1; j < extras; ++j) destroy_effect(extra[j]);
            return -1;
        }
        if (target && field<uint32_t>(target, 0x90) == area_id && eff) {
            apply(target, eff);
            if (i < 0 && enemykit01_landed) {
                const auto refreshed = server();
                if (refreshed && recipient364(creature(refreshed, req.target)) &&
                    creature(refreshed, req.attacker) == a)
                    enemykit01_landed(req.attacker, req.target, area_id, enemykit_channels);
            }
            if (i < 0 && ward_hit.absorbed) {
                const auto refreshed = server();
                const auto current = refreshed ? creature(refreshed, req.target) : 0;
                if (recipient364(current) && field<uint32_t>(current, 0x90) == area_id)
                    forcefix02_commit(current, req.target, area_id, ward_hit);
            }
        } else
            destroy_effect(eff);
    }
    // Every rolled contact can aggro, including misses. Resolve again after every native call; no creature pointer
    // survives a callback/area or equipment change.
    uintptr_t current_server = server();
    uintptr_t target = current_server ? creature(current_server, req.target) : 0;
    if (recipient364(target) && field<uint32_t>(target, 0x90) == area_id) {
        verdict.target_hp = int16_t(hp(target));
        last_roll.hp = verdict.target_hp; // ENEMY01 roll log
        if (verdict.target_hp <= 0)
            verdict.flags |= KJA_CB_VF_KILLED;
        else {
            const bool parry = (verdict.flags & guard_runtime149::Verdict) ||
                               (verdict.result >= 8 && verdict.result <= 10) ||
                               (missed && miss_parry_cfg && (verdict.flags & KJA_CB_VF_BLADE_DEFENDER));
            const int reaction =
                (missed || (verdict.flags & guard_runtime149::Verdict)) ? (parry ? 0x271c : 0x271b) : 0x271e;
            if (!opt.target_posed)
                reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(
                    field<uintptr_t>(field<uintptr_t>(target, 0), 0x7c))(target, reaction);
            if (missed) verdict.flags |= parry ? KJA_CB_VF_K2_PARRY : KJA_CB_VF_K2_DODGE;
            current_server = server();
            target = current_server ? creature(current_server, req.target) : 0;
            const uintptr_t attacker = current_server ? creature(current_server, req.attacker) : 0;
            if (recipient364(target) && attacker == a && field<uint32_t>(target, 0x90) == area_id &&
                field<uint32_t>(attacker, 0x90) == area_id && hp(target) > 0 && hp(attacker) > 0 &&
                !field<int>(target, 0x520) && !opt.target_posed && !opt.incoming &&
                is_enemy(current_server, req.target, req.attacker)) {
                using Attack = void(__thiscall*)(uintptr_t, uint32_t, int, int, int, int, int, int, int, int, int, int,
                                                 int, int, int, int);
                reinterpret_cast<Attack>(0x568540)(target, req.attacker, 0, 0, 0, 0, 0, 0, 1, 0x2719, 0x5dc, 1, 0, 0, 4,
                                                   0);
            }
        }
    }
    return missed || (verdict.flags & guard_runtime149::Verdict) ? 0 : 1;
}
// Value-only observer of every native roll (duelfx02_native adopts the roll of the contact that started an exchange).
inline void (*roll_observer)(const kja_cb::DamageRequest&, const kja_cb::NativeVerdict&, int) = nullptr;
inline void observe_roll(const kja_cb::DamageRequest& req, const kja_cb::NativeVerdict& verdict, int r) {
    if (roll_observer) {
        __try {
            roll_observer(req, verdict, r);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            roll_observer = nullptr;
        }
    }
}
inline int damage(const kja_cb::DamageRequest& req, uint32_t area_id, bool& fault, kja_cb::NativeVerdict& verdict,
                  const DamageOptions& opt = DamageOptions{}) {
    __try {
        const int r = damage_body(req, area_id, verdict, opt);
        if (verdict.rolled) observe_roll(req, verdict, r);
        return r;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        return -1;
    }
}
}
