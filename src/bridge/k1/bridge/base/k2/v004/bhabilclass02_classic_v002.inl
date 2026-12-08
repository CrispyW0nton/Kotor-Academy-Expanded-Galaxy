// Included by JR01 after the exact-image adapters and the BHKITBETA01 roster.
#include "handback_native_B2HANDZ_v002.h"
#include "bhclassic181_policy_v001.h"

namespace kja_bhabil_classic {
namespace policy = kja_bhabil02;
namespace nat = kja_enemy_native;
using kja_item_native::field;

struct Actor {
    policy::Cast cast{};
    uintptr_t source = 0, victim = 0, action = 0;
    uint64_t next = 0;
    kja_droid_native::Clip wrist{};
    bool wristTried = false;
};
Actor actors[32]{};
bool enabled = false, live = false, fault = false, dispatching = false;
uint32_t area = policy::invalid, player = policy::invalid, areaCursor = 0;
uint64_t scan = 0;
char module[17]{};
bool trace = false, worldGone = true, playerDead = false;
uint32_t visit = 0;
bhclassic181::Clock classicClock{};
uint64_t classicNow() {
    return classicClock.elapsed;
}

bool nativeClassicSelected() {
    // GUI03's persisted selection is distinct from read, which can show a fallback while the user still selected Live
    // Combat.
    return gui03_enabled && !gui03_preference.live;
}

struct Classic355 {
    Classic355() { kja::galaxy_travel204::classic355 = nativeClassicSelected; }
} classic355_bind;
// The Classic wrist rocket flies BH57B_ROCKET (Mira's W_rokplasma); its impact script reports the ARRIVAL through the
// GetGlobalNumber hook and the damage waits for it (patch_wristclassic57b_v001 docstring).
struct Hit57b {
    uint32_t caster = 0, target = 0;
    uint64_t at = 0;
};
Hit57b hits57b[8]{};
unsigned hits57bNext = 0;
void hit57b(uint32_t caster, uint32_t target) {
    hits57b[hits57bNext++ % 8u] = {caster, target, GetTickCount64()};
}
struct Rocket57bBind {
    Rocket57bBind() { kja::galaxy_travel204::rocket57b = hit57b; }
} rocket57b_bind;
struct Rocket57b {
    uintptr_t source = 0, action = 0;
    uint32_t actor = 0, target = 0, area = 0, epoch = 0, item = 0, cast = 0;
    uint64_t queued = 0, launched = 0;
};
Rocket57b rocket57b{};
bool rocket57bOn = true, rocket57bTold = false;

bhclassic181::Owner nativeClassicOwner() {
    const auto script = kja_script::read();
    const auto reason = kja_script::reason(script, host.player_valid);
    const bool paused = host.paused || reason == KJA_SCRIPT_PAUSE;
    const bool ready =
        !worldGone && !playerDead && module[0] && host.foreground && !host.gui && !script.no_world && !script.gui &&
        !module_rt.held() && native_enabled && (reason == KJA_SCRIPT_NONE || reason == KJA_SCRIPT_PAUSE) &&
        scene_safe_guard.world_cause(GetTickCount64(), kja_scene_safe::entry_ms) == kja_scene_safe::Cause::none;
    return bhclassic181::owner(nativeClassicSelected(),
                               output.player_owner == KJA_OWNER_K2 && !control.requested && !control.active &&
                                   !handoff.off_pending && !handoff.tx.pending,
                               ready, paused);
}

bool nativeClassicPaused() {
    return nativeClassicOwner() == bhclassic181::Owner::paused;
}
bool nativeClassicRunning() {
    return live && nativeClassicOwner() == bhclassic181::Owner::native;
}
// In KOTOR I the party keeps the game's own AI in JKA mode; Canderous uses his wrist kit there too.
bool partyLive355 = false;
bool partyKit355(uint32_t id) {
    return partyLive355 && id && id != player && companionkit181::ai_owns(id);
}
void abort_owned(uintptr_t source, const policy::Cast&);

bool safe(uint32_t id, nat::Facts& f) {
    if (!nat::facts(id, f, false) || !kja_enemy::Runtime::scene_actor_native02(id, f, area, player)) return false;
    char tag[32]{};
    kja_companion_native::tag(id, tag);
    return (id == player || tag[0]) && !scene_safe_protected(module, tag);
}

bool visible(uint32_t source, uint32_t target) {
    kja_stealth_native::Cache cache{};
    if (!kja_stealth_native::snapshot(source, area, cache)) return false;
    const auto pair = kja_stealth_native::pair(cache, 0, 0, target, 0);
    return pair.sample == kja_stealth::Cached &&
           (pair.native_bits & (kja_stealth::Seen | kja_stealth::Invisible)) == kja_stealth::Seen;
}

bool phase(uintptr_t source, uint32_t id, const char* tag) {
    if (_stricmp(module, "tar_m02ae") || _stricmp(tag, "Bendakstar021")) return true;
    return kja_calo_host::tarisFight(id, player, source);
}

// A generic bounty hunter (boba57_hunter) uses the NPC devices it wears, as the roster rows do.
uint32_t boba57_classic(uintptr_t source, uint32_t id, const char* tag) {
    using namespace policy;
    auto& rt = kja_enemy::runtime;
    char label[128]{};
    kja_droid_native::appearance_label(source, label);
    if (!rt.boba57_hunter(tag, label)) return 0;
    uint32_t m = 0;
    if (const auto l = rt.hk47_slot(source, 0x80u)) {
        const auto* t = field<const char*>(l, 0x28);
        if (t && !_stricmp(t, "kja_bhflame")) m |= bit(flame);
    }
    if (const auto r = rt.hk47_slot(source, 0x100u)) {
        const auto* t = field<const char*>(r, 0x28);
        if (t && !_stricmp(t, "kja_bhrocket"))
            m |= bit(rocket);
        else if (t && !_stricmp(t, "kja_bhbolt"))
            m |= bit(bolt);
    }
    static uint32_t said[32]{};
    static unsigned nsaid = 0;
    bool seen = false;
    for (const auto s : said)
        if (s == id) seen = true;
    if (!seen) {
        said[nsaid++ % 32] = id;
        log("BOBA57 classic id=%08x tag=%s mask=%x", id, tag ? tag : "", m);
    }
    return m;
}
uint32_t assigned(uintptr_t source, uint32_t id) {
    using namespace policy;
    auto& rt = kja_enemy::runtime;
    if (kja_companion_native::member(id)) {
        if (companionkit181::identify(id) != companionkit181::Role::None)
            return companionkit181::ai_owns(id) ? bit(rocket) | bit(flame) : 0;
        // HK-47 wearing his built-in utility uses it in Classic too (hk47_guard_enabled needs live).
        if (rt.hkgear57_on && rt.hk47_party(source, id) && rt.hkgear57_worn(id))
            return bit(hkRocket) | bit(hkFlame) | bit(hkStun) | bit(bolt);
        return rt.hk47_guard_enabled() && rt.hk47_party(source, id) ? bit(hkRocket) | bit(hkFlame) : 0;
    }
    if (kja_tame_native::member(id) || !nat::is_enemy(id, player)) return 0;
    if (rt.hkgear57_on && rt.hkgear57_worn(id))
        return bit(hkRocket) | bit(hkFlame) | bit(hkStun) |
               bit(bolt); // WRISTCLASSIC57 + HKBOLT57: any hostile HK with the utility

    char tag[32]{};
    kja_companion_native::tag(id, tag);
    const unsigned appearance = kja_dm01_k2::appearance_row(source);
    if (const uint32_t m57 = boba57_classic(source, id, tag)) return m57; // Generic hunters, before the exact rosters
    const auto& bindings = kja_calo_host::betaBindings;
    const auto& rows = kja_bhkitbeta::campaign;
    uint32_t granted = 0;
    unsigned matches = 0;
    for (unsigned i = 0; i < sizeof(rows) / sizeof(*rows); ++i) {
        if (!bindings[i].tag[0] || rows[i].profile != bhgear02_host::profile || _stricmp(rows[i].module, module) ||
            _stricmp(bindings[i].tag, tag) || bindings[i].appearance != appearance)
            continue;
        ++matches;
        const uint32_t allowed = rows[i].allowed;

        if (allowed & kja_bhkitbeta::flame) granted |= bit(flame);
        if (allowed & kja_bhkitbeta::bolt) granted |= bit(bolt);
        if (allowed & kja_bhkitbeta::rocket) granted |= bit(rocket);
    }
    if (matches) return matches == 1 ? granted : 0;
    if (!phase(source, id, tag)) return 0;
    if (bhgear02_host::profile == 3) {
        if (kja_k1boss::foundry_calo(module, tag, appearance) ||
            (!_stricmp(module, "tat_m18ac") && !_stricmp(tag, "bp_calo_ambush_2") && appearance == 13) ||
            (!_stricmp(module, "tar_m02ae") && !_stricmp(tag, "Bendakstar021") && appearance == 352))
            return bit(flame) | bit(bolt) | bit(rocket);
        // Calo's configured campaign fits also describe his fitted wrists. The dispatcher still requires the actual
        // finite item and learned feat.
        if (appearance == 13) {
            for (const auto& fit : kja_calo_host::combatFits) {
                if (!fit.tag[0] || fit.profile != 3 || fit.appearance != appearance || _stricmp(fit.module, module) ||
                    _stricmp(fit.tag, tag) || _stricmp(fit.body, "n_calonord"))
                    continue;
                if (fit.abilities & kja_bhkitbeta::flame) granted |= bit(flame);
                if (fit.abilities & kja_bhkitbeta::rocket) granted |= bit(rocket);
            }
            return granted;
        }
    }
    if (bhgear02_host::profile == 2) {
        const bool foundry = kja_calo_host::betaFoundry && !_stricmp(module, "kja_foundry");
        const bool telos = !_stricmp(module, "261tel");
        if (appearance == 538 && rt.ek04_on && rt.ek04_hk_on &&
            ((telos && (!_stricmp(tag, "HK501") || !_stricmp(tag, "HK502") || !_stricmp(tag, "HK503"))) ||
             (foundry &&
              (!_stricmp(tag, "tm01_hk50") || !_stricmp(tag, "tm01_hksquad") || !_stricmp(tag, "br03_hk"))))) {
            char model[33]{};
            if (kja_dm01_k2::model_of(source, model) && !_stricmp(model, "p_hk47")) return bit(hkRocket) | bit(hkFlame);
        }
        if (foundry) {
            if ((!_stricmp(tag, "tm02_calo") && appearance == 13) ||
                (!_stricmp(tag, "br02_bendak") && appearance == 352))
                return bit(flame) | bit(bolt) | bit(rocket);
            for (const auto& row : kja_bhkitbeta::foundry) {
                if (_stricmp(tag, row.tag)) continue;

                if (row.allowed & kja_bhkitbeta::flame) granted |= bit(flame);
                if (row.allowed & kja_bhkitbeta::bolt) granted |= bit(bolt);
                if (row.allowed & kja_bhkitbeta::rocket) granted |= bit(rocket);
                return granted;
            }
        }
    }
    return 0;
}

// The HK utility kja_hkwrist57 in Classic. Each HK ability is its own property (120 flame, 190 rocket, 116 stun; cost 6
// on 50 shared charges), cast as the retail spell at that index.
bool classic57_utility(uintptr_t source, uintptr_t item, unsigned ability, kja_e08::Item& out, uint16_t& uses) {
    auto& rt = kja_enemy::runtime;
    const auto* tag = field<const char*>(item, 0x28);
    if (!rt.hkgear57_on || !tag || _stricmp(tag, "kja_hkwrist57") || field<uint32_t>(item, 0x0c) != 76) return false;
    const uint16_t want = ability == policy::hkRocket  ? 190
                          : ability == policy::hkFlame ? 120
                          : ability == policy::hkStun  ? 116
                          : ability == policy::bolt    ? 333
                                                       : 0; // The NPC wrist-blaster row
    if (!want) return false;
    for (unsigned p = 0; p < 8; ++p) {
        const auto prop = rt.ek04_item_property(item, p);
        if (!prop) break;
        if (field<uint16_t>(prop, 0) != 10 || field<uint16_t>(prop, 2) != want) continue;
        const auto row = kja_item_native::row(want);
        if (!field<uint8_t>(prop, 12) || field<uint16_t>(prop, 6) != 6 || !row ||
            !kja_item_native::script_is(row, ability == policy::bolt       ? "kja_bhselect"
                                             : ability == policy::hkRocket ? "k_sup_grenade"
                                                                           : "k_sup_droid") ||
            !reinterpret_cast<bool(__thiscall*)(uintptr_t, uintptr_t, int, int)>(0x5d2f80)(source, item, 0, 0))
            return false;
        out = {field<uint32_t>(item, 0x14), p, want, true};
        return rt.hk_flame_uses(out, uses) && uses >= 1 && uses <= 50;
    }
    return false;
}
// A hostile HK (appearance 538 / hkcombat187) without the utility gets it at its first Classic combat offer, once per
// area.
uint32_t classic57_tried[32]{}, classic57_area = policy::invalid;
unsigned classic57_ntried = 0;
void classic57_fit(uintptr_t source, uint32_t id) {
    auto& rt = kja_enemy::runtime;
    if (!rt.hkgear57_on || !rt.ek04_on || !rt.ek04_hk_on || kja_companion_native::member(id) ||
        !nat::is_enemy(id, player))
        return;
    const unsigned appearance = kja_dm01_k2::appearance_row(source);
    if ((appearance != 538 && appearance != 539) || rt.hkgear57_worn(id)) return;
    if (classic57_area != area) {
        classic57_area = area;
        classic57_ntried = 0;
    }
    for (unsigned t = 0; t < classic57_ntried; ++t)
        if (classic57_tried[t] == id) return;
    if (classic57_ntried >= 32) return;
    kja_testkit_native::Vm vm{};
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok) return; // VM busy: next offer
    classic57_tried[classic57_ntried++] = id;
    const bool fitted = rt.hkgear57_fit(vm, id, false, "classic");
    log("WRISTCLASSIC57 fit actor=%08x appearance=%u fitted=%d", id, appearance, int(fitted));
}

