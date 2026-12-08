#pragma once
// PURE core (no Win32 call, no engine address is read). first_person_hud_native_FPHUD02_v001.h is the retail adapter
// and first_person_hud_bridge_FPHUD02_v001.inl the bridge glue.
//
// What it adds in JKA mode: 1 first person draws K2's OWN party portraits (leader + 2 companions with their VIT/FP
// bars, level-up/debilitated overlays and combat-effect stacks), the top-right menu bar (LBL_MENUBG + the 8 menu
// buttons) and the weapon-swap button, all through each control's current vtable Draw (native look, GUI mods honoured),
// only when the control is a loaded main-panel member with K2's own visible bit. Never the JKA HUD; TB_STEALTH stays
// HUD04's; HUD06 already fits portraits/toggles. 2 small KOTOR-font key caps in QUICKSLOT01's digit style: the resolved
// swap key (H) over the swap button, the resolved ChangeChar key (TAB) over the leader, the party-select keys (F2/F3)
// beside the companions, and the 8 menu keys under the menu buttons. Every cap is derived from the RESOLVED INPUT01
// table, never hard-coded (a rebind in swkotor2.ini follows). 3 party select keys (default F2 = portrait 2, F3 =
// portrait 3) -> K2's own portrait-click handler CSWGuiMainInterface::OnCharacterClicked 0x00752050 on that group's
// BTN_CHAR control (the same native path as a portrait click; it ends in
// CClientExoAppInternal::SwitchControlledPartyMember like Tab's CycleLivingPartyMembers). A bridge pre-filter (the
// QUICKSLOT01 pattern): the INPUT01 table, its signature and the JA binds stay byte-identical. 4 H stays K2's
// SwitchWeaps key (action265). Nothing here binds, swallows or remaps it; FPHUD02 only OBSERVES the press and confirms
// a real weapon-set swap from the published loadout (active <-> spare exchanged), then flashes the native swap-button
// highlight (i_swtchwpn2_p via the +0x48 bit0 hover flag, set only around our own draw) and the H cap.
//
//  - Party group i (0..2) = CSWGuiMainInterfaceChar at main+0x1F34+i*0xDE4, bound by Initialize(i+1) (ctor 0x00747210
//    loop): LBL_BACK +0x28, LBL_DEBILATATED +0x170, LBL_DISABLED +0x2B8 (never bound: the GUI names it LBL_DISABLE%d),
//    LBL_LEVELUP +0x400, LBL_CHAR +0x548, PB_VIT +0x690, PB_FORCE +0x7FC, BTN_CHAR +0xBF8. Initialize writes
//    BTN_CHAR+0x5C = i+1 and registers event 0x27 -> OnCharacterClicked. SetVisibilityAndEffectCounts writes every
//    member's +0x48 bit1.
//  - OnCharacterClicked(main, control) thiscall ret 4: returns unless [control+0x50]; portrait targeting (main+0x15230)
//    applies the pending item instead; index 1 opens Equip/LevelUp; index 2/3 -> SwitchControlledPartyMember(index-1 (1
//    if party < 3),1) behind the player-server-object checks.
//  - Menu: BTN_EQU +0xBA4C.. BTN_OPT +0xC6FC (stride 0x1D0; tooltip actions 0xD1..0xD8 = keymap actions 209..216),
//    LBL_MENUBG +0xC8CC; toggles TB_PAUSE +0xCB5C, TB_SOLO +0xCE24, TB_STEALTH +0xD0EC, BTN_SWAPWEAPONS +0xD3B4 (action
//    0x109 = 265).
//  - CSWGuiMainInterface::Draw 0x0074B3F0: UpdatePartyPortraits/UpdateControlPositions/menu pulses run BEFORE the
//    contents gate (g_DrawMainInterfaceContents 0x00A106DC that FPV01 zeroes in FP), so images, bars and visibility
//    stay current in FP; the gated block is DrawMiniMap, CSWGuiPanel::Draw, TargetActionMenu::Draw, floaty text, then
//    DrawCombatEffects 0x00745770 (thiscall(group, dt, leader) ret 8) for groups 0..2 after GuiPopViewport and before
//    GuiRestore3DProjection.
//  - BindControl 0x0040F620: stretch gui/800 x gui/600, then g_GuiLayoutScalingMode 1 (portraits, menu, toggles):
//    nearest-edge horizontal factor k = (4/3)/(W/H), vertical 1; a centred band at the bottom middle. bind_rect
//    reproduces it (+-1 px).
#include "keymap_INPUT01_v001.h"
#include "quickslot_core_QUICKSLOT01_v002.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace kja_fphud02 {
using kja_qs01::Rect;
using kja_qs01::valid;
using kja_qs01::overlaps;
using kja_qs01::contains;

