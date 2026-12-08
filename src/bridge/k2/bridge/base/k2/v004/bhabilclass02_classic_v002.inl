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
        if ((!_stricmp(module, "tat_m18ac") && !_stricmp(tag, "bp_calo_ambush_2") && appearance == 13) ||
            (!_stricmp(module, "tar_m02ae") && !_stricmp(tag, "Bendakstar021") && appearance == 352))
            return bit(flame) | bit(bolt) | bit(rocket);
    }
    if (bhgear02_host::profile == 2) {
        const bool foundry = kja_calo_host::betaFoundry && !_stricmp(module, "kja_foundry");
        const bool telos = !_stricmp(module, "261tel");
        if ((appearance == 538 || appearance == hkcombat187::appearance) && rt.ek04_on && rt.ek04_hk_on &&
            ((telos && (!_stricmp(tag, "HK501") || !_stricmp(tag, "HK502") || !_stricmp(tag, "HK503"))) ||
             (foundry && (hkcombat187::encounter(module, tag) || !_stricmp(tag, "tm01_hk50") ||
                          !_stricmp(tag, "tm01_hksquad") || !_stricmp(tag, "br03_hk"))))) {
            char model[33]{};
            if (kja_dm01_k2::model_of(source, model) && ((appearance == 538 && !_stricmp(model, "p_hk47")) ||
                                                         hkcombat187::selected(appearance, model, module, tag)))
                return bit(hkRocket) | bit(hkFlame);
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
    if ((appearance != 538 && appearance != hkcombat187::appearance) || rt.hkgear57_worn(id)) return;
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

// The HK stun -> disengage -> rocket / bolt burst in Classic (patch_hkcycle57c_v001 docstring).
namespace hkcycle57c {
namespace w = kja_testkit_native;
bool on = true;
constexpr uint64_t confirmMs = 2500; // hktactic181::escapeRetryMs (JA HKCYCLE57 stunWaitMs)
constexpr uint64_t turnMs = 6000;    // a seen stun waits this long for the HK's next free turn
constexpr uint64_t burstMs = 6000;   // the run away + rocket cast (spells.2da 190: conj 170 + cast 1330 ms) + bolt
constexpr float awayM = 8.f;         // hk147 rocket_range minimum (JA HKCYCLE57 burstBand)
struct Hk {
    uint32_t id = 0, target = 0;
    uint64_t castAt = 0, seenAt = 0, burstAt = 0;
    unsigned used = 0;
    static unsigned key(unsigned a) {
        return a == policy::hkRocket ? 1u : a == policy::rocket ? 2u : a == policy::bolt ? 4u : 0u;
    }
    bool allowed(unsigned a) const {
        const auto k = key(a);
        return k && !(used & k) && !((k & 3u) && (used & 3u));
    }
};
Hk hks[16]{};
Hk* find(uint32_t id, bool make) {
    Hk* free = nullptr;
    for (auto& h : hks) {
        if (h.id == id) return &h;
        if (!free && !h.id) free = &h;
    }
    if (!make || !free) return nullptr;
    *free = {};
    free->id = id;
    return free;
}
void end(Hk& h, const char* why, uint64_t now) {
    log("HKCYCLE57C state=RANGED actor=%08x target=%08x reason=%s ms=%u used=%u", h.id, h.target, why,
        unsigned(now - h.castAt), h.used);
    h = {};
}
void cast(uint32_t id, uint32_t target, uint64_t now) {
    if (!on) return;
    auto* h = find(id, true);
    if (!h || h->burstAt) return; // one cycle at a time
    h->target = target;
    h->castAt = now;
    h->seenAt = 0;
    log("HKCYCLE57C stun_cast actor=%08x target=%08x wait_ms=%u", id, target, unsigned(confirmMs));
}
void poll(uint64_t now) {
    for (auto& h : hks) {
        if (!h.id || !h.castAt || h.burstAt) continue;
        if (!on || !nat::creature(h.id)) {
            end(h, "gone", now);
            continue;
        }
        if (!h.seenAt) {
            const auto victim = nat::creature(h.target);
            if (victim && (kja_enemy::runtime.read_effects(victim) & kja_stun::hold_bits)) {
                h.seenAt = now;
                log("HKCYCLE57C stun_seen actor=%08x target=%08x ms=%u", h.id, h.target, unsigned(now - h.castAt));
            } else if (now - h.castAt >= confirmMs)
                end(h, "timeout", now);
        } else if (now - h.seenAt >= turnMs)
            end(h, "no_turn", now);
    }
}
// ActionMoveAwayFromObject(target, TRUE, awayM) on the HK (hk47tactic181_host hk47tactic_retreat, own distance).
bool retreat(uintptr_t source, uint32_t actor, uint32_t target) {
    w::Vm vm{};
    if (w::open(vm) != w::Open::ok) return false;
    constexpr int moveAway = 23;
    uint32_t mode = 0, self = 0;
    bool staged = false, attempted = false;
    __try {
        __try {
            const auto handler = reinterpret_cast<const uintptr_t*>(vm.table)[moveAway];
            if (w::depth(vm) != 0 || handler < 0x401000 || handler >= 0x900000 ||
                memcmp(reinterpret_cast<const void*>(0x6fda00), "\x55\x8b\xec\x51\x89\x4d\xfc\x51", 8))
                return false;
            mode = w::at<uint32_t>(vm.cmds, 4);
            self = w::at<uint32_t>(vm.cmds, 8);
            staged = true;
            w::at<uint32_t>(vm.cmds, 4) = 1;
            w::at<uint32_t>(vm.cmds, 8) = actor;
            using PushFloat = int(__thiscall*)(uintptr_t, float);
            attempted = reinterpret_cast<PushFloat>(0x6fda00)(vm.vm, awayM) && w::push_int(vm, 1) &&
                        w::push_object(vm, target) && w::run(vm, moveAway, 3) >= 0;
        } __finally {
            if (staged) {
                w::at<uint32_t>(vm.cmds, 4) = mode;
                w::at<uint32_t>(vm.cmds, 8) = self;
                w::restore(vm, 0);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return attempted && nat::queue_head(source) != kja_npc_core::HEAD_EMPTY;
}
// offer: true = stop (the HK was just sent away). Burst = the HK's burst record while RANGED_BURST runs.
bool step(uintptr_t source, uint32_t id, uint32_t target, uint64_t now, Hk*& burst) {
    burst = nullptr;
    auto* h = on ? find(id, false) : nullptr;
    if (!h || !h->castAt) return false;
    if (h->seenAt && !h->burstAt) {
        if (target != h->target) {
            end(*h, "target", now);
            return false;
        }
        const bool moved = retreat(source, id, target);
        h->burstAt = now;
        log("HKCYCLE57C state=DISENGAGE actor=%08x target=%08x reason=stun ms=%u run=1 away_m=%.1f moved=%d", id,
            target, unsigned(now - h->seenAt), double(awayM), int(moved));
        return moved;
    }
    if (!h->burstAt) return false;
    if (now - h->burstAt >= burstMs || target != h->target || (h->used & 4u)) {
        end(*h, now - h->burstAt >= burstMs ? "burst_done" : target != h->target ? "target" : "burst_done", now);
        return false;
    }
    burst = h;
    return false;
}
}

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
                    nativeClassicRunning() && !fault && classicNow() <= cast.deadline &&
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
                        if (cast.ability == policy::hkStun) hkcycle57c::cast(id, target, classicNow());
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
    if (!source || !safe(id, f) || f.head != kja_npc_core::HEAD_EMPTY || !f.combat_state ||
        (kja_enemy::runtime.read_effects(source) & (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN)))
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
    hkcycle57c::Hk* burst57 = nullptr;
    if (hkcycle57c::step(source, id, target, now, burst57)) return;

    Actor* record = nullptr;
    for (auto& entry : actors) {
        if (entry.source == source && entry.cast.actor == id) {
            if (entry.cast.ability || (now < entry.next && !burst57)) return;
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
            !equipped(source, ability, tool, charges) || (burst57 && !burst57->allowed(ability)))
            continue;
        *record = {
            {id, target, tool.item, tool.property, tool.spell, now + 5000, ability}, source, victim, 0, now + 12000};
        const auto queued = reinterpret_cast<kja_droidwheel_exec::Queue>(0x5648d0)(source, tool.item, tool.property, 0,
                                                                                   0.f, 0.f, 0.f, target, 0, 0, 0, 0);
        if (!queued) record->cast.ability = 0;
        if (burst57 && queued) {
            if (!burst57->used)
                log("HKCYCLE57C state=RANGED_BURST actor=%08x target=%08x ms=%u", id, target,
                    unsigned(now - burst57->burstAt));
            burst57->used |= hkcycle57c::Hk::key(ability);
            log("HKCYCLE57C burst actor=%08x target=%08x ability=%u used=%u", id, target, ability, burst57->used);
        }
        log("BHABILCLASS02 classic offer module=%s actor=%08x target=%08x item=%08x ability=%u charges=%u queued=%d",
            module, id, target, tool.item, ability, unsigned(charges), int(queued != 0));
        return;
    }
}

// The AC-PT walker joins the 233tel merc group once per save, in both modes (patch_walker57_v001 docstring).
namespace walker57 {
namespace w = kja_testkit_native;
bool on = true;
char module_name[17] = "233tel", resref[17] = "kja_acpt_walker", global[33] = "KJA_ACPT_WALKER",
     watch[33] = "233_mercc";
kja_vec3 point{519.f, 238.f, 107.95f};
float yaw_deg = 231.5f;
unsigned delay_ms = 3000;
uint32_t seen_visit = ~0u, seen_area = 0, walker = 0;
uint64_t due = 0, poll = 0;
bool done = false;
// GetObjectByTag(tag, nth) 200. The walker's tag is its resref.
bool tagged(const w::Vm& v, const char* tag, int nth, uint32_t& id) {
    const int d = w::depth(v);
    bool ok = false;
    char b[33]{};
    w::ExoStr s{};
    w::copy_name(b, tag, s);
    id = w::invalid_object;
    __try {
        ok = w::push_int(v, nth) && w::push_string(v, &s) && w::run(v, 200, 2) >= 0 && w::pop_object(v, &id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    w::restore(v, d);
    return ok && w::depth(v) == d && id && id != w::invalid_object;
}
// One object in, one int out: GetStandardFaction 713, GetIsDead 140 (StackPopInteger 0x6fd9a0, as
// console01_native::plot).
bool ask(const w::Vm& v, int routine, uint32_t id, int& out) {
    const int d = w::depth(v);
    bool ok = false;
    out = -1;
    __try {
        ok = w::push_object(v, id) && w::run(v, routine, 1) >= 0 &&
             reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &out) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    w::restore(v, d);
    return ok && w::depth(v) == d;
}
// ChangeToStandardFaction(id, STANDARD_FACTION_HOSTILE_1) 412.
bool hostile(const w::Vm& v, uint32_t id) {
    const int d = w::depth(v);
    bool ok = false;
    __try {
        ok = w::push_int(v, 1) && w::push_object(v, id) && w::run(v, 412, 2) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    w::restore(v, d);
    return ok && w::depth(v) == d;
}
// The retail AI fires the walker's 185 rockets only in NPC_AISTYLE_GRENADE_THROWER (4) (k_inc_generic
// GN_GetGrenadeTalent; 185 has no talent category). GetNPCAIStyle 705 / SetNPCAIStyle 707 (object, style).
void grenade_style(const w::Vm& v, uint32_t id) {
    int before = -1;
    ask(v, 705, id, before);
    if (before == 4) return;
    const int d = w::depth(v);
    bool ok = false;
    __try {
        ok = w::push_int(v, 4) && w::push_object(v, id) && w::run(v, 707, 2) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    w::restore(v, d);
    int after = -1;
    ask(v, 705, id, after);
    log("WALKER57 ai_style walker=%08x %d->%d set=%d", id, before, after, int(ok));
}
void follow(const w::Vm& v, uint64_t now) {
    if (!walker || now < poll) return;
    poll = now + 1000;
    int mine = -1, dead = 0;
    if (!ask(v, 713, walker, mine) || mine < 0 || (ask(v, 140, walker, dead) && dead == 1) || mine != 5) {
        walker = 0;
        return;
    } // gone, dead or already turned
    uint32_t lead = 0;
    int theirs = -1, lead_dead = 0;
    const bool found = tagged(v, watch, 0, lead);
    if (found) {
        ask(v, 713, lead, theirs);
        ask(v, 140, lead, lead_dead);
    }
    if (found && theirs == 5 && lead_dead != 1) return; // the mercs are still neutral
    const bool ok = hostile(v, walker);
    int after = -1;
    ask(v, 713, walker, after);
    log("WALKER57 hostile walker=%08x leader=%s %08x leader_faction=%d leader_dead=%d changed=%d faction=%d", walker,
        found ? watch : "none", found ? lead : 0u, theirs, lead_dead, int(ok), after);
    walker = 0;
}
void step(uint32_t area_now, uint32_t visit_now, const char* mod, bool gone, bool dead_player) {
    if (!on || gone || dead_player || !mod || _stricmp(mod, module_name)) return;
    const uint64_t now = GetTickCount64();
    if (seen_visit != visit_now || seen_area != area_now) {
        seen_visit = visit_now;
        seen_area = area_now;
        due = now + delay_ms;
        poll = 0;
        done = false;
        walker = 0;
        return;
    }
    if (now < due || (done && !walker)) return;
    if (!console01_native::qualified()) {
        if (!done) log("WALKER57 refused: console01 pins do not match this exe");
        done = true;
        walker = 0;
        return;
    }
    w::Vm v{};
    if (w::open(v) != w::Open::ok || !kja_sabergui_native::globals_handlers(v)) {
        due = now + 250;
        return;
    } // VM busy: retry
    if (done) {
        follow(v, now);
        return;
    }
    done = true;
    int before = -1;
    if (!kja_sabergui_native::vm_get_number(v, global, before)) {
        log("WALKER57 refused: %s unreadable", global);
        return;
    }
    if (before != 0) {
        uint32_t id = 0;
        if (tagged(v, resref, 0, id)) {
            walker = id;
            grenade_style(v, id);
        }
        log("WALKER57 skip %s=%d (spawned before in this save) walker=%08x", global, before, walker);
        follow(v, now);
        return;
    }
    int flag = -1;
    if (!kja_sabergui_native::vm_set_number(v, global, 1) || !kja_sabergui_native::vm_get_number(v, global, flag) ||
        flag != 1) {
        log("WALKER57 refused: %s reads %d after writing 1 (globalcat.2da without the WALKER57 row?); no spawn", global,
            flag);
        return;
    }
    uint32_t id = 0;
    const bool made = console01_native::spawn(v, resref, point, yaw_deg * float(kja_pose::pi) / 180.f, id);
    int after = -1;
    if (!made) kja_sabergui_native::vm_set_number(v, global, 0);
    kja_sabergui_native::vm_get_number(v, global, after);
    log("WALKER57 spawn module=%s resref=%s point=(%.2f,%.2f,%.2f) yaw=%.1f id=%08x made=%d %s=%d->%d wrote=%d", mod,
        resref, point.x, point.y, point.z, yaw_deg, made ? id : 0u, int(made), global, before, after,
        int(made && after == 1));
    if (made) {
        walker = id;
        grenade_style(v, id);
        follow(v, now);
    }
}
void configure(const wchar_t* ini) {
    on = GetPrivateProfileIntW(L"walker57", L"enabled", 0, ini) != 0; // (v0.2.25): code default off
    log("WALKOFF57 walker57 enabled=%d (v0.2.25 code default 0: the walker waits until it is tuned; [walker57] enabled=1 turns it on)",
        int(on));
    delay_ms = GetPrivateProfileIntW(L"walker57", L"delay_ms", 3000, ini);
    wchar_t b[32]{};
    GetPrivateProfileStringW(L"walker57", L"x", L"519.00", b, 32, ini);
    point.x = float(_wtof(b));
    GetPrivateProfileStringW(L"walker57", L"y", L"238.00", b, 32, ini);
    point.y = float(_wtof(b));
    GetPrivateProfileStringW(L"walker57", L"z", L"107.95", b, 32, ini);
    point.z = float(_wtof(b));
    GetPrivateProfileStringW(L"walker57", L"yaw_deg", L"231.5", b, 32, ini);
    yaw_deg = float(_wtof(b));
    seen_visit = ~0u;
    walker = 0;
    done = false;
}
}

// The AC-PT walker intro before Bao-Dur's mercenary line in 233tel (patch_walkseq57_v001 docstring).
namespace walkseq57 {
namespace w = kja_testkit_native;
bool on = true, test = false;
char module_name[17] = "233tel", global[33] = "KJA_WALKSEQ57", trig[33] = "Hint_Sentry2",
     walker_tag[33] = "kja_acpt_walker";
float bx0 = 470.f, bx1 = 495.f, by0 = 194.7f, by1 = 207.f;
unsigned wait_ms = 4000, start_ms = 2500, cap_ms = 25000, abort_ms = 6000;
uint32_t seen_visit = ~0u, seen_area = 0;
uint64_t poll = 0, started = 0, wait_until = 0, abort_at = 0, trace_at = 0;
int state = -1;
bool south = false;
// StackPopInteger 0x6fd9a0 (as walker57::ask).
bool pop_int(const w::Vm& v, int& out) {
    return reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &out) != 0;
}
// No arguments, one int out: GetIsConversationActive 701, GetPartyMemberCount 126.
bool int_call(const w::Vm& v, int routine, int& out) {
    const int d = w::depth(v);
    bool ok = false;
    out = -1;
    __try {
        ok = w::run(v, routine, 0) >= 0 && pop_int(v, out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    w::restore(v, d);
    return ok && w::depth(v) == d;
}
// GetLocalBoolean(object, 30) 679.
bool local30(const w::Vm& v, uint32_t t, int& out) {
    const int d = w::depth(v);
    bool ok = false;
    out = -1;
    __try {
        ok = w::push_int(v, 30) && w::push_object(v, t) && w::run(v, 679, 2) >= 0 && pop_int(v, out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    w::restore(v, d);
    return ok && w::depth(v) == d;
}
// SetLocalBoolean(object, 30, value) 680.
bool set_local30(const w::Vm& v, uint32_t t, int value) {
    const int d = w::depth(v);
    bool ok = false;
    __try {
        ok = w::push_int(v, value) && w::push_int(v, 30) && w::push_object(v, t) && w::run(v, 680, 3) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    w::restore(v, d);
    return ok && w::depth(v) == d;
}
// ExecuteScript(script, target, -1) 8.
bool exec(const w::Vm& v, const char* script, uint32_t target) {
    const int d = w::depth(v);
    bool ok = false;
    char b[33]{};
    w::ExoStr s{};
    w::copy_name(b, script, s);
    __try {
        ok = w::push_int(v, -1) && w::push_object(v, target) && w::push_string(v, &s) && w::run(v, 8, 3) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    w::restore(v, d);
    return ok;
}
// SetCommandable(TRUE, id) 162.
bool commandable(const w::Vm& v, uint32_t id) {
    const int d = w::depth(v);
    bool ok = false;
    __try {
        ok = w::push_object(v, id) && w::push_int(v, 1) && w::run(v, 162, 2) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    w::restore(v, d);
    return ok && w::depth(v) == d;
}
// GetIsInCombat(id, FALSE) 320.
bool in_combat(const w::Vm& v, uint32_t id, int& out) {
    const int d = w::depth(v);
    bool ok = false;
    out = 0;
    __try {
        ok = w::push_int(v, 0) && w::push_object(v, id) && w::run(v, 320, 2) >= 0 && pop_int(v, out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    w::restore(v, d);
    return ok && w::depth(v) == d;
}
// GetPartyMemberByIndex(i) 577.
bool member(const w::Vm& v, int i, uint32_t& id) {
    const int d = w::depth(v);
    bool ok = false;
    id = w::invalid_object;
    __try {
        ok = w::push_int(v, i) && w::run(v, 577, 1) >= 0 && w::pop_object(v, &id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    w::restore(v, d);
    return ok && w::depth(v) == d && id && id != w::invalid_object;
}
bool fighting(const w::Vm& v, uint32_t pc, uint32_t& who) {
    int c = 0;
    who = 0;
    if (in_combat(v, pc, c) && c == 1) {
        who = pc;
        return true;
    }
    int n = 0;
    if (!int_call(v, 126, n)) return false;
    for (int i = 0; i < n && i < 3; ++i) {
        uint32_t id = 0;
        if (member(v, i, id) && in_combat(v, id, c) && c == 1) {
            who = id;
            return true;
        }
    }
    return false;
}
// Server creature feet +0x94, facing vector +0xa0 (enemy_native_ENEMY01 :79).
bool where(uint32_t id, kja_vec3& p, float& yaw) {
    __try {
        const auto c = nat::creature(id);
        if (!c) return false;
        p = field<kja_vec3>(c, 0x94);
        const kja_vec3 o = field<kja_vec3>(c, 0xa0);
        yaw = std::atan2(o.y, o.x) * 180.f / float(kja_pose::pi);
        if (yaw < 0.f) yaw += 360.f;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return std::isfinite(p.x) && std::isfinite(p.y);
}
bool number(const w::Vm& v, int value) {
    int back = -1;
    return kja_sabergui_native::vm_set_number(v, global, value) &&
           kja_sabergui_native::vm_get_number(v, global, back) && back == value;
}
void handoff(const w::Vm& v, const char* why) {
    int g = -1;
    kja_sabergui_native::vm_get_number(v, global, g);
    if (g == 3 && state == 2) {
        state = 3;
        log("WALKSEQ57 handoff reason=end (kja_ws57_end ran first) checked_by=%s", why);
        return;
    }
    uint32_t wk = 0;
    const bool has = walker57::tagged(v, walker_tag, 0, wk);
    if (has) commandable(v, wk);
    uint32_t t = 0;
    int before = -1, after = -1;
    bool ran = false;
    if (walker57::tagged(v, trig, 0, t)) {
        local30(v, t, before);
        set_local30(v, t, 0);
        ran = exec(v, "tr_hint_sentry2", t);
        local30(v, t, after);
    }
    number(v, 3);
    int g2 = -1;
    kja_sabergui_native::vm_get_number(v, global, g2);
    state = 3;
    log("WALKSEQ57 handoff reason=%s trigger=%08x local30=%d->%d original=%d walker=%08x %s=%d->%d", why, t, before,
        after, int(ran), has ? wk : 0u, global, g, g2);
}
void arm(const w::Vm& v) {
    int g = -1;
    if (!kja_sabergui_native::vm_get_number(v, global, g)) {
        log("WALKSEQ57 refused: %s unreadable", global);
        state = 99;
        return;
    }
    uint32_t t = 0;
    if (!walker57::tagged(v, trig, 0, t)) {
        log("WALKSEQ57 refused: trigger %s not found", trig);
        state = 99;
        return;
    }
    int l30 = -1;
    if (!local30(v, t, l30)) {
        log("WALKSEQ57 refused: %s local 30 unreadable", trig);
        state = 99;
        return;
    }
    if (g == 2 || g == 4) {
        handoff(v, "reload");
        return;
    }
    if (g == 3 && !test) {
        state = 3;
        log("WALKSEQ57 done earlier in this save (%s=3)", global);
        return;
    }
    if (g == 0 && l30 == 1 && !test) {
        number(v, 3);
        state = 3;
        log("WALKSEQ57 skip reason=retail_fired local30=1 %s=0->3", global);
        return;
    }
    if (g == 1 && l30 == 1) {
        state = 1;
        log("WALKSEQ57 armed (save) trigger=%08x", t);
        return;
    }
    if (!number(v, 1)) {
        int back = -1;
        kja_sabergui_native::vm_get_number(v, global, back);
        log("WALKSEQ57 refused: %s reads %d after writing 1 (globalcat.2da without the WALKSEQ57 row?); retail trigger untouched",
            global, back);
        state = 99;
        return;
    }
    int l = -1;
    const bool set = set_local30(v, t, 1);
    local30(v, t, l);
    if (!set || l != 1) {
        number(v, g);
        log("WALKSEQ57 refused: local 30 write failed (reads %d); retail trigger untouched", l);
        state = 99;
        return;
    }
    state = 1;
    log("WALKSEQ57 armed trigger=%08x %s=%d->1 local30=%d->1 test=%d band=(%.1f..%.1f, %.1f..%.1f)", t, global, g, l30,
        int(test), bx0, bx1, by0, by1);
}
void watch(const w::Vm& v, uint64_t now, uint32_t pc) {
    kja_vec3 p{};
    float yaw = 0.f;
    if (!where(pc, p, yaw)) return;
    if (p.y < by0) south = true;
    if (p.y > by1) {
        if (south) handoff(v, "passed");
        return;
    } // arrived from the north: nothing plays until the band (retail parity)
    if (p.x < bx0 || p.x > bx1 || p.y < by0) return;
    uint32_t who = 0;
    if (fighting(v, pc, who)) {
        log("WALKSEQ57 combat at band creature=%08x", who);
        handoff(v, "combat_at_band");
        return;
    }
    uint32_t wk = 0;
    if (!walker57::tagged(v, walker_tag, 0, wk)) {
        if (!wait_until) {
            wait_until = now + wait_ms;
            if (!walker57::done) walker57::due = now;
            log("WALKSEQ57 waiting for the walker spawn (walker57 done=%d) leader=(%.2f,%.2f)", int(walker57::done),
                p.x, p.y);
        }
        if (now > wait_until) handoff(v, "no_walker");
        return;
    }
    int fac = -1, dead = 0;
    walker57::ask(v, 713, wk, fac);
    walker57::ask(v, 140, wk, dead);
    if (dead == 1) {
        handoff(v, "walker_dead");
        return;
    }
    if (fac != 5) {
        handoff(v, "walker_hostile");
        return;
    }
    if (!number(v, 2)) {
        handoff(v, "global");
        return;
    }
    kja_vec3 q{};
    float qy = 0.f;
    where(wk, q, qy);
    const bool ran = exec(v, "kja_ws57_go", pc);
    started = now;
    trace_at = now;
    abort_at = 0;
    state = 2;
    log("WALKSEQ57 start leader=(%.2f,%.2f,%.2f) yaw=%.1f walker=%08x at (%.2f,%.2f,%.2f) yaw=%.1f go=%d test=%d", p.x,
        p.y, p.z, yaw, wk, q.x, q.y, q.z, qy, int(ran), int(test));
}
void play(const w::Vm& v, uint64_t now, uint32_t pc) {
    int g = -1;
    kja_sabergui_native::vm_get_number(v, global, g);
    const unsigned long long ms = static_cast<unsigned long long>(now - started);
    if (g == 3) {
        state = 3;
        log("WALKSEQ57 handoff reason=end ms=%llu (kja_ws57_end ran tr_hint_sentry2)", ms);
        return;
    }
    int active = 0;
    int_call(v, 701, active);
    if (test && now >= trace_at) {
        trace_at = now + 1000;
        uint32_t wk = 0;
        kja_vec3 q{};
        float qy = 0.f;
        if (walker57::tagged(v, walker_tag, 0, wk) && where(wk, q, qy))
            log("WALKSEQ57 trace t_ms=%llu walker=(%.2f,%.2f,%.2f) yaw=%.1f conversation=%d %s=%d", ms, q.x, q.y, q.z,
                qy, active, global, g);
    }
    if (active != 1 && now > started + start_ms) {
        handoff(v, g == 4 ? "combat" : "no_conversation");
        return;
    }
    uint32_t who = 0;
    if (g == 2 && fighting(v, pc, who)) {
        number(v, 4);
        abort_at = now;
        log("WALKSEQ57 abort combat creature=%08x ms=%llu", who, ms);
        return;
    }
    if (g == 2 && now > started + cap_ms) {
        number(v, 4);
        abort_at = now;
        log("WALKSEQ57 abort cap ms=%llu", ms);
        return;
    }
    if (g == 4 && abort_at && now > abort_at + abort_ms) handoff(v, "abort_timeout");
}
void step(uint32_t area_now, uint32_t visit_now, const char* mod, bool gone, bool dead_player, uint32_t pc) {
    if (!on || gone || dead_player || !mod || _stricmp(mod, module_name)) return;
    const uint64_t now = GetTickCount64();
    if (seen_visit != visit_now || seen_area != area_now) {
        seen_visit = visit_now;
        seen_area = area_now;
        state = -1;
        poll = 0;
        wait_until = 0;
        started = 0;
        abort_at = 0;
        south = false;
        return;
    }
    if (state == 3 || state == 99 || now < poll) return;
    poll = now + (state == 2 ? 250 : 100);
    if (!console01_native::qualified()) {
        log("WALKSEQ57 refused: console01 pins do not match this exe");
        state = 99;
        return;
    }
    w::Vm v{};
    if (w::open(v) != w::Open::ok || !kja_sabergui_native::globals_handlers(v)) {
        poll = now + 50;
        return;
    } // VM busy: retry
    if (state == -1)
        arm(v);
    else if (state == 1)
        watch(v, now, pc);
    else if (state == 2)
        play(v, now, pc);
}
void configure(const wchar_t* ini) {
    on = GetPrivateProfileIntW(L"walkseq57", L"enabled", 0, ini) != 0; // (v0.2.25): code default off
    log("WALKOFF57 walkseq57 enabled=%d (v0.2.25 code default 0; [walkseq57] enabled=1 turns it on)", int(on));
    test = GetPrivateProfileIntW(L"walkseq57", L"test", 0, ini) != 0;
    wait_ms = GetPrivateProfileIntW(L"walkseq57", L"wait_ms", 4000, ini);
    start_ms = GetPrivateProfileIntW(L"walkseq57", L"start_ms", 2500, ini);
    cap_ms = GetPrivateProfileIntW(L"walkseq57", L"cap_ms", 25000, ini);
    abort_ms = GetPrivateProfileIntW(L"walkseq57", L"abort_ms", 6000, ini);
    wchar_t b[32]{};
    GetPrivateProfileStringW(L"walkseq57", L"x0", L"470.0", b, 32, ini);
    bx0 = float(_wtof(b));
    GetPrivateProfileStringW(L"walkseq57", L"x1", L"495.0", b, 32, ini);
    bx1 = float(_wtof(b));
    GetPrivateProfileStringW(L"walkseq57", L"y0", L"194.7", b, 32, ini);
    by0 = float(_wtof(b));
    GetPrivateProfileStringW(L"walkseq57", L"y1", L"207.0", b, 32, ini);
    by1 = float(_wtof(b));
    seen_visit = ~0u;
    state = -1;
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
    walker57::step(area, visit, module, worldGone, playerDead);          // The 233tel walker, both modes
    walkseq57::step(area, visit, module, worldGone, playerDead, player); // The walker intro before Bao-Dur's line
    rocket57bStep();                                                     // The arrival rocket's damage
    const auto route = nativeClassicOwner();
    const bool configured = !fault && bhgear02_host::enabled && !bhgear02_host::fault && kja_calo_host::betaEnabled &&
                            kja_item_runtime::original && !kja_item_runtime::faulted;
    const bool paused = configured && route == bhclassic181::Owner::paused;
    live = configured && route == bhclassic181::Owner::native;
    classicClock.step(GetTickCount64(), configured ? route : bhclassic181::Owner::unavailable);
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
            if (entry.cast.ability && !entry.cast.committed) entry.cast.deadline = 0;
        if (playerJetCast.actor && !playerJetCast.paid) playerJetCast.cancelled = true;
    }
    __try {
        tickClassicFlights(now, !worldGone);
        tick_pulls(now);
        tick_bursts(now);
        hkcycle57c::poll(now);
        if (playerJetCast.actor &&
            (nat::creature(playerJetCast.actor) != playerJetCast.source || !nat::queued(playerJetCast.source, 0x2e)))
            playerJetCast = {};
        for (auto& entry : actors)
            if (entry.cast.ability && (!live || now > entry.cast.deadline) &&
                (nat::creature(entry.cast.actor) != entry.source ||
                 (!nat::queued(entry.source, 0x2e) && !nat::queued(entry.source, 0x3f))))
                entry.cast.ability = 0;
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
    kja_bhfx_wrist::enabled = GetPrivateProfileIntW(L"bhfxpull03", L"fitted_wrist", 0, ini) & 7u;
    enabled = GetPrivateProfileIntW(L"bhabilclass02", L"classic", 0, ini) == 1;
    hkcycle57c::on = GetPrivateProfileIntW(L"hkcycle57c", L"enabled", 1, ini) != 0;
    rocket57bOn = GetPrivateProfileIntW(L"bhabilclass02", L"rocket57b", 1, ini) != 0;
    rocket57b = {};
    rocket57bTold = false;
    walker57::configure(ini);
    walkseq57::configure(ini);
    if (enabled) kja_item_runtime::bhabil_classic_dispatch = dispatch;
}
}
