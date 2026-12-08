// Included inside ff01_sp. All candidates are visual only.
static bool trial_art() {
    static cvar_t* cv = gi.cvar("kja_forcefix08_trial_vfx", "0", CVAR_ARCHIVE);
    return cv && cv->integer != 0;
}

static void volume_segment(vec3_t from, const vec3_t to, vec3_t color, float radius, int life) {
    vec3_t direction;
    VectorSubtract(to, from, direction);
    const float length = VectorNormalize(direction);
    if (length < .1f) return;
    const qhandle_t shader = cgi_R_RegisterShader("gfx/kja/fxreuse02/yellowline");
    if (!shader) return;
    FX_AddCylinder(-1, from, direction, radius, radius * .35f, 0,
                   radius, radius * .35f, 0, length, length, 0,
                   .9f, 0.f, 0, color, color, 0, life, shader,
                   FX_ALPHA_LINEAR | FX_SIZE_LINEAR);
}

static void ground_ring(const vec3_t feet, float radius) {
    vec3_t color = {.73f, .9f, 1.f};
    constexpr unsigned sections = 20;
    constexpr float revolution = 6.2831853f;
    for (unsigned i = 0; i < sections; ++i) {
        const float a = float(i) * revolution / sections;
        const float b = float(i + 1) * revolution / sections;
        vec3_t from, to;
        VectorSet(from, feet[0] + cosf(a) * radius, feet[1] + sinf(a) * radius, feet[2] + 2.f);
        VectorSet(to, feet[0] + cosf(b) * radius, feet[1] + sinf(b) * radius, feet[2] + 2.f);
        volume_segment(from, to, color, 1.3f, 210);
    }
}

static void ward_helix(gentity_t* player, float units, unsigned rank) {
    vec3_t forward, right, up, centre, color = {.68f, .84f, 1.f};
    AngleVectors(player->client->ps.viewangles, forward, right, up);
    VectorMA(player->currentOrigin, .95f * units, forward, centre);
    centre[2] += .9f * units;
    const float spin = float(level.time % 1800) * (6.2831853f / 1800.f);
    const unsigned strands = rank == 2 ? 3u : 2u;
    for (unsigned strand = 0; strand < strands; ++strand) {
        vec3_t last;
        for (unsigned step = 0; step <= 8; ++step) {
            const float t = step / 8.f;
            const float angle = spin + strand * (6.2831853f / strands) + 2.2f * t;
            const float radius = (.18f + t * .45f) * units;
            vec3_t point;
            VectorMA(centre, (.31f - .42f * t) * units, forward, point);
            VectorMA(point, radius * cosf(angle), right, point);
            VectorMA(point, radius * sinf(angle), up, point);
            if (step) volume_segment(last, point, color, .6f + .2f * rank, 110);
            VectorCopy(point, last);
        }
    }
}

// FORCEVFX05 uses the SP client effects scheduler. None of these dispatches owns a hit.
static int forcevfx05_play(const char* alias, vec3_t origin, vec3_t direction) {
    char path[MAX_QPATH];
    Com_sprintf(path, sizeof(path), "effects/%s.efx", alias);
    if (gi.FS_ReadFile(path, nullptr) <= 0) {
        gi.Printf("FORCEVFX05 asset_missing path=%s\n", path);
        return 0;
    }
    const int id = theFxScheduler.RegisterEffect(alias);
    if (id) theFxScheduler.PlayEffect(id, origin, direction);
    else gi.Printf("FORCEVFX05 asset_refused path=%s\n", path);
    return id;
}

static void forcevfx05_hand(gentity_t* player, float units, vec3_t hand, vec3_t forward) {
    vec3_t right, up, offset;
    AngleVectors(player->client->ps.viewangles, forward, right, up);
    VectorCopy(player->client->renderInfo.handLPoint, hand);
    VectorSubtract(hand, player->currentOrigin, offset);
    const float distance2 = VectorLengthSquared(offset);
    if (distance2 > .01f * units * units && distance2 < 4.f * units * units) return;
    // The body point can still be zero or from the previous render frame at cast release.
    VectorMA(player->currentOrigin, .35f * units, forward, hand);
    VectorMA(hand, -.24f * units, right, hand);
    hand[2] += .32f * units;
}

