#pragma once
// S51 garment identity and exact asset binding. No native calls or persistent fields.
#include <string>
#include <cstddef>
namespace kja_m17_clothing {
inline int identity_sex(const std::string& id) noexcept {
    struct Entry {
        const char* id;
        int sex;
    };
    static constexpr Entry kept[] = {{"bountyhunter_f", 1},
                                     {"bountyhunter_m", 0},
                                     {"echani_f", 1},
                                     {"echani_m", 0},
                                     {"imperialofficer_f", 1},
                                     {"imperialofficer_m", 0},
                                     {"jan_f", 1},
                                     {"jan_m", 0},
                                     {"jedirobe_f", 1},
                                     {"jedirobe_m", 0},
                                     {"kyle_f", 1},
                                     {"kyle_m", 0},
                                     {"luke_f", 1},
                                     {"luke_m", 0},
                                     {"kswlf01", 1},
                                     {"kswlm01", 0},
                                     {"pilot_f", 1},
                                     {"pilot_m", 0},
                                     {"rosh_f", 1},
                                     {"rosh_m", 0},
                                     {"scholar_f", 1},
                                     {"scholar_m", 0},
                                     {"sithacolyte_f", 1},
                                     {"sithacolyte_m", 0},
                                     {"smuggler_f", 1},
                                     {"smuggler_m", 0},
                                     {"technician_f", 1},
                                     {"technician_m", 0}};
    for (const auto& e : kept)
        if (id == e.id) return e.sex;
    return -1;
}
inline bool hash(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}
inline bool ref(const std::string& s) {
    if (s.empty() || s.size() > 16) return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
struct Model {
    std::string ref, mdl, mdx;
    bool absent() const { return ref.empty() && mdl.empty() && mdx.empty(); }
    bool valid() const { return kja_m17_clothing::ref(ref) && hash(mdl) && hash(mdx); }
};
struct Binding {
    int row = -1, sex = -1;
    std::string id;
    Model clothing, underwear;
    std::string measured;
    bool skin_atlas(const std::string& prefix) const {
        const char* family = id == "kswlf01" && sex == 1 && clothing.ref == id   ? "kswlf12"
                             : id == "kswlm01" && sex == 0 && clothing.ref == id ? "kswlm12"
                                                                                 : nullptr;
        return family && prefix.size() == 8 && prefix.compare(0, 7, family) == 0 && prefix.back() >= 'a' &&
               prefix.back() <= 'd';
    }
    bool valid() const {
        return row >= 0 && sex == identity_sex(id) && sex >= 0 && clothing.valid() &&
               (underwear.absent() || underwear.valid()) && hash(measured);
    }
};
} // namespace kja_m17_clothing
