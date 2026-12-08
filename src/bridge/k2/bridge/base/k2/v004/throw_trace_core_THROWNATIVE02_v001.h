#pragma once
#include <cstdint>
// Diagnostic ledger only. No decision here authorizes or synthesizes damage.
namespace kja_throw_trace {
constexpr uint32_t invalid = 0x7f000000u;
struct Hit {
    uint64_t effect = 0, return_qpc = 0;
    uint32_t target = invalid, creator = invalid;
    int native_total = 0, hp_before = 0, hp_after = 0;
    bool queued = false, entered = false, returned = false, hp_valid = false, classic_consumed = false;
    unsigned duplicate_entries = 0;
};
struct Record {
    bool used = false, applied = false, handler_returned = false, overflow = false;
    uint32_t token = 0, sequence = 0, caster = invalid, area = invalid, spell = 0, target = invalid, mode = 0;
    uint64_t elapsed = 0, deadline = 10000;
    unsigned rolls = 0, scheduled = 0, queue_failed = 0;
    // spell is attribution, not necessarily the raw effect's SpellId.
    uint32_t effect_spell = 0xffffffffu, caster_spell = 0xffffffffu, impact_spell = 0xffffffffu, cast_target = invalid,
             handler_row = 0xffffffffu;
    bool row_from_caster = false, action_party51 = false;
    int effective_level = -1;
    unsigned level_calls = 0;
    int dice[3]{}, raw[3]{};
    Hit hits[3]{};
    bool done() const {
        if (!applied || !handler_returned || overflow) return false;
        for (unsigned i = 0; i < scheduled; ++i)
            if (hits[i].queued && !hits[i].returned) return false;
        return true;
    }
    unsigned delivered() const {
        unsigned n = 0;
        for (const auto& h : hits) n += h.returned ? 1 : 0;
        return n;
    }
    unsigned damaged_targets() const {
        unsigned n = 0;
        for (unsigned i = 0; i < scheduled; ++i)
            if (hits[i].returned && hits[i].hp_valid && hits[i].hp_after < hits[i].hp_before) {
                bool seen = false;
                for (unsigned j = 0; j < i; ++j)
                    if (hits[j].target == hits[i].target && hits[j].returned && hits[j].hp_valid &&
                        hits[j].hp_after < hits[j].hp_before)
                        seen = true;
                if (!seen) ++n;
            }
        return n;
    }
    int net_loss() const {
        int n = 0;
        for (const auto& h : hits)
            if (h.returned && h.hp_valid) n += h.hp_before - h.hp_after;
        return n;
    }
};
struct Ledger {
    Record records[8]{};
    uint32_t serial = 0;
    Record* begin(uint32_t seq, uint32_t caster, uint32_t area, uint32_t spell, uint32_t target, uint32_t mode,
                  uint64_t timeout) {
        for (auto& r : records)
            if (!r.used) {
                r = {};
                r.used = true;
                r.token = ++serial;
                r.sequence = seq;
                r.caster = caster;
                r.area = area;
                r.spell = spell;
                r.target = target;
                r.mode = mode;
                r.deadline = timeout;
                return &r;
            }
        return nullptr;
    }
    Record* pending(uint32_t caster, uint32_t area, uint32_t spell, uint32_t target) {
        Record* best = nullptr;
        for (auto& r : records)
            if (r.used && !r.applied && r.caster == caster && r.area == area && r.spell == spell && r.target == target)
                if (!best || r.token < best->token) best = &r;
        return best;
    }
    Hit* scheduled(Record& r, uint64_t effect, uint32_t target, uint32_t creator, int total) {
        if (r.scheduled == 3) {
            r.overflow = true;
            return nullptr;
        }
        auto& h = r.hits[r.scheduled++];
        h.effect = effect;
        h.target = target;
        h.creator = creator;
        h.native_total = total;
        return &h;
    }
    Hit* find(uint64_t effect, uint32_t target, uint32_t creator, uint32_t area, Record*& record) {
        record = nullptr;
        for (auto& r : records)
            if (r.used && r.area == area)
                for (auto& h : r.hits)
                    if (h.effect == effect && h.target == target && h.creator == creator && h.queued) {
                        record = &r;
                        return &h;
                    }
        return nullptr;
    }
    void advance(uint64_t dt, bool paused) {
        if (!paused)
            for (auto& r : records)
                if (r.used) r.elapsed += dt;
    }
};
}
