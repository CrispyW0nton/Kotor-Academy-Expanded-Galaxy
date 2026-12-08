// A short native upper-body lease. Lower-body locomotion remains the JA solve.
namespace playerjet148_pose {
uintptr_t body = 0;
DWORD actor = 0, area = 0, epoch = 0;
kja_droid_native::Clip clip{};

void stop(bool world) {
    if (world && clip.active && body && mdjet13s1::body_now(actor) == body) kja_droid_native::stop(body, clip);
    clip = {};
    body = 0;
    actor = area = epoch = 0;
}

void start(DWORD id, DWORD where, DWORD generation, DWORD kind) {
    if (kind != bhwire::Rocket && kind != bhwire::Bolt) return;
    stop(true);
    body = mdjet13s1::body_now(id);
    if (body && kja_droid_native::play(body, "b11a3", 0, GetTickCount64(), clip)) {
        actor = id;
        area = where;
        epoch = generation;
        log("PLAYERJET148 wrist_pose actor=%08lx area=%08lx epoch=%lu clip=b11a3", id, where, generation);
    }
}

bool upper(uintptr_t gob) {
    if (!clip.active || gob != body || !gob || actor != polled_equipment.player_id ||
        area != combat_stream.state.area_id || epoch != combat_stream.state.host_epoch || !control.active ||
        output.player_owner != KJA_OWNER_JA || kja_script_blocked(&output) || GetTickCount64() >= clip.until)
        return false;
    __try {
        return kja_droid_native::owned_run(gob, clip) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}
