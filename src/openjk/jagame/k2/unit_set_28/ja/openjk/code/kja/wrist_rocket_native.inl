// Included in the owned NPC game unit after the ordinary wrist and Force Catch helpers.
// trackrocket243_peer_v001.h is included at global scope by the game unit.
struct WristRocketFlight {
    kja_calo::Key shooter{};
    uint32_t cue=0, serial=0;
    int entity=ENTITYNUM_NONE, expires=0, launchTime=0;
    uint32_t pushCast=0;
    bool reserved=false;
    bool left=false;
    vec3_t muzzle{};
    trackrocket243::Guidance guide{};
    bool feature=false, companion=false;
};
WristRocketFlight wristFlights[kja_calo::Slots]{};
uint32_t wristRocketSerial=0;
char wristRocketClass[]="kja_wrist_rocket";

unsigned wristRocketOrdinal(const Slot& s) {
    return unsigned(&s-slots);
}

bool wristRocketTagged(const gentity_t* missile) {
    return missile && missile->inuse && missile->s.eType==ET_MISSILE &&
        missile->s.weapon==WP_ROCKET_LAUNCHER && missile->classname &&
        !Q_stricmp(missile->classname,wristRocketClass);
}

bool wristRocketMatches(const WristRocketFlight& lease,const gentity_t* missile) {
    return wristRocketTagged(missile) && lease.serial && lease.entity==missile->s.number &&
        uint32_t(missile->count)==lease.serial;
}

int wristRocketOwner(const gentity_t* missile) {
    for (unsigned i=0;i<kja_calo::Slots;++i)
        if (wristRocketMatches(wristFlights[i],missile)) return int(i);
    return -1;
}

bool wristRocketCurrent(const Slot& s,const WristRocketFlight& lease) {
    return usable && s.ent && live(s) && s.state==KJA_NPC_JA_ACTIVE &&
        lease.cue && s.calo.kitTell==lease.cue && lease.shooter.same(caloKey(s));
}

void wristRocketRetire(unsigned i) {
    auto& lease=wristFlights[i];
    auto& s=slots[i];
    if (lease.shooter.same(caloKey(s)) && s.calo.kitTell==lease.cue && !s.calo.kitCatchToken)
        s.calo.kitRocketUntil=0;
    lease={};
}

void wristRocketLink(Slot& s,gentity_t* m,WristRocketFlight& lease) {
    m->s.eType=ET_MISSILE;
    m->svFlags&=~SVF_NOCLIENT;
    m->nextthink=level.time+900;
    m->s.pos.trTime=level.time;
    m->classname=wristRocketClass;
    m->count=int(lease.serial);
    m->s.weapon=WP_ROCKET_LAUNCHER;
    m->mass=10;
    VectorSet(m->maxs,ROCKET_SIZE,ROCKET_SIZE,ROCKET_SIZE);
    VectorScale(m->maxs,-1,m->mins);
    m->damage=0;
    m->dflags=DAMAGE_DEATH_KNOCKBACK;
    m->methodOfDeath=m->splashMethodOfDeath=MOD_ROCKET;
    m->clipmask=MASK_SHOT|CONTENTS_LIGHTSABER;
    m->splashDamage=0;
    m->splashRadius=kja_calo::RocketRadius;
    m->bounceCount=0;
    gi.linkentity(m);
    lease.expires=level.time+900;
    lease.launchTime=level.time;
    lease.reserved=false;
    lease.feature=!lease.companion && trackrocket243::enabled();
    // Allow the existing hand hold and the full return at ordinary combat range.
    if (lease.feature || lease.companion) m->nextthink=lease.expires=level.time+2000;
    else if (bendakType(s.grant.npc_type) && m->owner && m->owner->enemy) {
        const float distance=Distance(lease.muzzle,m->owner->enemy->currentOrigin);
        const int travel=int(std::ceil(distance*1000.f/ROCKET_VELOCITY))+50;
        m->nextthink=lease.expires=level.time+std::clamp(travel,900,2000);
    }
    const auto mode=trackrocket243::enemyMode(lease.feature,s.calo.bobaMotor && s.calo.action==kja_calo::Hover,
        gi.cvar("kja_trackrocket243_weight","75",CVAR_ARCHIVE)->integer,[] {return Q_irand(0,99);});
    if (mode==trackrocket243::Mode::Tracking && m->owner) {
        auto* enemy=m->owner->enemy;
        const auto id=trackrocket243::identity(enemy);
        if (id.id==s.calo.kitTargetId && id.generation==s.calo.kitTargetGen)
            trackrocket243::lock(lease.guide,m->owner,enemy);
    }
    if (lease.feature)
        gi.Printf("TRACKROCKET243 launch npc=%08x cue=%u serial=%u entity=%d mode=%u track=%08x\n",
            s.id,lease.cue,lease.serial,m->s.number,unsigned(mode),lease.guide.target.id);
    s.calo.kitRocketUntil=lease.expires;
    const auto& key=lease.shooter;
    KJA_VfxWristFire(m,{k2.player_id,k2.area_id,key.id,key.generation,key.epoch,lease.cue,lease.left},lease.muzzle);
    gi.Printf("WRISTROCKET233 launch id=%08x gen=%u epoch=%u cue=%u projectile=%d token=%u\n",
        s.id,s.generation,s.epoch,lease.cue,m->s.number,lease.serial);
}

