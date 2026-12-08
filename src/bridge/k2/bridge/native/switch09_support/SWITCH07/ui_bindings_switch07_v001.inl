
// Concrete existing-UI bindings. Called only on the captured native UI thread. Peer, renderer, transport and promotion
// owners are deliberately not asserted here.
namespace switch07_ui {
inline kja_menuswitch02::Slot* current() {
    namespace ms = kja_menuswitch02;
    if (!kja_menuhost02::on_ui() || ms::mode03 != ms::SwitchMode::select) return nullptr;
    ms::Slot* result = nullptr;
    for (auto& s : ms::slots)
        if (s.attached && !s.fault && !s.retiring && !s.quit) {
            if (result) return nullptr;
            result = &s;
        }
    return result;
}
inline bool structural(kja_menuswitch02::Slot& s) {
    const auto bits = switch06_observe_idle();
    return (bits & switch06::structural) == switch06::structural;
}
}
extern "C" BOOL __stdcall switch07_own_tab() {
    __try {
        auto s = switch07_ui::current();
        return s && switch07_ui::structural(*s) && s->selected03 == kja_menuswitch02::source;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return FALSE;
    }
}
extern "C" BOOL __stdcall switch07_select_own_tab() {
    __try {
        auto s = switch07_ui::current();
        if (!s || !switch07_ui::structural(*s)) return FALSE;
        // A hidden standby must already retain its own tab. Never relax safe(sample) to mutate an unfocused engine
        // scene. Visible rollback uses the existing method.
        if (s->selected03 == kja_menuswitch02::source) return TRUE;
        return kja_menuswitch02::select_scene03(*s, kja_menuswitch02::source);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return FALSE;
    }
}
extern "C" BOOL __stdcall switch07_native_action(switch06::Action action) {
    __try {
        namespace ms = kja_menuswitch02;
        auto s = switch07_ui::current();
        if (!s || !ms::safe(ms::sample(*s)) || s->selected03 != ms::source) return FALSE;
        if (action != switch06::Action::new_game && action != switch06::Action::load_game) return FALSE;
        const unsigned i = action == switch06::Action::load_game ? 1u : 0u;
        const auto c = ms::action_control03(*s, i);
        const auto h = s->action_saved03[i][0];
        if (h.owner != s->panel || h.callback != ms::action_callback03(i) || !kja_gui03::member(s->panel, c) ||
            !(ms::field<unsigned>(c, 0x48) & 2u) || !ms::field<int>(c, 0x50))
            return FALSE;
        // At-most-once consumption belongs to the authenticated helper's Once ledger. Native this/control/callback are
        // the saved original, never guessed addresses.
        ms::native_action03(*s, i);
        return TRUE;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return FALSE;
    }
}
extern "C" BOOL __stdcall switch07_restart(switch06::Action action) {
    __try {
        namespace ms = kja_menuswitch02;
        auto s = switch07_ui::current();
        if (!s || !ms::safe(ms::sample(*s)) || !ms::other_ready) return FALSE;
        if (action != switch06::Action::none && action != switch06::Action::new_game &&
            action != switch06::Action::load_game)
            return FALSE;
        const auto other = ms::source == ms::Campaign::k1 ? ms::Campaign::k2 : ms::Campaign::k1;
        if (s->selected03 != other && !ms::select_scene03(*s, other)) return FALSE;
        const auto native = action == switch06::Action::new_game    ? ms::Action::new_game
                            : action == switch06::Action::load_game ? ms::Action::load_game
                                                                    : ms::Action::none;
        ms::restart03(*s, native);
        return s->quit; // Existing RequestFile, post-I/O safety and quit.
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return FALSE;
    }
}
