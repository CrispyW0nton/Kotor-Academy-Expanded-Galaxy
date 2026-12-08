#pragma once
// UI session 2. Pure data/selection logic, no native calls or balance literals.
#include "chargen_choices_RACE01UI_v001.h"
#include "chargen_core_CHARGEN05_v002_RACE01UI_v003.h"
#include <map>
#include <set>

namespace kja_chargen_choices {
struct VariantDefinition {
    std::string key, name, short_name, perk;
};
struct RaceVariants {
    std::string species_key;
    std::array<VariantDefinition, 3> classes; // Guardian, Sentinel, Consular
};
inline bool variant_text(const std::string& s, size_t max) {
    if (s.empty() || s.size() > max) return false;
    for (unsigned char c : s)
        if (c < 32 || c > 126) return false;
    return true;
}
class VariantAxis : public ExtraAxisProvider {
    std::map<uint8_t, RaceVariants> races_;
    int selected_ = -1, value_ = 0; // ID, not a pointer into a copied/moved map
    const RaceVariants* selected() const {
        if (selected_ < 0) return nullptr;
        auto i = races_.find(uint8_t(selected_));
        return i == races_.end() ? nullptr : &i->second;
    }

public:
    bool bind(uint8_t id, RaceVariants values) {
        if (id >= kja_chargen5::max_values || !valid_key(values.species_key) || races_.count(id)) return false;
        for (size_t i = 0; i < values.classes.size(); ++i) {
            const auto& v = values.classes[i];
            if (!valid_key(v.key) || !variant_text(v.name, 96) || !variant_text(v.short_name, 48) ||
                !variant_text(v.perk, 512))
                return false;
            for (size_t j = 0; j < i; ++j)
                if (values.classes[j].key == v.key || values.classes[j].short_name == v.short_name) return false;
        }
        for (const auto& r : races_)
            if (r.second.species_key == values.species_key) return false;
        races_.emplace(id, std::move(values));
        return true;
    }
    size_t size() const { return races_.size(); }
    const char* key() const override { return "variant"; }
    const char* label() const override { return "Variant"; }
    int count(const RowChoice& row) override {
        selected_ = races_.count(row[0]) ? int(row[0]) : -1;
        return selected() ? 3 : 0;
    }
    std::string name(int v) const override {
        const auto r = selected();
        return r && v >= 0 && v < 3 ? r->classes[size_t(v)].short_name + " (" + std::to_string(v + 1) + "/3)" : "";
    }
    const VariantDefinition* detail() const {
        const auto r = selected();
        return r && value_ >= 0 && value_ < 3 ? &r->classes[size_t(value_)] : nullptr;
    }
    int current() const override { return value_; }
    bool set(int v) override {
        if (!selected() || v < 0 || v >= 3) return false;
        value_ = v;
        return true;
    }
    void reset() override {
        selected_ = -1;
        value_ = 0;
    }
    bool commit(ChargenChoices& c) const override {
        const auto v = detail();
        if (!v) return false;
        c.variant = v->key;
        return true;
    }
};

// Sidecar contains text and release decisions only. It allocates no TLK/2DA rows. P/H hashes are provenance; C pins the
// exact parsed CHG05 catalog; Z detects truncation/drift. Hashes are integrity checks, not authorization or proof of
// producer acceptance.
enum class VariantError {
    none,
    size,
    newline,
    magic,
    digest,
    metadata,
    row,
    duplicate,
    classes,
    text,
    release,
    catalog
};
struct VariantRaceEntry {
    RaceVariants values;
    bool eligible = false, released = false;
    std::array<int, 3> label_px{}; // offline CHG05 font measurement, never trusted as native visual proof
};
struct VariantTable {
    static constexpr size_t max_bytes = 128u * 1024u;
    static constexpr int max_races = 64, row_width = 182;
    std::string package_digest, catalog_digest, metrics_digest, digest;
    std::vector<VariantRaceEntry> races;
    VariantError error = VariantError::none;
    int error_line = 0;
    // Failure preserves the previous valid data, while publishing the new error.
    bool parse(const std::string& bytes) {
        auto fail = [&](VariantError e, int line) {
            error = e;
            error_line = line;
            return false;
        };
        using C = kja_chargen5::Catalog;
        if (bytes.empty() || bytes.size() > max_bytes) return fail(VariantError::size, 0);
        if (bytes.back() != '\n' || bytes.find('\r') != std::string::npos || bytes.find('\0') != std::string::npos)
            return fail(VariantError::newline, 0);
        const auto z = bytes.rfind("\nZ\t");
        if (z == std::string::npos) return fail(VariantError::digest, 0);
        const auto body = bytes.substr(0, z + 1), sum = bytes.substr(z + 3, bytes.size() - z - 4);
        if (!C::hex64(sum) || kja_chargen5::sha256_hex(body.data(), body.size()) != sum)
            return fail(VariantError::digest, 0);
        VariantTable draft;
        draft.digest = sum;
        std::set<std::string> seen;
        size_t pos = 0;
        int line = 0;
        while (pos < body.size()) {
            const auto end = body.find('\n', pos);
            if (end == std::string::npos) return fail(VariantError::newline, line + 1);
            const auto fields = C::split(body.substr(pos, end - pos));
            pos = end + 1;
            ++line;
            if (line == 1) {
                if (fields.size() != 1 || fields[0] != "KJA_RACE_VARIANTS_V001") return fail(VariantError::magic, line);
                continue;
            }
            if (line <= 4) {
                const char* tags[] = {"P", "C", "H"};
                if (fields.size() != 2 || fields[0] != tags[line - 2] || !C::hex64(fields[1]) ||
                    fields[1] == std::string(64, '0'))
                    return fail(VariantError::metadata, line);
                (line == 2   ? draft.package_digest
                 : line == 3 ? draft.catalog_digest
                             : draft.metrics_digest) = fields[1];
                continue;
            }
            if (fields.size() != 10 || fields[0] != "V") return fail(VariantError::row, line);
            int cls = -1, eligible = -1, released = -1, px = -1;
            if (!valid_key(fields[1]) || !C::integer(fields[2], 0, 2, cls) || !C::integer(fields[7], 0, 1, eligible) ||
                !C::integer(fields[8], 0, 1, released) || !C::integer(fields[9], 1, row_width, px))
                return fail(VariantError::row, line);
            const char* keys[] = {"guardian", "sentinel", "consular"};
            if (fields[3] != keys[cls]) return fail(VariantError::classes, line);
            if (released && !eligible) return fail(VariantError::release, line);
            if (cls == 0) {
                if ((!draft.races.empty() && draft.races.back().label_px[2] == 0) || draft.races.size() >= max_races)
                    return fail(VariantError::classes, line);
                if (!seen.insert(fields[1]).second) return fail(VariantError::duplicate, line);
                VariantRaceEntry r;
                r.values.species_key = fields[1];
                r.eligible = eligible != 0;
                r.released = released != 0;
                draft.races.push_back(r);
            }
            if (draft.races.empty()) return fail(VariantError::classes, line);
            auto& r = draft.races.back();
            if (r.values.species_key != fields[1] || r.label_px[size_t(cls)] ||
                (cls && r.label_px[size_t(cls - 1)] == 0) || r.eligible != (eligible != 0) ||
                r.released != (released != 0))
                return fail(VariantError::classes, line);
            VariantDefinition v{fields[3], fields[4], fields[5], fields[6]};
            if (!variant_text(v.name, 96) || !variant_text(v.short_name, 48) || !variant_text(v.perk, 512))
                return fail(VariantError::text, line);
            for (int j = 0; j < cls; ++j)
                if (r.values.classes[size_t(j)].short_name == v.short_name) return fail(VariantError::duplicate, line);
            r.values.classes[size_t(cls)] = std::move(v);
            r.label_px[size_t(cls)] = px;
        }
        if (line < 7 || draft.races.empty() || draft.races.back().label_px[2] == 0)
            return fail(VariantError::classes, line);
        *this = std::move(draft);
        return true;
    }
    // Call before registering the axis with a host. Never replace providers in an active session. Native table/asset
    // validation remains CHG05's per-row responsibility.
    bool bind_catalog(const kja_chargen5::Catalog& catalog, VariantAxis& out) {
        if (error != VariantError::none || catalog.error != kja_chargen5::CatalogError::none ||
            catalog.digest != catalog_digest) {
            error = VariantError::catalog;
            return false;
        }
        VariantAxis draft;
        for (const auto& r : races) {
            if (!r.eligible || !r.released) continue;
            const int id = catalog.value_of(kja_chargen5::species, r.values.species_key);
            if (id < 0) continue; // a package proposal cannot manufacture an offered species
            bool row = false;
            for (const auto& recipe : catalog.rows)
                if (recipe.choice[kja_chargen5::species] == id && recipe.commit) {
                    row = true;
                    break;
                }
            if (!row) continue;
            if (id >= kja_chargen5::max_values || !draft.bind(uint8_t(id), r.values)) {
                error = VariantError::catalog;
                return false;
            }
        }
        out = std::move(draft);
        return true;
    }
};
} // namespace kja_chargen_choices
