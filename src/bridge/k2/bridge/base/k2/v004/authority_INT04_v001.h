#pragma once
//  GPL-2.0-only. Derives from authority_MODRT02_v001.h (kept unchanged for its own tests and for module_runtime_MODRT01_v002.h,
//  which includes it); the bridge declares `kja_int04::Authority control;` instead of `kja::Authority control;`. Every member
//  the bridge and the .inl files use is inherited; step() and off() are hidden (non-virtual) by the INT04 versions here.
//
//  Proven root cause (TASK A, live.log 20261006T142811): the DL13 resume fallback (1.5 s, MODRT02 line ~133) handed the
//  player to JA even when JA reported its hull NOT clear at that spot (resume miss 0x90 = yaw 0x80 + not RESUME_SAFE 0x10).
//  JA's own recovery (Unstick/ReleaseFollow) is disabled while kja_handoff_ja::safe() is latched, so the JA player began
//  inside the placeable collision: camera turns, body cannot move ("frozen in JKA" until F10). Every 0x90 fallback froze,
//  no 0x80-only fallback did, and all 17 fallbacks came after the switch to third person (JA restores the legs yaw only in
//  classic mode, so the third-person resume always misses on yaw and waited the full 1.5 s with K2 owning the body).
//
//  INT04 changes (all INI-switchable; the bridge sets `policy` from [kja]):
//   A1 never force a resume over miss bit 0x10 (resume_refuse_unsafe=1). K2 keeps the body; fallback_refused counts it.
//   A2 a yaw-ONLY miss (exactly 0x80: tag, epoch, frame, followed, safe, following, feet, lag all fine) is accepted after
//      policy.yaw_frames consecutive frames (resume_yaw_frames=3) instead of 1.5 s; resume_yaw counts it.
//   A3 unsafe (0x10 while JA follows) for policy.retreat_ms -> retreat_wanted(): the bridge steps the K2 body back
//      (retreat_native_INT04_v001.h) and JA, still following, reports clear from the new spot.
//   C  lease: while the bridge sets `lease` (an INT03/INT04 interaction hold, or a stuck heal) K2 owns the body through the
//      CM01 classic-hold path: owner K2 + PASSTHROUGH, JA FOLLOWING, NO script block, so the JA world never pauses and no
//      LIVEDROP/FPV01 hand-off happens. Release = follow-ack: JA following, RESUME_SAFE, feet on the K2 pose JA echoed
//      (echo ring + resume_lag_m, as the MODRT02 strict path) within 1 cm (z up to the SP floor lift). A following JA whose
//      only miss is the exact pose is accepted after policy.release_fallback_ms; never over 0x10.
//      A real dialogue/GUI/cutscene during the lease escalates to the DL13 script hold exactly as before.
//   D2 a HEAL lease (the bridge sets `heal` while it runs the stuck heal) releases with need_sync: motion.enable sends the
//      TELEPORT that clears JA's pm_time/PMF_TIME_KNOCKBACK/PMF_JUMP_HELD/groundEntityNum/forceJumpZStart, as F10-on does.
//   D3 the exact-pose tolerance of the lease release is the legacy unsafe-timed rule: never with safe_handoff (VERT02 or the
//      MODRT01 ack requirement), as MODRT02's resume fallback.
//   D4 a lease release whose JA has not been FOLLOWING for release_fallback_ms escalates to the DL13 resume (BLOCKED +
//      RESUMING, the K2 camera) instead of waiting forever; release_escalated counts it.
//  The CM01 classic-round release (lease_hold=false) is the MODRT02 code unchanged.
#include "authority_MODRT02_v001.h"

