#pragma once
#include "kja_form_rules_FORM02_v001.h"
#include <vector>
#include <cstring>
namespace kja_style {
using namespace kja_form_rules;
constexpr int tag = 0x4b4a4132;
enum Kind { atk, atk_main, atk_off, dmg, def, bbd, save };
inline const char* kind_name(Kind k) {
    static const char* a[] = {"atk", "atk_main", "atk_off", "dmg", "def", "bbd", "save"};
    return a[k];
}
struct Effect {
    uint16_t type = 0, subtype = 0x13;
    uint32_t creator = 0;
    int spell = -1;
    std::array<int, 8> ints{};
    bool operator==(const Effect& o) const {
        return type == o.type && (subtype & 31) == (o.subtype & 31) && creator == o.creator && spell == o.spell &&
               ints == o.ints;
    }
};
struct Planned {
    Kind kind = atk;
    int value = 0;
    bool speed = false;
    Effect effect;
};
struct Plan {
    Shape shape = none;
    Profile profile = swing;
    int tier = 0;
    bool soresu = false, clamped = false;
    std::vector<Planned> effects;
};
inline Effect build(Kind k, int v, uint32_t id, int race) {
    Effect e;
    e.creator = id;
    e.ints[7] = tag;
    const int n = v < 0 ? -v : v;
    switch (k) {
        case atk:
        case atk_main:
        case atk_off:
            e.type = v > 0 ? 10 : 11;
            e.ints[0] = n;
            e.ints[1] = k == atk ? 0 : k == atk_main ? 1 : 2;
            e.ints[2] = race;
            break;
        case dmg:
            e.type = v > 0 ? 13 : 14;
            e.ints[0] = n;
            e.ints[1] = 8;
            e.ints[2] = race;
            break;
        case def:
            e.type = v > 0 ? 48 : 49;
            e.ints[1] = n;
            e.ints[2] = race;
            e.ints[5] = 8199;
            break;
        case bbd:
            e.type = v > 0 ? 92 : 93;
            e.ints[1] = n;
            break;
        case save:
            e.type = v > 0 ? 26 : 27;
            e.ints[0] = n;
            e.ints[2] = 15;
            e.ints[3] = race;
            break;
    }
    return e;
}
inline bool signature(const Effect& actual, const Effect& planned, uint32_t id) {
    const auto t = actual.type;
    if (t != 10 && t != 11 && t != 13 && t != 14 && t != 48 && t != 49 && t != 92 && t != 93) return false;
    return (actual.subtype & 31) == 0x13 && actual.creator == id && actual.spell == -1 && actual.ints[7] == tag &&
           actual == planned;
}
// A context discard loses the old plan. Reconstruct only canonical, bounded FORM02 layouts; a tag alone never
// authorizes removing an effect.
inline bool owned(const Effect& e, uint32_t id, int race) {
    Kind k;
    int n;
    bool negative = false;
    switch (e.type) {
        case 10:
        case 11:
            if (e.ints[1] < 0 || e.ints[1] > 2) return false;
            k = e.ints[1] == 0 ? atk : e.ints[1] == 1 ? atk_main : atk_off;
            n = e.ints[0];
            negative = e.type == 11;
            if (n > 20) return false;
            break;
        case 13:
        case 14:
            k = dmg;
            n = e.ints[0];
            negative = e.type == 14;
            if (n > 5) return false;
            break;
        case 48:
        case 49:
            k = def;
            n = e.ints[1];
            negative = e.type == 49;
            if (n > 10) return false;
            break;
        case 92:
        case 93:
            k = bbd;
            n = e.ints[1];
            negative = e.type == 93;
            if (n > 10) return false;
            break;
        default: return false;
    }
    return n > 0 && signature(e, build(k, negative ? -n : n, id, race), id);
}
inline void add(Plan& p, Kind k, int v, bool speed, uint32_t id, int race) {
    const int limit = k == dmg ? 5 : (k == atk || k == atk_main || k == atk_off) ? 20 : 10;
    int capped = std::max(-limit, std::min(limit, v));
    p.clamped |= capped != v;
    if (capped) p.effects.push_back({k, capped, speed, build(k, capped, id, race)});
}
inline Plan plan(const Table& t, Setup setup, unsigned form, int tier, bool enabled, bool rules_active, bool controlled,
                 bool live, bool has_tempo, bool has_offhand, uint32_t id, int race) {
    Plan p;
    p.shape = setup.shape;
    p.profile = choose_profile(t, setup.shape, live, has_tempo, has_offhand);
    p.tier = std::max(0, std::min(2, tier));
    p.soresu = form == 260;
    if (!t.valid || !t.buffs || !enabled || !rules_active || !controlled ||
        (setup.shape != dual && setup.shape != staff))
        return p;
    const int* v = t.terms[p.profile == tempo][setup.shape == staff];
    if (p.soresu && !t.soresu_stack) {
        add(p, dmg, v[soresu_damage], false, id, race);
        return p;
    }
    add(p, atk, v[attack], false, id, race);
    add(p, atk_off, v[attack_offhand], false, id, race);
    add(p, atk_main, v[attack_main] + (setup.pair ? v[pair_attack_main] : 0), false, id, race);
    add(p, dmg, v[damage], false, id, race);
    if (!p.soresu) {
        add(p, def, v[defense], false, id, race);
        add(p, bbd, v[deflection], false, id, race);
    }
    if (p.profile == tempo) {
        add(p, atk, v[speed_attack] * p.tier, true, id, race);
        add(p, atk_main, v[speed_attack_main] * p.tier, true, id, race);
        add(p, dmg, v[speed_damage] * p.tier, true, id, race);
    }
    return p;
}
inline bool same(const Plan& a, const Plan& b) {
    if (a.effects.size() != b.effects.size()) return false;
    for (size_t i = 0; i < a.effects.size(); ++i)
        if (!(a.effects[i].effect == b.effects[i].effect) || a.effects[i].speed != b.effects[i].speed) return false;
    return true;
}
struct Observed {
    uint64_t id = 0;
    Effect effect;
};
struct Record {
    Plan plan;
    std::vector<uint64_t> ids;
    uint32_t creature = KJA_ITEM_NONE;
    bool valid = false;
};
struct Counts {
    int adopted = 0, removed = 0, applied = 0, verified = 0, missing = 0, matched = 0, remove_matches = 0,
        base_applied = 0, speed_applied = 0, base_verified = 0, speed_verified = 0;
    bool changed = false, attempted = false;
};
// Adapter snapshots carry values/IDs only. remove must freshly resolve and match before calling the pointer API. apply
// captures ID before native ownership transfer.
struct Lifecycle {
    Record record;
    std::map<std::string, uint64_t> retry;
    void discard() { record = Record{}; } // No adapter: impossible to remove on rewind.
    template <class Adapter>
    Counts reconcile(Adapter& api, const Plan& want, const std::string& key, uint32_t id, int race, uint64_t frame) {
        Counts c;
        c.changed = !record.valid || record.creature != id || !same(record.plan, want);
        auto list = api.scan();
        std::vector<uint64_t> ids(want.effects.size(), 0);
        std::vector<bool> found(want.effects.size(), false);
        for (const auto& e : list) {
            if (!owned(e.effect, id, race)) continue;
            bool keep = false;
            ++c.matched;
            for (size_t i = 0; i < want.effects.size(); ++i)
                if (!found[i] && signature(e.effect, want.effects[i].effect, id)) {
                    found[i] = true;
                    ids[i] = e.id;
                    keep = true;
                    ++c.verified;
                    if (!record.valid) ++c.adopted;
                    break;
                }
            if (!keep) {
                ++c.remove_matches;
                if (api.remove(e)) ++c.removed;
            }
        }
        for (bool f : found)
            if (!f) ++c.missing;
        auto r = retry.find(key);
        bool eligible = c.changed || r == retry.end() || frame - r->second >= 60;
        if (c.missing && eligible) {
            c.attempted = true;
            retry[key] = frame;
            for (size_t i = 0; i < want.effects.size(); ++i)
                if (!found[i]) {
                    uint64_t created = api.apply(want.effects[i].effect);
                    ids[i] = created;
                    ++c.applied;
                    want.effects[i].speed ? ++c.speed_applied : ++c.base_applied;
                }
        }
        // Native ApplyEffect may reject/free: verify the live list again, never dereference it after apply.
        list = api.scan();
        c.verified = 0;
        for (size_t i = 0; i < ids.size(); ++i)
            for (const auto& e : list)
                if (e.id == ids[i] && signature(e.effect, want.effects[i].effect, id)) {
                    ++c.verified;
                    want.effects[i].speed ? ++c.speed_verified : ++c.base_verified;
                    break;
                }
        record = {want, ids, id, true};
        return c;
    }
};
}
