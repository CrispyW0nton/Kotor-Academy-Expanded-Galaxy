// Replaces first_person_pause_FPV03_v001.inl (never include both): same symbols, so FPV01/FPV02/HUD03 callers are
// unchanged. Included after camera_native, before FPV02, inside the bridge namespace. Presentation only: no gameplay
// ownership, no JA input/animation advance during pause.
//
// Root cause fixed [C, code + c006 log]: a plain pause (Space, middle mouse, "Party Member Down") is client mask 2.
// kja_script::scripted_pause excludes mask 2, so FPV03's `read.pause` was always false, fpv03_paused never held, FPV01
// handed off to 3P in the same frame, and the hold path released the camera. FPV04 reads the raw client pause mask
// (*(client+4)+0x1CC, readers 0x00784420/0x00784440), keeps every gui/party/dialogue/load/movie barrier (so Esc and
// menus still hand back to native 3P), renders the frozen FP pose from the hold path, re-remembers an equipment or
// model change instead of dropping FP, and bridges the first frames after unpause so resume does not hand off.
kja_fpv03::Pause fpv03_pause;
kja_ja_block fpv03_pose{};
int fpv03_o1 = -1, fpv03_o2 = -1;
bool fpv03_in_pause_render = false;
bool fpv03_pause_logged = false;
unsigned fpv03_pause_draws = 0;
using Fpv03ClientCreature = uintptr_t(__thiscall*)(uintptr_t);
Fpv03ClientCreature fpv03_get_client_creature = reinterpret_cast<Fpv03ClientCreature>(0x73f450);
kja_script::Sample (*fpv03_read_script)() = kja_script::read;
uintptr_t fpv03_application() {
    return *reinterpret_cast<uintptr_t*>(0xa1b4a4);
}
uintptr_t (*fpv03_get_application)() = fpv03_application;
uintptr_t fpv03_client_creature() {
    const auto app = fpv03_get_application();
    const auto client = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
    return client ? fpv03_get_client_creature(client) : 0;
}
// Raw client pause mask: bit 1 (2) = player pause / auto-pause / focus pause (AppOnFocusLost 0x0040BC40), bit 0 (1) =
// the scripted pause kja_script::read reports as `pause`.
uint8_t fpv04_raw_mask() {
    const auto app = fpv03_get_application();
    const auto client = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
    const auto ci = client ? *reinterpret_cast<uintptr_t*>(client + 4) : 0;
    return ci ? *reinterpret_cast<uint8_t*>(ci + 0x1cc) : 0;
}
uint8_t (*fpv04_read_mask)() = fpv04_raw_mask;
uint64_t fpv04_tick_ms() {
    return GetTickCount64();
}
uint64_t (*fpv04_now)() = fpv04_tick_ms;
unsigned fpv04_resume_ms = 1000; // unpause bridge until the live path sees an unpaused JA block
bool fpv04_resuming = false;
uint64_t fpv04_resume_at = 0;
unsigned fpv04_rebinds = 0, fpv04_refusals = 0, fpv04_hold_draws = 0;
// fpv04_render_frame = the last frame the FP camera was applied (fpv04_apply, or the live path's camera_begin before
// fpv03_remember) or the hold began. More than fpv04_render_grace frames without one drops the pause (`FPV04 pause
// refused term=render`), so PAUSE02 falls back to its 3P policy instead of swallowing RMB and clamping the latch on a
// native 3P view. fpv04_fp_pause (the PAUSE02 hook) additionally needs an apply within the last frame.
unsigned fpv04_render_grace = 3, fpv04_render_drops = 0;
uint32_t fpv04_render_frame = 0;
void fpv04_rendered() {
    fpv04_render_frame = frame;
}
bool fpv04_render_recent(unsigned frames) {
    return frame - fpv04_render_frame <= frames;
}
bool fpv04_render_stale() {
    return !fpv04_render_recent(fpv04_render_grace);
}
// When it starts on the FP pause's resume bridge, keep the frozen FP camera through the animation (bounded by
// fpv04_item_cap_ms), then restart the ordinary resume bridge.
bool fpv04_item = false;
uint64_t fpv04_item_at = 0;
unsigned fpv04_item_cap_ms = 5000, fpv04_items = 0;
bool fpv04_item_now() {
    return fpv04_item_anim_seen && frame - fpv04_item_anim_frame <= 1;
}
const char* fpv04_last_term = nullptr;
bool fp365_identity(kja_fpv03::Identity& v, int o1, int o2) {
    v = {};
    v.module = cam_module();
    v.creature = fpv03_client_creature();
    if (!v.module || !v.creature || o1 < 0) return false;
    // Reuse the path already qualified by discover_gob; never dereference a cached Gob after load or switch. The
    // current creature must match below.
    const auto visual = *reinterpret_cast<uintptr_t*>(v.creature + o1);
    v.gob = visual ? (o2 >= 0 ? *reinterpret_cast<uintptr_t*>(visual + o2) : visual) : 0;
    if (!v.gob) return false;
    v.camera = *reinterpret_cast<uintptr_t*>(v.module + 0x40);
    v.model = *reinterpret_cast<uintptr_t*>(v.gob + 0x84);
    v.root = *reinterpret_cast<uintptr_t*>(v.gob + 0x98);
    if (!v.camera || *reinterpret_cast<uintptr_t*>(v.camera) != 0x98c45c || !v.model || !v.root ||
        *reinterpret_cast<uintptr_t*>(v.root + 0x40) != v.gob)
        return false;
    v.node = *reinterpret_cast<uintptr_t*>(v.root + 4);
    v.actor = polled_equipment.player_id;
    v.area = kja_target02::area;
    v.equipment = polled_equipment.revision;
    return v.node != 0 && ((*reinterpret_cast<uint32_t*>(v.creature + 4) & 0x7fffffffu) == v.actor);
}
bool fpv03_identity(kja_fpv03::Identity& v) {
    return fp365_identity(v, fpv03_o1, fpv03_o2);
}
uintptr_t fpv03_pause_body() {
    if (!fpv03_pause.ready) return 0;
    kja_fpv03::Identity current{};
    return fpv03_identity(current) && fpv03_pause.identity.same(current) ? current.gob : 0;
}
// Barrier name for the refusal log. Esc/options/inventory menus are `gui` and hand back to native 3P on purpose.
const char* fpv04_term(const kja_script::Sample& s) {
    if (s.fault) return "fault";
    if (s.loading) return "load";
    if (s.movie) return "movie";
    if (s.stunt || s.cutscene) return "cutscene";
    if (s.server_dialogue || s.client_dialogue) return "dialogue";
    if (s.approach) return "approach";
    if (s.party) return "party";
    if (s.gui) return "gui";
    if (s.no_world) return "no_world";
    return nullptr;
}
void fpv04_refuse(uint8_t mask, const char* term) {
    // Only refusals of an actual FP pause are interesting; live-frame barriers are FPV01's business.
    if (!mask || !fpv03_pause.ready || term == fpv04_last_term) return;
    fpv04_last_term = term;
    ++fpv04_refusals;
    log("FPV04 pause refused term=%s mask=%u actor=%08x holding=%d refusals=%u", term, unsigned(mask),
        fpv03_pause.identity.actor, int(fpv03_pause.holding), fpv04_refusals);
}
// Same actor, area, module, camera and client creature: an equip/unequip (shield, armour, belt) during the pause
// re-remembers instead of dropping FP. The body hide (camera_begin_CAM01 -> fpv01_hide_body) and the FPV02 snapshot
// (paused => no pose-cache requirement) re-run from the new identity every frame, so the new model is hidden too.
bool fpv04_rebind(const kja_fpv03::Identity& c) {
    auto& id = fpv03_pause.identity;
    if (c.module != id.module || c.camera != id.camera || c.creature != id.creature || c.actor != id.actor ||
        c.area != id.area)
        return false;
    const char* why = c.equipment != id.equipment ? "equipment"
                      : c.model != id.model       ? "model"
                      : c.gob != id.gob           ? "gob"
                      : c.root != id.root         ? "root"
                                                  : "node";
    ++fpv04_rebinds;
    log("FPV04 pause re_remember reason=%s actor=%08x equipment=%u->%u gob=%08x->%08x model=%08x->%08x rebinds=%u", why,
        c.actor, id.equipment, c.equipment, unsigned(id.gob), unsigned(c.gob), unsigned(id.model), unsigned(c.model),
        fpv04_rebinds);
    id = c;
    return true;
}
bool fpv04_suspended = false; // FP pause behind a menu (gui/party) or focus loss; resumes FP when it closes
void fpv04_drop() {
    fpv03_pause.clear();
    fpv04_resuming = false;
    fpv04_suspended = false;
    fpv04_item = false;
}
// L-a: keep the FP pause only while it renders; else drop it once with term=render (also logged on the unpaused
// bridge).
bool fpv04_render_keep(uint8_t mask) {
    if (!fpv04_render_stale()) return true;
    ++fpv04_render_drops;
    ++fpv04_refusals;
    fpv04_last_term = "render";
    log("FPV04 pause refused term=render mask=%u actor=%08x holding=%d resuming=%d item=%d unrendered_frames=%u drops=%u",
        unsigned(mask), fpv03_pause.identity.actor, int(fpv03_pause.holding), int(fpv04_resuming), int(fpv04_item),
        unsigned(frame - fpv04_render_frame), fpv04_render_drops);
    fpv04_drop();
    return false;
}
bool fpv03_paused() {
    if (!fpv03_pause.ready) {
        fpv04_resuming = false;
        fpv04_suspended = false;
        fpv04_item = false;
        return false;
    }
    uint8_t mask = 0;
    __try {
        mask = fpv04_read_mask();
        auto s = fpv03_read_script();
        s.pause = false; // the raw mask decides "paused"; the script sample only bars
        const auto srv = kja_cb_native::server();
        const auto pc = srv ? kja_cb_native::creature(srv, s.player_id) : 0;
        const char* term = fpv04_term(s);
        const bool live_owner =
            native_enabled && shared && control.requested && control.combat_mode == KJA_COMBAT_ACTION;
        const bool alive = pc && kja_cb_native::hp(pc) > 0 && s.player_id == fpv03_pause.identity.actor;
        // Esc/options/inventory (gui), party selection or alt-tab inside a held FP pause: hand the frame to the native
        // 3P menu, keep the remembered FP pause and take it back when the menu closes while still paused.
        const bool soft = mask && (fpv03_pause.holding || fpv04_suspended) && live_owner && alive &&
                          (term ? (!strcmp(term, "gui") || !strcmp(term, "party")) : !host.foreground);
        if (soft) {
            if (!fpv04_suspended) {
                fpv04_refuse(mask, term ? term : "focus");
                log("FPV04 pause suspended term=%s mask=%u actor=%08x", term ? term : "focus", unsigned(mask),
                    fpv03_pause.identity.actor);
            }
            fpv04_suspended = true;
            fpv03_pause.holding = false;
            fpv04_resuming = false;
            return false;
        }
        const bool ordinary =
            !term && live_owner && host.foreground && kja_script::reason(s, pc != 0) == KJA_SCRIPT_NONE && alive;
        kja_fpv03::Identity current{};
        if (!ordinary) {
            fpv04_refuse(mask, term ? term : "ordinary");
            fpv04_drop();
            return false;
        }
        if (!fpv03_identity(current)) {
            fpv04_refuse(mask, "identity");
            fpv04_drop();
            return false;
        }
        const uint64_t now = fpv04_now();
        if (!mask) {
            fpv04_suspended = false;
            // Unpause: JA still publishes KJA_JA_PAUSED for a frame or two (and Live can take up to the VERT05 window).
            // Keep FP until the live path remembers an unpaused JA block, bounded by fpv04_resume_ms.
            if (fpv03_pause.holding) {
                fpv03_pause.holding = false;
                fpv04_resuming = true;
                fpv04_resume_at = now;
            }
            // M2: the K2 item use animation that starts on this resume bridge keeps the frozen FP camera.
            if (fpv04_item_now() && (fpv04_resuming || fpv04_item)) {
                if (!fpv04_item) {
                    fpv04_item = true;
                    fpv04_item_at = now;
                    ++fpv04_items;
                    log("FPV04 item_hold begin actor=%08x after_unpause_ms=%llu items=%u", fpv03_pause.identity.actor,
                        (unsigned long long)(now >= fpv04_resume_at ? now - fpv04_resume_at : 0), fpv04_items);
                }
                const bool in_cap = now >= fpv04_item_at && now - fpv04_item_at <= fpv04_item_cap_ms;
                if (in_cap && (fpv03_pause.identity.same(current) || fpv04_rebind(current)))
                    return fpv04_render_keep(mask);
                log("FPV04 item_hold end reason=%s actor=%08x ms=%llu", in_cap ? "identity" : "cap",
                    fpv03_pause.identity.actor, (unsigned long long)(now >= fpv04_item_at ? now - fpv04_item_at : 0));
                fpv04_item = false;
                fpv04_resuming = false;
                fpv04_last_term = nullptr;
                return false;
            }
            if (fpv04_item) { // animation over (K2 hands the body back): the ordinary resume bridge covers the resync
                log("FPV04 item_hold end reason=done actor=%08x ms=%llu", fpv03_pause.identity.actor,
                    (unsigned long long)(now >= fpv04_item_at ? now - fpv04_item_at : 0));
                fpv04_item = false;
                fpv04_resuming = true;
                fpv04_resume_at = now;
            }
            if (fpv04_resuming) {
                if (now >= fpv04_resume_at && now - fpv04_resume_at <= fpv04_resume_ms &&
                    (fpv03_pause.identity.same(current) || fpv04_rebind(current)))
                    return fpv04_render_keep(mask);
                fpv04_resuming = false;
            }
            fpv04_last_term = nullptr;
            return false;
        }
        fpv04_resuming = false;
        fpv04_item = false;
        if (fpv04_suspended) {
            // Back from the menu, still paused: re-take the remembered FP pause (equipment may have changed there).
            if (!fpv03_pause.identity.same(current) && !fpv04_rebind(current)) {
                fpv04_refuse(mask, "identity");
                fpv04_drop();
                return false;
            }
            fpv04_suspended = false;
            fpv03_pause.at = now;
            fpv03_pause.holding = true;
            fpv03_pause_logged = false;
            fpv04_last_term = nullptr;
            fpv04_rendered(); // L-a: the render grace restarts with the re-taken hold
            log("FPV04 pause resumed_after_menu mask=%u actor=%08x", unsigned(mask), fpv03_pause.identity.actor);
            return true;
        }
        if (fpv03_pause.holding && !fpv03_pause.identity.same(current) && !fpv04_rebind(current)) {
            fpv04_refuse(mask, "identity");
            fpv04_drop();
            return false;
        }
        // Only the ENTRY is age-bounded (the last live FP frame must be fresh); a held pause may last any time.
        if (!fpv03_pause.holding && (now < fpv03_pause.at || now - fpv03_pause.at > KJA_STALE_MS)) {
            fpv04_refuse(mask, "stale");
            fpv04_drop();
            return false;
        }
        const bool entering = !fpv03_pause.holding;
        if (!fpv03_pause.enter(current, now, true, KJA_STALE_MS)) {
            fpv04_drop();
            return false;
        }
        if (entering) fpv04_rendered(); // L-a: the render grace starts at the pause entry
        return fpv04_render_keep(mask);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fpv04_refuse(mask ? mask : 1, "fault");
        fpv04_drop();
        return false;
    }
}
// PAUSE02 policy hook: a FP pause holds on a raw client pause mask (not the post-unpause bridge) AND the FP camera was
// applied within the last frame (L-a), so a FP pause that cannot render never keeps RMB swallowed / the latch clamped.
bool fpv04_fp_pause() {
    return fpv03_paused() && fpv03_pause.holding && fpv04_render_recent(1);
}
// FIX_PLAN F2.4: while the FP pause holds the full native HUD draws (quickbar with its frame, portraits, menus) and
// FPV01's minimal subset and crosshair do not. Installed as kja_fpv01::hud.hidden in place of fpv01_hud_hidden.
bool fpv04_hud_hidden() {
    if (!fpv01_hud_hidden()) return false;
    __try {
        return !(fpv03_pause.holding && fpv04_read_mask() != 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return true;
    }
}
void fp365_prewarm(uintptr_t mod);
void fpv03_remember(uintptr_t mod, uintptr_t camera, const kja_ja_block& j) {
    fpv03_pause_logged = false;
    fpv04_last_term = nullptr;
    if (j.flags & KJA_JA_THIRD_PERSON) {
        fpv03_pause.clear();
        fpv04_resuming = false;
        fp365_prewarm(mod);
        return;
    }
    // An unpaused JA block on the live path ends the post-unpause bridge; FPV01's own boundary takes over.
    if (!(j.flags & KJA_JA_PAUSED)) {
        fpv04_resuming = false;
        fpv04_item = false;
    }
    fpv03_o1 = gob_o1;
    fpv03_o2 = gob_o2;
    kja_fpv03::Identity current{};
    if (!fpv01_render || !fpv03_identity(current) || current.module != mod || current.camera != camera) {
        fpv03_pause.clear();
        fpv04_resuming = false;
        return;
    }
    fpv04_rendered(); // L-a: the live path applied the FP camera (camera_begin_CAM01) just before this call
    // Keep the frozen pose through the post-unpause bridge: JA has not moved yet.
    if (!fpv04_resuming) fpv03_pose = j;
    fpv03_pause.remember(current, fpv04_now());
}
// Apply the remembered FP camera for this frame. Shared by the hold path and the scripted-barrier path.
bool fpv04_apply(uintptr_t mod, uintptr_t camera, const char* path) {
    if (mod != fpv03_pause.identity.module || camera != fpv03_pause.identity.camera) return false;
    bool applied = false;
    __try {
        fpv03_in_pause_render = true;
        if (camera_begin_CAM01(mod, camera, fpv03_pose)) {
            applied = true;
            ++fpv03_pause_draws;
            fpv04_rendered();
            publish_testcam(camera);
            if (!fpv03_pause_logged) {
                log("FPV04 pause camera_applied=1 path=%s mask=%u resuming=%d actor=%08x area=%08x gob=%08x model=%08x native_authority=retained",
                    path, unsigned(fpv04_read_mask()), int(fpv04_resuming), fpv03_pause.identity.actor,
                    fpv03_pause.identity.area, unsigned(fpv03_pause.identity.gob),
                    unsigned(fpv03_pause.identity.model));
                fpv03_pause_logged = true;
            }
        }
    } __finally {
        fpv03_in_pause_render = false;
    }
    return applied;
}
// KjaBeforeRender hold path (Live inactive because K2 is paused, JA owns the body): called after takeover so the arms
// keep the JA pose. True = FP camera applied; the caller returns WITHOUT release_camera.
bool fpv04_hold_render(uintptr_t mod, uintptr_t camera) {
    if (!fpv03_paused()) return false;
    if (!fpv04_apply(mod, camera, fpv04_resuming ? "resume" : "hold")) return false;
    ++fpv04_hold_draws;
    return true;
}
void fpv03_pause_render(uintptr_t bp) {
    if (!fpv03_paused()) return;
    if (*reinterpret_cast<uintptr_t*>(bp + 4) != 0x7a24ca || pre_render_frame == frame + 1) return;
    const auto mod = *reinterpret_cast<uintptr_t*>(bp - 0x24);
    const auto camera = mod ? *reinterpret_cast<uintptr_t*>(mod + 0x40) : 0;
    if (mod != fpv03_pause.identity.module || camera != fpv03_pause.identity.camera) return;
    pre_render_frame = frame + 1;
    fpv04_apply(mod, camera, "scripted");
}
