#pragma once
// Two transient UI focus aliases; the catalog/save identity remains the existing eight-byte row choice. No
// ExtraAxisProvider registration is used.
#include "chargen_choices_RACE01UI_v001.h"
#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
namespace kja_cghair {
using Choice = kja_chargen_choices::RowChoice;
constexpr int hair_axis = 3, style_focus = kja_chargen_choices::row_axis_count + kja_chargen_choices::max_extra_axes,
              colour_focus = style_focus + 1, max_hair_values = 64, max_rows = 16384;
static_assert(style_focus == 16, "Re-audit focus aliases if the provider budget changes");
inline bool alias(int focus) {
    return focus == style_focus || focus == colour_focus;
}
inline bool key(const std::string& s, size_t max = 32) {
    if (s.empty() || s.size() > max) return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
inline bool hash(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}
inline bool text(const std::string& s) {
    if (s.empty() || s.size() > 48) return false;
    for (unsigned char c : s)
        if (c < 32 || c > 126) return false;
    return true;
}
inline bool same_other_axes(const Choice& a, const Choice& b) {
    for (size_t i = 0; i < a.size(); ++i)
        if (i != hair_axis && a[i] != b[i]) return false;
    return true;
}
enum class Route { none, shared_scalp, zabrak_crown, miraluka_mask, devaronian_f, wookiee_native, reviewed_exception };
struct FitIdentity {
    std::string species, head, head_sha256, horn_profile, gear_profile;
    int sex = -1;
    Route route = Route::none;
    std::string head_mdx_sha256;
    bool same(const FitIdentity& x) const {
        return species == x.species && head == x.head && head_sha256 == x.head_sha256 && sex == x.sex &&
               route == x.route && horn_profile == x.horn_profile && gear_profile == x.gear_profile &&
               head_mdx_sha256 == x.head_mdx_sha256;
    }
    bool valid() const {
        return key(species) && key(head, 16) && hash(head_sha256) && hash(head_mdx_sha256) && (sex == 0 || sex == 1) &&
               route != Route::none && key(horn_profile) && key(gear_profile);
    }
};
inline bool fit_domain(const FitIdentity& a, int family_a, const FitIdentity& b, int family_b) {
    if (a.route == Route::wookiee_native && b.route == Route::wookiee_native && family_a >= 0 && family_b >= 0)
        return family_a == family_b && a.species == b.species && a.sex == b.sex && a.horn_profile == b.horn_profile &&
               a.gear_profile == b.gear_profile;
    return a.same(b);
}
struct Context {
    FitIdentity fit;
    uint64_t epoch = 0, revision = 0;
    std::string catalog_sha256;
    int integrated_family = -1;
    bool valid() const { return fit.valid() && epoch && revision && hash(catalog_sha256); }
    bool same(const Context& x) const {
        return fit_domain(fit, integrated_family, x.fit, x.integrated_family) && epoch == x.epoch &&
               revision == x.revision && catalog_sha256 == x.catalog_sha256;
    }
};
// Release facts are supplied by the hash-bound intake, not inferred from files. This structure is not an art/native
// approval mechanism; the content assembler must verify the producer receipts before constructing a released binding.
inline bool internal_preview_build(bool requested) {
#if defined(KJA_M17_INTERNAL_PREVIEW) && KJA_M17_INTERNAL_PREVIEW == 1
    return requested;
#else
    (void)requested;
    return false;
#endif
}
struct Release {
    bool fit = false, geometry = false, uv = false, material = false, native_readback = false, artist = false,
         in_game = false;
    bool preview_safe() const { return fit && geometry && uv && material && native_readback; }
    bool complete() const { return preview_safe() && artist && in_game; }
};
struct Binding {
    int row = -1;
    Choice choice{};
    FitIdentity fit;
    std::string hair_key, style, style_name, colour, colour_name, default_colour;
    std::string model, mdl_sha256, mdx_sha256, atlas, atlas_sha256, release_sha256;
    bool integrated = false;
    Release release;
    int integrated_family = -1;
    bool head_free = false; // Legacy defaults false.
    bool valid() const {
        for (auto v : choice)
            if (v >= max_hair_values) return false;
        return row >= 0 && row < max_rows && fit.valid() && fit.head != "pfha05" && model != "pfha05" &&
               key(hair_key) && key(style) && key(colour) && key(default_colour) && text(style_name) &&
               text(colour_name) && key(model, 16) && hash(mdl_sha256) && hash(mdx_sha256) && key(atlas, 16) &&
               hash(atlas_sha256) && hash(release_sha256) && (integrated == (fit.route == Route::wookiee_native));
    }
};
class Table {
    std::string catalog_;
    std::vector<Binding> bindings_;
    std::set<int> rejected_;
    bool sealed_ = false;

public:
    explicit Table(std::string catalog) : catalog_(std::move(catalog)) {}
    const std::string& catalog() const { return catalog_; }
    const std::vector<Binding>& bindings() const { return bindings_; }
    bool sealed() const { return sealed_; }
    bool manages(int row) const {
        if (rejected_.count(row)) return true;
        for (const auto& b : bindings_)
            if (b.row == row) return true;
        return false;
    }
    bool reject(int row) { return !sealed_ && row >= 0 && row < max_rows && rejected_.insert(row).second; }
    bool allowed(int row, bool internal = false) const {
        if (rejected_.count(row)) return false;
        for (const auto& b : bindings_)
            if (b.row == row)
                return b.release.complete() || (internal_preview_build(internal) && b.release.preview_safe());
        return true;
    }
    bool seal() {
        if (!hash(catalog_)) return false;
        sealed_ = true;
        return true;
    }
    bool add(Binding value) {
        if (sealed_ || !hash(catalog_) || !value.valid() || bindings_.size() >= max_rows) return false;
        for (const auto& old : bindings_) {
            if (old.row == value.row) return false;
            if (!fit_domain(old.fit, old.integrated_family, value.fit, value.integrated_family) ||
                !same_other_axes(old.choice, value.choice))
                continue;
            // One stable Hair byte must decode to one pair in this exact domain.
            if (old.choice[hair_axis] == value.choice[hair_axis] ||
                (old.style == value.style && old.colour == value.colour))
                return false;
            if (old.style == value.style &&
                (old.style_name != value.style_name || old.default_colour != value.default_colour))
                return false;
            if (old.colour == value.colour && old.colour_name != value.colour_name) return false;
        }
        bindings_.push_back(std::move(value));
        return true;
    }
};
struct Selection {
    Context context;
    Choice choice{};
    int row = -1;
    std::string hair_key, style, colour, model;
};
class Domain {
    std::shared_ptr<const Table> snapshot_;
    Context context_;
    Choice current_{};
    std::vector<const Binding*> offered_;
    const Binding* find(const std::string& style, const std::string& colour) const {
        for (const auto* b : offered_)
            if (b->style == style && b->colour == colour) return b;
        return nullptr;
    }
    const Binding* current() const {
        for (const auto* b : offered_)
            if (b->choice == current_) return b;
        return nullptr;
    }
    bool make(const Binding* b, Selection& out) const {
        if (!b) return false;
        out = {context_, b->choice, b->row, b->hair_key, b->style, b->colour, b->model};
        return true;
    }

public:
    Domain() = default;
    const Context& context() const { return context_; }
    // allowed_rows must come from the session's reachable, non-rejected recipes in the actual native portrait/base
    // domain. Never enumerate a Cartesian product.
    Domain(std::shared_ptr<const Table> snapshot, Context context, Choice current, const std::vector<int>& allowed_rows,
           bool internal = false)
        : snapshot_(std::move(snapshot)), context_(std::move(context)), current_(current) {
        if (!snapshot_ || !snapshot_->sealed() || !context_.valid() || snapshot_->catalog() != context_.catalog_sha256)
            return;
        for (auto v : current_)
            if (v >= max_hair_values) return;
        const std::set<int> rows(allowed_rows.begin(), allowed_rows.end());
        std::set<unsigned> ids;
        for (const auto& b : snapshot_->bindings())
            if (snapshot_->allowed(b.row, internal) &&
                fit_domain(b.fit, b.integrated_family, context_.fit, context_.integrated_family) &&
                same_other_axes(b.choice, current_) && rows.count(b.row)) {
                if (!ids.insert(b.choice[hair_axis]).second) {
                    offered_.clear();
                    return;
                }
                offered_.push_back(&b);
            }
    }
    std::vector<std::string> styles() const {
        std::vector<std::string> out;
        const auto* old = current();
        for (const auto* b : offered_) {
            if (std::find(out.begin(), out.end(), b->style) != out.end()) continue;
            if ((old && find(b->style, old->colour)) || find(b->style, b->default_colour)) out.push_back(b->style);
        }
        return out;
    }
    std::vector<std::string> colours() const {
        std::vector<std::string> out;
        const auto* old = current();
        if (!old) return out;
        for (const auto* b : offered_)
            if (b->style == old->style) out.push_back(b->colour);
        return out;
    }
    bool visible(int focus) const {
        return focus == style_focus    ? context_.fit.route != Route::wookiee_native && !styles().empty()
               : focus == colour_focus ? !colours().empty()
                                       : false;
    }
    bool live(int focus) const {
        return focus == style_focus ? styles().size() > 1 : focus == colour_focus ? colours().size() > 1 : false;
    }
    std::string option(int focus) const {
        if (context_.fit.route == Route::wookiee_native) return focus == colour_focus ? "Fur colour" : "";
        return focus == style_focus ? "Hair style" : focus == colour_focus ? "Hair colour" : "";
    }
    std::string style_key() const {
        const auto* b = current();
        return b ? b->style : std::string();
    }
    std::string value(int focus) const {
        const auto* b = current();
        if (!b) return "";
        return focus == style_focus ? b->style_name : focus == colour_focus ? b->colour_name : "";
    }
    bool choose_style(const std::string& style, Selection& out) const {
        const auto* old = current();
        if (old)
            if (const auto* exact = find(style, old->colour)) return make(exact, out);
        for (const auto* b : offered_)
            if (b->style == style) return make(find(style, b->default_colour), out);
        return false;
    }
    bool choose_colour(const std::string& colour, Selection& out) const {
        const auto* old = current();
        return old && make(find(old->style, colour), out);
    }
    bool step(int focus, int direction, Selection& out) const {
        if (direction != 1 && direction != -1) return false;
        const auto* old = current();
        const auto values = focus == style_focus    ? styles()
                            : focus == colour_focus ? colours()
                                                    : std::vector<std::string>{};
        if (values.size() < 2) return false;
        const std::string value = old ? (focus == style_focus ? old->style : old->colour) : std::string();
        auto i = std::find(values.begin(), values.end(), value);
        const int n = int(values.size());
        // An unmapped legacy key enters the requested edge without inventing a colour.
        const int at = i == values.end() ? (direction > 0 ? -1 : 0) : int(i - values.begin());
        const auto& next = values[size_t((at + direction + n) % n)];
        return focus == style_focus ? choose_style(next, out) : choose_colour(next, out);
    }
    bool revalidate(const Context& live, const Selection& selected) const {
        if (!context_.same(live) || !selected.context.same(live)) return false;
        const auto* b = find(selected.style, selected.colour);
        return b && selected.choice == b->choice && selected.row == b->row && selected.hair_key == b->hair_key &&
               selected.model == b->model;
    }
};
}
