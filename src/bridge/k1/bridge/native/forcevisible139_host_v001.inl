// After the native flame and scoped KOTOR GL owners have been defined.
namespace forcevisible139_host {
using namespace ::forcevisible139;
inline bool enabled = true;
inline kja_int03_hud::Overlay previous = nullptr;
inline unsigned logged[8]{};
inline unsigned last_frame = 0;
struct Shell {
    uint32_t actor, target, area, cast, generation, at;
};
inline Shell shell{};

inline bool live() {
    return native_enabled && control.active && control.requested && host.player_valid && host.foreground &&
           !host.paused && !host.gui && !module_rt.held() && !kja_script_blocked(&output) &&
           output.player_owner == KJA_OWNER_JA && output.combat_mode == KJA_COMBAT_ACTION;
}
}
#include "repulseimpact143_host_v001.inl"
namespace forcevisible139_host {
inline bool current_actor(uint32_t id, uint32_t generation, bool allow_dead) {
    const auto& state = combat_stream.state;
    for (unsigned i = 0; i < state.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& a = state.entities[i];
        if (a.object_id == id && a.generation == generation) return allow_dead || a.hp > 0;
    }
    return false;
}
inline void retail_flame(uint32_t actor, uint32_t target, uint32_t area, uint32_t cast, uint32_t generation) {
    if (!enabled || !live()) return;
    const auto source = kja_enemy_native::creature(actor);
    const auto victim = kja_enemy_native::creature(target);
    const bool beam = calokit01_native::flame_fx(actor, target, area, 2053, 1.f, source, victim);
    const bool impact = beam && calokit01_native::flame_fx(actor, target, area, 1039, 0.f, source, victim);
    if (beam) shell = {actor, target, area, cast, generation, GetTickCount() + 330u};
    log("FORCEVISIBLE139 flame cast=%u target=%08x gen=%u beam2053=%d impact1039=%d", cast, target, generation,
        int(beam), int(impact));
}
inline void frame_flame_shell() {
    if (!shell.cast) return;
    const auto now = GetTickCount();
    const auto& cb = combat_stream.state;
    if (!enabled || !live() || cb.player_id != shell.actor || cb.area_id != shell.area ||
        !current_actor(shell.target, shell.generation, false)) {
        shell = {};
        return;
    }
    if (int32_t(now - shell.at) < 0) return;
    const auto s = shell;
    shell = {};
    kjfp::State state{};
    if (!kjfp::snapshot(state) || state.cast != s.cast || now - s.at > 150u) return;
    const bool applied =
        calokit01_native::flame_fx(s.actor, s.target, s.area, 2062, 1.5f, kja_enemy_native::creature(s.actor),
                                   kja_enemy_native::creature(s.target));
    log("FORCEVISIBLE139 flame_shell cast=%u target=%08x gen=%u shell2062=%d", s.cast, s.target, s.generation,
        int(applied));
}
#include "castvis141_draw_v001.inl"

struct DestructionRecipient {
    judgment_policy::Body body{};
    uint32_t id = 0, generation = 0;
    float height = 0;
    uint64_t prior[8]{};
    unsigned prior_count = 0;
    uint64_t beam = 0;
    uint32_t observed = 0;
    bool logged = false;
};
struct DestructionPalm {
    uint32_t actor = 0, area = 0, epoch = 0, cast = 0, seq = 0, start = 0;
    judgment_policy::Body caster{};
    unsigned count = 0;
    DestructionRecipient recipients[KJA_CB_ENTITIES]{};
};
inline DestructionPalm destruction_palm{};

inline int destruction_beams(uintptr_t body, uint32_t actor, bool require_cast_context, uint64_t (&found)[8]) {
    using kja_heal01::get;
    __try {
        const auto count = get<int>(body, 0x14c);
        const auto list = get<uintptr_t>(body, 0x148);
        if (count < 0 || count > 4096 || (count && !list)) return -1;
        int used = 0;
        for (int i = 0; i < count; ++i) {
            const auto effect = get<uintptr_t>(list, unsigned(i) * 4u);
            if (!effect || get<uint16_t>(effect, 8) != 30 || get<uint32_t>(effect, 0x18) != actor ||
                get<uint32_t>(effect, 0x78) != actor)
                continue;
            const auto args = get<uintptr_t>(effect, 0x34);
            const int n = get<int>(effect, 0x30);
            if (n < 3 || n > 4096 || !args || get<int>(args, 0) != 2061 || get<int>(args, 4) != 0) continue;
            const auto row = get<uint32_t>(effect, 0x1c);
            if (require_cast_context && row != 320) {
                uint32_t last_caster = 0, last_spell = ~0u;
                if ((row != 25 && row != ~0u) || !kja_grip_native::read_cast_at(body, last_caster, last_spell) ||
                    last_caster != actor || last_spell != 25)
                    continue;
            }
            const auto id = get<uint64_t>(effect, 0);
            if (!id) continue;
            if (used == 8) return -1;
            found[used++] = id;
        }
        return used;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

inline void start_destruction_palm(uint32_t actor, uint32_t area, uint32_t seq) {
    const auto& cb = combat_stream.state;
    const auto& request = ::forcevisible139::dispatch_target;
    if (kja_modb::campaign_session.campaign != kja_modb::Campaign::k1 || !enabled || !live() || cb.player_id != actor ||
        cb.area_id != area || cb.player_hp <= 0 || request.actor != actor || request.area != area ||
        request.epoch != cb.host_epoch || !request.cast || kja_force02::cast_spell != 320)
        return;
    auto& p = destruction_palm;
    p = {};
    p.caster = judgment_native::physical_body(actor);
    const auto server = kja_cb_native::server();
    if (!server || !p.caster.root || p.caster.hp <= 0 || p.caster.area != area) return;
    p.actor = actor;
    p.area = area;
    p.epoch = cb.host_epoch;
    p.cast = request.cast;
    p.seq = seq;
    p.start = GetTickCount();
    for (unsigned i = 0; i < cb.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& a = cb.entities[i];
        if (!kja_cb::valid(a) || !a.generation || !judgment_native::live_actor(server, a.object_id)) continue;
        const auto body = judgment_native::physical_body(a.object_id);
        if (!body.root || body.hp <= 0 || body.area != area) continue;
        auto& candidate = p.recipients[p.count];
        const int n = destruction_beams(body.creature, actor, false, candidate.prior);
        if (n < 0) continue;
        candidate.body = body;
        candidate.id = a.object_id;
        candidate.generation = a.generation;
        candidate.prior_count = unsigned(n);
        candidate.height = a.height;
        ++p.count;
    }
}

inline bool destruction_palm_ready(uint32_t now) {
    auto& p = destruction_palm;
    const auto& cb = combat_stream.state;
    if (!p.cast) return false;
    const auto caster = judgment_native::physical_body(p.actor);
    if (!enabled || !live() || p.actor != cb.player_id || p.area != cb.area_id || p.epoch != cb.host_epoch ||
        cb.player_hp <= 0 || p.cast != judgment_native::current_cast || now - p.start >= 1250u ||
        !judgment_policy::same_body(p.caster, caster) || caster.hp <= 0) {
        p.cast = 0;
        return false;
    }
    return p.count && now - p.start >= 275u;
}
inline void draw_destruction_palm(Point eye, uint32_t now) {
    auto& p = destruction_palm;
    const auto& cb = combat_stream.state;
    float coords[3]{};
    using kja_bhabil_classic::cable_node;
    if (!cable_node(p.actor, "handconjure", coords) && !cable_node(p.actor, "lhand_g", coords)) return;
    const Point source{coords[0], coords[1], coords[2]};
    if (!point_ok(source)) return;
    for (unsigned i = 0; i < p.count; ++i) {
        auto& a = p.recipients[i];
        const auto body = judgment_native::physical_body(a.id);
        if (!judgment_policy::victim_current(a.body, body, a.generation, judgment_native::listed_generation(cb, a.id),
                                             p.actor, true))
            continue;
        if (!a.beam) {
            uint64_t current[8]{};
            const int n = destruction_beams(body.creature, p.actor, true, current);
            for (int j = 0; j < n; ++j)
                if (judgment_policy::new_marker(current[j], a.prior, a.prior_count)) {
                    a.beam = current[j];
                    a.observed = now;
                    break;
                }
        }
        if (!a.beam || now - a.observed >= 520u) continue;
        float chest[3]{};
        if (!cable_node(a.id, "torsoUpr_g", chest) && !cable_node(a.id, "torso_g", chest)) {
            if (!std::isfinite(a.height) || a.height <= 0.f || !kja_holster01_native::world_pos(body.root, chest))
                continue;
            chest[2] += .55f * a.height;
        }
        const Point target{chest[0], chest[1], chest[2]};
        if (!point_ok(target)) continue;
        const auto delta = target - source;
        if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z < .0001f) continue;
        draw_lightning({judgment, a.observed, source, target, 2.25f}, eye, float(now - a.observed) / 520.f,
                       p.cast ^ a.id, true);
        if (!a.logged) {
            a.logged = true;
            log("FOUNDRY202 destruction_palm cast=%u seq=%u actor=%08x target=%08x gen=%u visual=2061 effect=%016llx from=%.3f,%.3f,%.3f to=%.3f,%.3f,%.3f",
                p.cast, p.seq, p.actor, a.id, a.generation, (unsigned long long)a.beam, source.x, source.y, source.z,
                target.x, target.y, target.z);
        }
    }
}

inline unsigned collect(Slot* active, uint32_t now) {
    const auto& cb = combat_stream.state;
    auto& c = kjfp::channel();
    if (!c.lock()) return 0;
    const auto& s = *c.p;
    unsigned count = 0;
    if (s.pid == GetCurrentProcessId() && kjfp::fresh(s) && s.area == cb.area_id && s.player == cb.player_id)
        if (auto* m = view(false))
            for (const auto& x : m->slots) {
                const auto& p = x.permit;
                if (p.pid != s.pid || p.cast != s.cast || p.area != s.area || p.actor != s.player ||
                    p.epoch != cb.host_epoch || p.kind == kjfp::judge || !sample_ok(x, now))
                    continue;
                const bool same = p.target == p.actor
                                      ? p.generation == cb.host_epoch
                                      : current_actor(p.target, p.generation, x.sample.stage == shatter);
                if (same) active[count++] = x;
            }
    c.unlock();
    return count;
}
inline void overlay(uintptr_t mi, float dt) {
    if (enabled && GetCurrentThreadId() == game_thread && last_frame != frame && live() && wglGetCurrentContext()) {
        const auto now = GetTickCount();
        Slot active[KJA_CB_ENTITIES + 8]{};
        const auto native_count = collect_judgment(active, now);
        const auto count = native_count + collect(active + native_count, now);
        const bool palm = destruction_palm_ready(now);
        if (count || palm) {
            GLint viewport[4]{}, draw_buffer = 0, fbo = 0, depth = 0;
            glGetIntegerv(GL_VIEWPORT, viewport);
            glGetIntegerv(GL_DRAW_BUFFER, &draw_buffer);
            glGetIntegerv(GL_DEPTH_BITS, &depth);
            if (kja_sabervfx05_gl::proc("glBindFramebuffer") || kja_sabervfx05_gl::proc("glBindFramebufferEXT"))
                glGetIntegerv(0x8ca6, &fbo); // GL_DRAW_FRAMEBUFFER_BINDING (EXT: FRAMEBUFFER_BINDING)
            const bool back = draw_buffer == GL_BACK || draw_buffer == GL_BACK_LEFT;
            kja_fpmuzzle::Camera camera{};
            if (back && !fbo && depth > 0 && gunworld01::camera(viewport[2], viewport[3], camera)) {
                const Point eye = {float(camera.eye.x), float(camera.eye.y), float(camera.eye.z)};
                if (kja_sabervfx05_gl::render(camera, [&](auto&) {
                        if (palm) draw_destruction_palm(eye, now);
                        for (unsigned i = 0; i < count; ++i)
                            draw_sample(active[i].sample, eye, now, active[i].permit.serial);
                    })) {
                    last_frame = frame;
                    for (unsigned i = 0; i < count; ++i) {
                        const auto& p = active[i].permit;
                        const auto stage = active[i].sample.stage;
                        if (stage == judgment) {
                            if (!log_judgment(active[i])) continue;
                        } else {
                            const auto signature = p.serial * 8u + stage;
                            if (logged[p.serial % 8] == signature) continue;
                            logged[p.serial % 8] = signature;
                        }
                        log("FORCEVISIBLE139 host_submit cast=%u serial=%u target=%08x gen=%u stage=%u viewport=%dx%d depth=%d",
                            p.cast, p.serial, p.target, p.generation, stage, viewport[2], viewport[3], depth);
                    }
                }
            }
        }
    }
    if (previous) previous(mi, dt);
}
inline void configure(const wchar_t* ini) {
    enabled = GetPrivateProfileIntW(L"kja", L"force_visible139", 1, ini) != 0;
    configure_impact(ini);
    ::forcevisible139::retail_flame = retail_flame;
    kja_heal01::destruction_presentation = start_destruction_palm;
    previous = kja_hud02::runtime.overlay;
    kja_hud02::runtime.overlay = overlay;
    log("FORCEVISIBLE139 config enabled=%d route=KOTOR_HUD_world retail_flame=2053", int(enabled));
}
}
