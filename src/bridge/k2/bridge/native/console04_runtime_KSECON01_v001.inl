// Keep the inherited game-thread dispatcher, result format and scope records.
#include "console04_native_KSECON01_v001.inl"
#include "console04_catalog_KSECON01_v001.h"

namespace ksecon01 {
using native::i;
using native::o;

inline constexpr int max_balance = 999999999;

inline bool match(const std::string& query, int id, const char* label, const char* name) {
    return query == std::to_string(id) || !_stricmp(query.c_str(), label) ||
           !_stricmp(query.c_str(), name) || query == kja_console04::token(name);
}

inline const FeatRow* feat_row(const std::string& query) {
    const FeatRow* result = nullptr;
    for (const auto& row : feat_rows) {
        if (!match(query, row.id, row.label, row.name)) continue;
        if (result) return nullptr;
        result = &row;
    }
    return result;
}

inline const kja_console03::Power* spell_row(const std::string& query, bool form) {
    const auto* rows = form ? forms : kja_console03::powers;
    const auto count = form ? std::size(forms) : std::size(kja_console03::powers);
    const kja_console03::Power* result = nullptr;
    for (size_t n = 0; n < count; ++n) {
        const auto& row = rows[n];
        if (!match(query, row.id, row.label, row.name)) continue;
        if (result) return nullptr;
        result = &row;
    }
    return result;
}

inline bool prepare_acquired(Console04Context& c, const std::string& kind,
                             int id, int& class_id) {
    const bool feat = kind == "feats";
    if (!removal_ready(c, feat) || !native::handler(c.vm, feat ? 786 : 787))
        return false;
    if (feat) {
        const auto* row = feat_row(std::to_string(id));
        return row ? feat_definition(c, row->id, row->name_ref, row->desc_ref, true)
                   : owner_unavailable();
    }
    const auto* row = spell_row(std::to_string(id), kind == "forms");
    if (!row || !console03_native::power_row(*row)) {
        native::fail("loaded spells.2da row differs from the admitted catalog");
        return false;
    }
    return class_slot(c, class_id);
}

inline bool acquired(Console04Context& c, bool feat, int id, int& state) {
    if (!c.read(feat ? 783 : 784, {i(id), o(c.target)}, state)) return false;
    state = state != 0;
    return true;
}

inline bool change_acquired(Console04Context& c, bool feat, int id, int want, int& after) {
    const bool applied = want ? c.write(feat ? 786 : 787, {i(id), o(c.target)})
                              : remove_acquired(c, feat, id);
    return applied && acquired(c, feat, id, after);
}

inline bool undo(Console04Context& c, Console04Undo& u, std::string& reason) {
    int now = 0, after = 0;
    bool ok = false;
    if (u.kind == "materials") {
        const bool chemicals = u.index != 0;
        int bank = -1;
        if (!materials(c, chemicals, now, nullptr, &bank)) return false;
        if (bank != u.type) {
            reason = "native materials bank changed since edit";
            return false;
        }
        if (now == u.newvalue) ok = materials(c, chemicals, after, &u.oldvalue);
    } else if (u.kind == "vitals") {
        int maximum = 0;
        if (!c.read(49, {o(c.target)}, now) || !c.read(50, {o(c.target)}, maximum))
            return false;
        if (maximum != u.type) {
            reason = "maximum HP changed since edit";
            return false;
        }
        if (now == u.newvalue)
            ok = current_hp(c, now, &u.oldvalue) && c.read(49, {o(c.target)}, after);
    } else {
        int class_id = -1;
        const bool feat = u.kind == "feats";
        if (!prepare_acquired(c, u.kind, u.index, class_id)) return false;
        if (class_id != u.type) {
            reason = "original spell class changed";
            return false;
        }
        if (!acquired(c, feat, u.index, now)) return false;
        if (now == u.newvalue) ok = change_acquired(c, feat, u.index, u.oldvalue, after);
    }
    if (now != u.newvalue) {
        reason = "native value changed since edit; undo refused";
        return false;
    }
    if (!ok || after != u.oldvalue) {
        reason = native::failure[0] ? native::failure : "native undo readback mismatch";
        return false;
    }
    u.valid = false;
    return true;
}

inline bool execute(Console04Context& c, const std::vector<std::string>& a,
                    const std::string& cmd) {
    const auto action = a.size() > 1 ? kja_devcon::lower(a[1]) : std::string();
    const auto emit = [&](const std::string& operation, const std::string& detail,
                          const std::string& before = "unknown",
                          const std::string& wanted = "unchanged",
                          const std::string& after = "unavailable") {
        console04_emit(operation, before, wanted, after,
                       detail + " actor=" + std::to_string(c.target));
        return true;
    };
    if (cmd == "feats" && action == "search") {
        int page = 0;
        if (!kja_console04::page_arg(a, 3, page))
            return emit("feats search", "refused: feats search [filter] [page]");
        const auto query = a.size() > 2 ? a[2] : std::string();
        int count = 0;
        std::string rows;
        for (const auto& row : feat_rows) {
            const auto label = std::to_string(row.id) + " " + row.label + " " + row.name;
            if (!kja_console04::contains(label, query)) continue;
            if (!feat_definition(c, row.id, row.name_ref, row.desc_ref, true)) {
                if (native::faulted) return emit("feats search", "refused: " + std::string(native::failure));
                continue;
            }
            if (count >= page * 8 && count < (page + 1) * 8) rows += " [" + label + "]";
            ++count;
        }
        return emit("feats search", "eligible=" + std::to_string(count) + rows,
                    "n/a", "unchanged", "loaded feat definitions");
    }
    if (cmd == "powers" && action == "forms" && a.size() == 2) {
        std::string known;
        unsigned admitted_rows = 0;
        for (const auto& row : forms) {
            if (!console03_native::power_row(row)) continue;
            ++admitted_rows;
            int state = 0;
            if (!acquired(c, false, row.id, state))
                return emit("powers forms", "refused: " + std::string(native::failure));
            if (state) known += " [" + std::to_string(row.id) + " " + row.name + "]";
        }
        if (!admitted_rows)
            return emit("powers forms", "refused: no admitted form rows in the loaded table");
        return emit("powers forms", "known forms" + (known.empty() ? " none" : known),
                    "n/a", "unchanged", "native acquired list");
    }
    if (((cmd == "feats" || cmd == "powers") && (action == "add" || action == "remove")) ||
        (cmd == "powers" && action == "forms")) {
        const bool feat = cmd == "feats";
        const bool form = action == "forms";
        const size_t verb_index = form ? 2 : 1;
        const size_t value_index = verb_index + 1;
        const auto verb = a.size() > verb_index ? kja_devcon::lower(a[verb_index]) : std::string();
        const auto op = cmd + (form ? " forms " : " ") + verb;
        const bool force = a.size() == value_index + 2 && kja_devcon::lower(a.back()) == "force";
        if ((verb != "add" && verb != "remove") ||
            (a.size() != value_index + 1 && !force))
            return emit(cmd, std::string("refused: ") + kja_console04::usage(cmd));
        const auto query = kja_devcon::lower(a[value_index]);
        const auto* feat_entry = feat ? feat_row(query) : nullptr;
        const auto* power_entry = feat ? nullptr : spell_row(query, form);
        if (!feat_entry && !power_entry)
            return emit(op, "refused: unknown or ambiguous catalog name; use a verified row ID");
        const auto kind = form ? std::string("forms") : cmd;
        const int id = feat ? feat_entry->id : power_entry->id;
        int class_id = -1;
        if (!prepare_acquired(c, kind, id, class_id))
            return emit(op, "refused: " + std::string(native::failure));
        int before = 0, after = -1;
        if (!acquired(c, feat, id, before))
            return emit(op, "refused: " + std::string(native::failure));
        const int desired = verb == "add";
        const auto key = " id=" + std::to_string(id);
        if (before == desired)
            return emit(op, "unchanged" + key, std::to_string(before),
                        std::to_string(desired), std::to_string(before));
        if (!force)
            return emit(op, "refused: may bypass progression or break a quest dependency; add force"
                        + key, std::to_string(before), std::to_string(desired),
                        std::to_string(before));
        if (!change_acquired(c, feat, id, desired, after) || after != desired) {
            if (after != before) console04_undo.erase(kind);
            const auto detail = native::failure[0] ? native::failure : "native acquisition refused";
            return emit(op, std::string("refused or unconfirmed: ") + detail + key,
                        std::to_string(before), std::to_string(desired),
                        after < 0 ? "unavailable" : std::to_string(after));
        }
        auto record = console04_record(c, kind, id, before, after);
        record.type = class_id;
        console04_undo[kind] = record;
        return emit(op, "native verified; undo " + kind + key, std::to_string(before),
                    std::to_string(desired), std::to_string(after));
    }
    if (cmd == "vitals" && action == "hp") {
        constexpr const char* op = "vitals hp";
        int want = 0, before = 0, maximum = 0, after = 0;
        if (a.size() != 3 || !kja_devcon::integer(a[2], 1, 32767, want))
            return emit(op, "refused: vitals hp <1..current maximum>");
        if (!c.read(49, {o(c.target)}, before) || !c.read(50, {o(c.target)}, maximum))
            return emit(op, "refused: " + std::string(native::failure));
        const auto old = std::to_string(before), desired = std::to_string(want);
        if (before > maximum || want > maximum)
            return emit(op, "refused: current or requested HP outside current maximum",
                        old, desired, old);
        if (!current_hp(c, before, nullptr))
            return emit(op, "refused: " + std::string(native::failure), old, desired, old);
        if (before == want) return emit(op, "unchanged", old, desired, old);
        if (!current_hp(c, before, &want) || !c.read(49, {o(c.target)}, after)) {
            console04_undo.erase("vitals");
            return emit(op, "unconfirmed: " + std::string(native::failure), old, desired);
        }
        if (after != want) {
            console04_undo.erase("vitals");
            return emit(op, "unconfirmed: native HP mismatch", old, desired, std::to_string(after));
        }
        auto record = console04_record(c, "vitals", 0, before, after);
        record.type = maximum;
        console04_undo["vitals"] = record;
        return emit(op, "native verified; undo vitals", old, desired, std::to_string(after));
    }
    if (cmd == "economy" && a.size() >= 3 &&
        (action == "get" || action == "set" || action == "add")) {
        const auto field = kja_devcon::lower(a[2]);
        const bool chemicals = field == "chemicals";
        if (!chemicals && field != "components") return false;
        const auto op = "economy " + action + " " + field;
        const bool read = action == "get";
        int before = 0, value = 0, after = 0, bank = -1;
        if ((read && a.size() != 3) ||
            (!read && (a.size() != 4 || !kja_devcon::integer(
                a[3], action == "add" ? -max_balance : 0, max_balance, value))))
            return emit(op, "refused: get or set/add <components|chemicals> [integer]");
        if (!materials(c, chemicals, before, nullptr, &bank))
            return emit(op, "refused: " + std::string(native::failure));
        const auto old = std::to_string(before);
        if (read) return emit(op, "native balance", old, "unchanged", old);
        const int64_t requested = action == "add" ? int64_t(before) + value : value;
        const auto desired = std::to_string(requested);
        if (before < 0 || before > max_balance || requested < 0 || requested > max_balance)
            return emit(op, "refused: balance outside 0..999999999", old, desired, old);
        value = int(requested);
        if (before == value) return emit(op, "unchanged", old, desired, old);
        const bool readback = materials(c, chemicals, after, &value);
        if (!readback || after != value) {
            console04_undo.erase("materials");
            return emit(op, "unconfirmed: native balance or owner changed", old, desired,
                        readback ? std::to_string(after) : "unavailable");
        }
        auto record = console04_record(c, "materials", chemicals ? 1 : 0, before, after);
        record.type = bank;
        console04_undo["materials"] = record;
        return emit(op, "native verified; undo materials", old, desired, std::to_string(after));
    }
    if (cmd == "world" && a.size() == 2 && (action == "time" || action == "cheat_used")) {
        const auto op = "world " + action;
        uint32_t value = 0;
        if (!world_value(c, action == "cheat_used", value))
            return emit(op, "refused: " + std::string(native::failure));
        const auto state = std::to_string(value);
        return emit(op, action == "time" ? "elapsed seconds" : "serialized cheat-used byte",
                    state, "unchanged", state);
    }
    return false;
}
}
