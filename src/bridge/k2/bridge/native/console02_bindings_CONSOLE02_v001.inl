// Included inside CONSOLE02 runtime after the read/result adapters. No new input detours.
std::array<std::string, 12> console02_bindings{};
std::deque<std::string> console02_bound_queue;
int console02_binding_key(const std::string& word) {
    const auto s = kja_devcon::lower(word);
    int n = 0;
    return s.size() >= 2 && s[0] == 'f' && kja_devcon::integer(s.substr(1), 1, 12, n) ? n - 1 : -1;
}
bool console02_binding_free(unsigned vk, std::string& reason) {
    const auto scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    if (!scan || scan >= 256 || vk == devcon_cfg.key || vk == toggle_vk || vk == pause_vk || vk == testkit_vk ||
        vk == VK_F9 || vk == VK_F12) {
        reason = "reserved bridge/pause/console key";
        return false;
    }
    for (int context = 0; context < 3; ++context)
        if (!input01.action[context][scan].empty()) {
            reason = "key has a resolved native K2/KJA action";
            return false;
        }
    wchar_t ini[MAX_PATH]{};
    path(ini, L"kja_bridge.ini");
    for (const wchar_t* name : {L"debug_form_vk", L"debug_script_vk", L"debug_script2_vk", L"heat01_vent_vk"})
        if (GetPrivateProfileIntW(L"kja", name, 0, ini) == vk) {
            reason = "key has an existing debug binding";
            return false;
        }
    return true;
}
std::string console02_join(const kja_devcon::Parsed& p, size_t from) {
    std::string s;
    for (size_t i = from; i < p.words.size(); ++i) {
        if (!s.empty()) s += ' ';
        s += kja_devcon::json_string(p.words[i]);
    }
    return s;
}
bool console02_binding_command(const std::string& text) {
    auto p = kja_devcon::parse(text);
    if (!p.error.empty() || p.words.empty() || text.size() > 480) return false;
    const auto name = kja_devcon::lower(p.words[0]);
    if (name == "orders") {
        if (p.words.size() == 1) return true;
        if (p.words.size() != 2) return false;
        const auto arg = kja_devcon::lower(p.words[1]);
        return arg == "menu" || arg == "attack" || arg == "follow" || arg == "regroup" || arg == "hold" ||
               arg == "auto" || arg == "status";
    }
    if (name == "items" || name == "killall" || name == "clear" || name == "spawn" && p.words.size() == 1)
        return p.words.size() == 1;
    const auto* r = kja_console01::find(name);
    if (!r) return false;
    if (name == "give") {
        int count = 1;
        return p.words.size() >= 2 && p.words.size() <= 3 &&
               (p.words.size() != 3 || kja_devcon::integer(p.words[2], 1, 99, count));
    }
    return kja_console01::validate(*r, p).empty();
}
bool console02_binding_meta(const std::string& line) {
    if (line.compare(0, 6, "#bind ")) return false;
    const auto p = kja_devcon::parse(line.substr(1));
    if (p.error.empty() && p.words.size() >= 3) {
        const int key = console02_binding_key(p.words[1]);
        std::string why;
        const auto command = console02_join(p, 2);
        if (key >= 0 && console02_binding_command(command) && console02_binding_free(VK_F1 + unsigned(key), why))
            console02_bindings[size_t(key)] = command;
        else
            log("CONSOLE02 bind restore refused key=%s reason=invalid_or_conflicting", p.words[1].c_str());
    }
    return true; // malformed metadata is never recalled/executed as a gameplay command
}
bool console02_binding_execute(const kja_devcon::Parsed& p) {
    const auto cmd = kja_devcon::lower(p.words[0]);
    if (cmd != "bind" && cmd != "unbind") return false;
    if (p.words.size() < 2 || (cmd == "bind" && p.words.size() < 3) || (cmd == "unbind" && p.words.size() != 2)) {
        console02_result(cmd + " refused: bind <unused F1..F12> <console command> | unbind <F1..F12>");
        return true;
    }
    const int key = console02_binding_key(p.words[1]);
    if (key < 0) {
        console02_result(cmd + " refused: supported keys F1..F12; reserved/native-bound keys cannot be rebound");
        return true;
    }
    if (cmd == "unbind")
        console02_bindings[size_t(key)].clear();
    else {
        std::string why;
        const auto command = console02_join(p, 2);
        if (!console02_binding_command(command)) {
            console02_result(
                "bind refused: use help/where/items/spawn/god/noclip/kill/give/setforce/killall/clear with valid arguments (480-byte limit)");
            return true;
        }
        if (!console02_binding_free(VK_F1 + unsigned(key), why)) {
            console02_result("bind refused: " + why);
            return true;
        }
        console02_bindings[size_t(key)] = command;
    }
    console02_save_history();
    console02_result(cmd + " key=F" + std::to_string(key + 1) +
                     (cmd == "bind" ? " command=" + console02_bindings[size_t(key)] : " removed"));
    return true;
}
bool console02_binding_message(UINT m, WPARAM wp, LPARAM lp) {
    if (!console02_active() || devcon_capture() || !host.foreground || wp < VK_F1 || wp > VK_F12) return false;
    if ((GetKeyState(VK_MENU) | GetKeyState(VK_CONTROL) | GetKeyState(VK_SHIFT)) & 0x8000)
        return false; // Alt+F4 and modified function keys retain their native meaning
    if (m != WM_KEYDOWN && m != WM_SYSKEYDOWN && m != WM_KEYUP && m != WM_SYSKEYUP) return false;
    const auto& command = console02_bindings[size_t(wp - VK_F1)];
    if (command.empty()) return false;
    if ((m == WM_KEYDOWN || m == WM_SYSKEYDOWN) && !(lp & (1L << 30))) {
        if (console02_bound_queue.size() < 8)
            console02_bound_queue.push_back(command);
        else
            console02_result("bind refused: queue full");
    }
    return true;
}
bool console02_binding_scan(unsigned scan) {
    if (!console02_active()) return false;
    for (unsigned n = 0; n < console02_bindings.size(); ++n)
        if (!console02_bindings[n].empty() && MapVirtualKeyW(VK_F1 + n, MAPVK_VK_TO_VSC) == scan) return true;
    return false;
}
void console02_binding_tick() {
    if (!console02_active()) {
        console02_bound_queue.clear();
        return;
    }
    if (console02_bound_queue.empty()) return;
    const auto command = console02_bound_queue.front();
    console02_bound_queue.pop_front();
    if (devcon_capture() || !host.foreground || !devcon_native::idle()) {
        console02_result("bind refused: foreground stable gameplay required");
        return;
    }
    const auto p = kja_devcon::parse(command);
    if (!p.words.empty() &&
        (kja_devcon::lower(p.words[0]) == "items" || kja_devcon::lower(p.words[0]) == "spawn" && p.words.size() == 1)) {
        devcon_toggle(true);
        console02_queue(command); // existing panel pause handshake owns browser admission
    } else
        devcon_execute(command);
}
