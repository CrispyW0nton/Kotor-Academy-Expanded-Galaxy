#pragma once
// OUTFIT01a S2. Existing resolver provider remains default-off.
#include "chargen_axis_outfit_OUTFIT01_v003.h"
namespace kja_outfit_axis {
// S1 must also work BEFORE the non-row resolver provider is active. The shared final-validation owner supplies this
// synchronous VALUE snapshot, then stages the amended choice before calling ChoiceHandoff::finish. No row allocation,
// body pointer, row-range ownership heuristic, or new GUI option is introduced.
struct LegacyFinal {
    uint64_t epoch = 0;
    int exported_row = -1, recipe_row = -1;
    bool recipe_owned = false, committable = false, final_validated = false;
    char body_type = 0;
    kja_outfit::Sex sex = kja_outfit::Sex::unsupported;
    std::string recipe_modelb, loaded_modelb;
};
enum class LegacyResult { rejected, explicit_choice, staged };
inline unsigned legacy_id(const std::string& model, kja_outfit::Sex sex) {
    if (!kja_outfit::resref(model)) return 0;
    std::string key = model;
    for (char& c : key)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    if (sex == kja_outfit::Sex::male) {
        if (key == "n_commm") return 1;
        if (key == "p_attonbb") return 3; // Existing legacy row only; no new chargen option.
    } else if (sex == kja_outfit::Sex::female) {
        if (key == "n_commf") return 2;
        if (key == "n_twilekf") return 4;
    }
    return 0;
}
inline LegacyResult stage_legacy_outfit(kja_chargen_choices::ChargenChoices& choices, const LegacyFinal& final) {
    if (!choices.valid || choices.version != kja_chargen_choices::choices_version || !final.epoch ||
        choices.session_epoch != final.epoch || !final.recipe_owned || !final.committable || !final.final_validated ||
        final.exported_row < 0 || final.exported_row != final.recipe_row || final.body_type != 'B')
        return LegacyResult::rejected;
    if (choices.outfit_id) return LegacyResult::explicit_choice;
    const unsigned intended = legacy_id(final.recipe_modelb, final.sex),
                   loaded = legacy_id(final.loaded_modelb, final.sex);
    if (!intended || intended != loaded) return LegacyResult::rejected;
    choices.outfit_id = intended;
    return LegacyResult::staged;
}
}
