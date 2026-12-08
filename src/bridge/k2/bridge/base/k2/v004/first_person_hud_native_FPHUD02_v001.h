#pragma once
// Retail adapter for first_person_hud_FPHUD02_v001.h. Included from first_person_hud_bridge_FPHUD02_v001.inl after
// force_selector_native_HUD03_v002.h and quickslot_native_QUICKSLOT01_v002.h (it reuses HUD03's qualified native GUI
// API: allocator, label clone, text, alignment, viewport push/pop, per-control draw, and QUICKSLOT01's K2 text-colour
// setter 0x00417140). No detour, no .text write, no GUI resource, vtable, control list or visibility-bit write. The
// only engine writes.
//  - BTN_SWAPWEAPONS +0x48 bit0 (the native hover/highlight flag CSWGuiButton::Draw 0x0041A0A0 reads) is set for the
//    duration of OUR draw call of that button while a confirmed swap flashes, and restored to its saved value in a
//    __finally.
//  - the bridge-owned key-cap labels (LBL_ACTIONDESC clones, never registered with a panel, never hit-tested, freed on
//    hide).
// Native calls: each drawn control's current vtable +0x38, DrawCombatEffects 0x00745770 (thiscall(group,dt,leader), ret
// 8) and, for a party key, OnCharacterClicked 0x00752050 (thiscall(main, BTN_CHAR control), ret 4). Every read is
// frame-local and SEH-guarded; a fault disables the faulting part (drawing, caps or party keys) and is reported once.
#include "first_person_hud_FPHUD02_v001.h"
#include <windows.h>
#include <cstdio>

namespace kja_fphud02_native {
using kja_hud03_native::field;
using Rect = kja_hud03_native::Rect;
namespace core = kja_fphud02;
struct Api {
    void(__thiscall* effects)(uintptr_t, float,
                              int) = reinterpret_cast<decltype(effects)>(0x00745770); // DrawCombatEffects, ret 8
    void(__thiscall* clicked)(uintptr_t,
                              uintptr_t) = reinterpret_cast<decltype(clicked)>(0x00752050); // OnCharacterClicked, ret 4
};
inline Api fapi; // (HUD03's kja_hud03_native::api is the GUI API used below)
struct Stats {
    unsigned draws = 0, party = 0, menu = 0, swap = 0, toggles = 0, effects = 0, flash_draws = 0, entries = 0,
             faults = 0, label_draws = 0, label_builds = 0, label_faults = 0, dispatched = 0, refused = 0,
             dispatch_faults = 0;
};
inline Stats stats;
struct State {
    core::Config cfg;
    core::CapTexts texts;
    unsigned want = 0; // caps wanted (config + resolved text)
    bool fault = false, label_fault = false, party_fault = false;
    DWORD thread = 0;
    kja_hud03_native::Owned cap[core::CAPS]{};
    uint64_t style = 0;
    uintptr_t built_mi = 0;
    uint64_t cap_fired[core::CAPS]{};
    bool swap_flash = false;
    float rgb[3] = {kja_qs01::palette.teal[0], kja_qs01::palette.teal[1], kja_qs01::palette.teal[2]};
    unsigned last_drawn = 0, last_party = 0, last_menu = 0, last_swap = 0, last_caps = 0;
    void (*report)(const char*) = nullptr;
};
inline State st;
inline void note(const char* s) {
    if (st.report) st.report(s);
}
constexpr uint32_t ACTIONDESC = 0xa66c, TEXT_PARAMS = 0xf0, TEXT_ALPHA = 0x28;
inline uint32_t off_of(uintptr_t mi, uintptr_t p) {
    return p && p >= mi && p - mi < 0x20000 ? uint32_t(p - mi) : 0xffffffffu;
}
inline bool visible(uintptr_t p) {
    return (field<uint32_t>(p, core::CTL_FLAGS) & 2u) != 0;
}
inline kja_qs01::Rect rect_of(uintptr_t p) {
    return visible(p) ? field<kja_qs01::Rect>(p, core::CTL_EXTENT) : kja_qs01::Rect{};
}
inline void draw_member(uintptr_t p, float dt) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, float)>(field<uintptr_t>(field<uintptr_t>(p, 0), 0x38))(p, dt);
}
// The confirmed-swap flash: K2's own highlight art, only for our draw call; the saved bit0 always comes back (K2's own
// hover writes it in pause, so restore the SAVED value, never a constant).
inline void draw_swap(uintptr_t p, float dt, bool flash) {
    if (!flash) {
        draw_member(p, dt);
        return;
    }
    auto& f = field<uint32_t>(p, core::CTL_FLAGS);
    const uint32_t saved = f & 1u;
    f |= 1u;
    __try {
        draw_member(p, dt);
        ++stats.flash_draws;
    } __finally {
        f = (f & ~1u) | saved;
    }
}

