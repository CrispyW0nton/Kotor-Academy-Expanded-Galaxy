// Included by HKTACTIC181's HK-only command owner, inside hk147game.
using HkMove = hkfists181::Move;
using HkForm = hkfists181::Form;

bool hkFistsScope(const Slot& s, gentity_t* e) {
    return hkfists181::Scope{true, jetJka, kja_hkai01::tagged(s.grant.reserved[2]),
        e && e->s.number >= MAX_CLIENTS && e->NPC, kja_companion::ally(s.grant),
        !e || G_ControlledByPlayer(e)}.permits();
}

bool hkFistsAir(gentity_t* e) {
    const auto& ps = e->client->ps;
    if (grounded(e) || (PM_FlippingAnim(ps.legsAnim) && ps.legsAnimTimer > 0)) return false;
    const float floor = G_GroundDistance(e);
    return floor > 64.f && floor < 4096.f && floor > -ps.velocity[2] - 64.f;
}

bool hkFistsPair(gentity_t* e, gentity_t* t, const hkfists181::Pose& p, float units, float distance) {
    if (t->s.number < MAX_CLIENTS || !t->NPC || G_ControlledByPlayer(t) || !grounded(t) ||
        KJA_NpcHeld(t) || KJA_NpcFrozen(t) || PM_InKnockDown(&t->client->ps) ||
        PM_LockedAnim(t->client->ps.legsAnim) || PM_LockedAnim(t->client->ps.torsoAnim) ||
        t->client->ps.pm_type != PM_NORMAL || std::fabs(distance - p.pairSpacing) > p.pairTolerance)
        return false;
    const int i = slotIndex(t);
    if (i < 0 || !live(slots[i]) || !(slots[i].grant.flags & KJA_NPC_G_TRANSFORM_ONLY)) return false;
    vec3_t toActor;
    VectorSubtract(e->currentOrigin, t->currentOrigin, toActor);
    const float face = kja_aid02::bearing_deg(toActor[0], toActor[1]);
    if (std::fabs(kja_aid02::wrap180(face - t->client->ps.viewangles[YAW])) > 12.f) return false;
    return VectorLengthSquared(t->client->ps.velocity) < units * units * .01f;
}

bool hkFistsTrace(gentity_t* e, gentity_t* t, HkMove move, float units, bool aimed, vec3_t contact,
                  bool* attempted=nullptr) {
    if (!t || !t->inuse || !t->client || t->health <= 0 || !KJA_CompOpponents(e,t) ||
        !KJA_StealthAllows(e,t) || !std::isfinite(units) || units <= 0.f) return false;
    const auto& c = hkfists181::command(move);
    const auto& p = hkfists181::pose(move);
    const auto& ps = e->client->ps;
    if ((c.form == HkForm::air ? !hkFistsAir(e) : !grounded(e)) || (ps.pm_flags & PMF_DUCKED)) return false;
    const float x = t->currentOrigin[0] - e->currentOrigin[0];
    const float y = t->currentOrigin[1] - e->currentOrigin[1];
    const float distance = std::hypot(x,y) / units;
    const float floor = e->currentOrigin[2] + e->mins[2];
    const float targetFloor = t->currentOrigin[2] + t->mins[2];
    const float height = floor + p.height * units;
    if (!std::isfinite(distance) || distance > p.reach || !std::isfinite(height) ||
        !std::isfinite(targetFloor) || std::fabs(floor-targetFloor) > p.floorDelta * units ||
        height < targetFloor || height > t->currentOrigin[2] + t->maxs[2]) return false;
    if (c.form == HkForm::pair && !hkFistsPair(e,t,p,units,distance)) return false;
    if (c.form == HkForm::multi) {
        const auto autoKick = G_PickAutoMultiKick(e,qfalse,qfalse);
        if ((move == HkMove::spin && autoKick != LS_KICK_S) ||
            (move == HkMove::frontBack && autoKick != LS_KICK_BF) ||
            (move == HkMove::rightLeft && autoKick != LS_KICK_RL)) return false;
    }
    if (aimed) {
        const float bearing = kja_aid02::bearing_deg(x,y);
        const float error = kja_aid02::wrap180(bearing-ps.viewangles[YAW]-c.targetBearing);
        if (!std::isfinite(error) || std::fabs(error) > 12.f) return false;
    }
    const vec3_t from = {e->currentOrigin[0], e->currentOrigin[1], height};
    const vec3_t to = {t->currentOrigin[0], t->currentOrigin[1], height};
    trace_t trace{};
    if (attempted) *attempted=true;
    gi.trace(&trace,from,nullptr,nullptr,to,e->s.number,
        MASK_SOLID|CONTENTS_BODY|CONTENTS_SHOTCLIP,G2_NOCOLLIDE,0);
    if (trace.startsolid || trace.allsolid || trace.entityNum != t->s.number) return false;
    if (contact) VectorCopy(trace.endpos,contact);
    return true;
}

