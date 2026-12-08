#pragma once

#include <windows.h>

#include <cstdint>
#include "native_hook_wrapper_RUNOWN02_v001.h"
#include "../../protocol/kja_sha256_MODRT01_v001.h"

namespace kja_run_generation_native {

using Query = uint64_t(__cdecl*)(void*, void*);

using Abi = uint32_t(__cdecl*)();

struct WrapperBytes {
    bool copy(uintptr_t p, size_t n, void* dst) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(reinterpret_cast<void*>(p), &m, sizeof(m)) || m.State != MEM_COMMIT ||
            m.Protect & (PAGE_GUARD | PAGE_NOACCESS))
            return false;
        const auto protection = m.Protect & 0xff;
        if (protection != PAGE_EXECUTE && protection != PAGE_EXECUTE_READ && protection != PAGE_EXECUTE_READWRITE &&
            protection != PAGE_EXECUTE_WRITECOPY)
            return false;
        const auto begin = reinterpret_cast<uintptr_t>(m.BaseAddress);
        if (p < begin || p - begin > m.RegionSize || n > m.RegionSize - (p - begin)) return false;
        std::memcpy(dst, reinterpret_cast<const void*>(p), n);
        return true;
    }
};
inline bool exact_hash(uintptr_t p, size_t n, const char* want) {
    unsigned char digest[32];
    kja_sha256::Ctx c;
    c.update(reinterpret_cast<const void*>(p), n);
    c.final(digest);
    char got[65]{};
    for (unsigned i = 0; i < 32; ++i) sprintf_s(got + 2 * i, 3, "%02x", digest[i]);
    return !std::strcmp(got, want);
}
inline bool qualified_hooks(HMODULE h) {
    static_assert(sizeof(uintptr_t) == 4, "qualified native hook ABI is Win32");
    auto play = reinterpret_cast<uintptr_t>(GetProcAddress(h, "OverridePlayAnimationRequest"));
    auto construct = reinterpret_cast<uintptr_t>(GetProcAddress(h, "LogAnimRunConstruct"));
    const unsigned char p[] = {0x55, 0x8b, 0xec, 0x6a, 0xff}, c[] = {0x55, 0x8b, 0xec, 0x51, 0x89, 0x4d, 0xfc};
    WrapperBytes read;
    return kja_hook_wrapper::exact(read, 0x4e3270, p, 5, play) &&
           kja_hook_wrapper::exact(read, 0x4dcdd0, c, 7, construct) &&
           exact_hash(0x4e3275, 1955, "89c574961c5a85b46deec8eca0fd56c77ea5d9776e678f1e6d65bd04e29783dc") &&
           exact_hash(0x4dcdd7, 89, "2199ec72142a6b3635f436befeebbba7f2ffab0dc1ceb57256e7ad4784d80b4e") &&
           exact_hash(0x4dcf50, 298, "ff4b4566a3aeaa29bcef86458be7bc880d1b5167cc9743c1ddf41194e0392c1f") &&
           exact_hash(0x449170, 76, "e2bdf2c39f23604db5da9442cf9bc8d58b706ecd9757b8beda1f68fae6e31af8");
}

inline Query query = nullptr;

inline HMODULE owner = nullptr;

// Qualified KPM modules have process lifetime. Keep this acquired reference while callbacks and leases may exist; never
// call FreeLibrary under loader lock.
inline bool bind() {
    if (query && owner) return true;

    HMODULE h = nullptr;

    if (!GetModuleHandleExW(0, L"custom-animation-core.dll", &h)) return false;

    auto version = reinterpret_cast<Abi>(GetProcAddress(h, "GetAnimRunGenerationAbi"));

    auto candidate = reinterpret_cast<Query>(GetProcAddress(h, "GetAnimRunAllocationGeneration"));

    bool valid = false;
    __try {
        valid = version && candidate && version() == 1 && qualified_hooks(h);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        valid = false;
    }

    if (!valid) {
        FreeLibrary(h);
        return false;
    }

    owner = h;
    query = candidate;
    return true;
}

inline uint64_t generation(uintptr_t r, uintptr_t c) {
    if (!query || !owner || !r || !c) return 0;

    return query(reinterpret_cast<void*>(r), reinterpret_cast<void*>(c));
}

}
