// Pointer-free transaction data and optional exact-retail x86 backend. Candidate, default unintegrated. Native live
// qualification remains mandatory. No engine pointer is kept in a Snapshot, Plan, Permit or backend member.
// Engine-owned tracked texture references are NOT bridge pointer caches.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace kja_dism_texture {
constexpr uint32_t no_parent = 0xffffffffu;
constexpr size_t max_nodes = 512;
enum class Kind : uint32_t { creature, visual };
struct Owner {
    uint32_t id = 0;
    Kind kind = Kind::creature;
};
inline bool operator==(Owner a, Owner b) {
    return a.id == b.id && a.kind == b.kind;
}
struct Binding {
    // 0: absent, 1: engine NULL sentinel, 2: resolved basic texture.
    uint32_t state = 0;
    std::string logical, image;
    std::vector<uint32_t> palette;
    bool environment = false;
};
inline bool operator==(const Binding& a, const Binding& b) {
    return a.state == b.state && a.logical == b.logical && a.image == b.image && a.palette == b.palette &&
           a.environment == b.environment;
}
struct Node {
    std::string name;
    uint32_t parent = no_parent, sibling = 0, type = 1;
    // IDs are bounded preorder indices in this call's tree, never addresses.
    std::array<Binding, 7> bindings{};
    // Blend arrays + decal/renderbmlmtype/wateralpha. A mismatch is refused; copying a material blob would corrupt its
    // owned arrays/reference registry.
    std::vector<uint32_t> material_state;
    bool mesh() const { return (type & 0x20u) != 0; }
};
struct Snapshot {
    Owner owner;
    std::string model;
    std::vector<Node> nodes;
    Binding environment;
};
struct Match {
    uint32_t source = 0, destination = 0;
};
using Plan = std::vector<Match>;
// Explicit, fingerprint-qualified, full destination keys. Never exempt a prefix such as "kja_cap" alone. Caps must be
// mesh leaves and cannot replace any source node. The caller validates source and asset MDL/MDX fingerprints.
using Caps = std::vector<std::string>;
enum class Code : uint32_t {
    ok,
    context,
    snapshot,
    malformed_tree,
    cap_manifest,
    missing_node,
    unexpected_node,
    type_mismatch,
    material_mismatch,
    apply,
    verify,
    fault
};
struct Failure {
    Code code = Code::ok;
    uint32_t owner = 0, node = no_parent;
    bool keep_cut = true; // An accepted lethal cut receipt must never be replayed.
};
inline const char* reason(Code c) {
    switch (c) {
        case Code::ok: return "ok";
        case Code::context: return "context_changed_or_not_hidden";
        case Code::snapshot: return "binding_snapshot_failed";
        case Code::malformed_tree: return "malformed_tree";
        case Code::cap_manifest: return "unqualified_cap";
        case Code::missing_node: return "missing_source_node";
        case Code::unexpected_node: return "unexpected_destination_node";
        case Code::type_mismatch: return "node_type_mismatch";
        case Code::material_mismatch: return "material_state_mismatch";
        case Code::apply: return "native_binding_copy_failed";
        case Code::verify: return "binding_readback_mismatch";
        default: return "texture_copy_fault";
    }
}
inline bool fail(Failure& f, Code c, uint32_t owner, uint32_t node = no_parent) {
    f = {c, owner, node, true};
    return false;
}
inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c + ('a' - 'A'));
    return s;
}
inline bool node_name(const std::string& s) {
    if (s.empty() || s.size() > 64) return false;
    for (char c : lower(s))
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')) return false;
    return true;
}
inline bool keys(const Snapshot& s, std::vector<std::string>& out, Failure& f) {
    out.clear();
    if (s.nodes.empty() || s.nodes.size() > max_nodes) return fail(f, Code::malformed_tree, s.owner.id);
    std::vector<uint32_t> children(s.nodes.size(), 0), depth(s.nodes.size(), 0);
    for (uint32_t i = 0; i < s.nodes.size(); ++i) {
        const auto& n = s.nodes[i];
        if (!node_name(n.name) || (i == 0 ? n.parent != no_parent || n.sibling != 0 : n.parent >= i))
            return fail(f, Code::malformed_tree, s.owner.id, i);
        if (i == 0)
            out.push_back("$"); // Only the fingerprint-qualified root is renamed.
        else {
            if (n.sibling != children[n.parent]++ || (depth[i] = depth[n.parent] + 1) > 128)
                return fail(f, Code::malformed_tree, s.owner.id, i);
            out.push_back(out[n.parent] + "/" + lower(n.name) + "[" + std::to_string(n.sibling) + "]");
        }
    }
    return true;
}
// Match by name within the already-matched parent. A physical sibling index participates only when siblings repeat a
// name. Unique-name reorderings from an exporter do not change identity; duplicate reordering stays fail-closed.
inline std::vector<std::string> identity_keys(const Snapshot& s) {
    std::map<std::pair<uint32_t, std::string>, uint32_t> counts;
    for (const auto& n : s.nodes) ++counts[{n.parent, lower(n.name)}];
    std::vector<std::string> out;
    for (const auto& n : s.nodes) {
        if (n.parent == no_parent) {
            out.push_back("$");
            continue;
        }
        const auto name = lower(n.name);
        out.push_back(out[n.parent] + "/" + name +
                      (counts[{n.parent, name}] > 1 ? "[" + std::to_string(n.sibling) + "]" : ""));
    }
    return out;
}
inline bool plan(const Snapshot& src, const Snapshot& dst, const Caps& caps, Plan& out, Failure& f) {
    out.clear();
    std::vector<std::string> sk, dk;
    if (!keys(src, sk, f) || !keys(dst, dk, f)) return false;
    const auto si = identity_keys(src), di = identity_keys(dst);
    std::map<std::string, uint32_t> source, destination, full_destination;
    for (uint32_t i = 0; i < si.size(); ++i) source.emplace(si[i], i);
    for (uint32_t i = 0; i < di.size(); ++i) {
        destination.emplace(di[i], i);
        full_destination.emplace(dk[i], i);
    }
    std::set<std::string> exempt;
    for (const auto& cap : caps) {
        auto it = full_destination.find(cap);
        if (!exempt.insert(cap).second || it == full_destination.end() || it->second == 0 ||
            source.count(di[it->second]) || !dst.nodes[it->second].mesh())
            return fail(f, Code::cap_manifest, dst.owner.id);
        for (const auto& n : dst.nodes)
            if (n.parent == it->second) return fail(f, Code::cap_manifest, dst.owner.id, it->second);
    }
    Plan candidate;
    for (uint32_t i = 0; i < src.nodes.size(); ++i) {
        auto it = destination.find(si[i]);
        if (it == destination.end()) return fail(f, Code::missing_node, dst.owner.id, i);
        const auto& a = src.nodes[i];
        const auto& b = dst.nodes[it->second];
        if (a.type != b.type) return fail(f, Code::type_mismatch, dst.owner.id, it->second);
        if (a.mesh()) {
            if (a.material_state != b.material_state) return fail(f, Code::material_mismatch, dst.owner.id, it->second);
            candidate.push_back({i, it->second});
        }
    }
    for (uint32_t i = 0; i < dk.size(); ++i)
        if (!source.count(di[i]) && !exempt.count(dk[i])) return fail(f, Code::unexpected_node, dst.owner.id, i);
    out.swap(candidate);
    return true;
}
inline bool same_tree(const Snapshot& a, const Snapshot& b) {
    if (!(a.owner == b.owner) || a.model != b.model || a.nodes.size() != b.nodes.size()) return false;
    for (size_t i = 0; i < a.nodes.size(); ++i) {
        const auto& x = a.nodes[i];
        const auto& y = b.nodes[i];
        if (lower(x.name) != lower(y.name) || x.parent != y.parent || x.sibling != y.sibling || x.type != y.type ||
            x.material_state != y.material_state)
            return false;
    }
    return true;
}
inline bool same_bindings(const Snapshot& a, const Snapshot& b) {
    if (!same_tree(a, b) || !(a.environment == b.environment)) return false;
    for (size_t i = 0; i < a.nodes.size(); ++i)
        if (a.nodes[i].mesh() && a.nodes[i].bindings != b.nodes[i].bindings) return false;
    return true;
}
inline bool copied(const Snapshot& src, const Snapshot& before, const Snapshot& after, const Plan& p) {
    if (!same_tree(before, after) || !(src.environment == after.environment)) return false;
    std::set<uint32_t> matched;
    for (const auto& m : p) {
        if (src.nodes[m.source].bindings != after.nodes[m.destination].bindings) return false;
        matched.insert(m.destination);
    }
    for (uint32_t i = 0; i < before.nodes.size(); ++i)
        if (!matched.count(i) && before.nodes[i].bindings != after.nodes[i].bindings) return false;
    return true;
}

