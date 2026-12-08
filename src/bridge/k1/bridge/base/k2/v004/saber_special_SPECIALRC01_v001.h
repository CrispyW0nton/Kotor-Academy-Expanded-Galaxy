#pragma once
#include <cwchar>
#include "sabervfx_policy_SABERVFX04_v001.h"
// Game-thread gesture decision; JA alone starts/refuses the kata. Included after TARGET02, THROWNATIVE and CREATURE02
// by the compiled native root.
namespace kja_specialrc {
inline bool enabled = true;
inline float close_m = 3.f;
inline bool native_route() {
    return enabled && kja_throw::rt.mode == KJA_THROW_MODE_NATIVE;
}
struct Pick {
    uint32_t id = KJA_ITEM_NONE;
    float dist = -1.f, radius = 0.f;
    uintptr_t creature = 0;
};
inline Pick pick(const kja_ja_block& j, uint32_t player, uint32_t area) {
    using namespace kja_int03;
    Pick result;
    Native n;
    if (!native(n) || n.pid != player || n.area != area) return result;
    const Aim aim = aim_of(j);
    if (!aim.valid) return result;
    const double fl = std::hypot(double(aim.forward[0]), double(aim.forward[1]));
    if (fl < .001) return result;
    float pr = 0, ph = 0;
    uint32_t tag = 0;
    if (!kja_hb::size(n.player, pr, ph, tag)) return result;
    const auto server_area = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(n.player);
    if (!server_area) return result;
    const auto ids = field<uintptr_t>(server_area, 0x194);
    const auto count = field<int>(server_area, 0x198);
    if (count < 0 || count > 65536 || (!ids && count)) return result;
    // Server area membership, not the UI focus list or selected K2 object.
    for (int i = 0; i < count; ++i) {
        const uint32_t id = field<uint32_t>(ids, 4 * i);
        if (id == player) continue;
        const auto c = kja_cb_native::creature(n.srv, id);
        if (!c || field<uint32_t>(c, 0x90) != area || kja_cb_native::hp(c) <= 0 ||
            !kja_cb_native::is_enemy(n.srv, id, player))
            continue;
        kja_vec3 feet = field<kja_vec3>(c, 0x94);
        if (kja_los::npc_feet) kja_los::npc_feet(id, feet);
        if (!std::isfinite(feet.x) || !std::isfinite(feet.y) || !std::isfinite(feet.z)) continue;
        const double dx = feet.x - j.feet_k2.x, dy = feet.y - j.feet_k2.y, horizontal = std::hypot(dx, dy);
        if (!kja_sabervfx04::facing((dx * aim.forward[0] + dy * aim.forward[1]) / fl, horizontal)) continue;
        float radius = 0, height = 0;
        if (!kja_hb::size(c, radius, height, tag)) continue;
        auto& layer = kja_cr02_bridge::layer;
        const int row = layer.enabled ? layer.match(id) : -1;
        if (row >= 0 && size_t(row) < layer.T.cr.size()) {
            radius = layer.T.cr[size_t(row)].hull_r;
            height = layer.T.cr[size_t(row)].hull_h;
        }
        if (!std::isfinite(radius) || !std::isfinite(height) || radius <= 0 || height <= 0) continue;
        const double dist = kja_sabervfx04::surface_gap(horizontal, pr, radius, j.feet_k2.z, ph, feet.z, height);
        if (dist > close_m ||
            (result.id != KJA_ITEM_NONE && (dist > result.dist || (dist == result.dist && id > result.id))))
            continue;
        const auto object = client_object(n, id);
        if (!object || !visible(n, object)) continue;
        result.id = id;
        result.dist = float(dist);
        result.radius = radius;
        result.creature = c;
    }
    return result;
}

inline Pick safe_pick(const kja_ja_block& j, uint32_t player, uint32_t area, bool& fault) {
    __try {
        return pick(j, player, area);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        return {};
    }
}
inline void report(const Pick& p, const char* decision, const char* move, const char* reason) {
    log("SPECIALRC01 rmb v002 dist=%.3f target=%08x nearest=%08x decision=%s move=%s reason=%s radius_m=%.3f",
        double(p.dist), p.id, p.id, decision, move, reason, double(p.radius));
}
struct Context {
    uint32_t player, area, revision, right, left, epoch;
    bool matches(const Context& other) const {
        return player == other.player && area == other.area && revision == other.revision && right == other.right &&
               left == other.left && epoch == other.epoch;
    }
};
enum class Route { idle, close, held_throw, tap_throw, raw, cancelled };
struct Gesture {
    Route route = Route::idle;
    bool alt_was = false, attack_was = false, pad_was = false;
    bool pad = false, attempted = false, swallow_attack = false;
    Context context{};
    Pick target{};
};
inline Gesture gesture;
inline uint32_t sent_seq = 0;
inline Context sent_context{};
inline kja_hud02::Key hud_choose(const kja_ja_block&) {
    const Pick& p = gesture.target;
    kja_target02::shown = {};
    if (p.id != KJA_ITEM_NONE) {
        auto& shown = kja_target02::shown;
        shown.id = p.id;
        shown.kind = kja_int03::Kind::creature;
        shown.hostile = true;
        shown.dist = p.dist;
        shown.source = kja_int03::Source::aim;
    }
    return {p.id, kja_target02::epoch};
}
inline char notice[128]{};
inline uint64_t notice_until = 0;
inline kja_int03_hud::Overlay notice_previous = nullptr;
inline bool notice_hooked = false;
inline void show_reason(const char* why) {
    strncpy_s(notice, why, _TRUNCATE);
    notice_until = GetTickCount64() + 2500;
}
inline void notice_draw(uintptr_t mi, float dt) {
    if (notice_previous) notice_previous(mi, dt);
    __try {
        if (!notice[0] || GetTickCount64() >= notice_until || host.paused || host.gui || !control.active) return;
        int w = 0, h = 0;
        if (!kja_int03_hud::native_gui_size(w, h)) return;
        const float rgb[3] = {1, .72f, .28f};
        kja_int03_hud::notice(notice, rgb, 1, w, h);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        notice[0] = 0;
        notice_until = 0;
    }
}
// The bare-hand controls, shown when the player first stands bare-handed in a fight (four times a session at most).
inline int hint355_on = 1, hint355_shown = 0;
inline uint64_t hint355_until = 0, hint355_last = 0;
inline kja_int03_hud::Overlay hint355_previous = nullptr;
inline bool hint355_hooked = false;
inline void hint355_draw(uintptr_t mi, float dt) {
    if (hint355_previous) hint355_previous(mi, dt);
    __try {
        const uint64_t now = GetTickCount64();
        if (now >= hint355_until || host.paused || host.gui || !control.active) return;
        int w = 0, h = 0;
        if (!kja_int03_hud::native_gui_size(w, h)) return;
        const float rgb[3] = {1, .82f, .42f};
        const float a = now + 800 < hint355_until ? 1.f : float(hint355_until - now) / 800.f;
        kja_int03_hud::notice("Unarmed: hold right click and press left click for a special move", rgb, a, w, h);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        hint355_until = 0;
    }
}
inline void hint355(bool bare, bool was) {
    if (!hint355_on || !bare || was || hint355_shown >= 4) return;
    const uint64_t now = GetTickCount64();
    if (hint355_last && now - hint355_last < 90000) return;
    if (!hint355_hooked) {
        hint355_previous = kja_hud02::runtime.overlay;
        kja_hud02::runtime.overlay = hint355_draw;
        hint355_hooked = true;
    }
    hint355_last = now;
    hint355_until = now + 8000;
    ++hint355_shown;
    log("UNARMSPEC355 hint shown=%d", hint355_shown);
}
inline void throw_result(uint32_t id, float dist, bool accepted, const char* reason) {
    if (!native_route()) return;
    const char* code = accepted ? "native_cast_accepted"
                                : (strstr(reason, "not known")                                   ? "power_unknown"
                                   : strstr(reason, "Force points") || strstr(reason, "FP cost") ? "insufficient_force"
                                   : strstr(reason, "no hostile") ? "no_target_position_route_unqualified"
                                                                  : "native_refused");
    log("SPECIALRC01 rmb v002 dist=%.3f target=%08x nearest=%08x decision=%s move=none reason=%s native_reason=\"%s\"",
        double(dist), id, KJA_ITEM_NONE, accepted ? "throw" : "refused", code, reason);
    if (!accepted) show_reason(reason);
}

inline void configure(const wchar_t* ini) {
    enabled = GetPrivateProfileIntW(L"kja", L"saber_special_on_close", 1, ini) != 0;
    wchar_t value[64]{};
    GetPrivateProfileStringW(L"kja", L"saber_special_close_m", L"3", value, 64, ini);
    wchar_t* end = nullptr;
    const double parsed = wcstod(value, &end);
    close_m = end != value && !*end && std::isfinite(parsed) ? float(std::clamp(parsed, .5, 10.)) : 3.f;
    kja_target02::special_choose = hud_choose;
    kja_throw::rt.on_result = throw_result;
    if (!notice_hooked) {
        notice_previous = kja_hud02::runtime.overlay;
        kja_hud02::runtime.overlay = notice_draw;
        notice_hooked = true;
    }
    log("SPECIALRC01 config v002 enabled=%d close_m=%.3f cone_deg=120 distance=surface nearest=server_area notice_ms=2500",
        int(enabled), double(close_m));
}

// The initiating alternate press owns the range decision. A later attack can only spend the reserved close gesture.
// Recheck the same actor's life and identity.
inline bool live_target(const Context& context, const Pick& p) {
    using namespace kja_int03;
    __try {
        Native n;
        if (!native(n) || n.pid != context.player || n.area != context.area) return false;
        const auto c = kja_cb_native::creature(n.srv, p.id);
        return c && c == p.creature && field<uint32_t>(c, 0x90) == context.area && kja_cb_native::hp(c) > 0 &&
               kja_cb_native::is_enemy(n.srv, p.id, context.player);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct Result {
    bool mask_alt = false, mask_attack = false, guard = false;
    bool held = false, start_held = false, tap = false, tap_release = false, request = false;
};
inline Result tick(kja_k2_block& out, const kja_ja_block& j, const Context& context, bool managed_alt, bool eligible,
                   bool held_route, bool busy, bool command_free, bool alt, bool attack, bool routed_alt,
                   bool routed_attack, bool pad_guard, uint64_t now) {
    auto& g = gesture;
    const bool alt_edge = alt && !g.alt_was, attack_edge = attack && !g.attack_was;
    const bool pad_edge = pad_guard && !g.pad_was;
    g.alt_was = alt;
    g.attack_was = attack;
    g.pad_was = pad_guard;
    if (!attack) g.swallow_attack = false;
    if (!eligible) {
        notice[0] = 0;
        notice_until = 0;
    }

    Result result;
    if (g.route != Route::idle && !(g.pad ? pad_guard : alt)) {
        result.tap_release = g.route == Route::tap_throw && eligible && managed_alt && g.context.matches(context);
        g.route = Route::idle;
    }
    if (g.route != Route::idle &&
        (!eligible || !managed_alt || !g.context.matches(context) || (!g.pad && !routed_alt))) {
        if (g.route == Route::close && !g.attempted) report(g.target, "refused", "none", "context_changed");
        g.route = Route::cancelled;
    }

    bool begin = false;
    if (g.route == Route::idle && managed_alt && eligible && (alt_edge || pad_edge)) {
        g.context = context;
        g.pad = !alt_edge;
        g.attempted = false;
        g.target = {};
        if (!g.pad && !routed_alt)
            g.route = Route::cancelled;
        else {
            bool fault = false;
            if (enabled) g.target = safe_pick(j, context.player, context.area, fault);
            if (fault) {
                g.route = Route::cancelled;
                report(g.target, "refused", "none", "target_fault");
            } else if (g.target.id != KJA_ITEM_NONE) {
                g.route = Route::close;
                begin = true;
                report(g.target, "close", "none", "alt_pressed");
            } else if (!g.pad) {
                if (!enabled && routed_attack)
                    g.route = Route::raw; // existing option-off chord
                else {
                    g.route = held_route ? Route::held_throw : Route::tap_throw;
                    result.start_held = held_route;
                }
            }
        }
    }

    kja_target02::special_aim = g.route == Route::close;
    if (g.route == Route::close) {
        if (!g.attempted && routed_attack && attack && (begin || attack_edge)) {
            g.attempted = true;
            g.swallow_attack = true;
            if (busy || !command_free || !live_target(context, g.target)) {
                report(g.target, "refused", "none",
                       busy            ? "native_cast_busy"
                       : !command_free ? "command_busy"
                                       : "target_changed");
            } else {
                out.command = KJA_CMD_EXEC;
                sprintf_s(out.command_text, "SPECIALRC01 %x %x %u %x %.4f %x %x %llu", context.player, context.area,
                          context.revision, g.target.id, double(g.target.dist), context.right, context.left,
                          static_cast<unsigned long long>(now));
                result.request = true;
                report(g.target, "request", "JKA_chord", "attack_pressed");
            }
        }
        // The mapped manual-guard key remains independent. Supply the same native guard action for a solitary close alt
        // until the chord consumes it.
        result.guard = !g.pad && (!g.attempted || !attack);
        if (g.attempted && attack) g.swallow_attack = true;
    }
    result.held = g.route == Route::held_throw;
    result.tap = g.route == Route::tap_throw;
    result.mask_alt = alt && (g.route == Route::close || result.held || result.tap || g.route == Route::cancelled ||
                              (managed_alt && g.route != Route::raw));
    result.mask_attack = g.swallow_attack;
    return result;
}
}
