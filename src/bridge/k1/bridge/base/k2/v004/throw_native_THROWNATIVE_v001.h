#pragma once
// Included by bridge_v004.cpp after log (KJA_THROW_LOG) and the combat headers. Everything runs on the game thread from
// KjaFrame, under SEH, and re-resolves the player creature/stats on every call. No pointer is kept.
//
// Native evidence:
//   0x006BD9C0 stats spell check, thiscall ECX=CSWSCreatureStats, (uint8 list, int spell, int affordable), ret 0xC.
//              NWScript GetSpellAcquired(784) passes list 0/affordable 0, GetHasSpell(377) affordable 1 (0x0067E590).
//   0x006A41C0 class known-list test, thiscall ECX=stats+0x90+i*0x28 (class i), (uint8 list, int spell), ret 8.
//   0x006B8F40 per-class cost check (FP incl. Force Body), thiscall ECX=stats, (spell, uint8 class, uint8 domain.
//              uint8 metamagic), ret 0x10, bool in AL. The player cast-input handler 0x0065BE70 (message 0x11) calls it
//              right before AddCastSpellActions.
//   0x00563C90 thiscall ECX=creature, (int 1), ret 4: combat entry the same handler calls when creature+0x520 != 1.
//   0x00565310 AddCastSpellActions, thiscall ECX=creature, 18 dwords (target vector by value), ret 0x48. Called here
//              with the input handler values except final=1 (INPUT02b shared helper). Final=0 queues a
//              type-9 entry on the creature's combat round (0x00591670); 0x006D9500 case 9 re-calls 0x00565310 with 1.
//              which adds the cast action (0x005B96F0: "throw" conj/cast animations, range move, FP payment
//              0x005818A0, impact event 8 via 0x005482A0). Impact script k_sp1_generic -> EffectLightsaberThrow
//              (routine 702 = 0x006784D0, effect type 100) -> apply handler 0x005A8860 schedules the flight visual and
//              per-target damage (effect 0x26) as delayed events. THROWNATIVE02 has NOT proved where live damage
//              disappears; native action acceptance is not evidence of completed effects. Its trace gates stay intact.
//   Spell table *(*(0x00A1B4D0)+0x104), row 0x006C1450 (thiscall, ret 4), stride 0x1A8; ConjTime +0x4C, CastTime
//              +0xB4, CatchTime +0xF8 (stores 0x006C281D / 0x006C2B7E / 0x006C3027 in the loader 0x006C1490).
//   Range 'W' (rows 4/49) = ranges.2da row 19 SpellRngThrow 15 m (0x0069DEA0 loads it into rules+0x18; 0x005642D0
//              adds both creatures' personal-space radii minus 0.1). Beyond range K2 would add a move action that fights
//              the JA transform, so targets are limited to range_m (default 14 m).
//   Hostile list: the same area list and filters as CB01's snapshot (0x005453C0 area, +0x194 ids, +0x198 count.
//              kja_cb_native::is_enemy, hp > 0).
#include "../../protocol/kja_throw_THROWNATIVE_v001.h"
#include "cast_native_THROWNATIVE03_v001.h"
#include "pick_view_CAM03_v001.h" // 3P crosshair pick from the K2-match camera
#include <cmath>
#ifndef KJA_THROW_LOG
#define KJA_THROW_LOG(...) ((void)0)
#endif
namespace kja_throw {
using kja_cb_native::field;
constexpr uint32_t OBJECT_INVALID = 0x7f000000u;

inline bool stats_has_spell(uintptr_t stats, uint32_t spell, int affordable) {
    using Has = int(__thiscall*)(uintptr_t, uint32_t, uint32_t, int);
    return reinterpret_cast<Has>(0x6bd9c0)(stats, 0, spell, affordable) != 0;
}
// First class whose known list holds the spell and whose cost is payable now; -1 = none.
inline int class_index(uintptr_t stats, uint32_t spell) {
    const int n = field<uint8_t>(stats, 0x8d);
    if (n < 1 || n > 8) return -1;
    using Knows = int(__thiscall*)(uintptr_t, uint32_t, uint32_t);
    using Pay = char(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t);
    for (int i = 0; i < n; ++i)
        if (reinterpret_cast<Knows>(0x6a41c0)(stats + 0x90 + uintptr_t(i) * 0x28, 0, spell) &&
            reinterpret_cast<Pay>(0x6b8f40)(stats, spell, uint32_t(i), 0, 0))
            return i;
    return -1;
}
inline uintptr_t spell_row(uint32_t spell) {
    const uintptr_t rules = *reinterpret_cast<uintptr_t*>(0xa1b4d0);
    if (!rules) return 0;
    const uintptr_t table = field<uintptr_t>(rules, 0x104);
    if (!table) return 0;
    return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x6c1450)(table, int(spell));
}
// Conj + cast + catch from the loaded row, retaining THROWNATIVE's 600 ms scheduling allowance. INPUT02b dispatches
// direct actions; this time window is a pose hold, not proof of effect completion.
inline uint32_t window_ms(uint32_t spell) {
    uint32_t ms = 3000;
    const uintptr_t row = spell_row(spell);
    if (row) {
        const int a = field<int>(row, 0x4c), b = field<int>(row, 0xb4), c = field<int>(row, 0xf8);
        const long long sum = (long long)a + b + c;
        if (a >= 0 && b >= 0 && c >= 0 && sum >= 500 && sum <= 8000) ms = uint32_t(sum);
    }
    return ms + 600;
}
struct Pick {
    uint32_t id;
    float dist, angle_deg, dz;
    kja_vec3 feet;
};
// The nearest-to-the-crosshair reject, so a refused press says why.
struct Miss {
    int hostiles = 0;
    uint32_t id = OBJECT_INVALID;
    float dist = -1, dz = 0, angle_deg = -1, cone_deg = -1;
    const char* why = "no living hostile in the area";
};
inline constexpr const char* los_blocked = "K2 line of sight blocked";
// Hostile closest to the JA crosshair ray (camera position/forward, K2 metres) within range_m of the player and inside
// cone_deg (or within 0.75 m of the ray). Returns false when nobody qualifies. Distance from the JA feet `me` (true 3D
// from a platform; the server z is walkmesh-snapped) and the best of five torso samples 0.4-1.6 m above the target's
// feet instead of one feet+1 m point (looking down from / up at a ledge). K2 snaps the committed server z. THROWAIM:
// looking down from a platform at a close Sith the camera ray cannot pass near his torso, so the cone widens
// with elevation: cone_eff = cone + atan(|dz| / max(d, 1 m)), capped at max(45 deg, cone).
inline bool pick(uintptr_t srv, uintptr_t player, uint32_t player_id, const kja_vec3& me, const kja_vec3& eye,
                 const kja_vec3& fwd, float range_m, float cone_deg, Pick& best, Miss& miss) {
    best = {};
    best.id = OBJECT_INVALID;
    miss = {};
    const uintptr_t area = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(player);
    if (!area) return false;
    const uint32_t area_id = field<uint32_t>(player, 0x90);
    const uintptr_t ids = field<uintptr_t>(area, 0x194);
    const int count = field<int>(area, 0x198);
    if (count < 0 || count > 65536 || (!ids && count)) return false;
    const float fl = std::sqrt(fwd.x * fwd.x + fwd.y * fwd.y + fwd.z * fwd.z);
    if (!(fl > 0.5f && fl < 2.f)) return false;
    const kja_vec3 f{fwd.x / fl, fwd.y / fl, fwd.z / fl};
    const float rad = 3.14159265f / 180.f, cone = cone_deg * rad, cap = std::fmax(45.f, cone_deg) * rad;
    float best_angle = 1e9f;
    for (int i = 0; i < count; ++i) {
        const uint32_t id = field<uint32_t>(ids, i * 4);
        if (id == player_id) continue;
        const uintptr_t c = kja_cb_native::creature(srv, id);
        if (!c || field<uint32_t>(c, 0x90) != area_id) continue;
        if (kja_cb_native::hp(c) <= 0 || !kja_cb_native::is_enemy(srv, id, player_id)) continue;
        kja_vec3 feet = field<kja_vec3>(c, 0x94);
        if (kja_los::npc_feet) kja_los::npc_feet(id, feet); // owned NPC: JA feet (unchanged when not owned)
        if (!std::isfinite(feet.x) || !std::isfinite(feet.y) || !std::isfinite(feet.z)) continue;
        ++miss.hostiles;
        const float ox = feet.x - me.x, oy = feet.y - me.y, oz = feet.z - me.z,
                    dist = std::sqrt(ox * ox + oy * oy + oz * oz);
        const float cone_eff = std::fmin(cap, cone + std::atan(std::fabs(oz) / std::fmax(dist, 1.f)));
        float angle = 1e9f;
        bool aimed = false;
        for (int k = 0; k < 5; ++k) {
            const float vx = feet.x - eye.x, vy = feet.y - eye.y, vz = feet.z + .4f + .3f * float(k) - eye.z;
            const float along = vx * f.x + vy * f.y + vz * f.z;
            if (along < 0.25f) continue;
            const float perp = std::sqrt(std::fmax(0.f, vx * vx + vy * vy + vz * vz - along * along)),
                        a = std::atan2(perp, along);
            if (a <= cone_eff || perp <= 0.75f) aimed = true;
            if (a < angle) angle = a;
        }
        const float deg = angle < 1e8f ? angle / rad : 180.f;
        const char* reject = angle >= 1e8f    ? "behind the camera"
                             : dist > range_m ? "out of range"
                             : !aimed         ? "outside the aim cone"
                                              : nullptr;
        if (reject) {
            if (miss.id == OBJECT_INVALID || deg < miss.angle_deg) {
                miss.id = id;
                miss.dist = dist;
                miss.dz = oz;
                miss.angle_deg = deg;
                miss.cone_deg = cone_eff / rad;
                miss.why = reject;
            }
            continue;
        }
        if (angle < best_angle) {
            best_angle = angle;
            best.id = id;
            best.dist = dist;
            best.angle_deg = deg;
            best.dz = oz;
            best.feet = feet;
        }
    }
    return best.id != OBJECT_INVALID;
}
inline int add_cast(uintptr_t creature, uint32_t spell, int cls, uint32_t target) {
    // Exact native menu submission, shared with F-cast. Keep final=0 here: row loss is disproven; changing routes
    // cannot fix zero dice.
    return kja_cast_native::add(creature, spell, cls, target, kja_cast_native::Route::round_queue);
}

