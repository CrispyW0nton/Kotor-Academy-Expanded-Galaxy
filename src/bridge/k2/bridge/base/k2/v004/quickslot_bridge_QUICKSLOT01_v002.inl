// Bridge glue for number keys 2-7 -> the six KOTOR quick slots in JKA mode, the digit labels and the quickbar-style
// Force selector switch. Included in the bridge's anonymous namespace right before
// force_selector_bridge_QUICKSLOT01_v002.inl (which supersedes force_selector_bridge_HUD03_v003.inl; never include
// both). Supersedes the unmerged quickslot_bridge_QUICKSLOT01_v001.inl. Every decision is a function of the pure core
// (quickslot_core_QUICKSLOT01_v002.h) or the overlay helper (quickslot_overlay_QUICKSLOT01_v002.h), both tested offline
// on the production code; this file only gathers bridge state and logs. Hooks (all marked "QUICKSLOT01" in
// bridge_v004.cpp): qs01_configure + qs01_claim_keys in initialize (after INTERACT01's bind, before kja_input::maps;
// the INPUT01 table is NOT modified), qs01_keyboard at the top of KjaKeyboard (before every INPUT01 filter path),
// qs01_frame in KjaFrame (after hud03_lifetime), qs01_overlay_tick at the end of KjaFrame (after modcov_frame and after
// this frame's kja_hud_apply), qs01_status in "kja status". No detour; native addresses: the RE'd click handler,
// SelectNextSelfAction, K2's text-colour setter and three read-only flags (quickslot_native_QUICKSLOT01_v002.h).
// Rollback ([kja] in kja_bridge.ini): quickslot_keys=0, quickslot_labels=0 (no digits, the main vtable is never armed
// by QUICKSLOT01), quickslot_pause_keys=0 (plain pause keeps K2's native meanings), quickslot_alt_cycles=0,
// force_selector_style=0, quickslot_label_alpha=15..100 (default 55).
kja_qs01::Config qs01_cfg;
kja_qs01::Latch qs01_latch;
kja_qs01::BindResult qs01_bound;
kja_qs01::Block qs01_block = kja_qs01::Block::disabled, qs01_logged_block = kja_qs01::Block::none,
                qs01_refused_block = kja_qs01::Block::none;
bool qs01_labels_wanted = false;
unsigned qs01_swallowed = 0, qs01_refused_presses = 0, qs01_refused_logged = 0, qs01_log_lines = 0,
         qs01_log_suppressed = 0;
