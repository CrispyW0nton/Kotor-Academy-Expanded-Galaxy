#pragma once
// FPUNI01 pure, shared by loaded-model adapter and offline host. No native API.
#include "fp_universal_chains_FPUNI01_v001.h"
#include <array>
#include <vector>
#include <string>
#include <cmath>
#include <cstdint>
#include <algorithm>
namespace kja_fpuni {
inline bool enabled = false;
constexpr unsigned max_nodes = 128, max_vertices = 32768, max_meshes = 64;
constexpr double keep_arm_share = .98;
struct Node {
    std::string name;
    int parent = -1;
    bool rendered = false, skin = false;
    unsigned vertices = 0;
    double rest[12]{};
    std::array<double, max_nodes> weights{};
    std::array<bool, max_nodes> mapped{};
};
struct Input {
    std::string model;
    std::vector<Node> nodes;
};
struct Mesh {
    unsigned node = 0;
    double arm_share = 0;
    bool touches = false, keep = false, mixed = false;
};
struct Result {
    bool ok = false;
    std::string reason = "unread";
    int node = -1;
    std::vector<uint8_t> roles;
    std::vector<unsigned> bones;
    std::vector<Mesh> meshes;
    unsigned arm_meshes = 0, mixed_hidden = 0;
};
inline Result derive(const Input& in) {
    Result out;
    auto fail = [&](const char* why, int at = -1) {
        out.reason = why;
        out.node = at;
        return out;
    };
    const unsigned n = unsigned(in.nodes.size());
    if (!n || n > max_nodes) return fail("node_limit");
    out.roles.resize(n);
    unsigned children[max_nodes]{};
    int side[max_nodes]{};
    for (unsigned i = 0; i < n; ++i) {
        const auto& x = in.nodes[i];
        if (x.name.empty() || x.name.size() > 64 || x.name.find('\0') != std::string::npos) return fail("node_name", i);
        if ((i == 0) != (x.parent < 0) || x.parent >= int(i) || x.parent < -1) return fail("tree_order", i);
        if (x.parent >= 0) ++children[x.parent];
        // Reserved extensions are never accepted in the middle of the native tree.
        if (x.name.compare(0, 4, "fpj_") == 0) return fail("reserved_node_not_filtered", i);
        for (double v : x.rest)
            if (!std::isfinite(v) || std::abs(v) > 100000) return fail("rest_invalid", i);
        for (unsigned a = 0; a < 3; ++a)
            for (unsigned b = 0; b < 3; ++b) {
                double d = 0;
                for (unsigned k = 0; k < 3; ++k) d += x.rest[a * 3 + k] * x.rest[b * 3 + k];
                if (std::abs(d - (a == b ? 1. : 0.)) > .02) return fail("rest_rotation", i);
            }
    }
    for (int s = 1; s <= 2; ++s) {
        const char letter = s == 1 ? 'l' : 'r';
        unsigned accepted = 0;
        int chosen[6]{};
        for (const auto& chain : chains) {
            if (chain.names[0][0] != letter) continue;
            int found[6]{};
            bool valid = true;
            for (unsigned k = 0; k < 6; ++k) {
                found[k] = -1;
                for (unsigned i = 0; i < n; ++i) {
                    const auto& x = in.nodes[i];
                    if (x.name != chain.names[k] || x.parent < 0 || in.nodes[x.parent].name != chain.parents[k])
                        continue;
                    if (found[k] >= 0) {
                        valid = false;
                        break;
                    }
                    found[k] = int(i);
                }
                if (found[k] < 0) valid = false;
            }
            // All internal links are checked by index too, not just a same-name parent.
            for (unsigned k = 1; valid && k < 6; ++k) {
                int expected = -1;
                for (unsigned j = 0; j < k; ++j)
                    if (std::string(chain.parents[k]) == chain.names[j]) expected = found[j];
                if (expected >= 0 && in.nodes[found[k]].parent != expected) valid = false;
            }
            if (valid) {
                ++accepted;
                std::copy(found, found + 6, chosen);
            }
        }
        if (accepted != 1) return fail(s == 1 ? "left_chain_missing_or_ambiguous" : "right_chain_missing_or_ambiguous");
        // Collar, upper/lower arm, hand and every actual descendant (digits/cuffs).
        for (unsigned i = 0; i < n; ++i) {
            int j = int(i);
            while (j >= 0) {
                if (j == chosen[0]) {
                    side[i] = s;
                    break;
                }
                j = in.nodes[j].parent;
            }
        }
    }
    for (unsigned i = 0; i < n; ++i)
        if (side[i]) out.bones.push_back(i);
    unsigned total_vertices = 0, meshes = 0;
    bool kept[3]{};
    for (unsigned i = 0; i < n; ++i) {
        const auto& x = in.nodes[i];
        if (!x.rendered) continue;
        if (++meshes > max_meshes || x.vertices > max_vertices || total_vertices > max_vertices - x.vertices)
            return fail("vertex_or_mesh_limit", i);
        total_vertices += x.vertices;
        Mesh m;
        m.node = i;
        if (x.skin) {
            if (!x.vertices) return fail("skin_empty", i);
            double all = 0, arm = 0;
            double byside[3]{};
            for (unsigned b = 0; b < max_nodes; ++b) {
                const double w = x.weights[b];
                if (!std::isfinite(w) || w < 0 || (b >= n && (w != 0 || x.mapped[b]))) return fail("bone_weights", i);
                all += w;
                if (b < n && side[b]) {
                    arm += w;
                    byside[side[b]] += w;
                    m.touches = m.touches || x.mapped[b];
                }
            }
            if (std::abs(all - double(x.vertices)) > .02 * double(x.vertices)) return fail("weight_sum", i);
            m.arm_share = all > 0 ? arm / all : 0;
            m.keep = m.touches && m.arm_share >= keep_arm_share;
            m.mixed = m.touches && arm > 0 && m.arm_share < keep_arm_share;
            if (m.keep) {
                kept[1] = kept[1] || byside[1] > 0;
                kept[2] = kept[2] || byside[2] > 0;
            }
        } else {
            m.touches = side[i] != 0;
            m.keep = m.touches;
            m.arm_share = m.keep ? 1. : 0.;
            if (m.keep) kept[side[i]] = true;
        }
        if (!m.keep && children[i]) return fail("hidden_render_node_has_children", i);
        out.roles[i] = m.keep ? 1 : 2;
        out.arm_meshes += m.keep;
        out.mixed_hidden += m.mixed;
        out.meshes.push_back(m);
    }
    if (!kept[1] || !kept[2]) return fail(!kept[1] ? "no_separate_left_arm_mesh" : "no_separate_right_arm_mesh");
    out.ok = true;
    out.reason = "ok";
    return out;
}
// Camera space = right, up, forward metres. Fixed vertical FOV derived from shipping HFOV 96 at 16:9; Hor+ at 4:3 and
// 21:9, matching FPV09.
struct Point {
    double x = 0, y = 0, z = 0;
};
struct Framing {
    Point muzzle, grip, receiver;
    const char* result = "off_frame";
};
inline Point ndc(Point p, double aspect) {
    const double ty = std::tan(96. * 3.14159265358979323846 / 360.) / (16. / 9.);
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) || p.z <= .01 || !std::isfinite(aspect) ||
        aspect <= 0)
        return {NAN, NAN, p.z};
    return {p.x / (p.z * ty * aspect), p.y / (p.z * ty), p.z};
}
inline Framing frame(Point muzzle, Point grip, Point receiver, double aspect) {
    Framing f{ndc(muzzle, aspect), ndc(grip, aspect), ndc(receiver, aspect), "off_frame"};
    auto inside = [](Point p, double edge) {
        return std::isfinite(p.x) && std::isfinite(p.y) && std::abs(p.x) <= edge && std::abs(p.y) <= edge;
    };
    // Five percent of full frame on EACH edge -> NDC +/-0.90.
    if (!inside(f.muzzle, .9) || !inside(f.grip, 1.) || !inside(f.receiver, 1.)) return f;
    f.result =
        f.receiver.x >= 1. / 3. && f.receiver.x <= 1. && f.receiver.y <= -1. / 3. && f.receiver.y >= -1. ? "ok" : "low";
    return f;
}
}
