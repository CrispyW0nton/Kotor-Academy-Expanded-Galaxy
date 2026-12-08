#pragma once
//  GPL-2.0-only. Included by the compiled native root, after pose and DISM04.
//  Uses loaded MDL arrays and read-only copies of the renderer's MDX buffer.
//  Never loads an animation, advances a clock, changes HP, or writes a Part.
#include "mesh_collision_core_MESHCOLL01_v001.h"
#include "mesh_collision_contact_MESHCOLL01_v001.h"
#include "kja_blade_contact_CRSABER13N_v001.h" // Blade core radius for the swept quad
#include "../../protocol/kja_mesh_contact_MESHCOLL01_v001.h"
#include <array>
#include "kja_mesh_accept_MESHCOLL03_v001.h"
#include "kja_mesh_runtime_MESHCOLLD_v001.h"
#include <memory>
#include "mdrag13s1_policy_v001.h"
#include <string>
namespace kja_mesh_native {
using kja_mesh::V;
using kja_mesh::Hit;
using kja_pose::T;
constexpr unsigned MaxActors = 8, MaxModels = 16, MaxNodes = 256, MaxMeshes = 64, MaxVerts = 32768, MaxTris = 32768;
constexpr size_t MaxModelBytes = 32u * 1024 * 1024;
inline bool enabled = false, hits = false, requested_stand = false, requested_camera = false, suspended = true,
            native_ok = false;
inline bool meshcollf = false, physical_hold = false;
inline uint32_t physical_ids[2]{};
inline bool physical_id(uint32_t id) {
    return id != KJA_ITEM_NONE && id && (physical_ids[0] == id || physical_ids[1] == id);
}
inline kja_mc3::Policy mesh_policy{};
inline kja_mc3::Cadence mesh_cadence;
inline uint32_t mesh_peer_us = 66667;
inline uint32_t mesh_slow_us() {
    return kja_mc3::slower(mesh_cadence.period(), mesh_peer_us);
}
inline uint64_t mesh_age_ticks() {
    return kja_mc3::limit(kja_cb::frequency(), mesh_slow_us(), mesh_policy.age_frames);
}
inline DWORD thread = 0;
inline void (*diag)(const char*, ...) = nullptr;
inline kja_mesh_wire::Mapping contact_map;
inline uint32_t scope_epoch = 0, scope_area = KJA_ITEM_NONE, serial = 0;
inline uint64_t log_at = 0, coarse = 0, confirmed = 0, missed = 0, fallbacks = 0, skin_ticks = 0, query_ticks = 0,
                skin_frames = 0;
inline uint32_t cost_frames = 0, skinned_this_frame = 0;
inline bool read(uintptr_t p, void* out, size_t bytes) {
    return p >= 0x10000 && p + bytes >= p && kja_pose::copy_read(p, out, bytes);
}
template <class X> inline X field(uintptr_t p, size_t off) {
    X out{};
    read(p + off, &out, sizeof out);
    return out;
}
inline T transform(const float* q, V p = {}) {
    auto t = kja_pose::quaternion(q[1], q[2], q[3], q[0]);
    t.p = {p.x, p.y, p.z};
    return t;
}
inline V vector(kja_pose::V p) {
    return {float(p.x), float(p.y), float(p.z)};
}
inline V apply(const T& t, V p) {
    return vector(kja_pose::rotate(t, {p.x, p.y, p.z}) + t.p);
}
inline V vec(kja_vec3 p) {
    return {p.x, p.y, p.z};
}
inline kja_vec3 vec(V p) {
    return {p.x, p.y, p.z};
}
inline V wire(kja_mesh_wire::V p) {
    return {p.x, p.y, p.z};
}
inline uintptr_t client(uint32_t id) {
    return kja_vfx_native::resolve(kja_vfx_native::client(), id | 0x80000000u);
}
inline uintptr_t gob(uintptr_t cc, unsigned selector) {
    if (!cc) return 0;
    auto v = field<uintptr_t>(cc, 0);
    if (field<uintptr_t>(v, 0x98) != 0x7747d0) return 0;
    // param3=0: read the already-loaded appearance; never ApplyPendingAppearance.
    return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, unsigned, int)>(0x7747d0)(cc, selector, 0);
}
struct Node {
    uintptr_t part = 0, node = 0;
    int parent = -1;
    std::string name;
};
inline bool walk(uintptr_t g, uintptr_t p, int parent, std::vector<Node>& nodes) {
    if (!p || nodes.size() >= MaxNodes || field<uintptr_t>(p, 0x40) != g) return false;
    for (const auto& n : nodes)
        if (n.part == p) return false;
    const uintptr_t n = field<uintptr_t>(p, 4);
    if (!n) return false;
    const auto raw = reinterpret_cast<const char*(__thiscall*)(uintptr_t)>(0x44b350)(n);
    char name[65]{};
    bool terminated = false;
    for (unsigned i = 0; i < 64; ++i) {
        if (!read(uintptr_t(raw) + i, name + i, 1)) return false;
        if (!name[i]) {
            terminated = true;
            break;
        }
    }
    if (!terminated) return false;
    const int index = int(nodes.size());
    nodes.push_back({p, n, parent, name});
    const unsigned count = field<unsigned>(p, 0x34);
    const auto children = field<uintptr_t>(p, 0x30);
    if (count > 128 || (!children && count)) return false;
    for (unsigned i = 0; i < count; ++i) {
        const auto child = field<uintptr_t>(children, 4 * i);
        if (field<uintptr_t>(child, 0x3c) != p || !walk(g, child, index, nodes)) return false;
    }
    return true;
}
inline bool tree(uintptr_t g, std::vector<Node>& nodes) {
    return walk(g, field<uintptr_t>(g, 0x98), -1, nodes);
}
inline bool copy_buffer(unsigned handle, unsigned offset, unsigned bytes, void* destination) {
    // Same cdecl map/unmap pair and read access (0x10) as native CPU skin. __finally releases even when a native buffer
    // read faults. No GPU writes.
    uintptr_t mapped = 0;
    bool ok = false;
    __try {
        __try {
            mapped = reinterpret_cast<uintptr_t(__cdecl*)(unsigned, unsigned, unsigned, unsigned)>(0x432ee0)(
                handle, offset, bytes, 0x10);
            if (mapped) ok = read(mapped, destination, bytes);
        } __finally {
            if (mapped) reinterpret_cast<void(__cdecl*)(unsigned)>(0x432f10)(handle);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return ok;
}
struct Vertex {
    V position{};
    uint16_t bone[4]{};
    float weight[4]{};
};
struct Mesh {
    uint32_t node = 0, start = 0, count = 0;
    bool skin = false, dynamic = false;
    unsigned stride = 0, pos = 0, data = 0;
    std::vector<T> bind;
    std::vector<uint16_t> used;
    std::vector<kja_mesh::Triangle> tris;
};
struct Model {
    uintptr_t identity = 0, root_node = 0;
    std::string name;
    std::vector<uintptr_t> node_ids;
    std::vector<int> parents;
    std::vector<std::string> names;
    std::vector<Vertex> vertices;
    std::vector<Mesh> meshes;
    unsigned triangles = 0;
    size_t bytes = 0;
};
inline std::vector<std::weak_ptr<Model>> models;
inline size_t model_bytes() {
    size_t bytes = 0;
    for (auto& w : models)
        if (auto p = w.lock()) bytes += p->bytes;
    return bytes;
}
inline std::shared_ptr<Model> load(uintptr_t g, const std::vector<Node>& nodes, std::string& why) {
    const uintptr_t id = field<uintptr_t>(g, 0x84);
    char name[33]{};
    if (!id || !read(id + 8, name, 32)) {
        why = "model_identity";
        return {};
    }
    models.erase(
        std::remove_if(models.begin(), models.end(), [](const std::weak_ptr<Model>& p) { return p.expired(); }),
        models.end());
    for (auto& w : models)
        if (auto m = w.lock())
            if (m->identity == id && m->root_node == nodes[0].node) {
                bool same = m->node_ids.size() == nodes.size();
                for (size_t i = 0; same && i < nodes.size(); ++i)
                    same = m->node_ids[i] == nodes[i].node && m->parents[i] == nodes[i].parent &&
                           m->names[i] == nodes[i].name;
                if (same) return m;
            }
    if (models.size() >= MaxModels) {
        why = "model_cap";
        return {};
    }
    auto m = std::make_shared<Model>();
    m->identity = id;
    m->root_node = nodes[0].node;
    m->name = name;
    for (const auto& n : nodes) {
        m->node_ids.push_back(n.node);
        m->parents.push_back(n.parent);
        m->names.push_back(n.name);
    }
    for (unsigned ni = 0; ni < nodes.size(); ++ni) {
        const uintptr_t node = nodes[ni].node;
        const uint16_t flags = field<uint16_t>(node, 0);
        if ((flags & 0x21) != 0x21 || field<uint8_t>(node, 0x189) == 0) continue;
        // Dangly simulation writes the renderer MDX position stream during native Animate. Copy those live vertices on
        // each requested draw. Vertex-animation and lightsaber-specific layouts remain unqualified.
        if (flags & (0x80 | 0x800)) {
            why = "deformed_non_lbs_mesh";
            return {};
        }
        const unsigned count = field<uint16_t>(node, 0x180), ntris = field<unsigned>(node, 0x5c);
        if (!count || !ntris) continue;
        if (m->vertices.size() + count > MaxVerts || m->triangles + ntris > MaxTris || m->meshes.size() >= MaxMeshes) {
            why = "geometry_cap";
            return {};
        }
        const unsigned stride = field<unsigned>(node, 0x14c), pos = field<unsigned>(node, 0x154),
                       data = field<unsigned>(node, 0x19c);
        if (stride < 12 || stride > 256 || pos > stride - 12 ||
            uint64_t(data) + uint64_t(count) * stride > 0xffffffffu) {
            why = "mdx_layout";
            return {};
        }
        const auto geometry = field<uintptr_t>(node, 8);
        const auto mdl = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x452830)(geometry);
        if (!mdl) {
            why = "not_mdl_model";
            return {};
        }
        std::vector<uint8_t> mdx(count * stride), faces(ntris * 32);
        if (!copy_buffer(field<unsigned>(mdl, 0xac), data, count * stride, mdx.data()) ||
            !read(field<uintptr_t>(node, 0x58), faces.data(), faces.size())) {
            why = "native_buffer_read";
            return {};
        }
        Mesh mesh;
        mesh.node = ni;
        mesh.start = uint32_t(m->vertices.size());
        mesh.count = count;
        mesh.skin = (flags & 0x61) == 0x61;
        mesh.dynamic = (flags & 0x100) != 0;
        mesh.stride = stride;
        mesh.pos = pos;
        mesh.data = data;
        int slots[16];
        for (auto& s : slots) s = -1;
        unsigned wo = 0, io = 0;
        if (mesh.skin) {
            const unsigned bonecount = field<unsigned>(node, 0x1bc);
            if (bonecount != nodes.size() || field<unsigned>(node, 0x1c4) != bonecount ||
                field<unsigned>(node, 0x1d0) != bonecount) {
                why = "bone_tree_order_count";
                return {};
            }
            const auto map = field<uintptr_t>(node, 0x1b8), qs = field<uintptr_t>(node, 0x1c0),
                       ts = field<uintptr_t>(node, 0x1cc);
            for (unsigned j = 0; j < bonecount; ++j) {
                float slot = 0, q[4]{};
                V t{};
                if (!read(map + 4 * j, &slot, 4) || !std::isfinite(slot) || slot < -1 || slot > 15 ||
                    slot != int(slot) || !read(qs + 16 * j, q, 16) || !read(ts + 12 * j, &t, 12)) {
                    why = "bone_arrays";
                    return {};
                }
                double norm = 0;
                for (float v : q) norm += double(v) * v;
                if (!kja_mesh::finite(t) || !std::isfinite(norm) || std::abs(norm - 1) > .02) {
                    why = "inverse_bind";
                    return {};
                }
                mesh.bind.push_back(transform(q, t));
                if (slot >= 0) {
                    if (slots[int(slot)] != -1) {
                        why = "duplicate_slot";
                        return {};
                    }
                    slots[int(slot)] = int(j);
                    mesh.used.push_back(uint16_t(j));
                }
            }
            for (unsigned s = 0; s < 16; ++s)
                if (slots[s] >= 0 && field<uint16_t>(node, 0x1e4 + 2 * s) != slots[s]) {
                    why = "bone_slot_disagreement";
                    return {};
                }
            wo = field<unsigned>(node, 0x1b0);
            io = field<unsigned>(node, 0x1b4);
            if (stride < 16 || wo > stride - 16 || io > stride - 16) {
                why = "weight_offsets";
                return {};
            }
        }
        for (unsigned i = 0; i < count; ++i) {
            Vertex v;
            const auto* row = mdx.data() + i * stride;
            memcpy(&v.position, row + pos, 12);
            if (!kja_mesh::finite(v.position)) {
                why = "nonfinite_vertex";
                return {};
            }
            if (mesh.skin) {
                float indices[4]{};
                memcpy(v.weight, row + wo, 16);
                memcpy(indices, row + io, 16);
                float sum = 0;
                for (unsigned k = 0; k < 4; ++k) {
                    const float w = v.weight[k];
                    if (!std::isfinite(w) || w < 0 || w > 1) {
                        why = "weight";
                        return {};
                    }
                    sum += w;
                    if (w == 0) continue;
                    const float slot = indices[k];
                    if (!std::isfinite(slot) || slot < 0 || slot > 15 || slot != int(slot) || slots[int(slot)] < 0) {
                        why = "influence_slot";
                        return {};
                    }
                    v.bone[k] = uint16_t(slots[int(slot)]);
                }
                if (std::abs(sum - 1) > .02f) {
                    why = "weight_sum";
                    return {};
                }
                // Keep the native floats exactly; never renormalize weights.
            } else {
                v.bone[0] = uint16_t(ni);
                v.weight[0] = 1;
            }
            m->vertices.push_back(v);
        }
        for (unsigned i = 0; i < ntris; ++i) {
            uint16_t ix[3]{};
            memcpy(ix, faces.data() + i * 32 + 26, 6);
            if (ix[0] >= count || ix[1] >= count || ix[2] >= count) {
                why = "face_index";
                return {};
            }
            mesh.tris.push_back({mesh.start + ix[0], mesh.start + ix[1], mesh.start + ix[2], ni});
        }
        m->triangles += ntris;
        m->meshes.push_back(std::move(mesh));
    }
    if (m->meshes.empty()) {
        why = "no_render_mesh";
        return {};
    }
    m->bytes = m->vertices.capacity() * sizeof(Vertex) + nodes.size() * (sizeof(uintptr_t) + sizeof(int) + 80);
    for (const auto& mesh : m->meshes)
        m->bytes += mesh.bind.capacity() * sizeof(T) + mesh.used.capacity() * sizeof(uint16_t) +
                    mesh.tris.capacity() * sizeof(kja_mesh::Triangle) + sizeof(Mesh);
    if (model_bytes() + m->bytes > MaxModelBytes) {
        why = "model_memory_cap";
        return {};
    }
    models.push_back(m);
    return m;
}
struct Component {
    uintptr_t gob = 0, model = 0, root = 0;
    std::shared_ptr<Model> asset;
    std::vector<T> ragFrame;
    std::vector<float> ragScale;
    V origin{};
    kja_mesh::Surface surface;
    uint32_t stamp = 0, attempt_frame = 0;
    uint64_t qpc = 0, agreement_log = 0;
    bool ready = false, announced = false;
    std::string failure;
};
struct Actor {
    uint32_t id = KJA_ITEM_NONE, generation = 0;
    uintptr_t cc = 0;
    uint64_t wanted = 0, first_requested = 0;
    Component parts[2];
};
inline Actor actors[MaxActors];
struct Receipt {
    uint32_t session = 0, epoch = 0, sequence = 0, target = 0, generation = 0, attacker = 0;
    uint64_t qpc = 0;
    Hit hit;
    std::string node, bone, model;
    kja_mesh_wire::Contact contact{};
}; // DISMLOC13P preserves this hit's blade geometry
inline Receipt receipts[KJA_CB_EVENTS];
inline void clear() {
    for (auto& a : actors) a = Actor{};
    models.clear();
    for (auto& r : receipts) r = Receipt{};
}
inline bool allowed() {
    return enabled && hits && native_ok && !suspended && GetCurrentThreadId() == thread;
}
inline void line(const char* result, const kja_cb_event& e, const Hit* hit = nullptr, const char* node = "-",
                 const char* bone = "-", const char* reason = "-") {
    const auto now = kja_cb::now();
    if (!diag || now < log_at) return;
    log_at = now + kja_cb::frequency() / 4;
    diag(
        "MESHCOLL01 hit v002 result=%s target=%08x seq=%u coarse=%llu confirmed=%llu misses=%llu fallback=%llu point=%.4f,%.4f,%.4f normal=%.4f,%.4f,%.4f node=%s bone=%s reason=%s",
        result, e.target, e.sequence, coarse, confirmed, missed, fallbacks, hit ? hit->point.x : e.point.x,
        hit ? hit->point.y : e.point.y, hit ? hit->point.z : e.point.z, hit ? hit->normal.x : 0,
        hit ? hit->normal.y : 0, hit ? hit->normal.z : 0, node, bone, reason);
}
inline void frame_impl(const kja_cb_k2& host) {
    ++serial;
    skinned_this_frame = 0;
    mesh_cadence.observe(kja_cb::now(), serial, kja_cb::frequency());
    if (!enabled || (!hits && !requested_stand && !requested_camera) || !native_ok) return;
    if (meshcollf && physical_hold && scope_area == host.area_id) {
        if (scope_epoch != host.host_epoch || !(host.flags & KJA_CB_ENABLED) || suspended) {
            for (auto& a : actors)
                if (!physical_id(a.id)) a = Actor{};
            for (auto& r : receipts) r = Receipt{};
            scope_epoch = host.host_epoch;
        }
        if (!(host.flags & KJA_CB_ENABLED) || suspended) return; // retain cache, never use paused skin for combat
    } else if (scope_epoch != host.host_epoch || scope_area != host.area_id || !(host.flags & KJA_CB_ENABLED) ||
               suspended) {
        clear();
        scope_epoch = host.host_epoch;
        scope_area = host.area_id;
        return;
    }
    const uint64_t now = kja_cb::now(), freq = kja_cb::frequency();
    for (auto& a : actors)
        if (a.id != KJA_ITEM_NONE) {
            bool current = false;
            for (unsigned i = 0; i < host.entity_count && i < KJA_CB_ENTITIES; ++i)
                if (host.entities[i].object_id == a.id) {
                    current = true;
                    a.generation = host.entities[i].generation;
                }
            if (!current || now < a.wanted ||
                (!(meshcollf && physical_hold && physical_id(a.id)) && now - a.wanted > 2 * freq)) {
                a = Actor{};
                continue;
            }
            const auto cc = client(a.id);
            if (!cc || cc != a.cc) {
                a = Actor{};
                continue;
            }
            for (unsigned i = 0; i < 2; ++i) {
                auto& c = a.parts[i];
                const uintptr_t g = gob(cc, i ? 0xfe : 0xff);
                const auto model = field<uintptr_t>(g, 0x84), root = field<uintptr_t>(g, 0x98);
                if (c.gob != g || c.model != model || c.root != root) {
                    c = Component{};
                    c.gob = g;
                    c.model = model;
                    c.root = root;
                    a.first_requested = now;
                }
            }
        }
    if (++cost_frames >= 600) {
        if (diag)
            diag(
                "MESHCOLL01 cost v001 frames=%u skin_frames=%llu skin_ms_per_frame=%.4f query_ms_per_frame=%.4f coarse=%llu confirmed=%llu misses=%llu fallback=%llu model_bytes=%u",
                cost_frames, skin_frames, double(skin_ticks) * 1000 / freq / cost_frames,
                double(query_ticks) * 1000 / freq / cost_frames, coarse, confirmed, missed, fallbacks,
                unsigned(model_bytes()));
        cost_frames = 0;
        skin_frames = skin_ticks = query_ticks = 0;
    }
}
inline void frame(const kja_cb_k2& host) {
    __try {
        frame_impl(host);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        clear();
        native_ok = false;
        if (diag) diag("MESHCOLL01 fallback v001 reason=native_frame_fault feature_disabled=1 route=today");
    }
}
inline bool visible(const std::vector<Node>& nodes, unsigned i) {
    for (int j = int(i); j >= 0; j = nodes[j].parent)
        if (field<uint8_t>(nodes[j].part, 0x2c) == 0) return false;
    return true;
}
inline bool capture_component(Actor& actor, Component& c, std::string& why) {
    c.ready = false;
    const auto g = c.gob, scene = field<uintptr_t>(g, 0x94);
    const uint32_t stamp = field<uint32_t>(scene, 0x50);
    if (!scene || field<uint32_t>(g, 0x1b8) != stamp) {
        why = "not_native_animated_frame";
        return false;
    }
    std::vector<Node> nodes;
    if (!tree(g, nodes)) {
        why = "tree";
        return false;
    }
    if (!c.asset) c.asset = load(g, nodes, why);
    if (!c.asset) return false;
    const auto& model = *c.asset;
    if (model.node_ids.size() != nodes.size()) {
        c.asset.reset();
        why = "tree_changed";
        return false;
    }
    unsigned actor_verts = unsigned(model.vertices.size()), actor_tris = model.triangles;
    for (const auto& other : actor.parts)
        if (&other != &c && other.asset) {
            actor_verts += unsigned(other.asset->vertices.size());
            actor_tris += other.asset->triangles;
        }
    if (actor_verts > MaxVerts || actor_tris > MaxTris) {
        why = "actor_geometry_cap";
        return false;
    }

    std::vector<T> pose;
    std::vector<T> full;
    std::vector<float> scales;
    float gq[4]{};
    V gp{};
    if (!read(g + 0xb0, gq, 16) || !read(g + 0xa4, &gp, 12)) {
        why = "gob_pose";
        return false;
    }
    const float gs = field<float>(g, 0x1e0);
    if (!std::isfinite(gs) || gs <= 0 || gs > 100) {
        why = "gob_scale";
        return false;
    }
    double gnorm = 0;
    for (float q : gq) gnorm += double(q) * q;
    if (!kja_mesh::finite(gp) || !std::isfinite(gnorm) || std::abs(gnorm - 1) > .02) {
        why = "gob_quaternion";
        return false;
    }
    const auto world = transform(gq, gp);
    double error = 0, axis_error = 0;
    unsigned worst_node = 0;
    for (unsigned i = 0; i < nodes.size(); ++i) {
        if (nodes[i].node != model.node_ids[i] || nodes[i].parent != model.parents[i] ||
            nodes[i].name != model.names[i]) {
            c.asset.reset();
            why = "tree_identity";
            return false;
        }
        kja_pose::PartTRS trs{};
        if (!read(nodes[i].part + 8, &trs, sizeof trs) || !kja_pose::unit_trs(trs) || trs.scale <= 0) {
            why = "native_local";
            return false;
        }
        const auto local = kja_pose::from_native(trs);
        const int parent = nodes[i].parent;
        // This unscaled preorder composition is EXACTLY BuildBoneTransforms.
        pose.push_back(parent < 0 ? local : kja_pose::mul(pose[parent], local));
        auto scaled = local;
        scaled.p = scaled.p * (parent < 0 ? gs : scales[parent]);
        full.push_back(kja_pose::mul(parent < 0 ? world : full[parent], scaled));
        scales.push_back((parent < 0 ? gs : scales[parent]) * trs.scale);
        // Independent native socket solver. It returns the actual world origin and rotation and includes Part/Gob
        // scales; compare every node/frame.
        V native_p{};
        float native_q[4]{};
        reinterpret_cast<void(__thiscall*)(uintptr_t, float*, float*)>(0x457510)(nodes[i].part, &native_p.x, native_q);
        const auto native_t = transform(native_q, native_p);
        const auto node_error = kja_pose::length(native_t.p - full[i].p);
        if (node_error > error) {
            error = node_error;
            worst_node = i;
        }
        for (unsigned axis = 0; axis < 3; ++axis) {
            kja_pose::V v{axis == 0 ? 1. : 0, axis == 1 ? 1. : 0, axis == 2 ? 1. : 0};
            axis_error =
                std::max(axis_error, kja_pose::length(kja_pose::rotate(native_t, v) - kja_pose::rotate(full[i], v)));
        }
    }
    if (!std::isfinite(error) || !std::isfinite(axis_error) || error > .002 || axis_error > .002) {
        // No surface bytes have been touched at this failure boundary.
        const auto now = kja_cb::now();
        if (diag && now >= c.agreement_log) {
            c.agreement_log = now + kja_cb::frequency();
            diag(
                "MESHCOLL01 agreement v002 target=%08x model=%s native_frame=%u last_pass_frame=%u max_origin_error_m=%.9g max_axis_error=%.9g limit_m=0.002 node=%s passed=0 last_pass_age_us=%llu failed_check=%s",
                actor.id, model.name.c_str(), stamp, c.stamp, error, axis_error, model.names[worst_node].c_str(),
                now >= c.qpc ? (now - c.qpc) * 1000000 / kja_cb::frequency() : 0,
                (!std::isfinite(error) || !std::isfinite(axis_error)) ? "nonfinite"
                : error > .002                                        ? "origin"
                                                                      : "axis");
        }
        why = "native_agreement";
        return false;
    }
    const auto preceding_triangles = c.surface.triangles;
    c.surface.vertices.resize(model.vertices.size());
    c.surface.triangles.clear();
    for (const auto& mesh : model.meshes) {
        // Native GPU/CPU palette is inv(mesh unscaled pose) * bone * bind. The draw's full mesh world transform then
        // applies its real scales.
        const auto inv = kja_pose::inverse(pose[mesh.node]);
        std::vector<T> palette(mesh.skin ? nodes.size() : 0);
        for (auto bone : mesh.used) palette[bone] = kja_pose::mul(pose[bone], mesh.bind[bone]);
        std::vector<uint8_t> dynamic_rows;
        if (mesh.dynamic) {
            const auto node = nodes[mesh.node].node;
            const auto mdl = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x452830)(field<uintptr_t>(node, 8));
            dynamic_rows.resize(mesh.count * mesh.stride);
            if (!mdl || !copy_buffer(field<unsigned>(mdl, 0xac), mesh.data, unsigned(dynamic_rows.size()),
                                     dynamic_rows.data())) {
                why = "native_dangly_positions";
                return false;
            }
        }
        for (unsigned i = mesh.start; i < mesh.start + mesh.count; ++i) {
            const auto& v = model.vertices[i];
            V p{};
            if (mesh.skin) {
                for (unsigned k = 0; k < 4; ++k)
                    if (v.weight[k] != 0) {
                        const auto bone = v.bone[k];
                        p = p + apply(palette[bone], v.position) * v.weight[k];
                    }
                p = apply(inv, p);
            } else {
                p = v.position;
                if (mesh.dynamic) memcpy(&p, dynamic_rows.data() + (i - mesh.start) * mesh.stride + mesh.pos, 12);
            }
            p = apply(full[mesh.node], p * scales[mesh.node]);
            if (!kja_mesh::finite(p)) {
                why = "skinned_vertex";
                return false;
            }
            c.surface.vertices[i] = p;
        }
        // Same global render gate as PartDanglyMesh::Render (004B0729).
        if (visible(nodes, mesh.node) && (!mesh.dynamic || field<int>(0x9f6530, 0) != 0))
            c.surface.triangles.insert(c.surface.triangles.end(), mesh.tris.begin(), mesh.tris.end());
    }
    bool same_topology = preceding_triangles.size() == c.surface.triangles.size();
    for (size_t i = 0; same_topology && i < preceding_triangles.size(); ++i) {
        const auto& a = preceding_triangles[i];
        const auto& b = c.surface.triangles[i];
        same_topology = a.a == b.a && a.b == b.b && a.c == b.c && a.node == b.node;
    }
    if (kja_mdrag13s1::rag01_enabled) {
        c.ragFrame = full;
        c.ragScale = scales;
    }
    c.origin = gp;
    if (same_topology)
        c.surface.refit();
    else
        c.surface.rebuild();
    c.stamp = stamp;
    c.qpc = kja_cb::now();
    c.ready = true;
    if (!c.announced && diag) {
        c.announced = true;
        diag("MESHCOLL01 model=%s verts=%u tris=%u nodes=%u target=%08x v001 loaded_mdl_mdx=1", model.name.c_str(),
             unsigned(model.vertices.size()), model.triangles, unsigned(nodes.size()), actor.id);
    }
    static uint64_t next_probe = 0;
    if (diag && c.qpc >= next_probe) {
        next_probe = c.qpc + kja_cb::frequency();
        diag(
            "MESHCOLL01 agreement v002 target=%08x model=%s native_frame=%u nodes=%u max_origin_error_m=%.9g max_axis_error=%.9g limit_m=0.002 passed=1",
            actor.id, model.name.c_str(), stamp, unsigned(nodes.size()), error, axis_error);
    }
    return true;
}
inline void capture_impl(uintptr_t g) {
    if (!enabled || (!hits && !requested_stand && !requested_camera) || !native_ok || suspended ||
        GetCurrentThreadId() != thread || !g)
        return;
    for (auto& a : actors)
        if (a.id != KJA_ITEM_NONE)
            for (auto& c : a.parts)
                if (c.gob == g) {
                    const auto scene = field<uintptr_t>(g, 0x94);
                    const auto attempt = field<uint32_t>(scene, 0x50);
                    if ((c.ready && c.stamp == attempt) || c.attempt_frame == attempt) return;
                    if (skinned_this_frame >= MaxActors * 2) return;
                    const uint64_t begin = kja_cb::now();
                    const bool had_good = c.ready;
                    std::string why;
                    c.attempt_frame = attempt;
                    const bool ok = capture_component(a, c, why);
                    // Keep the entire last PASSED pose, never the failed pose or a refreshed timestamp. Only native_agreement fails
                    // before surface mutation here.
                    const bool held = !ok && why == "native_agreement" &&
                                      kja_mc4::hold_agreement(had_good, c.qpc, kja_cb::now(), mesh_age_ticks());
                    if (held) c.ready = true;
                    c.failure = ok ? std::string{} : why;
                    ++skinned_this_frame;
                    ++skin_frames;
                    skin_ticks += kja_cb::now() - begin;
                    if (!ok) {
                        ++fallbacks;
                        static uint64_t next_capture_log = 0;
                        if (diag && begin >= next_capture_log) {
                            next_capture_log = begin + kja_cb::frequency();
                            diag(
                                "MESHCOLL01 capture v002 target=%08x result=%s reason=%s attempted_frame=%u last_pass_frame=%u last_pass_age_us=%llu agreement_hold_frames=%u",
                                a.id, held ? "retained_last_pass" : "refused", why.c_str(), attempt, c.stamp,
                                begin >= c.qpc ? (begin - c.qpc) * 1000000 / kja_cb::frequency() : 0,
                                mesh_policy.age_frames);
                        }
                    }
                    return;
                }
}
inline void capture(uintptr_t g) {
    __try {
        capture_impl(g);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        native_ok = false;
        if (diag) diag("MESHCOLL01 fallback v001 reason=native_capture_fault feature_disabled=1 route=today");
    }
}
inline Actor* acquire(const kja_cb_k2& host, const kja_cb_event& e) {
    bool current = false;
    for (unsigned i = 0; i < host.entity_count && i < KJA_CB_ENTITIES; ++i)
        if (host.entities[i].object_id == e.target && host.entities[i].generation == e.target_generation)
            current = true;
    if (!current) return nullptr;
    for (auto& a : actors)
        if (a.id == e.target) {
            bool same = a.generation == e.target_generation && client(a.id) == a.cc;
            for (unsigned i = 0; same && i < 2; ++i) {
                const auto& c = a.parts[i];
                const auto g = gob(a.cc, i ? 0xfe : 0xff);
                same = c.gob == g && c.model == field<uintptr_t>(g, 0x84) && c.root == field<uintptr_t>(g, 0x98);
            }
            if (same) {
                a.generation = e.target_generation;
                a.wanted = kja_cb::now();
                return &a;
            }
            a = Actor{};
        }
    for (auto& a : actors)
        if (a.id == KJA_ITEM_NONE) {
            a.id = e.target;
            a.generation = e.target_generation;
            a.cc = client(e.target);
            a.wanted = a.first_requested = kja_cb::now();
            for (unsigned i = 0; i < 2; ++i) {
                auto& c = a.parts[i];
                c.gob = gob(a.cc, i ? 0xfe : 0xff);
                c.model = field<uintptr_t>(c.gob, 0x84);
                c.root = field<uintptr_t>(c.gob, 0x98);
            }
            return &a;
        }
    return nullptr;
}
inline void bone_at(Hit& hit, const Model& model, const kja_mesh::Surface& s) {
    const auto& t = s.triangles[hit.triangle];
    const float bary[3] = {1 - hit.u - hit.v, hit.u, hit.v};
    const uint32_t ix[3] = {t.a, t.b, t.c};
    float sum[MaxNodes]{};
    for (unsigned i = 0; i < 3; ++i) {
        const auto& v = model.vertices[ix[i]];
        for (unsigned k = 0; k < 4; ++k) sum[v.bone[k]] += bary[i] * v.weight[k];
    }
    hit.bone = hit.node;
    float best = 0;
    for (unsigned i = 0; i < model.node_ids.size(); ++i)
        if (sum[i] > best) {
            best = sum[i];
            hit.bone = i;
        }
}
inline void (*rag01_contact)(uint32_t session, const kja_cb_event& hit,
                             const Actor& actor) = [](uint32_t session, const kja_cb_event& hit, const Actor& actor) {};
