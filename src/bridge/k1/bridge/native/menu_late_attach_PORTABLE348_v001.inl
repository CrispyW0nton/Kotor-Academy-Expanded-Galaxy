// Refresh only while waiting for a bound launcher session. All late reads happen on the game's window thread. Accepted
// extended identity is immutable.
inline void poll_launcher(uintptr_t panel) {
    if (!requested || !kja_menuhost02::menu_installed || !kja_menuhost02::exact) return;
    const HWND window = title_window348();
    if (!window || GetWindowThreadProcessId(window, nullptr) != GetCurrentThreadId()) return;
    static ULONGLONG next_poll = 0;
    const auto now = GetTickCount64();
    if (now < next_poll) return;
    next_poll = now + 1000;
    {
        Campaign side = ini_source;
        bool ready = ini_ready;
        Session03 parsed{};
        if (!launcher_session(side, ready, &parsed) || side == Campaign::invalid) return;
        if (source != Campaign::invalid && side != source) return;
        if (ini_source != Campaign::invalid && side != ini_source) return;
        const bool changed = ready != other_ready;
        source = side;
        other_ready = ready;
        if (parsed.running != Campaign::invalid) {
            session03 = parsed;
            other_slot03 = parsed.other_slot;
            static bool swept = false;
            if (parsed.extended && !swept) {
                swept = true;
                switch350_sweep(request_directory, parsed);
            }
            if (auto s = slot(panel); changed && s && s->attached && !s->retiring && !s->fault) labels03(*s);
        }
    }
    if (session03.extended && mode03 == SwitchMode::select && !action_consumed03) {
        FILETIME ft{};
        GetSystemTimeAsFileTime(&ft);
        if (fresh03(ticks(ft), session03.launch, session03.launcher_start)) read_action03();
    }
}

// Included inside kja_menuswitch02, immediately before its draw-frame consumer.
namespace late_gui = kja_sabergui_native;

inline bool stock_title_controls(uintptr_t p) {
    for (unsigned i = 0; i < 2; ++i) {
        const auto control = p + (i ? 0x5dc : 0x40c);
        if (!kja_gui03::member(p, control)) return false;
        for (int event : {0x27, 0x2d}) {
            const auto h = kja_menuhost02::handler(control, event);
            if (h.owner != p || h.callback != action_callback03(i)) return false;
        }
    }
    return true;
}

inline bool late_layout_matches(uintptr_t layout, uintptr_t panel) {
    // Bind disposable stock controls without indexing them. This compares the effective layout's native scaling and ID
    // scheme against the drawn panel.
    const char* tags[] = {"BTN_NEWGAME", "BTN_LOADGAME", "BTN_OPTIONS"};
    const unsigned offsets[] = {0x40c, 0x5dc, 0xb4c};
    for (unsigned i = 0; i < 3; ++i) {
        const auto anchor = late_gui::make_control(1);
        if (!anchor) return false;
        bool match = false;
        __try {
            const auto live = panel + offsets[i];
            match = kja_gui03::member(panel, live) && late_gui::bind(layout, anchor, tags[i], 0) &&
                    field<int>(anchor, 0x54) == field<int>(live, 0x54) &&
                    late_gui::rect_of(anchor) == late_gui::rect_of(live);
        } __finally {
            late_gui::destroy(anchor);
        }
        if (!match) return false;
    }
    return true;
}

