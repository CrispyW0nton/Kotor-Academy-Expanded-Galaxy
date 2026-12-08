//  GPL-2.0-only. Included after SABERVFX03C in the sole root TU. Read-only native exchange sampling.
//  K2 clips drive the visible bodies during DUELDMG13O; JA contacts are held. Use the exact equipped
//  native blade emitters and the same qualified K2 triangle cache, never the exchange's synthetic chest point.
namespace dismloc13p_native {
struct BladeSample {
    bool valid = false, previous = false;
    kja_mesh::V a{}, b{}, old_a{}, old_b{};
    uint32_t item = 0;
    uint64_t qpc = 0;
};
struct Exchange {
    uint32_t event = 0, session = 0, epoch = 0, area = 0, attacker = 0, target = 0, generation = 0;
    BladeSample blades[4];
};
Exchange exchange;
void sample_impl(uint32_t event, uint32_t attacker, uint32_t target) {
    auto& cs = combat_stream;
    const auto& host = cs.state;
    if (!kja_dismloc13p::enabled || !kja_mesh_native::allowed() || !(host.flags & KJA_CB_ENABLED) ||
        host.combat_mode != KJA_COMBAT_ACTION)
        return;
    const auto* entity = kja_npc_core::snapshot_entity(host, target);
    if (!entity) return;
    const auto now = kja_cb::now(), freq = kja_cb::frequency();
    if (!freq) return;
    auto& x = exchange;
    if (x.event != event || x.session != cs.cursor.session || x.epoch != host.host_epoch || x.area != host.area_id ||
        x.attacker != attacker || x.target != target || x.generation != entity->generation) {
        x = {};
        x.event = event;
        x.session = cs.cursor.session;
        x.epoch = host.host_epoch;
        x.area = host.area_id;
        x.attacker = attacker;
        x.target = target;
        x.generation = entity->generation;
    }
    kja_cb_event request{};
    request.target = target;
    request.target_generation = entity->generation;
    kja_mesh_native::acquire(host,
                             request); // request capture at the next existing render pass, never advance animation
    kja_loadout eq{};
    const auto actor = kja_cb_native::creature(kja_cb_native::server(), attacker);
    if (!actor || kja_cb_native::field<uint32_t>(actor, 0x90) != host.area_id ||
        !kja_equip::read(actor, attacker, eq)) {
        for (auto& b : x.blades) b.valid = false;
        return;
    }
    for (unsigned hand = 0; hand < 2; ++hand) {
        const auto& weapon = hand ? eq.left : eq.right;
        sabervfx03c::Weapon measured{};
        const bool valid = sabervfx03c::weapon(attacker, weapon, hand, measured);
        for (unsigned blade = 0; blade < 2; ++blade) {
            auto& b = x.blades[hand * 2 + blade];
            if (!valid || blade >= measured.geometry.count) {
                b.valid = false;
                continue;
            }
            const auto& geometry = measured.geometry.blade[blade];
            kja_pose::T local{};
            for (unsigned j = 0; j < 9; ++j) local.r[j] = geometry.model.r[j];
            local.p = {geometry.model.p.x, geometry.model.p.y, geometry.model.p.z};
            const auto t = kja_pose::mul(measured.world, local);
            const auto tip = kja_pose::rotate(t, {0, 0, geometry.length}) + t.p;
            const kja_mesh::V a{float(t.p.x), float(t.p.y), float(t.p.z)}, z{float(tip.x), float(tip.y), float(tip.z)};
            const bool previous = b.valid && b.item == weapon.object_id && now > b.qpc && now - b.qpc <= freq / 10;
            const auto old_a = b.a, old_b = b.b;
            b = {};
            b.valid = true;
            b.previous = previous;
            b.item = weapon.object_id;
            b.qpc = now;
            b.a = a;
            b.b = z;
            b.old_a = previous ? old_a : a;
            b.old_b = previous ? old_b : z;
        }
    }
}
void sample(uint32_t event, uint32_t attacker, uint32_t target) {
    __try {
        sample_impl(event, attacker, target);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        exchange = {};
    }
}
bool read_impl(uint32_t event, const kja_cb_event& hit, kja_mesh_contact::Surface& out) {
    using namespace kja_mesh_native;
    const auto& host = combat_stream.state;
    const auto& x = exchange;
    if (!allowed() || hit.hand > 1 || x.event != event || x.session != combat_stream.cursor.session ||
        x.epoch != host.host_epoch || x.area != host.area_id || x.attacker != hit.attacker || x.target != hit.target ||
        x.generation != hit.target_generation)
        return false;
    const auto now = kja_cb::now(), freq = kja_cb::frequency();
    if (!freq) return false;
    Actor* actor = nullptr;
    for (auto& a : actors)
        if (a.id == hit.target && a.generation == hit.target_generation) actor = &a;
    if (!actor || client(actor->id) != actor->cc) return false;
    Hit best;
    const Component* chosen = nullptr;
    const BladeSample* blade = nullptr;
    for (const auto& part : actor->parts) {
        if (!part.gob) continue;
        if (!part.ready || !part.asset || now < part.qpc || now - part.qpc > mesh_age_ticks() ||
            gob(actor->cc, &part == &actor->parts[0] ? 0xff : 0xfe) != part.gob ||
            field<uintptr_t>(part.gob, 0x84) != part.model || field<uintptr_t>(part.gob, 0x98) != part.root)
            return false;
        for (unsigned k = hit.hand * 2; k < hit.hand * 2 + 2; ++k) {
            const auto& b = x.blades[k];
            if (!b.valid || !b.previous || b.item != hit.item_id || now < b.qpc || now - b.qpc > freq / 10) continue;
            auto h = kja_crsaber::blade_query(part.surface, b.old_a, b.old_b, b.a, b.b, kja_crsaber::radius_m);
            if (h.hit && (!best.hit || h.t < best.t)) {
                bone_at(h, *part.asset, part.surface);
                best = h;
                chosen = &part;
                blade = &b;
            }
        }
    }
    if (!best.hit || !chosen || !blade) return false;
    if (kja_mdrag13s1::rag01_enabled) rag01_contact(combat_stream.cursor.session, hit, *actor);
    out = {};
    out.point = vec(best.point);
    out.normal = vec(best.normal);
    out.node = best.node;
    out.bone = best.bone;
    out.triangle = out.blade = true;
    out.old_a = vec(blade->old_a);
    out.old_b = vec(blade->old_b);
    out.blade_a = vec(blade->a);
    out.blade_b = vec(blade->b);
    strcpy_s(out.model, chosen->asset->name.c_str());
    strcpy_s(out.node_name, chosen->asset->names[best.node].c_str());
    strcpy_s(out.bone_name, chosen->asset->names[best.bone].c_str());
    return true;
}
bool read(uint32_t event, const kja_cb_event& hit, kja_mesh_contact::Surface& out) {
    __try {
        return read_impl(event, hit, out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct Bind {
    Bind() {
        kja_dismloc13p::sample_exchange = sample;
        kja_dismloc13p::read_exchange = read;
    }
} bind;
}