bool wristRocketLaunch(Slot& s,gentity_t* shooter,const vec3_t muzzle,const vec3_t aim,bool reserve=false,bool left=false,gentity_t* companionTarget=nullptr) {
    const auto i=wristRocketOrdinal(s);
    if (i>=kja_calo::Slots || globals.num_entities>=ENTITYNUM_MAX_NORMAL) return false;
    auto& lease=wristFlights[i];
    if (lease.entity<ENTITYNUM_WORLD && (lease.reserved || wristRocketMatches(lease,&g_entities[lease.entity]))) return false;
    vec3_t start,dir;
    VectorCopy(muzzle,start);
    VectorCopy(aim,dir);
    ::WP_TraceSetStart(shooter,start,vec3_origin,vec3_origin);
    if (DistanceSquared(start,muzzle)>.01f) return false;
    // This qualified wrapper is the ordinary SP CreateMissile implementation without
    // a generic CB gun-shot receipt. The paid wrist action owns the KOTOR verdict.
    trackrocket243::Guidance tracking{};
    if (companionTarget) {
        trackrocket243::lock(tracking,shooter,companionTarget,true);
        if (!tracking.target || tracking.target.id!=s.calo.kitTargetId ||
            tracking.target.generation!=s.calo.kitTargetGen) return false;
    }
    auto* m=::KJA_CreateTankMissile(start,dir,ROCKET_VELOCITY,900,shooter,qfalse);
    if (!m) return false;
    if (++wristRocketSerial==0) ++wristRocketSerial;
    lease={caloKey(s),s.calo.kitTell,wristRocketSerial,m->s.number,level.time+900,level.time,0};
    lease.companion=companionTarget!=nullptr;
    if (lease.companion) {
        lease.guide=tracking;
        gi.Printf("COMPBH51 tracking_lock id=%08x gen=%u epoch=%u cue=%u target=%08x target_gen=%u projectile=%d\n",
            s.id,s.generation,s.epoch,lease.cue,tracking.target.id,tracking.target.generation,m->s.number);
    }
    lease.left=reserve || left; // Prepared mounted launches use the left-arm provider.
    VectorCopy(muzzle,lease.muzzle);
    if (reserve) {
        // Stock construction links synchronously. Unlink before this server
        // tick can publish the entity or dispatch it as a missile.
        gi.unlinkentity(m);
        m->count=int(lease.serial);
        m->s.eType=ET_GENERAL;
        m->svFlags|=SVF_NOCLIENT;
        m->contents=0;
        lease.reserved=true;
        lease.expires=m->nextthink=level.time+kja_bhkitbeta::mountedRocketReserveMs;
    } else wristRocketLink(s,m,lease);
    return true;
}

bool wristRocketPending(Slot& s) {
    const auto i=wristRocketOrdinal(s);
    if (i>=kja_calo::Slots) return false;
    auto& lease=wristFlights[i];
    if (!lease.reserved) return false;
    if (lease.entity<0 || lease.entity>=ENTITYNUM_WORLD) {lease={};return false;}
    const auto& missile=g_entities[lease.entity];
    const bool original=missile.inuse && missile.s.eType==ET_GENERAL &&
        missile.owner==s.ent && uint32_t(missile.count)==lease.serial;
    if (!original || level.time>=lease.expires || !wristRocketCurrent(s,lease)) {
        if (original) G_FreeEntity(&g_entities[lease.entity]);
        if (lease.shooter.same(caloKey(s)) && s.calo.kitTell==lease.cue)
            s.calo.kitAttack=kja_calo::None;
        lease={};
        return false;
    }
    return true;
}

bool wristRocketCompletePending(Slot& s,gentity_t* shooter,const kja_calo::Host& host) {
    if (KJA_JetstateAttackLocked(shooter) || !wristRocketPending(s)) return false;
    auto& lease=wristFlights[wristRocketOrdinal(s)];
    auto& b=s.calo;
    if (host.kitCueAck!=lease.cue || host.kitImpactAck!=b.kitHit.stamp ||
        b.kitHit.attack!=kja_bhkitbeta::mountedRocketPrepared) return true;
    auto* missile=&g_entities[lease.entity];
    VectorCopy(missile->currentOrigin,b.kitRocket);
    VectorCopy(missile->s.pos.trDelta,b.kitDir);
    VectorNormalize(b.kitDir);
    b.kitCatchToken=0;
    b.kitCatchEpoch=s.epoch;
    b.kitCatchRolled=false;
    b.kitImpactAck=host.kitImpactAck;
    b.kitAttack=kja_calo::None;
    wristRocketLink(s,missile,lease);
    if (!KJA_VfxWristLive(missile))
        bhgear::emitCue(shooter,bhgear::Cue::rocketLaunch,bhgear::xyz(b.kitRocket),bhgear::xyz(b.kitAim),true,true,true);
    ++b.kitShots;
    return true;
}

