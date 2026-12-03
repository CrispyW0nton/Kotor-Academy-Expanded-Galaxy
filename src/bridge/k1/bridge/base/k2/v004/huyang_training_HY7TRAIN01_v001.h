#pragma once
#include <cstdint>

namespace kja_hy7train {

constexpr bool lesson_saber(unsigned base_item)
{
    return base_item == 8 || base_item == 9 || base_item == 10;
}

constexpr bool admitted_pair(bool active, uint32_t player, uint32_t tutor, uint32_t area,
                             uint64_t expiry, uint32_t target, uint32_t attacker,
                             uint32_t hit_area, uint64_t now)
{
    return active && expiry && now <= expiry && player && tutor &&
        player == target && tutor == attacker && area && area == hit_area;
}

// The first lesson leaves a 32-HP learner at 23 HP after three full contacts.
// Eleven full contacts can still reach the script's nonlethal loss floor.
constexpr int lesson_cap(int max_hp)
{
    if (max_hp < 2 || max_hp >= 4096) return 0;
    const int tenth = max_hp / 10;
    return tenth < 2 ? 2 : tenth > 4 ? 4 : tenth;
}

// The native damage calculator already accounted for weapon dice, defence,
// immunity and any mitigation. Preserve the damage type mix and its total.
inline int limit_channels(int16_t channels[15], int total, int cap)
{
    if (cap <= 0 || total <= cap || total > 32767 || channels[14] != total) return total;
    int sum = 0;
    for (int i = 0; i < 14; ++i) {
        if (channels[i] < -1) return total;
        if (channels[i] > 0) sum += channels[i];
    }
    if (sum == 0) return total;
    int used = 0, delivered = 0;
    for (int i = 0; i < 14; ++i) {
        if (channels[i] <= 0) continue;
        used += channels[i];
        const int next = used * cap / sum;
        channels[i] = static_cast<int16_t>(next - delivered);
        delivered = next;
    }
    channels[14] = static_cast<int16_t>(delivered);
    return delivered;
}

} // namespace kja_hy7train

