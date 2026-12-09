// Included inside the bridge namespace right BEFORE camera_native_FPV01_v003.h (camera_begin_CAM01 calls
// fpweap02_frame/fpweap02_view). Pure logic: first_person_weapon_FPWEAP02_v001.h. Every native read here is game-thread
// + SEH guarded. Seams: pose_stream.fp_arms (kja_pose::Runtime, world targets for this render frame);
// camera_begin_CAM01 (per-frame update
// + visual kick); VFX01 blaster02_fire chain (recoil), fp_swing (melee ATTACK), fp_converge (visual bolt from the
//   muzzle).
// KjaBeforeCullBody after update_dependents (barrel axis measurement); fpv02_pass_begin (arms path seen this frame).
kja_fpweap02::Runtime fpweap02;
// Immutable configured family baselines; select once per paired FP frame.
kja_fpweap02::Config fpweap02_cfg_base, fpweap02_cfg_w;
bool fpweap02_has_w = false;
void fpweap02_configure_w(const wchar_t* ini);
void fpweap02_select_body_rows();
void fpweap02_restore_w_rows(kja_pose::ArmOverride&, const kja_pose::ArmOverride&);
// Scoped FPBODYANIM native-readback sample owner; definitions below this unit.
bool fpbodyanim01_scope();
void fpbodyanim01_configure(const wchar_t*);
void fpsuper01_fire(const kja_vfx_event&, const kja_loadout&);
bool fpsuper01_scope();
void fpsuper01_configure(const wchar_t*);
void fpsuper01_stop();
void fpsuper01_off();
void fpsuper01_frame(const kja_fpweap02::Input&, const kja_ja_block&);
void fpbodyanim01_frame(const kja_fpweap02::Input&, const kja_ja_block&);
void fpbodyanim01_apply(kja_pose::ArmOverride&);
double fphuman_lower_m = 0; // current paired FPWEAP02 frame only
uint32_t fpweap02_arms_frame = 0xffffffffu;
bool fpweap02_arms_ok = false; // FPV02 draw pass of the FP body: arms path qualified
uint32_t fpweap02_jframe = 0;  // the JA block (camera) the current targets were solved with
unsigned fpweap02_measures = 0, fpweap02_measure_faults = 0, fpweap02_overrides = 0, fpweap02_kicks = 0;
uint64_t fpweap02_probe_ms = 0;
int fpweap02_last_state = -1, fpweap02_last_family = -1;
bool fpweap02_last_gate = false;
kja_fpweap02::Gate fpweap02_reason = kja_fpweap02::Gate::layer_off;
unsigned fpweap02_gate_drops[12]{};
uint64_t fpweap02_suspend_log_ms = 0;
unsigned fpweap02_log_suppressed = 0;
bool fpweap02_last_melee_blocked = false;
void fpweap02_arms_seen(bool arms) {
    fpweap02_arms_frame = frame;
    fpweap02_arms_ok = arms;
}
// The layer is live only for frames it was solved in (3P frames or a skipped camera_begin never keep a stale
// pose/kick).
bool fpweap02_live() {
    return !fpvm01_exclusive() && fpweap02.presenting && frame - fpweap02.frame <= 1u;
}
// The first failing condition.
kja_fpweap02::Gate fpweap02_gate() {
    using G = kja_fpweap02::Gate;
    if (!fpweap02.cfg.enabled) return G::layer_off;
    if (!fpv01_render || !native_enabled || !shared) return G::not_first_person;
    if (!control.active || output.player_owner != KJA_OWNER_JA || kja_script_blocked(&output)) return G::not_live;
    if (host.paused || host.gui) return G::paused_or_gui;
    if (!pose_stream.enabled || pose_stream.faulted || !pose_stream.lease.owned) return G::pose;
    if (frame - fpweap02_arms_frame > 2u) return G::arms_stale;
    if (!fpweap02_arms_ok) return G::arms0; // FPV03P arms=0 (e.g. PMBAM, a pose_cache frame): never a floating weapon
    if (fpv08_gui_open() || fpv08_keep_now() || (fpc_prekeep && fpc_prekeep_frame == frame))
        return G::keep; // K2 GUI / FPCONT01 keep
    if (kja_playdroid_native::controlled()) return G::droid;
    return (polled_equipment.flags & KJA_EQUIP_VALID) != 0 ? G::ok : G::equipment;
}
double fpweap02_arm_length(int side) {
    const auto* m = pose_stream.cache.map;
    if (!m) return 0;
    const auto& l = m->limbs[side ? 3 : 1];
    if (l.leg || l.a < 0 || l.b < 0 || l.e < 0 || l.a >= m->count || l.b >= m->count || l.e >= m->count) return 0;
    return kja_pose::length(m->entries[l.b].bind.p - m->entries[l.a].bind.p) +
           kja_pose::length(m->entries[l.e].bind.p - m->entries[l.b].bind.p);
}
#include "fp_ads_native_v001.inl" // FP sight look-through, [fp_ads] enabled (default 0)
void fpweap02_report(bool gate) {
    const auto& rt = fpweap02;
    const int st = int(rt.pres.state()), fam = int(rt.pres.shown.family);
    if (st != fpweap02_last_state || fam != fpweap02_last_family || gate != fpweap02_last_gate) {
        // The skipped count rides on the next line. Every other edge logs at once.
        const bool suspend_edge =
            st == int(kja_fpweap02::State::suspended) || fpweap02_last_state == int(kja_fpweap02::State::suspended);
        const uint64_t now = GetTickCount64();
        if (suspend_edge && fpweap02_suspend_log_ms && now - fpweap02_suspend_log_ms < 500)
            ++fpweap02_log_suppressed;
        else {
            if (suspend_edge) fpweap02_suspend_log_ms = now;
            log("FPWEAP02 state=%s family=%s loadout_family=%s gate=%d reason=%s right=%08x left=%08x w=%.2f raises=%u lowers=%u attacks=%u suspends=%u resumes=%u resume_swaps=%u suppressed=%u",
                kja_fpweap02::state_name(rt.pres.state()), kja_fpweap02::family_name(rt.pres.shown.family),
                kja_fpweap02::family_name(rt.family), int(gate), kja_fpweap02::gate_name(fpweap02_reason),
                rt.pres.shown.right, rt.pres.shown.left, rt.pres.weight(), rt.pres.raises, rt.pres.lowers,
                rt.pres.attacks, rt.pres.suspends, rt.pres.resumes, rt.pres.resume_swaps, fpweap02_log_suppressed);
            fpweap02_log_suppressed = 0;
        }
        fpweap02_last_state = st;
        fpweap02_last_family = fam;
        fpweap02_last_gate = gate;
        fpweap02_probe_ms = 0;
    }
    if (rt.melee_blocked != fpweap02_last_melee_blocked) {
        fpweap02_last_melee_blocked = rt.melee_blocked;
        if (rt.melee_blocked)
            log("FPWEAP02 melee presentation off: vfx01=%d fault=%d (no player SWING events for the ATTACK fade; JA's FP swings stay visible)",
                int(vfx01.enabled), int(vfx01.faulted));
    }
    if (!rt.cfg.log || !rt.presenting) return;
    const uint64_t now = GetTickCount64();
    if (fpweap02_probe_ms && now - fpweap02_probe_ms < 1000) return;
    fpweap02_probe_ms = now;
    const auto& s = rt.solve_out;
    const double arm = fpweap02_arm_length(1);
    const double reach = arm > 1e-6 ? kja_pose::length(s.grip_cam - s.root_cam) / arm : 0;
    char muzzle[48];
    if (s.muzzle_ok)
        sprintf_s(muzzle, "(%+.2f,%+.2f)", s.muzzle_ndc[0], s.muzzle_ndc[1]);
    else
        strcpy_s(muzzle, "none");
    log("FPWEAP02 probe family=%s state=%s w=%.2f raise=%.2f grip_cam=(%.3f,%.3f,%.3f) grip_ndc=(%+.2f,%+.2f) muzzle_ndc=%s barrel_cam=(%.2f,%.2f,%.2f) reach=%.2f arm_m=%.3f axis_r=%s/%s/%.3f/off%.1fdeg axis_l=%s kick=%.2fdeg recoil_up=%.2fdeg sway=%.2f/%.2fdeg overrides=%u kicks=%u",
        kja_fpweap02::family_name(rt.pres.shown.family), kja_fpweap02::state_name(rt.pres.state()), rt.pres.weight(),
        rt.pres.raise(), s.grip_cam.x, s.grip_cam.y, s.grip_cam.z, s.grip_ndc[0], s.grip_ndc[1], muzzle, s.barrel_cam.x,
        s.barrel_cam.y, s.barrel_cam.z, reach, arm, rt.axis[1].valid ? rt.axis[1].hook : "none",
        rt.axis[1].valid ? rt.axis[1].method : "-", rt.axis[1].muzzle_m, rt.axis[1].offset_deg,
        rt.axis[0].valid ? rt.axis[0].hook : "none", rt.off.cam_pitch / kja_fpweap02::deg,
        rt.off.recoil_up / kja_fpweap02::deg, rt.off.eye_yaw / kja_fpweap02::deg, rt.off.eye_pitch / kja_fpweap02::deg,
        fpweap02_overrides, fpweap02_kicks);
}
// camera_begin_CAM01, first person only: one update per rendered camera, with the projection just solved.
void fpweap02_frame(const kja_ja_block& j, float vfov, float aspect) {
    if (!fpweap02.cfg.enabled) return;
    fpweap02_select_body_rows(); // Absent _w keys or non-Wookiee map = original family rows
    kja_fpweap02::Input in{};
    fpweap02_reason = fpweap02_gate();
    in.gate = fpweap02_reason == kja_fpweap02::Gate::ok;
    in.swing_events = vfx01.enabled && !vfx01.faulted;
    const bool eq = (polled_equipment.flags & KJA_EQUIP_VALID) != 0;
    in.right_class = eq ? polled_equipment.right.weapon_class : KJA_W_NONE;
    in.left_class = eq ? polled_equipment.left.weapon_class : KJA_W_NONE;
    in.right_object = eq ? polled_equipment.right.object_id : 0;
    in.left_object = eq ? polled_equipment.left.object_id : 0;
    in.cam.pos = {j.cam_pos_k2.x, j.cam_pos_k2.y, j.cam_pos_k2.z};
    in.cam.fwd = {j.cam_forward.x, j.cam_forward.y, j.cam_forward.z};
    in.cam.left = {j.cam_left.x, j.cam_left.y, j.cam_left.z};
    in.cam.up = {j.cam_up.x, j.cam_up.y, j.cam_up.z};
    in.body_aim = kja_freelook_bridge02::enabled;
    in.aim = in.cam;
    if (in.body_aim) {
        const double y = j.view_yaw_k2, p = j.view_pitch_deg * kja_fpweap02::deg;
        in.aim.fwd = {cos(p) * cos(y), cos(p) * sin(y), -sin(p)};
        in.aim.left = {-sin(y), cos(y), 0};
        in.aim.up = {sin(p) * cos(y), sin(p) * sin(y), cos(p)};
    }
    in.velocity = {j.velocity_k2.x, j.velocity_k2.y, j.velocity_k2.z};
    in.on_ground = (j.flags & KJA_JA_ON_GROUND) != 0;
    in.torso_anim = j.torso_anim;
    in.vfov_deg = vfov;
    in.aspect = aspect;
    in.now = double(kja::now()) / double(kja::frequency());
    in.units_per_m = shared && shared->units_per_metre > 0 ? shared->units_per_metre : 36.;
    in.frame = frame;
    in.drawn = input02_drawn;
    in.paused = host.paused || host.gui;
    in.owner =
        (uint64_t(module_rt.epoch) << 32) ^ uint64_t(polled_equipment.player_id) ^ uint64_t(polled_equipment.revision);
    if (!in.owner) in.owner = 1;
    in.flourish_request = fp10_flourish_request;
    in.stationary = in.on_ground && kja_pose::length(in.velocity) < .01;
    if (!kja_fpweap02::valid(in.cam) && in.gate) {
        in.gate = false;
        fpweap02_reason = kja_fpweap02::Gate::camera;
    }
    if (!in.gate) ++fpweap02_gate_drops[int(fpweap02_reason) < 12 ? int(fpweap02_reason) : 0];
    fpweap02.arm_m = fpweap02_arm_length(1); // Species scale (fp_present_ref_arm_m)
    kja_fpbodyanim::owns_handling = in.gate && fpbodyanim01_scope();
    kja_fpbodyanim::owns_move = kja_fpbodyanim::owns_handling && kja_fpbodyanim::config.move_on;
    kja_fpbodyanim::owns_breath = kja_fpbodyanim::owns_handling && kja_fpbodyanim::config.idle_on;
    fpweap02.update(in);
    fpweap02_jframe = j.frame;
    fp327::timed(fp327::body_clip, [&] { return fpbodyanim01_frame(in, j); });
    fpsuper01_frame(in, j);
    fphuman_lower_m =
        2 * kja_fphuman::lower_fraction * fpweap02.solve_out.aim_grip_z * std::tan(vfov * kja_fpweap02::deg * .5);
    fpweap02_report(in.gate);
}
// camera_begin_CAM01 for a non-first-person camera: drop the layer at once to HOLSTERED (no stale kick, recoil or
// converge; the next first-person entry draws the weapon again). Gate drops inside first person only suspend.
void fpweap02_off() {
    fpsuper01_off();
    kja_fpbodyanim::owns_move = kja_fpbodyanim::owns_handling = kja_fpbodyanim::owns_breath = false;
    kja_fpbodyanim::motion.reset();
    if (fpweap02.presenting || fpweap02.pres.base != kja_fpweap02::State::holstered) {
        fpweap02.drop(frame);
        fpweap02_report(false);
    }
}
// The visual camera kick (identity unless presenting). True = j now holds the kicked view; camera_begin_CAM01 writes
// its quaternion to camera+0xB4 AND the 0xA32A70 view override. JA aim is untouched.
bool fpweap02_view(kja_ja_block& j) {
    if (!fpweap02_live() || fpweap02.frame != frame) return false;
    const auto& v = fpweap02.view;
    if (fpweap02.off.cam_pitch == 0 && fpweap02.off.cam_roll == 0) return false;
    j.cam_forward = {float(v.fwd.x), float(v.fwd.y), float(v.fwd.z)};
    j.cam_left = {float(v.left.x), float(v.left.y), float(v.left.z)};
    j.cam_up = {float(v.up.x), float(v.up.y), float(v.up.z)};
    ++fpweap02_kicks;
    return true;
}
// QW5 proof: the first-person HUD stack from live state, one line per change. Silent while both FPWEAP02 and DROIDEYE01
// are at their rollback values.
char fpweap02_hud_last[96]{};
void fpweap02_hud_proof() {
    if (!fpweap02.cfg.enabled && !kja_hud02::runtime.underlay) return;
    const bool droid = kja_hud02::runtime.underlay && kja_playdroid_native::controlled();
    const auto s = kja_fpweap02::fp_hud_stack(kja_fpv01::wants_hud(), kja_fpv01::hud.subset != nullptr, droid,
                                              kja_hud02::runtime.overlay != nullptr);
    char text[96];
    kja_fpweap02::hud_stack_text(s, text, sizeof(text));
    if (!strcmp(text, fpweap02_hud_last)) return;
    strcpy_s(fpweap02_hud_last, text);
    log("FPWEAP01 hud stack=%s minimal_kotor=%d first_person_hud=%d jka_hud=never(JA window hidden) weapon_hud_widgets=0",
        text, int(s.minimal), int(kja_fpv01::hud.keep));
}
// kja_pose::Runtime::fp_arms: world targets for this render frame, only for the JA block the camera was solved with.
// FPANIM02 FPGRIP01: per weapon MODEL hand contacts (fp_grip_FPGRIP01_v001.h). The model resref of each weapon object
// comes from CSWCItem+0x128 (the FPWEAPON01 capture read; CreateItem copies the effective resource there). Rows apply
// only while FPWEAP02 presents with a measured "hook" axis on that side; anything else leaves the override exactly as
// FPRIFLE01 built it.
bool fpgrip01_receiver = true; // FPPOLISH1 D: qualified alias data belongs to the receiving pose map
uint32_t fpgrip01_epoch = 0;
char fpgrip01_model[2][17]{};
uint32_t fpgrip01_obj[2]{};
char fpgrip01_last[200]{};
unsigned fpgrip01_applies = 0, fpgrip01_rows_used = 0, fpgrip01_lookups_failed = 0;
// Resolve the weapon through the wearer hand slot of that side (the INPUT02b / FPWEAPON01 route), ids compared masked.
bool fpgrip01_model_of(uint32_t obj, char* out, int side) {
    out[0] = 0;
    if (!obj) return false;
    __try {
        uintptr_t it = 0;
        const auto client = kja_vfx_native::client();
        const auto pc = client ? kja_vfx_native::creature(client) : 0;
        for (int pass = 0; pc && pass < 2 && !it; ++pass) {
            const int mask = ((side == 1) != (pass == 1)) ? 0x10 : 0x20; // this hand first (1 = right), then the other
            const uint32_t id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t, int)>(0x76e610)(pc, mask);
            if (!id || (id & 0x7fffffffu) != (obj & 0x7fffffffu)) continue;
            it = kja_vfx_native::item(client, id);
        }
        if (!it || !pc || (*reinterpret_cast<const uint32_t*>(it + 0x14) & 0x7fffffffu) != (obj & 0x7fffffffu) ||
            (*reinterpret_cast<const uint32_t*>(it + 0x160) & 0x7fffffffu) !=
                (*reinterpret_cast<const uint32_t*>(pc + 4) & 0x7fffffffu))
            return false;
        memcpy(out, reinterpret_cast<const void*>(it + 0x128), 16);
        out[16] = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out[0] = 0;
        return false;
    }
    for (int k = 0; k < 16 && out[k]; ++k) {
        char c = out[k];
        if (c >= 'A' && c <= 'Z')
            out[k] = char(c + 32);
        else if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) {
            out[0] = 0;
            return false;
        }
    }
    return out[0] != 0;
}
void fpgrip01_track() {
    if (!kja_fpgrip::enabled) return;
    if (fpgrip01_epoch != module_rt.epoch) {
        fpgrip01_epoch = module_rt.epoch;
        for (int s = 0; s < 2; ++s) {
            fpgrip01_obj[s] = 0;
            fpgrip01_model[s][0] = 0;
        }
    }
    for (int s = 0; s < 2; ++s) {
        const uint32_t obj = fpweap02.axis_object[s];
        if (obj == fpgrip01_obj[s] && (!obj || fpgrip01_model[s][0])) continue;
        fpgrip01_obj[s] = obj;
        if (!fpgrip01_model_of(obj, fpgrip01_model[s], s) && obj) ++fpgrip01_lookups_failed;
    }
}
void fpgrip01_put(kja_pose::ArmAuthored& a, const char* map_name, const kja_fpgrip::Row& r, const char* name,
                  const kja_pose::T& t) {
    // family rows authored for another body never apply here (fprifle01_apply would skip the whole side otherwise)
    if (a.valid && !kja_pose::fprifle01_prefix(map_name, a.body)) a = kja_pose::ArmAuthored{};
    if (!a.valid) {
        a = kja_pose::ArmAuthored{};
        a.valid = true;
        strncpy_s(a.body, fpgrip01_receiver ? map_name : r.body,
                  _TRUNCATE); // FPPOLISH1 D: prevent donor-prefix rejection and per-node clearing
    }
    const bool fpj = kja_fpj::reserved(name);
    if (fpj) {
        for (int k = 0; k < a.jn; ++k)
            if (!_stricmp(a.jname[k], name)) {
                a.jlocal[k] = t;
                return;
            }
        if (a.jn < 4) {
            strcpy_s(a.jname[a.jn], name);
            a.jlocal[a.jn++] = t;
        }
        return;
    }
    for (int k = 0; k < a.n; ++k)
        if (!_stricmp(a.name[k], name)) {
            a.local[k] = t;
            return;
        }
    if (a.n < 12) {
        strcpy_s(a.name[a.n], name);
        a.local[a.n++] = t;
    }
}
kja_pose::T fpgrip01_t(const double* q, const double* p) {
    kja_pose::T t = kja_pose::quaternion(q[0], q[1], q[2], q[3]);
    t.p = {p[0], p[1], p[2]};
    return t;
}
void fpgrip01_apply(kja_pose::ArmOverride& o) {
    if (!kja_fpgrip::enabled || kja_fpgrip::table.empty()) return;
    const auto* map = pose_stream.cache.map;
    const char* mn = map && map->name ? map->name : "";
    const auto fam = fpweap02.pres.shown.family;
    const bool two = kja_fpweap02::two_handed(fam), dual = fam == kja_fpweap02::Family::dual;
    char verdict[2][40]{};
    const kja_fpgrip::Row* used[3]{};
    auto hooked = [&](int s) { return fpweap02.axis[s].valid && !strcmp(fpweap02.axis[s].method, "hook"); };
    auto weapon_side = [&](int s, char key) { // r: right weapon / right hand, l: left weapon / left hand (dual)
        const kja_fpgrip::Row* r = kja_fpgrip::find(mn, fpgrip01_model[s], key);
        if (!r) {
            strcpy_s(verdict[s], fpgrip01_model[s][0] ? "no_row" : "no_model");
            return (const kja_fpgrip::Row*)nullptr;
        }
        if (fpgrip01_obj[s] != fpweap02.axis_object[s] || !o.use[s] || !o.rotate[s] || !hooked(s)) {
            strcpy_s(verdict[s], !hooked(s) ? "wait_hook_axis" : "arm_unused");
            return (const kja_fpgrip::Row*)nullptr;
        }
        const kja_pose::V aim = o.aim[s], up = o.aim_up[s], sx = kja_pose::cross(aim, up);
        if (r->has_shift) o.hand[s] = o.hand[s] + aim * r->shift[1] + up * r->shift[2] + sx * r->shift[0];
        if (r->has_hook) fpgrip01_put(o.authored[s], mn, *r, s ? "rhand" : "lhand", fpgrip01_t(r->hook_q, r->hook_p));
        for (int k = 0; k < r->n; ++k)
            fpgrip01_put(o.authored[s], mn, *r, r->nodes[k].name, fpgrip01_t(r->nodes[k].q, r->nodes[k].p));
        strcpy_s(verdict[s], "row");
        return r;
    };
    used[0] = weapon_side(1, 'r');
    if (dual)
        used[1] = weapon_side(0, 'l');
    else if (two) {
        const kja_fpgrip::Row* r = kja_fpgrip::find(mn, fpgrip01_model[1], 's');
        if (!r)
            strcpy_s(verdict[0], fpgrip01_model[1][0] ? "no_support_row" : "no_model");
        else if (!used[0] || !o.use[0] || !o.use[1] || !o.rotate[1] || !hooked(1))
            strcpy_s(verdict[0], "wait_hook_axis");
        else {
            const kja_pose::V aim = o.aim[1], up = o.aim_up[1], sx = kja_pose::cross(aim, up);
            if (r->has_support) {
                o.hand[0] = o.hand[1] + aim * r->support[1] + up * r->support[2] + sx * r->support[0];
                o.fitted_support = true;
            }
            if (r->has_axes) {
                o.rotate[0] = true;
                o.barrel[0] = {r->axis_b[0], r->axis_b[1], r->axis_b[2]};
                o.up[0] = {r->axis_u[0], r->axis_u[1], r->axis_u[2]};
                o.aim[0] = aim;
                o.aim_up[0] = up;
            }
            for (int k = 0; k < r->n; ++k)
                fpgrip01_put(o.authored[0], mn, *r, r->nodes[k].name, fpgrip01_t(r->nodes[k].q, r->nodes[k].p));
            strcpy_s(verdict[0], "support_row");
            used[2] = r;
        }
    } else
        strcpy_s(verdict[0], "-");
    if (used[0] || used[1] || used[2]) {
        ++fpgrip01_applies;
    }
    char line[200];
    sprintf_s(line, "body=%.32s family=%s right=%s/%s left=%s/%s", mn[0] ? mn : "<none>",
              kja_fpweap02::family_name(fam), fpgrip01_model[1][0] ? fpgrip01_model[1] : "-", verdict[1],
              dual ? (fpgrip01_model[0][0] ? fpgrip01_model[0] : "-") : (two ? "support" : "-"), verdict[0]);
    if (strcmp(line, fpgrip01_last)) {
        strcpy_s(fpgrip01_last, line);
        const kja_fpgrip::Row* r = used[0];
        log("FPGRIP01 apply %s hook_r=(%.4f,%.4f,%.4f) shift_r=(%.3f,%.3f,%.3f) nodes_r=%d support=(%.3f,%.3f,%.3f)",
            line, r ? r->hook_p[0] : 0., r ? r->hook_p[1] : 0., r ? r->hook_p[2] : 0., r ? r->shift[0] : 0.,
            r ? r->shift[1] : 0., r ? r->shift[2] : 0., r ? r->n : 0, used[2] ? used[2]->support[0] : 0.,
            used[2] ? used[2]->support[1] : 0., used[2] ? used[2]->support[2] : 0.);
        if (used[0]) ++fpgrip01_rows_used;
    }
}
bool fpweap02_arms(const kja_ja_block& paired, uint32_t render_frame, kja_pose::ArmOverride& world) {
    if (!fpweap02_live() || fpweap02.frame != render_frame || paired.frame != fpweap02_jframe ||
        !(fpweap02.solve_out.weight > 0))
        return false;
    kja_fpweap02::to_override(fpweap02.solve_out, fpweap02.axis, world);
    const auto wook_authored = world;
    fpgrip01_apply(world);
    fpweap02_restore_w_rows(world, wook_authored);
    // FPHUMAN: all FPV03P native bodies; exact heavy-model lookup only. Recipe viewmodels never enter fpweap02_live,
    // and saved explicit grip rows win.
    const auto* map = pose_stream.cache.map;
    const auto* row = map ? kja_fpfix_grips::find(map->name) : nullptr;
    const int model = kja_fphuman::model_index(fpgrip01_model[1]);
    const bool hooked = fpweap02.axis[1].valid && !strcmp(fpweap02.axis[1].method, "hook");
    const bool heavy = fpweap02.pres.shown.family == kja_fpweap02::Family::heavy ||
                       fpweap02.pres.shown.family == kja_fpweap02::Family::repeater;
    const bool current = kja_fpgrip::enabled && fpgrip01_obj[1] == fpweap02.axis_object[1];
    if (current && heavy && hooked && row && model >= 0 && std::isfinite(fphuman_lower_m) && fphuman_lower_m >= 0 &&
        fphuman_lower_m <= .5) {
        const auto* primary = kja_fpgrip::find(map->name, fpgrip01_model[1], 'r');
        const auto* support = kja_fpgrip::find(map->name, fpgrip01_model[1], 's');
        const auto down = fpweap02.aim_view.up * (-fphuman_lower_m);
        const bool applied = kja_fphuman::apply(world, row, model, primary, support, down);
        if (applied && fpgrip01_receiver && world.authored[0].valid)
            strncpy_s(world.authored[0].body, map->name, _TRUNCATE); // FPPOLISH1 D
        static const kja_fphuman::BodyRow* last = nullptr;
        static int last_model = -1;
        static bool last_applied = false;
        if (row != last || model != last_model || applied != last_applied) {
            last = row;
            last_model = model;
            last_applied = applied;
            log("FPHUMAN overhand body=%s model=%s applied=%d lower_m=%.4f primary_contact=preserved aim=preserved native_review=pending",
                row->body, fpgrip01_model[1], int(applied), fphuman_lower_m);
        }
    }
    fp327::timed(fp327::body_clip, [&] {
        return fpbodyanim01_apply(world);
    }); // FPBODYANIM: after saved contacts, before current-pose muzzle sampling
    fpads57::apply(world, render_frame, paired.frame);
    ++fpweap02_overrides;
    return true; // FPANIM02 FPGRIP01 + FPHUMAN
}
// VFX01 hooks (game thread, inside vfx01.tick).
void fpweap02_fire(const kja_vfx_event& e, const kja_loadout& gear) {
    if (e.owner == gear.player_id && fpweap02_live()) {
        const bool tagged = (e.reserved2 & 0xfff00000u) == 0xf1a00000u;
        const uint32_t m =
            tagged ? (e.reserved2 & 15u) : (kja_blaster_native::mode_enabled ? kja_blaster_native::modes.selected : 0u);
        const unsigned ch = tagged ? ((e.reserved2 >> 4) & 15u) : 0u; // The shot's own mode + charge
        kja_fpweap02_mode::gain = m == kja_blaster::Rapid    ? .6
                                  : m == kja_blaster::Power  ? 1.0 + .35 * double(ch < 1 ? 3 : ch)
                                  : m == kja_blaster::Sniper ? 1.25
                                                             : 1.0;
        kja_fpweap02_mode::recover = m == kja_blaster::Rapid ? 1.6 : m == kja_blaster::Power ? .8 : 1.0;
        fpweap02.shot();
        if (kja_fpsuper::fire) fpsuper01_fire(e, gear);
    }
}
void fpweap02_swing(const kja_vfx_event&) {
    if (fpweap02_live()) fpweap02.swing(double(kja::now()) / double(kja::frequency()));
}
bool fpweap02_converge(const kja_vfx_event& e, const kja_vec3& muzzle, kja_vec3& velocity, kja_vec3& offset,
                       float& conv) {
    if (!fpweap02_live() || !fpweap02.converge_on()) return false;
    kja_pose::V v{velocity.x, velocity.y, velocity.z}, off{};
    if (!kja_fpweap02::converge_velocity({e.position.x, e.position.y, e.position.z}, {muzzle.x, muzzle.y, muzzle.z}, v,
                                         fpweap02.cfg.converge_m, off))
        return false;
    velocity = {float(v.x), float(v.y), float(v.z)};
    offset = {float(off.x), float(off.y), float(off.z)};
    conv = float(fpweap02.cfg.converge_m);
    ++fpweap02.converged;
    return true;
}
// KjaBeforeCullBody, right after update_dependents(root_gob): the hand (live Parts, gob world) and the native muzzle
// hook (VFX01's muzzle: body rbullet/lbullet, else the weapon item's bullethook, with its world quaternion) give the
// hand-local barrel axis once per weapon object. At most 40 failed hook lookups per object; waiting for a still hand is
// not a failure. No effect until measured (the hand keeps JA's rotation meanwhile).
void fpweap02_measure() {
    fpads57::measure();
    if (fpweap02.cfg.enabled && fpv01_render) fpgrip01_track(); // FPANIM02 FPGRIP01: model resref per weapon object
    if (!fpweap02.cfg.enabled || !fpv01_render || !root_gob || pose_stream.cache.gob != root_gob) return;
    if (!pose_stream.state || (strcmp(pose_stream.state, "written") && strcmp(pose_stream.state, "blended"))) {
        fpweap02.sampler[0].miss();
        fpweap02.sampler[1].miss();
        return;
    }
    for (int side = 0; side < 2; ++side) {
        const uint32_t obj = fpweap02.axis_object[side];
        auto& sm = fpweap02.sampler[side];
        if (!obj || fpweap02.axis[side].valid || fpweap02.axis_tries[side] >= 40) continue;
        bool resolved = false, ok = false;
        kja_fpweap02::Axis a{};
        kja_pose::T world{};
        double mx = 0, my = 0, mz = 0;
        const char* hook = "none";
        __try {
            const int e = pose_stream.arm_end(side);
            kja_pose::T hand;
            if (e >= 0 && pose_stream.live_model(e, hand)) {
                float q[4];
                kja_vec3 pos{};
                memcpy(q, reinterpret_cast<const void*>(root_gob + 0xb0), sizeof(q));
                pos = *reinterpret_cast<const kja_vec3*>(root_gob + 0xa4);
                kja_pose::T gob = kja_pose::quaternion(q[1], q[2], q[3], q[0]);
                gob.p = {pos.x, pos.y, pos.z};
                world = kja_pose::mul(gob, hand);
                kja_vec3 m{};
                float hq[4] = {1, 0, 0, 0};
                const uintptr_t cc = kja_vfx_native::creature(kja_vfx_native::client());
                if (cc && kja_vfx_native::muzzle(cc, obj, side == 0, m, hook, hq)) {
                    resolved = true;
                    mx = m.x;
                    my = m.y;
                    mz = m.z;
                    const double n =
                        double(hq[0]) * hq[0] + double(hq[1]) * hq[1] + double(hq[2]) * hq[2] + double(hq[3]) * hq[3];
                    kja_pose::T hk = kja_pose::quaternion(hq[1], hq[2], hq[3],
                                                          hq[0]); // Part quaternions are WXYZ (kja_pose::from_native)
                    ok = kja_fpweap02::measure_axis(world, {m.x, m.y, m.z}, hook, a,
                                                    std::isfinite(n) && std::fabs(n - 1) < .02 ? &hk : nullptr);
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ++fpweap02_measure_faults;
            fpweap02.axis_tries[side] = 40;
            sm.miss();
            continue;
        }
        if (!resolved || !ok) {
            sm.miss();
            if (++fpweap02.axis_tries[side] == 40)
                log("FPWEAP02 axis side=%s object=%08x unmeasured after 40 failed lookups (hook=%s): the hand keeps JA's rotation, position presented only",
                    side ? "right" : "left", obj, hook);
            continue;
        }
        kja_fpweap02::Axis accepted{};
        if (sm.feed(frame, world, a, accepted)) {
            fpweap02.axis[side] = accepted;
            ++fpweap02_measures;
            log("FPWEAP02 axis side=%s object=%08x hook=%s method=%s muzzle_m=%.3f bore=(along %.3f, up %.3f, side %.3f) line_offset=%.1fdeg barrel_hand=(%.3f,%.3f,%.3f) up_hand=(%.3f,%.3f,%.3f) hand=(%.3f,%.3f,%.3f) muzzle=(%.3f,%.3f,%.3f) samples=%u moving=%u disagree=%u",
                side ? "right" : "left", obj, accepted.hook, accepted.method, accepted.muzzle_m, accepted.bore_along,
                accepted.bore_up, accepted.bore_side, accepted.offset_deg, accepted.barrel.x, accepted.barrel.y,
                accepted.barrel.z, accepted.up.x, accepted.up.y, accepted.up.z, world.p.x, world.p.y, world.p.z, mx, my,
                mz, sm.samples, sm.moving, sm.disagree);
        }
    }
}
std::string fpweap02_wide(const wchar_t* ini, const wchar_t* key) {
    wchar_t w[160]{};
    GetPrivateProfileStringW(L"kja", key, L"", w, 160, ini);
    char s[160]{};
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s, int(sizeof(s)), nullptr, nullptr);
    return s;
}
double fpweap02_number(const wchar_t* ini, const wchar_t* key, double def, double lo, double hi) {
    const std::string s = fpweap02_wide(ini, key);
    if (s.empty()) return def;
    char* end = nullptr;
    const double v = strtod(s.c_str(), &end);
    return end != s.c_str() && std::isfinite(v) ? std::clamp(v, lo, hi) : def;
}
void fpweap02_configure(const wchar_t* ini) {
    fpads57::configure(ini);
    using kja_fpweap02::Family;
    auto& c = fpweap02.cfg;
    c = kja_fpweap02::Config{};
    c.enabled = GetPrivateProfileIntW(L"kja", L"first_person_weapon_present", 0, ini) != 0;
    {
        const std::string f = fpweap02_wide(ini, L"fp_present_families");
        if (!f.empty()) c.families = kja_fpweap02::parse_families(f.c_str());
    }
    struct G {
        const wchar_t* key;
        Family f;
    };
    const G grips[] = {{L"fp_present_pistol_grip", Family::pistol}, {L"fp_present_dual_grip", Family::dual},
                       {L"fp_present_rifle_grip", Family::rifle},   {L"fp_present_repeater_grip", Family::repeater},
                       {L"fp_present_heavy_grip", Family::heavy},   {L"fp_present_sniper_grip", Family::sniper},
                       {L"fp_present_melee_grip", Family::melee},   {L"fp_present_melee2h_grip", Family::melee2h}};
    unsigned bad = 0;
    const bool dual_key = !fpweap02_wide(ini, L"fp_present_dual_grip").empty();
    for (const auto& g : grips) {
        const std::string s = fpweap02_wide(ini, g.key);
        if (s.empty()) continue;
        kja_pose::V v{};
        if (kja_fpweap02::parse3(s.c_str(), v) && std::fabs(v.x) < 1 && v.y > -.5 && v.y < 1 && v.z > .05 && v.z < 1)
            c.grip[int(g.f)] = v;
        else
            ++bad;
    }
    if (!dual_key)
        c.grip[int(Family::dual)] =
            c.grip[int(Family::pistol)]; // the design: dual = pistol grip, mirrored for the left hand
    const struct {
        const wchar_t* key;
        Family f;
    } fg[] = {{L"fp_present_rifle_foregrip_m", Family::rifle},
              {L"fp_present_repeater_foregrip_m", Family::repeater},
              {L"fp_present_heavy_foregrip_m", Family::heavy},
              {L"fp_present_sniper_foregrip_m", Family::sniper}};
    for (const auto& g : fg) c.foregrip[int(g.f)] = fpweap02_number(ini, g.key, c.foregrip[int(g.f)], 0, .5);
    // The grip row itself must stay above 5 cm, so the seed is a key.
    {
        const struct {
            const wchar_t* key;
            Family f;
        } cf[] = {{L"fp_present_rifle_contact_forward_m", Family::rifle},
                  {L"fp_present_repeater_contact_forward_m", Family::repeater},
                  {L"fp_present_heavy_contact_forward_m", Family::heavy},
                  {L"fp_present_sniper_contact_forward_m", Family::sniper}};
        for (const auto& g : cf)
            c.contact_forward_m[int(g.f)] = fpweap02_number(ini, g.key, c.contact_forward_m[int(g.f)], 0, .5);
        log("FPPOSEAPPLY config v001 contact_forward_m rifle=%.3f repeater=%.3f heavy=%.3f sniper=%.3f heavy_grip=(%.4f,%.4f,%.4f)",
            c.contact_forward_m[int(Family::rifle)], c.contact_forward_m[int(Family::repeater)],
            c.contact_forward_m[int(Family::heavy)], c.contact_forward_m[int(Family::sniper)],
            c.grip[int(Family::heavy)].x, c.grip[int(Family::heavy)].y, c.grip[int(Family::heavy)].z);
    }
    {
        kja_pose::V v{};
        std::string s = fpweap02_wide(ini, L"fp_present_shoulder_1h");
        if (!s.empty()) {
            if (kja_fpweap02::parse3(s.c_str(), v))
                c.shoulder_1h = v;
            else
                ++bad;
        }
        s = fpweap02_wide(ini, L"fp_present_shoulder_2h");
        if (!s.empty()) {
            if (kja_fpweap02::parse3(s.c_str(), v))
                c.shoulder_2h = v;
            else
                ++bad;
        }
        s = fpweap02_wide(ini, L"fp_present_melee_axis");
        if (!s.empty()) {
            if (kja_fpweap02::parse3(s.c_str(), v))
                c.melee_axis = v;
            else
                ++bad;
        }
        s = fpweap02_wide(ini, L"fp_present_melee_up");
        if (!s.empty()) {
            if (kja_fpweap02::parse3(s.c_str(), v))
                c.melee_up = v;
            else
                ++bad;
        }
        s = fpweap02_wide(ini, L"fp_present_melee_tip_ndc");
        double x = 0, y = 0;
        if (!s.empty()) {
            if (kja_fpweap02::parse2(s.c_str(), x, y) && std::fabs(x) <= 1 && std::fabs(y) <= 1) {
                c.melee_tip_x = x;
                c.melee_tip_y = y;
            } else
                ++bad;
        }
    }
    c.converge_m = fpweap02_number(ini, L"fp_present_converge_m", c.converge_m, 2, 100);
    c.cant_deg = fpweap02_number(ini, L"fp_present_cant_deg", c.cant_deg, -20, 20);
    c.reach_pct = fpweap02_number(ini, L"fp_present_reach_pct", c.reach_pct, 50, 99.9);
    c.stretch_pct = fpweap02_number(ini, L"fp_present_arm_stretch_pct", c.stretch_pct, 0, 50);
    c.raise_ms = int(fpweap02_number(ini, L"fp_present_raise_ms", c.raise_ms, 0, 2000));
    c.lower_ms = int(fpweap02_number(ini, L"fp_present_lower_ms", c.lower_ms, 0, 2000));
    c.attack_fade_ms = int(fpweap02_number(ini, L"fp_present_attack_fade_ms", c.attack_fade_ms, 0, 1000));
    c.attack_return_ms = int(fpweap02_number(ini, L"fp_present_attack_return_ms", c.attack_return_ms, 0, 2000));
    c.bolt_converge = GetPrivateProfileIntW(L"kja", L"fp_present_bolt_converge", 1, ini) != 0;
    c.motion_pct = int(fpweap02_number(ini, L"fp_motion_pct", c.motion_pct, 0, 200));
    c.camera_motion_pct = int(fpweap02_number(ini, L"fp_camera_motion_pct", c.camera_motion_pct, 0, 200));
    c.log = GetPrivateProfileIntW(L"kja", L"fp_present_log", 1, ini) != 0;
    // Per-family pose rows (camera space right,down,forward m).
    {
        struct R {
            const wchar_t* f;
            Family fam;
        };
        const R rows[] = {{L"pistol", Family::pistol},     {L"dual", Family::dual},   {L"rifle", Family::rifle},
                          {L"repeater", Family::repeater}, {L"heavy", Family::heavy}, {L"sniper", Family::sniper}};
        auto row = [&](const wchar_t* fam, const wchar_t* what, kja_pose::V& v, bool& has) {
            wchar_t key[64];
            swprintf_s(key, L"fp_present_%s_%s", fam, what);
            const std::string s = fpweap02_wide(ini, key);
            if (s.empty()) return;
            kja_pose::V t{};
            if (kja_fpweap02::parse3(s.c_str(), t) && std::fabs(t.x) < 1.2 && t.y > -1 && t.y < 1.5 && t.z > -1 &&
                t.z < 1.5) {
                v = t;
                has = true;
            } else
                ++bad;
        };
        for (const auto& r : rows) {
            const int i = int(r.fam);
            row(r.f, L"root_r", c.root_r[i], c.has_root_r[i]);
            row(r.f, L"root_l", c.root_l[i], c.has_root_l[i]);
            row(r.f, L"offhand", c.offhand[i], c.has_offhand[i]);
            row(r.f, L"elbow_r", c.elbow_r[i], c.has_elbow_r[i]);
            row(r.f, L"elbow_l", c.elbow_l[i], c.has_elbow_l[i]);
        }
        for (const auto& r : rows) {
            const int i = int(r.fam);
            wchar_t key[64];
            swprintf_s(key, L"fp_present_%s_ref_arm_m", r.f);
            c.ref_arm_fam[i] = fpweap02_number(ini, key, 0, 0, 2);
            swprintf_s(key, L"fp_present_%s_offhand_axes", r.f);
            const std::string s6 = fpweap02_wide(ini, key);
            if (!s6.empty()) {
                double v[6];
                int k = 0;
                const char* p = s6.c_str();
                while (k < 6) {
                    char* e = nullptr;
                    v[k] = strtod(p, &e);
                    if (e == p || !std::isfinite(v[k])) break;
                    ++k;
                    p = e;
                    while (*p == ' ' || *p == ',') ++p;
                }
                const kja_pose::V b{v[0], v[1], v[2]}, u{v[3], v[4], v[5]};
                if (k == 6 && kja_pose::length(b) > .5 && kja_pose::length(u) > .5 &&
                    std::fabs(kja_pose::dot(kja_pose::unit(b), kja_pose::unit(u))) < .2) {
                    c.offhand_barrel[i] = kja_pose::unit(b);
                    c.offhand_up[i] = kja_pose::unit(u);
                    c.has_offhand_axes[i] = true;
                } else
                    ++bad;
            }
        }
        // Authored arm rows (pose_readback_v003). Rotations x,y,z,w (camera space); locals qx,qy,qz,qw,px,py,pz.
        auto nums = [&](const wchar_t* key, double* v, int want) -> bool {
            const std::string s = fpweap02_wide(ini, key);
            if (s.empty()) return false;
            int k = 0;
            const char* p = s.c_str();
            while (k < want) {
                char* e = nullptr;
                v[k] = strtod(p, &e);
                if (e == p || !std::isfinite(v[k])) break;
                ++k;
                p = e;
                while (*p == ' ' || *p == ',') ++p;
            }
            if (k != want) {
                ++bad;
                return false;
            }
            return true;
        };
        unsigned authored_rows = 0, joint_rows = 0;
        for (const auto& r : rows) {
            const int fi = int(r.fam);
            wchar_t key[80];
            swprintf_s(key, L"fp_present_%s_authored_body", r.f);
            const std::string body = fpweap02_wide(ini, key);
            for (int sd = 0; sd < 2; ++sd) {
                const wchar_t sc = sd ? L'r' : L'l';
                auto& a = c.authored[fi][sd];
                a = {};
                double v[7];
                swprintf_s(key, L"fp_present_%s_bicep_rot_%c", r.f, sc);
                const bool b1 = nums(key, v, 4);
                kja_pose::T qb = b1 ? kja_pose::quaternion(v[0], v[1], v[2], v[3]) : kja_pose::T{};
                swprintf_s(key, L"fp_present_%s_forearm_rot_%c", r.f, sc);
                const bool b2 = nums(key, v, 4);
                kja_pose::T qf = b2 ? kja_pose::quaternion(v[0], v[1], v[2], v[3]) : kja_pose::T{};
                if (b1 && b2) {
                    a.roll = true;
                    a.bicep = qb;
                    a.forearm = qf;
                }
                const char* names[8] = {sd ? "rbicepl_g" : "lbicepl_g", sd ? "rfur" : "lfurn",
                                        sd ? "rafngrb_g" : "lafngrb_g", sd ? "rafngrt_g" : "lafngrt_g",
                                        sd ? "rcfngrb_g" : "lcfngrb_g", sd ? "rcfngrt_g" : "lcfngrt_g",
                                        sd ? "rthumbb_g" : "lthumbb_g", sd ? "rthumbt_g" : "lthumbt_g"};
                const wchar_t* tags[8] = {L"ua_local", L"fa_local", L"fngr_ab", L"fngr_at",
                                          L"fngr_cb",  L"fngr_ct",  L"fngr_tb", L"fngr_tt"};
                for (int k = 0; k < 8; ++k) {
                    swprintf_s(key, L"fp_present_%s_%s_%c", r.f, tags[k], sc);
                    if (!nums(key, v, 7)) continue;
                    kja_pose::T t = kja_pose::quaternion(v[0], v[1], v[2], v[3]);
                    t.p = {v[4], v[5], v[6]};
                    strcpy_s(a.name[a.n], names[k]);
                    a.local[a.n++] = t;
                }
                for (int k = 0; k < 4; ++k) {
                    swprintf_s(key, L"fp_present_%s_%s_%c", r.f, kja_fpj::row_tag[k], sc);
                    if (!nums(key, v, 7)) continue; // FPJOINT01 ring/pinky
                    kja_pose::T t = kja_pose::quaternion(v[0], v[1], v[2], v[3]);
                    t.p = {v[4], v[5], v[6]};
                    strcpy_s(a.jname[a.jn], kja_fpj::joint_name[sd * 4 + k]);
                    a.jlocal[a.jn++] = t;
                    ++joint_rows;
                }
                if (a.roll || a.n || a.jn) {
                    a.valid = true;
                    strncpy_s(a.body, body.c_str(), _TRUNCATE);
                    ++authored_rows;
                }
            }
        }
        log("FPRIFLE01 authored arm rows=%u (v003; 0 = v002 behaviour)", authored_rows);
        kja_fpj::logger = log;
        kja_fpj::enabled = GetPrivateProfileIntW(L"kja", L"fp_joint01", 0, ini) != 0;
        unsigned rest_rows = 0;
        for (int k = 0; k < kja_fpj::joint_count; ++k) {
            wchar_t key[64];
            swprintf_s(key, L"fp_joint01_rest_%hs", kja_fpj::joint_name[k]);
            double v[7];
            kja_fpj::rest_ok[k] = false;
            if (!nums(key, v, 7)) continue;
            const double qn = v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3];
            if (std::fabs(qn - 1) > 1e-3 || std::fabs(v[4]) > 1 || std::fabs(v[5]) > 1 || std::fabs(v[6]) > 1) {
                ++bad;
                continue;
            }
            for (int i = 0; i < 7; ++i) kja_fpj::rest_row[k][i] = float(v[i]);
            kja_fpj::rest_ok[k] = true;
            ++rest_rows;
        }
        log("FPJOINT01 config fp_joint01=%d rest_rows=%u/8 joint_rows=%u (0 = h26e: fpj_ joints never written; bodies without fpj_ nodes unaffected)",
            int(kja_fpj::enabled), rest_rows, joint_rows);
        c.contact_shoulder = GetPrivateProfileIntW(L"kja", L"fp_present_contact_shoulder", 1, ini) != 0;
        kja_fprifle01::route_enabled = GetPrivateProfileIntW(L"kja", L"fp_flourish_clip_route", 1, ini) != 0;
        kja_fprifle01::moving_ok = GetPrivateProfileIntW(L"kja", L"fp_flourish_while_moving", 1, ini) != 0;
        kja_fprifle01_x::manual_moving = kja_fprifle01::moving_ok;
        kja_fprifle01::queue_s =
            std::clamp(int(GetPrivateProfileIntW(L"kja", L"fp_flourish_queue_ms", 2000, ini)), 0, 5000) / 1000.0;
        c.ref_arm_m = fpweap02_number(ini, L"fp_present_ref_arm_m", 0, 0, 2);
        bool a = false, b = false, e = false;
        row(L"pistol", L"offhand_root", c.pistol_off_root, a);
        row(L"pistol", L"offhand_hand", c.pistol_off_hand, b);
        row(L"pistol", L"offhand_elbow", c.pistol_off_elbow, e);
        c.pistol_offhand = a && b && e;
        unsigned n = 0;
        for (int i = 0; i < kja_fpweap02::family_count; ++i)
            n += c.has_root_r[i] + c.has_root_l[i] + c.has_offhand[i] + c.has_elbow_r[i] + c.has_elbow_l[i] +
                 c.has_offhand_axes[i] + (c.ref_arm_fam[i] > 0);
        log("FPRIFLE01 pose rows=%u contact_shoulder=%d ref_arm_m=%.3f pistol_offhand=%d flourish clip_route=%d while_moving=%d queue_ms=%d (v002b; 0 rows + contact_shoulder=1 + ref 0 + offhand 0 = v001 pose)",
            n, int(c.contact_shoulder), c.ref_arm_m, int(c.pistol_offhand), int(kja_fprifle01::route_enabled),
            int(kja_fprifle01::moving_ok), int(kja_fprifle01::queue_s * 1000));
    }
    fpweap02.pres.reset();
    fpweap02.motion.reset();
    fpweap02.reset_axes();
    fpweap02_hud_last[0] = 0;
    fpbodyanim01_configure(ini);
    pose_stream.fp_arms = c.enabled ? fpweap02_arms : nullptr;
    fpgrip01_receiver = GetPrivateProfileIntW(L"kja", L"fp_polish_grip_receiver", 1, ini) != 0;
    log("FPPOLISH1 grip_receiver enabled=%d qualified_alias_rows=receiving_map unqualified_robe_rows=not_added",
        int(fpgrip01_receiver));
    {
        kja_fpgrip::enabled = GetPrivateProfileIntW(L"kja", L"fp_grip01", 0, ini) != 0;
        wchar_t tp[MAX_PATH]{}; // FPANIM02 FPGRIP01
        GetPrivateProfileStringW(L"kja", L"fp_grip01_table", L"", tp, MAX_PATH, ini);
        if (!tp[0])
            path(tp, L"kja_fpgrip_FPGRIP01_v001.txt");
        else
            kja_profile_path::resolve(tp, directory);
        const unsigned rows = kja_fpgrip::enabled ? kja_fpgrip::load(tp) : 0u;
        fpgrip01_obj[0] = fpgrip01_obj[1] = 0;
        fpgrip01_model[0][0] = fpgrip01_model[1][0] = 0;
        fpgrip01_last[0] = 0;
        log("FPGRIP01 config fp_grip01=%d rows=%u models=%u bad_lines=%u table=%ls (0 = FPRIFLE01 v004 hands exactly)",
            int(kja_fpgrip::enabled), rows, kja_fpgrip::models, kja_fpgrip::bad_lines, tp);
    }
    const auto& p = c.grip[int(Family::pistol)];
    log("FPWEAP02 config v002 first_person_weapon_present=%d families=0x%03x pistol_grip=(%.2f,%.2f,%.2f) shoulder_1h=(%.2f,%.2f,%.2f) shoulder_2h=(%.2f,%.2f,%.2f) converge_m=%.1f cant_deg=%.1f reach_pct=%.0f stretch_pct=%.0f raise_ms=%d lower_ms=%d attack=%d/%d bolt_converge=%d motion_pct=%d camera_motion_pct=%d melee_axis=%s log=%d bad_keys=%u",
        int(c.enabled), c.families, p.x, p.y, p.z, c.shoulder_1h.x, c.shoulder_1h.y, c.shoulder_1h.z, c.shoulder_2h.x,
        c.shoulder_2h.y, c.shoulder_2h.z, c.converge_m, c.cant_deg, c.reach_pct, c.stretch_pct, c.raise_ms, c.lower_ms,
        c.attack_fade_ms, c.attack_return_ms, int(c.bolt_converge), c.motion_pct, c.camera_motion_pct,
        kja_pose::length(c.melee_axis) > 0 ? "ini" : "none", int(c.log), bad);
    fpweap02_configure_w(ini); // Snapshot after all existing family configuration
}
// Receiver-map rows cannot express grip/root/elbow/aim; use _w@model for all scoped row kinds. Selection is cached by
// equipment identity, model, receiving map and module epoch. No INI reads in steady frames.
struct WookFpMask {
    bool grip = false, offhand = false, root[2]{}, elbow[2]{}, axes = false, aim = false, roll[2]{};
    bool local[2][8]{}, joint[2][4]{};
};
WookFpMask fpweap02_w_mask[kja_fpweap02::family_count]{};
wchar_t fpweap02_w_ini[1024]{};
uint32_t fpweap02_w_epoch = 0, fpweap02_w_object = 0, fpweap02_w_left = 0;
int fpweap02_w_family = -1;
bool fpweap02_w_selected = false, fpweap02_w_logged = false;
char fpweap02_w_model[17]{}, fpweap02_w_map[64]{};
unsigned fpweap02_w_scoped = 0, fpweap02_w_qualified = 0;
const wchar_t* fpweap02_w_tags[8] = {L"ua_local", L"fa_local", L"fngr_ab", L"fngr_at",
                                     L"fngr_cb",  L"fngr_ct",  L"fngr_tb", L"fngr_tt"};
