// Shared-owner OBSERVER entry only. Retained S1 forwarding geometry; no installer or model replacement path.
#pragma once
#include <windows.h>
#include <cstddef>
#include <cstdint>
namespace kja_hair_observer_shim {
// No installer here. At site entry S: ref, FE, type. Reserve a new 12-byte arg vector and a 16-byte invocation-local
// CResRef below S. Original args and original CResRef stay intact. Native ret12 leaves ESP=S-16; LEA +28 restores the
// original post-call S+12. No global replacement buffer, depth counter, post-callback, or native retry.
struct Frame {
    uint32_t edi, esi, ebp, pushad_esp, ebx, edx, ecx, eax, eflags;
    uint32_t args[3];
    char replacement[16];
    uint32_t original_args[3];
};
static_assert(offsetof(Frame, args) == 36 && offsetof(Frame, replacement) == 48 && offsetof(Frame, original_args) == 64,
              "pushad/site frame");
using Subscriber = void(__cdecl*)(Frame*);
inline Subscriber subscriber = nullptr;
inline uintptr_t resume_address = 0x0085b50f;
inline constexpr uintptr_t site_address = 0x0085b50a;
inline constexpr unsigned char stolen[5] = {0x8b, 0x42, 0x78, 0xff, 0xd0};
#if defined(_MSC_VER) && defined(_M_IX86)
__declspec(naked) inline void detour() {
    // clang-format off
    __asm {
        lea esp,[esp-28]
        pushfd
        pushad
        mov eax,[esp+64]
        mov [esp+36],eax
        mov eax,[esp+68]
        mov [esp+40],eax
        mov eax,[esp+72]
        mov [esp+44],eax
        // Preserve x87/MMX/XMM/MXCSR as well as GPRs and flags around subscriber.
        mov ebx,esp
        sub esp,528
        and esp,0xfffffff0
        mov [esp+512],ebx
        fxsave [esp]
        cmp dword ptr [subscriber],0
        je done
        push ebx
        call dword ptr [subscriber]
        add esp,4
    done:
        // Observer-only: copied args always return to the original native vector.
        mov ebx,[esp+512]
        mov eax,[ebx+64]
        mov [ebx+36],eax
        mov eax,[ebx+68]
        mov [ebx+40],eax
        mov eax,[ebx+72]
        mov [ebx+44],eax
        fxrstor [esp]
        mov esp,[esp+512]
        popad
        popfd
        // Exact two stolen instructions, once. Retain native EAX/output flags.
        mov eax,[edx+0x78]
        call eax
        lea esp,[esp+28]
        jmp dword ptr [resume_address]
    }
    // clang-format on
}
#endif
} // namespace kja_hair_observer_shim
