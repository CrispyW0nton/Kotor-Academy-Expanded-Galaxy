// Original MDMOVE13S1 policy and sidecar. Existing wire layouts are unchanged.
#pragma once
#include "kja_vertical_VERT01_v001.h"
#include <cstddef>
#include <cstdint>
#include <cmath>
namespace mdmove13s1 {
constexpr uint32_t Magic = 0x31564d44u, Version = 1, ArmedToken = 0x80000000u, ShoveToken = 0x40000000u;
constexpr const char* Mapping = "Local\\EGTEST01_v002.KotorJABridge.MDMOVE13S1.v1";
enum Feature : uint32_t { Dash = 1, AirDash = 2, Double = 4, Kick = 8, Shove = 16, Wall = 32, Timing = 64 };
enum Op : uint32_t { None, DashJump, DashAir, DoubleJump, ArmedKick, ArmedShove };
inline bool fresh(uint64_t q, uint64_t now, uint64_t freq) {
    return freq && q && q <= now && now - q <= freq / 10;
}
inline uint32_t feature(Op op) {
    switch (op) {
        case DashJump: return Dash;
        case DashAir: return AirDash;
        case DoubleJump: return Double;
        case ArmedKick: return Kick;
        case ArmedShove: return Shove;
        default: return 0;
    }
}
#pragma pack(push, 8)
struct K2 {
    uint32_t seq = 0, actor = 0, epoch = 0, area = 0;
    uint64_t qpc = 0, session = 0;
    uint32_t switches = 0, jump_rank = 0, acro = 0, force_user = 0;
    uint32_t acro_owned = 0, advanced_owned = 0, strikes_owned = 0, unarmed_tier = 0;
    uint32_t probe_id = 0, probe_ok = 0;
    kja_vec3 probe_point{};
    uint32_t timeout_ms = 0;
    uint32_t ignite_ms = 0, retract_ms = 0;
};
struct JA {
    uint32_t seq = 0, probe_id = 0, actor = 0, epoch = 0;
    uint64_t qpc = 0, session = 0;
    uint32_t area = 0, reserved = 0;
    kja_vec3 landing{}, origin{};
};
struct Shared {
    uint32_t magic = 0, version = 0, size = 0, reserved = 0;
    K2 k2{};
    JA ja{};
};
#pragma pack(pop)
static_assert(sizeof(K2) == 96 && offsetof(K2, qpc) == 16, "MDMOVE13S1 K2 ABI");
static_assert(sizeof(JA) == 64 && offsetof(JA, landing) == 40, "MDMOVE13S1 JA ABI");
static_assert(sizeof(Shared) == 176 && offsetof(Shared, ja) == 112, "MDMOVE13S1 sidecar ABI");
inline bool allowed(const K2& k, Op op, bool ground, bool used) {
    if (!(k.switches & feature(op))) return false;
    if (op == ArmedKick || op == ArmedShove) return ground && k.unarmed_tier >= 2;
    if (!k.force_user || !k.acro_owned || k.jump_rank < 1 || k.jump_rank > 3 || !k.timeout_ms || k.timeout_ms > 2000)
        return false;
    if (op == DashJump) return ground;
    return !ground && !used && k.advanced_owned && k.acro >= 2;
}
inline bool same_probe(const K2& k, const JA& p, uint64_t now, uint64_t freq) {
    return fresh(p.qpc, now, freq) && p.session == k.session && p.actor == k.actor && p.epoch == k.epoch &&
           p.area == k.area && p.probe_id && kja_vert::finite(p.landing) && kja_vert::finite(p.origin);
}
inline bool landed_in_time(float elapsed, float flight, uint32_t timeout) {
    return std::isfinite(elapsed) && std::isfinite(flight) && elapsed >= 0 && flight > 0 && timeout &&
           timeout <= 2000 &&
           (elapsed + flight) * 1000.f + 100.f < float(timeout); // margin for collision/frame quantization
}
inline float blade_length(float start, float maximum, bool on, int elapsed_ms, int duration_ms) {
    if (!std::isfinite(start) || !std::isfinite(maximum) || maximum <= 0 || elapsed_ms < 0 || duration_ms < 1) return 0;
    const float a = std::min(1.f, float(elapsed_ms) / duration_ms);
    return std::max(0.f, std::min(maximum, start + ((on ? maximum : 0.f) - start) * a));
}
// Callers include windows.h. Bounded seqlock reads/writes, one writer per side.
template <class T> bool read(const T& src, T& out) {
    for (int i = 0; i < 8; ++i) {
        const auto s = *reinterpret_cast<const volatile uint32_t*>(&src.seq);
        if (s & 1) continue;
        MemoryBarrier();
        T p;
        memcpy(&p, &src, sizeof p);
        MemoryBarrier();
        if (s == *reinterpret_cast<const volatile uint32_t*>(&src.seq)) {
            out = p;
            return true;
        }
    }
    return false;
}
template <class T> void write(T& dst, const T& src) {
    auto* s = reinterpret_cast<volatile LONG*>(&dst.seq);
    InterlockedIncrement(s);
    MemoryBarrier();
    memcpy(reinterpret_cast<char*>(&dst) + 4, reinterpret_cast<const char*>(&src) + 4, sizeof(T) - 4);
    MemoryBarrier();
    InterlockedIncrement(s);
}
}

namespace mdcombat01 {
constexpr unsigned Extension = 0x3343444d;
constexpr unsigned ExactEnd = 0x40u;
struct Stats {
    uint32_t seq = 0, actor = 0, epoch = 0, area = 0;
    uint64_t session = 0, qpc = 0;
    int con = 0, dex = 0, guardKey = 0, fallKey = 0;
};
struct Meter {
    uint32_t seq = 0, actor = 0, epoch = 0, area = 0;
    uint64_t session = 0, qpc = 0;
    int current = 0, capacity = 0, guard = 0;
};
struct Contact {
    uint32_t seq = 0, combatSession = 0, combatEpoch = 0, event = 0, shooter = 0, defender = 0;
    uint32_t projectile = 0, visualEpoch = 0;
    uint64_t visualSession = 0, session = 0, qpc = 0;
    kja_vec3 direction{};
    float distance = 0;
    uint32_t aimed = 0, moveEpoch = 0, moveArea = 0;
};
struct Extended {
    mdmove13s1::Shared legacy;
    Stats stats;
    Meter meter;
    Contact contacts[128];
};
static_assert(sizeof(Stats) == 48 && sizeof(Meter) == 48 && sizeof(Contact) == 88, "MDCOMBAT01 x86/x64 layout");
static_assert(offsetof(Extended, stats) == sizeof(mdmove13s1::Shared), "legacy prefix");
inline bool same_return_body(uint32_t defender, uint32_t captured, uint32_t generation, uint32_t current,
                             uint32_t currentGeneration) {
    return current != defender && current == captured && generation == currentGeneration;
}
inline bool score(int n) {
    return n >= 1 && n <= 99;
}
inline bool identity(const Contact& c, uint32_t session, uint32_t epoch, uint32_t event, uint32_t shooter,
                     uint32_t defender) {
    return c.projectile && c.visualSession && c.combatSession == session && c.combatEpoch == epoch &&
           c.event == event && c.shooter == shooter && c.defender == defender;
}
}