// main-interface offsets ------------------------------------------------------------------------------
constexpr uint32_t CHAR_BASE = 0x1f34, CHAR_STRIDE = 0xde4;
constexpr unsigned PARTY_GROUPS = 3;
constexpr uint32_t M_BACK = 0x28, M_DEBIL = 0x170, M_DISABLED = 0x2b8, M_LEVELUP = 0x400, M_CHAR = 0x548, M_VIT = 0x690,
                   M_FORCE = 0x7fc, M_BTN = 0xbf8;
constexpr uint32_t CHAR_MEMBERS[8] = {M_BACK, M_DEBIL, M_DISABLED, M_LEVELUP, M_CHAR, M_VIT, M_FORCE, M_BTN};
constexpr uint32_t MENU_BASE = 0xba4c, MENU_STRIDE = 0x1d0, MENUBG = 0xc8cc;
constexpr unsigned MENU_BUTTONS = 8;
constexpr uint32_t TB_PAUSE = 0xcb5c, TB_SOLO = 0xce24, TB_STEALTH = 0xd0ec, SWAP = 0xd3b4;
constexpr uint32_t TARGETING_ACTIVE = 0x15230;
constexpr uint32_t CTL_EXTENT = 4, CTL_FLAGS = 0x48, CTL_ENABLED = 0x50, CTL_INDEX = 0x5c;
constexpr uint32_t PANEL_CONTROLS = 0x24, PANEL_COUNT = 0x28;
constexpr int MAX_CONTROLS = 1024;
inline constexpr uint32_t group_base(unsigned g) {
    return CHAR_BASE + g * CHAR_STRIDE;
}
inline constexpr uint32_t menu_off(unsigned i) {
    return MENU_BASE + i * MENU_STRIDE;
}
// BTN_EQU, BTN_INV, BTN_CHAR, BTN_ABI, BTN_MSG, BTN_JOU, BTN_MAP, BTN_OPT -> Equip, Inventory, Character,
// SkillsAndFeats, Messages, Quests, Map, Options.
inline constexpr int MENU_ACTION[MENU_BUTTONS] = {209, 210, 211, 212, 213, 214, 215, 216};
constexpr int SWAP_ACTION = 265, CHANGECHAR_ACTION = 206;

// configuration ------------
struct Config {
    bool party = true;               // first_person_hud_party
    bool menu = true;                // first_person_hud_menu (0 = no top-right menu bar in FP)
    bool swap = true;                // first_person_hud_swap (0 = no swap button in FP)
    bool toggles = false;            // first_person_hud_toggles (1 = also TB_PAUSE + TB_SOLO; off = no clutter)
    bool keycaps = true;             // first_person_hud_keycaps (0 = no key caps at all)
    bool menu_keys = true;           // first_person_hud_menu_keys (0 = no caps under the menu buttons)
    bool swap_feedback = true;       // first_person_hud_swap_feedback (0 = no highlight/flash on a confirmed swap)
    bool party_keys = true;          // party_select_keys (0 = F2/F3 untouched, nothing swallowed or dispatched)
    int party_key[2] = {0x3c, 0x3d}; // party_select_key2 / party_select_key3 (INPUT01 key names, default F2 / F3)
    unsigned swap_flash_ms = 300;    // first_person_hud_swap_flash_ms (100..2000)
    unsigned swap_answer_ms =
        1500; // a swap-key press with no swap within this window is logged as unanswered (cooldown/area)
    unsigned party_guard_ms = 1000; // party_select_guard_ms: at most one switch per window (0..5000)
    unsigned latch_ms = 500;        // a latched party press older than this at dispatch is dropped
    unsigned flash_ms = 220;        // a cap brightens this long after its key acted (QUICKSLOT01's digit flash)
    int label_alpha_pct = 55;       // QUICKSLOT01's quickslot_label_alpha (shared, so the caps match the digits)
};
inline bool draws_any(const Config& c) {
    return c.party || c.menu || c.swap || c.toggles;
}
inline unsigned clamp_ms(int v, unsigned lo, unsigned hi) {
    return v < int(lo) ? lo : unsigned(v) > hi ? hi : unsigned(v);
}