unsigned qs01_dropped_closed_logged = 0, qs01_dropped_stale_logged = 0, qs01_arms[3]{};
kja_qs01::Arm qs01_last_arm = kja_qs01::Arm::none;
uint64_t qs01_log_window = 0;
using Qs01Render = void(__fastcall*)(uintptr_t, void*, float);
uintptr_t qs01_prev_render = 0;
void __fastcall modcov_render(uintptr_t self, void* edx, float dt); // (defined later in this anonymous namespace)
void qs01_log(const char* fmt, ...) {
    const uint64_t now = GetTickCount64();
    if (now - qs01_log_window >= 1000) {
        qs01_log_window = now;
        qs01_log_lines = 0;
        if (qs01_log_suppressed) {
            log("QUICKSLOT01 suppressed=%u (budget 24 lines/s)", qs01_log_suppressed);
            qs01_log_suppressed = 0;
        }
    }
    if (++qs01_log_lines > 24) {
        ++qs01_log_suppressed;
        return;
    }
    char line[512];
    va_list a;
    va_start(a, fmt);
    vsnprintf(line, sizeof(line), fmt, a);
    va_end(a);
    log("%s", line);
}
void qs01_note(const char* s) {
    qs01_log("%s", s);
}
void qs01_configure(const wchar_t* ini) {
    if (native_enabled && GetPrivateProfileIntW(L"kja", L"quick_consumables_self", 1, ini)) {
        const bool ready = kja_playfix_quick::install(game_thread, &log);
        log("K1PLAYFIX01 quick-self ready=%d", int(ready));
    }
    qs01_cfg.keys = GetPrivateProfileIntW(L"kja", L"quickslot_keys", 1, ini) != 0;
    qs01_cfg.pause_keys = GetPrivateProfileIntW(L"kja", L"quickslot_pause_keys", 1, ini) != 0;
    qs01_cfg.labels = GetPrivateProfileIntW(L"kja", L"quickslot_labels", 1, ini) != 0;
    qs01_cfg.force_style = GetPrivateProfileIntW(L"kja", L"force_selector_style", 1, ini) != 0;
    qs01_cfg.alt_cycles = GetPrivateProfileIntW(L"kja", L"quickslot_alt_cycles", 1, ini) != 0;
    qs01_cfg.label_alpha_pct =
        kja_qs01::clamp_alpha(int(GetPrivateProfileIntW(L"kja", L"quickslot_label_alpha", 55, ini)));
    qs01_cfg.guard_ms = std::clamp(GetPrivateProfileIntW(L"kja", L"quickslot_guard_ms", 120, ini), 0u, 1000u);
    kja_qs01_native::report = qs01_note;
    kja_qs01_native::labels.enabled = qs01_cfg.labels;
    kja_qs01_native::labels.alpha_pct = qs01_cfg.label_alpha_pct;
    kja_qs01_native::labels.flash_ms = qs01_cfg.flash_ms;
    kja_qs01_native::labels.thread = GetCurrentThreadId();
    log("QUICKSLOT01 v002 configured keys=%d pause_keys=%d labels=%d label_alpha=%d guard_ms=%u alt_cycles=%d force_selector_style=%d (2-7 -> quick slots 1-6 in JKA mode; click 0x007516B0, cycle 0x00752450)",
        int(qs01_cfg.keys), int(qs01_cfg.pause_keys), int(qs01_cfg.labels), qs01_cfg.label_alpha_pct, qs01_cfg.guard_ms,
        int(qs01_cfg.alt_cycles), int(qs01_cfg.force_style));
}
// After INTERACT01's bind and before kja_input::maps: which of DIK 3..8 are ours. The table itself is untouched.
void qs01_claim_keys() {
    qs01_bound = {};
    if (!qs01_cfg.keys) {
        log("QUICKSLOT01 keys off (quickslot_keys=0): K2 keeps 2/3 target and 4-7 group hotkeys");
        return;
    }
    qs01_bound = kja_qs01::eligible(input01);
    kja_qs01_native::labels.bound = qs01_bound.bound;
    log("QUICKSLOT01 claim keys=2-7 claimed_mask=0x%02X ctx=Action owners=unchanged(K2) signature=%u%s%s",
        qs01_bound.bound, input01.signature, qs01_bound.refused_key >= 0 ? " refused=" : "",
        qs01_bound.refused_key >= 0 ? qs01_bound.why : "");
}
kja_qs01::Gate qs01_gate(const kja_script::Sample& s) {
    kja_qs01::Gate g{};
    g.keys = qs01_cfg.keys && qs01_bound.bound != 0;
    g.pause_keys = qs01_cfg.pause_keys;
    g.native_ok = native_enabled && mask_keys && input01.valid;
    g.requested = control.requested;
    g.action_mode = control.combat_mode == KJA_COMBAT_ACTION;
    g.foreground = host.foreground;
    g.player_valid = host.player_valid;
    g.gui = s.gui;
    g.console = kja_qs01_native::console_open();
    g.popup = kja_qs01_native::popup_open();
    g.party = s.party;
    g.approach = s.approach;
    g.server_dialogue = s.server_dialogue;
    g.client_dialogue = s.client_dialogue;
    g.cutscene = s.cutscene;
    g.movie = s.movie;
    g.stunt = s.stunt;
    g.loading = s.loading;
    g.no_world = s.no_world;
    g.fault = s.fault;
    g.pause = s.pause;
    return g;
}
// KjaKeyboard (game thread, every DirectInput poll, before any INPUT01 path), with that poll's fresh kja_script sample:
// the one place a 2-7 press is decided. Gate open -> swallowed (K2 never sees it) and latched for KjaFrame. Gate closed
// -> the untouched native stream (dialogue replies, menus, the action popup, Classic hotkeys: K2 keeps 2-7 in every
// context).
void qs01_keyboard(kja::KeyEvent** pack, uint32_t* count, const kja_script::Sample& scene) {
    if (!qs01_cfg.keys || !qs01_bound.bound || !pack || !*pack || !count || *count > 256) return;
    auto ev = reinterpret_cast<kja_qs01::Event*>(*pack);
    const auto g = qs01_gate(scene);
    const auto block = kja_qs01::gate(g);
    if (block != kja_qs01::Block::none) {
        if (g.requested && g.action_mode && kja_qs01::presses(ev, *count, qs01_bound.bound)) {
            ++qs01_refused_presses;
            qs01_refused_block = block;
        }
        return;
    }
    *count = kja_qs01::poll(ev, *count, true, qs01_bound.bound, qs01_latch, GetTickCount64(), qs01_swallowed);
}
// An item that opens K2's portrait choice from a quick slot in JKA mode is used on the controlled character at once.
uint64_t qs355_until = 0;
void qs355_self(uint64_t now) {
    if (!qs355_until) return;
    if (now > qs355_until || !control.active) {
        qs355_until = 0;
        return;
    }
    const auto mi = kja_hud::resolve_main();
    if (!mi) return;
    __try {
        if (*reinterpret_cast<const int*>(mi + 0x15230) == 0) return;
        static const unsigned char pre[3] = {0x55, 0x8b, 0xec};
        const auto btn = mi + 0x1f34 + 0xbf8;
        if (memcmp(reinterpret_cast<const void*>(0x00752050), pre, 3) ||
            *reinterpret_cast<const int*>(btn + 0x5c) != 1 || !*reinterpret_cast<const int*>(btn + 0x50)) {
            qs355_until = 0;
            return;
        }
        qs355_until = 0;
        reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t)>(0x00752050)(mi, btn);
        log("MEDPAC355 used on the controlled character");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        qs355_until = 0;
    }
}
// An entry whose callback (entry+0xC, adjust +0x10 = 0) is 0x007791A0 casts spells.2da row (entry ID & 0xDFFFFFFF);
// rows 0x102..0x10C take 0x0077D120 and stay native. In JKA mode such a press is cast through kja_force02's F path
// instead of K2's click (whose cast took the camera).
bool qs60_divert(uintptr_t mi, int g, uint64_t now) {
    if (!kja_force02::quick_enabled) return false;
    bool alt_ok = true;
    if (kja_qs01::op_for(kja_qs01_native::alt_held(alt_ok), qs01_cfg.alt_cycles) != kja_qs01::Op::click) return false;
    kja_qs01_native::SlotView v;
    if (!kja_qs01_native::read_slot(mi, g, v) || v.slot.count <= 0 || v.slot.group_id != g) return false;
    int k = kja_qs01::entry_index(v.slot);
    if (k < 0) k = 0; // ExecuteSelfAction: the selected entry, else entry 0
    uint32_t spell = 0;
    __try {
        const auto data = *reinterpret_cast<const uintptr_t*>(mi + kja_qs01_native::LISTS +
                                                              uint32_t(g) * kja_qs01_native::LIST_STRIDE);
        if (!data) return false;
        const auto e = data + uint32_t(k) * kja_qs01_native::ENTRY_SIZE;
        if (*reinterpret_cast<const uintptr_t*>(e + 0xc) != 0x007791a0u ||
            *reinterpret_cast<const int32_t*>(e + 0x10) != 0)
            return false;
        if (!(*reinterpret_cast<const uint32_t*>(e + 0x30) & 1u)) return false; // disabled: K2 prints its own refusal
        spell = *reinterpret_cast<const uint32_t*>(e + 8) & 0xdfffffffu;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (spell >= 0x102 && spell <= 0x10c) return false;
    if (!kja_force02::quick_request(spell)) return false; // not a power the F path knows: K2's click, as before
    kja_qs01_native::labels.fired_at[g] = now;
    qs01_log("QUICKLIVE60 key=%c slot=%d spell=%u route=jka_cast (K2 click skipped)", kja_qs01::digit_for_slot(g),
             g + 1, spell);
    return true;
}
// KjaFrame, after host/scripted are sampled: latched presses -> K2's own click (or cycle) on that quick slot; label
// state.
void qs01_frame(const kja_script::Sample& scene) {
    if (GetCurrentThreadId() != game_thread) return;
    const auto g = qs01_gate(scene);
    const auto block = kja_qs01::gate(g);
    const bool open = block == kja_qs01::Block::none;
    if (block != qs01_block) {
        if (g.keys && g.requested && (block != qs01_logged_block))
            qs01_log("QUICKSLOT01 gate %s -> %s paused=%d fp=%d live=%d", kja_qs01::block_name(qs01_block),
                     kja_qs01::block_name(block), int(scene.pause), int(kja_fpv01::wants_hud()), int(control.active));
        qs01_logged_block = block;
        qs01_block = block;
    }
    if (qs01_refused_presses != qs01_refused_logged) {
        qs01_refused_logged = qs01_refused_presses;
        qs01_log("QUICKSLOT01 press refused reason=%s (passed to K2 untouched) refused=%u",
                 kja_qs01::block_name(qs01_refused_block), qs01_refused_presses);
    }
    qs01_labels_wanted = qs01_cfg.labels && open;
    kja_qs01_native::labels.desc_stub_vt = kja_hud::copy_vt(kja_hud::state(), kja_hud::CLS_LABEL);
    kja_qs01_native::labels.desc_forced = kja_fpv01::wants_hud();
    const uint64_t now = GetTickCount64();
    unsigned fire = 0;
    if (const LONG pad53 =
            InterlockedExchange(&medpad53_want, 0)) { // LT + D-pad up / down = quick slot keys 3 / 4 by the pad
        auto pg = qs01_gate(kja_script::read());
        const bool kotor = !pg.requested || !pg.action_mode;
        pg.keys = true;
        pg.requested = true;
        pg.action_mode = true; // KOTOR mode too: the same click the mouse gives the slot
        const auto pb = kja_qs01::gate(pg);
        const uintptr_t pmi = pb == kja_qs01::Block::none ? kja_hud::resolve_main() : 0;
        for (int s = 1; s <= 2; ++s)
            if (pad53 & (1L << s)) {
                const char key = kja_qs01::digit_for_slot(s);
                if (pb != kja_qs01::Block::none) {
                    qs01_log("MEDPAD53 quick slot by the pad key=%c refused reason=%s", key, kja_qs01::block_name(pb));
                    continue;
                }
                if (!pmi) {
                    qs01_log("MEDPAD53 quick slot by the pad key=%c result=no_interface", key);
                    continue;
                }
                if (qs01_latch.last_fire[s] && now >= qs01_latch.last_fire[s] &&
                    now - qs01_latch.last_fire[s] < qs01_cfg.guard_ms)
                    continue;
                qs01_latch.last_fire[s] = now ? now : 1;
                const auto r = kja_qs01_native::fire(pmi, s, false);
                if (r.ok) kja_qs01_native::labels.fired_at[s] = now;
                if (r.ok && control.active) qs355_until = now + 700; // On the controlled character at once
                qs01_log("MEDPAD53 quick slot by the pad key=%c group=%d mode=%s result=%s entry=%d/%d id=%08x", key, s,
                         kotor ? "kotor" : "jka",
                         r.fault ? "fault"
                         : r.ok  ? "clicked"
                                 : kja_qs01::pick_name(r.pick),
                         r.index + 1, r.count, r.entry);
            }
    }
    if (qs01_latch.pending()) {
        // A fresh gate (not the frame-start sample): a press latched just before a menu/dialogue/load opened is
        // dropped.
        const auto fresh = qs01_gate(kja_script::read());
        const auto fresh_block = kja_qs01::gate(fresh);
        fire = qs01_latch.take(fresh_block == kja_qs01::Block::none, now, qs01_cfg.guard_ms, qs01_cfg.latch_ms);
        if (qs01_latch.dropped_closed != qs01_dropped_closed_logged) {
            qs01_dropped_closed_logged = qs01_latch.dropped_closed;
            qs01_log("QUICKSLOT01 latched press dropped reason=%s (gate closed before dispatch; nobody acted)",
                     kja_qs01::block_name(fresh_block));
        }
        if (qs01_latch.dropped_stale != qs01_dropped_stale_logged) {
            qs01_dropped_stale_logged = qs01_latch.dropped_stale;
            qs01_log("QUICKSLOT01 latched press dropped reason=stale (> %u ms)", qs01_cfg.latch_ms);
        }
    }
    const uintptr_t mi = (fire || qs01_labels_wanted) ? kja_hud::resolve_main() : 0;
    for (int s = 0; s < kja_qs01::SLOTS; ++s) {
        if (mi && qs01_labels_wanted) {
            kja_qs01_native::SlotView v;
            kja_qs01_native::labels.empty[s] = kja_qs01_native::read_slot(mi, s, v) && v.slot.count == 0;
        }
        if (!(fire & (1u << s))) continue;
        if (!mi) {
            qs01_log("QUICKSLOT01 key=%c slot=%d result=no_interface", kja_qs01::digit_for_slot(s), s + 1);
            continue;
        }
        if (control.active && qs60_divert(mi, s, now)) continue; // A Force power -> the F path
        const auto r = kja_qs01_native::fire(mi, s, qs01_cfg.alt_cycles);
        if (r.ok) kja_qs01_native::labels.fired_at[s] = now;
        if (r.ok && r.op == kja_qs01::Op::click && control.active) qs355_until = now + 700;
        qs01_log(
            "QUICKSLOT01 key=%c slot=%d group=%d op=%s result=%s entry=%d/%d id=%08x selected=%08x after=%08x alt=%d%s paused=%d fp=%d live=%d%s",
            kja_qs01::digit_for_slot(s), s + 1, s, kja_qs01::op_name(r.op),
            r.fault ? "fault"
            : r.ok  ? (r.op == kja_qs01::Op::cycle ? "cycled" : "clicked")
                    : kja_qs01::pick_name(r.pick),
            r.index + 1, r.count, r.entry, r.selected, r.selected_after, int(r.alt), r.alt_ok ? "" : "(unreadable)",
            int(scene.pause), int(kja_fpv01::wants_hud()), int(control.active),
            r.fault ? " (native call skipped or faulted)" : "");
    }
    qs355_self(now);
}
// Main-interface Render slot 14 chain (the MODCOV01/VERT05 pattern): previous slot first (MODCOV01 -> VERT05 -> HUD02
// main_render, i.e. the whole native HUD and the HUD02 overlay chain incl. The Force selector), then the digits on top.
void __fastcall qs01_render(uintptr_t self, void* edx, float dt) {
    const auto prev = qs01_prev_render ? reinterpret_cast<Qs01Render>(qs01_prev_render) : &modcov_render;
    prev(self, edx, dt);
    if (GetCurrentThreadId() == game_thread && qs01_labels_wanted)
        kja_qs01_native::labels_frame(self, dt, GetTickCount64());
}
// End of KjaFrame, after modcov_frame and after this frame's kja_hud_apply: chain our Render slot and arm HUD02's main
// vtable copy only when that cannot bring K2's hidden Action-mode controls back (kja_qs01::overlay_arm). The copy is
// disarmed again at the top of every KjaFrame by peer05_overlay_restore, exactly as for VERT05/MODCOV01.
void qs01_overlay_tick() {
    if (GetCurrentThreadId() != game_thread) return;
    if (!qs01_labels_wanted) {
        kja_qs01_native::labels_hide();
        return;
    }
    __try {
        if (!kja_hud02::build()) return;
        const auto mi = kja_hud::resolve_main();
        if (!mi) return;
        const auto r = kja_qs01_overlay::arm(mi, true, kja_hud::state().swapped_now > 0,
                                             reinterpret_cast<uintptr_t>(&qs01_render), qs01_prev_render);
        ++qs01_arms[unsigned(r.arm)];
        if (r.arm != qs01_last_arm) {
            qs01_log("QUICKSLOT01 digit overlay %s -> %s (hud_hidden=%d hud02=%d fp=%d paused=%d)",
                     kja_qs01::arm_name(qs01_last_arm), kja_qs01::arm_name(r.arm), kja_hud::state().swapped_now,
                     int(kja_hud02::runtime.active), int(kja_fpv01::wants_hud()), int(host.paused));
            qs01_last_arm = r.arm;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log("QUICKSLOT01 label overlay qualification refused");
    }
}
void qs01_status() {
    const auto& t = kja_qs01_native::stats;
    log("QUICKSLOT01 keys=%d claimed=0x%02X gate=%s latched=%u fired=%u cycled=%u swallowed=%u refused_closed=%u dropped_closed=%u dropped_stale=%u refused_guard=%u clicked=%u empty=%u disabled=%u single=%u mismatch=%u faults=%u labels=%d overlay_arm=%u chain=%u none=%u desc_yields=%u label_draws=%u label_builds=%u label_faults=%u",
        int(qs01_cfg.keys), qs01_bound.bound, kja_qs01::block_name(qs01_block), qs01_latch.latched, qs01_latch.fired,
        t.cycled, qs01_swallowed, qs01_refused_presses, qs01_latch.dropped_closed, qs01_latch.dropped_stale,
        qs01_latch.refused_guard, t.dispatched, t.empty, t.disabled, t.single, t.mismatch, t.faults,
        int(qs01_cfg.labels), qs01_arms[2], qs01_arms[1], qs01_arms[0], kja_qs01_native::labels.desc_yields,
        t.label_draws, t.label_builds, t.label_faults);
}
