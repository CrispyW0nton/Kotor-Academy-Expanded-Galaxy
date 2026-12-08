#pragma once
// Source-only policy; intentionally uses the existing front-rings search and footprint tolerances.
namespace kja_consolefix3 {
constexpr float max_floor_delta = 6.f;
template <class Project, class Clear>
bool candidate_floor(float player_z, kja_vec3 point, Project project, Clear clear, kja_vec3& out, const char*& why) {
    if (!std::isfinite(player_z) || !kja_vert::finite(point)) {
        why = "nonfinite_candidate";
        return false;
    }
    // Probe under this XY from the TOP of the allowed height band. The player's feet are only the band origin.
    point.z = player_z + max_floor_delta;
    kja_vert::Surface surface{};
    if (!project(point, surface)) {
        why = "project_walkmesh_no_floor";
        return false;
    }
    if (!kja_vert::finite(surface.point) || fabsf(surface.point.z - player_z) > max_floor_delta) {
        why = "candidate_floor_outside_6m_band";
        return false;
    }
    if (!clear(surface.point)) {
        why = "candidate_capsule_clear";
        return false;
    }
    out = surface.point;
    why = "clear";
    return true;
}
inline const std::vector<kja_e09::Row>* route_rows(const kja_e09::Config& c, const std::string& kind) {
    return kind == "native" ? &c.rows : kind == "flyer" ? &c.flyer_rows : nullptr;
}
inline const kja_e09::Row* route_at(const kja_e09::Config& c, const std::string& kind, unsigned n) {
    const auto* rows = route_rows(c, kind);
    return rows && n && n <= rows->size() ? &(*rows)[n - 1] : nullptr;
}
inline const kja_e09::Row* identity_match(const std::vector<kja_e09::Row>& rows, unsigned appearance, const char* model,
                                          const char* tag) {
    for (const auto& r : rows)
        if (r.appearance == appearance && r.model == model && r.tag == tag) return &r;
    return nullptr;
}
inline std::string label(const kja_e09::Row& r) {
    return r.model + " / " + r.tag + " [" + r.modules + "] census=" + std::to_string(r.index);
}
struct RawArgs {
    std::string resref;
    int count = 1;
    bool neutral = false, close53 = false;
};
inline bool raw_args(const std::vector<std::string>& words, size_t first, RawArgs& out) {
    if (first >= words.size() || !kja_devcon::resref(words[first]) || words.size() > first + 3) return false;
    out = {};
    out.resref = kja_devcon::lower(words[first]);
    bool have_count = false;
    for (size_t n = first + 1; n < words.size(); ++n) {
        const auto token = kja_devcon::lower(words[n]);
        if (token == "neutral" && !out.neutral)
            out.neutral = true;
        else if (token == "close53" && !out.close53)
            out.close53 = true;
        else if (!have_count && kja_devcon::integer(token, 1, 7, out.count))
            have_count = true;
        else
            return false;
    }
    return true;
}
} // namespace kja_consolefix3