void wristRocketObserve(Slot& s,gentity_t* shooter) {
    const auto i=wristRocketOrdinal(s);
    if (i>=kja_calo::Slots) return;
    auto& lease=wristFlights[i];
    if (lease.reserved) { wristRocketPending(s); return; }
    if (!lease.serial || lease.entity>=ENTITYNUM_WORLD) return;
    auto* missile=&g_entities[lease.entity];
    if (!wristRocketMatches(lease,missile)) {wristRocketRetire(i);return;}
    if (!wristRocketCurrent(s,lease) || s.calo.kitCatchToken || missile->owner!=shooter) return;
    VectorCopy(missile->currentOrigin,s.calo.kitRocket);
    if (lease.companion) return;
    if (forcefix06TryRocketCatch(s,shooter,missile)) lease.guide.redirect();
}

bool wristRocketCheck(gentity_t* missile) {
    if (!wristRocketTagged(missile)) return false;
    const int i=wristRocketOwner(missile);
    if (i>=0 && wristRocketCurrent(slots[i],wristFlights[i]) && level.time<wristFlights[i].expires) {
        auto& lease=wristFlights[i];
        if (lease.companion) {
            trackrocket243::run(lease.guide,missile,slots[i].ent,true);
            if (lease.guide.target) return false;
            wristRocketRetire(unsigned(i));
            G_FreeEntity(missile);
            return true;
        }
        if (lease.feature) {
            auto* owner=slots[i].ent;
            if (lease.guide.target && owner->enemy!=&g_entities[lease.guide.entity]) lease.guide.clear();
            trackrocket243::run(lease.guide,missile,owner);
        }
        return false;
    }
    if (i>=0) wristRocketRetire(unsigned(i));
    G_FreeEntity(missile);
    return true;
}

#include "wrist_rocket_push.inl"

bool wristRocketImpact(gentity_t* missile,gentity_t* victim,const vec3_t at,const vec3_t normal) {
    if (!wristRocketTagged(missile)) return false;
    const int index=wristRocketOwner(missile);
    if (index<0) return true;
    auto& s=slots[index];
    const auto lease=wristFlights[index];
    const bool current=wristRocketCurrent(s,lease);
    if (lease.companion) {
        kja_calo::Host host{};
        const bool admitted=current && jetEligible(s) && !caloDisabled(s,s.ent) &&
            caloRead(index,s,host) && (host.ready&kja_calo::compbh50Permit);
        if (admitted && missile->owner==s.ent && !s.calo.kitCatchToken)
            compbh50Contact(s,kja_calo::Rocket,victim);
        s.calo.kitCatchToken=0;
        wristRocketRetire(unsigned(index));
        return true;
    }
    if (lease.feature) {
        if (current) {
            trackrocket243::Blast blast{lease.shooter.host,k2.area_id,lease.shooter.epoch,lease.cue,lease.serial};
            blast.shooter={lease.shooter.id,lease.shooter.generation};
            if (s.calo.kitCatchToken==lease.cue) blast.deflection=trackrocket243::Deflection::Catch;
            else if (missile->owner!=s.ent) {
                blast.deflection=trackrocket243::Deflection::Push;
                blast.cast=lease.pushCast;
            }
            const auto radius=trackrocket243::mineRadius(metres,trackrocket243::k1Peer);
            trackrocket243::publishBlast(unsigned(index)+1,blast,missile,victim,at,normal,radius);
        }
        s.calo.kitCatchToken=0;
        wristRocketRetire(unsigned(index));
        return true;
    }
    const bool normalShot=current && missile->owner==s.ent && !s.calo.kitCatchToken;
    wristRocketRetire(unsigned(index));
    if (normalShot) {
        vec3_t splash, dir;
        VectorMA(at,2.f,normal,splash);
        VectorCopy(missile->s.pos.trDelta,dir);
        VectorNormalize(dir);
        const auto before=s.calo.kitHit.stamp;
        calokit01Impact(s,s.ent,splash,dir,kja_calo::RocketRadius,kja_calo::Rocket,
                       victim?victim->s.number:ENTITYNUM_NONE);
        if (s.calo.kitHit.stamp!=before) {
            static_assert(kja_calo::HitTargets>=5,"physical terminal witness");
            s.calo.kitHit.targets[4]={lease.cue,lease.serial};
        }
    } else if (current && lease.pushCast) wristRocketPushImpact(s,lease,missile,victim,at,normal);
    gi.Printf("WRISTROCKET233 terminal id=%08x gen=%u epoch=%u cue=%u projectile=%d target=%d incoming=%d\n",
        lease.shooter.id,lease.shooter.generation,lease.shooter.epoch,lease.cue,missile->s.number,
        victim?victim->s.number:ENTITYNUM_NONE,int(normalShot));
    return true; // damage ownership is exclusive, even after stock ForceThrow raises rocket damage
}
