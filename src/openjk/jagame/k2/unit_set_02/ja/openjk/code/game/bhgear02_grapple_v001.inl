// SP adapter. Called only after a first-collider trace, exact actor identity and training checks.
#ifdef KJA_BRIDGE
bool latchActor(Target victim) override {
    if (!hostile(victim)) return false;
    auto* target = &g_entities[victim.entity];
    if (!target->inuse || !target->client || target->health <= 0 ||
        KJA_NpcHeld(target) || KJA_NpcFrozen(target)) return false;

    if (KJA_JetpackForceFall(target, actor, KJA_JetpackHit::Grapple)) {
        gi.Printf("BHGEAR02 grapple kind=flyer actor=%u gen=%u\n", victim.native, victim.generation);
        return true;
    }

    auto& ps = target->client->ps;
    const auto* groundPull = gi.cvar("kja_bhgear02_ground_pull", "1", 0);
    if (!groundPull || !groundPull->integer || !target->NPC || !target->clipmask || ps.pm_type != PM_NORMAL ||
        (target->flags & FL_NO_KNOCKBACK) ||
        ps.groundEntityNum == ENTITYNUM_NONE || ps.pm_time || ::PM_InKnockDown(&ps) ||
        ::PM_LockedAnim(ps.legsAnim) ||
        (ps.eFlags & (EF_LOCKED_TO_WEAPON | EF_HELD_BY_RANCOR | EF_HELD_BY_WAMPA | EF_HELD_BY_SAND_CREATURE)))
        return false;

    Vec toward = xyz(actor->client->ps.origin) - xyz(ps.origin);
    toward.z = 0.0f;
    const float distance = length(toward);
    if (distance < 64.0f) return false;
    const float speed = std::min(240.0f, (distance - 48.0f) * 4.0f);
    const Vec pull = unit(toward) * speed;
    vec3_t goal;
    store(xyz(ps.origin) + pull * 0.18f, goal);
    trace_t path{};
    gi.trace(&path, ps.origin, target->mins, target->maxs, goal, target->s.number,
             target->clipmask, G2_NOCOLLIDE, 0);
    if (path.startsolid || path.allsolid || path.fraction < 1.0f) return false;
    vec3_t below;
    VectorCopy(goal, below);
    below[2] -= 24.0f;
    gi.trace(&path, goal, target->mins, target->maxs, below, target->s.number,
             target->clipmask, G2_NOCOLLIDE, 0);
    if (path.startsolid || path.allsolid || path.fraction >= 1.0f || path.plane.normal[2] < 0.7f)
        return false;

    ps.velocity[0] = pull.x;
    ps.velocity[1] = pull.y;
    ps.weaponTime = std::max(ps.weaponTime, 180);
    ps.pm_time = 180;
    ps.pm_flags |= PMF_TIME_KNOCKBACK;
    gi.Printf("BHGEAR02 grapple kind=ground actor=%u gen=%u stagger_ms=180 speed=%.1f\n",
              victim.native, victim.generation, speed);
    return true;
}
#endif
