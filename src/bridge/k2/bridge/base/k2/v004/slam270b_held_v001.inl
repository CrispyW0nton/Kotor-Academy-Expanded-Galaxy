// Included by SLAMHELD242. These observations never drive settlement.
inline kja_slamrig242::Cast visual_key() {
    const auto& c = control;
    return {c.target, c.generation, c.owner, c.id};
}

inline void finish_visual() {
    kja_slam270b::lease.retired = true;
    kja_slam270b::headroom = -1.f;
    kja_slam270b::clearanceStamp = 0;
    kja_enemy::runtime.slam270b_finish(true);
}

inline void visual_clearance(const kjfp::State& wire) {
    using namespace kja_slam270b_wire;
    if (!kja_enemy::runtime.slam270b_enabled || !kja_slam270b::lease.active(visual_key()) ||
        kja_slam270b::lease.track.floorSeconds >= 0.f)
        return;
    const auto& c = control;
    auto& channel = kjfp::channel();
    if (!channel.lock()) return;
    const auto& current = *channel.p;
    const auto* view = forcevisible139::view(false);
    if (view && kjfp::fresh(current) && current.pid == wire.pid && current.area == c.area &&
        current.player == c.caster && current.cast == c.id && current.castrow == c.row) {
        const auto& v = view->slots[c.request % 8];
        const kjfp::Event start{c.request, c.area, c.caster, c.target, kjfp::slam, marker(c.id, c.row), Start, c.id};
        const auto& s = v.sample;
        if (forcevisible139::matches(v.permit, current, start) && v.permit.generation == c.generation &&
            v.permit.epoch == c.epoch && s.stage == clearanceStage && GetTickCount() - s.stamp <= clearanceLifeMs) {
            kja_slam270b::headroom = std::isfinite(s.size) && s.size >= 0.f && s.size <= probeMetres ? s.size : -1.f;
            kja_slam270b::clearanceStamp = s.stamp;
        }
    }
    channel.unlock();
}

inline void visual_cue(const kjfp::Event& event) {
    using kja_slamrig242::PeerCue;
    if (!kja_enemy::runtime.slam270b_enabled || control.cast.step < Cast::Held || event.phase < LiftPose ||
        event.phase > GetUpPose)
        return;
    kja_slam270b::lease.cue(PeerCue(event.phase), visual_key(), event.serial, GetTickCount64());
}
