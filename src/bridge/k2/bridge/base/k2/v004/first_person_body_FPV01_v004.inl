// Nothing else changes: the body, head and hand-weapon rules. A holster Gob created while first person is already on is
// captured at its first render (before_skin) and restored like every other FPV01 root. Inside bridge namespace, after
// cam_module/cam_player_body. No new detours. Part::RenderTree 004B11A0 and shadow tree 004B33E0 test live Part+2C. Do
// NOT clear Gob+192: that bypasses the existing JA pose hook at 004B3D80.
kja_fpv01::Roots fpv01_roots;
uintptr_t fpv01_module = 0, fpv01_body = 0;
bool fpv01_render = false;
bool fp53_droid_masked = false; // A playable droid is
bool fp53_droid_body(); // one model with no separate head part, so its body root is hidden in first person instead.
bool fp356_body_masked = false; // committed private presenter for the current camera pass
bool fpv02_deferred = false;
void fpv02_release();
unsigned fpv01_weapons = 0, fpv01_faults = 0;
using FpvName = const char*(__thiscall*)(uintptr_t);
FpvName fpv01_name = reinterpret_cast<FpvName>(0x44b350);
bool fpv01_logged = false;
bool holster01_owned(uintptr_t gob); // HOLSTER01 registry identity (holster_bridge_HOLSTER01_v001.inl)
// When first person ends, the engine's camera starts inside the head and pulls back through it. For that moment the
// head (with hair, mask, goggles) is not drawn.
kja_fpv01::Roots head355;
uintptr_t head355_module = 0, head355_body = 0;
uint64_t head355_fp = 0;
void headguard355_skin(uintptr_t gob) {
    if (!head355.count) return;
    __try {
        for (unsigned i = 0; i < head355.count; ++i)
            if (head355.saved[i].gob == gob) {
                auto& byte = *reinterpret_cast<uint8_t*>(head355.saved[i].part + 0x2c);
                if (byte) {
                    head355.saved[i].visible = byte;
                    byte = 0;
                }
                return;
            }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        head355.clear();
    }
}
// INT04 owns the actor. FPV01 owns only visibility for the current render pass.
bool fpclip53_enabled = true, fpclip53_pass = false;
bool fppad53_eye_enabled = true, fppad53_eye_pass = false;
bool fpclip53_native_view();
void headguard355_restore();
struct Fpclip53Interaction {
    uintptr_t module = 0;
    uint64_t hold_since = 0;
    uint32_t actor = 0, area = 0;
    unsigned serial = 0;
    bool kept = false, released = false, eye_logged = false;
} fpclip53_interaction;
unsigned fpclip53_serial = 0;

void fpclip53_release() {
    auto& x = fpclip53_interaction;
    if (x.kept && !x.released) {
        log("FPCLIP53 hide released lease=%u", x.serial);
        x.released = true;
    }
}
bool fpclip53_context() {
    return native_enabled && control.requested && control.combat_mode == KJA_COMBAT_ACTION && host.foreground &&
           !kja_saberunlock::fpcam.on;
}
bool fpclip53_holding() {
    const auto& x = fpclip53_interaction;
    const auto& h = kja_int04_flow::state.hold;
    return h.held && h.since == x.hold_since && h.player == x.actor && h.area == x.area;
}
bool fpclip53_returning() {
    return !control.active && output.player_owner == KJA_OWNER_K2 &&
           (control.lease_now() || control.script_hold || control.resume_wait || control.motion.waiting);
}
bool fpclip53_current(uintptr_t module) {
    const auto& x = fpclip53_interaction;
    return x.serial && module && module == x.module && x.actor == polled_equipment.player_id &&
           x.area == uint32_t(kja_target02::area);
}
bool fpclip53_select(uintptr_t module) {
    if (!fpclip53_enabled || !module || !fpclip53_context()) return false;
    const auto& h = kja_int04_flow::state.hold;
    auto& x = fpclip53_interaction;
    if (h.held && h.player == polled_equipment.player_id && h.area == uint32_t(kja_target02::area) &&
        (!fpclip53_current(module) || !fpclip53_holding())) {
        fpclip53_release();
        x = {module, h.since, h.player, h.area, ++fpclip53_serial, false, false};
    }
    return fpclip53_current(module) && (fpclip53_holding() || fpclip53_returning()) && !fpclip53_native_view();
}

