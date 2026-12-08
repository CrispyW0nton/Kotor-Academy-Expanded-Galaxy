#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include "kja_souls01_v001.h"
namespace kja_tame {
constexpr unsigned MaxBeasts = 2;
constexpr uint32_t TargetOverride = 1u << 16, AllyCreature = 1u << 17;
constexpr uint32_t StatusTamed = 1u << 8;
inline bool enabled(const std::string& s) {
    return kja_souls01::key_enabled(s, "beast_tame");
}
inline bool marked(int n) {
    return n >= 64 && n <= 127;
}
inline int original(int n) {
    return n & 31;
}
inline int marker(int faction, bool owned) {
    return 64 + (faction & 31) + (owned ? 32 : 0);
}
inline bool opponents(bool a, bool b, bool native_hostile) {
    return a != b && native_hostile;
}
template <class Actor, class Team, class Leader>
inline void apply_team(Actor* actor, bool ally, Team player, Team enemy, Leader* leader) {
    actor->client->playerTeam = ally ? player : enemy;
    actor->client->enemyTeam = ally ? enemy : player;
    actor->client->leader = ally ? leader : nullptr;
}
struct Target {
    uint32_t id = 0, generation = 0;
    float x = 0, y = 0, z = 0, radius = 0, height = 0;
    bool valid = false, ally = false, follow = false;
};
// Uses the existing creature grant's six reserved words: no layout or mapping-size change.
template <class Grant> inline void encode(Grant& g, const Target& t, bool allied) {
    g.flags |= TargetOverride | (allied ? AllyCreature : 0u);
    std::memset(g.reserved, 0, sizeof g.reserved);
    if (!t.valid) return;
    g.reserved[0] = t.id;
    g.reserved[1] = t.generation;
    std::memcpy(g.reserved + 2, &t.x, 4);
    std::memcpy(g.reserved + 3, &t.y, 4);
    std::memcpy(g.reserved + 4, &t.z, 4);
    const uint32_t r = uint32_t(t.radius * 100.f), h = uint32_t(t.height * 100.f);
    g.reserved[5] = (r & 0x7fffu) | ((h & 0x7fffu) << 15) | (t.follow ? 0x40000000u : 0u) | 0x80000000u;
}
template <class Grant> inline Target decode(const Grant& g) {
    Target t;
    if (!(g.flags & TargetOverride)) return t;
    t.valid = (g.reserved[5] & 0x80000000u) != 0;
    t.id = g.reserved[0];
    t.generation = g.reserved[1];
    std::memcpy(&t.x, g.reserved + 2, 4);
    std::memcpy(&t.y, g.reserved + 3, 4);
    std::memcpy(&t.z, g.reserved + 4, 4);
    t.radius = float(g.reserved[5] & 0x7fffu) * .01f;
    t.height = float((g.reserved[5] >> 15) & 0x7fffu) * .01f;
    t.follow = (g.reserved[5] & 0x40000000u) != 0;
    t.ally = (g.flags & AllyCreature) != 0;
    return t;
}
}
