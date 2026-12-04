// Included by the JA CREATURE02 game adapter after body and rider helpers.
struct TankFlight {
    kja_cr_strike release{};
    kja_tank02::Fire fire = kja_tank02::Fire::None;
    int birth = 0, freed = 0, owner = -1;
    unsigned epoch = 0;
};
TankFlight tankFlights[MAX_GENTITIES]{};
struct TankBeat {
    kja_cr_strike release{};
    unsigned epoch = 0;
    bool spent = false;
};
TankBeat tankBeats[KJA_CR_SLOTS][kja_cr02::MAX_BEAT]{};
int tankShoveTime = -10000;
unsigned tankFlightEpoch = 1;

bool liveTankFlight(const TankFlight& flight, const gentity_t* missile) {
    return flight.release.seq && flight.epoch == tankFlightEpoch && missile->inuse &&
        missile->s.eType == ET_MISSILE && missile->owner && missile->owner->s.number == flight.owner &&
        missile->s.pos.trTime == flight.birth && missile->freetime == flight.freed;
}

bool tankFlightPeer(const kja_cr_strike& release) {
    if (!bodyIndex(release.slot) || release.host_epoch != glue.k2.host_epoch ||
        release.producer_session != glue.E.ja.producer_session ||
        release.target != glue.k2.player_id || release.target_generation != glue.k2.player_generation ||
        (glue.k2.flags & KJA_CR_K_PAUSED) ||
        !kja_cr_win::fresh(glue.k2.qpc, kja_cr_win::now(), kja_cr_win::frequency())) return false;
    const auto& grant = glue.k2.grants[release.slot];
    const auto& ack = glue.k2.acks[release.slot];
    const auto& brain = glue.E.brain[release.slot];
    return grant.state == KJA_CR_G_ARMED &&
        !(grant.flags & (KJA_CR_GF_PHASE_ONLY | KJA_CR_GF_DAMAGE_DISABLED | KJA_CR_GF_NATIVE_FALLBACK)) &&
        grant.object_id == release.attacker && grant.generation == release.attacker_generation &&
        grant.owner_epoch == release.owner_epoch && ack.owner_epoch == release.owner_epoch &&
        !(ack.creature_status & (KJA_CR_ST_FREEZE | KJA_CR_ST_DEAD | KJA_CR_ST_CONFUSION)) &&
        ack.clip_seq == release.clip_seq && ack.clip_id == release.clip_id &&
        (ack.clip_state == KJA_CR_CS_PLAYING || ack.clip_state == KJA_CR_CS_DONE) &&
        brain.x.a == release.attack_id && brain.clip_seq == release.clip_seq &&
        ack.item_id == release.expected_item && ack.item_revision == release.item_revision;
}

void tankSubmit(kja_cr_strike& strike) {
    auto& ja = glue.E.ja;
    strike.seq = ++ja.strike_head;
    strike.qpc = kja_cr_win::now();
    ja.strikes[strike.seq % KJA_CR_STRIKES] = strike;
    ++glue.E.strikes_sent;
}

// Preflight the same gravity and bomb hull used by the JA missile. A low cover
// lip can be cleared, but a full wall or low ceiling cancels the launch.
bool tankBombArc(int i, const vec3_t from, vec3_t landing, vec3_t velocity) {
    const auto* owner = slots[i].ent;
    if (!g_gravity || g_gravity->value <= 0.f) return false;
    const float gravity = g_gravity->value;
    const float time = kja_tank02::BombFlightSeconds;
    VectorSubtract(landing, from, velocity);
    VectorScale(velocity, 1.f / time, velocity);
    velocity[2] += .5f * gravity * time;
    if (velocity[2] <= 0.f || VectorLength(velocity) > REPEATER_ALT_VELOCITY) return false;
    const vec3_t lo = {-REPEATER_ALT_SIZE, -REPEATER_ALT_SIZE, -REPEATER_ALT_SIZE};
    const vec3_t hi = { REPEATER_ALT_SIZE,  REPEATER_ALT_SIZE,  REPEATER_ALT_SIZE};
    vec3_t previous;
    VectorCopy(from, previous);
    for (int segment = 1; segment <= 20; ++segment) {
        const float dt = segment * time / 20.f;
        vec3_t point;
        VectorMA(from, dt, velocity, point);
        point[2] -= .5f * gravity * dt * dt;
        trace_t hit{};
        gi.trace(&hit, previous, lo, hi, point, owner->s.number, MASK_SOLID, G2_NOCOLLIDE, 0);
        if (hit.startsolid || hit.allsolid) return false;
        if (hit.fraction < 1.f) {
            if (segment < 19 || hit.plane.normal[2] <= .6f) return false;
            VectorCopy(hit.endpos, landing);
            return true;
        }
        VectorCopy(point, previous);
    }
    return false; // no floor at the end of the predicted arc
}