bool equipped(uintptr_t source, unsigned ability, kja_e08::Item& out, uint16_t& uses) {
    auto& rt = kja_enemy::runtime;
    for (unsigned slot : {0x80u, 0x100u}) {
        const auto item = rt.hk47_slot(source, slot);
        if (!item) continue;
        if ((policy::native_hk(ability) || ability == policy::bolt) &&
            classic57_utility(source, item, ability, out, uses))
            return true;                         // WRISTCLASSIC57 + HKBOLT57
        if (ability == policy::hkStun) continue; // the stun comes only from the utility
        if (policy::native_hk(ability)) {
            kja_hk47kit01::Ability tool{};
            if (!rt.hk47_device(item, 0, tool) ||
                tool !=
                    (ability == policy::hkRocket ? kja_hk47kit01::Ability::rocket : kja_hk47kit01::Ability::flame) ||
                !rt.hk47_equipped(source, item, 0, tool))
                continue;
        } else {
            const auto stats = field<uintptr_t>(source, 0x1198);
            const auto& device = bhgear02_host::devices[ability - 1];
            const auto tag = field<const char*>(item, 0x28);
            if (!stats || !(device.slots & slot) || field<uint32_t>(item, 0x0c) != device.base ||
                !bhgear02_host::tag_matches(ability - 1, tag) ||
                !bhgear02_host::learned(stats, ability - 1,
                                        companionkit181::identify(field<uint32_t>(source, 4)) !=
                                            companionkit181::Role::None))
                continue;
        }
        const auto prop = rt.ek04_item_property(item, 0);
        if (!prop || field<uint16_t>(prop, 0) != 10 || field<uint16_t>(prop, 6) != 6 ||
            field<uint8_t>(prop, 17) != 255 || !field<uint8_t>(prop, 12))
            continue;
        const auto secondary = rt.ek04_item_property(item, 1);
        bool stockFlame = false;
        if (secondary && ability == policy::hkFlame && field<uint16_t>(secondary, 0) == 57 &&
            !rt.ek04_item_property(item, 2)) {
            const auto* tag = field<const char*>(item, 0x28);
            const auto subtype = field<uint16_t>(secondary, 2);
            stockFlame = tag && ((subtype == 78 && !_stricmp(tag, "d_device_03")) ||
                                 (subtype == 79 && !_stricmp(tag, "g_i_drdutldev006")));
        }
        if (secondary && !stockFlame) continue;
        const auto spell = field<uint16_t>(prop, 2);
        const auto row = kja_item_native::row(spell);
        if (!row || !kja_item_native::script_is(row, ability == policy::hkRocket  ? "k_sup_grenade"
                                                     : ability == policy::hkFlame ? "k_sup_droid"
                                                                                  : "kja_bhselect"))
            continue;
        if (!reinterpret_cast<bool(__thiscall*)(uintptr_t, uintptr_t, int, int)>(0x5d2f80)(source, item, 0, 0))
            continue;
        out = {field<uint32_t>(item, 0x14), 0, spell, true};
        if (rt.hk_flame_uses(out, uses) && uses >= 1 &&
            uses <= (stockFlame                   ? 10u
                     : ability == policy::hkFlame ? 8u
                                                  : 3u))
            return true;
    }
    return false;
}

