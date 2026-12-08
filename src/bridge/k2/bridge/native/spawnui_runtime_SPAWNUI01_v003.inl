// Included after SPAWNPICK runtime. UI events queue the existing game-thread arm command.
struct SpawnuiRow {
    const kja_spawnui::Meta* meta = nullptr;
    int runtime = -1, fallback = -1;
    const kja_spawn_campaign::Entry* campaign = nullptr;
    std::string search;
};
struct SpawnuiImage {
    int page = -1, cell = -1, set = 0;
    bool similar = false;
}; // Set 1 = the full thumbnail set (cut-out cells); similar = a stand-in picture
std::vector<SpawnuiRow> spawnui_rows;
std::vector<int> spawnui_filtered;
std::map<std::string, SpawnuiImage> spawnui_images;
std::string spawnui_last_filter = "\1";
int spawnui_selected = 0, spawnui_page_rows = 1;
bool spawnui_built = false, spawnui_thumbnails = true, spawnui_draw_logged = false;
#include "spawnui03_search_v001.inl"
void spawnui_configure(const wchar_t* ini) {
    spawnui02_configure(ini);
    spawnui_enabled = GetPrivateProfileIntW(L"kja", L"spawnui01", 1, ini) != 0;
    spawnui_thumbnails = GetPrivateProfileIntW(L"kja", L"spawnui01_thumbnails", 1, ini) != 0;
    log("SPAWNUI01 config v001 enabled=%d thumbnails=%d source_rows=%u path=CONSOLE02_guarded_GL pause=inherited_devcon input=exclusive_when_open",
        int(spawnui_enabled), int(spawnui_thumbnails), unsigned(std::size(kja_spawnui::metadata)));
}
void spawnui_build() {
    if (spawnui_built) return;
    spawnui_built = true;
    std::map<std::string, int> table;
    for (size_t n = 0; n < console02_spawn_rows.size(); ++n) {
        const auto& row = console02_spawn_rows[n];
        if (row.campaign) {
            const auto& m = row.campaign->meta;
            spawnui_rows.push_back(
                {&m, int(n), -1, row.campaign,
                 kja_devcon::lower(std::string(m.name) + " " + m.resref + " " + row.group + " " + m.model + " " +
                                   row.modules + " " + m.utc + " " + row.utc + " " + row.campaign->origin_label)});
        } else
            table.emplace(row.utc, int(n));
    }
    std::map<std::string, unsigned> identities;
    for (const auto& m : kja_spawnui::metadata) ++identities[m.resref];
    for (const auto& m : kja_spawnui::metadata) {
        auto it = table.find(m.utc), original = table.find(m.resref);
        if (testmap01_row(m.utc) && it == table.end()) continue;
        if (it == table.end() &&
            (!strncmp(m.utc, "br02_", 5) || !strncmp(m.utc, "br03_", 5) || !strncmp(m.utc, "tm02_", 5)))
            continue;
        // A multi-variant resref cannot safely identify one original source; it needs the unique arena copy.
        const int fallback = identities[m.resref] == 1 && original != table.end() ? original->second : -1;
        spawnui_rows.push_back({&m, it == table.end() ? -1 : it->second, fallback});
    }
    std::stable_sort(spawnui_rows.begin(), spawnui_rows.end(), [](const SpawnuiRow& a, const SpawnuiRow& b) {
        int k = _stricmp(a.meta->name, b.meta->name);
        return k ? k < 0 : strcmp(a.meta->utc, b.meta->utc) < 0;
    });
    spawnui03_bind_index();
    // The full set (kja_spawnui02_thumbnails_v001.tsv, 3,138 rows, installed in both games) is read first; the newer
    // per-game index overrides it.
    const auto read_index = [&](const wchar_t* leaf, int set) {
        std::string data;
        if (!console02_read(console02_data_path(leaf), data, 1024 * 1024)) return;
        size_t a = data.find('\n');
        if (a != data.npos)
            ++a;
        else
            a = data.size();
        while (a < data.size()) {
            auto b = data.find('\n', a);
            auto line = data.substr(a, b - a);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto f = kja_console02::fields(line);
            int page = -1, cell = -1;
            if (f.size() == 3 && kja_devcon::resref(f[0]) && kja_devcon::integer(f[1], 0, 127, page) &&
                kja_devcon::integer(f[2], 0, 63, cell))
                spawnui_images[f[0]] = SpawnuiImage{page, cell, set};
            if (b == data.npos) break;
            a = b + 1;
        }
    };
    unsigned own = 0, same_look = 0, same_name = 0, stand_in = 0;
    if (spawnui_thumbnails) {
        if (spawnui02) read_index(L"data\\kja_spawnui02_thumbnails_v001.tsv", 1);
        read_index(spawnui02 ? L"data\\kja_spawnui03_k2_v001.tsv" : L"data\\kja_spawnui_thumbnails_v001.tsv", 0);
        own = unsigned(spawnui_images.size());
        if (spawnui02) {
            // Rows without a picture of their own borrow one: the same model and appearance row, else the same name (a Foundry
            // copy of a campaign character), else a named stand-in. The last two are marked: the detail panel says "Similar NPC
            // shown".
            const auto plain = [](const char* name) {
                std::string n = kja_devcon::lower(std::string(name));
                const auto cut = n.find_first_of("({[");
                if (cut != n.npos) n.resize(cut);
                while (!n.empty() && n.back() == ' ') n.pop_back();
                return n;
            };
            std::map<std::string, SpawnuiImage> looks, names;
            for (const auto& r : spawnui_rows) {
                const auto i = spawnui_images.find(r.meta->utc);
                if (i == spawnui_images.end()) continue;
                if (r.meta->appearance > 0) {
                    looks.emplace(std::string(r.meta->model) + "#" + std::to_string(r.meta->appearance), i->second);
                    if (!r.campaign || r.campaign->origin != 1)
                        looks.emplace("#" + std::to_string(r.meta->appearance), i->second);
                }
                names.emplace(plain(r.meta->name), i->second);
            }
            static constexpr const char* stand[][2] = {
                {"br03_canderous", "mandalorian"},   {"br03_hk", "hk-50"},
                {"br03_ram", "gamorrean"},           {"br03_flyer", "mandalorian"},
                {"br03_circle", "mandalorian"},      {"br03_stealth", "mandalorian"},
                {"br03_wrist", "mandalorian"},       {"br03_zhug_air", "zhug"},
                {"br03_zhug_flame", "zhug"},         {"br03_zhug_rocket", "zhug"},
                {"br03_twin_suns", "twin suns"},     {"br03_dxun_scout", "mandalorian scout"},
                {"br03_grenadier", "sith grenadier"}};
            for (const auto& r : spawnui_rows) {
                if (spawnui_images.count(r.meta->utc)) continue;
                auto hit = looks.end();
                if (r.meta->appearance > 0) {
                    if (*r.meta->model)
                        hit = looks.find(std::string(r.meta->model) + "#" + std::to_string(r.meta->appearance));
                    else if (!r.campaign || r.campaign->origin != 1)
                        hit = looks.find("#" + std::to_string(r.meta->appearance));
                }
                if (hit != looks.end()) {
                    spawnui_images.emplace(r.meta->utc, hit->second);
                    ++same_look;
                    continue;
                }
                const auto named = names.find(plain(r.meta->name));
                if (named != names.end()) {
                    auto image = named->second;
                    image.similar = true;
                    spawnui_images.emplace(r.meta->utc, image);
                    ++same_name;
                    continue;
                }
                for (const auto& s : stand)
                    if (!strcmp(s[0], r.meta->utc)) {
                        const auto donor = names.find(s[1]);
                        if (donor != names.end()) {
                            auto image = donor->second;
                            image.similar = true;
                            spawnui_images.emplace(r.meta->utc, image);
                            ++stand_in;
                        }
                        break;
                    }
            }
        }
    }
    log("THUMBS50 index v001 own=%u same_look=%u same_name=%u stand_in=%u rows=%u without=%u", own, same_look,
        same_name, stand_in, unsigned(spawnui_rows.size()),
        unsigned(std::count_if(spawnui_rows.begin(), spawnui_rows.end(),
                               [](const SpawnuiRow& r) { return !spawnui_images.count(r.meta->utc); })));
    log("SPAWNUI01 catalog rows=%u mapped=%u previews=%u missing_data_rows_remain_visible=1",
        unsigned(spawnui_rows.size()), unsigned(table.size()), unsigned(spawnui_images.size()));
}
void spawnui02_apply_filters();
bool spawnui_campaign_match(const std::string& needle, const std::string& haystack) {
    size_t begin = 0;
    while (begin < needle.size()) {
        begin = needle.find_first_not_of(" ", begin);
        if (begin == std::string::npos) break;
        const auto end = needle.find(' ', begin);
        if (haystack.find(needle.substr(begin, end - begin)) == std::string::npos) return false;
        begin = end;
    }
    return true;
}
void spawnui_filter() {
    spawnui_build();
    if (spawnui_last_filter == console02_filter) return;
    spawnui_last_filter = console02_filter;
    spawnui_filtered.clear();
    console02_hits.clear();
    if (spawnui02) {
        spawnui03_search(console02_filter);
        if (!console02_filter.empty()) {
            spawnui_filtered.erase(std::remove_if(spawnui_filtered.begin(), spawnui_filtered.end(),
                                                  [](int n) { return spawnui_rows[size_t(n)].campaign != nullptr; }),
                                   spawnui_filtered.end());
            const auto query = kja_devcon::lower(console02_filter);
            for (size_t i = 0; i < spawnui_rows.size(); ++i) {
                const auto& row = spawnui_rows[i];
                if (row.campaign && spawnui_campaign_match(query, row.search)) spawnui_filtered.push_back(int(i));
                if ((query == "hk" || query == "hk50" || query == "hk 50" || query == "hk-50") &&
                    (!strcmp(row.meta->utc, "tm01_hk50") || !strcmp(row.meta->utc, "tm01_hksquad")) &&
                    std::find(spawnui_filtered.begin(), spawnui_filtered.end(), int(i)) == spawnui_filtered.end())
                    spawnui_filtered.push_back(int(i));
            }
        }
        spawnui02_apply_filters();
    } else {
        const auto q = kja_devcon::lower(console02_filter);
        for (size_t n = 0; n < spawnui_rows.size(); ++n) {
            const auto& m = *spawnui_rows[n].meta;
            if (q.empty() ||
                kja_devcon::lower(std::string(m.name) + " " + m.resref + " " + m.utc + " " + m.model).find(q) !=
                    std::string::npos)
                spawnui_filtered.push_back(int(n));
        }
    }
    spawnui_selected = 0;
    console02_scroll = 0;
}
int spawnui_runtime_row(const SpawnuiRow& r) {
    if (testmap01_row(r.meta->utc) && console02_spawn_module != "kja_foundry") return -1;
    if (spawnui02)
        return r.runtime >= 0 && console02_spawn_visible(size_t(r.runtime))
                   ? r.runtime
                   : -1; // full menu requires exact unique arena UTC
    if (r.runtime >= 0 && console02_spawn_visible(size_t(r.runtime))) return r.runtime;
    if (r.fallback >= 0 && console02_spawn_visible(size_t(r.fallback))) return r.fallback;
    return -1;
}
bool spawnui_available(const SpawnuiRow& r) {
    return spawnui_runtime_row(r) >= 0;
}
void spawnui_arm_selected() {
    spawnui_filter();
    if (spawnui_filtered.empty()) return;
    spawnui_selected = std::clamp(spawnui_selected, 0, int(spawnui_filtered.size()) - 1);
    const auto& r = spawnui_rows[size_t(spawnui_filtered[size_t(spawnui_selected)])];
    if (!spawnui_available(r)) {
        console02_notice =
            "Unavailable here: install/enable the arena catalog and use its admitted module; no command queued";
        return;
    }
    const int runtime = spawnui_runtime_row(r);
    spawnpick_browser_arm(size_t(runtime));
    log("SPAWNUI01 arm_queued utc=%s row=%d count=%d native_gate=pending",
        console02_spawn_rows[size_t(runtime)].utc.c_str(), runtime + 1, console02_spawn_count);
}
bool spawnui_open(const std::string& filter) {
    if (!spawnui_enabled || !spawnpick_enabled || !console02_active() || !devcon_cfg.enabled) return false;
    // The console toggle resets the tab and clears the filter.
    devcon_toggle(true);
    console02_changed_tab(3);
    console02_filter = filter;
    spawnui_last_filter = "\1";
    spawnui_filter();
    console02_notice = spawnui02 ? "Click a row or press Enter to spawn nearby. Choose crosshair for aimed placement."
                                 : "Choose a row to arm, close, then use the place key. Missing previews are labelled.";
    spawnui_draw_logged = false;
    if (spawnui02) spawnui02_refilter();
    log("SPAWNUI01 open rows=%u matching=%u pause_requested=%d", unsigned(spawnui_rows.size()),
        unsigned(spawnui_filtered.size()), int(devcon_cfg.pause));
    return true;
}
void spawnui_move(int delta) {
    spawnui_filter();
    if (spawnui_filtered.empty()) return;
    spawnui_selected = std::clamp(spawnui_selected + delta, 0, int(spawnui_filtered.size()) - 1);
    if (spawnui_selected < console02_scroll) console02_scroll = spawnui_selected;
    if (spawnui_selected >= console02_scroll + spawnui_page_rows)
        console02_scroll = spawnui_selected - spawnui_page_rows + 1;
}
bool spawnui_message(UINT m, WPARAM wp, LPARAM lp) {
    if (!spawnui_enabled || console02_tab != 3) return false;
    if (spawnui02) return spawnui02_message(m, wp, lp);
    if (m == WM_MOUSEMOVE || m == WM_LBUTTONDOWN) {
        auto win = static_cast<HWND>(InterlockedCompareExchangePointer(&game_window, nullptr, nullptr));
        RECT client{};
        if (win && GetClientRect(win, &client) && client.right > 0 && client.bottom > 0) {
            console02_mouse_x = float(short(LOWORD(lp))) * console02_width / client.right;
            console02_mouse_y = console02_height - float(short(HIWORD(lp))) * console02_height / client.bottom;
        }
        if (m == WM_LBUTTONDOWN) {
            const auto hits = console02_hits;
            for (const auto& h : hits)
                if (h.rect.hit(console02_mouse_x, console02_mouse_y)) {
                    if (h.action == 80) {
                        spawnui_selected = h.index;
                        spawnui_arm_selected();
                    } else if (h.action == 81)
                        spawnpick_count(console02_spawn_count + h.index);
                    else if (h.action == 82)
                        devcon_toggle(false);
                    else if (h.action == 83) {
                        spawnui_arm_selected();
                    } else if (h.action == 84) {
                        console02_scroll = std::clamp(console02_scroll + h.index * spawnui_page_rows, 0,
                                                      std::max(0, int(spawnui_filtered.size()) - spawnui_page_rows));
                    }
                    return true;
                }
        }
        return true;
    }
    if (m == WM_MOUSEWHEEL) {
        console02_scroll = std::clamp(console02_scroll + (GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -3 : 3), 0,
                                      std::max(0, int(spawnui_filtered.size()) - spawnui_page_rows));
        return true;
    }
    if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) {
        if (wp == VK_ESCAPE) {
            devcon_toggle(false);
            return true;
        }
        if (wp == VK_UP)
            spawnui_move(-1);
        else if (wp == VK_DOWN)
            spawnui_move(1);
        else if (wp == VK_PRIOR)
            spawnui_move(-spawnui_page_rows);
        else if (wp == VK_NEXT)
            spawnui_move(spawnui_page_rows);
        else if (wp == VK_HOME)
            spawnui_move(-int(spawnui_rows.size()));
        else if (wp == VK_END)
            spawnui_move(int(spawnui_rows.size()));
        else if (wp == VK_RETURN) {
            if (!(lp & (1L << 30))) spawnui_arm_selected();
        } else if (wp == VK_OEM_MINUS || wp == VK_SUBTRACT)
            spawnpick_count(console02_spawn_count - 1);
        else if (wp == VK_OEM_PLUS || wp == VK_ADD)
            spawnpick_count(console02_spawn_count + 1);
        else if (wp == VK_BACK && !console02_filter.empty()) {
            console02_filter.pop_back();
            spawnui_filter();
        }
        return true;
    }
    if (m == WM_CHAR || m == WM_SYSCHAR) {
        if (wp >= 32 && wp < 127 && wp != '+' && wp != '-' && wp != '=' && console02_filter.size() < 80) {
            console02_filter += char(wp);
            spawnui_filter();
        }
        return true;
    }
    return (m >= WM_KEYFIRST && m <= WM_KEYLAST) || (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || m == WM_INPUT;
}
