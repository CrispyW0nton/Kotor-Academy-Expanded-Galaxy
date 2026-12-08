// Match EQUIP01::weapon exactly: server inventory -> server item +0x2a4. Do not apply the server-item offset to a
// separately resolved client item.
bool native_colour05(unsigned side, uint32_t& colour) {
    __try {
        using namespace kja_vfx_native;
        const auto srv = kja_cb_native::server();
        const auto actor = polled_equipment.player_id;
        const auto c = srv ? kja_cb_native::creature(srv, actor) : 0;
        if (!c) return false;
        const auto inventory = at<uintptr_t>(c, 0x1150);
        if (!inventory) return false;
        const auto item =
            reinterpret_cast<uintptr_t(__thiscall*)(void*, uint32_t)>(0x6d0620)(ptr(inventory), side ? 0x20 : 0x10);
        const auto& w = side ? polled_equipment.left : polled_equipment.right;
        if (!item || at<uint32_t>(item, 0x14) != w.object_id) return false;
        const unsigned mv = at<uint8_t>(item, 0x2a4);
        colour = KJA_COLOR_PACK(kja_saber_mv_colour(w.weapon_class, mv), mv);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Included inside sabervfx03c, after the published look-1 helpers.
kja_sabervfx05::V geometry05(V p) {
    return {p.x, p.y, p.z};
}
V native05(kja_sabervfx05::V p) {
    return {p.x, p.y, p.z};
}
V perpendicular05(V axis, V view) {
    V a = sabervfx01::cross(axis, view);
    if (kja_fpmuzzle::length(a) < 1e-5) a = sabervfx01::cross(axis, std::fabs(axis.z) > .9 ? V{0, 1, 0} : V{0, 0, 1});
    return sabervfx01::unit(a);
}
void chroma05(uint32_t packed, float alpha) {
    const auto& t = kja_sabervfx05_assets::textures[kja_sabervfx05::texture_family(packed)];
    glColor4f(t.tint[0], t.tint[1], t.tint[2], alpha);
}
double pixels05(V p, V across, const kja_fpmuzzle::Camera& camera) {
    using namespace kja_fpmuzzle;
    GLint viewport[4]{};
    glGetIntegerv(GL_VIEWPORT, viewport);
    V a{}, b{};
    if (!divide(transform(camera.clip, {p.x, p.y, p.z, 1}), a)) return 0;
    const V q = p + across * .01;
    if (!divide(transform(camera.clip, {q.x, q.y, q.z, 1}), b)) return 0;
    return std::hypot((b.x - a.x) * viewport[2], (b.y - a.y) * viewport[3]) * 50;
}
void hilt05(const Frame& f, float alpha) {
    glDisable(GL_TEXTURE_2D);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (unsigned side_index = 0; side_index < 2; ++side_index) {
        const unsigned first = side_index * 2;
        if (!(f.mask & (1u << first))) continue;
        const V axis = sabervfx01::unit(f.tip[first] - f.base[first]);
        const V side = perpendicular05(axis, {0, 0, 1}), other = sabervfx01::cross(axis, side);
        const V start = (f.mask & (1u << (first + 1))) ? f.base[first + 1] : f.base[first] - axis * look05.hilt_length;
        const V end = f.base[first] - axis * .012;
        glBegin(GL_QUADS);
        for (unsigned band = 0; band < kja_sabervfx04_hilt::hilt_rings - 1; ++band) {
            const auto& a = kja_sabervfx04_hilt::hilt_profile[band];
            const auto& b = kja_sabervfx04_hilt::hilt_profile[band + 1];
            for (unsigned i = 0; i < 12; ++i) {
                auto vertex = [&](unsigned j, const double* ring) {
                    const auto& v = kja_sabervfx04_hilt::hilt_circle[j % 12];
                    const float shade = float(.10 + .20 * (v[0] * .5 + .5));
                    glColor4f(shade, shade * .98f, shade * .93f, alpha * float(look05.hilt_alpha));
                    sabervfx01::vertex(start + (end - start) * ring[0] +
                                       (side * v[0] + other * v[1]) * (ring[1] * look05.hilt_radius_gain));
                };
                vertex(i, a);
                vertex(i, b);
                vertex(i + 1, b);
                vertex(i + 1, a);
            }
        }
        glEnd();
    }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
}
void blades05(const Frame& f, const kja_fpmuzzle::Camera& cam, float alpha, kja_sabervfx05_gl::Texture& texture) {
    for (unsigned b = 0; b < 4; ++b) {
        if (!(f.mask & (1u << b))) continue;
        const V delta = f.tip[b] - f.base[b];
        const double length = kja_fpmuzzle::length(delta);
        if (length < .01) continue;
        const V axis = delta * (1 / length), across = perpendicular05(axis, cam.forward),
                up = sabervfx01::cross(axis, across);
        const double ppm = pixels05((f.tip[b] + f.base[b]) * .5, across, cam);
        // Pixel floor applies to presentation width only, never length/reach.
        const double width =
            ppm > 0 ? std::max(look05.blade_width, look05.blade_min_px / (2 * ppm)) : look05.blade_width;
        const auto mesh = kja_sabervfx05::blade(
            geometry05(f.base[b]), geometry05(f.tip[b]), geometry05(axis), geometry05(across), geometry05(up), width,
            std::min(length * .1, width * .45), alpha * float(look05.blade_alpha), flight.colour[b / 2]);
        if (!texture.bind(mesh.colour)) continue;
        glBegin(GL_QUADS);
        for (unsigned q = 0; q < mesh.count; ++q) {
            const auto& quad = mesh.quads[q];
            glColor4f(1, 1, 1, quad.alpha);
            for (unsigned i = 0; i < 4; ++i) {
                glTexCoord2f(quad.uv[i].u, quad.uv[i].v);
                sabervfx01::vertex(native05(quad.p[i]));
            }
        }
        glEnd();
    }
    glDisable(GL_TEXTURE_2D);
}
void arcs05(const Frame& f, float alpha) {
    if (look05.arc_ms <= 0 || look05.arc_alpha <= 0) return;
    constexpr unsigned steps = 12, bands = 4;
    const double angle = std::min(look05.arc_ms / look05.spin_ms, 1.) * 6.283185307179586;
    glBegin(GL_QUADS);
    for (unsigned b = 0; b < 4; ++b) {
        if (!(f.mask & (1u << b))) continue;
        const V c = f.center[b / 2];
        const V root = f.base[b] - c, tip = f.tip[b] - c, span = tip - root;
        for (unsigned step = 0; step < steps; ++step)
            for (unsigned band = 0; band < bands; ++band) {
                auto vertex = [&](unsigned s, unsigned radial) {
                    const double age = double(s) / steps, t = double(radial) / bands;
                    const double r = look05.arc_inner + (1 - look05.arc_inner) * t;
                    const V p = c + spin_tip(root + span * r, flight.normal, -angle * age);
                    // Coloured only; zero at the old angular edge and both radii.
                    chroma05(flight.colour[b / 2],
                             alpha * float(look05.arc_alpha * (1 - age) * (1 - age) * 4 * t * (1 - t)));
                    sabervfx01::vertex(p);
                };
                vertex(step, band);
                vertex(step + 1, band);
                vertex(step + 1, band + 1);
                vertex(step, band + 1);
            }
    }
    glEnd();
}
void ribbon05(uint64_t now, uint64_t freq, const kja_fpmuzzle::Camera& cam) {
    if (flight.count < 3 || !freq || look05.ribbon_alpha <= 0) return;
    unsigned used = std::min(flight.count, 32u);
    while (used > 1) {
        const auto qpc = flight.frames[(flight.head + 32 - used) % 32].qpc;
        if (now >= qpc && double(now - qpc) * 1000 / freq <= look05.ribbon_ms) break;
        --used;
    }
    if (used < 3) return;
    glBegin(GL_QUADS);
    for (unsigned side = 0; side < 2; ++side) {
        if (!(flight.handmask & (1u << side))) continue;
        for (unsigned i = 1; i < used; ++i) {
            const auto& a = flight.frames[(flight.head + 32 - used + i - 1) % 32];
            const auto& b = flight.frames[(flight.head + 32 - used + i) % 32];
            if (b.qpc <= a.qpc || now < a.qpc) continue;
            const double age = double(now - a.qpc) * 1000 / freq, dt = double(b.qpc - a.qpc) / freq;
            if (age > look05.ribbon_ms || dt > .1) continue;
            const V step = b.center[side] - a.center[side];
            const double distance = kja_fpmuzzle::length(step);
            const double expected =
                kja_fpmuzzle::length(flight.target - flight.origin[side]) * dt / (flight.out_ms * .001);
            if (distance < 1e-5 || distance > std::max(.5, expected * 3 + .1)) continue;
            const V across = perpendicular05(step, cam.forward);
            auto vertex = [&](const Frame& f, double t, unsigned edge) {
                const double age_ms = double(now - f.qpc) * 1000 / freq;
                const double width = kja_sabervfx05::tail_width(t, look05.ribbon_width);
                // Four lateral strips interpolate from transparent edges.
                const double x = -1 + edge * .5;
                chroma05(flight.colour[side],
                         float(look05.ribbon_alpha * kja_sabervfx05::tail_alpha(t) * (1 - age_ms / look05.ribbon_ms) *
                               (1 - std::fabs(x)) * f.weight * std::min(1.f, throw_gain)));
                sabervfx01::vertex(f.center[side] + across * (width * x));
            };
            const double ta = double(i - 1) / (used - 1), tb = double(i) / (used - 1);
            for (unsigned k = 0; k < 4; ++k) {
                vertex(a, ta, k);
                vertex(b, tb, k);
                vertex(b, tb, k + 1);
                vertex(a, ta, k + 1);
            }
        }
    }
    glEnd();
}
void moving_light05(const Frame& f, const kja_fpmuzzle::Camera& cam, float alpha) {
    if (!sabervfx03d::light || sabervfx03d::gain <= 0 || look05.moving_light_gain <= 0) return;
    const V right = perpendicular05(cam.forward, {0, 0, 1}), up = sabervfx01::cross(right, cam.forward);
    for (unsigned side = 0; side < 2; ++side) {
        if (!(flight.handmask & (1u << side))) continue;
        const auto& t = kja_sabervfx05_assets::textures[kja_sabervfx05::texture_family(flight.colour[side])];
        const float a = alpha * float(look05.moving_light_gain) * sabervfx03d::gain;
        sabervfx01::disc(f.center[side], right, up, look05.moving_light_radius, t.tint[0], t.tint[1], t.tint[2],
                         a * .5f);
        sabervfx01::disc(f.center[side], right, up, look05.moving_light_radius * (.08 / .30), t.tint[0], t.tint[1],
                         t.tint[2], a);
    }
    if (due(2))
        log("SABERVFX03D event kind=moving_light source=throw route=sprite true_light=0 seq=%u texture=%s point=(%.3f,%.3f,%.3f)",
            flight.sequence, kja_sabervfx05_assets::textures[kja_sabervfx05::texture_family(flight.colour[0])].name,
            f.center[0].x, f.center[0].y, f.center[0].z);
}
void render_look05(const Frame& current, const kja_fpmuzzle::Camera& camera, uint64_t now, uint64_t freq) {
    const float opacity = current.weight * std::min(1.f, throw_gain);
    const bool ok = kja_sabervfx05_gl::render(camera, [&](kja_sabervfx05_gl::Texture& texture) {
        hilt05(current, opacity);
        blades05(current, camera, opacity, texture);
        arcs05(current, opacity);
        ribbon05(now, freq, camera);
        moving_light05(current, camera, opacity);
    });
    if (!ok && due(2))
        log("SABERVFX05 render_refused seq=%u reason=GL_context_state_or_texture_allocation", flight.sequence);
}
void configure_look05(const wchar_t* ini) {
    look05 = {};
    const unsigned selected = GetPrivateProfileIntW(L"kja", L"sabervfx_throw_look", 3, ini);
    look05.look = selected == 1 ? 1u : selected == 2 ? 2u : 3u;
    configured_look12v = look05.look;
    playfix12v_dual_throw = GetPrivateProfileIntW(L"kja", L"playfix12v_dual_throw", 1, ini) != 0;
    log("PLAYFIX12V dual_throw config v001 enabled=%d configured_look=%u dual_look=3 binding=native_primary offhand=held",
        int(playfix12v_dual_throw), configured_look12v);
    auto read = [&](const wchar_t* key, const wchar_t* def, double lo, double hi) {
        wchar_t value[48]{};
        GetPrivateProfileStringW(L"kja", key, def, value, 48, ini);
        const double n = wcstod(value, nullptr);
        return std::isfinite(n) ? std::clamp(n, lo, hi) : lo;
    };
    look05.blade_width = read(L"sabervfx_throw_blade_width_m", L"0.12", .02, .3);
    look05.blade_min_px = read(L"sabervfx_throw_blade_min_px", L"14", 0, 24);
    look05.blade_alpha = read(L"sabervfx_throw_blade_alpha", L"0.9", 0, 1);
    look05.spin_ms = read(L"sabervfx_throw_spin_ms", L"180", 60, 600);
    look05.arc_ms = read(L"sabervfx_throw_arc_ms", L"45", 0, 100);
    look05.arc_alpha = read(L"sabervfx_throw_arc_alpha", L"0.16", 0, .4);
    look05.arc_inner = read(L"sabervfx_throw_arc_inner", L"0.35", 0, .9);
    look05.ribbon_ms = read(L"sabervfx_throw_ribbon_ms", L"100", 16, 200);
    look05.ribbon_width = read(L"sabervfx_throw_ribbon_width_m", L"0.035", .005, .12);
    look05.ribbon_alpha = read(L"sabervfx_throw_ribbon_alpha", L"0.38", 0, 1);
    look05.hilt_length = read(L"sabervfx_throw_hilt_length_m", L"0.24", .1, .5);
    look05.hilt_radius_gain = read(L"sabervfx_throw_hilt_radius_gain", L"1", .5, 2);
    look05.hilt_alpha = read(L"sabervfx_throw_hilt_alpha", L"1", 0, 1);
    look05.moving_light_gain = read(L"sabervfx_throw_light_gain", L"0.35", 0, 1);
    look05.moving_light_radius = read(L"sabervfx_throw_light_radius_m", L"0.30", .05, 1);
    log("SABERVFX05 config v001 look=%u master=%d core_glow=shipped_texture colour_source=native_item_MV geometry=axis_billboard+axial_caps dual=primary_only true_light=0 blade_width_m=%.3f min_px=%.1f spin_ms=%.1f arc_ms=%.1f ribbon_ms=%.1f ribbon_half_width_m=%.3f",
        look05.look, int(thrown), look05.blade_width, look05.blade_min_px, look05.spin_ms, look05.arc_ms,
        look05.ribbon_ms, look05.ribbon_width);
}
