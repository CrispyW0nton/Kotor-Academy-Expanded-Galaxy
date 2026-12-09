// Included inside ksecon02 after the common result and developer gates.

inline bool add_class(Console04Context& c, const std::vector<std::string>& a) {
    if (kja_devcon::lower(a[1]) != "add") return false;
    constexpr const char* op = "classes add";
    const auto flags = kja_ksecon02::flags(a);
    int row = 0, count = 0, first = 0, level = 0;
    if (flags.count != 3 || !flags.force || !kja_devcon::integer(a[2], 0, 32, row))
        return result(c, op, "refused: classes add <loaded class ID> force [confirm]");
    if (row == 17) { // Class 17 (Dathomir) cannot be added from the console
        log("CLASSBLOCK62 v001 refused classes add class=17 target=%08x", unsigned(c.target));
        return result(c, op, "This class is not available.");
    }
    if (!may_write(c, op)) return true;
    if (!native::class_exists(c, row)) return result(c, op, "refused: absent or invalid loaded class definition");
    if (!native::class_count(c, count) || !c.read(341, {i(1), o(c.target)}, first) ||
        !c.read(166, {o(c.target)}, level) || !console04_native::handler(c.vm, 389))
        return refusal(c, op);
    if (count != 1 || first == row || level >= 50 || !console03_native::xp_manual_only(c.target, level))
        return result(c, op, "refused: requires one different class, space for a next level, and no replay history");
    uint32_t pc = 0;
    if (!c.object(548, {}, pc) || pc != c.target)
        return result(c, op, "refused: AddMultiClass can distribute XP; select the player PC");
    int old_xp = 0;
    if (!c.read(395, {o(c.target)}, old_xp)) return refusal(c, op);
    const auto key = std::string(op) + " " + std::to_string(first) + "/" + std::to_string(row) + "/" +
                     std::to_string(level) + "/" + std::to_string(old_xp);
    if (!authorize(c, op, key, flags.confirm))
        return result(c, op, "repeat this request with confirm; may grant party XP; " + std::string(irreversible),
                      std::to_string(first), std::to_string(first) + "," + std::to_string(row), std::to_string(first));
    int new_count = 0, new_first = INT_MIN, new_class = INT_MIN, class_level = INT_MIN;
    const bool wrote = c.write(389, {i(row), o(c.target)});
    const bool read = native::class_count(c, new_count) && c.read(341, {i(1), o(c.target)}, new_first) &&
                      (new_count != 2 ||
                       (c.read(341, {i(2), o(c.target)}, new_class) && c.read(342, {i(2), o(c.target)}, class_level)));
    const bool verified = wrote && read && new_count == 2 && new_first == first && new_class == row;
    return result(
        c, op, std::string(verified ? "native class verified; " : "unconfirmed: native class differs; ") + irreversible,
        std::to_string(first), std::to_string(first) + "," + std::to_string(row),
        !read            ? "unavailable"
        : new_count == 1 ? std::to_string(new_first)
                         : std::to_string(new_first) + "," + std::to_string(new_class) +
                               " class_level=" + std::to_string(class_level));
}

inline bool appearance_exists(int row) {
    char label[256]{};
    return console04_native::cell(0x10, row, "label", label) && label[0] && strcmp(label, "****") != 0;
}

inline bool appearance(Console04Context& c, const std::vector<std::string>& a) {
    if (kja_devcon::lower(a[1]) != "appearance" || a.size() != 3) return false;
    int row = 0, before = 0, after = INT_MIN;
    // The inherited label browser remains available.
    if (!kja_devcon::integer(a[2], 0, 65534, row)) return false;
    constexpr const char* op = "identity appearance";
    if (!may_write(c, op)) return true;
    if (!appearance_exists(row) || !console04_native::appearance_ready(c.target))
        return result(c, op, "refused: live appearance row unavailable or native disguise active");
    if (!c.read(524, {o(c.target)}, before)) return refusal(c, op);
    if (!appearance_exists(before))
        return report_values(c, op, "refused: prior live appearance definition unavailable", before, row, before);
    if (before == row) return report_values(c, op, "unchanged", before, row, before);
    console04_undo.erase("appearance");
    if (!c.write(850, {o(c.target), i(row)}) || !c.read(524, {o(c.target)}, after) || after != row)
        return report_values(c, op, "unconfirmed: native appearance differs", before, row, after);
    console04_undo["appearance"] = console04_record(c, "appearance", 0, before, row);
    return report_values(c, op, "native appearance verified; undo appearance", before, row, after);
}

