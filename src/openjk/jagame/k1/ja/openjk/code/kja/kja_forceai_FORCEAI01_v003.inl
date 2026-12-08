// Included privately in the SP NPC owner, above request. The host still selects and pays for the spell.
namespace kja_forceai01 {

struct Settings {
    cvar_t* enabled;
    cvar_t* debug;
    cvar_t* tell;
    cvar_t* recover;
    cvar_t* free;
    cvar_t* power;
    cvar_t* resist;
    cvar_t* gap;
    cvar_t* heal;
    cvar_t* saber;
    cvar_t* range;
    cvar_t* ally;
};

const Settings& settings() {
    static const Settings values{
        gi.cvar("kja_forceai01", "1", CVAR_ARCHIVE),
        gi.cvar("kja_forceai01_debug", "0", 0),
        gi.cvar("kja_forceai01_tell_ms", "750", CVAR_ARCHIVE),
        gi.cvar("kja_forceai01_recover_ms", "700", CVAR_ARCHIVE),
        gi.cvar("kja_forceai01_free_ms", "1800", CVAR_ARCHIVE),
        gi.cvar("kja_forceai01_power_ms", "4400", CVAR_ARCHIVE),
        gi.cvar("kja_forceai01_resist_ms", "10000", CVAR_ARCHIVE),
        gi.cvar("kja_forceai01_gap_ms", "1450", CVAR_ARCHIVE),
        gi.cvar("kja_forceai01_heal_pct", "35", CVAR_ARCHIVE),
        gi.cvar("kja_forceai01_saber_cm", "225", CVAR_ARCHIVE),
        gi.cvar("kja_forceai01_range_cm", "825", CVAR_ARCHIVE),
        gi.cvar("kja_forceai01_ally_cm", "1400", CVAR_ARCHIVE)
    };
    return values;
}

enum Phase { Ready, Tell, Dispatch, Await, Recover };

struct State {
    uint32_t id = 0, generation = 0, epoch = 0, sequence = 0;
    Phase phase = Ready;
    int power = -1, deadline = 0, evaluateAt = 0, hp = 0, pose = 0;
    int cooldown[NUM_FORCE_POWERS]{};
    int last = -1;
    bool healed = false;
    int saber53TraceAt[4]{}; // SABER53 cast phase and selection witnesses
};

struct Encounter {
    uint32_t host = 0, session = 0, player = 0;
    int lastTime = -1, owner = -1, lastOwner = -1, nextTurn = 0, freeAt = 0;
    int swingAt = -10000, castAt = -10000;
    bool controlled = false;
    State actors[KJA_NPC_SLOTS]{};
};

Encounter fight;

bool saber53Power(const Slot& s) {
    const uint32_t w = s.grant.profile_id;
    return (w & 0xe0000000u) == 0x60000000u && (w & 0x08000000u);
}

bool saber53OrdinaryMap() {
    const char* map = strrchr(level.mapname, '/');
    map = map ? map + 1 : level.mapname;
    if (!Q_stricmpn(map, "kja_", 4)) map += 4;
    return !Q_stricmp(map, "903mal") || !Q_stricmp(map, "905mal") || !Q_stricmp(map, "906mal")
        || !Q_stricmp(map, "851nih") || !Q_stricmp(map, "852nih");
}

bool protectedMap() {
    // Map-wide holds cover boss grants whose identity is absent from the JA grant.
    const char* map = strrchr(level.mapname, '/');
    map = map ? map + 1 : level.mapname;
    if (!Q_stricmpn(map, "kja_", 4)) map += 4;
    return !Q_stricmpn(map, "262tel", 6) || !Q_stricmpn(map, "851nih", 6)
        || !Q_stricmpn(map, "852nih", 6)
        || !Q_stricmpn(map, "901mal", 6) || !Q_stricmpn(map, "902mal", 6)
        || !Q_stricmpn(map, "903mal", 6) || !Q_stricmpn(map, "904mal", 6)
        || !Q_stricmpn(map, "905mal", 6) || !Q_stricmpn(map, "906mal", 6)
        || !Q_stricmpn(map, "907mal", 6) || !Q_stricmpn(map, "910mal", 6)
        || !Q_stricmpn(map, "910dag", 6);
}

bool managed(const Slot& s, int index) {
    if (!settings().enabled->integer || !(s.grant.flags & KJA_NPC_G_FORCE)
        || (s.grant.flags & (KJA_NPC_G_TRANSFORM_ONLY | KJA_NPC_G_BOSS))
        || kja_companion::ally(s.grant) || KJA_Cr02Body(index)) return false;
    if (!live(s) || s.ent->client->ps.weapon != WP_SABER ||
        (protectedMap() && !(saber53Power(s) && saber53OrdinaryMap()))) return false;
    const char* type = s.grant.npc_type;
    return Q_stricmp(type, "desann_malak01") && Q_stricmp(type, "bandon_tact01")
        && (Q_stricmp(type, "calo_hunter01") && Q_stricmp(type, "br02_bendak")) && Q_stricmp(type, "huyang");
}

bool sameOwner(const State& a, const Slot& s) {
    return a.id == s.id && a.generation == s.generation && a.epoch == s.epoch;
}

int freeDelay() {
    return clampi(settings().free->integer, 1500, 6000);
}

int recoverDelay() {
    return clampi(settings().recover->integer, 500, 2500);
}

void log(const Slot& s, int power, const char* event, int detail = 0) {
    if (saber53Power(s)) {
        const int i = int(&s - slots);
        auto& a = fight.actors[i];
        const unsigned channel = !Q_stricmp(event, "tell") ? 0 : !Q_stricmp(event, "submitted") ? 1 :
            !Q_stricmpn(event, "host_", 5) ? 2 : 3;
        if (level.time >= a.saber53TraceAt[channel] || a.saber53TraceAt[channel] - level.time > 500) {
            a.saber53TraceAt[channel] = level.time + 500;
            gi.Printf("SABER53 force_%s id=%08x epoch=%u power=%d value=%d time=%d\n",
                event, s.id, s.epoch, power, detail, level.time);
        }
    }
    if (settings().debug->integer)
        gi.Printf("FORCEAI01 %s id=%08x epoch=%u power=%d detail=%d time=%d\n",
            event, s.id, s.epoch, power, detail, level.time);
}

void releaseTurn(int index) {
    KJA_EnemyKitEndForce(index);
    if (fight.owner != index) return;
    fight.lastOwner = index;
    fight.owner = -1;
    const int skill = clampi(k2.player.spskill, 0, 2);
    fight.nextTurn = level.time + clampi(settings().gap->integer, 850, 5000)
        + (1 - skill) * 200;
}

bool control(int power) {
    return power == FP_PUSH || power == FP_PULL || power == FP_GRIP;
}

bool affectsControl(const Slot& s, int power) {
    return control(power) || (saber53Power(s) && power == FP_LIGHTNING);
}

void sync() {
    if (fight.lastTime > level.time || fight.host != k2.host_epoch
        || fight.session != ja.producer_session || fight.player != k2.player_id) {
        fight = Encounter{};
        fight.host = k2.host_epoch;
        fight.session = ja.producer_session;
        fight.player = k2.player_id;
    }
    if (fight.lastTime == level.time) return;
    fight.lastTime = level.time;
    gentity_t& player = g_entities[0];
    const bool controlled = playerHeld || playerYield
        || (k2.player.effects & (KJA_NPC_E_HELPLESS | KJA_NPC_E_KNOCKDOWN | KJA_NPC_E_FEARED))
        || (player.client && PM_InKnockDown(&player.client->ps));
    if (player.client) {
        const playerState_t& p = player.client->ps;
        if (PM_SaberInAttack(p.saberMove)) fight.swingAt = level.time;
        if (p.torsoAnimTimer > 0 && PM_ForceAnim(p.torsoAnim)) fight.castAt = level.time;
    }
    if (controlled || fight.controlled) fight.freeAt = level.time + freeDelay();
    fight.controlled = controlled;

    if (fight.owner < 0) return;
    const int index = fight.owner;
    State& a = fight.actors[index];
    Slot& s = slots[index];
    const bool awaiting = a.phase == Await;
    if (!sameOwner(a, s) || !live(s) || a.phase == Ready
        || (awaiting && s.force.sequence != a.sequence)
        || (!awaiting && level.time > a.deadline + 400)) {
        // The host may still be unwinding an interrupted or lost control request.
        if (awaiting && affectsControl(s, a.power)) fight.freeAt = level.time + freeDelay();
        a.phase = Ready;
        a.evaluateAt = level.time + recoverDelay();
        releaseTurn(index);
    }
}

bool allowRequest(const Slot& s, int index, int power) {
    if (!managed(s, index)) return true;
    const State& a = fight.actors[index];
    return fight.owner == index && sameOwner(a, s) && a.phase == Dispatch && a.power == power;
}

void castReply(const Slot& s, int index, int power, const kja_npc_cast_reply& result) {
    State& a = fight.actors[index];
    if (power < 0 || power >= NUM_FORCE_POWERS || !sameOwner(a, s)
        || a.phase != Await || result.sequence != a.sequence || a.power != power) return;

    const int now = level.time;
    switch (result.status) {
    case KJA_NPC_C_STARTED:
        if (power == FP_HEAL || power == FP_DRAIN) a.healed = true;
        log(s, power, "host_started", result.fp_after);
        break;
    case KJA_NPC_C_EFFECT:
        if (affectsControl(s, power)) fight.freeAt = now + freeDelay();
        log(s, power, "host_effect", result.k2_spell);
        break;
    case KJA_NPC_C_RESISTED:
    case KJA_NPC_C_IMMUNE:
        a.cooldown[power] = now + clampi(settings().resist->integer, 6000, 30000);
        log(s, power, "host_refusal", result.status);
        break;
    default:
        if (!terminal_status(result.status)) break;
        if (refused_status(result.status))
            a.cooldown[power] = now + clampi(settings().resist->integer, 6000, 30000);
        if (affectsControl(s, power) && s.force.started && fight.freeAt < now + freeDelay())
            fight.freeAt = now + freeDelay();
        a.phase = Recover;
        a.deadline = now + recoverDelay();
        log(s, power, "host_terminal", result.status);
        break;
    }
}

struct Signals {
    float distance = 0, saber = 0, range = 0;
    bool healthy = true, master = false, airborne = false, thrown = false;
    bool casting = false, rushing = false, nearDrop = false, guard = false;
    bool usingSaber = false, punish = false, parried = false, controlOpen = false;
    bool saber53 = false;
};

bool readyToAct(const Slot& s) {
    gentity_t* e = s.ent;
    playerState_t& p = e->client->ps;
    return !s.held && !s.frozen && !PM_InKnockDown(&p) && !PM_InRoll(&p)
        && e->painDebounceTime <= level.time && p.groundEntityNum != ENTITYNUM_NONE
        && p.saberLockTime <= level.time && !p.saberInFlight;
}

Signals sense(const Slot& s, gentity_t& player) {
    Signals x;
    x.saber53 = saber53Power(s);
    gentity_t& actor = *s.ent;
    const playerState_t& a = actor.client->ps;
    const playerState_t& p = player.client->ps;
    const float unit = metres / 100.f;
    x.saber = unit * clampi(settings().saber->integer, 160, 400);
    x.range = unit * clampi(settings().range->integer, 450, 1000);
    vec3_t delta;
    VectorSubtract(actor.currentOrigin, player.currentOrigin, delta);
    x.distance = VectorLength(delta);
    x.healthy = s.grant.max_hp <= 0 || 100ll * s.grant.hp >
        static_cast<long long>(s.grant.max_hp) * clampi(settings().heal->integer, 15, 50);
    x.master = s.grant.rank >= RANK_LT_COMM;
    x.airborne = p.groundEntityNum == ENTITYNUM_NONE || (p.pm_flags & PMF_STUCK_TO_WALL)
        || p.legsAnim == BOTH_WALL_RUN_LEFT || p.legsAnim == BOTH_WALL_RUN_RIGHT;
    x.thrown = p.saberInFlight != 0;
    x.casting = level.time - fight.castAt <= 250;
    x.usingSaber = PM_SaberInAttack(p.saberMove) || PM_SaberInSpecialAttack(p.torsoAnim);
    x.guard = p.weapon == WP_SABER && !x.usingSaber && (player.client->buttons & BUTTON_BLOCKING);
    x.punish = !x.usingSaber && p.weapon == WP_SABER && !x.guard
        && level.time - fight.swingAt <= 450 && p.weaponTime > 0;
    x.parried = PM_SaberInParry(a.saberMove);
    x.controlOpen = !fight.controlled && level.time >= fight.freeAt
        && !PM_InRoll(&player.client->ps) && p.saberLockTime <= level.time;
    if (x.distance > x.saber && x.distance <= x.range) {
        VectorNormalize(delta);
        x.rushing = DotProduct(p.velocity, delta) > 5.f * metres;
        if (x.master && !x.airborne && x.controlOpen) {
            vec3_t traceStart, traceEnd;
            VectorMA(player.currentOrigin, -0.75f * metres, delta, traceStart);
            VectorCopy(traceStart, traceEnd);
            traceEnd[2] -= 2.f * metres;
            trace_t ledge;
            gi.trace(&ledge, traceStart, nullptr, nullptr, traceEnd, player.s.number, MASK_SOLID, G2_NOCOLLIDE, 0);
            x.nearDrop = !ledge.startsolid && ledge.fraction >= 1.f;
        }
    }
    return x;
}

int score(int power, const Signals& x, const State& a) {
    if (x.distance > x.range && power != FP_SPEED) return 0;
    if (x.distance < x.saber && !x.punish
        && power != FP_PROTECT && power != FP_ABSORB) return 0;
    if ((control(power) || (x.saber53 && power == FP_LIGHTNING)) && (!x.controlOpen || x.guard)) return 0;
    if (x.thrown && power != FP_PROTECT && power != FP_ABSORB) return 0;
    switch (power) {
    case FP_PUSH: return x.airborne || x.rushing || x.casting ? 90 : x.nearDrop ? 72 : 0;
    case FP_PULL: return x.casting || x.airborne ? 78 : x.nearDrop ? 62 : 0;
    case FP_GRIP: return x.casting || x.rushing || x.punish ? 88 : 0;
    case FP_LIGHTNING: return !x.guard && !x.airborne ? (x.parried || x.punish ? 79 : 55) : 0;
    case FP_SABERTHROW: return !x.guard && x.distance >= x.saber * 1.6f ? 52 : 0;
    case FP_SPEED: return x.distance > x.saber * 1.8f && x.distance < x.range * 1.4f ? 58 : 0;
    case FP_HEAL: return !x.healthy && !a.healed && x.distance > x.saber * 1.5f ? 95 : 0;
    case FP_DRAIN: return !x.healthy && !a.healed && !x.guard && x.distance > x.saber * 1.5f ? 80 : 0;
    case FP_PROTECT: return x.thrown || x.casting ? 100 : 0;
    case FP_ABSORB: return x.casting || x.thrown ? 102 : 0;
    default: return 0;
    }
}

bool lineClear(const Slot& s, gentity_t& player, int power) {
    gentity_t& e = *s.ent;
    vec3_t from, to, sight;
    VectorCopy(e.currentOrigin, from);
    VectorCopy(player.currentOrigin, to);
    from[2] += e.client->ps.viewheight;
    to[2] += player.client->ps.viewheight / 2;
    vec3_t ray;
    VectorSubtract(to, from, ray);
    VectorCopy(ray, sight);
    VectorNormalize(sight);
    vec3_t forward;
    AngleVectors(e.client->ps.viewangles, forward, nullptr, nullptr);
    if (DotProduct(sight, forward) < 0.5f) return false;
    trace_t lane;
    gi.trace(&lane, from, nullptr, nullptr, to, e.s.number, MASK_SHOT, G2_NOCOLLIDE, 0);
    if (lane.startsolid || (lane.fraction < 1.f && lane.entityNum != player.s.number)) return false;
    if (self_power(power)) return true;

    // Native tiers may cover an area. Fence off bystanders near either endpoint.
    const bool broad = power == FP_LIGHTNING || power == FP_DRAIN || power == FP_GRIP
        || (power == FP_PUSH && s.grant.force_level[power] >= 3);
    const float pad = broad ? metres * (clampi(settings().ally->integer, 1400, 2400) / 100.f)
                            : metres * 0.8f;
    const float padSquared = pad * pad;
    const float lengthSquared = DistanceSquared(from, to);
    for (int i = 1; i < globals.num_entities; ++i) {
        gentity_t& other = g_entities[i];
        if (&other == &e || !other.inuse || !other.client || other.health <= 0) continue;
        if (broad && (DistanceSquared(other.currentOrigin, from) < padSquared
            || DistanceSquared(other.currentOrigin, to) < padSquared)) return false;
        vec3_t offset, closest;
        VectorSubtract(other.currentOrigin, from, offset);
        const float t = lengthSquared > 0 ? DotProduct(offset, ray) / lengthSquared : 0.f;
        if (t <= 0.f || t >= 1.f) continue;
        VectorMA(from, t, ray, closest);
        if (DistanceSquared(other.currentOrigin, closest) < padSquared) return false;
    }
    return true;
}

bool knownAndReady(const Slot& s, const State& a, int power) {
    const int now = level.time;
    if (!(s.grant.force_mask & (1u << power)) || !s.grant.force_level[power]
        || now < a.cooldown[power] || !s.force.may_request(power, now)) return false;
    if (power == FP_SABERTHROW && !KJA_OriginalSaberThrow()) return false;
    return !(s.ent->client->ps.forcePowersActive & (1u << power));
}

int select(const Slot& s, const State& a, const Signals& x, gentity_t& player) {
    int best = 0, backup = 0, chosen = -1, alternate = -1;
    constexpr int powers[]{FP_PUSH, FP_PULL, FP_GRIP, FP_LIGHTNING, FP_SABERTHROW,
                           FP_SPEED, FP_HEAL, FP_DRAIN, FP_PROTECT, FP_ABSORB};
    for (const int power : powers) {
        if (!knownAndReady(s, a, power)) continue;
        int weight = score(power, x, a);
        if (weight == 0) continue;
        if ((x.saber53 || x.master) && a.last == power) weight -= 25;
        if (s.grant.saber_style == SS_FAST && power == FP_SPEED) weight += 13;
        if (s.grant.saber_style == SS_STRONG && power == FP_PUSH) weight += 10;
        if (weight > best) {
            backup = best;
            alternate = chosen;
            best = weight;
            chosen = power;
        } else if (weight > backup) {
            backup = weight;
            alternate = power;
        }
    }
    if (chosen >= 0 && lineClear(s, player, chosen)) return chosen;
    return alternate >= 0 && lineClear(s, player, alternate) ? alternate : -1;
}

int tellPose(int power) {
    switch (power) {
    case FP_PULL: return BOTH_FORCEPULL;
    case FP_HEAL: return BOTH_FORCEHEAL_START;
    case FP_GRIP: return BOTH_FORCEGRIP_HOLD;
    default: return BOTH_FORCEPUSH;
    }
}

void hold(usercmd_t& cmd) {
    cmd.buttons = 0;
    cmd.forwardmove = cmd.rightmove = cmd.upmove = 0;
}

void cancel(Slot& s, State& a, int index, const char* reason) {
    playerState_t& ps = s.ent->client->ps;
    if (a.phase == Tell && ps.torsoAnim == a.pose) ps.torsoAnimTimer = 0;
    a.phase = Recover;
    a.deadline = level.time + recoverDelay();
    log(s, a.power, reason);
    if (fight.owner != index) a.phase = Ready;
}

bool think(Slot& s, int index, usercmd_t& cmd, bool (*submit)(Slot&, int, int)) {
    sync();
    State& a = fight.actors[index];
    if (!sameOwner(a, s)) {
        a = State{};
        a.id = s.id;
        a.generation = s.generation;
        a.epoch = s.epoch;
        a.evaluateAt = level.time + 1800;
    }

    gentity_t& player = g_entities[0];
    const bool targeting = usable && !playerYield && !k2OwnsPlayer
        && (k2.flags & KJA_NPC_K_FORCE) && k2.player_id
        && player.client && player.inuse && player.health > 0 && s.ent->enemy == &player
        && KJA_CompOpponents(s.ent, &player) && KJA_StealthAllows(s.ent, &player);
    if (a.phase == Await || a.phase == Recover) {
        if (a.phase == Recover && level.time >= a.deadline) {
            a.phase = Ready;
            releaseTurn(index);
        } else {
            if (!targeting || !readyToAct(s)) return false;
            KJA_EnemyKitTryForce(s.ent,index); // Maintain turn through native settlement.
            hold(cmd);
            return true;
        }
    }
    if (a.phase == Tell) {
        if (!targeting || !readyToAct(s) || s.grant.hp < a.hp
            || s.ent->client->ps.torsoAnim != a.pose) {
            cancel(s, a, index, "tell_interrupted");
            return false;
        }
        if (!KJA_EnemyKitTryForce(s.ent,index)) {
            cancel(s,a,index,"squad_turn_lost");
            return false;
        }
        if (level.time < a.deadline) {
            hold(cmd);
            return true;
        }
        const Signals x = sense(s, player);
        if (!knownAndReady(s, a, a.power) || !score(a.power, x, a) || s.grant.fp <= 0
            || !lineClear(s, player, a.power)) {
            cancel(s, a, index, "commit_recheck");
            return false;
        }
        a.phase = Dispatch;
        if (!submit(s, index, a.power)) {
            cancel(s, a, index, "dispatch_failed");
            return false;
        }
        a.phase = Await;
        a.sequence = s.force.sequence;
        a.last = a.power;
        a.cooldown[a.power] = level.time + clampi(settings().power->integer, 2500, 15000);
        log(s, a.power, "submitted", a.sequence);
        hold(cmd);
        return true;
    }
    const int readyAt = fight.nextTurn + (fight.lastOwner == index ? 900 : 0);
    if (!targeting || fight.owner >= 0 || level.time < readyAt || level.time < a.evaluateAt
        || s.force.sequence || s.grant.fp <= 0 || !readyToAct(s)) return false;

    playerState_t& ps = s.ent->client->ps;
    if (ps.weaponTime > 0 || PM_SaberInAttack(ps.saberMove) || PM_SaberInSpecialAttack(ps.torsoAnim)
        || (PM_ForceAnim(ps.torsoAnim) && ps.torsoAnimTimer > 0)) return false;
    a.evaluateAt = level.time + 250;
    const int power = select(s, a, sense(s, player), player);
    if (power < 0) {
        if (saber53Power(s)) log(s, power, "no_safe_cast");
        return false;
    }

    if (!KJA_EnemyKitTryForce(s.ent,index)) {
        if (saber53Power(s)) log(s, power, "turn_denied");
        return false;
    }
    a.pose = tellPose(power);
    NPC_SetAnim(s.ent, SETANIM_TORSO, a.pose, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
    if (ps.torsoAnim != a.pose) {
        KJA_EnemyKitEndForce(index);
        if (saber53Power(s)) log(s, power, "native_tell_refused");
        return false;
    }
    const int tellMs = clampi(settings().tell->integer, 700, 2000);
    if (ps.torsoAnimTimer < tellMs) ps.torsoAnimTimer = tellMs;
    fight.owner = index;
    a.power = power;
    a.hp = s.grant.hp;
    a.phase = Tell;
    a.deadline = level.time + tellMs;
    G_Sound(s.ent, G_SoundIndex("sound/weapons/force/see.wav"));
    log(s, power, "tell", tellMs);
    hold(cmd);
    return true;
}

} // namespace kja_forceai01
