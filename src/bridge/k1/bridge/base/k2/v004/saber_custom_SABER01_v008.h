#pragma once
// SABER01b policy and explicitly gated native resource adapter. No automatic activation. S-MV: variation is a table
// lookup, never arithmetic on a hilt ordinal.
#include "chargen_choices_RACE01UI_v001.h"
#include <algorithm>
#include <array>
#include <string>
#include <vector>
#include <functional>
#include <cstdio>
#include "chargen_lifecycle_RACE01UI_v001.h"

namespace kja_saber01 {
using kja_chargen_choices::SaberDesign;
using kja_chargen_choices::SaberForm;
enum class Family { single, short_blade, staff };
inline const char* family_key(Family f) {
    switch (f) {
        case Family::single: return "single";
        case Family::short_blade: return "short";
        case Family::staff: return "staff";
    }
    return "";
}
inline bool valid_family(Family f) {
    return *family_key(f) != 0;
}
constexpr int kStandardStrref = 129;
constexpr int kMarkerDeclined = 3;
using StockMvTable = std::array<std::array<int, 10>, 3>;
using ResourceExists = std::function<bool(const char*, uint16_t)>;
inline const char* colour_label(int index) {
    static const char* labels[] = {"Cyan",   "Red",    "Green",  "Blue",   "Yellow",
                                   "Violet", "Orange", "Silver", "Bronze", "Viridian"};
    return index >= 0 && index < 10 ? labels[index] : nullptr;
}
inline std::string model_name(Family, int);
inline std::string converted_resref(Family f, int mv) {
    if ((f != Family::single && f != Family::staff) || mv < 1 || mv > 255) return {};
    char b[17]{};
    std::snprintf(b, sizeof b, f == Family::single ? "kja_lsb_%03d" : "kja_dsb_%03d", mv);
    return b;
}
struct ReverseHit {
    std::string key;
    int colour = -1;
    bool standard = false;
};
struct StockTemplateRow {
    Family family = Family::single;
    int colour = -1;
    std::string uti, model;
};
class StockTemplates {
    std::array<StockTemplateRow, 30> rows_{};
    bool ready_ = false;

public:
    bool load(const std::vector<StockTemplateRow>& rows, bool idle) {
        if (!idle) return false;
        ready_ = false;
        if (rows.size() != rows_.size()) return false;
        std::array<bool, 30> seen{};
        auto next = rows_;
        for (const auto& r : rows) {
            if (!valid_family(r.family) || r.colour < 0 || r.colour > 9 || r.uti.empty() || r.uti.size() > 16 ||
                r.model.empty() || r.model.size() > 16 || !kja_chargen_choices::valid_key(r.uti) ||
                !kja_chargen_choices::valid_key(r.model))
                return false;
            const size_t i = size_t(r.family) * 10 + size_t(r.colour);
            if (seen[i]) return false;
            seen[i] = true;
            next[i] = r;
        }
        rows_ = std::move(next);
        ready_ = true;
        return true;
    }
    bool ready() const { return ready_; }
    const StockTemplateRow* row(Family f, int c) const {
        return ready_ && valid_family(f) && c >= 0 && c < 10 ? &rows_[size_t(f) * 10 + size_t(c)] : nullptr;
    }
    StockMvTable mv_table() const {
        StockMvTable t{};
        for (auto& f : t) f.fill(-1);
        if (!ready_) return t;
        for (const auto& r : rows_) {
            const auto pos = r.model.rfind('_');
            int mv = 0;
            if (pos == std::string::npos || r.model.size() - pos != 4) continue;
            bool ok = true;
            for (size_t i = pos + 1; i < r.model.size(); ++i) {
                const char c = r.model[i];
                if (c < '0' || c > '9') {
                    ok = false;
                    break;
                }
                mv = mv * 10 + c - '0';
            }
            if (ok && mv > 0 && mv <= 255) t[size_t(r.family)][size_t(r.colour)] = mv;
        }
        return t;
    }
    template <class Exists>
    bool lookup(Family family, int colour, char (&out)[17], Exists exists, bool model = false) const {
        std::fill(std::begin(out), std::end(out), '\0');
        if (!ready_ || !valid_family(family) || colour < 0 || colour > 9) return false;
        const auto& r = rows_[size_t(family) * 10 + size_t(colour)];
        const auto& s = model ? r.model : r.uti;
        if (!exists(s.c_str(), uint16_t(model ? 2002 : 2025))) return false;
        // MDX may legitimately have zero bytes, but must resolve.
        if (model && !exists(s.c_str(), uint16_t(3008))) return false;
        std::copy(s.begin(), s.end(), out);
        return true;
    }
};

struct MvRow {
    Family family = Family::single;
    std::string hilt, label; // label supplied by the catalog/TLK adapter, never inferred from an MV
    int colour = 0, mv = 0;
    bool reserved = false, available = false;
};
struct Hilt {
    Family family;
    std::string key, label;
};
struct Resolved {
    Family family = Family::single;
    std::string key;
    int colour = 0, mv = -1; // 1 means native effective UTI owns ModelVariation
    bool converted = false;
};
inline bool granted_identity_matches(const Resolved& r, int base, int mv) {
    if (!valid_family(r.family)) return false;
    const int expected = r.family == Family::single ? 8 : (r.family == Family::short_blade ? 10 : 9);
    return base == expected && (!r.converted || (r.family != Family::short_blade && mv == r.mv));
}
inline bool same(const Resolved& a, const Resolved& b) {
    return a.family == b.family && a.key == b.key && a.colour == b.colour && a.mv == b.mv && a.converted == b.converted;
}
inline std::string persistent_key(Family f, const std::string& hilt) {
    return std::string(family_key(f)) + "_" + hilt;
}
class Catalog {
    std::vector<MvRow> rows_;
    StockMvTable stock_mvs_{};
    const StockTemplates* stock_ = nullptr;
    ResourceExists exists_;
    bool resources(Family f, int c, int mv, bool converted) const {
        if (!exists_) return c != 8; // Bronze never accepted without evidence of every effective link.
        std::string uti, model;
        if (converted) {
            uti = converted_resref(f, mv);
            model = model_name(f, mv);
        } else {
            const auto* r = stock_ ? stock_->row(f, c) : nullptr;
            if (!r) return false;
            uti = r->uti;
            model = r->model;
        }
        if (uti.empty() || !exists_(uti.c_str(), 2025) || !exists_(model.c_str(), 2002) ||
            !exists_(model.c_str(), 3008))
            return false;
        return c != 8 || exists_("w_lsabrebrnz01", 3) || exists_("w_lsabrebrnz01", 3007);
    }

public:
    Catalog() {
        for (auto& f : stock_mvs_) f.fill(-1);
    }
    void set_stock_mvs(const StockMvTable& t) { stock_mvs_ = t; }
    void bind_resources(const StockTemplates& stock, ResourceExists exists) {
        stock_ = &stock;
        exists_ = std::move(exists);
        set_stock_mvs(stock.mv_table());
    }
    bool converted_available(Family f, int mv) const {
        if (f == Family::short_blade) return false;
        for (const auto& r : rows_)
            if (r.family == f && r.mv == mv && r.available && !r.reserved) return resources(f, r.colour, mv, true);
        return false;
    }
    std::vector<int> colours_for(SaberForm form, bool second, const std::string& key) const {
        std::vector<int> out;
        for (int c : {1, 2, 3, 4, 5, 6, 7, 8, 9, 0}) {
            const auto v = options(form, second, c);
            if (std::any_of(v.begin(), v.end(), [&](const Hilt& h) { return h.key == key; })) out.push_back(c);
        }
        return out;
    }
    std::vector<Hilt> hilts_any_colour(SaberForm form, bool second) const {
        std::vector<Hilt> out;
        for (int c = 0; c < 10; ++c)
            for (const auto& h : options(form, second, c))
                if (std::none_of(out.begin(), out.end(), [&](const Hilt& q) { return q.key == h.key; }))
                    out.push_back(h);
        return out;
    }
    bool reverse(Family f, int mv, ReverseHit& out) const {
        out = {};
        if (!valid_family(f) || mv < 1 || mv > 255) return false;
        unsigned hits = 0;
        bool usable = true;
        ReverseHit candidate;
        for (int c = 0; c < 10; ++c)
            if (stock_mvs_[size_t(f)][size_t(c)] == mv) {
                ++hits;
                candidate = {persistent_key(f, "native"), c, true};
            }
        for (const auto& r : rows_)
            if (r.family == f && r.mv == mv) {
                ++hits;
                usable = r.available && !r.reserved && f != Family::short_blade;
                candidate = {persistent_key(f, r.hilt), r.colour, false};
            }
        if (hits != 1 || !usable) return false;
        out = std::move(candidate);
        return true;
    }
    // Input is decoded by the bounded effective-resource adapter below. Replacement is all-or-nothing; malformed tables
    // clear converted options, preserving vanilla-only operation.
    bool load(const std::vector<MvRow>& rows) {
        rows_.clear();
        if (rows.size() > 4096) return false;
        for (size_t i = 0; i < rows.size(); ++i) {
            const auto& r = rows[i];
            if (!valid_family(r.family) || !kja_chargen_choices::valid_key(r.hilt) || r.hilt == "native" ||
                persistent_key(r.family, r.hilt).size() > 64 || r.label.empty() || r.label.size() > 96 ||
                r.colour < 0 || r.colour > 11 || r.mv < 1 || r.mv > 255 || r.reserved != (r.colour >= 10) ||
                (r.reserved && r.available))
                return false;
            for (unsigned char c : r.label)
                if (c < 32 || c == 127) return false;
            for (size_t j = 0; j < i; ++j) {
                const auto& q = rows[j];
                if (q.family != r.family) continue;
                if (q.mv == r.mv || (q.hilt == r.hilt && q.colour == r.colour) ||
                    (q.hilt == r.hilt && q.label != r.label))
                    return false;
            }
        }
        rows_ = rows;
        return true;
    }
    std::vector<Hilt> options(SaberForm form, bool second, int colour) const {
        std::vector<Hilt> out;
        if (unsigned(form) > 2 || colour < 0 || colour > 9 || (second && form != SaberForm::dual)) return out;
        const Family primary = form == SaberForm::staff ? Family::staff : Family::single;
        if (resources(primary, colour, -1, false))
            out.push_back({primary, persistent_key(primary, "native"), "Standard"});
        if ((form == SaberForm::single || (form == SaberForm::dual && second)) &&
            resources(Family::short_blade, colour, -1, false))
            out.push_back({Family::short_blade, "short_native", "Standard"});
        const auto stock_count = out.size();
        for (const auto& r : rows_) {
            if (!r.available || r.reserved || r.colour != colour || r.family == Family::short_blade ||
                !resources(r.family, colour, r.mv, true))
                continue;
            if (r.family != primary && !(second && r.family == Family::short_blade)) continue;
            out.push_back({r.family, persistent_key(r.family, r.hilt),
                           r.label + (r.family == Family::short_blade ? " (short)" : "")});
        }
        // Table row order is not identity and must not reorder the chooser unexpectedly.
        std::sort(out.begin() + static_cast<std::ptrdiff_t>(stock_count), out.end(),
                  [](const Hilt& a, const Hilt& b) { return a.key < b.key; });
        return out;
    }
    bool resolve(SaberForm form, bool second, const std::string& key, int colour, Resolved& result) const {
        result = {};
        for (const auto& h : options(form, second, colour))
            if (h.key == key) {
                result.family = h.family;
                result.key = key;
                result.colour = colour;
                if (key == persistent_key(h.family, "native")) return true;
                for (const auto& r : rows_)
                    if (r.family == h.family && persistent_key(r.family, r.hilt) == key && r.colour == colour &&
                        r.available && !r.reserved) {
                        result.mv = r.mv;
                        result.converted = true;
                        return true;
                    }
            }
        return false;
    }
    bool resolve(const SaberDesign& d, std::vector<Resolved>& out) const {
        out.clear();
        Resolved r;
        if (!d.valid || d.colour2 > 9 || (d.form != SaberForm::dual && !d.hilt2.empty()) ||
            !resolve(d.form, false, d.hilt1, d.colour1, r))
            return false;
        out.push_back(r);
        if (d.form == SaberForm::dual) {
            if (!resolve(d.form, true, d.hilt2, d.colour2, r)) {
                out.clear();
                return false;
            }
            out.push_back(r);
        }
        return true;
    }
};

// Route A: generation + RACE epoch, clear on every invalidation, one-use pre-arm.
class DesignSlot {
    const Catalog& catalog_;
    kja_chargen_lifecycle::Lifecycle& lifecycle_;
    SaberDesign design_;
    uint64_t generation_ = 1, offered_generation_ = 0, epoch_ = 0;
    bool held_ = false, stale_ = false;
    void clear() {
        held_ = false;
        stale_ = false;
        design_ = {};
        offered_generation_ = epoch_ = 0;
    }
    void note(const char* phase, const char* result, const SaberDesign& d, uint64_t epoch) const {
        if (!log) return;
        char b[512];
        std::snprintf(
            b, sizeof b,
            "SABER01b %s %s gen=%llu epoch=%llu form=%u hilt1=%s col1=%u hilt2=%s col2=%u label1=%s label2=%s", phase,
            result, static_cast<unsigned long long>(generation_), static_cast<unsigned long long>(epoch),
            unsigned(d.form), d.hilt1.c_str(), unsigned(d.colour1), d.hilt2.c_str(), unsigned(d.colour2),
            colour_label(d.colour1) ? colour_label(d.colour1) : "unknown",
            colour_label(d.colour2) ? colour_label(d.colour2) : "unknown");
        log(b);
    }
    bool valid(const SaberDesign& d, uint64_t epoch) const {
        kja_chargen_choices::ChargenChoices c;
        c.valid = true;
        c.session_epoch = epoch;
        c.saber = d;
        std::vector<Resolved> out;
        return epoch && kja_chargen_choices::well_formed(c) && catalog_.resolve(d, out);
    }

public:
    void (*log)(const char*) = nullptr;
    bool enabled = true; // Native binder holds this closed until every subscription succeeds.
    DesignSlot(const Catalog& c, kja_chargen_lifecycle::Lifecycle& l) : catalog_(c), lifecycle_(l) {}
    DesignSlot(const DesignSlot&) = delete;
    DesignSlot& operator=(const DesignSlot&) = delete;
    bool offer(const SaberDesign& d) {
        const auto epoch = lifecycle_.owner().epoch();
        if (!enabled || !valid(d, epoch)) {
            clear();
            note("offer", "refused", d, epoch);
            if (log && (d.colour1 == 8 || (d.form == SaberForm::dual && d.colour2 == 8)))
                log("SABER01b design refused reason=colour_unresolved");
            return false;
        }
        design_ = d;
        held_ = true;
        stale_ = false;
        epoch_ = epoch;
        offered_generation_ = generation_;
        note("offer", "accepted", d, epoch);
        return true;
    }
    bool current() const {
        return enabled && held_ && epoch_ && epoch_ == lifecycle_.owner().epoch() && offered_generation_ == generation_;
    }
    static bool pre_arm(void* p, const kja_chargen_lifecycle::FinalSnapshot& f,
                        kja_chargen_choices::ChargenChoices& draft) {
        if (!p) return true;
        auto& s = *static_cast<DesignSlot*>(p);
        const auto saved = s.design_;
        const char* result = s.stale_ ? "stale" : "empty";
        s.stale_ = false;
        if (s.held_) {
            if (s.offered_generation_ != s.generation_ || f.epoch != s.epoch_ || !s.current()) {
                result = "stale";
                s.clear();
            } else if (draft.saber.valid)
                result = "occupied";
            else {
                auto candidate = draft;
                candidate.saber = s.design_;
                if (!s.valid(s.design_, f.epoch) || !kja_chargen_choices::well_formed(candidate)) {
                    result = "unresolved";
                    s.clear();
                } else {
                    draft.saber = s.design_;
                    result = "filled";
                    s.clear();
                }
            }
        }
        s.note("prearm", result, saved, f.epoch);
        return true;
    }
    static void invalidated(void* p, const char*) {
        if (!p) return;
        auto& s = *static_cast<DesignSlot*>(p);
        const bool stale = s.held_ || s.stale_;
        ++s.generation_;
        if (!s.generation_) ++s.generation_;
        s.clear();
        s.stale_ = stale;
    }
};
class ConvertedTemplates {
    const Catalog& catalog_;
    ResourceExists exists_;

public:
    ConvertedTemplates(const Catalog& c, ResourceExists exists) : catalog_(c), exists_(std::move(exists)) {}
    bool lookup(Family f, int mv, char (&out)[17]) const {
        std::fill(std::begin(out), std::end(out), '\0');
        const auto name = converted_resref(f, mv);
        if (name.empty() || !catalog_.converted_available(f, mv) || !exists_ || !exists_(name.c_str(), 2025))
            return false;
        std::copy(name.begin(), name.end(), out);
        return true;
    }
};

// Exact, module-scoped matching. An unrelated nested script must mask an allowed parent. The future native RunScript
// wrapper must restore the parent scope on every return/SEH path.
inline bool script_allowed(const std::string& module, const std::string& script) {
    if (module == "262tel")
        return script == "a_createpcsaber" || script == "a_createpcsaber2" || script == "a_createpcsaber3" ||
               script == "a_atrisweapon" || script == "a_atrisweapon2";
    if (module == "950cor") return script == "a_createpcsaber";
    return module == "907mal" && script == "907_holopcsbr";
}
class ScriptScope {
    struct Entry {
        std::string module, script;
    };
    std::vector<Entry> stack_;

public:
    void enter(std::string module, std::string script) { stack_.push_back({std::move(module), std::move(script)}); }
    void leave() {
        if (!stack_.empty()) stack_.pop_back();
    }
    bool allowed() const { return !stack_.empty() && script_allowed(stack_.back().module, stack_.back().script); }
    size_t depth() const { return stack_.size(); }
};

enum class GrantMode { off, wake };
inline bool grant_mode(const std::string& text, GrantMode& mode) {
    mode = GrantMode::off;
    if (text == "off") return true;
    if (text == "wake") {
        mode = GrantMode::wake;
        return true;
    }
    return false;
}
// Native numbers are bytes; hilt identities use strings, NOT row numbers or MVs. Marker states: 0 untouched, 1
// interrupted/partial, 2 complete, 3 declined. All nonzero states prevent reapplication. No automatic retry after a
// partial grant or write.
struct GlobalWrite {
    const char* name;
    int number;
    std::string text;
    bool is_string;
};
inline std::vector<GlobalWrite> global_plan(const SaberDesign& d) {
    return {{"KJA_SBR_FORM", int(d.form), {}, false},
            {"KJA_SBR_HILT1", 0, d.hilt1, true},
            {"KJA_SBR_HILT2", 0, d.form == SaberForm::dual ? d.hilt2 : "", true},
            {"KJA_SBR_COL1", d.colour1, {}, false},
            {"KJA_SBR_COL2", d.form == SaberForm::dual ? d.colour2 : 0, {}, false},
            {"003EBO_PC_Hilt", d.hilt1.rfind("short_", 0) == 0 ? 1 : (d.form == SaberForm::staff ? 2 : 0), {}, false},
            {"003EBO_PC_Lightsaber", d.colour1, {}, false}};
}
struct PersistenceIO {
    virtual ~PersistenceIO() = default;
    // Read-only preflight must verify exact EXE, idle VM, declared globalcat types, all handlers and all resources
    // before allowing the first mutation.
    virtual bool ready(const std::vector<GlobalWrite>&, const std::vector<Resolved>&, GrantMode) = 0;
    virtual bool marker(int& value) = 0;
    virtual bool write_marker(int value) = 0; // return true only after readback
    virtual bool write_verified(const GlobalWrite&) = 0;
    virtual bool grant(const Resolved&, unsigned hand) = 0; // false => no retry, even if creation partly succeeded
};
enum class PersistResult { skipped, already, preflight_failed, partial, applied, applied_grant_failed };
class Consumer {
    const Catalog& catalog_;
    PersistenceIO& io_;
    bool busy_ = false;
    int marker_before_ = -1, marker_after_ = -1;
    bool eligible_ = false;
    void finish_log() const {
        if (!log) return;
        char b[192];
        std::snprintf(b, sizeof b, "SABER01b consumer eligible=%d marker_before=%d marker_after=%d result=%u",
                      int(eligible_), marker_before_, marker_after_, unsigned(last));
        log(b);
    }

public:
    void (*log)(const char*) = nullptr;
    bool enabled = false;
    GrantMode playtest = GrantMode::off;
    PersistResult last = PersistResult::skipped;
    Consumer(const Catalog& c, PersistenceIO& io) : catalog_(c), io_(io) {}
    bool decline() {
        if (!enabled || busy_) return false;
        struct Guard {
            bool& b;
            explicit Guard(bool& v) : b(v) { b = true; }
            ~Guard() { b = false; }
        } guard(busy_);
        int marker = 0;
        return io_.ready({}, {}, GrantMode::off) && io_.marker(marker) && marker == 0 &&
               io_.write_marker(kMarkerDeclined);
    }
    bool apply(const kja_chargen_choices::ChargenChoices& c) {
        if (busy_) return false; // nested delivery must not overwrite the outer result
        last = PersistResult::skipped;
        marker_before_ = marker_after_ = -1;
        eligible_ = false;
        struct LogGuard {
            const Consumer& c;
            ~LogGuard() { c.finish_log(); }
        } logguard{*this};
        if (!enabled || !c.valid || !c.saber.valid || !kja_chargen_choices::well_formed(c)) return false;
        struct Guard {
            bool& b;
            explicit Guard(bool& x) : b(x) { b = true; }
            ~Guard() { b = false; }
        } guard(busy_);
        std::vector<Resolved> design;
        if (!catalog_.resolve(c.saber, design)) {
            last = PersistResult::preflight_failed;
            if (log && (c.saber.colour1 == 8 || (c.saber.form == SaberForm::dual && c.saber.colour2 == 8)))
                log("SABER01b design refused reason=colour_unresolved");
            return false;
        }
        const auto plan = global_plan(c.saber);
        int marker = 0;
        eligible_ = io_.ready(plan, design, playtest);
        if (!eligible_ || !io_.marker(marker)) {
            last = PersistResult::preflight_failed;
            return false;
        }
        marker_before_ = marker_after_ = marker;
        if (marker != 0) {
            last = PersistResult::already;
            return marker == 2;
        }
        last = PersistResult::partial;
        if (!io_.write_marker(1)) return false;
        marker_after_ = 1;
        for (const auto& w : plan)
            if (!io_.write_verified(w)) return false;
        // Commit marker before optional grants: a partial dual grant can never duplicate on reload.
        if (!io_.write_marker(2)) return false;
        marker_after_ = 2;
        last = PersistResult::applied;
        if (playtest == GrantMode::wake)
            for (unsigned h = 0; h < design.size(); ++h)
                if (!io_.grant(design[h], h)) {
                    last = PersistResult::applied_grant_failed;
                    break;
                }
        return true; // persistence succeeded;
    }
    static bool deliver(void* context, const kja_chargen_choices::ChargenChoices& c) {
        return context && static_cast<Consumer*>(context)->apply(c);
    }
};
} // namespace kja_saber01

