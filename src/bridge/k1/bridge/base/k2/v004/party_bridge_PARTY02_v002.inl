// Included after peer05 adapters. All native reads stay on the game thread.
void party02_clear_wire() {
    handoff.tx.request.reserved = 0;
    if (handoff.shared) handoff.publish(frame, host.yaw);
}
void party02_log(const char* mode, const char* why) {
    log("PARTY02 rebind from=%08x to=%08x mode=%s ms=%u hostiles_kept=%u feet_err_mm=%.1f attempt=%u epoch=%u gate=%d reason=%s",
        party02.from, party02.request.actor, mode, unsigned(GetTickCount64() - party02.started), party02.hostiles,
        1000.0 * party02.feet_error, party02.request.token, party02.request.epoch, int(party02.pending), why);
}
void party02_fallback(const char* why) {
    if (!party02.pending) return;
    party02.pending = false;
    party02_log("fallback", why);
    party02_clear_wire();
    control.active = false;
    control.need_sync = true;
    control.synced = false;
    control.motion.off();
    pose_stream.owner(false);
    release_visuals();
    release_camera();
    if (control.requested) peer05_on();
}
bool party02_same_area(uint32_t old, uint32_t next, uint32_t previous_area) {
    return party02_enabled && !handoff.enabled && handoff.actor.valid && host.player_valid &&
           handoff.actor.id == next && previous_area == handoff.actor.area &&
           kja_enemy::runtime.area == handoff.actor.area && kja_enemy::runtime.player == old;
}
bool party02_begin(uint32_t old, uint32_t next, uint32_t previous_area) {
    if (!party02_enabled || handoff.enabled || !handoff.shared || !control.active || !control.requested ||
        !control.synced || control.script_hold || control.resume_wait || peer05_attempt.pending || handoff.resuming ||
        handoff.off_pending || pose_stream.lease.epoch_due || !pose_stream.enabled || pose_stream.faulted ||
        !host.player_valid || host.gui || host.paused || !host.foreground || k2_scripted_scene ||
        control.combat_mode != KJA_COMBAT_ACTION || !handoff.actor.valid || handoff.actor.id != next ||
        previous_area != handoff.actor.area || kja_enemy::runtime.area != handoff.actor.area ||
        kja_enemy::runtime.player != old || !kja::finite(host.feet) || !std::isfinite(host.yaw) ||
        party02.expired(GetTickCount64()))
        return false;
    kja_ja_block j{};
    if (!shared || !kja::read(shared->ja, j) || !kja::valid_pose(j) ||
        !kja_party02::fresh(j.qpc, kja::now(), kja::frequency()) || !(j.flags & KJA_JA_RUNNING) ||
        (j.flags & (KJA_JA_DEAD | KJA_JA_FOLLOWING)))
        return false;
    if (party02.pending) party02_log("superseded", "new-leader");
    const unsigned kept = kja_party02::party_only(kja_enemy::runtime, next);
    {
        wchar_t rules[MAX_PATH];
        path(rules, L"kja_jump_rules.ini");
        handoff.invalidate();
        handoff.sample(rules);
    }
    gui03_preference.epoch = handoff.epoch;
    if (++handoff.tx.serial == 0) ++handoff.tx.serial;
    party02.begin(old, next, handoff.actor.area, handoff.epoch, handoff.tx.serial, frame, GetTickCount64(), output.qpc,
                  host.feet, host.yaw);
    party02.hostiles = kept;
    handoff.reverse_probe = true;
    pose_stream.owner(false, false);
    release_visuals();
    release_camera();
    pose_stream.cache.history = {};
    pose_stream.solved_frame = 0xffffffffu;
    // No stale camera/position interpolation may be reused by Authority.
    control.motion.last_good_at = 0;
    control.motion.was_air = false;
    party02_log("pending", "new-leader");
    return true;
}
void party02_poll(const kja_ja_block* j) {
    if (!party02.pending) return;
    const auto& r = party02.request;
    if (party02.expired(GetTickCount64())) {
        party02_fallback("deadline-500ms");
        return;
    }
    if (!control.requested || !control.active || handoff.enabled || host.gui || host.paused || host.scripted_reason ||
        !host.foreground || !host.player_valid || !handoff.actor.valid || handoff.actor.id != r.actor ||
        handoff.actor.area != r.area || handoff.epoch != r.epoch || pose_stream.lease.epoch_due ||
        peer05_attempt.pending || peer05_reset_needed) {
        party02_fallback("lifecycle-or-epoch");
        return;
    }
    party02.request.target = host.feet;
    party02.request.yaw = host.yaw;
    party02.revision = polled_equipment.revision;
    kja_handoff::Status ack{};
    if (!j || !handoff.shared || !kja::read(handoff.shared->ja, ack) ||
        !party02.ack(ack, *j, kja::now(), kja::frequency()) || !kja::valid_pose(*j))
        return;
    // Read-only qualification: never make native sampling or a temporary lease proof of ownership. Only commit the
    // lease after exact ack + coherent pose.
    if (!pose_stream.open() || !kja_pose::header(*pose_stream.shared)) return;
    kja_pose_block_v2 packet{};
    kja_pose_resume::Echo echo{};
    if (!pose_stream.read_player(packet, echo) ||
        !kja_pose_resume::bound(echo, r.actor, party02.barrier, packet.qpc, kja::now(), kja::frequency()))
        return;
    if (kja_pose::validate(packet, *j, kja::now(), kja::frequency(), kja_pose::schema_id,
                           kja_pose::form01_expected(packet.source_asset_crc),
                           kja_pose::source_count) != kja_pose::Reject::ok)
        return;
    auto lease = pose_stream.lease;
    lease.ownership(true, party02.barrier, false);
    if (lease.accept(packet) != kja_pose::Reject::ok) return;
    pose_stream.lease = lease;
    party02.pending = false;
    party02_log("continuous", "matching-ack-pose");
    party02_clear_wire();
}
void party02_publish() {
    if (!party02.pending || !handoff.shared) return;
    auto r = party02.request;
    r.frame = frame;
    r.qpc = output.qpc;
    r.enabled = 1;
    kja::write(handoff.shared->k2, r);
}
bool party02_writes_allowed() {
    // The engine can change the leader in the middle of a frame (a death); the old body's place never goes to the new
    // one.
    if (party02_enabled && party02.pending) return false;
    // A native party change can occur between KjaFrame and pre-render/cull/skin. Do not write cached roots onto that
    // actor before KjaFrame starts its bind.
    __try {
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
        void* server = app ? *reinterpret_cast<void**>(app + 8) : nullptr;
        return server && reinterpret_cast<uint32_t(__thiscall*)(void*)>(0x51c8f0)(server) == polled_equipment.player_id;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
