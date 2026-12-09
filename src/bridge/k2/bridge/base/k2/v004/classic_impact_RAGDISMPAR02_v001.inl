// Included after SABERVFX03C inside the host TU's anonymous namespace.
#include "classic_policy_RAGDISMPAR02_v001.h"
namespace classic_impact {
using ragpar::Body;
using ragpar::Source;
using kja_cb_native::field;
using Actor = kja_mesh_native::Actor;
using Contact = kja_mesh_wire::Contact;

struct Hand {
    uint32_t id = KJA_ITEM_NONE, cls = KJA_W_NONE;
    unsigned side = 0;
    uint32_t base = KJA_BASE_NONE;
};
struct BladePose {
    Hand hand{};
    unsigned count = 0;
    uint64_t time = 0;
    kja_mesh_wire::V base[2]{}, tip[2]{};
};
struct Attack {
    Body body{};
    Hand weapon{};
    uint32_t attacker = KJA_ITEM_NONE;
    Source kind = Source::unknown;
    uint64_t time = 0;
};
enum class Phase { empty, scheduled, delivering, dead };
struct Hit {
    Attack attack{};
    Phase phase = Phase::empty;
    uint64_t effect = 0, time = 0, hit_time = 0;
    unsigned serial = 0, generation = 0;
    int hp_before = 0, hp_after = 0;
    kja_cb_event event{};
    std::unique_ptr<Actor> pose;
    bool measured = false;
};
constexpr unsigned capacity = 16;
static Hit pending[capacity];
static Attack record;
struct PartyBlades {
    uint32_t actor = KJA_ITEM_NONE;
    BladePose hand[2]{};
};
static PartyBlades blades[3];
static bool live = false, qualified = false;
static uint32_t epoch = 0, area = 0, player = 0;
static unsigned dispatch_serial = 0, next_generation = 0x80000000u;

bool same_hand(const Hand& a, const Hand& b) {
    return a.id != KJA_ITEM_NONE && a.id == b.id && a.cls == b.cls && a.side == b.side;
}
void invalidate() {
    live = false;
    record = {};
    for (auto& b : blades) b = {};
    for (auto& h : pending) h = Hit{};
    kja_classic_throw02::live = false;
    kja_classic_throw02::cast_floor = kja_throw_trace::ledger.serial;
    kja_classic_throw02::reset();
}
bool world_clear() {
    if (!handoff.actor.valid || !*scene_safe_module()) return false;
    return scene_safe_guard.world_cause(GetTickCount64(), scene_safe_grace(scene_safe_module())) ==
           kja_scene_safe::Cause::none;
}
bool active_world() {
    if (!live || !qualified || !kja_throw_trace::observing() || !rag01_visible::saveObserver || !kja_ragdism07::live ||
        !rag01_visible::roomQualified || rag01_visible::epoch != epoch || rag01_visible::area != area ||
        rag01_visible::producer != kja_throwfix02::classic_session || !combat_stream.current_identity() ||
        combat_stream.state.host_epoch != epoch || combat_stream.state.player_id != player ||
        combat_stream.state.area_id != area || control.combat_mode != KJA_COMBAT_CLASSIC ||
        output.player_owner == KJA_OWNER_JA || !world_clear() || module_rt.held() || host.gui || host.paused ||
        !host.foreground || host.scripted_reason)
        return false;
    const auto s = kja_script::read();
    return !s.fault && !s.loading && !s.no_world && !s.server_dialogue && !s.client_dialogue && !s.stunt && !s.movie &&
           !s.cutscene && !s.approach;
}
bool admit_target(uint32_t id) {
    if (!active_world() || id == player || id == KJA_ITEM_NONE) return false;
    const auto c = kja_cb_native::creature(kja_cb_native::server(), id);
    return c && field<uint32_t>(c, 0x90) == area && !rag01_visible::protected_actor(c, id) &&
           !kja_throwfix02_host::protected_target(c, id) && !kja_dism4_native::excluded(id, 0);
}
Body body(uint32_t id) {
    Body b{epoch, area, player, id};
    b.server = kja_cb_native::creature(kja_cb_native::server(), id);
    if (!b.server || field<uint32_t>(b.server, 0x90) != area) return {};
    b.client = kja_dism4_native::client_of(id);
    b.gob = b.client ? kja_dism4_native::gob_of(b.client) : 0;
    if (!b.gob) return {};
    b.model = field<uintptr_t>(b.gob, 0x84);
    b.root = field<uintptr_t>(b.gob, 0x98);
    return b;
}
int source_slot(uint32_t actor) {
    if (actor == KJA_ITEM_NONE) return -1;
    if (actor == player) return 0;
    const int slot = kja_companion_native::party_index(actor);
    return slot && kja_companion_native::member(actor) ? slot : -1;
}
Hand equipped(uint32_t actor, unsigned side) {
    kja_loadout gear{};
    const auto c = kja_cb_native::creature(kja_cb_native::server(), actor);
    if (!c || side > 1 || !kja_equip::read(c, actor, gear)) return {};
    const auto& w = side ? gear.left : gear.right;
    return {w.object_id, w.weapon_class, side, w.base_item};
}
BladePose sample(uint32_t actor, const Hand& hand) {
    BladePose out{};
    if (!kja_dism13l::saber(hand.cls)) return out;
    kja_equipped_weapon w{};
    w.object_id = hand.id;
    w.weapon_class = hand.cls;
    sabervfx03c::Weapon measured{};
    if (!sabervfx03c::weapon(actor, w, hand.side, measured)) return out;
    kja_sabervfx_pose::Sample geometry{};
    sabervfx03c::measured(geometry, hand.side, measured);
    out.hand = hand;
    out.count = measured.geometry.count;
    out.time = kja_cb::now();
    for (unsigned i = 0; i < out.count; ++i) {
        const unsigned n = 2 * hand.side + i;
        const auto& tf = geometry.world[n];
        const auto tip = tf.p + kja_pose::rotate(tf, {0, 0, geometry.length[n]});
        out.base[i] = {float(tf.p.x), float(tf.p.y), float(tf.p.z)};
        out.tip[i] = {float(tip.x), float(tip.y), float(tip.z)};
    }
    return out;
}

Hand exact_scheduled_weapon(uint32_t source, uint32_t index, uintptr_t data) {
    const auto actor = kja_cb_native::creature(kja_cb_native::server(), source);
    const auto round = actor ? field<uintptr_t>(actor, 0x10dc) : 0;
    if (!round || index >= 50) return {};
    using GetRecord = uintptr_t(__thiscall*)(uintptr_t, int);
    if (reinterpret_cast<GetRecord>(0x5908c0)(round, int(index)) != data) return {};
    const unsigned type = field<uint8_t>(data, 0x3a);
    if (type != 1 && type != 2 && type != 6) return {};
    using GetWeapon = uintptr_t(__thiscall*)(uintptr_t, int);
    const auto item = reinterpret_cast<GetWeapon>(0x591e10)(round, int(type));
    if (!item) return {};
    const auto id = field<uint32_t>(item, 0x14);
    auto weapon = equipped(source, 0);
    if (weapon.id != id) weapon = equipped(source, 1);
    return weapon.id == id ? weapon : Hand{};
}

// Match the principal Classic ranged wound independently of the dismemberment observer.
void queue_walker(Source kind, uint32_t source, uint32_t target, uint32_t event, uint32_t delay, uintptr_t data) {
    using namespace walker_balance;
    static Delivery record;
    static uint64_t recorded_at = 0;
    const bool ranged_record = kind == Source::ranged_record;
    if (ranged_record) record = {};
    if ((!ranged_record && kind != Source::ranged_damage) || !data || !walker.id || target != walker.id ||
        control.combat_mode != KJA_COMBAT_CLASSIC || output.player_owner == KJA_OWNER_JA)
        return;
    const auto now = GetTickCount64();
    if (ranged_record) {
        if (event != 15) return;
        const auto server = kja_cb_native::server();
        const auto body = server ? kja_cb_native::creature(server, target) : 0;
        if (body != walker.body || !kja_cb_native::is_enemy(server, target, source)) return;
        const auto family = weapon_family(exact_scheduled_weapon(source, delay, data).base);
        if (family == Family::ordinary) return;
        record = {0, source, walker, family, 0};
        recorded_at = now;
        return;
    }
    const auto shot = record;
    record = {};
    if (event != 5 || delay > 3000 || shot.creator != source || now - recorded_at > 100 ||
        !shot.target.matches(walker.id, walker.area, walker.body) || field<uint16_t>(data, 8) != 0x26 ||
        field<uint32_t>(data, 0x18) != source || field<uint32_t>(data, 0x1c) != 0xffffffffu)
        return;
    const auto key = field<uint64_t>(data, 0);
    if (key) classic_deliveries.remember({key, source, walker, shot.family, now + 4000}, now);
}

// ScheduleMeleeImpactEvents and ScheduleRangedImpactEvents each queue their attack record before their principal wound.
// Reflections, misses and item/script effects call the scheduler at different sites. Read the event payload before
// native ownership.
void queue_impl(uintptr_t caller, uint32_t src, uint32_t target, uint32_t event, uint32_t delay, uintptr_t data) {
    const Source kind = ragpar::source(caller);
    if (kind == Source::unknown || !live || source_slot(src) < 0 || !data) return;
    if (kind == Source::melee_record || kind == Source::ranged_record) {
        record = {};
        if (event != 15 || !admit_target(target)) return;
        const auto b = body(target);
        const auto srv = kja_cb_native::server();
        if (!b.root || kja_cb_native::hp(b.server) <= 0 || !kja_cb_native::is_enemy(srv, target, src)) return;
        const auto w = exact_scheduled_weapon(src, delay, data);
        if (w.id == KJA_ITEM_NONE || w.cls == KJA_W_NONE) return;
        record = {b, w, src, kind, kja_cb::now()};
        return;
    }
    Attack a = record;
    record = {};
    const auto now = kja_cb::now(), freq = kja_cb::frequency();
    if (event != 5 || a.attacker != src || !ragpar::pair(a.kind, kind) || !ragpar::recent(a.time, now, freq, 10) ||
        !ragpar::same_body(a.body, body(target)) || field<uint16_t>(data, 8) != 0x26 ||
        field<uint32_t>(data, 0x18) != src || !active_world())
        return;
    const auto id = field<uint64_t>(data, 0);
    if (!id || delay > 3000) return;
    for (auto& h : pending)
        if (h.phase != Phase::empty && h.effect == id) return;
    for (auto& h : pending)
        if (h.phase == Phase::empty) {
            h = Hit{};
            h.attack = a;
            h.effect = id;
            h.time = now;
            h.phase = Phase::scheduled;
            h.generation = next_generation++;
            if (next_generation == 0) next_generation = 0x80000000u;
            return;
        }
}
void queue(uintptr_t site, uint32_t source, uint32_t target, uint32_t event, uint32_t delay, uintptr_t data) {
    const auto kind = ragpar::source(site);
    if (kind == Source::unknown) return;
    __try {
        queue_walker(kind, source, target, event, delay, data);
        if (live) queue_impl(site, source, target, event, delay, data);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        walker_balance::classic_deliveries.clear();
        invalidate();
    }
}
void measure(Hit& h) {
    const auto& w = h.attack.weapon;
    if (h.attack.kind != Source::melee_record || !kja_dism13l::saber(w.cls) || !h.pose) return;
    const auto attacker = h.attack.attacker;
    const int slot = source_slot(attacker);
    if (slot < 0 || blades[slot].actor != attacker || (slot && !kja_dismtrace::config.party_kills)) return;
    const auto& a = blades[slot].hand[w.side];
    const auto b = sample(attacker, w);
    if (!same_hand(a.hand, b.hand) || a.count != b.count || a.time >= b.time ||
        !ragpar::recent(a.time, b.time, kja_cb::frequency(), 10))
        return;
    for (unsigned i = 0; i < b.count; ++i) {
        Contact sweep{};
        sweep.session = kja_throwfix02::classic_session;
        sweep.epoch = epoch;
        sweep.sequence = h.event.sequence;
        sweep.target = h.event.target;
        sweep.generation = h.generation;
        sweep.attacker = attacker;
        sweep.kind = KJA_CB_SABER;
        sweep.qpc = h.event.qpc;
        sweep.shape = kja_mesh_wire::Blade;
        sweep.a = a.base[i];
        sweep.b = a.tip[i];
        sweep.c = b.base[i];
        sweep.d = b.tip[i];
        kja_cb::DamageRequest request{};
        if (kja_mesh_native::confirm_throw(sweep.session, combat_stream.state, h.event, request, sweep, h.pose.get())) {
            h.measured = true;
            return;
        }
    }
}
unsigned enter_impl(uintptr_t object, uintptr_t effect, int loading) {
    if (!++dispatch_serial) ++dispatch_serial; // A nested dispatch invalidates the outer inclusive HP sample.
    if (!live || loading || !object || !effect) return 0;
    const auto id = field<uint64_t>(effect, 0);
    for (unsigned i = 0; i < capacity; ++i) {
        auto& h = pending[i];
        if (h.phase != Phase::scheduled || h.effect != id) continue;
        const auto a = h.attack;
        const auto now = kja_cb::now(), freq = kja_cb::frequency();
        h.phase = Phase::empty; // Consume once, including failed joins.
        if (field<uint16_t>(effect, 8) != 0x26 || field<uint32_t>(effect, 0x18) != a.attacker ||
            source_slot(a.attacker) < 0 || field<uint32_t>(object, 4) != a.body.target ||
            field<uint32_t>(object, 0x90) != area || !freq || now < h.time || now - h.time > 4 * freq ||
            !admit_target(a.body.target) || !ragpar::same_body(a.body, body(a.body.target)) ||
            !same_hand(a.weapon, equipped(a.attacker, a.weapon.side)) ||
            !kja_cb_native::is_enemy(kja_cb_native::server(), a.body.target, a.attacker))
            return 0;
        h.hp_before = kja_cb_native::hp(a.body.server);
        if (h.hp_before <= 0) return 0;
        h.phase = Phase::delivering;
        h.serial = dispatch_serial;
        h.hit_time = now;
        h.event = {};
        h.event.attacker = a.attacker;
        h.event.target = a.body.target;
        h.event.host_epoch = epoch;
        h.event.target_generation = h.generation;
        h.event.qpc = now;
        h.event.weapon_class = a.weapon.cls;
        h.event.hand = a.weapon.side;
        h.event.item_id = a.weapon.id;
        h.event.kind = a.kind == Source::ranged_record
                           ? KJA_CB_BLASTER
                           : (kja_dism13l::saber(a.weapon.cls) ? KJA_CB_SABER : KJA_CB_MELEE);
        h.event.sequence = kja_classic_throw02::sequence;
        kja_classic_throw02::sequence =
            h.event.sequence >= kja_throwfix02::sequence_last ? kja_throwfix02::sequence_first : h.event.sequence + 2;
        // Sample the already-rendered victim before K2 runs its damage/death handler. The mesh owner checks native
        // agreement, skin palette and both live component identities.
        h.pose = std::make_unique<Actor>();
        if (!kja_mesh_native::classic_actor(a.body.target, h.generation, *h.pose)) h.pose.reset();
        measure(h);
        return h.serial;
    }
    return 0;
}
unsigned enter(uintptr_t object, uintptr_t effect, int loading) {
    __try {
        return enter_impl(object, effect, loading);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        invalidate();
        return 0;
    }
}
void finalize(Hit& h) {
    uint32_t damager = KJA_ITEM_NONE;
    int after = 0;
    if (h.serial != dispatch_serial || !admit_target(h.attack.body.target) ||
        !ragpar::same_body(h.attack.body, body(h.attack.body.target)) ||
        combat_stream.death_observation(h.attack.body.target, area, damager, &after) != 1 ||
        source_slot(h.attack.attacker) < 0 ||
        !ragpar::lethal(h.hp_before, after, h.attack.attacker, damager, h.serial == dispatch_serial)) {
        h = Hit{};
        return;
    }
    h.hp_after = after;
    h.phase = Phase::dead;
    if (kja_dism4_native::qual_trace) {
        const auto& a = h.attack;
        log("RAGDISMPAR02 native session=%u epoch=%u area=%08x target=%08x generation=%u hit=%u effect=%016llx path=%s hand=%u item=%08x hp_before=%d hp_after=%d damager=%08x measured=%d",
            kja_throwfix02::classic_session, epoch, area, a.body.target, h.generation, h.event.sequence, h.effect,
            a.kind == Source::melee_record ? "melee" : "ranged", a.weapon.side, a.weapon.id, h.hp_before, after,
            damager, int(h.measured));
        log("RAGDISMQUAL01 damage session=%u epoch=%u area=%08x target=%08x generation=%u hit=%u attacker=%08x damager=%08x item=%08x weapon=%s hp_before=%d hp_after=%d dead=1",
            kja_throwfix02::classic_session, epoch, area, a.body.target, h.generation, h.event.sequence, a.attacker,
            damager, a.weapon.id,
            kja_dism13l::saber(a.weapon.cls)  ? "saber"
            : a.kind == Source::ranged_record ? "blaster"
                                              : "melee",
            h.hp_before, after);
    }
}
void returned(unsigned ticket) {
    __try {
        for (auto& h : pending)
            if (h.phase == Phase::delivering && h.serial == ticket) {
                finalize(h);
                break;
            }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        invalidate();
    }
}
void present(Hit& h) {
    const auto& a = h.attack;
    uint32_t damager = KJA_ITEM_NONE;
    if (!h.pose || !ragpar::recent(h.hit_time, kja_cb::now(), kja_cb::frequency(), 10) ||
        !admit_target(a.body.target) || !ragpar::same_body(a.body, body(a.body.target)) ||
        combat_stream.death_observation(a.body.target, area, damager) != 1 || damager != a.attacker ||
        source_slot(a.attacker) < 0)
        return;
    for (const auto& c : rag01_visible::corpses)
        if (c && c->target == a.body.target && c->identity.track.client_obj == a.body.client) return;
    rag01_visible::classic_target = a.body.target;
    rag01_visible::classic_generation = h.generation;
    rag01_visible::classic_enroll(a.body.target, h.generation, *h.pose);
    auto* corpse = rag01_visible::find(a.body.target, h.generation);
    if (corpse && !corpse->requested) {
        if (h.measured && same_hand(a.weapon, equipped(a.attacker, a.weapon.side)) && combat_stream.dismember &&
            combat_stream.exact_dismember_rig(a.body.target) && kja_dismtrace::config.enabled) {
            kja_cut_event cut{};
            cut.sequence = h.event.sequence + 1;
            cut.hit_sequence = h.event.sequence;
            cut.target = a.body.target;
            cut.target_generation = h.generation;
            cut.attacker = a.attacker;
            cut.host_epoch = epoch;
            cut.qpc = h.event.qpc;
            cut.kind = KJA_CB_DISMEMBER;
            cut.point = h.event.point;
            combat_stream.present_cut_as(cut, "Classic_native_weapon", a.weapon.cls, kja_throwfix02::classic_session);
        }
    }
    rag01_visible::classic_target = rag01_visible::classic_generation = 0;
}
void frame_impl(bool allowed) {
    const auto& state = combat_stream.state;
    if (!allowed || state.host_epoch != epoch || state.area_id != area || state.player_id != player) invalidate();
    epoch = state.host_epoch;
    area = state.area_id;
    player = state.player_id;
    live = allowed && qualified && epoch != 0;
    if (!active_world()) {
        invalidate();
        return;
    }
    const auto now = kja_cb::now(), freq = kja_cb::frequency();
    for (auto& h : pending) {
        if (h.phase == Phase::dead) {
            present(h);
            h = Hit{};
        } else if (h.phase != Phase::empty && (!freq || now < h.time || now - h.time > 4 * freq))
            h = Hit{};
    }
    for (int i = 0; i < 3; ++i) {
        auto& source = blades[i];
        source.actor = i ? kja_companion_native::member_raw(i) : player;
        if (source_slot(source.actor) != i || (i && !kja_dismtrace::config.party_kills)) {
            source = {};
            continue;
        }
        for (unsigned hand = 0; hand < 2; ++hand)
            source.hand[hand] = sample(source.actor, equipped(source.actor, hand));
    }
}
void frame(bool allowed) {
    __try {
        frame_impl(allowed);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        rag01_visible::classic_target = rag01_visible::classic_generation = 0;
        invalidate();
    }
}
void rejected_schedule() {
    // No native payload survives the original call. Abandon outstanding attribution on a failed queue.
    walker_balance::classic_deliveries.clear();
    if (live) invalidate();
}
void configure() {
    // Both targets first pass their own root's full EXE SHA gate. Check the four exact direct calls again in mapped
    // code before enabling this observer.
    constexpr uintptr_t sites[] = {0x6e071f, 0x6ddc16, 0x6e08a3, 0x6de070};
    qualified = sizeof(uintptr_t) == 4;
    for (auto ret : sites) {
        const auto call = ret - 5;
        if (field<uint8_t>(call, 0) != 0xe8 || ret + field<int32_t>(call, 1) != 0x51e170) qualified = false;
    }
    if (qualified) {
        kja_throw_trace::ordinary_queue = queue;
        kja_throw_trace::ordinary_reject = rejected_schedule;
        kja_throw_trace::ordinary_enter = enter;
        kja_throw_trace::ordinary_return = returned;
    }
    log("RAGDISMPAR02 classic_schedule qualified=%d trace=%d", int(qualified), int(kja_throw_trace::enabled));
}
}
