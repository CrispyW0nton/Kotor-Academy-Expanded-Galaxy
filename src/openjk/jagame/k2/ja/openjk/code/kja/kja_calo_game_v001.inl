// Included by the SP owned-NPC implementation after Slot and the transport helpers.
#include "bhkitbeta_policy_v001.h"
#include "stun294_wire.h"
#include "bobaflight139_policy_v001.h"
#include "../game/wristair163_wire_v001.h"

void Boba_FlyStart(gentity_t*,bool);
void Boba_FlyStop(gentity_t*,bool);
void KJA_BobaSlideMove();
void KJA_NpcFlightLegs50(pmove_t*,float,bool);

bool KJA_BhfxBlockWrist(gentity_t*,gentity_t*,const vec3_t);
gentity_t* KJA_CreateTankMissile(vec3_t,vec3_t,float,int,gentity_t*,qboolean);
void WP_TraceSetStart(const gentity_t*,vec3_t,const vec3_t,const vec3_t);
#include "wrist_rocket_push_wire.h"
qboolean WP_ForceThrowable(gentity_t*,gentity_t*,gentity_t*,qboolean,float,float,vec3_t);
void G_ReflectMissile(gentity_t*,gentity_t*,vec3_t);
extern float forcePushPullRadius[NUM_FORCE_POWER_LEVELS];
namespace {
using kja_calo::Move;
kja_calo::Channel caloChannel;
int caloOpenAt = 0;

bool caloCarrier(const Slot& s) { return caloType(s.grant.npc_type); }

kja_calo::Key caloKey(const Slot& s) {
    return {k2.host_epoch, s.id, s.generation, s.epoch};
}

bool caloRead(int index, const Slot& s, kja_calo::Host& host, const char** blocked=nullptr) {
    if (!caloChannel.data && level.time >= caloOpenAt) {
        caloOpenAt = level.time + 500;
        caloChannel.open(false);
    }
    const char* why=!caloChannel.data?"channel_unavailable":
        !kja_calo::read(caloChannel.data->host[index],host)?"torn_host_read":
        !kja_calo::fresh(host.qpc,kja::now(),kja::frequency())?"stale_host_read":
        !host.key.same(caloKey(s))?"wrong_host_key":!host.ready?"host_not_ready":nullptr;
    if (blocked) *blocked=why;
    return !why;
}

bool calokit01CaloEnabled(const Slot& s);
void calokit01Projectile(Slot&, gentity_t*);

void betaPublish(int, Slot&, kja_calo::Status&);
void jetDecorateStatus(int, Slot&, kja_calo::Status&);
bool fallingWristStatus(Slot&,kja_calo::Status&);

void hunterSample(unsigned,Slot&,uint64_t);

void bhfxWristPulses(int, Slot&);
void bhfxPullTick(int, Slot&);

namespace beam294peer { void tick(unsigned,Slot&); }

void compbh50Publish(Slot&,const kja_calo::Host&,kja_calo::Status&);
void caloPublish(int index, Slot& s, uint64_t qpc) {
    beam294peer::tick(index,s);
    if (s.calo.bobaMotor && (!s.ent || !live(s) || !jetEligible(s))) {
        bobaStopMotor(s);
        s.calo.action=kja_calo::None;
        s.calo.started=s.calo.thrust=false;
    }
    auto av = s.calo.avFlight;
    if (av.serial) {
        kja_calo::Host permit{};
        const bool current = usable && !s.frozen && !s.held && s.ent && s.ent->health > 0 &&
            s.state == KJA_NPC_JA_ACTIVE && s.grant.hp > 0 && live(s) && jetEligible(s) &&
            caloRead(index,s,permit) && bobaflight139::permitted(permit.ready,caloCarrier(s));
        if (!current || ((av.phase == hunterav162::powered || av.phase == hunterav162::coast) &&
            (level.time < s.calo.motionAt || level.time-s.calo.motionAt > 150))) av.phase=hunterav162::canceled;
        // The landing clip may begin a few centimetres above the floor. Wait
        // for the ordinary movement owner to report actual support.
        if (av.phase==hunterav162::landed && !jetFloor(s.ent->client->ps.groundEntityNum))
            av.phase=level.time-s.calo.bobaLandedAt<=400 ? hunterav162::coast : hunterav162::canceled;
        if (av.phase!=s.calo.avFlight.phase && av.phase==hunterav162::canceled) s.calo.avFlight.phase=av.phase;
        static hunterav162::Channel avOut;
        avOut.publish(unsigned(index), {k2.host_epoch,s.id,s.generation,s.epoch}, 0, av);
    }
    hunterSample(unsigned(index),s,qpc);
    bhfxPullTick(index,s);
    bhfxWristPulses(index,s);
    const bool hkai01=kja_hkai01::tagged(s.grant.reserved[2]);
    if (!caloChannel.data) return;
    kja_calo::Status event{};
    event.key = caloKey(s);
    event.qpc = qpc;
    if (fallingWristStatus(s,event)) {
        kja_calo::write(caloChannel.data->ja[index],event);
        return;
    }
    auto& pushed=s.calo.kitHit;
    if ((pushed.attack==wrist_rocket_push::redirected ||
         pushed.attack==kja_bhkitbeta::mountedRocketCancelled) && pushed.stamp!=s.calo.kitImpactAck) {
        kja_calo::Host ack{};
        if (kja_calo::read(caloChannel.data->host[index],ack) && ack.key.same(event.key) &&
            kja_calo::fresh(ack.qpc,qpc,kja::frequency()) && ack.kitImpactAck==pushed.stamp)
            s.calo.kitImpactAck=pushed.stamp;
        else if (usable && s.ent && live(s) && s.state==KJA_NPC_JA_ACTIVE) {
            event.kitHit=pushed;
            event.cue=s.calo.kitTell;
            jetDecorateStatus(index,s,event);
            kja_calo::write(caloChannel.data->ja[index],event);
            return;
        }
    }
    if (usable && !s.frozen && !s.held && s.state == KJA_NPC_JA_ACTIVE && s.grant.hp > 0) {
        kja_calo::Host route{};
        const bool companion=kja_companion::ally(s.grant) && caloRead(index,s,route) &&
            (route.ready&kja_calo::compbh50Permit);
        if (companion || s.calo.compbh50Owned) {
            if (companion) compbh50Publish(s,route,event);
            jetDecorateStatus(index,s,event);
            kja_calo::write(caloChannel.data->ja[index],event);
            return;
        }
        const bool generic=!caloCarrier(s) || (caloRead(index,s,route) && bobaflight139::packed(route.ready));
        if (generic && !hkai01) {
            betaPublish(index, s, event);
            jetDecorateStatus(index,s,event);
            kja_calo::write(caloChannel.data->ja[index], event);
            return;
        }
        event.cue = s.calo.action == kja_calo::None ? 0 : s.calo.cue;
        event.action = s.calo.action;
        event.caloJetThrust = s.calo.thrust && level.time >= s.calo.motionAt
                             && level.time - s.calo.motionAt <= 150;
        auto& b = s.calo;
        if(hkai01){
            kja_calo::Host host{};
            const bool ready=caloRead(index,s,host)&&s.ent&&live(s);
            if(ready) {
                if (!(host.ready&hkfists181::catalogReady)) b.kitImpactAck=host.kitImpactAck;
                event.pad=b.kitImpactAck;
                calokit01Projectile(s,s.ent);
                if (kja_aid02_game::liveGlue(index)) {
                    const auto& hk=kja_aid02_game::glue[index];
                    uint32_t target=0,generation=0;
                    const bool current=s.ent->enemy && level.time-hk.lastThink<=100 && hk.los.visible &&
                        !KJA_NpcHeld(s.ent) && !PM_InKnockDown(&s.ent->client->ps) &&
                        KJA_CompIdentity(s.ent->enemy,target,generation) && hk.hkTargetId==target &&
                        hk.hkTargetGen==generation && KJA_CompOpponents(s.ent,s.ent->enemy) &&
                        KJA_StealthAllows(s.ent,s.ent->enemy);
                    if (current) {
                        event.kitTarget=target;
                        event.kitTargetGen=generation;
                    }
                    if (current && b.kitTargetId==target && b.kitTargetGen==generation &&
                        (b.kitAttack==kja_calo::Rocket || b.kitAttack==kja_calo::Flame || b.kitAttack==kja_calo::Stun || hkfists181::decode(b.kitAttack)!=hkfists181::Move::none)) {
                        event.kitTell=b.kitTell;
                        event.kitAttack=b.kitAttack;
                        if (b.kitAttack==kja_calo::Rocket) {
                            const int age=level.time-b.kitTellAt;
                            if (host.kitCueAck==b.kitTell && age>=kja_hkai01::rocket_tell_ms-hk147::tell_marker_ms)
                                event.action=kja_calo::Rocket;
                            if (event.action==kja_calo::Rocket && age>=kja_hkai01::rocket_tell_ms)
                                event.cue=b.kitTell;
                        } else if (host.pullAck==b.kitTell && hk.hkFlameArmed>=0 &&
                                   level.time-hk.hkFlameArmed>=hkreal148::flame_tell_ms) {
                            if (b.kitAttack==kja_calo::Stun) {
                                vec3_t muzzle{};
                                CalcEntitySpot(s.ent,SPOT_WEAPON,muzzle);
                                trace_t beam{};
                                gi.trace(&beam,muzzle,nullptr,nullptr,hk.los.aim,s.ent->s.number,
                                    MASK_SHOT,G2_NOCOLLIDE,0);
                                if (kja_bhkitbeta::clearCorridor(beam.startsolid || beam.allsolid,
                                    (beam.surfaceFlags&SURF_NOIMPACT)!=0,beam.fraction,beam.entityNum,
                                    s.ent->enemy->s.number))
                                    event.cue=b.kitTell;
                            } else event.cue=b.kitTell;
                        }
                    }
                }
                event.kitHit=b.kitHit;
            }
        }else if (calokit01CaloEnabled(s)) {
            if (s.ent && live(s)) calokit01Projectile(s, s.ent);
            event.kitTarget=b.kitTargetId; event.kitTargetGen=b.kitTargetGen;
            event.kitTell = b.kitAttack == kja_calo::None ? 0 : b.kitTell;
            event.kitAttack = b.kitAttack;
            event.kitHit = b.kitHit;
        } else {
            b.kitAttack = kja_calo::None;
            b.kitRocketUntil = 0;
            // Match the consumed generation, even when a pending hit is abandoned.
            b.kitImpactAck = b.kitHit.stamp;
            b.kitHit.count = 0;
        }
        if (b.pull.stamp) event.pad=b.pull.cue;
        event.busy = b.kitAttack != kja_calo::None || b.action != kja_calo::None || b.pull.stamp || level.time < b.recoverAt;
    }
    jetDecorateStatus(index,s,event);
    kja_calo::write(caloChannel.data->ja[index], event);
}

struct CaloArena { const char* map; float leapM, hoverM, radiusM; };
constexpr CaloArena CaloArenas[] = {
    {"kja_kja_foundry", 1.15f, 1.40f, 5.50f},
    {"kja_k1_tat_m18ab", 0.38f, 0.0f, 5.0f},
    {"kja_k1_tat_m18ac", 0.88f, 0.72f, 7.0f},
    {"kja_k1_kas_m24aa", 0.32f, 0.0f, 5.0f},
    {"kja_k1_korr_m36aa", 0.38f, 0.0f, 6.0f},
    {"kja_k1_manm28aa", 0.0f, 0.0f, 4.0f},
};

const CaloArena* caloArena() {
    for (const auto& arena : CaloArenas)
        if (!Q_stricmp(arena.map, level.mapname)) return &arena;
    return nullptr;
}

bool caloDisabled(const Slot& s, const gentity_t* e) {
    auto& ps = e->client->ps;
    return !usable || s.frozen || s.held || s.grant.hp <= 0 || e->health <= 0 ||
           ps.pm_type != PM_NORMAL || KJA_NpcHeld(e) || PM_InKnockDown(&ps) ||
           (ps.pm_time > 0 && (ps.pm_flags & PMF_TIME_KNOCKBACK)) ||
           (ps.eFlags & (EF_HELD_BY_RANCOR | EF_HELD_BY_WAMPA | EF_HELD_BY_SAND_CREATURE));
}

void caloFinish(Slot& s, int ms) {
    if (s.calo.compbh50Flight) {
        if (s.calo.bobaLandedAt!=level.time)
            gi.Printf("COMPBH51 flight_end id=%08x cue=%u reason=interrupted\n",s.id,s.calo.cue);
        s.calo.compbh50Flight=false;
        s.calo.fireArmed=false;
    }
    bobaStopMotor(s);
    KJA_JetpackEnd(s.ent);
    s.calo.action = kja_calo::None;
    s.calo.thrust = false;
    s.calo.started = false;
    s.calo.hunterFire=-1;
    if(s.calo.hunterEnrolled)s.calo.fireArmed=false;
    s.calo.kitAttack = kja_calo::None;
    s.calo.recoverAt = level.time + ms;
}

bool caloSweep(gentity_t* e, const vec3_t from, const vec3_t to, float extra) {
    vec3_t top;
    VectorCopy(e->maxs, top);
    top[2] += extra;
    trace_t t;
    gi.trace(&t, from, e->mins, top, to, e->s.number, e->clipmask | CONTENTS_BOTCLIP, G2_NOCOLLIDE, 0);
    return !t.startsolid && !t.allsolid && t.fraction == 1.0f;
}

bool caloSupport(gentity_t* e, const vec3_t floor, vec3_t landing) {
    vec3_t above, below;
    VectorCopy(floor, above); above[2] += 0.12f * metres;
    VectorCopy(floor, below); below[2] -= 0.23f * metres;
    trace_t t;
    gi.trace(&t, above, e->mins, e->maxs, below, e->s.number,
             e->clipmask | CONTENTS_BOTCLIP, G2_NOCOLLIDE, 0);
    if (t.startsolid || t.allsolid || t.fraction == 1.0f || t.plane.normal[2] < .70f ||
        t.entityNum != ENTITYNUM_WORLD) return false;
    VectorCopy(t.endpos, landing);
    landing[2] += 0.02f * metres;
    return true;
}

bool bendakDuelPoint(const vec3_t point) {
    return point[0] >= 44.f * metres && point[0] <= 56.f * metres &&
           point[1] >= 28.f * metres && point[1] <= 48.f * metres;
}

bool caloAim(gentity_t* e, const vec3_t direction) {
    auto* enemy = e->enemy;
    if (!enemy || !enemy->inuse || !enemy->client || enemy->health <= 0) return false;
    vec3_t delta, start, end;
    VectorSubtract(enemy->currentOrigin, e->currentOrigin, delta);
    if (VectorNormalize(delta) < 1.0f || DotProduct(delta, direction) < 0.70f) return false;
    CalcEntitySpot(e, SPOT_WEAPON, start);
    VectorCopy(enemy->currentOrigin, end);
    end[2] += enemy->maxs[2] * 0.55f;
    trace_t t;
    gi.trace(&t, start, nullptr, nullptr, end, e->s.number, MASK_SHOT, G2_NOCOLLIDE, 0);
    return !t.startsolid && !t.allsolid && (t.fraction == 1.0f || t.entityNum == enemy->s.number);
}

void caloCutThrust(gentity_t* e) {
    const int i = slotIndex(e);
    if (i < 0) return;
    auto& s = slots[i];
    caloFinish(s, 0);
    s.calo.fireArmed = false;
    s.calo.burstShots = 0;
    caloPublish(i, s, kja::now());
}

bool caloFallLane(gentity_t* e, const vec3_t from, float depthM=1.5f, float* floorM=nullptr) {
    vec3_t below;
    VectorCopy(from, below);
    below[2] -= depthM * metres;
    trace_t trace{};
    gi.trace(&trace, from, e->mins, e->maxs, below, e->s.number,
             (e->clipmask & ~CONTENTS_BODY) | CONTENTS_BOTCLIP, G2_NOCOLLIDE, 0);
    const bool supported=!trace.startsolid && !trace.allsolid && trace.fraction < 1.0f &&
        trace.plane.normal[2] >= 0.70f && jetFloor(trace.entityNum);
    if (supported && floorM) *floorM=(trace.endpos[2]+e->mins[2])/metres;
    return supported;
}

#include "wristair163_peer_v001.inl"

void compbh50Contact(Slot& s,kja_calo::Move attack,gentity_t* victim) {
    auto& b=s.calo;
    if (b.kitHit.stamp!=b.kitImpactAck) return;
    auto& hit=b.kitHit;
    if (++hit.stamp==0) ++hit.stamp;
    hit.attack=attack;
    hit.count=0;
    uint32_t id=0, gen=0;
    if (!victim || !victim->inuse || victim->health<=0 || !s.ent || !KJA_CompOpponents(s.ent,victim) ||
        !KJA_StealthAllows(s.ent,victim) || !KJA_CompIdentity(victim,id,gen) ||
        id!=b.kitTargetId || gen!=b.kitTargetGen) return;
    hit.targets[0]={id,gen};
    hit.count=1;
}

#include "calokit01_calo_game_v003.inl"
#include "hunteraim03_ja_v001.inl"
gentity_t* compbh51Target(const Slot& s,gentity_t* actor,uint32_t& id,uint32_t& gen) {
    if (!actor || !std::isfinite(metres) || metres<=0.f) return nullptr;
    const auto& b=s.calo;
    const bool committed=b.compbh50Flight || b.kitAttack!=kja_calo::None;
    gentity_t* target=actor->enemy;
    gentity_t* ordered=nullptr;
    if (KJA_Mdcomp13s1Pick(actor,ordered)) target=ordered;
    else if (committed && b.compbh51Entity>0 && b.compbh51Entity<ENTITYNUM_WORLD)
        target=&g_entities[b.compbh51Entity];
    else if (!target) target=KJA_CompEnemyFor(actor);
    if (!target || !target->inuse || target->health<=0 || target->s.number==0 ||
        !KJA_CompOpponents(actor,target) || !KJA_StealthAllows(actor,target) ||
        !KJA_CompIdentity(target,id,gen) || !id || !gen) return nullptr;
    return target;
}

void compbh51AimPoint(const gentity_t* target,vec3_t aim) {
    VectorCopy(target->currentOrigin,aim);
    aim[2]+=target->mins[2]+(target->maxs[2]-target->mins[2])*.65f;
}

bool compbh51Line(gentity_t* actor,const gentity_t* target,const vec3_t muzzle,
                  const vec3_t aim,bool rocket) {
    vec3_t mins{}, maxs{};
    if (rocket) {
        VectorSet(maxs,ROCKET_SIZE,ROCKET_SIZE,ROCKET_SIZE);
        VectorScale(maxs,-1,mins);
    }
    trace_t hit{};
    gi.trace(&hit,muzzle,mins,maxs,aim,actor->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
    return !hit.startsolid && !hit.allsolid && !(hit.surfaceFlags&SURF_NOIMPACT) &&
        hit.entityNum==target->s.number;
}

bool compbh51WeaponLine(gentity_t* actor,const gentity_t* target,const vec3_t at) {
    vec3_t muzzle{}, aim{};
    CalcEntitySpot(actor,SPOT_WEAPON,muzzle);
    VectorSubtract(muzzle,actor->currentOrigin,muzzle);
    VectorAdd(muzzle,at,muzzle);
    compbh51AimPoint(target,aim);
    return compbh51Line(actor,target,muzzle,aim,false);
}
#include "bobaflight139_ja_v001.inl"
#include "bhkitbeta_ja_v001.inl"
#include "hkai01_rocket_ja_v001.inl"

bool fallingWristStatus(Slot& s,kja_calo::Status& event) {
    if (!s.ent || !live(s) || s.state!=KJA_NPC_JA_ACTIVE || kja_e07::machine(s.grant) ||
        !KJA_JetstateAttackLocked(s.ent)) return false;
    const auto& b=s.calo;
    const auto& physical=wristFlights[wristRocketOrdinal(s)];
    const auto& hit=b.kitHit;
    const bool terminal=hit.attack==kja_calo::Rocket && hit.stamp!=b.kitImpactAck &&
        hit.targets[4].id==b.kitTell && hit.targets[4].generation;
    const bool released=!physical.reserved && physical.serial && physical.cue==b.kitTell &&
        physical.shooter.same(caloKey(s)) && physical.entity>=0 && physical.entity<ENTITYNUM_WORLD &&
        wristRocketMatches(physical,&g_entities[physical.entity]);
    if (!terminal && !released) return false;
    event.busy=jetstate241::attackLock|kja_bhkitbeta::releasedDuringFall;
    event.cue=b.kitTell;
    event.action=terminal?hit.targets[4].generation:physical.serial;
    if (terminal) event.kitHit=hit;
    return true;
}

#include "stun294_peer.inl"

jetstate241::Retirement jetRetireWrist(gentity_t* actor,const jetstate241::Cancel& key) {
    using jetstate241::Retirement;
    const auto i=slotIndex(actor);
    if (i<0 || key.host!=k2.host_epoch || key.area!=k2.area_id) return Retirement::none;
    auto& s=slots[i];
    auto& b=s.calo;
    if (!live(s) || s.id!=key.actor || s.generation!=key.generation || s.epoch!=key.epoch ||
        b.cue!=key.flightCue || b.kitTell!=key.wristCue) return Retirement::none;
    const auto& stun=beam294peer::slots294[i];
    if (stun.offer.token && stun.offer.id.cue==key.wristCue) {
        const bool submitted=stun.contactSent;
        beam294peer::cancel(i,s);
        return submitted ? Retirement::released : Retirement::unpaidRetired;
    }
    auto& launch=wristFlights[wristRocketOrdinal(s)];
    if (launch.serial && launch.cue==key.wristCue && launch.shooter.same(caloKey(s))) {
        if (!launch.reserved) return Retirement::released;
        if (launch.entity<0 || launch.entity>=ENTITYNUM_WORLD) return Retirement::none;
        auto& native=g_entities[launch.entity];
        if (!native.inuse || native.s.eType!=ET_GENERAL || native.owner!=actor ||
            uint32_t(native.count)!=launch.serial) return Retirement::none;
        const auto reservation=launch.serial;
        kja_calo::Host host{};
        const bool paid=caloRead(i,s,host) && host.kitCueAck==key.wristCue &&
            host.kitImpactAck==b.kitHit.stamp && b.kitHit.attack==kja_bhkitbeta::mountedRocketPrepared;
        G_FreeEntity(&native);
        wristRocketRetire(wristRocketOrdinal(s));
        auto& receipt=b.kitHit;
        if (++receipt.stamp==0) ++receipt.stamp;
        receipt.attack=kja_bhkitbeta::mountedRocketCancelled;
        receipt.count=2;
        receipt.targets[0]={s.id,s.generation};
        receipt.targets[1]={key.wristCue,reservation};
        b.kitAttack=kja_calo::None;
        return paid ? Retirement::paidRetired : Retirement::unpaidRetired;
    }
    if (b.kitAttack==kja_calo::None) return Retirement::none;
    b.kitAttack=kja_calo::None;
    return Retirement::unpaidRetired;
}


bool hkai148Read(int index,const Slot& s,kja_calo::Host& host) {
    return caloRead(index,s,host);
}

unsigned hkai147Ready(int i,const Slot& s) {
    kja_calo::Host host{};
    return caloRead(i,s,host) ? host.ready : 0u;
}

bool hkai147WristPose(int i,const Slot& s) {
    const auto& b=s.calo;
    kja_calo::Host host{};
    return b.kitAttack==kja_calo::Rocket && caloRead(i,s,host) && host.kitCueAck==b.kitTell &&
        level.time-b.kitTellAt>=kja_hkai01::rocket_tell_ms-hk147::tell_marker_ms;
}

} // namespace

#include "jetstate241_tactics_v001.inl"
#include "boba_think_v001.inl"


namespace {
bool compbh50Safe(const Slot& s,gentity_t* e) {
    return e && e->NPC && jetEligible(s) && live(s) && s.state==KJA_NPC_JA_ACTIVE &&
        !caloDisabled(s,e) && !KJA_JetstateAttackLocked(e) && !k2.reserved[1] && !mdcomp13s1_ja::hold(e) &&
        !KJA_RangedAI01GrenadePreparing(e) && !KJA_RangedAI02KitBusy(e);
}

bool compbh51Right(uint32_t attack,uint32_t pad) {
    return attack==kja_calo::Rocket || attack==kja_calo::Bolt ||
        (attack==kja_calo::Flame && (pad&1u)) || (attack==kja_calo::Stun && (pad&2u));
}

bool compbh51Ray(gentity_t* e,const gentity_t* target,bool right,vec3_t& muzzle,vec3_t aim,bool rocket,
                 const float* origin=nullptr) {
    if (!bhgear::socketOrigin(e,right?e->handRBolt:e->handLBolt,muzzle)) return false;
    if (origin) {
        VectorSubtract(muzzle,e->currentOrigin,muzzle);
        VectorAdd(muzzle,origin,muzzle);
    }
    compbh51AimPoint(target,aim);
    return compbh51Line(e,target,muzzle,aim,rocket);
}

void compbh51Face(gentity_t* e,usercmd_t* cmd,const vec3_t from,const vec3_t aim) {
    vec3_t angles{}, delta{};
    VectorSubtract(aim,from,delta);
    if (VectorNormalize(delta)<1.f) return;
    vectoangles(delta,angles);
    e->NPC->desiredYaw=angles[YAW];
    e->NPC->desiredPitch=angles[PITCH];
    cmd->angles[YAW]=ANGLE2SHORT(angles[YAW])-e->client->ps.delta_angles[YAW];
    cmd->angles[PITCH]=ANGLE2SHORT(angles[PITCH])-e->client->ps.delta_angles[PITCH];
}

void compbh50HoldCommand(usercmd_t* cmd) {
    cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
}

void compbh51Decision(const Slot& s,const char* action,const char* reason,
                      uint32_t cue,uint32_t target,uint32_t attack=0) {
    gi.Printf("COMPBH51 decision id=%08x gen=%u epoch=%u cue=%u action=%s reason=%s target=%08x attack=%u\n",
        s.id,s.generation,s.epoch,cue,action,reason,target,attack);
}

bool compbh51GroundSupport(gentity_t* e,const vec3_t from,const vec3_t to) {
    vec3_t probe{};
    for (int n=1; n<=3; ++n) {
        for (int axis=0; axis<3; ++axis)
            probe[axis]=from[axis]+(to[axis]-from[axis])*float(n)/3.f;
        probe[2]+=.12f*metres;
        float floor=0.f;
        if (!bobaFloor(e,probe,floor) || std::fabs(floor-from[2])>.27f*metres) return false;
    }
    vec3_t start{}, end{};
    VectorCopy(from,start);
    VectorCopy(to,end);
    start[2]+=.06f*metres;
    end[2]+=.06f*metres;
    trace_t hull{};
    gi.trace(&hull,start,e->mins,e->maxs,end,e->s.number,
             e->clipmask|CONTENTS_BODY|CONTENTS_BOTCLIP,G2_NOCOLLIDE,0);
    return !hull.startsolid && !hull.allsolid && hull.fraction==1.f;
}

bool compbh51GroundPlan(Slot& s,gentity_t* e,gentity_t* target,bool approach) {
    auto& b=s.calo;
    vec3_t dir{}, side{};
    VectorSubtract(target->currentOrigin,e->currentOrigin,dir);
    dir[2]=0.f;
    if (VectorNormalize(dir)<1.f) return false;
    VectorSet(side,-dir[1],dir[0],0.f);
    const float first=b.compbh51RightAfterMove ? 1.f : -1.f;
    b.compbh51RightAfterMove=!b.compbh51RightAfterMove;
    const float offsets[]={approach ? 0.f : first, approach ? first : -first, approach ? -first : 0.f};
    vec3_t fallback{};
    bool foundFallback=false;
    for (float lateral:offsets) {
        if (!approach && lateral==0.f) continue;
        vec3_t goal{};
        VectorMA(e->currentOrigin,approach?.85f*metres:0.f,dir,goal);
        VectorMA(goal,lateral*(approach?.65f:1.10f)*metres,side,goal);
        if (!compbh51GroundSupport(e,e->currentOrigin,goal)) continue;
        vec3_t muzzle{}, aim{};
        if (!approach && !compbh51Ray(e,target,true,muzzle,aim,true,goal)) {
            if (!foundFallback) VectorCopy(goal,fallback);
            foundFallback=true;
            continue;
        }
        VectorCopy(goal,b.compbh51MoveGoal);
        b.compbh51MoveUntil=level.time+550;
        return true;
    }
    if (!foundFallback) return false;
    VectorCopy(fallback,b.compbh51MoveGoal);
    b.compbh51MoveUntil=level.time+550;
    return true;
}

bool compbh51GroundCommand(Slot& s,gentity_t* e,usercmd_t* cmd) {
    auto& b=s.calo;
    if (!b.compbh51MoveUntil || level.time>=b.compbh51MoveUntil) return false;
    vec3_t dir{}, front{}, right{};
    VectorSubtract(b.compbh51MoveGoal,e->currentOrigin,dir);
    dir[2]=0.f;
    if (VectorNormalize(dir)<.16f*metres ||
        !compbh51GroundSupport(e,e->currentOrigin,b.compbh51MoveGoal)) {
        b.compbh51MoveUntil=0;
        return false;
    }
    const auto& ps=e->client->ps;
    vec3_t yaw={0.f,SHORT2ANGLE(cmd->angles[YAW]+ps.delta_angles[YAW]),0.f};
    AngleVectors(yaw,front,right,nullptr);
    compbh50HoldCommand(cmd);
    cmd->forwardmove=static_cast<signed char>(96.f*DotProduct(dir,front));
    cmd->rightmove=static_cast<signed char>(96.f*DotProduct(dir,right));
    VectorCopy(dir,e->client->ps.moveDir);
    return true;
}

void compbh50Publish(Slot& s,const kja_calo::Host& host,kja_calo::Status& event) {
    using namespace kja_calo;
    auto& b=s.calo;
    if (!compbh50Safe(s,s.ent) || b.compbh50DropContact) return;
    if (b.compbh50Flight && b.action==Hover) {
        if (b.bobaMotor)
            event.pad=bobaflight139::flightWord(b.cue,b.thrust && level.time-b.motionAt<=150);
        event.kitTell=b.cue;
        event.kitAttack=Hover;
        event.action=b.bobaTarget;
        event.caloJetThrust=b.bobaTargetGen;
        event.busy=1;
        event.kitHit.attack=compbh50Route;
        event.kitHit.count=2;
        event.kitHit.targets[0]={compbh50Bits(b.compbh50Landing[0]),compbh50Bits(b.compbh50Landing[1])};
        event.kitHit.targets[1]={compbh50Bits(b.compbh50Landing[2]),0};
        return;
    }
    event.cue=b.kitTell;
    if (b.kitHit.stamp!=host.kitImpactAck) {
        event.kitHit=b.kitHit;
        event.busy=1;
        return;
    }
    if (b.kitRocketUntil) {
        wristRocketObserve(s,s.ent);
        event.busy=1;
        return;
    }
    const auto* rule=compbh50Rule(b.kitAttack);
    if (!rule || !(host.ready&rule->bit) || level.time-b.kitTellAt<rule->tellMs) return;
    uint32_t id=0, gen=0;
    auto* e=s.ent;
    auto* target=compbh51Target(s,e,id,gen);
    vec3_t muzzle{}, aim{};
    if (target && id==b.kitTargetId && gen==b.kitTargetGen &&
        compbh51Ray(e,target,b.compbh50Right,muzzle,aim,rule->attack==Rocket)) {
        event.kitAttack=b.kitAttack;
        event.kitTell=b.kitTell;
        event.action=id;
        event.caloJetThrust=gen;
        event.busy=1;
    }
}

void compbh51HoverFire(Slot& s,gentity_t* e,gentity_t* target,usercmd_t* cmd) {
    auto& b=s.calo;
    const auto weapon=kja_cb::kind(s.grant.right.weapon_class);
    if (!b.bobaMotor || b.bobaDescending || !b.combat162.standTime || weapon!=KJA_CB_BLASTER ||
        e->s.weapon==WP_NONE || e->s.weapon==WP_SABER || e->s.weapon==WP_MELEE) return;
    vec3_t muzzle{}, aim{};
    CalcEntitySpot(e,SPOT_WEAPON,muzzle);
    compbh51AimPoint(target,aim);
    compbh51Face(e,cmd,muzzle,aim);
    if (!compbh51Line(e,target,muzzle,aim,false)) return;
    b.fireArmed=true;
    cmd->buttons|=BUTTON_ATTACK;
    if (level.time>=b.compbh51FireLogAt) {
        b.compbh51FireLogAt=level.time+2200;
        compbh51Decision(s,"hover_fire","stock_blaster_armed",b.cue,b.bobaTarget);
    }
}

void compbh50Command(gentity_t* e,usercmd_t* cmd,int i) {
    using namespace kja_calo;
    auto& s=slots[i];
    auto& b=s.calo;
    Host host{};
    const bool permit=caloRead(i,s,host) && (host.ready&compbh50Permit);
    if (!permit && !b.compbh50Owned) return;
    b.compbh50Owned=true;
    if (!permit || !compbh50Safe(s,e)) {
        if (b.compbh50Flight) caloFinish(s,620);
        b.kitAttack=None;
        b.compbh51MoveUntil=0;
        b.compbh50DropContact=true;
        if (b.kitRocketUntil) wristRocketRetire(unsigned(i));
        return;
    }
    b.kitImpactAck=host.kitImpactAck;
    if (b.compbh50DropContact) {
        b.kitHit={};
        b.kitHit.stamp=b.kitImpactAck;
        b.compbh50DropContact=false;
    }
    if (!b.compbh50Flight && !b.kitRocketUntil && b.kitHit.stamp==b.kitImpactAck &&
        !(host.ready&(1u|2u|4u|32u|compbh50Stun))) {
        b.kitAttack=None;
        b.compbh51MoveUntil=0;
        return;
    }
    uint32_t id=0, gen=0;
    auto* target=compbh51Target(s,e,id,gen);
    if (b.compbh50Flight) {
        if (!(host.ready&32u) || (b.bobaMotor && host.cueAck!=b.cue)) {
            caloFinish(s,620);
            return;
        }
        const bool current=target && id==b.bobaTarget && gen==b.bobaTargetGen;
        if (current) boba162::update(b.combat162,id,gen,level.time,compbh51WeaponLine(e,target,e->currentOrigin));
        bobaFlightCommand(s,e,cmd,host);
        if (b.compbh50Flight && current) compbh51HoverFire(s,e,target,cmd);
        return;
    }
    if (b.kitRocketUntil || b.kitHit.stamp!=b.kitImpactAck) return;
    if (!target || e->waterlevel || !jetFloor(e->client->ps.groundEntityNum)) {
        if (b.kitAttack!=None)
            compbh51Decision(s,"wrist_cancel","lost_target_or_plant",b.kitTell,b.kitTargetId,b.kitAttack);
        b.kitAttack=None;
        b.compbh51MoveUntil=0;
        return;
    }

    const float range=Distance(e->currentOrigin,target->currentOrigin)/metres;
    const bool closeIntent=b.compbh51PreferFlame && b.compbh51CloseAttempts<3 && (host.ready&1u) &&
        range>3.75f && range<=7.5f &&
        std::fabs(target->currentOrigin[2]-e->currentOrigin[2])<1.f*metres;
    bool swept=id==b.compbh51SweptTarget && level.time<b.compbh51SweepUntil;
    if (const auto* rule=compbh50Rule(b.kitAttack)) {
        vec3_t muzzle{}, aim{};
        const bool denied=host.pullAck==b.kitTell;
        const bool deniedSweep=denied && (host.pad&compbh51Sweep);
        if (deniedSweep) {
            swept=true;
            b.compbh51SweptTarget=id;
            b.compbh51SweepUntil=level.time+2200;
        }
        const bool interrupted=id!=b.kitTargetId || gen!=b.kitTargetGen ||
            !(host.ready&rule->bit) || range<rule->minM || range>rule->maxM ||
            level.time-b.kitTellAt>1250 ||
            !compbh51Ray(e,target,b.compbh50Right,muzzle,aim,rule->attack==Rocket);
        if (denied || interrupted) {
            compbh51Decision(s,"wrist_cancel",deniedSweep?"ally_sweep":denied?"host_refused":"tell_or_corridor",
                b.kitTell,id,rule->attack);
            b.kitAttack=None;
            b.compbh50Scan=level.time+(deniedSweep?0:850);
            if (!deniedSweep) return;
        } else {
            compbh51Face(e,cmd,muzzle,aim);
            compbh50HoldCommand(cmd);
            if (host.kitCueAck!=b.kitTell) return;
            const auto attack=b.kitAttack;
            b.kitAttack=None;
            b.compbh51PreferFlight=true;
            if (attack==Rocket || attack==Flame) {
                b.compbh51PreferFlame=attack==Rocket;
                b.compbh51CloseAttempts=0;
            }
            if (attack==Rocket) {
                vec3_t dir{};
                VectorSubtract(aim,muzzle,dir);
                if (VectorNormalize(dir)<1.f || !wristRocketLaunch(s,e,muzzle,dir,false,!b.compbh50Right,target)) {
                    compbh51Decision(s,"wrist_cancel","tracking_launch",b.kitTell,id,attack);
                    return;
                }
                bhgear::emitCue(e,bhgear::Cue::rocketLaunch,bhgear::xyz(muzzle),bhgear::xyz(aim),false,true,true);
            } else {
                compbh50Contact(s,attack,target);
                bhgear::emitCue(e,attack==Flame?bhgear::Cue::flame:bhgear::Cue::bolt,
                    bhgear::xyz(muzzle),bhgear::xyz(aim),!b.compbh50Right,true,true);
            }
            compbh51Decision(s,"wrist_release","clear_pose",b.kitTell,id,attack);
            return;
        }
    }
    if (compbh51GroundCommand(s,e,cmd) || level.time<b.compbh50Scan ||
        level.time<b.recoverAt || (host.pad&compbh51Cooling)) return;
    b.compbh50Scan=level.time+900;
    const Compbh50Rule* selected=nullptr;
    vec3_t muzzle{}, aim{};
    bool corridorBlocked=false;
    for (const auto& rule:compbh50Rules) {
        if (!(host.ready&rule.bit) || range<rule.minM || range>rule.maxM ||
            (rule.attack==Rocket && (swept || closeIntent))) continue;
        if (compbh51Ray(e,target,compbh51Right(rule.attack,host.pad),muzzle,aim,rule.attack==Rocket)) {
            selected=&rule;
            break;
        }
        corridorBlocked=true;
    }

    const bool approachFlame=!selected && (host.ready&1u) && range>3.75f && range<=8.f &&
        std::fabs(target->currentOrigin[2]-e->currentOrigin[2])<1.f*metres;
    if (closeIntent) {
        ++b.compbh51CloseAttempts;
        if (compbh51GroundPlan(s,e,target,true)) {
            compbh51Decision(s,"move","close_for_flame",0,id);
            compbh51GroundCommand(s,e,cmd);
            return;
        }
    }
    const bool airTarget=target->currentOrigin[2]-e->currentOrigin[2]>1.6f*metres;
    const bool wantFlight=(host.ready&32u) && range<=26.f &&
        (swept || corridorBlocked || !selected || (b.compbh51PreferFlight && selected->attack!=Flame));
    const char* flightReason=swept?"ally_sweep":corridorBlocked?"clear_corridor":
        airTarget?"elevated_target":approachFlame?"close_for_flame":"flank";
    if (wantFlight) {
        boba162::update(b.combat162,id,gen,level.time,compbh51WeaponLine(e,target,e->currentOrigin));
        b.compbh51HoverMs=std::clamp(int(host.pad>>16),600,2200);
        if (bobaOfferFlight(s,e,host)) {
            b.compbh51Entity=target->s.number;
            b.compbh51PreferFlight=false;
            compbh51Decision(s,"flight_offer",flightReason,b.cue,id);
            bobaFlightCommand(s,e,cmd,host);
            return;
        }
    }
    if (selected) {
        b.kitTell=bobaflight139::nextCue(b.kitTell);
        b.kitAttack=static_cast<Move>(selected->attack);
        b.kitTellAt=level.time;
        b.kitTargetId=id;
        b.kitTargetGen=gen;
        b.compbh51Entity=target->s.number;
        b.compbh50Right=compbh51Right(selected->attack,host.pad);
        compbh51Decision(s,"wrist_offer",selected->attack==Flame?"close_range":"clear_corridor",
            b.kitTell,id,selected->attack);
        compbh51Face(e,cmd,muzzle,aim);
        compbh50HoldCommand(cmd);
        return;
    }
    if ((swept || corridorBlocked || approachFlame) &&
        compbh51GroundPlan(s,e,target,approachFlame)) {
        compbh51Decision(s,"move",approachFlame?"close_for_flame":swept?"ally_sweep":"clear_corridor",0,id);
        compbh51GroundCommand(s,e,cmd);
        return;
    }
    b.compbh50Scan=level.time+1800;
    compbh51Decision(s,"wait",wantFlight?"no_safe_flight_or_plant":
        swept?"ally_sweep":corridorBlocked?"muzzle_or_corridor":"range",0,id);
}
} // namespace

bool KJA_CaloMove(pmove_t* pm,float seconds,bool& npcJetPose) {
    npcJetPose=false;
    const int index=slotIndex(pm->gent);
    if (index<0 || slots[index].calo.action!=kja_calo::Hover) return false;
    auto& s=slots[index];
    const int lastLanding=s.calo.bobaLandedAt;
    const bool moved=bobaMove(pm,seconds,index,s);
    // A blocked or interrupted move can return true after stopping the motor.
    // Its reaction keeps normal ownership. The deliberate touchdown owns legs.
    npcJetPose=moved && (s.calo.bobaMotor || s.calo.bobaLandedAt!=lastLanding);
    return moved;
}

void KJA_NpcFlightLog50(const gentity_t* e) {
    const int index=slotIndex(e);
    if (index<0) return;
    auto& s=slots[index];
    auto& b=s.calo;
    const auto& ps=e->client->ps;
    if (b.npcFlightLegs50==ps.legsAnim && b.npcFlightTorso50==ps.torsoAnim) return;
    b.npcFlightLegs50=ps.legsAnim;
    b.npcFlightTorso50=ps.torsoAnim;
    const char* phase=!b.bobaMotor?"land":b.npcFlightLift50>=0?"lift":b.bobaDescending?"descent":"flight";
    gi.Printf("NPCFLIGHT50 pose actor=%08x gen=%u epoch=%u cue=%u role=%s phase=%s legs=%d torso=%d weapon=%d boost=%d planar_mps=%.2f z_mps=%.2f hip_deg=%.1f\n",
        s.id,s.generation,s.epoch,b.cue,kja_companion::ally(s.grant)?"companion":"hunter",phase,
        ps.legsAnim,ps.torsoAnim,ps.weapon,int(b.bobaMotor && b.npcFlightFast50),
        std::hypot(ps.velocity[0],ps.velocity[1])/metres,ps.velocity[2]/metres,
        AngleSubtract(ps.legsYaw,ps.viewangles[YAW]));
}

bool KJA_BobaFlightFiring(const gentity_t* e) {
    const int index=slotIndex(e);
    return index>=0 && slots[index].calo.action==kja_calo::Hover;
}

bool KJA_CaloModes(gentity_t* e,usercmd_t* cmd,bool grenadeToken) {
    const int index=slotIndex(e);
    if (index<0) return false;
    auto& s=slots[index];
    if (kja_hkai01::tagged(s.grant.reserved[2])) return false;
    auto& b=s.calo;
    static const bool jetOwners=[] {
        using jetstate241::AttackOwner;
        KJA_JetstateRegisterAttackOwner(AttackOwner::wrist,jetRetireWrist,beam294peer::reserve);
        KJA_JetstateRegisterAttackOwner(AttackOwner::grenade,KJA_JetstateRetireGrenade,nullptr);
        return true;
    }();
    (void)jetOwners;
    if (KJA_JetstateAttackLocked(e)) {
        b.fireArmed=false;
        cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
        cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
        return true;
    }
    const bool named=caloCarrier(s);
    const bool requested=(cmd->buttons&BUTTON_ATTACK)!=0;
    kja_calo::Host host{};
    const char* readBlocked=nullptr;
    const bool ready=caloRead(index,s,host,&readBlocked);
    const bool generic=ready && bobaflight139::packed(host.ready);
    if (b.compbh50Flight || (ready && (host.ready&kja_calo::compbh50Permit))) return false;
    const bool packReady=ready && bobaflight139::permitted(host.ready,named) && !kja_e07::machine(s.grant);
    if (packReady && bendakType(s.grant.npc_type) && b.combat162.bladeContactAt>=0 &&
        !b.combat162.bladeEscape && jetEligible(s) && !caloDisabled(s,e) && b.action==kja_calo::None &&
        b.kitAttack==kja_calo::None && !b.pulseLeft && !b.pull.stamp && !b.kitRocketUntil && !b.kitCatchToken &&
        b.kitHit.stamp==b.kitImpactAck && level.time>=b.recoverAt &&
        level.time>=s.jetFlight.stunOfferUntil && !grenadeToken && !KJA_RangedAI02KitBusy(e) &&
        (s.grant.right.weapon_class==KJA_W_MELEE || s.grant.right.weapon_class==KJA_W_MELEE_STAFF))
        return false; // Retain the carrier's melee command and native settlement.
    if (packReady && b.action!=kja_calo::Hover && e->s.weapon==WP_SABER && !b.combat162.bladeEscape) return false;
    if (packReady && grenadeToken && jetThermalCommit(s,e)) return false;
    if (generic && (host.ready&0x0800u) && k2.reserved[1]) {
        if (b.action!=kja_calo::None || b.kitAttack!=kja_calo::None) caloFinish(s,620);
        return false;
    }
    using namespace kja_bhkitbeta;
    const uint32_t gear=generic ? capabilities(host.ready) : named ? namedGear(host.ready) : 0u;
    const uint32_t wrist=gear|(host.ready&(kja_calo::fittedLeftWrist|wristair163::readyBit));
    const bool carrierEnabled=generic || !named || calokit01CaloEnabled(s);
    const bool safe=ready && jetEligible(s) && !caloDisabled(s,e) && !grenadeToken && !KJA_RangedAI02KitBusy(e);
    if (named && s.state==KJA_NPC_JA_ACTIVE && !Q_stricmp(level.mapname,"kja_kja_foundry")) {
        const char* blocked=readBlocked?readBlocked:!safe?"controller_busy_or_ineligible":
            !carrierEnabled?"carrier_disabled":!bobaflight139::permitted(host.ready,named)?"flight_not_permitted":nullptr;
        bool& logged=blocked?b.flightBlocked142:b.flightReady142;
        if (!logged) {
            logged=true;
            gi.Printf("HUNTERFLIGHT142 peer_controller reason=%s host=%u session=%08x host_frame=%u host_qpc=%llu slot=%d id=%08x gen=%u epoch=%u carrier=%s ready=%08x\n",
                blocked?blocked:"ready_echo",k2.host_epoch,ja.producer_session,k2.k2_frame,
                static_cast<unsigned long long>(k2.qpc),index,s.id,s.generation,s.epoch,s.grant.npc_type,host.ready);
        }
    }
    if (caloDisabled(s,e) || grenadeToken) {
        b.fireArmed=false;
        if (b.action!=kja_calo::None || b.kitAttack!=kja_calo::None) caloFinish(s,620);
        return named;
    }
    if (ready && host.kitImpactAck==b.kitHit.stamp) b.kitImpactAck=host.kitImpactAck;
    if (!safe || !carrierEnabled) {
        if (b.action!=kja_calo::None || b.kitAttack!=kja_calo::None) caloFinish(s,620);
    } else {
        const bool flight=b.action==kja_calo::Hover;
        if (flight) {
            if (!bobaflight139::permitted(host.ready,named)) { caloFinish(s,620);return true; }
            bobaFlightCommand(s,e,cmd,host);
            if (b.bobaMotor && !b.bobaDescending && bobaFightTarget(s,e)) {
                hunterFace(e,cmd);
                if (b.combat162.bladeEscape) return true;
                if (jetOfferStun(s,e,cmd)) return true;
                if (betaKit(s,e,cmd,host,wrist,true)) return true;
                bobaArm(s,e,cmd);
            } else if (b.kitAttack!=kja_calo::None) {
                // A selected tell can finish during descent with the same
                // opponent and clear corridor. Descent offers no new tell.
                if (!b.bobaMotor || !bobaFightTarget(s,e)) b.kitAttack=kja_calo::None;
                else betaKit(s,e,cmd,host,wrist,true);
            }
            return true;
        }
        if (packReady && b.combat162.bladeEscape) {
            if (bobaOfferFlight(s,e,host)) return bobaFlightCommand(s,e,cmd,host);
            return false;
        }
        if (packReady && jetOfferStun(s,e,cmd)) return true;
        if (packReady && (b.combat162.tactic==boba162::Tactic::flame ||
            (bendakType(s.grant.npc_type) && b.combat162.tactic==boba162::Tactic::missile)) &&
            betaKit(s,e,cmd,host,wrist,false)) return true;
        if (bobaflight139::permitted(host.ready,named) && bobaOfferFlight(s,e,host))
            return bobaFlightCommand(s,e,cmd,host);
        if ((named || generic) && hunterPistolHands(s)) hunterFace(e,cmd);
        if (betaKit(s,e,cmd,host,wrist,false)) return true;
    }

    const bool pack=safe && bobaflight139::permitted(host.ready,named);
    if (!named && (!hunterPistolHands(s) || (!pack && !b.hunterEnrolled))) return false;
    b.fireArmed=false;
    cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    if (!safe || (pack ? !bobaWantsFire(s,e) : !requested) || level.time<b.recoverAt || level.time<b.fireAt || !hunterFace(e,cmd)) return true;
    hunterSample(unsigned(index),s,kja::now());
    if (hunterPistolHands(s) && (b.hunterEnrolled || pack)) {
        hunterArm(unsigned(index),s,e,cmd);
        return true;
    }
    b.fireArmed=true;
    cmd->buttons|=BUTTON_ATTACK;
    return true;
}

bool KJA_Calofix01Owned(const gentity_t* e) {
    const int i = slotIndex(e);
    return i >= 0 && KJA_CaloOwned(e) && !Q_stricmp(slots[i].grant.npc_type, "calo_hunter01");
}

bool KJA_CaloShotAllowed(gentity_t* e) {
    const int index = slotIndex(e);
    return index >= 0 && (caloCarrier(slots[index]) || KJA_BobaFlightFiring(e) || hunterFlight(slots[index])) && !caloDisabled(slots[index], e)
        && slots[index].calo.fireArmed;
}

void KJA_CaloShot(gentity_t* e) {
    if (!KJA_CaloShotAllowed(e)) return;
    auto& b = slots[slotIndex(e)].calo;
    b.fireArmed = false;
    if (b.hunterFire>=0) { b.hunterNextHand=1u-unsigned(b.hunterFire); b.hunterFire=-1; }
    if (++b.burstShots < 3) b.fireAt = level.time + 125;
    else {
        b.burstShots = 0;
        const int skill = k2.player.spskill > 2 ? 2 : k2.player.spskill;
        b.fireAt = level.time + 880 - skill * 100;
    }
}

bool KJA_WristRocketCheck(gentity_t* missile) { return wristRocketCheck(missile); }
bool KJA_WristRocketImpact(gentity_t* missile,gentity_t* victim,const vec3_t at,const vec3_t normal) {
    return wristRocketImpact(missile,victim,at,normal);
}

void KJA_CaloPlayerCmd(gentity_t* player, usercmd_t* cmd) {
    if (!usable || !player || !player->client || player->s.number != 0 || player->health <= 0 || !cmd) return;
    wristRocketPush(player);
    for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) {
        const auto& s = slots[i];
        if (!caloCarrier(s) || s.state != KJA_NPC_JA_ACTIVE || !live(s) ||
            caloDisabled(s, s.ent) || level.time >= s.calo.stunUntil) continue;
        kja_calo::Host host{};
        if (!caloRead(i, s, host)) continue;
        cmd->buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK);
        cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
        return;
    }
}
