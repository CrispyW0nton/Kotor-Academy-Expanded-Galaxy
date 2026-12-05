// Included inside ff01_sp. The native animation owns visible root motion.
static unsigned traced_slam(gentity_t* target, const vec3_t feet, float units,
                            const kja_animwire02::Model& model) {
    if (!std::isfinite(units) || !(units > 0.f) ||
        target->client->ps.groundEntityNum == ENTITYNUM_NONE) return 0;
    const float reach = model.clearance[0] * model.scale + .11f;
    if (!std::isfinite(reach) || !(reach > .1f) || reach > 60.f) return 0;
    vec3_t end, mins, maxs;
    VectorCopy(feet, end);
    end[2] += reach * units;
    VectorSet(mins, target->mins[0], target->mins[1], 0.f);
    VectorSet(maxs, target->maxs[0], target->maxs[1], 0.f);
    trace_t trace{};
    gi.trace(&trace, feet, mins, maxs, end, target->s.number, MASK_PLAYERSOLID, G2_NOCOLLIDE, 0);
    if (trace.startsolid || trace.allsolid || !std::isfinite(trace.fraction) ||
        trace.fraction < 0.f || trace.fraction > 1.f) return 0;
    const float metres = trace.fraction * reach;
    const unsigned result = kja_animwire02::choose(model, metres);
    gi.Printf("ANIMWIRE02 slam_trace ent=%d model=%s scale=%.3f clearance_m=%.3f variant=%u\n",
        target->s.number, model.name, double(model.scale), double(metres), result);
    return result;
}

static void animwire02Impact(gentity_t* e, float units) {
    vec3_t feet, up = {0, 0, 1};
    VectorCopy(e->currentOrigin, feet);
    feet[2] += e->mins[2] + 1.f;
    G_PlayEffect("kja/force/slam", feet, up);
    if (trial_art()) ground_ring(feet, 2.f * units);
    G_SoundOnEnt(e, CHAN_BODY, "sound/player/bodyfall_human1.wav");
    CGCam_Shake(.45f, 100);
}

static void animwire02GroundFallback(const kjfp::State& state, const kjfp::Event& event,
                                    gentity_t* e, gentity_t* player, float units) {
    if (e->client->ps.groundEntityNum == ENTITYNUM_NONE || !ff01::confirm(state, event)) return;
    animwire02Impact(e, units);
    down(e, player, false);
    gi.Printf("ANIMWIRE02 slam_ground_fallback cast=%u target=%08x ticket=%u provider=kja/force/slam\n",
        unsigned(event.cast),unsigned(event.target), ff01::ticket(event.tier));
}

static void authored_slam_tick(Motion& m, const kjfp::State& state, gentity_t* e,
                               gentity_t* player, unsigned slot, uint32_t grant, float units) {
    using namespace kja_animwire01;
    using namespace kja_animwire02;
    auto& ps = e->client->ps;
    if (!m.model || m.model >= modelCount || m.model != KJA_Animwire02Model(int(slot)) ||
        ps.groundEntityNum == ENTITYNUM_NONE || !(units > 0.f) ||
        level.time - m.began > 6200) { m = {}; return; }
    VectorClear(ps.velocity);
    const auto ack = m.slam == Slam::getup ? slamRecovery : slamReady;
    if (!(grant & ack) || !KJA_Animwire02Ack(int(slot), m.event.serial, false)) {
        if (m.presented || level.time - m.changed > 400) {
            if (!m.impact) animwire02GroundFallback(state, m.event, e, player, units);
            m = {};
        }
        return;
    }
    if (!m.presented) {
        m.presented = true;
        m.changed = level.time;
    }
    const int elapsed = level.time - m.changed;
    if (m.slam == Slam::getup) {
        if (elapsed >= 2000) m = {};
        return;
    }
    const auto& model = models[m.model];
    const unsigned variant = unsigned(m.slam) - 1;
    if (variant >= 4 || model.hitMs[variant] <= 0) { m = {}; return; }
    if (!m.impact && KJA_Animwire02Ack(int(slot), m.event.serial, true)) {
        if (!ff01::confirm(state, m.event)) { m = {}; return; }
        m.impact = true;
        animwire02Impact(e, units);
        gi.Printf("ANIMWIRE02 slam_hit cast=%u target=%08x slot=%u model=%s variant=%u marker_ms=%d elapsed_ms=%d\n",
            unsigned(m.event.cast),unsigned(m.event.target), slot, model.name, variant + 1, model.hitMs[variant], elapsed);
    }
    if (elapsed < model.lengthMs[variant]) return;
    if (!m.impact) {
        animwire02GroundFallback(state, m.event, e, player, units);
        m = {};
        return;
    }
    if (!strcmp(model.name, "p_hk47") && e->health > 0) {
        m.slam = Slam::getup;
        m.changed = level.time;
        m.presented = false;
    } else {
        down(e, player, false);
        m = {};
    }
}
