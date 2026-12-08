//  GPL-2.0-only. Included after find_part / part_model; exact-EXE gate and game-thread guard remain the host's.
#include "cursor_state_FIX13R_v001.h"
#include "dancer_curves_FIX13R_v002.h"
namespace {
kja_fix13r::CursorState fix13r_cursor_state() {
    kja_fix13r::CursorState s;
    s.initialized = initialized && !failed;
    s.native = native_enabled;
    s.requested = control.requested;
    s.action = control.combat_mode == KJA_COMBAT_ACTION;
    s.active = control.active;
    s.ja_owner = output.player_owner == KJA_OWNER_JA;
    s.classic = classic_cursor;
    s.console = devcon_capture();
    s.module_allowed = !module_rt.held() && !module_rt.arming();
    if (!s.initialized || !s.native || GetCurrentThreadId() != game_thread) return s;
    const auto scene = kja_script::read();
    s.world = !scene.fault && !scene.loading && !scene.no_world && scene.player_id != KJA_ITEM_NONE;
    if (!s.world) return s;
    __try {
        const auto c = kja_enemy_native::creature(scene.player_id);
        const auto area = c ? kja_cb_native::field<uint32_t>(c, 0x90) : KJA_ITEM_NONE;
        s.area_match = c && (!module_rt.enabled || area == module_rt.area);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s.world = false;
        s.area_match = false;
    }
    return s;
}
bool fix13r_area_mode() {
    return !fix13r_cursor_enabled || kja_fix13r::area_mode(fix13r_cursor_state());
}
extern volatile LONG devcon_open;
bool fix13r_mouse_gate() {
    if (!fix13r_cursor_enabled) return true;
    // 355: an open console owns the mouse in every area and while it pauses the game (the tabs and lists got no clicks,
    // the HUD behind took them).
    if (InterlockedCompareExchange(&devcon_open, 0, 0)) return foreground();
    const auto s = fix13r_cursor_state();
    // An explicitly opened bridge console can use its mouse in an enabled area. Held/off/other-area input always passes to
    // K2, including console quarantine.
    if (!kja_fix13r::area_mode(s)) return false;
    const auto scene = kja_script::read();
    return (s.active || s.console) && !host.paused && foreground() && !kja_script::reason(scene, true);
}
bool fix13r_cursor_requested() {
    const bool legacy =
        initialized && !failed && native_enabled && control.requested &&
        !(kja_cursor01::aim13n_fade_ambient && (devcon_capture() || control.combat_mode != KJA_COMBAT_ACTION));
    if (!fix13r_cursor_enabled) return legacy;
    const auto s = fix13r_cursor_state();
    return kja_fix13r::cursor_owned(s) && !host.paused && !host.gui && !host.scripted_reason &&
           !kja_script_blocked(&output);
}
void fix13r_cursor_tick() {
    if (!fix13r_cursor_enabled) return;
    __try {
        const bool mouse = fix13r_mouse_gate();
        const LONG old = InterlockedExchange(&fix13r_raw_mouse, mouse ? 1 : 0);
        if (!mouse || !old) {
            mouse_primed = false;
            AcquireSRWLockExclusive(&input_lock);
            dx = dy = wheel = 0;
            ReleaseSRWLockExclusive(&input_lock);
        }
        pause02_live(
            (mouse && control.active && !classic_cursor && !host.paused && keymap.mouse_ja(input_context, 5)) ? 1 : 0);
        const auto state = fix13r_cursor_state();
        const auto sample = kja_cursor01::sample(kja_cursor01_native::Read{}, fix13r_cursor_requested(), foreground());
        const bool hide = kja_cursor01::hide(sample);
        const char* why = kja_fix13r::cursor_reason(state);
        if (kja_fix13r::cursor_owned(state))
            why = !sample.foreground ? "background"
                  : !sample.valid    ? "native_unavailable"
                  : sample.pause     ? "pause"
                  : sample.panel     ? "panel"
                  : sample.dialogue  ? "dialogue"
                  : sample.gui       ? "gui"
                  : hide             ? "gameplay"
                                     : "native_gate";
        static int last = -1;
        static const char* reason = nullptr;
        if (last != int(!hide) || reason != why) {
            last = int(!hide);
            reason = why;
            log("FIX13R cursor visible=%d reason=%s mouse_capture=%d module=%s active=%d owner=%u policy=retail_when_visible",
                last, why, int(mouse), module_rt.module, int(control.active), unsigned(output.player_owner));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        InterlockedExchange(&fix13r_raw_mouse, 0);
        mouse_primed = false;
        pause02_live(0);
        static bool once = false;
        if (!once) {
            once = true;
            log("FIX13R cursor visible=1 reason=read_fault mouse_capture=0");
        }
    }
}

// A native kpm_dance root sometimes arrives as displacement alone. Restore the body's measured bind contribution ONLY
// when the live Part equals that exact clip/time signature. Already-correct roots, JA poses, unknown models,
// concurrent/fading runs, and nonmatching signatures are refused. No actor/Gob position, run cursor, speed, weight,
// duration, head, or skin data is written.
void fix13r_dancer_skin(uintptr_t gob) {
    if (!fix13r_dancer_enabled || !native_enabled || !gob || !initialized || failed ||
        GetCurrentThreadId() != game_thread)
        return;
    alignas(16) unsigned char fp[512];
    _fxsave(fp);
    __try {
        const uintptr_t model = kja_pose::field<uintptr_t>(gob, 0x84), root = kja_pose::field<uintptr_t>(gob, 0x98);
        if (model && root) {
            uintptr_t sm = model;
            bool family = false;
            char model_name[33]{};
            memcpy(model_name, reinterpret_cast<const void*>(model + 8), 32);
            for (int i = 0; sm && i < 8; ++i) {
                char n[33]{};
                memcpy(n, reinterpret_cast<const void*>(sm + 8), 32);
                if (!_stricmp(n, "SM_TwiFem")) {
                    family = true;
                    break;
                }
                sm = kja_pose::field<uintptr_t>(sm, 0x64);
            }
            static const char* allowed[] = {
                "kja_ntwkf_p14", "kja_ntwkf_p20", "kja_ntwkf_p21", "kja_ntwkf_p22", "kja_ntwkf_p23", "kja_ntwkf_p24",
                "kja_ntwkf_p25", "kja_ntwkf_p26", "kja_ntwkf_p35", "kja_ntwkf_p36", "kja_ntwkf_p37", "kja_ntwkf_p40",
                "kja_ntwkf_p41", "kja_ntwkf_p42", "kja_ntwkf_p43", "kja_sk_twi01",  "kja_sk_twi02",  "kja_sk_twi06",
                "kja_sk_twi07",  "kja_sk_twi08",  "kja_sk_twi09",  "kja_sk_twi10",  "kja_sk_twi11",  "kja_sk_twi12",
                "kja_sk_twi13",  "kja_sk_twi14",  "l_twilekf",     "n_twilekf"};
            bool listed = false;
            for (const auto* a : allowed)
                if (!_stricmp(a, model_name)) {
                    listed = true;
                    break;
                }
            if (family && listed) {
                const uint32_t n = kja_pose::field<uint32_t>(gob, 0xe0);
                const uintptr_t list = kja_pose::field<uintptr_t>(gob, 0xdc);
                const kja_fix13r::Curve* curve = nullptr;
                uintptr_t run = 0;
                float cursor = 0, delta = 0;
                unsigned weighted = 0;
                if (n <= 64 && list)
                    for (uint32_t i = 0; i < n; ++i) {
                        const uintptr_t r = kja_pose::field<uintptr_t>(list, i * 4);
                        if (!r) continue;
                        const unsigned flags = kja_pose::field<unsigned>(r, 8);
                        const float weight = kja_pose::field<float>(r, 0x14);
                        if (flags & 0x20u) continue;
                        if (!std::isfinite(weight) || weight < 0 || weight > 1) {
                            weighted = 65;
                            break;
                        }
                        if (weight <= .001f) continue;
                        ++weighted;
                        const uintptr_t clip = kja_pose::field<uintptr_t>(r, 0);
                        char name[33]{};
                        if (clip) memcpy(name, reinterpret_cast<const void*>(clip + 8), 32);
                        const auto* c = kja_fix13r::dancer_curve(name);
                        if (c && weight >= .999f && std::fabs(kja_pose::field<float>(clip, 0x50) - c->length) < .001f) {
                            curve = c;
                            run = r;
                            cursor = kja_pose::field<float>(r, 0x10);
                        }
                    }
                if (curve && weighted == 1 && kja_fix13r::dancer_delta(*curve, cursor, delta)) {
                    const uintptr_t part = find_part(root, "rootdummy", 0);
                    if (part && kja_pose::field<uintptr_t>(part, 0x40) == gob) {
                        kja_pose::PartTRS local{};
                        if (kja_pose::copy_read(part + 8, &local, sizeof(local)) && kja_pose::unit_trs(local)) {
                            float fixed = 0;
                            bool change = kja_fix13r::dancer_correct(local.p[2], delta, fixed);
                            const bool correct = std::fabs(local.p[2] - (delta + kja_fix13r::dancer_bind_z)) <= .002f;
                            if (change) {
                                const auto before = local;
                                local.p[2] = fixed;
                                const unsigned char dirty = 1;
                                change = kja_pose::writable(part + 8, sizeof(local)) &&
                                         kja_pose::writable(gob + 0x13, 1) &&
                                         kja_pose::copy_write(part + 8, &local, sizeof(local)) &&
                                         kja_pose::copy_write(gob + 0x13, &dirty, 1);
                                if (change)
                                    update_dependents(gob);
                                else {
                                    kja_pose::copy_write(part + 8, &before, sizeof(before));
                                    local = before;
                                }
                            }
                            struct Seen {
                                uintptr_t gob, model, run;
                                const kja_fix13r::Curve* curve;
                                int state;
                            };
                            static Seen seen[64]{};
                            static unsigned next = 0;
                            Seen* last = nullptr;
                            for (auto& v : seen)
                                if (v.gob == gob && v.model == model) {
                                    last = &v;
                                    break;
                                }
                            const int state = change ? 1 : correct ? 1 : 2;
                            if (!last || last->curve != curve || last->run != run || last->state != state) {
                                if (!last) last = &seen[next++ % 64];
                                *last = {gob, model, run, curve, state};
                                log("FIX13R dancer model=%s gob=%p clip=%s result=%s root_z=%.6f delta_z=%.6f bind_z=%.6f cursor=%.6f timing=unchanged",
                                    model_name, reinterpret_cast<void*>(gob), curve->name,
                                    change    ? "bind_restored"
                                    : correct ? "already_correct"
                                              : "signature_refused",
                                    double(local.p[2]), double(delta), double(kja_fix13r::dancer_bind_z),
                                    double(cursor));
                            }
                        }
                    }
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        static bool once = false;
        if (!once) {
            once = true;
            log("FIX13R dancer result=read_fault action=refused");
        }
    }
    _fxrstor(fp);
}
}
