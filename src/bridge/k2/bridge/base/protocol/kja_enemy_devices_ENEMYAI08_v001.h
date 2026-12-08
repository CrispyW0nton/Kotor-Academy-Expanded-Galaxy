#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
// Pure, fixed-capacity policy. No engine pointers, allocations, damage or wire changes.
namespace kja_e08 {
constexpr uint32_t None = 0x7f000000u;
struct Settings {
    bool enabled = false, devices = false;
    uint32_t uncovered = 140;
};
inline bool native_model(const char* model) {
    const char* names[] = {"c_bomabeastv", "c_hssiss", "c_condrdl", "p_g0t0", "c_drdminesm"};
    for (const char* n : names)
        if (model && !std::strcmp(model, n)) return true;
    return false;
}
// Spell IDs are rows of the hosted spells table. Native impact owns effects.
enum Family : uint32_t {
    NoFamily,
    Flame,
    Shock,
    Carbonite,
    Shield,
    Disruptor,
    Gravity,
    Ion,
    Plasma,
    Toxin,
    BioAssault,
    Multispectral,
    FamilyCount
};
inline const char* name(Family f) {
    constexpr const char* n[] = {"none",    "flame", "shock",  "carbonite", "shield",      "shield_disruptor",
                                 "gravity", "ion",   "plasma", "toxin",     "bio_assault", "multispectral"};
    return f < FamilyCount ? n[f] : n[0];
}
inline bool expanded(Family f) {
    return f >= Disruptor && f < FamilyCount;
}
inline Family family(uint32_t spell) {
    if (spell == 120 || spell == 121 || spell == 188 || spell == 189) return Flame;
    if (spell == 116 || spell == 117 || spell == 278) return Shock;
    if (spell == 122 || spell == 123 || spell == 244 || spell == 245) return Carbonite;
    if ((spell >= 99 && spell <= 107) || (spell >= 110 && spell <= 115) || spell == 132) return Shield;
    if (spell == 118 || spell == 119) return Disruptor;
    if (spell == 124 || spell == 125) return Gravity;
    if (spell >= 274 && spell <= 276) return Ion;
    if (spell == 277) return Plasma;
    if (spell == 279) return Toxin;
    if (spell == 280) return BioAssault;
    if (spell == 281) return Multispectral;
    return NoFamily;
}
inline uint64_t cooldown(Family f) {
    return f == Shield ? 20000 : f == Flame ? 8000 : 12000;
}
struct Item {
    uint32_t item = None, property = 0, spell = 0;
    bool usable = false;
};
struct Context {
    float range = 0;
    bool ready = false, target_held = false, target_droid = false, shield_up = false;
    int hp = 0, max_hp = 0;
};
inline int priority(const Item& item, const Context& c) {
    if (!c.ready || !item.usable || !std::isfinite(c.range) || c.range < 0 || c.hp <= 0 || c.max_hp <= 0) return -1;
    const auto f = family(item.spell);
    if (f == Shield) return !c.shield_up && (int64_t(c.hp) * 4 < int64_t(c.max_hp) * 3 || c.range <= 12.f) ? 40 : -1;
    if (f == Carbonite) return !c.target_held && c.range <= 8.f ? 30 : -1;
    if (f == Shock)
        return !c.target_held && c.range <= (item.spell == 278 ? 2.f : 6.f) && (item.spell == 278 || !c.target_droid)
                   ? 20
                   : -1;
    if (f == Flame) return c.range <= 4.f ? 10 : -1;
    if (expanded(f)) {
        const bool medium = f == Disruptor || f == Ion || f == Multispectral;
        return c.range <= (medium ? 6.f : 4.f) ? 15 : -1;
    }
    return -1;
}
struct Record {
    uint32_t id = None, generation = 0;
    uint64_t touched = 0, next_scan = 0, next_any = 0, hold_until = 0, next[FamilyCount]{};
};
struct Pending {
    bool active = false;
    int slot = -1;
    uint32_t actor = None, generation = 0, release_epoch = 0, target = None, target_generation = 0;
    Item item;
    uint64_t deadline = 0;
};
enum ReleaseGate { WaitRelease, ReadyRelease, ExpiredRelease, ChangedRelease };
struct ReleaseObservation {
    uint32_t slot_epoch = 0, actor = 0, generation = 0, epoch = 0;
    bool free = false, owned = false, fresh = false, released = false;
};
inline ReleaseGate release_gate(const Pending& p, uint64_t now, const ReleaseObservation& o) {
    if (!p.active) return WaitRelease;
    if (now > p.deadline) return ExpiredRelease;
    if (o.slot_epoch != p.release_epoch || o.owned) return ChangedRelease;
    if (!o.free || !o.fresh || !o.released || o.actor != p.actor || o.generation != p.generation ||
        o.epoch != p.release_epoch)
        return WaitRelease;
    return ReadyRelease;
}
struct Scheduler {
    uint32_t area = None, host = 0;
    bool live = false;
    Record record[64]{};
    Pending pending{};
    void cancel() { pending = Pending{}; }
    void begin(uint32_t a, uint32_t h, bool on) {
        if (area != a || host != h) {
            for (auto& r : record) r = Record{};
            cancel();
            area = a;
            host = h;
        }
        live = on;
        if (!on) cancel();
    }
    Record& get(uint32_t id, uint32_t gen, uint64_t now) {
        int oldest = 0;
        for (int i = 0; i < 64; ++i) {
            auto& r = record[i];
            if (r.id == id) {
                if (r.generation != gen) r = Record{};
                r.id = id;
                r.generation = gen;
                r.touched = now;
                return r;
            }
            if (record[i].touched < record[oldest].touched) oldest = i;
        }
        auto& r = record[oldest];
        r = Record{};
        r.id = id;
        r.generation = gen;
        r.touched = now;
        return r;
    }
    bool scan(uint32_t id, uint32_t gen, uint64_t now) {
        if (!live || pending.active || id == None) return false;
        auto& r = get(id, gen, now);
        if (now < r.next_scan || now < r.next_any) return false;
        r.next_scan = now + 750;
        return true;
    }
    int choose(uint32_t id, uint32_t gen, const Item* items, int count, const Context& c, uint64_t now) {
        if (!live || pending.active || now < get(id, gen, now).next_any) return -1;
        const auto& r = get(id, gen, now);
        int best = -1, score = -1;
        for (int i = 0; i < std::min(count, 32); ++i) {
            const auto f = family(items[i].spell);
            if (f == NoFamily || now < r.next[f]) continue;
            const int p = priority(items[i], c);
            if (p > score) {
                best = i;
                score = p;
            }
        }
        return best;
    }
    void reserve(int slot, uint32_t id, uint32_t gen, uint32_t release_epoch, uint32_t target, uint32_t target_gen,
                 const Item& item, uint64_t now) {
        auto& r = get(id, gen, now);
        r.next_any = now + 3000;
        r.next[family(item.spell)] = now + cooldown(family(item.spell));
        pending = {true, slot, id, gen, release_epoch, target, target_gen, item, now + 1500};
    }
    bool blocks(uint32_t id, uint32_t gen, uint64_t now) const {
        if (pending.active && pending.actor == id) return true;
        for (const auto& r : record)
            if (r.id == id && r.generation == gen && now < r.hold_until) return true;
        return false;
    }
};
}
