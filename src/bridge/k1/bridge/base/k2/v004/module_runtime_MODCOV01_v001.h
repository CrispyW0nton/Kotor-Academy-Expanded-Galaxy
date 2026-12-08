#pragma once
#include "story_ownership_K1INTRO01_v001.h"
#include "../../protocol/kja_object_reconcile_OBJREC01_v001.h"
// marked "MODCOV01") + module coverage. Drop-in replacement: same namespace/types.
//     ("MODCOV01 CLASS ...") and in status();
// Every other READY rule (map name, content hash, settings, JA launch check) applies.
//   - MINIGAME refusal: a status=MINIGAME row, and, with [kja] module_minigame_gate=1 (default 1), any area whose client
//     CSWCArea+0x268 holds a CSWMiniGame (vtable 0x009A34E8; minigame_native_MODCOV01_v001.h), are held in K2 control
//     (reason minigame). A mini-game that appears or ends inside a visit is debounced (3 frames) and reclassified;
//   - the coverage notice (Notice): what to say when JKA mode cannot engage, on entry and on F10 ([kja] module_notice,
//     default 0 = log only; module_notice_ms, default 6000);
//   - wait_term(): names the module term of VERT05's "live-on waiting=" line (was always "menu").
// K2 per-module JA collision runtime (c007 Peragus). 2.0-only.
//  Rebase of MOD01b's K2 runtime (module_runtime_MOD01b_v002.h) onto the c006/c007 bridge, with:
//   - a manifest gate: only modules with a READY [manifest.<m>] row in kja_modules.ini (content hash verified at the
//     install location) ever REQUEST a JA map. Every other module is HELD in native KOTOR control (fail closed);
//   - a per-module Live gate: held => scripted LOADING reason (Authority + VERT05 stay K2, no NPC grants); a READY
//     module additionally needs JA's pose acknowledgement: ack_required() turns off VERT03's 1000 ms watchdog-plain
//     and the Authority's 1.5 s resume_forced for manifest modules (never for the legacy exemption);
//   - legacy exemption (default plcaa): no row needed while JA reports map kja_<module> (behaviour as before MODRT01);
//   - renewable READY: a JA process restart, a lost READY (JA stale past a grace), a timeout or a solid spawn opens a
//     new epoch instead of MOD01b's terminal HOLD (bounded retries; a JA restart while requesting just restarts the clock);
//   - no hook dependency (mode (b) of the c007 plan): invalidation on DLG01 loading/no_world, module/area change and a
//     snapshot loss longer than 750 ms. The VERT02 detours are not required, so safe_handoff=0 keeps working;
//   - early request: the REQUEST goes out on the second stable frame after a load while Live is wanted, i.e. during the
//     101PER wake cutscene, so JA's ~1 s map load is finished before DLG01 releases the player.
//  The MOD01b wire protocol v2 is unchanged (settings_flags bits are additive, see kja_module_MODRT01_v001.h).
//   - H1 engaged_ok(): once the epoch is READY and JA publishes this module's map, the bridge drops the strict ack
//     (watchdog-plain / resume_forced work as on plcaa); the ack stays required only while that is not proven;
//   - H2 the epoch counter is seeded per bridge session, so a JA that outlives a K2 relaunch never sees a reused epoch;
//   - M4 wake-up arming: a READY manifest epoch hands over only after the K2 pose was still (<1 cm, <0.01 rad) for
//     module_arm_ms (500) with no scripted reason; until then guard() keeps the LOADING reason ("MODRT01 ARM");
//   - L9 a malformed manifest never holds the legacy exemption; the snapshot fallback enters only on a module change.
//  after the area load (17:54:29.663), on the black post-load screen, 0.5 s BEFORE the wake cutscene raised its scripted
//  reason (17:54:30.170); JKA "engaged" invisibly and was dropped by the cutscene (LIVEDROP #1). A still pose does not
// prove the screen is up: the PC lies still through the black fade.
//   - scene path: a scene reason (dialogue, cutscene, stunt, movie) seen after the entry settles the visit when it is
//     released (reason back to 0). In c007 the cutscene held until 17:55:19.536, after the get-up (F29, t=235.5);
//   - quiet path: no scene within module_arm_quiet_ms (default 4000) of the entry settles it by time. c007's black screen
//     ended ~2.1 s after the entry (frames F25/F26), so a load with no opening script never arms on the fade.
//  The M4 arm (still pose, no scripted reason, module_arm_ms) is unchanged and still applies after the settle, so a
//  popup right after the cutscene (c007: 17:55:19.738-21.153) arms 500 ms after IT closes. A renewed epoch inside a
// settled visit only needs M4. Not proven offline [I]: a
//  get-up animation that outlives every scene reason (K2 animation state is not read); no K2 fade getter is RE'd.
//  The Authority is authority_MODRT02_v001.h (defect D2, DLG01 strict acknowledgement).
#ifndef KJA_MODRT01_TEST
#include "module_snapshot_MOD01b_v002.h"
#include "minigame_native_MODCOV01_v001.h"
#else
#include "../../protocol/kja_module_MOD01b_v001.h"
namespace kja_module_native_b {
bool snapshot(kja_mod_request&);
}
namespace kja_modcov_native {
int minigame();
} // 0 none, 1 swoop, 2 turret, 3 other
#endif
#include "module_manifest_MODRT01_v001.h"
#include "authority_MODRT02_v001.h"
#include "modcov_notice_MODCOV01_v001.h"
#include <cstdio>
#include <string>
#include <vector>
namespace kja_modrt {
using Log = void (*)(const char*, ...);
enum class Reason : uint32_t {
    none,
    waiting,
    manifest,
    no_row,
    not_ready,
    row_invalid,
    transform,
    content_missing,
    content_mismatch,
    disabled,
    config,
    missing,
    stale,
    no_collision,
    version,
    unqualified,
    bad_request,
    spawn_solid,
    timeout,
    peer_lost,
    legacy_map,
    mapping,
    limit,
    minigame,
    playtest_off
};
inline const char* name(Reason r) {
    static const char* n[] = {"none",        "waiting",     "manifest",        "no_row",           "not_ready",
                              "row_invalid", "transform",   "content_missing", "content_mismatch", "disabled",
                              "config",      "missing",     "stale",           "no_collision",     "version",
                              "unqualified", "bad_request", "spawn_solid",     "timeout",          "peer_lost",
                              "legacy_map",  "mapping",     "retry_limit",     "minigame",         "playtest_off"};
    return unsigned(r) < sizeof(n) / sizeof(*n) ? n[unsigned(r)] : "bad_reason";
}
// Reported by JA for an epoch: a new JA process may answer differently, so a JA restart renews them.
inline bool ja_side(Reason r) {
    return r >= Reason::missing && r <= Reason::peer_lost;
}
inline bool retryable(Reason r) {
    return r == Reason::bad_request || r == Reason::spawn_solid || r == Reason::timeout || r == Reason::peer_lost ||
           r == Reason::mapping;
}
enum class Phase : uint32_t { off, idle, held, requested, ready, legacy };
inline const char* name(Phase p) {
    static const char* n[] = {"off", "idle", "held", "requested", "ready", "legacy"};
    return unsigned(p) < 6 ? n[unsigned(p)] : "bad_phase";
}
enum class Kind : uint32_t { none, legacy, manifest, held };
inline const char* name(Kind k) {
    static const char* n[] = {"none", "legacy", "manifest", "held"};
    return unsigned(k) < 4 ? n[unsigned(k)] : "bad_kind";
}
struct Frame {
    bool wanted = false;   // Live Combat requested or saved ON (prewarm during cutscenes/dialogue)
    bool loading = false;  // DLG01 loading || no_world: the only native boundary this mode needs
    bool valid = false;    // host.player_valid
    bool ja_fresh = false; // main JA block fresh and RUNNING this frame
    kja_vec3 feet{};
    float yaw = 0;
    const char* ja_map = nullptr;         // JA's published mapname when ja_fresh
    const char* ja_stalled_map = nullptr; // Last valid main packet; never an ownership or pose grant.
    uint64_t ja_stalled_qpc = 0, ja_stalled_until = 0;
    const char* native_module = nullptr;
    uint32_t frame = 0, peer_pid = 0;
    uint64_t qpc = 0, peer_created = 0; // VERT05 worker's JA process identity (0 = unknown)
    uint32_t reason = 0;                // Host.scripted_reason before guard (DLG01 incl. Pause/GUI), for wake-up arming
};
inline uint64_t native_clock() {
    return GetTickCount64();
}
struct Runtime {
    // configuration ([kja] keys in kja_bridge.ini) ----
    bool enabled = false, ack_setting = true;
    Log log = nullptr;
    wchar_t config[MAX_PATH]{};
    uint32_t retry_max = 3, retry_ms = 2000, peer_retry_max = 10, peer_retry_ms = 500, snapshot_grace_ms = 750,
             ready_grace_ms = 3000; // Was 1500
    float retry_move_m = .5f;
    uint64_t (*clock_ms)() = native_clock;
    // state. Requests are 65,632 bytes: members only, never on the game-thread stack ----
    kja_mod::Mapping mapping;
    kja_mod_request req{}, last{};
    bool have_last = false;
    uint64_t next_file_probe = 0;
    Manifest manifest;
    Row row;
    kja_modb::Settings settings;
    bool settings_ok = false;
#ifdef _WIN32
    ContentCache cache;
#endif
    char module[32]{};
    uint32_t area = ~0u, signature = 0, stable = 0;
    Kind kind = Kind::none;
    Phase phase = Phase::off;
    Reason reason = Reason::waiting;
    bool terminal = false;
    std::string detail;
    std::string hold_note; // The module row's x_hold text ("" = none), on the HOLD line
    uint32_t epoch = 0, ready_epoch = 0;
    bool need_epoch = true;
    const char* cause = "entry";
    uint64_t began = 0, waited = 0, clock_last = 0;
    kja_vec3 epoch_spawn{};
    float epoch_yaw = 0;
    uint32_t retries = 0, peer_retries = 0;
    uint64_t retry_at = 0;
    bool need_move = false;
    kja_vec3 failed_spawn{};
    // Internal spawn retry evidence; no MOD01b wire change.
    std::vector<kja_mod_object> collision_objects, failed_collision_objects, collision_scratch;
    bool collision_valid = false, failed_collision_valid = false;
    uint32_t collision_frames = 0, collision_frame = 0;
    bool have_collision_frame = false;
    uint32_t peer_pid = 0;
    uint64_t peer_created = 0;
    uint64_t snapshot_lost_at = 0, ready_lost_at = 0;
    bool same_stall_logged = false;
    uint32_t hold_logged_epoch = ~0u;
    Reason hold_logged = Reason::none;
    uint32_t engaged_epoch = 0;
    bool legacy_ok = true, legacy_logged = false, legacy_engaged = false, violation_logged = false;
    char fallback_held[32]{}; // L9
    uint32_t arm_ms = 500;
    uint64_t stable_since = 0;
    kja_vec3 stable_feet{};
    float stable_yaw = 0;
    bool have_stable = false, armed = false; // M4
    uint32_t arm_quiet_ms = 4000;
    uint64_t entered_at = 0;
    bool scene_seen = false, settled = false;
    uint32_t scene_reason = 0;
    uint64_t calm_since = 0;
    bool arm_moving = true; // No scripted reason since (moving does not restart it)
    kja_intro::Entry entry_scene{};
    uint32_t last_story_reason = 0;
    const char* settle_cause = "none";
    uint32_t wait_logged_epoch = ~0u;
    // counters for status/tests
    uint32_t requests = 0, readies = 0, holds = 0, renews = 0, engages = 0, snapshot_warnings = 0;
    // MODCOV01 ----
    bool playtest = false, minigame_gate = true; // [kja] module_playtest (default 0), module_minigame_gate (default 1)
    std::vector<std::string> playtest_rows;
    bool tier_playtest = false;
    int minigame_type = 0, minigame_pending = 0;
    uint32_t minigame_frames = 0, minigame_holds = 0; // native CSWMiniGame of the current area
    uint32_t visit = 0;                               // ++ per enter: the notice's visit key
    uint32_t raw_reason = 0;
    bool raw_valid = false, raw_loading = true; // this frame's Frame before guard (notice "control")
    kja_modcov::Notice notice;
    char wait_text[112]{};
    bool is_playtest_row(const char* m) const {
        for (const auto& r : playtest_rows)
            if (r == m) return true;
        return false;
    }