static void forcevfx05_rock_pose(gentity_t* prop, int elapsed) {
    vec3_t angles = {elapsed * .43f, elapsed * .19f, elapsed * .31f};
    G_SetAngles(prop, angles);
}

static void forcevfx05_hurl_contact(vec3_t origin, vec3_t direction, const kjfp::Event& event) {
    const int impact = forcevfx05_play("kja/fxreuse02/hurl_impact", origin, direction);
    if (!impact) {
        vec3_t mins,maxs;
        VectorSet(mins,origin[0]-14.f,origin[1]-14.f,origin[2]+2.f);
        VectorSet(maxs,origin[0]+14.f,origin[1]+14.f,origin[2]+16.f);
        CG_Chunks(ENTITYNUM_WORLD,origin,direction,mins,maxs,160.f,6,MAT_GREY_STONE,0,.8f,0);
    }
    gi.Printf("FORCEPLAY67 stage=hurl_shatter cast=%u target=%08x ticket=%u provider=%s handle=%d\n",
              unsigned(event.cast), unsigned(event.target), ff01::ticket(event.tier),
              impact?"kja/fxreuse02/hurl_impact":"JKA_CG_Chunks_MAT_GREY_STONE",impact);
}

static void forcevfx05_repulse(vec3_t feet, vec3_t normal, float radius, const kjfp::Event& event) {
    if (trial_art()) ground_ring(feet, radius);
    const int wave = forcevfx05_play("kja/fxreuse02/repulse_wave", feet, normal);
    const int dust = forcevfx05_play("kja/force/repulse", feet, normal);
    const qhandle_t ring = cgi_R_RegisterShader("gfx/kjforce/ring");
    bool drawn=false;
    if (ring) {
        vec3_t origin, zero = {0.f, 0.f, 0.f}, color = {.82f, .92f, 1.f};
        VectorMA(feet, 2.5f, normal, origin);
        drawn=FX_AddOrientedParticle(-1, origin, normal, zero, zero, radius * .12f, radius, 0.f,
                               1.f, 0.f, 0.f, color, color, 0.f, 0.f, 0.f,
                               nullptr, nullptr, 0.f, 0, 0, 510, ring, FX_SIZE_LINEAR | FX_ALPHA_LINEAR)!=nullptr;
    }
    gi.Printf("FORCEPLAY67 stage=repulse_fx cast=%u target=%08x serial=%u provider=gfx/kjforce/ring wave=%d dust=%d shader=%d submitted=%d reason=%s\n",
              unsigned(event.cast),unsigned(event.target),unsigned(event.serial),wave,dust,ring,int(drawn),
              drawn?"none":ring?"fx_rejected":"shader_missing");
}

static void forcevfx05_flame(gentity_t* player, gentity_t* target, float units, const kjfp::Event& event) {
    vec3_t hand, forward, direction, chest;
    forcevfx05_hand(player, units, hand, forward);
    VectorCopy(forward, direction);
    if (target) {
        VectorCopy(target->currentOrigin, chest);
        chest[2] += (target->mins[2] + target->maxs[2]) * .5f;
        VectorSubtract(chest, hand, direction);
        if (VectorNormalize(direction) <= .01f) VectorCopy(forward, direction);
    }
    vec3_t probe;
    VectorMA(hand, .07f * units, direction, probe);
    trace_t trace;
    gi.trace(&trace, hand, nullptr, nullptr, probe, player->s.number,
             MASK_SOLID, G2_NOCOLLIDE, 0);
    if (trace.startsolid || trace.allsolid || trace.fraction < 1.f) {
        gi.Printf("FORCEVFX05 flame cast=%u refusal=nozzle_occluded\n", unsigned(event.cast));
        return;
    }
    // The detached retail pack schedules the complete 1000 ms stock jet from this pose.
    const int jet = forcevfx05_play("kja/forcevfx05/retail_flame_jet", hand, direction);
    const int audio = jet ? forcevfx05_play("kja/forcevfx05/retail_flame_sound", hand, direction) : 0;
    gi.Printf("FORCEVFX05 flame cast=%u target=%08x aimed_body=%d jet=%d audio=%d\n",
              unsigned(event.cast), unsigned(event.target), int(target != nullptr), jet, audio);
}
