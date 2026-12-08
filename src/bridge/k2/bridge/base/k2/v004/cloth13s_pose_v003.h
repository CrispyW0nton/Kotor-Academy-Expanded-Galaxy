#pragma once
#include "pose_core_v004.h"
#include "cloth13s_kernel_v002.h"
#include "cloth13s_profiles_v001.h"
#include "clothjka01_profiles_v002.h"

namespace kja_cloth13s {
namespace k = kja_cloth13s_kernel;
using namespace kja_pose;
inline bool enabled = true;
inline bool final_robe_pose = true;
inline uint64_t (*frame_id)() = nullptr;
inline bool (*paused)() = nullptr;
inline const Profile* profile(const char* name) {
    if (name)
        for (const auto& p : profiles)
            if (!_stricmp(name, p.model)) return &p;
    return nullptr;
}
inline bool cloth_key(const Profile& prof, uint32_t key) {
    if (key >= 77 && key <= 85) return true;
    return prof.full && (key == 25 || key == 26 || key == 75 || key == 76 || key == 95 || key == 96);
}
inline unsigned first_chain(const Profile& prof) {
    return prof.full ? 0u : 3u;
}
inline bool matches_bind(const T& rest, const Node& node) {
    const V pos{node.p[0], node.p[1], node.p[2]};
    if (!finite(rest.p) || length(rest.p - pos) > .0001) return false;
    float q[4];
    to_quat(rest, q);
    const double dot = q[3] * node.q[0] + q[0] * node.q[1] + q[1] * node.q[2] + q[2] * node.q[3];
    return std::isfinite(dot) && std::fabs(dot) >= .99999;
}
template <class NativeRest>
inline const Profile* jedi_profile(const char* name, const char* supermodel, const Map& map, NativeRest native_rest) {
    for (const auto& p : jedi_robe_profiles) {
        if (_stricmp(p.model, name) || _stricmp(p.supermodel, supermodel) || int(p.count) != map.count) continue;
        bool valid = true;
        for (unsigned i = 0; i < p.count && valid; ++i) {
            const auto& node = p.nodes[i];
            const auto& entry = map.entries[i];
            T rest{};
            valid = (!_stricmp(node.name, entry.name) || i == 0) && node.parent == entry.parent;
            if (valid && cloth_key(p, node.key))
                valid = entry.source < 0 && native_rest(i, rest) && matches_bind(rest, node);
        }
        if (valid) return &p;
    }
    return nullptr;
}
inline bool native_helper(const Entry& entry) {
    if (entry.source >= 0 || entry.parent < 0) return false;
    const char* names[] = {"frobe1_g",   "frobe2_g", "lsleeve1_g", "lsleeve2_g", "rsleeve1_g",
                           "rsleeve2_g", "mrobe1_g", "mrobe2_g",   "mrobe3_g",   "lrobe1_g",
                           "lrobe2_g",   "lrobe3_g", "rrobe1_g",   "rrobe2_g",   "rrobe3_g"};
    for (const char* name : names)
        if (!_stricmp(entry.name, name)) return true;
    // Every other cloth / cape / robe bone JA does not drive keeps the game's own animated local too (Malak's
    // cloth_1_g..cloth_27_g, which his own clips key; Nihilus' lcape/mcape/rcape), instead of the model's bind pose,
    // which spread Malak's cloth out like wings while Desann's AI posed him.
    char low[33]{};
    for (int c = 0; c < 32 && entry.name && entry.name[c]; ++c)
        low[c] = char(entry.name[c] >= 'A' && entry.name[c] <= 'Z' ? entry.name[c] + 32 : entry.name[c]);
    if (!std::strncmp(low, "cloth", 5)) return true;
    for (const char* part : {"cape", "robe", "flap", "skirt", "sleeve", "cloak", "tabard"})
        if (std::strstr(low, part)) return true;
    return false;
}
struct State {
    k::ActorSolverState actor{};
    bool valid = false;
    uint64_t frame = 0, signature = 0;
    double seconds = 0;
    float written[k::MaxWritePlans][4]{};
    float front355 = 0, frontSide355 = 0;
    bool frontKnown355 = false; // The front panel's smoothed swing
    uint32_t resets = 0;
};
struct Report {
    const char* solver = "refused";
    const char* reset = "none";
    unsigned colliders = 0, substeps = 0, writers = 0, projections = 0;
    bool duplicate = false;
    double elapsed = 0;
    float actor_delta = 0, anchor_delta = 0;
};
inline void reset(State& s) {
    const uint32_t n = s.resets;
    s = {};
    s.resets = n + 1;
}
inline k::Vec3 vec(V v) {
    return {float(v.x), float(v.y), float(v.z)};
}
inline uint64_t hash_bytes(uint64_t h, const void* p, size_t size) {
    const auto* b = static_cast<const unsigned char*>(p);
    for (size_t i = 0; i < size; ++i) {
        h ^= b[i];
        h *= 1099511628211ull;
    }
    return h;
}
inline bool snapshot(const Map& map, const Profile& prof, PartTRS* next, const T& gob, double scale,
                     k::RuntimeSnapshot& out, uint64_t& signature) {
    if (map.count != int(prof.count) || map.count < 1 || map.count > max_nodes || !finite(gob.p) ||
        !std::isfinite(scale) || scale < .1 || scale > 10)
        return false;
    out = {};
    out.count = prof.count;
    out.gobPosition = vec(gob.p);
    out.gobScale = float(scale);
    float q[4];
    to_quat(gob, q);
    out.gobRotation = {q[3], q[0], q[1], q[2]};
    signature = hash_bytes(1469598103934665603ull, &out.gobPosition, sizeof(out.gobPosition));
    signature = hash_bytes(signature, &out.gobRotation, sizeof(out.gobRotation));
    signature = hash_bytes(signature, &out.gobScale, sizeof(out.gobScale));
    for (unsigned i = 0; i < prof.count; ++i) {
        const auto& p = prof.nodes[i];
        auto& n = out.nodes[i];
        if ((i && _stricmp(map.entries[i].name, p.name)) || map.entries[i].parent != p.parent || p.parent >= int(i))
            return false;
        // The cloth's actual shipped lengths and local axes are authoritative. Never graft native-simulated rotations
        // or JA retarget offsets onto it.
        if (cloth_key(prof, p.key)) {
            std::memcpy(next[i].p, p.p, sizeof(p.p));
            std::memcpy(next[i].q, p.q, sizeof(p.q));
            next[i].scale = 1;
        }
        const auto& local = next[i];
        double norm = 0;
        for (float v : local.q) {
            if (!std::isfinite(v)) return false;
            norm += double(v) * v;
        }
        if (std::fabs(norm - 1) > .01 || !std::isfinite(local.scale) || std::fabs(local.scale - 1) > .001) return false;
        for (float v : local.p)
            if (!std::isfinite(v)) return false;
        // Synthetic tokens: no kernel routine dereferences these addresses.
        n.pointer = 0x1000u + i * 0x100u;
        n.parentIndex = p.parent;
        n.prefix.nodeKey = p.key;
        std::memcpy(n.prefix.position, local.p, sizeof(local.p));
        std::memcpy(n.prefix.rotationWxyz, local.q, sizeof(local.q));
        n.prefix.scale = local.scale;
        const k::Vec3 pp = p.parent < 0 ? out.gobPosition : out.nodes[p.parent].worldPosition;
        const k::Quat pq = p.parent < 0 ? out.gobRotation : out.nodes[p.parent].worldRotation;
        const float ps = p.parent < 0 ? out.gobScale : out.nodes[p.parent].worldScale;
        n.worldPosition = k::Add(pp, k::Rotate(pq, k::Scale({local.p[0], local.p[1], local.p[2]}, ps)));
        n.worldRotation = k::Multiply(pq, k::QuaternionFromArray(local.q));
        n.worldScale = ps;
        if (!k::Normalize(n.worldRotation) || !k::IsFinite(n.worldPosition)) return false;
        signature = hash_bytes(signature, &local, sizeof(local));
    }
    return true;
}
// The local rotation of the front panel's bone. Swing = most of the forward pitch of the leading leg, smoothed over
// 0.09 s.
inline bool front355(const Profile& prof, const k::RuntimeSnapshot& snap, const k::ChainFrame& chain, State& state,
                     double elapsed, float (&out)[4]) {
    const int bone = chain.nodeIndices[0], tip = chain.nodeIndices[1];
    if (bone <= 0 || tip <= 0) return false;
    int hip[2]{-1, -1}, knee[2]{-1, -1};
    for (unsigned i = 0; i < prof.count; ++i) {
        const char* n = prof.nodes[i].name;
        if (!_stricmp(n, "rthigh_g"))
            hip[0] = int(i);
        else if (!_stricmp(n, "lthigh_g"))
            hip[1] = int(i);
        else if (!_stricmp(n, "rshin_g"))
            knee[0] = int(i);
        else if (!_stricmp(n, "lshin_g"))
            knee[1] = int(i);
    }
    if (hip[0] < 0 || hip[1] < 0 || knee[0] < 0 || knee[1] < 0) return false;
    const k::Vec3 ahead = k::Rotate(snap.gobRotation, {0, 1, 0}), right = k::Rotate(snap.gobRotation, {1, 0, 0}),
                  up = k::Rotate(snap.gobRotation, {0, 0, 1});
    const auto dot = [](const k::Vec3& a, const k::Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
    float pitch[2]{}, side = 0;
    for (int i = 0; i < 2; ++i) {
        k::Vec3 leg = k::Subtract(snap.nodes[knee[i]].worldPosition, snap.nodes[hip[i]].worldPosition);
        if (!k::Normalize(leg)) return false;
        pitch[i] = std::atan2(dot(leg, ahead), (std::max)(.05f, -dot(leg, up)));
        side += .5f * dot(leg, right);
    }
    const float lead = (std::max)(pitch[0], pitch[1]), want = std::clamp(.10f + .62f * lead, -.05f, 1.15f),
                wantSide = std::clamp(.6f * side, -.30f, .30f);
    if (!state.frontKnown355) {
        state.front355 = want;
        state.frontSide355 = wantSide;
        state.frontKnown355 = true;
    } else {
        const float t = 1.f - std::exp(-float((std::min)(elapsed, .1)) / .09f);
        state.front355 += (want - state.front355) * t;
        state.frontSide355 += (wantSide - state.frontSide355) * t;
    }
    k::Vec3 aim = k::Add(k::Add(k::Scale(up, -std::cos(state.front355)), k::Scale(ahead, std::sin(state.front355))),
                         k::Scale(right, std::sin(state.frontSide355)));
    if (!k::Normalize(aim)) return false;
    const int parent = snap.nodes[bone].parentIndex;
    if (parent < 0) return false;
    const auto& b = prof.nodes[bone];
    const auto& t = prof.nodes[tip];
    const k::Quat rest = k::Multiply(snap.nodes[parent].worldRotation, k::QuaternionFromArray(b.q));
    k::Vec3 from = k::Rotate(rest, {t.p[0], t.p[1], t.p[2]});
    if (!k::Normalize(from)) return false;
    k::Quat world = k::Multiply(k::QuaternionFromTo(from, aim), rest);
    k::Quat local = k::Multiply(k::Conjugate(snap.nodes[parent].worldRotation), world);
    if (!k::Normalize(local) || !k::IsFinite(local)) return false;
    out[0] = local.w;
    out[1] = local.x;
    out[2] = local.y;
    out[3] = local.z;
    return true;
}
inline bool apply(const Map& map, const Profile& prof, PartTRS* next, State& pending, const T& gob, double scale,
                  uint64_t frame, double now, Report& report, bool freeze = false) {
    k::RuntimeSnapshot snap{};
    uint64_t signature = 0;
    if (!std::isfinite(now) || !snapshot(map, prof, next, gob, scale, snap, signature)) {
        report.reset = "invalid_pose";
        return false;
    }
    k::BuildRobeCollisionFrame(snap);
    report.colliders = k::robeCollision.bodyCount;
    // All nine capsules must be built from this exact final-pose snapshot.
    if (report.colliders != 9 || (prof.full && (k::robeCollision.leftCount != 3 || k::robeCollision.rightCount != 3))) {
        report.reset = "missing_colliders";
        return false;
    }
    const unsigned first = first_chain(prof), expected_writers = prof.full ? 9u : 6u;
    report.colliders += prof.full ? k::robeCollision.leftCount + k::robeCollision.rightCount : 0;
    report.writers = expected_writers;
    k::ChainFrame frames[k::ChainCount]{};
    for (unsigned c = first; c < k::ChainCount; ++c)
        if (!k::ResolveProfiledChainFrame(snap, k::ChainDefinitions[c], frames[c])) {
            report.reset = "chain_identity";
            return false;
        }
    const bool duplicate = pending.valid && pending.frame == frame;
    if ((duplicate || freeze) && pending.valid && pending.signature == signature) {
        unsigned w = 0;
        for (unsigned c = first; c < k::ChainCount; ++c)
            for (unsigned j = 0; j + 1 < k::ChainDefinitions[c].nodeCount; ++j)
                std::memcpy(next[frames[c].nodeIndices[j]].q, pending.written[w++], 4 * sizeof(float));
        report.solver = freeze ? "pbd120_paused" : "pbd120_final_pose";
        report.duplicate = duplicate;
        if (freeze && !duplicate) {
            pending.seconds = now;
            pending.frame = frame;
        }
        return true;
    }
    const State committed = pending;
    bool initialize = !pending.valid;
    double elapsed = (initialize || freeze) ? 0 : now - pending.seconds;
    report.elapsed = elapsed;
    if (initialize) report.reset = "takeover";
    if (!initialize && (elapsed < 0 || elapsed > k::SolverMaximumDt)) {
        reset(pending);
        initialize = true;
        elapsed = 0;
        report.reset = "time_gap";
    }
    if (!initialize) {
        if (!k::CarryParticlesWithActor(pending.actor, snap, report.actor_delta)) {
            reset(pending);
            initialize = true;
            elapsed = 0;
            report.reset = "teleport";
        }
    }
    for (unsigned c = first; c < k::ChainCount && !initialize; ++c) {
        k::ChainValidationDiagnostic d{};
        const auto& chain = pending.actor.chains[c];
        const float delta = k::Length(k::Subtract(frames[c].sampledPositions[0], chain.lastAnchor));
        report.anchor_delta = (std::max)(report.anchor_delta, delta);
        if (final_robe_pose && std::isfinite(delta) && delta > k::SolverTeleportDistance * snap.gobScale) {
            reset(pending);
            initialize = true;
            elapsed = 0;
            report.reset = "anchor_discontinuity";
        } else if (!k::ValidateChainState(snap, k::ChainDefinitions[c], frames[c], chain, d)) {
            reset(pending);
            initialize = true;
            elapsed = 0;
            report.reset = "chain_change";
        }
    }
    if (initialize) {
        for (unsigned c = first; c < k::ChainCount; ++c)
            if (!k::InitializeChain(snap, k::ChainDefinitions[c], frames[c], pending.actor.chains[c])) {
                report.reset = "initialization_refused";
                return false;
            }
        k::LockActorTransform(pending.actor, snap);
    }
    // At most one integration per actor and bridge frame. Repeated skin draws with changed locals reproject a scratch
    // copy, never advance cached time.
    if (!duplicate) pending.actor.accumulator += float((std::min)(elapsed, double(k::SolverAcceptedDt)));
    int steps = duplicate ? 0 : int(pending.actor.accumulator / k::SolverFixedStep);
    if (steps > k::SolverMaximumSubsteps) {
        steps = k::SolverMaximumSubsteps;
        pending.actor.accumulator = 0;
    } else
        pending.actor.accumulator -= steps * k::SolverFixedStep;
    unsigned collisions = 0;
    for (unsigned c = first; c < k::ChainCount; ++c) {
        k::SimulationDiagnostic d{};
        if (!k::RobeSimulateChain(snap, k::ChainDefinitions[c], frames[c], steps, pending.actor.chains[c], collisions,
                                  d)) {
            report.reset = d.reason ? d.reason : "simulation_refused";
            return false;
        }
    }
    report.projections = collisions;
    k::WritePlan plans[k::MaxWritePlans]{};
    unsigned count = 0;
    for (unsigned c = first; c < k::ChainCount; ++c)
        if (!k::AppendChainWritePlans(snap, k::ChainDefinitions[c], frames[c], pending.actor.chains[c], plans, count)) {
            report.reset = "write_plan_refused";
            return false;
        }
    if (count != expected_writers) {
        report.reset = "writer_count";
        return false;
    }
    for (unsigned i = 0; i < count; ++i) {
        const auto token =
            reinterpret_cast<uintptr_t>(plans[i].destination) - offsetof(k::RuntimeNodePrefix, rotationWxyz);
        if (token < 0x1000 || (token - 0x1000) % 0x100) {
            report.reset = "writer_token";
            return false;
        }
        const unsigned j = unsigned((token - 0x1000) / 0x100);
        if (j >= prof.count || !cloth_key(prof, prof.nodes[j].key) ||
            !std::isfinite(k::QuaternionNorm(plans[i].quaternionWxyz)) ||
            std::fabs(k::QuaternionNorm(plans[i].quaternionWxyz) - 1) > .01) {
            report.reset = "writer_guard";
            return false;
        }
        for (unsigned before = 0; before < i; ++before)
            if (plans[before].destination == plans[i].destination) {
                report.reset = "duplicate_writer";
                return false;
            }
        std::memcpy(next[j].q, plans[i].quaternionWxyz, 4 * sizeof(float));
        std::memcpy(pending.written[i], plans[i].quaternionWxyz, 4 * sizeof(float));
    }
    if (prof.full && first == 0) { // Plan 0 is the front panel's bone
        float q[4]{};
        if (front355(prof, snap, frames[0], pending, elapsed, q)) {
            std::memcpy(next[frames[0].nodeIndices[0]].q, q, sizeof(q));
            std::memcpy(pending.written[0], q, sizeof(q));
        }
    }
    pending.valid = true;
    pending.seconds = now;
    pending.frame = frame;
    pending.signature = signature;
    report.solver = "pbd120_final_pose";
    report.substeps = unsigned(steps);
    report.duplicate = duplicate;
    if (duplicate) pending = committed;
    return true;
}
}
