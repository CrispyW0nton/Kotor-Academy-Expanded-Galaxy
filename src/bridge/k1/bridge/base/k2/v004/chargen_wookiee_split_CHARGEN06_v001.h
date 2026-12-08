#pragma once
// Reserved resource names, not an allocation of heads.2da indices.
namespace kja_chargen6_split {
struct Row {
    unsigned row, sex, donor;
    const char* body;
    const char* head;
};
inline constexpr Row rows[] = {{1625, 0, 51, "kw6mbk_b", "kw6mbk_h"}, {1626, 0, 51, "kw6mbn_b", "kw6mbn_h"},
                               {1627, 0, 51, "kw6mum_b", "kw6mum_h"}, {1628, 0, 51, "kw6mgy_b", "kw6mgy_h"},
                               {1629, 1, 50, "kw6fbk_b", "kw6fbk_h"}, {1630, 1, 50, "kw6fbn_b", "kw6fbn_h"},
                               {1631, 1, 50, "kw6fum_b", "kw6fum_h"}, {1632, 1, 50, "kw6fgy_b", "kw6fgy_h"},
                               {1656, 0, 51, "kw6mgi_b", "kw6mgi_h"}, {1657, 0, 51, "kw6mgd_b", "kw6mgd_h"},
                               {1658, 1, 50, "kw6fgi_b", "kw6fgi_h"}, {1659, 1, 50, "kw6fgd_b", "kw6fgd_h"}};
inline const Row* find(unsigned row) {
    for (const auto& r : rows)
        if (r.row == row) return &r;
    return nullptr;
}
}
