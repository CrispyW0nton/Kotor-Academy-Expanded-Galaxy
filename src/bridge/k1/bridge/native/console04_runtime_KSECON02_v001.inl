#include "console04_native_KSECON02_v001.inl"

namespace ksecon02 {
using console04_native::i;
using console04_native::o;
using console04_native::s;
namespace native = ksecon02_native;
using kja_ksecon02::irreversible;

struct Pending {
    std::string request;
    uint64_t epoch = 0;
    uint32_t target = 0;
    uintptr_t identity = 0;
};

inline Pending pending;
inline std::set<std::string> acknowledged;

inline bool result(const Console04Context& c, const std::string& op, const std::string& detail,
                   const std::string& prior = "unknown", const std::string& want = "unchanged",
                   const std::string& got = "unavailable") {
    console04_emit(op, prior, want, got, detail + " actor=" + std::to_string(c.target));
    return true;
}

inline bool refusal(const Console04Context& c, const std::string& op) {
    return result(c, op, "refused: " + std::string(console04_native::failure));
}

inline bool report_values(const Console04Context& c, const std::string& op,
                          const std::string& detail, int before, int want, int after) {
    return result(c, op, detail, std::to_string(before), std::to_string(want),
                  after == INT_MIN ? "unavailable" : std::to_string(after));
}

inline bool may_write(const Console04Context& c, const std::string& op) {
    if (console04_developer()) return true;
    result(c, op, "refused: [devcon] developer=1 required");
    return false;
}

inline bool authorize(const Console04Context& c, const std::string& kind,
                      const std::string& request, bool confirm) {
    if (acknowledged.count(kind)) return true;
    const bool same = pending.request == request && pending.epoch == console04_scope_epoch &&
                      pending.target == c.target && pending.identity == c.identity;
    if (confirm && same) {
        pending = {};
        acknowledged.insert(kind);
        return true;
    }
    pending = {request, console04_scope_epoch, c.target, c.identity};
    return false;
}

inline bool confirm_prompt(const Console04Context& c, const std::string& op, int old, int want,
                           const std::string& context = {}) {
    return report_values(c, op, "repeat this request with confirm; " +
                         std::string(irreversible) + context, old, want, old);
}

#include "console04_objects_KSECON02_v001.inl"

namespace extension {
constexpr native::Pin form_reader{0x6afed0, "\x55\x8b\xec\x6a\xff\x68\x91\xc0\x95\x00\x64\xa1\x00\x00\x00\x00"};
constexpr native::Pin form_writer{0x691020, "\x55\x8b\xec\x83\xec\x24\x89\x4d\xdc\x8d\x45\xf8\x50\x8b\x0d\xa8"};
constexpr native::Pin xp_writer{0x6b6bd0, "\x55\x8b\xec\x6a\xff\x68\xa3\xc1\x95\x00\x64\xa1\x00\x00\x00\x00"};
constexpr native::Pin options_getter{0x72fb00, "\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8\x8b\x45\xf8\x8b\x48\x04\x8b"};
constexpr native::Pin difficulty_menu{0x8e11c0, "\x55\x8b\xec\x83\xec\x24\x89\x4d\xdc\x8b\x45\x08\x8b\x48\x50\x89"};
constexpr native::Pin clock_getter{0x5fee60, "\x55\x8b\xec\x83\xec\x14\x56\x89\x4d\xec\x8d\x45\xf8\x50\xff\x15"};
constexpr native::Pin clock_reset{0x5ff000, "\x55\x8b\xec\x83\xec\x08\x56\x8d\x45\xf8\x50\xff\x15\x4c\x61\x98"};
constexpr native::Pin portrait_getter{0x53f000, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\xfc\x66\x8b\x40\x30\x8b\xe5"};
constexpr native::Pin portrait_setter{0x57f320, "\x55\x8b\xec\x6a\xff\x68\x38\x12\x95\x00\x64\xa1\x00\x00\x00\x00"};
constexpr int no_form = 0; // ReadStatsFromGff uses zero for absent CurrentForm.
constexpr int no_request = -1;

inline bool confirm_each(const Console04Context& c, const std::string& request, bool confirm) {
    const bool same = pending.request == request && pending.epoch == console04_scope_epoch &&
                      pending.target == c.target && pending.identity == c.identity;
    pending = confirm && same ? Pending{} :
        Pending{request, console04_scope_epoch, c.target, c.identity};
    return confirm && same;
}

inline bool feat_counter(const Console04Context& c, int row, int daily, int& raw,
                         int expected = no_request, int requested = no_request) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        const auto owner = native::stats(c);
        if (!owner || !native::pinned(native::feat_remaining) || !native::pinned(native::feat_use))
            return ksecon01::owner_unavailable();
        using native::vm::at;
        const auto list = at<uintptr_t>(owner, 0xc);
        const int size = at<int>(owner, 0x10);
        if (size < 0 || size > 65535 || (size && !list)) return ksecon01::owner_unavailable();
        uintptr_t entry = 0;
        for (int index = 0; index < size; ++index) {
            const auto candidate = at<uintptr_t>(list, index * sizeof(uintptr_t));
            if (!candidate) return ksecon01::owner_unavailable();
            if (at<uint16_t>(candidate, 0) != row) continue;
            if (entry) return ksecon01::owner_unavailable();
            entry = candidate;
        }
        if (!entry || daily < 1 || daily > 255) {
            console04_native::fail("only a learned feat with one tracked daily-use record has a writable counter");
            return false;
        }
        raw = at<uint8_t>(entry, 2);
        if (requested != no_request) {
            if (raw != expected || requested < 0 || requested > daily)
                return ksecon01::owner_unavailable();
            at<uint8_t>(entry, 2) = static_cast<uint8_t>(requested);
            raw = at<uint8_t>(entry, 2);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return ksecon01::owner_fault(); }
}

inline bool clear_form(const Console04Context& c, int expected, int& after, bool write) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        if (!native::pinned(form_reader) || !native::pinned(form_writer))
            return ksecon01::owner_unavailable();
        auto& field = native::vm::at<int>(c.identity, 0x1110);
        if (field != expected) return ksecon01::owner_unavailable();
        if (write) field = no_form;
        after = field;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return ksecon01::owner_fault(); }
}


struct HpHistory {
    bool active = false;
    int count = 0;
    int con = 0;
    int base = 0;
    int new_base = 0;
    std::array<uintptr_t, 50> entries{};
    std::array<uint8_t, 50> old_dice{};
    std::array<uint8_t, 50> new_dice{};
};

inline bool hp_history(const Console04Context& c, HpHistory& plan, int level, int current,
                       int delta, bool write = false) {
    constexpr native::Pin getter{0x57e8c0, "\x55\x8b\xec\x81\xec\x94\x00\x00\x00\x56\x57\x89\x8d\x6c\xff\xff"};
    constexpr native::Pin history_at{0x6ad3b0, "\x55\x8b\xec\x83\xec\x0c\x89\x4d\xf4\x8b\x45\xf4\x8b\x48\x6c\x89"};
    __try {
        if (!ksecon01::admitted(c)) return false;
        const auto owner = native::stats(c);
        const auto party = native::party_table();
        if (!owner || !party || !native::pinned(getter) || !native::pinned(history_at))
            return ksecon01::owner_unavailable();
        using native::vm::at;
        if (at<int>(owner, 0x6c) != 1 || at<int>(party, 0x118) != -1)
            return !write;
        plan.active = true;
        if (level < 1 || level > 50 || at<int>(owner, 0x2c) < level ||
            at<int>(c.identity, 0xe0) != current)
            return ksecon01::owner_unavailable();
        const auto get = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint8_t)>(history_at.address);
        const int con = at<int8_t>(owner, 0xf2);
        const int base = at<int>(c.identity, 0xe4);
        if (write) {
            if (plan.count != level || plan.con != con || plan.base != base)
                return ksecon01::owner_unavailable();
            for (int index = 0; index < level; ++index) {
                const auto entry = get(owner, static_cast<uint8_t>(index));
                if (entry != plan.entries[index] || at<uint8_t>(entry, 0x2b) != plan.old_dice[index])
                    return ksecon01::owner_unavailable();
            }
            for (int index = 0; index < level; ++index)
                at<uint8_t>(plan.entries[index], 0x2b) = plan.new_dice[index];
            at<int>(c.identity, 0xe4) = plan.new_base;
            return true;
        }
        plan.count = level;
        plan.con = con;
        plan.base = base;
        int remaining = delta;
        int adjusted_base = base;
        for (int index = level - 1; index >= 0; --index) {
            const auto entry = get(owner, static_cast<uint8_t>(index));
            if (!entry || std::find(plan.entries.begin(), plan.entries.end(), entry) != plan.entries.end())
                return ksecon01::owner_unavailable();
            plan.entries[index] = entry;
            const int die = at<uint8_t>(entry, 0x2b);
            const int contribution = (std::max)(1, con + die);
            const int floor = (std::max)(1, con);
            const int ceiling = (std::max)(1, con + 255);
            const int next = (std::max)(floor, (std::min)(ceiling, contribution + remaining));
            const int new_die = next == contribution ? die : (std::max)(0, next - con);
            plan.old_dice[index] = static_cast<uint8_t>(die);
            plan.new_dice[index] = static_cast<uint8_t>(new_die);
            remaining -= next - contribution;
            adjusted_base += new_die - die;
        }
        if (remaining || base < 1 || base > 30000 || adjusted_base < 1 || adjusted_base > 30000) {
            console04_native::fail("history HP is outside the native byte-roll or base-HP range");
            return false;
        }
        plan.new_base = adjusted_base;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return ksecon01::owner_fault(); }
}

