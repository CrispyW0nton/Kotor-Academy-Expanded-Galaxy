#pragma once
#include "saber_preview_SABER01_v008.h"

namespace kja_saber01 {
class Axes {
    const Catalog& catalog_;
    SaberDesign design_;
    int first_axis_ = -1;
    Preview* preview_ = nullptr;
    bool preview_failed_ = false;
    class Axis final : public kja_chargen_choices::ExtraAxisProvider {
        Axes& owner_;
        int index_;

    public:
        Axis(Axes& o, int i) : owner_(o), index_(i) {}
        const char* key() const override {
            static const char* k[] = {"saber_form", "saber_hilt", "saber_colour", "saber_hilt2", "saber_colour2"};
            return k[index_];
        }
        const char* label() const override {
            static const char* s[] = {"Form", "Hilt", "Colour", "Hilt 2", "Colour 2"};
            return s[index_];
        }
        int count(const kja_chargen_choices::RowChoice&) override { return owner_.count(index_); }
        std::string name(int value) const override { return owner_.name(index_, value); }
        int current() const override { return owner_.current(index_); }
        bool set(int value) override { return owner_.set(index_, value); }
        bool body_framing() const override { return true; }
        void reset() override {
            if (index_ == 0) owner_.reset();
        }
        bool commit(kja_chargen_choices::ChargenChoices& c) const override {
            if (index_ != 0) return true;
            if (owner_.preview_failed_) return false;
            std::vector<Resolved> r;
            if (!owner_.catalog_.resolve(owner_.design_, r)) return false;
            c.saber = owner_.design_;
            return true;
        }
        void on_preview(const kja_chargen_choices::PreviewContext& c) override {
            if (index_ == 0) owner_.on_preview(c);
        }
    };
    std::array<Axis, 5> axes_;
    std::vector<Hilt> options(bool second) const {
        return catalog_.options(design_.form, second, second ? design_.colour2 : design_.colour1);
    }
    void normalize() {
        auto ensure = [&](bool second, std::string& key) {
            auto v = options(second);
            if (!v.empty() && std::none_of(v.begin(), v.end(), [&](const Hilt& h) { return h.key == key; }))
                key = v.front().key;
        };
        ensure(false, design_.hilt1);
        if (design_.form == SaberForm::dual)
            ensure(true, design_.hilt2);
        else {
            design_.hilt2.clear();
            design_.colour2 = 0;
        }
    }

public:
    bool enabled = false;
    explicit Axes(const Catalog& c)
        : catalog_(c), axes_{{Axis(*this, 0), Axis(*this, 1), Axis(*this, 2), Axis(*this, 3), Axis(*this, 4)}} {
        reset();
    }
    Axes(const Axes&) = delete;
    Axes& operator=(const Axes&) = delete;
    const SaberDesign& design() const { return design_; }
    void bind_preview(Preview* p) {
        if (preview_ && preview_ != p) preview_->clear();
        preview_ = p;
    }
    void reset() {
        if (preview_) preview_->clear();
        preview_failed_ = false;
        design_ = {};
        design_.valid = true;
        design_.hilt1 = "single_native";
    }
    bool register_into(kja_chargen_choices::ExtraAxisHost& host) {
        if (first_axis_ >= 0 || host.active() || host.size() + 5 > kja_chargen_choices::max_extra_axes) return false;
        // Preflight every key so registration cannot leave a partial five-axis group.
        for (int i = 0; i < host.size(); ++i)
            for (const auto& a : axes_)
                if (std::string(host.provider(kja_chargen_choices::row_axis_count + i)->key()) == a.key()) return false;
        const int first = kja_chargen_choices::row_axis_count + host.size();
        for (auto& a : axes_)
            if (!host.add(a)) return false;
        first_axis_ = first;
        return true;
    }
    int first_axis() const { return first_axis_; }
    int count(int i) const {
        if (!enabled || i < 0 || i > 4 || (i >= 3 && design_.form != SaberForm::dual)) return 0;
        return i == 0 ? 3 : (i == 2 || i == 4 ? 10 : int(options(i == 3).size()));
    }
    int current(int i) const {
        if (i == 0) return int(design_.form);
        if (i == 2 || i == 4) return i == 2 ? design_.colour1 : design_.colour2;
        if (i != 1 && i != 3) return -1;
        const auto v = options(i == 3);
        const auto& key = i == 3 ? design_.hilt2 : design_.hilt1;
        for (size_t n = 0; n < v.size(); ++n)
            if (v[n].key == key) return int(n);
        return -1;
    }
    std::string name(int i, int value) const {
        const int n = count(i);
        if (value < 0 || value >= n) return {};
        static const char* forms[] = {"Single", "Dual", "Staff"};
        static const char* colours[] = {"White",  "Red",    "Green",  "Blue",   "Yellow",
                                        "Violet", "Orange", "Silver", "Bronze", "Viridian"};
        std::string text =
            i == 0 ? forms[value] : (i == 2 || i == 4 ? colours[value] : options(i == 3)[size_t(value)].label);
        return text + " (" + std::to_string(value + 1) + "/" + std::to_string(n) + ")";
    }
    bool set(int i, int value) {
        if (value < 0 || value >= count(i)) return false;
        if (i == 0)
            design_.form = SaberForm(value);
        else if (i == 2)
            design_.colour1 = uint8_t(value);
        else if (i == 4)
            design_.colour2 = uint8_t(value);
        else
            (i == 3 ? design_.hilt2 : design_.hilt1) = options(i == 3)[size_t(value)].key;
        normalize();
        return true;
    }
    void before_rebuild(const kja_chargen_choices::PreviewContext&) noexcept {
        if (preview_) preview_->clear();
    }
    void on_preview(const kja_chargen_choices::PreviewContext& c) {
        if (!preview_) return;
        std::vector<Resolved> r;
        const int index = c.focused_axis - first_axis_;
        const bool focus = enabled && first_axis_ >= 0 && index >= 0 && index < 5 && count(index) > 0;
        if (focus) catalog_.resolve(design_, r);
        const bool ok = preview_->update(c, r, focus);
        if (!ok) preview_failed_ = true;
        // Losing focus clears attachments but cannot erase a failed preview. A successful focused render request or a
        // new session clears the latch.
        else if (focus && c.event == kja_chargen_choices::PreviewEvent::update)
            preview_failed_ = false;
    }
};
} // namespace kja_saber01
