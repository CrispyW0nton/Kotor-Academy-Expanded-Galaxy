#pragma once
// CPU-only arithmetic; native hit/deflection/mitigation ran first.
#include <cstdint>
namespace kja_blaster13l {
inline int scaled(int value, int percent) {
    if (value <= 0 || percent < 100 || percent > 120) return value;
    const int result = (value * percent + 50) / 100;
    return result > 32767 ? 32767 : result;
}
inline bool eligible(bool enabled, bool party, bool incoming, bool reflected, bool unarmed, bool creature, bool blaster,
                     bool saber) {
    return enabled && party && !incoming && !reflected && !unarmed && !creature && blaster && !saber;
}
inline int damage(int16_t* channels, int total, int percent) {
    // +0x38 is channel14 (the total). Follow the native-channel scaling contract used by native effects; preserve
    // absent (-1), zero, immunity and total/channel conservation.
    if (total <= 0 || total > 32767 || percent < 100 || percent > 120) return total;
    int sum = 0;
    for (int i = 0; i < 14; ++i) {
        if (channels[i] < -1) return total;
        if (channels[i] > 0) sum += channels[i];
    }
    if (sum != total) return total; // unknown/non-additive native layout: retain native damage
    int prefix = 0, previous = 0;
    for (int i = 0; i < 14; ++i)
        if (channels[i] > 0) {
            prefix += channels[i];
            const int next = scaled(prefix, percent);
            channels[i] = int16_t(next - previous);
            previous = next;
        }
    channels[14] = int16_t(scaled(total, percent));
    return channels[14];
}
}