inline bool reduce_xp(const Console04Context& c, int level, int before, int want, bool write) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        const auto owner = native::stats(c);
        const auto rules = native::rules();
        if (!owner || !rules || !native::pinned(xp_writer) || level < 1 || level > 50)
            return ksecon01::owner_unavailable();
        using native::vm::at;
        if (at<uintptr_t>(owner, 0x24) != c.identity || at<int>(owner, 0x68) != before)
            return ksecon01::owner_unavailable();
        const auto floor = at<uint32_t>(rules, 0x38 + (level - 1) * sizeof(uint32_t));
        if (static_cast<uint32_t>(want) < floor) {
            console04_native::fail("requested XP is below the current level's loaded threshold");
            return false;
        }
        if (write) at<int>(owner, 0x68) = want;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return ksecon01::owner_fault(); }
}

inline bool world_option(const Console04Context& c, int& limit, int expected = no_request,
                         int requested = no_request) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        if (!native::pinned(options_getter) || !native::pinned(difficulty_menu))
            return ksecon01::owner_unavailable();
        using native::vm::at;
        const auto rules = native::rules();
        const auto tables = rules ? at<uintptr_t>(rules, 0x130) : 0;
        const auto rows = tables ? at<uintptr_t>(tables, 0x80) : 0;
        if (!rows) return ksecon01::owner_unavailable();
        limit = at<int>(rows, 0x24) - 2;
        if (limit < 0 || limit > 255) return ksecon01::owner_unavailable();
        if (requested == no_request) return true;
        const auto app = at<uintptr_t>(0xa1b4a4, 0);
        const auto client = app ? at<uintptr_t>(app, 4) : 0;
        const auto options = client ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(
            options_getter.address)(client) : 0;
        if (!options || requested < 0 || requested > limit ||
            at<uint8_t>(options, 4) != expected) return ksecon01::owner_unavailable();
        at<uint8_t>(options, 4) = static_cast<uint8_t>(requested);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return ksecon01::owner_fault(); }
}

inline bool elapsed(const Console04Context& c, int& stored, int& elapsed_seconds,
                    int expected = no_request, int requested = no_request) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        const auto party = native::party_table();
        if (!party || !native::pinned(clock_getter) || !native::pinned(clock_reset))
            return ksecon01::owner_unavailable();
        auto& base = native::vm::at<int>(party, 0x1a8);
        const auto get_time = reinterpret_cast<int(__thiscall*)(uintptr_t)>(clock_getter.address);
        if (requested != no_request) {
            if (base != expected) return ksecon01::owner_unavailable();
            reinterpret_cast<void(__cdecl*)()>(clock_reset.address)();
            base = requested;
        }
        stored = base;
        elapsed_seconds = get_time(party);
        return elapsed_seconds >= stored && stored >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return ksecon01::owner_fault(); }
}

inline bool portrait(const Console04Context& c, int& id, int expected = no_request,
                     int requested = no_request) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        using native::vm::at;
        const auto table = at<uintptr_t>(c.identity, 0);
        if (!table || at<uintptr_t>(table, 0xd0) != portrait_getter.address ||
            at<uintptr_t>(table, 0xd4) != portrait_setter.address ||
            !native::pinned(portrait_getter) || !native::pinned(portrait_setter))
            return ksecon01::owner_unavailable();
        const auto get = reinterpret_cast<uint16_t(__thiscall*)(uintptr_t)>(portrait_getter.address);
        id = get(c.identity);
        if (requested != no_request) {
            if (id != expected) return ksecon01::owner_unavailable();
            reinterpret_cast<void(__thiscall*)(uintptr_t, uint16_t)>(portrait_setter.address)(
                c.identity, static_cast<uint16_t>(requested));
            id = get(c.identity);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return ksecon01::owner_fault(); }
}

inline bool feat_edit(Console04Context& c, const std::vector<std::string>& a) {
    constexpr const char* op = "feats uses";
    const auto flags = kja_ksecon02::flags(a);
    int row = 0, want = 0, count = 0, known = 0, daily = 0, spent = 0, display = 0;
    const bool write = flags.count == 4;
    if ((flags.count != 3 && !write) || flags.force || (!write && flags.confirm) ||
        !kja_devcon::integer(a[2], 0, 65534, row) ||
        (write && !kja_devcon::integer(a[3], 0, 255, want)))
        return result(c, op, "refused: feats uses <row> [remaining [confirm]]");
    if (!native::feat_limit(c, count)) return refusal(c, op);
    if (row >= count) return result(c, op, "refused: feat row outside loaded rules");
    if (!native::feat_definition(c, row, daily) || !native::feat_learned(c, row, known) ||
        !native::feat_uses(c, row, display)) return refusal(c, op);
    if (daily < 0) return result(c, op, "refused: invalid loaded feat row");
    if (!known || !daily) {
        if (write) return result(c, op, "refused: a learned limited-use feat is required");
        return report_values(c, op, known ? "untracked feat; engine limit sentinel" : "feat not learned",
                             display, display, display);
    }
    if (!feat_counter(c, row, daily, spent)) return refusal(c, op);
    const auto context = " row=" + std::to_string(row) + " daily=" + std::to_string(daily);
    const int before = daily - spent;
    if (!write) return report_values(c, op, "raw remaining" + context +
                           " display=" + std::to_string(display), before, before, before);
    if (!may_write(c, op)) return true;
    if (want > daily) return report_values(c, op, "refused: exceeds daily use limit" + context,
                                           before, want, before);
    if (before == want) return report_values(c, op, "unchanged" + context, before, want, before);
    if (!confirm_each(c, std::string(op) + context + "/" + std::to_string(spent) + "/" +
                      std::to_string(want), flags.confirm))
        return confirm_prompt(c, op, before, want, context);
    int after = INT_MIN;
    console04_undo.erase("feats");
    const bool wrote = feat_counter(c, row, daily, after, spent, daily - want);
    if (wrote) after = daily - after;
    const bool ok = wrote && native::feat_uses(c, row, display) &&
                    after == want && display == (std::min)(want, 100);
    return report_values(c, op, std::string(ok ? "KSECON03 VERIFIED; " : "KSECON03 UNCONFIRMED; ") +
                         irreversible + context, before, want, wrote ? after : INT_MIN);
}

inline bool world(Console04Context& c, const std::vector<std::string>& a) {
    const auto field = kja_devcon::lower(a[1]);
    if (field != "difficulty" && field != "time") return false;
    if (field == "time" && a.size() == 2) return false;
    const auto op = "world " + field;
    const auto flags = kja_ksecon02::flags(a);
    int before = 0, want = 0, after = INT_MIN, basis = 0, readback_basis = 0;
    const bool difficulty = field == "difficulty";
    if (difficulty && a.size() == 2) {
        if (!c.read(513, {}, before) || !world_option(c, basis)) return refusal(c, op);
        return report_values(c, op, "loaded difficulty max=" + std::to_string(basis),
                             before, before, before);
    }
    if (flags.count != 3 || flags.force ||
        !kja_devcon::integer(a[2], 0, difficulty ? 255 : 999999999, want))
        return result(c, op, "refused: " + op + " <value> [confirm]");
    if (!may_write(c, op)) return true;
    if (difficulty) {
        if (!c.read(513, {}, before) || !world_option(c, basis)) return refusal(c, op);
        if (want > basis) return report_values(c, op, "refused: exceeds loaded options range",
                                               before, want, before);
        if (before == want) return report_values(c, op, "unchanged", before, want, before);
    } else if (!elapsed(c, basis, before)) {
        return refusal(c, op);
    }
    // Elapsed seconds advance between commands. Confirm against the stable stored base.
    const auto key = op + "/" + std::to_string(difficulty ? before : basis) + "/" + std::to_string(want);
    if (!confirm_each(c, key, flags.confirm)) return confirm_prompt(c, op, before, want);
    const bool ok = difficulty ?
        world_option(c, basis, before, want) && c.read(513, {}, after) && after == want :
        elapsed(c, readback_basis, after, basis, want) &&
            readback_basis == want && after >= want && after - want <= 1;
    return report_values(c, op, std::string(ok ? "KSECON03 VERIFIED; " : "KSECON03 UNCONFIRMED; ") +
                         irreversible, before, want, after);
}


