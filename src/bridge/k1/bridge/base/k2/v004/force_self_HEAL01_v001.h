#pragma once
// GP1110 HEAL01, source only. Included after KJA_THROW_LOG and CB01. Read-only receipts at two exact native CALL sites.
// No script invocation, effect construction, FP write, replay or queue cancellation is added here. Retail SHA is
// already qualified by the native root before configure.
#include <windows.h>
#include <cstdint>
#include <cstring>
#include "wrist_rocket_push_wire.h"
namespace kja_heal01 {
constexpr uint32_t none = 0x7f000000u;
inline bool self_actions = true, enabled = false, faulted = false, installed = false;
inline DWORD thread = 0;
template <class T> inline T get(uintptr_t p, unsigned o) {
    return *reinterpret_cast<const T*>(p + o);
}
inline uintptr_t creature(uint32_t id) {
    const auto app = get<uintptr_t>(0xa1b4a4, 0), srv = app ? get<uintptr_t>(app, 8) : 0;
    return srv ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x51c100)(srv, id) : 0;
}
inline int fp(uintptr_t c) {
    const auto st = get<uintptr_t>(c, 0x1198);
    return st ? int(get<int16_t>(st, 0x130)) + int(get<int16_t>(st, 0x132)) : -1;
}
struct Sample {
    uint32_t id = none;
    int hp = 0, fp = 0, total = 0, tagged = 0;
    bool valid = false;
};
struct Record {
    bool active = false;
    uint32_t seq = 0, actor = none, area = none, spell = ~0u;
    unsigned cost_calls = 0, cost_ok = 0, scripts = 0;
    uint64_t elapsed = 0, deadline = 0;
    char script[17]{};
    Sample before[3]{};
};
// Scope the original paid script invocation, including native unwind and nested dispatch.
inline uint32_t fdInvoking = 0, fdReturned = 0;
inline void (*aj308Cost)(uintptr_t, uint32_t, int, int, int) = nullptr;
inline uint32_t (*aj308Enter)(uintptr_t, uint32_t, int) = nullptr;
inline void (*aj308Finish)(uint32_t, uint32_t, bool) = nullptr;
inline uint32_t aj308Invoking{};
inline void aj308CloseImpact(uint32_t id, uint32_t ticket, bool ok) {
    if (ticket && aj308Finish) __try {
            aj308Finish(id, ticket, ok);
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
inline Record record;
inline uint32_t serial = 0;
inline uint64_t last_ms = 0;
inline void (*destruction_presentation)(uint32_t actor, uint32_t area, uint32_t seq) = nullptr;
inline void (*wrist_push_presentation)(uint32_t actor, uint32_t area, uint32_t seq) = nullptr;
inline Sample sample(uint32_t id, uint32_t area, uint32_t spell, uint32_t creator) {
    Sample s;
    s.id = id;
    if (id == none) return s;
    const auto c = creature(id);
    if (!c || get<uint32_t>(c, 0x90) != area) return s;
    s.hp = reinterpret_cast<int16_t(__thiscall*)(uintptr_t, int)>(get<uintptr_t>(get<uintptr_t>(c, 0), 0x9c))(c, 0);
    s.fp = fp(c);
    s.total = get<int>(c, 0x14c);
    const auto effects = get<uintptr_t>(c, 0x148);
    if (s.total < 0 || s.total > 4096 || (!effects && s.total)) return s;
    for (int i = 0; i < s.total; ++i) {
        const auto e = get<uintptr_t>(effects, unsigned(i) * 4);
        if (e && get<uint32_t>(e, 0x18) == creator && get<uint32_t>(e, 0x1c) == spell) ++s.tagged;
    }
    s.valid = true;
    return s;
}
inline void fault() {
    faulted = true;
    record.active = false;
    KJA_THROW_LOG("HEAL01 audit read_fault native_forwarding=unchanged receipts=incomplete");
}
inline bool observing() {
    return enabled && !faulted && installed && GetCurrentThreadId() == thread;
}
inline bool matches(uintptr_t c, uint32_t spell) {
    return observing() && record.active && c && get<uint32_t>(c, 4) == record.actor &&
           get<uint32_t>(c, 0x90) == record.area && spell == record.spell;
}
inline void states(const char* stage) {
    for (const auto& b : record.before)
        if (b.id != none) {
            const auto a = sample(b.id, record.area, record.spell, record.actor);
            KJA_THROW_LOG(
                "HEAL01 state seq=%u spell=%u stage=%s target=%08x valid=%d hp=%d->%d fp=%d->%d tagged=%d->%d total=%d->%d",
                record.seq, record.spell, stage, b.id, int(b.valid && a.valid), b.hp, a.hp, b.fp, a.fp, b.tagged,
                a.tagged, b.total, a.total);
        }
}
inline void finish(const char* why) {
    if (!record.active) return;
    KJA_THROW_LOG(
        "HEAL01 result seq=%u spell=%u actor=%08x reason=%s cost_calls=%u cost_ok=%u script_calls=%u script=%s effect_proof=state_lines",
        record.seq, record.spell, record.actor, why, record.cost_calls, record.cost_ok, record.scripts, record.script);
    states(why);
    record.active = false;
}
inline void begin(uint32_t actor, uint32_t area, uint32_t spell, uint32_t window) {
    if (!observing()) return;
    __try {
        // A new cast may follow a short self cast before its audit grace ends. Close the old receipt without ever
        // cancelling/replaying its action.
        finish("next_cast");
        record = {};
        record.active = true;
        record.seq = ++serial;
        record.actor = actor;
        record.area = area;
        record.spell = spell;
        record.deadline = uint64_t(window) + 2000;
        last_ms = GetTickCount64();
        record.before[0] = sample(actor, area, spell, actor);
        const auto app = get<uintptr_t>(0xa1b4a4, 0), cl = app ? get<uintptr_t>(app, 4) : 0;
        const auto pm = cl ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73fb90)(cl) : 0;
        const auto srv = app ? get<uintptr_t>(app, 8) : 0;
        unsigned n = 1;
        for (int i = 0; pm && srv && i < 3 && n < 3; ++i) {
            const auto cc = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x7e5da0)(pm, i);
            const auto id =
                cc ? reinterpret_cast<uint32_t(__thiscall*)(uintptr_t, uint32_t)>(0x51c8b0)(srv, get<uint32_t>(cc, 4))
                   : none;
            bool duplicate = false;
            for (unsigned j = 0; j < n; ++j)
                if (record.before[j].id == id) duplicate = true;
            if (id != none && !duplicate) record.before[n++] = sample(id, area, spell, actor);
        }
        KJA_THROW_LOG(
            "HEAL01 queued seq=%u spell=%u actor=%08x area=%08x placement=%s impact=loaded_row cost=native_once",
            record.seq, spell, actor, area, self_actions ? "self_append" : "legacy_front");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault();
    }
}
inline void tick(bool live, bool paused, uint32_t actor, uint32_t area) {
    const auto now = GetTickCount64();
    const auto dt = last_ms && now >= last_ms ? now - last_ms : 0;
    last_ms = now;
    if (!observing() || !record.active) return;
    __try {
        if (!live || actor != record.actor || area != record.area) {
            finish("context_changed");
            return;
        }
        if (!paused) record.elapsed += dt;
        if (record.elapsed >= record.deadline) finish("deadline");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault();
    }
}
// DecrementSpellReadyCount(this, spell, class, level, metamagic, feat), ret 0x14.
using Cost = int(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
inline int __fastcall cost_dispatch(uintptr_t c, uintptr_t, uint32_t spell, uint32_t cls, uint32_t level, uint32_t meta,
                                    uint32_t feat) {
    bool watch = false;
    int before = -1;
    __try {
        watch = matches(c, spell);
        if (watch) before = fp(c);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault();
    }
    int ajBefore = -1;
    if (aj308Cost && observing() && c && spell == 317) __try {
            ajBefore = fp(c);
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    const int result =
        reinterpret_cast<Cost>(0x5818a0)(c, spell, cls, level, meta, feat); // exactly once, outside observer SEH
    if (aj308Cost && observing() && c) __try {
            aj308Cost(c, spell, result, ajBefore, spell == 317 ? fp(c) : -1);
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    if (watch && observing()) __try {
            ++record.cost_calls;
            if (result) ++record.cost_ok;
            KJA_THROW_LOG("HEAL01 cost seq=%u spell=%u call=%u native_return=%d fp=%d->%d debit=%d", record.seq, spell,
                          record.cost_calls, result, before, fp(c), before - fp(c));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault();
        }
    return result;
}
// Only the EventHandler event 8/0x13 RunScript CALL is patched. The native handler established +170/+1E4/+1E0 and owns
// the payload and its destruction. This observes the actual loaded impact resref; nested ExecuteScript calls inside a
// mod's NCS are not independently observed or invented.
using Script = int(__thiscall*)(uintptr_t, uintptr_t, uint32_t, int);
inline void (*impact_observer)(uintptr_t, uint32_t, int) = nullptr;

// Observe the actual native cast dispatch and effect stores. The pointer is scoped to the qualified VM call on the
// pinned game thread.
inline bool (*flame_player)(uint32_t) = nullptr;
struct FlameRun {
    uint32_t actor = none, area = none, target = none, spell = ~0u;
    unsigned serial = 0, created = 0;
    bool active = false;
};
inline FlameRun* active_flame = nullptr;
inline unsigned flame_serial = 0;
struct FlameBeam {
    unsigned count = 0, exact = 0;
    uint32_t source = none, spell = ~0u;
    int node = -1;
    float duration = 0;
    bool valid = false;
};
inline bool flame_row(uint32_t spell) {
    return spell == 312 || spell == 313;
}
inline FlameBeam flame_beam_on(const FlameRun& r) {
    FlameBeam b{};
    const auto target = creature(r.target);
    if (!target || get<uint32_t>(target, 0x90) != r.area) return b;
    const int count = get<int>(target, 0x14c);
    const auto list = get<uintptr_t>(target, 0x148);
    if (count < 0 || count > 4096 || (!list && count)) return b;
    b.valid = true;
    for (int i = 0; i < count; ++i) {
        const auto e = get<uintptr_t>(list, unsigned(i) * 4);
        // OnApplyBeam replaces the constructor's type 32 with type 30.
        if (!e || get<uint16_t>(e, 8) != 30 || get<uint32_t>(e, 0x18) != r.actor) continue;
        const int n = get<int>(e, 0x30);
        const auto p = get<uintptr_t>(e, 0x34);
        if (n < 3 || n > 4096 || !p || get<int>(p, 0) != 2053) continue;
        ++b.count;
        const auto row = get<uint32_t>(e, 0x1c);
        const auto src = get<uint32_t>(e, 0x78);
        const auto node = get<int>(p, 4);
        const bool exact = row == r.spell && src == r.actor && node == 0;
        if (exact) ++b.exact;
        if (b.count == 1 || (exact && b.exact == 1)) {
            b.source = src;
            b.spell = row;
            b.node = node;
            b.duration = get<float>(e, 0x0c);
        }
    }
    return b;
}
// Called from the existing FORCEFX01 effect-source hook after native SetObjectID.
inline void flame_beam_created(uintptr_t effect, int index, uint32_t source) {
    auto* r = active_flame;
    if (!r || !r->active || !observing() || index != 0 || source != r->actor || !effect ||
        get<uint16_t>(effect, 8) != 32 || get<uint32_t>(effect, 0x18) != r->actor ||
        get<uint32_t>(effect, 0x78) != source)
        return;
    const int n = get<int>(effect, 0x30);
    const auto p = get<uintptr_t>(effect, 0x34);
    if (n < 3 || n > 4096 || !p || get<int>(p, 0) != 2053) return;
    if (++r->created == 1)
        KJA_THROW_LOG(
            "FLAMETRACE141 construct seq=%u spell=%u visual=2053 actor=%08x target=%08x source=%08x node=%d miss=%d",
            r->serial, r->spell, r->actor, r->target, source, get<int>(p, 4), get<int>(p, 8));
}
inline int __fastcall script_dispatch(uintptr_t vm, uintptr_t, uintptr_t text, uint32_t actor, int valid) {
    bool watch = false;
    FlameRun flame{};
    FlameBeam before{};
    FlameRun* const previous = active_flame;
    __try {
        const auto c = creature(actor);
        const auto spell = c ? get<uint32_t>(c, 0x170) : ~0u;
        if (c && flame_row(spell) && observing() && flame_player && flame_player(actor)) {
            flame.actor = actor;
            flame.spell = spell;
            flame.area = get<uint32_t>(c, 0x90);
            flame.target = get<uint32_t>(c, 0x1e0);
            flame.serial = ++flame_serial;
            before = flame_beam_on(flame);
            char name[17]{};
            const auto p = get<const char*>(text, 0);
            const auto len = get<uint32_t>(text, 4);
            if (p && len && len <= 16) memcpy(name, p, len);
            KJA_THROW_LOG(
                "FLAMETRACE141 script_enter seq=%u spell=%u actor=%08x target=%08x area=%08x script=%s target_valid=%d beam_before=%u exact_before=%u",
                flame.serial, spell, actor, flame.target, flame.area, name, int(before.valid), before.count,
                before.exact);
            flame.active = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        KJA_THROW_LOG("FLAMETRACE141 inspect_fault actor=%08x", actor);
    }
    __try {
        const auto c = creature(actor);
        watch = matches(c, c ? get<uint32_t>(c, 0x170) : ~0u);
        if (watch) {
            const auto p = get<const char*>(text, 0);
            const auto len = get<uint32_t>(text, 4);
            record.script[0] = 0;
            if (p && len && len <= 16) {
                memcpy(record.script, p, len);
                record.script[len] = 0;
            }
            ++record.scripts;
            KJA_THROW_LOG("HEAL01 script_enter seq=%u spell=%u actor=%08x script=%s call=%u target=%08x", record.seq,
                          record.spell, actor, record.script, record.scripts, get<uint32_t>(c, 0x1e0));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault();
    }
    int result = 0;
    // Preserve the original call and propagate any native exception.
    const uint32_t priorFD = fdInvoking;
    const uint32_t invocation = watch && observing() && record.spell == 320 && record.scripts == 1 &&
                                        record.cost_calls == 1 && record.cost_ok == 1 &&
                                        !_stricmp(record.script, "kjfd_cast")
                                    ? record.seq
                                    : 0;
    fdInvoking = invocation;
    if (invocation) fdReturned = 0;
    const uint32_t ajPrior = aj308Invoking;
    uint32_t ajTicket = 0;
    if (aj308Enter && observing()) __try {
            ajTicket = aj308Enter(text, actor, valid);
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    aj308Invoking = ajTicket;
    if (flame.active) active_flame = &flame;
    if (impact_observer) impact_observer(text, actor, valid);
    __try {
        result = reinterpret_cast<Script>(0x6fd8d0)(vm, text, actor, valid);
    } __finally {
        active_flame = previous;
        fdInvoking = priorFD;
        aj308Invoking = ajPrior;
        aj308CloseImpact(actor, ajTicket, result != 0);
    }
    if (invocation && result && observing() && record.active && record.seq == invocation) fdReturned = invocation;
    if (flame.active && observing()) __try {
            const auto after = flame_beam_on(flame);
            KJA_THROW_LOG(
                "FLAMETRACE141 script_return seq=%u spell=%u actor=%08x target=%08x native_return=%d constructions=%u target_valid=%d beam=%u->%u exact=%u->%u source=%08x effect_spell=%u node=%d duration=%.3f",
                flame.serial, flame.spell, actor, flame.target, result, flame.created, int(after.valid), before.count,
                after.count, before.exact, after.exact, after.source, after.spell, after.node, double(after.duration));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            KJA_THROW_LOG("FLAMETRACE141 read_fault seq=%u spell=%u native_return=%d", flame.serial, flame.spell,
                          result);
        }
    if (watch && observing()) __try {
            KJA_THROW_LOG("HEAL01 script_return seq=%u spell=%u script=%s native_return=%d", record.seq, record.spell,
                          record.script, result);
            states("script_return");
            if (result && record.spell == 320 && record.scripts == 1 && record.cost_calls == 1 && record.cost_ok == 1 &&
                !_stricmp(record.script, "kjfd_cast") && destruction_presentation)
                destruction_presentation(record.actor, record.area, record.seq);
            if (result && record.spell == wrist_rocket_push::spell && record.scripts == 1 && record.cost_calls == 1 &&
                record.cost_ok == 1 && !_stricmp(record.script, "k_sp1_generic") && wrist_push_presentation)
                wrist_push_presentation(record.actor, record.area, record.seq);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault();
        }
    return result;
}
struct Site {
    uintptr_t at, target;
    uint8_t expected[5];
};
inline Site sites[2] = {{0x5ba9d6, reinterpret_cast<uintptr_t>(&cost_dispatch), {0xe8, 0xc5, 0x6e, 0xfc, 0xff}},
                        {0x56fce2, reinterpret_cast<uintptr_t>(&script_dispatch), {0xe8, 0xe9, 0xdb, 0x18, 0x00}}};
inline bool write(uintptr_t at, const uint8_t* bytes) {
    DWORD old = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(at), 5, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(reinterpret_cast<void*>(at), bytes, 5);
    DWORD ignored = 0;
    const bool restored = VirtualProtect(reinterpret_cast<void*>(at), 5, old, &ignored) != 0;
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(at), 5);
    return restored;
}
inline bool install(DWORD pinned_thread) {
    if (installed) return true;
    thread = pinned_thread;
    for (const auto& s : sites)
        if (memcmp(reinterpret_cast<const void*>(s.at), s.expected, 5)) return false;
    for (unsigned i = 0; i < 2; ++i) {
        const auto& s = sites[i];
        uint8_t bytes[5] = {0xe8};
        const uint32_t rel = uint32_t(s.target - s.at - 5);
        memcpy(bytes + 1, &rel, 4);
        if (!write(s.at, bytes)) {
            for (unsigned j = 0; j <= i; ++j) write(sites[j].at, sites[j].expected);
            return false;
        }
    }
    return installed = true;
}
} // namespace kja_heal01