bool target_ok(uint32_t id, uint32_t target, uintptr_t victim, const nat::Facts& from, unsigned ability) {
    nat::Facts to{};
    if (!victim || !target || target == id || !safe(target, to) || !nat::is_enemy(target, id) || !visible(id, target))
        return false;
    const auto fx = kja_enemy::runtime.read_effects(victim);
    if (ability == policy::hook && (fx & (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN))) return false;
    const float dx = to.feet.x - from.feet.x, dy = to.feet.y - from.feet.y, dz = to.feet.z - from.feet.z;
    // The player's flame and rocket are stock spells (droid flame thrower, Mira's rocket) with their own reach.
    const float reach = std::sqrt(policy::distance2(dx, dy, dz));
    if (id == player && (ability == policy::flame || ability == policy::rocket)) {
        if (reach > (ability == policy::flame ? 8.f : 28.f)) return false;
    } else if (!policy::in_range(ability, reach))
        return false;
    const bool hunter = companionkit181::identify(id) != companionkit181::Role::None;
    if (hunter && !companionkit181::enemy_target(id, player, target, kja_companion_native::member(target),
                                                 nat::is_enemy(id, target)))
        return false;
    if (!policy::native_hk(ability) && !hunter) return true;
    if (!kja_companion_native::member(id)) return true;
    if (target == player || kja_companion_native::member(target)) return false;
    for (int i = -1; i < 3; ++i) {
        const auto ally = i < 0 ? player : kja_companion_native::member_raw(i);
        if (!ally || ally == policy::invalid || ally == id) continue;
        nat::Facts friendly{};
        if (!nat::facts(ally, friendly, false)) return false;
        if (friendly.area != area || friendly.hp <= 0) continue;
        const float x = friendly.feet.x - from.feet.x, y = friendly.feet.y - from.feet.y,
                    z = friendly.feet.z - from.feet.z;
        const bool clear = (ability == policy::hkRocket || ability == policy::rocket)
                               ? policy::clear_party_rocket(dx, dy, dz, x, y, z)
                               : kja_hk47kit01::flame_corridor(dx, dy, dz, x, y, z);
        if (!clear) return false;
    }
    return true;
}

