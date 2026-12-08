#pragma once
#include "fp_weapon_core_FPWEAPON01_v001.h"
namespace kja_fphands {
struct Root {
    uintptr_t gob = 0, model = 0, part = 0, node = 0;
    bool valid() const { return gob && model && part && node; }
};
inline bool model_matches(const kja_fpweapon::Item& item, const char* name) {
    if (!kja_fpweapon::present(item.id) || !item.valid() || !name) return false;
    for (unsigned i = 0; i < 17; ++i) {
        const char a = item.model[i];
        char b = name[i];
        if (b >= 'A' && b <= 'Z') b += 32;
        if (a != b) return false;
        if (!a) return true;
    }
    return false;
}
// Resolves direct hand attachments only; it grants NO native/asset/body admission. Caller independently checks
// pilot/resource/current-equipment authority first.
template <class Graph, class ReadRoot, class ReadName>
bool resolve(const kja_fpweapon::Snapshot& equipment, const Graph& graph, ReadRoot&& root, ReadName&& name,
             Root (&out)[2]) {
    out[0] = out[1] = {};
    if (!equipment.valid() || !graph.count || graph.count > 64) return false;
    Root found[2]{};
    for (unsigned i = 1; i < graph.count; ++i) {
        const bool right = graph.right_hand[i], left = graph.left_hand[i];
        if (right && left) return false;
        if (!right && !left) continue;
        const unsigned hand = left ? 1u : 0u;
        if (!kja_fpweapon::present(equipment.hands[hand].id)) continue;
        const auto r = root(graph.gob[i]);
        if (!model_matches(equipment.hands[hand], name(r.node))) continue;
        if (!r.valid() || found[hand].gob) return false;
        found[hand] = r;
    }
    for (unsigned hand = 0; hand < 2; ++hand) {
        if (kja_fpweapon::present(equipment.hands[hand].id) != found[hand].valid()) return false;
    }
    if (!found[0].valid() || (found[1].valid() && found[0].gob == found[1].gob)) return false;
    out[0] = found[0];
    out[1] = found[1];
    return true;
}
}
