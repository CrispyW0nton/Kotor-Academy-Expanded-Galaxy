// Uses the existing Calo traced flight, roll evade and FORCEFIX06 settlement.
bool hkRocketAim(gentity_t* e, const vec3_t from, const vec3_t aim) {
    trace_t tr{};
    gi.trace(&tr,from,nullptr,nullptr,aim,e->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
    return !tr.startsolid && !tr.allsolid && (tr.fraction==1.f || tr.entityNum==e->enemy->s.number);
}

bool hkRocketSafe(gentity_t* e, const vec3_t aim) {
    if (DistanceSquared(e->currentOrigin,aim)<kja_calo::RocketRadius*kja_calo::RocketRadius) return false;
    vec3_t mins,maxs;
    for (int axis=0;axis<3;++axis) {
        mins[axis]=aim[axis]-kja_calo::RocketRadius;
        maxs[axis]=aim[axis]+kja_calo::RocketRadius;
    }
    gentity_t* nearby[MAX_GENTITIES];
    const int n=gi.EntitiesInBox(mins,maxs,nearby,MAX_GENTITIES);
    for (int j=0;j<n;++j) {
        auto* actor=nearby[j];
        if (actor && actor->inuse && actor->client && actor->health>0 &&
            !KJA_CompOpponents(e,actor) &&
            DistanceSquared(aim,actor->currentOrigin)<kja_calo::RocketRadius*kja_calo::RocketRadius) return false;
    }
    return true;
}

bool hkai01RocketThink(Slot& s, gentity_t* e, bool offered, bool interrupted) {
    auto& b=s.calo;
    if (b.kitAttack==kja_calo::Flame) return false;
    const int i=slotIndex(e);
    kja_calo::Host host{};
    if (i<0 || !caloRead(i,s,host) || caloDisabled(s,e)) {
        b.kitAttack=kja_calo::None;
        b.kitRocketUntil=0;
        return false;
    }
    b.kitImpactAck=host.kitImpactAck;
    if (b.kitRocketUntil || b.kitHit.stamp!=b.kitImpactAck) return false;
    const int now=level.time;
    const bool aiming=b.kitAttack==kja_calo::Rocket;
    if (!(host.ready & hkreal148::paired)) return false;
    uint32_t target=0,generation=0;
    if (interrupted || !offered || !e->enemy || !KJA_CompIdentity(e->enemy,target,generation) ||
        !KJA_StealthAllows(e,e->enemy) || !KJA_CompOpponents(e,e->enemy) ||
        (aiming && (target!=b.kitTargetId || generation!=b.kitTargetGen ||
                    s.grant.hp<b.hpAtTell || now-b.kitTellAt>kja_hkai01::rocket_timeout_ms))) {
        b.kitAttack=kja_calo::None;
        return false;
    }
    if (!aiming && (now<b.nextSpecial || (host.ready&hk147::rocket_ready)==0)) return false;
    vec3_t from,aim;
    if (!bhgear::socketOrigin(e,e->handRBolt,from)) {
        b.kitAttack=kja_calo::None;
        return false;
    }
    CalcEntitySpot(e->enemy,SPOT_CHEST,aim);
    if (!hkRocketAim(e,from,aim) || !hkRocketSafe(e,aim)) {
        b.kitAttack=kja_calo::None;
        return false;
    }
    if (!aiming) {
        b.kitAttack=kja_calo::Rocket;
        b.kitTellAt=now;
        b.hpAtTell=s.grant.hp;
        b.kitTargetId=target;
        b.kitTargetGen=generation;
        b.kitCatchTarget=e->enemy==&g_entities[0] ? target : 0;
        if (!++b.kitTell) ++b.kitTell;
        b.nextSpecial=now+2500; // bounded retry when inventory, cue or squad lease refuses
        VectorCopy(aim,b.kitAim);
        return true;
    }
    if (host.kitCueAck!=b.kitTell || host.cueAck!=b.kitTell ||
        now-b.kitTellAt<kja_hkai01::rocket_tell_ms) return true;
    vec3_t dir;
    VectorSubtract(aim,from,dir);
    b.kitAttack=kja_calo::None;
    b.nextSpecial=now+kja_hkai01::rocket_rearm_ms;
    if (VectorNormalize(dir)<1.f) return false;
    VectorCopy(from,b.kitRocket);
    VectorCopy(dir,b.kitDir);
    b.kitRocketAt=b.kitTrailAt=now;
    b.kitWristPoseUntil=now+hkreal148::wrist_after_marker_ms;
    b.kitRocketUntil=now+1500;
    b.kitCatchToken=0;
    b.kitCatchEpoch=s.epoch;
    b.kitCatchRolled=false;
    bhgear::emitCue(e,bhgear::Cue::rocketLaunch,bhgear::xyz(from),bhgear::xyz(aim),false,true);
    gi.Printf("HKAI01 rocket_launch actor=%08x epoch=%u cue=%u gen=%u proxy_origin=%.2f,%.2f,%.2f\n",
              s.id,s.epoch,b.kitTell,s.generation,from[0],from[1],from[2]);
    return true;
}
