// Included by JA185 after its DROIDLIVE53 state and original fire budget.
namespace ai53 {
bool contender(int i, unsigned seat, const Squad& squad, int now) {
    const auto& s=slots[i];
    const auto& m=motion[i];
    return liveGlue(i) && live(s) && !s.held && !s.frozen && enabled(s) &&
        m.id==s.id && m.epoch==s.epoch && m.generation==s.generation &&
        current(m.ai,seat,now,squad.targetId,squad.targetGeneration);
}

Role coordinate(int i, unsigned seat, int now, uint32_t target, uint32_t generation) {
    if (!seat || seat>=sizeof(squads)/sizeof(*squads)) return Support;
    auto& squad=squads[seat];
    if (squad.host!=k2.host_epoch || squad.area!=k2.area_id || now<squad.clock ||
        squad.targetId!=target || squad.targetGeneration!=generation) {
        squad={};
        squad.host=k2.host_epoch;
        squad.area=k2.area_id;
        squad.targetId=target;
        squad.targetGeneration=generation;
        squad.next=now+160;
    }
    squad.clock=now;
    if (squad.owner>=0) {
        const auto& owner=slots[squad.owner];
        if (!contender(squad.owner,seat,squad,now) || !motion[squad.owner].ai.eligible ||
            owner.id!=squad.id || owner.generation!=squad.generation || owner.epoch!=squad.epoch ||
            now>=squad.until) {
            squad.owner=-1;
            squad.next=now+280;
        }
    }
    // A nearby eligible droid can interrupt an ordinary ranged
    // reservation. A committed tell or close contact keeps its single owner.
    if(squad.owner>=0 && (k2.flags&0x8000u)){
        auto& brain=motion[squad.owner].ai;
        if(brain.closeCandidate)brain.close=true;
        if(!brain.closeCandidate && !brain.protectedBeat){
            for(int n=0;n<int(KJA_NPC_SLOTS);++n){
                const auto& candidate=motion[n].ai;
                if(contender(n,seat,squad,now) && candidate.eligible && candidate.closeCandidate){
                    squad.owner=-1;
                    squad.next=now;
                    break;
                }
            }
        }
    }
    int best=-1, wait=-1, flanker=-1;
    unsigned flankRank=0, members=0;
    if (squad.owner<0 && now>=squad.next) {
        for (int n=0;n<int(KJA_NPC_SLOTS);++n) {
            const auto& b=motion[n].ai;
            if (!contender(n,seat,squad,now) || !b.eligible) continue;
            const int rating=std::clamp((now-b.lastWon)/30,0,260)+int(b.rank)+
                (b.closeCandidate?400:0); // Rank eligible close seats ahead of distant fire.
            if (rating<=wait) continue;
            best=n;
            wait=rating;
        }
        if (best>=0) {
            const auto& owner=slots[best];
            squad.owner=best;
            squad.id=owner.id;
            squad.generation=owner.generation;
            squad.epoch=owner.epoch;
            squad.until=now+2450;
            motion[best].ai.lastWon=now;
            motion[best].ai.close=(k2.flags&0x8000u)?motion[best].ai.closeCandidate:
                motion[best].ai.rank>=100;
        }
    }
    for (int n=0;n<int(KJA_NPC_SLOTS);++n) {
        const auto& b=motion[n].ai;
        if (!contender(n,seat,squad,now)) continue;
        ++members;
        if (n==squad.owner || !b.canFlank || b.flankRank<=flankRank) continue;
        flanker=n;
        flankRank=b.flankRank;
    }
    if (squad.owner==i) return motion[i].ai.close?Closer:Suppressor;
    return members>=2 && flanker==i?Flanker:Support;
}

void yieldAttack(int i, const Brain& b, int now) {
    if (b.offeredTarget<=0 || b.offeredTarget>=int(sizeof(squads)/sizeof(*squads))) return;
    auto& squad=squads[b.offeredTarget];
    if (squad.owner==i) squad.until=std::min(squad.until,now+100);
}

bool hasAttack(const Brain& b) {
    return b.role==Closer || b.role==Suppressor;
}
}

