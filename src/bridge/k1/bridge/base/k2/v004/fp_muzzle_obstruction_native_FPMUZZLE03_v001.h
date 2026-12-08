#pragma once
#include <windows.h>
#include <cstring>
#include "fp_muzzle_obstruction_FPMUZZLE03_v001.h"
namespace kja_fpmuzzle_native {
inline bool qualify_trace() {
    constexpr unsigned char expected[] = {0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x88, 0xe1, 0x94, 0x0, 0x64, 0xa1,
                                          0x0,  0x0,  0x0,  0x0,  0x50, 0x81, 0xec, 0xc0, 0x0,  0x0, 0x0,  0xa1};
    __try {
        return !std::memcmp(reinterpret_cast<void*>(0x52bb60), expected, sizeof expected);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Read-only native static-object/room obstruction; no waiver, mutation, damage, target selection or creature collision
// assertion. Caller freshly binds the native actor/area each query on the existing game thread.
inline kja_fpmuzzle::Obstruction trace(uintptr_t area, uint32_t actor, kja_fpmuzzle::V from, kja_fpmuzzle::V to) {
    using namespace kja_fpmuzzle;
    if (!area || !actor || !representable(from) || !representable(to) || !qualify_trace()) return {};
    if (length(to - from) < 1e-6) return {Clearance::clear, {}};
    const float a[3] = {float(from.x), float(from.y), float(from.z)}, b[3] = {float(to.x), float(to.y), float(to.z)};
    float hit[3] = {NAN, NAN, NAN};
    uint32_t blocker = 0x7f000000u;
    __try {
        using Fn = uint32_t(__thiscall*)(uintptr_t, const float*, const float*, float*, uint32_t*, uint32_t, uint32_t,
                                         uint32_t, uint32_t);
        const uint32_t clear = reinterpret_cast<Fn>(0x52bb60)(area, a, b, hit, &blocker, actor, 0x7f000000u, 0, 0);
        if (clear == 1) return {Clearance::clear, {}};
        if (clear != 0) return {};
        return {Clearance::blocked, {hit[0], hit[1], hit[2]}};
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
}
}