inline bool late_read_pair(Slot& s, const char* name, int first_id) {
    if (!late_gui::resource_exists(name, 0x7ff)) return false;
    const auto layout = late_gui::panel_new_raw(field<uintptr_t>(s.panel, 0x1c));
    if (!layout) return false;
    bool valid = false;
    __try {
        late_gui::ResRef ref{};
        late_gui::make_resref(ref, name);
        reinterpret_cast<void(__thiscall*)(uintptr_t, const late_gui::ResRef*, int, int)>(
            late_gui::va(late_gui::addr::start_load))(layout, &ref, 1, 1);
        if (!field<uintptr_t>(layout, 0x30) || !(field<unsigned>(layout, 0x48) & 2u) ||
            !late_layout_matches(layout, s.panel))
            return false;
        const char* tags[] = {"BTN_EG_K1", "BTN_EG_K2"};
        for (unsigned i = 0; i < 2; ++i) {
            auto c = late_gui::make_control(1);
            if (!c) return false;
            s.control[s.allocated++] = c;
            if (!late_gui::bind(layout, c, tags[i], 0) || field<int>(c, 0x54) != first_id + int(i) ||
                field<uintptr_t>(c, 0x18) || !kja_gui03::valid(kja_gui03::rect(c)))
                return false;
        }
        // The private layout never owns these unindexed controls. Clear their temporary panel pointer before releasing
        // it. AddControl sets the live owner.
        for (auto c : s.control) field<uintptr_t>(c, 0x38) = 0;
        valid = true;
    } __finally {
        // StopLoad balances StartLoad on the private panel only. The live title and its already-resolved navigation
        // never enter this resource teardown.
        if (!valid) {
            while (s.allocated) {
                auto& c = s.control[--s.allocated];
                late_gui::destroy(c);
                c = 0;
            }
        }
        __try {
            if (field<unsigned>(layout, 0x48) & 2u)
                reinterpret_cast<late_gui::ThisV>(late_gui::va(late_gui::addr::stop_load))(layout);
        } __finally {
            reinterpret_cast<late_gui::ThisV>(late_gui::va(late_gui::addr::panel_dtor))(layout);
            late_gui::game_delete(layout);
        }
    }
    return valid;
}

#include "menu_layouts350.inl"
inline bool late_append_pair(Slot& s) {
    const auto p = s.panel;
    const auto list = field<uintptr_t>(p, 0x24);
    const int count = s.original_count, new_id = field<int>(p + 0x40c, 0x54);
    if (!list || count < 1 || count > 120 || (new_id != 6 && new_id != 7)) return false;
    const int first = new_id == 6 ? 16 : 15;
    for (int id = first; id <= first + 1; ++id)
        if (id < count && field<uintptr_t>(list, id * 4)) return false;
    // CSWGuiMainMenu::LoadFromLayout records its resref choice in bit zero.
    const bool small = (field<unsigned>(p, 0x48) & 1u) != 0;
    if (small != (new_id == 6)) return false;
    bool loaded = late_read_pair(s, small ? "mainmenu8x6_p" : "mainmenu_p", first);
    if (!loaded && !small) {
        for (const char* name : {"mainmenu10x7_p", "mainmenu12x9_p", "mainmenu16x12_p"})
            if (late_read_pair(s, name, first)) {
                loaded = true;
                break;
            }
    }
    if (!loaded) {
        // The same exact stock controls may belong to a skin without the campaign tags.
        RECT bounds{};
        if (!GetClientRect(title_window348(), &bounds)) return false;
        for (const auto& choice : layouts350) {
            if (choice.width != bounds.right || choice.height != bounds.bottom) continue;
            for (unsigned i = 0; i < 5; ++i) {
                if ((i == 1) != small) continue;
                if (late_read_pair(s, choice.names[i], first)) {
                    loaded = true;
                    break;
                }
            }
            break;
        }
    }
    if (!loaded) return false;
    // Resolve only the NEW buttons' four navigation IDs while both private pointers and the original table are
    // available. AddControl may grow it.
    for (auto c : s.control) {
        for (unsigned off : {0x60u, 0x64u, 0x68u, 0x6cu}) {
            const int id = field<int>(c, off);
            field<uintptr_t>(c, off) = (id == first || id == first + 1)
                                           ? s.control[id - first]
                                           : (id >= 0 && id < count ? field<uintptr_t>(list, unsigned(id) * 4) : 0);
        }
    }
    for (unsigned i = 0; i < 2; ++i) {
        const auto c = s.control[i];
        field<int>(c, 0x54) = count + int(i);
        reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t)>(late_gui::va(late_gui::addr::add_control))(p, c);
        if (field<int>(p, 0x28) != count + int(i) + 1 || !live_control(s, i)) return false;
    }
    return true;
}

