// Camera-only ordinary-interaction retention, after FPV08/FPCONT01 native definitions.
#include "camera_interaction_CAM03_v006.h"
kja_cam03_interaction::Keeper cam03_interaction;
bool cam03_interaction_render(uintptr_t mod, uintptr_t camera) {
    using namespace cam03b;
    if (!cam03_interaction.lifetime.keeping &&
        !(last_valid && (rendered_frame + 1 == frame || hold_frame + 1 == frame))) {
        interaction_seed = false;
        return false; // no recent 3P view: leave FP and native render paths untouched
    }
    kja_fpv08::Input in;
    in.now_ms = GetTickCount64();
    in.frame = frame;
    in.requested = native_enabled && shared && cfg.enabled && !fault && control.requested;
    in.action = control.combat_mode == KJA_COMBAT_ACTION;
    in.foreground = host.foreground;
    const auto sc = kja_script::read();
    kja_fpv08::Panels panels;
    const bool panels_ok = fpv08_panels(panels);
    in.fault = sc.fault || sc.no_world || !panels_ok || mod != cam_module();
    in.alive = fpv08_alive(sc.player_id);
    kja_fpv08::Script script;
    script.loading = sc.loading;
    script.movie = sc.movie;
    script.cutscene = sc.cutscene;
    script.stunt = sc.stunt;
    script.minigame = sc.mode == 1;
    script.party = sc.party;
    script.server_dialogue = sc.server_dialogue;
    script.client_dialogue = sc.client_dialogue;
    in.gui = kja_fpv08::resolve(panels, script);
    in.paused = fpv08_mask() != 0;
    kja_ja_block j{};
    const bool got = shared && kja::read(shared->ja, j) && kja::valid_pose(j) && (j.flags & KJA_JA_RUNNING);
    in.ja_age_ms = got ? float(kja::age_ms(j.qpc, kja::now(), kja::frequency())) : INFINITY;
    const bool third = got && (j.flags & KJA_JA_THIRD_PERSON) && !(j.flags & KJA_JA_DEAD);
    in.live_fp = control.active && output.player_owner == KJA_OWNER_JA && !host.gui && !host.paused &&
                 !control.script_hold && !control.resume_wait && !kja_script_blocked(&output);
    in.interacting = kja_int04_flow::state.hold.held && !kja_saberunlock::fpcam.on;
    in.target = fpv08_interaction_target();
    // Never invent a remembered view on initial entry or reuse one across module/area/actor changes.
    kja_fpv08::FrozenId id = fpv08_current_id(mod);
    const uintptr_t area = *reinterpret_cast<uintptr_t*>(mod + 0x48);
    if (cam03_interaction.lifetime.keeping &&
        (last_module != mod || last_camera != camera || last_area != area || last_actor != id.actor))
        in.fault = true;
    const bool captured = last_valid && last_module == mod && last_camera == camera && last_area == area &&
                          last_actor == id.actor && (rendered_frame + 1 == frame || hold_frame + 1 == frame);
    in.unrendered = cam03_interaction.lifetime.keeping ? frame - rendered_frame : 0;
    const bool was = cam03_interaction.lifetime.keeping;
    interaction_seed = cam03_interaction.step(in, third, captured, id);
    if (was != interaction_seed)
        log("CAM03 interaction keep=%d gui=%s target=%08x release=%s elev=%.2f", int(interaction_seed),
            kja_fpv08::gui_name(in.gui), in.target, kja_fpv08::release_name(cam03_interaction.lifetime.last_release),
            double(last.e_cam));
    if (!interaction_seed) return false;
    // Last camera stays fixed while K2 animates the body and draws its interaction GUI over the world. No takeover, FP
    // body hide, queue write, viewport write or private viewmodel call.
    camera_observed = *reinterpret_cast<kja_vec3*>(camera + 0xa8);
    camera_fov = *reinterpret_cast<float*>(camera + 0x204);
    memcpy(camera_q, reinterpret_cast<void*>(camera + 0xb4), 16);
    camera_valid = kja::finite(camera_observed) && std::isfinite(camera_fov);
    sample(mod, camera);
    if (!s.valid || !write_pose(mod, camera, last_pos, last_q, last_fov)) {
        interaction_seed = false;
        cam03_interaction.lifetime.end(kja_fpv08::Release::render, in);
        return false;
    }
    rendered_frame = frame;
    rendered_qpc = kja::now();
    state_code = 4;
    publish_k2(); // FollowPlayer must seed the retained aim, not K2's upward focus camera.
    publish_testcam(camera);
    return true;
}
bool cam03_interaction_scripted_render(uintptr_t bp) {
    __try {
        if (*reinterpret_cast<uintptr_t*>(bp + 4) != 0x7a24ca || pre_render_frame == frame + 1) return false;
        const uintptr_t mod = *reinterpret_cast<uintptr_t*>(bp - 0x24);
        const uintptr_t camera = mod ? *reinterpret_cast<uintptr_t*>(mod + 0x40) : 0;
        if (!camera || *reinterpret_cast<uintptr_t*>(camera) != 0x98c45c) return false;
        if (!cam03_interaction_render(mod, camera)) return false;
        pre_render_frame = frame + 1;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        cam03b::interaction_seed = false;
        cam03_interaction.lifetime.keeping = false;
        return false;
    }
}
