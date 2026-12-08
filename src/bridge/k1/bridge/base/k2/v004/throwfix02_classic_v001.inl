// Native Classic throw presentation. The exact-EXE K2 root owns all observations. No detour is installed here, and
// neither HP nor the native projectile is changed.
#include "blade_emitters_SABERVFX03C_v001.h"
namespace kja_classic_throw02 {
using kja_cb_native::field;
using namespace kja_throwfix02;
constexpr uint32_t session = classic_session;

struct Pose {
    uint32_t token = 0, player = 0, area = 0, target = 0, projectile = 0;
    uintptr_t body = 0, server_victim = 0, victim_gob = 0, asset = 0, skin_root = 0;
    uint32_t epoch = 0, item = KJA_ITEM_NONE;
    uint64_t qpc = 0;
    unsigned count = 0;
    kja_mesh_wire::V root[2]{}, tip[2]{};
};
struct Pair {
    Pose old{}, current{};
};
Pair pairs[max_targets]{};
unsigned next_pair = 0;
uint32_t cast_floor = 0;
bool live = false, faulted = false;
uint32_t actor = 0, area_id = 0, sequence = sequence_first;

void reset() {
    for (auto& p : pairs) p = {};
    next_pair = 0;
}
bool same_leg(const Pose& a, const Pose& b) {
    return a.token == b.token && a.player == b.player && a.area == b.area && a.target == b.target &&
           a.projectile == b.projectile && a.body == b.body && a.count == b.count && a.epoch == b.epoch &&
           a.item == b.item && a.server_victim == b.server_victim && a.victim_gob == b.victim_gob &&
           a.asset == b.asset && a.skin_root == b.skin_root;
}

bool save_pose(Pose& out, uint32_t actor, uint32_t area_id, kja_loadout* action_gear = nullptr,
               uint32_t delivered_token = 0) {
    using namespace kja_vfx_native;
    if ((!action_gear && !live) || !kja_throw_trace::enabled || kja_throw_trace::faulted) return false;
    const auto srv = kja_cb_native::server();
    const auto c = srv ? kja_cb_native::creature(srv, actor) : 0;
    const auto cc = c ? kja_enemy_native::client_creature(c) : 0;
    if (!cc || field<uint32_t>(c, 0x90) != area_id) return false;
    // 00873360 stores the real projectile on the creature via 005EF180.
    // Its own source and desired target are written at +1C4 and +124.
    const uint32_t id = field<uint32_t>(cc, 0x3e0);
    const auto flight = projectile(id);
    if (!flight || (field<uint32_t>(flight, 0x1c4) & 0x7fffffffu) != (actor & 0x7fffffffu) ||
        field<int>(flight, 0x174) != 49)
        return false;
    const uint32_t dest = field<uint32_t>(flight, 0x124);
    if (dest == invalid || dest == actor) return false;
    const auto victim = kja_cb_native::creature(srv, dest);
    const auto body = victim ? kja_enemy_native::client_creature(victim) : 0;
    if (!body || field<uint32_t>(victim, 0x90) != area_id || kja_companion_native::member(dest) ||
        (!delivered_token && (kja_cb_native::hp(victim) <= 0 || !kja_cb_native::is_enemy(srv, dest, actor))))
        return false;

    uint32_t token = 0;
    for (const auto& cast : kja_throw_trace::ledger.records) {
        if (!cast.used || (!action_gear && cast.token <= cast_floor) || !cast.handler_returned || cast.overflow ||
            cast.caster != actor || cast.area != area_id)
            continue;
        for (unsigned i = 0; i < cast.scheduled && i < max_targets; ++i) {
            const auto& h = cast.hits[i];
            if (!h.queued || h.target != dest || h.creator != actor ||
                (delivered_token ? (cast.token != delivered_token || !h.returned) : h.returned))
                continue;
            if (token) return false;
            token = cast.token;
        }
    }
    if (!token) return false;
    const auto gob = vf<uintptr_t(__thiscall*)(uintptr_t, int, int)>(flight, 0x98)(flight, 0xff, 1);
    const auto scene = gob ? field<uintptr_t>(gob, 0x94) : 0;
    const auto model = gob ? field<uint32_t>(gob, 0x84) : 0;
    if (!scene || !model || field<uint32_t>(gob, 0x1b8) != field<uint32_t>(scene, 0x50)) return false;
    auto reader = [](uint32_t a, void* p, size_t n) { return kja_stance_length::native_read(a, p, n); };
    const auto emitters = kja_saber_emitters::measure(reader, model);
    if (!emitters.valid || !emitters.count || emitters.count > 2) return false;
    const auto pos = field<kja_vec3>(gob, 0xa4);
    const auto* q = reinterpret_cast<const float*>(gob + 0xb0);
    const float norm = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    const float scale = field<float>(gob, 0x1e0);
    if (!kja_cb::finite(pos) || !std::isfinite(scale) || !std::isfinite(norm) || std::fabs(norm - 1.f) > .02f ||
        std::fabs(scale - 1.f) > .001f)
        return false;
    auto transform = kja_pose::quaternion(q[1], q[2], q[3], q[0]);
    transform.p = {pos.x, pos.y, pos.z};
    out = {};
    out.token = token;
    out.player = actor;
    out.area = area_id;
    out.target = dest;
    out.projectile = id;
    out.body = body;
    kja_loadout gear{};
    if ((!action_gear && !classic_impact::admit_target(dest)) || !kja_equip::read(c, actor, gear) ||
        !kja_dism13l::saber(gear.right.weapon_class) || gear.right.object_id == KJA_ITEM_NONE)
        return false;
    if (action_gear) *action_gear = gear;
    out.item = gear.right.object_id;
    out.epoch = combat_stream.state.host_epoch;
    out.server_victim = victim;
    out.victim_gob = kja_dism4_native::gob_of(body);
    if (!out.victim_gob) return false;
    out.asset = field<uintptr_t>(out.victim_gob, 0x84);
    out.skin_root = field<uintptr_t>(out.victim_gob, 0x98);
    if (!out.asset || !out.skin_root) return false;
    out.qpc = kja_cb::now();
    out.count = emitters.count;
    for (unsigned i = 0; i < emitters.count; ++i) {
        const auto& b = emitters.blade[i];
        kja_pose::T local{};
        for (unsigned j = 0; j < 9; ++j) local.r[j] = b.model.r[j];
        local.p = {b.model.p.x, b.model.p.y, b.model.p.z};
        const auto world = kja_pose::mul(transform, local);
        const auto tip = world.p + kja_pose::rotate(world, {0, 0, 1}) * b.length;
        out.root[i] = {float(world.p.x), float(world.p.y), float(world.p.z)};
        out.tip[i] = {float(tip.x), float(tip.y), float(tip.z)};
    }
    return true;
}

void observe(bool allowed, uint32_t player, uint32_t area) {
    if (!allowed || faulted || player != actor || area != area_id) reset();
    actor = player;
    area_id = area;
    live = allowed && !faulted && player != invalid && area != invalid;
    if (!live) return;
    __try {
        Pose pose{};
        if (!save_pose(pose, actor, area_id)) return;
        for (auto& p : pairs) {
            if (!p.current.qpc || !same_leg(p.current, pose)) continue;
            p.old = p.current;
            p.current = pose;
            return;
        }
        pairs[next_pair++ % max_targets] = {Pose{}, pose};
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        live = false;
        faulted = true;
        reset();
    }
}

void kill(uint32_t token, uint32_t target, uint64_t impact_qpc, int hp_before, int hp_after) {
    if (!live || !kja_ragdism07::live || !kja_mdrag13s1::rag01_enabled || !kja_dism4_native::presentation_enabled ||
        !combat_stream.current_identity() || combat_stream.state.player_id != actor ||
        combat_stream.state.area_id != area_id)
        return;
    const auto now = kja_cb::now(), freq = kja_cb::frequency();
    if (!token || !freq || impact_qpc > now || now - impact_qpc > freq / 4) return;
    uint32_t damager = invalid;
    if (combat_stream.death_observation(target, area_id, damager) != 1 || damager != actor) return;
    const auto srv = kja_cb_native::server();
    const auto victim = srv ? kja_cb_native::creature(srv, target) : 0;
    const auto target_body = victim ? kja_enemy_native::client_creature(victim) : 0;
    if (!target_body || !classic_impact::admit_target(target)) return;
    const auto gob = kja_dism4_native::gob_of(target_body);
    if (!gob || token <= cast_floor) return;
    kja_loadout gear{};
    const auto caster = kja_cb_native::creature(srv, actor);
    if (!caster || !kja_equip::read(caster, actor, gear) || !kja_dism13l::saber(gear.right.weapon_class)) return;
    bool witnessed = false;
    for (const auto& p : pairs) {
        const auto& v = p.current;
        witnessed |= v.token == token && v.target == target && v.server_victim == victim && v.body == target_body &&
                     v.victim_gob == gob && v.asset == field<uintptr_t>(gob, 0x84) &&
                     v.skin_root == field<uintptr_t>(gob, 0x98) && v.epoch == combat_stream.state.host_epoch &&
                     v.item == gear.right.object_id && v.qpc <= impact_qpc && now - v.qpc <= freq / 4;
    }
    if (!witnessed) return;
    for (const auto& corpse : rag01_visible::corpses)
        if (corpse && corpse->target == target && corpse->identity.track.client_obj == target_body) return;

    // Only the native lethal receipt can enroll this one Classic corpse.
    rag01_visible::classic_target = target;
    rag01_visible::classic_generation = token;
    kja_cb_event hit{};
    hit.sequence = sequence;
    sequence = sequence >= sequence_last ? sequence_first : sequence + 2;
    hit.host_epoch = combat_stream.state.host_epoch;
    hit.attacker = actor;
    hit.target = target;
    hit.target_generation = token;
    hit.kind = KJA_CB_SABER;
    hit.weapon_class = KJA_W_SABER;
    hit.item_id = gear.right.object_id;
    hit.weapon_class = gear.right.weapon_class;
    hit.qpc = impact_qpc;
    if (kja_dism4_native::qual_trace)
        log("RAGDISMQUAL01 damage session=%u epoch=%u area=%08x target=%08x generation=%u hit=%u attacker=%08x damager=%08x item=%08x weapon=saber_throw hp_before=%d hp_after=%d dead=1",
            session, hit.host_epoch, area_id, target, token, hit.sequence, actor, damager, hit.item_id, hp_before,
            hp_after);
    kja_mesh_native::Actor pose{};
    bool measured = false;
    if (kja_mesh_native::classic_actor(target, token, pose)) {
        rag01_visible::classic_enroll(target, token, pose);
        auto* bound = rag01_visible::find(target, token);
        if (bound && !bound->requested)
            for (const auto& p : pairs) {
                if (!p.old.qpc || !same_leg(p.old, p.current) || p.current.token != token ||
                    p.current.target != target || p.current.body != target_body || p.old.qpc >= p.current.qpc ||
                    p.current.qpc - p.old.qpc > freq / 8 ||
                    (p.current.qpc > impact_qpc ? p.current.qpc - impact_qpc : impact_qpc - p.current.qpc) > freq / 8)
                    continue;
                for (unsigned i = 0; i < p.current.count; ++i) {
                    kja_mesh_wire::Contact contact{};
                    contact.session = session;
                    contact.epoch = hit.host_epoch;
                    contact.sequence = hit.sequence;
                    contact.target = target;
                    contact.generation = token;
                    contact.attacker = actor;
                    contact.kind = KJA_CB_SABER;
                    contact.qpc = hit.qpc;
                    contact.shape = kja_mesh_wire::Blade;
                    contact.a = p.old.root[i];
                    contact.b = p.old.tip[i];
                    contact.c = p.current.root[i];
                    contact.d = p.current.tip[i];
                    kja_cb::DamageRequest check{};
                    if (kja_mesh_native::confirm_throw(session, combat_stream.state, hit, check, contact, &pose)) {
                        measured = true;
                        combat_stream.present_throw_contact(hit, "Classic_K2_throw", session);
                        break;
                    }
                }
                if (measured) break;
            }
    }
    log("THROWFIX02 classic_throw token=%u target=%08x measured=%d", token, target, int(measured));
    rag01_visible::classic_target = rag01_visible::classic_generation = 0;
}

// Sample the same K2 projectile as Classic. The matching, scheduled native damage effect decides whether this contact
// landed and was lethal.
struct ActionPose51 {
    Pair poses{};
    uint32_t generation = 0, colour = 0, weapon = 0;
};
ActionPose51 action_poses51[8]{};
uint32_t action_session51 = 0, action_epoch51 = 0, action_area51 = 0, action_player51 = 0,
         action_sequence51 = 0x48000000u;
bool action_fault51 = false;

void action_frame51_impl(bool allowed) {
    auto& cs = combat_stream;
    const auto& host = cs.state;
    const bool ready = allowed && cs.dism51_active() && cs.current_identity() && kja_dism13m::config.throw_kills &&
                       kja_throw_trace::enabled && !kja_throw_trace::faulted;
    if (!ready || action_session51 != cs.cursor.session || action_epoch51 != host.host_epoch ||
        action_area51 != host.area_id || action_player51 != host.player_id) {
        for (auto& pair : action_poses51) pair = {};
        action_session51 = ready ? cs.cursor.session : 0;
        action_epoch51 = host.host_epoch;
        action_area51 = host.area_id;
        action_player51 = host.player_id;
    }
    if (!ready) return;

    const auto now = kja_cb::now(), freq = kja_cb::frequency();
    if (!freq) return;
    for (auto& cast : kja_throw_trace::ledger.records) {
        if (!cast.used || !cast.handler_returned || cast.overflow || cast.area != host.area_id ||
            (cast.caster != host.player_id && !cast.action_party51))
            continue;
        for (unsigned i = 0; i < cast.scheduled && i < max_targets; ++i) {
            auto& damage = cast.hits[i];
            if (!damage.returned || damage.classic_consumed || !damage.hp_valid || damage.hp_before <= 0 ||
                damage.hp_after >= damage.hp_before || damage.creator != cast.caster || !damage.return_qpc)
                continue;
            damage.classic_consumed = true;
            kja_cb_event hit{};
            hit.kind = KJA_CB_SABER;
            hit.qpc = damage.return_qpc;
            hit.host_epoch = host.host_epoch;
            hit.attacker = cast.caster;
            hit.target = damage.target;
            const auto refuse = [&](const char* why) { cs.trace51("throw", cs.cut51(hit), "reject", why); };
            const ActionPose51* paired = nullptr;
            for (const auto& entry : action_poses51) {
                const auto& p = entry.poses.current;
                if (p.token == cast.token && p.player == cast.caster && p.target == damage.target) {
                    paired = &entry;
                    break;
                }
            }
            if (!paired) {
                refuse("no_projectile_pose");
                continue;
            }
            hit.target_generation = paired->generation;
            hit.weapon_class = paired->weapon;
            hit.sequence = action_sequence51;
            action_sequence51 += 2u;
            if (action_sequence51 >= 0x4ffffff0u) action_sequence51 = 0x48000000u;
            auto pair = paired->poses;
            // If the final flight pose is still available, include that measured span across delivery. Otherwise use
            // the two prior poses.
            Pose delivered{};
            kja_loadout gear{};
            if (save_pose(delivered, cast.caster, host.area_id, &gear, cast.token) &&
                same_leg(pair.current, delivered) && delivered.qpc > pair.current.qpc && delivered.qpc >= hit.qpc &&
                delivered.qpc - hit.qpc <= freq / 20) {
                pair.old = pair.current;
                pair.current = delivered;
            }
            if (!pair.old.qpc || !same_leg(pair.old, pair.current) || pair.old.qpc >= pair.current.qpc ||
                pair.old.qpc > hit.qpc || hit.qpc > now || now - hit.qpc > freq / 4 ||
                hit.qpc - pair.old.qpc > freq / 8) {
                refuse("stale_projectile_sweep");
                continue;
            }
            const auto body = kill364::resolve(hit.target);
            const auto& pose = pair.current;
            if (body.actor != pose.server_victim || body.area != host.area_id || body.client != pose.body ||
                body.gob != pose.victim_gob || body.model != pose.asset || body.root != pose.skin_root ||
                (body.generation && body.generation != hit.target_generation)) {
                refuse("victim_replaced");
                continue;
            }
            uint32_t damager = KJA_ITEM_NONE;
            int hp_now = 0;
            const int dead = cs.death_observation(hit.target, host.area_id, damager, &hp_now);
            if (dead < 0 || damager != cast.caster || hp_now != damage.hp_after) {
                refuse("death_or_attribution");
                continue;
            }
            kja_mesh_native::Actor surface{};
            if (!kja_mesh_native::classic_actor(hit.target, hit.target_generation, surface)) {
                refuse("no_native_pose");
                continue;
            }
            bool measured = false;
            hit.item_id = pose.item;
            for (unsigned blade = 0; blade < pose.count && !measured; ++blade) {
                kja_mesh_wire::Contact c{};
                c.session = action_session51;
                c.epoch = hit.host_epoch;
                c.sequence = hit.sequence;
                c.target = hit.target;
                c.generation = hit.target_generation;
                c.attacker = hit.attacker;
                c.kind = KJA_CB_SABER;
                c.qpc = hit.qpc;
                c.shape = kja_mesh_wire::Blade;
                c.a = pair.old.root[blade];
                c.b = pair.old.tip[blade];
                c.c = pose.root[blade];
                c.d = pose.tip[blade];
                kja_cb::DamageRequest check{};
                measured = kja_mesh_native::confirm_throw(action_session51, host, hit, check, c, &surface);
            }
            if (!measured) {
                refuse("no_triangle_contact");
                continue;
            }
            if (dead && damage.hp_after <= 0) {
                const auto slot = hit.sequence % KJA_CB_EVENTS;
                cs.cut_colour[slot] = paired->colour;
                if (kja_mdrag13s1::rag01_enabled) kja_mdrag13s1::rag01_death(hit.target, hit.target_generation);
                cs.present_throw_contact(hit, "K2_native_throw", action_session51, true);
            } else if (!dead)
                cs.remember_assist51(hit, body, paired->colour);
        }
    }

    // At most one projectile per caster. A pair is bound to a native cast token, current equipped item, exact victim
    // body and the living census.
    for (const auto& cast : kja_throw_trace::ledger.records) {
        if (!cast.used || !cast.handler_returned || cast.overflow || cast.done() || cast.area != host.area_id ||
            (cast.caster != host.player_id && !cast.action_party51))
            continue;
        Pose sample{};
        kja_loadout gear{};
        if (!save_pose(sample, cast.caster, host.area_id, &gear) || sample.token != cast.token) continue;
        const auto* entity = kja_npc_core::snapshot_entity(host, sample.target);
        if (!entity || !entity->generation) continue;
        ActionPose51* slot = nullptr;
        for (auto& entry : action_poses51) {
            const auto& prev = entry.poses.current;
            if (prev.qpc && same_leg(prev, sample) && entry.generation == entity->generation) {
                slot = &entry;
                break;
            }
            if (!slot && (!prev.qpc || prev.qpc > now || now - prev.qpc > freq / 4)) slot = &entry;
        }
        if (!slot) continue;
        if (slot->poses.current.qpc && same_leg(slot->poses.current, sample) && slot->generation == entity->generation)
            slot->poses.old = slot->poses.current;
        else
            *slot = {};
        slot->poses.current = sample;
        slot->generation = entity->generation;
        slot->weapon = gear.right.weapon_class;
        slot->colour = gear.right.color;
    }
}
void action_frame51(bool allowed) {
    if (action_fault51) return;
    __try {
        action_frame51_impl(allowed);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        action_fault51 = true;
        log("DISM51 path=throw result=reject victim=00000000 part=- reason=observer_fault");
    }
}

// Match the damage observation while the native ledger still owns the hit.
void harvest() {
    if (!live || !kja_throw_trace::enabled || kja_throw_trace::faulted) return;
    for (auto& cast : kja_throw_trace::ledger.records) {
        if (!cast.used || cast.caster != actor || cast.area != area_id || cast.overflow) continue;
        for (unsigned i = 0; i < cast.scheduled && i < max_targets; ++i) {
            auto& h = cast.hits[i];
            if (!h.returned || !h.hp_valid || h.hp_before <= 0 || h.hp_after > 0 || h.creator != actor ||
                !h.return_qpc || h.classic_consumed)
                continue;
            // The existing THROWNATIVE ledger remains the owner of retirement.
            h.classic_consumed = true;
            __try {
                kill(cast.token, h.target, h.return_qpc, h.hp_before, h.hp_after);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                rag01_visible::classic_target = rag01_visible::classic_generation = 0;
                live = false;
                faulted = true;
                reset();
            }
        }
    }
}
}
