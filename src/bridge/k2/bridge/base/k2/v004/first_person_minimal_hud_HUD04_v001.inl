// (c007 F3): first-person minimal HUD with the native quickbar backdrop and the native stealth toggle. Included in the
// bridge namespace after first_person_bridge_FPV01_v001.inl (which keeps fpv03_minimal_hud as the byte-identical
// fallback). Additive allowlist only: no GUI resource, vtable, control list or visibility bit is written.
//
//  - CSWGuiMainInterface ctor 0x00747210 loads mipc28x6_p only, binds LBL_MOULDING1/3 into the 2-label array at +0x1CA4
//    (stride 0x148), so LBL_MOULDING3 = +0x1DEC, and TB_STEALTH = CSWGuiButtonToggle +0xD0EC.
//  - mipc28x6_p (data/gui.bif sha 7a9474dc..., no Override copy): LBL_MOULDING3 is panel control #1, EXTENT
//    4,528,252x68, BORDER corner uibit_brdr_16bct / edge uibit_brdr_16bet / fill uibit_fill_2bt. It is the only control
//    whose rect contains every BTN_ACTION0-5 rect (union 12,532,236x60): the dark panel + teal frame of the quickbar.
//  - CSWGuiPanel::Draw 0x0040EC90: controls array ptr +0x24, count +0x28, draws member i when (*(ctl+0x48)>>1)&1 via
//    vtable +0x38, in array order. CSWGuiMainInterface::Update 0x0074C320 writes TB_STEALTH +0x48 bit1 =
//    CanActivateStealth and +0x1D4 bit0 = invisibilityVisualActive every update, independent of the draw gate.
// Draw policy: a control is drawn only if it is a member of the loaded main panel (so a GUI mod that omits it stays
// authoritative), its native visible bit is set, and through its CURRENT vtable +0x38 (foreign UI Render wins).
struct Hud04Api {
    void(__thiscall* group)(uintptr_t, float) = reinterpret_cast<decltype(group)>(0x7414d0); // DrawVisibleButtons
    void(__thiscall* target)(uintptr_t, float) = reinterpret_cast<decltype(target)>(0x743280);
};
struct Hud04Config {
    bool backdrop = true; // [kja] first_person_hud_backdrop (LBL_MOULDING3)
    bool stealth = true;  // [kja] first_person_hud_stealth (TB_STEALTH, native visibility)
    void (*report)(const char*, ...) = nullptr;
    int (*window_info)(char*, size_t) = nullptr; // WIN01 summary for the entry diagnostic
};
struct Hud04Pick {
    uintptr_t backdrop = 0, stealth = 0;
    int backdrop_index = -1, stealth_index = -1;
    bool stealth_visible = false;
};
struct Hud04Stats {
    unsigned draws = 0, backdrops = 0, stealth = 0, faults = 0, entries = 0;
    unsigned long long last_ms = 0;
};
constexpr uint32_t HUD04_MOULDING3 = 0x1dec, HUD04_TB_STEALTH = 0xd0ec, HUD04_PANEL_CONTROLS = 0x24,
                   HUD04_PANEL_COUNT = 0x28;
