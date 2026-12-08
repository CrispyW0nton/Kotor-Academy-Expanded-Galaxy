// Included after bridge runtime definitions. Read-only observations at the end of the real KjaFrame path; absent the
// exact supervisor environment it is inert.
static uint32_t ua12_completed_frame = 0;
static void ua12_observe(uint32_t before) {
    namespace uf = kja_ua_frame;
    uf::configure(game_thread);
    if (!uf::active()) return;
    uf::Record r{};
    r.game_thread = game_thread;
    r.frame = frame;
    r.qpc = kja::now();
    if (GetCurrentThreadId() != game_thread) {
        r.fatal = uf::WrongThread;
        uf::publish(r);
        return;
    }
    __try {
        if (failed) r.fatal |= uf::InitFailed;
        if (pose_stream.faulted) r.fatal |= uf::PoseFault;
        if (classic_fault) r.fatal |= uf::ClassicFault;
        if (vfx01.faulted) r.fatal |= uf::VfxFault;
        if (frame != before && ua12_completed_frame == frame) r.observed |= uf::Completed;
        if (initialized && !failed && owner) r.observed |= uf::WriterOwned;
        if (native_enabled) r.observed |= uf::NativeEnabled;
        if (handoff.enabled && handoff.qualified) r.observed |= uf::HandoffQualified;
        if (InterlockedCompareExchange(&raw_ready, 0, 0)) r.observed |= uf::RawInputReady;
        if (input01.valid) r.observed |= uf::InputTableValid;
        // Preserve profile1 exported observations exactly; profile2 observes the existing native polling path.
        if (uf::identity.profile == 2)
            r.observed |= uf::polling_witness(raw_input_requested, InterlockedCompareExchange(&raw_ready, 0, 0) != 0,
                                              raw_thread != nullptr, GetCurrentThreadId() == game_thread, input01.valid,
                                              frame, ua12_poll_completed_frame, ua12_poll_foreground);
        if (pose_stream.enabled && !pose_stream.faulted) r.observed |= uf::PoseEnabled;
        if (!peer05_worker.cfg.autorestart) r.observed |= uf::AutoRestartOff;
        const auto& p = peer05_snapshot.process;
        if (p.pid && p.created && p.valid && p.alive && !p.unknown && !peer05_snapshot.failed &&
            !peer05_snapshot.restarting)
            r.observed |= uf::PeerIdentified;
        r.peer_pid = p.pid;
        r.peer_created = p.created;
        r.peer_generation = peer05_snapshot.generation;
        if (shared && kja::header(*shared)) {
            r.observed |= uf::MappingValid;
            r.protocol = shared->version;
            r.shared_size = shared->total_size;
            kja_ja_block j{};
            kja_k2_block k{};
            if (kja::read(shared->ja, j)) {
                r.peer_qpc = j.qpc;
                const auto freq = kja::frequency();
                if (j.frame && (j.flags & KJA_JA_RUNNING) && freq && j.qpc && j.qpc <= r.qpc &&
                    kja::age_ms(j.qpc, r.qpc, freq) <= KJA_STALE_MS)
                    r.observed |= uf::PeerFresh;
            }
            if (kja::read(shared->k2, k) && k.frame == frame && k.frame == output.frame && k.qpc && k.qpc == output.qpc)
                r.observed |= uf::BlockPublished;
        }
        std::memcpy(r.module, output.module_name, sizeof r.module);
        r.module[sizeof r.module - 1] = 0;
        r.module_epoch = module_rt.epoch;
        r.player_id = polled_equipment.player_id;
        if (host.player_valid && r.player_id != KJA_ITEM_NONE) r.observed |= uf::PlayerValid;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        r.fatal |= uf::ObserverFault;
    }
    uf::publish(r);
}
