#pragma once
#include "mdforce13s1_wire_v002.h"
namespace kja_mdforce13s1_bridge {
inline uint32_t requested = 0, features = 0;
inline kja_mdforce13s1::Mapping mapping;
inline void configure(const wchar_t* ini, void (*log)(const char*, ...)) {
    using namespace kja_mdforce13s1;
    const wchar_t* keys[] = {L"md13s1_force_knockdown",    L"md13s1_whirlwind",     L"md13s1_grip_impact",
                             L"md13s1_force_fall",         L"md13s1_jump_air_dash", L"md13s1_lightning_block",
                             L"md13s1_lightning_shockwave"};
    requested = 0;
    for (unsigned i = 0; i < 7; ++i)
        if (GetPrivateProfileIntW(L"kja", keys[i], 0, ini)) requested |= 1u << i;
    features = requested & Supported;
    if (log)
        log("MDFORCE13S1 config requested=%u supported=%u active=%u defaults=off unavailable=whirlwind_fix,lightning_observer",
            requested, Supported, features);
}
inline void frame(uint32_t actor, uint32_t epoch, uint32_t area, uint64_t qpc, bool enabled) {
    kja_mdforce13s1::Packet p;
    p.actor = actor;
    p.epoch = epoch;
    p.area = area;
    p.qpc = qpc;
    p.enabled = enabled ? 1u : 0u;
    p.features = features;
    if (mapping.open(true)) kja_mdforce13s1::publish(mapping.data, p);
}
}
