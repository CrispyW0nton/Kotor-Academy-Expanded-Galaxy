// Included in the calo NPC implementation with Slot, movement and LOS access.
namespace hunter = kja_hunteraim;
hunter::Channel hunterChannel;
int hunterOpenAt=0;

unsigned hunterPistolHands(const Slot& s) {
    if (s.grant.right.weapon_class!=KJA_W_PISTOL) return 0;
    if (s.grant.left.weapon_class==KJA_W_PISTOL) return hunter::Both;
    return s.grant.left.weapon_class==KJA_W_NONE ? hunter::Right : 0u;
}

bool hunterReply(unsigned index,Slot& s,hunter::Reply& reply) {
    if (!hunterChannel.data && level.time>=hunterOpenAt) {
        hunterOpenAt=level.time+500;
        hunterChannel.open(false);
    }
    if (!hunterChannel.data || !kja_calo::read(hunterChannel.data->replies[index],reply) ||
        !reply.key.same(caloKey(s)) || reply.scene!=k2.area_id ||
        reply.gear!=s.grant.loadout_revision || reply.hands!=hunterPistolHands(s) ||
        !hunter::recent(reply.beat,kja::now(),kja::frequency(),hunter::requestMs)) return false;
    return true;
}

unsigned hunterOccupied(const Slot& s,const kja_calo::Host& host) {
    using namespace kja_bhkitbeta;
    const uint32_t gear=bobaflight139::packed(host.ready)?capabilities(host.ready):namedGear(host.ready);
    if ((host.ready&wristair163::readyBit) && s.calo.kitAttack!=kja_calo::None)
        return s.calo.kitAttack==kja_calo::Bolt || s.calo.kitAttack==kja_calo::Rocket ?
            hunter::Both : hunter::Left;
    const bool left=host.ready&kja_calo::fittedLeftWrist;
    switch (s.calo.kitAttack) {
    case kja_calo::None: return 0;
    case kja_calo::Flame: return hunter::Left;
    case kja_calo::Grapnel: return gear&leftHook ? hunter::Left : hunter::Right;
    case kja_calo::Bolt:
    case kja_calo::Rocket: return left ? hunter::Both : hunter::Right;
    default: return hunter::Both;
    }
}

unsigned hunterDevice(Slot& s,const kja_calo::Host& host) {
    auto& b=s.calo;
    if (b.pulseLeft && b.pulseCue==b.kitTell)
        return host.ready & wristair163::readyBit ? hunter::Both :
            host.ready & kja_calo::fittedLeftWrist ? hunter::Both : hunter::Right;
    const unsigned active=hunterOccupied(s,host);
    if (active) {
        b.hunterDeviceMask=active;
        b.hunterDeviceUntil=level.time+180;
    } else if (level.time>=b.hunterDeviceUntil) b.hunterDeviceMask=0;
    return b.hunterDeviceMask;
}

bool hunterTarget(gentity_t* e,uint32_t& target,uint32_t& generation,vec3_t point) {
    auto* enemy=e?e->enemy:nullptr;
    if (!enemy || !enemy->inuse || !enemy->client || enemy->health<=0 ||
        !KJA_CompOpponents(e,enemy) || !KJA_StealthAllows(e,enemy) ||
        !KJA_CompIdentity(enemy,target,generation) || !target) return false;
    VectorCopy(enemy->currentOrigin,point);
    point[2]+=enemy->maxs[2]*.55f;
    return true;
}

#include "dual_peer_v001.inl"

bool hunterFace(gentity_t* e,usercmd_t* cmd,const float* equippedMuzzle=nullptr) {
    uint32_t id=0,gen=0;
    vec3_t target, muzzle, direction, angles;
    if (!hunterTarget(e,id,gen,target)) return false;
    if (equippedMuzzle) VectorCopy(equippedMuzzle,muzzle);
    else CalcEntitySpot(e,SPOT_WEAPON,muzzle);
    VectorSubtract(target,muzzle,direction);
    if (VectorNormalize(direction)<1.f) return false;
    vectoangles(direction,angles);
    auto& ps=e->client->ps;
    e->NPC->desiredYaw=angles[YAW];
    e->NPC->desiredPitch=angles[PITCH];
    cmd->angles[YAW]=ANGLE2SHORT(angles[YAW])-ps.delta_angles[YAW];
    cmd->angles[PITCH]=ANGLE2SHORT(angles[PITCH])-ps.delta_angles[PITCH];
    return caloAim(e,direction);
}

