// Source-only private bridge successor; included after the actual FPVM01 implementation.
#include "kja_charge_mapping_GUNPLAY01_v002.h"
#include "kja_charge_gl_GUNPLAY01_v001.h"
namespace gunplay01 {
// GUNPLAYSOUND01 pure bounded resource parser.
inline bool shot_reference(const wchar_t* value, unsigned count, char (&target)[17]) {
    if (!value || count < 1 || count > 16 || value[count] != 0) return false;
    char parsed[17]{};
    for (unsigned n = 0; n < count; ++n) {
        const auto c = value[n];
        if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'_'))
            return false;
        parsed[n] = char(c);
    }
    memcpy(target, parsed, sizeof parsed);
    return true;
}
// GUNPLAYSOUND01 parser end.
kja_charge_feedback::Map map;
kja_charge_feedback::Config config{};
kja_fire_charge::Presenter presenter;
kja_charge_gl::Textures textures;
bool enabled = false, resources_admitted = false;
uint64_t session = 0;
struct Prepared {
    bool active = false, ball = false, laser = false;
    uint64_t pass = 0;
    unsigned elapsed_ms = 0;
    kja_fpmuzzle::Context context{};
    kja_fpmuzzle::Camera world{};
    kja_fpmuzzle::V muzzle{}, endpoint{};
} prepared;
struct Beam {
    bool active = false;
    kja_fpmuzzle::Context context{};
    kja_fpmuzzle::V from{}, to{};
    uint64_t born_ms = 0;
} beam;
uint64_t drawn_pass = 0;
unsigned suppressed = 0, grains = 0, ball_draws = 0, laser_draws = 0, shot_draws = 0;
void clear() {
    prepared = {};
    presenter.stop();
    drawn_pass = 0;
}
}
// gunplay01_prepare/draw are hosted on the private viewmodel, which only runs on recipe-row bodies; standard bodies use
// the body-arms path, and gunplay01_disruptor has no caller at all. This host presents the same JA charge status from
// the WORLD weapon muzzle (VFX01 muzzle: the equipped item's bullethook) with the world camera whenever the viewmodel
// is not presenting: first person on body arms and third person. Visual and sound only; no shot, target, hit or damage.
namespace gunworld01 {
bool enabled = true, hooked = false, first_logged = false;
kja_fire_charge::Presenter presenter;
uint64_t pass = 0, last_log_ms = 0;
unsigned balls = 0, lasers = 0, beams = 0, grains = 0, camera_refused = 0, muzzle_refused = 0, logged_total = 0;
bool beam_on = false;
kja_fpmuzzle::V beam_from{}, beam_to{};
uint64_t beam_ms = 0;
kja_fpmuzzle::V last_end{};
uint64_t last_end_ms = 0;
unsigned beam_arms = 0, beam_hitscan = 0, beam_ends = 0, beam_skips = 0;
uint32_t beam_projectile = 0; // Last valid sniper aim point; armed projectile
kja_int03_hud::Overlay previous = nullptr;
bool muzzle(uint32_t hand, uint32_t item, kja_vec3& at) {
    __try {
        const auto& w = hand ? polled_equipment.left : polled_equipment.right;
        if (!item || w.object_id != item) return false;
        const uintptr_t cc = kja_vfx_native::creature(kja_vfx_native::client());
        const char* hook = "bullethook";
        return cc && kja_vfx_native::muzzle(cc, w.object_id, hand != 0, at, hook) != 0 && kja::finite(at);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool camera(int w, int h, kja_fpmuzzle::Camera& out) {
    __try {
        const uintptr_t mod = cam_module();
        const uintptr_t cam = mod ? kja_testkit_native::at<uintptr_t>(mod, 0x40) : 0;
        return cam && kja_fppose_native::Native::snapshot_camera(cam, w, h, out, true) && kja_fpmuzzle::valid(out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}
#include "power_blast_PBLAST01_v001.inl"
void gunworld01_overlay(uintptr_t mi, float dt);
bool gunworld01_beam(const kja_vfx_event& e, const kja_vec3& origin);
void gunworld01_beam_end(uint32_t projectile, const kja_vec3& at);
void gunplay01_configure(const wchar_t* ini) {
    gunplay01::enabled = GetPrivateProfileIntW(L"kja", L"gunplay_charge01", 0, ini) != 0;
    kja_blaster_native::gunplay_independent =
        GetPrivateProfileIntW(L"kja", L"blaster13j_fire_independent", 1, ini) != 0;
    kja_blaster_native::gunplay_controller = gunplay01::enabled;
    log("BLASTER13J config fire_independent=%d charge_controller=%d mode_key_conflict_keeps_sprint=1",
        int(kja_blaster_native::gunplay_independent), int(kja_blaster_native::gunplay_controller));
    // Default false until the exact source audio grains/images/native call sites pass resource/native qualification. An
    // INI comment is not admission.
    gunplay01::resources_admitted = GetPrivateProfileIntW(L"kja", L"gunplay_charge_assets01", 0, ini) != 0;
    gunplay01::session = (kja::now() ^ uint64_t(GetCurrentProcessId())) | 1ull;
    vfx01.gunplay_mode_assets = gunplay01::enabled && gunplay01::resources_admitted;
    gunworld01::enabled = GetPrivateProfileIntW(L"kja", L"gunplay_world01", 1, ini) != 0;
    if (gunplay01::enabled && gunworld01::enabled && !gunworld01::hooked) {
        gunworld01::hooked = true;
        gunworld01::previous = kja_hud02::runtime.overlay;
        kja_hud02::runtime.overlay = gunworld01_overlay;
        vfx01.gunplay_beam = gunworld01_beam;
        vfx01.gunplay_beam_end = gunworld01_beam_end;
    }
    log("GUNWORLD01 config enabled=%d hooked=%d (charge ball, sight line and disruptor beam from the world weapon muzzle when the viewmodel is not presenting)",
        int(gunworld01::enabled && gunplay01::enabled), int(gunworld01::hooked));
    strcpy_s(vfx01.gunplay_sniper_shot, "cb_sh_hvybl1");
    if (vfx01.gunplay_mode_assets) {
        wchar_t shot[18]{};
        char parsed[17]{};
        const unsigned count = GetPrivateProfileStringW(L"kja", L"mode_sniper_shot", L"cb_sh_hvybl1", shot, 18, ini);
        if (gunplay01::shot_reference(shot, count, parsed)) strcpy_s(vfx01.gunplay_sniper_shot, parsed);
    }
}
void gunplay01_frame() {
    using namespace gunplay01;
    namespace bn = kja_blaster_native;
    if (!enabled) return;
    if (!map.open(true)) {
        clear();
        return;
    }
    kja_charge_feedback::Config c{};
    c.session = session;
    c.qpc = kja::now();
    const auto& state = combat_stream.state;
    c.id = {state.host_epoch,
            state.area_id,
            polled_equipment.player_id,
            polled_equipment.revision,
            polled_equipment.right.object_id,
            polled_equipment.left.object_id,
            polled_equipment.right.weapon_class,
            polled_equipment.left.weapon_class,
            bn::gunplay_independent ? bn::state.profile.primary : bn::modes.selected};
    c.enabled = resources_admitted && input02_active && party01_valid && input02_drawn && !host.gui && !host.paused &&
                        !host.scripted_reason && state.player_id == c.id.actor && state.player_hp > 0 &&
                        (bn::mode_enabled || (bn::gunplay_independent && bn::gunplay_controller &&
                                              bn::state.profile.primary == bn::state.profile.alternate)) &&
                        bn::state.enabled &&
                        (!bn::gunplay_independent ||
                         (bn::state.epoch == c.id.epoch && kja_blaster::profile_ok(bn::state.profile) &&
                          kja_blaster::ranged(polled_equipment.right.weapon_class == KJA_W_NONE
                                                  ? polled_equipment.left.weapon_class
                                                  : polled_equipment.right.weapon_class))) &&
                        bn::state.player == c.id.actor && bn::state.revision == c.id.revision &&
                        kja_cb::fresh(state.qpc, kja::now(), kja::frequency()) &&
                        kja_cb::fresh(bn::state.qpc, kja::now(), kja::frequency())
                    ? 1u
                    : 0u;
    config = c;
    kja_charge_feedback::publish(map.data->config, c);
    if (kja_blaster13j::trace) {
        static uint32_t oe = ~0u, oa = 0, orr = 0, om = ~0u, ox = 0;
        if (oe != c.enabled || oa != c.id.actor || orr != c.id.revision ||
            om != c.id.mode) { // 13k: the epoch alone changes every frame; log real policy changes only
            oe = c.enabled;
            oa = c.id.actor;
            orr = c.id.revision;
            om = c.id.mode;
            ox = c.id.epoch;
            log("BLASTER13J fire_policy enabled=%u independent=%d mode_key=%d mode=%u paired=%d actor=%08x rev=%u epoch=%u",
                c.enabled, int(bn::gunplay_independent), int(bn::mode_enabled), c.id.mode,
                int(bn::state.profile.primary == bn::state.profile.alternate), c.id.actor, c.id.revision, c.id.epoch);
        }
    }
    if (!c.enabled) {
        clear();
        beam = {};
        if (pblast01::enabled) pblast01::clear();
    }
}
void gunplay01_prepare(const kja_fpmuzzle::Context& context, uint64_t pass, const kja_fpmuzzle::Camera& world) {
    using namespace gunplay01;
    prepared = {};
    prepared.context = context;
    prepared.pass = pass;
    prepared.world = world;
    drawn_pass = 0;
    if (!enabled || !resources_admitted || !map.data || !context.valid() || !pass ||
        GetCurrentThreadId() != game_thread) {
        presenter.stop();
        return;
    }
    kja_charge_feedback::Status status{};
    if (!kja_charge_feedback::read(map.data->status, status) ||
        !kja_charge_feedback::valid(status, config, kja::now(), kja::frequency()) || status.id.actor != context.actor ||
        status.id.epoch != context.epoch || status.id.area != context.area || status.id.revision != context.revision ||
        status.item != context.item[status.hand]) {
        ++suppressed;
        presenter.stop();
        return;
    }
    kja_fpmuzzle::Camera preview{};
    kja_fpmuzzle::V muzzle{}, origin{};
    if (!fpvm01_ops.current_pose(frame, pass, preview, status.hand, muzzle) ||
        kja_fpmuzzle::projected_origin(muzzle, preview, world, origin) != kja_fpmuzzle::Mapping::ready ||
        fpvm01_obstruction(context, world.eye, origin).state != kja_fpmuzzle::Clearance::clear) {
        ++suppressed;
        presenter.stop();
        return;
    }
    kja_fpmuzzle::V endpoint{status.endpoint_m[0], status.endpoint_m[1], status.endpoint_m[2]};
    if (status.id.mode == kja_fire_charge::Sniper) {
        const auto hit = fpvm01_obstruction(context, origin, endpoint);
        if (hit.state == kja_fpmuzzle::Clearance::unknown) {
            ++suppressed;
            presenter.stop();
            return;
        }
        if (hit.state == kja_fpmuzzle::Clearance::blocked) endpoint = hit.hit;
    }
    kja_fire_charge::Presentation p{};
    p.id = status.id;
    p.episode = status.episode;
    p.hand = status.hand;
    p.item = status.item;
    p.observed_ms = int64_t(GetTickCount64());
    p.active = true;
    p.muzzle_ready = true;
    p.visible_allowed = true;
    p.prepared_pass = pass;
    const auto intent = presenter.step(p, p.observed_ms);
    prepared = {intent.update, intent.ball, intent.laser, pass, status.elapsed_ms, context, world, origin, endpoint};
    if (intent.grain) {
        // <=100ms own-source grains, no unqualified stop-voice call. Cancelling stops future grains; a single <=100ms
        // tail may remain audible.
        static const char* names[] = {"kcg1_bry0", "kcg1_bry1", "kcg1_bry2", "kcg1_bry3", "kcg1_bry4"};
        const unsigned n = std::min(4u, status.elapsed_ms / 200u);
        grains += kja_vfx_native::sound(names[n], kja_fpmuzzle::native(origin)) ? 1u : 0u;
    }
}
void gunplay01_disruptor(const kja_vfx_event& e, const kja_fpmuzzle::Emission* emission) {
    using namespace gunplay01;
    if (!enabled || !resources_admitted || !emission || !config.enabled || e.owner != config.id.actor ||
        e.epoch != config.id.epoch || e.revision != config.id.revision ||
        e.item_id != ((e.flags & KJA_VFX_LEFT) ? config.id.left : config.id.right) ||
        (e.reserved2 & 0xfff0000fu) != 0xf1a00002u || (e.flags & KJA_VFX_HITSCAN) == 0)
        return;
    // Called only by accepted FIRE/current prepared muzzle emission. No new target, shot, sound, hit or damage is
    // generated here.
    beam = {true, fpvm01_muzzle_context(fpvm01_equipped(1, 1, 0, false)), emission->origin,
            kja_fpmuzzle::vec(e.endpoint), GetTickCount64()};
}
void gunplay01_draw(const kja_fpmuzzle::Context& context, uint64_t pass) {
    using namespace gunplay01;
    if (!enabled || !resources_admitted || !context.valid() || GetCurrentThreadId() != game_thread ||
        drawn_pass == pass)
        return;
    const bool charging = prepared.active && prepared.pass == pass && prepared.context.same(context);
    const auto now = GetTickCount64();
    const bool shot = beam.active && beam.context.session == context.session && beam.context.load == context.load &&
                      beam.context.epoch == context.epoch && beam.context.actor == context.actor &&
                      beam.context.area == context.area && beam.context.revision == context.revision &&
                      now >= beam.born_ms && now - beam.born_ms < 120;
    if (!charging && !shot) return;
    const double scale = shared ? shared->units_per_metre : 0;
    if (!std::isfinite(scale) || scale <= 0) return;
    kja_fpmuzzle::Camera camera = prepared.world;
    if (!prepared.context.same(context) || prepared.pass != pass || !kja_fpmuzzle::valid(camera)) return;
    drawn_pass = pass;
    kja_charge_gl::render(camera, textures, [&](auto& gl) {
        if (charging && prepared.ball) {
            if (pblast01::enabled) {
                pblast01::charge(gl, camera, prepared.muzzle, prepared.elapsed_ms);
                ++ball_draws;
            } else {
                const double r = 3. * std::min(1., prepared.elapsed_ms * .001) / scale;
                ball_draws += gl.sprite(camera, prepared.muzzle, r, .7f) ? 1u : 0u;
            }
        }
        if (charging && prepared.laser)
            laser_draws += gl.beam(camera, prepared.muzzle, prepared.endpoint, .025, .65f) ? 1u : 0u;
        if (shot) {
            const double t = (now - beam.born_ms) / 120.;
            const double width = (.1 + (4. - .1) * t) / scale;
            shot_draws += gl.beam(camera, beam.from, beam.to, width, float(1. - t)) ? 1u : 0u;
        }
    });
}
bool gunworld01_beam(const kja_vfx_event& e, const kja_vec3& origin) {
    namespace gw = gunworld01;
    if (!gw::enabled || !gunplay01::enabled || !gunplay01::resources_admitted || !kja::finite(origin)) return false;
    const uint64_t now_ms = GetTickCount64();
    // (s12rc2 driven test): the disruptor rifle's Sniper Shot is JA's native hitscan disruptor, an untagged hitscan
    // FIRE.
    {
        namespace bn = kja_blaster_native;
        const bool tagged = (e.reserved2 & 0xfff0000fu) == 0xf1a00002u;
        const bool sniper_hitscan =
            (e.flags & KJA_VFX_HITSCAN) != 0 && bn::mode_enabled && bn::modes.selected == 2u; // 2 = Sniper Shot
        if (!tagged && !sniper_hitscan) {
            ++gw::beam_skips;
            return false;
        }
    }
    // Hitscan events carry the endpoint; a bolt uses the last sight-line aim point, else 60 m along its velocity.
    const double ex = double(e.endpoint.x) - origin.x, ey = double(e.endpoint.y) - origin.y,
                 ez = double(e.endpoint.z) - origin.z;
    const bool hitscan = kja::finite(e.endpoint) &&
                         (e.endpoint.x != 0.f || e.endpoint.y != 0.f || e.endpoint.z != 0.f) &&
                         ex * ex + ey * ey + ez * ez > .25;
    kja_fpmuzzle::V to{};
    if (hitscan)
        to = kja_fpmuzzle::vec(e.endpoint);
    else if (gw::last_end_ms && now_ms - gw::last_end_ms < 2500)
        to = gw::last_end;
    else {
        const double vl = std::sqrt(double(e.velocity.x) * e.velocity.x + double(e.velocity.y) * e.velocity.y +
                                    double(e.velocity.z) * e.velocity.z);
        if (!(vl > 1e-3) || !std::isfinite(vl)) return false;
        to = {origin.x + e.velocity.x / vl * 60., origin.y + e.velocity.y / vl * 60.,
              origin.z + e.velocity.z / vl * 60.};
    }
    gw::beam_from = kja_fpmuzzle::vec(origin);
    gw::beam_to = to;
    gw::beam_ms = now_ms;
    gw::beam_on = true;
    gw::beam_projectile = e.projectile;
    ++gw::beam_arms;
    gw::beam_hitscan += hitscan ? 1u : 0u;
    return true;
}
void gunworld01_beam_end(uint32_t projectile, const kja_vec3& at) { // The true end of the beam shot
    namespace gw = gunworld01;
    if (!gw::beam_on || !projectile || projectile != gw::beam_projectile || !kja::finite(at)) return;
    gw::beam_to = kja_fpmuzzle::vec(at);
    ++gw::beam_ends;
}
void gunworld01_overlay(uintptr_t mi, float dt) {
    namespace gw = gunworld01;
    if (gw::previous) gw::previous(mi, dt);
    using namespace gunplay01;
    if (!gw::enabled || !enabled || !resources_admitted || GetCurrentThreadId() != game_thread ||
        !wglGetCurrentContext())
        return;
    const uint64_t now_ms = GetTickCount64();
    const bool viewmodel =
        !strcmp(fpr_vm_stage_last, "presenting"); // the private viewmodel owns the charge visuals while it presents
    kja_charge_feedback::Status status{};
    kja_vec3 at{};
    const bool have = !viewmodel && map.data && config.enabled && kja_charge_feedback::read(map.data->status, status) &&
                      kja_charge_feedback::valid(status, config, kja::now(), kja::frequency()) &&
                      status.id.actor == polled_equipment.player_id;
    const bool muzzle_ok = have && gw::muzzle(status.hand, status.item, at);
    if (have && !muzzle_ok) ++gw::muzzle_refused;
    kja_fire_charge::PresentationOutput intent{};
    if (muzzle_ok) {
        kja_fire_charge::Presentation p{};
        p.id = status.id;
        p.episode = status.episode;
        p.hand = status.hand;
        p.item = status.item;
        p.observed_ms = int64_t(now_ms);
        p.active = true;
        p.muzzle_ready = true;
        p.visible_allowed = true;
        p.prepared_pass = ++gw::pass;
        intent = gw::presenter.step(p, int64_t(now_ms));
    } else
        gw::presenter.stop();
    if (intent.grain) {
        static const char* names[] = {"kcg1_bry0", "kcg1_bry1", "kcg1_bry2", "kcg1_bry3", "kcg1_bry4"};
        gw::grains += kja_vfx_native::sound(names[std::min(4u, status.elapsed_ms / 200u)], at) ? 1u : 0u;
    }
    const bool charging = muzzle_ok && intent.update && (intent.ball || intent.laser);
    if (gw::beam_on && (now_ms < gw::beam_ms || now_ms - gw::beam_ms >= 450))
        gw::beam_on = false; // 450 ms (GUNWORLD02: 300, before 120)
    if (muzzle_ok && status.id.mode == kja_fire_charge::Sniper && status.endpoint_valid == 1) {
        gw::last_end = {status.endpoint_m[0], status.endpoint_m[1], status.endpoint_m[2]};
        gw::last_end_ms = now_ms;
    }
    if (charging || gw::beam_on || (pblast01::enabled && config.enabled && pblast01::visible(now_ms))) {
        const double scale = shared ? shared->units_per_metre : 0;
        GLint vp[4]{};
        glGetIntegerv(GL_VIEWPORT, vp);
        kja_fpmuzzle::Camera world{};
        if (!std::isfinite(scale) || scale <= 0 || vp[2] < 320 || vp[3] < 240 || !gw::camera(vp[2], vp[3], world))
            ++gw::camera_refused;
        else {
            const kja_fpmuzzle::V muzzle = kja_fpmuzzle::vec(at),
                                  endpoint{status.endpoint_m[0], status.endpoint_m[1], status.endpoint_m[2]};
            kja_charge_gl::render(world, textures, [&](auto& gl) {
                if (charging && intent.ball) {
                    if (pblast01::enabled) {
                        pblast01::charge(gl, world, muzzle, status.elapsed_ms);
                        ++gw::balls;
                    } else {
                        const double r = (2.5 + 5.5 * std::min(1., status.elapsed_ms * .001)) / scale;
                        gw::balls += gl.sprite(world, muzzle, r, .9f) ? 1u : 0u;
                    }
                } // 6-20 cm (was 0-7.6 cm)
                if (charging && intent.laser)
                    gw::lasers += gl.beam(world, muzzle, endpoint, .04, .95f) ? 1u : 0u; // 4 cm, near opaque
                if (gw::beam_on) {
                    const double t = double(now_ms - gw::beam_ms) / 450.;
                    gw::beams +=
                        gl.beam(world, gw::beam_from, gw::beam_to, (4.5 + 8. * t) / scale, float(1. - t * t))
                            ? 1u
                            : 0u; // 11-32 cm for 450 ms; the 5-15 cm beam read as a thin line in the driven tests
                    if (t < .5) gl.sprite(world, gw::beam_from, (6. + 10. * t) / scale, float(1. - 2. * t));
                } // 5-15 cm beam for 300 ms + a muzzle burst (the beam shot has no bolt, so no K2 flash)
                if (pblast01::enabled && config.enabled) pblast01::draw(gl, world, now_ms);
            });
        }
    }
    const unsigned total = gw::balls + gw::lasers + gw::beams + gw::grains + gw::camera_refused + gw::muzzle_refused +
                           gw::beam_arms + gw::beam_skips;
    if (total != gw::logged_total && (!gw::first_logged || now_ms - gw::last_log_ms >= 5000)) {
        gw::first_logged = true;
        gw::logged_total = total;
        gw::last_log_ms = now_ms;
        log("GUNWORLD01 status balls=%u lasers=%u beams=%u grains=%u camera_refused=%u muzzle_refused=%u mode=%u hand=%u elapsed_ms=%u muzzle=(%.2f,%.2f,%.2f) viewmodel=%d beam_arms=%u hitscan=%u ends=%u skips=%u (GUNWORLD03)",
            gw::balls, gw::lasers, gw::beams, gw::grains, gw::camera_refused, gw::muzzle_refused,
            unsigned(status.id.mode), unsigned(status.hand), unsigned(status.elapsed_ms), at.x, at.y, at.z,
            int(viewmodel), gw::beam_arms, gw::beam_hitscan, gw::beam_ends, gw::beam_skips);
    }
}
