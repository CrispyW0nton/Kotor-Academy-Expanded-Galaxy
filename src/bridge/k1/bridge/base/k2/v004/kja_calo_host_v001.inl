// Included after HOLSTER13S1/MDJET13S1. Only the exact final-fight grant can arm it.
#include "bhkitbeta_roster_v001.h"
#include "bobaflight139_policy_v001.h"
#include "kja_calo_wire_v001.h"
#include "hunteraim03_wire_v001.h"
#include "stun294_wire.h"
#include "dual_policy_v001.h"
#include "dual_clip_v001.h"
#include "wristair163_wire_v001.h"
#include "hunteraim03_solver_v001.h"
#include "forcefix05_contract_v001.h"
#include "forcefix06_rocket_contract_v001.h"
namespace hunterav162_host {
void captureNpc(unsigned, uintptr_t, uint32_t);
}
namespace kja_calo_host {
inline void captureJetNozzles(unsigned index, uintptr_t gob, uint32_t frame) {
    hunterav162_host::captureNpc(index, gob, frame);
}
namespace hc = kja_holster01;
namespace hn = kja_holster01_native;
namespace nat = kja_enemy_native;
static_assert(KJA_NPC_SLOTS == kja_calo::Slots, "Calo owner slots changed");
kja_calo::Channel channel;
constexpr hc::TRS packFit{{0, -.101, .162}, {1, 0, 0, 0}};

// Visual continuity follows equipment and the native body across JA owner changes.
struct PackDisplayKey {
    uint32_t actor = 0, area = 0, visit = 0, beltId = 0;
    uintptr_t creature = 0, belt = 0, body = 0, scene = 0;

