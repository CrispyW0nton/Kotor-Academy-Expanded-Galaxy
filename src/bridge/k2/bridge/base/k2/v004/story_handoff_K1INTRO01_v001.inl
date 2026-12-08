// The native engine keeps the current transform when JA cannot place it safely.
void k1intro_native_scene(HandoffReason why, const kja::HostState& h, kja_k2_block& k) {
    const bool had_pending = handoff.off_pending;
    handoff.tx.cancel();
    handoff.managed = false;
    handoff.off_pending = false;
    handoff.read_hold = false;
    handoff.release_filter = false;
    handoff.have_render_cache = false;
    handoff.cancel_resume();
    if (had_pending) control.off();
    control.active = false;
    control.synced = false;
    control.need_sync = true;
    control.motion.off();
    control.script_hold = true;
    control.resume_wait = false;
    control.next_epoch();

    k.player_owner = KJA_OWNER_K2;
    k.command = KJA_CMD_NONE;
    k.frame = frame;
    k.qpc = kja::now();
    k.flags |= KJA_K2_GUI_OPEN;
    kja_script_state state{KJA_SCRIPT_TAG, KJA_SCRIPT_BLOCKED,
                           h.scripted_reason ? h.scripted_reason : static_cast<uint32_t>(KJA_SCRIPT_RESUME),
                           control.script_epoch};
    kja_put_script(&k, &state);
    memset(k.keys_down, 0, sizeof(k.keys_down));
    k.mouse_buttons = 0;
    input_context = kja::InputContext::gui;
    if (!scene352_passive()) handoff.publish(frame, h.yaw);
    release_visuals();
    release_camera();
    if (!scene352_passive() && shared && kja::header(*shared)) kja::write(shared->k2, k);
    log("K1INTRO01 native-yield module=%.*s frame=%u consumer=%s owner=K2 placement=unchanged",
        static_cast<int>(sizeof(k.module_name)), k.module_name, frame, kja_handoff::name(why));
}
