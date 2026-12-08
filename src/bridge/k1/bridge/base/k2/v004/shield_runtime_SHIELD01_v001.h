#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
// SHIELD01 contains observations, never a damage/absorption implementation.
namespace kja_shield {
constexpr uint32_t None = 0x7f000000u;
constexpr unsigned MaxPools = 8, MaxEffects = 512;
struct ImmediateGate {
    bool busy = false;
    bool enter() {
        if (busy) return false;
        busy = true;
        return true;
    }
    void leave() { busy = false; }
};
struct Pool {
    uint64_t id = 0;
    uint32_t creator = None, spell = ~0u;
    int32_t damage_flags = 0, resistance = 0, remaining = 0, vulner_flags = 0;
    bool operator==(const Pool& b) const {
        return id == b.id && creator == b.creator && spell == b.spell && damage_flags == b.damage_flags &&
               resistance == b.resistance && remaining == b.remaining && vulner_flags == b.vulner_flags;
    }
};
struct Pools {
    bool known = false, truncated = false;
    uint32_t count = 0;
    Pool values[MaxPools]{};
    bool operator==(const Pools& b) const {
        if (known != b.known || truncated != b.truncated || count != b.count) return false;
        for (unsigned i = 0; i < count && i < MaxPools; ++i)
            if (!(values[i] == b.values[i])) return false;
        return true;
    }
};
// Native type 2 + integer[4]==1 distinguishes ForceShield resistance from unrelated damage resistance and retaliatory
// EffectDamageShield. Zero pool means native unbounded resistance semantics, NOT "exhausted" (00541FD0).
inline bool shield_resistance(uint16_t type, int count, const int32_t* ints) {
    return type == 2 && count >= 5 && count <= 4096 && ints && ints[4] == 1;
}
inline void format_pool(const Pool& p, char* out, size_t size) {
    std::snprintf(
        out, size,
        "effect=%llu type=2 spell=%u creator=%08x damage_flags=0x%x resistance=%d capacity=%d capacity_semantics=%s vulner_flags=0x%x",
        static_cast<unsigned long long>(p.id), p.spell, p.creator, unsigned(p.damage_flags), p.resistance, p.remaining,
        p.remaining == 0 ? "native_unbounded" : "native_remaining", unsigned(p.vulner_flags));
}
struct Budget {
    uint32_t limit = 2048, used = 0, dropped = 0;
    bool take() {
        if (used >= limit) {
            ++dropped;
            return false;
        }
        ++used;
        return true;
    }
};
}
