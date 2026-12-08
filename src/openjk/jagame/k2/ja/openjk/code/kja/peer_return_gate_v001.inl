namespace {
namespace recovery = kja_grip::dominion_return;
recovery::Episode dominionReturn[kja_grip::Slots];

bool returnRootClear(gentity_t* ent) {
    const auto& origin=ent->client->ps.origin;
    for (float value : origin) if (!std::isfinite(value)) return false;
    trace_t atRoot{};
    gi.trace(&atRoot,origin,ent->mins,ent->maxs,origin,ent->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    return !atRoot.startsolid && !atRoot.allsolid && atRoot.fraction==1.f;
}

void resumeDominion(kja_grip_body::State& s,gentity_t* ent,const kja_grip_body::Aim& yaw,int sim) {
    // Keep the original revision and started time. Rebase at the last swept body position.
    s.hold.phase=kja_grip::Holding;
    s.hold.reason=kja_grip::None;
    s.lastTime=sim;
    s.touched=true;
    s.throwing=false;
    s.fallVelocity=0;
    s.throwXY[0]=s.throwXY[1]=0;
    VectorClear(s.motion);
    const auto& root=ent->client->ps.origin;
    const float head[3]={root[0],root[1],root[2]+s.headOffset};
    VectorCopy(head,s.aimPoint);
}
}
