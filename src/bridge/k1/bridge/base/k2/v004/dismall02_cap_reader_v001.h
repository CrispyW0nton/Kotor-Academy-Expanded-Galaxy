// DISMALL02 optional bounded cap witness reader for the RAGDOLL02 successor.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

namespace kja_dismall02_data {

struct Pin {
    const char* label;
    const char* model;
    const char* hierarchy;
    const char* joint;
    unsigned limb;
    const char* source_mdl;
    const char* source_mdx;
    const char* near_resref;
    const char* near_mdl;
    const char* near_mdx;
    const char* detached_resref;
    const char* detached_mdl;
    const char* detached_mdx;
    const char* cap_sha;
    unsigned cap_bytes;
};

// A release composition owns this bounded list. The supplied offer admits zero rows.
inline constexpr std::array<Pin, 0> reviewed{};
inline constexpr unsigned byte_limit = 64u * 1024u;
inline constexpr unsigned vertex_limit = 256;
inline constexpr unsigned facet_limit = 512;

inline const Pin* pin(const kja_dism4::Profile& profile) {
    if (!kja_dism4_native::dismall02_generated_profile(profile) || !profile.built || !profile.reviewed ||
        profile.subtree || profile.has_patch || !kja_dism4::resref(profile.part.name))
        return nullptr;
    const Pin* answer = nullptr;
    for (const auto& row : reviewed) {
        if (profile.label != row.label || profile.model != row.model || profile.hierarchy != row.hierarchy ||
            profile.joint != row.joint || profile.limb != row.limb || profile.source_sha != row.source_mdl ||
            profile.source_mdx_sha != row.source_mdx || profile.body.name != row.near_resref ||
            profile.body.mdl_sha != row.near_mdl || profile.body.mdx_sha != row.near_mdx ||
            profile.part.name != row.detached_resref || profile.part.mdl_sha != row.detached_mdl ||
            profile.part.mdx_sha != row.detached_mdx)
            continue;
        if (answer) return nullptr;
        answer = &row;
    }
    return answer;
}

// Per accepted lethal contact. The caller caches the resulting score for the contact, and the payload and posed facets
// are released before returning to the bridge.
template <class Skin>
inline bool posed(const std::wstring& directory, const Skin& skin, const kja_dism4::Profile& profile,
                  std::vector<rag01::Facet>& output, rag01::V& centre) {
    const Pin* row = pin(profile);
    if (!row || directory.empty() || row->cap_bytes == 0 || row->cap_bytes > byte_limit ||
        skin.model != profile.model || !kja_dism4::hex(row->cap_sha))
        return false;
    const auto path = std::filesystem::path(directory) / (profile.part.name + ".kja_cap");
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    std::string payload(row->cap_bytes, '\0');
    if (!file.read(payload.data(), static_cast<std::streamsize>(payload.size())) ||
        file.peek() != std::char_traits<char>::eof() || file.bad() ||
        kja_dism4_native::hash(payload.data(), payload.size()) != row->cap_sha)
        return false;
    for (float scale : skin.scales) {
        if (!std::isfinite(scale) || std::abs(scale - skin.scale) > .0001 * (std::max)(1.f, skin.scale)) return false;
    }
    std::istringstream input(payload);
    input.imbue(std::locale::classic());
    std::string magic;
    unsigned vertex_count = 0, facet_count = 0;
    if (!(input >> magic >> vertex_count >> facet_count) || magic != "KJA_CAP_1" || vertex_count < 3 ||
        vertex_count > vertex_limit || facet_count == 0 || facet_count > facet_limit)
        return false;
    std::vector<rag01::V> points(vertex_count);
    for (auto& point : points) {
        unsigned influences = 0;
        if (!(input >> influences) || influences < 1 || influences > 4) return false;
        double sum = 0.;
        std::array<int, 4> used{-1, -1, -1, -1};
        for (unsigned k = 0; k < influences; ++k) {
            std::string bone;
            rag01::V local{};
            double weight = 0.;
            if (!(input >> bone >> weight >> local.x >> local.y >> local.z) || !kja_dism4::node_name_ok(bone) ||
                !std::isfinite(weight) || weight <= 0. || weight > 1. || !kja_pose::finite(local) ||
                rag01::length(local) > 20.)
                return false;
            const int node = skin.node(bone);
            if (node < 0 || static_cast<std::size_t>(node) >= skin.rest.size() ||
                static_cast<std::size_t>(node) >= skin.scales.size())
                return false;
            for (unsigned seen = 0; seen < k; ++seen)
                if (used[seen] == node) return false;
            used[k] = node;
            point = point + rag01::point(skin.rest[node], local * skin.scales[node]) * weight;
            sum += weight;
        }
        if (std::abs(sum - 1.) > .0001 || !kja_pose::finite(point)) return false;
    }
    std::vector<rag01::Facet> facets;
    facets.reserve(facet_count);
    rag01::V weighted_area{};
    double total_area = 0.;
    for (unsigned i = 0; i < facet_count; ++i) {
        unsigned a = 0, b = 0, c = 0;
        if (!(input >> a >> b >> c) || a >= vertex_count || b >= vertex_count || c >= vertex_count || a == b ||
            a == c || b == c)
            return false;
        const rag01::Facet triangle{points[a], points[b], points[c]};
        const double area = rag01::length(rag01::cross(triangle.b - triangle.a, triangle.c - triangle.a));
        if (!std::isfinite(area) || area <= 1e-10) return false;
        weighted_area = weighted_area + (triangle.a + triangle.b + triangle.c) * (area / 3.);
        total_area += area;
        facets.push_back(triangle);
    }
    std::string tail;
    if (input >> tail || !input.eof() || total_area <= 1e-10) return false;
    centre = weighted_area * (1. / total_area);
    output.swap(facets);
    return kja_pose::finite(centre);
}

} // namespace kja_dismall02_data
