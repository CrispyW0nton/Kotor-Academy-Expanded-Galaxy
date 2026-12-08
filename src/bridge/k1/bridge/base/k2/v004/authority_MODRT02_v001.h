#pragma once
// Supersedes authority_v002.h (copy + defect D2 fix). 2.0-only.
// D2. Root cause [C]:
//   - after the first VERT05 live-on in plain mode (safe_handoff=0), K2 keeps publishing the VERT02 sidecar with
//     enabled=1 (handoff.reverse_probe) and JA latches kja_handoff_ja::safe() (negotiated) for the rest of the session.
//     JA's ResumeSafe() then accepts only an exactly clear box (no SP one-unit lift), and floor_clearance() lifts only
//     while the sidecar request is mode=resume. The DL13 resume never set it, so a K2 floor lying on a JA brush plane is
//     never RESUME_SAFE (0x10). Same spots in the same session: every VERT05 live-on logged "ack-miss ... flags=0x9
//     dz=0.0000" (ready|following, not clear at K2's exact feet), then follow-ack one frame later with the lift;
//   - the pose test compared JA's echo of K2 frame F with K2's pose of the CURRENT frame, so any K2 motion during the
//     resume (17:55:46: the queued door approach starting right after the unpause) misses the 2 mm test (0x40).
//  Fix (K2 only; the c007 JA DLL is unchanged):
//   - the bridge holds the sidecar in mode=resume while this Authority resumes (dlg01_sidecar_MODRT02_v001.h), so JA
//     applies its proven one-unit floor clearance and can publish RESUME_SAFE;
//   - feet: JA may sit up to resume_floor_epsilon (one JA unit, in metres) ABOVE K2's feet, exactly VERT02 reverse_same();
//   - JA's echo is compared with the K2 pose PUBLISHED for ack.host_frame (32-frame ring). It is accepted only while
//     the current K2 pose is within resume_lag_m of that echoed pose (bounded hand-over correction).
// The bridge sets both.
//  resume_miss gains 0x80 (yaw) and 0x100 (K2 moved beyond resume_lag_m since the echoed frame). resume_strict counts
//  strict acknowledgements (logged with the lift and the frame lag), resume_forced the 1.5 s fallbacks as before.
#include "../src/core_v001.h"
#include "../../protocol/kja_scripted_DLG01_v001.h"
#include <algorithm>

