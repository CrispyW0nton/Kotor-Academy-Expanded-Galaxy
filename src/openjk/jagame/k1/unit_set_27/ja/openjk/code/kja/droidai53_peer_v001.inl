// JA185-local policy. The published status is a report of this controller.
namespace ai53 {
using namespace kja_droidai53;

struct Style {
    unsigned flank, close, guard;
    int strongEvery;
};

Style style(unsigned familyId, unsigned chassis) {
    if (chassis==kja_enemy02::War) return {2,8,7,6000};
    if (chassis==kja_enemy02::Spyder) return {8,8,3,5100};
    switch (familyId) {
    case Mining: return {3,5,5,6400};
    case MiningTwo: return {4,5,7,5600};
    case Assassin: return {9,8,4,4900};
    case Sentry: return {2,3,9,6100};
    case Hover: return {10,2,4,5500};
    case Tank: return {1,3,10,6400};
    default: return {3,3,4,6900};
    }
}

struct Brain {
    bool enabled=false, seen=false, lowLatched=false, eligible=false, canFlank=false, close=false;
    bool pressed=false, hadLos=false, closeWasBusy=false;
    bool closeCandidate=false, protectedBeat=false, plantedDone=false; // DROIDANIM53 / DROIDCLOSE53
    int offerAt=0, offeredTarget=-1, lastWon=0, readyAt=0, strongAt=0, strongEnd=0;
    int recoverUntil=0, retreatUntil=0, lastSeenAt=0, searchAt=0, reportUntil=0;
    int mode=-2, strongMode=0, rollGap=0;
    unsigned rank=0, flankRank=0, score=0, legScore=0;
    uint32_t targetId=0, targetGeneration=0;
    Role role=Support;
    Decision decision=Decision::None, report=Decision::None;
    vec3_t lastSeen{};
};

struct Squad {
    uint32_t host=0, area=0, targetId=0, targetGeneration=0;
    int clock=-1, owner=-1, until=0, next=0;
    uint32_t id=0, generation=0, epoch=0;
};

Squad squads[KJA_NPC_SLOTS+2]{};

int jitter(uint32_t id, uint32_t salt, unsigned bound) {
    uint32_t x=(id^salt)*0x9e3779b9u;
    x^=x>>16;
    return int(x%bound);
}

bool enabled(const Slot& s) {
    return (k2.flags&Enabled) && (k2.flags&On) && (s.grant.k2_defense&0x08000000u) &&
        family(s.grant.k2_defense)!=Hk;
}

void clearAttack(Brain& brain, int now) {
    if (!brain.strongEnd) return;
    brain.report=Cancel;
    brain.reportUntil=now+280;
    brain.strongEnd=brain.rollGap=0;
    brain.pressed=false;
}

bool current(const Brain& b, unsigned seat, int now, uint32_t id, uint32_t generation) {
    return b.enabled && b.offeredTarget==int(seat) && b.targetId==id &&
        b.targetGeneration==generation && now>=b.offerAt && now-b.offerAt<=180;
}

Decision display(const Brain& b, int now) {
    return now<b.reportUntil ? b.report : b.decision;
}

float spacing(int i, const vec3_t p, float units) {
    float nearest=3.f;
    for (int n=0;n<int(KJA_NPC_SLOTS);++n) {
        const auto& other=slots[n];
        if (n==i || other.state!=KJA_NPC_JA_ACTIVE || !live(other) ||
            KJA_CompOpponents(slots[i].ent,other.ent)) continue;
        const float d=Distance(p,other.ent->currentOrigin)/units;
        nearest=std::min(nearest,d);
    }
    return nearest;
}

float positionScore(gentity_t* e, gentity_t* target, const vec3_t p, float units,
                    float next, float currentRange, float nearBand, float farBand,
                    const Style& profile, Role role, Act action, bool damaged,
                    bool visible, bool clear, float lateral, float spacing) {
    if (!visible) return 1.2f*lateral;
    const float rangeError=std::max(0.f,std::max(nearBand-next,next-farBand));
    const float facing=target->client->ps.viewangles[YAW]*float(M_PI)/180.f;
    const float px=(p[0]-target->currentOrigin[0])/units;
    const float py=(p[1]-target->currentOrigin[1])/units;
    const float aimDot=(std::cos(facing)*px+std::sin(facing)*py)/std::max(.1f,next);
    float cover=0.f;
    if (damaged || role==Flanker) {
        vec3_t eye,body;
        VectorCopy(target->currentOrigin,eye);
        eye[2]+=target->client->ps.viewheight;
        VectorCopy(p,body);
        body[2]+=e->client->ps.viewheight*.7f;
        trace_t wall{};
        gi.trace(&wall,eye,nullptr,nullptr,body,target->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
        if (!wall.startsolid && !wall.allsolid && wall.entityNum==ENTITYNUM_WORLD && wall.fraction<1.f)
            cover=damaged?5.f:1.f;
    }
    if (action==kja_droidlive::Retreat && damaged)
        return cover+2.2f*(next-currentRange)-.8f*std::max(0.f,aimDot)+.18f*spacing;
    const float cx=(e->currentOrigin[0]-target->currentOrigin[0])/units;
    const float cy=(e->currentOrigin[1]-target->currentOrigin[1])/units;
    const float delta=std::atan2(std::fabs(cx*py-cy*px),cx*px+cy*py);
    const float arc=std::min(1.f,delta/(25.f*float(M_PI)/180.f));
    const float flank=role==Flanker?2.7f+.12f*profile.flank:.9f;
    const float lossOfLos=role==Suppressor?3.5f:2.3f;
    return (clear?lossOfLos:0.f)+cover+flank*arc+.30f*lateral-1.15f*rangeError-
        1.5f*std::max(0.f,aimDot-.55f)+.65f*spacing;
}
}
