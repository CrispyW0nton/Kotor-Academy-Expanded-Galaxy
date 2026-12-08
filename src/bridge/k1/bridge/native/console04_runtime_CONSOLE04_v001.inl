// Included after CONSOLE03. Native calls occur only in DEVCON's existing safe-point command drain.
bool console04_active();
#include "console04_native_CONSOLE04_v001.inl"
bool console04_ready = false, console04_enabled = false, console04_handlers_reported = false;
struct Console04Selection {
    bool explicit_target = false;
    devcon_native::Position scope{};
    uint32_t id = 0;
    uintptr_t identity = 0;
};
Console04Selection console04_selection;
devcon_native::Position console04_last_scope{};
uintptr_t console04_last_identity = 0;
uint64_t console04_scope_epoch = 0;
struct Console04Undo {
    bool valid = false;
    std::string kind, key, oldtext, newtext;
    devcon_native::Position scope{};
    uint32_t target = 0, item = 0;
    uintptr_t identity = 0, item_identity = 0;
    int index = 0, type = 0, oldvalue = 0, newvalue = 0, old_aux = 0, new_aux = 0;
};
std::map<std::string, Console04Undo> console04_undo;
SRWLOCK console04_ui_lock = SRWLOCK_INIT;
std::string console04_ui_last =
    "Use who to select a live party member, then choose a feature. Native acceptance pending.";
