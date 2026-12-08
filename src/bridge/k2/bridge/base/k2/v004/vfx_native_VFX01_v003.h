#include "../../protocol/kja_npcmodes_NPCMODES01_v001.h"
#pragma once
#include "../../protocol/kja_tank_projectile_TANKDROID02_v001.h"
#include "../../protocol/kja_vfx_mapping_VFX01_v002.h"
#include "shootbash_SHOOTBASH53_v001.h"
#include "../../protocol/wristvis233_wire_v001.h"
#include <cmath>
#include "sabervfx_policy_SABERVFX03D_v001.h"
#include "fp_muzzle_core_FPMUZZLE01_v001.h"
#include "muzzle_flash_FPMUZZLE01_v007.h"
#include "deflect_policy_PT1DEFLECT01_v001.h"
#include "blastfeel02_policy_v002.h"
#include "blaster13n_hook_BLASTER13N_v001.h" // FIRE / IMPACT / END observers (all null = bridge 071)
// Exact retail SHA gate, scheduling and existing detours stay in bridge_v004. No pointers stored across calls.
// CSWCProjectile owns its native drawing/lifetime.
namespace kja_vfx_native {
template <class T> T& at(uintptr_t p, size_t n = 0) {
    return *reinterpret_cast<T*>(p + n);
}
template <class F> F vf(uintptr_t p, size_t n) {
    return reinterpret_cast<F>(at<uintptr_t>(at<uintptr_t>(p), n));
}
inline void* ptr(uintptr_t p) {
    return reinterpret_cast<void*>(p);
}
struct String {
    char* text;
    uint32_t length;
};
inline String borrowed(const char* s) {
    return {const_cast<char*>(s), uint32_t(strlen(s))};
}
struct Ref {
    char name[16];
};
inline Ref resref(const char* s) {
    Ref r{};
    reinterpret_cast<void(__thiscall*)(void*, const char*)>(0x710840)(&r, s);
    return r;
}
inline uintptr_t client() {
    auto app = at<uintptr_t>(0xa1b4a4);
    return app ? at<uintptr_t>(app, 4) : 0;
}
inline uintptr_t resolve(uintptr_t c, uint32_t id) {
    return c ? reinterpret_cast<uintptr_t(__thiscall*)(void*, uint32_t)>(0x73f4d0)(ptr(c), id) : 0;
}
inline uintptr_t item(uintptr_t c, uint32_t id) {
    return c ? reinterpret_cast<uintptr_t(__thiscall*)(void*, uint32_t)>(0x73f530)(ptr(c), id) : 0;
}
inline uintptr_t creature(uintptr_t c) {
    return c ? reinterpret_cast<uintptr_t(__thiscall*)(void*)>(0x73f450)(ptr(c)) : 0;
}
inline uint32_t areaId(uint32_t id) {
    auto app = at<uintptr_t>(0xa1b4a4);
    auto s = app ? at<uintptr_t>(app, 8) : 0;
    auto actor = s ? reinterpret_cast<uintptr_t(__thiscall*)(void*, uint32_t)>(0x51c100)(ptr(s), id) : 0;
    return actor ? at<uint32_t>(actor, 0x90) : 0;
}
inline uintptr_t base(uint32_t row) {
    auto r = at<uintptr_t>(0xa1b4d0);
    return r ? reinterpret_cast<uintptr_t(__thiscall*)(void*, uint32_t)>(0x6d5200)(ptr(at<uintptr_t>(r, 0x34)), row)
             : 0;
}
inline uintptr_t table(size_t offset) {
    auto r = at<uintptr_t>(0xa1b4d0);
    if (!r) return 0;
    r = at<uintptr_t>(r, 0x130);
    return r ? at<uintptr_t>(r, offset) : 0;
}
inline int cell(void* context, int row, const char* col, char* out, size_t capacity) {
    if (!context) return 0;
    String key = borrowed(col), value{};
    const bool ok =
        reinterpret_cast<bool(__thiscall*)(void*, int, const String*, String*)>(0x71b1d0)(context, row, &key, &value);
    bool copied = false;
    if (ok && value.text) {
        size_t n = strnlen(value.text, capacity);
        if (n < capacity) {
            memcpy(out, value.text, n + 1);
            copied = true;
        }
    }
    reinterpret_cast<void(__thiscall*)(void*)>(0x733780)(&value);
    return copied;
}
inline bool ammo(uint32_t row, unsigned variant, kja_vfx_ammo& a) {
    auto b = base(row);
    return b && kja_vfx_ammo_lookup(cell, ptr(table(0x68)), at<uint8_t>(b, 0x8e), variant, &a);
}
inline int fail_make = 0, fail_sound = 0;
inline char mode_sniper_bolt[17] = "w_laserfire_w",
            mode_sniper_shot[17] = "cb_sh_hvybl1"; // Sniper Shot presentation ([kja] mode_sniper_bolt/shot)
inline bool sound(const char* name, kja_vec3 position, int channel = 15) {
    fail_sound = 1;
    if (!kja_vfx_resref(name)) return false;
    fail_sound = 2;
    auto s = at<uintptr_t>(0xa1b494);
    if (!s) return false;
    fail_sound = 3;
    auto r = resref(name);
    return reinterpret_cast<int(__thiscall*)(void*, const Ref*, float, float, float, float, uint32_t, uint32_t,
                                             uint32_t, float, float)>(0x70ba90)(
               ptr(s), &r, position.x, position.y, position.z, 0, channel, 0, 0, 0, 0) != 0;
}
// Shared successful-cue history; no rand touches KOTOR's dice.
inline kja_pt1deflect::Sounds deflect_sounds;
inline bool deflection_sound(kja_vec3 position, uint32_t seed) {
    const unsigned variant = deflect_sounds.choose(seed);
    const bool played = sound(kja_pt1deflect::Sounds::name(variant), position, 15);
    if (played) deflect_sounds.commit(variant);
    return played;
}
// Same exact-image-qualified 0x0070BA90 call as sound. Only the documented volume byte differs; default gain=1 follows
// the original sentinel path.
inline bool sound_gain(const char* name, kja_vec3 position, int channel, float gain) {
    if (!std::isfinite(gain) || gain <= 0) return false;
    if (gain == 1) return sound(name, position, channel);
    fail_sound = 1;
    if (!kja_vfx_resref(name)) return false;
    fail_sound = 2;
    auto s = at<uintptr_t>(0xa1b494);
    if (!s) return false;
    fail_sound = 3;
    auto r = resref(name);
    const auto volume = kja_sabervfx03d::sound_volume(std::clamp(double(gain), 0., 2.));
    return reinterpret_cast<int(__thiscall*)(void*, const Ref*, float, float, float, float, uint32_t, uint32_t,
                                             uint32_t, float, float)>(0x70ba90)(
               ptr(s), &r, position.x, position.y, position.z, 0, channel, 0, volume, 0, 0) != 0;
}
inline bool impactEffect(kja_vec3 pos, bool reflected) {
    auto cc = creature(client());
    auto area = cc ? at<uintptr_t>(cc, 0x20) : 0;
    // Native client-area VFX API. Visualeffects.2da row LABELS (not ordinal indices): 4023 VFX_COM_BLASTER_DEFLECTION,
    // 4024 VFX_COM_BLASTER_IMPACT. Bolt models do not necessarily have impact01 (confirmed for all five local
    // families).
    return area && reinterpret_cast<int(__thiscall*)(void*, uint32_t, float, float, float)>(0x7a7ac0)(
                       ptr(area), reflected ? 4023u : 4024u, pos.x, pos.y, pos.z) != 0;
}
inline uintptr_t projectile(uint32_t id) {
    auto p = resolve(client(), id);
    return p && at<uintptr_t>(p) == 0x9a907c ? p : 0;
}
inline void position(uintptr_t p, const kja_vec3& v) {
    vf<void(__thiscall*)(void*, const kja_vec3*)>(p, 0x8c)(ptr(p), &v);
}
inline void direction(uintptr_t p, kja_vec3 v) {
    float length = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    if (length < .0001f) return;
    v.x /= length;
    v.y /= length;
    v.z /= length;
    vf<void(__thiscall*)(void*, const kja_vec3*)>(p, 0x88)(ptr(p), &v);
}
inline void destroy(uint32_t id) {
    if (auto p = projectile(id)) {
        vf<void(__thiscall*)(void*, uintptr_t)>(p, 0x94)(ptr(p), 0);
        vf<void(__thiscall*)(void*, int)>(p, 0)(ptr(p), 1);
    }
}
inline uint32_t make(const char* model, kja_vec3 pos, kja_vec3 velocity, uint16_t animation = 1, unsigned life = 250) {
    fail_make = 1;
    if (!kja_vfx_resref(model)) return 0;
    fail_make = 2;
    auto c = client();
    if (!c) return 0;
    fail_make = 3;
    auto module = reinterpret_cast<uintptr_t(__thiscall*)(void*)>(0x73f430)(ptr(c));
    auto area = module ? at<uintptr_t>(module, 0x48) : 0;
    if (!area || !at<uintptr_t>(area, 0x188)) return 0;
    fail_make = 4;
    auto p = reinterpret_cast<uintptr_t(__cdecl*)(size_t)>(0x919723)(0x1c8);
    if (!p) return 0;
    fail_make = 5;
    p = reinterpret_cast<uintptr_t(__thiscall*)(void*)>(0x8e54e0)(ptr(p));
    auto r = resref(model);
    if (!vf<int(__thiscall*)(void*, const Ref*, uint32_t, int)>(p, 0x78)(ptr(p), &r, 0xff, 0)) {
        vf<void(__thiscall*)(void*, int)>(p, 0)(ptr(p), 1);
        return 0;
    }
    fail_make = 0;
    auto def = resref("DEFAULT");
    vf<void(__thiscall*)(void*, uint32_t, int, int, const Ref*)>(p, 0xac)(ptr(p), 0xff, 1, 0, &def);
    position(p, pos);
    direction(p, velocity);
    at<uint8_t>(p, 0x1a1) = 2;
    // No native target/path node: native Update takes its timed-visual branch. Refresh 250 ms while JA sends positions;
    // native ownership cleans up after faults.
    at<uint32_t>(p, 0x164) = 1;
    at<uint32_t>(p, 0x168) = 0;
    at<uint32_t>(p, 0x120) = life;
    reinterpret_cast<int(__thiscall*)(void*, uint16_t)>(0x8ee260)(ptr(p), animation);
    vf<void(__thiscall*)(void*, uintptr_t)>(p, 0x94)(ptr(p), at<uintptr_t>(area, 0x188));
    return at<uint32_t>(p, 4);
}
// Real equipped item barrel wins over generic body rbullet/lbullet. Exact native hand/owner recheck prevents a previous
// weapon's muzzle on swap. Strict=true is for qualified first-person sources: no hand/body substitute.
inline uintptr_t muzzle(uintptr_t cc, uint32_t weaponId, bool left, kja_vec3& pos, const char*& hook,
                        float* q_wxyz = nullptr, bool strict = false) {
    __try {
        if (!cc) return 0;
        const auto equipped =
            reinterpret_cast<uint32_t(__thiscall*)(void*, int)>(0x76e610)(ptr(cc), left ? 0x20 : 0x10);
        if ((equipped & 0x7fffffffu) != (weaponId & 0x7fffffffu)) return 0;
        const auto w = item(client(), equipped);
        if (!w || (at<uint32_t>(w, 0x14) & 0x7fffffffu) != (equipped & 0x7fffffffu) ||
            (at<uint32_t>(w, 0x160) & 0x7fffffffu) != (at<uint32_t>(cc, 4) & 0x7fffffffu))
            return 0;
        using Gob = uintptr_t(__thiscall*)(void*, uint32_t, int);
        const uintptr_t gun = vf<Gob>(w + 0x10, 0x98)(ptr(w + 0x10), 0xff, 1);
        const uintptr_t body = strict ? 0 : vf<Gob>(cc, 0x98)(ptr(cc), 0xff, 1);
        const uintptr_t sources[] = {gun, body};
        const char* names[] = {"bullethook", left ? "lbullet" : "rbullet"};
        for (unsigned i = 0; i < 2; ++i) {
            const auto g = sources[i];
            if (!g) continue;
            kja_vec3 p{NAN, NAN, NAN};
            float q[4] = {1, 0, 0, 0};
            // Native name lookup intentionally preserves its first-match rule for stock bowcasters' near-coincident
            // duplicate bullethooks.
            if (vf<int(__thiscall*)(void*, const char*, kja_vec3*, float*)>(g, 0x98)(ptr(g), names[i], &p, q) &&
                std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z)) {
                if (q_wxyz) {
                    bool valid = true;
                    for (float v : q) valid = valid && std::isfinite(v);
                    if (!valid) continue;
                    for (int k = 0; k < 4; ++k) q_wxyz[k] = q[k];
                }
                pos = p;
                hook = names[i];
                return g;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {} // individual visual miss, not a global VFX fault
    return 0;
}
// Resolve the current NPC visual equipment slot first (native 00828B30 / 0076E610). PMBEM has neither rbullet nor
// lbullet. A modded weapon without a loaded bullethook uses the matching body hand as a visible presentation fallback;
// JA missile origins/traces stay unchanged.
inline uintptr_t muzzle_npc(uintptr_t cc, uint32_t weaponId, bool left, kja_vec3& pos, const char*& hook) {
    __try {
        if (!cc) return 0;
        const uintptr_t anim = at<uintptr_t>(cc, 0x68), body = anim ? at<uintptr_t>(anim, 0xb8) : 0;
        const uint32_t equipped =
            reinterpret_cast<uint32_t(__thiscall*)(void*, int)>(0x76e610)(ptr(cc), left ? 0x20 : 0x10);
        if ((equipped & 0x7fffffffu) != (weaponId & 0x7fffffffu)) return 0; // no stale equipment fallback
        const uintptr_t weapon = item(client(), equipped);
        using Gob = uintptr_t(__thiscall*)(void*, uint32_t, int);
        const uintptr_t gun = weapon ? vf<Gob>(weapon + 0x10, 0x98)(ptr(weapon + 0x10), 0xff, 1) : 0;
        const uintptr_t candidates[] = {body, gun, body};
        const char* names[] = {left ? "lbullet" : "rbullet", "bullethook", left ? "lhand" : "rhand"};
        for (int i = 0; i < 3; ++i) {
            const uintptr_t g = candidates[i];
            if (!g) continue;
            kja_vec3 at_hook{NAN, NAN, NAN};
            float q[4] = {1, 0, 0, 0};
            if (vf<int(__thiscall*)(void*, const char*, kja_vec3*, float*)>(g, 0x98)(ptr(g), names[i], &at_hook, q) &&
                std::isfinite(at_hook.x) && std::isfinite(at_hook.y) && std::isfinite(at_hook.z)) {
                pos = at_hook;
                hook = names[i];
                return g;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {} // a visual lookup miss must not disable VFX for every NPC
    return 0;
}
inline void flash(uint32_t id, const char* resource, uintptr_t gob, const char* hook);
// K2's CreateMuzzleFlash (008ee4c0) loads the resource; a bad model must cost the flash, never the VFX01 channel.
inline bool guarded_flash(uint32_t id, const char* resource, uintptr_t gob, const char* hook, unsigned& code) {
    __try {
        flash(id, resource, gob, hook);
        return true;
    } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void flash(uint32_t id, const char* resource, uintptr_t gob, const char* hook) {
    auto p = projectile(id);
    if (!p || !gob || !kja_vfx_resref(resource)) return;
    String name = borrowed(resource), node = borrowed(hook);
    reinterpret_cast<void(__thiscall*)(void*, const String*, uintptr_t, const String*)>(0x8ee4c0)(ptr(p), &name, gob,
                                                                                                  &node);
}
// conv_* = the first-person visual bolt convergence (offset muzzle - JA origin, faded out over conv_m of JA travel).
// Trailing members keep the 8-value aggregate initialisation below valid.
struct Visual {
    uint32_t id, native_id;
    uint64_t qpc;
    kja_vec3 pos, velocity;
    bool hitscan;
    uint64_t born;
    bool ended;
    kja_vec3 conv_offset{}, conv_from{};
    float conv_m = 0;
    bool fp_pending = false;
};
struct Runtime {
    bool npc_muzzle = false;
    kja_muzzle2::Variations muzzle_variations;
    unsigned muzzle_v2_world = 0, flash_faults = 0;
    struct NpcMuzzleLog {
        uint32_t owner = KJA_ITEM_NONE, count = 0;
        uint64_t window = 0;
    } npc_muzzle_log[7]{};
    void log_npc_muzzle(const kja_vfx_event& e, uintptr_t gob, const char* hook, const kja_vec3& at) {
        if (!diag) return;
        const uint64_t now = GetTickCount64();
        NpcMuzzleLog* use = nullptr;
        for (auto& d : npc_muzzle_log)
            if (d.owner == e.owner) {
                use = &d;
                break;
            }
        if (!use)
            for (auto& d : npc_muzzle_log)
                if (d.owner == KJA_ITEM_NONE || now - d.window >= 10000) {
                    use = &d;
                    break;
                }
        if (!use) return;
        if (use->owner != e.owner || now - use->window >= 10000) {
            use->owner = e.owner;
            use->window = now;
            use->count = 0;
        }
        if (use->count >= 6) return;
        ++use->count;
        diag("BLASTER02 npc muzzle id=%08x hand=%u hook=%s muzzle_gob=%d pos=(%.3f,%.3f,%.3f)", e.owner,
             (e.flags & KJA_VFX_LEFT) ? 1u : 0u, gob ? hook : "none", gob != 0, double(at.x), double(at.y),
             double(at.z));
    }
    bool (*tank_source)(uint32_t) = nullptr;
    bool (*npc_source)(uint32_t, uint32_t, kja_loadout&, uintptr_t&) = nullptr;
    // The player's SWING events (melee ATTACK fade) and the first-person visual bolt convergence (re-aim from the
    // presented muzzle; fills velocity/offset/conv_m).
    void (*fp_swing)(const kja_vfx_event&) = nullptr;
    bool (*fp_converge)(const kja_vfx_event&, const kja_vec3& muzzle, kja_vec3& velocity, kja_vec3& offset,
                        float& conv_m) = nullptr;
    // FPMUZZLE01 host seams remain null until current camera/owned-scene animation generation and actual barrel source
    // are qualified. No hook here.
    bool (*fp_accept)(const kja_vfx_event&, const kja_loadout&, kja_fpmuzzle::Context&) = nullptr;
    kja_fpmuzzle::Queue fp_pending;
    void (*gunplay_disruptor)(const kja_vfx_event&, const kja_fpmuzzle::Emission*) = nullptr;
    bool gunplay_mode_assets = false; // GUNPLAY01 default off until paired native qualification
    bool (*gunplay_beam)(const kja_vfx_event&,
                         const kja_vec3&) = nullptr; // Player sniper FIRE, world muzzle resolved; True = beam armed
    void (*power_event)(const kja_vfx_event&, const kja_vec3&) = nullptr; // PBLAST01 accepted visual events only
    bool (*saber_event)(const kja_vfx_event&, const kja_loadout&) = nullptr;
    void (*saber_clear)() = nullptr;
    bool (*wrist_ready)() = nullptr;
    void (*wrist_event)(const kja_vfx_event&) = nullptr;
    void (*wrist_reset)(bool stream_changed) = nullptr;
    void (*wrist_maintain)() = nullptr;
    bool wrist_active = false, wrist_feed = false;
    uint32_t saber_flags = 0;        // SABERVFX01 peer request capability, no layout change
    void (*power_clear)() = nullptr; // retire Power-only presentation on VFX lifecycle changes
    void (*gunplay_beam_end)(uint32_t, const kja_vec3&) =
        nullptr;                                   // The beam shot reached this point (IMPACT of the armed projectile)
    char gunplay_sniper_shot[17] = "cb_sh_hvybl1"; // admitted player FIRE only; NPC cue globals stay exact
    void shot_assets(const kja_vfx_event& e, const kja_loadout& player, kja_vfx_ammo& a) {
        const bool own = e.owner == player.player_id && (e.reserved2 & 0xfff00000u) == 0xf1a00000u;
        if (!own) return;
        const unsigned family = e.reserved2 & 15u;
        kja_vfx_ammo p{};
        if (family == 3u && ammo(e.base_item, 1, p) && kja_vfx_resref(p.model)) {
            strcpy_s(a.model, p.model);
            if (kja_vfx_resref(p.shot)) strcpy_s(a.shot, p.shot);
        } else if (family == 2u) {
            if (kja_vfx_resref(mode_sniper_bolt)) strcpy_s(a.model, mode_sniper_bolt);
            if (kja_vfx_resref(gunplay_sniper_shot)) strcpy_s(a.shot, gunplay_sniper_shot);
        }
    }
    template <class Resolve>
    void fp_flush(const kja_fpmuzzle::Context& context, uint64_t prepared_pass, Resolve&& resolve) {
        fp_pending.consume(
            context, prepared_pass, GetTickCount64(), resolve,
            [&](const kja_fpmuzzle::Pending& p, const kja_fpmuzzle::Emission& e) {
                auto v = find(p.fire.projectile);
                if (!v || !v->fp_pending) return;
                kja_vfx_ammo a{};
                if (!warmed_ammo(p.fire, a)) {
                    v->fp_pending = false;
                    v->ended = true;
                    return;
                }
                if (gunplay_mode_assets) {
                    kja_loadout own{};
                    own.player_id = context.actor;
                    shot_assets(p.fire, own, a);
                }
                kja_vec3 origin = kja_fpmuzzle::native(e.origin);
                v->conv_from = p.fire.position;
                v->conv_offset = kja_fpmuzzle::native(e.offset);
                v->conv_m = float(e.converge_m);
                // MOVE received between FIRE and current render remains authoritative; only its visual prefix receives the
                // same declining muzzle offset.
                if (p.latest.kind == KJA_VFX_MOVE) {
                    origin = p.latest.position;
                    const double travel =
                        kja_fpmuzzle::length(kja_fpmuzzle::vec(origin) - kja_fpmuzzle::vec(p.fire.position));
                    const double f = e.converge_m > 0 ? std::max(0., 1. - travel / e.converge_m) : 0.;
                    origin = kja_fpmuzzle::native(kja_fpmuzzle::vec(origin) + e.offset * f);
                }
                v->pos = origin;
                v->velocity = kja_fpmuzzle::native(e.velocity);
                v->qpc = kja_vfx::clock();
                const bool sourceDisruptor =
                    gunplay_mode_assets && gunplay_disruptor && (p.fire.reserved2 & 0xfff0000fu) == 0xf1a00002u;
                v->native_id = sourceDisruptor ? 0 : make(a.model, origin, v->velocity);
                v->fp_pending = false;
                spawned += v->native_id != 0;
                if (sourceDisruptor) gunplay_disruptor(p.fire, &e);
                if (power_event) power_event(p.fire, origin); // Current prepared FP muzzle
                if (kja_blaster13n_hook::fire && v->native_id)
                    kja_blaster13n_hook::fire(p.fire, origin, v->velocity, a.model,
                                              true); // Bolt colour + glow (first person keeps its own flash)
                // Host must separately prove flash attachment belongs to its scene.
                if (e.flash && e.gob && e.hook) flash(v->native_id, a.muzzle, e.gob, e.hook);
            });
        for (auto& v : visuals)
            if (v.fp_pending && !fp_pending.contains(v.id)) {
                v.fp_pending = false;
                v.ended = true;
            }
    }
    bool enabled = false, faulted = false, wasActive = false;
    uint32_t epoch = uint32_t(kja_vfx::clock()) | 1u, area = 0, actor = 0, cursor = 0, lost = 0, rejected = 0,
             consumed = 0, spawned = 0, sounds = 0;
    bool (*vibro_event)(const kja_vfx_event&, const kja_loadout&) = nullptr;
    void (*diag)(const char*, ...) = nullptr;
    int diag_n = 0;
    void (*mines_observe)(const kja_vfx_event&, uint32_t,
                          uint32_t) = nullptr; // Every accepted event (player id, epoch)
    uint64_t session = 0;
    kja_vfx::Mapping mapping;
    kja_vfx_ring snapshot{};
    Visual visuals[64]{};
#include "blaster02_warm_BLASTER02_v002.inl"
    void clear(bool sameArea) {
        kja_shootbash53::relay.reset();
        if (wrist_reset) wrist_reset(true);
        wrist_active = false;
        wrist_feed = false;
        if (saber_clear) saber_clear();
        if (power_clear) power_clear();
        muzzle_variations.clear();
        fp_pending.clear();
        warm_release(sameArea);
        for (auto& v : visuals) {
            if (v.id && sameArea) destroy(v.native_id);
            v = {};
        }
        session = 0;
        cursor = 0;
    }
    Visual* find(uint32_t id) {
        for (auto& v : visuals)
            if (v.id == id) return &v;
        return nullptr;
    }
    void event(const kja_vfx_event& packet, const kja_loadout& player_equipment, uintptr_t cc) {
        const bool hunter_shot =
            packet.owner != player_equipment.player_id && (packet.reserved2 & 0x1000u) &&
            kja_npcmodes::vfx_valid(packet.reserved2 & ~(0x1000u | kja_blastfeel02::material_mask));
        auto e = packet;
        if (hunter_shot) e.reserved2 &= ~0x1000u;
        if ((e.reserved2 & 0xffffff00u) == 0x56335200u) {
            if (vibro_event) vibro_event(e, player_equipment);
            return;
        } // VIBROSFX13R always consumes its audio namespace
        if ((e.reserved2 & 0xffff0000u) == 0x5ab30000u) {
            if (saber_event) saber_event(e, player_equipment);
            return;
        } // SABERVFX03 never becomes FP input or a projectile
        if ((e.reserved2 & 0xffff0000u) == 0x5ab40000u) {
            if (saber_event) saber_event(e, player_equipment);
            return;
        } // SABERVFX03 pure presentation, never FP input
        if ((e.reserved2 & 0xffff0000u) == 0x5ab20000u) {
            if (saber_event) saber_event(e, player_equipment);
            return;
        } // SABERVFX02 state cannot become attack input
        if ((e.reserved2 & 0xffffff00u) == 0x5ab10000u) {
            if (saber_event) saber_event(e, player_equipment);
            return;
        } // consume tag before FP input
        const bool tank = e.reserved2 == kja_tank02::VfxTag;
        const bool tank_bomb = tank && (e.flags & KJA_VFX_ALT);
        if (tank && (e.owner == player_equipment.player_id || !tank_source || !tank_source(e.owner) ||
                     (e.flags & KJA_VFX_HITSCAN) || e.kind == KJA_VFX_SWING)) {
            ++rejected;
            return;
        }
        const bool tell = e.kind == KJA_VFX_MOVE && (e.reserved2 & kja_blastfeel02::prefire_tag) &&
                          kja_npcmodes::vfx_valid(e.reserved2 & ~kja_blastfeel02::prefire_tag);
        if (tell && e.owner == player_equipment.player_id) return;
        kja_loadout equipment = player_equipment;
        if (e.owner != equipment.player_id) {
            const auto npc_tag = e.kind == KJA_VFX_IMPACT ? e.reserved2 & ~kja_blastfeel02::material_mask
                                 : tell                   ? e.reserved2 & ~kja_blastfeel02::prefire_tag
                                                          : e.reserved2;
            if ((!tank && !kja_npcmodes::vfx_valid(npc_tag)) || !npc_source ||
                !npc_source(e.owner, e.revision, equipment, cc)) {
                ++rejected;
                return;
            }
            const auto& source = (e.flags & KJA_VFX_LEFT) ? equipment.left : equipment.right;
            if (e.kind == KJA_VFX_SWING || source.object_id != e.item_id || source.base_item != e.base_item ||
                source.weapon_class != e.weapon_class) {
                ++rejected;
                return;
            }
        }
        if (tell) {
            if (kja_blaster13n_hook::prefire_glint) kja_blaster13n_hook::prefire_glint(e.position, e.sequence);
            return;
        }
        auto b = base(e.base_item);
        if (!b) {
            ++rejected;
            return;
        }
        if (e.kind == KJA_VFX_SWING && fp_swing && e.owner == player_equipment.player_id)
            fp_swing(e); // Melee ATTACK fade
        if (e.kind == KJA_VFX_SWING) {
            if (e.weapon_class == KJA_W_MELEE || e.weapon_class == KJA_W_MELEE_STAFF) {
                char name[128] = {}, column[24];
                sprintf_s(column, "SwingShort%u", e.sequence % 3);
                if (cell(ptr(table(0x64)), at<uint8_t>(b, 0x8c), column, name, sizeof(name)))
                    sounds += sound(name, e.position);
            }
            return;
        }
        kja_vfx_ammo a{};
        if (!tank_bomb && !warmed_ammo(e, a)) {
            ++rejected;
            return;
        }
        auto v = find(e.projectile);
        if (tank && e.kind == KJA_VFX_FIRE) {
            if (v) return;
            for (auto& slot : visuals)
                if (!slot.id) {
                    v = &slot;
                    break;
                }
            if (!v) {
                ++lost;
                return;
            }
            const char* model = tank_bomb ? "w_stungren_001" : a.model;
            *v = {e.projectile,     make(model, e.position, e.velocity),
                  kja_vfx::clock(), e.position,
                  e.velocity,       false,
                  kja_vfx::clock(), false};
            spawned += v->native_id != 0;
            // Present the acknowledged barrel and the predicted landing point in the K2 scene. The actual concussion
            // and audio are native JA events.
            spawned += impactEffect(e.position, false);
            if (tank_bomb) spawned += impactEffect(e.endpoint, false);
            return;
        }
        fp_pending.follow(e);
        if (blaster02_phase && (e.kind == KJA_VFX_FIRE || e.kind == KJA_VFX_IMPACT || e.kind == KJA_VFX_DEFLECT))
            blaster02_phase(e.kind == KJA_VFX_FIRE ? 2 : 1, e.weapon_class);
        if (e.kind == KJA_VFX_FIRE) {
            if (v) return;
            if (blaster02_fire) blaster02_fire(e, player_equipment);
            for (auto& slot : visuals)
                if (!slot.id) {
                    v = &slot;
                    break;
                }
            if (!v) {
                ++lost;
                return;
            }
            if (fp_accept && e.owner == player_equipment.player_id) {
                kja_fpmuzzle::Context context{};
                if (fp_accept(e, player_equipment, context)) {
                    // FIRE identity is consumed once here. Sound/recoil stay at acceptance; only the visual origin
                    // awaits this frame's pose.
                    if (gunplay_mode_assets) shot_assets(e, player_equipment, a);
                    sounds += sound(a.shot, e.position);
                    if (fp_pending.submit(e, context, GetTickCount64())) {
                        *v = {e.projectile,     0,          kja_vfx::clock(),
                              e.position,       e.velocity, (e.flags & KJA_VFX_HITSCAN) != 0,
                              kja_vfx::clock(), false};
                        v->fp_pending = true;
                    } else
                        ++lost;
                    return;
                }
            }
            // The player's shot carries its fire mode and charge (JA: reserved2 = 0xf1a00000 | family | charge << 4)
            const bool player_shot =
                e.owner == player_equipment.player_id && (e.reserved2 & 0xfff00000u) == 0xf1a00000u;
            const bool mode_shot = player_shot || kja_npcmodes::vfx_valid(e.reserved2);
            const unsigned fam = mode_shot ? (e.reserved2 & 15u) : 0u,
                           charge = mode_shot ? ((e.reserved2 >> 4) & 15u) : 0u;
            kja_vfx_ammo pb{};
            const bool power = fam == 3u && ammo(e.base_item, 1, pb) && kja_vfx_resref(pb.model);
            const char* bolt_model = power                                             ? pb.model
                                     : (fam == 2u && kja_vfx_resref(mode_sniper_bolt)) ? mode_sniper_bolt
                                                                                       : a.model;
            const char* shot_sound = (power && kja_vfx_resref(pb.shot))                ? pb.shot
                                     : (fam == 2u && kja_vfx_resref(mode_sniper_shot)) ? mode_sniper_shot
                                                                                       : a.shot;
            if (gunplay_mode_assets && e.owner == player_equipment.player_id &&
                (e.reserved2 & 0xfff0000fu) == 0xf1a00002u && kja_vfx_resref(gunplay_sniper_shot))
                shot_sound = gunplay_sniper_shot;
            kja_vec3 origin = e.position;
            uintptr_t g = 0;
            const char* hook = "bullethook";
            const auto& w = (e.flags & KJA_VFX_LEFT) ? equipment.left : equipment.right;
            if (cc && e.revision == equipment.revision && w.base_item == e.base_item && w.object_id == e.item_id) {
                const bool npc =
                    npc_muzzle && kja_npcmodes::vfx_valid(e.reserved2) && e.owner != player_equipment.player_id;
                if (hunter_shot) {
                    kja_vec3 attach{};
                    g = muzzle(cc, w.object_id, (e.flags & KJA_VFX_LEFT) != 0, attach, hook, nullptr, true);
                    if (diag)
                        diag(
                            "HUNTERAIM03 emitted actor=%08x epoch=%u tick=%u hand=%u projectile=%u origin=%.4f,%.4f,%.4f velocity=%.4f,%.4f,%.4f gun_hook=%d",
                            e.owner, e.revision, e.sim_ms, unsigned((e.flags & KJA_VFX_LEFT) != 0), e.projectile,
                            origin.x, origin.y, origin.z, e.velocity.x, e.velocity.y, e.velocity.z, int(g != 0));
                } else
                    g = npc ? muzzle_npc(cc, w.object_id, (e.flags & KJA_VFX_LEFT) != 0, origin, hook)
                            : muzzle(cc, w.object_id, (e.flags & KJA_VFX_LEFT) != 0, origin, hook);
                if (npc) log_npc_muzzle(e, g, hook, origin);
            }
            // The tagged player sniper FIRE arrives as a bolt, not a hitscan event. When the beam arms, the beam is the
            // projectile: no bolt model. The callee decides (tagged sniper projectile, or the untagged hitscan FIRE of
            // JA's native disruptor while Sniper Shot is selected); an armed beam also takes the disruptor shot sound
            // ([kja] mode_sniper_shot).
            const bool beam_only =
                gunplay_beam && gunplay_mode_assets && e.owner == player_equipment.player_id && gunplay_beam(e, origin);
            if (beam_only && kja_vfx_resref(gunplay_sniper_shot)) shot_sound = gunplay_sniper_shot;
            auto velocity = e.velocity;
            if (e.flags & KJA_VFX_HITSCAN)
                velocity = {(e.endpoint.x - origin.x) / .06f, (e.endpoint.y - origin.y) / .06f,
                            (e.endpoint.z - origin.z) / .06f};
            kja_vec3 conv_offset{};
            float conv_m = 0.f; // Player, non-hitscan, a resolved muzzle, first person presenting
            if (fp_converge && g && !(e.flags & KJA_VFX_HITSCAN) && e.owner == player_equipment.player_id &&
                !fp_converge(e, origin, velocity, conv_offset, conv_m))
                conv_m = 0.f;
            *v = {e.projectile,     beam_only ? uint32_t(0) : make(bolt_model, origin, velocity),
                  kja_vfx::clock(), origin,
                  velocity,         (e.flags & KJA_VFX_HITSCAN) != 0,
                  kja_vfx::clock(), false};
            v->conv_offset = conv_offset;
            v->conv_from = e.position;
            v->conv_m = conv_m;
            if (power_event) power_event(e, origin); // Resolved world/body muzzle
            spawned += v->native_id != 0;
            if (kja_blaster13n_hook::fire && v->native_id)
                kja_blaster13n_hook::fire(e, origin, velocity, bolt_model,
                                          false); // Bolt colour, glow, third-person JKA muzzle burst
            char muzzle_v2_name[17]{};
            const char* muzzle_resource = a.muzzle;
            if (kja_muzzle2::enabled) {
                const bool dual =
                    equipment.right.weapon_class == KJA_W_PISTOL && equipment.left.weapon_class == KJA_W_PISTOL;
                auto selection = kja_muzzle2::select(e.base_item, fam == 2u ? KJA_W_SNIPER : e.weapon_class, bolt_model,
                                                     dual && fam != 3u);
                if (fam == 3u && charge >= 3u)
                    selection.style = kja_muzzle2::heavy; // A charged Power Blast gets the heavy flash
                const unsigned variant = muzzle_variations.next(e.owner, e.item_id, (e.flags & KJA_VFX_LEFT) ? 1 : 0);
                if (kja_muzzle2::model_name(selection, variant, muzzle_v2_name)) {
                    muzzle_resource = muzzle_v2_name;
                    ++muzzle_v2_world;
                }
            }
            unsigned flash_code = 0;
            if (!guarded_flash(v->native_id, muzzle_resource, g, hook, flash_code)) {
                ++flash_faults;
                if (muzzle_resource != a.muzzle)
                    kja_muzzle2::enabled = false; // retail flash for the rest of the session
                if (diag && flash_faults <= 3)
                    diag("VFX01 flash fault code=0x%08X resource=%s muzzle_flash_v2=%d", flash_code, muzzle_resource,
                         int(kja_muzzle2::enabled));
            }
            const bool snd = sound(shot_sound, origin);
            sounds += snd;
            if (diag && diag_n < 4) {
                ++diag_n;
                diag(
                    "VFX01 fire base=%u model='%s' shot='%s' impact='%s' muzzle='%s' native=%u fail_make=%d sound=%d fail_sound=%d muzzle_gob=%d",
                    e.base_item, a.model, a.shot, a.impact, a.muzzle, v->native_id, fail_make, int(snd), fail_sound,
                    g != 0);
            }
            return;
        }
        if (e.kind == KJA_VFX_MOVE && v) {
            v->pos = e.position;
            v->velocity = e.velocity;
            v->qpc = e.qpc;
            if (v->conv_m > 0.f) { // The muzzle offset fades out over conv_m of JA travel (JA's position at the end)
                const float dx = e.position.x - v->conv_from.x, dy = e.position.y - v->conv_from.y,
                            dz = e.position.z - v->conv_from.z;
                const float f = 1.f - std::sqrt(dx * dx + dy * dy + dz * dz) / v->conv_m;
                if (f > 0.f) {
                    v->pos.x += v->conv_offset.x * f;
                    v->pos.y += v->conv_offset.y * f;
                    v->pos.z += v->conv_offset.z * f;
                } else
                    v->conv_m = 0.f;
            }
        }
        if (e.kind == KJA_VFX_IMPACT || e.kind == KJA_VFX_DEFLECT) {
            if (gunplay_beam_end && e.kind == KJA_VFX_IMPACT)
                gunplay_beam_end(e.projectile, e.position); // Matched by projectile id
            spawned += impactEffect(e.position, e.kind == KJA_VFX_DEFLECT);
            if (!tank || e.kind == KJA_VFX_DEFLECT)
                sounds += e.kind == KJA_VFX_DEFLECT ? deflection_sound(e.position, e.projectile)
                                                    : sound(a.impact, e.position, 14);
            if (kja_blaster13n_hook::impact && e.kind == KJA_VFX_IMPACT)
                kja_blaster13n_hook::impact(e, a, v ? v->velocity : e.velocity); // JKA wall sparks / scorch / smoke
            if (v) {
                if (e.kind == KJA_VFX_DEFLECT) {
                    v->pos = e.position;
                    v->velocity = e.velocity;
                    v->qpc = e.qpc;
                    v->conv_m = 0.f;
                } // No offset after a deflect
                else if (!v->hitscan) {
                    v->ended = true;
                    v->pos = e.position;
                    v->velocity = {};
                    v->qpc = e.qpc;
                }
            }
        }
        if (e.kind == KJA_VFX_END && kja_blaster13n_hook::end)
            kja_blaster13n_hook::end(
                e, a, v && !v->hitscan ? v->velocity : e.velocity); // Body contact, presented with its K2 verdict
        if (e.kind == KJA_VFX_END && v) {
            v->ended = true;
            v->pos = e.position;
            v->velocity = {};
        }
        if (saber_event && e.kind == KJA_VFX_DEFLECT) saber_event(e, player_equipment);
        if (power_event && v) power_event(e, v->pos); // Followed MOVE/DEFLECT/IMPACT/END
    }
    uint32_t why = 0, why_logged = ~0u, cc_id = 0;
    void update(bool active, const kja_loadout& equipment) {
        auto c = client(), cc = creature(c);
        uint32_t nowArea = areaId(equipment.player_id);
        // Why = the failing activation conditions, logged by the bridge on change.
        // Live: the client creature carries the client object id = server id | 0x80000000 (0xffffffff for player
        // 0x7fffffff), so the id test masks bit 31.
        // 1 caller (owner/mode/script), 2 disabled, 4 faulted, 8 no client creature, 16 client creature id != loadout
        // player, 32 no area, 64 invalid loadout.
        cc_id = cc ? at<uint32_t>(cc, 4) : 0;
        why = (active ? 0u : 1u) | (enabled ? 0u : 2u) | (faulted ? 4u : 0u) | (cc ? 0u : 8u) |
              (cc && (cc_id & 0x7fffffffu) != equipment.player_id ? 16u : 0u) | (nowArea ? 0u : 32u) |
              (kja_valid_loadout(&equipment) ? 0u : 64u);
        active = why == 0;
        if (nowArea != area || actor != equipment.player_id || active != wasActive) {
            clear(nowArea == area);
            ++epoch;
            if (!epoch) ++epoch;
        }
        area = nowArea;
        actor = equipment.player_id;
        wasActive = active;
        const bool wrist_now = active && wrist_ready && wrist_ready();
        if (wrist_active && !wrist_now) {
            wrist_reset(false);
            wrist_feed = false;
        }
        wrist_active = wrist_now;
        if (wrist_active) wrist_maintain();
        if (!mapping.open(true)) {
            if (wrist_feed) {
                wrist_reset(false);
                wrist_feed = false;
            }
            return;
        }
        kja_vfx_request request{};
        request.flags =
            active ? (KJA_VFX_ACTIVE | saber_flags | (wrist_active ? kja_wristvis233::request_flag : 0u)) : 0;
        request.qpc = kja_vfx::clock();
        request.epoch = epoch;
        request.player_id = actor;
        request.revision = equipment.revision;
        request.area_id = area;
        kja_vfx::write(mapping.data->request, request);
        if (!active) {
            fp_pending.clear();
            return;
        }
        if (kja_shootbash53::relay.enabled) kja_shootbash53::relay.mapping.open(true);
        prewarm(equipment); // before any shot/event dispatch on Live/equip transitions
        if (!kja_vfx::read(mapping.data->ring, snapshot)) return;
        if (!kja_vfx::fresh(snapshot.qpc) || snapshot.epoch != epoch) {
            kja_shootbash53::relay.reset();
            if (wrist_feed) {
                wrist_reset(false);
                wrist_feed = false;
            }
            return;
        }
        if (session != snapshot.session) {
            kja_shootbash53::relay.reset();
            if (wrist_reset) wrist_reset(true);
            wrist_feed = false;
            fp_pending.clear();
            for (auto& v : visuals)
                if (v.fp_pending) {
                    v.fp_pending = false;
                    v.ended = true;
                }
            session = snapshot.session;
            cursor = snapshot.head;
            return;
        }
        const auto prior_lost = lost;
        uint32_t n = kja_vfx_available(&snapshot, &cursor, &lost);
        if (lost != prior_lost || snapshot.count > KJA_VFX_CAPACITY) kja_shootbash53::relay.reset();
        if (wrist_active && (lost != prior_lost || snapshot.count > KJA_VFX_CAPACITY)) wrist_reset(false);
        wrist_feed = wrist_active;
        for (uint32_t i = 0; i < n; ++i) {
            const auto& e = snapshot.events[(++cursor) % KJA_VFX_CAPACITY];
            if (e.sequence != cursor || e.epoch != epoch || !kja_vfx::fresh(e.qpc) || !kja_vfx_valid(&e)) {
                ++rejected;
                kja_shootbash53::relay.reset();
                continue;
            }
            if (kja_wristvis233::tagged(e)) {
                if (wrist_active) wrist_event(e);
                ++consumed;
                continue;
            }
            event(e, equipment, cc);
            ++consumed;
            kja_shootbash53::relay.observe(e, snapshot.session, actor, area);
            if (mines_observe) mines_observe(e, equipment.player_id, epoch);
        } // (pure bookkeeping, own SEH)
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        auto now = kja_vfx::clock();
        for (auto& v : visuals)
            if (v.id) {
                double age = double(now - v.qpc) / frequency.QuadPart;
                if (age > .2 || (v.hitscan && age > .06) ||
                    (v.ended && double(now - v.born) / frequency.QuadPart > .06)) {
                    destroy(v.native_id);
                    v = {};
                    continue;
                }
                if (auto p = projectile(v.native_id)) {
                    float dt = float(age < .1 ? age : .1);
                    kja_vec3 pos{v.pos.x + v.velocity.x * dt, v.pos.y + v.velocity.y * dt, v.pos.z + v.velocity.z * dt};
                    position(p, pos);
                    direction(p, v.velocity);
                    at<uint32_t>(p, 0x120) = 250;
                }
            }
    }
    void tick(bool active, const kja_loadout& equipment) {
        __try {
            update(active, equipment);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
            enabled = false;
            kja_shootbash53::relay.reset();
            if (wrist_reset) wrist_reset(false);
            wrist_feed = false;
            wrist_active = false;
            if (mapping.valid()) {
                kja_vfx_request off{};
                off.qpc = kja_vfx::clock();
                off.epoch = ++epoch;
                kja_vfx::write(mapping.data->request, off);
            }
        }
    }
};
}
