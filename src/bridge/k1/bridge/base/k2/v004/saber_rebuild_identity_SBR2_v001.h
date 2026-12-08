#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
// CSWSItem::SaveToGFF 0x602dd0 persists Tag/BaseItem/ModelVariation but party inventory and equipped-item writers do
// not serialize SWVarTable. Recover only volatile stamps, never replace/change a surviving item.
namespace kja_sbr2_identity {
struct Shape {
    int base = -1, mv = -1;
};
struct Item {
    uint32_t id = 0;
    std::string tag;
    int count = 0, base = -1, mv = -1;
    bool plot = false;
    std::array<int, 3> stamp{{-1, -1, -1}};
};
struct Expected {
    std::string tag;
    Shape shape;
    std::array<int, 3> stamp{};
    int fields = 0;
    bool require_plot = false;
};
struct Write {
    uint32_t object = 0;
    int index = 0, value = 0;
};
// Entire candidate set validates before any write; an absent item is left to the existing transaction's state-specific
// presence checks. Foreign/duplicate reserved tags and conflicting nonzero stamps never become valid by repair.
inline bool plan(const std::vector<Item>& items, const std::vector<Expected>& expected, std::vector<Write>& out) {
    out.clear();
    std::vector<Write> pending;
    for (const auto& e : expected) {
        if (e.shape.base < 0 || e.shape.mv < 0 || e.fields < 0 || e.fields > 3) return false;
        const Item* found = nullptr;
        for (const auto& i : items)
            if (i.tag == e.tag) {
                if (found) return false;
                found = &i;
            }
        if (!found) continue;
        if (!found->id || found->count != 1 || found->base != e.shape.base || found->mv != e.shape.mv ||
            (e.require_plot && !found->plot))
            return false;
        for (int k = 0; k < e.fields; ++k) {
            const int actual = found->stamp[k], wanted = e.stamp[k];
            if (wanted < 1 || wanted > 127 || (actual != 0 && actual != wanted)) return false;
            if (!actual) pending.push_back({found->id, 24 + k, wanted});
        }
    }
    out.swap(pending);
    return true;
}
}
