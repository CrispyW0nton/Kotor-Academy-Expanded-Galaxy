#pragma once
#include "kja_npc_ENEMY01_v002.h"

namespace kja_npc_form {
struct Style {
    uint8_t level = 0, known = 0;
};
inline bool single(const kja_npc_grant& g) {
    const auto saber = [](const kja_equipped_weapon& w) {
        return w.object_id != KJA_ITEM_NONE && (w.weapon_class == KJA_W_SABER || w.weapon_class == KJA_W_SHORT);
    };
    const auto empty = [](const kja_equipped_weapon& w) {
        return w.object_id == KJA_ITEM_NONE && w.weapon_class == KJA_W_NONE;
    };
    return (saber(g.right) && empty(g.left)) || (saber(g.left) && empty(g.right));
}
template <class FormMap> Style select(Style fallback, const FormMap& forms, unsigned raw) {
    if (raw < KJA_FORM_SHII_CHO || raw > KJA_FORM_JUYO) return fallback;
    for (int i = 0; i < forms.n; ++i) {
        const unsigned level = forms.val[i];
        if (forms.key[i] == raw && level >= KJA_STYLE_FAST && level <= KJA_STYLE_TAVION)
            return {uint8_t(level), uint8_t(1u << level)};
    }
    return fallback;
}
// OpenJK's single-saber PM_SetSaberMove offsets each of the seven basic slash animations by the style group size.
inline unsigned basic_slash_bank(int actual, int first, int group_size) {
    const int delta = actual - first;
    if (delta < 0 || delta >= 5 * group_size || delta % group_size > 6) return 0;
    return unsigned(1 + delta / group_size);
}
}
