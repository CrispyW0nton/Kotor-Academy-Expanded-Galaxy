#pragma once
// Number keys 2-7 use the six bottom-left KOTOR quick slots in JKA mode without pausing, small KOTOR-styled digits sit
// above the bar, and the Force selector (HUD03) is restyled to the quick bar's own frame, arrows, slot size and
// palette. This header is PURE (no Win32 call, no engine address is read): gate, the keyboard-poll swallow + press
// latch, keymap eligibility, slot entry model, key operation, digit-overlay arming policy, label layout and the
// quick-bar-mirrored Force selector layout. quickslot_native_QUICKSLOT01_v002.h is the retail adapter.
//
// 4 poll/Latch: the press decision is made once, in KjaKeyboard, on DirectInput's own buffered press events; a tap
// whose down and up land between two frames is never lost, and K2 and the bridge can never both act on one press. 5
// op_for: with K2's AlternateActions modifier held, a key cycles the slot like K2's own hotkey (SelectNextSelfAction).
// 6 eligible: the INPUT01 table is no longer modified; A user-remapped key is never swallowed either.
//
// RE (retail swkotor2.exe sha256 306f3cf9..., read-only; research/quickslot01_v001/re and repair_v002/re).
//  - Quick slot group g (0..5) = CSWGuiMainInterfaceAction at main+0x733C+g*0x750: base BTN_ACTIONg +0, icon
//    LBL_ACTIONg (a CSWGuiButton) +0x1D0, BTN_ACTIONUPg +0x3A0, BTN_ACTIONDOWNg +0x570 (Initialize 0x00741940).
//  - A mouse click on a slot = event 0x27 on the ICON control -> CSWGuiMainInterface::OnActionButtonClicked 0x007516B0
//    (thiscall(main, control), ret 4): returns unless [control+0x50] != 0, reads [control+0x5C] and calls
//    ExecuteSelfAction
//    0x00751750(group, 0) for 0..5.
//  - ExecuteSelfAction (ret 8; its 2nd argument is never read): [0xA7FCC4] != 0 -> ClearAllActions 0x007523E0 first;
//    the entry whose ID equals main+0x1C7C+g*4 (else entry 0) of the list at main+0x78+g*0xC (count +0x7C, 0x3C bytes,
//    ID +8) runs its callback.
//  - K2's own hotkeys (in-game input switch 0x007B12C0): events 232/234/238/236 -> groups 0/1/2/3; with [0xA7FCC4] != 0
//    (written only by events 221/222 = the pressed state of the AlternateActions keys, 0x007B25F5) they call
//    SelectNextSelfAction 0x00752450(group) instead (0x007B2633..0x007B2676), else ExecuteSelfAction(group, 1).
//    SelectNextSelfAction: thiscall(main, group), ret 4; returns for group outside 0..5 or an empty list; with 2+
//    entries stores the next entry's ID (wrapping) in main+0x1C7C+g*4 and calls [main+0x1C]->0x004122A0(7)
//    0x007525C0). Groups 4 and 5 have no native hotkey.
//  - Group contents (BuildCreatureActionListByCategory 0x0077E650): 0 = personal powers/feats, 1 = medical items, 2 =
//    other (stims, shields), 3 = mines/grenades, 4 = behaviour modes, 5 = saber forms.
#include "keymap_INPUT01_v001.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace kja_qs01 {
constexpr int SLOTS = 6;
constexpr int DIK_FIRST = 0x03, DIK_LAST = 0x08; // physical keys "2".."7" (DIK_1 = 0x02 is the saber key)
inline int slot_for_dik(int dik) {
    return dik >= DIK_FIRST && dik <= DIK_LAST ? dik - DIK_FIRST : -1;
}
inline int dik_for_slot(int s) {
    return s >= 0 && s < SLOTS ? DIK_FIRST + s : -1;
}
inline char digit_for_slot(int s) {
    return s >= 0 && s < SLOTS ? char('2' + s) : '?';
}
// The stock K2 meaning of each of our keys in the Action context (keymap codes 78..83). A key whose resolved
// Action-context owner is K2 with one of these actions (or none) is ours to take; anything else is a user remap and is
// left alone.
inline constexpr const char* native_ids[SLOTS] = {"action228", "action230", "action232",
                                                  "action234", "action238", "action236"};
