//  SPDX-License-Identifier: GPL-2.0-only
//  Included by boba_flight after bobaStepClear. All public distances are metres.
namespace {
jetstate241::Point bobaMetres(const vec3_t v) {
    return {v[0]/metres,v[1]/metres,v[2]/metres};
}

void bobaUnits(jetstate241::Point p,vec3_t v) {
    VectorSet(v,p.x*metres,p.y*metres,p.z*metres);
}

bool bobaFloor(gentity_t* e,const vec3_t from,float& floorZ) {
    vec3_t below;
    VectorCopy(from,below);
    below[2]-=jetstate241::floorDepthM*metres;
    trace_t hit{};
    gi.trace(&hit,from,e->mins,e->maxs,below,e->s.number,
             e->clipmask|CONTENTS_BODY|CONTENTS_BOTCLIP|CONTENTS_LAVA|CONTENTS_SLIME,G2_NOCOLLIDE,0);
    if (hit.startsolid || hit.allsolid || !std::isfinite(hit.fraction) || hit.fraction>=1.f ||
        hit.fraction<0.f || !std::isfinite(hit.plane.normal[2]) || hit.plane.normal[2]<.70f ||
        (hit.contents&(CONTENTS_LAVA|CONTENTS_SLIME|CONTENTS_BOTCLIP)) || !jetFloor(hit.entityNum)) return false;
    floorZ=hit.endpos[2];
    return std::isfinite(floorZ);
}

float bobaRoof(gentity_t* e,const vec3_t column,float floorZ) {
    vec3_t from,roof,top;
    VectorCopy(column,from);
    from[2]=floorZ+.06f*metres;
    VectorCopy(from,roof);
    roof[2]+=jetstate241::probeM*metres;
    VectorCopy(e->maxs,top);
    top[2]+=jetstate241::roofPaddingM*metres;
    trace_t hit{};
    gi.trace(&hit,from,e->mins,top,roof,e->s.number,
             e->clipmask|CONTENTS_BODY|CONTENTS_BOTCLIP,G2_NOCOLLIDE,0);
    return hit.startsolid || hit.allsolid ? 0.f : jetstate241::riseCap(hit.fraction);
}

bool bobaWeaponLine(gentity_t* e,const vec3_t at) {
    vec3_t muzzle,target;
    // Project the actual weapon spot from the live pose. Release owners
    // still check the posed muzzle, corridor, aim and damage admission.
    CalcEntitySpot(e,SPOT_WEAPON,muzzle);
    VectorSubtract(muzzle,e->currentOrigin,muzzle);
    VectorAdd(at,muzzle,muzzle);
    CalcEntitySpot(e->enemy,SPOT_CHEST,target);
    trace_t hit{};
    gi.trace(&hit,muzzle,nullptr,nullptr,target,e->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
    return !hit.startsolid && !hit.allsolid && !(hit.surfaceFlags&SURF_NOIMPACT) &&
           (hit.fraction==1.f || hit.entityNum==e->enemy->s.number);
}

struct BobaQuery {
    const Slot& slot;
    gentity_t* actor;
    bool column(jetstate241::Point at,float& floor,float& cap) const {
        vec3_t v;
        bobaUnits(at,v);
        if (!bobaDuelBounds(slot,v) || !bobaFloor(actor,v,floor)) return false;
        cap=bobaRoof(actor,v,floor);
        floor/=metres;
        return true;
    }
    bool sweep(jetstate241::Point from,jetstate241::Point to) const {
        vec3_t a,b;
        bobaUnits(from,a);
        bobaUnits(to,b);
        return bobaStepClear(slot,actor,a,b);
    }
    bool weaponLine(jetstate241::Point at) const {
        vec3_t v;
        bobaUnits(at,v);
        return bobaWeaponLine(actor,v);
    }
};

bool bobaPlanted(gentity_t* e,const vec3_t at) {
    float floor=0.f;
    vec3_t above;
    VectorCopy(at,above);
    above[2]+=.12f*metres;
    return jetFloor(e->client->ps.groundEntityNum) && bobaFloor(e,above,floor) &&
           std::fabs(floor-at[2])<=.12f*metres;
}

bool bobaLiftClear(Slot& s,gentity_t* e,const vec3_t at,float& cap) {
    if (!bobaPlanted(e,at)) return false;
    cap=bobaRoof(e,at,at[2]);
    vec3_t lift;
    VectorCopy(at,lift);
    lift[2]+=jetstate241::liftM*metres;
    return cap>=jetstate241::minimumRiseM && bobaStepClear(s,e,at,lift);
}

bool bobaWristWindow(const Slot& s,gentity_t* e) {
    float floor=0.f;
    return s.calo.bobaMotor && !s.calo.bobaDescending &&
        !KJA_JetstateAttackLocked(e) && bobaFightTarget(s,e) &&
        std::isfinite(metres) && metres>0.f && bobaFloor(e,e->currentOrigin,floor) &&
        huntertactics160::wristWindow(level.time-s.calo.moveAt,s.calo.bobaCruise,
                                     (e->currentOrigin[2]-floor)/metres) && bobaWeaponLine(e,e->currentOrigin);
}
}
