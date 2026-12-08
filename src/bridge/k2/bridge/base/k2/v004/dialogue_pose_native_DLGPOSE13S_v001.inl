// Inside bridge anonymous namespace, after all presentation includes. No new hook, no IPC-layout change. Captured
// values only; fresh actor/tree resolution precedes every native read/write, including restoration of an outgoing fade.
#include "posecut53_native_v001.inl"
namespace dlgpose13s {
using kja_pose::PartTRS;
struct Fade {
    bool active = false;
    uint32_t actor = 0, area = 0, generation = 0;
    unsigned weapon = 0;
    bool hold_pause = false; // A player fade of a pure pause holds the outgoing JA pose until the pause ends
    bool hold_use = false;
    float use_x = 0.f, use_y = 0.f; // A player use / open interaction holds the outgoing JA pose
    uint16_t k2_anim0 = 0;
    bool k2_anim_ok = false; // LOOT53 K2ANIM: K2's animation on the player when the hold began
    uintptr_t gob = 0, model = 0, root = 0;
    const kja_pose::Map* map = nullptr;
    double start = 0.;
    bool member[kja_pose::max_nodes]{}, touched[kja_pose::max_nodes]{};
    PartTRS from[kja_pose::max_nodes]{}, saved[kja_pose::max_nodes]{}, written[kja_pose::max_nodes]{};
    bool fj_member[kja_fpj::joint_count]{}, fj_touched[kja_fpj::joint_count]{};
    PartTRS fj_from[kja_fpj::joint_count]{}, fj_saved[kja_fpj::joint_count]{}, fj_written[kja_fpj::joint_count]{};
};
Fade fades[KJA_NPC_SLOTS + 1];
kja_pose::Cache probe; // one reusable read-only resolver, never an old-tree writer
bool was_live = false;
uint32_t actor_seen = 0;
bool pause53 = true;  // [kja] pause53
bool loot53 = true;   // [kja] loot53
bool k2idle53 = true; // LOOT53 K2IDLE: [kja] loot53_k2idle
double clock_s() {
    return double(kja::now()) / double(kja::frequency());
}
bool safe_world() {
    const auto s = kja_script::read();
    return !s.fault && !s.loading && !s.no_world && !s.movie;
}
uintptr_t current_body(uint32_t id) {
    const uintptr_t c = kja_enemy::nat::creature(id);
    return c ? kja_enemy::nat::gob_of(kja_enemy::nat::client_creature(c)) : 0;
}
bool resolve(Fade& f) {
    if (!safe_world() || uint32_t(kja_target02::area) != f.area) return false;
    const uintptr_t body = current_body(f.actor);
    // Compare tokens before touching the old tree; build walks only this fresh body.
    if (!body || body != f.gob || !probe.build(body, f.generation) || probe.map != f.map || probe.model != f.model ||
        probe.root != f.root)
        return false;
    return probe.identity();
}
void finish_fade(Fade& f) {
    if (!f.active) return;
    if (!resolve(f)) {
        f = {};
        return;
    }
    for (int i = 0; i < f.map->count; ++i)
        if (f.touched[i]) {
            PartTRS cur{};
            auto& h = probe.h[i];
            if (kja_pose::copy_read(h.part + 8, &cur, sizeof(cur)) && kja_pose::writable(h.part + 8, sizeof(cur))) {
                const auto out = kja_dlgpose13s::restore_channels(cur, f.written[i], f.saved[i]);
                kja_pose::copy_write(h.part + 8, &out, sizeof(out));
            }
            f.touched[i] = false;
        }
    for (int i = 0; i < kja_fpj::joint_count; ++i)
        if (f.fj_touched[i]) {
            const auto& j = probe.fpj[i];
            PartTRS cur{};
            if (probe.fpj_same(j) && kja_pose::copy_read(j.part + 8, &cur, sizeof(cur)) &&
                kja_pose::writable(j.part + 8, sizeof(cur))) {
                const auto out = kja_dlgpose13s::restore_channels(cur, f.fj_written[i], f.fj_saved[i]);
                kja_pose::copy_write(j.part + 8, &out, sizeof(out));
            }
            f.fj_touched[i] = false;
        }
    const unsigned char dirty = 1;
    kja_pose::copy_write(f.gob + 0x13, &dirty, 1);
    if (!f.hold_pause && !f.hold_use && clock_s() - f.start >= kja_dlgpose13s::blend_s)
        f = {}; // PAUSE53 + LOOT53: render re-applies a held fade
}
void finish() {
    if (!kja_dlgpose13s::enabled) return;
    kja_dlgpose13s::now_s = clock_s();
    __try {
        for (auto& f : fades) finish_fade(f);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        for (auto& f : fades) f = {};
        log("DLGPOSE13S release owner=k2 weapon=unknown reason=fade_restore_fault");
    }
}
const char* reason(const kja_script::Sample& s) {
    if (s.fault || s.loading || s.no_world || !host.player_valid) return "world_unavailable";
    if (s.movie) return "movie";
    if (s.stunt || s.cutscene) return "cutscene";
    if (s.server_dialogue || s.client_dialogue) return "dialogue";
    if (s.gui || host.gui) return "gui";
    if (s.approach || control.lease_now()) return "native_interaction";
    if (kja_item_runtime::animation.live()) return "item_use";
    if (s.pause || host.paused) return "pause";
    if (party02.pending) return "party_switch";
    if (kja_script_blocked(&output) || control.script_hold) return "native_control";
    if (!control.requested || control.combat_mode != KJA_COMBAT_ACTION) return "kotor_mode";
    if (!native_enabled || !control.active || !control.synced || control.resume_wait ||
        output.player_owner != KJA_OWNER_JA)
        return "await_gameplay";
    return nullptr;
}
const char* reason() {
    return reason(kja_script::read());
}
// LOOT53 K2IDLE. Without a walk, K2's own animation on the player is whatever K2 last ran under JA (a blaster attack, a
// jump); it showed when the body was handed over. At a player use / open / talk hand-over K2 replays its animator's own
// stand transition unless it already runs a pause / dialogue animation or the player is dead or debilitated. Game
// thread only, under SEH; a fault or a refusal only logs. LOOT53 K2ANIM: K2's current animation on an actor (client
// creature +0x48) and whether it is a pause / stand one. Game thread.
bool k2_anim_now(uint32_t actor, uint16_t& anim, bool& pause) {
    namespace dn = kja_droidsnd2_native;
    if (!dn::same_thread() || !actor) return false;
    const uintptr_t c = kja_enemy::nat::creature(actor);
    const uintptr_t cc = c ? kja_enemy::nat::client_creature(c) : 0;
    if (!cc) return false;
    __try {
        anim = dn::at<uint16_t>(cc, dn::off_anim);
        pause = dn::natives.anim_pause(cc, anim) != 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void k2_idle53(uint32_t actor, const char* cls) {
    namespace dn = kja_droidsnd2_native;
    if (!k2idle53 || !actor) return;
    if (!dn::same_thread()) {
        log("LOOT53 k2idle actor=%08x cls=%s skip=not_game_thread", actor, cls);
        return;
    }
    const uintptr_t c = kja_enemy::nat::creature(actor);
    const uintptr_t cc = c ? kja_enemy::nat::client_creature(c) : 0;
    if (!cc) {
        log("LOOT53 k2idle actor=%08x cls=%s skip=no_client_creature", actor, cls);
        return;
    }
    dn::K2 k{};
    if (!dn::sample_k2(cc, k)) {
        log("LOOT53 k2idle actor=%08x cls=%s skip=read_fault", actor, cls);
        return;
    }
    const char* skip = k.dead                          ? "dead"
                       : k.debilitated                 ? "debilitated"
                       : k.dialog                      ? "dialogue_anim"
                       : (k.pause || k.anim == k.idle) ? "already_idle"
                                                       : nullptr;
    if (skip) {
        log("LOOT53 k2idle actor=%08x cls=%s anim=%u idle=%u skip=%s", actor, cls, unsigned(k.anim), unsigned(k.idle),
            skip);
        return;
    }
    bool ok = false;
    unsigned now = 0, idle = 0;
    __try {
        dn::put<float>(cc, dn::off_anim_speed, 1.f);
        idle = dn::natives.select_idle(cc) & 0xffffu;
        dn::put<uint32_t>(cc, dn::off_selected, idle);
        dn::call_set_animation(cc, idle);
        now = dn::at<uint16_t>(cc, dn::off_anim);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    log("LOOT53 k2idle actor=%08x cls=%s anim=%u -> %u idle=%u ok=%d: K2's own frame is its stand idle, not a stale combat / jump frame",
        actor, cls, unsigned(k.anim), now, idle, int(ok && now == idle));
}
void capture(const kja_pose::Cache& cache, uint32_t actor, unsigned weapon, const char* why) {
    if (!kja_dlgpose13s::enabled || !actor || !safe_world() || !cache.map || !cache.identity()) return;
    if (current_body(actor) != cache.gob) return;
    for (auto& f : fades)
        if (f.active && f.actor == actor && f.gob == cache.gob) return; // never restart a fade on repeated barriers
    Fade* target = nullptr;
    for (auto& f : fades)
        if (!f.active) {
            target = &f;
            break;
        }
    if (!target) return;
    auto& f = *target;
    f = {};
    f.actor = actor;
    f.weapon = weapon;
    f.area = uint32_t(kja_target02::area);
    f.gob = cache.gob;
    f.model = cache.model;
    f.root = cache.root;
    f.map = cache.map;
    f.generation = cache.generation;
    f.start = clock_s();
    unsigned count = 0;
    for (int i = 0; i < cache.map->count; ++i)
        if (cache.map->entries[i].parent >= 0 && !kja_dlgpose13s::equal(cache.map->entries[i].name, "cutscenedummy") &&
            !kja_dlgpose13s::equal(cache.map->entries[i].name, "rootdummy") && cache.h[i].has_previous &&
            kja_pose::unit_trs(cache.h[i].previous)) {
            f.member[i] = true;
            f.from[i] = cache.h[i].previous;
            ++count;
        }
    for (int i = 0; i < kja_fpj::joint_count; ++i)
        if ((cache.fpj[i].touched || (cache.fpj_active && cache.fpj_want[i])) &&
            kja_pose::unit_trs(cache.fpj[i].written)) {
            f.fj_member[i] = true;
            f.fj_from[i] = cache.fpj[i].written;
            ++count;
        }
    f.active = count != 0;
    f.hold_pause = pause53 && f.active && actor == polled_equipment.player_id && why && !strcmp(why, "pause");
    if (f.hold_pause)
        log("PAUSE53 hold actor=%08x nodes=%u: the body keeps its JA pose while the game is paused", actor, count);
    // A use / open interaction (remains, containers, doors) handed the player's body to K2; without a walk K2's frame
    // under JA is stale (a crouch "leap", a raised arm), the container GUI froze it and it showed again after Close.
    // The outgoing JA pose is held until JA takes the body back, K2 moves the body (then the 80 ms blend to K2's walk
    // starts), or a cutscene, movie, KotOR mode, item use, party switch or world change takes it (render).
    {
        const auto c = kja_int04_flow::state.cls;
        const bool fp53 = fpv08_fp_on() ||
                          pose_stream.fp_weight > 0.f; // LOOT53 FP: the written pose carries the first-person arm layer
        f.hold_use = loot53 && !fp53 && f.active && !f.hold_pause && actor == polled_equipment.player_id && why &&
                     !strcmp(why, "native_interaction") && kja_int04_flow::held() &&
                     (c == kja_int04::Cls::use || c == kja_int04::Cls::open) && std::isfinite(host.feet.x) &&
                     std::isfinite(host.feet.y);
        if (f.hold_use) {
            f.use_x = host.feet.x;
            f.use_y = host.feet.y;
            {
                bool pz = false;
                f.k2_anim_ok = k2_anim_now(actor, f.k2_anim0, pz);
            } // LOOT53 K2ANIM
            log("LOOT53 hold actor=%08x cls=%s nodes=%u: the body keeps its JA pose through the interaction", actor,
                kja_int04::cls_name(c), count);
        }
        if (fp53 && loot53 && f.active && actor == polled_equipment.player_id && why &&
            !strcmp(why, "native_interaction") && kja_int04_flow::held() &&
            (c == kja_int04::Cls::use || c == kja_int04::Cls::open))
            log("LOOT53 fp actor=%08x cls=%s: no hold (the pose carries the first-person arm layer); K2's own stand idle shows (K2IDLE)",
                actor, kja_int04::cls_name(c));
    }
    log("DLGPOSE13S release owner=k2 weapon=%u reason=%s actor=%08x fade_nodes=%u blend_ms=%.0f", weapon, why, actor,
        count, double(kja_dlgpose13s::blend_s * 1000));
}
void release_player() {
    if (!kja_dlgpose13s::enabled) return;
    const char* why = reason();
    if (!why) why = "visual_release";
    {
        const auto c =
            kja_int04_flow::state
                .cls; // LOOT53 K2IDLE: use / open / talk hand-over, first or third person (before the capture)
        // Once per issued interaction, at the hand-over. release_player runs on every repeated barrier; K2IDLE there reset
        // K2's approach walk to stand idle each frame.
        static unsigned k2idle_issued = ~0u;
        if (!strcmp(why, "native_interaction") && kja_int04_flow::held() &&
            (c == kja_int04::Cls::use || c == kja_int04::Cls::open || c == kja_int04::Cls::talk) &&
            kja_int04_flow::state.issued != k2idle_issued) {
            k2idle_issued = kja_int04_flow::state.issued;
            k2_idle53(polled_equipment.player_id, kja_int04::cls_name(c));
        }
    }
    capture(pose_stream.cache, polled_equipment.player_id, polled_equipment.right.weapon_class, why);
    // FPWEAP02 normally suspends in a kept GUI. Native body ownership instead retires presentation, procedural deltas,
    // READY contacts and named FP runs.
    fpweap02_off();
    kja_fpsuper::spin = 0.;
    kja_fpsuper::delta_ok = false;
    pose_stream.fp_weight = 0.f;
    pose_stream.blend = 1.f;
    pose_stream.cast_source = {};
    was_live = false;
}
bool poll() {
    if (!kja_dlgpose13s::enabled && !posecut53::enabled) return false;
    const auto s = kja_script::read();
    posecut53::poll(s);
    if (!kja_dlgpose13s::enabled) return false;
    kja_dlgpose13s::now_s = clock_s();
    kja_dlgpose13s::native_control = reason(s) != nullptr;
    if (kja_dlgpose13s::native_control) {
        release_visuals(); // existing qualified run retirement + selective byte restoration
        return true;
    }
    return false;
}
void restored() {
    if (!kja_dlgpose13s::enabled || !pose_stream.ready || reason()) return;
    if (!was_live || actor_seen != polled_equipment.player_id) {
        actor_seen = polled_equipment.player_id;
        was_live = true;
        log("DLGPOSE13S restore owner=ja weapon=%u reason=fresh_gameplay_pose actor=%08x blend_ms=%.0f",
            polled_equipment.right.weapon_class, actor_seen, double(kja_dlgpose13s::blend_s * 1000));
    }
}
void render() {
    if (!kja_dlgpose13s::enabled) return;
    __try {
        for (auto& f : fades) {
            if (!f.active) continue;
            // A new, paired NPC grant must not be painted over by its outgoing fade.
            const int slot = kja_enemy::runtime.owner.find_owning(f.actor);
            const bool npc_again = slot >= 0 && kja_enemy::runtime.slot[slot].pose.ready &&
                                   kja_enemy::runtime.owner.slot[slot].state == KJA_NPC_OWNED;
            // A resumed native-to-JA fade owns this actor from now on. K2 does not animate while paused, so the 80 ms
            // hand-back blended the body into K2's frozen native frame (a blaster attack under JA: pistol up by the
            // head). A pure pause holds the outgoing JA pose, also through a menu opened from the pause; when the pause
            // ends the 80 ms blend to native starts then, unless JA takes the body back first (null reason: the fade
            // ends as before).
            const char* const why_now = f.actor == polled_equipment.player_id ? reason() : "";
            if (f.hold_pause && !(why_now && (!strcmp(why_now, "pause") || (host.paused && !strcmp(why_now, "gui"))))) {
                f.hold_pause = false;
                f.start = clock_s();
                log("PAUSE53 end actor=%08x next=%s", f.actor, why_now ? why_now : "ja");
            }
            if (f.hold_use) {
                const char* end = nullptr;
                if (!why_now)
                    end = "ja";
                else {
                    static const char* const stop[] = {"cutscene", "movie",        "kotor_mode",
                                                       "item_use", "party_switch", "world_unavailable"};
                    for (const char* x : stop)
                        if (!strcmp(why_now, x)) end = x;
                    if (!end && (!std::isfinite(host.feet.x) || !std::isfinite(host.feet.y) ||
                                 std::fabs(host.feet.x - f.use_x) + std::fabs(host.feet.y - f.use_y) > .05f))
                        end = "k2_moved";
                    {
                        uint16_t a = 0;
                        bool pz =
                            false; // LOOT53 K2ANIM: never hold over an animation K2 starts (a script, a dialogue node, a use)
                        if (!end && f.k2_anim_ok && k2_anim_now(f.actor, a, pz) && a != f.k2_anim0 && !pz)
                            end = "k2_anim";
                    }
                }
                if (end) {
                    f.hold_use = false;
                    f.start = clock_s();
                    log("LOOT53 end actor=%08x why=%s next=%s", f.actor, end, why_now ? why_now : "ja");
                }
            }
            if (npc_again || !why_now ||
                (!f.hold_pause && !f.hold_use && clock_s() - f.start >= kja_dlgpose13s::blend_s)) {
                finish_fade(f);
                f = {};
                continue;
            }
            if (!resolve(f)) {
                f = {};
                continue;
            }
            const float w = (f.hold_pause || f.hold_use)
                                ? 1.f
                                : 1.f - kja_dlgpose13s::share(clock_s() - f.start); // PAUSE53 + LOOT53
            for (int i = 0; i < f.map->count; ++i)
                if (f.member[i]) {
                    auto& h = probe.h[i];
                    PartTRS cur{};
                    if (!kja_pose::copy_read(h.part + 8, &cur, sizeof(cur)) || !kja_pose::unit_trs(cur) ||
                        !kja_pose::writable(h.part + 8, sizeof(cur)))
                        continue;
                    if (!f.touched[i])
                        f.saved[i] = cur;
                    else
                        kja_dlgpose13s::observe_channels(f.saved[i], cur, f.written[i]);
                    const auto out = kja_pose::mix(f.saved[i], f.from[i], w);
                    if (kja_pose::copy_write(h.part + 8, &out, sizeof(out))) {
                        f.written[i] = out;
                        f.touched[i] = true;
                    }
                }
            for (int i = 0; i < kja_fpj::joint_count; ++i)
                if (f.fj_member[i]) {
                    const auto& j = probe.fpj[i];
                    PartTRS cur{};
                    if (!probe.fpj_same(j) || !kja_pose::copy_read(j.part + 8, &cur, sizeof(cur)) ||
                        !kja_pose::unit_trs(cur) || !kja_pose::writable(j.part + 8, sizeof(cur)))
                        continue;
                    if (!f.fj_touched[i])
                        f.fj_saved[i] = cur;
                    else
                        kja_dlgpose13s::observe_channels(f.fj_saved[i], cur, f.fj_written[i]);
                    const auto out = kja_pose::mix(f.fj_saved[i], f.fj_from[i], w);
                    if (kja_pose::copy_write(j.part + 8, &out, sizeof(out))) {
                        f.fj_written[i] = out;
                        f.fj_touched[i] = true;
                    }
                }
            const unsigned char dirty = 1;
            kja_pose::copy_write(f.gob + 0x13, &dirty, 1);
            update_dependents(f.gob);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        for (auto& f : fades) f = {};
        log("DLGPOSE13S release owner=k2 weapon=unknown reason=fade_render_fault");
    }
}
} // namespace dlgpose13s
void dlgpose13s_finish() {
    posecut53::finish();
    dlgpose13s::finish();
}
bool dlgpose13s_poll() {
    return dlgpose13s::poll();
}
void dlgpose13s_release_player() {
    dlgpose13s::release_player();
}
void dlgpose13s_restored() {
    dlgpose13s::restored();
}
void dlgpose13s_render() {
    dlgpose13s::render();
    posecut53::draw(0);
    posecut53::diag();
} // Diag
void dlgpose13s_npc_restored(uint32_t actor, unsigned weapon) {
    if (kja_dlgpose13s::enabled)
        log("DLGPOSE13S restore owner=ja weapon=%u reason=fresh_companion_pose actor=%08x blend_ms=80", weapon, actor);
}
void dlgpose13s_configure(const wchar_t* ini) {
    posecut53::configure(ini);
    kja_dlgpose13s::enabled = GetPrivateProfileIntW(L"kja", L"dlgpose13s", 1, ini) != 0;
    dlgpose13s::pause53 = GetPrivateProfileIntW(L"kja", L"pause53", 1, ini) != 0;
    log("PAUSE53 config enabled=%d (a pause holds the JA pose; the native blend starts when the pause ends)",
        int(dlgpose13s::pause53));
    dlgpose13s::loot53 = GetPrivateProfileIntW(L"kja", L"loot53", 1, ini) != 0;
    log("LOOT53 config enabled=%d (a use / open interaction holds the JA pose until JA is back or K2 moves the body)",
        int(dlgpose13s::loot53));
    dlgpose13s::k2idle53 = GetPrivateProfileIntW(L"kja", L"loot53_k2idle", 1, ini) != 0; // LOOT53 K2IDLE
    log("LOOT53 config k2idle=%d (a use / open / talk hand-over puts K2's own player animation on its stand idle; no hold from first person)",
        int(dlgpose13s::k2idle53));
    kja_dlgpose13s::capture = dlgpose13s::capture;
    kja_dlgpose13s::restored = dlgpose13s_npc_restored;
    log("DLGPOSE13S config enabled=%d blend_ms=80 channels=q,p,scale companions=longgun native_runs=qualified",
        int(kja_dlgpose13s::enabled));
}
