// Included by the SP owned-NPC translation unit after slotIndex and live.
extern bool in_camera;
extern qboolean PM_LockedAnim(int);
extern qboolean JET_Flying(gentity_t*);
extern void JET_FlyStop(gentity_t*);

namespace {
using JetHit = jetstate241::Hit;
struct JetAttackHooks { jetstate241::Retire retire=nullptr; jetstate241::OfferAttack offer=nullptr; };
JetAttackHooks jetAttackHooks[static_cast<unsigned>(jetstate241::AttackOwner::count)]{};
bool jetForceFall(gentity_t* target,gentity_t* source,JetHit cause);
bool jetCut(gentity_t* target,gentity_t* source,unsigned cause,KJA_JetControl owner,uint64_t token);
kja_jetfall::HitChannel jetHits;
bool jetJka = false;

bool jetWorld() {
    return jetJka && usable && !k2OwnsPlayer && !in_camera && KJA_CombatHostEpoch() == k2.host_epoch;
}

bool jetEligible(const Slot& s) {
    if (!s.ent || !s.ent->client) return false;
    const auto& ps = s.ent->client->ps;
    return jetWorld() && !s.frozen && !s.held && s.grant.hp > 0 &&
        ps.pm_type == PM_NORMAL && !KJA_NpcHeld(s.ent) &&
        !(ps.eFlags & (EF_HELD_BY_RANCOR | EF_HELD_BY_WAMPA | EF_HELD_BY_SAND_CREATURE));
}

bool jetFloor(int number) {
    return number == ENTITYNUM_WORLD ||
        (number > 0 && number < ENTITYNUM_WORLD && g_entities[number].inuse && g_entities[number].bmodel);
}

int jetReflyDelay() {
    const auto* value = gi.cvar("kja_jet_refly_ms", "4200", 0);
    return value ? std::clamp(value->integer, 1000, 12000) : 4200;
}

void jetPoll(uint64_t now, uint64_t frequency) {
    if (!jetWorld() || !jetHits.open(false)) return;
    for (auto& wire : jetHits.data->hits) {
        kja_jetfall::Hit hit{};
        if (!mdjet13s1_wire::read(wire, hit) ||
            !mdjet13s1_wire::fresh(hit.qpc, now, frequency) ||
            !hit.contact || hit.contact > hit.qpc || hit.host != k2.host_epoch) continue;
        const auto cause=static_cast<JetHit>(hit.pad);
        if (cause!=JetHit::Saber && !jetstate241::force(cause)) continue;
        for (auto& s : slots) {
            if (s.jetFlight.phase != kja_jetfall::Phase::Powered || !jetstate241::currentHit(s.jetFlight.started,hit.contact,hit.qpc) ||
                s.id != hit.id || s.generation != hit.generation || k2.area_id != hit.area ||
                s.state != KJA_NPC_JA_ACTIVE || !live(s)) continue;
            jetForceFall(s.ent,&g_entities[0],cause);
            break;
        }
    }
}
}

bool KJA_JetpackCanFly(const gentity_t* actor) {
    const int i = slotIndex(actor);
    if (i < 0 || !jetEligible(slots[i])) return false;
    const auto& flight = slots[i].jetFlight;
    return (flight.phase == kja_jetfall::Phase::Idle || flight.phase == kja_jetfall::Phase::Powered) && level.time >= flight.reflyAt;
}

bool KJA_JetpackBegin(gentity_t* actor, void (*stopMotor)(gentity_t*)) {
    if (!stopMotor || !KJA_JetpackCanFly(actor)) return false;
    auto& flight = slots[slotIndex(actor)].jetFlight;
    if (flight.phase == kja_jetfall::Phase::Idle) {
        flight.started = kja::now();
        if (!flight.started) return false;
        flight.phase = kja_jetfall::Phase::Powered;
        flight.stopMotor = stopMotor;
    }
    return flight.stopMotor == stopMotor;
}

void KJA_JetpackEnd(gentity_t* actor) {
    const int i = slotIndex(actor);
    if (i < 0) return;
    auto& flight = slots[i].jetFlight;
    if (flight.phase == kja_jetfall::Phase::Powered) {
        flight.phase=kja_jetfall::Phase::Idle;
        flight.started=0;
        flight.stopMotor=nullptr;
    }
}

void KJA_JetstateRegisterAttackOwner(jetstate241::AttackOwner owner,jetstate241::Retire retire,
                                       jetstate241::OfferAttack offer) {
    const unsigned i=static_cast<unsigned>(owner);
    if (i<static_cast<unsigned>(jetstate241::AttackOwner::count)) jetAttackHooks[i]={retire,offer};
}

bool KJA_JetstateAttackLocked(const gentity_t* actor) {
    const int i=slotIndex(actor);
    if (i<0 || !jetWorld() || !live(slots[i])) return false;
    using Phase=kja_jetfall::Phase;
    const auto phase=slots[i].jetFlight.phase;
    return phase==Phase::Controlled || phase==Phase::Falling ||
        phase==Phase::Landing || phase==Phase::GettingUp;
}