// S2: effective-resource catalog import. Adapter supplies decoded cells; no disk paths, directory registration or
// modified base tables enter this contract.
#include <cstdio>
#include <utility>
namespace kja_saber01 {
struct CatalogRead {
    enum class State { disabled, missing, loaded, rejected } state = State::disabled;
    int rows = 0, accepted = 0, missing_assets = 0, missing_labels = 0;
    std::string error;
};
inline bool decimal(const std::string& s, int limit, int& out) {
    out = 0;
    if (s.empty() || s.size() > 10) return false;
    for (unsigned char c : s) {
        if (c < '0' || c > '9' || out > (limit - int(c - '0')) / 10) return false;
        out = out * 10 + int(c - '0');
        if (out > limit) return false;
    }
    return true;
}
inline bool resource_name(const std::string& s) {
    if (s.empty() || s.size() > 16) return false;
    for (unsigned char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
inline std::string model_name(Family f, int mv) {
    if (!valid_family(f) || mv < 1 || mv > 255) return {};
    const char* p = f == Family::single ? "w_lghtsbr" : (f == Family::short_blade ? "w_shortsbr" : "w_dblsbr");
    char b[17]{};
    std::snprintf(b, sizeof b, "%s_%03d", p, mv);
    return b;
}
// Accepted label resolver owns TLK intents and measured native-font width, including the chooser suffix and short-blade
// suffix. No untranslated key is silently promoted to a user-facing label. False keeps this hilt unavailable.
struct AcceptedLabels {
    virtual ~AcceptedLabels() = default;
    virtual bool label(Family, const std::string&, std::string&) = 0;
};
struct TableLabel {
    Family family;
    const char* key;
    const char* label;
};
class TableLabels final : public AcceptedLabels {
    const TableLabel* rows_;
    size_t size_;

public:
    TableLabels(const TableLabel* rows, size_t size) : rows_(rows), size_(size) {}
    bool label(Family f, const std::string& key, std::string& out) override {
        out.clear();
        if (!rows_) return false;
        for (size_t i = 0; i < size_; ++i)
            if (rows_[i].family == f && rows_[i].key && key == rows_[i].key && rows_[i].label) {
                out = rows_[i].label;
                return !out.empty() && out.size() <= 96;
            }
        return false;
    }
};
// API must resolve through the engine's existing effective resource manager. Bool exists(name,type) may report absent;
// a fault must make healthy false.
template <class Reader, class Resources>
bool decode_catalog(Reader& reader, Resources& resources, AcceptedLabels& labels, Catalog& catalog,
                    CatalogRead& status) {
    catalog.load({});
    status = {};
    status.state = CatalogRead::State::rejected;
    auto reject = [&](const char* why) {
        status.error = why;
        return false;
    };
    static const char* columns[] = {"family", "hilt",  "hilt_index", "colour",   "colour_name",
                                    "mv",     "model", "icon",       "reserved", "available"};
    int rows = 0, count = 0;
    if (!reader.shape(rows, count) || rows < 0 || rows > 4096 || count != 10) return reject("table shape");
    std::array<bool, 10> seen{};
    for (auto name : columns) {
        int index = -1;
        if (!reader.column_index(name, index) || index < 0 || index >= 10 || seen[size_t(index)])
            return reject("column schema");
        seen[size_t(index)] = true;
    }
    std::vector<MvRow> decoded;
    decoded.reserve(size_t(rows));
    struct Label {
        Family family;
        std::string key, text;
        bool accepted;
    };
    std::vector<Label> known;
    for (int row = 0; row < rows; ++row) {
        std::array<std::string, 10> s;
        for (size_t c = 0; c < s.size(); ++c)
            if (!reader.cell(row, columns[c], s[c]) || s[c].size() > 255) return reject("cell read");
        Family family;
        if (s[0] == "single")
            family = Family::single;
        else if (s[0] == "short")
            family = Family::short_blade;
        else if (s[0] == "staff")
            family = Family::staff;
        else
            return reject("family");
        int index = 0, colour = 0, mv = 0, reserved = 0, available = 0;
        if (!decimal(s[2], 65535, index) || !decimal(s[3], 11, colour) || !decimal(s[5], 255, mv) || mv < 12 ||
            !decimal(s[8], 1, reserved) || !decimal(s[9], 1, available) || reserved != (colour >= 10) ||
            (reserved && available))
            return reject("numeric fields");
        if (!kja_chargen_choices::valid_key(s[1]) || s[1] == "native" || persistent_key(family, s[1]).size() > 64 ||
            !kja_chargen_choices::valid_key(s[4]))
            return reject("stable keys");
        // Producer S-MV reserves colours 10/11 with **** resource cells. They remain unavailable; do not reject the 310
        // valid active-colour rows.
        const bool dormant = reserved && (s[6].empty() || s[6] == "****") && (s[7].empty() || s[7] == "****");
        if (!dormant &&
            (!resource_name(s[6]) || !resource_name(s[7]) || s[6] != model_name(family, mv) || s[7] != "i" + s[6]))
            return reject("resource identity");
        auto it = std::find_if(known.begin(), known.end(),
                               [&](const Label& x) { return x.family == family && x.key == s[1]; });
        if (it == known.end()) {
            std::string text;
            const bool accepted = labels.label(family, s[1], text);
            known.push_back({family, s[1], accepted ? text : "Unavailable", accepted});
            it = known.end() - 1;
        }
        bool usable = available != 0;
        if (usable && !it->accepted) {
            usable = false;
            ++status.missing_labels;
        }
        if (usable) {
            const bool mdl = resources.exists(s[6], 2002), mdx = resources.exists(s[6], 3008);
            const bool icon = resources.exists(s[7], 3007) || resources.exists(s[7], 3);
            if (!mdl || !mdx || !icon) {
                usable = false;
                ++status.missing_assets;
            }
        }
        if (!resources.healthy()) return reject("resource fault");
        decoded.push_back({family, s[1], it->text, colour, mv, reserved != 0, usable});
        if (usable) ++status.accepted;
    }
    if (!catalog.load(decoded)) {
        catalog.load({});
        status.accepted = 0;
        return reject("catalog identity or label");
    }
    status.rows = rows;
    status.state = CatalogRead::State::loaded;
    return true;
}
// Exactly one destroy after every completed construction, including load/read failure and C++ exceptions. A throwing
// constructor owns its partial unwinding.
template <class Api> class OwnedTable {
    Api& api_;
    typename Api::Storage storage_{};
    bool made_ = false;

public:
    explicit OwnedTable(Api& a) : api_(a) {}
    OwnedTable(const OwnedTable&) = delete;
    OwnedTable& operator=(const OwnedTable&) = delete;
    ~OwnedTable() { close(); }
    bool open(const char* name) {
        if (made_) return false;
        return api_.construct(storage_, name, made_) && made_ && api_.load(storage_);
    }
    bool close() noexcept {
        if (!made_) return true;
        made_ = false;
        try {
            return api_.destroy(storage_);
        } catch (...) {
            return false;
        }
    }
    bool shape(int& r, int& c) { return api_.shape(storage_, r, c); }
    bool column_index(const char* n, int& i) { return api_.column_index(storage_, n, i); }
    bool cell(int r, const char* n, std::string& v) { return api_.cell(storage_, r, n, v); }
};
template <class Api>
bool load_catalog(Api& api, AcceptedLabels& labels, Catalog& catalog, CatalogRead& status, bool idle) {
    status = {};
    // An active chooser holds selections against this catalog. Do not mutate it while active; reload only between
    // sessions, before host.begin.
    if (!idle) {
        status.error = "active chooser";
        return false;
    }
    catalog.load({});
    if (!api.allowed()) {
        status.error = "native gate closed";
        return false;
    }
    if (!api.exists("kja_saber_mv", 2017)) {
        status.state = api.healthy() ? CatalogRead::State::missing : CatalogRead::State::rejected;
        status.error = api.healthy() ? "" : "resource fault";
        return api.healthy();
    }
    OwnedTable<Api> owner(api);
    bool ok = false;
    try {
        if (owner.open("kja_saber_mv"))
            ok = decode_catalog(owner, api, labels, catalog, status);
        else {
            status.state = CatalogRead::State::rejected;
            status.error = "table construction or decode";
        }
    } catch (...) {
        status.state = CatalogRead::State::rejected;
        status.error = "catalog exception";
    }
    if (!owner.close()) {
        ok = false;
        status.state = CatalogRead::State::rejected;
        status.error = "table release";
    }
    if (!api.healthy()) {
        ok = false;
        status.state = CatalogRead::State::rejected;
        status.error = "resource fault";
    }
    if (!ok) {
        catalog.load({});
        status.accepted = 0;
    }
    return ok;
}
} // namespace kja_saber01

namespace kja_saber01 {
inline std::string ascii_lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c + 'a' - 'A');
    return s;
}
template <class Reader> bool globals_declared(Reader& reader, const std::vector<GlobalWrite>& plan) {
    int rows = 0, cols = 0, ni = -1, ti = -1;
    if (!reader.shape(rows, cols) || rows < 1 || rows > 65535 || cols < 2 || cols > 256 ||
        !reader.column_index("Name", ni) || !reader.column_index("Type", ti) || ni < 0 || ti < 0 || ni >= cols ||
        ti >= cols || ni == ti)
        return false;
    std::vector<std::pair<std::string, std::string>> required = {{"kja_sbr_applied", "number"}};
    for (const auto& w : plan) {
        if (!w.name || !*w.name) return false;
        const auto key = ascii_lower(w.name);
        if (std::any_of(required.begin(), required.end(), [&](const auto& x) { return x.first == key; })) return false;
        required.emplace_back(key, w.is_string ? "string" : "number");
    }
    std::vector<bool> found(required.size(), false);
    for (int row = 0; row < rows; ++row) {
        std::string name, type;
        if (!reader.cell(row, "Name", name) || name.size() > 255) return false;
        name = ascii_lower(name);
        for (size_t i = 0; i < required.size(); ++i)
            if (name == required[i].first) {
                if (found[i] || !reader.cell(row, "Type", type) || ascii_lower(type) != required[i].second)
                    return false;
                found[i] = true;
            }
    }
    return std::all_of(found.begin(), found.end(), [](bool f) { return f; });
}
enum class GlobalOp { get_number, set_number, get_string, set_string };
struct GlobalResult {
    int number = 0;
    std::string text;
};
// VmApi.begin/finish own one synchronous stack transaction. Finish must destroy popped native strings and
// restore/verify stack depth on every path.
template <class VmApi>
bool global_action(VmApi& api, GlobalOp op, const char* name, int number, const std::string& text, GlobalResult& out) {
    out = {};
    if (!name || !*name || std::string(name).size() > 32 || text.size() > 64 ||
        ((op == GlobalOp::set_number) && (number < 0 || number > 255)))
        return false;
    if (op != GlobalOp::get_number && op != GlobalOp::set_number && op != GlobalOp::get_string &&
        op != GlobalOp::set_string)
        return false;
    if (!api.begin()) return false;
    bool ok = false;
    try {
        switch (op) {
            case GlobalOp::get_number:
                ok = api.push_text(name) && api.run(580, 1) && api.pop_number(out.number) && out.number >= 0 &&
                     out.number <= 255;
                break;
            case GlobalOp::set_number: ok = api.push_number(number) && api.push_text(name) && api.run(581, 2); break;
            case GlobalOp::get_string:
                ok = api.push_text(name) && api.run(194, 1) && api.pop_text(out.text) && out.text.size() <= 64;
                break;
            case GlobalOp::set_string:
                ok = api.push_text(text.c_str()) && api.push_text(name) && api.run(160, 2);
                break;
        }
    } catch (...) {
        ok = false;
    }
    const bool restored = api.finish();
    if (!ok || !restored) out = {};
    return ok && restored;
}
// Thin readback adapter used by BOTH native backend and fixtures; write success alone is insufficient because a missing
// global can silently read as zero.
template <class Backend> class VerifiedPersistence final : public PersistenceIO {
    Backend& backend_;

public:
    void (*log)(const char*) = nullptr;
    explicit VerifiedPersistence(Backend& b) : backend_(b) {}
    bool ready(const std::vector<GlobalWrite>& p, const std::vector<Resolved>& d, GrantMode m) override {
        return backend_.preflight(p, d, m);
    }
    bool marker(int& value) override {
        GlobalResult r;
        if (!backend_.action(GlobalOp::get_number, "KJA_SBR_APPLIED", 0, {}, r)) return false;
        value = r.number;
        return true;
    }
    bool write_marker(int value) override { return write_verified({"KJA_SBR_APPLIED", value, {}, false}); }
    bool write_verified(const GlobalWrite& w) override {
        GlobalResult r;
        const bool wrote =
            backend_.action(w.is_string ? GlobalOp::set_string : GlobalOp::set_number, w.name, w.number, w.text, r);
        const bool read =
            wrote && backend_.action(w.is_string ? GlobalOp::get_string : GlobalOp::get_number, w.name, 0, {}, r);
        const bool ok = read && (w.is_string ? r.text == w.text : r.number == w.number);
        if (log) {
            char b[256];
            const auto expected = w.is_string ? w.text : std::to_string(w.number);
            const auto actual = read ? (w.is_string ? r.text : std::to_string(r.number)) : "unread";
            std::snprintf(b, sizeof b, "SABER01b global name=%s value=%s readback=%s ok=%d", w.name, expected.c_str(),
                          actual.c_str(), int(ok));
            log(b);
        }
        return ok;
    }
    bool grant(const Resolved& r, unsigned hand) override { return backend_.grant(r, hand); }
};
} // namespace kja_saber01