// draw allowlist ---------------------------------------------------------------------------------------------------
enum class Role : uint8_t { none = 0, party, menu, swap, toggle };
inline const char* role_name(Role r) {
    static const char* n[] = {"none", "party", "menu", "swap", "toggle"};
    return n[unsigned(r) < 5 ? unsigned(r) : 0];
}
// Which panel member FPHUD02 draws. TB_STEALTH stays HUD04's (never drawn twice); anything else (minimap, queue, quick
// bar, description, the target menu) is never ours.
inline Role role_of(uint32_t off, const Config& c) {
    if (c.party)
        for (unsigned g = 0; g < PARTY_GROUPS; ++g)
            for (auto m : CHAR_MEMBERS)
                if (off == group_base(g) + m) return Role::party;
    if (c.menu) {
        if (off == MENUBG) return Role::menu;
        for (unsigned i = 0; i < MENU_BUTTONS; ++i)
            if (off == menu_off(i)) return Role::menu;
    }
    if (c.swap && off == SWAP) return Role::swap;
    if (c.toggles && (off == TB_PAUSE || off == TB_SOLO)) return Role::toggle;
    return Role::none;
}
inline unsigned build_allow(const Config& c, uint32_t* out, unsigned cap) {
    unsigned n = 0;
    auto add = [&](uint32_t o) {
        if (role_of(o, c) != Role::none && n < cap) out[n++] = o;
    };
    for (unsigned g = 0; g < PARTY_GROUPS; ++g)
        for (auto m : CHAR_MEMBERS) add(group_base(g) + m);
    add(MENUBG);
    for (unsigned i = 0; i < MENU_BUTTONS; ++i) add(menu_off(i));
    add(SWAP);
    add(TB_PAUSE);
    add(TB_SOLO);
    add(TB_STEALTH);
    return n;
}
// Draw plan over the native panel array (CSWGuiPanel::Draw order = array order = GUI ID order): indices of the members
// to draw. Off[i] = member offset from the main interface (0xffffffff = null/foreign pointer), visible[i] = its +0x48
// bit1.
inline int plan(const uint32_t* off, const bool* visible, int count, const Config& c, int* out, int cap) {
    if (!off || !visible || count <= 0 || count > MAX_CONTROLS) return 0;
    int n = 0;
    for (int i = 0; i < count && n < cap; ++i)
        if (visible[i] && role_of(off[i], c) != Role::none) out[n++] = i;
    return n;
}