    bool valid() const { return actor && area && beltId && creature && belt && body && scene; }
    bool same(const PackDisplayKey& key) const {
        return valid() && key.valid() && actor == key.actor && area == key.area && visit == key.visit &&
               beltId == key.beltId && creature == key.creature && belt == key.belt && body == key.body &&
               scene == key.scene;
    }
};

struct CombatFit;
struct Pack {
    hn::IO io;
    const CombatFit* fit = nullptr;
    hc::TRS mount = packFit;
    hc::Registry<hn::IO> registry;
    kja_calo::Key key{}, wristDebitKey{};
    PackDisplayKey display{};
    int combatSlot = -1;
    bool displayOnly = false;
    packstall241::Body identity{};
    uint32_t area = 0, gear = 0;
    uintptr_t body = 0;
    uint32_t cueAck = 0, kitCueAck = 0, kitImpactAck = 0, pullAck = 0, pullCue = 0;
    kja_bhfxpull::BurstPermit burst{};
    kja_forcefix06::RocketPermit rocketPermit{};
    kja_vec3 lastFeet{};
    uint32_t lastCue = 0;
    uint32_t wristTellCue = 0, wristTellItem = 0, wristDebitCue = 0, paidWrist = 0;
    uint32_t paidWristTarget = 0, paidWristGeneration = 0, paidWristAttack = 0;
    uint64_t wristTellAt = 0;
    bool thrust = false, refused = false, calonord = false;
    bool packProbed = false, packSkinned = false, packReady = false;
    bool packNeedsAnchor = false, packWaiting = false, packPartsVerified = false;
    unsigned packEvents = 0;
    Pack() : registry(io) {}
};
struct PackStore {
    Pack entries[kja_calo::Slots * 2];
    Pack vacancy[kja_calo::Slots];
    Pack* slots[kja_calo::Slots]{};
    Pack& operator[](unsigned i) { return slots[i] ? *slots[i] : vacancy[i]; }
};
PackStore packs;

bool soundRaw(const char* name, kja_vec3 feet) {
    __try {
        return kja_vfx_native::sound(name, feet, 15);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool sound(const char* name, kja_vec3 feet) {
    packstall241::WorkScope timing(packstall241::hunter_sound);
    return soundRaw(name, feet);
}

uintptr_t packResourceManager() {
    __try {
        return kja_chargen5::at<uintptr_t>(kja_chargen5::va(kja_chargen5::addr::resman));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

uintptr_t packSceneOf(uintptr_t gob) {
    if (!gob) return 0;
    __try {
        return *reinterpret_cast<const uintptr_t*>(gob + 0x94);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

packstall241::Body packBody(uintptr_t body) {
    if (!hn::body_ok(body)) return {};
    const auto root = hn::root(body);
    return {root.gob, root.model, root.part, root.node, packSceneOf(body)};
}

// Only used when a live body graph changed in place. The attachment must be on the replacement graph's exact named Part
// before we adopt it or detach it.
bool samePackAnchor(uintptr_t body, uintptr_t child, const char* hook) {
    if (!hn::guard()) return false;
    __try {
        const auto part = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, const char*)>(0x4587f0)(body, hook);
        const auto link = *reinterpret_cast<const uintptr_t*>(child + 0x1b4);
        return part && link && *reinterpret_cast<const uintptr_t*>(link + 0x10) == child &&
               *reinterpret_cast<const uintptr_t*>(link + 0x14) == body &&
               *reinterpret_cast<const uintptr_t*>(link + 0x18) == part;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

#include "hunterpack151_binding_v001.inl"

bool current(const Pack& p) {
    if (!p.body || mdjet13s1::body_now(p.key.id) != p.body) return false;
    return packBody(p.body).same(p.identity);
}

void setThrust(Pack& p, bool thrust) {
    if (p.thrust == thrust) return;
    p.thrust = thrust;
    const bool played =
        control.combat_mode == KJA_COMBAT_CLASSIC && sound(thrust ? "mgs_basethrust03" : "mgs_turbdwn02", p.lastFeet);
    log("K1BOSS02 caloJetThrust=%u id=%08x gen=%u epoch=%u cue=%u", unsigned(thrust), p.key.id, p.key.generation,
        p.key.epoch, p.lastCue);
    if (p.calonord)
        log("CALOFIX01 ability=jetpack id=%08x gen=%u epoch=%u cue=%u stage=%s sound=%d", p.key.id, p.key.generation,
            p.key.epoch, p.lastCue, thrust ? "thrust_on" : "thrust_off", int(played));
}

void resetPackCombat(Pack& p) {
    p.cueAck = 0;
    p.rocketPermit.retire();
    p.burst = {};
    p.calonord = false;
    p.lastCue = p.kitCueAck = p.kitImpactAck = p.pullAck = p.pullCue = 0;
    p.wristTellCue = p.wristTellItem = p.paidWrist = 0;
    p.paidWristTarget = p.paidWristGeneration = p.paidWristAttack = 0;
    p.wristTellAt = 0;
}

void clear(Pack& p, bool world, const char* reason = "owner_or_equipment") {
    if (world && current(p)) {
        setThrust(p, false);
        releasePack(p, true, reason);
    } else {
        releasePack(p, false, world ? "live_body_unavailable" : "world_or_fault");
    }
    resetPackCombat(p);
    p.packProbed = false;
    p.packEvents = 0;
    p.fit = nullptr;
    p.mount = packFit;
    p.body = 0;
    p.identity = {};
    p.key = {};
    p.display = {};
    p.displayOnly = false;
    p.lastFeet = {};
    p.refused = p.thrust = false;
    p.area = p.gear = 0;
}

bool admitted(kja_enemy::Runtime& rt, unsigned i) {
    if (!rt.live() || !rt.k1_campaign() || !rt.in.requested || !rt.in.action || rt.in.loading || rt.in.scripted ||
        !native_enabled || !hn::guard() || !rt.in.pose)
        return false;
    const auto& s = rt.slot[i];
    return rt.owner.slot[i].state == KJA_NPC_OWNED && s.active_echo && rt.peer_fresh && !s.transform_only &&
           s.grant.hp > 0 && !_stricmp(s.grant.npc_type, kja_k1boss::CaloCarrier);
}

#include "hkai01_rocket_host_v001.inl"
#include "bhkitbeta_host_v001.inl"

#include "bhabilclass02_flight_host_v002.inl"
#include "hunterpack_display_v001.inl"

#include "hunteraim03_host_v001.inl"

bool hunterPayNamedWrist(kja_enemy::Runtime& rt, Pack& p, const kja_npc_grant& g, const kja_calo::Status& status,
                         const kja_bhkitbeta::MoveRule* rule, bool hookLeft) {
    using namespace kja_bhkitbeta;
    if (!rule || (p.wristDebitKey.same(status.key) && p.wristDebitCue == status.kitTell) ||
        !betaTarget(rt, g.object_id, status.kitTarget, status.kitTargetGen, rule))
        return false;
    const auto device = betaFinite(rt, g.object_id, rule->ability, hookLeft);
    if (!device.uses) return false;
    if (p.wristTellCue != status.kitTell) {
        if (!sound(rule->ability == rocket ? "k18_click" : "mgs_turbdwn02", p.lastFeet)) return false;
        p.wristTellCue = status.kitTell;
        p.wristTellItem = device.id;
        p.wristTellAt = rt.ms();
        return false;
    }
    if (p.wristTellItem != device.id || rt.ms() - p.wristTellAt < rule->tellMs) return false;
    p.wristDebitKey = status.key;
    p.wristDebitCue = status.kitTell;
    uint16_t left = 0;
    const bool paid = betaPay(rt, g.object_id, device, left);
    log("HUNTERNATIVE146 wrist_payment id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u item=%08x slot=%u spell=%u before=%u after=%u paid=%d",
        g.object_id, g.generation, g.owner_epoch, status.kitTell, status.kitTarget, status.kitTargetGen, device.id,
        device.slot, device.spell, unsigned(device.uses), unsigned(left), int(paid));
    if (!paid) return false;
    p.paidWrist = status.kitTell;
    p.paidWristTarget = status.kitTarget;
    p.paidWristGeneration = status.kitTargetGen;
    p.paidWristAttack = status.kitAttack;
    return true;
}

#include "stun294_host.inl"

// Wherever a Calo Nord body is on screen (scenes, talks, Classic) and no fight owns his pack, he wears the idle one.
Pack caloPacks355[2];
uint64_t caloSearch355 = 0;

void caloFrame355(bool world) {
    const CombatFit* fit = nullptr;
    for (const auto& row : combatFits)
        if (row.tag[0] && row.profile == 3 && (row.abilities & fitFlight) && !_stricmp(row.body, "n_calonord")) {
            fit = &row;
            break;
        }
    const bool allowed = world && fit && native_enabled && betaEnabled && bhgear02_host::profile == 3 && hn::guard();
    for (auto& p : caloPacks355) {
        if (!p.body) continue;
        bool fighting = false;
        for (auto& e : packs.entries) fighting |= e.body == p.body;
        const bool live = world && current(p);
        if (!allowed || fighting || !live) {
            clear(p, live, "calopack355");
            continue;
        }
        bindPack(p, packSocket(*fit), fit->idle, fit->thrust, false);
    }
    const auto now = GetTickCount64();
    if (!allowed || now < caloSearch355) return;
    caloSearch355 = now + 300;
    kja_testkit_native::Vm vm{};
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok) return;
    static const char* const tags[] = {"Calo082",          "Calo081",        "Calo031",          "Calo032",
                                       "stunt12_calonord", "bp_calo_ambush", "bp_calo_ambush_2", "kas_calo",
                                       "kor_calo",         "CaloNord",       "tm02_calo"};
    for (const auto* tag : tags) {
        uint32_t id = 0;
        if (!devcon_native::tag_object(vm, tag, id)) continue;
        const auto creature = nat::creature(id);
        if (!creature || kja_dm01_k2::appearance_row(creature) != 13) continue;
        const auto body = packBody(mdjet13s1::body_now(id));
        char model[33]{};
        if (!body.valid() || !hn::model_name(body.gob, model) || _stricmp(model, fit->body)) continue;
        bool known = false;
        for (auto& e : packs.entries) known |= e.body == body.gob;
        for (auto& p : caloPacks355) known |= p.body == body.gob;
        if (known) continue;
        for (auto& p : caloPacks355) {
            if (p.body) continue;
            p.key = {};
            p.key.id = id;
            p.key.epoch = 1;
            p.fit = fit;
            p.mount = fit->mount;
            rebuildPackBody(p, body);
            const bool bound = bindPack(p, packSocket(*fit), fit->idle, fit->thrust, false);
            log("CALOPACK355 tag=%s actor=%08x model=%s bound=%d", tag, id, model, int(bound));
            break;
        }
    }
}

bool compbh50Enabled = true;
unsigned compbh51MinMs = 6500, compbh51MaxMs = 9500, compbh51HoverMs = 1800;

unsigned compbh51Delay(uint32_t id, uint32_t cue, uint32_t salt) {
    const uint32_t mix = (id * 2654435761u) ^ (cue * 2246822519u) ^ salt;
    return compbh51MinMs + mix % (compbh51MaxMs - compbh51MinMs + 1u);
}
struct Compbh50Lease {
    kja_calo::Key key{};
    uint64_t nextAt = 0, expires = 0, flightUntil = 0;
    uint32_t gear = ~0u, rejected = ~0u, belt = 0;
    uint32_t shot = 0, attack = 0, target = 0, targetGen = 0, impact = 0;
    uint32_t flight = 0, flightBelt = 0, denied = 0;
    bool sweep = false, flightCommitted = false;
    bool paid = false, path = false;
};
Compbh50Lease compbh50Leases[kja_calo::Slots]{};

bool compbh50Party(const kja_npc_grant& grant) {
    return kja_companion::ally(grant) && !kja_tame_native::member(grant.object_id) &&
           kja_companion_native::member(grant.object_id);
}

struct Compbh50Device {
    uint32_t id = 0, property = 0, spell = 0;
    uint16_t uses = 0;
    bool renewable = false, right = false;
};

Compbh50Device compbh50Device(kja_enemy::Runtime& rt, uintptr_t body, uint32_t attack) {
    __try {
        constexpr auto flame = bhwire::Flame;
        constexpr auto rocket = bhwire::Rocket;
        const auto kind = attack == kja_calo::Flame    ? flame
                          : attack == kja_calo::Rocket ? rocket
                          : attack == kja_calo::Bolt   ? bhwire::Bolt
                                                       : 116u;
        const auto item =
            attack == kja_calo::Stun ? bhgear02_host::stunItem361(body) : bhgear02_host::calokit01Worn(body, kind);
        if (!item) return {};
        const int index = bhgear02_host::wristProperty355(item, kind);
        if (index < 0) return {};
        const auto prop = rt.ek04_item_property(item, index);
        if (!prop || !nat::field<uint8_t>(prop, 12)) return {};
        const auto id = nat::field<uint32_t>(item, 0x14);
        if (!id || id == nat::OBJECT_INVALID) return {};
        const auto spell = nat::field<uint16_t>(prop, 2);
        const auto cost = nat::field<uint16_t>(prop, 6);
        const bool all = bhgear02_host::allInOne355(item);
        const bool renewable = all || cost == 7 || cost == 13;
        uint16_t uses = 0;
        if (!renewable && !rt.hk_flame_uses({id, uint32_t(index), spell, true}, uses)) return {};
        return {id,   uint32_t(index), spell,
                uses, renewable,       attack == kja_calo::Rocket || attack == kja_calo::Bolt || all};
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
}

bool compbh50Pay(kja_enemy::Runtime& rt, uint32_t actor, const Compbh50Device& item) {
    if (item.renewable) return true;
    __try {
        kja_item_native::consume({actor, rt.area, item.id, item.property, item.spell, 0, kja_items::Self});
        uint16_t after = 0;
        return rt.hk_flame_uses({item.id, item.property, item.spell, true}, after) && after + 1 == item.uses;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

const char* compbh50Target(kja_enemy::Runtime& rt, uint32_t actor, uint32_t target, uint32_t generation,
                           const kja_calo::Compbh50Rule* rule, bool impact = false) {
    const auto* proxy = kja_npc_core::snapshot_entity(rt.combat_context, target);
    const uint32_t ownedGeneration = rt.generation(target);
    const bool liveProxy = proxy && kja_cb::valid(*proxy) && proxy->generation == generation;
    const bool liveTarget = ownedGeneration ? ownedGeneration == generation : liveProxy;
    if (!generation || !liveTarget ||
        !companionkit181::enemy_target(actor, rt.player, target,
                                       kja_companion_native::member(target) || kja_tame_native::member(target),
                                       nat::is_enemy(target, actor)))
        return "hostility_or_generation";

    // Both kinematic proxies and owned bodies use the current CB01 target position when available. An active combat
    // proxy can have a KOTOR HP floor. Flight and direct rocket hits preserve that native protection.
    const bool hpFloorAllowed = liveProxy && !ownedGeneration && (!rule || rule->attack == kja_calo::Rocket);
    if (const char* why = betaTargetSceneIssue(rt, actor, target, generation, nullptr, false,
                                               hpFloorAllowed) /* K1 signature: no plotFlame */)
        return why;
    kja_e08::Context context{};
    if (!rt.device_context08(actor, target, nullptr, context)) return "native_context";
    nat::Facts source{}, victim{};
    if (!nat::facts(actor, source, false) || !nat::facts(target, victim, false)) return "native_context";
    const auto targetFeet = liveProxy && !ownedGeneration ? proxy->feet : victim.feet;
    const float dx = source.feet.x - targetFeet.x, dy = source.feet.y - targetFeet.y, dz = source.feet.z - targetFeet.z;
    const float range = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (!std::isfinite(range) || nat::faulted) return "native_context";
    if (!rule) return range <= 26.f ? nullptr : "range";
    if ((!impact || rule->attack != kja_calo::Rocket) && (range < rule->minM || range > rule->maxM)) return "range";
    if (rule->attack == kja_calo::Rocket) {
        nat::Facts leader{};
        if (!nat::facts(rt.player, leader, false) || leader.area != rt.area) return "native_context";
        const float dx = leader.feet.x - targetFeet.x, dy = leader.feet.y - targetFeet.y,
                    dz = leader.feet.z - targetFeet.z;
        const float radius = float(rt.nm_cfg.blast_cm) * .01f;
        if (dx * dx + dy * dy + dz * dz <= radius * radius || !rt.nm_friends(actor, target, targetFeet))
            return "ally_sweep";
    }
    return nullptr;
}

bool compbh50Walk(uint32_t actor, const kja_vec3& start, const kja_calo::HitWindow& route) {
    using namespace kja_calo;
    if (route.attack != compbh50Route || route.count != 2 || !kja_cb::finite(start)) return false;
    const kja_vec3 end{compbh50Float(route.targets[0].id), compbh50Float(route.targets[0].generation),
                       compbh50Float(route.targets[1].id)};
    if (!kja_cb::finite(end)) return false;
    const float dx = end.x - start.x, dy = end.y - start.y, dz = end.z - start.z;
    const float distance = std::hypot(dx, dy);
    if (!(distance <= compbh50RouteMaxM + .25f && std::fabs(dz) <= .65f)) return false;
    const int steps = std::max(1, int(std::ceil(distance / .35f)));
    for (int n = 0; n <= steps; ++n) {
        const float f = float(n) / float(steps);
        const kja_vec3 at{start.x + f * dx, start.y + f * dy, start.z + f * dz};
        float z = 0.f;
        if (!nat::walk_height(actor, at, z) || std::fabs(z - at.z) > (n == steps ? .18f : .65f)) return false;
    }
    return true;
}

bool compbh50Settle(kja_enemy::Runtime& rt, uint32_t source, uint32_t target, uint32_t attack, uint32_t cue) {
    if (attack != kja_calo::Stun)
        return calokit01_native::nativeImpact(source, target, rt.area, static_cast<calokit01_native::Attack>(attack),
                                              false, nullptr, cue);
    hk160vm::Vm vm{};
    int save = -1;
    bool applied = false;
    return hk160VmReady(vm) && hk160StunEffect(vm, source, target, 15, save, applied, 3.f) && applied;
}

void compbh50Frame(kja_enemy::Runtime& rt, unsigned i, bool action, uint64_t stamp, uint64_t frequency,
                   kja_calo::Host& host) {
    using namespace kja_calo;
    const auto& s = rt.slot[i];
    const auto& g = s.grant;
    const Key key{rt.out.host_epoch, g.object_id, g.generation, g.owner_epoch};
    auto& l = compbh50Leases[i];
    if (!l.key.same(key)) {
        l = {};
        l.key = key;
    }
    const auto body = nat::creature(key.id);
    if (!compbh50Enabled || !action || control.combat_mode != KJA_COMBAT_ACTION || !bhgear02_host::enabled ||
        bhgear02_host::fault || !rt.live() || !rt.in.pose || !s.active_echo || s.transform_only || g.hp <= 0 ||
        key.id == rt.player || rt.owner.slot[i].state != KJA_NPC_OWNED || !betaActorSafe(rt, key.id, body) ||
        kja_stun::held(s.effects.mask) || (s.status.flags & (KJA_NPC_S_KNOCKDOWN | KJA_NPC_S_HELD))) {
        l.paid = false;
        l.path = false;
        return;
    }
    kja_npc_grant seat{};
    rt.owner.publish(i, seat);
    if (!rt.peer_fresh || rt.owner.disabled || seat.owner_epoch != key.epoch ||
        !kja_enemy_ownership::peer_live(rt.peer, rt.seat_session02, key.host, stamp, frequency) ||
        !kja_enemy_ownership::seat_live(seat, s.status, key.id, key.generation, stamp, frequency)) {
        l.paid = false;
        l.path = false;
        return;
    }

    bhgear02_host::Worn worn{};
    if (!bhgear02_host::sample(key.id, rt.area, worn, true, true)) {
        l.paid = false;
        l.path = false;
        return;
    }
    uint32_t mask = worn.belt == 1 && worn.beltItem && worn.beltItem != nat::OBJECT_INVALID ? 32u : 0u;
    Compbh50Device devices[4]{};
    for (unsigned n = 0; n < 4; ++n) {
        const auto& rule = compbh50Rules[n];
        if ((rule.attack == Flame && worn.left != bhwire::Flame) ||
            (rule.attack == Rocket && worn.right != bhwire::Rocket) ||
            (rule.attack == Bolt && worn.right != bhwire::Bolt))
            continue;
        auto& item = devices[n];
        item = compbh50Device(rt, body, rule.attack);
        if (item.id && (item.renewable || item.uses)) mask |= rule.bit;
        if (item.right && rule.attack == Flame) host.pad |= 1u;
        if (item.right && rule.attack == Stun) host.pad |= 2u;
    }
    if (mask != l.gear || worn.rejected != l.rejected || worn.beltItem != l.belt) {
        log("COMPBH51 admit loadout id=%08x gen=%u epoch=%u left=%lu right=%lu belt=%lu mask=%x feat_missing=%lu",
            key.id, key.generation, key.epoch, worn.left, worn.right, worn.belt, mask, worn.rejected);
        l.gear = mask;
        l.rejected = worn.rejected;
        l.belt = worn.beltItem;
    }
    if (!channel.data && !channel.open(true)) return;
    host.key = key;
    const auto now = rt.ms();
    if (now > l.expires) l.paid = false;
    host.pad |= compbh51HoverMs << 16;
    if (now < l.nextAt) host.pad |= compbh51Cooling;
    if (l.sweep) host.pad |= compbh51Sweep;
    host.pullAck = l.denied;
    const auto* paid = l.paid ? compbh50Rule(l.attack) : nullptr;
    const auto visibleMask = mask | (paid ? paid->bit : 0u);
    host.ready = kja_bhkitbeta::ready(visibleMask) | compbh50Permit | (visibleMask & compbh50Stun);
    host.kitImpactAck = l.impact;
    if (!(mask & 32u) || l.flightBelt != worn.beltItem || now > l.flightUntil) l.path = false;
    if (l.path) host.cueAck = l.flight;
    if (!l.paid && !mask) return;

    Status peer{};
    if (!read(channel.data->ja[i], peer) || !peer.key.same(key) || !fresh(peer.qpc, stamp, frequency) ||
        !s.status.qpc || peer.qpc < s.status.qpc)
        return;
    const auto& hit = peer.kitHit;
    if (peer.kitAttack == Hover) {
        if (!peer.kitTell) return;
        if (l.flight != peer.kitTell) {
            l.flight = peer.kitTell;
            l.flightBelt = worn.beltItem;
            l.path = false;
            l.flightCommitted = false;
            const char* why = !(mask & 32u)                          ? "belt"
                              : !(s.status.flags & KJA_NPC_S_GROUND) ? "airborne"
                              : now < l.nextAt || l.paid
                                  ? "cooldown"
                                  : compbh50Target(rt, key.id, peer.action, peer.caloJetThrust, nullptr);
            if (!why && !compbh50Walk(key.id, s.feet, hit)) why = "native_walkmesh";
            l.path = !why;
            if (why)
                log("COMPBH51 decision id=%08x cue=%u action=flight reason=%s", key.id, l.flight, why);
            else {
                l.flightUntil = now + compbh51FlightCruiseMs + 3600u;
                log("COMPBH51 decision id=%08x gen=%u epoch=%u cue=%u action=flight target=%08x reason=route_admitted",
                    key.id, key.generation, key.epoch, l.flight, peer.action);
            }
        }
        if (l.path && !l.flightCommitted && (peer.pad & 1u) && bobaflight139::flightCue(peer.pad) == l.flight) {
            l.flightCommitted = true;
            const unsigned delay = compbh51Delay(key.id, l.flight, 0x51u);
            l.nextAt = now + delay;
            host.pad |= compbh51Cooling;
            log("COMPBH51 cadence id=%08x gen=%u epoch=%u cue=%u action=flight cooldown_ms=%u", key.id, key.generation,
                key.epoch, l.flight, delay);
        }
        host.cueAck = l.path ? l.flight : 0;
        return;
    }

    if (hit.stamp && hit.stamp != l.impact) {
        host.kitImpactAck = l.impact = hit.stamp;
        const auto* rule = compbh50Rule(hit.attack);
        const bool current = l.paid && rule && peer.cue == l.shot && hit.attack == l.attack && hit.count == 1 &&
                             hit.targets[0].id == l.target && hit.targets[0].generation == l.targetGen;
        l.paid = false;
        const char* why = current ? compbh50Target(rt, key.id, l.target, l.targetGen, rule, true) : "contact_or_ticket";
        if (why)
            log("COMPBH51 decision id=%08x cue=%u action=impact reason=%s", key.id, peer.cue, why);
        else {
            const bool applied = compbh50Settle(rt, key.id, l.target, hit.attack, l.shot);
            log("COMPBH51 decision id=%08x gen=%u epoch=%u cue=%u action=impact reason=native_settle attack=%u target=%08x target_gen=%u applied=%d",
                key.id, key.generation, key.epoch, l.shot, hit.attack, l.target, l.targetGen, int(applied));
        }
        return;
    }
    const auto* rule = compbh50Rule(peer.kitAttack);
    if (!rule || !peer.kitTell) return;
    if (l.shot != peer.kitTell) {
        l.shot = peer.kitTell;
        l.paid = false;
        l.denied = 0;
        l.sweep = false;
        host.pullAck = 0;
        host.pad &= ~compbh51Sweep;
        const auto& item = devices[rule - compbh50Rules];
        const char* why = !(mask & rule->bit) ? "worn_or_empty"
                          : now < l.nextAt    ? "cooldown"
                          : rt.nm_slot >= 0 || rt.devices08.pending.active
                              ? "item_reservation"
                              : compbh50Target(rt, key.id, peer.action, peer.caloJetThrust, rule);
        if (!why && !compbh50Pay(rt, key.id, item)) why = "native_debit";
        if (why) {
            host.pullAck = l.denied = l.shot;
            l.sweep = std::strcmp(why, "ally_sweep") == 0;
            if (l.sweep) host.pad |= compbh51Sweep;
            log("COMPBH51 decision id=%08x cue=%u action=wrist attack=%u target=%08x reason=%s", key.id, l.shot,
                rule->attack, peer.action, why);
        } else {
            l.paid = true;
            l.attack = rule->attack;
            l.target = peer.action;
            l.targetGen = peer.caloJetThrust;
            const unsigned delay = compbh51Delay(key.id, l.shot, 0xb1u);
            l.expires = now + 3000;
            l.nextAt = now + delay;
            host.pad |= compbh51Cooling;
            log("COMPBH51 decision id=%08x gen=%u epoch=%u cue=%u action=wrist reason=paid item=%08x property=%u attack=%u target=%08x renewable=%d cooldown_ms=%u",
                key.id, key.generation, key.epoch, l.shot, item.id, item.property, l.attack, l.target,
                int(item.renewable), delay);
        }
    }
    if (l.paid && l.attack == peer.kitAttack && l.target == peer.action && l.targetGen == peer.caloJetThrust)
        host.kitCueAck = l.shot;
}

void frame(bool loading, bool noWorld) {
    if (GetCurrentThreadId() != game_thread) return;
    auto& rt = kja_enemy::runtime;
    const auto scene = kja_script::read();
    const bool world = !loading && !noWorld && !scene.loading && !scene.no_world && !scene.fault;
    packResourceScope(world, rt.out.host_epoch, rt.area);
    calokit01_native::flame_tick(rt.area, rt.out.host_epoch,
                                 world && !scene.pause && kja_script::reason(scene, true) == KJA_SCRIPT_NONE,
                                 control.combat_mode == KJA_COMBAT_CLASSIC);
    const auto stamp = kja::now(), frequency = kja::frequency();

    const bool action = world && !scene.pause && rt.in.requested && rt.in.action && !rt.in.loading && !rt.in.paused &&
                        !rt.in.gui && rt.in.focus && !rt.in.scripted;
    const CombatFit* fits[kja_calo::Slots]{};
    for (unsigned i = 0; i < kja_calo::Slots; ++i)
        if (action && !kja_hkai01::tagged(rt.slot[i].grant.reserved[2])) fits[i] = combatFit(rt, i);
    beginPackFrame(rt, world);
    for (unsigned i = 0; i < kja_calo::Slots; ++i) {
        kja_calo::Host host{};
        host.qpc = stamp;
        if (kja_hkai01::tagged(rt.slot[i].grant.reserved[2])) {
            beam294::frame(rt, i, host, false, world, stamp, frequency);
            mountedWrist::enroll(rt, i, false);
            hkRocketFrame(rt, i, action, stamp, frequency, host);
            if (channel.data) kja_calo::write(channel.data->host[i], host);
            continue;
        }
        hkRockets[i] = {};
        const auto* fit = fits[i];
        const auto key = fit ? displayEvidence(rt, rt.slot[i].grant.object_id) : PackDisplayKey{};
        auto* p = selectPack(i, fit, key);
        using packstall241::Disposition;
        const auto disposition = p ? genericPack(rt, i, *fit, *p, stamp, frequency, host) : Disposition::absent;
        const bool ready = disposition == Disposition::ready;
        if (p && disposition == Disposition::absent) clear(*p, world && current(*p));
        if (compbh50Party(rt.slot[i].grant)) {
            const bool companionAction = action && kja_script::reason(scene, true) == KJA_SCRIPT_NONE;
            host = {};
            host.qpc = stamp;
            mountedWrist::enroll(rt, i, false);
            compbh50Frame(rt, i, companionAction, stamp, frequency, host);
            if (p) markPackReady(*p, ready && (host.ready & 32u));
            if (channel.data) kja_calo::write(channel.data->host[i], host);
            continue;
        }
        hunterFrame(rt, i, fit, action, stamp, frequency);
        betaFrame(rt, i, action, stamp, frequency, host,
                  fit ? fitGear(*fit, rt.slot[i].grant.object_id, rt.area, ready) : 0u, fit);
        const bool beamAllowed = action && ready && fit && native_enabled && control.combat_mode == KJA_COMBAT_ACTION &&
                                 kja_script::reason(scene, true) == KJA_SCRIPT_NONE;
        if (beamAllowed) beam294::enrol(rt, i, host, stamp, frequency);
        beam294::frame(rt, i, host, beamAllowed, world, stamp, frequency);
        if (beamAllowed && beam294::holdsWrist(i, host.key, rt.area)) host.ready &= ~uint32_t(kja_bhkitbeta::flame);
        if (p) markPackReady(*p, (kja_bhkitbeta::capabilities(host.ready) & kja_bhkitbeta::flight) != 0);
        if (channel.data) kja_calo::write(channel.data->host[i], host);
    }
    endPackFrame(rt, world);
    caloFrame355(world);
}

bool jetRead(unsigned i, const kja_npc_grant& grant, kja_calo::Status& status) {
    if (!channel.data || i >= kja_calo::Slots || !grant.object_id || !grant.generation || kja_companion::ally(grant) ||
        kja_e07::machine(grant))
        return false;
    auto& rt = kja_enemy::runtime;
    const auto& current = rt.slot[i];
    const kja_calo::Key key{rt.out.host_epoch, grant.object_id, grant.generation, grant.owner_epoch};
    const auto stamp = kja::now(), frequency = kja::frequency();
    if (rt.owner.slot[i].state != KJA_NPC_OWNED || !current.active_echo || current.grant.object_id != grant.object_id ||
        current.grant.generation != grant.generation || current.grant.owner_epoch != grant.owner_epoch ||
        !kja_calo::read(channel.data->ja[i], status) || !status.key.same(key) ||
        !kja_calo::fresh(status.qpc, stamp, frequency))
        return false;
    kja_calo::Host ready{};
    return kja_calo::read(channel.data->host[i], ready) && ready.key.same(key) &&
           kja_calo::fresh(ready.qpc, stamp, frequency) && bobaflight139::packed(ready.ready) &&
           bobaflight139::permitted(ready.ready, false);
}

unsigned jetStatus(unsigned i, const kja_npc_grant& grant) {
    kja_calo::Status status{};
    return jetRead(i, grant, status) ? status.busy : 0;
}

unsigned jetPoweredCue(unsigned i, const kja_npc_grant& grant) {
    kja_calo::Status status{};
    return jetRead(i, grant, status) && !(status.busy & jetstate241::attackLock) && (status.pad & 3u) == 3u
               ? bobaflight139::flightCue(status.pad)
               : 0;
}

bool jetPowered(unsigned i, const kja_npc_grant& grant) {
    return jetPoweredCue(i, grant) != 0;
}

bool busy(unsigned i, const kja_npc_grant& g) {
    if (!channel.data || i >= kja_calo::Slots) return false;
    kja_calo::Status status{};
    const kja_calo::Key key{kja_enemy::runtime.out.host_epoch, g.object_id, g.generation, g.owner_epoch};
    return kja_calo::read(channel.data->ja[i], status) && kja_calo::fresh(status.qpc, kja::now(), kja::frequency()) &&
           status.key.same(key) && status.busy;
}

void before_skin(uintptr_t gob) {
    if (!gob || GetCurrentThreadId() != game_thread || hn::context.faulted) return;
    const auto scene = kja_script::read();
    if (scene.loading || scene.no_world || scene.fault) return;
    if (!scene.pause && kja_script::reason(scene, true) == KJA_SCRIPT_NONE) mountedWrist::place(gob);
    auto& rt = kja_enemy::runtime;
    for (auto& p : caloPacks355) {
        if (!p.body || !p.registry.owned(gob) || !usablePackChild(p, gob) || !current(p)) continue;
        p.io.place(gob, p.mount);
        return;
    }
    for (auto& p : packs.entries) {
        if (!p.registry.owned(gob) || !currentDisplay(rt, p) || !ownedDisplayChild(p, gob)) continue;
        hc::TRS mount = p.mount;
        if (p.packReady && !p.displayOnly && p.combatSlot >= 0) {
            const unsigned i = unsigned(p.combatSlot);
            const auto& grant = rt.slot[i].grant;
            const kja_calo::Key live{rt.out.host_epoch, grant.object_id, grant.generation, grant.owner_epoch};
            kja_calo::Host permit{};
            if (p.key.same(live) && rt.owner.slot[i].state == KJA_NPC_OWNED && grant.hp > 0 &&
                (admitted(rt, i) || (rt.in.requested && rt.in.action && rt.peer_fresh && channel.data &&
                                     kja_calo::read(channel.data->host[i], permit) && permit.key.same(p.key) &&
                                     kja_calo::fresh(permit.qpc, kja::now(), kja::frequency()) &&
                                     (kja_bhkitbeta::capabilities(permit.ready) & kja_bhkitbeta::flight))))
                mount = hunterPack(i, p);
        }
        const bool placed = p.io.place(gob, mount);
        if (!p.packSkinned) {
            const auto& record = p.registry.rec[0];
            packEvent(p, "pre_skin", placed ? "placed" : "place_failed", record.model, record.hook, p.thrust);
            p.packSkinned = placed;
        }
        return;
    }
}
} // namespace kja_calo_host
