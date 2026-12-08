#include "spawnui02_info_v002.h"
struct Su02Held {
    uint32_t id = 0, area = 0;
    uintptr_t identity = 0;
    uint64_t due = 0;
};
Su02Held spawnui02_held[24]{};
int spawnui02_category = 0, spawnui02_order = 0, spawnui02_minlevel = 0;
enum class SpawnCampaign { all, k1, k2 };
SpawnCampaign spawnui02_campaign = SpawnCampaign::k2; // The menu opens on the table of the game being played
const kja_spawn_catalog256::LegacySource* spawnui02_source(const char* utc) {
    const auto& entries = kja_spawn_catalog256::legacy;
    const auto found = std::lower_bound(std::begin(entries), std::end(entries), utc,
                                        [](const auto& entry, const char* key) { return strcmp(entry.id, key) < 0; });
    return found != std::end(entries) && !strcmp(found->id, utc) ? found : nullptr;
}
unsigned spawnui02_origin(const SpawnuiRow& row) {
    if (row.campaign) return row.campaign->origin;
    const auto* source = spawnui02_source(row.meta->utc);
    return source ? source->origin : 0;
}
// Every row belongs to a table now: bit 1 = KOTOR I, bit 2 = KOTOR II. Rows without a recorded campaign (618 catalog
// rows and most mod rows, origin 0) were hidden by either game filter; the catalog was built from the KOTOR II install
// and its mods, so they are KOTOR II rows, and our own Foundry rows are in both tables.
unsigned spawnui02_table(const SpawnuiRow& row) {
    const unsigned origin = spawnui02_origin(row) & 3u;
    if (origin) return origin;
    const char* utc = row.meta->utc;
    if (!strncmp(utc, "br0", 3) || !strncmp(utc, "tm0", 3)) return 3;
    const auto* source = spawnui02_source(utc);
    if (source && strstr(source->source, "kja_foundry")) return 3;
    return 2;
}
unsigned spawnui02_table_rows
    [3]{}; // NPCs offered per switch position (both, KOTOR I, KOTOR II) under the current search and level filter
