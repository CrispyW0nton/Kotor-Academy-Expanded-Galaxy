// Bridge glue for the first-person party portraits + top-right menu bar + swap button, the key caps, the F2/F3 party
// select keys and the H swap confirmation. Included in the bridge's anonymous namespace on its own line right after
// hud_fit_HUD06_v001.inl (the HUD04 include line is left untouched). Every decision is a function of the pure core
// (first_person_hud_FPHUD02_v001.h) or the adapter (first_person_hud_native_FPHUD02_v001.h), both tested offline on the
// production code (tests_FPHUD02_v001.cpp); this file only gathers bridge state and logs. Hooks (all marked "FPHUD02"
// in bridge_v004.cpp): fphud02_configure right after hud04_configure (it WRAPS the HUD04 subset), fphud02_claim_keys
// after the KIT01/testkit key resolution (so the Live toggle, pause, debug and testkit keys are final; the INPUT01
// table is NOT modified), fphud02_keyboard in KjaKeyboard right after qs01_keyboard (before every INPUT01 filter path),
// fphud02_frame in KjaFrame right after qs01_frame, fphud02_status in "kja status". Rollback ([kja] in kja_bridge.ini;
// every key absent = the shipped default).
//   first_person_hud_party=0 no portraits in FP first_person_hud_menu=0 no menu bar in FP
//   first_person_hud_swap=0 no swap button in FP first_person_hud_toggles=1 also TB_PAUSE/TB_SOLO (default 0)
//   first_person_hud_keycaps=0 no key caps first_person_hud_menu_keys=0 no caps under the menu buttons
//   first_person_hud_swap_feedback=0 no swap highlight/flash first_person_hud_swap_flash_ms=100..2000 (default 300)
//   party_select_keys=0 F2/F3 untouched (nothing swallowed or dispatched; Tab and portrait clicks stay native)
//   party_select_key2=F2 / party_select_key3=F3 (INPUT01 key names; refused at startup when any context binds them)
//   party_select_guard_ms=0..5000 (default 1000)
//   first_person_hud_party=0 + _menu=0 + _swap=0 + _toggles=0 returns the HUD04 subset itself (byte-identical FP draw).
#include "first_person_hud_native_FPHUD02_v001.h"
kja_fphud02::Config fphud02_cfg;
Hud04Subset fphud02_inner = nullptr;
kja_fphud02::SwapWatch fphud02_watch;
kja_fphud02::PartyLatch fphud02_latch;
kja_fphud02::Claim fphud02_claim;
int fphud02_swap_dik = -1, fphud02_change_dik = -1;
unsigned fphud02_swap_keys = 0, fphud02_swap_keys_logged = 0, fphud02_change_keys = 0, fphud02_change_keys_logged = 0;
unsigned fphud02_swallowed = 0, fphud02_refused_presses = 0, fphud02_refused_logged = 0, fphud02_dropped_logged = 0;
kja_fphud02::PBlock fphud02_refused_block = kja_fphud02::PBlock::none;
kja_qs01::Block fphud02_refused_why = kja_qs01::Block::none;
unsigned fphud02_log_lines = 0, fphud02_log_suppressed = 0;
uint64_t fphud02_log_window = 0, fphud02_entry_ms = 0;
bool fphud02_was_fp = false;
void fphud02_log(const char* fmt, ...) {
    const uint64_t now = GetTickCount64();
    if (now - fphud02_log_window >= 1000) {
        fphud02_log_window = now;
        fphud02_log_lines = 0;
        if (fphud02_log_suppressed) {
            log("FPHUD02 suppressed=%u (budget 24 lines/s)", fphud02_log_suppressed);
            fphud02_log_suppressed = 0;
        }
    }
    if (++fphud02_log_lines > 24) {
        ++fphud02_log_suppressed;
        return;
    }
    char line[512];
    va_list a;
    va_start(a, fmt);
    vsnprintf(line, sizeof(line), fmt, a);
    va_end(a);
    log("%s", line);
}
void fphud02_note(const char* s) {
    fphud02_log("%s", s);
}
// The FP subset: FPHUD02's controls and caps first (fault-contained), then the wrapped subset (HUD04: backdrop, quick
// bar, description, stealth toggle, then the target menu on top, as in K2's own Draw order).
void fphud02_subset(uintptr_t mi, float dt) {
    const uint64_t now = GetTickCount64();
    kja_fphud02_native::st.swap_flash =
        fphud02_cfg.swap_feedback && fphud02_watch.flashing(now, fphud02_cfg.swap_flash_ms);
    kja_fphud02_native::draw_frame(mi, dt, now);
    const auto& s = kja_fphud02_native::st;
    // "FP entry" = first subset draw after a gap of more than 1 s (same rule as HUD04's entry line).
    if (!fphud02_entry_ms || now - fphud02_entry_ms > 1000)
        fphud02_log(
            "FPHUD02 entry party=%d menu=%d swap=%d toggles=%d drawn=%u portraits=%u menu_controls=%u swap_button=%u caps=%u want=0x%03X fault=%d",
            int(fphud02_cfg.party), int(fphud02_cfg.menu), int(fphud02_cfg.swap), int(fphud02_cfg.toggles),
            s.last_drawn, s.last_party, s.last_menu, s.last_swap, s.last_caps, s.want, int(s.fault));
    fphud02_entry_ms = now;
    if (fphud02_inner) fphud02_inner(mi, dt);
}
Hud04Subset fphud02_configure(const wchar_t* ini, Hud04Subset inner) {
    auto& c = fphud02_cfg;
    c = kja_fphud02::Config{};
    c.party = GetPrivateProfileIntW(L"kja", L"first_person_hud_party", 1, ini) != 0;
    c.menu = GetPrivateProfileIntW(L"kja", L"first_person_hud_menu", 1, ini) != 0;
    c.swap = GetPrivateProfileIntW(L"kja", L"first_person_hud_swap", 1, ini) != 0;
    c.toggles = GetPrivateProfileIntW(L"kja", L"first_person_hud_toggles", 0, ini) != 0;
    c.keycaps = GetPrivateProfileIntW(L"kja", L"first_person_hud_keycaps", 1, ini) != 0;
    c.menu_keys = GetPrivateProfileIntW(L"kja", L"first_person_hud_menu_keys", 1, ini) != 0;
    c.swap_feedback = GetPrivateProfileIntW(L"kja", L"first_person_hud_swap_feedback", 1, ini) != 0;
    c.swap_flash_ms = kja_fphud02::clamp_ms(
        int(GetPrivateProfileIntW(L"kja", L"first_person_hud_swap_flash_ms", 300, ini)), 100, 2000);
    c.party_keys = GetPrivateProfileIntW(L"kja", L"party_select_keys", 1, ini) != 0;
    c.party_guard_ms =
        kja_fphud02::clamp_ms(int(GetPrivateProfileIntW(L"kja", L"party_select_guard_ms", 1000, ini)), 0, 5000);
    c.label_alpha_pct = kja_qs01::clamp_alpha(int(GetPrivateProfileIntW(L"kja", L"quickslot_label_alpha", 55, ini)));
    const wchar_t* key_names[2] = {L"party_select_key2", L"party_select_key3"};
    const wchar_t* key_defaults[2] = {L"F2", L"F3"};
    for (int i = 0; i < 2; ++i) {
        wchar_t w[32]{};
        GetPrivateProfileStringW(L"kja", key_names[i], key_defaults[i], w, 32, ini);
        char a[32]{};
        for (int j = 0; j < 31 && w[j]; ++j) a[j] = w[j] < 128 ? char(w[j]) : '?';
        const int k = kja_input::key_code(a);
        c.party_key[i] = k > 0 && k < 256 ? k : -1;
    }
    fphud02_inner = inner;
    fphud02_watch = kja_fphud02::SwapWatch{};
    fphud02_latch = kja_fphud02::PartyLatch{};
    fphud02_entry_ms = 0;
    auto& s = kja_fphud02_native::st;
    s.cfg = c;
    s.report = fphud02_note;
    s.thread = GetCurrentThreadId();
    s.want = 0;
    const bool on = kja_fphud02::draws_any(c);
    log("FPHUD02 v001 configured party=%d menu=%d swap=%d toggles=%d keycaps=%d menu_keys=%d swap_feedback=%d swap_flash_ms=%u party_select_keys=%d keys=%s/%s guard_ms=%u subset=%s (wraps %s)",
        int(c.party), int(c.menu), int(c.swap), int(c.toggles), int(c.keycaps), int(c.menu_keys), int(c.swap_feedback),
        c.swap_flash_ms, int(c.party_keys), kja_input::key_name(c.party_key[0]).c_str(),
        kja_input::key_name(c.party_key[1]).c_str(), c.party_guard_ms, on ? "fphud02" : "inner",
        inner == &hud04_minimal_hud ? "hud04" : "fpv03");
    return on ? &fphud02_subset : inner;
}
// After the Live toggle/pause (INPUT01-resolved), debug and testkit keys are final. The INPUT01 table is never
// modified.
void fphud02_claim_keys() {
    fphud02_swap_dik = kja_fphud02::key_for_action(input01, kja_fphud02::SWAP_ACTION);
    fphud02_change_dik = kja_fphud02::key_for_action(input01, kja_fphud02::CHANGECHAR_ACTION);
    int reserved[12];
    int n = 0;
    auto scan = [&](UINT vk) {
        if (!vk || vk > 254) return;
        const UINT sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
        if (sc && sc < 256 && n < 12) reserved[n++] = int(sc);
    };
    scan(toggle_vk);
    scan(pause_vk);
    scan(debug_script_vk[0]);
    scan(debug_script_vk[1]);
    scan(testkit_vk);
    scan(debug_form_vk);
    if (keymap.toggle_dik && keymap.toggle_dik < 256 && n < 12) reserved[n++] = int(keymap.toggle_dik);
    fphud02_claim = {};
    if (fphud02_cfg.party_keys) fphud02_claim = kja_fphud02::party_claim(input01, fphud02_cfg.party_key, reserved, n);
    auto& s = kja_fphud02_native::st;
    s.texts = kja_fphud02::cap_texts(input01, fphud02_cfg, fphud02_claim.bound);
    s.want = kja_fphud02::cap_want(fphud02_cfg, s.texts);
    std::string menus;
    for (unsigned i = 0; i < kja_fphud02::MENU_BUTTONS; ++i) {
        if (i) menus += ",";
        menus += s.texts.t[kja_fphud02::CAP_MENU + i][0] ? s.texts.t[kja_fphud02::CAP_MENU + i] : "-";
    }
    log("FPHUD02 keys swap=%s(action265 SwitchWeaps owner=%s native_action=%d: passed to K2 untouched) changechar=%s(action206) menus=%s party_keys=%d claimed_mask=0x%X portrait2=%s portrait3=%s%s%s caps=0x%03X signature=%u (INPUT01 table untouched)",
        s.texts.t[kja_fphud02::CAP_SWAP][0] ? s.texts.t[kja_fphud02::CAP_SWAP] : "none",
        fphud02_swap_dik > 0 ? kja_input::owner_name(input01.owners[kja_input::Action][fphud02_swap_dik]) : "-",
        fphud02_swap_dik > 0 ? input01.native_action[kja_input::Action][fphud02_swap_dik] : -1,
        s.texts.t[kja_fphud02::CAP_CHANGE][0] ? s.texts.t[kja_fphud02::CAP_CHANGE] : "none", menus.c_str(),
        int(fphud02_cfg.party_keys), fphud02_claim.bound,
        (fphud02_claim.bound & 1) ? kja_input::key_name(fphud02_cfg.party_key[0]).c_str() : "-",
        (fphud02_claim.bound & 2) ? kja_input::key_name(fphud02_cfg.party_key[1]).c_str() : "-",
        fphud02_claim.refused_key >= 0 ? " refused=" : "", fphud02_claim.refused_key >= 0 ? fphud02_claim.why : "",
        s.want, input01.signature);
}
kja_fphud02::PartyGate fphud02_gate(const kja_script::Sample& scene) {
    kja_fphud02::PartyGate g{};
    g.base = qs01_gate(scene);
    g.base.keys = fphud02_cfg.party_keys && fphud02_claim.bound != 0;
    g.live = control.active;
    g.resuming = handoff.resuming;
    g.switching = party02.pending;
    return g;
}
// KjaKeyboard (game thread, every DirectInput poll, before any INPUT01 path): observe the resolved swap/ChangeChar keys
// (read only: they always reach K2), then the one F2/F3 decision: gate open -> swallowed + latched; closed ->
// untouched.
void fphud02_keyboard(kja::KeyEvent** pack, uint32_t* count, const kja_script::Sample& scene) {
    if (!pack || !*pack || !count || *count > 256) return;
    auto ev = reinterpret_cast<kja_qs01::Event*>(*pack);
    const uint64_t now = GetTickCount64();
    if (const unsigned n = kja_fphud02::presses_of(ev, *count, fphud02_swap_dik)) {
        fphud02_swap_keys += n;
        fphud02_watch.press(now);
    }
    if (const unsigned n = kja_fphud02::presses_of(ev, *count, fphud02_change_dik)) {
        fphud02_change_keys += n;
        kja_fphud02_native::st.cap_fired[kja_fphud02::CAP_CHANGE] = now;
    }
    if (!fphud02_cfg.party_keys || !fphud02_claim.bound) return;
    const auto g = fphud02_gate(scene);
    kja_qs01::Block why{};
    const auto b = kja_fphud02::party_gate(g, why);
    if (b != kja_fphud02::PBlock::none) {
        if (g.base.requested && g.base.action_mode &&
            kja_fphud02::party_presses(ev, *count, fphud02_cfg.party_key, fphud02_claim.bound)) {
            ++fphud02_refused_presses;
            fphud02_refused_block = b;
            fphud02_refused_why = why;
        }
        return;
    }
    *count = kja_fphud02::party_poll(ev, *count, true, fphud02_cfg.party_key, fphud02_claim.bound, fphud02_latch, now,
                                     fphud02_swallowed);
}
// KjaFrame (game thread, after qs01_frame; polled_equipment is this frame's published loadout).
void fphud02_frame(const kja_script::Sample& scene) {
    if (GetCurrentThreadId() != game_thread) return;
    const uint64_t now = GetTickCount64();
    const bool fp = kja_fpv01::wants_hud();
    if (fphud02_was_fp && !fp)
        kja_fphud02_native::caps_hide(); // owned clones are freed when FP ends (rebuilt on the next entry)
    fphud02_was_fp = fp;
    // H: a swap-key press is logged once (proof it reached K2 with K2's own meaning); the loadout confirms the swap.
    if (fphud02_swap_keys != fphud02_swap_keys_logged) {
        fphud02_swap_keys_logged = fphud02_swap_keys;
        fphud02_log(
            "FPHUD02 swap key=%s dik=0x%02X action265 owner=%s presses=%u passed_to_k2=1 ctx=%d fp=%d live=%d paused=%d",
            kja_fphud02_native::st.texts.t[kja_fphud02::CAP_SWAP], unsigned(fphud02_swap_dik),
            fphud02_swap_dik > 0 ? kja_input::owner_name(input01.owners[kja_input::Action][fphud02_swap_dik]) : "-",
            fphud02_swap_keys, int(input_context), int(fp), int(control.active), int(scene.pause));
    }
    if (fphud02_change_keys != fphud02_change_keys_logged) {
        fphud02_change_keys_logged = fphud02_change_keys;
        fphud02_log("FPHUD02 changechar key=%s dik=0x%02X action206 presses=%u passed_to_k2=1 fp=%d live=%d",
                    kja_fphud02_native::st.texts.t[kja_fphud02::CAP_CHANGE], unsigned(fphud02_change_dik),
                    fphud02_change_keys, int(fp), int(control.active));
    }
    kja_fphud02::Loadout l{};
    if (host.player_valid && (polled_equipment.flags & KJA_EQUIP_VALID)) {
        l.valid = true;
        l.player = polled_equipment.player_id;
        l.right = polled_equipment.right.object_id;
        l.left = polled_equipment.left.object_id;
        l.spare_right = polled_equipment.spare_right.object_id;
        l.spare_left = polled_equipment.spare_left.object_id;
    }
    const auto e = fphud02_watch.step(l, now, fphud02_cfg.swap_answer_ms);
    if (e == kja_fphud02::SwapEv::swapped || e == kja_fphud02::SwapEv::unanswered)
        fphud02_log(
            "FPHUD02 swap result=%s right=%08x left=%08x spare=%08x/%08x pressed_swaps=%u swaps=%u unanswered=%u fp=%d live=%d%s",
            kja_fphud02::swap_ev_name(e), l.right, l.left, l.spare_right, l.spare_left, fphud02_watch.pressed_swaps,
            fphud02_watch.swaps, fphud02_watch.unanswered, int(fp), int(control.active),
            e == kja_fphud02::SwapEv::unanswered
                ? " (no weapon-set change: K2's 1 s swap cooldown, area rule or empty sets)"
                : "");
    if (fphud02_refused_presses != fphud02_refused_logged) {
        fphud02_refused_logged = fphud02_refused_presses;
        fphud02_log("FPHUD02 party key refused reason=%s (passed to K2 untouched) refused=%u",
                    kja_fphud02::pblock_name(fphud02_refused_block, fphud02_refused_why), fphud02_refused_presses);
    }
    if (!fphud02_latch.pending()) return;
    // A fresh gate (not the frame-start sample): a press latched just before a menu/dialogue/load or a switch began is
    // dropped.
    const auto g = fphud02_gate(kja_script::read());
    kja_qs01::Block why{};
    const auto b = kja_fphud02::party_gate(g, why);
    const unsigned closed = fphud02_latch.dropped_closed;
    const int key =
        fphud02_latch.take(b == kja_fphud02::PBlock::none, now, fphud02_cfg.party_guard_ms, fphud02_cfg.latch_ms);
    if (fphud02_latch.dropped_closed != closed)
        fphud02_log("FPHUD02 party key dropped reason=%s (gate closed before dispatch; nobody acted)",
                    kja_fphud02::pblock_name(b, why));
    if (key < 0) return;
    const uintptr_t mi = kja_hud::resolve_main();
    if (!mi) {
        fphud02_log("FPHUD02 party key=%s portrait=%d result=no_interface",
                    kja_input::key_name(fphud02_cfg.party_key[key]).c_str(), key + 2);
        return;
    }
    const auto d = kja_fphud02_native::dispatch(mi, key);
    if (d.ok) kja_fphud02_native::st.cap_fired[kja_fphud02::CAP_PARTY2 + key] = now;
    fphud02_log(
        "FPHUD02 party key=%s portrait=%d index=%d result=%s leader=%08x fp=%d live=%d (K2 OnCharacterClicked 0x00752050; COMP01 logs the switch)",
        kja_input::key_name(fphud02_cfg.party_key[key]).c_str(), key + 2, d.index,
        d.fault ? "fault"
        : d.ok  ? "clicked"
                : kja_fphud02::ppick_name(d.pick),
        polled_equipment.player_id, int(fp), int(control.active));
}
void fphud02_status() {
    const auto& t = kja_fphud02_native::stats;
    const auto& w = fphud02_watch;
    const auto& L = fphud02_latch;
    log("FPHUD02 draws=%u party=%u menu=%u swap=%u toggles=%u effects=%u flash_draws=%u faults=%u caps=%u cap_builds=%u cap_faults=%u swap_keys=%u swaps=%u pressed_swaps=%u unanswered=%u changechar_keys=%u party_claimed=0x%X latched=%u fired=%u swallowed=%u refused=%u dropped_closed=%u dropped_stale=%u guard=%u second=%u clicked=%u pick_refused=%u dispatch_faults=%u",
        t.draws, t.party, t.menu, t.swap, t.toggles, t.effects, t.flash_draws, t.faults, t.label_draws, t.label_builds,
        t.label_faults, fphud02_swap_keys, w.swaps, w.pressed_swaps, w.unanswered, fphud02_change_keys,
        fphud02_claim.bound, L.latched, L.fired, fphud02_swallowed, fphud02_refused_presses, L.dropped_closed,
        L.dropped_stale, L.refused_guard, L.dropped_second, t.dispatched, t.refused, t.dispatch_faults);
}
