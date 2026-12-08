// Game-thread observer. Snapshot the actual route feature before gameplay dispatch.
using kja_dominion_edge::KeyLevel;
kja_dominion_edge::Edges dominion_return_edges;
kja_dominion_edge::RouteSample dominion_return_route;
kja_dominion_edge::RoutedPress dominion_return_press;
bool dominion_return_sample_held = false;

bool dominion_return_scan(LPARAM detail) {
    return ((uintptr_t(detail) >> 16) & 0x1ffu) == 0x21u;
}

bool dominion_return_make(UINT msg, WPARAM key, LPARAM detail) {
    return (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && key == 'F' && dominion_return_scan(detail) &&
           !(uintptr_t(detail) & (3u << 30));
}

void dominion_return_message(UINT msg, WPARAM key, LPARAM detail) {
    if (msg == WM_KILLFOCUS || (msg == WM_ACTIVATEAPP && !key) || (msg == WM_ACTIVATE && LOWORD(key) == WA_INACTIVE) ||
        msg == WM_NCDESTROY) {
        dominion_return_edges.invalidate();
        return;
    }
    if (key != 'F' || (msg != WM_KEYUP && msg != WM_SYSKEYUP && msg != WM_KEYDOWN && msg != WM_SYSKEYDOWN)) return;
    if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && dominion_return_scan(detail) &&
        (uintptr_t(detail) & (1u << 30)) && !(uintptr_t(detail) & (1u << 31)))
        return; // repeat
    if (!dominion_return_make(msg, key, detail) || GetForegroundWindow() != mouse_hooked || devcon_capture() ||
        InSendMessageEx(nullptr) != ISMEX_NOSEND) {
        dominion_return_edges.invalidate();
        return;
    }
    dominion_return_edges.observe({msg, uint32_t(detail), uint32_t(GetMessageTime())});
}

void dominion_edge_route_sample(bool routedPhysicalF) {
    const bool rise = routedPhysicalF && !dominion_return_sample_held;
    dominion_return_sample_held = routedPhysicalF;
    const auto& edges = dominion_return_edges;
    dominion_return_route = {edges.sequence, edges.down, uint32_t(GetTickCount64()), {}};
    if (!rise || edges.down || !mouse_hooked || GetForegroundWindow() != mouse_hooked || devcon_capture()) return;

    // Keep the queue intact. Only the keyboard head can identify an unread original make. INPUT excludes unrelated
    // posted and sent messages.
    MSG next{};
    const auto sequence = edges.sequence;
    if (PeekMessageW(&next, mouse_hooked, WM_KEYFIRST, WM_KEYLAST, PM_NOREMOVE | PM_QS_INPUT) &&
        next.hwnd == mouse_hooked && dominion_return_make(next.message, next.wParam, next.lParam) &&
        edges.sequence == sequence && dominion_return_route.time - next.time <= kja_dominion_edge::JoinMs)
        dominion_return_route.queued = {next.message, uint32_t(next.lParam), next.time};
}

KeyLevel dominion_return_level() {
    if (!mouse_hooked || GetForegroundWindow() != mouse_hooked || (HIWORD(GetQueueStatus(QS_KEY)) & QS_KEY))
        return KeyLevel::uncertain;
    const bool queueDown = (GetKeyState('F') & 0x8000) != 0;
    const bool physicalDown = (GetAsyncKeyState('F') & 0x8000) != 0;
    if (queueDown != physicalDown || (HIWORD(GetQueueStatus(QS_KEY)) & QS_KEY) || GetForegroundWindow() != mouse_hooked)
        return KeyLevel::uncertain;
    if (!physicalDown) return KeyLevel::up;
    return devcon_capture() ? KeyLevel::uncertain : KeyLevel::down;
}