constexpr native::Pin soundset_apply{0x765940, "\x55\x8b\xec\x6a\xff\x68\x6b\x4a\x96\x00\x64\xa1\x00\x00\x00\x00"};
constexpr native::Pin soundset_manager{0x73fc10, "\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8\x8b\x45\xf8\x8b\x48\x04\x8b"};
constexpr native::Pin soundset_row{0x85f460, "\x55\x8b\xec\x83\xec\x18\xa1\x20\x1f\xa1\x00\x33\xc5\x89\x45\xfc"};
constexpr native::Pin client_id{0x73fec0, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x08\x50\x8b\x4d\xfc\x8b\x49"};
constexpr native::Pin client_creature{0x73f550, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x08\x50\x8b\x4d\xfc\x8b\x49"};

inline bool soundset(const Console04Context& c, int& server_id, int requested = no_request,
                     int expected = no_request, bool write = false) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        if (!native::pinned(form_reader) || !native::pinned(soundset_apply) ||
            !native::pinned(soundset_manager) || !native::pinned(soundset_row) ||
            !native::pinned(client_id) || !native::pinned(client_creature))
            return ksecon01::owner_unavailable();
        using native::vm::at;
        auto& server_value = at<uint16_t>(c.identity, 0x10ec);
        server_id = server_value;
        if (requested == no_request) return true;
        const auto app = at<uintptr_t>(0xa1b4a4, 0);
        const auto client = app ? at<uintptr_t>(app, 4) : 0;
        if (!client || server_value != expected) return ksecon01::owner_unavailable();
        const auto id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t, uint32_t)>(
            client_id.address)(client, c.target);
        const auto live = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(
            client_creature.address)(client, id);
        if (!id || id == native::vm::invalid_object || !live || at<uint32_t>(live, 4) != id ||
            at<uint16_t>(live, 0x314) != expected) {
            console04_native::fail("server and client soundset owners do not agree");
            return false;
        }
        if (requested != 65535) {
            const auto list = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(
                soundset_manager.address)(client);
            const auto refs = list ? at<uintptr_t>(list, 4) : 0;
            if (!refs || requested < 0 || requested >= at<uint16_t>(list, 0))
                return ksecon01::owner_unavailable();
            char resref[17]{};
            memcpy(resref, reinterpret_cast<const void*>(refs + requested * 16), 16);
            if (!resref[0] || !devcon_native::resource(resref, 2060)) {
                console04_native::fail("loaded soundset row has no effective SSF resource");
                return false;
            }
        }
        if (!write) return true;
        reinterpret_cast<void(__thiscall*)(uintptr_t, uint16_t)>(soundset_apply.address)(
            live, static_cast<uint16_t>(requested));
        if (at<uint16_t>(live, 0x314) != requested ||
            (at<uintptr_t>(live, 0x384) != 0) != (requested != 65535)) {
            console04_native::fail("client audio refresh did not retain the requested soundset");
            return false;
        }
        server_value = static_cast<uint16_t>(requested);
        server_id = server_value;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return ksecon01::owner_fault(); }
}

inline bool soundset_command(Console04Context& c, const std::vector<std::string>& a) {
    constexpr const char* op = "identity soundset";
    const auto flags = kja_ksecon02::flags(a);
    int before = 0, want = 0, after = INT_MIN;
    if (a.size() == 2) {
        if (!soundset(c, before)) return refusal(c, op);
        return report_values(c, op, "native soundset row (65535 = none)", before, before, before);
    }
    if (flags.count != 3 || flags.force)
        return result(c, op, "refused: identity soundset <row|none> [confirm]");
    if (kja_devcon::lower(a[2]) == "none") want = 65535;
    else if (!kja_devcon::integer(a[2], 0, 65534, want))
        return result(c, op, "refused: identity soundset <row|none> [confirm]");
    if (!may_write(c, op)) return true;
    if (!soundset(c, before)) return refusal(c, op);
    if (before == want) return report_values(c, op, "unchanged", before, want, before);
    if (!soundset(c, after, want, before)) return refusal(c, op);
    if (!confirm_each(c, std::string(op) + "/" + std::to_string(before) + "/" +
                      std::to_string(want), flags.confirm))
        return confirm_prompt(c, op, before, want);
    const bool ok = soundset(c, after, want, before, true) && after == want;
    return report_values(c, op, std::string(ok ? "KSECON03 VERIFIED soundset; " :
                         "KSECON03 UNCONFIRMED; ") + irreversible, before, want, after);
}


constexpr native::Pin name_language{0x51c240, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x08\x50\x8b\x4d\xfc\x8b\x49"};
constexpr native::Pin add_localized_name{0x735440, "\x55\x8b\xec\x6a\xff\x68\x48\x04\x95\x00\x64\xa1\x00\x00\x00\x00"};
constexpr native::Pin set_client_name{0x7710b0, "\x55\x8b\xec\x6a\xff\x68\xb0\x4e\x96\x00\x64\xa1\x00\x00\x00\x00"};
constexpr native::Pin stats_writer{0x6b3d10, "\x55\x8b\xec\x6a\xff\x68\xf8\xc0\x95\x00\x64\xa1\x00\x00\x00\x00"};
constexpr native::Pin gender_getter{0x688ac0, "\x55\x8b\xec\x83\xec\x20\x89\x4d\xe4\xc7\x45\xf8\xff\xff\xff\xff"};

inline bool rename(const Console04Context& c, const char* first, const char* last, bool write) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        const auto owner = native::stats(c);
        const auto server = kja_vert_native::server();
        if (!owner || !server ||
            !native::pinned(name_language) || !native::pinned(add_localized_name) ||
            !native::pinned(set_client_name) || !native::pinned(stats_writer) ||
            !native::pinned(client_id) || !native::pinned(client_creature))
            return ksecon01::owner_unavailable();
        using native::vm::at;
        const int language = reinterpret_cast<int(__thiscall*)(uintptr_t, uint32_t)>(
            name_language.address)(server, 0xffffffffu);
        if (language != 0) {
            console04_native::fail("this name setter requires the admitted English server locale");
            return false;
        }
        const auto app = at<uintptr_t>(0xa1b4a4, 0);
        const auto client = app ? at<uintptr_t>(app, 4) : 0;
        if (!client || at<uintptr_t>(owner, 0x24) != c.identity) return ksecon01::owner_unavailable();
        const auto id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t, uint32_t)>(
            client_id.address)(client, c.target);
        const auto live = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(
            client_creature.address)(client, id);
        if (!id || id == native::vm::invalid_object || !live || at<uint32_t>(live, 4) != id)
            return ksecon01::owner_unavailable();
        if (!write) return true;
        const native::vm::ExoStr first_name{const_cast<char*>(first), static_cast<uint32_t>(strlen(first))};
        const native::vm::ExoStr last_name{const_cast<char*>(last), static_cast<uint32_t>(strlen(last))};
        const auto localized = reinterpret_cast<int(__thiscall*)(
            uintptr_t, int, const native::vm::ExoStr*, uint8_t)>(add_localized_name.address);
        if (!localized(owner + 0x34, language, &first_name, 0) ||
            !localized(owner + 0x3c, language, &last_name, 0)) {
            console04_native::fail("native localized-name edit was only partially applied");
            return false;
        }
        reinterpret_cast<void(__thiscall*)(uintptr_t, const native::vm::ExoStr*, const native::vm::ExoStr*)>(
            set_client_name.address)(live, &first_name, &last_name);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return ksecon01::owner_fault(); }
}

inline bool valid_name(const std::string& name) {
    if (name.empty() || name.size() > 48 || name.front() == ' ' || name.back() == ' ') return false;
    for (const unsigned char ch : name)
        if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
              (ch >= '0' && ch <= '9') || ch == '\'' || ch == '-' || ch == ' ')) return false;
    return true;
}

