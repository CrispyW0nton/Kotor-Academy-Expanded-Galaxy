// Bridge glue for kja_b2z (handback_z_B2HANDZ_v002.h). 2.0-only.
//  Supersedes handback_bridge_B2HANDZ_v001.inl (never include both). Included once in bridge_v004.cpp (anonymous namespace)
//  after FREEZE02's inl. Game thread only.
// b2z_config(ini) (first b2z_frame) [kja] handback_z + bounds
//    b2z_live(...)          from takeover(): JA's last (grounded) feet per creature + the K2-valid JA anchor (every 100 ms)
//    b2z_frame()            after peer05_step(): K2-owned player anchor samples (+ one "k2-feet" line per load/area change or
//                           flip), JA->K2 edge checks (per creature: a party switch keeps the old leader's check), and the
//                           honest end of a K2->JA hold that lasts handback_z_hold_ms: Live off via HANDOFF02's fallback with
//                           reason unsafe-ground (class unavailable: no auto-retry, no "JA not running"/"missed" text)
//    b2z_authority_check()  control (kja_b2z::Authority) hook: the DL13 resume / lease / classic release / TELEPORT re-sync
//                           gate in plain mode (production GUI03 safe_handoff=0). Safe mode: Runtime::to_ja gates every hand-off.
//  The VERT05 live-on half lives in kja_handoff::Runtime::to_ja (b2z_gate).
void peer05_fallback(const char* why); // handoff_bridge_HANDOFF02_v001.inl, later in this anonymous namespace
void b2z_visible(kja_vec3 p) {
    handoff_visible(p);
}
bool b2z_configured = false;
void b2z_config(const wchar_t* ini) {
    auto& c = handoff.b2z.cfg;
    kja_b2z::Config n;
    n.enabled = GetPrivateProfileIntW(L"kja", L"handback_z", 1, ini) != 0;
    n.radius = float(std::clamp(int(GetPrivateProfileIntW(L"kja", L"handback_z_radius_cm", 80, ini)), 5, 300)) / 100.f;
    n.step_up = float(std::clamp(int(GetPrivateProfileIntW(L"kja", L"handback_z_up_cm", 35, ini)), 0, 200)) / 100.f;
    n.step_down = float(std::clamp(int(GetPrivateProfileIntW(L"kja", L"handback_z_down_cm", 60, ini)), 0, 400)) / 100.f;
    n.return_max =
        float(std::clamp(int(GetPrivateProfileIntW(L"kja", L"handback_z_return_cm", 800, ini)), 0, 6400)) / 100.f;
    n.guard_ms = uint32_t(std::clamp(int(GetPrivateProfileIntW(L"kja", L"handback_z_guard_ms", 3000, ini)), 0, 60000));
    n.anchor_max =
        float(std::clamp(int(GetPrivateProfileIntW(L"kja", L"handback_z_anchor_cm", 250, ini)), 10, 800)) / 100.f;
    n.loose_radius =
        float(std::clamp(int(GetPrivateProfileIntW(L"kja", L"handback_z_loose_cm", 80, ini)), 0, 300)) / 100.f;
    n.hold_ms = uint32_t(std::clamp(int(GetPrivateProfileIntW(L"kja", L"handback_z_hold_ms", 3000, ini)), 250, 60000));
    const bool ok = kja_b2z::valid(n);
    c = ok ? n : kja_b2z::Config{};
    handoff.b2z_visible = b2z_visible;
    log("B2HANDZ config v002 GROUND50 enabled=%d radius_cm=%.0f up_cm=%.0f down_cm=%.0f ref_cm=%.0f return_cm=%.0f guard_ms=%u anchor_cm=%.0f loose_cm=%.0f link_cm=%.0f hold_ms=%u authority_gate=%d%s",
        int(c.enabled), double(c.radius * 100.f), double(c.step_up * 100.f), double(c.step_down * 100.f),
        double(c.ref_radius * 100.f), double(c.return_max * 100.f), c.guard_ms, double(c.anchor_max * 100.f),
        double(c.loose_radius * 100.f), double(c.link_step * 100.f), c.hold_ms, int(control.ground_check != nullptr),
        ok ? "" : " (invalid keys: defaults)");
}
void b2z_live(uint32_t id, uintptr_t creature, const kja_ja_block& j) {
    if (console01_noclip_active() || !handoff.b2z.cfg.enabled || !creature)
        return; // CONSOLE01 explicit flight has no ground anchor
    const uint32_t area = *reinterpret_cast<const uint32_t*>(creature + 0x90);
    kja_b2z_native::Env env;
    env.thread = game_thread;
    env.actor = id;
    env.area = area;
    env.visible = b2z_visible;
    handoff.b2z.live(env, id, area, j.feet_k2, (j.flags & KJA_JA_ON_GROUND) != 0, GetTickCount64());
}
// the Authority gate (plain mode) ----
bool b2z_auth_latched = false;
uint64_t b2z_auth_next = 0, b2z_auth_logged_at = 0;
kja_b2z::How b2z_auth_logged = kja_b2z::How::none;
bool b2z_authority_check(kja::HostState& h) {
    if (console01_noclip_active()) {
        b2z_auth_latched = false;
        handoff.b2z.holding = false;
        return false;
    } // CONSOLE01 explicit flight only
    auto& g = handoff.b2z;
    if (!g.cfg.enabled || handoff.enabled || GetCurrentThreadId() != game_thread) return false;
    const uint64_t now = GetTickCount64();
    if (b2z_auth_latched && now < b2z_auth_next)
        return true; // an unresolved hold re-checks every retry_ms (native work bounded)
    uint32_t id = 0, area = 0;
    kja_vec3 native{};
    if (!kja_b2z_native::player(game_thread, id, area, native)) {
        b2z_auth_latched = false;
        return false;
    } // the Authority's NO_PLAYER path
    kja_b2z_native::Env env;
    env.thread = game_thread;
    env.actor = id;
    env.area = area;
    env.visible = b2z_visible;
    kja_vec3 feet = h.feet; // the pose the Authority would hand JA (K2's own feet while K2 owns the body)
    const kja_vec3 from = feet;
    const auto r = g.authority(env, feet, id, area, now);
    if (r.how == kja_b2z::How::kept) {
        b2z_auth_latched = false;
        return false;
    }
    if (r.how != b2z_auth_logged || r.committed || now - b2z_auth_logged_at >= 1000) {
        log("B2HANDZ authority result=%s why=%s state=%s actor=%08x area=%08x from=(%.5f,%.5f,%.5f) to=(%.5f,%.5f,%.5f) moved_m=%.3f dz_m=%.3f link=%s tried=%d links=%d repairs=%u holds=%u hold_ms=%llu",
            kja_b2z::name(r.how), r.why,
            control.resume_wait    ? "resume"
            : control.script_hold  ? "script-end"
            : control.classic_hold ? "release"
                                   : "resync",
            id, area, from.x, from.y, from.z, feet.x, feet.y, feet.z, double(r.moved), double(r.dz), r.link, r.tried,
            r.links, g.auth_repairs, g.auth_holds, static_cast<unsigned long long>(g.holding ? now - g.hold_since : 0));
        b2z_auth_logged = r.how;
        b2z_auth_logged_at = now;
    }
    if (r.committed) {
        h.feet = feet;
        host.feet = feet;
        b2z_auth_latched = false;
        return true;
    } // JA follows the repaired point first (DL13 resume)
    b2z_auth_latched = true;
    b2z_auth_next = now + g.cfg.retry_ms;
    return true;
}
const bool b2z_authority_hooked =
    (control.ground_check = b2z_authority_check, true); // control (kja_b2z::Authority) is defined above