void hunterSample(unsigned index,Slot& s,uint64_t now) {
    auto& b=s.calo;
    hunter::Reply reply{};
    const bool ready=hunterReply(index,s,reply);
    if (!ready) { b.hunterEnrolled=false; b.hunterRequest={}; b.hunterFire=-1; return; }
    hunter::Request sample{};
    sample.key=caloKey(s);
    sample.scene=k2.area_id;
    sample.qpc=now;
    sample.tick=uint32_t(level.time);
    sample.gear=s.grant.loadout_revision;
    sample.cue=b.cue;
    auto* e=s.ent;
    kja_calo::Host host{};
    const bool flying=b.action==kja_calo::Hover;
    const bool landing=level.time-b.bobaLandedAt>=0 && level.time-b.bobaLandedAt<450;
    const bool available=e && e->client && live(s) && s.state==KJA_NPC_JA_ACTIVE &&
        !kja_e07::machine(s.grant) && jetEligible(s) && caloRead(index,s,host) &&
        bobaflight139::permitted(host.ready,caloCarrier(s)) && !caloDisabled(s,e) &&
        !KJA_RangedAI01GrenadePreparing(e) && !KJA_RangedAI02KitBusy(e) &&
        (!flying || s.grant.hp>=b.hpAtTell) &&
        (flying || landing || e->client->ps.groundEntityNum!=ENTITYNUM_NONE);
    b.hunterEnrolled=available && reply.hands;
    if (!b.hunterEnrolled) b.hunterFire=-1;
    if (available && (reply.hands || flying || landing)) {
        const int age=level.time-b.moveAt;
        if (landing || (flying && b.bobaDescending)) {
            sample.stage=hunter::Landing;
            sample.phase=landing?std::clamp(float(level.time-b.bobaLandedAt)/450.f,0.f,1.f):0.f;
        } else if (!flying) sample.stage=hunter::GroundAim;
        else if (!b.started || e->client->ps.groundEntityNum!=ENTITYNUM_NONE || age<400) {
            sample.stage=hunter::Takeoff;
            sample.phase=b.started?std::clamp(float(age)/400.f,0.f,1.f):0.f;
        } else {
            const bool travelling=DistanceHorizontalSquared(e->client->ps.velocity,vec3_origin)>.04f*metres*metres;
            sample.stage=travelling && b.bobaStrafe ? (b.bobaStrafe<0?hunter::StrafeLeft:hunter::StrafeRight) : hunter::Hover;
        }
        if (flying && b.bobaMotor && level.time>=b.bobaSampleAt) {
            b.bobaSampleAt=level.time+95;
            float floorM=0.f;
            const auto& origin=e->client->ps.origin;
            if (caloFallLane(e,origin,b.bobaTactical?5.f:1.5f,&floorM)) {
                const float feetM=(origin[2]+e->mins[2])/metres;
                gi.Printf("HUNTERTACTICS160 peer_clearance host=%u id=%08x gen=%u epoch=%u cue=%u tick=%u floor_m=%.4f hull_feet_m=%.4f clearance_m=%.4f stage=%u\n",
                    k2.host_epoch,s.id,s.generation,s.epoch,b.cue,sample.tick,floorM,feetM,feetM-floorM,sample.stage);
            }
        }
        sample.occupied=hunterDevice(s,host);
        vec3_t point,direction;
        if (hunterTarget(e,sample.target,sample.targetGen,point) &&
            std::isfinite(metres) && metres>0.f) {
            VectorSubtract(e->enemy->currentOrigin,e->currentOrigin,direction);
            if (b.hunterRequest.tick==sample.tick && b.hunterRequest.target==sample.target &&
                b.hunterRequest.targetGen==sample.targetGen && b.hunterRequest.cue==sample.cue)
                sample.los=b.hunterRequest.los;
            else if (VectorNormalize(direction)>1.f) sample.los=caloAim(e,direction);
            for (int c=0;c<3;++c) sample.aim[c]=point[c]/metres;
        }
    }
    const auto& previous=b.hunterRequest;
    sample.revision=previous.revision;
    if (!sample.revision || previous.target!=sample.target || previous.targetGen!=sample.targetGen ||
        previous.los!=sample.los || previous.stage!=sample.stage || previous.cue!=sample.cue || previous.gear!=sample.gear) {
        if (++sample.revision==0) ++sample.revision;
    }
    b.hunterRequest=sample;
    kja_calo::write(hunterChannel.data->requests[index],sample);
}

