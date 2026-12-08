#pragma once
#include "hitbox_policy_HB01_v001.h"
#include "hkcombat187_actor_v001.h"
#include <cstring>
// Exact-EXE/game-thread gate belongs to Runtime::tick and bridge_v004. Re-resolve all native objects each snapshot. No
// pointers or native allocations survive this call; no base 2DA is installed or replaced.
namespace kja_hb {
#ifdef KJA_HB01_TEST_BIAS
inline constexpr uintptr_t kNativeBias = KJA_HB01_TEST_BIAS;
#else
inline constexpr uintptr_t kNativeBias = 0;
#endif
template <class T> inline T read(uintptr_t p, unsigned offset = 0) {
    return *reinterpret_cast<const T*>(p + offset);
}
struct ExoString {
    char* text;
    uint32_t length;
};
using Cell = bool(__thiscall*)(uintptr_t, int, const ExoString*, ExoString*); // 0071b1d0, returns AL
using Free = void(__thiscall*)(ExoString*);                                   // 00733780, game's allocator
inline bool cell(uintptr_t table, int row, const char* column, char (&out)[17]) {
    out[0] = 0;
    ExoString key{const_cast<char*>(column), uint32_t(strlen(column))}, value{};
    bool ok = false;
    // Free even if copying a bad cell faults; the outer size SEH drops the entity.
    __try {
        if (reinterpret_cast<Cell>(0x71b1d0 + kNativeBias)(table, row, &key, &value) && value.text) {
            const size_t n = strnlen(value.text, 17);
            if (n && n < 17 && strcmp(value.text, "****")) {
                memcpy(out, value.text, n);
                out[n] = 0;
                ok = true;
            }
        }
    } __finally {
        reinterpret_cast<Free>(0x733780 + kNativeBias)(&value);
    }
    return ok;
}
inline bool size(uintptr_t creature, float& radius, float& height, uint32_t& tag, unsigned* small_body_cm = nullptr) {
    if (small_body_cm) *small_body_cm = 0;
    radius = .4f;
    height = 1.8f;
    tag = 0xffffu;
    __try {
        if (!creature) return false;
        const uint16_t row = read<uint16_t>(creature, 0x1184);
        tag = row;
        const uintptr_t block = read<uintptr_t>(creature, 0x380);
        const float cre = block ? read<float>(block, 8) : 0.f, per = block ? read<float>(block, 4) : 0.f;
        const int category = read<int>(creature, 0x53c);
        uintptr_t rules = read<uintptr_t>(0xa1b4d0 + kNativeBias);
        uintptr_t arrays = rules ? read<uintptr_t>(rules, 0x130) : 0;
        uintptr_t table = arrays ? read<uintptr_t>(arrays, 0x10) : 0;
        char type[17]{}, body[17]{};
        if (table && cell(table, row, "modeltype", type)) {
            const bool b = same(type, "B");
            if (!cell(table, row, b ? "modela" : "race", body)) cell(table, row, b ? "race" : "modela", body);
        }
        const bool sameHkRig =
            row == hkcombat187::appearance && same(body, hkcombat187::model) && same(type, "F") && category == 3;
        const Size result = resolve(sameHkRig ? 538 : row, type, sameHkRig ? "p_hk47" : body, category, cre, per);
        radius = result.radius;
        height = result.height;
        if (small_body_cm) *small_body_cm = small_creature_radius_cm(type, body, result);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}