// layout model (BindControl 0x0040F620 + mode 1), stock mipc28x6_p reference extents -------------
struct Ref {
    const char* tag;
    uint32_t off;
    int id, x, y, w, h;
};
inline constexpr Ref REFS[] = {
    {"LBL_BACK1", group_base(0) + M_BACK, 3, 704, 520, 78, 78},
    {"LBL_DEBILATATED1", group_base(0) + M_DEBIL, 60, 707, 523, 72, 72},
    {"LBL_LEVELUP1", group_base(0) + M_LEVELUP, 61, 707, 523, 72, 72},
    {"LBL_CHAR1", group_base(0) + M_CHAR, 4, 707, 523, 72, 72},
    {"PB_VIT1", group_base(0) + M_VIT, 58, 677, 520, 39, 78},
    {"PB_FORCE1", group_base(0) + M_FORCE, 65, 771, 520, 39, 78},
    {"BTN_CHAR1", group_base(0) + M_BTN, 86, 707, 523, 72, 72},
    {"LBL_BACK2", group_base(1) + M_BACK, 33, 750, 482, 36, 36},
    {"LBL_DEBILATATED2", group_base(1) + M_DEBIL, 63, 752, 484, 32, 32},
    {"LBL_LEVELUP2", group_base(1) + M_LEVELUP, 70, 752, 484, 32, 32},
    {"LBL_CHAR2", group_base(1) + M_CHAR, 62, 752, 484, 32, 32},
    {"PB_VIT2", group_base(1) + M_VIT, 57, 737, 482, 18, 36},
    {"PB_FORCE2", group_base(1) + M_FORCE, 56, 781, 482, 18, 36},
    {"BTN_CHAR2", group_base(1) + M_BTN, 87, 752, 484, 32, 32},
    {"LBL_BACK3", group_base(2) + M_BACK, 2, 750, 443, 36, 36},
    {"LBL_DEBILATATED3", group_base(2) + M_DEBIL, 36, 752, 445, 32, 32},
    {"LBL_LEVELUP3", group_base(2) + M_LEVELUP, 37, 752, 445, 32, 32},
    {"LBL_CHAR3", group_base(2) + M_CHAR, 34, 752, 445, 32, 32},
    {"PB_VIT3", group_base(2) + M_VIT, 67, 737, 443, 18, 36},
    {"PB_FORCE3", group_base(2) + M_FORCE, 66, 781, 443, 18, 36},
    {"BTN_CHAR3", group_base(2) + M_BTN, 85, 752, 445, 32, 32},
    {"BTN_EQU", menu_off(0), 32, 544, 8, 28, 28},
    {"BTN_INV", menu_off(1), 31, 574, 8, 28, 28},
    {"BTN_CHAR", menu_off(2), 29, 604, 9, 26, 26},
    {"BTN_ABI", menu_off(3), 30, 635, 8, 28, 28},
    {"BTN_MSG", menu_off(4), 25, 669, 8, 28, 28},
    {"BTN_JOU", menu_off(5), 26, 702, 8, 28, 28},
    {"BTN_MAP", menu_off(6), 27, 734, 8, 28, 28},
    {"BTN_OPT", menu_off(7), 28, 763, 8, 28, 28},
    {"LBL_MENUBG", MENUBG, 20, 536, 4, 260, 36},
    {"TB_PAUSE", TB_PAUSE, 21, 656, 562, 36, 36},
    {"TB_SOLO", TB_SOLO, 17, 584, 562, 36, 36},
    {"TB_STEALTH", TB_STEALTH, 16, 548, 562, 36, 36},
    {"BTN_SWAPWEAPONS", SWAP, 22, 620, 562, 36, 36},
    // neighbours FPHUD02 must not collide with (HUD04 / QUICKSLOT01 own them)
    {"LBL_MOULDING3", 0x1dec, 1, 4, 528, 252, 68},
    {"BTN_ACTION0", 0x733c, 39, 12, 532, 36, 60},
    {"BTN_ACTION5", 0x733c + 5 * 0x750, 8, 212, 532, 36, 60},
};
inline const Ref* ref_for(uint32_t off) {
    for (const auto& r : REFS)
        if (r.off == off) return &r;
    return nullptr;
}
inline const Ref* ref_named(const char* tag) {
    for (const auto& r : REFS)
        if (!std::strcmp(r.tag, tag)) return &r;
    return nullptr;
}
// TransformGuiHorizontalCoordinate / ScaleGuiCoordinateFromNearestEdge for mode 1 (2 = left, 4 = centre).
inline double layout_x(double x, double y, int W, int H, int mode) {
    const double k = (4.0 / 3.0) / (double(W) / double(H));
    if (mode == 4 || (mode == 1 && y > H / 2.0 && x / W >= 0.4375 && x / W < 0.5625))
        return (x - W / 2.0) * k + W / 2.0;
    if (x < W / 2.0 || mode == 2) return x * k;
    return W - (W - x) * k;
}
inline Rect bind_rect(const Ref& r, int W, int H, int mode = 1) {
    const double sx = W / 800.0, sy = H / 600.0;
    int x = int(r.x * sx), y = int(r.y * sy), w = int(r.w * sx), h = int(r.h * sy);
    if (mode) {
        const double x0 = layout_x(x, y, W, H, mode), x1 = layout_x(double(x) + w, y, W, H, mode);
        x = int(x0);
        w = int(x1) - int(x0);
    }
    return {x, y, w, h};
}
// A bottom-band control moves up by the fitted shift (kja_hud06::in_bottom_band: centre below the middle).
inline bool bottom_band(const Rect& r, int gui_h) {
    return valid(r) && gui_h > 0 && 2 * r.y + r.h > gui_h;
}
inline Rect fitted(Rect r, int gui_h, int shift) {
    if (shift > 0 && bottom_band(r, gui_h)) r.y -= shift;
    return r;
}

