#pragma once
#include <cstdint>
#include <cstring>
namespace kja_hook_wrapper {
// The current qualified KPM x86 generator, two cdecl parameters (ECX and address of original ESP+4), preserves
// registers/flags and executes stolen non-relative instructions before returning. No wrapper is executed here.
template <class Ops>
bool exact(Ops& op, uintptr_t site, const unsigned char* stolen, unsigned length, uintptr_t callback) {
    if (!site || !callback || !stolen || (length != 5 && length != 7)) return false;
    unsigned char entry[7]{}, code[37]{};
    if (!op.copy(site, length, entry) || entry[0] != 0xe9) return false;
    for (unsigned i = 5; i < length; ++i)
        if (entry[i] != 0x90) return false;
    uint32_t delta = 0;
    std::memcpy(&delta, entry + 1, 4);
    const uintptr_t wrapper = uint32_t(site + 5 + delta);
    if (!wrapper || !op.copy(wrapper, 30 + length, code)) return false;
    const unsigned char prefix[] = {0x60, 0x9c, 0x89, 0xe3, 0x8d, 0x4c, 0x24, 0x28, 0x51, 0x8b, 0x4b, 0x1c, 0x51, 0xe8};
    const unsigned char suffix[] = {0x83, 0xc4, 0x08, 0x89, 0xdc, 0x9d, 0x61};
    if (std::memcmp(code, prefix, sizeof(prefix)) || std::memcmp(code + 18, suffix, sizeof(suffix))) return false;
    std::memcpy(&delta, code + 14, 4);
    if (uint32_t(wrapper + 18 + delta) != callback) return false;
    if (std::memcmp(code + 25, stolen, length) || code[25 + length] != 0xe9) return false;
    std::memcpy(&delta, code + 26 + length, 4);
    return uint32_t(wrapper + 30 + length + delta) == uint32_t(site + length);
}
}
