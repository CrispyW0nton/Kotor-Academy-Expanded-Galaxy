//  - plan2: the same lineage rules as plan, but it names the first failing term (source_model, node_map_index,
//    duplicate_source_name, unmapped_node, cap_has_children, node_type, material_state), the destination/source node
//    and both material_state vectors, and it collects every material_state mismatch instead of stopping at the first.
//  - route "noop" (Options::noop, [kja] dismember_tex_noop=1): when the lineage holds and only material_state differs,
//    accept with ZERO writes iff every mapped mesh's live 7 bindings and the environment binding already equal the
//    visual's own.
//  - route "pristine": every live binding must equal the visual's pristine binding or be a known texture variant of it
//    (same logical name, environment flag, image differing only in its trailing variation digits); only the variant
//    slots are written, then the full readback proof.
//  - every outcome fills Detail for the DISMTEX13M log line.
// DISMTEX: resolved instance bindings, before DISM04 hide/publication. No hooks. Native ownership/ABI: DISM03c
// re/{00427520,004741e0,004276a0}_v013.c.
#pragma once
#define KJA_DISM03C_NATIVE_X86
#include "dism_texture_DISM03c_v001.h"
#undef KJA_DISM03C_NATIVE_X86
#include <cstdio>
namespace kja_dismtex {
using kja_dism_texture::Snapshot;
using kja_dism_texture::Owner;
using kja_dism_texture::Kind;
using kja_dism_texture::Plan;
namespace tex = kja_dism_texture;
namespace raw = kja_dism_texture::native;
struct Stamp {
    uintptr_t gob = 0, model = 0, root = 0;
}; // compare-only; always resolve ID before reads
struct Proof {
    bool ready = false, own355 = false; // own355: the part shows its own textures, nothing to verify
    Snapshot body, part;
    Stamp body_stamp, part_stamp;
    std::string model, textures, variation;
};
// Same exact-hash-qualified alias/DFS lineage as DISM04::transfer. Unlike the old full-mirror DISM03c planner, a
// subtree patch may contain only a subset. No new cap permission: unmatched nodes still need DISM04's kja_cap leaf
// rule, AND the caller's existing source + complete asset MDL/MDX fingerprint checks.
inline bool plan(const Snapshot& s, const Snapshot& d, const kja_dism4::Profile& p, Plan& result) {
    result.clear();
    if (s.nodes.empty() || d.nodes.empty() || s.model != p.model) return false;
    std::map<std::string, uint32_t> by;
    if (p.node_map.empty()) {
        for (uint32_t i = 0; i < s.nodes.size(); ++i)
            if (!by.emplace(s.nodes[i].name, i).second) return false;
    } else
        for (const auto& alias : p.node_map) {
            if (alias.second >= s.nodes.size()) return false;
            by.emplace(alias.first, alias.second);
        }
    for (uint32_t i = 0; i < d.nodes.size(); ++i) {
        const auto& n = d.nodes[i];
        auto it = by.find(n.name);
        if (i && it == by.end()) {
            if (n.name.rfind("kja_cap", 0) != 0 || !n.mesh()) return false;
            for (const auto& child : d.nodes)
                if (child.parent == i) return false;
            continue; // readback below proves every authored cap binding unchanged
        }
        const uint32_t source = i ? it->second : 0;
        const auto& a = s.nodes[source];
        if (a.type != n.type) return false;
        if (a.mesh()) {
            if (a.material_state != n.material_state) return false;
            result.push_back({source, i});
        }
    }
    return true;
}
struct BindingDifference {
    unsigned unequal = 0, logical = 0, image = 0, palette = 0, environment = 0;
    std::array<std::array<unsigned, 3>, 3> states{};
    std::array<char, 65> first_node{};
    std::array<char, 96> source_binding{}, destination_binding{};
};
using BindingDifferences = std::array<BindingDifference, 8>; // slots 0..6, then Gob environment
struct Detail {
    const char* role = "-";
    const char* term = "ok";
    const char* route = "copy";
    std::string node, source_node;
    std::vector<uint32_t> src_state, dst_state;
    unsigned mismatched = 0, pairs = 0, variant_slots = 0, unequal_slots = 0;
    bool bindings_equal = false;
    BindingDifferences body_bindings, part_bindings;
};
struct Options {
    bool noop = true, pristine = false, binding_detail = false;
};
inline bool plan2(const Snapshot& s, const Snapshot& d, const kja_dism4::Profile& p, Plan& result, Plan& mismatched,
                  Detail& f) {
    result.clear();
    mismatched.clear();
    auto no = [&](const char* term, const std::string& node) {
        f.term = term;
        f.node = node;
        return false;
    };
    if (s.nodes.empty() || d.nodes.empty()) return no("empty_tree", "-");
    if (s.model != p.model) return no("source_model", s.model);
    std::map<std::string, uint32_t> by;
    if (p.node_map.empty()) {
        for (uint32_t i = 0; i < s.nodes.size(); ++i)
            if (!by.emplace(s.nodes[i].name, i).second) return no("duplicate_source_name", s.nodes[i].name);
    } else
        for (const auto& alias : p.node_map) {
            if (alias.second >= s.nodes.size()) return no("node_map_index", alias.first);
            by.emplace(alias.first, alias.second);
        }
    for (uint32_t i = 0; i < d.nodes.size(); ++i) {
        const auto& n = d.nodes[i];
        auto it = by.find(n.name);
        if (i && it == by.end()) {
            if (n.name.rfind("kja_cap", 0) != 0 || !n.mesh()) return no("unmapped_node", n.name);
            for (const auto& child : d.nodes)
                if (child.parent == i) return no("cap_has_children", n.name);
            continue;
        }
        const uint32_t source = i ? it->second : 0;
        const auto& a = s.nodes[source];
        if (a.type != n.type) {
            f.source_node = a.name;
            f.src_state = {a.type};
            f.dst_state = {n.type};
            return no("node_type", n.name);
        }
        if (a.mesh()) {
            result.push_back({source, i});
            if (a.material_state != n.material_state &&
                p.part.name.rfind("kja_d2", 0) != 0) { // Live fades do not stop a generated part
                if (!f.mismatched) {
                    f.node = n.name;
                    f.source_node = a.name;
                    f.src_state = a.material_state;
                    f.dst_state = n.material_state;
                }
                ++f.mismatched;
                mismatched.push_back({source, i});
            }
        }
    }
    f.pairs = unsigned(result.size());
    if (f.mismatched) {
        f.term = "material_state";
        return false;
    }
    return true;
}
// Same image family: identical up to the trailing variation digits (n_sithassn01 / n_sithassn02); never a prefix-only
// match.
inline bool digits_variant(const std::string& a, const std::string& b) {
    if (a == b) return true;
    size_t i = a.size(), j = b.size();
    while (i && a[i - 1] >= '0' && a[i - 1] <= '9') --i;
    while (j && b[j - 1] >= '0' && b[j - 1] <= '9') --j;
    return i == j && i > 0 && i < a.size() && j < b.size() && a.compare(0, i, b, 0, j) == 0;
}
inline bool known_variant(const tex::Binding& live, const tex::Binding& pristine) {
    return live == pristine || (live.state == 2 && pristine.state == 2 && live.logical == pristine.logical &&
                                live.environment == pristine.environment && digits_variant(live.image, pristine.image));
}
// Keep texture names single-token and bounded in the host log.
inline void binding_name(const std::string& name, char (&text)[32]) {
    if (name.empty()) {
        text[0] = '-';
        return;
    }
    for (size_t i = 0; i < name.size() && i + 1 < sizeof(text); ++i) {
        const char c = name[i];
        text[i] = ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.') ? c : '?';
    }
}
inline void binding_text(const tex::Binding& binding, std::array<char, 96>& text) {
    char logical[32]{}, image[32]{};
    binding_name(binding.logical, logical);
    binding_name(binding.image, image);
    std::snprintf(text.data(), text.size(), "%u/%s/%s/%u/%u", binding.state, logical, image,
                  unsigned(binding.environment), unsigned(binding.palette.size()));
}
inline void record_difference(BindingDifference& slot, const std::string& node, const tex::Binding& source,
                              const tex::Binding& destination) {
    if (!slot.unequal) {
        std::snprintf(slot.first_node.data(), slot.first_node.size(), "%s", node.c_str());
        binding_text(source, slot.source_binding);
        binding_text(destination, slot.destination_binding);
    }
    ++slot.unequal;
    // A successful native snapshot admits only absent, NULL sentinel or Basic.
    if (source.state < 3 && destination.state < 3) ++slot.states[source.state][destination.state];
    slot.logical += source.logical != destination.logical;
    slot.image += source.image != destination.image;
    slot.palette += source.palette != destination.palette;
    slot.environment += source.environment != destination.environment;
}
// Seven material slots per mapped mesh and one Gob environment slot per visual.
inline bool bindings_equal(const Snapshot& s, const Snapshot& d, const Plan& p, unsigned& unequal,
                           BindingDifferences* differences = nullptr) {
    unequal = 0;
    if (differences) *differences = {};
    for (const auto& m : p) {
        const auto& src = s.nodes[m.source];
        const auto& dst = d.nodes[m.destination];
        for (size_t slot = 0; slot < src.bindings.size(); ++slot) {
            if (src.bindings[slot] == dst.bindings[slot]) continue;
            ++unequal;
            if (differences) record_difference((*differences)[slot], dst.name, src.bindings[slot], dst.bindings[slot]);
        }
    }
    if (!(s.environment == d.environment)) {
        ++unequal;
        if (differences) record_difference((*differences)[7], "gob", s.environment, d.environment);
    }
    return unequal == 0;
}
template <class Log>
inline void log_binding_differences(Log log, uint32_t id, const char* role, const BindingDifferences& differences) {
    for (unsigned i = 0; i < differences.size(); ++i) {
        const auto& slot = differences[i];
        if (!slot.unequal) continue;
        // states order is 00, 01, 02, 10, 11, 12, 20, 21, 22, source first.
        log("DISMTEX240 binding id=%08x role=%s slot=%u unequal=%u states=%u,%u,%u,%u,%u,%u,%u,%u,%u logical=%u image=%u palette=%u envflag=%u first_node=%s src=%s dst=%s",
            id, role, i, slot.unequal, slot.states[0][0], slot.states[0][1], slot.states[0][2], slot.states[1][0],
            slot.states[1][1], slot.states[1][2], slot.states[2][0], slot.states[2][1], slot.states[2][2], slot.logical,
            slot.image, slot.palette, slot.environment, slot.first_node.data(), slot.source_binding.data(),
            slot.destination_binding.data());
    }
}
inline std::string state_text(const std::vector<uint32_t>& v) {
    std::string out;
    char cell[16];
    for (size_t i = 0; i < v.size() && out.size() < 200; ++i) {
        std::snprintf(cell, sizeof(cell), "%s%x", i ? "." : "", v[i]);
        out += cell;
    }
    return out.empty() ? "-" : out;
}
inline Stamp stamp(Owner o) {
    const auto g = raw::gob(o);
    return {g, g ? raw::at<uintptr_t>(g, 0x84) : 0, g ? raw::at<uintptr_t>(g, 0x98) : 0};
}
inline bool same_stamp(Owner o, const Stamp& expected) {
    const auto now = stamp(o);
    return now.gob && now.gob == expected.gob && now.model == expected.model && now.root == expected.root;
}
inline void note(const Snapshot& s, Proof& out) {
    out.model = s.model;
    std::set<std::string> images;
    uint64_t digest = 14695981039346656037ull;
    auto byte = [&](unsigned char v) {
        digest ^= v;
        digest *= 1099511628211ull;
    };
    auto word = [&](uint32_t v) {
        for (unsigned j = 0; j < 4; ++j) byte(static_cast<unsigned char>(v >> (j * 8)));
    };
    auto text = [&](const std::string& v) {
        word(uint32_t(v.size()));
        for (unsigned char c : v) byte(c);
    };
    auto binding = [&](const tex::Binding& b) {
        word(b.state);
        text(b.logical);
        text(b.image);
        word(b.environment ? 1u : 0u);
        word(uint32_t(b.palette.size()));
        for (auto v : b.palette) word(v);
    };
    for (const auto& n : s.nodes) {
        text(n.name);
        word(n.parent);
        word(n.type);
        if (n.mesh())
            for (const auto& b : n.bindings) binding(b);
        if (n.mesh() && n.bindings[0].state == 2) images.insert(n.bindings[0].image);
    }
    binding(s.environment);
    for (const auto& image : images) {
        if (out.textures.size() > 480) {
            out.textures += ",...";
            break;
        }
        if (!out.textures.empty()) out.textures += ',';
        out.textures += image;
    }
    if (out.textures.empty()) out.textures = "none";
    char value[40]{};
    std::snprintf(value, sizeof(value), "resolved_%016llx", static_cast<unsigned long long>(digest));
    out.variation = value;
}
inline bool copy_impl(uint32_t target, uint32_t body, uint32_t part, const kja_dism4::Profile& p, DWORD thread,
                      bool exact, bool current, Proof& result, bool& fault, const char*& why, Detail& detail,
                      const Options& opt) {
    result = {};
    why = "context";
    detail = Detail{};
    if (!exact || !current || !thread || GetCurrentThreadId() != thread ||
        GetModuleHandleW(nullptr) != reinterpret_cast<HMODULE>(0x400000) || !p.built || !p.reviewed || !target ||
        !part || part == body)
        return false;
    const Owner source{target, Kind::creature}, b{body, Kind::visual}, l{part, Kind::visual};
    Snapshot s, d, t;
    std::vector<uintptr_t> sp, dp, tp;
    why = "snapshot";
    if (!raw::read(source, s, sp) || !raw::read(l, t, tp) || (body && !raw::read(b, d, dp))) return false;
    const auto sg = raw::gob(source), bg = body ? raw::gob(b) : 0, lg = raw::gob(l);
    if (!sg || !lg || sg == lg || (body && (!bg || bg == sg || bg == lg)) || raw::at<uint8_t>(lg, 0x192) ||
        (bg && raw::at<uint8_t>(bg, 0x192)))
        return false;
    why = "asset_model";
    if (t.model != p.part.name || (body && d.model != (p.subtree ? p.patch.name : p.body.name))) return false;
    Plan bp, lp, bm, lm;
    Detail bd, ld;
    bd.role = "body";
    ld.role = "part";
    why = "mesh_lineage_or_material";
    const bool lok = plan2(s, t, p, lp, lm, ld), bok = !body || plan2(s, d, p, bp, bm, bd);
    if ((!lok && strcmp(ld.term, "material_state") != 0) || (!bok && strcmp(bd.term, "material_state") != 0)) {
        detail = (!lok && strcmp(ld.term, "material_state") != 0) ? ld : bd;
        return false;
    }
    const bool material_only = !lok || !bok;
    if (material_only) {
        // The lineage holds (names, types, caps, model); only the live material_state differs.
        detail = !lok ? ld : bd;
        detail.mismatched = ld.mismatched + bd.mismatched;
        detail.pairs = ld.pairs + bd.pairs;
        unsigned ul = 0, ub = 0;
        const bool el = bindings_equal(s, t, lp, ul, opt.binding_detail ? &detail.part_bindings : nullptr);
        const bool eb = !body || bindings_equal(s, d, bp, ub, opt.binding_detail ? &detail.body_bindings : nullptr);
        detail.bindings_equal = el && eb;
        detail.unequal_slots = ul + ub;
        if (opt.noop && el && eb) {
            // Zero writes: the visuals already show exactly the live bindings. Prove them unchanged and keep them for
            // verify.
            why = "noop_readback";
            Snapshot s2, d2, t2;
            std::vector<uintptr_t> ignored;
            if (!raw::read(source, s2, ignored) || !tex::same_bindings(s, s2) || !raw::read(l, t2, ignored) ||
                !tex::same_bindings(t, t2) || (body && (!raw::read(b, d2, ignored) || !tex::same_bindings(d, d2))))
                return false;
            Proof proof;
            proof.ready = true;
            proof.part = std::move(t2);
            proof.part_stamp = stamp(l);
            if (body) {
                proof.body = std::move(d2);
                proof.body_stamp = stamp(b);
            }
            note(s, proof);
            result = std::move(proof);
            detail.route = "noop";
            why = "ok";
            return true;
        }
        if (!opt.pristine) {
            detail.route = "refused";
            return false;
        }
        // Pristine-lineage route: every live slot equals the visual's pristine slot or is a known variant.
        unsigned variants = 0;
        auto qualify = [&](const Snapshot& dest, const Plan& plan) -> bool {
            for (const auto& m : plan)
                for (size_t k = 0; k < 7; ++k) {
                    const auto& live = s.nodes[m.source].bindings[k];
                    const auto& own = dest.nodes[m.destination].bindings[k];
                    if (live == own) continue;
                    if (!known_variant(live, own)) return false;
                    ++variants;
                }
            if (!(s.environment == dest.environment)) {
                if (!known_variant(s.environment, dest.environment)) return false;
                ++variants;
            }
            return true;
        };
        if (!qualify(t, lp) || (body && !qualify(d, bp))) {
            detail.route = "refused";
            detail.variant_slots = variants;
            return false;
        }
        detail.variant_slots = variants;
    }
    // Prove both complete plans/material ownership before the first write.
    for (unsigned role = 0; role < 2; ++role) {
        if (role == 0 && !body) continue;
        const auto& dest = role ? tp : dp;
        const auto& mapping = role ? lp : bp;
        for (const auto& m : mapping) {
            const auto sm = raw::at<uintptr_t>(sp[m.source], 0x44), dm = raw::at<uintptr_t>(dest[m.destination], 0x44);
            if (!sm || !dm) return false;
            for (auto source_part : sp)
                if (raw::at<uintptr_t>(source_part, 0x44) == dm) return false;
        }
    }
    // Pointers above are synchronous stack locals; K2 owns every new reference.
    why = "binding_copy";
    raw::Backend backend;
    backend.permit = {exact, current, thread};
    for (unsigned role = 0; role < 2; ++role) {
        if (role == 0 && !body) continue;
        const auto g = role ? lg : bg;
        const auto& dest = role ? tp : dp;
        const auto& mapping = role ? lp : bp;
        const auto& before = role ? t : d;
        if (!material_only || !(s.environment == before.environment))
            if (!raw::copy_slot(sg + 0x1d4, g + 0x1d4)) return false;
        for (const auto& m : mapping) {
            const auto sm = raw::at<uintptr_t>(sp[m.source], 0x44), dm = raw::at<uintptr_t>(dest[m.destination], 0x44);
            for (unsigned slot = 0; slot < 7; ++slot) {
                if (material_only && s.nodes[m.source].bindings[slot] == before.nodes[m.destination].bindings[slot])
                    continue; // pristine route: variant slots only
                if (!raw::copy_slot(sm + slot * 4, dm + slot * 4)) return false;
            }
        }
        if (!backend.dirty(role ? l : b)) {
            fault = backend.faulted;
            return false;
        }
    }
    why = "binding_readback";
    Snapshot s2, d2, t2;
    std::vector<uintptr_t> ignored;
    if (!raw::read(source, s2, ignored) || !tex::same_bindings(s, s2) || !raw::read(l, t2, ignored) ||
        !tex::copied(s, t, t2, lp) || (body && (!raw::read(b, d2, ignored) || !tex::copied(s, d, d2, bp))))
        return false;
    // copied also requires unchanged cap bindings and unchanged material state.
    Proof proof;
    proof.ready = true;
    proof.part = std::move(t2);
    proof.part_stamp = stamp(l);
    if (body) {
        proof.body = std::move(d2);
        proof.body_stamp = stamp(b);
    }
    note(s, proof);
    result = std::move(proof);
    detail.route = material_only ? "pristine" : "copy";
    why = "ok";
    return true;
}
inline bool copy(uint32_t target, uint32_t body, uint32_t part, const kja_dism4::Profile& p, DWORD thread, bool exact,
                 bool current, Proof& result, bool& fault, const char*& why, Detail& detail, const Options& opt) {
    __try {
        return copy_impl(target, body, part, p, thread, exact, current, result, fault, why, detail, opt);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        why = "native_fault";
        return false;
    }
}
inline bool verify_impl(uint32_t body, uint32_t part, const Proof& proof) {
    if (!proof.ready) return proof.own355;
    Snapshot actual;
    std::vector<uintptr_t> ignored;
    if (body && (!same_stamp({body, Kind::visual}, proof.body_stamp) ||
                 !raw::read({body, Kind::visual}, actual, ignored) || !tex::same_bindings(proof.body, actual)))
        return false;
    if (part && (!same_stamp({part, Kind::visual}, proof.part_stamp) ||
                 !raw::read({part, Kind::visual}, actual, ignored) || !tex::same_bindings(proof.part, actual)))
        return false;
    return true;
}
inline bool verify(uint32_t body, uint32_t part, const Proof& proof, bool& fault) {
    __try {
        return verify_impl(body, part, proof);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        return false;
    }
}
}
