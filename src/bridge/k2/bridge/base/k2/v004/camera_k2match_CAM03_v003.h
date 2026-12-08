// 2.0-only.
// While JA holds K2's own camera as its aim (KJA_CAM03_JA_AIM in the CAM03 JA block.
//  protocol/kja_camera_hold_CAM03_v003.h), the rule, the entry log and the 3P pick use that aim instead of JA's view. JA's
// Core kja_camera_core_CAM03_v002.h (P3: K2's released tilt rule for k2_fixed); P4: combat probe rays start at K2's
//  own GetHeight (HEAD_G) of the party leader, read here with K2's own call, as CSWBehaviorCameraCombat::Control does.
// Included inside bridge_v004.cpp's anonymous namespace
//  right after camera_native_FPV01_v003.h (it uses camera_quat, cam_module, cam_player_body, cam_saved, fpv01_*).
//
//  In third person the bridge now runs KOTOR's own exploration/combat camera rule (kja_camera_core_CAM03_v002.h) once per K2
//  frame, on JA's feet and aim, the area's camerastyle row and the camerahook height K2 already stores (OnAStick +0x6C),
//  with K2's own collision calls (ResolveCameraObstructions 0x007DFB80 recipe: ConstructSceneTraceContext 0x00465560,
//  CExoArrayList::Add 0x004491C0, ClipSegmentAgainstCreatures 0x0051CF20, ResetSceneTraceResult 0x00465650,
//  Scene::IntersectSegment = scene vtbl +0x38, cleanup 0x00473E80 / 0x00473E50). JA's chase camera stays the fallback;
// Every divergent choice is an INI switch (cam03_* keys, section 8.3 of the design).
#include "../../protocol/kja_camera_core_CAM03_v002.h"
#include "../../protocol/kja_camera_wire_CAM03_v001.h"
#include "../../protocol/kja_camera_hold_CAM03_v003.h"
#include "pick_view_CAM03_v001.h"

