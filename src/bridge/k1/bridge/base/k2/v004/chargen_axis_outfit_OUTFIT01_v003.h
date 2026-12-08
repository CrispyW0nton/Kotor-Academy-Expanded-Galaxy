#pragma once
// Concrete RACE01-UI S1 provider.
#include "chargen_axis_outfit_OUTFIT01_v001.h"
#include "chargen_choices_RACE01UI_v001.h"
namespace kja_outfit_axis {
struct Definition {
    unsigned id = 0;
    std::string label;
    bool male = false, female = false, chargen = false, qualified = false;
};
class Provider final : public kja_chargen_choices::ExtraAxisProvider {
public:
    using ContextFn = bool (*)(void*, const kja_chargen_choices::RowChoice&, RowChoice&);
    using PreviewFn = bool (*)(void*, const kja_chargen_choices::PreviewContext&, unsigned);

private:
    std::vector<Definition> definitions_;
    std::vector<size_t> visible_;
    int value_ = 0;
    void* context_ = nullptr;
    ContextFn context_fn_ = nullptr;
    PreviewFn preview_fn_ = nullptr;
    bool resolver_live_ = false, preview_ok_ = false;
    unsigned preview_id_ = 0;
    uint64_t preview_epoch_ = 0;

public:
    Provider(std::vector<Definition> definitions, void* context, ContextFn map, PreviewFn preview)
        : definitions_(std::move(definitions)), context_(context), context_fn_(map), preview_fn_(preview) {}
    // Remains off until both native resolver and preview are qualified; an offline pass cannot set this in the game.
    void resolver_live(bool enabled) {
        resolver_live_ = enabled;
        if (!enabled) reset();
    }
    const char* key() const override { return "outfit"; }
    const char* label() const override { return "Outfit"; }
    int count(const kja_chargen_choices::RowChoice& row) override {
        const unsigned keep = id();
        visible_.clear();
        value_ = 0;
        RowChoice choice;
        if (!resolver_live_ || !context_fn_ || !preview_fn_ || !context_fn_(context_, row, choice) ||
            !choice.wearable_body)
            return 0;
        std::array<bool, 256> seen{};
        for (size_t i = 0; i < definitions_.size(); ++i) {
            const auto& d = definitions_[i];
            if (!d.qualified || !d.chargen || d.id < 1 || d.id > 255 || d.label.empty()) continue;
            if ((choice.sex == kja_outfit::Sex::male && d.male) ||
                (choice.sex == kja_outfit::Sex::female && d.female)) {
                if (seen[d.id]) {
                    visible_.clear();
                    return 0;
                }
                seen[d.id] = true;
                if (keep == d.id) value_ = int(visible_.size());
                visible_.push_back(i);
            }
        }
        return int(visible_.size());
    }
    std::string name(int v) const override {
        if (v < 0 || size_t(v) >= visible_.size()) return {};
        return definitions_[visible_[size_t(v)]].label + " (" + std::to_string(v + 1) + "/" +
               std::to_string(visible_.size()) + ")";
    }
    int current() const override { return value_; }
    bool set(int v) override {
        if (v < 0 || size_t(v) >= visible_.size()) return false;
        value_ = v;
        return true;
    }
    bool body_framing() const override { return true; }
    unsigned id() const {
        return value_ >= 0 && size_t(value_) < visible_.size() ? definitions_[visible_[size_t(value_)]].id : 0;
    }
    void on_preview(const kja_chargen_choices::PreviewContext& ctx) override {
        const unsigned selected = ctx.event == kja_chargen_choices::PreviewEvent::leave ? 0 : id();
        preview_ok_ = preview_fn_ && preview_fn_(context_, ctx, selected);
        preview_id_ = selected;
        preview_epoch_ = ctx.session_epoch;
        if (ctx.event == kja_chargen_choices::PreviewEvent::leave) preview_ok_ = false;
    }
    void reset() override {
        visible_.clear();
        value_ = 0;
        preview_ok_ = false;
        preview_id_ = 0;
        preview_epoch_ = 0;
    }
    bool commit(kja_chargen_choices::ChargenChoices& choices) const override {
        if (!id() || !preview_ok_ || !preview_epoch_ || preview_id_ != id()) return false;
        choices.outfit_id = id();
        return true;
    }
};
}
