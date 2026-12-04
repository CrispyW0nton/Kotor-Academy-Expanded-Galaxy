// SPDX-License-Identifier: GPL-2.0-only
// CaloArena and the duel rectangle carry authored limits in OpenJK units.
// All other spaces use the same target-relative flight and swept hull.
bool bobaDuelBounds(const Slot& s,const vec3_t p) {
    if (bendakType(s.grant.npc_type) && !Q_stricmp(level.mapname,"kja_k1_tar_m02ae"))
        return p[0]>=186.f*metres && p[0]<=214.f*metres &&
               p[1]>=88.46f*metres && p[1]<=111.49f*metres;
    // Ordinary Foundry spawns use the same physical clearance as other gameplay areas.
    return true;
}

bool bobaFightTarget(const Slot& s,gentity_t* e) {
    unsigned id=0,gen=0;
    vec3_t point;
    if (s.calo.compbh50Flight) {
        auto* target=compbh51Target(s,e,id,gen);
        return target && id==s.calo.bobaTarget && gen==s.calo.bobaTargetGen;
    }
    return hunterTarget(e,id,gen,point) && id==s.calo.bobaTarget && gen==s.calo.bobaTargetGen &&
        bobaDuelBounds(s,e->enemy->currentOrigin);
}

bool bobaWantsFire(const Slot& s,gentity_t* e) {
    unsigned id=0,gen=0;
    vec3_t point;
    const auto& c=s.calo.combat162;
    return c.fire && c.visible && hunterTarget(e,id,gen,point) && boba162::fresh(c,id,gen,level.time);
}

bool bobaStepClear(const Slot& s,gentity_t* e,const vec3_t from,const vec3_t to) {
    const float radius=s.calo.bobaRadius*metres;
    if (!jetstate241::finite({from[0],from[1],from[2]}) ||
        !jetstate241::finite({to[0],to[1],to[2]})) return false;
    vec3_t padded;
    VectorCopy(e->maxs,padded);
    padded[2]+=jetstate241::roofPaddingM*metres;
    trace_t hull{};
    gi.trace(&hull,from,e->mins,padded,to,e->s.number,
             e->clipmask|CONTENTS_BODY|CONTENTS_BOTCLIP,G2_NOCOLLIDE,0);
    return DistanceHorizontalSquared(s.calo.start,to)<=radius*radius && bobaDuelBounds(s,to) &&
        !hull.startsolid && !hull.allsolid && hull.fraction==1.f && KJA_BobaCameraClear(e,from,to);
}

#include "jetstate241_clearance_v001.inl"


bool compbh50Plan(Slot& s,gentity_t* e,gentity_t* enemy,float cap) {
    using namespace hunterflight256;
    auto& b=s.calo;
    const auto from=bobaMetres(b.start);
    const auto target=bobaMetres(enemy->currentOrigin);
    const float distance=xy(from,target);
    if (!std::isfinite(distance) || distance>26.f) return false;
    const float forwardX=distance>.15f ? (target.x-from.x)/distance : 1.f;
    const float forwardY=distance>.15f ? (target.y-from.y)/distance : 0.f;
    const bool closeFlame=distance>3.5f && distance<8.f;
    const float advance=distance<2.2f ? -1.4f : closeFlame ? std::min(2.8f,distance-2.8f) :
        distance>9.f ? 2.65f : .45f;
    const float side=(s.id^b.cue)&1u ? 1.f : -1.f;
    const float lift=std::min(cap,std::clamp(target.z-from.z,1.65f,3.4f));
    for (float offset : {side*1.65f,-side*1.65f,0.f,side*2.5f,-side*2.5f}) {
        const bool rise=offset==0.f;
        const float dx=rise?0.f:advance*forwardX-offset*forwardY;
        const float dy=rise?0.f:advance*forwardY+offset*forwardX;
        const Point column{from.x+dx,from.y+dy,from.z};
        vec3_t probe{}, launch{}, finish{}, ground{};
        bobaUnits({column.x,column.y,from.z+1.f},probe);
        float floor=0.f;
        if (!bobaFloor(e,probe,floor) || std::fabs(floor/metres-from.z)>.6f ||
            bobaRoof(e,probe,floor)<jetstate241::minimumRiseM) continue;
        const Point at{column.x,column.y,std::max(from.z+lift,floor/metres+.8f)};
        bobaUnits({from.x,from.y,from.z+lift},launch);
        bobaUnits(at,finish);
        VectorCopy(finish,ground);
        ground[2]=floor+.08f*metres;
        if (!bobaStepClear(s,e,b.start,launch) || !bobaStepClear(s,e,launch,finish) ||
            !bobaStepClear(s,e,finish,ground)) continue;
        const int steps=int(std::ceil(std::hypot(dx,dy)/.35f));
        bool support=true;
        for (int n=1;n<steps;++n) {
            const float f=float(n)/float(steps);
            bobaUnits({from.x+dx*f,from.y+dy*f,from.z+lift+(at.z-from.z-lift)*f},probe);
            float beneath=0.f;
            if (!bobaFloor(e,probe,beneath) || std::fabs(beneath/metres-from.z)>.65f) {
                support=false;
                break;
            }
        }
        if (!support || !compbh51WeaponLine(e,enemy,finish)) continue;
        b.combat162.station={at,cap,0.f,true};
        b.combat162.plannedTarget=target;
        b.combat162.launchHeightM=lift;
        VectorSet(b.compbh50Landing,column.x,column.y,(floor+e->mins[2])/metres);
        return true;
    }
    return false;
}

