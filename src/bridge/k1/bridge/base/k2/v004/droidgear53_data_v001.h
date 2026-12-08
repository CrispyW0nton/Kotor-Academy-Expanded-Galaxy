#pragma once
// Generated from gear_sets_v001.json. Edit the source table.
namespace kja_dg53 {
constexpr unsigned ModeTag = 0x44475335u;
constexpr int Local = 30, Stamp = 80;
struct Device {
    const char* resref;
    unsigned base, spell;
    uint16_t requires;
};
struct Set {
    const char* name;
    unsigned mode, rank;
    bool focus, specialization;
    int k2[2], k1[2], shield;
    unsigned arm_charges, shield_charges;
};
struct Approval {
    bool k1;
    const char* module;
    const char* tag;
    int appearance;
    unsigned family;
};
constexpr Device devices[] = {
    {"d_device_01", 76, 116, 78},      {"d_device_05", 76, 117, 79},      {"d_device_03", 76, 120, 78},
    {"d_device_07", 76, 121, 79},      {"d_device_08", 76, 122, 79},      {"d_device_11", 76, 123, 80},
    {"g_d_firesupres01", 76, 244, 78}, {"d_device_12", 76, 274, 78},      {"d_device_13", 76, 275, 79},
    {"d_device_14", 76, 276, 80},      {"d_device_09", 76, 277, 80},      {"d_device_02", 76, 124, 78},
    {"d_device_06", 76, 118, 78},      {"kja_dg53_shock", 76, 278, 78},   {"d_shield_01", 75, 110, 78},
    {"d_shield_03", 75, 113, 78},      {"d_shield_02", 75, 111, 79},      {"d_shield_05", 75, 112, 80},
    {"g_i_drdutldev006", 76, 120, 78}, {"g_i_drdutldev007", 76, 121, 79},
};
constexpr const char* names[] = {"mining", "mining_mk2", "assault", "spyder",  "war",
                                 "sentry", "probe",      "heavy",   "utility", "protocol"};
constexpr Set sets[][4][2] = {
    {
        {
            {"repair_guard", 1, 1, false, false, {0, -1}, {18, -1}, 14, 3, 2},
            {"heat_guard", 3, 1, false, false, {2, -1}, {18, -1}, 15, 3, 2},
        },
        {
            {"repair_guard", 1, 2, true, false, {0, 11}, {18, -1}, 14, 3, 3},
            {"heat_guard", 3, 2, true, false, {2, 6}, {19, -1}, 15, 3, 3},
        },
        {
            {"repair_guard", 1, 3, true, true, {1, 0}, {18, -1}, 16, 4, 3},
            {"heat_guard", 3, 3, true, true, {3, 6}, {19, -1}, 16, 4, 3},
        },
        {
            {"repair_guard", 1, 3, true, true, {1, 0}, {18, -1}, 17, 4, 3},
            {"heat_guard", 3, 3, true, true, {3, 6}, {19, -1}, 17, 4, 3},
        },
    },
    {
        {
            {"coolant", 3, 1, false, false, {4, -1}, {18, -1}, 14, 3, 2},
            {"contingency", 1, 1, false, false, {7, -1}, {18, -1}, 15, 3, 2},
        },
        {
            {"coolant", 3, 2, true, false, {4, 1}, {18, -1}, 14, 3, 3},
            {"contingency", 1, 2, true, false, {7, 3}, {19, -1}, 15, 3, 3},
        },
        {
            {"coolant", 3, 3, true, true, {5, 1}, {18, -1}, 16, 4, 3},
            {"contingency", 1, 3, true, true, {9, 3}, {19, -1}, 16, 4, 3},
        },
        {
            {"coolant", 3, 3, true, true, {5, 1}, {18, -1}, 17, 4, 3},
            {"contingency", 1, 3, true, true, {9, 3}, {19, -1}, 17, 4, 3},
        },
    },
    {
        {
            {"point", 1, 1, false, false, {0, -1}, {18, -1}, 14, 3, 2},
            {"breach", 3, 1, false, false, {2, -1}, {18, -1}, 14, 3, 2},
        },
        {
            {"point", 1, 2, true, false, {1, 7}, {18, -1}, 14, 3, 3},
            {"breach", 3, 2, true, false, {3, 4}, {19, -1}, 14, 3, 3},
        },
        {
            {"point", 1, 3, true, true, {1, 8}, {18, -1}, 16, 4, 3},
            {"breach", 3, 3, true, true, {10, 4}, {19, -1}, 16, 4, 3},
        },
        {
            {"point", 1, 3, true, true, {1, 8}, {18, -1}, 17, 4, 3},
            {"breach", 3, 3, true, true, {10, 4}, {19, -1}, 17, 4, 3},
        },
    },
    {
        {
            {"pounce", 1, 1, false, false, {0, 13}, {18, -1}, 15, 3, 2},
            {"sweep", 3, 1, false, false, {2, -1}, {18, -1}, 14, 3, 2},
        },
        {
            {"pounce", 1, 2, true, false, {13, 0}, {18, -1}, 15, 3, 3},
            {"sweep", 3, 2, true, false, {2, 4}, {19, -1}, 14, 3, 3},
        },
        {
            {"pounce", 1, 3, true, true, {13, 1}, {18, -1}, 16, 4, 3},
            {"sweep", 3, 3, true, true, {3, 4}, {19, -1}, 16, 4, 3},
        },
        {
            {"pounce", 1, 3, true, true, {13, 1}, {18, -1}, 17, 4, 3},
            {"sweep", 3, 3, true, true, {3, 4}, {19, -1}, 17, 4, 3},
        },
    },
    {
        {
            {"line", 3, 1, false, false, {2, -1}, {18, -1}, 14, 3, 2},
            {"anti_droid", 1, 1, false, false, {7, -1}, {18, -1}, 14, 3, 2},
        },
        {
            {"line", 3, 2, true, false, {3, 11}, {18, -1}, 14, 3, 3},
            {"anti_droid", 1, 2, true, false, {8, 12}, {19, -1}, 14, 3, 3},
        },
        {
            {"line", 3, 3, true, true, {10, 11}, {18, -1}, 16, 4, 3},
            {"anti_droid", 1, 3, true, true, {9, 12}, {19, -1}, 16, 4, 3},
        },
        {
            {"line", 3, 3, true, true, {10, 11}, {18, -1}, 17, 4, 3},
            {"anti_droid", 1, 3, true, true, {9, 12}, {19, -1}, 17, 4, 3},
        },
    },
    {
        {
            {"watch", 2, 1, false, false, {0, -1}, {18, -1}, 14, 3, 2},
            {"hold", 1, 1, false, false, {12, -1}, {18, -1}, 14, 3, 2},
        },
        {
            {"watch", 2, 2, true, false, {1, 12}, {18, -1}, 14, 3, 3},
            {"hold", 1, 2, true, false, {8, 0}, {19, -1}, 14, 3, 3},
        },
        {
            {"watch", 2, 3, true, true, {1, 12}, {18, -1}, 16, 4, 3},
            {"hold", 1, 3, true, true, {9, 0}, {19, -1}, 16, 4, 3},
        },
        {
            {"watch", 2, 3, true, true, {1, 12}, {18, -1}, 17, 4, 3},
            {"hold", 1, 3, true, true, {9, 0}, {19, -1}, 17, 4, 3},
        },
    },
    {
        {
            {"track", 2, 1, false, false, {7, -1}, {18, -1}, 15, 3, 2},
            {"screen", 1, 1, false, false, {0, -1}, {18, -1}, 14, 3, 2},
        },
        {
            {"track", 2, 2, true, false, {8, 11}, {18, -1}, 15, 3, 3},
            {"screen", 1, 2, true, false, {0, 12}, {19, -1}, 14, 3, 3},
        },
        {
            {"track", 2, 3, true, true, {9, 11}, {18, -1}, 16, 4, 3},
            {"screen", 1, 3, true, true, {1, 12}, {19, -1}, 16, 4, 3},
        },
        {
            {"track", 2, 3, true, true, {9, 11}, {18, -1}, 17, 4, 3},
            {"screen", 1, 3, true, true, {1, 12}, {19, -1}, 17, 4, 3},
        },
    },
    {
        {
            {"suppress", 3, 1, false, false, {2, -1}, {18, -1}, 14, 3, 2},
            {"anchor", 2, 1, false, false, {4, -1}, {18, -1}, 15, 3, 2},
        },
        {
            {"suppress", 3, 2, true, false, {3, 12}, {18, -1}, 14, 3, 3},
            {"anchor", 2, 2, true, false, {4, 8}, {19, -1}, 15, 3, 3},
        },
        {
            {"suppress", 3, 3, true, true, {10, 12}, {18, -1}, 16, 4, 3},
            {"anchor", 2, 3, true, true, {5, 8}, {19, -1}, 16, 4, 3},
        },
        {
            {"suppress", 3, 3, true, true, {10, 12}, {18, -1}, 17, 4, 3},
            {"anchor", 2, 3, true, true, {5, 8}, {19, -1}, 17, 4, 3},
        },
    },
    {
        {
            {"service", 1, 1, false, false, {0, -1}, {18, -1}, 15, 3, 2},
            {"emergency", 3, 1, false, false, {2, -1}, {18, -1}, 14, 3, 2},
        },
        {
            {"service", 1, 2, true, false, {0, 11}, {18, -1}, 15, 3, 3},
            {"emergency", 3, 2, true, false, {2, 6}, {19, -1}, 14, 3, 3},
        },
        {
            {"service", 1, 3, true, true, {0, 11}, {18, -1}, 16, 4, 3},
            {"emergency", 3, 3, true, true, {2, 6}, {19, -1}, 16, 4, 3},
        },
        {
            {"service", 1, 3, true, true, {0, 11}, {18, -1}, 17, 4, 3},
            {"emergency", 3, 3, true, true, {2, 6}, {19, -1}, 17, 4, 3},
        },
    },
    {
        {
            {"escort", 1, 1, false, false, {0, -1}, {18, -1}, 14, 3, 2},
            {"checkpoint", 2, 1, false, false, {12, -1}, {18, -1}, 15, 3, 2},
        },
        {
            {"escort", 1, 2, true, false, {0, 7}, {18, -1}, 14, 3, 3},
            {"checkpoint", 2, 2, true, false, {12, 0}, {19, -1}, 15, 3, 3},
        },
        {
            {"escort", 1, 3, true, true, {1, 8}, {18, -1}, 16, 4, 3},
            {"checkpoint", 2, 3, true, true, {12, 1}, {19, -1}, 16, 4, 3},
        },
        {
            {"escort", 1, 3, true, true, {1, 8}, {18, -1}, 17, 4, 3},
            {"checkpoint", 2, 3, true, true, {12, 1}, {19, -1}, 17, 4, 3},
        },
    },
};
constexpr Approval approvals[] = {
    {false, "101per", "g_assassindrd01", 460, 0}, {false, "102per", "g_assassindrd01", 460, 0},
    {false, "102per", "g_assassindrd01", 583, 0}, {false, "103per", "g_assassindrd01", 460, 0},
    {false, "103per", "g_assassindrd01", 583, 0}, {false, "105per", "g_assassindrd01", 460, 0},
    {false, "105per", "g_assassindrd01", 583, 0}, {false, "106per", "g_assassindrd01", 460, 0},
    {false, "103per", "g_droid_mine_02", 461, 1}, {false, "105per", "DrdSpyder", 461, 1},
    {false, "232tel", "g_drdtelmil", 489, 2},     {false, "232tel", "g_drdtelmil2", 489, 2},
    {false, "232tel", "g_drdtelmil3", 489, 2},    {false, "298tel", "g_drdtelmil", 489, 2},
    {false, "298tel", "g_drdtelmil2", 489, 2},    {false, "298tel", "g_drdtelmil3", 489, 2},
    {false, "298tel", "g_drdtelsentry", 490, 5},  {false, "298tel", "g_probedroid01", 62, 6},
    {false, "506ond", "mil_droid_mk1", 238, 4},   {false, "771kor", "yavdrdspd1", 65, 3},
    {false, "956cor", "g_assaultdroid03", 59, 7}, {false, "956cor", "DrdSentry", 64, 5},
    {false, "956cor", "corassassindroid", 56, 2}, {false, "959cor", "corassassindroid", 56, 2},
    {false, "960cor", "corassassindroid", 56, 2}, {false, "963cor", "corassassindroid", 56, 2},
    {false, "963cor", "g_combatdroid01", 64, 5},  {false, "963cor", "cordrdmin1", 461, 1},
    {false, "964cor", "corassassindroid", 56, 2}, {false, "964cor", "g_combatdroid01", 64, 5},
    {false, "964cor", "cordrdmin1", 461, 1},      {false, "965cor", "corassassindroid", 56, 2},
    {false, "969cor", "corassassindroid", 56, 2},
};
inline const Approval* approval(bool k1, const char* module, const char* tag, int appearance) {
    for (const auto& row : approvals)
        if (row.k1 == k1 && row.appearance == appearance && !_stricmp(row.module, module) && !_stricmp(row.tag, tag))
            return &row;
    return nullptr;
}
inline int level_band(unsigned level) {
    if (!level || level > 60) return -1;
    return level <= 6 ? 0 : level <= 12 ? 1 : level <= 20 ? 2 : 3;
}
inline unsigned variant(uint32_t id) {
    id ^= id >> 16;
    id *= 0x7feb352du;
    id ^= id >> 15;
    id *= 0x846ca68bu;
    id ^= id >> 16;
    return id & 1u;
}
}
