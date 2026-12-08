// Included after the existing ranged trace, facing and movement helpers.
namespace enemy_ai_fix01 {
using kja_enemy_ai_fix01::Tactic;

bool tacticsOn() {
    static cvar_t* enabled = gi.cvar("kja_enemy_ai_fix01", "1", CVAR_ARCHIVE);
    return enabled->integer != 0;
}

struct Sample {
    uint32_t id = 0, gen = 0, epoch = 0, host = 0, area = 0;
    int when = -1, reportAt = 0;
    bool moving = false;
    vec3_t last{};
    float distance = 0.f;
    unsigned move = 0, fire = 0, cover = 0, strafe = 0, flank = 0;
};
Sample samples[KJA_NPC_SLOTS];

Sample& sample(const Slot& s, int i) {
    auto& q = samples[i];
    if (q.id != s.id || q.gen != s.generation || q.epoch != s.epoch ||
        q.host != k2.host_epoch || q.area != k2.area_id || level.time < q.when) {
        q = Sample{};
        q.id = s.id;
        q.gen = s.generation;
        q.epoch = s.epoch;
        q.host = k2.host_epoch;
        q.area = k2.area_id;
        q.reportAt = level.time + 1500;
    }
    return q;
}

bool tracked(const Slot& s, gentity_t* e) {
    return !kja_companion::ally(s.grant) && !s.held && !s.frozen &&
        !KJA_NpcHeld(e) && !KJA_NpcFrozen(e) && !PM_InKnockDown(&e->client->ps);
}

void observed(gentity_t* e, const usercmd_t* cmd) {
    static cvar_t* logging = gi.cvar("kja_enemy_ai_fix01_log", "0", 0);
    if (!logging->integer || !usable || !cmd) return;
    const int i = slotIndex(e);
    if (i < 0) return;
    const auto& s = slots[i];
    auto& q = sample(s, i);
    const bool active = tracked(s, e);
    if (q.when == level.time) {
        if (!active) q.moving = false;
        return;
    }
    const float scale = kja_eai04_game::unitsPerMetre();
    if (active && q.moving && q.when >= 0 && level.time - q.when <= 250) {
        vec3_t delta;
        VectorSubtract(e->currentOrigin, q.last, delta);
        delta[2] = 0.f;
        const float metresMoved = VectorLength(delta) / scale;
        if (metresMoved >= .015f && metresMoved <= 1.2f) {
            q.distance += metresMoved;
            ++q.move;
        }
    }
    q.moving = active && (cmd->forwardmove || cmd->rightmove);
    q.when = level.time;
    VectorCopy(e->currentOrigin, q.last);
    if (!active || level.time < q.reportAt) return;
    q.reportAt = level.time + 1500;
    const int w = e->client->ps.weapon;
    const int ammoIndex = w > WP_NONE && w < WP_NUM_WEAPONS ? weaponData[w].ammoIndex : -1;
    const int ammo = ammoIndex >= 0 && ammoIndex < AMMO_MAX ? e->client->ps.ammo[ammoIndex] : -1;
    gi.Printf("ENEMYAIFIX01 stat map=%s host=%u area=%08x id=%08x gen=%u ep=%u ms=%d move=%u cm=%u fire=%u cover=%u strafe=%u flank=%u weapon=%d ammo=%d\n",
        level.mapname, q.host, q.area, q.id, q.gen, q.epoch, q.when, q.move,
        unsigned(q.distance * 100.f), q.fire, q.cover, q.strafe, q.flank, w, ammo);
}

void countShot(gentity_t* e) {
    static cvar_t* logging = gi.cvar("kja_enemy_ai_fix01_log", "0", 0);
    if (!logging->integer || !usable) return;
    const int i = slotIndex(e);
    if (i >= 0 && tracked(slots[i], e)) ++sample(slots[i], i).fire;
}

void countArrival(const Slot& s, int i, Tactic tactic) {
    auto& q = sample(s, i);
    switch (tactic) {
    case Tactic::Cover: ++q.cover; break;
    case Tactic::Strafe: ++q.strafe; break;
    case Tactic::Flank: ++q.flank; break;
    default: break;
    }
}

bool sheltered(gentity_t* e, gentity_t* threat, const vec3_t origin) {
    vec3_t eye, at;
    kja_fai01_game::eyeOf(threat, eye);
    VectorCopy(origin, at);
    at[2] += float(e->client->ps.viewheight);
    trace_t tr;
    gi.trace(&tr, eye, nullptr, nullptr, at, threat->s.number, MASK_SOLID, G2_NOCOLLIDE, 0);
    return !tr.startsolid && !tr.allsolid && tr.fraction < 1.f && tr.entityNum == ENTITYNUM_WORLD;
}

bool plan(gentity_t* e, gentity_t* target, kja_ranged01_ja::Actor& a, Tactic tactic,
          float startRange, float closeRange, float scale) {
    vec3_t radial;
    VectorSubtract(target->currentOrigin, e->currentOrigin, radial);
    radial[2] = 0.f;
    if (VectorNormalize(radial) <= 0.f) return false;

    const float offsets[] = {1.05f, 1.40f, 1.85f};
    const float step = float(a.tune.move) + (tactic == Tactic::Flank ? 1.f : 0.f);
    const int sides[] = {a.tacticSide, -a.tacticSide};
    for (const int side : sides) {
        for (const float offset : offsets) {
            const float lateral = step * sinf(offset);
            const float forward = step * cosf(offset);
            vec3_t want, landed;
            VectorCopy(e->currentOrigin, want);
            want[0] += scale * (forward * radial[0] - float(side) * lateral * radial[1]);
            want[1] += scale * (forward * radial[1] + float(side) * lateral * radial[0]);
            if (!kja_fai01_game::path(e, want, landed)) continue;
            const float gap = kja_ranged01_ja::spacing(e, landed);
            const float endRange = Distance(target->currentOrigin, landed) / scale;
            int traces = 0;
            const bool cover = tactic == Tactic::Cover;
            const bool hidden = cover && sheltered(e, target, landed) &&
                !kja_blos_game::check(e, target, landed, traces).visible;
            const bool visible = !cover && kja_blos_game::check(e, target, landed, traces).visible;
            if (!kja_enemy_ai_fix01::goal(tactic, startRange, endRange, closeRange, gap, lateral,
                                         visible, hidden)) continue;
            VectorCopy(landed, a.goal);
            a.tacticSide = -side;
            return true;
        }
    }
    return false;
}
}

void KJA_EnemyAiFixSample(gentity_t* e, const usercmd_t* cmd) {
    enemy_ai_fix01::observed(e, cmd);
}