// Parked-cast watchdog. Polled every KjaFrame until the los arm deadline (window + 3.5 s: round case 9 0x006D9500 adds
// 0x11/0x13/0x0f up to one 3 s round later). Parked = 0x0f queued behind 0x1e (wait) or 0x01 (move), the re-queue a
// failed 0x11 range/LOS re-check (0x005BC1D0 ->
// 0x00585CC0) produces, for >= 500 ms (>= 1500 ms while the head is 0x11; a 0x11 head seen once is never cleared).
// Then ClearAllActions 0x00541080(c,1) (as ENEMY01). Queue head: c+0x100 -> internal -> node+8 -> record (0x00521060);
// FindQueuedActionById 0x0053F560. A 0x0f seen queued and then gone = the cast ran: the watch ends.
struct Watch {
    bool active = false, seen = false;
    uint32_t seq = 0, spell = 0, target = OBJECT_INVALID, head = 0, action = 0x0f;
    uint64_t until = 0, stuck_since = 0, last = 0;
};
inline uint32_t parked_head(uintptr_t c, uint32_t action = 0x0f) { // 0 = no 0x0f queued, else the queue-head action id
    if (!reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x53f560)(c, action)) return 0;
    const uintptr_t internal = field<uintptr_t>(c, 0x100);
    const uintptr_t node = internal ? *reinterpret_cast<uintptr_t*>(internal) : 0;
    const uintptr_t record = node ? *reinterpret_cast<uintptr_t*>(node + 8) : 0;
    if (!record) return 0;
    return *reinterpret_cast<uint32_t*>(record) & 0xffffu;
}
inline void watch_start(Watch& w, uint32_t seq, uint32_t spell, uint32_t target, uint32_t ms, uint32_t action = 0x0f) {
    w = {};
    w.action = action;
    w.active = true;
    w.seq = seq;
    w.spell = spell;
    w.target = target;
    w.last = GetTickCount64();
    w.until = w.last + ms;
}
// true = it cleared a parked cast this frame (w.head = the head it saw).
inline bool watch_poll(Watch& w, bool paused) {
    if (!w.active) return false;
    const uint64_t t = GetTickCount64();
    if (paused) {
        w.until += t - w.last;
        w.last = t;
        w.stuck_since = 0;
        return false;
    } // K2 AI is frozen too
    w.last = t;
    __try {
        const uintptr_t srv = kja_cb_native::server();
        const uint32_t id = srv ? reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(srv) : OBJECT_INVALID;
        const uintptr_t c = id != OBJECT_INVALID ? kja_cb_native::creature(srv, id) : 0;
        if (!c) {
            w.active = false;
            return false;
        }
        const uint32_t head = parked_head(c, w.action);
        if (!head) {
            if (w.seen)
                w.active = false;
            else if (t > w.until)
                w.active = false;
            w.stuck_since = 0;
            return false;
        }
        w.seen = true;
        w.head = head;
        if (head != 0x1e && head != 0x01 && head != 0x11) {
            w.stuck_since = 0;
            if (t > w.until) w.active = false;
            return false;
        }
        if (!w.stuck_since) w.stuck_since = t;
        if (t - w.stuck_since >= (head == 0x11 ? 1500u : 500u)) {
            reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(0x541080)(c, 1);
            kja_los::disarm();
            w.active = false;
            return true;
        }
        if (t > w.until) w.active = false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        w.active = false;
        KJA_THROW_LOG("throw: watchdog fault seq=%u", w.seq);
    }
    return false;
}