bool KJA_JetstateResolvedForce(gentity_t* target,gentity_t* source,JetHit cause,
                              jetstate241::Resolution result) {
    return jetstate241::force(cause) && jetstate241::confirms(cause,result) &&
        jetForceFall(target,source,cause);
}

bool KJA_JetpackForceFall(gentity_t* target,gentity_t* source,KJA_JetpackHit cause) {
    // The two already-paid grapple call sites keep their existing entry point.
    return cause==KJA_JetpackHit::Grapple && jetForceFall(target,source,JetHit::Grapple);
}

bool KJA_JetstateBeginControl(gentity_t* target,gentity_t* source,KJA_JetControl owner,uint64_t token) {
    if (!token) return false;
    const unsigned cause=owner==KJA_JetControl::Pull?unsigned(JetHit::Pull):
        owner==KJA_JetControl::Push?unsigned(JetHit::Push):6u+unsigned(owner);
    return jetCut(target,source,cause,owner,token);
}

void KJA_JetstateKeepControl(gentity_t* target,KJA_JetControl owner,uint64_t token) {
    const int i=slotIndex(target);
    if (i<0 || !token) return;
    auto& flight=slots[i].jetFlight;
    if (flight.phase==kja_jetfall::Phase::Controlled && flight.controller==owner && flight.control==token)
        flight.controlAt=level.time;
}

void KJA_JetstateEndControl(gentity_t* target,KJA_JetControl owner,uint64_t token,bool ownerLanded) {
    const int i=slotIndex(target);
    if (i<0 || !token) return;
    auto& s=slots[i];
    auto& flight=s.jetFlight;
    using Phase=kja_jetfall::Phase;
    if (flight.phase!=Phase::Controlled || flight.controller!=owner || flight.control!=token) return;
    flight.control=0;
    // The external owner already completed its floor and pose sequence.
    // Leave that pose in place. Cancelled/unfinished control uses ordinary gravity.
    if (ownerLanded && jetFloor(target->client->ps.groundEntityNum)) {
        flight.phase=Phase::Idle;
        flight.reflyAt=level.time+jetReflyDelay();
    } else flight.phase=Phase::Falling;
    gi.Printf("AIRSTEER242 handback host=%u area=%08x target=%08x gen=%u epoch=%u owner=%u token=%llu landed=%d\n",
        k2.host_epoch,k2.area_id,s.id,s.generation,s.epoch,unsigned(owner),
        static_cast<unsigned long long>(token),int(flight.phase==Phase::Idle));
}

namespace {
bool jetForceFall(gentity_t* target,gentity_t* source,JetHit cause) {
    return jetCut(target,source,unsigned(cause),KJA_JetControl::Grip,0);
}

bool jetCut(gentity_t* target,gentity_t* source,unsigned cause,KJA_JetControl owner,uint64_t token) {
    if (!target || !source || source==target || !source->inuse || !source->client ||
        source->health<=0 || (source!=&g_entities[0] && !KJA_CompOpponents(source,target))) return false;
    const int i=slotIndex(target);
    if (i<0) return false;
    auto& s=slots[i];
    auto& flight=s.jetFlight;
    auto& ps=target->client->ps;
    using Phase=kja_jetfall::Phase;
    if (token && flight.phase==Phase::Controlled)
        return flight.controller==owner && flight.control==token;
    if (flight.phase!=Phase::Powered || !s.calo.bobaMotor || !jetWorld() || s.frozen ||
        s.grant.hp<=0 || !live(s) || s.state!=KJA_NPC_JA_ACTIVE ||
        kja_companion::ally(s.grant) || ps.pm_type==PM_DEAD ||
        (ps.eFlags&(EF_HELD_BY_RANCOR | EF_HELD_BY_WAMPA | EF_HELD_BY_SAND_CREATURE)) || !g_gravity ||
        !std::isfinite(g_gravity->value) || g_gravity->value<=0) return false;
    if (source!=&g_entities[0]) {
        const int owner=slotIndex(source);
        if (owner<0 || !jetEligible(slots[owner]) || !live(slots[owner])) return false;
    }

    const jetstate241::Cancel key{k2.host_epoch,k2.area_id,s.id,s.generation,s.epoch,s.calo.cue,s.calo.kitTell};
    // Fence release first. Each attack owner retires its own reservation
    // once; it keeps any already released projectile and its settlement.
    flight.phase=token?Phase::Controlled:Phase::Falling;
    flight.controller=owner;
    flight.control=token;
    flight.controlAt=level.time;
    flight.stunOfferUntil=0;
    const auto stop=flight.stopMotor;
    flight.stopMotor=nullptr;
    s.calo.fireArmed=false;
    s.calo.pulseLeft=0;
    s.calo.pull={};
    for (unsigned owner=0;owner<static_cast<unsigned>(jetstate241::AttackOwner::count);++owner) {
        const auto retire=jetAttackHooks[owner].retire;
        if (!retire) continue;
        const auto outcome=retire(target,key);
        gi.Printf("JETSTATE241 settle host=%u actor=%08x gen=%u epoch=%u cue=%u wrist_cue=%u owner=%u result=%u\n",
            key.host,key.actor,key.generation,key.epoch,key.flightCue,key.wristCue,owner,unsigned(outcome));
    }
    vec3_t before;
    VectorCopy(ps.velocity,before);
    if (stop) stop(target);
    if (JET_Flying(target)) JET_FlyStop(target);
    s.calo.action=kja_calo::None;
    s.calo.started=s.calo.thrust=false;
    ps.gravity=g_gravity->value;
    target->svFlags&=~SVF_CUSTOM_GRAVITY;
    if (token) {
        // Preserve the trajectory already computed by the accepted control owner.
        VectorCopy(before,ps.velocity);
        gi.Printf("AIRSTEER242 transfer host=%u area=%08x target=%08x gen=%u epoch=%u owner=%u token=%llu\n",
            key.host,key.area,key.actor,key.generation,key.epoch,unsigned(owner),
            static_cast<unsigned long long>(token));
    } else {
        ps.velocity[0]=ps.velocity[1]=0.f;
        ps.velocity[2]=std::min(ps.velocity[2],0.f);
        VectorClear(ps.moveDir);
        gi.Printf("JETSTATE241 fall host=%u actor=%08x gen=%u epoch=%u cue=%u cause=%u gravity=%d\n",
            key.host,key.actor,key.generation,key.epoch,key.flightCue,cause,int(ps.gravity));
    }
    return true;
}

bool jetWalkable(pmove_t* move) {
    auto* actor=move->gent;
    const auto& ps=*move->ps;
    if (!jetFloor(ps.groundEntityNum) || !std::isfinite(metres) || metres<=0.f) return false;
    vec3_t above,below;
    VectorCopy(ps.origin,above);
    VectorCopy(ps.origin,below);
    above[2]+=.08f*metres;
    below[2]-=.12f*metres;
    trace_t trace{};
    gi.trace(&trace,above,actor->mins,actor->maxs,below,actor->s.number,
             actor->clipmask|CONTENTS_BODY|CONTENTS_BOTCLIP|CONTENTS_LAVA|CONTENTS_SLIME,G2_NOCOLLIDE,0);
    return !trace.startsolid && !trace.allsolid && trace.fraction>=0.f && trace.fraction<1.f &&
        trace.entityNum==ps.groundEntityNum && trace.plane.normal[2]>=.70f &&
        !(trace.contents&(CONTENTS_BOTCLIP|CONTENTS_LAVA|CONTENTS_SLIME));
}
}