inline constexpr int native_event_group[SLOTS] = {-1, -1, 0,
                                                  1,  2,  3}; // what K2 itself did with the key (-1 = target action)

struct Config {
    bool keys = true; // [kja] quickslot_keys
    bool pause_keys =
        true;           // [kja] quickslot_pause_keys (0 = in a plain player pause the keys keep K2's native meaning)
    bool labels = true; // [kja] quickslot_labels (0 = no digits above the bar)
    bool force_style = true;  // [kja] force_selector_style
    bool alt_cycles = true;   // [kja] quickslot_alt_cycles
    int label_alpha_pct = 55; // [kja] quickslot_label_alpha (15..100)
    unsigned guard_ms = 120;  // [kja] quickslot_guard_ms: one native action per slot per guard window
    unsigned latch_ms =
        500; // a latched press older than this at dispatch is dropped (a frame stall, never a late action)
    unsigned flash_ms = 220; // digit brightens for this long after its key fired
};
inline int clamp_alpha(int pct) {
    return pct < 15 ? 15 : pct > 100 ? 100 : pct;
}

// gate -----------------------------------------------------------------------------------------------------------
// Every input is a value the bridge already samples (kja_script::Sample + host + two native flags).
struct Gate {
    bool keys = true, pause_keys = true, native_ok = false, requested = false, action_mode = false, foreground = false,
         player_valid = false;
    bool gui = false, console = false, popup = false, party = false, approach = false, server_dialogue = false,
         client_dialogue = false;
    bool cutscene = false, movie = false, stunt = false, loading = false, no_world = false, fault = false,
         pause = false;
};
enum class Block : uint8_t {
    none = 0,
    disabled,
    native,
    not_requested,
    classic,
    background,
    no_player,
    loading,
    scene,
    dialogue,
    console,
    popup,
    gui,
    party,
    paused
};
inline const char* block_name(Block b) {
    static const char* n[] = {
        "none",    "disabled", "native_unqualified", "jka_off", "kotor_mode",   "background", "no_player",
        "loading", "scene",    "dialogue",           "console", "action_popup", "gui",        "party",
        "paused"};
    const auto i = unsigned(b);
    return i < sizeof(n) / sizeof(n[0]) ? n[i] : "?";
}
// Order matters only for the reported reason; any non-none result closes the gate.
inline Block gate(const Gate& g) {
    if (!g.keys) return Block::disabled;
    if (!g.native_ok) return Block::native;
    if (!g.requested) return Block::not_requested;
    if (!g.action_mode) return Block::classic; // KOTOR (Classic) mode keeps K2's own hotkeys
    if (!g.foreground) return Block::background;
    if (g.fault || g.no_world || !g.player_valid) return Block::no_player;
    if (g.loading) return Block::loading;
    if (g.movie || g.cutscene || g.stunt || g.approach) return Block::scene;
    if (g.server_dialogue || g.client_dialogue) return Block::dialogue; // 1-9 pick dialogue replies natively
    if (g.console) return Block::console;
    if (g.popup) return Block::popup;
    if (g.gui) return Block::gui; // any modal panel (menus, containers, text entry)
    if (g.party) return Block::party;
    if (g.pause && !g.pause_keys) return Block::paused; // plain player pause: K2 queues the action exactly like a click
    return Block::none;
}
inline bool open(const Gate& g) {
    return gate(g) == Block::none;
}

