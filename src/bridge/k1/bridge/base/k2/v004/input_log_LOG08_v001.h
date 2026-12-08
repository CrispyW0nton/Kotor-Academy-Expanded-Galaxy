#pragma once
// One line per physical press and one per release of the tracked keys, with the state that decides who acts on them:
// LOG08 key=Q role=targetprev code=0x10 down ctx=Action owner=Bridge req=1 act=1 pause=0 mask=0 gui=0 fp=0 drawn=0
// scr=0 fg=1 LOG08 key=Q role=targetprev code=0x10 up held_ms=140 The keys come from the RESOLVED INPUT01 keymap (a
// relocated binding is logged under its new key), except G (K2's own stealth key, not an INPUT01 binding: DIK 0x22) and
// F11 (the TESTKIT01 testkit_vk scan code, DIK 0x57 when the kit is off). Physical state only (the bridge's polled DIK
// bitset and mouse mask): it says what was pressed, never what was forwarded. A budget of 24 lines per second (key
// mashing) is enforced; the excess is counted and reported as "LOG08 suppressed=N". [kja] input_log=0 turns it off
// (default 1). Pure C++ apart from keymap_INPUT01_v001.h: no Win32, no native calls.
#include "keymap_INPUT01_v001.h"
#include <cstdint>
#include <cstdio>
#include <string>

namespace kja_keylog {
enum Key : int {
    key_q,
    key_e,
    key_f10,
    key_f11,
    key_g,
    key_space,
    key_rmb,
    key_fp,
    key_x,
    key_1,
    key_lmb,
    key_count
}; // key_lmb: c009 G6
inline const char* label(int k) {
    static const char* n[] = {"Q", "E", "F10", "F11", "G", "Space", "RMB", "FP", "X", "1", "LMB"};
    return k >= 0 && k < key_count ? n[k] : "?";
}
inline const char* role(int k) {
    static const char* n[] = {"targetprev", "targetnext", "toggle",   "testkit", "stealth", "jump",
                              "altattack",  "camera",     "flourish", "saber",   "attack"};
    return k >= 0 && k < key_count ? n[k] : "?";
}
constexpr int dik_g = 0x22, dik_f11 = 0x57;
struct Codes {
    int code[key_count] = {0x10, 0x12, 0x44, dik_f11,          dik_g, 0x39, kja_input::mouse1 + 1,
                           0x41, 0x2d, 0x02, kja_input::mouse1};
};

// Codes from the resolved INPUT01 table. testkit_scan = MapVirtualKey(testkit_vk, VK_TO_VSC), 0 when the kit is off.
inline Codes codes_from(const kja_input::Table& t, unsigned testkit_scan) {
    Codes c;
    static const char* ids[key_count] = {"targetprev", "targetnext", "toggle",   nullptr, nullptr, "jump",
                                         "altattack",  "camera",     "flourish", "saber", "attack"};
    for (int k = 0; k < key_count; ++k)
        if (ids[k]) c.code[k] = t.special(ids[k]); // 1 = unbound: not tracked
    c.code[key_f11] = testkit_scan > 0 && testkit_scan < 256 ? int(testkit_scan) : dik_f11;
    c.code[key_g] = dik_g;
    return c;
}
inline std::string code_text(int code) {
    char b[16];
    if (code < 0) return "none";
    if (code >= kja_input::mouse1 && code < kja_input::mouse1 + 5)
        snprintf(b, sizeof(b), "mouse%d", code - kja_input::mouse1);
    else
        snprintf(b, sizeof(b), "0x%02X", code);
    return b;
}
inline const char* context_text(int c) {
    return c == 1 ? "Action" : c == 2 ? "Classic" : "GUI";
}

struct Context {
    bool requested = false, active = false, paused = false, gui = false, fp = false, drawn = false, scripted = false,
         foreground = false;
    int input_ctx = 0;
    unsigned pause_mask = 0;
};

struct Logger {
    Codes codes;
    bool enabled = true;
    unsigned budget_per_s = 24;
    bool down[key_count]{};
    uint64_t since_ms[key_count]{};
    uint64_t window_ms = 0;
    unsigned window_lines = 0, suppressed = 0, presses = 0;

    static bool physical(const uint32_t* keys, uint32_t buttons, int code) {
        if (code <= 0) return false;
        if (code < 256) return (keys[unsigned(code) >> 5] & (1u << (unsigned(code) & 31))) != 0;
        if (code < kja_input::mouse1 + 5) return (buttons & (1u << unsigned(code - kja_input::mouse1))) != 0;
        return false;
    }
    std::string describe() const {
        std::string s = "LOG08 key log armed enabled=" + std::to_string(int(enabled));
        for (int k = 0; k < key_count; ++k) s += std::string(" ") + label(k) + "=" + code_text(codes.code[k]);
        return s;
    }
    // owner(code) -> "K2"/"JA"/"Bridge"/"Blocked" in the current context; sink(const char*) writes one line. Returns
    // the number of lines written.
    template <class Owner, class Sink>
    int tick(const uint32_t* keys, uint32_t buttons, const Context& c, uint64_t now_ms, Owner owner, Sink sink) {
        if (!enabled) return 0;
        int written = 0;
        char line[256];
        if (now_ms - window_ms >= 1000) {
            window_ms = now_ms;
            window_lines = 0;
            if (suppressed) {
                snprintf(line, sizeof(line), "LOG08 suppressed=%u (budget %u lines/s)", suppressed, budget_per_s);
                sink(line);
                ++written;
                suppressed = 0;
            }
        }
        for (int k = 0; k < key_count; ++k) {
            const int code = codes.code[k];
            const bool now = physical(keys, buttons, code);
            if (now == down[k]) continue;
            down[k] = now;
            if (now) {
                since_ms[k] = now_ms;
                ++presses;
            }
            if (window_lines >= budget_per_s) {
                ++suppressed;
                continue;
            }
            const std::string ct = code_text(code);
            if (now)
                snprintf(line, sizeof(line),
                         "LOG08 key=%s role=%s code=%s down ctx=%s owner=%s req=%d act=%d pause=%d mask=%u "
                         "gui=%d fp=%d drawn=%d scr=%d fg=%d",
                         label(k), role(k), ct.c_str(), context_text(c.input_ctx), owner(code), int(c.requested),
                         int(c.active), int(c.paused), c.pause_mask, int(c.gui), int(c.fp), int(c.drawn),
                         int(c.scripted), int(c.foreground));
            else
                snprintf(line, sizeof(line), "LOG08 key=%s role=%s code=%s up held_ms=%llu", label(k), role(k),
                         ct.c_str(), static_cast<unsigned long long>(now_ms - since_ms[k]));
            sink(line);
            ++written;
            ++window_lines;
        }
        return written;
    }
};
// Owner label for code in INPUT01 context ctx (0 GUI, 1 Action, 2 Classic: kja::InputContext and kja_input::Context
// agree).
inline const char* owner_label(const kja_input::Table& t, int ctx, int code) {
    if (ctx < 0 || ctx > 2 || code < 0 || code >= kja_input::key_count) return "-";
    return kja_input::owner_name(t.owners[size_t(ctx)][size_t(code)]);
}
inline Logger logger{}; // the bridge's instance (tests use their own)
} // namespace kja_keylog