    bool read_text(std::string& text) const {
        FILE* f = nullptr;
        text.clear();
        if (_wfopen_s(&f, config, L"rb") || !f) return false;
        char buffer[4096];
        size_t n;
        while ((n = fread(buffer, 1, sizeof(buffer), f)) != 0) {
            text.append(buffer, n);
            if (text.size() > 65536) break;
        }
        fclose(f);
        return text.size() <= 65536;
    }
    void load_manifest() {
        std::string text;
        manifest = Manifest{};
        if (GetFileAttributesW(config) == INVALID_FILE_ATTRIBUTES) {
            manifest.present = false;
            return;
        }
        if (!read_text(text)) {
            manifest.present = true;
            manifest.ok = false;
            manifest.error = "read_failed";
            return;
        }
        parse_manifest(text, manifest);
        settings_ok = false;
        // With [kja] module_playtest=1 they are promoted to READY here (so classify, begin and every content/settings
        // check run unchanged); otherwise they stay not_ready. Remembered either way for the class/notice.
        playtest_rows.clear();
        for (auto& r : manifest.rows)
            if (r.status == "PLAYTEST") {
                playtest_rows.push_back(r.module);
                if (playtest) r.status = "READY";
            }
    }
    bool load_settings(const char* m) {
        std::string text;
        settings = kja_modb::Settings{};
        settings_ok = read_text(text) && kja_modb::parse_ini(text, m, settings);
        return settings_ok;
    }
    // directory = bridge directory (<K2>\patches). bridge_ini may be null (tests).
    void configure(const wchar_t* directory, const wchar_t* bridge_ini, Log logger) {
        log = logger;
        wchar_t campaign[16]{};
        char selected[16]{};
        if (bridge_ini)
            GetPrivateProfileStringW(L"kja", L"campaign", L"k2", campaign, 16, bridge_ini);
        else
            wcscpy_s(campaign, L"k2");
        for (unsigned i = 0; i < 15 && campaign[i]; ++i) selected[i] = campaign[i] < 128 ? char(campaign[i]) : '?';
        const bool k1_enabled = bridge_ini && GetPrivateProfileIntW(L"kja", L"k1_campaign_runtime", 0, bridge_ini) != 0;
        kja_modb::campaign_session.bind(selected, k1_enabled);
        swprintf_s(config, L"%s\\%s", directory,
                   kja_modb::campaign_session.campaign == kja_modb::Campaign::k2 ? L"kja_modules.ini"
                                                                                 : L"kja_modules_k1.ini");
        // H2: epochs are unique per bridge session. Low 8 bits stay free for this session's epochs; never 0.
        epoch = uint32_t(GetTickCount64() & 0xfffffu) << 8;
        if (!epoch) epoch = 1u << 8;
        const bool present = GetFileAttributesW(config) != INVALID_FILE_ATTRIBUTES;
        const int v = bridge_ini ? int(GetPrivateProfileIntW(L"kja", L"module_runtime", -1, bridge_ini)) : -1;
        enabled = v < 0 ? present : v != 0;
        if (kja_modb::campaign_session.campaign != kja_modb::Campaign::k2)
            enabled = true; // selected K1 cannot bypass a missing manifest
        if (bridge_ini) {
            ack_setting = GetPrivateProfileIntW(L"kja", L"module_ack_required", 1, bridge_ini) != 0;
            retry_max = std::min(10u, GetPrivateProfileIntW(L"kja", L"module_retry_max", 3, bridge_ini));
            retry_ms = std::clamp(int(GetPrivateProfileIntW(L"kja", L"module_retry_ms", 2000, bridge_ini)), 250, 60000);
            arm_ms = std::min(5000u, GetPrivateProfileIntW(L"kja", L"module_arm_ms", 500, bridge_ini)); // M4
            arm_moving = GetPrivateProfileIntW(L"kja", L"module_arm_moving", 1, bridge_ini) != 0;
            arm_quiet_ms = std::min(15000u, GetPrivateProfileIntW(L"kja", L"module_arm_quiet_ms", 4000, bridge_ini));
            playtest = GetPrivateProfileIntW(L"kja", L"module_playtest", 0, bridge_ini) != 0;
            minigame_gate = GetPrivateProfileIntW(L"kja", L"module_minigame_gate", 1, bridge_ini) != 0;
            notice.display = GetPrivateProfileIntW(L"kja", L"module_notice", 0, bridge_ini) != 0;
            notice.show_ms =
                std::clamp(GetPrivateProfileIntW(L"kja", L"module_notice_ms", 6000, bridge_ini), 1500u, 20000u);
        }
        phase = enabled ? Phase::idle : Phase::off;
        if (!enabled) {
            if (log)
                log("MODRT01 config enabled=0 source=%s: no module gate (bridge behaviour unchanged)",
                    v < 0 ? "no-manifest" : "ini");
            return;
        }
        load_manifest();
        unsigned ready = 0, developer_ready = 0;
        for (const auto& r : manifest.rows) {
            const Row* hit = nullptr;
            std::string why;
            if (classify(manifest, r.module.c_str(), hit, why) != RowState::ready) continue;
            if (kja_modb::campaign_session.campaign == kja_modb::Campaign::k1 &&
                kja_modb::k1_developer_foundry(r.module.c_str())) {
                if (playtest && is_playtest_row(r.module.c_str()) && verify(*hit) == Reason::none) ++developer_ready;
            } else {
                ++ready;
                verify(*hit);
            }
        }
        std::string legacy;
        for (const auto& l : manifest.legacy) {
            if (!legacy.empty()) legacy += ",";
            legacy += l;
        }
        if (log)
            log("MODRT01 config enabled=1 source=%s manifest=%ls present=%d ok=%d error=%s profile=%s rows=%u ready=%u developer_ready=%u legacy=%s verify=%d ack_required=%d retry_max=%u retry_ms=%u arm_ms=%u epoch_base=%u arm_quiet_ms=%u runtime=modcov01",
                v < 0 ? "manifest" : "ini", config, int(manifest.present), int(manifest.ok),
                manifest.error.empty() ? "none" : manifest.error.c_str(),
                manifest.profile.empty() ? "none" : manifest.profile.c_str(), unsigned(manifest.rows.size()), ready,
                developer_ready, legacy.empty() ? "none" : legacy.c_str(), int(manifest.verify), int(ack_setting),
                retry_max, retry_ms, arm_ms, epoch, arm_quiet_ms);
        std::string pt, mg;
        for (const auto& r : manifest.rows) {
            std::string* t = r.status == "MINIGAME" ? &mg : is_playtest_row(r.module.c_str()) ? &pt : nullptr;
            if (t) {
                if (!t->empty()) *t += ",";
                *t += r.module;
            }
        }
        if (log)
            log("MODCOV01 config playtest=%d playtest_rows=%s minigame_gate=%d minigame_rows=%s notice=%d notice_ms=%u",
                int(playtest), pt.empty() ? "none" : pt.c_str(), int(minigame_gate), mg.empty() ? "none" : mg.c_str(),
                int(notice.display), notice.show_ms);
    }
    Reason verify(const Row& r) {
#ifdef _WIN32
        const auto c = cache.check(manifest, r);
        if (log && (cache.last_hashed || c != Content::ok))
            log("MODRT01 VERIFY module=%s content=%s bytes=%llu ms=%llu result=%s", r.module.c_str(), r.content.c_str(),
                static_cast<unsigned long long>(cache.last_bytes), static_cast<unsigned long long>(cache.last_ms),
                c == Content::ok         ? "ok"
                : c == Content::missing  ? "missing"
                : c == Content::mismatch ? "mismatch"
                                         : "unverified(verify_content=0)");
        return c == Content::missing    ? Reason::content_missing
               : c == Content::mismatch ? Reason::content_mismatch
                                        : Reason::none;
#else
        (void)r;
        return Reason::none;
#endif
    }
    bool held() const { return enabled && phase != Phase::ready && phase != Phase::legacy; }
    bool ready() const { return enabled && phase == Phase::ready; }
    // Manifest modules need JA's acknowledgement of K2's pose: no watchdog-plain, no resume_forced.
    bool ack_required() const { return enabled && ack_setting && kind != Kind::legacy; }
    // H1: READY for this epoch AND JA publishes this module's map: K2 READY already needed kja_mod_identity on that
    // map, so the bridge uses ack_required&&!engaged_ok(ja_map) and the plain hand-off rules apply. Unknown map = not
    // ok.
    bool engaged_ok(const char* ja_map) const {
        return enabled && phase == Phase::ready && ja_map && row.map == ja_map;
    }
    // M4: a READY manifest epoch not yet engaged waits for the arm (still pose, no scripted reason).
    bool arming() const {
        return enabled && kind == Kind::manifest && phase == Phase::ready && engaged_epoch != epoch && !armed;
    }
    void guard(kja::HostState& h, bool wanted) const {
        // A reason keeps Authority, the VERT reverse transaction and DLG01's resume out of JA control. K2 input stays
        // native.
        if (enabled && wanted && (held() || arming()) && !h.scripted_reason) h.scripted_reason = KJA_SCRIPT_LOADING;
    }
    // M4: the anchor moves (and the clock restarts) on >=1 cm / >=0.01 rad from it, any scripted reason, or no player.
    void track_pose(const Frame& f, uint64_t now) {
        if (!calm_since || !f.valid || f.loading || f.reason) calm_since = now;
        float dyaw = std::fabs(f.yaw - stable_yaw);
        if (dyaw > 3.14159265f) dyaw = 6.28318531f - dyaw;
        const float dx = f.feet.x - stable_feet.x, dy = f.feet.y - stable_feet.y, dz = f.feet.z - stable_feet.z;
        if (!have_stable || !f.valid || f.loading || f.reason || !(dx * dx + dy * dy + dz * dz < 1e-4f) ||
            !(dyaw < .01f)) {
            stable_since = now;
            stable_feet = f.feet;
            stable_yaw = f.yaw;
            have_stable = f.valid;
        }
    }
    static bool scene(uint32_t reason) { return kja_intro::scene(reason); }
    void settle(const Frame& f, uint64_t now) {
        if (!module[0]) return;
        if (kja_intro::scene(f.reason) && last_story_reason != f.reason) {
            if (!settled && !last_story_reason && log)
                log("MODRT01 SCENE module=%s reason=%u entry_ms=%llu: arm waits for its release", module, f.reason,
                    static_cast<unsigned long long>(now >= entered_at ? now - entered_at : 0));
            last_story_reason = f.reason;
            if (log)
                log("K1INTRO01 scene module=%s frame=%u phase=native reason=%u entry_settled=%d", module, f.frame,
                    f.reason, int(settled));
        } else if (!f.reason && last_story_reason) {
            if (log)
                log("K1INTRO01 scene module=%s frame=%u phase=control reason=%u entry_settled=%d", module, f.frame,
                    last_story_reason, int(settled));
            last_story_reason = 0;
        }
        if (settled) return;
        entry_scene.observe(f.reason, now);
        scene_seen = entry_scene.active || entry_scene.completed;
        scene_reason = entry_scene.active ? entry_scene.active : entry_scene.completed;
        if (!entry_scene.may_release(f.reason, now, arm_quiet_ms)) return;
        settle_cause = entry_scene.completed ? "scene_released" : "quiet";
        settled = true;
        if (log)
            log("K1INTRO01 entry-release module=%s frame=%u cause=%s reason=%u quiet_ms=%llu", module, f.frame,
                settle_cause, scene_reason, static_cast<unsigned long long>(now - entry_scene.quiet_since));
        if (log)
            log("MODRT01 SETTLE module=%s cause=%s scene_reason=%u entry_ms=%llu", module, settle_cause, scene_reason,
                static_cast<unsigned long long>(now - entered_at));
    }
    void arm(const Frame& f, uint64_t now) {
        if (f.reason && engaged_epoch != epoch) armed = false; // a scene before the hand-off re-arms afterwards
        if (!arming() || f.reason || !f.valid) return;
        // Once the visit has settled (the black screen and any opening scene are over), arm_ms without any scripted
        // reason arms too.
        const bool still = now - stable_since >= arm_ms,
                   calm = arm_moving && settled && calm_since && now - calm_since >= arm_ms;
        if (!still && !calm) return;
        if (!settled) {
            if (log && wait_logged_epoch != epoch) {
                wait_logged_epoch = epoch;
                log("MODRT01 ARM wait epoch=%u module=%s stable_ms=%llu entry_ms=%llu scene=%d quiet_ms=%u -> hand-off held",
                    epoch, module, static_cast<unsigned long long>(now - stable_since),
                    static_cast<unsigned long long>(now - entered_at), int(scene_seen), arm_quiet_ms);
            }
            return;
        }
        if (log && !still)
            log("ARMMOVE50 armed while moving module=%s calm_ms=%llu stable_ms=%llu", module,
                static_cast<unsigned long long>(now - calm_since), static_cast<unsigned long long>(now - stable_since));
        armed = true;
        if (log)
            log("MODRT01 ARM epoch=%u module=%s stable_ms=%llu reason=0 settle=%s entry_ms=%llu -> hand-off allowed",
                epoch, module, static_cast<unsigned long long>(now - stable_since), settle_cause,
                static_cast<unsigned long long>(now - entered_at));
    }
    void put(const kja_mod_request& r) {
        if (mapping.open(true)) kja_mod::put(mapping.data->request, r);
        memcpy(&last, &r, sizeof(last));
        have_last = true;
    }
    void publish_empty(const Frame& f) {
        memset(&req, 0, sizeof(req));
        req.frame = f.frame;
        req.qpc = f.qpc;
        req.settings_flags = KJA_MODRT_HELD;
        if (mapping.open(true)) kja_mod::put(mapping.data->request, req);
        have_last = false;
    }
    void hold_log() {
        if (!log || (hold_logged_epoch == epoch && hold_logged == reason)) return;
        hold_logged_epoch = epoch;
        hold_logged = reason;
        ++holds;
        log("MODRT01 HOLD module=%s epoch=%u kind=%s reason=%s detail=%s retry=%s x_hold=\"%s\" -> K2 control",
            module[0] ? module : "none", epoch, name(kind), name(reason), detail.empty() ? "none" : detail.c_str(),
            terminal ? "no" : (need_epoch ? "scheduled" : "waiting"), hold_note.c_str());
    }
    static bool collision_sample(const kja_mod_request& r, std::vector<kja_mod_object>& out) {
        out.clear();
        if (!(r.flags & KJA_MOD_OBJECTS_VALID) || r.object_count > KJA_MOD_OBJECTS) return false;
        for (uint32_t i = 0; i < r.object_count; ++i) {
            auto o = r.objects[i];
            if (!o.object_id || (o.kind != KJA_MOD_DOOR && o.kind != KJA_MOD_PLACEABLE) ||
                !std::isfinite(o.position.x) || !std::isfinite(o.position.y) || !std::isfinite(o.position.z) ||
                !std::isfinite(o.yaw))
                return false;
            if ((r.flags & KJA_MOD_OBJECTS_COMPLETE) &&
                (!o.tag_hash || (o.kind == KJA_MOD_PLACEABLE && !o.resref_hash)))
                return false;
            o.reserved[0] = o.reserved[1] = 0;
            if (o.position.x == 0) o.position.x = 0;
            if (o.position.y == 0) o.position.y = 0;
            if (o.position.z == 0) o.position.z = 0;
            if (o.yaw == 0) o.yaw = 0;
            out.push_back(o);
        }
        std::sort(out.begin(), out.end(),
                  [](const kja_mod_object& a, const kja_mod_object& b) { return a.object_id < b.object_id; });
        for (size_t i = 1; i < out.size(); ++i)
            if (out[i - 1].object_id == out[i].object_id) return false;
        return true;
    }
    static bool same_collision(const std::vector<kja_mod_object>& a, const std::vector<kja_mod_object>& b) {
        return a.size() == b.size() && (a.empty() || !memcmp(a.data(), b.data(), a.size() * sizeof(kja_mod_object)));
    }
    void collision_frame_sample(const Frame& f) {
        // Reuse bounded vector capacity; never stack-allocate a full request.
        auto& next = collision_scratch;
        collision_valid = collision_sample(req, next);
        const bool complete = collision_valid && (req.flags & KJA_MOD_OBJECTS_COMPLETE) && !f.reason;
        const bool same = collision_valid && same_collision(collision_objects, next);
        if (!complete) {
            collision_frames = 0;
            have_collision_frame = false;
        } else if (!same || !have_collision_frame) {
            collision_frames = 1;
            collision_frame = f.frame;
            have_collision_frame = true;
        } else {
            const uint32_t delta = f.frame - collision_frame;
            if (delta) {
                collision_frames = delta < 0x80000000u ? std::min(2u, collision_frames + 1) : 1;
                collision_frame = f.frame;
            }
        }
        collision_objects.swap(next);
    }
    void boundary(const char* why) {
        if (module[0] && log)
            log("MODRT01 BOUNDARY cause=%s module=%s epoch=%u phase=%s", why, module, epoch, name(phase));
        module[0] = 0;
        area = ~0u;
        kind = Kind::none;
        phase = Phase::idle;
        reason = Reason::waiting;
        terminal = false;
        detail.clear();
        hold_note.clear();
        ready_epoch = 0;
        need_epoch = true;
        stable = 0;
        snapshot_lost_at = 0;
        ready_lost_at = 0;
        same_stall_logged = false;
        collision_objects.clear();
        failed_collision_objects.clear();
        collision_scratch.clear();
        collision_valid = failed_collision_valid = false;
        collision_frames = 0;
        have_collision_frame = false;
    }
    void enter(const char* m, uint32_t a, const Frame& f) {
        boundary("enter");
        strcpy_s(module, m);
        area = a;
        stable = 0;
        need_epoch = true;
        cause = "entry";
        retries = peer_retries = 0;
        retry_at = 0;
        need_move = false;
        engaged_epoch = 0;
        legacy_ok = true;
        legacy_logged = legacy_engaged = violation_logged = false;
        hold_logged_epoch = ~0u;
        hold_logged = Reason::none;
        entered_at = clock_ms();
        entry_scene.reset(entered_at);
        last_story_reason = 0;
        scene_seen = false;
        settled = arm_quiet_ms == 0;
        scene_reason = 0;
        settle_cause = settled ? "v001" : "none";
        wait_logged_epoch = ~0u;
        armed = false; // A new visit never shows the previous module's arm (begin resets it again per epoch)
        load_manifest();
        const Row* hit = nullptr;
        std::string why;
        const auto s = classify(manifest, m, hit, why);
        detail = why;
        hold_note = hit ? hit->hold : std::string();
        if (s == RowState::ready) {
            kind = Kind::manifest;
            row = *hit;
        } else if ((s == RowState::no_row || !manifest.ok) && manifest.legacy_exempt(m))
            kind = Kind::legacy; // L9: also when malformed
        else {
            kind = Kind::held;
            terminal = true;
            reason = s == RowState::no_row      ? (manifest.present ? Reason::no_row : Reason::manifest)
                     : s == RowState::not_ready ? Reason::not_ready
                     : s == RowState::transform ? Reason::transform
                                                : Reason::row_invalid;
            // A MINIGAME row is a mini-game refusal;
            if (s == RowState::not_ready && hit)
                reason = hit->status == "MINIGAME"   ? Reason::minigame
                         : hit->status == "PLAYTEST" ? Reason::playtest_off
                                                     : reason;
        }
        if (kind == Kind::manifest) {
            if (!load_settings(m)) {
                kind = Kind::held;
                terminal = true;
                reason = Reason::config;
                detail = "kja_modb_settings";
            } else if (!settings.enabled || !settings.force_fallback.empty()) {
                kind = Kind::held;
                terminal = true;
                reason = Reason::disabled;
                detail = settings.enabled ? "force_fallback" : "enabled=0";
            }
        }
        if (kja_modb::campaign_session.campaign != kja_modb::Campaign::k2) {
            const bool developer = kja_modb::k1_developer_foundry(m);
            const char* off = kja_modb::campaign_session.campaign == kja_modb::Campaign::invalid
                                  ? "campaign_disabled_or_conflict"
                              : !kja_modb::k1_runtime_module(m) ? "unknown_k1_module"
                                                                : kja_modb::k1_off_reason(m);
            if (!off && developer && (!playtest || !is_playtest_row(m))) off = "developer_foundry_playtest_required";
            if (!off && developer && kind == Kind::legacy) off = "developer_foundry_manifest_required";
            if (off) {
                kind = Kind::held;
                terminal = true;
                reason = Reason::disabled;
                detail = off;
                hold_note = off;
            }
        }
        // One visit per enter; the area's native mini-game (if any) refuses JKA whatever the manifest says.
        ++visit;
        minigame_frames = 0;
        minigame_pending = 0;
        tier_playtest = kind == Kind::manifest && is_playtest_row(m);
        minigame_type = minigame_gate ? kja_modcov_native::minigame() : 0;
        if (minigame_type) {
            kind = Kind::held;
            terminal = true;
            reason = Reason::minigame;
            tier_playtest = false;
            why = "minigame_native_type_" + std::to_string(minigame_type);
            detail = why;
        }
        if (log) {
            if (kind == Kind::manifest)
                log("MODRT01 MODULE module=%s area=%u kind=manifest map=%s content=%s generator=%s spawn_listed=%d%s",
                    m, a, row.map.c_str(), row.content.c_str(), row.generator.empty() ? "none" : row.generator.c_str(),
                    int(row.has_spawn),
                    row.has_spawn && std::fabs(f.feet.x - row.spawn[0]) < .05f &&
                            std::fabs(f.feet.y - row.spawn[1]) < .05f
                        ? " entry=listed_spawn"
                        : "");
            else
                log("MODRT01 MODULE module=%s area=%u kind=%s detail=%s", m, a, name(kind), why.c_str());
        }
        phase = kind == Kind::legacy ? Phase::legacy : Phase::held;
        if (log)
            log("MODCOV01 CLASS module=%s visit=%u class=%s reason=%s tier=%s minigame=%d", m, visit,
                kja_modcov::name(cls()), kind == Kind::held ? name(reason) : "none",
                tier_playtest            ? "playtest"
                : kind == Kind::manifest ? "ready"
                                         : "none",
                minigame_type);
    }
    // MODCOV01 ----
    kja_modcov::Cls cls() const {
        using C = kja_modcov::Cls;
        if (!enabled) return C::off;
        if (!module[0]) return C::none;
        if (kind == Kind::legacy) return C::legacy; // plcaa: behaviour as before MODRT01, never a coverage notice
        if (minigame_type || reason == Reason::minigame) return C::minigame;
        if (kind == Kind::manifest && !(terminal && phase == Phase::held))
            return tier_playtest ? C::playtest : C::ready;
        return C::held; // held kind, or a manifest epoch that failed terminally (retry_limit, content, config)
    }
    // The module term of VERT05's "live-on waiting=" line while this runtime's guard supplies the scripted reason.
    const char* wait_term() {
        const auto c = cls();
        // refused -> module_held/module_minigame; READY but waiting for the wake-up arm -> module_arming.
        const char* term = c == kja_modcov::Cls::minigame ? "module_minigame"
                           : kja_modcov::refused(c)       ? "module_held"
                           : held()                       ? "module_loading"
                           : arming()                     ? "module_arming"
                                                          : "module_gate";
        snprintf(wait_text, sizeof(wait_text), "%s module=%s class=%s reason=%s", term, module[0] ? module : "none",
                 kja_modcov::name(c), name(reason));
        return wait_text;
    }
    // Once per bridge frame, after tick/guard and the VERT05 step: the coverage notice (log always; draw when enabled).
    bool notice_step(bool wanted, uint64_t now) {
        kja_modcov::View v;
        v.module = module;
        v.cls = cls();
        v.reason = name(reason);
        v.visit = visit;
        v.settled = settled;
        v.control = raw_valid && !raw_loading && !raw_reason;
        v.minigame_type = minigame_type;
        return notice.step(v, wanted, now, log);
    }
    // A native mini-game that appears or ends inside a visit (debounced: 3 consecutive frames agree).
    void minigame_frame(const Frame& f) {
        if (!minigame_gate || !module[0]) return;
        const int t = kja_modcov_native::minigame();
        if (t == minigame_type) {
            minigame_frames = 0;
            minigame_pending = t;
            return;
        }
        if (t != minigame_pending) {
            minigame_pending = t;
            minigame_frames = 0;
        }
        if (++minigame_frames < 3) return;
        const int was = minigame_type;
        minigame_frames = 0;
        if (log)
            log("MODCOV01 MINIGAME module=%s type=%d was=%d -> %s", module, t, was,
                t ? "K2 control (held)" : "reclassify");
        if (t) {
            minigame_type = t;
            ++minigame_holds;
            kind = Kind::held;
            terminal = true;
            need_epoch = false;
            phase = Phase::held;
            ready_epoch = 0;
            reason = Reason::minigame;
            tier_playtest = false;
            detail = "minigame_native_type_" + std::to_string(t);
            hold_log();
        } else {
            char m[32];
            strcpy_s(m, module);
            const uint32_t a = area;
            enter(m, a, f);
        } // the mini-game ended: classify the area again
    }
    void renew(const char* why, uint64_t now) {
        if (log)
            log("MODRT01 RENEW module=%s old_epoch=%u cause=%s phase=%s reason=%s", module, epoch, why, name(phase),
                name(reason));
        ready_epoch = 0;
        phase = Phase::held;
        reason = Reason::waiting;
        terminal = false;
        need_epoch = true;
        need_move = false;
        retry_at = now;
        cause = why;
        ready_lost_at = 0;
        same_stall_logged = false;
        ++renews;
    }
    void fail(Reason r, uint64_t now, const char* why) {
        ready_epoch = 0;
        phase = Phase::held;
        reason = r;
        detail = why ? why : "";
        ready_lost_at = 0;
        same_stall_logged = false;
        if (retryable(r)) {
            const bool peer = r == Reason::peer_lost;
            uint32_t& n = peer ? peer_retries : retries;
            const uint32_t cap = peer ? peer_retry_max : retry_max;
            if (n < cap) {
                ++n;
                need_epoch = true;
                terminal = false;
                retry_at = now + (peer ? peer_retry_ms : retry_ms);
                need_move = r == Reason::spawn_solid;
                failed_spawn = epoch_spawn;
                failed_collision_valid = need_move && collision_valid;
                if (failed_collision_valid)
                    failed_collision_objects = collision_objects;
                else
                    failed_collision_objects.clear();
                collision_frames = 0;
                have_collision_frame = false;
                cause = peer                       ? "peer_lost"
                        : r == Reason::timeout     ? "retry_timeout"
                        : r == Reason::spawn_solid ? "retry_spawn"
                                                   : "retry";
                hold_log();
                return;
            }
            detail = std::string(name(r)) + "_retries_exhausted";
            reason = Reason::limit;
        }
        need_epoch = false;
        terminal = true;
        hold_log();
    }
    bool peer_was_fresh = false;
    void observe_peer(const Frame& f, uint64_t now) {
        const bool arrived = f.ja_fresh && !peer_was_fresh;
        peer_was_fresh = f.ja_fresh;
        if (arrived && f.wanted && !f.reason && kind == Kind::manifest && terminal && reason == Reason::limit &&
            (detail == "timeout_retries_exhausted" || detail == "peer_lost_retries_exhausted" ||
             detail == "mapping_retries_exhausted")) {
            peer_retries = 0;
            retries = 0;
            renew("peer_became_ready", now);
        }
        if (!f.peer_pid) return;
        const bool changed =
            peer_pid && (f.peer_pid != peer_pid || (f.peer_created && peer_created && f.peer_created != peer_created));
        peer_pid = f.peer_pid;
        peer_created = f.peer_created;
        if (!changed || kind != Kind::manifest) return;
        // A devmap reloads JA's game DLL (frame counter resets) but keeps the process: only a new PID/birth renews.
        if (phase == Phase::requested) {
            began = now;
            waited = 0;
            if (log)
                log("MODRT01 RENEW module=%s epoch=%u cause=peer_restart (same epoch, clock reset)", module, epoch);
            return;
        }
        if (phase == Phase::ready ||
            (phase == Phase::held && (reason == Reason::waiting || ja_side(reason) || reason == Reason::limit))) {
            peer_retries = 0;
            retries = 0;
            renew("peer_restart", now);
        }
    }
    static Reason from_state(uint32_t s) {
        switch (s) {
            case KJA_MOD_MISSING: return Reason::missing;
            case KJA_MOD_STALE: return Reason::stale;
            case KJA_MOD_NO_COLLISION: return Reason::no_collision;
            case KJA_MOD_VERSION_MISMATCH: return Reason::version;
            case KJA_MOD_DISABLED: return Reason::disabled;
            case KJA_MOD_BAD_REQUEST: return Reason::bad_request;
            case KJA_MOD_SPAWN_SOLID: return Reason::spawn_solid;
            case KJA_MOD_UNQUALIFIED: return Reason::unqualified;
            case KJA_MOD_OBJECT_MISMATCH: return Reason::bad_request;
            default: return Reason::none;
        }
    }
    void begin(const Frame& f, uint64_t now) {
        if (++epoch == 0) ++epoch;
        need_epoch = false;
        began = now;
        waited = 0;
        clock_last = now;
        epoch_spawn = f.feet;
        epoch_yaw = f.yaw;
        ready_epoch = 0;
        armed = false;
        phase = Phase::requested;
        reason = Reason::waiting;
        terminal = false;
        detail.clear();
        ++requests;
        // The manifest/settings may have been updated (generator output dropped in): re-read and re-verify per epoch.
        load_manifest();
        const Row* hit = nullptr;
        std::string why;
        if (classify(manifest, module, hit, why) != RowState::ready) {
            kind = Kind::held;
            reason = Reason::row_invalid;
            detail = why;
            terminal = true;
            need_epoch = false;
            phase = Phase::held;
            hold_log();
            return;
        }
        row = *hit;
        if (!load_settings(module)) {
            reason = Reason::config;
            detail = "kja_modb_settings";
            terminal = true;
            phase = Phase::held;
            hold_log();
            return;
        }
        const Reason c = verify(row);
        if (c != Reason::none) {
            reason = c;
            detail = row.content;
            terminal = true;
            phase = Phase::held;
            hold_log();
            return;
        }
        if (log)
            log("MODRT01 REQUEST epoch=%u module=%s map=%s objects=%u cause=%s spawn=(%.4f,%.4f,%.4f) yaw=%.4f retries=%u/%u peer_retries=%u timeout_ms=%u",
                epoch, module, row.map.c_str(), req.object_count, cause, f.feet.x, f.feet.y, f.feet.z, f.yaw, retries,
                retry_max, peer_retries, settings.hold_timeout_ms);
    }
    void tick(const Frame& f) {
        if (!enabled) return;
        raw_reason = f.reason;
        raw_valid = f.valid;
        raw_loading = f.loading; // Notice "control" (before guard)
        const uint64_t now = clock_ms();
        observe_peer(f, now);
        track_pose(f, now);
        if (f.loading) {
            if (module[0]) boundary("loading");
            publish_empty(f);
            return;
        }
        memset(&req, 0, sizeof(req));
        req.frame = f.frame;
        req.qpc = f.qpc;
        req.spawn = f.feet;
        req.yaw = f.yaw;
        const bool have = f.valid && kja_module_native_b::snapshot(req) && kja_mod::pose_valid(req) &&
                          req.object_count <= KJA_MOD_OBJECTS;
        if (!have) {
            collision_valid = false;
            collision_frames = 0;
            have_collision_frame = false;
            if (!snapshot_lost_at) snapshot_lost_at = now;
            // A single failed native read must not drop READY (JA would leave live for that frame and a renewal would
            // devmap again). Re-publish the last request; only a sustained loss is a boundary.
            if (have_last && module[0] && now - snapshot_lost_at < snapshot_grace_ms) {
                last.flags &= ~KJA_MOD_OBJECTS_COMPLETE;
                last.frame = f.frame;
                last.qpc = f.qpc;
                if (mapping.open(true)) kja_mod::put(mapping.data->request, last);
                return;
            }
            if (f.valid && f.native_module && kja_modb::name_valid(f.native_module) &&
                manifest.legacy_exempt(f.native_module)) {
                if (snapshot_warnings < 4 && log) {
                    ++snapshot_warnings;
                    log("MODRT01 SNAPSHOT unavailable native_module=%s -> legacy without objects", f.native_module);
                }
                // L9: enter only on a module change, never per frame (a module that is not legacy here, e.g. one with a
                // READY row that needs the snapshot, is remembered and held below without re-entering).
                if (strcmp(module, f.native_module) && strcmp(fallback_held, f.native_module))
                    enter(f.native_module, 0, f);
                if (kind == Kind::legacy && !strcmp(module, f.native_module)) {
                    memset(&req, 0, sizeof(req));
                    req.frame = f.frame;
                    req.qpc = f.qpc;
                    req.spawn = f.feet;
                    req.yaw = f.yaw;
                    strcpy_s(req.module, module);
                    legacy_frame(f);
                    return;
                }
                strcpy_s(fallback_held, f.native_module);
            }
            if (f.valid && snapshot_warnings < 4 && log && now - snapshot_lost_at >= snapshot_grace_ms && !module[0]) {
                ++snapshot_warnings;
                log("MODRT01 SNAPSHOT unavailable native_module=%s -> held (no objects, no REQUEST)",
                    f.native_module ? f.native_module : "none");
            }
            if (module[0]) boundary("snapshot_lost");
            publish_empty(f);
            return;
        }
        // Native scene/pause samples preserve presence but cannot establish a new deletion. Replay above explicitly
        // clears completeness as well.
        if (f.reason) req.flags &= ~KJA_MOD_OBJECTS_COMPLETE;
        snapshot_lost_at = 0;
        fallback_held[0] = 0;
        bool enter_now = req.area_id != area || strcmp(module, req.module);
        if (!enter_now && f.wanted && !f.reason && !minigame_type && terminal && now >= next_file_probe) {
            next_file_probe = now + 2000;
            if (kind == Kind::held && (!manifest.present || manifest.error == "read_failed")) {
                std::string text;
                enter_now = read_text(text); // Normal enter repeats classification and all pins.
            } else if (kind == Kind::manifest && reason == Reason::content_missing && verify(row) == Reason::none) {
                renew("content_available", now);
            }
        }
        if (enter_now) enter(req.module, req.area_id, f);
        settle(f, now);
        minigame_frame(f); // A mini-game that starts/ends inside the visit
        uint32_t s = 2166136261u;
        for (uint32_t i = 0; i < req.object_count; ++i)
            s ^= req.objects[i].object_id * 16777619u + req.objects[i].kind; // order independent
        stable = s == signature ? stable + 1 : 1;
        signature = s;
        if (kind == Kind::legacy) {
            legacy_frame(f);
            return;
        }
        if (kind != Kind::manifest) {
            phase = Phase::held;
            hold_log();
            req.epoch = 0;
            req.flags = f.wanted ? KJA_MOD_ENABLED : 0u;
            req.object_count = 0;
            req.settings_flags = KJA_MODRT_HELD;
            put(req);
            return;
        }
        collision_frame_sample(f);
        if (need_epoch && !terminal) {
            const float dx = f.feet.x - failed_spawn.x, dy = f.feet.y - failed_spawn.y, dz = f.feet.z - failed_spawn.z;
            const bool moved = !need_move || dx * dx + dy * dy + dz * dz >= retry_move_m * retry_move_m;
            const bool changed = need_move && reason == Reason::spawn_solid && failed_collision_valid &&
                                 collision_valid && collision_frames >= 2 && !f.reason &&
                                 !same_collision(collision_objects, failed_collision_objects);
            if (f.wanted && stable >= 2 && now >= retry_at && (moved || changed)) {
                if (changed && !moved && log)
                    log("MODRT01 SPAWN_RETRY module=%s cause=collision_changed objects=%u retries=%u/%u", module,
                        req.object_count, retries, retry_max);
                begin(f, now);
            } else {
                phase = Phase::held;
                if (reason != Reason::waiting) hold_log();
            }
        }
        if (phase != Phase::requested && phase != Phase::ready) {
            req.epoch = epoch;
            req.flags = f.wanted ? KJA_MOD_ENABLED : 0u;
            req.object_count = 0;
            req.settings_flags = KJA_MODRT_MANIFEST | KJA_MODRT_HELD;
            put(req);
            return;
        }
        // READY acknowledges the epoch's entry position, not a moving player's later feet.
        req.epoch = epoch;
        req.spawn = epoch_spawn;
        req.yaw = epoch_yaw;
        req.spawn_search_m = settings.spawn_search_m;
        req.door_open_at = settings.door_open_at;
        req.hold_timeout_ms = settings.hold_timeout_ms;
        req.flags = (f.wanted ? KJA_MOD_ENABLED : 0u) | KJA_MOD_LOAD_FINISHED |
                    (req.flags & (KJA_MOD_OBJECTS_VALID | KJA_MOD_OBJECTS_COMPLETE));
        req.settings_flags = KJA_MODRT_MANIFEST | (phase == Phase::ready ? KJA_MODRT_READY : 0u);
        put(req);
        // OFF time never consumes the READY deadline (wall cap included); READY is kept for the next re-arm.
        if (!f.wanted) {
            if (phase == Phase::requested && now >= clock_last) began += now - clock_last;
            clock_last = now;
            arm(f, now);
            return;
        }
        evaluate(f, now);
        arm(f, now);
    }
    void legacy_frame(const Frame& f) {
        if (f.ja_map) {
            const std::string expected = kja_modb::map_name(module);
            legacy_ok = !strcmp(f.ja_map, expected.c_str());
        } // unknown keeps the last answer
        phase = legacy_ok ? Phase::legacy : Phase::held;
        reason = legacy_ok ? Reason::none : Reason::legacy_map;
        if (legacy_ok && !legacy_logged && log) {
            legacy_logged = true;
            log("MODRT01 LEGACY module=%s map=%s: no epoch, behaviour as before MODRT01", module,
                kja_modb::map_name(module).c_str());
        }
        if (!legacy_ok) {
            detail = f.ja_map ? f.ja_map : "unknown";
            hold_log();
        } else {
            hold_logged = Reason::none;
            hold_logged_epoch = ~0u;
        }
        req.epoch = 0;
        req.flags = (f.wanted ? KJA_MOD_ENABLED : 0u) | KJA_MOD_LOAD_FINISHED |
                    (req.flags & (KJA_MOD_OBJECTS_VALID | KJA_MOD_OBJECTS_COMPLETE));
        req.settings_flags = legacy_ok ? KJA_MODRT_LEGACY : (KJA_MODRT_LEGACY | KJA_MODRT_HELD);
        put(req);
    }
    void evaluate(const Frame& f, uint64_t now) {
        if (!mapping.data) {
            fail(mapping.incompatible ? Reason::version : Reason::mapping, now, "module_mapping");
            return;
        }
        if (mapping.incompatible) {
            fail(Reason::version, now, "module_mapping_version");
            return;
        }
        Reason e = Reason::none;
        kja_mod_status engine{}, game{};
        bool match = false, fresh = false, spawn_valid = false, game_epoch = false, game_ready = false;
        if (kja_mod::read(mapping.data->engine, engine) && engine.epoch == epoch) e = from_state(engine.state);
        if (kja_mod::read(mapping.data->game, game) && game.epoch == epoch) {
            game_epoch = true;
            game_ready = game.state == KJA_MOD_READY;
            // Old-map BAD_REQUEST during devmap is transient, never terminal.
            if (game.state != KJA_MOD_BAD_REQUEST) {
                const Reason g = from_state(game.state);
                if (g != Reason::none) e = g;
            }
            match = kja_mod_identity(req, game);
            fresh = kja_mod::fresh(game.qpc);
            if (match) {
                const float dx = game.spawn.x - req.spawn.x, dy = game.spawn.y - req.spawn.y;
                // A horizontal ring candidate is not a qualified K2 placement.
                spawn_valid = std::isfinite(dx) && std::isfinite(dy) && std::isfinite(game.spawn.z) &&
                              std::fabs(game.spawn.z - req.spawn.z) <= .05f && dx * dx + dy * dy <= 1e-6f;
                if (fresh && !spawn_valid) e = Reason::spawn_solid;
            }
        }
        if (e != Reason::none) {
            fail(e, now, phase == Phase::ready ? "ja_status_after_ready" : "ja_status");
            clock_last = now;
            return;
        }
        if (match && fresh) {
            if (phase != Phase::ready) {
                phase = Phase::ready;
                ready_epoch = epoch;
                reason = Reason::none;
                ++readies;
                retries = 0;
                if (log)
                    log("MODRT01 READY epoch=%u module=%s map=%s matched=%u unmatched=%u wait_ms=%llu", epoch, module,
                        game.map, game.matched_objects, game.missing_objects,
                        static_cast<unsigned long long>(now - began));
            }
            if (same_stall_logged && log)
                log("MODRT01 RECOVER epoch=%u module=%s hole_ms=%llu retained_visit=1", epoch, module,
                    static_cast<unsigned long long>(now - ready_lost_at));
            same_stall_logged = false;
            ready_lost_at = 0;
            clock_last = now;
            return;
        }
        if (phase == Phase::ready) {
            // JA restarted on this epoch (QUEUED again) or answers another map: lost now. Otherwise a short JA stall
            // (load hitch, focus) keeps READY for ready_grace_ms; VERT04/VERT05 own peer health meanwhile.
            const bool contradiction = game_epoch && !game_ready;
            if (!ready_lost_at)
                ready_lost_at = now;
            else if (clock_last && now > clock_last + 400)
                ready_lost_at =
                    std::min(now, ready_lost_at + (now - clock_last)); // Our own K2 hitch is not the peer's silence
            const auto qpc = kja_mod::now();
            const auto stamp_gap =
                game.qpc > f.ja_stalled_qpc ? game.qpc - f.ja_stalled_qpc : f.ja_stalled_qpc - game.qpc;
            // Same previously engaged collision map and two closely timed last valid packets. The main heartbeat may be
            // stale, so leave motion and pose handoff to VERT05. Stop retaining by the original peer-dead clock, even
            // if both producers stay silent.
            const bool same_stall = engaged_epoch == epoch && match && spawn_valid && f.ja_stalled_map &&
                                    row.map == f.ja_stalled_map && game.qpc && game.qpc <= qpc && f.ja_stalled_qpc &&
                                    f.ja_stalled_qpc <= qpc && qpc < f.ja_stalled_until &&
                                    stamp_gap <= kja_mod::freq() * KJA_STALE_MS / 1000;
            if (same_stall && now - ready_lost_at >= ready_grace_ms && !same_stall_logged) {
                same_stall_logged = true;
                if (log) log("MODRT01 RETAIN epoch=%u module=%s cause=same_peer_frame_stall map_only=1", epoch, module);
            }
            if (contradiction || (!same_stall && now - ready_lost_at >= ready_grace_ms)) {
                if (log)
                    log("MODRT01 LOST epoch=%u module=%s cause=%s", epoch, module,
                        contradiction ? "ja_epoch_not_ready" : "ja_status_stale");
                fail(Reason::peer_lost, now, contradiction ? "ja_epoch_not_ready" : "ja_status_stale");
            }
            clock_last = now;
            return;
        }
        // Requested: the deadline only advances while JA is alive (a JA devmap/restart is not JA refusing).
        if (f.ja_fresh && now >= clock_last) waited += now - clock_last;
        clock_last = now;
        const uint64_t wall = std::max<uint64_t>(30000, uint64_t(settings.hold_timeout_ms) * 4);
        if (waited >= settings.hold_timeout_ms || now - began >= wall)
            fail(Reason::timeout, now, waited >= settings.hold_timeout_ms ? "hold_timeout_ms" : "wall_cap");
    }
    void live(bool active, const char* via) {
        if (!enabled) return;
        if (active && held() && !violation_logged && log) {
            violation_logged = true;
            log("MODRT01 VIOLATION active while held module=%s phase=%s reason=%s", module[0] ? module : "none",
                name(phase), name(reason));
        }
        if (active && phase == Phase::ready && engaged_epoch != epoch) {
            engaged_epoch = epoch;
            ++engages;
            if (log)
                log("MODRT01 ENGAGE epoch=%u module=%s map=%s via=%s", epoch, module, row.map.c_str(),
                    via && *via ? via : "unknown");
        }
        if (active && phase == Phase::legacy && !legacy_engaged) {
            legacy_engaged = true;
            ++engages;
            if (log)
                log("MODRT01 ENGAGE epoch=0 module=%s map=kja_%s via=legacy:%s", module, module,
                    via && *via ? via : "unknown");
        }
    }
    void status() const {
        if (log)
            log("MODRT01 status enabled=%d module=%s kind=%s phase=%s reason=%s detail=%s epoch=%u ready_epoch=%u ack_required=%d armed=%d requests=%u readies=%u holds=%u renews=%u engages=%u settled=%d settle=%s",
                int(enabled), module[0] ? module : "none", name(kind), name(phase), name(reason),
                detail.empty() ? "none" : detail.c_str(), epoch, ready_epoch, int(ack_required()), int(armed), requests,
                readies, holds, renews, engages, int(settled), settle_cause);
        if (log)
            log("MODCOV01 status class=%s tier=%s minigame=%d minigame_holds=%u visit=%u playtest=%d minigame_gate=%d notice=%d notices=%u last=\"%s\"",
                kja_modcov::name(cls()), tier_playtest ? "playtest" : "none", minigame_type, minigame_holds, visit,
                int(playtest), int(minigame_gate), int(notice.display), notice.raised, notice.text);
    }
};
}