// keyboard poll: swallow + press latch (KjaKeyboard) -> dispatch (KjaFrame) --------------------------------------
// x86 DIDEVICEOBJECTDATA (same layout as kja::KeyEvent).
struct Event {
    uint32_t offset, data, timestamp, sequence, appdata;
};
static_assert(sizeof(Event) == 20, "DirectInput x86 event ABI");
// One decision per press, made where K2 would receive it. Gate open: the PRESS of a claimed key never reaches K2's
// buffered keyboard and is latched for KjaFrame. Gate closed: the stream is untouched and nothing is latched, so a
// dialogue reply digit can never also fire a slot, and a key held through a menu cannot fire when the menu closes
// (DirectInput's buffered data has no auto-repeat: one press event per physical press). Releases always pass (a release
// without a press is a no-op in K2: the hotkey cases test the pressed value). A key whose claim was refused (user remap
// / JA bind) is never touched.
struct Latch {
    uint64_t at[SLOTS]{};
    uint64_t last_fire[SLOTS]{};
    unsigned latched = 0, merged = 0, fired = 0, dropped_closed = 0, dropped_stale = 0, refused_guard = 0;
    void press(int s, uint64_t now) {
        if (s < 0 || s >= SLOTS) return;
        ++latched;
        if (at[s]) {
            ++merged;
            return;
        }
        at[s] = now ? now : 1;
    }
    unsigned pending() const {
        unsigned m = 0;
        for (int s = 0; s < SLOTS; ++s)
            if (at[s]) m |= 1u << s;
        return m;
    }
    // KjaFrame: every latched slot is consumed exactly once. gate_open is a FRESH gate (not the frame-start sample): a
    // press latched just before a menu/dialogue/load opened is dropped (nobody acts) rather than fired into the new
    // state.
    unsigned take(bool gate_open, uint64_t now, unsigned guard_ms, unsigned max_age_ms) {
        unsigned out = 0;
        for (int s = 0; s < SLOTS; ++s) {
            if (!at[s]) continue;
            const uint64_t t = at[s];
            at[s] = 0;
            if (!gate_open) {
                ++dropped_closed;
                continue;
            }
            if (now >= t && now - t > max_age_ms) {
                ++dropped_stale;
                continue;
            }
            if (last_fire[s] && now >= last_fire[s] && now - last_fire[s] < guard_ms) {
                ++refused_guard;
                continue;
            }
            out |= 1u << s;
            last_fire[s] = now ? now : 1;
            ++fired;
        }
        return out;
    }
};
// Returns the new event count. Claimed = bit s set when key (DIK_FIRST+s) is ours (eligible).
inline uint32_t poll(Event* ev, uint32_t count, bool gate_open, unsigned claimed, Latch& latch, uint64_t now,
                     unsigned& swallowed) {
    if (!gate_open || !claimed || !ev || count > 256) return count;
    uint32_t n = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const int s = slot_for_dik(int(ev[i].offset));
        if (s >= 0 && (claimed & (1u << s)) && (ev[i].data & 0x80)) {
            ++swallowed;
            latch.press(s, now);
            continue;
        }
        ev[n++] = ev[i];
    }
    return n;
}
// Presses of claimed keys in a packet (for the "press refused reason=" log while the gate is closed).
inline unsigned presses(const Event* ev, uint32_t count, unsigned claimed) {
    unsigned m = 0;
    if (!ev || count > 256) return 0;
    for (uint32_t i = 0; i < count; ++i) {
        const int s = slot_for_dik(int(ev[i].offset));
        if (s >= 0 && (claimed & (1u << s)) && (ev[i].data & 0x80)) m |= 1u << s;
    }
    return m;
}

// keymap eligibility (the resolved INPUT01 table is NOT modified) ------------------------------------------------
// Per key: claimed when its Action-context owner is K2 with its stock action (or none) and no native dispatch; refused
// (left alone: no swallow, no digit) for a non-default K2 action, a native dispatch, or a JA/Bridge binding.
struct BindResult {
    unsigned bound = 0;
    int refused_key = -1;
    char why[96]{};
};
inline BindResult eligible(const kja_input::Table& t) {
    BindResult r{};
    if (!t.valid) {
        strcpy_s(r.why, "table_invalid");
        return r;
    }
    for (int s = 0; s < SLOTS; ++s) {
        const int k = dik_for_slot(s);
        const std::string& a = t.action[kja_input::Action][k];
        bool stock = a.empty();
        for (const char* id : native_ids) {
            const size_t n = std::strlen(id);
            stock |= a.size() > n && a.compare(0, n, id) == 0 && a[n] == ':';
        }
        const char* why = nullptr;
        if (t.owners[kja_input::Action][k] != kja_input::K2)
            why = "occupied";
        else if (t.native_action[kja_input::Action][k] >= 0)
            why = "native_dispatch";
        else if (!stock)
            why = "remapped";
        if (why) {
            if (r.refused_key < 0) {
                r.refused_key = k;
                sprintf_s(r.why, "%s:%s", why, a.empty() ? "-" : a.c_str());
            }
            continue;
        }
        r.bound |= 1u << s;
    }
    return r;
}