std::string console04_ui_command = "identity";
int console04_ui_feature = 0;
bool console04_ui_search = false;
size_t console04_ui_cursor = 8;
void console04_ui_set(const std::string& command) {
    AcquireSRWLockExclusive(&console04_ui_lock);
    console04_ui_command = command;
    console04_ui_cursor = command.size();
    console04_ui_search = false;
    ReleaseSRWLockExclusive(&console04_ui_lock);
}
void console04_ui_click(int action, int index) {
    if (action == 7 && index >= 0 && index < 16) {
        console04_ui_feature = index;
        console02_scroll = 0;
        console02_filter.clear();
        console04_ui_set(kja_console04::initial[index]);
        console02_queue(kja_console04::initial[index]);
    } else if (action == 9) {
        AcquireSRWLockExclusive(&console04_ui_lock);
        console04_ui_search = index != 0;
        ReleaseSRWLockExclusive(&console04_ui_lock);
    } else if (action == 10 && index >= 0 && size_t(index) < std::size(kja_console04::controls)) {
        const auto* command = kja_console04::controls[index].command;
        if (!strcmp(command, "feats pick") || !strcmp(command, "powers pick"))
            console02_queue(command);
        else
            console04_ui_set(command);
    } else if (action == 12 && index >= 0 && size_t(index) < std::size(kja_console04::appearances))
        console04_ui_set("appearance " + std::to_string(index));
    else if (action == 8) {
        if (index == 0) {
            AcquireSRWLockShared(&console04_ui_lock);
            const auto cmd = console04_ui_command;
            ReleaseSRWLockShared(&console04_ui_lock);
            console02_queue(cmd);
        } else if (index == 1)
            console02_queue("help " + std::string(kja_console04::features[console04_ui_feature].command));
        else if (index == 2)
            console02_queue("undo " + std::string(kja_console04::undo_kinds[console04_ui_feature]));
        else if (index == 3)
            console02_queue("who controlled");
        else if (index == 4)
            console02_queue("who pc");
        else if (index == 5)
            console02_queue("who");
    }
}
bool console04_message(UINT m, WPARAM wp, LPARAM) {
    if (console02_tab != 4) return false;
    if (m == WM_CHAR || m == WM_SYSCHAR) {
        AcquireSRWLockExclusive(&console04_ui_lock);
        if (wp >= 32 && wp < 127) {
            if (console04_ui_search) {
                if (console02_filter.size() < 80) {
                    console02_filter += char(wp);
                    console02_scroll = 0;
                }
            } else if (console04_ui_command.size() < kja_devcon::max_line) {
                console04_ui_command.insert(console04_ui_cursor, 1, char(wp));
                ++console04_ui_cursor;
            }
        }
        ReleaseSRWLockExclusive(&console04_ui_lock);
        return true;
    }
    if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) {
        if (wp == VK_RETURN) {
            console04_ui_click(8, 0);
            return true;
        }
        if (wp == VK_ESCAPE) {
            console02_changed_tab(0);
            return true;
        }
        if (wp == VK_PRIOR || wp == VK_NEXT) {
            console02_scroll = std::max(0, console02_scroll + (wp == VK_PRIOR ? -4 : 4));
            return true;
        }
        AcquireSRWLockExclusive(&console04_ui_lock);
        if (console04_ui_search) {
            if (wp == VK_BACK && !console02_filter.empty()) console02_filter.pop_back();
            console02_scroll = 0;
        } else {
            auto& line = console04_ui_command;
            auto& cursor = console04_ui_cursor;
            if (wp == VK_BACK && cursor) {
                line.erase(cursor - 1, 1);
                --cursor;
            } else if (wp == VK_DELETE && cursor < line.size())
                line.erase(cursor, 1);
            else if (wp == VK_LEFT && cursor)
                --cursor;
            else if (wp == VK_RIGHT && cursor < line.size())
                ++cursor;
            else if (wp == VK_HOME)
                cursor = 0;
            else if (wp == VK_END)
                cursor = line.size();
            else if (wp == VK_TAB) {
                kja_devcon::Editor edit;
                edit.line = line;
                edit.cursor = cursor;
                edit.complete(kja_console04::complete(line, cursor));
                line = edit.line;
                cursor = edit.cursor;
            }
        }
        ReleaseSRWLockExclusive(&console04_ui_lock);
        return true;
    }
    return false;
}
bool console04_active() {
    return console04_enabled && devcon_cfg.enabled && console02_active() && !console04_native::faulted &&
           !console03_native::faulted && !consolefix2_native::faulted;
}
void console04_emit(const std::string& command, const std::string& oldvalue, const std::string& requested,
                    const std::string& readback, const std::string& detail) {
    std::string line =
        "CONSOLE04 " + command + " old=" + oldvalue + " new=" + requested + " readback=" + readback + " " + detail;
    for (char& c : line)
        if (static_cast<unsigned char>(c) < 32) c = ' ';
    AcquireSRWLockExclusive(&console04_ui_lock);
    console04_ui_last = line;
    ReleaseSRWLockExclusive(&console04_ui_lock);
    devcon_print(line);
}
void console04_configure() {
    if (console04_ready) return;
    console04_ready = true;
    wchar_t ini[MAX_PATH]{};
    path(ini, L"kja_bridge.ini");
    console04_enabled = GetPrivateProfileIntW(L"kja", L"console04", 1, ini) != 0 && console02_active() &&
                        !strcmp(measured_exe_sha, EXPECTED_SHA) && console04_native::code();
    kja_testkit_native::Vm vm{};
    unsigned count = 0;
    std::string refused;
    if (kja_testkit_native::open_context(vm) == kja_testkit_native::Open::ok) {
        for (const auto& pin : kja_console04::pins)
            if (console04_native::handler(vm, pin.slot))
                ++count;
            else {
                if (!refused.empty()) refused += ',';
                refused += std::to_string(pin.slot);
            }
    } else
        refused = "VM_not_ready";
    if (!console04_native::code()) {
        if (!refused.empty()) refused += ',';
        refused += "wrapper_or_owner_preimage_mismatch";
    }
    // Configuration is the one required non-command startup record.
    devcon_print("CONSOLE04 config v001 enabled=" + std::to_string(console04_enabled) +
                 " handlers=" + std::to_string(count) + "/" + std::to_string(std::size(kja_console04::pins)) +
                 (refused == "VM_not_ready" ? " deferred=" : " refused=") + (refused.empty() ? "none" : refused));
}
bool console04_developer() {
    wchar_t ini[MAX_PATH]{};
    path(ini, L"kja_bridge.ini");
    return GetPrivateProfileIntW(L"devcon", L"developer", 1, ini) == 1;
} // Built-in default ON (was 0)
void console04_report_handlers() {
    if (console04_handlers_reported || !console04_enabled || !devcon_native::idle() ||
        GetCurrentThreadId() != game_thread)
        return;
    kja_testkit_native::Vm vm{};
    if (kja_testkit_native::open_context(vm) != kja_testkit_native::Open::ok) return;
    unsigned count = 0;
    for (const auto& p : kja_console04::pins) {
        const bool available = console04_native::handler(vm, p.slot);
        count += available;
        log("CONSOLE363 handler slot=%d name=%s state=%s commands=%s detail=%s", p.slot, p.name,
            available ? "ready" : "refused", console04_native::commands(p.slot),
            available ? "table and eight bytes match" : console04_native::failure);
        if (!available) devcon_print(std::string("CONSOLE04 ") + console04_native::failure);
    }
    console04_handlers_reported = true;
    devcon_print("CONSOLE04 handlers ready " + std::to_string(count) + "/" +
                 std::to_string(std::size(kja_console04::pins)));
}
void console04_tick() {
    console04_report_handlers();
    console04_configure();
    devcon_native::Position p{};
    const auto script = kja_script::read();
    const bool world = devcon_native::position(p);
    const bool changed =
        world && console04_last_scope.valid &&
        (!console01_same(p, console04_last_scope) || console01_native::identity(p.actor) != console04_last_identity);
    if (!console04_active() || script.loading || script.no_world || changed) {
        console04_selection = {};
        console04_undo.clear();
        ++console04_scope_epoch; // invalidate pending repeats with the selection and undo
    }
    if (world && !script.loading && !script.no_world) {
        console04_last_scope = p;
        console04_last_identity = console01_native::identity(p.actor);
    } else if (script.loading || script.no_world) {
        console04_last_scope = {};
        console04_last_identity = 0;
    }
}
struct Console04Context {
    devcon_native::Position p{};
    kja_testkit_native::Vm vm{};
    uint32_t target = 0;
    uintptr_t identity = 0;
    bool call(int slot, std::initializer_list<console04_native::Arg> args, console04_native::Return type,
              console04_native::Value& value) {
        return console04_native::invoke(vm, p, target, identity, slot, args.begin(), int(args.size()), type, value);
    }
    bool read(int slot, std::initializer_list<console04_native::Arg> args, int& value) {
        console04_native::Value out{};
        if (!call(slot, args, console04_native::Return::integer, out)) return false;
        value = out.integer;
        return true;
    }
    bool object(int slot, std::initializer_list<console04_native::Arg> args, uint32_t& value) {
        console04_native::Value out{};
        if (!call(slot, args, console04_native::Return::object, out)) return false;
        value = out.object;
        return true;
    }
    bool text(int slot, std::initializer_list<console04_native::Arg> args, std::string& value) {
        console04_native::Value out{};
        if (!call(slot, args, console04_native::Return::string, out)) return false;
        value = out.text;
        return true;
    }
    bool write(int slot, std::initializer_list<console04_native::Arg> args) {
        console04_native::Value out{};
        return call(slot, args, console04_native::Return::none, out);
    }
};
bool console04_open(Console04Context& c, std::string& reason, bool selected = true) {
    if (!console04_active()) {
        reason = console04_native::faulted || console03_native::faulted || consolefix2_native::faulted
                     ? "native fault quarantined this session"
                     : "CONSOLE04 disabled, exact-image/wrapper mismatch, or CONSOLE01/02 flag unavailable";
        return false;
    }
    if (GetCurrentThreadId() != game_thread || !devcon_native::idle() || !devcon_native::position(c.p)) {
        reason =
            "game-thread safe point and idle native gameplay required; loading/dialogue/scripted scenes/level-up GUI refuse";
        return false;
    }
    if (kja_testkit_native::open_context(c.vm) != kja_testkit_native::Open::ok) {
        reason = "qualified idle TESTKIT VM unavailable";
        return false;
    }
    c.target = c.p.actor;
    c.identity = console01_native::identity(c.target);
    uint32_t levelling = 0;
    if (!c.identity || !c.object(542, {}, levelling)) {
        reason = console04_native::failure;
        return false;
    }
    if (levelling != kja_testkit_native::invalid_object && levelling != 0) {
        reason = "native level-up screen owns a PC; editor refused";
        return false;
    }
    if (selected && console04_selection.explicit_target) {
        if (!console01_same(c.p, console04_selection.scope) ||
            console01_native::identity(console04_selection.id) != console04_selection.identity) {
            reason = "selected actor incarnation/scope is stale; use who again";
            return false;
        }
        c.target = console04_selection.id;
        c.identity = console04_selection.identity;
    }
    kja_enemy_native::Facts facts{};
    if (!kja_enemy_native::facts(c.target, facts, false) || !facts.valid || facts.area != c.p.area ||
        (c.target != c.p.actor && !kja_companion_native::member(c.target))) {
        reason =
            "selected object is not a live current-area controlled character or party member; inactive/save-only NPCs are NOT DONE";
        return false;
    }
    return true;
}
bool console04_party_objects(Console04Context& c, std::vector<uint32_t>& ids) {
    using namespace console04_native;
    int count = 0;
    if (!c.read(126, {}, count)) return false;
    if (count < 0 || count > 12) {
        fail("active party count outside qualified 0..12");
        return false;
    }
    ids = {c.p.actor};
    for (int n = 0; n < count; ++n) {
        uint32_t id = 0;
        if (!c.object(577, {i(n)}, id)) return false;
        if (!id || id == kja_testkit_native::invalid_object) {
            fail("active party enumeration returned no live creature");
            return false;
        }
        if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
    }
    return true;
}
std::string console04_derived(Console04Context& c, bool& ok) {
    using namespace console04_native;
    int hp = 0, mhp = 0, fp = 0, mfp = 0, fort = 0, reflex = 0, will = 0, ac = 0;
    ok = c.read(49, {o(c.target)}, hp) && c.read(50, {o(c.target)}, mhp) && c.read(55, {o(c.target)}, fp) &&
         c.read(56, {o(c.target)}, mfp) && c.read(491, {o(c.target)}, fort) && c.read(493, {o(c.target)}, reflex) &&
         c.read(492, {o(c.target)}, will) && c.read(116, {o(c.target), i(0)}, ac);
    return ok ? "hp=" + std::to_string(hp) + "/" + std::to_string(mhp) + " fp=" + std::to_string(fp) + "/" +
                    std::to_string(mfp) + " fort=" + std::to_string(fort) + " reflex=" + std::to_string(reflex) +
                    " will=" + std::to_string(will) + " defence=" + std::to_string(ac)
              : "derived unavailable: " + std::string(failure);
}
Console04Undo console04_record(Console04Context& c, const std::string& kind, int index, int before, int after) {
    Console04Undo u{};
    u.valid = true;
    u.kind = kind;
    u.scope = c.p;
    u.target = c.target;
    u.identity = c.identity;
    u.index = index;
    u.oldvalue = before;
    u.newvalue = after;
    return u;
}
#include "console04_runtime_KSECON01_v001.inl"
bool console04_item_owned(Console04Context& c, uint32_t item, uintptr_t expected = 0);
#include "console04_runtime_KSECON02_v001.inl"
bool console04_global_name(const std::string& query, console04_native::GlobalName& found,
                           std::vector<console04_native::GlobalName>* list = nullptr) {
    std::array<console04_native::GlobalName, 0x93d> names{};
    int count = 0;
    if (!console04_native::globals(names.data(), int(names.size()), count)) {
        console04_native::fail("live global-name table unavailable or malformed; no offline names substituted");
        return false;
    }
    bool got = false;
    for (int n = 0; n < count; ++n) {
        if (list) list->push_back(names[n]);
        if (!_stricmp(names[n].name, query.c_str())) {
            found = names[n];
            got = true;
        }
    }
    if (list) return true;
    if (!got) console04_native::fail("global name is absent from live table; unknown globals are never created");
    return got;
}
bool console04_get_global(Console04Context& c, const console04_native::GlobalName& name, std::string& text,
                          int& value) {
    using namespace console04_native;
    if (name.type == 0 || name.type == 1) {
        if (!c.read(name.type == 0 ? 578 : 580, {s(name.name)}, value)) return false;
        text = std::to_string(value);
        return true;
    }
    if (name.type == 3) return c.text(194, {s(name.name)}, text);
    fail("location globals are read-only and have no editor value serializer");
    return false;
}
bool console04_reserved_global(const char* name) {
    const auto key = kja_console04::token(name);
    return key == "cheatused" || key == "cheat_used" || key == "pt_cheat_used";
}
bool console04_put_global(Console04Context& c, const console04_native::GlobalName& name, int value,
                          const std::string& text) {
    using namespace console04_native;
    if (console04_reserved_global(name.name)) {
        fail("cheat-used flag aliases are read-only; never changed or cleared");
        return false;
    }
    if (!console04_developer()) {
        fail("[devcon] developer=1 required for global writes and undo");
        return false;
    }
    if (name.type == 0 || name.type == 1) return c.write(name.type == 0 ? 579 : 581, {s(name.name), i(value)});
    if (name.type == 3) return c.write(160, {s(name.name), s(text.c_str())});
    fail("location globals are read-only");
    return false;
}
bool console04_item_owned(Console04Context& c, uint32_t item, uintptr_t expected) {
    using namespace console04_native;
    uint32_t owner = 0;
    const auto identity = console04_native::item_identity(item);
    if (!identity || (expected && expected != identity)) {
        fail("inventory item incarnation is stale");
        return false;
    }
    if (!c.object(29, {o(item)}, owner) || owner != c.target) {
        fail("item is not possessed by the selected character");
        return false;
    }
    return true;
}
bool console04_undo_change(Console04Context& c, Console04Undo& u, std::string& reason) {
    using namespace console04_native;
    if (!u.valid || !console01_same(c.p, u.scope) || console01_native::identity(u.target) != u.identity) {
        reason = "undo target/area/incarnation is stale";
        return false;
    }
    kja_enemy_native::Facts facts{};
    if (!kja_enemy_native::facts(u.target, facts, false) || !facts.valid || facts.area != c.p.area ||
        (u.target != c.p.actor && !kja_companion_native::member(u.target))) {
        reason = "original undo target is no longer a live current-area party member";
        return false;
    }
    c.target = u.target;
    c.identity = u.identity;
    if (ksecon02::owns_undo(u.kind)) return ksecon02::undo(c, u, reason);
    if (!console04_developer()) {
        reason = "[devcon] developer=1 required";
        return false;
    }
    if (u.kind == "vitals" && ksecon02::fp_lease()) {
        reason = "release CONSOLE03 refill/bonus leases first";
        return false;
    }
    if (u.kind == "forms" || u.kind == "vitals" || u.kind == "materials") return ksecon01::undo(c, u, reason);
    int current = 0, after = 0;
    bool ok = false;
    if (u.kind == "attributes") {
        if (!base_attribute(c.target, u.index, current)) {
            reason = "base attribute read unavailable";
            return false;
        }
        if (current != u.newvalue) {
            reason = "base attribute changed since edit; undo refused";
            return false;
        }
        ok = c.write(833, {o(c.target), i(u.index), i(u.oldvalue - current)}) &&
             base_attribute(c.target, u.index, after) && after == u.oldvalue;
    } else if (u.kind == "skills") {
        if (!c.read(870, {i(u.index), o(c.target)}, current)) return false;
        if (current != u.newvalue) {
            reason = "skill changed since edit; undo refused";
            return false;
        }
        ok = c.write(869, {o(c.target), i(u.index), i(u.oldvalue - current)}) &&
             c.read(870, {i(u.index), o(c.target)}, after) && after == u.oldvalue;
    } else if (u.kind == "appearance") {
        if (!c.read(524, {o(c.target)}, current)) return false;
        if (current != u.newvalue || !appearance_ready(c.target)) {
            reason = "appearance changed or native disguise owns it; undo refused";
            return false;
        }
        if (u.oldvalue < 0 || size_t(u.oldvalue) >= std::size(kja_console04::appearances) ||
            !appearance_row(kja_console04::appearances[u.oldvalue])) {
            reason = "prior appearance no longer matches sealed catalog/loaded table";
            return false;
        }
        ok = c.write(850, {o(c.target), i(u.oldvalue)}) && c.read(524, {o(c.target)}, after) && after == u.oldvalue;
    } else if (u.kind == "inventory") {
        if (!console04_item_owned(c, u.item, u.item_identity) || !c.read(138, {o(u.item)}, current)) return false;
        if (current != u.newvalue) {
            reason = "stack changed since edit; undo refused";
            return false;
        }
        ok = c.write(150, {o(u.item), i(u.oldvalue)}) && c.read(138, {o(u.item)}, after) && after == u.oldvalue;
    } else if (u.kind == "party") {
        if (u.type == 709 && !console04_developer()) {
            reason = "[devcon] developer=1 required for party flag undo";
            return false;
        }
        if (!c.read(u.type, {i(u.index)}, current)) return false;
        if (current != u.newvalue) {
            reason = "party field changed since edit; undo refused";
            return false;
        }
        ok = c.write(u.type == 795 ? 796 : 708, {i(u.index), i(u.oldvalue)}) && c.read(u.type, {i(u.index)}, after) &&
             after == u.oldvalue;
    } else if (u.kind == "local") {
        const int getter = u.type == 0 ? 679 : 681, setter = u.type == 0 ? 680 : 682;
        if (!c.read(getter, {o(c.target), i(u.index)}, current)) return false;
        if (u.type == 0) current = current != 0;
        if (current != u.newvalue) {
            reason = "local changed since edit; undo refused";
            return false;
        }
        ok = c.write(setter, {o(c.target), i(u.index), i(u.oldvalue)}) &&
             c.read(getter, {o(c.target), i(u.index)}, after);
        if (u.type == 0) after = after != 0;
        ok = ok && after == u.oldvalue;
    } else if (u.kind == "global") {
        GlobalName name{};
        if (!console04_global_name(u.key, name) || name.type != u.type) {
            reason = "live global name/type changed";
            return false;
        }
        std::string text;
        if (!console04_get_global(c, name, text, current)) return false;
        if (text != u.newtext) {
            reason = "global changed since edit; undo refused";
            return false;
        }
        ok = console04_put_global(c, name, u.oldvalue, u.oldtext) && console04_get_global(c, name, text, after) &&
             text == u.oldtext;
    }
    if (!ok) {
        if (reason.empty()) reason = failure[0] ? failure : "native undo readback mismatch; undo record retained";
        return false;
    }
    u.valid = false;
    return true;
}

