// Included AFTER DEVCON/SABERFORMS at the existing bridge game-thread scope. Requires SABERFORMS' sf01_native::current;
// that implementation is not duplicated.
namespace {
int formstance01_class(unsigned right, unsigned left) {
    auto saber = [](unsigned w) { return w == KJA_W_SABER || w == KJA_W_SHORT; };
    if (right == KJA_W_STAFF && left == KJA_W_NONE) return 2;
    if (saber(right) && saber(left)) return 1;
    return saber(right) && left == KJA_W_NONE ? 0 : -1;
}
struct Formstance01Hit {
    uint32_t actor = KJA_ITEM_NONE, generation = 0, sequence = 0;
    int hp = 0;
    double until = 0;
    bool step(uint32_t id, uint32_t gen, uint32_t seq, int health, double now) {
        if (actor != id || generation != gen) {
            actor = id;
            generation = gen;
            sequence = seq;
            hp = health;
            until = 0;
        } else if (seq != sequence || health < hp)
            until = now + .120;
        sequence = seq;
        hp = health;
        return now < until;
    }
};
Formstance01Hit formstance01_hits[KJA_NPC_SLOTS + 1];
bool formstance01_scene() {
    if (GetCurrentThreadId() != game_thread || !native_enabled || !control.active ||
        control.combat_mode != KJA_COMBAT_ACTION || host.paused || host.gui || output.player_owner != KJA_OWNER_JA ||
        kja_script_blocked(&output))
        return false;
    const auto s = kja_script::read();
    return kja_script::reason(s, host.player_valid) == KJA_SCRIPT_NONE;
}
const char* formstance01_scene_refusal() {
    if (GetCurrentThreadId() != game_thread) return "thread";
    if (!native_enabled) return "native_disabled";
    if (!control.active) return "control_inactive";
    if (control.combat_mode != KJA_COMBAT_ACTION) return "combat_mode";
    if (host.paused) return "paused";
    if (host.gui) return "gui";
    if (output.player_owner != KJA_OWNER_JA) return "player_owner";
    if (kja_script_blocked(&output)) return "script_blocked";
    const auto sample = kja_script::read();
    return kja_script::reason(sample, host.player_valid) == KJA_SCRIPT_NONE ? nullptr : "script_sample_or_player";
}
unsigned formstance01_form(uint32_t actor, const char** refusal = nullptr) {
    if (refusal) *refusal = "form_thread";
    if (GetCurrentThreadId() != game_thread) return 0;
    unsigned raw = 0;
    bool eligible = false;
    const auto identity = console01_native::identity(actor);
    if (refusal) *refusal = "current_read_refused";
    if (!sf01_native::current(actor, identity, raw, eligible)) return 0;
    if (refusal) *refusal = raw >= 258 && raw <= 264 ? nullptr : "not_saber_form";
    // Stance availability is independent of K2's numerical-bonus equipment gate.
    return raw >= 258 && raw <= 264 ? raw - 257 : 0;
}
bool formstance01_player(const kja_ja_block& j, const kja_pose_block_v2& p, kja_formstance::Frame& f) {
    f.now = double(kja::now()) / double(kja::frequency());
    f.actor = polled_equipment.player_id;
    f.epoch = p.ownership_epoch;
    f.generation = p.entity_generation;
    f.form = formstance01_form(f.actor, &f.form_gate);
    f.cls = formstance01_class(polled_equipment.right.weapon_class, polled_equipment.left.weapon_class);
    const auto status = kja_get_script_status(&j);
    f.allowed = formstance01_scene() && kja_valid_loadout(&polled_equipment) && status.tag == KJA_SCRIPT_TAG &&
                !(status.flags & (KJA_SCRIPT_FROZEN | KJA_SCRIPT_FOLLOWED)) && j.health > 0 &&
                !(j.flags & (KJA_JA_CROUCHED | KJA_JA_IN_AIR | KJA_JA_FORCE_JUMP | KJA_JA_WALL_MOVE | KJA_JA_ACROBATIC |
                             KJA_JA_DEAD | KJA_JA_PAUSED | KJA_JA_FOLLOWING)) &&
                pose_stream.blend >= 1.f && pose_stream.flourish_upper <= 0.f && pose_stream.cast_upper <= 0.f &&
                pose_stream.action_upper <= 0.f && !kja_throw::yielding() && !kja_force02::yielding() &&
                !flourish_direct.active && !kja_stun::held(kja_enemy::runtime.player_effects.mask);
    // Explain the existing allowed expression without changing any gate.
    if (!f.allowed) {
        if (!formstance01_scene())
            f.allowed_gate = formstance01_scene_refusal();
        else if (!kja_valid_loadout(&polled_equipment))
            f.allowed_gate = "loadout";
        else if (status.tag != KJA_SCRIPT_TAG)
            f.allowed_gate = "script_status_tag";
        else if (status.flags & (KJA_SCRIPT_FROZEN | KJA_SCRIPT_FOLLOWED))
            f.allowed_gate = "frozen_or_followed";
        else if (j.health <= 0)
            f.allowed_gate = "health";
        else if (j.flags & (KJA_JA_CROUCHED | KJA_JA_IN_AIR | KJA_JA_FORCE_JUMP | KJA_JA_WALL_MOVE | KJA_JA_ACROBATIC |
                            KJA_JA_DEAD | KJA_JA_PAUSED | KJA_JA_FOLLOWING))
            f.allowed_gate = "ja_state_flags";
        else if (pose_stream.blend < 1.f)
            f.allowed_gate = "pose_blend";
        else if (pose_stream.flourish_upper > 0.f || pose_stream.cast_upper > 0.f || pose_stream.action_upper > 0.f)
            f.allowed_gate = "upper_body_action";
        else if (kja_throw::yielding())
            f.allowed_gate = "saber_throw";
        else if (kja_force02::yielding())
            f.allowed_gate = "force_action";
        else if (flourish_direct.active)
            f.allowed_gate = "flourish";
        else if (kja_stun::held(kja_enemy::runtime.player_effects.mask))
            f.allowed_gate = "stun";
        else
            f.allowed_gate = "allowed_expression";
    }
    f.floor_z = -double(j.ground_below_m);
    f.grounded = (j.flags & KJA_JA_ON_GROUND) != 0 && std::isfinite(f.floor_z) && j.ground_below_m >= 0;
    f.lit = (j.flags & KJA_JA_SABER_LIT) != 0;
    f.legs = p.legs_anim;
    f.torso = p.torso_anim;
    f.speed = std::hypot(double(j.velocity_k2.x), double(j.velocity_k2.y));
    f.attacking = status.saber_move != 1 || status.weapon_time > 0 || (status.buttons & 129u) != 0;
    // JA's automatic parry/bounce changes saber_move away from LS_READY (1).
    f.blocking = status.saber_move != 1;
    f.hit = formstance01_hits[0].step(f.actor, f.generation, 0, combat_stream.state.player_hp, f.now);
    AcquireSRWLockShared(&input_lock);
    const auto b = buttons;
    for (unsigned k = 1; k < 256; ++k) {
        const auto& a = input01.action[kja_input::Action][k];
        if ((a == "forward" || a == "back" || a == "left" || a == "right" || a == "jump" || a == "crouch") &&
            kja::bit(keys, k))
            f.moving = true;
    }
    ReleaseSRWLockShared(&input_lock);
    f.attacking = f.attacking || (b & 1u) != 0;
    f.blocking = f.blocking || (b & 2u) != 0;
    f.moving = f.moving || f.speed > .05;
    return true;
}
bool formstance01_npc(const kja_pose_block_v2& p, kja_formstance::Frame& f) {
    auto& rt = kja_enemy::runtime;
    f.now = double(kja::now()) / double(kja::frequency());
    f.actor = p.k2_object_id;
    f.epoch = p.ownership_epoch;
    f.generation = p.entity_generation;
    if (!kja_formstance::config.npc) return false;
    for (unsigned i = 0; i < KJA_NPC_SLOTS; ++i) {
        const auto& r = rt.slot[i];
        const auto& st = r.pose.status;
        const auto& g = r.grant;
        if (g.object_id != p.k2_object_id || g.owner_epoch != p.ownership_epoch || st.frame != p.frame ||
            st.qpc != p.qpc)
            continue;
        f.form = formstance01_form(g.object_id, &f.form_gate);
        f.cls = formstance01_class(g.right.weapon_class, g.left.weapon_class);
        f.allowed =
            formstance01_scene() && rt.live() && rt.peer_fresh && !rt.in.scripted && !rt.in.gui && !rt.in.paused &&
            !rt.in.loading && !r.transform_only && g.hp > 0 && r.pose.blend >= 1.f && !r.native_clip.active &&
            !(st.flags &
              (KJA_NPC_S_KNOCKDOWN | KJA_NPC_S_FORCE_ANIM | KJA_NPC_S_HELD | KJA_NPC_S_KICKING | KJA_NPC_S_TORSO_BUSY));
        if (!f.allowed) f.allowed_gate = "npc_scene_peer_or_busy";
        f.grounded = (st.flags & KJA_NPC_S_GROUND) != 0;
        f.lit = (st.flags & KJA_NPC_S_SABER_R) != 0;
        f.attacking = (st.flags & KJA_NPC_S_ATTACKING) != 0 || st.saber_move != 1;
        f.blocking = (st.flags & KJA_NPC_S_BLOCKING) != 0;
        f.legs = p.legs_anim;
        f.torso = p.torso_anim;
        float vx = 0, vy = 0;
        memcpy(&vx, &st.reserved[0], 4);
        memcpy(&vy, &st.reserved[1], 4);
        f.speed = std::hypot(double(vx), double(vy));
        f.moving = f.speed > .05 || (st.reserved[2] & 255u) != 0;
        f.hit = formstance01_hits[i + 1].step(f.actor, f.generation, g.hp_drop_sequence, g.hp, f.now);
        return true;
    }
    return false;
}
void formstance01_change(kja_formstance::State& s, int rows, const kja_formstance::Frame& f, const char* who) {
    log("FORMSTANCE form=%d class=%s rows=%d who=%s actor=%08x active=%d overlay_form=%u overlay_class=%s", int(f.form),
        kja_formstance::class_name(f.cls), rows, who, f.actor, int(s.on), s.form, kja_formstance::class_name(s.cls));
    if (kja_formstance::config.diagnostics)
        log("FORMSTANCE gate=%s form=%u class=%s body=%s who=%s actor=%08x active=%d rows=%d allowed=%d grounded=%d lit=%d moving=%d attack=%d block=%d hit=%d speed=%.3f legs=%d torso=%d female=%d epoch=%u generation=%u initialized=%d settled=%d",
            s.refusal, f.form, kja_formstance::class_name(f.cls), f.body, who, f.actor, int(s.on), rows, int(f.allowed),
            int(f.grounded), int(f.lit), int(f.moving), int(f.attacking), int(f.blocking), int(f.hit), f.speed, f.legs,
            f.torso, int(s.female), f.epoch, f.generation, int(s.initialized), int(s.settled));
}
}
namespace {
void formstance01_configure(const wchar_t* ini, const wchar_t* directory) {
    static bool configured = false;
    if (configured) return;
    configured = true;
    auto& c = kja_formstance::config;
    c.enabled = GetPrivateProfileIntW(L"kja", L"saber_form_stance", 1, ini) != 0;
    c.diagnostics = GetPrivateProfileIntW(L"kja", L"saber_form_stance_diagnostics", 1, ini) != 0;
    c.form01_loop = GetPrivateProfileIntW(L"kja", L"saber_form_stance_form01_loop", 1, ini) != 0;
    c.frame_continuity = GetPrivateProfileIntW(L"kja", L"saber_form_stance_frame_continuity", 1, ini) != 0;
    log("SORESU13K config frame_continuity=%d source=frame_restore_preserves_stance_v001", int(c.frame_continuity));
    log("FORMSTANCE diagnostics=%d form01_loop=%d", int(c.diagnostics), int(c.form01_loop));
    c.npc = GetPrivateProfileIntW(L"kja", L"saber_form_stance_npc", 1, ini) != 0;
    c.in_ms = std::clamp(int(GetPrivateProfileIntW(L"kja", L"saber_form_stance_in_ms", 220, ini)), 0, 5000);
    c.out_ms = std::clamp(int(GetPrivateProfileIntW(L"kja", L"saber_form_stance_out_ms", 120, ini)), 0, 5000);
    wchar_t file[MAX_PATH]{};
    swprintf_s(file, L"%s\\kja_form_stances.ini", directory);
    std::string reason = "missing", text;
    bool loaded = false;
    if (FILE* stream = _wfopen(file, L"rb")) {
        char buffer[4096];
        size_t n = 0;
        while ((n = fread(buffer, 1, sizeof(buffer), stream)) != 0) {
            text.append(buffer, n);
            if (text.size() > 1024 * 1024) break;
        }
        const bool read_ok = !ferror(stream);
        fclose(stream);
        if (read_ok)
            loaded = kja_formstance::parse(text, kja_formstance::table, reason);
        else
            reason = "read_error";
    }
    int rows = 0;
    for (const auto& form : kja_formstance::table.pose)
        for (const auto& p : form) rows += int(p.rows.size());
    kja_formstance::player_sample = formstance01_player;
    kja_formstance::npc_sample = formstance01_npc;
    kja_formstance::changed = formstance01_change;
    log("FORMSTANCE config enabled=%d npc=%d in_ms=%.0f out_ms=%.0f loaded=%d rows=%d file=kja_form_stances.ini reason=%s form_source=SABERFORMS_current data=original_K2_rows",
        int(c.enabled), int(c.npc), c.in_ms, c.out_ms, int(loaded), rows, reason.c_str());
}

} // anonymous namespace: matches the bridge root forward declaration
