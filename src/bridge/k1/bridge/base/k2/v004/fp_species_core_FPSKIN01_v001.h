#pragma once
#include "chargen_core_CHARGEN05_v002_RACE01UI_v003.h"
#include <limits>
namespace kja_fpskin {
namespace cg = kja_chargen5;
struct Wear {
    uint32_t id = 0, base = 0;
    uintptr_t object = 0;
    uint8_t variation = 0;
    char model[17]{};
    bool operator==(const Wear& b) const {
        return id == b.id && base == b.base && object == b.object && variation == b.variation &&
               !std::memcmp(model, b.model, 17);
    }
};
struct Raw {
    uint64_t load = 0;
    uint32_t actor = 0, area = 0;
    uintptr_t client = 0, creature = 0, descriptor = 0, stats = 0, body = 0, model = 0;
    uint16_t saved_row = 0xffff, drawn_row = 0xffff;
    uint8_t sex = 0xff;
    int16_t alignment = -1;
    char body_name[33]{};
    Wear clothes, gloves;
    bool valid = false;
    bool operator==(const Raw& b) const {
        return load == b.load && actor == b.actor && area == b.area && client == b.client && creature == b.creature &&
               descriptor == b.descriptor && stats == b.stats && body == b.body && model == b.model &&
               saved_row == b.saved_row && drawn_row == b.drawn_row && sex == b.sex && alignment == b.alignment &&
               !std::memcmp(body_name, b.body_name, 33) && clothes == b.clothes && gloves == b.gloves &&
               valid == b.valid;
    }
};
struct Identity {
    int row = -1, sex = -1;
    uint32_t profile = 0;
    std::string digest, palette, hand_profile;
    std::array<std::string, cg::axis_count> keys{};
    std::string body_model, texture_prefix, texture_source, skin_resource;
    bool operator==(const Identity& b) const {
        return row == b.row && sex == b.sex && profile == b.profile && digest == b.digest && palette == b.palette &&
               hand_profile == b.hand_profile && keys == b.keys && body_model == b.body_model &&
               texture_prefix == b.texture_prefix && texture_source == b.texture_source &&
               skin_resource == b.skin_resource;
    }
};
enum class Refusal {
    none,
    invalid,
    row_transition,
    catalog_missing,
    native_unmapped,
    sex,
    profile,
    axis,
    body_unmapped,
    body_ambiguous,
    texture_unbound,
    texture_variations,
    gloves_unmapped,
    skin_asset_missing,
    alignment_unqualified,
    art_missing,
    art_held,
    binding_ambiguous,
    binding_mismatch
};
inline const char* name(Refusal r) {
    static const char* names[] = {"none",
                                  "invalid",
                                  "row_transition",
                                  "catalog_missing",
                                  "native_unmapped",
                                  "sex",
                                  "profile",
                                  "axis",
                                  "body_unmapped",
                                  "body_ambiguous",
                                  "texture_unbound",
                                  "texture_variations",
                                  "gloves_unmapped",
                                  "skin_asset_missing",
                                  "alignment_unqualified",
                                  "art_missing",
                                  "art_held",
                                  "binding_ambiguous",
                                  "binding_mismatch"};
    return names[unsigned(r)];
}
// This resolves the committed recipe; it never changes skin to satisfy an outfit. B rows certify intended source
// resources, not the currently cached GPU material.
inline Refusal resolve(const cg::Catalog& c, const Raw& raw, Identity& out) {
    out = {};
    if (!raw.valid || !raw.load || !raw.actor || !raw.area || !raw.client || !raw.creature || !raw.descriptor ||
        !raw.stats || !raw.body || !raw.model || !raw.body_name[0])
        return Refusal::invalid;
    if (raw.saved_row != raw.drawn_row) return Refusal::row_transition;
    if (c.digest.empty() || c.error != cg::CatalogError::none) return Refusal::catalog_missing;
    const auto* r = c.by_row(raw.saved_row);
    if (!r) return Refusal::native_unmapped;
    if (r->sex != raw.sex) return Refusal::sex;
    if (r->profile != cg::profile_id(r->palette, r->hand_profile)) return Refusal::profile;
    Identity id;
    id.row = r->row;
    id.sex = r->sex;
    id.profile = r->profile;
    id.digest = c.digest;
    id.palette = r->palette;
    id.hand_profile = r->hand_profile;
    for (int i = 0; i < cg::axis_count; ++i) {
        const auto n = r->choice[i];
        if (n >= c.axes[i].keys.size()) return Refusal::axis;
        id.keys[i] = c.axes[i].keys[n];
    }
    if (c.palette_of(r->choice) != r->palette) return Refusal::profile;
    // Only explicit matching model cells qualify. Multiple source columns require an actual native active-body-slot
    // witness rather than arbitrary first match.
    int column = -1;
    for (size_t i = 0; i < c.app().columns.size(); ++i) {
        const auto& col = c.app().columns[i];
        if (col.size() == 6 && col.compare(0, 5, "model") == 0 && i < r->cells.size() &&
            cg::same_ci(r->cells[i], raw.body_name)) {
            if (column != -1) return Refusal::body_ambiguous;
            column = int(i);
        }
    }
    if (column < 0) return Refusal::body_unmapped;
    id.body_model = cg::lower(raw.body_name);
    std::string tc = "tex" + c.app().columns[column].substr(5);
    if (raw.alignment != 50) return Refusal::alignment_unqualified; // non-neutral material selection not yet captured
    const int ti = c.app().column(tc);
    if (ti < 0 || size_t(ti) >= r->cells.size()) return Refusal::texture_unbound;
    const auto* b = c.binding_by_prefix(r->cells[ti]);
    if (!b || b->palette != r->palette || !cg::same_ci(b->model, raw.body_name)) return Refusal::texture_unbound;
    id.texture_prefix = b->prefix;
    id.texture_source = b->source;
    // A model texture variation cannot be guessed from the armour item's model variation. Multiple variants need their own
    // native material selection proof.
    if (b->variations.size() != 1) return Refusal::texture_variations;
    id.skin_resource = b->prefix + b->variations[0];
    if (!c.texture_asset(id.skin_resource)) return Refusal::skin_asset_missing;
    if (raw.gloves.id) return Refusal::gloves_unmapped;
    out = std::move(id);
    return Refusal::none;
}
struct Binding {
    Identity exact;
    Wear clothes, gloves;
    std::string arms_model, skin_left, skin_right, mask_left, mask_right, grip_revision;
    bool held = true;
};
inline Refusal admit(const Identity& id, const Raw& raw, const Binding* rows, size_t count, const Binding*& found) {
    found = nullptr;
    for (size_t i = 0; i < count; ++i)
        if (rows[i].exact == id && rows[i].clothes == raw.clothes && rows[i].gloves == raw.gloves) {
            if (found) return Refusal::binding_ambiguous;
            found = &rows[i];
        }
    if (!found) return Refusal::art_missing;
    if (found->held) return Refusal::art_held;
    if (found->arms_model.empty() || found->skin_left.empty() || found->skin_right.empty() ||
        found->mask_left.empty() || found->mask_right.empty() || found->mask_left == found->mask_right ||
        found->grip_revision.empty())
        return Refusal::binding_mismatch;
    return Refusal::none;
}
class Owner {
    Raw raw_{};
    Identity id_{};
    Refusal why_ = Refusal::invalid;
    uint64_t revision_ = 0;
    bool have_ = false;

public:
    uint64_t observe(const Raw& raw, const Identity& id, Refusal why) {
        if (!have_ || !(raw == raw_) || !(id == id_) || why != why_) {
            if (revision_ == std::numeric_limits<uint64_t>::max()) {
                have_ = false;
                return 0;
            }
            ++revision_;
            raw_ = raw;
            id_ = id;
            why_ = why;
            have_ = true;
        }
        return revision_;
    }
    bool current(const Raw& r, const Identity& i, uint64_t rev) const {
        return have_ && why_ == Refusal::none && revision_ == rev && raw_ == r && id_ == i;
    }
    Refusal refusal() const { return why_; }
};
}
