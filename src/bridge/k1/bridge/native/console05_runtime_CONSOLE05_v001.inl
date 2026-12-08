// K2's 35 native console commands work in the F6 console exactly as in the stock console. Included by devcon_runtime
// after CONSOLE04 (same anonymous bridge namespace, DEVCON's game-thread safe point). The line goes to K2's own
// interpreter ExecuteConsoleLine (004752A0) through the existing devcon_native::native_line, so the handler, its
// argument parsing, its EnableCheats gate (007AB0D0) and the CHEATUSED save taint are K2's own. Custom commands keep
// priority (CONSOLE03 heal, DEVCON warp); "k2 <command>" always reaches the native one. Nested [..] text is refused
// because the bridge registers its own "kja" entry in the same registry.
#include "console05_policy_CONSOLE05_v001.h"
namespace console05_native {
namespace C5 = kja_console05;
inline bool same(uintptr_t at, const unsigned char* bytes, size_t n) {
    __try {
        return memcmp(reinterpret_cast<const void*>(at), bytes, n) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct Registry {
    bool ok = false;
    unsigned count = 0, found = 0, extra = 0;
    char why[200]{};
};
// Walks K2's registry (ConsoleFunc* 00A20320, count 00A30820; ConsoleFunc = name[0x50] + funcholder* at +0x50, holder =
// vtable + cdecl fn). Each of the 35 names must appear exactly once, in its retail object, with its retail holder kind
// and handler bytes.
inline void registry(Registry& r) {
    r = Registry{};
    static const unsigned char exec_pre[8] = {0x55, 0x8b, 0xec, 0xb8, 0xb0, 0xc0, 0x00, 0x00},
                               gate_pre[8] = {0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xd8, 0x82},
                               find_pre[8] = {0x55, 0x8b, 0xec, 0x83, 0x3d, 0x7c, 0x5e, 0x9f};
    if (GetCurrentThreadId() != game_thread) {
        strcpy_s(r.why, "not on the game thread");
        return;
    }
    if (!same(0x4752a0, exec_pre, 8) || !same(0x7ab0d0, gate_pre, 8) || !same(0x475020, find_pre, 8)) {
        strcpy_s(r.why, "interpreter 004752A0 / cheat gate 007AB0D0 / lookup 00475020 preimage mismatch");
        return;
    }
    unsigned char seen[std::size(C5::natives)]{};
    __try {
        if (*reinterpret_cast<const uintptr_t*>(0x98bf20 + 4) != 0x474e80 ||
            *reinterpret_cast<const uintptr_t*>(0x98bf30 + 4) != 0x474ea0 ||
            *reinterpret_cast<const uintptr_t*>(0x98bf40 + 4) != 0x474ed0) {
            strcpy_s(r.why, "funcholder invoke slots differ from retail");
            return;
        }
        const unsigned count = *reinterpret_cast<const unsigned*>(0xa30820);
        r.count = count;
        if (count < std::size(C5::natives) || count > 256) {
            sprintf_s(r.why, "registry count %u outside 35..256", count);
            return;
        }
        for (unsigned i = 0; i < count; ++i) {
            const uintptr_t object = reinterpret_cast<const uintptr_t*>(0xa20320)[i];
            if (!object) {
                sprintf_s(r.why, "registry entry %u is null", i);
                return;
            }
            const char* name = reinterpret_cast<const char*>(object);
            if (strnlen(name, 0x50) >= 0x50) {
                sprintf_s(r.why, "registry entry %u name unterminated", i);
                return;
            }
            const auto* row = C5::exact(name);
            if (!row) {
                ++r.extra;
                continue;
            }
            const size_t k = size_t(row - C5::natives);
            if (seen[k]++) {
                sprintf_s(r.why, "%s registered twice", row->name);
                return;
            }
            const uintptr_t holder = *reinterpret_cast<const uintptr_t*>(object + 0x50);
            const uintptr_t vtable = row->kind == C5::Kind::none   ? 0x98bf20
                                     : row->kind == C5::Kind::text ? 0x98bf30
                                                                   : 0x98bf40;
            if (object != row->object || !holder || *reinterpret_cast<const uintptr_t*>(holder) != vtable ||
                *reinterpret_cast<const uintptr_t*>(holder + 4) != row->handler ||
                memcmp(reinterpret_cast<const void*>(row->handler), row->pre, 16)) {
                sprintf_s(r.why, "%s object/holder/handler differs from retail", row->name);
                return;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        strcpy_s(r.why, "registry read fault");
        return;
    }
    for (size_t k = 0; k < std::size(C5::natives); ++k) {
        if (seen[k] != 1) {
            sprintf_s(r.why, "%s missing from the registry", C5::natives[k].name);
            return;
        }
        ++r.found;
    }
    r.ok = true;
    strcpy_s(r.why, "ok");
}
// Read only: the field the cheat gate writes (CServerExoApp::GetPartyTable 0051C8D0 + 0x23C, saved as PT_CHEAT_USED /
// CHEATUSED).
inline int cheat_used() {
    static const unsigned char pre[8] = {0x55, 0x8b, 0xec, 0x51, 0x89, 0x4d, 0xfc, 0x8b};
    if (!same(0x51c8d0, pre, 8)) return INT_MIN;
    __try {
        const auto srv = kja_vert_native::server();
        if (!srv) return INT_MIN;
        const auto party = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x51c8d0)(srv);
        return party ? *reinterpret_cast<const int*>(party + 0x23c) : INT_MIN;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return INT_MIN;
    }
}
// Read only: CClientExoApp::GetClientOptions (0072FB00) +0x90 turbo, +0x94 infinite uses; g_RevealMap 00A1143C.
inline void client_flags(int& turbo, int& infinite, int& reveal) {
    turbo = infinite = reveal = INT_MIN;
    static const unsigned char pre[8] = {0x55, 0x8b, 0xec, 0x83, 0xec, 0x08, 0x89, 0x4d};
    __try {
        reveal = *reinterpret_cast<const int*>(0xa1143c);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        reveal = INT_MIN;
    }
    if (!same(0x72fb00, pre, 8)) return;
    __try {
        const auto app = *reinterpret_cast<const uintptr_t*>(0xa1b4a4);
        const auto client = app ? *reinterpret_cast<const uintptr_t*>(app + 4) : 0;
        if (!client) return;
        const auto options = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x72fb00)(client);
        if (!options) return;
        turbo = *reinterpret_cast<const int*>(options + 0x90);
        infinite = *reinterpret_cast<const int*>(options + 0x94);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        turbo = infinite = INT_MIN;
    }
}
} // namespace console05_native
bool console05_configured = false, console05_enabled = true, console05_warp = true;
std::string console05_registry_state;
void console05_configure() {
    if (console05_configured) return;
    console05_configured = true;
    wchar_t ini[MAX_PATH]{};
    path(ini, L"kja_bridge.ini");
    console05_enabled = GetPrivateProfileIntW(L"kja", L"console05", 1, ini) != 0;
    console05_warp = GetPrivateProfileIntW(L"kja", L"console05_warp", 1, ini) != 0;
    log("CONSOLE05 config v001 enabled=%d warp=%d default=1 natives=%u route=K2_ExecuteConsoleLine_004752A0 gate=EnableCheats_007AB0D0 save_taint=K2_own custom_priority=heal,warp prefix=k2",
        int(console05_enabled), int(console05_warp), unsigned(std::size(kja_console05::natives)));
}
bool console05_warp_allowed() {
    console05_configure();
    return console05_enabled && console05_warp;
}
bool console05_qualified(std::string& why) {
    console05_native::Registry r{};
    console05_native::registry(r);
    char b[320];
    snprintf(b, sizeof b, "ok=%d natives=%u/%u registered=%u other=%u why=%s", int(r.ok), r.found,
             unsigned(std::size(kja_console05::natives)), r.count, r.extra, r.why);
    if (console05_registry_state != b) {
        console05_registry_state = b;
        log("CONSOLE05 registry %s", b);
    } // log on change only
    why = r.why;
    return r.ok;
}
std::string console05_refusal(const std::string& text) {
    console05_configure();
    if (!console05_enabled)
        return "refused: CONSOLE01 disables module travel, arbitrary scripts, global writes and raw native execution";
    std::string shown = text.substr(0, 96);
    for (char& c : shown)
        if (static_cast<unsigned char>(c) < 32 || c == '"') c = ' ';
    return std::string("refused: CONSOLE01 disables ") + (console05_warp ? "" : "module travel, ") +
           "arbitrary scripts, global writes and raw execution of non-native text (typed \"" + shown +
           "\"); K2's own console commands run as typed: k2 list";
}
int console05_cheats() {
    wchar_t ini[MAX_PATH * 2]{};
    swprintf_s(ini, L"%s\\swkotor2.ini", devcon_game.c_str());
    return int(GetPrivateProfileIntW(L"Game Options", L"EnableCheats", 0, ini));
}
struct Console05Snap {
    bool vm = false;
    std::string why;
    uint32_t actor = 0;
    char module[17]{};
    int abil[6], skill[8], hp, mhp, fp, mfp, xp, gold, align, hd, items, stacks, plot, cheat, turbo, infinite, reveal;
};
Console05Snap console05_snap() {
    Console05Snap s{};
    for (int& v : s.abil) v = INT_MIN;
    for (int& v : s.skill) v = INT_MIN;
    s.hp = s.mhp = s.fp = s.mfp = s.xp = s.gold = s.align = s.hd = s.items = s.stacks = s.plot = INT_MIN;
    devcon_native::Position p{};
    if (devcon_native::position(p)) {
        s.actor = p.actor;
        memcpy(s.module, p.module, 17);
    }
    s.cheat = console05_native::cheat_used();
    console05_native::client_flags(s.turbo, s.infinite, s.reveal);
    Console04Context c{};
    if (!console04_open(c, s.why, false)) return s;
    using namespace console04_native;
    for (int n = 0; n < 6; ++n)
        if (!base_attribute(c.target, n, s.abil[n])) s.abil[n] = INT_MIN;
    for (int n = 0; n < 8; ++n) c.read(870, {i(n), o(c.target)}, s.skill[n]);
    c.read(49, {o(c.target)}, s.hp);
    c.read(50, {o(c.target)}, s.mhp);
    c.read(55, {o(c.target)}, s.fp);
    c.read(56, {o(c.target)}, s.mfp);
    c.read(395, {o(c.target)}, s.xp);
    c.read(418, {o(c.target)}, s.gold);
    c.read(125, {o(c.target)}, s.align);
    c.read(166, {o(c.target)}, s.hd);
    {
        int count = 0, stacks = 0;
        bool done = false;
        uint32_t item = 0, last = 0;
        for (int n = 0; n < 1024; ++n) {
            if (!c.object(n == 0 ? 339 : 340, {o(c.target)}, item)) break;
            if (item == kja_testkit_native::invalid_object) {
                done = true;
                break;
            }
            if (!item || item == last) break;
            last = item;
            int stack = 0;
            if (!c.read(138, {o(item)}, stack)) break;
            ++count;
            stacks += stack;
        }
        if (done) {
            s.items = count;
            s.stacks = stacks;
        }
    }
    {
        int plot = -1;
        if (console01_native::plot(c.vm, c.target, false, plot)) s.plot = plot;
    }
    s.vm = true;
    return s;
}
std::string console05_diff(const Console05Snap& a, const Console05Snap& b) {
    std::string out;
    auto put = [&](const char* name, int x, int y) {
        if (x == INT_MIN || y == INT_MIN || x == y) return;
        out += (out.empty() ? "" : ", ") + std::string(name) + " " + std::to_string(x) + "->" + std::to_string(y);
    };
    static const char* ab[6] = {"STR", "DEX", "CON", "INT", "WIS", "CHA"};
    static const char* sk[8] = {"computer_use", "demolitions", "stealth",  "awareness",
                                "persuade",     "repair",      "security", "treat_injury"};
    for (int n = 0; n < 6; ++n) put(ab[n], a.abil[n], b.abil[n]);
    for (int n = 0; n < 8; ++n) put(sk[n], a.skill[n], b.skill[n]);
    put("hp", a.hp, b.hp);
    put("max_hp", a.mhp, b.mhp);
    put("fp", a.fp, b.fp);
    put("max_fp", a.mfp, b.mfp);
    put("xp", a.xp, b.xp);
    put("level", a.hd, b.hd);
    put("credits", a.gold, b.gold);
    put("alignment", a.align, b.align);
    put("items", a.items, b.items);
    put("item_stacks", a.stacks, b.stacks);
    put("plot_invulnerable", a.plot, b.plot);
    put("turbo", a.turbo, b.turbo);
    put("infinite_uses", a.infinite, b.infinite);
    put("reveal_map", a.reveal, b.reveal);
    put("save_CHEATUSED", a.cheat, b.cheat);
    if (a.module[0] && b.module[0] && strcmp(a.module, b.module))
        out += (out.empty() ? "" : ", ") + std::string("module ") + a.module + "->" + b.module;
    return out;
}
struct Console05Pending {
    bool active = false;
    std::string name;
    Console05Snap last;
    ULONGLONG due = 0, until = 0;
    bool module = false;
};
Console05Pending console05_pending;
void console05_result(const std::string& s) {
    std::string clean = s;
    for (char& c : clean)
        if (static_cast<unsigned char>(c) < 32) c = ' ';
    devcon_print("CONSOLE05 " + clean);
}
void console05_list() {
    std::string line = "k2 list (K2's 35 native commands; bare name works unless a custom command has it):";
    for (const auto& n : kja_console05::natives) {
        const auto u = kja_console05::usage(n) +
                       (n.clash ? " [custom " +
                                      std::string(n.clash).substr(
                                          0, std::string(n.clash).find(' ', std::string(n.clash).find(' ') + 1)) +
                                      " keeps the bare name]"
                                : "");
        if (line.size() + u.size() > 200) {
            console05_result(line);
            line = "  ";
        }
        line += " " + u + ";";
    }
    console05_result(line);
    console05_result(kja_console05::k2_usage());
}
bool console05_execute(const std::string& text) {
    console05_configure();
    if (!console05_enabled) return false;
    const auto s = kja_console05::split(text);
    if (!s.k2) {
        const auto* bare = kja_console05::find(s.name);
        // Reached only when no custom layer claimed the word. DEVCON's custom warp (module match + waypoint) keeps the bare
        // name.
        if (!bare || !strcmp(bare->name, "warp")) return false;
    }
    const std::string route = s.k2 ? "k2_prefix" : "bare";
    if (s.k2 && (s.name.empty() || kja_devcon::lower(s.name) == "list" || kja_devcon::lower(s.name) == "help")) {
        console05_list();
        log("CONSOLE05 run name=list route=k2_prefix typed=\"%s\" result=listed", text.c_str());
        return true;
    }
    const auto* row = kja_console05::find(s.name);
    auto refuse = [&](const std::string& why) {
        console05_result((row ? std::string(row->name) : std::string("k2 ") + s.name) + " refused: " + why);
        log("CONSOLE05 run name=%s route=%s typed=\"%s\" result=refused why=%s", row ? row->name : s.name.c_str(),
            route.c_str(), text.c_str(), why.c_str());
        return true;
    };
    if (!row) return refuse("not one of K2's 35 native console commands (k2 list)");
    if (kja_console05::nested(text))
        return refuse(
            "bracket substitution is not routed (the registry also holds the bridge's own 'kja' entry); type the inner command on its own line");
    if (GetCurrentThreadId() != game_thread || !devcon_native::idle())
        return refuse("loading, menu, dialogue or scripted scene: K2 commands run only in stable gameplay");
    std::string why;
    if (!console05_qualified(why)) return refuse("K2 console registry not qualified: " + why);
    const auto line = kja_console05::canonical(*row, s.args);
    if (line.size() >= 500) return refuse("line exceeds K2's 500-byte console buffer");
    const int cheats = console05_cheats();
    const auto before = console05_snap();
    devcon_native::ScreenLine screen0[64]{}, screen1[64]{};
    const unsigned n0 = devcon_native::screen_lines(screen0, 64);
    char reply[1280]{};
    const bool ran = devcon_native::native_line(line.c_str(), reply);
    if (!ran) {
        console05_result(std::string(row->name) +
                         " failed: K2 interpreter refused or faulted (native_line); outcome unknown, no replay");
        log("CONSOLE05 run name=%s route=%s typed=\"%s\" sent=\"%s\" EnableCheats=%d result=interpreter_failed",
            row->name, route.c_str(), text.c_str(), line.c_str(), cheats);
        return true;
    }
    const auto after = console05_snap();
    std::string said;
    const unsigned n1 = devcon_native::screen_lines(screen1, 64);
    for (unsigned i = 0; i < n1; ++i) {
        bool seen = false;
        for (unsigned j = 0; j < n0; ++j)
            if (screen1[i].row == screen0[j].row && !strcmp(screen1[i].text, screen0[j].text)) seen = true;
        if (!seen && screen1[i].text[0]) said += (said.empty() ? "" : " | ") + std::string(screen1[i].text);
    }
    if (reply[0]) said += (said.empty() ? "" : " | ") + std::string(reply);
    const auto changes = console05_diff(before, after);
    std::string result;
    if (cheats != 1)
        result = std::string("EnableCheats=") + std::to_string(cheats) +
                 " in swkotor2.ini [Game Options]: K2's handler ignores cheat commands (stock behaviour)" +
                 (cheats ? "; it still marks the save CHEATUSED" : "");
    else if (!changes.empty())
        result = "changed: " + changes;
    else if (row->async)
        result = "sent to the K2 server; result follows when K2 applies it";
    else if (row->watch == kja_console05::Watch::none || row->watch == kja_console05::Watch::screen)
        result = "ran (no bridge-readable state for this command)";
    else
        result = "ran; no change visible on the controlled character" +
                 std::string(before.vm ? "" : " (readback unavailable: " + before.why + ")");
    console05_result(std::string(route == "k2_prefix" ? "k2 " : "") + line + " -> K2 handler " + row->name + "@" +
                     [&]() {
                         char h[16];
                         snprintf(h, sizeof h, "%08X", row->handler);
                         return std::string(h);
                     }() +
                     ": " + result + (said.empty() ? "" : "; K2 says: " + said));
    log("CONSOLE05 run name=%s route=%s typed=\"%s\" sent=\"%s\" EnableCheats=%d cheat_used=%d->%d result=%s",
        row->name, route.c_str(), text.c_str(), line.c_str(), cheats, before.cheat == INT_MIN ? -1 : before.cheat,
        after.cheat == INT_MIN ? -1 : after.cheat,
        changes.empty() ? (row->async ? "sent_async" : "no_visible_change") : changes.c_str());
    if (row->async && cheats == 1) {
        const ULONGLONG now = GetTickCount64();
        const bool module = row->watch == kja_console05::Watch::module;
        console05_pending = {true,  row->name, after, now + (module ? 1000 : 400), now + (module ? 60000 : 5000),
                             module};
    }
    return true;
}
void console05_tick() {
    if (!console05_pending.active || GetCurrentThreadId() != game_thread) return;
    const ULONGLONG now = GetTickCount64();
    if (now < console05_pending.due) return;
    auto& p = console05_pending;
    if (devcon_native::idle()) {
        const auto snap = console05_snap();
        const auto changes = console05_diff(p.last, snap);
        if (!changes.empty() && (!p.module || strcmp(p.last.module, snap.module))) {
            console05_result(p.name + " applied by K2: " + changes);
            log("CONSOLE05 settled name=%s result=%s", p.name.c_str(), changes.c_str());
            p = {};
            return;
        }
    }
    if (now > p.until) {
        console05_result(p.name + ": no further change visible within " + std::to_string((p.until - p.due) / 1000 + 1) +
                         " s (K2 may have refused it, e.g. module missing)");
        log("CONSOLE05 settled name=%s result=no_change", p.name.c_str());
        p = {};
    }
}
void console05_help_rows(std::map<std::string, std::string>& rows) {
    console05_configure();
    if (!console05_enabled) return;
    for (const auto& n : kja_console05::natives) {
        if (n.clash) {
            auto& r = rows[n.name];
            r += std::string(r.empty() ? "" : " | ") + "K2 native: k2 " + kja_console05::usage(n) + " (" + n.effect +
                 ")";
        } else
            rows[n.name] = kja_console05::help_line(n) + "; also k2 " + n.name;
    }
    rows["k2"] = kja_console05::k2_usage();
    if (console05_warp)
        rows["warp"] += " | module travel allowed by console05_warp=1 (your choice; K2's own warp handler)";
}
std::vector<std::string> console05_complete(const std::string& line, size_t cursor) {
    console05_configure();
    if (!console05_enabled) return {};
    return kja_console05::complete(line, cursor);
}
//  CONSOLE05 part 2 (save-editor parity): credits set with undo through K2's own GiveGoldToCreature (322) / TakeGoldFromCreature (444,
//  bDestroy=TRUE with OBJECT_SELF = the target, so the removed credits are destroyed, not moved), GetGold (418) readback. Same CONSOLE04
//  context (selected or controlled live party member, game-thread safe point, pinned handlers). XP set stays NOT DONE: K2's SetXP never
//  lowers XP, so an undo cannot be proven.
struct Console05Undo {
    bool valid = false;
    devcon_native::Position scope{};
    uint32_t target = 0;
    uintptr_t identity = 0;
    int oldvalue = 0, newvalue = 0;
};
Console05Undo console05_credits_undo;
bool console05_economy = true;
bool console05_gold(Console04Context& c, int from, int to, int& after) {
    using namespace console04_native;
    after = INT_MIN;
    if (to > from && !c.write(322, {o(c.target), i(to - from)})) return false;
    if (to < from && !c.write(444, {i(from - to), o(c.target), i(1)})) return false;
    return c.read(418, {o(c.target)}, after);
}
bool console05_editor_execute(const std::string& input) {
    console05_configure();
    if (!console05_enabled) return false;
    {
        static bool read = false;
        if (!read) {
            read = true;
            wchar_t ini[MAX_PATH]{};
            path(ini, L"kja_bridge.ini");
            console05_economy = GetPrivateProfileIntW(L"kja", L"console05_economy", 1, ini) != 0;
            log("CONSOLE05 economy config v001 enabled=%d default=1 credits_set=Give322/Take444_destroy readback=GetGold418 undo=1 xp_set=NOT_DONE",
                int(console05_economy));
        }
    }
    if (!console05_economy) return false;
    const auto p = kja_devcon::parse(input);
    if (!p.error.empty() || p.words.empty()) return false;
    auto a = p.words;
    if (a.size() > 1 && kja_devcon::lower(a[0]) == "editor") a.erase(a.begin());
    const auto cmd = kja_devcon::lower(a[0]);
    const bool add = a.size() >= 2 && kja_devcon::lower(a[1]) == "add";
    const bool set = cmd == "economy" && a.size() >= 3 && (add || kja_devcon::lower(a[1]) == "set") &&
                     kja_devcon::lower(a[2]) == "credits";
    const bool undo = cmd == "undo" && a.size() == 2 && kja_devcon::lower(a[1]) == "economy";
    if (!set && !undo) return false;
    uint32_t target = 0;
    auto out = [&](const std::string& detail, const std::string& before = "unknown",
                   const std::string& wanted = "unchanged", const std::string& got = "unavailable") {
        console04_emit(set ? (add ? "economy add credits" : "economy set credits") : "undo economy", before, wanted,
                       got, detail + " [CONSOLE05] actor=" + std::to_string(target));
        return true;
    };
    int value = 0;
    if (set && (a.size() != 4 || !kja_devcon::integer(a[3], add ? -999999999 : 0, 999999999, value)))
        return out("refused: economy set/add credits <amount>");
    if (!console04_developer()) return out("refused: [devcon] developer=1 required");
    Console04Context c{};
    std::string why;
    if (!console04_open(c, why, !undo)) return out("refused: " + why);
    target = c.target;
    if (undo) {
        auto& u = console05_credits_undo;
        if (!u.valid) return out("refused: no credits change recorded in this scope");
        if (!console01_same(u.scope, c.p) || console01_native::identity(u.target) != u.identity)
            return out("refused: recorded character/area/module changed; undo dropped");
        kja_enemy_native::Facts facts{};
        if (!kja_enemy_native::facts(u.target, facts, false) || !facts.valid || facts.area != c.p.area ||
            (u.target != c.p.actor && !kja_companion_native::member(u.target)))
            return out("refused: original target left the live party");
        target = c.target = u.target;
        c.identity = u.identity;
        int now = 0;
        if (!c.read(418, {console04_native::o(c.target)}, now))
            return out("refused: " + std::string(console04_native::failure));
        if (now != u.newvalue)
            return out("refused: credits changed since (current " + std::to_string(now) + ", applied " +
                           std::to_string(u.newvalue) + "); no overwrite of gameplay changes",
                       std::to_string(now), std::to_string(u.oldvalue), std::to_string(now));
        int after = 0;
        const bool ok = console05_gold(c, now, u.oldvalue, after);
        if (!ok || after != u.oldvalue)
            return out("partial: native Give/Take or readback incomplete: " + std::string(console04_native::failure),
                       std::to_string(now), std::to_string(u.oldvalue),
                       after == INT_MIN ? "unavailable" : std::to_string(after));
        const int restored = u.oldvalue;
        u = {};
        return out("native verified (undo)", std::to_string(now), std::to_string(restored), std::to_string(after));
    }
    int before = 0;
    if (!c.read(418, {console04_native::o(c.target)}, before))
        return out("refused: " + std::string(console04_native::failure));
    if (before < 0 || before > 999999999)
        return out("refused: prior balance outside 0..999999999; no mutation", std::to_string(before),
                   std::to_string(value), std::to_string(before));
    const int64_t requested = add ? int64_t(before) + value : value;
    if (requested < 0 || requested > 999999999)
        return out("refused: requested total outside native balance range", std::to_string(before),
                   std::to_string(requested), std::to_string(before));
    value = int(requested);
    if (before == value)
        return out("unchanged (already " + std::to_string(value) + ")", std::to_string(before), std::to_string(value),
                   std::to_string(before));
    int after = 0;
    const bool ok = console05_gold(c, before, value, after);
    if (!ok || after != value) {
        console05_credits_undo = {};
        return out("partial: native Give/Take or readback incomplete: " + std::string(console04_native::failure),
                   std::to_string(before), std::to_string(value),
                   after == INT_MIN ? "unavailable" : std::to_string(after));
    }
    console05_credits_undo = {true, c.p, c.target, c.identity, before, value};
    return out("native verified; undo economy restores " + std::to_string(before), std::to_string(before),
               std::to_string(value), std::to_string(after));
}
