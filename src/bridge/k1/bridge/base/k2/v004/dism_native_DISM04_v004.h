// Exact-retail, game-thread-only native backend. Changes: the source corpse is never hidden through Gob+0x192 (it keeps
// native Animate); instead the bridge's paired draw/shadow pass hooks clear Part+0x2C on the hidden nodes (subtree
// route) or the root (mirror route) for that pass only. Visuals get per-instance shadows (Gob vtbl+0xC0 = 0x459870,
// readback Gob+0xEE) and are re-posed at the shadow root as well as at RenderParts, so draw and shadow use the same
// locals.
//  - When K2 event 0xB deletes it at DestroyObjectDelay (OnApplyDeath 0x597d90, 3.0 s for droids/HK, 1.0 s Spyder),
//    switch once to phase 1 and follow the CLIENT corpse kept by HandleServerToPlayerCreatureDelete 0x807730 (AddCorpse
//    ring). Phase 1 accepts only while the server lookup stays null, the same client object resolves in the same client
//    area (cc+0x20) and its vf+0x98 Gob/model(+0x84)/root(+0x98) triple equals the remembered one. Fail-safe: any
//    mismatch disposes, logged.
//  - source_gob(id) replaces body(e.id.target) in validate/attach/move/skin/refresh_cache.
//  - the limb part re-poses from its frozen locals without a corpse identity check (survives the static dead pose).
//  - every dispose is logged with its reason and age; status adds long_lived/rebinds/ring/bag and per-reason counts.
// Copy of dism_native_DISM04_v002.h (bridge 070) plus
//  - F1: the attachment guard recognises exactly one legitimate case: an attachment distal to the cut joint whose child
//    Gob IS the victim's own equipped right/left weapon item (client slot 0x10/0x20 item, +0x14 id, animation +0x78
//    vtbl+8 Gob) at the native rhand/lhand hook (its own leaf sub-Gobs, the native blade Gob at ref_hilt, go with it).
//    It travels with the limb (JKA G_RemoveWeaponsWithLimbs): the source weapon Gob's root Part is hidden in the same
//    paired draw/shadow passes that hide the source body (blade sub-Gobs too), and a copy of the item model (CResRef,
//    item +0x128) is drawn at the part's rhand/lhand node, blade nodes (Node type 0x800) hidden.
//  - [kja] dismember_contact_bone_select.
//  - big creatures (appearance size category >= [kja] dismember_finisher_head_size, default 4) lose the head only to a
//    finisher (TOPSTAB01 stab from on top); K2 kill path and creature queries alike.
//  - F6 launch: outward along the hit side, 3.8 / 2.5 m/s + 1.5 m/s up, spin (dism_context_DISM13M_v001.h), for every
//    source.
//  - F8: selector_skip names why / child model / hook node / equipped=right|left|no; DISM13M
//    select/cut/attach_refused/weapon_* lines; kja_dism13m::last carries the DISM04 outcome to the DISM01 accept line
//    and the corpse ledger; a DISM13M status line (on change).
#pragma once
#include "throwfix02_policy_v001.h"
#include "dism_visual_DISM04_v003.h"
#include "dism_texture_keep_DISMTEX_v002.h"
#include "dism_context_DISM13M_v001.h"
#include "impact_guard.h"
#include "combat_hitbox_HB01_v001.h" // kja_hb::size (body radius for the big-creature head rule)
#include "dism_kill_policy_DISMTRACE01_v001.h"
#include "mesh_collision_contact_MESHCOLL01_v001.h"
#include "dism_location_DISMLOC13P_v002.h"
#include "mdrag13s1_policy_v001.h"
#include <limits>
#include "../../protocol/kja_cut_query_GP1110_v001.h"
#include "vfx_native_VFX01_v003.h"
#include "combat_native_CB01_v001.h"
#include "companion_native_COMP01a_v001.h"
#include "vertical_native_VERT01_v001.h"
#include <bcrypt.h>
#include <fstream>
#include <cstdio>
#include "ragdism09_policy_v001.h"
namespace kja_dism4_native {
inline bool qual_trace = false;
inline bool whole_limbs52 = true;
inline unsigned lift52_cm_s = 170;
using namespace kja_dism4;
inline std::wstring dismall02_cap_directory;
inline bool dismall02_generated_profile(const Profile& profile) {
    const auto& name = profile.part.name;
    return name.size() == 16 && name.compare(0, 6, "kja_d2") == 0 && name.back() == 'l';
}
inline void (*diag)(const char*, ...) = nullptr;
inline Lifecycle lifecycle;
using kja_ragdism07::CutKey;
struct ChosenCut {
    CutKey key{};
    const Profile* profile = nullptr;
    bool soft = false;
    kja_dismloc13p::Witness52 witness;
}; // soft: picked without a measured sweep (DISMALL355)
inline std::array<ChosenCut, 8> chosenCuts;
inline CutKey cut_key(uint32_t session, const kja_cb_k2& host, const kja_cut_event& e) {
    return {session, e.host_epoch, host.area_id, e.target, e.target_generation, e.attacker, e.hit_sequence, e.qpc};
}
inline bool excluded(uint32_t target, uint32_t generation, const std::string& model = {}) {
    char tag[32]{};
    kja_companion_native::tag(target, tag);
    const bool protect = kja_ragdism07::protected_target(tag, model);
    if (protect && diag) diag("RAGDISM07 excluded id=%08x generation=%u reason=protected_identity", target, generation);
    return protect;
}
inline bool presentation_enabled = true;
inline bool (*rag01_has_cap)(const Profile&) = nullptr;
inline bool (*mechanical_exact_ready)(const Profile&) = nullptr;
inline kja_ragdism07::Family exact_family(const Profile& p) {
    if (p.mechanical) return kja_ragdism07::droid;
    const auto family = kja_ragdism09::model_class(p.model);
    return family == kja_ragdism07::unknown ? kja_ragdism07::creature : family;
}
inline void route_log(bool exact, const char* model, const char* why, uint32_t target, uint32_t hit) {
    if (diag)
        diag("RAGDISM08 route=%s model=%s reason=%s target=%08x hit=%u", exact ? "exact" : "legacy",
             model && *model ? model : "-", why, target, hit);
}
inline uint32_t (*cut_colour)(uint32_t, const kja_cut_event&) = nullptr;
inline bool (*cut_faces_ready)(const Profile&) = nullptr;
inline bool (*gore62_caps)(uint32_t, const kja_cut_event&, const Profile&, const Asset*&,
                           const Asset*&) = nullptr;                    // kjb_ blood caps, melee weapons
inline bool (*gore62_refuse)(uint32_t, const kja_cut_event&) = nullptr; // Blunt melee = blood only
inline void (*gore62_cut)(uint32_t, const kja_cut_event&, const Profile&, kja_vec3,
                          kja_vec3) = nullptr; // Spurt / droid sparks at the seam
inline void (*cut_skin)(uintptr_t, const kja_vec3&, const float*) = nullptr;
inline void (*cut_hold)() = nullptr;
inline RefusalBudget refusals;
inline uint32_t refusal_session = 0, refusal_target = 0, refusal_limb = 0;
inline std::string refusal_reason;
inline uint32_t accept_generation = 0; // Generation of the cut being accepted (for kja_dism13m::last)
// HB01 body radius in cm (the same live appearance spacing the JA hitboxes use); 0 when unreadable.
inline unsigned body_radius_cm(uintptr_t creature) {
    float radius = 0, height = 0;
    uint32_t tag = 0;
    if (!kja_hb::size(creature, radius, height, tag) || !std::isfinite(radius) || radius < 0) return 0;
    return unsigned(radius * 100.f + .5f);
}
inline void refused(uint32_t session, uint32_t target, uint32_t limb, const char* why) {
    kja_dism13m::set_result(target, accept_generation, kja_dism13m::Outcome::Refused, why);
    ++kja_dism13m::stats.refused;
    if (!diag) return;
    if (kja_dismtrace::config.refusal_changes) {
        if (refusal_session == session && refusal_target == target && refusal_limb == limb && refusal_reason == why)
            return;
        refusal_session = session;
        refusal_target = target;
        refusal_limb = limb;
        refusal_reason = why;
    } else if (!refusals.take(session))
        return;
    diag("DISM04 refused target=%08x limb=%u reason=%s", target, limb, why);
}
// Every dispose names its reason (pending aborts are already logged as "DISM04 refused").
inline void log_dispose(const Entry& e, Why why) {
    if (!diag || why == Why::Abort) return;
    diag("DISM04 dispose target=%08x reason=%s age=%.2f phase=%u part=%d hidden=%d", e.id.target, why_name(why),
         double(e.life), unsigned(e.phase), int(e.part != 0), int(e.hidden));
}
using kja_vfx_native::at;
using kja_vfx_native::vf;
using kja_vfx_native::ptr;
inline std::string hash(const void* data, size_t n) {
    if (n > 64 * 1024 * 1024) return {};
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    UCHAR digest[32];
    std::string result;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0) {
        if (BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) >= 0) {
            if (BCryptHashData(h, (PUCHAR)data, ULONG(n), 0) >= 0 && BCryptFinishHash(h, digest, 32, 0) >= 0) {
                static const char* hex = "0123456789abcdef";
                for (auto c : digest) {
                    result += hex[c >> 4];
                    result += hex[c & 15];
                }
            }
            BCryptDestroyHash(h);
        }
        BCryptCloseAlgorithmProvider(alg, 0);
    }
    return result;
}
// CResHelper uses K2's effective lookup. Demand establishes the exact length; ReadRaw hashes the file representation,
// not the relocated Model allocation. 93d1b0/93d2b0/93d200, 941090/941190/9410e0, 7111e0, 711200->714580, CRes size
// +18. Always release both demand and helper.
inline bool resource_impl(const std::string& name, bool mdx, uint32_t size, const std::string& expected) {
    if (!resref(name) || !hex(expected) || size > 64 * 1024 * 1024) return false;
    alignas(4) unsigned char helper[28]{};
    bool made = false, demanded = false, ok = false;
    uintptr_t resource = 0;
    const uintptr_t ctor = mdx ? 0x941090 : 0x93d1b0, set = mdx ? 0x941190 : 0x93d2b0, dtor = mdx ? 0x9410e0 : 0x93d200;
    reinterpret_cast<void(__thiscall*)(void*)>(ctor)(helper);
    made = true;
    auto rr = kja_vfx_native::resref(name.c_str());
    reinterpret_cast<void(__thiscall*)(void*, const kja_vfx_native::Ref*, int)>(set)(helper, &rr, 0);
    resource = *reinterpret_cast<uintptr_t*>(helper + 8);
    if (resource) {
        demanded = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x7111e0)(resource) != 0;
        if (demanded && at<uint32_t>(resource, 0x18) == size) {
            std::vector<unsigned char> bytes(size, 0);
            reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t, void*)>(0x711200)(resource, size, bytes.data());
            ok = hash(bytes.data(), bytes.size()) == expected; // ReadRaw is void; exact bytes decide success.
        }
    }
    if (demanded) reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x7112b0)(resource);
    if (made) reinterpret_cast<void(__thiscall*)(void*)>(dtor)(helper);
    return ok;
}
inline bool resource(const std::string& name, bool mdx, uint32_t size, const std::string& expected) {
    __try {
        return resource_impl(name, mdx, size, expected);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct Node {
    uintptr_t part = 0;
    std::string name, parent;
    int parent_index = -1;
};
inline bool tree_walk(uintptr_t g, uintptr_t p, int parent, std::vector<Node>& nodes, std::set<uintptr_t>& seen) {
    if (!p || nodes.size() >= 256 || !seen.insert(p).second || at<uintptr_t>(p, 0x40) != g) return false;
    auto n = at<uintptr_t>(p, 4);
    if (!n) return false;
    auto raw = reinterpret_cast<const char*(__thiscall*)(uintptr_t)>(0x44b350)(n);
    if (!raw || strnlen(raw, 65) > 64) return false;
    std::string name = lower(raw);
    if (!node_name_ok(name)) return false;
    int index = int(nodes.size());
    nodes.push_back({p, name, parent < 0 ? "" : nodes[parent].name, parent});
    auto children = at<uintptr_t>(p, 0x30);
    auto count = at<uint32_t>(p, 0x34);
    if (count > 128 || (!children && count)) return false;
    for (uint32_t i = 0; i < count; ++i) {
        auto child = at<uintptr_t>(children, i * 4);
        if (!child || at<uintptr_t>(child, 0x3c) != p || !tree_walk(g, child, index, nodes, seen)) return false;
    }
    return true;
}
inline bool tree(uintptr_t g, std::vector<Node>& nodes) {
    std::set<uintptr_t> seen;
    return tree_walk(g, at<uintptr_t>(g, 0x98), -1, nodes, seen);
}
inline std::string hierarchy(const std::vector<Node>& nodes) {
    std::string s = "[";
    for (auto& n : nodes) {
        if (s.size() > 1) s += ',';
        s += "[\"" + n.name + "\"," + (n.parent_index < 0 ? std::string("null") : "\"" + n.parent + "\"") + "]";
    }
    s += ']';
    return hash(s.data(), s.size());
}
inline uintptr_t body(uint32_t target) {
    auto cc = kja_vfx_native::resolve(kja_vfx_native::client(), target | 0x80000000u);
    if (!cc) return 0;
    return vf<uintptr_t(__thiscall*)(uintptr_t, uint32_t, int)>(cc, 0x98)(cc, 0xff, 1);
}
// Client creature by client id (ServerToClientObjectId 0x798160 sets the high bit), its Gob (vf+0x98, the call 0x80d050
// uses), and CSWCArea::GetIsObjectCorpse 0x7a79a0.
inline uintptr_t client_of(uint32_t target) {
    return kja_vfx_native::resolve(kja_vfx_native::client(), target | 0x80000000u);
}
inline uintptr_t gob_of(uintptr_t cc) {
    return cc ? vf<uintptr_t(__thiscall*)(uintptr_t, uint32_t, int)>(cc, 0x98)(cc, 0xff, 1) : 0;
}
inline bool corpse_ring(uintptr_t area, uint32_t client_id) {
    return area && reinterpret_cast<int(__thiscall*)(uintptr_t, uint32_t)>(0x7a79a0)(area, client_id) != 0;
}
inline uintptr_t visual_gob(uint32_t id) {
    auto obj = kja_vfx_native::projectile(id);
    return obj ? vf<uintptr_t(__thiscall*)(uintptr_t, uint32_t, int)>(obj, 0x98)(obj, 0xff, 1) : 0;
}
inline bool name(uintptr_t g, std::string& out) {
    auto m = g ? at<uintptr_t>(g, 0x84) : 0;
    if (!m) return false;
    const char* p = (const char*)(m + 8);
    if (strnlen(p, 33) > 32) return false;
    out = lower(p);
    return true;
}
inline void copy_world(uintptr_t to, uintptr_t from) {
    memcpy(ptr(to + 0xa4), ptr(from + 0xa4), 28);
}
// Resolve the parts a pass must hide, fresh from the live tree: the profile's hide nodes through its node_map (alias ->
// live DFS ordinal; names must agree), or the root Part for the mirror route.
inline bool hide_parts(const std::vector<Node>& src, const Profile& p, std::vector<uintptr_t>& out) {
    if (src.empty()) return false;
    if (!p.subtree) {
        out.push_back(src[0].part);
        return true;
    }
    for (auto& h : p.hide_nodes) {
        auto it = p.node_map.find(h);
        if (it == p.node_map.end() || it->second >= src.size() || src[it->second].name != h) return false;
        out.push_back(src[it->second].part);
    }
    return !out.empty();
}
// One carried weapon. Gob/model/root are compare-only values of the SOURCE weapon Gob (the pass hooks hide its root
// Part for that pass only); hand_p/hand_q are the hook node's model-space transform inside the cut part (poses the
// copy). Sub are the weapon's own leaf sub-Gobs (the native blade Gob at ref_hilt), re-collected every tick from the
// live weapon Gob.
struct Carried {
    int hand = -1;
    uintptr_t gob = 0, model = 0, root = 0;
    std::string hook, resref, model_name;
    uint32_t copy = 0;
    uintptr_t sub[4]{}, sub_model[4]{}, sub_root[4]{};
    unsigned sub_n = 0;
    V hand_p;
    Q hand_q;
    bool posed = false, blades_hidden = false, hidden_draw = false, hidden_shadow = false, changed = false;
};
struct Saved {
    Identity id;
    uintptr_t gob = 0, model = 0, root = 0;
    uint8_t visible = 0;
    bool hidden = false, source_warned = false;
    unsigned screen_mask = 0;
    Track track;
    kja_dismtex::Proof appearance;
    Carried carried[3];
    unsigned carried_n = 0;
};
struct Frozen {
    uint32_t id = 0;
    bool probe_written = false, probe_read = false;
    Q wrote;
    std::vector<std::pair<std::string, kja_pose::PartTRS>> locals;
};
inline void (*rag01_move)(Entry&) = [](Entry&) {};
inline void (*rag01_limb)(const Entry&, uintptr_t) = [](const Entry&, uintptr_t) {};
inline void (*rag01_body)(uintptr_t) = [](uintptr_t) {};
struct BackendImpl {
    // Corpse parts can cross slower first-cut frames while the native projectile update runs before the host's next
    // refresh.
    static constexpr unsigned corpse_visual_lease_ms = 1000;
    DWORD thread = 0;
    uint32_t actor = 0, creating_id = 0;
    std::vector<Saved> saved;
    std::vector<Frozen> frozen;
    bool pose_probe_bad = false;
    bool texture_keep = true, texture_exact = false; // configured only after the root exact-EXE gate
    bool follow_corpse = true;
    unsigned rebinds = 0, ring_ins = 0, bag_refusals = 0;
    void reset_records() {
        saved.clear();
        frozen.clear();
    }
    void prune(const std::vector<Entry>& entries, const Entry& pending, bool pending_active) {
        saved.erase(std::remove_if(saved.begin(), saved.end(),
                                   [&](const Saved& s) {
                                       for (auto& e : entries)
                                           if (same(e.id, s.id)) return false;
                                       return !(pending_active && same(pending.id, s.id));
                                   }),
                    saved.end());
    }
    Saved* find(const Identity& id) {
        for (auto& s : saved)
            if (same(s.id, id)) return &s;
        return nullptr;
    }
    // One observation per check. Values only; a different client object at the id is not read further.
    Observation observe(uint32_t target, const Track& t) {
        Observation o;
        auto c = kja_cb_native::creature(kja_cb_native::server(), target);
        if (c) {
            o.server = true;
            o.server_area = at<uint32_t>(c, 0x90);
            o.hp = kja_cb_native::hp(c);
        }
        auto cc = client_of(target);
        if (!cc) return o;
        o.client = true;
        o.client_obj = cc;
        if (cc != t.client_obj) return o;
        o.client_area = at<uintptr_t>(cc, 0x20); // CSWCArea* (compare-only), the AddCorpse receiver in 0x807730
        if (auto g = gob_of(cc)) {
            o.gob = g;
            o.model = at<uintptr_t>(g, 0x84);
            o.root = at<uintptr_t>(g, 0x98);
        }
        o.bag = at<uint32_t>(cc, 0x3f4); // body bag client id, written by event 0xB (0x56efd0) before RemoveFromArea
        o.ring = corpse_ring(o.client_area, target | 0x80000000u);
        return o;
    }
    bool current(const Identity& id, Check& k) {
        k = Check{};
        auto* s = find(id);
        if (!s) {
            k.why = Why::Identity;
            return false;
        }
        k.phase = s->track.phase;
        if (GetCurrentThreadId() != thread) {
            k.why = Why::Thread;
            return false;
        }
        const auto o = observe(id.target, s->track);
        const bool ok = follow(s->track, o, follow_corpse, k);
        if (k.rebound) {
            ++rebinds;
            if (diag)
                diag("DISM04 rebind target=%08x phase=client_corpse ring=%d bag=%08x client=%d ok=%d why=%s", id.target,
                     int(o.ring), o.bag, int(o.client), int(ok), why_name(k.why));
        }
        if (k.ring_changed) {
            if (s->track.ring) ++ring_ins;
            if (diag)
                diag("DISM04 ring target=%08x in=%d phase=%u", id.target, int(s->track.ring), unsigned(s->track.phase));
        }
        if (k.area_detached && diag)
            diag("DISM04 area_detached target=%08x phase=%u ok=%d", id.target, unsigned(s->track.phase), int(ok));
        if (k.bag_refused) {
            ++bag_refusals;
            if (diag)
                diag("DISM04 rebind refused target=%08x reason=bag_unqualified bag=%08x", id.target, s->track.bag);
        }
        return ok;
    }
    bool current(const Identity& id) {
        Check k;
        return current(id, k);
    }
    // The Gob the hide/patch paths follow this tick (phase 0/1: the remembered client creature's Gob; else none).
    uintptr_t source_gob(const Identity& id) {
        auto* s = find(id);
        if (!s || s->track.phase > 1) return 0;
        auto cc = client_of(id.target);
        if (!cc || cc != s->track.client_obj) return 0;
        return gob_of(cc);
    }
    bool remember(Identity& id, bool droid_live53 = false) {
        auto cc = client_of(id.target);
        auto g = gob_of(cc);
        if (!g) return false;
        id.model_token = at<uintptr_t>(g, 0x84);
        if (saved.size() >= 128) return false;
        Saved s{id, g, at<uintptr_t>(g, 0x84), at<uintptr_t>(g, 0x98), at<uint8_t>(g, 0x192), false};
        s.track.area = id.area;
        s.track.client_obj = cc;
        s.track.client_area = at<uintptr_t>(cc, 0x20);
        s.track.gob = s.gob;
        s.track.model = s.model;
        s.track.root = s.root;
        s.track.droid_live53 = droid_live53;
        saved.push_back(s);
        return true;
    }
    bool validate(const Identity& id, const Profile& p) {
        if (!current(id)) return false;
        auto g = source_gob(id);
        std::string model;
        std::vector<Node> nodes;
        if (!name(g, model) || model != p.model || !tree(g, nodes) || hierarchy(nodes) != p.hierarchy) return false;
        if (!resource(p.model, false, p.source_bytes, p.source_sha) ||
            !resource(p.model, true, p.source_mdx_bytes, p.source_mdx_sha))
            return false;
        std::vector<const Asset*> assets{&p.part};
        if (!p.subtree)
            assets.push_back(&p.body);
        else if (p.has_patch)
            assets.push_back(&p.patch);
        for (auto* a : assets)
            if (!resource(a->name, false, a->mdl_bytes, a->mdl_sha) ||
                !resource(a->name, true, a->mdx_bytes, a->mdx_sha))
                return false;
        if (p.subtree) {
            std::vector<uintptr_t> parts;
            if (!hide_parts(nodes, p, parts)) return false;
        }
        return true;
    }
    bool ground(const Identity& id, V p, float& z) {
        kja_vert_native::Query q{thread, actor, id.area};
        kja_vert::Surface s{};
        if (!q.project({p.x, p.y, p.z}, 0, s)) return false;
        z = s.point.z;
        return true;
    }
    uint32_t create(const Asset& a, bool, const Identity&, V p) {
        creating_id = 0;
        auto id = kja_vfx_native::make(a.name.c_str(), {p.x, p.y, p.z}, {1, 0, 0}, 0, corpse_visual_lease_ms);
        creating_id = id;
        auto g = visual_gob(id);
        if (!g) {
            if (id) kja_vfx_native::destroy(id);
            return 0;
        }
        at<uint8_t>(g, 0x192) = 0;
        creating_id = 0;
        return id;
    }
    bool transfer(uintptr_t source, uintptr_t destination, const Profile& p, bool detached,
                  Frozen* frozen_out = nullptr) {
        std::vector<Node> src, dst;
        if (!tree(source, src) || !tree(destination, dst)) return false;
        const bool generated_dismall02 = dismall02_generated_profile(p);
        std::vector<int> original_ordinal;
        if (generated_dismall02) {
            original_ordinal.assign(dst.size(), -1);
            int current_ordinal = 0;
            for (size_t i = 0; i < dst.size(); ++i) {
                const auto& node = dst[i];
                const int source_parent = node.parent_index < 0 ? -1 : original_ordinal[node.parent_index];
                if (node.name.rfind("kja_cap", 0) == 0) {
                    if (source_parent < 0) return false;
                    continue;
                }
                if ((node.parent_index >= 0 && source_parent < 0) || static_cast<size_t>(current_ordinal) >= src.size())
                    return false;
                const auto& existing = src[current_ordinal];
                if (existing.name != node.name || existing.parent_index != source_parent) return false;
                original_ordinal[i] = current_ordinal++;
            }
            if (static_cast<size_t>(current_ordinal) != src.size()) return false;
        }
        std::map<std::string, Node> by;
        if (!generated_dismall02) {
            if (p.node_map.empty()) {
                for (auto& n : src)
                    if (!by.emplace(n.name, n).second) return false;
            } else
                for (auto& item : p.node_map) {
                    if (item.second >= src.size()) return false;
                    by.emplace(item.first, src[item.second]);
                }
        }
        for (size_t i = 0; i < dst.size(); ++i) {
            auto& n = dst[i];
            const Node* source_node = nullptr;
            if (generated_dismall02) {
                if (original_ordinal[i] >= 0) source_node = &src[original_ordinal[i]];
            } else if (n.parent_index < 0)
                source_node = &src[0];
            else {
                auto it = by.find(n.name);
                if (it != by.end()) source_node = &it->second;
            }
            if (!source_node) {
                if (n.name.rfind("kja_cap", 0) != 0) return false;
                continue;
            }
            auto t = at<kja_pose::PartTRS>(source_node->part, 8);
            if (!kja_pose::unit_trs(t)) return false;
            if (detached && n.parent_index == 0) {
                t.p[0] -= p.pivot.x;
                t.p[1] -= p.pivot.y;
                t.p[2] -= p.pivot.z;
            }
            at<kja_pose::PartTRS>(n.part, 8) = t;
            if (frozen_out) frozen_out->locals.push_back({n.name, t});
        }
        return true;
    }
    // (replaces the DISM13L attachment_safe; same native walk, read-only). Every attachment (CAurBehaviorAttach,
    // handler fn 0x5045e0, behaviour +0x10 child Gob / +0x14 parent / +0x18 attach Part) whose attach Part has the cut
    // joint as an ancestor-or-self is classified by kja_dism13m::classify; only the victim's own equipped weapon at
    // rhand/lhand may travel. Head/waist still require integrated profiles (paired heads/items); never leave floating
    // attachments.
    struct GuardInfo {
        bool safe = false;
        const char* why = "ok";
        std::string child = "-", node = "-";
        const char* equipped = "no";
        unsigned carried = 0;
        unsigned native_impacts = 0;
        Carried carry[3];
    };
    GuardInfo last_guard;
    // Hand 2 = the separate head model on headhook (decapitation, waist): copied onto the piece, hidden on the corpse.
    static const char* part_name(uintptr_t part) {
        auto node = part ? at<uintptr_t>(part, 4) : 0;
        return node ? reinterpret_cast<const char*(__thiscall*)(uintptr_t)>(0x44b350)(node) : nullptr;
    }
    static std::string model_of(uintptr_t g) {
        std::string s;
        if (!name(g, s)) s = "-";
        return s;
    }
    // The victim's equipped weapon item Gobs: slot 0x10 right, 0x20 left (enemy_native_ENEMY01_v002.h client_item
    // recipe), item +0x14 id check (FPWEAPON01), animation +0x78 vtbl+8 (0xff) -> Gob (blade_native_STANCE01_v003.h),
    // CResRef at item +0x128 (FPWEAPON01).
    static bool equipped_items(uint32_t target, uintptr_t gobs[2], std::string resrefs[2]) {
        gobs[0] = gobs[1] = 0;
        const auto cc = client_of(target);
        const auto app = at<uintptr_t>(0xa1b4a4);
        const auto cl = app ? at<uintptr_t>(app, 4) : 0;
        if (!cc || !cl) return false;
        bool resolved = true;
        for (int k = 0; k < 2; ++k) {
            const uint32_t id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t, int)>(0x76e610)(cc, k ? 0x20 : 0x10);
            if (id == KJA_ITEM_NONE) continue;
            const uintptr_t item = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x73f530)(cl, id);
            if (!item || at<uint32_t>(item, 0x14) != id) {
                resolved = false;
                continue;
            }
            const auto anim = at<uintptr_t>(item, 0x78);
            if (!anim || !at<uintptr_t>(anim)) {
                resolved = false;
                continue;
            }
            gobs[k] = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(at<uintptr_t>(at<uintptr_t>(anim), 8))(
                anim, 0xff);
            char ref[17]{};
            memcpy(ref, reinterpret_cast<const void*>(item + 0x128), 16);
            resrefs[k] = lower(std::string(ref));
            if (!gobs[k]) resolved = false;
        }
        return resolved;
    }
    static bool carries(uintptr_t g) {
        auto handlers = at<uintptr_t>(g, 0x1bc);
        int count = at<int>(g, 0x1c0);
        if (count < 0 || count > 512 || (count && !handlers)) return true;
        for (int i = 0; i < count; ++i) {
            auto h = at<uintptr_t>(handlers, i * 4);
            if (!h || at<uintptr_t>(h, 0x20) != 0x5045e0) continue;
            auto b = at<uintptr_t>(h, 0x24);
            if (b && at<uintptr_t>(b, 0x14) == g) return true;
        }
        return false;
    }
    // The weapon's direct sub-Gobs (behaviour parent == g). -1 when the list is unreadable, holds more than 4, or a
    // sub-Gob carries Gobs.
    static int subs(uintptr_t g, uintptr_t out[4]) {
        auto handlers = at<uintptr_t>(g, 0x1bc);
        int count = at<int>(g, 0x1c0);
        if (count < 0 || count > 512 || (count && !handlers)) return -1;
        int n = 0;
        for (int i = 0; i < count; ++i) {
            auto h = at<uintptr_t>(handlers, i * 4);
            if (!h || at<uintptr_t>(h, 0x20) != 0x5045e0) continue;
            auto b = at<uintptr_t>(h, 0x24);
            if (!b || at<uintptr_t>(b, 0x14) != g) continue;
            const auto child = at<uintptr_t>(b, 0x10);
            if (!child || child == g || carries(child)) return -1;
            bool dup = false;
            for (int k = 0; k < n; ++k) dup = dup || out[k] == child;
            if (!dup) {
                if (n >= 4) return -1;
                out[n++] = child;
            }
        }
        return n;
    }
    bool attachment_check(uintptr_t source, uint32_t target, const Profile& p, GuardInfo& g) {
        g = GuardInfo{};
        if ((p.limb == 1 || p.limb == 6) && !p.integrated) {
            g.why = "paired_head_or_items";
            return false;
        }
        auto handlers = at<uintptr_t>(source, 0x1bc);
        int count = at<int>(source, 0x1c0);
        if (count < 0 || count > 512) {
            g.why = "handler_count";
            return false;
        }
        uintptr_t items[2]{};
        std::string refs[2];
        bool items_read = false, equipment_resolved = false;
        kja_dism13m::Guard agg;
        int head355 = 0;
        for (int i = 0; i < count; ++i) {
            auto h = at<uintptr_t>(handlers, i * 4);
            if (!h || at<uintptr_t>(h, 0x20) != 0x5045e0) continue;
            auto behavior = at<uintptr_t>(h, 0x24);
            if (!behavior || at<uintptr_t>(behavior, 0x14) != source) continue;
            const auto ap = at<uintptr_t>(behavior, 0x18);
            bool distal = false;
            uintptr_t part = ap;
            for (unsigned depth = 0; part && depth < 128; ++depth) {
                auto nm = part_name(part);
                if (nm && lower(nm) == p.joint) {
                    distal = true;
                    break;
                }
                part = at<uintptr_t>(part, 0x3c);
            }
            if (!distal && part) {
                g.why = "attach_depth";
                return false;
            } // An unterminated parent walk refuses
            if (!distal) continue;
            const auto child = at<uintptr_t>(behavior, 0x10);
            const char* hook_raw = part_name(ap);
            const std::string hook = hook_raw ? lower(std::string(hook_raw)) : std::string("-");
            if (!items_read && kja_dism13m::config.weapon_limbs) {
                equipment_resolved = equipped_items(target, items, refs);
                items_read = true;
            }
            kja_dism13m::AttachObs o;
            o.distal = true;
            o.hook_rhand = hook == "rhand";
            o.hook_lhand = hook == "lhand";
            o.child_right_item = child && child == items[0];
            o.child_left_item = child && child == items[1];
            uintptr_t sub[4]{};
            const int sub_n = child ? subs(child, sub) : -1;
            o.child_deep_attachments = sub_n < 0;
            if (hook == "headhook" && child && sub_n >= 0 && head355 == 0 && g.carried < 3 &&
                dismall02_generated_profile(p)) {
                const auto head_model = model_of(child);
                if (resref(head_model)) {
                    head355 = 1;
                    auto& c = g.carry[g.carried++];
                    c = Carried{};
                    c.hand = 2;
                    c.gob = child;
                    c.model = at<uintptr_t>(child, 0x84);
                    c.root = at<uintptr_t>(child, 0x98);
                    c.hook = hook;
                    c.resref = head_model;
                    c.model_name = head_model;
                    c.sub_n = unsigned(sub_n);
                    for (int k = 0; k < sub_n; ++k) {
                        c.sub[k] = sub[k];
                        c.sub_model[k] = at<uintptr_t>(sub[k], 0x84);
                        c.sub_root[k] = at<uintptr_t>(sub[k], 0x98);
                    }
                    g.child = head_model;
                    g.node = hook;
                    continue;
                }
            }
            if (hook == "impact" && child && sub_n == 0 && equipment_resolved &&
                kja_dism_impact::native_impact(hook.c_str(), model_of(child).c_str(), sub_n, equipment_resolved,
                                               o.child_right_item || o.child_left_item)) {
                ++g.native_impacts;
                continue;
            }
            const auto v = kja_dism13m::classify(o, kja_dism13m::config.weapon_limbs);
            kja_dism13m::add(agg, v);
            if (v == kja_dism13m::Verdict::Unqualified || !agg.safe) {
                g.why = v == kja_dism13m::Verdict::Unqualified
                            ? ((o.child_right_item || o.child_left_item) && o.child_deep_attachments
                                   ? "weapon_deep_attachments"
                                   : "unqualified_attachment")
                            : "duplicate_hand";
                g.child = child ? model_of(child) : "-";
                g.node = hook;
                g.equipped = o.child_right_item ? "right" : o.child_left_item ? "left" : "no";
                return false;
            }
            const int hand = v == kja_dism13m::Verdict::CarryRight ? 0 : 1;
            auto& c = g.carry[g.carried++];
            c = Carried{};
            c.hand = hand;
            c.gob = child;
            c.model = at<uintptr_t>(child, 0x84);
            c.root = at<uintptr_t>(child, 0x98);
            c.hook = hook;
            c.resref = refs[hand];
            c.model_name = model_of(child);
            c.sub_n = unsigned(sub_n);
            for (int k = 0; k < sub_n; ++k) {
                c.sub[k] = sub[k];
                c.sub_model[k] = at<uintptr_t>(sub[k], 0x84);
                c.sub_root[k] = at<uintptr_t>(sub[k], 0x98);
            }
            g.child = c.model_name;
            g.node = hook;
            g.equipped = hand ? "left" : "right";
        }
        g.safe = true;
        return true;
    }
    // The copy never shows a blade (JKA: blade off on the severed limb). Our own visual only.
    static unsigned hide_blades(uintptr_t g) {
        std::vector<Node> nodes;
        if (!tree(g, nodes)) return 0;
        unsigned n = 0;
        for (auto& x : nodes) {
            auto node = at<uintptr_t>(x.part, 4);
            if (node && (at<uint16_t>(node) & 0x800) && at<uint8_t>(x.part, 0x2c)) {
                at<uint8_t>(x.part, 0x2c) = 0;
                ++n;
            }
        }
        return n;
    }
    // The weapon copies follow the part's hook node: world = part Gob (draw origin, drop orientation) o hook transform.
    void place_weapons(const Entry& e, V origin) {
        auto* s = find(e.id);
        if (!s) return;
        for (unsigned k = 0; k < 3; ++k) {
            const auto& c = s->carried[k];
            if (!c.copy || !c.posed || e.weapon[k] != c.copy) continue;
            auto w = kja_vfx_native::projectile(c.copy);
            if (!w) continue;
            const V world = origin + rotate(e.drop.orientation, c.hand_p);
            kja_vfx_native::position(w, {world.x, world.y, world.z});
            at<uint32_t>(w, 0x120) = corpse_visual_lease_ms;
        }
    }
    bool attach(Entry& e) {
        if (!current(e.id)) return false;
        auto source = source_gob(e.id), b = e.body ? visual_gob(e.body) : 0, l = visual_gob(e.part);
        if (!source || (e.body && !b) || !l) return false;
        if (b) copy_world(b, source);
        memcpy(ptr(l + 0xb0), ptr(source + 0xb0), 16);
        GuardInfo guard;
        if (!attachment_check(source, e.id.target, *e.profile, guard)) {
            last_guard = guard;
            return false;
        }
        if (guard.native_impacts && diag)
            diag("DISMHIT226 attach victim=%08x limb=%u cosmetic=%u owner=native", e.id.target, e.profile->limb,
                 guard.native_impacts);
        Frozen f;
        f.id = e.part;
        if ((b && !transfer(source, b, *e.profile, false)) || !transfer(source, l, *e.profile, true, &f)) return false;
        if (!e.profile->posed) return false; // old profiles cannot use a bind-pose floor silently
        std::vector<Node> nodes;
        if (!tree(l, nodes)) return false;
        std::vector<kja_pose::T> transforms;
        std::vector<float> scales;
        std::map<std::string, size_t> by;
        for (auto& n : nodes) {
            auto local = at<kja_pose::PartTRS>(n.part, 8);
            if (!kja_pose::unit_trs(local)) return false;
            auto t = kja_pose::from_native(local);
            float scale = local.scale;
            if (n.parent_index >= 0) {
                t.p = t.p * scales[n.parent_index];
                t = kja_pose::mul(transforms[n.parent_index], t);
                scale *= scales[n.parent_index];
            }
            if (!by.emplace(n.name, transforms.size()).second) return false;
            transforms.push_back(t);
            scales.push_back(scale);
        }
        std::vector<V> points;
        V posed_com{};
        float mass = 0;
        for (auto& box : e.profile->bounds) {
            auto it = by.find(box.node);
            if (it == by.end()) return false;
            auto index = it->second;
            auto center =
                kja_pose::rotate(transforms[index], {box.centroid.x * scales[index], box.centroid.y * scales[index],
                                                     box.centroid.z * scales[index]}) +
                transforms[index].p;
            float weight = box.mass * scales[index] * scales[index];
            mass += weight;
            posed_com = posed_com + V{float(center.x), float(center.y), float(center.z)} * weight;
            for (auto v : corners(box)) {
                auto x = kja_pose::rotate(transforms[index],
                                          {v.x * scales[index], v.y * scales[index], v.z * scales[index]}) +
                         transforms[index].p;
                points.push_back({float(x.x), float(x.y), float(x.z)});
            }
        }
        // Exact exported vertex samples use the same <=4 LBS influences as the native skin. This eliminates float
        // caused by loose bone envelopes.
        if (!e.profile->samples.empty()) {
            points.clear();
            posed_com = {};
            mass = 0;
            for (auto& sample : e.profile->samples) {
                V point{};
                for (auto& influence : sample.influences) {
                    auto it = by.find(influence.node);
                    if (it == by.end()) return false;
                    auto index = it->second;
                    auto v = influence.local;
                    auto x = kja_pose::rotate(transforms[index],
                                              {v.x * scales[index], v.y * scales[index], v.z * scales[index]}) +
                             transforms[index].p;
                    point = point + V{float(x.x), float(x.y), float(x.z)} * influence.weight;
                }
                points.push_back(point);
                mass += sample.mass;
                posed_com = posed_com + point * sample.mass;
            }
        }
        auto q = at<kja_pose::PartTRS>(at<uintptr_t>(source, 0x98), 8);
        (void)q;
        float* qg = (float*)(source + 0xb0);
        if (!std::isfinite(mass) || mass <= 0) return false;
        posed_com = posed_com * (1 / mass);
        if (!pose_drop(e.drop, std::move(points), {qg[1], qg[2], qg[3], qg[0]}, &posed_com)) return false;
        if (e.drop.checked52 && e.profile->mechanical) witnesses52(e.drop);
        if (e.drop.checked52 && !e.profile->mechanical) {
            V away = e.drop.position - e.drop.torso52;
            away.z = 0;
            if (dot(away, away) < .01f) {
                away = e.drop.point52 - e.drop.torso52;
                away.z = 0;
            }
            V blade = e.drop.blade52;
            if (dot(away, away) < .01f && dot(blade, blade) > 0) away = blade;
            const auto seed = kja_dism13m::mix(e.id.target ^ (e.sequence * 2654435761u));
            auto direction = kja_dism13m::launch(e.profile->limb, away.x, away.y, 0, 0, seed, 100);
            const V outward{direction.vx, direction.vy, 0};
            if (dot(blade, blade) > 0) {
                if (dot(blade, outward) < 0) blade = blade * (-1.f);
                away = outward * (.65f / kja_dism13m::launch_speed(e.profile->limb)) + blade * .35f;
            } else
                away = outward;
            direction = kja_dism13m::launch(e.profile->limb, away.x, away.y, 0, 0, seed, kja_dism13m::config.speed_pct);
            e.drop.velocity = {direction.vx, direction.vy, float(lift52_cm_s) * .01f};
            e.drop.spin_axis = {direction.ax, direction.ay, direction.az};
            e.drop.spin = direction.spin_rad;
            witnesses52(e.drop);
        }
        if (texture_keep) {
            auto* saved_source = find(e.id);
            if (!saved_source) return false;
            bool native_fault = false;
            const char* why = "context";
            const bool log_texture = diag && kja_dism13m::config.detail_log;
            kja_dismtex::Detail detail;
            const kja_dismtex::Options options{kja_dism13m::config.tex_noop, kja_dism13m::config.tex_pristine,
                                               log_texture};
            LARGE_INTEGER begin{}, end{}, frequency{};
            const bool timed = log_texture && QueryPerformanceFrequency(&frequency) && frequency.QuadPart > 0 &&
                               QueryPerformanceCounter(&begin);
            const bool kept =
                kja_dismtex::copy(e.id.target, e.body, e.part, *e.profile, thread, texture_exact, current(e.id),
                                  saved_source->appearance, native_fault, why, detail, options);
            if (log_texture) {
                const bool has_elapsed = timed && QueryPerformanceCounter(&end) && end.QuadPart >= begin.QuadPart;
                const double elapsed_ms =
                    has_elapsed ? 1000.0 * double(end.QuadPart - begin.QuadPart) / double(frequency.QuadPart) : -1.0;
                diag("DISMTEX240 handoff id=%08x limb=%u body=%s part=%s kept=%d why=%s elapsed_ms=%.3f", e.id.target,
                     e.profile->limb,
                     e.body ? (e.profile->subtree ? e.profile->patch.name.c_str() : e.profile->body.name.c_str()) : "-",
                     e.profile->part.name.c_str(), int(kept), why, elapsed_ms);
                kja_dismtex::log_binding_differences(diag, e.id.target, "body", detail.body_bindings);
                kja_dismtex::log_binding_differences(diag, e.id.target, "part", detail.part_bindings);
            }
            if (strcmp(detail.term, "ok") != 0 && diag && kja_dism13m::config.detail_log)
                diag(
                    "DISMTEX13M %s id=%08x model=%s role=%s node=%s source_node=%s term=%s route=%s mismatched=%u pairs=%u bindings_equal=%d unequal_slots=%u variant_slots=%u src_state=%s dst_state=%s",
                    kept ? "route" : "refuse", e.id.target, e.profile->model.c_str(), detail.role, detail.node.c_str(),
                    detail.source_node.empty() ? "-" : detail.source_node.c_str(), detail.term, detail.route,
                    detail.mismatched, detail.pairs, int(detail.bindings_equal), detail.unequal_slots,
                    detail.variant_slots, kja_dismtex::state_text(detail.src_state).c_str(),
                    kja_dismtex::state_text(detail.dst_state).c_str());
            if (kept) {
                if (!strcmp(detail.route, "noop"))
                    ++kja_dism13m::stats.tex_noop;
                else if (!strcmp(detail.route, "pristine"))
                    ++kja_dism13m::stats.tex_pristine;
            } else
                ++kja_dism13m::stats.tex_refused;
            if (!kept) {
                if (native_fault) pose_probe_bad = true;
                if (diag)
                    diag("DISMTEX refuse id=%08x model=%s reason=%s fault=%d", e.id.target, e.profile->model.c_str(),
                         why, int(native_fault));
                if (native_fault || !dismall02_generated_profile(*e.profile)) return false;
                saved_source->appearance = {};
                saved_source->appearance.own355 = true; // The part keeps its own textures
            }
        }
        // Carried weapons travel with the part (copy at the part's own hook node; source weapon hidden per pass).
        if (guard.carried) {
            auto* rec = find(e.id);
            if (!rec) return false;
            for (unsigned k = 0; k < guard.carried && k < 3; ++k) {
                auto c = guard.carry[k];
                const auto it = by.find(c.hook);
                if (it != by.end()) {
                    const auto& t = transforms[it->second];
                    float q[4];
                    kja_pose::to_quat(t, q);
                    c.hand_p = {float(t.p.x), float(t.p.y), float(t.p.z)};
                    c.hand_q = normalized(Q{q[0], q[1], q[2], q[3]});
                    c.posed = true;
                }
                if (c.posed && resref(c.resref)) {
                    creating_id = 0;
                    const auto id = kja_vfx_native::make(c.resref.c_str(),
                                                         {e.drop.position.x, e.drop.position.y, e.drop.position.z},
                                                         {1, 0, 0}, 0, corpse_visual_lease_ms);
                    creating_id = id;
                    const auto wg = id ? visual_gob(id) : 0;
                    if (wg) {
                        at<uint8_t>(wg, 0x192) = 0;
                        c.copy = id;
                        e.weapon[k] = id;
                        ++kja_dism13m::stats.copies;
                    } else {
                        if (id) kja_vfx_native::destroy(id);
                        ++kja_dism13m::stats.copy_failed;
                    }
                    creating_id = 0;
                } else
                    ++kja_dism13m::stats
                          .copy_failed; // the source weapon is still hidden: it leaves with the limb, never floats
                rec->carried[k] = c;
            }
            rec->carried_n = guard.carried;
            e.carried = guard.carried;
            kja_dism13m::stats.carried += guard.carried;
        }
        frozen.push_back(std::move(f));
        return true;
    }
    bool hide(const Identity& id) {
        if (!current(id)) return false;
        auto* s = find(id);
        if (!s) return false;
        s->hidden = true;
        return true;
    }
    void restore(const Identity& id) {
        if (auto* s = find(id)) s->hidden = false;
    }
    void destroy(uint32_t id) {
        if (!id) return;
        kja_vfx_native::destroy(id);
        frozen.erase(std::remove_if(frozen.begin(), frozen.end(), [&](const Frozen& f) { return f.id == id; }),
                     frozen.end());
    }
    unsigned shadows_on = 0, shadows_refused = 0;
    void shadow(uintptr_t g) {
        // Exact qualified Gob::TurnOnShadows (vtbl+0xC0 -> 0x00459870 writes uint16 Gob+0xEE=1); never a guessed field
        // write.
        if (at<uintptr_t>(at<uintptr_t>(g), 0xc0) != 0x459870) {
            ++shadows_refused;
            return;
        }
        vf<void(__thiscall*)(uintptr_t)>(g, 0xc0)(g);
        if (at<uint16_t>(g, 0xee) == 1)
            ++shadows_on;
        else
            ++shadows_refused;
    }
    bool publish(const Entry& e) {
        auto b = e.body ? visual_gob(e.body) : 0, p = visual_gob(e.part);
        if ((e.body && !b) || !p) return false;
        if (b) {
            at<uint8_t>(b, 0x192) = 1;
            shadow(b);
        }
        at<uint8_t>(p, 0x192) = 1;
        shadow(p);
        for (auto w : e.weapon)
            if (w)
                if (auto wg = visual_gob(w)) {
                    at<uint8_t>(wg, 0x192) = 1;
                    shadow(wg);
                }
        return true;
    }
    bool move(Entry& e) {
        if (!current(e.id)) return false;
        auto b = e.body ? kja_vfx_native::projectile(e.body) : 0, p = e.part ? kja_vfx_native::projectile(e.part) : 0;
        if ((e.body && !b) || (e.part && !p)) {
            if (diag)
                diag("DISM52 result=visual_missing victim=%08x gen=%u cut_seq=%u body=%d part=%d", e.id.target,
                     e.id.generation, e.sequence, int(!e.body || b), int(!e.part || p));
            return false;
        }
        if (texture_keep) {
            auto* s = find(e.id);
            bool native_fault = false;
            if (!s || !kja_dismtex::verify(e.body, e.part, s->appearance, native_fault)) {
                if (native_fault) pose_probe_bad = true;
                // A texture-binding drift no longer removes the cut limb (creature limbs vanished 0.3 s after the cut).
                static uint32_t drift31 = 0;
                if (s && !native_fault) {
                    if (drift31 != e.id.target && diag)
                        diag("DISMTEX drift id=%08x reason=binding_changed kept_limb=1", e.id.target);
                    drift31 = e.id.target;
                } else {
                    if (diag)
                        diag("DISMTEX refuse id=%08x reason=binding_changed fault=%d", e.id.target, int(native_fault));
                    return false;
                }
            }
        }
        auto source = source_gob(e.id);
        if (b && !source) return false;
        if (b) kja_vfx_native::position(b, at<kja_vec3>(source, 0xa4));
        if (p && kja_mdrag13s1::rag01_enabled) rag01_move(e);
        if (p) {
            auto origin = draw_origin(e.drop);
            kja_vfx_native::position(p, {origin.x, origin.y, origin.z});
            at<uint32_t>(p, 0x120) = corpse_visual_lease_ms;
            if (e.carried) place_weapons(e, origin);
        }
        if (b) at<uint32_t>(b, 0x120) = corpse_visual_lease_ms;
        return true;
    }
    void skin(uintptr_t g, const std::vector<Entry>& entries) {
        for (auto& e : entries) {
            // A weapon copy takes the part's orientation composed with the hook node's (written at skin, like the
            // part).
            for (unsigned k = 0; k < 3; ++k)
                if (e.weapon[k] && g == visual_gob(e.weapon[k])) {
                    auto* s = find(e.id);
                    if (!s) return;
                    auto& c = s->carried[k];
                    if (!c.blades_hidden) {
                        c.blades_hidden = true;
                        const unsigned n = hide_blades(g);
                        if (diag && kja_dism13m::config.detail_log)
                            diag("DISM13M weapon_copy target=%08x hand=%s resref=%s model=%s blades_hidden=%u",
                                 e.id.target, k ? "left" : "right", c.resref.c_str(), c.model_name.c_str(), n);
                    }
                    const Q q = normalized(qmul(e.drop.orientation, c.hand_q));
                    float* o = (float*)(g + 0xb0);
                    o[0] = q.w;
                    o[1] = q.x;
                    o[2] = q.y;
                    o[3] = q.z;
                    return;
                }
            // The limb part re-poses from its own frozen locals and never needs the corpse identity, so the limb on the
            // floor survives the corpse's static-pose hand-off; the tick still disposes on a real mismatch.
            if (e.part && g == visual_gob(e.part)) {
                std::vector<Node> nodes;
                if (!tree(g, nodes)) return;
                for (auto& f : frozen)
                    if (f.id == e.part) {
                        // DISM03b dossier absent at intake: write after Update, at skin.
                        float* q = (float*)(g + 0xb0);
                        if (f.probe_written && !f.probe_read) {
                            f.probe_read = true;
                            if (diag)
                                diag("DISM04 rest_q target=%08x wrote=%.4f,%.4f,%.4f,%.4f read=%.4f,%.4f,%.4f,%.4f",
                                     e.id.target, f.wrote.w, f.wrote.x, f.wrote.y, f.wrote.z, q[0], q[1], q[2], q[3]);
                            float error = quaternion_error(f.wrote, {q[1], q[2], q[3], q[0]});
                            if (error > 1e-4f) {
                                pose_probe_bad = true;
                                if (diag)
                                    diag("DISM04 rest_q mismatch target=%08x max_error=%.9g; rollback next tick",
                                         e.id.target, error);
                                return;
                            }
                        }
                        auto desired = e.drop.orientation;
                        q[0] = desired.w;
                        q[1] = desired.x;
                        q[2] = desired.y;
                        q[3] = desired.z;
                        if (!f.probe_written) {
                            f.wrote = desired;
                            f.probe_written = true;
                        }
                        for (auto& n : nodes)
                            for (auto& t : f.locals)
                                if (n.name == t.first) at<kja_pose::PartTRS>(n.part, 8) = t.second;
                        if (kja_mdrag13s1::rag01_enabled) rag01_limb(e, g);
                    }
                return;
            }
            if (e.body && g == visual_gob(e.body)) {
                if (!current(e.id)) return;
                auto source = source_gob(e.id);
                if (!source) return;
                auto* record = find(e.id);
                auto scene = at<uintptr_t>(source, 0x94);
                if (record && !record->source_warned && scene &&
                    at<uint32_t>(source, 0x1b8) != at<uint32_t>(scene, 0x50)) {
                    record->source_warned = true;
                    if (diag) diag("DISM04 source not animated target=%08x", e.id.target);
                }
                if (kja_mdrag13s1::pose_source)
                    kja_mdrag13s1::pose_source(source); // pose source even when mirror draws first
                if (kja_mdrag13s1::rag01_enabled) rag01_body(source);
                transfer(source, g, *e.profile, false);
                return;
            }
        }
    }
};
struct Backend : BackendImpl {
    bool fault = false;
    bool current(const Identity& id) {
        __try {
            return BackendImpl::current(id);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault = true;
            return false;
        }
    }
    bool current(const Identity& id, Check& k) {
        __try {
            return BackendImpl::current(id, k);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault = true;
            k.why = Why::Fault;
            return false;
        }
    }
    bool validate(const Identity& id, const Profile& p) {
        __try {
            return BackendImpl::validate(id, p);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault = true;
            return false;
        }
    }
    bool ground(const Identity& id, V p, float& z) {
        __try {
            return BackendImpl::ground(id, p, z);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault = true;
            return false;
        }
    }
    uint32_t create(const Asset& a, bool body, const Identity& id, V p) {
        __try {
            return BackendImpl::create(a, body, id, p);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault = true;
            destroy(creating_id);
            creating_id = 0;
            return 0;
        }
    }
    bool attach(Entry& e) {
        __try {
            return BackendImpl::attach(e);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault = true;
            return false;
        }
    }
    bool hide(const Identity& id) {
        __try {
            return BackendImpl::hide(id);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault = true;
            return false;
        }
    }
    bool publish(const Entry& e) {
        __try {
            return BackendImpl::publish(e);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault = true;
            return false;
        }
    }
    bool move(Entry& e) {
        __try {
            return BackendImpl::move(e);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault = true;
            return false;
        }
    }
    void restore(const Identity& id) {
        __try {
            BackendImpl::restore(id);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault = true;
        }
    }
    void destroy(uint32_t id) {
        __try {
            BackendImpl::destroy(id);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault = true;
        }
    }
};
inline Runtime<Backend> runtime;
inline bool faulted = false;
inline uint64_t last_tick = 0;
// All model/part reads happen on the existing qualified game thread. A cap's center and axis are exported in its source
// joint's local coordinates.
inline double (*rag01_score)(uint32_t, const kja_cut_event&, const Profile&, kja_vec3&, kja_vec3&,
                             kja_vec3&) = [](uint32_t, const kja_cut_event&, const Profile&, kja_vec3&, kja_vec3&,
                                             kja_vec3&) -> double { return std::numeric_limits<double>::infinity(); };
