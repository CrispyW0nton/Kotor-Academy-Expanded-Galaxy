//  Original KJA source. See the packet's KJK_LICENSE_v001.txt for the reference project's credit.
#pragma once
#include "throwfix02_policy_v001.h"
#include "ragdoll01_physics_v001.h"
#include "ragdism10_pose_policy_v002.h"
#include "ragdollstuck01_policy_v001.h"
#include "dialogue_pose_DLGPOSE13S_v001.h"
#include "v104e_policy_v001.h"
#include "ragdoll01_caps_v002.h"
#include "dismall02_cap_reader_v001.h"
#include "fp_muzzle_obstruction_native_FPMUZZLE03_v001.h"
#include "../../protocol/kja_grip_win_GRIP02_v001.h"
#include "../../protocol/kja_grip_CRUSH03_v001.h"
#include "../../protocol/kja_grip_placement_CHOKEKILL13J_v001.h"
#include "../../protocol/kja_handoff_VERT02_v001.h"
#include <memory>
#include <optional>
namespace rag01_visible {
using rag01::Shape;
using rag01::Body;
using rag01::Rig;
using rag01::V;
using rag01::T;
using kja_pose::PartTRS;
using kja_mesh_native::field;
inline V cv(kja_vec3 p) {
    return {p.x, p.y, p.z};
}
inline kja_vec3 wire(V p) {
    return {float(p.x), float(p.y), float(p.z)};
}
inline std::string lower(std::string s) {
    return kja_dism4::lower(s);
}
struct Skin {
    std::vector<T> rest;
    std::vector<float> scales;
    std::vector<int> parents, owner;
    std::vector<std::string> names;
    std::string model;
    Rig rig;
    kja_ragdism07::Family family = kja_ragdism07::unknown;
    uintptr_t gob = 0, root = 0, asset = 0;
    float scale = 1;
    int node(const std::string& name) const {
        auto i = std::find(names.begin(), names.end(), name);
        return i == names.end() ? -1 : int(i - names.begin());
    }
    bool under(int node, int rootNode) const {
        for (; node >= 0; node = parents[node])
            if (node == rootNode) return true;
        return false;
    }
};
inline int heavy(const kja_mesh_native::Vertex& v) {
    int slot = 0;
    for (int k = 1; k < 4; ++k)
        if (v.weight[k] > v.weight[slot]) slot = k;
    return v.bone[slot];
}
inline bool build(const kja_mesh_native::Actor& actor, Skin& s) {
    const auto& c = actor.parts[0];
    if (!c.ready || !c.asset || c.ragFrame.empty() || c.ragFrame.size() != c.asset->parents.size() ||
        c.ragScale.size() != c.ragFrame.size() || c.surface.vertices.size() != c.asset->vertices.size())
        return false;
    s.rest = c.ragFrame;
    s.scales = c.ragScale;
    s.parents = c.asset->parents;
    s.names = c.asset->names;
    for (auto& name : s.names) name = lower(name);
    s.model = lower(c.asset->name);
    s.gob = c.gob;
    s.root = c.root;
    s.asset = c.model;
    s.scale = field<float>(c.gob, 0x1e0);
    if (!std::isfinite(s.scale) || s.scale <= 0) return false;
    const int count = int(s.parents.size());
    if (!count || count > 512 || s.names.size() != s.parents.size()) return false;
    s.owner.assign(count, -1);
    for (int i = 0; i < count; ++i)
        if (s.parents[i] >= i || s.parents[i] < -1 || !std::isfinite(s.scales[i]) || s.scales[i] <= 0) return false;
    std::vector<std::vector<V>> points(count);
    std::vector<bool> seen(c.asset->vertices.size());
    std::vector<unsigned> shares(size_t(count) * count);
    for (const auto& tr : c.surface.triangles) {
        for (auto ix : {tr.a, tr.b, tr.c}) {
            if (ix >= seen.size()) return false;
            if (seen[ix]) continue;
            seen[ix] = true;
            const auto& v = c.asset->vertices[ix];
            const int node = heavy(v);
            const auto p = c.surface.vertices[ix];
            if (node < 0 || node >= count || !kja_pose::finite(V{p.x, p.y, p.z})) return false;
            points[node].push_back({p.x, p.y, p.z});
            for (int k = 0; k < 4; ++k)
                if (v.weight[k] > .05f && int(v.bone[k]) != node) {
                    if (unsigned(v.bone[k]) >= unsigned(count)) return false;
                    ++shares[size_t(node) * count + v.bone[k]];
                    ++shares[size_t(v.bone[k]) * count + node];
                }
        }
    }
    const int hook = s.node("headhook");
    const auto& head = actor.parts[1];
    const bool head_current =
        hook >= 0 && head.ready && head.gob != c.gob && head.asset && head.qpc &&
        head.gob == kja_mesh_native::gob(actor.cc, 0xfe) && head.model == field<uintptr_t>(head.gob, 0x84) &&
        head.root == field<uintptr_t>(head.gob, 0x98) &&
        (head.qpc > c.qpc ? head.qpc - c.qpc : c.qpc - head.qpc) <= kja_mesh_native::mesh_age_ticks();
    const bool humanoid_frame =
        (s.node("pelvis_g") >= 0 || s.node("torso_g") >= 0) && (s.node("head_g") >= 0 || hook >= 0);
    auto modelClass = kja_ragdism09::model_class(s.model);
    if (modelClass == kja_ragdism07::unknown && hook >= 0 && s.node("head_g") < 0) modelClass = kja_ragdism07::modular;
    s.family = kja_ragdism09::fit_class(modelClass, hook >= 0, head_current, humanoid_frame);
    if (!kja_ragdism07::enabled(kja_ragdism07::ragdollFamilies, s.family) ||
        (s.family == kja_ragdism07::modular && !head_current))
        return false;
    if (head_current)
        for (auto p : head.surface.vertices) {
            if (!kja_pose::finite(V{p.x, p.y, p.z})) return false;
            points[hook].push_back({p.x, p.y, p.z});
        }
    const bool metal = s.family == kja_ragdism07::droid;
    const bool humanoid = s.family == kja_ragdism07::humanoid || s.family == kja_ragdism07::modular;
    std::vector<Shape> possible;
    for (int i = 0; i < count; ++i) {
        Shape b = rag01::fit(i, points[i], s.rest[i], metal);
        if (b.mass > 0) possible.push_back(b);
    }
    if (!kja_ragdism09::usable_fit(s.family, head_current, unsigned(possible.size()))) return false;
    std::stable_sort(possible.begin(), possible.end(), [](const Shape& a, const Shape& b) { return a.mass > b.mass; });
    const size_t limit = metal ? 16 : humanoid ? 14 : 28;
    if (possible.size() > limit) possible.resize(limit);
    // Use the largest aggregate skeletal subtree as the root, then join descendants.
    size_t root = 0;
    double best = -1;
    for (size_t i = 0; i < possible.size(); ++i) {
        double mass = 0;
        for (auto& b : possible)
            if (s.under(b.node, possible[i].node)) mass += b.mass;
        if (mass > best) {
            root = i;
            best = mass;
        }
    }
    auto append = [&](size_t i, int parent) {
        Shape b = possible[i];
        b.parent = parent;
        b.joint = s.rest[b.node].p;
        if (parent >= 0) {
            const auto& a = s.rig.bodies[parent].shape;
            if (length(b.joint - b.centre) > 2.5 * (b.half + b.radius)) b.joint = (b.centre + a.centre) * .5;
            const std::string& name = s.names[b.node];
            b.hinge = !metal && (name.find("forearm") != name.npos || name.find("calf") != name.npos ||
                                 name.find("shin") != name.npos);
            b.hingeAxis = unit(cross(b.centre - b.joint, a.centre - b.joint));
            if (length(b.hingeAxis) < .5) b.hingeAxis = rotate(s.rest[b.node], {0, 1, 0});
        }
        // The stored axes are directionless PCA estimates. Keep hinge sign from the posed upper/lower centres.
        s.owner[b.node] = int(s.rig.bodies.size());
        s.rig.bodies.emplace_back(b);
        possible.erase(possible.begin() + i);
    };
    append(root, -1);
    while (!possible.empty()) {
        size_t index = 0;
        int parent = 0;
        double high = -1e30;
        for (size_t i = 0; i < possible.size(); ++i) {
            auto& b = possible[i];
            for (size_t j = 0; j < s.rig.bodies.size(); ++j) {
                auto& p = s.rig.bodies[j].shape;
                int depth = 0, k = s.parents[b.node];
                while (k >= 0 && k != p.node) {
                    k = s.parents[k];
                    ++depth;
                }
                // Delay a candidate while a closer retained ancestor still awaits attachment.
                bool waiting = false;
                for (auto& other : possible)
                    if (other.node != b.node && s.under(b.node, other.node) && (k < 0 || s.under(other.node, p.node))) {
                        waiting = true;
                        break;
                    }
                if (waiting) continue;
                const double shared = shares[size_t(b.node) * count + p.node];
                const double score = (k >= 0 ? 1e12 - depth * 1e7 : 0) + shared * 1000 - length(b.centre - p.centre);
                if (score > high) {
                    high = score;
                    index = i;
                    parent = int(j);
                }
            }
        }
        append(index, parent);
    }
    for (int i = 0; i < count; ++i)
        if (s.owner[i] < 0) {
            int p = s.parents[i];
            while (p >= 0 && s.owner[p] < 0) p = s.parents[p];
            if (p >= 0)
                s.owner[i] = s.owner[p];
            else {
                s.owner[i] = 0;
                double bestShare = 0;
                for (size_t k = 0; k < s.rig.bodies.size(); ++k) {
                    double w = shares[size_t(i) * count + s.rig.bodies[k].shape.node];
                    if (w > bestShare) {
                        bestShare = w;
                        s.owner[i] = int(k);
                    }
                }
            }
        }
    return true;
}
struct ScoredSeam {
    const kja_dism4::Profile* profile = nullptr;
    rag01::Cut cut;
    int body = -1;
};
struct Contact {
    uint32_t session = 0;
    kja_cut_event key{};
    std::shared_ptr<Skin> skin;
    std::array<ScoredSeam, kja_ragdism07::jointCandidates> choices{};
};
inline std::array<Contact, 8> contacts;
inline void snapshot(uint32_t session, const kja_cb_event& e, const kja_mesh_native::Actor& a) {
    auto& dest = contacts[e.sequence % contacts.size()];
    dest = {};
    const auto& body = a.parts[0];
    if (!body.ready || !body.asset) return;
    const auto creature = kja_cb_native::creature(kja_cb_native::server(), e.target);
    if (!creature) return;
    char label[129]{};
    kja_vfx_native::cell(kja_vfx_native::ptr(kja_vfx_native::table(0x10)), field<uint16_t>(creature, 0x1184), "label",
                         label, sizeof label);
    if (!kja_dism4_native::exact_route(lower(body.asset->name), label)) return;
    auto skin = std::make_shared<Skin>();
    if (!build(a, *skin)) return;
    auto& k = dest.key;
    k.host_epoch = e.host_epoch;
    k.target = e.target;
    k.attacker = e.attacker;
    k.target_generation = e.target_generation;
    k.hit_sequence = e.sequence;
    k.qpc = e.qpc;
    dest.session = session;
    dest.skin = std::move(skin);
}
using HoldEnd = rag01::HoldEnd;
struct GripLease {
    rag01::AnchorDrive drive{};
    V initial{};
    uint32_t caster = 0, press = 0, session = 0, slot = 0, owner = 0, revision = 0;
    uint32_t verdictHead = 0, reaction = 0;
    uint64_t deadline = 0, impactUntil = 0;
    double distance = 0, range = 0;
    bool active = false, massGrip = false, resumeDrop = false;
    rag01::ImpactOnce impact{};
};
struct Corpse {
    // The existing MDRAG identity observer does not depend on its 15-point seed layout.
    kja_mdrag13s1_native::Record identity;
    Skin skin;
    uint32_t target = 0, generation = 0, part = 0;
    int cutNode = -1, distal = -1, proximal = -1;
    uint32_t seedSession = 0, seedHit = 0;
    uint64_t seedQpc = 0;
    V throwVelocity{}, blastVelocity{};
    V hitPush53{};
    kja_dism4_native::DroidCause53 cause53 = kja_dism4_native::DroidCause53::none;
    bool impulseLogged53 = false;
    unsigned detachedParts53 = 0;
    std::array<int, 16> proxyParents53{};
    bool refreshFrozen53 = false;
    double launchScale53 = 1.;
    uint32_t throwRevision = 0;
    uint64_t throwClock = 0;
    bool integratedThrow = false, wallWitness = false;
    GripLease grip{};
    kja_ragdollstuck01::LootAnchor<V> lootAnchor;
    bool reportedClientAnchor = false;
    V partCentre{};
    std::vector<PartTRS> saved, written;
    std::vector<bool> touched;
    std::vector<uintptr_t> parts;
    double age = 0, missingRoomSeconds = 0;
    bool requested = true, rendered = false, frozen_pose = false, early_pose = false;
    uint32_t attemptedStamp = ~0u;
    uint64_t fallback_start = 0;
    std::vector<PartTRS> fallback_from;
};
inline std::array<std::unique_ptr<Corpse>, rag01::corpseCapacity> corpses;
inline uint32_t area = 0, epoch = 0, producer = 0;
inline kja_rag03_wire::Mapping gripAim;
inline bool saveObserver = false;
inline bool (*impactKnock)(uint32_t caster, uint32_t target, uint32_t generation) = nullptr;
struct Watch {
    uint32_t id, generation;
    uintptr_t client;
};
inline std::vector<Watch> watched;
inline uint64_t clock = 0;
inline bool paused = false, resetPending = false, roomQualified = false;
inline size_t firstCorpse = 0;
struct Perf {
    uint64_t window = 0, frames = 0, steps = 0, floors = 0, rays = 0, hits = 0, deferred = 0;
    double totalMs = 0, peakMs = 0;
    unsigned retained = 0, moving = 0;
};
inline Perf perf;
inline void fallback(const Corpse& corpse, const char* reason) {
    if (kja_mesh_native::diag)
        kja_mesh_native::diag("RAGDOLL02 fallback id=%08x generation=%u reason=%s", corpse.target, corpse.generation,
                              reason);
}
inline uintptr_t room_area(DWORD thread, uint32_t player, uint32_t currentArea) {
    if (GetCurrentThreadId() != thread) return 0;
    __try {
        const auto c = kja_vert_native::creature(kja_vert_native::server(), player);
        if (!c || field<uint32_t>(c, 0x90) != currentArea) return 0;
        return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(c);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
// Sample the swept centre and exterior of the visible part on the same room query as RAGDOLL01.
inline bool clear_piece52(const kja_dism4::Entry& e, kja_dism4::V from, kja_dism4::Q old, float oldGround) {
    const auto area =
        room_area(kja_dism4_native::runtime.backend.thread, kja_dism4_native::runtime.backend.actor, e.id.area);
    if (!area || !kja_fpmuzzle_native::qualify_trace()) return false;
    const auto& drop = e.drop;
    for (const auto local : drop.witness52) {
        auto a = from + kja_dism4::rotate(old, local);
        auto b = drop.position + kja_dism4::rotate(drop.orientation, local);
        // WOK handles floor support. Keep the wall rays off the floor itself.
        a.z = std::max(a.z, oldGround + .025f);
        b.z = std::max(b.z, drop.ground + .025f);
        const auto delta = b - a;
        if (kja_dism4::dot(delta, delta) < 1e-10f) continue;
        const auto result =
            kja_fpmuzzle_native::trace(area, kja_dism4_native::runtime.backend.actor, {a.x, a.y, a.z}, {b.x, b.y, b.z});
        if (result.state != kja_fpmuzzle::Clearance::clear) return false;
    }
    return true;
}
struct BindPiece52 {
    BindPiece52() { kja_dism4::room_clear52 = clear_piece52; }
};
inline BindPiece52 bindPiece52;
inline Corpse* find(uint32_t id, uint32_t gen) {
    for (auto& r : corpses)
        if (r && r->target == id && r->generation == gen) return r.get();
    return nullptr;
}
inline bool aim_for(uint32_t host, uint32_t worldArea, uint32_t player, uint32_t session, kja_rag03_wire::Aim& aim) {
    if (!host || !session || !gripAim.open(false) || !kja_npc::read(gripAim.data->aim, aim) || aim.host != host ||
        aim.area != worldArea || aim.player != player || aim.session != session)
        return false;
    const auto now = kja_npc::now(), freq = kja_npc::frequency();
    if (!freq || !aim.qpc || aim.qpc > now || now - aim.qpc > freq / 8 || !std::isfinite(aim.yaw) ||
        !std::isfinite(aim.pitch) || std::abs(aim.pitch) > 180.f)
        return false;
    for (float coordinate : aim.hand)
        if (!std::isfinite(coordinate)) return false;
    for (float coordinate : aim.origin)
        if (!std::isfinite(coordinate)) return false;
    return true;
}
inline V ja_metres(const float* value) {
    return V{value[0], value[1], value[2]} * (1. / KJA_DEFAULT_UNITS_PER_METRE);
}
inline bool (*protected_native_target)(uintptr_t, uint32_t) = nullptr;
inline bool protected_actor(uintptr_t c, uint32_t id) {
    if (!c || kja_companion_native::member(id) || (protected_native_target && protected_native_target(c, id)))
        return true;
    const auto obj = kja_vfx_native::vf<uintptr_t(__thiscall*)(uintptr_t)>(c, 0x10)(c);
    return !obj || field<uint32_t>(obj, 0xfc) || field<uint32_t>(obj, 0x22c);
}
inline uint32_t classic_target = 0, classic_generation = 0, classic_player = 0;
inline bool eligible(uint32_t id, uint32_t generation) {
    const auto& rt = kja_enemy::runtime;
    const bool classic = classic_target == id && classic_generation == generation && generation;
    if ((!classic && !rt.live()) || id == (classic ? classic_player : rt.player) || kja_companion_native::member(id))
        return false;
    const auto server = kja_cb_native::server();
    const auto c = server ? kja_cb_native::creature(server, id) : 0;
    if (!c || field<uint32_t>(c, 0x90) != area || kja_cb_native::hp(c) > 0 || protected_actor(c, id)) return false;
    if (classic) return true;
    // Native death can clear the active faction. A living hostile sighting is valid only for the same current client
    // object and generation in this epoch and area.
    const auto client = kja_dism4_native::client_of(id);
    if (client && std::any_of(watched.begin(), watched.end(), [&](const Watch& witness) {
            return witness.id == id && witness.generation == generation && witness.client == client;
        }))
        return true;
    return kja_cb_native::is_enemy(server, id, rt.player);
}
inline void enroll(uint32_t target, uint32_t generation) {
    if (!generation || !kja_ragdism07::live || find(target, generation)) return;
    if (kill364::changedContact(target)) return;
    const auto original = kill364::resolve(target);
    const bool classic = classic_target == target && classic_generation == generation;
    if (!original.actor || original.area != area ||
        (!classic && original.generation && original.generation != generation))
        return;
    if (kja_dism4_native::excluded(target, generation) || !kja_mdrag13s1::rag01_enabled ||
        !eligible(target, generation))
        return;
    if (kja_mdrag13s1::rag01_grip_pose && kja_mdrag13s1::rag01_grip_pose(target)) return;
    const auto cc = kja_dism4_native::client_of(target);
    if (!cc || cc != original.client || !kill364::current(original)) return;
    const auto g = kja_dism4_native::gob_of(cc);
    if (g != original.gob || !kill364::current(original)) return;
    std::string model;
    if (!kja_dism4_native::name(g, model) || kja_dism4_native::excluded(target, generation, model) ||
        !kja_ragdism09::may_fit(kja_ragdism07::ragdollFamilies, kja_ragdism09::model_class(model)))
        return;
    const auto open = rag01::free_corpse(corpses);
    if (open != corpses.end()) {
        kill364::on_body(original, "corpse_enroll", [&] {
            auto r = std::make_unique<Corpse>();
            r->target = target;
            r->generation = generation;
            auto& t = r->identity.track;
            t.area = area;
            t.client_obj = cc;
            t.client_area = field<uintptr_t>(cc, 0x20);
            t.gob = g;
            t.model = original.model;
            t.root = original.root;
            r->identity.corpseActor364 = original.actor;
            r->identity.seed.key = {epoch, area, target, generation, 1};
            *open = std::move(r);
        });
        return;
    }
    if (kja_mesh_native::diag)
        kja_mesh_native::diag("RAGDOLL01 capacity id=%08x generation=%u max=16", target, generation);
}
// A qualified, newly enrolled corpse starts with a small visual impulse.
inline void blast_death_impl(uint32_t attacker, uint32_t target, uint32_t generation, const kja_vec3& point) {
    auto* corpse = find(target, generation);
    if (!corpse || !corpse->requested || !roomQualified || corpse->integratedThrow) return;
    const auto shooter = kja_cb_native::creature(kja_cb_native::server(), attacker);
    if (!shooter || field<uint32_t>(shooter, 0x90) != area) return;
    const auto origin = field<kja_vec3>(shooter, 0x94);
    const double x = point.x - origin.x, y = point.y - origin.y;
    const double distance = std::sqrt(x * x + y * y);
    if (!std::isfinite(distance) || distance <= .20 || distance > 90.) return;
    corpse->blastVelocity = {x / distance * 1.15, y / distance * 1.15, .24};
    if (kja_mesh_native::diag)
        kja_mesh_native::diag("BLASTFEEL02 kill_seed attacker=%08x target=%08x generation=%u speed_mps=1.15", attacker,
                              target, generation);
}
inline void blast_death(uint32_t attacker, uint32_t target, uint32_t generation, const kja_vec3& point) {
    __try {
        blast_death_impl(attacker, target, generation, point);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
inline void park_hidden_droid_proxies53(Corpse& r) {
    auto& bodies = r.skin.rig.bodies;
    if (bodies.empty() || bodies.size() > r.proxyParents53.size()) return;
    uint32_t parked = 0;
    unsigned count = 0;
    for (const auto& e : kja_dism4_native::runtime.entries) {
        if (e.id.area != area || e.id.target != r.target || e.id.generation != r.generation || !e.profile ||
            !e.profile->mechanical || (!e.id.part_slot && r.cause53 == kja_dism4_native::DroidCause53::none))
            continue;
        const int joint = r.skin.node(e.profile->joint);
        if (joint < 0 || r.skin.under(bodies.front().shape.node, joint)) continue;
        ++count;
        for (unsigned i = 1; i < bodies.size(); ++i)
            if (r.skin.under(bodies[i].shape.node, joint)) parked |= 1u << i;
    }
    bool changed = false;
    for (unsigned i = 1; i < bodies.size(); ++i) {
        auto& b = bodies[i];
        const auto parent = r.proxyParents53[i];
        const bool hide = (parked & (1u << i)) != 0;
        if (b.parked != hide) {
            changed = true;
            if (hide) {
                b.v = {};
                b.w = {};
            } else {
                const auto& anchor = bodies[parent >= 0 ? parent : 0];
                b.x = anchor.at(b.shape.centre);
                b.rotation = anchor.rotation;
                b.v = anchor.v;
                b.w = anchor.w;
            }
            b.parked = hide;
        }
        b.shape.parent = hide ? -1 : parent >= 0 && (parked & (1u << parent)) ? 0 : parent;
    }
    r.detachedParts53 = count;
    if (changed && r.frozen_pose) r.refreshFrozen53 = true;
}
inline void seed_droid53(Corpse& r) {
    using Cause = kja_dism4_native::DroidCause53;
    auto& rig = r.skin.rig;
    if (rig.bodies.empty() || r.skin.family != kja_ragdism07::droid || r.cause53 == Cause::none || r.throwRevision ||
        r.grip.revision)
        return;
    const double speed = r.cause53 == Cause::blaster ? 2.15 : r.cause53 == Cause::melee ? 1.80 : 1.45;
    const V launch = r.hitPush53 * (speed * r.launchScale53) + V{0, 0, .38};
    const V tumble = cross(V{0, 0, 1}, r.hitPush53) * 3.4;
    const V centre = rig.bodies.front().x;
    rig.seed_launch(launch);
    rig.asleep = false;
    rig.quiet = 0;
    for (auto& b : rig.bodies)
        if (!b.detached && !b.parked) {
            b.v = b.v + rag01::limited(cross(tumble, b.x - centre), 2.);
            b.w = tumble;
        }
    if (!r.impulseLogged53) {
        r.impulseLogged53 = true;
        if (kja_mesh_native::diag && kja_dismdroid_native::droidrag53_log())
            kja_mesh_native::diag("DROIDRAG53 impulse id=%08x mps=%.2f cause=%s", r.target, length(launch),
                                  kja_dism4_native::cause53(r.cause53));
    }
}
inline bool attach(Corpse& r, const Skin& src) {
    const auto& t = r.identity.track;
    if (t.gob != src.gob || t.root != src.root || t.model != src.asset || !kja_mdrag13s1_native::current(r.identity))
        return false;
    std::vector<kja_dism4_native::Node> nodes;
    if (!kja_dism4_native::tree(t.gob, nodes) || nodes.size() != src.rest.size()) return false;
    for (size_t i = 0; i < nodes.size(); ++i)
        if (nodes[i].name != src.names[i] || nodes[i].parent_index != src.parents[i]) return false;
    const auto native = kja_cb_native::creature(kja_cb_native::server(), r.target);
    if (!native || field<uint32_t>(native, 0x90) != area || src.rig.bodies.empty()) return false;
    const V anchor = cv(field<kja_vec3>(native, 0x94));
    if (!kja_pose::finite(anchor)) return false;
    const auto offset = src.rig.bodies.front().x - anchor;
    if (std::hypot(offset.x, offset.y) > kja_ragdism07::lootRadius) return false;
    r.lootAnchor.observe(true, true, anchor, false);
    r.skin = src;
    r.parts.clear();
    for (auto& n : nodes) r.parts.push_back(n.part);
    r.saved.resize(nodes.size());
    r.written.resize(nodes.size());
    r.touched.assign(nodes.size(), false);
    // A small tilt breaks the unstable upright equilibrium of a symmetric starting pose.
    for (auto& b : r.skin.rig.bodies) b.w = {.18, 0, 0};
    const V launch = length(r.throwVelocity) > 0. ? r.throwVelocity : r.blastVelocity;
    r.skin.rig.seed_launch(launch);
    for (size_t i = 0; i < r.skin.rig.bodies.size() && i < r.proxyParents53.size(); ++i)
        r.proxyParents53[i] = r.skin.rig.bodies[i].shape.parent;
    park_hidden_droid_proxies53(r);
    seed_droid53(r);
    const bool first = r.requested;
    r.requested = false;
    if (first && kja_mesh_native::diag)
        kja_mesh_native::diag("RAGDISM07 admitted id=%08x generation=%u family=%s model=%s", r.target, r.generation,
                              kja_ragdism07::name(src.family), src.model.c_str());
    if (first && kja_mesh_native::diag)
        kja_mesh_native::diag("RAGDOLL01 begin id=%08x generation=%u model=%s bodies=%u", r.target, r.generation,
                              src.model.c_str(), unsigned(src.rig.bodies.size()));
    return true;
}
using ThrowRelease = kja_mdrag13s1::ThrowRelease;

inline bool matching_world(const ThrowRelease& motion) {
    const auto& rt = kja_enemy::runtime;
    const auto& in = rt.in;
    return kja_mdrag13s1::rag01_enabled && roomQualified && rt.live() && rt.peer_fresh && (rt.peer.flags & 0x1000u) &&
           in.action && in.requested && in.focus && !in.paused && !in.gui && !in.scripted && !in.loading &&
           motion.host && motion.host == epoch && motion.host == rt.combat_context.host_epoch &&
           motion.host == rt.peer.player.reserved && motion.area == area && motion.area == rt.area && motion.session &&
           motion.session == producer && motion.session == rt.peer.producer_session &&
           kja_cb::fresh(rt.peer.qpc, kja_cb::now(), kja_cb::frequency()) &&
           kja_cb::fresh(motion.qpc, kja_cb::now(), kja_cb::frequency());
}
inline void request_skin_impl(const kja_cb_k2& host, uint32_t target, uint32_t generation) {
    if (!kja_mesh_native::allowed() || host.host_epoch != epoch || host.area_id != area) return;
    kja_cb_event request{};
    request.target = target;
    request.target_generation = generation;
    kja_mesh_native::acquire(host, request);
}
inline void request_skin(const kja_cb_k2& host, uint32_t target, uint32_t generation) {
    __try {
        request_skin_impl(host, target, generation);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
inline rag01::AnchorDrive select_anchor(const Skin& skin, int cutNode, const V* gripPoint = nullptr) {
    // The neck matches the living grip. An attached upper torso can carry its base if the neck was severed.
    for (const char* label : {"neck_g", "neck", "torsoupr_g", "torso_g"}) {
        const int node = skin.node(label);
        if (node < 0 || (cutNode >= 0 && skin.under(node, cutNode))) continue;
        const int index = skin.owner[node];
        if (index < 0 || size_t(index) >= skin.rig.bodies.size()) continue;
        const auto& body = skin.rig.bodies[index];
        if (body.detached || body.parked || (cutNode >= 0 && skin.under(body.shape.node, cutNode))) continue;
        const auto& proxy = skin.names[body.shape.node];
        if (proxy != "neck_g" && proxy != "neck" && proxy != "torsoupr_g" && proxy != "torso_g") continue;
        const V point = skin.rest[node].p;
        if (!kja_pose::finite(point) || length(point - body.shape.centre) > .55) continue;
        return {index, point, body.at(point)};
    }
    // Wider rigs can use a current, measured living-grip point on an intact proximal proxy.
    if (!gripPoint || !kja_pose::finite(*gripPoint)) return {};
    rag01::AnchorDrive result{};
    double best = INFINITY;
    for (size_t i = 0; i < skin.rig.bodies.size(); ++i) {
        const auto& body = skin.rig.bodies[i];
        const bool severed = cutNode >= 0 && skin.under(body.shape.node, cutNode);
        const double delta = length(*gripPoint - body.shape.centre);
        if (!kja_ragdism09::grip_candidate(body.detached, body.parked, severed, delta) || delta >= best) continue;
        best = delta;
        result = {int(i), *gripPoint, body.at(*gripPoint)};
    }
    return result;
}
inline bool held_proof(const ThrowRelease& motion, kja_rag03_wire::Aim& aim) {
    if (!saveObserver || !motion.press || motion.groupSlot >= KJA_NPC_SLOTS ||
        motion.caster != kja_enemy::runtime.player || !std::isfinite(motion.rangeMetres) || motion.rangeMetres <= 0 ||
        motion.rangeMetres > 60 || !kja_cb::finite(motion.gripPoint) ||
        length(cv(motion.gripPoint) - cv(motion.feet)) > 3.5 || GetTickCount64() >= motion.holdUntilMs ||
        !aim_for(motion.host, motion.area, motion.caster, motion.session, aim) || (aim.flags & kja_rag03_wire::Knocked))
        return false;
    return kja_enemy_native::fp_current(kja_enemy_native::creature(motion.caster)) > 0;
}
inline bool prepare_throw_impl(ThrowRelease& motion) {
    if (!matching_world(motion) || !eligible(motion.target, motion.generation) || !kja_mesh_native::allowed() ||
        kja_dism4_native::excluded(motion.target, motion.generation) || !motion.effect || !motion.revision ||
        !motion.generation || !motion.owner || !kja_cb::finite(motion.metresPerSecond) || !kja_cb::finite(motion.feet))
        return false;
    kja_rag03_wire::Aim aim{};
    if (motion.held && !held_proof(motion, aim)) return false;
    const auto* corpse = find(motion.target, motion.generation);
    if ((corpse && corpse->fallback_start) || (!corpse && rag01::free_corpse(corpses) == corpses.end())) return false;
    if (kja_mesh_native::scope_area != motion.area || kja_mesh_native::scope_epoch != motion.host) return false;
    const auto cc = kja_dism4_native::client_of(motion.target);
    for (const auto& actor : kja_mesh_native::actors) {
        if (!cc || actor.cc != cc || actor.id != motion.target || actor.generation != motion.generation) continue;
        const auto& body = actor.parts[0];
        const auto now = kja_cb::now(), freq = kja_cb::frequency();
        if (!body.ready || !body.failure.empty() || !freq || !body.qpc || now < body.qpc ||
            now - body.qpc > kja_mesh_native::mesh_age_ticks() || body.gob != kja_dism4_native::gob_of(cc) ||
            body.model != field<uintptr_t>(body.gob, 0x84) || body.root != field<uintptr_t>(body.gob, 0x98))
            return false;
        const V current = cv(field<kja_vec3>(body.gob, 0xa4));
        const V delta = current - V{body.origin.x, body.origin.y, body.origin.z};
        const double age = double(now - body.qpc) / freq, speed = length(cv(motion.metresPerSecond));
        if (!kja_pose::finite(current) || length(current - cv(motion.feet)) > .0201 ||
            length(delta) > std::min(.5, .025 + (speed + 1.) * age))
            return false;
        auto skin = std::make_shared<Skin>();
        if (!build(actor, *skin) || kja_dism4_native::excluded(motion.target, motion.generation, skin->model))
            return false;
        // The previous render and accepted feet can differ by one tick of translation.
        for (auto& transform : skin->rest) transform.p = transform.p + delta;
        for (auto& fitted : skin->rig.bodies) {
            fitted.x = fitted.x + delta;
            fitted.travelOrigin = fitted.travelOrigin + delta;
            fitted.shape.centre = fitted.shape.centre + delta;
            fitted.shape.joint = fitted.shape.joint + delta;
        }
        const V observedGrip = cv(motion.gripPoint);
        if (motion.held && select_anchor(*skin, -1, &observedGrip).body < 0) return false;
        motion.skin = std::move(skin);
        return true;
    }
    return false;
}
inline bool prepare_throw(ThrowRelease& motion) {
    __try {
        return prepare_throw_impl(motion);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool begin_held(Corpse& corpse, const ThrowRelease& motion) {
    auto& hold = corpse.grip;
    kja_rag03_wire::Aim aim{};
    if (hold.active || hold.revision || !held_proof(motion, aim)) return false;
    if (corpse.requested && !attach(corpse, *motion.skin)) return false;
    const V observedGrip = cv(motion.gripPoint);
    const auto incoming = select_anchor(corpse.skin, corpse.cutNode, &observedGrip);
    if (incoming.body < 0) return false;
    hold.drive = incoming;
    hold.initial = incoming.target;
    hold.caster = motion.caster;
    hold.press = motion.press;
    hold.session = motion.session;
    hold.slot = motion.groupSlot;
    hold.owner = motion.owner;
    hold.revision = motion.revision;
    const auto& cb = kja_enemy::runtime.combat_context;
    hold.verdictHead = cb.verdict_head;
    hold.reaction = cb.reaction_sequence;
    hold.deadline = motion.holdUntilMs;
    hold.distance = std::clamp(length(cv(motion.gripPoint) - ja_metres(aim.hand)), 128. / 36., 256. / 36.);
    hold.range = motion.rangeMetres;
    hold.massGrip = motion.massGrip;
    hold.active = true;
    auto& rig = corpse.skin.rig;
    rig.quiet = 0;
    rig.asleep = false;
    rig.accumulator = 0;
    for (auto& b : rig.bodies)
        if (!b.detached) b.v = rag01::limited(cv(motion.metresPerSecond), rag01::anchorSpeed);
    corpse.throwClock = kja_cb::now();
    if (kja_mesh_native::diag)
        kja_mesh_native::diag(
            "RAGDOLL03 held_takeover id=%08x generation=%u owner=%u revision=%u slot=%u host=%u session=%u frame=%u effect=%llu anchor=%s native_release=complete",
            corpse.target, corpse.generation, hold.owner, hold.revision, hold.slot, motion.host, hold.session,
            motion.frame, (unsigned long long)motion.effect,
            corpse.skin.names[rig.bodies[hold.drive.body].shape.node].c_str());
    return true;
}
inline void finish_death_impl(uint32_t target, uint32_t generation, const ThrowRelease& motion) {
    auto& rt = kja_enemy::runtime;
    if (rt.owner.owns(target)) return;
    enroll(target, generation);
    auto* corpse = find(target, generation);
    if (!corpse || corpse->frozen_pose || corpse->fallback_start || !motion.skin || corpse->throwRevision ||
        motion.target != target || motion.generation != generation || !matching_world(motion) ||
        !eligible(target, generation))
        return;
    const auto& track = corpse->identity.track;
    if (!kja_mdrag13s1_native::current(corpse->identity) || track.gob != motion.skin->gob ||
        track.root != motion.skin->root || track.model != motion.skin->asset ||
        !kja_cb::finite(field<kja_vec3>(track.gob, 0xa4)) ||
        length(cv(field<kja_vec3>(track.gob, 0xa4)) - cv(motion.feet)) > .0201)
        return;
    if (motion.held) {
        if (!begin_held(*corpse, motion) && kja_mesh_native::diag)
            kja_mesh_native::diag("RAGDOLL03 held_fallback id=%08x generation=%u revision=%u reason=anchor_unqualified",
                                  target, generation, motion.revision);
        return;
    }
    if (!kja_ragdism10::can_seed_launch(corpse->requested, corpse->early_pose, corpse->cutNode >= 0,
                                        corpse->frozen_pose))
        return;
    // A first-pose acquisition owns the transforms already. Deliver the one accepted launch as velocity on that rig
    // without reseeding its pose.
    corpse->throwVelocity = rag01::limited(cv(motion.metresPerSecond), 12.);
    if (corpse->requested) {
        if (!attach(*corpse, *motion.skin)) {
            corpse->throwVelocity = {};
            return;
        }
    } else
        corpse->skin.rig.seed_launch(corpse->throwVelocity);
    corpse->early_pose = false;
    corpse->throwRevision = motion.revision;
    corpse->throwClock = kja_cb::now();
    if (kja_mesh_native::diag)
        kja_mesh_native::diag(
            "RAGDOLL01 throw_takeover id=%08x generation=%u owner=%u revision=%u host=%u area=%08x session=%u frame=%u qpc=%llu effect=%llu velocity_mps=(%.4f,%.4f,%.4f)",
            target, generation, motion.owner, motion.revision, motion.host, motion.area, motion.session, motion.frame,
            (unsigned long long)motion.qpc, (unsigned long long)motion.effect, corpse->throwVelocity.x,
            corpse->throwVelocity.y, corpse->throwVelocity.z);
}
inline void finish_death(uint32_t target, uint32_t generation, const ThrowRelease& motion) {
    __try {
        finish_death_impl(target, generation, motion);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
inline void end_held(Corpse& corpse, HoldEnd end, const kja_rag03_wire::Aim* aim = nullptr) {
    auto& hold = corpse.grip;
    if (!hold.active) return;
    hold.active = false;
    auto& rig = corpse.skin.rig;
    V launch{};
    if (end == HoldEnd::key_up && aim) {
        const auto& anchor = rig.bodies[hold.drive.body];
        const V measured = anchor.v + cross(anchor.w, anchor.at(hold.drive.point) - anchor.x);
        launch = rag01::grip_launch(hold.massGrip, aim->yaw * kja_pose::pi / 180., aim->pitch * kja_pose::pi / 180.,
                                    measured);
    }
    const bool thrown = length(launch) >= 4. / 36.;
    if (!thrown) launch = {};
    for (auto& body : rig.bodies)
        if (!body.detached) body.travelOrigin = body.x;
    rig.seed_launch(launch);
    rig.quiet = 0;
    rig.asleep = false;
    rig.accumulator = 0;
    corpse.throwVelocity = launch;
    corpse.throwClock = kja_cb::now();
    if (thrown) corpse.throwRevision = hold.revision;
    hold.impact.armed = thrown && aim && (aim->flags & kja_rag03_wire::Impact);
    hold.impactUntil = hold.impact.armed ? GetTickCount64() + 850 : 0;
    hold.resumeDrop = end == HoldEnd::pause || end == HoldEnd::menu || end == HoldEnd::cutscene || end == HoldEnd::save;
    if (kja_mesh_native::diag)
        kja_mesh_native::diag(
            "RAGDOLL03 %s id=%08x generation=%u owner=%u revision=%u slot=%u session=%u reason=%s thrown=%d velocity_mps=(%.3f,%.3f,%.3f)",
            end == HoldEnd::key_up ? "held_release" : "held_drop", corpse.target, corpse.generation, hold.owner,
            hold.revision, hold.slot, hold.session, rag01::hold_end_name(end), int(thrown), launch.x, launch.y,
            launch.z);
}
inline void break_held(HoldEnd end) {
    for (auto& corpse : corpses)
        if (corpse) {
            end_held(*corpse, end);
            corpse->grip.impact.armed = false;
            if (end == HoldEnd::area || end == HoldEnd::load || end == HoldEnd::inactive)
                corpse->grip.resumeDrop = false;
        }
}
inline void native_boundary(kja_handoff::Reason reason) {
    using R = kja_handoff::Reason;
    if (!saveObserver) return;
    switch (reason) {
        case R::save: break_held(HoldEnd::save); break;
        case R::load: break_held(HoldEnd::load); break;
        case R::area_exit: break_held(HoldEnd::area); break;
        case R::dialogue:
        case R::cutscene: break_held(HoldEnd::cutscene); break;
        case R::menu: break_held(HoldEnd::menu); break;
        case R::pause: break_held(HoldEnd::pause); break;
        default: break;
    }
}
inline HoldEnd from_stop(uint32_t reason) {
    switch (reason) {
        case kja_grip::None: return HoldEnd::keep;
        case kja_grip::Pause: return HoldEnd::pause;
        case kja_grip::Menu: return HoldEnd::menu;
        case kja_grip::Focus: return HoldEnd::focus;
        case kja_grip::Dialogue: return HoldEnd::cutscene;
        case kja_grip::Area: return HoldEnd::area;
        // The frame's Save name also covers native loads. Only the exact entry observer can distinguish a save in the
        // current world from LoadGame.
        case kja_grip::Save: return HoldEnd::load;
        case kja_grip::PlayerHeld: return HoldEnd::knockdown;
        default: return HoldEnd::inactive;
    }
}
inline bool hit_since(const GripLease& hold, const kja_cb_k2& combat) {
    if (combat.reaction_sequence != hold.reaction) return true;
    const unsigned count = std::min(unsigned(combat.verdict_head - hold.verdictHead), unsigned(KJA_CB_VERDICTS));
    for (unsigned i = 0; i < count; ++i) {
        const auto& v = combat.verdicts[(combat.verdict_head - i - 1) % KJA_CB_VERDICTS];
        if (v.host_epoch == combat.host_epoch && v.target == hold.caster && v.status == KJA_CB_VS_ROLLED &&
            (v.flags & KJA_CB_VF_INCOMING) && v.result >= KJA_CB_HIT && v.result <= KJA_CB_AUTO)
            return true;
    }
    return false;
}
inline void update_holds_impl(const kja_cb_k2& combat, bool fHeld, uint32_t press) {
    const auto& rt = kja_enemy::runtime;
    if (std::none_of(corpses.begin(), corpses.end(), [](const auto& r) { return r && r->grip.active; })) return;
    const bool world = kja_mdrag13s1::rag01_enabled && rt.live() && rt.peer_fresh && combat.host_epoch == epoch &&
                       combat.area_id == area && combat.player_id == rt.player &&
                       producer == rt.peer.producer_session && (rt.peer.flags & 0x1000u);
    kja_rag03_wire::Aim aim{};
    const bool fresh = world && aim_for(epoch, area, rt.player, producer, aim);
    const auto caster = world ? kja_enemy_native::creature(rt.player) : 0;
    const int force = kja_enemy_native::fp_current(caster);
    const bool knocked = (aim.flags & kja_rag03_wire::Knocked) != 0 || (rt.player_effects.mask & KJA_NPC_E_KNOCKDOWN) ||
                         (rt.peer.player.flags & KJA_NPC_JP_KNOCKDOWN);
    const auto now = GetTickCount64();
    for (auto& corpse : corpses)
        if (corpse && corpse->grip.active) {
            auto& hold = corpse->grip;
            const auto& anchor = corpse->skin.rig.bodies[hold.drive.body];
            const double yaw = aim.yaw * kja_pose::pi / 180., pitch = aim.pitch * kja_pose::pi / 180.;
            const V target = rag01::grip_target(ja_metres(aim.hand), yaw, pitch, hold.distance, hold.slot);
            const bool inRange = length(target - hold.initial) <= rag01::anchorTravel &&
                                 length(anchor.at(hold.drive.point) - ja_metres(aim.origin)) <= hold.range;
            const auto end = rag01::hold_end(world && combat.player_hp > 0 ? HoldEnd::keep : HoldEnd::inactive, fresh,
                                             world && hit_since(hold, combat), knocked, force, now, hold.deadline,
                                             inRange, fHeld, press == hold.press && hold.session == producer);
            if (end == HoldEnd::keep) {
                hold.drive.target = target;
                hold.verdictHead = combat.verdict_head;
                hold.reaction = combat.reaction_sequence;
            } else
                end_held(*corpse, end, fresh ? &aim : nullptr);
        }
}
inline void update_holds(const kja_cb_k2& combat, bool fHeld, uint32_t press) {
    __try {
        update_holds_impl(combat, fHeld, press);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        break_held(HoldEnd::inactive);
    }
}
inline void seed_draw(Corpse& r) {
    const auto& t = r.identity.track;
    if (!kja_mesh_native::native_ok || !kja_mdrag13s1_native::current(r.identity)) return;
    kja_mesh_native::Actor a;
    a.id = r.target;
    a.cc = t.client_obj;
    a.generation = r.generation;
    for (int i = 0; i < 2; ++i) {
        auto& c = a.parts[i];
        c.gob = i ? kja_mesh_native::gob(t.client_obj, 0xfe) : t.gob;
        if (!c.gob || (i && c.gob == t.gob)) continue;
        c.model = field<uintptr_t>(c.gob, 0x84);
        c.root = field<uintptr_t>(c.gob, 0x98);
        std::string why;
        if (!kja_mesh_native::capture_component(a, c, why) && !i) return;
    }
    Skin skin;
    if (build(a, skin)) attach(r, skin);
}
inline bool droid_hit_impl53(uint32_t session, const kja_cb_k2& host, const kja_cb_event& hit, bool allowBreak) {
    namespace dism = kja_dism4_native;
    using Cause = dism::DroidCause53;
    if (!dism::droidrag53_enabled || !session || hit.host_epoch != host.host_epoch || host.area_id != area ||
        !hit.target_generation || GetCurrentThreadId() != dism::runtime.backend.thread)
        return false;
    Cause cause = Cause::none;
    if (hit.kind == KJA_CB_SABER && kja_dism13l::saber(hit.weapon_class))
        cause = Cause::saber;
    else if (hit.kind == KJA_CB_BLASTER)
        cause = Cause::blaster;
    else if (hit.kind == KJA_CB_MELEE || hit.kind == KJA_CB_CONTACT)
        cause = Cause::melee;
    else
        return false;
    auto* corpse = find(hit.target, hit.target_generation);
    if (!corpse || corpse->fallback_start || corpse->frozen_pose || corpse->throwRevision || corpse->grip.revision ||
        !kja_mdrag13s1_native::current(corpse->identity))
        return false;
    const auto g = corpse->identity.track.gob;
    std::string model;
    if (!dism::name(g, model) || kja_ragdism09::model_class(model) != kja_ragdism07::droid) return false;
    const auto server = kja_cb_native::server();
    const auto attacker = kja_cb_native::creature(server, hit.attacker);
    const auto victim = kja_cb_native::creature(server, hit.target);
    if (!attacker || !victim || field<uint32_t>(attacker, 0x90) != area || field<uint32_t>(victim, 0x90) != area ||
        kja_cb_native::hp(victim) > 0 || protected_actor(victim, hit.target))
        return false;
    const V from = cv(field<kja_vec3>(attacker, 0x94));
    const V origin = cv(field<kja_vec3>(victim, 0x94));
    const V contact = cv(hit.point);
    if (!kja_pose::finite(from) || !kja_pose::finite(origin) || !kja_pose::finite(contact)) return false;
    if (corpse->cause53 != Cause::none) return false;
    V push = contact - from;
    push.z = 0;
    if (length(push) < .12 || length(contact - origin) > 3.) {
        push = origin - from;
        push.z = 0;
    }
    if (length(push) < .05 || length(push) > 90.) return false;
    corpse->hitPush53 = unit(push);
    corpse->cause53 = cause;
    if (!corpse->requested) seed_droid53(*corpse);
    if (!allowBreak || !roomQualified || !dism::runtime.config.enabled || !(host.flags & KJA_CB_DISMEMBER_CAPABLE) ||
        !kja_dismdroid_native::droidrag53_style(model, cause) ||
        !kja_ragdism07::enabled(kja_ragdism07::dismemberFamilies, kja_ragdism07::droid) ||
        dism::runtime.seen.count(std::make_pair(hit.target, hit.target_generation)) || !dism::cut_faces_ready ||
        length(contact - origin) > 3.)
        return false;

    std::vector<dism::Node> nodes;
    if (!dism::tree(g, nodes) || nodes.empty()) return false;
    const auto digest = dism::hierarchy(nodes);
    const auto world = kja_mdrag13s1_native::world(g);
    const float scale = field<float>(g, 0x1e0);
    if (!std::isfinite(scale) || scale <= 0) return false;
    std::vector<T> poses;
    std::vector<double> scales;
    poses.reserve(nodes.size());
    scales.reserve(nodes.size());
    for (const auto& node : nodes) {
        const auto local = field<PartTRS>(node.part, 8);
        if (!kja_pose::unit_trs(local)) return false;
        const int parent = node.parent_index;
        const double inherited = parent < 0 ? scale : scales[parent];
        auto t = kja_pose::from_native(local);
        t.p = t.p * inherited;
        poses.push_back(mul(parent < 0 ? world : poses[parent], t));
        scales.push_back(inherited * local.scale);
    }
    char label[129]{};
    kja_dismdroid_native::route_label(hit.target, label);
    const kja_dism4::Profile* best = nullptr;
    double distance = 9.;
    V at{};
    const kja_dism4::Profile* candidate[8]{};
    V candidateAt[8]{};
    unsigned candidates = 0;
    for (const auto& p : dism::runtime.config.profiles) {
        if (!p.mechanical || !p.subtree || !p.built || !p.reviewed || !p.joint_enabled || p.model != model ||
            p.hierarchy != digest || kja_dism4::resolve(dism::runtime.config, label, model, p.limb, &p.joint) != &p ||
            !dism::cut_faces_ready(p))
            continue;
        const auto map = p.node_map.find(p.joint);
        if (map == p.node_map.end() || map->second >= nodes.size()) continue;
        const auto j = map->second;
        if (nodes[j].name != p.joint || nodes[j].parent_index < 0) continue;
        const auto& t = poses[j];
        const V point =
            p.queried ? rag01::point(t, V{p.cut_center.x, p.cut_center.y, p.cut_center.z} * scales[j]) : t.p;
        const V delta = point - contact;
        const double score = dot(delta, delta);
        // Every part within reach is a candidate. A saber still takes the part nearest the blade; a blaster bolt or a
        // blunt hit takes any one of them, never the same part twice in a row.
        if (!std::isfinite(score) || score >= 9.) continue;
        if (cause == Cause::saber && score >= distance) continue;
        dism::BackendImpl::GuardInfo guard;
        if (!dism::runtime.backend.attachment_check(g, hit.target, p, guard)) continue;
        if (candidates < 8) {
            candidate[candidates] = &p;
            candidateAt[candidates] = point;
            ++candidates;
        }
        if (score < distance) {
            distance = score;
            best = &p;
            at = point;
        }
    }
    if (!best) return false;
    if (cause != Cause::saber && candidates > 1) {
        static unsigned turn = 0;
        static const kja_dism4::Profile* last = nullptr;
        unsigned i =
            ((unsigned(GetTickCount64()) * 2654435761u + hit.target * 40503u + (++turn) * 7919u) >> 8) % candidates;
        if (candidate[i] == last) i = (i + 1) % candidates;
        best = candidate[i];
        at = candidateAt[i];
        last = best;
    }
    V away = at - origin;
    away.z = 0;
    away = length(away) > .05 ? unit(away) : corpse->hitPush53;
    const V forward = corpse->hitPush53;
    const V up{0, 0, 1};
    // Short clean drop, fast shrapnel throw, or a low tumbling knock.
    const V launch = cause == Cause::saber     ? away * .85 + up * .70
                     : cause == Cause::blaster ? away * 2.1 + forward * 1.55 + up * 1.8
                                               : away * .8 + forward * 1.45 + up * .45;
    const V spinAxis = cause == Cause::saber     ? unit(cross(up, away))
                       : cause == Cause::blaster ? unit(cross(up, away) + up * .65)
                                                 : unit(cross(up, forward));
    const float spin = cause == Cause::saber ? 2.4f : cause == Cause::blaster ? 11.f : 6.5f;
    const dism::DroidBreak53 strike{best,
                                    cause,
                                    {float(at.x), float(at.y), float(at.z)},
                                    {float(launch.x), float(launch.y), float(launch.z)},
                                    {float(spinAxis.x), float(spinAxis.y), float(spinAxis.z)},
                                    spin};
    kja_cut_event event{};
    event.sequence = hit.sequence + 1;
    event.host_epoch = hit.host_epoch;
    event.target = hit.target;
    event.attacker = hit.attacker;
    event.target_generation = hit.target_generation;
    event.hit_sequence = hit.sequence;
    event.kind = KJA_CB_DISMEMBER;
    event.qpc = hit.qpc;
    event.limb = best->limb;
    event.point = wire(at);
    kja_dism13m::reset_result();
    dism::accept_droid53(session, host, event, strike);
    const char* why = nullptr;
    if (kja_dism13m::result(hit.target, hit.target_generation, why) != kja_dism13m::Outcome::Cut) return false;
    if (auto* current = find(hit.target, hit.target_generation))
        if (!current->requested) park_hidden_droid_proxies53(*current);
    return true;
}
#include "droid_parts_DROIDPARTS53_v001.inl"
inline bool droid_hit53(uint32_t session, const kja_cb_k2& host, const kja_cb_event& hit, bool allowBreak,
                        const kja_mdrag13s1::DroidPartsHit53& evidence) {
    __try {
        if (kja_dism4_native::droidparts53_enabled)
            return droid_parts_guard53(session, host, hit, allowBreak, evidence);
        return !evidence.alive && !evidence.explosion && !evidence.parts_only &&
               droid_hit_impl53(session, host, hit, allowBreak);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool live_parts(Corpse& r, std::vector<kja_dism4_native::Node>& nodes) {
    if (!kja_mdrag13s1_native::current(r.identity) || !kja_dism4_native::tree(r.identity.track.gob, nodes) ||
        nodes.size() != r.parts.size())
        return false;
    for (size_t i = 0; i < nodes.size(); ++i)
        if (nodes[i].part != r.parts[i] || nodes[i].name != r.skin.names[i] ||
            nodes[i].parent_index != r.skin.parents[i] || !kja_pose::writable(r.parts[i] + 8, sizeof(PartTRS)))
            return false;
    return true;
}
inline bool restore(Corpse& r) {
    if (r.requested) return true;
    std::vector<kja_dism4_native::Node> nodes;
    if (!live_parts(r, nodes)) return false;
    for (size_t i = 0; i < nodes.size(); ++i)
        if (r.touched[i]) {
            auto& value = kja_vfx_native::at<PartTRS>(nodes[i].part, 8);
            auto stock = r.saved[i]; // Channel by channel; K2's death animation changes the rotations only
            kja_dlgpose13s::observe_channels(stock, value, r.written[i]);
            if (kja_pose::unit_trs(stock)) value = stock;
        }
    if (kja_enemy::runtime.update_dependents) kja_enemy::runtime.update_dependents(r.identity.track.gob);
    return true;
}
inline bool begin_fallback(Corpse& r, uint64_t now) {
    if (!now || !r.rendered || r.cutNode >= 0 || r.distal >= 0 || r.part || r.grip.revision) return false;
    std::vector<kja_dism4_native::Node> nodes;
    if (!live_parts(r, nodes) || r.written.size() != nodes.size()) return false;
    r.fallback_from = r.written;
    r.fallback_start = now;
    return true;
}
inline double fallback_elapsed(const Corpse& r, uint64_t now, uint64_t frequency) {
    return frequency && now >= r.fallback_start ? double(now - r.fallback_start) / double(frequency)
                                                : kja_v104e::ragdoll_return_seconds;
}
inline bool pose_fallback(Corpse& r) {
    const float weight = kja_v104e::ragdoll_return_weight(fallback_elapsed(r, kja_cb::now(), kja_cb::frequency()));
    if (weight <= 0) {
        restore(r);
        return false;
    }
    std::vector<kja_dism4_native::Node> nodes;
    if (!live_parts(r, nodes) || nodes.size() != r.fallback_from.size()) return false;
    std::vector<PartTRS> locals(nodes.size());
    for (size_t i = 0; i < nodes.size(); ++i)
        if (r.touched[i]) {
            const auto& cur = kja_vfx_native::at<PartTRS>(nodes[i].part, 8);
            kja_dlgpose13s::observe_channels(r.saved[i], cur, r.written[i]);
            if (!kja_pose::unit_trs(r.saved[i]) || !kja_pose::unit_trs(r.fallback_from[i])) return false;
            locals[i] = kja_pose::mix(r.saved[i], r.fallback_from[i], weight);
            if (!kja_pose::unit_trs(locals[i])) return false;
        }
    for (size_t i = 0; i < nodes.size(); ++i)
        if (r.touched[i]) kja_vfx_native::at<PartTRS>(nodes[i].part, 8) = r.written[i] = locals[i];
    if (kja_enemy::runtime.update_dependents) kja_enemy::runtime.update_dependents(r.identity.track.gob);
    return true;
}
inline T transformed(const Body& b, T initial) {
    T out = mul(b.rotation, initial);
    out.p = b.at(initial.p);
    return out;
}
inline int body_for(const Corpse& r, int node, bool detached) {
    const bool below = r.cutNode >= 0 && r.skin.under(node, r.cutNode);
    if (r.cutNode >= 0 && below != detached) return detached ? r.distal : r.proximal;
    return r.skin.owner[node];
}
inline bool pose_source(Corpse& r) {
    std::vector<kja_dism4_native::Node> nodes;
    if (!live_parts(r, nodes)) return false;
    const auto gt = kja_mdrag13s1_native::world(r.skin.gob);
    std::vector<T> desired(nodes.size());
    std::vector<PartTRS> locals(nodes.size());
    for (size_t i = 0; i < nodes.size(); ++i) {
        const auto p = r.skin.parents[i];
        const auto& b = r.skin.rig.bodies[body_for(r, int(i), false)];
        desired[i] = transformed(b, r.skin.rest[i]);
        T local = mul(inverse(p < 0 ? gt : desired[p]), desired[i]);
        const double scale = p < 0 ? r.skin.scale : r.skin.scales[p];
        local.p = local.p * (1. / scale);
        auto& old = kja_vfx_native::at<PartTRS>(nodes[i].part, 8);
        locals[i] = kja_pose::native(local, &old);
        locals[i].scale = float(r.skin.scales[i] / scale);
        if (!kja_pose::unit_trs(locals[i])) return false;
    }
    for (size_t i = 0; i < nodes.size(); ++i) {
        auto& cur = kja_vfx_native::at<PartTRS>(nodes[i].part, 8);
        if (!r.touched[i])
            r.saved[i] = cur;
        else
            kja_dlgpose13s::observe_channels(r.saved[i], cur, r.written[i]);
        cur = r.written[i] = locals[i];
        r.touched[i] = true;
    }
    if (kja_enemy::runtime.update_dependents) kja_enemy::runtime.update_dependents(r.skin.gob);
    return true;
}
#include "ragdism10_pose_native_v002.inl"
inline bool pose_impl(uintptr_t gob) {
    const auto& rt = kja_enemy::runtime;
    const bool classic_pose_world = producer == kja_throwfix02::classic_session && classic_player != KJA_ITEM_NONE &&
                                    kja_mdrag13s1::rag01_enabled && kja_ragdism07::live && !paused && !resetPending;
    if (!classic_pose_world && (!rt.live() || !rt.in.action || !rt.in.requested || rt.in.loading || rt.in.scripted ||
                                rt.peer.producer_session != producer || !kja_ragdism07::ragdollFamilies ||
                                !kja_cb::fresh(rt.peer.qpc, kja_cb::now(), kja_cb::frequency())))
        return false;
    for (auto& r : corpses)
        if (r && r->identity.track.gob == gob) {
            if (rt.owner.owns(r->target)) return false;
            const auto native = kja_cb_native::creature(kja_cb_native::server(), r->target);
            if (native && kja_cb_native::hp(native) > 0) return false;
            if (r->frozen_pose) {
                if (r->refreshFrozen53 && pose_source(*r)) {
                    r->refreshFrozen53 = false;
                    return true;
                }
                return write_frozen_pose(*r);
            }
            if (r->fallback_start) return pose_fallback(*r);
            // Sleeping rigs already have a world-space solution. Reapply it if the same skin draws while the room producer
            // is unavailable.
            if (!roomQualified) {
                if (!r->requested && r->skin.rig.asleep && pose_source(*r)) return true;
                return r->rendered && write_frozen_pose(*r);
            }
            if (r->requested) {
                const auto scene = field<uintptr_t>(gob, 0x94);
                if (!scene) return false;
                const auto stamp = field<uint32_t>(scene, 0x50);
                if (!scene || r->attemptedStamp == stamp) return false;
                r->attemptedStamp = stamp;
                seed_draw(*r);
                if (r->requested) return false;
            }
            if (!pose_source(*r)) return r->rendered && write_frozen_pose(*r);
            if (!r->rendered && kja_mesh_native::diag) {
                kja_mesh_native::diag("CREATUREFIX01 death id=%08x generation=%u model=%s source=k2_corpse_pose",
                                      r->target, r->generation, r->skin.model.c_str());
                kja_mesh_native::diag("RAGDOLL02 pose_takeover id=%08x generation=%u cloth=corpse_pose", r->target,
                                      r->generation);
            }
            r->rendered = true;
            return true;
        }
    return false;
}
inline bool pose(uintptr_t gob) {
    __try {
        return pose_impl(gob);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool has_cap(const kja_dism4::Profile& p) {
    if (kja_dism4_native::dismall02_generated_profile(p)) return kja_dismall02_data::pin(p) != nullptr;
    return std::any_of(std::begin(rag01_caps::seams), std::end(rag01_caps::seams), [&](const rag01_caps::Seam& seam) {
        return seam.limb == p.limb && p.model == seam.model && p.joint == seam.joint &&
               p.part.mdl_sha == seam.partDigest;
    });
}
inline bool posed_cap(const Skin& skin, const kja_dism4::Profile& profile, std::vector<rag01::Facet>& out, V& centre) {
    if (kja_dism4_native::dismall02_generated_profile(profile))
        return kja_dismall02_data::posed(kja_dism4_native::dismall02_cap_directory, skin, profile, out, centre);
    const rag01_caps::Seam* seam = nullptr;
    for (const auto& def : rag01_caps::seams)
        if (def.limb == profile.limb && profile.model == def.model && profile.joint == def.joint &&
            profile.part.mdl_sha == def.partDigest) {
            seam = &def;
            break;
        }
    if (!seam) return false;
    // Mesh capture validated the full transform at every node. The bone palette distributes a common uniform scale. A
    // nonuniform chain requires the full renderer mesh palette, which is unavailable on an unspawned cap.
    if (seam->weighted)
        for (float scale : skin.scales)
            if (std::abs(scale - skin.scale) > .0001 * std::max(1.f, skin.scale)) return false;
    std::vector<V> posed(seam->vertexCount);
    for (unsigned i = 0; i < seam->vertexCount; ++i) {
        const auto& v = rag01_caps::vertices[seam->vertexFirst + i];
        V p{};
        for (unsigned k = 0; k < v.count; ++k) {
            const auto& w = rag01_caps::weights[v.first + k];
            const int bone = skin.node(rag01_caps::names[w.bone]);
            if (bone < 0) return false;
            const V local{w.x * .000001, w.y * .000001, w.z * .000001};
            p = p + rag01::point(skin.rest[bone], local * skin.scales[bone]) * w.weight;
        }
        if (!kja_pose::finite(p)) return false;
        posed[i] = p;
    }
    double mass = 0;
    centre = {};
    out.reserve(seam->count);
    for (unsigned i = 0; i < seam->count; ++i) {
        const auto& f = rag01_caps::faces[seam->first + i];
        rag01::Facet t{posed[f.a - seam->vertexFirst], posed[f.b - seam->vertexFirst], posed[f.c - seam->vertexFirst]};
        const double area = length(cross(t.b - t.a, t.c - t.a));
        if (area <= 1e-10) continue;
        out.push_back(t);
        centre = centre + (t.a + t.b + t.c) * (area / 3);
        mass += area;
    }
    if (mass <= 1e-10) return false;
    centre = centre * (1. / mass);
    return true;
}

inline void classic_enroll(uint32_t target, uint32_t generation, const kja_mesh_native::Actor& actor) {
    if (!roomQualified || target != classic_target || generation != classic_generation) return;
    Skin skin;
    if (!build(actor, skin) || find(target, generation)) return;
    enroll(target, generation);
    for (auto& slot : corpses)
        if (slot && slot->target == target && slot->generation == generation) {
            if (slot->requested && !attach(*slot, skin)) slot.reset();
            return;
        }
}
inline bool score(uint32_t session, const kja_cut_event& e, const kja_dism4::Profile& p, rag01::Cut& result,
                  int& owner) {
    if (!roomQualified) return false;
    auto& hit = contacts[e.hit_sequence % contacts.size()];
    auto* corpse = find(e.target, e.target_generation);
    if (!corpse) {
        enroll(e.target, e.target_generation);
        corpse = find(e.target, e.target_generation);
    }
    if (!corpse || corpse->fallback_start || corpse->cutNode >= 0 || !kja_mdrag13s1_native::current(corpse->identity))
        return false;
    if (kja_mdrag13s1::rag01_grip_pose && kja_mdrag13s1::rag01_grip_pose(e.target)) return false;
    if (!hit.skin || !kja_dismloc13p::same_contact(session, e, hit.session, hit.key)) return false;
    kja_mesh_contact::Surface s{};
    if (!kja_dismloc13p::surface(session, e, s) || !s.triangle || !s.blade) return false;
    const auto& skin = *hit.skin;
    if (skin.model != p.model || corpse->identity.track.gob != skin.gob || corpse->identity.track.model != skin.asset ||
        corpse->identity.track.root != skin.root)
        return false;
    const bool seed = corpse->requested || corpse->seedSession != session || corpse->seedHit != e.hit_sequence ||
                      corpse->seedQpc != e.qpc;
    if (seed && (corpse->integratedThrow || corpse->grip.revision)) return false;
    auto seed_contact = [&]() {
        if (!seed) return true;
        if (!corpse->requested) restore(*corpse);
        if (!attach(*corpse, skin)) return false;
        corpse->seedSession = session;
        corpse->seedHit = e.hit_sequence;
        corpse->seedQpc = e.qpc;
        return true;
    };
    auto found =
        std::find_if(hit.choices.begin(), hit.choices.end(), [&](const ScoredSeam& s) { return s.profile == &p; });
    if (found != hit.choices.end()) {
        result = found->cut;
        owner = found->body;
        return owner >= 0 && seed_contact();
    }
    auto vacant = std::find_if(hit.choices.begin(), hit.choices.end(), [](const ScoredSeam& s) { return !s.profile; });
    if (vacant == hit.choices.end()) return false;
    auto& cache = *vacant;
    cache.profile = &p;
    cache.body = -1;
    const int j = skin.node(p.joint);
    if (j < 0) return false;
    V centre{};
    std::vector<rag01::Facet> cap;
    if (!posed_cap(skin, p, cap, centre)) return false;
    const rag01::Sweep sweep{cv(s.old_a), cv(s.old_b), cv(s.blade_a), cv(s.blade_b), cv(s.point)};
    owner = -1;
    if (skin.under(skin.rig.bodies.front().shape.node, j)) return false;
    constexpr double seam_tolerance = .012;
    struct Witness {
        int body;
        V point{};
        double distance = INFINITY;
    };
    std::vector<Witness> witnesses;
    for (size_t i = 0; i < skin.rig.bodies.size(); ++i) {
        const auto& shape = skin.rig.bodies[i].shape;
        if (skin.under(shape.node, j) && shape.parent >= 0) witnesses.push_back({int(i)});
    }
    if (witnesses.empty()) return false;
    // The closest cap intersection can lie beside another proxy. Keep the closest compatible intersection for each
    // distal proxy in one facet pass.
    if (!rag01::visit_cap_crossings(sweep, cap, [&](V point) {
            const double distance = length(point - sweep.contact);
            for (auto& witness : witnesses) {
                const auto& shape = skin.rig.bodies[size_t(witness.body)].shape;
                // crossed requires its sample to be within both tolerances.
                if (distance < witness.distance && rag01::proxy_distance(point, shape) <= 2 * seam_tolerance + 1e-9) {
                    witness.point = point;
                    witness.distance = distance;
                }
            }
        }))
        return false;
    for (const auto& witness : witnesses) {
        if (!std::isfinite(witness.distance)) continue;
        const auto& shape = skin.rig.bodies[size_t(witness.body)].shape;
        rag01::Cut candidate;
        if (!rag01::crossed(sweep, shape, witness.point, seam_tolerance, candidate)) continue;
        const double plane = std::abs(dot(witness.point - sweep.contact, candidate.normal));
        const double reach = 2 * (shape.half + shape.radius) + seam_tolerance;
        if (!kja_ragdism09::seam_near_contact(witness.distance, plane, reach)) continue;
        candidate.contactDistance = witness.distance;
        candidate.planeDistance = plane;
        candidate.proxyReach = reach;
        candidate.score +=
            std::abs(dot(centre - sweep.contact, candidate.normal)) + length(centre - sweep.contact) * .05;
        if (candidate.score < result.score) {
            result = candidate;
            owner = witness.body;
        }
    }
    cache.cut = result;
    cache.body = owner;
    return owner >= 0 && seed_contact();
}
inline void split(uint32_t session, const kja_cut_event& e, const kja_dism4::Profile& p) {
    rag01::Cut cut;
    int picked = -1;
    if (!score(session, e, p, cut, picked)) return;
    auto* r = find(e.target, e.target_generation);
    if (!r) {
        enroll(e.target, e.target_generation);
        r = find(e.target, e.target_generation);
    }
    if (!r || r->cutNode >= 0) return;
    const Skin& skin = *contacts[e.hit_sequence % contacts.size()].skin;
    if (r->skin.rest.empty() || r->skin.gob != skin.gob) return;
    auto& rig = r->skin.rig;
    const int joint = skin.node(p.joint);
    for (auto& entry : kja_dism4_native::runtime.entries)
        if (entry.id.target == e.target && entry.id.generation == e.target_generation && entry.part &&
            entry.sequence == e.sequence) {
            const int parent = skin.parents[joint];
            if (parent < 0) return;
            r->cutNode = joint;
            r->proximal = skin.owner[parent];
            r->distal = picked;
            for (size_t i = 0; i < rig.bodies.size(); ++i) {
                auto& b = rig.bodies[i];
                const int up = b.shape.parent;
                const bool below = skin.under(b.shape.node, joint);
                if (up >= 0 && below != skin.under(rig.bodies[up].shape.node, joint)) {
                    if (below && skin.under(rig.bodies[picked].shape.node, b.shape.node)) r->distal = int(i);
                    b.shape.parent = -1;
                }
                b.detached = below;
                if (below) {
                    b.v = b.v + rag01::cut_impulse(cut);
                    b.w = b.w + cut.axis * 3;
                }
            }
            if (r->grip.active) {
                const auto replacement = select_anchor(r->skin, r->cutNode);
                if (replacement.body < 0)
                    end_held(*r, HoldEnd::range);
                else {
                    const V target = r->grip.drive.target;
                    r->grip.drive = replacement;
                    r->grip.drive.target = target;
                }
            }
            rig.asleep = false;
            rig.quiet = 0;
            r->part = entry.part;
            r->partCentre = {entry.drop.position.x, entry.drop.position.y, entry.drop.position.z};
            if (kja_mesh_native::diag) {
                kja_mesh_native::diag("CREATUREFIX01 cut id=%08x generation=%u hit=%u part=%u joint=%s", e.target,
                                      e.target_generation, e.hit_sequence, entry.part, p.joint.c_str());
                kja_mesh_native::diag("RAGDOLL01 split id=%08x generation=%u hit=%u joint=%s score_m=%.5f part=%u",
                                      e.target, e.target_generation, e.hit_sequence, p.joint.c_str(), cut.score,
                                      entry.part);
                kja_mesh_native::diag(
                    "RAGDISM09 seam target=%08x generation=%u hit=%u session=%u joint=%s contact_m=%.6f plane_m=%.6f reach_m=%.6f",
                    e.target, e.target_generation, e.hit_sequence, session, p.joint.c_str(), cut.contactDistance,
                    cut.planeDistance, cut.proxyReach);
            }
            return;
        }
}
inline Corpse* for_piece(const kja_dism4::Entry& e) {
    auto* r = find(e.id.target, e.id.generation);
    return r && e.part && r->part == e.part && r->distal >= 0 && kja_mdrag13s1_native::current(r->identity) ? r
                                                                                                            : nullptr;
}
inline bool owns(const kja_dism4::Entry& e) {
    return kja_mdrag13s1::rag01_enabled && for_piece(e) != nullptr;
}
struct BindStep {
    BindStep() { kja_dism4::rag01_step_owner = owns; }
};
inline BindStep bindStep;
inline void drive(kja_dism4::Entry& e) {
    auto* r = for_piece(e);
    if (!r) return;
    const auto& b = r->skin.rig.bodies[r->distal];
    auto p = b.at(r->partCentre);
    e.drop.position = {float(p.x), float(p.y), float(p.z)};
    float q[4];
    kja_pose::to_quat(b.rotation, q);
    e.drop.orientation = kja_dism4::qmul({q[0], q[1], q[2], q[3]}, e.drop.spawn);
    if (e.carried) {
        auto* saved = kja_dism4_native::runtime.backend.find(e.id);
        if (!saved) return;
        const auto origin = kja_dism4::draw_origin(e.drop);
        const auto quat = e.drop.orientation;
        T world = kja_pose::quaternion(quat.x, quat.y, quat.z, quat.w);
        world.p = {origin.x, origin.y, origin.z};
        for (unsigned i = 0; i < saved->carried_n && i < 2; ++i) {
            auto& carried = saved->carried[i];
            const int n = r->skin.node(carried.hook);
            if (n < 0) continue;
            T hand = mul(inverse(world), transformed(r->skin.rig.bodies[body_for(*r, n, true)], r->skin.rest[n]));
            float h[4];
            kja_pose::to_quat(hand, h);
            carried.hand_p = {float(hand.p.x), float(hand.p.y), float(hand.p.z)};
            carried.hand_q = {h[0], h[1], h[2], h[3]};
        }
    }
}
inline void piece_pose(const kja_dism4::Entry& e, uintptr_t gob) {
    auto* r = for_piece(e);
    if (!r) return;
    std::vector<kja_dism4_native::Node> nodes;
    if (!kja_dism4_native::tree(gob, nodes)) return;
    struct Write {
        uintptr_t part;
        PartTRS value;
    };
    std::vector<Write> writes;
    for (const auto& n : nodes) {
        const int i = r->skin.node(n.name);
        if (i < 0 || n.parent_index < 0 || i == r->cutNode || !r->skin.under(i, r->cutNode)) continue;
        const int p = r->skin.parents[i];
        if (p < 0 || nodes[n.parent_index].name != r->skin.names[p]) continue;
        if (!kja_pose::writable(n.part + 8, sizeof(PartTRS))) return;
        T parent = transformed(r->skin.rig.bodies[body_for(*r, p, true)], r->skin.rest[p]);
        T child = transformed(r->skin.rig.bodies[body_for(*r, i, true)], r->skin.rest[i]);
        T local = mul(inverse(parent), child);
        local.p = local.p * (1. / r->skin.scales[p]);
        const auto& cur = kja_vfx_native::at<PartTRS>(n.part, 8);
        auto value = kja_pose::native(local, &cur);
        value.scale = cur.scale;
        if (!kja_pose::unit_trs(value)) return;
        writes.push_back({n.part, value});
    }
    for (auto& w : writes) kja_vfx_native::at<PartTRS>(w.part, 8) = w.value;
}
struct ImpactContact {
    uint32_t target = 0, generation = 0;
    V start{}, witness{};
    double along = 2.;
};
inline ImpactContact contact(const Corpse& corpse, const std::array<V, 28>& old, const kja_cb_k2& combat) {
    ImpactContact best{};
    const auto& bodies = corpse.skin.rig.bodies;
    const auto server = kja_cb_native::server();
    if (!server) return best;
    for (unsigned i = 0; i < combat.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& enemy = combat.entities[i];
        if (enemy.object_id == corpse.target || enemy.object_id == corpse.grip.caster || !kja_cb::valid(enemy))
            continue;
        ImpactContact candidate{};
        for (size_t j = 0; j < bodies.size(); ++j) {
            const auto& body = bodies[j];
            if (body.detached || body.parked) continue;
            V witness{};
            double t = 0;
            if (!rag01::body_contact(old[j], body.x, body.shape.radius, cv(enemy.feet), enemy.radius, enemy.height, t,
                                     witness))
                continue;
            if (t < candidate.along) candidate = {enemy.object_id, enemy.generation, old[j], witness, t};
        }
        if ((candidate.along < best.along ||
             (candidate.generation && candidate.along == best.along && enemy.object_id < best.target)) &&
            kja_cb_native::is_enemy(server, enemy.object_id, corpse.grip.caster))
            best = candidate;
    }
    return best;
}
// Dead bodies that were just handed back to K2.
struct Settle357 {
    uint32_t target = 0;
    uint64_t until = 0;
    unsigned writes = 0;
    float worst = 0;
};
inline std::vector<Settle357> settle357;
inline void settle_add357(uint32_t target) {
    const auto until = kja_cb::now() + kja_cb::frequency() * 4 / 5;
    for (auto& s : settle357)
        if (s.target == target) {
            s.until = until;
            return;
        }
    if (settle357.size() < 32) settle357.push_back({target, until});
}
inline void settle_frame357() {
    for (size_t k = 0; k < settle357.size();) {
        auto& s = settle357[k];
        bool done = kja_cb::now() >= s.until;
        const auto native = kja_cb_native::creature(kja_cb_native::server(), s.target);
        if (!native || kja_cb_native::hp(native) > 0 || kja_enemy::runtime.owner.owns(s.target)) done = true;
        const bool posed =
            std::any_of(corpses.begin(), corpses.end(), [&](const auto& r) { return r && r->target == s.target; });
        if (!done && !posed) {
            const auto gob = kja_dism4_native::gob_of(kja_dism4_native::client_of(s.target));
            std::vector<kja_dism4_native::Node> nodes;
            if (gob && kja_dism4_native::tree(gob, nodes))
                for (const auto& n : nodes) {
                    if (n.parent_index < 0 || n.name == "rootdummy" || n.name == "cutscenedummy") continue;
                    const auto model = field<uintptr_t>(n.part, 4);
                    float base[3]{};
                    PartTRS cur{};
                    if (!model || !kja_pose::copy_read(model + 0x10, base, sizeof base) ||
                        !kja_pose::copy_read(n.part + 8, &cur, sizeof cur) || !kja_pose::unit_trs(cur))
                        continue;
                    float far357 = 0;
                    bool ok = true;
                    for (int c = 0; c < 3; ++c) {
                        ok = ok && std::isfinite(base[c]) && std::fabs(base[c]) < 20.f;
                        far357 = std::max(far357, std::fabs(base[c] - cur.p[c]));
                    }
                    if (!ok || far357 < .001f) continue;
                    s.worst = std::max(s.worst, far357);
                    ++s.writes;
                    std::memcpy(cur.p, base, sizeof base);
                    kja_pose::copy_write(n.part + 8, &cur, sizeof cur);
                }
            if (gob && kja_enemy::runtime.update_dependents) kja_enemy::runtime.update_dependents(gob);
        }
        if (done) {
            if (s.writes && kja_mesh_native::diag)
                kja_mesh_native::diag("SQUISH357 id=%08x offsets_put_back=%u worst_m=%.3f", s.target, s.writes,
                                      s.worst);
            settle357.erase(settle357.begin() + k);
        } else
            ++k;
    }
}
inline void frame_impl(const kja_enemy::FrameIn& in, uint32_t hostEpoch, uint32_t hostArea, const kja_cb_k2& combat,
                       bool classic) {
    if (!kja_enemy::corpse_settle357) kja_enemy::corpse_settle357 = settle_add357;
    if (in.loading || area != hostArea)
        settle357.clear();
    else
        settle_frame357();
    auto& rt = kja_enemy::runtime;
    const auto t = kja_cb::now(), f = kja_cb::frequency();
    const auto scope_producer = classic ? kja_throwfix02::classic_session : rt.peer.producer_session;
    const auto player = classic ? combat.player_id : rt.player;
    classic_player = classic ? player : 0;
    const bool classic_world =
        classic && hostEpoch && hostArea != KJA_ITEM_NONE && player != KJA_ITEM_NONE && !in.scripted && !in.loading;
    kja_ragdism07::live = (classic_world && !in.gui && !in.paused && in.focus) ||
                          (rt.live() && in.requested && in.action && !in.scripted && !in.loading && !in.gui &&
                           !in.paused && in.focus && hostEpoch && hostArea != KJA_ITEM_NONE && rt.peer_fresh &&
                           rt.peer.player.reserved == hostEpoch && kja_cb::fresh(rt.peer.qpc, t, f));
    const bool live = kja_mdrag13s1::world && kja_ragdism07::ragdollFamilies &&
                      (classic_world || (rt.live() && in.requested && in.action && !in.scripted && !in.loading &&
                                         hostEpoch && hostArea != KJA_ITEM_NONE && rt.peer_fresh &&
                                         rt.peer.player.reserved == hostEpoch && kja_cb::fresh(rt.peer.qpc, t, f)));
    const bool pendingDrop =
        std::any_of(corpses.begin(), corpses.end(), [](const auto& r) { return r && r->grip.resumeDrop; });
    if (!live && !kja_mdrag13s1::rag01_enabled && !resetPending && !pendingDrop) return;
    if (resetPending || !live || epoch != hostEpoch || area != hostArea || producer != scope_producer) {
        if (kja_mdrag13s1::rag01_enabled && kja_mesh_native::diag)
            kja_mesh_native::diag("RAGDOLL02 reset epoch=%u area=%08x loading=%d", hostEpoch, hostArea,
                                  int(in.loading));
        const bool sameWorld = !in.loading && area == hostArea &&
                               ((epoch == hostEpoch && producer == scope_producer) || classic ||
                                producer == kja_throwfix02::classic_session);
        const bool resumeWorld = !resetPending && !in.loading && in.requested && in.action && area == hostArea &&
                                 producer && producer == rt.peer.producer_session;
        for (auto& r : corpses)
            if (r) {
                if (r->grip.active)
                    end_held(*r, in.loading         ? HoldEnd::load
                                 : area != hostArea ? HoldEnd::area
                                 : in.scripted      ? HoldEnd::cutscene
                                                    : HoldEnd::stale);
                if (sameWorld) {
                    restore(*r);
                    if (r->rendered && r->cutNode < 0) settle_add357(r->target);
                }
                if (resumeWorld && r->grip.resumeDrop && kja_mdrag13s1_native::current(r->identity)) continue;
                r.reset();
            }
        for (auto& c : contacts) c = {};
        watched.clear();
        clock = 0;
        resetPending = false;
        perf = {};
        firstCorpse = 0;
        roomQualified = false;
    }
    if (live != kja_mdrag13s1::rag01_enabled && kja_mesh_native::diag)
        kja_mesh_native::diag("RAGDOLL01 mode=%d epoch=%u", int(live), hostEpoch);
    epoch = hostEpoch;
    area = hostArea;
    producer = scope_producer;
    kja_mdrag13s1::rag01_enabled = live;
    if (!live) return;
    const double dt = clock && t >= clock && f ? double(t - clock) / f : 0.;
    clock = t;
    paused = in.paused || in.gui || !in.focus;
    if (!classic && combat.host_epoch == epoch && combat.area_id == area && !paused) {
        for (auto& old : watched) {
            if (kja_dism4_native::client_of(old.id) != old.client) continue;
            bool reused = false;
            for (unsigned i = 0; i < combat.entity_count && i < KJA_CB_ENTITIES; ++i)
                if (combat.entities[i].object_id == old.id && combat.entities[i].generation != old.generation)
                    reused = true;
            if (!reused) {
                auto c = kja_cb_native::creature(kja_cb_native::server(), old.id);
                if (c && kja_cb_native::hp(c) <= 0) enroll(old.id, old.generation);
            }
        }
        watched.clear();
        const auto server = kja_cb_native::server();
        if (server)
            for (unsigned i = 0; i < combat.entity_count && i < KJA_CB_ENTITIES; ++i) {
                const auto& entity = combat.entities[i];
                if (entity.hp <= 0 || entity.object_id == rt.player || kja_companion_native::member(entity.object_id))
                    continue;
                const auto client = kja_dism4_native::client_of(entity.object_id);
                if (client && kja_cb_native::is_enemy(server, entity.object_id, rt.player))
                    watched.push_back({entity.object_id, entity.generation, client});
            }
    }
    constexpr unsigned queryLimit = 896;
    constexpr unsigned queriesPerProxy = 7; // two projections with one extra height each, up to three horizontal rays
    unsigned remaining = queryLimit;
    uint64_t frameSteps = 0;
    unsigned moving = 0, retained = 0;
    const auto nativeArea = paused ? 0 : room_area(rt.thread, player, area);
    const bool haveRoom = nativeArea && kja_fpmuzzle_native::qualify_trace();
    if (!paused) roomQualified = haveRoom;
    const bool armed =
        std::any_of(corpses.begin(), corpses.end(), [](const auto& r) { return r && r->grip.impact.armed; });
    kja_rag03_wire::Aim impactAim{};
    const bool impacts = !classic && armed && !paused && in.focus && impactKnock && combat.area_id == area &&
                         combat.host_epoch == epoch && combat.player_id == rt.player && combat.player_hp > 0 &&
                         kja_cb::fresh(combat.qpc, t, f) && aim_for(epoch, area, rt.player, producer, impactAim) &&
                         (impactAim.flags & kja_rag03_wire::Impact);
    const auto impactMs = armed ? GetTickCount64() : 0;
    struct KnockRequest {
        uint32_t corpse, generation, caster, target, targetGeneration, revision;
    };
    std::array<KnockRequest, rag01::corpseCapacity> knockRequests{};
    unsigned knockCount = 0;
    for (size_t offset = 0; offset < corpses.size(); ++offset) {
        auto& r = corpses[(firstCorpse + offset) % corpses.size()];
        if (!r) continue;
        if (!kja_mdrag13s1_native::current(r->identity)) {
            end_held(*r, HoldEnd::stale);
            r.reset();
            continue;
        }
        const auto serverCreature = kja_cb_native::creature(kja_cb_native::server(), r->target);
        if (serverCreature && kja_cb_native::hp(serverCreature) > 0) {
            end_held(*r, HoldEnd::stale);
            restore(*r);
            r.reset();
            continue;
        }
        if (r->skin.family == kja_ragdism07::droid) park_hidden_droid_proxies53(*r);
        if (r->frozen_pose) {
            ++retained;
            continue;
        }
        if (r->fallback_start) {
            const bool elapsed = fallback_elapsed(*r, t, f) >= kja_v104e::ragdoll_return_seconds;
            if (rt.owner.owns(r->target) || elapsed) {
                const bool restored = restore(*r);
                if (restored && elapsed && kja_mesh_native::diag)
                    kja_mesh_native::diag("RAGDISM09 stock_return id=%08x generation=%u visual=blend_120ms_done",
                                          r->target, r->generation);
                r.reset();
            } else
                ++retained;
            continue;
        }
        double bodyDt = dt;
        if (r->throwClock) {
            bodyDt = f && t >= r->throwClock ? double(t - r->throwClock) / f : 0.;
            if (t >= r->throwClock) r->throwClock = t;
        }
        if (paused || rt.owner.owns(r->target)) continue;
        r->grip.resumeDrop = false;
        r->age += std::min(bodyDt, .1);
        if (r->requested) {
            if (r->age > 1) {
                const char* reason = haveRoom ? "skin_unqualified" : "room_trace_unavailable";
                fallback(*r, reason);
                if (kja_mesh_native::diag)
                    kja_mesh_native::diag("RAGDISM09 stock_return id=%08x generation=%u reason=%s visual=stock",
                                          r->target, r->generation, reason);
                r.reset();
            }
            continue;
        }
        auto& rig = r->skin.rig;
        if (rig.asleep) {
            ++retained;
            continue;
        }
        const bool intactOrdinary =
            r->cutNode < 0 && !r->part && !r->throwRevision && !r->grip.revision && !r->detachedParts53;
        if (!paused) r->missingRoomSeconds = haveRoom ? 0. : r->missingRoomSeconds + std::min(bodyDt, .1);
        if (r->rendered && !haveRoom && (!intactOrdinary || r->missingRoomSeconds < .5)) {
            // No step is attempted while room qualification is unavailable. Keep the displayed sample and resume when
            // the room qualifies.
            ++retained;
            continue;
        }
        const unsigned cost = queriesPerProxy * unsigned(rig.bodies.size());
        const unsigned stepLimit =
            cost && kja_ragdism07::stepping(t, kja_cb::now(), f) ? std::min(2u, remaining / cost) : 0u;
        const auto owed = unsigned((std::min(rig.accumulator + bodyDt, 8 * rag01::step) + 1e-12) / rag01::step);
        if (owed > stepLimit) ++perf.deferred;
        kja_vert_native::Query query{rt.thread, player, area};
        auto ground = [&](V p, double& z) {
            ++perf.floors;
            kja_vert::Surface surface{};
            if (!query.project({float(p.x), float(p.y), float(p.z + .25)}, 0, surface)) {
                // A cut or long limb can start slightly inside a real step. Query the same XY on native WOK again, with
                // a bounded lift.
                ++perf.floors;
                if (!query.project({float(p.x), float(p.y), float(p.z + .60)}, 0, surface)) return false;
            }
            z = surface.point.z;
            return true;
        };
        auto trace = [&](V from, V to) {
            ++perf.rays;
            const auto result =
                kja_fpmuzzle_native::trace(nativeArea, player, {from.x, from.y, from.z}, {to.x, to.y, to.z});
            if (result.state == kja_fpmuzzle::Clearance::clear) return rag01::WallHit{rag01::WallResult::clear, {}};
            if (result.state != kja_fpmuzzle::Clearance::blocked) return rag01::WallHit{};
            ++perf.hits;
            if (!r->wallWitness && kja_mesh_native::diag) {
                r->wallWitness = true;
                kja_mesh_native::diag("RAGDISM09 wall id=%08x generation=%u", r->target, r->generation);
            }
            return rag01::WallHit{rag01::WallResult::blocked, {result.hit.x, result.hit.y, result.hit.z}};
        };
        const auto floorBefore = perf.floors;
        const auto rayBefore = perf.rays;
        const bool wasParked = r->distal >= 0 && rig.bodies[r->distal].parked;
        auto& grip = r->grip;
        if (grip.impact.armed && (!impacts || impactMs >= grip.impactUntil || grip.session != producer))
            grip.impact.armed = false;
        std::array<V, 28> old{};
        if (grip.impact.armed && stepLimit && owed)
            for (size_t i = 0; i < rig.bodies.size(); ++i) old[i] = rig.bodies[i].x;
        const bool anchored = !r->throwRevision && !grip.active;
        const bool native_current =
            serverCreature && field<uint32_t>(serverCreature, 0x90) == area && kja_cb_native::hp(serverCreature) <= 0;
        const V sample = native_current ? cv(field<kja_vec3>(serverCreature, 0x94)) : V{};
        // current above follows the exact client corpse through native server removal. Continue from its last verified
        // native loot point.
        using kja_ragdollstuck01::AnchorSource;
        const auto anchorSource =
            r->lootAnchor.observe(serverCreature != 0, native_current, sample, r->identity.track.phase == 1);
        const V loot = r->lootAnchor.position;
        if (anchored && anchorSource == AnchorSource::client_corpse && !r->reportedClientAnchor) {
            r->reportedClientAnchor = true;
            if (kja_mesh_native::diag)
                kja_mesh_native::diag("RAGDOLLSTUCK01 corpse_anchor id=%08x generation=%u source=last_native",
                                      r->target, r->generation);
        }
        const char* fault_detail = nullptr;
        if (!nativeArea)
            fault_detail = "room_area_missing";
        else if (!haveRoom)
            fault_detail = "room_trace_signature";
        else if (anchored && anchorSource == AnchorSource::unavailable)
            fault_detail = native_current ? "loot_position_nonfinite" : "native_corpse_unavailable";
        const bool keep_pose = !intactOrdinary && kja_ragdism10::keep_rendered_pose(true, true, r->rendered);
        std::array<std::optional<Body>, 28> last_safe_bodies;
        const bool backed_up = keep_pose && !fault_detail && rig.bodies.size() <= last_safe_bodies.size();
        if (backed_up) {
            for (size_t i = 0; i < rig.bodies.size(); ++i) last_safe_bodies[i].emplace(rig.bodies[i]);
        }
        const bool attempted_advance = !fault_detail;
        const auto& rootBefore = rig.bodies.front().x;
        const bool containEdge = anchored && attempted_advance &&
                                 std::hypot(rootBefore.x - loot.x, rootBefore.y - loot.y) <= kja_ragdism07::lootRadius;
        rag01::SupportWitness support{};
        const auto result = attempted_advance
                                ? rig.advance_world(
                                      bodyDt, ground,
                                      [&](Body& b, V last) {
                                          const bool root_anchor = anchored && &b == &rig.bodies.front();
                                          if (root_anchor) kja_ragdism07::clamp_xy(b.x, loot);
                                          const V* lootDisc = root_anchor && kja_dism4_native::droidrag53_enabled &&
                                                                      r->skin.family == kja_ragdism07::droid
                                                                  ? &loot
                                                                  : nullptr;
                                          if (!rag01::clip_room(b, last, trace, lootDisc, kja_ragdism07::lootRadius)) {
                                              fault_detail = "room_ray_unavailable";
                                              return false;
                                          }
                                          if (root_anchor && std::hypot(b.x.x - loot.x, b.x.y - loot.y) >
                                                                 kja_ragdism07::lootRadius + 1e-8) {
                                              fault_detail = "loot_anchor_clipped_outside_radius";
                                              return false;
                                          }
                                          return true;
                                      },
                                      stepLimit, r->grip.active ? &r->grip.drive : nullptr, containEdge,
                                      kja_dism4_native::qual_trace ? &support : nullptr)
                                : Rig::Advance::unavailable_wall;
        remaining -= unsigned(perf.floors - floorBefore + perf.rays - rayBefore);
        if (result != Rig::Advance::ok) {
            const char* reason = result == Rig::Advance::unsupported_floor  ? "walkmesh_missing"
                                 : result == Rig::Advance::unavailable_wall ? "room_trace_unavailable"
                                                                            : "motion_invalid";
            fallback(*r, reason);
            end_held(*r, HoldEnd::stale);
            if (keep_pose) {
                if (backed_up) {
                    for (size_t i = 0; i < rig.bodies.size(); ++i) rig.bodies[i] = *last_safe_bodies[i];
                }
                r->frozen_pose = true;
                ++retained;
                if (kja_mesh_native::diag)
                    kja_mesh_native::diag("RAGDISM10 frozen_pose id=%08x generation=%u reason=%s", r->target,
                                          r->generation, fault_detail ? fault_detail : reason);
                continue;
            }
            const bool blending = anchored && begin_fallback(*r, t);
            if (kja_mesh_native::diag)
                kja_mesh_native::diag("V104E RAGDOLL fallback id=%08x generation=%u detail=%s visual=%s", r->target,
                                      r->generation, fault_detail ? fault_detail : reason,
                                      blending ? "blend_120ms" : "stock");
            if (blending)
                ++retained;
            else {
                if (restore(*r) && kja_mesh_native::diag)
                    kja_mesh_native::diag("RAGDISM09 stock_return id=%08x generation=%u reason=%s visual=stock",
                                          r->target, r->generation, reason);
                r.reset();
            }
            continue;
        }
        if (grip.impact.armed && stepLimit && owed && remaining) {
            const auto hit = contact(*r, old, combat);
            if (hit.generation) {
                --remaining; // one additional validated room ray, shared with the 896 query budget
                if (trace(hit.start, hit.witness).result == rag01::WallResult::clear && grip.impact.consume()) {
                    knockRequests[knockCount++] = {r->target,  r->generation,  grip.caster,
                                                   hit.target, hit.generation, grip.revision};
                }
            }
        }
        frameSteps += std::min(owed, stepLimit);
        if (r->throwRevision && owed && stepLimit) r->integratedThrow = true;
        ++retained;
        if (!rig.asleep) ++moving;
        if (!wasParked && r->distal >= 0 && rig.bodies[r->distal].parked && kja_mesh_native::diag)
            kja_mesh_native::diag("RAGDOLL02 limb_edge_park id=%08x part=%u", r->target, r->part);
        if (rig.asleep && kja_mesh_native::diag) {
            const auto& centre = rig.bodies.front().x;
            kja_mesh_native::diag("CREATUREFIX01 ragdoll_settle id=%08x generation=%u age=%.3f center=%.4f,%.4f,%.4f",
                                  r->target, r->generation, r->age, centre.x, centre.y, centre.z);
            kja_mesh_native::diag("RAGDOLL01 settle id=%08x generation=%u age=%.3f", r->target, r->generation, r->age);
            if (kja_dism4_native::qual_trace && support.samples)
                kja_mesh_native::diag(
                    "RAGDISMQUAL01 support session=%u epoch=%u area=%08x target=%08x generation=%u part=%08x samples=%u body_contacts=%u piece_contacts=%u min_gap_m=%.6f floor_min_m=%.6f floor_max_m=%.6f floor_queries=%llu wall_rays=%llu anchored=%d",
                    producer, epoch, area, r->target, r->generation, r->part, support.samples, support.body_contacts,
                    support.piece_contacts, support.min_gap, support.min_floor, support.max_floor,
                    (unsigned long long)(perf.floors - floorBefore), (unsigned long long)(perf.rays - rayBefore),
                    int(anchored && anchorSource != AnchorSource::unavailable));
            if (anchored && anchorSource != AnchorSource::unavailable) {
                const auto& root = rig.bodies.front().x;
                const auto delta = std::hypot(root.x - loot.x, root.y - loot.y);
                if (anchorSource == AnchorSource::server)
                    kja_mesh_native::diag("RAGDISM07 corpse id=%08x generation=%u authority=k2 delta_xy_m=%.6f",
                                          r->target, r->generation, delta);
                else
                    kja_mesh_native::diag(
                        "RAGDOLLSTUCK01 settle id=%08x generation=%u anchor=last_native delta_xy_m=%.6f", r->target,
                        r->generation, delta);
            }
        }
    }
    for (unsigned i = 0; i < knockCount; ++i) {
        const auto& request = knockRequests[i];
        const bool applied = impactKnock(request.caster, request.target, request.targetGeneration);
        if (kja_mesh_native::diag)
            kja_mesh_native::diag(
                "RAGDOLL03 impact id=%08x generation=%u revision=%u target=%08x target_generation=%u knockdown=%d damage=0 spent=1",
                request.corpse, request.generation, request.revision, request.target, request.targetGeneration,
                int(applied));
    }
    firstCorpse = (firstCorpse + 1) % corpses.size();
    if (!paused && f) {
        const auto end = kja_cb::now();
        const double milliseconds = end >= t ? 1000. * double(end - t) / f : 0.;
        if (!perf.window) perf.window = t;
        ++perf.frames;
        perf.steps += frameSteps;
        perf.totalMs += milliseconds;
        perf.peakMs = std::max(perf.peakMs, milliseconds);
        perf.retained = std::max(perf.retained, retained);
        perf.moving = std::max(perf.moving, moving);
        if (t - perf.window >= f && kja_mesh_native::diag) {
            kja_mesh_native::diag(
                "RAGDOLL02 perf retained=%u moving=%u frames=%llu step_slots=%llu floor=%llu wall_rays=%llu wall_hits=%llu deferred=%llu frame_query_cap=%u mean_ms=%.3f peak_ms=%.3f",
                perf.retained, perf.moving, (unsigned long long)perf.frames, (unsigned long long)perf.steps,
                (unsigned long long)perf.floors, (unsigned long long)perf.rays, (unsigned long long)perf.hits,
                (unsigned long long)perf.deferred, queryLimit, perf.totalMs / perf.frames, perf.peakMs);
            perf = {};
        }
    }
}
inline void frame(const kja_enemy::FrameIn& in, uint32_t ep, uint32_t ar, const kja_cb_k2& combat,
                  bool classic = false) {
    __try {
        frame_impl(in, ep, ar, combat, classic);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        kja_mdrag13s1::rag01_enabled = false;
        resetPending = true;
    }
}
}
namespace kja_mesh_native {
inline void native_rag01_contact(uint32_t s, const kja_cb_event& e, const Actor& a) {
    rag01_visible::snapshot(s, e, a);
}
}
namespace kja_mdrag13s1 {
inline void native_rag01_death(uint32_t target, uint32_t generation) {
    __try {
        rag01_visible::enroll(target, generation);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
}
namespace kja_dism4_native {
inline double native_rag01_score(uint32_t session, const kja_cut_event& e, const Profile& p, kja_vec3& v, kja_vec3& n,
                                 kja_vec3& a) {
    rag01::Cut cut;
    int picked = -1;
    if (!rag01_visible::score(session, e, p, cut, picked)) return INFINITY;
    v = rag01_visible::wire(rag01::cut_impulse(cut));
    n = rag01_visible::wire(cut.normal);
    a = rag01_visible::wire(cut.axis);
    return cut.score;
}
inline void native_rag01_split(uint32_t s, const kja_cut_event& e, const Profile& p) {
    rag01_visible::split(s, e, p);
}
inline void native_rag01_move(Entry& e) {
    rag01_visible::drive(e);
}
inline void native_rag01_limb(const Entry& e, uintptr_t g) {
    rag01_visible::piece_pose(e, g);
}
inline void native_rag01_body(uintptr_t g) {
    rag01_visible::pose(g);
}
}
namespace rag01_visible {
struct BindNativeHooks {
    BindNativeHooks() {
        kja_mdrag13s1::rag01_death = kja_mdrag13s1::native_rag01_death;
        kja_mdrag13s1::droidrag53_hit = droid_hit53;
        kja_mdrag13s1::droidparts53_disarmed = droidparts53_disarmed;
        kja_item_runtime::droidparts53_grenade = droidparts53_grenade;
        kja_blaster13n_hook::death_cue = blast_death;
        kja_mdrag13s1::rag01_prepare_throw = prepare_throw;
        kja_mdrag13s1::rag01_finish_death = finish_death;
        kja_mdrag13s1::rag01_request_skin = request_skin;
        kja_mesh_native::rag01_contact = kja_mesh_native::native_rag01_contact;
        kja_dism4_native::rag01_move = kja_dism4_native::native_rag01_move;
        kja_dism4_native::rag01_limb = kja_dism4_native::native_rag01_limb;
        kja_dism4_native::rag01_body = kja_dism4_native::native_rag01_body;
        kja_dism4_native::rag01_has_cap = has_cap;
        kja_dism4_native::rag01_score = kja_dism4_native::native_rag01_score;
        kja_dism4_native::rag01_split = kja_dism4_native::native_rag01_split;
    }
};
inline BindNativeHooks bindNativeHooks;
}
