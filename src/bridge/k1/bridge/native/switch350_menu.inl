inline constexpr char switch350_wait[] = "Checking the other game, please wait";
inline constexpr char switch350_launcher[] = "Start Kotor Academy from its launcher to switch games";
inline char switch350_message[242]{};
inline ULONGLONG switch350_display_until = 0;
inline void switch13_clear_caption() {
    switch350_message[0] = 0;
    switch350_display_until = 0;
}
inline void switch13_status(const char* line, bool waiting = false) {
    strcpy_s(switch350_message, line);
    switch350_display_until = waiting ? ~ULONGLONG(0) : GetTickCount64() + 30000;
    note(line);
}
inline const char* switch350_idle_message(const Safety& q) {
    if (!q.save_idle) return "A save is still being written. Wait for it to finish and press the button again.";
    if (!q.transition_idle || !q.module_absent)
        return "An area or movie is active. Return to the main menu and try again.";
    if (!q.foreground)
        return "The game window is in the background. Bring it forward and press the campaign button again.";
    if (!q.top_focus || !q.sole_panel) return "Another menu is open. Close it and press the campaign button again.";
    if (q.quit_posted) return "This game is already closing. Wait for the launcher.";
    if (!q.exact || !q.enabled) return "Campaign switching is unavailable. Open Kotor Academy from its launcher.";
    return "Return to the idle main menu and press the campaign button again.";
}
inline bool switch350_session_ready() {
    Session03 current{};
    Campaign side = Campaign::invalid;
    bool ready = false;
    const bool read = launcher_session(side, ready, &current);
    if (!read || !current.extended || side != source) {
        switch13_status(switch350_launcher);
        return false;
    }
    if (!session03.extended) {
        session03 = current;
        other_slot03 = current.other_slot;
    }
    if (!same_session348(current, session03)) {
        switch13_status(switch350_launcher);
        return false;
    }
    other_ready = ready;
    if (!ready) {
        switch13_status("Open the launcher and finish setting up the other campaign, then try again.");
        return false;
    }
    return true;
}
inline unsigned switch13_sequence = 0;
inline bool switch13_path(wchar_t (&file)[MAX_PATH], unsigned seq, const wchar_t* suffix) {
    return session03.extended && wcslen(request_directory) + 75 < MAX_PATH &&
           swprintf_s(file, MAX_PATH, L"%s\\sw13_%hs_%u.%s", request_directory, session03.nonce, seq, suffix) > 0;
}
inline bool switch13_begin(Slot& s, Campaign target, Action action = Action::none) {
    if (s.switch13_pending) {
        switch13_status(switch350_wait, true);
        return false;
    }
    if (!switch350_session_ready()) return false;
    const auto screen = sample(s, true);
    if (!safe(screen)) {
        switch13_status(switch350_idle_message(screen));
        return false;
    }
    if (switch13_sequence == 0xffffffffu) {
        switch13_status("Restart Kotor Academy from its launcher to switch again.");
        return false;
    }
    const unsigned seq = ++switch13_sequence;
    wchar_t file[MAX_PATH]{};
    if (!switch13_path(file, seq, L"ask")) {
        switch13_status("The switch path is too long. Use a shorter installation folder.");
        return false;
    }
    HANDLE h = CreateFileW(file, GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        switch13_status("The switch request could not be created. Check write access to the patches folder.");
        return false;
    }
    char request[64]{};
    DWORD written = 0;
    const int count = sprintf_s(request, "%lu %s\n", GetCurrentProcessId(), name(target));
    const bool ok = count > 0 && WriteFile(h, request, DWORD(count), &written, nullptr) && written == DWORD(count) &&
                    FlushFileBuffers(h);
    if (!ok) discard(h);
    CloseHandle(h);
    if (!ok) {
        switch13_status("The switch request could not be saved. Check free space and try again.");
        return false;
    }
    s.switch13_pending = seq;
    s.switch13_target = target;
    s.switch350_action = action;
    const auto now = GetTickCount64();
    s.switch13_until = now + 120000;
    s.switch350_limit = now + 600000;
    s.switch13_poll = 0;
    switch13_status(switch350_wait, true);
    return true;
}
inline void switch13_commit(Slot& s, Campaign target) {
    if (!switch350_session_ready()) return;
    const auto screen = sample(s, true);
    if (!safe(screen)) {
        switch13_status(switch350_idle_message(screen));
        return;
    }
    RequestFile request;
    if (!request.write(request_directory, source, target, GetCurrentProcessId(), s.switch350_action)) {
        switch13_status("The switch could not be saved. Leave the game open and check the launcher.");
        return;
    }
    if (!safe(sample(s, true))) {
        const bool removed = discard(request.h);
        request.close();
        switch13_status(removed ? "The menu changed. Return to the main menu and try again."
                                : "The switch could not be cancelled cleanly. Check the launcher before quitting.");
        return;
    }
    switch13_clear_caption();
    s.quit = true;
    PostQuitMessage(0);
    request.close();
    note("SWITCH13_COMMIT save_idle=1 native_quit=1");
}
inline void switch13_tick(Slot& s) {
    if (!s.switch13_pending) return;
    const auto now = GetTickCount64();
    if (now >= s.switch13_until || !safe(sample(s, true)) || (GetAsyncKeyState(VK_ESCAPE) & 0x8000)) {
        s.switch13_pending = 0;
        switch13_status(
            now >= s.switch13_until
                ? "The launcher did not finish in time. Check that it is open and try again."
                : "Campaign switch cancelled. Return to the idle main menu and press the campaign button to try again.");
        return;
    }
    if (now < s.switch13_poll) return;
    s.switch13_poll = now + 100;
    const auto seq = s.switch13_pending;
    wchar_t file[MAX_PATH]{};
    if (!switch13_path(file, seq, L"reply")) {
        s.switch13_pending = 0;
        switch13_status(switch350_launcher);
        return;
    }
    const auto reply = switch350_reply(file);
    if (reply == Reply350::waiting) {
        s.switch13_until = s.switch350_limit;
        return;
    }
    if (reply == Reply350::absent) {
        if (switch13_path(file, seq, L"ask") && GetFileAttributesW(file) == INVALID_FILE_ATTRIBUTES &&
            GetLastError() == ERROR_FILE_NOT_FOUND) {
            s.switch13_pending = 0;
            switch13_status("The launcher stopped checking. Reopen it and try switching again.");
        }
        return;
    }
    s.switch13_pending = 0;
    if (reply == Reply350::granted) {
        switch13_commit(s, s.switch13_target);
        return;
    }
    char line[242]{};
    switch13_status(
        switch13_path(file, seq, L"why") && switch350_reason(file, line)
            ? line
            : "The launcher could not approve the other campaign. Check its files in the launcher and try again.");
}
