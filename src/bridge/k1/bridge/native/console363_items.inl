namespace item363 {
namespace catalog = console363_items;
using catalog::Item;
struct CatalogJob {
    catalog::fs::path game, data;
    std::string module;
    bool refresh = false;
    std::shared_ptr<catalog::Index> result;
};
struct CatalogWorker {
    HANDLE thread = nullptr;
    std::unique_ptr<CatalogJob> job;
    ULONGLONG retry_at = 0;
    bool valid() const { return thread != nullptr; }
} worker;
DWORD WINAPI index_thread(void* argument) {
    auto& job = *static_cast<CatalogJob*>(argument);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_IDLE);
    try {
        job.result = catalog::build(job.game, job.data, job.module, job.refresh);
        for (const auto& msg : job.result->hidden) log("CONSOLE363 hidden item %s", msg.c_str());
        log("CONSOLE363 item index module=%s count=%u hidden=%u cache=%d error=%s", job.module.c_str(),
            unsigned(job.result->rows.size()), unsigned(job.result->hidden.size()), int(job.result->cached),
            job.result->error.c_str());
    } catch (...) {
        job.result.reset();
    }
    return 0;
}
std::shared_ptr<catalog::Index> index;
std::string wanted, selected, quantity = "1", category = "All", last_query;
std::vector<int> matches;
std::set<std::string> favourites;
std::vector<std::string> recent;
bool dirty = true, descending = false, quantity_focus = false;
bool refresh_requested = false;
int page_rows = 8;
const char* const categories[] = {"All",           "Recent", "Favourites",      "Swords",   "Blades",
                                  "Staves",        "Melee",  "Lightsabers",     "Blasters", "Grenades",
                                  "Mines",         "Armour", "Robes",           "Implants", "Belts",
                                  "Gloves",        "Masks",  "Medical / stims", "Upgrades", "Crystals",
                                  "Bounty hunter", "Quest",  "Datapads",        "Credits",  "Gear"};