void fpv01_tick() {
    if (fpclip53_interaction.serial && (!fpclip53_context() || (!fpclip53_holding() && !fpclip53_returning()) ||
                                        fpclip53_interaction.actor != polled_equipment.player_id ||
                                        fpclip53_interaction.area != uint32_t(kja_target02::area))) {
        fpclip53_release();
        fpclip53_interaction = {};
    }
    if (fpv01_logged && !fpv01_boundary()) {
        log("FPV01 first_person off restored=1 handoff=1 faults=%u", fpv01_faults);
        fpv01_logged = false;
    }
}
kja_fpv01::Root fpv01_root(uintptr_t g) {
    kja_fpv01::Root r{};
    r.gob = g;
    r.model = *reinterpret_cast<uintptr_t*>(g + 0x84);
    r.part = *reinterpret_cast<uintptr_t*>(g + 0x98);
    if (!r.part || *reinterpret_cast<uintptr_t*>(r.part + 0x40) != g) return {};
    r.node = *reinterpret_cast<uintptr_t*>(r.part + 4);
    r.visible = *reinterpret_cast<uint8_t*>(r.part + 0x2c);
    return r;
}
struct FpvGraph {
    uintptr_t gob[64]{};
    bool head[64]{}, weapon[64]{}, right_hand[64]{}, left_hand[64]{}, holster[64]{};
    unsigned count = 0;
};
bool fpv01_graph(uintptr_t body, FpvGraph& graph) {
    if (!body) return false;
    graph.gob[0] = body;
    graph.count = 1;
    for (unsigned at = 0; at < graph.count; ++at) {
        const auto parent = graph.gob[at];
        const auto entries = *reinterpret_cast<uintptr_t*>(parent + 0x1bc);
        const int n = *reinterpret_cast<int*>(parent + 0x1c0);
        if (n < 0 || n > 512 || (n && !entries)) return false;
        for (int i = 0; i < n; ++i) {
            const auto e = *reinterpret_cast<uintptr_t*>(entries + i * 4);
            if (!e || *reinterpret_cast<uintptr_t*>(e + 0x20) != 0x5045e0) continue;
            const auto b = *reinterpret_cast<uintptr_t*>(e + 0x24);
            if (!b) return false;
            if (*reinterpret_cast<uintptr_t*>(b + 0x14) != parent) return false;
            const auto ap = *reinterpret_cast<uintptr_t*>(b + 0x18);
            if (!ap || *reinterpret_cast<uintptr_t*>(ap + 0x40) != parent) return false;
            const auto node = *reinterpret_cast<uintptr_t*>(ap + 4);
            if (!node) return false;
            const auto name = fpv01_name(node);
            if (!name) return false;
            const auto child = *reinterpret_cast<uintptr_t*>(b + 0x10);
            if (!child) return false;
            // Reject cycles/ambiguous ownership, never truncate a hide/restore set.
            for (unsigned k = 0; k < graph.count; ++k)
                if (graph.gob[k] == child) return false;
            if (graph.count == 64) return false;
            const unsigned slot = graph.count++;
            graph.gob[slot] = child;
            graph.right_hand[slot] = parent == body && !_stricmp(name, "rhand");
            graph.left_hand[slot] = parent == body && !_stricmp(name, "lhand");
            graph.weapon[slot] = graph.weapon[at] || kja_fpv01::weapon_socket(name);
            graph.head[slot] = !graph.weapon[slot] && (graph.head[at] || kja_fpv01::head_socket(name));
            graph.holster[slot] = parent == body && kja_fpv01::holster_socket(name, holster01_owned(child));
        }
    }
    return true;
}
void fpv01_restore_body() {
    fpvm01_release_pass();
    fpv02_release();
    fpv02_deferred = false;
    fpv01_render = false;
    fp356_body_masked = false;
    fp53_droid_masked = false;
    fpclip53_pass = false;
    fppad53_eye_pass = false;
    if (!fpv01_roots.count) return;
    // Never follow saved object pointers after area/load/equipment replacement.
    __try {
        const auto mod = cam_module(), body = cam_player_body();
        if (mod && mod == fpv01_module && body && body == fpv01_body) {
            // Restore the body before examining attachments: a corrupt new attachment must never strand the player's
            // body invisible.
            const auto current = fpv01_root(body);
            if (current.part) fpv01_roots.restore(current, *reinterpret_cast<uint8_t*>(current.part + 0x2c));
            FpvGraph graph{};
            fpv01_graph(body,
                        graph); // valid prefix still permits restoring the live body on a malformed new attachment
            for (unsigned i = 0; i < graph.count; ++i) {
                const auto r = fpv01_root(graph.gob[i]);
                if (r.part) fpv01_roots.restore(r, *reinterpret_cast<uint8_t*>(r.part + 0x2c));
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++fpv01_faults;
    }
    fpv01_roots.clear();
    fpv01_module = fpv01_body = 0;
    fpv01_weapons = 0;
}
bool fp356_unresolved_body(uintptr_t body, const char* reason) {
    fpvm01_release_pass();
    fpv02_deferred = false;
    fp356_body_masked = false;
    fpv01_module = cam_module();
    fpv01_body = body;
    fpv01_weapons = 0;
    fpv01_render = true;
    static uintptr_t last_body = 0;
    static const char* last_reason = nullptr;
    if (last_body != body || last_reason != reason) {
        log("FPLAPTOP356 fallback=native_body reason=%s root_masked=0", reason);
        last_body = body;
        last_reason = reason;
    }
    return true;
}
bool fpv01_hide_body(uintptr_t body) {
    // Two-phase transaction: validate every identity before the first write.
    FpvGraph graph{};
    if (fpv01_roots.count || !body) return false;
    const auto module = cam_module();
    const bool interaction_hide = fpclip53_select(module);
    const bool eye_hide = fppad53_eye_enabled && interaction_hide;
    __try {
        if (!fpv01_graph(body, graph)) return !eye_hide && fp356_unresolved_body(body, "attachment_graph");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return !eye_hide && fp356_unresolved_body(body, "attachment_read");
    }
    kja_fpv01::Roots next{};
    unsigned weapons = 0;
    const bool dedicated = fpvm01_exclusive(), hide_weapons = fpc_hide_k2_weapons();
    const bool droid53 = !dedicated && fp53_droid_body();
    if (interaction_hide) headguard355_restore(); // Retire older transition marks before capturing the roots.
    const bool neck_hide = mdcam13s1_neck_hide();
    fpv02_deferred = kja_fpv02::available() && !hide_weapons && !dedicated && !neck_hide && !interaction_hide;
    const unsigned gates = kja_fpv02::hook_seen | (unsigned(kja_fpv02::requested) << 4) |
                           (unsigned(hide_weapons) << 5) | (unsigned(dedicated) << 6) | (unsigned(neck_hide) << 7);
    static unsigned reported = ~0u;
    if (reported != gates) {
        reported = gates;
        log("FPLAPTOP356 requested=%d hooks=%x hide_weapons=%d dedicated=%d neck_hide=%d deferred=%d",
            int(kja_fpv02::requested), kja_fpv02::hook_seen, int(hide_weapons), int(dedicated), int(neck_hide),
            int(fpv02_deferred));
    }
    for (unsigned i = 0; i < graph.count; ++i) {
        if (graph.weapon[i]) ++weapons;
        if (eye_hide || (i == 0 && (dedicated || droid53 || interaction_hide)) || graph.head[i] ||
            (hide_weapons && graph.weapon[i]) || (dedicated && fpvm01_world_weapon(graph.gob[i])) || graph.holster[i]) {
            __try {
                if (!next.capture(fpv01_root(graph.gob[i])))
                    return !eye_hide && fp356_unresolved_body(body, "attachment_root");
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return !eye_hide && fp356_unresolved_body(body, "attachment_read");
            }
        }
    }
    // 347 can select the body as its first fallback root. Only the current dedicated camera presenter owns that root.
    // Keep the separate attachments.
    if (!dedicated && !droid53 && !interaction_hide && next.count && next.saved[0].gob == body) {
        for (unsigned i = 1; i < next.count; ++i) next.saved[i - 1] = next.saved[i];
        --next.count;
    }
    fpv01_roots = next;
    fpv01_module = module;
    fpv01_body = body;
    fpv01_weapons = weapons;
    for (unsigned i = 0; i < next.count; ++i) *reinterpret_cast<uint8_t*>(next.saved[i].part + 0x2c) = 0;
    fpclip53_pass = interaction_hide;
    fp356_body_masked = dedicated;
    fp53_droid_masked = droid53 && next.count && next.saved[0].gob == body;
    {
        static int logged = -1;
        if (logged != int(fp53_droid_masked)) {
            logged = int(fp53_droid_masked);
            log("T3FP53 droid_body_hidden=%d", logged);
        }
    }
    fpv01_render = true;
    fpvm01_masks_committed(dedicated);
    return true;
}
void fp356_restore_native_body() {
    const auto previous = fpv01_body;
    fpv01_restore_body();
    __try {
        if (previous && fpv01_boundary() && previous == cam_player_body()) fpv01_hide_body(previous);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++fpv01_faults;
    }
}
void posecut53_skin(uintptr_t gob);
void fpv01_before_skin(uintptr_t gob) {
    headguard355_skin(gob);
    posecut53_skin(gob);
    if (!fpv01_render) return;
    __try {
        // The selected camera pass keeps its mask even if the next peer sample is still following or resuming.
        if ((!fpclip53_pass && !fpv01_boundary()) || cam_module() != fpv01_module || cam_player_body() != fpv01_body) {
            fpv01_restore_body();
            return;
        }
        if (fpclip53_pass && gob == fpv01_body && fpclip53_native_view()) {
            fpclip53_release();
            fpv01_restore_body();
            head355_fp = 0;
            return;
        }
        // A stale/replaced/yielded dedicated scene cannot keep world masks.
        if (fp356_body_masked && !fpvm01_exclusive() && !fpclip53_pass) {
            fp356_restore_native_body();
            return;
        }
        // Animate can refresh visibility between camera setup and this hook.
        if (fpv01_roots.count && fpv01_roots.saved[0].gob == fpv01_body && !fpvm01_exclusive() && !fp53_droid_masked &&
            !fpclip53_pass) {
            fpv01_restore_body();
            return;
        }
        // Re-resolve membership first; never touch a detached saved Gob.
        FpvGraph graph{};
        if (!fpv01_graph(fpv01_body, graph)) {
            fpv01_restore_body();
            return;
        }
        for (unsigned k = 0; k < graph.count; ++k)
            if (graph.gob[k] == gob) {
                const auto r = fpv01_root(gob);
                const bool hide = fppad53_eye_pass || graph.head[k] || graph.holster[k] ||
                                  (fpclip53_pass && (k == 0 || (graph.weapon[k] && fpc_hide_k2_weapons())));
                for (unsigned i = 0; i < fpv01_roots.count; ++i) {
                    auto& saved = fpv01_roots.saved[i];
                    if (!saved.same(r)) {
                        if (!fpclip53_pass || !hide || saved.gob != gob || !r.model || !r.part || !r.node) continue;
                        saved = r; // Native rebuilt the root on this still-attached Gob.
                    }
                    auto& byte = *reinterpret_cast<uint8_t*>(r.part + 0x2c);
                    // Preserve a newer native visibility value when releasing.
                    if (byte) saved.visible = byte;
                    byte = 0;
                    return;
                }
                // An attachment rebuilt after FP camera setup joins the same restore set.
                if (hide && r.part && fpv01_roots.capture(r)) *reinterpret_cast<uint8_t*>(r.part + 0x2c) = 0;
                return;
            }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++fpv01_faults;
        fpv01_restore_body();
    }
}

// Once per frame after every camera writer.
void headguard355_restore() {
    if (!head355.count) return;
    __try {
        const auto mod = cam_module(), body = cam_player_body();
        if (mod && mod == head355_module && body && body == head355_body) {
            FpvGraph graph{};
            fpv01_graph(body, graph);
            for (unsigned i = 0; i < graph.count; ++i) {
                const auto r = fpv01_root(graph.gob[i]);
                if (r.part) head355.restore(r, *reinterpret_cast<uint8_t*>(r.part + 0x2c));
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++fpv01_faults;
    }
    head355.clear();
    head355_module = head355_body = 0;
}
void headguard355() {
    if (!initialized || failed || GetCurrentThreadId() != game_thread) return;
    headguard355_restore();
    auto& x = fpclip53_interaction;
    if (x.serial && (fpv01_render || (x.kept && !x.released)) && fpclip53_native_view()) {
        fpclip53_release();
        if (fpv01_render) fpv01_restore_body();
        head355_fp = 0;
        return;
    }
    if (fpclip53_pass) {
        if (!override_on) {
            fpv01_restore_body();
            return;
        }
        if (!x.kept) {
            x.kept = true;
            log("FPCLIP53 hide kept lease=%u", x.serial);
        }
        if (fppad53_eye_pass && !x.eye_logged) {
            x.eye_logged = true;
            log("FPPAD53 interaction eye=render_body lease=%u roots=%u", x.serial, fpv01_roots.count);
        }
    }
    const auto now = GetTickCount64();
    if (fpv01_render) {
        head355_fp = now;
        return;
    }
    if (!head355_fp || now - head355_fp > 2500) return;
    const auto s = kja_script::read();
    if (s.client_dialogue || s.server_dialogue || s.cutscene || s.movie || s.stunt || s.loading || s.no_world ||
        s.fault)
        return;
    __try {
        const auto mod = cam_module(), body = cam_player_body();
        const auto camera = mod ? *reinterpret_cast<uintptr_t*>(mod + 0x40) : 0;
        if (!camera || *reinterpret_cast<uintptr_t*>(camera) != 0x98c45c || !body) return;
        const auto at = *reinterpret_cast<const uint32_t*>(0xa32a54) == 1
                            ? *reinterpret_cast<const kja_vec3*>(0xa32a58)
                            : *reinterpret_cast<const kja_vec3*>(camera + 0xa8);
        const auto feet = *reinterpret_cast<const kja_vec3*>(body + 0xa4);
        const float dx = at.x - feet.x, dy = at.y - feet.y, dz = at.z - feet.z;
        if (!(dx * dx + dy * dy <= .36f) || !(dz > .9f && dz < 2.5f)) return;
        FpvGraph graph{};
        if (!fpv01_graph(body, graph)) return;
        kja_fpv01::Roots next{};
        for (unsigned i = 1; i < graph.count; ++i)
            if (graph.head[i] && !next.capture(fpv01_root(graph.gob[i]))) return;
        if (!next.count) return;
        head355 = next;
        head355_module = mod;
        head355_body = body;
        for (unsigned i = 0; i < head355.count; ++i) *reinterpret_cast<uint8_t*>(head355.saved[i].part + 0x2c) = 0;
        static uint64_t said = 0;
        if (now - said > 5000) {
            said = now;
            log("HEADGUARD355 head hidden roots=%u dist_m=%.2f height_m=%.2f", head355.count,
                double(std::sqrt(dx * dx + dy * dy)), double(dz));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++fpv01_faults;
        head355.clear();
    }
}
