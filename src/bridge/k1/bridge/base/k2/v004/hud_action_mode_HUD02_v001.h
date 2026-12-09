// hud_action_mode_v001.h - Kotor Academy: hide K2's combat selection UI in Action mode. HUD02 versioned candidate;
// legacy hide behavior retained.
//
// Mechanism: per-control vtable swap. In Action mode each hidden CSWGuiButton/CSWGuiLabel member of the live
// CSWGuiMainInterface gets a bridge-owned copy of its class vtable whose Render (slot 14, +0x38) and HitTest (slot 17,
// +0x44) are no-op stubs. Classic/off puts the native vtable back. No code bytes and no visibility bits (+0x48 bit 1)
// are written, so K2's own per-frame/edge visibility logic (0x00741660, 0x0074DC80, 0x0074E910 and the map-shift latch
// main+0x6E54) keeps running untouched and restore is exact.
//
// Call once per frame from KjaFrame (game thread, post server tick, 0x004081EE), e.g.: const bool hud_action =
// control.active && control.combat_mode == KJA_COMBAT_ACTION && !host.paused && !kja_script_blocked(&output);
// kja_hud::kja_hud_apply(hud_action); Restore is just kja_hud_apply(false) (or kja_hud_restore) on the game thread;
// KjaFrame calls it every frame, so Classic/off/pause/menus/dialogue restore on the next frame. Do NOT call it from
// DllMain: DllMain runs under the loader lock, is not guaranteed to be on the game thread, and at process exit K2 may
// already have destroyed the interface. The bridge never unloads (bridge_v004.cpp DllMain has no DLL_PROCESS_DETACH
// path), so the vtable copies and stubs stay mapped for the process lifetime. The first caller's thread is pinned;
// calls from any other thread are ignored. Optional: #define KJA_HUD_LOG(...) log(__VA_ARGS__) before including, to get
// one-shot diagnostics. It is expanded inside __try, so it must be a plain function call with no C++ temporaries that
// need unwinding (MSVC C2712).
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef KJA_HUD_LOG
#define KJA_HUD_LOG(...) ((void)0)
#endif