// slot entry model (mirror of ExecuteSelfAction's selection, for labels/logs/tests; K2 itself selects natively) ------
struct Entry {
    uint32_t id = 0;
    uint32_t flags = 0;
};
struct Slot {
    int count = 0;
    uint32_t selected = 0;
    const Entry* entries = nullptr;
    bool icon_enabled = true;
    int group_id = -1;
};
enum class Pick : uint8_t { run = 0, empty, disabled, mismatch, single };
inline const char* pick_name(Pick p) {
    static const char* n[] = {"run", "empty", "disabled", "layout_mismatch", "single_entry"};
    return n[unsigned(p) < 5 ? unsigned(p) : 0];
}
// Which entry index a click (and our key) runs: the one with the selected ID, else entry 0.
inline int entry_index(const Slot& s) {
    if (s.count <= 0 || !s.entries) return -1;
    for (int i = 0; i < s.count; ++i)
        if (s.entries[i].id == s.selected) return i;
    return 0;
}
inline Pick pick(const Slot& s, int group) {
    if (s.group_id != group) return Pick::mismatch; // a GUI mod re-bound the group: never click a foreign control
    if (!s.icon_enabled) return Pick::disabled;     // OnActionButtonClicked's own [control+0x50] gate
    if (s.count <= 0 || !s.entries) return Pick::empty;
    return Pick::run;
}
// What a key does. K2's own hotkeys cycle the slot while the AlternateActions modifier [0xA7FCC4] is held and execute
// it otherwise.
enum class Op : uint8_t { click = 0, cycle };
inline const char* op_name(Op o) {
    return o == Op::cycle ? "cycle" : "click";
}
inline Op op_for(bool alt_held, bool alt_cycles) {
    return alt_held && alt_cycles ? Op::cycle : Op::click;
}
// SelectNextSelfAction ignores the icon's enabled state (K2's hotkey does not test it); it changes nothing below 2
// entries.
inline Pick pick_cycle(const Slot& s, int group) {
    if (s.group_id != group) return Pick::mismatch;
    if (s.count <= 0 || !s.entries) return Pick::empty;
    if (s.count < 2) return Pick::single;
    return Pick::run;
}
// The entry SelectNextSelfAction selects (model; K2 writes it natively): the one after the selected ID, wrapping; an
// unknown selection (or -1) selects entry 1, as the native code's "no match" path does (0x00752578..0x00752593).
inline int next_index(const Slot& s) {
    if (s.count < 2 || !s.entries) return -1;
    for (int i = 0; i < s.count; ++i)
        if (s.entries[i].id == s.selected) return i + 1 < s.count ? i + 1 : 0;
    return 1;
}

