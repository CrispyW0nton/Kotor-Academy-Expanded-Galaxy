// Included ONCE at file scope in bridge_v004.cpp after the INT04 globals (control, output, host, int04_stuck,
// int04_stuck_cfg, int04_toggle_phase) and log. [kja] freeze02=0 (code default): nothing here runs. [kja] freeze02=1.
//  - kja_freeze02::Watch replaces kja_int04::Stuck (int04_stuck_cfg.enabled=false; INT04 keeps counting the real
//    hand-backs).
//  - the FREEZE02 link (protocol/kja_unstick_FREEZE02_v001.h) tells JA to run its post-hand-back grace self-check and
//    carries the nudge requests: watchdog (confirmed immobility), cycle (this watchdog's own Live off/on) and f10.
//  - F0 log lines: "FREEZE02 handback" (every K2->JA hand-back, with JA's state), "FREEZE02 hull" (1 Hz while JA owns
//    the body and it ignores attempts), "FREEZE02 decline term=..." (every declined would-be action), "FREEZE02
//    nudge/cycle", "FREEZE02 ja result", "FREEZE02 escaped/expired".
#include "freeze_watch_FREEZE02_v001.h"
#include "../../protocol/kja_unstick_FREEZE02_v001.h"
namespace kja_freeze02_bridge {
namespace w = kja_freeze02_wire;
static kja_freeze02::Watch watch;
static kja_freeze02::Config cfg;
static bool ja_grace = true, hull_log = true;
static uint32_t grace_ms = 2000, radius_cm = 150, min_cm = 25, max_nudges = 3;
static HANDLE handle = nullptr;
static w::Shared* shared = nullptr;
static bool link_failed = false;
static uint32_t nudge_seq = 0, req_min_cm = 0, force = 0, acked = 0;
static w::Why why = w::Why::none;
static unsigned handbacks_seen = 0, decline_lines = 0, escapes_seen = 0, expiries_seen = 0;
static bool requested_was = false, live_on_pending = false, cycle_pending = false;
static uint64_t cycle_at = 0;
static float target[3]{};
static uint64_t target_at = 0;
static uint64_t hull_log_at = 0, decline_log_at = 0;
static kja_freeze02::Term decline_was = kja_freeze02::Term::none;

static bool open_link() {
    if (shared) return true;
    char suffix[48]{};
    const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
    char name[160]{};
    if (!w::name(name, suffix, n < sizeof(suffix) ? n : sizeof(suffix))) return false;
    handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(w::Shared), name);
    if (!handle) return false;
    shared = static_cast<w::Shared*>(switch08::ipc::map_slot(handle, shared, FILE_MAP_ALL_ACCESS, 0, 0,
                                                             sizeof(w::Shared), "freeze_bridge_FREEZE02_v001.inl:31",
                                                             [] { return open_link(); }));
    if (!shared) {
        CloseHandle(handle);
        handle = nullptr;
        return false;
    }
    if (shared->magic &&
        (shared->magic != w::magic || shared->version != w::version || shared->size != sizeof(w::Shared))) {
        UnmapViewOfFile(shared);
        shared = nullptr;
        CloseHandle(handle);
        handle = nullptr;
        return false;
    }
    // A bridge restart may reuse a mapping JA still holds: continue its request sequence so JA never re-runs an old
    // one.
    if (shared->magic == w::magic) {
        nudge_seq = shared->k2.nudge_seq;
        acked = shared->ja.ack_seq;
    }
    shared->version = w::version;
    shared->size = sizeof(w::Shared);
    MemoryBarrier();
    shared->magic = w::magic;
    return true;
}
static void config(const wchar_t* ini) {
    cfg.enabled = GetPrivateProfileIntW(L"kja", L"freeze02", 0, ini) != 0;
    cfg.window_ms = std::clamp(GetPrivateProfileIntW(L"kja", L"freeze02_window_ms", 10000, ini), 2000u, 60000u);
    cfg.confirm_ms = std::clamp(GetPrivateProfileIntW(L"kja", L"freeze02_confirm_ms", 600, ini), 300u, 5000u);
    cfg.edge_ms = std::clamp(GetPrivateProfileIntW(L"kja", L"freeze02_edge_ms", 300, ini), 100u, 1000u);
    cfg.groundless_ms = std::clamp(GetPrivateProfileIntW(L"kja", L"freeze02_groundless_ms", 1200, ini), 0u, 10000u);
    cfg.still_m = float(std::clamp(GetPrivateProfileIntW(L"kja", L"freeze02_still_cm", 5, ini), 2u, 20u)) / 100.f;
    cfg.escape_m = float(std::clamp(GetPrivateProfileIntW(L"kja", L"freeze02_escape_cm", 30, ini), 10u, 200u)) / 100.f;
    cfg.cycle = GetPrivateProfileIntW(L"kja", L"freeze02_cycle", 1, ini) != 0;
    cfg.cycle_ms = std::clamp(GetPrivateProfileIntW(L"kja", L"freeze02_cycle_ms", 700, ini), 300u, 5000u);
    cfg.max_cycles = std::clamp(GetPrivateProfileIntW(L"kja", L"freeze02_max_cycles", 2, ini), 0u, 5u);
    cfg.cooldown_ms = std::clamp(GetPrivateProfileIntW(L"kja", L"freeze02_cooldown_ms", 1500, ini), 0u, 30000u);
    ja_grace = GetPrivateProfileIntW(L"kja", L"freeze02_ja_grace", 1, ini) != 0;
    grace_ms = std::clamp(GetPrivateProfileIntW(L"kja", L"freeze02_grace_ms", 2000, ini), 500u, 10000u);
    radius_cm = std::clamp(GetPrivateProfileIntW(L"kja", L"freeze02_radius_cm", 150, ini), 50u, 300u);
    min_cm = std::clamp(GetPrivateProfileIntW(L"kja", L"freeze02_min_cm", 25, ini), 5u, 100u);
    max_nudges = std::clamp(GetPrivateProfileIntW(L"kja", L"freeze02_max_nudges", 3, ini), 1u, 10u);
    hull_log = GetPrivateProfileIntW(L"kja", L"freeze02_hull_log", 1, ini) != 0;
    if (cfg.enabled) {
        int04_stuck_cfg.enabled = false;
        link_failed = !open_link();
    } // the watchdog replaces INT04 Stuck
    log("FREEZE02 config v001 enabled=%d link=%d window_ms=%u confirm_ms=%u edge_ms=%u still_cm=%.0f escape_cm=%.0f cycle=%d "
        "cycle_ms=%u max_cycles=%u cooldown_ms=%u groundless_ms=%u ja_grace=%d grace_ms=%u radius_cm=%u min_cm=%u max_nudges=%u "
        "hull_log=%d int04_unstick=%d",
        int(cfg.enabled), int(shared != nullptr), cfg.window_ms, cfg.confirm_ms, cfg.edge_ms,
        double(cfg.still_m) * 100.0, double(cfg.escape_m) * 100.0, int(cfg.cycle), cfg.cycle_ms, cfg.max_cycles,
        cfg.cooldown_ms, cfg.groundless_ms, int(ja_grace), grace_ms, radius_cm, min_cm, max_nudges, int(hull_log),
        int(int04_stuck_cfg.enabled));
}
static void publish() {
    if (!shared) return;
    w::Request r{};
    r.frame = ::frame;
    r.qpc = kja::now();
    r.flags = w::cfg_enabled | (ja_grace ? w::cfg_grace : 0u) | (hull_log ? w::cfg_hull_log : 0u);
    r.grace_ms = grace_ms;
    r.radius_cm = radius_cm;
    r.min_cm = req_min_cm ? req_min_cm : min_cm;
    r.max_nudges = max_nudges;
    r.nudge_seq = nudge_seq;
    r.why = why;
    r.force = force;
    const uint64_t now = GetTickCount64();
    if (target_at && now - target_at <= 15000) {
        for (int i = 0; i < 3; ++i) r.avoid[i] = target[i];
        r.have_avoid = 1;
    }
    w::put(shared->k2, r);
}
static void request(w::Why reason, uint32_t min_distance_cm) {
    if (++nudge_seq == 0) ++nudge_seq;
    why = reason;
    force = 1;
    req_min_cm = std::min(min_distance_cm, radius_cm);
    watch.expect_nudge(GetTickCount64());
}
static const char* keys_text(bool f, bool b, bool l, bool r, char (&out)[8]) {
    int n = 0;
    if (f) out[n++] = 'W';
    if (l) out[n++] = 'A';
    if (b) out[n++] = 'S';
    if (r) out[n++] = 'D';
    if (!n) out[n++] = '-';
    out[n] = 0;
    return out;
}
// One call per game frame, right after INT04's stuck block (which still counts the real hand-backs).
static void step(const kja_ja_block* j, bool peer, bool yielding, bool drawn) {
    if (!cfg.enabled) return;
    const uint64_t now = GetTickCount64();
    if (kja_int04_flow::state.have_target) {
        for (int i = 0; i < 3; ++i) target[i] = kja_int04_flow::state.target_pos[i];
        target_at = now;
    }
    if (control.requested && !requested_was) live_on_pending = true;
    requested_was = control.requested;
    if (cycle_pending && now - cycle_at > 6000) cycle_pending = false;
    const bool have = j && peer;
    if (int04_stuck.handbacks != handbacks_seen) {
        handbacks_seen = int04_stuck.handbacks;
        // Our own cycle first (its Live-on edge may fall between two frames of this call), then any other Live-on.
        const kja_freeze02::Kind kind = cycle_pending     ? kja_freeze02::Kind::cycle
                                        : live_on_pending ? kja_freeze02::Kind::live_on
                                                          : kja_freeze02::Kind::normal;
        const float k2_feet[3] = {host.feet.x, host.feet.y, host.feet.z};
        w::Why reason = w::Why::none;
        uint32_t distance_cm = min_cm;
        if (kind == kja_freeze02::Kind::cycle) {
            reason = w::Why::cycle;
            distance_cm = min_cm * (1u + watch.cycles);
        } else if (kind == kja_freeze02::Kind::live_on && watch.forced_f10(now, k2_feet, cfg))
            reason = w::Why::f10;
        watch.handback(now, kind);
        if (reason != w::Why::none) {
            watch.clear_evidence();
            request(reason, distance_cm);
        }
        live_on_pending = false;
        cycle_pending = false;
        log("FREEZE02 handback #%u kind=%s nudge=%s min_cm=%u feet=(%.3f,%.3f,%.3f) ja_flags=0x%x ground=%d below=%.2f legs=%d "
            "torso=%d pm_type=%d pm_flags=0x%x vel=(%.2f,%.2f,%.2f) ja_feet=(%.3f,%.3f,%.3f) target=%d",
            watch.handbacks, kja_freeze02::kind_name(kind), w::why_name(reason),
            reason != w::Why::none ? req_min_cm : 0u, k2_feet[0], k2_feet[1], k2_feet[2], have ? j->flags : 0u,
            have ? j->ground_entity : -2, have ? double(j->ground_below_m) : -1.0, have ? j->legs_anim : -1,
            have ? j->torso_anim : -1, have ? j->pm_type : -1, have ? unsigned(j->pm_flags) : 0u,
            have ? j->velocity_k2.x : 0.f, have ? j->velocity_k2.y : 0.f, have ? j->velocity_k2.z : 0.f,
            have ? j->feet_k2.x : 0.f, have ? j->feet_k2.y : 0.f, have ? j->feet_k2.z : 0.f,
            int(target_at && now - target_at <= 15000));
    }
    kja_freeze02::Input in;
    in.owned = control.active && output.player_owner == KJA_OWNER_JA && control.combat_mode == KJA_COMBAT_ACTION;
    in.scene = host.gui || host.paused || host.scripted_reason != 0;
    in.peer = have;
    in.yielding = yielding;
    const auto held = [](unsigned key) { return kja::bit(output.keys_down, key); };
    const bool kf = held(0x11u) || held(0xc8u), kb = held(0x1fu) || held(0xd0u), kl = held(0x1eu), kr = held(0x20u);
    in.keys = kf || kb || kl || kr;
    in.space = held(0x39u);
    in.lmb = (output.mouse_buttons & 1u) != 0;
    in.drawn = drawn;
    if (have) {
        in.paused = (j->flags & KJA_JA_PAUSED) != 0;
        in.following = (j->flags & KJA_JA_FOLLOWING) != 0;
        in.dead = (j->flags & KJA_JA_DEAD) != 0;
        in.in_air = (j->flags & KJA_JA_IN_AIR) != 0;
        in.acrobatic = (j->flags & (KJA_JA_WALL_MOVE | KJA_JA_ACROBATIC)) != 0;
        in.feet[0] = j->feet_k2.x;
        in.feet[1] = j->feet_k2.y;
        in.feet[2] = j->feet_k2.z;
        in.vz = j->velocity_k2.z;
        in.legs = j->legs_anim;
        in.torso = j->torso_anim;
    }
    const kja_freeze02::Decision d = watch.step(now, in, cfg);
    if (watch.escapes != escapes_seen) {
        escapes_seen = watch.escapes;
        log("FREEZE02 escaped #%u moved_m=%.2f after_ms=%llu", watch.handbacks, double(watch.escaped_m),
            now - watch.hb_at);
    }
    if (watch.expiries != expiries_seen) {
        expiries_seen = watch.expiries;
        log("FREEZE02 expired #%u window_ms=%u", watch.handbacks, cfg.window_ms);
    }
    char kt[8];
    keys_text(kf, kb, kl, kr, kt);
    const unsigned long long since = watch.hb_at ? now - watch.hb_at : 0ull;
    // F0: JA owns the body and it ignores the attempts.
    if (hull_log && in.owned && have && watch.immobile_ms >= cfg.evidence_ms &&
        (watch.armed || watch.steps || in.in_air) && now - hull_log_at >= 1000) {
        hull_log_at = now;
        log("FREEZE02 hull immobile_ms=%u keys=%s space=%d lmb=%d drawn=%d combat=%d armed=%d steps=%u flags=0x%x ground=%d "
            "below=%.2f legs=%d torso=%d pm_type=%d pm_flags=0x%x vz=%.2f feet=(%.3f,%.3f,%.3f) since_handback_ms=%llu",
            watch.immobile_ms, kt, int(in.space), int(in.lmb), int(drawn), int(host.in_combat), int(watch.armed),
            watch.steps, j->flags, j->ground_entity, double(j->ground_below_m), j->legs_anim, j->torso_anim, j->pm_type,
            unsigned(j->pm_flags), j->velocity_k2.z, j->feet_k2.x, j->feet_k2.y, j->feet_k2.z, since);
    }
    if (d.act == kja_freeze02::Act::nudge) {
        request(w::Why::watchdog, min_cm);
        log("FREEZE02 nudge #%u seq=%u min_cm=%u keys=%s edges=%u armed=%d groundless=%u flags=0x%x ground=%d legs=%d "
            "feet=(%.3f,%.3f,%.3f) since_handback_ms=%llu",
            watch.nudges, nudge_seq, req_min_cm, kt, watch.edge_credits, int(watch.armed), watch.groundless_acts,
            have ? j->flags : 0u, have ? j->ground_entity : -2, have ? j->legs_anim : -1, in.feet[0], in.feet[1],
            in.feet[2], since);
    } else if (d.act == kja_freeze02::Act::cycle) {
        cycle_pending = true;
        cycle_at = now;
        const int phase_was = int04_toggle_phase;
        if (int04_toggle_phase == 0) int04_toggle_phase = 1; // INT04's F10 off/on, one frame apart
        log("FREEZE02 cycle #%u of %u keys=%s since_nudge_ms=%llu since_handback_ms=%llu phase_was=%d", watch.cycles,
            cfg.max_cycles, kt, now - watch.step_at, since, phase_was);
    } else if (d.term != kja_freeze02::Term::none && d.term != kja_freeze02::Term::waiting &&
               d.term != kja_freeze02::Term::owned &&
               (watch.immobile_ms >= cfg.confirm_ms || d.term == kja_freeze02::Term::legs) &&
               decline_lines < 300 // Run-legs push
               && (d.term != decline_was ||
                   now - decline_log_at >= (d.term == kja_freeze02::Term::window ? 5000u : 1000u))) {
        ++decline_lines;
        decline_log_at = now;
        decline_was = d.term;
        log("FREEZE02 decline term=%s immobile_ms=%u keys=%s space=%d lmb=%d drawn=%d combat=%d armed=%d steps=%u cycles=%u "
            "flags=0x%x ground=%d legs=%d torso=%d vz=%.2f since_handback_ms=%llu",
            kja_freeze02::term_name(d.term), watch.immobile_ms, kt, int(in.space), int(in.lmb), int(drawn),
            int(host.in_combat), int(watch.armed), watch.steps, watch.cycles, have ? j->flags : 0u,
            have ? j->ground_entity : -2, have ? j->legs_anim : -1, have ? j->torso_anim : -1, double(in.vz), since);
    }
    if (shared) {
        w::Status st{};
        if (w::get(shared->ja, st) && st.ack_seq && st.ack_seq != acked) {
            acked = st.ack_seq;
            log("FREEZE02 ja result seq=%u result=%s moved_m=%.2f nudges=%u failures=%u handbacks=%u hull=0x%x ground=%d touch=%d "
                "feet=(%.3f,%.3f,%.3f)",
                st.ack_seq, w::result_name(st.result), double(st.moved_m), st.nudges, st.failures, st.handbacks,
                st.hull, st.ground, st.touch, st.feet[0], st.feet[1], st.feet[2]);
            if (st.result != w::Result::moved) watch.nudge_until = 0;
        }
    } else if (!link_failed && !open_link())
        link_failed = true;
    publish();
}
}
