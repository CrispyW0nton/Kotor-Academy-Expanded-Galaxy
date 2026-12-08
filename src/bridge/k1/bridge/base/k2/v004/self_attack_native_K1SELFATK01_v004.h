#pragma once
#include "self_attack_K1SELFATK01_v001.h"
#include "combat_native_CB01_v001.h"
#include <windows.h>
#include <cstring>

namespace kja_self_attack_native {
using kja_cb_native::field;
using namespace kja_self_attack;
inline DWORD game_thread;
inline bool active;
inline void (*report)(const char*, ...);
inline uint32_t reported[4096]{};
inline bool report_slot_used[4096]{};

inline bool on_thread() {
    return active && GetCurrentThreadId() == game_thread;
}

inline void first_trip(uint32_t id, const char* source, unsigned mask, unsigned groups) {
    if (!report) return;
    constexpr unsigned slots = sizeof(reported) / sizeof(reported[0]);
    unsigned index = (id * 2654435761u) & (slots - 1);
    for (unsigned n = 0; n < slots; ++n, index = (index + 1) & (slots - 1)) {
        if (report_slot_used[index]) {
            if (reported[index] == id) return;
            continue;
        }
        report_slot_used[index] = true;
        reported[index] = id;
        void* stack[8]{};
        CaptureStackBackTrace(1, 8, stack, nullptr);
        report("K1SELFATK01 first obj=%08x source=%s fields=%02x groups=%u stack=%p,%p,%p,%p,%p,%p,%p,%p", id, source,
               mask, groups, stack[0], stack[1], stack[2], stack[3], stack[4], stack[5], stack[6], stack[7]);
        return;
    }
}

// Verified for Steam Aspyr: CSWSObject::RunActions (005d56b0) receives noncreatures too. Check the object kind before
// reading creature-only fields.
inline bool creature(uintptr_t object) {
    return object && field<uint8_t>(object, 8) == 5 && field<uint32_t>(object, 4) != none;
}

struct QueueView {
    uint16_t groups[128]{};
    unsigned count = 0;
    bool complete = false, self_spell = false;
};

inline QueueView inspect_queue(uintptr_t actor, uint32_t id) {
    QueueView view{};
    const auto list = field<uintptr_t>(actor, 0x100);
    auto node = list ? field<uintptr_t>(list, 0) : 0;
    unsigned seen = 0;
    for (; node && seen < 128; node = field<uintptr_t>(node, 4), ++seen) {
        const auto action = field<uintptr_t>(node, 8);
        if (!action) return view;
        const auto op = field<uint32_t>(action, 0);
        // The layout and target offsets agree with ClearHostileActionsVersus.
        if ((op == 0xf && same_target(id, field<uint32_t>(action, 0x4c))) ||
            (op == 0x2e && same_target(id, field<uint32_t>(action, 0x44)))) {
            view.self_spell = true;
        }
        if (op != 0xc || !same_target(id, field<uint32_t>(action, 0x38))) continue;
        const auto group = field<uint16_t>(action, 0x6c);
        bool known = false;
        for (unsigned i = 0; i < view.count; ++i) known |= view.groups[i] == group;
        if (!known) view.groups[view.count++] = group;
    }
    view.complete = !node;
    return view;
}

inline void repair(uintptr_t actor, const char* source, bool weapon, bool cancel_groups) {
    if (!creature(actor)) return;
    const uint32_t id = field<uint32_t>(actor, 4);
    const auto round_ptr = field<uintptr_t>(actor, 0x10dc);
    Targets targets{field<uint32_t>(actor, 0x548),
                    field<uint32_t>(actor, 0x550),
                    field<uint32_t>(actor, 0x568),
                    field<uint32_t>(actor, 0x56c),
                    field<uint32_t>(actor, 0x17c),
                    none,
                    none};
    bool cast = false;
    if (round_ptr) {
        targets.pending_id = field<uint32_t>(round_ptr, 0xadc);
        targets.native_round_id = field<uint32_t>(round_ptr, 0xb20);
        cast = field<int>(round_ptr, 0xa88) != 0;
    }
    const bool stale = same_target(id, targets.attack_id) || same_target(id, targets.round_id) ||
                       same_target(id, targets.pending_id) || same_target(id, targets.native_round_id);
    if (!cancel_groups && !weapon && !stale && !same_target(id, targets.hostile_id)) return;
    const auto q = inspect_queue(actor, id);
    const bool weapon_context = (weapon || stale || q.count != 0) && q.complete && !q.self_spell && !cast;
    const unsigned fixed = repair_targets(id, targets, weapon_context);
    if (fixed & attack) field<uint32_t>(actor, 0x548) = targets.attack_id;
    if (fixed & kja_self_attack::round) field<uint32_t>(actor, 0x550) = targets.round_id;
    if (fixed & spell) field<uint32_t>(actor, 0x568) = targets.spell_id;
    if (fixed & item_spell) field<uint32_t>(actor, 0x56c) = targets.item_spell_id;
    if (fixed & hostile) field<uint32_t>(actor, 0x17c) = targets.hostile_id;
    if (fixed & pending) field<uint32_t>(round_ptr, 0xadc) = targets.pending_id;
    if (fixed & native_round) field<uint32_t>(round_ptr, 0xb20) = targets.native_round_id;
    const unsigned cancel = cancel_groups && q.complete ? q.count : 0;
    if (fixed || cancel || weapon) first_trip(id, source, fixed, cancel);
    // RunActions has not taken its iterator yet. Use the same native group remover as ClearHostileActionsVersus,
    // limited to self weapon actions.
    using RemoveGroup = void(__thiscall*)(uintptr_t, uint16_t);
    for (unsigned i = 0; i < cancel; ++i) reinterpret_cast<RemoveGroup>(0x53f6a0)(actor, q.groups[i]);
}

inline bool block_attack(uintptr_t actor, uint32_t target, const char* source) {
    if (!on_thread()) return false;
    bool block = false;
    __try {
        block = creature(actor) && same_target(field<uint32_t>(actor, 4), target);
        // Instant spells also reach DispatchWeaponAttack. The weapon call stops here while the original caller still
        // schedules spell impact.
        if (block) repair(actor, source, false, false);
        if (block) first_trip(target, source, 0, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return block;
}

inline bool refuse_queue(uintptr_t actor, uint32_t target) {
    return block_attack(actor, target, "queue");
}

inline void before_actions(uintptr_t actor) {
    if (!on_thread()) return;
    __try {
        repair(actor, "run_actions", false, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

struct EventContext {
    uintptr_t actor, effect;
    uint32_t caller;
};
inline EventContext queued_event{};
using Event = void(__thiscall*)(uintptr_t, int, uint32_t, uintptr_t, uint32_t, uint32_t);
inline Event original_event;
inline void __fastcall event_entry(uintptr_t actor, uintptr_t, int event_id, uint32_t caller, uintptr_t payload,
                                   uint32_t day, uint32_t time) {
    if (!on_thread() || event_id != 5) {
        original_event(actor, event_id, caller, payload, day, time);
        return;
    }
    const auto previous = queued_event;
    queued_event = {actor, payload, caller};
    __try {
        original_event(actor, event_id, caller, payload, day, time);
    } __finally {
        queued_event = previous;
    }
}

inline bool refuse_damage(uintptr_t actor, uintptr_t effect, int loading) {
    if (!on_thread() || !effect) return false;
    bool block = false;
    __try {
        if (!creature(actor)) return false;
        const uint32_t id = field<uint32_t>(actor, 4);
        const uint32_t creator = field<uint32_t>(effect, 0x18);
        if (!same_target(id, creator) || field<uint16_t>(effect, 8) != 38) return false;
        const auto count = field<uint32_t>(effect, 0x30);
        const auto values = field<const int*>(effect, 0x34);
        if (count != 22 || !values) return false;
        const bool queued = queued_event.actor == actor && queued_event.effect == effect;
        block = reject_damage({id, creator, field<uint32_t>(effect, 0x1c), queued_event.caller, count, 38,
                               field<uint16_t>(effect, 10), values[15], values[19], values[20], values[21], queued});
        if (block) {
            if (!loading) repair(actor, "damage", true, false);
            first_trip(id, "damage", 0, 0);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return block;
}

using Dispatch = void(__thiscall*)(uintptr_t, uint32_t, int, int, int, int, int, int);
inline Dispatch original_dispatch;
inline void __fastcall dispatch_entry(uintptr_t actor, uintptr_t, uint32_t target, int a, int b, int c, int d, int e,
                                      int f) {
    if (!block_attack(actor, target, "dispatch_weapon")) original_dispatch(actor, target, a, b, c, d, e, f);
}

using Retarget = void(__thiscall*)(uintptr_t, uint32_t, uintptr_t);
inline Retarget original_retarget;
inline void __fastcall retarget_entry(uintptr_t actor, uintptr_t, uint32_t target, uintptr_t action) {
    if (!block_attack(actor, target, "retarget")) original_retarget(actor, target, action);
}

struct Site {
    uintptr_t address, destination;
    uint8_t length, bytes[6];
    uint8_t* trampoline = nullptr;
    DWORD old = 0;
};

inline bool install(DWORD thread, void (*logger)(const char*, ...)) {
    if (active) return true;
    Site sites[]{{0x56efd0, reinterpret_cast<uintptr_t>(&event_entry), 5, {0x55, 0x8b, 0xec, 0x6a, 0xff}},
                 {0x6dacf0, reinterpret_cast<uintptr_t>(&dispatch_entry), 6, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x48}},
                 {0x6dac70, reinterpret_cast<uintptr_t>(&retarget_entry), 6, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x0c}}};
    for (const auto& site : sites)
        if (std::memcmp(reinterpret_cast<const void*>(site.address), site.bytes, site.length)) return false;
    bool ready = true;
    for (auto& site : sites) {
        auto* code = static_cast<uint8_t*>(VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        if (!code) {
            ready = false;
            break;
        }
        site.trampoline = code;
        std::memcpy(code, site.bytes, site.length);
        code[site.length] = 0xe9;
        const uint32_t back = uint32_t(site.address - reinterpret_cast<uintptr_t>(code) - 5);
        std::memcpy(code + site.length + 1, &back, sizeof(back));
        DWORD old = 0;
        if (!VirtualProtect(code, 16, PAGE_EXECUTE_READ, &old) ||
            !FlushInstructionCache(GetCurrentProcess(), code, 16)) {
            ready = false;
            break;
        }
    }
    if (ready) {
        for (auto& site : sites) {
            if (!VirtualProtect(reinterpret_cast<void*>(site.address), site.length, PAGE_EXECUTE_READWRITE,
                                &site.old)) {
                ready = false;
                break;
            }
        }
    }
    if (ready) {
        original_event = reinterpret_cast<Event>(sites[0].trampoline);
        original_dispatch = reinterpret_cast<Dispatch>(sites[1].trampoline);
        original_retarget = reinterpret_cast<Retarget>(sites[2].trampoline);
        game_thread = thread;
        report = logger;
        for (const auto& site : sites) {
            uint8_t jmp[6]{0xe9, 0, 0, 0, 0, 0x90};
            const uint32_t rel = uint32_t(site.destination - site.address - 5);
            std::memcpy(jmp + 1, &rel, sizeof(rel));
            std::memcpy(reinterpret_cast<void*>(site.address), jmp, site.length);
            FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<const void*>(site.address), site.length);
        }
    }
    // Restore in reverse order because the retarget and dispatch sites share a page.
    for (unsigned i = sizeof(sites) / sizeof(sites[0]); i != 0; --i) {
        const auto& site = sites[i - 1];
        DWORD ignored = 0;
        if (site.old) VirtualProtect(reinterpret_cast<void*>(site.address), site.length, site.old, &ignored);
        if (!ready && site.trampoline) VirtualFree(site.trampoline, 0, MEM_RELEASE);
    }
    active = ready;
    return ready;
}

// A completed load or changed active area gets one immediate sweep. RunActions repeats the same repair before native
// execution, including on NPCs.
inline void area_entry(bool unavailable) {
    static uint32_t previous_area = none;
    if (!on_thread()) return;
    if (unavailable) {
        previous_area = none;
        return;
    }
    __try {
        const auto server = kja_cb_native::server();
        if (!server) {
            previous_area = none;
            return;
        }
        using CurrentPc = uint32_t(__thiscall*)(uintptr_t);
        const uint32_t id = reinterpret_cast<CurrentPc>(0x51c8f0)(server);
        const auto pc = kja_cb_native::creature(server, id);
        if (!creature(pc)) {
            previous_area = none;
            return;
        }
        const auto area_id = field<uint32_t>(pc, 0x90);
        if (area_id == none || area_id == previous_area) return;
        using GetArea = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
        const auto area = reinterpret_cast<GetArea>(0x51c120)(server, area_id);
        if (!area) return;
        const auto ids = field<const uint32_t*>(area, 0x194);
        const int count = field<int>(area, 0x198);
        if (count < 0 || count > 65536 || (count && !ids)) return;
        previous_area = area_id;
        repair(pc, "load_or_area", false, true);
        for (int i = 0; i < count; ++i) {
            const auto member = ids[i];
            if (member == id || member == none) continue;
            const auto actor = kja_cb_native::creature(server, member);
            if (actor && field<uint32_t>(actor, 0x90) == area_id) repair(actor, "load_or_area", false, true);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
}
