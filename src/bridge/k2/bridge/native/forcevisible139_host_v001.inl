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
        if (count) {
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
    previous = kja_hud02::runtime.overlay;
    kja_hud02::runtime.overlay = overlay;
    log("FORCEVISIBLE139 config enabled=%d route=KOTOR_HUD_world retail_flame=2053", int(enabled));
}
}
