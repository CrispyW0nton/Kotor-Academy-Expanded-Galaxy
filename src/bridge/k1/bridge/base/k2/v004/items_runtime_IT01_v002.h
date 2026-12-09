#pragma once
#include <cstdio>
#include "items_native_IT01_v002.h"
#include "items_animation_IT02_v001.h"
#include "shield_native_SHIELD01_v002.h"
#include "vfx_native_VFX01_v003.h" // One kja_vfx_native per TU
#include "hk47kit01_policy_v001.h"
#include "../../protocol/kja_enemy_devices_ENEMYAI08_v001.h"
namespace kja_item_runtime {
using Handler = int(__thiscall*)(uintptr_t, uintptr_t);
inline Handler original = nullptr;
// 0057B4C0 ret 1Ch: selection enters before combat-round queue construction.
using Select = int(__thiscall*)(uintptr_t, uint32_t, uint8_t, uint8_t, uint32_t, const kja_vec3*, uint32_t, uint32_t);
inline Select original_select = nullptr;
inline bool enabled = false, native = false, faulted = false, active = false, peer = false;
inline DWORD thread = 0;
inline uint32_t actor = 0, area = 0, serial = 0, accepted_count = 0, effects = 0, cancelled = 0, faults = 0;
inline uint64_t clock_ms = 0, start_ms = 0;
inline kja_items::Pending pending;
inline kja_item_native::Use inflight{};
inline bool (*droidparts53_grenade)(const kja_item_native::Use&, kja_vec3) = nullptr;
// Protect native eligibility and immediate Event 8 from synchronous reentry.
inline kja_shield::ImmediateGate immediate_gate;
inline uintptr_t immediate_actor = 0;

// Preserve native queue/effect/cost ownership for recognized Self items.
inline bool animate_self = true, animation_scope = false, animation_start_allowed = false;
// Targeted player grenades use the existing native queue/authority lease. No IT01 charge consumption or JA projectile
// is generated for this route.
inline bool animate_target_grenade = false;
// A rocket/dart that is not K2-native queued is left to vanilla, never IT01 forward. Counted + logged on spell change.
inline uint32_t bh13m_guarded = 0, bh13m_guard_spell = 0, bh13m_native = 0, bh13m_native_spell = 0;
inline bool queued_native_item(const kja_item_native::Use& use) {
    if (kja_mdbh13s1::custom(use.spell)) return true; // Never forward a custom tool through position-only Event 8.
    return (animate_self && use.kind == kja_items::Self) || (animate_target_grenade && use.kind == kja_items::Grenade &&
                                                             use.target != KJA_ITEM_NONE && use.target != use.actor);
}
// (QUICKITEM355 port): a FRESH quick-slot self item is used at once while JA keeps the player.
inline bool quick_live = true, quick_live_trace = false;
inline bool (*quick_live_context)() = nullptr;
inline void (*quick_live_present)(const kja_item_native::Use&) = nullptr;
inline bool authorized(uintptr_t c);
// Every self-use item row (medpacs, stims, antidotes, shields); bounty-hunter custom rows keep their own route.
inline bool quick_self(const kja_item_native::Use& use) {
    if (use.kind != kja_items::Self || kja_mdbh13s1::custom(use.spell)) return false;
    const auto row = kja_item_native::row(use.spell);
    return row ? true : false;
}
inline bool direct_live_self(uintptr_t c, const kja_item_native::Use& use, bool fresh) {
    return quick_live && fresh && quick_live_context && quick_self(use) && authorized(c) && quick_live_context();
}
inline bool (*animation_boundary)(uintptr_t creature) = nullptr;
inline uint32_t (*animation_epoch_source)() = nullptr;
inline void (*animation_log)(const char*, ...) = nullptr;
inline kja_item_animation::Lease animation;
inline uint32_t animation_actor = 0, animation_area = 0, animation_epoch = 0;
inline uintptr_t animation_creature = 0;
inline uint64_t animation_clock = 0;
inline bool animation_context(uintptr_t c) {
    return (animate_self || animate_target_grenade) && animation_scope && enabled && native && !faulted &&
           GetCurrentThreadId() == thread && GetTickCount64() - animation_clock <= KJA_STALE_MS && c &&
           c == animation_creature && animation_epoch_source && animation_epoch_source() == animation_epoch &&
           kja_item_native::field<uint32_t>(c, 4) == animation_actor &&
           kja_item_native::field<uint32_t>(c, 0x90) == animation_area;
}
inline kja_item_animation::Snapshot animation_snapshot(uintptr_t c, uintptr_t action) {
    kja_item_animation::Snapshot s{};
    if (!c || !action || !animation_epoch_source) return s;
    s.actor = kja_item_native::field<uint32_t>(c, 4);
    s.area = kja_item_native::field<uint32_t>(c, 0x90);
    s.epoch = animation_epoch_source();
    s.creature = c;
    s.action = action;
    s.opcode = kja_item_native::field<uint32_t>(action, 0);
    s.group = kja_item_native::field<uint16_t>(action, 0x6c);
    s.count = kja_item_native::field<uint16_t>(action, 0x6e);
    if (!s.valid()) return s;
    for (unsigned i = 0; i < 7; ++i) {
        s.types[i] = kja_item_native::field<uint32_t>(action, 4 + i * 4);
        s.values[i] = kja_item_native::field<uint32_t>(action, 0x38 + i * 4);
    }
    if (s.count >= 9) {
        s.clock[0] = kja_item_native::field<uint32_t>(action, 0x54);
        s.clock[1] = kja_item_native::field<uint32_t>(action, 0x58);
    }
    if (s.count == 12) {
        s.started = kja_item_native::field<uint32_t>(action, 0x5c);
        s.animation = kja_item_native::field<uint16_t>(action, 0x60);
        s.deadline = kja_item_native::field<uint32_t>(action, 0x64);
    }
    return s;
}
inline bool animation_candidate(uintptr_t c, const kja_item_animation::Snapshot& s) {
    if (!s.valid()) return false;
    kja_item_native::Use use{};
    return kja_item_native::read_v002(c, s.values[0], s.values[1], s.values[3], use) && queued_native_item(use) &&
           !direct_live_self(c, use, s.count == 7); // + launcher rows;
}
inline void animation_revoke(const char* reason) {
    if (animation.live() && animation_log)
        animation_log("ITEMANIM02 revoke actor=%08x area=%08x epoch=%u action=%p reason=%s count=%u started=%u",
                      animation.key.actor, animation.key.area, animation.key.epoch,
                      reinterpret_cast<void*>(animation.key.action), reason, unsigned(animation.key.count),
                      animation.key.started);
    animation.clear();
}
inline bool animation_poll(bool managed, bool start_allowed, uint32_t current_actor) {
    if (animation.dispatching) return animation.live(); // never replace a running call's identity
    animation_scope = false;
    animation_start_allowed = start_allowed;
    animation_clock = GetTickCount64();
    if (!(animate_self || animate_target_grenade) || !enabled || !native || faulted || GetCurrentThreadId() != thread ||
        !managed || !animation_epoch_source) {
        animation_revoke("disabled");
        return false;
    }
    bool keep = false;
    animation.dispatching = true; // CanUse qualification is itself a native call-out
    __try {
        __try {
            const uint32_t epoch = animation_epoch_source();
            if (animation.live() && animation.key.epoch != epoch) animation_revoke("epoch");
            // An unavailable observation is not proof that a retained action was cancelled. Keep native ownership but
            // do not authorize dispatch.
            auto srv = kja_item_native::server();
            auto c = srv ? kja_item_native::resolve(srv, current_actor) : 0;
            if (!c) {
                keep = animation.live();
            } else {
                animation_actor = current_actor;
                animation_area = kja_item_native::field<uint32_t>(c, 0x90);
                animation_creature = c;
                animation_epoch = epoch;
                animation_scope = true;
                const auto list = kja_item_native::field<uintptr_t>(c, 0x100);
                const auto node = list ? kja_item_native::field<uintptr_t>(list, 0) : 0;
                const auto action = node ? kja_item_native::field<uintptr_t>(node, 8) : 0;
                const auto s = animation_snapshot(c, action);
                const bool existing = animation.matches(s);
                if (animation.live() && !existing) animation_revoke("head_signature");
                keep = animation.observe(s, existing || (start_allowed && animation_candidate(c, s)));
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            animation_scope = false;
            keep = animation.live();
            ++faults;
        }
    } __finally {
        animation.dispatching = false;
    }
    return keep;
}
// 1 delegates unchanged to IT01/vanilla. 1/4 remain native queue return codes.
inline int animation_dispatch(uintptr_t c, uintptr_t action) {
    if (!(animate_self || animate_target_grenade) || !enabled || !native || faulted || GetCurrentThreadId() != thread)
        return -1;
    if (animation.dispatching) return c == animation_creature ? 1 : -1;
    int result = -1;
    bool entered_native = false, returned_native = false;
    animation.dispatching = true; // before every qualification/boundary/native call-out
    __try {
        bool eligible = false;
        kja_item_animation::Snapshot before{};
        __try {
            if (animation_context(c)) {
                before = animation_snapshot(c, action);
                const bool existing = animation.matches(before);
                eligible =
                    animation.observe(before, existing || (animation_start_allowed && animation_candidate(c, before)));
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            animation_scope = false;
            ++faults;
        }
        if (eligible) {
            result = 1;
            bool granted = false;
            __try {
                granted = !kja_item_native::paused() && animation_boundary && animation_boundary(c);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                animation_scope = false;
                ++faults;
            }
            if (granted) {
                // Revalidate the current native argument after the boundary's call-outs. Never dereference the retained
                // comparison token.
                bool same = false;
                __try {
                    same = animation_context(c) && animation.matches(animation_snapshot(c, action));
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                    animation_scope = false;
                    ++faults;
                }
                if (same) {
                    const bool first_native = animation.native_steps++ == 0;
                    const auto shield_before =
                        kja_shield_native::sample_argument(c, before.values[0], before.values[1], before.values[3]);
                    if (first_native)
                        kja_shield_native::emit("entered", "native_queued", animation.starts, shield_before, -1);
                    entered_native = true;
                    result = original(c, action);
                    returned_native = true;
                    if (animation_log && animate_target_grenade && before.values[3] != KJA_ITEM_NONE &&
                        before.values[3] != before.actor && (first_native || (result != 1 && result != 4)))
                        animation_log(
                            "GRENADE03 native_step actor=%08x item=%08x target=%08x result=%d first=%d authority=K2",
                            before.actor, before.values[0], before.values[3], result, int(first_native));
                    if (first_native || (result != 1 && result != 4))
                        kja_shield_native::finish("native_queued", animation.starts, shield_before, result);
                    kja_item_animation::Snapshot after{};
                    if (result == 1 || result == 4) {
                        __try {
                            after = animation_snapshot(c, action);
                        } __except (EXCEPTION_EXECUTE_HANDLER) {
                            animation_scope = false;
                            ++faults;
                        }
                    }
                    const bool after_valid = after.valid();
                    if (animation_log && (first_native || (after_valid && (before.count != after.count ||
                                                                           before.started != after.started))))
                        animation_log(
                            "ITEMANIM02 step actor=%08x area=%08x epoch=%u action=%p result=%d first=%d count=%u->%u after_valid=%d started=%u anim=%u deadline=%u",
                            before.actor, before.area, before.epoch, reinterpret_cast<void*>(before.action), result,
                            int(first_native), unsigned(before.count), unsigned(after.count), int(after_valid),
                            after.started, unsigned(after.animation), after.deadline);
                    if ((result == 1 || result == 4) && !kja_item_animation::Lease::advances(before, after))
                        animation_revoke("native_progress");
                    else
                        animation.returned(before, after, result);
                    if (result != 1 && result != 4 && animation_log)
                        animation_log("ITEMANIM02 end actor=%08x area=%08x epoch=%u action=%p result=%d completed=%llu",
                                      before.actor, before.area, before.epoch, reinterpret_cast<void*>(before.action),
                                      result, animation.completions);
                } else
                    animation_revoke("boundary_changed");
            }
        }
    } __finally {
        if (entered_native && !returned_native) animation.clear(); // propagate original native fault, never retry here
        animation.dispatching = false;
    }
    return result;
}

inline uint32_t visual_id = 0;
inline uint64_t visual_clock = 0;
inline kja_vec3 visual_position{};
inline kja_g13n::Tumble tumble; // Tumble of the visible K2 grenade model
// JA simulates the grenade 20 times a second. The model used to be put on each raw sample (jumps of about 1 m). It now
// glides from sample to sample, one sample behind, and a bounce is heard. [kja] grenfly53, grenfly53_sound.
inline bool grenfly53_on = true, grenfly53_sound_on = true;
inline char grenfly53_sound[17] = "kfp1_click";
inline unsigned grenfly53_reports = 0;
struct Grenfly53 {
    kja_vec3 from{}, to{}, shown{}, vel{};
    double t_to = 0, t0 = 0, interval = .05, last_bounce = 0, drawn_at = 0;
    float path = 0;
    uint32_t token = 0;
    unsigned samples = 0, bounces = 0, sounds = 0;
    bool have = false, vel_ok = false;
    void reset() { *this = Grenfly53{}; }
};
inline Grenfly53 grenfly53;
inline double grenfly53_now() {
    static double hz = 0;
    LARGE_INTEGER c;
    if (hz == 0) {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        hz = double(f.QuadPart);
    }
    QueryPerformanceCounter(&c);
    return double(c.QuadPart) / hz;
}
// p = the newest JA sample. Returns where the model is shown now. Bounced / hit_speed (m/s) report a bounce seen in the
// samples.
inline kja_vec3 grenfly53_step(const kja_vec3& p, double now, bool& bounced, float& hit_speed) {
    auto& g = grenfly53;
    bounced = false;
    hit_speed = 0;
    if (!g.have) {
        g.have = true;
        g.from = g.to = g.shown = p;
        g.t_to = g.t0 = g.drawn_at = now;
        return p;
    }
    const float dx = p.x - g.to.x, dy = p.y - g.to.y, dz = p.z - g.to.z;
    if (dx * dx + dy * dy + dz * dz > 1e-9f) { // a new sample
        const double dt = now - g.t_to;
        const double steps =
            std::clamp(std::floor(dt / .05 + .5), 1., 4.); // JA steps in this sample (a slow K2 frame can skip one)
        g.interval = std::clamp(g.interval * .7 + std::clamp(dt, .02, .2) * .3, .03, .12);
        const float k = float(1. / (steps * .05));
        const kja_vec3 v{dx * k, dy * k, dz * k};
        if (g.vel_ok) {
            const float h0 = std::hypot(g.vel.x, g.vel.y), h1 = std::hypot(v.x, v.y);
            const bool floor_hit = g.vel.z < -1.f && v.z > .25f * g.vel.z; // gravity only speeds the fall up
            const bool wall_hit = h0 > 2.f && ((g.vel.x * v.x + g.vel.y * v.y) < .5f * h0 * h1 || h1 < .35f * h0);
            if ((floor_hit || wall_hit) && now - g.last_bounce > .12) {
                bounced = true;
                hit_speed = std::sqrt(h0 * h0 + g.vel.z * g.vel.z);
                g.last_bounce = now;
                ++g.bounces;
            }
        }
        g.path += std::sqrt(dx * dx + dy * dy + dz * dz);
        g.vel = v;
        g.vel_ok = true;
        g.from = g.shown;
        g.to = p;
        g.t_to = now;
        ++g.samples;
    }
    const float f = float(std::clamp((now - g.t_to) / g.interval, 0., 1.));
    g.shown = {g.from.x + (g.to.x - g.from.x) * f, g.from.y + (g.to.y - g.from.y) * f,
               g.from.z + (g.to.z - g.from.z) * f};
    return g.shown;
}
inline void grenfly53_report(const char* why) {
    auto& g = grenfly53;
    if (!g.have) return;
    if (animation_log && grenfly53_reports < 40) {
        ++grenfly53_reports;
        animation_log(
            "GRENFLY53 flight token=%u end=%s smooth=%d samples=%u step_ms=%.0f bounces=%u sounds=%u path_m=%.1f flight_ms=%.0f",
            g.token, why, int(grenfly53_on), g.samples, g.interval * 1000., g.bounces, g.sounds, double(g.path),
            (grenfly53_now() - g.t0) * 1000.);
    }
    g.reset();
}
inline void end_visual(bool same_area) {
    // Native timed-projectile lifetime is 250ms. Do not touch an ID after it may have expired/recycled, or after
    // unload. Re-resolve on every operation.
    if (visual_id && same_area && GetTickCount64() - visual_clock < 200) kja_vfx_native::destroy(visual_id);
    visual_id = 0;
}
inline void draw_grenade(const kja_items::Response& response) {
    if (!native || !pending.waiting || kja_items::kind(pending.request) != kja_items::Grenade ||
        !kja_items::matches(pending.request, response) || kja_items::phase(response) != kja_items::Thrown)
        return;
    if (clock_ms - visual_clock >= 200) visual_id = 0;
    // Glide between the samples; the tumble gets the real frame time instead of the 16 ms tick clock.
    const double fly_now = grenfly53_now();
    bool bounced = false;
    float hit_speed = 0;
    if (grenfly53.have && grenfly53.token != pending.request.token) grenfly53_report("replaced");
    if (!grenfly53.have) grenfly53.token = pending.request.token;
    const double fly_last = grenfly53.have ? grenfly53.drawn_at : fly_now;
    auto p = grenfly53_step(response.position, fly_now, bounced, hit_speed);
    grenfly53.drawn_at = fly_now;
    if (!grenfly53_on) p = response.position; // off: the raw sample, as before
    if (bounced && grenfly53_sound_on && hit_speed > 1.f) {
        const float gain = std::clamp(hit_speed / 9.f, .3f, 1.f);
        if (kja_vfx_native::sound_gain(grenfly53_sound, response.position, 15, gain) ||
            kja_vfx_native::sound_gain("k18_click", response.position, 15, gain))
            ++grenfly53.sounds;
    }
    const uint64_t fly_dt =
        grenfly53_on ? uint64_t(std::clamp((fly_now - fly_last) * 1000. + .5, 0., 100.)) : clock_ms - visual_clock;
    kja_vec3 velocity{p.x - visual_position.x, p.y - visual_position.y, p.z - visual_position.z};
    if (!visual_id) {
        auto row = kja_item_native::row(inflight.spell);
        char model[17]{};
        // spells.2da loaded ProjModel ResRef16 +104, proved by 00829850.
        if (row) {
            memcpy(model, reinterpret_cast<void*>(row + 0x104), 16);
            visual_id = kja_vfx_native::make(model, p, velocity);
            tumble.reset();
        }
    } else if (auto native_projectile = kja_vfx_native::projectile(visual_id)) {
        kja_vfx_native::position(native_projectile, p);
        kja_vfx_native::direction(native_projectile, tumble.step(velocity, fly_dt)); // Tumble; Frame time
        kja_vfx_native::at<uint32_t>(native_projectile, 0x120) = 250;
    } else
        visual_id = 0;
    visual_clock = clock_ms;
    visual_position = p;
}
// 1 means call vanilla; 1 retain action (busy); 2 action completed.
inline bool authorized(uintptr_t c) {
    if (!enabled || !native || faulted || !active || !peer || GetCurrentThreadId() != thread ||
        GetTickCount64() - clock_ms > KJA_STALE_MS)
        return false;
    return !kja_item_native::paused() && kja_item_native::field<uint32_t>(c, 4) == actor &&
           kja_item_native::field<uint32_t>(c, 0x90) == area;
}
// Same exact-EXE getters used by IT01 and TESTKIT01. A read failure is diagnostic only.
struct QuickObservation {
    int hp = -1, stack = -1, charges = -1, uses = -1;
};
inline QuickObservation quick_observe(const kja_item_native::Use& use) {
    QuickObservation o{};
    __try {
        using namespace kja_item_native;
        const auto s = server();
        if (const auto c = s ? resolve(s, use.actor) : 0) {
            if (field<uint32_t>(c, 0x90) == use.area) {
                const auto hp = field<uintptr_t>(field<uintptr_t>(c, 0), 0x9c);
                o.hp = reinterpret_cast<int16_t(__thiscall*)(uintptr_t, int)>(hp)(c, 0);
            }
        }
        if (s) {
            const auto item = resolve(s, use.item, true);
            // A missing object may have retired or become unreadable; it is not a proven zero stack.
            if (item && field<uint32_t>(item, 0x14) == use.item) {
                o.stack = int(field<uint32_t>(item, 0x2cc) & 0xffffu);
                o.charges = field<int32_t>(item, 0x298);
                if (use.property <= 255)
                    o.uses = int(reinterpret_cast<uint16_t(__thiscall*)(uintptr_t, uint8_t)>(0x603b50)(
                        item, uint8_t(use.property)));
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return o;
}
inline int route_use_unguarded(uintptr_t c, uint32_t item, uint32_t property, uint32_t target, bool fresh_action) {
    if (!authorized(c)) return -1;
    kja_item_native::Use use{};
    if (!kja_item_native::read_v002(c, item, property, target, use)) return -1; // + launcher rows
    const bool quick = direct_live_self(c, use, fresh_action);
    // A stepped native action owns its effect and charge through completion.
    if (quick_live && !fresh_action && quick_self(use)) return -1;
    if (!quick && queued_native_item(use)) { // Self + GRENADE03 targeted grenade: native throw/effect/charge authority
        if (kja_item_native::launcher_rows && kja_bh13m::launcher_spell(use.spell)) {
            ++bh13m_native; // G or a K2 quick slot
            if (animation_log && bh13m_native_spell != use.spell) {
                bh13m_native_spell = use.spell;
                animation_log(
                    "BH13M native_queue spell=%u item=%08x target=%08x owner=K2 (launcher rocket/dart; logged on spell change)",
                    use.spell, use.item, use.target);
            }
        }
        return -1;
    }
    if (kja_item_native::launcher_rows && kja_bh13m::launcher_spell(use.spell)) {
        ++bh13m_guarded; // BH13M guard (== kja_bh13m::route bh13m_guard)
        if (animation_log && bh13m_guard_spell != use.spell) {
            bh13m_guard_spell = use.spell;
            animation_log(
                "BH13M it01_guard spell=%u target=%08x route=vanilla animate_target_grenade=%d (never a position-only Event 8 for a rocket/dart)",
                use.spell, use.target, int(animate_target_grenade));
        }
        return -1;
    }
    if (use.kind == kja_items::Grenade && pending.waiting) return 1;
    // Own the transaction before any native call (scripts can re-enter).
    ++accepted_count;
    if (use.kind == kja_items::Self) {
        auto location = kja_item_native::field<kja_vec3>(c, 0x94);
        // Same native impact/charge ordering as the inventory instant-use path.
        const auto before = quick && quick_live_trace ? quick_observe(use) : QuickObservation{};
        const bool dispatched = kja_item_native::impact(use, location);
        const auto event_observation = kja_shield_native::sample(use.actor, item, property, target);
        kja_shield_native::emit(dispatched ? "event8_returned" : "event8_not_dispatched", "immediate_event8",
                                accepted_count, event_observation, dispatched ? 1 : 0);
        if (dispatched) {
            ++effects;
            kja_item_native::consume(use);
        }
        if (quick) {
            if (dispatched && quick_live_present) quick_live_present(use);
            if (quick_live_trace && animation_log) {
                const auto after = quick_observe(use);
                animation_log(
                    "QUICKITEM355 dispatch_return txn=%u actor=%08x area=%08x item=%08x property=%u spell=%u requested_target=%08x event_target=%08x event8_returned=%d consume_attempts=%d hp=%d->%d stack=%d->%d charges=%d->%d uses=%d->%d effect=unproven terminal=dispatch_only",
                    accepted_count, use.actor, use.area, use.item, use.property, use.spell, use.target, use.actor,
                    int(dispatched), int(dispatched), before.hp, after.hp, before.stack, after.stack, before.charges,
                    after.charges, before.uses, after.uses);
            }
            // A false return from impact precedes the native Event 8 call. Only that case can fall back without
            // replaying an effect or cost.
            return dispatched ? 2 : -1;
        }
        if (!pending.waiting) {
            serial = kja_items::next(serial);
            pending.begin(serial, use.item, use.spell, kja_items::Self, actor, area);
            start_ms = GetTickCount64();
        }
    } else {
        serial = kja_items::next(serial);
        inflight = use;
        pending.begin(serial, use.item, use.spell, kja_items::Grenade, actor, area);
        start_ms = GetTickCount64();
        // Native charge cost is committed once at accepted throw. A cancelled throw is not refunded; never synthesize
        // inventory edits on a timeout.
        kja_item_native::consume(use);
    }
    return 2;
}
inline int route_use(uintptr_t c, uint32_t item, uint32_t property, uint32_t target, bool fresh_action = true) {
    if (!authorized(c)) return -1;
    if (!immediate_gate.enter()) return 1;
    immediate_actor = c;
    int result = -1;
    __try {
        result = route_use_unguarded(c, item, property, target, fresh_action);
    } __finally {
        immediate_actor = 0;
        immediate_gate.leave();
    }
    return result;
}
inline int route(uintptr_t c, uintptr_t action) {
    if (!authorized(c)) return -1;
    // Already queued before Action mode/resume: retain the same route and costs.
    if (kja_item_native::field<uint32_t>(action, 0) != 0x2e || kja_item_native::field<uint16_t>(action, 0x6e) < 7)
        return -1;
    return route_use(c, kja_item_native::field<uint32_t>(action, 0x38), kja_item_native::field<uint32_t>(action, 0x3c),
                     kja_item_native::field<uint32_t>(action, 0x44),
                     kja_item_native::field<uint16_t>(action, 0x6e) == 7); // 7 = fresh action
}
// The predicate is null unless [kja] npc_takeover=1. Dispatch -> 3: RunActions deletes the node on anything but 1/4 (C,
// RunActions tail decompiled_0004.c ~12817-12840); select -> 0: the AI callers ignore the result (C,
// decompiled_0003.c:51739-51821).
inline bool (*npc_owned)(uintptr_t creature) = nullptr;
// All hostile hand grenades enter the shared JA coordinator. This predicate also covers native actors outside the
// frozen seven-slot JA pool.
inline bool (*npc_grenade_refused)(uintptr_t creature, uint32_t item) = nullptr;
inline uint32_t npc_refused = 0;
// DROIDFX50 uses the existing IT01 Event 8 and charge path for equipped native shields.
inline int (*droidfx50_seat)(uintptr_t) = nullptr;
inline bool (*droidfx50_shield_up)(uint32_t) = nullptr;
inline bool droidfx50_fault = false;
inline uint32_t droidfx50_commits = 0;
inline bool droidfx50_shield(uintptr_t c, uint32_t item, uint32_t property, uint32_t target) {
    if (!c || !item || item == KJA_ITEM_NONE || property > 255 || target != kja_item_native::field<uint32_t>(c, 4))
        return false;
    const auto server = kja_item_native::server();
    const auto it = server ? kja_item_native::resolve(server, item, true) : 0;
    const auto inv = kja_item_native::field<uintptr_t>(c, 0x1150);
    if (!it || !inv) return false;
    const auto prop = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x604260)(it, int(property));
    if (!prop || kja_item_native::field<uint16_t>(prop, 0) != 10 ||
        kja_e08::family(kja_item_native::field<uint16_t>(prop, 2)) != kja_e08::Shield)
        return false;
    const auto row = kja_item_native::row(kja_item_native::field<uint16_t>(prop, 2));
    if (!row || !kja_item_native::script_is(row, "k_sup_bands")) return false;
    using Slot = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
    const auto get = reinterpret_cast<Slot>(0x6d0620);
    for (unsigned s = 0; s < 20; ++s)
        if (get(inv, 1u << s) == it) return true;
    return false;
}
inline bool droidfx50_queued(uintptr_t c, uintptr_t action) {
    if (droidfx50_fault || !action || !droidfx50_seat) return false;
    __try {
        return droidfx50_seat(c) >= 0 && kja_item_native::field<uint32_t>(action, 0) == 0x2e &&
               kja_item_native::field<uint16_t>(action, 0x6e) >= 7 &&
               droidfx50_shield(c, kja_item_native::field<uint32_t>(action, 0x38),
                                kja_item_native::field<uint32_t>(action, 0x3c),
                                kja_item_native::field<uint32_t>(action, 0x44));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        droidfx50_fault = true;
        return false;
    }
}
inline bool droidfx50_pending(uintptr_t c) {
    if (droidfx50_fault || !droidfx50_seat) return false;
    __try {
        using Find = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
        return droidfx50_queued(c, reinterpret_cast<Find>(0x53f560)(c, 0x2e));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        droidfx50_fault = true;
        return false;
    }
}
// 1 leaves selection to the old hooks, 0 consumes a recognized refusal, 1 commits.
inline int droidfx50_apply(uintptr_t c, uint32_t item, uint32_t property, uint32_t target) {
    if (droidfx50_fault || !droidfx50_seat) return -1;
    bool claimed = false;
    __try {
        const int seat = droidfx50_seat(c);
        if (seat < 0 || !droidfx50_shield(c, item, property, target)) return -1;
        claimed = true;
        if (!immediate_gate.enter()) return 0;
        immediate_actor = c;
        __try {
            kja_item_native::Use use{};
            if (kja_item_native::paused() || (droidfx50_shield_up && droidfx50_shield_up(target)) ||
                !kja_item_native::read(c, item, property, target, use))
                return 0;
            const auto point = kja_item_native::field<kja_vec3>(c, 0x94);
            if (!kja_item_native::impact(use, point)) return 0;
            kja_item_native::consume(use);
            if (animation_log)
                animation_log("DROIDFX50 shield actor=%08x slot=%d item=%08x spell=%u commit=%u route=event8", target,
                              seat, item, use.spell, ++droidfx50_commits);
            return 1;
        } __finally {
            immediate_actor = 0;
            immediate_gate.leave();
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        droidfx50_fault = true;
        if (animation_log) animation_log("DROIDFX50 shield fault actor=%08x claimed=%d", target, int(claimed));
        return claimed ? 0 : -1;
    }
}

inline int (*hk47kit01_select)(uintptr_t, uint32_t, unsigned) = nullptr;
inline int (*hk47kit01_dispatch)(uintptr_t, uintptr_t) = nullptr;
inline int (*bhabil_classic_dispatch)(uintptr_t, uintptr_t) = nullptr;
inline int (*calokit01_wrist_dispatch)(uintptr_t, uintptr_t) = nullptr;
inline int __fastcall dispatch(uintptr_t c, uintptr_t, uintptr_t action) {
    if (GetCurrentThreadId() == thread && immediate_gate.busy && c == immediate_actor)
        return 1; // retain; no recursive native call

    if (bhabil_classic_dispatch) {
        const int owned = bhabil_classic_dispatch(c, action);
        if (owned >= 0) return owned;
    }
    if (npc_grenade_refused && action && kja_item_native::field<uint32_t>(action, 0) == 0x2e &&
        kja_item_native::field<uint16_t>(action, 0x6e) >= 7 &&
        npc_grenade_refused(c, kja_item_native::field<uint32_t>(action, 0x38))) {
        ++npc_refused;
        return 3;
    }
    // Already queued: the native action owns its timer, completion and debit.
    if (droidfx50_queued(c, action)) return original(c, action);
    if (npc_owned && npc_owned(c)) {
        ++npc_refused;
        return 3;
    }
    if (GetCurrentThreadId() == thread && action && kja_item_native::field<uint32_t>(action, 0) == 0x2e &&
        kja_item_native::field<uint16_t>(action, 0x6e) >= 7 &&
        !kja_mdbh13s1::allowed(c, kja_item_native::field<uint32_t>(action, 0x38),
                               kja_item_native::field<uint32_t>(action, 0x3c),
                               kja_item_native::field<uint32_t>(action, 0x44), false))
        return 3;
    if (calokit01_wrist_dispatch) {
        const int claimed = calokit01_wrist_dispatch(c, action);
        if (claimed >= 0) return claimed;
    }
    if (hk47kit01_dispatch) {
        const int claimed = hk47kit01_dispatch(c, action);
        if (claimed >= 0) return claimed;
    }
    const int native_animation = animation_dispatch(c, action);
    if (native_animation >= 0) return native_animation;
    int result = -1;
    const uint32_t before = accepted_count;
    __try {
        result = route(c, action);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        ++faults;
        active = false;
        pending.cancel();
        // Once a native side effect began, do not retry through vanilla.
        result = accepted_count != before ? 2 : -1;
    }
    return result < 0 ? original(c, action) : result;
}
inline int __fastcall select(uintptr_t c, uintptr_t, uint32_t item, uint8_t property, uint8_t arg3, uint32_t target,
                             const kja_vec3* point, uint32_t target_area, uint32_t arg7) {
    if (GetCurrentThreadId() == thread && immediate_gate.busy && c == immediate_actor)
        return 0; // no fallback enqueue/replay
    if (GetCurrentThreadId() == thread && !kja_mdbh13s1::allowed(c, item, property, target, true))
        return 0; // no cost on refusal
    if (npc_grenade_refused && npc_grenade_refused(c, item)) {
        ++npc_refused;
        return 0;
    }
    const int droidfx50 = droidfx50_apply(c, item, property, target);
    if (droidfx50 >= 0) return droidfx50;
    if (npc_owned && npc_owned(c)) {
        ++npc_refused;
        return 0;
    }
    if (hk47kit01_select) {
        const int admitted = hk47kit01_select(c, item, property);
        if (admitted == 0) return 0;
        if (admitted > 0) return original_select(c, item, property, arg3, target, point, target_area, arg7);
    }
    const auto observed = kja_shield_native::sample_argument(c, item, property, target);
    const auto observation_token = kja_shield_native::begin("selection", observed);
    int result = -1;
    const uint32_t before = accepted_count;
    __try {
        result = route_use(c, item, property, target);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        ++faults;
        active = false;
        pending.cancel();
        result = accepted_count != before ? 2 : -1;
    }
    if (result == 2) {
        kja_shield_native::finish("immediate_return", observation_token, observed, 1);
        return 1;
    }
    // A modified script is an explicit unsupported Live animation boundary, never labeled a successful shield just
    // because the selector accepts it.
    if (observed.property_known && observed.type == 10 && observed.script[0] &&
        _stricmp(observed.script, "k_sup_bands") && _stricmp(observed.script, "k_sup_healing") &&
        _stricmp(observed.script, "k_sup_comshots") && _stricmp(observed.script, "k_sup_grenade"))
        kja_shield_native::emit("unsupported_script_handoff_unqualified", "selection", observation_token, observed, -1);
    // Busy grenade follows the native queue, then action-2E hook waits for its turn.
    const int selected = original_select(c, item, property, arg3, target, point, target_area, arg7);
    kja_shield_native::finish("native_selector_acceptance_only", observation_token, observed, selected);
    return selected;
}
template <class Function> inline bool install_one(uintptr_t site, void* replacement, Function& trampoline) {
    if (trampoline) return true;
    const uint8_t expected[5] = {0x55, 0x8b, 0xec, 0x6a, 0xff};
    if (memcmp(reinterpret_cast<void*>(site), expected, 5)) return false;
    auto code = static_cast<uint8_t*>(VirtualAlloc(nullptr, 16, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!code) return false;
    memcpy(code, expected, 5);
    code[5] = 0xe9;
    uint32_t back = uint32_t(site + 5 - reinterpret_cast<uintptr_t>(code + 10));
    memcpy(code + 6, &back, 4);
    DWORD old = 0;
    if (!VirtualProtect(code, 16, PAGE_EXECUTE_READ, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    FlushInstructionCache(GetCurrentProcess(), code, 16);
    if (!VirtualProtect(reinterpret_cast<void*>(site), 5, PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    trampoline = reinterpret_cast<Function>(code);
    uint8_t jump[5] = {0xe9};
    uint32_t offset = uint32_t(reinterpret_cast<uintptr_t>(replacement) - (site + 5));
    memcpy(jump + 1, &offset, 4);
    memcpy(reinterpret_cast<void*>(site), jump, 5);
    DWORD ignored;
    VirtualProtect(reinterpret_cast<void*>(site), 5, old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), 5);
    return true;
}
inline bool install() {
    return install_one(0x5b8000, reinterpret_cast<void*>(&dispatch), original) &&
           install_one(0x57b4c0, reinterpret_cast<void*>(&select), original_select);
}
inline void configure(bool on, bool native_on, DWORD game_thread) {
    enabled = on;
    native = native_on;
    thread = game_thread;
    if (enabled && native) {
        __try {
            if (!install()) faulted = true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
        }
    }
}
inline void tick(kja_shared& shared, const kja_k2_block& out, const kja_ja_block* ja, bool context, bool keep) {
    clock_ms = GetTickCount64();
    active = false;
    peer = false;
    if (!enabled) {
        kja_items::put(shared, kja_items::Request{});
        return;
    }
    __try {
        auto srv = kja_item_native::server();
        kja_loadout e{};
        kja_get_loadout(&out, &e);
        uint32_t a = kja_valid_loadout(&e) ? e.player_id : KJA_ITEM_NONE;
        auto c = srv && a != KJA_ITEM_NONE ? kja_item_native::resolve(srv, a) : 0;
        uint32_t ar = c ? kja_item_native::field<uint32_t>(c, 0x90) : KJA_ITEM_NONE;
        kja_items::Response response{};
        bool coherent = ja && kja_items::get(shared, response);
        if (!serial) serial = kja_items::next(kja_items::token(response));
        peer = coherent && kja_items::capable(response);
        if (!keep || a != actor || ar != area || faulted) {
            if (pending.waiting) ++cancelled;
            end_visual(ar == area);
            pending.cancel();
        }
        actor = a;
        area = ar;
        active = context && c && peer && !faulted;
        if (active && pending.waiting) {
            draw_grenade(response);
            kja_vec3 location{};
            if (pending.take(response, actor, area, location)) {
                grenfly53_report("detonated");
                end_visual(true);
                if (native && (droidparts53_grenade ? droidparts53_grenade(inflight, location)
                                                    : kja_item_native::impact(inflight, location)))
                    ++effects;
            }
            // Pauses suspend this timeout by refreshing below.
            if (pending.waiting && clock_ms - start_ms > 15000) {
                end_visual(true);
                pending.cancel();
                ++cancelled;
            }
        } else if (keep && pending.waiting)
            start_ms = clock_ms;
        if (!pending.request.tag) pending.cancel();
        kja_items::put(shared, pending.request);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        ++faults;
        active = false;
        pending.cancel();
        kja_items::put(shared, pending.request);
    }
}
}
