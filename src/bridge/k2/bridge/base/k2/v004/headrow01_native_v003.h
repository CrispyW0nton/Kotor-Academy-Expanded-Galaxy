#pragma once
#include "headrow01_override_v003.h"
#include <windows.h>
#include <cstring>
namespace kja_headrow01_native {
using Log = void (*)(const char*);
constexpr uintptr_t site = 0x0069804b, integer_site = 0x0085ac65;
constexpr uintptr_t alignment_site = 0x0085d719;
inline uintptr_t alignment_resume = 0x0085d720;
inline constexpr unsigned char alignment_before[7] = {0x0f, 0xbf, 0x55, 0x08, 0x83, 0xfa, 0x0a};
inline uintptr_t resume = 0x00698051, integer_resume = 0x0085ac6a;
inline constexpr unsigned char before[6] = {0x88, 0x91, 0x94, 0x11, 0x00, 0x00};
inline constexpr unsigned char integer_before[5] = {0x68, 0x10, 0x44, 0x9a, 0x00};
inline DWORD owner = 0;
inline bool installed = false;
inline unsigned refused_duplicates = 0;
inline void (*refresh_subscriber)(uintptr_t) = nullptr; // C4 supplies the sole appearance update owner.
inline void(__cdecl* duplicate_subscriber)(uintptr_t, uintptr_t) = nullptr; // KJA_HS1 copied with the head identity
struct Exo {
    const char* data;
    uint32_t size;
};
inline Exo field_name{kja_headrow03::key, sizeof(kja_headrow03::key) - 1};
struct Api {
    using Get = int(__thiscall*)(uintptr_t, const Exo*);
    using Set = void(__thiscall*)(uintptr_t, const Exo*, int, int);
    using Erase = void(__thiscall*)(uintptr_t, const Exo*, int);
    using Lookup = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
    Get get = reinterpret_cast<Get>(0x5e67d0);
    Set set = reinterpret_cast<Set>(0x5e6a00);
    Erase erase = reinterpret_cast<Erase>(0x5e6750);
    Lookup creature = reinterpret_cast<Lookup>(0x51c100);
    Lookup client_creature = reinterpret_cast<Lookup>(0x73f550);
    uintptr_t app_slot = 0xa1b4a4;
};
inline Api api;
inline bool ready() {
    return installed && kja_headrow01::enabled && GetCurrentThreadId() == owner && refresh_subscriber;
}
struct IO {
    int read(uintptr_t who) { return who ? api.get(who + 0x104, &field_name) : 0; }
    bool write(uintptr_t who, int value) {
        api.set(who + 0x104, &field_name, value, 0);
        return read(who) == value;
    }
    bool clear(uintptr_t who) {
        api.erase(who + 0x104, &field_name, 1);
        return read(who) == 0;
    }
    void byte(uintptr_t who, uint8_t value) { *reinterpret_cast<uint8_t*>(who + 0x1194) = value; }
    void refresh(uintptr_t who) { refresh_subscriber(who); }
};
inline int client_row_raw(uintptr_t who) {
    const auto id = kja_headrow03::server_id(*reinterpret_cast<uint32_t*>(who + 4));
    if (id == 0x7f000000) return -1;
    const auto app = *reinterpret_cast<uintptr_t*>(api.app_slot);
    const auto server = app ? *reinterpret_cast<uintptr_t*>(app + 8) : 0;
    const auto creature = server ? api.creature(server, id) : 0;
    IO io;
    return kja_headrow03::decode(io.read(creature));
}
inline int client_row(uintptr_t who) {
    if (!ready() || !who) return -1;
    __try {
        return client_row_raw(who);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
inline int __cdecl duplicate_allowed(int row) {
    const bool ok = kja_headrow01::duplicate_representable(kja_headrow01::enabled, row);
    if (!ok) ++refused_duplicates;
    return ok ? 1 : 0;
}
inline int duplicate_impl(uintptr_t target, uintptr_t source, int row) {
    IO io;
    const auto r = kja_headrow03::duplicate(true, io, target, source, row);
    if (duplicate_subscriber && r != kja_headrow03::Result::refused) duplicate_subscriber(target, source);
    if (r == kja_headrow03::Result::refused) ++refused_duplicates;
    return r == kja_headrow03::Result::replay ? 1 : 0;
}
inline int __cdecl dispatch(uintptr_t target, uintptr_t source, int row) {
    if (!ready()) return duplicate_allowed(row);
    __try {
        return duplicate_impl(target, source, row);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++refused_duplicates;
        return 0;
    }
}
// Preserve the original function's SEH frame, registers, flags and stack.
__declspec(naked) inline void guard() {
    // clang-format off
    __asm {
        pushfd
        pushad
        push dword ptr [ebp-10h]
        push dword ptr [ebp-14h]
        push ecx
        call dispatch
        add esp,0ch
        test eax,eax
        jz handled
        popad
        popfd
        mov byte ptr [ecx+1194h],dl
        jmp dword ptr [resume]
    handled:
        popad
        popfd
        jmp dword ptr [resume]
    }
    // clang-format on
}
// This is before the first heads.2da lookup, so model AND all native head texture columns see the full row. No
// descriptor/body row is substituted.
inline int __cdecl integer_row(uintptr_t descriptor) {
    if (!ready() || !descriptor) return -1;
    __try {
        const int row = client_row(*reinterpret_cast<uintptr_t*>(descriptor + 0x3c));
        // Native UpdateHeadModel otherwise reuses an existing FF head even after a mask-2 update. This is its existing
        // force-rebuild field.
        if (row >= 255) *reinterpret_cast<uint32_t*>(descriptor + 0x40) = 1;
        return row;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
__declspec(naked) inline void integer_guard() {
    // clang-format off
    __asm {
        pushfd
        pushad
        push dword ptr [ebp-21ch]
        call integer_row
        add esp,4
        cmp eax,255
        jl no_override
        mov dword ptr [ebp-90h],eax
    no_override:
        popad
        popfd
        push 9a4410h
        jmp dword ptr [integer_resume]
    }
    // clang-format on
}
// SetAppearanceAlignment independently resolves HEADTEX* from a byte or the target appearance. Use the same persistent
// row without changing body cells.
inline int __cdecl alignment_row(uintptr_t descriptor) {
    if (!ready() || !descriptor) return -1;
    __try {
        return client_row(*reinterpret_cast<uintptr_t*>(descriptor + 0x3c));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
__declspec(naked) inline void alignment_guard() {
    // clang-format off
    __asm {
        pushfd
        pushad
        push dword ptr [ebp-380h]
        call alignment_row
        add esp,4
        cmp eax,255
        jl alignment_native
        mov dword ptr [ebp-38h],eax
    alignment_native:
        popad
        popfd
        movsx edx,word ptr [ebp+8]
        cmp edx,0ah
        jmp dword ptr [alignment_resume]
    }
    // clang-format on
}
inline bool write_span(uintptr_t address, const unsigned char* bytes, size_t size) {
    DWORD old = 0, unused = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(address), size, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(reinterpret_cast<void*>(address), bytes, size);
    const bool protect = VirtualProtect(reinterpret_cast<void*>(address), size, old, &unused) != 0;
    const bool flush = FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(address), size) != 0;
    return protect && flush;
}
inline bool patch_span(uintptr_t address, const unsigned char* preimage, size_t size, uintptr_t target) {
    if (memcmp(reinterpret_cast<void*>(address), preimage, size)) return false;
    unsigned char after[8] = {0xe9, 0, 0, 0, 0, 0x90, 0x90, 0x90};
    const auto delta = uint32_t(target - address - 5);
    memcpy(after + 1, &delta, 4);
    if (write_span(address, after, size)) return true;
    write_span(address, preimage, size);
    return false;
}
inline bool apply_span(uintptr_t address) {
    return patch_span(address, before, 6, uintptr_t(&guard));
}
inline bool apply_integer_span(uintptr_t address) {
    return patch_span(address, integer_before, 5, uintptr_t(&integer_guard));
}
inline bool apply_alignment_span(uintptr_t address) {
    return patch_span(address, alignment_before, 7, uintptr_t(&alignment_guard));
}
inline bool install_impl() {
    if (memcmp(reinterpret_cast<void*>(site), before, 6) ||
        memcmp(reinterpret_cast<void*>(integer_site), integer_before, 5) ||
        memcmp(reinterpret_cast<void*>(alignment_site), alignment_before, 7))
        return false;
    if (!apply_integer_span(integer_site)) return false;
    if (!apply_alignment_span(alignment_site)) {
        write_span(integer_site, integer_before, 5);
        return false;
    }
    if (apply_span(site)) return true;
    write_span(alignment_site, alignment_before, 7);
    write_span(integer_site, integer_before, 5);
    return false;
}
// The bridge's exact-EXE gate precedes this call. OFF returns before any read, allocation or patch. Extension may parse
// before C4 starts; ready requires C4's subscription before touching a creature or overriding an integer row.
inline bool install(bool requested, DWORD thread, Log log) {
    if (!requested) return false;
    if (installed) return kja_headrow01::enabled;
    if (GetCurrentThreadId() != thread) return false;
    bool ok = false;
    __try {
        ok = install_impl();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    if (!ok) {
        if (log) log("HEADROW01 v003 preimage/protection refused; extension OFF");
        return false;
    }
    owner = thread;
    installed = true;
    kja_headrow01::enabled = true;
    if (log) log("HEADROW01 v003 ON; native VarTable integer override, C4 update subscriber required");
    return true;
}
}
