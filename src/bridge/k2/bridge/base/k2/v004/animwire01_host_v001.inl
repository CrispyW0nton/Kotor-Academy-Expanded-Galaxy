// Included as members of the K2 enemy runtime. All Gob reads use its existing gate.
kja_animwire01::Rig animwire_rig(uintptr_t gob) {
    using namespace kja_animwire01;
    if (!gob) return Rig::none;
    __try {
        const auto model = kja_droid_native::at<uintptr_t>(gob, 0x84);
        if (!model) return Rig::none;
        using Find = uintptr_t (__cdecl *)(uintptr_t, const char*);
        const auto find = reinterpret_cast<Find>(KJA_DROID01_ADDRESS(0x4dcf50));
        const auto exact = [&](const char* name) {
            const auto clip = find(model, name);
            return clip && !_stricmp(reinterpret_cast<const char*>(clip + 8), name);
        };
        const auto body=reinterpret_cast<const char*>(model+8);
        if ((!_strnicmp(body,"p_hk47",32) || !_strnicmp(body,hkcombat187::model,32)) &&
            exact("kja_hk_bash") && exact("g1z1") && exact("kja_hk_rolll") &&
            exact("kja_hk_rollr") && exact("kja_hk_rollb") && exact("kja_hk_wrist")) return Rig::hk;
        return Rig::none;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return Rig::none;
    }
}

bool animwire_slam(int i, uintptr_t gob, bool hold) {
    using namespace kja_animwire01;
    auto& r = slot[i];
    if (hold) return r.slamPose != Slam::none;
    const auto family = rig(r.grant.flags);
    const auto wanted = slamPose(r.status.flags);
    const auto* const info = r.animwire02Row ? &kja_animwire02::models[r.animwire02Row] : nullptr;
    const unsigned serial = r.status.reason;
    const auto* const name = info && info->hitMs[0] > 0 ? clip(family, wanted) : nullptr;
    const bool allowed = live_slot02(r.grant.object_id) == i &&
        name && serial && serial <= kja_animwire02::maxSerial &&
        r.grant.hp > 0 && !r.cast.active &&
        r.status.generation == r.grant.generation && r.status.owner_epoch == r.grant.owner_epoch;
    if (!allowed) {
        if (r.slamPose != Slam::none) stop_native_clip(i, gob);
        r.slamPose = Slam::none;
        r.animwire02Hit=false;r.animwire02Serial=0;
        r.grant.flags &= ~(slamReady | slamRecovery);
        return false;
    }
    const unsigned phase = unsigned(wanted) - 1;
    if (r.slamPose == wanted && r.animwire02Serial == serial &&
        (r.grant.flags & (slamReady | slamRecovery))) {
        if (phase < 4 && !r.animwire02Hit && animwire02CrossedHit(gob, r.native_clip, info->hitMs[phase])) {
            r.animwire02Hit = true;
            if (log) log("ANIMWIRE02 host_hit id=%08x gen=%u epoch=%u marker_ms=%d",
                r.grant.object_id, r.grant.generation, r.grant.owner_epoch, info->hitMs[phase]);
        }
        return true;
    }
    r.animwire02Hit=false;r.animwire02Serial=0;
    r.slamPose = Slam::none;
    r.grant.flags &= ~(slamReady | slamRecovery);
    r.pose.cache.restore();
    kja_npc_arms::Native arms{gob, &r.pose.cache};
    r.arms.release(arms);
    const unsigned duration = phase < 4 ? unsigned(info->lengthMs[phase]) : 0u;
    if (!kja_droid_native::play(gob, name, duration, ms(), r.native_clip)) return false;
    r.animwire02Serial=serial;
    r.slamPose = wanted;
    r.grant.flags |= wanted == Slam::getup ? slamRecovery : slamReady;
    r.native_firing = false;
    ++native_anim_plays;
    if (log) log("ANIMWIRE01 slam_pose id=%08x gen=%u epoch=%u clip=%s",
        r.grant.object_id, r.grant.generation, r.grant.owner_epoch, name);
    return true;
}
