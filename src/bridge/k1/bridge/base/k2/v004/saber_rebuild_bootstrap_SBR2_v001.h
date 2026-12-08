#pragma once
#include "saber_rebuild_provider_SBR2_v001.h"
#include <cstring>
namespace kja_sbr2_provider {
// Never accept a quest or alter an item.
template <class IO> bool bootstrap(IO& io) {
    int revision = -1, on = -1, state = -1, tx = -1;
    if (!io.get_number("KJA_S2_SCHEMA", revision) || !io.get_number("KJA_SBR2_ENABLED", on) ||
        !io.get_number("KJA_SBR2_STATE", state) || !io.get_number("KJA_S2_TX", tx))
        return false;
    if ((revision != 0 && revision != 1) || (on != 0 && on != 1) || state < 0 || state > 7 || tx < 0 || tx > 7)
        return false;
    if (revision == 0) {
        if (on || state || tx) return false;
        int accepted = -1;
        if (!io.get_boolean("KJA_S2_ACCEPTED", accepted) || accepted != 0) return false;
        for (const auto& row : schema()) {
            if (std::strcmp(row.second, "Number") ||
                (std::strncmp(row.first, "KJA_S2_", 7) && std::strncmp(row.first, "KJA_SBR2_", 9)))
                continue;
            int value = -1;
            if (!io.get_number(row.first, value) || value != 0) return false;
        }
        if (!io.set_number("KJA_S2_SCHEMA", 1) || !io.get_number("KJA_S2_SCHEMA", revision) || revision != 1)
            return false;
    }
    if (on == 0) {
        if (!io.set_number("KJA_SBR2_ENABLED", 1) || !io.get_number("KJA_SBR2_ENABLED", on) || on != 1) return false;
    }
    return true;
}
}