inline bool name_command(Console04Context& c, const std::vector<std::string>& a) {
    constexpr const char* op = "identity name";
    const auto flags = kja_ksecon02::flags(a);
    if (flags.count == 2 && !flags.force && !flags.confirm) return false;
    if ((flags.count != 3 && flags.count != 4) || flags.force ||
        !valid_name(a[2]) || (flags.count == 4 && !valid_name(a[3])))
        return result(c, op, "refused: identity name <first> [last] [confirm] (quote multiword names)");
    if (!may_write(c, op)) return true;
    const auto& first = a[2];
    const auto last = flags.count == 4 ? a[3] : std::string();
    const auto want = last.empty() ? first : first + " " + last;
    std::string before, after;
    if (!c.text(253, {o(c.target)}, before) || !rename(c, first.c_str(), last.c_str(), false))
        return refusal(c, op);
    const auto key = std::string(op) + "/" + before + "/" + first + "/" + last;
    if (!confirm_each(c, key, flags.confirm))
        return result(c, op, "repeat this request with confirm; " + std::string(irreversible),
                      before, want, before);
    const bool wrote = rename(c, first.c_str(), last.c_str(), true);
    const bool read = c.text(253, {o(c.target)}, after);
    return result(c, op, std::string(wrote && read && after == want ? "KSECON03 VERIFIED name; " :
                  "KSECON03 UNCONFIRMED; ") + irreversible, before, want, read ? after : "unavailable");
}

inline bool gender(const Console04Context& c, int before, int want) {
    __try {
        if (!ksecon01::admitted(c)) return false;
        const auto owner = native::stats(c);
        if (!owner || !native::pinned(form_reader) ||
            !native::pinned(stats_writer) || !native::pinned(gender_getter))
            return ksecon01::owner_unavailable();
        auto& value = native::vm::at<uint8_t>(owner, 0x64);
        if (value != before) return ksecon01::owner_unavailable();
        value = static_cast<uint8_t>(want);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return ksecon01::owner_fault(); }
}

inline bool gender_command(Console04Context& c, const std::vector<std::string>& a) {
    constexpr const char* op = "identity gender";
    const auto flags = kja_ksecon02::flags(a);
    if (flags.count == 2 && !flags.force && !flags.confirm) return false;
    int before = 0, want = 0, after = INT_MIN;
    if (flags.count != 3 || flags.force || !kja_devcon::integer(a[2], 0, 4, want))
        return result(c, op, "refused: identity gender <0..4> [confirm]");
    if (!may_write(c, op)) return true;
    if (!c.read(358, {o(c.target)}, before) || before < 0 || before > 4) return refusal(c, op);
    if (before == want) return report_values(c, op, "unchanged", before, want, before);
    if (!confirm_each(c, std::string(op) + "/" + std::to_string(before) + "/" +
                      std::to_string(want), flags.confirm))
        return confirm_prompt(c, op, before, want, " (updates the saved gender value)");
    const bool ok = gender(c, before, want) && c.read(358, {o(c.target)}, after) && after == want;
    return report_values(c, op, std::string(ok ? "KSECON03 VERIFIED server gender; " :
                         "KSECON03 UNCONFIRMED; ") + irreversible, before, want, after);
}

inline bool identity(Console04Context& c, const std::vector<std::string>& a) {
    if (kja_devcon::lower(a[1]) == "name") return name_command(c, a);
    if (kja_devcon::lower(a[1]) == "gender") return gender_command(c, a);
    if (kja_devcon::lower(a[1]) == "soundset") return soundset_command(c, a);
    if (kja_devcon::lower(a[1]) != "portrait") return false;
    constexpr const char* op = "identity portrait";
    const auto flags = kja_ksecon02::flags(a);
    int before = 0, want = 0, after = INT_MIN;
    if (a.size() == 2) {
        if (!portrait(c, before)) return refusal(c, op);
        return report_values(c, op, "native portrait row", before, before, before);
    }
    if (flags.count != 3 || flags.force || !kja_devcon::integer(a[2], 0, 65533, want))
        return result(c, op, "refused: identity portrait <loaded row> [confirm]");
    if (!may_write(c, op)) return true;
    char label[256]{};
    if (!console04_native::cell(0x40, want, "BaseResRef", label) ||
        !kja_devcon::resref(label))
        return result(c, op, "refused: loaded portrait has no valid BaseResRef");
    if (!portrait(c, before)) return refusal(c, op);
    if (before == want) return report_values(c, op, "unchanged", before, want, before);
    if (!confirm_each(c, std::string(op) + "/" + std::to_string(before) + "/" +
                      std::to_string(want) + "/" + label, flags.confirm))
        return confirm_prompt(c, op, before, want);
    const bool ok = portrait(c, after, before, want) && after == want;
    return report_values(c, op, std::string(ok ? "KSECON03 VERIFIED server portrait; " :
                         "KSECON03 UNCONFIRMED; ") + irreversible, before, want, after);
}

} // namespace extension


