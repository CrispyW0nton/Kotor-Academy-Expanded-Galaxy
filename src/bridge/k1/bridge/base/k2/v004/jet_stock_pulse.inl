constexpr unsigned jetTexture(jet236_stock::Texture image) {
    return ba::Count + unsigned(image);
}
// Every frame the owner's nozzles are seen (also between two births of the plume)
void hunter_jet_track50(uint32_t owner, const hunterav162::Position (&origin)[2],
                        const hunterav162::Position (&direction)[2]) {
    if (!cfg.enabled || faulted || draw_faulted) return;
    for (unsigned nozzle = 0; nozzle < 2; ++nozzle)
        jet_anchor50(owner, nozzle, {origin[nozzle].x, origin[nozzle].y, origin[nozzle].z},
                     {direction[nozzle].x, direction[nozzle].y, direction[nozzle].z});
}
void hunter_jet_pulse(const hunterav162::Position (&origin)[2], const hunterav162::Position (&direction)[2],
                      uint32_t seed, float thrust, uint32_t owner) {
    if (!cfg.enabled || faulted || draw_faulted) return;
    static unsigned beat50 = 0;
    const bool smoke50 =
        owner != 1u || (++beat50 % 3u) != 0u; // the player's plume is born 30 times a second: smoke stays at 20
    for (unsigned nozzle = 0; nozzle < 2; ++nozzle) {
        const auto& p = origin[nozzle];
        const auto& q = direction[nozzle];
        bp::V3 axis{}, side{}, up{};
        if (!bp::unit({q.x, q.y, q.z}, axis)) continue;
        side_axes(axis, side, up);
        const bp::V3 at{p.x, p.y, p.z};
        // boba/jetSP's negative Ghoul2 bolt X is the fitted exhaust axis.
        auto down = [&](double units) { return bp::mul(axis, units * .025 * thrust); };
        auto point = [&](double units) { return bp::add(at, down(units)); };
        // Flame parts are kept in the nozzle's frame (x = along the exhaust)
        const int anchor = jet_anchor50(owner, nozzle, at, axis);
        auto flame = [&](double units) { return anchor >= 0 ? bp::V3{units * .025 * thrust, 0, 0} : down(units); };
        auto flameAt = [&](double units) { return anchor >= 0 ? flame(units) : point(units); };
        const bp::V3 flameAxis = anchor >= 0 ? bp::V3{1, 0, 0} : axis;
        const bp::V3 mouth = anchor >= 0 ? bp::V3{} : at;
        // Keep the original stock plume layers, and overlap their lead edge with a short additive attachment at the
        // measured physical mouth.
        if (Fx* contact = spawn_jet()) {
            contact->kind = K_BEAM;
            contact->tex = jetTexture(jet236_stock::Tail);
            contact->variant = V_PLAIN;
            contact->anchor = (signed char)anchor;
            contact->p = mouth;
            contact->n = flameAxis;
            contact->life = .060;
            contact->l0 = contact->l1 = .24 * thrust;
            contact->s0 = .075;
            contact->s1 = .052;
            contact->a0 = .90;
            contact->a1 = .30;
            contact->c = {1.f, 1.f, 1.f};
        }
        for (unsigned i = 0; i < 6; ++i)
            if (Fx* f = spawn_jet()) {
                f->kind = K_SPRITE;
                f->tex = jetTexture(jet236_stock::Texture(i % 3));
                f->variant = V_PLAIN;
                f->anchor = (signed char)anchor;
                f->p = flameAt(bp::range(seed, 4., 15.));
                f->v = flame(bp::range(seed, 0., 80.));
                f->life = bp::range(seed, .055, .070);
                f->s0 = bp::range(seed, 1.5, 3.) * .0125;
                f->s1 = bp::range(seed, 6., 10.) * .0125;
                f->a0 = bp::range(seed, .4, .7);
                f->a1 = 0.;
                f->c = {1.f, 1.f, 1.f};
                f->roll = bp::range(seed, -3.14, 3.14);
            }
        if (Fx* f = spawn_jet()) {
            f->kind = K_BEAM;
            f->tex = jetTexture(jet236_stock::Tail);
            f->variant = V_PLAIN;
            f->anchor = (signed char)anchor;
            f->p = flameAt(bp::range(seed, 6., 10.));
            f->n = flameAxis;
            f->v = flame(1.);
            f->life = bp::range(seed, .050, .060);
            f->l0 = f->l1 = bp::range(seed, 15., 30.) * .025 * thrust;
            f->s0 = f->s1 = bp::range(seed, 4., 8.) * .025;
            f->a0 = 1.;
            f->a1 = 0.;
            f->c = {1.f, 1.f, 1.f};
        }
        const unsigned clouds = !smoke50 ? 0 : bp::range(seed, 0., 1.) < .5 ? 2 : 3;
        for (unsigned i = 0; i < clouds; ++i)
            if (Fx* f = spawn_jet()) {
                f->kind = K_SPRITE;
                f->tex = jetTexture(jet236_stock::Smoke);
                f->variant = V_PLAIN;
                f->additive = false;
                f->p = point(bp::range(seed, 25., 30.));
                f->life = bp::range(seed, .20, .40);
                f->v = bp::add(down(bp::range(seed, 10., 80.)), bp::add(bp::mul(side, bp::range(seed, -.25, .25)),
                                                                        bp::mul(up, bp::range(seed, -.25, .25))));
                f->g = bp::range(seed, -3.75, .25);
                f->s0 = bp::range(seed, 6., 8.) * .0125;
                f->s1 = bp::range(seed, 12., 24.) * .0125;
                f->a0 = bp::range(seed, .7, .8);
                f->a1 = .1;
                f->c = {.8431f, .8431f, .7569f};
                f->endColor = {.2353f, .2353f, .2353f};
                f->fadeColor = true;
                f->roll = bp::range(seed, -3.14, 3.14);
            }
        if (smoke50)
            if (Fx* f = spawn_jet()) {
                f->kind = K_BEAM;
                f->tex = jetTexture(jet236_stock::Smoke);
                f->variant = V_PLAIN;
                f->additive = false;
                f->p = point(bp::range(seed, 15., 30.));
                f->n = axis;
                f->v = down(1.);
                f->life = bp::range(seed, .350, .400);
                f->l0 = f->l1 = bp::range(seed, 40., 55.) * .025;
                f->s0 = bp::range(seed, 2., 6.) * .025;
                f->s1 = bp::range(seed, 8., 24.) * .025;
                f->a0 = bp::range(seed, .7, .9);
                f->a1 = .2;
                f->c = {.80f, .75f, .32f};
                f->endColor = {.2353f, .2353f, .2353f};
                f->fadeColor = true;
            }
        if (Fx* f = spawn_jet()) {
            f->kind = K_SPRITE;
            f->tex = jetTexture(jet236_stock::Flare);
            f->variant = V_PLAIN;
            f->anchor = (signed char)anchor;
            f->p = mouth;
            f->life = bp::range(seed, .050, .060);
            f->s0 = f->s1 = bp::range(seed, 24., 30.) * .0125 * thrust;
            f->a0 = bp::range(seed, .25, .35);
            f->a1 = 0.;
            f->c = {1.f, 1.f, float(bp::range(seed, .549, .749))};
        }
    }
}

