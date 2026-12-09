#pragma once
#include "../../protocol/kja_input_core_INPUT02b_v001.h"
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>

// Value-only policy. LABELs identify configured rows; the native subradial category/group/rank supplies the default
// highest-only policy for mod powers.
namespace kja_force_tiers {
struct Row {
    uint32_t id = 0;
    std::string label;
    std::vector<int> menu;
    bool form = false;
};
struct Family {
    std::string name;
    bool enabled = false, valid = false;
    std::vector<std::string> labels;
    std::vector<uint32_t> rows;
    std::string error;
};
inline std::string trim(std::string s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    return first == std::string::npos ? "" : s.substr(first, s.find_last_not_of(" \t\r\n") - first + 1);
}
inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}
inline bool token(const std::string& s) {
    if (s.empty() || s.size() > 127) return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
// Strict, transactional parser: bad data falls back to native highest-only.
inline bool parse(std::istream& input, std::vector<Family>& out, std::string& error) {
    std::vector<Family> next;
    std::set<std::string> names, keys;
    std::string line;
    unsigned number = 0;
    auto fail = [&](const char* why) {
        error = "line " + std::to_string(number) + ": " + why;
        return false;
    };
    while (std::getline(input, line)) {
        ++number;
        if (number == 1 && line.compare(0, 3, "\xef\xbb\xbf") == 0) line.erase(0, 3);
        if (line.size() > 8192) return fail("line too long");
        line = trim(line.substr(0, line.find_first_of(";#")));
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') {
            const auto name = lower(trim(line.substr(1, line.size() - 2)));
            if (!token(name) || !names.insert(name).second || next.size() >= 64)
                return fail("invalid/duplicate family");
            Family f;
            f.name = name;
            next.push_back(std::move(f));
            keys.clear();
            continue;
        }
        const auto eq = line.find('=');
        if (next.empty() || eq == std::string::npos) return fail("expected section or key=value");
        const auto key = lower(trim(line.substr(0, eq))), value = trim(line.substr(eq + 1));
        if (!keys.insert(key).second) return fail("duplicate key");
        if (key == "enabled") {
            if (value != "0" && value != "1") return fail("enabled must be 0 or 1");
            next.back().enabled = value == "1";
        } else if (key == "rows") {
            std::istringstream parts(value);
            std::string label;
            if (value.empty() || value.back() == ',') return fail("empty row LABEL");
            while (std::getline(parts, label, ',')) {
                label = trim(label);
                if (!token(label) || next.back().labels.size() >= 32) return fail("invalid row LABEL");
                next.back().labels.push_back(lower(label));
            }
        } else
            return fail("unknown key");
    }
    if (input.bad()) return fail("read failure");
    for (const auto& f : next)
        if (f.labels.empty()) return fail("family has no rows");
    out = std::move(next);
    error.clear();
    return true;
}
inline bool eligible(const Row& r) {
    if (r.form) return false;
    for (int code : r.menu)
        if (code >= 0 && (code / 1000 == 1 || code / 1000 == 3)) return true;
    return false;
}
inline void resolve(std::vector<Family>& families, const std::vector<Row>& table) {
    std::map<std::string, std::vector<const Row*>> labels;
    for (const auto& r : table)
        if (!r.label.empty()) labels[lower(r.label)].push_back(&r);
    for (auto& f : families) {
        f.rows.clear();
        f.error.clear();
        std::set<uint32_t> seen;
        for (const auto& label : f.labels) {
            const auto it = labels.find(lower(label));
            if (it == labels.end() || it->second.size() != 1) {
                f.error = "missing/ambiguous LABEL " + label;
                break;
            }
            const auto& r = *it->second.front();
            if (!eligible(r) || !seen.insert(r.id).second) {
                f.error = "non-wheel/duplicate LABEL " + label;
                break;
            }
            f.rows.push_back(r.id);
        }
        f.valid = f.error.empty();
        if (!f.valid) f.rows.clear();
    }
    // Overlap disables BOTH definitions, independent of file ordering.
    std::map<uint32_t, std::vector<size_t>> owners;
    for (size_t i = 0; i < families.size(); ++i)
        if (families[i].valid)
            for (auto id : families[i].rows) owners[id].push_back(i);
    for (const auto& kv : owners)
        if (kv.second.size() > 1)
            for (auto i : kv.second) {
                families[i].valid = false;
                families[i].error = "overlapping families";
            }
}
inline int menu_group(int code) {
    const int category = code / 1000;
    int group = (code % 1000) / 10;
    // Native BuildPowerActionEntries 008495C0 replaces menu groups 16/20 by 17/21 (mind/beast confusion). Treat each
    // replacement pair as one family.
    if (group == 17) group = 16;
    if (group == 21) group = 20;
    return category * 100 + group;
}
inline std::vector<uint32_t> compose(const std::vector<Row>& table, const std::vector<Family>& families,
                                     const std::vector<uint32_t>& learned) {
    const std::set<uint32_t> known(learned.begin(), learned.end());
    std::map<int, std::pair<int, uint32_t>> top; // menu group -> rank, row
    for (const auto& r : table)
        if (known.count(r.id) && eligible(r))
            for (int code : r.menu) {
                if (code < 0 || (code / 1000 != 1 && code / 1000 != 3)) continue;
                // Native replacement groups outrank the preceding group's entry.
                const int raw = (code % 1000) / 10, rank = code % 10 + ((raw == 17 || raw == 21) ? 10 : 0),
                          key = menu_group(code);
                auto it = top.find(key);
                if (it == top.end() || rank > it->second.first ||
                    (rank == it->second.first && r.id < it->second.second))
                    top[key] = {rank, r.id};
            }
    std::set<uint32_t> selected;
    for (const auto& kv : top) selected.insert(kv.second.second);
    struct Block {
        uint32_t anchor;
        std::vector<uint32_t> ids;
    };
    std::vector<Block> blocks;
    for (const auto& f : families)
        if (f.valid) {
            std::vector<uint32_t> ids;
            for (auto id : f.rows) {
                selected.erase(id);
                if (known.count(id)) ids.push_back(id);
            }
            if (ids.empty()) continue;
            if (!f.enabled) ids = {ids.back()};
            blocks.push_back({*std::min_element(f.rows.begin(), f.rows.end()), std::move(ids)});
        }
    for (auto id : selected) blocks.push_back({id, {id}});
    std::sort(blocks.begin(), blocks.end(), [](const Block& a, const Block& b) { return a.anchor < b.anchor; });
    std::vector<uint32_t> result;
    std::set<uint32_t> emitted;
    for (const auto& b : blocks)
        for (auto id : b.ids)
            if (emitted.insert(id).second) result.push_back(id);
    return result;
}
// Only the Force selector needs ordered slots. The shared input Wheel keeps its existing numeric-list contract for
// other callers and regression fixtures.
struct Wheel : kja_input02::Wheel {
    uint32_t parked = kja_input02::none;   // The selection held while the power list is empty (dialog, loot screen)
    uint32_t fallback = kja_input02::none; // The stand-in list chose while the parked power was missing
    void list(std::vector<uint32_t> next, uint32_t context) {
        std::set<uint32_t> seen;
        next.erase(std::remove_if(next.begin(), next.end(),
                                  [&](uint32_t id) { return id == kja_input02::none || !seen.insert(id).second; }),
                   next.end());
        if (epoch != context) {
            selected = kja_input02::none;
            remainder = 0;
            shown = 0;
            active = false;
            epoch = context;
            parked = kja_input02::none;
            fallback = kja_input02::none;
        }
        ids = std::move(next);
        // An empty list parks the selection instead of forgetting it (player: "the selected power resets")
        if (ids.empty()) {
            if (selected != kja_input02::none && selected != fallback) parked = selected;
            selected = kja_input02::none;
            fallback = kja_input02::none;
            return;
        }
        // (GH #16): the parked power returns when listed again, unless the player picked another one meanwhile.
        if (parked != kja_input02::none) {
            const bool untouched = selected == kja_input02::none || selected == fallback;
            if (!untouched) {
                parked = kja_input02::none;
                fallback = kja_input02::none;
            } else if (std::find(ids.begin(), ids.end(), parked) != ids.end()) {
                selected = parked;
                parked = kja_input02::none;
                fallback = kja_input02::none;
            }
        }
        if (std::find(ids.begin(), ids.end(), selected) == ids.end()) {
            if (selected != kja_input02::none && selected != fallback && parked == kja_input02::none)
                parked = selected; // Keep it
            selected = ids.front();
            fallback = parked != kja_input02::none ? selected : kja_input02::none;
        }
    }
    bool step(uint32_t total, bool live, uint64_t ms) {
        const int32_t delta = int32_t(total - last_total);
        last_total = total;
        if (!live || !active) {
            remainder = 0;
            active = live;
            shown = 0;
            return false;
        }
        if (ids.empty() || delta > 120 * 128 || delta < -120 * 128) {
            remainder = 0;
            return false;
        }
        remainder += delta;
        const int steps = remainder / 120;
        remainder %= 120;
        if (!steps) return false;
        const auto at = std::find(ids.begin(), ids.end(), selected);
        int i = at == ids.end() ? 0 : int(at - ids.begin());
        const int n = int(ids.size());
        i = ((i + steps) % n + n) % n;
        selected = ids[size_t(i)];
        shown = ms;
        return true;
    }
};
}