namespace extension {
enum class ItemChange { remove, equip, unequip };

struct ItemOperation {
    bool pending = false;
    ItemChange change = ItemChange::remove;
    uint64_t epoch = 0;
    uint32_t actor = 0, item = 0;
    uintptr_t actor_identity = 0, item_identity = 0;
    int slot = -1;
    uint64_t since = 0;
    std::array<uint32_t, 20> equipment{};
    std::array<uintptr_t, 20> equipment_identities{};
};

inline ItemOperation item_operation;

inline bool item_scope(const Console04Context& c) {
    return item_operation.pending && item_operation.epoch == console04_scope_epoch &&
           item_operation.actor == c.target && item_operation.actor_identity == c.identity;
}

inline bool queued_item(Console04Context& c, const std::vector<std::string>& a,
                        const std::string& cmd) {
    const auto verb = kja_devcon::lower(a[1]);
    const bool checking = verb == "check";
    const bool equip = cmd == "equipment" && verb == "equip";
    const bool unequip = cmd == "equipment" && verb == "unequip";
    const bool remove = cmd == "inventory" && verb == "remove";
    if (!checking && !equip && !unequip && !remove) return false;
    const auto op = cmd + " " + verb;
    const auto invalid = native::vm::invalid_object;
    if (item_operation.pending && item_operation.epoch != console04_scope_epoch)
        item_operation = {};
    if (checking) {
        if (a.size() != 2) return result(c, op, "refused: " + op);
        if (!item_scope(c) || ((item_operation.change == ItemChange::remove) != (cmd == "inventory")))
            return result(c, op, "no pending item operation for this actor and command");
        const auto& q = item_operation;
        uint32_t visible = invalid;
        const auto live = console04_native::item_identity(q.item);
        std::map<uint32_t, int> inventory_now;
        if (!inventory_snapshot(c, inventory_now)) return refusal(c, op);
        if (q.change != ItemChange::remove && !c.object(155, {i(q.slot), o(c.target)}, visible))
            return refusal(c, op);
        bool complete = false, preserved = true;
        if (q.change == ItemChange::remove) {
            complete = !live && !inventory_now.count(q.item);
        } else if (q.change == ItemChange::unequip) {
            // A merged stack may change IDs. Without a retained ID, report separately.
            complete = visible == invalid;
            preserved = inventory_now.count(q.item) &&
                        console04_item_owned(c, q.item, q.item_identity);
        } else {
            complete = visible == q.item && live == q.item_identity &&
                       console04_item_owned(c, q.item, q.item_identity);
            if (complete) {
                for (int slot = 0; slot < 20; ++slot) {
                    const auto old = q.equipment[slot];
                    if (old == invalid || old == q.item) continue;
                    uint32_t now = invalid;
                    if (!c.object(155, {i(slot), o(c.target)}, now)) return refusal(c, op);
                    if (now != old && (!inventory_now.count(old) ||
                        !console04_item_owned(c, old, q.equipment_identities[slot])))
                        preserved = false;
                }
            }
        }
        const auto key = " item=" + std::to_string(q.item) + " slot=" + std::to_string(q.slot);
        if (!complete) {
            const auto detail = GetTickCount64() - q.since >= 10000 ?
                "KSECON03 UNCONFIRMED after 10s; load a save before repeating" : "KSECON03 PENDING";
            return result(c, op, std::string(detail) + key + " " + irreversible,
                          "queued", "native completion", "unconfirmed");
        }
        item_operation = {};
        return result(c, op, std::string(preserved ? "KSECON03 VERIFIED" :
                      "KSECON03 PARTIAL: affected item ID was not retained in inventory") +
                      key + " " + irreversible, "queued", "native completion",
                      preserved ? "verified" : "slot verified; inventory ownership unconfirmed");
    }

    const auto flags = kja_ksecon02::flags(a);
    int id = 0, slot = -1;
    if (flags.count != (equip ? 4u : 3u) || flags.force ||
        !(unequip ? kja_devcon::integer(a[2], 0, 19, slot) :
                    kja_devcon::integer(a[2], 1, 0x7effffff, id)) ||
        (equip && !kja_devcon::integer(a[3], 0, 19, slot)))
        return result(c, op, "refused: inventory remove <item> | equipment equip <item> <slot> | "
                             "equipment unequip <slot>; append confirm on repeat");
    if (!may_write(c, op)) return true;
    if (item_operation.pending)
        return result(c, op, "refused: finish the pending item operation before starting another");
    ItemOperation request{};
    request.change = remove ? ItemChange::remove : equip ? ItemChange::equip : ItemChange::unequip;
    request.slot = slot;
    for (int index = 0; index < 20; ++index) {
        if (!c.object(155, {i(index), o(c.target)}, request.equipment[index])) return refusal(c, op);
        const auto item = request.equipment[index];
        if (item == invalid) continue;
        request.equipment_identities[index] = console04_native::item_identity(item);
        if (!request.equipment_identities[index]) return refusal(c, op);
    }
    request.item = unequip ? request.equipment[slot] : static_cast<uint32_t>(id);
    if (request.item == invalid) return result(c, op, "unchanged: slot is empty");
    if (equip && request.equipment[slot] == request.item)
        return result(c, op, "unchanged: item is already in the requested slot");
    request.item_identity = console04_native::item_identity(request.item);
    if (!request.item_identity || !console04_item_owned(c, request.item, request.item_identity))
        return refusal(c, op);
    if (!unequip) {
        std::map<uint32_t, int> carried;
        if (!inventory_snapshot(c, carried)) return refusal(c, op);
        if (!carried.count(request.item) ||
            std::find(request.equipment.begin(), request.equipment.end(), request.item) !=
                request.equipment.end())
            return result(c, op, "refused: a carried, unequipped item is required");
    }
    int plot = 0, stack = 0;
    if (!c.read(138, {o(request.item)}, stack)) return refusal(c, op);
    if (remove && (!c.read(455, {o(request.item)}, plot) || plot))
        return result(c, op, "refused: plot item or plot flag unavailable");
    const int handler = remove ? 241 : equip ? 32 : 33;
    if (!console04_native::handler(c.vm, handler)) return refusal(c, op);
    auto key = op + "/" + std::to_string(request.item) + "/" + std::to_string(request.item_identity) +
               "/" + std::to_string(stack) + "/" + std::to_string(slot);
    for (int index = 0; index < 20; ++index)
        key += "/" + std::to_string(request.equipment[index]) + ":" +
               std::to_string(request.equipment_identities[index]);
    if (!confirm_each(c, key, flags.confirm))
        return result(c, op, "repeat this request with confirm; " + std::string(irreversible),
                      std::to_string(request.item), verb, "unchanged");
    request.pending = true;
    request.epoch = console04_scope_epoch;
    request.actor = c.target;
    request.actor_identity = c.identity;
    request.since = GetTickCount64();
    item_operation = request;
    console04_undo.erase("inventory");
    const bool sent = equip ? c.write(handler, {o(request.item), i(slot), i(1)}) :
                      unequip ? c.write(handler, {o(request.item), i(1)}) :
                                c.write(handler, {o(request.item)});
    return result(c, op, std::string(sent ? "KSECON03 PENDING; use " :
                  "KSECON03 UNCONFIRMED dispatch; use ") + cmd + " check; " + irreversible,
                  std::to_string(request.item), verb, "awaiting native readback");
}

inline bool leader(Console04Context& c, const std::vector<std::string>& a) {
    constexpr const char* op = "party leader";
    const auto flags = kja_ksecon02::flags(a);
    if (a.size() == 2)
        return result(c, op, "controlled actor", "n/a", "unchanged", std::to_string(c.p.actor));
    const bool pc = flags.count == 3 && kja_devcon::lower(a[2]) == "pc";
    int slot = -1;
    if (flags.count != 3 || !flags.force || (!pc && !kja_devcon::integer(a[2], 0, 11, slot)))
        return result(c, op, "refused: party leader <0..11|pc> force [confirm]");
    if (!may_write(c, op)) return true;
    if (item_operation.pending && item_operation.epoch == console04_scope_epoch)
        return result(c, op, "refused: finish the pending item operation before changing leader");
    uint32_t subject = 0;
    int active = 0, hp = 0, current_hp = 0;
    if (pc ? !c.object(548, {}, subject) :
            (!c.read(699, {i(slot)}, active) || !active ||
             !console04_native::npc_object(c.p, slot, subject)))
        return result(c, op, "refused: validated active party target required");
    const auto incarnation = console01_native::identity(subject);
    if (!incarnation || !c.read(49, {o(subject)}, hp) || hp < 1 ||
        !c.read(49, {o(c.p.actor)}, current_hp) || current_hp < 1)
        return result(c, op, "refused: both characters must be live and standing");
    if (subject == c.p.actor)
        return result(c, op, "unchanged: already controlled", std::to_string(subject),
                      std::to_string(subject), std::to_string(subject));
    if (!console04_native::handler(c.vm, 13)) return refusal(c, op);
    const auto key = std::string(op) + "/" + std::to_string(c.p.actor) + "/" + std::to_string(slot) +
                     "/" + std::to_string(subject) + "/" + std::to_string(incarnation);
    if (!confirm_each(c, key, flags.confirm))
        return confirm_prompt(c, op, static_cast<int>(c.p.actor), static_cast<int>(subject));
    int accepted = 0;
    const bool called = c.read(13, {i(slot)}, accepted);
    devcon_native::Position now{};
    const bool observed = devcon_native::position(now);
    const bool ok = called && accepted == 1 && observed && now.actor == subject &&
                    now.area == c.p.area && console01_native::identity(subject) == incarnation;
    return result(c, op, std::string(ok ? "KSECON03 VERIFIED; " : "KSECON03 UNCONFIRMED; ") +
                  irreversible, std::to_string(c.p.actor), std::to_string(subject),
                  observed ? std::to_string(now.actor) : "unavailable");
}

} // namespace extension


inline bool learn_feat(Console04Context& c, int row, int want, int& after) {
    const bool wrote = want ? c.write(786, {i(row), o(c.target)}) :
                              ksecon01::remove_acquired(c, true, row);
    return wrote && native::feat_learned(c, row, after);
}

inline bool feats(Console04Context& c, const std::vector<std::string>& a) {
    const auto verb = kja_devcon::lower(a[1]);
    if (verb == "uses") return extension::feat_edit(c, a);
    if (verb != "add" && verb != "remove" && verb != "uses" && verb != "all") return false;
    const auto op = "feats " + verb;
    const auto flags = kja_ksecon02::flags(a);
    const bool all = verb == "all";
    int row = -1, count = 0;
    if (flags.count != (all ? 2u : 3u) ||
        (!all && (!kja_devcon::integer(a[2], 0, 65534, row) || flags.confirm)))
        return result(c, op, "refused: feats add/remove <row> force | feats all force [confirm]");
    if (!may_write(c, op)) return true;
    if (!native::feat_limit(c, count)) return refusal(c, op);
    if (all) {
        if (!flags.force) return result(c, op, "refused: force required for progression/plot-sensitive grants");
        if (!console04_native::handler(c.vm, 786)) return refusal(c, op);
        std::vector<int> missing;
        int total = 0;
        for (int id = 0; id < count; ++id) {
            int daily = -1, before = 0;
            if (!native::feat_definition(c, id, daily)) return refusal(c, op);
            if (daily < 0) continue;
            ++total;
            if (!native::feat_learned(c, id, before)) return refusal(c, op);
            if (!before) missing.push_back(id);
        }
        const int before = total - static_cast<int>(missing.size());
        if (missing.empty()) return report_values(c, op, "unchanged", before, total, before);
        auto request = op + " " + std::to_string(total);
        for (const auto id : missing) request += " " + std::to_string(id);
        if (!authorize(c, op, request, flags.confirm)) return confirm_prompt(c, op, before, total);
        console04_undo.erase("feats");
        int applied = before;
        for (const int id : missing) {
            int after = INT_MIN;
            if (!learn_feat(c, id, 1, after) || after != 1)
                return report_values(c, op, "partial: stopped at row=" + std::to_string(id) +
                                     " " + irreversible, before, total,
                                     after == INT_MIN ? INT_MIN : applied);
            ++applied;
        }
        return report_values(c, op, "native verified forced grants; " + std::string(irreversible),
                             before, total, applied);
    }
    int daily = -1, known = 0, remaining = 0;
    const auto target = " row=" + std::to_string(row);
    if (row >= count) return result(c, op, "refused: row outside the loaded feat table" + target);
    if (!native::feat_definition(c, row, daily)) return refusal(c, op);
    if (daily < 0) return result(c, op, "refused: engine marks the loaded row invalid" + target);
    if (!native::feat_learned(c, row, known) ||
        (known && daily && !extension::feat_counter(c, row, daily, remaining)))
        return refusal(c, op);
    const int want = verb == "add";
    if (known == want) return report_values(c, op, "unchanged" + target, known, want, known);
    if (!flags.force)
        return report_values(c, op, "refused: force required for plot/progression edits" + target,
                             known, want, known);
    if ((known && daily && remaining > daily) ||
        !native::reversal_uses_ready(c) || !console04_native::handler(c.vm, 786) ||
        !ksecon01::removal_ready(c, true))
        return result(c, op, "refused: native feat use or reversal owner unavailable" + target);
    int after = INT_MIN, new_uses = 0;
    console04_undo.erase("feats");
    if (!learn_feat(c, row, want, after) || after != want ||
        (want && daily && (!extension::feat_counter(c, row, daily, new_uses) || new_uses != 0)))
        return report_values(c, op, "unconfirmed: native feat or uses mismatch" + target,
                             known, want, after);
    auto record = console04_record(c, "feats", row, known, want);
    record.type = daily;
    record.old_aux = remaining;
    record.new_aux = new_uses;
    console04_undo["feats"] = record;
    return report_values(c, op, "native verified forced edit; undo feats" + target +
                         (want && daily ? " remaining=" + std::to_string(daily - new_uses) : ""),
                         known, want, after);
}