// key caps (QUICKSLOT01 digit style: LBL_ACTIONDESC clones, K2 HUD font, teal through K2's setter, ALIGNMENT 18) -------
inline void caps_dispose() {
    for (auto& c : st.cap) {
        const auto p = c.p;
        c.p = 0;
        if (p) {
            __try {
                reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(field<uintptr_t>(field<uintptr_t>(p, 0), 0))(p, 1);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                st.label_fault = true;
                ++stats.label_faults;
                note("FPHUD02 key-cap cleanup fault; caps disabled");
            }
        }
    }
    st.style = 0;
    st.built_mi = 0;
}
inline void caps_hide() {
    if (!st.thread || GetCurrentThreadId() != st.thread) return;
    caps_dispose();
}
inline bool caps_prepare(uintptr_t mi) {
    using namespace kja_hud03_native;
    const auto donor = mi + ACTIONDESC;
    if (!qualified(mi, donor, true)) return false;
    uint64_t key = hash_bytes(1469598103934665603ull, donor + TEXT_PARAMS + 0xc, 16);
    key = hash_bytes(key, donor + TEXT_PARAMS + 0x3c, 16);
    if (st.style == key && st.built_mi == mi) return true;
    caps_dispose();
    if (st.label_fault) return false;
    for (int i = 0; i < core::CAPS; ++i) {
        if (!(st.want & (1u << i))) continue;
        const Rect r = field<Rect>(donor, 4);
        clone(st.cap[i], donor, true, Rect{r.x, r.y, std::max(1, r.w), std::max(1, r.h)});
        const auto p = st.cap[i].p;
        set_text(p + TEXT_PARAMS, st.texts.t[i]);
        kja_hud03_native::api.align(p + TEXT_PARAMS, kja_qs01::ALIGN_CENTRE);
        kja_qs01_native::qapi.set_color(p + TEXT_PARAMS, st.rgb);
    }
    st.style = key;
    st.built_mi = mi;
    ++stats.label_builds;
    note("FPHUD02 key caps cloned from LBL_ACTIONDESC (K2 HUD font, teal via 0x00417140, ALIGNMENT 18)");
    return true;
}
// Live rects -> cap inputs (only visible controls count).
inline core::CapInputs cap_inputs(uintptr_t mi, const Rect& screen, int line) {
    core::CapInputs in{};
    in.screen = {screen.x, screen.y, screen.w, screen.h};
    in.line = line;
    const auto sw = mi + core::SWAP;
    in.swap = rect_of(sw);
    in.swap_shown = st.cfg.swap && kja_qs01::valid(in.swap);
    const auto g0 = mi + core::group_base(0);
    in.leader_vit = rect_of(g0 + core::M_VIT);
    in.leader_back = rect_of(g0 + core::M_BACK);
    in.leader_shown = st.cfg.party && visible(g0 + core::M_CHAR);
    for (int i = 0; i < 2; ++i) {
        const auto g = mi + core::group_base(unsigned(i) + 1);
        in.member_back[i] = rect_of(g + core::M_BACK);
        in.member_vit[i] = rect_of(g + core::M_VIT);
        in.member_shown[i] = st.cfg.party && visible(g + core::M_CHAR);
    }
    in.menubg = rect_of(mi + core::MENUBG);
    for (unsigned i = 0; i < core::MENU_BUTTONS; ++i) {
        in.menu[i] = rect_of(mi + core::menu_off(i));
        in.menu_shown[i] = st.cfg.menu && kja_qs01::valid(in.menu[i]);
    }
    return in;
}
// Inside our pushed viewport (SEH: called inside draw's guard).
inline unsigned caps_draw(uintptr_t mi, float dt, uint64_t now, const Rect& screen) {
    using namespace kja_hud03_native;
    if (!st.want || st.label_fault || !st.thread || GetCurrentThreadId() != st.thread) return 0;
    if (!caps_prepare(mi)) return 0;
    const float scale = kja_hud03_native::api.gui_scale();
    const int font = kja_hud03_native::api.font_height(mi + ACTIONDESC + 0xd8);
    const int line = int(std::lround(float(font) * (std::isfinite(scale) && scale > 0 && scale < 8 ? scale : 1.f)));
    const auto l = core::cap_layout(cap_inputs(mi, screen, line), st.want);
    unsigned n = 0;
    for (int i = 0; i < core::CAPS; ++i) {
        if (!l.ok[i] || !st.cap[i].p) continue;
        const auto p = st.cap[i].p;
        const auto& r = l.r[i];
        place(p, Rect{r.x, r.y, r.w, r.h});
        const uint64_t fired = i == core::CAP_SWAP && st.swap_flash ? now : st.cap_fired[i];
        field<float>(p, TEXT_PARAMS + TEXT_ALPHA) = kja_qs01::digit_alpha(
            st.cfg.label_alpha_pct, false, fired, now,
            i == core::CAP_SWAP ? std::max(st.cfg.flash_ms, st.cfg.swap_flash_ms) : st.cfg.flash_ms);
        draw_control(p, dt);
        ++n;
    }
    if (n) ++stats.label_draws;
    return n;
}

