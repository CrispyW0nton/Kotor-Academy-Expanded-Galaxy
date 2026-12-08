#pragma once
#include "../../protocol/kja_hitbox_core_HB01_v001.h"
#include "appearance_hitbox_table_HB01_v001.h"
#include "appearance_hitbox_identity_HB01_v001.h"
#include "klork2_identity_v001.h"
#include <cstdint>
namespace kja_hb {
inline char lower(char c) {
    return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
}
inline bool same(const char* a, const char* b) {
    if (!a || !b) return false;
    for (unsigned i = 0; i < 17; ++i) {
        if (lower(a[i]) != lower(b[i])) return false;
        if (!a[i]) return true;
    }
    return false;
}
// Inferred defaults from the research, not appearance.HEIGHT (a pathing value).
inline constexpr float kFallbackHeight[] = {1.8f, .5f, 1.f, 1.8f, 2.6f, 5.f};
struct Size {
    float radius, height;
    bool table_height, humanoid;
};
inline Size resolve(uint16_t row, const char* type, const char* body, int category, float cre, float per) {
    if (const auto* slug = kja_klork2::hitbox(row, type, body, category))
        return {slug->radius, slug->height, true, false};
    const bool matched = row < kRows && same(type, kIdentity[row].modeltype) && same(body, kIdentity[row].body) &&
                         category == kIdentity[row].sizecategory;
    const bool humanoid = same(type, "B") || (matched && (kTable[row].flags & 1));
    float r = positive(cre) ? cre : positive(per) ? per : .4f;
    r = clamp(r, humanoid ? .30f : .15f, humanoid ? .45f : 4.f);
    const float h = matched && kTable[row].height_cm ? kTable[row].height_cm * .01f
                                                     : kFallbackHeight[category >= 1 && category <= 5 ? category : 0];
    return {r, clamp(h, .3f, 12.f), matched, humanoid};
}
// Authored pathfinding spacing can exceed the hound's contact silhouette.
inline unsigned small_creature_radius_cm(const char* type, const char* body, const Size& size) {
    if (!(same(type, "S") || same(type, "F") || same(type, "L")) || lower(body[0]) != 'c' || body[1] != '_') return 0;
    if (same(body, "c_khounda")) return unsigned(clamp(size.radius, .40f, .45f) * 100.f + .5f);
    if (same(body, "c_khoundb")) return unsigned(clamp(size.radius, .40f, .50f) * 100.f + .5f);
    // Identity-checked HB01 heights admit short/wide models such as kinrath. Unknown models must have smaller pathing
    // radii before using the fallback height.
    if (size.height > 2.f || size.radius > (size.table_height ? 1.25f : .99f)) return 0;
    return unsigned(size.radius * 100.f + .5f);
}
}