// key caps -----------------------------------------------------------------------------------------------------------
enum Cap : int { CAP_SWAP = 0, CAP_CHANGE = 1, CAP_PARTY2 = 2, CAP_PARTY3 = 3, CAP_MENU = 4, CAPS = 12 };
// DIK of the K2-owned key whose resolved action (context ctx) is action<N>; -1 when unbound or not K2's.
inline int key_for_action(const kja_input::Table& t, int action, int ctx = kja_input::Action) {
    if (!t.valid) return -1;
    char p[16];
    std::snprintf(p, sizeof(p), "action%d:", action);
    for (int k = 1; k < 256; ++k)
        if (t.owners[ctx][k] == kja_input::K2 && t.action[ctx][k].rfind(p, 0) == 0) return k;
    return -1;
}
// Short cap text for a DIK (INPUT01 key names; long names abbreviated so a cap stays one short word).
inline void cap_text(int dik, char* out, size_t n) {
    if (!out || !n) return;
    out[0] = 0;
    if (dik <= 0 || dik >= kja_input::key_count) return;
    std::string s = kja_input::key_name(dik);
    static const struct {
        const char* from;
        const char* to;
    } abbrev[] = {{"ESCAPE", "ESC"},  {"BACKSPACE", "BKSP"},  {"SEMICOLON", ";"},  {"CAPSLOCK", "CAPS"},
                  {"LSHIFT", "SHFT"}, {"RSHIFT", "SHFT"},     {"LCTRL", "CTRL"},   {"RCTRL", "CTRL"},
                  {"LALT", "ALT"},    {"RALT", "ALT"},        {"SPACE", "SPC"},    {"ENTER", "ENT"},
                  {"UPARROW", "UP"},  {"DOWNARROW", "DN"},    {"LEFTARROW", "LT"}, {"RIGHTARROW", "RT"},
                  {"NUMLOCK", "NUM"}, {"SCROLLLOCK", "SCRL"}, {"KP_ENTER", "KPEN"}};
    for (const auto& a : abbrev)
        if (s == a.from) {
            s = a.to;
            break;
        }
    if (s.rfind("KP_", 0) == 0) s = "K" + s.substr(3);
    if (s.size() > 5) s.resize(5);
    std::snprintf(out, n, "%s", s.c_str());
}
struct CapTexts {
    char t[CAPS][8]{};
};
// Resolve every cap from the table (Action context, the JKA gameplay context). party_bound = claimed party keys mask.
inline CapTexts cap_texts(const kja_input::Table& t, const Config& c, unsigned party_bound) {
    CapTexts r{};
    cap_text(key_for_action(t, SWAP_ACTION), r.t[CAP_SWAP], 8);
    cap_text(key_for_action(t, CHANGECHAR_ACTION), r.t[CAP_CHANGE], 8);
    for (int i = 0; i < 2; ++i)
        if (c.party_keys && (party_bound & (1u << i))) cap_text(c.party_key[i], r.t[CAP_PARTY2 + i], 8);
    for (unsigned i = 0; i < MENU_BUTTONS; ++i) cap_text(key_for_action(t, MENU_ACTION[i]), r.t[CAP_MENU + i], 8);
    return r;
}
struct CapInputs {
    Rect screen;
    int line = 0;
    Rect swap;
    bool swap_shown = false;
    Rect leader_vit, leader_back;
    bool leader_shown = false;
    Rect member_back[2], member_vit[2];
    bool member_shown[2]{};
    Rect menu[MENU_BUTTONS];
    bool menu_shown[MENU_BUTTONS]{};
    Rect menubg;
};
struct CapLayout {
    Rect r[CAPS]{};
    bool ok[CAPS]{};
    unsigned shown = 0;
};
// want = bit per cap (config + text present). Caps sit beside their control like QUICKSLOT01's digits sit on the bar:
// one line high, a 1/8-line gap, read from the LIVE rects (HUD06's shift and the GUI size carry them). A cap that would
// leave the screen or overlap an earlier cap is dropped for that frame.
inline CapLayout cap_layout(const CapInputs& in, unsigned want) {
    CapLayout l{};
    if (!valid(in.screen) || in.line < 6 || in.line > 128) return l;
    const int line = in.line, gap = std::max(1, line / 8);
    auto put = [&](int cap, Rect r) {
        if (!(want & (1u << cap)) || !valid(r) || !contains(in.screen, r)) return;
        for (int j = 0; j < CAPS; ++j)
            if (l.ok[j] && overlaps(l.r[j], r)) return;
        l.r[cap] = r;
        l.ok[cap] = true;
        ++l.shown;
    };
    if (in.swap_shown && valid(in.swap)) put(CAP_SWAP, {in.swap.x, in.swap.y - gap - line, in.swap.w, line});
    if (in.leader_shown) {
        const Rect& a = valid(in.leader_vit) ? in.leader_vit : in.leader_back;
        if (valid(a)) put(CAP_CHANGE, {a.x, a.y - gap - line, std::max(a.w, 3 * line), line});
    }
    for (int i = 0; i < 2; ++i)
        if (in.member_shown[i]) {
            const Rect& b = in.member_back[i];
            const Rect& v = valid(in.member_vit[i]) ? in.member_vit[i] : b;
            if (valid(b) && valid(v)) {
                const int w = 2 * line;
                put(CAP_PARTY2 + i, {v.x - gap - w, b.y + (b.h - line) / 2, w, line});
            }
        }
    for (unsigned i = 0; i < MENU_BUTTONS; ++i)
        if (in.menu_shown[i] && valid(in.menu[i])) {
            const int top = valid(in.menubg) ? in.menubg.y + in.menubg.h : in.menu[i].y + in.menu[i].h;
            put(CAP_MENU + int(i), {in.menu[i].x, top + gap, in.menu[i].w, line});
        }
    return l;
}
inline unsigned cap_want(const Config& c, const CapTexts& t) {
    if (!c.keycaps) return 0;
    unsigned m = 0;
    for (int i = 0; i < CAPS; ++i) {
        if (!t.t[i][0]) continue;
        if (i == CAP_SWAP && !c.swap) continue;
        if ((i == CAP_CHANGE || i == CAP_PARTY2 || i == CAP_PARTY3) && !c.party) continue;
        if (i >= CAP_MENU && (!c.menu || !c.menu_keys)) continue;
        m |= 1u << i;
    }
    return m;
}