inline void (*rag01_split)(uint32_t, const kja_cut_event&, const Profile&) = [](uint32_t, const kja_cut_event&,
                                                                                const Profile&) {};
inline bool exact_profile(const Profile& p, const std::string& label, const std::string& model) {
    return p.model == model && p.built && p.reviewed && rag01_has_cap &&
           (!p.mechanical || (mechanical_exact_ready && mechanical_exact_ready(p))) &&
           kja_ragdism09::exact_policy(true, kja_ragdism07::dismemberFamilies, exact_family(p), rag01_has_cap(p)) &&
           resolve(runtime.config, label, model, p.limb, &p.joint) == &p;
}
// Match explicit proximal joints. The hierarchy test keeps same-side alternates on the contact branch.
inline int seam52(unsigned limb, const std::string& joint) {
    std::string name = joint;
    if (name.size() > 2 && name.compare(name.size() - 2, 2, "_g") == 0) name.resize(name.size() - 2);
    if (limb == KJA_CUT_HEAD) return name == "neck" ? 2 : (name == "head" || name == "headhook" ? 1 : 0);
    const bool arm = limb == KJA_CUT_LEFT_ARM || limb == KJA_CUT_RIGHT_ARM;
    const bool leg = limb == KJA_CUT_LEFT_LEG || limb == KJA_CUT_RIGHT_LEG;
    if (!arm && !leg) return 0;
    const char side = limb == KJA_CUT_LEFT_ARM || limb == KJA_CUT_LEFT_LEG ? 'l' : 'r';
    if (name.empty() || name[0] != side) return 0;
    name.erase(0, 1);
    if (!name.empty() && name[0] == '_') name.erase(0, 1);
    if (arm) return name == "shoulder" ? 2 : (name == "clav" || name == "clavicle" || name == "collar" ? 1 : 0);
    return name == "hip" ? 2 : (name == "thigh" ? 1 : 0);
}
struct Promotion52 {
    const Profile* profile;
    const char* reason;
};
inline Promotion52 promote52(const Profile& original, const kja_dismloc13p::Witness52& witness, const Identity& id,
                             uintptr_t g, const char* label, const std::string& model, bool strict, bool finisher,
                             int size, unsigned radius) {
    const unsigned limb = witness.head ? KJA_CUT_HEAD : original.limb;
    if (limb < KJA_CUT_HEAD || limb > KJA_CUT_RIGHT_LEG) return {&original, "contact_part"};
    std::vector<Node> nodes;
    if (!tree(g, nodes)) return {&original, "no_live_hierarchy"};
    const auto contact = original.node_map.find(original.joint);
    if (contact == original.node_map.end() || contact->second >= nodes.size() ||
        nodes[contact->second].name != original.joint)
        return {&original, "no_contact_joint"};
    std::vector<int> parents;
    parents.reserve(nodes.size());
    for (const auto& n : nodes) parents.push_back(n.parent_index);
    const Profile* best = nullptr;
    int rank = 0;
    const char* reason = "no_reviewed_proximal";
    for (const auto& p : runtime.config.profiles) {
        if (p.limb != limb || p.model != model || p.hierarchy != original.hierarchy || p.mechanical || !p.built ||
            !p.reviewed)
            continue;
        const int next = seam52(limb, p.joint);
        if (!next || next < rank || resolve(runtime.config, label, model, limb, &p.joint) != &p) continue;
        const auto jt = p.node_map.find(p.joint);
        if (jt == p.node_map.end() || jt->second >= nodes.size() || nodes[jt->second].name != p.joint) continue;
        if (limb != KJA_CUT_HEAD && !kja_dismloc13p::ancestor(parents, int(jt->second), int(contact->second))) continue;
        if (kja_dism13m::head_reserved(limb, p.family.rfind("creature_", 0) == 0, size, radius,
                                       kja_dism13m::config.finisher_head_size,
                                       kja_dism13m::config.finisher_head_radius_cm, finisher)) {
            reason = "finisher_only";
            continue;
        }
        if (strict && !exact_profile(p, label, model)) {
            reason = "exact_profile";
            continue;
        }
        if (&p != &original) {
            BackendImpl::GuardInfo guard;
            if (!cut_faces_ready(p) || !runtime.backend.attachment_check(g, id.target, p, guard) ||
                !runtime.backend.validate(id, p)) {
                reason = "proximal_asset_or_attachment";
                continue;
            }
        }
        if (!best || next > rank || (next == rank && p.joint < best->joint)) {
            best = &p;
            rank = next;
        }
    }
    if (!best) return {&original, reason};
    return {best, best == &original ? "already_proximal" : "promoted"};
}
inline bool upper_chest52(const std::string& bone, kja_vec3 point, const std::vector<Node>& nodes,
                          const std::vector<kja_pose::T>& poses, const kja_pose::T& rotation, kja_vec3 origin) {
    if (bone == "upperchest" || bone == "upperchest_g" || bone == "upper_chest" || bone == "upper_chest_g") return true;
    if (bone != "torso" && bone != "torso_g" && bone != "chest" && bone != "chest_g" && bone != "thorax") return false;
    auto node = [&](const char* name) {
        for (size_t i = 0; i < nodes.size(); ++i)
            if (nodes[i].name == name) return int(i);
        return -1;
    };
    const int pelvis = node("pelvis_g");
    int neck = node("neck_g");
    if (neck < 0) neck = node("headhook");
    if (neck < 0) neck = node("head_g");
    if (pelvis < 0 || neck < 0) return false;
    const auto base = kja_pose::rotate(rotation, poses[pelvis].p);
    const auto up = kja_pose::rotate(rotation, poses[neck].p) - base;
    const auto relative = kja_pose::V{point.x - origin.x, point.y - origin.y, point.z - origin.z} - base;
    const double height2 = kja_pose::dot(up, up), along = kja_pose::dot(relative, up);
    return height2 > .04 && along >= .70 * height2 && along <= 1.12 * height2;
}
inline bool exact_route(const std::string& model, const std::string& label) {
    if (!kja_ragdism07::legacyProfiles) return true;
    if (!runtime.config.enabled || !kja_ragdism07::dismemberFamilies) return false;
    return std::any_of(runtime.config.profiles.begin(), runtime.config.profiles.end(),
                       [&](const Profile& p) { return exact_profile(p, label, model); });
}
inline bool resolve_query_impl(uint32_t session, const kja_cb_k2& host, const kja_cut_query::Query& q,
                               kja_cut_event& out) {
    auto no = [&](const char* why) {
        if (diag) diag("DISMEMBER query_refused target=%08x reason=%s", q.target, why);
        return false;
    };
    if (!runtime.config.enabled || faulted || runtime.backend.fault || runtime.backend.pose_probe_bad ||
        lifecycle.holding || lifecycle.torn || GetCurrentThreadId() != runtime.backend.thread)
        return no("lifecycle");
    const auto c = kja_cb_native::creature(kja_cb_native::server(), q.target);
    if (!c || at<uint32_t>(c, 0x90) != host.area_id || kja_cb_native::hp(c) > 0) return no("not_current_corpse");
    auto g = body(q.target);
    std::string model;
    std::vector<Node> nodes;
    if (!name(g, model) || !tree(g, nodes)) return no("no_model_tree");
    char label[129]{};
    kja_vfx_native::cell(ptr(kja_vfx_native::table(0x10)), at<uint16_t>(c, 0x1184), "label", label, sizeof label);
    std::vector<kja_pose::T> poses;
    std::vector<float> scales;
    for (auto& n : nodes) {
        const auto local = at<kja_pose::PartTRS>(n.part, 8);
        if (!kja_pose::unit_trs(local)) return no("pose");
        auto t = kja_pose::from_native(local);
        float scale = local.scale;
        if (n.parent_index >= 0) {
            t.p = t.p * scales[n.parent_index];
            t = kja_pose::mul(poses[n.parent_index], t);
            scale *= scales[n.parent_index];
        }
        poses.push_back(t);
        scales.push_back(scale);
    }
    const auto pos = at<kja_vec3>(g, 0xa4);
    const float* quat = (const float*)(g + 0xb0);
    auto rotation = kja_pose::quaternion(quat[1], quat[2], quat[3], quat[0]);
    kja_mesh_contact::Surface surface{};
    const bool mesh_surface =
        kja_mesh_contact::read_cut && kja_mesh_contact::read_cut(session, kja_cut_query::cut(q), surface);
    const kja_vec3 contact = mesh_surface ? surface.point : q.point;
    if (mesh_surface && diag)
        diag(
            "MESHCOLL01 cut_surface v001 target=%08x hit=%u model=%s node=%s bone=%s point=%.4f,%.4f,%.4f normal=%.4f,%.4f,%.4f",
            q.target, q.hit_sequence, surface.model, surface.node_name, surface.bone_name, contact.x, contact.y,
            contact.z, surface.normal.x, surface.normal.y, surface.normal.z);
    const Profile* chosen = nullptr;
    float best = 1e30f;
    unsigned measured = 0;
    const bool exact = exact_route(model, label);
    for (unsigned limb = KJA_CUT_HEAD; limb <= KJA_CUT_WAIST; ++limb) {
        const auto* p =
            exact ? resolve(runtime.config, label, model, limb) : resolve_legacy(runtime.config, label, model, limb);
        if (exact && p && !exact_profile(*p, label, model)) continue;
        if (!p || !p->built || !p->reviewed || !p->queried) continue;
        ++measured;
        if (kja_dism13m::head_reserved(limb, p->family.rfind("creature_", 0) == 0, at<int>(c, 0x53c), body_radius_cm(c),
                                       kja_dism13m::config.finisher_head_size,
                                       kja_dism13m::config.finisher_head_radius_cm,
                                       kja_dism13m::finisher(session, q.hit_sequence))) {
            ++kja_dism13m::stats.skip_finisher;
            if (diag)
                diag(
                    "DISM13L selector_skip target=%08x hit=%u limb=%u reason=finisher_only size=%d radius_cm=%u source=query",
                    q.target, q.hit_sequence, limb, at<int>(c, 0x53c), body_radius_cm(c));
            continue;
        }
        // A name match alone cannot authorize reading or cutting an unrelated revision.
        if (hierarchy(nodes) != p->hierarchy) return no("hierarchy");
        const auto it = p->node_map.find(p->joint);
        if (it == p->node_map.end() || it->second >= nodes.size() || nodes[it->second].name != p->joint)
            return no("cap_joint");
        const auto j = it->second;
        const auto& t = poses[j];
        auto center = kja_pose::rotate(
                          t, {p->cut_center.x * scales[j], p->cut_center.y * scales[j], p->cut_center.z * scales[j]}) +
                      t.p;
        center = kja_pose::rotate(rotation, center);
        auto axis = kja_pose::rotate(rotation, kja_pose::rotate(t, {p->cut_axis.x, p->cut_axis.y, p->cut_axis.z}));
        const kja_vec3 cap = {pos.x + float(center.x), pos.y + float(center.y), pos.z + float(center.z)};
        const kja_vec3 ax = kja_cut_query::normalized({float(axis.x), float(axis.y), float(axis.z)});
        const kja_vec3 d = {contact.x - cap.x, contact.y - cap.y, contact.z - cap.z};
        const float distance2 = kja_cut_query::dot(d, d);
        if (kja_cut_query::near_cut(distance2, p->cut_radius * scales[j], kja_cut_query::dot(q.swing, ax),
                                    kja_cut_query::dot(q.blade, ax), limb, q.maximum_level) &&
            distance2 < best) {
            best = distance2;
            chosen = p;
        }
    }
    if (!chosen) {
        if (diag)
            diag("DISMEMBER query_refused target=%08x model=%s reason=%s", q.target, model.c_str(),
                 measured ? "no_crossed_cap" : "missing_cut_profile");
        return false;
    }
    out.limb = chosen->limb;
    const float impulse = (out.limb == 1 || out.limb == 2 || out.limb == 3) ? 150.f / 36.f : 100.f / 36.f;
    out.velocity = {q.swing.x * impulse, q.swing.y * impulse, q.swing.z * impulse};
    if (diag)
        diag("DISMEMBER query_selected target=%08x model=%s limb=%u distance=%.3f session=%u", q.target, model.c_str(),
             out.limb, double(std::sqrt(best)), session);
    return true;
}
// Every candidate passes the big-creature head rule and the F1 attachment guard; Force test unchanged.
inline bool propose_saber_kill_impl(uint32_t session, const kja_cb_k2& host, const kja_cb_event& hit,
                                    kja_cut_event& out, char* save_joint = nullptr, const char* pinned_joint = nullptr,
                                    bool organic_only = false, kja_dismloc13p::Witness52* assist52 = nullptr) {
    const bool dism51_organic = save_joint || pinned_joint || organic_only;
    std::string model;
    bool strict = !kja_ragdism07::legacyProfiles;
    auto no = [&](const char* why) {
        if (diag) diag("DISMTRACE01 unavailable target=%08x hit=%u reason=%s", hit.target, hit.sequence, why);
        if (dism51_organic && diag)
            diag("DISM51 path=%s result=reject victim=%08x gen=%u hit=%u attacker=%08x part=%s reason=%s",
                 organic_only ? "throw" : "assist", hit.target, hit.target_generation, hit.sequence, hit.attacker,
                 pinned_joint ? pinned_joint : "-", why);
        route_log(strict, model.c_str(), why, hit.target, hit.sequence);
        return false;
    };
    if (!runtime.config.enabled || faulted || runtime.backend.fault || runtime.backend.pose_probe_bad ||
        lifecycle.holding || lifecycle.torn || GetCurrentThreadId() != runtime.backend.thread)
        return no("lifecycle");
    const auto c = kja_cb_native::creature(kja_cb_native::server(), hit.target);
    if (!c || at<uint32_t>(c, 0x90) != host.area_id || (kja_cb_native::hp(c) > 0) != bool(save_joint))
        return no(save_joint ? "not_live_contact" : "not_current_corpse");
    const auto g = body(hit.target);
    const bool named = name(g, model);
    if (excluded(hit.target, hit.target_generation, model)) return no("protected_identity");
    if (hit.target == host.player_id || kja_companion_native::member(hit.target)) return no("protected_party");
    const auto object = vf<uintptr_t(__thiscall*)(uintptr_t)>(c, 0x10)(c);
    if (!object || at<uint32_t>(object, 0xfc) || at<uint32_t>(object, 0x22c)) return no("protected_plot_immortal");
    std::vector<Node> nodes;
    if (!named || !tree(g, nodes)) return no("no_model_tree");
    if (dism51_organic) {
        bool torso = false, head = false;
        for (const auto& n : nodes) {
            torso |= n.name == "pelvis_g" || n.name == "torso_g";
            head |= n.name == "head_g" || n.name == "headhook";
        }
        const auto family = kja_ragdism09::model_class(model);
        if (family != kja_ragdism07::humanoid && family != kja_ragdism07::modular &&
            !(family == kja_ragdism07::unknown && torso && head))
            return no("not_organic_humanoid");
    }
    char label[129]{};
    kja_vfx_native::cell(ptr(kja_vfx_native::table(0x10)), at<uint16_t>(c, 0x1184), "label", label, sizeof label);
    strict = exact_route(model, label);
    if (strict && !kja_ragdism07::live) return no("lifecycle");
    if (strict && (!kja_mdrag13s1::rag01_enabled || !kja_dism13l::saber(hit.weapon_class)))
        return no("ragdism07_saber_and_rig_required");
    const Profile* chosen = nullptr;
    const auto digest = hierarchy(nodes);
    std::vector<kja_pose::T> poses;
    std::vector<float> scales;
    for (auto& n : nodes) {
        const auto local = at<kja_pose::PartTRS>(n.part, 8);
        if (!kja_pose::unit_trs(local)) return no("pose");
        auto t = kja_pose::from_native(local);
        float scale = local.scale;
        if (n.parent_index >= 0) {
            t.p = t.p * scales[n.parent_index];
            t = kja_pose::mul(poses[n.parent_index], t);
            scale *= scales[n.parent_index];
        }
        poses.push_back(t);
        scales.push_back(scale);
    }
    const auto pos = at<kja_vec3>(g, 0xa4);
    const float* quat = (const float*)(g + 0xb0);
    const auto rotation = kja_pose::quaternion(quat[1], quat[2], quat[3], quat[0]);
    const int size_category = at<int>(c, 0x53c);
    const unsigned radius_cm = body_radius_cm(c);
    const bool finisher = kja_dism13m::finisher(session, hit.sequence);
    // F5-lite: the exact contact receipt of this hit (session, epoch, sequence, target, generation, attacker, qpc all
    // equal).
    int bone = -1;
    std::string bone_name = "-";
    kja_mesh_contact::Surface loc_surface{};
    loc_surface.point = hit.point;
    const bool loc_contact = (strict || kja_dismloc13p::enabled) && kja_dismloc13p::surface(session, out, loc_surface);
    bool soft355 = false;
    if (strict && !dism51_organic && (!loc_contact || !loc_surface.triangle || !loc_surface.blade)) {
        strict = false;
        soft355 = true;
    } // No measured sweep (thrown saber, fast swing): nearest cut
    kja_dismloc13p::Part requested = kja_dismloc13p::Unknown;
    if (loc_contact) {
        bone_name = lower(std::string(loc_surface.bone_name));
        requested = kja_dismloc13p::bone_part(bone_name.c_str());
        if (lower(std::string(loc_surface.model)) == model)
            for (size_t i = 0; i < nodes.size(); ++i)
                if (nodes[i].name == bone_name) {
                    bone = int(i);
                    break;
                }
        // Separate head meshes have their own hierarchy. Only their actual head/neck bone identifies a head; no
        // model-name guess.
    } else if (!kja_dismloc13p::enabled && kja_dism13m::config.contact_bone && kja_mesh_contact::read_cut) {
        kja_mesh_contact::Surface surface{};
        if (kja_mesh_contact::read_cut(session, out, surface)) {
            bone_name = lower(std::string(surface.bone_name));
            if (lower(std::string(surface.model)) == model)
                for (size_t i = 0; i < nodes.size(); ++i)
                    if (nodes[i].name == bone_name) {
                        bone = int(i);
                        break;
                    }
            if (bone < 0) bone_name += "@" + lower(std::string(surface.model));
        }
    }
    const kja_vec3 loc_point = loc_contact ? loc_surface.point : hit.point;
    std::vector<int> parents;
    for (auto& n : nodes) parents.push_back(n.parent_index);
    struct Candidate {
        const Profile* p;
        int joint;
        float score;
        kja_vec3 joint_world;
        kja_vec3 axis;
    };
    std::vector<Candidate> candidates;
    bool forced = false;
    const size_t count = runtime.config.profiles.size(); // Every cut of this body, not one per limb
    for (size_t index = 0; index < count; ++index) {
        const auto* p = &runtime.config.profiles[index];
        if (p->model != model || !p->joint_enabled || (!p->label.empty() && p->label != lower(label))) continue;
        if (!p || !p->built || !p->reviewed || p->hierarchy != digest) continue;
        if (dism51_organic && (p->mechanical || (pinned_joint && p->joint != pinned_joint))) continue;
        if ((save_joint || pinned_joint) && resolve(runtime.config, label, model, p->limb, &p->joint) != p) continue;
        const unsigned limb = p->limb;
        if (strict) {
            if (!exact_profile(*p, label, model)) continue;
            if (candidates.size() >= kja_ragdism07::jointCandidates) return no("ragdism07_joint_budget");
        }
        if (kja_dism13m::head_reserved(limb, p->family.rfind("creature_", 0) == 0, size_category, radius_cm,
                                       kja_dism13m::config.finisher_head_size,
                                       kja_dism13m::config.finisher_head_radius_cm, finisher)) {
            ++kja_dism13m::stats.skip_finisher;
            if (diag)
                diag("DISM13L selector_skip target=%08x hit=%u limb=%u reason=finisher_only size=%d radius_cm=%u",
                     hit.target, hit.sequence, limb, size_category, radius_cm);
            continue;
        }
        if (kja_dismtrace::config.attachment_select) {
            BackendImpl::GuardInfo guard;
            if (!runtime.backend.attachment_check(g, hit.target, *p, guard)) {
                // One decision per candidate on a lethal event, never per frame.
                ++kja_dism13m::stats.skip_attachment;
                if (diag)
                    diag(
                        "DISM13L selector_skip target=%08x hit=%u limb=%u reason=attachment_guard why=%s child=%s node=%s equipped=%s",
                        hit.target, hit.sequence, limb, guard.why, guard.child.c_str(), guard.node.c_str(),
                        guard.equipped);
                continue;
            }
            if (guard.native_impacts && diag && kja_dism13m::config.detail_log)
                diag("DISMHIT226 candidate victim=%08x hit=%u limb=%u cosmetic=%u", hit.target, hit.sequence, limb,
                     guard.native_impacts);
            if (guard.carried && diag && kja_dism13m::config.detail_log)
                diag(
                    "DISM13M selector_carry target=%08x hit=%u limb=%u weapons=%u child=%s node=%s equipped=%s blade_gobs=%u",
                    hit.target, hit.sequence, limb, guard.carried, guard.child.c_str(), guard.node.c_str(),
                    guard.equipped, guard.carry[0].sub_n + (guard.carried > 1 ? guard.carry[1].sub_n : 0u));
        }
        const auto it = p->node_map.find(p->joint);
        if (it == p->node_map.end() || it->second >= nodes.size() || nodes[it->second].name != p->joint) continue;
        auto joint = kja_pose::rotate(rotation, poses[it->second].p);
        const float dx = hit.point.x - pos.x - float(joint.x), dy = hit.point.y - pos.y - float(joint.y),
                    dz = hit.point.z - pos.z - float(joint.z);
        const float score = dx * dx + dy * dy + dz * dz;
        if (!std::isfinite(score)) continue;
        kja_vec3 cap = {pos.x + float(joint.x), pos.y + float(joint.y), pos.z + float(joint.z)};
        const auto& pose = poses[it->second];
        auto axis = kja_pose::rotate(rotation, kja_pose::rotate(pose, {0, 0, 1}));
        if (kja_dismloc13p::enabled && p->queried) {
            auto center =
                kja_pose::rotate(pose, {p->cut_center.x * scales[it->second], p->cut_center.y * scales[it->second],
                                        p->cut_center.z * scales[it->second]}) +
                pose.p;
            center = kja_pose::rotate(rotation, center);
            cap = {pos.x + float(center.x), pos.y + float(center.y), pos.z + float(center.z)};
            axis = kja_pose::rotate(rotation, kja_pose::rotate(pose, {p->cut_axis.x, p->cut_axis.y, p->cut_axis.z}));
        }
        candidates.push_back({p,
                              int(it->second),
                              kja_dismloc13p::enabled ? kja_dismloc13p::dot(kja_dismloc13p::sub(loc_point, cap),
                                                                            kja_dismloc13p::sub(loc_point, cap))
                                                      : score,
                              cap,
                              {float(axis.x), float(axis.y), float(axis.z)}});
        if (!strict && !kja_dismloc13p::enabled && kja_dismtrace::config.force && limb == KJA_CUT_LEFT_ARM) {
            forced = true;
            break;
        }
    }
    const char* rule = "nearest";
    const Candidate* pick = nullptr;
    kja_dismloc13p::Choice loc_choice;
    kja_vec3 travel{}, plane{}, spin{};
    if (strict && (save_joint || pinned_joint)) {
        // The historical world-space sweep cannot seed a new corpse pose.
        strict = false;
        soft355 = true;
    }
    if (strict) {
        if (candidates.empty()) return no("rag02_no_qualified_caps");
        double best = INFINITY;
        for (auto& candidate : candidates) {
            kja_vec3 v{}, n{}, a{};
            const double score = rag01_score(session, out, *candidate.p, v, n, a);
            if (score < best || (pick && score == best && candidate.p->joint < pick->p->joint)) {
                best = score;
                pick = &candidate;
                travel = v;
                plane = n;
                spin = a;
            }
        }
        if (pick) {
            rule = "capsule_sweep";
            loc_choice.matched = true;
        } else {
            strict = false;
            soft355 = true;
        } // The sweep crossed no seam exactly: nearest cut
    }
    if (!strict && kja_dismloc13p::enabled) {
        std::vector<kja_dismloc13p::Candidate> parts;
        for (auto& x : candidates)
            parts.push_back({kja_dismloc13p::profile_part(x.p->limb, x.p->joint.c_str()), x.joint, x.score});
        loc_choice = kja_dismloc13p::choose(parts, parents, bone, requested);
        if (loc_choice.index >= 0) {
            pick = &candidates[size_t(loc_choice.index)];
            rule = loc_choice.matched ? "blade_contact" : "nearest_valid_part";
        }
    } else if (!strict && forced)
        pick = &candidates.back(), rule = "force";
    else if (!strict && !candidates.empty()) {
        if (bone >= 0) {
            std::vector<int> joints;
            for (auto& x : candidates) joints.push_back(x.joint);
            const int k = kja_dism13m::contact_pick(parents, bone, joints);
            if (k >= 0) {
                pick = &candidates[size_t(k)];
                rule = "contact_bone";
            }
        }
        if (!pick) {
            pick = &candidates[0];
            for (auto& x : candidates)
                if (x.score < pick->score) pick = &x;
        }
    }
    if (pick) chosen = pick->p;
    if (!chosen) return no("no_reviewed_profile_or_hierarchy");
    const auto& extra52 = kja_dismloc13p::flight_surface52;
    const bool fallbackBlade52 =
        !loc_surface.blade && extra52.used && kja_dismloc13p::same_contact(session, out, extra52.session, extra52.key);
    auto witness52 = pinned_joint && assist52
                         ? *assist52
                         : kja_dismloc13p::witness52(fallbackBlade52 ? extra52.surface : loc_surface);
    if (!pinned_joint && loc_contact && loc_surface.triangle)
        witness52.head =
            requested == kja_dismloc13p::Head || upper_chest52(bone_name, loc_point, nodes, poses, rotation, pos);
    if (save_joint) {
        if (loc_contact && loc_surface.triangle && requested != kja_dismloc13p::Unknown && !loc_choice.matched)
            return no("no_reviewed_contact_joint");
        if (chosen->joint.empty() || chosen->joint.size() >= 65) return no("joint_name");
        memcpy(save_joint, chosen->joint.c_str(), chosen->joint.size() + 1);
        if (assist52) *assist52 = witness52;
        return true;
    }
    if (pinned_joint) {
        loc_surface = {};
        loc_surface.point = pick->joint_world;
        out.point = pick->joint_world;
    }
    if (!strcmp(rule, "contact_bone") || strict)
        ++kja_dism13m::stats.contact_bone;
    else
        ++kja_dism13m::stats.nearest;
    out.limb = chosen->limb;
    out.normal = {0, 0, 1};
    out.velocity = {0, 0, 2.0f};
    if (kja_dismloc13p::enabled) {
        out.point = pinned_joint ? pick->joint_world : loc_point;
        const bool plane = kja_dismloc13p::blade_plane(loc_surface, out.normal);
        if (!plane) kja_dismloc13p::unit(pick->axis, out.normal);
        kja_dismloc13p::selected(session, out, loc_choice,
                                 kja_dismloc13p::profile_part(chosen->limb, chosen->joint.c_str()), loc_surface, plane);
    }
    if (kja_dism13m::config
            .piece_motion) { // F6: outward along the hit side (accept recomputes the same rule for every source)
        const auto l = kja_dism13m::launch(out.limb, hit.point.x - pos.x, hit.point.y - pos.y,
                                           pick->joint_world.x - pos.x, pick->joint_world.y - pos.y,
                                           kja_dism13m::mix(hit.target ^ (out.sequence * 2654435761u)),
                                           kja_dism13m::config.speed_pct);
        out.velocity = {l.vx, l.vy, l.vz};
    }
    if (!strict)
        chosenCuts[out.hit_sequence % chosenCuts.size()] = {cut_key(session, host, out), chosen, soft355, witness52};
    if (strict) {
        out.point = loc_surface.point;
        out.normal = plane;
        out.velocity = travel;
        chosenCuts[out.hit_sequence % chosenCuts.size()] = {cut_key(session, host, out), chosen, false, witness52};
    }
    if (diag)
        diag("RAGDISM09 selected target=%08x generation=%u hit=%u session=%u joint=%s center_m=%.6f", hit.target,
             hit.target_generation, hit.sequence, session, chosen->joint.c_str(), double(std::sqrt(pick->score)));
    if (diag)
        diag("DISMTRACE01 selected target=%08x hit=%u model=%s limb=%u force=%d source=%s", hit.target, hit.sequence,
             model.c_str(), out.limb, int(kja_dismtrace::config.force),
             strict                          ? "K2_blade_sweep"
             : !strcmp(rule, "contact_bone") ? "K2_contact_bone"
                                             : "K2_posed_joint");
    if (diag && kja_dism13m::config.detail_log)
        diag("DISM13M select target=%08x hit=%u limb=%u rule=%s bone=%s candidates=%u size=%d radius_cm=%u finisher=%d",
             hit.target, hit.sequence, out.limb, rule, bone_name.c_str(), unsigned(candidates.size()), size_category,
             radius_cm, int(finisher));
    return true;
}
inline bool propose_saber_kill(uint32_t session, const kja_cb_k2& host, const kja_cb_event& hit, kja_cut_event& out) {
    __try {
        return propose_saber_kill_impl(session, host, hit, out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        if (diag) diag("DISMTRACE01 selector_fault target=%08x", hit.target);
        return false;
    }
}
inline bool select_assist51(uint32_t session, const kja_cb_k2& host, const kja_cb_event& hit, kja_cut_event& out,
                            char* save_joint, const char* pinned_joint, kja_dismloc13p::Witness52* witness) {
    __try {
        return propose_saber_kill_impl(session, host, hit, out, save_joint, pinned_joint, false, witness);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        if (diag) diag("DISM51 selector_fault victim=%08x", hit.target);
        return false;
    }
}
inline bool select_throw51(uint32_t session, const kja_cb_k2& host, const kja_cb_event& hit, kja_cut_event& out) {
    __try {
        return propose_saber_kill_impl(session, host, hit, out, nullptr, nullptr, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        if (diag) diag("DISM51 selector_fault victim=%08x", hit.target);
        return false;
    }
}
inline bool resolve_query(uint32_t session, const kja_cb_k2& host, const kja_cut_query::Query& q, kja_cut_event& out) {
    __try {
        return resolve_query_impl(session, host, q, out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
inline bool droidrag53_enabled = true;
// DROIDPARTS53 settings in the same bridge INI section as the existing droid route.
inline bool droidparts53_enabled = true, droidparts53_live_cosmetic = true, droidparts53_live_weapon = false;
inline unsigned droidparts53_max_parts = 3;
enum class DroidCause53 { none, saber, blaster, melee, explosion };
inline const char* cause53(DroidCause53 cause) {
    switch (cause) {
        case DroidCause53::saber: return "saber";
        case DroidCause53::blaster: return "blaster";
        case DroidCause53::melee: return "melee";
        case DroidCause53::explosion: return "explosion";
        default: return "";
    }
}
struct DroidBreak53 {
    const Profile* profile;
    DroidCause53 cause;
    V point, velocity, axis;
    float spin;
    bool parts53 = false, live = false;
    unsigned weapon_mask = 0, ordinal = 0;
};
inline void (*droidrag53_part)(const Entry&, DroidCause53, kja_vec3, unsigned) = nullptr;

inline void configure(const wchar_t* directory, DWORD thread, void (*log)(const char*, ...), const wchar_t* bridgeIni) {
    droidrag53_enabled = GetPrivateProfileIntW(L"ragdism07", L"droidrag53", 1, bridgeIni) != 0;
    droidparts53_enabled = GetPrivateProfileIntW(L"ragdism07", L"droidparts53", 1, bridgeIni) != 0;
    droidparts53_live_cosmetic = GetPrivateProfileIntW(L"ragdism07", L"droidparts53_live_cosmetic", 1, bridgeIni) != 0;
    droidparts53_live_weapon = GetPrivateProfileIntW(L"ragdism07", L"droidparts53_live_weapon", 0, bridgeIni) != 0;
    droidparts53_max_parts =
        std::clamp(GetPrivateProfileIntW(L"ragdism07", L"droidparts53_max_parts", 3, bridgeIni), 1u, 8u);
    dismall02_cap_directory = std::wstring(directory) + L"\\dismall02_caps";
    const auto masks = std::wstring(directory) + L"\\kja_ragdism07.ini";
    const auto get = [&](const wchar_t* key) {
        wchar_t value[8]{};
        // Hosted K1 may omit the standalone masks file.
        if (!GetPrivateProfileStringW(L"ragdism07", key, L"", value, 8, masks.c_str()))
            GetPrivateProfileStringW(L"ragdism07", key, L"", value, 8, bridgeIni);
        unsigned mask = 0;
        for (unsigned i = 0; value[i]; ++i) {
            if (value[i] < L'0' || value[i] > L'9') return 0u;
            mask = 10 * mask + unsigned(value[i] - L'0');
            if (mask > kja_ragdism07::familyMask) return 0u;
        }
        return mask;
    };
    presentation_enabled = GetPrivateProfileIntW(L"ragdism07", L"enabled", 1, bridgeIni) != 0;
    kja_ragdism07::ragdollFamilies = presentation_enabled ? get(L"ragdoll_families") : 0;
    kja_ragdism07::dismemberFamilies = presentation_enabled ? get(L"dismember_families") : 0;
    if (log) log("RAGDISM09 config presentation=%d", int(presentation_enabled));
    kja_ragdism07::legacyProfiles = GetPrivateProfileIntW(L"ragdism07", L"legacy_profiles", 1, masks.c_str()) != 0;
    chosenCuts = {};
    if (log)
        log("RAGDISM07 config ragdoll=%u dismember=%u legacy_profiles=%d", kja_ragdism07::ragdollFamilies,
            kja_ragdism07::dismemberFamilies, int(kja_ragdism07::legacyProfiles));
    diag = log;
    runtime.backend.thread = thread;
    std::wstring path = std::wstring(directory) + L"\\kja_dismember.ini";
    std::ifstream file(path);
    std::string text((std::istreambuf_iterator<char>(file)), {}), why;
    if (!parse(text, runtime.config, why)) {
        runtime.config.enabled = false;
        if (diag) diag("DISM04 disabled reason=%s", why.c_str());
    }
    runtime.config.enabled = runtime.config.enabled && presentation_enabled &&
                             (kja_ragdism07::legacyProfiles || kja_ragdism07::dismemberFamilies != 0);
    if (runtime.config.enabled && diag) {
        unsigned reviewed = 0, subtree = 0;
        for (auto& p : runtime.config.profiles) {
            reviewed += p.reviewed;
            subtree += p.subtree;
        }
        diag(
            "DISM04 config enabled=%d profiles=%u reviewed=%u subtree=%u mirror=%u follow_corpse=%d long_lived_cap=%u version=DISM04b_v002",
            int(runtime.config.enabled), unsigned(runtime.config.profiles.size()), reviewed, subtree,
            unsigned(runtime.config.profiles.size()) - subtree, int(runtime.config.follow_corpse),
            std::min<unsigned>(kLongLivedCap, runtime.config.limit));
    }
    runtime.config.limit = std::min(runtime.config.limit, kja_ragdism07::pieces);
    runtime.backend.follow_corpse = runtime.config.follow_corpse;
    runtime.on_dispose = log_dispose;
}
inline void accept_impl(uint32_t session, const kja_cb_k2& host, const kja_cut_event& event, bool mechanical,
                        const DroidBreak53* strike = nullptr) {
    if (!runtime.config.enabled) {
        if (diag) diag("DISMALL355 refused target=%08x reason=off", event.target);
        return;
    }
    std::string model;
    bool strict = !kja_ragdism07::legacyProfiles;
    auto no = [&](const char* why) {
        route_log(strict, model.c_str(), why, event.target, event.hit_sequence);
        refused(session, event.target, event.limb, why);
    };
    accept_generation = event.target_generation; // refused records the outcome for this cut
    if (faulted || runtime.backend.fault || runtime.backend.pose_probe_bad) {
        no("faulted");
        return;
    }
    if (GetCurrentThreadId() != runtime.backend.thread) {
        no("thread");
        return;
    }
    if (lifecycle.holding || lifecycle.torn) {
        no("transition_hold");
        return;
    }
    if (host.area_id == KJA_ITEM_NONE) {
        no("area_none");
        return;
    }
    if (host.area_id != runtime.scope_area || session != runtime.scope_session) {
        runtime.scope(host.area_id, 0, session);
        runtime.backend.reset_records();
    }
    runtime.scope(host.area_id, 0, session);
    runtime.backend.actor = host.player_id;
    Request r;
    r.id = {host.area_id, event.target, event.target_generation, session, 0, 0};
    r.sequence = event.sequence;
    r.limb = event.limb;
    // Only the already-accepted DISM01 lethal receipt calls this entry point.
    r.droid_live53 = strike && strike->parts53 && strike->live;
    r.lethal = !r.droid_live53;
    r.saber = !strike || strike->cause == DroidCause53::saber;
    r.droid_break53 = strike != nullptr;
    r.live = (host.flags & KJA_CB_ENABLED) != 0 ||
             (session == kja_throwfix02::classic_session && kja_throwfix02::throw_sequence(event.hit_sequence) &&
              kja_ragdism07::live);
    auto server = kja_cb_native::server(), c = kja_cb_native::creature(server, event.target);
    if (!c) {
        no("no_creature");
        return;
    }
    r.party = event.target == host.player_id || kja_companion_native::member(event.target);
    const auto object = vf<uintptr_t(__thiscall*)(uintptr_t)>(c, 0x10)(c);
    if (!object) {
        no("no_object");
        return;
    }
    r.plot = at<uint32_t>(object, 0xfc) != 0;
    r.immortal = at<uint32_t>(object, 0x22c) != 0;
    auto g = body(event.target);
    const bool named = name(g, model);
    if (excluded(event.target, event.target_generation, model)) {
        no("protected_identity");
        return;
    }
    if (r.party || r.plot || r.immortal) {
        no("protected");
        return;
    }
    if (at<uint32_t>(c, 0x90) != host.area_id || (kja_cb_native::hp(c) > 0) != r.droid_live53) {
        no(r.droid_live53 ? "not_current_live_droid" : "not_current_corpse");
        return;
    }
    if (!named) {
        no("no_model");
        return;
    }
    char label[129]{};
    kja_vfx_native::cell(ptr(kja_vfx_native::table(0x10)), at<uint16_t>(c, 0x1184), "label", label, sizeof(label));
    const Profile* p = nullptr;
    strict = exact_route(model, label);
    const auto& contact52 = chosenCuts[event.hit_sequence % chosenCuts.size()];
    const bool matched52 = contact52.profile && contact52.key == cut_key(session, host, event);
    const auto witness52 = matched52 ? contact52.witness : kja_dismloc13p::Witness52{};
    if (strict && matched52 && contact52.soft) strict = false;
    if (strike) {
        p = strike->profile;
        if (!mechanical || !droidrag53_enabled || !p || !p->mechanical || !p->subtree || !p->built || !p->reviewed ||
            !kja_ragdism07::live || !kja_mdrag13s1::rag01_enabled ||
            !kja_ragdism07::enabled(kja_ragdism07::dismemberFamilies, kja_ragdism07::droid) ||
            resolve(runtime.config, label, model, event.limb, &p->joint) != p) {
            no("droidrag53_profile");
            return;
        }
        strict = false;
        r.exact_profile = p;
        if (strike->parts53) {
            r.id.part_slot = unsigned(p - runtime.config.profiles.data()) + 1;
            r.droid_weapon_mask53 = strike->weapon_mask;
        }
    } else if (strict) {
        if (!kja_ragdism07::live) {
            no("lifecycle");
            return;
        }
        auto& chosen = chosenCuts[event.hit_sequence % chosenCuts.size()];
        p = chosen.key == cut_key(session, host, event) ? chosen.profile : nullptr;
        chosen = {};
        if (!p || p->limb != event.limb || !exact_profile(*p, label, model)) {
            no("exact_profile_missing");
            return;
        }
        if (p->mechanical && !mechanical) {
            no("mechanical_layer_required");
            return;
        }
        r.exact_profile = p;
    } else {
        auto& chosen355 =
            chosenCuts[event.hit_sequence % chosenCuts.size()]; // The cut the selector picked, else the limb's first
        if (chosen355.profile && chosen355.key == cut_key(session, host, event) && chosen355.profile->model == model &&
            chosen355.profile->limb == event.limb) {
            p = chosen355.profile;
            if (resolve(runtime.config, label, model, event.limb, &p->joint) == p) {
                r.exact_profile = p;
                r.picked355 = true;
            } else
                p = nullptr;
        }
        chosen355 = {};
        if (!p) p = resolve_legacy(runtime.config, label, model, event.limb);
        if (!p || !p->built || !p->reviewed) {
            no("assets_unqualified");
            return;
        }
        if (p->mechanical && !mechanical) {
            no("mechanical_layer_required");
            return;
        }
    }
    if (strict) {
        kja_vec3 checked_velocity{}, checked_normal{}, checked_axis{};
        if (!kja_mdrag13s1::rag01_enabled ||
            !std::isfinite(rag01_score(session, event, *p, checked_velocity, checked_normal, checked_axis))) {
            no("dismall02_unqualified_cap");
            return;
        }
    }
    if (!cut_faces_ready || !cut_faces_ready(*p)) {
        no("unpaired_cut_faces");
        return;
    }
    if (!runtime.backend.remember(r.id, r.droid_live53)) {
        no("saved_cap");
        return;
    }
    const Profile* contactProfile = p;
    const char* selection52 = "disabled";
    if (!p->mechanical && whole_limbs52) {
        const auto selected =
            promote52(*p, witness52, r.id, g, label, model, strict, kja_dism13m::finisher(session, event.hit_sequence),
                      at<int>(c, 0x53c), body_radius_cm(c));
        p = selected.profile;
        selection52 = selected.reason;
        if (p != contactProfile) {
            r.exact_profile = p;
            r.limb = p->limb;
            if (!strict) r.picked355 = true; // keep the original legacy route's eviction policy
        }
    }
    // Model-space pivot to world, using the same quaternion convention as pose_core.
    const auto q = at<kja_pose::PartTRS>(at<uintptr_t>(g, 0x98), 8);
    (void)q;
    float* quat = (float*)(g + 0xb0);
    auto rot = kja_pose::quaternion(quat[1], quat[2], quat[3], quat[0]);
    auto local = kja_pose::V{p->pivot.x, p->pivot.y, p->pivot.z};
    auto offset = kja_pose::rotate(rot, local);
    auto pos = at<kja_vec3>(g, 0xa4);
    r.origin = {pos.x + float(offset.x), pos.y + float(offset.y), pos.z + float(offset.z)};
    r.checked52 = !p->mechanical && kja_dism13m::config.piece_motion;
    r.torso52 = {pos.x, pos.y, pos.z};
    r.point52 = {event.point.x, event.point.y, event.point.z};
    r.blade52 = {witness52.blade.x, witness52.blade.y, witness52.blade.z};
    r.velocity = {event.velocity.x, event.velocity.y, event.velocity.z};
    std::string why;
    kja_dism13m::Launch launch;
    if (kja_dism13m::config.piece_motion) {
        // Outward along the hit side (victim origin -> contact; the cut pivot when the contact sits on the axis), every
        // source.
        launch = kja_dism13m::launch(
            event.limb, event.point.x - pos.x, event.point.y - pos.y, r.origin.x - pos.x, r.origin.y - pos.y,
            kja_dism13m::mix(event.target ^ (event.sequence * 2654435761u)), kja_dism13m::config.speed_pct);
        r.velocity = {launch.vx, launch.vy, launch.vz};
        r.spin_axis = {launch.ax, launch.ay, launch.az};
        r.spin = launch.spin_rad;
    }
    if (strike) {
        // Ground preflight uses the posed seam. Attachment solves the part centre of mass.
        r.origin = strike->point;
        r.velocity = strike->velocity;
        r.spin_axis = strike->axis;
        r.spin = strike->spin;
        r.checked52 = true;
    }
    if (strict && kja_mdrag13s1::rag01_enabled && !r.checked52 && p == contactProfile) {
        kja_vec3 v{}, n{}, a{};
        if (std::isfinite(rag01_score(session, event, *p, v, n, a))) {
            r.velocity = {v.x, v.y, v.z};
            r.spin_axis = {a.x, a.y, a.z};
            r.spin = 3.f;
        }
    }
    runtime.backend.last_guard = BackendImpl::GuardInfo{};
    if (cut_colour) r.blade_colour = cut_colour(session, event); // values only; no change to lethal gate
    if (gore62_refuse && !p->mechanical && !strike && gore62_refuse(session, event)) {
        no("gore62_blunt");
        return;
    }
    if (gore62_caps)
        gore62_caps(session, event, *p, r.gore62_part, r.gore62_stump); // Stump / piece use the kjb_ copies
    if (runtime.cut(r, label, model, why)) {
        route_log(strict, model.c_str(), "cut", event.target, event.hit_sequence);
        if (gore62_cut)
            gore62_cut(session, event, *p, kja_vec3{float(r.origin.x), float(r.origin.y), float(r.origin.z)},
                       kja_vec3{float(r.velocity.x), float(r.velocity.y), float(r.velocity.z)});
        const auto& entry = runtime.entries.back();
        if (diag)
            diag("RAGDISM09 commit target=%08x generation=%u hit=%u session=%u seq=%u joint=%s part=%08x pieces=%u",
                 event.target, event.target_generation, event.hit_sequence, session, entry.sequence, p->joint.c_str(),
                 entry.part, unsigned(runtime.entries.size()));
        if (strict && kja_mdrag13s1::rag01_enabled && !r.checked52 && p == contactProfile)
            rag01_split(session, event, *p);
        if (diag && !p->mechanical)
            diag(
                "DISM52 result=cut victim=%08x gen=%u hit=%u attacker=%08x model=%s original=%s promoted=%s selection=%s "
                "impulse_mps=%.2f,%.2f,%.2f spin_deg_s=%.0f direction=%s checked_flight=%d part=%08x",
                event.target, event.target_generation, event.hit_sequence, event.attacker, model.c_str(),
                contactProfile->joint.c_str(), p->joint.c_str(), selection52, double(entry.drop.velocity.x),
                double(entry.drop.velocity.y), double(entry.drop.velocity.z), double(entry.drop.spin) * 57.2957795,
                r.checked52 ? witness52.source : "existing", int(r.checked52), entry.part);
        if (strict && diag && !p->mechanical)
            diag("RAGDISM07 cut_commit id=%08x generation=%u hit=%u joint=%s fx=flesh", event.target,
                 event.target_generation, event.hit_sequence, p->joint.c_str());
        if (qual_trace && diag) {
            const auto& visible = runtime.entries.back();
            const auto& stump = p->subtree ? p->patch : p->body;
            diag(
                "RAGDISMQUAL01 cut session=%u epoch=%u area=%08x target=%08x generation=%u hit=%u cut_seq=%u model=%s joint=%s mechanical=%d strict=%d face_gate=%d part=%08x part_resref=%s part_mdl=%s part_mdx=%s stump_resref=%s stump_mdl=%s stump_mdx=%s source_mdl=%s source_mdx=%s hierarchy=%s",
                session, event.host_epoch, host.area_id, event.target, event.target_generation, event.hit_sequence,
                event.sequence, model.c_str(), p->joint.c_str(), int(p->mechanical), int(strict), 1, visible.part,
                p->part.name.c_str(), p->part.mdl_sha.c_str(), p->part.mdx_sha.c_str(),
                stump.name.empty() ? "-" : stump.name.c_str(), stump.mdl_sha.empty() ? "-" : stump.mdl_sha.c_str(),
                stump.mdx_sha.empty() ? "-" : stump.mdx_sha.c_str(), p->source_sha.c_str(), p->source_mdx_sha.c_str(),
                p->hierarchy.c_str());
        }
        if (diag)
            diag("DISM04 cut family=%s limb=%u asset=%s route=%s patch=%s target=%08x", p->family.c_str(), r.limb,
                 p->part.name.c_str(), p->subtree ? "subtree" : "mirror", p->has_patch ? p->patch.name.c_str() : "-",
                 event.target);
        if (runtime.backend.texture_keep)
            if (auto* s = runtime.backend.find(r.id))
                if (s->appearance.ready && diag)
                    diag("DISMTEX keep id=%08x model=%s texture=%s variation=%s", event.target,
                         s->appearance.model.c_str(), s->appearance.textures.c_str(), s->appearance.variation.c_str());
        kja_dism13m::set_result(event.target, event.target_generation, kja_dism13m::Outcome::Cut, "cut");
        ++kja_dism13m::stats.cuts;
        std::strncpy(kja_dism13m::last.joint, p->joint.c_str(), sizeof(kja_dism13m::last.joint) - 1);
        kja_dismloc13p::cut_log(session, event, diag); // only a published cut increments matched/fallback counts
        if (droidrag53_enabled && p->mechanical && droidrag53_part) {
            const auto point = strike ? strike->point : r.point52;
            droidrag53_part(entry, strike ? strike->cause : DroidCause53::saber, {point.x, point.y, point.z},
                            strike ? strike->ordinal : 0);
        }
        if (diag && kja_dism13m::config.detail_log) {
            unsigned carried = 0, copies = 0;
            for (auto& e : runtime.entries)
                if (same(e.id, r.id)) {
                    carried = e.carried;
                    copies = unsigned(e.weapon[0] != 0) + unsigned(e.weapon[1] != 0);
                }
            diag("DISM13M cut target=%08x limb=%u weapons=%u copies=%u motion=%d launch=%.2f,%.2f,%.2f spin_deg=%.0f",
                 event.target, r.limb, carried, copies, int(kja_dism13m::config.piece_motion), double(r.velocity.x),
                 double(r.velocity.y), double(r.velocity.z), double(launch.spin_deg));
        }
    } else {
        const auto& lg = runtime.backend.last_guard; // The attach-time guard names what it refused
        if (diag && strcmp(lg.why, "ok") != 0)
            diag("DISM13M attach_refused target=%08x limb=%u why=%s child=%s node=%s equipped=%s", event.target,
                 event.limb, lg.why, lg.child.c_str(), lg.node.c_str(), lg.equipped);
        if (diag && !p->mechanical)
            diag("DISM52 result=refused victim=%08x gen=%u hit=%u original=%s promoted=%s selection=%s reason=%s",
                 event.target, event.target_generation, event.hit_sequence, contactProfile->joint.c_str(),
                 p->joint.c_str(), selection52, why.c_str());
        no(why.c_str());
        runtime.backend.saved.erase(std::remove_if(runtime.backend.saved.begin(), runtime.backend.saved.end(),
                                                   [&](const Saved& x) { return same(x.id, r.id); }),
                                    runtime.backend.saved.end());
    }
}
inline void accept_route(uint32_t session, const kja_cb_k2& host, const kja_cut_event& event, bool mechanical) {
    __try {
        accept_impl(session, host, event, mechanical);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        runtime.abort_pending(true);
        if (diag) diag("DISM04 fault; pending visuals rolled back, feature disabled");
    }
}
inline void accept(uint32_t session, const kja_cb_k2& host, const kja_cut_event& event) {
    accept_route(session, host, event, false);
}
inline void accept_droid53(uint32_t session, const kja_cb_k2& host, const kja_cut_event& event,
                           const DroidBreak53& strike) {
    __try {
        accept_impl(session, host, event, true, &strike);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        runtime.abort_pending(true);
    }
}
// Called before combat receipt dispatch, so a loading frame cannot accept a cut.
inline void hold(bool blocked, bool no_world) {
    if (GetCurrentThreadId() == runtime.backend.thread && (blocked || no_world) && lifecycle.begin_hold(no_world) &&
        cut_hold)
        cut_hold();
}
inline void tick_impl(const kja_cb_k2& host, uint32_t session, bool paused, bool loading, bool no_world) {
    if (GetCurrentThreadId() != runtime.backend.thread) return;
    auto now = kja_cb::now();
    float dt = last_tick ? float(double(now - last_tick) / kja_cb::frequency()) : 0;
    last_tick = now;
    bool resumed = lifecycle.holding;
    auto before = runtime.entries.size();
    auto result = lifecycle_tick(runtime, lifecycle, host.area_id, session, dt, paused, loading, no_world,
                                 faulted || runtime.backend.fault || runtime.backend.pose_probe_bad);
    if (diag && result == TickResult::Torn)
        diag("DISM04 torn clear area=%08x session=%u native_calls=0", host.area_id, session);
    if (diag && hold_resumed(resumed, result))
        diag("DISM04 hold resume area=%08x kept=%u restored=%u", host.area_id, unsigned(runtime.entries.size()),
             unsigned(before - runtime.entries.size()));
}
inline void pass_tick();
inline void refresh_cache();
inline void tick(const kja_cb_k2& host, uint32_t session, bool paused, bool loading, bool no_world) {
    pass_tick();
    __try {
        tick_impl(host, session, paused, loading, no_world);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
    refresh_cache();
}
inline bool cached(uintptr_t g);
inline void skin(uintptr_t g, const kja_vec3* draw_position, const float* draw_rotation) {
    if (!cached(g) || lifecycle.holding || lifecycle.torn || faulted || runtime.backend.fault ||
        runtime.backend.pose_probe_bad || GetCurrentThreadId() != runtime.backend.thread)
        return;
    __try {
        runtime.backend.skin(g, runtime.entries);
        // The Gob transform was latched before the final DISM04 Part pose.
        if (cut_skin && draw_position && draw_rotation) cut_skin(g, *draw_position, draw_rotation);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
}

// DISM04 per-tick Gob cache: hooks compare pointers only; nothing here is dereferenced. ----
struct GobCache {
    uintptr_t source = 0, body = 0, part = 0, weapon[3]{}, copy[3]{}, sub[12]{};
}; // Carried source weapons, their blade sub-Gobs, copies
inline GobCache gob_cache[32];
inline unsigned gob_cache_n = 0;
inline bool cached(uintptr_t g) {
    if (!g) return false;
    for (unsigned i = 0; i < gob_cache_n; ++i) {
        auto& c = gob_cache[i];
        if (g == c.source || g == c.body || g == c.part || g == c.weapon[0] || g == c.weapon[1] || g == c.weapon[2] ||
            g == c.copy[2] || g == c.copy[0] || g == c.copy[1])
            return true;
        for (auto s : c.sub)
            if (s && g == s) return true;
    }
    return false;
}
inline void refresh_cache_impl() {
    gob_cache_n = 0;
    if (GetCurrentThreadId() != runtime.backend.thread) return;
    for (auto& e : runtime.entries) {
        if (gob_cache_n >= 32) break;
        auto& c = gob_cache[gob_cache_n++];
        c = {};
        c.source = runtime.backend.source_gob(e.id);
        c.body = e.body ? visual_gob(e.body) : 0;
        c.part = e.part ? visual_gob(e.part) : 0;
        // Re-resolve the victim's weapon each tick; a different live item Gob in that hand ends the hide (logged once).
        if (e.carried)
            if (auto* s = runtime.backend.find(e.id))
                for (unsigned k = 0; k < s->carried_n && k < 3; ++k) {
                    auto& w = s->carried[k];
                    if (e.weapon[k]) c.copy[k] = visual_gob(e.weapon[k]);
                    if (w.changed || w.hand < 0) continue;
                    if (w.hand == 2) {
                        c.weapon[k] = w.gob;
                        for (unsigned j = 0; j < w.sub_n && j < 4; ++j) c.sub[k * 4 + j] = w.sub[j];
                        continue;
                    } // the head Gob stays with the corpse
                    uintptr_t live[2]{};
                    std::string refs[2];
                    BackendImpl::equipped_items(e.id.target, live, refs);
                    if (live[w.hand] && live[w.hand] != w.gob) {
                        w.changed = true;
                        ++kja_dism13m::stats.weapon_changed;
                        if (diag)
                            diag("DISM13M weapon_changed target=%08x hand=%s (the source weapon is no longer hidden)",
                                 e.id.target, w.hand ? "left" : "right");
                        continue;
                    }
                    if (live[w.hand] == w.gob) {
                        uintptr_t now[4]{};
                        const int n = BackendImpl::subs(w.gob, now); // the live weapon: re-collect its blade sub-Gobs
                        if (n >= 0) {
                            w.sub_n = unsigned(n);
                            for (int j = 0; j < 4; ++j) {
                                w.sub[j] = j < n ? now[j] : 0;
                                w.sub_model[j] = j < n ? at<uintptr_t>(now[j], 0x84) : 0;
                                w.sub_root[j] = j < n ? at<uintptr_t>(now[j], 0x98) : 0;
                            }
                        }
                    }
                    c.weapon[k] = w.gob;
                    for (unsigned j = 0; j < w.sub_n && j < 4; ++j) c.sub[k * 4 + j] = w.sub[j];
                }
    }
}
inline void refresh_cache() {
    __try {
        refresh_cache_impl();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        gob_cache_n = 0;
        faulted = true;
    }
}
// DISM04 paired pass hiding (bridge: KjaFpvPartsBegin/End, KjaFpvShadowBegin/End; game thread only) ----
struct PassSlot {
    bool active = false, shadow = false;
    uintptr_t bp = 0, gob = 0;
    unsigned n = 0;
    uintptr_t parts[24]{};
};
inline PassSlot pass_slots[32];
inline unsigned pass_hidden = 0, pass_restored = 0, pass_unpaired = 0, pass_overflow = 0, pass_faults = 0,
                pass_reposed = 0;
inline void pass_close(PassSlot& s) {
    for (unsigned i = 0; i < s.n; ++i) {
        auto p = s.parts[i];
        if (at<uintptr_t>(p, 0x40) == s.gob && at<uint8_t>(p, 0x2c) == 0) {
            at<uint8_t>(p, 0x2c) = 1;
            ++pass_restored;
        }
    }
    s = PassSlot{};
}
inline void screen_step(Saved& s, const Entry& e, unsigned bit) {
    if (!kja_dismtrace::config.trace) return;
    const unsigned old = s.screen_mask;
    s.screen_mask |= bit;
    const unsigned draw = 6u | (e.body ? 1u : 0u), shadows = 48u | (e.body ? 8u : 0u);
    if (qual_trace && diag && (s.screen_mask & draw) == draw && (old & draw) != draw)
        diag("RAGDISMQUAL01 draw session=%u area=%08x target=%08x generation=%u cut_seq=%u part=%08x proof=submission",
             e.id.session, e.id.area, e.id.target, e.id.generation, e.sequence, e.part);
    if ((s.screen_mask & draw) == draw && (old & draw) != draw && diag)
        diag(
            "DISMTRACE01 screen target=%08x model=%s limb=%u body=%08x part=%08x source_hide=1 part_draw=1 body_draw=%d phase=%u seq=%u proof=draw_submission",
            e.id.target, e.profile->model.c_str(), e.profile->limb, e.body, e.part, int(e.body != 0), unsigned(e.phase),
            e.sequence);
    if ((s.screen_mask & shadows) == shadows && (old & shadows) != shadows && diag)
        diag("DISMTRACE01 shadows target=%08x source_hide=1 part_pass=1 body_pass=%d seq=%u", e.id.target,
             int(e.body != 0), e.sequence);
}
inline void pass_begin_impl(uintptr_t gob, uintptr_t bp, bool shadow) {
    // Shadow recursion re-enters at every Part; only the root call owns the transaction.
    if (shadow && at<uintptr_t>(bp, 8) != at<uintptr_t>(gob, 0x98)) return;
    for (auto& e : runtime.entries) {
        if (auto* saved = runtime.backend.find(e.id)) {
            if (e.body && gob == visual_gob(e.body)) screen_step(*saved, e, shadow ? 8u : 1u);
            if (e.part && gob == visual_gob(e.part)) screen_step(*saved, e, shadow ? 16u : 2u);
        }
        // Our visuals: re-apply the accepted locals before the shadow volumes are built (draw already does so).
        if (shadow && ((e.body && gob == visual_gob(e.body)) || (e.part && gob == visual_gob(e.part)))) {
            runtime.backend.skin(gob, runtime.entries);
            ++pass_reposed;
            return;
        }
        if (shadow &&
            ((e.weapon[0] && gob == visual_gob(e.weapon[0])) || (e.weapon[1] && gob == visual_gob(e.weapon[1])) ||
             (e.weapon[2] && gob == visual_gob(e.weapon[2])))) {
            runtime.backend.skin(gob, runtime.entries);
            ++pass_reposed;
            return;
        } // DISM13M F1 copies
        // The carried SOURCE weapon Gob: hide its root Part for this pass only (same slots, same restore as the body).
        if (e.hidden && e.carried)
            if (auto* s = runtime.backend.find(e.id))
                if (s->hidden)
                    for (unsigned k = 0; k < s->carried_n && k < 3; ++k) {
                        auto& w = s->carried[k];
                        if (w.changed || !w.gob) continue;
                        bool mine =
                            gob == w.gob && at<uintptr_t>(gob, 0x84) == w.model && at<uintptr_t>(gob, 0x98) == w.root;
                        for (unsigned j = 0; !mine && j < w.sub_n && j < 4; ++j)
                            mine = gob == w.sub[j] && at<uintptr_t>(gob, 0x84) == w.sub_model[j] &&
                                   at<uintptr_t>(gob, 0x98) == w.sub_root[j];
                        if (!mine) continue;
                        PassSlot* slot = nullptr;
                        for (auto& x : pass_slots)
                            if (!x.active) {
                                slot = &x;
                                break;
                            }
                        if (!slot) {
                            ++pass_overflow;
                            return;
                        }
                        slot->active = true;
                        slot->shadow = shadow;
                        slot->bp = bp;
                        slot->gob = gob;
                        slot->n = 0;
                        const auto root = at<uintptr_t>(gob, 0x98);
                        if (root && at<uintptr_t>(root, 0x40) == gob && at<uint8_t>(root, 0x2c) == 1) {
                            at<uint8_t>(root, 0x2c) = 0;
                            slot->parts[slot->n++] = root;
                            ++pass_hidden;
                        }
                        bool& seen = shadow ? w.hidden_shadow : w.hidden_draw;
                        if (!seen && slot->n && gob == w.gob) {
                            seen = true;
                            ++kja_dism13m::stats.weapon_hidden;
                            if (diag && kja_dism13m::config.detail_log)
                                diag("DISM13M weapon_hidden target=%08x hand=%s pass=%s model=%s blade_gobs=%u",
                                     e.id.target, w.hand ? "left" : "right", shadow ? "shadow" : "draw",
                                     w.model_name.c_str(), w.sub_n);
                        }
                        return;
                    }
        if (!e.hidden) continue;
        auto* s = runtime.backend.find(e.id);
        if (!s || !s->hidden || s->gob != gob || at<uintptr_t>(gob, 0x84) != s->model ||
            at<uintptr_t>(gob, 0x98) != s->root)
            continue;
        std::vector<Node> nodes;
        std::vector<uintptr_t> parts;
        if (!tree(gob, nodes) || !hide_parts(nodes, *e.profile, parts)) return;
        PassSlot* slot = nullptr;
        for (auto& x : pass_slots)
            if (!x.active) {
                slot = &x;
                break;
            }
        if (!slot) {
            ++pass_overflow;
            return;
        }
        slot->active = true;
        slot->shadow = shadow;
        slot->bp = bp;
        slot->gob = gob;
        slot->n = 0;
        for (auto p : parts)
            if (slot->n < 24 && at<uint8_t>(p, 0x2c) == 1) {
                at<uint8_t>(p, 0x2c) = 0;
                slot->parts[slot->n++] = p;
                ++pass_hidden;
            }
        if (slot->n == parts.size())
            screen_step(*s, e, shadow ? 32u : 4u); // prove every required source part was hidden
        else if (kja_dismtrace::config.trace && diag)
            diag("DISMTRACE01 hide_incomplete target=%08x shadow=%d hidden=%u required=%u", e.id.target, int(shadow),
                 slot->n, unsigned(parts.size()));
        if (!e.id.part_slot) return;
    }
}
inline void pass_end_impl(uintptr_t bp, bool shadow) {
    for (auto& s : pass_slots)
        if (s.active && s.bp == bp && s.shadow == shadow) pass_close(s);
}
// Passes never span a tick: an open slot at tick time lost its end hook. Restore it now.
inline void pass_sweep() {
    for (auto& s : pass_slots)
        if (s.active) {
            ++pass_unpaired;
            pass_close(s);
        }
}
inline bool pass_idle() {
    return runtime.entries.empty() || lifecycle.holding || lifecycle.torn || faulted || runtime.backend.fault ||
           GetCurrentThreadId() != runtime.backend.thread;
}
inline void pass_begin(uintptr_t gob, uintptr_t bp, bool shadow) {
    if (!cached(gob) || pass_idle()) return;
    __try {
        pass_begin_impl(gob, bp, shadow);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++pass_faults;
        faulted = true;
    }
}
inline void pass_end(uintptr_t bp, bool shadow) {
    if (GetCurrentThreadId() != runtime.backend.thread) return;
    __try {
        pass_end_impl(bp, shadow);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++pass_faults;
        for (auto& s : pass_slots) s = PassSlot{};
    }
}
inline void pass_tick() {
    if (GetCurrentThreadId() != runtime.backend.thread) return;
    __try {
        pass_sweep();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++pass_faults;
        for (auto& s : pass_slots) s = PassSlot{};
    }
}
// Counters, logged on change only.
inline void status13m() {
    if (!diag || kja_dism13m::stats == kja_dism13m::stats_logged) return;
    kja_dism13m::stats_logged = kja_dism13m::stats;
    const auto& s = kja_dism13m::stats;
    diag(
        "DISM13M status cuts=%u refused=%u carried=%u copies=%u copy_failed=%u weapon_hidden=%u weapon_changed=%u skip_attachment=%u skip_finisher=%u contact_bone=%u nearest=%u tex_noop=%u tex_pristine=%u tex_refused=%u ledger_skipped=%u throw_seen=%u throw_cut=%u throw_refused=%u",
        s.cuts, s.refused, s.carried, s.copies, s.copy_failed, s.weapon_hidden, s.weapon_changed, s.skip_attachment,
        s.skip_finisher, s.contact_bone, s.nearest, s.tex_noop, s.tex_pristine, s.tex_refused, s.ledger_skipped,
        s.throw_seen, s.throw_cut, s.throw_refused);
}
// [kja] switches (kja_bridge.ini). Called once after configure; the strict kja_dismember.ini parser is unchanged.
inline void report_flight52(const Entry& e, const char* result) {
    if (!diag) return;
    const auto delta = e.drop.position - e.drop.start;
    diag(
        "DISM52 result=%s victim=%08x gen=%u cut_seq=%u part=%08x travel_m=%.3f floor_z=%.3f bottom_z=%.3f walkmesh_stops=%u",
        result, e.id.target, e.id.generation, e.sequence, e.part, double(std::hypot(delta.x, delta.y)),
        double(e.drop.ground), double(e.drop.position.z + e.drop.bottom), e.drop.blocked);
}
inline void configure13m(const wchar_t* ini) {
    flight_log52 = report_flight52;
    qual_trace = GetPrivateProfileIntW(L"kja", L"ragdism_qual_trace", 0, ini) != 0;
    auto& c = kja_dism13m::config;
    auto get = [&](const wchar_t* key, int fallback) { return int(GetPrivateProfileIntW(L"kja", key, fallback, ini)); };
    kja_dismloc13p::enabled = get(L"dismloc13p", 1) != 0;
    if (diag)
        diag(
            "DISMLOC13P config on=%d contact=exact_JA_blade_and_K2_mesh fallback=nearest_reviewed_part K2_lethal_required=1 mesh_plane=authored_cap",
            int(kja_dismloc13p::enabled));
    c.weapon_limbs = get(L"dismember_weapon_limbs", 1) != 0;
    c.ledger_after_visual = get(L"dismember_ledger_after_visual", 1) != 0;
    c.piece_motion = get(L"dismember_piece_motion", 1) != 0;
    c.speed_pct = unsigned(std::clamp(get(L"dismember_piece_speed_pct", 100), 25, 200));
    c.contact_bone = get(L"dismember_contact_bone_select", 1) != 0;
    c.finisher_head_size = unsigned(std::clamp(get(L"dismember_finisher_head_size", 4), 0, 5));
    c.finisher_head_radius_cm = unsigned(std::clamp(get(L"dismember_finisher_head_radius_cm", 100), 0, 1000));
    c.tex_noop = get(L"dismember_tex_noop", 1) != 0;
    c.tex_pristine = get(L"dismember_tex_pristine", 0) != 0;
    c.throw_kills = get(L"dismember_throw_kills", 1) != 0;
    c.detail_log = get(L"dismember_detail_log", 1) != 0;
    runtime.config.motion13m = c.piece_motion;
    whole_limbs52 = get(L"dismember_whole_limbs", 1) != 0;
    lift52_cm_s = unsigned(std::clamp(get(L"dismember_piece_lift_cm_s", 170), 50, 300));
    if (diag)
        diag("DISM52 config whole_limbs=%d piece_motion=%d speed_pct=%u lift_cm_s=%u lease_ms=%u", int(whole_limbs52),
             int(c.piece_motion), c.speed_pct, lift52_cm_s, BackendImpl::corpse_visual_lease_ms);
    if (diag)
        diag(
            "DISM13M config v001 weapon_limbs=%d ledger_after_visual=%d piece_motion=%d speed_pct=%u restitution=%.2f max_travel_m=%.2f step_window_m=%.2f contact_bone=%d finisher_head_size=%u finisher_head_radius_cm=%u tex_noop=%d tex_pristine=%d throw_kills=%d detail_log=%d",
            int(c.weapon_limbs), int(c.ledger_after_visual), int(c.piece_motion), c.speed_pct,
            double(runtime.config.restitution), double(runtime.config.max_travel), double(runtime.config.step_window),
            int(c.contact_bone), c.finisher_head_size, c.finisher_head_radius_cm, int(c.tex_noop), int(c.tex_pristine),
            int(c.throw_kills), int(c.detail_log));
}
inline void status() {
    status13m();
    kja_dismloc13p::status(diag);
    if (!diag) return;
    unsigned total = 0;
    for (auto n : runtime.disposed) total += n;
    if (runtime.entries.empty() && !pass_hidden && !total) return;
    char reasons[384]{};
    size_t used = 0; // Per-reason dispose counters, non-zero only
    for (size_t i = 1; i < size_t(Why::Count) && used < sizeof(reasons); ++i)
        if (runtime.disposed[i]) {
            const int w = std::snprintf(reasons + used, sizeof(reasons) - used, "%s%s:%u", used ? "," : "",
                                        why_name(Why(i)), runtime.disposed[i]);
            if (w < 0) break;
            used += size_t(w);
        }
    diag(
        "DISM04 status entries=%u long_lived=%u hidden=%u restored=%u unpaired=%u overflow=%u reposed=%u faults=%u shadows_on=%u shadows_refused=%u rebinds=%u ring_in=%u bag_refused=%u disposed=%s",
        unsigned(runtime.entries.size()), runtime.long_lived(), pass_hidden, pass_restored, pass_unpaired,
        pass_overflow, pass_reposed, pass_faults, runtime.backend.shadows_on, runtime.backend.shadows_refused,
        runtime.backend.rebinds, runtime.backend.ring_ins, runtime.backend.bag_refusals, used ? reasons : "-");
}
}