inline bool party(Console04Context& c, const std::vector<std::string>& a) {
    const auto field = a.size() > 1 ? kja_devcon::lower(a[1]) : std::string("list");
    const auto op = "party " + field;
    int count = 0;
    if (field == "available" && a.size() >= 5 && a[3] == "1" && !console04_native::handler(c.vm, 697))
        return refusal(c, op);
    // Gate even the inherited party paths when the owner is detoured.
    if (!native::retail_party_capacity(c, count)) return refusal(c, op);
    if (field == "capacity" && a.size() == 2)
        return report_values(c, op, "capacity read from admitted retail owner", count, count, count);
    const bool adding = field == "add", removing = field == "remove", available = field == "available";
    if (!adding && !removing && !available) return false;
    const auto flags = kja_ksecon02::flags(a);
    int slot = 0, object_id = 0;
    if (flags.count < 3 || !kja_devcon::integer(a[2], 0, count - 1, slot))
        return result(c, op, "refused: slot outside admitted roster capacity");
    const auto where = " slot=" + std::to_string(slot);
    int before = -1, want = 0, after = INT_MIN;
    if (available) {
        if (flags.count == 3 && !flags.force && !flags.confirm) {
            if (!c.read(696, {i(slot)}, before)) return refusal(c, op);
            before = before != 0;
            return report_values(c, op, "native availability" + where, before, before, before);
        }
        if ((flags.count != 4 && flags.count != 5) || !kja_devcon::integer(a[3], 0, 1, want) ||
            flags.count != (want ? 5u : 4u))
            return result(c, op, "refused: party available <slot> 1 <utc> force | party available <slot> 0 force");
    } else {
        if ((adding && (flags.count != 4 || !kja_devcon::integer(a[3], 1, 0x7effffff, object_id))) ||
            (removing && flags.count != 3))
            return result(c, op, "refused: party add <slot> <live object ID> force | party remove <slot> force");
        want = adding;
    }
    if (!may_write(c, op)) return true;
    const int getter = available ? 696 : 699;
    if (!c.read(getter, {i(slot)}, before)) return refusal(c, op);
    before = before != 0;
    if (before == want) return report_values(c, op, "unchanged" + where, before, want, before);
    if (!flags.force)
        return report_values(c, op, "refused: story roster change requires force" + where, before, want, before);
    int active = 0;
    if (!c.read(699, {i(slot)}, active)) return refusal(c, op);
    if (available && !want && active)
        return report_values(c, op, "refused: remove from active party before clearing availability" + where, before,
                             want, before);
    uint32_t member_to_remove = 0;
    if (removing) {
        if (!console04_native::npc_object(c.p, slot, member_to_remove) || !member_to_remove ||
            member_to_remove == native::vm::invalid_object || member_to_remove == c.p.actor ||
            member_to_remove == c.target)
            return report_values(c, op, "refused: use who pc, then remove a different live follower" + where, before,
                                 want, before);
    }
    std::string resref;
    const auto id = static_cast<uint32_t>(object_id);
    if (adding) {
        int unlocked = 0, member = 0;
        kja_enemy_native::Facts facts{};
        if (!c.read(696, {i(slot)}, unlocked) || !unlocked || !c.read(576, {o(id)}, member) || member ||
            id == c.p.actor || !kja_enemy_native::facts(id, facts, false) || !facts.valid || facts.area != c.p.area)
            return report_values(c, op,
                                 "refused: requires an unlocked slot and a nonparty live creature in this area" + where,
                                 before, want, before);
    } else if (available && want) {
        resref = kja_devcon::lower(a[4]);
        if (!kja_devcon::resref(resref) || !devcon_native::resource(resref.c_str(), 2027))
            return report_values(c, op, "refused: UTC is absent from the native resource manager" + where, before, want,
                                 before);
    }
    const int setter = available ? (want ? 697 : 695) : (adding ? 574 : 575);
    if (!console04_native::handler(c.vm, setter)) return refusal(c, op);
    const auto subject = adding ? id : member_to_remove;
    const auto subject_identity = subject ? console01_native::identity(subject) : 0;
    if (subject && !subject_identity)
        return report_values(c, op, "refused: party subject incarnation unavailable", before, want, before);
    if (!authorize(c, op,
                   op + where + std::to_string(before) + "/" + std::to_string(want) + "/" + std::to_string(subject) +
                       "/" + std::to_string(subject_identity) + "/" + resref,
                   flags.confirm))
        return confirm_prompt(c, op, before, want, where);
    using console04_native::Return;
    console04_native::Value ignored{};
    bool write = false;
    if (adding)
        write = c.call(setter, {i(slot), o(id)}, Return::integer, ignored);
    else if (available && want)
        write = c.call(setter, {i(slot), s(resref.c_str())}, Return::integer, ignored);
    else
        write = c.call(setter, {i(slot)}, Return::integer, ignored);
    const bool read = c.read(getter, {i(slot)}, after);
    if (read) after = after != 0;
    return report_values(c, op,
                         std::string(write && read && after == want ? "native forced roster change verified; "
                                                                    : "unconfirmed: roster readback differs; ") +
                             irreversible + where + (subject ? " subject=" + std::to_string(subject) : ""),
                         before, want, after);
}

