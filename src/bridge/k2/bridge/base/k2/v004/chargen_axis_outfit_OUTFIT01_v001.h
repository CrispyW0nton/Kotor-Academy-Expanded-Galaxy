#pragma once
// Adapter surface for RACE01-UI's ExtraAxisProvider. Bind these methods when its published header is accepted. This
// header neither edits row axes nor installs UI.
#include "outfit_resolver_OUTFIT01_v001.h"
#include <cstddef>
#include <vector>
namespace kja_outfit_axis {
struct RowChoice {
    kja_outfit::Sex sex = kja_outfit::Sex::unsupported;
    bool wearable_body = false;
};
struct Entry {
    unsigned id = 0;
    const char* label = "";
    bool male = false, female = false, chargen = false, qualified = false;
};
class Axis {
    std::vector<Entry> entries_;
    std::vector<size_t> visible_;
    size_t value_ = 0;

public:
    const char* key() const { return "outfit"; }
    const char* label() const { return "Outfit"; }
    // One refresh after a row-context change; preserves the chosen ID where offered. Unqualified/late unlock/companion
    // entries are never offered by the extra axis.
    void catalog(std::vector<Entry> entries) {
        entries_ = std::move(entries);
        visible_.clear();
        value_ = 0;
    }
    size_t count(const RowChoice& row) {
        const unsigned keep = outfit_id();
        visible_.clear();
        value_ = 0;
        if (!row.wearable_body) return 0;
        for (size_t i = 0; i < entries_.size(); ++i) {
            const Entry& e = entries_[i];
            if (!e.qualified || !e.chargen || e.id < 1 || e.id > 255) continue;
            if ((row.sex == kja_outfit::Sex::male && e.male) || (row.sex == kja_outfit::Sex::female && e.female)) {
                if (e.id == keep) value_ = visible_.size();
                visible_.push_back(i);
            }
        }
        return visible_.size();
    }
    size_t current() const { return value_; }
    bool set(size_t v) {
        if (v >= visible_.size()) return false;
        value_ = v;
        return true;
    }
    bool step(int dir) {
        if (visible_.size() < 2 || (dir != 1 && dir != -1)) return false;
        value_ = dir == 1 ? (value_ + 1) % visible_.size() : (value_ + visible_.size() - 1) % visible_.size();
        return true;
    }
    const char* name(size_t v) const { return v < visible_.size() ? entries_[visible_[v]].label : ""; }
    unsigned outfit_id() const { return value_ < visible_.size() ? entries_[visible_[value_]].id : 0; }
    template <class ChargenChoices> void commit(ChargenChoices& choices) const { choices.outfit_id = outfit_id(); }
    // The host supplies a transient context keyed by GUI+0x68, and must revoke it on preview destruction/cancel. No
    // creature pointer survives this callback here.
    template <class PreviewContext> bool on_preview(PreviewContext& context) const {
        return outfit_id() != 0 && context.apply_outfit(outfit_id());
    }
};
}