// Set by the bridge every frame before tick; keyalt57_on = hold-the-throw-key mode (R).
inline bool keyalt57_on = false, keyalt57_held = false, keyalt57_alt = false, keyalt57_pad_alt = false;
inline unsigned keyalt57_hold_ms = 300;
struct Inputs {
    bool active, action, paused, scripted, player_valid, ja_owner, saber;
    uint32_t buttons;
    bool special_consumed = false;
};
struct Runtime {
    int mode = KJA_THROW_MODE_NATIVE;
    unsigned button = 1;
    float range_m = 14.f, cone_deg = 20.f;
    bool faulted = false, button_was = false;
    uint32_t refresh = 0;
    uint64_t last_tick = 0;
    float face_yaw = 0.f;
    bool hold_attack = false;
    uint64_t hold_since = 0;
    bool key_was = false, key_fired = false, key_cancel = false, hold_pad = false;
    uint64_t key_since = 0;
    uint32_t watch_seq = 0, blocker = OBJECT_INVALID, refuse_quiet = 0;
    uint64_t refuse_ms = 0;
    bool los_waived = false;
    Watch watch;
    uint32_t logged_flags = 0xffffffffu, logged_spell = 0xffffffffu;
    void (*on_result)(uint32_t, float, bool, const char*) = nullptr;
    kja_throw_state st{};
    kja_vec3 presentation_target{};
    uint64_t presentation_qpc = 0; // SABERVFX03 immutable successful-dispatch witness
};
inline Runtime rt;
inline bool original = true; // K2 owns body, item flight, trail, return and hits
// The JA pose yields to K2's native throw animation (and the body faces the target) while this is true.
inline bool yielding() {
    return rt.mode == KJA_THROW_MODE_NATIVE && !rt.faulted && rt.st.busy_ms > 0;
}

