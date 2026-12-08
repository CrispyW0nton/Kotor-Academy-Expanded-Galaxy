#pragma once
#include "interact_approach_INTFIX01_v001.h"

namespace kja_intfix01 {
// Verified against Steam 817494, image base 0x400000. Existing bridge EXE gate runs first. These bytes also guard the
// native entry against an in-process detour.
constexpr uintptr_t set_approach = 0x007ceb80;
inline bool enabled = false;
inline Watchdog watchdog;

inline bool qualified() {
    constexpr unsigned char entry[] = {0x55, 0x8b, 0xec, 0x83, 0xec, 0x24, 0x89, 0x4d,
                                       0xdc, 0x8b, 0x45, 0xdc, 0x8b, 0x4d, 0x08};
    __try {
        return std::memcmp(reinterpret_cast<const void*>(set_approach), entry, sizeof(entry)) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

struct NativeApproach {
    ApproachSample sample{};
    uintptr_t gui = 0;
};

inline NativeApproach inspect(const kja_script::Sample& scene) {
    NativeApproach result;
    if (kja_script::reason(scene, true) != KJA_SCRIPT_APPROACH || scene.gui || scene.pause || scene.party ||
        scene.no_world)
        return result;
    __try {
        using kja_int03::field;
        kja_int03::Native n;
        if (!kja_int03::native(n) || n.pid != scene.player_id || n.area == kja_int03::none ||
            field<uint8_t>(n.ci, 0x1cc) != 0 || (field<uint32_t>(n.ci, 0x384) & 1) != 0)
            return result;
        using ClientState = int(__thiscall*)(uintptr_t);
        if (reinterpret_cast<ClientState>(0x00740330)(n.cl)) return result; // native server pause

        result.gui = field<uintptr_t>(n.ci, 0x40);
        if (!result.gui || field<uint32_t>(result.gui, 0xcc) != 1) return result;

        const auto queue = kja_int03::queue(n);
        if (!queue.valid || queue.dead) return result;
        // A zero opcode is not proof the linked list is empty.
        const auto list = field<uintptr_t>(n.player, 0x100);
        auto& s = result.sample;
        s.empty = !list || !field<uintptr_t>(list, 0);
        s.actor = n.pid;
        s.area = n.area;
        for (unsigned i = 0; i < 3; ++i) s.feet[i] = field<float>(n.player, 0x94 + 4 * i);
        s.eligible = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
    return result;
}

inline bool clear(const NativeApproach&) {
    // An empty controlled-player queue cannot establish ownership of GUI+0xcc. 347 has no generation token on that
    // native flag. Leave it to the native owner.
    return false;
}
}
