#pragma once
// Reuses the proven solver pieces of pose_runtime_v004.h (Cache::build/identity/apply/restore, retarget, Lease) with
// validate_npc instead of the player rules. Slot 0 (the player) is untouched: this file adds state, it changes none.
// Rule R: the Gob pointer comes from the runtime's re-resolve each frame; drop forgets every handle WITHOUT
// dereferencing (AREA/LOAD/DESTROYED); restore only writes through Cache::restore, which itself re-checks the node
// identity before writing.
#include "pose_runtime_v004.h"
#include "npc_pose_core_ENEMY01_v002.h"
#include "sionboss13q_policy_v002.h"
namespace kja_npc_pose {
struct Slot;
inline void (*saber_release)(Slot*) = nullptr;
inline void (*hunter_prepare)(Slot&, const kja_pose::T&, kja_pose::Cache::FinalLayer&, void*&) = nullptr;
inline float (*crush_mix)(Slot&) = nullptr;
inline void (*crush_committed)(Slot&, float) = nullptr;
// A JA hitch after a Force cast aged the heartbeat past KJA_STALE_MS for one frame (LIVEDROP #3), the runtime's render
// released the lease for that frame ("K2 animation shows") and Slot::owner passed the default handback=true, arming
// Lease::epoch_due. JA stamps every NPC block with the grant's fixed owner_epoch (validate_npc pins it), so a newer
// epoch can never arrive while the grant lives: every later block was Reject::epoch, prepare stayed packet_rejected and
// K2's native idle/walk clip drew on the JA-driven body until release (the player path got the same fix in M1FIX B1).
// For an NPC slot a lease loss is always a K2-local visual release: real authority changes are a release or a new
// grant, which always bump owner_epoch (kja_npc::next_epoch), and validate_npc already refuses any other epoch; the qpc
// barrier still refuses blocks published before the re-own. Rollback: [kja] npc_pose_stale_resume=0.
inline bool stale_resume = true;
struct Slot {
    kja_sabervfx_pose::Sample saber_sample{};
    float blend = 1.f;
    bool dlgpose13s_live = false;
    unsigned dlgpose13s_weapon = 0;
    uint32_t sion13q_route = ~0u, sion13q_lines = 0; // change-only actual visible-body route proof
    bool held_dead = false;
    float held_swing[2]{}, held_height = 0; // Replaceable ragdoll presentation seam
    kja_pose::BlasterMask arms{};
    bool arms_on = false;
    kja_pose::Lease lease{};
    kja_pose::Cache cache{};
    kja_pose_block_v2 packet{}, last_packet{};
    kja_npc_status status{}, last_status{};
    bool have_last = false, ready = false;
    uintptr_t scene = 0, gob = 0;
    uint32_t render_frame = 0xffffffffu, solved_frame = 0xffffffffu;
    uint64_t writes = 0, rejects = 0, reposed = 0, builds = 0;
    Reject rejection = Reject::owner;
    const char* state = "idle";
    // Forget the Gob tree without touching it (no large temporaries: the Cache is ~50 KB).
    void drop() {
        kja_cloth13s::reset(cache.cloth13s_state);
        dlgpose13s_live = false;
        cache.dlgpose13s_resume = -1.;
        held_dead = false;
        held_height = 0;
        held_swing[0] = held_swing[1] = 0;
        cache.formstance.reset();
        saber_sample = {};
        if (saber_release) saber_release(this);
        blend = 1.f;
        arms = {};
        arms_on = false;
        cache.map = nullptr;
        cache.gob = cache.root = cache.model = 0;
        cache.generation = 0;
        for (auto& n : cache.h) {
            n.part = 0;
            n.touched = false;
            n.has_previous = false;
        }
        ready = false;
        have_last = false;
        scene = gob = 0;
        solved_frame = render_frame = 0xffffffffu;
        state = "dropped";
    }
    void owner(bool on, uint64_t now) {
        lease.ownership(on, now, !stale_resume);
        if (!lease.owned) {
            kja_cloth13s::reset(cache.cloth13s_state);
            dlgpose13s_live = false;
            cache.dlgpose13s_resume = -1.;
            cache.formstance.reset();
            saber_sample = {};
            if (saber_release) saber_release(this);
            ready = false;
            have_last = false;
        }
    }
    // st = this JA frame's status record (the caller paired it with the slot by frame). Hold = K2 paused/GUI: reuse the
    // last good pair without the 250 ms clock rule (JA's world is paused too).
    bool prepare(const kja_pose_block_v2& p, const kja_npc_status& st, const kja_npc_grant& g, bool hold, uint64_t now,
                 uint64_t freq) {
        ready = false;
        dlgpose13s_weapon = g.right.weapon_class;
        if (!lease.owned) {
            state = "not_owned";
            return false;
        }
        if (hold && have_last) {
            rejection =
                validate_npc(last_packet, last_status, g, now, freq, kja_pose::schema_id,
                             kja_pose::form01_expected(last_packet.source_asset_crc), kja_pose::source_count, true);
            if (rejection != Reject::ok) {
                have_last = false;
                ++rejects;
                state = "hold_identity_rejected";
                return false;
            }
            packet = last_packet;
            status = last_status;
            ready = true;
            state = "hold";
            return true;
        }
        rejection = validate_npc(p, st, g, now, freq, kja_pose::schema_id,
                                 kja_pose::form01_expected(p.source_asset_crc), kja_pose::source_count);
        if (rejection == Reject::ok) rejection = lease.accept(p);
        if (rejection == Reject::ok) {
            if (have_last && last_packet.ownership_epoch != p.ownership_epoch) {
                cache.history = {};
                for (auto& n : cache.h) n.has_previous = false;
            }
            packet = last_packet = p;
            status = last_status = st;
            have_last = true;
            ready = true;
            state = "paired";
            return true;
        }
        // Transient (frame skew, one torn read): keep the last good pair while it is still within 250 ms.
        if (have_last && validate_npc(last_packet, last_status, g, now, freq, kja_pose::schema_id,
                                      kja_pose::form01_expected(last_packet.source_asset_crc),
                                      kja_pose::source_count) == Reject::ok) {
            packet = last_packet;
            status = last_status;
            ready = true;
            state = "paired_cached";
            return true;
        }
        ++rejects;
        state = "packet_rejected";
        return false;
    }
    // The NPC status echoes the host's actor generation. The pose packet counts incarnations of the renderer's
    // skeleton. Their numerical values are independent.
    bool rendered_actor(const kja_npc_grant& grant) const {
        return ready && gob && cache.gob == gob && cache.generation == packet.entity_generation &&
               packet.k2_object_id == grant.object_id && status.object_id == grant.object_id &&
               status.generation == grant.generation && packet.ownership_epoch == grant.owner_epoch &&
               status.owner_epoch == grant.owner_epoch && packet.frame == status.frame && packet.qpc == status.qpc;
    }
    void arm(uintptr_t s, uintptr_t g, uint32_t f) {
        scene = s;
        gob = g;
        render_frame = f;
        if (!s || !g) ready = false;
    }
    // Writes the JA pose into this slot's Gob. Returns nullptr on success, else a state string (no write happened or
    // the cache restored itself). gob_yaw: the Gob root yaw the runtime wrote (JA yaw + offset).
    const char* skin(uintptr_t g, uint64_t& reposed_total) {
        using namespace kja_pose;
        saber_sample = {};
        if (!ready || !g || g != gob) return "not_ready";
        if (field<uintptr_t>(0xa20020, 0) != scene || field<uintptr_t>(g, 0x94) != scene) {
            state = "scene_mismatch";
            return state;
        }
        if (cache.gob != g || cache.generation != packet.entity_generation || !cache.identity()) {
            cache.restore();
            ++builds;
            solved_frame = 0xffffffffu;
            if (!cache.build(g, packet.entity_generation)) {
                cache.map = nullptr;
                ready = false;
                state = "unsupported_or_incomplete_model";
                return state;
            }
        }
        const float scale = field<float>(g, 0x1e0);
        if (!std::isfinite(scale) || std::abs(scale - 1.f) > .001f) {
            ready = false;
            state = "unsupported_gob_scale";
            return state;
        }
        float q[4];
        kja_vec3 pos{};
        if (!copy_read(g + 0xb0, q, sizeof(q)) || !copy_read(g + 0xa4, &pos, sizeof(pos))) {
            state = "unreadable_gob";
            return state;
        }
        double norm = 0;
        for (float v : q) norm += double(v) * v;
        if (!std::isfinite(norm) || std::abs(norm - 1) > .02) {
            state = "gob_quat";
            return state;
        }
        T gt = quaternion(q[1], q[2], q[3], q[0]);
        gt.p = {pos.x, pos.y, pos.z};
        if (!finite(gt.p)) {
            state = "gob_pos";
            return state;
        }
        kja_vec3 supported{packet.feet_k2[0], packet.feet_k2[1], packet.feet_k2[2]};
        kja_groundclip13q::clamp(packet.k2_object_id, supported, "skin_feet_frame");
        T feet = yaw(packet.body_yaw_k2);
        feet.p = {supported.x, supported.y, supported.z};
        T correction = mul(mul(inverse(gt), feet), yaw(-pi / 2));
        if (held_dead) {
            T pivot = quaternion(0, 0, 0, 1);
            pivot.p = {0, 0, held_height};
            T back = pivot;
            back.p.z = -held_height;
            const T lean = mul(axis_angle(V{0, 1, 0}, held_swing[0]), axis_angle(V{1, 0, 0}, -held_swing[1]));
            correction = mul(correction, mul(pivot, mul(lean, back)));
        }
        if (solved_frame != render_frame) {
            // The girdle is attached before the arm IK here too, under the player's [kja] rigid_girdle switch
            // (npc_rig_policy, copied in Runtime::configure). A bound profile adds kap/posture/scale-aware offsets and,
            // with npc_floor=1, the feet-frame ground plane z=0 (the K2 creature root K2 snaps to the walkmesh).
            Extras wx{};
            Extras* wxp = nullptr;
            static const double npc_floor = 0;
            const double* floor = nullptr;
            if (cache.wk.prof) {
                kja_wookiee::Inputs in{};
                in.legs_anim = packet.legs_anim;
                in.torso_anim = packet.torso_anim;
                in.npc = true;
                in.dt = cache.wk.last_qpc && packet.qpc > cache.wk.last_qpc
                            ? double(packet.qpc - cache.wk.last_qpc) / double(kja::frequency())
                            : 0;
                in.reset = !cache.wk.last_qpc;
                cache.wk.last_qpc = packet.qpc;
                kja_wookiee::prepare(cache.wk, *cache.map, packet,
                                     kja_appear::pack.gla_bound ? kja_appear::pack.gla_source : nullptr, in, wx);
                wxp = &wx;
                if (cache.wk.prof->npc_floor) floor = &npc_floor;
            }
            if (!retarget(*cache.map, packet, yaw(pi / 2), correction, cache.history, cache.result,
                          (kja_appear::active() ? kja_appear::contacts_for_map(*cache.map) : contacts_for(*cache.map)),
                          floor, npc_rig_policy.rigid_girdle ? cache.girdle : nullptr, kja_arms02::npc(*cache.map),
                          wxp)) {
                state = "retarget_failed";
                return state;
            } // arms02_rebase=2
            if (wxp) kja_wookiee::after(cache.wk, wx);
            // NPCs did not, so JA's male-humanoid joint offsets stretched the S_Female02 fingers and moved the head.
            // Same default policy as the player: rotation-only fingers, rigid head. npc_rig_policy (was RigPolicy
            // pol{}) so rigid_fingers/rigid_head/rigid_girdle=0 reach NPC bodies as well.
            {
                const RigPolicy& pol = npc_rig_policy;
                constrain_throwanim(*cache.map, cache.result, cache.finger, pol.rigid_head ? cache.head : -1, pol);
            }
            if (cache.wk.prof) kja_wookiee::grip(cache.wk, *cache.map, cache.result); // WOOKIEE01 grip curl bias
            {
                kja_formstance::Frame stance{};
                stance.now = double(kja::now()) / double(kja::frequency());
                if (kja_formstance::npc_sample) kja_formstance::npc_sample(packet, stance);
                stance.allowed =
                    stance.allowed && !held_dead && blend >= 1.f && (!crush_mix || crush_mix(*this) <= 0.f);
                kja_formstance::run(cache.formstance, *cache.map, cache.result, correction, stance, "npc",
                                    kja_appear::active() ? kja_appear::contacts_for_map(*cache.map)
                                                         : contacts_for(*cache.map));
            }
            kja_unarmed355::run(cache.unarmed355, *cache.map, cache.result, correction, packet.torso_anim,
                                packet.torso_time_s, double(kja::now()) / double(kja::frequency()), packet.k2_object_id,
                                !held_dead && blend >= 1.f && (!crush_mix || crush_mix(*this) <= 0.f));
            if (!held_dead)
                kja_sabergrip::npc(*cache.map, packet, cache.result,
                                   cache.wk.prof != nullptr); // As slot 0, before the hook pin
            solved_frame = render_frame;
            if (cache.rhand >= 0)
                for (int hook : {cache.saber_hook, cache.deflect_hook})
                    if (hook >= 0) {
                        const int parent = cache.map->entries[hook].parent;
                        const T m = cache.result.model[cache.rhand];
                        cache.result.model[hook] = m;
                        cache.result.local[hook] = parent < 0 ? m : mul(inverse(cache.result.model[parent]), m);
                    }
        }
        const float crush_weight = crush_mix ? crush_mix(*this) : 0.f;
        const float duel_share =
            crush_weight <= 0.f && kja_duelfx02_pose::weight ? kja_duelfx02_pose::weight(g, render_frame) : 0.f;
        Cache::FinalLayer final_layer = nullptr;
        void* final_context = nullptr;
        if (hunter_prepare) hunter_prepare(*this, gt, final_layer, final_context);
        if (const char* error =
                cache.apply(reposed_total, blend, (crush_weight <= 0.f && arms_on && blend >= 1.f) ? &arms : nullptr,
                            0.f, 0.f, nullptr, render_frame, builds + 1, crush_weight, 0.f, nullptr, nullptr, 0.f, 0u,
                            duel_share, false, final_layer, final_context)) {
            cache.restore();
            ready = false;
            state = error;
            return state;
        }
        if (duel_share > 0.f && kja_duelfx02_pose::applied) kja_duelfx02_pose::applied(g, render_frame, duel_share);
        if (blend >= .999f && crush_weight <= 0)
            kja_sabervfx_pose::capture_into(saber_sample, *cache.map, packet,
                                            cache.duelfx_composed_valid ? cache.duelfx_composed : cache.result, gt);
        if (kja_sion13q::saber(packet.k2_object_id) && cache.map && cache.map->name &&
            !_stricmp(cache.map->name, "n_darthsion")) {
            const uint32_t key =
                status.flags & (KJA_NPC_S_ATTACKING | KJA_NPC_S_BLOCKING | KJA_NPC_S_KICKING | KJA_NPC_S_FORCE_ANIM);
            if (key != sion13q_route && sion13q_lines < 64 && kja_sion13q::diag) {
                ++sion13q_lines;
                kja_sion13q::diag(
                    "SIONBOSS13Q saber_route id=%08x epoch=%u generation=%u legs=%d torso=%d move=%d flags=0x%x written=1 blend=%.3f map=n_darthsion binding=WOOKIEE01_sion forms=idle_only",
                    packet.k2_object_id, packet.ownership_epoch, packet.entity_generation, packet.legs_anim,
                    packet.torso_anim, status.saber_move, key, double(blend));
            }
            sion13q_route = key;
        }
        if (kja_dlgpose13s::enabled && !dlgpose13s_live) {
            dlgpose13s_live = true;
            if (kja_dlgpose13s::restored) kja_dlgpose13s::restored(packet.k2_object_id, dlgpose13s_weapon);
        }
        ++writes;
        if (crush_committed) crush_committed(*this, crush_weight);
        state = "written";
        return nullptr;
    }
    void restore() {
        saber_sample = {};
        if (saber_release) saber_release(this);
        cache.restore();
        ready = false;
    }
};
// Eligibility rule 8: does the creature's Gob carry a known map? Read-only traversal (Cache::build reads only).
inline bool map_supported(uintptr_t gob, kja_pose::Cache& probe) {
    __try {
        return gob && probe.build(gob, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
} // namespace kja_npc_pose
