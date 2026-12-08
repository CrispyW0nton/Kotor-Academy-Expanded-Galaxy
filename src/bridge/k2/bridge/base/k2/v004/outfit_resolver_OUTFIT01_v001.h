#pragma once
// OUTFIT01a pure policy + schema contract. Not an installed entry detour or native C2DA loader.
#include <array>
#include <cstdio>
#include <string>
#include <vector>
namespace kja_outfit {
enum class Sex { male, female, unsupported };
struct Row {
    unsigned id = 0, colourway = 1;
    std::string label, model_m, model_f, tex_m, tex_f;
    std::string skin = "none", item_class = "clothing", fp_arms, source = "k2";
    bool private_source = true, chargen = false;
};
inline bool resref(const std::string& s, size_t limit = 16, bool optional = false) {
    if (s.empty()) return optional;
    if (s.size() > limit) return false;
    for (unsigned char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
inline bool valid(const Row& r) {
    if (!r.id || r.id > 255 || r.colourway < 1 || r.colourway > 99 || r.label.empty()) return false;
    if (!resref(r.model_m, 16, true) || !resref(r.model_f, 16, true) || (r.model_m.empty() && r.model_f.empty()))
        return false;
    if (!resref(r.tex_m, 14, true) || !resref(r.tex_f, 14, true)) return false;
    if (r.skin != "none" && r.skin != "palette") return false;
    if (r.item_class != "clothing" && r.item_class != "robe" && r.item_class != "armour") return false;
    if (r.source != "k2" && r.source != "k1" && r.source != "jka") return false;
    if ((r.source == "k1" || r.source == "jka") && (!r.private_source || r.id < 200)) return false;
    if (r.source == "k2" && r.id >= 200) return false;
    return true;
}
struct Table {
    std::vector<Row> rows;
    bool set(std::vector<Row> candidate) {
        std::array<bool, 256> seen{};
        for (const Row& r : candidate) {
            if (!valid(r) || seen[r.id]) return false;
            seen[r.id] = true;
        }
        rows = std::move(candidate);
        return true;
    }
    const Row* find(unsigned id) const {
        for (const Row& r : rows)
            if (r.id == id) return &r;
        return nullptr;
    }
};
struct Query {
    bool enabled = false, protagonist = false, preview = false;
    char body = 'B';
    unsigned texture_var = 0;
    Sex sex = Sex::unsupported;
    // Supplied by a future validated skin binding, NEVER an inferred filename suffix.
    std::string palette_texture;
};
enum class Reason {
    disabled,
    non_z,
    party,
    unknown_id,
    missing_row,
    missing_model,
    missing_texture,
    unsupported_sex,
    resolved,
    palette_missing
};
struct Look {
    std::string model, texture;
    Reason reason = Reason::disabled;
    bool replaced = false;
};
// Native fallback is a VALUE from the original resolver including AL-01; no pointers escape the call.
// exists_model/exists_texture must consult native resource lookup, retaining Override precedence.
template <class Resources> Look resolve(const Table& t, const Query& q, const Look& native, Resources& resources) {
    Look out = native;
    out.replaced = false;
    auto fallback = [&](Reason why) {
        out.reason = why;
        return out;
    };
    if (!q.enabled) return fallback(Reason::disabled);
    if (q.body != 'Z') return fallback(Reason::non_z);
    if (!q.protagonist && !q.preview) return fallback(Reason::party);
    if (q.texture_var < 1 || q.texture_var > 255) return fallback(Reason::unknown_id);
    if (q.sex == Sex::unsupported) return fallback(Reason::unsupported_sex);
    const Row* row = t.find(q.texture_var);
    if (!row) return fallback(Reason::missing_row);
    const std::string& model = q.sex == Sex::male ? row->model_m : row->model_f;
    const std::string& prefix = q.sex == Sex::male ? row->tex_m : row->tex_f;
    if (model.empty() || !resources.exists_model(model)) return fallback(Reason::missing_model);
    if (prefix.empty()) return fallback(Reason::missing_texture);
    char suffix[3];
    std::snprintf(suffix, sizeof suffix, "%02u", row->colourway);
    std::string texture = prefix + suffix;
    if (!resources.exists_texture(texture)) return fallback(Reason::missing_texture);
    Reason why = Reason::resolved;
    if (row->skin == "palette" && !q.palette_texture.empty()) {
        if (resref(q.palette_texture) && resources.exists_texture(q.palette_texture))
            texture = q.palette_texture;
        else
            return fallback(Reason::palette_missing);
    }
    return {model, texture, why, true};
}
// One diagnostic per ID/reason; owned by the caller, reset when its table changes.
struct LogOnce {
    std::array<uint16_t, 257> seen{};
    bool first(unsigned id, Reason reason) {
        const unsigned slot = id <= 255 ? id : 256;
        const uint16_t mask = uint16_t(1u << unsigned(reason));
        const bool fresh = (seen[slot] & mask) == 0;
        seen[slot] |= mask;
        return fresh;
    }
};
}
