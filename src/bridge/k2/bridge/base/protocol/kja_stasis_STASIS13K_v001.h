//  GPL-2.0-only. STASIS13K additive capability in the existing NPC effects word; no layout change.
#pragma once
#include <stdint.h>
namespace kja_stasis13k {
constexpr uint32_t Enabled = 1u << 30;
constexpr uint32_t Helpless = 2u;
inline uint32_t publish(uint32_t effects, bool enabled) {
    return (effects & ~Enabled) | (enabled ? Enabled : 0u);
}
inline bool requested(uint32_t effects, bool grip) {
    return (effects & Enabled) && (effects & Helpless); // choke/grip already publish HELPLESS; no throw-tail extension
}
}
