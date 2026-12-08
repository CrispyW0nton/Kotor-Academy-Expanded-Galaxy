#pragma once
#include "sion_arena_SION01_v001.h"
#include <cstdint>
// Test-owned Sion only. No skeleton, combat roll, protocol or campaign changes.
namespace kja_sion13q {
struct Config {
    bool enabled = true, saber = true, revival = true, health = true;
    unsigned rises = 2;
};
inline Config cfg{};
inline bool (*scope)(uint32_t) = nullptr;
inline kja_sion01::Floor (*floor_hook)(uint32_t, int, const char*, bool&) = nullptr;
inline bool (*revive_hook)(uint32_t) = nullptr;
inline void (*diag)(const char*, ...) = nullptr;
inline bool actor(uint32_t id) {
    return cfg.enabled && scope && scope(id);
}
inline bool saber(uint32_t id) {
    return cfg.saber && actor(id);
}
// These locals belong only to explicitly enrolled, test-owned Sion bodies. K2 Boolean indices 20..63, Number indices
// 12..28; setter accepts signed -128..127, getter returns byte. Test signature is 101; revival count/token are 0..5 on
// all enrolled actors.
constexpr int test_flag = 59, revival_flag = 60, count_num = 24, limit_num = 25, token_num = 26, hp_num = 27,
              faction_num = 28;
enum class Event { none, start, heal, resume, defeat };
struct Observation {
    bool seen = false, busy = false;
    int hp = 0, count = 0;
    Event step(bool now_busy, int now_hp, int max_hp, int rises) {
        Event e = Event::none;
        if (now_hp <= 0 && (!seen || hp > 0))
            e = Event::defeat;
        else if (now_busy && (!seen || !busy || count != rises))
            e = Event::start;
        else if (seen && busy && now_hp == max_hp && hp < now_hp)
            e = Event::heal;
        else if (seen && busy && !now_busy)
            e = Event::resume;
        seen = true;
        busy = now_busy;
        hp = now_hp;
        count = rises;
        return e;
    }
};
}
