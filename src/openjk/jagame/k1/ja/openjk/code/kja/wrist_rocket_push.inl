// Included by the NPC wrist owner. KOTOR already paid and ran the selected
// Force Push. Only the stock JA missile eligibility and reflect run here.
wrist_rocket_push::Channel wristPushChannel;
wrist_rocket_push::Stamp wristPushSeen{};
uint64_t wristPushOpen=0;

bool wristRocketCaughtFx(unsigned i,const ProjectileKey& key,kja_forcefix03::Point where) {
    auto& lease=wristFlights[i];
    if (!lease.serial || lease.entity>=ENTITYNUM_WORLD || lease.cue!=key.launch ||
        lease.shooter.id!=key.thrower || lease.shooter.generation!=key.thrower_generation ||
        !wristRocketMatches(lease,&g_entities[lease.entity])) return false;
    if (!KJA_VfxWristImpactPublished(&g_entities[lease.entity]) && slots[i].ent && live(slots[i]) &&
        globals.num_entities<ENTITYNUM_MAX_NORMAL) {
        vec3_t point={where.x,where.y,where.z};
        auto* impact=G_TempEntity(point,EV_MISSILE_HIT);
        impact->s.weapon=WP_ROCKET_LAUNCHER;
        impact->s.otherEntityNum=slots[i].ent->s.number;
        impact->s.eventParm=DirToByte(slots[i].calo.kitDir);
    }
    wristRocketRetire(i);
    return true;
}

bool wristRocketReflect(gentity_t* player,gentity_t* missile) {
    const auto& eye=player->client->renderInfo.eyePoint;
    vec3_t center, delta, forward;
    VectorAdd(missile->absmin,missile->absmax,center);
    VectorScale(center,.5f,center);
    VectorSubtract(center,eye,delta);
    if (VectorNormalize(delta)<=0.f) return false;
    AngleVectors(player->client->ps.viewangles,forward,nullptr,nullptr);
    // Match ForceThrow's rank-one projectile cone and distance from the box.
    vec3_t edge{};
    for (int i=0;i<3;++i) {
        if (eye[i]<missile->absmin[i]) edge[i]=missile->absmin[i]-eye[i];
        else if (eye[i]>missile->absmax[i]) edge[i]=eye[i]-missile->absmax[i];
    }
    if (VectorLengthSquared(edge)>=192.f*192.f || DotProduct(delta,forward)<.75f || !gi.inPVS(center,eye) ||
        !::WP_ForceThrowable(missile,nullptr,player,qfalse,1.f,forcePushPullRadius[FORCE_LEVEL_1],forward)) return false;
    trace_t sight{};
    gi.trace(&sight,eye,vec3_origin,vec3_origin,center,player->s.number,MASK_FORCE_PUSH,G2_NOCOLLIDE,0);
    if (sight.startsolid || sight.allsolid || (sight.fraction<1.f && sight.entityNum!=missile->s.number)) return false;
    VectorSubtract(player->currentOrigin,missile->currentOrigin,delta);
    if (DotProduct(missile->s.pos.trDelta,delta)<0.f) return false; // already traveling away
    ::G_ReflectMissile(player,missile,forward);
    return missile->owner==player;
}

void wristRocketPush(gentity_t* player) {
    const uint64_t now=kja::now();
    if (!wristPushChannel.packet) {
        if (now<wristPushOpen) return;
        wristPushOpen=now+kja::frequency()/2;
        if (!wristPushChannel.open(false)) return;
    }
    wrist_rocket_push::Stamp cast{};
    if (!wristPushChannel.read(cast) || (cast.host==wristPushSeen.host && cast.cast==wristPushSeen.cast) ||
        !wrist_rocket_push::valid(cast,k2.host_epoch,k2.area_id,k2.player_id,now,kja::frequency(),650)) return;
    wristPushSeen=cast;
    const bool trace=gi.cvar("kja_trackrocket243","0",CVAR_INIT)->integer!=0;
    if (trace) gi.Printf("TRACKROCKET243 push_receipt row=23 host=%u actor=%08x area=%08x cast=%u\n",
                        cast.host,cast.actor,cast.area,cast.cast);
    unsigned reflected=0;
    uint32_t id=0,generation=0;
    if (!KJA_CompIdentity(player,id,generation) || id!=cast.actor || KJA_NpcHeld(player) || KJA_NpcFrozen(player)) return;
    for (unsigned i=0;i<kja_calo::Slots;++i) {
        auto& lease=wristFlights[i];
        auto& s=slots[i];
        if (!lease.serial || lease.entity>=ENTITYNUM_WORLD || lease.pushCast || level.time>=lease.expires ||
            !wristRocketCurrent(s,lease) || s.calo.kitCatchToken || !KJA_CompOpponents(player,s.ent)) continue;
        auto* m=&g_entities[lease.entity];
        if (!wristRocketMatches(lease,m) || m->owner!=s.ent || m->s.pos.trType!=TR_LINEAR ||
            !wristRocketReflect(player,m)) continue;
        lease.pushCast=cast.cast;
        lease.guide.redirect();
        ++reflected;
        lease.expires=std::min(lease.launchTime+1600,level.time+900);
        gi.Printf("WRISTROCKET233 push cast=%u id=%08x cue=%u projectile=%d token=%u native_reflect=1\n",
            cast.cast,s.id,lease.cue,m->s.number,lease.serial);
    }
    if (trace) gi.Printf("TRACKROCKET243 push_result row=23 cast=%u redirected=%u\n",cast.cast,reflected);
}

void wristRocketPushImpact(Slot& s,const WristRocketFlight& lease,gentity_t* missile,gentity_t* victim,
                           const vec3_t point,const vec3_t normal) {
    auto& b=s.calo;
    auto* player=&g_entities[0];
    if (!lease.pushCast || missile->owner!=player || missile->lastEnemy!=s.ent || b.kitHit.stamp!=b.kitImpactAck) return;
    uint32_t playerId=0,playerGen=0;
    if (!KJA_CompIdentity(player,playerId,playerGen) || playerId!=k2.player_id) return;

    auto target=[&](gentity_t* body,uint32_t& id,uint32_t& generation){
        return body && body->inuse && body->client && body->health>0 &&
            KJA_CompOpponents(player,body) && !calokit01Evading(body) && KJA_CompIdentity(body,id,generation);
    };
    uint32_t victimId=0,victimGeneration=0;
    if (!target(victim,victimId,victimGeneration)) {
        vec3_t blast,chest;
        VectorMA(point,2.f,normal,blast);
        CalcEntitySpot(s.ent,SPOT_CHEST,chest);
        if (DistanceSquared(blast,chest)>kja_calo::RocketRadius*kja_calo::RocketRadius ||
            !target(s.ent,victimId,victimGeneration)) return;
        trace_t line{};
        gi.trace(&line,blast,nullptr,nullptr,chest,player->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
        if (line.startsolid || line.allsolid || (line.fraction<1.f && line.entityNum!=s.ent->s.number)) return;
    }
    auto& hit=b.kitHit;
    if (++hit.stamp==0) ++hit.stamp;
    hit.attack=wrist_rocket_push::redirected;
    hit.count=3;
    hit.targets[0]={victimId,victimGeneration};
    hit.targets[1]={s.id,lease.cue};
    hit.targets[2]={playerId,lease.pushCast};
}
