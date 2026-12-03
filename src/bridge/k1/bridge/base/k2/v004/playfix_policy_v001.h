#pragma once

namespace kja_playfix {

struct InteractionPress {
    bool owned = false;

    constexpr bool attack(bool primary, bool normal_interaction_owns_press) {
        owned = primary && (owned || normal_interaction_owns_press);
        return primary && !owned;
    }
};

constexpr bool quick_consumable(unsigned item_type) {
    return item_type == 25 || item_type == 26; // Stimulant and Medpac
}

struct MeterRect {
    float x, y, width, height, scale;
};

constexpr MeterRect meter_rect(int width, int height) {
    const float sx = width / 1280.f;
    const float sy = height / 720.f;
    const float scale = sx < sy ? sx : sy;
    const float w = 152.f * scale;
    return {(width - w) * .5f, 8.f * scale, w, 21.f * scale, scale};
}

constexpr unsigned meter_colour(int value, int capacity, int guard) {
    return guard == 3 ? 2u : 4LL * value <= capacity ? 1u : 0u;
}

}