size_t category_index = 0;
struct Equipped {
    uint32_t item = 0;
    uintptr_t identity = 0, actor = 0;
    int slot = 0;
    devcon_native::Position scope{};
    uint64_t deadline = 0;
};
Equipped pending;
struct Confirm {
    std::string key;
    uintptr_t actor = 0;
    uint64_t epoch = 0, until = 0;
    LONG serial = 0;
};
Confirm confirmation;
inline void answer(const std::string& s) {
    console02_notice = s;
    console02_result(s);
}
inline const Item* find(const std::string& ref) {
    if (index && index->module == wanted)
        for (const auto& item : index->rows)
            if (item.ref == ref) return &item;
    return nullptr;
}
inline void filter() {
    if (!dirty && last_query == console02_filter) return;
    dirty = false;
    last_query = console02_filter;
    matches.clear();
    if (!index || index->module != wanted) return;
    const auto query = catalog::lower(last_query);
    for (size_t n = 0; n < index->rows.size(); ++n) {
        const auto& r = index->rows[n];
        if (category == "Recent" && std::find(recent.begin(), recent.end(), r.ref) == recent.end()) continue;
        if (category == "Favourites" && !favourites.count(r.ref)) continue;
        if (category != "All" && category != "Recent" && category != "Favourites" && category != r.group &&
            !(category == "Quest" && r.plot))
            continue;
        if (r.key.find(query) != r.key.npos) matches.push_back(int(n));
    }
    if (category == "Recent")
        std::stable_sort(matches.begin(), matches.end(), [](int a, int b) {
            return std::find(recent.begin(), recent.end(), index->rows[a].ref) <
                   std::find(recent.begin(), recent.end(), index->rows[b].ref);
        });
    if (descending) std::reverse(matches.begin(), matches.end());
    auto it = std::find_if(matches.begin(), matches.end(), [](int n) { return index->rows[n].ref == selected; });
    if (it == matches.end()) selected = matches.empty() ? "" : index->rows[matches.front()].ref;
}
inline void move(int step) {
    filter();
    auto it = std::find_if(matches.begin(), matches.end(), [](int n) { return index->rows[n].ref == selected; });
    if (it == matches.end()) return;
    int row = std::clamp(int(it - matches.begin()) + step, 0, int(matches.size()) - 1);
    selected = index->rows[matches[row]].ref;
    console02_scroll = std::clamp(console02_scroll, std::max(0, row - page_rows + 1), row);
}
inline void group(int direction) {
    category_index = (category_index + std::size(categories) + direction) % std::size(categories);
    category = categories[category_index];
    dirty = true;
    console02_scroll = 0;
}
inline void favourite() {
    if (selected.empty()) return;
    if (!favourites.erase(selected)) favourites.insert(selected);
    dirty = true;
}
inline bool effective(const Item& row) {
    namespace res = spawn_campaign_native;
    if (!row.bytes || row.bytes > 1024 * 1024 || res::faulted || !devcon_native::resource(row.ref.c_str(), 2025))
        return false;
    for (const auto& pin : kja_sbr2_resources::pins)
        if (memcmp(reinterpret_cast<const void*>(pin.address), pin.bytes, pin.size)) return false;
    std::string content(row.bytes, '\0');
    res::Lease lease;
    const bool ok = res::acquire(lease, res::Resource{row.ref.c_str(), 2025, row.bytes}) &&
                    res::read(lease, content.data(), row.bytes);
    const bool closed = res::close(lease);
    uint64_t hash = 14695981039346656037ull;
    catalog::mix(hash, content);
    if (!ok || !closed || hash != row.digest) return false;
    try {
        auto fields = catalog::root_fields(content);
        auto base = fields.find("BaseItem"), plot = fields.find("Plot");
        return base != fields.end() && int(base->second.second) == row.base &&
               (plot != fields.end() && plot->second.second != 0) == row.plot;
    } catch (const std::exception&) {
        return false;
    }
}
// The exact stock giveitem handler calls this zero-argument cheat gate and branches on EAX before allocating the item.
// Preserve its native save taint.
inline bool stock_cheat_gate() {
    __try {
        return console05_native::same(0x7ab0d0,
                                      reinterpret_cast<const unsigned char*>("\x55\x8b\xec\x6a\xff\x68\xd8\x82"), 8) &&
               reinterpret_cast<int(__cdecl*)()>(0x7ab0d0)() != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void mutate(const std::string& ref, int count, bool equip, bool confirm) {
    Console04Context c{};
    std::string reason;
    if (!console04_open(c, reason, false) || !console04_developer()) {
        answer(reason.empty() ? "Developer mode is required." : reason);
        return;
    }
    const auto* row = find(ref);
    if (!row || wanted != c.p.module) {
        answer("This item is absent from the current area index.");
        return;
    }
    if (!effective(*row)) {
        answer("The loaded item differs from the index. Use item refresh.");
        return;
    }
    if (pending.item && equip) {
        answer("Waiting for the previous equip action.");
        return;
    }
    int slot = -1;
    if (equip) {
        if (count != 1) {
            answer("Set quantity to one to equip.");
            return;
        }
        for (int s = 0; s < 20; ++s)
            if (row->slots & (1 << s)) {
                uint32_t worn = 0;
                if (!c.object(155, {console04_native::i(s), console04_native::o(c.target)}, worn)) {
                    answer(console04_native::failure);
                    return;
                }
                if (worn == kja_testkit_native::invalid_object) {
                    slot = s;
                    break;
                }
            }
        if (slot < 0) {
            answer("There is no empty equipment slot for this item.");
            return;
        }
    }
    for (int id : {31, 29, 138, 339, 340})
        if (!console04_native::handler(c.vm, id)) {
            answer(console04_native::failure);
            return;
        }
    if (equip && !console04_native::handler(c.vm, 32)) {
        answer(console04_native::failure);
        return;
    }
    const std::string key = ref + " " + std::to_string(count) + (equip ? " equip" : " add");
    if (row->plot || row->group == "Quest") {
        const bool same = confirmation.key == key && confirmation.actor == c.identity &&
                          confirmation.epoch == console04_scope_epoch &&
                          confirmation.serial == consolefix4_open_serial && confirmation.until >= GetTickCount64();
        if (!confirm || !same) {
            confirmation = {key, c.identity, console04_scope_epoch, GetTickCount64() + 20000, consolefix4_open_serial};
            answer("Quest item. Click the same action again, or repeat the command with confirm.");
            return;
        }
    }
    confirmation = {};
    if (!stock_cheat_gate()) {
        answer("The game's cheat gate refused this inventory change.");
        return;
    }
    uint32_t created = 0;
    unsigned added = 0;
    while (added < unsigned(count)) {
        int chunk = std::min(count - int(added), row->stack);
        std::map<uint32_t, int> before;
        if (!ksecon02::inventory_snapshot(c, before)) {
            answer("Inventory read failed after " + std::to_string(added) + " verified items.");
            return;
        }
        if (!c.object(31,
                      {console04_native::s(ref.c_str()), console04_native::o(c.target), console04_native::i(chunk),
                       console04_native::i(1)},
                      created) ||
            !console04_item_owned(c, created)) {
            answer("Creation or possession could not be verified. Inspect inventory before repeating.");
            return;
        }
        int retained = 0;
        if (!c.read(138, {console04_native::o(created)}, retained) || retained - before[created] != chunk) {
            answer("The game merged or capped this stack. Inspect inventory before repeating.");
            return;
        }
        added += chunk;
    }
    recent.erase(std::remove(recent.begin(), recent.end(), ref), recent.end());
    recent.insert(recent.begin(), ref);
    if (recent.size() > 32) recent.pop_back();
    dirty = true;
    if (!equip) {
        answer("Added " + std::to_string(added) + " x " + row->name + ".");
        return;
    }
    if (!c.write(32, {console04_native::o(created), console04_native::i(slot), console04_native::i(1)})) {
        answer("Added to inventory. Equip request failed.");
        return;
    }
    pending = {created, console04_native::item_identity(created), c.identity, slot, c.p, GetTickCount64() + 10000};
    answer("Added to inventory. Equip queued for simulation to resume.");
}
inline void tick() {
    devcon_native::Position p{};
    const auto state = kja_script::read();
    const bool world = devcon_native::position(p) && !state.loading && !state.no_world && !state.fault;
    wanted = world ? p.module : "";
    if (index && index->module != wanted) {
        index.reset();
        selected.clear();
        matches.clear();
        dirty = true;
        confirmation = {};
    }
    if (worker.valid() && WaitForSingleObject(worker.thread, 0) == WAIT_OBJECT_0) {
        CloseHandle(worker.thread);
        worker.thread = nullptr;
        auto built = std::move(worker.job->result);
        worker.job.reset();
        if (built && built->module == wanted) {
            index = std::move(built);
            dirty = true;
        }
        if (!built && !index) {
            worker.retry_at = GetTickCount64() + 2000;
        }
    }
    if (!wanted.empty() && !index && !worker.valid() && !devcon_game.empty() && GetTickCount64() >= worker.retry_at) {
        static HMODULE lifetime = nullptr;
        if (!lifetime && !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                             reinterpret_cast<LPCWSTR>(&tick), &lifetime))
            return;
        worker.job = std::make_unique<CatalogJob>();
        worker.job->game = devcon_game;
        worker.job->data = console02_data_path(L"data");
        worker.job->module = wanted;
        worker.job->refresh = refresh_requested;
        worker.thread = CreateThread(nullptr, 0, index_thread, worker.job.get(), 0, nullptr);
        if (worker.thread) {
            refresh_requested = false;
        } else {
            worker.job.reset();
            worker.retry_at = GetTickCount64() + 2000;
        }
    }
    if (!pending.item) return;
    if (!world || !console01_same(p, pending.scope) || console01_native::identity(p.actor) != pending.actor) {
        pending = {};
        return;
    }
    if (state.pause || !devcon_native::idle()) {
        pending.deadline = GetTickCount64() + 10000;
        return;
    }
    Console04Context c{};
    std::string why;
    uint32_t seen = 0;
    if (console04_open(c, why, false) &&
        c.object(155, {console04_native::i(pending.slot), console04_native::o(c.target)}, seen) &&
        seen == pending.item && console04_native::item_identity(seen) == pending.identity) {
        answer("Equipped item verified in slot " + std::to_string(pending.slot) + ".");
        pending = {};
    } else if (GetTickCount64() > pending.deadline) {
        answer("Equip was not verified. Check inventory and class requirements.");
        pending = {};
    }
}
inline void submit(bool equip) {
    if (selected.empty() || !index) return;
    int n = 0;
    if (!kja_devcon::integer(quantity, 1, 99, n)) {
        answer("Enter a quantity from 1 to 99.");
        return;
    }
    console02_queue(std::string("itemclick ") + (equip ? "equip " : "add ") + selected + " " + quantity + " " +
                    std::to_string(consolefix4_open_serial) + " " +
                    std::to_string(InterlockedCompareExchange(&spawnui02_epoch, 0, 0)));
}
inline bool command(const std::string& input) {
    auto p = kja_devcon::parse(input);
    auto& w = p.words;
    if (w.empty()) return false;
    auto cmd = catalog::lower(w[0]);
    if (cmd == "help" && w.size() == 2 && w[1] == "item") {
        answer(
            "F6 > Items. item <search> | item add <template> <1..99> [confirm] | item equip <template> 1 [confirm] | item refresh");
        return true;
    }
    if (cmd != "item" && cmd != "itemclick") return false;
    if (!p.error.empty()) {
        answer(p.error);
        return true;
    }
    if (cmd == "itemclick" && (w.size() != 6 || w[4] != std::to_string(consolefix4_open_serial) ||
                               w[5] != std::to_string(InterlockedCompareExchange(&spawnui02_epoch, 0, 0)))) {
        answer("Item selection expired. Select the item again.");
        return true;
    }
    if (w.size() > 1 && (w[1] == "add" || w[1] == "equip")) {
        int n = 0;
        if ((cmd == "item" && w.size() != 4 && !(w.size() == 5 && w[4] == "confirm")) || !kja_devcon::resref(w[2]) ||
            !kja_devcon::integer(w[3], 1, 99, n)) {
            answer("Use item add <template> <1..99> or item equip <template> 1.");
            return true;
        }
        mutate(catalog::lower(w[2]), n, w[1] == "equip", cmd == "itemclick" || w.size() == 5);
        return true;
    }
    if (cmd == "itemclick") {
        answer("Invalid item action.");
        return true;
    }
    console02_changed_tab(1);
    if (w.size() == 2 && w[1] == "refresh") {
        if (worker.valid()) {
            answer("An index build is already in progress.");
            return true;
        }
        index.reset();
        refresh_requested = true;
        dirty = true;
        answer("Refreshing the current area's item index.");
        return true;
    }
    console02_filter.clear();
    console02_scroll = 0;
    category_index = 0;
    category = categories[0];
    for (size_t i = 1; i < w.size(); ++i) {
        if (i > 1) console02_filter += ' ';
        console02_filter += w[i];
    }
    dirty = true;
    quantity_focus = false;
    return true;
}
}
namespace item363 {
void hit(int action, int arg) {
    switch (action) {
        case 3631: group(1); break;
        case 3632:
            descending = !descending;
            dirty = true;
            console02_scroll = 0;
            break;
        case 3633: favourite(); break;
        case 3634:
            if (index && arg >= 0 && size_t(arg) < index->rows.size()) {
                selected = index->rows[arg].ref;
                quantity_focus = false;
            }
            break;
        case 3635:
            quantity_focus = true;
            quantity.clear();
            break;
        case 3636: submit(false); break;
        case 3637: submit(true); break;
        case 3638: move(arg * page_rows); break;
    }
}
bool input(UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_MOUSEWHEEL) {
        move(GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -3 : 3);
        return true;
    }
    if (m == WM_CHAR || m == WM_SYSCHAR) {
        if (wp >= 32 && wp < 256) {
            if (quantity_focus) {
                if (wp >= '0' && wp <= '9' && quantity.size() < 2) quantity += char(wp);
            } else if (console02_filter.size() < 80) {
                console02_filter += char(wp);
                console02_scroll = 0;
            }
        }
        return true;
    }
    if (m != WM_KEYDOWN && m != WM_SYSKEYDOWN) return false;
    if (wp == VK_ESCAPE) {
        devcon_toggle(false);
        return true;
    }
    if (wp == VK_UP || wp == VK_DOWN || wp == VK_PRIOR || wp == VK_NEXT) {
        move(wp == VK_UP ? -1 : wp == VK_DOWN ? 1 : wp == VK_PRIOR ? -page_rows : page_rows);
        return true;
    }
    if (wp == VK_BACK) {
        auto& s = quantity_focus ? quantity : console02_filter;
        if (!s.empty()) s.pop_back();
        console02_scroll = 0;
        return true;
    }
    if (lp & (1L << 30)) return true;
    if (wp == VK_TAB) {
        quantity_focus = !quantity_focus;
        if (quantity_focus)
            quantity.clear();
        else if (quantity.empty())
            quantity = "1";
    }
    if (wp == VK_RETURN) {
        if (quantity_focus) {
            quantity_focus = false;
            if (quantity.empty()) quantity = "1";
        } else
            submit(false);
    }
    if (GetKeyState(VK_CONTROL) & 0x8000) {
        if (wp == 'E') submit(true);
        if (wp == 'F') favourite();
        if (wp == 'G') group(1);
        if (wp == 'S') {
            descending = !descending;
            dirty = true;
        }
    }
    return true;
}
}