// Backend contract: all methods resolve IDs in this call; snapshot never exports a pointer. ready checks exact-EXE,
// game thread, caller identity and hidden destinations. refuse hides both visuals and records the failure. It must be
// noexcept and must attempt each hide independently. A partial write is never published. Use copy_pair_logged so every
// refusal is logged.
template <class Backend>
bool copy_pair(Backend& b, Owner source, Owner body, Owner part, const Caps& body_caps, const Caps& part_caps,
               Failure& f) {
    f = {};
    auto refused = [&]() {
        b.refuse(body, part, f);
        return false;
    };
    try {
        if (!source.id || !body.id || !part.id || source == body || source == part || body == part ||
            source.kind != Kind::creature || body.kind != Kind::visual || part.kind != Kind::visual ||
            !b.ready(source, body, part)) {
            fail(f, Code::context, body.id);
            return refused();
        }
        Snapshot s, d, l;
        if (!b.snapshot(source, s) || !b.snapshot(body, d) || !b.snapshot(part, l) || !(s.owner == source) ||
            !(d.owner == body) || !(l.owner == part)) {
            fail(f, Code::snapshot, body.id);
            return refused();
        }
        Plan bp, lp;
        if (!plan(s, d, body_caps, bp, f) || !plan(s, l, part_caps, lp, f)) return refused();
        // Both complete plans are proven before the first binding mutation.
        for (const auto& target : {body, part}) {
            if (!b.ready(source, body, part) || !b.environment(source, target)) {
                fail(f, Code::apply, target.id);
                return refused();
            }
            const auto& p = target == body ? bp : lp;
            for (const auto& m : p) {
                if (!b.ready(source, body, part) || !b.mesh(source, m.source, target, m.destination)) {
                    fail(f, Code::apply, target.id, m.destination);
                    return refused();
                }
            }
            if (!b.dirty(target)) {
                fail(f, Code::apply, target.id);
                return refused();
            }
        }
        Snapshot s2, d2, l2;
        if (!b.ready(source, body, part) || !b.snapshot(source, s2) || !b.snapshot(body, d2) || !b.snapshot(part, l2) ||
            !same_bindings(s, s2) || !copied(s, d, d2, bp) || !copied(s, l, l2, lp)) {
            fail(f, Code::verify, body.id);
            return refused();
        }
        return true; // Still hidden. DISM02b may hide the source and publish now.
    } catch (...) {
        fail(f, Code::fault, body.id);
        return refused();
    }
}
template <class Backend, class Log>
bool copy_pair_logged(Backend& b, Owner source, Owner body, Owner part, const Caps& body_caps, const Caps& part_caps,
                      Failure& f, Log&& log) {
    const bool ok = copy_pair(b, source, body, part, body_caps, part_caps, f);
    if (!ok) log(reason(f.code), f.owner, f.node);
    return ok;
}
} // namespace kja_dism_texture

