// Camera presentation only. No ownership or interaction dispatch writes. Native facts: disassembly 007F3640
// CSWCModule::Render.
// 007A23A0 caller return 007A24CA. Gob/root chain follows existing discover_gob qualification.
kja_fpcont01::Anchor fpc_anchor;
kja_fpcont01::Owed fpc_owed;
kja_fpcont01::Episode fpc_episode;
kja_fpv08::Input fpc_last_input;
uint32_t fpc_handback = 0, fpc_signature = 0, fpc_episode_id = 0, fpc_stable = 0;
bool fpc_have_handback = false, fpc_render_scene = false, fpc_last_live = false;
unsigned fpc_faults = 0, fpc_anchor_uses = 0, fpc_prekeep_draws = 0, fpc_lease_holds = 0;
const char* fpc_first_lost = "none";
kja_ja_block fpc_lease_last{};
bool fpc_lease_valid = false;

void fpcont01_configure(const wchar_t* ini) {
    fpc_on = GetPrivateProfileIntW(L"kja", L"fpcont01", 1, ini) != 0;
    fpc_far = GetPrivateProfileIntW(L"kja", L"fpcont01_far_fp", 1, ini) != 0;
    fpc_anchor_on = GetPrivateProfileIntW(L"kja", L"fpcont01_body_anchor", 1, ini) != 0;
    fpc_resume = GetPrivateProfileIntW(L"kja", L"fpcont01_resume_keep", 1, ini) != 0;
    fpc_prekeep_on = GetPrivateProfileIntW(L"kja", L"fpcont01_prekeep", 1, ini) != 0;
    fpc_hide_weapons = GetPrivateProfileIntW(L"kja", L"fpcont01_hide_weapons_k2", 1, ini) != 0;
    fpc_trace = GetPrivateProfileIntW(L"kja", L"fpcont01_trace", 1, ini) != 0;
    fpc_grace_frames = std::min(4u, GetPrivateProfileIntW(L"kja", L"fpcont01_release_grace", 2, ini));
    fpc_blip_frames = std::min(4u, GetPrivateProfileIntW(L"kja", L"fpcont01_blip_frames", 2, ini));
    log("FPCONT01 config v001 on=%d far_fp=%d anchor=%d resume=%d prekeep=%d hide_weapons=%d grace=%u blip=%u",
        int(fpc_on), int(fpc_far), int(fpc_anchor_on), int(fpc_resume), int(fpc_prekeep_on), int(fpc_hide_weapons),
        fpc_grace_frames, fpc_blip_frames);
}
#include "first_person_anchor_native_FPCONT01_v001.inl"
bool fpc_current_owner(kja_fpcont01::Owner& o) {
    __try {
        const auto app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
        const auto client = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
        const auto cc = client ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73f450)(client) : 0;
        return fpc_owner_now(cc, o);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++fpc_faults;
        return false;
    }
}
bool fpc_hide_k2_weapons() {
    return !fpv03_pause.holding && !fpv04_resuming && fpc_on && fpc_hide_weapons &&
           (output.player_owner == KJA_OWNER_K2 || fpv08_keep_now() || (fpc_prekeep && fpc_prekeep_frame == frame));
}
bool fpc_grace_follow(const kja_ja_block& j) {
    const uint32_t sig = control.lease_releases + control.resume_strict + control.resume_yaw + control.resume_forced;
    if (sig != fpc_signature) {
        fpc_signature = sig;
        fpc_handback = frame;
        fpc_have_handback = true;
    }
    return kja_fpcont01::grace(fpc_on, control.active, output.player_owner == KJA_OWNER_JA,
                               control.combat_mode == KJA_COMBAT_ACTION, kja_script_blocked(&output),
                               (j.flags & KJA_JA_THIRD_PERSON) != 0, fpc_have_handback, frame, fpc_handback,
                               fpc_grace_frames);
}
bool fpc_scene(kja_fpv08::Release t) {
    using R = kja_fpv08::Release;
    return t == R::dialogue || t == R::cutscene || t == R::computer_camera || t == R::menu || t == R::party ||
           t == R::other_gui || t == R::focus;
}
void fpc_fail(const char* why, uintptr_t ret) {
    if (!fpc_on) return;
    if (fpc_episode.on && strcmp(fpc_first_lost, "none") == 0) fpc_first_lost = why;
    static uint64_t last_ms = 0;
    const auto now = GetTickCount64();
    if (fpc_trace && (!last_ms || now - last_ms >= 1000)) {
        last_ms = now;
        log("FPCONT01 render_fail reason=%s ret=%08x frame=%u", why, unsigned(ret), frame);
    }
}
void fpc_prepare(kja_fpv08::Input& in, bool loading) {
    if (!fpc_on) return;
    in.frame = frame;
    in.blip = fpc_last_live && !in.live_fp;
    fpc_last_live = in.live_fp;
    kja_fpcont01::Owner cur{};
    const bool valid = fpc_current_owner(cur);
    const auto term = kja_fpv08::Keeper::term(in, fpv08_cfg);
    const bool invalid = loading || !valid || !in.requested || !in.action || !in.alive || in.ja_third_person;
    const bool was_owed = fpc_owed.on;
    fpc_owed.step(in.fp_on || fpc_previous_fp, fpc_scene(term), invalid, cur, in.now_ms);
    if (!was_owed && fpc_owed.on && fpc_trace) log("FPCONT01 owed set cause=%s", kja_fpv08::release_name(term));
    in.owed = fpc_resume && fpc_owed.on;
    in.resume = in.owed && in.gui == kja_fpv08::Gui::none && !fpv04_suspended && !fpv03_pause.ready &&
                (control.resume_wait || output.player_owner == KJA_OWNER_K2);
    if (in.live_fp) fpc_owed.on = false;
    fpc_last_input = in;
    if (fpc_anchor.ready && (invalid || (valid && !fpc_anchor.usable(cur)))) {
        fpv01_restore_body();
        fpc_anchor = {};
    }
    if (!control.lease_now()) fpc_lease_valid = false;
    if (!fpc_episode.on &&
        (in.interacting || in.owed || (in.fp_on && !in.live_fp && term == kja_fpv08::Release::none)) &&
        (in.fp_on || in.owed || fpc_previous_fp)) {
        fpc_episode = {};
        fpc_episode.on = true;
        ++fpc_episode_id;
        fpc_stable = 0;
        fpc_first_lost = "none";
        log("FPCONT01 episode #%u begin target=%08x far_rule=%s", fpc_episode_id, in.target,
            fpc_far ? "retired" : "active");
    }
    if (fpc_episode.on) {
        fpc_stable = in.live_fp && !in.interacting && !fpv08_keep_now() ? fpc_stable + 1 : 0;
        if (invalid || fpc_stable >= 2) {
            log("FPCONT01 episode #%u end fp=%u scene=%u lost=%u max_lost_run=%u anchor_uses=%u prekeep_draws=%u lease_holds=%u first_lost=%s faults=%u result=%s",
                fpc_episode_id, fpc_episode.fp, fpc_episode.scene, fpc_episode.lost, fpc_episode.max_run,
                fpc_anchor_uses, fpc_prekeep_draws, fpc_lease_holds, fpc_first_lost, fpc_faults,
                fpc_episode.lost    ? "lost"
                : fpc_episode.scene ? "scene"
                                    : "seamless");
            fpc_episode.on = false;
        }
    }
}
void fpcont01_sample_render() {
    if (!fpc_on) return;
    fpc_previous_fp = override_on && fpv01_render;
    if (fpc_previous_fp && fpv03_pause.ready && !fpv08_keep_now()) {
        fpv08_frozen = fpv03_pose;
        fpv08_frozen_ok = kja::valid_pose(fpv03_pose) && !(fpv03_pose.flags & KJA_JA_THIRD_PERSON);
        fpv08_frozen_id.module = fpv03_pause.identity.module;
        fpv08_frozen_id.area = fpv03_pause.identity.area;
        fpv08_frozen_id.actor = fpv03_pause.identity.actor;
    }
    fpc_episode.sample(fpc_previous_fp, fpc_render_scene);
    fpc_prekeep = false;
    fpc_render_scene = false;
}
bool fpc_try_prekeep() {
    if (!fpc_on) return false;
    __try {
        auto in = fpc_last_input;
        in.now_ms = GetTickCount64();
        in.frame = frame;
        const auto s = kja_script::read();
        kja_fpv08::Panels p{};
        in.fault = s.fault || s.no_world || !fpv08_panels(p);
        in.alive = fpv08_alive(s.player_id);
        kja_fpv08::Script sc{};
        sc.loading = s.loading;
        sc.movie = s.movie;
        sc.cutscene = s.cutscene;
        sc.stunt = s.stunt;
        sc.party = s.party;
        sc.server_dialogue = s.server_dialogue;
        sc.client_dialogue = s.client_dialogue;
        sc.minigame = s.mode == 1;
        in.gui = kja_fpv08::resolve(p, sc);
        in.requested = control.requested;
        in.action = control.combat_mode == KJA_COMBAT_ACTION;
        in.foreground = host.foreground;
        kja_ja_block j{};
        const bool got = shared && kja::read(shared->ja, j);
        in.ja_age_ms = got ? float(kja::age_ms(j.qpc, kja::now(), kja::frequency())) : INFINITY;
        if (got) in.ja_third_person = (j.flags & KJA_JA_THIRD_PERSON) != 0;
        const auto term = kja_fpv08::Keeper::term(in, fpv08_cfg);
        fpc_render_scene = fpc_scene(term) || s.loading;
        kja_fpcont01::Owner cur{};
        const bool owner_ok = fpc_current_owner(cur) && fpc_anchor.usable(cur);
        fpc_owed.step(fpv01_logged || fpc_previous_fp, fpc_scene(term),
                      s.loading || !owner_ok || !in.requested || !in.alive || in.ja_third_person, cur, in.now_ms);
        if (term != kja_fpv08::Release::none) {
            fpc_prekeep = false;
            return false;
        }
        const bool resume = fpc_resume && fpc_owed.on && !fpv04_suspended && !fpv03_pause.ready;
        const bool gui = in.gui != kja_fpv08::Gui::none && kja_fpv08::keepable(in.gui);
        if (fpv08_keep_now()) return true;
        if (!fpc_prekeep_on || !owner_ok || !((gui && (fpv01_logged || fpc_previous_fp)) || resume)) return false;
        if (!fpc_prekeep || fpc_prekeep_frame != frame) {
            ++fpc_prekeep_draws;
            if (fpc_trace)
                log("FPCONT01 prekeep frame=%u gui=%s owed=%d", frame, kja_fpv08::gui_name(in.gui), int(resume));
        }
        if (!fpc_episode.on) {
            fpc_episode = {};
            fpc_episode.on = true;
            ++fpc_episode_id;
            fpc_stable = 0;
            fpc_first_lost = "none";
            log("FPCONT01 episode #%u begin prekeep=1", fpc_episode_id);
        }
        fpc_prekeep = true;
        fpc_prekeep_frame = frame;
        fpv08_gui_now = in.gui;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++fpc_faults;
        return false;
    }
}
bool fpc_lease_read(kja_ja_block& j) {
    const bool fresh = kja::read(shared->ja, j) && kja::age_ms(j.qpc, kja::now(), kja::frequency()) <= KJA_STALE_MS &&
                       kja::valid_pose(j);
    if (fresh) {
        fpc_lease_last = j;
        fpc_lease_valid = true;
        return true;
    }
    if (fpc_on && fpc_lease_valid && !(fpc_lease_last.flags & KJA_JA_THIRD_PERSON) &&
        kja::age_ms(fpc_lease_last.qpc, kja::now(), kja::frequency()) <= KJA_STALE_MS + fpv07.hold_ms) {
        j = fpc_lease_last;
        ++fpc_lease_holds;
        return true;
    }
    return false;
}