inline bool live_spell_row(int id, bool form) {
    char type[256]{};
    return console04_native::cell(0xf8, id, "usertype", type) &&
           !strcmp(type, form ? "6" : "1");
}


inline bool form_none(Console04Context& c, const std::vector<std::string>& a) {
    constexpr const char* op = "powers forms clear";
    const auto flags = kja_ksecon02::flags(a);
    if (flags.count != 3 || flags.force)
        return result(c, op, "refused: powers forms clear [confirm]");
    if (!may_write(c, op)) return true;
    int before = 0, after = INT_MIN;
    if (!native::current_form(c, before) || !extension::clear_form(c, before, after, false))
        return refusal(c, op);
    if (before == extension::no_form)
        return report_values(c, op, "unchanged: no form", before, before, before);
    if (!extension::confirm_each(c, std::string(op) + "/" + std::to_string(before), flags.confirm))
        return confirm_prompt(c, op, before, extension::no_form);
    console04_undo.erase("powers");
    const bool ok = extension::clear_form(c, before, after, true) &&
                    native::current_form(c, after) && after == extension::no_form;
    return report_values(c, op, std::string(ok ? "KSECON03 VERIFIED server form; " :
                         "KSECON03 UNCONFIRMED; ") + irreversible, before, extension::no_form, after);
}


inline bool powers(Console04Context& c, const std::vector<std::string>& a) {
    const bool form = kja_devcon::lower(a[1]) == "forms";
    const size_t verb_at = form ? 2u : 1u;
    if (a.size() <= verb_at) return false;
    const auto verb = kja_devcon::lower(a[verb_at]);
    if (form && verb == "clear") return form_none(c, a);
    if (verb != "add" && verb != "remove" && !(form && verb == "switch")) return false;
    const auto op = form ? "powers forms " + verb : "powers " + verb;
    const bool switching = verb == "switch";
    const auto flags = kja_ksecon02::flags(a);
    int row = -1, position = 0;
    if (flags.count != verb_at + (switching ? 2u : 4u) ||
        !kja_devcon::integer(a[verb_at + 1], 0, 65534, row) ||
        (!switching && (kja_devcon::lower(a[verb_at + 2]) != "class" ||
                        !kja_devcon::integer(a[verb_at + 3], 1, 2, position))) ||
        (switching ? flags.force : flags.confirm && !(form && verb == "remove")))
        return result(c, op, "refused: use a live row ID and, for add/remove, class <1|2> force");
    if (!may_write(c, op)) return true;
    if (!live_spell_row(row, form))
        return result(c, op, "refused: loaded spells.2da has no row of this type");
    int count = 0, before = 0, after = INT_MIN, active = 0;
    if (!native::class_count(c, count) || !native::current_form(c, active)) return refusal(c, op);
    if (switching) {
        bool learned = false;
        for (int slot = 0; slot < count; ++slot) {
            if (!native::spell(c, slot, row, before)) return refusal(c, op);
            learned |= before != 0;
        }
        if (!learned) return result(c, op, "refused: form must already be learned");
        if (active == row) return report_values(c, op, "unchanged", active, row, active);
        if (!console04_native::handler(c.vm, 859)) return refusal(c, op);
        if (!authorize(c, op, op + " " + std::to_string(active) + " " + std::to_string(row),
                       flags.confirm))
            return confirm_prompt(c, op, active, row);
        const bool ok = c.write(859, {o(c.target), i(row)}) && native::current_form(c, after);
        return report_values(c, op, std::string(ok && after == row ? "native form row verified; " :
                              "unconfirmed: native form row mismatch; ") + irreversible,
                             active, row, after);
    }
    const int want = verb == "add";
    int id = -1;
    if (position > count) return result(c, op, "refused: class position absent from actor");
    if (!c.read(341, {i(position), o(c.target)}, id) || id < 0 || id >= 255 ||
        !native::spell(c, position - 1, row, before))
        return refusal(c, op);
    const auto field = " row=" + std::to_string(row) + " class_position=" +
                       std::to_string(position) + " class_id=" + std::to_string(id);
    if (before == want) return report_values(c, op, "unchanged" + field, before, want, before);
    if (!flags.force) return report_values(c, op, "refused: force required" + field, before, want, before);
    if (!want && active == row) {
        int cleared = INT_MIN;
        if (!ksecon01::removal_ready(c, false) ||
            !extension::clear_form(c, active, cleared, false)) return refusal(c, op);
        const auto key = op + field + "/active=" + std::to_string(active) + "/" + std::to_string(before);
        if (!extension::confirm_each(c, key, flags.confirm))
            return confirm_prompt(c, op, before, want, field + " (also clears the active form)");
        console04_undo.erase("powers");
        const bool ok = extension::clear_form(c, active, cleared, true) &&
                        cleared == extension::no_form &&
                        native::spell(c, position - 1, row, after, 0) && after == 0;
        return report_values(c, op, std::string(ok ? "KSECON03 VERIFIED; " : "KSECON03 UNCONFIRMED; ") +
                             irreversible + field + " active_form=" + std::to_string(cleared),
                             before, want, after);
    }
    if (flags.confirm)
        return report_values(c, op, "refused: confirmation no longer matches an active form",
                             before, want, before);
    console04_undo.erase("powers");
    if (!native::spell(c, position - 1, row, after, want) || after != want)
        return report_values(c, op, "unconfirmed: native class owner rejected the edit" + field,
                             before, want, after);
    auto record = console04_record(c, "powers", row, before, want);
    record.type = position;
    record.old_aux = id;
    record.new_aux = form;
    console04_undo["powers"] = record;
    return report_values(c, op, "native verified forced edit; undo powers" + field, before, want, after);
}

inline bool fp_lease() {
    return console03_lease.fp.on || console03_lease.heal.on ||
           console03_lease.bonus || console03_lease.restore;
}

inline bool adjust_fp(Console04Context& c, int before, int want, int& after) {
    if (before != want) {
        int ignored = 0;
        const int slot = want > before ? 373 : 372;
        if (!console03_call(c.vm, c.p, c.target, c.identity, slot,
                            console03_native::Shape::effect, abs(want - before), ignored)) {
            console04_native::fail(console03_native::failure);
            return false;
        }
    }
    return c.read(55, {o(c.target)}, after);
}

inline bool set_max_hp(Console04Context& c, int base, int hp, int& max_out, int& hp_out) {
    if (!c.write(758, {o(c.target), i(base)})) return false;
    if (base != hp && !ksecon01::current_hp(c, base, &hp)) return false;
    return c.read(50, {o(c.target)}, max_out) && c.read(49, {o(c.target)}, hp_out);
}


