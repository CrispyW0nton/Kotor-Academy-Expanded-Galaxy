#pragma once
// CURSOR01 x86 source hooks. The bridge's existing exact-EXE gate runs first.
#include <windows.h>
#include <intrin.h>
#include <cstring>
#include "cursor_policy_CURSOR01_v001.h"

namespace kja_cursor01_native {
inline DWORD thread = 0;
inline bool installed = false, have_hardware_policy = false, last_hardware_hide = false;
inline int render_hide = -1; // scoped to a render-time native UpdateCursor call
inline uintptr_t software_continue = 0x41174e, hardware_continue = 0x72e97b;
inline bool foreground_native() {
    const HWND w = *reinterpret_cast<HWND*>(0xa1b484);
    return w && GetForegroundWindow() == w && !IsIconic(w);
}
struct Io {
    bool (*requested)() = nullptr;
    bool (*foreground)() = foreground_native;
};
inline Io io;
struct Read {
    uint32_t operator()(uintptr_t p) const { return *reinterpret_cast<volatile uint32_t*>(p); }
};
inline bool hide_now(uintptr_t manager) {
    if (!installed || GetCurrentThreadId() != thread) return false;
    __try {
        return kja_cursor01::hide(
            kja_cursor01::sample(Read{}, io.requested && io.requested(), io.foreground(), manager));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// The hardware hook masks only UpdateCursor's stack-local desired value. It never writes
// g_SystemCursorVisibilityRequested (00A10234), its hide reasons, or calls ShowCursor itself. K2 owns its cache and
// balances ShowCursor normally.
inline int __cdecl hardware_policy() {
    alignas(16) unsigned char fp[512];
    _fxsave(fp);
    const bool hidden = render_hide < 0 ? hide_now(0) : render_hide != 0;
    last_hardware_hide = hidden;
    have_hardware_policy = true;
    _fxrstor(fp);
    return hidden ? 1 : 0;
}
inline int __cdecl software_policy(uintptr_t manager) {
    alignas(16) unsigned char fp[512];
    _fxsave(fp);
    const bool hidden = hide_now(manager);
    // WinMain's cursor update can precede menu input or the JKA toggle. Re-run its native decision at this draw
    // boundary only when our policy changed, so hardware menus and gameplay transition on the same rendered frame. No
    // saved engine pointers or hide ownership survive this call.
    if (installed && GetCurrentThreadId() == thread && (!have_hardware_policy || hidden != last_hardware_hide)) {
        // Use this exact draw sample, including an identity/read failure. A second read against a newly created manager
        // must not re-hide hardware while the old manager's menu is still being drawn.
        render_hide = hidden ? 1 : 0;
        __try {
            reinterpret_cast<void(__cdecl*)(float)>(0x72e8d0)(0.f);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            have_hardware_policy = false;
        }
        render_hide = -1;
    }
    _fxrstor(fp);
    return hidden ? 1 : 0;
}
inline __declspec(naked) void software_entry() {
    // clang-format off
    __asm pushfd
    __asm pushad
    __asm push dword ptr [ebp-0x4c]
    __asm call software_policy
    __asm add esp,4
    __asm test eax,eax
    __asm jz native_draw
    __asm popad
    __asm popfd
    __asm mov edx,dword ptr [ebp-0x4c]
    __asm cmp edx,edx // ZF=1 -> K2's original JE skips only its cursor scene
    __asm jmp dword ptr [software_continue]
    __asm native_draw:
    __asm popad
    __asm popfd
    __asm mov edx,dword ptr [ebp-0x4c]
    __asm cmp dword ptr [edx+0x20],0
    __asm jmp dword ptr [software_continue]
    // clang-format on
}
inline __declspec(naked) void hardware_entry() {
    // clang-format off
    __asm pushfd
    __asm pushad
    __asm call hardware_policy
    __asm test eax,eax
    __asm jz native_hardware
    __asm mov dword ptr [ebp-0x10],0
    __asm native_hardware:
    __asm popad
    __asm popfd
    __asm mov cl,byte ptr [ebp-0x10]
    __asm mov byte ptr [ebp-9],cl
    __asm jmp dword ptr [hardware_continue]
    // clang-format on
}
inline bool install(DWORD game_thread) {
    if (installed) return thread == game_thread;
    if (!game_thread || GetCurrentThreadId() != game_thread || !io.requested) return false;
    // Seven displaced bytes plus the untouched JE are checked. The replacement does not overlap Diligent's GUI-entry
    // hook at 004113A0 or any hf6ad hook.
    const unsigned char software[] = {0x8b, 0x55, 0xb4, 0x83, 0x7a, 0x20, 0x00, 0x74, 0x26};
    const unsigned char hardware[] = {0x8a, 0x4d, 0xf0, 0x88, 0x4d, 0xf7};
    if (std::memcmp(reinterpret_cast<void*>(0x411747), software, sizeof(software)) ||
        std::memcmp(reinterpret_cast<void*>(0x72e975), hardware, sizeof(hardware)))
        return false;
    DWORD old_software = 0, old_hardware = 0, ignored = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(0x411747), 7, PAGE_EXECUTE_READWRITE, &old_software)) return false;
    if (!VirtualProtect(reinterpret_cast<void*>(0x72e975), 6, PAGE_EXECUTE_READWRITE, &old_hardware)) {
        VirtualProtect(reinterpret_cast<void*>(0x411747), 7, old_software, &ignored);
        return false;
    }
    unsigned char sw[7] = {0xe9, 0, 0, 0, 0, 0x90, 0x90}, hw[6] = {0xe9, 0, 0, 0, 0, 0x90};
    const uint32_t sw_rel = uint32_t(reinterpret_cast<uintptr_t>(&software_entry) - 0x411747 - 5);
    const uint32_t hw_rel = uint32_t(reinterpret_cast<uintptr_t>(&hardware_entry) - 0x72e975 - 5);
    std::memcpy(sw + 1, &sw_rel, 4);
    std::memcpy(hw + 1, &hw_rel, 4);
    thread = game_thread;
    installed = true;
    have_hardware_policy = false;
    std::memcpy(reinterpret_cast<void*>(0x411747), sw, sizeof(sw));
    std::memcpy(reinterpret_cast<void*>(0x72e975), hw, sizeof(hw));
    VirtualProtect(reinterpret_cast<void*>(0x411747), 7, old_software, &ignored);
    VirtualProtect(reinterpret_cast<void*>(0x72e975), 6, old_hardware, &ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(0x411747), 7);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(0x72e975), 6);
    return true;
}
}
