// Included in the bridge namespace after FPBODYANIM2. Existing native APIs only.
kja_fpsuper::Motion fpsuper01_motion;
struct FpsuperLease {
    bool active = false;
    uint32_t actor = 0;
    char model[33]{}, clip[33]{};
    unsigned flags = 0;
    float cursor = 0, seconds = 0;
    double elapsed = 0;
    bool progressed = false, committed = false;
    uintptr_t body = 0;
    uint32_t generation = 0;
};
FpsuperLease fpsuper01_lease;
kja_fpsuper::Owner fpsuper01_owner{};
uint32_t fpsuper01_frame_id = 0;
uint32_t fpsuper01_serial = 0; // Id of the started clip (chest pin reference)
kja_fpsuper::TraceGate fpsuper01_trace_gate;
kja_fpsuper::PinnedClips fpsuper01_pinned;
uint64_t fpsuper01_shot = 0;
unsigned fpsuper01_shot_hand = 0;
const char* fpsuper01_start_reason = nullptr;
bool fpsuper01_start_exception = false;
const char* fpsuper01_frame_reason = nullptr;
const char* fpsuper01_weight_reason = "unseen";
const char* fpsuper01_transition = "replace";
struct FpsuperFrameDiag {
    bool valid = false, busy = false, quiet = false, moving = false, ground = false, peer = false, state = false,
         fresh = false, heat = false;
    const char* heat_reason = "heat.unseen";
    const char* moving_reason = "unseen";
    double speed = 0;
};
FpsuperFrameDiag fpsuper01_diag;
bool fpsuper01_no(const char* name, const char** why) {
    if (why) *why = name;
    return false;
}
bool fpsuper01_resolve(uintptr_t& gob, const char** why = nullptr) {
    gob = 0;
    const uintptr_t cc = kja_flourish::client_creature(kja_flourish::client_app());
    if (!cc) return fpsuper01_no("resolve.client_creature", why);
    if ((*reinterpret_cast<uint32_t*>(cc + 4) & 0x7fffffffu) != (polled_equipment.player_id & 0x7fffffffu))
        return fpsuper01_no("resolve_client_id", why);
    const uintptr_t anim = *reinterpret_cast<uintptr_t*>(cc + 0x68);
    if (!anim) return fpsuper01_no("resolve.anim", why);
    const uintptr_t vt = *reinterpret_cast<uintptr_t*>(anim);
    if (!vt) return fpsuper01_no("resolve.vtable", why);
    if (*reinterpret_cast<uintptr_t*>(vt + 0x40) != 0x860700) return fpsuper01_no("resolve.vtable_40", why);
    if (*reinterpret_cast<uintptr_t*>(vt + 0x4c) != 0x860ac0) return fpsuper01_no("resolve.vtable_4c", why);
    if (*reinterpret_cast<uintptr_t*>(vt + 0x54) != 0x860ca0 && *reinterpret_cast<uintptr_t*>(vt + 0x54) != 0x8694c0)
        return fpsuper01_no("resolve.vtable_54", why);
    if (*reinterpret_cast<uintptr_t*>(vt + 0xe0) != 0x863650) return fpsuper01_no("resolve.vtable_e0", why);
    if (*reinterpret_cast<uintptr_t*>(vt + 0x38) != 0x860610) return fpsuper01_no("resolve.vtable_38", why);
    if (*reinterpret_cast<uint8_t*>(anim + 0xc6) != 1) return fpsuper01_no("resolve.flag_c6", why);
    gob = *reinterpret_cast<uintptr_t*>(anim + 0xb8);
    if (!gob) return fpsuper01_no("resolve.gob", why);
    if (gob != pose_stream.cache.gob) return fpsuper01_no("resolve.cache_gob", why);
    if (!pose_stream.cache.identity()) return fpsuper01_no("resolve.cache_identity", why);
    if (why) *why = nullptr;
    return true;
}
uintptr_t fpsuper01_run(uintptr_t gob, const char* name, unsigned flags, const char** why = nullptr) {
    const unsigned count = *reinterpret_cast<unsigned*>(gob + 0xe0);
    const uintptr_t list = *reinterpret_cast<uintptr_t*>(gob + 0xdc);
    if (count > 64) {
        static uint64_t fpclean53_t = 0;
        const uint64_t t = GetTickCount64(); // 64 refused every clip (overheat 3/3)
        if (t - fpclean53_t >= 10000) {
            fpclean53_t = t;
            log("FPCLEAN53 body runs=%u (above 64; bound 512)", count);
        }
    }
    if (count > 512) {
        fpsuper01_no("run.count", why);
        return 0;
    }
    if (!list && count) {
        fpsuper01_no("run.list", why);
        return 0;
    }
    for (unsigned k = 0; k < count; ++k) {
        const uintptr_t run = *reinterpret_cast<uintptr_t*>(list + 4 * k);
        if (!run || *reinterpret_cast<unsigned*>(run + 8) != flags) continue;
        const uintptr_t clip = *reinterpret_cast<uintptr_t*>(run);
        if (clip && !strncmp(reinterpret_cast<const char*>(clip + 8), name, 32)) {
            if (why) *why = nullptr;
            return run;
        }
    }
    fpsuper01_no("run.missing", why);
    return 0;
}
void fpsuper01_idle_gate(const char* reason) {
    if (!kja_fpsuper::trace || !fpv01_render || !input02_drawn || !kja_fpweap02::ranged(fpweap02.family) ||
        !fpsuper01_trace_gate.due(reason, GetTickCount64()))
        return;
    const auto& d = fpsuper01_diag;
    log("FPSUPER idle_gate reason=%s family=%s body=%s valid=%d busy=%d quiet=%d moving=%d ground=%d peer=%d state=%d fresh=%d heat=%s heat_verified=%d fpweap_gate=%s lease=%d action=%u weight_reason=%s moving_gate=%s speed=%.3f",
        reason, kja_fpweap02::family_name(fpweap02.family), pose_stream.cache.map ? pose_stream.cache.map->name : "-",
        int(d.valid), int(d.busy), int(d.quiet), int(d.moving), int(d.ground), int(d.peer), int(d.state), int(d.fresh),
        d.heat_reason, int(d.heat), kja_fpweap02::gate_name(fpweap02_reason), int(fpsuper01_lease.active),
        unsigned(fpsuper01_motion.current().action), fpsuper01_weight_reason, d.moving_reason, d.speed);
}
void fpsuper01_stop_reason(const char* reason) {
    kja_fpsuper::proc_action = 0;
    kja_fpsuper::spin = 0; // A stopped or cut action leaves no procedural offset behind
    if (fpsuper01_lease.active) {
        float cursor = fpsuper01_lease.cursor;
        __try {
            uintptr_t gob = 0;
            // Borrow only the still-qualified old tree, never a retained engine pointer.
            if (GetCurrentThreadId() == game_thread && pose_stream.cache.identity() &&
                pose_stream.cache.gob == fpsuper01_lease.body &&
                pose_stream.cache.generation == fpsuper01_lease.generation) {
                gob = pose_stream.cache.gob;
                const uintptr_t model = *reinterpret_cast<uintptr_t*>(gob + 0x84);
                if (model && !strncmp(reinterpret_cast<const char*>(model + 8), fpsuper01_lease.model, 32)) {
                    const uintptr_t run = fpsuper01_run(gob, fpsuper01_lease.clip, fpsuper01_lease.flags);
                    if (run) {
                        const float at = *reinterpret_cast<float*>(run + 0x10);
                        if (std::isfinite(at) && at >= 0) cursor = at;
                        kja_flourish::play_named(gob, fpsuper01_lease.clip, 0x80u, 0.f);
                    }
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
        const double at = (std::max)(double(cursor), fpsuper01_lease.elapsed);
        if (kja_fpsuper::trace && at + 0.002 < double(fpsuper01_lease.seconds))
            log("FPSUPER cut clip=%s reason=%s at=%.4f", fpsuper01_lease.clip, reason, at);
    }
    fpsuper01_lease = {};
}
void fpsuper01_stop() {
    fpsuper01_stop_reason("lifecycle");
}
// A first-person clip (kfp_*) that stops leaves its last local transform on every body node no other writer sets each
// frame. Once per first-person exit, on the first frame the sweep finds no kfp_* clip left, every body node off its
// rest transform (node+0x10, as NECKLOCK364) goes back to rest: nodes outside the JA pose map fully, mapped nodes only
// their position (the pose writer owns their rotation). Root, pelvis and fpj_ leaves are skipped. [kja] fpreset53=0 =
// log only.
bool fpreset53_enabled = true, fpreset53_due = false;
void fpreset53_body(uintptr_t gob) {
    using Name = const char*(__thiscall*)(uintptr_t);
    const Name node_name = reinterpret_cast<Name>(0x44b350);
    const uintptr_t root = *reinterpret_cast<uintptr_t*>(gob + 0x98);
    if (!root || *reinterpret_cast<uintptr_t*>(root + 0x40) != gob) return;
    const auto* m = pose_stream.cache.map;
    uintptr_t pending[64]{root};
    int todo = 1;
    unsigned visited = 0, off = 0, full = 0, pos = 0;
    float worst_cm = 0.f, worst_deg = 0.f;
    char worst[33] = "-";
    char names[160]{};
    size_t used = 0;
    while (todo > 0 && visited < 256) {
        const uintptr_t part = pending[--todo];
        ++visited;
        if (!part || *reinterpret_cast<uintptr_t*>(part + 0x40) != gob) continue;
        const unsigned kids_n = *reinterpret_cast<unsigned*>(part + 0x34);
        const uintptr_t kids = *reinterpret_cast<uintptr_t*>(part + 0x30);
        if (kids_n <= 64 && kids)
            for (unsigned k = 0; k < kids_n && todo < 64; ++k)
                pending[todo++] = *reinterpret_cast<uintptr_t*>(kids + 4 * k);
        if (part == root) continue;
        const uintptr_t node = *reinterpret_cast<uintptr_t*>(part + 4);
        if (!node) continue;
        const char* nm = node_name(node);
        if (!nm) continue;
        if (!_stricmp(nm, "rootdummy") || !_stricmp(nm, "cutscenedummy") || !_stricmp(nm, "pelvis_g") ||
            kja_fpj::reserved(nm))
            continue;
        float r[7]{};
        kja_pose::PartTRS cur{};
        if (!kja_pose::copy_read(node + 0x10, r, sizeof r) || !kja_pose::copy_read(part + 8, &cur, sizeof cur) ||
            !kja_pose::unit_trs(cur))
            continue;
        kja_pose::PartTRS rest = cur;
        memcpy(rest.p, r, 3 * sizeof(float));
        memcpy(rest.q, r + 3, 4 * sizeof(float));
        if (!kja_pose::unit_trs(rest)) continue;
        double dot = 0;
        for (int c = 0; c < 4; ++c) dot += double(rest.q[c]) * double(cur.q[c]);
        const float deg = float(2.0 * std::acos((std::min)(1.0, std::fabs(dot))) * 57.29577951308232);
        float cm = 0.f;
        for (int c = 0; c < 3; ++c) cm = (std::max)(cm, 100.f * std::fabs(rest.p[c] - cur.p[c]));
        bool mapped = false;
        if (m)
            for (int k = 0; k < m->count; ++k)
                if (m->entries[k].name && !_stricmp(m->entries[k].name, nm)) {
                    mapped = true;
                    break;
                }
        const bool move = cm > .3f, turn = !mapped && deg > .5f;
        if (!move && !turn) continue;
        ++off;
        if (cm > worst_cm || (cm == worst_cm && deg > worst_deg)) {
            worst_cm = cm;
            worst_deg = deg;
            strncpy_s(worst, nm, _TRUNCATE);
        }
        if (used + 1 < sizeof(names)) {
            const int w = _snprintf_s(names + used, sizeof(names) - used, _TRUNCATE, " %.12s/%.1fcm/%.0fdeg%s", nm,
                                      double(cm), double(deg), mapped ? "" : "*");
            used = w < 0 ? sizeof(names) - 1 : used + size_t(w);
        }
        kja_pose::PartTRS out = cur;
        memcpy(out.p, rest.p, sizeof(out.p));
        if (turn) memcpy(out.q, rest.q, sizeof(out.q));
        if (fpreset53_enabled && kja_pose::writable(part + 8, sizeof(out)) &&
            kja_pose::copy_write(part + 8, &out, sizeof(out))) {
            if (turn)
                ++full;
            else
                ++pos;
        }
    }
    if (full || pos) {
        const unsigned char dirty = 1;
        kja_pose::copy_write(gob + 0x13, &dirty, 1);
    }
    log("FPRESET53 body=%s visited=%u off_rest=%u reset_full=%u reset_pos=%u enabled=%d worst=%s cm=%.1f deg=%.1f%s",
        m ? m->name : "-", visited, off, full, pos, int(fpreset53_enabled), worst, double(worst_cm), double(worst_deg),
        names);
}
// First-person clips (kfp_*) belong to first person only. When the FPSUPER owner turns off, stop every one still
// playing on the body (weight > 0), whoever started it, so none keeps posing the body in pause, menus or KOTOR mode.
void fpsuper01_sweep(const char* why) {
    if (GetCurrentThreadId() != game_thread || !pose_stream.cache.identity()) return;
    __try {
        const uintptr_t gob = pose_stream.cache.gob;
        if (!gob || !*reinterpret_cast<uintptr_t*>(gob)) return;
        const unsigned count = *reinterpret_cast<unsigned*>(gob + 0xe0);
        const uintptr_t list = *reinterpret_cast<uintptr_t*>(gob + 0xdc);
        if (!list || count > 1024) return;
        char names[16][33]{};
        unsigned n = 0;
        for (unsigned k = 0; k < count && n < 16; ++k) {
            const uintptr_t run = *reinterpret_cast<uintptr_t*>(list + 4 * k);
            if (!run) continue;
            const uintptr_t clip = *reinterpret_cast<uintptr_t*>(run);
            if (!clip) continue;
            const float w = *reinterpret_cast<float*>(run + 0x14);
            if (!(w > .001f)) continue;
            const char* nm = reinterpret_cast<const char*>(clip + 8);
            if (strncmp(nm, "kfp_", 4)) continue;
            bool dup = false;
            for (unsigned m = 0; m < n; ++m)
                if (!strncmp(names[m], nm, 32)) {
                    dup = true;
                    break;
                }
            if (!dup) {
                memcpy(names[n], nm, 32);
                names[n][32] = 0;
                ++n;
            }
        }
        for (unsigned m = 0; m < n; ++m) kja_flourish::play_named(gob, names[m], 0x80u, 0.f);
        if (n)
            log("FPCLEAN53 stopped %u first-person clips on the body why=%s runs=%u first=%s", n, why, count, names[0]);
        if (!n && fpreset53_due) {
            fpreset53_due = false;
            fpreset53_body(gob);
        } // The clips are gone; nodes they left off rest go back
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
void fpsuper01_off() {
    fpsuper01_stop_reason("off");
    fpsuper01_sweep("off");
    fpsuper01_motion.reset();
    fpsuper01_owner = {};
    fpsuper01_frame_id = 0;
    fpsuper01_shot = 0;
}
const char* fpsuper01_scope_reason() {
    if (!kja_fpsuper::enabled) return "scope.disabled";
    if (!kja_fpsuper::resources) return "scope.resources";
    if (GetCurrentThreadId() != game_thread) return "scope.thread";
    if (!fpv01_boundary()) return "scope.boundary";
    if (!(polled_equipment.flags & KJA_EQUIP_VALID)) return "scope.equipment";
    if (!host.native_qualified) return "scope.native_qualified";
    if (!host.player_valid) return "scope.player_valid";
    if (!control.active) return "scope.control_active";
    if (!pose_stream.cache.map) return "scope.cache_map";
    if (!pose_stream.cache.identity()) return "scope.cache_identity";
    if (pose_stream.blend < .999f) return "scope.blend";
    if (pose_stream.flourish_upper > 0.f) return "scope.flourish_upper";
    if (pose_stream.cast_upper > 0.f) return "scope.cast_upper";
    if (!kja_fpweap02::ranged(fpweap02.family)) return "scope.ranged";
    if (!(fpweap02_arm_length(0) > .1)) return "scope.left_arm_length";
    if (!(fpweap02_arm_length(1) > .1)) return "scope.right_arm_length";
    __try {
        uintptr_t gob = 0;
        const char* why = nullptr;
        fpsuper01_resolve(gob, &why);
        return why;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return "resolve.exception";
    }
}
bool fpsuper01_scope() {
    return !fpsuper01_scope_reason();
}
struct FpsuperStart {
    uintptr_t gob = 0;
    unsigned flags = 0;
    float seconds = NAN, cursor = NAN, weight = NAN, want = 0;
    const char* why = "start.none";
};
kja_fpsuper::Probe fpsuper01_submit(void* context, const char* name) {
    auto& s = *static_cast<FpsuperStart*>(context);
    if (!kja_flourish::play_named(s.gob, name, s.flags, .001f)) {
        s.why = "start.play_named";
        return kja_fpsuper::Probe::refused;
    }
    const uintptr_t run = fpsuper01_run(s.gob, name, s.flags, &s.why);
    if (!run) {
        kja_flourish::play_named(s.gob, name, 0x80u, 0.f); // Never leave a started clip (a loop) that nobody owns
        return !strcmp(s.why, "run.missing") ? kja_fpsuper::Probe::missing : kja_fpsuper::Probe::refused;
    }
    fpreset53_due = true; // A first-person clip runs on this body
    s.cursor = *reinterpret_cast<float*>(run + 0x10);
    s.weight = *reinterpret_cast<float*>(run + 0x14);
    const uintptr_t clip = *reinterpret_cast<uintptr_t*>(run);
    s.seconds = *reinterpret_cast<float*>(clip + 80);
    s.want = fpsuper01_pinned.expected(name, s.seconds, s.want);
    if (!std::isfinite(s.cursor))
        s.why = "start.cursor_finite";
    else if (s.cursor < -.000001f)
        s.why = "start.cursor_negative";
    else if (!std::isfinite(s.weight))
        s.why = "start.weight_finite";
    else if (s.weight < 0)
        s.why = "start.weight_negative";
    else if (!std::isfinite(s.seconds))
        s.why = "start.length_finite";
    else if (!fpsuper01_pinned.matches(name, s.seconds))
        s.why = "start.length_pin";
    else {
        s.why = nullptr;
        return kja_fpsuper::Probe::started;
    }
    kja_flourish::play_named(s.gob, name, 0x80u, 0.f);
    return kja_fpsuper::Probe::refused;
}
bool fpsuper01_start(const kja_fpsuper::Clip& c) {
    fpsuper01_stop_reason(fpsuper01_transition);
    bool result = false;
    kja_fpsuper::Choice choice{};
    FpsuperStart s{};
    s.flags = c.loop ? 0x4Au : 0x4Bu;
    s.want = c.seconds;
    fpsuper01_start_reason = "start.name";
    fpsuper01_start_exception = false;
    __try {
        if (c.name && fpsuper01_resolve(s.gob, &fpsuper01_start_reason)) {
            choice = kja_fpsuper::choose_variant(c.name, kja_fpsuper::body_class_w(pose_stream.cache.map->name),
                                                 fpsuper01_submit, &s);
            fpsuper01_start_reason = s.why;
            if (choice.result == kja_fpsuper::Probe::started) {
                fpsuper01_lease.body = s.gob;
                fpsuper01_lease.generation = pose_stream.cache.generation;
                fpsuper01_lease.active = true;
                fpsuper01_lease.actor = polled_equipment.player_id;
                fpsuper01_lease.flags = s.flags;
                fpsuper01_lease.cursor = s.cursor;
                fpsuper01_lease.seconds = s.seconds;
                strncpy_s(fpsuper01_lease.clip, choice.name, 32);
                strncpy_s(fpsuper01_lease.model, pose_stream.cache.map->name, 32);
                fpsuper01_motion.started(s.seconds);
                result = true;
                if (!++fpsuper01_serial) fpsuper01_serial = 1;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fpsuper01_start_reason = "start.exception";
        fpsuper01_start_exception = true;
        result = false;
    }
    const char* detail = fpsuper01_start_reason ? fpsuper01_start_reason : "none";
    const char* reason = result                                ? "none"
                         : fpsuper01_start_exception           ? "exception"
                         : !strncmp(detail, "resolve", 7)      ? "resolve"
                         : !strcmp(detail, "start.play_named") ? "play_named"
                         : !strncmp(detail, "run.", 4)         ? "run_missing"
                                                               : "run_values";
    log("FPSUPER play result=%s clip=%s variant=%s flags=0x%X body=%s native_gob_run=%d source_only=1 reason=%s gate=%s cursor=%.4f weight=%.4f length=%.4f want=%.4f retry_ms=%u",
        result ? "native_run" : "refused", choice.name[0] ? choice.name : (c.name ? c.name : "-"),
        choice.variant_w ? "w" : "base", s.flags, pose_stream.cache.map ? pose_stream.cache.map->name : "-",
        int(result), reason, detail, double(s.cursor), double(s.weight), double(s.seconds), double(s.want),
        result || fpsuper01_start_exception ? 0u : 2000u);
    return result;
}
float fpsuper01_zero(const char* reason, uintptr_t body) {
    // NPC skin callbacks deliberately return zero and must not impersonate a player refusal. All player zero-share paths
    // retain their exact reason.
    fpsuper01_weight_reason = reason;
    if (!fpsuper01_lease.active && fpsuper01_frame_id == frame && fpsuper01_frame_reason)
        reason = fpsuper01_frame_reason;
    if (body == pose_stream.cache.gob || body == fpsuper01_lease.body) fpsuper01_idle_gate(reason);
    return 0;
}
float fpsuper01_weight(uintptr_t body, uint32_t render_frame) {
    if (render_frame != frame) return fpsuper01_zero("weight.render_frame", body);
    if (fpsuper01_frame_id != render_frame) return fpsuper01_zero("weight.selector_frame", body);
    if (body != pose_stream.cache.gob) return fpsuper01_zero("weight.cache_body", body);
    if (const char* why = fpsuper01_scope_reason()) return fpsuper01_zero(why, body);
    if (host.paused) return fpsuper01_zero("weight.paused", body);
    if (host.gui) return fpsuper01_zero("weight.gui", body);
    if (control.script_hold) return fpsuper01_zero("weight.script_hold", body);
    if (control.resume_wait) return fpsuper01_zero("weight.resume_wait", body);
    if (kja_force02::yielding()) return fpsuper01_zero("weight.force", body);
    if (kja_item_runtime::animation.live()) return fpsuper01_zero("weight.item_animation", body);
    if (control.lease_now()) return fpsuper01_zero("weight.control_lease", body);
    const auto& o = fpsuper01_motion.current();
    if (!fpsuper01_lease.active) return fpsuper01_zero("weight.no_lease", body);
    if (o.weight <= 0) return fpsuper01_zero("weight.blend_zero", body);
    __try {
        uintptr_t gob = 0;
        const char* why = nullptr;
        if (!fpsuper01_resolve(gob, &why)) return fpsuper01_zero(why, body);
        if (body != gob) return fpsuper01_zero("weight.resolved_body", body);
        const uintptr_t run = fpsuper01_run(gob, fpsuper01_lease.clip, fpsuper01_lease.flags, &why);
        if (!run) return fpsuper01_zero(why, body);
        const float cursor = *reinterpret_cast<float*>(run + 0x10), weight = *reinterpret_cast<float*>(run + 0x14);
        if (!std::isfinite(cursor)) return fpsuper01_zero("weight.cursor_finite", body);
        if (cursor < -.000001f) return fpsuper01_zero("weight.cursor_negative", body);
        if (!std::isfinite(weight)) return fpsuper01_zero("weight.native_weight_finite", body);
        if (weight < .999f) return fpsuper01_zero("weight.native_weight", body);
        if (!fpsuper01_lease.progressed && cursor > fpsuper01_lease.cursor + .0001f) {
            fpsuper01_lease.progressed = true;
            log("FPSUPER progress clip=%s cursor=%.4f native_weight=%.3f arms=native legs=JA", fpsuper01_lease.clip,
                double(cursor), double(weight));
        }
        fpsuper01_lease.cursor = cursor;
        if (!fpsuper01_lease.progressed)
            return fpsuper01_zero("weight.not_progressed", body); // The native pose is the new clip only after one tick
        return o.weight;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return fpsuper01_zero("weight.exception", body);
    }
}
uint32_t fpsuper01_settled = 0; // Serial whose pin reference is frozen
uint32_t fpsuper01_pin_serial() {
    if (!(kja_fpsuper::pin && fpsuper01_lease.active && fpsuper01_lease.progressed)) return 0u;
    kja_fpsuper::motion_now = fpsuper01_lease.flags == 0x4Au
                                  ? kja_fpsuper::motion_loop
                                  : kja_fpsuper::motion_action; // 0x4A loops, 0x4B one-shot actions
    const uint32_t s = (fpsuper01_serial & 0x7fffffffu) ? (fpsuper01_serial & 0x7fffffffu) : 1u;
    if (fpsuper01_settled != s) {
        // K2 blends into a started clip over its transition time: while the native cursor is young, a new value every call
        // makes the pin take the blended pose as reference (the right hand stays on READY); the first call after it settles
        // freezes the reference.
        if (double(fpsuper01_lease.cursor) < kja_fpsuper::pin_settle_s) {
            static uint32_t young = 0;
            ++young;
            return 0x80000000u | (young & 0x7fffffffu);
        }
        fpsuper01_settled = s;
        const auto& pc = pose_stream.cache;
        if (kja_fpsuper::trace)
            log("FPSUPER pin_settled clip=%s cursor=%.3f shift_cm=%.1f turn_deg=%.1f pin_why=%s", fpsuper01_lease.clip,
                double(fpsuper01_lease.cursor), double(pc.fps_shift_cm), double(pc.fps_turn_deg),
                pc.fps_why ? pc.fps_why : "-");
    }
    return s;
}
void fpsuper01_committed(uintptr_t body, uint32_t render_frame, float weight) {
    if (!fpsuper01_lease.active || fpsuper01_lease.committed || body != fpsuper01_lease.body ||
        render_frame != fpsuper01_frame_id)
        return;
    unsigned arms = 0;
    const auto* m = pose_stream.cache.map;
    if (!m) return;
    for (int k = 0; k < m->count; ++k) arms += kja_fpsuper::arm_node(m->entries[k].name);
    fpsuper01_lease.committed = true;
    const auto& pc = pose_stream.cache;
    const bool pinned = pc.fps_ref_ok && kja_fpsuper::pin && pc.fps_why &&
                        !strcmp(pc.fps_why, "ok"); // The serial is a moving value while the clip settles
    log("FPSUPER pose_committed clip=%s body=%s frame=%u arm_nodes=%u weight=%.3f chest=%s shift_cm=%.1f turn_deg=%.1f pin_refused=%u pin_why=%s torso=JA legs=JA root=JA",
        fpsuper01_lease.clip, m->name, render_frame, arms, double(weight), pinned ? "ready_hand" : "JA",
        pinned ? double(pc.fps_shift_cm) : 0., pinned ? double(pc.fps_turn_deg) : 0., pc.fps_refused,
        pc.fps_why ? pc.fps_why : "-");
}
bool fpsuper01_file(const wchar_t* name, const char* pin, const char* fpsuper2_pin = nullptr,
                    const char* hvy13k_pin = nullptr, const char* hvy13l_pin = nullptr) {
    wchar_t file[MAX_PATH]{};
    const DWORD n = GetModuleFileNameW(nullptr, file, MAX_PATH);
    if (!n || n >= MAX_PATH) return false;
    auto* slash = wcsrchr(file, L'\\');
    if (!slash) return false;
    slash[1] = 0;
    wcscat_s(file, L"Override\\");
    wcscat_s(file, name);
    HANDLE h = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    const DWORD size = GetFileSize(h, nullptr);
    bool ok = false;
    if (size <= 80 * 1024 * 1024) {
        std::vector<uint8_t> data(size);
        DWORD got = 0;
        ok = (!size || ReadFile(h, data.data(), size, &got, nullptr)) && got == size;
        if (ok) {
            const auto digest = kja_sbr2_resources::sha256_hex(data.data(), data.size());
            ok =
                digest == pin || (fpsuper2_pin && digest == fpsuper2_pin) || (hvy13k_pin && digest == hvy13k_pin) ||
                (hvy13l_pin && digest == hvy13l_pin) ||
                (!_wcsicmp(name, L"S_Female02.mdl") &&
                 (digest == "9e95e1765a0163b59e97e6bf0e45fd66c0a78d0b81c1d2c9ab56b56e2542264d" ||
                  digest ==
                      "140c5c716786a9f80b881a1484e2b7a959145ab3df551bbfe1de7cb1d9dc31bf")); // Shipped K2 / K1 S_Female02.mdl
            if (!ok) log("FPSUPERPIN51 refused file=%ls", name);
        }
        if (ok && wcsstr(name, L".mdl")) ok = fpsuper01_pinned.add_mdl(data.data(), data.size());
    }
    CloseHandle(h);
    return ok;
}
void fpsuper01_configure(const wchar_t* ini) {
    fpsuper01_stop_reason("configure");
    fpsuper01_motion.reset();
    kja_fpsuper::enabled = GetPrivateProfileIntW(L"kja", L"fp_super_clips", 1, ini) != 0;
    kja_fpsuper::trace = GetPrivateProfileIntW(L"kja", L"fp_super_trace", 1, ini) != 0;
    kja_fpsuper::fire = GetPrivateProfileIntW(L"kja", L"fp_super_fire", 0, ini) != 0;
    kja_fpsuper::eye_back_cm_w = int(GetPrivateProfileIntW(L"kja", L"fp_super_eye_back_cm_w", 0, ini));
    kja_fpsuper::eye_up_cm_w = int(GetPrivateProfileIntW(L"kja", L"fp_super_eye_up_cm_w", 0, ini));
    kja_fpsuper::pin = GetPrivateProfileIntW(L"kja", L"fp_super_pin", 1, ini) != 0;
    kja_fpsuper::heat_untagged = GetPrivateProfileIntW(L"kja", L"fp_super_heat_untagged", 1, ini) != 0;
    {
        const UINT ms = GetPrivateProfileIntW(L"kja", L"fp_super_pin_settle_ms", 350, ini);
        kja_fpsuper::pin_settle_s = (std::min)(1.5, double(ms) / 1000.);
    }
    kja_fpsuper::collars = GetPrivateProfileIntW(L"kja", L"fp_super_collars", 1, ini) != 0;
    kja_fpsuper::proc = GetPrivateProfileIntW(L"kja", L"fp_super_proc", 1, ini) != 0;
    kja_fpsuper::proc_clip = GetPrivateProfileIntW(L"kja", L"fp_super_proc_clip", 1, ini) != 0;
    kja_fpsuper::motion_idle =
        (std::min)(100u, UINT(GetPrivateProfileIntW(L"kja", L"fp_super_motion_idle", 50, ini))) / 100.;
    kja_fpsuper::motion_move =
        (std::min)(100u, UINT(GetPrivateProfileIntW(L"kja", L"fp_super_motion_move", 0, ini))) / 100.;
    kja_fpsuper::flr_proc_mask = UINT(GetPrivateProfileIntW(L"kja", L"fp_super_flourish_proc", 39, ini));
    kja_fpsuper::x_moving = GetPrivateProfileIntW(L"kja", L"fp_super_x_moving", 1, ini) != 0;
    kja_fpsuper::vent_proc = GetPrivateProfileIntW(L"kja", L"fp_super_vent_proc", 1, ini) != 0;
    kja_fpsuper::delta_frame =
        int((std::min)(1u, UINT(GetPrivateProfileIntW(L"kja", L"fp_super_delta_frame", 1, ini))));
    kja_fpsuper::delta_gain =
        (std::min)(300u, UINT(GetPrivateProfileIntW(L"kja", L"fp_super_delta_gain", 100, ini))) / 100.;
    log("FPSUPER config v009 x_moving=%d vent_proc=%d delta_frame=%s delta_gain=%.2f fade_keeps_x=1 (CLAUDEFIX16)",
        int(kja_fpsuper::x_moving), int(kja_fpsuper::vent_proc), kja_fpsuper::delta_frame ? "pelvis" : "chest",
        kja_fpsuper::delta_gain);
    fpreset53_enabled = GetPrivateProfileIntW(L"kja", L"fpreset53", 1, ini) != 0;
    log("FPRESET53 config enabled=%d (once per first-person exit: body nodes off rest go back to rest)",
        int(fpreset53_enabled));
    {
        const UINT a = GetPrivateProfileIntW(L"kja", L"fp_super_pin_motion_loop", 25, ini),
                   b = GetPrivateProfileIntW(L"kja", L"fp_super_pin_motion_action", 100, ini);
        kja_fpsuper::motion_loop = float((std::min)(100u, a)) / 100.f;
        kja_fpsuper::motion_action = float((std::min)(100u, b)) / 100.f;
    }
    kja_fpsuper::resources = false;
    fpsuper01_pinned.count = 0;
    fpsuper01_trace_gate = {};
    if (kja_fpsuper::enabled) {
        kja_fpsuper::resources = true;
        for (const auto& p : kja_fpsuper::pins)
            kja_fpsuper::resources =
                fpsuper01_file(p.name, p.sha256, p.fpsuper2_sha256, p.hvy13k_sha256, p.hvy13l_sha256) &&
                kja_fpsuper::resources;
        kja_fpbodyanim::config.enabled = false;
    }
    pose_stream.fp_super = fpsuper01_weight;
    pose_stream.fp_super_stop = fpsuper01_stop;
    pose_stream.fp_super_applied = fpsuper01_committed;
    pose_stream.fp_super_serial = fpsuper01_pin_serial;
    log("FPSUPER config v003 pin=%d heat_latch=1 loop_release_ms=80 progress_gate=1 (CLAUDEFIX12Z)",
        int(kja_fpsuper::pin));
    log("FPSUPER config v004 arm_names=nocase heat_untagged=%d hitch=skip_frame pin_chain=collars (CLAUDEFIX12ZB)",
        int(kja_fpsuper::heat_untagged));
    log("FPSUPER config v005 pin_settle_ms=%d (CLAUDEFIX13B)", int(kja_fpsuper::pin_settle_s * 1000. + .5));
    log("FPSUPER config v006 collars=%d motion_loop=%.2f motion_action=%.2f (CLAUDEFIX13C)", int(kja_fpsuper::collars),
        double(kja_fpsuper::motion_loop), double(kja_fpsuper::motion_action));
    log("FPSUPER config v007 proc=%d spin_pivot_mm=%d,%d (CLAUDEFIX14: actions on the ready pose)",
        int(kja_fpsuper::proc), int(kja_fpsuper::spin_pivot_y * 1000 + .5), int(kja_fpsuper::spin_pivot_z * 1000 + .5));
    log("FPSUPER config v008 proc_clip=%d motion_idle=%.2f motion_move=%.2f flourish_proc=0x%X heat_any_family=1 x_restart=1 dual_spin=1 (CLAUDEFIX15)",
        int(kja_fpsuper::proc_clip), kja_fpsuper::motion_idle, kja_fpsuper::motion_move, kja_fpsuper::flr_proc_mask);
    log("FPSUPER config v001 enabled=%d pins=%d transport=body_supermodel fp_bodyanim=%d source_only=1",
        int(kja_fpsuper::enabled), int(kja_fpsuper::resources), int(kja_fpbodyanim::config.enabled));
    log("FPSUPER config v002 trace=%d fire=%d eye_back_cm_w=%d eye_up_cm_w=%d pinned_clips=%u source_only=1",
        int(kja_fpsuper::trace), int(kja_fpsuper::fire), kja_fpsuper::eye_back_cm_w, kja_fpsuper::eye_up_cm_w,
        fpsuper01_pinned.count);
}
const char* fpsuper01_heat_reason(const kja_heat::Status& s, const kja_heat_identity::Owner& o, uint64_t now,
                                  uint64_t freq) {
    if (!o.epoch) return "heat.owner_epoch";
    if (!o.actor || o.actor == KJA_ITEM_NONE) return "heat.owner_actor";
    if (!o.revision) return "heat.owner_revision";
    if (!o.item || o.item == KJA_ITEM_NONE) return "heat.owner_item";
    if (o.hand >= 2) return "heat.owner_hand";
    if (!o.weapon_class) return "heat.owner_class";
    if (!o.producer) return "heat.owner_producer";
    if (!freq) return "heat.frequency";
    if (!s.qpc) return "heat.qpc_zero";
    if (s.qpc > now) return "heat.qpc_future";
    if (now - s.qpc > freq * 150 / 1000) return "heat.stale";
    if (s.reserved[0] != kja_heat_identity::Tag) return "heat.tag";
    const uint32_t values[] = {o.epoch, o.actor, o.revision, o.item, o.hand, o.weapon_class, o.producer};
    const char* names[] = {"heat.epoch", "heat.actor", "heat.revision", "heat.item",
                           "heat.hand",  "heat.class", "heat.producer"};
    for (unsigned k = 0; k < 7; ++k)
        if (s.reserved[k + 1] != values[k]) return names[k];
    if (!(s.flags_seen & kja_heat::F_ENABLED)) return "heat.enabled";
    if (!(s.flags_seen & kja_heat::F_FIRE)) return "heat.fire";
    if (s.fam != kja_heat::family_of(o.weapon_class)) return "heat.family_identity";
    if (s.fam <= kja_heat::FamNone || s.fam >= kja_heat::FamCount) return "heat.family_range";
    if (s.state <= kja_heat::S_NONE || s.state > kja_heat::S_VENTING) return "heat.state";
    if (s.heat_x100 < 0 || s.heat_x100 > 10000) return "heat.value";
    if (s.lockout_remaining_ms < 0) return "heat.lockout";
    return "ok";
}
// The JA producer (JA023) never stamps the FPACTION02 identity, so matches refused every status (heat.tag). Accept an
// UNTAGGED fresh status of the drawn weapon family; a status that carries the tag must still match exactly.
bool fpsuper01_heat_untagged(const kja_heat::Status& s, const kja_heat_identity::Owner& o, uint64_t now,
                             uint64_t freq) {
    return s.reserved[0] != kja_heat_identity::Tag && o.valid() && freq && s.qpc && s.qpc <= now &&
           now - s.qpc <= freq * 150 / 1000 &&
           (s.flags_seen & (kja_heat::F_ENABLED | kja_heat::F_FIRE)) ==
               (kja_heat::F_ENABLED |
                kja_heat::F_FIRE) /* Any HEAT01 family (a pistol in Rapid Fire heats under fam=heavy) */
           && s.fam > kja_heat::FamNone && s.fam < kja_heat::FamCount && s.state > kja_heat::S_NONE &&
           s.state <= kja_heat::S_VENTING && s.heat_x100 >= 0 && s.heat_x100 <= 10000 && s.lockout_remaining_ms >= 0;
}
void fpsuper01_fire(const kja_vfx_event& e, const kja_loadout& gear) {
    if (!kja_fpsuper::fire) return;
    const auto match = kja_fpauthored::match_fire(e, gear, vfx01.epoch);
    if (match.ok() && kja_fpweap02::ranged(fpweap02.pres.shown.family)) {
        fpsuper01_shot = fpweap02.shots;
        fpsuper01_shot_hand = match.hand;
    }
}
bool fpsuper01_eye_trim(bool first, int& back, int& up) {
    back = up = 0;
    if (!first || !input02_drawn || !kja_fpweap02::ranged(fpweap02.family)) return false;
    if (!fpsuper01_lease.active && fpweap02.pres.state() != kja_fpweap02::State::ready) return false;
    if (!fpsuper01_scope() || !kja_fpsuper::body_class_w(pose_stream.cache.map->name)) return false;
    back = kja_fpsuper::eye_back_cm_w;
    up = kja_fpsuper::eye_up_cm_w;
    return back != 0 || up != 0;
}
void fpsuper01_frame(const kja_fpweap02::Input& in, const kja_ja_block& j) {
    fpsuper01_frame_id = in.frame;
    using namespace kja_fpsuper;
    Input i{};
    i.frame = in.frame;
    i.now = in.now;
    i.family = unsigned(fpweap02.pres.shown.family);
    i.owner = {combat_stream.cursor.session,
               module_rt.epoch,
               polled_equipment.player_id,
               polled_equipment.revision,
               polled_equipment.right.object_id,
               kja_fpweapon::normalized(polled_equipment.left.object_id),
               vfx01.area,
               uint64_t(pose_stream.cache.model)};
    i.request = fp10_flourish_request;
    i.shot = fpweap02.shots;
    i.fire_on = fire && fpsuper01_shot == i.shot;
    i.hand = fpsuper01_shot_hand;
    const char* valid_reason = !in.gate ? "frame.in_gate" : !in.drawn ? "frame.drawn" : fpsuper01_scope_reason();
    if (!valid_reason && fpweap02.pres.state() != kja_fpweap02::State::ready) valid_reason = "frame.ready";
    i.valid = !valid_reason;
    const char* busy_reason = host.gui                             ? "frame.gui"
                              : control.script_hold                ? "frame.script_hold"
                              : control.resume_wait                ? "frame.resume_wait"
                              : kja_force02::yielding()            ? "frame.force"
                              : kja_item_runtime::animation.live() ? "frame.item_animation"
                              : control.lease_now()                ? "frame.control_lease"
                                                                   : nullptr;
    i.paused = host.paused;
    i.busy = busy_reason != nullptr;
    const auto now = kja::now(), freq = kja::frequency();
    kja_cb_ja peer{};
    const auto& state = combat_stream.state;
    const char* peer_reason = !combat_stream.mapping.data                             ? "frame.peer_mapping"
                              : !kja_cb::read(combat_stream.mapping.data->ja, peer)   ? "frame.peer_read"
                              : peer.producer_session != combat_stream.cursor.session ? "frame.peer_session"
                              : !kja_cb::fresh(peer.qpc, now, freq)                   ? "frame.peer_fresh"
                                                                                      : nullptr;
    const bool peer_ok = !peer_reason;
    const char* state_reason = !state.host_epoch                               ? "frame.state_epoch"
                               : state.player_id != polled_equipment.player_id ? "frame.state_player"
                               : state.player_hp <= 0                          ? "frame.state_hp"
                               : state.area_id != vfx01.area                   ? "frame.state_area"
                               : !(state.flags & KJA_CB_ENABLED)               ? "frame.state_enabled"
                               : !kja_cb::fresh(state.qpc, now, freq)          ? "frame.state_fresh"
                                                                               : nullptr;
    const bool state_ok = !state_reason;
    const kja_heat_identity::Owner heat{state.host_epoch,
                                        polled_equipment.player_id,
                                        polled_equipment.revision,
                                        polled_equipment.right.object_id,
                                        0,
                                        polled_equipment.right.weapon_class,
                                        combat_stream.cursor.session};
    const char* heat_reason = peer_reason    ? peer_reason
                              : state_reason ? state_reason
                              : !kja_heat_native::rt.have_status
                                  ? "heat.no_status"
                                  : fpsuper01_heat_reason(kja_heat_native::rt.status, heat, now, freq);
    if (peer_ok && state_ok && kja_heat_native::rt.have_status) {
        i.heat_verified =
            kja_heat_identity::matches(kja_heat_native::rt.status, heat, now, freq) ||
            (kja_fpsuper::heat_untagged && fpsuper01_heat_untagged(kja_heat_native::rt.status, heat, now, freq));
        i.hot = i.heat_verified && kja_heat_identity::overheated(kja_heat_native::rt.status);
    }
    if (i.heat_verified && heat_reason && !strcmp(heat_reason, "heat.tag")) heat_reason = "heat.untagged_ok";
    const char* fresh_reason = !freq                                     ? "frame.ja_frequency"
                               : !j.qpc                                  ? "frame.ja_qpc_zero"
                               : j.qpc > now                             ? "frame.ja_qpc_future"
                               : now - j.qpc > freq * 150 / 1000         ? "frame.ja_stale"
                               : j.ack_command_seq != output.command_seq ? "frame.ja_ack"
                                                                         : nullptr;
    const bool fresh = !fresh_reason;
    const char* forbidden_reason = (j.flags & KJA_JA_DEAD)         ? "frame.ja_dead"
                                   : (j.flags & KJA_JA_PAUSED)     ? "frame.ja_paused"
                                   : (j.flags & KJA_JA_FOLLOWING)  ? "frame.ja_following"
                                   : (j.flags & KJA_JA_IN_AIR)     ? "frame.ja_in_air"
                                   : (j.flags & KJA_JA_FORCE_JUMP) ? "frame.ja_force_jump"
                                   : (j.flags & KJA_JA_WALL_MOVE)  ? "frame.ja_wall_move"
                                   : (j.flags & KJA_JA_ACROBATIC)  ? "frame.ja_acrobatic"
                                                                   : nullptr;
    const char* ground_reason = fresh_reason                    ? fresh_reason
                                : peer_reason                   ? peer_reason
                                : state_reason                  ? state_reason
                                : !host.foreground              ? "frame.foreground"
                                : !in.on_ground                 ? "frame.input_ground"
                                : !(j.flags & KJA_JA_ON_GROUND) ? "frame.ja_ground"
                                                                : forbidden_reason;
    const bool ground = !ground_reason;
    i.speed = std::sqrt(in.velocity.x * in.velocity.x + in.velocity.y * in.velocity.y);
    i.moving = ground && std::isfinite(i.speed) && i.speed > .1;
    const char* moving_reason = ground_reason             ? ground_reason
                                : !std::isfinite(i.speed) ? "frame.speed_finite"
                                : !(i.speed > .1)         ? "frame.speed_min"
                                                          : "ok";
    bool keys = output.mouse_buttons != 0;
    for (auto k : output.keys_down) keys = keys || k != 0;
    const char* quiet_reason = ground_reason                                                    ? ground_reason
                               : !in.stationary                                                 ? "frame.stationary"
                               : keys                                                           ? "frame.keys"
                               : !(std::fabs(fpweap02.motion.yaw_rate) < .02)                   ? "frame.yaw_rate"
                               : !(std::fabs(fpweap02.off.eye_pitch) < .05 * kja_fpweap02::deg) ? "frame.eye_pitch"
                                                                                                : nullptr;
    i.quiet = !quiet_reason;
    fpsuper01_diag = {i.valid,  i.busy, i.quiet,         i.moving,    ground,        peer_ok,
                      state_ok, fresh,  i.heat_verified, heat_reason, moving_reason, i.speed};
    if (fpsuper01_lease.active) fpsuper01_lease.elapsed = fpsuper01_motion.elapsed();
    if (!fpsuper01_owner.same(i.owner)) {
        fpsuper01_stop_reason("owner_changed");
        fpsuper01_owner = i.owner;
    }
    const auto o = fpsuper01_motion.step(i);
    if (fpsuper01_lease.active && (o.start || o.stop))
        fpsuper01_lease.elapsed = (std::max)(fpsuper01_lease.elapsed, fpsuper01_motion.exit_elapsed());
    fpsuper01_transition =
        i.shot > 0 && o.start && (o.action == kja_fpsuper::fire_right || o.action == kja_fpsuper::fire_left)
            ? "accepted_shot"
        : o.action == kja_fpsuper::overheat                             ? "overheat"
        : o.action == kja_fpsuper::flourish                             ? "flourish"
        : o.action == kja_fpsuper::run || o.action == kja_fpsuper::walk ? "movement"
                                                                        : "selector";
    if (o.stop || !i.valid || i.busy) {
        fpsuper01_stop_reason(valid_reason ? valid_reason : busy_reason ? busy_reason : fpsuper01_motion.reason());
    } else if (o.start) {
        if (!fpsuper01_start(o.selected)) fpsuper01_motion.refuse(in.now, fpsuper01_start_exception);
    }
    // The procedural layer of the ready presentation reads the selected action every frame
    kja_fpsuper::proc_action = fpsuper01_lease.active ? unsigned(o.action) : 0u;
    kja_fpsuper::proc_t = fpsuper01_motion.elapsed();
    kja_fpsuper::proc_family = int(fpweap02.family);
    {
        static unsigned cf16_last = 0u;
        const unsigned cf16_now =
            kja_fpsuper::proc_action; // How far the clip moved the weapon in the action that just ended
        if (cf16_now != cf16_last) {
            if ((cf16_last == kja_fpsuper::flourish || cf16_last == kja_fpsuper::overheat) && kja_fpsuper::trace)
                log("FPSUPER delta_peak action=%s family=%s deg=%.1f cm=%.1f frame=%s",
                    cf16_last == kja_fpsuper::flourish ? "flourish" : "overheat",
                    kja_fpweap02::family_name(fpweap02.family), kja_fpsuper::delta_peak_deg, kja_fpsuper::delta_peak_cm,
                    kja_fpsuper::delta_frame ? "pelvis" : "chest");
            kja_fpsuper::delta_peak_deg = kja_fpsuper::delta_peak_cm = 0;
            cf16_last = cf16_now;
        }
    }
    if (o.start && fpsuper01_lease.active && kja_fpsuper::proc && kja_fpsuper::trace &&
        (o.action == kja_fpsuper::flourish || o.action == kja_fpsuper::overheat))
        log("FPSUPER proc_start action=%s family=%s", o.action == kja_fpsuper::flourish ? "flourish" : "overheat",
            kja_fpweap02::family_name(fpweap02.family));
    if (!fpsuper01_lease.active) {
        const char* why = valid_reason  ? valid_reason
                          : busy_reason ? busy_reason
                          : i.paused    ? "frame.paused"
                          : fpsuper01_motion.faulted()
                              ? (fpsuper01_start_reason ? fpsuper01_start_reason : fpsuper01_motion.reason())
                          : quiet_reason ? quiet_reason
                                         : fpsuper01_motion.reason();
        fpsuper01_frame_reason = why;
        fpsuper01_weight_reason = "weight.no_lease";
        fpsuper01_idle_gate(why);
    } else
        fpsuper01_frame_reason = nullptr;
    fpsound1_tick(); // FPPOLISH1 B: current committed action, game frame deduplicated
}
