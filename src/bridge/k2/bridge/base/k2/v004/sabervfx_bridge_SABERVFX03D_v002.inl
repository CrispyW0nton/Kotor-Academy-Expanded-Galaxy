// Included after SABERVFX02 and before SABERVFX01 in the compiled x86 root.
#include "sabervfx_policy_SABERVFX03D_v001.h"
namespace sabervfx01 {
bool live();
void disc(kja_fpmuzzle::V, kja_fpmuzzle::V, kja_fpmuzzle::V, double, float, float, float, float);
}
namespace clash13m {
void parry(kja_vec3, uint32_t, unsigned);
void deflect_verified(kja_vec3);
float sprite_gain(bool clash);
}
namespace sabervfx03d {
using V = kja_fpmuzzle::V;
using namespace kja_sabervfx03d;
bool light = true, grains = false;
float gain = 1, grain_gain = 1;
struct Flash {
    uint64_t born = 0;
    V point{};
    unsigned family = 0;
    float k = 1;
};
Flash flashes[light_capacity]{};
unsigned next = 0;
uint64_t barrier = 0, last_light = 0, last_grain = 0, last_stock = 0, last_log[2][8]{};
uint32_t last_sequence = 0;
unsigned light_count = 0, grain_count = 0;
void clear(uint64_t cutoff) {
    for (auto& f : flashes) f = {};
    next = 0;
    barrier = cutoff;
    last_light = last_grain = last_stock = 0;
    last_sequence = 0;
}
bool active() {
    return sabervfx01::live() && GetCurrentThreadId() == game_thread;
}
bool diagnostic(unsigned effect, unsigned family, uint64_t now) {
    auto& previous = last_log[effect][family];
    if (!spaced(previous, now, 250)) return false;
    previous = now;
    return true;
}
bool source_color(uint32_t source, unsigned hand, unsigned& color) {
    if (hand > 1) return false;
    if (source == polled_equipment.player_id) {
        const auto& w = hand ? polled_equipment.left : polled_equipment.right;
        if (!kja_vfx_saber(w.weapon_class)) return false;
        color = w.color;
        return true;
    }
    const int i = kja_enemy::runtime.owner.find_owning(source);
    if (i < 0) return false;
    const auto& grant = kja_enemy::runtime.slot[i].grant;
    if (!kja_enemy02::valid(grant)) return false;
    const auto& w = hand ? grant.left : grant.right;
    if (!kja_vfx_saber(w.weapon_class)) return false;
    color = w.color;
    return true;
}
void flash(V point, unsigned color, const char* contact, unsigned sequence, float k = 1) {
    if (!light || gain <= 0 || !active() || !kja_fpmuzzle::finite(point)) return;
    const auto now = GetTickCount64();
    // Time-based budget, not a native light pool: ceil(80/4)=20 ms.
    if (!spaced(last_light, now, light_spacing_ms)) return;
    // Coalesce the two owners / native + JA observers of one intersection.
    for (const auto& f : flashes)
        if (f.born && now >= f.born && now - f.born < 50 && kja_fpmuzzle::length(f.point - point) < .15) return;
    last_light = now;
    const unsigned fam = family(KJA_COLOR_ENUM(color));
    flashes[next++ % light_capacity] = {now, point, fam, k};
    ++light_count;
    if (diagnostic(0, fam, now))
        log("SABERVFX03D event kind=light family=%s route=sprite contact=%s seq=%u life_ms=80 alive_cap=4 total=%u",
            families[fam], contact, sequence, light_count);
}
// Runs only after FX01 classified a real K2 defense outcome. Native callbacks remain owned by FX01; this callback
// copies values into our fixed sprite array.
void defense(kja_vec3 point, uint32_t defender, unsigned color, unsigned kind) {
    (void)defender;
    flash(kja_fpmuzzle::vec(point), color, kind == 1 ? "clash" : "deflect", 0, clash13m::sprite_gain(kind == 1));
    if (kind == 1)
        clash13m::parry(point, defender, color);
    else if (kind == 2)
        clash13m::deflect_verified(point); // 13m: K2 verdicts only
}
bool play(const char* cue, kja_vec3 at) {
    __try {
        return kja_vfx_native::sound_gain(cue, at, 15, grain_gain);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        grains = false;
        return false;
    }
}
bool event(const kja_vfx_event& e, const kja_loadout& player) {
    if (!tagged(e.reserved2)) return false; // Consume even with both switches off.
    const auto qpc = kja::now(), freq = kja::frequency();
    if (!active() || e.qpc <= barrier || e.qpc > qpc || !freq || double(qpc - e.qpc) * 1000 / freq > 100 ||
        e.kind != KJA_VFX_SWING || e.sequence == last_sequence)
        return true;
    kja_loadout gear = player;
    uintptr_t cc = 0;
    if (e.owner != player.player_id && (!vfx01.npc_source || !vfx01.npc_source(e.owner, e.revision, gear, cc)))
        return true;
    const auto& w = (e.flags & KJA_VFX_LEFT) ? gear.left : gear.right;
    if (e.revision != gear.revision || e.item_id != w.object_id || e.base_item != w.base_item ||
        e.weapon_class != w.weapon_class || !kja_vfx_saber(w.weapon_class))
        return true;
    last_sequence = e.sequence;
    const unsigned kind = e.reserved2 & 255u;
    if (kind == clash || kind == deflect) {
        flash(kja_fpmuzzle::vec(e.position), w.color, kind == clash ? "clash" : "deflect", e.sequence,
              clash13m::sprite_gain(kind == clash));
        return true;
    }
    if (e.owner != player.player_id) return true;
    if (kind == stock) {
        last_stock = e.qpc;
        return true;
    }
    if ((kind != slow && kind != fast) || !grains || grain_gain <= 0) return true;
    const auto now = GetTickCount64();
    const double stock_age = last_stock && qpc >= last_stock ? double(qpc - last_stock) * 1000 / freq : 1e9;
    const bool suppressed = stock_age <= 120 || !stock_clear(int(e.endpoint.x));
    if (suppressed || !spaced(last_grain, now, 180)) return true;
    // Both are existing retail one-shot saber swing resrefs, never new audio.
    const char* cue = kind == fast ? "cb_ls_swingshrt2" : "cb_ls_swingshrt1";
    last_grain = now;
    const bool ok = play(cue, e.position);
    grain_count += ok;
    if (diagnostic(1, kind == fast ? 1 : 0, now))
        log("SABERVFX03D event kind=grain family=%s cue=%s speed_mps=%.3f stock_age_ms=%.0f seq=%u played=%d total=%u",
            kind == fast ? "fast" : "slow", cue, double(e.velocity.x), double(e.endpoint.x), e.sequence, int(ok),
            grain_count);
    return true;
}
void draw(const kja_fpmuzzle::Camera& camera, uint64_t now) {
    if (!light || gain <= 0) return;
    auto unit = [](V v) {
        const double len = kja_fpmuzzle::length(v);
        return len > .001 ? v * (1 / len) : V{0, 0, 1};
    };
    auto cross = [](V a, V b) { return V{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; };
    const V right = unit(cross(camera.forward, {0, 0, 1})), up = unit(cross(right, camera.forward));
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (auto& f : flashes) {
        if (!f.born) continue;
        if (now < f.born || now - f.born >= light_life_ms) {
            f = {};
            continue;
        }
        const float alpha = float(1. - double(now - f.born) / light_life_ms);
        const auto& color = rgb[f.family];
        sabervfx01::disc(f.point, right, up, .38 * gain * f.k, color[0], color[1], color[2], alpha * .65f);
        sabervfx01::disc(f.point, right, up, .12 * gain * f.k, color[0], color[1], color[2], alpha);
    }
}
void configure(const wchar_t* ini) {
    light = GetPrivateProfileIntW(L"kja", L"sabervfx03_light", 1, ini) != 0;
    grains = GetPrivateProfileIntW(L"kja", L"sabervfx03_grains", 0, ini) != 0;
    wchar_t value[48]{};
    GetPrivateProfileStringW(L"kja", L"sabervfx03_light_gain", L"1", value, 48, ini);
    const double g = wcstod(value, nullptr);
    gain = std::isfinite(g) ? float(std::clamp(g, 0., 2.)) : 0;
    GetPrivateProfileStringW(L"kja", L"sabervfx03_grains_gain", L"1", value, 48, ini);
    const double gg = wcstod(value, nullptr);
    grain_gain = std::isfinite(gg) ? float(std::clamp(gg, 0., 2.)) : 0;
    clear(kja::now());
    kja_fb::runtime.saber_contact = defense;
    log("SABERVFX03D config v001 light=%d light_route=sprite grains=%d true_light=0 reason=model_native_lifetime_release_unproven gain=%.2f grain_gain=%.2f grain_default=off_voice_stop_unproven",
        int(light), int(grains), gain, grain_gain);
}
}