bool KJA_JetpackBeforeMove(pmove_t* move) {
    const int i = slotIndex(move->gent);
    if (i<0 || !KJA_JetstateAttackLocked(move->gent)) return false;
    move->cmd.buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK);
    move->cmd.forwardmove = move->cmd.rightmove = move->cmd.upmove = 0;
    VectorClear(move->ps->moveDir);
    if (slots[i].jetFlight.phase==kja_jetfall::Phase::Controlled) return true;
    move->ps->velocity[0] = move->ps->velocity[1] = 0;
    if (slots[i].jetFlight.phase==kja_jetfall::Phase::Falling && move->ps->velocity[2]>0) move->ps->velocity[2]=0;
    return true;
}

void KJA_JetpackAfterMove(pmove_t* move) {
    const int i=slotIndex(move->gent);
    if (i<0 || !KJA_JetstateAttackLocked(move->gent)) return;
    auto& s=slots[i];
    auto& flight=s.jetFlight;
    auto& ps=*move->ps;
    using Phase=kja_jetfall::Phase;
    if (flight.phase==Phase::Controlled) {
        if (level.time-flight.controlAt<=750) return;
        KJA_JetstateEndControl(move->gent,flight.controller,flight.control,false);
    }
    if (!jetWalkable(move)) {
        flight.phase=Phase::Falling;
        return;
    }
    constexpr int flags=SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD;
    if (flight.phase==Phase::Falling) {
        flight.phase=Phase::Landing;
        PM_SetAnim(move,SETANIM_BOTH,BOTH_KNOCKDOWN1,flags);
        gi.Printf("JETSTATE241 knockdown actor=%08x gen=%u epoch=%u cue=%u floor=%d\n",
                  s.id,s.generation,s.epoch,s.calo.cue,ps.groundEntityNum);
    } else if (flight.phase==Phase::Landing && ps.legsAnimTimer<=0 && ps.torsoAnimTimer<=0) {
        flight.phase=Phase::GettingUp;
        PM_SetAnim(move,SETANIM_BOTH,BOTH_GETUP1,flags);
    } else if (flight.phase==Phase::GettingUp && ps.legsAnimTimer<=0 && ps.torsoAnimTimer<=0) {
        flight.phase=Phase::Idle;
        flight.reflyAt=level.time+jetReflyDelay();
        gi.Printf("JETSTATE241 recovered actor=%08x gen=%u epoch=%u cue=%u refly_at=%d\n",
                  s.id,s.generation,s.epoch,s.calo.cue,flight.reflyAt);
    }
}