// digit overlay arming -------------------------------------------------------------------------------------------
// The digits draw from the main interface's Render slot (14) of HUD02's bridge-owned main vtable copy (the
// VERT05/MODCOV01 pattern). Routing Render through that copy also routes it through HUD02 main_render, whose third
// branch (neither the FP HUD nor a fresh HUD02 frame) hands the HUD back to K2 with kja_hud_apply(false)
// (hud_target_FPV01_v003.h main_render). That is harmless only when K2 already has its HUD this frame. KjaFrame applies
// kja_hud (hide K2's combat UI) BEFORE the digit tick, so hud_hiding = kja_hud's current swap count > 0 is exact for
// the coming Render.
//  - copy already armed (HUD02 live frame, FPV01 first-person HUD, a VERT05/MODCOV01 notice): chain the slot only; the
//    Render path is the one they chose.
//  - native vtable and kja_hud hides nothing (3P pause, GUI handoffs): arm; main_render's hand-back is a no-op.
//  - native vtable while kja_hud hides (INT04 lease, HUD02's 4-frame debounce): leave it native.
enum class Arm : uint8_t { none = 0, chain, arm };
inline const char* arm_name(Arm a) {
    return a == Arm::arm ? "arm" : a == Arm::chain ? "chain" : "none";
}
struct ArmInputs {
    bool labels = false, vt_native = false, vt_copy = false, hud_hiding = false;
};
inline Arm overlay_arm(const ArmInputs& a) {
    if (!a.labels) return Arm::none;
    if (a.vt_copy) return Arm::chain;
    if (a.vt_native && !a.hud_hiding) return Arm::arm;
    return Arm::none;
}

// geometry -------------------------------------------------------------------------------------------------------
struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
};
inline bool valid(const Rect& r) {
    return r.w > 0 && r.h > 0 && r.w <= 16384 && r.h <= 16384 && r.x >= -16384 && r.x <= 16384 && r.y >= -16384 &&
           r.y <= 16384;
}
inline bool overlaps(const Rect& a, const Rect& b) {
    return valid(a) && valid(b) && a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}
inline bool contains(const Rect& a, const Rect& b) {
    return valid(a) && valid(b) && b.x >= a.x && b.y >= a.y && b.x + b.w <= a.x + a.w && b.y + b.h <= a.y + a.h;
}
inline Rect unite(const Rect& a, const Rect& b) {
    if (!valid(a)) return b;
    if (!valid(b)) return a;
    const int x = std::min(a.x, b.x), y = std::min(a.y, b.y);
    return {x, y, std::max(a.x + a.w, b.x + b.w) - x, std::max(a.y + a.h, b.y + b.h) - y};
}

// Digits above the bar: one line-height label centred over each slot frame, sitting on the moulding's top edge. The
// rects are read live every frame, so HUD06's work-area shift and K2's resolution/GUI scale carry the digits with the
// bar.
struct LabelLayout {
    bool shown = false;
    Rect digit[SLOTS];
    bool slot_ok[SLOTS]{};
};
inline LabelLayout label_layout(const Rect& screen, const Rect* base, const Rect& moulding, int line) {
    LabelLayout l{};
    if (!valid(screen) || line < 6 || line > 128) return l;
    const int top = valid(moulding) ? moulding.y : base[0].y;
    const int gap = std::max(1, line / 8);
    for (int s = 0; s < SLOTS; ++s) {
        if (!valid(base[s])) continue;
        const Rect r{base[s].x, top - gap - line, base[s].w, line};
        if (!contains(screen, r)) continue;
        l.digit[s] = r;
        l.slot_ok[s] = true;
        l.shown = true;
    }
    return l;
}
// K2's LBL_ACTIONDESC (hover/failure text above the bar). It is on screen only when its draw is not HUD02's stub (or
// the FP minimal HUD draws it), its visible bit (+0x48 & 2) is set, its text alpha (+0x118) is above 0.05 AND it holds
// text.
struct Desc {
    bool drawn = false, visible = false, has_text = false;
    float alpha = 0.f;
    Rect extent;
};
inline bool desc_shows(const Desc& d) {
    return d.drawn && d.visible && d.has_text && d.alpha > .05f && valid(d.extent);
}
// A shown K2 description wins over the digits it covers for that frame.
inline void yield_to(LabelLayout& l, const Rect& description) {
    for (int s = 0; s < SLOTS; ++s)
        if (l.slot_ok[s] && overlaps(l.digit[s], description)) l.slot_ok[s] = false;
}
// Alpha of one digit: low at rest, dimmer for an empty slot, full for flash_ms after its key fired.
inline float digit_alpha(int pct, bool empty, uint64_t fired_at, uint64_t now, unsigned flash_ms) {
    const float base = float(clamp_alpha(pct)) / 100.f;
    if (fired_at && now >= fired_at && now - fired_at < flash_ms) return 1.f;
    return empty ? base * .55f : base;
}
// KOTOR GUI ALIGNMENT: CSWGuiTextParams::SetAlignment 0x00416FA0 keeps bits 0..5 at params+0x38 and passes them to
// CAurGUIStringInternal slot 7 (+0x5A); RenderWithOpacity 0x0047B500 centres vertically when (a & 0x38) == 0x10 and
// horizontally when (a & 7) == 2 (right when 4). 18 = 0x12 = centre/centre.
constexpr int ALIGN_CENTRE = 0x12;
constexpr bool align_h_centre(int a) {
    return (a & 7) == 2;
}
constexpr bool align_v_centre(int a) {
    return (a & 0x38) == 0x10;
}
static_assert(align_h_centre(ALIGN_CENTRE) && align_v_centre(ALIGN_CENTRE) && ALIGN_CENTRE == 18,
              "KOTOR ALIGNMENT 18 = centred both ways");

