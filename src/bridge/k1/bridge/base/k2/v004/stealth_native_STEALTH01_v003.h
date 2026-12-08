#pragma once
// Exact retail 306f3cf9...; Read-only cached perception. No Toggle, Spot, Hearing, InvisibleToTarget or Update calls.
#include "combat_native_CB01_v001.h"
#include "../../protocol/kja_stealth_STEALTH01_v003.h"
namespace kja_stealth_native {
using kja_cb_native::field;
inline DWORD thread = 0;
inline bool qualified = false;
inline uint32_t faults = 0;
struct Cache {
    uint32_t id = 0, area = 0, count = 0, refresh_day = 0, refresh_ms = 0, roll_day = 0, roll_ms = 0;
    uint32_t ids[kja_stealth::MaxNativeEntries]{};
    uint8_t bits[kja_stealth::MaxNativeEntries]{};
    uint8_t mode = 0;
    bool valid = false;
};
inline bool snapshot(uint32_t id, uint32_t area, Cache& out) {
    out = Cache{};
    if (!qualified || GetCurrentThreadId() != thread) return false;
    __try {
        const uintptr_t srv = kja_cb_native::server(), c = srv ? kja_cb_native::creature(srv, id) : 0;
        if (!c || field<uint32_t>(c, 4) != id || field<uint32_t>(c, 0x90) != area) return false;
        const int count = field<int>(c, 0x102c);
        const uintptr_t list = field<uintptr_t>(c, 0x1028);
        if (count < 0 || count > int(kja_stealth::MaxNativeEntries) || (count && !list)) return false;
        out.id = id;
        out.area = area;
        out.count = uint32_t(count);
        out.mode = field<uint8_t>(c, 0x511);
        out.refresh_day = field<uint32_t>(c, 0x3c8);
        out.refresh_ms = field<uint32_t>(c, 0x3cc);
        out.roll_day = field<uint32_t>(c, 0x3bc);
        out.roll_ms = field<uint32_t>(c, 0x3c0);
        for (int i = 0; i < count; ++i) {
            const uintptr_t p = field<uintptr_t>(list, unsigned(i) * 4);
            if (!p) return false;
            out.ids[i] = field<uint32_t>(p, 0);
            out.bits[i] = field<uint8_t>(p, 4);
        }
        out.valid = true;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++faults;
        out.valid = false;
        return false;
    }
}
inline kja_stealth::Pair pair(const Cache& cache, uint32_t gen, uint32_t epoch, uint32_t target, uint32_t target_gen) {
    kja_stealth::Pair p{};
    p.observer = cache.id;
    p.observer_generation = gen;
    p.owner_epoch = epoch;
    p.target = target;
    p.target_generation = target_gen;
    p.native_refresh_day = cache.refresh_day;
    p.native_refresh_ms = cache.refresh_ms;
    p.native_roll_day = cache.roll_day;
    p.native_roll_ms = cache.roll_ms;
    if (!cache.valid || !qualified || GetCurrentThreadId() != thread) return p;
    __try {
        // Re-resolve target identity each read; no raw pointer survives this function.
        const uintptr_t srv = kja_cb_native::server(), c = srv ? kja_cb_native::creature(srv, target) : 0;
        if (!c || field<uint32_t>(c, 4) != target || field<uint32_t>(c, 0x90) != cache.area) return p;
        p.sample = kja_stealth::MissingEntry;
        for (uint32_t i = 0; i < cache.count; ++i)
            if (cache.ids[i] == target) {
                if (p.sample == kja_stealth::Cached) {
                    p.sample = kja_stealth::Unknown;
                    p.native_bits = 0;
                    return p;
                }
                p.sample = kja_stealth::Cached;
                p.native_bits = cache.bits[i];
            }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++faults;
        p.sample = kja_stealth::Unknown;
        p.native_bits = 0;
    }
    return p;
}
}

namespace kja_stealth_native {
inline bool motion(uint32_t id, uint32_t gen, uint32_t epoch, kja_stealth::Motion& out) {
    out = {};
    out.id = id;
    out.generation = gen;
    out.owner_epoch = epoch;
    if (!qualified || GetCurrentThreadId() != thread) return false;
    __try {
        const auto srv = kja_cb_native::server();
        auto c = srv ? kja_cb_native::creature(srv, id) : 0;
        if (!c || field<uint32_t>(c, 4) != id) return false;
        out.area = field<uint32_t>(c, 0x90);
        out.mode = field<uint8_t>(c, 0x511);
        if (out.area == kja_stealth::Invalid || out.mode > 1) return false;
        if (out.mode) {
            const auto stats = field<uintptr_t>(c, 0x1198);
            if (!stats) return false;
            // Existing retail HasFeat ABI; UpdateActiveMovement 005c3f70 uses 0xc5.
            out.run_exception = reinterpret_cast<int(__thiscall*)(uintptr_t, uint16_t)>(0x6b83f0)(stats, 197) ? 1 : 0;
            c = kja_cb_native::creature(srv, id);
            if (!c || field<uint32_t>(c, 0x90) != out.area) return false;
            if (!out.run_exception) {
                // 00575df0 thiscall/no stack args, x87 float return. 005c3f70 uses
                // elapsed_ms*rate/1e6 => rate/1000 metres/sec. Client-model stealth walk override and movement effects
                // stay inside the native getter.
                out.walk_mps = reinterpret_cast<float(__thiscall*)(uintptr_t)>(0x575df0)(c) / 1000.f;
                if (!std::isfinite(out.walk_mps) || out.walk_mps < 0) return false;
            }
            c = kja_cb_native::creature(srv, id);
            if (!c || field<uint32_t>(c, 4) != id || field<uint32_t>(c, 0x90) != out.area ||
                field<uint8_t>(c, 0x511) != out.mode)
                return false;
        }
        out.valid = 1;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++faults;
        out.valid = 0;
        return false;
    }
}
}
