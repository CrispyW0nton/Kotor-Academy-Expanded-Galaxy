#pragma once
// Fixed typed GUNPLAY01 feedback. No command strings, addresses or arbitrary payloads.
#include "kja_fire_charge_GUNPLAY01_v001.h"
#include <cstddef>
#include <cstring>
#include <type_traits>
namespace kja_charge_feedback {
constexpr uint32_t Magic = 0x31435047u, Version = 1;
constexpr const char* MappingName = "Local\\EGTEST01_v002.KotorJABridge.gunplay.GUNPLAY01.v1";
struct alignas(8) Config {
    uint32_t magic = Magic, version = Version, bytes = sizeof(Config), enabled = 0;
    uint64_t session = 0, qpc = 0;
    kja_fire_charge::Identity id{};
    uint32_t power_level_ms = 200, power_levels = 5, power_min_level = 3;
};
struct alignas(8) Status {
    uint32_t magic = Magic, version = Version, bytes = sizeof(Status), active = 0;
    uint64_t session = 0, qpc = 0;
    kja_fire_charge::Identity id{};
    uint32_t episode = 0, hand = 0, item = 0, level = 0, elapsed_ms = 0, endpoint_valid = 0;
    float endpoint_m[3]{};
};
template <class T> struct alignas(64) Cell {
    volatile int32_t sequence = 0;
    uint32_t reserved = 0;
    T value{};
    uint8_t explicit_padding[128 - sizeof(T) - 8]{};
};
struct alignas(64) Shared {
    uint32_t magic = 0, version = Version, bytes = sizeof(Shared), reserved = 0;
    uint8_t header_padding[48]{};
    alignas(64) Cell<Config> config;
    alignas(64) Cell<Status> status;
};
static_assert(std::is_trivially_copyable<Config>::value && std::is_trivially_copyable<Status>::value,
              "Typed POD feedback only");
static_assert(sizeof(Config) == 80 && sizeof(Status) == 104, "GUNPLAY01 fixed wire payload ABI");
static_assert(offsetof(Shared, config) == 64 && offsetof(Shared, status) == 192 && sizeof(Shared) == 320,
              "GUNPLAY01 cell/cacheline ABI");
inline bool fresh(uint64_t at, uint64_t now, uint64_t frequency, uint32_t ms = 150) {
    return at && at <= now && frequency && frequency <= 1000000000000ull && (now - at) <= frequency * ms / 1000;
}
inline bool valid(const Config& c, uint64_t now, uint64_t freq) {
    return c.magic == Magic && c.version == Version && c.bytes == sizeof(c) && c.enabled == 1 && c.session &&
           c.id.valid() && c.power_level_ms == 200 && c.power_levels == 5 && c.power_min_level == 3 &&
           fresh(c.qpc, now, freq);
}
inline bool valid(const Status& s, const Config& c, uint64_t now, uint64_t freq) {
    if (!valid(c, now, freq) || s.magic != Magic || s.version != Version || s.bytes != sizeof(s) || s.active != 1 ||
        s.session != c.session || s.id != c.id || !fresh(s.qpc, now, freq) || !s.episode || s.hand > 1 || !s.item ||
        s.item != (s.hand ? s.id.left : s.id.right) || s.item == 0x7f000000u || !kja_fire_charge::charged(s.id.mode) ||
        !s.level || s.level > c.power_levels || s.elapsed_ms > c.power_level_ms * c.power_levels ||
        s.endpoint_valid > 1)
        return false;
    for (float v : s.endpoint_m)
        if (!std::isfinite(v) || std::fabs(v) > 1000000.f) return false;
    return s.id.mode != kja_fire_charge::Sniper || s.endpoint_valid == 1;
}
}
