// Included inside kja_enemy::Runtime. Only the game thread owns the named run.
struct Slam270bBody {
    int slot = -1;
    std::uint32_t area = 0;
    kja_slamrig242::Cast key{};
    uintptr_t gob = 0, model = 0;
    const kja_slamrig242::Rig* rig = nullptr;
    const kja_slamrig242::Variant* variant = nullptr;
    const char* playing = nullptr;
    kja_slam270b::native::Run run{};
    uint32_t renderFrame = ~0u;
    float z = 0.f, peerShare = 0.f;
    uint64_t entered = 0;
    bool waitingForClearance = false;
    kja_slamrig242::Pose lastPose{};
};
Slam270bBody slam270b_body;
bool slam270b_enabled = false, slam270b_inherited = false;
bool slam270b_action_inherited = false;

void slam270b_finish(bool stop) {
    auto& body = slam270b_body;
    if (body.slot < 0) return;
    const auto& r = slot[body.slot];
    if (stop && live() && !nat::faulted && !in.loading && body.area == area &&
        r.grant.object_id == body.key.object && r.grant.generation == body.key.generation &&
        r.grant.owner_epoch == body.key.ownerEpoch && r.gob == body.gob) {
        const auto actor = nat::creature(body.key.object);
        if (actor && actor == r.identity02 && nat::gob_of(nat::client_creature(actor)) == body.gob)
            body.run.stop(body.gob);
    }
    body = {};
}

bool slam270b_bound(int i) const {
    const auto& body = slam270b_body;
    return i == body.slot && body.playing && kja_slam270b::lease.active(body.key);
}

