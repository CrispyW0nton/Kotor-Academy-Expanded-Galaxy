#pragma once
#include "throw_trace_core_THROWNATIVE02_v001.h"
#include <windows.h>
#include <cstring>
// Opt-in observers. All five native calls are forwarded exactly once, unchanged. Includes are already at global scope
// in bridge_v004. This adapter is included after log inside its anonymous namespace, like the existing throw adapter.
#ifndef KJA_THROW_TRACE_LOG
#define KJA_THROW_TRACE_LOG(...) ((void)0)
#endif
namespace kja_throw_trace {
constexpr uintptr_t native_address(uintptr_t value) {
#ifdef KJA_THROW_TRACE_TEST_BIAS
    return value + KJA_THROW_TRACE_TEST_BIAS;
#else
    return value;
#endif
}
template <class T> inline T read(uintptr_t p, unsigned offset) {
    return *reinterpret_cast<const T*>(p + offset);
}
using Apply = int(__thiscall*)(uintptr_t, uintptr_t, uintptr_t, int);
using Schedule = int(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uintptr_t);
using Dice = int16_t(__thiscall*)(uintptr_t, uint32_t, uint32_t);
using Level = uint8_t(__thiscall*)(uintptr_t, int);
inline Level original_level = reinterpret_cast<Level>(native_address(0x6a4e00));
inline Apply original_throw = nullptr, original_damage = nullptr;
inline Schedule original_schedule = nullptr;
inline Dice original_dice = reinterpret_cast<Dice>(native_address(0x6a2000));
inline Ledger ledger;
inline Record* scope = nullptr; // points only to our fixed ledger, never to a game object
inline DWORD thread = 0;
inline bool enabled = false, faulted = false;
inline uint32_t mode = 0;
inline void (*on_wounded)(const Record&, const Hit&) = nullptr;
inline uint64_t last_clock = 0;
inline bool (*action_party51)(uint32_t) = nullptr;
inline bool observing() {
    return enabled && !faulted && GetCurrentThreadId() == thread;
}
inline uintptr_t server() {
    const auto a = read<uintptr_t>(native_address(0xa1b4a4), 0);
    return a ? read<uintptr_t>(a, 8) : 0;
}
inline bool identity(uint32_t& caster, uint32_t& area) {
    caster = area = invalid;
    const auto s = server();
    if (!s) return false;
    caster = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(native_address(0x51c8f0))(s);
    const auto c = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(native_address(0x51c100))(s, caster);
    if (!c) return false;
    area = read<uint32_t>(c, 0x90);
    return true;
}
inline bool health(uint32_t id, uint32_t area, int& result) {
    const auto s = server();
    if (!s) return false;
    const auto c = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(native_address(0x51c100))(s, id);
    if (!c || read<uint32_t>(c, 0x90) != area) return false;
    result = reinterpret_cast<int16_t(__thiscall*)(uintptr_t, int)>(read<uintptr_t>(read<uintptr_t>(c, 0), 0x9c))(c, 0);
    return true;
}
inline void fault() {
    faulted = true;
    KJA_THROW_TRACE_LOG("THROWNATIVE02 observer fault; native forwarding continues, results incomplete");
}
inline void result(Record& r, const char* status) {
    int total = 0;
    unsigned unknown = 0, duplicates = 0;
    for (unsigned i = 0; i < r.scheduled; ++i) {
        const auto& h = r.hits[i];
        total += h.native_total;
        unknown += h.returned && !h.hp_valid;
        duplicates += h.duplicate_entries;
    }
    KJA_THROW_TRACE_LOG(
        "throw result: trace=%u seq=%u row=%u count=%d counts=%d,%d,%d level=%d level_calls=%u effect_row=%u caster_row=%u impact_row=%u cast_target=%08x handler_row=%u row_source=%s caster=%08x target=%08x mode=%u status=%s type100=%d rolls=%u scheduled=%u queue_failed=%u delivered=%u targets_hit=%u native_total=%d hp_net_loss=%d hp_unknown=%u duplicate_entries=%u overflow=%d",
        r.token, r.sequence, r.spell, r.rolls ? r.dice[0] : -1, r.dice[0], r.dice[1], r.dice[2], r.effective_level,
        r.level_calls, r.effect_spell, r.caster_spell, r.impact_spell, r.cast_target, r.handler_row,
        r.applied ? (r.row_from_caster ? "caster_context" : "effect") : "request", r.caster, r.target, r.mode, status,
        int(r.applied), r.rolls, r.scheduled, r.queue_failed, r.delivered(), r.damaged_targets(), total, r.net_loss(),
        unknown, duplicates, int(r.overflow));
    r = {};
}
inline void queued(uint32_t sequence, uint32_t spell, uint32_t target, uint32_t window) {
    if (!observing()) return;
    __try {
        uint32_t caster, area;
        if (!identity(caster, area)) return;
        auto r = ledger.begin(sequence, caster, area, spell, target, mode, uint64_t(window) + 10000);
        if (r)
            KJA_THROW_TRACE_LOG("THROWNATIVE02 queued trace=%u seq=%u row=%u caster=%08x target=%08x area=%08x",
                                r->token, sequence, spell, caster, target, area);
        else
            KJA_THROW_TRACE_LOG("THROWNATIVE02 ledger full; queued seq=%u unobserved", sequence);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault();
    }
}
// Also runs when kja is off or Classic is selected, for the control comparison. Timeout is an observation deadline,
// never a cancellation or damage replay.
inline void tick(uint32_t current_mode, bool paused, uint64_t now, uint64_t frequency) {
    if (!observing()) return;
    __try {
        mode = current_mode;
        const auto dt = last_clock && now > last_clock && frequency ? (now - last_clock) * 1000 / frequency : 0;
        last_clock = now;
        ledger.advance(dt, paused);
        uint32_t caster, area;
        const bool valid = identity(caster, area);
        for (auto& r : ledger.records)
            if (r.used) {
                if (!valid || area != r.area ||
                    (caster != r.caster && (!r.action_party51 || current_mode != KJA_COMBAT_ACTION)))
                    result(r, "context_changed");
                else if (r.done())
                    result(r, "complete");
                else if (r.elapsed >= r.deadline)
                    result(r, r.applied ? "delivery_unobserved" : "type100_unobserved");
            }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault();
    }
}
inline Record* begin_throw(uintptr_t object, uintptr_t effect, int loading) {
    if (!observing()) return nullptr;
    __try {
        uint32_t player, area;
        if (!identity(player, area)) return nullptr;
        const auto caster = read<uint32_t>(object, 4);
        const bool party = caster != player;
        if (party && (loading || read<uint32_t>(object, 0x90) != area || !action_party51 || !action_party51(caster)))
            return nullptr;
        const uint32_t target = read<uint32_t>(effect, 0x78), effect_spell = read<uint32_t>(effect, 0x1c);
        const uint32_t caster_spell = read<uint32_t>(object, 0x1e4);
        const uint32_t impact_spell = read<uint32_t>(object, 0x170), cast_target = read<uint32_t>(object, 0x1e0);
        // 006784D0 leaves CGameEffect +1C at -1 even for native menu casts.
        // 005B96F0 / EventHandler case 8 set creature +1E4 for GetSpellId.
        // EventHandler 0056EFD0 sets +170 around RunScript, then resets it to -1. Require that active impact and its
        // target: +1E4 alone can be stale. Only use a recognized current Throw context when raw attribution is absent;
        // preserve every other effect spell, including modded IDs. No game write.
        const bool from_caster = effect_spell == 0xffffffffu && !loading && (caster_spell == 49 || caster_spell == 4) &&
                                 impact_spell == caster_spell && cast_target == target;
        const uint32_t spell = from_caster ? caster_spell : effect_spell;
        const auto integers = read<uintptr_t>(effect, 0x34);
        const bool have_integer = read<uint32_t>(effect, 0x30) > 0 && integers;
        const uint32_t handler_row = have_integer ? (read<int>(integers, 0) ? 4u : 49u) : 0xffffffffu;
        auto r = loading ? nullptr : ledger.pending(caster, area, spell, target);
        if (!r) r = ledger.begin(0, caster, area, spell, target, mode, 10000);
        if (!r) {
            KJA_THROW_TRACE_LOG("THROWNATIVE02 ledger full; native throw unobserved");
            return nullptr;
        }
        r->applied = true;
        r->action_party51 = party;
        r->effect_spell = effect_spell;
        r->caster_spell = caster_spell;
        r->row_from_caster = from_caster;
        r->impact_spell = impact_spell;
        r->cast_target = cast_target;
        r->handler_row = handler_row;
        KJA_THROW_TRACE_LOG(
            "THROWNATIVE02 type100 trace=%u seq=%u row=%u effect_row=%u caster_row=%u impact_row=%u cast_target=%08x handler_row=%u row_source=%s loading=%d caster=%08x area=%08x targets=%08x,%08x,%08x",
            r->token, r->sequence, spell, effect_spell, caster_spell, impact_spell, cast_target, r->handler_row,
            from_caster ? "caster_context" : "effect", loading, caster, area, target, read<uint32_t>(effect, 0x7c),
            read<uint32_t>(effect, 0x80));
        return r;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault();
        return nullptr;
    }
}
inline int __fastcall throw_dispatch(uintptr_t self, uintptr_t, uintptr_t object, uintptr_t effect, int loading) {
    if (!observing()) return original_throw(self, object, effect, loading);
    Record* previous = scope;
    Record* current = begin_throw(object, effect, loading);
    scope = current;
    int value = 0;
    __try {
        value = original_throw(self, object, effect, loading);
        if (current) current->handler_returned = true;
    } __finally {
        scope = previous;
    }
    return value;
}
// Observe the actual level call at 005A928A; never call it an extra time. Native consumes AL, multiplies by 0.5,
// truncates, then calls its own RNG.
inline uint8_t __fastcall level_dispatch(uintptr_t self, uintptr_t, int adjusted) {
    const uint8_t value = original_level(self, adjusted);
    if (observing() && scope) {
        scope->effective_level = value;
        ++scope->level_calls;
        KJA_THROW_TRACE_LOG("THROWNATIVE03 level trace=%u level=%u adjusted=%d", scope->token, unsigned(value),
                            adjusted);
    }
    return value;
}
// Replaces only the CALL at 005A92B0, not the shared dice entry. Its arguments, including the actual level-derived dice
// count, are recorded after the one roll.
inline int16_t __fastcall dice_dispatch(uintptr_t self, uintptr_t, uint32_t count, uint32_t sides) {
    const int16_t value = original_dice(self, count, sides);
    if (observing() && scope) {
        const auto i = scope->rolls++;
        if (i < 3) {
            scope->dice[i] = int(count & 255);
            scope->raw[i] = value;
        }
        KJA_THROW_TRACE_LOG("THROWNATIVE02 dice trace=%u count=%u sides=%u raw=%d", scope->token, count & 255,
                            sides & 255, int(value));
    }
    return value;
}
inline Hit* before_schedule(uint32_t days, uint32_t delay, uint32_t source, uint32_t target, uint32_t event,
                            uintptr_t effect) {
    if (!observing() || !scope || event != 5) return nullptr;
    __try {
        if (read<uint16_t>(effect, 8) != 0x26) return nullptr;
        const auto ints = read<uintptr_t>(effect, 0x34);
        if (read<uint32_t>(effect, 0x30) < 21 || !ints) {
            scope->overflow = true;
            return nullptr;
        }
        auto h = ledger.scheduled(*scope, read<uint64_t>(effect, 0), target, read<uint32_t>(effect, 0x18),
                                  read<int>(ints, 14 * 4));
        // Retail throw has zero days. Keep modded long-delay effects pending until an explicitly incomplete timeout
        // rather than claiming they were lost.
        if (!days && scope->deadline < uint64_t(delay) + 10000) scope->deadline = uint64_t(delay) + 10000;
        KJA_THROW_TRACE_LOG(
            "THROWNATIVE02 schedule trace=%u effect=%016llx source=%08x target=%08x creator=%08x days=%u delay_ms=%u native_total=%d flags19=%d flags20=%d",
            scope->token, read<uint64_t>(effect, 0), source, target, read<uint32_t>(effect, 0x18), days, delay,
            read<int>(ints, 14 * 4), read<int>(ints, 19 * 4), read<int>(ints, 20 * 4));
        return h;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault();
        return nullptr;
    }
}
// Optional observers live in the host TU. The event payload is only read before forwarding.
inline void (*ordinary_queue)(uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t, uintptr_t) = nullptr;
inline void (*ordinary_reject)() = nullptr;
inline unsigned (*ordinary_enter)(uintptr_t, uintptr_t, int) = nullptr;
inline void (*ordinary_return)(unsigned) = nullptr;
inline int __fastcall schedule_dispatch(uintptr_t self, uintptr_t, uint32_t days, uint32_t delay, uint32_t source,
                                        uint32_t target, uint32_t event, uintptr_t effect) {
    Hit* h = before_schedule(days, delay, source, target, event, effect);
    const auto site = reinterpret_cast<uintptr_t>(_ReturnAddress());
    const bool observe = observing() && ordinary_queue && !days;
    if (observe) ordinary_queue(site, source, target, event, delay, effect);
    const int value = original_schedule(self, days, delay, source, target, event, effect);
    if (!value && observe && ordinary_reject) ordinary_reject();
    // Native owns/frees the effect now. Only touch our scalar copy.
    if (h) {
        h->queued = value != 0;
        if (!value && scope) ++scope->queue_failed;
    }
    return value;
}
inline Hit* before_damage(uintptr_t object, uintptr_t effect, Record*& r) {
    r = nullptr;
    if (!observing()) return nullptr;
    __try {
        const auto area = read<uint32_t>(object, 0x90), target = read<uint32_t>(object, 4);
        auto h = ledger.find(read<uint64_t>(effect, 0), target, read<uint32_t>(effect, 0x18), area, r);
        if (!h) return nullptr;
        if (h->entered) {
            ++h->duplicate_entries;
            KJA_THROW_TRACE_LOG("THROWNATIVE02 duplicate native delivery trace=%u effect=%016llx (forwarded)", r->token,
                                h->effect);
            return nullptr;
        }
        h->entered = true;
        h->hp_valid = health(target, area, h->hp_before);
        KJA_THROW_TRACE_LOG(
            "THROWNATIVE02 damage_enter trace=%u effect=%016llx target=%08x native_total=%d hp_before=%d hp_valid=%d invulnerable=%d god=%d",
            r->token, h->effect, target, h->native_total, h->hp_before, int(h->hp_valid), read<int>(object, 0xfc),
            read<int>(native_address(0xa7e120), 0));
        return h;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault();
        return nullptr;
    }
}

// Bounded, opt-in damage telemetry through the already byte-gated OnApplyDamage observer. Never applies damage, changes
// dice, retries or debits FP. CGameEffect::SetCreator 005E5EA0 sets +18 creator/+1C spell. Missing spell attribution
// stays missing; it is NEVER guessed from the last cast.
inline bool force_damage_trace = false, force_damage_fault = false;
inline unsigned force_damage_remaining = 512, force_damage_serial = 0;
struct ForceDamageSample {
    bool captured = false, hp_valid = false, total_valid = false;
    unsigned serial = 0;
    uint64_t effect = 0;
    uint32_t creator = invalid, spell = 0xffffffffu, target = invalid, area = invalid;
    int hp_before = 0, total_slot14 = 0, invulnerable = 0, god = 0, loading = 0;
    // Native OnApplyDamage 005959E0 (MATCH100 W222) consumes slots0..14 as components/total,17 as damage-type mask,19
    // as already adjusted,20 as shield handling and optional21 as feedback suppression. Preserve raw values (-1 means
    // absent component); valid prefix prevents truncated/missing storage being reported as actual zero damage.
    uint32_t integer_count = 0;
    unsigned copied_integers = 0;
    int integer_slots[22]{};
};
inline ForceDamageSample force_damage_before(uintptr_t object, uintptr_t effect, int loading) {
    ForceDamageSample s{};
    if (!force_damage_trace || force_damage_fault || !force_damage_remaining || !observing()) return s;
    __try {
        if (!object || !effect || read<uint16_t>(effect, 8) != 0x26) return s;
        s.effect = read<uint64_t>(effect, 0);
        s.creator = read<uint32_t>(effect, 0x18);
        s.spell = read<uint32_t>(effect, 0x1c);
        s.target = read<uint32_t>(object, 4);
        s.area = read<uint32_t>(object, 0x90);
        s.loading = loading;
        s.hp_valid = health(s.target, s.area, s.hp_before);
        const auto n = read<uint32_t>(effect, 0x30);
        const auto ints = read<uintptr_t>(effect, 0x34);
        s.integer_count = n;
        if (n <= 4096 && ints) {
            s.copied_integers = n < 22 ? n : 22;
            for (unsigned i = 0; i < s.copied_integers; ++i) s.integer_slots[i] = read<int>(ints, i * 4);
            if (s.copied_integers >= 15) {
                s.total_slot14 = s.integer_slots[14];
                s.total_valid = true;
            }
        }
        s.invulnerable = read<int>(object, 0xfc);
        s.god = read<int>(native_address(0xa7e120), 0);
        s.serial = ++force_damage_serial;
        --force_damage_remaining;
        s.captured = true;
        KJA_THROW_TRACE_LOG(
            "FORCEAUDIT01 enter sample=%u effect=%016llx creator=%08x spell=%u target=%08x area=%08x mode=%u loading=%d total_slot14=%d total_valid=%d hp_before=%d hp_valid=%d invulnerable=%d god=%d attribution=%s remaining=%u",
            s.serial, s.effect, s.creator, s.spell, s.target, s.area, mode, s.loading, s.total_slot14,
            int(s.total_valid), s.hp_before, int(s.hp_valid), s.invulnerable, s.god,
            s.spell == 0xffffffffu ? "missing" : "effect", force_damage_remaining);
        // Capture only inputs, before native ownership can mutate/free effects. These are not reconstructed save rolls
        // or post-defense damage amounts.
        KJA_THROW_TRACE_LOG(
            "FORCEAUDIT02 inputs sample=%u effect=%016llx count=%u valid_prefix=%u raw_slots0_21=%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d type_slot=17 adjusted_slot=19 shield_slot=20 feedback_slot=21",
            s.serial, s.effect, s.integer_count, s.copied_integers, s.integer_slots[0], s.integer_slots[1],
            s.integer_slots[2], s.integer_slots[3], s.integer_slots[4], s.integer_slots[5], s.integer_slots[6],
            s.integer_slots[7], s.integer_slots[8], s.integer_slots[9], s.integer_slots[10], s.integer_slots[11],
            s.integer_slots[12], s.integer_slots[13], s.integer_slots[14], s.integer_slots[15], s.integer_slots[16],
            s.integer_slots[17], s.integer_slots[18], s.integer_slots[19], s.integer_slots[20], s.integer_slots[21]);
        if (!force_damage_remaining)
            KJA_THROW_TRACE_LOG(
                "FORCEAUDIT01 observation budget exhausted; native forwarding continues; later coverage incomplete");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        force_damage_fault = true;
        s.captured = false;
        KJA_THROW_TRACE_LOG("FORCEAUDIT01 read fault; observer disabled; native forwarding continues");
    }
    return s;
}
inline void force_damage_after(const ForceDamageSample& s, int native_return) {
    if (!s.captured) return;
    __try {
        int after = 0;
        const bool valid = health(s.target, s.area, after) && s.hp_valid;
        // Delta is inclusive of any nested native effects, not a reconstructed spell formula. Pair enter/return
        // ordering when analyzing nested calls.
        KJA_THROW_TRACE_LOG(
            "FORCEAUDIT01 return sample=%u effect=%016llx spell=%u target=%08x native_return=%d hp_after=%d hp_valid=%d hp_net_loss=%d delta_scope=inclusive",
            s.serial, s.effect, s.spell, s.target, native_return, after, int(valid), valid ? s.hp_before - after : 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        force_damage_fault = true;
        KJA_THROW_TRACE_LOG("FORCEAUDIT01 return fault sample=%u; result incomplete; native forwarding unchanged",
                            s.serial);
    }
}

inline bool (*refuse_self_damage)(uintptr_t object, uintptr_t effect, int loading) = nullptr;
inline int (*ward_damage_dispatch)(Apply, uintptr_t, uintptr_t, uintptr_t, int) = nullptr;
inline int __fastcall damage_dispatch(uintptr_t self, uintptr_t, uintptr_t object, uintptr_t effect, int loading) {
    // The native ApplyEffect caller retains the normal instant-effect disposal.
    if (refuse_self_damage && refuse_self_damage(object, effect, loading)) return 1;
    Record* r = nullptr;
    Hit* h = before_damage(object, effect, r);
    const auto sample = force_damage_before(object, effect, loading);
    const auto ordinary = (observing() && ordinary_enter) ? ordinary_enter(object, effect, loading) : 0u;
    const int value = ward_damage_dispatch && observing()
                          ? ward_damage_dispatch(original_damage, self, object, effect, loading)
                          : original_damage(self, object, effect, loading);
    if (ordinary && ordinary_return) ordinary_return(ordinary);
    force_damage_after(sample, value);
    if (h) {
        __try {
            h->returned = true;
            h->return_qpc = kja_cb::now();
            h->hp_valid = health(h->target, r->area, h->hp_after) && h->hp_valid;
            if (on_wounded && !loading && h->hp_valid && h->hp_after > 0 && h->hp_after < h->hp_before)
                on_wounded(*r, *h);
            KJA_THROW_TRACE_LOG(
                "THROWNATIVE02 damage_return trace=%u effect=%016llx target=%08x native_return=%d hp_after=%d hp_valid=%d",
                r->token, h->effect, h->target, value, h->hp_after, int(h->hp_valid));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault();
        }
    }
    return value;
}
struct Hook {
    uintptr_t site, destination;
    unsigned size;
    uint8_t expected[6];
    uint8_t* trampoline = nullptr;
};
inline Hook hooks[5] = {
    {native_address(0x5a8860), reinterpret_cast<uintptr_t>(&throw_dispatch), 5, {0x55, 0x8b, 0xec, 0x6a, 0xff}},
    {native_address(0x51e170),
     reinterpret_cast<uintptr_t>(&schedule_dispatch),
     6,
     {0x55, 0x8b, 0xec, 0x83, 0xec, 0x24}},
    {native_address(0x5959e0), reinterpret_cast<uintptr_t>(&damage_dispatch), 5, {0x55, 0x8b, 0xec, 0x6a, 0xff}},
    {native_address(0x5a92b0), reinterpret_cast<uintptr_t>(&dice_dispatch), 5, {0xe8, 0x4b, 0x8d, 0x0f, 0x00}},
    {native_address(0x5a928a), reinterpret_cast<uintptr_t>(&level_dispatch), 5, {0xe8, 0x71, 0xbb, 0x0f, 0x00}}};
// All sites preflight before any write. Existing detours are rejected. Failure after a partial installation leaves
// forwarding-only wrappers until process exit.
inline bool install(DWORD pinned_thread) {
    if (enabled) return true;
    thread = pinned_thread;
    for (const auto& h : hooks)
        if (memcmp(reinterpret_cast<void*>(h.site), h.expected, h.size)) return false;
    for (unsigned i = 0; i < 3; ++i) {
        auto& h = hooks[i];
        h.trampoline = static_cast<uint8_t*>(VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        if (!h.trampoline) return false;
        memcpy(h.trampoline, h.expected, h.size);
        h.trampoline[h.size] = 0xe9;
        const auto back = uint32_t(h.site + h.size - reinterpret_cast<uintptr_t>(h.trampoline + h.size + 5));
        memcpy(h.trampoline + h.size + 1, &back, 4);
        DWORD old;
        if (!VirtualProtect(h.trampoline, 32, PAGE_EXECUTE_READ, &old)) return false;
        FlushInstructionCache(GetCurrentProcess(), h.trampoline, 32);
    }
    original_throw = reinterpret_cast<Apply>(hooks[0].trampoline);
    original_schedule = reinterpret_cast<Schedule>(hooks[1].trampoline);
    original_damage = reinterpret_cast<Apply>(hooks[2].trampoline);
    for (unsigned i = 0; i < 5; ++i) {
        auto& h = hooks[i];
        DWORD old;
        if (!VirtualProtect(reinterpret_cast<void*>(h.site), h.size, PAGE_EXECUTE_READWRITE, &old)) return false;
        uint8_t branch[6] = {uint8_t(i >= 3 ? 0xe8 : 0xe9), 0, 0, 0, 0, 0x90};
        const auto rel = uint32_t(h.destination - h.site - 5);
        memcpy(branch + 1, &rel, 4);
        memcpy(reinterpret_cast<void*>(h.site), branch, h.size);
        DWORD ignored;
        VirtualProtect(reinterpret_cast<void*>(h.site), h.size, old, &ignored);
        FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(h.site), h.size);
    }
    enabled = true;
    return true;
}
}
