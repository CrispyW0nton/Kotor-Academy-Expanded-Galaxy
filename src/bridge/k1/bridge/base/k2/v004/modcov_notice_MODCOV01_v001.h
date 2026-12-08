#pragma once
// Module-coverage classes and the on-screen coverage notice policy.
//  GPL-2.0-only. Pure logic (no native reads, no GL): module_runtime_MODCOV01_v001.h feeds it once per bridge frame and
//  modcov_overlay_MODCOV01_v001.inl draws the text through the VERT05 overlay path (kja_wheel_text on HUD02's main Render).
//
//  Classes (one per module visit, re-evaluated when the runtime reclassifies the visit):
//    off       module gate disabled ([kja] module_runtime=0 / no manifest): no notice, behaviour unchanged
//    none      no module entered yet (main menu, first load)
//    legacy    plcaa (KIT01 exemption): JKA as before, no notice
//    ready     READY manifest row (incl. an epoch still requesting/arming): no notice
// One "test collision" notice per visit
// held refused: K2 control + notice
//    minigame  ARE mini-game (native CSWMiniGame present) or a status=MINIGAME row: K2 control + notice
//  When the notice shows (only while Live is wanted = LiveCombat requested or saved ON):
// entry: once per visit, after the visit settled AND the player has the controls (no scripted
//           reason, valid player, not loading) - never on the black load screen or inside the wake-up cutscene;
//    f10:   on every rising edge of "Live wanted" (F10 / GUI checkbox) in a held/minigame visit, and once per visit in a
//    class change inside a visit to held/minigame (a READY epoch that exhausted its retries, a mini-game that starts).
//  Every raise logs "MODCOV01 NOTE ..." even when [kja] module_notice=0 (then display=0 and nothing is drawn).
#include <cstdint>
#include <cstdio>
#include <cstring>
namespace kja_modcov {
enum class Cls : uint32_t { off, none, legacy, ready, playtest, held, minigame };
inline const char* name(Cls c) {
    static const char* n[] = {"off", "none", "legacy", "ready", "playtest", "held", "minigame"};
    return unsigned(c) < sizeof(n) / sizeof(*n) ? n[unsigned(c)] : "bad_class";
}
inline bool refused(Cls c) {
    return c == Cls::held || c == Cls::minigame;
}
// What the runtime knows this frame (strings are owned by the runtime and live for the frame).
struct View {
    const char* module = nullptr; // lower-case module resref, "" when none
    Cls cls = Cls::none;
    const char* reason = "none"; // kja_modrt reason name for held/minigame
    uint32_t visit = 0;          // increments on every MODRT01 enter (module/area change or reclassification)
    bool settled = false;
    bool control = false;  // player valid, not loading, no scripted reason before the module guard
    int minigame_type = 0; // 0 none, 1 swoop, 2 turret, 3 other
};
inline void upper_module(char* out, size_t n, const char* m) {
    size_t i = 0;
    for (; m && m[i] && i + 1 < n; ++i) {
        char c = m[i];
        out[i] = c >= 'a' && c <= 'z' ? char(c - 32) : c;
    }
    if (n) out[i < n ? i : n - 1] = 0;
}
// One plain line, <= 110 characters for a 16-character module name (fits the 94% wheel_text width at 1280 px).
inline void text_for(char* out, size_t n, const View& v) {
    char m[24];
    upper_module(m, sizeof(m), v.module && *v.module ? v.module : "this area");
    const char* r = v.reason ? v.reason : "none";
    if (v.cls == Cls::playtest)
        snprintf(out, n, "JKA mode in %s uses test collision - if you get stuck, press F10 twice", m);
    else if (v.cls == Cls::minigame)
        snprintf(out, n, "%s - KOTOR controls are on",
                 v.minigame_type == 1   ? "Swoop mini-game"
                 : v.minigame_type == 2 ? "Turret mini-game"
                                        : "Mini-game area");
    else if (!strcmp(r, "playtest_off"))
        snprintf(out, n, "JKA mode for %s is test-only and off in this build - KOTOR controls are on", m);
    else if (!strcmp(r, "no_row") || !strcmp(r, "manifest") || !strcmp(r, "not_ready") || !strcmp(r, "transform"))
        snprintf(out, n, "JKA mode isn't ready for %s yet - KOTOR controls are on", m);
    else
        snprintf(out, n, "JKA mode could not start in %s (%s) - KOTOR controls are on", m, r);
}
using Log = void (*)(const char*, ...);
struct Notice {
    // configuration ([kja] keys, read by the runtime's configure) ----
    bool display = false;
    uint32_t show_ms = 6000;
    // state ----
    uint32_t visit = ~0u;
    Cls visit_cls = Cls::none;
    bool entry_pending = false, f10_pending = false, playtest_done = false;
    bool wanted_prev = false, have_prev = false;
    uint64_t until = 0;
    uint32_t serial = 0, raised = 0;
    char text[192]{};
    const char* trigger = "none";
    bool visible(uint64_t now) const { return display && until && now < until; }
    // Returns true when a notice was raised this frame.
    bool step(const View& v, bool wanted, uint64_t now, Log log) {
        const bool edge = have_prev && wanted && !wanted_prev;
        wanted_prev = wanted;
        have_prev = true;
        const bool module = v.module && *v.module && v.cls != Cls::off && v.cls != Cls::none;
        if (v.visit != visit) { // new visit: the old notice belongs to the old area
            visit = v.visit;
            visit_cls = v.cls;
            until = 0;
            f10_pending = false;
            playtest_done = false;
            entry_pending = module && (refused(v.cls) || v.cls == Cls::playtest);
        } else if (v.cls != visit_cls) { // reclassified inside the visit (retries exhausted, a mini-game started)
            visit_cls = v.cls;
            if (refused(v.cls)) {
                entry_pending = true;
                until = 0;
            }
            if (v.cls == Cls::playtest) entry_pending = !playtest_done;
            if (!refused(v.cls) && v.cls != Cls::playtest) {
                entry_pending = f10_pending = false;
                until = 0;
            }
        }
        if (!module) return false;
        const bool noteworthy = refused(v.cls) || (v.cls == Cls::playtest && !playtest_done);
        if (edge && noteworthy) f10_pending = true;
        const bool by_f10 = f10_pending && v.control;
        const bool by_entry = entry_pending && wanted && v.control && v.settled;
        if (!by_f10 && !by_entry) return false;
        text_for(text, sizeof(text), v);
        trigger = by_f10 ? "f10" : "entry";
        f10_pending = entry_pending = false;
        if (v.cls == Cls::playtest) playtest_done = true;
        until = now + show_ms;
        ++serial;
        ++raised;
        if (log)
            log("MODCOV01 NOTE module=%s class=%s reason=%s trigger=%s serial=%u display=%d ms=%u text=\"%s\"",
                v.module, name(v.cls), v.cls == Cls::playtest ? "playtest" : v.reason, trigger, serial, int(display),
                show_ms, text);
        return true;
    }
};
}