inline bool inventory_snapshot(Console04Context& c, std::map<uint32_t, int>& stacks) {
    for (int n = 0; n < 4096; ++n) {
        uint32_t id = 0;
        int count = 0;
        if (!c.object(n == 0 ? 339 : 340, {o(c.target)}, id)) return false;
        if (id == native::vm::invalid_object) return true;
        if (!id || !c.read(138, {o(id)}, count) || !stacks.emplace(id, count).second) break;
    }
    console04_native::fail("inventory snapshot is incomplete");
    return false;
}

inline bool inventory(Console04Context& c, const std::vector<std::string>& a) {
    if (kja_devcon::lower(a[1]) != "give") return false;
    constexpr const char* op = "inventory give";
    const auto flags = kja_ksecon02::flags(a);
    int quantity = 0;
    if (flags.count != 4 || flags.force || !kja_devcon::integer(a[3], 1, 99, quantity))
        return result(c, op, "refused: inventory give <UTI resref> <1..99> [confirm]");
    if (!may_write(c, op)) return true;
    const auto resref = kja_devcon::lower(a[2]);
    if (!kja_devcon::resref(resref) || !devcon_native::resource(resref.c_str(), 2025))
        return result(c, op, "refused: UTI is absent from the native resource manager");
    if (!console04_native::handler(c.vm, 31)) return refusal(c, op);
    std::map<uint32_t, int> stacks;
    if (!inventory_snapshot(c, stacks)) return refusal(c, op);
    auto key = std::string(op) + " " + resref + " " + std::to_string(quantity);
    if (!acknowledged.count(op)) {
        for (const auto& stack : stacks) key += " " + std::to_string(stack.first) + ":" + std::to_string(stack.second);
    }
    if (!authorize(c, op, key, flags.confirm))
        return result(c, op, "repeat this request with confirm; " + std::string(irreversible) + " resref=" + resref,
                      "inventory scanned", "+" + std::to_string(quantity), "unchanged");
    kja_testkit_native::ItemInfo info{};
    const bool created = kja_testkit_native::create(c.vm, resref.c_str(), c.target, quantity, true, info);
    int after = INT_MIN;
    if (!created || !info.valid || !console04_item_owned(c, info.id) || !c.read(138, {o(info.id)}, after))
        return result(c, op,
                      "unconfirmed: returned item or owner unavailable; " + std::string(irreversible) +
                          " resref=" + resref,
                      "inventory scanned", "+" + std::to_string(quantity), "unavailable");
    const auto previous = stacks.find(info.id);
    const int before = previous == stacks.end() ? 0 : previous->second;
    return report_values(c, op,
                         std::string(after - before == quantity
                                         ? "native stack verified; "
                                         : "partial: native merge or stack cap changed the retained quantity; ") +
                             irreversible + " resref=" + resref + " object=" + std::to_string(info.id),
                         before, before + quantity, after);
}