inline bool maxhp_history(Console04Context& c, const std::vector<std::string>& a) {
    constexpr const char* op = "vitals maxhp";
    const auto flags = kja_ksecon02::flags(a);
    int want = 0, before = 0, current = 0, level = 0, after = INT_MIN, hp_after = INT_MIN;
    if (flags.count != 3 || flags.force || !kja_devcon::integer(a[2], 1, 30000, want)) return false;
    if (!may_write(c, op)) return true;
    if (fp_lease()) return result(c, op, "refused: release CONSOLE03 refill/bonus leases first");
    if (!c.read(50, {o(c.target)}, before) || !c.read(49, {o(c.target)}, current) ||
        !c.read(166, {o(c.target)}, level)) return refusal(c, op);
    extension::HpHistory plan{};
    if (!extension::hp_history(c, plan, level, current, want - before)) return refusal(c, op);
    if (!plan.active) {
        if (!flags.confirm) return false;
        return result(c, op, "refused: confirmation no longer matches a history edit");
    }
    if (before == want) return report_values(c, op, "unchanged", before, want, before);
    if (current < 1 || current > before || before > 30000 || !ksecon01::current_hp(c, current, nullptr))
        return result(c, op, "refused: temporary HP layer, defeated actor or maximum outside native bounds");
    auto key = std::string(op) + "/history/" + std::to_string(plan.count) + "/" + std::to_string(plan.con) +
               "/" + std::to_string(plan.base) + "/" + std::to_string(before) + "/" +
               std::to_string(current) + "/" + std::to_string(want);
    for (int index = 0; index < plan.count; ++index)
        key += "/" + std::to_string(plan.entries[index]) + ":" + std::to_string(plan.old_dice[index]);
    if (!extension::confirm_each(c, key, flags.confirm))
        return confirm_prompt(c, op, before, want, " (changes saved level-history HP rolls)");
    console04_undo.erase("vitals");
    console04_undo.erase("maxhp");
    const bool wrote = extension::hp_history(c, plan, level, current, want - before, true);
    int hp = (std::min)(current, want);
    const bool adjusted = wrote && (current == hp || ksecon01::current_hp(c, current, &hp));
    const bool observed = c.read(50, {o(c.target)}, after) &&
                          c.read(49, {o(c.target)}, hp_after);
    const bool ok = adjusted && observed && after == want && hp_after == hp;
    return report_values(c, op, std::string(ok ? "KSECON03 VERIFIED history HP; " :
                         "KSECON03 UNCONFIRMED; ") + irreversible +
                         " current_hp=" + std::to_string(hp_after), before, want, after);
}

inline bool maxfp_clamp(Console04Context& c, const std::vector<std::string>& a) {
    constexpr const char* op = "vitals maxfp";
    const auto flags = kja_ksecon02::flags(a);
    int want = 0, maximum = 0, current = 0, layer = 0, bonus = 0, after = INT_MIN;
    if (flags.count != 3 || flags.force || !kja_devcon::integer(a[2], 0, 30000, want)) return false;
    if (!c.read(55, {o(c.target)}, current)) return refusal(c, op);
    if (want >= current && !flags.confirm) return false;
    if (want >= current) return result(c, op, "refused: confirmation no longer matches a clamp");
    if (!may_write(c, op)) return true;
    if (fp_lease()) return result(c, op, "refused: release CONSOLE03 refill/bonus leases first");
    if (!c.read(56, {o(c.target)}, maximum) || !c.read(803, {o(c.target)}, bonus) ||
        !native::temporary_fp(c, layer) || !console04_native::handler(c.vm, 801))
        return refusal(c, op);
    if (layer || maximum > 30000 || current > maximum || bonus < -30000 || bonus > 30000)
        return result(c, op, "refused: temporary FP or prior values outside native bounds");
    const int next_bonus = bonus + want - maximum;
    if (next_bonus < -30000 || next_bonus > 30000)
        return result(c, op, "refused: requested native bonus outside supported range");
    const auto key = std::string(op) + "/" + std::to_string(maximum) + "/" +
                     std::to_string(current) + "/" + std::to_string(bonus) + "/" + std::to_string(want);
    if (!extension::confirm_each(c, key, flags.confirm))
        return confirm_prompt(c, op, maximum, want, " (also reduces current FP)");
    console04_undo.erase("fp");
    console04_undo.erase("maxfp");
    int actual_fp = INT_MIN, actual_bonus = INT_MIN;
    const bool drained = adjust_fp(c, current, want, actual_fp) && actual_fp == want;
    const bool wrote = drained && c.write(801, {o(c.target), i(next_bonus)});
    const bool readback = c.read(56, {o(c.target)}, after) &&
                          c.read(55, {o(c.target)}, actual_fp) &&
                          c.read(803, {o(c.target)}, actual_bonus);
    const bool ok = wrote && readback && after == want && actual_fp == want && actual_bonus == next_bonus;
    return report_values(c, op, std::string(ok ? "KSECON03 VERIFIED; " : "KSECON03 UNCONFIRMED; ") +
                         irreversible + " current_fp=" + std::to_string(actual_fp), maximum, want, after);
}

inline bool vitals(Console04Context& c, const std::vector<std::string>& a) {
    const auto field = kja_devcon::lower(a[1]);
    if (field != "maxhp" && field != "fp" && field != "maxfp") return false;
    if (field == "maxfp" && maxfp_clamp(c, a)) return true;
    if (field == "maxhp" && maxhp_history(c, a)) return true;
    const auto op = "vitals " + field;
    const bool hp = field == "maxhp", current = field == "fp";
    const auto kind = hp ? "maxhp" : current ? "fp" : "maxfp";
    int want = 0, before = 0, after = INT_MIN;
    if (a.size() != 3 || !kja_devcon::integer(a[2], hp ? 1 : 0, 30000, want))
        return result(c, op, "refused: integer amount outside the supported range");
    if (!may_write(c, op)) return true;
    if (fp_lease()) return result(c, op, "refused: release CONSOLE03 refill/bonus leases first");
    const int maximum_slot = hp ? 50 : 56, value_slot = hp ? 49 : 55;
    int max = 0, value = 0, layer = 0, base = 0;
    if (!c.read(maximum_slot, {o(c.target)}, max) || !c.read(value_slot, {o(c.target)}, value))
        return refusal(c, op);
    before = current ? value : max;
    if (max < (hp ? 1 : 0) || max > 30000 || value < (hp ? 1 : 0) || value > max ||
        (current && want > max) || (!current && !hp && want < value))
        return report_values(c, op, "refused: current/maximum native bounds", before, want, before);
    if (!hp && (!native::temporary_fp(c, layer) || layer != 0))
        return report_values(c, op, "refused: temporary FP layer active or unavailable", before, want, before);
    if (before == want) return report_values(c, op, "unchanged", before, want, before);
    auto record = console04_record(c, kind, 0, before, want);
    bool ok = false;
    int visible = INT_MIN;
    if (hp) {
        int raw = 0;
        if (!native::hp_base(c, base, raw)) return refusal(c, op);
        const int desired_base = base + want - max;
        if (base < 1 || base > 30000 || desired_base < 1 || desired_base > 30000 ||
            raw != value || !ksecon01::current_hp(c, value, nullptr))
            return report_values(c, op, "refused: effective-only HP, invalid base, or defeated actor",
                                 before, want, before);
        record.type = base;
        record.index = desired_base;
        record.old_aux = value;
        record.new_aux = std::min(value, want);
        console04_undo.erase(kind);
        ok = set_max_hp(c, desired_base, record.new_aux, after, visible);
        ok = ok && visible == record.new_aux;
    } else if (current) {
        record.type = max;
        console04_undo.erase(kind);
        ok = adjust_fp(c, value, want, after);
    } else {
        if (!c.read(803, {o(c.target)}, base)) return refusal(c, op);
        if (base < -30000 || base > 30000)
            return report_values(c, op, "refused: native bonus out of range", before, want, before);
        const int desired_base = base + want - max;
        if (desired_base < -30000 || desired_base > 30000)
            return report_values(c, op, "refused: requested bonus out of range", before, want, before);
        record.type = base;
        record.index = desired_base;
        record.old_aux = record.new_aux = value;
        console04_undo.erase(kind);
        ok = c.write(801, {o(c.target), i(desired_base)}) &&
             c.read(56, {o(c.target)}, after) && c.read(803, {o(c.target)}, layer) &&
             c.read(55, {o(c.target)}, visible) && layer == desired_base && visible == value;
    }
    if (!ok || after != want)
        return report_values(c, op, "unconfirmed: native value or companion field differs", before, want, after);
    console04_undo[kind] = record;
    return report_values(c, op, "native verified; undo " + std::string(kind), before, want, after);
}

inline bool alignment(Console04Context& c, const std::vector<std::string>& a) {
    constexpr const char* op = "align";
    const auto flags = kja_ksecon02::flags(a);
    int want = 0, before = 0, after = INT_MIN;
    if (flags.count != 2 || flags.force || !kja_devcon::integer(a[1], 0, 100, want))
        return result(c, op, "refused: align <0..100> [confirm]");
    if (!may_write(c, op)) return true;
    if (!c.read(125, {o(c.target)}, before) || before < 0 || before > 100 ||
        !console04_native::handler(c.vm, 201)) return refusal(c, op);
    if (before == want) return report_values(c, op, "unchanged", before, want, before);
    if (!authorize(c, op, op + std::to_string(before) + "/" + std::to_string(want), flags.confirm))
        return confirm_prompt(c, op, before, want);
    const int direction = want > before ? 2 : 3;
    const bool ok = c.write(201, {o(c.target), i(direction), i(abs(want - before)), i(1)}) &&
                    c.read(125, {o(c.target)}, after);
    return report_values(c, op, std::string(ok && after == want ? "native alignment verified; " :
                         "unconfirmed: alignment owner changed a different amount; ") + irreversible,
                         before, want, after);
}