volatile LONG spawnui02_epoch = 0;
bool spawnui02_dragging = false, spawnui02_quantity_focus = false, spawnui02_keyheld = false;
unsigned spawnui02_key = VK_F7;
std::string spawnui02_quantity = "1";
float spawnui02_drag_offset = 0;
kja_console02::Rect spawnui02_track{}, spawnui02_thumb{};
std::vector<std::string> spawnui02_favorites, spawnui02_recent;
const kja_su02_info::Info* spawnui02_info(const char* utc) {
    static const auto table = []() {
        std::map<std::string, const kja_su02_info::Info*> t;
        for (const auto& i : kja_su02_info::rows) t.emplace(i.utc, &i);
        return t;
    }();
    auto i = table.find(utc);
    return i == table.end() ? nullptr : i->second;
}
void spawnui02_configure(const wchar_t* ini) {
    spawnui02 = GetPrivateProfileIntW(L"kja", L"spawnui02", 1, ini) != 0;
    spawnui02_scope = GetPrivateProfileIntW(L"kja", L"spawnui02_scope", 1, ini) != 0;
    spawnui02_direct = GetPrivateProfileIntW(L"kja", L"spawnui02_direct", 1, ini) != 0;
    spawnui02_drag = GetPrivateProfileIntW(L"kja", L"spawnui02_drag", 1, ini) != 0;
    spawnui02_skin = GetPrivateProfileIntW(L"kja", L"spawnui02_skin", 1, ini) != 0;
    spawnui02_ai = GetPrivateProfileIntW(L"kja", L"spawnui02_ai", 1, ini) != 0;
    spawnui02_teams = GetPrivateProfileIntW(L"kja", L"spawnui02_teams", 1, ini) != 0;
    spawnui02_hotkey = GetPrivateProfileIntW(L"kja", L"spawnui02_hotkey", 0, ini) != 0;
    kja_su02_allies::enabled = spawnui02 && spawnui02_teams;
    spawnui02_key = unsigned(GetPrivateProfileIntW(L"kja", L"spawnui02_open_vk", VK_F7, ini));
    log("SPAWNUI02 config v001 enabled=%d scope=%d direct=%d drag=%d skin=%d ai=%d teams=%d hotkey=%d open_vk=%u rollback=spawnui02_0",
        int(spawnui02), int(spawnui02_scope), int(spawnui02_direct), int(spawnui02_drag), int(spawnui02_skin),
        int(spawnui02_ai), int(spawnui02_teams), int(spawnui02_hotkey), spawnui02_key);
}
std::string spawnui02_reason(const SpawnuiRow& r) {
    if (spawnui_available(r)) return {};
    if (!kja_spawnall::enabled) return "Catalog disabled: spawnall01=0";
    if (testmap01_row(r.meta->utc) && console02_spawn_module != "kja_foundry") return "Foundry only";
    if (r.runtime < 0) return "Catalog row absent from registered build";
    if (r.campaign) {
        if (*r.campaign->hold) return r.campaign->hold;
        if (console02_spawn_module.empty()) return "Load an area to spawn";

        return "Exact UTC or dependency unavailable: " + std::string(r.campaign->source);
    }
    if (!spawnui02_scope && console02_spawn_module != "plcaa" && console02_spawn_module != "kja_foundry")
        return "Arena-only scope selected: spawnui02_scope=0";
    if (console02_spawn_module.empty()) return "Load an area to spawn";
    return "UTC missing from native resource registration: " + std::string(r.meta->utc);
}
bool spawnui02_search(const kja_spawnui::Meta& m, const std::string& q) {
    const auto* i = spawnui02_info(m.utc);
    return kja_devcon::lower(std::string(m.name) + " " + m.resref + " " + m.utc + " " + m.model + " " +
                             (i ? i->group : "") + " " + (i ? i->origins : ""))
               .find(q) != std::string::npos;
}
void spawnui02_refilter() {
    spawnui_last_filter = "\1";
    spawnui_filter();
}
void spawnui02_apply_filters() {
    const char* categories[] = {
        "All", "Mercenaries and NPCs", "Droids", "Beasts", "Sith", "Mandalorians", "Bosses", "Favorites", "Recent"};
    spawnui02_table_rows[0] = spawnui02_table_rows[1] = spawnui02_table_rows[2] = 0;
    spawnui_filtered.erase(
        std::remove_if(spawnui_filtered.begin(), spawnui_filtered.end(),
                       [&](int n) {
                           const auto& r = spawnui_rows[size_t(n)];
                           auto info = spawnui02_info(r.meta->utc);
                           const bool reviewed = r.campaign && !strncmp(r.meta->utc, "k1s_", 4);
                           if (r.meta->level < spawnui02_minlevel ||
                               (!reviewed && !testmap01_row(r.meta->utc) && !spawnui_available(r)))
                               return true;
                           {
                               const unsigned table = spawnui02_table(r);
                               ++spawnui02_table_rows[0];
                               if (table & 1) ++spawnui02_table_rows[1];
                               if (table & 2) ++spawnui02_table_rows[2];
                               if (spawnui02_campaign != SpawnCampaign::all &&
                                   !(static_cast<unsigned>(spawnui02_campaign) & table))
                                   return true;
                           }
                           if (spawnui02_category >= 1 && spawnui02_category <= 6) {
                               const auto* group = r.campaign ? r.campaign->group : info ? info->group : nullptr;
                               return !group || strcmp(group, categories[spawnui02_category]);
                           }
                           const auto& list = spawnui02_category == 7 ? spawnui02_favorites : spawnui02_recent;
                           return spawnui02_category >= 7 &&
                                  std::find(list.begin(), list.end(), r.meta->utc) == list.end();
                       }),
        spawnui_filtered.end());
    if (spawnui02_order)
        std::stable_sort(spawnui_filtered.begin(), spawnui_filtered.end(), [](int a, int b) {
            return spawnui_rows[size_t(a)].meta->level < spawnui_rows[size_t(b)].meta->level;
        });
    if (!console02_filter.empty() && !spawnui02_order) {
        const auto query = kja_devcon::lower(console02_filter);
        std::stable_partition(spawnui_filtered.begin(), spawnui_filtered.end(), [&](int n) {
            const auto& r = spawnui_rows[size_t(n)];
            if (!strcmp(r.meta->utc, "tm01_hk50") &&
                (query == "hk" || query == "hk50" || query == "hk 50" || query == "hk-50"))
                return true;
            return r.campaign && spawnui_campaign_match(query, kja_devcon::lower(r.meta->name));
        });
    }
    if (!spawnui02_order && console02_filter.empty() && spawnui02_campaign == SpawnCampaign::k1) {
        const auto bendak = std::find_if(spawnui_filtered.begin(), spawnui_filtered.end(), [](int n) {
            const auto& r = spawnui_rows[size_t(n)];
            return !strcmp(r.meta->utc, "br02_bendak") && spawnui_available(r);
        });
        if (bendak != spawnui_filtered.end()) std::rotate(spawnui_filtered.begin(), bendak, bendak + 1);
    }
}
const Testmap01Spawn* spawnui02_testmap01_selected() {
    if (spawnui_filtered.empty()) return nullptr;
    const auto selected = std::clamp(spawnui_selected, 0, int(spawnui_filtered.size()) - 1);
    return testmap01_row(spawnui_rows[size_t(spawnui_filtered[size_t(selected)])].meta->utc);
}
void spawnui02_submit(bool vicinity) {
    // A catalog action requires a layout drawn for the current tab and filter.
    if (console02_hits.empty()) {
        console02_notice = "Wait for the spawn menu to draw";
        return;
    }
    spawnui_filter();
    if (spawnui_filtered.empty()) return;
    spawnui_selected = std::clamp(spawnui_selected, 0, int(spawnui_filtered.size()) - 1);
    const auto& r = spawnui_rows[size_t(spawnui_filtered[size_t(spawnui_selected)])];
    auto why = spawnui02_reason(r);
    if (!why.empty()) {
        console02_notice = why;
        return;
    }
    if (!spawnui02_direct) {
        spawnui_arm_selected();
        return;
    }
    const int remaining = std::min(
        spawnui02_left, r.meta && console02_spawn_rows[size_t(spawnui_runtime_row(r))].big ? spawnui02_large_left : 7);
    if (remaining <= 0) {
        console02_notice = "Spawns left: 0; " + spawnui02_capacity;
        return;
    }
    const auto* preset = testmap01_row(r.meta->utc);
    if (preset && remaining < preset->count) {
        console02_notice = "Not enough slots for the full Foundry group";
        return;
    }
    int quantity = 1;
    if (preset)
        quantity = preset->count;
    else {
        kja_devcon::integer(spawnui02_quantity, 1, 7, quantity);
        quantity = std::clamp(quantity, 1, remaining);
        spawnui02_quantity = std::to_string(quantity);
    }
    console02_spawn_count = quantity;
    if (devcon_queue.size() >= 8) {
        console02_notice = "Command queue full; no spawn requested";
        return;
    }
    console02_queue("su02spawn " + std::string(r.meta->utc) + " " + std::to_string(quantity) +
                    (vicinity ? " vicinity " : " crosshair ") + (spawnui02_player ? "player" : "enemy") + " " +
                    std::to_string(InterlockedCompareExchange(&spawnui02_epoch, 0, 0)));
    console02_notice = "Spawn request queued; native readback will confirm creation";
}
void spawnui02_scroll_drag(float y) {
    const float travel = spawnui02_track.h - spawnui02_thumb.h;
    const float a =
        travel > 0 ? (spawnui02_track.y + spawnui02_track.h - spawnui02_thumb.h - (y - spawnui02_drag_offset)) / travel
                   : 0;
    console02_scroll = std::clamp(
        int(std::lround(std::clamp(a, 0.f, 1.f) * std::max(0, int(spawnui_filtered.size()) - spawnui_page_rows))), 0,
        std::max(0, int(spawnui_filtered.size()) - spawnui_page_rows));
}
bool spawnui02_message(UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_KILLFOCUS || m == WM_CAPTURECHANGED) {
        spawnui02_dragging = false;
        spawnui02_quantity_focus = false;
        return false;
    }
    if (m == WM_MOUSEMOVE || m == WM_LBUTTONDOWN || m == WM_LBUTTONUP || m == WM_RBUTTONDOWN) {
        auto win = static_cast<HWND>(InterlockedCompareExchangePointer(&game_window, nullptr, nullptr));
        RECT r{};
        if (win && GetClientRect(win, &r) && r.right > 0 && r.bottom > 0) {
            console02_mouse_x = float(short(LOWORD(lp))) * console02_width / r.right;
            console02_mouse_y = console02_height - float(short(HIWORD(lp))) * console02_height / r.bottom;
        }
        if (m == WM_RBUTTONDOWN) {
            for (const auto& hit : console02_hits) {
                if (hit.action != 80 || !hit.rect.hit(console02_mouse_x, console02_mouse_y)) continue;
                spawnui_selected = hit.index;
                if (spawnui02_quantity_focus && spawnui02_quantity.empty()) spawnui02_quantity = "1";
                spawnui02_quantity_focus = false;
                break;
            }
            return true;
        }
        if (m == WM_LBUTTONUP) {
            if (spawnui02_dragging)
                log("SPAWNUI02 scrollbar drag_end row=%d total=%u", console02_scroll,
                    unsigned(spawnui_filtered.size()));
            spawnui02_dragging = false;
            return true;
        }
        if (spawnui02_dragging && m == WM_MOUSEMOVE) {
            if (!(wp & MK_LBUTTON)) {
                spawnui02_dragging = false;
                return true;
            }
            spawnui02_scroll_drag(console02_mouse_y);
            return true;
        }
        if (m == WM_LBUTTONDOWN) {
            if (spawnui02_drag && spawnui02_track.hit(console02_mouse_x, console02_mouse_y)) {
                if (spawnui02_thumb.hit(console02_mouse_x, console02_mouse_y)) {
                    spawnui02_dragging = true;
                    spawnui02_drag_offset = console02_mouse_y - spawnui02_thumb.y;
                    log("SPAWNUI02 scrollbar drag_start row=%d", console02_scroll);
                } else
                    console02_scroll = std::clamp(console02_scroll + (console02_mouse_y > spawnui02_thumb.y ? -1 : 1) *
                                                                         spawnui_page_rows,
                                                  0, std::max(0, int(spawnui_filtered.size()) - spawnui_page_rows));
                return true;
            }
            spawnui02_quantity_focus = false;
            const auto hits = console02_hits;
            for (const auto& h : hits)
                if (h.rect.hit(console02_mouse_x, console02_mouse_y)) {
                    if (h.action == 80) {
                        spawnui_selected = h.index;
                        spawnui02_submit(true);
                    } else if (h.action == 81) {
                        int n = 1;
                        kja_devcon::integer(spawnui02_quantity, 1, 7, n);
                        spawnui02_quantity = std::to_string(std::clamp(n + h.index, 1, std::max(1, spawnui02_left)));
                    } else if (h.action == 82)
                        devcon_toggle(false);
                    else if (h.action == 183)
                        spawnui02_submit(h.index != 0);
                    else if (h.action == 184) {
                        spawnui02_quantity_focus = true;
                        spawnui02_quantity.clear();
                    } else if (h.action == 185) {
                        if (spawnui02_teams)
                            spawnui02_player = !spawnui02_player;
                        else
                            console02_notice = "Player team disabled: spawnui02_teams=0";
                    } else if (h.action == 186) {
                        spawnui02_category = h.index;
                        spawnui02_refilter();
                    } else if (h.action == 187) {
                        spawnui02_order = !spawnui02_order;
                        spawnui02_refilter();
                    } else if (h.action == 188) {
                        if (!spawnui_filtered.empty()) {
                            const auto* utc =
                                spawnui_rows[size_t(spawnui_filtered[size_t(
                                                 std::clamp(spawnui_selected, 0, int(spawnui_filtered.size()) - 1))])]
                                    .meta->utc;
                            auto i = std::find(spawnui02_favorites.begin(), spawnui02_favorites.end(), utc);
                            if (i == spawnui02_favorites.end())
                                spawnui02_favorites.push_back(utc);
                            else
                                spawnui02_favorites.erase(i);
                            if (spawnui02_category == 7) spawnui02_refilter();
                        }
                    } else if (h.action == 189)
                        console02_queue(h.index ? "spawn remove" : "spawn undo");
                    else if (h.action == 190) {
                        spawnui02_minlevel = (spawnui02_minlevel + 5) % 35;
                        spawnui02_refilter();
                    } else if (h.action == 192 && h.index >= 0 && h.index <= 2) {
                        spawnui02_campaign = static_cast<SpawnCampaign>(h.index);
                        spawnui02_refilter();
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
            spawnui02_dragging = false;
            devcon_toggle(false);
        } else if (wp == VK_RETURN) {
            if (!(lp & (1L << 30))) {
                if (spawnui02_quantity_focus) {
                    spawnui02_quantity_focus = false;
                    if (spawnui02_quantity.empty()) spawnui02_quantity = "1";
                } else
                    spawnui02_submit(true);
            }
        } else if (wp == VK_BACK) {
            if (spawnui02_quantity_focus) {
                if (!spawnui02_quantity.empty()) spawnui02_quantity.pop_back();
            } else if (!console02_filter.empty()) {
                console02_filter.pop_back();
                spawnui02_refilter();
            }
        } else if (wp == VK_UP)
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
        return true;
    }
    if (m == WM_CHAR || m == WM_SYSCHAR) {
        if (spawnui02_quantity_focus) {
            if (wp >= '0' && wp <= '9' && spawnui02_quantity.size() < 2) {
                spawnui02_quantity += char(wp);
                int n = 0;
                try {
                    n = std::stoi(spawnui02_quantity);
                } catch (...) {
                    n = 1;
                }
                spawnui02_quantity = std::to_string(std::clamp(n, 1, std::max(1, spawnui02_left)));
            }
        } else if (wp >= 32 && wp < 127 && console02_filter.size() < 80) {
            console02_filter += char(wp);
            spawnui02_refilter();
        }
        return true;
    }
    return (m >= WM_KEYFIRST && m <= WM_KEYLAST) || (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || m == WM_INPUT;
}