namespace kja_hud {

// Retail swkotor2.exe (exact-EXE gated by the bridge) -------------------------------------------------------
constexpr uintptr_t APP_GLOBAL = 0x00A1B4A4; // app; client = *(app+4)
constexpr uint32_t OFF_APP_CLIENT = 0x04;
constexpr uint32_t OFF_CLIENT_INTERNAL = 0x04;      // 0x00740860 / 0x0073F750 read *(client+4)
constexpr uint32_t OFF_INTERNAL_INGAME = 0x40;      // 0x0073F750: *(*(client+4)+0x40)
constexpr uint32_t OFF_INGAME_MAIN = 0x98;          // 0x007BF55D / 0x007CFD81 store, 0x0077C780 read
constexpr uintptr_t VT_MAIN_INTERFACE = 0x0099DCC4; // CSWGuiMainInterface::vftable (0x0074725D)
constexpr uintptr_t VT_BUTTON = 0x00987A1C;         // CSWGuiButton::vftable (0x0041A548), 40 slots
constexpr uintptr_t VT_LABEL = 0x009878BC;          // CSWGuiLabel::vftable (0x00419778), 40 slots
constexpr int VT_SLOTS = 40;                        // slot 40 is ASCII data in both classes
constexpr int SLOT_RENDER = 14;                     // +0x38, __thiscall(float), ret 4
constexpr int SLOT_HITTEST = 17;                    // +0x44, __thiscall(int,int) -> CSWGuiControl*, ret 8
constexpr uintptr_t FN_BUTTON_RENDER = 0x0041A0A0;
constexpr uintptr_t FN_LABEL_RENDER = 0x00419880;
constexpr uintptr_t FN_CONTROL_HITTEST = 0x00418D20; // shared by button and label

// Default: also hide the combat hint area (LBL_CMBTMODEMSG / LBL_CMBTMSGBG and the untagged hot-key hint label at
// main+0x71E4, strref 48972).
#ifndef KJA_HUD_HIDE_COMBAT_HINT
#define KJA_HUD_HIDE_COMBAT_HINT 1
#endif

enum Cls : uint8_t { CLS_BUTTON = 0, CLS_LABEL = 1 };
struct Hidden {
    uint32_t off;
    Cls cls;
    uint8_t optional_hint;
    const char* tag;
};

// Offsets from the CSWGuiMainInterface base. Target sub-panel T = main+0xCC; group i = T+0x54+i*0x750 (0x007423D0). All
// four group members are CSWGuiButton (group ctor 0x00741420), including LBL_TARGETi.
static const Hidden kHidden[] = {
    {0x0120, CLS_BUTTON, 0, "BTN_TARGET0"},
    {0x02F0, CLS_BUTTON, 0, "LBL_TARGET0"},
    {0x04C0, CLS_BUTTON, 0, "BTN_TARGETUP0"},
    {0x0690, CLS_BUTTON, 0, "BTN_TARGETDOWN0"},
    {0x0870, CLS_BUTTON, 0, "BTN_TARGET1"},
    {0x0A40, CLS_BUTTON, 0, "LBL_TARGET1"},
    {0x0C10, CLS_BUTTON, 0, "BTN_TARGETUP1"},
    {0x0DE0, CLS_BUTTON, 0, "BTN_TARGETDOWN1"},
    {0x0FC0, CLS_BUTTON, 0, "BTN_TARGET2"},
    {0x1190, CLS_BUTTON, 0, "LBL_TARGET2"},
    {0x1360, CLS_BUTTON, 0, "BTN_TARGETUP2"},
    {0x1530, CLS_BUTTON, 0, "BTN_TARGETDOWN2"},
    {0x5F2C, CLS_LABEL, 0, "LBL_QUEUE0"},
    {0x6074, CLS_LABEL, 0, "LBL_QUEUE1"},
    {0x61BC, CLS_LABEL, 0, "LBL_QUEUE2"},
    {0x6304, CLS_LABEL, 0, "LBL_QUEUE3"},
    {0x644C, CLS_LABEL, 0, "LBL_COMBATBG2"},
    {0x6594, CLS_LABEL, 0, "LBL_COMBATBG3"},
    {0x689C, CLS_BUTTON, 0, "BTN_CLEARONE"},
    {0x6A6C, CLS_BUTTON, 0, "BTN_CLEARONE2"},
    {0x6C3C, CLS_BUTTON, 0, "BTN_CLEARALL"}, // strref 109864 "Cancel Combat"
    {0xA66C, CLS_LABEL, 0, "LBL_ACTIONDESC"},
    {0xA7B4, CLS_LABEL, 0, "LBL_ACTIONDESCBG"},
    {0x6F54, CLS_LABEL, 1, "LBL_CMBTMODEMSG"},
    {0x709C, CLS_LABEL, 1, "LBL_CMBTMSGBG"},
    // Untagged CSWGuiLabel (ctor 0x007474EE), added to the panel list by AddControl 0x0040FD80 at 0x007485F2, text
    // strref 48972 "Hover the mouse cursor over a control to see its hot key." (0x00748119: main+0x72D4 = label+0xF0).
    // 0x00752E10 shows it together with LBL_CMBTMSGBG (input 0xE1 via 0x007B12C0 -> 0x007A0750(1)); 0x00752EA0 hides it.
    {0x71E4, CLS_LABEL, 1, "LBL_HOTKEYHINT(untagged)"},
};
constexpr int kHiddenCount = static_cast<int>(sizeof(kHidden) / sizeof(kHidden[0]));
static_assert(kHiddenCount <= 32, "skip mask is 32 bits");

// Kept, never written (drawn directly by 0x00743280 without a visibility check while T+0x1BAC bit 0 is set): LBL_NAME
// main+0x1734, LBL_NAMEBG main+0x187C, LBL_HEALTHBG main+0x19C4, PB_HEALTH main+0x1B0C (progress bar). Never touch:
// main+0x66DC (LabelHilight), main+0x6E0C / flags main+0x6E54 (0x0074E910 combat-panel latch; clearing it skips the
// minimap slide-back), the personal quickbar groups at main+0x733C (7 constructed, stride 0x750, ending exactly at
// 0xA66C; 6 loaded as BTN_ACTION0..5 by the ctor).

// Stubs: __fastcall(ecx=this, edx=unused, stack args...) is callee-clean, i.e. ABI-identical to __thiscall. ----
static void __fastcall stub_render(void* /*self*/, void* /*edx*/, float /*dt*/) {}
static void* __fastcall stub_hittest(void* /*self*/, void* /*edx*/, int /*x*/, int /*y*/) {
    return nullptr;
}

struct State {
    uintptr_t vt[2][1 + VT_SLOTS]; // [cls][0] = RTTI COL (vt-4), [cls][1..] = slots; object vtable ptr = &vt[cls][1]
    bool built;
    bool disabled; // verification failed or a fault occurred: never hide again, restore still runs
    uintptr_t last_main;
    uint32_t skip_logged; // per-entry one-shot "unexpected vtable" log
    int swapped_now;      // controls currently pointing at our copy (last apply)
    unsigned faults;
    DWORD tid; // pinned game thread (first caller, KjaFrame); other threads are ignored
    bool wrong_thread_logged;
};
inline State& state() {
    static State s{};
    return s;
}

inline uintptr_t copy_vt(State& s, Cls c) {
    return reinterpret_cast<uintptr_t>(&s.vt[c][1]);
}
inline uintptr_t native_vt(Cls c) {
    return c == CLS_BUTTON ? VT_BUTTON : VT_LABEL;
}

inline bool build_copies(State& s) {
    if (s.built) return true;
    if (s.disabled) return false;
    __try {
        memcpy(s.vt[CLS_BUTTON], reinterpret_cast<const void*>(VT_BUTTON - 4), sizeof(s.vt[CLS_BUTTON]));
        memcpy(s.vt[CLS_LABEL], reinterpret_cast<const void*>(VT_LABEL - 4), sizeof(s.vt[CLS_LABEL]));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s.disabled = true;
        ++s.faults;
        return false;
    }
    if (s.vt[CLS_BUTTON][1 + SLOT_RENDER] != FN_BUTTON_RENDER ||
        s.vt[CLS_BUTTON][1 + SLOT_HITTEST] != FN_CONTROL_HITTEST ||
        s.vt[CLS_LABEL][1 + SLOT_RENDER] != FN_LABEL_RENDER ||
        s.vt[CLS_LABEL][1 + SLOT_HITTEST] != FN_CONTROL_HITTEST) {
        s.disabled = true;
        KJA_HUD_LOG("hud: native vtable slots differ from RE; Action HUD disabled");
        return false;
    }
    for (int c = 0; c < 2; ++c) {
        s.vt[c][1 + SLOT_RENDER] = reinterpret_cast<uintptr_t>(&stub_render);
        s.vt[c][1 + SLOT_HITTEST] = reinterpret_cast<uintptr_t>(&stub_hittest);
    }
    s.built = true;
    return true;
}

// Re-resolved every frame; returns 0 unless the object at ingame+0x98 is a CSWGuiMainInterface.
inline uintptr_t additional_main_vt = 0; // Owned main Render copy, zero until verified
inline uintptr_t resolve_main() {
    __try {
        const uintptr_t app = *reinterpret_cast<const uintptr_t*>(APP_GLOBAL);
        if (!app) return 0;
        const uintptr_t client = *reinterpret_cast<const uintptr_t*>(app + OFF_APP_CLIENT);
        if (!client) return 0;
        const uintptr_t internal = *reinterpret_cast<const uintptr_t*>(client + OFF_CLIENT_INTERNAL);
        if (!internal) return 0;
        const uintptr_t ingame = *reinterpret_cast<const uintptr_t*>(internal + OFF_INTERNAL_INGAME);
        if (!ingame) return 0;
        const uintptr_t mi = *reinterpret_cast<const uintptr_t*>(ingame + OFF_INGAME_MAIN);
        if (!mi) return 0;
        const auto vt = *reinterpret_cast<const uintptr_t*>(mi);
        if (vt != VT_MAIN_INTERFACE && (!additional_main_vt || vt != additional_main_vt)) return 0;
        return mi;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

inline bool wants_hidden(const Hidden& h) {
    return !h.optional_hint || KJA_HUD_HIDE_COMBAT_HINT;
}

// action_mode=true: hide the selection UI (idempotent). False: restore every control still pointing at our copy. State
// lives in the objects themselves (vtable == native or == copy), so restore is exact without snapshots and survives
// combat edges, queue changes and interface rebuilds (0x007CFCA0) that happen while hidden.
inline void kja_hud_apply(bool action_mode) {
    State& s = state();
    const DWORD me = GetCurrentThreadId();
    if (!s.tid) s.tid = me;
    if (me != s.tid) { // never touch GUI objects off-thread
        if (!s.wrong_thread_logged) {
            s.wrong_thread_logged = true;
            KJA_HUD_LOG("hud: call from thread %lu ignored (game thread %lu)", me, s.tid);
        }
        return;
    }
    if (action_mode && (s.disabled || !build_copies(s))) action_mode = false; // fail-open
    if (!s.built) return;                                                     // nothing can be swapped yet
    const uintptr_t mi = resolve_main();
    if (mi != s.last_main) {
        if (mi) KJA_HUD_LOG("hud: main interface %08x (was %08x)", unsigned(mi), unsigned(s.last_main));
        s.last_main = mi;
        s.skip_logged = 0;
    }
    if (!mi) {
        s.swapped_now = 0;
        return;
    }
    int swapped = 0;
    __try {
        for (int i = 0; i < kHiddenCount; ++i) {
            const Hidden& h = kHidden[i];
            volatile uintptr_t* vp = reinterpret_cast<volatile uintptr_t*>(mi + h.off);
            const uintptr_t nat = native_vt(h.cls), cpy = copy_vt(s, h.cls), cur = *vp;
            if (action_mode && wants_hidden(h)) {
                if (cur == nat) {
                    *vp = cpy;
                    ++swapped;
                } else if (cur == cpy) {
                    ++swapped;
                } else if (!(s.skip_logged & (1u << i))) {
                    s.skip_logged |= 1u << i;
                    KJA_HUD_LOG("hud: %s vtable %08x unexpected; left native", h.tag, unsigned(cur));
                }
            } else if (cur == cpy) {
                *vp = nat;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++s.faults;
        s.disabled = true; // next call restores (cur==copy test) and never hides again
        KJA_HUD_LOG("hud: fault #%u; Action HUD disabled, restoring", s.faults);
        return;
    }
    if (swapped != s.swapped_now)
        KJA_HUD_LOG("hud: %s (%d/%d controls skipped-draw)", swapped ? "action" : "classic", swapped, kHiddenCount);
    s.swapped_now = swapped;
}

inline void kja_hud_restore() {
    kja_hud_apply(false);
} // game thread only; never from DllMain

inline bool hudone62_enabled = false;
struct HudOne62State {
    uint32_t frame = 0;
    bool decided = false, hidden = false;
    uint64_t report_at = 0;
    unsigned suppressed = 0;
};
inline HudOne62State hudone62{};

inline void hudone62_present(uint32_t frame, bool action, const char* why) {
    auto& h = hudone62;
    if (h.decided && h.frame == frame) return;
    h.decided = true;
    h.frame = frame;
    kja_hud_apply(action);
    const bool hidden = state().swapped_now != 0;
    if (hidden != h.hidden) {
        KJA_HUD_LOG("HUDONE62 v001 edge to=%s why=%s frame=%u", hidden ? "action" : "classic",
                    action && !hidden ? "unavailable" : why, frame);
        h.hidden = hidden;
    }
    const uint64_t now = GetTickCount64();
    if (!h.report_at) h.report_at = now;
    if (now - h.report_at >= 1000) {
        if (h.suppressed)
            KJA_HUD_LOG("HUDONE62 v001 suppressed_opposite=%u interval_ms=%llu frame=%u", h.suppressed,
                        static_cast<unsigned long long>(now - h.report_at), frame);
        h.suppressed = 0;
        h.report_at = now;
    }
}

// Early exits in the host frame also resolve to Classic. The render fallback runs on the HUD02 game thread and owns
// target cleanup and drawing only.
struct HudOne62Frame {
    const uint32_t& frame;
    ~HudOne62Frame() {
        if (hudone62_enabled) hudone62_present(frame, false, "release");
    }
};
inline void hudone62_retail_fallback() {
    if (hudone62_enabled) {
        if (hudone62.hidden) ++hudone62.suppressed;
    } else
        kja_hud_apply(false);
}

// For `kja status`.
inline void kja_hud_status(char* out, size_t n) {
    const State& s = state();
    _snprintf_s(out, n, _TRUNCATE, "hud main=%08x swapped=%d built=%d disabled=%d faults=%u", unsigned(s.last_main),
                s.swapped_now, int(s.built), int(s.disabled), s.faults);
}

} // namespace kja_hud

// Re-confirmed against decompile + capstone: object chain (0x0073F750, 0x007BF55D, 0x007CFD81, 0x007A0750 reads
// internal+0x40 -> +0x98), VT_MAIN 0x0099DCC4 (0x0074725D), button/label vtables (0x0041A548 / 0x00419778), 40 slots
// each (slot 40 is ASCII), COLs 0x009BA164 / 0x009BA07C, Render slot 14 = 0x0041A0A0 / 0x00419880 (ret 4, float arg at
// 0x00743376), HitTest slot 17 = 0x00418D20 (ret 8), every hidden offset and class from the 0x00747210 ctor (vector
// ctors 0x007473F3 4x0x148 labels, 0x0074741A 2x0x148 labels; buttons 0x00747470/85/9A; labels
// 0x007474C4/D9, 0x0074752A/3F), group members (0x00741449..0x00741482, all 0x0041A510), all draw and hit paths call
// through the object's own vtable (0x0040EC90, 0x007414D0, 0x00743280, 0x00741590, 0x0040EAE0, 0x007433B0). The two
// direct callers of a native Render (0x00744B90 = slot 14 of derived vtable 0x0099DDB4; 0x0084C1E0) are other classes.
// No code compares a control vtable: all 2 + 311 .text references to 0x00987A1C / 0x009878BC are `mov` (ctors and
// inlined dtors). Changes in this file.
//  1. Removed the advice to call kja_hud_restore from DLL_PROCESS_DETACH (loader lock / wrong thread / freed GUI);
//     added a pinned-game-thread guard in kja_hud_apply.
//  2. Added the untagged hot-key hint label main+0x71E4 to the optional hint set. It carries strref 48972 (the
//     researcher had attributed that strref to LBL_CMBTMODEMSG) and is drawn from the panel list; without it.
//     0x00752E10 could show the hint text in Action mode with its background hidden.
//  3. Comments: KJA_HUD_LOG must be a plain call (it expands inside __try); personal quickbar is 7 groups.
