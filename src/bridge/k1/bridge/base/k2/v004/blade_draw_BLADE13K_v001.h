#pragma once
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <intrin.h>

// Do not replace or clear the approved native swing history. The native selector 004AA035..004AA052 skips the model
// blade when count >= 2 (or simple mode is off). Render that original pass unchanged, then the native model blade with
// a temporary selector. No ring samples/ages/indices, part visibility, scale, item power, animation, or JA state are
// changed.
namespace kja_blade13k {
using Draw = void(__thiscall*)(uintptr_t, uint32_t);
inline Draw original = nullptr;
inline bool enabled = true, faulted = false;
inline DWORD owner_thread = 0;
inline bool (*player_part)(uintptr_t) = nullptr;
inline void (*report)(const char*) = nullptr;
inline bool needs_blade(int simple, short count) {
    return !simple || count >= 2;
}

// Shared by the live wrapper and the offline harness. The first call sees the exact native history and selector.
// Restore the two temporary values even if the extra native draw raises SEH; let that exception propagate to its owner.
inline void draw_with_blade(Draw draw, uintptr_t part, uint32_t arg, short& count, int& simple, bool allowed) {
    draw(part, arg);
    if (!allowed || !needs_blade(simple, count)) return;
    const short saved_count = count;
    const int saved_simple = simple;
    alignas(16) unsigned char fp[512];
    _fxsave(fp);
    __try {
        count = 1;
        simple = 1;
        draw(part, arg);
    } __finally {
        count = saved_count;
        simple = saved_simple;
        _fxrstor(fp);
    }
}

// Per object/model state, so alternating single/staff/NPC part counts cannot toggle one global log latch. Bounded,
// allocation-free, game-thread only.
struct Changes {
    struct Entry {
        uintptr_t gob = 0, model = 0;
        int value = 0;
        uint32_t frame = 0;
    };
    Entry entries[128]{};
    bool changed(uintptr_t gob, uintptr_t model, int value, uint32_t frame) {
        Entry* slot = nullptr;
        Entry* oldest = &entries[0];
        for (auto& e : entries) {
            if (e.gob == gob && e.model == model) {
                slot = &e;
                break;
            }
            if (!e.gob) {
                oldest = &e;
            } else if (oldest->gob && uint32_t(frame - e.frame) > uint32_t(frame - oldest->frame))
                oldest = &e;
        }
        if (slot) {
            const bool change = slot->value != value;
            slot->value = value;
            slot->frame = frame;
            return change;
        }
        if (!value) return false; // no entry for ordinary non-saber attachments
        *oldest = {gob, model, value, frame};
        return true;
    }
};
inline Changes ring_changes, draw_changes;

inline void __fastcall dispatch(uintptr_t part, uintptr_t, uint32_t arg) {
    bool allowed = false;
    alignas(16) unsigned char fp[512];
    _fxsave(fp);
    __try {
        if (enabled && !faulted && GetCurrentThreadId() == owner_thread && player_part && player_part(part)) {
            const short count = *reinterpret_cast<short*>(part + 0x3bc);
            const short head = *reinterpret_cast<short*>(part + 0x3b8), tail = *reinterpret_cast<short*>(part + 0x3ba);
            const float scale = *reinterpret_cast<float*>(part + 0x24);
            allowed = *reinterpret_cast<uintptr_t*>(part) == 0x98af4c && *reinterpret_cast<int*>(0x9f652c) != 0 &&
                      count >= 0 && count <= 20 && head >= 0 && head < 20 && tail >= 0 && tail < 20 &&
                      std::isfinite(scale) && scale > 0.f && scale <= 8.f;
            if (allowed && needs_blade(*reinterpret_cast<int*>(0x9f6394), count)) {
                const uintptr_t gob = *reinterpret_cast<uintptr_t*>(part + 0x40);
                const uintptr_t model = *reinterpret_cast<uintptr_t*>(gob + 0x84);
                if (draw_changes.changed(part, model, 1, 0) && report) {
                    char line[256];
                    std::snprintf(line, sizeof line,
                                  "BLADE13K solid_pass part=%p gob=%p history_count=%d native_history=unchanged",
                                  reinterpret_cast<void*>(part), reinterpret_cast<void*>(gob), int(count));
                    report(line);
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        allowed = false;
        faulted = true;
        if (report) report("BLADE13K qualification fault; extra blade pass disabled; native draw retained");
    }
    _fxrstor(fp);
    if (!allowed) {
        original(part, arg);
        return;
    }
    draw_with_blade(original, part, arg, *reinterpret_cast<short*>(part + 0x3bc), *reinterpret_cast<int*>(0x9f6394),
                    true);
}

inline bool install() {
    // DllMain's full exact-image gate remains mandatory. Additional pins cover the complete nine-byte prologue (no
    // relative operands), selector and ABI.
    const uintptr_t site = 0x4a9ea0;
    const unsigned char prologue[] = {0x55, 0x8b, 0xec, 0x81, 0xec, 0xe4, 0x0f, 0, 0};
    const unsigned char selector[] = {0x0f, 0xbf, 0x82, 0xbc, 3, 0, 0, 0x83, 0xf8, 2, 0x0f, 0x8d, 0xf3, 5, 0, 0};
    if (original) return true;
    if (std::memcmp(reinterpret_cast<void*>(site), prologue, sizeof prologue) ||
        std::memcmp(reinterpret_cast<void*>(0x4aa035), "\x83\x3d\x94\x63\x9f\x00\x00", 7) ||
        std::memcmp(reinterpret_cast<void*>(0x4aa048), selector, sizeof selector) ||
        std::memcmp(reinterpret_cast<void*>(0x4b05c6), "\x8b\xe5\x5d\xc2\x04\x00", 6) ||
        *reinterpret_cast<uintptr_t*>(0x98af4c + 0x64) != site)
        return false;
    auto code = static_cast<unsigned char*>(VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!code) return false;
    std::memcpy(code, prologue, sizeof prologue);
    code[9] = 0xe9;
    const uint32_t back = uint32_t(site + 9 - reinterpret_cast<uintptr_t>(code + 14));
    std::memcpy(code + 10, &back, 4);
    DWORD old = 0;
    if (!VirtualProtect(code, 32, PAGE_EXECUTE_READ, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    FlushInstructionCache(GetCurrentProcess(), code, 32);
    if (!VirtualProtect(reinterpret_cast<void*>(site), sizeof prologue, PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    original = reinterpret_cast<Draw>(code);
    unsigned char jump[9] = {0xe9, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90};
    const uint32_t offset = uint32_t(reinterpret_cast<uintptr_t>(&dispatch) - (site + 5));
    std::memcpy(jump + 1, &offset, 4);
    std::memcpy(reinterpret_cast<void*>(site), jump, sizeof jump);
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(site), sizeof prologue, old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), sizeof prologue);
    return true;
}
inline void configure(bool want, DWORD thread, bool (*qualify)(uintptr_t), void (*sink)(const char*)) {
    enabled = want;
    owner_thread = thread;
    player_part = qualify;
    report = sink;
    const bool ready = !want || install();
    if (!ready) enabled = false;
    if (report) {
        char line[192];
        std::snprintf(line, sizeof line,
                      "BLADE13K config v001 steady_blade=%d ready=%d scope=lit_JA_player native_trails=unchanged",
                      int(want), int(ready));
        report(line);
    }
}
} // namespace kja_blade13k