// Opt-in only. Define KJA_DISM03C_NATIVE_X86 before including this header in the exact-retail Win32 bridge, never in
// portable builds. No hooks added.
#if defined(KJA_DISM03C_NATIVE_X86)
#if !defined(_WIN32) || !defined(_M_IX86)
#error DISM03c native backend requires MSVC Win32 x86.
#endif
#include <windows.h>
#include <cstring>
namespace kja_dism_texture {
namespace native {
template <class T> inline T& at(uintptr_t p, size_t off = 0) {
    return *reinterpret_cast<T*>(p + off);
}
template <class F> inline F vf(uintptr_t p, size_t off) {
    return reinterpret_cast<F>(at<uintptr_t>(at<uintptr_t>(p), off));
}
inline uintptr_t gob(Owner owner) {
    const auto app = at<uintptr_t>(0xa1b4a4);
    const auto client = app ? at<uintptr_t>(app, 4) : 0;
    if (!client) return 0;
    const auto id = owner.kind == Kind::creature ? owner.id | 0x80000000u : owner.id;
    const auto object = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x73f4d0)(client, id);
    if (!object || (owner.kind == Kind::visual && at<uintptr_t>(object) != 0x9a907c)) return 0;
    return vf<uintptr_t(__thiscall*)(uintptr_t, uint32_t, int)>(object, 0x98)(object, 0xff, 1);
}
inline bool text(uintptr_t p, size_t capacity, std::string& result) {
    if (!p) return false;
    const auto s = reinterpret_cast<const char*>(p);
    const auto n = strnlen(s, capacity);
    if (n == capacity) return false;
    result.assign(s, n);
    result = lower(result);
    return true;
}
inline uintptr_t resolved(uintptr_t ref) {
    return ref ? vf<uintptr_t(__thiscall*)(uintptr_t)>(ref, 8)(ref) : 0;
}
inline bool binding(uintptr_t ref, Binding& out) {
    out = {};
    if (!ref) return true;
    const auto end = resolved(ref);
    if (!end) return false;
    const auto basic = vf<uintptr_t(__thiscall*)(uintptr_t)>(end, 4)(end);
    if (!basic) {
        if (end != at<uintptr_t>(0xa1bc44)) return false;
        out.state = 1;
        return true;
    }
    out.state = 2;
    if (!text(basic + 0x7c, 32, out.logical) || !text(basic + 0x9c, 32, out.image)) return false;
    const auto count = at<uint16_t>(basic, 0xd0);
    const auto palette = at<uintptr_t>(basic, 0x3c);
    if (count > 256 || (count && !palette)) return false;
    for (uint32_t i = 0; i < count; ++i) out.palette.push_back(at<uint32_t>(palette, i * 4));
    out.environment = vf<unsigned char(__thiscall*)(uintptr_t)>(ref, 0x2c)(ref) != 0;
    return true;
}
inline bool material(uintptr_t p, Node& n) {
    const auto m = at<uintptr_t>(p, 0x44);
    if (!m) return false;
    for (size_t i = 0; i < 7; ++i)
        if (!binding(at<uintptr_t>(m, i * 4), n.bindings[i])) return false;
    for (size_t off : {size_t(0x28), size_t(0x34)}) {
        const auto data = at<uintptr_t>(m, off);
        const auto count = at<uint32_t>(m, off + 4);
        if (count > 16 || (count && !data)) return false;
        n.material_state.push_back(count);
        for (uint32_t i = 0; i < count; ++i) n.material_state.push_back(at<uint32_t>(data, i * 4));
    }
    n.material_state.push_back(at<uint8_t>(m, 0x40));
    n.material_state.push_back(at<uint32_t>(m, 0x44));
    n.material_state.push_back(at<uint32_t>(m, 0x48));
    return true;
}
// Raw Parts exist only in this synchronous walk/copy stack. No cached lookup.
inline bool walk(uintptr_t g, uintptr_t p, uint32_t parent, uint32_t sibling, Snapshot& out,
                 std::vector<uintptr_t>& parts, std::set<uintptr_t>& seen) {
    if (!p || out.nodes.size() >= max_nodes || !seen.insert(p).second || at<uintptr_t>(p, 0x40) != g) return false;
    const auto node = at<uintptr_t>(p, 4);
    if (!node) return false;
    Node n;
    n.parent = parent;
    n.sibling = sibling;
    n.type = at<uint16_t>(node);
    const auto name = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x44b350)(node);
    if (!text(name, 65, n.name) || !node_name(n.name)) return false;
    const auto mesh = vf<uintptr_t(__thiscall*)(uintptr_t)>(p, 0x2c)(p);
    if (bool(mesh) != n.mesh() || (mesh && !material(p, n))) return false;
    // This transaction owns mesh bindings only. Do not silently leave an emitter material or a separate referenced Gob
    // with a default texture.
    if ((!mesh && at<uintptr_t>(p, 0x44)) || n.type == 0x11) return false;
    const auto index = uint32_t(out.nodes.size());
    out.nodes.push_back(n);
    parts.push_back(p);
    const auto children = at<uintptr_t>(p, 0x30);
    const auto count = at<uint32_t>(p, 0x34);
    if (count > max_nodes || (count && !children)) return false;
    for (uint32_t i = 0; i < count; ++i) {
        const auto child = at<uintptr_t>(children, i * 4);
        if (!child || at<uintptr_t>(child, 0x3c) != p || !walk(g, child, index, i, out, parts, seen)) return false;
    }
    return true;
}
inline bool read(Owner owner, Snapshot& out, std::vector<uintptr_t>& parts) {
    out = {};
    out.owner = owner;
    parts.clear();
    const auto g = gob(owner);
    const auto mdl = g ? at<uintptr_t>(g, 0x84) : 0;
    if (!mdl || !text(mdl + 8, 33, out.model) || !binding(at<uintptr_t>(g, 0x1d4), out.environment)) return false;
    // 00462320 also supports auxiliary _x/_z Part trees. This bounded body
    // transaction must refuse those until each tree has a qualified mapping.
    if (at<uintptr_t>(g, 0x9c) || at<uintptr_t>(g, 0xa0)) return false;
    std::set<uintptr_t> seen;
    return walk(g, at<uintptr_t>(g, 0x98), no_parent, 0, out, parts, seen);
}
inline bool copy_slot(uintptr_t from, uintptr_t to) {
    const auto src = at<uintptr_t>(from), old = at<uintptr_t>(to);
    const auto end = resolved(src);
    if (src && !end) return false;
    if (src && resolved(old) == end) return true;
    // Exact native ABI checked against installed PE. A new wrapper refers to the already-resolved Basic/sentinel,
    // preserving palette/TXI/controllers. Never use GetTextureName alone: +7c is logical, +9c is the actual image.
    const auto fresh =
        end ? reinterpret_cast<uintptr_t(__cdecl*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)>(0x427520)(
                  0, end, 0, 0, 0)
            : 0;
    if (end && !fresh) return false;
    reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uintptr_t)>(0x4741e0)(to, fresh);
    reinterpret_cast<void(__cdecl*)(uintptr_t)>(0x4276a0)(old);
    return at<uintptr_t>(to) == fresh && (!fresh || resolved(fresh) == end);
}
// Permit is supplied only after DISM02b current(identity), resource hashes and exact-EXE gate succeeded, in the same
// game-thread attach call. Do not retain this backend or any snapshot between calls; re-run on replacement/rebuild.
struct Permit {
    bool exact_exe = false, current_identity = false;
    uint32_t game_thread = 0;
};
struct Backend {
    Permit permit;
    Failure last_failure{}; // IDs/reason only; caller must log reason + owner/node.
    bool faulted = false;   // Caller propagates this to DISM02b's feature fault latch.
    bool permitted() const noexcept {
        return permit.exact_exe && permit.current_identity && GetCurrentThreadId() == permit.game_thread;
    }
    bool ready_impl(Owner source, Owner body, Owner part) {
        if (!permitted() || faulted) return false;
        const auto s = gob(source), b = gob(body), p = gob(part);
        return s && b && p && s != b && s != p && b != p && !at<uint8_t>(b, 0x192) && !at<uint8_t>(p, 0x192);
    }
    bool ready(Owner s, Owner b, Owner p) {
        __try {
            return ready_impl(s, b, p);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
            return false;
        }
    }
    bool snapshot_impl(Owner o, Snapshot& s) {
        std::vector<uintptr_t> parts;
        return read(o, s, parts);
    }
    bool snapshot(Owner o, Snapshot& s) {
        __try {
            return snapshot_impl(o, s);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
            return false;
        }
    }
    bool environment_impl(Owner from, Owner to) {
        const auto s = gob(from), d = gob(to);
        return s && d && s != d && copy_slot(s + 0x1d4, d + 0x1d4);
    }
    bool environment(Owner s, Owner d) {
        __try {
            return environment_impl(s, d);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
            return false;
        }
    }
    bool mesh_impl(Owner from, uint32_t si, Owner to, uint32_t di) {
        Snapshot s, d;
        std::vector<uintptr_t> sp, dp;
        if (!read(from, s, sp) || !read(to, d, dp) || si >= sp.size() || di >= dp.size() || !s.nodes[si].mesh() ||
            !d.nodes[di].mesh())
            return false;
        const auto sm = at<uintptr_t>(sp[si], 0x44), dm = at<uintptr_t>(dp[di], 0x44);
        if (!sm || !dm || sm == dm) return false;
        for (size_t slot = 0; slot < 7; ++slot)
            if (!copy_slot(sm + slot * 4, dm + slot * 4)) return false;
        return true;
    }
    bool mesh(Owner s, uint32_t si, Owner d, uint32_t di) {
        __try {
            return mesh_impl(s, si, d, di);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
            return false;
        }
    }
    bool dirty_impl(Owner o) {
        const auto g = gob(o);
        if (!g) return false;
        reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x461ed0)(g);
        return true;
    }
    bool dirty(Owner o) {
        __try {
            return dirty_impl(o);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
            return false;
        }
    }
    void hide(Owner o) noexcept {
        if (!permitted() || o.kind != Kind::visual) return;
        __try {
            const auto g = gob(o);
            if (g) at<uint8_t>(g, 0x192) = 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
        }
    }
    void refuse(Owner b, Owner p, const Failure& f) noexcept {
        last_failure = f;
        hide(b);
        hide(p);
    }
};
}
} // namespace kja_dism_texture::native
#endif
