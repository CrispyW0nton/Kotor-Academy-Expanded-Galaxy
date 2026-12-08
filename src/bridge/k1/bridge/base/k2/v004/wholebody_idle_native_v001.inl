// The creator uses Gob animation names, not the in-world numeric SetAnimation interface. Exact call shape from
// 00918420, FF slot only for a combined body.
inline bool restart_wholebody_idle(uintptr_t cc) {
    const auto body = preview_model_slot(cc, 0xffu, 0);
    const bool ready = body && at<uintptr_t>(body, 0x84) && at<uintptr_t>(body, 0x98);
    return kja_ccui02::request_idle(true, ready, [&](const char* clip, float speed, unsigned flags, float start) {
        const auto fn = at<uintptr_t>(at<uintptr_t>(body), 0x18);
        if (!fn) return false;
        reinterpret_cast<void(__thiscall*)(uintptr_t, const char*, float, unsigned, float)>(fn)(body, clip, speed,
                                                                                                flags, start);
        return true;
    });
}
struct WholebodyIdleState {
    uintptr_t panel = 0, creature = 0, body = 0;
    int row = -1;
};
inline WholebodyIdleState wholebody_idle_state[4]{};
inline void ensure_wholebody_idle_impl(uintptr_t p, bool portrait) {
    if (!on_thread()) return;
    const auto cc = at<uintptr_t>(p, 0x68), d = cc ? at<uintptr_t>(cc, creature::descriptor) : 0;
    if (!d) return;
    const int row = at<uint16_t>(d, field::row);
    const auto* r = recipes.by_row(row);
    if (!r || !r->combined_body()) {
        for (auto& state : wholebody_idle_state)
            if (state.panel == p) state = {};
        return;
    }
    // The portrait's random pause2/listen overlays can supersede the base loop. Hold only its own countdown while the
    // combined body is visible. B routes restore ordinary scheduling immediately on the first frame after a swap.
    if (portrait) at<float>(p, 0x1ce8) = 2.0f;
    const auto body = preview_model_slot(cc, 0xffu, 0);
    if (!body) return;
    WholebodyIdleState* slot = nullptr;
    for (auto& state : wholebody_idle_state)
        if (state.panel == p) {
            slot = &state;
            break;
        }
    if (!slot)
        for (auto& state : wholebody_idle_state)
            if (!state.panel) {
                slot = &state;
                break;
            }
    if (!slot) slot = &wholebody_idle_state[0];
    if (slot->panel == p && slot->creature == cc && slot->body == body && slot->row == row) return;
    if (restart_wholebody_idle(cc)) {
        *slot = {p, cc, body, row};
        notef("CCUI02 wholebody_idle row=%d clip=pause1 slot=FF speed=1 flags=2", row);
    }
}
inline void ensure_wholebody_idle(uintptr_t p, bool portrait) {
    __try {
        ensure_wholebody_idle_impl(p, portrait);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        note("CCUI02 wholebody_idle refused native model state");
    }
}