bool bobaOfferFlight(Slot& s,gentity_t* e,const kja_calo::Host& host) {
    using namespace bobaflight139;
    auto& b=s.calo;
    const auto& ps=e->client->ps;
    const bool companion=kja_companion::ally(s.grant) && (host.ready&kja_calo::compbh50Permit);
    const bool bladeEscape=!companion && b.combat162.bladeEscape && b.combat162.draw!=jetstate241::Draw::guns;
    if (bladeEscape && (ps.weaponTime>0 || level.time<b.combat162.escapePlanAt)) return false;
    if (!permitted(host.ready,caloCarrier(s)) || !jetEligible(s) || !KJA_JetpackCanFly(e) ||
        kja_e07::machine(s.grant) || (!companion && !bladeEscape && (e->s.weapon==WP_SABER || e->s.weapon==WP_MELEE)) ||
        b.combat162.draw==jetstate241::Draw::blade || b.action!=kja_calo::None || b.kitAttack!=kja_calo::None ||
        b.pull.stamp || b.pulseLeft || b.kitRocketUntil || b.kitCatchToken ||
        b.kitHit.stamp!=b.kitImpactAck || level.time<b.recoverAt ||
        (!companion && !bladeEscape && level.time<b.nextSpecial) || level.time<s.bossForceAt || e->waterlevel ||
        !jetFloor(ps.groundEntityNum) || (e->client->moveType!=MT_RUNJUMP && e->client->moveType!=MT_WALK) ||
        !std::isfinite(metres) || metres<=0.f) return false;
    vec3_t point;
    auto* companionTarget=companion ? compbh51Target(s,e,b.bobaTarget,b.bobaTargetGen) : nullptr;
    if (companion ? !companionTarget :
        (!hunterTarget(e,b.bobaTarget,b.bobaTargetGen,point) || !b.combat162.visible ||
        !boba162::fresh(b.combat162,b.bobaTarget,b.bobaTargetGen,level.time) ||
        !bobaDuelBounds(s,e->enemy->currentOrigin))) return false;
    VectorCopy(ps.origin,b.start);
    const bool ring=!Q_stricmp(level.mapname,"kja_k1_tar_m02ae"); // BENDAK357: the duel ring, whoever flies in it
    b.bobaRadius=companion ? kja_calo::compbh50RouteMaxM : ring ? 6.f : 12.f;
    float cap=0.f;
    if (bladeEscape) b.combat162.escapePlanAt=level.time+350;
    else b.nextSpecial=level.time+600;
    if (!bobaLiftClear(s,e,ps.origin,cap)) {
        gi.Printf("JETSTATE241 no_fly actor=%08x gen=%u epoch=%u reason=lift_clearance\n",s.id,s.generation,s.epoch);
        return false;
    }
    b.combat162.station={};
    if (companion && !compbh50Plan(s,e,companionTarget,cap)) return false;
    if (bladeEscape) {
        BobaQuery query{s,e};
        b.combat162.plannedTarget=bobaMetres(e->enemy->currentOrigin);
        b.combat162.station=hunterflight256::station(
            {bobaMetres(ps.origin),b.combat162.plannedTarget,8.f,true,true},query,
            (b.cue&1u)?1:-1);
        if (!b.combat162.station.valid) return false;
    }
    b.combat162.planAt=0;
    b.combat162.missedStations=0;
    b.combat162.lifted=false;
    if (!companion) b.combat162.launchHeightM=hunterflight256::launchHeight(cap,bladeEscape);
    VectorCopy(b.start,b.end);
    b.bobaTactical=true;
    b.bobaCruise=companion ? kja_calo::compbh51FlightCruiseMs : bladeEscape ? 3400 : Q_irand(4400,6500);
    b.duration=b.bobaCruise+2600;
    b.bobaPeak=0.f;
    b.bobaStrafe=0;
    b.bobaIgnited=b.started=b.thrust=b.bobaMotor=b.bobaDescending=false;
    b.combat162.standTime=0;
    VectorClear(b.combat162.velocity);
    b.cue=nextCue(b.cue);
    b.compbh50Flight=companion;
    b.action=kja_calo::Hover;
    b.tellAt=level.time;
    b.hpAtTell=s.grant.hp;
    b.kitShots=0;
    gi.Printf("FLIGHT234 clearance actor=%08x gen=%u cue=%u overhead_m=%.3f radius_m=%.2f arena=%d\n",
              s.id,s.generation,b.cue,cap,b.bobaRadius,int(ring));
    gi.Printf("BOBA162 takeoff host=%u actor=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u cruise_ms=%d\n",
        k2.host_epoch,s.id,s.generation,s.epoch,b.cue,b.bobaTarget,b.bobaTargetGen,b.bobaCruise);
    return true;
}

