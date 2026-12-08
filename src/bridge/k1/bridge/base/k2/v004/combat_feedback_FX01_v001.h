#pragma once
// Offline-built; live qualification pending. Defender feedback for JA contacts after K2's own d20 roll: reaction
// animation, clash sparks/sounds, impact VFX/sounds and pain grunts, using the same native calls a K2 combat round
// uses. Evidence and per-address confidence.
//
// Contract (same as CB01): call on the game thread only, after the constructed round has been restored and after every
// ApplyEffect. Re-resolve every pointer per call (done below). Everything runs under SEH. Integration would copy this
// file to k2/v004/ (include paths below assume that location).
//
//  - All calls match (arg counts from ret 0x14/0x10/0x28/0xc/8/4).
//  - FIXED: reaction gate. Native 0x00770310 queues the target reaction only while the target's CURRENT anim is Looping
//    (0x007ef500, column global 0xa0fe24 = animations.2da "Looping", set in 0x006eb670). The sketch now requires that
//    too (the Attack-flag test stays as a belt-and-braces check).
//  - FIXED: 0x007ed910 returns 1.0 (not 0) when the creature has no anim base (+0x68 == 0); now guarded.
//  - FIXED: wield 10 is chosen when the defender wield is 8 and the ATTACKER has feat 0xcf (0x0076fb50 runs on the
//    attacker; 0x0076d590 caches that feat at anim base +0xd4). The old case 10 was unreachable.
//  - CORRECTED comments: gNd1 lengths are 0.233-0.433 s; native generic attacks do not use gNd1 for most wields;
//    defender clash0/1 is a design choice (native HitParry plays parry0/1); blaster hits already get native VFX 4024
//    through CB01's extra-effect list (0x006e2cd0).
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "feedback_policy_FX01_v001.h"
#include "kja_slice_SLICE01_v001.h"
#include "combat_policy_COMBAT01_v002.h"
#include "combat_policy_COMBAT02_v001.h"
#include "combat_native_CB01_v001.h"
#include "vfx_native_VFX01_v003.h"

