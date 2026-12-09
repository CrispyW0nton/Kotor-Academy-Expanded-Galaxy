// The Serroco speeder boss on 302NAR. Our own design, written fresh by us; Nothing here is taken from any decompiled
// game or study. The pilot creature (tag kja_srspd_pilot) stands in the speeder hull, which this module attaches at its
// cutscenedummy (idle model = engines off, thrust model = engine flames). ENEMY01 never grants it to JA. Every frame
// this module moves it along the [speeder40] route, fires its rockets / turbolasers / repeater bolts as client
// projectiles at the player, gates the damage it takes in flight (thrown saber, wrist rockets, Force powers and
// non-blaster damage types only), knocks it out of the air to a crash spot after enough of those hits, lets it be hit
// freely while stunned, and plays the two death scenes. K2 keeps its HP (normal enemy health bar); the template's
// Min1HP keeps it alive until our death scene, which kills it at the end. Included in JR01 after kja_calo_host.
#include "speeder40_state_v001.h"
namespace kja_speeder40 {
namespace hc = kja_holster01;
namespace hn = kja_holster01_native;
namespace nat = kja_enemy_native;
namespace vx = kja_vfx_native;
using V = kja_vec3;
inline V mk(float x, float y, float z) {
    V v{};
    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}
inline V add(V a, V b) {
    return mk(a.x + b.x, a.y + b.y, a.z + b.z);
}
inline V sub(V a, V b) {
    return mk(a.x - b.x, a.y - b.y, a.z - b.z);
}
inline V mul(V a, float s) {
    return mk(a.x * s, a.y * s, a.z * s);
}
inline float dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline float len(V a) {
    return std::sqrt(dot(a, a));
}
inline float flat(V a) {
    return std::sqrt(a.x * a.x + a.y * a.y);
}
inline V unit(V a) {
    const float l = len(a);
    return l > 1e-4f ? mul(a, 1.f / l) : mk(0, 0, 0);
}
inline V lerp(V a, V b, float t) {
    return add(a, mul(sub(b, a), t));
}
inline bool fin(V a) {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}
inline float smooth(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
constexpr float PI = 3.14159265f;
inline float wrap(float a) {
    while (a > PI) a -= 2 * PI;
    while (a < -PI) a += 2 * PI;
    return a;
}
inline float turn(float from, float to, float step) {
    const float d = wrap(to - from);
    return wrap(from + std::clamp(d, -step, step));
}
inline float yaw_of(V d) {
    return std::atan2(d.y, d.x);
}
inline V catmull(V p0, V p1, V p2, V p3, float t) {
    const float t2 = t * t, t3 = t2 * t;
    auto c = [&](float a, float b, float cc, float d) {
        return .5f * ((2 * b) + (-a + cc) * t + (2 * a - 5 * b + 4 * cc - d) * t2 + (-a + 3 * b - 3 * cc + d) * t3);
    };
    return mk(c(p0.x, p1.x, p2.x, p3.x), c(p0.y, p1.y, p2.y, p3.y), c(p0.z, p1.z, p2.z, p3.z));
}

// config
struct Wp {
    V p{};
    float speed = 14.f, hold = 0.f;
    int attack = 0;
}; // attack: 0 none, 1 rockets, 2 turbolaser, 3 strafe (fly-through), 4 both
struct Spot {
    V p{};
    float yaw = 0.f;
};
struct Config {
    bool enabled = true, trace = true;
    char module[17] = "302nar", idle[17] = "kja_srspd_idle", thrust[17] = "kja_srspd_thrust",
         hook[33] = "cutscenedummy";
    std::vector<Wp> route, entry;
    std::vector<Spot> crash, wrecks;
    Spot wreck{};
    bool have_wreck = false;
    V cam{}, cam2{};
    bool have_cam = false, have_cam2 = false, crash_scene = true;
    float scene_s = 9.f, pitch_max_deg = 28.f; // Scene camera spots (optional), scene length, nose dip limit
    char hover[17] = "";                       // Hull model while it hovers at a stop (empty = the thrust model)
    char turret[17] = "";
    V turret_at{};
    bool have_turret = false; // The rocket launcher on top as its own turning piece (model, pivot in hull space)
    std::vector<V> at_rocket, at_turbo,
        at_blaster; // Muzzle points in hull space (x right, y nose, z up, origin = the pilot's feet); empty = the built-in guess
    float skid_m = 9.f, stun_s = 10.f, immune_s = 4.f, knock_points = 2.f, force_points = 2.f, other_points = 1.f;
    int rocket_direct = 20, rocket_splash = 10, bolt = 14, strafe = 6;
    float splash_m = 3.2f;
    int seek_count = 4, sweep_count = 8, sweep_splash = 6;
    float
        seek_turn = 3.f,
        sweep_len_m =
            20.f; // Tracking rockets per volley + their turn rate (rad/s); ground volley: rockets, blast damage, line length
    unsigned allow_mask =
        0x0ff8u; // universal, acid, cold, light side, electrical, fire, dark side, sonic, ion (not energy / physical)
    float
        blaster_points = .15f,
        repeater_points = .45f, power_points = 1.f,
        blaster_damage =
            .35f; // blaster fire in flight: knockdown points per hit (ordinary / heavy or repeating blaster / Power Blast) and the share of an ordinary hit's damage that gets through
    float rest_s = 5.f;
    int turbo_count = 7; // quiet hover after a stop's volleys; turbolaser bolts per volley
    float catch_m = 2.8f, catch_cool_s = 2.5f, push_m = 12.f, push_window_s = 1.f;
    int return_damage = 45;   // Force catch / Force push on its rockets; what its own rocket does to it
    float test_knock_s = 0.f; /* Self-test only */
    int test_hp = 0;          /* Retired */
    float ground_damage = 4.f, test_dmg_x = 0.f; /* Damage x on the ground; self-test x */
    bool heap_check = false;
    bool test_skip_all_vfx = false, test_skip_snd = false, test_no_turret = false;
    uint32_t test_skip_vfx[16]{};
    unsigned test_skip_n = 0;
    bool test_no_hull = false, test_no_draw = false, test_no_dep = false, test_no_render = false,
         test_no_shots = false; // SPEEDER50J // KJA_SPEEDER_HEAPCHECK=1 (our own test runs)
};
inline Config cfg;
inline int parse_floats(
    const wchar_t* s, float* out,
    int n) { // Returned bool, so every route / entry / crash line read as 1 value and the boss was switched off (config enabled=0 route=0)
    int k = 0;
    const wchar_t* p = s;
    while (*p && k < n) {
        wchar_t* e = nullptr;
        const float v = std::wcstof(p, &e);
        if (e == p) break;
        out[k++] = v;
        p = e;
        while (*p == L',' || *p == L' ') ++p;
    }
    return k;
}
namespace walker57j {
inline void configure(const wchar_t* ini);
}
// (REWORK57 step F, patch_speeder57c_v001 docstring): the speeder's Classic profile.
namespace speeder57c {
struct Prof {
    float rest_s = 5.f, blaster_damage = .35f, blaster_points = .15f, repeater_points = .45f;
    int seek_count = 4, sweep_count = 8, turbo_count = 7;
};
inline Prof jka, cl;
inline bool on = true, captured = false, applied = false;
inline Prof read_cfg() {
    Prof p;
    p.rest_s = cfg.rest_s;
    p.blaster_damage = cfg.blaster_damage;
    p.blaster_points = cfg.blaster_points;
    p.repeater_points = cfg.repeater_points;
    p.seek_count = cfg.seek_count;
    p.sweep_count = cfg.sweep_count;
    p.turbo_count = cfg.turbo_count;
    return p;
}
inline void write_cfg(const Prof& p) {
    cfg.rest_s = p.rest_s;
    cfg.blaster_damage = p.blaster_damage;
    cfg.blaster_points = p.blaster_points;
    cfg.repeater_points = p.repeater_points;
    cfg.seek_count = p.seek_count;
    cfg.sweep_count = p.sweep_count;
    cfg.turbo_count = p.turbo_count;
}
inline void reset(const wchar_t* ini) {
    auto f = [&](const wchar_t* k, float d, float lo, float hi) {
        wchar_t b[32]{}, dd[32]{};
        swprintf_s(dd, L"%g", double(d));
        GetPrivateProfileStringW(L"speeder40", k, dd, b, 32, ini);
        const float v = float(_wtof(b));
        return std::isfinite(v) ? std::clamp(v, lo, hi) : d;
    };
    on = GetPrivateProfileIntW(L"speeder40", L"classic_profile", 1, ini) != 0;
    captured = false;
    applied = false;
    cl.rest_s = f(L"classic_rest_s", 10.f, 0.f, 30.f);
    cl.seek_count = int(f(L"classic_seek_count", 2.f, 1.f, 8.f));
    cl.sweep_count = int(f(L"classic_sweep_count", 4.f, 1.f, 12.f));
    cl.turbo_count = int(f(L"classic_turbo_count", 5.f, 1.f, 16.f));
    cl.blaster_damage = f(L"classic_blaster_damage", .6f, 0.f, 1.f);
    cl.blaster_points = f(L"classic_blaster_points", .35f, 0.f, 10.f);
    cl.repeater_points = f(L"classic_repeater_points", .7f, 0.f, 10.f);
    log("SPEEDER57C config on=%d classic: rest_s=%.1f seek=%d sweep=%d turbo=%d blaster_damage=%.2f points=%.2f/%.2f",
        int(on), double(cl.rest_s), cl.seek_count, cl.sweep_count, cl.turbo_count, double(cl.blaster_damage),
        double(cl.blaster_points), double(cl.repeater_points));
}
inline void apply() {
    if (!captured) {
        jka = read_cfg();
        captured = true;
        applied = false;
    }
    const bool classic = on && kja::galaxy_travel204::classic355 && kja::galaxy_travel204::classic355();
    if (classic == applied) return;
    const Prof& p = classic ? cl : jka;
    write_cfg(p);
    applied = classic;
    log("SPEEDER57C classic profile %s rest_s=%.1f seek=%d sweep=%d turbo=%d blaster_damage=%.2f points=%.2f/%.2f",
        classic ? "on" : "off", double(p.rest_s), p.seek_count, p.sweep_count, p.turbo_count, double(p.blaster_damage),
        double(p.blaster_points), double(p.repeater_points));
}
} // namespace speeder57c
void configure(const wchar_t* ini) {
    walker57j::configure(ini); // [walker57] jka_* keys
    cfg = Config{};
    speeder57c::reset(ini); // Classic values; the loaded (JKA) values are captured at the first tick
    cfg.enabled = GetPrivateProfileIntW(L"speeder40", L"enabled", 1, ini) != 0;
    cfg.trace = GetPrivateProfileIntW(L"speeder40", L"trace", 1, ini) != 0;
    wchar_t buf[256]{};
    auto str = [&](const wchar_t* key, char* out, size_t cap) {
        if (GetPrivateProfileStringW(L"speeder40", key, L"", buf, 256, ini)) {
            size_t i = 0;
            for (; buf[i] && i + 1 < cap; ++i) out[i] = char(buf[i]);
            out[i] = 0;
        }
    };
    str(L"module", cfg.module, sizeof cfg.module);
    str(L"idle", cfg.idle, sizeof cfg.idle);
    str(L"thrust", cfg.thrust, sizeof cfg.thrust);
    str(L"hook", cfg.hook, sizeof cfg.hook);
    auto num = [&](const wchar_t* key, float def) {
        if (!GetPrivateProfileStringW(L"speeder40", key, L"", buf, 256, ini)) return def;
        float v = def;
        parse_floats(buf, &v, 1);
        return v;
    };
    cfg.skid_m = num(L"skid_m", cfg.skid_m);
    cfg.stun_s = num(L"stun_s", cfg.stun_s);
    cfg.immune_s = num(L"immune_s", cfg.immune_s);
    cfg.knock_points = num(L"knock_points", cfg.knock_points);
    cfg.force_points = num(L"force_points", cfg.force_points);
    cfg.other_points = num(L"other_points", cfg.other_points);
    cfg.rocket_direct = int(num(L"rocket_direct", float(cfg.rocket_direct)));
    cfg.rocket_splash = int(num(L"rocket_splash", float(cfg.rocket_splash)));
    cfg.bolt = int(num(L"bolt", float(cfg.bolt)));
    cfg.strafe = int(num(L"strafe", float(cfg.strafe)));
    cfg.splash_m = num(L"splash_m", cfg.splash_m);
    cfg.allow_mask = unsigned(num(L"allow_mask", float(cfg.allow_mask)));
    cfg.blaster_points = std::clamp(num(L"blaster_points", cfg.blaster_points), 0.f, 10.f);
    cfg.repeater_points = std::clamp(num(L"repeater_points", cfg.repeater_points), 0.f, 10.f);
    cfg.power_points = std::clamp(num(L"power_points", cfg.power_points), 0.f, 10.f);
    cfg.blaster_damage = std::clamp(num(L"blaster_damage", cfg.blaster_damage), 0.f, 1.f);
    cfg.rest_s = std::clamp(num(L"rest_s", cfg.rest_s), 0.f, 30.f);
    cfg.turbo_count = std::clamp(int(num(L"turbo_count", float(cfg.turbo_count))), 1, 16);
    cfg.catch_m = std::clamp(num(L"catch_m", cfg.catch_m), 1.2f, 8.f);
    cfg.catch_cool_s = std::clamp(num(L"catch_cool_s", cfg.catch_cool_s), 0.f, 30.f);
    cfg.push_m = std::clamp(num(L"push_m", cfg.push_m), 2.f, 40.f);
    cfg.push_window_s = std::clamp(num(L"push_window_s", cfg.push_window_s), .1f, 5.f);
    cfg.return_damage = std::clamp(int(num(L"return_damage", float(cfg.return_damage))), 1, 255);
    {
        char e[8]{};
        cfg.heap_check = GetEnvironmentVariableA("KJA_SPEEDER_HEAPCHECK", e, sizeof e) > 0 && e[0] == '1';
    }
    if (GetPrivateProfileIntW(L"speeder40", L"heap_check", 0, ini)) cfg.heap_check = true;
    cfg.test_knock_s = float(GetPrivateProfileIntW(L"speeder40", L"test_knock_s", 0, ini));
    cfg.ground_damage = std::clamp(num(L"ground_damage", cfg.ground_damage), 1.f, 20.f);
    cfg.test_dmg_x = float(GetPrivateProfileIntW(L"speeder40", L"test_dmg_x", 0, ini)); // Self-test only
    {
        wchar_t sv[160]{};
        GetPrivateProfileStringW(L"speeder40", L"test_skip_vfx", L"", sv, 160, ini);
        if (!_wcsicmp(sv, L"all"))
            cfg.test_skip_all_vfx = true;
        else
            for (wchar_t* q = sv; *q && cfg.test_skip_n < 16;) {
                while (*q == L',' || *q == L' ') ++q;
                if (!*q) break;
                wchar_t* e = nullptr;
                const unsigned long v = wcstoul(q, &e, 10);
                if (e == q) break;
                cfg.test_skip_vfx[cfg.test_skip_n++] = uint32_t(v);
                q = e;
            }
        cfg.test_skip_snd = GetPrivateProfileIntW(L"speeder40", L"test_skip_snd", 0, ini) != 0;
        cfg.test_no_turret = GetPrivateProfileIntW(L"speeder40", L"test_no_turret", 0, ini) != 0;
        if (cfg.test_skip_all_vfx || cfg.test_skip_n || cfg.test_skip_snd || cfg.test_no_turret)
            log("SPEEDER50I self-test skips vfx_all=%d vfx_ids=%u snd=%d turret=%d", int(cfg.test_skip_all_vfx),
                cfg.test_skip_n, int(cfg.test_skip_snd), int(cfg.test_no_turret));
    }
    if (cfg.test_knock_s > 0.f)
        log("SPEEDER50G self-test knock every %.0f s of vulnerable flight; heap_check=%d", double(cfg.test_knock_s),
            int(cfg.heap_check));
    log("SPEEDER50 config v001 blaster_points=%.2f repeater=%.2f power=%.2f blaster_damage=%.2f rest_s=%.1f turbolaser_bolts=%d catch_m=%.1f catch_cool_s=%.1f push_m=%.1f push_window_s=%.1f return_damage=%d heap_check=%d",
        double(cfg.blaster_points), double(cfg.repeater_points), double(cfg.power_points), double(cfg.blaster_damage),
        double(cfg.rest_s), cfg.turbo_count, double(cfg.catch_m), double(cfg.catch_cool_s), double(cfg.push_m),
        double(cfg.push_window_s), cfg.return_damage, int(cfg.heap_check));
    cfg.seek_count = std::clamp(int(num(L"seek_count", float(cfg.seek_count))), 1, 8);
    cfg.sweep_count = std::clamp(int(num(L"sweep_count", float(cfg.sweep_count))), 1, 12);
    cfg.sweep_splash = int(num(L"sweep_splash", float(cfg.sweep_splash)));
    cfg.seek_turn = std::clamp(num(L"seek_turn", cfg.seek_turn), .5f, 10.f);
    cfg.sweep_len_m = std::clamp(num(L"sweep_len_m", cfg.sweep_len_m), 4.f, 60.f);
    log("SPEEDER46 rockets tracking=%d turn=%.1f ground=%d line_m=%.1f ground_damage=%d", cfg.seek_count,
        double(cfg.seek_turn), cfg.sweep_count, double(cfg.sweep_len_m), cfg.sweep_splash);
    wchar_t key[16]{};
    float f[6]{};
    for (int i = 1; i <= 40; ++i) {
        swprintf_s(key, L"wp%d", i);
        if (!GetPrivateProfileStringW(L"speeder40", key, L"", buf, 256, ini)) break;
        const int n = parse_floats(buf, f, 6);
        if (n < 4) break;
        Wp w{};
        w.p = mk(f[0], f[1], f[2]);
        w.speed = f[3];
        w.hold = n > 4 ? f[4] : 0.f;
        w.attack = n > 5 ? int(f[5]) : 0;
        cfg.route.push_back(w);
    }
    for (int i = 1; i <= 12; ++i) {
        swprintf_s(key, L"in%d", i);
        if (!GetPrivateProfileStringW(L"speeder40", key, L"", buf, 256, ini)) break;
        const int n = parse_floats(buf, f, 4);
        if (n < 4) break;
        Wp w{};
        w.p = mk(f[0], f[1], f[2]);
        w.speed = f[3];
        cfg.entry.push_back(w);
    }
    for (int i = 1; i <= 8; ++i) {
        swprintf_s(key, L"crash%d", i);
        if (!GetPrivateProfileStringW(L"speeder40", key, L"", buf, 256, ini)) break;
        const int n = parse_floats(buf, f, 4);
        if (n < 3) break;
        Spot s{};
        s.p = mk(f[0], f[1], f[2]);
        s.yaw = (n > 3 ? f[3] : 0.f) * PI / 180.f;
        cfg.crash.push_back(s);
    }
    if (GetPrivateProfileStringW(L"speeder40", L"wreck", L"", buf, 256, ini)) {
        const int n = parse_floats(buf, f, 4);
        if (n >= 3) {
            cfg.wreck.p = mk(f[0], f[1], f[2]);
            cfg.wreck.yaw = (n > 3 ? f[3] : 0.f) * PI / 180.f;
            cfg.have_wreck = true;
        }
    }
    // Several crash spots (wreck1..8; the old single `wreck` still counts), the scene camera spot, scene length, nose
    // dip
    if (cfg.have_wreck) cfg.wrecks.push_back(cfg.wreck);
    for (int i = 1; i <= 8; ++i) {
        swprintf_s(key, L"wreck%d", i);
        if (!GetPrivateProfileStringW(L"speeder40", key, L"", buf, 256, ini)) break;
        const int n = parse_floats(buf, f, 4);
        if (n < 3) break;
        Spot s{};
        s.p = mk(f[0], f[1], f[2]);
        s.yaw = (n > 3 ? f[3] : 0.f) * PI / 180.f;
        cfg.wrecks.push_back(s);
    }
    if (!cfg.wrecks.empty()) {
        cfg.wreck = cfg.wrecks[0];
        cfg.have_wreck = true;
    }
    if (GetPrivateProfileStringW(L"speeder40", L"cam", L"", buf, 256, ini) && parse_floats(buf, f, 3) >= 3) {
        cfg.cam = mk(f[0], f[1], f[2]);
        cfg.have_cam = true;
    }
    if (GetPrivateProfileStringW(L"speeder40", L"cam2", L"", buf, 256, ini) && parse_floats(buf, f, 3) >= 3) {
        cfg.cam2 = mk(f[0], f[1], f[2]);
        cfg.have_cam2 = true;
    }
    cfg.scene_s = std::clamp(num(L"scene_s", cfg.scene_s), 2.f, 20.f);
    cfg.pitch_max_deg = std::clamp(num(L"pitch_max_deg", cfg.pitch_max_deg), 0.f, 60.f);
    cfg.crash_scene = num(L"crash_scene", 1.f) != 0.f;
    str(L"hover", cfg.hover, sizeof cfg.hover);
    str(L"turret", cfg.turret, sizeof cfg.turret);
    if (GetPrivateProfileStringW(L"speeder40", L"turret_at", L"", buf, 256, ini) && parse_floats(buf, f, 3) >= 3) {
        cfg.turret_at = mk(f[0], f[1], f[2]);
        cfg.have_turret = cfg.turret[0] != 0;
    }
    log("SPEEDER41 turret=%s have=%d pivot=%.2f,%.2f,%.2f", cfg.turret[0] ? cfg.turret : "-", int(cfg.have_turret),
        double(cfg.turret_at.x), double(cfg.turret_at.y), double(cfg.turret_at.z));
    {
        const wchar_t* names[3] = {L"rocket_at%d", L"turbo_at%d", L"blaster_at%d"};
        std::vector<V>* lists[3] = {&cfg.at_rocket, &cfg.at_turbo, &cfg.at_blaster};
        for (int k = 0; k < 3; ++k)
            for (int i = 1; i <= 8; ++i) {
                swprintf_s(key, names[k], i);
                if (!GetPrivateProfileStringW(L"speeder40", key, L"", buf, 256, ini)) break;
                if (parse_floats(buf, f, 3) < 3) break;
                lists[k]->push_back(mk(f[0], f[1], f[2]));
            }
        log("SPEEDER41 muzzle points rockets=%u turbolasers=%u blasters=%u", unsigned(cfg.at_rocket.size()),
            unsigned(cfg.at_turbo.size()), unsigned(cfg.at_blaster.size()));
    }
    if (cfg.route.size() < 4) cfg.enabled = false;
    {
        unsigned stops = 0;
        for (const auto& w : cfg.route)
            if (w.hold > 0.f) ++stops;
        log("SPEEDER40 config enabled=%d module=%s route=%u stops=%u entry=%u stun_sites=%u crash_sites=%u cam=%d/%d scene_s=%.1f crash_scene=%d pitch_max=%.0f stun_s=%.1f knock=%.1f splash_m=%.1f allow_mask=0x%x models=%s/%s/%s hook=%s",
            int(cfg.enabled), cfg.module, unsigned(cfg.route.size()), stops, unsigned(cfg.entry.size()),
            unsigned(cfg.crash.size()), unsigned(cfg.wrecks.size()), int(cfg.have_cam), int(cfg.have_cam2),
            double(cfg.scene_s), int(cfg.crash_scene), double(cfg.pitch_max_deg), double(cfg.stun_s),
            double(cfg.knock_points), double(cfg.splash_m), cfg.allow_mask, cfg.idle, cfg.thrust,
            cfg.hover[0] ? cfg.hover : "-", cfg.hook);
    }
}

// The self-test skip keys, re-read at every fight start
inline void read_skips50i(const wchar_t* ini) {
    wchar_t sv[160]{};
    GetPrivateProfileStringW(L"speeder40", L"test_skip_vfx", L"", sv, 160, ini);
    cfg.test_skip_all_vfx = !_wcsicmp(sv, L"all");
    cfg.test_skip_n = 0;
    if (!cfg.test_skip_all_vfx)
        for (wchar_t* q = sv; *q && cfg.test_skip_n < 16;) {
            while (*q == L',' || *q == L' ') ++q;
            if (!*q) break;
            wchar_t* e = nullptr;
            const unsigned long v = wcstoul(q, &e, 10);
            if (e == q) break;
            cfg.test_skip_vfx[cfg.test_skip_n++] = uint32_t(v);
            q = e;
        }
    cfg.test_skip_snd = GetPrivateProfileIntW(L"speeder40", L"test_skip_snd", 0, ini) != 0;
    cfg.test_no_turret = GetPrivateProfileIntW(L"speeder40", L"test_no_turret", 0, ini) != 0;
    cfg.test_no_hull = GetPrivateProfileIntW(L"speeder40", L"test_no_hull", 0, ini) != 0;
    cfg.test_no_draw = GetPrivateProfileIntW(L"speeder40", L"test_no_draw", 0, ini) != 0;
    cfg.test_no_dep = GetPrivateProfileIntW(L"speeder40", L"test_no_dep", 0, ini) != 0;
    cfg.test_no_render = GetPrivateProfileIntW(L"speeder40", L"test_no_render", 0, ini) != 0;
    cfg.test_no_shots = GetPrivateProfileIntW(L"speeder40", L"test_no_shots", 0, ini) != 0;
    log("SPEEDER50J self-test no_hull=%d no_draw=%d no_dep=%d no_render=%d no_shots=%d", int(cfg.test_no_hull),
        int(cfg.test_no_draw), int(cfg.test_no_dep), int(cfg.test_no_render), int(cfg.test_no_shots));
    log("SPEEDER50I self-test skips vfx_all=%d vfx_ids=%u first=%u snd=%d turret=%d", int(cfg.test_skip_all_vfx),
        cfg.test_skip_n, cfg.test_skip_n ? cfg.test_skip_vfx[0] : 0u, int(cfg.test_skip_snd), int(cfg.test_no_turret));
}
// native helpers
// SPEEDER50H HEAPWATCH: the last 16 effects / sounds / projectiles the speeder asked for (heap_check=1 runs only)
struct Hw50h {
    uint32_t tick = 0, id = 0;
    const char* what = "";
};
inline Hw50h hw_ring[16]{};
inline unsigned hw_n = 0, hw_left = 0, hw_tick = 0;
inline void hw_note(const char* what, uint32_t id) {
    Hw50h& r = hw_ring[hw_n++ % 16u];
    r.tick = hw_tick;
    r.id = id;
    r.what = what ? what : "";
    hw_left = 150;
}
inline bool vfx(uint32_t id, V p) {
    hw_note("vfx", id);
    if (cfg.test_skip_all_vfx) return false;
    for (unsigned i = 0; i < cfg.test_skip_n; ++i)
        if (cfg.test_skip_vfx[i] == id) return false;
    __try {
        const auto cc = vx::creature(vx::client());
        const auto area = cc ? vx::at<uintptr_t>(cc, 0x20) : 0;
        return area && reinterpret_cast<int(__thiscall*)(void*, uint32_t, float, float, float)>(0x7a7ac0)(
                           vx::ptr(area), id, p.x, p.y, p.z) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool snd(const char* name, V p) {
    hw_note(name, 0);
    if (cfg.test_skip_snd) return false;
    __try {
        return vx::sound(name, p, 15);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool snd_gain(const char* name, V p, float gain) {
    hw_note(name, 0);
    if (cfg.test_skip_snd) return false;
    __try {
        return vx::sound_gain(name, p, 15, gain);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void glow50h(const char* model, V p, V v, unsigned life) {
    hw_note(model, 2);
    __try {
        vx::make(model, p, v, 1, life);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
} // Fire-and-forget
inline uint32_t shot_make(const char* model, V p, V v) {
    hw_note(model, 1);
    __try {
        return vx::make(model, p, v, 1, 250);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
inline void shot_move(uint32_t vid, V p, V v) {
    __try {
        if (const auto q = vx::projectile(vid)) {
            vx::position(q, p);
            vx::direction(q, v);
            vx::at<uint32_t>(q, 0x120) = 250;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
// A spent projectile is no longer deleted by us. Its timer is set to run out and K2's own projectile update retires it.
inline void shot_kill(uint32_t vid) {
    if (!vid) return;
    __try {
        if (const auto q = vx::projectile(vid)) vx::at<uint32_t>(q, 0x120) = 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
inline bool script(const char* name, uint32_t on) {
    kja_testkit_native::Vm v{};
    if (kja_testkit_native::open(v) != kja_testkit_native::Open::ok) return false;
    char b[17]{};
    strncpy_s(b, name, 16);
    return kja_cr02_bridge::run_script_raw(v.vm, b, uint32_t(strlen(b)), on);
}
struct Near {
    uint32_t id = 0;
    V feet{};
    int hp = 0;
};
// Every creature of the player's area, read the way CAM01's entity list reads it (our own walk of the area's object
// ids).
inline int creatures(Near* out, int cap) {
    int n = 0;
    __try {
        const uintptr_t srv = kja_cb_native::server();
        if (!srv) return 0;
        const uint32_t pid = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(srv);
        const uintptr_t pc = kja_cb_native::creature(srv, pid);
        if (!pc) return 0;
        const uintptr_t area = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(pc);
        if (!area) return 0;
        const uintptr_t ids = kja_cb_native::field<uintptr_t>(area, 0x194);
        const int count = kja_cb_native::field<int>(area, 0x198);
        if (count < 0 || count > 65536 || (!ids && count)) return 0;
        for (int i = 0; i < count && n < cap; ++i) {
            const uint32_t eid = kja_cb_native::field<uint32_t>(ids, i * 4);
            const uintptr_t c = kja_cb_native::creature(srv, eid);
            if (!c || kja_cb_native::field<uint32_t>(c, 0x90) != kja_cb_native::field<uint32_t>(pc, 0x90)) continue;
            const V p = kja_cb_native::field<kja_vec3>(c, 0x94);
            if (!fin(p)) continue;
            out[n].id = eid;
            out[n].feet = p;
            out[n].hp = kja_cb_native::hp(c);
            ++n;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return n;
}
inline void hurt(uint32_t victim, int amount);
inline bool ground(uint32_t id, V p, float& z) {
    return nat::walk_height(id, p, z) && std::isfinite(z);
}

// state
enum class S : uint8_t { none, entry, fly, hold, knock, stunned, recover, death_air, death_ground, dead };
inline const char* sname(S s) {
    switch (s) {
        case S::entry: return "entry";
        case S::fly: return "fly";
        case S::hold: return "hold";
        case S::knock: return "knock";
        case S::stunned: return "stunned";
        case S::recover: return "recover";
        case S::death_air: return "death_air";
        case S::death_ground: return "death_ground";
        case S::dead: return "dead";
        default: return "none";
    }
}
enum Kind : uint8_t {
    K_none,
    K_rocket,
    K_bolt,
    K_strafe,
    K_sweep,
    K_back
}; // K_back: a rocket on its way back to the speeder (SPEEDER50)
// // K_rocket = tracking rocket, K_sweep = ground volley rocket (SPEEDER46)
struct Shot {
    Kind kind = K_none;
    uint32_t vid = 0;
    V pos{}, vel{}, aim{};
    float life = 0.f;
    bool track = false;
    uint32_t target = 0;
    float arm = 0.f, held = 0.f;
}; // held: caught by the Force, it hangs in front of the player this long, then flies back. // target + arm: a tracking rocket's own target and the time before it turns in
struct Run {
    uint32_t id = 0, area = 0, player = 0;
    S s = S::none;
    float t = 0.f;
    V pos{};
    float yaw = 0.f, speed = 0.f;
    int seg = 0;
    float u = 0.f;
    int entry_i = 0;
    // volleys
    int vol_kind = 0, vol_left = 0, vol_i = 0;
    float vol_next = 0.f, vol_gap = 0.f;
    int vol_after = 0;
    bool hold_fired = false;
    int beeps = 0;
    // scenes
    V from{}, to{}, touch{}, dir{};
    float dur = 0.f, fx = 0.f, wobble = 0.f;
    int step = 0;
    float stagger = 0.f, immune = 0.f, engine = 0.f, flyby = 0.f, deflect = 0.f, search = 0.f, strain = 0.f;
    int hp = 0, max_hp = 0, last_wp = -1;
    bool thrust = false, phase2 = false, announced = false;
    int beat50 = 0;
    float z50 = 0.f;
    bool test_hp_done = false, gone50 = false, chg50 = false; // Death beats;
    uint32_t last_ms = 0;
    // Who it aims at, nose dip, the way in as one path, the entrance scene
    uint32_t target = 0;
    int pick = 0, stops = 0, shot = -1;
    float pitch = 0.f, pitch_want = 0.f, roll = 0.f, roll_want = 0.f, ent_d = 0.f, cine_t = 0.f, fov = 0.f;
    float
        tur = 0.f,
        tur_rate = 0.f, tur_err = 0.f, yaw_rate = 0.f, nose_err = 0.f,
        gate_t =
            0.f; // Launcher yaw (hull-relative) + rate + how far off it is; nose turn rate + how far off; how long a volley has waited
    bool scene = false, crash_cine = false;
    V cam_eye{}, cam_at{}, cam1{}, cam2{};
    V sw_a{}, sw_b{}, tur_aim{};
    bool tur_free = false; // The ground volley's line; where the launcher looks while it walks that line
    bool glance = false, can_catch = false;
    float spark = 0.f, rest = 0.f, push_t = 0.f, catch_cool = 0.f, feat_t = 0.f, cast_hit = 0.f;
    uint64_t cast_seen = 0;
    int beat = 0;
    V cam3{};
    float prime = 0.f, prime_fx = 0.f, hold_wait = 0.f;
    bool primed = false, prime_snd = false;
    Shot shots[32]{};
};
inline Run sp;
constexpr float PRIME50E_S = 2.6f; // Priming time at the end of the way in
constexpr float CHARGE50_S = 8.f;  // Length of kja_srs50_chg.wav; it ends with the priming
inline void crash_scene_begin();
// The party takes a hit from the pilot; anyone else (his own gang, bystanders) takes it without an attacker, so nobody
// turns on him.
inline void hurt(uint32_t victim, int amount) {
    if (!victim || amount <= 0) return;
    amount = std::min(amount, 255);
    const bool party = victim == sp.player || kja_companion_native::member(victim);
    if (kja_cr02_bridge::set_local_raw(victim, 27, amount)) script(party ? "kja_srs40_hit" : "kja_srs41_blast", victim);
}
inline hn::IO io;
inline hc::Registry<hn::IO> registry(io);
inline bool faulted = false, ward_on = false;
inline int (*ward_prev)(kja_throw_trace::Apply, uintptr_t, uintptr_t, uintptr_t, int) = nullptr;

inline void set_state(S s, const char* why) {
    if (cfg.trace)
        log("SPEEDER40 state %s -> %s id=%08x pos=%.2f,%.2f,%.2f hp=%d/%d why=%s", sname(sp.s), sname(s), sp.id,
            double(sp.pos.x), double(sp.pos.y), double(sp.pos.z), sp.hp, sp.max_hp, why);
    sp.s = s;
    sp.t = 0.f;
    sp.step = 0;
    sp.fx = 0.f;
}
inline bool airborne() {
    return sp.s == S::entry || sp.s == S::fly || sp.s == S::hold || sp.s == S::recover;
}
inline int nroute() {
    return int(cfg.route.size());
}
inline const Wp& W(int i) {
    const int n = nroute();
    return cfg.route[size_t(((i % n) + n) % n)];
}
inline V curve(int seg, float u) {
    return catmull(W(seg - 1).p, W(seg).p, W(seg + 1).p, W(seg + 2).p, u);
}
inline float seglen(int seg) {
    float L = 0;
    V a = curve(seg, 0);
    for (int k = 1; k <= 12; ++k) {
        const V b = curve(seg, k / 12.f);
        L += len(sub(b, a));
        a = b;
    }
    return std::max(L, .1f);
}

// hull + placement
// K2 decides what is in view with its own camera, and during our scenes the picture is drawn through ours, so the
// speeder was drawn only while it crossed K2's view. Gob byte +0x12 = drawn even outside the view. The hull, the
// launcher and the pilot's head are Gobs of their own and each needs it; set every frame because a model change makes
// new Gobs.
inline void draw_always(uintptr_t body) {
    if (cfg.test_no_draw) return;
    if (!body) return;
    uintptr_t g[24]{};
    const int n = collect_attachments(body, g, 0, 24, 0);
    __try {
        *reinterpret_cast<volatile uint8_t*>(body + 0x12) = 1;
        for (int i = 0; i < n; ++i) *reinterpret_cast<volatile uint8_t*>(g[i] + 0x12) = 1;
        for (int k = 0; k < 2; ++k)
            if (const uintptr_t c = registry.rec[k].child) *reinterpret_cast<volatile uint8_t*>(c + 0x12) = 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
// Our own test runs only (KJA_SPEEDER_HEAPCHECK=1): the first speeder tick after which the game's heap no longer checks
// out.
inline unsigned heap_bad = 0;
inline void heap_check(const char* where) {
    if (!cfg.heap_check || heap_bad) return;
    __try {
        const HANDLE h = *reinterpret_cast<HANDLE*>(0xa806c8);
        if (h && !HeapValidate(h, 0, nullptr)) {
            ++heap_bad;
            log("SPEEDER50 HEAP DAMAGED first seen at %s state=%s t=%.2f shots=%d tick=%u", where, sname(sp.s),
                double(sp.t), int(sp.shots[0].kind != K_none), hw_tick);
            for (unsigned i = 0; i < 16u && i < hw_n; ++i) {
                const Hw50h& r = hw_ring[(hw_n - 1u - i) % 16u];
                log("SPEEDER50H ring -%u tick=%u what=%s id=%u", i, r.tick, r.what, r.id);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++heap_bad;
        log("SPEEDER50 heap check faulted at %s", where);
    }
}
// A replaced hull is detached and taken out of the scene now, freed 2.5 s later.
struct Parked50 {
    uintptr_t gob = 0;
    uint64_t due = 0;
};
inline Parked50 parked50[48]{}; /* Kept, never freed during the fight */
inline unsigned parked50_n = 0, freed50 = 0, lost50 = 0;
inline void deferdel50_park(unsigned hand, uintptr_t body) {
    const uintptr_t g = registry.rec[hand].child;
    if (!g) return;
    if (!registry.mine(body, g)) {
        registry.forget(hand);
        return;
    } // not attached under this body: forget, no native call (as release)
    bool ok = false;
    __try {
        if (hn::gob_vtable(g)) {
            reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uintptr_t, const char*, int)>(0x461670)(
                g, 0, nullptr, 0);                                                    // detach (dispose step 1)
            reinterpret_cast<int(__thiscall*)(uintptr_t, uintptr_t)>(0x46d440)(g, 0); // out of the scene (step 2)
            ok = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    registry.forget(hand); // the record goes without the registry's immediate delete (step 3 is deferred)
    if (!ok) {
        ++lost50;
        return;
    }
    for (auto& p : parked50)
        if (!p.gob) {
            p.gob = g;
            p.due = GetTickCount64() + 2500;
            ++parked50_n;
            if (cfg.trace)
                log("DEFERDEL50 hull parked gob=%p hand=%u due_ms=2500 parked=%u", reinterpret_cast<void*>(g), hand,
                    parked50_n);
            return;
        }
    ++lost50; // queue full: leaked rather than freed under the renderer
}
inline bool deferdel50_full() {
    for (const auto& p : parked50)
        if (!p.gob) return false;
    return true;
}
inline void deferdel50_run(bool all) {
    // Never free a replaced hull. draw_always reaches Gobs under the pilot's body every frame, and a freed hull was
    // still reachable there. Kept hulls are detached and out of the scene; a few dozen per fight.
    (void)all;
    if (parked50_n < 0xffffffffu) return;
    const uint64_t now = GetTickCount64();
    for (auto& p : parked50) {
        if (!p.gob || (!all && now < p.due)) continue;
        const uintptr_t g = p.gob;
        p = Parked50{};
        __try {
            if (hn::gob_vtable(g)) {
                reinterpret_cast<void*(__thiscall*)(uintptr_t, unsigned)>(0x459d00)(g, 1);
                ++freed50;
            } else
                ++lost50;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ++lost50;
        }
        if (cfg.trace)
            log("DEFERDEL50 hull freed gob=%p freed=%u lost=%u", reinterpret_cast<void*>(g), freed50, lost50);
    }
}
inline void hull(bool thrust) {
    if (cfg.test_no_hull) return;
    if (!hn::guard()) return;
    const uintptr_t body = mdjet13s1::body_now(sp.id);
    registry.validate(body);
    if (!body) {
        static unsigned waits = 0;
        if (waits < 3) {
            ++waits;
            log("SPEEDER46 hull waits id=%08x why=no_body_yet", sp.id);
        }
        return;
    }
    hc::Socket s{};
    s.hook = cfg.hook;
    s.trs = hc::TRS{{0, 0, 0}, {1, 0, 0, 0}};
    s.ok = true;
    // Engines off = idle model; flying = thrust model (long jets); stopped at a firing point = hover model (short jets,
    // belly thrusters)
    const char* model = cfg.thrust;
    (void)thrust; // SPEEDER50F ONEHULL: one hull model for the whole fight, no attach / detach churn
    if (registry.rec[0].child && registry.rec[0].body == body && !hc::ieq(registry.rec[0].model, model)) {
        if (deferdel50_full()) {
            static bool told = false;
            if (!told) {
                told = true;
                log("SPEEDER50B 48 hulls kept; the speeder keeps model %s from now on", registry.rec[0].model);
            }
            model = registry.rec[0].model;
        } else
            deferdel50_park(0, body);
    }
    const auto r = registry.ensure(0, sp.id, body, hc::Stow::back, model, s, 1);
    if (r == hc::Result::ok && cfg.trace)
        log("SPEEDER40 hull attached id=%08x model=%s", sp.id, model);
    else if (r != hc::Result::ok && r != hc::Result::kept) {
        static unsigned n = 0;
        if (++n <= 8) log("SPEEDER40 hull refused id=%08x model=%s result=%s", sp.id, model, hc::result_name(r));
    }
    sp.thrust = thrust;
    if (const uintptr_t child =
            registry.rec[0]
                .child) { // Nose dip about the hull's right axis (+X; its nose is +Y), bank about the nose axis
        const double hp = double(sp.pitch) * .5, hr = double(sp.roll) * .5, cp = std::cos(hp), s1 = -std::sin(hp),
                     cr = std::cos(hr), s2 = std::sin(hr);
        const hc::TRS t{{0, 0, 0}, {cp * cr, s1 * cr, cp * s2, s1 * s2}};
        io.place(child, t);
    }
    if (cfg.have_turret && !cfg.test_no_turret) {
        const auto r2 = registry.ensure(1, sp.id, body, hc::Stow::back, cfg.turret, s, 1);
        if (r2 == hc::Result::ok && cfg.trace)
            log("SPEEDER41 turret attached id=%08x model=%s", sp.id, cfg.turret);
        else if (r2 != hc::Result::ok && r2 != hc::Result::kept) {
            static unsigned n2 = 0;
            if (++n2 <= 8)
                log("SPEEDER41 turret refused id=%08x model=%s result=%s", sp.id, cfg.turret, hc::result_name(r2));
        }
        if (const uintptr_t child =
                registry.rec[1].child) { // hull turn (nose dip, bank) times the launcher's own yaw about its pivot
            const double hp = double(sp.pitch) * .5, hr = double(sp.roll) * .5, ht = double(sp.tur) * .5,
                         ct = std::cos(ht), st = std::sin(ht);
            const double aw = std::cos(hp) * std::cos(hr), ax = -std::sin(hp) * std::cos(hr),
                         ay = std::cos(hp) * std::sin(hr), az = -std::sin(hp) * std::sin(hr);
            const double cp2 = std::cos(double(sp.pitch)), sn2 = std::sin(double(sp.pitch)),
                         cr2 = std::cos(double(sp.roll)), sr2 = std::sin(double(sp.roll));
            const double tx = cfg.turret_at.x, ty = cfg.turret_at.y, tz = cfg.turret_at.z, px = tx * cr2 + tz * sr2,
                         z1 = -tx * sr2 + tz * cr2, py = ty * cp2 + z1 * sn2, pz = -ty * sn2 + z1 * cp2;
            const hc::TRS t2{{px, py, pz},
                             {aw * ct - az * st, ax * ct + ay * st, ay * ct - ax * st, az * ct + aw * st}};
            io.place(child, t2);
        }
    }
    draw_always(body);
}
// Direct writes (server +0x94, client creature, body Gob) instead of SetPosition, here and again just before every
// frame is drawn (render_now, called from the pre-render pass). SetPosition dropped the pilot to the walkmesh height (0
// over the void) and re-filed it in the area every frame.
inline bool rc_valid = false;
inline unsigned rc_faults = 0;
inline void write_now(bool gob_too) {
    if (!sp.id || !fin(sp.pos)) return;
    __try {
        const uintptr_t c = nat::creature(sp.id);
        if (!c) return;
        // The server creature stays where it spawned (a valid walkway spot); only the picture and the JA hitbox fly.
        kja_speeder40_state::pos[0] = sp.pos.x;
        kja_speeder40_state::pos[1] = sp.pos.y;
        kja_speeder40_state::pos[2] = sp.pos.z;
        kja_speeder40_state::have_pos = true;
        if (const uintptr_t cc = nat::client_creature(c)) {
            nat::write_client(cc, sp.pos, sp.yaw);
            if (gob_too)
                if (const uintptr_t gob = nat::gob_of(cc)) {
                    const float a = (sp.yaw - 1.5707963f) * .5f;
                    const float q[4] = {std::cos(a), 0.f, 0.f, std::sin(a)};
                    nat::write_gob(gob, sp.pos, q);
                    if (!cfg.test_no_dep) ::update_dependents(gob);
                } // attachments (hull, launcher, head) re-derived from the moved body now
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (++rc_faults <= 4) log("SPEEDER50C write fault id=%08x", sp.id);
    }
}
inline void put() {
    if (!fin(sp.pos)) return;
    write_now(true);
    rc_valid = true;
}
inline void render_now() { // pre-render pass, game thread
    if (cfg.test_no_render) return;
    if (!cfg.enabled || faulted || !rc_valid || !sp.id || sp.s == S::none) return;
    write_now(true);
}

// weapons
inline V fwd() {
    return mk(std::cos(sp.yaw), std::sin(sp.yaw), 0);
}
inline V right() {
    return mk(std::sin(sp.yaw), -std::cos(sp.yaw), 0);
}
inline V hull_point(
    V p) { // A point of the hull (x right, y nose, z up) -> world, with the hull's nose dip and bank (same turns as hull)
    const float cp = std::cos(sp.pitch), sn = std::sin(sp.pitch), cr = std::cos(sp.roll), sr = std::sin(sp.roll);
    const float x1 = p.x * cr + p.z * sr, z1 = -p.x * sr + p.z * cr; // bank about the nose axis
    const float y2 = p.y * cp + z1 * sn, z2 = -p.y * sn + z1 * cp;   // nose down about the right axis
    return add(add(add(sp.pos, mul(right(), x1)), mul(fwd(), y2)), mk(0, 0, z2));
}
inline V muzzle(Kind k, int i) {
    {
        const std::vector<V>& a = (k == K_rocket || k == K_sweep) ? cfg.at_rocket
                                  : k == K_bolt                   ? cfg.at_turbo
                                                                  : cfg.at_blaster;
        if (!a.empty()) {
            V p = a[size_t(i) % a.size()];
            if ((k == K_rocket || k == K_sweep) && cfg.have_turret) {
                const V q = sub(p, cfg.turret_at);
                const float c = std::cos(sp.tur), sn = std::sin(sp.tur);
                p = add(cfg.turret_at, mk(q.x * c - q.y * sn, q.x * sn + q.y * c, q.z));
            } // the tubes turn with the launcher
            return hull_point(p);
        }
    }
    const float side = (i & 1) ? 1.f : -1.f;
    if (k == K_rocket || k == K_sweep)
        return add(add(add(sp.pos, mul(right(), .35f * side)), mul(fwd(), -1.0f)), mk(0, 0, 1.9f));
    if (k == K_bolt) return add(add(add(sp.pos, mul(right(), .55f * side)), mul(fwd(), 2.9f)), mk(0, 0, .6f));
    return add(add(add(sp.pos, mul(right(), 1.5f * side)), mul(fwd(), .6f)), mk(0, 0, .8f));
}
inline bool chest_of(uint32_t id, V& chest, V& feet) {
    nat::Facts pf{};
    if (!id || !nat::facts(id, pf, false) || !pf.valid || !fin(pf.feet)) return false;
    feet = pf.feet;
    chest = add(pf.feet, mk(0, 0, 1.1f));
    return true;
}
// Everything it fires goes at sp.target.
inline bool player_chest(V& chest, V& feet) {
    if (sp.target && sp.target != sp.player) {
        nat::Facts tf{};
        if (nat::facts(sp.target, tf, false) && tf.valid && tf.hp > 0 && fin(tf.feet)) {
            feet = tf.feet;
            chest = add(tf.feet, mk(0, 0, 1.1f));
            return true;
        }
        sp.target = sp.player;
    }
    return chest_of(sp.player, chest, feet);
}
inline uint32_t victim() {
    return sp.target ? sp.target : sp.player;
}
inline void pick_target() { // player, player, then each living companion within 45 m, in turn
    uint32_t c[6]{};
    int n = 0;
    c[n++] = sp.player;
    c[n++] = sp.player;
    for (int i = 0; i < 3 && n < 6; ++i) {
        const uint32_t m = kja_companion_native::member_raw(i);
        if (!m || m == KJA_ITEM_NONE || m == sp.player) continue;
        nat::Facts f{};
        if (!nat::facts(m, f, false) || !f.valid || f.hp <= 0 || !fin(f.feet) || len(sub(f.feet, sp.pos)) > 45.f)
            continue;
        c[n++] = m;
    }
    sp.target = c[size_t(sp.pick++ % n)];
    if (cfg.trace)
        log("SPEEDER40 target id=%08x is_player=%d companions=%d", sp.target, int(sp.target == sp.player), n - 2);
}
inline uint32_t seek_target(int i) { // the player, then each living companion within 60 m, in turn
    uint32_t c[4]{};
    int n = 0;
    c[n++] = sp.player;
    for (int k = 0; k < 3 && n < 4; ++k) {
        const uint32_t m = kja_companion_native::member_raw(k);
        if (!m || m == KJA_ITEM_NONE || m == sp.player) continue;
        nat::Facts f{};
        if (!nat::facts(m, f, false) || !f.valid || f.hp <= 0 || !fin(f.feet) || len(sub(f.feet, sp.pos)) > 60.f)
            continue;
        c[n++] = m;
    }
    return c[size_t(i) % size_t(n)];
}
inline bool alive_chest(uint32_t id, V& chest) {
    nat::Facts f{};
    if (!id || !nat::facts(id, f, false) || !f.valid || f.hp <= 0 || !fin(f.feet)) return false;
    chest = add(f.feet, mk(0, 0, 1.1f));
    return true;
}
inline void fire(Kind k, int i) {
    if (cfg.test_no_shots) return;
    V chest{}, feet{};
    if (!player_chest(chest, feet)) return;
    Shot* s = nullptr;
    for (auto& x : sp.shots)
        if (x.kind == K_none) {
            s = &x;
            break;
        }
    if (!s) return;
    const V m = muzzle(k, i);
    V aim = chest;
    float speed = 40.f;
    const char* model = "bo_tb_bolt";
    const char* sound = "bo_tb_shot";
    V dir{};
    bool have_dir = false, track = false;
    uint32_t target = 0;
    float arm = 0.f, life = 2.5f;
    if (k ==
        K_rocket) { // tracking rocket: thrown up and out of the launcher, then it turns onto its own target and chases it
        target = seek_target(i);
        V tc{};
        if (alive_chest(target, tc))
            aim = tc;
        else
            target = sp.player;
        V to = sub(aim, m);
        to.z = 0;
        to = flat(to) > .2f ? unit(to) : fwd();
        const V side = mk(-to.y, to.x, 0);
        dir = unit(add(add(mul(to, .55f), mk(0, 0, .80f)), mul(side, (i & 1) ? .38f : -.38f)));
        have_dir = true;
        speed = 13.f;
        model = "W_rokplasma";
        sound = "cb_sh_rocket1";
        arm = .42f;
        life = 7.f;
        track = true;
    } else if (k == K_sweep) { // ground volley: straight at its place on the line
        const int n = std::max(1, cfg.sweep_count);
        aim = lerp(sp.sw_a, sp.sw_b, n > 1 ? float(i % n) / float(n - 1) : .5f);
        float gz = 0.f;
        if (ground(sp.id, aim, gz) && std::fabs(gz - feet.z) < 3.f)
            aim.z = gz + .05f;
        else
            aim.z = feet.z + .05f;
        speed = 27.f;
        model = "W_rokconc";
        sound = "cb_sh_rocket1";
        life = 4.5f;
    } else if (k == K_bolt) {
        const float sx = float((i * 37) % 7 - 3) * .18f, sz = float((i * 53) % 5 - 2) * .15f;
        aim = add(chest, mk(sx, -sx, sz));
    } else {
        speed = 36.f;
        model = "bo_mgbolt";
        sound = "bo_mgshot";
        const float sx = float((i * 29) % 9 - 4) * .3f;
        aim = add(feet, mk(sx, -sx * .5f, .9f));
    }
    s->kind = k;
    s->pos = m;
    s->vel = mul(have_dir ? dir : unit(sub(aim, m)), speed);
    s->aim = aim;
    s->life = life;
    s->track = track;
    s->target = target;
    s->arm = arm;
    s->vid = shot_make(model, s->pos, s->vel);
    snd(sound, m);
    if (k == K_rocket || k == K_sweep) vfx(1039, m);
}
inline void impact(Shot& s, V at, bool direct) {
    shot_kill(s.vid);
    V chest{}, feet{};
    const bool have = player_chest(chest, feet);
    if (s.kind == K_rocket || s.kind == K_sweep) {
        const bool sweep = s.kind == K_sweep;
        vfx((int(at.x * 3.f + at.y * 5.f) & 1) ? 3010u : 3003u, at);
        static const char* const ex[] = {"mgs_sith_expl1", "mgs_sith_expl2", "mgs_sith_expl3"};
        snd(ex[size_t(std::abs(int(at.x * 7.f + at.y * 3.f))) % 3], at);
        if (have && len(sub(chest, at)) < 7.f) vfx(6002, chest);
        // The one it hit takes the direct damage; everybody else inside splash_m of the blast is hurt too, whoever they
        // are (full at the centre, half at the edge).
        const uint32_t hit = direct ? (s.target ? s.target : (have ? victim() : 0u)) : 0u;
        if (hit) hurt(hit, cfg.rocket_direct);
        const int splash = sweep ? cfg.sweep_splash : cfg.rocket_splash;
        Near cr[160];
        const int n = creatures(cr, 160);
        int in_radius = 0;
        for (int i = 0; i < n; ++i) {
            const Near& c = cr[i];
            if (c.id == sp.id || c.id == hit || c.hp <= 0) continue;
            const float d =
                std::min(len(sub(add(c.feet, mk(0, 0, 1.1f)), at)), len(sub(add(c.feet, mk(0, 0, .3f)), at)));
            if (d < cfg.splash_m) {
                hurt(c.id, std::max(3, int(float(splash) * (1.f - .5f * d / cfg.splash_m) + .5f)));
                ++in_radius;
            }
        }
        if (cfg.trace)
            log("SPEEDER40 rocket blast kind=%s at=%.2f,%.2f,%.2f direct=%08x in_radius=%d radius_m=%.1f creatures=%d",
                sweep ? "ground" : "tracking", double(at.x), double(at.y), double(at.z), hit, in_radius,
                double(cfg.splash_m), n);
        heap_check("blast");
    } else {
        vfx(4032, at);
        if (s.kind == K_bolt) vfx(6001, at);
        snd(s.kind == K_bolt ? "cb_ht_hvyblstne" : "cb_ht_hvyblmetal", at);
        if (direct && have) hurt(victim(), s.kind == K_bolt ? cfg.bolt : cfg.strafe);
    }
    s = Shot{};
}
inline void send_back(Shot& s, const char* how) {
    const V tgt = add(sp.pos, mk(0, 0, .9f));
    s.kind = K_back;
    s.track = false;
    s.target = sp.id;
    s.held = 0.f;
    s.arm = 0.f;
    s.life = 7.f;
    s.vel = mul(unit(sub(tgt, s.pos)), 24.f);
    vfx(4023, s.pos);
    if (cfg.trace)
        log("SPEEDER50 rocket sent back how=%s from=%.2f,%.2f,%.2f dist_m=%.1f", how, double(s.pos.x), double(s.pos.y),
            double(s.pos.z), double(len(sub(tgt, s.pos))));
}
inline void back_hit(Shot& s) {
    const V at = s.pos;
    shot_kill(s.vid);
    s = Shot{};
    vfx(3003, at);
    vfx(6001, at);
    snd("mgs_sith_expl2", at);
    snd("as_ship_hit_2", at);
    const bool flying = airborne();
    kja_speeder40_state::allow(sp.id, GetTickCount()); // its own rocket counts like a wrist rocket: full damage
    hurt(sp.id, cfg.return_damage);
    if (flying && sp.immune <= 0.f && !sp.scene)
        sp.stagger = std::max(sp.stagger, cfg.knock_points); // and it comes down
    if (cfg.trace)
        log("SPEEDER50 own rocket hit it damage=%d flying=%d stagger=%.2f hp=%d", cfg.return_damage, int(flying),
            double(sp.stagger), sp.hp);
}
inline void shots_tick(float dt) {
    V chest{}, feet{};
    const bool have = player_chest(chest, feet);
    V pc{}, pf{};
    const bool hp = chest_of(sp.player, pc, pf); // the player himself, for catch and push
    for (auto& s : sp.shots) {
        if (s.kind == K_none) continue;
        s.life -= dt;
        if (s.kind == K_back) { // on its way back: it homes on the speeder and speeds up
            const V tgt = add(sp.pos, mk(0, 0, .9f));
            s.vel = mul(unit(sub(tgt, s.pos)), std::min(36.f, len(s.vel) + 26.f * dt));
            s.pos = add(s.pos, mul(s.vel, dt));
            if (len(sub(tgt, s.pos)) < 2.4f || s.life <= 0.f) {
                back_hit(s);
                continue;
            }
            shot_move(s.vid, s.pos, s.vel);
            continue;
        }
        const bool rk = s.kind == K_rocket, sw = s.kind == K_sweep;
        if (s.held > 0.f) { // caught: it hangs in front of the player and turns round
            s.held -= dt;
            if (hp) {
                const V to = unit(sub(add(sp.pos, mk(0, 0, .9f)), pc));
                const V spot = add(pc, add(mul(to, 1.25f), mk(0, 0, .35f)));
                s.pos = lerp(s.pos, spot, std::min(1.f, 9.f * dt));
                s.vel = mul(to, 6.f);
            }
            if (s.held <= 0.f || !hp) {
                send_back(s, "catch");
                continue;
            }
            shot_move(s.vid, s.pos, s.vel);
            continue;
        }
        V tc = chest;
        bool th = have;
        if (rk) {
            th = alive_chest(s.target, tc);
            if (!th) {
                s.target = sp.player;
                th = alive_chest(sp.player, tc);
            }
        } // its own target; if that one is down, the player
        float speed = len(s.vel);
        if (rk && s.track && th) {
            s.arm -= dt;
            if (s.arm <= 0.f) { // turned loose: it speeds up and turns harder the longer it has been chasing
                speed = std::min(22.f, speed + 16.f * dt);
                const V cur = unit(s.vel), want = unit(sub(tc, s.pos));
                const float ang = std::acos(std::clamp(dot(cur, want), -1.f, 1.f));
                const float rate = std::min(10.f, cfg.seek_turn + 1.8f * (-s.arm));
                const V mix = lerp(cur, want, ang > 1e-3f ? std::min(1.f, rate * dt / ang) : 1.f);
                s.vel = mul(len(mix) > 1e-4f ? unit(mix) : cur, speed);
            }
        }
        s.pos = add(s.pos, mul(s.vel, dt));
        if ((rk || sw) && hp && !(rk && s.arm > 0.f)) {
            const float d = len(sub(s.pos, pc));
            if (sp.push_t > 0.f && d < cfg.push_m) {
                send_back(s, "push");
                continue;
            }
            if (rk && sp.can_catch && sp.catch_cool <= 0.f && d < cfg.catch_m) {
                s.held = .55f;
                sp.catch_cool = cfg.catch_cool_s;
                vfx(4023, s.pos);
                if (cfg.trace) log("SPEEDER50 rocket caught dist_m=%.2f", double(d));
                continue;
            }
        }
        float gz = 0.f;
        const bool g = ground(sp.id, s.pos, gz);
        if (!sw && th && len(sub(s.pos, tc)) < (rk ? 1.1f : .85f)) {
            impact(s, s.pos, true);
            continue;
        }
        if (g && s.pos.z <= gz + .05f && !(rk && s.arm > 0.f)) {
            impact(s, mk(s.pos.x, s.pos.y, gz + .05f), false);
            continue;
        }
        if (sw && dot(sub(s.aim, s.pos), s.vel) < 0.f) {
            impact(s, s.aim, false);
            continue;
        }
        if (s.life <= 0.f) {
            if (rk || sw)
                impact(s, s.pos, false);
            else {
                shot_kill(s.vid);
                s = Shot{};
            }
            continue;
        }
        shot_move(s.vid, s.pos, s.vel);
    }
}
inline void clear_shots() {
    for (auto& s : sp.shots) {
        if (s.kind != K_none) shot_kill(s.vid);
        s = Shot{};
    }
}
// The ground volley's line: straight through where the target stands, sweep_len_m long. Across the line of fire first,
// then the two diagonals, then along it; the direction with the most floor under it wins. The side it starts from
// changes every stop.
inline void sweep_line() {
    V chest{}, feet{};
    if (!player_chest(chest, feet)) {
        sp.sw_a = sp.sw_b = sp.pos;
        return;
    }
    V d = sub(feet, sp.pos);
    d.z = 0;
    const V to = flat(d) > .5f ? unit(d) : fwd();
    const V across = mk(-to.y, to.x, 0);
    const float half = cfg.sweep_len_m * .5f, sign = (sp.stops & 1) ? 1.f : -1.f;
    int best = -1;
    for (int k = 0; k < 4; ++k) {
        const float a = float(k) * PI * .25f;
        const V dir = add(mul(across, std::cos(a)), mul(to, std::sin(a)));
        const V A = add(feet, mul(dir, -half * sign)), B = add(feet, mul(dir, half * sign));
        int on = 0;
        for (int j = 0; j < 8; ++j) {
            float gz = 0.f;
            if (ground(sp.id, lerp(A, B, float(j) / 7.f), gz) && std::fabs(gz - feet.z) < 3.f) ++on;
        }
        if (on > best) {
            best = on;
            sp.sw_a = A;
            sp.sw_b = B;
        }
    }
    if (cfg.trace)
        log("SPEEDER46 ground volley line from=%.2f,%.2f to=%.2f,%.2f floor_points=%d/8 rockets=%d", double(sp.sw_a.x),
            double(sp.sw_a.y), double(sp.sw_b.x), double(sp.sw_b.y), best, cfg.sweep_count);
}
inline void volley(int kind) {
    // 1 tracking rockets (seek_count), 2 turbolaser (5), 3 repeater wave (7 in passing, 10 at a stop), 4 tracking
    // rockets then turbolaser, 6 ground rocket volley along a line (sweep_count, SPEEDER46), 5 everything, the order
    // changing from stop to stop. vol_after holds what still follows, one decimal digit each.
    int first = kind, after = 0;
    if (kind == 4) {
        first = 1;
        after = 2;
    }
    // Turbolasers at every stop, tracking rockets at two stops out of four, the ground volley at one. (Was all four
    // weapons at every stop.)
    else if (kind == 5 || kind > 6) {
        static const int order[4][3] = {{2, 3, 2}, {2, 1, 0}, {2, 6, 2}, {3, 2, 1}};
        const int* o = order[(sp.stops + 3) % 4];
        first = o[0];
        after = o[2] ? o[1] * 10 + o[2] : o[1];
    }
    sp.vol_kind = first;
    sp.vol_after = after;
    sp.vol_i = 0;
    sp.vol_next = 0.f;
    sp.gate_t = 0.f;
    sp.tur_free = false;
    sp.vol_left = first == 1   ? std::max(1, cfg.seek_count)
                  : first == 2 ? std::max(1, cfg.turbo_count)
                  : first == 6 ? std::max(1, cfg.sweep_count)
                               : (sp.s == S::hold ? 10 : 7);
    sp.vol_gap = first == 1 ? .32f : first == 2 ? .28f : first == 6 ? .14f : .11f;
    if (first == 6) sweep_line();
    if (cfg.trace) log("SPEEDER40 volley kind=%d first=%d then=%d phase2=%d", kind, first, after, int(sp.phase2));
}
inline void volley_tick(float dt) {
    if (!sp.vol_left) return;
    if (sp.vol_kind == 6) {
        const int n = std::max(1, cfg.sweep_count);
        sp.tur_aim = lerp(sp.sw_a, sp.sw_b, n > 1 ? float(sp.vol_i) / float(n - 1) : .5f);
        sp.tur_free = true;
    } // the launcher walks along the line
    sp.vol_next -= dt;
    if (sp.vol_next > 0.f) return;
    // At a stop the first shot of a volley waits (up to 2.5 s) until its weapon has come round: the nose for
    // turbolasers, the launcher for rockets
    if (sp.s == S::hold && sp.vol_i == 0 && sp.gate_t < 2.5f &&
        ((sp.vol_kind == 2 && sp.nose_err > .10f) ||
         ((sp.vol_kind == 1 || sp.vol_kind == 6) && cfg.have_turret && sp.tur_err > .12f))) {
        sp.gate_t += dt;
        return;
    }
    fire(sp.vol_kind == 1 ? K_rocket : sp.vol_kind == 2 ? K_bolt : sp.vol_kind == 6 ? K_sweep : K_strafe, sp.vol_i++);
    sp.vol_next = sp.vol_gap;
    if (--sp.vol_left == 0) {
        sp.tur_free = false;
        if (sp.vol_after) {
            int div = 1;
            while (sp.vol_after / div >= 10) div *= 10;
            const int next = sp.vol_after / div, rest = sp.vol_after % div;
            volley(next);
            sp.vol_after = rest;
            sp.vol_next = .6f;
        }
    }
}

// damage gate
inline int pass(kja_throw_trace::Apply original, uintptr_t self, uintptr_t object, uintptr_t effect, int loading) {
    return ward_prev ? ward_prev(original, self, object, effect, loading) : original(self, object, effect, loading);
}
inline bool read_effect(uintptr_t object, uintptr_t effect, uint32_t& target, uint32_t& creator, uint32_t& spell,
                        int*& ints, uint32_t& n) {
    __try {
        if (!object || !effect || *reinterpret_cast<const uint16_t*>(effect + 8) != 0x26) return false;
        target = *reinterpret_cast<const uint32_t*>(object + 4);
        creator = *reinterpret_cast<const uint32_t*>(effect + 0x18);
        spell = *reinterpret_cast<const uint32_t*>(effect + 0x1c);
        n = *reinterpret_cast<const uint32_t*>(effect + 0x30);
        ints = *reinterpret_cast<int* const*>(effect + 0x34);
        if (n > 4096) ints = nullptr;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Nothing in here calls into the game any more except the damage handler itself, and nothing is written to the effect
// after that handler has returned (its caller owns the effect from then on). The spark and clang of a glancing hit are
// asked for here and played from the next tick. "Wrist rockets and heavy repeating blasters and power shots should be
// its weaknesses, as well as force pull, saber throw, force lightning and force hurl". The 233tel walker shares this
// gate (walker_hit, defined after namespace walker57j).
inline uint32_t ward_scan_ms = 0;
inline unsigned walker_logs = 0;
inline int walker_hit(kja_throw_trace::Apply original, uintptr_t self, uintptr_t object, uintptr_t effect, int loading,
                      uint32_t target, uint32_t creator, uint32_t spell, int* ints, uint32_t n);
inline int ward(kja_throw_trace::Apply original, uintptr_t self, uintptr_t object, uintptr_t effect, int loading) {
    uint32_t target = 0, creator = 0, spell = 0xffffffffu, n = 0;
    int* ints = nullptr;
    if ((!kja_speeder40_state::id && !walker_balance::walker.id) ||
        !read_effect(object, effect, target, creator, spell, ints, n))
        return pass(original, self, object, effect, loading);
    if (target == walker_balance::walker.id && target)
        return walker_hit(original, self, object, effect, loading, target, creator, spell, ints, n);
    if (target != kja_speeder40_state::id) return pass(original, self, object, effect, loading);
    int mask = 0, total = -1;
    __try {
        if (ints && n > 17) mask = ints[17];
        if (ints && n > 14) total = ints[14];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ints = nullptr;
    }
    const bool permit =
        kja_speeder40_state::allow_target == target && int32_t(GetTickCount() - kja_speeder40_state::allow_until) <= 0;
    const bool force = spell != 0xffffffffu;
    const bool typed = (unsigned(mask) & cfg.allow_mask) != 0;
    const bool flying = airborne();
    const bool weak = permit || force || typed;
    int gun = 0; // the player's own gun: 1 = heavy or repeating blaster, 2 = a Power Blast shot (both are weaknesses)
    if (!weak && creator == sp.player) {
        const auto& m = kja_blaster_native::modes;
        if (m.selected == kja_blaster::Power)
            gun = 2;
        else if (m.id.right_class == KJA_W_REPEATER || m.id.right_class == KJA_W_HEAVY)
            gun = 1;
    }
    float scale = 1.f, points = 0.f;
    if (flying) {
        if (weak)
            points = (permit || force) ? cfg.force_points : cfg.other_points;
        else if (gun == 2)
            points = cfg.power_points;
        else if (gun == 1) {
            points = cfg.repeater_points;
            scale = std::max(cfg.blaster_damage, .7f);
        } else {
            points = cfg.blaster_points;
            scale = cfg.blaster_damage;
        } // ordinary fire: part of it gets through the armour
    }
    if (flying && total > 0 && sp.immune <= 0.f) sp.stagger += points;
    if (!flying && sp.s != S::none && sp.s != S::entry && sp.s != S::dead)
        scale *= cfg.ground_damage;                    // Down on the ground it is open
    if (cfg.test_dmg_x > 1.f) scale *= cfg.test_dmg_x; // Self-test only
    if (scale > 1.f && ints && n > 14) {
        __try {
            for (int i = 0; i < 15; ++i)
                if (ints[i] > 0) ints[i] = std::min(30000, int(float(ints[i]) * scale + .5f));
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
    if (scale < 1.f && ints && n > 14) {
        __try {
            for (int i = 0; i < 15; ++i)
                if (ints[i] > 0) ints[i] = std::max(1, int(float(ints[i]) * scale));
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
        sp.glance = true;
    }
    if (cfg.trace)
        log("SPEEDER40 hit target=%08x creator=%08x spell=%d mask=0x%x total=%d state=%s permit=%d weak=%d gun=%d scale=%.2f points=%.2f stagger=%.2f/%.1f",
            target, creator, int(spell), unsigned(mask), total, sname(sp.s), int(permit), int(weak), gun, double(scale),
            double(points), double(sp.stagger), double(cfg.knock_points));
    return pass(original, self, object, effect, loading);
}
inline void install_ward() {
    if (ward_on) return;
    if (!kja_throw_trace::enabled) {
        static bool told = false;
        if (!told) {
            told = true;
            log("SPEEDER40 damage gate unavailable: THROWNATIVE02 not installed");
        }
        return;
    }
    ward_prev = kja_throw_trace::ward_damage_dispatch;
    kja_throw_trace::ward_damage_dispatch = &ward;
    ward_on = true;
    log("SPEEDER40 damage gate installed chained=%d", int(ward_prev != nullptr));
}

// scenes
inline int nearest_route(V p) {
    int best = 0;
    float bd = 1e30f;
    for (int i = 0; i < nroute(); ++i) {
        const float d = len(sub(W(i).p, p));
        if (W(i).hold <= 0.f && d < bd) {
            bd = d;
            best = i;
        }
    }
    return best;
}
inline void start_knock() {
    // Every stop owns the stun site nearest to it; a knockdown goes to the site of the stop the speeder is nearest to.
    int stop = -1;
    float sd = 1e30f;
    for (int i = 0; i < nroute(); ++i)
        if (W(i).hold > 0.f) {
            const float d = len(sub(W(i).p, sp.pos));
            if (d < sd) {
                sd = d;
                stop = i;
            }
        }
    const V ref = stop >= 0 ? W(stop).p : sp.pos;
    int pick = -1;
    float bd = 1e30f;
    for (int i = 0; i < int(cfg.crash.size()); ++i) {
        const float d = flat(sub(cfg.crash[size_t(i)].p, ref));
        if (d < bd) {
            bd = d;
            pick = i;
        }
    }
    if (pick < 0) return;
    if (cfg.trace) log("SPEEDER40 knock nearest_stop=wp%d stun_site=%d", stop + 1, pick + 1);
    sp.from = sp.pos;
    sp.to = cfg.crash[size_t(pick)].p;
    sp.dur = std::clamp(flat(sub(sp.to, sp.from)) / 13.f, .9f, 2.4f);
    sp.vol_left = 0;
    sp.vol_after = 0;
    sp.wobble = 0.f;
    const V at = add(sp.pos, mk(0, 0, 1.f));
    vfx(6001, at);
    vfx(4003, at);
    snd("as_ship_hit_1", at);
    snd("cs_warnsiren", sp.pos);
    snd("mgs_turbdwn02", sp.pos);
    set_state(S::knock, "stagger");
    if (cfg.trace)
        log("SPEEDER40 knock crash=%d to=%.2f,%.2f,%.2f dur=%.2f", pick + 1, double(sp.to.x), double(sp.to.y),
            double(sp.to.z), double(sp.dur));
}
inline void start_recover() {
    const int k = nearest_route(sp.pos);
    sp.from = sp.pos;
    sp.to = W(k).p;
    sp.seg = k;
    sp.u = 0.f;
    sp.dur = 1.3f + len(sub(sp.to, add(sp.from, mk(0, 0, 3.f)))) / 11.f;
    hull(true);
    snd("mgs_basethrust03", sp.pos);
    snd("mgs_engine_02", sp.pos);
    vfx(5900, sp.pos);
    set_state(S::recover, "stun_over");
}
inline void remains() {
    script("kja_srs40_rm", sp.id);  // spawns the burning remains (fire, smoke, sparks) at the wreck
    script("kja_srs40_die", sp.id); // drops Min1HP and kills the pilot
}
inline void start_death_air() {
    sp.vol_left = 0;
    sp.vol_after = 0;
    sp.beat50 = 0;
    if (!cfg.wrecks.empty()) { // Several crash spots; the nearest one that is not on top of the player
        V chest{}, feet{};
        const bool have = chest_of(sp.player, chest, feet);
        int pick = -1;
        float bd = 1e30f;
        for (int i = 0; i < int(cfg.wrecks.size()); ++i) {
            const V w = cfg.wrecks[size_t(i)].p;
            const float d = flat(sub(w, sp.pos));
            if ((!have || flat(sub(w, feet)) > 3.5f) && d < bd) {
                bd = d;
                pick = i;
            }
        }
        if (pick < 0) pick = 0;
        cfg.wreck = cfg.wrecks[size_t(pick)];
        cfg.have_wreck = true;
        if (cfg.trace)
            log("SPEEDER40 crash spot=%d of %u at=%.2f,%.2f,%.2f", pick + 1, unsigned(cfg.wrecks.size()),
                double(cfg.wreck.p.x), double(cfg.wreck.p.y), double(cfg.wreck.p.z));
    }
    V target = cfg.have_wreck ? cfg.wreck.p : sp.pos;
    if (!cfg.have_wreck) {
        float gz = 0.f;
        if (ground(sp.id, sp.pos, gz)) target.z = gz;
    }
    V d = sub(target, sp.pos);
    d.z = 0;
    if (flat(d) < 1.f) d = mk(std::cos(cfg.wreck.yaw), std::sin(cfg.wreck.yaw), 0);
    sp.dir = unit(d);
    sp.touch = sub(target, mul(sp.dir, cfg.skid_m));
    sp.touch.z = target.z;
    sp.to = target;
    sp.from = sp.pos;
    sp.dur = std::clamp(len(sub(sp.touch, sp.from)) / 15.f, .8f, 2.6f);
    const V at = add(sp.pos, mk(0, 0, 1.f));
    vfx(3005, at);
    vfx(4035, at);
    vfx(6002, at);
    snd("mgs_sith_expl2", at);
    snd("cs_conduitexpl", at);
    snd("mgs_sithfly3", at);
    crash_scene_begin();
    set_state(S::death_air, "hp_out_in_flight");
}
inline void start_death_ground() {
    sp.vol_left = 0;
    sp.vol_after = 0;
    sp.beat50 = 0;
    hull(false);
    sp.to = sp.pos;
    crash_scene_begin(); // Its own scene camera
    set_state(S::death_ground, "hp_out_grounded");
}

// per-state motion
inline void enter_route(int k) {
    sp.seg = k;
    sp.u = 0.f;
    if (W(k).hold > 0.f) {
        sp.pos = W(k).p;
        sp.hold_fired = false;
        sp.beeps = 0;
        sp.rest = 0.f;
        pick_target();
        ++sp.stops;
        set_state(S::hold, "stop");
    } else
        set_state(S::fly, "route");
}
inline void fly(float dt) {
    const Wp& a = W(sp.seg);
    const Wp& b = W(sp.seg + 1);
    const float L = seglen(sp.seg);
    float target = a.speed + (b.speed - a.speed) * sp.u;
    if (b.hold > 0.f) target = std::min(target, std::sqrt(2.f * 7.f * std::max(0.f, (1.f - sp.u) * L)) + 1.5f);
    if (sp.phase2) target *= 1.12f;
    sp.speed += std::clamp(target - sp.speed, -14.f * dt, 10.f * dt);
    sp.u += std::max(.5f, sp.speed) * dt / L;
    if (sp.u >= 1.f) {
        sp.u = 0.f;
        sp.seg = (sp.seg + 1) % nroute();
        const Wp& w = W(sp.seg);
        if (w.attack == 3 && sp.last_wp != sp.seg) {
            pick_target();
            V chest{}, feet{};
            if (player_chest(chest, feet) && len(sub(chest, sp.pos)) < 32.f) volley(3);
        }
        sp.last_wp = sp.seg;
        if (w.hold > 0.f) {
            enter_route(sp.seg);
            return;
        }
    }
    const V p = curve(sp.seg, sp.u);
    const V ahead = curve(sp.seg, std::min(1.f, sp.u + .04f));
    V d = sub(ahead, p);
    const float climb = d.z, yaw0 = sp.yaw;
    d.z = 0;
    if (flat(d) > 1e-3f) { // Eased, so leaving a stop it swings round instead of snapping
        const float err = wrap(yaw_of(d) - sp.yaw);
        sp.yaw_rate = std::clamp(sp.yaw_rate + (16.f * err - 8.f * sp.yaw_rate) * dt, -2.8f, 2.8f);
        sp.yaw = wrap(sp.yaw + sp.yaw_rate * dt);
    }
    // It banks into its turns and noses along its climb or dive
    if (dt > 0.f) sp.roll_want = std::clamp(-.42f * wrap(sp.yaw - yaw0) / dt, -.6f, .6f);
    if (flat(d) > 1e-3f) sp.pitch_want = std::clamp(-std::atan2(climb, flat(d)) * .8f, -.35f, .45f);
    sp.pos = p;
    V chest{}, feet{};
    if (sp.flyby <= 0.f && sp.speed > 13.f && player_chest(chest, feet) && len(sub(chest, sp.pos)) < 15.f) {
        static const char* const fb[] = {"mgs_sithfly1", "mgs_sithfly2", "mgs_sithfly3", "mgs_sithfly4"};
        snd(fb[(sp.seg + int(sp.t)) % 4], sp.pos);
        sp.flyby = 4.f;
    }
}
inline bool turbo_due(const Wp& w) {   // A turbolaser volley is running, queued, or about to start at this stop
    if (!cfg.have_turret) return true; // no separate launcher: the whole ship aims at the target
    if (sp.vol_left && sp.vol_kind == 2) return true;
    for (int a = sp.vol_after; a; a /= 10)
        if (a % 10 == 2) return true;
    return !sp.hold_fired && (w.attack == 2 || w.attack == 4 || w.attack >= 5);
}
inline void hold(float dt) {
    const Wp& w = W(sp.seg);
    // It rides its thrusters - a slow heave, a side drift it keeps correcting with a little bank, a faster shiver on
    // top
    sp.pos = add(add(w.p, mul(right(), .18f * std::sin(sp.t * 1.3f))),
                 mk(0, 0, .20f * std::sin(sp.t * 1.9f) + .05f * std::sin(sp.t * 4.3f + 1.f)));
    sp.roll_want = .07f * std::cos(sp.t * 1.3f) + .02f * std::sin(sp.t * 3.1f);
    V chest{}, feet{};
    if (player_chest(chest, feet)) {
        V d = sub(chest, sp.pos);
        const float drop = sp.pos.z + 1.f - chest.z;
        d.z = 0;
        const bool due = turbo_due(w);
        // Eased in and out (critically damped), and only while the turbolasers need it
        if (flat(d) > .5f && due) {
            const float err = wrap(yaw_of(d) - sp.yaw);
            sp.yaw_rate += (6.76f * err - 5.2f * sp.yaw_rate) * dt;
            sp.nose_err = std::fabs(err);
        } else {
            sp.yaw_rate -= sp.yaw_rate * std::min(1.f, 3.f * dt);
            sp.nose_err = 0.f;
        }
        // Stopped to fire, the nose dips toward whoever it is aiming at
        sp.pitch_want =
            due ? std::clamp(std::atan2(drop, std::max(1.f, flat(d))), 0.f, cfg.pitch_max_deg * PI / 180.f) : .09f;
    } else {
        sp.yaw_rate -= sp.yaw_rate * std::min(1.f, 3.f * dt);
        sp.nose_err = 0.f;
    }
    sp.yaw = wrap(sp.yaw + sp.yaw_rate * dt);
    sp.pitch_want += .02f * std::sin(sp.t * 2.3f);
    if (sp.prime > 0.f) { // SPEEDER50E/H: priming for battle at the end of the way in
        const float pr = std::clamp(1.f - sp.prime / PRIME50E_S, 0.f, 1.f); // 0 -> 1 over the priming
        if (!sp.prime_snd) {
            sp.prime_snd = true;
            const V m0 = cfg.at_turbo.empty() ? sp.pos : hull_point(cfg.at_turbo[0]);
            if (!sp.chg50) {
                sp.chg50 = true;
                snd_gain("kja_srs50_chg", m0, 1.f);
            }
        }
        sp.prime -= dt;
        // Nose onto the player (the camera is behind him), dipped ~17 deg, a tremble that grows as the guns charge
        {
            V c{}, f{};
            if (player_chest(c, f)) {
                V d = sub(c, sp.pos);
                d.z = 0;
                if (flat(d) > .5f) {
                    sp.yaw = turn(sp.yaw, yaw_of(d), 2.2f * dt);
                    sp.yaw_rate = 0.f;
                }
            }
        }
        sp.pitch_want = .30f * std::min(1.f, pr * 2.5f) + .012f * pr * std::sin(sp.t * 23.f);
        // Energy runs along each barrel (1.4 m behind the muzzle, hull space) toward the tip, denser and faster as it
        // charges; the tips glow late
        sp.prime_fx -= dt;
        if (sp.prime_fx <= 0.f) {
            sp.prime_fx = .12f - .07f * pr;
            for (size_t k = 0; k < cfg.at_turbo.size(); ++k) {
                V bl = cfg.at_turbo[k];
                bl.y -= 1.4f;
                const V tip = hull_point(cfg.at_turbo[k]), base = hull_point(bl), ax = sub(tip, base), dir = unit(ax);
                const float sp_m = 1.2f + 3.f * pr;
                const int n = 1 + int(pr * 2.f);
                for (int j = 0; j < n; ++j) {
                    const float u = std::fmod(sp.t * (.6f + 1.4f * pr) + float(j) / float(n) + float(k) * .37f, 1.f);
                    glow50h("bo_tb_bolt", add(base, mul(ax, u)), mul(dir, sp_m), 130);
                }
                if (pr > .6f) glow50h("bo_tb_bolt", tip, mul(dir, .05f), 90 + unsigned(60.f * pr));
            }
        }
        if (sp.prime <= 0.f) {
            snd("mgs_warnbust", sp.pos);
            if (cfg.trace) log("SPEEDER50E primed");
        }
    }
    const float t50e = sp.t - sp.hold_wait; // The stop's own clock starts once it is primed
    if (sp.beeps < 3 && t50e >= .3f + .25f * float(sp.beeps)) {
        snd("mgs_warnbust", sp.pos);
        ++sp.beeps;
    }
    if (!sp.hold_fired && t50e >= 1.25f && w.attack) {
        sp.hold_fired = true;
        volley(sp.phase2 && (w.attack == 1 || w.attack == 2) ? 4 : w.attack);
    }
    // When a stop's volleys are over it stays where it is, guns silent, for rest_s (shorter below half health)
    const float rest = w.attack ? cfg.rest_s * (sp.phase2 ? .7f : 1.f) : 0.f;
    if (sp.hold_fired && !sp.vol_left) {
        if (sp.rest == 0.f && rest > 0.f) {
            snd("mgs_turbdwn01", sp.pos);
            if (cfg.trace) log("SPEEDER50 quiet hover begins rest_s=%.1f stop=%d", double(rest), sp.stops);
        }
        sp.rest += dt;
    }
    if (t50e >= w.hold && !sp.vol_left && sp.rest >= rest) {
        snd("mgs_basethrust03", sp.pos);
        sp.speed = 4.f;
        sp.u = 0.f;
        sp.hold_wait = 0.f;
        set_state(S::fly, "depart");
    }
}
// The way in is one smooth path through START, the ENTRY points and the first route point.
struct Path {
    std::vector<V> p;
    std::vector<float> cum;
    float L = 0.f;
};
inline Path ent;
constexpr int ENT_STEPS = 16;
inline void build_entry() {
    ent = Path{};
    std::vector<V> c;
    for (const auto& w : cfg.entry) c.push_back(w.p);
    c.push_back(W(0).p);
    const int n = int(c.size());
    if (n < 2) return;
    auto at = [&](int i) { return c[size_t(std::clamp(i, 0, n - 1))]; };
    for (int i = 0; i + 1 < n; ++i)
        for (int k = 0; k < ENT_STEPS; ++k)
            ent.p.push_back(catmull(at(i - 1), at(i), at(i + 1), at(i + 2), float(k) / ENT_STEPS));
    ent.p.push_back(c.back());
    ent.cum.assign(ent.p.size(), 0.f);
    for (size_t i = 1; i < ent.p.size(); ++i) ent.cum[i] = ent.cum[i - 1] + len(sub(ent.p[i], ent.p[i - 1]));
    ent.L = ent.cum.back();
}
inline size_t ent_index(float d) {
    size_t i = 1;
    while (i + 1 < ent.cum.size() && ent.cum[i] < d) ++i;
    return i;
}
inline V ent_at(float d) {
    if (ent.p.size() < 2) return sp.pos;
    d = std::clamp(d, 0.f, ent.L);
    const size_t i = ent_index(d);
    const float a = ent.cum[i - 1], b = ent.cum[i];
    return lerp(ent.p[i - 1], ent.p[i], b > a ? (d - a) / (b - a) : 0.f);
}
// SPEEDER41 scene camera. Every eye point stays within a few metres of the player (open floor, and the rooms the
// player's own view draws); the shots differ by where the camera stands, how long the lens is, and a slow push-in. A
// cut snaps the look-at point.
inline void cine_shot(int shot, V eye, float fov, float dt) {
    const V want = add(sp.pos, mk(0, 0, .8f));
    if (shot != sp.shot) {
        sp.shot = shot;
        sp.cam_at = want;
        if (cfg.trace)
            log("SPEEDER40 scene shot=%d eye=%.2f,%.2f,%.2f fov=%.0f", shot, double(eye.x), double(eye.y),
                double(eye.z), double(fov));
    } else if (dt > 0.f)
        sp.cam_at = lerp(sp.cam_at, want, std::min(1.f, 10.f * dt));
    sp.cam_eye = eye;
    sp.fov = fov;
    float* c = kja_speeder40_state::cine;
    c[0] = sp.cam_eye.x;
    c[1] = sp.cam_eye.y;
    c[2] = sp.cam_eye.z;
    c[3] = sp.cam_at.x;
    c[4] = sp.cam_at.y;
    c[5] = sp.cam_at.z;
    c[6] = sp.fov;
    kja_speeder40_state::cine_on = fin(sp.cam_eye) && fin(sp.cam_at) && len(sub(sp.cam_at, sp.cam_eye)) > .5f;
}
inline V beside(V feet, V toward, float back, float side,
                float up) { // `back` metres behind the player as seen from `toward`, `side` metres to his right
    V away = sub(feet, toward);
    away.z = 0;
    away = flat(away) > .5f ? unit(away) : mk(-1, 0, 0);
    return add(add(add(feet, mul(away, back)), mul(mk(away.y, -away.x, 0), side)), mk(0, 0, up));
}
// SPEEDER50 entrance. Three shots now, the speeder large in each: 0 a long lens beside the player follows it round the
// far side; the lens tightens as needed to keep it a third of the picture 1 low behind the player, over his shoulder,
// as it swings in toward him 5 low beside him, looking up a long lens as it brakes nose-up, settles on its thrusters
// and dips its nose at him Every eye point is within a few metres of the player over walkable floor near his level
// (never inside a mesh).
inline float
zoom_for(V eye,
         float fill) { // vertical FOV (degrees) at which the speeder (about 7 m long) takes `fill` of the picture width
    const float d = std::max(4.f, len(sub(add(sp.pos, mk(0, 0, .8f)), eye)));
    return std::clamp(2.f * std::atan(7.f / (2.f * d * fill * 1.78f)) * 180.f / PI, 9.f, 60.f);
}
inline V eye_spot(V feet, V toward, float back, float side, float up) {
    for (int k = 0; k < 3; ++k) {
        const float f = k == 0 ? 1.f : k == 1 ? .65f : .4f;
        V e = beside(feet, toward, back * f, side * f, up);
        float gz = 0.f;
        if (ground(sp.id, e, gz) && std::fabs(gz - feet.z) < 1.2f) {
            e.z = std::max(e.z, gz + .35f);
            return e;
        }
    }
    return add(feet, mk(0, 0, std::max(up, 1.9f)));
}
inline void scene_cam(float dt) {
    const float x = sp.s == S::entry ? std::clamp(sp.t / cfg.scene_s, 0.f, 1.f) : 1.f;
    if (x < .34f)
        cine_shot(0, sp.cam1, zoom_for(sp.cam1, .30f + .10f * smooth(x / .34f)), dt);
    else if (x < .66f)
        cine_shot(1, sp.cam3, 27.f - 4.f * smooth((x - .34f) / .32f), dt);
    else
        cine_shot(5, sp.cam2, zoom_for(sp.cam2, .40f + .20f * smooth((x - .66f) / .34f)), dt);
}
// The scene's sound, by how far the scene has run. Played at the player (K2's listener stays with him while our camera
// is away), so the levels are ours: alarm and rumble, the far engine winding up, passes as it swings round, the loud
// run-in, turbines down and retro thrust on the brake, thrusters as it settles. Retail KOTOR sounds only. Its three
// warning beeps follow from the stop itself.
struct Beat {
    float x;
    const char* name;
    float gain;
};
inline void scene_sound(float x) {
    static const Beat beats[] = {
        {0.f, "cs_warnsiren", .55f},  {0.f, "amb_rumble_02", .9f},      {.05f, "mgs_pwruplong", .75f},
        {.15f, "mgs_sithfly1", .6f},  {.33f, "mgs_shift_c", .8f},       {.47f, "mgs_sithfly3", .9f},
        {.50f, "mgs_engine_02", .8f}, {.63f, "mgs_sithfly2", 1.f},      {.72f, "mgs_turbdwn02", 1.f},
        {.74f, "mgs_hottrst", .9f},   {.86f, "mgs_basethrust03", .85f}, {.93f, "mgs_engine_03", .7f}};
    V c{}, f{};
    if (!chest_of(sp.player, c, f)) c = sp.pos;
    while (sp.beat < int(sizeof beats / sizeof beats[0]) && x >= beats[sp.beat].x) {
        const Beat& b = beats[sp.beat++];
        const bool ok = snd_gain(b.name, c, b.gain);
        if (cfg.trace)
            log("SPEEDER50 scene sound %s at=%.2f gain=%.2f played=%d", b.name, double(b.x), double(b.gain), int(ok));
    }
}
inline void scene_begin() {
    V chest{}, feet{};
    const bool have = chest_of(sp.player, chest, feet);
    const V p = have ? feet : add(W(0).p, mk(-14.f, -8.f, -12.f));
    const bool path = ent.p.size() > 1;
    sp.cam1 = cfg.have_cam ? cfg.cam : eye_spot(p, path ? ent_at(ent.L * .22f) : cfg.entry[0].p, 2.6f, .9f, 1.7f);
    sp.cam3 = eye_spot(p, path ? ent_at(ent.L * .58f) : W(0).p, 4.2f, .75f, .9f);
    sp.cam2 = cfg.have_cam2 ? cfg.cam2 : eye_spot(p, W(0).p, 1.3f, -1.7f, .5f);
    sp.shot = -1;
    sp.beat = 0;
    scene_cam(0.f);
    log("SPEEDER50 scene begin cam1=%.2f,%.2f,%.2f cam3=%.2f,%.2f,%.2f cam2=%.2f,%.2f,%.2f path_m=%.1f scene_s=%.1f own_cams=%d/%d",
        double(sp.cam1.x), double(sp.cam1.y), double(sp.cam1.z), double(sp.cam3.x), double(sp.cam3.y),
        double(sp.cam3.z), double(sp.cam2.x), double(sp.cam2.y), double(sp.cam2.z), double(ent.L), double(cfg.scene_s),
        int(cfg.have_cam), int(cfg.have_cam2));
}
inline void scene_end(const char* why) {
    sp.scene = false;
    sp.shot = -1;
    kja_speeder40_state::cine_on = false;
    script("kja_srs41_hst", sp.id); // the pilot turns hostile with his gang
    log("SPEEDER40 scene end why=%s state=%s t=%.2f way_in=%.1f/%.1f m", why, sname(sp.s), double(sp.t),
        double(sp.ent_d), double(ent.L));
}
// From the hit to the wreck the camera leaves the player - first it follows the burning speeder down, then it waits low
// near the crash spot as the speeder skids in and blows up. The party cannot be killed meanwhile (kja_srs41_cs; it
// takes that back by itself).
inline void crash_scene_begin() {
    V chest{}, feet{};
    if (!cfg.crash_scene || sp.scene || !chest_of(sp.player, chest, feet)) return;
    sp.cam1 = beside(feet, sp.pos, 3.0f, .8f, 2.0f);
    V to = sub(feet, sp.to);
    to.z = 0;
    const float l = flat(to);
    sp.cam2 = l > 1.f
                  ? add(add(sp.to, mul(to, 9.5f / l)), mk(0, 0, 3.f))
                  : add(sp.to, mk(6.7f, 6.7f, 3.f)); // 9.5 m out, 3 m up (was 70 % of his distance: inside the hull)
    sp.crash_cine = true;
    sp.cine_t = 0.f;
    sp.shot = -1;
    script("kja_srs41_cs", sp.player);
    log("SPEEDER40 crash scene begin cam1=%.2f,%.2f,%.2f cam2=%.2f,%.2f,%.2f", double(sp.cam1.x), double(sp.cam1.y),
        double(sp.cam1.z), double(sp.cam2.x), double(sp.cam2.y), double(sp.cam2.z));
}
inline void crash_scene_cam(float dt) {
    sp.cine_t += dt;
    if (sp.s == S::death_air && sp.step == 0)
        cine_shot(2, sp.cam1, 40.f, dt);
    else
        cine_shot(3, sp.cam2, 50.f - 8.f * smooth(sp.cine_t / 4.f), dt);
}
inline void crash_scene_end(const char* why) {
    sp.crash_cine = false;
    sp.shot = -1;
    kja_speeder40_state::cine_on = false;
    log("SPEEDER40 crash scene end why=%s", why);
}
inline void entry(float dt) {
    if (ent.L <= .1f) {
        enter_route(0);
        return;
    }
    float flare = 0.f;
    if (sp.scene) {
        if (!sp.chg50 && sp.t >= std::max(0.f, cfg.scene_s - CHARGE50_S)) {
            sp.chg50 = true;
            snd_gain("kja_srs50_chg", W(0).p, 1.f);
            if (cfg.trace) log("SPEEDER50AH charge sound at t=%.2f of %.1f", double(sp.t), double(cfg.scene_s));
        }
        // It cruises in fast for 72 % of the scene and brakes hard over the rest (was one long slowing-down from the
        // first frame). Speed is continuous at the hand-over: with cruise share c of the time, the cruise covers
        // 2c/(1+c) of the way.
        const float x = std::clamp(sp.t / std::max(2.f, cfg.scene_s - PRIME50E_S), 0.f, 1.f), c = .72f,
                    part = 2.f * c / (1.f + c), k = (1.f - x) / (1.f - c); // Arrive PRIME_S early
        const float d = ent.L * (x < c ? part * x / c : part + (1.f - part) * (1.f - k * k));
        sp.speed = dt > 0.f ? (d - sp.ent_d) / dt : sp.speed;
        sp.ent_d = d;
        scene_sound(x);
        if (x > c)
            flare = -.30f *
                    std::sin(PI * std::min(1.f, (x - c) / (1.f - c) *
                                                    1.15f)); // braking: the nose comes up, then levels as it settles
    } else {
        const int leg = int((ent_index(sp.ent_d) - 1) / ENT_STEPS);
        float want = leg + 1 < int(cfg.entry.size()) ? cfg.entry[size_t(leg + 1)].speed : W(0).speed;
        want = std::min(want, std::sqrt(2.f * 7.f * std::max(0.f, ent.L - sp.ent_d)) + 1.5f);
        sp.speed += std::clamp(want - sp.speed, -14.f * dt, 10.f * dt);
        sp.ent_d += std::max(.5f, sp.speed) * dt;
    }
    const V at = ent_at(sp.ent_d), ahead = ent_at(std::min(ent.L, sp.ent_d + 1.5f));
    V h = sub(ahead, at);
    const float climb = h.z, yaw0 = sp.yaw;
    h.z = 0;
    if (flat(h) > .05f) sp.yaw = turn(sp.yaw, yaw_of(h), (sp.scene ? 6.f : 3.f) * dt);
    // On the way in it banks into its curve and noses along its climb or dive, as it does on its route
    if (dt > 0.f) sp.roll_want = std::clamp(-.42f * wrap(sp.yaw - yaw0) / dt, -.6f, .6f);
    sp.pitch_want =
        flare != 0.f ? flare : (flat(h) > .05f ? std::clamp(-std::atan2(climb, flat(h)) * .8f, -.35f, .45f) : 0.f);
    sp.pos = at;
    if (sp.ent_d >= ent.L - .05f) {
        sp.pos = ent.p.back();
        sp.speed = std::min(sp.speed, 4.f);
        if (!sp.primed) {
            sp.primed = true;
            sp.prime = PRIME50E_S;
            sp.prime_fx = 0.f;
            sp.prime_snd = false;
            sp.hold_wait = PRIME50E_S;
            if (cfg.trace) log("SPEEDER50E priming s=%.1f scene=%d", double(PRIME50E_S), int(sp.scene));
        }
        enter_route(0);
    }
}
inline void knock(float dt) {
    const float s = std::min(1.f, sp.t / sp.dur);
    V p = lerp(sp.from, sp.to, s);
    p.z = sp.from.z + (sp.to.z - sp.from.z) * s * s + 1.f * std::sin(PI * s) * (1.f - s);
    sp.pos = p;
    sp.wobble += dt;
    sp.yaw = wrap(sp.yaw + (2.4f - 1.6f * s) * dt);
    sp.fx -= dt;
    if (sp.fx <= 0.f) {
        sp.fx = .13f;
        const V at = add(sp.pos, mk(0, 0, 1.f));
        vfx(4003, at);
        if (sp.step++ % 3 == 0) vfx(1039, at);
    }
    if (s >= 1.f) {
        sp.pos = sp.to;
        const V at = add(sp.pos, mk(0, 0, .4f));
        vfx(3003, at);
        vfx(5900, sp.pos);
        vfx(5901, at);
        vfx(6002, at);
        snd("pl_metalrooffall", sp.pos);
        snd("as_ship_hit_2", sp.pos);
        snd("v_drdexpld_02", at);
        hull(false);
        sp.stagger = 0.f;
        set_state(S::stunned, "crashed");
    }
}
inline void stunned(float dt) {
    sp.fx -= dt;
    if (sp.fx <= 0.f) {
        sp.fx = .65f;
        vfx(4003, add(sp.pos, mk(std::sin(sp.t * 3.f) * .8f, std::cos(sp.t * 2.f) * .8f, 1.f)));
    }
    sp.strain -= dt;
    if (sp.strain <= 0.f) {
        sp.strain = 3.2f;
        static const char* const st[] = {"cs_metalstrn_01", "cs_metalstrn_02", "cs_metalstrn_03"};
        snd(st[int(sp.t) % 3], sp.pos);
    }
    if (sp.t >= cfg.stun_s * (sp.phase2 ? .8f : 1.f)) start_recover();
}
inline void recover(float dt) {
    const float rise = 1.3f;
    const V up = add(sp.from, mk(0, 0, 3.f * smooth(sp.t / rise)));
    if (sp.t < rise) {
        sp.pos = up;
        return;
    }
    const float s = smooth((sp.t - rise) / std::max(.2f, sp.dur - rise));
    sp.pos = lerp(add(sp.from, mk(0, 0, 3.f)), sp.to, s);
    V d = sub(sp.to, sp.pos);
    d.z = 0;
    if (flat(d) > .2f) sp.yaw = turn(sp.yaw, yaw_of(d), 3.f * dt);
    if (s >= 1.f) {
        sp.immune = cfg.immune_s;
        sp.stagger = 0.f;
        sp.speed = 6.f;
        enter_route(sp.seg);
    }
}
// SPEEDER50W helpers: a point on the hull (metres forward / right / up of the speeder), one blast, the final
// detonation, the end.
inline V hull_at50(float fwd, float side, float up) {
    const float c = std::cos(sp.yaw), s = std::sin(sp.yaw);
    return add(sp.pos, mk(c * fwd + s * side, s * fwd - c * side, up));
}
inline void blast50(int k, float fwd, float side, float up) {
    static const uint32_t a[] = {3003, 3005, 4034, 3003, 4035};
    static const uint32_t b[] = {4003, 6002, 4003, 6001, 4003};
    static const char* const s[] = {"v_drdexpld_01", "mgs_sith_expl1", "cs_conduitexpl", "v_drdexpld_02",
                                    "mgs_sith_expl2"};
    const V at = hull_at50(fwd, side, up);
    k = ((k % 5) + 5) % 5;
    vfx(a[k], at);
    vfx(b[k], at);
    snd(s[k], at);
}
inline void final_blast50() {
    const V c = hull_at50(0, 0, 1.f);
    vfx(3010, c);
    vfx(4035, c);
    vfx(6002, c);
    vfx(3005, hull_at50(2.2f, 0, .8f));
    vfx(3003, hull_at50(-2.f, 1.2f, .7f));
    vfx(4034, hull_at50(-2.f, -1.2f, .7f));
    snd("mgs_sith_expl3", c);
    snd("cs_conduitexpl", c);
    snd("mgs_sith_expl2", hull_at50(-2.f, 0, .5f));
    if (cfg.trace) log("SPEEDER50W final blast at=%.2f,%.2f,%.2f", double(c.x), double(c.y), double(c.z));
}
inline void die50(const char* why) {
    // The pilot's server body stayed at its spawn spot while the speeder flew (SPEEDER50D): put it on the walkmesh at
    // the wreck first, so the loot case, the burning remains and the body are all there.
    bool moved = false;
    __try {
        if (const uintptr_t c = nat::creature(sp.id)) {
            V p = sp.pos;
            float gz = 0.f;
            if (ground(sp.id, p, gz)) p.z = gz;
            moved = nat::write_server(c, kja_vec3{p.x, p.y, p.z}, sp.yaw);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        moved = false;
    }
    // Blown apart - the hull and the launcher leave under cover of the final blast (detached and parked, never freed
    // during the fight, as DEFERDEL50); the wreckage, burning junk, smoke and sparks of kja_srs40_rm stay.
    if (const uintptr_t body = mdjet13s1::body_now(sp.id)) {
        deferdel50_park(1, body);
        deferdel50_park(0, body);
    }
    sp.gone50 = true;
    const bool loot = script("kja_srs50_loot", sp.id);
    remains();
    set_state(S::dead, why);
    log("SPEEDER50W destroyed why=%s at=%.2f,%.2f,%.2f body_moved=%d loot=%d", why, double(sp.pos.x), double(sp.pos.y),
        double(sp.pos.z), int(moved), int(loot));
}
inline void death_air(float dt) {
    if (sp.step == 0) { // fall to the touchdown point, burning
        const float s = std::min(1.f, sp.t / sp.dur);
        V p = lerp(sp.from, sp.touch, s);
        p.z = sp.from.z + (sp.touch.z - sp.from.z) * s * s;
        sp.pos = p;
        sp.yaw = turn(sp.yaw, yaw_of(sp.dir), 2.f * dt);
        sp.fx -= dt;
        if (sp.fx <= 0.f) {
            sp.fx = .11f;
            const V at = add(sp.pos, mk(0, 0, 1.f));
            vfx(1039, at);
            vfx(4003, at);
        }
        if (sp.beat50 == 0 && s >= .45f) {
            ++sp.beat50;
            blast50(1, -1.6f, 1.3f, .5f);
        } // A blast on the way down
        if (s >= 1.f) {
            const V at = add(sp.pos, mk(0, 0, .4f));
            vfx(3003, at);
            vfx(5900, sp.pos);
            vfx(6002, at);
            snd("pl_metalrooffall", sp.pos);
            snd("v_drdexpld_01", at);
            sp.step = 1;
            sp.t = 0.f;
            sp.from = sp.pos;
        }
        return;
    }
    if (sp.step == 1) { // skid to the wreck spot
        const float dur = 1.7f, s = std::min(1.f, sp.t / dur);
        sp.pos = lerp(sp.from, sp.to, 1.f - (1.f - s) * (1.f - s));
        sp.fx -= dt;
        if (sp.fx <= 0.f) {
            sp.fx = .1f;
            vfx(5900, sp.pos);
            vfx(4003, add(sp.pos, mk(0, 0, .3f)));
        }
        if (sp.t < dt * 1.5f) snd("cs_metalstrn_01", sp.pos);
        if (s >= 1.f) {
            sp.pos = sp.to;
            const V at = add(sp.pos, mk(0, 0, 1.f));
            vfx(4034, at);
            vfx(6002, at);
            snd("mgs_sith_expl1", at);
            sp.step = 2;
            sp.t = 0.f;
            sp.beat50 = 0;
        } // It burns on the ground before it blows
        return;
    }
    if (sp.step == 2) {
        sp.fx -= dt;
        if (sp.fx <= 0.f) {
            sp.fx = .12f;
            vfx(1039, hull_at50(-1.8f, 0, .8f));
            vfx(4003, hull_at50(.8f, 0, 1.f));
        }
        if (sp.beat50 == 0 && sp.t >= .45f) {
            ++sp.beat50;
            blast50(2, -1.6f, 1.2f, .5f);
        }
        if (sp.beat50 == 1 && sp.t >= .95f) {
            ++sp.beat50;
            blast50(4, 2.2f, -.5f, .6f);
        }
        if (sp.t >= 1.6f) {
            final_blast50();
            hull(false);
            put();
            die50("wreck");
        }
    }
}
// Shot down on the ground it tries to lift off, wobbling, while explosions run along the hull; the engines die, it
// slams back down, burns, and blows apart (4.7 s, scene camera).
inline void death_ground(float dt) {
    if (sp.beat50 == 0) {
        sp.z50 = sp.pos.z;
        sp.beat50 = 1;
        const V at = hull_at50(0, 0, 1.f);
        vfx(6001, at);
        vfx(4003, at);
        snd("as_ship_hit_1", at);
        snd("cs_warnsiren", sp.pos);
        snd("mgs_basethrust03", sp.pos);
    }
    const float t = sp.t;
    float lift;
    if (t < 2.6f)
        lift = 1.5f * smooth(t / 1.8f);
    else {
        const float k = std::max(0.f, 1.f - (t - 2.6f) / .5f);
        lift = 1.5f * k * k;
    }
    sp.pos.z = sp.z50 + lift;
    if (t < 2.6f) {
        const float w = std::min(1.f, t / 1.2f);
        sp.pitch_want = .10f * std::sin(t * 7.f) * w;
        sp.roll_want = .16f * std::sin(t * 9.5f + 1.f) * w;
    } else {
        sp.pitch_want = .22f;
        sp.roll_want = -.18f;
    } // nose down, listing, as it hits
    struct B {
        float t;
        int k;
        float f, s, u;
    };
    static const B beats[] = {{.5f, 0, 2.4f, 0, .6f}, {.9f, 1, -1.6f, -1.3f, .5f}, {1.3f, 2, -1.6f, 1.3f, .5f},
                              {1.8f, 3, 0, 0, 1.4f},  {2.2f, 4, 2.6f, .6f, .3f},   {2.6f, 1, -2.4f, 0, .8f},
                              {3.1f, -1, 0, 0, 0},    {3.6f, 2, 1.f, -1.f, .6f},   {4.1f, 0, -1.f, 1.1f, .7f}};
    constexpr int nb = int(sizeof beats / sizeof beats[0]);
    while (sp.beat50 - 1 < nb && t >= beats[sp.beat50 - 1].t) {
        const B& b = beats[sp.beat50 - 1];
        ++sp.beat50;
        if (b.k < 0) {
            vfx(5900, sp.pos);
            vfx(6002, add(sp.pos, mk(0, 0, .3f)));
            snd("pl_metalrooffall", sp.pos);
            snd("cs_metalstrn_01", sp.pos);
        } // it slams down
        else
            blast50(b.k, b.f, b.s, b.u);
        if (t < 2.6f && b.k >= 0) {
            static const char* const en[] = {"mgs_engine_01", "mgs_engine_03"};
            snd(en[sp.beat50 & 1], sp.pos);
        } // the engines sputter
    }
    sp.fx -= dt;
    if (sp.fx <= 0.f) {
        sp.fx = t < 2.6f ? .18f : .12f;
        vfx(1039, hull_at50(-1.8f, 0, .8f));
        if (t > 2.f) vfx(4003, hull_at50(.8f, 0, 1.f));
    }
    if (t >= 4.7f) {
        sp.pos.z = sp.z50;
        final_blast50();
        put();
        die50("exploded");
    }
}

// tick
inline void reset(const char* why) {
    if (sp.id && cfg.trace) log("SPEEDER40 reset id=%08x why=%s", sp.id, why);
    if (sp.id) __try {
            if (const uintptr_t body = mdjet13s1::body_now(sp.id)) {
                deferdel50_park(1, body);
                deferdel50_park(0, body);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {} // Detach before forgetting (stacked hulls)
    clear_shots();
    registry.forget_all();
    deferdel50_run(true);
    kja_speeder40_state::cine_on = false; // Parked hulls are detached, safe to free
    const uint32_t keep_area = sp.area;
    sp = Run{};
    sp.area = keep_area;
    kja_speeder40_state::id = 0;
    rc_valid = false;
    kja_speeder40_state::have_pos = false; // SPEEDER50C/D
}
inline bool find(const kja_cb_k2& cb) {
    for (uint32_t k = 0; k < cb.entity_count && k < KJA_CB_ENTITIES; ++k) {
        const auto& e = cb.entities[k];
        if (!e.object_id || e.object_id == cb.player_id) continue;
        char tag[32]{};
        kja_companion_native::tag(e.object_id, tag);
        if (kja_speeder40_state::tagged(tag)) {
            sp.id = e.object_id;
            return true;
        }
    }
    // Also by tag among all creatures of the area (called in from the dialogue it is not hostile yet, and the combat
    // snapshot only lists hostiles in action mode)
    Near cr[256];
    const int n = creatures(cr, 256);
    for (int i = 0; i < n; ++i) {
        if (cr[i].id == cb.player_id) continue;
        char tag[32]{};
        kja_companion_native::tag(cr[i].id, tag);
        if (kja_speeder40_state::tagged(tag)) {
            sp.id = cr[i].id;
            return true;
        }
    }
    return false;
}
// The leader's dialogue calls the ace in by itself. Every other way into the fight (the door guard, the thugs' own
// dialogues, anything later) is caught here: a living creature whose tag starts with "Serroco" that is an enemy of the
// player. kja_srs50_go starts a short dialogue of the player's own that holds while the ace flies in (the scene); if K2
// has not started it after six tries, kja_srs50_now brings him in without a scene. Both scripts do nothing once he has
// been called (he or his wreck is there, or the leader carries the mark).
inline void gang_watch(bool in_dialogue) {
    static uint32_t next_ms = 0, tries_area = 0;
    static int tries = 0;
    const uint32_t now = GetTickCount();
    if (in_dialogue || int32_t(now - next_ms) < 0) return;
    next_ms = now + 300;
    if (tries_area != sp.area) {
        tries_area = sp.area;
        tries = 0;
    }
    if (tries >= 12) return;
    Near cr[256];
    const int n = creatures(cr, 256);
    uint32_t foe = 0;
    for (int i = 0; i < n && !foe; ++i) {
        if (cr[i].id == sp.player || cr[i].hp <= 0) continue;
        char tag[32]{};
        kja_companion_native::tag(cr[i].id, tag);
        if (_strnicmp(tag, "Serroco", 7) != 0) continue;
        if (nat::is_enemy(sp.player, cr[i].id) || nat::is_enemy(cr[i].id, sp.player)) foe = cr[i].id;
    }
    if (!foe) return;
    const bool scene = tries < 6;
    ++tries;
    const bool ran = script(scene ? "kja_srs50_go" : "kja_srs50_now", sp.player);
    log("SPEEDER50 gang conflict foe=%08x try=%d mode=%s ran=%d", foe, tries, scene ? "scene" : "no_scene", int(ran));
    next_ms = now + (scene ? 500u : 2000u);
}
inline bool feat_catch(uint32_t id) { // FORCEFIX05's own test for the Force catch feat
    __try {
        const uintptr_t a = nat::creature(id);
        const uintptr_t stats = a ? kja_cb_native::field<uintptr_t>(a, 0x1198) : 0;
        return stats && nat::has_feat(stats, 276);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void feedback(float dt) {
    if (sp.glance) {
        sp.glance = false;
        if (sp.deflect <= 0.f) {
            const V at = add(sp.pos, mk(0, 0, 1.2f));
            vfx(4011, at);
            snd("cb_ht_hvyblmetal", at);
            sp.deflect = .15f;
        }
    }
    // the more its armour has taken since it last got up, the more it sparks and smokes: at the limit it comes down
    if (airborne() && !sp.scene && sp.immune <= 0.f && sp.stagger > 0.f) {
        const float f = std::min(1.f, sp.stagger / std::max(.1f, cfg.knock_points));
        sp.spark -= dt;
        if (sp.spark <= 0.f) {
            sp.spark = 1.2f - .95f * f;
            vfx(4003, add(sp.pos, mk(std::sin(sp.t * 5.f) * .9f, std::cos(sp.t * 3.f) * .9f, .9f)));
            if (f > .6f) vfx(1039, add(sp.pos, mk(0, 0, 1.f)));
        }
    }
}
inline void force_watch(float dt) {
    sp.push_t = std::max(0.f, sp.push_t - dt);
    sp.catch_cool = std::max(0.f, sp.catch_cool - dt);
    sp.feat_t -= dt;
    if (sp.feat_t <= 0.f) {
        sp.feat_t = 1.5f;
        sp.can_catch = feat_catch(sp.player);
    }
    if (sp.cast_hit > 0.f) {
        sp.cast_hit -= dt;
        if (sp.cast_hit <= 0.f && airborne() && sp.immune <= 0.f && !sp.scene) {
            sp.stagger += cfg.force_points;
            if (cfg.trace) log("SPEEDER50 force power landed on it stagger=%.2f", double(sp.stagger));
        }
    }
    const uint64_t at = kja_force02::hud_cast_at;
    if (at == sp.cast_seen) return;
    sp.cast_seen = at;
    if (!at) return;
    const uint32_t row = kja_force02::cast_spell;
    const bool push = row != ~0u && (row == kja_forcepwr13::push_row || row == kja_forcepwr13::wave_row);
    if (push) sp.push_t = cfg.push_window_s; // rockets within push_m during this window fly back
    if (kja_force02::cast_target == sp.id && !kja_force02::cast_self)
        sp.cast_hit = .55f; // any Force power cast on the speeder itself (pull, hurl, lightning...) brings it down
    if (cfg.trace) log("SPEEDER50 force cast row=%u push=%d on_speeder=%d", row, int(push), int(sp.cast_hit > 0.f));
}
inline void tick_impl(const kja_cb_k2& cb) {
    deferdel50_run(false); // Free hulls replaced at least 2.5 s ago
    auto& rt = kja_enemy::runtime;
    const uint32_t now = GetTickCount();
    float dt = sp.last_ms ? float(now - sp.last_ms) / 1000.f : 0.f;
    sp.last_ms = now;
    dt = std::clamp(dt, 0.f, .1f);
    if (!cfg.enabled || faulted) return;
    // Only K2 itself loading, another module or another area ends the fight. While JKA mode reloads its own side (the
    // module runtime then reports "loading" too) the speeder holds where it is; in the first run that reset it
    // mid-entrance.
    {
        const auto world = kja_script::read();
        const bool
            k2_loading = world.loading || world.no_world || world.fault,
            other_module =
                rt.module[0] &&
                _stricmp(rt.module, cfg.module) !=
                    0; // A blank JKA-side module name (JKA reloading / peer lost) holds, it is not another module
        if (k2_loading || other_module || cb.area_id != sp.area) {
            if (sp.id) reset(k2_loading ? "k2_loading" : other_module ? "module" : "area");
            sp.area = cb.area_id;
            return;
        }
    }
    if (rt.in.loading) {
        if (sp.id && sp.s != S::none && sp.s != S::dead) {
            static unsigned held = 0;
            if (++held <= 4) log("SPEEDER46 hold id=%08x why=jka_side_loading state=%s", sp.id, sname(sp.s));
            put();
        }
        return;
    }
    sp.player = cb.player_id;
    if (!sp.id) {
        sp.search -= dt;
        if (sp.search > 0.f && !rt.in.scripted) return;
        sp.search = .15f;
        if (!find(cb)) {
            gang_watch(rt.in.scripted);
            return;
        }
        nat::Facts f{};
        if (!nat::facts(sp.id, f, false) || !f.valid) {
            sp.id = 0;
            return;
        }
        kja_speeder40_state::id = sp.id;
        install_ward();
        sp.cast_seen = kja_force02::hud_cast_at;
        // The SPEEDER50I scratch-file read is removed (no machine path in the shipped DLL); test keys come from the ini
        // only
        sp.pos = f.feet;
        sp.yaw = f.yaw;
        sp.hp = f.hp;
        sp.max_hp = std::max(1, f.max_hp);
        sp.target = sp.player;
        log("SPEEDER40 found id=%08x hp=%d/%d feet=%.2f,%.2f,%.2f in_dialogue=%d", sp.id, f.hp, f.max_hp,
            double(f.feet.x), double(f.feet.y), double(f.feet.z), int(rt.in.scripted));
        if (f.hp <= 1) {
            sp.s = S::dead;
            sp.gone50 = true;
            return;
        } // No hull on an old wreck (the remains are in the save) // an old wreck (save reload): keep the remains as they are
        if (!cfg.entry.empty()) {
            build_entry();
            sp.pos = cfg.entry[0].p;
            sp.ent_d = 0.f;
            sp.speed = cfg.entry[0].speed;
            if (ent.p.size() > 1) {
                V h = sub(ent_at(2.f), sp.pos);
                h.z = 0;
                if (flat(h) > .05f) sp.yaw = yaw_of(h);
            }
            // Called in from the leader's dialogue ("No chance."), the way in is a scene: the dialogue holds on an
            // empty line, the camera watches it come round the corner, and the fight starts when the line ends.
            sp.scene = rt.in.scripted;
            hull(true);
            put();
            snd("mgs_bigship", sp.pos);
            snd("mgs_engine_01", sp.pos);
            set_state(S::entry, sp.scene ? "scene" : "spawned");
            if (sp.scene)
                scene_begin();
            else
                script("kja_srs41_hst", sp.id);
        } // Without a scene he is an enemy at once. After the state is set, so the scene opens on its first shot (it opened on the second)
        else {
            hull(true);
            enter_route(0);
        }
        return;
    }
    nat::Facts f{};
    if (!nat::facts(sp.id, f, false) || !f.valid) {
        reset("creature_gone");
        return;
    }
    sp.hp = f.hp;
    sp.max_hp = std::max(1, f.max_hp);
    {   // SPEEDER50B DRIFT50B: where K2 has the pilot now against where we put it last tick
        // it is supposed to be in and a lower position")
        static uint64_t drift_log = 0;
        static unsigned drifts = 0;
        const uintptr_t c50d = nat::creature(sp.id);
        const kja_vec3 cp = c50d ? nat::client_pos(nat::client_creature(c50d)) : kja_vec3{NAN, NAN, NAN};
        if (sp.s != S::none && sp.s != S::dead && rc_valid && fin(sp.pos) && fin(cp) &&
            (std::fabs(cp.z - sp.pos.z) > .35f || flat(sub(cp, sp.pos)) > .6f)) {
            ++drifts;
            const uint64_t t = GetTickCount64();
            if (t - drift_log >= 1000) {
                drift_log = t; // K2 moved the drawn (client) creature since our last write
                log("SPEEDER50D client moved state=%s k2=%.2f,%.2f,%.2f ours=%.2f,%.2f,%.2f n=%u scene=%d scripted=%d",
                    sname(sp.s), double(cp.x), double(cp.y), double(cp.z), double(sp.pos.x), double(sp.pos.y),
                    double(sp.pos.z), drifts, int(sp.scene), int(rt.in.scripted));
            }
        }
    }
    if (sp.s == S::dead) {
        if (!sp.gone50) hull(false);
        if (sp.crash_cine) {
            crash_scene_cam(dt);
            sp.t += dt;
            if (sp.t >= 3.2f || rt.in.scripted || rt.in.loading) crash_scene_end("wreck");
        } // 3.2 s (was 1.8) // hold on the burning wreck, then back to the player
        return;
    }
    {
        static unsigned hc50s = 0;
        ++hw_tick;
        const bool watch = hw_left > 0u;
        if (watch) --hw_left;
        if (++hc50s % 30u == 0u || (watch && hw_tick % 2u == 0u)) heap_check(watch ? "watch" : "tick_start");
    } // SPEEDER50F/H
    if (sp.scene && !rt.in.scripted) scene_end("dialogue_over");
    // a scene, dialogue, pause or menu freezes the speeder where it is (its own entrance scene runs inside the leader's
    // dialogue) SPEEDER46: a dialogue counts as a menu here (its panel), so the entrance scene, which runs inside the
    // leader's dialogue, stood frozen for the whole dialogue in the first run. During its own scene only a real pause
    // stops it. The hull is kept up on frozen frames too (in that run it had no hull until the dialogue was over).
    {
        const bool own_scene =
            sp.scene && (sp.s == S::entry || (sp.s == S::hold && sp.prime > 0.f)); // The priming plays inside the scene
        if (rt.in.paused || (!own_scene && (rt.in.gui || rt.in.scripted))) {
            hull(airborne() || sp.s == S::death_air);
            put();
            return;
        }
    }
    sp.t += dt;
    sp.immune = std::max(0.f, sp.immune - dt);
    sp.flyby = std::max(0.f, sp.flyby - dt);
    sp.deflect = std::max(0.f, sp.deflect - dt);
    feedback(dt);
    force_watch(dt);
    if (!sp.phase2 && sp.hp * 2 < sp.max_hp) {
        sp.phase2 = true;
        if (cfg.trace) log("SPEEDER40 phase2 hp=%d/%d", sp.hp, sp.max_hp);
    }
    // death: K2 HP is out (Min1HP holds it at 1)
    if (sp.hp <= 1 && sp.s != S::death_air && sp.s != S::death_ground) {
        if (sp.s == S::stunned || (sp.s == S::knock && sp.t >= sp.dur * .8f))
            start_death_ground();
        else
            start_death_air();
    }
    // knockdown: enough hits of the right kinds since the last recovery
    else if (airborne() && sp.immune <= 0.f && sp.stagger >= cfg.knock_points && !sp.scene)
        start_knock();
    {
        static float tk = 0.f;
        if (cfg.test_knock_s > 0.f && airborne() && sp.immune <= 0.f && !sp.scene && sp.s != S::entry) {
            tk += dt;
            if (tk >= cfg.test_knock_s) {
                tk = 0.f;
                sp.stagger = cfg.knock_points;
                log("SPEEDER50G test knock state=%s", sname(sp.s));
            }
        }
    }
    sp.pitch_want = 0.f;
    sp.roll_want = 0.f;
    switch (sp.s) {
        case S::entry: entry(dt); break;
        case S::fly: fly(dt); break;
        case S::hold: hold(dt); break;
        case S::knock: knock(dt); break;
        case S::stunned: stunned(dt); break;
        case S::recover: recover(dt); break;
        case S::death_air: death_air(dt); break;
        case S::death_ground: death_ground(dt); break;
        default: break;
    }
    if (sp.s == S::dead) return;
    sp.pitch += std::clamp(sp.pitch_want - sp.pitch, -1.1f * dt, 1.1f * dt);
    sp.roll += std::clamp(sp.roll_want - sp.roll, -1.8f * dt, 1.8f * dt);
    if (cfg.have_turret &&
        (sp.s == S::fly || sp.s == S::hold ||
         sp.s == S::entry)) { // The rocket launcher keeps looking at the target (straight ahead on the way in)
        float want = 0.f;
        V c{}, f{};
        if (sp.s != S::entry && (sp.tur_free || player_chest(c, f))) {
            V d = sub(sp.tur_free ? sp.tur_aim : c, sp.pos);
            d.z = 0;
            if (flat(d) > .5f && flat(d) < 70.f) want = wrap(yaw_of(d) - sp.yaw);
        } // Along the ground volley's line while that fires
        const float err = wrap(want - sp.tur);
        sp.tur_rate = std::clamp(sp.tur_rate + (25.f * err - 10.f * sp.tur_rate) * dt, -3.5f, 3.5f);
        sp.tur = wrap(sp.tur + sp.tur_rate * dt);
        sp.tur_err = std::fabs(err);
    }
    if (sp.scene)
        scene_cam(dt);
    else if (sp.crash_cine)
        crash_scene_cam(dt);
    const bool engines = airborne() || sp.s == S::death_air;
    hull(engines);
    put();
    volley_tick(dt);
    shots_tick(dt);
    {
        static unsigned hc50f = 0;
        if (++hc50f % 30u == 0u) heap_check("tick");
    } // Every 30th tick
    if (engines) {
        sp.engine -= dt;
        if (sp.engine <= 0.f) {
            sp.engine = 3.3f;
            static const char* const en[] = {"mgs_engine_01", "mgs_engine_02", "mgs_engine_03", "mgs_engine_04"};
            snd(en[(sp.seg + sp.step) % 4], sp.pos);
        }
    }
}
// The AC-PT walker's JKA-mode attacks with SPEEDER40's own shots (patch_walker57j_v001 docstring).
namespace walker57j {
struct WalkCfg {
    bool on = true, trace = true;
    char tag[33] = "kja_acpt_walker", module[17] = "233tel", rocket[17] = "W_rokplasma", aimed[17] = "W_rokconc";
    int bolts = 4, bolt_damage = 9, rocket_direct = 26, rocket_splash = 10, salvo_lo = 1,
        salvo_hi = 2; // Rockets per salvo
    float gap = .28f, burst_min = 5.5f, burst_max = 7.f, salvo_min = 32.f, salvo_max = 42.f, range_m = 40.f,
          splash_m = 2.5f, spread_m = 2.f, rocket_mult = 4.f;
    bool stomp = true;
    int stomp_damage = 18;
    float stomp_start_m = 3.2f, stomp_radius_m = 2.2f, stomp_cd_lo = 8.f, stomp_cd_hi = 11.f;
    bool classic_on = true;
    int cstomp_damage = 15;
    float classic_window_s = 4.f;
    V front = mk(-.02f, 1.56f, 3.47f), right = mk(-.001f, 1.908f, 3.319f), pod = mk(-.77f, -.31f, 4.21f);
}; // hooks handconjure / rhand / lhand (WALKER57 HANDOFF_v001)
inline WalkCfg wc;
struct WalkRun {
    uint32_t id = 0, area = 0, player = 0, target = 0;
    float search = 0.f, burst_t = 0.f, salvo_t = 0.f, gap_t = 0.f;
    int left = 0, i = 0, salvo_left = 0;
    uint32_t seed = 12345u, last_ms = 0;
    bool hostile_seen = false;
    Shot shots[16]{};
    bool frozen = false;
    unsigned freezes = 0;
    int salvo_n = 0;
    float stomp_cd = 4.f, stomp_t = -1.f;
    int stomp_side = 0;
    bool stomp_hit = false, stomp_played = false;
    unsigned stomps = 0;
    kja_droid_native::Clip stomp_clip{};
    bool classic = false;
    int style = -1;
    float rocket_win = -1.f, rocket_wait = 15.f;
    bool opening_burst = true, recover_when_clear = false;
    float recovery = 0.f;
};
inline WalkRun wk;
inline bool fault = false;
// The walker death scene (own watcher, both modes; see tick).
struct DieCfg {
    bool on = true;
    int va = 3005, vb = 4035, vc = 6002;
    char s1[17] = "mgs_sith_expl2", s2[17] = "cs_conduitexpl", scream[17] = "n_calonord_dead"; // Scream default
    char ma[17] = "kja_wboom", mb[17] = "kja_wburn", rider[17] = "kja_wgib";
    unsigned ma_ms = 7000, mb_ms = 30000, rider_ms = 3000;
    char rdebris[8][17]{};
    int rdebris_n = 0;
    float rz = 2.4f, rdrop = 1.f; // BHKIT57 models
    char debris[8][17]{};
    int debris_n = 0;
    unsigned debris_ms = 900;
};
inline DieCfg dc;
struct DieRun {
    uint32_t id = 0, area = 0, fired = 0;
    V feet{};
    float yaw = 0.f;
    uint64_t t0 = 0, scan = 0;
    int stage = -1;
    unsigned lines = 0;
};
inline DieRun ds;
struct DiePiece {
    uint32_t vid = 0;
    V p{}, v{};
    float life = 0.f, floor = 0.f;
    bool rest = false;
}; // Debris moved by us every frame
inline DiePiece dp[16];
inline uint64_t dp_last = 0;
inline char wfire63[17] = "kja_ws63fire"; // Walker bolt sound ([walker57] fire_sound)
inline float rnd(float a, float b) {
    wk.seed = wk.seed * 1664525u + 1013904223u;
    return a + (b - a) * float((wk.seed >> 8) & 0xffffu) / 65535.f;
}
inline void configure(const wchar_t* ini) {
    walker_balance::weapon_log = [](walker_balance::Family family, uint32_t actor, uint32_t base, int before, int after,
                                    float scale) {
        log("WALKER57J hit boosted mode=jka kind=%s creator=%08x base=%u total=%d->%d x%.1f",
            walker_balance::name(family), actor, base, before, after, double(scale));
    };
    auto num = [&](const wchar_t* k, float d, float lo, float hi) {
        wchar_t b[32]{}, dd[32]{};
        swprintf_s(dd, L"%g", double(d));
        GetPrivateProfileStringW(L"walker57", k, dd, b, 32, ini);
        const float v = float(_wtof(b));
        return std::isfinite(v) ? std::clamp(v, lo, hi) : d;
    };
    auto txt = [&](const wchar_t* k, const wchar_t* d, char* out) {
        wchar_t b[17]{};
        GetPrivateProfileStringW(L"walker57", k, d, b, 17, ini);
        int j = 0;
        for (; j < 16 && b[j]; ++j) out[j] = char(b[j] & 0x7f);
        out[j] = 0;
    };
    wc.on = GetPrivateProfileIntW(L"walker57", L"jka_attacks", 0, ini) != 0; // (v0.2.25): code default off
    wc.bolts = std::clamp(int(GetPrivateProfileIntW(L"walker57", L"jka_bolts", 4, ini)), 1, 12);
    wc.bolt_damage = std::clamp(int(GetPrivateProfileIntW(L"walker57", L"jka_bolt_damage", 9, ini)), 1, 255);
    wc.rocket_direct = std::clamp(int(GetPrivateProfileIntW(L"walker57", L"jka_rocket_direct", 26, ini)), 1, 255);
    wc.rocket_splash = std::clamp(int(GetPrivateProfileIntW(L"walker57", L"jka_rocket_splash", 10, ini)), 1, 255);
    wc.gap = num(L"jka_bolt_gap_s", .28f, .08f, 1.f);
    wc.range_m = num(L"jka_range_m", 40.f, 5.f, 80.f);
    wc.splash_m = num(L"jka_splash_m", 2.5f, .5f, 8.f);
    wc.burst_min = num(L"jka_burst_min_s", 5.5f, 1.f, 30.f);
    wc.burst_max = std::max(wc.burst_min, num(L"jka_burst_max_s", 7.f, 1.f, 30.f));
    wc.salvo_min = num(L"jka_salvo_min_s", 32.f, 3.f, 60.f);
    wc.salvo_max = std::max(wc.salvo_min, num(L"jka_salvo_max_s", 42.f, 3.f, 60.f));
    wc.salvo_lo = std::clamp(int(GetPrivateProfileIntW(L"walker57", L"jka_salvo_rockets_min", 1, ini)), 1, 3);
    wc.salvo_hi = std::clamp(int(GetPrivateProfileIntW(L"walker57", L"jka_salvo_rockets_max", 2, ini)), wc.salvo_lo, 3);
    wc.rocket_mult = num(L"rocket_mult", 4.f, 1.f, 10.f);
    walker_balance::walker = {};
    walker_balance::classic_deliveries.clear();
    ward_scan_ms = 0;
    log("WALKER57J config v004 rocket_mult=%.1f (CALOKIT01 rocket hits on the walker, both modes; 1 = off)",
        double(wc.rocket_mult));
    wc.stomp = GetPrivateProfileIntW(L"walker57", L"stomp", 1, ini) != 0;
    wc.stomp_damage = std::clamp(int(GetPrivateProfileIntW(L"walker57", L"stomp_damage", 18, ini)), 1, 200);
    wc.stomp_start_m = num(L"stomp_start_m", 3.2f, 1.f, 8.f);
    wc.stomp_radius_m = num(L"stomp_radius_m", 2.2f, .5f, 6.f);
    wc.stomp_cd_lo = num(L"stomp_every_min_s", 8.f, 1.f, 60.f);
    wc.stomp_cd_hi = std::max(wc.stomp_cd_lo, num(L"stomp_every_max_s", 11.f, 1.f, 60.f));
    log("WALKER57J config v005 stomp=%d damage=%d start_m=%.1f radius_m=%.1f every=%.0f-%.0f s (JKA mode; c_kjaacpt v008 g0a1 right / g0a2 left foot, hit at 0.93 s)",
        int(wc.stomp), wc.stomp_damage, double(wc.stomp_start_m), double(wc.stomp_radius_m), double(wc.stomp_cd_lo),
        double(wc.stomp_cd_hi));
    wc.classic_on = GetPrivateProfileIntW(L"walker57", L"classic", 1, ini) != 0;
    wc.cstomp_damage = std::clamp(int(GetPrivateProfileIntW(L"walker57", L"classic_stomp_damage", 15, ini)), 1, 200);
    wc.classic_window_s = num(L"classic_rocket_window_s", 4.f, 1.f, 20.f);
    log("WALKER57J config v006 classic=%d stomp_damage=%d (Reflex DC 10+HD/2: half, no knockdown) rocket_window=%.0f s every %.0f-%.0f s (native AI style 4); native style 0 otherwise",
        int(wc.classic_on), wc.cstomp_damage, double(wc.classic_window_s), double(wc.salvo_min), double(wc.salvo_max));
    txt(L"jka_rocket_model", L"W_rokplasma", wc.rocket);
    txt(L"jka_aimed_model", L"W_rokconc", wc.aimed);
    { // Death scene keys ([walker57]; 0 / empty = skipped)
        dc = DieCfg{};
        dc.on = GetPrivateProfileIntW(L"walker57", L"death_scene", 1, ini) != 0;
        dc.va = std::clamp(int(GetPrivateProfileIntW(L"walker57", L"death_vfx_a", 3005, ini)), 0, 65535);
        dc.vb = std::clamp(int(GetPrivateProfileIntW(L"walker57", L"death_vfx_b", 4035, ini)), 0, 65535);
        dc.vc = std::clamp(int(GetPrivateProfileIntW(L"walker57", L"death_vfx_c", 6002, ini)), 0, 65535);
        txt(L"death_sound_a", L"mgs_sith_expl2", dc.s1);
        txt(L"death_sound_b", L"cs_conduitexpl", dc.s2);
        txt(L"death_scream", L"n_calonord_dead", dc.scream); // Calo Nord's death cry (BHKIT57 WDEATH64 copy row)
        txt(L"death_model_a", L"kja_wboom", dc.ma);
        txt(L"death_model_b", L"kja_wburn", dc.mb);
        txt(L"rider_model", L"kja_wgib", dc.rider);
        dc.ma_ms =
            unsigned(std::clamp(int(GetPrivateProfileIntW(L"walker57", L"death_model_a_ms", 7000, ini)), 100, 60000));
        dc.mb_ms =
            unsigned(std::clamp(int(GetPrivateProfileIntW(L"walker57", L"death_model_b_ms", 30000, ini)), 100, 120000));
        dc.rider_ms =
            unsigned(std::clamp(int(GetPrivateProfileIntW(L"walker57", L"rider_model_ms", 3000, ini)), 100, 20000));
        {
            wchar_t rb[160]{};
            GetPrivateProfileStringW(
                L"walker57", L"rider_debris",
                L"kjb_d2e41da92b7l,kjb_d2699302accl,kjb_d20f4540fefl,kjb_d2c73811f5cl,kjb_d289063bf3fl,kjb_d260d4f41eal",
                rb, 160, ini); // BHKIT57 PMBGM pieces (233_mercc)
            for (int i = 0, j = 0; rb[i] && dc.rdebris_n < 8; ++i) {
                if (rb[i] == L',' || rb[i] == L' ') {
                    if (j) {
                        dc.rdebris[dc.rdebris_n][j] = 0;
                        ++dc.rdebris_n;
                        j = 0;
                    }
                    continue;
                }
                if (j < 16) dc.rdebris[dc.rdebris_n][j++] = char(rb[i] & 0x7f);
                if (!rb[i + 1] && j) {
                    dc.rdebris[dc.rdebris_n][j] = 0;
                    ++dc.rdebris_n;
                }
            }
        }
        dc.rz = num(L"rider_debris_z", 2.4f, 0.f, 6.f);
        dc.rdrop = num(L"rider_debris_drop", 1.f, 0.f, 3.f);
        log("WALKDIE63b v003 config models=%s/%s rider=%s rider_debris=%d life=%u/%u/%u ms", dc.ma[0] ? dc.ma : "-",
            dc.mb[0] ? dc.mb : "-", dc.rider[0] ? dc.rider : "-", dc.rdebris_n, dc.ma_ms, dc.mb_ms, dc.rider_ms);
        dc.debris_ms =
            unsigned(std::clamp(int(GetPrivateProfileIntW(L"walker57", L"death_debris_ms", 900, ini)), 100, 4000));
        wchar_t b[160]{};
        GetPrivateProfileStringW(L"walker57", L"death_debris", L"", b, 160, ini);
        for (int i = 0, j = 0; b[i] && dc.debris_n < 8; ++i) {
            if (b[i] == L',' || b[i] == L' ') {
                if (j) {
                    dc.debris[dc.debris_n][j] = 0;
                    ++dc.debris_n;
                    j = 0;
                }
                continue;
            }
            if (j < 16) dc.debris[dc.debris_n][j++] = char(b[i] & 0x7f);
            if (!b[i + 1] && j) {
                dc.debris[dc.debris_n][j] = 0;
                ++dc.debris_n;
            }
        }
        ds = DieRun{};
        txt(L"fire_sound", L"kja_ws63fire", wfire63);
        log("WALKSND63 config fire_sound=%s (walker bolts; speeder keeps bo_tb_shot)", wfire63[0] ? wfire63 : "-");
        log("WALKDIE63b config scene=%d vfx=%d/%d/%d sounds=%s/%s scream=%s debris=%d life=%u ms", int(dc.on), dc.va,
            dc.vb, dc.vc, dc.s1, dc.s2, dc.scream[0] ? dc.scream : "-", dc.debris_n, dc.debris_ms);
    }
    wk = WalkRun{};
    log("WALKER57J config v003 attacks=%d bolts=%d x %.2f s damage=%d burst_every=%.1f-%.1f s salvo=%d-%d rockets every %.0f-%.0f s direct=%d splash=%d bolts_from=nose_repeater",
        int(wc.on), wc.bolts, double(wc.gap), wc.bolt_damage, double(wc.burst_min), double(wc.burst_max), wc.salvo_lo,
        wc.salvo_hi, double(wc.salvo_min), double(wc.salvo_max), wc.rocket_direct, wc.rocket_splash);
}
// The party takes the hit like the speeder's (kja_srs40_hit; no pilot here = no attacker); anyone else as a blast
// (kja_srs41_blast).
inline void hurt_w(uint32_t victim, int amount) {
    if (!victim || amount <= 0) return;
    amount = std::min(amount, 255);
    const bool party = victim == wk.player || kja_companion_native::member(victim);
    if (kja_cr02_bridge::set_local_raw(victim, 27, amount)) script(party ? "kja_srs40_hit" : "kja_srs41_blast", victim);
}
inline bool opposed(uint32_t a, uint32_t b) {
    return a && b && (nat::is_enemy(a, b) || nat::is_enemy(b, a));
}
inline bool chest(uint32_t id, V& c, V& feet) {
    nat::Facts f{};
    if (!id || !nat::facts(id, f, false) || !f.valid || f.hp <= 0 || !fin(f.feet)) return false;
    feet = f.feet;
    c = add(f.feet, mk(0, 0, 1.1f));
    return true;
}
inline V gun(V feet, V toward, V hook) { // a hook of the walker turned to face `toward` (x right, y nose, z up)
    V d = sub(toward, feet);
    d.z = 0;
    const V f = flat(d) > .2f ? unit(d) : mk(1, 0, 0);
    const V r = mk(f.y, -f.x, 0);
    return add(feet, add(add(mul(r, hook.x), mul(f, hook.y)), mk(0, 0, hook.z)));
}
inline uint32_t pick(uintptr_t body, V at) { // its native attack target, else the player, within range
    V c{}, f{};
    const uint32_t t = body ? kja_cb_native::field<uint32_t>(body, 0x548) : 0u; // native GetAttackTarget
    if (t && t != wk.id && opposed(t, wk.id) && chest(t, c, f) && len(sub(f, at)) <= wc.range_m) return t;
    if (opposed(wk.player, wk.id) && chest(wk.player, c, f) && len(sub(f, at)) <= wc.range_m) return wk.player;
    return 0;
}
inline Shot* free_shot() {
    for (auto& s : wk.shots)
        if (s.kind == K_none) return &s;
    return nullptr;
}
inline void fire_bolt(V at) {
    V c{}, f{};
    if (!chest(wk.target, c, f)) return;
    Shot* s = free_shot();
    if (!s) return;
    const V m = gun(at, f, wc.right); // Every bolt from the nose heavy repeater (blaster bullethook)
    const float sx = float((wk.i * 37) % 7 - 3) * .18f, sz = float((wk.i * 53) % 5 - 2) * .15f;
    const V aim = add(c, mk(sx, -sx, sz));
    *s = Shot{};
    s->kind = K_bolt;
    s->pos = m;
    s->vel = mul(unit(sub(aim, m)), 40.f);
    s->aim = aim;
    s->life = 2.5f;
    s->target = wk.target;
    s->vid = shot_make("bo_tb_bolt", s->pos, s->vel);
    if (wfire63[0]) snd(wfire63, m);
    ++wk.i; // Not the speeder turbolaser
}
inline void fire_rocket(V at,
                        int k) { // k 0 = SPEEDER40's tracking rocket, 1 / 2 = aimed at the target's feet, either side
    V c{}, f{};
    if (!chest(wk.target, c, f)) return;
    Shot* s = free_shot();
    if (!s) return;
    const V m = gun(at, f, wc.pod);
    V to = sub(f, m);
    to.z = 0;
    to = flat(to) > .2f ? unit(to) : mk(1, 0, 0);
    *s = Shot{};
    s->pos = m;
    s->target = wk.target;
    const char* model = wc.rocket;
    if (k == 0) {
        s->kind = K_rocket;
        s->vel = mul(unit(add(mul(to, .6f), mk(0, 0, .8f))), 13.f);
        s->aim = c;
        s->life = 7.f;
        s->track = true;
        s->arm = .42f;
    } else {
        V aim = add(f, mul(mk(-to.y, to.x, 0), (k == 1 ? -1.f : 1.f) * wc.spread_m));
        float gz = 0.f;
        aim.z = ground(wk.id, aim, gz) && std::fabs(gz - f.z) < 3.f ? gz + .05f : f.z + .05f;
        s->kind = K_sweep;
        s->vel = mul(unit(sub(aim, m)), 27.f);
        s->aim = aim;
        s->life = 4.5f;
        model = wc.aimed;
    }
    s->vid = shot_make(model, s->pos, s->vel);
    snd("cb_sh_rocket1", m);
    vfx(1039, m);
}
inline void impact_w(Shot& s, V at, bool direct) {
    shot_kill(s.vid);
    if (s.kind == K_rocket || s.kind == K_sweep) {
        vfx((int(at.x * 3.f + at.y * 5.f) & 1) ? 3010u : 3003u, at);
        static const char* const ex[] = {"mgs_sith_expl1", "mgs_sith_expl2", "mgs_sith_expl3"};
        snd(ex[size_t(std::abs(int(at.x * 7.f + at.y * 3.f))) % 3], at);
        const uint32_t hit = direct ? s.target : 0u;
        if (hit) hurt_w(hit, wc.rocket_direct);
        Near cr[160];
        const int n = creatures(cr, 160);
        int in = 0;
        for (int i = 0; i < n; ++i) {
            const Near& c = cr[i];
            if (c.id == wk.id || c.id == hit || c.hp <= 0 || !opposed(c.id, wk.id))
                continue; // its own mercs are spared
            const float d =
                std::min(len(sub(add(c.feet, mk(0, 0, 1.1f)), at)), len(sub(add(c.feet, mk(0, 0, .3f)), at)));
            if (d < wc.splash_m) {
                int damage = std::max(1, int(float(wc.rocket_splash) * (1.f - .5f * d / wc.splash_m) + .5f));
                if (c.id != wk.player && kja_companion_native::member(c.id))
                    damage = std::min(damage, walker_balance::companion_splash_max);
                hurt_w(c.id, damage);
                ++in;
                if (wc.trace) log("WALKER57J rocket splash victim=%08x damage=%d", c.id, damage);
            }
        }
        if (wc.trace)
            log("WALKER57J rocket blast kind=%s at=%.2f,%.2f,%.2f direct=%08x in_radius=%d radius_m=%.1f",
                s.kind == K_rocket ? "tracking" : "aimed", double(at.x), double(at.y), double(at.z), hit, in,
                double(wc.splash_m));
    } else {
        vfx(4032, at);
        vfx(6001, at);
        snd("cb_ht_hvyblstne", at);
        if (direct && s.target) {
            hurt_w(s.target, wc.bolt_damage);
            if (wc.trace) log("WALKER57J bolt hit victim=%08x damage=%d", s.target, wc.bolt_damage);
        }
    }
    s = Shot{};
}
inline void shots_w(float dt) {
    for (auto& s : wk.shots) {
        if (s.kind == K_none) continue;
        s.life -= dt;
        V tc{}, tf{};
        const bool th = chest(s.target, tc, tf);
        if (s.kind == K_rocket && s.track &&
            th) { // SPEEDER40's seeker: armed after 0.42 s, then it speeds up and turns harder
            s.arm -= dt;
            if (s.arm <= 0.f) {
                const float speed = std::min(22.f, len(s.vel) + 16.f * dt);
                const V cur = unit(s.vel), want = unit(sub(tc, s.pos));
                const float ang = std::acos(std::clamp(dot(cur, want), -1.f, 1.f)),
                            rate = std::min(10.f, cfg.seek_turn + 1.8f * (-s.arm));
                const V mix = lerp(cur, want, ang > 1e-3f ? std::min(1.f, rate * dt / ang) : 1.f);
                s.vel = mul(len(mix) > 1e-4f ? unit(mix) : cur, speed);
            }
        }
        s.pos = add(s.pos, mul(s.vel, dt));
        float gz = 0.f;
        const bool g = ground(wk.id, s.pos, gz);
        if (s.kind != K_sweep && th && len(sub(s.pos, tc)) < (s.kind == K_rocket ? 1.1f : .85f)) {
            impact_w(s, s.pos, true);
            continue;
        }
        if (g && s.pos.z <= gz + .05f && !(s.kind == K_rocket && s.arm > 0.f)) {
            impact_w(s, mk(s.pos.x, s.pos.y, gz + .05f), false);
            continue;
        }
        if (s.kind == K_sweep && dot(sub(s.aim, s.pos), s.vel) < 0.f) {
            impact_w(s, s.aim, false);
            continue;
        }
        if (s.life <= 0.f) {
            if (s.kind == K_rocket || s.kind == K_sweep)
                impact_w(s, s.pos, false);
            else {
                shot_kill(s.vid);
                s = Shot{};
            }
            continue;
        }
        shot_move(s.vid, s.pos, s.vel);
    }
}
inline bool shots_pending() {
    for (const auto& shot : wk.shots)
        if (shot.kind != K_none) return true;
    return false;
}
inline void clear_w() {
    for (auto& s : wk.shots) {
        if (s.kind != K_none) shot_kill(s.vid);
        s = Shot{};
    }
    wk.left = 0;
    wk.salvo_left = 0;
    wk.recover_when_clear = false;
}
inline void recover_w(const char* why) {
    wk.recovery = walker_balance::recovery_s;
    if (wc.trace)
        log("WALKER57J recovery mode=%s why=%s seconds=%.1f", wk.classic ? "classic" : "jka", why, double(wk.recovery));
}
// The walker id for the damage gate, both modes, independent of jka_attacks
inline void ward_track(const kja_cb_k2& cb) {
    auto& rt = kja_enemy::runtime;
    const uint32_t now = GetTickCount();
    const auto world = kja_script::read();
    auto& walker = walker_balance::walker;
    const bool ok = cb.area_id && rt.module[0] && !_stricmp(rt.module, "233tel") && !world.loading && !world.no_world &&
                    !world.fault && !rt.in.loading;
    if (!ok || (walker.id && cb.area_id != walker.area)) {
        walker = {};
        walker_balance::classic_deliveries.clear();
        ward_scan_ms = 0;
    }
    if (!ok || int32_t(now - ward_scan_ms) < 0) return;
    ward_scan_ms = now + 1000;
    if (walker.id) {
        const auto body = nat::creature(walker.id);
        if (body == walker.body && kja_cb_native::hp(body) > 0 &&
            kja_cb_native::field<uint32_t>(body, 0x90) == walker.area)
            return;
        walker = {};
        walker_balance::classic_deliveries.clear();
    }
    Near cr[256];
    const int n = creatures(cr, 256);
    for (int i = 0; i < n; ++i) {
        if (cr[i].id == cb.player_id || cr[i].hp <= 0) continue;
        char tag[32]{};
        kja_companion_native::tag(cr[i].id, tag);
        if (_stricmp(tag, "kja_acpt_walker")) continue;
        const auto body = nat::creature(cr[i].id);
        if (!body || kja_cb_native::field<uint32_t>(body, 0x90) != cb.area_id) continue;
        walker = {cr[i].id, cb.area_id, body};
        install_ward();
        walker_logs = 0;
        log("WALKER57J damage response v007 id=%08x rocket=%.1f ion=2.5 antidroid=3 heavy=2 gate=%d", walker.id,
            double(wc.rocket_mult), int(ward_on));
        break;
    }
}
// (REWORK57 step D, patch_walker57j_v005 docstring): JKA-mode stomp up close.
constexpr float STOMP_LAND_S = 28.f / 30.f, STOMP_END_S = 67.f / 30.f;
inline V stomp_point(const nat::Facts& f,
                     int side) { // landing point: model +Y = (cos yaw, sin yaw), +X = (sin yaw, -cos yaw)
    const float c = std::cos(f.yaw), s = std::sin(f.yaw), lx = side ? -.30f : -.006f, ly = side ? 1.06f : .961f;
    return mk(f.feet.x + s * lx + c * ly, f.feet.y - c * lx + s * ly, f.feet.z);
}
inline void stomp_hurt(uint32_t victim, int amount, bool classic) {
    if (victim && amount > 0 && kja_cr02_bridge::set_local_raw(victim, 27, std::min(amount, 255)))
        script(classic ? "kja_wk57_cstomp" : "kja_wk57_stomp", victim);
} // Classic = Reflex save
inline bool stomp_tick(const nat::Facts& f, uintptr_t body, float dt) {
    if (!wc.stomp) return false;
    if (wk.stomp_t < 0.f) {
        wk.stomp_cd -= dt;
        if (wk.stomp_cd > 0.f || wk.left > 0 || wk.salvo_left > 0 || shots_pending()) return false;
        const float c = std::cos(f.yaw), s = std::sin(f.yaw);
        Near cr[256];
        const int n = creatures(cr, 256);
        uint32_t who = 0;
        float best = wc.stomp_start_m, wx = 0.f;
        for (int i = 0; i < n; ++i) {
            if (cr[i].id == wk.id || cr[i].hp <= 0 || !opposed(cr[i].id, wk.id)) continue;
            V ch{}, ft{};
            if (!chest(cr[i].id, ch, ft) || std::fabs(ft.z - f.feet.z) > 2.f) continue;
            const float dx = ft.x - f.feet.x, dy = ft.y - f.feet.y, ahead = dx * c + dy * s, right = dx * s - dy * c,
                        d = std::sqrt(dx * dx + dy * dy);
            if (ahead < -.3f || d > best) continue;
            best = d;
            who = cr[i].id;
            wx = right;
        }
        if (!who) {
            wk.stomp_cd = .25f;
            return false;
        }
        wk.stomp_side = wx < -.15f ? 1 : 0;             // on its left -> left foot (g0a2)
        if (wk.classic) script("kja_wk57_hold", wk.id); // Classic - the stomp is its action this round
        const uintptr_t cc = body ? nat::client_creature(body) : 0, gob = cc ? nat::gob_of(cc) : 0;
        wk.stomp_played =
            gob && kja_droid_native::play(gob, wk.stomp_side ? "g0a2" : "g0a1", 0, GetTickCount64(), wk.stomp_clip);
        wk.stomp_t = 0.f;
        wk.stomp_hit = false;
        ++wk.stomps;
        log("WALKER57J stomp start mode=%s n=%u foot=%s target=%08x is_player=%d dist=%.1f side=%.1f played=%d",
            wk.classic ? "classic" : "jka", wk.stomps, wk.stomp_side ? "left" : "right", who, int(who == wk.player),
            double(best), double(wx), int(wk.stomp_played));
        return true;
    }
    wk.stomp_t += dt;
    if (!wk.stomp_hit && wk.stomp_t >= STOMP_LAND_S) {
        wk.stomp_hit = true;
        const V at = stomp_point(f, wk.stomp_side);
        Near cr[256];
        const int n = creatures(cr, 256);
        int hits = 0;
        bool player = false;
        for (int i = 0; i < n; ++i) {
            if (cr[i].id == wk.id || cr[i].hp <= 0 || !opposed(cr[i].id, wk.id)) continue;
            V ch{}, ft{};
            if (!chest(cr[i].id, ch, ft) || std::fabs(ft.z - at.z) > 1.5f) continue;
            if (std::hypot(ft.x - at.x, ft.y - at.y) > wc.stomp_radius_m) continue;
            stomp_hurt(cr[i].id, wk.classic ? wc.cstomp_damage : wc.stomp_damage, wk.classic);
            ++hits;
            player = player || cr[i].id == wk.player;
        }
        log("WALKER57J stomp land mode=%s n=%u at=(%.2f,%.2f,%.2f) hits=%d player=%d damage=%d",
            wk.classic ? "classic" : "jka", wk.stomps, double(at.x), double(at.y), double(at.z), hits, int(player),
            wk.classic ? wc.cstomp_damage : wc.stomp_damage);
    }
    if (wk.stomp_t >= STOMP_END_S) {
        wk.stomp_t = -1.f;
        wk.stomp_cd = rnd(wc.stomp_cd_lo, wc.stomp_cd_hi);
        if (wk.classic) script("kja_wk57_resume", wk.id);
        recover_w("stomp");
    }
    return true;
}
// (REWORK57 step E, patch_walker57j_v006 docstring): native AI style + Classic rocket windows.
inline void ai_style(int s, const char* why) {
    script(s == 4 ? "kja_wk57_ai4" : "kja_wk57_ai0", wk.id);
    wk.style = s;
    log("WALKER57J ai_style=%d why=%s id=%08x", s, why, wk.id);
}
inline void classic_rockets(const nat::Facts& f, uintptr_t body, float dt) {
    if (wk.rocket_win >= 0.f) {
        wk.rocket_win -= dt;
        if (wk.rocket_win < 0.f) {
            ai_style(0, "window_end");
            wk.rocket_wait = rnd(wc.salvo_min, wc.salvo_max);
            recover_w("rocket_window");
            log("WALKER57J classic rockets window end next=%.0f s", double(wk.rocket_wait));
        }
        return;
    }
    wk.rocket_wait -= dt;
    if (wk.rocket_wait > 0.f) return;
    if (!pick(body, f.feet)) {
        wk.rocket_wait = 1.f;
        return;
    }
    ai_style(4, "window");
    wk.rocket_win = wc.classic_window_s;
    log("WALKER57J classic rockets window %.0f s (native AI style 4: 1-2 rockets)", double(wc.classic_window_s));
}
// Watcher (1 Hz scan by tag while none, then every frame) + the staged scene once per walker id.
inline bool die_make(const char* m, V p, unsigned ms) { // A standing model with its baked DEFAULT burst
    uint32_t id = 0;
    __try {
        id = vx::make(m, p, mk(1.f, 0.f, 0.f), 1, ms);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        id = 0;
    }
    return id != 0;
}
inline bool die_throw(const char* m, V p, V v, unsigned ms, float drop = -.05f) { // A thrown piece; fly moves it
    uint32_t id = 0;
    __try {
        id = vx::make(m, p, v, 1, ms);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        id = 0;
    }
    if (!id) return false;
    for (auto& q : dp)
        if (!q.vid) {
            q.vid = id;
            q.p = p;
            q.v = v;
            q.life = float(ms) / 1000.f;
            q.floor = ds.feet.z - drop;
            q.rest = false;
            return true;
        }
    return true; // all 16 slots busy: it stays where it spawned
}
inline void die_fly(float dt) {
    for (auto& q : dp) {
        if (!q.vid) continue;
        q.life -= dt;
        if (q.life <= 0.f) {
            q = DiePiece{};
            continue;
        }
        if (q.rest || dt <= 0.f) continue;
        q.v.z -= 9.8f * dt;
        q.p = mk(q.p.x + q.v.x * dt, q.p.y + q.v.y * dt, q.p.z + q.v.z * dt);
        if (q.p.z <= q.floor) {
            q.p.z = q.floor;
            q.rest = true;
        }
        bool gone = false;
        __try {
            if (const auto pr = vx::projectile(q.vid)) {
                vx::position(pr, q.p);
                if (!q.rest) vx::direction(pr, q.v);
            } else
                gone = true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            gone = true;
        }
        if (gone) q = DiePiece{};
    }
}
inline void die_stage(int st) {
    const V f = ds.feet;
    int v_ok = 0, s_ok = 0, thrown = 0, m_ok = 0;
    auto at = [&](float side, float up) {
        return mk(f.x + std::cos(ds.yaw) * side, f.y + std::sin(ds.yaw) * side, f.z + up);
    };
    auto fx = [&](int row, V p) {
        if (row > 0 && vfx(uint32_t(row), p)) ++v_ok;
    };
    auto so = [&](const char* s, V p, float g) {
        if (s[0] && (g < 1.f ? snd_gain(s, p, g) : snd(s, p))) ++s_ok;
    };
    if (st == 0) {
        const V cab = at(0.f, 3.4f);
        fx(dc.va, cab);
        fx(dc.vb, cab);
        fx(dc.vc, cab);
        so(dc.s1, cab, 1.f);
        so(dc.s2, cab, 1.f);
        fx(dc.va, at(1.2f, 1.2f));
        fx(dc.va, at(-1.2f, 1.2f));
        for (int i = 0; i < dc.debris_n; ++i) {
            const float a = ds.yaw + 6.2831853f * (float(i) + rnd(0.f, .6f)) / float(dc.debris_n), sp = rnd(6.f, 14.f);
            const V v = mk(std::cos(a) * sp, std::sin(a) * sp, rnd(3.f, 8.f));
            if (die_throw(dc.debris[i], at(0.f, rnd(2.2f, 3.6f)), v, dc.debris_ms)) ++thrown;
        }
        if (dc.ma[0] && die_make(dc.ma, at(0.f, 0.f), dc.ma_ms)) ++m_ok;
    } // kja_wboom + flown debris
    else if (st == 1) {
        const V cab = at(0.f, 3.4f);
        so(dc.scream, cab, 1.f); // Rider burst + his pieces from the cab
        if (dc.rider[0] && die_make(dc.rider, cab, dc.rider_ms)) ++m_ok;
        for (int i = 0; i < dc.rdebris_n; ++i) {
            const float a = ds.yaw + 6.2831853f * (float(i) + rnd(0.f, .6f)) / float(dc.rdebris_n), sp = rnd(3.f, 7.f);
            if (die_throw(dc.rdebris[i], at(0.f, dc.rz), mk(std::cos(a) * sp, std::sin(a) * sp, rnd(2.f, 5.f)),
                          dc.debris_ms * 2, dc.rdrop))
                ++thrown;
        }
    } else if (st == 2) {
        const V hull = at(0.f, 2.2f);
        fx(dc.vb, hull);
        fx(dc.vc, hull);
        so(dc.s2, hull, 1.f);
        if (dc.mb[0] && die_make(dc.mb, at(0.f, 0.f), dc.mb_ms)) ++m_ok;
    } // kja_wburn wreck fire
    else {
        const V g = at(0.f, .2f);
        fx(dc.va, g);
        so(dc.s1, g, .8f);
    }
    if (ds.lines < 40) {
        ++ds.lines;
        log("WALKDIE63b scene walker=%08x stage=%d vfx_ok=%d sounds_ok=%d debris=%d models=%d at=(%.2f,%.2f,%.2f)",
            ds.fired, st, v_ok, s_ok, thrown, m_ok, double(f.x), double(f.y), double(f.z));
    }
}
inline void die_watch(const kja_cb_k2& cb) {
    if (!dc.on) return;
    auto& rt = kja_enemy::runtime;
    const auto world = kja_script::read();
    if (world.loading || world.no_world || world.fault || rt.in.loading || !rt.module[0] ||
        _stricmp(rt.module, wc.module) || cb.area_id != ds.area) {
        if (cb.area_id != ds.area) {
            const uint32_t keep = ds.lines;
            ds = DieRun{};
            ds.area = cb.area_id;
            ds.lines = keep;
            for (auto& q : dp) q = DiePiece{};
            dp_last = 0;
        }
        return;
    } // Pieces
    const uint64_t now = GetTickCount64();
    {
        const float fdt = dp_last ? std::clamp(float(now - dp_last) / 1000.f, 0.f, .1f) : 0.f;
        dp_last = now;
        die_fly(fdt);
    }
    if (ds.stage >= 0) {
        const uint64_t due[4] = {0, 150, 600, 1400};
        while (ds.stage < 4 && now >= ds.t0 + due[ds.stage]) {
            die_stage(ds.stage);
            ++ds.stage;
        }
        if (ds.stage >= 4) ds.stage = -1;
        return;
    }
    if (!ds.id) {
        if (now < ds.scan) return;
        ds.scan = now + 1000;
        Near cr[256];
        const int n = creatures(cr, 256);
        for (int i = 0; i < n && !ds.id; ++i) {
            if (cr[i].id == cb.player_id || cr[i].hp <= 0 || cr[i].id == ds.fired) continue;
            char t[32]{};
            kja_companion_native::tag(cr[i].id, t);
            if (!_stricmp(t, wc.tag)) ds.id = cr[i].id;
        }
        if (ds.id && ds.lines < 40) {
            ++ds.lines;
            log("WALKDIE63b watch walker=%08x", ds.id);
        }
        return;
    }
    nat::Facts f{};
    if (nat::facts(ds.id, f, false) && f.valid && f.hp > 0 && fin(f.feet)) {
        ds.feet = f.feet;
        ds.yaw = f.yaw;
        return;
    }
    const bool dead = f.valid && f.hp <= 0, seen = !(ds.feet.x == 0.f && ds.feet.y == 0.f && ds.feet.z == 0.f);
    if (!dead || !seen) { // gone without a death (script removal, unreadable) or never seen alive: no scene, scan again
        if (ds.lines < 40) {
            ++ds.lines;
            log("WALKDIE63b drop walker=%08x why=%s", ds.id, !seen ? "never_alive" : "gone_not_dead");
        }
        ds.id = 0;
        ds.feet = V{};
        return;
    }
    ds.fired = ds.id;
    ds.id = 0;
    ds.t0 = now;
    ds.stage = 0;
    if (ds.lines < 40) {
        ++ds.lines;
        log("WALKDIE63b dead walker=%08x hp=%d", ds.fired, f.hp);
    }
    die_stage(0);
    ds.stage = 1;
}
inline void die_watch_safe(const kja_cb_k2& cb) { // no unwinding objects here (__try)
    __try {
        die_watch(cb);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        dc.on = false;
        log("WALKDIE63b fault: scene off for this session");
    }
}
inline void tick(const kja_cb_k2& cb) {
    ward_track(cb);
    die_watch_safe(cb);                              // Before the attack gates (runs in both modes)
    if ((!wc.on && !wc.classic_on) || fault) return; // Classic has its own switch
    auto& rt = kja_enemy::runtime;
    const uint32_t now = GetTickCount();
    float dt = wk.last_ms ? float(now - wk.last_ms) / 1000.f : 0.f;
    wk.last_ms = now;
    dt = std::clamp(dt, 0.f, .1f);
    const auto world = kja_script::read();
    const bool classic = kja::galaxy_travel204::classic355 && kja::galaxy_travel204::classic355();
    const bool here = rt.module[0] && !_stricmp(rt.module, wc.module);
    if (world.loading || world.no_world || world.fault || rt.in.loading || (classic && !wc.classic_on) ||
        (!classic && !wc.on) || !here || cb.area_id != wk.area) { // Classic stays tracked
        if (wk.id) {
            clear_w();
            log("WALKER57J release id=%08x why=%s", wk.id,
                classic                 ? "classic"
                : !here                 ? "module"
                : cb.area_id != wk.area ? "area"
                                        : "loading");
        }
        const uint32_t seed = wk.seed ^ now;
        wk = WalkRun{};
        wk.seed = seed;
        wk.area = cb.area_id;
        wk.last_ms = now;
        return;
    }
    wk.player = cb.player_id;
    if (!wk.id) {
        wk.search -= dt;
        if (wk.search > 0.f) return;
        wk.search = 1.f;
        Near cr[256];
        const int n = creatures(cr, 256);
        for (int i = 0; i < n && !wk.id; ++i) {
            if (cr[i].id == cb.player_id || cr[i].hp <= 0) continue;
            char t[32]{};
            kja_companion_native::tag(cr[i].id, t);
            if (!_stricmp(t, wc.tag)) wk.id = cr[i].id;
        }
        if (!wk.id) return;
        log("WALKER57J found id=%08x area=%08x burst=%d x %.2f s salvo=%d-%d every %.0f-%.0f s range_m=%.0f", wk.id,
            wk.area, wc.bolts, double(wc.gap), wc.salvo_lo, wc.salvo_hi, double(wc.salvo_min), double(wc.salvo_max),
            double(wc.range_m));
    }
    nat::Facts f{};
    if (!nat::facts(wk.id, f, false) || !f.valid || f.hp <= 0 || !fin(f.feet)) {
        log("WALKER57J lost id=%08x why=%s", wk.id, f.valid ? "dead" : "gone");
        clear_w();
        wk.id = 0;
        wk.search = 2.f;
        return;
    }
    { // Pause / menu / dialogue / script scene / no focus freeze its timers and shots (as SPEEDER40)
        const bool frz = rt.in.paused || rt.in.gui || rt.in.scripted || !rt.in.focus;
        if (frz) {
            if (!wk.frozen) {
                wk.frozen = true;
                ++wk.freezes;
                if (wc.trace && wk.freezes <= 20)
                    log("WALKER57J freeze why=%s n=%u",
                        rt.in.paused     ? "pause"
                        : rt.in.gui      ? "gui"
                        : rt.in.scripted ? "scripted"
                                         : "focus",
                        wk.freezes);
            }
            return;
        }
        if (wk.frozen) {
            wk.frozen = false;
            if (wc.trace && wk.freezes <= 20) log("WALKER57J resume n=%u", wk.freezes);
        }
    }
    shots_w(dt);
    if (!opposed(wk.player, wk.id)) return; // still with the neutral mercs
    if (!wk.hostile_seen) {
        wk.hostile_seen = true;
        wk.burst_t = walker_balance::opening_s;
        wk.salvo_t = walker_balance::first_salvo_s;
        wk.stomp_cd = walker_balance::first_stomp_s;
        wk.rocket_wait = walker_balance::first_salvo_s;
        log("WALKER57J hostile id=%08x opening=%.1f first_salvo=%.1f", wk.id, double(wk.burst_t), double(wk.salvo_t));
    }
    const uintptr_t body = nat::creature(wk.id);
    if (classic != wk.classic || wk.style < 0) {
        if (classic != wk.classic) {
            if (wk.stomp_t >= 0.f && wk.classic) script("kja_wk57_resume", wk.id);
            wk.classic = classic;
            wk.stomp_t = -1.f;
            wk.stomp_cd = walker_balance::first_stomp_s;
            wk.rocket_win = -1.f;
            wk.rocket_wait = walker_balance::first_salvo_s;
            wk.burst_t = std::max(wk.burst_t, walker_balance::opening_s);
            wk.salvo_t = std::max(wk.salvo_t, walker_balance::first_salvo_s);
            clear_w();
            walker_balance::classic_deliveries.clear();
            log("WALKER57J v006 mode=%s id=%08x", classic ? "classic" : "jka", wk.id);
        }
        ai_style(0, classic ? "classic" : "jka_host_salvos");
    }
    if (wk.recover_when_clear && !wk.left && !wk.salvo_left) {
        if (!walker_balance::recover_after_projectiles(wk.left, wk.salvo_left, shots_pending())) return;
        wk.recover_when_clear = false;
        recover_w("projectiles_clear");
    }
    if (wk.recovery > 0.f) {
        wk.recovery -= dt;
        return;
    }
    if (classic) {
        // The native gun remains live. Never start a stomp during a rocket window.
        if (wk.stomp_t >= 0.f) {
            stomp_tick(f, body, dt);
            return;
        }
        classic_rockets(f, body, dt);
        if (wk.rocket_win < 0.f && wk.recovery <= 0.f) stomp_tick(f, body, dt);
        return;
    }
    if (stomp_tick(f, body, dt)) return;
    wk.burst_t -= dt;
    wk.salvo_t -= dt;
    if (wk.left > 0) {
        wk.gap_t -= dt;
        if (wk.gap_t <= 0.f) {
            fire_bolt(f.feet);
            wk.gap_t = wc.gap;
            --wk.left;
        }
    } else if (wk.salvo_left > 0) {
        wk.gap_t -= dt;
        if (wk.gap_t <= 0.f) {
            fire_rocket(f.feet, wk.salvo_n - wk.salvo_left);
            wk.gap_t = .45f;
            --wk.salvo_left;
        }
    } else if (wk.salvo_t <= 0.f) {
        if (shots_pending()) return;
        wk.target = pick(body, f.feet);
        wk.salvo_t = wk.target ? rnd(wc.salvo_min, wc.salvo_max) : 1.f;
        if (wk.target) {
            wk.salvo_n = wk.salvo_left =
                std::clamp(int(rnd(float(wc.salvo_lo), float(wc.salvo_hi) + .999f)), wc.salvo_lo, wc.salvo_hi);
            wk.gap_t = 0.f;
            wk.recover_when_clear = true;
            log("WALKER57J salvo target=%08x is_player=%d rockets=%d", wk.target, int(wk.target == wk.player),
                wk.salvo_n);
        }
    } else if (wk.burst_t <= 0.f) {
        wk.target = pick(body, f.feet);
        wk.burst_t = wk.target ? rnd(wc.burst_min, wc.burst_max) : 1.f;
        if (wk.target) {
            wk.left = wc.bolts;
            wk.gap_t = 0.f;
            if (wk.opening_burst) {
                wk.opening_burst = false;
                wk.recover_when_clear = true;
            }
            log("WALKER57J burst target=%08x is_player=%d bolts=%d", wk.target, int(wk.target == wk.player), wc.bolts);
        }
    }
}
} // namespace walker57j

// Scale the native damage payload once. CB01 owns the primary JKA weapon hit before it is encoded.
inline int walker_hit(kja_throw_trace::Apply original, uintptr_t self, uintptr_t object, uintptr_t effect, int loading,
                      uint32_t target, uint32_t creator, uint32_t spell, int* ints, uint32_t n) {
    using namespace walker_balance;
    __try {
        if (!loading && creator && creator != target && ints && n > 17 && ints[14] > 0 &&
            walker.matches(target, kja_cb_native::field<uint32_t>(object, 0x90), object)) {
            const auto key = kja_cb_native::field<uint64_t>(effect, 0);
            const bool wrist = wrist_delivery.matches(key, creator, walker);
            if (wrist) wrist_delivery = {};
            const bool classic = kja::galaxy_travel204::classic355 && kja::galaxy_travel204::classic355();
            const auto weapon = classic && !wrist && spell == 0xffffffffu
                                    ? classic_deliveries.take(key, creator, walker, GetTickCount64())
                                    : Family::ordinary;
            const auto family = effect_family(spell, wrist, weapon);
            float scale = multiplier(family, walker57j::wc.rocket_mult);
            { // x1.5 while a Stun / Droid Stun effect holds the walker (status 4 EffectStun, 3 EffectDroidStun)
                static unsigned stun_logs63 = 0;
                uint16_t st63 = 0;
                if (kja_stun_native::status(object, st63) && (st63 == 3 || st63 == 4)) {
                    scale *= 1.5f;
                    if (stun_logs63 < 60) {
                        ++stun_logs63;
                        log("WALKER57J stunned bonus x1.5 status=%u kind=%s scale=%.2f", unsigned(st63), name(family),
                            double(scale));
                    }
                }
            }
            if (scale > 1.f) {
                const int before = ints[14];
                scale_channels(ints, scale);
                log("WALKER57J hit boosted mode=%s kind=%s creator=%08x spell=%d mask=0x%x total=%d->%d x%.1f",
                    classic ? "classic" : "jka", name(family), creator, int(spell), unsigned(ints[17]), before,
                    ints[14], double(scale));
            } else if (walker_logs < 40 && spell != 0xffffffffu) {
                ++walker_logs;
                log("WALKER57J hit baseline creator=%08x spell=%d mask=0x%x total=%d", creator, int(spell),
                    unsigned(ints[17]), ints[14]);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return pass(original, self, object, effect, loading);
}

inline void tick(const void* cbp) {
    if (!cbp) return;
    alignas(16) unsigned char fp[512];
    _fxsave(fp);
    __try {
        speeder57c::apply();
    } __except (EXCEPTION_EXECUTE_HANDLER) {} // Swap in the Classic / JKA profile on a mode switch
    __try {
        tick_impl(*static_cast<const kja_cb_k2*>(cbp));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        log("SPEEDER40 fault; speeder runtime latched off");
    }
    __try {
        walker57j::tick(*static_cast<const kja_cb_k2*>(cbp));
    } // The walker's JKA attacks, its own latch
    __except (EXCEPTION_EXECUTE_HANDLER) {
        walker57j::fault = true;
        log("WALKER57J fault; walker runtime latched off");
    }
    _fxrstor(fp);
}
struct Wire {
    Wire() { kja_speeder40_state::tick = &tick; }
};
inline Wire wire;
} // namespace kja_speeder40
