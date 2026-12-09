// Included after CONSOLE01 runtime, inside the existing bridge namespace.
bool console02_ready = false, console02_enabled = false, console02_opt = false;
std::vector<kja_console02::Item> console02_items;
unsigned console02_icons = 0, console02_pages = 0;
int console02_tab = 0, console02_category = 0, console02_scroll = 0, console02_spawn_count = 1;
bool consolefix3_test_page = false;
int console_spawnall_group = 0;
float console02_width = 0, console02_height = 0, console02_mouse_x = -1, console02_mouse_y = -1;
std::string console02_filter, console02_notice;
struct Console02Hit {
    kja_console02::Rect rect;
    int action = 0, index = 0;
};
std::vector<Console02Hit> console02_hits;
struct Console02Spawn {
    uint32_t id = 0, area = 0;
    uintptr_t identity = 0;
};
std::vector<Console02Spawn> console02_spawned;
bool console02_owns_files() {
    return console02_ready && console02_enabled;
}
bool console02_active() {
    if (!console02_enabled || !console01_enabled) return false;
    wchar_t flag[MAX_PATH]{};
    path(flag, L"ENABLE_CONSOLE01.flag");
    return GetFileAttributesW(flag) != INVALID_FILE_ATTRIBUTES;
}
std::wstring console02_data_path(const wchar_t* file) {
    return std::wstring(directory) + L"\\" + file;
}
bool console02_read(const std::wstring& file, std::string& out, DWORD max) {
    HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER n{};
    bool ok = GetFileSizeEx(h, &n) && n.QuadPart > 0 && n.QuadPart <= max;
    DWORD got = 0;
    if (ok) {
        out.resize(size_t(n.QuadPart));
        ok = ReadFile(h, &out[0], DWORD(out.size()), &got, nullptr) && got == out.size();
    }
    CloseHandle(h);
    if (!ok) out.clear();
    return ok;
}
std::string console02_ansi(const std::string& utf8) {
    if (utf8.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), int(utf8.size()), nullptr, 0);
    if (!n) return utf8;
    std::wstring w(size_t(n), 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), int(utf8.size()), &w[0], n);
    n = WideCharToMultiByte(CP_ACP, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n), 0);
    if (n) WideCharToMultiByte(CP_ACP, 0, w.data(), int(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}
void console02_result(const std::string& text) {
    devcon_print("CONSOLE02 " + text);
}
void console02_queue(const std::string&);
#include "console02_bindings_CONSOLE02_v001.inl"

struct Console02SpawnRow {
    std::string name, utc, group, modules;
    float radius = .5f;
    bool big = false, foundry = false;
    std::string npc;
    const kja_spawn_campaign::Entry* campaign = nullptr;
};
namespace spawn_campaign_native {
namespace tn = kja_testkit_native;
inline bool faulted = false;
inline bool& resource_fault() {
    return faulted;
}
#include "../base/k2/v004/resource_lease_native_RESLEASE01_v001.inl"
struct Resource {
    const char* name;
    uint16_t type;
    uint32_t size;
};
inline bool read(Lease& lease, void* bytes, uint32_t size) {
    __try {
        reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t, void*)>(0x711200)(lease.resource, size, bytes);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
inline bool available(const kja_spawn_campaign::Entry& r) {
    if (faulted || GetCurrentThreadId() != game_thread || strcmp(measured_exe_sha, EXPECTED_SHA) || !r.size ||
        r.size > 16384 || !devcon_native::resource(r.source, 2027))
        return false;
    for (const auto& p : kja_sbr2_resources::pins)
        if (memcmp(reinterpret_cast<const void*>(p.address), p.bytes, p.size)) return false;
    for (const auto& dep : r.refs) {
        if (!dep.name) break;
        if (!devcon_native::resource(dep.name, dep.type)) return false;
    }
    Lease lease;
    bool ok = acquire(lease, Resource{r.source, 2027, r.size});
    if (ok) try {
            std::vector<unsigned char> bytes(r.size);
            ok = read(lease, bytes.data(), r.size) &&
                 kja_sbr2_resources::sha256_hex(bytes.data(), bytes.size()) == r.sha;
        } catch (...) {
            ok = false;
        }
    const bool closed = close(lease);
    return ok && closed && !faulted;
}
}
bool console02_campaign_available(const Console02SpawnRow& row, const std::string& module) {
    return !row.campaign || (!*row.campaign->hold && !row.utc.empty() && !module.empty() &&
                             spawn_campaign_native::available(*row.campaign));
}
std::vector<Console02SpawnRow> console02_spawn_rows;
bool console02_scope_filter = true;
std::vector<uint8_t> console02_spawn_admitted;
std::string console02_spawn_module;
inline bool dathhide61_log(const Console02SpawnRow& s) {
    static bool once = false;
    if (!once) {
        once = true;
        log("DATHHIDE61 v001 spawn rows hidden first=%s", s.utc.c_str());
    }
    return true;
}
// Dathomir assets are never offered in the F6 Spawn list (rows stay in the catalog for scripted use).
inline bool dathhide61_spawn(const Console02SpawnRow& s) {
    static const char* ids[] = {"ksa_09563ba54481", "ksa_30ecd3dbb114", "ksa_de025f7618b9",
                                "ksa_950ca7c37d6d", "ksa_a78b16bc957a", "ksa_eb735a7679df"};
    for (const char* id : ids)
        if (s.name == id || s.utc == id) return dathhide61_log(s);
    std::string t = s.name + " " + s.utc + " " + s.group + " " + s.modules;
    if (const auto* r = kja_spawnall::find(s.utc.c_str())) {
        t += " ";
        t += r->display;
        t += " ";
        t += r->origins;
    }
    for (char& c : t) c = char(tolower(static_cast<unsigned char>(c)));
    return (t.find("dathomir") != std::string::npos || t.find("xaria") != std::string::npos) ? dathhide61_log(s)
                                                                                             : false;
}
bool console02_spawn_visible(size_t n) {
    return n < console02_spawn_rows.size() && !dathhide61_spawn(console02_spawn_rows[n]) &&
           ((!console02_scope_filter && !console02_spawn_rows[n].campaign) ||
            (n < console02_spawn_admitted.size() && console02_spawn_admitted[n]));
}
void console02_refresh_spawns(const devcon_native::Position& p, bool world) {
    const std::string module = world ? kja_devcon::lower(p.module) : "";
    if (module == console02_spawn_module && console02_spawn_admitted.size() == console02_spawn_rows.size()) return;
    console02_spawn_module = module;
    console02_spawn_admitted.assign(console02_spawn_rows.size(), 0);
    unsigned visible = 0;
    for (size_t n = 0; n < console02_spawn_rows.size(); ++n) {
        const auto& s = console02_spawn_rows[n];
        const bool ok =
            s.campaign
                ? console02_campaign_available(s, module)
                : (consolefix3_enabled && s.group.compare(0, 11, "Test bodies") == 0) ||
                      (((!module.empty() && spawnui02_arena(s.utc.c_str())) ||
                        kja_testfix12l::module_scope(s.modules, module, s.foundry)) &&
                       devcon_native::resource(s.utc.c_str(), 2027) &&
                       (!s.foundry || !s.npc.empty() || s.name == "nydak" || !strncmp(s.name.c_str(), "klor", 4) ||
                        kja_spawnall::arena_template(s.utc.c_str()) || kja_cr02_bridge::enabled));
        console02_spawn_admitted[n] = uint8_t(ok);
        visible += ok;
    }
    if (spawnui02)
        log("SPAWNUI02 catalog_scope module=%s native_ready=%u hidden=%u arena_any_allowed_area=%d registry_probe=CRes",
            module.c_str(), visible, unsigned(console02_spawn_rows.size()) - visible, int(spawnui02_scope));
    if (spawnui02 && console02_tab == 3 && InterlockedCompareExchange(&devcon_open, 0, 0)) spawnui02_refilter();
    log("TESTFIX12L spawn_scope module=%s filter=%d visible=%u hidden=%u test_droid=kja_ate12 test_beast=rancor test_humanoid=stormtrooper",
        module.c_str(), int(console02_scope_filter), visible, unsigned(console02_spawn_rows.size()) - visible);
}
void console02_load_spawns() {
    for (unsigned n = 0; n < std::size(kja_console01::spawns); ++n) {
        const auto& s = kja_console01::spawns[n];
        const auto* arena = kja_spawnall::find(s.utc);
        if ((arena || !strncmp(s.name, "klor", 4)) && !kja_spawnall::enabled) continue;
        const char* group = arena              ? arena->group
                            : s.foundry        ? "Beasts"
                            : n < 2            ? "Sith"
                            : n >= 6 && n <= 9 ? "Bosses"
                                               : "Sith";
        console02_spawn_rows.push_back({s.name, s.utc, group, "", s.radius, s.big, s.foundry, s.npc});
    }
    std::string data;
    if (!console02_read(console02_data_path(L"data\\kja_console_spawns_v001.tsv"), data, 2 * 1024 * 1024)) return;
    size_t a = data.find('\n');
    if (a == data.npos) return;
    ++a;
    while (a < data.size()) {
        auto b = data.find('\n', a);
        auto line = data.substr(a, b - a);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        auto f = kja_console02::fields(line);
        float radius = 0;
        int big = 0;
        if (f.size() == 7 && kja_devcon::resref(f[0]) && kja_devcon::resref(f[1]) && f[2].size() < 64 &&
            f[3].size() < 4096 && kja_devcon::real(f[4], radius) && radius >= .35f && radius <= 4 &&
            kja_devcon::integer(f[5], 0, 1, big)) {
            bool duplicate = false;
            for (const auto& row : console02_spawn_rows)
                if (row.name == f[0] || row.utc == f[1]) duplicate = true;
            if (!duplicate && console02_spawn_rows.size() < 8192)
                console02_spawn_rows.push_back({f[0], f[1], f[2], f[3], radius, big != 0, false, ""});
        }
        if (b == data.npos) break;
        a = b + 1;
    }
}

void console02_configure() {
    if (console02_ready) return;
    console02_ready = true;
    console01_configure();
    wchar_t ini[MAX_PATH]{};
    path(ini, L"kja_bridge.ini");
    console02_scope_filter = GetPrivateProfileIntW(L"kja", L"console_spawn_scope_filter", 1, ini) != 0;
    console02_opt = GetPrivateProfileIntW(L"kja", L"console02", 1, ini) != 0;
    console02_enabled = console02_opt && console01_enabled;
    if (console02_enabled) {
        std::string data;
        if (console02_read(console02_data_path(L"data\\kja_console_items_v001.tsv"), data, 4 * 1024 * 1024)) {
            size_t a = data.find('\n');
            if (a != data.npos)
                ++a;
            else
                a = data.size();
            bool valid = true;
            while (a < data.size()) {
                auto b = data.find('\n', a);
                std::string line = data.substr(a, b - a);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                kja_console02::Item item;
                if (!line.empty()) {
                    if (!kja_console02::item_line(line, item)) {
                        valid = false;
                        break;
                    }
                    console02_pages = std::max(console02_pages, unsigned(item.page + 1));
                    console02_icons += !item.icon.empty();
                    item.name = console02_ansi(item.name);
                    item.stat = console02_ansi(item.stat);
                    console02_items.push_back(item);
                    if (console02_items.size() > 65536) {
                        valid = false;
                        break;
                    }
                }
                if (b == data.npos) break;
                a = b + 1;
            }
            if (!valid) {
                console02_items.clear();
                console02_pages = console02_icons = 0;
                console02_notice = "Item table invalid; browser disabled";
            }
        } else
            console02_notice = "Item table missing; install data/kja_console_items_v001.tsv";
        spawnui_configure(ini);
        console02_load_spawns();
        if (spawnui02 && kja_modb::campaign_session.bound &&
            kja_modb::campaign_session.campaign == kja_modb::Campaign::k1) {
            for (const auto& entry : kja_spawn_campaign::rows)
                console02_spawn_rows.push_back(
                    {entry.meta.utc, entry.source, entry.group, entry.scope, .40f, false, false, "", &entry});
            if (kja_spawnall::enabled) {
                for (const auto& entry : kja_spawn_catalog256::reviewed)
                    console02_spawn_rows.push_back({entry.meta.utc, entry.source, entry.group, entry.scope,
                                                    entry.radius, false, false, "", &entry});
            }
            log("SPAWNUICAMPAIGN202 exact_k1_rows=%u provider=effective_CRes",
                unsigned(std::size(kja_spawn_campaign::rows)));
        }
        if (GetPrivateProfileIntW(L"kja", L"bhroster02_bendak", 0, ini) == 1)
            console02_spawn_rows.push_back(
                {"br02_bendak", "br02_bendak", "Bosses", "kja_foundry", .40f, false, false, ""});
        if (GetPrivateProfileIntW(L"kja", L"testmap01", 0, ini) == 1) {
            if ((!kja_modb::campaign_session.bound || kja_modb::campaign_session.campaign != kja_modb::Campaign::k1) &&
                GetPrivateProfileIntW(L"kja", L"testmap02_calo", 0, ini) == 1)
                console02_spawn_rows.push_back(
                    {"foundry_calo", "tm02_calo", "Bosses", "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"testmap02_bandon", 0, ini) == 1)
                console02_spawn_rows.push_back(
                    {"foundry_bandon", "tm02_bandon", "Bosses", "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"testmap02_malak", 0, ini) == 1)
                console02_spawn_rows.push_back(
                    {"foundry_malak", "tm02_malak", "Bosses", "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back({"foundry_br03_davik", "br03_davik", "Mercenaries and NPCs",
                                                "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back({"foundry_br03_mandalore", "br03_mandalore", "Mandalorians",
                                                "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back(
                    {"foundry_br03_mira", "br03_mira", "Mercenaries and NPCs", "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back({"foundry_br03_canderous", "br03_canderous", "Mandalorians",
                                                "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back(
                    {"foundry_br03_hk", "br03_hk", "Droids", "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back(
                    {"foundry_br03_ram", "br03_ram", "Mercenaries and NPCs", "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back({"foundry_br03_flyer", "br03_flyer", "Mercenaries and NPCs",
                                                "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back({"foundry_br03_stealth", "br03_stealth", "Mercenaries and NPCs",
                                                "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back({"foundry_br03_zhug_air", "br03_zhug_air", "Mercenaries and NPCs",
                                                "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back({"foundry_br03_zhug_flame", "br03_zhug_flame", "Mercenaries and NPCs",
                                                "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back({"foundry_br03_zhug_rocket", "br03_zhug_rocket", "Mercenaries and NPCs",
                                                "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back({"foundry_br03_twin_suns", "br03_twin_suns", "Mercenaries and NPCs",
                                                "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back({"foundry_br03_dxun_scout", "br03_dxun_scout", "Mercenaries and NPCs",
                                                "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back({"foundry_br03_circle", "br03_circle", "Mercenaries and NPCs",
                                                "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back({"foundry_br03_assassin", "br03_assassin", "Mercenaries and NPCs",
                                                "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back({"foundry_br03_grenadier", "br03_grenadier", "Mercenaries and NPCs",
                                                "kja_foundry", .40f, false, false, ""});
            if (GetPrivateProfileIntW(L"kja", L"bhroster03_foundry", 0, ini) == 1)
                console02_spawn_rows.push_back({"foundry_br03_wrist", "br03_wrist", "Mercenaries and NPCs",
                                                "kja_foundry", .40f, false, false, ""});
        }
        if (consolefix3_enabled)
            for (const char* kind : {"native", "flyer"}) {
                const auto* rows = kja_consolefix3::route_rows(kja_e09_k2::cfg, kind);
                for (size_t n = 0; n < rows->size(); ++n) {
                    const auto& r = (*rows)[n];
                    console02_spawn_rows.push_back({"route " + std::string(kind) + " " + std::to_string(n + 1), r.templ,
                                                    "Test bodies | " + std::to_string(n + 1) + "/" +
                                                        std::to_string(rows->size()) + " " + kja_consolefix3::label(r),
                                                    "", .75f, false, false, ""});
                }
            }
        std::stable_sort(console02_spawn_rows.begin(), console02_spawn_rows.end(),
                         [](const Console02SpawnRow& a, const Console02SpawnRow& b) {
                             return a.group == b.group ? a.name < b.name : a.group < b.group;
                         });
        devcon_editor.history.clear();
        devcon_editor.history_limit = 200;
        devcon_history = std::wstring(directory) + L"\\kja_console_history.txt";
        std::string history;
        if (console02_read(devcon_history, history, 200 * 501)) {
            size_t a = 0;
            while (a < history.size()) {
                auto b = history.find('\n', a);
                auto s = history.substr(a, b - a);
                if (!s.empty() && s.back() == '\r') s.pop_back();
                if (!console02_binding_meta(s) && kja_devcon::parse(s).error.empty()) devcon_editor.remember(s);
                if (b == history.npos) break;
                a = b + 1;
            }
        }
        devcon_print("F6: Spawn / Items / Editor | feats or powers opens the character picker");
    }
    log("CONSOLE02 config v001 enabled=%d items=%u icons=%u pages=%u spawn_rows=%u cheats=killall,clear",
        int(console02_active()), unsigned(console02_items.size()), console02_icons, console02_pages,
        unsigned(console02_spawn_rows.size()));
}
bool console02_save_history() {
    if (!console02_enabled) return false;
    if (!console02_active()) return true;
    // This feature writes only its bounded history file; no staging/temp, bind, save or extra log file.
    HANDLE h = CreateFileW(devcon_history.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        console02_result("history refused: file unavailable");
        return true;
    }
    bool ok = true;
    size_t metadata = 0;
    for (unsigned n = 0; n < console02_bindings.size(); ++n)
        if (!console02_bindings[n].empty()) {
            const auto s = "#bind F" + std::to_string(n + 1) + " " + console02_bindings[n] + "\n";
            DWORD wrote = 0;
            if (!WriteFile(h, s.data(), DWORD(s.size()), &wrote, nullptr) || wrote != s.size()) ok = false;
            ++metadata;
        }
    const size_t retained = 200 - metadata;
    size_t begin = devcon_editor.history.size() > retained ? devcon_editor.history.size() - retained : 0;
    for (size_t i = begin; i < devcon_editor.history.size(); ++i) {
        auto s = devcon_editor.history[i] + "\n";
        DWORD n = 0;
        if (!WriteFile(h, s.data(), DWORD(s.size()), &n, nullptr) || n != s.size()) {
            ok = false;
            break;
        }
    }
    if (ok) ok = FlushFileBuffers(h) != FALSE;
    CloseHandle(h);
    if (!ok) console02_result("history refused: short write");
    return true;
}
bool console02_browser_open() {
    return console02_active() && (console02_tab != 0 || featui01::active());
}
void console02_track_spawn(uint32_t id, uint32_t area, uintptr_t identity) {
    if (!console02_active() || !id || !identity) return;
    console02_spawned.push_back(
        {id, area, identity}); // stale identities are pruned each tick; no silent untracked spawn
}
void console02_changed_tab(int tab) {
    console02_tab = tab;
    console02_scroll = 0;
    console02_filter.clear();
    console02_hits.clear();
}
void console02_queue(const std::string& text) {
    if (devcon_queue.size() < 8) {
        devcon_queue.push_back(text);
        if (text.rfind("su02spawn ", 0) == 0)
            log("CONSOLE363 panel queued serial=%ld line=%s", consolefix4_open_serial, text.c_str());
        devcon_editor.remember(text);
        devcon_save_history();
    } else
        console02_notice = "Command queue full";
}
bool console02_complete() {
    if (!console02_active()) return false;
    auto& e = devcon_editor;
    auto matches = kja_console02::complete(e.line, e.cursor, console02_items);
    {
        const auto prefix = e.line.substr(0, std::min(e.cursor, e.line.size()));
        const auto parsed = kja_devcon::parse(prefix);
        if (parsed.words.size() <= 1 && prefix.find(' ') == std::string::npos)
            for (const char* s :
                 {"status", "equip", "unequip", "spawnutc", "ai", "su02open", "guide", "emote", "mdmaster", "mdpad"})
                if (std::string(s).compare(0, prefix.size(), kja_devcon::lower(prefix)) == 0) matches.push_back(s);
    }
    {
        auto more = kja_console04::complete(e.line, e.cursor);
        matches.insert(matches.end(), more.begin(), more.end());
    }
    {
        auto native = console05_complete(e.line, e.cursor);
        matches.insert(matches.end(), native.begin(), native.end());
    }
    {
        auto extra = kja_console03::completion(e.line, e.cursor);
        matches.insert(matches.end(), extra.begin(), extra.end());
        std::sort(matches.begin(), matches.end());
        matches.erase(std::unique(matches.begin(), matches.end()), matches.end());
    }
    const auto prefix = e.line.substr(0, e.cursor);
    const auto parsed = kja_devcon::parse(prefix);
    if (!parsed.words.empty() && kja_devcon::lower(parsed.words[0]) == "spawn" &&
        ((parsed.words.size() == 1 && prefix.back() == ' ') || (parsed.words.size() == 2 && prefix.back() != ' '))) {
        const auto word = prefix.back() == ' '       ? std::string()
                          : parsed.words.size() == 2 ? kja_devcon::lower(parsed.words[1])
                                                     : std::string();
        for (size_t n = 0; n < console02_spawn_rows.size(); ++n) {
            const auto& row = console02_spawn_rows[n];
            if (console02_spawn_visible(n) && row.group.compare(0, 11, "Test bodies") != 0 &&
                row.name.compare(0, word.size(), word) == 0)
                matches.push_back(row.name);
        }
        if (spawnui02)
            for (const char* mode : {"undo", "remove"})
                if (std::string(mode).compare(0, word.size(), word) == 0) matches.push_back(mode);
        if (consolefix3_enabled)
            for (const char* mode : {"raw", "route"})
                if (std::string(mode).compare(0, word.size(), word) == 0) matches.push_back(mode);
        std::sort(matches.begin(), matches.end());
        matches.erase(std::unique(matches.begin(), matches.end()), matches.end());
    }
    if (spawnui02 && !parsed.words.empty() && parsed.words[0] == "ai" && prefix.find(' ') != std::string::npos) {
        const auto part = prefix.substr(prefix.find(' ') + 1);
        for (const char* s : {"on", "off"})
            if (std::string(s).compare(0, part.size(), part) == 0) matches.push_back(s);
    }
    if (matches.empty() && !parsed.words.empty() && prefix.find(' ') != std::string::npos) {
        const auto cmd = kja_devcon::lower(parsed.words[0]);
        if (cmd == "modules" || cmd == "npc" || cmd == "jka" || cmd == "renderer" || cmd == "log" || cmd == "global")
            matches = kja_devcon::candidates(e.line, e.cursor, devcon_modules, devcon_resources);
    }
    e.complete(matches);
    if (matches.size() > 1) {
        std::string s = "CONSOLE02 suggestions";
        for (size_t i = 0; i < std::min<size_t>(matches.size(), 6); ++i) s += " " + matches[i];
        if (matches.size() > 6) s += " ...";
        devcon_print(s);
    }
    return true;
}
// Use the same two-way hostility definition as raw spawn and ENEMYAI09.
bool console02_hostile(uint32_t id, uint32_t actor) {
    return kja_enemy_native::is_enemy(id, actor) || kja_enemy_native::is_enemy(actor, id);
}
#include "MDUI13S1_console_v002.inl"
bool console02_execute(const std::string& text) {
    if (!console02_active()) return false;
    if (md13s1_console_execute(text)) return true;
    auto p = kja_devcon::parse(text);
    if (p.words.empty()) return false;
    const auto cmd = kja_devcon::lower(p.words[0]);
    const bool extended_spawn = cmd == "spawn" && p.words.size() > 1 && !kja_console01::spawn(p.words[1]);
    const bool owned = cmd == "items" || cmd == "spawn" && p.words.size() == 1 || extended_spawn || cmd == "give" ||
                       cmd == "help" || cmd == "killall" || cmd == "clear" || cmd == "shot" || cmd == "bind" ||
                       cmd == "unbind" || kja_console02::unavailable(cmd);
    if (!owned) return false;
    if (!p.error.empty()) {
        console02_result(cmd + " refused: " + p.error);
        return true;
    }
    if (console02_binding_execute(p)) return true;
    if (extended_spawn) {
        int count = 1;
        if (p.words.size() > 3 || (p.words.size() == 3 && !kja_devcon::integer(p.words[2], 1, 7, count))) {
            console02_result("spawn refused: spawn <name> [1..7]");
            return true;
        }
        const auto name = kja_devcon::lower(p.words[1]);
        const Console02SpawnRow* chosen = nullptr;
        for (const auto& row : console02_spawn_rows)
            if (row.name == name || (!row.campaign && row.utc == name)) {
                chosen = &row;
                break;
            }
        if (!chosen) {
            console02_result("spawn refused: name has no covered browser row");
            return true;
        }
        devcon_native::Position position{};
        if (!devcon_native::idle() || !devcon_native::position(position)) {
            console02_result("spawn refused: stable K2 world required");
            return true;
        }
        if (!spawnui02_arena(chosen->utc.c_str()) &&
            !kja_testfix12l::module_scope(chosen->modules, kja_devcon::lower(position.module), chosen->foundry)) {
            console02_result(
                "spawn refused: this covered template is module-local; current module is not in its census scope");
            return true;
        }
        if (!console02_campaign_available(*chosen, kja_devcon::lower(position.module))) {
            console02_result("spawn refused: the effective campaign template changed");
            return true;
        }
        kja_console01::Spawn row{chosen->name.c_str(), chosen->utc.c_str(), chosen->npc.c_str(),
                                 chosen->radius,       chosen->big,         chosen->foundry};
        console01_spawn(row, count, position);
        return true;
    }
    if (cmd == "items" || cmd == "spawn") {
        if (p.words.size() != 1) {
            console02_result("items refused: usage items");
            return true;
        }
        console02_changed_tab(cmd == "items" ? 1 : 3);
        console02_result(cmd + " browser open rows=" +
                         std::to_string(cmd == "items" ? console02_items.size() : console02_spawn_rows.size()));
        return true;
    }
    if (cmd == "help") {
        if (p.words.size() == 2) {
            const auto cmd = kja_devcon::lower(p.words[1]);
            const auto* extra = kja_console03::help(cmd);
            console02_result(extra ? extra : kja_console02::help(cmd));
            return true;
        }
        if (p.words.size() != 1) {
            console02_result("help refused: usage help [command]");
            return true;
        }
        console02_result(
            "help ai [on|off] su02open where noclip god kill give setforce items spawn party killall clear fp givepower takepower heal xp level credits; Cheats tab: native K2 stats + scoped 1 Hz refill leases; remaining cheats label NOT DONE");
        return true;
    }
    if (cmd == "give") {
        // Preserve native resref commands exactly, while accepting a unique quoted display name.
        if (p.words.size() < 2 || p.words.size() > 3) {
            console02_result("give refused: give <resref or quoted display name> [1..99]");
            return true;
        }
        if (kja_devcon::resref(p.words[1])) {
            for (const auto& i : console02_items)
                if (i.resref == kja_devcon::lower(p.words[1])) {
                    if (i.stat.compare(0, 8, "unknown;") == 0) {
                        console02_result("give refused: catalog UTI has no installed baseitems row (" + i.resref + ")");
                        return true;
                    }
                    return false;
                }
        }
        const auto query = kja_devcon::lower(p.words[1]);
        const kja_console02::Item* found = nullptr;
        unsigned count = 0;
        for (const auto& i : console02_items)
            if (kja_devcon::lower(i.name) == query) {
                found = &i;
                ++count;
            }
        if (count == 1) {
            if (found->stat.compare(0, 8, "unknown;") == 0) {
                console02_result("give refused: catalog UTI has no installed baseitems row (" + found->resref + ")");
                return true;
            }
            console01_execute("give " + found->resref + (p.words.size() == 3 ? " " + p.words[2] : ""));
            return true;
        }
        if (count > 1) {
            console02_result("give refused: display name is ambiguous; use Tab and select a resref");
            return true;
        }
        return false;
    }
    if (cmd == "shot") {
        console02_result("shot refused: CONSOLE02 console writes only its history file; screenshots are caller-owned");
        return true;
    }
    if (const auto reason = kja_console02::unavailable(cmd)) {
        console02_result(cmd + " refused: " + reason);
        return true;
    }
    if (p.words.size() != 1) {
        console02_result(cmd + " refused: no arguments expected");
        return true;
    }
    devcon_native::Position pos{};
    kja_testkit_native::Vm vm{};
    if (!devcon_native::idle() || !devcon_native::position(pos) ||
        kja_testkit_native::open(vm) != kja_testkit_native::Open::ok) {
        console02_result(cmd + " refused: stable K2 world and qualified VM required");
        return true;
    }
    if (cmd == "killall") {
        struct Target {
            uint32_t id;
            uintptr_t identity;
        };
        std::vector<Target> targets;
        bool ended = false;
        for (unsigned n = 0; n < 4096; ++n) {
            uint32_t id = 0;
            if (!devcon_native::enumerate(vm, pos.area, n == 0, id)) {
                console02_result("killall refused: area enumeration failed before any death effect");
                return true;
            }
            if (id == kja_testkit_native::invalid_object) {
                ended = true;
                break;
            }
            if (id != pos.actor && !kja_companion_native::member(id) && console01_native::alive(id, pos.area) &&
                console02_hostile(id, pos.actor))
                targets.push_back({id, console01_native::identity(id)});
        }
        if (!ended) {
            console02_result("killall refused: area enumeration did not terminate before any death effect");
            return true;
        }
        unsigned applied = 0, dead = 0, refused = 0;
        for (auto t : targets) {
            devcon_native::Position now{};
            if (!console02_active() || !devcon_native::idle() || !devcon_native::position(now) ||
                !console01_same(now, pos) || !t.identity || console01_native::identity(t.id) != t.identity ||
                !console01_native::alive(t.id, pos.area) || !console02_hostile(t.id, pos.actor) ||
                !console01_native::death(vm, t.id, pos.actor)) {
                ++refused;
                continue;
            }
            ++applied;
            kja_enemy_native::Facts after{};
            const bool hp_known = kja_enemy_native::facts(t.id, after, false) && after.valid && after.area == pos.area;
            if (hp_known && after.hp <= 0) ++dead; // A failed native read is pending, never a fabricated death.
            int plot = -1;
            const bool plot_known = console01_native::plot(vm, t.id, false, plot);
            bool tracked = false;
            for (const auto& s : console02_spawned)
                if (s.id == t.id && s.area == pos.area && s.identity == t.identity) {
                    tracked = true;
                    break;
                }
            char detail[384];
            snprintf(
                detail, sizeof detail,
                "killall_target id=%08x death_effect=applied hp_known=%d hp=%d plot=%d plot_known=%d console_created=%d result=%s",
                t.id, int(hp_known), hp_known ? after.hp : -1, plot, int(plot_known), int(tracked),
                hp_known && after.hp <= 0 ? "dead" : "resisted_or_pending");
            console02_result(detail);
        }
        console02_result(
            "killall K2 targets=" + std::to_string(targets.size()) + " effects=" + std::to_string(applied) +
            " dead=" + std::to_string(dead) + " resisted_or_pending=" + std::to_string(applied - dead) +
            " refused=" + std::to_string(refused) +
            (applied > dead ? "; survivor_details=killall_target cleanup=clear_console_created_only" : ""));
        return true;
    }
    if (cmd == "clear") {
        unsigned requested = 0, refused = 0, gone = 0;
        for (auto& s : console02_spawned) {
            if (!s.id) continue;
            if (console01_native::identity(s.id) != s.identity) {
                s.id = 0;
                ++gone;
                continue;
            }
            devcon_native::Position now{};
            if (s.area != pos.area || s.id == pos.actor || !devcon_native::idle() || !devcon_native::position(now) ||
                !console01_same(now, pos) || !console01_native::erase_created(vm, s.id)) {
                ++refused;
                continue;
            }
            ++requested;
            if (console01_native::identity(s.id) != s.identity) {
                s.id = 0;
                ++gone;
            }
        }
        console02_spawned.erase(std::remove_if(console02_spawned.begin(), console02_spawned.end(),
                                               [](const Console02Spawn& s) { return !s.id; }),
                                console02_spawned.end());
        console02_result("clear K2 destruction_requested=" + std::to_string(requested) +
                         " confirmed_gone_or_stale=" + std::to_string(gone) + " refused=" + std::to_string(refused) +
                         "; native delayed destruction retained for readback");
        return true;
    }
    return false;
}
namespace partymgr50 {
constexpr int tab = 7, select_hit = 5071, write_hit = 5072;
void hit(int action, int index);
}
namespace item363 {
bool input(UINT, WPARAM, LPARAM);
void hit(int, int);
}
bool console02_message(UINT m, WPARAM wp, LPARAM lp) {
    if (!console02_active()) return false;
    if (m == WM_DESTROY) {
        console02_shutdown();
        return false;
    }
    if (spawnui_enabled && console02_tab == 3 && InterlockedCompareExchange(&devcon_open, 0, 0) &&
        spawnui_message(m, wp, lp))
        return true;
    if (m == WM_MOUSEMOVE || m == WM_LBUTTONDOWN) {
        auto win = static_cast<HWND>(InterlockedCompareExchangePointer(&game_window, nullptr, nullptr));
        RECT client{};
        if (win && GetClientRect(win, &client) && client.right > 0 && client.bottom > 0) {
            console02_mouse_x = float(static_cast<short>(LOWORD(lp))) * console02_width / client.right;
            console02_mouse_y =
                console02_height - float(static_cast<short>(HIWORD(lp))) * console02_height / client.bottom;
        }
        if (m == WM_LBUTTONDOWN) {
            // Copy before changing a view clears the hit list.
            const auto hits = console02_hits;
            for (const auto& hit : hits)
                if (hit.rect.hit(console02_mouse_x, console02_mouse_y)) {
                    if (hit.action >= 3631 && hit.action <= 3638)
                        item363::hit(hit.action, hit.index);
                    else if (hit.action == 6131)
                        mdcomp13s1_choose(hit.index);
                    else if (hit.action == partymgr50::select_hit || hit.action == partymgr50::write_hit)
                        partymgr50::hit(hit.action, hit.index);
                    else if (hit.action == 1) {
                        if (hit.index == partymgr50::tab)
                            console02_queue("party");
                        else
                            console02_changed_tab(hit.index);
                    } else if (hit.action == 2) {
                        console02_category = hit.index;
                        console02_scroll = 0;
                    } else if (hit.action == 3 && hit.index >= 0 && size_t(hit.index) < console02_items.size()) {
                        const auto& item = console02_items[size_t(hit.index)];
                        const int count = (wp & MK_SHIFT) ? 5 : 1;
                        console02_queue("give " + item.resref + " " + std::to_string(count));
                        if (wp & MK_CONTROL) console02_result("item resref=" + item.resref);
                    } else if (hit.action == 4 && hit.index >= 0 && size_t(hit.index) < console02_spawn_rows.size()) {
                        const auto& row = console02_spawn_rows[size_t(hit.index)];
                        if (!spawnpick_browser_arm(size_t(hit.index)))
                            console02_queue("spawn " + row.name +
                                            (row.group.compare(0, 11, "Test bodies") == 0
                                                 ? ""
                                                 : " " + std::to_string(console02_spawn_count)));
                    } else if (hit.action == 42) {
                        consolefix3_test_page = !consolefix3_test_page;
                        console_spawnall_group = 0;
                        console02_scroll = 0;
                    } else if (hit.action == 43) {
                        console_spawnall_group = hit.index;
                        console02_scroll = 0;
                    } else if (hit.action == 44 && spawnpick_enabled && spawnnear_enabled)
                        console02_queue("spawn here");
                    else if (hit.action == 5) {
                        console02_spawn_count = std::clamp(hit.index, 1, 7);
                        if (spawnpick_enabled) spawnpick_count(console02_spawn_count);
                    } else if (hit.action == 6 && hit.index >= 0 &&
                               size_t(hit.index) < std::size(kja_console03::buttons)) {
                        const auto* command = kja_console03::buttons[hit.index].command;
                        if (!strcmp(command, "@maxforce")) {
                            if (devcon_queue.size() <= 5) {
                                console02_queue("fp max");
                                console02_queue("givepower all");
                                console02_queue("setforce all 3");
                                console02_notice =
                                    "Max Force queued: fp max + givepower all + setforce all 3 (each reports its own native result)";
                            } else
                                console02_notice = "Max Force needs three free command queue slots";
                        } else
                            console02_queue(command);
                    } else if (hit.action == 70 && md13s1_emotes) {
                        if (hit.index < 0)
                            console02_queue("emote stop");
                        else if (size_t(hit.index) < std::size(kja_mdui13s1::emotes))
                            console02_queue(std::string("emote ") + kja_mdui13s1::emotes[hit.index].id);
                    } else if (hit.action >= 7)
                        console04_ui_click(hit.action, hit.index);
                    return true;
                }
        }
        return console02_browser_open();
    }
    if (!console02_browser_open()) return false;
    if (console02_tab == 1 && item363::input(m, wp, lp)) return true;
    if (mdcomp13s1_message(m, wp, lp)) return true;
    if (console02_tab == 4 && console04_message(m, wp, lp)) return true;
    if (m == WM_CHAR || m == WM_SYSCHAR) {
        if (console02_tab >= 5) return true;
        if (wp >= 32 && wp < 127 && console02_filter.size() < 80) {
            console02_filter += char(wp);
            console02_scroll = 0;
        }
        return true;
    }
    if (m == WM_MOUSEWHEEL) {
        console02_scroll = std::max(0, console02_scroll + (GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -1 : 1));
        return true;
    }
    if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) {
        if (wp == VK_RETURN && console02_tab == 3 && spawnpick_enabled && spawnnear_enabled) {
            if (!(lp & (1L << 30))) console02_queue("spawn here");
        } else if (wp == VK_ESCAPE)
            console02_changed_tab(0);
        else if (wp == VK_BACK && !console02_filter.empty()) {
            console02_filter.pop_back();
            console02_scroll = 0;
        } else if (wp == VK_PRIOR)
            console02_scroll = std::max(0, console02_scroll - 4);
        else if (wp == VK_NEXT)
            console02_scroll += 4;
        else if (wp == VK_HOME)
            console02_scroll = 0;
        return true;
    }
    return (m >= WM_KEYFIRST && m <= WM_KEYLAST) || (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || m == WM_INPUT;
}

devcon_native::Position console02_last_scope;
void console02_tick() {
    if (!console02_active()) {
        console02_tab = 0;
        console02_hits.clear();
        console02_bound_queue.clear();
        return;
    }
    console02_binding_tick();
    const auto script = kja_script::read();
    devcon_native::Position p{};
    const bool world = !script.fault && !script.loading && !script.no_world && devcon_native::position(p);
    console02_refresh_spawns(p, world);
    if (script.loading || script.no_world ||
        (world && console02_last_scope.valid && !console01_same(p, console02_last_scope))) {
        console02_spawned.clear(); // never carry destruction authority across a load/area/actor incarnation
    }
    if (world)
        console02_last_scope = p;
    else if (script.loading || script.no_world)
        console02_last_scope = {};
    if (world)
        console02_spawned.erase(
            std::remove_if(console02_spawned.begin(), console02_spawned.end(),
                           [](const Console02Spawn& s) { return console01_native::identity(s.id) != s.identity; }),
            console02_spawned.end());
}
