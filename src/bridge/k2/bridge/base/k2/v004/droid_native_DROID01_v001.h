#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cmath>
// Game-thread/exact-EXE gates are the caller's. No object/model/clip/run pointer is retained between calls.
#ifndef KJA_DROID01_ADDRESS
#define KJA_DROID01_ADDRESS(address) (address)
#endif
namespace kja_droid_native {
template <class T> inline T& at(uintptr_t p, unsigned o = 0) {
    return *reinterpret_cast<T*>(p + o);
}
struct String {
    char* text;
    uint32_t length;
};
inline bool label_raw(uintptr_t table, int row, char (&out)[128]) {
    String key{const_cast<char*>("label"), 5}, value{};
    bool ok = false;
    __try {
        using Cell = bool(__thiscall*)(uintptr_t, int, const String*, String*);
        if (reinterpret_cast<Cell>(KJA_DROID01_ADDRESS(0x71b1d0))(table, row, &key, &value) && value.text) {
            const size_t n = strnlen(value.text, sizeof(out));
            if (n && n < sizeof(out) && strcmp(value.text, "****")) {
                memcpy(out, value.text, n);
                out[n] = 0;
                ok = true;
            }
        }
    } __finally {
        reinterpret_cast<void(__thiscall*)(String*)>(KJA_DROID01_ADDRESS(0x733780))(&value);
    }
    return ok;
}
inline bool appearance_label(uintptr_t creature, char (&out)[128]) {
    out[0] = 0;
    __try {
        const uintptr_t rules = at<uintptr_t>(KJA_DROID01_ADDRESS(0xa1b4d0)),
                        arrays = rules ? at<uintptr_t>(rules, 0x130) : 0;
        const uintptr_t table = arrays ? at<uintptr_t>(arrays, 0x10) : 0;
        return creature && table && label_raw(table, at<uint16_t>(creature, 0x1184), out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out[0] = 0;
        return false;
    }
}
struct Clip {
    char name[33]{}, model[33]{};
    uint64_t until = 0;
    bool active = false;
};
inline uintptr_t owned_run(uintptr_t gob, const Clip& lease) {
    if (!gob || !lease.active) return 0;
    const uintptr_t model = at<uintptr_t>(gob, 0x84);
    if (!model || _strnicmp(reinterpret_cast<const char*>(model + 8), lease.model, 32)) return 0;
    const unsigned count = at<unsigned>(gob, 0xe0);
    const uintptr_t list = at<uintptr_t>(gob, 0xdc);
    if (count > 512 || (!list && count)) return 0;
    for (unsigned i = 0; i < count; ++i) {
        const uintptr_t run = at<uintptr_t>(list, 4 * i), clip = run ? at<uintptr_t>(run) : 0;
        if (clip && at<unsigned>(run, 8) == 0x4b && !_stricmp(reinterpret_cast<const char*>(clip + 8), lease.name))
            return run;
    }
    return 0;
}
inline void stop_raw(uintptr_t gob, Clip& lease) {
    const uintptr_t run = owned_run(gob, lease);
    lease.active = false;
    if (!run) return;
    const uintptr_t transition = at<uintptr_t>(gob, 0x1a0);
    if (transition && at<uintptr_t>(transition, 0xc) == run) {
        at<uintptr_t>(transition, 0xc) = 0;
        reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(at<uintptr_t>(at<uintptr_t>(transition)))(transition, 1);
        at<uintptr_t>(gob, 0x1a0) = 0;
    }
    reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t)>(KJA_DROID01_ADDRESS(0x449170))(gob + 0xdc, run);
    reinterpret_cast<void(__cdecl*)(uintptr_t)>(KJA_DROID01_ADDRESS(0x9196fd))(run);
}
inline bool stop(uintptr_t gob, Clip& lease) {
    __try {
        stop_raw(gob, lease);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        lease = Clip{};
        return false;
    }
}
inline bool play(uintptr_t gob, const char* name, uint32_t duration_ms, uint64_t now, Clip& lease, float rate = 1.f) {
    __try {
        if (!gob || !name || !*name) return false;
        const uintptr_t model = at<uintptr_t>(gob, 0x84);
        if (!model) return false;
        const uintptr_t clip =
            reinterpret_cast<uintptr_t(__cdecl*)(uintptr_t, const char*)>(KJA_DROID01_ADDRESS(0x4dcf50))(model, name);
        // Native lookup can return "default" on a miss. Never accept that substitution.
        if (!clip || _stricmp(reinterpret_cast<const char*>(clip + 8), name)) return false;
        const float length = at<float>(clip, 0x50);
        if (!std::isfinite(length) || length <= .01f || length > 60.f) return false;
        stop_raw(gob, lease);
        if (!duration_ms) duration_ms = uint32_t(length * 1000.f / rate); // Retain the existing lease end calculation.
        const float speed = length / (float(duration_ms) * .001f);
        const uintptr_t vt = at<uintptr_t>(gob);
        reinterpret_cast<void(__thiscall*)(uintptr_t, const char*, float, unsigned, float)>(at<uintptr_t>(vt, 0x18))(
            gob, name, speed, 0x4b, .001f);
        std::strncpy(lease.name, name, 32);
        lease.name[32] = 0;
        memcpy(lease.model, reinterpret_cast<const void*>(model + 8), 32);
        lease.model[32] = 0;
        lease.until = now + duration_ms;
        lease.active = true;
        lease.active = owned_run(gob, lease) != 0;
        return lease.active;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        lease = Clip{};
        return false;
    }
}
}
