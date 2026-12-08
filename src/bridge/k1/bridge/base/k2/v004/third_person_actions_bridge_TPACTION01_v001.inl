#include "fp_actions_motion_FPACTION02_v001.h"
kja_fpactions::Quiet tpaction01_quiet;
kja_fpaction::Input tpaction01_input(bool stun_held) {
    kja_fpaction::Input a{};
    const auto producer = combat_stream.cursor.session;
    const auto& state = combat_stream.state;
    a.armed = input02_drawn;
    a.paused = host.paused;
    a.available = third_person_actions.enabled && third_person_actions.qualified && native_enabled && control.active &&
                  output.player_owner == KJA_OWNER_JA && control.combat_mode == KJA_COMBAT_ACTION &&
                  pose_stream.enabled && vfx01.wasActive && kja_valid_loadout(&polled_equipment) &&
                  kja_heat::family_of(polled_equipment.right.weapon_class) != kja_heat::FamNone;
    kja_ja_block camera{};
    const auto q = kja::now(), hz = kja::frequency();
    const bool third = shared && kja::read(shared->ja, camera) && camera.qpc && camera.qpc <= q &&
                       q - camera.qpc <= hz * 150 / 1000 && (camera.flags & KJA_JA_THIRD_PERSON);
    a.available = a.available && third;
    a.busy = !third || host.gui || control.script_hold || control.resume_wait || kja_script_blocked(&output) ||
             kja_force02::yielding() || kja_throw::yielding() || kja_item_runtime::animation.live() ||
             control.lease_now() || flourish.phase != kja_flourish::idle || stun_held ||
             (blaster02_arms.active && blaster02_arms.firing);
    if (producer && module_rt.epoch)
        a.owner = {uint64_t(producer) << 32 | module_rt.epoch,
                   module_rt.epoch,
                   polled_equipment.player_id,
                   polled_equipment.revision,
                   polled_equipment.right.object_id,
                   0,
                   polled_equipment.left.object_id == KJA_ITEM_NONE ? 0 : polled_equipment.left.object_id};
    if (!a.owner.valid() || !third_person_actions.enabled) return a;
    const auto now = kja::now(), freq = kja::frequency();
    kja_cb_ja peer{};
    kja_ja_block j{};

    const bool peer_ok = combat_stream.mapping.data && kja_cb::read(combat_stream.mapping.data->ja, peer) &&
                         peer.producer_session == producer && kja_cb::fresh(peer.qpc, now, freq);
    const bool state_ok = state.host_epoch && state.player_id == polled_equipment.player_id && state.player_hp > 0 &&
                          state.area_id == vfx01.area && (state.flags & KJA_CB_ENABLED) &&
                          kja_cb::fresh(state.qpc, now, freq);
    const kja_heat_identity::Owner heat{state.host_epoch,
                                        polled_equipment.player_id,
                                        polled_equipment.revision,
                                        polled_equipment.right.object_id,
                                        0,
                                        polled_equipment.right.weapon_class,
                                        producer};
    if (!a.busy && peer_ok && state_ok && kja_heat_native::rt.have_status) {
        a.heat_verified = kja_heat_identity::matches(kja_heat_native::rt.status, heat, now, freq);
        a.overheated = a.heat_verified && kja_heat_identity::overheated(kja_heat_native::rt.status);
    }
    // Pause freezes the displayed action; do not consume stale heat as cooldown, erase the last quiet derivative, or
    // accumulate inspection time during pause.
    if (a.paused) return a;
    bool threatened = state.entity_count > KJA_CB_ENTITIES;
    for (uint32_t n = 0; !threatened && n < state.entity_count; ++n)
        if ((state.entities[n].flags & KJA_CB_ALIVE) && !(state.entities[n].flags & kja_companion::Party) &&
            state.entities[n].hp > 0)
            threatened = true;
    bool keys = output.mouse_buttons != 0;
    for (auto k : output.keys_down) keys = keys || k != 0;
    const bool ja_ok = shared && kja::read(shared->ja, j) && j.qpc && j.qpc <= now &&
                       now - j.qpc <= freq * 150 / 1000 && j.ack_command_seq == output.command_seq &&
                       (j.flags & (KJA_JA_RUNNING | KJA_JA_ON_GROUND)) == (KJA_JA_RUNNING | KJA_JA_ON_GROUND) &&
                       !(j.flags & (KJA_JA_DEAD | KJA_JA_PAUSED | KJA_JA_FOLLOWING | KJA_JA_IN_AIR | KJA_JA_FORCE_JUMP |
                                    KJA_JA_WALL_MOVE | KJA_JA_ACROBATIC));
    const double speed2 = double(j.velocity_k2.x) * j.velocity_k2.x + double(j.velocity_k2.y) * j.velocity_k2.y +
                          double(j.velocity_k2.z) * j.velocity_k2.z;
    a.quiet_verified =
        tpaction01_quiet.sample(a.owner.session, j.frame, ja_ok,
                                a.available && !a.busy && peer_ok && state_ok && host.player_valid &&
                                    host.native_qualified && host.foreground && !host.in_combat && !threatened && !keys,
                                j.view_yaw_k2, j.view_pitch_deg, j.feet_k2.x, j.feet_k2.y, j.feet_k2.z, speed2);
    return a;
}
void tpaction01_tick(bool stun_held) {
    if (!third_person_actions.enabled) return;
    third_person_actions.tick(tpaction01_input(stun_held), polled_equipment, vfx01.area, frame,
                              double(kja::now()) / double(kja::frequency()));
}
void tpaction01_sample(uintptr_t g) {
    pose_stream.action_upper = 0;
    if (GetCurrentThreadId() != game_thread || !third_person_actions.enabled || host.gui || kja_force02::yielding() ||
        kja_item_runtime::animation.live() || flourish.phase != kja_flourish::idle || pose_stream.cast_upper > 0 ||
        fpvm01_exclusive())
        return;
    pose_stream.action_upper = third_person_actions.sample(g, frame, double(kja::now()) / double(kja::frequency()));
}