// One already-rendered native model is fitted on demand for a Classic throw kill.
inline bool classic_actor(uint32_t target, uint32_t generation, Actor& a) {
    if (!allowed()) return false;
    a.id = target;
    a.generation = generation;
    a.cc = client(target);
    if (!a.cc) return false;
    for (unsigned i = 0; i < 2; ++i) {
        auto& c = a.parts[i];
        c.gob = gob(a.cc, i ? 0xfe : 0xff);
        if (!c.gob) continue;
        c.model = field<uintptr_t>(c.gob, 0x84);
        c.root = field<uintptr_t>(c.gob, 0x98);
        std::string why;
        if (!c.model || !c.root || !capture_component(a, c, why)) return false;
    }
    return a.parts[0].ready;
}
inline int confirm_impl(uint32_t session, const kja_cb_k2& host, kja_cb_event& e, kja_cb::DamageRequest& req,
                        const kja_mesh_wire::Contact* throw_contact = nullptr, Actor* classic_pose = nullptr) {
    // Player hitboxes and non-blade attacks retain their existing authority.
    if (!allowed() || e.target == host.player_id || !(e.kind == KJA_CB_SABER || e.kind == KJA_CB_BLASTER)) return true;
    ++coarse;
    const auto begin = kja_cb::now();
    auto fallback = [&](const char* why) {
        ++fallbacks;
        line("fallback", e, nullptr, "-", "-", why);
        query_ticks += kja_cb::now() - begin;
        return true;
    };
    Actor* a = classic_pose ? classic_pose : acquire(host, e);
    if (!a) return fallback("actor_cap_or_identity");
    kja_mesh_wire::Contact c{};
    if (throw_contact)
        c = *throw_contact;
    else {
        if (!contact_map.open(true)) return fallback("metadata_mapping");
        if (!kja_mesh_wire::read(contact_map.data->contacts[(e.sequence - 1) % KJA_CB_EVENTS], c))
            return fallback("metadata_missing_or_stale");
    }
    if (c.session != session || c.epoch != e.host_epoch || c.sequence != e.sequence || c.target != e.target ||
        c.generation != e.target_generation || c.attacker != e.attacker || c.kind != e.kind || c.qpc != e.qpc ||
        c.reserved)
        return fallback("metadata_missing_or_stale");
    if ((e.kind == KJA_CB_SABER && c.shape != kja_mesh_wire::Blade) ||
        (e.kind == KJA_CB_BLASTER && c.shape != kja_mesh_wire::Segment))
        return fallback("metadata_shape");
    for (V p : {wire(c.a), wire(c.b), wire(c.c), wire(c.d)})
        if (!kja_mesh::finite(p)) return fallback("metadata_nonfinite");
    const auto now = kja_cb::now(), freq = kja_cb::frequency();
    unsigned verts = 0, tris = 0;
    Hit best;
    const Component* chosen = nullptr;
    for (const auto& part : a->parts) {
        if (!part.gob) continue;
        const uint64_t delta = part.qpc > e.qpc ? part.qpc - e.qpc : e.qpc - part.qpc;
        if (!part.ready || !part.asset) {
            if (part.failure.empty() && now >= a->first_requested && now - a->first_requested <= mesh_age_ticks()) {
                line("pending_native_draw", e);
                query_ticks += kja_cb::now() - begin;
                return 2;
            }
            return fallback(part.failure.empty() ? "hit_native_draw_age_frames" : part.failure.c_str());
        }
        if (now < part.qpc || now - part.qpc > mesh_age_ticks() || delta > mesh_age_ticks())
            return fallback("hit_pose_age_frames");
        if (part.model != field<uintptr_t>(part.gob, 0x84) || part.root != field<uintptr_t>(part.gob, 0x98) ||
            client(a->id) != a->cc)
            return fallback("native_identity_changed");
        verts += unsigned(part.surface.vertices.size());
        tris += unsigned(part.surface.triangles.size());
        if (verts > MaxVerts || tris > MaxTris) return fallback("actor_geometry_cap");
        auto h = c.shape == kja_mesh_wire::Blade ? kja_crsaber::blade_query(part.surface, wire(c.a), wire(c.b),
                                                                            wire(c.c), wire(c.d), kja_crsaber::radius_m)
                                                 : part.surface.segment_query(wire(c.a), wire(c.b));
        if (h.hit && (!best.hit || h.t < best.t)) {
            bone_at(h, *part.asset, part.surface);
            best = h;
            chosen = &part;
        }
    }
    query_ticks += kja_cb::now() - begin;
    if (!a->parts[0].gob) return fallback("no_body");
    if (!best.hit) {
        ++missed;
        line("triangle_miss", e);
        return false;
    }
    ++confirmed;
    const auto& m = *chosen->asset;
    e.point = req.point = vec(best.point);
    receipts[e.sequence % KJA_CB_EVENTS] = {session,
                                            e.host_epoch,
                                            e.sequence,
                                            e.target,
                                            e.target_generation,
                                            e.attacker,
                                            e.qpc,
                                            best,
                                            m.names[best.node],
                                            m.names[best.bone],
                                            m.name,
                                            c};
    if (kja_mdrag13s1::rag01_enabled && c.shape == kja_mesh_wire::Blade) rag01_contact(session, e, *a);
    line("triangle_hit", e, &best, m.names[best.node].c_str(), m.names[best.bone].c_str());
    return true;
}
inline int confirm(uint32_t s, const kja_cb_k2& host, kja_cb_event& e, kja_cb::DamageRequest& req) {
    __try {
        return confirm_impl(s, host, e, req);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        native_ok = false;
        if (diag) diag("MESHCOLL01 fallback v001 reason=native_query_fault feature_disabled=1 route=today");
        return 1;
    }
}
inline bool surface_receipt(uint32_t session, const kja_cut_event& cut, kja_mesh_contact::Surface& out) {
    if (!allowed()) return false;
    const auto& r = receipts[cut.hit_sequence % KJA_CB_EVENTS];
    if (r.session != session || r.epoch != cut.host_epoch || r.sequence != cut.hit_sequence || r.target != cut.target ||
        r.generation != cut.target_generation || r.attacker != cut.attacker || r.qpc != cut.qpc)
        return false;
    out = {};
    out.point = vec(r.hit.point);
    out.normal = vec(r.hit.normal);
    out.node = r.hit.node;
    out.bone = r.hit.bone;
    out.triangle = true;
    const auto& c = r.contact;
    out.blade = c.shape == kja_mesh_wire::Blade && c.kind == KJA_CB_SABER;
    if (out.blade) {
        out.old_a = {c.a.x, c.a.y, c.a.z};
        out.old_b = {c.b.x, c.b.y, c.b.z};
        out.blade_a = {c.c.x, c.c.y, c.c.z};
        out.blade_b = {c.d.x, c.d.y, c.d.z};
    }
    strcpy_s(out.model, r.model.c_str());
    strcpy_s(out.node_name, r.node.c_str());
    strcpy_s(out.bone_name, r.bone.c_str());
    return true;
}
inline bool confirm_throw(uint32_t s, const kja_cb_k2& host, kja_cb_event& e, kja_cb::DamageRequest& req,
                          const kja_mesh_wire::Contact& c, Actor* classic_pose = nullptr) {
    __try {
        if (confirm_impl(s, host, e, req, &c, classic_pose) != 1) return false;
        kja_cut_event key{};
        key.hit_sequence = e.sequence;
        key.host_epoch = e.host_epoch;
        key.target = e.target;
        key.target_generation = e.target_generation;
        key.attacker = e.attacker;
        key.qpc = e.qpc;
        kja_mesh_contact::Surface surface{};
        return surface_receipt(s, key, surface) && surface.triangle && surface.blade;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        native_ok = false;
        return false;
    }
}
// The same seqlock + full contact identity as confirm_impl. No triangle claim on a coarse fallback.
inline bool blade_receipt(uint32_t session, const kja_cut_event& cut, kja_mesh_contact::Surface& out) {
    if (!allowed() || !cut.hit_sequence || !contact_map.data) return false;
    kja_mesh_wire::Contact c{};
    if (!kja_mesh_wire::read(contact_map.data->contacts[(cut.hit_sequence - 1) % KJA_CB_EVENTS], c) ||
        c.session != session || c.epoch != cut.host_epoch || c.sequence != cut.hit_sequence || c.target != cut.target ||
        c.generation != cut.target_generation || c.attacker != cut.attacker || c.qpc != cut.qpc || c.reserved ||
        c.kind != KJA_CB_SABER || c.shape != kja_mesh_wire::Blade)
        return false;
    for (V p : {wire(c.a), wire(c.b), wire(c.c), wire(c.d)})
        if (!kja_mesh::finite(p)) return false;
    out = {};
    out.point = cut.point;
    out.blade = true;
    out.old_a = {c.a.x, c.a.y, c.a.z};
    out.old_b = {c.b.x, c.b.y, c.b.z};
    out.blade_a = {c.c.x, c.c.y, c.c.z};
    out.blade_b = {c.d.x, c.d.y, c.d.z};
    return true;
}
inline void refine(uint32_t session, const kja_cb_k2& host, kja_cb_event& e) {
    if (!allowed() || e.host_epoch != host.host_epoch ||
        (e.kind != KJA_CB_DISMEMBER && e.kind != kja_mesh_wire::CutQueryKind))
        return;
    // Both cut variants share this prefix and point offset. Preserve swing, blade, plane normal, limb, flags and the
    // unchanged lethal receipt gate.
    auto cut = kja_dism::decode(e);
    const auto& r = receipts[cut.hit_sequence % KJA_CB_EVENTS];
    if (r.session != session || r.epoch != cut.host_epoch || r.sequence != cut.hit_sequence || r.target != cut.target ||
        r.generation != cut.target_generation || r.attacker != cut.attacker || r.qpc != cut.qpc)
        return;
    cut.point = vec(r.hit.point);
    e = kja_dism::encode(cut);
}
inline void configure(const wchar_t* ini, DWORD game_thread, void (*log)(const char*, ...)) {
    kja_mesh_contact::read_cut = surface_receipt;
    kja_mesh_contact::read_blade = blade_receipt;
    diag = log;
    thread = game_thread;
    enabled = GetPrivateProfileIntW(L"kja", L"mesh_collision", 1, ini) != 0;
    hits = GetPrivateProfileIntW(L"kja", L"mesh_collision_hits", 1, ini) != 0;
    requested_stand = GetPrivateProfileIntW(L"kja", L"mesh_collision_stand", 1, ini) != 0;
    requested_camera = GetPrivateProfileIntW(L"kja", L"mesh_collision_camera", 1, ini) != 0;
    mesh_policy.age_frames =
        std::max(2u, std::min(8u, unsigned(GetPrivateProfileIntW(L"kja", L"meshcoll_age_frames", 4, ini))));
    mesh_policy.enter = std::max(1u, std::min(8u, unsigned(GetPrivateProfileIntW(L"kja", L"meshcoll_enter", 2, ini))));
    mesh_policy.leave = std::max(2u, std::min(8u, unsigned(GetPrivateProfileIntW(L"kja", L"meshcoll_leave", 3, ini))));
    // Root's SHA256 EXE gate has already succeeded. Qualify the additional APIs too; these are reads/calls only, no new
    // detours are installed.
    native_ok = memcmp(reinterpret_cast<void*>(0x432ee0), "\x55\x8b\xec\x8b\x45\x14\x50\x8b", 8) == 0 &&
                memcmp(reinterpret_cast<void*>(0x432f10), "\x55\x8b\xec\x8b\x45\x08\x50\x8b", 8) == 0 &&
                memcmp(reinterpret_cast<void*>(0x457510), "\x55\x8b\xec\x81\xec\x30\x01\x00\x00", 9) == 0;
    if (enabled && hits && native_ok) contact_map.open(true);
    if (diag)
        diag(
            "MESHCOLL01 hits_config v001 enabled=%d hits=%d stand_requested=%d camera_requested=%d native_ok=%d actor_cap=%u verts_cap=%u tris_cap=%u models_cap=%u model_bytes_cap=%u pose_age_rule=meshcoll_age_frames fallback=today",
            int(enabled), int(hits), int(requested_stand), int(requested_camera), int(native_ok), MaxActors, MaxVerts,
            MaxTris, MaxModels, unsigned(MaxModelBytes));
}
}
