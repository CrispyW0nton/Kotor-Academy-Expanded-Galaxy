#pragma once
#include "racial_traits_RACEBUFF01_v001.h"
#include "c4_bindings_generated_v001.h"
namespace kja_racial_retro {
enum class Result { skip, refused, granted };
// saved_row is the protagonist's base identity, never the presented disguise row.
inline const kja_c4::Binding* eligible(unsigned saved_row, unsigned drawn_row, unsigned sex, bool creator,
                                       bool catalog) {
    if (creator || !catalog || saved_row != drawn_row) return nullptr;
    const auto* b = kja_c4::binding(saved_row);
    return b && b->ready && b->sex == sex && kja_racial::find(b->species) ? b : nullptr;
}
template <class Store> Result apply(Store& store, const kja_c4::Binding* b) {
    if (!b) return Result::skip;
    // Never replace an existing race, even when its feat disagrees with this row.
    for (const auto& t : kja_racial::traits) {
        bool present = false;
        if (!store.has(t.feat, present)) return Result::refused;
        if (present) return Result::skip;
    }
    // Same exclusive trait policy as chargen finish_impl, after the no-feat gate.
    return kja_racial::finish(store, b->species, true) ? Result::granted : Result::refused;
}
}