// "The droid's shots are not working when it does rapid fire." NPC_Think
// runs every 50 ms, the behaviour think (m.lastThink) every 100 ms; the replay frames in between asked modeRequest, got -2 and
// dropped the NPCMODES power request, so every think restarted the tell (cue spam, no bolt). Host flag 0x80 accepts frames
// up to 150 ms after the last behaviour think. Log: "DROIDCUE0210 kept|refused id=.. age_ms=.. why=.." (1/s per droid).
constexpr uint32_t Cue0210=0x80u;
int cue0210LogAt[KJA_NPC_SLOTS]{};
bool cue0210Fresh(int i,int lastThink) {
    if (lastThink==level.time) return true;
    const int age=level.time-lastThink;
    const bool on=(k2.flags&Cue0210)!=0;
    const bool kept=on && age>0 && age<=150;
    if (i>=0 && i<int(KJA_NPC_SLOTS) && (level.time>=cue0210LogAt[i] || cue0210LogAt[i]-level.time>1000)) {
        cue0210LogAt[i]=level.time+1000;
        gi.Printf("DROIDCUE0210 %s id=%08x age_ms=%d why=%s\n",kept?"kept":"refused",slots[i].id,age,
                  kept?"between_behaviour_thinks":!on?"off":"stale");
    }
    return kept;
}

int modeRequest(gentity_t* e) {
    const int i=slotIndex(e);
    if (i<0 || !ai53::enabled(slots[i])) return -1;
    const auto& s=slots[i];
    const auto& m=motion[i];
    if (!m.ai.enabled || m.id!=s.id || m.generation!=s.generation || m.epoch!=s.epoch ||
        !cue0210Fresh(i,m.lastThink) || !liveGlue(i)) return -2;
    // droid0210 age is necessary, not sufficient, for positive replay.
    if((k2.reserved[3]&0x20000000u) && m.lastThink!=level.time && m.ai.mode>=0) {
        uint32_t id=0,generation=0;
        auto* foe=e->enemy;
        const bool ok=!s.frozen && !s.held && e->health>0 && foe && foe->inuse && foe->client && foe->health>0 &&
            foe->s.number==m.target && KJA_CompOpponents(e,foe) && KJA_StealthAllows(e,foe) &&
            KJA_CompIdentity(foe,id,generation) &&
            id==m.ai.targetId && generation==m.ai.targetGeneration;
        static int at[KJA_NPC_SLOTS][2]{};
        auto& next=at[i][ok?0:1];
        if(level.time>=next || next-level.time>1000) {
            gi.Printf("DROIDFAM53 replay id=%08x mode=%d why=%s\n",s.id,m.ai.mode,ok?"same_target":"lost_target_or_hold");
            next=level.time+1000;
        }
        if(!ok)return -2;
    }
    return m.ai.mode;
}

void confirmShot(gentity_t* e) {
    const int i=slotIndex(e);
    if (i<0 || modeRequest(e)<0) return;
    auto& m=motion[i];
    auto& b=m.ai;
    if (!b.strongEnd || !b.pressed) return;
    const int now=level.time;
    if (auto* rate=budget(slots[i],now)) rate->nextRoll=now+b.rollGap;
    b.strongEnd=b.rollGap=0;
    b.pressed=false;
    b.protectedBeat=false;
    if(m.anim53){
        if(!b.strongMode)b.plantedDone=true;
        m.recoveryUntil=now+300;
    }
    auto& ticket=glue[i].fs;
    ticket.ticket=true;
    ticket.since=now;
    ticket.target=m.target;
    m.pulses[kja_droidlive::Burst]=now+220;
    b.report=ai53::Decision::Release;
    b.reportUntil=now+260;
    m.nextBurst=std::max(m.nextBurst,now+950);
    ai53::yieldAttack(i,b,now);
}

void aiStatus(int i, kja_npc_status& st) {
    const auto& s=slots[i];
    const auto& m=motion[i];
    if (!m.ai.enabled || !ai53::enabled(s) || !liveGlue(i) || m.id!=s.id ||
        m.generation!=s.generation || m.epoch!=s.epoch ||
        level.time<m.lastThink || level.time-m.lastThink>180 ||
        s.held || s.frozen || !m.tactical) return;
    const auto action=ai53::display(m.ai,level.time);
    if (action==ai53::Decision::None) return;
    st.reserved[2]|=kja_droidai53::decisionByte(action,m.ai.score)<<kja_droidai53::DecisionShift;
    st.flags|=uint32_t(m.ai.role)<<kja_droidai53::RoleShift;
}
