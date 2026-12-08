#pragma once
#include <cstdint>
#include <cstring>

namespace kja_huyang04 {
struct Lesson {
    std::uint32_t form;
    int threshold;
    std::uint8_t style;
};
inline constexpr Lesson lessons[] = {{258, 60, 2}, {259, 55, 1}, {260, 50, 1}, {261, 45, 5},
                                     {262, 40, 3}, {263, 33, 2}, {264, 25, 4}};
inline constexpr const Lesson* lesson(std::uint32_t form) {
    for (const auto& row : lessons)
        if (row.form == form) return &row;
    return nullptr;
}
inline bool is_station(const char* module, const char* tag) {
    return module && tag && std::strcmp(tag, "hy_huyang_ship") == 0 &&
           (std::strcmp(module, "ebo_m12aa") == 0 || std::strcmp(module, "ebo_m41aa") == 0);
}
inline constexpr bool threshold_reached(const Lesson* row, int hp, int max_hp) {
    return row && hp > 0 && max_hp > 0 && std::int64_t(hp) * 100 <= std::int64_t(max_hp) * row->threshold;
}
} // namespace kja_huyang04