void tankFire(int i, const kja_cr02::TankShotView& view) {
    auto& brain = glue.E.brain[i];
    auto& ack = glue.k2.acks[i];
    auto* owner = slots[i].ent;
    kja_cr_strike release{};
    release.producer_session = glue.E.ja.producer_session;
    release.host_epoch = glue.k2.host_epoch;
    release.attacker = brain.id;
    release.attacker_generation = brain.generation;
    release.owner_epoch = brain.owner_epoch;
    release.target = glue.k2.player_id;
    release.target_generation = glue.k2.player_generation;
    release.profile_id = brain.profile;
    release.clip_id = view.clip_id;
    release.attack_id = view.attack_id;
    release.beat = view.beat;
    release.slot = uint8_t(i);
    release.clip_seq = view.clip_seq;
    release.phase_ms = view.phase_ms;
    release.phase_seq = ack.phase_seq;
    release.expected_item = ack.item_id;
    release.item_revision = ack.item_revision;
    release.flags = kja_tank02::Release;
    if (!tankFlightPeer(release) || ack.clip_state != KJA_CR_CS_PLAYING ||
        !(ack.creature_status & KJA_CR_ST_HOSTILE)) return;
    const bool bomb = kja_tank02::bomb(view.fire);
    vec3_t from, aim, direction;
    const auto offset=kja_tank02::muzzle(view.fire,view.beat,view.phase_ms);
    toUnits(kja_cr02::to_world(view.from,view.yaw,offset), from);
    toUnits(view.to, aim);
    // The origin is the animated barrel, with a small escape margin for the bomb hull.
    const auto fwd = kja_cr02::fwd(view.yaw);
    const vec3_t front = {fwd.x, fwd.y, 0.f};
    VectorMA(from, bomb ? float(REPEATER_ALT_SIZE) + 1.f : 1.f, front, from);
    vec3_t check;
    toUnits(brain.feet, check);
    check[2] = from[2];
    trace_t muzzle{};
    gi.trace(&muzzle, check, nullptr, nullptr, from, owner->s.number, MASK_SOLID, G2_NOCOLLIDE, 0);
    if (muzzle.startsolid || muzzle.allsolid || muzzle.fraction < 1.f) return;
    if (bomb) {
        // Land on the traced world floor at the committed aim, using the exact position
        // of the second landing point instead of assuming the first floor continues.
        vec3_t floorEnd;
        VectorCopy(aim, floorEnd);
        aim[2] += 18.f;
        floorEnd[2] -= 36.f;
        trace_t floor{};
        gi.trace(&floor, aim, nullptr, nullptr, floorEnd, owner->s.number, MASK_SOLID, G2_NOCOLLIDE, 0);
        if (floor.startsolid || floor.allsolid || floor.fraction >= 1.f || floor.plane.normal[2] <= .6f) return;
        VectorCopy(floor.endpos, aim);
        aim[2] += REPEATER_ALT_SIZE - 2.f;
        if (std::fabs(aim[2] - brain.feet.z * metres) > 1.8f * metres ||
            !tankBombArc(i, from, aim, direction)) return;
    } else {
        VectorSubtract(aim, from, direction);
        if (VectorNormalize(direction) <= 0.f || DotProduct(front, direction) < .90f) return;
        vec3_t angles;
        vectoangles(direction, angles);
        // Stable per-barrel pattern. No auto-aim or retargeting after the lock.
        const float yaw[] = {-.65f, 1.f, -.20f};
        const float pitch[] = {0.f, -.55f, .7f};
        const float pulse = view.pulse ? .35f : -.35f;
        angles[YAW] += (yaw[view.beat] + pulse) * REPEATER_SPREAD;
        angles[PITCH] += (pitch[view.beat] - pulse) * REPEATER_SPREAD;
        AngleVectors(angles, direction, nullptr, nullptr);
    }
    auto* missile = WP_TankRepeater(owner, from, direction, bomb ? aim : nullptr,
                                    view.hand, kja_tank02::life_ms(view.fire));
    if (!missile || missile->s.number <= 0 || missile->s.number >= MAX_GENTITIES) return;
    auto& beat = tankBeats[i][view.beat];
    if (beat.epoch != tankFlightEpoch || beat.release.clip_seq != release.clip_seq ||
        beat.release.owner_epoch != release.owner_epoch || beat.release.host_epoch != release.host_epoch ||
        beat.release.producer_session != release.producer_session) {
        release.contact = {from[0] / metres, from[1] / metres, from[2] / metres};
        tankSubmit(release);
        beat = {release, tankFlightEpoch, false};
    } else {
        release = beat.release;
    }
    tankFlights[missile->s.number] = {release, view.fire, level.time, missile->freetime, owner->s.number, tankFlightEpoch};
    if (logOk()) gi.Printf("TANKDROID02 launch seq=%u clip=%u phase=%u barrel=%s pulse=%u alt=%d\n",
        release.seq, unsigned(release.clip_id), view.phase_ms, view.hand ? "left" : "right", unsigned(view.pulse), int(bomb));
}

