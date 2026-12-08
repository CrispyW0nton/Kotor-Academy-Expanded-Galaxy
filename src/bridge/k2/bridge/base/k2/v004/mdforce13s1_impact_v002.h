#pragma once
// Include after CB01 and TESTKIT01 in the exact-EXE/game-thread bridge root.
#include "mdforce13s1_config_v002.h"
namespace kja_mdforce13s1_native {
namespace tn = kja_testkit_native;
// nwscript.nss actions 109 ReflexSave and 98 d6. Explicit arguments avoid OBJECT_SELF defaults. The existing idle-VM
// guard prevents script re-entry.
inline bool pop_int(const tn::Vm& v, int& result) {
    return reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &result) != 0;
}
// Force Push's ReflexSave action only. No damage action, roll, cast signal or effect.
inline bool push_reflex(uint32_t caster, uint32_t victim, int dc, int& save) {
    save = -1;
    if (dc < 1 || dc > 100) return false;
    tn::Vm v{};
    if (tn::open(v) != tn::Open::ok || tn::depth(v) != 0) return false;
    bool ok = false;
    __try {
        const auto* table = reinterpret_cast<const uintptr_t*>(v.table);
        if (table[109] >= 0x401000 && table[109] < 0x9a0000)
            ok = tn::push_object(v, caster) && tn::push_int(v, 0) && tn::push_int(v, dc) &&
                 tn::push_object(v, victim) && tn::run(v, 109, 4) >= 0 && pop_int(v, save) && tn::depth(v) == 0 &&
                 save >= 0 && save <= 2;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, 0);
    if (!ok) save = -1;
    return ok;
}
inline bool roll(uint32_t caster, uint32_t victim, int dc, int& save, int& damage) {
    save = -1;
    damage = 0;
    if (dc < 1 || dc > 100) return false;
    tn::Vm v{};
    if (tn::open(v) != tn::Open::ok || tn::depth(v) != 0) return false;
    const int depth = tn::depth(v);
    bool ok = false;
    __try {
        const auto* table = reinterpret_cast<const uintptr_t*>(v.table);
        if (table[109] >= 0x401000 && table[109] < 0x9a0000 && table[98] >= 0x401000 && table[98] < 0x9a0000) {
            // ReflexSave(object oCreature, int nDC, int nSaveType, object oSaveVersus).
            ok = tn::push_object(v, caster) && tn::push_int(v, 15) && tn::push_int(v, dc) &&
                 tn::push_object(v, victim) && tn::run(v, 109, 4) >= 0 && pop_int(v, save) && tn::depth(v) == depth &&
                 save >= 0 && save <= 2;
            // Immunity (2) and a successful save (1) both negate impact damage.
            if (ok && save == 0)
                ok = tn::push_int(v, 2) && tn::run(v, 98, 1) >= 0 && pop_int(v, damage) && tn::depth(v) == depth &&
                     damage >= 2 && damage <= 12;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, depth);
    if (!ok) {
        save = -1;
        damage = 0;
    }
    return ok;
}
}
