#pragma once
#include "fp_grip_FPGRIP01_v001.h"
#include <cstdint>
#include <cstring>
namespace kja_fphuman {
// Semantic FNV-1a, not a security boundary. Exact numeric/name edits to a generic row yield to saved work too.
inline uint64_t grip_signature(const kja_fpgrip::Row& r) {
    uint64_t h = 14695981039346656037ull;
    auto byte = [&](unsigned char c) { h = (h ^ c) * 1099511628211ull; };
    auto text = [&](const char* s) {
        for (; *s; ++s) byte(static_cast<unsigned char>(kja_fpgrip::lower(*s)));
        byte(0);
    };
    auto number = [&](double d) {
        uint64_t bits = 0;
        std::memcpy(&bits, &d, 8);
        for (int k = 0; k < 8; ++k) byte(static_cast<unsigned char>(bits >> (8 * k)));
    };
    text(r.body);
    text(r.model);
    byte(static_cast<unsigned char>(r.side));
    byte(r.has_hook);
    byte(r.has_shift);
    byte(r.has_support);
    byte(r.has_axes);
    for (double d : r.hook_q) number(d);
    for (double d : r.hook_p) number(d);
    for (double d : r.shift) number(d);
    for (double d : r.support) number(d);
    for (double d : r.axis_b) number(d);
    for (double d : r.axis_u) number(d);
    byte(static_cast<unsigned char>(r.n));
    for (int i = 0; i < r.n && i < 12; ++i) {
        text(r.nodes[i].name);
        for (double d : r.nodes[i].q) number(d);
        for (double d : r.nodes[i].p) number(d);
    }
    return h;
}
struct GripPin {
    const char* body;
    const char* model;
    char side;
    uint64_t signature;
};
inline const GripPin grip_pins[] = {
    {"p", "w_hvrptbltr_001", 'r', 14966829249779345467ull},   {"p", "w_hvrptbltr_001", 's', 13104217051438653926ull},
    {"p", "w_hvrptbltr_002", 'r', 4348717169142940768ull},    {"p", "w_hvrptbltr_002", 's', 3114755344889401114ull},
    {"p", "w_hvrptbltr_003", 'r', 6492733125093289597ull},    {"p", "w_hvrptbltr_003", 's', 7519202192523510611ull},
    {"pfb", "w_hvrptbltr_001", 'r', 8117914997049063968ull},  {"pfb", "w_hvrptbltr_001", 's', 15535708670354770877ull},
    {"pfb", "w_hvrptbltr_002", 'r', 18240324485109828195ull}, {"pfb", "w_hvrptbltr_002", 's', 17200741495860205931ull},
    {"pfb", "w_hvrptbltr_003", 'r', 10662703897325274414ull}, {"pfb", "w_hvrptbltr_003", 's', 10927469663174871002ull},
    {"n_", "w_hvrptbltr_001", 'r', 5368816717312244608ull},   {"n_", "w_hvrptbltr_001", 's', 5920988416438229445ull},
    {"n_", "w_hvrptbltr_002", 'r', 6206803147456405211ull},   {"n_", "w_hvrptbltr_002", 's', 13003928421370791137ull},
    {"n_", "w_hvrptbltr_003", 'r', 14068975105946805950ull},  {"n_", "w_hvrptbltr_003", 's', 10976376693711227680ull},
};
inline bool baseline(const kja_fpgrip::Row* r) {
    if (!r) return false;
    for (const auto& p : grip_pins)
        if (r->side == p.side && kja_fpgrip::ieq(r->body, p.body) && kja_fpgrip::ieq(r->model, p.model))
            return grip_signature(*r) == p.signature;
    return false;
}
}