namespace partymgr50 {
using console04_native::i;
using console04_native::o;
using console04_native::s;
namespace tn = kja_testkit_native;

struct Companion {
    const char* name;
    const char* utc;
};
constexpr Companion k1[] = {{"Bastila", "p_bastilla"}, {"Canderous", "p_cand"}, {"Carth", "p_carth"},
                            {"HK-47", "p_hk47"},       {"Jolee", "p_jolee"},    {"Juhani", "p_juhani"},
                            {"Mission", "p_mission"},  {"T3-M4", "p_t3m4"},     {"Zaalbar", "p_zaalbar"}};
constexpr Companion k2[] = {{"Atton", "p_atton"},
                            {"Bao-Dur", "p_baodur"},
                            {"Mandalore", "p_mand"},
                            {"G0-T0", "p_g0t0"},
                            {"Handmaiden", "p_handmaiden"},
                            {"HK-47", "p_hk47"},
                            {"Kreia", "p_kreia"},
                            {"Mira", "p_mira"},
                            {"T3-M4", "p_t3m4"},
                            {"Visas", "p_visas"},
                            {"Hanharr", "p_hanharr"},
                            {"Disciple", "p_disciple"}};
constexpr const char* script = "kja_partymgr50";
constexpr int mailbox = 31;
constexpr char usage[] =
    "party | party list | party recruit/activate/dismiss <slot> | party unrecruit <slot> confirm. Writes require [devcon] developer=1.";

struct State {
    int available = 0, selectable = 0, active = 0;
    bool operator==(const State& rhs) const {
        return available == rhs.available && selectable == rhs.selectable && active == rhs.active;
    }
};
struct Panel {
    std::array<State, std::size(k2)> rows{};
    const Companion* roster = nullptr;
    int count = 0, picked = 0, confirm_slot = -1;
    bool writable = false;
    LONG serial = -1;
    uint64_t epoch = 0, revision = 0;
    std::string blocked, notice;
};
Panel panel;
uint64_t refresh_at = 0;
bool mailbox_fault = false;

void say(const std::string& text) {
    panel.notice = text;
    devcon_print("PARTYMGR50 " + text);
}
bool open(Console04Context& c, const Companion*& roster, int& count, std::string& why) {
    const auto& campaign = kja_modb::campaign_session;
    if (!campaign.bound || campaign.campaign == kja_modb::Campaign::invalid) {
        why = "Campaign binding is unavailable.";
        return false;
    }
    const bool first = campaign.campaign == kja_modb::Campaign::k1;
    roster = first ? k1 : k2;
    count = first ? int(std::size(k1)) : int(std::size(k2));
    return console04_open(c, why, false);
}
bool read(Console04Context& c, int slot, State& row) {
    return c.read(696, {i(slot)}, row.available) && c.read(709, {i(slot)}, row.selectable) &&
           c.read(699, {i(slot)}, row.active);
}
std::string flags(const State& row) {
    return "available=" + std::to_string(row.available != 0) +
           " selectable=" + std::to_string(row.available && row.selectable == 1) +
           " active=" + std::to_string(row.active != 0);
}
std::string write_block(Console04Context& c) {
    if (mailbox_fault) return "Party script context failed to restore. Reload the game before editing.";
    if (!console04_developer()) return "Enable [devcon] developer=1 to edit the party.";
    if (host.in_combat) return "Finish combat before editing the party.";
    uint32_t pc = tn::invalid_object;
    if (!c.object(548, {}, pc)) return console04_native::failure;
    if (pc != c.p.actor) return "Switch control to the player character first.";
    std::vector<uint32_t> ids;
    if (!console04_party_objects(c, ids)) return console04_native::failure;
    for (const auto id : ids) {
        kja_enemy_native::Facts facts{};
        if (!kja_enemy_native::facts(id, facts, false) || !facts.valid || facts.area != c.p.area)
            return "Wait for the active party to finish entering this area.";
        if (facts.combat_state) return "Finish combat before editing the party.";
        if (facts.hp <= 0 && id == pc) return "The player character must be alive.";
    }
    return {};
}
void refresh() {
    Console04Context c{};
    const Companion* roster = nullptr;
    int count = 0;
    std::array<State, std::size(k2)> rows{};
    std::string why;
    if (open(c, roster, count, why)) {
        for (int slot = 0; slot < count; ++slot) {
            if (read(c, slot, rows[slot])) continue;
            why = console04_native::failure;
            break;
        }
    }
    const bool readable = why.empty();
    if (!readable) count = 0;
    if (readable) why = write_block(c);
    if (panel.rows != rows || panel.roster != roster || panel.count != count || panel.epoch != console04_scope_epoch ||
        panel.serial != consolefix4_open_serial || panel.blocked != why) {
        ++panel.revision;
        panel.confirm_slot = -1;
    }
    panel.rows = rows;
    panel.roster = roster;
    panel.count = count;
    panel.picked = std::clamp(panel.picked, 0, std::max(0, count - 1));
    panel.blocked = why;
    panel.writable = readable && why.empty();
    panel.epoch = console04_scope_epoch;
    panel.serial = consolefix4_open_serial;
    refresh_at = GetTickCount64() + 750;
}
void tick() {
    if (console02_tab != tab || !InterlockedCompareExchange(&devcon_open, 0, 0)) return;
    if (GetTickCount64() >= refresh_at || panel.epoch != console04_scope_epoch ||
        panel.serial != consolefix4_open_serial)
        refresh();
}

// The same game-thread VM path as DEVCON script commands. The result is a synchronous acknowledgement plus native
// roster readback, not RunScript's return.
bool active_script(Console04Context& c, int slot, bool join, int& receipt, std::string& why) {
    if (!devcon_code_qualified() || !devcon_native::resource(script, 2010)) {
        why = "Qualified party script is unavailable. Check Override/kja_partymgr50.ncs.";
        return false;
    }
    const auto pc = o(c.target);
    int before = 0;
    if (!c.read(681, {pc, i(mailbox)}, before)) {
        why = console04_native::failure;
        return false;
    }
    const int request = (join ? 32 : 64) + slot;
    int staged = -1;
    const bool sent = c.write(682, {pc, i(mailbox), i(request)}) && c.read(681, {pc, i(mailbox)}, staged) &&
                      staged == request && devcon_native::script(c.vm, script, c.target);
    const bool heard = sent && c.read(681, {pc, i(mailbox)}, receipt);
    int restored = -1;
    // GetLocalNumber returns the raw byte. SetLocalNumber takes a signed byte.
    const int original = before > 127 ? before - 256 : before;
    if (!c.write(682, {pc, i(mailbox), i(original)}) || !c.read(681, {pc, i(mailbox)}, restored) ||
        restored != before) {
        mailbox_fault = true;
        why = "Party script context could not be restored. Check the roster before reloading.";
        return false;
    }
    if (!heard || receipt != 1) {
        why = !heard || receipt == request ? "Party script did not acknowledge dispatch."
              : receipt == 2               ? "The engine declined the party operation."
              : receipt == 3               ? "The saved recruit could not be placed."
              : receipt == 4               ? "Activation failed. The engine returned the companion to base."
                                           : "The engine did not confirm dismissal or cleanup.";
        return false;
    }
    return true;
}

bool mutate(const std::string& action, const std::string& slot_text, bool confirm) {
    Console04Context c{};
    const Companion* roster = nullptr;
    int count = 0, slot = -1;
    std::string why;
    if (!open(c, roster, count, why)) {
        say("Refused. " + why);
        return true;
    }
    if (!kja_devcon::integer(slot_text, 0, count - 1, slot)) {
        say("Refused. Use a roster slot from 0 to " + std::to_string(count - 1) + ".");
        return true;
    }
    const auto& npc = roster[slot];
    const std::string label = action + " " + npc.name + " (slot " + std::to_string(slot) + ")";
    auto refuse = [&](const std::string& reason) {
        say(label + " refused. " + reason);
        return true;
    };
    why = write_block(c);
    if (!why.empty()) return refuse(why);
    State before{};
    if (!read(c, slot, before)) return refuse(console04_native::failure);
    const bool recruit = action == "recruit", joining = action == "activate";
    const bool dismiss = action == "dismiss", unrecruit = action == "unrecruit";
    if ((recruit && before.available && before.selectable == 1) || (joining && before.active) ||
        (dismiss && !before.active) || (unrecruit && !before.available && !before.active)) {
        say(label + " unchanged " + flags(before));
        return true;
    }
    if (joining && (!before.available || before.selectable != 1))
        return refuse("Recruit or make this companion selectable first.");
    if (unrecruit && (before.active || !confirm))
        return refuse(before.active ? "Dismiss the active companion first."
                                    : "Repeat with confirm. A later recruit initializes a new template record.");
    if (joining) {
        int active_count = 0;
        if (!c.read(126, {}, active_count)) return refuse(console04_native::failure);
        if (active_count < 1 || active_count >= 3) return refuse("The active party is full or unavailable.");
    }
    if (joining || dismiss || unrecruit) {
        uint32_t body = tn::invalid_object;
        if (!console04_native::npc_object(c.p, slot, body)) return refuse("Could not verify the roster's live object.");
        const bool cached = body && body != tn::invalid_object;
        if (dismiss && (!cached || body == c.p.actor || !console01_native::identity(body)))
            return refuse("The active slot has no verified follower.");
        if (cached && (joining || unrecruit))
            return refuse("This inactive slot already owns a cached body. Use native party selection.");
    }
    if (recruit) {
        if (!console04_native::handler(c.vm, 708)) return refuse(console04_native::failure);
        if (!before.available && !devcon_native::resource(npc.utc, 2027))
            return refuse(std::string("Standard party template is unavailable: ") + npc.utc);
    }

    console04_native::Value result{};
    int receipt = 0;
    bool ok = false;
    if (recruit) {
        ok = before.available ||
             (c.call(697, {i(slot), s(npc.utc)}, console04_native::Return::integer, result) && result.integer == 1);
        if (ok) ok = c.write(708, {i(slot), i(1)});
    } else if (unrecruit) {
        ok = c.call(695, {i(slot)}, console04_native::Return::integer, result) && result.integer == 1;
    } else {
        ok = active_script(c, slot, joining, receipt, why);
    }
    if (!ok && why.empty()) {
        why = console04_native::failure;
        if (why.empty()) why = "The native roster action returned failure.";
    }
    State after{};
    const bool readback = read(c, slot, after);
    bool expected = readback && (recruit     ? after.available && after.selectable == 1
                                 : unrecruit ? !after.available && !after.active
                                             : after.available && (after.active != 0) == joining);
    std::string levels;
    if ((joining || dismiss) && ok && expected) {
        uint32_t member = tn::invalid_object;
        expected = console04_native::npc_object(c.p, slot, member);
        if (expected && joining) {
            kja_enemy_native::Facts facts{};
            expected = member && member != tn::invalid_object && kja_enemy_native::facts(member, facts, false) &&
                       facts.valid && facts.area == c.p.area;
        } else if (expected) {
            expected = !member || member == tn::invalid_object;
        }
        int pc_level = 0, npc_level = 0;
        if (joining && expected && c.read(166, {o(c.target)}, pc_level) && c.read(166, {o(member)}, npc_level))
            levels = " pc_level=" + std::to_string(pc_level) + " member_level=" + std::to_string(npc_level);
    }
    log("PARTYMGR50 op=%s slot=%d campaign=%s actor=%08x before={%s} after={%s} receipt=%d verified=%d%s",
        action.c_str(), slot, roster == k1 ? "k1" : "k2", c.p.actor, flags(before).c_str(),
        readback ? flags(after).c_str() : "unknown", receipt, int(ok && expected), levels.c_str());
    if (ok && expected)
        say(label + " complete.");
    else
        say(label + " unconfirmed. " + (why.empty() ? "Native readback differed." : why));
    refresh();
    return true;
}

bool execute(const std::vector<std::string>& words) {
    if (words.size() == 1) {
        if (!console02_active()) {
            say("Refused. The F6 browser is disabled.");
            return true;
        }
        panel.notice.clear();
        console02_changed_tab(tab);
        refresh();
        return true;
    }
    const auto action = kja_devcon::lower(words[1]);
    if (action == "list" && words.size() == 2) {
        refresh();
        if (!panel.count) {
            say("Roster unavailable. " + panel.blocked);
            return true;
        }
        for (int slot = 0; slot < panel.count; ++slot)
            devcon_print("PARTYMGR50 " + std::to_string(slot) + " " + panel.roster[slot].name + " " +
                         flags(panel.rows[slot]));
        return true;
    }
    if (action != "recruit" && action != "unrecruit" && action != "activate" && action != "dismiss")
        return false; // Existing numbered Console04 actions keep their original routes.
    const bool confirm = action == "unrecruit" && words.size() >= 4 && words[3] == "confirm";
    const size_t required = confirm ? 4 : 3;
    if (words.size() == required + 1 && !words.back().empty() && words.back().front() == '@') {
        if (console02_tab != tab || panel.epoch != console04_scope_epoch || panel.serial != consolefix4_open_serial ||
            words.back() != "@" + std::to_string(panel.revision)) {
            say("Refused. The party view changed before dispatch.");
            return true;
        }
    } else if (words.size() != required) {
        say(usage);
        return true;
    }
    return mutate(action, words[2], confirm);
}
void hit(int action, int index) {
    if (console02_tab != tab) return;
    if (action == select_hit && index >= 0 && index < panel.count) {
        panel.picked = index;
        panel.confirm_slot = -1;
        return;
    }
    if (action != write_hit || !panel.writable || panel.picked >= panel.count) return;
    const int slot = panel.picked;
    const auto& row = panel.rows[slot];
    const char* verb = nullptr;
    if (index == 0 && (!row.available || row.selectable != 1))
        verb = "recruit";
    else if (index == 1 && row.available && (row.active || row.selectable == 1))
        verb = row.active ? "dismiss" : "activate";
    else if (index == 2 && row.available && !row.active) {
        if (panel.confirm_slot != slot) {
            panel.confirm_slot = slot;
            return;
        }
        verb = "unrecruit";
    }
    if (!verb) return;
    panel.confirm_slot = -1;
    console02_queue(std::string("party ") + verb + " " + std::to_string(slot) + (index == 2 ? " confirm" : "") + " @" +
                    std::to_string(panel.revision));
}
} // namespace partymgr50

