#pragma once
#include "own_sites355.h"
// Included AFTER saber_rebuild_provider_native_SBR2_v001.h. No new hooks. The parent bridge owns exact-EXE admission
// and selection hooks. Persistent authority is in this save's K1SB_* globals and tagged inventory.
namespace kja_sabergui_native {
namespace k1sb {
inline bool enabled = false, failed = false;
inline uint64_t generation = 1;
inline uintptr_t auto_owner = 0;
inline bool (*scene_safe)(uint32_t&, bool) = nullptr;
inline bool active_workshop();
inline unsigned workshop_reasons(unsigned raw, bool workshop) {
    // The stock bench's own conversation keeps these three flags until it closes.
    constexpr unsigned dialogue = (1u << 5) | (1u << 6) | (1u << 10);
    return workshop ? raw & ~dialogue : raw;
}
inline uint32_t player = 0;
inline int state = 0, path = 0;
inline Design draft{};
inline uint64_t draft_generation = 0;
inline bool draft_ready = false;
inline uintptr_t draft_owner = 0;
inline uint32_t draft_player = 0, referral_player = 0;
using AwardIds = std::array<uint32_t, 2>;
inline AwardIds return_awards{};
inline uintptr_t return_owner = 0;
inline uint64_t wait_from = 0, return_after = 0;
inline unsigned return_attempts = 0;
constexpr unsigned max_return_attempts = 3;
inline bool commit_blocked = false;
inline const char* last_stop = nullptr;

inline void feedback(PanelState& panel, const char* message, bool working) {
    if (panel.closing) return;
    label_text(panel, "LBL_DESC", message);
    button_text(panel, "BTN_ACCEPT", working ? "Working..." : "OK");
    if (const auto button = panel.get("BTN_ACCEPT")) set_enabled(button, !working);
}

inline bool confirming(const PanelState& s) {
    return draft_ready && s.story && s.owner == draft_owner && s.story_generation == draft_generation;
}
inline void cancel(const PanelState& s) {
    if (confirming(s)) draft_ready = false;
}
inline const char* fields[] = {"K1SB_STATE", "K1SB_PATH", "K1SB_TYPE", "K1SB_H1", "K1SB_H2", "K1SB_COL1", "K1SB_COL2"};
inline int earned_colour(int p) {
    return p == 1 ? 3 : p == 2 ? 4 : p == 3 ? 2 : -1;
}
inline bool number(const tn::Vm& v, const char* key, int n) {
    int r = -1;
    return vm_set_number(v, key, n) && vm_get_number(v, key, r) && r == n;
}
inline bool pins_raw(const tn::Vm& v) {
    __try {
        const auto* t = reinterpret_cast<const uintptr_t*>(v.table);
        if (t[548] != 0x6875e0 || t[29] != 0x681350 || t[339] != 0x680830 || t[340] != 0x680830 || t[168] != 0x689560)
            return false;
        for (const auto& p : kja_sbr2_pins::pins)
            if (!kja_own_sites::matches(p.address, p.bytes, p.size)) return false;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool workshop_stop(const char* reason) {
    static const char* previousReason = nullptr;
    if (g_sel.panel && !g_panel && (at<uint32_t>(g_sel.panel, panel::flags) & 4u) && previousReason != reason) {
        previousReason = reason;
        notef("ENCLAVESTORY168 workshop=%s", reason);
    }
    return false;
}
struct VmAccess {
    const char* reason = nullptr;
    bool busy = false;
};
inline VmAccess open_vm(tn::Vm& v, uint32_t pc) {
    if (!enabled || failed || !installed || faulted || !campaign_installed || !on_thread())
        return {"runtime_unavailable"};
    uint32_t current = 0;
    if (!scene_safe || !scene_safe(current, active_workshop()) || current != pc) return {"scene_or_player_changed"};
    const auto opened = tn::open(v);
    if (opened == tn::Open::busy) return {"vm_busy", true};
    if (opened != tn::Open::ok) return {"vm_or_item_handlers"};
    if (tn::depth(v) != 0) return {"vm_stack_busy", true};
    if (!globals_handlers(v)) return {"globals_handlers"};
    if (!pins_raw(v)) return {"reward_handlers"};
    uint32_t first = tn::invalid_object;
    if (!sbr2host::object_action(v, 548, 0, first, false) || first != pc || !pc || pc == tn::invalid_object)
        return {"first_pc"};
    return {};
}
// The workbench is drawn between script frames. Read the same saved table as the retail game without pushing any
// operands onto its shared script stack.
inline bool saved_number(const char* key, int& value, bool write = false) {
    if (!key || std::strlen(key) > 21 || (write && (value < 0 || value > 255))) return false;
    __try {
        const auto app = *reinterpret_cast<const uintptr_t*>(tn::app_global);
        const auto server = app ? at<uintptr_t>(app, 8) : 0;
        using Table = uintptr_t(__thiscall*)(uintptr_t);
        const auto table = server ? reinterpret_cast<Table>(0x51c890)(server) : 0;
        if (!table) return false;
        char name[33]{};
        tn::ExoStr text{};
        tn::copy_name(name, key, text);
        using Find = int(__thiscall*)(uintptr_t, const tn::ExoStr*);
        const int id = reinterpret_cast<Find>(0x6545b0)(table, &text);
        if (id < 0 || id >= 2365 || (at<uint16_t>(table, 0x16 + id * 0x18) >> 14) != 1) return false;
        if (write) {
            using Set = void(__thiscall*)(uintptr_t, const tn::ExoStr*, uint8_t);
            reinterpret_cast<Set>(0x654cc0)(table, &text, static_cast<uint8_t>(value));
        }
        uint8_t observed = 0;
        using Get = void(__thiscall*)(uintptr_t, const tn::ExoStr*, uint8_t*);
        reinterpret_cast<Get>(0x654860)(table, &text, &observed);
        if (write) return observed == value;
        value = observed;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool refresh(uint32_t& pc) {
    if (_stricmp(g_cmp.module, "danm13")) return false;
    if (!enabled || failed || !installed || faulted || !campaign_installed || !on_thread()) return false;
    if (!scene_safe || !scene_safe(pc, active_workshop()) || !pc || pc == tn::invalid_object) return false;
    int s = -1, p = -1;
    if (!saved_number(fields[0], s) || !saved_number(fields[1], p)) return workshop_stop("story_globals");
    if (s < 0 || s > 3 || (s && earned_colour(p) < 0)) return false;
    state = s;
    path = p;
    return true;
}
inline void loaded() {
    ++generation;
    auto_owner = draft_owner = 0;
    state = path = 0;
    player = draft_player = referral_player = 0;
    draft_ready = false;
    draft = Design{};
    failed = false;
    return_owner = 0;
    return_awards = {};
    wait_from = return_after = 0;
    return_attempts = 0;
    last_stop = nullptr;
    commit_blocked = false;
}
inline void owner_closed(uintptr_t owner) {
    if (auto_owner == owner) auto_owner = 0;
    if (draft_owner == owner) {
        draft_owner = 0;
        draft_ready = false;
    }
    if (return_owner == owner) {
        return_owner = 0;
        return_awards = {};
        return_after = 0;
        return_attempts = 0;
    }
}
inline bool choice_ok(const Catalog& cat, const Design& d, int p) {
    if (!d.valid || earned_colour(p) < 0) return false;
    std::vector<GrantItem> items;
    if (!grant_plan(cat, d, items) || items.size() != size_t(hands_of(d.type))) return false;
    for (const auto& i : items)
        if (i.colour != earned_colour(p)) return false;
    return true;
}
inline std::string alias(const GrantItem& g, int hand) {
    char name[17]{};
    std::snprintf(name, sizeof name, "k1sb_%c%03d_%c",
                  g.family == Family::single        ? 's'
                  : g.family == Family::short_blade ? 'h'
                                                    : 'd',
                  g.mv, hand ? 'o' : 'm');
    return name;
}
inline bool read_choice(const tn::Vm& v, Design& d) {
    int t = -1, h1 = -1, h2 = -1, c1 = -1, c2 = -1;
    if (!vm_get_number(v, fields[2], t) || !vm_get_number(v, fields[3], h1) || !vm_get_number(v, fields[4], h2) ||
        !vm_get_number(v, fields[5], c1) || !vm_get_number(v, fields[6], c2) || t < 0 || t > 3)
        return false;
    d = Design{};
    d.type = Type(t);
    d.hilt = {{h1 - 1, h2 - 1}};
    d.colour = {{c1, c2}};
    d.valid = true;
    return choice_ok(effective_catalog(), d, path);
}
inline bool write_choice(const Design& d) {
    if (!choice_ok(effective_catalog(), d, path)) return false;
    int values[] = {int(d.type), d.hilt[0] + 1, d.hilt[1] + 1, d.colour[0], d.colour[1]};
    for (int i = 0; i < 5; ++i)
        if (!saved_number(fields[i + 2], values[i], true)) return false;
    // State 2 is published LAST. A partial draft at state 1 cannot create items.
    int pending = 2;
    return saved_number(fields[0], pending, true);
}
inline bool inventory_matches(const tn::Vm& v, uint32_t pc, const std::vector<GrantItem>& grants, int hand,
                              uint32_t& found) {
    std::vector<sbr2host::InventoryItem> all;
    if (!sbr2host::inventory(v, pc, all)) return false;
    const char* tag = hand ? "k1sb_off" : "k1sb_main";
    found = 0;
    for (const auto& item : all)
        if (item.tag == tag) {
            if (found || item.count != 1 || hand >= int(grants.size())) return false;
            int base = -1, mv = -1;
            if (!sbr2host::durable_shape(item.id, base, mv) || base != grants[size_t(hand)].base_item ||
                mv != grants[size_t(hand)].mv)
                return false;
            found = item.id;
        }
    return true;
}
inline const char* commit(const tn::Vm& v, uint32_t pc, AwardIds& awarded) {
    Design d;
    if (state != 2 || !read_choice(v, d)) return "saved_design";
    std::vector<GrantItem> grants;
    if (!grant_plan(effective_catalog(), d, grants)) return "grant_plan";
    AwardIds exists{};
    // Validate the complete existing set before creating anything. Never touch an unrelated stock saber, and never
    // destroy an item to repair a mismatch.
    for (int h = 0; h < 2; ++h)
        if (!inventory_matches(v, pc, grants, h, exists[h])) return "inventory_preflight";
    for (size_t h = 0; h < grants.size(); ++h) {
        const auto name = alias(grants[h], int(h));
        if (!resource_exists(name.c_str(), 2025)) {
            notef("SABEROK243 missing template=%s hand=%u", name.c_str(), unsigned(h));
            return "item_template";
        }
    }
    for (size_t h = 0; h < grants.size(); ++h)
        if (!exists[h]) {
            GrantRaw r;
            const auto name = alias(grants[h], int(h));
            if (!grant_raw(v, name.c_str(), pc, r, true) || !r.created || !r.valid || r.base != grants[h].base_item ||
                r.mv != grants[h].mv) {
                notef("SABEROK243 item_refused template=%s hand=%u id=%08x base=%d mv=%d", name.c_str(), unsigned(h),
                      r.id, r.base, r.mv);
                return "item_creation";
            }
        }
    for (size_t h = 0; h < grants.size(); ++h)
        if (!inventory_matches(v, pc, grants, int(h), exists[h]) || !exists[h]) return "inventory_readback";
    std::vector<GlobalValue> plan;
    if (!global_plan(effective_catalog(), d, plan) || !number(v, marker_global, 1)) return "globals_marker";
    // K1 owns its KJA design; do not write K2's 003EBO_PC_* story mirrors.
    for (const auto& value : plan)
        if (std::strncmp(value.name, "003EBO_", 7) && !write_verified(v, value)) return "design_globals";
    if (!number(v, marker_global, 2) || !number(v, fields[0], 3)) return "complete_marker";
    state = 3;
    awarded = exists;
    note("K1SABER02 complete: selected inventory shape and save globals read back; no vanilla reward created");
    return nullptr;
}
// Called only after the chosen set and K1SB_STATE=3 have been read back.
inline void notify_zhar(const tn::Vm& v, uint32_t pc) {
    constexpr char script[] = "zf181_post";
    if (tn::depth(v) != 0 || !resource_exists(script, 2010)) return;
    char name[33]{};
    tn::ExoStr resref{};
    tn::copy_name(name, script, resref);
    using RunScript = int(__thiscall*)(uintptr_t, tn::ExoStr*, uint32_t, int);
    __try {
        // open_vm pins the RunScript entry as part of the existing SBR2 set.
        reinterpret_cast<RunScript>(0x6fd8d0)(v.vm, &resref, pc, 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        note("ZHARFORM181 referral dispatch held; Zhar Talk remains available");
    }
    tn::restore(v, 0);
}
// Exact hosted GUI entry points, measured from the admitted EXE.
namespace workbench {
constexpr unsigned lightsaber_button = 0xa3c, button_index = 0x5c, list = 0x117c, filter = 0x18bc;
constexpr unsigned list_count = 0x2b0, selected_index = 0x2d6, entry_item = 0x1d0;
constexpr uintptr_t on_filter = 0x8c7440, get_control = 0x41ff70, set_selected = 0x41e9a0, entry_vt = 0x9a899c;
}

inline bool designer_on_top(const PanelState& s) {
    __try {
        if (!s.story || s.closing || !s.panel || !s.owner || g_sel.panel != s.owner || !g_sel.button ||
            at<uintptr_t>(s.owner) != va(addr3::sel_vt))
            return false;
        const auto manager = at<uintptr_t>(s.panel, panel::manager);
        if (!manager || at<uintptr_t>(s.owner, panel::manager) != manager ||
            (at<uint32_t>(s.owner, panel::flags) & 0x300u))
            return false;
        const auto stack = at<uintptr_t>(manager, 0x94);
        const int count = at<int>(manager, 0x98);
        return stack && count >= 2 && count <= 128 && at<uintptr_t>(stack, unsigned(count - 1) * 4) == s.panel &&
               at<uintptr_t>(stack, unsigned(count - 2) * 4) == s.owner;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool active_workshop() {
    if (_stricmp(g_cmp.module, "danm13")) return false;
    if (g_panel && !g_panel->closing) return designer_on_top(*g_panel);
    __try {
        const auto owner = g_sel.panel;
        if (!owner || !g_sel.button || at<uintptr_t>(owner) != va(addr3::sel_vt) ||
            (at<uint32_t>(owner, panel::flags) & 0x304u) != 4u)
            return false;
        const auto manager = at<uintptr_t>(owner, panel::manager);
        if (!manager) return false;
        const auto stack = at<uintptr_t>(manager, 0x94);
        const int count = at<int>(manager, 0x98);
        return stack && count >= 1 && count <= 128 && at<uintptr_t>(stack, unsigned(count - 1) * 4) == owner;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool refresh_sabers(uintptr_t owner, const AwardIds& awards) {
    using namespace workbench;
    static constexpr unsigned char category_code[] = {0x8b, 0x51, 0x5c, 0x89, 0x55, 0xf8, 0x8b, 0x45, 0xf4, 0x8b,
                                                      0x4d, 0xf8, 0x89, 0x88, 0xbc, 0x18, 0,    0,    0x8b, 0x4d,
                                                      0xf4, 0xe8, 0x1a, 0,    0,    0,    0x8b, 0x4d, 0xf4, 0xe8,
                                                      0x92, 0,    0,    0,    0x8b, 0xe5, 0x5d, 0xc2, 4,    0};
    __try {
        const auto button = owner + lightsaber_button;
        const auto items = owner + list;
        if (!owner || owner != g_sel.panel || at<uintptr_t>(owner) != va(addr3::sel_vt) || !member(owner, button) ||
            !member(owner, items) || at<uintptr_t>(button) != va(addr::button_vt) ||
            at<int>(button, button_index) != 1 || !awards[0] || awards[0] == awards[1] ||
            std::memcmp(reinterpret_cast<const void*>(va(on_filter + 0x1c)), category_code, sizeof category_code) ||
            std::memcmp(reinterpret_cast<const void*>(va(get_control)), "\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8", 9) ||
            std::memcmp(reinterpret_cast<const void*>(va(set_selected)), "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x0c",
                        10))
            return false;
        // The original Lightsabers action rebuilds the actual party/equipped-item list.
        reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t)>(va(on_filter))(owner, button);
        const int count = at<int>(items, list_count);
        if (at<int>(owner, filter) != 1 || count < 1 || count > 2048) return false;
        int seen[2]{}, first_index = -1;
        uintptr_t first = 0;
        for (int i = 0; i < count; ++i) {
            const auto entry = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(va(get_control))(items, i);
            if (!entry || at<uintptr_t>(entry) != va(entry_vt)) return false;
            const auto id = at<uint32_t>(entry, entry_item);
            for (int h = 0; h < 2; ++h)
                if (awards[h] && id == awards[h]) {
                    ++seen[h];
                    if (!first) {
                        first = entry;
                        first_index = i;
                    }
                }
        }
        if (seen[0] != 1 || seen[1] != (awards[1] ? 1 : 0)) return false;
        reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t, int)>(va(set_selected))(items, first, 0);
        return at<int16_t>(items, selected_index) == first_index;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool wants_vm() {
    return enabled && !failed;
}
inline bool world_idle() {
    const auto scene = kja_script::read();
    return !scene.fault && !scene.gui && !scene.pause;
}
inline void frame() {
    static ULONGLONG nextWorld = 0;
    if (!g_sel.panel && !draft_ready && state != 2 && !referral_player) {
        const auto now = GetTickCount64();
        if (now < nextWorld) return;
        nextWorld = now + 300;
    }
    PanelState* designer = draft_ready ? g_panel : nullptr;
    uint32_t pc = 0;
    if (!refresh(pc)) {
        if (designer && confirming(*designer) && designer_on_top(*designer) &&
            (!last_stop || std::strcmp(last_stop, "scene_or_story"))) {
            last_stop = "scene_or_story";
            note("SABEROK243 held reason=scene_or_story");
            feedback(*designer, "Waiting for the original workbench and story state.", true);
        }
        if (designer && confirming(*designer) && designer_on_top(*designer) && GetTickCount64() - wait_from >= 1200) {
            draft_ready = false;
            feedback(*designer,
                     "Could not confirm the workbench. Choose OK again or leave it open to check the story state.",
                     false);
            note("SABEROK243 draft released reason=scene_or_story_timeout");
        }
        return;
    }
    player = pc;
    if (designer && (draft_generation != generation || draft_player != pc || !confirming(*designer) ||
                     designer->closing || (state != 1 && state != 2))) {
        draft_ready = false;
        if (!designer->closing)
            feedback(*designer, "The active character or story changed. Reopen the workbench.", false);
        note("SABEROK243 draft withdrawn reason=owner_state_changed");
        designer = nullptr;
    }
    if (designer && !designer_on_top(*designer)) return;
    if (state == 3 && return_owner && return_awards[0] && !designer && active_workshop() &&
        g_sel.panel == return_owner) {
        const auto now = GetTickCount64();
        if (return_attempts >= max_return_attempts || now < return_after) return;
        ++return_attempts;
        if (refresh_sabers(return_owner, return_awards)) {
            notef("SABERWORK184 native Lightsabers return=1 main=%08x off=%08x attempts=%u", return_awards[0],
                  return_awards[1], return_attempts);
            return_owner = 0;
            return_awards = {};
            return_after = 0;
            return_attempts = 0;
        } else {
            return_after = now + 250;
            if (return_attempts == max_return_attempts)
                notef("SABEROK243 stock list held main=%08x off=%08x attempts=%u ready_for_retry=1", return_awards[0],
                      return_awards[1], return_attempts);
        }
        return;
    }
    if (designer && state == 1) {
        if (!write_choice(draft)) {
            note("SABEROK243 refused reason=save_choice_write");
            draft_ready = false;
            feedback(*designer, "Could not save this design. Adjust it or try OK again.", false);
            return;
        }
        state = 2;
        return_owner = designer->owner;
        wait_from = GetTickCount64();
        notef("SABEROK243 recorded actor=%08x type=%d path=%d", pc, int(draft.type), path);
    }
    if (state != 2 && !referral_player) return;
    const bool selector = (!g_panel || g_panel->closing) && active_workshop();
    if (!designer && !selector && (g_sel.panel || g_panel || !world_idle())) return;
    if (state == 2 && commit_blocked) return;
    // Referral only after both workbench panels have relinquished native input.
    if (state != 2 && (designer || selector)) return;
    tn::Vm v{};
    const auto access = open_vm(v, pc);
    if (access.reason) {
        if (state == 2 && last_stop != access.reason) {
            last_stop = access.reason;
            notef("SABEROK243 held reason=%s modal=%d selector=%d", access.reason, int(designer != nullptr),
                  int(selector));
            if (designer)
                feedback(*designer,
                         access.busy ? "Design saved. Waiting to build."
                                     : "Design saved. The workbench cannot finish it here.",
                         true);
        }
        if (designer && (!access.busy || GetTickCount64() - wait_from >= 1200)) {
            draft_ready = false;
            close_panel(*designer, true);
        }
        return;
    }
    last_stop = nullptr;
    if (state == 2) {
        AwardIds awards{};
        if (const auto refusal = commit(v, pc, awards)) {
            commit_blocked = true;
            draft_ready = false;
            if (designer) close_panel(*designer, false);
            notef("SABEROK243 refused reason=%s state=2 duplicate_prevention=1", refusal);
            return;
        }
        referral_player = pc;
        if (selector && !return_owner) return_owner = g_sel.panel;
        if (return_owner) {
            return_awards = awards;
            return_after = 0;
            return_attempts = 0;
        }
        if (designer) {
            draft_ready = false;
            close_panel(*designer, true);
        }
        return;
    }
    const auto recipient = referral_player;
    referral_player = 0;
    if (state == 3 && recipient == pc) notify_zhar(v, pc);
}
inline bool open_story(uintptr_t owner) {
    if (!enabled || failed || draft_ready || g_panel || !owner || !on_thread()) return false;
    if (state == 3 && return_owner == owner && return_awards[0] && return_attempts >= max_return_attempts &&
        active_workshop()) {
        return_after = 0;
        return_attempts = 0;
        note("SABEROK243 stock Lightsabers list retry requested");
        return true;
    }
    if (state == 2) {
        if (g_sel.panel != owner || !active_workshop()) return false;
        commit_blocked = false;
        last_stop = nullptr;
        return_owner = owner;
        note("SABEROK243 retry requested from stock selector");
        return true;
    }
    if (state != 1) return false;
    // Reuse the established campaign constructor and scene/resource predicates. Its seed is temporary; OK is
    // intercepted by the story flag below.
    const auto saved = g_cmp.stored;
    StoredDesign seed{};
    seed.valid = true;
    seed.type = 1;
    seed.hilt1 = "single_native";
    seed.col1 = earned_colour(path);
    seed.col2 = seed.col1;
    seed.marker = 2;
    g_cmp.stored = seed;
    const bool opened = open_campaign(owner, false);
    g_cmp.stored = saved;
    if (!opened || !g_panel) return false;
    auto& s = *g_panel;
    s.campaign = false;
    s.story = true;
    s.story_path = path;
    s.story_generation = generation;
    Design d{};
    d.valid = true;
    d.colour = {{earned_colour(path), earned_colour(path)}};
    s.step.seed(d);
    s.step.open(path == 1 ? 3 : path == 2 ? 5 : 4, earned_colour(path));
    s.dirty = true;
    apply(s);
    auto_owner = owner;
    note("K1SABER02 story designer opened; Cancel keeps pending, Build lightsaber reopens");
    return true;
}
inline void ok(PanelState& s) {
    if (draft_ready) return;
    uint32_t pc = 0;
    Design chosen = s.step.current();
    chosen.valid = true;
    const bool current =
        designer_on_top(s) && refresh(pc) && s.story_generation == generation && state == 1 && s.story_path == path;
    if (!current || !choice_ok(s.catalog, chosen, path)) {
        notef("SABEROK243 confirm refused reason=%s", current ? "earned_colour_or_hilt" : "selector_or_save_changed");
        feedback(s,
                 current ? "Choose a hilt available in your earned colour."
                         : "Reopen the workbench to confirm this design.",
                 false);
        return;
    }
    draft = s.step.ok();
    draft_ready = true;
    draft_generation = generation;
    draft_owner = s.owner;
    draft_player = pc;
    wait_from = GetTickCount64();
    last_stop = nullptr;
    feedback(s, "Building the selected lightsaber set...", true);
    const auto choice = to_choice(s.catalog, draft);
    notef("SABEROK243 confirm actor=%08x type=%d main=%s colour=%d off=%s colour=%d", pc, int(draft.type),
          choice.hilt1.c_str(), choice.colour1, choice.hilt2.empty() ? "-" : choice.hilt2.c_str(), choice.colour2);
}
inline void owner_draw(uintptr_t p) {
    if (!enabled || failed || g_sel.panel != p || !g_sel.button || g_panel) return;
    // CSWGuiPanel::SetVisible sets bit 2. CSWGuiControl uses bit 1.
    if (!(at<uint32_t>(p, panel::flags) & 4u)) return;
    static uintptr_t lastPanel = 0;
    if (lastPanel != p) {
        lastPanel = p;
        notef("ENCLAVESTORY168 owner draw flags=%08x", at<uint32_t>(p, panel::flags));
    }
    uint32_t pc = 0;
    if (!refresh(pc)) return;
    player = pc;
    const bool listRetry =
        state == 3 && return_owner == p && return_awards[0] && return_attempts >= max_return_attempts;
    const bool pending = state == 1 || state == 2 || listRetry;
    set_visible(g_sel.button, pending);
    set_enabled(g_sel.button, state == 1 || (state == 2 && commit_blocked) || listRetry);
    if (pending) {
        const char* label = listRetry        ? "Retry Lightsabers list"
                            : state == 1     ? "Build lightsaber"
                            : commit_blocked ? "Retry saber build"
                            : last_stop      ? "Close workbench to finish"
                                             : "Building lightsaber...";
        set_text(g_sel.button + ctl::button_text, label);
        place(p + sel::upgrade_items, g_sel.upgrade_rect);
        if (state == 1 && auto_owner != p) open_story(p);
    } else
        place(p + sel::upgrade_items, g_sel.items_rect);
}
} // namespace k1sb
} // namespace kja_sabergui_native
