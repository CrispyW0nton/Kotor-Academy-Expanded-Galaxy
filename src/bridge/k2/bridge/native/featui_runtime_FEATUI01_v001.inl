// The window and GL paths use this pane's snapshot. Only the game-thread DEVCON safe point can inspect a live actor or
// dispatch the grant.
#include "featui_native_FEATUI01_v001.inl"

namespace featui01 {
namespace native = featui01_native;
constexpr int rows_per_tick = 16;

enum class Focus { search, list, detail, apply, cancel };
enum class HitAction { search, row, pick, detail, apply, cancel, character, group, add, remove };
struct Hit {
    kja_console02::Rect bounds;
    HitAction action;
    int row;
};
struct Row {
    native::Rule rule{};
    bool visible = false, owned = false;
    std::string name, description;
};
struct Pane {
    devcon_native::Position world{};
    uintptr_t leader_identity = 0, identity = 0;
    uint32_t target = 0;
    uint64_t epoch = 0;
    native::Actor actor{};
    std::string actor_name, message, search, write_refusal;
    std::vector<Row> rows;
    std::vector<int> filtered;
    std::vector<uint16_t> selected;
    std::vector<Hit> hits;
    int next_row = 0, highlighted = -1, scroll = 0, visible = 1;
    int group = 0;
    int edit_row = -1;
    bool add_row = false, next_character = false;
    int detail_scroll = 0, detail_limit = 0;
    float width = 0, height = 0;
    Focus focus = Focus::list;
    bool powers = false, ready = false, writable = false, apply_requested = false;
};
inline Pane pane;
inline volatile LONG opened = 0;
inline SRWLOCK pane_lock = SRWLOCK_INIT;
struct Guard {
    Guard() { AcquireSRWLockExclusive(&pane_lock); }
    ~Guard() { ReleaseSRWLockExclusive(&pane_lock); }
};

inline bool active() {
    return InterlockedCompareExchange(&opened, 0, 0) != 0;
}

inline void close_locked(const char* reason) {
    if (!InterlockedExchange(&opened, 0)) return;
    log("FEATUI01 close actor=%08x staged=%u pending=%d reason=%s", pane.target, unsigned(pane.selected.size()),
        int(pane.apply_requested), reason);
    pane = {};
}

inline void close(const char* reason) {
    if (!active()) return;
    Guard lock;
    close_locked(reason);
}

inline void highlight(int id) {
    if (pane.highlighted != id) pane.detail_scroll = 0;
    pane.highlighted = id;
}

inline void keep_visible() {
    const int total = static_cast<int>(pane.filtered.size());
    const auto it = std::find(pane.filtered.begin(), pane.filtered.end(), pane.highlighted);
    if (it != pane.filtered.end()) {
        const auto index = static_cast<int>(it - pane.filtered.begin());
        if (index < pane.scroll) pane.scroll = index;
        if (index >= pane.scroll + pane.visible) pane.scroll = index - pane.visible + 1;
    }
    pane.scroll = std::clamp(pane.scroll, 0, std::max(0, total - pane.visible));
}

constexpr const char* groups[] = {"All", "Combat", "Armour", "Weapon", "Force", "Class", "Bounty hunter"};
// Force powers have their own groups (the feat groups put every power under "Force").
constexpr const char* power_groups[] = {"All", "Can learn now", "Learned", "Locked"};
inline int group_count() {
    return pane.powers ? int(std::size(power_groups)) : int(std::size(groups));
}
inline const char* group_name() {
    return pane.powers ? power_groups[pane.group % int(std::size(power_groups))]
                       : groups[pane.group % int(std::size(groups))];
}
inline std::string display_requirement(uint16_t id);
inline int row_group(int id, const std::string& name) {
    if (pane.powers) return pane.rows[id].owned ? 2 : display_requirement(static_cast<uint16_t>(id)).empty() ? 1 : 3;
    if (id == 208 || (id >= 270 && id <= 277)) return 6;
    auto text = kja_devcon::lower(name);
    if (text.find("armor") != text.npos || text.find("armour") != text.npos) return 2;
    for (auto word : {"weapon", "saber", "blaster", "rifle", "pistol", "melee"})
        if (text.find(word) != text.npos) return 3;
    if (text.find("force") != text.npos) return 4;
    for (auto word : {"jedi", "sith", "class", "scout", "soldier", "prestige", "scoundrel"})
        if (text.find(word) != text.npos) return 5;
    return 1;
}

inline void refilter() {
    const auto query = kja_devcon::lower(pane.search);
    pane.filtered.clear();
    for (int id = 0; id < static_cast<int>(pane.rows.size()); ++id) {
        const auto& row = pane.rows[id];
        if (row.visible && (!pane.group || pane.group == row_group(id, row.name)) &&
            kja_devcon::lower(row.name + " " + std::to_string(id)).find(query) != std::string::npos)
            pane.filtered.push_back(id);
    }
    if (std::find(pane.filtered.begin(), pane.filtered.end(), pane.highlighted) == pane.filtered.end())
        highlight(pane.filtered.empty() ? -1 : pane.filtered.front());
    keep_visible();
    pane.hits.clear(); // each click belongs to the last rendered list
}

inline std::string row_name(uint16_t id) {
    if (id < pane.rows.size() && !pane.rows[id].name.empty()) return pane.rows[id].name;
    return std::string(pane.powers ? "power #" : "feat #") + std::to_string(id);
}

inline const char* choice_name() {
    return pane.powers ? "power" : "feat";
}

inline std::string class_name(int slot) {
    const auto id = pane.actor.classes[slot];
    return size_t(id) < std::size(kja_console04::class_names) ? kja_console04::class_names[id]
                                                              : "Class #" + std::to_string(id);
}

inline std::string class_line(int slot) {
    return class_name(slot) + " " + std::to_string(pane.actor.class_levels[slot]);
}

inline bool contains(const std::vector<uint16_t>& ids, uint16_t id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

inline std::string actor_requirement(const native::Actor& a, const native::Rule& r) {
    if (!r.offered) return "Unavailable to this class.";
    if (pane.powers)
        return a.level < r.power_level ? "Requires character level " + std::to_string(r.power_level) + "." : "";
    if (r.character_excluded) return "The host excludes this feat for this character.";
    if (a.level < r.level) return "Requires character level " + std::to_string(r.level) + ".";
    if (r.class_level != 0xff && a.level < r.class_level)
        return "Requires class grant level " + std::to_string(r.class_level) + ".";
    if (a.bab < r.bab) return "Requires base attack bonus +" + std::to_string(r.bab) + ".";
    const char* abilities[] = {"Strength", "Dexterity", "Intelligence", "Wisdom"};
    for (int n = 0; n < 4; ++n)
        if (a.ability[n] < r.ability[n])
            return "Requires " + std::string(abilities[n]) + " " + std::to_string(r.ability[n]) + ".";
    if (!r.skill_met) {
        const char* skills[] = {"Computer Use", "Demolitions", "Stealth",  "Awareness",
                                "Persuade",     "Repair",      "Security", "Treat Injury"};
        return "Requires access to " +
               (r.skill < std::size(skills) ? std::string(skills[r.skill]) : "skill #" + std::to_string(r.skill)) + ".";
    }
    if (!r.engine_nonfeat_met && r.spell) return "Requires Force spell access level " + std::to_string(r.spell) + ".";
    if (!r.engine_nonfeat_met) return "The host's progression rules block this feat.";
    return {};
}

template <class HasFeat> std::string feat_requirement(const native::Rule& r, HasFeat has) {
    if (pane.powers) {
        for (const int id : r.power_required) {
            if (id == -1) continue;
            if (id < 0 || id >= pane.actor.row_count)
                return "This power has an invalid prerequisite in the loaded rules.";
            if (!has(static_cast<uint16_t>(id))) return "Requires " + row_name(static_cast<uint16_t>(id)) + ".";
        }
        return {};
    }
    for (auto id : r.required)
        if (id != native::no_row && !has(id)) return "Requires " + row_name(id) + ".";
    std::string alternatives;
    for (auto id : r.alternative) {
        if (id == native::no_row) continue;
        if (has(id)) return {};
        if (!alternatives.empty()) alternatives += " or ";
        alternatives += row_name(id);
    }
    return alternatives.empty() ? alternatives : "Requires " + alternatives + ".";
}

inline std::string display_requirement(uint16_t id) {
    const auto& row = pane.rows[id];
    if (row.owned) return "Already learned.";
    auto reason = actor_requirement(pane.actor, row.rule);
    if (!reason.empty()) return reason;
    // For an already staged choice, only preceding choices may qualify it.
    return feat_requirement(row.rule, [id](uint16_t prereq) {
        if (prereq < pane.rows.size() && pane.rows[prereq].owned) return true;
        for (auto staged : pane.selected) {
            if (staged == id) break;
            if (staged == prereq) return true;
        }
        return false;
    });
}

inline void toggle_selected(uint16_t id) {
    if (!pane.ready || pane.apply_requested || !pane.writable || id >= pane.rows.size()) return;
    const auto found = std::find(pane.selected.begin(), pane.selected.end(), id);
    if (found != pane.selected.end()) {
        pane.selected.erase(found);
        pane.message.clear();
        return;
    }
    const auto& row = pane.rows[id];
    if (!row.visible || row.owned) {
        pane.message = "Already learned or unavailable.";
        return;
    }
    const auto reason = display_requirement(id);
    if (!reason.empty()) {
        pane.message = reason;
        return;
    }
    if (pane.selected.size() == native::max_choices) {
        pane.message = "Apply or clear the current 16 choices before selecting more.";
        return;
    }
    pane.selected.push_back(id);
    pane.message.clear();
}

inline void request_apply() {
    if (!pane.ready || !pane.writable || pane.selected.empty() || pane.apply_requested) return;
    pane.apply_requested = true;
    pane.message = std::string("Checking selected ") + choice_name() + "s...";
}

inline bool own_scope(const Console04Context& c, const native::Actor& a) {
    return pane.epoch == console04_scope_epoch && console01_same(c.p, pane.world) && c.target == pane.target &&
           c.identity == pane.identity && console01_native::identity(c.p.actor) == pane.leader_identity &&
           a.rules == pane.actor.rules && a.stats == pane.actor.stats && a.class_rules == pane.actor.class_rules &&
           a.row_count == pane.actor.row_count && a.level == pane.actor.level && a.bao_dur == pane.actor.bao_dur &&
           a.kreia == pane.actor.kreia && a.spells == pane.actor.spells && a.class_count == pane.actor.class_count &&
           !memcmp(a.classes, pane.actor.classes, sizeof(a.classes)) &&
           !memcmp(a.class_levels, pane.actor.class_levels, sizeof(a.class_levels));
}

inline void start_scan(std::string status) {
    pane.ready = false;
    pane.next_row = 0;
    pane.rows.clear();
    pane.rows.resize(static_cast<size_t>(pane.actor.row_count));
    pane.selected.clear();
    pane.filtered.clear();
    pane.hits.clear();
    highlight(-1);
    pane.message = std::move(status);
}

inline bool begin(const std::string& command) {
    const auto parsed = kja_devcon::parse(command);
    if (!parsed.error.empty() || parsed.words.empty() || parsed.words.size() > 2) return false;
    if (parsed.words.size() == 2 && kja_devcon::lower(parsed.words[1]) != "pick" &&
        kja_devcon::lower(parsed.words[1]) != "list")
        return false;
    const auto kind = kja_devcon::lower(parsed.words[0]);
    const bool powers = kind == "powers";
    if (!powers && kind != "feats") return false;

    Console04Context c{};
    native::Actor a{};
    std::string reason;
    if (!InterlockedCompareExchange(&devcon_open, 0, 0) || !foreground()) return true;
    if (!console04_open(c, reason) || !native::actor(c, a, powers)) {
        devcon_print("FEATUI01 refused: " + (reason.empty() ? std::string(console04_native::failure) : reason));
        return true;
    }
    std::string actor_name;
    if (!c.text(253, {console04_native::o(c.target)}, actor_name) && console04_native::faulted) {
        devcon_print("FEATUI01 refused: " + std::string(console04_native::failure));
        return true;
    }

    Guard lock;
    if (!InterlockedCompareExchange(&devcon_open, 0, 0) || !foreground()) return true;
    if (active()) return true;
    pane.world = c.p;
    pane.target = c.target;
    pane.identity = c.identity;
    pane.leader_identity = console01_native::identity(c.p.actor);
    if (!pane.leader_identity) {
        pane = {};
        return true;
    }
    pane.epoch = console04_scope_epoch;
    pane.actor = a;
    pane.powers = powers;
    pane.actor_name = actor_name.empty() ? "Party character" : std::move(actor_name);
    pane.writable = console04_developer() && native::ready_to_write(c, powers);
    if (!pane.writable)
        pane.write_refusal =
            console04_developer() ? console04_native::failure : "Developer permission is required to apply choices.";
    start_scan({});
    InterlockedExchange(&opened, 1);
    log("LEVELPICK188 open kind=%s actor=%08x controlled=%08x area=%08x module=%s class=%d level=%d writable=%d",
        choice_name(), c.target, c.p.actor, c.p.area, c.p.module, a.class_id, a.level, int(pane.writable));
    if (powers)
        log("POWERPICK50 open v001 rows=%d casting=%d/%d", a.row_count, int(a.casting[0]),
            int(a.class_count > 1 && a.casting[1]));
    return true;
}

inline bool read_rule(const native::Actor& a, uint16_t id, native::Rule& row, bool& defined) {
    return pane.powers ? native::power_rule(a, id, row, defined) : native::rule(a, id, row, defined);
}

inline bool learned(const Console04Context& c, const native::Actor& a, uint16_t id, int& count) {
    if (!pane.powers) return ksecon02_native::feat_learned(c, id, count);
    std::array<int, 2> copies{};
    if (!native::power_counts(c, a, id, copies)) return false;
    count = copies[0] + copies[1];
    return true;
}

inline bool scan(Console04Context& c, const native::Actor& a) {
    char buffer[native::max_tlk + 1]{};
    const int end = std::min(a.row_count, pane.next_row + rows_per_tick);
    for (; pane.next_row < end; ++pane.next_row) {
        const auto id = static_cast<uint16_t>(pane.next_row);
        auto& row = pane.rows[id];
        bool defined = false;
        if (!read_rule(a, id, row.rule, defined)) return false;
        if (!defined) continue;
        int count = 0;
        if (!learned(c, a, id, count)) return false;
        row.owned = count != 0;
        row.visible = true;
        if (!native::text(row.rule.name, buffer)) {
            if (console04_native::faulted) return false;
            buffer[0] = 0;
        }
        row.name = buffer[0] ? buffer : row_name(id);
        if (!row.visible) continue;
        if (!native::text(row.rule.description, buffer)) {
            if (console04_native::faulted) return false;
            buffer[0] = 0;
        }
        row.description = buffer[0] ? buffer : "No description in this host's talk table.";
    }
    if (pane.next_row == a.row_count) {
        pane.ready = true;
        refilter();
        log("FEATUI01 ready actor=%08x visible=%u loaded=%d", c.target, unsigned(pane.filtered.size()), a.row_count);
    }
    return true;
}

inline std::string validate_choice(Console04Context& c, const native::Actor& a, uint16_t id,
                                   const std::vector<uint16_t>& earlier) {
    native::Rule live{};
    bool defined = false;
    int owned = 0;
    if (id >= pane.rows.size() || !pane.rows[id].visible || contains(earlier, id))
        return "Invalid or repeated selection.";
    if (!read_rule(a, id, live, defined) || !learned(c, a, id, owned)) return console04_native::failure;
    const auto& seen = pane.rows[id].rule;
    if (!defined || live.name != seen.name || live.description != seen.description || live.offered != seen.offered ||
        live.character_excluded != seen.character_excluded || live.level != seen.level || live.bab != seen.bab ||
        live.power_slot != seen.power_slot || live.power_level != seen.power_level ||
        memcmp(live.power_required, seen.power_required, sizeof(live.power_required)) ||
        live.class_level != seen.class_level || live.skill != seen.skill || live.spell != seen.spell ||
        memcmp(live.ability, seen.ability, sizeof(live.ability)) ||
        memcmp(live.required, seen.required, sizeof(live.required)) ||
        memcmp(live.alternative, seen.alternative, sizeof(live.alternative)))
        return "The loaded choice changed. Review the refreshed list.";
    if (owned) return "Already learned since this picker opened.";
    const auto why = actor_requirement(a, live);
    if (!why.empty()) return why;

    // For the user-facing reason, query the learned list again. The full native choice predicate then verifies the
    // ordered batch and restrictions.
    bool read_ok = true;
    const auto missing = feat_requirement(live, [&](uint16_t req) {
        if (contains(earlier, req)) return true;
        int value = 0;
        if (req < a.row_count && !learned(c, a, req, value)) read_ok = false;
        return value != 0;
    });
    if (!read_ok) return console04_native::failure;
    if (!missing.empty()) return missing;
    if (pane.powers) {
        int form = 0;
        if (!ksecon02_native::current_form(c, form)) return console04_native::failure;
        return form == id ? "An active form occupies this row. Clear the conflict before learning it." : "";
    }
    bool able = false;
    if (!native::eligible(a, id, earlier.data(), static_cast<int>(earlier.size()), able))
        return console04_native::failure;
    return able ? std::string{} : "This character cannot choose this feat under the native class rules.";
}

inline void reject(uint16_t id, const std::string& reason) {
    log("FEATUI01 apply refused actor=%08x row=%u reason=%s", pane.target, unsigned(id), reason.c_str());
    if (id != native::no_row) {
        start_scan(row_name(id) + ": " + reason + " No choices applied.");
    } else {
        pane.message = reason;
    }
}

inline bool grant(Console04Context& c, const native::Actor& a, uint16_t id) {
    int acquired = 0;
    if (!pane.powers) return ksecon02::learn_feat(c, id, 1, acquired) && acquired == 1;
    const int slot = pane.rows[id].rule.power_slot;
    std::array<int, 2> counts{};
    return ksecon02_native::spell(c, slot, id, acquired, 1) && acquired == 1 &&
           native::power_counts(c, a, id, counts) && counts[slot] == 1 && counts[1 - slot] == 0;
}

inline bool restore(Console04Context& c, const native::Actor& a, uint16_t id) {
    int prior = 0;
    if (!pane.powers) return learned(c, a, id, prior) && (!prior || (ksecon02::learn_feat(c, id, 0, prior) && !prior));
    const int slot = pane.rows[id].rule.power_slot;
    std::array<int, 2> counts{};
    if (!native::power_counts(c, a, id, counts) || counts[1 - slot] != 0) return false;
    return !counts[slot] || (ksecon02_native::spell(c, slot, id, prior, 0) && !prior &&
                             native::power_counts(c, a, id, counts) && counts[0] == 0 && counts[1] == 0);
}

inline void apply(Console04Context& c, const native::Actor& a) {
    pane.apply_requested = false;
    if (!pane.writable || !console04_developer() || !foreground()) {
        reject(native::no_row, "Apply requires an active developer session.");
        return;
    }
    if (pane.selected.empty() || pane.selected.size() > native::max_choices) return;
    if (!native::ready_to_write(c, pane.powers)) {
        reject(native::no_row, console04_native::failure);
        return;
    }

    // Complete the preflight before the first native write. A picked prerequisite is visible to later choices in the
    // same batch.
    std::vector<uint16_t> earlier;
    earlier.reserve(pane.selected.size());
    for (auto id : pane.selected) {
        const auto reason = validate_choice(c, a, id, earlier);
        if (!reason.empty()) {
            reject(id, reason);
            return;
        }
        earlier.push_back(id);
    }
    if (!foreground() || !own_scope(c, a)) {
        close_locked("scope_changed_before_write");
        return;
    }

    console04_undo.erase(pane.powers ? "powers" : "feats");
    std::vector<uint16_t> attempted;
    attempted.reserve(earlier.size());
    for (auto id : earlier) {
        attempted.push_back(id);
        if (grant(c, a, id)) {
            log("LEVELPICK188 grant kind=%s actor=%08x row=%u class_slot=%d old=0 learned=1", choice_name(), c.target,
                unsigned(id), pane.powers ? pane.rows[id].rule.power_slot + 1 : 0);
            continue;
        }
        bool restored = true;
        for (auto it = attempted.rbegin(); it != attempted.rend(); ++it) {
            const bool ok = restore(c, a, *it);
            log("FEATUI01 rollback actor=%08x row=%u restored=%d", c.target, unsigned(*it), int(ok));
            restored &= ok;
        }
        log("FEATUI01 apply %s actor=%08x attempted=%u row=%u", restored ? "restored" : "unconfirmed", c.target,
            unsigned(attempted.size()), unsigned(id));
        if (!restored) {
            // This pane should be closed before more work. If the existing native owner quarantined the VM, preserve
            // that quarantine.
            close_locked("unconfirmed_native_result");
            devcon_print(
                "FEATUI01 grant could not be verified or fully restored. Reload the prior save before another grant.");
            return;
        }
        start_scan("Apply stopped. All attempted choices were restored.");
        return;
    }
    log("LEVELPICK188 apply verified kind=%s actor=%08x count=%u", choice_name(), c.target, unsigned(earlier.size()));
    start_scan("Applied " + std::to_string(earlier.size()) + " " + choice_name() + (earlier.size() == 1 ? "." : "s.") +
               " Save normally to keep them.");
}

inline void tick() {
    if (!active()) return;
    Guard lock;
    if (!active()) return;
    devcon_native::Position now{};
    if (!InterlockedCompareExchange(&devcon_open, 0, 0) || !foreground() || pane.epoch != console04_scope_epoch ||
        !console04_active() || !devcon_native::idle() || !devcon_native::position(now) ||
        !console01_same(now, pane.world) ||
        (console04_selection.explicit_target ? console04_selection.id : now.actor) != pane.target ||
        console01_native::identity(pane.target) != pane.identity ||
        console01_native::identity(now.actor) != pane.leader_identity) {
        close_locked("scope_changed_or_unavailable");
        devcon_print("FEATUI01 closed: character or gameplay state changed. Pending selections were discarded.");
        return;
    }
    if (pane.ready && !pane.apply_requested && pane.edit_row < 0 && !pane.next_character) return;
    Console04Context c{};
    native::Actor a{};
    std::string reason;
    if (!console04_open(c, reason) || !native::actor(c, a, pane.powers) || !own_scope(c, a)) {
        close_locked("actor_or_rules_changed");
        devcon_print("FEATUI01 closed: character or rules changed. Pending selections were discarded.");
        return;
    }
    if (pane.next_character) {
        pane.next_character = false;
        std::vector<uint32_t> party;
        if (!console04_party_objects(c, party) || party.empty()) {
            pane.message = "Cannot read active party.";
            return;
        }
        auto it = std::find(party.begin(), party.end(), c.target);
        uint32_t target = it == party.end() || ++it == party.end() ? party.front() : *it;
        if (target == c.target) {
            pane.message = "Only this character is available.";
            return;
        }
        auto original = console04_selection;
        console04_selection = {true, c.p, target, console01_native::identity(target)};
        Console04Context other{};
        native::Actor actor{};
        std::string name;
        if (!console04_open(other, reason) || !native::actor(other, actor, pane.powers) ||
            !other.text(253, {console04_native::o(target)}, name)) {
            console04_selection = original;
            pane.message = "Cannot select party member: " + reason + " " + console04_native::failure;
            return;
        }
        pane.target = target;
        pane.identity = other.identity;
        pane.actor = actor;
        pane.actor_name = name;
        pane.writable = console04_developer() && native::ready_to_write(other, pane.powers);
        pane.write_refusal = pane.writable ? "" : console04_native::failure;
        pane.edit_row = -1;
        pane.apply_requested = false;
        start_scan("Selected " + name);
        return;
    }
    if (pane.edit_row >= 0) {
        const int id = pane.edit_row;
        pane.edit_row = -1;
        if (!pane.ready || !console04_developer() || id >= a.row_count || !pane.rows[id].visible) {
            pane.message = "Selection or developer permission changed.";
            return;
        }
        const int want = pane.add_row ? 1 : 0;
        int before = 0;
        if (!learned(c, a, static_cast<uint16_t>(id), before)) {
            pane.message = console04_native::failure;
            return;
        }
        if (before == want) {
            start_scan(want ? "Already learned." : "Already absent.");
            return;
        }
        const std::string verb = want ? "add" : "remove";
        std::vector<std::string> args{pane.powers ? "powers" : "feats", verb, std::to_string(id)};
        if (pane.powers) {
            std::array<int, 2> copies{};
            if (!native::power_counts(c, a, static_cast<uint16_t>(id), copies)) {
                pane.message = console04_native::failure;
                return;
            }
            if (!want && copies[0] && copies[1]) {
                pane.message = "Both classes own this power. Use powers remove with a class slot.";
                return;
            }
            const int slot = want ? pane.rows[id].rule.power_slot : (copies[0] ? 0 : 1);
            if (slot < 0 || slot >= a.class_count) {
                pane.message = "No eligible Force class on this character.";
                return;
            }
            args.push_back("class");
            args.push_back(std::to_string(slot + 1));
        }
        args.push_back("force");
        if (pane.powers)
            ksecon02::powers(c, args);
        else
            ksecon02::feats(c, args);
        AcquireSRWLockShared(&console04_ui_lock);
        std::string answer = console04_ui_last;
        ReleaseSRWLockShared(&console04_ui_lock);
        start_scan(answer);
        return;
    }
    if (pane.apply_requested) {
        apply(c, a);
        return;
    }
    if (!scan(c, a)) {
        const auto kind = std::string(choice_name());
        close_locked("catalog_unavailable");
        devcon_print("LEVELPICK188 could not read the current " + kind + " catalog.");
    }
}
} // namespace featui01
