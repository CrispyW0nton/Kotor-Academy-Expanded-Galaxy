// SUPERSEDES first_person_gui_native_FPV08_v001.inl.
//  - M2: every FP apply stamps fpv04_rendered; a live draw on the live path also calls fpv03_remember (as INT04's lease
//    block does, D6), so a pause pressed during a keep enters FPV04 with a fresh camera and FPV04's render grace holds.
//    fpv08_live_render steps aside while FPV04 holds or bridges the unpause and the lease or hold path draws it this
//    frame; the keep's own render grace counts those FPV04 renders.
//  - L3: the frozen block carries module + area + actor (kja_fpv08::FrozenId); it is dropped on every release edge.
//  - L4: a keep ends with reason=stale when the newest JA block is older than KJA_STALE_MS +
//    first_person_stale_hold_ms.
//  - L5: the interaction target is INT04's hold target while an INT04 hold is held (a DOORBASH01 bash, a wheel action).
// Included inside the bridge's anonymous namespace right after first_person_pause_FPV04_v001.inl (it uses
// camera_begin_CAM01, fpv01_logged, fpv03_pose/fpv03_pause, fpv04_read_mask). The rule is kja_fpv08::Keeper
// (first_person_gui_FPV08_v001.h); the FPV01 boundary consults it through first_person_bridge_FPV08_v001.inl (which
// also carries INT04's lease term when INT04 is in the bridge, limited to an approach within fpv08_approach_m). Game
// thread only; every native read is SEH guarded; no engine pointer is kept across frames (the remembered FP block is a
// value; the module is an identity token compared with cam_module).
//
// RE [C unless marked]:
//  - K2's GUI manager (client internal +0x274) keeps its live panels at +0x88 (array) / +0x8C (count), the list
//    kja_script::read walks (00410890); panel +0x48 bit 3 = modal (00410530). Each panel's first dword is its primary
//    vtable: CSWGuiContainer 009A77E4, CSWGuiDialogComputer 009A7F3C, CSWGuiDialogComputerCamera 009A803C,
//    CSWGuiTutorialBox 009A6A5C, CSWGuiMessageBox 0099E6A4, CSWGuiDialog* (letterbox
//    009A7CBC, top 009A7D3C, cinematic 009A7DCC), the in-game menus (equip 009A7624, options 009A701C,...).
//  - Computer vs conversation: CGuiInGame::SetConversationType 0x007BFA50 points CGuiInGame+0x3C at the lazily built
//    CSWGuiDialogComputer (+0x44) for type 1, else at the normal dialogue panel (+0x40). CGuiInGame::ShowConversation
//    0x007BFB10 (decompiled_0007.c:73559-73590) adds the three letterbox panels (+0x68/+0x60/+0x64) only for the normal
//    panel, so a K2 conversation camera always comes with letterbox panels and a computer console never does.
//    (scripted_DLG01_v001.h names +0x44 "cinematic"; it is the computer panel.)
//  - The K2-native camera switches (container focus camera = INT03 focus_edge, dialogue/cutscene cameras) only move
//    K2's own camera; while FPV08 keeps FP the bridge writes the FP camera object pose + the 0x00A32A54 view override
//    every frame (camera_begin_CAM01 + the takeover override write), so those switches never show. K2 draws its GUI
//    panels after the world, i.e. over the FP view.
//  - The bridge's own FP-off paths (c008): (1) INT03 issue -> KJA_SCRIPT_APPROACH -> control.active=0 -> fpv01_boundary
//    false -> "FPV01 first_person off restored=1 handoff=1"; (2) a popup's raw pause mask with a modal panel ->
//    fpv03_paused "FPV04 pause refused term=gui" + drop -> the same FPV01 off; (3) DL13 resume_wait after the GUI ->
//    still off until the strict ack. (4) With INT04 the lease replaces (1), but owner=K2 + JA FOLLOWING still fail the
//    FPV01 terms and INT04's lease render block writes JA's eye camera without the FPV01 body hide/projection [C,
//    code].
// Camera source while keeping: with no K2 GUI up (approach, use animation, lease, return) the live JA block when it is
// fresh, valid and first person (JA follows the K2 body, so its eye follows the walk); with a GUI up the last
// FP-rendered block (frozen, like FPV04's FP pause), falling back to the live block. No takeover: K2 owns the body.
kja_fpv08::Config fpv08_cfg;
kja_fpv08::Keeper fpv08;
kja_fpv08::Gui fpv08_gui_now = kja_fpv08::Gui::none;
kja_ja_block fpv08_frozen{};
bool fpv08_frozen_ok = false;
kja_fpv08::FrozenId fpv08_frozen_id{};
uint64_t fpv08_ja_qpc = 0;
unsigned fpv08_frozen_drops = 0, fpv08_yields = 0;
uint32_t fpv08_render_frame = 0, fpv08_keep_frame = 0;
unsigned fpv08_draws = 0, fpv08_live_draws = 0, fpv08_frozen_draws = 0, fpv08_render_fail = 0, fpv08_faults = 0;
bool fpv08_applied_logged = false;
bool fpv08_was_interacting = false;
kja_vec3 fpv08_start_feet{};
float fpv08_predicted = NAN;
uint32_t fpv08_target = kja_fpv08::none_id;
float fpv08_moved = 0.f;
bool fpv08_far_now = false;
uint32_t fpv08_unknown[8]{};
unsigned fpv08_unknown_n = 0;
unsigned fpv08_last_panels = 0, fpv08_last_modal = 0;

