// Supersedes handoff_bridge_VERT05a_v001.inl in the bridge (never include both). Included in the bridge namespace after
// GUI03; native work stays on the game thread. Same peer05_* symbols, so GUI03, PARTY02, MODCOV01. Adds, behind [peer]
// handoff02=1.
//  - the stall-aware reverse ack window (Runtime::stall_aware, handoff_ack_HANDOFF02_v001.h): one long K2 frame can no
//    longer complete the hand-off before JA could answer.
//  - attempt-scoped capability that names WHY it failed: "echoed but stale" (timing, sidecar-stale) is no longer
//    reported as a missing/old peer (incompatible-sidecar).
//  - bounded reconnects with exponential backoff while the JA heartbeat stays healthy, before any fallback.
//  - fallback classes with honest messages ("not running" only when JA is not running) and peer-lost only for a peer
//    that is actually gone or incompatible.
//  - automatic Live re-request once the peer has been healthy again for a while (bounded per epoch); F10 still works.
kja_peer05::Worker peer05_worker;
kja_peer05::Attempt peer05_attempt;
kja_peer05::Snapshot peer05_snapshot;
kja_peer05::State peer05_state = kja_peer05::State::stale;
uint32_t peer05_generation = 0, peer05_pid = 0, peer05_last_frame = 0;
uint32_t peer05_logged_pid = ~0u;
kja_peer05::Source peer05_logged_source = kja_peer05::Source::none;
unsigned peer05_restart_ticket = 0;
uint64_t peer05_last_qpc = 0, peer05_message_until = 0;
bool peer05_restart_sent = false, peer05_manual = false, peer05_lost = false, peer05_wait_logged = false;
bool peer05_reset_needed = true, peer05_message_drawn = false;
struct Handoff02State {
    kja_handoff02::Class cls = kja_handoff02::Class::none;
    const char* reason = "none";
    unsigned retries = 0;
    uint64_t retry_at = 0;
    bool retry_wait = false, reconnecting = false, ever_echoed = false, auto_attempt = false;
    kja_handoff02::AutoRetry auto_retry{};
    kja_peer05::State observed = kja_peer05::State::stale;
    uint64_t last_step = 0, gap_logged_at = 0;
};
Handoff02State h02;
bool h02_on() {
    return peer05_worker.cfg.handoff02.enabled;
}
void peer05_event(kja_boundary05::Boundary b, kja_boundary05::Phase p) {
    kja_boundary05::bus.emit({b, p, handoff.epoch, handoff.tx.request.token}, GetCurrentThreadId());
    log("VERT05 boundary=%s phase=%s epoch=%u token=%u", kja_boundary05::name(b), kja_boundary05::name(p),
        handoff.epoch, handoff.tx.request.token);
}
bool peer05_fallback_state() {
    return peer05_attempt.fallback;
}
// Capability is attempt-scoped (epoch/actor/area, any token of this attempt up to the current one). Same terms, but the
// first failing term is named (nullptr = capable) so a stale echo of this attempt is told apart from an old peer that
// never wrote a status.
const char* peer05_capability(double* age_out = nullptr) {
    kja_handoff::Status s{};
    const auto& r = handoff.tx.request;
    if (!handoff.shared || !kja::read(handoff.shared->ja, s)) return "no-status";
    const double age = kja::age_ms(s.qpc, kja::now(), kja::frequency());
    if (age_out) *age_out = age;
    if (!s.qpc && !s.epoch && !s.token) return "no-status"; // never written: no sidecar writer
    if (!r.epoch || s.epoch != r.epoch) return "epoch";
    if (s.actor != r.actor || s.area != r.area) return "actor";
    if (!s.token || int32_t(r.token - s.token) < 0) return "token";
    if (!(s.flags & kja_handoff::ready)) return "not-ready";
    if (age > KJA_STALE_MS) return "stale";
    return nullptr;
}
bool peer05_capable() {
    return peer05_capability() == nullptr;
}
const char* h02_capability_reason(const char* cap) {
    if (!h02_on()) return "incompatible-sidecar";
    if ((cap && !strcmp(cap, "stale")) || handoff.window.echoed || h02.ever_echoed) return "sidecar-stale";
    return cap && !strcmp(cap, "no-status") ? "no-sidecar" : "incompatible-sidecar";
}
void peer05_result(const char* result, const char* reason = "none") {
    log("VERT05 live-on result=%s ms=%llu reason=%s", result, peer05_attempt.elapsed, reason);
    peer05_attempt.finish(!strcmp(result, "fallback"));
}
// The text shown by handoff_overlay_HANDOFF02_v001.inl.
const char* peer05_message_text() {
    using C = kja_handoff02::Class;
    const auto& p = peer05_worker.paths;
    if (!h02_on()) return p.message.c_str();
    if (h02.reconnecting) return p.reconnect_message.c_str();
    switch (h02.cls) {
        case C::handoff: return (h02.auto_retry.armed ? p.handoff_message : p.handoff_manual_message).c_str();
        case C::incompatible: return p.incompatible_message.c_str();
        case C::unavailable: return p.unavailable_message.c_str();
        default: return p.message.c_str();
    }
}
bool peer05_message_visible() {
    return peer05_snapshot.restarting || (h02_on() && h02.reconnecting) || GetTickCount64() < peer05_message_until;
}
void h02_success(const char* via) {
    if (!h02_on()) return;
    if (h02.retries || h02.auto_attempt || h02.cls != kja_handoff02::Class::none)
        log("HANDOFF02 recovered via=%s retries=%u auto=%u previous=%s/%s epoch=%u", via, h02.retries,
            h02.auto_retry.count, kja_handoff02::name(h02.cls), h02.reason, handoff.epoch);
    h02.retries = 0;
    h02.retry_wait = false;
    h02.reconnecting = false;
    h02.ever_echoed = false;
    h02.auto_attempt = false;
    h02.cls = kja_handoff02::Class::none;
    h02.reason = "none";
    h02.auto_retry.reset(handoff.epoch);
    peer05_message_until = 0; // a recovered Live clears any paused/reconnecting text
}
void peer05_on() {
    if (scene352_passive()) return;
    jkaswitch13s1_request(true);
    if (peer05_attempt.pending) peer05_result("cancelled", "retry");
    peer05_attempt.start(GetTickCount64());
    peer05_restart_sent = false;
    peer05_manual = true;
    peer05_wait_logged = false;
    h02.retries = 0;
    h02.retry_wait = false;
    h02.ever_echoed = false;
    h02.reconnecting = false;
    h02.auto_attempt = false;
    h02.auto_retry.disarm();
    if (control.active) {
        peer05_result("follow-ack", "already-active");
        h02_success("already-active");
        return;
    }
    control.external_pending = false;
    output.command = KJA_CMD_NONE;
    handoff.cancel_resume();
    control.request_on();
    log("VERT05 live-on requested bound_ms=%u", peer05_worker.cfg.ready_ms + 1000);
}
void peer05_off() {
    jkaswitch13s1_request(false);
    log("VERT05 boundary=off phase=pre epoch=%u token=%u", handoff.epoch, handoff.tx.request.token);
    if (!control.requested) {
        peer05_event(kja_boundary05::Boundary::off, kja_boundary05::Phase::pre);
        peer05_event(kja_boundary05::Boundary::off, kja_boundary05::Phase::commit);
    }
    if (peer05_attempt.pending) peer05_result("cancelled", "off");
    peer05_attempt.fallback = false;
    peer05_message_until = 0;
    peer05_manual = false;
    h02.retries = 0;
    h02.retry_wait = false;
    h02.reconnecting = false;
    h02.auto_attempt = false;
    h02.auto_retry.disarm();
    h02.cls = kja_handoff02::Class::none;
    h02.reason = "none";
    // Do not cancel a worker launch: its peer may finish READY and remain idle.
}
void peer05_fallback(const char* why) {
    if (peer05_attempt.fallback && !peer05_attempt.pending) return;
    // Give VERT04's forced stale commit first chance. If native placement is unavailable, never invent a coordinate:
    // preserve K2's current point.
    bool placed = !handoff.managed || handoff_boundary(kja_handoff::Reason::stale, true);
    handoff_off();
    handoff.cancel_resume();
    handoff.off_pending = false;
    handoff.managed = false;
    handoff.tx.cancel();
    control.off();
    control.external_pending = false;
    control.script_hold = control.resume_wait = false;
    output.command = KJA_CMD_NONE;
    output.player_owner = KJA_OWNER_K2;
    output.flags = KJA_K2_RUNNING | (host.foreground ? KJA_K2_FOREGROUND : 0);
    memset(output.keys_down, 0, sizeof(output.keys_down));
    output.mouse_buttons = 0;
    release_visuals();
    release_camera(); // includes integrated FPV01 restore when supplied by its owner
    peer05_state = kja_peer05::State::fallback;
    peer05_result("fallback", why);
    peer05_message_until = GetTickCount64() + peer05_worker.cfg.message_ms;
    peer05_message_drawn = false;
    log("VERT05 peer fallback=vanilla reason=%s message=queued placement=%s", why,
        placed ? "committed" : "unproven-native-retained");
    bool lost = true;
    if (h02_on()) {
        using S = kja_peer05::State;
        const bool healthy = h02.observed == S::healthy;
        h02.cls = kja_handoff02::classify(why, healthy);
        h02.reason = why;
        h02.reconnecting = false;
        h02.retry_wait = false;
        h02.ever_echoed |= handoff.window.echoed;
        if (h02.auto_retry.epoch != handoff.epoch) h02.auto_retry.reset(handoff.epoch);
        if (kja_handoff02::auto_retryable(h02.cls))
            h02.auto_retry.arm(handoff.clock_ms(), peer05_worker.cfg.handoff02);
        else
            h02.auto_retry.disarm();
        lost = kja_handoff02::peer_lost(h02.cls);
        log("HANDOFF02 fallback class=%s reason=%s peer=%s retries=%u echoed=%d auto_retry=%s auto=%u/%u message=\"%s\"",
            kja_handoff02::name(h02.cls), why, kja_peer05::name(h02.observed), h02.retries, int(h02.ever_echoed),
            h02.auto_retry.armed ? "armed" : "off", h02.auto_retry.count, peer05_worker.cfg.handoff02.auto_max,
            peer05_message_text());
        h02.retries = 0;
    }
    // Peer-lost only when JA is gone or incompatible; a missed hand-off with a healthy peer is a reverse fallback.
    peer05_event(lost ? kja_boundary05::Boundary::peer_lost : kja_boundary05::Boundary::reverse,
                 kja_boundary05::Phase::fallback);
}
// Schedule an in-attempt reconnect (new token after a backoff) instead of falling back, while the JA heartbeat is
// healthy and the retry budget lasts. The 31 s Attempt bound (ready-timeout) still applies.
bool h02_reconnect(const char* why, const char* cap, double age) {
    const auto& p = peer05_worker.cfg.handoff02;
    if (!h02_on() || h02.observed != kja_peer05::State::healthy || h02.retries >= p.retries) return false;
    const uint32_t delay = kja_handoff02::backoff(p.backoff_ms, p.backoff_cap_ms, h02.retries);
    ++h02.retries;
    h02.ever_echoed |= handoff.window.echoed;
    h02.retry_at = handoff.clock_ms() + delay;
    h02.retry_wait = true;
    h02.reconnecting = true;
    peer05_message_drawn = false;
    log("HANDOFF02 retry n=%u/%u reason=%s capability=%s status_age_ms=%.1f backoff_ms=%u echoed=%d token=%u epoch=%u",
        h02.retries, p.retries, why, cap ? cap : "ok", std::isfinite(age) ? age : -1.0, delay, int(h02.ever_echoed),
        handoff.tx.request.token, handoff.epoch);
    handoff.managed = false;
    handoff.cancel_resume(); // the next attempt mints its own token
    return true;
}
void peer05_reset() {
    release_visuals();
    release_camera();
    pose_stream.close();
    pose_stream.lease = {};
    pose_stream.have_last = false;
    pose_stream.ready = false;
    pose_stream.cache.history = {};
    for (auto& n : pose_stream.cache.h) n.has_previous = false;
    handoff.invalidate();
    handoff.tx.serial = 0;
    handoff.tx.request = {};
    control.off();
    control.script_hold = control.resume_wait = control.classic_hold = control.classic_releasing = false;
    control.external_pending = false;
    control.next_epoch();
    output.command = KJA_CMD_NONE;
    control.motion.last_good_at = 0;
    control.motion.waiting = false;
    // Seqlock reads are stateless; cached generations/leases above are not.
    kja_ja_block j{};
    if (shared && kja::header(*shared) && kja::read(shared->ja, j))
        control.seed_sequence(output.command_seq, j.ack_command_seq);
    if (peer05_attempt.pending) control.request_on();
    gui03_preference.epoch = handoff.epoch; // peer reset is not a user load/re-arm
    peer05_reset_needed = false;
    peer05_event(kja_boundary05::Boundary::peer_ready, kja_boundary05::Phase::commit);
}
void peer05_initialize() {
    wchar_t ini[MAX_PATH];
    path(ini, L"kja_handoff.ini");
    const bool valid = kja_peer05::configure(ini, peer05_worker.cfg, peer05_worker.paths);
    wchar_t owner_ini[MAX_PATH], owner_campaign[16]{};
    path(owner_ini, L"kja_bridge.ini");
    GetPrivateProfileStringW(L"kja", L"campaign", L"k2", owner_campaign, 16, owner_ini);
    peer05_worker.paths.k1_campaign = wcscmp(owner_campaign, L"k1") == 0; // before worker starts
    peer05_worker.main = shared;
    peer05_worker.log = log;
    kja_boundary05::bus.thread = game_thread;
    // Header available in plain mode too. This is a K2-owned sidecar, never a write into the JA seqlock. Actual peer
    // capability is checked by its ack.
    if (!handoff.shared) handoff.open();
    peer05_worker.side = handoff.shared;
    gui03_on_request = peer05_on;
    gui03_off_request = peer05_off;
    gui03_fallback = peer05_fallback_state;
    if (!peer05_worker.start()) log("VERT05 peer monitor unavailable; bounded fallback remains enabled");
    log("VERT05 peer config=%s autorestart=%d dead_ms=%u ready_ms=%u exit=stop-owned-handle",
        valid ? "valid" : "malformed-fallback-only", peer05_worker.cfg.autorestart, peer05_worker.cfg.dead_ms,
        peer05_worker.cfg.ready_ms);
    {
        const auto& p = peer05_worker.cfg.handoff02;
        handoff.stall_aware = p.enabled;
        handoff.window_cfg = p.window;
        h02.auto_retry.reset(handoff.epoch);
        log("HANDOFF02 config enabled=%d window_ms=%u frame_cap_ms=%u stall_ms=%u settle_frames=%u busy_ms=%u retries=%u backoff_ms=%u auto_retry=%d auto_max=%u auto_ms=%u healthy_ms=%u",
            int(p.enabled), p.window.window_ms, p.window.frame_cap_ms, p.window.stall_ms, p.window.settle_frames,
            p.window.busy_ms, p.retries, p.backoff_ms, int(p.auto_retry), p.auto_max, p.auto_ms, p.healthy_ms);
    }
}
void peer05_status() {
    log("VERT05 status peer=%s pid=%lu source=%s", kja_peer05::name(peer05_state), peer05_snapshot.process.pid,
        kja_peer05::name(peer05_snapshot.source));
    log("HANDOFF02 status class=%s reason=%s retries=%u reconnecting=%d auto=%s %u/%u", kja_handoff02::name(h02.cls),
        h02.reason, h02.retries, int(h02.reconnecting), h02.auto_retry.armed ? "armed" : "off", h02.auto_retry.count,
        peer05_worker.cfg.handoff02.auto_max);
}
// (R16): "live-on waiting=" names the first blocking term (it always said "menu"). The bridge sets peer05_wait_term to
// name a module hold (MODRT01/MODCOV01 guard); null = these HostState terms only.
const char* (*peer05_wait_term)(const kja::HostState&, bool ja_dead) = nullptr;
char peer05_wait_why[128]{};
// Lifecycle waits end at ARM/refusal/player OFF, not at an old attempt deadline.
bool (*peer05_wait_unbounded)() = nullptr;
const char* peer05_wait_default(const kja::HostState& h, bool ja_dead) {
    static const char* scripted[] = {"none",
                                     "scripted:server_dialogue",
                                     "scripted:client_dialogue",
                                     "scripted:approach",
                                     "scripted:cutscene",
                                     "scripted:stunt",
                                     "scripted:movie",
                                     "scripted:party",
                                     "scripted:gui",
                                     "scripted:pause",
                                     "scripted:loading",
                                     "scripted:no_player",
                                     "scripted:read_fault",
                                     "scripted:resume",
                                     "scripted:classic"};
    if (h.gui) return "gui";
    if (h.paused) return "pause";
    if (h.dialogue) return "dialogue";
    if (h.cutscene) return "cutscene";
    if (h.scripted_reason)
        return h.scripted_reason < sizeof(scripted) / sizeof(*scripted) ? scripted[h.scripted_reason]
                                                                        : "scripted:other";
    if (!h.player_valid) return "no_player";
    if (!h.foreground) return "background";
    if (h.classic_round) return "classic_round";
    return ja_dead ? "ja_dead" : "none";
}
void peer05_step(kja::HostState& h, bool header, const kja_ja_block* j, uint64_t now, uint64_t freq, kja_k2_block& k,
                 kja::Pose& p) {
    using S = kja_peer05::State;
    using B = kja_boundary05::Boundary;
    using P = kja_boundary05::Phase;
    const uint64_t ms = GetTickCount64();
    peer05_worker.snapshot(peer05_snapshot);
    peer05_worker.drain();
    handoff.stall_aware = h02_on();
    handoff.window_cfg = peer05_worker.cfg.handoff02.window;                     // (rollback: handoff02=0)
    handoff.health.observe(kja_handoff::inspect_peer(header, j, now, freq), ms); // VERT04 is the single health policy
    const bool wire = header && handoff.shared && handoff.shared->magic == kja_handoff::magic &&
                      handoff.shared->version == kja_handoff::version &&
                      handoff.shared->size == sizeof(kja_handoff::Shared);
    const double age = j                 ? kja::age_ms(j->qpc, now, freq)
                       : peer05_last_qpc ? kja::age_ms(peer05_last_qpc, now, freq)
                                         : INFINITY;
    const bool exited = peer05_pid && !peer05_snapshot.process.alive && !peer05_snapshot.process.unknown;
    S observed = kja_peer05::classify(wire, exited, age, peer05_worker.cfg, handoff.health, peer05_snapshot.restarting);
    h02.observed = observed;
    const bool new_frame =
        j && peer05_last_qpc && j->qpc > peer05_last_qpc && int32_t(j->frame - peer05_last_frame) < 0;
    const bool new_pid = peer05_pid && peer05_snapshot.process.pid && peer05_pid != peer05_snapshot.process.pid;
    if (new_pid || new_frame || peer05_generation != peer05_snapshot.generation) {
        peer05_reset_needed = true;
        peer05_lost = false;
        if (control.requested && !peer05_attempt.pending && !peer05_attempt.fallback) peer05_attempt.start(ms);
        peer05_generation = peer05_snapshot.generation;
        log("VERT05 peer state=%s pid=%lu source=%s reason=external-restart", kja_peer05::name(observed),
            peer05_snapshot.process.pid, kja_peer05::name(peer05_snapshot.source));
    }
    if (j && j->qpc > peer05_last_qpc) {
        peer05_last_qpc = j->qpc;
        peer05_last_frame = j->frame;
    }
    if (peer05_snapshot.process.pid) peer05_pid = peer05_snapshot.process.pid;
    if ((observed != peer05_state || peer05_logged_pid != peer05_pid ||
         peer05_logged_source != peer05_snapshot.source) &&
        !peer05_attempt.fallback) {
        peer05_state = observed;
        peer05_logged_pid = peer05_pid;
        peer05_logged_source = peer05_snapshot.source;
        // Name the failing PeerSample term on every state line (age, pose, run, pose_errors bits).
        {
            const auto& ps = handoff.health.sample;
            log("VERT05 peer state=%s pid=%lu source=%s reason=%s crash=%ls age=%.1fms pose=%d run=%d have=%d pose_errors=0x%x MODESTABILITY159 sample_frame=%u sample_seq=%u sample_qpc=%llu decision_qpc=%llu",
                kja_peer05::name(observed), peer05_pid, kja_peer05::name(peer05_snapshot.source),
                exited ? "exit" : "heartbeat", peer05_snapshot.crash[0] ? peer05_snapshot.crash : L"none",
                std::isfinite(ps.age) ? ps.age : -1.0, int(ps.pose), int(ps.run), int(ps.have), ps.pose_errors,
                j ? j->frame : 0u, j ? j->seq : 0u, static_cast<unsigned long long>(j ? j->qpc : 0),
                static_cast<unsigned long long>(now));
        }
    }
    // The plain reverse probe must wait for the same scene release as handoff_step. Otherwise a valid follow ACK
    // finishes an attempt which cannot engage yet.
    const bool opening_held = trask52_hold(); // KOTOR I opening, JKA waits for Trask's first line
    const bool scene_held = (!scene_safe_guard.decision.allows() && !handoff.managed) || opening_held;
    const bool blocked = scene_held || h.gui || h.paused || h.dialogue || h.cutscene || h.scripted_reason ||
                         !h.player_valid || !h.foreground || h.classic_round || (j && (j->flags & KJA_JA_DEAD));
    // Name a long K2 frame. Rate-limited to 1/s.
    {
        const uint64_t t = handoff.clock_ms();
        if (h02_on() && h02.last_step && t > h02.last_step && t - h02.last_step >= 500 &&
            t - h02.gap_logged_at >= 1000) {
            log("HANDOFF02 frame-gap gap_ms=%llu pending=%d active=%d resuming=%d blocked=%d peer=%s",
                static_cast<unsigned long long>(t - h02.last_step), int(peer05_attempt.pending), int(control.active),
                int(handoff.resuming), int(blocked), kja_peer05::name(observed));
            h02.gap_logged_at = t;
        }
        h02.last_step = t;
    }
    // Auto-retry after a fallback once the peer is healthy (and not blocked) for healthy_ms; no F10 needed.
    if (h02_on() && peer05_attempt.fallback && !peer05_attempt.pending && gui03_preference.live) {
        // A new epoch (module load, leader swap) restores the per-epoch budget for an armed retry.
        if (h02.auto_retry.epoch != handoff.epoch && h02.auto_retry.armed) {
            h02.auto_retry.reset(handoff.epoch);
            h02.auto_retry.arm(handoff.clock_ms(), peer05_worker.cfg.handoff02);
        }
        if (h02.auto_retry.poll(handoff.clock_ms(), observed == S::healthy && wire, blocked,
                                peer05_worker.cfg.handoff02)) {
            log("HANDOFF02 auto-retry n=%u/%u class=%s reason=%s healthy_ms=%llu epoch=%u", h02.auto_retry.count,
                peer05_worker.cfg.handoff02.auto_max, kja_handoff02::name(h02.cls), h02.reason,
                static_cast<unsigned long long>(handoff.clock_ms() - h02.auto_retry.healthy_since), handoff.epoch);
            const auto keep = h02.auto_retry;
            const auto cls = h02.cls;
            const char* reason = h02.reason;
            peer05_on();
            peer05_manual = false;
            h02.auto_retry = keep;
            h02.cls = cls;
            h02.reason = reason;
            h02.reconnecting = true;
            h02.auto_attempt = true;
            peer05_message_drawn = false;
        }
    }
    const bool lifecycle_wait = peer05_wait_unbounded && peer05_wait_unbounded();
    peer05_attempt.tick(ms, blocked || lifecycle_wait);
    if (peer05_attempt.pending && blocked) {
        const bool dead = j && (j->flags & KJA_JA_DEAD); // The term, again when it changes
        const char* why = peer05_wait_term ? peer05_wait_term(h, dead) : peer05_wait_default(h, dead);
        if (opening_held)
            why = "opening_trask";
        else if (scene_held && !strcmp(why, "none"))
            why = "scene_release";
        if (!peer05_wait_logged || strcmp(why, peer05_wait_why)) {
            log("VERT05 live-on waiting=%s", why);
            peer05_wait_logged = true;
            strcpy_s(peer05_wait_why, why);
        }
    }
    if (!blocked) peer05_wait_logged = false;
    if ((observed == S::dead || observed == S::incompatible) && !peer05_lost) {
        peer05_lost = true;
        peer05_reset_needed = true;
        peer05_event(B::peer_lost, P::pre);
        if (control.requested && !peer05_attempt.pending && !peer05_attempt.fallback) {
            peer05_attempt.start(ms);
            peer05_restart_sent = false;
            peer05_manual = false;
        }
    }
    if (peer05_attempt.pending) {
        if (!wire) {
            if (!blocked) peer05_fallback("incompatible");
        } else if (!gui03_ready()) {
            if (!blocked) peer05_fallback("unqualified");
        } else if (!lifecycle_wait && peer05_attempt.expired(peer05_worker.cfg))
            peer05_fallback("ready-timeout");
        else if (observed == S::dead) {
            if (!peer05_worker.cfg.autorestart) {
                if (!blocked) peer05_fallback("disabled");
            } else if (peer05_restart_sent && peer05_snapshot.commands >= peer05_restart_ticket &&
                       peer05_snapshot.failed) {
                if (!blocked) peer05_fallback(peer05_snapshot.reason);
            } else if (!peer05_restart_sent && age > KJA_STALE_MS) {
                if (peer05_worker.request(peer05_manual ? 4 : 1)) {
                    peer05_restart_sent = true;
                    peer05_restart_ticket = peer05_snapshot.commands + 1;
                    peer05_manual = false;
                    peer05_snapshot.failed = false;
                }
            }
        } else if (!blocked && peer05_restart_sent && peer05_snapshot.commands >= peer05_restart_ticket &&
                   peer05_snapshot.failed && !peer05_snapshot.restarting && observed != S::healthy)
            peer05_fallback(peer05_snapshot.reason);
        if (peer05_attempt.pending && observed == S::healthy && peer05_reset_needed) {
            peer05_reset();
            log("VERT05 peer ready pid=%lu ms=%llu fg=%d", peer05_pid, peer05_snapshot.ready_ms, int(h.foreground));
        }
    }
    // A worker can finish while OFF. Its peer remains idle until the next ON.
    if (peer05_snapshot.restarting || (peer05_attempt.pending && observed == S::dead)) {
        if (handoff.managed) handoff_boundary(kja_handoff::Reason::stale, true);
        // Pending intent lives in Attempt. Keep requested OFF so native attack gates, companion releases and HUD/input
        // all see genuine vanilla mode.
        control.off();
        control.external_pending = false;
        handoff.managed = false;
        handoff.cancel_resume();
        control.step(h, header, j, now, freq, k, p);
        return;
    }
    if (!handoff.enabled && peer05_attempt.pending) {
        // VERT03 reverse transaction is also used for the production plain path; no outbound placement hooks are
        // enabled by this temporary probe.
        if (!blocked && observed == S::healthy) {
            if (h02.retry_wait) { // Reconnect backoff; K2 keeps the body and may move it
                if (handoff.clock_ms() < h02.retry_at) {
                    handoff.cancel_resume();
                    handoff_native_wait(h, k);
                    return;
                }
                h02.retry_wait = false;
                log("HANDOFF02 reconnect attempt n=%u epoch=%u", h02.retries, handoff.epoch);
            }
            handoff.reverse_probe = true;
            bool done = handoff.to_ja(frame, h.feet, h.yaw, shared ? 1.f / shared->units_per_metre : 0.f);
            if (done) {
                double cap_age = INFINITY;
                const char* cap = peer05_capability(&cap_age);
                if (cap) {
                    handoff.managed = false;
                    const char* why = h02_capability_reason(cap);
                    if (h02_reconnect(why, cap, cap_age)) {
                        handoff_native_wait(h, k);
                        return;
                    }
                    peer05_fallback(why);
                    control.step(h, header, j, now, freq, k, p);
                    return;
                }
                handoff.managed = false;
                control.script_hold = control.resume_wait = control.classic_hold = control.classic_releasing = false;
                control.synced = true;
                control.need_sync = false;
                control.motion.requested = true;
                control.motion.waiting = control.motion.was_air = false;
                peer05_result(handoff.logged_detail);
                peer05_lost = false;
                h02_success(handoff.logged_detail);
            } else {
                handoff_native_wait(h, k);
                return;
            }
        } else {
            handoff.cancel_resume();
            handoff_native_wait(h, k);
            return;
        }
    }
    handoff_step(h, header, j, now, freq, k, p);
    if (!handoff.enabled && handoff.reverse_probe) handoff.publish(frame, h.yaw);
    if (peer05_attempt.pending && control.active) {
        const char* cap = peer05_capability();
        if (cap)
            peer05_fallback(h02_capability_reason(cap));
        else {
            const char* via = handoff.logged_detail[0] ? handoff.logged_detail : "follow-ack";
            peer05_result(via);
            peer05_lost = false;
            h02_success(via);
        }
    }
    if (peer05_attempt.fallback) {
        control.requested = false;
        control.external_pending = false;
    }
}
