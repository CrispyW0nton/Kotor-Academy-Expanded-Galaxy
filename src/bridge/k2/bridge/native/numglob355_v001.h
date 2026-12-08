//  SPDX-License-Identifier: GPL-2.0-only
// KOTOR II keeps Number globals in a packed 1000 byte
//  array inside CSWGlobalVariableTable (server + 0x100fc) and drops every later catalogue row. Rows 1000..2047 live here instead. The save
//  file keeps its own format (CatNumber names + one ValNumber byte per name), so old saves load as before: names they do not have read 0.
//  All sites are checked first; if one byte differs nothing is patched.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>

namespace kja_numglob355 {

constexpr uint32_t stockLimit = 1000, newLimit = 2048;
inline uint8_t values[newLimit]; // only [stockLimit, newLimit) is used
inline uint8_t writeBuffer[newLimit];
inline uint8_t readBuffer[newLimit];
inline bool installed = false;
inline const char* reason = "not_run";
using Set = void*(__cdecl*)(void*, int, size_t);
constexpr uintptr_t stockMemset = 0x0091c630;

inline void* __cdecl clearValues(void* to, int c, size_t n) {
    std::memset(values, 0, sizeof values);
    return reinterpret_cast<Set>(stockMemset)(to, c, n);
}
inline void* __cdecl clearWrite(void* to, int c, size_t n) {
    std::memset(writeBuffer, 0, sizeof writeBuffer);
    return reinterpret_cast<Set>(stockMemset)(to, c, n);
}
inline void* __cdecl clearRead(void* to, int c, size_t n) {
    std::memset(readBuffer, 0, sizeof readBuffer);
    return reinterpret_cast<Set>(stockMemset)(to, c, n);
}

// mov dl,[ecx+edx+de29]: ecx = table, edx = index
__declspec(naked) inline void getStub() {
    // clang-format off
    __asm {
        cmp edx, 1000
        jae extended
        mov dl, byte ptr [ecx + edx + 0xde29]
        ret
    extended:
        cmp edx, 2048
        jae outside
        mov dl, byte ptr values[edx]
        ret
    outside:
        xor dl, dl
        ret
    }
    // clang-format on
}

// mov [edx+ecx+de29],al: edx = table, ecx = index
__declspec(naked) inline void setStub() {
    // clang-format off
    __asm {
        cmp ecx, 1000
        jae extended
        mov byte ptr [edx + ecx + 0xde29], al
        ret
    extended:
        cmp ecx, 2048
        jae outside
        mov byte ptr values[ecx], al
    outside:
        ret
    }
    // clang-format on
}

// WriteTable: mov cl,[eax+ecx+de29]; mov [ebp+edx-454],cl: eax = table, ecx = index, edx = place in the saved list
__declspec(naked) inline void writeStub() {
    // clang-format off
    __asm {
        cmp ecx, 1000
        jae extended
        mov cl, byte ptr [eax + ecx + 0xde29]
        jmp store
    extended:
        cmp ecx, 2048
        jae outside
        mov cl, byte ptr values[ecx]
        jmp store
    outside:
        xor cl, cl
    store:
        cmp edx, 2048
        jae done
        mov byte ptr writeBuffer[edx], cl
    done:
        ret
    }
    // clang-format on
}

// ReadTableWithoutCatalogue: mov cl,[ebp+ecx-424]; mov [eax+edx+de29],cl: ecx = place, eax = table, edx = index
__declspec(naked) inline void readPlainStub() {
    // clang-format off
    __asm {
        cmp ecx, 2048
        jae none
        mov cl, byte ptr readBuffer[ecx]
        jmp store
    none:
        xor cl, cl
    store:
        cmp edx, 1000
        jae extended
        mov byte ptr [eax + edx + 0xde29], cl
        ret
    extended:
        cmp edx, 2048
        jae done
        mov byte ptr values[edx], cl
    done:
        ret
    }
    // clang-format on
}

// ReadTableWithCatalogue: mov al,[ebp+eax-434]; mov [edx+ecx+de29],al: eax = place, edx = table, ecx = index
__declspec(naked) inline void readNamedStub() {
    // clang-format off
    __asm {
        cmp eax, 2048
        jae none
        mov al, byte ptr readBuffer[eax]
        jmp store
    none:
        xor al, al
    store:
        cmp ecx, 1000
        jae extended
        mov byte ptr [edx + ecx + 0xde29], al
        ret
    extended:
        cmp ecx, 2048
        jae done
        mov byte ptr values[ecx], al
    done:
        ret
    }
    // clang-format on
}

struct Site {
    uintptr_t at;
    uint8_t size;
    uint8_t before[14];
    uint8_t after[14];
};

inline void call(Site& s, const void* to) {
    std::memset(s.after, 0x90, sizeof s.after);
    s.after[0] = 0xe8;
    const uint32_t rel = uint32_t(reinterpret_cast<uintptr_t>(to) - (s.at + 5));
    std::memcpy(s.after + 1, &rel, 4);
}
inline void loadEcx(Site& s, const void* to) // lea ecx,[ebp-..] -> mov ecx,buffer
{
    const uint32_t v = uint32_t(reinterpret_cast<uintptr_t>(to));
    s.after[0] = 0xb9;
    std::memcpy(s.after + 1, &v, 4);
    s.after[5] = 0x90;
}
inline void limit(Site& s) {
    std::memcpy(s.after, s.before, sizeof s.after);
    std::memcpy(s.after + s.size - 4, &newLimit, 4);
}

inline const char* install() {
    if (installed) return reason;
    static Site sites[] = {
        {0x006544a3, 10, {0x81, 0xb8, 0xa0, 0xeb, 0, 0, 0xe8, 0x03, 0, 0}, {}}, // 0 AddNumberIdentifier
        {0x00653dfd, 5, {0xe8, 0x2e, 0x88, 0x2c, 0}, {}},                       // 1 ClearValues
        {0x00654951, 7, {0x8a, 0x94, 0x11, 0x29, 0xde, 0, 0}, {}},              // 2 GetValueNumber
        {0x00654dab, 7, {0x88, 0x84, 0x0a, 0x29, 0xde, 0, 0}, {}},              // 3 SetValueNumber
        {0x00655253, 5, {0xe8, 0xd8, 0x73, 0x2c, 0}, {}},                       // 4 WriteTable clear
        {0x00655378,
         14,
         {0x8a, 0x8c, 0x08, 0x29, 0xde, 0, 0, 0x88, 0x8c, 0x15, 0xac, 0xfb, 0xff, 0xff},
         {}},                                                      // 5 WriteTable loop
        {0x00655509, 6, {0x8d, 0x8d, 0xac, 0xfb, 0xff, 0xff}, {}}, // 6 WriteTable buffer
        {0x00655726, 5, {0xe8, 0x05, 0x6f, 0x2c, 0}, {}},          // 7 ReadTableWithoutCatalogue clear
        {0x0065575d, 5, {0x68, 0xe8, 0x03, 0, 0}, {}},             // 8... Size
        {0x00655762, 6, {0x8d, 0x8d, 0xdc, 0xfb, 0xff, 0xff}, {}}, // 9... Buffer
        {0x006559c3,
         14,
         {0x8a, 0x8c, 0x0d, 0xdc, 0xfb, 0xff, 0xff, 0x88, 0x8c, 0x10, 0x29, 0xde, 0, 0},
         {}},                                                      // 10... Loop
        {0x00655bb7, 5, {0xe8, 0x74, 0x6a, 0x2c, 0}, {}},          // 11 ReadTableWithCatalogue clear
        {0x00655dc4, 5, {0x68, 0xe8, 0x03, 0, 0}, {}},             // 12... Size
        {0x00655dc9, 6, {0x8d, 0x8d, 0xcc, 0xfb, 0xff, 0xff}, {}}, // 13... Buffer
        {0x00655f7a,
         14,
         {0x8a, 0x84, 0x05, 0xcc, 0xfb, 0xff, 0xff, 0x88, 0x84, 0x0a, 0x29, 0xde, 0, 0},
         {}}, // 14... Loop
    };
    __try {
        for (const auto& s : sites)
            if (std::memcmp(reinterpret_cast<const void*>(s.at), s.before, s.size)) return reason = "bytes_differ";
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return reason = "unreadable";
    }
    limit(sites[0]);
    call(sites[1], reinterpret_cast<const void*>(&clearValues));
    call(sites[2], reinterpret_cast<const void*>(&getStub));
    call(sites[3], reinterpret_cast<const void*>(&setStub));
    call(sites[4], reinterpret_cast<const void*>(&clearWrite));
    call(sites[5], reinterpret_cast<const void*>(&writeStub));
    loadEcx(sites[6], writeBuffer);
    call(sites[7], reinterpret_cast<const void*>(&clearRead));
    limit(sites[8]);
    loadEcx(sites[9], readBuffer);
    call(sites[10], reinterpret_cast<const void*>(&readPlainStub));
    call(sites[11], reinterpret_cast<const void*>(&clearRead));
    limit(sites[12]);
    loadEcx(sites[13], readBuffer);
    call(sites[14], reinterpret_cast<const void*>(&readNamedStub));
    constexpr int count = int(sizeof sites / sizeof sites[0]);
    DWORD old[count]{};
    for (int i = 0; i < count; ++i)
        if (!VirtualProtect(reinterpret_cast<void*>(sites[i].at), sites[i].size, PAGE_EXECUTE_READWRITE, &old[i])) {
            while (--i >= 0) {
                DWORD d;
                VirtualProtect(reinterpret_cast<void*>(sites[i].at), sites[i].size, old[i], &d);
            }
            return reason = "protect_failed";
        }
    // Limit last: no row past 999 exists before every reader and writer knows it.
    for (int i = count - 1; i >= 0; --i)
        std::memcpy(reinterpret_cast<void*>(sites[i].at), sites[i].after, sites[i].size);
    for (int i = count - 1; i >= 0; --i) {
        DWORD d;
        VirtualProtect(reinterpret_cast<void*>(sites[i].at), sites[i].size, old[i], &d);
    }
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(0x00653d00), 0x2a00);
    installed = true;
    return reason = "ok";
}

// Game thread, once: rows dropped before the patch (catalogue already read) are added now; reading the catalogue again
// skips known names.
inline int complete() {
    if (!installed) return -1;
    __try {
        const auto app = *reinterpret_cast<uintptr_t*>(0x00a1b4a4);
        const auto wrapper = app ? *reinterpret_cast<uintptr_t*>(app + 8) : 0;
        const auto server = wrapper ? *reinterpret_cast<uintptr_t*>(wrapper + 4) : 0;
        if (!server) return -2;
        const auto& number = *reinterpret_cast<int*>(server + 0x100fc + 0xeba0);
        if (number == int(stockLimit)) reinterpret_cast<int(__thiscall*)(uintptr_t)>(0x005315a0)(server);
        return number;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -3;
    }
}

} // namespace kja_numglob355
