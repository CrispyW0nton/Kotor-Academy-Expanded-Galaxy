// Included after the existing CB01 and IT01 adapters in JR01.

#include "../base/k2/v004/bhfxpull03_policy_v001.h"
#include "trackrocket243_policy_v001.h"
namespace calokit01_native {
enum Attack : uint32_t { Flame = 5, Rocket = 6, Ram = 7, Bolt = 8, Grapnel = 9 };
constexpr uint32_t BossContactSlots = 8;
bool combatFault = false;

bool sameArea(uintptr_t body, uint32_t area) {
    return body && kja_cb_native::field<uint32_t>(body, 0x90) == area && kja_cb_native::hp(body) > 0;
}

#include "bhfxpull03_flame_v001.inl"

bool nativeImpact(uint32_t actor, uint32_t target, uint32_t area, Attack attack, bool incoming,
                  bool* pullPassed = nullptr, uint32_t cue = 0, bool classic = false, unsigned pulse = 0,
                  int fragmentation = 0, bool k2Evasion = false, unsigned playerFlameFx = 0,
                  flamelive273::Victim* flameVictim = nullptr, bool wristFragment = false) {
    if (pullPassed) *pullPassed = false;
    if (attack == Rocket)
        kja_speeder40_state::allow(target, GetTickCount()); // Wrist rockets hurt the speeder in flight
    if (fragmentation < 0 || fragmentation > 27 || (fragmentation && attack != Rocket)) return false;
    if (combatFault || actor == target ||
        (attack != Flame && attack != Rocket && attack != Ram && attack != Bolt && attack != Grapnel))
        return false;
    __try {
        using namespace kja_cb_native;
        const auto srv = server();
        if (!srv) return false;
        const auto source = creature(srv, actor);
        const auto victim = creature(srv, target);
        if (!sameArea(source, area) || !sameArea(victim, area) ||
            (!is_enemy(srv, target, actor) && !(incoming && is_enemy(srv, actor, target))))
            return false;
        kja_enemy_native::Facts facts{};
        if (!kja_enemy_native::facts(actor, facts, true)) return false;
        const auto rules = *reinterpret_cast<uintptr_t*>(0xa1b4d0);
        if (!rules) return false;
        // K2 VM ReflexSave dispatch uses kind 2 and seven stack words.
        using Save = unsigned(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t, int, uint32_t, int);
        using Dice = int16_t(__thiscall*)(uintptr_t, uint32_t, uint32_t);
        const uint32_t dc = fragmentation ? 15u : 10u + unsigned(facts.level) / 2u;
        const bool first = flameVictim && !flameVictim->settled;
        const unsigned saved = flameVictim && !first
                                   ? flameVictim->verdict
                                   : reinterpret_cast<Save>(0x006e4630)(victim, 2, dc, 0, actor, 1, 0, 0) & 0xffu;
        if (first) {
            flameVictim->settled = true;
            flameVictim->verdict = saved;
        }
        if (saved > 2) return false;
        if (attack == Flame && (!flameVictim || first))
            flame_start(actor, target, area, source, victim, cue, classic, playerFlameFx);
        if (attack == Grapnel) {
            const bool passed =
                !saved && pullPassed && creature(srv, target) == victim && sameArea(victim, area) &&
                creature(srv, actor) == source &&
                !(kja_enemy::runtime.read_effects(victim) & (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN));
            if (pullPassed) *pullPassed = passed;
            log("BHFXPULL03 native mode=%s actor=%08x target=%08x cue=%u attack=9 reflex=%u dc=%u pull=%d damage=0",
                classic ? "classic" : "jka", actor, target, cue, saved, dc, int(passed));
            return true;
        }
        if (first && saved == 2)
            log("FLAMELIVE273 verdict actor=%08x victim=%08x charge=%u reflex=%u budget=0", actor, target, cue, saved);
        if (saved == 2) {
            log("CALOKIT01 native_impact actor=%08x target=%08x attack=%u reflex=%u dc=%u damage=0 knockdown=0 cue=%u pulse=%u",
                actor, target, unsigned(attack), saved, dc, cue, pulse);
            return true;
        }
        const int rolled = flameVictim && !first ? int(flameVictim->budget)
                           : fragmentation       ? fragmentation
                                                 : reinterpret_cast<Dice>(0x006a2000)(rules,
                                                                                attack == Rocket          ? 3u
                                                                                      : attack == Bolt && pulse ? 1u
                                                                                                                : 2u,
                                                                                attack == Bolt && pulse ? 4u : 6u);
        if (rolled <= 0 || (!fragmentation && rolled > 18)) return false;
        // Unlike CB01's rolled weapon channels, these elemental channels are raw. Leave slot 19 clear so the native
        // effect handler applies mitigation.
        kja_cb::DamageEffect encoded{};
        for (unsigned i = 0; i < 15; ++i) encoded.ints[i] = -1;
        const bool evasion = fragmentation && k2Evasion && saved &&
                             kja_blaster_native::has(field<uintptr_t>(victim, 0x1198), 125); // K2 FEAT_EVASION
        int damage = fragmentation ? trackrocket243::reflexMineDamage(rolled, saved, evasion)
                     : saved       ? rolled / 2
                                   : rolled;
        if (flameVictim) {
            if (first) {
                flameVictim->budget = damage;
                log("FLAMELIVE273 verdict actor=%08x victim=%08x charge=%u reflex=%u budget=%u", actor, target, cue,
                    saved, flameVictim->budget);
            }
            damage = int(flamelive273::damageAt(flameVictim->budget, pulse - 1));
            if (!damage) return true;
        }
        if (fragmentation && !damage) {
            log("TRACKROCKET243 mine_saved actor=%08x target=%08x cue=%u reflex=%u evasion=%d", actor, target, cue,
                saved, int(evasion));
            return true;
        }
        encoded.ints[fragmentation ? 1 : attack == Flame ? 8 : 0] = damage;
        encoded.ints[14] = damage;
        encoded.ints[16] = 1000;
        encoded.ints[17] = fragmentation ? 2 : attack == Flame ? 256 : 1;
        encoded.ints[18] = 1;

        const auto live = creature(srv, target);
        if (live != victim || !sameArea(live, area) || creature(srv, actor) != source) return false;
        const int before = hp(live);
        const auto payload = effect(actor, encoded);
        if (!payload) return false;
        const bool walker_wrist =
            attack == Rocket && (!fragmentation || wristFragment) && walker_balance::walker.matches(target, area, live);
        if (walker_wrist) walker_balance::wrist_delivery = {field<uint64_t>(payload, 0), actor, walker_balance::walker};
        __try {
            apply(live, payload);
        } __finally {
            if (walker_wrist) walker_balance::wrist_delivery = {};
        }
        const auto currentServer = server();
        const auto current = currentServer ? creature(currentServer, target) : 0;
        const int lost = current == victim && field<uint32_t>(current, 0x90) == area ? before - hp(current) : 0;
        const bool down = !saved && attack == Ram && current == victim && sameArea(current, area) &&
                          kja_cr02_bridge::op_red_effect(nullptr, target);
        log("CALOKIT01 native_impact actor=%08x target=%08x attack=%u reflex=%u dc=%u damage=%d knockdown=%d cue=%u pulse=%u",
            actor, target, unsigned(attack), saved, dc, lost, int(down), cue, pulse);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        combatFault = true;
        log("CALOKIT01 native_impact fault=1 latched=1");
        return false;
    }
}
} // namespace calokit01_native
