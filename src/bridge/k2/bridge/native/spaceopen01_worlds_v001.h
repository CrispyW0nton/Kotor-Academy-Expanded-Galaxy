//  SPDX-License-Identifier: GPL-2.0-only
// Generated from WORLD_SOURCES_v001.json by the feature's projection tool.
#pragma once
#include "spaceopen01_rules_v001.h"
#include <cstring>

namespace so01 {
struct World {
    const char* id;
    const char* label;
    unsigned campaignMask;
};
constexpr World worlds[] = {
    {"endar", "Endar Spire", 1},
    {"taris", "Taris", 1},
    {"hawk", "Ebon Hawk", 3},
    {"dantooine", "Dantooine", 3},
    {"tatooine", "Tatooine", 3},
    {"kashyyyk", "Kashyyyk", 3},
    {"manaan", "Manaan", 3},
    {"korriban", "Korriban", 3},
    {"leviathan", "Leviathan", 1},
    {"lehon", "Lehon", 3},
    {"starforge", "Star Forge", 1},
    {"yavin", "Yavin", 3},
    {"dxun", "Dxun", 2},
    {"m478", "M4-78", 2},
    {"malachor", "Malachor V", 2},
    {"narshaddaa", "Nar Shaddaa", 2},
    {"onderon", "Onderon", 2},
    {"peragus", "Peragus", 2},
    {"telos", "Telos IV", 2},
    {"citadel", "Citadel Station", 2},
    {"sleheyron", "Sleheyron", 2},
    {"coruscant", "Coruscant", 2},
    {"neutral", "Uncharted orbit", 3},
};

inline const World* world(const char* id, Campaign campaign) {
    if (!id) return nullptr;
    for (const auto& entry : worlds)
        if ((entry.campaignMask & static_cast<unsigned>(campaign)) && std::strcmp(entry.id, id) == 0) return &entry;
    return nullptr;
}
} // namespace so01