enum class Cam03Mode { live, lease, classic };
namespace cam03b {
constexpr uintptr_t kVtOnAStick = 0x009A1F70, kVtCombat = 0x009A9050; // MAP_v001 rows 41/46 (static)
constexpr uintptr_t kPendingYaw = 0x00A1090C;                         // g_PendingCameraYawDegrees (default -1)
constexpr uintptr_t kTiltUp = 0x00A108EC, kTiltDown = 0x00A108F0;     // g_CameraStyleTiltUp/DownLimit
kja_cam03::Config cfg;
bool metadata_seen = false;
bool stability_on = true; // [kja] jka_camera_stability=0 restores legacy camera behavior.
kja_flick01::PairCache<kja_cam03_ja> pair_cache;
bool fault = false;
const char* fault_where = "";
kja_cam03::Table table;
char table_source[24] = "embedded";
kja_cam03::State st;
kja_cam03_wire::Channel channel;
uint32_t producer = 0;
float mouse_deg_per_count = .298f;
int mouse_sensitivity = 44;
bool telemetry_on = true; // [kja] cam03_telemetry (1; 0 = no kja_cam03_telemetry.csv, e.g. while chasing slow frames)
// per-frame K2 sample ----
struct Sample {
    bool valid = false, onastick = false, combat = false, follow_ok = false;
    uintptr_t mod = 0, camera = 0, beh = 0, area = 0, follow = 0, scene = 0, scene_beh = 0, scene_area = 0;
    uintptr_t beh_vt = 0;
    int style_raw = 0;
    float hook = 1.634f, shake_yaw = 0.f, shake_pitch = 0.f, aspect = 16.f / 9.f;
    const char* hook_src = "table(body=male_m)";
    uint64_t qpc = 0;
};
Sample s;
kja_cam03::Style area_style = kja_cam03::kVanilla[0];
int style_index = 0;
uintptr_t area_seen = 0;
int style_seen = -2;
char module_seen[32]{};
uint32_t generation = 0;
float hook_seen = -1.f, last_valid_hook = 1.634f;
uintptr_t hook_area = 0;
uintptr_t scene_logged_area = 0, cached_scene = 0, cached_scene_area = 0;
// JA block ----
kja_cam03_ja ja{};
bool ja_ok = false;
// pose history / transitions ----
uint32_t rendered_frame = 0xffffffffu, blend_frame = 0xffffffffu, hold_frame = 0xffffffffu,
         exit_logged_frame = 0xffffffffu;
uint64_t rendered_qpc = 0, prev_frame_qpc = 0;
kja_cam03::Output last{};
float last_fov = 55.f;
kja_vec3 last_pos{};
float last_q[4]{1, 0, 0, 0};
bool last_valid = false;
uintptr_t last_module = 0, last_area = 0, last_camera = 0;
uint32_t last_actor = 0;
bool interaction_seed = false; // ordinary 3P interaction retains the last rendered aim
bool ja_third_was = true;
uint64_t ja_fp_qpc = 0;
struct Blend {
    bool on = false;
    uint64_t t0 = 0;
    kja_vec3 pos{};
    float q[4]{1, 0, 0, 0};
    float fov = 55.f;
    const char* reason = "";
} blend;
// reticle ----
bool reticle_on = false;
float reticle_y = .5f;
uint32_t reticle_frame = 0xffffffffu;
void (*overlay_previous)(uintptr_t, float) = nullptr;
// statistics ----
struct Stats {
    uint32_t frames, on, fb_unpaired, fb_special, fb_fault, fb_gate, pull_frames, hits[5], window_clamped,
        reticle_frames, combat_frames, head_frames, head_fallback;
    uint32_t aim_hold; // CAM03 frames whose aim came from JA's hold
    double head;
    double d, eye_h, e_cam, e_aim, c;
    float pull_max, rise_max;
};
Stats stats{};
uint64_t status_at = 0, csv_at = 0;
constexpr unsigned kShadowMax = 4096;
float sh_dpos[kShadowMax], sh_dyaw[kShadowMax], sh_dz[kShadowMax];
unsigned sh_n = 0;
uint32_t sh_total = 0;
float last_shadow_dpos = NAN, last_shadow_dyaw = NAN;
int state_code = 0; // telemetry cam03_state: 0 off, 1 on, 2 entry, 3 exit blend, 4 hold

inline double ms_since(uint64_t t) {
    return t ? kja::age_ms(t, kja::now(), kja::frequency()) : 1e12;
}
inline kja_cam03::V3 V(kja_vec3 v) {
    return {v.x, v.y, v.z};
}
inline kja_vec3 K(kja_cam03::V3 v) {
    return {v.x, v.y, v.z};
}
template <class T> bool peek(uintptr_t a, T& v) {
    __try {
        v = *reinterpret_cast<const T*>(a);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline kja_cam03_style wire_style(const kja_cam03::Style& x) {
    return {x.distance, x.height, x.pitch, x.tiltup, x.tiltdown, x.viewangle, x.fl_lookup, x.fl_lookdown};
}
// CSWBehaviorCameraCombat::Control 0x008E3E60: leader = CSWParty::GetLeaderCreature 0x007E5D80 on
// CClientExoApp::GetPartyManager
// 0x0073FB90 (client app = *(0x00A1B4A4) + 4); ray origin = leader feet + CSWCCreatureAppearance::GetHeight 0x0085CB40, thiscall
// on *(leader + 0x224) (disasm 0x008E41C0-0x008E41DD): HEAD_G height above the creature, else the appearance's +0x28
// height. Called on the game thread before render, as K2's own camera does; SEH; the appearance must point back at its
// creature (+0x3C, the HEADTEX01 check). Out of 0.3..3.5 m or a fault: NaN, and the core probes from the target point.
float head_last = NAN;
const char* head_src_last = "";
uint64_t head_logged_at = 0;
float k2_head_height(const char*& src) {
    src = "none";
    __try {
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
        const uintptr_t client = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
        if (!client) return NAN;
        using Get = uintptr_t(__thiscall*)(uintptr_t);
        const uintptr_t party = reinterpret_cast<Get>(0x73fb90)(client);
        uintptr_t leader = party ? reinterpret_cast<Get>(0x7e5d80)(party) : 0;
        src = "leader";
        if (!leader) {
            leader = reinterpret_cast<Get>(0x73f450)(client);
            src = "player";
        } // CClientExoApp::GetPlayerCreature
        if (!leader) {
            src = "no_leader";
            return NAN;
        }
        const uintptr_t ap = *reinterpret_cast<uintptr_t*>(leader + 0x224);
        if (!ap || *reinterpret_cast<uintptr_t*>(ap + 0x3c) != leader) {
            src = "no_appearance";
            return NAN;
        }
        using Height = float(__thiscall*)(uintptr_t);
        const float h = reinterpret_cast<Height>(0x85cb40)(ap);
        if (!std::isfinite(h) || h <= .3f || h >= 3.5f) {
            src = "out_of_range";
            return NAN;
        }
        return h;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        src = "fault";
        return NAN;
    }
}
// K2 collision calls, exactly as ResolveCameraObstructions makes them ----
struct Trace {
    alignas(16) unsigned char ctx[0x200];
    uintptr_t scene = 0, exclude = 0;
    bool built = false;
    uint32_t rays = 0, clips = 0;
};
bool k2_clip(void* v, const kja_cam03::V3& a, const kja_cam03::V3& b, kja_cam03::V3& out) {
    Trace* t = static_cast<Trace*>(v);
    const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
    const uintptr_t srv = app ? *reinterpret_cast<uintptr_t*>(app + 8) : 0;
    if (!srv) return false;
    float A[3] = {a.x, a.y, a.z}, B[3] = {b.x, b.y, b.z}, O[3] = {0.f, 0.f, 0.f};
    using Clip = int(__thiscall*)(uintptr_t, float*, float*, float*);
    const int r = reinterpret_cast<Clip>(0x51cf20)(srv, A, B, O);
    ++t->clips;
    if (!r) return false;
    out = {O[0], O[1], O[2]};
    return true;
}
bool k2_ray(void* v, const kja_cam03::V3& a, const kja_cam03::V3& b, kja_cam03::V3& hit) {
    Trace* t = static_cast<Trace*>(v);
    if (!t->built || !t->scene) return false;
    using Reset = void(__thiscall*)(void*);
    reinterpret_cast<Reset>(0x465650)(t->ctx);
    t->ctx[0x5e] = 1;
    using Ray = int(__thiscall*)(uintptr_t, float, float, float, float, float, float, float*, void*);
    const uintptr_t vt = *reinterpret_cast<uintptr_t*>(t->scene);
    const Ray f = *reinterpret_cast<Ray*>(vt + 0x38);
    float h[3] = {0.f, 0.f, 0.f};
    const int r = f(t->scene, a.x, a.y, a.z, b.x, b.y, b.z, h, t->ctx);
    ++t->rays;
    if (!r) return false;
    hit = {h[0], h[1], h[2]};
    return true;
}
bool trace_begin(Trace& t) {
    memset(t.ctx, 0, sizeof(t.ctx));
    using Construct = void*(__thiscall*)(void*, int, uint32_t, int);
    reinterpret_cast<Construct>(0x465560)(t.ctx, 0, 0xbfffffffu, 0);
    t.ctx[0x5c] = 1;
    if (t.exclude) {
        using Add = void(__thiscall*)(void*, uintptr_t);
        reinterpret_cast<Add>(0x4491c0)(t.ctx + 8, t.exclude);
    }
    t.built = true;
    return true;
}
void trace_end(Trace& t) {
    if (!t.built) return;
    using Destroy = void(__thiscall*)(void*);
    reinterpret_cast<Destroy>(0x473e80)(t.ctx + 0x38);
    reinterpret_cast<Destroy>(0x473e50)(t.ctx + 8);
    t.built = false;
}
// SEH wrapper: no C++ objects with destructors in this frame. A fault disables CAM03 for the session.
bool guarded_step(const kja_cam03::Input& in, kja_cam03::Output& out, Trace& t, bool& faulted, uint32_t& code,
                  bool stable) {
    faulted = false;
    code = 0;
    kja_cam03::Scene scene;
    scene.ctx = &t;
    scene.clip = k2_clip;
    scene.ray = k2_ray;
    kja_cam03::State backup = st;
    __try {
        trace_begin(t);
        const bool ok = kja_cam03::step(st, in, cfg, scene, out, stable);
        trace_end(t);
        return ok;
    } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        st = backup;
        t.built = false;
        return false;
    }
}
void set_fault(const char* where, uint32_t code) {
    if (fault) return;
    fault = true;
    fault_where = where;
    log("CAM03 fault where=%s code=%08x -> fallback v013 for session", where, code);
}
// configuration ----
float key_float(const wchar_t* ini, const wchar_t* k, float def, float scale) {
    wchar_t b[64]{};
    GetPrivateProfileStringW(L"kja", k, L"", b, 64, ini);
    if (!b[0]) return def;
    wchar_t* e = nullptr;
    const double v = wcstod(b, &e);
    return e != b && std::isfinite(v) ? float(v) * scale : def;
}
void key_string(const wchar_t* ini, const wchar_t* k, const char* def, char* out, size_t n) {
    wchar_t b[64]{};
    GetPrivateProfileStringW(L"kja", k, L"", b, 64, ini);
    if (!b[0]) {
        strncpy_s(out, n, def, _TRUNCATE);
        return;
    }
    size_t i = 0;
    for (; b[i] && i + 1 < n; ++i) out[i] = char(b[i] < 128 ? b[i] : '?');
    out[i] = 0;
}
void load_override_table() {
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    wchar_t* slash = wcsrchr(exe, L'\\');
    if (!slash) return;
    wcscpy_s(slash + 1, MAX_PATH - size_t(slash + 1 - exe), L"Override\\camerastyle.2da");
    HANDLE h = CreateFileW(exe, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        log("CAM03 camerastyle source=embedded rows=%d override=none", table.count);
        return;
    }
    LARGE_INTEGER sz{};
    GetFileSizeEx(h, &sz);
    if (sz.QuadPart <= 0 || sz.QuadPart > 65536) {
        CloseHandle(h);
        log("CAM03 camerastyle override rejected size=%lld (embedded rows kept)", sz.QuadPart);
        return;
    }
    static unsigned char buf[65536];
    DWORD got = 0;
    const BOOL ok = ReadFile(h, buf, DWORD(sz.QuadPart), &got, nullptr);
    CloseHandle(h);
    char why[64] = "read failed";
    kja_cam03::Table t;
    if (ok && got == DWORD(sz.QuadPart) && kja_cam03::parse_2da(buf, got, t, why, sizeof(why))) {
        table = t;
        strcpy_s(table_source, "override");
        log("CAM03 camerastyle source=override rows=%d override_rows=%d row0=%.2f/%.2f/%.0f row8=%.2f/%.2f/%.0f",
            table.count, table.override_rows, double(table.rows[0].distance), double(table.rows[0].height),
            double(table.rows[0].pitch), double(table.row(8).distance), double(table.row(8).height),
            double(table.row(8).pitch));
    } else
        log("CAM03 camerastyle override rejected reason=%s (embedded rows kept)", why);
}
} // namespace cam03b

bool cam03_pick(const kja_ja_block& j, kja_vec3& pos, kja_vec3& fwd);
void cam03_overlay(uintptr_t mi, float dt);
void cam03_configure(const wchar_t* ini) {
    using namespace cam03b;
    kja_cam03::Config c;
    stability_on = GetPrivateProfileIntW(L"kja", L"jka_camera_stability", 1, ini) != 0;
    log("JKAFLICK01 stability=%d pair=frame+qpc collision=K2 hold_ms=100 release_ms=150", int(stability_on));
    c.enabled = GetPrivateProfileIntW(L"kja", L"cam03", 1, ini) != 0;
    char b[32];
    key_string(ini, L"cam03_pitch_policy", "window", b, sizeof(b));
    if (!kja_cam03::parse(b, c.pitch)) log("CAM03 config bad cam03_pitch_policy=%s (window kept)", b);
    c.follow_margin_deg = key_float(ini, L"cam03_follow_margin_deg", c.follow_margin_deg, 1.f);
    c.tilt_sign = key_float(ini, L"cam03_tilt_sign", 1.f, 1.f);
    key_string(ini, L"cam03_combat", "k2", b, sizeof(b));
    if (!kja_cam03::parse(b, c.combat)) log("CAM03 config bad cam03_combat=%s (k2 kept)", b);
    c.combat_shoulder_m = key_float(ini, L"cam03_combat_shoulder_cm", 0.f, .01f);
    key_string(ini, L"cam03_combat_switch", "blend", b, sizeof(b));
    if (!kja_cam03::parse(b, c.combat_switch)) log("CAM03 config bad cam03_combat_switch=%s (blend kept)", b);
    c.air_tau_s = key_float(ini, L"cam03_air_tau_ms", 150.f, .001f);
    c.crouch_follow = GetPrivateProfileIntW(L"kja", L"cam03_crouch_follow", 0, ini) != 0;
    key_string(ini, L"cam03_z_ease", "air", b, sizeof(b));
    c.z_ease_always = !strcmp(b, "always");
    key_string(ini, L"cam03_fov", "k2", b, sizeof(b));
    if (!kja_cam03::parse(b, c.fov)) log("CAM03 config bad cam03_fov=%s (k2 kept)", b);
    key_string(ini, L"cam03_collision", "k2", b, sizeof(b));
    c.collision_plus_ja = !strcmp(b, "k2+ja");
    key_string(ini, L"cam03_reticle", "auto", b, sizeof(b));
    if (!kja_cam03::parse(b, c.reticle)) log("CAM03 config bad cam03_reticle=%s (auto kept)", b);
    c.seed_from_k2 = GetPrivateProfileIntW(L"kja", L"cam03_seed_from_k2", 1, ini) != 0;
    c.sync_k2_yaw = GetPrivateProfileIntW(L"kja", L"cam03_sync_k2_yaw", 1, ini) != 0;
    c.exit_blend_s = key_float(ini, L"cam03_exit_blend_ms", 250.f, .001f);
    c.pause_hold = GetPrivateProfileIntW(L"kja", L"cam03_pause_hold", 1, ini) != 0;
    c.style_override = int(key_float(ini, L"cam03_style_override", -1.f, 1.f));
    c.log = GetPrivateProfileIntW(L"kja", L"cam03_log", 1, ini);
    c.status_ms = int(GetPrivateProfileIntW(L"kja", L"cam03_status_ms", 5000, ini));
    c.shadow = GetPrivateProfileIntW(L"kja", L"cam03_shadow", 1, ini) != 0;
    telemetry_on = GetPrivateProfileIntW(L"kja", L"cam03_telemetry", 1, ini) != 0;
    cfg = kja_cam03::sanitize(c);
    { // K2's mouse scale (GetMouseSensitivityScale 0x007BBFF0: 10 + 0.45 * MouseSensitivity, per 100 counts)
        wchar_t exe[MAX_PATH]{};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        wchar_t* slash = wcsrchr(exe, L'\\');
        if (slash) {
            wcscpy_s(slash + 1, MAX_PATH - size_t(slash + 1 - exe), L"swkotor2.ini");
            mouse_sensitivity = int(GetPrivateProfileIntW(L"Game Options", L"Mouse Sensitivity", 44, exe));
        }
        mouse_deg_per_count = (10.f + .45f * float(mouse_sensitivity)) / 100.f;
    }
    producer = GetCurrentProcessId() ^ GetTickCount();
    if (cfg.enabled) load_override_table();
    kja_cam03_pick::provider = cfg.enabled ? cam03_pick : nullptr;
    overlay_previous = kja_hud02::runtime.overlay;
    kja_hud02::runtime.overlay = cam03_overlay;
    log("CAM03 config v002 enabled=%d policy=%s margin=%.0f tilt_sign=%.0f combat=%s switch=%s shoulder_cm=%.0f air_tau_ms=%.0f z_ease=%s crouch=%d "
        "fov=%s collision=%s reticle=%s seed=%d sync_yaw=%d exit_blend_ms=%.0f pause_hold=%d style_override=%d shadow=%d "
        "mouse_sensitivity=%d k2_deg_per_count=%.3f telemetry=%d",
        int(cfg.enabled), kja_cam03::name(cfg.pitch), double(cfg.follow_margin_deg), double(cfg.tilt_sign),
        kja_cam03::name(cfg.combat), kja_cam03::name(cfg.combat_switch), double(cfg.combat_shoulder_m * 100.f),
        double(cfg.air_tau_s * 1000.f), cfg.z_ease_always ? "always" : "air", int(cfg.crouch_follow),
        kja_cam03::name(cfg.fov), cfg.collision_plus_ja ? "k2+ja" : "k2", kja_cam03::name(cfg.reticle),
        int(cfg.seed_from_k2), int(cfg.sync_k2_yaw), double(cfg.exit_blend_s * 1000.f), int(cfg.pause_hold),
        cfg.style_override, int(cfg.shadow), mouse_sensitivity, double(mouse_deg_per_count), int(telemetry_on));
}

namespace cam03b {
// Area style, hook, behaviour, scene: once per K2 frame, before any write (K2's own camera is still in the camera
// object).
void sample(uintptr_t mod, uintptr_t camera) {
    s = Sample{};
    s.mod = mod;
    s.camera = camera;
    s.qpc = kja::now();
    __try {
        s.area = *reinterpret_cast<uintptr_t*>(mod + 0x48);
        s.style_raw = s.area ? *reinterpret_cast<int*>(s.area + 0xb8) : 0;
        s.beh = *reinterpret_cast<uintptr_t*>(camera + 0x1b8);
        s.beh_vt = s.beh ? *reinterpret_cast<uintptr_t*>(s.beh) : 0;
        s.onastick = s.beh_vt == kVtOnAStick;
        s.combat = s.beh_vt == kVtCombat;
        const int w = *reinterpret_cast<int*>(camera + 0x220), h = *reinterpret_cast<int*>(camera + 0x224);
        if (w > 0 && h > 0) s.aspect = float(w) / float(h);
        s.valid = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s.valid = false;
        return;
    }
    // Hook: OnAStick +0x6C = camerahook z + appearance cameraheightoffset (0x007DFCC4 adds it to the target z).
    if (s.onastick) {
        uintptr_t follow = 0;
        float hk = NAN, sy = 0.f, sp = 0.f;
        if (peek(s.beh + 0x14, follow) && peek(s.beh + 0x6c, hk) && std::isfinite(hk) && hk > .3f && hk < 3.5f) {
            s.follow = follow;
            s.hook = hk;
            s.hook_src = "onastick+0x6C";
            last_valid_hook = hk;
            hook_area = s.area;
            __try {
                s.follow_ok = follow && follow == cam_player_body();
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                s.follow_ok = false;
            }
        }
        if (peek(s.beh + 0x90, sy) && peek(s.beh + 0x94, sp) && std::isfinite(sy) && std::isfinite(sp) &&
            std::fabs(sy) < 10.f && std::fabs(sp) < 10.f) {
            s.shake_yaw = sy;
            s.shake_pitch = sp;
        }
        // Scene: behaviour +0x10 (the camera object) -> vtbl +0x104, as K2 does per probe ray (0x007DFEFA-0x007DFF16).
        uintptr_t obj = 0;
        if (peek(s.beh + 0x10, obj) && obj == camera) {
            __try {
                using Get = uintptr_t(__thiscall*)(uintptr_t);
                const uintptr_t vt = *reinterpret_cast<uintptr_t*>(obj);
                s.scene_beh = reinterpret_cast<Get>(*reinterpret_cast<uintptr_t*>(vt + 0x104))(obj);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                s.scene_beh = 0;
            }
        }
    } else {
        if (hook_area == s.area && last_valid_hook > 0.f) {
            s.hook = last_valid_hook;
            s.hook_src = "onastick+0x6C(last)";
        }
        if (s.combat) {
            float sy = 0.f, sp = 0.f;
            if (peek(s.beh + 0x14, sy) && peek(s.beh + 0x18, sp) && std::isfinite(sy) && std::isfinite(sp) &&
                std::fabs(sy) < 10.f && std::fabs(sp) < 10.f) {
                s.shake_yaw = sy;
                s.shake_pitch = sp;
            }
        }
    }
    if (s.area) peek(s.area + 0x188, s.scene_area);
    if (s.scene_beh) {
        cached_scene = s.scene_beh;
        cached_scene_area = s.area;
    }
    s.scene = s.scene_beh ? s.scene_beh : (cached_scene_area == s.area && cached_scene) ? cached_scene : s.scene_area;
    static uintptr_t cf12o_area0 = 0; /* The area-pointer-only case is logged once per area, not every frame */
    if (s.area != scene_logged_area && (s.scene_beh || (s.scene_area && s.area != cf12o_area0))) {
        if (!s.scene_beh) cf12o_area0 = s.area;
        if (cfg.log)
            log("CAM03 scene ptr_behaviour=%08x ptr_area=%08x same=%d module=%.32s", unsigned(s.scene_beh),
                unsigned(s.scene_area), int(s.scene_beh && s.scene_beh == s.scene_area), output.module_name);
        if (s.scene_beh) scene_logged_area = s.area;
    }
    // Style row: reload on any (area, index, module) change; live cross-check against K2's own loaded values.
    const int idx = cfg.style_override >= 0 ? cfg.style_override : s.style_raw;
    if (s.area != area_seen || idx != style_seen || strncmp(module_seen, output.module_name, 32) != 0) {
        bool ok = true;
        area_style = table.row(idx, &ok);
        style_index = ok ? idx : 0;
        area_seen = s.area;
        style_seen = idx;
        memcpy(module_seen, output.module_name, 32);
        ++generation;
        char check[160] = "n/a";
        if (s.onastick) {
            float dist = NAN, hgt = NAN, pit = NAN, tu = NAN, td = NAN;
            peek(s.beh + 0x16c, dist);
            peek(s.beh + 0x17c, hgt);
            peek(s.beh + 0x178, pit);
            peek(kTiltUp, tu);
            peek(kTiltDown, td);
            char* p = check;
            size_t n = sizeof(check);
            int mism = 0;
            auto cmp = [&](const char* f, float k2v, float& rowv) {
                if (std::isfinite(k2v) && std::fabs(k2v - rowv) > .001f) {
                    const int w = _snprintf_s(p, n, _TRUNCATE, "%s%s=%g:%g", mism ? "," : "mismatch(", f, double(k2v),
                                              double(rowv));
                    if (w > 0) {
                        p += w;
                        n -= size_t(w);
                    }
                    ++mism;
                    rowv = k2v; // the live K2 value wins: it is what K2 renders
                }
            };
            cmp("distance", dist, area_style.distance);
            cmp("height", hgt, area_style.height);
            cmp("pitch", pit, area_style.pitch);
            if (std::isfinite(tu) && std::isfinite(td) && tu == area_style.tiltup && td == area_style.tiltdown) {
            } // rest globals agree (mouse-look swaps them; no check then)
            cmp("viewangle", camera_fov, area_style.viewangle);
            if (mism)
                _snprintf_s(p, n, _TRUNCATE, ")");
            else
                strcpy_s(check, "ok");
        }
        if (cfg.log)
            log("CAM03 style module=%.32s area=%08x index=%d valid=%d row=%s distance=%.2f height=%.2f pitch=%.0f tilt=%.0f/%.0f fl=%.0f/%.0f fov=%.0f source=%s live_check=%s",
                output.module_name, unsigned(s.area), idx, int(ok), area_style.name, double(area_style.distance),
                double(area_style.height), double(area_style.pitch), double(area_style.tiltup),
                double(area_style.tiltdown), double(area_style.fl_lookup), double(area_style.fl_lookdown),
                double(area_style.viewangle),
                table.override_rows && idx < table.override_rows ? "override" : "embedded", check);
    }
    if (std::fabs(s.hook - hook_seen) > .0005f) {
        hook_seen = s.hook;
        ++generation;
        if (cfg.log)
            log("CAM03 hook z=%.3f source=%s follow_gob_ok=%d behaviour_vt=%08x", double(s.hook), s.hook_src,
                int(s.follow_ok), unsigned(s.beh_vt));
    }
}
void publish_k2() {
    if (!channel.open(true, GetTickCount64())) return;
    kja_cam03_k2 b{};
    b.producer = producer;
    b.qpc = kja::now();
    b.k2_frame = frame;
    b.generation = generation;
    b.flags = (cfg.enabled && !fault ? KJA_CAM03_ON : 0u) |
              (camera_valid && (s.onastick || s.combat) ? KJA_CAM03_K2CAM_VALID : 0u) |
              (rendered_frame == frame - 1 ? KJA_CAM03_ACTIVE : 0u) | (blend.on ? KJA_CAM03_EXIT_BLEND : 0u) |
              (s.combat ? KJA_CAM03_K2_COMBAT_CAM : 0u) | (fault ? KJA_CAM03_FAULT : 0u) |
              (cfg.seed_from_k2 ? KJA_CAM03_SEED : 0u) |
              (cfg.pitch == kja_cam03::PitchPolicy::aim_clamped ? KJA_CAM03_AIM_CLAMP : 0u);
    b.style_index = style_index;
    b.area_tag = uint32_t(s.area);
    b.pitch_policy = uint32_t(cfg.pitch);
    b.area = wire_style(area_style);
    b.row0 = wire_style(table.rows[0]);
    b.row8 = wire_style(table.row(8));
    b.hook_z_m = s.hook;
    if (camera_valid) {
        kja_cam03::yaw_elev_of(camera_q, b.k2_cam_yaw_deg, b.k2_cam_elev_deg);
        b.k2_cam_pos = camera_observed;
    } // gameplay cameras only are VALID (no dialogue/cutscene seed)
    if (interaction_seed && last_valid && s.mod == last_module && s.area == last_area &&
        uint32_t(polled_equipment.player_id) == last_actor &&
        (rendered_frame == frame || rendered_frame + 1 == frame)) {
        b.k2_cam_yaw_deg = kja_cam03::protocol_from_psi_deg(last.yaw_deg);
        b.k2_cam_elev_deg = last.e_aim; // retain aim too: re-clamping the already-clamped e_cam would move the view
        b.k2_cam_pos = last_pos;
        b.flags |= KJA_CAM03_K2CAM_VALID;
    }
    if (last_valid) {
        b.cam03_yaw_deg = kja_cam03::protocol_from_psi_deg(last.yaw_deg);
        b.cam03_elev_deg = last.e_cam;
        b.cam03_pos = last_pos;
    }
    b.k2_mouse_deg_per_count = mouse_deg_per_count;
    const kja_cam03::Window w = kja_cam03::window_of(table.rows[0], cfg.tilt_sign);
    b.aim_lo_deg = w.lo;
    b.aim_hi_deg = w.hi;
    channel.write_k2(b);
}
// Pose write with camera_begin_CAM01's bookkeeping (cam_saved), so release_camera/camera_restore_CAM01 restore K2's own
// pose. Near plane stays K2's own (0.1 m).
bool write_pose(uintptr_t mod, uintptr_t camera, kja_vec3 pos, const float q[4], float fov) {
    if (mod != cam_module() || !kja::finite(pos) || !std::isfinite(fov) || fov <= 1.f || fov >= 179.f) return false;
    if (!fpv01_render && fpv01_logged) {
        log("FPV01 first_person off restored=1");
        fpv01_logged = false;
    }
    // A no-op whenever the FP write was released (KjaFrameBody does so every frame).
    const float near_now = *reinterpret_cast<float*>(camera + 0x210);
    const float k2_near = kja_fpv09::near_baseline(near_now, cam_saved.near_written, cam_saved.near_z,
                                                   cam_saved.camera == camera && cam_saved.module == mod);
    if (k2_near != near_now) *reinterpret_cast<float*>(camera + 0x210) = k2_near;
    cam_saved.near_written = 0;
    cam_saved.camera = camera;
    cam_saved.module = mod;
    memcpy(cam_saved.old_pose, reinterpret_cast<void*>(camera + 0xa8), 28);
    cam_saved.fov = *reinterpret_cast<float*>(camera + 0x204);
    cam_saved.near_z = k2_near;
    ++camera_override_version;
    *reinterpret_cast<kja_vec3*>(0xa32a58) = pos;
    memcpy(reinterpret_cast<void*>(0xa32a70), q, 16);
    *reinterpret_cast<kja_vec3*>(camera + 0xa8) = pos;
    memcpy(reinterpret_cast<void*>(camera + 0xb4), q, 16);
    cam_saved.wfov = kja_mobfx::lens(kja_forcejka::fov(fov), false);
    *reinterpret_cast<float*>(camera + 0x204) =
        cam_saved.wfov; // Base fov stays unmodified for hold/blend; Sprint/dash delta after Force Speed
    memcpy(cam_saved.written_pose, reinterpret_cast<void*>(camera + 0xa8), 28);
    MemoryBarrier();
    *reinterpret_cast<volatile uint32_t*>(0xa32a54) = 1;
    override_on = true;
    last_module = mod;
    last_camera = camera;
    last_area = s.area;
    last_actor = uint32_t(polled_equipment.player_id);
    return true;
}
float yaw_err(const float a[4], const float b[4]) {
    float ya, ea, yb, eb;
    kja_cam03::yaw_elev_of(a, ya, ea);
    kja_cam03::yaw_elev_of(b, yb, eb);
    return std::fabs(kja_cam03::wrap180(ya - yb));
}
void shadow_sample(const kja_ja_block& j) {
    last_shadow_dpos = last_shadow_dyaw = NAN;
    if (!cfg.shadow || !camera_valid || !(j.flags & KJA_JA_ON_GROUND)) return;
    const kja_vec3 f = host.feet;
    if (!kja::finite(f) || std::fabs(f.x - j.feet_k2.x) > .02f || std::fabs(f.y - j.feet_k2.y) > .02f ||
        std::fabs(f.z - j.feet_k2.z) > .02f)
        return;
    const float ex = camera_observed.x - last_pos.x, ey = camera_observed.y - last_pos.y,
                dz = camera_observed.z - last_pos.z;
    last_shadow_dpos = std::sqrt(ex * ex + ey * ey + dz * dz);
    last_shadow_dyaw = yaw_err(camera_q, last_q);
    if (sh_n < kShadowMax) {
        sh_dpos[sh_n] = last_shadow_dpos;
        sh_dyaw[sh_n] = last_shadow_dyaw;
        sh_dz[sh_n] = std::fabs(dz);
        ++sh_n;
    }
    ++sh_total;
}
float pct(float* v, unsigned n, float p) {
    if (!n) return NAN;
    const unsigned k = std::min(n - 1, unsigned(p * float(n - 1) + .5f));
    std::nth_element(v, v + k, v + n);
    return v[k];
}
void status(bool force) {
    if (!cfg.log || (!force && ms_since(status_at) < double(cfg.status_ms))) return;
    status_at = kja::now();
    if (!stats.frames && !sh_n) return;
    const double n = stats.on ? double(stats.on) : 1.0;
    log("CAM03 status frames=%u on=%u fallback=%u(unpaired=%u special=%u fault=%u gate=%u) d_avg=%.3f eye_h_avg=%.3f pull_frames=%u pull_max=%.3f rise_max=%.3f "
        "hits(L/R/U/D/creature)=%u/%u/%u/%u/%u e_cam_avg=%.1f e_aim_avg=%.1f window_clamped=%u reticle_frames=%u combat_frames=%u c_avg=%.2f style=%d hook=%.3f "
        "head_avg=%.3f head_frames=%u head_fallback=%u aim_hold=%u",
        stats.frames, stats.on, stats.fb_unpaired + stats.fb_special + stats.fb_fault + stats.fb_gate,
        stats.fb_unpaired, stats.fb_special, stats.fb_fault, stats.fb_gate, stats.d / n, stats.eye_h / n,
        stats.pull_frames, double(stats.pull_max), double(stats.rise_max), stats.hits[0], stats.hits[1], stats.hits[2],
        stats.hits[3], stats.hits[4], stats.e_cam / n, stats.e_aim / n, stats.window_clamped, stats.reticle_frames,
        stats.combat_frames, stats.c / n, style_index, double(s.hook),
        stats.head_frames ? stats.head / double(stats.head_frames) : 0.0, stats.head_frames, stats.head_fallback,
        stats.aim_hold);
    if (cfg.shadow && sh_n) {
        const unsigned n2 = sh_n;
        const float p50 = pct(sh_dpos, n2, .5f), p95 = pct(sh_dpos, n2, .95f), y95 = pct(sh_dyaw, n2, .95f),
                    z95 = pct(sh_dz, n2, .95f);
        log("CAM03 shadow n=%u dpos_p50=%.3f dpos_p95=%.3f dyaw_p95=%.2f dz_p95=%.3f", n2, double(p50), double(p95),
            double(y95), double(z95));
    }
    stats = Stats{};
    sh_n = 0;
}
void telemetry(const kja_ja_block* j) {
    if (!telemetry_on || ms_since(csv_at) < 100.0) return;
    csv_at = kja::now();
    bool empty = false;
    FILE* f = append_file(L"kja_cam03_telemetry.csv", 20ull * 1024 * 1024, &empty);
    if (!f) return;
    if (empty)
        fputs(
            "k2_frame,qpc,cam03_state,cam03_style,cam03_c,cam03_d,cam03_pull_m,cam03_hits,cam03_e_cam,cam03_e_aim,cam03_eye_h,"
            "cam03_shadow_dpos,cam03_shadow_dyaw,cam_x,cam_y,cam_z,cam_yaw,k2_x,k2_y,k2_z,feet_x,feet_y,feet_z,hook,fov\n",
            f);
    const kja_vec3 ft = j ? j->feet_k2 : kja_vec3{NAN, NAN, NAN};
    fprintf(
        f,
        "%u,%llu,%d,%d,%.3f,%.4f,%.4f,%u,%.2f,%.2f,%.4f,%.4f,%.3f,%.4f,%.4f,%.4f,%.2f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.2f\n",
        frame, static_cast<unsigned long long>(kja::now()), state_code, style_index, double(last.c), double(last.d),
        double(last.pull), last.hits, double(last.e_cam), double(last.e_aim), double(last_pos.z - ft.z),
        double(last_shadow_dpos), double(last_shadow_dyaw), double(last_pos.x), double(last_pos.y), double(last_pos.z),
        double(last.yaw_deg), double(camera_observed.x), double(camera_observed.y), double(camera_observed.z),
        double(ft.x), double(ft.y), double(ft.z), double(s.hook), double(last_fov));
    fclose(f);
}
} // namespace cam03b

// KjaBeforeRender, right after the camera sample (K2's own pose in camera_observed / camera_q / camera_fov).
void cam03_begin_frame(uintptr_t mod, uintptr_t camera) {
    using namespace cam03b;
    const uint64_t now = kja::now();
    // A CAM03 frame followed by a frame that took a K2-camera path without the exit hook (dialogue, GUI, FPV08): a cut.
    if (rendered_frame != 0xffffffffu && rendered_frame + 2 == frame && blend_frame + 1 != frame &&
        hold_frame + 1 != frame && exit_logged_frame != rendered_frame) {
        exit_logged_frame = rendered_frame;
        if (cfg.log)
            log("CAM03 exit reason=k2_path mode=cut last_pos=(%.3f,%.3f,%.3f) last_yaw=%.2f last_elev=%.2f k2_pos=(%.3f,%.3f,%.3f)",
                double(last_pos.x), double(last_pos.y), double(last_pos.z),
                double(kja_cam03::protocol_from_psi_deg(last.yaw_deg)), double(last.e_cam), double(camera_observed.x),
                double(camera_observed.y), double(camera_observed.z));
    }
    if (blend.on && blend_frame + 1 != frame && blend_frame != 0xffffffffu)
        blend.on = false; // blend interrupted by a cut path
    ++stats.frames;
    if (!cfg.enabled) {
        if ((frame & 63) == 0) publish_k2();
        return;
    }
    sample(mod, camera);
    ja_ok = channel.data && channel.read_ja(ja) &&
            (stability_on ? kja_flick01::fresh(ja.qpc, kja::now(), kja::frequency())
                          : kja_cam03_wire::fresh(ja.qpc, now, kja::frequency()));
    if (stability_on && ja_ok) {
        pair_cache.remember(ja);
        metadata_seen = true;
    }
    publish_k2();
    prev_frame_qpc = now;
    status(false);
}
// JA's CAM01 refused on a CAM03-capable frame (JA kept the FOV): when CAM03 does not render it.
bool cam03_ja_refused(const kja_ja_block& j) {
    using namespace cam03b;
    const int32_t lag = int32_t(j.frame - ja.ja_frame);
    // After bounded retention, a missing pair fails to native K2. Never show a JA camera whose CAM01 refusal could have
    // been suppressed because JA expected CAM03 to own collision.
    if (cfg.enabled && stability_on && metadata_seen && !ja_ok && (j.flags & KJA_JA_THIRD_PERSON)) return true;
    return cfg.enabled && ja_ok && (ja.flags & KJA_CAM03_JA_CAM01_REFUSED) && lag >= -1 && lag <= 2;
}
// Read metadata at consumption, pair by BOTH frame and QPC. Two slots cover metadata-before-main publication.
bool cam03_pair_view(const kja_ja_block& j) {
    using namespace cam03b;
    if (pair_cache.find(j.frame, j.qpc, ja) && kja_flick01::fresh(ja.qpc, kja::now(), kja::frequency())) {
        metadata_seen = true;
        ja_ok = true;
        return true;
    }
    for (int n = 0; n < 3; ++n) {
        kja_cam03_ja b{};
        if (channel.read_ja(b) && kja_flick01::fresh(b.qpc, kja::now(), kja::frequency())) pair_cache.remember(b);
        if (pair_cache.find(j.frame, j.qpc, ja) && kja_flick01::fresh(ja.qpc, kja::now(), kja::frequency())) {
            metadata_seen = true;
            ja_ok = true;
            return true;
        }
    }
    ja_ok = false;
    return false;
}
// Acquire the main view and its metadata together, without changing the shared-memory ABI. A bounded retry covers
// publication in between the two independent seqlocks.
bool cam03_read_view(kja_ja_block& j) {
    bool have = false;
    for (int n = 0; n < 3; ++n) {
        kja_ja_block b{};
        if (kja::read(shared->ja, b)) {
            j = b;
            have = true;
            if (!cam03b::stability_on || !(j.flags & KJA_JA_THIRD_PERSON) || cam03_pair_view(j)) return true;
        }
    }
    return have; // body can use its fresh main packet; camera retains its last matched pose, bounded to 100 ms.
}
// The CAM03 frame. True = CAM03 wrote the camera (override + camera object) and the caller returns.
bool cam03_frame(uintptr_t mod, uintptr_t camera, const kja_ja_block& j, Cam03Mode mode) {
    using namespace cam03b;
    if (!cfg.enabled || !s.valid || s.mod != mod) return false;
    if (fault) {
        ++stats.fb_fault;
        return false;
    }
    const bool third = (j.flags & KJA_JA_THIRD_PERSON) != 0;
    const uint64_t now = kja::now();
    if (!third) {
        ja_third_was = false;
        ja_fp_qpc = now;
        return false;
    }
    // Legacy allowed -1..2 frame lag. Fixed mode requires exact frame + timestamp, acquired with the main view. Camera
    // SPECIAL/ALLOW/aim/combat fields can change at a frame boundary.
    const int32_t lag = int32_t(j.frame - ja.ja_frame);
    const bool stable = stability_on; // all JKA 3P paths; native K2 without JKA never calls this policy
    const bool paired = stable ? cam03_pair_view(j) : ja_ok && lag >= -1 && lag <= 2;
    if (!paired) {
        ++stats.fb_unpaired;
        // A transient missing pair must not alternate K2 / JA / CAM03 collision sources. Bounded retention only for the
        // same camera/area/actor and a fresh, ordinary 3P gameplay call.
        if (stable && last_valid && last_module == mod && last_camera == camera && last_area == s.area &&
            last_actor == uint32_t(polled_equipment.player_id) && ms_since(rendered_qpc) <= 100.0 &&
            kja_cam03::len(kja_cam03::sub(V(j.feet_k2), last.target)) < 4.f &&
            (rendered_frame + 1 == frame || hold_frame + 1 == frame)) {
            if (write_pose(mod, camera, last_pos, last_q, last_fov)) {
                hold_frame = frame;
                state_code = 5;
                telemetry(&j);
                return true;
            }
        }
        return false;
    }
    if (ja.flags & KJA_CAM03_JA_SPECIAL) {
        ++stats.fb_special;
        return false;
    }
    const bool gate = mode == Cam03Mode::live      ? (ja.flags & KJA_CAM03_JA_ALLOW) != 0
                      : mode == Cam03Mode::classic ? (ja.flags & KJA_CAM03_JA_CLASSIC) != 0
                                                   : true;
    if (!gate || (!stable && cfg.collision_plus_ja && (ja.flags & KJA_CAM03_JA_CAM01_REFUSED))) {
        ++stats.fb_gate;
        return false;
    }
    // A dialogue return must solve behind the player, never seed from a remote K2 shot.
    const bool ci_cut_seed = camint13r_cut_seed();
    if (ci_cut_seed) {
        blend.on = false;
        st.reset();
    }
    // Transitions (DESIGN section 6).
    const bool same_context = !stable || (last_module == mod && last_camera == camera && last_area == s.area &&
                                          last_actor == uint32_t(polled_equipment.player_id));
    const bool continuing =
        same_context && (rendered_frame + 1 == frame || blend_frame + 1 == frame || hold_frame + 1 == frame);
    const bool resume = same_context && !continuing && last_valid && st.valid && ms_since(rendered_qpc) <= 250.0;
    const bool from_fp = !ja_third_was && ms_since(ja_fp_qpc) <= 250.0;
    ja_third_was = true;
    if (blend.on) {
        st.seed_from({blend.pos.x, blend.pos.y, blend.pos.z});
        blend.on = false;
    }
    const char* enter = nullptr;
    if (from_fp) {
        st.valid = false;
        st.tz_valid = false;
        enter = "from_fp";
    } // core seeds T - f * 1 m (K2's ctor seed)
    else if (!continuing && !resume)
        enter = mode == Cam03Mode::classic ? "classic" : mode == Cam03Mode::lease ? "lease" : "owner";
    if (enter && strcmp(enter, "from_fp") != 0 && !ci_cut_seed) {
        // Entry: this frame shows K2's own pose; from the next frame the same rules continue from it (jump 0 by
        // construction).
        if (!camera_valid) {
            ++stats.fb_gate;
            return false;
        }
        st.reset();
        st.seed_from({camera_observed.x, camera_observed.y, camera_observed.z});
        float ky = 0.f, ke = 0.f;
        kja_cam03::yaw_elev_of(camera_q, ky, ke);
        if (!write_pose(mod, camera, camera_observed, camera_q, camera_fov)) return false;
        last_pos = camera_observed;
        memcpy(last_q, camera_q, 16);
        last_fov = camera_fov;
        last_valid = true;
        float aim_yaw = 0.f, aim_pitch = 0.f;
        kja_cam03_hold::select_aim(true, ja, j.view_yaw_k2, j.view_pitch_deg, aim_yaw, aim_pitch);
        last = kja_cam03::Output{};
        last.pos = V(camera_observed);
        last.yaw_deg = ky - 90.f;
        last.e_cam = ke;
        last.e_aim = -aim_pitch;
        rendered_frame = frame;
        rendered_qpc = now;
        state_code = 2;
        if (cfg.log)
            log("CAM03 enter reason=%s k2_pos=(%.3f,%.3f,%.3f) k2_yaw=%.2f k2_elev=%.2f ja_yaw=%.2f ja_elev=%.2f jump_m=%.4f jump_deg=%.3f seeded=%d",
                enter, double(camera_observed.x), double(camera_observed.y), double(camera_observed.z), double(ky),
                double(ke), double(aim_yaw / kja_cam03::kDeg), double(-aim_pitch), 0.0, 0.0,
                int((ja.flags & KJA_CAM03_JA_SEEDED) != 0));
        if (cfg.log && (ja.flags & KJA_CAM03_JA_AIM))
            log("CAM03 enter aim from the JA hold: ja_view_yaw=%.2f ja_view_elev=%.2f (JA view and body unchanged)",
                double(j.view_yaw_k2 / kja_cam03::kDeg), double(-j.view_pitch_deg));
        ++stats.on;
        return true;
    }
    // The K2 rule.
    kja_cam03::Input in;
    // While JA holds K2's camera as the aim (KJA_CAM03_JA_AIM) the rule follows that aim.
    in.feet = V(j.feet_k2);
    kja_cam03_hold::select_aim(true, ja, j.view_yaw_k2, j.view_pitch_deg, in.view_yaw_rad, in.view_pitch_deg);
    if (ja.flags & KJA_CAM03_JA_AIM) ++stats.aim_hold;
    in.airborne = (j.flags & KJA_JA_IN_AIR) != 0 && !(j.flags & KJA_JA_ON_GROUND);
    in.crouched = (j.flags & KJA_JA_CROUCHED) != 0;
    in.hook = s.hook;
    in.dt = rendered_qpc ? float(kja::age_ms(rendered_qpc, now, kja::frequency()) / 1000.0) : 0.f;
    in.combat_c = ja.combat_c;
    in.combat_on = (ja.flags & KJA_CAM03_JA_ENGAGED) != 0;
    in.k2_combat_cam = s.combat;
    in.shake_yaw = s.shake_yaw;
    in.shake_pitch = s.shake_pitch;
    float fx_yaw = 0, fx_pitch = 0;
    sabervfx03::camera(fx_yaw, fx_pitch);
    in.shake_yaw += fx_yaw;
    in.shake_pitch +=
        fx_pitch +
        blastfeel02_camera::visual_pitch(); // additive after position/trace solve; sync subtracts the same total
    in.area = &area_style;
    in.row0 = &table.rows[0];
    in.row8 = &table.row(8);
    if (cfg.combat == kja_cam03::CombatFraming::k2 &&
        kja_cam03::combat_mix(in.combat_c, in.combat_on, in.k2_combat_cam, cfg.combat_switch) >= .5f) {
        const char* src = "none";
        in.head = k2_head_height(src);
        if (std::isfinite(in.head)) {
            ++stats.head_frames;
            stats.head += in.head;
        } else
            ++stats.head_fallback;
        const bool changed = std::isfinite(in.head) != std::isfinite(head_last) || strcmp(src, head_src_last) != 0 ||
                             (std::isfinite(in.head) && std::fabs(in.head - head_last) > .05f);
        if (cfg.log && changed && ms_since(head_logged_at) > 1000.0) {
            log("CAM03 combat ray origin head_h=%.3f source=%s (GetHeight 0x0085CB40; hook=%.3f)%s", double(in.head),
                src, double(s.hook), std::isfinite(in.head) ? "" : " -> target point fallback");
            head_logged_at = kja::now();
            head_last = in.head;
            head_src_last = src;
        }
    }
    kja_cam03::Style mdArea = area_style, mdRow0 = table.rows[0], mdRow8 = table.row(8);
    mdcam13s1_prepare(in, mdArea, mdRow0, mdRow8, j); // local styles; native table never mutated
    Trace t;
    t.scene = s.scene;
    t.exclude = s.onastick && s.follow ? s.follow : 0;
    if (!t.exclude) {
        __try {
            t.exclude = cam_player_body();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            t.exclude = 0;
        }
    }
    kja_cam03::Output o;
    bool faulted = false;
    uint32_t code = 0;
    if (!guarded_step(in, o, t, faulted, code, stable)) {
        if (faulted) set_fault("scene", code);
        ++stats.fb_fault;
        return false;
    }
    kja_vec3 pos = K(o.pos);
    float q[4];
    memcpy(q, o.q, 16);
    float fov = o.fov_v;
    if (cfg.fov == kja_cam03::FovMode::ja) {
        const float v = kja_cam::vertical_fov(j.fov_x_deg, s.aspect);
        if (v > 0.f) fov = v;
    }
    if (!stable && cfg.combat == kja_cam03::CombatFraming::cam02 && o.c > 0.f) {
        float jq[4];
        camera_quat(j, jq);
        const float jf = kja_cam::vertical_fov(j.fov_x_deg, s.aspect);
        pos = K(kja_cam03::lerp3(o.pos, V(j.cam_pos_k2), o.c));
        float bq[4];
        kja_cam03::quat_slerp(q, jq, o.c, bq);
        memcpy(q, bq, 16);
        if (jf > 0.f) fov = kja_cam03::lerp(fov, jf, o.c);
    }
    const kja_vec3 pos_rule_MOBFX13M =
        pos; // 1 cm sprint bob on the written pose only, never while the boom is shortened or reframed
    pos.z += kja_mobfx::bob_z(o.hits == 0u && o.pull <= .005f && o.rise <= .005f && o.c <= 0.f);
    __try {
        if (!write_pose(mod, camera, pos, q, fov)) return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        set_fault("write", 0xC0000005u);
        return false;
    }
    if (cfg.sync_k2_yaw) {
        __try {
            *reinterpret_cast<volatile float*>(kPendingYaw) = kja_cam03::wrap360(o.yaw_deg - in.shake_yaw);
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
    if (enter && cfg.log)
        log("CAM03 enter reason=from_fp boom_seed_m=%.2f (K2 free-look exit: 1 m -> %.2f m by halving)",
            double(kja_cam03::kSeedBack), double(area_style.distance));
    last = o;
    last.yaw_deg -= fx_yaw;
    last.pitch_deg -= fx_pitch;
    last_pos = pos_rule_MOBFX13M; // Hold/exit/shadow history keeps the un-bobbed K2-rule position
    // Keep pause/exit/metadata/aim history free of our transient render impulse.
    if (fx_yaw != 0 || fx_pitch != 0) {
        kja_cam03::quat_yaw_pitch(last.yaw_deg, last.pitch_deg, last_q);
        if (!stable && cfg.combat == kja_cam03::CombatFraming::cam02 && o.c > 0.f) {
            float jq[4], base_q[4];
            camera_quat(j, jq);
            memcpy(base_q, last_q, 16);
            kja_cam03::quat_slerp(base_q, jq, o.c, last_q);
        }
    } else
        memcpy(last_q, q, 16);
    memcpy(last.q, last_q, 16);
    last_fov = fov;
    last_valid = true;
    rendered_frame = frame;
    rendered_qpc = now;
    state_code = 1;
    reticle_on = o.reticle && kja_hud02::runtime.enabled;
    reticle_y = o.reticle_y;
    reticle_frame = frame;
    ++stats.on;
    stats.d += o.d;
    stats.eye_h += pos.z - j.feet_k2.z;
    stats.e_cam += o.e_cam;
    stats.e_aim += o.e_aim;
    stats.c += o.c;
    if (o.pull > 0.f) {
        ++stats.pull_frames;
        stats.pull_max = std::max(stats.pull_max, o.pull);
        stats.rise_max = std::max(stats.rise_max, o.rise);
    }
    for (int i = 0; i < 5; ++i)
        if (o.hits & (1u << i)) ++stats.hits[i];
    if (o.window_clamped) ++stats.window_clamped;
    if (o.reticle) ++stats.reticle_frames;
    if (o.c >= .5f) ++stats.combat_frames;
    shadow_sample(j);
    telemetry(&j);
    return true;
}
// Gameplay exits (F10 off, Classic switch, combat-mode change, owner -> K2 for a Classic round): 250 ms pose blend from
// the last CAM03 pose to K2's own pose (both known pre-render). Yaw is already equal (pending-yaw sync). True =
// rendered. Reason == nullptr: a scripted hold (dialogue/cutscene not caught by scripted_barrier): cut, as K2 cuts.
bool cam03_exit_frame(uintptr_t mod, uintptr_t camera, const char* reason) {
    using namespace cam03b;
    if (!cfg.enabled || fault || !s.valid || !camera_valid) {
        blend.on = false;
        return false;
    }
    if (!reason && blend.on) {
        blend.on = false;
        return false;
    } // a scripted hold during a blend: cut
    const uint64_t now = kja::now();
    if (rendered_frame + 1 == frame && !blend.on) {
        if (!reason) reason = "scripted";
        if (cfg.exit_blend_s <= 0.f || !strcmp(reason, "scripted")) {
            if (cfg.log && exit_logged_frame != rendered_frame)
                log("CAM03 exit reason=%s mode=cut last_pos=(%.3f,%.3f,%.3f) k2_pos=(%.3f,%.3f,%.3f)", reason,
                    double(last_pos.x), double(last_pos.y), double(last_pos.z), double(camera_observed.x),
                    double(camera_observed.y), double(camera_observed.z));
            exit_logged_frame = rendered_frame;
            return false;
        }
        blend.on = true;
        blend.t0 = now;
        blend.pos = last_pos;
        memcpy(blend.q, last_q, 16);
        blend.fov = last_fov;
        blend.reason = reason;
        exit_logged_frame = rendered_frame;
        float ky = 0.f, ke = 0.f;
        kja_cam03::yaw_elev_of(camera_q, ky, ke);
        if (cfg.log)
            log("CAM03 exit reason=%s mode=blend last_pos=(%.3f,%.3f,%.3f) last_yaw=%.2f last_elev=%.2f k2_pos=(%.3f,%.3f,%.3f) k2_elev=%.2f pending_yaw=%.2f",
                reason, double(last_pos.x), double(last_pos.y), double(last_pos.z),
                double(kja_cam03::protocol_from_psi_deg(last.yaw_deg)), double(last.e_cam), double(camera_observed.x),
                double(camera_observed.y), double(camera_observed.z), double(ke),
                double(kja_cam03::wrap360(last.yaw_deg)));
    }
    if (!blend.on) return false;
    const float t = float(kja::age_ms(blend.t0, now, kja::frequency()) / 1000.0) / cfg.exit_blend_s;
    if (t >= 1.f) {
        blend.on = false;
        state_code = 0;
        return false;
    }
    const float w = kja_cam03::smoothstep(t);
    const kja_vec3 pos = K(kja_cam03::lerp3(V(blend.pos), V(camera_observed), w));
    float q[4];
    kja_cam03::quat_slerp(blend.q, camera_q, w, q);
    const float fov = kja_cam03::lerp(blend.fov, camera_fov, w);
    bool ok = false;
    __try {
        ok = write_pose(mod, camera, pos, q, fov);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    if (!ok) {
        blend.on = false;
        return false;
    }
    blend_frame = frame;
    state_code = 3;
    return true;
}
// 3P pause (hold, no GUI): keep the last CAM03 pose.
bool cam03_pause_frame(uintptr_t mod, uintptr_t camera, const kja_ja_block& j) {
    using namespace cam03b;
    if (!cfg.enabled || fault || !cfg.pause_hold || !last_valid || !(j.flags & KJA_JA_THIRD_PERSON)) return false;
    if (!(rendered_frame + 1 == frame || hold_frame + 1 == frame)) return false;
    bool ok = false;
    __try {
        ok = write_pose(mod, camera, last_pos, last_q, last_fov);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    if (!ok) return false;
    if (hold_frame + 1 != frame && cfg.log)
        log("CAM03 hold begin pos=(%.3f,%.3f,%.3f)", double(last_pos.x), double(last_pos.y), double(last_pos.z));
    hold_frame = frame;
    state_code = 4;
    return true;
}
// Picks and lock-on (pick_view_CAM03_v001.h): {CAM03 camera position, aim direction} on CAM03 3P frames.
bool cam03_pick(const kja_ja_block& j, kja_vec3& pos, kja_vec3& fwd) {
    using namespace cam03b;
    if (!cfg.enabled || fault || !last_valid || !(j.flags & KJA_JA_THIRD_PERSON) || state_code != 1) return false;
    if (!(rendered_frame == frame || rendered_frame + 1 == frame)) return false;
    float yaw = j.view_yaw_k2, down = j.view_pitch_deg;
    kja_cam03_hold::select_aim(ja_ok && int32_t(j.frame - ja.ja_frame) >= -1 && int32_t(j.frame - ja.ja_frame) <= 2, ja,
                               j.view_yaw_k2, j.view_pitch_deg, yaw, down);
    down *= kja_cam03::kDeg;
    if (!std::isfinite(yaw) || !std::isfinite(down)) return false;
    pos = last_pos;
    fwd = {std::cos(down) * std::cos(yaw), std::cos(down) * std::sin(yaw), -std::sin(down)};
    return true;
}
// One predicate for the reticle draw below and for the heat arc, which anchors beside this reticle in third person
// (heat_hud_HEAT01_v001.inl, forward-declared there).
bool cam03_reticle_live(float& y) {
    using namespace cam03b;
    const bool live = reticle_on && (reticle_frame == frame || reticle_frame + 1 == frame);
    if (live) y = reticle_y;
    return live;
}
// 3P aim reticle, chained in front of the HUD overlay (FPV01's centre cross is first person only).
bool aim13n_owns_reticle(); // (aim13n_bridge_AIM13N_v002.inl): its 3P crosshair replaces this reticle while drawn
void cam03_overlay(uintptr_t mi, float dt) {
    using namespace cam03b;
    float live_y = .5f;
    if (!aim13n_owns_reticle() && cam03_reticle_live(live_y) && wglGetCurrentContext()) {
        GLint viewport[4]{}, mode = 0;
        glGetIntegerv(GL_VIEWPORT, viewport);
        glGetIntegerv(GL_MATRIX_MODE, &mode);
        if (viewport[2] > 0 && viewport[3] > 0) {
            glPushAttrib(GL_ALL_ATTRIB_BITS);
            glMatrixMode(GL_PROJECTION);
            glPushMatrix();
            glLoadIdentity();
            glOrtho(0, viewport[2], 0, viewport[3], -1, 1);
            glMatrixMode(GL_MODELVIEW);
            glPushMatrix();
            glLoadIdentity();
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_LIGHTING);
            glDisable(GL_TEXTURE_2D);
            glDisable(GL_ALPHA_TEST);
            glDisable(GL_FOG);
            glDisable(GL_SCISSOR_TEST);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            const float x = viewport[2] * .5f, y = viewport[3] * (1.f - kja_cam03::clampf(reticle_y, .02f, .98f));
            const float sc = std::clamp(viewport[3] / 1080.f, .75f, 1.5f), r = 6.f * sc;
            glLineWidth(1.5f);
            glColor4f(.8f, 1.f, 1.f, .85f * heat01_crosshair_alpha());
            glBegin(GL_LINE_LOOP);
            for (int i = 0; i < 16; ++i) {
                const float a = float(i) * kja_cam03::kPi / 8.f;
                glVertex2f(x + r * std::cos(a), y + r * std::sin(a));
            }
            glEnd();
            glBegin(GL_POINTS);
            glVertex2f(x, y);
            glEnd();
            glPopMatrix();
            glMatrixMode(GL_PROJECTION);
            glPopMatrix();
            glMatrixMode(mode);
            glPopAttrib();
        }
    }
    if (overlay_previous) overlay_previous(mi, dt);
}
void cam03_status() {
    cam03b::status(true);
}