inline bool xp(Console04Context& c, const std::vector<std::string>& a) {
    if (a.size() < 3 || kja_devcon::lower(a[1]) != "set" || kja_devcon::lower(a[2]) != "xp")
        return false;
    constexpr const char* op = "economy set xp";
    const auto flags = kja_ksecon02::flags(a);
    int want = 0, before = 0, after = INT_MIN, level = 0;
    if (flags.count != 4 || flags.force || !kja_devcon::integer(a[3], 0, ksecon01::max_balance, want))
        return result(c, op, "refused: economy set xp <0..999999999> [confirm]");
    if (!may_write(c, op)) return true;
    if (!c.read(395, {o(c.target)}, before)) return refusal(c, op);
    if (want < before) {
        if (!c.read(166, {o(c.target)}, level) ||
            !extension::reduce_xp(c, level, before, want, false))
            return refusal(c, op);
        const auto key = std::string(op) + "/" + std::to_string(level) + "/" +
                         std::to_string(before) + "/" + std::to_string(want);
        if (!extension::confirm_each(c, key, flags.confirm))
            return confirm_prompt(c, op, before, want, " (keeps existing level history)");
        int newlevel = 0;
        const bool ok = extension::reduce_xp(c, level, before, want, true) &&
                        c.read(395, {o(c.target)}, after) &&
                        c.read(166, {o(c.target)}, newlevel) && after == want && newlevel == level;
        return report_values(c, op, std::string(ok ? "KSECON03 VERIFIED; " : "KSECON03 UNCONFIRMED; ") +
                             irreversible, before, want, after);
    }
    if (want == before) return report_values(c, op, "unchanged", before, want, before);
    if (!c.read(166, {o(c.target)}, level) || !console03_native::xp_manual_only(c.target, level) ||
        !console04_native::handler(c.vm, 394))
        return report_values(c, op, "refused: native XP path is unavailable or replays level history",
                             before, want, before);
    if (!authorize(c, op, op + std::to_string(before) + "/" + std::to_string(want), flags.confirm))
        return confirm_prompt(c, op, before, want);
    const bool ok = c.write(394, {o(c.target), i(want)}) && c.read(395, {o(c.target)}, after);
    return report_values(c, op, std::string(ok && after == want ? "native XP verified; " :
                         "unconfirmed: native XP differs; ") + irreversible, before, want, after);
}

inline bool journal(Console04Context& c, const std::vector<std::string>& a) {
    const auto field = kja_devcon::lower(a[1]);
    if (field != "set" && field != "remove") return false;
    const auto op = "journal " + field;
    const auto flags = kja_ksecon02::flags(a);
    const bool set = field == "set";
    int want = 0, before = 0, after = INT_MIN;
    if (flags.count != (set ? 4u : 3u) || !flags.force ||
        !kja_ksecon02::safe_key(kja_devcon::lower(a[2]), 32) ||
        (set && !kja_devcon::integer(a[3], 1, 32767, want)))
        return result(c, op, "refused: journal set <tag> <state> force | journal remove <tag> force");
    if (!may_write(c, op)) return true;
    const auto tag = kja_devcon::lower(a[2]);
    if (!c.read(369, {s(tag.c_str())}, before)) return refusal(c, op);
    if (before <= 0)
        return report_values(c, op, "refused: live journal has no positive state for this tag",
                             before, want, before);
    if (before == want) return report_values(c, op, "unchanged tag=" + tag, before, want, before);
    if (!console04_native::handler(c.vm, set ? 367 : 368)) return refusal(c, op);
    if (!authorize(c, op, op + " " + tag + " " + std::to_string(before) + "/" +
                   std::to_string(want), flags.confirm))
        return confirm_prompt(c, op, before, want, " tag=" + tag + (set ? " can award quest XP" : ""));
    const bool wrote = set ? c.write(367, {s(tag.c_str()), i(want), i(1)}) :
                             c.write(368, {s(tag.c_str())});
    const bool ok = wrote && c.read(369, {s(tag.c_str())}, after);
    return report_values(c, op, std::string(ok && after == want ? "native journal verified; " :
                         "unconfirmed: native journal differs; ") + irreversible + " tag=" + tag,
                         before, want, after);
}

inline bool undo(Console04Context& c, Console04Undo& u, std::string& reason) {
    if (!console04_developer()) {
        reason = "[devcon] developer=1 required";
        return false;
    }
    int before = INT_MIN, after = INT_MIN, aux = 0, visible = 0;
    bool ok = false;
    if (u.kind == "appearance") {
        if (!appearance_exists(u.oldvalue) || !console04_native::appearance_ready(c.target) ||
            !c.read(524, {o(c.target)}, before) || before != u.newvalue) return false;
        ok = c.write(850, {o(c.target), i(u.oldvalue)}) && c.read(524, {o(c.target)}, after);
    } else if (u.kind == "feats") {
        if (!native::feat_definition(c, u.index, aux) || aux != u.type ||
            !native::feat_learned(c, u.index, before) || before != u.newvalue ||
            (before && u.type && (!extension::feat_counter(c, u.index, u.type, aux) ||
                                  aux != u.new_aux))) return false;
        ok = learn_feat(c, u.index, u.oldvalue, after);
        if (ok && u.oldvalue && u.type) {
            int displayed = 0;
            ok = extension::feat_counter(c, u.index, u.type, aux, 0, u.old_aux) &&
                 aux == u.old_aux && native::feat_uses(c, u.index, displayed) &&
                 displayed == (std::min)(u.type - u.old_aux, 100);
        }
    } else if (u.kind == "powers") {
        if (!live_spell_row(u.index, u.new_aux != 0) ||
            !c.read(341, {i(u.type), o(c.target)}, aux) || aux != u.old_aux ||
            !native::spell(c, u.type - 1, u.index, before) || before != u.newvalue)
            return false;
        ok = native::spell(c, u.type - 1, u.index, after, u.oldvalue);
    } else {
        if (fp_lease()) {
            reason = "release active CONSOLE03 refill/bonus leases first";
            return false;
        }
        if (u.kind == "maxhp") {
            int raw = 0;
            if (!native::hp_base(c, aux, raw) || aux != u.index || raw != u.new_aux ||
                !c.read(50, {o(c.target)}, before) || before != u.newvalue ||
                !c.read(49, {o(c.target)}, visible) || visible != raw) return false;
            ok = set_max_hp(c, u.type, u.old_aux, after, visible) && visible == u.old_aux;
        } else {
            if (!native::temporary_fp(c, aux) || aux != 0) return false;
            if (u.kind == "fp") {
                if (!c.read(56, {o(c.target)}, aux) || aux != u.type ||
                    !c.read(55, {o(c.target)}, before) || before != u.newvalue) return false;
                ok = adjust_fp(c, before, u.oldvalue, after);
            } else if (u.kind == "maxfp") {
                if (!c.read(803, {o(c.target)}, aux) || aux != u.index ||
                    !c.read(55, {o(c.target)}, visible) || visible != u.new_aux ||
                    !c.read(56, {o(c.target)}, before) || before != u.newvalue) return false;
                ok = c.write(801, {o(c.target), i(u.type)}) && c.read(56, {o(c.target)}, after) &&
                     c.read(803, {o(c.target)}, aux) && aux == u.type &&
                     c.read(55, {o(c.target)}, visible) && visible == u.old_aux;
            }
        }
    }
    if (!ok || after != u.oldvalue) {
        reason = "native undo unconfirmed; reread before further edits";
        u.valid = false;
        return false;
    }
    u.valid = false;
    return true;
}

inline bool owns_undo(const std::string& kind) {
    return kind == "appearance" || kind == "feats" || kind == "powers" ||
           kind == "maxhp" || kind == "fp" || kind == "maxfp";
}

inline bool execute(Console04Context& c, const std::vector<std::string>& a, const std::string& cmd) {
    if (cmd == "party") {
        if (a.size() > 1 && kja_devcon::lower(a[1]) == "leader") return extension::leader(c, a);
        return party(c, a);
    }
    if (a.size() < 2) return false;
    if (cmd == "classes") return add_class(c, a);
    if (cmd == "identity") return extension::identity(c, a) || appearance(c, a);
    if (cmd == "world") return extension::world(c, a);
    if (cmd == "equipment") return extension::queued_item(c, a, cmd);
    if (cmd == "feats") return feats(c, a);
    if (cmd == "powers") return powers(c, a);
    if (cmd == "vitals") return vitals(c, a);
    if (cmd == "align") return alignment(c, a);
    if (cmd == "economy") return xp(c, a);
    if (cmd == "inventory") return extension::queued_item(c, a, cmd) || inventory(c, a);
    if (cmd == "journal") return journal(c, a);
    return false;
}

} // namespace ksecon02