namespace kja_int04 {
constexpr uint32_t miss_unsafe = 0x10u, miss_following = 0x20u, miss_feet = 0x40u, miss_yaw = 0x80u, miss_lag = 0x100u,
                   miss_frame = 0x04u, miss_tag = 0x01u;
struct ResumePolicy {
    bool refuse_unsafe = true;           // [kja] resume_refuse_unsafe (0 = MODRT02 fallback behaviour)
    uint32_t yaw_frames = 3;             // [kja] resume_yaw_frames (0 = off)
    uint32_t retreat_ms = 250;           // [kja] resume_retreat_ms
    uint32_t release_fallback_ms = 1500; // lease release: exact-pose miss tolerated after this long (never 0x10)
};
struct Authority : kja::Authority {
    bool lease = false; // bridge input, set every frame before peer05_step
    bool heal = false;  // bridge input: the lease (or its start) is a stuck heal (D2)
    ResumePolicy policy;
    bool lease_hold = false; // the current classic_hold is an INT04 lease (not a CM01 round)
    bool lease_heal = false; // and a heal: release with a TELEPORT re-sync (D2)
    uint32_t heal_syncs = 0, release_escalated = 0;
    uint32_t yaw_streak = 0, resume_yaw = 0, fallback_refused = 0, leases = 0, lease_releases = 0, release_forced = 0,
             release_miss = 0;
    uint32_t last_release_frames = 0, lease_frame = 0;
    uint64_t release_since = 0, unsafe_since = 0;
    // Plain-mode peer grace; pf57_party / pf57_stale_ms / pf57_window_ms are bridge inputs (VERT02 handoff_step)
    uint32_t pf57_stale_ms = 750, pf57_window_ms = 3000, pf57_party = 0, pf57_player = 0, pf57_graces = 0,
             pf57_held = 0;
    uint64_t pf57_engaged = 0, pf57_switched = 0;
    bool pf57_was = false, pf57_in = false;
    double
        pf57_age = 0,
        pf57_since = -1,
        pf57_party_ms =
            -1; /* sg61_on/_ms/_slow_ms/_window_ms and sg61_slow_at/_slow_frame_ms/_frame_ms are bridge inputs (JR01) */
    bool sg61_on = true, sg61_in = false;
    uint32_t sg61_ms = 800, sg61_slow_ms = 50, sg61_window_ms = 1500, sg61_graces = 0, sg61_held = 0, sg61_lost = 0;
    uint64_t sg61_slow_at = 0;
    double sg61_slow_frame_ms = 0, sg61_frame_ms = 0, sg61_age = 0, sg61_slow_ago = -1,
           sg61_lost_age = 0; /* sp62_on/_ms/_window_ms/_spawn_at/_batch are bridge inputs (JR01) */
    bool sp62_on = true, sp62_ext = false, sp62_end_held = false;
    uint32_t sp62_ms = 2000, sp62_window_ms = 2000, sp62_graces = 0, sp62_batch = 0, sp62_used_batch = 0,
             sp62_cur_batch = 0, sp62_ends = 0, sp62_end_batch = 0;
    uint64_t sp62_spawn_at = 0;
    double sp62_spawn_ago = -1, sp62_max_age = 0, sp62_end_max = 0;
    bool unsafe = false, refused_episode = false, unsafe_frame = false;
    bool lease_now() const { return classic_hold && lease_hold; }
    bool retreat_wanted(uint64_t clock, uint64_t freq) const {
        return unsafe && unsafe_since && kja::age_ms(unsafe_since, clock, freq) >= double(policy.retreat_ms);
    }
    void off() {
        kja::Authority::off();
        lease_hold = false;
        lease_heal = false;
        unsafe = false;
        unsafe_since = 0;
        yaw_streak = 0;
    }
    void accept() {
        resume_wait = false;
        synced = true;
        need_sync = false;
        motion.requested = true;
        motion.waiting = false;
        motion.was_air = false;
    }
    void step(const kja::HostState& h, bool header_ok, const kja_ja_block* j, uint64_t clock, uint64_t freq,
              kja_k2_block& k, kja::Pose& pose) {
        unsafe_frame = false;
        inner(h, header_ok, j, clock, freq, k, pose);
        if (unsafe_frame) {
            if (!unsafe) {
                unsafe = true;
                unsafe_since = clock ? clock : 1;
            }
        } else {
            unsafe = false;
            unsafe_since = 0;
        }
    }

private:
    void inner(const kja::HostState& h, bool header_ok, const kja_ja_block* j, uint64_t clock, uint64_t freq,
               kja_k2_block& k, kja::Pose& pose) {
        using kja::age_ms;
        k.combat_mode = combat_mode;
        k.player_owner = (requested && synced) ? KJA_OWNER_JA : KJA_OWNER_K2;
        k.player_feet_k2 = h.feet;
        k.player_yaw_k2 = h.yaw;
        remember(k.frame, h.feet, h.yaw);
        const bool valid = h.player_valid && kja::finite(h.feet) && std::isfinite(h.yaw);
        uint32_t why = h.scripted_reason;
        if (!why && h.dialogue) why = KJA_SCRIPT_CLIENT_DIALOGUE;
        if (!why && h.cutscene) why = KJA_SCRIPT_CUTSCENE;
        if (!why && !valid) why = KJA_SCRIPT_NO_PLAYER;
        const bool gui = h.gui || h.paused || why != 0;
        k.flags = KJA_K2_RUNNING | (h.foreground ? KJA_K2_FOREGROUND : 0) | (gui ? KJA_K2_GUI_OPEN : 0) |
                  (h.in_combat ? KJA_K2_IN_COMBAT : 0);
        active = false;
        const bool peer =
            header_ok && j && age_ms(j->qpc, clock, freq) <= KJA_STALE_MS && (j->flags & KJA_JA_RUNNING) &&
            !(j->flags & KJA_JA_DEAD) &&
            (kja::valid_pose(*j) || (motion.last_good_at && age_ms(motion.last_good_at, clock, freq) <= 100.0));
        // Plain-mode peer grace (patch_playfix57b_v003 docstring).
        if (pf57_party != pf57_player) {
            if (pf57_was) pf57_switched = clock ? clock : 1;
            pf57_player = pf57_party;
        }
        const double pf57_a = header_ok && j ? age_ms(j->qpc, clock, freq) : INFINITY;
        const double pf57_s = pf57_engaged ? age_ms(pf57_engaged, clock, freq) : INFINITY,
                     pf57_p = pf57_switched ? age_ms(pf57_switched, clock, freq) : INFINITY;
        const bool pf57_grace =
            !peer && pf57_was && pf57_stale_ms > KJA_STALE_MS && header_ok && j && pf57_a < double(pf57_stale_ms) &&
            (j->flags & KJA_JA_RUNNING) && !(j->flags & KJA_JA_DEAD) &&
            (kja::valid_pose(*j) || (motion.last_good_at && age_ms(motion.last_good_at, clock, freq) <= 100.0)) &&
            (pf57_s < double(pf57_window_ms) || pf57_p < double(pf57_window_ms));
        if (pf57_grace && !pf57_in) {
            ++pf57_graces;
            pf57_age = pf57_a;
            pf57_since = std::isfinite(pf57_s) ? pf57_s : -1;
            pf57_party_ms = std::isfinite(pf57_p) ? pf57_p : -1;
        }
        if (pf57_in && !pf57_grace && peer) ++pf57_held;
        pf57_in = pf57_grace;
        // After a slow K2 frame keep an already JA-owned body through a stale JA heartbeat up to sg61_ms; A batch = the
        // bridge's NPC lease grants inside sp62_window_ms of its first one (JR01). One extension per batch may START in
        // that window; once started it lasts until the heartbeat is back or the stale age reaches the limit
        // max(sg61_ms, sp62_ms). Never stacks.
        const bool sp62_can = sp62_on && sp62_spawn_at && clock >= sp62_spawn_at &&
                              age_ms(sp62_spawn_at, clock, freq) < double(sp62_window_ms) &&
                              sp62_used_batch != sp62_batch;
        const bool sp62_recent = sp62_ext || sp62_can;
        const uint32_t sg61_lim = sp62_recent && sp62_ms > sg61_ms ? sp62_ms : sg61_ms;
        const bool sg61_g =
            (sg61_on || sp62_recent) && !peer && !pf57_grace && pf57_was && sg61_lim > KJA_STALE_MS && header_ok && j &&
            pf57_a < double(sg61_lim) && (j->flags & KJA_JA_RUNNING) && !(j->flags & KJA_JA_DEAD) &&
            (kja::valid_pose(*j) || (motion.last_good_at && age_ms(motion.last_good_at, clock, freq) <= 100.0)) &&
            (sp62_recent ||
             (sg61_slow_at && clock >= sg61_slow_at && age_ms(sg61_slow_at, clock, freq) < double(sg61_window_ms)));
        if (sg61_g && !sg61_in) {
            ++sg61_graces;
            sg61_age = pf57_a;
            sg61_slow_ago = age_ms(sg61_slow_at, clock, freq);
        }
        if (sg61_g && sp62_recent && !sp62_ext) {
            sp62_ext = true;
            ++sp62_graces;
            sp62_used_batch = sp62_cur_batch = sp62_batch; // Start
            sp62_spawn_ago = age_ms(sp62_spawn_at, clock, freq);
            sp62_max_age = pf57_a;
        }
        if (sg61_g && sp62_ext && pf57_a > sp62_max_age) sp62_max_age = pf57_a;
        if (sg61_in && !sg61_g) {
            if (peer)
                ++sg61_held;
            else {
                ++sg61_lost;
                sg61_lost_age = pf57_a;
            }
        }
        if (sp62_ext && !sg61_g) {
            sp62_ext = false;
            ++sp62_ends;
            sp62_end_batch = sp62_cur_batch;
            sp62_end_held = peer; // End
            sp62_end_max = !peer && std::isfinite(pf57_a) && pf57_a > sp62_max_age ? pf57_a : sp62_max_age;
        }
        sg61_in = sg61_g;
        if (why) {
            classic_hold = classic_releasing = false;
            lease_hold = false;
            lease_heal = false;
            if (!script_hold) {
                next_epoch();
                script_hold = true;
                resume_wait = false;
            }
            if (k.command == KJA_CMD_TELEPORT) {
                k.command = KJA_CMD_NONE;
                stamp_command(k, clock);
                external_pending = false;
            }
            motion.active = motion.waiting = motion.was_air = false;
            motion.requested = requested;
            need_sync = true;
        } else if (script_hold) {
            script_hold = false;
            resume_wait = true;
            next_epoch();
            resume_frame = k.frame;
            resume_since = clock;
            yaw_streak = 0;
            refused_episode = false;
        }
        if (resume_wait && requested && valid && peer) {
            const auto ack = kja_get_script_status(j);
            const Echo* e =
                resume_lag_m > 0 && int32_t(ack.host_frame - resume_frame) >= 0 ? echoed(ack.host_frame) : nullptr;
            const kja_vec3 at = e ? e->feet : h.feet;
            const float yaw_at = e ? e->yaw : h.yaw;
            const bool tag_ok = ack.tag == KJA_SCRIPT_TAG, epoch_ok = ack.epoch == script_epoch,
                       frame_ok = int32_t(ack.host_frame - resume_frame) >= 0;
            const bool followed = (ack.flags & KJA_SCRIPT_FOLLOWED) != 0,
                       safe = (ack.flags & KJA_SCRIPT_RESUME_SAFE) != 0, following = (j->flags & KJA_JA_FOLLOWING) != 0;
            const bool feet_ok = kja::resume_feet_match(j->feet_k2, at, resume_floor_epsilon);
            const bool yaw_ok =
                std::fabs(std::sin(j->body_yaw_k2 - yaw_at)) < .002f && std::cos(j->body_yaw_k2 - yaw_at) > 0;
            const bool lag_ok = !e || (std::hypot(h.feet.x - at.x, h.feet.y - at.y) <= resume_lag_m &&
                                       std::fabs(h.feet.z - at.z) <= resume_lag_m);
            if (tag_ok && epoch_ok && frame_ok && followed && safe && following && feet_ok && yaw_ok && lag_ok) {
                accept();
                ++resume_strict;
                resume_lift = j->feet_k2.z - at.z;
                resume_lag_frames = k.frame - ack.host_frame;
                resume_miss = 0;
                yaw_streak = 0;
            } else {
                resume_miss = (!tag_ok ? 1u : 0) | (!epoch_ok ? 2u : 0) | (!frame_ok ? 4u : 0) | (!followed ? 8u : 0) |
                              (!safe ? 16u : 0) | (!following ? 32u : 0) | (!feet_ok ? 64u : 0) | (!yaw_ok ? 128u : 0) |
                              (!lag_ok ? 256u : 0);
                unsafe_frame = following && (resume_miss & miss_unsafe) != 0;
                // A2: yaw-only miss (third person) -> accepted after yaw_frames consecutive frames.
                if (resume_miss == miss_yaw && policy.yaw_frames) {
                    if (++yaw_streak >= policy.yaw_frames) {
                        accept();
                        ++resume_yaw;
                        resume_lift = j->feet_k2.z - at.z;
                        resume_lag_frames = k.frame - ack.host_frame;
                        yaw_streak = 0;
                    }
                } else
                    yaw_streak = 0;
                // A1: the 1.5 s fallback still exists for every other miss, but never over 0x10 (JA's hull is not
                // clear).
                if (resume_wait && !safe_handoff && age_ms(resume_since, clock, freq) > 1500 && following) {
                    if (policy.refuse_unsafe && (resume_miss & miss_unsafe)) {
                        if (!refused_episode) {
                            refused_episode = true;
                            ++fallback_refused;
                        }
                    } else {
                        ++resume_forced;
                        accept();
                    }
                }
            }
        }
        kja_script_state state{KJA_SCRIPT_TAG, valid ? KJA_SCRIPT_FOLLOW_VALID : 0u, why, script_epoch};
        if (script_hold || resume_wait) {
            state.flags |= KJA_SCRIPT_BLOCKED;
            if (resume_wait) {
                state.flags |= KJA_SCRIPT_RESUMING;
                state.reason = KJA_SCRIPT_RESUME;
            }
            k.player_owner = KJA_OWNER_K2;
            k.flags |= KJA_K2_GUI_OPEN;
            memset(k.keys_down, 0, sizeof(k.keys_down));
            k.mouse_buttons = 0;
            pf57_was = false;
            pf57_in = false;
            sg61_in = false;
            kja_put_script(&k, &state);
            motion.active = false;
            return;
        }
        kja_put_script(&k, &state);
        const bool eligible =
            requested && h.native_qualified && valid && !gui && h.foreground && (peer || pf57_grace || sg61_g);
        if (eligible && !pf57_was) pf57_engaged = clock ? clock : 1;
        pf57_was = eligible;
        if (!eligible) {
            motion.active = false;
            motion.was_air = false;
            need_sync = true;
            if (classic_hold) k.player_owner = KJA_OWNER_K2;
            return;
        }
        const bool round = combat_mode == KJA_COMBAT_CLASSIC && h.classic_round;
        if (round || lease) {
            if (lease && !round && !(classic_hold && lease_hold && !classic_releasing)) {
                ++leases;
                lease_frame = k.frame;
                lease_heal = false;
            }
            if (lease && !round && heal) lease_heal = true;
            lease_hold = lease && !round;
            classic_hold = true;
            classic_releasing = false;
            if (k.command == KJA_CMD_TELEPORT) {
                k.command = KJA_CMD_NONE;
                if (j->ack_command_seq != k.command_seq) stamp_command(k, clock);
                external_pending = false;
            }
            motion.requested = true;
            motion.active = motion.waiting = false;
            synced = true;
            need_sync = false;
            k.player_owner = KJA_OWNER_K2;
            k.flags |= KJA_K2_PASSTHROUGH;
            return;
        }
        bool heal_sync = false;
        if (classic_hold) {
            k.player_owner = KJA_OWNER_K2;
            k.flags |= KJA_K2_PASSTHROUGH;
            if (!classic_releasing) {
                classic_releasing = true;
                classic_release_frame = k.frame;
                release_since = clock;
            }
            const auto ack = kja_get_script_status(j);
            const float lift =
                resume_floor_epsilon > 0 ? std::max(.01f, std::min(resume_floor_epsilon, .03f) + .0001f) : .01f;
            if (!lease_hold) {
                // CM01 classic-round release: MODRT02 (C008A-FIX D5) unchanged.
                if (ack.tag != KJA_SCRIPT_TAG || int32_t(ack.host_frame - classic_release_frame) < 0 ||
                    !(j->flags & KJA_JA_FOLLOWING) || !(ack.flags & KJA_SCRIPT_RESUME_SAFE) ||
                    std::fabs(j->feet_k2.x - h.feet.x) > .01f || std::fabs(j->feet_k2.y - h.feet.y) > .01f ||
                    j->feet_k2.z - h.feet.z < -.01f || j->feet_k2.z - h.feet.z > lift)
                    return;
            } else {
                // INT04 lease release: the follow-ack against the pose JA echoed (K2 may still be finishing a step).
                const bool frame_ok = int32_t(ack.host_frame - classic_release_frame) >= 0;
                const Echo* e = resume_lag_m > 0 && frame_ok ? echoed(ack.host_frame) : nullptr;
                const kja_vec3 at = e ? e->feet : h.feet;
                const bool following = (j->flags & KJA_JA_FOLLOWING) != 0,
                           safe = (ack.flags & KJA_SCRIPT_RESUME_SAFE) != 0;
                const float dz = j->feet_k2.z - at.z;
                const bool feet_ok = std::fabs(j->feet_k2.x - at.x) <= .01f && std::fabs(j->feet_k2.y - at.y) <= .01f &&
                                     dz >= -.01f && dz <= lift;
                const bool lag_ok = !e || (std::hypot(h.feet.x - at.x, h.feet.y - at.y) <= resume_lag_m &&
                                           std::fabs(h.feet.z - at.z) <= resume_lag_m);
                release_miss = (ack.tag != KJA_SCRIPT_TAG ? miss_tag : 0u) | (!frame_ok ? miss_frame : 0u) |
                               (!safe ? miss_unsafe : 0u) | (!following ? miss_following : 0u) |
                               (!feet_ok ? miss_feet : 0u) | (!lag_ok ? miss_lag : 0u);
                unsafe_frame = following && !safe;
                const bool overdue = age_ms(release_since, clock, freq) > double(policy.release_fallback_ms);
                if (!following && overdue) {
                    // D4: JA never followed the release: the DL13 resume (BLOCKED + RESUMING; strict / yaw / fallback
                    // accept).
                    classic_hold = classic_releasing = false;
                    lease_hold = false;
                    lease_heal = false;
                    ++release_escalated;
                    resume_wait = true;
                    next_epoch();
                    resume_frame = k.frame;
                    resume_since = clock;
                    yaw_streak = 0;
                    refused_episode = false;
                    motion.active = false;
                    return;
                }
                if (release_miss) {
                    // D3: the timed exact-pose tolerance is a legacy unsafe-timed rule: never under safe_handoff.
                    const bool tolerated =
                        !safe_handoff && following && !(release_miss & (miss_unsafe | miss_tag)) && overdue;
                    if (!tolerated) return;
                    ++release_forced;
                }
                last_release_frames = k.frame - classic_release_frame;
                ++lease_releases;
                heal_sync = lease_heal;
            }
            classic_hold = classic_releasing = false;
            lease_hold = false;
            lease_heal = false;
            need_sync = false;
            synced = true;
            motion.requested = true;
            motion.waiting = false;
            motion.was_air = false;
            // D2: a heal releases like F10-on: motion.enable below sends the TELEPORT to the pose JA just confirmed
            // clear.
            if (heal_sync) {
                need_sync = true;
                synced = false;
                ++heal_syncs;
            }
        }
        if (need_sync && synced && motion.requested && !motion.waiting) need_sync = false;
        if (need_sync) {
            if (external_pending && pending(k, j, clock, freq)) return;
            external_pending = false;
            motion.enable(k, h.feet, h.yaw);
            command_since = clock;
            need_sync = false;
            synced = true;
            return;
        }
        if (motion.waiting && age_ms(command_since, clock, freq) > 2000) {
            need_sync = true;
            return;
        }
        const uint64_t pf57_tc =
            (pf57_grace || sg61_g) && j
                ? std::min<uint64_t>(clock, j->qpc + uint64_t(double(KJA_STALE_MS) * double(freq) / 1000.0))
                : clock;
        active = motion.tick(header_ok, h.native_qualified, gui, h.foreground, j, pf57_tc, freq, pose);
        if (active) {
            k.player_owner = KJA_OWNER_JA;
            k.flags |= KJA_K2_PASSTHROUGH;
        }
    }
};
}