const char* fpweap02_w_node(int sd, int k) {
    static const char* names[2][8] = {
        {"lbicepl_g", "lfurn", "lafngrb_g", "lafngrt_g", "lcfngrb_g", "lcfngrt_g", "lthumbb_g", "lthumbt_g"},
        {"rbicepl_g", "rfur", "rafngrb_g", "rafngrt_g", "rcfngrb_g", "rcfngrt_g", "rthumbb_g", "rthumbt_g"}};
    return names[sd][k];
}
kja_fp365::ProfileKeys fp365_profile;
void fpweap02_w_overlay(kja_fpweap02::Config& c, const char* model, int active, bool qualified) {
    // Only the first overlay of a changed selection checks the file stamp.
    if (!qualified)
        fp365_profile.sync(fpweap02_w_ini, false,
                           [](const wchar_t* key) { return fpweap02_wide(fpweap02_w_ini, key); });
    using kja_fpweap02::Family;
    const wchar_t* families[] = {L"none",  L"pistol", L"dual",  L"rifle",  L"repeater",
                                 L"heavy", L"sniper", L"melee", L"melee2h"};
    for (int i = int(Family::pistol); i <= int(Family::melee2h); ++i) {
        auto& mask = fpweap02_w_mask[i];
        auto value = [&](const wchar_t* suffix) {
            wchar_t key[160]{};
            if (qualified)
                swprintf_s(key, L"fp_present_%s_%s_w@%hs", families[i], suffix, model);
            else
                swprintf_s(key, L"fp_present_%s_%s_w", families[i], suffix);
            auto s = fp365_profile.value(key, [](const wchar_t* k) { return fpweap02_wide(fpweap02_w_ini, k); });
            if (!s.empty()) {
                fpweap02_has_w = true;
                if (i == active) {
                    if (qualified)
                        ++fpweap02_w_qualified;
                    else
                        ++fpweap02_w_scoped;
                }
            }
            return s;
        };
        auto nums = [&](const wchar_t* suffix, double* v, int n) {
            const auto s = value(suffix);
            if (s.empty()) return false;
            const char* p = s.c_str();
            for (int k = 0; k < n; ++k) {
                char* e = nullptr;
                v[k] = strtod(p, &e);
                if (e == p || !std::isfinite(v[k])) return false;
                p = e;
                while (*p == ' ' || *p == ',' || *p == '\t') ++p;
            }
            return *p == 0;
        };
        auto number = [&](const wchar_t* suffix, double& out, double lo, double hi) {
            double v[1];
            if (!nums(suffix, v, 1) || v[0] < lo || v[0] > hi) return false;
            out = v[0];
            return true;
        };
        auto v3 = [&](const wchar_t* suffix, kja_pose::V& out) {
            double v[3];
            if (!nums(suffix, v, 3)) return false;
            out = {v[0], v[1], v[2]};
            return true;
        };
        kja_pose::V g{};
        if (v3(L"grip", g) && std::fabs(g.x) < 1 && g.y > -.5 && g.y < 1 && g.z > .05 && g.z < 1) {
            c.grip[i] = g;
            mask.grip = true;
        }
        if (number(L"foregrip_m", c.foregrip[i], 0, .5)) mask.offhand = true;
        if (number(L"contact_forward_m", c.contact_forward_m[i], 0, .5)) mask.grip = mask.offhand = true;
        if (number(L"ref_arm_m", c.ref_arm_fam[i], 0, 2)) mask.grip = mask.offhand = true;
        auto target = [&](const wchar_t* suffix, kja_pose::V& out, bool& has, bool& flag) {
            kja_pose::V t{};
            if (v3(suffix, t) && std::fabs(t.x) < 1.2 && t.y > -1 && t.y < 1.5 && t.z > -1 && t.z < 1.5) {
                out = t;
                has = flag = true;
            }
        };
        target(L"root_r", c.root_r[i], c.has_root_r[i], mask.root[1]);
        target(L"root_l", c.root_l[i], c.has_root_l[i], mask.root[0]);
        target(L"offhand", c.offhand[i], c.has_offhand[i], mask.offhand);
        target(L"elbow_r", c.elbow_r[i], c.has_elbow_r[i], mask.elbow[1]);
        target(L"elbow_l", c.elbow_l[i], c.has_elbow_l[i], mask.elbow[0]);
        double v[7]{};
        if (nums(L"offhand_axes", v, 6)) {
            kja_pose::V b{v[0], v[1], v[2]}, u{v[3], v[4], v[5]};
            if (kja_pose::length(b) > .5 && kja_pose::length(u) > .5 &&
                std::fabs(kja_pose::dot(kja_pose::unit(b), kja_pose::unit(u))) < .2) {
                c.offhand_barrel[i] = kja_pose::unit(b);
                c.offhand_up[i] = kja_pose::unit(u);
                c.has_offhand_axes[i] = mask.axes = true;
            }
        }
        kja_pose::V aim = c.aim_cam[i], up = c.up_cam[i];
        const bool am = v3(L"aim_cam", aim), um = v3(L"up_cam", up);
        if ((am || um) && kja_pose::length(aim) > .5 && kja_pose::length(up) > .5 &&
            std::fabs(kja_pose::dot(kja_pose::unit(aim), kja_pose::unit(up))) < .2) {
            c.aim_cam[i] = kja_pose::unit(aim);
            c.up_cam[i] = kja_pose::unit(up);
            c.has_weapon_frame[i] = mask.aim = true;
        }
        const auto body = value(L"authored_body");
        for (int sd = 0; sd < 2; ++sd) {
            auto& a = c.authored[i][sd];
            if (!body.empty()) {
                if (!qualified && a.valid && _stricmp(a.body, body.c_str())) a = {};
                strncpy_s(a.body, body.c_str(), _TRUNCATE);
            }
            const wchar_t side = sd ? L'r' : L'l';
            wchar_t suffix[80]{};
            swprintf_s(suffix, L"bicep_rot_%c", side);
            const bool b = nums(suffix, v, 4);
            const auto qb = b ? kja_pose::quaternion(v[0], v[1], v[2], v[3]) : a.bicep;
            swprintf_s(suffix, L"forearm_rot_%c", side);
            const bool f = nums(suffix, v, 4);
            const auto qf = f ? kja_pose::quaternion(v[0], v[1], v[2], v[3]) : a.forearm;
            if ((b && f) || (a.roll && (b || f))) {
                a.bicep = qb;
                a.forearm = qf;
                a.roll = mask.roll[sd] = true;
            }
            for (int k = 0; k < 8; ++k) {
                swprintf_s(suffix, L"%s_%c", fpweap02_w_tags[k], side);
                if (!nums(suffix, v, 7)) continue;
                const double qn = v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3];
                if (std::fabs(qn - 1) > 1e-3 || std::fabs(v[4]) > 1 || std::fabs(v[5]) > 1 || std::fabs(v[6]) > 1)
                    continue;
                auto t = kja_pose::quaternion(v[0], v[1], v[2], v[3]);
                t.p = {v[4], v[5], v[6]};
                const char* name = fpweap02_w_node(sd, k);
                int slot = 0;
                for (; slot < a.n; ++slot)
                    if (!_stricmp(a.name[slot], name)) break;
                if (slot < 12) {
                    if (slot == a.n) ++a.n;
                    strcpy_s(a.name[slot], name);
                    a.local[slot] = t;
                    mask.local[sd][k] = true;
                }
            }
            for (int k = 0; k < 4; ++k) {
                swprintf_s(suffix, L"%s_%c", kja_fpj::row_tag[k], side);
                if (!nums(suffix, v, 7)) continue;
                const double qn = v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3];
                if (std::fabs(qn - 1) > 1e-3 || std::fabs(v[4]) > 1 || std::fabs(v[5]) > 1 || std::fabs(v[6]) > 1)
                    continue;
                const char* name = kja_fpj::joint_name[sd * 4 + k];
                int slot = 0;
                for (; slot < a.jn; ++slot)
                    if (!_stricmp(a.jname[slot], name)) break;
                if (slot < 4) {
                    if (slot == a.jn) ++a.jn;
                    strcpy_s(a.jname[slot], name);
                    auto t = kja_pose::quaternion(v[0], v[1], v[2], v[3]);
                    t.p = {v[4], v[5], v[6]};
                    a.jlocal[slot] = t;
                    mask.joint[sd][k] = true;
                }
            }
            a.valid = a.roll || a.n > 0 || a.jn > 0;
        }
    }
}
void fpweap02_configure_w(const wchar_t* ini) {
    fpweap02_cfg_base = fpweap02.cfg;
    fpweap02_cfg_w = fpweap02.cfg;
    fpweap02_has_w = false;
    fp365_profile.sync(ini, true, [&](const wchar_t* key) { return fpweap02_wide(ini, key); });
    wcsncpy_s(fpweap02_w_ini, ini, _TRUNCATE);
    fpweap02_w_selected = false;
    fpweap02_w_logged = false;
}
void fpweap02_select_body_rows() {
    const auto* map = pose_stream.cache.map;
    const bool w = map && kja_fpsuper::body_class_w(map->name);
    const bool valid = (polled_equipment.flags & KJA_EQUIP_VALID) != 0;
    const uint32_t obj = valid ? kja_fpweapon::normalized(polled_equipment.right.object_id) : 0,
                   left = valid ? kja_fpweapon::normalized(polled_equipment.left.object_id) : 0;
    const auto fam =
        valid ? kja_fpweap02::family_of(polled_equipment.right.weapon_class, polled_equipment.left.weapon_class)
              : kja_fpweap02::Family::none;
    char model[17]{};
    static uint32_t actor = 0, revision = 0;
    const bool same_gear = actor == polled_equipment.player_id && revision == polled_equipment.revision;
    const bool same_item =
        same_gear && fpweap02_w_selected && fpweap02_w_object == obj && fpweap02_w_epoch == module_rt.epoch;
    if (w && obj) {
        if (same_item && fpweap02_w_model[0])
            strcpy_s(model, fpweap02_w_model);
        else
            fpgrip01_model_of(obj, model, 1);
    }
    const char* mn = map ? map->name : "";
    const bool equipment_change = !same_gear || !fpweap02_w_selected || fpweap02_w_object != obj ||
                                  fpweap02_w_left != left || fpweap02_w_epoch != module_rt.epoch ||
                                  fpweap02_w_family != int(fam) || strcmp(fpweap02_w_map, mn);
    if (!equipment_change && !strcmp(fpweap02_w_model, model)) return;
    if (equipment_change) fpweap02_w_logged = false;
    actor = polled_equipment.player_id;
    revision = polled_equipment.revision;
    fpweap02_w_selected = true;
    fpweap02_w_object = obj;
    fpweap02_w_left = left;
    fpweap02_w_epoch = module_rt.epoch;
    fpweap02_w_family = int(fam);
    strncpy_s(fpweap02_w_model, model, _TRUNCATE);
    strncpy_s(fpweap02_w_map, mn, _TRUNCATE);
    fpweap02.cfg = fpweap02_cfg_base;
    fpweap02_w_scoped = fpweap02_w_qualified = 0;
    for (auto& mask : fpweap02_w_mask) mask = {};
    if (w) {
        fpweap02_w_overlay(fpweap02.cfg, "", int(fam), false);
        if (model[0]) fpweap02_w_overlay(fpweap02.cfg, model, int(fam), true);
        if (!fpweap02_w_logged && (!obj || model[0])) {
            log("WOOKFP01 rows class=w family=%s model=%s qualified=%u scoped=%u", kja_fpweap02::family_name(fam),
                model[0] ? model : "-", fpweap02_w_qualified, fpweap02_w_scoped);
            fpweap02_w_logged = true;
        }
    }
}
// Explicit Wookiee rows override matching fitted-contact fields; unrelated receiver-map nodes and all other bodies
// survive.
void fpweap02_restore_w_rows(kja_pose::ArmOverride& world, const kja_pose::ArmOverride& authored) {
    const auto* map = pose_stream.cache.map;
    if (!map || !kja_fpsuper::body_class_w(map->name)) return;
    const int fi = int(fpweap02.pres.shown.family);
    const auto& mask = fpweap02_w_mask[fi];
    for (int sd = 0; sd < 2; ++sd) {
        if (!world.use[sd]) continue;
        if (mask.root[sd]) world.root[sd] = authored.root[sd];
        if (mask.elbow[sd]) world.hint[sd] = authored.hint[sd];
        if ((sd && mask.grip) || (!sd && mask.offhand)) world.hand[sd] = authored.hand[sd];
        if ((sd && mask.aim) || (!sd && mask.axes)) {
            world.rotate[sd] = authored.rotate[sd];
            world.barrel[sd] = authored.barrel[sd];
            world.up[sd] = authored.up[sd];
            world.aim[sd] = authored.aim[sd];
            world.aim_up[sd] = authored.aim_up[sd];
        }
        auto& dst = world.authored[sd];
        const auto& src = authored.authored[sd];
        if (!src.valid) continue;
        if (mask.roll[sd]) {
            dst.bicep = src.bicep;
            dst.forearm = src.forearm;
            dst.roll = true;
        }
        for (int k = 0; k < 8; ++k)
            if (mask.local[sd][k])
                for (int n = 0; n < src.n; ++n)
                    if (!_stricmp(src.name[n], fpweap02_w_node(sd, k))) {
                        int j = 0;
                        for (; j < dst.n; ++j)
                            if (!_stricmp(dst.name[j], src.name[n])) break;
                        if (j < 12) {
                            if (j == dst.n) ++dst.n;
                            strcpy_s(dst.name[j], src.name[n]);
                            dst.local[j] = src.local[n];
                        }
                    }
        for (int k = 0; k < 4; ++k)
            if (mask.joint[sd][k])
                for (int n = 0; n < src.jn; ++n)
                    if (!_stricmp(src.jname[n], kja_fpj::joint_name[sd * 4 + k])) {
                        int j = 0;
                        for (; j < dst.jn; ++j)
                            if (!_stricmp(dst.jname[j], src.jname[n])) break;
                        if (j < 4) {
                            if (j == dst.jn) ++dst.jn;
                            strcpy_s(dst.jname[j], src.jname[n]);
                            dst.jlocal[j] = src.jlocal[n];
                        }
                    }
        dst.valid = dst.roll || dst.n || dst.jn;
        if (dst.valid) strncpy_s(dst.body, src.body, _TRUNCATE);
    }
}