// the FP subset draw (before HUD04's own draw; the target menu stays on top as natively) ------------------------------
// Panel members in array (= GUI ID) order through their current vtable, then K2's combat-effect stacks for the 3
// groups.
inline unsigned draw(uintptr_t mi, float dt, uint64_t now) {
    using namespace kja_hud03_native;
    st.last_drawn = st.last_party = st.last_menu = st.last_swap = st.last_caps = 0;
    if (st.fault || !core::draws_any(st.cfg)) return 0;
    Rect screen{};
    kja_hud03_native::api.panel_extent(mi, &screen);
    if (!kja_hud03::valid(screen)) return 0;
    const auto controls = field<uintptr_t>(mi, core::PANEL_CONTROLS);
    const int count = field<int>(mi, core::PANEL_COUNT);
    if (!controls || count <= 0 || count > core::MAX_CONTROLS) return 0;
    bool began = false;
    const float clear[3] = {-1, -1, -1};
    __try {
        kja_hud03_native::api.begin();
        began = true;
        if (kja_hud03_native::api.push(screen.x, screen.y, screen.w, screen.h, clear, 0, 1.f)) {
            __try {
                for (int i = 0; i < count; ++i) {
                    const auto p = reinterpret_cast<const uintptr_t*>(controls)[i];
                    const auto off = off_of(mi, p);
                    const auto role = core::role_of(off, st.cfg);
                    if (role == core::Role::none || !visible(p)) continue;
                    if (role == core::Role::swap) {
                        draw_swap(p, dt, st.swap_flash && st.cfg.swap_feedback);
                        ++st.last_swap;
                        ++stats.swap;
                    } else {
                        draw_member(p, dt);
                        if (role == core::Role::party) {
                            ++st.last_party;
                            ++stats.party;
                        } else if (role == core::Role::menu) {
                            ++st.last_menu;
                            ++stats.menu;
                        } else
                            ++stats.toggles;
                    }
                    ++st.last_drawn;
                }
                st.last_caps = caps_draw(mi, dt, now, screen);
            } __finally {
                kja_hud03_native::api.pop();
            }
            // Native order: after GuiPopViewport, before GuiRestore3DProjection; DrawEffectStack pushes the LBL_CHAR
            // viewport itself and draws only when LBL_CHAR is visible.
            if (st.cfg.party)
                for (unsigned g = 0; g < core::PARTY_GROUPS; ++g) {
                    const auto grp = mi + core::group_base(g);
                    if (!visible(grp + core::M_CHAR)) continue;
                    fapi.effects(grp, dt, g == 0 ? 1 : 0);
                    ++stats.effects;
                }
        }
        ++stats.draws;
    } __finally {
        if (began) kja_hud03_native::api.end();
    }
    return st.last_drawn;
}
// SEH boundary of the subset: a fault disables FPHUD02's drawing only (HUD04's subset still runs after it).
inline bool draw_frame(uintptr_t mi, float dt, uint64_t now) {
    __try {
        draw(mi, dt, now);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        st.fault = true;
        ++stats.faults;
        note("FPHUD02 draw fault; FPHUD02 drawing disabled (HUD04 subset unaffected)");
        caps_dispose();
        return false;
    }
}

// party key dispatch: K2's own portrait click --------------------------------------------------------------------------
struct Dispatch {
    core::PPick pick = core::PPick::unreadable;
    bool ok = false, fault = false;
    int index = -1;
};
inline core::Portrait read_portrait(uintptr_t mi, int key_index) {
    core::Portrait p{};
    __try {
        const auto g = mi + core::group_base(unsigned(key_index) + 1);
        const auto btn = g + core::M_BTN;
        p.visible = visible(g + core::M_CHAR) && visible(btn);
        p.index = field<int>(btn, core::CTL_INDEX);
        p.enabled = field<int>(btn, core::CTL_ENABLED) != 0;
        p.targeting = field<int>(mi, core::TARGETING_ACTIVE) != 0;
        p.readable = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        p = core::Portrait{};
    }
    return p;
}
inline Dispatch dispatch(uintptr_t mi, int key_index) {
    Dispatch d{};
    if (!mi || key_index < 0 || key_index > 1 || st.party_fault) {
        d.fault = st.party_fault;
        return d;
    }
    const auto p = read_portrait(mi, key_index);
    d.index = p.index;
    d.pick = core::party_pick(p, key_index);
    if (d.pick != core::PPick::run) {
        ++stats.refused;
        return d;
    }
    __try {
        fapi.clicked(mi, mi + core::group_base(unsigned(key_index) + 1) + core::M_BTN);
        d.ok = true;
        ++stats.dispatched;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        d.fault = true;
        st.party_fault = true;
        ++stats.dispatch_faults;
        note("FPHUD02 party key dispatch fault; party keys disabled");
    }
    return d;
}
} // namespace kja_fphud02_native