namespace kja_fb {
template <class T> inline T& at(uintptr_t p, size_t o = 0) {
    return *reinterpret_cast<T*>(p + o);
}
template <class F> inline F vf(uintptr_t obj, size_t off) {
    return reinterpret_cast<F>(at<uintptr_t>(at<uintptr_t>(obj), off));
}

// native layout
struct ExoString {
    const char* text;
    uint32_t length;
}; // CExoString {char*,len}; 0x007335f0 copies it
struct ResRef {
    char name[16];
}; // built by 0x00710840
struct FakeAttack {
    uint8_t raw[0x48];
}; // client attack data (0x00764320 size 0x48).
// 0x00772020 reads only +0x0c result(u8), +0x14 target client id(u32), +0x20 ranged(u32), +0x28 attack type(u8).
// 0x007711f0 reads only +0x20 and +0x28. Zero the rest.
inline void fake(FakeAttack& f, uint8_t result, uint32_t target_cid, uint8_t attack_type) {
    memset(&f, 0, sizeof f);
    at<uint8_t>(uintptr_t(&f), 0x0c) = result;
    at<uint32_t>(uintptr_t(&f), 0x14) = target_cid;
    at<uint32_t>(uintptr_t(&f), 0x20) = 0;
    at<uint8_t>(uintptr_t(&f), 0x28) = attack_type;
}

using SetAnimS = void(__thiscall*)(uintptr_t, uint32_t);     // server creature vt+0x7c = 0x0056d350
using GetObjC = uintptr_t(__thiscall*)(uintptr_t, uint32_t); // 0x0073f4d0 client object by client id
using AsCre = uintptr_t(__thiscall*)(uintptr_t);             // client vt+0x2c (creature 0x0099ee14: return this)
using QueueAnim = void(__thiscall*)(uintptr_t, uint32_t, uint32_t, float, void*,
                                    uint32_t);           // 0x007efc40 (anim,ms,speed,attack,delayMs)
using AnimLen = float(__thiscall*)(uintptr_t, uint32_t); // 0x007ed910 -> ms (x87 ST0); 0 if model lacks the anim
                                                         // (0x004e3a20 writes -1.0, 0x00860610 maps
                                                         // <=0 to 0); 1.0 if +0x68==0
using AnimFlag = int(__thiscall*)(uintptr_t, uint32_t); // 0x007ef880 "Attack", 0x007ef7f0 "Parry", 0x007ef500 "Looping"
                                                        // (all: xor eax,eax; setne al; ret 4)
using HitSound = int(__thiscall*)(uintptr_t, FakeAttack*, int); // 0x00772020 (ECX attacker client creature)
using HitVfx = int(__thiscall*)(uintptr_t, int, FakeAttack*, const float*, const ExoString*); // 0x007711f0 (ECX target)
using AreaVfx = int(__thiscall*)(uintptr_t, uint32_t, float, float, float); // 0x007a7ac0 (ECX client area)
using SoundSet = void(__thiscall*)(uintptr_t, uint32_t, int);               // 0x00765aa0 (13/14 pain grunts)
using Sound3D = int(__thiscall*)(uintptr_t, const ResRef*, float, float, float, float, uint32_t, uint32_t, uint32_t,
                                 float, float);                                 // 0x0070ba90
using MakeRef = void(__thiscall*)(ResRef*, const char*);                        // 0x00710840
using Cell2DA = int(__thiscall*)(uintptr_t, int, const ExoString*, ExoString*); // 0x0071b1d0 C2DA string cell
using ExoFree = void(__thiscall*)(ExoString*);                                  // 0x00733780
using SlotItem = uint32_t(__thiscall*)(uintptr_t, uint32_t);                    // 0x0076e610 creature slot -> item id
using ItemC = uintptr_t(__thiscall*)(uintptr_t, uint32_t);                      // 0x0073f530 client item by id
using BaseRow = uintptr_t(__thiscall*)(uintptr_t);                // 0x006d6e30 item -> baseitems row struct
using Deflect = int(__thiscall*)(uintptr_t, uintptr_t, int, int); // 0x006e2410 (ECX attacker; target,1,hand)

enum : uint32_t { SRV_DODGE = 0x271b, SRV_PARRY = 0x271c, SRV_DAMAGE = 0x271e }; // 0x006e0410 per result group
enum : uint32_t {
    VFX_SPARKS_LARGE = 4003,
    VFX_SPARKS_SABER = 4004,
    VFX_PARRY_METAL = 4011,
    VFX_BLASTER_DEFLECT = 4023,
    VFX_BLASTER_IMPACT = 4024
}; // visualeffects.2da row LABELS
constexpr uint32_t INVALID = 0x7f000000u;

// lookups
inline uintptr_t client() {
    auto app = at<uintptr_t>(0xa1b4a4);
    return app ? at<uintptr_t>(app, 4) : 0;
}
inline uint32_t cid(uint32_t server_id) {
    return server_id == INVALID ? INVALID : (server_id | 0x80000000u);
} // 0x00798160
inline uintptr_t ccreature(uint32_t server_id) {
    auto c = client();
    if (!c) return 0;
    auto o = reinterpret_cast<GetObjC>(0x73f4d0)(c, cid(server_id));
    return o ? vf<AsCre>(o, 0x2c)(o) : 0;
}
inline kja_vec3 cpos(uintptr_t cc) {
    return at<kja_vec3>(cc, 0x24);
} // read by 0x00772020 / 0x007631d0
inline uintptr_t animbase(uintptr_t cc) {
    return at<uintptr_t>(cc, 0x68);
} // 0x007ed830
inline uint8_t wield(uintptr_t cc) {
    auto b = animbase(cc);
    return b ? at<uint8_t>(b, 0xc5) : 8;
} // written by 0x0076d590
inline uint16_t current_anim(uintptr_t cc) {
    return at<uint16_t>(cc, 0x48);
} // 0x007ed7d0
inline uint8_t queued(uintptr_t cc) {
    return at<uint8_t>(cc, 0x60);
} // 0x007efc40 queue count
inline uintptr_t weaponsounds() {
    auto r = at<uintptr_t>(0xa1b4d0);
    r = r ? at<uintptr_t>(r, 0x130) : 0;
    return r ? at<uintptr_t>(r, 0x64) : 0;
} // 0x00771e84

// sound helpers (mirror 0x00771d40 / 0x00772020)
inline bool play3d(const char* resref, const kja_vec3& p) {
    auto s = at<uintptr_t>(0xa1b494);
    if (!s || !resref || !*resref) return false;
    ResRef r{};
    reinterpret_cast<MakeRef>(0x710840)(&r, resref);
    // Same constants as the native weapon sounds: 1.5f, channel 15, 0, 0, 0.0f, pitch 0.
    return reinterpret_cast<Sound3D>(0x70ba90)(s, &r, p.x, p.y, p.z, 1.5f, 15, 0, 0, 0.f, 0.f) != 0;
}
inline int weapon_row(uintptr_t cc, bool left) {
    // Native two-handed wield 3 always uses the right-hand item.
    uint32_t item = reinterpret_cast<SlotItem>(0x76e610)(cc, left && wield(cc) != 3 ? 0x20 : 0x10);
    if (item == INVALID) return 0; // INFERRED: 'Unarmed'; native first asks appearancesndset.Weapon
    auto ci = reinterpret_cast<ItemC>(0x73f530)(client(), item);
    if (!ci) return -1;
    auto b = reinterpret_cast<BaseRow>(0x6d6e30)(ci);
    return b ? at<uint8_t>(b, 0x8c) : -1; // baseitems.weaponmattype
}
inline bool weapon_sound(uintptr_t cc, bool left, const char* base, int variants, const kja_vec3& where,
                         bool unarmed = false) {
    int row = unarmed ? 0 : weapon_row(cc, left);
    auto t = weaponsounds();
    if (row < 0 || !t) return false;
    char col[24];
    sprintf_s(col, "%s%d", base, variants > 1 ? rand() % variants : 0);
    ExoString key{col, uint32_t(strlen(col))}, val{nullptr, 0};
    char res[17]{};
    bool ok = false;
    if (reinterpret_cast<Cell2DA>(0x71b1d0)(t, row, &key, &val) && val.text) {
        size_t n = strnlen(val.text, 17);
        if (n && n < 17) {
            memcpy(res, val.text, n);
            ok = kja_vfx_resref(res) != 0;
        }
    }
    reinterpret_cast<ExoFree>(0x733780)(&val);
    return ok && play3d(res, where);
}

// Value-only contact; no pointer survives a frame or an ApplyEffect callback.
struct Contact {
    uint32_t attacker, target, hand, kind, item_id, base_item, generation;
    kja_vec3 point;
    int result;
    bool posed = false, slice = false;
    uint32_t audio_token = 0;
}; // JA-posed defender (owned NPC / player): no client reaction animation
struct Runtime {
    Config cfg;
    Cooldowns cooldown;
    DWORD game_thread = 0;
    uint32_t epoch = 0;
    bool slice_enabled = false, slice_faulted = false;
    // The established FX01 AreaVfx adapter, at the accepted contact in K2 metres. No animation-base, model-part, alive,
    // cooldown or cfg.enabled gate: creatures, headless bodies, posed NPCs and killing hits use the same route.
    int slice_body(const kja_vec3& point, uint32_t attacker, uint32_t target, uint32_t area_id) {
        const auto srv = kja_cb_native::server();
        if (!srv) return 0;
        const auto sa = kja_cb_native::creature(srv, attacker);
        if (!sa || at<uint32_t>(sa, 0x90) != area_id) return 0;
        const auto ac = ccreature(attacker), tc = ccreature(target);
        if (!ac) return 0;
        const auto area = at<uintptr_t>(ac, 0x20);
        if (!area || (tc && at<uintptr_t>(tc, 0x20) != area)) return 0;
        return reinterpret_cast<AreaVfx>(0x7a7ac0)(area, VFX_SPARKS_SABER, point.x, point.y, point.z) != 0 ? 1 : 0;
    }
    uint32_t slice(const kja_vec3& point, uint32_t attacker, uint32_t target, uint32_t area_id, uint32_t session,
                   uint32_t sequence, int result) {
        if (!slice_enabled || GetCurrentThreadId() != game_thread) return 0;
        if (!kja_slice::finite(point.x) || !kja_slice::finite(point.y) || !kja_slice::finite(point.z)) return 0;
        int visual = -1;
        if (!slice_faulted) {
            __try {
                visual = slice_body(point, attacker, target, area_id);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                slice_faulted = true;
            }
        }
        const uint32_t receipt = kja_slice::cue(sequence);
        if (diag)
            diag(
                "SLICE01 mark session=%u seq=%u attacker=%08x target=%08x result=%d point=(%.3f,%.3f,%.3f) visual=%d audio=verdict_pending variant=%u",
                session, sequence, attacker, target, result, point.x, point.y, point.z, visual,
                kja_slice::sound(receipt));
        return receipt; // Candidate fallback cue; the accepted contact can select native audio.
    }
    void (*saber_contact)(kja_vec3, uint32_t, unsigned, unsigned) = nullptr; // Classified K2 defense, value copies only
    bool (*parry_audio)(const Contact&) = nullptr;                           // False retains both retail sounds
    bool combat02_body_impact_audio = true;
    bool combat01_impact_audio_owner = false;  // default OFF
    bool (*projectile_audio_live)() = nullptr; // sampled on guarded game thread; nullptr keeps legacy feedback
    uint32_t combat01_audio_deferred = 0;
    bool faulted = false;
    uint32_t faults = 0, played = 0, skipped = 0, effects = 0, sounds = 0;
    uint32_t reasons[unsigned(Gate::Count)]{};
    void (*diag)(const char*, ...) = nullptr;
    void scope(uint32_t e) {
        if (e != epoch) {
            epoch = e;
            cooldown.reset();
        }
    }
    void body(const Contact& k, uint32_t area_id, bool& native_saber_audio) {
        // All damage/effects and CB02 server state/aggro have finished before entry.
        const auto srv = kja_cb_native::server();
        if (!srv) return;
        const auto st = kja_cb_native::creature(srv, k.target), sa = kja_cb_native::creature(srv, k.attacker);
        if (!st || !sa || at<uint32_t>(st, 0x90) != area_id || at<uint32_t>(sa, 0x90) != area_id) return;
        kja_loadout load{};
        if (!kja_equip::read(sa, k.attacker, load) ||
            (k.item_id != KJA_ITEM_NONE && (k.hand ? load.left : load.right).object_id != k.item_id))
            return;
        const bool alive = kja_cb_native::hp(st) > 0;
        const auto tc = ccreature(k.target), ac = ccreature(k.attacker);
        if (!tc || !ac || !at<uintptr_t>(tc, 0x20) || at<uintptr_t>(tc, 0x20) != at<uintptr_t>(ac, 0x20)) return;
        const auto targetBody =
            kill364::inContact && kill364::contact.id == k.target ? kill364::contact : kill364::resolve(k.target);
        const auto sourceBody = kill364::resolve(k.attacker);
        auto hitBodiesCurrent = [&]() {
            if (targetBody.actor == st && sourceBody.actor == sa && targetBody.client == tc &&
                sourceBody.client == ac && (!targetBody.generation || targetBody.generation == k.generation) &&
                kill364::current(targetBody) && kill364::same_client(sourceBody, kill364::resolve(k.attacker)))
                return true;
            kill364::refused("surface_feedback", targetBody, "body_changed");
            return false;
        };
        const uint8_t w = reaction_wield(wield(tc), animbase(ac) && at<uint32_t>(animbase(ac), 0xd4) != 0);
        const Outcome o = classify(k.result, k.kind, w);
        if (o == Outcome::None) return;
        const auto area = at<uintptr_t>(tc, 0x20);
        const bool unarmed = k.item_id == KJA_ITEM_NONE;
        const uint8_t type = unarmed ? 7 : (k.hand ? 2 : 1);
        const uint64_t now = GetTickCount64();
        GateInput input{alive, animbase(tc) != 0, false, false, queued(tc)};
        // No base -> AnimLen returns a misleading 1.0, so query neither length nor flags.
        if (input.alive && input.has_base) {
            const uint16_t anim = current_anim(tc);
            input.attacking = reinterpret_cast<AnimFlag>(0x7ef880)(tc, anim) != 0;
            input.looping = reinterpret_cast<AnimFlag>(0x7ef500)(tc, anim) != 0;
        }
        Gate reason = gate(input, cooldown.cooling(k.target, k.generation, now) ||
                                      !cooldown.available(k.target, k.generation, now));
        Choice choice{};
        // Shield presentation has no qualified native adapter yet; do not invent a parry.
        if (o == Outcome::Shield) reason = Gate::Unsupported;
        if (reason == Gate::Played) {
            choice = choose(o, w, cfg, [&](uint16_t anim) { return reinterpret_cast<AnimLen>(0x7ed910)(tc, anim); });
            if (!choice.ms)
                reason = Gate::NoAnim;
            else {
                if (!k.posed && !hitBodiesCurrent()) return;
                if (!k.posed)
                    reinterpret_cast<QueueAnim>(0x7efc40)(tc, choice.anim, choice.ms, choice.speed, nullptr, 0);
                cooldown.commit(k.target, k.generation, now, cfg.cooldown_ms);
                ++played;
            }
        }
        if (reason != Gate::Played) ++skipped;
        ++reasons[unsigned(reason)];
        if (cfg.debug && diag)
            diag("fx: %s target=%u anim=%u ms=%u gate=%s faults=%u", outcome_name(o), k.target, choice.anim, choice.ms,
                 gate_name(reason), faults);
        FakeAttack f;
        if (saber_contact && (o == Outcome::Parry || o == Outcome::Deflect)) {
            kja_loadout defender{};
            if (kja_equip::read(st, k.target, defender)) {
                const auto& blade = kja_vfx_saber(defender.right.weapon_class) ? defender.right : defender.left;
                if (kja_vfx_saber(blade.weapon_class))
                    saber_contact(k.point, k.target, blade.color, o == Outcome::Parry ? 1u : 2u);
            }
        }
        switch (o) {
            case Outcome::Hit:
                if (k.kind != KJA_CB_BLASTER) {
                    fake(f, uint8_t(k.result), cid(k.target), type);
                    if (!k.slice) { // SLICE01 owns its contact visual.
                        if (!hitBodiesCurrent()) return;
                        const auto a = cpos(ac), t = cpos(tc);
                        const float dir[3] = {a.x - t.x, a.y - t.y, a.z - t.z};
                        const ExoString node{"impact", 6};
                        effects += reinterpret_cast<HitVfx>(0x7711f0)(tc, 1, &f, dir, &node) != 0;
                    }
                    if (!hitBodiesCurrent()) return;
                    // Both endpoints are validated creatures. Keep the weapon family and select its ordinary body cue even
                    // when the target wears metal.
                    const bool accepted = weapon_sound(ac, k.hand != 0, "leather", 2, cpos(ac), unarmed);
                    native_saber_audio = accepted && k.kind == KJA_CB_SABER;
                    sounds += accepted;
                    kill364::mark("weapon_body_audio_returned");
                    if (diag)
                        diag(
                            "K1COMBAT01 audio event=weapon_body seq=%u attacker=%08x target=%08x kind=%u hand=%u native_return=%d",
                            k.audio_token, k.attacker, k.target, k.kind, k.hand, int(accepted));
                } else {
                    // Native damage extras already supply 4024. Only ammo sound belongs here.
                    kja_vfx_ammo ammo{};
                    const bool external = projectile_audio_live && projectile_audio_live();
                    if (kja_combat02::feedback_body_impact(combat02_body_impact_audio, combat01_impact_audio_owner,
                                                           external)) {
                        if (kja_vfx_native::ammo(k.base_item, 0, ammo)) sounds += play3d(ammo.impact, k.point);
                    } else {
                        ++combat01_audio_deferred;
                        if (cfg.debug && diag && combat01_audio_deferred <= 16)
                            diag("COMBAT01 impact audio owner=vfx01 deferred=%u", combat01_audio_deferred);
                    }
                }
                if (should_pain(alive, false, cfg.pain_percent, unsigned(rand())) && hitBodiesCurrent()) {
                    reinterpret_cast<SoundSet>(0x765aa0)(tc, 13u + uint32_t(rand() & 1), 1);
                    ++sounds;
                }
                break;
            case Outcome::Parry:
                if (!choice.cinematic) {
                    effects += reinterpret_cast<AreaVfx>(0x7a7ac0)(area, VFX_PARRY_METAL, k.point.x, k.point.y,
                                                                   k.point.z) != 0;
                    if (!parry_audio || !parry_audio(k)) {
                        sounds += weapon_sound(ac, k.hand != 0, "parry", 2, cpos(ac));
                        // SABER_FEEL S2: native HitParry plays defender parry0/1, not blade-lock clash.
                        sounds += weapon_sound(tc, false, "parry", 2, cpos(tc));
                    }
                }
                break;
            case Outcome::Deflect:
                // Synchronize the cue with the accepted bolt turn.
                if (!kja_blaster13n_hook::deflect_owner || !kja_blaster13n_hook::deflect_owner(k.attacker)) {
                    effects += reinterpret_cast<AreaVfx>(0x7a7ac0)(area, VFX_BLASTER_DEFLECT, k.point.x, k.point.y,
                                                                   k.point.z) != 0;
                    sounds += kja_vfx_native::deflection_sound(k.point, k.audio_token);
                }
                break;
            default: break;
        }
    }
    bool play(const Contact& k, uint32_t area_id) {
        if (!cfg.enabled || faulted || GetCurrentThreadId() != game_thread) return false;
        bool native_saber_audio = false;
        __try {
            body(k, area_id, native_saber_audio);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
            ++faults;
            if (diag) diag("fx: fault target=%u faults=%u; feedback latched off", k.target, faults);
        }
        return native_saber_audio;
    }
};
inline Runtime runtime;
} // namespace kja_fb
