#include "profile_path347.h"
#pragma once
#include "fpfix_policy_FPFIX01_v001.h"
#include "appearance_data_APPEAR01b_v001.h"
#include "maps_ENEMY02_v001.h"
#include "fp_joint_FPJOINT01_v001.h" // Reserved fpj_ joints, skipped by every lookup walker
#ifndef KJA_APPEAR01_ADDRESS
#define KJA_APPEAR01_ADDRESS(address) (address)
#endif
// Native entry points are called only by existing game-thread/exact-EXE paths. Tree snapshots are frame-local; retained
// stamps contain hashes and value IDs only.
namespace kja_appear {
inline bool enabled = false;
inline Pack pack;
inline Rules rules;
inline void (*logger)(const char*, ...) = nullptr;
inline DWORD owner_thread = 0;
inline void retry_missing348();
inline bool on_owner348() {
    return enabled && owner_thread && GetCurrentThreadId() == owner_thread;
}
inline bool active() {
    if (!on_owner348()) return false;
    retry_missing348();
    return true;
}
inline bool read(uintptr_t a, void* out, size_t n) {
    __try {
        if (a < 0x10000 || a + n < a) return false;
        memcpy(out, (const void*)a, n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
template <class T> inline bool get(uintptr_t a, unsigned off, T& v) {
    return read(a + off, &v, sizeof(v));
}
inline bool bounded(uintptr_t a, char* out, size_t cap) {
    if (!a || !cap) return false;
    for (size_t i = 0; i < cap; ++i) {
        if (!read(a + i, out + i, 1)) return false;
        if (!out[i]) return i > 0;
    }
    out[0] = 0;
    return false;
}
inline bool fixed_name(uintptr_t a, char (&out)[33]) {
    if (!read(a, out, 32)) return false;
    out[32] = 0;
    return out[0] != 0;
}
using Name = const char*(__thiscall*)(void*);
inline bool node_name(uintptr_t node, char (&out)[64], Name fn) {
    __try {
        return bounded((uintptr_t)fn((void*)node), out, sizeof(out));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct Exo {
    char* text;
    uint32_t length;
};
inline bool cell_raw(uintptr_t table, int row, const char* col, char* out, size_t cap) {
    Exo key{const_cast<char*>(col), uint32_t(strlen(col))}, value{};
    bool ok = false;
    __try {
        if (reinterpret_cast<bool(__thiscall*)(uintptr_t, int, const Exo*, Exo*)>(KJA_APPEAR01_ADDRESS(0x71b1d0))(
                table, row, &key, &value) &&
            value.text)
            ok = bounded((uintptr_t)value.text, out, cap) && strcmp(out, "****");
    } __finally {
        reinterpret_cast<void(__thiscall*)(Exo*)>(KJA_APPEAR01_ADDRESS(0x733780))(&value);
    }
    return ok;
}
struct NativeFacts {
    char label[128]{}, model[33]{}, supermodel[33]{}, race[128]{}, modeltype[16]{};
    uint32_t area = 0, id = 0, armor_id = 0x7f000000u;
    uint16_t appearance = 0;
};
inline bool native_facts(uintptr_t creature, uintptr_t gob, NativeFacts& f) {
    __try {
        uintptr_t model = 0;
        if (!get(gob, 0x84, model) || !fixed_name(model + 8, f.model)) return false;
        // Model's declared supermodel, not a table prediction or an attached head.
        fixed_name(model + 0x88, f.supermodel);
        if (!creature) return true;
        if (!get(creature, 4, f.id) || !get(creature, 0x90, f.area) || !get(creature, 0x1184, f.appearance))
            return false;
        uintptr_t inventory = 0;
        if (!get(creature, 0x1150, inventory)) return false;
        if (inventory) {
            const auto item = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(
                KJA_APPEAR01_ADDRESS(0x6d0620))(inventory, 2);
            if (item && !get(item, 0x14, f.armor_id)) return false;
        }
        const auto r = *reinterpret_cast<uintptr_t*>(KJA_APPEAR01_ADDRESS(0xa1b4d0));
        const auto a = r ? *reinterpret_cast<uintptr_t*>(r + 0x130) : 0;
        const auto table = a ? *reinterpret_cast<uintptr_t*>(a + 0x10) : 0;
        if (!table) return false;
        if (!cell_raw(table, f.appearance, "label", f.label, sizeof(f.label))) return false;
        cell_raw(table, f.appearance, "race", f.race, sizeof(f.race));
        cell_raw(table, f.appearance, "modeltype", f.modeltype, sizeof(f.modeltype));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct TreeNode {
    uintptr_t part = 0, node = 0, parent = 0, children = 0;
    uint32_t count = 0;
    int parent_index = -1;
    std::string name;
    T rest{}, bind{};
    bool rest_valid = false;
};
struct Tree {
    uintptr_t gob = 0, model = 0, root = 0, scene = 0;
    std::string model_name, supermodel, signature, stamp;
    std::vector<TreeNode> nodes;
};
// Static MDL Node header stores XYZ at +10 and WXYZ at +1c; never use animated Part+08 for binds.
inline bool rest(uintptr_t node, T& out) {
    float a[7]{};
    if (!read(node + 0x10, a, sizeof(a))) return false;
    double n = 0;
    for (float v : a)
        if (!std::isfinite(v)) return false;
    for (int i = 3; i < 7; ++i) n += double(a[i]) * a[i];
    if (std::abs(n - 1) > .02) return false;
    out = quaternion(a[4], a[5], a[6], a[3]);
    out.p = {a[0], a[1], a[2]};
    return finite(out.p);
}
inline bool snapshot(uintptr_t gob, Tree& tree, Name name = reinterpret_cast<Name>(0x44b350)) {
    tree = {};
    try {
        tree.gob = gob;
        if (!gob || !get(gob, 0x84, tree.model) || !tree.model || !get(gob, 0x98, tree.root) || !tree.root ||
            !get(gob, 0x94, tree.scene))
            return false;
        char model[33]{}, sup[33]{};
        if (!fixed_name(tree.model + 8, model)) return false;
        fixed_name(tree.model + 0x88, sup);
        tree.model_name = lower(model);
        tree.supermodel = lower(sup);
        std::vector<std::pair<uintptr_t, int>> pending{{tree.root, -1}};
        std::set<uintptr_t> seen;
        std::string sig, stamp;
        auto append = [&](const auto& v) { stamp.append((const char*)&v, sizeof(v)); };
        append(gob);
        append(tree.model);
        append(tree.root);
        append(tree.scene);
        stamp += tree.model_name;
        stamp += '\0';
        stamp += tree.supermodel;
        stamp += '\0';
        while (!pending.empty()) {
            auto next = pending.back();
            pending.pop_back();
            if (!next.first || !seen.insert(next.first).second || seen.size() > 4096) return false;
            TreeNode n;
            n.part = next.first;
            n.parent_index = next.second;
            uintptr_t owner = 0;
            if (!get(n.part, 4, n.node) || !n.node || !get(n.part, 0x40, owner) || owner != gob ||
                !get(n.part, 0x3c, n.parent) || !get(n.part, 0x30, n.children) || !get(n.part, 0x34, n.count))
                return false;
            if (n.parent != (next.second < 0 ? 0 : tree.nodes[next.second].part) || n.count > 4096 ||
                pending.size() + n.count > 4096 || (n.count && !n.children))
                return false;
            char nm[64]{};
            if (!node_name(n.node, nm, name)) return false;
            n.name = lower(nm);
            if (!n.count && kja_fpj::reserved(nm))
                continue; // fpj_ leaves never enter the tree, signature or stamp (indexes unchanged)
            n.rest_valid = rest(n.node, n.rest);
            if (n.rest_valid) n.bind = next.second < 0 ? n.rest : mul(tree.nodes[next.second].bind, n.rest);
            append(n.part);
            append(n.node);
            append(n.parent);
            append(n.children);
            append(n.count);
            append(n.rest_valid);
            if (n.rest_valid) {
                stamp.append((char*)n.rest.r, sizeof(n.rest.r));
                append(n.rest.p);
            }
            sig += n.name;
            sig += '\0';
            stamp += n.name;
            stamp += '\0';
            int index = int(tree.nodes.size());
            tree.nodes.push_back(n);
            // Preserve native preorder. Duplicate names are legal for transform identity.
            for (uint32_t k = n.count; k > 0; --k) {
                uintptr_t child = 0;
                if (!get(n.children, (k - 1) * 4, child)) return false;
                append(child);
                pending.push_back({child, index});
            }
        }
        tree.signature = sha256(sig.data(), sig.size());
        tree.stamp = sha256(stamp.data(), stamp.size());
        return true;
    } catch (...) {
        tree = {};
        return false;
    }
}
inline bool matches(const Tree& t, const Map& m, bool renamed) {
    if (t.nodes.size() != size_t(m.count) || m.count < 1 || m.count > max_nodes) return false;
    for (int i = 0; i < m.count; ++i) {
        const auto& n = t.nodes[i];
        const auto& e = m.entries[i];
        if ((i || !renamed) && n.name != lower(e.name)) return false;
        if (n.parent_index != e.parent) return false;
        // Exact maps also validate measured rest geometry; same-name mod replacements cannot accidentally inherit mesh
        // origins from an older map.
        if (!n.rest_valid || !same_transform(n.rest, e.rest, 2e-5) || !same_transform(n.bind, e.bind, 2e-5))
            return false;
    }
    return true;
}
struct Selection {
    const Map* map = nullptr;
    const FootContact* contacts = nullptr;
    Tier tier = Tier::none;
    const char* fallback = nullptr;
};
// ANIMCOV01 nearest-body fallback. A biped body with no exact/family map used to resolve tier=transform: JA moved the
// root, no JKA bone was written and K2's native clip slid along. With the key on, such a body gets a map synthesized
// from ITS OWN snapshot exactly the way the offline APPEAR01 generator measures a record: every node keeps its native
// name, parent index and measured rest/bind; `source` comes from the generator's fixed name table; the four limb chains
// are the first thigh/shin/foot and bicep/forearm/hand (+bicepl helper) by preorder; offsets use bind_source's formula.
// Foot contacts are invalid (no skin weights at runtime), which retarget treats as "no floor clamp" (never the ANIM01
// nullptr mode). Guards (refusal keeps tier=transform with a reason): GLA bound, 14..128 nodes, every rest valid, the
// 14 core biped nodes present, all four chains enabled with chain topology, and a non-posed rest. Results (also
// refusals) are cached per model+signature+rest geometry and logged once.
//   "APPEAR01 fallback model=<m> nodes=<n> driven=<d> dup=<k> result=<synthesized|reason>".
inline bool fallback_enabled = false;
constexpr size_t max_fallbacks = 64;
constexpr double fallback_max_elbow_deg = 45, fallback_max_knee_deg = 40;
inline int fallback_source(const std::string& n) {
    static const std::pair<const char*, int> table[] = {
        {"rootdummy", 2},  {"pelvis_g", 1},   {"torso_g", 11},   {"torsoupr_g", 12},  {"headhook", 14},
        {"necklwr_g", 14}, {"neck_g", 15},    {"lthigh_g", 3},   {"lshin_g", 5},      {"lfoot_g", 6},
        {"rthigh_g", 7},   {"rshin_g", 9},    {"rfoot_g", 10},   {"lcollar_dum", 13}, {"rcollar_dum", 13},
        {"lcollar_g", 37}, {"rcollar_g", 24}, {"lbicep_g", 38},  {"lbicepl_g", 39},   {"lforearm_g", 40},
        {"lhand_g", 42},   {"rbicep_g", 25},  {"rbicepl_g", 26}, {"rforearm_g", 27},  {"rhand_g", 29},
        {"lthumbb_g", 47}, {"lthumbt_g", 48}, {"lafngrb_g", 45}, {"lafngrt_g", 46},   {"lbfngrb_g", 45},
        {"lbfngrt_g", 46}, {"lcfngrb_g", 43}, {"lcfngrt_g", 44}, {"ldfngrb_g", 43},   {"ldfngrt_g", 44},
        {"rthumbb_g", 30}, {"rthumbt_g", 31}, {"rafngrb_g", 32}, {"rafngrt_g", 33},   {"rbfngrb_g", 32},
        {"rbfngrt_g", 33}, {"rcfngrb_g", 34}, {"rcfngrt_g", 35}, {"rdfngrb_g", 34},   {"rdfngrt_g", 35}};
    const std::string l = lower(n);
    for (const auto& e : table)
        if (l == e.first) return e.second;
    return -1;
}
inline double segment_angle_deg(const V& a, const V& b, const V& e) {
    const V u = b - a, v = e - b;
    const double nu = length(u), nv = length(v);
    if (nu < 1e-6 || nv < 1e-6) return 180;
    return std::acos(std::clamp(dot(u, v) / (nu * nv), -1., 1.)) * 180 / pi;
}
inline std::unique_ptr<Record> synthesize(const Tree& t, const char*& why) {
    why = "ok";
    if (!pack.gla_bound) {
        why = "gla_unbound";
        return nullptr;
    }
    const int n = int(t.nodes.size());
    if (n > max_nodes) {
        why = "over_node_limit";
        return nullptr;
    }
    if (n < 14) {
        why = "not_biped";
        return nullptr;
    }
    for (const auto& node : t.nodes)
        if (!node.rest_valid) {
            why = "rest_invalid";
            return nullptr;
        }
    auto first = [&](const std::string& name) {
        for (int i = 0; i < n; ++i)
            if (t.nodes[i].name == name) return i;
        return -1;
    };
    for (const char* c : {"pelvis_g", "torso_g", "lthigh_g", "lshin_g", "lfoot_g", "rthigh_g", "rshin_g", "rfoot_g",
                          "lbicep_g", "lforearm_g", "lhand_g", "rbicep_g", "rforearm_g", "rhand_g"})
        if (first(c) < 0) {
            why = "not_biped";
            return nullptr;
        }
    auto r = std::make_unique<Record>();
    r->model = t.model_name;
    r->family = "fallback";
    r->signature = t.signature;
    r->entries.resize(n);
    std::set<std::string> seen;
    for (int i = 0; i < n; ++i) {
        const auto& node = t.nodes[i];
        auto& e = r->entries[i];
        r->names.push_back(node.name);
        if (!seen.insert(node.name).second) ++r->duplicates;
        e.parent = node.parent_index;
        if (e.parent >= i || (i == 0) != (e.parent < 0)) {
            why = "tree_order";
            return nullptr;
        }
        e.source = fallback_source(node.name);
        e.rest = node.rest;
        e.bind = node.bind;
        e.offset = e.source < 0 ? T{} : mul(inverse(pack.gla_source[e.source]), e.bind);
    }
    for (int side = 0, li = 0; side < 2; ++side)
        for (int leg = 1; leg >= 0; --leg, ++li) {
            const std::string s = side ? "r" : "l"; // generator limbs_for: l leg, l arm, r leg, r arm
            const std::string na = s + (leg ? "thigh_g" : "bicep_g"), nb = s + (leg ? "shin_g" : "forearm_g"),
                              ne = s + (leg ? "foot_g" : "hand_g");
            auto& x = r->map.limbs[li];
            x = {first(na),           first(nb),           first(ne),           leg ? -1 : first(s + "bicepl_g"),
                 fallback_source(na), fallback_source(nb), fallback_source(ne), leg == 1};
            if (x.a < 0 || x.b < 0 || x.e < 0 || x.sa < 0 || x.sb < 0 || x.se < 0) {
                why = "limb_missing";
                return nullptr;
            }
            const int pb = r->entries[x.b].parent, pe = r->entries[x.e].parent;
            // b hangs on a, on the bicepl helper, or on one undriven node under a (PMBD/Jawa "lbicep_gL", holo-Rakata
            // "rbicepR_g").
            const bool via = pb > 0 && r->entries[pb].source < 0 && r->entries[pb].parent == x.a;
            if (!(pb == x.a || via || (x.helper >= 0 && pb == x.helper && r->entries[x.helper].parent == x.a)) ||
                pe != x.b) {
                why = "limb_chain";
                return nullptr;
            }
            const double flex =
                segment_angle_deg(r->entries[x.a].bind.p, r->entries[x.b].bind.p, r->entries[x.e].bind.p);
            if (flex > (leg ? fallback_max_knee_deg : fallback_max_elbow_deg)) {
                why = "posed_rest";
                return nullptr;
            }
        }
    for (auto& c : r->contacts) {
        c = FootContact{};
        c.valid = false;
        c.knee_radius = 0;
    }
    r->link();
    return r;
}
struct Fallback {
    std::string key;
    std::unique_ptr<Record> record;
    const char* why = "ok";
};
inline std::vector<Fallback> fallbacks;
// Refusals no longer count against the 64 synthesized records. The NPC grant path resolves every profiled hostile in
// range (enemy_runtime_ENEMY01_v002.h appearance), so each distinct droid or creature body cached a
// "not_biped"/"limb_missing" refusal in the same 64-entry vector; the vector is never cleared, so after 64 distinct
// bodies in one game session every NEW unmeasured biped stayed transform ("fallback_cache_full"). Synthesized records
// (which own memory and are what the cap bounds) keep max_fallbacks; refusals get their own bound and, past it, are
// returned uncached and unlogged (a refusal costs one synthesize pass, no allocation that outlives the call).
constexpr size_t max_fallback_refusals = 1024;
inline size_t fallback_records = 0;
inline void fallback_clear() {
    fallbacks.clear();
    fallback_records = 0;
} // tests/harness only; the bridge never clears
inline Selection fallback_for(const Tree& t) {
    std::string geometry;
    for (const auto& node : t.nodes) {
        geometry.append((const char*)&node.parent_index, sizeof(node.parent_index));
        geometry.append((const char*)node.rest.r, sizeof(node.rest.r));
        geometry.append((const char*)&node.rest.p, sizeof(node.rest.p));
    }
    const std::string key = t.model_name + ":" + t.signature + ":" + sha256(geometry.data(), geometry.size());
    for (const auto& f : fallbacks)
        if (f.key == key)
            return f.record ? Selection{&f.record->map, f.record->contacts, Tier::family, "synthesized"}
                            : Selection{nullptr, nullptr, Tier::none, f.why};
    static bool full_logged = false;
    const size_t refusals = fallbacks.size() - fallback_records;
    Fallback f;
    f.key = key;
    try {
        f.record = synthesize(t, f.why);
    } catch (...) {
        f.record.reset();
        f.why = "exception";
    }
    if (f.record && fallback_records >= max_fallbacks) {
        f.record.reset();
        f.why = "fallback_cache_full";
        if (!full_logged && logger)
            logger("APPEAR01 fallback cache full (%u); model=%s stays transform", unsigned(max_fallbacks),
                   t.model_name.c_str());
        full_logged = true;
    } else if (!f.record && refusals >= max_fallback_refusals)
        return {nullptr, nullptr, Tier::none, f.why};
    else if (logger) {
        int driven = 0;
        if (f.record)
            for (const auto& e : f.record->entries) driven += e.source >= 0;
        logger("APPEAR01 fallback model=%s nodes=%u driven=%d dup=%d result=%s", t.model_name.c_str(),
               unsigned(t.nodes.size()), driven, f.record ? f.record->duplicates : 0, f.record ? "synthesized" : f.why);
    }
    if (!f.record && refusals >= max_fallback_refusals) return {nullptr, nullptr, Tier::none, f.why};
    if (f.record) ++fallback_records;
    fallbacks.push_back(std::move(f));
    const auto& b = fallbacks.back();
    return b.record ? Selection{&b.record->map, b.record->contacts, Tier::family, "synthesized"}
                    : Selection{nullptr, nullptr, Tier::none, b.why};
}
inline Selection map_for(const Tree& t) {
    // The six compiled maps remain the first exact choices, including on pack refusal.
    const Map* compiled[] = {&pmbom_map, &pmbem_map, &male_map, &female_map, &sithappren_map, &sithsoldier_map};
    for (auto m : compiled)
        if (t.model_name == lower(m->name) && matches(t, *m, false)) return {m, enemy02_contacts_for(*m), Tier::exact};
    if (pack.ready) {
        if (auto r = pack.find(t.model_name))
            if (t.signature == r->signature && matches(t, r->map, false)) return {&r->map, r->contacts, Tier::exact};
        // Renamed-root reuse is accepted only after the full measured rest/bind test.
        for (const auto& r : pack.maps)
            if (matches(t, r->map, true)) return {&r->map, r->contacts, Tier::family};
    }
    for (auto m : compiled)
        if (matches(t, *m, true)) return {m, enemy02_contacts_for(*m), Tier::family};
    if (fallback_enabled && pack.ready) return fallback_for(t); // Never reached while a measured map exists
    return {};
}
struct Resolution {
    Tier tier = Tier::none;
    const Map* map = nullptr;
    const FootContact* contacts = nullptr;
    std::string family = "unknown", model, stamp, enemy, ally;
    const char* reason = "identity";
    uint32_t id = 0, area = 0;
    uint16_t appearance = 0;
    const char* fallback = nullptr;
    bool ok() const { return tier == Tier::exact || tier == Tier::family || tier == Tier::transform; }
};
inline Resolution resolve(uintptr_t creature, uintptr_t gob, bool canonical = true,
                          Name name = reinterpret_cast<Name>(0x44b350)) {
    Resolution out;
    if (!active()) return out;
    NativeFacts f{};
    const bool read_ok = native_facts(creature, gob, f);
    out.id = f.id;
    out.area = f.area;
    out.appearance = f.appearance;
    if (!read_ok) return out;
    Tree tree;
    if (!snapshot(gob, tree, name)) return out;
    out.model = tree.model_name;
    const Rule* rule = rules.choose({f.label, tree.model_name, tree.supermodel, f.race, f.modeltype});
    if (!rule) {
        out.reason = "rules_invalid";
        return out;
    }
    out.family = rule->id;
    out.enemy = rule->enemy;
    out.ally = rule->ally;
    auto selected = map_for(tree);
    out.tier =
        policy(*rule, selected.tier == Tier::exact, selected.tier == Tier::family, true, true, false, false, canonical);
    out.reason = out.tier == Tier::disabled ? "family_policy_no_transform" : "ok";
    out.fallback = selected.fallback;
    if (out.tier == Tier::exact || out.tier == Tier::family) {
        out.map = selected.map;
        out.contacts = selected.contacts;
    }
    out.stamp = tree.stamp + ":" + std::to_string(f.id) + ":" + std::to_string(f.area) + ":" +
                std::to_string(f.appearance) + ":" + std::to_string(f.armor_id) + ":" + f.label + ":" + f.race + ":" +
                f.modeltype;
    return out;
}
template <class Candidate> inline bool qualify(Candidate& c, const Resolution& r) {
    if (!r.ok()) return false;
    c.pose_map = r.map != nullptr;
    c.require_pose_map = true;
    c.allow_transform_only = r.tier == Tier::transform;
    return true;
}
inline void diagnostic(const Resolution& r) {
    if (!logger) return;
    // The fallback outcome is appended only when the fallback ran.
    if (r.ok() && r.fallback)
        logger("APPEAR01 resolve id=%08x family=%s map=%s tier=%s model=%s fallback=%s", r.id, r.family.c_str(),
               r.map ? r.map->name : "none", tier_name(r.tier), r.model.c_str(), r.fallback);
    else if (r.ok())
        logger("APPEAR01 resolve id=%08x family=%s map=%s tier=%s", r.id, r.family.c_str(),
               r.map ? r.map->name : "none", tier_name(r.tier));
    else
        logger("APPEAR01 refuse id=%08x family=%s reason=%s", r.id, r.family.c_str(), r.reason);
}
inline void candidate_diagnostic(const Resolution& r) {
    // Report successful resolution even while another eligibility gate/slot blocks the grant. Bounded, value-only keys
    // avoid the old repeated no_map noise.
    static std::map<uint32_t, std::string> logged;
    const std::string key = r.stamp + ":" + tier_name(r.tier);
    auto it = logged.find(r.id);
    if (it != logged.end() && it->second == key) return;
    if (logged.size() >= 256) logged.erase(logged.begin());
    logged[r.id] = key;
    diagnostic(r);
}
inline const FootContact* contacts_for_map(const Map& m) {
    if (auto c = pack.contacts(m)) return c;
    for (const auto& f : fallbacks)
        if (f.record && &f.record->map == &m) return f.record->contacts; // Invalid contacts, never nullptr
    return enemy02_contacts_for(m);
}
inline std::wstring waiting_ini348, waiting_directory348, waiting_file348;
inline ULONGLONG probe_at348 = 0;
inline void configure(const wchar_t* ini, const wchar_t* directory, DWORD thread, void (*log)(const char*, ...)) {
    logger = log;
    owner_thread = thread;
    enabled = GetPrivateProfileIntW(L"kja", L"appear01", 0, ini) != 0;
    fallback_enabled = GetPrivateProfileIntW(L"kja", L"appear01_fallback", 0, ini) != 0; // Default 0
    if (!enabled) return;
    try {
        wchar_t path[MAX_PATH]{}, default_path[MAX_PATH]{};
        swprintf_s(default_path, L"%s\\kja_appearance_map_APPEAR01_v003.ini", directory);
        GetPrivateProfileStringW(L"kja", L"appear01_rules", default_path, path, MAX_PATH, ini);
        kja_profile_path::resolve(path, directory);
        auto bytes = read_file(path, 2 * 1024 * 1024);
        require(rules.load(std::string(bytes.begin(), bytes.end())), rules.error.c_str());
        swprintf_s(default_path, L"%s\\kja_posemaps_APPEAR01_v003.bin", directory);
        GetPrivateProfileStringW(L"kja", L"appear01_pack", default_path, path, MAX_PATH, ini);
        kja_profile_path::resolve(path, directory);
        // FPFIX01 owns a matching Pack/table pair. Do not silently use a stale Pack.
        if (kja_fpfix01::enabled) swprintf_s(path, L"%s\\kja_posemaps_FPFIX01_v003.bin", directory);
        if (pack.load(read_file(path, 64 + 64 * 1024 * 1024))) {
            GetPrivateProfileStringW(L"kja", L"appear01_gla", L"", path, MAX_PATH, ini);
            kja_profile_path::resolve(path, directory);
            if (path[0])
                bind_source(pack, read_file(path, 128 * 1024 * 1024));
            else
                pack.error = "appear01_gla absent";
        }
    } catch (const std::exception& e) {
        pack.ready = false;
        pack.error = e.what();
    }
    if (!pack.ready && (pack.error == "file absent" || pack.error == "file read") && !unread_path348.empty()) {
        waiting_ini348 = ini;
        waiting_directory348 = directory;
        waiting_file348 = unread_path348;
        probe_at348 = GetTickCount64() + 5000;
    } else {
        waiting_file348.clear();
        probe_at348 = 0;
    }
    if (logger)
        logger("APPEAR01 configured families=%u maps=%u ready=%d reason=%s", unsigned(rules.all.size()),
               unsigned(pack.maps.size()), int(pack.ready), pack.error.empty() ? "ok" : pack.error.c_str());
    if (logger && fallback_enabled) {
        unsigned dup = 0;
        for (const auto& m : pack.maps) dup += m->duplicates > 0;
        logger("APPEAR01 ANIMCOV01 fallback=1 duplicate_name_maps=%u", dup);
    }
}
inline void retry_missing348() {
    if (!probe_at348 || pack.ready || !on_owner348()) return;
    const auto now = GetTickCount64();
    if (now < probe_at348) return;
    probe_at348 = now + 5000;
    HANDLE file = CreateFileW(waiting_file348.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    CloseHandle(file);
    // No map from a failed pack can have been handed to an actor. Keep its current rules and compiled fallback usable
    // if the next read also fails.
    auto prior_pack = std::move(pack);
    auto prior_rules = std::move(rules);
    pack = Pack{};
    rules = Rules{};
    const auto ini = waiting_ini348, directory = waiting_directory348;
    configure(ini.c_str(), directory.c_str(), owner_thread, logger);
    if (!pack.ready) {
        pack = std::move(prior_pack);
        rules = std::move(prior_rules);
    }
}
} // namespace kja_appear
