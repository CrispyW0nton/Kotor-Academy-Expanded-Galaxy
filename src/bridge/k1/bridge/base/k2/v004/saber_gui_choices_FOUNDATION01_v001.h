#pragma once
#include "chargen_choices_RACE01UI_v001.h"
#include "saber_gui_core_SABERGUI02_v001.h"
namespace kja_saber_gui_choices {
// Value-only seam for the current native GUI owner. Uses the same qualified table resolver as existing GUI persistence;
// no ordinal-to-key arithmetic.
inline bool export_design(const kja_sabergui::Catalog& cat, const kja_sabergui::Design& design,
                          kja_chargen_choices::SaberDesign& out) {
    out = {};
    const auto c = kja_sabergui::to_choice(cat, design);
    if (!c.valid) return false;
    out.form = static_cast<kja_chargen_choices::SaberForm>(c.form);
    out.hilt1 = c.hilt1;
    out.hilt2 = c.hilt2;
    out.colour1 = static_cast<uint8_t>(c.colour1);
    out.colour2 = static_cast<uint8_t>(c.colour2);
    out.valid = true;
    kja_chargen_choices::ChargenChoices probe;
    probe.session_epoch = 1;
    probe.valid = true;
    probe.saber = out;
    if (kja_chargen_choices::well_formed(probe)) return true;
    out = {};
    return false;
}
}