constexpr int HUD04_MAX_CONTROLS = 1024;
inline Hud04Api hud04_api;
inline Hud04Config hud04_cfg;
inline Hud04Stats hud04_stats;
inline bool hud04_visible(uintptr_t p) {
    return (*reinterpret_cast<const uint32_t*>(p + 0x48) >> 1 & 1u) != 0;
}
// Membership walk over the native panel array (the same array CSWGuiPanel::Draw iterates).
inline Hud04Pick hud04_pick(uintptr_t mi) {
    Hud04Pick r{};
    const auto controls = *reinterpret_cast<const uintptr_t*>(mi + HUD04_PANEL_CONTROLS);
    const int count = *reinterpret_cast<const int*>(mi + HUD04_PANEL_COUNT);
    if (!controls || count <= 0 || count > HUD04_MAX_CONTROLS) return r;
    for (int i = 0; i < count; ++i) {
        const auto p = reinterpret_cast<const uintptr_t*>(controls)[i];
        if (!p) continue;
        if (p == mi + HUD04_MOULDING3 && r.backdrop_index < 0) {
            r.backdrop_index = i;
            if (hud04_cfg.backdrop && hud04_visible(p)) r.backdrop = p;
        } else if (p == mi + HUD04_TB_STEALTH && r.stealth_index < 0) {
            r.stealth_index = i;
            r.stealth_visible = hud04_visible(p);
            if (hud04_cfg.stealth && r.stealth_visible) r.stealth = p;
        }
    }
    return r;
}
inline void hud04_draw(uintptr_t p, float dt) {
    const auto vt = *reinterpret_cast<const uintptr_t*>(p);
    reinterpret_cast<void(__thiscall*)(uintptr_t, float)>(*reinterpret_cast<const uintptr_t*>(vt + 0x38))(p, dt);
}
inline void hud04_entry_log(const Hud04Pick& pick) {
    if (!hud04_cfg.report) return;
    char window[160] = "window=unknown";
    if (hud04_cfg.window_info) hud04_cfg.window_info(window, sizeof(window));
    hud04_cfg.report(
        "HUD04 minimal groups=6 backdrop=%s backdrop_member=%d stealth_toggle=%d stealth_member=%d stealth_cfg=%d %s",
        pick.backdrop ? "LBL_MOULDING3" : "none", pick.backdrop_index, int(pick.stealth != 0), pick.stealth_index,
        int(hud04_cfg.stealth), window);
}
void hud04_minimal_hud(uintptr_t mi, float dt) {
    using namespace kja_hud03_native;
    Rect screen{};
    api.panel_extent(mi, &screen);
    if (!kja_hud03::valid(screen)) return;
    Hud04Pick pick{};
    __try {
        pick = hud04_pick(mi);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        pick = {};
        ++hud04_stats.faults;
    }
    // "FP entry" = first subset draw after a gap of more than 1 s (FP off, pause, GUI or load in between).
    const auto now = GetTickCount64();
    if (!hud04_stats.last_ms || now - hud04_stats.last_ms > 1000) {
        ++hud04_stats.entries;
        hud04_entry_log(pick);
    }
    hud04_stats.last_ms = now;
    bool began = false, pushed = false;
    const float clear[3] = {-1, -1, -1};
    __try {
        api.begin();
        began = true;
        if (!api.push(screen.x, screen.y, screen.w, screen.h, clear, 0, 1.f)) __leave;
        pushed = true;
        // Panel order: LBL_MOULDING3 (#1) precedes every BTN_ACTION group, so the frame sits under the slots.
        if (pick.backdrop) {
            hud04_draw(pick.backdrop, dt);
            ++hud04_stats.backdrops;
        }
        for (unsigned i = 0; i < 6; ++i) hud04_api.group(mi + 0x733c + i * 0x750, dt);
        for (const auto off : {0xa7b4u, 0xa66cu}) {
            const auto p = mi + off;
            if (!(field<uint32_t>(p, 0x48) & 2)) continue;
            const auto vt = field<uintptr_t>(p, 0);
            // Same rule as FPV03: only bypass OUR known HUD02 suppression stub; a foreign UI Render stays
            // authoritative.
            const auto render = vt == kja_hud::copy_vt(kja_hud::state(), kja_hud::CLS_LABEL)
                                    ? kja_hud::FN_LABEL_RENDER
                                    : field<uintptr_t>(vt, 0x38);
            reinterpret_cast<void(__thiscall*)(uintptr_t, float)>(render)(p, dt);
        }
        // Native visibility (CanActivateStealth) and checked state (stealth active) are K2's own, written by Update.
        if (pick.stealth) {
            hud04_draw(pick.stealth, dt);
            ++hud04_stats.stealth;
        }
        ++hud04_stats.draws;
    } __finally {
        if (pushed) api.pop();
        if (began) api.end();
    }
    hud04_api.target(mi + 0xcc, dt);
}
// [kja] first_person_hud_backdrop / first_person_hud_stealth (default 1 = the c007 fix). Both 0 returns the FPV03
// subset unchanged, so the pre-HUD04 behaviour is one INI edit away.
using Hud04Subset = void (*)(uintptr_t, float);
inline Hud04Subset hud04_configure(bool backdrop, bool stealth, void (*report)(const char*, ...),
                                   int (*window_info)(char*, size_t), Hud04Subset fallback) {
    hud04_cfg.backdrop = backdrop;
    hud04_cfg.stealth = stealth;
    hud04_cfg.report = report;
    hud04_cfg.window_info = window_info;
    if (report)
        report("HUD04 configured backdrop=%d stealth=%d subset=%s", int(backdrop), int(stealth),
               backdrop || stealth ? "hud04" : "fpv03");
    return backdrop || stealth ? &hud04_minimal_hud : fallback;
}
inline void hud04_status() {
    if (hud04_cfg.report)
        hud04_cfg.report("HUD04 draws=%u backdrops=%u stealth=%u entries=%u faults=%u", hud04_stats.draws,
                         hud04_stats.backdrops, hud04_stats.stealth, hud04_stats.entries, hud04_stats.faults);
}