bool bobaMove(pmove_t* pm,float seconds,int i,Slot& s) {
    auto* e=pm->gent;
    auto& b=s.calo;
    auto& ps=*pm->ps;
    kja_calo::Host host{};
    if (!jetEligible(s) || caloDisabled(s,e) || !live(s) || e->waterlevel ||
        (!b.compbh50Flight && !b.bobaMotor && s.grant.hp<b.hpAtTell) ||
        (!b.bobaMotor && (KJA_RangedAI01GrenadePreparing(e) || KJA_RangedAI02KitBusy(e))) ||
        !caloRead(i,s,host) || !bobaflight139::permitted(host.ready,caloCarrier(s)) ||
        (b.compbh50Flight && (!(host.ready&kja_calo::compbh50Permit) || (b.started && host.cueAck!=b.cue))) ||
        !std::isfinite(seconds) || seconds<=0.f || seconds>.2f || !std::isfinite(metres) || metres<=0.f ||
        (b.started && level.time-b.moveAt>b.duration)) {
        const bool powered=b.bobaMotor;
        caloFinish(s,620);
        return powered;
    }
    if (!b.started) return false;
    if (!b.bobaMotor) {
        float cap=0.f;
        if (b.bobaIgnited || !bobaLiftClear(s,e,ps.origin,cap) || !KJA_JetpackBegin(e,caloCutThrust)) {
            caloFinish(s,620);
            return false;
        }
        b.bobaGravity=ps.gravity;
        b.bobaMoveType=e->client->moveType;
        b.bobaCustomGravity=(e->svFlags&SVF_CUSTOM_GRAVITY)!=0;
        Boba_FlyStart(e,true);
        b.bobaMotor=b.bobaIgnited=true;
        b.avFlight.ignite();
        gi.Printf("JETSTATE241 exhaust host=%u actor=%08x gen=%u epoch=%u cue=%u serial=%u state=linked\n",
                  k2.host_epoch,s.id,s.generation,s.epoch,b.cue,b.avFlight.serial);
        TIMER_Set(e,"heightChange",-1);
        b.combat162.launchHeightM=b.compbh50Flight ? std::min(cap,b.combat162.launchHeightM) :
            hunterflight256::launchHeight(cap,b.combat162.bladeEscape);
        if (b.compbh50Flight)
            gi.Printf("COMPBH51 flight_start id=%08x gen=%u epoch=%u cue=%u target=%08x\n",
                s.id,s.generation,s.epoch,b.cue,b.bobaTarget);
        const auto take=jettravel243::takes(jettravel243::Direction::forward);
        b.npcFlightLift50=jettravel243::boundaryLegs50(pm,take.lift,BOTH_INAIR1);
        b.npcFlightLegs50=b.npcFlightTorso50=-1;
        b.npcFlightFast50=false;
    }
    using namespace jetstate241;
    float floor=0.f;
    const bool supported=bobaFloor(e,ps.origin,floor);
    const float clearance=supported?(ps.origin[2]-floor)/metres:0.f;
    auto& c=b.combat162;
    const bool currentTarget=bobaFightTarget(s,e) &&
        boba162::fresh(c,b.bobaTarget,b.bobaTargetGen,level.time);
    if (level.time-b.moveAt>=b.bobaCruise || !currentTarget ||
        (!b.compbh50Flight && hunterflight256::sightExpired(level.time,c.seen))) b.bobaDescending=true;
    vec3_t v{},next;
    if (!b.bobaDescending) {
        if (!c.lifted) {
            c.lifted=supported && clearance>=c.launchHeightM-.09f;
            if (supported && !c.lifted)
                v[2]=std::min(hunterflight256::climbSpeedM,(c.launchHeightM-clearance)/seconds)*metres;
            if (!supported) b.bobaDescending=true;
        }
        if (c.lifted) {
            const bool holding=b.kitAttack!=kja_calo::None || (level.time<s.jetFlight.stunOfferUntil && !c.bladeEscape) ||
                KJA_RangedAI01GrenadePreparing(e);
            const auto here=bobaMetres(ps.origin);
            const auto target=b.compbh50Flight ? c.plannedTarget : bobaMetres(e->enemy->currentOrigin);
            const bool reached=c.station.valid && distance(here,c.station.at)<=hunterflight256::nearStationM;
            if (b.compbh50Flight && reached && !c.standTime) {
                c.standTime=level.time+b.compbh51HoverMs;
                gi.Printf("COMPBH51 hover id=%08x gen=%u epoch=%u cue=%u target=%08x hold_ms=%d\n",
                    s.id,s.generation,s.epoch,b.cue,b.bobaTarget,b.compbh51HoverMs);
            }
            if ((b.compbh50Flight && c.standTime && level.time>=c.standTime) ||
                (!b.compbh50Flight && c.bladeEscape && reached)) b.bobaDescending=true;
            const bool targetMoved=hunterflight256::xy(target,c.plannedTarget)>2.0f;
            if (!b.compbh50Flight && !b.bobaDescending && !holding && hunterflight256::planDue(level.time,c.planAt,c.standTime,
                c.station.valid,reached && targetMoved,c.visible)) {
                BobaQuery query{s,e};
                const float band=c.retreat?8.f:7.f;
                c.station=hunterflight256::station({here,target,band,c.retreat,c.disengage},query,(b.cue&1u)?1:-1);
                c.plannedTarget=target;
                c.planAt=level.time+hunterflight256::replanMs;
                c.standTime=level.time+hunterflight256::stationHoldMs;
                if (c.station.valid) {
                    c.missedStations=0;
                    gi.Printf("HUNTERFLIGHT256 station actor=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u x_m=%.2f y_m=%.2f z_m=%.2f cap_m=%.2f\n",
                              s.id,s.generation,s.epoch,b.cue,b.bobaTarget,b.bobaTargetGen,
                              c.station.at.x,c.station.at.y,c.station.at.z,c.station.cap);
                } else if (++c.missedStations>=2) b.bobaDescending=true;
            }
            if (!b.bobaDescending && !holding && c.station.valid && !(b.compbh50Flight && c.standTime))
                bobaUnits(hunterflight256::steer(here,c.station.at,bobaMetres(c.velocity),seconds),v);
        }
        if (!b.bobaDescending) {
            VectorMA(ps.origin,seconds,v,next);
            float landing=0.f;
            if (!supported || (VectorLengthSquared(v)>0.f &&
                (!bobaStepClear(s,e,ps.origin,next) || !bobaFloor(e,next,landing)))) {
                if (c.station.valid || c.planAt==0)
                    gi.Printf("JETSTATE241 replan actor=%08x gen=%u cue=%u reason=live_hull_or_support\n",s.id,s.generation,b.cue);
                if (!c.lifted) {
                    // Mid-lift ceiling or support changed after admission.
                    b.bobaDescending=true;
                } else if (c.station.valid) {
                    c.station.valid=false;
                    if (b.compbh50Flight) b.bobaDescending=true;
                    c.planAt=std::max(c.planAt,level.time+hunterflight256::replanMs);
                }
                VectorClear(v);
                if (!supported) b.bobaDescending=true;
            }
        }
    }
    if (b.bobaDescending) {
        if (!supported) {
            gi.Printf("JETSTATE241 descent actor=%08x gen=%u cue=%u reason=no_live_support\n",s.id,s.generation,b.cue);
            caloFinish(s,620);
            return true;
        }
        if (clearance<=.045f) {
            const auto anim=jettravel243::takes(ps,metres);
            jettravel243::boundaryLegs50(pm,anim.land,BOTH_LAND1);
            b.bobaLandedAt=level.time;
            if (c.bladeEscape) c.escapeLanded=true;
            b.avFlight.phase=hunterav162::landed;
            b.nextSpecial=level.time+Q_irand(1200,3200);
            if (b.compbh50Flight)
                gi.Printf("COMPBH51 flight_land id=%08x gen=%u epoch=%u cue=%u peak_m=%.2f\n",
                    s.id,s.generation,s.epoch,b.cue,b.bobaPeak);
            gi.Printf("BOBA162 land actor=%08x cue=%u peak_m=%.3f\n",s.id,b.cue,b.bobaPeak);
            caloFinish(s,620);
            return true;
        }
        VectorSet(v,0,0,-std::min(3.f,(clearance-.02f)/seconds)*metres);
        VectorMA(ps.origin,seconds,v,next);
        if (!bobaStepClear(s,e,ps.origin,next)) { caloFinish(s,620); return true; }
    }
    vec3_t right;
    AngleVectors(ps.viewangles,nullptr,right,nullptr);
    const float lateral=DotProduct(v,right)/metres;
    b.bobaStrafe=lateral<-.2f?-1:lateral>.2f?1:0;
    VectorCopy(v,c.velocity);
    VectorCopy(v,ps.velocity);
    VectorClear(ps.moveDir);
    KJA_BobaSlideMove();
    b.motionAt=level.time;
    b.thrust=!b.bobaDescending;
    b.avFlight.phase=b.thrust ? hunterav162::powered : hunterav162::coast;
    b.bobaPeak=std::max(b.bobaPeak,clearance);
    jettravel243::orientHips(ps,seconds);
    // Only the ignition take has a lift hold. The shared selector also uses
    // FORCEJUMP clips for travel, so animation IDs alone cannot identify lift.
    if (b.npcFlightLift50==ps.legsAnim && ps.legsAnimTimer>0) return true;
    b.npcFlightLift50=-1;
    // The station controller has one speed cap and no dash flag. Its upper
    // speed band drives the boost pose from the post-sweep velocity alone.
    constexpr float fastMps=0.90f*hunterflight256::planarSpeedM;
    b.npcFlightFast50=!b.bobaDescending &&
        std::hypot(ps.velocity[0],ps.velocity[1])>=fastMps*metres;
    KJA_NpcFlightLegs50(pm,metres,b.npcFlightFast50);
    return true;
}