uint32_t dominion_edge_input(bool scope, bool held, bool physical, bool rise) {
    const auto level = dominion_return_press.proof && scope && held && physical && !rise ? KeyLevel::uncertain
                                                                                         : dominion_return_level();
    return dominion_return_press.observe(scope, held, physical, rise, dominion_return_route, dominion_return_edges,
                                         level, uint32_t(GetTickCount64()));
}

// Game thread. Edge261's rising-edge join retains its original queue rules.
namespace dominion_fresh = kja_dominion_return_fresh262;
bool dominion_scope_pending = false;
dominion_fresh::ProofReason dominion_input_loss = dominion_fresh::ProofReason::unbound;

dominion_fresh::QueueSample dominion_queue_sample;

bool dominion_pending_transition(MSG& next) {
    // QS_KEY is broader than make/break; translated character messages can remain queued. Search both transition ranges
    // across the game thread. A repeat at the head cannot prove that a break is absent behind it.
    return PeekMessageW(&next, nullptr, WM_KEYDOWN, WM_KEYUP, PM_NOREMOVE | PM_QS_INPUT) ||
           PeekMessageW(&next, nullptr, WM_SYSKEYDOWN, WM_SYSKEYUP, PM_NOREMOVE | PM_QS_INPUT);
}

bool dominion_pending_break(const MSG& next) {
    return next.wParam == 'F' && (next.message == WM_KEYUP || next.message == WM_SYSKEYUP ||
                                  dominion_return_make(next.message, next.wParam, next.lParam));
}

uint32_t dominion_fresh_input(bool scope, bool held, bool physical, bool rise, bool owner) {
    using R = dominion_fresh::ProofReason;
    dominion_scope_pending = !scope && owner && held && physical && !rise && dominion_return_press.proof;
    if (dominion_scope_pending) return 0; // The host may sample route eligibility before the new publication.
    dominion_input_loss = !owner ? R::press_changed : !physical ? R::physical_up : R::unbound;
    return dominion_edge_input(scope, held, physical, rise);
}

dominion_fresh::Witness dominion_fresh_publish() {
    using R = dominion_fresh::ProofReason;
    auto& diag = dominion_queue_sample;
    diag = {};
    const auto original = dominion_return_press.proof;
    if (!original) return {0, dominion_input_loss};
    if (!mouse_hooked || GetForegroundWindow() != mouse_hooked) return {original, R::focus};
    if (devcon_capture()) return {original, R::captured};
    if (dominion_return_edges.down != original) return {original, R::window_edge_changed};

    MSG next{};
    diag.qsBefore = (HIWORD(GetQueueStatus(QS_KEY)) & QS_KEY) != 0;
    const bool pendingBefore = diag.qsBefore && dominion_pending_transition(next);
    const bool breakBefore = pendingBefore && dominion_pending_break(next);
    diag.nativeDown = (GetKeyState('F') & 0x8000) != 0;
    diag.physicalDown = (GetAsyncKeyState('F') & 0x8000) != 0;
    diag.qsAfter = (HIWORD(GetQueueStatus(QS_KEY)) & QS_KEY) != 0;
    const bool pendingAfter = diag.qsAfter && dominion_pending_transition(next);
    diag.keyMessage = next.message;
    diag.key = uint32_t(next.wParam);
    if (GetForegroundWindow() != mouse_hooked) return {original, R::focus};
    if (devcon_capture()) return {original, R::captured};
    if (dominion_return_edges.down != original) return {original, R::window_edge_changed};
    if (!diag.physicalDown) {
        dominion_return_edges.invalidate(); // Physical release cannot resurrect the original make.
        return {original, R::physical_up};
    }
    if (breakBefore || (pendingAfter && dominion_pending_break(next))) {
        dominion_return_edges.invalidate();
        return {original, R::window_edge_changed};
    }
    if (pendingBefore || pendingAfter) return {original, R::queue_pending};
    if (!diag.nativeDown) return {original, R::native_level_pending};
    if (dominion_scope_pending) return {original, R::route_pending};
    return {original, R::original};
}
