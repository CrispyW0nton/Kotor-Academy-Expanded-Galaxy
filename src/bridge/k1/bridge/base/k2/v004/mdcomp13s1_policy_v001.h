#pragma once
#include <cstdint>
// Original MDCOMP13S1 additive contract. Frozen NPC structs stay byte-identical. Npc.k2.player.reserved: [0] tag, [1]
// attack target, [2] target generation, [3] seven 2-bit orders, difficulty in bits 16..17, validity 18, orders-enabled
// 19, difficulty-enabled 20. Old peers ignore these words.
namespace kja_mdcomp13s1_policy {
constexpr uint32_t Tag = 0x4d444331u, Invalid = 0x7f000000u;
constexpr uint32_t DifficultyValid = 1u << 18, Orders = 1u << 19, Difficulty = 1u << 20;
enum Mode : uint32_t { Auto = 0, Attack = 1, Follow = 2, Hold = 3 };
inline bool tagged(const uint32_t* w) {
    return w && w[0] == Tag;
}
inline bool requested(const uint32_t* w) {
    return tagged(w) && (w[3] & Difficulty) != 0;
}
inline int raw(const uint32_t* w) {
    if (!requested(w) || !(w[3] & DifficultyValid)) return -1;
    const int d = int((w[3] >> 16) & 3u);
    return d <= 2 ? d : -1;
}
inline int skill(const uint32_t* w, int legacy) {
    const int d = raw(w);
    return d >= 0 ? d : requested(w) ? 1 : legacy;
}
inline Mode mode(const uint32_t* w, unsigned slot) {
    return tagged(w) && (w[3] & Orders) && slot < 7 ? Mode((w[3] >> (2 * slot)) & 3u) : Auto;
}
inline uint32_t flags(bool orders, bool difficulty, int d) {
    return (orders ? Orders : 0u) | (difficulty ? Difficulty : 0u) |
           (difficulty && d >= 0 && d <= 2 ? DifficultyValid | (uint32_t(d) << 16) : 0u);
}
inline const char* name(Mode m) {
    return m == Attack ? "attack" : m == Follow ? "follow" : m == Hold ? "hold" : "auto";
}
inline bool target(uint32_t want, uint32_t gen, uint32_t id, uint32_t actual_gen, bool hostile, bool alive) {
    return want != Invalid && want == id && gen == actual_gen && hostile && alive;
}
}
