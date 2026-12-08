#pragma once
// Included after MESHCOLL native. Read-only loaded model -> pure FPUNI input.
#include "fp_universal_core_FPUNI01_v001.h"
#include "first_person_bodies_FPV03-PERAGUS_v005.h"
#include <memory>
#include <set>
namespace kja_fpuni_native {
inline void (*logger)(const char*, ...) = nullptr;
inline DWORD thread = 0;
inline uint64_t epoch = 0;
inline uint32_t area = 0;
struct Entry {
    std::string key, model, signature;
    std::vector<std::string> names;
    std::vector<kja_fp1::Node> nodes;
    kja_fp1::Body body{};
    kja_fpuni::Result result;
    bool derived = false;
    void link() {
        for (size_t i = 0; i < nodes.size(); ++i) nodes[i].name = names[i].c_str();
        body = {model.c_str(), signature.c_str(), "live", "live", nodes.data(), unsigned(nodes.size())};
    }
};
inline std::vector<std::unique_ptr<Entry>> entries;
inline std::set<std::string> announced;
inline bool derived_body(const kja_fp1::Body* b) {
    for (const auto& e : entries)
        if (e->derived && b == &e->body) return true;
    return false;
}
inline void note(const char* model, const char* result, const char* why, unsigned n, unsigned meshes) {
    if (logger && announced.insert(kja_appear::lower(model)).second)
        logger("FPUNI01 derive v001 body=%s result=%s reason=%s nodes=%u arm_meshes=%u", model, result, why, n, meshes);
}
template <class Map> inline bool pose_matches(const Map* map, const kja_fp1::Body& b) {
    if (!map || !map->entries || map->count != int(b.count)) return false;
    for (unsigned i = 0; i < b.count; ++i) {
        const auto& a = map->entries[i];
        const auto& n = b.nodes[i];
        if (a.parent != n.parent || (i && !kja_fp1::ieq(a.name, n.name))) return false;
        for (unsigned k = 0; k < 9; ++k)
            if (std::abs(a.rest.r[k] - n.rest[k]) > 2e-5) return false;
        if (std::abs(a.rest.p.x - n.rest[9]) > 2e-5 || std::abs(a.rest.p.y - n.rest[10]) > 2e-5 ||
            std::abs(a.rest.p.z - n.rest[11]) > 2e-5)
            return false;
    }
    return true;
}
inline bool table_matches(const kja_appear::Tree& t, const kja_fp1::Body* b) {
    if (!b || t.signature != b->signature || t.nodes.size() != b->count) return false;
    for (unsigned i = 0; i < b->count; ++i) {
        const auto& n = t.nodes[i];
        const auto& x = b->nodes[i];
        if (n.name != kja_appear::lower(x.name) || n.parent_index != x.parent || !n.rest_valid) return false;
        uintptr_t vt = 0, as = 0;
        uint8_t render = 0;
        if (!kja_appear::get(n.part, 0, vt) || !kja_appear::get(vt, 0x2c, as) || (as != 0x458940 && as != 0x4558a0))
            return false;
        if (as == 0x458940 && !kja_appear::get(n.node, 0x189, render)) return false;
        if ((render != 0) != x.rendered) return false;
        for (unsigned k = 0; k < 9; ++k)
            if (std::abs(n.rest.r[k] - x.rest[k]) > 2e-5) return false;
        if (std::abs(n.rest.p.x - x.rest[9]) > 2e-5 || std::abs(n.rest.p.y - x.rest[10]) > 2e-5 ||
            std::abs(n.rest.p.z - x.rest[11]) > 2e-5)
            return false;
    }
    return true;
}
inline bool capture(const kja_appear::Tree& tree, kja_fpuni::Input& in, std::string& why) {
    using namespace kja_mesh_native;
    const unsigned n = unsigned(tree.nodes.size());
    if (!n || n > kja_fpuni::max_nodes) {
        why = "node_limit";
        return false;
    }
    // Existing exact-image native map/unmap probes. Independent of mesh_collision switch.
    if (!native_ok) {
        why = "native_buffer_api_unqualified";
        return false;
    }
    std::vector<kja_mesh_native::Node> raw;
    if (!kja_mesh_native::tree(tree.gob, raw)) {
        why = "raw_tree";
        return false;
    }
    if (raw.size() > kja_fpuni::max_nodes + kja_fpj::joint_count) {
        why = "raw_node_limit";
        return false;
    }
    int filtered[MaxNodes];
    for (auto& i : filtered) i = -1;
    unsigned next = 0;
    for (unsigned j = 0; j < raw.size(); ++j) {
        if (next < n && raw[j].node == tree.nodes[next].node) {
            filtered[j] = int(next++);
            continue;
        }
        if (!kja_fpj::reserved(raw[j].name.c_str()) || field<unsigned>(raw[j].part, 0x34) != 0) {
            why = "node_inserted_mid_tree";
            return false;
        }
    }
    if (next != n) {
        why = "raw_filtered_disagreement";
        return false;
    }
    in.model = tree.model_name;
    in.nodes.resize(n);
    unsigned total = 0;
    for (unsigned i = 0; i < n; ++i) {
        const auto& src = tree.nodes[i];
        auto& x = in.nodes[i];
        x.name = src.name;
        x.parent = src.parent_index;
        if (!src.rest_valid) {
            why = "rest_invalid";
            return false;
        }
        std::copy(src.rest.r, src.rest.r + 9, x.rest);
        x.rest[9] = src.rest.p.x;
        x.rest[10] = src.rest.p.y;
        x.rest[11] = src.rest.p.z;
        const auto node = src.node;
        const auto flags = field<uint16_t>(node, 0);
        uintptr_t vt = 0, as = 0;
        if (!kja_appear::get(src.part, 0, vt) || !kja_appear::get(vt, 0x2c, as) || (as != 0x458940 && as != 0x4558a0)) {
            why = "part_mesh_vtable";
            return false;
        }
        uint8_t render = 0;
        if (as == 0x458940 && !kja_appear::get(node, 0x189, render)) {
            why = "render_flag";
            return false;
        }
        x.rendered = render != 0;
        if (!x.rendered) continue;
        if (flags & (0x80 | 0x800)) {
            why = "deformed_non_lbs_mesh";
            return false;
        }
        x.vertices = field<uint16_t>(node, 0x180);
        if (x.vertices > kja_fpuni::max_vertices || total > kja_fpuni::max_vertices - x.vertices) {
            why = "vertex_limit";
            return false;
        }
        total += x.vertices;
        x.skin = (flags & 0x61) == 0x61;
        if (!x.skin) continue;
        const unsigned count = field<unsigned>(node, 0x1bc);
        if (count != raw.size() || field<unsigned>(node, 0x1c4) != count || field<unsigned>(node, 0x1d0) != count) {
            why = "bone_tree_order_count";
            return false;
        }
        const auto map = field<uintptr_t>(node, 0x1b8);
        int slots[16];
        for (auto& s : slots) s = -1;
        for (unsigned j = 0; j < count; ++j) {
            float slot = 0;
            if (!read(map + 4 * j, &slot, 4) || !std::isfinite(slot) || slot < -1 || slot > 15 || slot != int(slot)) {
                why = "bone_map";
                return false;
            }
            if (slot < 0) continue;
            if (slots[int(slot)] >= 0 || field<uint16_t>(node, 0x1e4 + 2 * unsigned(slot)) != j) {
                why = "bone_slot_disagreement";
                return false;
            }
            if (filtered[j] < 0) {
                why = "reserved_joint_has_skin_weights";
                return false;
            }
            slots[int(slot)] = filtered[j];
            x.mapped[filtered[j]] = true;
        }
        const unsigned stride = field<unsigned>(node, 0x14c), data = field<unsigned>(node, 0x19c),
                       wo = field<unsigned>(node, 0x1b0), io = field<unsigned>(node, 0x1b4);
        if (stride < 16 || stride > 256 || wo > stride - 16 || io > stride - 16 ||
            uint64_t(data) + uint64_t(x.vertices) * stride > 0xffffffffu) {
            why = "mdx_layout";
            return false;
        }
        const auto geometry = field<uintptr_t>(node, 8);
        const auto mdl = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x452830)(geometry);
        std::vector<uint8_t> bytes(size_t(x.vertices) * stride);
        if (!mdl || !copy_buffer(field<unsigned>(mdl, 0xac), data, unsigned(bytes.size()), bytes.data())) {
            why = "native_buffer_read";
            return false;
        }
        for (unsigned v = 0; v < x.vertices; ++v) {
            float w[4]{}, ix[4]{};
            const auto row = bytes.data() + v * stride;
            memcpy(w, row + wo, 16);
            memcpy(ix, row + io, 16);
            double sum = 0;
            for (unsigned k = 0; k < 4; ++k) {
                if (!std::isfinite(w[k]) || w[k] < 0 || w[k] > 1) {
                    why = "weight";
                    return false;
                }
                sum += w[k];
                if (w[k] == 0) continue;
                if (!std::isfinite(ix[k]) || ix[k] < 0 || ix[k] > 15 || ix[k] != int(ix[k]) || slots[int(ix[k])] < 0) {
                    why = "influence_slot";
                    return false;
                }
                x.weights[slots[int(ix[k])]] += w[k];
            }
            if (std::abs(sum - 1.) > .02) {
                why = "weight_sum";
                return false;
            }
        }
    }
    return true;
}
inline const kja_fp1::Body* select_cpp(uintptr_t gob, uint64_t load, uint32_t current_area, const char* name) {
    const auto* old = kja_fpfix_bodies::find(name);
    if (!kja_fpuni::enabled || GetCurrentThreadId() != thread) return old;
    if (epoch != load || area != current_area) {
        entries.clear();
        epoch = load;
        area = current_area;
    }
    kja_appear::Tree tree;
    if (!kja_appear::snapshot(gob, tree)) {
        note(name, "refused", "live_tree", 0, 0);
        return old;
    }
    if (table_matches(tree, old)) {
        unsigned arms = 0;
        for (unsigned i = 0; i < old->count; ++i) arms += old->nodes[i].role == 1;
        note(name, "table", "exact", old->count, arms);
        return old;
    }
    const auto key = tree.model_name + ":" + std::to_string(tree.nodes.size()) + ":" + tree.signature;
    for (const auto& e : entries)
        if (e->key == key) return e->derived ? &e->body : old;
    if (entries.size() >= 64) {
        note(name, "refused", "area_cache_limit", unsigned(tree.nodes.size()), 0);
        return old;
    }
    auto e = std::make_unique<Entry>();
    e->key = key;
    e->model = tree.model_name;
    e->signature = tree.signature;
    kja_fpuni::Input input;
    std::string why;
    if (capture(tree, input, why))
        e->result = kja_fpuni::derive(input);
    else
        e->result.reason = why;
    if (!e->result.ok && e->result.node >= 0 && size_t(e->result.node) < input.nodes.size())
        e->result.reason += ":node=" + std::to_string(e->result.node) + ":name=" + input.nodes[e->result.node].name;
    e->derived = e->result.ok;
    if (e->derived) {
        e->nodes.resize(input.nodes.size());
        e->names.resize(input.nodes.size());
        for (size_t i = 0; i < input.nodes.size(); ++i) {
            const auto& n = input.nodes[i];
            e->names[i] = n.name;
            auto& dst = e->nodes[i];
            dst.parent = n.parent;
            dst.rendered = n.rendered;
            dst.role = e->result.roles[i];
            std::copy(n.rest, n.rest + 12, dst.rest);
        }
        e->link();
        if (logger)
            logger(
                "FPUNI01 mask v001 body=%s rule=arm_weight_share_ge_0.98 mixed=hide_whole_mesh mixed_hidden=%u bare_arms=existing_separate_meshes",
                name, e->result.mixed_hidden);
    }
    note(name, e->derived ? "derived" : "refused", e->result.reason.c_str(), unsigned(tree.nodes.size()),
         e->result.arm_meshes);
    const auto* answer = e->derived ? &e->body : old;
    entries.push_back(std::move(e));
    return answer;
}
inline const kja_fp1::Body* select_caught(uintptr_t gob, uint64_t load, uint32_t current_area, const char* name) {
    try {
        return select_cpp(gob, load, current_area, name);
    } catch (...) {
        note(name, "refused", "allocation_or_cpp_exception", 0, 0);
        return kja_fpfix_bodies::find(name);
    }
}
inline const kja_fp1::Body* select(uintptr_t gob, uint64_t load, uint32_t current_area, const char* name) noexcept {
    // C++ allocation failures and SEH reads both return the unmodified old lookup.
    __try {
        return select_caught(gob, load, current_area, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return kja_fpfix_bodies::find(name);
    }
}
}