namespace kja {
struct HostState {
    bool player_valid = false, native_qualified = false, foreground = false;
    bool gui = true, dialogue = false, cutscene = false, in_combat = false, classic_round = false;
    bool paused = false; // Native player pause is a scripted reason
    uint32_t scripted_reason = KJA_SCRIPT_NONE;
    kja_vec3 feet{};
    float yaw = 0;
};
inline int parse_combat(const char* text) {
    if (!_stricmp(text, "action")) return KJA_COMBAT_ACTION;
    if (!_stricmp(text, "classic")) return KJA_COMBAT_CLASSIC;
    return -1;
}
// JA's followed feet vs a K2 pose. Otherwise x/y within 2 mm and
// z in [-2 mm, epsilon] above K2 (SP's one-unit brush-plane clearance, capped at 3 cm like reverse_same).
inline bool resume_feet_match(kja_vec3 ja, kja_vec3 k2, float epsilon) {
    if (!(epsilon > 0))
        return std::fabs(ja.x - k2.x) < .002f && std::fabs(ja.y - k2.y) < .002f && std::fabs(ja.z - k2.z) < .002f;
    epsilon = std::min(epsilon, .03f);
    return std::fabs(ja.x - k2.x) < .002f && std::fabs(ja.y - k2.y) < .002f && ja.z > k2.z - .002f &&
           ja.z <= k2.z + epsilon + .0001f;
}
struct Authority {
    bool safe_handoff = false; // VERT02 disables legacy unsafe timed resume
    bool requested = false, active = false, need_sync = true, synced = false;
    bool script_hold = false, resume_wait = false;
    // CM01 rounds follow without GUI/script input inhibition or a teleport.
    bool classic_hold = false, classic_releasing = false;
    uint32_t classic_release_frame = 0;
    uint32_t script_epoch = 0, resume_frame = 0;
    // The strict final-pose acknowledgement never completed after a menu/load (control stayed with K2 forever). After
    // 1.5 s of RESUMING with JA following K2, resume without a teleport; JA's own Unstick covers geometry overlap.
    // resume_forced counts these for the log; resume_miss records the last check.
    uint64_t resume_since = 0;
    uint32_t resume_forced = 0, resume_miss = 0;
    // (D2): see the header comment. Bridge-set.
    float resume_floor_epsilon = 0, resume_lag_m = 0;
    uint32_t resume_strict = 0, resume_lag_frames = 0;
    float resume_lift = 0;
    struct Echo {
        uint32_t frame = 0;
        kja_vec3 feet{};
        float yaw = 0;
        bool valid = false;
    };
    Echo echoes[32]{};
    uint32_t combat_mode = KJA_COMBAT_ACTION;
    Controller motion;
    uint64_t command_since = 0;
    bool external_pending = false;
    void remember(uint32_t frame, kja_vec3 feet, float yaw) {
        Echo& e = echoes[frame & 31u];
        e.frame = frame;
        e.feet = feet;
        e.yaw = yaw;
        e.valid = true;
    }
    const Echo* echoed(uint32_t frame) const {
        const Echo& e = echoes[frame & 31u];
        return e.valid && e.frame == frame ? &e : nullptr;
    }
    void seed_sequence(uint32_t previous, uint32_t acknowledgement) {
        motion.command_seq = previous;
        uint32_t next = previous + 1;
        if (!next) ++next;
        if (next == acknowledgement) motion.command_seq = acknowledgement;
    }
    void request_on() {
        requested = true;
        active = false;
        need_sync = true;
    }
    void off() {
        classic_hold = classic_releasing = false;
        requested = active = false;
        need_sync = true;
        synced = false;
        motion.off();
    }
    bool pending(const kja_k2_block& k, const kja_ja_block* j, uint64_t clock, uint64_t freq) const {
        return k.command != KJA_CMD_NONE && (!j || j->ack_command_seq != k.command_seq) &&
               age_ms(command_since, clock, freq) <= 2000;
    }
    void stamp_command(kja_k2_block& k, uint64_t clock) {
        if (++motion.command_seq == 0) ++motion.command_seq;
        k.command_seq = motion.command_seq;
        command_since = clock;
    }
    void next_epoch() {
        if (++script_epoch == 0) ++script_epoch;
    }
    void step(const HostState& h, bool header_ok, const kja_ja_block* j, uint64_t clock, uint64_t freq, kja_k2_block& k,
              Pose& pose) {
        k.combat_mode = combat_mode;
        k.player_owner = (requested && synced) ? KJA_OWNER_JA : KJA_OWNER_K2;
        k.player_feet_k2 = h.feet;
        k.player_yaw_k2 = h.yaw;
        remember(k.frame, h.feet, h.yaw); // The pose JA will follow for this frame
        const bool valid = h.player_valid && finite(h.feet) && std::isfinite(h.yaw);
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
            (valid_pose(*j) || (motion.last_good_at && age_ms(motion.last_good_at, clock, freq) <= 100.0));
        if (why) {
            classic_hold = classic_releasing = false;
            if (!script_hold) {
                next_epoch();
                script_hold = true;
                resume_wait = false;
            }
            // Never let an old activation teleport fight K2's approach or loaded pose.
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
        }
        if (resume_wait && requested && valid && peer) {
            const auto ack = kja_get_script_status(j);
            // Ack is written AFTER FollowPlayer, from the actual server ps (not render interpolation). New epoch on
            // exit rejects an earlier final pose. JA followed the pose K2 published for ack.host_frame; compare with
            // that pose.
            const Echo* e =
                resume_lag_m > 0 && int32_t(ack.host_frame - resume_frame) >= 0 ? echoed(ack.host_frame) : nullptr;
            const kja_vec3 at = e ? e->feet : h.feet;
            const float yaw_at = e ? e->yaw : h.yaw;
            const bool tag_ok = ack.tag == KJA_SCRIPT_TAG, epoch_ok = ack.epoch == script_epoch,
                       frame_ok = int32_t(ack.host_frame - resume_frame) >= 0;
            const bool followed = (ack.flags & KJA_SCRIPT_FOLLOWED) != 0,
                       safe = (ack.flags & KJA_SCRIPT_RESUME_SAFE) != 0, following = (j->flags & KJA_JA_FOLLOWING) != 0;
            const bool feet_ok = resume_feet_match(j->feet_k2, at, resume_floor_epsilon);
            const bool yaw_ok =
                std::fabs(std::sin(j->body_yaw_k2 - yaw_at)) < .002f && std::cos(j->body_yaw_k2 - yaw_at) > 0;
            const bool lag_ok = !e || (std::hypot(h.feet.x - at.x, h.feet.y - at.y) <= resume_lag_m &&
                                       std::fabs(h.feet.z - at.z) <= resume_lag_m);
            if (tag_ok && epoch_ok && frame_ok && followed && safe && following && feet_ok && yaw_ok && lag_ok) {
                resume_wait = false;
                synced = true;
                need_sync = false;
                motion.requested = true;
                motion.waiting = false;
                motion.was_air = false;
                ++resume_strict;
                resume_lift = j->feet_k2.z - at.z;
                resume_lag_frames = k.frame - ack.host_frame;
                resume_miss = 0;
            } else {
                resume_miss = (!tag_ok ? 1u : 0) | (!epoch_ok ? 2u : 0) | (!frame_ok ? 4u : 0) | (!followed ? 8u : 0) |
                              (!safe ? 16u : 0) | (!following ? 32u : 0) | (!feet_ok ? 64u : 0) | (!yaw_ok ? 128u : 0) |
                              (!lag_ok ? 256u : 0);
                if (!safe_handoff && age_ms(resume_since, clock, freq) > 1500 && (j->flags & KJA_JA_FOLLOWING)) {
                    ++resume_forced;
                    resume_wait = false;
                    synced = true;
                    need_sync = false;
                    motion.requested = true;
                    motion.waiting = false;
                    motion.was_air = false;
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
            kja_put_script(&k, &state);
            motion.active = false;
            return;
        }
        kja_put_script(&k, &state);
        // In particular, never adopt K2's floor snap on alt-tab.
        const bool eligible = requested && h.native_qualified && valid && !gui && h.foreground && peer;
        if (!eligible) {
            motion.active = false;
            motion.was_air = false;
            need_sync = true;
            if (classic_hold) k.player_owner = KJA_OWNER_K2;
            return;
        }
        if (combat_mode == KJA_COMBAT_CLASSIC && h.classic_round) {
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
        if (classic_hold) {
            k.player_owner = KJA_OWNER_K2;
            k.flags |= KJA_K2_PASSTHROUGH;
            if (!classic_releasing) {
                classic_releasing = true;
                classic_release_frame = k.frame;
            }
            const auto ack = kja_get_script_status(j);
            // The bridge holds the VERT02 sidecar in mode=resume during this release too, so JA may lift the followed
            // pose by SP's floor clearance (up to resume_floor_epsilon, capped at 3 cm as in resume_feet_match). The
            // c007 1 cm box is kept for x/y and below; only the upper z bound widens to that lift.
            const float lift =
                resume_floor_epsilon > 0 ? std::max(.01f, std::min(resume_floor_epsilon, .03f) + .0001f) : .01f;
            if (ack.tag != KJA_SCRIPT_TAG || int32_t(ack.host_frame - classic_release_frame) < 0 ||
                !(j->flags & KJA_JA_FOLLOWING) || !(ack.flags & KJA_SCRIPT_RESUME_SAFE) ||
                std::fabs(j->feet_k2.x - h.feet.x) > .01f || std::fabs(j->feet_k2.y - h.feet.y) > .01f ||
                j->feet_k2.z - h.feet.z < -.01f || j->feet_k2.z - h.feet.z > lift)
                return;
            classic_hold = classic_releasing = false;
            need_sync = false;
            synced = true;
            motion.requested = true;
            motion.waiting = false;
            motion.was_air = false;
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
        active = motion.tick(header_ok, h.native_qualified, gui, h.foreground, j, clock, freq, pose);
        if (active) {
            k.player_owner = KJA_OWNER_JA;
            k.flags |= KJA_K2_PASSTHROUGH;
        }
    }
};
}
