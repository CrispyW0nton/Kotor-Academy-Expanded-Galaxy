#pragma once
#include "sion_arena_SION01_v001.h"
#include "sionboss13q_policy_v002.h"
#include "testkit_native_TESTKIT01_v001.h"
#include "rage_present_RAGEANIM01_v001.h" // revive arms the forcerage presentation watch
#include <cstring>
// Existing exact-EXE-gated game thread only; reuse qualified VM primitives. No new detour.
namespace kja_sion01_native {
namespace tn = kja_testkit_native;
inline bool local_bool(const tn::Vm& v, unsigned id, int index, int& value) {
    const int depth = tn::depth(v);
    bool ok = false;
    __try {
        ok = tn::push_int(v, index) && tn::push_object(v, id) && tn::run(v, 679, 2) >= 0 &&
             reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &value) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, depth);
    return ok;
}
inline kja_sion01::Floor inspect(unsigned id, int hp, const char* module) {
    if (kja_sion13q::cfg.enabled && kja_sion13q::floor_hook) {
        bool handled = false;
        const auto d = kja_sion13q::floor_hook(id, hp, module, handled);
        if (handled) return d;
    }
    if (!module || (std::strcmp(module, "plcaa") && std::strcmp(module, "kja_foundry")) || hp <= 0)
        return kja_sion01::Floor::none;
    tn::Vm v{};
    if (tn::open(v) != tn::Open::ok) return kja_sion01::Floor::none;
    int opted = 0, busy = 0;
    if (!local_bool(v, id, 62, opted) || !opted || !local_bool(v, id, 63, busy)) return kja_sion01::Floor::none;
    return kja_sion01::floor(true, opted != 0, busy != 0, hp);
}
inline bool revive(unsigned id) {
    if (kja_sion13q::cfg.revival && kja_sion13q::actor(id) && kja_sion13q::revive_hook)
        return kja_sion13q::revive_hook(id);
    tn::Vm v{};
    if (tn::open(v) != tn::Open::ok) return false;
    char name[] = "kja_si_rev";
    tn::ExoStr res{name, 10};
    __try {
        reinterpret_cast<int(__thiscall*)(uintptr_t, tn::ExoStr*, unsigned, int)>(0x6fd8d0)(v.vm, &res, id, 1);
        kja_rageanim::watch_npc(id); // Play the retail rage clip on his released body when state 0x28AE starts
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}