bool console04_execute(const std::string& input) {
    using namespace console04_native;
    auto parsed = kja_devcon::parse(input);
    if (parsed.words.empty()) return false;
    auto a = parsed.words;
    auto cmd = kja_devcon::lower(a[0]);
    bool help = cmd == "help" && a.size() == 2 && (kja_console04::owns(kja_devcon::lower(a[1])));
    if (!help && !kja_console04::owns(cmd)) return false;
    auto output = [&](const std::string& detail, const std::string& before = "unknown",
                      const std::string& desired = "unchanged", const std::string& got = "unavailable") {
        console04_emit(cmd, before, desired, got, detail);
        return true;
    };
    if (!parsed.error.empty()) return output("refused: " + parsed.error);
    if (help && kja_devcon::lower(a[1]) == "kse") {
        for (const auto* entry : kja_ksecon02::kse_help) devcon_print(entry);
        return output("KSECON03 help: scope-bound confirmation and native readback", "n/a", "n/a", "documented");
    }
    if (help && kja_devcon::lower(a[1]) == "party") {
        devcon_print(partymgr50::usage);
        return output(kja_console04::usage("party"), "n/a", "n/a", "documented");
    }
    if (help) return output(kja_console04::usage(kja_devcon::lower(a[1])), "n/a", "n/a", "documented");
    if (cmd == "editor" && a.size() > 1) {
        a.erase(a.begin());
        cmd = kja_devcon::lower(a[0]);
        if (!kja_console04::owns(cmd) || cmd == "editor") return output("refused: unknown editor command; help editor");
    }
    if (cmd == "name" || cmd == "gender" || cmd == "portrait" || cmd == "soundset" || cmd == "appearance") {
        a.insert(a.begin(), "identity");
        cmd = "identity";
    }
    if (cmd == "attr") cmd = "attributes";
    if (cmd == "party" && partymgr50::execute(a)) return true;
    if (cmd == "editor") {
        if (!console04_active()) return output("refused: CONSOLE04 disabled");
        console02_changed_tab(4);
        return output("Editor tab opened; all UI mutations use the game-thread queue", "closed", "open", "open");
    }
    if (cmd == "kse") {
        if (a.size() != 1) return output("refused: usage kse");
        std::string table = "source_only=1 ";
        for (unsigned n = 0; n < std::size(kja_console04::features); ++n) {
            const auto& f = kja_console04::features[n];
            table += std::to_string(n + 1) + ":" + f.title + "=" + f.status + "; ";
        }
        return output(table, "n/a", "n/a", "feature table");
    }
    if (cmd == "saveonly") return output(kja_console04::usage(cmd), "n/a", "n/a", "NOT APPLICABLE LIVE");
    Console04Context c{};
    std::string reason;
    if (!console04_open(c, reason, cmd != "who")) return output("refused: " + reason);
    const auto target = std::to_string(c.target);
    const std::string actor = " actor=" + target;
    if (ksecon02::execute(c, a, cmd)) return true;
    const bool inherited_write =
        (cmd == "vitals" && a.size() > 1 && kja_devcon::lower(a[1]) == "hp") ||
        (cmd == "economy" && a.size() > 2 && (kja_devcon::lower(a[1]) == "set" || kja_devcon::lower(a[1]) == "add")) ||
        ((cmd == "attributes" || cmd == "skills") && a.size() > 1) ||
        (cmd == "local" && a.size() > 1 && kja_devcon::lower(a[1]) == "set") || (cmd == "party" && a.size() == 4) ||
        (cmd == "inventory" && a.size() > 2 && kja_devcon::lower(a[1]) == "stack") ||
        (cmd == "identity" && a.size() == 3 && kja_devcon::lower(a[1]) == "appearance" &&
         kja_devcon::lower(a[2]) != "list");
    if (inherited_write && !console04_developer()) return output("refused: [devcon] developer=1 required");
    if (cmd == "vitals" && a.size() > 1 && kja_devcon::lower(a[1]) == "hp" && ksecon02::fp_lease())
        return output("refused: release active CONSOLE03 refill/bonus leases first");
    if (ksecon01::execute(c, a, cmd)) return true;
    if (cmd == "who") {
        if (a.size() == 1)
            return output("selected" + actor + " explicit=" + std::to_string(console04_selection.explicit_target),
                          target, target, target);
        const auto before = console04_selection.explicit_target ? console04_selection.id : c.p.actor;
        std::vector<uint32_t> ids;
        if (!console04_party_objects(c, ids)) return output("refused: " + std::string(failure));
        uint32_t chosen = 0;
        const auto q = kja_devcon::lower(a[1]);
        int index = -1;
        if (a.size() == 2 && q == "controlled") {
            console04_selection = {};
            return output("default controlled-character selection restored", std::to_string(before), target, target);
        }
        if (a.size() == 2 && q == "pc") {
            if (!c.object(548, {}, chosen)) return output("refused: " + std::string(failure));
        } else if ((a.size() == 2 && kja_devcon::integer(a[1], 0, 11, index)) ||
                   (a.size() == 3 && q == "slot" && kja_devcon::integer(a[2], 0, 11, index))) {
            if (!console04_native::npc_object(c.p, index, chosen))
                return output("refused: qualified cached NPC lookup unavailable; no NPC instantiated");
        } else if (a.size() == 3 && q == "active" && kja_devcon::integer(a[2], 0, 11, index)) {
            if (!c.object(577, {i(index)}, chosen)) return output("refused: " + std::string(failure));
        } else if (a.size() == 2) {
            unsigned found = 0;
            for (auto id : ids) {
                std::string name, tag;
                if (!c.text(253, {o(id)}, name) || !c.text(168, {o(id)}, tag))
                    return output("refused: " + std::string(failure));
                if (kja_devcon::lower(name) == q || kja_devcon::lower(tag) == q) {
                    chosen = id;
                    ++found;
                }
            }
            if (found != 1)
                return output(
                    found
                        ? "refused: name/tag is ambiguous; use active slot"
                        : "refused: no exact name/tag in the live active party; inactive/save-only members are NOT DONE");
        } else
            return output("refused: " + std::string(kja_console04::usage(cmd)));
        if (!chosen || chosen == tn::invalid_object || std::find(ids.begin(), ids.end(), chosen) == ids.end())
            return output("refused: selected slot/PC has no qualified live active-party object");
        const auto identity = console01_native::identity(chosen);
        if (!identity) return output("refused: selected live incarnation unavailable");
        console04_selection = {true, c.p, chosen, identity};
        return output("selected; commands re-resolve incarnation at every transaction", std::to_string(before),
                      std::to_string(chosen), std::to_string(chosen));
    }
    if (cmd == "undo") {
        if (a.size() != 2) return output("refused: " + std::string(kja_console04::usage(cmd)));
        auto found = console04_undo.find(kja_devcon::lower(a[1]));
        if (found == console04_undo.end() || !found->second.valid)
            return output("refused: no undo record for this kind in the current scope");
        const auto& undo = found->second;
        const bool string_value = undo.kind == "global" && undo.type == 3;
        const auto old = string_value ? kja_devcon::json_string(undo.newtext) : std::to_string(undo.newvalue);
        const auto desired = string_value ? kja_devcon::json_string(undo.oldtext) : std::to_string(undo.oldvalue);
        if (!console04_undo_change(c, found->second, reason))
            return output("refused/partial: " + (reason.empty() ? (failure[0] ? std::string(failure)
                                                                              : "native state or admission changed")
                                                                : reason),
                          old, desired, "unavailable");
        bool ok = true;
        const auto derived = found->second.kind == "attributes" ? console04_derived(c, ok) : std::string();
        return output("restored " + a[1] + (derived.empty() ? "" : " " + derived), old, desired, desired);
    }
    if (cmd == "identity") {
        if (a.size() == 1 ||
            (a.size() == 2 && (kja_devcon::lower(a[1]) == "name" || kja_devcon::lower(a[1]) == "gender"))) {
            std::string name;
            int gender = 0, appearance = 0;
            if (!c.text(253, {o(c.target)}, name) || !c.read(358, {o(c.target)}, gender) ||
                !c.read(524, {o(c.target)}, appearance))
                return output("refused: " + std::string(failure));
            return output("name=\"" + name + "\" gender=" + std::to_string(gender) + " appearance=" +
                              std::to_string(appearance) + " use identity portrait or identity soundset" + actor,
                          "n/a", "unchanged", "native identity read");
        }
        if (a.size() > 1 && kja_devcon::lower(a[1]) == "appearance") {
            if (a.size() > 2 && kja_devcon::lower(a[2]) == "list") {
                if (a.size() > 5) return output("refused: appearance list [filter] [page]");
                const auto filter = a.size() > 3 ? a[3] : std::string();
                int page = 0;
                if (!kja_console04::page_arg(a, 4, page)) return output("refused: page must be 0..4095");
                size_t matched = 0;
                std::string rows;
                for (const auto& row : kja_console04::appearances)
                    if (kja_console04::contains(std::to_string(row.id) + " " + row.label, filter)) {
                        if (matched >= size_t(page) * 12 && matched < size_t(page + 1) * 12)
                            rows += " [" + std::to_string(row.id) + ":" + row.label + "]";
                        ++matched;
                    }
                return output(
                    "appearance catalog matched=" + std::to_string(matched) + " page=" + std::to_string(page) + rows +
                        "; installed sealed rows incl. creator; selected row compared to live C2DA before set",
                    "n/a", "unchanged", "catalog snapshot");
            }
            if (a.size() != 3)
                return output("refused: appearance <id|unique label> or appearance list [filter] [page]");
            int row = -1;
            const kja_console04::Appearance* chosen = nullptr;
            if (kja_devcon::integer(a[2], 0, int(std::size(kja_console04::appearances)) - 1, row))
                chosen = &kja_console04::appearances[row];
            else
                for (const auto& candidate : kja_console04::appearances)
                    if (!_stricmp(candidate.label, a[2].c_str())) {
                        if (chosen) return output("refused: duplicate appearance label; use numeric row id");
                        chosen = &candidate;
                    }
            if (!chosen || !chosen->label[0] || !strcmp(chosen->label, "****"))
                return output("refused: unknown/empty appearance row");
            int before = 0, after = 0;
            if (!c.read(524, {o(c.target)}, before)) return output("refused: " + std::string(failure));
            if (before < 0 || size_t(before) >= std::size(kja_console04::appearances) || !appearance_ready(c.target) ||
                !appearance_row(*chosen) || !appearance_row(kja_console04::appearances[before]))
                return output(
                    "refused: native disguise owns appearance or prior/requested row differs from sealed catalog/live C2DA; no write",
                    std::to_string(before), std::to_string(chosen->id), std::to_string(before));
            console04_undo["appearance"] = console04_record(c, "appearance", 0, before, chosen->id);
            if (!c.write(850, {o(c.target), i(chosen->id)}) || !c.read(524, {o(c.target)}, after))
                return output("refused/partial: " + std::string(failure), std::to_string(before),
                              std::to_string(chosen->id), "unavailable");
            return output(
                (after == chosen->id ? "native appearance changed" : "partial: native appearance readback mismatch") +
                    actor,
                std::to_string(before), std::to_string(chosen->id), std::to_string(after));
        }
        return output("refused: NOT DONE: " + (a.size() > 1 ? a[1] : std::string("identity")) +
                      " setter/refresh ownership unqualified; no raw field write");
    }
    if (cmd == "classes") {
        if (a.size() != 1)
            return output(
                "refused: NOT DONE: native manual level-up/class editing/prestige-variable path unqualified; CONSOLE03 xp/level retained");
        std::string rows;
        for (int n = 1; n <= 8; ++n) {
            int cls = 0, level = 0;
            if (!c.read(341, {i(n), o(c.target)}, cls) || !c.read(342, {i(n), o(c.target)}, level))
                return output("refused: " + std::string(failure));
            if (cls == 255) break;
            const auto name = cls >= 0 && size_t(cls) < std::size(kja_console04::class_names)
                                  ? kja_console04::class_names[cls]
                                  : "unknown";
            rows += " [position=" + std::to_string(n) + " class=" + std::to_string(cls) + ":" + name +
                    " level=" + std::to_string(level) + "]";
        }
        return output("native class list" + actor + rows + "; classes add admits native advancement", "n/a",
                      "unchanged", rows);
    }
    if (cmd == "attributes" || cmd == "skills") {
        const bool attr = cmd == "attributes";
        const int count = attr ? 6 : 8;
        const auto names = attr ? kja_console04::abilities : kja_console04::skill_names;
        if (a.size() == 1) {
            std::string rows;
            for (int n = 0; n < count; ++n) {
                int base = 0, total = 0;
                const bool got =
                    attr ? base_attribute(c.target, n, base) && c.read(139, {o(c.target), i(n)}, total)
                         : c.read(870, {i(n), o(c.target)}, base) && c.read(315, {i(n), o(c.target)}, total);
                if (!got) return output("refused: " + std::string(failure));
                rows += " " + std::string(names[n]) + "=" + std::to_string(base) + "(" + std::to_string(total) + ")";
            }
            bool ok = true;
            const auto derived = attr ? console04_derived(c, ok) : std::string();
            return output(rows + " base(modified) " + derived + actor, "n/a", "unchanged",
                          ok ? "native read" : "partial derived read");
        }
        int value = 0;
        const int n = a.size() == 3 ? kja_console04::named_index(a[1], names, count) : -1;
        if (a.size() != 3 || n < 0 || !kja_devcon::integer(a[2], attr ? 1 : 0, 99, value))
            return output("refused: " + std::string(kja_console04::usage(cmd)));
        int before = 0, after = 0;
        if (!(attr ? base_attribute(c.target, n, before) : c.read(870, {i(n), o(c.target)}, before)))
            return output("refused: base read unavailable " + std::string(failure));
        if (before < (attr ? 1 : 0) || before > 99)
            return output("refused: prior base outside supported restore range; no mutation", std::to_string(before),
                          std::to_string(value), std::to_string(before));
        console04_undo[cmd] = console04_record(c, cmd, n, before, value);
        if (!c.write(attr ? 833 : 869, {o(c.target), i(n), i(value - before)}) ||
            !(attr ? base_attribute(c.target, n, after) : c.read(870, {i(n), o(c.target)}, after)))
            return output("refused/partial: " + std::string(failure), std::to_string(before), std::to_string(value),
                          "unavailable");
        bool derived_ok = true;
        std::string detail = attr ? console04_derived(c, derived_ok) : std::string();
        int modified = 0;
        if (!attr && !c.read(315, {i(n), o(c.target)}, modified)) derived_ok = false;
        return output(std::string(after == value && derived_ok ? "native verified "
                                                               : "partial: base/derived readback incomplete ") +
                          names[n] + actor + " " + detail + (attr ? "" : " modified=" + std::to_string(modified)),
                      std::to_string(before), std::to_string(value), std::to_string(after));
    }
    if (cmd == "feats" || cmd == "powers") {
        if (a.size() > 1 && kja_devcon::lower(a[1]) != "list") {
            if (cmd == "feats" && kja_devcon::lower(a[1]) == "all")
                return output(
                    "refused: batch requires a qualified player-usable selection rule and a multi-feat undo receipt");
            return output("refused: " + std::string(kja_console04::usage(cmd)));
        }
        if (a.size() > 4) return output("refused: list [filter] [page]");
        const auto filter = a.size() > 2 ? a[2] : std::string();
        int page = 0;
        if (!kja_console04::page_arg(a, 3, page)) return output("refused: page 0..4095");
        std::string rows;
        size_t matched = 0;
        const bool feats = cmd == "feats";
        const size_t count = feats ? std::size(kja_console04::feats) : std::size(kja_console03::powers);
        for (size_t n = 0; n < count; ++n) {
            const int id = feats ? kja_console04::feats[n].id : kja_console03::powers[n].id;
            const char* name = feats ? kja_console04::feats[n].name : kja_console03::powers[n].name;
            if (!kja_console04::contains(std::to_string(id) + " " + name, filter)) continue;
            int known = 0;
            if (!c.read(feats ? 783 : 784, {i(id), o(c.target)}, known))
                return output("refused: " + std::string(failure));
            if (known) {
                if (matched >= size_t(page) * 10 && matched < size_t(page + 1) * 10)
                    rows += " [" + std::to_string(id) + ":" + name + "]";
                ++matched;
            }
        }
        return output(
            "known=" + std::to_string(matched) + " page=" + std::to_string(page) + rows + actor +
                (!feats ? "; power list uses CONSOLE03 player catalog, internal/creature/form rows not advertised"
                        : ""),
            "n/a", "unchanged", "native acquired list");
    }
    if (cmd == "vitals") {
        if (a.size() != 1)
            return output("refused: maximum HP and arbitrary FP setters unqualified; current HP uses vitals hp");
        bool ok = false;
        const auto derived = console04_derived(c, ok);
        if (!ok) return output("refused: " + derived);
        return output(derived + actor, "n/a", "unchanged", derived);
    }
    if (cmd == "align") {
        if (a.size() != 1)
            return output(
                "refused: NOT DONE: SetGoodEvilValue identified but complete native portrait/aura refresh not yet qualified");
        int value = 0;
        if (!c.read(125, {o(c.target)}, value)) return output("refused: " + std::string(failure));
        return output("native alignment" + actor, std::to_string(value), "unchanged", std::to_string(value));
    }
    if (cmd == "economy") {
        if (a.size() != 1) return output("refused: XP set/undo and credits add are unqualified; see help economy");
        int xp = 0, gold = 0, components = 0, chemicals = 0;
        if (!c.read(395, {o(c.target)}, xp) || !c.read(418, {o(c.target)}, gold))
            return output("refused: " + std::string(failure));
        const bool has_components = ksecon01::materials(c, false, components, nullptr);
        const bool has_chemicals = ksecon01::materials(c, true, chemicals, nullptr);
        return output("xp=" + std::to_string(xp) + " credits=" + std::to_string(gold) +
                          " components=" + (has_components ? std::to_string(components) : "unavailable") +
                          " chemicals=" + (has_chemicals ? std::to_string(chemicals) : "unavailable") + actor,
                      "n/a", "unchanged", "native balances");
    }
    if (cmd == "inventory") {
        if (a.size() == 2 && kja_devcon::lower(a[1]) == "add") {
            console02_changed_tab(1);
            return output(
                "CONSOLE02 item browser opened; give targets the controlled actor, not an alternate who selection; use inventory give to target the selected actor",
                "closed", "open", "open");
        }
        if (a.size() > 1 && kja_devcon::lower(a[1]) == "stack") {
            int item = 0, value = 0;
            if (a.size() != 4 || !kja_devcon::integer(a[2], 1, 0x7effffff, item) ||
                !kja_devcon::integer(a[3], 1, 99, value))
                return output("refused: inventory stack <decimal item object id> <1..99>");
            if (!console04_item_owned(c, uint32_t(item))) return output("refused: " + std::string(failure));
            int before = 0, after = 0;
            if (!c.read(138, {o(uint32_t(item))}, before)) return output("refused: " + std::string(failure));
            if (before < 1 || before > 99) return output("refused: old stack outside reversible 1..99 range");
            auto u = console04_record(c, "inventory", 0, before, value);
            u.item = uint32_t(item);
            u.item_identity = console04_native::item_identity(u.item);
            console04_undo["inventory"] = u;
            if (!c.write(150, {o(u.item), i(value)}) || !c.read(138, {o(u.item)}, after))
                return output("refused/partial: " + std::string(failure), std::to_string(before), std::to_string(value),
                              "unavailable");
            console04_undo["inventory"].newvalue =
                after; // Native baseitems stack cap is authoritative; undo restores the actual retained stack.
            return output((after == value ? "native stack verified" : "partial: native stack clamped/mismatch") +
                              actor + " item=" + a[2],
                          std::to_string(before), std::to_string(value), std::to_string(after));
        }
        if (a.size() > 1 && kja_devcon::lower(a[1]) != "list")
            return output("refused: NOT DONE: reversible remove/selected-target add/upgrade edit path unqualified");
        int page = 0;
        if (!kja_console04::page_arg(a, 2, page)) return output("refused: inventory list [page 0..4095]");
        std::string rows;
        size_t count = 0;
        bool end = false;
        uint32_t item = 0;
        std::set<uint32_t> seen;
        for (size_t n = 0; n < 4096; ++n) {
            if (!c.object(n == 0 ? 339 : 340, {o(c.target)}, item)) return output("refused: " + std::string(failure));
            if (item == tn::invalid_object) {
                end = true;
                break;
            }
            if (!item || !seen.insert(item).second)
                return output("refused: inventory enumeration cycle/null; list incomplete");
            if (count >= size_t(page) * 8 && count < size_t(page + 1) * 8) {
                int stack = 0;
                std::string name;
                if (!c.read(138, {o(item)}, stack) || !c.text(253, {o(item)}, name))
                    return output("refused: " + std::string(failure));
                rows += " [id=" + std::to_string(item) + " count=" + std::to_string(stack) + " name=" + name + "]";
            }
            ++count;
        }
        return output("items=" + std::to_string(count) + " page=" + std::to_string(page) +
                          (end ? " complete" : " truncated_at_4096") + rows + actor,
                      "n/a", "unchanged", "native inventory list");
    }
    if (cmd == "equipment") {
        int only = -1;
        if (a.size() > 2 || (a.size() == 2 && !kja_devcon::integer(a[1], 0, 19, only)))
            return output(
                "refused: NOT DONE: equip/unequip completion and reversible native action acknowledgement unqualified; equipment [0..19] reads slots");
        std::string rows;
        for (int slot = 0; slot < 20; ++slot) {
            if (only >= 0 && slot != only) continue;
            uint32_t item = 0;
            if (!c.object(155, {i(slot), o(c.target)}, item)) return output("refused: " + std::string(failure));
            rows +=
                " [" + std::to_string(slot) + "=" + (item == tn::invalid_object ? "empty" : std::to_string(item)) + "]";
        }
        return output("native equipment" + actor + rows, "n/a", "unchanged", rows);
    }
    if (cmd == "party") {
        if (a.size() == 1 || (a.size() == 2 && kja_devcon::lower(a[1]) == "list")) {
            std::string rows;
            for (int n = 0; n < 12; ++n) {
                int available = 0, member = 0, selectable = 0, influence = 0;
                if (!c.read(696, {i(n)}, available) || !c.read(699, {i(n)}, member) ||
                    !c.read(709, {i(n)}, selectable) || !c.read(795, {i(n)}, influence))
                    return output("refused: " + std::string(failure));
                rows += " [" + std::to_string(n) + ":avail=" + std::to_string(available) +
                        " active=" + std::to_string(member) + " select=" + std::to_string(selectable) +
                        " influence=" + std::to_string(influence) + "]";
            }
            return output(rows, "n/a", "unchanged", "native party manager read");
        }
        const auto field = kja_devcon::lower(a[1]);
        const bool influence = field == "influence", selectable = field == "selectable";
        int slot = 0, value = 0;
        if ((!influence && !selectable) || (a.size() != 3 && a.size() != 4) ||
            !kja_devcon::integer(a[2], 0, 11, slot) ||
            (a.size() == 4 && !kja_devcon::integer(a[3], 0, influence ? 100 : 1, value)))
            return output("refused: NOT DONE or invalid range: " + std::string(kja_console04::usage(cmd)));
        const int getter = influence ? 795 : 709, setter = influence ? 796 : 708;
        int before = 0, after = 0;
        if (!c.read(getter, {i(slot)}, before)) return output("refused: " + std::string(failure));
        if (a.size() == 3)
            return output(field + " slot=" + std::to_string(slot), std::to_string(before), "unchanged",
                          std::to_string(before));
        if (selectable && !console04_developer())
            return output("refused: [devcon] developer=1 required for party flags", std::to_string(before),
                          std::to_string(value), std::to_string(before));
        int available = 0;
        if (!c.read(696, {i(slot)}, available) || !available)
            return output("refused: NPC slot is not available; editor never creates a companion implicitly");
        if (before < 0 || before > (influence ? 100 : 1))
            return output("refused: old party value outside reversible range");
        auto u = console04_record(c, "party", slot, before, value);
        u.type = getter;
        console04_undo["party"] = u;
        if (!c.write(setter, {i(slot), i(value)}) || !c.read(getter, {i(slot)}, after))
            return output("refused/partial: " + std::string(failure), std::to_string(before), std::to_string(value),
                          "unavailable");
        return output(std::string(after == value ? "native verified " : "partial: native readback mismatch ") + field +
                          " slot=" + std::to_string(slot),
                      std::to_string(before), std::to_string(value), std::to_string(after));
    }
    if (cmd == "global") {
        if (a.size() < 2) return output("refused: " + std::string(kja_console04::usage(cmd)));
        const auto action = kja_devcon::lower(a[1]);
        GlobalName name{};
        if (action == "list") {
            if (a.size() > 4) return output("refused: global list [filter] [page]");
            const auto filter = a.size() > 2 ? a[2] : std::string();
            int page = 0;
            if (!kja_console04::page_arg(a, 3, page)) return output("refused: page 0..4095");
            std::vector<GlobalName> names;
            if (!console04_global_name("", name, &names)) return output("refused: " + std::string(failure));
            std::string rows;
            size_t count = 0;
            for (const auto& n : names)
                if (kja_console04::contains(n.name, filter)) {
                    if (count >= size_t(page) * 12 && count < size_t(page + 1) * 12)
                        rows += " [" + std::string(n.name) + ":" +
                                (n.type == 0   ? "bool"
                                 : n.type == 1 ? "number"
                                 : n.type == 3 ? "string"
                                               : "location_readonly") +
                                "]";
                    ++count;
                }
            return output("live globals matched=" + std::to_string(count) + " page=" + std::to_string(page) + rows,
                          "n/a", "unchanged", "live-name table");
        }
        if ((action != "get" && action != "set") || a.size() != (action == "set" ? 4 : 3))
            return output("refused: " + std::string(kja_console04::usage(cmd)));
        if (!console04_global_name(a[2], name)) return output("refused: " + std::string(failure));
        int before = 0, after = 0;
        std::string oldtext, newtext;
        if (!console04_get_global(c, name, oldtext, before)) return output("refused: " + std::string(failure));
        if (action == "set" && console04_reserved_global(name.name))
            return output("refused: cheat-used flag aliases are read-only; never changed or cleared", oldtext, a[3],
                          oldtext);
        if (action == "get")
            return output(std::string(name.name) + " type=" + std::to_string(name.type), oldtext, "unchanged", oldtext);
        if (!console04_developer())
            return output("refused: [devcon] developer=1 required for global writes", oldtext, a[3], oldtext);
        int value = 0;
        if ((name.type == 0 && !kja_devcon::integer(a[3], 0, 1, value)) ||
            (name.type == 1 && !kja_devcon::integer(a[3], -128, 127, value)) || (name.type == 3 && a[3].size() > 128))
            return output("refused: global value outside bool 0/1, signed number -128..127, or string 0..128 bytes",
                          oldtext, a[3], oldtext);
        auto u = console04_record(c, "global", 0, before, value);
        u.key = name.name;
        u.type = name.type;
        u.oldtext = oldtext;
        u.newtext = name.type == 3 ? a[3] : std::to_string(value);
        console04_undo["global"] = u;
        if (!console04_put_global(c, name, value, a[3]) || !console04_get_global(c, name, newtext, after))
            return output("refused/partial: " + std::string(failure), oldtext, u.newtext, "unavailable");
        return output(std::string(newtext == u.newtext ? "native verified " : "partial: native readback mismatch ") +
                          name.name,
                      oldtext, u.newtext, newtext);
    }
    if (cmd == "local") {
        if (a.size() < 2) return output("refused: " + std::string(kja_console04::usage(cmd)));
        const auto action = kja_devcon::lower(a[1]);
        const auto type = a.size() > 2 ? kja_devcon::lower(a[2]) : std::string("number");
        const bool boolean = type == "bool", number = type == "number";
        if (!boolean && !number) return output("refused: local type bool|number");
        const int getter = boolean ? 679 : 681, setter = boolean ? 680 : 682, limit = boolean ? 127 : 31;
        if (action == "list") {
            int page = 0;
            if (!kja_console04::page_arg(a, 3, page)) return output("refused: local list [bool|number] [page]");
            std::string rows;
            for (int index = page * 16; index <= limit && index < (page + 1) * 16; ++index) {
                int value = 0;
                if (!c.read(getter, {o(c.target), i(index)}, value)) return output("refused: " + std::string(failure));
                if (boolean) value = value != 0;
                rows += " [" + std::to_string(index) + "=" + std::to_string(value) + "]";
            }
            return output(type + rows + actor, "n/a", "unchanged", "native locals");
        }
        int index = 0, value = 0;
        if ((action != "get" && action != "set") || a.size() != (action == "set" ? 5 : 4) ||
            !kja_devcon::integer(a[3], 0, limit, index) ||
            (action == "set" && !kja_devcon::integer(a[4], 0, boolean ? 1 : 127, value)))
            return output("refused: " + std::string(kja_console04::usage(cmd)));
        int before = 0, after = 0;
        if (!c.read(getter, {o(c.target), i(index)}, before)) return output("refused: " + std::string(failure));
        if (boolean) before = before != 0;
        if (action == "get")
            return output(type + " index=" + std::to_string(index) + actor, std::to_string(before), "unchanged",
                          std::to_string(before));
        if (before < 0 || before > (boolean ? 1 : 127))
            return output("refused: previous local outside reversible range");
        auto u = console04_record(c, "local", index, before, value);
        u.type = boolean ? 0 : 1;
        console04_undo["local"] = u;
        if (!c.write(setter, {o(c.target), i(index), i(value)}) || !c.read(getter, {o(c.target), i(index)}, after))
            return output("refused/partial: " + std::string(failure), std::to_string(before), std::to_string(value),
                          "unavailable");
        if (boolean) after = after != 0;
        return output((after == value ? "native local verified" : "partial: local readback mismatch") + actor,
                      std::to_string(before), std::to_string(value), std::to_string(after));
    }
    if (cmd == "journal") {
        if (a.size() < 2) return output("refused: " + std::string(kja_console04::usage(cmd)));
        const auto action = kja_devcon::lower(a[1]);
        if (action == "set")
            return output(
                !console04_developer()
                    ? "refused: [devcon] developer=1 required for journal writes"
                    : "refused: NOT DONE: native AddJournalQuestEntry affects multiple party journals; complete old-state restoration not qualified");
        if (action == "get" && a.size() == 3) {
            const kja_console04::Quest* quest = nullptr;
            for (const auto& row : kja_console04::quests)
                if (!_stricmp(row.tag, a[2].c_str())) quest = &row;
            if (!quest) return output("refused: tag absent from inspected journal catalog");
            int state = 0;
            if (!c.read(369, {s(quest->tag)}, state)) return output("refused: " + std::string(failure));
            return output("native party journal tag=" + std::string(quest->tag), std::to_string(state), "unchanged",
                          std::to_string(state));
        }
        if (action != "list" || a.size() > 4) return output("refused: " + std::string(kja_console04::usage(cmd)));
        const auto filter = a.size() > 2 ? a[2] : std::string();
        int page = 0;
        if (!kja_console04::page_arg(a, 3, page)) return output("refused: page 0..4095");
        std::string rows;
        size_t count = 0;
        for (const auto& quest : kja_console04::quests)
            if (kja_console04::contains(quest.tag, filter)) {
                if (count >= size_t(page) * 12 && count < size_t(page + 1) * 12) {
                    int state = 0;
                    if (!c.read(369, {s(quest.tag)}, state)) return output("refused: " + std::string(failure));
                    rows += " [" + std::string(quest.tag) + "=" + std::to_string(state) + "]";
                }
                ++count;
            }
        return output("catalog tags=" + std::to_string(count) + " page=" + std::to_string(page) + rows +
                          "; states read natively, catalog presence is not an active-quest claim",
                      "n/a", "unchanged", "native journal states");
    }
    if (cmd == "world") {
        if (a.size() != 1) return output("refused: difficulty/time setters unavailable; cheat-used cannot be written");
        int difficulty = 0;
        if (!c.read(513, {}, difficulty)) return output("refused: " + std::string(failure));
        char position[160]{};
        snprintf(position, sizeof(position), "module=%s area=%u position=%.3f,%.3f,%.3f difficulty=%d", c.p.module,
                 c.p.area, c.p.point.x, c.p.point.y, c.p.point.z, difficulty);
        return output(std::string(position) + "; world time and world cheat_used read live values", "n/a", "unchanged",
                      position);
    }
    return output("refused: NOT DONE: command path unqualified; no stock interpreter passthrough");
}
