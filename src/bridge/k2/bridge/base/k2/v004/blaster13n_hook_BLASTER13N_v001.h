#pragma once
// Seams between VFX01 / CB01 and the BLASTER13N presentation (blaster13n_feel_BLASTER13N_v001.inl). All null = bridge
// 071 behaviour exactly. Game thread only. Observers: no roll, damage, target, JA state or VFX01 decision changes.
#include <cstdint>
namespace kja_blaster13n_hook {
inline bool (*exact_verdict)(uint32_t session, uint32_t epoch, uint32_t sequence, uint32_t attacker, uint32_t target,
                             const kja_vec3&, int result, int damage, bool killed) = nullptr;
// FX01 defers only while the matching END presenter owns this shooter.
inline void (*death_cue)(uint32_t, uint32_t, uint32_t, const kja_vec3&) = nullptr;
inline void (*prefire_glint)(const kja_vec3&, uint32_t) = nullptr;
inline bool (*deflect_owner)(uint32_t attacker) = nullptr;
// VFX01 FIRE with a spawned K2 bolt (world path: fp=false; first-person prepared muzzle: fp=true). Origin/velocity in
// K2 metres.
inline void (*fire)(const kja_vfx_event&, const kja_vec3& origin, const kja_vec3& velocity, const char* bolt_model,
                    bool fp) = nullptr;
// VFX01 IMPACT (JA g_missile.cpp: a bolt hit world geometry or a non-combat entity); VFX01 has just played 4024 + the
// impact sound.
inline void (*impact)(const kja_vfx_event&, const kja_vfx_ammo&, const kja_vec3& velocity) = nullptr;
// VFX01 END (JA g_missile.cpp:516-518: a bolt touched a combat proxy, an owned NPC body or the player in combat; "FX01:
// K2 verdict owns proxy impacts; END retires the bolt without an early 4024"), before VFX01 retires the visual.
// Velocity = last MOVE velocity.
inline void (*end)(const kja_vfx_event&, const kja_vfx_ammo&, const kja_vec3& velocity) = nullptr;
// A blaster contact was presented. Result = K2 native result (1..10), 0 = TEMPO01 defended (not a HEAT01 echo), -2 =
// MESHCOLL01 triangle miss.
inline void (*verdict)(uint32_t attacker, uint32_t target, const kja_vec3& point, int result, int damage,
                       bool killed) = nullptr;
// CB01 accepted a damaging melee / unarmed contact on a droid body. Presentation only.
inline void (*droid_melee)(const kja_vec3& point, uint32_t seed, bool crit) = nullptr;
inline void (*gore62_melee)(const kja_vec3& point, uint32_t target, uint32_t weapon, uint32_t seed,
                            bool killed) = nullptr;
inline void (*b63_contact)(const kja_vec3& point, const kja_vec3& normal,
                           unsigned kind) = nullptr; // 1 body, 2 droid, 3 world
// DROIDLIVE53 cosmetic suppression bolt, with no CB01 or weapon command.
inline void (*droidlive53_miss)(uint32_t, uint32_t, const kja_equipped_weapon&, bool, const kja_vec3&, float,
                                unsigned) = nullptr;
}
