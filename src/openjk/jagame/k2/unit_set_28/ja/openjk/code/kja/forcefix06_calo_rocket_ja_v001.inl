// Included by the Calo/BHROSTER flyer owner after Slot and caloRead.
using kja_forcefix03::ProjectileKey;
bool wristRocketCaughtFx(unsigned,const ProjectileKey&,kja_forcefix03::Point);

int forcefix06RocketSlot(const ProjectileKey& key) {
    if (key.kind != kja_forcefix03::Ordnance::rocket || !usable ||
        key.encounter != k2.host_epoch) return -1;
    for (int i = 0; i < int(kja_calo::Slots); ++i) {
        const auto& s = slots[i];
        if (s.id == key.thrower && s.generation == key.thrower_generation &&
            s.calo.kitTell == key.launch && s.calo.kitRocketUntil && s.calo.kitCatchEpoch == s.epoch &&
            s.calo.kitCatchTarget == key.catcher) return i;
    }
    return -1;
}

bool forcefix06RocketCurrent(const ProjectileKey& key, const gentity_t* proxy) {
    const int index = forcefix06RocketSlot(key);
    if (index < 0 || !proxy || !proxy->inuse) return false;
    const auto& s = slots[index];
    const auto& b = s.calo;
    kja_calo::Host host{};
    return s.ent && proxy->owner == s.ent && live(s) && !s.held && !s.frozen &&
        (!b.kitCatchToken || b.kitCatchToken == key.launch) &&
        b.kitHit.stamp == b.kitImpactAck &&
        caloRead(index,s,host) && host.kitCueAck==key.launch &&
        (calokit01CaloEnabled(s) || kja_hkai01::tagged(s.grant.reserved[2]) ||
         (kja_bhkitbeta::capabilities(host.ready)&kja_bhkitbeta::rocket)) &&
        (!kja_hkai01::tagged(s.grant.reserved[2]) || host.cueAck==key.launch) &&
        kja_forcefix05::catcher_present(host.pad);
}

bool forcefix06RocketClaim(const ProjectileKey& key, const gentity_t* proxy) {
    if (!forcefix06RocketCurrent(key, proxy)) return false;
    auto& b = slots[forcefix06RocketSlot(key)].calo;
    if (b.kitCatchToken) return false;
    b.kitCatchToken = key.launch;
    return true;
}

void forcefix06RocketTerminal(const ProjectileKey& key, kja_forcefix03::ReturnImpact impact,
                              kja_forcefix03::Point at) {
    // A loss of ownership also retires the old incoming flight. The slot may
    // already have been recycled, so clear only the matching original lease.
    for (int i = 0; i < int(kja_calo::Slots); ++i) {
        auto& s = slots[i];
        auto& b = s.calo;
        if (s.id != key.thrower || s.generation != key.thrower_generation ||
            b.kitCatchToken != key.launch || b.kitCatchTarget != key.catcher ||
            b.kitCatchEpoch != s.epoch) continue;
        const bool current = forcefix06RocketSlot(key) == i;
        b.kitCatchToken = 0;
        b.kitRocketUntil = 0;
        if (!current || b.kitHit.stamp != b.kitImpactAck) return;
        const bool returned = impact && impact.kind == key.kind &&
            impact.token == key.launch && impact.damage_owner == key.catcher &&
            impact.victim == key.thrower;
        auto& hit = b.kitHit;
        if (++hit.stamp == 0) ++hit.stamp;
        hit.attack = returned ? kja_forcefix06::rocketReturned : kja_forcefix06::rocketRetired;
        hit.count = 2;
        hit.targets[0] = {key.thrower, key.thrower_generation};
        hit.targets[1] = {key.catcher, key.launch}; // return packet carries cue serial here
        if (returned && !wristRocketCaughtFx(unsigned(i),key,at)) {
            const vec3_t where = {at.x, at.y, at.z};
            G_PlayEffect("kja/calokit01/rocket_impact", where, b.kitDir);
        }
        gi.Printf("FORCEFIX06 rocket terminal cue=%u shooter=%08x catcher=%08x hit=%d\n",
                  key.launch, key.thrower, key.catcher, int(returned));
        return;
    }
}

bool forcefix06TryRocketCatch(Slot& s,gentity_t* shooter,gentity_t* incoming=nullptr) {
    auto& b = s.calo;
    auto* catcher = &g_entities[0];
    const int lifetime = b.kitRocketUntil - level.time;
    if (b.kitCatchRolled || !b.kitCatchTarget || lifetime <= kja_forcefix02::catch_hold_ms ||
        !catcher->inuse || !catcher->client || catcher->health <= 0 ||
        !KJA_CompOpponents(catcher, shooter) ||
        DistanceSquared(b.kitRocket, catcher->currentOrigin) > 152.f * 152.f ||
        (!incoming && globals.num_entities >= ENTITYNUM_MAX_NORMAL)) return false;
    uint32_t player = 0, generation = 0;
    if (!KJA_CompIdentity(catcher, player, generation) || player != b.kitCatchTarget) return false;
    const ProjectileKey key{b.kitTell, k2.host_epoch, s.id, s.generation,
                            player, k2.host_epoch, kja_forcefix03::Ordnance::rocket};
    const int index = forcefix06RocketSlot(key);
    kja_calo::Host host{};
    if (index < 0 || !caloRead(index, s, host) || host.kitCueAck != key.launch ||
        !kja_forcefix05::catcher_present(host.pad)) return false;

    // The NPC wrist uses the real in-flight missile. The older HK route still owns its trace.
    auto* proxy=incoming;
    if (!proxy) {
        proxy=G_Spawn();
        proxy->classname = G_NewString("kja_forcefix06_rocket");
        proxy->owner = shooter;
        proxy->s.eType = ET_MISSILE;
        proxy->s.weapon = WP_ROCKET_LAUNCHER;
        proxy->nextthink = b.kitRocketUntil;
        G_SetOrigin(proxy, b.kitRocket);
        proxy->s.pos.trType = TR_LINEAR;
        proxy->s.pos.trTime = level.time;
        VectorScale(b.kitDir, kja_calo::RocketSpeed, proxy->s.pos.trDelta);
    }
    kja_forcefix03::CatchReceiver receiver(key);
    const kja_forcefix03::CatchOffer facts{true, true, true, true, 0,
        kja_forcefix05::wisdom(host.pad), kja_forcefix05::jedi_levels(host.pad), lifetime};
    const kja_forcefix03::SpSettlement ops{
        forcefix06RocketCurrent, forcefix06RocketClaim, forcefix06RocketTerminal};
    int roll = 0;
    const bool claimed = KJA_ForceCatchOffer(proxy, catcher, shooter, key, facts, receiver,
                                            KJA_ForceCatchSharedCooldown(), ops, &roll);
    if (!claimed && !incoming) G_FreeEntity(proxy);
    if (receiver.rolled()) {
        b.kitCatchRolled = true;
        gi.Printf("FORCEFIX06 rocket roll cue=%u shooter=%08x catcher=%08x d20=%d claimed=%d\n",
                  key.launch, key.thrower, key.catcher, roll, int(claimed));
    }
    return claimed;
}
