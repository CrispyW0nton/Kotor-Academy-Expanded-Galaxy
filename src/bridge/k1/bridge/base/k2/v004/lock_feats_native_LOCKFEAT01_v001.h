#pragma once
#include "race_package_native_RACE01_v005.h"
#include "../../protocol/kja_lock_feats_LOCKFEAT01_v001.h"
namespace kja_lock_feats_native {
inline uint32_t read_flags(uintptr_t creature, uint32_t weapon, const int* ids) {
    __try {
        const unsigned char entry[] = {0x55, 0x8b, 0xec, 0x83, 0xec, 0x08, 0x89, 0x4d,
                                       0xf8, 0xc7, 0x45, 0xfc, 0,    0,    0,    0};
        if (memcmp(reinterpret_cast<const void*>(0x6b83f0), entry, sizeof entry) != 0 ||
            *reinterpret_cast<const uint8_t*>(creature + 8) != 5)
            return 0;
        const auto stats = *reinterpret_cast<const uintptr_t*>(creature + 0x1198);
        if (!stats) return 0;
        const auto has = reinterpret_cast<int(__thiscall*)(uintptr_t, uint16_t)>(0x6b83f0);
        const kja_lock_feats::Feats f{has(stats, uint16_t(ids[0])) != 0, has(stats, uint16_t(ids[1])) != 0,
                                      has(stats, uint16_t(ids[2])) != 0, has(stats, uint16_t(ids[3])) != 0,
                                      has(stats, uint16_t(ids[4])) != 0};
        return kja_lock_feats::pack(0, weapon, f);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
// Direct read-only CSWSCreatureStats::HasFeat, MATCH100 0x6B83F0. This avoids the PC-only VM facade and samples the
// controlled companion/NPC's actual stats.
inline uint32_t sample(DWORD thread, uint32_t epoch, uintptr_t creature, uint32_t weapon) {
    const kja_race_native::Gate gate{thread, true, true};
    if (!epoch || !creature || !kja_race_native::context(gate) ||
        kja_lock_feats::family(weapon) == kja_lock_feats::None)
        return 0;
    static uint32_t resolved_epoch = 0;
    static bool ready = false;
    static int ids[5]{};
    static ULONGLONG retry_after = 0;
    if (resolved_epoch != epoch) {
        resolved_epoch = epoch;
        ready = false;
        retry_after = 0;
    }
    if (!ready) {
        const auto now = GetTickCount64();
        if (now < retry_after) return 0;
        retry_after = now + 1000;
        const char* labels[] = {"FINESSE_LIGHTSABERS", "FINESSE_MELEE_WEAPONS", "WEAPON_PROF_LIGHTSABER",
                                "WEAPON_PROF_MELEE_WEAPONS", "PROFICIENCY_ALL"};
        for (int i = 0; i < 5; ++i) {
            if (!kja_race_native::label_id(gate, "feat", labels[i], ids[i]) || ids[i] < 0 || ids[i] > 65535) return 0;
            for (int j = 0; j < i; ++j)
                if (ids[j] == ids[i]) return 0;
        }
        ready = true;
    }
    return read_flags(creature, weapon, ids);
}
}
