// Included in kja_paid_throw. The stock trace and flight still run normally.
namespace contact = sabercontact147;
contact::Channel contact_channel;
contact::Stream sweep_stream{};
contact::Pose last_pose[contact::blades]{};
int last_tick[contact::blades]{};
bool closed_sweep=false;
uint32_t published_head=0;
unsigned jetfix50_gap=0, jetfix50_obstructed=0;

void reset_sweeps() {
    sweep_stream={};
    published_head=0;
    jetfix50_gap=jetfix50_obstructed=0;
    for (unsigned i=0;i<contact::blades;++i) {
        last_pose[i]={};
        last_tick[i]=-1;
    }
    closed_sweep=false;
}

void sweep_pose(gentity_t* self, unsigned blade, const float* root, const float* tip, bool clear, bool cut) {
    const auto now=GetTickCount64();
    if (!grant.rank || !flying || closed_sweep || !self || self->s.number || !self->client ||
        blade>=contact::blades || !echo.outbound || echo.terminal!=End::none || grant.stop ||
        !CastGuardEligible(self) || CastGuardInterrupted(self) || grant.token!=echo.token ||
        grant.host!=echo.host || now>=grant.expires || !fresh(grant.stamp,now) ||
        !(std::isfinite(units)&&units>0.f)) return;
    const auto& ps=self->client->ps;
    const int n=ps.saberEntityNum;
    if (!ps.saberInFlight || ps.saberEntityState!=SES_LEAVING || n<=0 || n>=ENTITYNUM_WORLD ||
        !g_entities[n].inuse || g_entities[n].owner!=self || g_entities[n].s.pos.trType!=TR_LINEAR)
        return;
    auto& prior=last_pose[blade];
    auto& tick=last_tick[blade];
    if (!clear) { ++jetfix50_obstructed; prior={}; return; }
    if (tick==level.time) return;
    tick=level.time;
    const auto epoch=KJA_CombatHostEpoch();
    uint32_t session=0, unused=0;
    KJA_StealthContactFence(session,unused);
    const contact::Scope scope{grant.host,grant.token,grant.player,grant.area,grant.item,epoch,session};
    if (!epoch||!session||!contact_channel.open(scope.host,false)) { prior={}; return; }
    if (!sweep_stream.scope.token) sweep_stream.scope=scope;
    if (!contact::same_scope(scope,sweep_stream.scope)) { closed_sweep=true; return; }

    // A held-hand or old-map muzzle sample cannot bridge the launch boundary.
    if (Distance(root,g_entities[n].currentOrigin)>units*1.2f) {
        ++jetfix50_gap;
        prior={};
        return;
    }
    LARGE_INTEGER qpc{}, frequency{};
    if (!QueryPerformanceCounter(&qpc)||!QueryPerformanceFrequency(&frequency)) return;
    const auto a=point(root), b=point(tip);
    const contact::Pose pose{{a.x,a.y,a.z},{b.x,b.y,b.z},uint64_t(qpc.QuadPart)};
    const contact::Span span{prior,pose,sweep_stream.head+1,blade|(cut?contact::cut_allowed:0u)};
    prior=pose;
    if (!contact::valid(span,1,pose.qpc,uint64_t(frequency.QuadPart))) {
        if(span.from.qpc)++jetfix50_gap;
        return;
    }
    sweep_stream.spans[sweep_stream.head%contact::slots]=span;
    sweep_stream.head=span.ordinal;
    if (span.ordinal==1)
        gi.Printf("SABERCONTACT147 sweep token=%u epoch=%u session=%u saber=%d qpc=%llu blade=%u\n",
            scope.token,epoch,session,n,static_cast<unsigned long long>(pose.qpc),blade);
}

void flush_sweeps() {
    if (closed_sweep||!echo.outbound||echo.terminal!=End::none||!contact_channel.slot||
        published_head==sweep_stream.head) return;
    publish(*contact_channel.slot,sweep_stream);
    published_head=sweep_stream.head;
}