// per frame ----
uint64_t b2z_hold_logged[2]{};
void b2z_edge_check(kja_b2z::Edge& s, uint32_t player, uint64_t now) {
    auto& g = handoff.b2z;
    kja_b2z_native::Env env;
    env.thread = game_thread;
    env.actor = s.ref.actor;
    env.area = s.ref.area;
    env.visible = b2z_visible;
    kja_vec3 cur{};
    if (!env.position(cur)) {
        s.armed = false;
        log("B2HANDZ live-off skipped actor=%08x reason=creature-unavailable", s.ref.actor);
        return;
    }
    const auto r = g.check(env, s, cur, now);
    const unsigned slot = unsigned(&s - g.edges);
    if (r.how == kja_b2z::How::hold && b2z_hold_logged[slot] == s.armed_at + 1)
        return; // one hold line per edge (+ the expiry line)
    if (r.how == kja_b2z::How::hold) b2z_hold_logged[slot] = s.armed_at + 1;
    log("B2HANDZ live-off result=%s why=%s actor=%08x player=%08x from=(%.5f,%.5f,%.5f) to=(%.5f,%.5f,%.5f) moved_m=%.3f dz_m=%.3f grounded_edge=%d link=%s tried=%d links=%d committed=%d kept=%u repaired=%u holds=%u",
        kja_b2z::name(r.how), r.why, s.ref.actor, player, cur.x, cur.y, cur.z, r.point.x, r.point.y, r.point.z,
        double(r.moved), double(r.dz), int(s.ref.grounded_edge), r.link, r.tried, r.links, int(r.committed), g.kept,
        g.repaired, g.holds);
    if (r.committed && player == s.ref.actor) host.feet = r.point; // the rest of this frame sees the K2-valid point
}
void b2z_frame() {
    // Loaded on the first frame, not in initialize. The gates' defaults equal the INI-less configuration, so no earlier
    // gate can disagree with an absent key.
    if (!b2z_configured) {
        b2z_configured = true;
        wchar_t ini[MAX_PATH];
        path(ini, L"kja_bridge.ini");
        b2z_config(ini);
    }
    auto& g = handoff.b2z;
    if (!g.cfg.enabled) return;
    if (console01_noclip_active()) {
        g.ref = {};
        g.k2 = {};
        for (auto& s : g.edges) s = {};
        g.was_owned = false;
        g.holding = false;
        b2z_auth_latched = false;
        return;
    } // CONSOLE01; ordinary ground checks unchanged
    const uint64_t now = GetTickCount64();
    const uint32_t player = kja_b2z_native::player_id(game_thread);
    // K2 drives the player body this frame: its K2-valid feet are the anchor for later K2->JA gates (KOTOR travel,
    // load).
    if (output.player_owner != KJA_OWNER_JA) {
        uint32_t id = 0, area = 0;
        kja_vec3 feet{};
        if (kja_b2z_native::player(game_thread, id, area, feet)) {
            kja_b2z_native::Env env;
            env.thread = game_thread;
            env.actor = id;
            env.area = area;
            env.visible = b2z_visible;
            bool changed = false;
            const int s = g.k2_sample(env, id, area, feet, now, &changed);
            if (s >= 0 && changed)
                log("B2HANDZ k2-feet actor=%08x area=%08x feet=(%.5f,%.5f,%.5f) grounded=%d samples=%u (first K2-owned sample after a load/area/leader change, or a flip)",
                    id, area, feet.x, feet.y, feet.z, s, g.k2_samples);
        }
    }
    const int event = g.frame(output.player_owner == KJA_OWNER_JA, player, now);
    if (g.dropped_actor)
        log("B2HANDZ live-off dropped actor=%08x reason=superseded (two newer edges pending)", g.dropped_actor);
    if (event == 1) {
        const auto& r0 = g.ref;
        bool ge = false;
        for (const auto& s : g.edges)
            if (s.armed && s.armed_at == now && s.ref.actor == r0.actor) ge = s.ref.grounded_edge;
        log("B2HANDZ edge actor=%08x area=%08x player=%08x grounded_edge=%d last=(%.5f,%.5f,%.5f) ground=(%.5f,%.5f,%.5f) ground_age_ms=%llu anchor=%d anchor_age_ms=%llu",
            r0.actor, r0.area, player, int(ge), r0.last.x, r0.last.y, r0.last.z, r0.ground.x, r0.ground.y, r0.ground.z,
            static_cast<unsigned long long>(r0.valid ? now - r0.ground_at : 0), int(r0.anchor.valid),
            static_cast<unsigned long long>(r0.anchor.valid ? now - r0.anchor.when : 0));
    }
    if (event == 2)
        log("B2HANDZ live-off expired holds=%u commit_failures=%u: K2 keeps the body; the K2->JA gates still refuse a groundless point",
            g.holds, g.commit_failures);
    for (auto& s : g.edges)
        if (g.due(s, now)) b2z_edge_check(s, player, now);
    // A K2->JA hold (Runtime gate or Authority gate) that never resolves: end Live honestly instead of a ready-timeout.
    if (g.hold_expired(now) && control.requested) {
        log("B2HANDZ hold expired actor=%08x hold_ms=%llu why=%s gate_holds=%u authority_holds=%u: Live off (unsafe-ground); walk in KOTOR mode and toggle Live",
            g.hold_actor, static_cast<unsigned long long>(now - g.hold_since), g.hold_why, g.gate_holds, g.auth_holds);
        g.holding = false;
        b2z_auth_latched = false;
        peer05_fallback("unsafe-ground");
    }
}
