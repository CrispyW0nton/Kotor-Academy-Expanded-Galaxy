// Included inside the Calo owner's unnamed namespace.
bool calokit01CaloEnabled(const Slot& s) {
    // Keep the shared player and Bendak switch independent of Calo's campaign and Foundry kit.
    if (bendakType(s.grant.npc_type)) return gi.cvar("kja_bhkitbeta_bendak", "1", CVAR_ARCHIVE)->integer != 0;
    const bool calonord = !Q_stricmp(s.grant.npc_type, "calo_hunter01");
    return gi.cvar(calonord ? "kja_calofix01" : "kja_calokit01",
                   calonord ? "1" : "0", CVAR_ARCHIVE)->integer != 0;
}

bool calokit01TryTell(Slot& s, gentity_t* e, kja_calo::Move move) {
    auto& b = s.calo;
    b.betaTarget = b.betaTargetGen = 0;
    b.kitAttack = move;
    b.kitTellAt = level.time;
    if (++b.kitTell == 0) ++b.kitTell;
    b.kitCatchTarget = 0;
    if (move == kja_calo::Rocket && e->enemy == &g_entities[0]) {
        uint32_t generation = 0;
        KJA_CompIdentity(e->enemy, b.kitCatchTarget, generation);
    }
    if (!KJA_CompIdentity(e->enemy,b.kitTargetId,b.kitTargetGen)) {
        b.kitAttack=kja_calo::None; return false;
    }
    CalcEntitySpot(e->enemy, SPOT_CHEST, b.kitAim);
    vec3_t aim;
    VectorSubtract(b.kitAim, e->currentOrigin, aim);
    if (VectorNormalize(aim) < 1.f || !caloAim(e, aim)) {
        b.kitAttack = kja_calo::None;
        return false;
    }
    const int animation = move == kja_calo::Flame ? BOTH_FORCELIGHTNING_START : BOTH_ATTACK3;
    NPC_SetAnim(e, SETANIM_TORSO, animation, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
    gi.Printf("BHKITBETA01 tell_pose id=%08x gen=%u epoch=%u cue=%u anim=%s anim_id=%d peer_selected=%d\n",
        s.id,s.generation,s.epoch,b.kitTell,
        move == kja_calo::Flame ? "BOTH_FORCELIGHTNING_START" : "BOTH_ATTACK3",
        animation,int(e->client->ps.torsoAnim == animation));
    gi.Printf("CALOKIT01 tell id=%08x cue=%u attack=%u red=%d\n",
              s.id, b.kitTell, unsigned(move), 0);
    return true;
}

bool calokit01Evading(const gentity_t* victim) {
    return PM_InRoll(&victim->client->ps) != qfalse;
}

void calokit01Impact(Slot& s, gentity_t* e, const vec3_t from, const vec3_t aim,
                     float range, kja_calo::Move attack, int directHit = ENTITYNUM_NONE) {
    auto& b = s.calo;
    if (b.kitHit.stamp != b.kitImpactAck) return;
    auto& hit = b.kitHit;
    if (++hit.stamp == 0) ++hit.stamp;
    hit.attack = attack;
    hit.count = 0;
    vec3_t mins, maxs;
    for (int i = 0; i < 3; ++i) {
        mins[i] = from[i] - range;
        maxs[i] = from[i] + range;
    }
    gentity_t* nearbyEntities[MAX_GENTITIES];
    const int count = gi.EntitiesInBox(mins, maxs, nearbyEntities, MAX_GENTITIES);
    for (int i = 0; i < count && hit.count < kja_calo::HitTargets; ++i) {
        auto* victim = nearbyEntities[i];
        if (!victim || !victim->inuse || !victim->client || victim->health <= 0 ||
            !KJA_CompOpponents(e, victim)) continue;
        vec3_t center, delta;
        CalcEntitySpot(victim, SPOT_CHEST, center);
        VectorSubtract(center, from, delta);
        const float distance = VectorNormalize(delta);
        const bool direct = directHit == victim->s.number;
        if (!direct && (distance > range || (attack == kja_calo::Flame && DotProduct(delta, aim) < .82f)))
            continue;
        trace_t trace{};
        gi.trace(&trace, from, nullptr, nullptr, center, e->s.number, MASK_SHOT, G2_NOCOLLIDE, 0);
        if (!direct && (trace.startsolid || trace.allsolid ||
            (trace.fraction < 1.f && trace.entityNum != victim->s.number))) continue;
        if (attack == kja_calo::Rocket && calokit01Evading(victim)) {
            gi.Printf("CALOKIT01 evade actor=%08x cue=%u attack=6 victim_ent=%d\n",
                      s.id, b.kitTell, victim->s.number);
            continue;
        }
        if ((attack==kja_calo::Flame || attack==kja_calo::Rocket) &&
            !kja_hkai01::tagged(s.grant.reserved[2])) {
            uint32_t id=0,generation=0;
            if (!KJA_CompIdentity(victim,id,generation) || id!=b.kitTargetId ||
                generation!=b.kitTargetGen) continue;
        }
        auto& target = hit.targets[hit.count];
        if (KJA_CompIdentity(victim, target.id, target.generation) &&
            (!b.betaTarget || (target.id == b.betaTarget && target.generation == b.betaTargetGen)))
            ++hit.count;
    }
    gi.Printf("CALOKIT01 contact id=%08x serial=%u attack=%u targets=%u\n",
              s.id, hit.stamp, unsigned(attack), hit.count);
    if (attack == kja_calo::Ram && !Q_stricmp(s.grant.npc_type, "calo_hunter01"))
        gi.Printf("CALOFIX01 ability=jetpack_ram id=%08x gen=%u epoch=%u cue=%u stage=contact_packet targets=%u\n",
                  s.id,s.generation,s.epoch,b.cue,hit.count);
}

#include "forcefix06_calo_rocket_ja_v001.inl"
#include "wrist_rocket_native.inl"

void calokit01Projectile(Slot& s, gentity_t* e) {
    if (!kja_hkai01::tagged(s.grant.reserved[2])) {wristRocketObserve(s,e);return;}
    auto& b = s.calo;
    if (!b.kitRocketUntil || b.kitCatchToken || level.time <= b.kitRocketAt) return;
    if (caloDisabled(s,e)) {
        b.kitRocketUntil=0;
        return;
    }
    if (forcefix06TryRocketCatch(s, e)) return;
    const int until = std::min(level.time, b.kitRocketUntil);
    const int step = until - b.kitRocketAt;
    if (step <= 0) {
        b.kitRocketUntil = 0;
        return;
    }
    vec3_t to, back;
    VectorMA(b.kitRocket, step * .001f * kja_calo::RocketSpeed, b.kitDir, to);
    trace_t trace{};
    gi.trace(&trace, b.kitRocket, nullptr, nullptr, to, e->s.number, MASK_SHOT, G2_NOCOLLIDE, 0);
    b.kitRocketAt = until;
    VectorScale(b.kitDir, -1, back);
    if (!trace.startsolid && !trace.allsolid && !(trace.surfaceFlags & SURF_NOIMPACT)) {
        if (level.time >= b.kitTrailAt) {
            G_PlayEffect("kja/calokit01/rocket_trail", trace.endpos, b.kitDir);
            b.kitTrailAt = level.time + 42;
        }
        if (trace.fraction < 1.f || until == b.kitRocketUntil) {
            vec3_t splash;
            VectorMA(trace.endpos, 2.f, trace.fraction < 1.f ? trace.plane.normal : back, splash);
            G_PlayEffect("kja/calokit01/rocket_impact", trace.endpos, back);
            calokit01Impact(s, e, splash, b.kitDir, kja_calo::RocketRadius,
                           kja_calo::Rocket, trace.entityNum);
        }
    }
    if (trace.startsolid || trace.allsolid || trace.fraction < 1.f || until == b.kitRocketUntil)
        b.kitRocketUntil = 0;
    else VectorCopy(trace.endpos, b.kitRocket);
}

bool calokit01Release(Slot& s, gentity_t* e, const kja_calo::Host& host) {
    auto& b = s.calo;
    if (b.kitAttack == kja_calo::None || KJA_JetstateAttackLocked(e)) return false;
    const auto attack = b.kitAttack;
    const int elapsed = level.time - b.kitTellAt;
    if (elapsed > 1100 || s.grant.hp < b.hpAtTell) {
        b.kitAttack = kja_calo::None;
        return false;
    }
    uint32_t target=0,generation=0;
    if (!e->enemy || !KJA_CompIdentity(e->enemy,target,generation) ||
        target!=b.kitTargetId || generation!=b.kitTargetGen ||
        !KJA_CompOpponents(e,e->enemy) || !KJA_StealthAllows(e,e->enemy)) {
        b.kitAttack=kja_calo::None;
        return false;
    }
    CalcEntitySpot(e->enemy,SPOT_CHEST,b.kitAim);
    const int wait = attack == kja_calo::Rocket ? 540 : 420;
    if (elapsed < wait || host.kitCueAck != b.kitTell) return true;
    if (b.kitHit.stamp != b.kitImpactAck) return true;
    vec3_t muzzle, aim;
    const bool left = attack == kja_calo::Flame ||
        (attack == kja_calo::Rocket && (host.ready & kja_calo::fittedLeftWrist));
    const int bolt = left ? e->handLBolt : e->handRBolt;
    const bool mounted=(host.ready&wristair163::readyBit)!=0;
    if (mounted && !mountedWrist::origin(s,b.kitTell,attack,target,generation,b.kitAim,muzzle)) return true;
    if (!mounted && !bhgear::socketOrigin(e, bolt, muzzle)) {
        b.kitAttack = kja_calo::None;
        return false;
    }
    VectorSubtract(b.kitAim, muzzle, aim);
    b.kitAttack = kja_calo::None;
    if (VectorNormalize(aim) < 1.f) return false;
    if (attack == kja_calo::Flame) {
        bhgear::emitCue(e, bhgear::Cue::flame, bhgear::xyz(muzzle), bhgear::xyz(b.kitAim), true, true, mounted);
        vec3_t end;
        VectorMA(muzzle, 160.f, aim, end);
        trace_t trace{};
        gi.trace(&trace, muzzle, nullptr, nullptr, end, e->s.number, MASK_SHOT, G2_NOCOLLIDE, 0);
        if (!trace.startsolid && !trace.allsolid && trace.fraction < 1.f &&
            !(trace.surfaceFlags & SURF_NOIMPACT))
            G_PlayEffect("kja/calokit01/flame_impact", trace.endpos, trace.plane.normal);
        calokit01Impact(s, e, muzzle, aim, 160.f, attack);
        if (!b.bobaMotor) caloFinish(s,680);
    } else {
        VectorCopy(muzzle, b.kitRocket);
        VectorCopy(aim, b.kitDir);
        b.kitCatchToken=0;
        b.kitCatchEpoch=s.epoch;
        b.kitCatchRolled=false;
        if (!wristRocketLaunch(s,e,muzzle,aim,false,left || mounted)) return false;
        const auto& flight=wristFlights[wristRocketOrdinal(s)];
        if (!KJA_VfxWristLive(&g_entities[flight.entity]))
            bhgear::emitCue(e, bhgear::Cue::rocketLaunch, bhgear::xyz(muzzle), bhgear::xyz(b.kitAim), left, true, mounted);
        ++b.kitShots;
    }
    gi.Printf("BHKITBETA01 wrist id=%08x gen=%u epoch=%u cue=%u attack=%u socket=%d origin=%.2f,%.2f,%.2f\n",
        s.id,s.generation,s.epoch,b.kitTell,unsigned(attack),bolt,muzzle[0],muzzle[1],muzzle[2]);
    gi.Printf("CALOKIT01 launch id=%08x cue=%u attack=%u shot=%u\n",
              s.id, b.kitTell, unsigned(attack), b.kitShots);
    if (!Q_stricmp(s.grant.npc_type, "calo_hunter01"))
        gi.Printf("CALOFIX01 ability=%s id=%08x gen=%u epoch=%u cue=%u stage=launch shot=%u\n",
                  attack == kja_calo::Flame ? "wrist_flame" : "wrist_rocket",
                  s.id,s.generation,s.epoch,b.kitTell,
                  attack == kja_calo::Flame ? 1u : b.kitShots);
    return true;
}
