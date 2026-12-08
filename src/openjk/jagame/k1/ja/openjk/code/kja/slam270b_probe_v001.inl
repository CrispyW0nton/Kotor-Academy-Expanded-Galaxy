// Visual-only overhead probe. Same Force permit and mutex as the phase cue.
static float slam270b_clearance(gentity_t* e, float units) {
    using namespace kja_slam270b_wire;
    if (!e || !std::isfinite(units) || units <= 0.f) return -1.f;
    const float height = e->maxs[2] - e->mins[2];
    const float reach = probeMetres * units - height;
    if (!std::isfinite(reach) || height <= 0.f || reach <= 0.f) return -1.f;
    vec3_t start, end, mins, maxs;
    VectorCopy(e->currentOrigin,start);
    start[2] += e->maxs[2];
    VectorCopy(start,end);
    end[2] += reach;
    VectorSet(mins,e->mins[0],e->mins[1],0.f);
    VectorSet(maxs,e->maxs[0],e->maxs[1],0.f);
    trace_t tr{};
    gi.trace(&tr,start,mins,maxs,end,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    if (tr.startsolid || tr.allsolid || !std::isfinite(tr.fraction) ||
        tr.fraction < 0.f || tr.fraction > 1.f) return -1.f;
    return std::min(probeMetres,(height + reach * tr.fraction) / units);
}

static void slam270b_post_clearance(const kjfp::State& seen, float clearance) {
    using namespace kja_slam270b_wire;
    auto& channel = kjfp::channel();
    if (!channel.lock()) return;
    const auto& wire = *channel.p;
    const auto& e = victim.event;
    auto* view = forcevisible139::view(false);
    auto* slot = view ? &view->slots[e.serial % 8] : nullptr;
    if (slot && kjfp::fresh(wire) && wire.pid == seen.pid && wire.castrow == seen.castrow &&
        forcevisible139::matches(slot->permit,wire,e) &&
        slot->permit.generation == victim.generation && slot->permit.epoch == victim.epoch &&
        slot->sample.stage != FloorSample)
        slot->sample = {clearanceStage,GetTickCount(),{},{},clearance};
    channel.unlock();
}