bool fpv08_keep_now() {
    return fpv08_cfg.enabled && fpv08.keeping;
}
bool fpv08_gui_open() {
    return fpv08_keep_now() && fpv08_gui_now != kja_fpv08::Gui::none;
}
bool fpv08_fp_on() {
    return fpv01_logged || fpv08_keep_now();
}
bool fpv08_far() {
    return fpv08_cfg.enabled && fpv08_far_now;
} // INT04 lease term in first_person_bridge_FPV08_v002.inl
kja_fpv08::FrozenId fpv08_current_id(uintptr_t mod) {
    kja_fpv08::FrozenId v;
    v.module = mod;
    v.area = uint32_t(kja_target02::area);
    v.actor = uint32_t(polled_equipment.player_id);
    return v;
}
uint32_t fpv08_interaction_target() {
#if defined(KJA_INTERACT_FLOW_INT04)
    const auto& h = kja_int04_flow::state.hold;
    if (h.held && h.target != 0 && h.target != kja_fpv08::none_id) return h.target;
#endif
    return kja_int03::state.last_target;
}
bool fpv08_fpv04_path() {
    if (!native_enabled || !shared) return false;
    const bool lease =
        fpv08_lease_now() && control.combat_mode == KJA_COMBAT_ACTION && output.player_owner == KJA_OWNER_K2;
    const bool hold = !control.active && control.requested && control.synced && !host.gui && !control.script_hold &&
                      !control.resume_wait && output.player_owner == KJA_OWNER_JA;
    return lease || hold;
}