bool slam270b_render(int i, uintptr_t gob, uint32_t frame, bool blocked) {
    using namespace kja_slam270b;
    if (!slam270b_enabled) return false;
    auto& r = slot[i];
    auto& body = slam270b_body;
    if (r.grant.object_id != lease.track.owner.object && body.slot != i) return false;
    const Cast key{r.grant.object_id, r.grant.generation, r.grant.owner_epoch, lease.track.owner.serial};
    char name[33]{};
    const auto fail = [&](const char* why) {
        if (log && lease.active(key))
            log("EGTEST01_v002 SLAM270B fallback cast=%u target=%08x gen=%u owner=%u reason=%s model=%s state=%u echo=%d inherited=%d clearance_m=%.3f clearance_age_ms=%u",
                key.serial,key.object,key.generation,key.ownerEpoch,why,name[0]?name:"unread",
                unsigned(owner.slot[i].state),int(r.active_echo),int(slam270b_action_inherited),
                double(headroom),clearanceStamp?unsigned(GetTickCount()-clearanceStamp):~0u);
        lease.retired = true;
        slam270b_finish(true);
        return false;
    };
    if (!lease.active(key)) {
        if (body.slot == i) slam270b_finish(true);
        return false;
    }
    const auto& grant = owner.slot[i];
    if (blocked || kja_e09::native_round(r.grant) || (dominion_render_owner && dominion_render_owner(i)) ||
        !in.requested || !in.action || !in.focus || in.loading || in.scripted ||
        in.gui || in.paused || !peer_fresh || !r.active_echo || r.grant.hp <= 0 ||
        grant.state != KJA_NPC_OWNED || grant.object_id != key.object ||
        grant.generation != key.generation || grant.owner_epoch != key.ownerEpoch ||
        r.status.object_id != key.object || r.status.generation != key.generation ||
        r.status.owner_epoch != key.ownerEpoch || !kja_cb::finite(r.status.feet))
        return fail("owner_or_context");
    if (body.slot >= 0 && (!body.key.matches(key) || body.gob != gob || body.slot != i))
        return fail("gob_or_generation_changed");

    const bool afterFloor = lease.track.floorSeconds >= 0.f;
    if (afterFloor && lease.time(GetTickCount64()) - lease.track.floorSeconds > 3.f)
        return fail("post_contact_timeout");
    if (!afterFloor && (!clearanceStamp || GetTickCount() - clearanceStamp > kja_slam270b_wire::clearanceLifeMs)) {
        if (body.slot < 0 || body.waitingForClearance) return false;  // allow the first paired clearance sample to arrive
        return fail("clearance_expired");
    }

    uintptr_t model = 0;
    float scale = 0.f;

    if (!native::body(gob, model, name, scale) || std::fabs(scale - 1.f) > .001f)
        return fail("gob_binding_or_scale");

    if (body.rig && (body.model != model || _stricmp(name,body.rig->model)))
        return fail("render_model_changed");
    const auto* rig = body.rig;
    const auto* variant = body.variant;
    if (!rig) {
        rig = actionProfile(name, slam270b_k1);
        // Both leaves have the same verified parent and net scale as PMBOM. Floor curves differ.
        if (!rig && (!_stricmp(name,"n_sithsoldier") || !_stricmp(name,"n_mandalorian"))) {
            static const auto armour = [] {
                std::array<Rig,2> result{};
                const Rig* donor = profile("pmbom", slam270b_k1);
                if (donor) {
                    result[0] = result[1] = *donor;
                    result[0].model="n_sithsoldier"; result[1].model="n_mandalorian";
                }
                return result;
            }();
            for (const auto& candidate : armour)
                if (candidate.model && !_stricmp(candidate.model,name)) rig=&candidate;
        }
        if (!rig || (!slam270b_action_inherited && _stricmp(rig->model, rig->provider)))
            return fail("receiver_or_inherited_clearance");
        const auto* receiver = kja_slam294::selection.find(slam270b_k1, rig->model, rig->provider, slam270b_action_inherited);
        if (!receiver) return fail("receiver_not_approved");
        variant = choose(*rig, headroom);
        if (!variant) return fail("no_safe_variant");
        const Clip required[] = {variant->lift, variant->hold, variant->slam, rig->down};
        for (const auto& clip : required)
            if (!native::find(gob, model, clip) || !footRow(rig->model, clip.name))
                return fail("incomplete_phase_binding");
        if (!(receiver->parent ? kja_slam294::verify_effective_chain(*receiver)
                               : kja_slam294::verify_effective_pair(*receiver)))
            return fail("receiver_pair_unverified");
        if (afterFloor) return fail("late_first_binding");
        body.waitingForClearance = GetTickCount() - clearanceStamp > kja_slam270b_wire::clearanceLifeMs;
        body.slot = i;
        body.key = key;
        body.area = area;
        body.gob = gob;
        body.model = model;
        body.rig = rig;
        body.variant = variant;
    }
    if (body.waitingForClearance) {
        if (afterFloor) return fail("floor_before_fresh_clearance");
        if (GetTickCount() - clearanceStamp > kja_slam270b_wire::clearanceLifeMs) return false;
        body.waitingForClearance = false;
    }
    if (!afterFloor && !admits(*rig, *variant, headroom)) return fail("ceiling_changed");

    const float dx = r.feet.x - r.status.feet.x, dy = r.feet.y - r.status.feet.y;
    const float dz = r.feet.z - r.status.feet.z;
    if (!kja_cb::finite(r.feet) || dx*dx + dy*dy + dz*dz > .01f)
        return fail("swept_feet_uncommitted");
    const auto now = GetTickCount64();
    auto pose = lease.evaluate(*rig, *variant, key, now);
    const float recovery = lease.time(now) - lease.track.enteredSeconds;
    const bool handback = lease.track.phase == Phase::recover &&
        (!valid(rig->recover) || !footRow(rig->model,rig->recover.name));
    if (handback && afterFloor && recovery >= 0.f && recovery < .1f && body.playing)
        pose = body.lastPose; // blend from the exact displayed follow-through/down sample into stock get-up
    if (!valid(pose.clip)) return fail("stock_recovery_or_invalid_pose");
    const auto* envelope = footRow(rig->model, pose.clip.name);
    if (!envelope || !renderZ(body.z, r.status.feet.z, rig->inheritedScale,
                             envelope->keys, envelope->count, pose))
        return fail("foot_envelope_missing_or_invalid");
    if (!handback && lease.track.phase == Phase::recover && pose.cursor >= pose.clip.seconds)
        return fail("recovery_complete");

    if (body.playing != pose.clip.name) {
        const auto clip = native::find(gob, model, pose.clip);
        if (!clip) return fail("exact_clip_missing");
        body.run.stop(gob);
        r.pose.cache.restore();
        kja_npc_arms::Native arms{gob, &r.pose.cache};
        r.arms.release(arms);
        stop_native_clip(i,gob);
        if (!body.run.start(gob, model, clip, pose, 0.f)) return fail("named_run_refused");
        body.playing = pose.clip.name;
        if (log) log("EGTEST01_v002 SLAM270B pose cast=%u target=%08x gen=%u owner=%u model=%s clip=%s cursor=%.3f render_z=%.3f swept_z=%.3f",
            key.serial,key.object,key.generation,key.ownerEpoch,name,pose.clip.name,
            double(pose.cursor),double(body.z),double(r.status.feet.z));
    }
    if (!body.run.seek(gob, pose.cursor, pose.clip.seconds)) return fail("named_run_lost");
    if (!body.entered) body.entered = now;
    const float u = handback ? recovery * 10.f : 1.f - std::min(1.f, float(now-body.entered)/100.f);
    if (body.peerShare>0.f && u<=0.f) r.pose.cache.restore();
    body.peerShare = u*u*(3.f-2.f*u);
    body.lastPose = pose;
    body.renderFrame = frame;
    return true;
}

kja_vec3 slam270b_gob_feet(int i, uintptr_t gob, uint32_t renderFrame) const {
    auto feet = slot[i].feet;
    const auto& body = slam270b_body;
    if (slam270b_bound(i) && body.gob == gob && body.renderFrame == renderFrame)
        feet.z = body.z + (feet.z-body.z)*(slot[i].pose.ready ? body.peerShare : 0.f);
    return feet;
}
