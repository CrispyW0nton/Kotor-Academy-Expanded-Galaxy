#pragma once
namespace kja_wholebody {
struct Row {
    unsigned row, sex, donor;
    const char* species;
    const char* model;
    const char* racetex;
    bool stock;
    unsigned head_choice;
};
inline constexpr Row rows[] = {
    {1625, 0, 51, "wookiee", "kja_w2m_black", "", false, 0},
    {1626, 0, 51, "wookiee", "kja_w2m_brown", "", false, 0},
    {1627, 0, 51, "wookiee", "kja_w2m_umber", "", false, 0},
    {1628, 0, 51, "wookiee", "kja_w2m_grey", "", false, 0},
    {1629, 1, 50, "wookiee", "kja_w2f_black", "", false, 0},
    {1630, 1, 50, "wookiee", "kja_w2f_brown", "", false, 0},
    {1631, 1, 50, "wookiee", "kja_w2f_umber", "", false, 0},
    {1632, 1, 50, "wookiee", "kja_w2f_grey", "", false, 0},
    {1656, 0, 51, "wookiee", "kja_w2m_gingr", "", false, 0},
    {1657, 0, 51, "wookiee", "kja_w2m_gold", "", false, 0},
    {1658, 1, 50, "wookiee", "kja_w2f_gingr", "", false, 0},
    {1659, 1, 50, "wookiee", "kja_w2f_gold", "", false, 0},
    {18587, 0, 326, "twilek", "l_twilekm", "N_Twilek_low_M", true, 0},
    {18588, 1, 325, "twilek", "l_twilekf", "N_Twilek_low_F", true, 0},
    {18589, 0, 565, "gran", "n_gran", "", true, 0},
    {18590, 0, 12, "bith", "n_bith", "", true, 0},
    {18591, 0, 537, "quarren", "n_quarren", "", true, 0},
    {18592, 0, 601, "sullustan", "n_sullustan", "", true, 0},
    {18593, 0, 599, "weequay", "n_weeq", "", true, 0},
    {18594, 0, 373, "duros", "n_duros", "N_Duros02", true, 18},
    {18595, 0, 374, "duros", "n_duros", "N_Duros03", true, 18},
    {18596, 0, 677, "duros", "n_maskedduros", "", true, 18},
    {21587, 1, 565, "gran", "kjgraf", "", false, 0},
    {21588, 1, 12, "bith", "kjbitf", "", false, 0},
    {21589, 1, 537, "quarren", "kjquarenf", "", false, 0},
    {21590, 1, 601, "sullustan", "kjsullustnf", "", false, 0},
    {21591, 1, 599, "weequay", "kjweqf", "", false, 0},
};
inline const Row* find(unsigned row) {
    for (const auto& r : rows)
        if (r.row == row) return &r;
    return nullptr;
}
}
