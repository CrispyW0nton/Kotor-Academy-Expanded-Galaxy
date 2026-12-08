// Included inside sabervfx01, after disc, by whichever SABERVFX01 file the root compiles (13m: SABERFX13M's
// sabervfx_bridge_SABERVFX01_v002.inl, via SABERBODY13M's ordered assembly edit E3a).
//  * HOOK MARKER: KJA_SABERBODY13M_SPRAY_HOOK is defined here, so the SABERSPRAY13M config line prints
//    hook=SCORE13L_body_v003 ONLY when this file is really compiled, and hook=absent otherwise (for example when a
//    SABERVFX01 file still includes score13l_body_v001.inl). The spray bridge also emits a #pragma message with the
//    same word, so the compile log shows it, and the DLL carries "hook=SCORE13L_body_v003" only when hooked.
//  * The emission passes flags bit0 = incoming (the attacker is not the player), so the spray can keep smoke puffs of
//    hits ON the player off the first-person camera.
// Every K2-accepted damaging body hit that reached this path (verdict -> add(hit) admitted) emits the JKA blood_sparks2
// / saber_cut-equivalent spray (saberspray13m, declared in the root, defined in
// saberspray_bridge_SABERBODY13M_v002.inl). The hit normal and model come from the exact MESHCOLL01 receipt of this
// session/sequence/attacker/epoch when one exists (fallback: up, organic). Presentation only: no roll, damage or native
// object.
#define KJA_SABERBODY13M_SPRAY_HOOK "SCORE13L_body_v003"
unsigned burn_reason = ~0u;
void burn_diagnostic(unsigned reason) {
    if (reason == burn_reason) return;
    burn_reason = reason;
    log("SCORE13L body state=%u route=accepted_native_triangle marks_cap=64", reason);
}
bool body_position_impl(Mark& m) {
    using namespace kja_mesh_native;
    const auto& k = m.skin;
    const auto now = kja::now();
    if (!allowed() || k.epoch != combat_stream.state.host_epoch || k.area != combat_stream.state.area_id ||
        k.epoch != scope_epoch || k.area != scope_area || !kja_score13l::barycentric(k.u, k.v))
        return false;
    for (const auto& a : actors)
        if (a.id == k.target && a.generation == k.generation) {
            bool current = false;
            for (unsigned i = 0; i < combat_stream.state.entity_count && i < KJA_CB_ENTITIES; ++i) {
                const auto& e = combat_stream.state.entities[i];
                if (e.object_id == k.target && e.generation == k.generation) current = true;
            }
            if (!current || client(a.id) != a.cc) return false;
            for (const auto& c : a.parts)
                if (c.gob == k.gob) {
                    if (!c.ready || !c.asset || uintptr_t(c.asset.get()) != k.asset || c.model != k.model ||
                        c.root != k.root || !c.qpc || now < c.qpc || now - c.qpc > mesh_age_ticks() ||
                        field<uintptr_t>(c.gob, 0x84) != k.model || field<uintptr_t>(c.gob, 0x98) != k.root ||
                        k.triangle >= c.surface.triangles.size())
                        return false;
                    const auto& t = c.surface.triangles[k.triangle];
                    const auto& vertices = c.surface.vertices;
                    if (t.node != k.node || t.a != k.index[0] || t.b != k.index[1] || t.c != k.index[2] ||
                        t.a >= vertices.size() || t.b >= vertices.size() || t.c >= vertices.size())
                        return false;
                    const auto a0 = vertices[t.a], b0 = vertices[t.b], c0 = vertices[t.c];
                    const auto p = a0 * (1 - k.u - k.v) + b0 * k.u + c0 * k.v;
                    auto n = kja_mesh::cross(b0 - a0, c0 - a0);
                    const float size = kja_mesh::dot(n, n);
                    if (!kja_mesh::finite(p) || !std::isfinite(size) || size < 1e-12f) return false;
                    n = n * (1 / std::sqrt(size));
                    sabervfx01::V normal{n.x, n.y, n.z};
                    if (kja_fpmuzzle::dot(normal, m.n) < 0) normal = normal * -1;
                    m.p = {p.x, p.y, p.z};
                    m.n = normal;
                    return true;
                }
        }
    return false;
}
bool body_position(Mark& m) {
    __try {
        return body_position_impl(m);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void body_burn(uint32_t session, uint32_t seq, V p, uint32_t source, uint32_t target) {
    const auto& r = kja_mesh_native::receipts[seq % KJA_CB_EVENTS];
    if (live()) {
        const bool exact = r.session == session && r.sequence == seq && r.attacker == source &&
                           r.epoch == combat_stream.state.host_epoch && r.target == target && r.hit.hit;
        char droid50[33]{};
        if (!exact) kja_dismdroid_native::model_seh(target, droid50);
        ::saberspray13m::body_hit(seq, float(p.x), float(p.y), float(p.z), exact ? float(r.hit.normal.x) : 0.f,
                                  exact ? float(r.hit.normal.y) : 0.f, exact ? float(r.hit.normal.z) : 0.f,
                                  exact ? r.model.c_str() : droid50, source != combat_stream.state.player_id ? 1u : 0u);
    }
    if (!burn.on || burn.gain <= 0 || !live()) return;
    if (r.session != session || r.sequence != seq || r.attacker != source || r.target != target ||
        r.epoch != combat_stream.state.host_epoch || !r.hit.hit) {
        burn_diagnostic(1);
        return;
    }
    for (const auto& a : kja_mesh_native::actors)
        if (a.id == r.target && a.generation == r.generation)
            for (const auto& c : a.parts) {
                if (!c.ready || !c.asset || c.asset->name != r.model || r.hit.triangle >= c.surface.triangles.size())
                    continue;
                const auto& t = c.surface.triangles[r.hit.triangle];
                if (t.node != r.hit.node) continue;
                Mark m{ms(), p, {r.hit.normal.x, r.hit.normal.y, r.hit.normal.z}};
                auto& k = m.skin;
                k.target = r.target;
                k.generation = r.generation;
                k.epoch = r.epoch;
                k.area = combat_stream.state.area_id;
                k.gob = c.gob;
                k.model = c.model;
                k.root = c.root;
                k.asset = uintptr_t(c.asset.get());
                k.triangle = r.hit.triangle;
                k.node = t.node;
                k.index[0] = t.a;
                k.index[1] = t.b;
                k.index[2] = t.c;
                k.u = r.hit.u;
                k.v = r.hit.v;
                if (!body_position(m) || kja_fpmuzzle::length(m.p - p) > .15) continue;
                marks[mark_head++ % 64] = m;
                burn_diagnostic(0);
                return;
            }
    burn_diagnostic(2);
}
