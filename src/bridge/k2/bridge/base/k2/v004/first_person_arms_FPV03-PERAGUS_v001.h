#pragma once
// Data-driven first-person arm selection for every qualified player body. Pure lookup/validation only (no Windows, no
// game memory). The bridge adapter is first_person_snapshot_FPV03-PERAGUS_v001.inl; it fills the unchanged FPV02
// Snapshot/Transaction. [kja] first_person_body_arms: 0 (default) = byte-identical FPV02 behaviour (PMBEM/PMBOM only);
// 1 = also every tier-1 row of the generated table (Peragus A/C bodies, female bodies, other standard bodies).
#include <cstdint>
#include <cctype>
#include "first_person_bodies_FPV03-PERAGUS_v001.h"
namespace kja_fpv03p {
inline int level = 0;
inline bool table_ok = false;
inline bool ieq(const char* a, const char* b) {
    if (!a || !b) return false;
    for (; *a && *b; ++a, ++b)
        if (std::tolower((unsigned char)*a) != std::tolower((unsigned char)*b)) return false;
    return *a == *b;
}
// Static row contract: preorder parents, root first and unique, arms/hide distinct leaves directly under the root.
inline bool valid(const Body& b) {
    if (!b.model || !b.nodes || b.count < 4 || b.count > 128 || b.nodes[0].parent != -1 ||
        !ieq(b.nodes[0].name, b.model))
        return false;
    for (unsigned i = 1; i < b.count; ++i) {
        if (b.nodes[i].parent < 0 || b.nodes[i].parent >= int(i) || !b.nodes[i].name || !b.nodes[i].name[0])
            return false;
        if (ieq(b.nodes[i].name, b.model)) return false;
    }
    const int16_t want[4] = {b.left, b.right, b.hide0, b.hide1};
    for (unsigned k = 0; k < 4; ++k) {
        const int v = want[k];
        if (k == 3 && v == -1) continue;
        if (v < 1 || v >= int(b.count) || b.nodes[v].parent != 0) return false;
        for (unsigned j = v + 1; j < b.count; ++j)
            if (b.nodes[j].parent == v) return false; // leaf
        for (unsigned m = 0; m < k; ++m)
            if (want[m] == v) return false;
    }
    return b.tier <= 1 && b.texture && b.texture[0];
}
inline bool validate_all() {
    for (unsigned i = 0; i < body_count; ++i) {
        if (!valid(bodies[i])) return false;
        for (unsigned j = 0; j < i; ++j)
            if (ieq(bodies[i].model, bodies[j].model)) return false;
    }
    return true;
}
inline void configure(int requested) {
    table_ok = validate_all();
    level = table_ok && requested > 0 ? 1 : 0;
}
inline const Body* row(const char* model) {
    for (unsigned i = 0; i < body_count; ++i)
        if (ieq(bodies[i].model, model)) return &bodies[i];
    return nullptr;
}
// Runtime selection: only tier-1 rows, only when enabled. Tier-0 (PMBEM/PMBOM) stays on the accepted FPV02 code.
inline const Body* find(const char* model) {
    if (level < 1 || !table_ok) return nullptr;
    const Body* b = row(model);
    return b && b->tier == 1 ? b : nullptr;
}
inline int slot(const Body& b, unsigned index) {
    if (int(index) == b.left) return 1;
    if (int(index) == b.right) return 2;
    if (int(index) == b.hide0) return 3;
    if (b.hide1 >= 0 && int(index) == b.hide1) return 4;
    return 0;
}
// The pose stream map (static compiled or APPEAR01 pack) must describe the SAME preorder layout, so its handle h[i] is
// the Part at table index i. A family (renamed-root) map may differ in entry 0's name only.
template <class Map> inline bool same_layout(const Map& m, const Body& b) {
    if (int(m.count) != int(b.count) || !m.entries) return false;
    for (unsigned i = 0; i < b.count; ++i) {
        if (int(m.entries[i].parent) != int(b.nodes[i].parent)) return false;
        if (i && !ieq(m.entries[i].name, b.nodes[i].name)) return false;
    }
    return true;
}
} // namespace kja_fpv03p
