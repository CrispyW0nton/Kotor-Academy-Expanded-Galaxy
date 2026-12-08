// Included after the shared Calo socket, support, and sweep helpers.
bool bhfxPullEligible(Slot& s, gentity_t* source, gentity_t* victim, bool contact) {
    if (!betaSameTarget(s, victim) || !KJA_CompOpponents(source, victim) ||
        !KJA_StealthAllows(source, victim) || KJA_NpcHeld(victim) ||
        KJA_NpcFrozen(victim) || !victim->clipmask || victim->waterlevel ||
        (victim->flags & FL_NO_KNOCKBACK) || !std::isfinite(metres) || metres <= 0.f)
        return false;
    auto& ps = victim->client->ps;
    const int slot=slotIndex(victim);
    const bool powered=slot>=0 && slots[slot].jetFlight.phase==kja_jetfall::Phase::Powered;
    if (ps.pm_type != PM_NORMAL || (!powered && ps.groundEntityNum==ENTITYNUM_NONE) || ps.pm_time ||
        victim->forcePushTime > level.time || PM_InKnockDown(&ps) || PM_LockedAnim(ps.legsAnim) ||
        (ps.eFlags & (EF_LOCKED_TO_WEAPON | EF_HELD_BY_RANCOR | EF_HELD_BY_WAMPA | EF_HELD_BY_SAND_CREATURE)))
        return false;
    const float gap = std::hypot(source->currentOrigin[0] - victim->currentOrigin[0],
                                 source->currentOrigin[1] - victim->currentOrigin[1]) / metres;
    const float dz = (source->currentOrigin[2] - victim->currentOrigin[2]) / metres;
    return !contact || kja_bhfxpull::start_range(gap, dz);
}

void bhfxRelease(Slot& s, const char* reason) {
    auto& b = s.calo;
    if (!b.pull.stamp) return;
    gi.Printf("BHFXPULL03 release mode=jka actor=%08x gen=%u epoch=%u cue=%u target=%08x target_gen=%u stamp=%u reason=%s moved_m=%.3f\n",
        s.id,s.generation,s.epoch,b.pull.cue,b.pull.target,b.pull.generation,b.pull.stamp,reason,b.pullTravel);
    b.pull = {};
}

void bhfxPullTick(int index, Slot& s) {
    using namespace kja_bhfxpull;
    auto& b = s.calo;
    auto& pull = b.pull;
    if (!pull.stamp) return;
    auto* source = s.ent;
    auto* victim = source ? source->enemy : nullptr;
    kja_calo::Host host{};
    if (!jetJka || !source || !source->client || !live(s) || caloDisabled(s, source) ||
        pull.cue != b.kitTell || pull.target != b.betaTarget || pull.generation != b.betaTargetGen ||
        s.grant.hp < b.hpAtTell || !caloRead(index, s, host) ||
        !((bobaflight139::packed(host.ready) ? kja_bhkitbeta::capabilities(host.ready) :
             kja_bhkitbeta::namedGear(host.ready)) & kja_bhkitbeta::hook) ||
        !bhfxPullEligible(s, source, victim, false)) {
        bhfxRelease(s, "interrupted");
        return;
    }
    if (!pull.accepted) {
        if (host.kitImpactAck == pull.stamp) {
            if (!pull.admit(host.pullAck, host.pullCue, level.time)) {
                bhfxRelease(s, "native_refused");
                return;
            }
            const int slot=slotIndex(victim);
            if (slot>=0 && slots[slot].jetFlight.phase==kja_jetfall::Phase::Powered) {
                const bool cut=KJA_JetpackForceFall(victim,source,KJA_JetpackHit::Grapple);
                bhfxRelease(s,cut?"powered_cut":"powered_refused");
                return;
            }
            b.pullStepAt = level.time;
        } else if (level.time < pull.issued || level.time - pull.issued > ackMs) {
            bhfxRelease(s, "ack_timeout");
        }
        return;
    }
    if (host.pullAck != pull.stamp || host.pullCue != pull.cue ||
        level.time - pull.issued > travelMs) {
        bhfxRelease(s, "expired");
        return;
    }
    const int dt = level.time - b.pullStepAt;
    if (!dt) return;
    b.pullStepAt = level.time;
    const int victimSlot = slotIndex(victim);
    if (victim != &g_entities[0] &&
        (victimSlot < 0 || !live(slots[victimSlot]) ||
         slots[victimSlot].calo.action != kja_calo::None)) {
        bhfxRelease(s, "victim_owner");
        return;
    }
    // A victim advances at most once per server frame, even with two attackers.
    static uint32_t movedId[MAX_GENTITIES]{};
    static int movedAt[MAX_GENTITIES]{};
    const int entity = victim->s.number;
    if (entity < 0 || entity >= MAX_GENTITIES ||
        (movedId[entity] == pull.target && movedAt[entity] == level.time)) {
        bhfxRelease(s, "contended");
        return;
    }
    vec3_t direction{}, muzzle{}, aim{}, goal{}, floor{};
    VectorSubtract(source->currentOrigin, victim->currentOrigin, direction);
    const float dz = direction[2] / metres;
    direction[2] = 0.f;
    const float gap = VectorNormalize(direction) / metres;
    const float step = advance(gap, dz, dt);
    const int socket = b.pullLeft ? source->handLBolt : source->handRBolt;
    CalcEntitySpot(victim, SPOT_CHEST, aim);
    const bool socketOk=(host.ready&wristair163::readyBit)
        ? mountedWrist::origin(s,pull.cue,kja_calo::Grapnel,pull.target,pull.generation,aim,muzzle,false)
        : bhgear::socketOrigin(source,socket,muzzle);
    if (!(step > 0.f) || !socketOk) {
        bhfxRelease(s, gap <= standOff + .02f ? "standoff" : "range_or_socket");
        return;
    }
    trace_t cable{};
    gi.trace(&cable, muzzle, nullptr, nullptr, aim, source->s.number, MASK_SHOT, G2_NOCOLLIDE, 0);
    VectorMA(victim->client->ps.origin, step * metres, direction, goal);
    if (cable.startsolid || cable.allsolid || cable.entityNum != entity ||
        (cable.surfaceFlags & SURF_NOIMPACT) || !caloSupport(victim, goal, floor) ||
        std::fabs(floor[2] - victim->client->ps.origin[2]) > maxRise * metres ||
        !caloSweep(victim, victim->client->ps.origin, floor, 0.f)) {
        bhfxRelease(s, "wall_los_or_floor");
        return;
    }
    auto& ps = victim->client->ps;
    VectorCopy(floor, ps.origin);
    VectorCopy(floor, victim->currentOrigin);
    VectorCopy(floor, victim->s.pos.trBase);
    ps.velocity[0] = ps.velocity[1] = 0.f;
    gi.linkentity(victim);
    movedId[entity] = pull.target;
    movedAt[entity] = level.time;
    b.pullTravel += step;
    if (level.time >= b.pullDrawAt) {
        bhgear::emitCue(source, bhgear::Cue::cable, bhgear::xyz(muzzle),
                         bhgear::xyz(cable.endpos), b.pullLeft, true,(host.ready&wristair163::readyBit)!=0);
        if (b.pullDrawAt == 0)
            gi.Printf("BHFXPULL03 travel mode=jka actor=%08x gen=%u epoch=%u cue=%u target=%08x target_gen=%u stamp=%u gap_m=%.3f\n",
                s.id,s.generation,s.epoch,pull.cue,pull.target,pull.generation,pull.stamp,gap);
        b.pullDrawAt = level.time + 70;
    }
}
