// HUD02 retail adapter. Included after log and hud_action_mode_HUD02_v001.h. No new .text detours. Exact EXE is checked
// by the bridge before initialize. Every engine pointer is frame-local. All entry points are game-thread/SEH gated.
#pragma once
#include "hud_target_core_HUD02_v001.h"
#include "pick_view_CAM03_v001.h" // 3P picks from the K2-match camera along the aim
#include "first_person_hud_FPV01_v003.h"
#include "target_INPUT02b_v001.h"
namespace kja_hud02 {
static_assert(sizeof(uintptr_t) == 4, "HUD02 retail GUI ABI is x86 only");
constexpr uintptr_t vt_main = 0x0099dcc4, vt_label = 0x009878bc, vt_progress = 0x00987bb4;
constexpr unsigned kept_offsets[4] = {0x19c4, 0x187c, 0x1734, 0x1b0c};
using Render = void(__thiscall*)(uintptr_t, float);
using Extent = void(__thiscall*)(uintptr_t, const Rect*);
using Select = void(__thiscall*)(uintptr_t, uint32_t, int);
using Forward = void(__thiscall*)(uintptr_t, uintptr_t, int);
using Convert = uint32_t(__thiscall*)(uintptr_t, uint32_t);
using Lookup = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
using Current = uintptr_t(__thiscall*)(uintptr_t);
using Project = uint8_t(__thiscall*)(uintptr_t, kja_vec3*);
using Visible = bool(__thiscall*)(uintptr_t, uintptr_t);
template <class T> inline T& field(uintptr_t p, unsigned off) {
    return *reinterpret_cast<T*>(p + off);
}
struct Tables {
    uintptr_t main[29]{}, hit[2][41]{}, hidden[2][41]{};
    uintptr_t main_copy() { return reinterpret_cast<uintptr_t>(&main[1]); }
    uintptr_t hit_copy(unsigned i) { return reinterpret_cast<uintptr_t>(&hit[i][1]); }
    uintptr_t hidden_copy(unsigned i) { return reinterpret_cast<uintptr_t>(&hidden[i][1]); }
};
struct Runtime {
    bool enabled = false, compact = true, active = false, built = false, disabled = false, top = false;
    int top_y = 78, top_right = 240;
    float combat_m = 12.f;
    DWORD tid = 0;
    unsigned faults = 0, changes = 0, reasserts = 0, draws = 0, hover_clears = 0;
    uint32_t player = none, area = none, epoch = 0;
    uint64_t qpc = 0;
    Key target{};
    Picker picker;
    Tables tables;
    Key shown{}, shown_last{}; // What the bar shows = the target, else the enemy being fought (display only)
    void (*post_native)(uintptr_t, float) = nullptr; // Completed native HUD, before the visible overlay chain
    void (*overlay)(uintptr_t, float) = nullptr;
    bool (*borhek_target)(uint32_t) = nullptr; // BORHEK_GP1110 exact live profile, never faction spoofing
    bool (*boundary)() = nullptr;              // read-only fresh pause/script/ownership guard
    bool (*suppress)() = nullptr;              // MDCAM13S1 photo gate; no persistent native visibility writes
    // First-person underlay drawn immediately BEFORE render_hud, so the native feedback, the HUD04 subset and the
    // overlay chain stay on top. A fault clears it.
    void (*underlay)(uintptr_t, float) = nullptr;
};
inline Runtime runtime;
static void __fastcall main_render(uintptr_t self, void*, float dt);
static void __fastcall hidden_render(void*, void*, float) {}
static void* __fastcall no_hit(void*, void*, int, int) {
    return nullptr;
}

// Used with owned synthetic tables by offline tests. Retains every other slot/COL.
inline bool make_tables(Tables& t, const uintptr_t* main, const uintptr_t* label, const uintptr_t* progress) {
    if (main[14] != 0x0074b3f0 || label[15] != 0x00419880 || progress[15] != 0x0041bb20 || label[18] != 0x00418d20 ||
        progress[18] != 0x00418d20)
        return false;
    memcpy(t.main, main, sizeof(t.main));
    memcpy(t.hit[0], label, sizeof(t.hit[0]));
    memcpy(t.hit[1], progress, sizeof(t.hit[1]));
    memcpy(t.hidden, t.hit, sizeof(t.hidden));
    t.main[14] = reinterpret_cast<uintptr_t>(&main_render);
    for (unsigned i = 0; i < 2; ++i) {
        t.hit[i][18] = reinterpret_cast<uintptr_t>(&no_hit);
        t.hidden[i][15] = reinterpret_cast<uintptr_t>(&hidden_render);
        t.hidden[i][18] = reinterpret_cast<uintptr_t>(&no_hit);
    }
    return true;
}
inline void fault(const char* where) {
    (void)where; // logging is optional in standalone fixtures
    runtime.disabled = true;
    runtime.active = false;
    runtime.target = {};
    runtime.shown = {};
    runtime.picker.reset();
    ++runtime.faults;
    KJA_HUD_LOG("HUD02 fault=%u where=%s disabled=1", runtime.faults, where);
}
inline bool build() {
    if (runtime.built) return true;
    __try {
        runtime.built =
            make_tables(runtime.tables, reinterpret_cast<uintptr_t*>(vt_main - 4),
                        reinterpret_cast<uintptr_t*>(vt_label - 4), reinterpret_cast<uintptr_t*>(vt_progress - 4));
        if (!runtime.built) {
            runtime.disabled = true;
            KJA_HUD_LOG("HUD02 retail vtable mismatch; disabled=1");
        } else
            kja_hud::additional_main_vt = runtime.tables.main_copy();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault("build");
    }
    return runtime.built;
}
// No snapshot or cached object pointer: restore only exact bridge-owned copies. Unexpected control classes disable
// adoption as a unit; other mods are preserved.
inline bool apply_at(uintptr_t mi, bool on) {
    auto& t = runtime.tables;
    if (on) {
        if (field<uintptr_t>(mi, 0) != vt_main && field<uintptr_t>(mi, 0) != t.main_copy()) return false;
        for (unsigned i = 0; i < 4; ++i) {
            const unsigned c = i == 3 ? 1 : 0;
            const auto cur = field<uintptr_t>(mi, kept_offsets[i]);
            const uintptr_t expected = i >= 2 ? t.hit_copy(c) : vt_label;
            if (cur != (c ? vt_progress : vt_label) && cur != expected) return false;
        }
        field<uintptr_t>(mi, 0) = t.main_copy();
        field<uintptr_t>(mi, 0x1734) = t.hit_copy(0);
        field<uintptr_t>(mi, 0x1b0c) = t.hit_copy(1);
    } else {
        if (field<uintptr_t>(mi, 0) == t.main_copy()) field<uintptr_t>(mi, 0) = vt_main;
        for (unsigned i = 0; i < 4; ++i) {
            const unsigned c = i == 3 ? 1 : 0;
            auto& cur = field<uintptr_t>(mi, kept_offsets[i]);
            if (cur == t.hit_copy(c) || cur == t.hidden_copy(c)) cur = c ? vt_progress : vt_label;
        }
    }
    return true;
}
inline uintptr_t client() {
    const auto app = field<uintptr_t>(0x00a1b4a4, 0);
    return app ? field<uintptr_t>(app, 4) : 0;
}
inline uint32_t client_id(uintptr_t cl, uint32_t id) {
    return reinterpret_cast<Convert>(0x0073fec0)(cl, id);
}
inline uintptr_t client_creature(uintptr_t cl, uint32_t id) {
    return reinterpret_cast<Lookup>(0x0073f550)(cl, client_id(cl, id));
}
inline bool context(uintptr_t srv) {
    if (!srv || reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x0051c8f0)(srv) != runtime.player) return false;
    const auto pc = kja_cb_native::creature(srv, runtime.player);
    return pc && field<uint32_t>(pc, 0x90) == runtime.area && kja_cb_native::hp(pc) > 0;
}
inline bool hostile(uintptr_t srv, uint32_t id) {
    const auto npc = kja_cb_native::creature(srv, id);
    return npc && field<uint32_t>(npc, 0x90) == runtime.area && kja_cb_native::hp(npc) > 0 &&
           kja_cb_native::is_enemy(srv, id, runtime.player);
}
inline bool visible(uintptr_t cl, uintptr_t cc) {
    const auto pc = reinterpret_cast<Current>(0x0073f450)(cl);
    return pc && cc && reinterpret_cast<Visible>(0x00778510)(pc, cc);
}
inline bool fresh() {
    return runtime.active && !runtime.disabled && runtime.qpc &&
           kja_cb::fresh(runtime.qpc, kja_cb::now(), kja_cb::frequency()) && runtime.boundary && runtime.boundary();
}
// Native client selection AND native HUD forwarding. IDs in CB01 are SERVER IDs.
// 0073fec0/00798160 supplies the client high bit, preserving OBJECT_INVALID.
// Returning to Classic never writes a remembered ID over a new native choice.
inline bool select_now(uintptr_t mi) {
    const auto srv = kja_cb_native::server(), cl = client();
    if (!cl || !context(srv)) return false;
    uintptr_t cc = 0;
    uint32_t cid = none;
    if (runtime.target.id != none) {
        cc = kja_target02::active ? kja_target02::resolve(cl, runtime.target.id)
                                  : (hostile(srv, runtime.target.id) ? client_creature(cl, runtime.target.id) : 0);
        if (!cc || !visible(cl, cc)) {
            if (runtime.shown == runtime.target) runtime.shown = {};
            runtime.target = {};
            runtime.picker.reset();
        } else
            cid = field<uint32_t>(cc, 4);
    }
    if (cid == none &&
        runtime.shown.id != none) { // Nothing aimed at; bind the native name / health to the enemy being fought
        cc = hostile(srv, runtime.shown.id) ? client_creature(cl, runtime.shown.id) : 0;
        if (!cc || !visible(cl, cc)) {
            runtime.shown = {};
            cc = 0;
        } else
            cid = field<uint32_t>(cc, 4);
    }
    const auto internal = field<uintptr_t>(cl, 4);
    if (!internal) return false;
    // Mouse path 007b3ca0 -> 007a0530; public wrapper 00740640, ret 8.
    if (field<uint32_t>(internal, 0x2b4) != cid) {
        reinterpret_cast<Select>(0x00740640)(cl, cid, 0);
        ++runtime.reasserts;
    }
    // Mouse/Tab refresh: 00796b50 -> 007ce710 -> 0074cfb0 -> main+68.
    if (field<uint32_t>(mi, 0x68) != cid) reinterpret_cast<Forward>(0x007401f0)(cl, cc, 0);
    if (field<uint32_t>(mi, 0x68) != cid) return false;
    // A cursor hit in the preceding Classic frame sets a 0.5 s hold. Reset only while Action owns these hit tests; next
    // native hit test resumes normally.
    if ((field<uint32_t>(mi, 0x1c78) & 2) || field<float>(mi, 0x1c6c) > 0) ++runtime.hover_clears;
    field<uint32_t>(mi, 0x1c78) &= ~2u;
    field<float>(mi, 0x1c6c) = 0.f;
    return true;
}
inline void set_extent(uintptr_t gui_control, const Rect& rect) {
    reinterpret_cast<Extent>(field<uintptr_t>(field<uintptr_t>(gui_control, 0), 4))(gui_control, &rect);
}
inline void draw_at(uintptr_t mi, float dt, const Layout& l, Render draw) {
    if (!l.shown) return;
    Rect old_panel = field<Rect>(mi, 0x1714), old[4]{};
    for (unsigned i = 0; i < 4; ++i) old[i] = field<Rect>(mi, kept_offsets[i] + 4);
    // CSWGuiProgressBar+E4 is its embedded PROGRESS border. Border RGB +28 goes to every textured fill/corner draw in
    // 00415300. Never retain this tint.
    const uintptr_t rgb = mi + 0x1b0c + 0xe4 + 0x28;
    const kja_vec3 old_rgb = field<kja_vec3>(rgb, 0);
    unsigned changed = 0;
    __try {
        field<Rect>(mi, 0x1714) = l.panel;
        for (unsigned i = 0; i < 4; ++i) {
            ++changed;
            set_extent(mi + kept_offsets[i], (i == 0 || i == 3) ? l.bar : l.name);
        }
        field<kja_vec3>(rgb, 0) = {1.f, .20f, .12f}; // all HUD02 targets are native-confirmed hostiles
        draw(mi + 0xcc, dt);
        ++runtime.draws;
    } __finally {
        field<kja_vec3>(rgb, 0) = old_rgb;
        field<Rect>(mi, 0x1714) = old_panel;
        for (unsigned i = 0; i < changed; ++i) set_extent(mi + kept_offsets[i], old[i]);
    }
}
inline void draw_compact(uintptr_t mi, float dt) {
    const Key shown = runtime.target.id != none ? runtime.target : runtime.shown;
    if (shown.id == none || !hostile(kja_cb_native::server(), shown.id) || !(field<uint32_t>(mi, 0x1c78) & 1)) return;
    const auto cl = client();
    if (!cl) return;
    const auto cc = client_creature(cl, shown.id);
    if (!cc) return;
    const auto manager = reinterpret_cast<Current>(0x0073fea0)(cl);
    if (!manager) return;
    const int sw = field<int16_t>(manager, 0x6c), sh = field<int16_t>(manager, 0x6e);
    kja_vec3 head{};
    // Native creature projection uses actual camera and feet +1.75 (2 for Wookiees). Never drop the box; off-screen
    // head = clamped, no projection (or hud02_top=1) = fixed top place.
    const bool projected = !runtime.top && reinterpret_cast<Project>(0x0077e970)(cc, &head) == 1;
    const Layout l =
        layout_always(projected, head.x, head.y, sw, sh, field<int>(mi, 0x1744), runtime.top_y, runtime.top_right);
    draw_at(mi, dt, l, reinterpret_cast<Render>(0x00743280));
}
inline void render_suppressed(uintptr_t mi, float dt, Render draw) {
    // Suppress the four original draws for this invocation only; K2 still refreshes their text/HP. Then draw those same
    // native controls in the compact rect. Persistent name/health copies alter HitTest only.
    uintptr_t saved[4]{};
    unsigned changed = 0;
    __try {
        for (unsigned i = 0; i < 4; ++i) {
            saved[i] = field<uintptr_t>(mi, kept_offsets[i]);
            field<uintptr_t>(mi, kept_offsets[i]) = runtime.tables.hidden_copy(i == 3 ? 1 : 0);
            ++changed;
        }
        draw(mi, dt);
    } __finally {
        for (unsigned i = 0; i < changed; ++i)
            if (field<uintptr_t>(mi, kept_offsets[i]) == runtime.tables.hidden_copy(i == 3 ? 1 : 0))
                field<uintptr_t>(mi, kept_offsets[i]) = saved[i];
    }
}
// Native and FP routes do not call draw_at, which was the only red tint. Keep the same native controls/HP binding.
inline uint32_t borhek_bar_logged = none;
inline bool borhek_tint_begin(uintptr_t mi, kja_vec3& saved, const char* path) {
    if (!fresh() || !runtime.borhek_target || !runtime.borhek_target(runtime.target.id) ||
        !hostile(kja_cb_native::server(), runtime.target.id))
        return false;
    const uintptr_t cl = client();
    if (!cl) return false;
    const uint32_t cid = client_id(cl, runtime.target.id);
    if (field<uint32_t>(mi, 0x68) != cid) return false;
    const uintptr_t rgb = mi + 0x1b0c + 0xe4 + 0x28;
    saved = field<kja_vec3>(rgb, 0);
    field<kja_vec3>(rgb, 0) = {1.f, .20f, .12f};
    if (borhek_bar_logged != runtime.target.id) {
        borhek_bar_logged = runtime.target.id;
        KJA_HUD_LOG("BORHEK_GP1110 bar id=%08x client=%08x hostile=1 path=%s", runtime.target.id, cid, path);
    }
    return true;
}
inline void borhek_native_render(uintptr_t mi, float dt) {
    bool tinted = false;
    kja_vec3 saved{};
    __try {
        tinted = borhek_tint_begin(mi, saved, "native");
        reinterpret_cast<Render>(0x0074b3f0)(mi, dt);
    } __finally {
        if (tinted) field<kja_vec3>(mi, 0x1b0c + 0xe4 + 0x28) = saved;
    }
}
inline bool borhek_fp_render(uintptr_t mi, float dt) {
    bool tinted = false, drawn = false;
    kja_vec3 saved{};
    __try {
        tinted = borhek_tint_begin(mi, saved, "fp_subset");
        drawn = kja_fpv01::render_hud(mi, dt, reinterpret_cast<Render>(0x0074b3f0));
    } __finally {
        if (tinted) field<kja_vec3>(mi, 0x1b0c + 0xe4 + 0x28) = saved;
    }
    return drawn;
}
inline void render_owned(uintptr_t mi, float dt) {
    render_suppressed(mi, dt, reinterpret_cast<Render>(0x0074b3f0));
    draw_compact(mi, dt);
}
static void __fastcall main_render(uintptr_t self, void*, float dt) {
    // Native automatic target scan (0079a4c0) precedes this boundary. Reassert here so an empty crosshair cannot
    // silently show a native automatically chosen NPC.
    if (GetCurrentThreadId() != runtime.tid) return;    // never read/call the engine off the pinned game thread
    if (runtime.suppress && runtime.suppress()) return; // hide native HUD and every overlay/underlay in photo mode
    bool native_started = false;
    const char* volatile stage = "select";
    DWORD fault_code = 0;
    void* fault_site = nullptr;
    __try {
        // FPVM01 also needs the frozen arm scene under the full paused HUD. Each underlay owns its gate; optics remains
        // inactive outside its FP gate.
        if (runtime.underlay) {
            __try {
                runtime.underlay(self, dt);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                runtime.underlay = nullptr;
                ++runtime.faults;
                fault("underlay");
            }
        }
        if (kja_fpv01::wants_hud()) {
            if (fresh()) select_now(self);
            native_started = true;

            stage = "first_person";
            if (!borhek_fp_render(self, dt)) borhek_native_render(self, dt);
            if (runtime.post_native) {
                __try {
                    runtime.post_native(self, dt);
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                    runtime.post_native = nullptr;
                    ++runtime.faults;
                    fault("post_native");
                }
            }
            if (runtime.overlay) {
                stage = "overlay";
                runtime.overlay(self, dt);
            }
        } else if (fresh() && select_now(self)) {
            native_started = true;
            if (runtime.compact) {
                stage = "retail_hud";
                render_suppressed(self, dt, reinterpret_cast<Render>(0x0074b3f0));
                stage = "compact_target";
                draw_compact(self, dt);
            } else {
                stage = "retail_target";
                borhek_native_render(self, dt);
            }
            if (runtime.post_native) {
                __try {
                    runtime.post_native(self, dt);
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                    runtime.post_native = nullptr;
                    ++runtime.faults;
                    fault("post_native");
                }
            }
            if (runtime.overlay) {
                stage = "overlay";
                runtime.overlay(self, dt);
            }
        } else {
            runtime.active = false;
            apply_at(self, false);
            kja_hud::hudone62_retail_fallback();
            stage = "retail_restore";
            native_started = true;
            reinterpret_cast<Render>(0x0074b3f0)(self, dt);
            if (runtime.post_native) {
                __try {
                    runtime.post_native(self, dt);
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                    runtime.post_native = nullptr;
                    ++runtime.faults;
                    fault("post_native");
                }
            }
        }
    } __except ((fault_code = GetExceptionCode(),
                 fault_site = GetExceptionInformation()->ExceptionRecord->ExceptionAddress,
                 EXCEPTION_EXECUTE_HANDLER)) {
        KJA_HUD_LOG("HUD174 first_fault stage=%s site=%p code=%08lx target=%08x native_started=%d", stage, fault_site,
                    fault_code, runtime.target.id, int(native_started));
        ++kja_fpv01::hud.faults;
        kja_fpv01::hud.disabled = true;
        fault("render");
        __try {
            apply_at(self, false);
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
        // Never replay a partially executed native render.
        if (!native_started) {
            __try {
                reinterpret_cast<Render>(0x0074b3f0)(self, dt);
            } __except (EXCEPTION_EXECUTE_HANDLER) {} // fail closed for a broken native object; do not retry
        }
    }
}
// Display only. With nothing aimed at, the enemy being fought = the nearest visible hostile within combat_m of the
// player, in front of the camera (+/-60 degrees; any side inside 1.5 m). The one already shown is kept until another is
// clearly nearer. Never written to runtime.target (aim assist, specials, grenades and Force targeting keep their own
// rules).
inline Key combat_pick(const View& view, const kja_cb_k2& combat, uintptr_t srv, uintptr_t cl) {
    Key best{}, kept{};
    float bd = 1e30f, kd = 1e30f;
    const float lim = runtime.combat_m * runtime.combat_m, vx = view.forward.x, vy = view.forward.y,
                vv = vx * vx + vy * vy;
    for (uint32_t i = 0; i < combat.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& e = combat.entities[i];
        if (e.object_id == none || !e.generation || !(e.flags & KJA_CB_ALIVE) || e.hp <= 0 || !finite(e.feet)) continue;
        const kja_vec3 d = sub(e.feet, view.feet);
        const float d2 = dot(d, d);
        if (!(d2 <= lim)) continue;
        const float f = d.x * vx + d.y * vy, h = d.x * d.x + d.y * d.y;
        if (d2 > 2.25f && (vv < .1f || f <= 0 || f * f < .25f * h * vv)) continue;
        if (!hostile(srv, e.object_id)) continue;
        const auto cc = client_creature(cl, e.object_id);
        if (!cc || !visible(cl, cc)) continue;
        const Key k = key(e);
        if (k == runtime.shown_last) {
            kept = k;
            kd = d2;
        }
        if (d2 < bd) {
            bd = d2;
            best = k;
        }
    }
    return kept.id != none && !(bd + .25f < kd * .64f) ? kept : best;
}
inline void tick(bool on, const kja_cb_k2& combat, const kja_ja_block* j, uint32_t weapon) {
    if (!runtime.tid) runtime.tid = GetCurrentThreadId();
    if (GetCurrentThreadId() != runtime.tid) return;
    on = on && runtime.enabled && !runtime.disabled && j && (combat.flags & KJA_CB_ENABLED) &&
         combat.combat_mode == KJA_COMBAT_ACTION && combat.player_hp > 0 && combat.entity_count <= KJA_CB_ENTITIES &&
         kja_cb::fresh(combat.qpc, kja_cb::now(), kja_cb::frequency()) &&
         kja_cb::fresh(j->qpc, kja_cb::now(), kja_cb::frequency()) && (j->flags & KJA_JA_RUNNING) &&
         !(j->flags & (KJA_JA_DEAD | KJA_JA_PAUSED | KJA_JA_FOLLOWING));
    if (on && !build()) on = false;
    const bool was = runtime.active;
    const Key old = runtime.target;
    runtime.active = on;
    __try {
        const uintptr_t mi = kja_hud::resolve_main();
        if (!on || !mi) {
            runtime.active = false;
            runtime.target = {};
            runtime.shown = {};
            runtime.picker.reset();
            if (mi && runtime.built) apply_at(mi, false);
        } else {
            runtime.player = combat.player_id;
            runtime.area = combat.area_id;
            runtime.epoch = combat.host_epoch;
            runtime.qpc = j->qpc;
            const kja_ja_block pick_view = kja_cam03_pick::view(*j); // {CAM03 camera, aim} in 3P; unchanged otherwise
            View view{pick_view.cam_pos_k2, pick_view.cam_forward, j->feet_k2, fallback_range(weapon)};
            kja_cb_entity candidates[KJA_CB_ENTITIES]{};
            unsigned count = 0;
            const auto srv = kja_cb_native::server(), cl = client();
            if (context(srv) && cl && valid(view)) {
                for (uint32_t i = 0; i < combat.entity_count; ++i) {
                    const auto& e = combat.entities[i];
                    if (!metric(view, e, true).eligible() || !hostile(srv, e.object_id)) continue;
                    const auto cc = client_creature(cl, e.object_id);
                    if (!visible(cl, cc)) continue;
                    candidates[count++] = e;
                }
                runtime.target = runtime.picker.step(view, candidates, count, combat.host_epoch, GetTickCount64());
                if (kja_target02::active) runtime.target = kja_target02::choose(runtime.target, view, combat, *j);
                runtime.shown = runtime.target;
                if (runtime.shown.id == none && runtime.combat_m > 0.f &&
                    (!kja_target02::active || kja_target02::drawn))
                    runtime.shown = combat_pick(view, combat, srv, cl);
                runtime.shown_last = runtime.shown;
                if (!apply_at(mi, true) || !select_now(mi)) {
                    runtime.active = false;
                    apply_at(mi, false);
                }
            } else {
                runtime.active = false;
                runtime.picker.reset();
                runtime.target = {};
                runtime.shown = {};
                apply_at(mi, false);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault("tick");
    }
    if (!runtime.disabled &&
        ((runtime.suppress && runtime.suppress()) ||
         (!runtime.active && kja_fpv01::hud.requested && kja_fpv01::hud.requested() && !kja_fpv01::hud.keep))) {
        __try {
            if (build()) {
                const auto mi = kja_hud::resolve_main();
                if (mi && field<uintptr_t>(mi, 0) == vt_main) field<uintptr_t>(mi, 0) = runtime.tables.main_copy();
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault("fpv01 install");
        }
    }
    if (old != runtime.target || was != runtime.active) {
        ++runtime.changes;
        KJA_HUD_LOG("HUD02 active=%d target=%08x generation=%u epoch=%u compact=%d changes=%u faults=%u",
                    runtime.active, runtime.target.id, runtime.target.generation, runtime.epoch, runtime.compact,
                    runtime.changes, runtime.faults);
    }
}
inline void status() {
    KJA_HUD_LOG(
        "HUD02 enabled=%d active=%d target=%08x generation=%u epoch=%u compact=%d reasserts=%u draws=%u hover_clears=%u faults=%u disabled=%d",
        runtime.enabled, runtime.active, runtime.target.id, runtime.target.generation, runtime.epoch, runtime.compact,
        runtime.reasserts, runtime.draws, runtime.hover_clears, runtime.faults, runtime.disabled);
}
}
