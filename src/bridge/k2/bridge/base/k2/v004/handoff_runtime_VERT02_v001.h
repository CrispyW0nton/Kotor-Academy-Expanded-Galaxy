#pragma once
#include "handoff_native_VERT02_v001.h"
#include "jump_config_VERT01_v001.h"
#include <fstream>
#include "handoff_peer_VERT04_v001.h"
#include "handoff_ack_HANDOFF02_v001.h" // Stall-aware reverse ack window (opt-in)
namespace kja_handoff {
struct Runtime {
    bool enabled = false, qualified = false, managed = false, off_pending = false, read_hold = false;
    bool reverse_probe = false; // plain-mode VERT03 reverse, no outbound hook enable
    bool ack_required = false;  // Manifest module, JA must acknowledge (no 1000 ms watchdog-plain)
    uint32_t epoch = 1, last_mode = KJA_COMBAT_ACTION;
    DWORD thread = 0;
    kja_vert_native::Actor actor{};
    Config config{};
    Transaction tx;
    HANDLE handle = nullptr;
    Shared* shared = nullptr;
    void (*log)(const char*, ...) = nullptr;
    Mode logged = Mode::idle;
    Reason logged_reason = Reason::none;
    uint32_t logged_token = 0;
    kja_vec3 last_feet{};
    bool last_ground = false;
    uint64_t last_at = 0;
    // K2-valid hand-back feet (handback_z_B2HANDZ_v002.h). The Guard is shared with the bridge (JA->K2 edges, K2-owned
    // anchors, the plain-mode Authority gate in authority_B2HANDZ_v001.h).
    kja_b2z::Guard b2z;
    void (*b2z_visible)(kja_vec3) = nullptr;
    kja_b2z::How b2z_logged_how = kja_b2z::How::none;
    uint64_t b2z_logged_at = 0;
    kja_vec3 native_anchor{}, logged_target{};
    bool have_anchor = false;
    // One deadline per native->JA attempt, independent of target/ack churn.
    bool resuming = false;
    uint64_t resume_started = 0;
    const char* logged_detail = "";
    const char* logged_gate = "";
    PeerHealth health;
    kja_ja_block render_cache{};
    bool have_render_cache = false;
    uint64_t suppressed_at = 0;
    bool suppressed_logged = false;
    const char* suppressed_phase = "";
    // Rate limit for the reverse ack-miss diagnostic (new token or 250 ms).
    uint32_t ackmiss_token = 0;
    uint64_t ackmiss_at = 0;
    bool cleardiag62 = false;
    uint32_t cleardiag62_epoch = 0, cleardiag62_token = 0;
    // The reverse watchdog credits at most window_cfg.frame_cap_ms per K2 frame and
    //  never fires on the first frames after a stall (> KJA_STALE_MS) unless JA has echoed since. Default OFF keeps
    //  the VERT03 1000 ms wall-clock watchdog for every existing suite; handoff_bridge_HANDOFF02_v001.inl enables it.
    bool stall_aware = false;
    kja_handoff02::WindowConfig window_cfg{};
    kja_handoff02::AckWindow window{};
    const char* window_result = "";
    uint64_t clock_ms() const { return GetTickCount64(); }
    void suppression(const char* phase, uint64_t ticks) {
        if (log && (!suppressed_logged || strcmp(suppressed_phase, phase) || ticks - suppressed_at >= 100)) {
            const auto& s = health.sample;
            log("VERT handoff suppressed reason=stale bad_ms=%llu phase=%s stale(age=%.1fms pose=%d run=%d) header=%d have=%d pose_bits=0x%x retake_left_ms=%llu epoch=%u",
                static_cast<unsigned long long>(health.bad_ms(ticks)), phase, s.age, int(s.pose), int(s.run),
                int(s.header), int(s.have), s.pose_errors,
                static_cast<unsigned long long>(
                    health.retake_hold(ticks) ? health.retake_ms - (ticks - health.released_at) : 0),
                epoch);
            suppressed_logged = true;
            suppressed_at = ticks;
            suppressed_phase = phase;
        }
    }
    // Preserve the last validated live camera/feet during the same bounded lease. Never cache a following/paused frame
    // or fabricate a fresh timestamp/pose pair.
    bool render_sample(bool have, kja_ja_block& j, uint64_t clock, uint64_t freq, uint64_t ticks = GetTickCount64()) {
        const auto s = inspect_peer(have, j.qpc && have ? &j : nullptr, clock, freq);
        if (s.good() && !s.dead) {
            if (!render_ready(j)) return false;
            if (!(j.flags & (KJA_JA_FOLLOWING | KJA_JA_PAUSED))) {
                render_cache = j;
                have_render_cache = true;
            }
            return true;
        }
        if (s.dead || !managed || !have_render_cache || health.expired(ticks) || release_filter) return false;
        if (kja::age_ms(render_cache.qpc, clock, freq) > KJA_STALE_MS + health.stale_ms) return false;
        j = render_cache;
        return true;
    }
    void resume_gate(const char* why, uint64_t ticks = GetTickCount64()) {
        if (log && strcmp(logged_gate, why)) {
            log("VERT handoff dir=K2->JA reason=%s waited_ms=%llu mode=blocked epoch=%u stale(age=%.1fms pose=%d run=%d) header=%d have=%d pose_bits=0x%x bad_ms=%llu",
                why, static_cast<unsigned long long>(resuming ? ticks - resume_started : 0), epoch, health.sample.age,
                int(health.sample.pose), int(health.sample.run), int(health.sample.header), int(health.sample.have),
                health.sample.pose_errors, static_cast<unsigned long long>(health.bad_ms(ticks)));
        }
        logged_gate = why;
        cancel_resume();
    }
    // Reject pre-release render packets without delaying ownership or input.
    uint32_t release_frame = 0;
    bool release_filter = false;
    bool render_ready(const kja_ja_block& j) {
        if (!release_filter) return true;
        if (int32_t(j.frame - release_frame) <= 0 || (j.flags & (KJA_JA_PAUSED | KJA_JA_FOLLOWING))) return false;
        release_filter = false;
        return true;
    }
    void cancel_resume() {
        resuming = false;
        resume_started = 0;
        if (!managed && tx.request.reason == Reason::reverse) {
            tx.cancel();
            tx.request.reason = Reason::none;
        }
    }
    void invalidate() {
        cancel_resume();
        release_filter = false;
        health.reset();
        have_render_cache = false;
        suppressed_logged = false;
        if (++epoch == 0) ++epoch;
        managed = false;
        off_pending = read_hold = false;
        tx.cancel();
        actor = {};
        last_at = 0;
        have_anchor = false;
        if (shared) {
            Request p{};
            p.qpc = kja::now();
            p.enabled = enabled;
            p.epoch = epoch;
            kja::write(shared->k2, p);
        }
    }
    bool open() {
        if (shared) return true;
        char name[160]{};
        strcpy_s(name, mapping_name);
        char suffix[48]{};
        DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
        if (n >= sizeof(suffix)) return false;
        for (DWORD i = 0; i < n; ++i)
            if (!isalnum(static_cast<unsigned char>(suffix[i])) && suffix[i] != '_') return false;
        if (n) {
            strcat_s(name, ".");
            strcat_s(name, suffix);
        }
        handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name);
        if (!handle) return false;
        shared = static_cast<Shared*>(switch08::ipc::map_slot(handle, shared, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                              "handoff_runtime_VERT02_v001.h:89",
                                                              [this] { return open(); }));
        if (!shared) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        // The existing bridge mutex guarantees a single host writer. Restart may reuse a mapping held by JA; invalidate
        // its old transaction generation.
        if (shared->magic == magic && shared->version == version && shared->size == sizeof(Shared)) {
            epoch = shared->k2.epoch + 1;
            if (!epoch) ++epoch;
        } else if (shared->magic) {
            UnmapViewOfFile(shared);
            shared = nullptr;
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        shared->version = version;
        shared->size = sizeof(Shared);
        MemoryBarrier();
        shared->magic = magic;
        return true;
    }
    bool sample(const wchar_t* rules_file) {
        const auto a = kja_vert_native::read(thread);
        if (!a.valid) {
            // A failed getter is not evidence of teardown. Keep only IDs/epoch while JA owns the body; native entry
            // hooks invalidate actual loads.
            if (actor.valid && !managed) invalidate();
            return false;
        }
        if (!actor.valid || actor.id != a.id || actor.area != a.area || strcmp(actor.module, a.module)) {
            invalidate();
            actor = a;
            config.rules = kja_vert::Rules{};
            std::ifstream file(rules_file, std::ios::binary);
            std::string diagnostic;
            if (file && !kja_vert::load_rules(file, a.module, config.rules, diagnostic)) {
                qualified = false;
                if (log) log("VERT handoff config refused: %s", diagnostic.c_str());
                return false;
            }
        }
        actor = a;
        return true;
    }
    kja_handoff_native::Query query() const {
        kja_handoff_native::Query q;
        q.thread = thread;
        q.actor = actor.id;
        q.area = actor.area;
        q.depth = config.rules.landing_depth;
        return q;
    }
    void publish(uint32_t frame, float yaw) {
        if (!shared) return;
        auto p = tx.request;
        p.enabled = (enabled && qualified) || reverse_probe;
        p.epoch = epoch;
        p.frame = frame;
        p.qpc = kja::now();
        // The stamped copy asks JA to log this reverse probe only.
        if (cleardiag62 && resuming && p.mode == Mode::resume && p.reason == Reason::reverse)
            p.reserved |= 0x80000000u; // VERT02 Request opt-in, paired with slot173.
        p.actor = actor.id;
        p.area = actor.area;
        p.yaw = yaw;
        kja::write(shared->k2, p);
    }
    void decision(kja_vec3 from, const char* detail = "", uint64_t ticks = GetTickCount64()) {
        const auto& p = tx.request;
        if (log && (logged != p.mode || logged_reason != p.reason || logged_token != p.token ||
                    !same(logged_target, p.target, .02f) || strcmp(logged_detail, detail))) {
            const uint64_t started = p.reason == Reason::reverse ? resume_started : tx.started;
            log("VERT handoff dir=%s reason=%s waited_ms=%llu from=(%.5f,%.5f,%.5f) to=(%.5f,%.5f,%.5f) mode=%s epoch=%u token=%u detail=%s stale(age=%.1fms pose=%d run=%d) header=%d have=%d pose_bits=0x%x bad_ms=%llu",
                p.reason == Reason::reverse ? "K2->JA" : "JA->K2", name(p.reason),
                static_cast<unsigned long long>(started && ticks >= started ? ticks - started : 0), from.x, from.y,
                from.z, p.target.x, p.target.y, p.target.z, name(p.mode), epoch, p.token, detail, health.sample.age,
                int(health.sample.pose), int(health.sample.run), int(health.sample.header), int(health.sample.have),
                health.sample.pose_errors, static_cast<unsigned long long>(health.bad_ms(ticks)));
            logged_detail = detail;
            logged = p.mode;
            logged_reason = p.reason;
            logged_token = p.token;
            logged_target = p.target;
        }
    }
    template <class Query>
    bool to_k2_step(Query& q, Reason why, bool forced, uint32_t frame, float yaw, const kja_ja_block* j,
                    kja_vec3& committed, uint64_t now) {
        if (!enabled || !managed) return true;
        if (!qualified || !actor.valid) {
            tx.request.reason = why;
            tx.request.mode = Mode::refused;
            decision(last_feet, !qualified ? "unqualified" : "native-actor-unavailable", now);
            return false;
        }
        if (j && kja::valid_pose(*j) && kja::age_ms(j->qpc, kja::now(), kja::frequency()) <= KJA_STALE_MS &&
            !(j->flags & KJA_JA_FOLLOWING)) {
            last_feet = j->feet_k2;
            last_ground = (j->flags & KJA_JA_ON_GROUND) != 0;
            last_at = now;
        }
        if (!last_at) {
            tx.request.reason = why;
            tx.request.mode = Mode::refused;
            decision(last_feet, "no-ja-position", now);
            return false;
        }
        if (!tx.pending) tx.begin(why, epoch, actor.id, actor.area, now);
        // A forced lifecycle event supersedes a deferred menu/Classic request.
        if (forced) tx.request.reason = why;
        auto d = tx.step(q, last_feet, last_ground, forced, epoch, now, config);
        if (forced && d.action == kja_vert::Action::refuse && have_anchor) {
            kja_vert::Surface safe;
            if (kja_vert::exact(q, native_anchor, config.rules, safe) && same(safe.point, native_anchor)) {
                d = {kja_vert::Action::release, kja_vert::Reason::urgent, safe};
                if (log)
                    log("VERT handoff dir=JA->K2 reason=%s waited_ms=%llu fallback=revalidated-native-anchor epoch=%u",
                        name(why), static_cast<unsigned long long>(now - tx.started), epoch);
            }
        }
        bool done = false;
        if (d.action == kja_vert::Action::release) {
            done = tx.commit(q, d, config);
            if (done) {
                committed = d.target.point;
                native_anchor = committed;
                have_anchor = true;
                managed = false;
                release_filter = false;
                cancel_resume();
                have_render_cache = false;
                if (why == Reason::stale) health.released(now);
            }
        }
        decision(last_feet, "", now);
        publish(frame, yaw);
        return done;
    }
    bool to_k2(Reason why, bool forced, uint32_t frame, float yaw, const kja_ja_block* j, kja_vec3& committed) {
        auto q = query();
        return to_k2_step(q, why, forced, frame, yaw, j, committed, GetTickCount64());
    }
    // Shared by the runtime and replay tests. Q is the native query in production. K2's feet remain authoritative;
    // reverse never waits for JA ON_GROUND.
    template <class Query>
    bool resume_step(Query& q, uint32_t frame, kja_vec3 feet, float yaw, float floor_epsilon, const Status* status,
                     uint64_t ticks) {
        logged_gate = "";
        // A new attempt always logs its first ack-miss.
        const bool fresh_attempt = !resuming;
        if (!resuming) {
            resuming = true;
            resume_started = ticks;
            ackmiss_token = 0;
            window.start(ticks);
            window_result = "";
        } else if (stall_aware) {
            //  HANDOFF02: credit this frame (capped). A stall restarts the settle count: JA only answers a request
            //  younger than KJA_STALE_MS, so it needs frames AFTER the stall to echo what K2 publishes now.
            const uint64_t gap = window.step(ticks, window_cfg);
            if (gap && log)
                log("HANDOFF02 stall gap_ms=%llu token=%u credited_ms=%llu wall_ms=%llu frames=%u status=%d",
                    static_cast<unsigned long long>(gap), tx.request.token,
                    static_cast<unsigned long long>(window.credited),
                    static_cast<unsigned long long>(window.wall(ticks)), window.frames, int(status != nullptr));
        }
        // One token per reverse attempt. Re-beginning on every feet/yaw change minted a token JA could not have echoed
        // yet, so the watchdog's capability check failed. The in-place update keeps token AND host_frame; matching
        // needs s.host_frame>=r.host_frame. A new attempt always begins its OWN token. The MODRT02 sidecar
        // (dlg01_sidecar_MODRT02_v001.h) can leave a mode=resume request of the same epoch/actor/area; adopting its
        // token let the sidecar cancel this probe's request the same frame and started the watchdog one frame early.
        if (fresh_attempt || tx.request.mode != Mode::resume || tx.request.epoch != epoch ||
            tx.request.actor != actor.id || tx.request.area != actor.area) {
            tx.begin(Reason::reverse, epoch, actor.id, actor.area, ticks);
            tx.pending = false;
            tx.request.mode = Mode::resume;
            tx.request.target = feet;
            tx.request.yaw = yaw;
            tx.request.host_frame = frame;
        } else if (!same(tx.request.target, feet) || std::fabs(tx.request.yaw - yaw) > .002f) {
            tx.request.target = feet;
            tx.request.yaw = yaw; // keep token AND host_frame
        }
        kja_vert::Surface surface{};
        // Plain-mode reverse (VERT05 probe, no outbound hooks) skips K2's creature-placement clear test 0x51cd90, which
        // fails while the outgoing leader still overlaps the new one after a party switch. Ground projection stays;
        // JA's own clear flag still gates the ack. Safe mode keeps the full exact test.
        const float tol = config.rules.ground_tolerance;
        const bool native_ready =
            actor.valid &&
            ((!enabled && reverse_probe)
                 ? q.project(feet, tol, surface) && kja_vert::finite(surface.point) && surface.room >= 0 &&
                       surface.face >= 0 && surface.point.z <= feet.z + tol && same(surface.point, feet, tol)
                 : kja_vert::exact(q, feet, config.rules, surface) && same(surface.point, feet, tol));
        const bool good = native_ready && status && matching(tx.request, *status) &&
                          (status->flags & (ready | clear | following)) == (ready | clear | following) &&
                          reverse_same(feet, status->feet, floor_epsilon) &&
                          std::fabs(std::sin(yaw - status->yaw)) < .002f && std::cos(yaw - status->yaw) > 0;
        if (cleardiag62 && log && status && matching(tx.request, *status) &&
            (status->flags & (ready | following | clear)) == (ready | following) &&
            (cleardiag62_epoch != status->epoch || cleardiag62_token != status->token)) {
            cleardiag62_epoch = status->epoch;
            cleardiag62_token = status->token;
            const double yaw_delta = double(status->yaw) - double(yaw);
            log("CLEARDIAG62 v001 bridge epoch=%u token=%u host_frame=%u request_frame=%u echo_host_frame=%u "
                "ja_frame=%u echo_qpc=%llu flags=0x%x native=%d dx_m=%.5f dy_m=%.5f dz_m=%.5f dyaw_rad=%.6f",
                status->epoch, status->token, frame, tx.request.host_frame, status->host_frame, status->frame,
                static_cast<unsigned long long>(status->qpc), status->flags, int(native_ready),
                double(status->feet.x) - double(feet.x), double(status->feet.y) - double(feet.y),
                double(status->feet.z) - double(feet.z), std::atan2(std::sin(yaw_delta), std::cos(yaw_delta)));
        }
        // Name the failing ack term (need ready|clear|following=0xd)
        // so the retest decides RC-1.1e (legsYaw dyaw vs JA clear bit vs feet tolerance).
        if (log && !good && (ackmiss_token != tx.request.token || ticks - ackmiss_at >= 250)) {
            if (status)
                log("VERT handoff ack-miss token=%u st=%u/%u match=%d flags=0x%x native=%d dxy=%.4f dz=%.4f dyaw=%.5f",
                    tx.request.token, status->epoch, status->token, int(matching(tx.request, *status)), status->flags,
                    int(native_ready), std::hypot(feet.x - status->feet.x, feet.y - status->feet.y),
                    status->feet.z - feet.z, std::sin(yaw - status->yaw));
            else
                log("VERT handoff ack-miss token=%u no-status native=%d", tx.request.token, int(native_ready));
            ackmiss_token = tx.request.token;
            ackmiss_at = ticks;
        }
        // A fresh Status naming THIS attempt (epoch/actor/area/token, ready) is JA's echo, even when not clear.
        if (stall_aware && status && status->token && status->epoch == tx.request.epoch &&
            status->token == tx.request.token && status->actor == tx.request.actor && status->area == tx.request.area &&
            (status->flags & ready))
            window.echo(status->flags);
        const bool watchdog =
            !ack_required && (stall_aware ? window.expired(window_cfg) : ticks - resume_started >= 1000);
        const char* detail = !actor.valid    ? "native-actor-unavailable"
                             : !native_ready ? "native-ground-unavailable"
                                             : "await-follow";
        if (good || watchdog) {
            managed = true;
            tx.request.mode = Mode::idle;
            tx.pending = false;
            last_feet = good ? status->feet : feet;
            last_ground = false;
            last_at = ticks;
            if (native_ready) {
                native_anchor = surface.point;
                have_anchor = true;
            }
            detail = good ? "follow-ack" : "watchdog-plain";
            window_result = detail;
            if (stall_aware && log)
                log("HANDOFF02 window result=%s token=%u credited_ms=%llu wall_ms=%llu frames=%u stalls=%u max_gap_ms=%llu echoed=%d echo_flags=0x%x need_ms=%llu",
                    detail, tx.request.token, static_cast<unsigned long long>(window.credited),
                    static_cast<unsigned long long>(window.wall(ticks)), window.frames, window.stalls,
                    static_cast<unsigned long long>(window.max_gap), int(window.echoed), window.echo_flags,
                    static_cast<unsigned long long>(window.need(window_cfg)));
        }
        decision(feet, detail, ticks);
        if (good || watchdog) resuming = false;
        return good || watchdog;
    }
    bool to_ja(uint32_t frame, kja_vec3 feet, float yaw, float floor_epsilon) {
        if (!enabled && !reverse_probe) return true;
        if ((enabled && !qualified) || !shared) {
            tx.request.reason = Reason::reverse;
            tx.request.mode = Mode::refused;
            decision(feet, !qualified ? "unqualified" : "mapping-unavailable");
            return false;
        }
        // K2 feet without native ground at their own z never reach resume_step (so never its watchdog).
        if (!b2z_gate(feet, GetTickCount64())) {
            publish(frame, yaw);
            return false;
        }
        auto q = query();
        Status status{};
        const bool have =
            kja::read(shared->ja, status) && kja::age_ms(status.qpc, kja::now(), kja::frequency()) <= KJA_STALE_MS;
        const bool done = resume_step(q, frame, feet, yaw, floor_epsilon, have ? &status : nullptr, GetTickCount64());
        // Publish even with an invalid native sample. A fresh resume request lets JA kinematically follow NOW, while
        // the bounded acknowledgement runs.
        publish(frame, yaw);
        return done;
    }
    // Kept -> true, feet unchanged (no behaviour change on valid K2 ground). A repair (K2 SetPosition onto the
    // reference floor, linked to a K2-valid anchor of this creature) or a hold -> false: no hand-off this frame and the
    // attempt is cancelled, so the next attempt starts on the committed point after JA followed it, and a hold can
    // never reach the 1000 ms watchdog. A hold that lasts [kja] handback_z_hold_ms ends Live honestly (bridge
    // b2z_frame: unsafe-ground), before HANDOFF02's ready-timeout. Shared by production (native Env, below) and
    // tests_B2HANDZ_v002.cpp (synthetic walkmesh Env).
    template <class Env> bool b2z_gate_with(Env& env, kja_vec3& feet, uint64_t ticks) {
        if (!b2z.cfg.enabled || !actor.valid) return true;
        const kja_vec3 from = feet;
        const auto r = b2z.gate(env, feet, actor.id, actor.area, ticks);
        if (r.how == kja_b2z::How::kept) return true;
        if (log && (r.how != kja_b2z::How::hold || b2z_logged_how != r.how || ticks - b2z_logged_at >= 1000)) {
            const auto& g = b2z.ref;
            const bool ref = g.valid && g.actor == actor.id && g.area == actor.area;
            log("B2HANDZ gate result=%s why=%s actor=%08x area=%08x from=(%.5f,%.5f,%.5f) to=(%.5f,%.5f,%.5f) moved_m=%.3f dz_m=%.3f ref=%d ref_ground=(%.3f,%.3f,%.3f) link=%s tried=%d links=%d repairs=%u holds=%u hold_ms=%llu",
                kja_b2z::name(r.how), r.why, actor.id, actor.area, from.x, from.y, from.z, feet.x, feet.y, feet.z,
                double(r.moved), double(r.dz), int(ref), g.ground.x, g.ground.y, g.ground.z, r.link, r.tried, r.links,
                b2z.gate_repairs, b2z.gate_holds,
                static_cast<unsigned long long>(b2z.holding ? ticks - b2z.hold_since : 0));
            b2z_logged_how = r.how;
            b2z_logged_at = ticks;
        }
        tx.request.reason = Reason::reverse;
        decision(from, r.how == kja_b2z::How::hold ? "unsafe-ground-hold" : "ground-repaired", ticks);
        cancel_resume();
        return false;
    }
    bool b2z_gate(kja_vec3& feet, uint64_t ticks) {
        kja_b2z_native::Env env;
        env.thread = thread;
        env.actor = actor.id;
        env.area = actor.area;
        env.visible = b2z_visible;
        return b2z_gate_with(env, feet, ticks);
    }
};
}