void fpweap02_status() {
    log("FPGRIP01 status enabled=%d rows=%u applies=%u rows_used=%u lookups_failed=%u right=%s left=%s last=[%s]",
        int(kja_fpgrip::enabled), unsigned(kja_fpgrip::table.size()), fpgrip01_applies, fpgrip01_rows_used,
        fpgrip01_lookups_failed, fpgrip01_model[1][0] ? fpgrip01_model[1] : "-",
        fpgrip01_model[0][0] ? fpgrip01_model[0] : "-", fpgrip01_last);
    const auto& rt = fpweap02;
    log("FPWEAP02 status enabled=%d state=%s family=%s w=%.2f reason=%s frames=%u overrides=%u shots=%u swings=%u converged=%u kicks=%u measures=%u measure_faults=%u axis_r=%s axis_l=%s arms_ok=%d arms_frame_age=%u suspends=%u resumes=%u resume_swaps=%u melee_blocked=%d",
        int(rt.cfg.enabled), kja_fpweap02::state_name(rt.pres.state()), kja_fpweap02::family_name(rt.pres.shown.family),
        rt.pres.weight(), kja_fpweap02::gate_name(fpweap02_reason), rt.frames, fpweap02_overrides, rt.shots, rt.swings,
        rt.converged, fpweap02_kicks, fpweap02_measures, fpweap02_measure_faults,
        rt.axis[1].valid ? rt.axis[1].method : "-", rt.axis[0].valid ? rt.axis[0].method : "-", int(fpweap02_arms_ok),
        frame - fpweap02_arms_frame, rt.pres.suspends, rt.pres.resumes, rt.pres.resume_swaps, int(rt.melee_blocked));
    log("FPWEAP02 gate drops paused_or_gui=%u pose=%u arms0=%u arms_stale=%u keep=%u droid=%u not_live=%u not_first_person=%u equipment=%u camera=%u",
        fpweap02_gate_drops[int(kja_fpweap02::Gate::paused_or_gui)], fpweap02_gate_drops[int(kja_fpweap02::Gate::pose)],
        fpweap02_gate_drops[int(kja_fpweap02::Gate::arms0)], fpweap02_gate_drops[int(kja_fpweap02::Gate::arms_stale)],
        fpweap02_gate_drops[int(kja_fpweap02::Gate::keep)], fpweap02_gate_drops[int(kja_fpweap02::Gate::droid)],
        fpweap02_gate_drops[int(kja_fpweap02::Gate::not_live)],
        fpweap02_gate_drops[int(kja_fpweap02::Gate::not_first_person)],
        fpweap02_gate_drops[int(kja_fpweap02::Gate::equipment)], fpweap02_gate_drops[int(kja_fpweap02::Gate::camera)]);
}