uint32_t hkFistsPreferred(Glue& z, const gentity_t* e) {
    const bool airborne = !grounded(e);
    const auto move = kja_unarmed13r::choose(z.hkFistsCadence,2,level.time,true,false,true,
        z.hkTarget,false,airborne);
    switch (move) {
    case kja_unarmed13r::Punch:
        return hkfists181::bit(HkMove::punch1) | hkfists181::bit(HkMove::punch2);
    case kja_unarmed13r::AirKick:
        return hkfists181::bit(HkMove::airFront) | hkfists181::bit(HkMove::airBack) |
            hkfists181::bit(HkMove::airRight) | hkfists181::bit(HkMove::airLeft);
    case kja_unarmed13r::MultiKick:
        return hkfists181::bit(HkMove::spin) | hkfists181::bit(HkMove::frontBack) |
            hkfists181::bit(HkMove::rightLeft);
    default:
        return 0;
    }
}

bool punchThink(Slot& s,gentity_t* e,Glue& z,const kja_calo::Host& host,
                bool safe,bool offer,float range,float units) {
    auto& b = s.calo;
    auto& style = z.hkFists;
    const auto active = hkfists181::decode(b.kitAttack);
    const bool scoped = hkFistsScope(s,e) && (host.ready & hkfists181::catalogReady) &&
        kja_bhkitbeta::mountedFresh(host.qpc,kja::now(),kja::frequency());
    const int now = level.time;
    if (active != HkMove::none) {
        const auto& p = hkfists181::pose(active);
        const int timeout = int(p.durationMs+p.pairDurationMs+p.missDurationMs+hkfists181::regripMs+700);
        if (!scoped || !safe || host.pullCue == b.kitTell || now-b.kitTellAt > timeout) {
            tacticEvent(s,z,safe ? "strike_end" : "strike_cancel",range,b.kitTell);
            b.kitAttack = kja_calo::None;
            return false;
        }
        if (!z.hkStrikeTried && host.pullAck == b.kitTell && (host.ready & hktactic181::strikeMarker)) {
            z.hkStrikeTried = true;
            vec3_t point;
            uint32_t target=0, generation=0;
            const bool bound = e->enemy && KJA_CompIdentity(e->enemy,target,generation) &&
                hktactic181::sameTarget(b.kitTargetId,b.kitTargetGen,target,generation);
            bool attempted=false;
            const bool contact=bound && hkFistsTrace(e,e->enemy,active,units,true,point,&attempted);
            const auto& move=hkfists181::command(active);
            if (attempted && move.origin==hkfists181::Origin::retail && z.hkTactics.retailContactAttempt())
                tacticEvent(s,z,"retail_contact_attempt",range,b.kitTell);
            const bool sent=contact && KJA_CombatRangedBash(e,b.kitTell,e->enemy,point);
            tacticEvent(s,z,sent ? "strike_trace" : "strike_whiff",range,b.kitTell);
        }
        return true;
    }
    if (!scoped || !safe || !offer || b.kitAttack != kja_calo::None || KJA_RangedAI02KitBusy(e)) {
        style.clear();
        return false;
    }
    if (style.pending == HkMove::none) {
        uint32_t fit = 0;
        for (unsigned n = 1; n < unsigned(HkMove::count); ++n) {
            const auto m = HkMove(n);
            if (!z.hkTactics.struck && hkfists181::command(m).origin!=hkfists181::Origin::retail) continue;
            if ((host.kitImpactAck & hkfists181::bit(m)) && hkFistsTrace(e,e->enemy,m,units,false,nullptr))
                fit |= hkfists181::bit(m);
        }
        style.pending = style.offer({true,true,true,true,false,false},fit,hkFistsPreferred(z,e));
        style.aimStarted = now;
    }
    const auto move = style.pending;
    if (move == HkMove::none) return false;
    if (now-style.aimStarted > 1550 || !(host.kitImpactAck & hkfists181::bit(move)) ||
        !hkFistsTrace(e,e->enemy,move,units,false,nullptr)) {
        style.clear();
        return false;
    }
    if (!hkFistsTrace(e,e->enemy,move,units,true,nullptr)) return true;
    if (!++b.kitTell) ++b.kitTell;
    b.kitTellAt = now;
    b.kitTargetId = z.hkTargetId;
    b.kitTargetGen = z.hkTargetGen;
    b.kitAttack = static_cast<kja_calo::Move>(hkfists181::encode(move));
    z.hkStrikeTried = false;
    style.started(move);
    z.hkTactics.started(hktactic181::Move::strike,now);
    const auto& c = hkfists181::command(move);
    gi.Printf("HKFISTS181 select host=%u area=%08x id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u move=%s origin=%s\n",
        k2.host_epoch,k2.area_id,s.id,s.generation,s.epoch,b.kitTell,z.hkTargetId,z.hkTargetGen,c.name,
        c.origin == hkfists181::Origin::retail ? "retail" : "jka");
    return true;
}
