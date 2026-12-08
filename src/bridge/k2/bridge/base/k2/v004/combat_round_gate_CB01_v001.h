#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
// Exact x86 entry detour. The five stolen bytes are whole, non-relative instructions: push ebp; mov ebp,esp; push -1.
// Never install on another site. Installed once on the game thread; retained until process exit, like the KPM DLL.
namespace kja_cb_gate {
using Roll = void(__thiscall*)(uintptr_t, uintptr_t, int, int);
inline Roll original = nullptr;
inline bool (*suppress)(uintptr_t) = nullptr;
inline void (*observed)(uintptr_t, uintptr_t) = nullptr; // Observe after the existing roll, no extra detour
inline uint8_t* trampoline = nullptr;
inline void __fastcall dispatch(uintptr_t self, uintptr_t, uintptr_t target, int forced, int result) {
    if (suppress && suppress(self)) {
        forced = 1;
        result = 4;
    } // native MISS; initializes the record normally
    original(self, target, forced, result);
    if (observed) observed(self, target);
}
inline bool install(uintptr_t site) {
    if (original) return true;
    const uint8_t expected[5] = {0x55, 0x8b, 0xec, 0x6a, 0xff};
    if (memcmp(reinterpret_cast<void*>(site), expected, 5)) return false;
    auto code = static_cast<uint8_t*>(VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!code) return false;
    memcpy(code, expected, 5);
    code[5] = 0xe9;
    const uint32_t back = uint32_t(site + 5 - reinterpret_cast<uintptr_t>(code + 10));
    memcpy(code + 6, &back, 4);
    DWORD old = 0;
    if (!VirtualProtect(code, 16, PAGE_EXECUTE_READ, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    FlushInstructionCache(GetCurrentProcess(), code, 16);
    if (!VirtualProtect(reinterpret_cast<void*>(site), 5, PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    original = reinterpret_cast<Roll>(code);
    trampoline = code;
    uint8_t jump[5] = {0xe9};
    const uint32_t offset = uint32_t(reinterpret_cast<uintptr_t>(&dispatch) - (site + 5));
    memcpy(jump + 1, &offset, 4);
    memcpy(reinterpret_cast<void*>(site), jump, 5);
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(site), 5, old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), 5);
    return true;
}
}
// K2's "surface of the part a ray hit" (0x455860) reads part->node->model (+8) and the model's surface table (+0xB8)
// without a check; a hit on geometry whose node carries no model was a null read at 0x451E2A (Nihilus arena, Force
// destruction's ground burst). This is the same function with the checks: such a hit reports surface 0. The function
// takes no stack arguments and returns in eax, so the entry jump replaces it whole.
namespace kja_surface357 {
inline volatile long refused = 0;
inline bool installed = false;
inline void (*note)(const char*, ...) = nullptr;
inline uint32_t __fastcall surface(uintptr_t self, uintptr_t) {
    uintptr_t node = 0, model = 0;
    __try {
        node = *reinterpret_cast<uintptr_t*>(self + 4);
        model = node ? *reinterpret_cast<uintptr_t*>(node + 8) : 0;
        if (model && (*reinterpret_cast<uint8_t*>(model + 0x4c) & 0x7f) == 2) {
            const uintptr_t table = *reinterpret_cast<uintptr_t*>(model + 0xb8);
            if (table) return *reinterpret_cast<uint32_t*>(table + *reinterpret_cast<uint32_t*>(node + 4) * 4);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    if (InterlockedIncrement(&refused) <= 8 && note)
        note("SURFACE357 no_surface part=%08x node=%08x model=%08x count=%ld", unsigned(self), unsigned(node),
             unsigned(model), refused);
    return 0;
}
inline bool install() {
    if (installed) return true;
    const uintptr_t site = 0x455860;
    const uint8_t expected[9] = {0x55, 0x8b, 0xec, 0x83, 0xec, 0x0c, 0x89, 0x4d, 0xf4};
    if (memcmp(reinterpret_cast<void*>(site), expected, 9)) return false;
    DWORD old = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(site), 5, PAGE_EXECUTE_READWRITE, &old)) return false;
    uint8_t jump[5] = {0xe9};
    const uint32_t offset = uint32_t(reinterpret_cast<uintptr_t>(&surface) - (site + 5));
    memcpy(jump + 1, &offset, 4);
    memcpy(reinterpret_cast<void*>(site), jump, 5);
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(site), 5, old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), 5);
    installed = true;
    return true;
}
}
// CSWCObject::GetCameraFollowPart (0x7ED450) reads the object's animation base (+0x68) without a check; the K1 star map
// dialog camera asked an object with no model (null read at 0x7ED468). Same function with the check: an object with no
// model gives the player's follow part. Thiscall, no stack arguments, returns in eax, so the entry jump replaces it
// whole.
namespace kja_camfollow364 {
inline volatile long refused = 0;
inline bool installed = false;
inline void (*note)(const char*, ...) = nullptr;
inline uintptr_t part_of(uintptr_t object) {
    const uintptr_t base = object ? *reinterpret_cast<uintptr_t*>(object + 0x68) : 0;
    if (!base) return 0;
    const uintptr_t vt = *reinterpret_cast<uintptr_t*>(base);
    if (!vt) return 0;
    using Get = uintptr_t(__thiscall*)(uintptr_t, int);
    return (*reinterpret_cast<Get*>(vt + 8))(base, 0xff);
}
inline uintptr_t __fastcall follow(uintptr_t self, uintptr_t) {
    __try {
        if (self && *reinterpret_cast<uintptr_t*>(self + 0x68)) return part_of(self);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    uintptr_t player = 0, part = 0;
    __try {
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
        const uintptr_t client = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
        using Client = uintptr_t(__thiscall*)(uintptr_t);
        player = client ? reinterpret_cast<Client>(0x73f450)(client) : 0;
        if (player && player != self) part = part_of(player);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        part = 0;
    }
    if (InterlockedIncrement(&refused) <= 8 && note)
        note("CAMFOLLOW364 no_model object=%08x player=%08x part=%08x count=%ld", unsigned(self), unsigned(player),
             unsigned(part), refused);
    return part;
}
inline bool install() {
    if (installed) return true;
    const uintptr_t site = 0x7ed450;
    const uint8_t expected[12] = {0x55, 0x8b, 0xec, 0x51, 0x89, 0x4d, 0xfc, 0x68, 0xff, 0x00, 0x00, 0x00};
    if (memcmp(reinterpret_cast<void*>(site), expected, 12)) return false;
    DWORD old = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(site), 5, PAGE_EXECUTE_READWRITE, &old)) return false;
    uint8_t jump[5] = {0xe9};
    const uint32_t offset = uint32_t(reinterpret_cast<uintptr_t>(&follow) - (site + 5));
    memcpy(jump + 1, &offset, 4);
    memcpy(reinterpret_cast<void*>(site), jump, 5);
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(site), 5, old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), 5);
    installed = true;
    return true;
}
}
