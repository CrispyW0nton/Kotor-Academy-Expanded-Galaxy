#pragma once
#include "shield_runtime_SHIELD01_v001.h"
#include "items_native_IT01_v001.h"
// Existing exact-retail gate must call configure; no detours, mappings or new native ABI. All pointers are frame/call
// local. See research/shield01_v001/RE.md.
namespace kja_shield_native {
using kja_item_native::field;
struct Sample {
    bool actor_known = false, item_known = false, property_known = false, equipment_known = false;
    uint32_t equipped_mask = 0;
    uint32_t actor = kja_shield::None, area = kja_shield::None, epoch = 0, owner_epoch = 0;
    uint32_t item = kja_shield::None, property = ~0u, spell = ~0u, target = kja_shield::None;
    int32_t charges = -1;
    uint16_t uses = 0, cost = 0, type = 0;
    uint8_t available = 0, subtype = 0;
    char script[33]{};
    kja_shield::Pools pools{};
};
inline bool enabled = false, reading = false;
inline DWORD thread = 0;
inline uint32_t faults = 0, interval_ms = 250;
inline uint64_t serial = 0, last_poll = 0;
inline kja_shield::Budget budget;
inline Sample latest{};
inline void (*logger)(const char*, ...) = nullptr;
inline uint32_t (*epoch_source)() = nullptr;
inline uint32_t (*owner_source)(uint32_t) = nullptr;
inline bool ready() {
    return enabled && thread && GetCurrentThreadId() == thread && !reading && epoch_source;
}
inline void read_pools_unsafe(uintptr_t c, kja_shield::Pools& out) {
    out = {};
    // Same verified object/effect representation as GRIP01; never call the unchecked GetInteger accessor. No call-outs
    // while traversing the array.
    const int n = field<int>(c, 0x14c);
    const auto list = field<uintptr_t>(c, 0x148);
    if (n < 0 || n > int(kja_shield::MaxEffects) || (n && !list)) return;
    for (int i = 0; i < n; ++i) {
        const auto e = field<uintptr_t>(list, unsigned(i) * 4);
        if (!e) return;
        if (field<uint16_t>(e, 8) != 2) continue;
        const int ni = field<int>(e, 0x30);
        const auto ints = field<uintptr_t>(e, 0x34);
        if (ni < 5 || ni > 4096 || !ints) return;
        int32_t v[5];
        for (unsigned j = 0; j < 5; ++j) v[j] = field<int32_t>(ints, j * 4);
        if (!kja_shield::shield_resistance(2, ni, v)) continue;
        if (out.count == kja_shield::MaxPools) {
            out.truncated = true;
            continue;
        }
        auto& p = out.values[out.count++];
        p.id = field<uint64_t>(e, 0);
        p.creator = field<uint32_t>(e, 0x18);
        p.spell = field<uint32_t>(e, 0x1c);
        p.damage_flags = v[0];
        p.resistance = v[1];
        p.remaining = v[2];
        p.vulner_flags = v[3];
    }
    out.known = true;
}
inline Sample sample(uint32_t actor, uint32_t item, uint32_t property, uint32_t target) {
    Sample out{};
    if (!ready()) return out;
    reading = true;
    __try {
        __try {
            out.actor = actor;
            out.item = item;
            out.property = property;
            out.target = target;
            out.epoch = epoch_source();
            out.owner_epoch = owner_source ? owner_source(actor) : 0;
            const auto s = kja_item_native::server();
            const auto c = s ? kja_item_native::resolve(s, actor) : 0;
            if (c && field<uint32_t>(c, 4) == actor) {
                out.area = field<uint32_t>(c, 0x90);
                out.actor_known = true;
                read_pools_unsafe(c, out.pools);
                const auto it = item != kja_shield::None ? kja_item_native::resolve(s, item, true) : 0;
                if (it && field<uint32_t>(it, 0x14) == item) {
                    out.item_known = true;
                    out.charges = field<int32_t>(it, 0x298);
                    // Re-resolve the real slot contents in each sample. Do not reuse the bridge's previous-frame
                    // equipment revision after scripts.
                    const auto inventory = field<uintptr_t>(c, 0x1150);
                    if (inventory) {
                        out.equipment_known = true;
                        for (unsigned slot = 0; slot < 20; ++slot) {
                            const auto equipped = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(
                                0x6d0620)(inventory, 1u << slot);
                            if (equipped && field<uint32_t>(equipped, 0x14) == item) out.equipped_mask |= 1u << slot;
                        }
                    }
                    const auto prop =
                        property <= 255
                            ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x604260)(it, int(property))
                            : 0;
                    if (prop) {
                        out.property_known = true;
                        out.type = field<uint16_t>(prop, 0);
                        out.spell = field<uint16_t>(prop, 2);
                        out.cost = field<uint16_t>(prop, 6);
                        out.available = field<uint8_t>(prop, 12);
                        out.subtype = field<uint8_t>(prop, 17);
                        if (out.type == 10) {
                            out.uses = reinterpret_cast<uint16_t(__thiscall*)(uintptr_t, uint8_t)>(0x603b50)(
                                it, uint8_t(property));
                            const auto row = kja_item_native::row(out.spell);
                            const auto name = row ? field<const char*>(row, 0x38) : nullptr;
                            if (name) {
                                unsigned j = 0;
                                for (; j < 32 && name[j]; ++j) out.script[j] = name[j];
                                out.script[j] = 0;
                            }
                        }
                    }
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            out = {};
            ++faults;
        }
    } __finally {
        reading = false;
    }
    return out;
}
inline Sample sample_argument(uintptr_t c, uint32_t item, uint32_t property, uint32_t target) {
    Sample out{};
    if (!ready()) return out;
    __try {
        if (c) out = sample(field<uint32_t>(c, 4), item, property, target);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++faults;
    }
    return out;
}
inline void emit(const char* phase, const char* route, uint64_t token, const Sample& s, int result) {
    if (!ready() || !logger || !budget.take()) return;
    latest = s;
    logger(
        "SHIELD01 phase=%s route=%s token=%llu actor=%08x area=%08x epoch=%u owner_epoch=%u item=%08x property=%u spell=%u script=%s result=%d actor_known=%d item_known=%d property_known=%d equipment_known=%d equipped_mask=0x%x charges=%d uses=%u cost=%u available=%u pool_known=%d pool_count=%u truncated=%d effect_dispatch=unknown damage_input=unknown damage_final=unknown",
        phase, route, token, s.actor, s.area, s.epoch, s.owner_epoch, s.item, s.property, s.spell,
        s.script[0] ? s.script : "unknown", result, int(s.actor_known), int(s.item_known), int(s.property_known),
        int(s.equipment_known), s.equipped_mask, s.charges, unsigned(s.uses), unsigned(s.cost), unsigned(s.available),
        int(s.pools.known), s.pools.count, int(s.pools.truncated));
    if (s.pools.known)
        for (unsigned i = 0; i < s.pools.count; ++i) {
            if (!budget.take()) break;
            char b[256]{};
            kja_shield::format_pool(s.pools.values[i], b, sizeof(b));
            logger("SHIELD01 phase=%s route=%s token=%llu actor=%08x %s", phase, route, token, s.actor, b);
        }
}
inline bool same_context(const Sample& a, const Sample& b) {
    return a.actor_known && b.actor_known && a.actor == b.actor && a.area == b.area && a.epoch == b.epoch &&
           a.owner_epoch == b.owner_epoch;
}
inline void finish(const char* route, uint64_t token, const Sample& before, int result) {
    if (!ready() || !before.actor_known) return;
    const auto after = sample(before.actor, before.item, before.property, before.target);
    // Missing last-charge items remain unknown, never fabricate a zero count.
    if (!same_context(before, after)) {
        emit("invalidated", route, token, Sample{}, result);
        return;
    }
    if (before.item_known && after.item_known && before.item == after.item &&
        (before.equipment_known != after.equipment_known || before.equipped_mask != after.equipped_mask ||
         before.property_known != after.property_known || before.spell != after.spell || before.cost != after.cost ||
         before.subtype != after.subtype || strcmp(before.script, after.script))) {
        emit("item_identity_changed", route, token, after, result);
        return;
    }
    emit("returned", route, token, after, result);
}
inline uint64_t begin(const char* route, const Sample& s) {
    if (!ready()) return 0;
    const auto token = ++serial;
    emit("entered", route, token, s, -1);
    return token;
}
inline void poll(uint32_t actor) {
    if (!ready()) return;
    const auto now = GetTickCount64();
    if (now - last_poll < interval_ms) return;
    last_poll = now;
    const auto s = sample(actor, kja_shield::None, ~0u, kja_shield::None);
    if (!same_context(latest, s) || !(latest.pools == s.pools)) emit("sample", "player_poll", 0, s, -1);
}
inline void status() {
    if (logger)
        logger(
            "SHIELD01 status enabled=%d game_thread=%d records=%u dropped=%u faults=%u last_actor=%08x last_area=%08x last_epoch=%u pool_known=%d pools=%u capacity=see_effect_records native_activation_and_absorption_live=PENDING",
            int(enabled), int(GetCurrentThreadId() == thread), budget.used, budget.dropped, faults, latest.actor,
            latest.area, latest.epoch, int(latest.pools.known), latest.pools.count);
}
inline void configure(bool on, DWORD gt, void (*log)(const char*, ...), uint32_t (*epoch)(),
                      uint32_t (*owner)(uint32_t), uint32_t max_records, uint32_t cadence) {
    enabled = on;
    thread = gt;
    logger = log;
    epoch_source = epoch;
    owner_source = owner;
    budget.limit = max_records < 64 ? 64 : max_records > 16384 ? 16384 : max_records;
    interval_ms = cadence < 100 ? 100 : cadence > 5000 ? 5000 : cadence;
}
}