void tankImpact(gentity_t* missile, const gentity_t* other, const vec3_t at, const vec3_t normal) {
    auto& flight = tankFlights[missile->s.number];
    if (!liveTankFlight(flight, missile)) return;
    const auto data = flight;
    flight = {}; // a slot can report at most one impact, even on a non-damaging surface
    if (!tankFlightPeer(data.release) || !KJA_VfxTankLive(missile)) return;
    if (kja_tank02::bomb(data.fire))
        G_SoundOnEnt(missile, CHAN_KJA_TANK_REPEATER, "sound/weapons/repeater/alt_explode.mp3");
    if (!kja_tank02::live_age(data.fire, level.time - data.birth)) return;
    auto* player = &g_entities[0];
    if (!player->inuse || !player->client || player->health <= 0 ||
        PM_InKnockDown(&player->client->ps) || playerHeld || svcRider(nullptr, data.release.slot)) return;
    if (kja_tank02::bomb(data.fire)) {
        vec3_t blast, nearest;
        VectorMA(at, 5.f, normal, blast);
        for (int axis = 0; axis < 3; ++axis)
            nearest[axis] = std::max(player->absmin[axis], std::min(blast[axis], player->absmax[axis]));
        if (Distance(blast, nearest) >= kja_tank02::BombRadiusMetres * metres || !CanDamage(player, blast)) return;
    } else if (other != player) return;
    auto& beat = tankBeats[data.release.slot][data.release.beat];
    if (beat.spent || beat.epoch != tankFlightEpoch || beat.release.seq != data.release.seq) return;
    beat.spent = true;
    auto hit = data.release;
    const auto& ack = glue.k2.acks[hit.slot];
    hit.flags = kja_tank02::Impact;
    hit.sequence_id = data.release.seq;
    hit.phase_ms = ack.phase_ms;
    hit.phase_seq = ack.phase_seq;
    hit.contact = {at[0] / metres, at[1] / metres, at[2] / metres};
    tankSubmit(hit); // native bridge checks its current clip lease, tempo, token and roll
}

void tankShove(const kja_cr_verdict& verdict) {
    if (verdict.slot >= KJA_CR_SLOTS || verdict.status != KJA_CR_VS_ROLLED ||
        verdict.damage <= 0 || verdict.result < 1 || verdict.result > 3 ||
        verdict.target != glue.k2.player_id || verdict.flags & KJA_CR_VF_KILLED ||
        glue.k2.flags & KJA_CR_K_PAUSED ||
        !kja_cr_win::fresh(verdict.qpc, kja_cr_win::now(), kja_cr_win::frequency())) return;
    const auto& st = glue.E.ja.strikes[verdict.strike_seq % KJA_CR_STRIKES];
    if (st.seq != verdict.strike_seq || st.flags != kja_tank02::Impact ||
        st.owner_epoch != verdict.owner_epoch || st.attacker != verdict.attacker ||
        st.producer_session != verdict.producer_session || st.slot != verdict.slot ||
        st.target != verdict.target || st.target_generation != glue.k2.player_generation ||
        st.attack_id >= glue.T.at.size() || !kja_tank02::bomb(glue.T.at[st.attack_id].tank_fire()) ||
        !bodyIndex(st.slot) || st.host_epoch != glue.k2.host_epoch ||
        glue.k2.grants[st.slot].owner_epoch != st.owner_epoch) return;
    auto* player = &g_entities[0];
    if (!player->inuse || !player->client || player->health <= 0 ||
        playerHeld || svcRider(nullptr, st.slot) || PM_InKnockDown(&player->client->ps) ||
        (level.time >= tankShoveTime && level.time - tankShoveTime < 900)) return;
    auto& ps = player->client->ps;
    vec3_t direction = {ps.origin[0] - st.contact.x * metres, ps.origin[1] - st.contact.y * metres, 0.f};
    if (VectorNormalize(direction) <= .01f) return;
    VectorMA(ps.velocity, kja_tank02::BombKnockbackUnits, direction, ps.velocity);
    ps.velocity[2] += kja_tank02::BombKnockbackUp;
    ps.pm_time = std::max(ps.pm_time, 90);
    ps.pm_flags |= PMF_TIME_KNOCKBACK;
    tankShoveTime = level.time;
    if (logOk()) gi.Printf("TANKDROID02 concussion seq=%u damage=%d shove=1\n", st.seq, int(verdict.damage));
}