void fpv08_configure(const wchar_t* ini) {
    fpv08_cfg.approach_release = !(fpc_on && fpc_far);
    fpv08_cfg.resume_keep = fpc_on && fpc_resume;
    fpv08_cfg.blip_frames = fpc_on ? fpc_blip_frames : 0;
    fpv08_cfg.enabled = GetPrivateProfileIntW(L"kja", L"fpv08_gui_in_fp", 1, ini) != 0;
    fpclip53_enabled = GetPrivateProfileIntW(L"kja", L"fpclip53", 1, ini) != 0;
    fppad53_eye_enabled = GetPrivateProfileIntW(L"kja", L"fppad53_interaction_eye", 1, ini) != 0;
    wchar_t b[32]{};
    GetPrivateProfileStringW(L"kja", L"fpv08_approach_m", L"1.5", b, 32, ini);
    {
        const float v = wcstof(b, nullptr);
        if (std::isfinite(v) && v >= 0.f && v <= 10.f) fpv08_cfg.approach_m = v;
    }
    GetPrivateProfileStringW(L"kja", L"fpv08_reach_m", L"1.0", b, 32, ini);
    {
        const float v = wcstof(b, nullptr);
        if (std::isfinite(v) && v >= 0.f && v <= 5.f) fpv08_cfg.reach_m = v;
    }
    fpv08_cfg.return_ms = std::clamp(GetPrivateProfileIntW(L"kja", L"fpv08_return_ms", 2000, ini), 200u, 10000u);
    fpv08_cfg.stale_ms = float(KJA_STALE_MS) + float(fpv07.hold_ms);
    log("FPV08 config v002 gui_in_fp=%d approach_m=%.2f reach_m=%.2f return_ms=%u render_grace=%u stale_ms=%.0f (0 = c009: K2 "
        "GUIs and interactions hand FP to K2's 3P camera)",
        int(fpv08_cfg.enabled), double(fpv08_cfg.approach_m), double(fpv08_cfg.reach_m), fpv08_cfg.return_ms,
        fpv08_cfg.render_grace, double(fpv08_cfg.stale_ms));
}
bool fpv08_panels(kja_fpv08::Panels& p) {
    __try {
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
        const uintptr_t client = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
        const uintptr_t ci = client ? *reinterpret_cast<uintptr_t*>(client + 4) : 0;
        const uintptr_t manager = ci ? *reinterpret_cast<uintptr_t*>(ci + 0x274) : 0;
        if (!manager) return false;
        const uintptr_t list = *reinterpret_cast<uintptr_t*>(manager + 0x88);
        const int n = *reinterpret_cast<int*>(manager + 0x8c);
        if (n < 0 || n > 128 || (n && !list)) return false;
        for (int i = 0; i < n; ++i) {
            const uintptr_t panel = *reinterpret_cast<uintptr_t*>(list + 4 * i);
            if (!panel) continue;
            p.add(*reinterpret_cast<uint32_t*>(panel), (*reinterpret_cast<uint32_t*>(panel + 0x48) & 8u) != 0);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++fpv08_faults;
        return false;
    }
}
uint8_t fpv08_mask() {
    __try {
        return fpv04_read_mask();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
bool fpv08_alive(uint32_t player) {
    __try {
        const auto srv = kja_cb_native::server();
        const auto pc = srv ? kja_cb_native::creature(srv, player) : 0;
        return pc && kja_cb_native::hp(pc) > 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool fpclip53_native_view() {
    const auto s = kja_script::read();
    // FPV08 treats conversation flags without a dialogue panel or camera mode as a bark.
    if (s.fault || s.no_world || s.loading || s.movie || s.cutscene || s.stunt || s.party || s.mode == 1 ||
        s.mode == 3 || !fpv08_alive(s.player_id))
        return true;
    kja_fpv08::Panels p{};
    return !fpv08_panels(p) || p.dialogue || p.computer_camera || p.party;
}

void fpv08_note_unknown(uint32_t vt, unsigned panels, unsigned modal) {
    for (unsigned i = 0; i < fpv08_unknown_n; ++i)
        if (fpv08_unknown[i] == vt) return;
    if (fpv08_unknown_n < 8)
        fpv08_unknown[fpv08_unknown_n++] = vt;
    else
        return;
    log("FPV08 gui unknown modal panel vtable=%08x panels=%u modal=%u (gui=other: FP is handed to K2 while it is up)",
        vt, panels, modal);
}
// KjaFrame, after the Authority step and right before fpv01_tick (which then sees the keep through fpv01_boundary).
// `heal` = an INT04 stuck heal is running (its lease, its release, or the TELEPORT re-sync wait after it). It is a keep
// reason like an interaction (no target, no approach prediction), so FP stays on JA's live eye instead of flicking to
// K2's 3P camera for the 1-3 frames of the re-sync; the keep ends with reason=live when Live returns.
void fpv08_step(bool interacting, bool heal) {
    using namespace kja_fpv08;
    const bool real_interaction = interacting;
    interacting = interacting || heal;
    if (!fpv08_cfg.enabled && !fpv08.keeping) {
        fpv08_far_now = false;
        fpv08_gui_now = Gui::none;
        return;
    } // 0 = c009: no native reads
    kja_fpv08::Input in;
    in.now_ms = GetTickCount64();
    // The last live FP frame's block (FPV04 remembers it right after camera_begin_CAM01 on the live path).
    if (!fpv08.keeping && fpv01_logged && fpv03_pause.ready && in.now_ms >= fpv03_pause.at &&
        in.now_ms - fpv03_pause.at <= KJA_STALE_MS) {
        fpv08_frozen = fpv03_pose;
        fpv08_frozen_ok = kja::valid_pose(fpv03_pose) && !(fpv03_pose.flags & KJA_JA_THIRD_PERSON);
        fpv08_frozen_id.module = fpv03_pause.identity.module;
        fpv08_frozen_id.area = fpv03_pause.identity.area;
        fpv08_frozen_id.actor = fpv03_pause.identity.actor;
    }
    // The interaction episode: click-time prediction from the prompt distance, then the measured K2 approach.
    if (interacting && !fpv08_was_interacting) {
        fpv08_start_feet = host.feet;
        fpv08_target = real_interaction ? fpv08_interaction_target() : kja_fpv08::none_id;
        const auto& sh = kja_target02::shown;
        fpv08_predicted =
            (real_interaction && sh.id == fpv08_target && std::isfinite(sh.dist)) ? sh.dist - fpv08_cfg.reach_m : NAN;
    }
    fpv08_was_interacting = interacting;
    fpv08_moved = interacting && host.player_valid
                      ? std::hypot(host.feet.x - fpv08_start_feet.x, host.feet.y - fpv08_start_feet.y)
                      : 0.f;
    {
        kja_fpv08::Input a;
        a.interacting = interacting;
        a.predicted_m = interacting ? fpv08_predicted : NAN;
        a.moved_m = fpv08_moved;
        fpv08_far_now = Keeper::approach_over(a, fpv08_cfg);
    } // read by the INT04 lease term inside fpv01_live
    in.fp_on = fpv01_logged;
    in.live_fp = fpv01_live();
    if (fppad53_eye_enabled && fpclip53_enabled && real_interaction && kja_int04_flow::held() && !control.active &&
        (in.fp_on || fpc_previous_fp || fpv08.keeping)) {
        // A following peer can satisfy the live boundary during an INT04 lease. Keep the FPV08 render path eligible
        // through the native walk.
        in.fp_on = true;
        in.live_fp = false;
    }
    in.requested = control.requested;
    in.action = control.combat_mode == KJA_COMBAT_ACTION;
    in.foreground = host.foreground;
    const auto s = kja_script::read();
    in.alive = fpv08_alive(s.player_id);
    kja_fpv08::Panels P;
    const bool panels_ok = fpv08_panels(P);
    in.fault = s.fault || s.no_world || !panels_ok;
    kja_fpv08::Script sc;
    sc.loading = s.loading;
    sc.movie = s.movie;
    sc.cutscene = s.cutscene;
    sc.stunt = s.stunt;
    sc.party = s.party;
    sc.server_dialogue = s.server_dialogue;
    sc.client_dialogue = s.client_dialogue;
    sc.minigame = s.mode == 1;
    in.gui = resolve(P, sc);
    if (camint13r_freeze_fp_gui() && in.gui == Gui::menu && P.menu && P.count <= 8 && !P.unknown_modal) {
        bool craft = true;
        for (unsigned i = 0; i < P.count; ++i) {
            const auto* r = find_vtable(P.seen_vt[i]);
            if (r && r->panel == Panel::menu && !camint13r_workbench_gui(P.seen_vt[i])) craft = false;
        }
        if (craft) in.gui = Gui::computer; // exact no-shot crafting GUI, same camera lifetime as a terminal
    }
    fpv08_gui_now = in.gui;
    fpv08_last_panels = P.count;
    fpv08_last_modal = P.modal;
    if (P.unknown_modal) fpv08_note_unknown(P.unknown_modal, P.count, P.modal);
    in.paused = fpv08_mask() != 0;
    {
        kja_ja_block j{};
        const bool got = shared && kja::read(shared->ja, j) && (j.flags & KJA_JA_RUNNING);
        if (got) fpv08_ja_qpc = j.qpc; // a torn read keeps the last block, whose age keeps growing
        const double age = fpv08_ja_qpc ? kja::age_ms(fpv08_ja_qpc, kja::now(), kja::frequency()) : INFINITY;
        in.ja_age_ms = float(age);
        if (got && age <= KJA_STALE_MS) in.ja_third_person = (j.flags & KJA_JA_THIRD_PERSON) != 0;
    }
    in.interacting = interacting;
    in.target = interacting ? fpv08_target : none_id;
    in.predicted_m = interacting ? fpv08_predicted : NAN;
    in.moved_m = fpv08_moved;
    in.unrendered = fpv08.keeping ? frame - std::max({fpv08_render_frame, fpv08_keep_frame, fpv04_render_frame}) : 0u;
    if (fpc_on && fpc_trace && (in.fp_on || fpv08.keeping || fpc_previous_fp)) {
        static uint32_t previous = 0;
        uint32_t signature = uint32_t(in.gui) * 7919u + P.modal;
        for (unsigned i = 0; i < std::min(8u, P.count); ++i) signature = (signature * 33u) ^ P.seen_vt[i];
        if (signature != previous) {
            previous = signature;
            log("FPCONT01 gui edge kind=%s panels=%u modal=%u term=%s", gui_name(in.gui), P.count, P.modal,
                release_name(Keeper::term(in, fpv08_cfg)));
            for (unsigned i = 0; i < std::min(8u, P.count); ++i)
                log("FPCONT01 gui panel slot=%u vt=%08x modal=%d", i, P.seen_vt[i], int(P.seen_modal[i]));
        }
    }
    fpc_prepare(in, s.loading);
    const auto edge = fpv08.step(in, fpv08_cfg);
    if (edge == Edge::keep) {
        fpv08_keep_frame = frame;
        fpv08_applied_logged = false;
        log("FPV08 keep gui=%s obj=%08x source=%s predicted_m=%.2f moved_m=%.2f paused=%d panels=%u modal=%u frozen=%d live_fp=%d",
            gui_name(in.gui), fpv08.obj, in.interacting ? (real_interaction ? "interaction" : "heal") : "gui",
            double(in.predicted_m), double(in.moved_m), int(in.paused), P.count, P.modal, int(fpv08_frozen_ok),
            int(in.live_fp));
    } else if (edge == Edge::kind) {
        log("FPV08 keep gui=%s obj=%08x source=gui held_ms=%llu paused=%d panels=%u modal=%u", gui_name(fpv08.kind),
            fpv08.obj, (unsigned long long)fpv08.held_ms(in.now_ms), int(in.paused), P.count, P.modal);
    } else if (edge == Edge::release) {
        log("FPV08 release reason=%s gui=%s obj=%08x held_ms=%llu draws=%u live_draws=%u frozen_draws=%u moved_m=%.2f now_gui=%s",
            release_name(fpv08.last_release), gui_name(fpv08.kind), fpv08.obj,
            (unsigned long long)fpv08.held_ms(in.now_ms), fpv08_draws, fpv08_live_draws, fpv08_frozen_draws,
            double(in.moved_m), gui_name(in.gui));
        fpv08_frozen_ok = false;
        fpv08_frozen_id = {};
    }
}
// Apply the FP camera for this frame while FPV08 keeps. True = camera object pose, FOV/near and the view override
// written.
bool fpv08_apply(uintptr_t mod, uintptr_t camera, const char* path, bool live_path) {
    if ((!fpv08_keep_now() && !(fpc_on && fpc_prekeep && fpc_prekeep_frame == frame)) || !native_enabled || !shared ||
        mod != cam_module())
        return false;
    kja_ja_block j{};
    const bool live_ok = kja::read(shared->ja, j) && kja::age_ms(j.qpc, kja::now(), kja::frequency()) <= KJA_STALE_MS &&
                         kja::valid_pose(j) && (j.flags & KJA_JA_RUNNING) &&
                         !(j.flags & (KJA_JA_THIRD_PERSON | KJA_JA_DEAD));
    const bool frozen_ok = fpv08_frozen_ok && fpv08_frozen_id.same(fpv08_current_id(mod));
    if (fpv08_frozen_ok && !frozen_ok) {
        fpv08_frozen_ok = false;
        ++fpv08_frozen_drops;
    }
    const bool gui = fpv08_gui_now != kja_fpv08::Gui::none;
    const bool ci_gui_freeze = gui && camint13r_freeze_fp_gui();
    const bool live = ci_gui_freeze                   ? (!frozen_ok && live_ok)
                      : (fpc_on && fpv08_mask() == 0) ? live_ok
                                                      : (gui ? (!frozen_ok && live_ok) : live_ok);
    if (!live && !frozen_ok) {
        ++fpv08_render_fail;
        fpc_fail("no_block");
        return false;
    }
    const kja_ja_block& use = live ? j : fpv08_frozen;
    if (!camera_begin_CAM01(mod, camera, use)) {
        ++fpv08_render_fail;
        return false;
    }
    // camera_begin_CAM01 owns the final (possibly kicked) override and finishes FPVM once.
    if (live) {
        fpv08_frozen = j;
        fpv08_frozen_ok = true;
        fpv08_frozen_id = fpv08_current_id(mod);
        ++fpv08_live_draws;
    } else
        ++fpv08_frozen_draws;
    // Every FP apply stamps FPV04's render frame (its L-a grace, PAUSE02's fpv04_fp_pause).
    if (live && live_path && !fpv03_pause.holding && !fpv04_resuming) fpv03_remember(mod, camera, j);
    fpv04_rendered();
    ++fpv08_draws;
    fpv08_render_frame = frame;
    publish_testcam(camera);
    if (!fpv08_applied_logged) {
        fpv08_applied_logged = true;
        if (ci_gui_freeze) log("CAMINT13R hold reason=gui_fp gui=%s owner=ja", kja_fpv08::gui_name(fpv08_gui_now));
        log("FPV08 camera_applied=1 path=%s source=%s gui=%s obj=%08x body_hidden=%u fov=%.2f", path,
            live ? "live" : "frozen", kja_fpv08::gui_name(fpv08_gui_now), fpv08.obj, fpv01_roots.count,
            double(*reinterpret_cast<float*>(camera + 0x204)));
    }
    return true;
}
// KjaBeforeRender, scripted_barrier branch (K2 GUI/dialogue/approach script, or the DL13 hold/resume): same frame and
// camera checks as fpv03_pause_render; false leaves the frame to FPV04 as before.
bool fpv08_scripted_render(uintptr_t bp) {
    if (fpc_on) {
        if (!fpc_try_prekeep()) return false;
    } else if (!fpv08_keep_now())
        return false;
    __try {
        if (*reinterpret_cast<uintptr_t*>(bp + 4) != 0x7a24ca) {
            fpc_fail("ret_addr", *reinterpret_cast<uintptr_t*>(bp + 4));
            return false;
        }
        if (pre_render_frame == frame + 1) return false;
        const auto mod = *reinterpret_cast<uintptr_t*>(bp - 0x24);
        const auto camera = mod ? *reinterpret_cast<uintptr_t*>(mod + 0x40) : 0;
        if (!camera || *reinterpret_cast<uintptr_t*>(camera) != 0x98c45c) return false;
        if (!fpv08_apply(mod, camera, "scripted", false)) return false;
        pre_render_frame = frame + 1;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++fpv08_faults;
        return false;
    }
}
// KjaBeforeRender main path while K2 owns the body without a script block (the INT04 lease, a pause after a popup):
// visuals released as the not-active path does, then the FP camera. Placed before the party02 check, so it also runs
// ahead of INT04's lease block (which would write JA's eye camera without the FPV01 body hide and FP projection).
bool fpv08_live_render(uintptr_t mod, uintptr_t camera) {
    if (!fpv08_keep_now() || control.active || !party02_writes_allowed()) return false;
    if (kja_fpv08::yield_to_fpv04(fpv03_pause.holding, fpv04_resuming, fpv08_fpv04_path())) {
        ++fpv08_yields;
        return false;
    }
    release_visuals();
    __try {
        if (fpv08_apply(mod, camera, "live", true)) return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++fpv08_faults;
    }
    release_camera();
    return true; // as the bottom path: native camera this frame; Keeper releases after render_grace frames
}
void fpv08_status() {
    log("FPV08 v002 enabled=%d keeping=%d gui=%s obj=%08x keeps=%u kinds=%u releases=%u returns=%u draws=%u live=%u frozen=%u "
        "render_fail=%u faults=%u unknown_vtables=%u approach_m=%.2f reach_m=%.2f return_ms=%u stale_ms=%.0f stale=%u yields=%u "
        "frozen_drops=%u last_release=%s",
        int(fpv08_cfg.enabled), int(fpv08.keeping), kja_fpv08::gui_name(fpv08.kind), fpv08.obj, fpv08.keeps,
        fpv08.kinds, fpv08.releases, fpv08.returns, fpv08_draws, fpv08_live_draws, fpv08_frozen_draws,
        fpv08_render_fail, fpv08_faults, fpv08_unknown_n, double(fpv08_cfg.approach_m), double(fpv08_cfg.reach_m),
        fpv08_cfg.return_ms, double(fpv08_cfg.stale_ms), fpv08.by_reason[unsigned(kja_fpv08::Release::stale)],
        fpv08_yields, fpv08_frozen_drops, kja_fpv08::release_name(fpv08.last_release));
}
