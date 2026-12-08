// Included inside sabervfx03c after the unchanged look-2 draw helpers.
struct Motion06 {
    kja_sabervfx06::Flight path{};
    uint32_t sequence = 0;
    double last_render_ms = -1, max_render_ms = 0;
    unsigned renders = 0, extrapolated = 0, capped = 0;
    bool returned = false;
};
Motion06 motion06{};
kja_sabervfx06::Settings tune06{};
void reset_motion06() {
    motion06 = {};
}
kja_pose::V cpu06(V p) {
    return {p.x, p.y, p.z};
}
V gpu06(kja_pose::V p) {
    return {p.x, p.y, p.z};
}
// Same re-resolution, fields and calls as weapon, without walking the model meshes every render. Values only cross into
// the CPU interpolation buffer.
bool held_pose06(T& out) {
    __try {
        using namespace kja_vfx_native;
        const auto& w = polled_equipment.right;
        if (!saber(w.weapon_class) || w.object_id != flight.item[0]) return false;
        const auto srv = kja_cb_native::server(),
                   c = srv ? kja_cb_native::creature(srv, polled_equipment.player_id) : 0;
        const auto cc = c ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x58ae90)(c) : 0;
        if (!cc || (at<uint32_t>(cc, 4) & 0x7fffffffu) != (polled_equipment.player_id & 0x7fffffffu)) return false;
        const uint32_t equipped = reinterpret_cast<uint32_t(__thiscall*)(void*, int)>(0x76e610)(ptr(cc), 0x10);
        if ((equipped & 0x7fffffffu) != (w.object_id & 0x7fffffffu)) return false;
        const auto it = item(client(), equipped);
        if (!it || (at<uint32_t>(it, 0x14) & 0x7fffffffu) != (equipped & 0x7fffffffu) ||
            (at<uint32_t>(it, 0x160) & 0x7fffffffu) != (polled_equipment.player_id & 0x7fffffffu) ||
            at<int>(it, 0x19c) != 1)
            return false;
        const auto animation = at<uintptr_t>(it, 0x78);
        if (!animation) return false;
        const auto gob = vf<uintptr_t(__thiscall*)(uintptr_t, int)>(animation, 8)(animation, 0xff);
        if (!gob || !at<uintptr_t>(gob, 0x84)) return false;
        float q[4]{};
        kja_vec3 p{};
        memcpy(q, ptr(gob + 0xb0), sizeof(q));
        memcpy(&p, ptr(gob + 0xa4), sizeof(p));
        double n = 0;
        for (float v : q) n += double(v) * v;
        const float scale = at<float>(gob, 0x1e0);
        if (!std::isfinite(n) || std::fabs(n - 1) > .02 || !std::isfinite(scale) || std::fabs(scale - 1) > .001)
            return false;
        out = kja_pose::quaternion(q[1], q[2], q[3], q[0]);
        out.p = {p.x, p.y, p.z};
        return kja_pose::finite(out.p);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void prepare_launch06() {
    if (look05.look != 3) return;
    flight = {};
    reset_motion06();
    seen_throw = kja_throw::rt.st.sequence;
    Weapon w{};
    uint32_t colour = 0;
    const double total = flight_time(kja_throw::rt.st.spell);
    const char* refusal = nullptr;
    if (!thrown || throw_gain <= 0 || !sabervfx01::live())
        refusal = "presentation_disabled";
    else if (total <= 0)
        refusal = "invalid_native_CastTime";
    else if (!weapon(polled_equipment.player_id, polled_equipment.right, 0, w))
        refusal = "fresh_launch_weapon_unavailable";
    else if (!native_colour05(0, colour))
        refusal = "native_item_colour_unavailable";
    if (refusal) {
        log("SABERVFX06 admission_refused seq=%u reason=%s", seen_throw, refusal);
        return;
    }
    auto& path = motion06.path;
    const auto& first = w.geometry.blade[0];
    T local{};
    for (unsigned j = 0; j < 9; ++j) local.r[j] = first.model.r[j];
    path.begin(w.world, cpu06(kja_fpmuzzle::vec(kja_throw::rt.presentation_target)), kja_pose::rotate(local, {0, 0, 1}),
               total, look05.spin_ms);
    path.blades = w.geometry.count;
    for (unsigned b = 0; b < path.blades; ++b) {
        const auto& blade = w.geometry.blade[b];
        T m{};
        for (unsigned j = 0; j < 9; ++j) m.r[j] = blade.model.r[j];
        m.p = {blade.model.p.x, blade.model.p.y, blade.model.p.z};
        path.base[b] = m.p;
        path.tip[b] = m.p + kja_pose::rotate(m, {0, 0, 1}) * blade.length;
    }
    motion06.sequence = seen_throw;
    flight.active = true;
    flight.sequence = seen_throw;
    flight.start = launch_qpc;
    flight.out_ms = flight.back_ms = total * .5;
    flight.origin[0] = point(w.world.p);
    flight.target = gpu06(path.target);
    flight.normal = gpu06(path.normal);
    flight.handmask = 1;
    flight.mask = path.blades == 2 ? 3u : 1u;
    flight.colour[0] = colour;
    flight.item[0] = polled_equipment.right.object_id;
    log("SABERVFX06 launch v001 seq=%u look=3 source=K2_held_weapon stamp=bridge_QPC flight=analytic_CastTime object_bound=0 out_ms=%.1f back_ms=%.1f hands=1 blades=%u colour=%u texture=%s origin=(%.3f,%.3f,%.3f) target=(%.3f,%.3f,%.3f)",
        flight.sequence, flight.out_ms, flight.back_ms, flight.mask, KJA_COLOR_ENUM(colour),
        kja_sabervfx05_assets::textures[kja_sabervfx05::texture_family(colour)].name, path.launch.p.x, path.launch.p.y,
        path.launch.p.z, path.target.x, path.target.y, path.target.z);
}
Frame frame06(const kja_sabervfx06::Pose& pose, uint64_t now) {
    Frame f{};
    f.qpc = now;
    f.mask = flight.mask;
    f.weight = 1;
    f.center[0] = gpu06(pose.world.p);
    for (unsigned b = 0; b < motion06.path.blades; ++b) {
        f.base[b] = gpu06(motion06.path.root(pose, b));
        f.tip[b] = gpu06(motion06.path.end(pose, b));
    }
    return f;
}
void arcs06(double age, double frame_ms, float alpha) {
    if (look05.arc_ms <= 0 || look05.arc_alpha <= 0 || alpha <= 0) return;
    constexpr unsigned steps = 32, bands = 4;
    const double exposure = std::min(age, std::min(100., std::max(look05.arc_ms, frame_ms * tune06.shutter)));
    kja_sabervfx06::Pose history[steps + 1]{};
    for (unsigned i = 0; i <= steps; ++i) history[i] = motion06.path.solve(age - exposure * i / steps, tune06);
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    for (unsigned b = 0; b < motion06.path.blades; ++b)
        for (unsigned i = 0; i < steps; ++i)
            for (unsigned band = 0; band < bands; ++band) {
                auto vertex = [&](unsigned sample, unsigned radial) {
                    const double u = double(sample) / steps, t = double(radial) / bands;
                    const auto& pose = history[sample];
                    const auto root = motion06.path.root(pose, b), tip = motion06.path.end(pose, b);
                    const auto p = root + (tip - root) * (look05.arc_inner + (1 - look05.arc_inner) * t);
                    chroma05(flight.colour[0], alpha * float(look05.arc_alpha * (1 - u) * (1 - u) * 4 * t * (1 - t)));
                    sabervfx01::vertex(gpu06(p));
                };
                vertex(i, band);
                vertex(i + 1, band);
                vertex(i + 1, band + 1);
                vertex(i, band + 1);
            }
    glEnd();
}
void ribbon06(double age, const kja_fpmuzzle::Camera& cam, float alpha) {
    if (age <= 0 || look05.ribbon_alpha <= 0 || alpha <= 0) return;
    constexpr unsigned steps = 32;
    V centers[steps + 1]{}, across[steps + 1]{};
    const double span = std::min(age, look05.ribbon_ms);
    const V reference = perpendicular05(flight.target - flight.origin[0], cam.forward);
    for (unsigned i = 0; i <= steps; ++i) {
        const double t = age - span + span * i / steps;
        centers[i] = gpu06(motion06.path.solve(t, tune06).world.p);
        const V tangent = gpu06(motion06.path.tangent(t, tune06));
        across[i] = kja_fpmuzzle::length(tangent) < 1e-8 ? reference : perpendicular05(tangent, cam.forward);
        if (kja_fpmuzzle::dot(across[i], reference) < 0) across[i] = across[i] * -1;
    }
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    for (unsigned i = 0; i < steps; ++i) {
        if (kja_fpmuzzle::length(centers[i + 1] - centers[i]) < 1e-7) continue;
        auto vertex = [&](unsigned j, unsigned edge) {
            const double t = double(j) / steps, x = -1 + edge * .5;
            const double opacity = look05.ribbon_alpha * kja_sabervfx05::tail_alpha(t) *
                                   (1 - (1 - t) * span / look05.ribbon_ms) * (1 - std::fabs(x));
            chroma05(flight.colour[0], alpha * float(opacity));
            sabervfx01::vertex(centers[j] + across[j] * (kja_sabervfx05::tail_width(t, look05.ribbon_width) * x));
        };
        // The identical centre and side vector are shared by adjacent quads.
        for (unsigned edge = 0; edge < 4; ++edge) {
            vertex(i, edge);
            vertex(i + 1, edge);
            vertex(i + 1, edge + 1);
            vertex(i, edge + 1);
        }
    }
    glEnd();
}
void throws06(uint64_t now, uint64_t freq, const kja_fpmuzzle::Camera& camera) {
    if (!flight.active || motion06.sequence != flight.sequence) return;
    const auto& st = kja_throw::rt.st;
    if (!thrown || throw_gain <= 0 || !freq || !st.busy_ms || !kja_throw::yielding() || kja_saberthrow::faulted ||
        st.sequence != flight.sequence) {
        log("SABERVFX06 retire seq=%u reason=native_window_or_presentation_boundary", flight.sequence);
        flight = {};
        reset_motion06();
        return;
    }
    if (now < flight.start) return;
    const double age = double(now - flight.start) * 1000 / freq;
    auto& path = motion06.path;
    T hand_pose{};
    if (held_pose06(hand_pose)) {
        const int sample = path.samples.push(age, hand_pose);
        if (sample < 0) {
            log("SABERVFX06 retire seq=%u reason=hand_discontinuity", flight.sequence);
            flight = {};
            reset_motion06();
            return;
        }
    }
    if (!path.samples.count || age - path.samples.last().ms > 250) {
        log("SABERVFX06 retire seq=%u reason=hand_sample_stale", flight.sequence);
        flight = {};
        reset_motion06();
        return;
    }
    if (age >= path.duration) {
        const auto p = path.solve(path.duration, tune06);
        const auto& samples = path.samples;
        log("SABERVFX06 catch v001 seq=%u handoff=aligned_held_weapon late_ms=%.3f samples=%u source_dt_ms=%.3f/%.3f/%.3f renders=%u max_render_ms=%.3f extrapolated=%u capped=%u object_bound=0",
            flight.sequence, age - path.duration, samples.accepted, samples.accepted > 1 ? samples.min_dt : 0,
            samples.accepted > 1 ? samples.sum_dt / (samples.accepted - 1) : 0, samples.max_dt, motion06.renders,
            motion06.max_render_ms, motion06.extrapolated, motion06.capped);
        flight = {};
        reset_motion06();
        return;
    }
    const double frame_ms = motion06.last_render_ms >= 0 ? std::clamp(age - motion06.last_render_ms, 0., 100.) : 0;
    motion06.last_render_ms = age;
    motion06.max_render_ms = std::max(motion06.max_render_ms, frame_ms);
    ++motion06.renders;
    const auto pose = path.solve(age, tune06);
    motion06.extrapolated += unsigned(pose.extrapolated);
    motion06.capped += unsigned(pose.capped);
    const Frame current = frame06(pose, now);
    const float opacity = std::min(1.f, throw_gain);
    const float cue_alpha = opacity * float(path.cue_weight(age, tune06));
    if (!flight.out_cue) {
        flight.out_cue = true;
        const bool played = age < flight.out_ms && cue("cb_ls_swinglong1", current.center[0]);
        log("SABERVFX06 event kind=throw seq=%u look=3 phase=out path=continuous blur=path_swept_arc ribbon=timestamp_resampled audio=%d",
            flight.sequence, int(played));
    }
    if (age >= flight.out_ms && !motion06.returned) {
        motion06.returned = true;
        flight.return_cue = true;
        const bool played = cue("cb_ls_swinglong2", current.center[0]);
        log("SABERVFX06 event kind=throw seq=%u look=3 phase=return turn=zero_velocity audio=%d", flight.sequence,
            int(played));
    }
    const bool ok = kja_sabervfx05_gl::render(camera, [&](kja_sabervfx05_gl::Texture& texture) {
        hilt05(current, opacity);
        blades05(current, camera, opacity, texture);
        arcs06(age, frame_ms, cue_alpha);
        ribbon06(age, camera, cue_alpha);
        moving_light05(current, camera, cue_alpha);
    });
    if (!ok && due(2))
        log("SABERVFX06 render_refused seq=%u reason=GL_context_state_or_texture_allocation", flight.sequence);
}
void configure_motion06(const wchar_t* ini) {
    tune06 = {};
    reset_motion06();
    auto read = [&](const wchar_t* key, const wchar_t* def, double lo, double hi) {
        wchar_t text[48]{};
        GetPrivateProfileStringW(L"kja", key, def, text, 48, ini);
        const double value = wcstod(text, nullptr);
        return std::isfinite(value) ? std::clamp(value, lo, hi) : lo;
    };
    tune06.lag_ms = read(L"sabervfx_throw_interp_ms", L"34", 0, 80);
    tune06.extrap_ms = read(L"sabervfx_throw_extrap_ms", L"25", 0, 40);
    tune06.launch_ms = read(L"sabervfx_throw_launch_blend_ms", L"120", 40, 250);
    tune06.catch_ms = read(L"sabervfx_throw_catch_blend_ms", L"160", 40, 300);
    tune06.shutter = read(L"sabervfx_throw_shutter", L"1", 0, 1.5);
    log("SABERVFX06 config v001 look=%u master=%d path=analytic_CastTime hand_source=K2_held_weapon timestamps=bridge_QPC interpolation=Hermite spin=time_integral blur=path_swept_arc ribbon=32_resampled lag_ms=%.1f extrap_ms=%.1f launch_ms=%.1f catch_ms=%.1f shutter=%.2f true_light=0 object_bound=0",
        look05.look, int(thrown), tune06.lag_ms, tune06.extrap_ms, tune06.launch_ms, tune06.catch_ms, tune06.shutter);
}