// The wrist flame projector in live combat, drawn like Jedi Academy's boba/fthrw stream (Movie Duels uses the same
// one): about 100 fire sprites a second, 2 to 30 units wide, 0.75 to 0.95 s, 128 units reach, a hot tail at the mouth.
void flame_spray355(const float* at, const float* dir, uint32_t seed) {
    if (!cfg.enabled || faulted || draw_faulted) return;
    bp::V3 axis{}, side{}, up{};
    if (!bp::unit({dir[0], dir[1], dir[2]}, axis)) return;
    side_axes(axis, side, up);
    const bp::V3 mouth{at[0], at[1], at[2]};
    auto along = [&](double units) { return bp::mul(axis, units * .025); };
    for (unsigned i = 0; i < 4; ++i)
        if (Fx* f = spawn_jet()) {
            f->kind = K_SPRITE;
            f->tex = jetTexture(jet236_stock::Texture(i % 3));
            f->variant = V_PLAIN;
            f->p = bp::add(mouth, along(bp::range(seed, 0., 9.)));
            f->v = bp::add(along(bp::range(seed, 165., 215.)),
                           bp::add(bp::mul(side, bp::range(seed, -.24, .24)), bp::mul(up, bp::range(seed, -.20, .26))));
            f->g = bp::range(seed, -.9, -.2);
            f->life = bp::range(seed, .62, .82);
            f->s0 = bp::range(seed, 2., 3.) * .0125;
            f->s1 = bp::range(seed, 20., 30.) * .0125;
            f->a0 = bp::range(seed, .75, .95);
            f->a1 = 0.;
            f->c = {1.f, .93f, .72f};
            f->endColor = {1.f, .42f, .12f};
            f->fadeColor = true;
            f->roll = bp::range(seed, -3.14, 3.14);
        }
    if (Fx* f = spawn_jet()) {
        f->kind = K_BEAM;
        f->tex = jetTexture(jet236_stock::Tail);
        f->variant = V_PLAIN;
        f->p = bp::add(mouth, along(bp::range(seed, 0., 3.)));
        f->n = axis;
        f->v = along(bp::range(seed, 320., 440.));
        f->life = bp::range(seed, .10, .14);
        f->l0 = .10;
        f->l1 = bp::range(seed, .45, .62);
        f->s0 = .030;
        f->s1 = bp::range(seed, .075, .11);
        f->a0 = .95;
        f->a1 = 0.;
        f->c = {1.f, .90f, .62f};
    }
    if (Fx* f = spawn_jet()) {
        f->kind = K_SPRITE;
        f->tex = jetTexture(jet236_stock::Flare);
        f->variant = V_PLAIN;
        f->p = mouth;
        f->life = .05;
        f->s0 = f->s1 = bp::range(seed, .16, .22);
        f->a0 = .45;
        f->a1 = 0.;
        f->c = {1.f, .78f, .40f};
    }
    if (bp::range(seed, 0., 1.) < .22)
        if (Fx* f = spawn_jet()) {
            f->kind = K_SPRITE;
            f->tex = jetTexture(jet236_stock::Smoke);
            f->variant = V_PLAIN;
            f->additive = false;
            f->p = bp::add(mouth, along(bp::range(seed, 95., 130.)));
            f->v = bp::add(along(30.), bp::mul(up, bp::range(seed, .2, .6)));
            f->life = bp::range(seed, .5, .8);
            f->s0 = .12;
            f->s1 = bp::range(seed, .28, .42);
            f->a0 = .30;
            f->a1 = 0.;
            f->c = {.35f, .32f, .30f};
        }
}