// weapon-set swap watch (H stays K2's; FPHUD02 only confirms) ---------------------------------------------------------
// K2 swaps slot CONTENTS (AIActionSwapWeaponSets 0x005DF920: 0x10/0x20 <-> 0x40000/0x80000); RequestWeaponSwap
// 0x0077DA50 sends only below its 1000-tick cooldown and when the area allows it. So a key press is not a swap: the
// published loadout is.
struct Loadout {
    bool valid = false;
    uint32_t player = 0, right = 0, left = 0, spare_right = 0, spare_left = 0;
};
inline bool same_items(const Loadout& a, const Loadout& b) {
    return a.right == b.right && a.left == b.left && a.spare_right == b.spare_right && a.spare_left == b.spare_left;
}
inline bool is_swap(const Loadout& a, const Loadout& b) {
    return a.valid && b.valid && a.player == b.player && b.right == a.spare_right && b.left == a.spare_left &&
           b.spare_right == a.right && b.spare_left == a.left && (a.right != a.spare_right || a.left != a.spare_left);
}
enum class SwapEv : uint8_t { none = 0, swapped, equip_change, player_change, unanswered };
inline const char* swap_ev_name(SwapEv e) {
    static const char* n[] = {"none", "swapped", "equip_change", "player_change", "unanswered"};
    return n[unsigned(e) < 5 ? unsigned(e) : 0];
}
struct SwapWatch {
    Loadout last{};
    uint64_t press_at = 0, flash_at = 0;
    unsigned presses = 0, swaps = 0, pressed_swaps = 0, unanswered = 0, equips = 0, players = 0;
    void press(uint64_t now) {
        ++presses;
        press_at = now ? now : 1;
    }
    SwapEv step(const Loadout& l, uint64_t now, unsigned answer_ms) {
        SwapEv e = SwapEv::none;
        if (l.valid && last.valid) {
            if (l.player != last.player) {
                e = SwapEv::player_change;
                ++players;
                press_at = 0;
            } else if (!same_items(l, last)) {
                if (is_swap(last, l)) {
                    e = SwapEv::swapped;
                    ++swaps;
                    if (press_at) ++pressed_swaps;
                    press_at = 0;
                    flash_at = now ? now : 1;
                } else {
                    e = SwapEv::equip_change;
                    ++equips;
                }
            }
        }
        last = l;
        if (e == SwapEv::none && press_at && now >= press_at && now - press_at > answer_ms) {
            e = SwapEv::unanswered;
            ++unanswered;
            press_at = 0;
        }
        return e;
    }
    bool flashing(uint64_t now, unsigned ms) const { return flash_at && now >= flash_at && now - flash_at < ms; }
};
// Presses of one DIK in a DirectInput packet (read only).
inline unsigned presses_of(const kja_qs01::Event* ev, uint32_t count, int dik) {
    unsigned n = 0;
    if (!ev || count > 256 || dik <= 0) return 0;
    for (uint32_t i = 0; i < count; ++i)
        if (int(ev[i].offset) == dik && (ev[i].data & 0x80)) ++n;
    return n;
}