inline void recover_title(uintptr_t p) {
    if (!kja_menuhost02::menu_installed || !requested || !kja_menuhost02::exact || !p) return;
    auto existing = slot(p);
    if (existing &&
        (existing->registrations || existing->retiring ||
         (existing->fault && (!existing->next_layout_probe || GetTickCount64() < existing->next_layout_probe))))
        return;
    const HWND window = title_window348();
    if (!window || GetWindowThreadProcessId(window, nullptr) != GetCurrentThreadId() ||
        field<uintptr_t>(p, 0) != 0x9a597c || field<uintptr_t>(p, 0x30) || kja_menuhost02::panel_slot(p) ||
        !stock_title_controls(p) || !kja_menuhost02::capture_ui())
        return;
    Slot probe{};
    probe.panel = p;
    const Safety q = sample(probe, true);
    if (!q.sole_panel || !q.top_focus || !q.module_absent || !q.transition_idle || !q.foreground ||
        !(field<unsigned>(p, 0x48) & 0x40) || (field<unsigned>(p, 0x48) & 0x300))
        return;
    if (source == Campaign::invalid) return;
    if (existing && !existing->fault) {
        // End-layout ran, but the later constructor marker was missed.
        if (existing->allocated == 2 && live_control(*existing, 0) && live_control(*existing, 1))
            existing->registrations = true;
        return;
    }
    for (auto& s : slots)
        if (existing ? &s == existing : !s.panel) {
            s.panel = p;
            s.selected03 = source;
            s.original_count = field<int>(p, 0x28);
            s.fault = true; // reserves this panel until destruction, including reentrant draws
            s.next_layout_probe = 0;
            if (!existing) ++kja_menuhost02::active_menus;
            bool appended = false;
            __try {
                appended = late_append_pair(s);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                note("MENUSWITCH02 late layout fault");
            }
            if (!appended) {
                // Native AddControl appends. Withdraw only pointers owned by this attempt.
                const int count = field<int>(p, 0x28);
                const auto table = field<uintptr_t>(p, 0x24);
                bool ours = count >= s.original_count && count - s.original_count <= int(s.allocated);
                for (int i = s.original_count; ours && i < count; ++i)
                    ours = table && field<uintptr_t>(table, i * 4) == s.control[i - s.original_count];
                if (ours) {
                    for (int i = s.original_count; i < count; ++i) field<uintptr_t>(table, i * 4) = 0;
                    field<int>(p, 0x28) = s.original_count;
                    while (s.allocated) {
                        auto& c = s.control[--s.allocated];
                        late_gui::destroy(c);
                        c = 0;
                    }
                    s.next_layout_probe = GetTickCount64() + 5000;
                }
                note("MENUSWITCH02 late layout refused; retail menu retained");
                return;
            }
            s.fault = false;
            s.registrations = true;
            note("MENUSWITCH02 late layout recovered controls=2 ui_thread=1");
            return;
        }
}

inline void restore_layout_ids348(uintptr_t p) {
    const auto s = slot(p);
    if (!s || !s->attached || s->fault || s->retiring || !kja_menuhost02::on_ui()) return;
    if (!(field<unsigned>(p, 0x48) & 2u) || !field<uintptr_t>(p, 0x30)) return;
    const int n = field<int>(p, 0x28);
    const auto table = field<uintptr_t>(p, 0x24);
    if (!table || n <= 0 || n > 128) return;
    // Stock StopLoad resolves indices again. Re-encode just our live buttons.
    for (unsigned i = 0; i < s->allocated; ++i)
        if (live_control(*s, i)) {
            for (unsigned off : {0x60u, 0x64u, 0x68u, 0x6cu}) {
                const auto value = field<uintptr_t>(s->control[i], off);
                if (value > 0 && value < unsigned(n)) continue;
                int id = -1;
                for (int j = 0; value && j < n; ++j)
                    if (field<uintptr_t>(table, j * 4) == value) {
                        id = j;
                        break;
                    }
                field<int>(s->control[i], off) = id;
            }
        }
}
