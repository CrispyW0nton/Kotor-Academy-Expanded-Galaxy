// Include after enemy_runtime and grip_native. All callbacks run on the existing pinned game thread.
#include "native_crush_core_CRUSH02_v001.h"
namespace kja_crush_native {
using namespace kja_crush;
inline bool ground_choke = true;
// The K2 standing choke only for a victim JA has on the ground and keeps there, with a short blend at the hand-overs.
inline bool air_guard = true;
inline unsigned settle_ms = 150, blend_ms = 150;
inline void (*air_log)(const char*, ...) = nullptr;
enum AirVeto : uint32_t { AirNone = 0, AirPendingLift = 1, AirJaDown = 2 };
inline const char* air_name(uint32_t v) {
    return v == AirPendingLift ? "pending_lift" : v == AirJaDown ? "ja_knock_lease" : "none";
}
struct Body {
    Session session;
    kja_droid_native::Clip lease;
    bool owns_run = false, first_committed = false, standing = false;
    bool fading = false, ramp = false;
    uint64_t settle_since = 0, fade_until = 0, logged_start = 0;
    uint32_t veto = 0;
}; // CHOKEAIR13N fields
inline Body bodies[kja_grip::Slots];
inline bool standing_v001(int i) { // The unchanged 13f rule; standing below adds the two air vetoes
    auto& rt = kja_enemy::runtime;
    const auto& r = rt.slot[i];
    const auto& g = r.grant;
    const auto& a = kja_grip_native::out.grants[i];
    const auto& echo = kja_grip_native::peer.slots[i];
    const bool moving =
        kja_grip::key(a, g, uint32_t(i)) && echo.id == g.object_id && echo.owner_epoch == g.owner_epoch &&
        echo.revision == a.revision &&
        (echo.phase == kja_grip::Holding || echo.phase == kja_grip::Falling || echo.phase == kja_grip::Suspended) &&
        (!(echo.reserved & kja_grip::MotionJka) || !(echo.reserved & kja_grip::MotionGround));
    return ground_choke && rt.live() && rt.peer_fresh && r.active_echo && !kja_grip_native::out.stop_reason &&
           g.state == KJA_NPC_OWNED && g.hp > 0 && g.effects_revision &&
           ((g.effects & KJA_NPC_E_CHOKED_STUN01) || (a.authorized && a.values.mode == kja_grip::LiftMoveCrush)) &&
           (g.effects & KJA_NPC_E_HELPLESS) && !(g.effects & KJA_NPC_E_KNOCKDOWN) &&
           (r.status.flags & KJA_NPC_S_GROUND) && !moving;
}
// Two states standing_v001 reads as "on the ground" although the victim does not stand there.
//  pending_lift K2 authorized a JKA lift (GRIP01) that JA has not echoed yet. STUN01's choke rises one frame before the authorization
//                 and JA lifts the body at once (13m: CRUSH02 begin frame 147080, GRIP01 authorize 147081, JA hold z=48.125 then +24).
//  ja_knock_lease JA still presents its KnockLease down / get-up (JA BOTH_KNOCKDOWN1..BOTH_FORCE_GETUP_B6 = 1219..1238, game/anims.h)
//                 after K2's own knockdown ended first (13m 19:08:01.365, 13l 20:53:30.774, 13i 21:22:16.592: clip over a lying body).
inline uint32_t air_veto(int i) {
    if (!air_guard) return AirNone;
    auto& rt = kja_enemy::runtime;
    const auto& r = rt.slot[i];
    const auto& g = r.grant;
    const auto& a = kja_grip_native::out.grants[i];
    const auto& echo = kja_grip_native::peer.slots[i];
    if (kja_grip::key(a, g, uint32_t(i)) && a.authorized && a.release_reason == kja_grip::None && a.revision &&
        a.values.mode != kja_grip::K2Hold &&
        (echo.id != g.object_id || echo.owner_epoch != g.owner_epoch || echo.revision != a.revision))
        return AirPendingLift;
    const auto down = [](int32_t anim) { return anim >= 1219 && anim <= 1238; };
    if (kja_npc::echoes(r.status, g) && (down(r.status.legs_anim) || down(r.status.torso_anim))) return AirJaDown;
    return AirNone;
}
inline bool standing(int i) {
    return standing_v001(i) && !air_veto(i);
}
// standing_v001 without its presentation-only ground / not-moving terms (choke effect only, never Crush): a fade-out of
// at most blend_ms may finish on it. Identity, liveness, ownership, HP, helpless and knockdown still end the clip at
// once.
inline bool fade_ok(int i) {
    auto& rt = kja_enemy::runtime;
    const auto& r = rt.slot[i];
    const auto& g = r.grant;
    return air_guard && blend_ms && ground_choke && rt.live() && rt.peer_fresh && r.active_echo &&
           !kja_grip_native::out.stop_reason && g.state == KJA_NPC_OWNED && g.hp > 0 && g.effects_revision &&
           (g.effects & KJA_NPC_E_CHOKED_STUN01) && (g.effects & KJA_NPC_E_HELPLESS) &&
           !(g.effects & KJA_NPC_E_KNOCKDOWN);
}
inline bool controlled_crush(int i) {
    const auto& rt = kja_enemy::runtime;
    const auto& g = rt.slot[i].grant;
    const auto& a = kja_grip_native::out.grants[i];
    return a.spell == kja_grip_native::CrushRow && a.status == kja_grip_native::CrushStatus &&
           a.values.reserved[1] == kja_grip_native::GripCtrlView && a.values.mode == kja_grip::LiftMoveCrush &&
           kja_grip::key(a, g, uint32_t(i)) && a.effect_id && a.caster == rt.out.player_id;
}
inline bool controlled_crush_live(int i, bool fresh) {
    const auto& rt = kja_enemy::runtime;
    const auto& r = rt.slot[i];
    const auto& g = r.grant;
    if (!fresh || !controlled_crush(i) || !rt.live() || !rt.peer_fresh || !r.active_echo ||
        kja_grip_native::out.stop_reason || g.state != KJA_NPC_OWNED || g.hp <= 0 ||
        (g.effects & KJA_NPC_E_KNOCKDOWN) || kja_companion::ally(g))
        return false;
    const auto& a = kja_grip_native::out.grants[i];
    if (!a.authorized && a.release_reason != kja_grip::FUp) return false;
    // F-up releases translation immediately. Only the still-present native effect can retain articulation.
    kja_grip_native::Applied effect{};
    return kja_grip_native::read_applied(kja_enemy_native::creature(g.object_id), effect) &&
           kja_grip_native::gripctrl_same_effect(i, effect);
}
inline bool authorization(int i) {
    if (bodies[i].standing && bodies[i].fading)
        return fade_ok(i) && GetTickCount64() < bodies[i].fade_until; // CHOKEAIR13N bounded fade-out
    if (bodies[i].standing) return standing(i);
    auto& rt = kja_enemy::runtime;
    const auto& g = rt.slot[i].grant;
    const auto& a = kja_grip_native::out.grants[i];
    const bool fresh = kja_npc::fresh(kja_grip_native::out.qpc, kja_npc::now(), kja_npc::frequency()) &&
                       kja_grip_native::out.host_epoch == rt.out.host_epoch &&
                       kja_grip_native::out.area_id == rt.out.area_id &&
                       kja_grip_native::out.player_id == rt.out.player_id;
    if (controlled_crush(i)) return controlled_crush_live(i, fresh);
    return kja_crush::authorization(a, g, uint32_t(i), kja_grip_native::out.player_id, rt.live(), rt.peer_fresh,
                                    rt.slot[i].active_echo, kja_grip_native::out.stop_reason != 0,
                                    kja_npc::fresh(kja_grip_native::out.qpc, kja_npc::now(), kja_npc::frequency()) &&
                                        kja_grip_native::out.host_epoch == rt.out.host_epoch &&
                                        kja_grip_native::out.area_id == rt.out.area_id &&
                                        kja_grip_native::out.player_id == rt.out.player_id,
                                    kja_companion::ally(g));
}
inline Key key(int i) {
    auto& r = kja_enemy::runtime.slot[i];
    auto& p = r.pose;
    auto& c = p.cache;
    if (!p.ready || !c.map || !c.identity() || c.gob != r.gob || c.generation != p.packet.entity_generation) return {};
    bool root_found = false;
    for (int j = 0; j < c.map->count; ++j)
        if (!_stricmp(c.map->entries[j].name, "rootdummy") && c.map->entries[j].parent >= 0) root_found = true;
    if (!root_found) return {}; // no broad fallback for unrelated/missing humanoid root topology
    const uint64_t effect = bodies[i].standing ? (0x8000000000000000ull | uint64_t(r.grant.effects_revision))
                                               : kja_grip_native::out.grants[i].effect_id;
    return {r.grant.object_id,
            r.grant.owner_epoch,
            p.packet.entity_generation,
            uint32_t(c.gob),
            uint32_t(c.model),
            uint32_t(c.root),
            effect,
            p.builds + 1,
            kja_grip_native::out.host_epoch,
            kja_grip_native::out.area_id};
}
inline void forget(int i) {
    bodies[i].session.end();
    bodies[i].lease.active = false;
    bodies[i].owns_run = false;
    bodies[i].fading = false;
}
inline void stop(int i, uintptr_t gob) {
    auto& b = bodies[i];
    __try {
        const auto& k = b.session.key;
        auto& pose = kja_enemy::runtime.slot[i].pose;
        // Never free a run from a replaced tree or a matching-name foreign run.
        if (b.owns_run && b.session.active && gob == k.gob && pose.cache.generation == k.generation &&
            pose.builds + 1 == k.build && pose.cache.identity() &&
            kja_droid_native::at<uintptr_t>(gob, 0x84) == k.model &&
            kja_droid_native::at<uintptr_t>(gob, 0x98) == k.root &&
            kja_droid_native::owned_run(gob, b.lease) == b.session.run)
            kja_droid_native::stop(gob, b.lease);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    forget(i); // consumed effect identity persists: boundaries cannot replay the old reaction
}
// Veto log, settle clock and the bounded fade-out. Returns the standing wish for prepare_raw.
inline bool air_step(int i, uint64_t now) {
    auto& b = bodies[i];
    const auto& g = kja_enemy::runtime.slot[i].grant;
    const uint32_t v = (g.effects & KJA_NPC_E_CHOKED_STUN01) ? air_veto(i) : AirNone;
    if (v != b.veto) {
        b.veto = v;
        if (v && air_log) air_log("CHOKEAIR13N veto slot=%d id=%08x reason=%s", i, g.object_id, air_name(v));
    }
    const bool want = standing(i);
    if (want) {
        if (!b.settle_since) b.settle_since = now ? now : 1;
    } else
        b.settle_since = 0;
    if (b.standing && b.session.active && b.session.started != b.logged_start) {
        b.logged_start = b.session.started;
        if (air_log)
            air_log("CHOKEAIR13N blend_in slot=%d id=%08x settle_ms=%u blend_ms=%u", i, g.object_id, settle_ms,
                    blend_ms);
    }
    if (b.fading) {
        if (want) {
            b.fading = false;
            return true;
        }
        if (b.session.active && fade_ok(i) && now < b.fade_until) return true;
        b.fading = false;
        return false;
    }
    const auto& a = kja_grip_native::out.grants[i];
    if (!want && b.standing && b.session.active && fade_ok(i) &&
        !(a.authorized && a.values.mode == kja_grip::LiftMoveCrush)) {
        b.fading = true;
        b.fade_until = now + blend_ms;
        if (air_log)
            air_log("CHOKEAIR13N fade_out slot=%d id=%08x ms=%u reason=%s", i, g.object_id, blend_ms,
                    v ? air_name(v) : "airborne");
        return true;
    }
    return want;
}
// A NEW standing clip only after the victim has qualified continuously for settle_ms (repeats are not delayed).
inline bool air_settled(int i, uint64_t now) {
    const auto& b = bodies[i];
    return !air_guard || !b.standing || !settle_ms ||
           (b.settle_since && now >= b.settle_since && now - b.settle_since >= settle_ms);
}
// Weight of a live standing clip: 0 -> 1 over blend_ms after it starts from a non-standing state (never on the clip's
// own repeat), 1 -> 0 over a fade-out. Crush is unchanged.
inline float air_weight(int i, uint64_t now) {
    const auto& b = bodies[i];
    if (!air_guard || !blend_ms || !b.standing) return 1.f;
    float w = 1.f;
    const uint64_t t0 = b.session.started;
    if (b.ramp && now >= t0 && now - t0 < blend_ms) {
        w = float(now - t0) / float(blend_ms);
        if (w < .05f) w = .05f;
    }
    if (b.fading) w *= b.fade_until > now ? float(b.fade_until - now) / float(blend_ms) : 0.f;
    return w;
}
// Does this body (its own model or a supermodel) have the clip?
inline bool has_clip357(uintptr_t gob, const char* name) {
    const uintptr_t model = gob ? kja_droid_native::at<uintptr_t>(gob, 0x84) : 0;
    if (!model) return false;
    const uintptr_t clip =
        reinterpret_cast<uintptr_t(__cdecl*)(uintptr_t, const char*)>(KJA_DROID01_ADDRESS(0x4dcf50))(model, name);
    return clip && !_stricmp(reinterpret_cast<const char*>(clip + 8), name); // the lookup answers "default" on a miss
}
inline uintptr_t run357(uintptr_t gob, const char* name) {
    const unsigned count = kja_droid_native::at<unsigned>(gob, 0xe0);
    const uintptr_t list = kja_droid_native::at<uintptr_t>(gob, 0xdc);
    if (count > 512 || (!list && count)) return 0;
    for (unsigned j = 0; j < count; ++j) {
        const uintptr_t run = kja_droid_native::at<uintptr_t>(list, j * 4),
                        clip = run ? kja_droid_native::at<uintptr_t>(run) : 0;
        if (clip && !_stricmp(reinterpret_cast<const char*>(clip + 8), name)) return run;
    }
    return 0;
}
// While K2's crush holds the player, the body shows K2's own crush clip; position and lift stay JA's. Share 0..1,
// ramped in over 150 ms.
struct Player357 {
    kja_droid_native::Clip lease;
    uintptr_t gob = 0;
    uint64_t since = 0;
    bool active = false, failed = false;
} player357;
inline float player_weight357(uintptr_t gob) {
    __try {
        const uint32_t mask = kja_enemy::runtime.player_effects.mask;
        auto& p = player357;
        const uint64_t now = GetTickCount64();
        if (!gob || !(mask & KJA_NPC_E_CRUSHED_PLAYERFX01) || !(mask & KJA_NPC_E_HELPLESS)) {
            if (p.active) {
                if (p.lease.active && p.gob == gob) kja_droid_native::stop(gob, p.lease);
                p = Player357{};
            }
            return 0.f;
        }
        if (!p.active || p.gob != gob) {
            p = Player357{};
            p.active = true;
            p.gob = gob;
            p.since = now;
            const bool engine = run357(gob, "crushdamage") != 0;
            if (!engine && !kja_droid_native::play(gob, "crushdamage", 0, now, p.lease)) p.failed = true;
            if (kja_grip_native::logger)
                kja_grip_native::logger("CRUSH357 player clip=crushdamage source=%s", p.failed ? "missing"
                                                                                      : engine ? "engine"
                                                                                               : "bridge");
            return 0.f;
        }
        if (p.failed || !run357(gob, "crushdamage")) return 0.f;
        return now - p.since >= 150 ? 1.f : float(now - p.since) / 150.f;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        player357 = Player357{};
        return 0.f;
    }
}
inline void prepare_raw(int i, uintptr_t gob) {
    auto& b = bodies[i];
    auto& r = kja_enemy::runtime.slot[i];
    const uint64_t now = GetTickCount64();
    const bool want = !controlled_crush_live(i, true) && (air_guard ? air_step(i, now) : standing_v001(i));
    const bool had =
        b.session.active && b.standing; // A standing clip was live entering this frame (its repeat never ramps)
    if (b.session.active && b.standing != want) stop(i, gob);
    b.standing = want;
    const bool auth = authorization(i);
    const Key k = key(i);
    // Repeating the existing standing choke clip is presentation only; it never recreates the effect or a lift.
    if (b.standing && !b.session.active) b.session.consumed = {};
    const char* victim_clip = b.standing ? "choke" : "crushdamage";
    uint32_t victim_ms357 =
        0; // A body without the clip (Darth Nihilus) hangs in its whirlwind clip for the length of the crush
    if (!b.standing && !has_clip357(gob, victim_clip)) {
        victim_clip = has_clip357(gob, "whirlwind") ? "whirlwind" : "horror";
        victim_ms357 = 2000;
    }
    if (b.session.active && !b.session.live(k, auth, now)) stop(i, gob);
    if (b.standing && !b.session.active) b.session.consumed = {};
    if (b.session.active || !air_settled(i, now) || !b.session.begin(k, auth, now))
        return;                               // CHOKEAIR13N settle before a new standing clip
    b.ramp = air_guard && b.standing && !had; // CHOKEAIR13N blend in only from a non-standing state
    b.first_committed = false;
    // Existing exact native lookup observes the loaded model/supermodel chain, including Override. If K2 already plays the
    // real victim clip, observe it without owning or deleting it. Multiple matching runs are ambiguous. A new run is
    // needed only when none exists.
    const unsigned count = kja_droid_native::at<unsigned>(gob, 0xe0);
    const uintptr_t list = kja_droid_native::at<uintptr_t>(gob, 0xdc);
    if (count > 512 || (!list && count)) return;
    uintptr_t existing = 0;
    for (unsigned j = 0; j < count; ++j) {
        const uintptr_t run = kja_droid_native::at<uintptr_t>(list, j * 4),
                        clip = run ? kja_droid_native::at<uintptr_t>(run) : 0;
        if (clip && !_stricmp(reinterpret_cast<const char*>(clip + 8), victim_clip)) {
            if (existing) return;
            existing = run;
        }
    }
    if (existing) {
        const uintptr_t clip = kja_droid_native::at<uintptr_t>(existing);
        const unsigned flags = kja_droid_native::at<unsigned>(existing, 8);
        const float cursor = kja_droid_native::at<float>(existing, 0x10),
                    speed = kja_droid_native::at<float>(existing, 4), length = kja_droid_native::at<float>(clip, 0x50);
        if ((flags & ~0x5fu) || (flags & 0x20u) || !std::isfinite(cursor) || !std::isfinite(speed) ||
            !std::isfinite(length) || cursor < 0 || speed <= 0 || speed > 4 || length <= cursor || length > 60)
            return;
        b.session.run = uint32_t(existing);
        b.session.clip = uint32_t(clip);
        b.session.flags = flags;
        b.session.until = now + uint64_t((length - cursor) / speed * 1000.f);
        b.session.active = true;
        b.owns_run = false;
        return; // never stop an engine-owned run; actual controller receipt is still mandatory
    }
    r.pose.cache.restore(); // drop earlier JA writes before native ordinary animation owns the locals
    if (!kja_droid_native::play(gob, victim_clip, victim_ms357, now, b.lease)) return;
    const uintptr_t token = kja_droid_native::owned_run(gob, b.lease);
    if (!token) {
        b.lease.active = false;
        return;
    }
    b.session.run = uint32_t(token);
    b.session.clip = kja_droid_native::at<uint32_t>(token);
    b.session.active = true;
    b.session.until = b.lease.until;
    b.session.flags = 0x4b;
    b.owns_run = true;
    if (kja_grip_native::logger)
        kja_grip_native::logger("CRUSH02 begin slot=%d id=%08x epoch=%u effect=%llu clip=%s duration_ms=%llu", i,
                                k.actor, k.epoch, k.effect, victim_clip, b.session.until - now);
}
inline void prepare(int i, uintptr_t gob) {
    __try {
        prepare_raw(i, gob);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        forget(i);
    }
}
inline void invalidate_receipts() {
    for (auto& b : bodies) b.session.receipt_frame = ~0u;
}
inline void controllers_raw(uint32_t bp, uint32_t frame) {
    // Called only inside the qualified ordinary ApplyControllers-return hook's SEH/FP guard.
    if (bp < 0x210) {
        invalidate_receipts();
        return;
    }
    uint32_t gob = 0, run = 0;
    if (!kja_pose::copy_read(bp - 0x210, &gob, 4) || !kja_pose::copy_read(bp - 0x78, &run, 4)) {
        invalidate_receipts();
        return;
    }
    for (int i = 0; i < int(kja_grip::Slots); ++i) {
        auto& s = bodies[i].session;
        if (!s.active || s.key.gob != gob || s.run != run) continue;
        uint32_t words[6]{};
        if (!kja_pose::copy_read(run, words, sizeof(words))) {
            s.receipt_frame = ~0u;
            return;
        }
        float speed, cursor, weight;
        memcpy(&speed, words + 1, 4);
        memcpy(&cursor, words + 4, 4);
        memcpy(&weight, words + 5, 4);
        if (words[2] != s.flags || !authorization(i)) {
            s.receipt_frame = ~0u;
            return;
        }
        s.observed(key(i), frame, run, words[0], cursor, weight, speed);
        return;
    }
}
inline void controllers(uint32_t bp, uint32_t frame) {
    __try {
        controllers_raw(bp, frame);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        invalidate_receipts();
    }
}
inline float mix(kja_npc_pose::Slot& pose) {
    __try {
        for (int i = 0; i < int(kja_grip::Slots); ++i) {
            auto& r = kja_enemy::runtime.slot[i];
            if (&r.pose != &pose) continue;
            auto& s = bodies[i].session;
            const Key k = key(i);
            if (!s.live(k, authorization(i), GetTickCount64())) return 0;
            // Require exact live run identity and no later effective priority writer.
            const unsigned count = kja_droid_native::at<unsigned>(pose.gob, 0xe0);
            const uintptr_t list = kja_droid_native::at<uintptr_t>(pose.gob, 0xdc);
            if (count > 512 || (!list && count)) return 0;
            for (unsigned j = 0; j < count; ++j) {
                const uintptr_t run = kja_droid_native::at<uintptr_t>(list, j * 4);
                if (!run) return 0;
                const unsigned flags = kja_droid_native::at<unsigned>(run, 8);
                const float w = kja_droid_native::at<float>(run, 0x14);
                if (run == s.run) {
                    if (flags != s.flags) return 0;
                    return s.matches(k, true, GetTickCount64(), pose.render_frame, uint32_t(run),
                                     kja_droid_native::at<uint32_t>(run), kja_droid_native::at<float>(run, 0x10), w,
                                     kja_droid_native::at<float>(run, 4), controlled_crush(i) ? .001f : .999f)
                               ? air_weight(i, GetTickCount64())
                               : 0.f;
                } // CHOKEAIR13N blend
                if (!(flags & 0x20u) && (!std::isfinite(w) || w < 0 || w > .001f)) return 0;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return 0;
}
// Called only after the actual NPC Cache::apply returns success, never from mix. No native reads here: identifiers are
// the same-call sampled receipt and slot frame.
inline void committed(kja_npc_pose::Slot& pose, float weight) {
    if (!(weight > 0.f) || !std::isfinite(weight)) return;
    for (int i = 0; i < int(kja_grip::Slots); ++i) {
        if (&kja_enemy::runtime.slot[i].pose != &pose) continue;
        auto& b = bodies[i];
        const auto& s = b.session;
        if (!s.active || b.first_committed || s.receipt_frame != pose.render_frame) return;
        b.first_committed = true;
        if (controlled_crush(i) && kja_grip_native::logger)
            kja_grip_native::logger(
                "POWERSET147 crush_rig id=%08x gen=%u owner=%u effect=%llu frame=%u cursor=%.3f native=crushdamage ja=root_translation",
                s.key.actor, s.key.generation, s.key.epoch, (unsigned long long)s.key.effect, pose.render_frame,
                double(s.cursor));
        if (kja_grip_native::logger)
            kja_grip_native::logger(
                "CRUSH02 first_apply slot=%d id=%08x epoch=%u effect=%llu frame=%u model=%08x root=%08x generation=%u build=%llu run=%08x weight=%.3f",
                i, s.key.actor, s.key.epoch, s.key.effect, pose.render_frame, s.key.model, s.key.root, s.key.generation,
                s.key.build, s.run, double(weight));
        return;
    }
}
// CHOKEAIR13N switches ([kja] of kja_bridge.ini); choke_air_guard=0 is the 13m behaviour exactly.
inline void configure_air(const wchar_t* ini, void (*log)(const char*, ...)) {
    air_log = log;
    air_guard = GetPrivateProfileIntW(L"kja", L"choke_air_guard", 1, ini) != 0;
    settle_ms = GetPrivateProfileIntW(L"kja", L"choke_ground_settle_ms", 150, ini);
    if (settle_ms > 1000) settle_ms = 1000;
    blend_ms = GetPrivateProfileIntW(L"kja", L"choke_ground_blend_ms", 150, ini);
    if (blend_ms > 500) blend_ms = 500;
    if (log)
        log("CHOKEAIR13N config air_guard=%d settle_ms=%u blend_ms=%u vetoes=pending_lift,ja_knock_lease fade=choke_only",
            int(air_guard), settle_ms, blend_ms);
}
} // namespace kja_crush_native
