#pragma once
#include <cstdint>
namespace kja_sf01 {
constexpr unsigned first = 258, last = 268;
inline unsigned group_mask(int group) {
    return group == 0 ? 0x7fu : group == 1 ? 0x780u : group == 2 ? 0x7ffu : 0u;
}
inline int group(const char* s) {
    if (!s) return -1;
    const char* names[] = {"saber", "force", "all"};
    for (int i = 0; i < 3; ++i) {
        const char* a = s;
        const char* b = names[i];
        while (*a && *a == *b) {
            ++a;
            ++b;
        }
        if (!*a && !*b) return i;
    }
    return -1;
}
inline unsigned next(unsigned current, unsigned known, int direction, int which) {
    known &= group_mask(which);
    if (!known) return 0;
    int at = current >= first && current <= last ? int(current - first) : (direction > 0 ? -1 : 11);
    for (int n = 0; n < 11; ++n) {
        at = (at + (direction > 0 ? 1 : 10)) % 11;
        if (known & (1u << at)) return first + unsigned(at);
    }
    return 0;
}
// Five one-handed JA families, seven authored ready loops and seven pacing signatures. Dual/staff geometry is never
// converted into a one-handed family.
inline int style(unsigned form, int equipment) {
    if (equipment != 2) return equipment;
    switch (form) {
        case 259:
        case 260: return 1;
        case 261: return 5;
        case 262: return 3;
        case 264: return 4;
        default: return equipment;
    }
}
inline float speed(unsigned form) {
    static const float values[] = {1.00f, 1.12f, .90f, 1.08f, .92f, 1.04f, 1.18f};
    return form >= 258 && form <= 264 ? values[form - 258] : 1.f;
}
inline unsigned juyo_extra(unsigned form, unsigned read_flags) {
    return form == 264 && (read_flags & 3u) == 3u ? 1u : 0u;
}
}
