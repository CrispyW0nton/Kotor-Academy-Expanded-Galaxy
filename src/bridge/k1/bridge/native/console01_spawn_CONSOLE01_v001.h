#pragma once
#include <cstdint>
#include <cstring>
#include "consolefix3_bindings_v001.h"
namespace kja_console_spawn {
struct Binding {
    uint32_t id = 0, area = 0, generation = 0;
    uintptr_t identity = 0;
    char npc[32]{};
};
inline Binding bindings[7];
inline bool bind(uint32_t id, uint32_t area, uintptr_t identity, const char* type) {
    for (auto& b : bindings)
        if (!b.id) {
            b = {};
            b.id = id;
            b.area = area;
            b.identity = identity;
            strncpy_s(b.npc, type, _TRUNCATE);
            return true;
        }
    return false;
}
inline void apply(uint32_t id, uint32_t generation, uint32_t area, uintptr_t identity, char* dst, size_t size) {
    for (auto& b : bindings)
        if (b.id == id) {
            if (b.area != area || b.identity != identity || (b.generation && b.generation != generation)) {
                b = {};
                return;
            }
            b.generation = generation;
            strncpy_s(dst, size, b.npc, _TRUNCATE);
            return;
        }
}
}