// party select keys -------------------------------------------------------------------------------------------------
// Claim: a party key is taken only when NO context binds it (K2 action, JA or bridge binding, relocation, native
// dispatch) and it is none of the bridge's resolved hot keys (Live toggle, pause, debug/testkit keys). H (SwitchWeaps),
// TAB (ChangeChar), V (PartyActive), 2-7 (QUICKSLOT01), R (INTERACT01), F7/F8 (JA camera/style) and F10 (toggle) are
// therefore always refused.
struct Claim {
    unsigned bound = 0;
    int refused_key = -1;
    char why[112]{};
};
inline Claim party_claim(const kja_input::Table& t, const int key[2], const int* reserved, int n_reserved) {
    Claim r{};
    for (int i = 0; i < 2; ++i) {
        const int k = key[i];
        const char* why = nullptr;
        std::string what;
        if (!t.valid)
            why = "table_invalid";
        else if (k <= 0 || k >= 256)
            why = "unbound";
        else if (i == 1 && k == key[0])
            why = "duplicate";
        else {
            for (int c : {int(kja_input::Action), int(kja_input::Classic), int(kja_input::GUI)}) {
                if (why) break;
                if (t.owners[c][k] != kja_input::K2) {
                    why = "occupied";
                    what = std::string(kja_input::context_name(c)) + ":" + kja_input::owner_name(t.owners[c][k]);
                } else if (!t.action[c][k].empty()) {
                    why = "taken";
                    what = std::string(kja_input::context_name(c)) + ":" + t.action[c][k];
                } else if (t.native_action[c][k] >= 0) {
                    why = "native_dispatch";
                    what = kja_input::context_name(c);
                }
            }
            for (const auto& b : t.bindings)
                if (!why && b.key == k) {
                    why = "binding";
                    what = b.id;
                }
            for (int j = 0; j < n_reserved && !why; ++j)
                if (reserved[j] == k) {
                    why = "reserved";
                    what = "bridge hot key";
                }
        }
        if (why) {
            if (r.refused_key < 0) {
                r.refused_key = k;
                std::snprintf(r.why, sizeof(r.why), "%s:%s%s%s", kja_input::key_name(k).c_str(), why,
                              what.empty() ? "" : ":", what.c_str());
            }
            continue;
        }
        r.bound |= 1u << i;
    }
    return r;
}
struct PartyGate {
    kja_qs01::Gate base;
    bool live = false, resuming = false, switching = false;
};
enum class PBlock : uint8_t { none = 0, base, live_off, resuming, switching };
inline const char* pblock_name(PBlock b, kja_qs01::Block why) {
    switch (b) {
        case PBlock::none: return "none";
        case PBlock::base: return kja_qs01::block_name(why);
        case PBlock::live_off: return "live_off";
        case PBlock::resuming: return "resume_pending";
        case PBlock::switching: return "party_switch_pending";
    }
    return "?";
}
// QUICKSLOT01's gate with pause_keys forced off (a paused player clicks the portrait natively; FPV04 shows the full
// HUD), then the party-specific rules: Live must be running (no switch on top of a LIVEDROP/reverse re-entry).
inline PBlock party_gate(const PartyGate& g, kja_qs01::Block& why) {
    kja_qs01::Gate b = g.base;
    b.pause_keys = false;
    why = kja_qs01::gate(b);
    if (why != kja_qs01::Block::none) return PBlock::base;
    if (!g.live) return PBlock::live_off;
    if (g.resuming) return PBlock::resuming;
    if (g.switching) return PBlock::switching;
    return PBlock::none;
}
struct PartyLatch {
    uint64_t at[2]{};
    uint64_t last_fire = 0;
    unsigned latched = 0, merged = 0, fired = 0, dropped_closed = 0, dropped_stale = 0, refused_guard = 0,
             dropped_second = 0;
    void press(int i, uint64_t now) {
        if (i < 0 || i > 1) return;
        ++latched;
        if (at[i]) {
            ++merged;
            return;
        }
        at[i] = now ? now : 1;
    }
    unsigned pending() const { return (at[0] ? 1u : 0u) | (at[1] ? 2u : 0u); }
    // KjaFrame: every latched press is consumed once; at most ONE switch fires per frame (the first pending key) and
    // per guard window (a switch is a LIVEDROP + re-entry; a second request on top of it is never useful).
    int take(bool gate_open, uint64_t now, unsigned guard_ms, unsigned max_age_ms) {
        int out = -1;
        for (int i = 0; i < 2; ++i) {
            if (!at[i]) continue;
            const uint64_t t = at[i];
            at[i] = 0;
            if (!gate_open) {
                ++dropped_closed;
                continue;
            }
            if (now >= t && now - t > max_age_ms) {
                ++dropped_stale;
                continue;
            }
            if (out >= 0) {
                ++dropped_second;
                continue;
            }
            if (last_fire && now >= last_fire && now - last_fire < guard_ms) {
                ++refused_guard;
                continue;
            }
            out = i;
            last_fire = now ? now : 1;
            ++fired;
        }
        return out;
    }
};
// KjaKeyboard: gate open -> the PRESS of a claimed party key never reaches K2 and is latched; closed -> untouched.
inline uint32_t party_poll(kja_qs01::Event* ev, uint32_t count, bool gate_open, const int key[2], unsigned bound,
                           PartyLatch& latch, uint64_t now, unsigned& swallowed) {
    if (!gate_open || !bound || !ev || count > 256) return count;
    uint32_t n = 0;
    for (uint32_t i = 0; i < count; ++i) {
        int which = -1;
        for (int j = 0; j < 2; ++j)
            if ((bound & (1u << j)) && int(ev[i].offset) == key[j]) which = j;
        if (which >= 0 && (ev[i].data & 0x80)) {
            ++swallowed;
            latch.press(which, now);
            continue;
        }
        ev[n++] = ev[i];
    }
    return n;
}
inline unsigned party_presses(const kja_qs01::Event* ev, uint32_t count, const int key[2], unsigned bound) {
    unsigned m = 0;
    if (!ev || count > 256) return 0;
    for (uint32_t i = 0; i < count; ++i)
        for (int j = 0; j < 2; ++j)
            if ((bound & (1u << j)) && int(ev[i].offset) == key[j] && (ev[i].data & 0x80)) m |= 1u << j;
    return m;
}
// The portrait a key targets (key i -> group i+1 -> BTN_CHAR index i+2), read live by the adapter.
struct Portrait {
    bool readable = false, visible = false, enabled = false, targeting = false;
    int index = -1;
};
enum class PPick : uint8_t { run = 0, unreadable, targeting, no_member, mismatch, disabled };
inline const char* ppick_name(PPick p) {
    static const char* n[] = {"run", "unreadable", "portrait_targeting", "no_member", "layout_mismatch", "disabled"};
    return n[unsigned(p) < 6 ? unsigned(p) : 0];
}
inline PPick party_pick(const Portrait& p, int key_index) {
    if (!p.readable) return PPick::unreadable;
    if (p.targeting)
        return PPick::targeting; // a pending item use would be applied instead of a switch: never from a key
    if (!p.visible)
        return PPick::no_member; // party smaller than this slot (OnCharacterClicked would fall back to index 1)
    if (p.index != key_index + 2) return PPick::mismatch; // a GUI mod re-bound the group: never click a foreign control
    if (!p.enabled) return PPick::disabled;               // the handler's own [control+0x50] gate
    return PPick::run;
}
} // namespace kja_fphud02