// Capability, re-read from the live player. Returns false on a native fault.
inline bool read_caps(bool saber, uint32_t& flags, uint32_t& spell) {
    flags = 0;
    spell = 0;
    __try {
        const uintptr_t srv = kja_cb_native::server();
        if (!srv) return true;
        const uint32_t id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(srv);
        if (id == OBJECT_INVALID) return true;
        const uintptr_t c = kja_cb_native::creature(srv, id);
        if (!c) return true;
        const uintptr_t stats = field<uintptr_t>(c, 0x1198);
        if (!stats) return true;
        const bool basic = stats_has_spell(stats, KJA_THROW_SPELL_BASIC, 0),
                   adv = stats_has_spell(stats, KJA_THROW_SPELL_ADVANCED, 0);
        if (basic || adv) flags |= KJA_THROW_KNOWN;
        if (adv) flags |= KJA_THROW_ADVANCED;
        // Advanced first (up to three targets), else basic; both rows cost the same base FP as installed.
        for (uint32_t s : {KJA_THROW_SPELL_ADVANCED, KJA_THROW_SPELL_BASIC}) {
            if (!(s == KJA_THROW_SPELL_ADVANCED ? adv : basic)) continue;
            if (!spell) spell = s;
            if (saber && stats_has_spell(stats, s, 1)) {
                spell = s;
                flags |= KJA_THROW_CASTABLE;
                break;
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        flags = 0;
        spell = 0;
        return false;
    }
}
// One native throw attempt. Returns 1 actions accepted, 0 refused (reason in why), -1 native fault.
inline int attempt(const kja_ja_block& j, const char*& why, Pick& target, Miss& miss, int& cls, uint32_t& ms) {
    why = "";
    cls = -1;
    ms = 0;
    target = {};
    target.id = OBJECT_INVALID;
    rt.blocker = OBJECT_INVALID;
    rt.los_waived = false;
    __try {
        const uintptr_t srv = kja_cb_native::server();
        if (!srv) {
            why = "no server";
            return 0;
        }
        const uint32_t id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(srv);
        const uintptr_t c = id != OBJECT_INVALID ? kja_cb_native::creature(srv, id) : 0;
        if (!c) {
            why = "no player";
            return 0;
        }
        const uintptr_t stats = field<uintptr_t>(c, 0x1198);
        if (!stats) {
            why = "no stats";
            return 0;
        }
        const uint32_t spell = rt.st.spell;
        if (!spell || !stats_has_spell(stats, spell, 0)) {
            why = "power not known";
            return 0;
        }
        cls = class_index(stats, spell);
        if (cls < 0) {
            why = "no class can pay the FP cost";
            return 0;
        }
        const kja_ja_block pick_view = kja_cam03_pick::view(j);
        if (!pick(srv, c, id, j.feet_k2, pick_view.cam_pos_k2, pick_view.cam_forward, rt.range_m, rt.cone_deg, target,
                  miss)) {
            why = "no hostile under the crosshair";
            return 0;
        }
        // K2's 0x11 range/LOS re-check (0x00585CC0 -> 0x0052BB60) would park the cast forever; ask it first.
        {
            const uintptr_t t = kja_cb_native::creature(srv, target.id);
            if (t && !kja_los::probe(c, id, t, target.id, rt.blocker, rt.los_waived)) {
                why = los_blocked;
                return 0;
            }
        }
        ms = window_ms(spell);
        rt.face_yaw = std::atan2(target.feet.y - j.feet_k2.y, target.feet.x - j.feet_k2.x);
        if (!add_cast(c, spell, cls, target.id)) {
            why = "native dispatch refused";
            return 0;
        }
        kja_los::arm(id, target.id, ms + 3500); // round route: case 9 adds 0x11 up to one 3 s round later
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        why = "native fault";
        return -1;
    }
}

// Refusals are logged with their reason, rate-limited (quiet = presses not logged).
inline void refused(const char* why, const Miss* m) {
    const uint64_t t = GetTickCount64();
    if (rt.refuse_ms && t - rt.refuse_ms < 400) {
        ++rt.refuse_quiet;
        return;
    }
    rt.refuse_ms = t;
    const uint32_t q = rt.refuse_quiet;
    rt.refuse_quiet = 0;
    if (why == los_blocked)
        KJA_THROW_LOG("throw: refused why=%s blocker=%08x quiet=%u", why, rt.blocker, q);
    else if (m && m->id != OBJECT_INVALID)
        KJA_THROW_LOG(
            "throw: refused why=%s hostiles=%d nearest=%08x d=%.2f dz=%+.2f aim=%.1f (%s; range %.1f cone %.0f eff %.1f) quiet=%u",
            why, m->hostiles, m->id, double(m->dist), double(m->dz), double(m->angle_deg), m->why, double(rt.range_m),
            double(rt.cone_deg), double(m->cone_deg), q);
    else if (m)
        KJA_THROW_LOG("throw: refused why=%s hostiles=%d (%s) quiet=%u", why, m->hostiles, m->why, q);
    else
        KJA_THROW_LOG("throw: refused why=%s quiet=%u", why, q);
}
// Every KjaFrame (game thread), before the K2 block is written.
inline void tick(kja_k2_block& out, const kja_ja_block* j, const Inputs& in, uint64_t now, uint64_t freq) {
    auto& st = rt.st;
    const uint64_t dt = rt.last_tick && now > rt.last_tick && freq ? (now - rt.last_tick) * 1000 / freq : 0;
    rt.last_tick = now;
    if (st.busy_ms) {
        if (!in.active || in.scripted) {
            st.busy_ms = 0;
            rt.watch_seq = 0;
            rt.watch.active = false;
            kja_los::disarm();
            KJA_THROW_LOG("throw: native window cancelled (kja inactive or K2 scene)");
        } else if (!in.paused) {
            st.busy_ms = dt >= st.busy_ms ? 0 : uint32_t(st.busy_ms - dt);
            if (!st.busy_ms) KJA_THROW_LOG("throw: native window over; JA pose resumes");
        }
    }
    if (!in.active || in.scripted)
        rt.watch.active = false;
    else if (watch_poll(rt.watch, in.paused)) {
        st.busy_ms = 0;
        rt.watch_seq = 0;
        KJA_THROW_LOG(
            "throw: refused why=native cast never started seq=%u head=0x%X (0x11 range/LOS re-check, 0x1e wait, 0x01 move); player actions cleared",
            rt.watch.seq, rt.watch.head);
    }
    st.tag = KJA_THROW_TAG;
    st.mode = uint32_t(rt.mode);
    if (rt.mode == KJA_THROW_MODE_UNGATED) {
        st.flags = KJA_THROW_UNGATED;
        st.busy_ms = 0;
        kja_put_throw(&out, &st);
        return;
    }
    if (!rt.faulted && (rt.refresh++ % 6 == 0 || !in.player_valid)) {
        uint32_t flags = 0, spell = 0;
        if (in.player_valid && !read_caps(in.saber, flags, spell)) {
            rt.faulted = true;
            KJA_THROW_LOG("throw: native fault reading powers; saber throw denied for this session");
        }
        st.flags = (st.flags & KJA_THROW_BUSY) | flags;
        st.spell = spell;
    }
    if (rt.faulted) {
        st.flags = 0;
        st.spell = 0;
        st.busy_ms = 0;
    }
    if (rt.mode == KJA_THROW_MODE_NATIVE && !rt.faulted) st.flags |= KJA_THROW_NATIVE;
    // The throw is decided on RELEASE: a right-click tap (released within 350 ms, attack never down during the hold)
    // throws; attack pressed at any time during the hold makes it a JKA special and never a throw; a longer hold
    // released alone does nothing.
    const bool pressed = ((in.buttons >> rt.button) & 1u) != 0, down = pressed && !rt.button_was,
               up = !pressed && rt.button_was;
    rt.button_was = pressed;
    if (down) {
        rt.hold_attack = (in.buttons & 1u) != 0;
        rt.hold_since = now;
    } else if (pressed && (in.buttons & 1u))
        rt.hold_attack = true;
    const uint64_t held_ms = up && freq && now > rt.hold_since ? (now - rt.hold_since) * 1000 / freq : 0;
    // In KEYALT57 mode the throw is the R key HELD for keyalt57_hold_ms (fires when the time is reached, once per
    // press); LMB or Left Alt during the hold cancels it; a shorter press does nothing; a keyboard (Left Alt) alt tap
    // no longer throws. Only counted in Live Combat Action mode. A controller keeps its alt-tap throw (RB tap; the hold
    // above is decided per press: pad alt during it).
    if (down)
        rt.hold_pad = keyalt57_pad_alt;
    else if (pressed && keyalt57_pad_alt)
        rt.hold_pad = true;
    const bool kp = keyalt57_on && keyalt57_held && in.active && in.action && !in.paused, kdown = kp && !rt.key_was;
    rt.key_was = kp;
    if (kdown) {
        rt.key_since = now;
        rt.key_fired = false;
        rt.key_cancel = (in.buttons & 1u) != 0 || keyalt57_alt;
    } else if (kp && !rt.key_fired && !rt.key_cancel && ((in.buttons & 1u) || keyalt57_alt)) {
        rt.key_cancel = true;
        KJA_THROW_LOG("KEYALT57 throw hold cancelled (attack or Alt pressed during the hold)");
    }
    const uint64_t key_ms = kp && freq && now > rt.key_since ? (now - rt.key_since) * 1000 / freq : 0;
    const bool tap_edge =
        up && !rt.hold_attack && held_ms <= 350 && !in.special_consumed; // Never throw after a close refusal
    const bool key_edge = kp && !rt.key_fired && !rt.key_cancel && key_ms >= keyalt57_hold_ms;
    const bool edge = keyalt57_on ? (key_edge || (tap_edge && rt.hold_pad)) : tap_edge;
    if (key_edge) {
        rt.key_fired = true;
        KJA_THROW_LOG("KEYALT57 throw hold %u ms", unsigned(key_ms));
    }
    if ((!keyalt57_on || rt.hold_pad) && up && rt.mode == KJA_THROW_MODE_NATIVE && !rt.faulted && rt.hold_attack)
        refused("attack pressed during the hold (attack+alt is a JKA special)", nullptr);
    else if (edge && rt.mode == KJA_THROW_MODE_NATIVE && !rt.faulted) { // attack+alt is a JKA kata, never a throw
        const char* why = nullptr;
        if (st.busy_ms)
            why = "a native throw is still playing";
        else if (!in.active || !in.action || in.paused || in.scripted || !in.ja_owner)
            why = "not in Action mode";
        else if (!j || !(j->flags & KJA_JA_INPUT_LIVE) || (j->flags & (KJA_JA_DEAD | KJA_JA_PAUSED | KJA_JA_FOLLOWING)))
            why = "JA not live";
        // JA's SABER_LIT is never set for a non-saber weapon, so the equipped-saber check (VALID-gated by the bridge)
        // comes first. Log text only.
        else if (!in.saber)
            why = "no lightsaber equipped (alt-attack belongs to the equipped weapon)";
        else if (!(j->flags & KJA_JA_SABER_LIT))
            why = "weapon holstered (key 1 draws it)";
        else if (!(st.flags & KJA_THROW_KNOWN))
            why = "Lightsaber Throw (spells.2da 49/4) not known";
        else if (!(st.flags & KJA_THROW_CASTABLE))
            why = "not enough Force points or no lightsaber equipped";
        if (why) {
            st.result = 0;
            refused(why, nullptr);
            if (rt.on_result) rt.on_result(OBJECT_INVALID, -1, false, why);
        } else {
            Pick target{};
            Miss miss{};
            int cls = -1;
            uint32_t ms = 0;
            const int r = attempt(*j, why, target, miss, cls, ms);
            st.result = r;
            if (r < 0) {
                if (rt.on_result) rt.on_result(OBJECT_INVALID, -1, false, "native_fault");
                rt.faulted = true;
                st.flags = 0;
                KJA_THROW_LOG("throw: native fault in the cast path; saber throw denied for this session");
            } else if (r == 0) {
                refused(why, &miss);
                if (rt.on_result) rt.on_result(target.id, target.dist, false, why);
            } else {
                ++st.sequence;
                st.target = target.id;
                st.busy_ms = ms;
                rt.watch_seq = st.sequence;
                rt.presentation_target = target.feet;
                rt.presentation_qpc = now; // no gameplay or queue change
                if (rt.on_result) rt.on_result(target.id, target.dist, true, "native_cast_accepted");
                watch_start(rt.watch, st.sequence, st.spell, target.id, ms + 3500); // same deadline as the kja_los arm
                KJA_THROW_LOG(
                    "throw: native Lightsaber Throw row %u class %d -> target %08x dist %.2f m dz %+.2f m aim %.1f deg los=%s; accepted round_queue via 0x00565310 final=0 (case 9 re-enters final=1), window %u ms",
                    st.spell, cls, target.id, double(target.dist), double(target.dz), double(target.angle_deg),
                    rt.los_waived ? "waived(platform)" : "clear", ms);
            }
        }
    }
    if (st.busy_ms)
        st.flags |= KJA_THROW_BUSY;
    else
        st.flags &= ~KJA_THROW_BUSY;
    if ((st.flags & ~KJA_THROW_BUSY) != rt.logged_flags || st.spell != rt.logged_spell) {
        rt.logged_flags = st.flags & ~KJA_THROW_BUSY;
        rt.logged_spell = st.spell;
        KJA_THROW_LOG("throw: caps known=%d advanced=%d castable=%d spell=%u native=%d mode=%d faulted=%d",
                      (st.flags & KJA_THROW_KNOWN) != 0, (st.flags & KJA_THROW_ADVANCED) != 0,
                      (st.flags & KJA_THROW_CASTABLE) != 0, st.spell, (st.flags & KJA_THROW_NATIVE) != 0, rt.mode,
                      rt.faulted);
    }
    kja_put_throw(&out, &st);
}
}
