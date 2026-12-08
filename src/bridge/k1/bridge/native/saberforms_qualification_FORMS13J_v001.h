#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cstdlib>
#include "saberforms_pins_SABERFORMS01_v001.h"
// Pure qualification policy. The adapter supplies guarded memory reads and loaded-module ownership.
namespace kja_sf13j {
struct Module {
    uint32_t base = 0, size = 0;
    char name[64]{};
};
struct Result {
    bool ok = false, detour = false;
    const char* reason = "unqualified";
    uint32_t at = 0;
};
inline bool observer_name(const char* name) {
    const char* expected = "custom-animation-core.dll";
    for (; *name && *expected; ++name, ++expected) {
        unsigned c = static_cast<unsigned char>(*name);
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c != unsigned(*expected)) return false;
    }
    return !*name && !*expected;
}
inline uint32_t rel_target(uint32_t instruction, const uint8_t* displacement) {
    uint32_t d = 0;
    std::memcpy(&d, displacement, 4);
    return instruction + 5u + d;
}
template <std::size_t N, class Read, class Owner>
Result qualify(const kja_sf01::Pin (&pins)[N], bool current_only, bool allow_observer, bool hash_ok, bool quarantined,
               Read read, Owner owner) {
    if (quarantined) return {false, false, "quarantined", 0};
    if (!hash_ok) return {false, false, "exe_sha", 0};
    bool detour = false, checked = false;
    for (const auto& p : pins) {
        if (current_only && p.at != 0x5763e0) continue;
        checked = true;
        const auto at = uint32_t(p.at);
        uint8_t live[1024]{};
        if (p.size > sizeof(live) || !read(at, live, p.size)) return {false, false, "pin_unreadable", at};
        if (!std::memcmp(live, p.bytes, p.size)) continue;
        if (at != 0x77d120 || current_only) return {false, false, "pin_mismatch", at};
        if (!allow_observer) return {false, false, "observer_disabled", at};
        if (p.size < 6 || live[0] != 0xe9 || live[5] != 0x90) return {false, false, "observer_entry_shape", at};
        if (std::memcmp(live + 6, p.bytes + 6, p.size - 6)) return {false, false, "observer_pin_tail", at};
        const uint32_t stub = rel_target(at, live + 1);
        uint8_t code[32]{};
        if (stub > 0xffffffe0u || !read(stub, code, sizeof(code)))
            return {false, false, "observer_stub_unreadable", stub};
        static const uint8_t prefix[] = {0x60, 0x9c, 0x89, 0xe3, 0x8d, 0x4c, 0x24, 0x28, 0x51, 0xe8};
        static const uint8_t restore[] = {0x83, 0xc4, 0x04, 0x89, 0xdc, 0x9d, 0x61};
        if (std::memcmp(code, prefix, sizeof(prefix)) || std::memcmp(code + 14, restore, sizeof(restore)) ||
            code[27] != 0xe9)
            return {false, false, "observer_stub_shape", stub};
        if (std::memcmp(code + 21, p.bytes, 6)) return {false, false, "observer_relocated_bytes", stub + 21};
        if (rel_target(stub + 27, code + 28) != at + 6) return {false, false, "observer_return_target", stub + 27};
        const uint32_t call = rel_target(stub + 9, code + 10);
        Module module{};
        if (!owner(call, module) || !observer_name(module.name) || !module.size || call < module.base ||
            uint64_t(call) >= uint64_t(module.base) + module.size)
            return {false, false, "observer_call_module", call};
        detour = true;
    }
    if (!checked) return {false, false, "required_pin_missing", current_only ? 0x5763e0u : 0u};
    return {true, detour, "ok", 0};
}
}
