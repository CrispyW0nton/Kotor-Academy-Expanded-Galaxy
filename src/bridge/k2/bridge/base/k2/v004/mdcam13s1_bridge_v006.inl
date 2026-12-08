// Included after camera/stability/FP native definitions. No mode-switch, body-transform, damage, game-clock, time-scale
// or pause-bit writer.
namespace mdcam13s1b {
bool presets = false, aim = false, photo_enabled = false, kill_enabled = false, free_enabled = false,
     aim_claimed = false, duel_enabled = false;
float duel_raw = 0;
uint64_t duel_last = 0;
int height = 0, shoulder = 0, sent_height = 999, sent_shoulder = 999;
uint32_t ja_frame = 0;
uint64_t neck_until = 0;
volatile LONG exit_requested = 0, input_photo = 0;
mdcam13s1::Photo photo;
uint32_t scope_epoch = 0, scope_actor = 0;
uintptr_t scope_module = 0;
int pending_pause = 0;
uint64_t pending_at = 0;
uint64_t motion_at = 0, kill_at = 0;
uint32_t kill_seen = 0, kill_epoch = 0, kill_actor = 0, kill_area = 0;
bool kill_seeded = false;
kja_vec3 photo_pos{}, photo_origin{}, kill_point{};
float photo_yaw = 0, photo_elev = 0;
bool photo_pose = false;
uint32_t photo_render_frame = 0;
bool faulted = false;
struct Lease {
    uintptr_t mod = 0, cam = 0;
    uint32_t epoch = 0;
    float base[7]{}, written[7]{}, ov_base_p[3]{}, ov_base_q[4]{};
    uint32_t ov_base = 0;
    bool active = false;
} lease;
bool key(unsigned dik) {
    bool down = false;
    AcquireSRWLockShared(&input_lock);
    down = kja::bit(keys, dik);
    ReleaseSRWLockShared(&input_lock);
    return down;
}
bool controls() {
    for (unsigned k : {0x11u, 0x1fu, 0x1eu, 0x20u, 0x10u, 0x12u, 0xc8u, 0xd0u, 0xcbu, 0xcdu})
        if (key(k)) return true;
    return false;
}
bool scene_ok() {
    const auto s = kja_script::read();
    return !s.gui && !s.party && !s.approach && !s.loading && !s.no_world && !s.server_dialogue && !s.client_dialogue &&
           !s.cutscene && !s.movie && !s.stunt;
}
bool context() {
    return native_enabled && control.requested && control.combat_mode == KJA_COMBAT_ACTION && host.foreground &&
           !failed && !faulted && scene_ok();
}
void restore() {
    if (!lease.active) return;
    __try {
        const uintptr_t mod = cam_module(), cam = mod ? *reinterpret_cast<uintptr_t*>(mod + 0x40) : 0;
        if (mod == lease.mod && cam == lease.cam && handoff.epoch == lease.epoch && cam &&
            *reinterpret_cast<uintptr_t*>(cam) == 0x98c45c) {
            if (!memcmp(reinterpret_cast<void*>(cam + 0xa8), lease.written, 28))
                memcpy(reinterpret_cast<void*>(cam + 0xa8), lease.base, 28);
            if (!memcmp(reinterpret_cast<void*>(0xa32a58), lease.written, 12) &&
                !memcmp(reinterpret_cast<void*>(0xa32a70), lease.written + 3, 16)) {
                memcpy(reinterpret_cast<void*>(0xa32a58), lease.ov_base_p, 12);
                memcpy(reinterpret_cast<void*>(0xa32a70), lease.ov_base_q, 16);
                MemoryBarrier();
                *reinterpret_cast<volatile uint32_t*>(0xa32a54) = lease.ov_base;
                override_on = lease.ov_base != 0;
            }
            ++camera_override_version;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
    lease = Lease{};
}
bool write(uintptr_t mod, uintptr_t cam, kja_vec3 pos, const float q[4]) {
    if (lease.active || !kja::finite(pos)) return false;
    float norm = 0;
    for (int i = 0; i < 4; ++i) {
        if (!std::isfinite(q[i])) return false;
        norm += q[i] * q[i];
    }
    if (norm < .99f || norm > 1.01f) return false;
    lease.mod = mod;
    lease.cam = cam;
    lease.epoch = handoff.epoch;
    memcpy(lease.base, reinterpret_cast<void*>(cam + 0xa8), 28);
    memcpy(lease.ov_base_p, reinterpret_cast<void*>(0xa32a58), 12);
    memcpy(lease.ov_base_q, reinterpret_cast<void*>(0xa32a70), 16);
    lease.ov_base = *reinterpret_cast<uint32_t*>(0xa32a54);
    memcpy(lease.written, &pos, 12);
    memcpy(lease.written + 3, q, 16);
    lease.active = true; // restore even after a later write faults
    memcpy(reinterpret_cast<void*>(cam + 0xa8), lease.written, 28);
    memcpy(reinterpret_cast<void*>(0xa32a58), &pos, 12);
    memcpy(reinterpret_cast<void*>(0xa32a70), q, 16);
    MemoryBarrier();
    *reinterpret_cast<volatile uint32_t*>(0xa32a54) = 1;
    override_on = true;
    ++camera_override_version;
    return true;
}
// Existing retail scene-ray adapter. Five swept rays conservatively sample a 0.11m camera extent; this is NOT an exact
// box sweep and is still a native test gate.
bool move(kja_vec3 desired, kja_vec3& out) {
    if (!cam03b::s.scene || cam03b::s.mod != scope_module) return false;
    cam03b::Trace t{};
    t.scene = cam03b::s.scene;
    t.exclude = cam_player_body();
    bool ok = false;
    __try {
        cam03b::trace_begin(t);
        float fraction = 1.f;
        const kja_cam03::V3 a{photo_pos.x, photo_pos.y, photo_pos.z}, b{desired.x, desired.y, desired.z};
        const auto delta = kja_cam03::sub(b, a);
        const float len2 = kja_cam03::dot(delta, delta);
        const kja_cam03::V3 offsets[7] = {{0, 0, 0},     {.11f, 0, 0}, {-.11f, 0, 0}, {0, .11f, 0},
                                          {0, -.11f, 0}, {0, 0, .11f}, {0, 0, -.11f}};
        for (const auto& offset : offsets) {
            kja_cam03::V3 hit{};
            if (cam03b::k2_ray(&t, kja_cam03::add(a, offset), kja_cam03::add(b, offset), hit) &&
                kja_cam03::finite(hit) && len2 > 1e-10f)
                fraction = std::min(
                    fraction,
                    mdcam13s1::clamp(kja_cam03::dot(kja_cam03::sub(hit, kja_cam03::add(a, offset)), delta) / len2, 0.f,
                                     1.f));
        }
        if (fraction < 1.f && len2 > 1e-10f) fraction = std::max(0.f, fraction - .02f / std::sqrt(len2));
        out = {a.x + delta.x * fraction, a.y + delta.y * fraction, a.z + delta.z * fraction};
        cam03b::trace_end(t);
        ok = kja::finite(out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        __try {
            cam03b::trace_end(t);
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
        faulted = true;
    }
    return ok;
}
int extra_read(int kind) {
    return kind == 2 ? height : kind == 3 ? shoulder : photo.phase != mdcam13s1::PhotoPhase::off ? 1 : 0;
}
bool save(const wchar_t* name, int value) {
    wchar_t text[20], got[20]{};
    swprintf_s(text, L"%d", value);
    return WritePrivateProfileStringW(L"Kotor Academy", name, text, game_ini) &&
           GetPrivateProfileStringW(L"Kotor Academy", name, L"", got, 20, game_ini) && !wcscmp(got, text);
}
void extra_cycle(int kind) {
    if (GetCurrentThreadId() != game_thread) return;
    if (kind == 2 && presets) {
        const int next = mdcam13s1::next_height(height);
        if (save(L"CameraHeight", next)) {
            height = next;
            sent_height = 999;
        }
    }
    if (kind == 3 && presets) {
        const int next = mdcam13s1::next_shoulder(shoulder);
        if (save(L"CameraShoulder", next)) {
            shoulder = next;
            sent_shoulder = 999;
        }
    }
    if (kind == 4 && photo_enabled) {
        if (photo.phase == mdcam13s1::PhotoPhase::off) {
            scope_epoch = handoff.epoch;
            scope_module = cam_module();
            scope_actor = combat_stream.state.player_id;
            if (scope_module) photo.arm(GetTickCount64());
        } else
            photo.stop();
    }
    log("MDCAM13S1 option kind=%d value=%d", kind, extra_read(kind));
}
}
void mdcam13s1_configure(const wchar_t* ini) {
    using namespace mdcam13s1b;
    duel_enabled = GetPrivateProfileIntW(L"kja", L"md13s1_duelcam", 0, ini) != 0;
    presets = GetPrivateProfileIntW(L"kja", L"md13s1_camera_presets", 0, ini) != 0;
    aim = GetPrivateProfileIntW(L"kja", L"md13s1_shoulder_aim", 0, ini) != 0;
    free_enabled = GetPrivateProfileIntW(L"kja", L"md13s1_freelook", 0, ini) != 0;
    photo_enabled = GetPrivateProfileIntW(L"kja", L"md13s1_photo_mode", 0, ini) != 0;
    kill_enabled = GetPrivateProfileIntW(L"kja", L"md13s1_killcam", 0, ini) != 0;
    height = std::clamp(int(GetPrivateProfileIntW(L"Kotor Academy", L"CameraHeight", 0, game_ini)), -20, 60);
    shoulder = std::clamp(int(GetPrivateProfileIntW(L"Kotor Academy", L"CameraShoulder", 0, game_ini)), -45, 45);
    kja_optmenu13p::extra_read = extra_read;
    kja_optmenu13p::extra_cycle = extra_cycle;
    kja_optmenu13p::extra_enabled = presets;
    kja_optmenu13p::photo_enabled = photo_enabled;
    kja_hud02::runtime.suppress = mdcam13s1_hud_hidden;
    log("MDCAM13S1 config presets=%d aim=%d freelook=%d photo=%d killcam=%d(PROTOTYPE) height_cm=%d shoulder_cm=%d",
        int(presets), int(aim), int(free_enabled), int(photo_enabled), int(kill_enabled), height, shoulder);
}
void mdcam13s1_claim(const wchar_t* ini) {
    using namespace mdcam13s1b;
    if (!aim) return;
    constexpr int key = 0x57; // F11; fixed sideband bit, no INPUT01 header/signature change
    kja_ranged_mode_key::Reserved r;
    kja_ranged_mode_key::ini_reserved(ini, r);
    bool free = input01.valid && !r.has(key);
    // Console bindings are restored later; never take a previously saved F11 bind.
    wchar_t history[MAX_PATH]{};
    swprintf_s(history, L"%s\\kja_console_history.txt", directory);
    if (FILE* file = _wfopen(history, L"rb")) {
        char line[512]{};
        unsigned bytes = 0;
        while (bytes < 100200 && fgets(line, sizeof(line), file)) {
            bytes += unsigned(strlen(line));
            if (!_strnicmp(line, "#bind F11 ", 10)) {
                free = false;
                break;
            }
        }
        fclose(file);
    }

    for (int c = 0; c < 3; ++c)
        free = free && input01.action[c][key].empty() && input01.native_action[c][key] < 0 &&
               input01.owners[c][key] == kja_input::K2;
    if (!free) {
        log("MDCAM13S1 aim REFUSED F11 occupied in K2/KJA/bridge mapping");
        return;
    }
    // Action consumes F11; Classic/KOTOR and GUI remain native. Register its name there without changing ownership so
    // console custom bindings cannot steal it.
    input01.owners[kja_input::Action][key] = kja_input::Bridge;
    for (int c = 0; c < 3; ++c) input01.action[c][key] = "mdcam13s1_aim_reserved";
    aim_claimed = true;
    log("MDCAM13S1 aim key=F11 DIK=0x57 free=K2+KJA+bridge signature=unchanged context=Action");
}
void mdcam13s1_keys() {
    using namespace mdcam13s1b;
    if (aim_claimed && control.active && host.foreground && !host.paused && !host.gui && !devcon_capture() &&
        !kja_script_blocked(&output))
        kja::set_bit(output.keys_down, 0x57, kja::bit(keys, 0x57)); // called with input_lock already shared
}
bool mdcam13s1_neck_hide() {
    using namespace mdcam13s1b;
    if (!free_enabled || !control.requested || !host.foreground || host.paused || host.gui) return false;
    const int alt = input01.special("freelook");
    const uint64_t now = GetTickCount64();
    if (alt > 0 && alt < 256 && key(unsigned(alt)))
        neck_until = now + 300; // covers 120ms return and 250ms sample expiry
    return now < neck_until;
}
void mdcam13s1_prepare(kja_cam03::Input& in, kja_cam03::Style& area, kja_cam03::Style& row0, kja_cam03::Style& row8,
                       const kja_ja_block& j) {
    using namespace mdcam13s1b;
    const bool allowed =
        control.active && context() && !host.paused && (j.flags & KJA_JA_THIRD_PERSON) && !kja_script_blocked(&output);
    const bool aiming = allowed && aim_claimed && key(0x57) && !mdcam13s1_neck_hide();
    const uint64_t now = GetTickCount64();
    const bool pair = allowed && duel_enabled && duelfx02_native::motion.active &&
                      duelfx02_native::controller.stage != kja_duelfx02::Stage::idle &&
                      (duelfx02_native::request.side[0].key.id == combat_stream.state.player_id ||
                       duelfx02_native::request.side[1].key.id == combat_stream.state.player_id);
    const float dt = duel_last && now >= duel_last ? mdcam13s1::clamp(float(now - duel_last) * .001f, 0.f, .25f) : 0.f;
    duel_last = now;
    if (!allowed) {
        duel_raw = 0;
        return;
    }
    duel_raw = mdcam13s1::clamp(duel_raw + (pair ? dt / .3f : -dt / .7f), 0.f, 1.f);
    const float duel_weight = duel_enabled && !aiming ? mdcam13s1::smooth(duel_raw) : 0.f;
    if (!presets && !aiming && duel_weight == 0) return;
    for (auto* s : {&area, &row0, &row8}) {
        if (aiming)
            s->distance = 1.65f;
        else if (presets)
            s->distance = float(duelcam13o.cm) * .01f;
        s->distance += .50f * duel_weight;
        s->height += (aiming ? .10f : presets ? height * .01f : 0.f) + .25f * duel_weight;
    }
    const float distance = area.distance;
    in.area = &area;
    in.row0 = &row0;
    in.row8 = &row8;
    in.mdcam13s1_side_m = aiming ? .45f : presets ? shoulder * .01f : 0.f;
    static bool was = false;
    if (was != aiming) {
        was = aiming;
        log("MDCAM13S1 shoulder_aim=%d distance_m=%.2f side_m=%.2f aim=existing_AIM13N world_collision=CAM03",
            int(aiming), double(distance), double(in.mdcam13s1_side_m));
    }
}
bool mdcam13s1_pause_pending() {
    using namespace mdcam13s1b;
    if (!pending_pause || GetTickCount64() - pending_at > 1500 || GetCurrentThreadId() != game_thread || !context() ||
        scope_epoch != handoff.epoch || scope_module != cam_module() || scope_actor != combat_stream.state.player_id)
        return false;
    const unsigned mask = fpv04_read_mask();
    return pending_pause == 1 ? photo.phase == mdcam13s1::PhotoPhase::waiting && mask == 0
                              : photo.phase == mdcam13s1::PhotoPhase::off && mask == 2;
}
void mdcam13s1_pause_delivered() {
    using namespace mdcam13s1b;
    if (pending_pause == 1) photo.delivered = true;
    pending_pause = 0;
}
bool mdcam13s1_hud_hidden() {
    using namespace mdcam13s1b;
    __try {
        return photo.running() && photo_pose && context() && fpv04_read_mask() == 2 && frame - photo_render_frame <= 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
bool mdcam13s1_photo_capture() {
    return InterlockedCompareExchange(&mdcam13s1b::input_photo, 0, 0) != 0;
}
void mdcam13s1_filter_keys(kja::KeyEvent** pack, uint32_t* count) {
    if (!mdcam13s1_photo_capture() || !pack || !*pack || !count || *count > 256) return;
    auto ev = *pack;
    unsigned n = 0;
    const int code = GetPrivateProfileIntW(L"Keymapping", L"Action241", 87, game_ini);
    const unsigned pause = (code >= 0 && code < 110) ? kja_input::native_dik[code] : 0;
    for (unsigned i = 0; i < *count; ++i) {
        const auto e = ev[i];
        if (e.offset == 1 && (e.data & 0x80)) InterlockedExchange(&mdcam13s1b::exit_requested, 1);
        // Releases always reach existing filters, so an earlier native held key cannot stick.
        if (!(e.data & 0x80) || e.offset == pause || e.offset == 0xc5 ||
            e.offset == MapVirtualKeyW(toggle_vk, MAPVK_VK_TO_VSC) || e.offset == devcon_cfg.scan)
            ev[n++] = e;
    }
    *count = n;
}
bool mdcam13s1_message(UINT message, WPARAM wp, LPARAM) {
    using namespace mdcam13s1b;
    if (!mdcam13s1_photo_capture()) return false;
    if (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) {
        // Existing PAUSE02 must see releases for a button K2 saw before photo entry.
        if (message == WM_LBUTTONUP || message == WM_RBUTTONUP || message == WM_MBUTTONUP || message == WM_XBUTTONUP)
            return false;
        return true; // no new paused click-to-move, queued attacks or GUI clicks
    }
    if (wp != VK_ESCAPE) return false;
    if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) {
        InterlockedExchange(&exit_requested, 1);
        return true;
    }
    return message == WM_KEYUP || message == WM_SYSKEYUP;
}
void mdcam13s1_tick() {
    using namespace mdcam13s1b;
    const uint64_t now = GetTickCount64();
    const auto old = photo.phase;
    bool safe = photo_enabled && context();
    if (photo.phase != mdcam13s1::PhotoPhase::off && photo.phase != mdcam13s1::PhotoPhase::armed)
        safe = safe && scope_epoch == handoff.epoch && scope_module == cam_module() &&
               scope_actor == combat_stream.state.player_id;
    // Armed mode waits for Options/F6 to close instead of taking native UI ownership.
    if (photo.phase == mdcam13s1::PhotoPhase::armed)
        safe = photo_enabled && native_enabled && control.requested && host.foreground && !faulted &&
               scope_epoch == handoff.epoch && scope_module == cam_module() &&
               scope_actor == combat_stream.state.player_id;
    if (InterlockedExchange(&exit_requested, 0)) photo.stop();
    const unsigned mask = fpv04_read_mask();
    const bool ready = context() && cam_module() != 0 && combat_stream.state.player_hp > 0 && !devcon_capture();
    if (photo.phase == mdcam13s1::PhotoPhase::armed && ready) {
        scope_epoch = handoff.epoch;
        scope_module = cam_module();
        scope_actor = combat_stream.state.player_id;
    }
    photo.step(now, mask, safe, ready, controls());
    if (photo.pulse) {
        pending_pause = photo.pulse;
        pending_at = now;
        log("MDCAM13S1 photo native_pause_request=%d raw_mask=%u", pending_pause, mask);
    }
    if (pending_pause == 1 && photo.phase != mdcam13s1::PhotoPhase::waiting) pending_pause = 0;
    if (pending_pause && now - pending_at > 1500) {
        pending_pause = 0;
        photo.clear();
        log("MDCAM13S1 photo pause delivery timeout; pause preserved");
    }
    if (photo.phase == mdcam13s1::PhotoPhase::off) {
        photo_pose = false;
        motion_at = 0;
    }
    InterlockedExchange(&input_photo, photo.holding() ? 1 : 0);
    if (old != photo.phase)
        log("MDCAM13S1 photo phase=%d raw_mask=%u owned=%d prepaused=%d HUD=%d", int(photo.phase), mask,
            int(photo.owned), int(photo.prepaused), int(photo_pose));
    const auto& s = combat_stream.state;
    const bool fresh = kja_cb::fresh(s.qpc, kja::now(), kja::frequency());
    if (kill_epoch != s.host_epoch) {
        kill_epoch = s.host_epoch;
        kill_seen = s.verdict_head;
        kill_at = 0;
        kill_seeded = true;
    }
    if (!kill_seeded) {
        kill_seen = s.verdict_head;
        kill_seeded = true;
    }
    for (const auto& v : s.verdicts) {
        if (kill_enabled && context() && !host.paused && photo.phase == mdcam13s1::PhotoPhase::off &&
            mdcam13s1::kill_verdict(v.ordinal, kill_seen, v.status, v.flags, v.damage, v.target_hp,
                                    v.attacker == s.player_id, v.host_epoch == s.host_epoch, fresh)) {
            for (unsigned i = 0; i < std::min(s.entity_count, uint32_t(KJA_CB_ENTITIES)); ++i)
                if (s.entities[i].object_id == v.target && s.entities[i].generation == v.target_generation) {
                    kill_point = s.entities[i].feet;
                    kill_point.z += 1.f;
                    kill_at = now;
                    kill_actor = s.player_id;
                    kill_area = s.area_id;
                    log("MDCAM13S1 killcam PROTOTYPE ordinal=%u target=%08x duration_ms=600 K2_running=1 pause_write=0",
                        v.ordinal, v.target);
                    break;
                }
        }
    }
    kill_seen = s.verdict_head;
    if (!context() || host.paused || photo.phase != mdcam13s1::PhotoPhase::off || kill_actor != s.player_id ||
        kill_area != s.area_id)
        kill_at = 0;
}
void mdcam13s1_service() {
    using namespace mdcam13s1b;
    if (!presets || !shared || !kja::header(*shared) || GetCurrentThreadId() != game_thread) return;
    kja_ja_block j{};
    if (!kja::read(shared->ja, j) || !(j.flags & KJA_JA_RUNNING) ||
        kja::age_ms(j.qpc, kja::now(), kja::frequency()) > KJA_STALE_MS)
        return;
    if (j.frame < ja_frame) sent_height = sent_shoulder = 999;
    ja_frame = j.frame;
    if (height == sent_height && shoulder == sent_shoulder) return;
    if (control.pending(output, &j, kja::now(), kja::frequency()) || control.motion.waiting) return;
    output.command = KJA_CMD_EXEC;
    sprintf_s(output.command_text, "set kja_mdcam13s1_height_cm %d; set kja_mdcam13s1_shoulder_cm %d", height,
              shoulder);
    control.stamp_command(output, kja::now());
    control.external_pending = true;
    sent_height = height;
    sent_shoulder = shoulder;
}
bool mdcam13s1_console(const std::string& text) {
    using namespace mdcam13s1b;
    std::istringstream words(text);
    std::string first, command, extra;
    words >> first;
    if (first != "mdcam") return false;
    words >> command;
    words >> extra;
    if (command == "photo" && extra.empty()) {
        extra_cycle(4);
        return true;
    }
    if (command == "height" && extra.empty()) {
        extra_cycle(2);
        return true;
    }
    if (command == "shoulder" && extra.empty()) {
        extra_cycle(3);
        return true;
    }
    if (command == "status" && extra.empty()) {
        log("MDCAM13S1 status height_cm=%d shoulder_cm=%d aim_F11=%d photo_phase=%d killcam=%d(PROTOTYPE)", height,
            shoulder, int(aim_claimed), int(photo.phase), int(kill_enabled));
        return true;
    }
    log("MDCAM13S1 usage: mdcam status | height | shoulder | photo (closes on Esc; close Options/F6 to enter)");
    return true;
}
void mdcam13s1_before(uintptr_t bp) {
    if (initialized && !failed && GetCurrentThreadId() == game_thread && kja_pose::field<uintptr_t>(bp, 4) == 0x7a24ca)
        mdcam13s1b::restore();
}
void mdcam13s1_after(uintptr_t bp) {
    using namespace mdcam13s1b;
    if (!initialized || failed || GetCurrentThreadId() != game_thread ||
        kja_pose::field<uintptr_t>(bp, 4) != 0x7a24ca || !context())
        return;
    __try {
        const uintptr_t mod = *reinterpret_cast<uintptr_t*>(bp - 0x24),
                        cam = mod ? *reinterpret_cast<uintptr_t*>(mod + 0x40) : 0;
        if (!cam || mod != cam_module() || *reinterpret_cast<uintptr_t*>(cam) != 0x98c45c) return;
        const uint64_t now = GetTickCount64();
        if (photo.running() && fpv04_read_mask() == 2 && scope_epoch == handoff.epoch && scope_module == mod) {
            if (!photo_pose) {
                photo_pos = *reinterpret_cast<kja_vec3*>(cam + 0xa8);
                photo_origin = photo_pos;
                kja_cam03::yaw_elev_of(reinterpret_cast<float*>(cam + 0xb4), photo_yaw, photo_elev);
                photo_pose = true;
                motion_at = now;
            }
            const float dt = now >= motion_at ? mdcam13s1::clamp(float(now - motion_at) * .001f, 0.f, .05f) : 0.f;
            motion_at = now;
            photo_yaw += 90.f * dt * (int(key(0xcbu)) - int(key(0xcdu)));
            photo_elev = mdcam13s1::clamp(photo_elev + 75.f * dt * (int(key(0xc8u)) - int(key(0xd0u))), -80.f, 80.f);
            const float y = photo_yaw * kja_cam03::kDeg, e = photo_elev * kja_cam03::kDeg;
            const float f = float(int(key(0x11)) - int(key(0x1f))), r = float(int(key(0x20)) - int(key(0x1e))),
                        u = float(int(key(0x12)) - int(key(0x10)));
            const float norm = std::max(1.f, std::sqrt(f * f + r * r + u * u));
            const float speed = 2.f * dt / norm;
            kja_vec3 desired{photo_pos.x + speed * (f * std::cos(e) * std::cos(y) + r * std::sin(y)),
                             photo_pos.y + speed * (f * std::cos(e) * std::sin(y) - r * std::cos(y)),
                             photo_pos.z + speed * (f * std::sin(e) + u)};
            const auto delta =
                kja_cam03::sub({desired.x, desired.y, desired.z}, {photo_origin.x, photo_origin.y, photo_origin.z});
            const float distance = kja_cam03::len(delta);
            if (distance <= 10.f) {
                kja_vec3 clipped{};
                if (move(desired, clipped)) photo_pos = clipped;
            }
            float q[4];
            kja_cam03::quat_yaw_pitch(photo_yaw - 90.f, 90.f + photo_elev, q);
            fpv01_restore_body();
            if (write(mod, cam, photo_pos, q)) {
                photo_render_frame = frame;
                publish_testcam(cam);
            }
            return;
        }
        const float w = kill_at ? mdcam13s1::kill_weight(now, kill_at) : 0.f;
        if (w > 0 && !host.paused && control.active && combat_stream.state.player_hp > 0 && !(fpv01_render)) {
            // Rotation-only audition: position and FOV unchanged, so no new camera collision path.
            const kja_vec3 pos = *reinterpret_cast<kja_vec3*>(cam + 0xa8);
            const float dx = kill_point.x - pos.x, dy = kill_point.y - pos.y, dz = kill_point.z - pos.z;
            float target[4], q[4];
            kja_cam03::quat_yaw_pitch(std::atan2(dy, dx) / kja_cam03::kDeg - 90.f,
                                      90.f + std::atan2(dz, std::hypot(dx, dy)) / kja_cam03::kDeg, target);
            kja_cam03::quat_slerp(reinterpret_cast<float*>(cam + 0xb4), target, .35f * w, q);
            if (write(mod, cam, pos, q)) publish_testcam(cam);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        photo.clear();
        restore();
        log("MDCAM13S1 render fault; disabled, pause preserved");
    }
}