bool hunterRifleRay(unsigned index,Slot& s,gentity_t* e,vec3_t muzzle,vec3_t aim,vec3_t bore) {
    if (s.grant.right.weapon_class!=KJA_W_RIFLE || e->s.weapon!=WP_BLASTER ||
        !std::isfinite(metres) || metres<=0.f) return false;
    hunter::Reply reply{};
    const auto& request=s.calo.hunterRequest;
    if (!hunterReply(index,s,reply) || reply.hands || request.stage==hunter::GroundAim ||
        request.occupied || !hunter::shot_matches(request,reply,uint32_t(level.time),kja::now(),kja::frequency()))
        return false;
    uint32_t target=0,generation=0;
    if (!hunterTarget(e,target,generation,aim) || target!=request.target || generation!=request.targetGen ||
        DistanceSquared(aim, e->currentOrigin)<1.f) return false;
    vec3_t current;
    VectorScale(aim,1.f/metres,current);
    const auto& rifle=reply.barrel[0];
    if (DistanceSquared(current,reply.aim)>hunter::fireTargetDrift*hunter::fireTargetDrift ||
        !(std::fabs(VectorLengthSquared(rifle.axis)-1.f)<.005f)) return false;
    for (int c=0;c<3;++c) if (!std::isfinite(rifle.point[c]) || !std::isfinite(aim[c])) return false;
    VectorScale(rifle.point,metres,muzzle);
    VectorCopy(rifle.axis,bore);
    return true;
}

bool hunterRifleClear(gentity_t* e,const vec3_t muzzle,const vec3_t aim,const vec3_t bore) {
    vec3_t toward;
    VectorSubtract(aim,muzzle,toward);
    if (!(VectorNormalize(toward)>.3f*metres) ||
        DotProduct(toward,bore)<std::cos(hunter::fireError*.01745329252f) || !caloAim(e,toward)) return false;
    trace_t trace{};
    gi.trace(&trace,muzzle,nullptr,nullptr,aim,e->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
    return !trace.startsolid && !trace.allsolid && (trace.fraction==1.f || trace.entityNum==e->enemy->s.number);
}

bool hunterAttempt(Slot& s,gentity_t* e,hunter::Reply& reply,unsigned& hand) {
    const auto i=slotIndex(e);
    if (i<0 || !hunterReply(unsigned(i),s,reply) || !reply.hands) return false;
    const auto& b=s.calo;
    const auto& a=b.hunterRequest;
    if (!hunter::shot_matches(a,reply,uint32_t(level.time),kja::now(),kja::frequency())) return false;
    const bool grounded=e->client->ps.groundEntityNum!=ENTITYNUM_NONE;
    if ((a.stage==hunter::GroundAim) != grounded || (!grounded && !b.started)) return false;
    uint32_t target=0,generation=0;
    vec3_t point;
    kja_calo::Host host{};
    if (!caloRead(i,s,host) || caloDisabled(s,e) || (!grounded && s.grant.hp<b.hpAtTell) ||
        KJA_RangedAI01GrenadePreparing(e) ||
        !hunterTarget(e,target,generation,point) || target!=a.target || generation!=a.targetGen) return false;
    vec3_t current;
    VectorScale(point,1.f/metres,current);
    if (DistanceSquared(current,reply.aim)>hunter::fireTargetDrift*hunter::fireTargetDrift) return false;
    const unsigned allowed=hunter::available_hands(a,reply,hunterDevice(s,host));
    for (unsigned k=0;k<2;++k) {
        const unsigned candidate=(b.hunterNextHand+k)&1u;
        if (!(allowed&(1u<<candidate))) continue;
        const auto& muzzle=reply.barrel[candidate];
        vec3_t toward;
        VectorSubtract(current,muzzle.point,toward);
        const float cosine=std::cos(hunter::fireError*.01745329252f);
        if (VectorNormalize(toward)> .3f && DotProduct(toward,muzzle.axis)>=cosine &&
            std::fabs(VectorLengthSquared(muzzle.axis)-1.f)<.005f) {
            hand=candidate;
            return true;
        }
    }
    return false;
}

void hunterArm(unsigned i,Slot& s,gentity_t* e,usercmd_t* cmd) {
    hunterSample(i,s,kja::now());
    auto& b=s.calo;
    b.fireArmed=false;
    b.hunterFire=-1;
    if (!b.hunterEnrolled || level.time<b.fireAt) return;
    hunter::Reply reply{};
    unsigned hand=0;
    if (!hunterAttempt(s,e,reply,hand)) return;
    b.hunterFire=int(hand);
    b.fireArmed=true;
    cmd->buttons|=BUTTON_ATTACK;
}

bool hunterFlight(const Slot& s) {
    return hunterPistolHands(s) && s.calo.hunterEnrolled && hunter::fire_stage(s.calo.hunterRequest.stage);
}