void jet_landing361(hunterav162::Position foot) {
    if (!cfg.enabled || faulted || draw_faulted || !hunterav162::finite(foot)) return;
    for (unsigned i = 0; i < 6; ++i)
        if (Fx* f = spawn_jet()) {
            const double a = i * 1.0471975512;
            f->kind = K_SPRITE;
            f->tex = jetTexture(jet236_stock::Smoke);
            f->variant = V_PLAIN;
            f->p = {foot.x + .12 * std::cos(a), foot.y + .12 * std::sin(a), foot.z};
            f->v = {.75 * std::cos(a), .75 * std::sin(a), .16};
            f->life = .32;
            f->s0 = .08;
            f->s1 = .30;
            f->a0 = .38;
            f->a1 = 0;
            f->additive = false;
            f->c = {.62f, .59f, .55f};
        }
}

void grapnelCable361(const float* a, const float* b) {
    const bp::V3 delta{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const auto length = std::hypot(std::hypot(delta.x, delta.y), delta.z);
    bp::V3 axis{};
    if (!cfg.enabled || faulted || draw_faulted || !(length > .02 && length <= 41.) || !bp::unit(delta, axis)) return;
    if (Fx* f = spawn_jet()) {
        f->kind = K_BEAM;
        f->tex = ba::T_WHITE_GLOW;
        f->variant = V_PLAIN;
        f->p = {a[0], a[1], a[2]};
        f->n = axis;
        f->l0 = f->l1 = length;
        f->s0 = f->s1 = .009;
        f->a0 = .92;
        f->a1 = .65;
        f->c = {.62f, .72f, .77f};
        f->life = .12;
        f->additive = false;
    }
}

void jet_ignite361(const hunterav162::Position (&mouth)[2]) {
    if (!cfg.enabled || faulted || draw_faulted) return;
    for (const auto& p : mouth)
        if (hunterav162::finite(p))
            if (Fx* f = spawn_jet()) {
                f->kind = K_SPRITE;
                f->tex = jetTexture(jet236_stock::Flare);
                f->variant = V_PLAIN;
                f->p = {p.x, p.y, p.z};
                f->life = .115;
                f->s0 = .23;
                f->s1 = .08;
                f->a0 = .94;
                f->a1 = 0;
                f->c = {1.f, .82f, .47f};
            }
}