#include "bhfxpull03_classic_v001.inl"

#include "bhfxpull03_burst_v001.inl"
#include "bhfxpull03_cable_v001.inl"
#include "playerjet148_classic.inl"

void abort_owned(uintptr_t source, const policy::Cast& record) {
    // Match current owned 0x2e (the caller checks its identity). Same cleanup used by the native failed-cast branch.
    // RunActions removes just this node.
    if (!record.committed && field<int>(source, 0x1074)) {
        field<int>(source, 0x1074) = 0;
        using Clean = void(__thiscall*)(uintptr_t);
        reinterpret_cast<Clean>(0x589bf0)(source);
        reinterpret_cast<Clean>(0x589c30)(source);
    }
}

#include "bobaflight139_classic_v001.inl"

int dispatch(uintptr_t source, uintptr_t action) {
    if (!enabled || !source || !action || GetCurrentThreadId() != game_thread) return -1;
    __try {
        if (field<uint32_t>(action, 0) != 0x2e || field<uint16_t>(action, 0x6e) < 7) return -1;
        const auto id = field<uint32_t>(source, 4);
        const auto target = field<uint32_t>(action, 0x44);
        const auto item = field<uint32_t>(action, 0x38);
        const auto property = field<uint32_t>(action, 0x3c);
        const int flightResult = dispatchFlight(source, action, id, item, property);
        if (flightResult >= 0) return flightResult;
        if (companionkit181::identify(id) != companionkit181::Role::None && !companionkit181::ai_owns(id)) {
            for (auto& record : actors) {
                auto& cast = record.cast;
                if (source != record.source || !cast.same(id, target, item, property) ||
                    (record.action && record.action != action))
                    continue;
                if (!cast.committed) abort_owned(source, cast);
                cast.ability = 0;
                return 3;
            }
        }
        const int playerResult = playerJetClassic(source, action, id, item, property);
        if (playerResult >= 0) return playerResult;
        for (auto& record : actors) {
            auto& cast = record.cast;
            if (source != record.source || !cast.same(id, target, item, property) ||
                (record.action && record.action != action))
                continue;
            if (dispatching) return 1;
            record.action = action;
            if (nativeClassicPaused()) return 1;
            if (!cast.committed) {
                nat::Facts from{};
                kja_e08::Item device{};
                uint16_t charges = 0;
                const auto scene = kja_script::read();
                const auto c = nat::creature(id), t = nat::creature(target);
                const bool valid =
                    (nativeClassicRunning() || partyKit355(id)) && !fault && classicNow() <= cast.deadline &&
                    (companionkit181::identify(id) == companionkit181::Role::None ||
                     (id != player && companionkit181::ai_owns(id))) &&
                    kja_script::reason(scene, true) == KJA_SCRIPT_NONE && c == source && t == record.victim &&
                    safe(id, from) &&
                    !(kja_enemy::runtime.read_effects(source) & (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN)) &&
                    (assigned(source, id) & policy::bit(cast.ability)) &&
                    target_ok(id, target, t, from, cast.ability) && equipped(source, cast.ability, device, charges) &&
                    device.item == item && device.property == property && device.spell == cast.spell;
                if (!valid) {
                    abort_owned(source, cast);
                    log("BHABILCLASS02 classic terminal actor=%08x target=%08x item=%08x ability=%u cancelled=1", id,
                        target, item, cast.ability);
                    cast.ability = 0;
                    return 3;
                }
                uintptr_t round = 0, afterRound = 0;
                const auto before = kja_enemy::runtime.hk47_cast_count(source, round);
                dispatching = true;
                int result = 3;
                __try {
                    result = kja_item_runtime::original(source, action);
                } __finally {
                    dispatching = false;
                }
                if (!record.wristTried && result == 1 &&
                    (cast.ability == policy::flame || cast.ability == policy::hook)) {
                    record.wristTried = true;
                    ch::sound(cast.ability == policy::flame ? "mgs_turbdwn02" : "k18_click", from.feet);
                }
                if (!record.wristTried && result == 1 &&
                    (cast.ability == policy::bolt || cast.ability == policy::rocket) && nat::creature(id) == source) {
                    record.wristTried = true;
                    ch::sound("k18_click", from.feet);
                    const auto cc = nat::client_creature(source);
                    const auto gob = cc ? nat::gob_of(cc) : 0;
                    const auto* clip = kja_bhfx_wrist::name(module, id, cast.ability == policy::rocket ? 6u : 8u, gob);
                    if (clip) {
                        const bool played = kja_droid_native::play(gob, clip, 0, GetTickCount64(), record.wrist);
                        log("BHFXPULL03 clip mode=classic actor=%08x target=%08x item=%08x expected_cast=%u name=%s played=%d",
                            id, target, item, before + 1u, clip, int(played));
                    }
                }
                if (nat::creature(id) == source) {
                    const auto after = kja_enemy::runtime.hk47_cast_count(source, afterRound);
                    uint16_t left = charges;
                    if (round && round == afterRound && after == before + 1u &&
                        kja_enemy::runtime.hk_flame_uses(device, left) && cast.debit(before, after, charges, left)) {
                        bool effect = false;
                        if (!policy::native_hk(cast.ability) && nat::creature(target) == t &&
                            target_ok(id, target, t, from, cast.ability)) {
                            const auto move = cast.ability == policy::hook    ? calokit01_native::Grapnel
                                              : cast.ability == policy::bolt  ? calokit01_native::Bolt
                                              : cast.ability == policy::flame ? calokit01_native::Flame
                                                                              : calokit01_native::Rocket;
                            bool pullPassed = false;
                            effect =
                                calokit01_native::nativeImpact(id, target, area, move, target == player, &pullPassed,
                                                               after, true, move == calokit01_native::Bolt ? 1u : 0u);
                            if (effect && move == calokit01_native::Bolt) {
                                classic_burst(cast, source, t, after, from.hp);
                                log("BHFXPULL03 pulse mode=classic actor=%08x target=%08x item=%08x cue=%u pulse=1 resolved=1",
                                    id, target, item, after);
                            }
                            if (pullPassed) classic_pull(cast, source, t, after);
                        }
                        log("BHABILCLASS02 classic cast actor=%08x target=%08x item=%08x spell=%u ability=%u before=%u after=%u impact_resolved=%d native_script=%d cue=%u",
                            id, target, item, cast.spell, cast.ability, unsigned(charges), unsigned(left), int(effect),
                            int(policy::native_hk(cast.ability)), after);
                    } else if (round && round == afterRound && after == before + 1u) {
                        cast.committed = true;
                        log("BHABILCLASS02 classic unverified_debit actor=%08x target=%08x item=%08x", id, target,
                            item);
                    }
                }
                if (result != 1 && result != 4) cast.ability = 0;
                return result;
            }
            const int result = kja_item_runtime::original(source, action);
            if (result != 1 && result != 4) {
                log("BHABILCLASS02 classic recovered actor=%08x target=%08x item=%08x result=%d", id, target, item,
                    result);
                cast.ability = 0;
            }
            return result;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        return 3;
    }
    return -1;
}

void offer(uint32_t id, uint64_t now) {
    if (!id || id == player || flightReserves(id)) return;
    const auto source = nat::creature(id);
    nat::Facts f{};
    if (!source || !safe(id, f) ||
        (f.head != kja_npc_core::HEAD_EMPTY && !(partyKit355(id) && (f.head == 0x3Du || f.head == 0x3Fu))) ||
        !f.combat_state || (kja_enemy::runtime.read_effects(source) & (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN)))
        return;
    const auto round = field<uintptr_t>(source, 0x10dc);
    if (!round || field<int>(round, 0xa84) || field<int>(source, 0x1074)) return;
    classic57_fit(source, id);                    // Hostile HKs get the built-in utility in Classic too
    kja_enemy::runtime.boba57_offer(id, module);  // Generic bounty hunters get their wrist devices in Classic too
    kja_enemy::runtime.heavy57_offer(id, module); // The heavy repeater roll in Classic too
    kja_enemy::runtime.power57_offer(id);         // Retail Power Blast / Sniper Shot feats, used by the retail AI
    kja_enemy::runtime.gren57_offer(id, module);  // SUPPLY57 in Classic + the retail grenade talents
    const auto mask = assigned(source, id);
    if (!mask) return;
    auto target = field<uint32_t>(source, 0x548);                                    // Native GetAttackTarget.
    if (!object_id(target) || target == id) target = field<uint32_t>(source, 0x550); // Attempted target.
    if ((!object_id(target) || target == id) && companionkit181::identify(id) != companionkit181::Role::None) {
        const auto leader = nat::creature(player);
        target = leader ? field<uint32_t>(leader, 0x548) : policy::invalid;
    }
    if (!target || target == policy::invalid) return;
    const auto victim = nat::creature(target);
    if (!victim) return;

    Actor* record = nullptr;
    for (auto& entry : actors) {
        if (entry.source == source && entry.cast.actor == id) {
            if (entry.cast.ability || now < entry.next) return;
            record = &entry;
            break;
        }
        if (!record && !entry.cast.ability && now >= entry.next) record = &entry;
    }
    if (!record) return;
    const unsigned order[] = {policy::hkStun, policy::hkFlame, policy::hkRocket, policy::flame,
                              policy::rocket, policy::hook,    policy::bolt};
    for (auto ability : order) {
        kja_e08::Item tool{};
        uint16_t charges = 0;
        if (!(mask & policy::bit(ability)) || !target_ok(id, target, victim, f, ability) ||
            !equipped(source, ability, tool, charges))
            continue;
        *record = {
            {id, target, tool.item, tool.property, tool.spell, now + 5000, ability}, source, victim, 0, now + 12000};
        const auto queued = reinterpret_cast<kja_droidwheel_exec::Queue>(0x5648d0)(source, tool.item, tool.property, 0,
                                                                                   0.f, 0.f, 0.f, target, 0, 0, 0, 0);
        if (!queued) record->cast.ability = 0;
        log("BHABILCLASS02 classic offer module=%s actor=%08x target=%08x item=%08x ability=%u charges=%u queued=%d",
            module, id, target, tool.item, ability, unsigned(charges), int(queued != 0));
        return;
    }
}

void frame(uint32_t nextPlayer, uint32_t nextArea, const char* nextModule, bool gone, bool dead) {
    if (!enabled || GetCurrentThreadId() != game_thread) return;
    const bool changed = gone || nextArea != area || nextPlayer != player || visit != module_rt.epoch ||
                         (nextModule && _stricmp(module, nextModule));
    worldGone = gone || !nextModule || !*nextModule;
    playerDead = dead;
    if (changed) {
        const bool oldWorld = !worldGone && nextArea == area && visit == module_rt.epoch;
        __try {
            for (auto& flight : classicFlights) {
                if (!flight.actor) continue;
                retireFlight(flight, oldWorld, "visit");
                if (oldWorld && flight.pending)
                    flight.cancelled = true;
                else {
                    flight.actor = 0;
                    flight.pending = false;
                    flight.next = 0;
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault = true;
        }
        for (auto& entry : actors) {
            if (oldWorld && entry.cast.ability)
                entry.cast.deadline = 0;
            else
                entry = {};
        }
        if (oldWorld && playerJetCast.actor)
            playerJetCast.cancelled = true;
        else
            playerJetCast = {};
        playerJetRecoverAt = 0;
        for (auto& pull : pulls) release_pull(pull, "visit");
        for (auto& burst : bursts) burst = {};
        player = nextPlayer;
        area = nextArea;
        visit = module_rt.epoch;
        areaCursor = 0;
        scan = 0;
        nextFlightSearch = 0;
        strcpy_s(module, nextModule ? nextModule : "");
    }
    rocket57bStep(); // The arrival rocket's damage
    const auto route = nativeClassicOwner();
    const bool configured = !fault && bhgear02_host::enabled && !bhgear02_host::fault && kja_calo_host::betaEnabled &&
                            kja_item_runtime::original && !kja_item_runtime::faulted;
    const bool paused = configured && route == bhclassic181::Owner::paused;
    live = configured && route == bhclassic181::Owner::native;
    partyLive355 = configured && !live && control.active && !worldGone && kja_enemy::Runtime::k1_campaign() &&
                   kja_enemy::runtime.live() && !host.paused && !host.gui;
    classicClock.step(GetTickCount64(), configured ? (partyLive355 ? bhclassic181::Owner::native : route)
                                                   : bhclassic181::Owner::unavailable);
    const auto now = classicNow();
    static unsigned previous = ~0u;
    const unsigned status = (nativeClassicSelected() ? 1u : 0u) | (live ? 2u : 0u) | (paused ? 4u : 0u);
    if (trace && status != previous) {
        previous = status;
        log("BHCLASSIC181 owner selected=%d native=%d paused=%d host=%u epoch=%u area=%08x player=%08x qpc=%llu",
            int(nativeClassicSelected()), int(live), int(paused), output.player_owner, visit, area, player,
            static_cast<unsigned long long>(kja::now()));
    }
    if (paused) return;
    if (!live) {
        for (auto& pull : pulls) release_pull(pull, "authority");
        for (auto& burst : bursts) burst = {};
        for (auto& entry : actors)
            if (entry.cast.ability && !entry.cast.committed && !partyKit355(entry.cast.actor)) entry.cast.deadline = 0;
        if (playerJetCast.actor && !playerJetCast.paid) playerJetCast.cancelled = true;
    }
    __try {
        tickClassicFlights(now, !worldGone);
        tick_pulls(now);
        tick_bursts(now);
        if (playerJetCast.actor &&
            (nat::creature(playerJetCast.actor) != playerJetCast.source || !nat::queued(playerJetCast.source, 0x2e)))
            playerJetCast = {};
        for (auto& entry : actors)
            if (entry.cast.ability && ((!live && !partyKit355(entry.cast.actor)) || now > entry.cast.deadline) &&
                (nat::creature(entry.cast.actor) != entry.source ||
                 (!nat::queued(entry.source, 0x2e) && !nat::queued(entry.source, 0x3f))))
                entry.cast.ability = 0;
        if (partyLive355 && now >= scan) {
            scan = now + 120;
            for (int i = 0; i < 3; ++i)
                if (const auto id = kja_companion_native::member_raw(i); partyKit355(id)) offer(id, now);
            return;
        }
        if (!live || now < scan) return;
        scan = now + 120;
        const auto pc = nat::creature(player);
        const auto a = pc ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(pc) : 0;
        if (!a) return;
        const int count = field<int>(a, 0x198);
        const auto ids = field<uintptr_t>(a, 0x194);
        if (!ids || count <= 0 || count > 65536) return;
        const unsigned limit = std::min(unsigned(count), 16u);
        for (unsigned i = 0; i < limit; ++i) {
            areaCursor %= unsigned(count);
            const auto id = field<uint32_t>(ids, 4u * areaCursor++);
            offerClassicFlight(id, now);
            offer(id, now);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        live = false;
        for (auto& pull : pulls) release_pull(pull, "native_fault");
        for (auto& burst : bursts) burst = {};
    }
}

void configure(const wchar_t* ini) {
    trace = GetPrivateProfileIntW(L"bhclassic181", L"trace", 0, ini) == 1;
    kja_bhfx_wrist::enabled = GetPrivateProfileIntW(L"bhfxpull03", L"fitted_wrist", 0, ini) & 15u;
    enabled = GetPrivateProfileIntW(L"bhabilclass02", L"classic", 0, ini) == 1;
    rocket57bOn = GetPrivateProfileIntW(L"bhabilclass02", L"rocket57b", 1, ini) != 0;
    rocket57b = {};
    rocket57bTold = false;
    if (enabled) kja_item_runtime::bhabil_classic_dispatch = dispatch;
}
}
