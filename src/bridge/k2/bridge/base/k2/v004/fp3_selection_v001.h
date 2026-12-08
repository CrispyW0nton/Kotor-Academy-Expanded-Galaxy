#pragma once
// Production selection: availability is an offline engineering fact.
#include "fp_family_intake_FPFAMILY01_v001.h"
#include <algorithm>
#include <deque>
#include <string>
#include <vector>
namespace kja_fp3 {
struct Clip;
struct Weapon;
struct Arm {
    const char* model;
    const char* texture;
    uint64_t revision;
    const kja_fpintake::Resource* resources;
    unsigned resource_count;
    kja_fpload::Asset loaded;
    kja_fpintake::Runtime runtime{};
    uint64_t binding_revision = 0;
    const Clip* clips = nullptr;
    unsigned clip_count = 0;
    const Weapon* paired_weapon = nullptr;
    float horizontal_fov = 0;
    const Weapon* paired_left_weapon = nullptr;
};
struct ArmOverride {
    const char* base_arm;
    const char* weapon;
    Arm arm;
};
struct Appearance {
    unsigned row, arm, sex;
    const char* bodies;
};
// The production registry has process lifetime. Cache only row identity in the immutable table. Recipe, sex, body,
// equipment and slot checks stay live.
struct AppearanceIndex {
    const Appearance* table = nullptr;
    unsigned size = 0;
    uint16_t slots[1u << 16]{}; // 0 missing, 0xffff ambiguous, otherwise one-based index
    void bind_immutable(const Appearance* rows, unsigned count) {
        if (rows == table && count == size) return;
        table = nullptr;
        size = 0;
        if (!rows || count >= 0xffffu) return;
        std::fill_n(slots, 1u << 16, uint16_t(0));
        for (unsigned i = 0; i < count; ++i) {
            const auto key = rows[i].row;
            if (key >= 1u << 16) continue;
            auto& slot = slots[key];
            slot = slot ? uint16_t(0xffffu) : uint16_t(i + 1);
        }
        size = count;
        table = rows;
    }
    const Appearance* unique(const Appearance* rows, unsigned count, unsigned key) const {
        if (rows && rows == table && count == size && key < 1u << 16) {
            const auto slot = slots[key];
            return slot && slot != 0xffffu ? rows + slot - 1 : nullptr;
        }
        const Appearance* result = nullptr;
        for (unsigned i = 0; i < count; ++i)
            if (rows[i].row == key) {
                if (result) return nullptr;
                result = rows + i;
            }
        return result;
    }
};
inline AppearanceIndex appearance_index;
struct Weapon {
    const char* model;
    unsigned base, weapon_class;
    const kja_fpintake::Resource* resources;
    unsigned resource_count;
    kja_fpload::Asset loaded[2];
};
struct Clip {
    const char* name;
    double seconds;
};
#include "fp_focused_banks_generated_v001.h"
// Saved appearance may lag the live descriptor across a same-donor outfit/head change. No cross-species/sex/skin
// substitution is permitted by this repair.
inline bool coherent_transition(const kja_fpskin::Raw& raw, const Appearance* rows, unsigned count) {
    if (!raw.valid || raw.saved_row == raw.drawn_row || raw.sex > 1 || !raw.body_name[0]) return false;
    const auto* saved = appearance_index.unique(rows, count, raw.saved_row);
    const auto* drawn = appearance_index.unique(rows, count, raw.drawn_row);
    if (!saved || !drawn || saved->arm != drawn->arm || saved->sex != raw.sex || drawn->sex != raw.sex) return false;
    const auto body = "|" + kja_fpskin::cg::lower(raw.body_name) + "|";
    return saved->bodies && drawn->bodies && std::string(saved->bodies).find(body) != std::string::npos &&
           std::string(drawn->bodies).find(body) != std::string::npos;
}
// Recipe/equal-row and coherent policies precede native-row admission.
enum class Policy { existing, coherent, native_row, refused, recipe_row };
inline const char* policy_name(Policy p) {
    switch (p) {
        case Policy::existing: return "existing";
        case Policy::coherent: return "coherent";
        case Policy::native_row: return "native_row";
        case Policy::recipe_row: return "recipe_row";
        default: return "refused";
    }
}
struct Admission {
    Policy policy = Policy::refused;
    unsigned row = 0xffff;
    int donor = -1;
};
inline Admission row_admission(const kja_fpskin::cg::Catalog& c, const kja_fpskin::Raw& raw, const Appearance* rows,
                               unsigned count) {
    if (!raw.valid || raw.sex > 1 || !raw.body_name[0] || c.digest.empty() ||
        c.error != kja_fpskin::cg::CatalogError::none)
        return {};
    if (raw.saved_row == raw.drawn_row) return {Policy::existing, raw.saved_row, -1};
    if (coherent_transition(raw, rows, count)) return {Policy::coherent, raw.drawn_row, -1};
    // The controlled client's saved native placeholder can lag its drawn recipe. Keep the saved capture intact; qualify
    // the live row/sex/body.
    const auto* recipe = c.by_row(raw.drawn_row);
    if (recipe && !c.by_row(raw.saved_row) && raw.saved_row < unsigned(c.app().existing)) {
        if (recipe->sex != raw.sex) return {};
        const auto* app = appearance_index.unique(rows, count, raw.drawn_row);
        if (!app || app->sex != raw.sex || !app->bodies) return {};
        const auto body = "|" + kja_fpskin::cg::lower(raw.body_name) + "|";
        if (std::string(app->bodies).find(body) == std::string::npos) return {};
        bool witness = false;
        for (unsigned i = 0; i < c.app().columns.size(); ++i) {
            const auto& col = c.app().columns[i];
            if (((col.size() == 6 && col.compare(0, 5, "model") == 0) || col == "race") && i < recipe->cells.size() &&
                kja_fpskin::cg::same_ci(recipe->cells[i], raw.body_name))
                witness = true;
        }
        if (!witness) return {};
        return {Policy::recipe_row, raw.drawn_row, int(app->arm)};
    }
    // A recipe identity is never discarded in favor of a native donor. The drawn row must itself be native, within the
    // sex-qualified PC domain, and unique.
    if (c.by_row(raw.saved_row) || c.by_row(raw.drawn_row)) return {};
    bool player = false;
    for (const auto& g : c.groups)
        if (g.sex == raw.sex && g.has(raw.drawn_row)) player = true;
    if (!player) return {};
    const auto* app = appearance_index.unique(rows, count, raw.drawn_row);
    if (!app || app->sex != raw.sex || !app->bodies) return {};
    const auto body = "|" + kja_fpskin::cg::lower(raw.body_name) + "|";
    if (std::string(app->bodies).find(body) == std::string::npos) return {};
    return {Policy::native_row, raw.drawn_row, int(app->arm)};
}
inline bool private_arm_scene(Policy policy) {
    return policy != Policy::native_row;
}
inline std::string native_row_note(unsigned saved, unsigned drawn, int donor) {
    return "FPSKIN01 admitted=1 policy=native_row saved=" + std::to_string(saved) + " drawn=" + std::to_string(drawn) +
           " donor=" + std::to_string(donor);
}
class AdmissionLog {
    uint64_t last_ = 0;

public:
    bool emit(uint64_t revision, bool admitted, Policy policy) {
        if (!revision || revision == last_) return false;
        last_ = revision;
        return admitted && (policy == Policy::native_row || policy == Policy::recipe_row);
    }
};
inline float vertical_fov(float horizontal, int w, int h) {
    if (!std::isfinite(horizontal) || horizontal < 80 || horizontal > 110 || w < 1 || h < 1) return 0;
    return float(2 * std::atan(std::tan(horizontal * 3.14159265358979323846 / 360) * double(h) / w) * 180 /
                 3.14159265358979323846);
}
struct Owned {
    kja_fpintake::Row row;
    kja_fpskin::Identity identity;
    std::vector<kja_fpintake::Resource> resources;
};
template <class Snapshot>
const kja_fpintake::Row* select(const Snapshot& s, const kja_fpskin::cg::Catalog& catalog, const kja_fpskin::Raw& raw,
                                kja_fpskin::Identity& id, const Arm* arms, unsigned arm_count,
                                const Appearance* appearances, unsigned appearance_count, const Weapon* weapons,
                                unsigned weapon_count, const Clip* clips, unsigned clip_count,
                                const ArmOverride* overrides = nullptr, unsigned override_count = 0) {
    using namespace kja_fpintake;
    if (!raw.valid || !s.identity_valid() || !raw.body_name[0] || raw.sex > 1 ||
        catalog.error != kja_fpskin::cg::CatalogError::none || catalog.digest.empty())
        return nullptr;
    const auto admission = row_admission(catalog, raw, appearances, appearance_count);
    if (admission.policy == Policy::refused) return nullptr;
    const auto row = admission.row;
    const auto* recipe = catalog.by_row(row);
    if (recipe && recipe->sex != raw.sex) return nullptr;
    const auto* app = appearance_index.unique(appearances, appearance_count, row);
    if (!app || app->arm >= arm_count || app->sex != raw.sex) return nullptr;
    const Arm* selected_arm = &arms[app->arm];
    if (!recipe) {
        bool player = false;
        for (const auto& g : catalog.groups)
            if (g.sex == raw.sex && g.has(row)) player = true;
        if (!player) return nullptr;
    }
    // A different active body must still be one of this committed recipe's body columns. This keeps transitions to
    // droid/creature disguises on body arms.
    bool body = false;
    if (recipe)
        for (unsigned i = 0; i < catalog.app().columns.size(); ++i) {
            const auto& c = catalog.app().columns[i];
            if ((c.size() == 6 && c.compare(0, 5, "model") == 0) || c == "race")
                if (i < recipe->cells.size() && kja_fpskin::cg::same_ci(recipe->cells[i], raw.body_name)) body = true;
        }
    else
        body = app->bodies &&
               std::string(app->bodies).find("|" + kja_fpskin::cg::lower(raw.body_name) + "|") != std::string::npos;
    if (!body) return nullptr;
    const Weapon* found[2]{};
    for (unsigned hand = 0; hand < 2; ++hand) {
        const auto& item = s.hands[hand];
        if (!item.id) continue;
        for (unsigned i = 0; i < weapon_count; ++i)
            if (weapons[i].base == item.base_item && eq(weapons[i].model, item.model)) {
                if (found[hand]) return nullptr;
                found[hand] = weapons + i;
            }
        if (!found[hand]) return nullptr;
    }
    if (!found[0] || (found[1] && (found[0]->weapon_class != KJA_W_PISTOL || found[1]->weapon_class != KJA_W_PISTOL)))
        return nullptr;
    // Select a private support-pose revision for this exact weapon and base arm.
    if (!found[1]) {
        bool hit = false;
        for (unsigned i = 0; i < override_count; ++i)
            if (eq(overrides[i].base_arm, arms[app->arm].model) && eq(overrides[i].weapon, found[0]->model)) {
                if (hit) return nullptr;
                selected_arm = &overrides[i].arm;
                hit = true;
            }
    }
    if (const auto* focused = focused_bank_arm(arms[app->arm], *found[0], found[1], raw)) {
        selected_arm = focused;
        if (focused->paired_weapon) found[0] = focused->paired_weapon;
        if (found[1] && focused->paired_left_weapon) found[1] = focused->paired_left_weapon;
    }
    const auto& arm = *selected_arm;
    id = {};
    id.row = row;
    id.sex = raw.sex;
    id.digest = catalog.digest;
    id.palette = recipe ? recipe->palette : "native";
    id.hand_profile = recipe ? recipe->hand_profile : "native-player";
    id.profile = recipe ? recipe->profile : kja_fpskin::cg::profile_id(id.palette, id.hand_profile);
    for (unsigned i = 0; i < id.keys.size(); ++i) {
        unsigned choice = recipe ? recipe->choice[i] : 0;
        if (choice >= catalog.axes[i].keys.size()) return nullptr;
        id.keys[i] = catalog.axes[i].keys[choice];
    }
    id.body_model = kja_fpskin::cg::lower(raw.body_name);
    id.texture_prefix = arm.texture;
    id.texture_source = arm.texture;
    id.skin_resource = arm.texture;
    static std::deque<Owned> cache;
    for (auto& owned : cache)
        if (owned.identity == id && owned.row.skin.matches(id, raw) && matches(owned.row, s)) return &owned.row;
    cache.emplace_back();
    auto& o = cache.back();
    o.identity = id;
    auto& r = o.row;
    r.production = true;
    r.held = false;
    r.family = found[1]                                                                              ? Family::dual
               : found[0]->weapon_class == KJA_W_PISTOL                                              ? Family::single
               : (found[0]->weapon_class == KJA_W_HEAVY || found[0]->weapon_class == KJA_W_REPEATER) ? Family::heavy
                                                                                                     : Family::rifle;
    // NativeOps treats its initial clip as part of the asset configuration. Give each family its own revision so rifle ->
    // pistol does not reuse one revision with a different initial clip and disable the dedicated presenter.
    r.asset_revision =
        arm.runtime.authored_clock ? arm.revision : arm.revision ^ (0x9e3779b97f4a7c15ull * (uint64_t(r.family) + 1));
    if (!r.asset_revision) r.asset_revision = 1;
    r.binding_revision = arm.binding_revision ? arm.binding_revision : r.asset_revision;
    r.runtime = arm.runtime;
    r.arms_model = arm.model;
    r.camera_hook = "fp_camera";
    r.fov_v = vertical_fov(arm.horizontal_fov > 0 ? arm.horizontal_fov : 96.41849f, 16, 9);
    r.skin.row = id.row;
    r.skin.sex = id.sex;
    r.skin.profile = id.profile;
    r.skin.digest = o.identity.digest.c_str();
    r.skin.palette = o.identity.palette.c_str();
    r.skin.hand_profile = o.identity.hand_profile.c_str();
    for (unsigned i = 0; i < id.keys.size(); ++i) r.skin.keys[i] = o.identity.keys[i].c_str();
    r.skin.body_model = o.identity.body_model.c_str();
    r.skin.texture_prefix = arm.texture;
    r.skin.texture_source = arm.texture;
    r.skin.skin_resource = arm.texture;
    auto wear = [](const kja_fpskin::Wear& w) { return Wear{!w.id, w.base, w.variation, w.model}; };
    // Persist garment model strings along with the selection; no pointers to the transient native Raw capture may escape
    // this function.
    static std::deque<std::string> wear_names;
    wear_names.emplace_back(raw.clothes.model);
    r.skin.clothes = wear(raw.clothes);
    r.skin.clothes.model = wear_names.back().c_str();
    wear_names.emplace_back(raw.gloves.model);
    r.skin.gloves = wear(raw.gloves);
    r.skin.gloves.model = wear_names.back().c_str();
    r.skin_left = r.skin_right = arm.texture;
    r.holster_lifecycle = r.unarmed_lifecycle = true;
    r.loaded[0] = arm.loaded;
    auto add = [&](const Resource* p, unsigned count) {
        for (unsigned i = 0; i < count; ++i) {
            bool exists = false;
            for (const auto& old : o.resources)
                if (eq(old.name, p[i].name) && old.type == p[i].type) {
                    if (old.size != p[i].size || !eq(old.sha, p[i].sha)) return false;
                    exists = true;
                }
            if (!exists) o.resources.push_back(p[i]);
        }
        return true;
    };
    if (!add(arm.resources, arm.resource_count)) return nullptr;
    for (unsigned i = 0; i < 2; ++i)
        if (found[i]) {
            r.model[i] = found[i]->model;
            r.base[i] = found[i]->base;
            r.weapon_class[i] = found[i]->weapon_class;
            r.variation[i] = s.hands[i].variation;
            r.gender[i] = s.hands[i].gender;
            r.loaded[i + 1] = found[i]->loaded[i];
            if (!add(found[i]->resources, found[i]->resource_count)) return nullptr;
        }
    for (unsigned i = 1; i < unsigned(kja_fpauthored::Action::count); ++i) {
        auto action = kja_fpauthored::Action(i);
        const auto* name = kja_fpauthored::name(r.family, action);
        const auto* bank_clips = arm.clips ? arm.clips : clips;
        const unsigned bank_count = arm.clips ? arm.clip_count : clip_count;
        for (unsigned j = 0; j < bank_count; ++j)
            if (eq(name, bank_clips[j].name)) r.clips[i] = {false, true, bank_clips[j].seconds};
    }
    r.resources = o.resources.data();
    r.resource_count = unsigned(o.resources.size());
    if (!valid(r)) {
        cache.pop_back();
        return nullptr;
    }
    return &r;
}
}
