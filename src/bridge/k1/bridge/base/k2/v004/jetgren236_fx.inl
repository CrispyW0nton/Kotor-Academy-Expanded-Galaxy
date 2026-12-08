#include "jet_stock_pulse.inl"

bool grenade_marks_live() {
    for (const auto& mark : grenade_marks)
        if (mark.patch.count) return true;
    return false;
}

void grenade_scorch(uintptr_t caster, uint32_t id, uint32_t spell, kja_vec3 at) {
    if (!cfg.enabled || faulted || draw_faulted || !cfg.scorch_ms || !jetgren236::burns(spell)) return;
    const auto area = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(caster);
    if (!area) return;
    auto surface = [&](jetgren236::V a, jetgren236::V b, double& z) {
        const auto hit = kja_fpmuzzle_native::trace(area, id, {a.x, a.y, a.z}, {b.x, b.y, b.z});
        const auto p = hit.hit;
        if (hit.state == kja_fpmuzzle::Clearance::blocked && std::abs(p.x - a.x) < .025 && std::abs(p.y - a.y) < .025 &&
            p.z <= a.z && p.z >= b.z) {
            z = p.z;
            return true;
        }
        if (hit.state != kja_fpmuzzle::Clearance::clear) return false;
        float floor = 0;
        if (!kja_enemy_native::walk_height(id, {float(a.x), float(a.y), float(a.z)}, floor) || floor > a.z ||
            floor < b.z)
            return false;
        z = floor;
        return true;
    };
    auto connected = [&](jetgren236::V a, jetgren236::V b) {
        return kja_fpmuzzle_native::trace(area, id, {a.x, a.y, a.z + .12}, {b.x, b.y, b.z + .12}).state ==
               kja_fpmuzzle::Clearance::clear;
    };
    auto patch = jetgren236::conform(jetgren236::V{at.x, at.y, at.z}, surface, connected);
    if (!patch.count) {
        log("GRENADEVFX236 mark_refused actor=%08x spell=%u reason=no_renderable_surface at=%.3f,%.3f,%.3f", id, spell,
            at.x, at.y, at.z);
        return;
    }
    auto& mark = grenade_marks[grenade_mark_head++ % grenade_marks.size()];
    mark = {patch, sim};
    log("GRENADEVFX236 mark actor=%08x spell=%u triangles=%u blast_z=%.3f contact_z=%.3f", id, spell, patch.count / 3,
        at.z, patch.vertices[4].pos.z - .004);
}

void draw_grenade_marks() {
    const double life = cfg.scorch_ms / 1000.;
    for (auto& mark : grenade_marks) {
        if (!mark.patch.count) continue;
        const auto age = sim - mark.born;
        if (age >= life) {
            mark = {};
            continue;
        }
        const auto alpha = .90 * kja_blastfx13o::scorch_alpha() * std::clamp(life - age, 0., 1.);
        glBindTexture(GL_TEXTURE_2D, gl.tex[ba::T_SCORCH][V_PLAIN]);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(1.f, 1.f, 1.f, float(alpha));
        glBegin(GL_TRIANGLES);
        for (unsigned i = 0; i < mark.patch.count; ++i) {
            const auto& v = mark.patch.vertices[mark.patch.indexes[i]];
            glTexCoord2f(v.u, v.v);
            glVertex3d(v.pos.x, v.pos.y, v.pos.z);
        }
        glEnd();
    }
}
