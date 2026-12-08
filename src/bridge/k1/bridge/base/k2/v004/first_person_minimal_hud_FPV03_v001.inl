// Native controls and current mod-provided textures/extents/vtables. No .gui replacement, cloned quickbar, input
// binding, or persistent visibility write.
struct Fpv03HudApi {
    void(__thiscall* group)(uintptr_t, float) = reinterpret_cast<decltype(group)>(0x7414d0);
    void(__thiscall* target)(uintptr_t, float) = reinterpret_cast<decltype(target)>(0x743280);
};
Fpv03HudApi fpv03_hud_api;
void fpv03_minimal_hud(uintptr_t mi, float dt) {
    using namespace kja_hud03_native;
    Rect screen{};
    api.panel_extent(mi, &screen);
    if (!kja_hud03::valid(screen)) return;
    bool began = false, pushed = false;
    const float clear[3] = {-1, -1, -1};
    __try {
        api.begin();
        began = true;
        if (!api.push(screen.x, screen.y, screen.w, screen.h, clear, 0, 1.f)) __leave;
        pushed = true;
        // Native construction/load has six personal quickbar groups. Native DrawVisibleButtons honors each member's
        // visibility and current vtable.
        for (unsigned i = 0; i < 6; ++i) fpv03_hud_api.group(mi + 0x733c + i * 0x750, dt);
        for (const auto off : {0xa7b4u, 0xa66cu}) {
            const auto p = mi + off;
            if (!(field<uint32_t>(p, 0x48) & 2)) continue;
            const auto vt = field<uintptr_t>(p, 0);
            // Only bypass OUR known suppression stub. A foreign UI Render stays authoritative, and no object vtable or
            // style byte is overwritten.
            const auto render = vt == kja_hud::copy_vt(kja_hud::state(), kja_hud::CLS_LABEL)
                                    ? kja_hud::FN_LABEL_RENDER
                                    : field<uintptr_t>(vt, 0x38);
            reinterpret_cast<void(__thiscall*)(uintptr_t, float)>(render)(p, dt);
        }
    } __finally {
        if (pushed) api.pop();
        if (began) api.end();
    }
    // This native subpanel creates/restores its own projection and draws the current target name, health and allowed
    // interaction controls.
    fpv03_hud_api.target(mi + 0xcc, dt);
}
