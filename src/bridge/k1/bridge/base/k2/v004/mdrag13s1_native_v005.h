// Corpse-only render ownership, independent of the seven live NPC slots. Included at global scope after
// enemy_runtime_ENEMY01_v002.h and DISM04.
#pragma once
#include "mdrag13s1_policy_v001.h"
#include "mdrag13s1_wire_v004.h"
#include <memory>
#include <vector>
namespace kja_mdrag13s1_native {
using namespace mdrag13s1;
using kja_vfx_native::at;
inline Mapping mapping;
inline Host host;
inline Peer peer;
inline DWORD thread = 0;
inline void (*diag)(const char*, ...) = nullptr;
inline uint32_t serial = 0;
inline uint64_t lastPublish = 0;
inline bool drawing = false;
inline unsigned refusalLines = 0, channelLines = 0;

enum class Channel { Unknown, MappingUnavailable, ReadBusy, NoWriter, Stale, Ready };
inline Channel lastChannel = Channel::Unknown;
inline Channel sample_peer() {
    Peer sample{};
    if (!mapping.open(true)) return Channel::MappingUnavailable;
    if (!read(mapping.data->peer, sample)) return Channel::ReadBusy;
    if (!sample.session || !sample.qpc) return Channel::NoWriter;
    if (!fresh(sample.qpc, now(), frequency())) return Channel::Stale;
    peer = sample;
    return Channel::Ready;
}
inline void report_channel(Channel channel) {
    if (channel == lastChannel) return;
    lastChannel = channel;
    const char* names[] = {"unknown", "mapping_unavailable", "read_busy", "no_writer_seen", "writer_stale", "ready"};
    if (diag && channelLines < 16) {
        ++channelLines;
        diag("MDRAG13S1 channel status=%s producer=%08x", names[unsigned(channel)],
             channel == Channel::Ready ? peer.session : 0u);
    }
}
inline bool peer_ready() {
    const auto channel = sample_peer();
    report_channel(channel);
    return channel == Channel::Ready;
}
struct Record {
    Seed seed{};
    Result result{};
    kja_dism4::Track track{};
    const kja_pose::Map* map = nullptr;
    int point[Points]{};
    std::vector<uintptr_t> parts;
    std::vector<kja_pose::T> initial;
    std::vector<kja_pose::PartTRS> saved, written;
    std::vector<bool> touched;
    bool ready = false;
    uint64_t born = 0, resultQpc = 0;
    uint32_t logged = 0, producer = 0;
    // Only MDRAG seeds set these. K2's legacy caller uses Track's own policy.
    uintptr_t serverIdentity = 0;
    uintptr_t corpseActor364 = 0; // Legacy corpse tracks may outlive their server object.
    uint32_t player = 0;
};
inline std::unique_ptr<Record> records[Bodies];
inline V cv(kja_pose::V p) {
    return {float(p.x), float(p.y), float(p.z)};
}
inline kja_pose::V pv(V p) {
    return {p.x, p.y, p.z};
}
inline kja_pose::T world(uintptr_t g) {
    const auto p = at<kja_vec3>(g, 0xa4);
    const auto* q = reinterpret_cast<const float*>(g + 0xb0);
    auto t = kja_pose::quaternion(q[1], q[2], q[3], q[0]);
    t.p = {p.x, p.y, p.z};
    return t;
}
inline bool current_impl(Record& r) {
    auto& t = r.track;
    kja_dism4::Observation o{};
    const auto c = kja_cb_native::creature(kja_cb_native::server(), r.seed.key.target);
    if (r.corpseActor364 && c && c != r.corpseActor364) return false;
    if (r.serverIdentity) {
        const auto& rt = kja_enemy::runtime;
        if (rt.player != r.player || r.seed.key.target == rt.player ||
            kja_companion_native::member(r.seed.key.target) || kja_tame_native::member(r.seed.key.target))
            return false;
        if (c && c != r.serverIdentity) return false;
        const auto* entity = kja_npc_core::snapshot_entity(rt.combat_context, r.seed.key.target);
        if (entity && entity->generation != r.seed.key.generation) return false;
    }
    if (c) {
        o.server = true;
        o.server_area = at<uint32_t>(c, 0x90);
        o.hp = kja_cb_native::hp(c);
    }
    const auto cc = kja_dism4_native::client_of(r.seed.key.target);
    if (cc) {
        o.client = true;
        o.client_obj = cc;
        if (cc != t.client_obj) return false;
        o.client_area = at<uintptr_t>(cc, 0x20);
        if (r.serverIdentity && c && o.client_area != t.client_area) return false;
        o.gob = kja_dism4_native::gob_of(cc);
        if (o.gob) {
            o.model = at<uintptr_t>(o.gob, 0x84);
            o.root = at<uintptr_t>(o.gob, 0x98);
        }
        o.bag = at<uint32_t>(cc, 0x3f4);
        o.ring = kja_dism4_native::corpse_ring(o.client_area, r.seed.key.target | 0x80000000u);
    }
    kja_dism4::Check check{};
    return kja_dism4::follow(t, o, true, check);
}
inline bool current(Record& r) {
    __try {
        return current_impl(r);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool support(uint32_t area, V p, float& z) {
    const auto& rt = kja_enemy::runtime;
    kja_vert_native::Query q{thread, rt.player, area};
    kja_vert::Surface s{};
    if (!q.project({p.x, p.y, p.z + .25f}, 0, s) || !std::isfinite(s.point.z)) return false;
    z = s.point.z;
    return true;
}
inline void restore_impl(Record& r) {
    if (std::find(r.touched.begin(), r.touched.end(), true) == r.touched.end() || !current(r)) return;
    std::vector<kja_dism4_native::Node> nodes;
    if (!kja_dism4_native::tree(r.track.gob, nodes)) return;
    bool restored = false;
    for (size_t i = 0; i < r.parts.size(); ++i) {
        if (!r.touched[i]) continue;
        bool found = false;
        for (auto& n : nodes)
            if (n.part == r.parts[i] && n.name == kja_dism4::lower(r.map->entries[i].name)) {
                found = true;
                break;
            }
        if (!found) continue;
        auto cur = at<kja_pose::PartTRS>(r.parts[i], 8);
        if (!std::memcmp(&cur, &r.written[i], sizeof cur) && kja_pose::writable(r.parts[i] + 8, sizeof cur)) {
            at<kja_pose::PartTRS>(r.parts[i], 8) = r.saved[i];
            restored = true;
        }
        r.touched[i] = false;
    }
    if (restored) {
        at<unsigned char>(r.track.gob, 0x13) = 1;
        if (kja_enemy::runtime.update_dependents) kja_enemy::runtime.update_dependents(r.track.gob);
    }
}
inline void restore(Record& r) {
    __try {
        restore_impl(r);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
inline void remove(unsigned i, const char* reason, bool restoreBytes) {
    if (!records[i]) return;
    if (restoreBytes) restore(*records[i]);
    if (diag)
        diag("MDRAG13S1 dispose target=%08x serial=%u reason=%s", records[i]->seed.key.target,
             records[i]->seed.key.serial, reason);
    records[i].reset();
    host.slots[i] = {};
}
inline bool sharp_impl(const kja_cb_event& e) {
    if (!kja_mdrag13s1::dismember || e.hand > 1) return false;
    kja_loadout load{};
    if (!kja_enemy_native::loadout(e.attacker, load)) return false;
    const auto& w = e.hand ? load.left : load.right;
    uint32_t flags = 0;
    return w.weapon_class == e.weapon_class && w.object_id != KJA_ITEM_NONE &&
           kja_enemy_native::melee_damage_flags(w, flags) && kja_mdrag13s1::slashing(e.weapon_class, flags);
}
inline bool sharp(const kja_cb_event& e) {
    __try {
        return sharp_impl(e);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
using NativeVictim = kja_mdrag13s1::NativeVictim;
inline bool unowned_scope(const kja_cb_k2& cb, const kja_cb_event& event) {
    const auto& rt = kja_enemy::runtime;
    const auto& in = rt.in;
    if (!kja_mdrag13s1::world || GetCurrentThreadId() != thread || !rt.live() || !rt.frame_ok || !in.pose ||
        in.loading || in.scripted || in.paused || in.gui || !in.focus || !in.action || !in.requested ||
        !kja_appear::active() || !rt.module_ok() || !(cb.flags & KJA_CB_ENABLED) || !cb.area_id ||
        cb.area_id == KJA_ITEM_NONE || cb.player_id != rt.player || rt.area != cb.area_id ||
        event.host_epoch != cb.host_epoch || rt.seat_host02 != cb.host_epoch || event.target == rt.player ||
        rt.owner.find_owning(event.target) >= 0 || kja_companion_native::member(event.target) ||
        kja_tame_native::member(event.target))
        return false;
    const auto* s = kja_npc_core::snapshot_entity(cb, event.target);
    return s && s->generation == event.target_generation && s->hp > 0;
}
inline NativeVictim unowned_impl(const kja_cb_k2& cb, const kja_cb_event& event, bool dead) {
    if (!unowned_scope(cb, event)) return {};
    const auto target = event.target;
    const auto c = kja_enemy_native::creature(target);
    if (!c || at<uint32_t>(c, 0x90) != cb.area_id || (kja_cb_native::hp(c) <= 0) != dead) return {};
    const auto object = kja_vfx_native::vf<uintptr_t(__thiscall*)(uintptr_t)>(c, 0x10)(c);
    if (!object || at<uint32_t>(object, 0xfc) || at<uint32_t>(object, 0x22c) ||
        at<uint32_t>(c, 0x54) != kja_npc_core::DIALOG_NONE)
        return {};
    if (!dead) {
        auto& rt = kja_enemy::runtime;
        kja_enemy_native::Facts facts{};
        if (!kja_enemy_native::facts(target, facts, false) || !rt.scene_actor_allowed02(target, facts) ||
            !kja_enemy_native::is_enemy(target, cb.player_id))
            return {};
        char tag[32]{};
        kja_companion_native::tag(target, tag);
        if (rt.malak_scope(target, facts, false, tag) != kja_malak::Fight::none ||
            rt.k1boss_scope(target, facts, false, tag) != kja_k1boss::Fight::none)
            return {};
    }
    const auto cc = kja_dism4_native::client_of(target);
    if (!cc || cc != kja_enemy_native::client_creature(c) || !at<uintptr_t>(cc, 0x20)) return {};
    const auto gob = kja_dism4_native::gob_of(cc);
    if (!gob) return {};
    return {cb.host_epoch,           cb.area_id, target, event.target_generation, c, cc, gob, at<uintptr_t>(gob, 0x84),
            at<uintptr_t>(gob, 0x98)};
}
inline NativeVictim unowned_victim(const kja_cb_k2& cb, const kja_cb_event& event, bool dead) {
    __try {
        return unowned_impl(cb, event, dead);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
}

// Null means admitted. No-slot capture requires the same native victim before and after a lethal roll.
inline const char* capture_impl(int slot, uint32_t target, uint32_t generation, const NativeVictim* proof = nullptr) {
    auto& rt = kja_enemy::runtime;
    const bool unowned = slot < 0;
    if (unowned && (!proof || !proof->valid())) return "verdict_without_native_identity";
    if (slot >= int(KJA_NPC_SLOTS) || !rt.live() || !rt.frame_ok) return "enemy_runtime_unavailable";
    const auto& in = rt.in;
    if (in.loading || in.scripted || !in.action || !in.requested) return "scene_or_mode";
    const auto epoch = rt.combat_context.host_epoch;
    const auto area = rt.area;
    if (!epoch || epoch != rt.seat_host02 || !area || area == KJA_ITEM_NONE || area != rt.combat_context.area_id ||
        rt.player == KJA_ITEM_NONE || rt.player != rt.combat_context.player_id)
        return "world_key";
    const auto* live = unowned ? nullptr : &rt.slot[slot];
    const auto* owner = unowned ? nullptr : &rt.owner.slot[slot];
    const auto* grant = live ? &live->grant : nullptr;
    if (unowned) {
        if (!in.pose || !kja_appear::active() || proof->epoch != epoch || proof->area != area ||
            proof->target != target || proof->generation != generation || rt.owner.find_owning(target) >= 0)
            return "native_receipt_scope";
    } else if (!kja_npc_core::owning(owner->state) || !generation || owner->object_id != target ||
               grant->object_id != target || owner->generation != generation || grant->generation != generation ||
               grant->owner_epoch != owner->owner_epoch)
        return "live_slot_key";

    if (target == rt.player || (grant && kja_companion::ally(*grant)) || kja_companion_native::member(target) ||
        kja_tame_native::member(target))
        return "player_or_ally";
    if (live && (kja_e09::native_round(*grant) || live->malak_fight != kja_malak::Fight::none))
        return "native_story_or_round";
    const auto server = kja_cb_native::server();
    const auto c = server ? kja_cb_native::creature(server, target) : 0;
    if (!c) return "server_missing_at_release";
    if (c != (unowned ? proof->server : live->identity02) || at<uint32_t>(c, 0x90) != area) return "server_identity";
    if (kja_cb_native::hp(c) > 0) return "native_hp_alive";
    const auto object = kja_vfx_native::vf<uintptr_t(__thiscall*)(uintptr_t)>(c, 0x10)(c);
    if (!object || at<uint32_t>(object, 0xfc) || at<uint32_t>(object, 0x22c)) return "protected_actor";
    if (at<uint32_t>(c, 0x54) != kja_npc_core::DIALOG_NONE) return "dialog_owner";

    const auto cc = kja_dism4_native::client_of(target);
    if (!cc || cc != kja_enemy_native::client_creature(c)) return "client_identity";
    const auto clientArea = at<uintptr_t>(cc, 0x20);
    const auto gob = kja_dism4_native::gob_of(cc);
    if (!clientArea || !gob) return "client_body_unavailable";
    if (unowned && (cc != proof->client || gob != proof->gob || at<uintptr_t>(gob, 0x84) != proof->model ||
                    at<uintptr_t>(gob, 0x98) != proof->root))
        return "native_receipt_body";
    if (live && live->transform_only) return "transform_only";
    const auto* cache = live ? &live->pose.cache : nullptr;
    // A fresh GRANTING slot has never driven a JA pose. Bind the native body read-only using the same authored
    // appearance fingerprint as the offer.
    const bool hasCache = cache && cache->map;
    const bool cold = unowned || (!hasCache && owner->state == KJA_NPC_GRANTING && in.pose && kja_appear::active() &&
                                  !live->appear_stamp.empty());
    if (!hasCache && !cold) return "pose_cache_missing";
    if (hasCache && (cache->map->count < int(Points) || cache->map->count > kja_pose::max_nodes)) return "rig_nodes";
    if (hasCache && (cache->gob != gob || cache->gob != live->gob || !cache->identity())) return "pose_cache_identity";

    for (auto& r : records)
        if (r && r->seed.key.target == target) {
            const auto& key = r->seed.key;
            if (key.host == epoch && key.area == area && key.generation == generation && r->serverIdentity == c &&
                r->track.client_obj == cc && r->track.gob == gob && current(*r))
                return nullptr;
            return "target_record_conflict";
        }
    unsigned chosen = Bodies;
    for (unsigned i = 0; i < Bodies; ++i)
        if (!records[i]) {
            chosen = i;
            break;
        }
    if (chosen == Bodies) return "corpse_capacity";
    if (!peer_ready()) return "peer_unavailable";
    std::unique_ptr<kja_pose::Cache> nativeCache;
    if (cold) {
        if (live && (live->status.flags & KJA_NPC_S_HELD)) return "native_grip_pose";
        nativeCache = std::make_unique<kja_pose::Cache>();
        if (!nativeCache->build(gob, 0)) return "native_rig_unmapped";
        cache = nativeCache.get();
    }
    if (unowned && !cache->appear_exact) return "native_rig_unreviewed";
    if (live && kja_appear::active() && live->appear_stamp != cache->appear_stamp) return "appearance_changed";
    if (!cache->map || cache->map->count < int(Points) || cache->map->count > kja_pose::max_nodes) return "rig_nodes";
    const float scale = at<float>(gob, 0x1e0);
    const auto* q = reinterpret_cast<const float*>(gob + 0xb0);
    const float norm = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    if (!std::isfinite(scale) || std::fabs(scale - 1.f) > .001f || !std::isfinite(norm) || std::fabs(norm - 1.f) > .02f)
        return "gob_transform";

    auto r = std::make_unique<Record>();
    r->map = cache->map;
    const unsigned count = unsigned(r->map->count);
    r->parts.resize(count);
    r->initial.resize(count);
    r->saved.resize(count);
    r->written.resize(count);
    r->touched.resize(count, false);
    const auto gt = world(gob);
    for (unsigned i = 0; i < count; ++i) {
        auto local = at<kja_pose::PartTRS>(cache->h[i].part, 8);
        if (!kja_pose::unit_trs(local) || std::fabs(local.scale - 1.f) > 1e-4f) return "rig_local_transform";
        r->parts[i] = cache->h[i].part;
        r->saved[i] = r->written[i] = local;
        const int p = r->map->entries[i].parent;
        if (p >= int(i) || p < -1) return "rig_hierarchy";
        r->initial[i] = kja_pose::mul(p < 0 ? gt : r->initial[unsigned(p)], kja_pose::from_native(local));
    }
    auto find = [&](const char* n) {
        for (unsigned i = 0; i < count; ++i)
            if (!_stricmp(r->map->entries[i].name, n)) return int(i);
        return -1;
    };
    r->point[0] = find("pelvis_g");
    r->point[1] = find("torsoUpr_g");
    r->point[2] = find("headhook");
    if (r->point[2] < 0) r->point[2] = find("head_g");
    unsigned arms = 0, legs = 0;
    for (unsigned l = 0; l < 4; ++l) {
        const auto& limb = r->map->limbs[l];
        unsigned& used = limb.leg ? legs : arms;
        if (used >= 2) return "rig_landmarks";
        const unsigned a = (limb.leg ? 9u : 3u) + 3 * used++;
        r->point[a] = limb.a;
        r->point[a + 1] = limb.b;
        r->point[a + 2] = limb.e;
    }
    if (arms != 2 || legs != 2) return "rig_landmarks";
    for (unsigned i = 0; i < Points; ++i) {
        if (r->point[i] < 0 || r->point[i] >= int(count)) return "rig_landmarks";
        for (unsigned j = 0; j < i; ++j)
            if (r->point[i] == r->point[j]) return "rig_landmarks";
    }
    if (++serial == 0) ++serial;
    r->seed.key = {epoch, area, target, generation, serial};
    r->seed.active = 1;
    r->born = now();
    r->producer = peer.session;
    r->serverIdentity = c;
    r->player = rt.player;
    r->seed.origin = cv(r->initial[unsigned(r->point[0])].p);
    for (unsigned i = 0; i < Points; ++i) {
        r->seed.p[i] = cv(r->initial[unsigned(r->point[i])].p);
        r->seed.parent[i] = Parents[i];
        r->seed.radius[i] = i < 2 ? .13f : i == 2 ? .12f : .045f;
        if (!finite(r->seed.p[i])) return "seed_invalid";
        if (!support(area, r->seed.p[i], r->seed.floor[i])) return "floor_unavailable";
    }
    if (!valid(r->seed)) return "seed_invalid";
    r->track.area = area;
    r->track.client_obj = cc;
    r->track.client_area = clientArea;
    r->track.gob = gob;
    r->track.model = cache->model;
    r->track.root = cache->root;
    if (!current(*r)) return "corpse_identity";
    records[chosen] = std::move(r); // frame publishes only after native release and scope validation.
    if (diag)
        diag("MDRAG13S1 capture target=%08x generation=%u serial=%u host=%u area=%08x pose=%s authority=KOTOR", target,
             generation, serial, epoch, area,
             unowned ? "native_lethal"
             : cold  ? "native_grant"
                     : "live_cache");
    return nullptr;
}
inline const char* capture_checked(int slot, uint32_t target, uint32_t generation) {
    __try {
        return capture_impl(slot, target, generation);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return "capture_fault";
    }
}
inline bool capture(int slot, uint32_t target, uint32_t generation) {
    if (kja_mdrag13s1::rag01_enabled || !kja_mdrag13s1::world || GetCurrentThreadId() != thread) return false;
    if (slot < 0)
        for (const auto& record : records)
            if (record && record->seed.key.target == target && record->seed.key.generation == generation &&
                current(*record))
                return true;
    const char* reason = capture_checked(slot, target, generation);
    if (!reason) return true;
    if (diag && refusalLines < 64) {
        ++refusalLines;
        diag("MDRAG13S1 capture_refused target=%08x generation=%u slot=%d reason=%s fallback=native", target,
             generation, slot, reason);
    }
    return false;
}
inline void unowned_death(const NativeVictim& proof) {
    if (kja_mdrag13s1::rag01_enabled) return;
    const char* reason = nullptr;
    __try {
        reason = capture_impl(-1, proof.target, proof.generation, &proof);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        reason = "capture_fault";
    }
    if (reason && diag && refusalLines < 64) {
        ++refusalLines;
        diag("MDRAG13S1 capture_refused target=%08x generation=%u slot=-1 reason=%s fallback=native", proof.target,
             proof.generation, reason);
    }
}
inline bool pose_impl(Record& r, uintptr_t gob) {
    using namespace kja_pose;
    const auto& rt = kja_enemy::runtime;
    if (GetCurrentThreadId() != thread || !drawing || !r.ready || !fresh(r.resultQpc, now(), frequency()) ||
        r.producer != peer.session || r.seed.key.host != rt.combat_context.host_epoch || r.seed.key.area != rt.area ||
        rt.owner.find_owning(r.seed.key.target) >= 0 || rt.in.loading || rt.in.scripted || !rt.in.requested ||
        !rt.in.action || r.track.gob != gob || !current(r))
        return false;
    std::vector<kja_dism4_native::Node> nodes;
    if (!kja_dism4_native::tree(gob, nodes)) return false;
    const unsigned count = unsigned(r.map->count);
    // Re-resolve every part through the live tree before the first write.
    for (unsigned i = 0; i < count; ++i) {
        bool found = false;
        for (auto& n : nodes)
            if (n.part == r.parts[i] && n.name == kja_dism4::lower(r.map->entries[i].name)) {
                found = true;
                break;
            }
        if (!found || !writable(r.parts[i] + 8, sizeof(PartTRS))) return false;
    }
    T delta[Points];
    int end[Points] = {1, 2, -1, 4, 5, -1, 7, 8, -1, 10, 11, -1, 13, 14, -1};
    for (unsigned i = 0; i < Points; ++i) {
        const int p = Parents[i];
        if (end[i] >= 0) {
            const unsigned e = unsigned(end[i]);
            delta[i] = aim(pv(sub(r.seed.p[e], r.seed.p[i])), pv(sub(r.result.p[e], r.result.p[i])));
        } else
            delta[i] = p >= 0 ? delta[unsigned(p)] : T{};
    }
    std::vector<T> desired(count);
    std::vector<PartTRS> locals(count);
    const auto gt = world(gob);
    for (unsigned i = 0; i < count; ++i) {
        int physical = -1;
        for (int j = int(i), depth = 0; j >= 0 && depth < int(count) && physical < 0;
             j = r.map->entries[j].parent, ++depth)
            for (unsigned k = 0; k < Points; ++k)
                if (r.point[k] == j) {
                    physical = int(k);
                    break;
                }
        if (physical < 0) physical = 0;
        const unsigned k = unsigned(physical);
        desired[i] = mul(delta[k], r.initial[i]);
        desired[i].p = pv(r.result.p[k]) + rotate(delta[k], r.initial[i].p - pv(r.seed.p[k]));
        const int p = r.map->entries[i].parent;
        locals[i] = native(mul(inverse(p < 0 ? gt : desired[unsigned(p)]), desired[i]));
        if (!unit_trs(locals[i])) return false;
    }
    for (unsigned i = 0; i < count; ++i) {
        const auto cur = at<PartTRS>(r.parts[i], 8);
        if (!r.touched[i] || std::memcmp(&cur, &r.written[i], sizeof cur)) r.saved[i] = cur;
        r.written[i] = locals[i];
        at<PartTRS>(r.parts[i], 8) = locals[i];
        r.touched[i] = true;
    }
    at<unsigned char>(gob, 0x13) = 1;
    if (kja_enemy::runtime.update_dependents) kja_enemy::runtime.update_dependents(gob);
    return true;
}
inline void pose(uintptr_t gob) {
    for (auto& r : records)
        if (r && r->track.gob == gob) {
            __try {
                pose_impl(*r, gob);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                r->ready = false;
            }
            return;
        }
}
inline bool result_ok(const Record& r, const Result& result) {
    if (result.tick < r.result.tick || result.elapsed < r.result.elapsed || (r.result.state == 2 && result.state != 2))
        return false;
    if (!same(r.seed.key, result.key) || (result.state != 1 && result.state != 2) || result.elapsed < 0 ||
        result.elapsed > 2.1f || !std::isfinite(result.elapsed))
        return false;
    for (unsigned i = 0; i < Points; ++i) {
        const auto p = result.p[i];
        if (!finite(p)) return false;
        const V d = sub(p, r.seed.origin);
        if (d.x * d.x + d.y * d.y > Travel * Travel + .002f || p.z < r.seed.floor[i] + r.seed.radius[i] - .005f ||
            p.z > r.seed.p[i].z + .3f)
            return false;
        if (i) {
            const float l = length(sub(r.seed.p[i], r.seed.p[Parents[i]])), n = length(sub(p, result.p[Parents[i]]));
            if (std::fabs(l - n) > .12f) return false;
        }
        if (result.state == 2 && p.z - r.seed.floor[i] > .65f) return false;
    }
    return true;
}
inline void frame(const kja_enemy::FrameIn& in, uint32_t epoch, uint32_t area) {
    if (GetCurrentThreadId() != thread || !kja_mdrag13s1::world) return;
    const bool active =
        !in.loading && !in.scripted && in.requested && in.action && epoch && area && area != KJA_ITEM_NONE;
    const bool changed = epoch != host.epoch || area != host.area;
    const bool running = !in.paused && !in.gui && in.focus;
    drawing = active;
    if (!active || changed)
        for (unsigned i = 0; i < Bodies; ++i) {
            const auto& r = records[i];
            if (r && (!active || r->seed.key.host != epoch || r->seed.key.area != area))
                remove(i, "scope",
                       !in.loading && !in.scripted && r->seed.key.host == epoch && r->seed.key.area == area);
        }
    host.epoch = epoch;
    host.area = area;
    host.mode = active ? (running ? 1u : 2u) : 0u;
    const auto t = now(), f = frequency();
    if (!f || (!changed && active && lastPublish && t - lastPublish < f / 30)) return;
    lastPublish = t;
    const bool have = peer_ready();
    if (!mapping.data) return;
    for (unsigned i = 0; i < Bodies; ++i) {
        auto& r = records[i];
        if (!r) continue;
        if (kja_enemy::runtime.owner.find_owning(r->seed.key.target) >= 0) {
            remove(i, "live_slot_still_held", true);
            continue;
        }
        if (!current(*r)) {
            remove(i, "identity", false);
            continue;
        }
        if (t < r->born || t - r->born > f * 30) {
            remove(i, "lifetime", true);
            continue;
        }
        if (!have) {
            remove(i, "peer_unavailable", true);
            continue;
        }
        if (peer.session != r->producer) {
            remove(i, "JA_restart", true);
            continue;
        }
        const auto& result = peer.slots[i];
        if (same(result.key, r->seed.key) && result.state == 3) {
            remove(i, "JA_no_safe_settle", true);
            continue;
        }
        if (result_ok(*r, result)) {
            r->result = result;
            r->resultQpc = peer.qpc;
            r->ready = true;
            if (result.state != r->logged) {
                r->logged = result.state;
                if (diag)
                    diag("MDRAG13S1 pose target=%08x serial=%u state=%u walkmesh=checked source=JA", r->seed.key.target,
                         r->seed.key.serial, result.state);
            }
        } else if (r->ready) {
            restore(*r);
            r->ready = false;
            r->resultQpc = 0;
        }
        bool ground = true;
        for (unsigned j = 0; j < Points; ++j) {
            float z = 0;
            const auto p = r->ready ? r->result.p[j] : r->seed.p[j];
            if (!support(area, p, z) || std::fabs(z - r->seed.floor[j]) > .5f) {
                ground = false;
                break;
            }
            r->seed.floor[j] = z;
        }
        if (!ground) {
            remove(i, "walkmesh", true);
            continue;
        }
        host.slots[i] = r->seed;
    }
    host.qpc = t;
    write(mapping.data->host, host);
}
inline void configure(const wchar_t* ini, DWORD gameThread, void (*log)(const char*, ...)) {
    thread = gameThread;
    diag = log;
    kja_mdrag13s1::world = GetPrivateProfileIntW(L"kja", L"md13s1_world_ragdolls", 0, ini) != 0;
    kja_mdrag13s1::dismember = GetPrivateProfileIntW(L"kja", L"md13s1_dismemberment", 0, ini) != 0;
    kja_mdrag13s1::unowned_victim = unowned_victim;
    kja_mdrag13s1::unowned_death = unowned_death;
    kja_mdrag13s1::death = capture;
    kja_mdrag13s1::sharp = sharp;
    kja_mdrag13s1::pose_source = pose;
    if (kja_mdrag13s1::world) mapping.open(true);
    if (diag)
        diag(
            "MDRAG13S1 config world=%d dismember=%d bodies=4 points=15 hz=60 iterations=8 max_substeps=4 simulation_ms=2000 travel_m=1.5 default=off",
            int(kja_mdrag13s1::world), int(kja_mdrag13s1::dismember));
}
}