// Force selector, quickbar style (HUD03 restyle) -------------------------------------------------------------------
// Live native rects (GUI pixels of the main panel): quick slot 0 and 1 bases (size + pitch), slot 0 icon/up/down (their
// offsets inside the frame), LBL_MOULDING3 (the dark panel + teal frame of the quick bar), visible bottom-row controls
// and the action-queue reservation. The selector becomes a mirrored quick-bar segment on the right: the same moulding,
// n slots
// of the same size and pitch (prev | current | next), the native up/down arrows inside the current slot exactly where a
// multi-entry quick slot has them, the Force key letter above the current slot like the digits, and the power name/cost
// line(s) above that (where K2 shows its own action description). The GL fallback uses the same layout.
struct ForceInputs {
    Rect screen, base0, base1, icon0, up0, down0, moulding, queue;
    const Rect* blockers = nullptr;
    int blocker_count = 0; // visible native controls (any band; filtered here)
    int line = 0;
    int max_slots = 3;
};
struct ForceLayout {
    bool shown = false;
    const char* why = "";
    int slots = 0, pitch = 0, center = 0;
    Rect panel, slot[3], icon_base, clip, up, down, key, caption, refusal;
};
inline ForceLayout force_layout(const ForceInputs& in) {
    ForceLayout l{};
    if (!valid(in.screen) || in.screen.w < 320 || in.screen.h < 240) {
        l.why = "screen";
        return l;
    }
    if (!valid(in.base0) || !valid(in.icon0) || !valid(in.up0) || !valid(in.down0)) {
        l.why = "slot donors";
        return l;
    }
    if (in.line < 6 || in.line > 128) {
        l.why = "font";
        return l;
    }
    const int sw = in.base0.w, sh = in.base0.h;
    int pitch = valid(in.base1) && in.base1.x - in.base0.x >= sw && in.base1.x - in.base0.x <= 2 * sw
                    ? in.base1.x - in.base0.x
                    : sw + std::max(2, sw / 12);
    // Moulding margins measured on the real quick bar (slot 0's frame inside LBL_MOULDING3); a missing moulding gets a
    // thin native-proportioned margin so the frame still reads as the same family.
    int ml = std::max(2, sw / 16), mt = std::max(2, sh / 16), mb = mt, mr = ml;
    const bool have_mould = valid(in.moulding) && contains(in.moulding, in.base0);
    if (have_mould) {
        ml = in.base0.x - in.moulding.x;
        mt = in.base0.y - in.moulding.y;
        mb = in.moulding.y + in.moulding.h - (in.base0.y + sh);
        mr = ml;
        ml = std::clamp(ml, 0, sw);
        mt = std::clamp(mt, 0, sh);
        mb = std::clamp(mb, 0, sh);
        mr = std::clamp(mr, 0, sw);
    }
    const int pad = std::max(2, int(std::lround(in.screen.h / 270.f)));
    const int y = have_mould ? in.moulding.y : in.base0.y - mt;
    const int h = mt + sh + mb;
    if (y < in.screen.y || y + h > in.screen.y + in.screen.h) {
        l.why = "row outside screen";
        return l;
    }
    // Blocked x-intervals inside the selector's row band.
    Rect blocks[80];
    int nb = 0;
    auto block = [&](const Rect& r) {
        if (nb < 80 && valid(r) && r.y < y + h && y < r.y + r.h) blocks[nb++] = r;
    };
    if (have_mould) block(in.moulding);
    block(in.queue);
    for (int i = 0; i < in.blocker_count && in.blockers; ++i) block(in.blockers[i]);
    std::sort(blocks, blocks + nb, [](const Rect& a, const Rect& b) { return a.x < b.x; });
    const int mid = in.screen.x + in.screen.w / 2;
    for (int n = std::clamp(in.max_slots, 1, 3); n >= 1; n -= 2) {
        const int w = ml + sw + (n - 1) * pitch + mr;
        // Walk the gaps left to right and keep the right-most one that fits and ends in the right half.
        int best_right = -1;
        int cursor = in.screen.x;
        auto consider = [&](int gl, int gr) {
            if (gr - gl >= w + 2 * pad && gr > mid) best_right = gr;
        };
        for (int i = 0; i < nb; ++i) {
            consider(cursor, blocks[i].x);
            cursor = std::max(cursor, blocks[i].x + blocks[i].w);
        }
        consider(cursor, in.screen.x + in.screen.w);
        if (best_right < 0) continue;
        l.slots = n;
        l.pitch = pitch;
        l.center = n / 2;
        l.panel = {best_right - pad - w, y, w, h};
        for (int i = 0; i < n; ++i) l.slot[i] = {l.panel.x + ml + i * pitch, y + mt, sw, sh};
        const Rect& c = l.slot[l.center];
        l.icon_base = {in.icon0.x - in.base0.x, in.icon0.y - in.base0.y, in.icon0.w,
                       in.icon0.h}; // offset inside a frame
        l.clip = {l.slot[0].x, c.y, l.slot[n - 1].x + sw - l.slot[0].x, sh};
        l.up = {c.x + in.up0.x - in.base0.x, c.y + in.up0.y - in.base0.y, in.up0.w, in.up0.h};
        l.down = {c.x + in.down0.x - in.base0.x, c.y + in.down0.y - in.base0.y, in.down0.w, in.down0.h};
        const int kgap = std::max(1, in.line / 8);
        l.key = {c.x, y - kgap - in.line, sw, in.line};
        const int cw = std::max(w, int(std::lround(260.f * in.screen.h / 1080.f)));
        int cx = l.panel.x + w / 2 - cw / 2;
        cx = std::clamp(cx, in.screen.x, in.screen.x + in.screen.w - cw);
        l.caption = {cx, l.key.y - kgap - 2 * in.line, cw, 2 * in.line};
        l.refusal = {cx, l.caption.y - kgap - in.line, cw, in.line};
        l.shown = contains(in.screen, l.panel) && contains(in.screen, l.refusal) && contains(in.screen, l.up) &&
                  contains(in.screen, l.down);
        l.why = l.shown ? "" : "outside screen";
        return l;
    }
    l.why = "no free gap on the right of the bottom row";
    return l;
}

// KOTOR II HUD palette. Teal = LBL_ACTIONDESC's own TEXT COLOR in mipc28x6_p, i.e. the colour K2 prints its quick-slot
// descriptions in. Arrow chevrons olive ~(110,108,86) = texture x K2's muted action-border tint (0.4,0.4,0.3) at
// 0x00A7FD4C (SetHudActionGroupHighlighted 0x007468E0). The GL fallback uses all of them; the native path draws K2's
// own textures/tints and only sets the digits' text colour.
struct Palette {
    float teal[3] = {.102f, .698f, .549f}, frame[3] = {.20f, .43f, .37f}, arrow[3] = {.43f, .42f, .34f},
          fill[4] = {.01f, .04f, .035f, .80f};
};
inline constexpr Palette palette{};
} // namespace kja_qs01