#if defined(KJA_SABER01_NATIVE) && defined(_MSC_VER) && defined(_M_IX86)
#include <windows.h>
#include <cstring>
#include "testkit_native_TESTKIT01_v001.h"
namespace kja_saber01_native {
// Explicit host handoff of its measured image SHA. Does not hash, install hooks, register providers, or call game code
// during static initialization.
inline constexpr const char* expected_sha = "306f3cf9c45b8d9a086afe10964a3512fc202477d7f8398511b297550990ae51";
struct Context {
    DWORD thread = 0;
    bool exact = false, enabled = false, faulted = false, vm_busy = false;
    void configure(DWORD game_thread, const char* measured_sha, bool enable) {
        thread = game_thread;
        exact = measured_sha && std::strcmp(measured_sha, expected_sha) == 0;
        enabled = enable;
        // A native fault remains latched for the life of this context.
    }
    bool allowed() const {
        return enabled && exact && !faulted && thread && thread == GetCurrentThreadId() &&
               GetModuleHandleW(nullptr) == reinterpret_cast<HMODULE>(0x400000);
    }
};
struct Ref {
    char bytes[16]{};
};
struct Exo {
    char* text = nullptr;
    uint32_t size = 0;
};
static_assert(sizeof(Ref) == 16 && sizeof(Exo) == 8, "retail ABI");
struct alignas(4) TableStorage {
    unsigned char bytes[0x54]{};
};
static_assert(sizeof(TableStorage) == 0x54, "C2DA size");
inline bool ref(const char* name, Ref& out) {
    out = {};
    if (!name) return false;
    const size_t n = strnlen(name, 17);
    if (!n || n > 16) return false;
    for (size_t i = 0; i < n; ++i)
        if (!((name[i] >= 'a' && name[i] <= 'z') || (name[i] >= '0' && name[i] <= '9') || name[i] == '_')) return false;
    std::memcpy(out.bytes, name, n);
    return true;
}
inline bool bytes(Context& c, uintptr_t address, const char* expected, size_t n) {
    if (!c.allowed()) return false;
    __try {
        return std::memcmp(reinterpret_cast<void*>(address), expected, n) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        c.faulted = true;
        return false;
    }
}
inline bool table_bytes(Context& c) {
    return bytes(c, 0x71ad40, "\x55\x8b\xec\x6a\xff\x68\x23\x00\x96\x00", 10) &&
           bytes(c, 0x71ae3f, "\xc2\x14\x00", 3) &&
           bytes(c, 0x71ae80, "\x55\x8b\xec\x6a\xff\x68\x53\x00\x96\x00", 10) &&
           bytes(c, 0x71c3d0, "\x55\x8b\xec\x6a\xff\x68\x9a\x00\x96\x00", 10) &&
           bytes(c, 0x71aef0, "\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8", 9) &&
           bytes(c, 0x71b1d0, "\x55\x8b\xec\x83\xec\x10\x89\x4d\xf0", 9) &&
           bytes(c, 0x733780, "\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8", 9) &&
           bytes(c, 0x711ed0, "\x55\x8b\xec\x83\xec\x10\x89\x4d\xf0", 9);
}
inline bool native_exists(Context& c, const char* name, uint16_t type) {
    Ref r;
    if (!c.allowed() || !ref(name, r)) return false;
    if (type != 2017 && type != 2002 && type != 3008 && type != 3007 && type != 3 && type != 2025) return false;
    __try {
        const auto manager = *reinterpret_cast<uintptr_t*>(0xa1b490);
        if (!manager) {
            c.faulted = true;
            return false;
        }
        return reinterpret_cast<int(__thiscall*)(uintptr_t, const Ref*, uint32_t, int*)>(0x711ed0)(manager, &r, type,
                                                                                                   nullptr) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        c.faulted = true;
        return false;
    }
}
inline bool construct(Context& c, TableStorage& s, const char* name, bool& made) {
    made = false;
    Ref r;
    if (!c.allowed() || !ref(name, r)) return false;
    __try {
        const uintptr_t self = reinterpret_cast<uintptr_t>(&s);
        const auto result = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, Ref, int)>(0x71ad40)(self, r, 0);
        made = true;
        return result == self;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        c.faulted = true;
        return false;
    }
}
inline bool decode(Context& c, TableStorage& s) {
    if (!c.allowed()) return false;
    __try {
        const auto p = reinterpret_cast<uintptr_t>(&s);
        if (!*reinterpret_cast<uintptr_t*>(p + 8)) return false;
        return reinterpret_cast<int(__thiscall*)(uintptr_t)>(0x71c3d0)(p) != 0 &&
               *reinterpret_cast<int*>(p + 0x2c) == 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        c.faulted = true;
        return false;
    }
}
inline bool destroy(Context& c, TableStorage& s) {
    // Clean up an acquired table even after read faults latch the context.
    if (!c.exact || !c.thread || c.thread != GetCurrentThreadId()) return false;
    __try {
        reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x71ae80)(reinterpret_cast<uintptr_t>(&s));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        c.faulted = true;
        return false;
    }
}
inline bool shape(Context& c, TableStorage& s, int& rows, int& columns) {
    rows = columns = 0;
    if (!c.allowed()) return false;
    __try {
        const auto p = reinterpret_cast<uintptr_t>(&s);
        if (*reinterpret_cast<int*>(p + 0x2c) != 1) return false;
        rows = *reinterpret_cast<int*>(p + 0x24);
        columns = *reinterpret_cast<int*>(p + 0x28);
        return rows >= 0 && rows <= 65535 && columns > 0 && columns <= 256;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        c.faulted = true;
        return false;
    }
}
inline bool column(Context& c, TableStorage& s, const char* name, int& index) {
    index = -1;
    int rows = 0, count = 0;
    if (!name || !shape(c, s, rows, count)) return false;
    Exo key{const_cast<char*>(name), uint32_t(strlen(name))};
    __try {
        index =
            reinterpret_cast<int(__thiscall*)(uintptr_t, const Exo*)>(0x71aef0)(reinterpret_cast<uintptr_t>(&s), &key);
        return index >= 0 && index < count;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        c.faulted = true;
        return false;
    }
}
inline bool cell_raw(Context& c, TableStorage& s, int row, const char* name, char (&out)[256]) {
    out[0] = 0;
    int rows = 0, count = 0, index = -1;
    if (!shape(c, s, rows, count) || row < 0 || row >= rows || !column(c, s, name, index)) return false;
    Exo key{const_cast<char*>(name), uint32_t(strlen(name))}, value{};
    bool ok = false;
    __try {
        reinterpret_cast<bool(__thiscall*)(uintptr_t, int, const Exo*, Exo*)>(0x71b1d0)(reinterpret_cast<uintptr_t>(&s),
                                                                                        row, &key, &value);
        if (!value.text)
            ok = value.size == 0;
        else {
            const size_t n = strnlen(value.text, sizeof out);
            if (n < sizeof out) {
                memcpy(out, value.text, n + 1);
                ok = true;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        c.faulted = true;
    }
    __try {
        if (value.text) reinterpret_cast<void(__thiscall*)(Exo*)>(0x733780)(&value);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        c.faulted = true;
        ok = false;
    }
    if (!ok) out[0] = 0;
    return ok && !c.faulted;
}
struct TableApi {
    using Storage = TableStorage;
    Context& context;
    bool allowed() { return table_bytes(context); }
    bool healthy() const { return !context.faulted; }
    bool exists(const char* n, uint16_t t) { return native_exists(context, n, t); }
    bool exists(const std::string& n, uint16_t t) { return exists(n.c_str(), t); }
    bool construct(Storage& s, const char* n, bool& m) { return kja_saber01_native::construct(context, s, n, m); }
    bool load(Storage& s) { return decode(context, s); }
    bool destroy(Storage& s) { return kja_saber01_native::destroy(context, s); }
    bool shape(Storage& s, int& r, int& n) { return kja_saber01_native::shape(context, s, r, n); }
    bool column_index(Storage& s, const char* n, int& i) { return column(context, s, n, i); }
    bool cell(Storage& s, int r, const char* n, std::string& v) {
        char out[256]{};
        if (!cell_raw(context, s, r, n, out)) return false;
        v = out;
        return true;
    }
};
inline bool load_catalog(Context& context, kja_saber01::AcceptedLabels& labels, kja_saber01::Catalog& out,
                         kja_saber01::CatalogRead& status, bool idle) {
    TableApi api{context};
    return kja_saber01::load_catalog(api, labels, out, status, idle);
}

namespace tn = kja_testkit_native;
inline bool vm_bytes(Context& c) {
    return table_bytes(c) && bytes(c, 0x691750, "\x55\x8b\xec\x6a\xff\x68\x28\xab\x95\x00", 10) &&
           bytes(c, 0x691890, "\x55\x8b\xec\x6a\xff\x68\x60\xab\x95\x00", 10) &&
           bytes(c, 0x67db70, "\x55\x8b\xec\x6a\xff\x68\x28\xab\x95\x00", 10) &&
           bytes(c, 0x67dcb0, "\x55\x8b\xec\x6a\xff\x68\x60\xab\x95\x00", 10) &&
           bytes(c, 0x6fd9a0, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x08", 10) &&
           bytes(c, 0x6fd9c0, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x08", 10) &&
           bytes(c, 0x6fda70, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x08", 10) &&
           bytes(c, 0x6fda90, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x08", 10) &&
           bytes(c, 0x6ff450, "\x55\x8b\xec\x83\xec\x20\x89\x4d\xe8", 9) &&
           bytes(c, 0x6fdb10, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x08", 10) &&
           bytes(c, 0x6fdaf0, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x08", 10) &&
           bytes(c, 0x51c0e0, "\x55\x8b\xec\x51\x89\x4d\xfc\x8b\x45\x08", 10);
}
struct VmApi {
    Context& c;
    tn::Vm vm{};
    bool opened = false;
    bool begin() {
        if (opened || c.vm_busy || !vm_bytes(c)) return false;
        c.vm_busy = true;
        bool ok = false;
        __try {
            if (tn::open(vm) == tn::Open::ok && tn::depth(vm) == 0) {
                const auto t = reinterpret_cast<const uintptr_t*>(vm.table);
                ok = t[580] == 0x67db70 && t[581] == 0x691750 && t[194] == 0x67dcb0 && t[160] == 0x691890;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            c.faulted = true;
        }
        opened = ok;
        if (!ok) {
            vm = {};
            c.vm_busy = false;
        }
        return ok;
    }
    bool push_number(int n) {
        if (!opened || !c.allowed()) return false;
        __try {
            return tn::push_int(vm, n);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            c.faulted = true;
            return false;
        }
    }
    bool push_text(const char* s) {
        if (!opened || !c.allowed() || !s || strnlen(s, 65) > 64) return false;
        tn::ExoStr str{const_cast<char*>(s), uint32_t(strlen(s))};
        __try {
            return tn::push_string(vm, &str);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            c.faulted = true;
            return false;
        }
    }
    bool run(int id, int argc) {
        if (!opened || !c.allowed()) return false;
        // Recheck exact owned operation/slot at invocation, not only at open.
        const uintptr_t expected =
            id == 580 ? 0x67db70 : (id == 581 ? 0x691750 : (id == 194 ? 0x67dcb0 : (id == 160 ? 0x691890 : 0)));
        if (!expected || argc != ((id == 580 || id == 194) ? 1 : 2)) return false;
        __try {
            return reinterpret_cast<const uintptr_t*>(vm.table)[id] == expected && tn::run(vm, id, argc) >= 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            c.faulted = true;
            return false;
        }
    }
    bool pop_number(int& n) {
        if (!opened || !c.allowed()) return false;
        __try {
            return reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(vm.vm, &n) != 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            c.faulted = true;
            return false;
        }
    }
    bool pop_text_raw(char (&out)[65]) {
        out[0] = 0;
        if (!opened || !c.allowed()) return false;
        Exo value{};
        bool ok = false;
        __try {
            if (reinterpret_cast<int(__thiscall*)(uintptr_t, Exo*)>(0x6fda70)(vm.vm, &value)) {
                if (!value.text)
                    ok = value.size == 0;
                else {
                    const size_t n = strnlen(value.text, sizeof out);
                    if (n < sizeof out) {
                        memcpy(out, value.text, n + 1);
                        ok = true;
                    }
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            c.faulted = true;
        }
        // PopString makes an engine-owned copy; free it through the engine even on overlength/fault, and never through
        // this DLL's CRT allocator.
        __try {
            if (value.text) reinterpret_cast<void(__thiscall*)(Exo*)>(0x733780)(&value);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            c.faulted = true;
            ok = false;
        }
        return ok && !c.faulted;
    }
    bool pop_text(std::string& out) {
        char text[65]{};
        if (!pop_text_raw(text)) return false;
        out = text;
        return true;
    }
    bool finish() noexcept {
        if (!opened) return false;
        bool ok = false;
        __try {
            if (tn::depth(vm) > 0)
                reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(0x6ff450)(vm.in + tn::in_stack, 0);
            ok = tn::depth(vm) == 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            c.faulted = true;
        }
        opened = false;
        vm = {};
        c.vm_busy = false;
        if (!ok) c.faulted = true;
        return ok && !c.faulted;
    }
};

// The lifecycle owner must attest the CURRENT first-ENGAGE/new-character event and supply its current player ID. Null
// callbacks refuse every mutation.
using Eligible = bool (*)(void*, uint32_t&);
// Resource mapping comes from the existing private design data/UTI resolver, not a formula for ModelVariation.
// Converted UTIs already carry their MV; no MV write adapter.
using TemplateLookup = bool (*)(void*, kja_saber01::Family, int, char (&)[17]);
struct Backend {
    Context& c;
    Eligible eligible = nullptr;
    TemplateLookup lookup = nullptr;
    void* host = nullptr;
    TemplateLookup converted_lookup = nullptr;
    void (*log)(const char*) = nullptr;
    uint32_t transaction_player = tn::invalid_object;
    bool prepared = false;
    bool current_player(uint32_t& id) {
        if (!c.allowed() || !eligible) return false;
        __try {
            return eligible(host, id) && id && id != tn::invalid_object;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            c.faulted = true;
            return false;
        }
    }
    bool template_name(const kja_saber01::Resolved& r, char (&out)[17]) {
        out[0] = 0;
        if (!kja_saber01::valid_family(r.family) || r.colour < 0 || r.colour > 9) return false;
        const auto fn = r.converted ? converted_lookup : lookup;
        if (!fn ||
            (r.converted ? (r.family == kja_saber01::Family::short_blade || r.mv < 1 || r.mv > 255) : r.mv != -1))
            return false;
        bool ok = false;
        __try {
            ok = fn(host, r.family, r.converted ? r.mv : r.colour, out);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            c.faulted = true;
        }
        Ref checked;
        return ok && ref(out, checked);
    }
    bool raw_action(kja_saber01::GlobalOp op, const char* name, int n, const std::string& text,
                    kja_saber01::GlobalResult& out) {
        VmApi vm{c};
        return kja_saber01::global_action(vm, op, name, n, text, out);
    }
    bool action(kja_saber01::GlobalOp op, const char* name, int n, const std::string& text,
                kja_saber01::GlobalResult& out) {
        uint32_t player = 0;
        if (!prepared || !current_player(player) || player != transaction_player) return false;
        return raw_action(op, name, n, text, out);
    }
    bool preflight(const std::vector<kja_saber01::GlobalWrite>& plan, const std::vector<kja_saber01::Resolved>& design,
                   kja_saber01::GrantMode mode) {
        prepared = false;
        transaction_player = tn::invalid_object;
        uint32_t player = 0;
        if (!current_player(player) || !vm_bytes(c) || design.size() > 2 ||
            (design.empty() && (!plan.empty() || mode != kja_saber01::GrantMode::off)))
            return false;
        TableApi api{c};
        if (!api.allowed() || !api.exists("globalcat", 2017)) return false;
        kja_saber01::OwnedTable<TableApi> owner(api);
        bool declared = false;
        try {
            declared = owner.open("globalcat") && kja_saber01::globals_declared(owner, plan);
        } catch (...) {
            declared = false;
        }
        if (!owner.close() || !declared || !api.healthy()) return false;
        kja_saber01::GlobalResult old;
        if (!raw_action(kja_saber01::GlobalOp::get_number, "KJA_SBR_APPLIED", 0, {}, old)) return false;
        for (const auto& w : plan)
            if (!raw_action(w.is_string ? kja_saber01::GlobalOp::get_string : kja_saber01::GlobalOp::get_number, w.name,
                            0, {}, old))
                return false;
        if (mode == kja_saber01::GrantMode::wake) {
            if (!bytes(c, 0x66f480, "\x55\x8b\xec\x6a\xff\x68\xeb\x9d\x95\x00", 10)) return false;
            for (const auto& r : design) {
                char name[17]{};
                if (!template_name(r, name) || !api.exists(name, 2025)) return false;
            }
        }
        if (!api.healthy()) return false;
        transaction_player = player;
        prepared = true;
        return true;
    }
    bool grant(const kja_saber01::Resolved& r, unsigned hand) {
        if (hand > 1 || !prepared || c.vm_busy) return false;
        uint32_t player = 0;
        char name[17]{};
        if (!current_player(player) || player != transaction_player || !template_name(r, name) || !vm_bytes(c) ||
            !bytes(c, 0x66f480, "\x55\x8b\xec\x6a\xff\x68\xeb\x9d\x95\x00", 10) || !native_exists(c, name, 2025))
            return false;
        tn::Vm v{};
        tn::ItemInfo item{};
        bool ok = false, began = false;
        int readback_mv = -1;
        c.vm_busy = true;
        __try {
            if (tn::open(v) == tn::Open::ok && tn::depth(v) == 0) {
                began = true;
                ok = tn::create(v, name, player, 1, true, item) && tn::depth(v) == 0 && item.valid && item.stack == 1;
                const int expected = r.family == kja_saber01::Family::single
                                         ? 8
                                         : (r.family == kja_saber01::Family::short_blade ? 10 : 9);
                ok = ok && item.base == expected;
                if (r.converted && item.valid) {
                    const auto app = *reinterpret_cast<uintptr_t*>(tn::app_global);
                    const auto server = app ? tn::at<uintptr_t>(app, 8) : 0;
                    const auto it = server ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(
                                                 tn::item_by_id_fn)(server, item.id)
                                           : 0;
                    if (it) readback_mv = tn::at<uint8_t>(it, 0x2a4);
                    ok = ok && kja_saber01::granted_identity_matches(r, item.base, readback_mv);
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            c.faulted = true;
        }
        __try {
            if (began) {
                if (tn::depth(v) > 0)
                    reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(0x6ff450)(v.in + tn::in_stack, 0);
                if (tn::depth(v) != 0) {
                    ok = false;
                    c.faulted = true;
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ok = false;
            c.faulted = true;
        }
        // Never retry a possibly created item. Consumer persisted marker 2 first.
        c.vm_busy = false;
        if (log) {
            char b[192];
            std::snprintf(b, sizeof b, "SABER01b grant kind=%s resref=%s mv=%d readback_mv=%d",
                          r.converted ? "converted" : "stock", name, r.mv, readback_mv);
            log(b);
            if (r.converted && item.valid && readback_mv != r.mv) log("SABER01b grant converted_mismatch");
        }
        return ok && !c.faulted;
    }
};
} // namespace kja_saber01_native
#endif

#if defined(KJA_SABER01_NATIVE) && defined(_MSC_VER) && defined(_M_IX86)
namespace kja_saber01_native {
// Backend's existing host slot is shared by eligibility and TemplateLookup. This object binds both without changing the
// qualified VM/grant implementation. It must outlive Backend and be configured only while the consumer is inactive.
class TemplateBackendBinding {
    Context& context_;
    const kja_saber01::StockTemplates& stock_;
    const kja_saber01::ConvertedTemplates& converted_;
    Eligible eligible_ = nullptr;
    void* lifecycle_ = nullptr;
    static bool eligible_thunk(void* p, uint32_t& id) {
        auto& s = *static_cast<TemplateBackendBinding*>(p);
        return s.eligible_ && s.eligible_(s.lifecycle_, id);
    }
    static bool lookup_thunk(void* p, kja_saber01::Family f, int colour, char (&out)[17]) {
        auto& s = *static_cast<TemplateBackendBinding*>(p);
        return s.lookup(f, colour, out);
    }
    static bool converted_thunk(void* p, kja_saber01::Family f, int mv, char (&out)[17]) {
        auto& s = *static_cast<TemplateBackendBinding*>(p);
        return table_bytes(s.context_) && s.converted_.lookup(f, mv, out);
    }

public:
    TemplateBackendBinding(Context& c, const kja_saber01::StockTemplates& stock,
                           const kja_saber01::ConvertedTemplates& converted, Eligible eligible, void* lifecycle)
        : context_(c), stock_(stock), converted_(converted), eligible_(eligible), lifecycle_(lifecycle) {}
    TemplateBackendBinding(const TemplateBackendBinding&) = delete;
    TemplateBackendBinding& operator=(const TemplateBackendBinding&) = delete;
    bool lookup(kja_saber01::Family f, int colour, char (&out)[17]) {
        out[0] = 0;
        if (!table_bytes(context_)) return false;
        return stock_.lookup(f, colour, out,
                             [this](const char* n, uint16_t t) { return native_exists(context_, n, t); });
    }
    bool bind(Backend& backend) {
        if (&backend.c != &context_ || !eligible_ || !stock_.ready()) return false;
        backend.eligible = eligible_thunk;
        backend.lookup = lookup_thunk;
        backend.converted_lookup = converted_thunk;
        backend.host = this;
        return true;
    }
};
} // namespace kja_saber01_native
#endif
