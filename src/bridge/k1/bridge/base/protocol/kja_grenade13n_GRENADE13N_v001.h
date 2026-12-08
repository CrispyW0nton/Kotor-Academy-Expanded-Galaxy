//  Kotor Academy hand grenades: constants and small functions shared by the game bridge and the Jedi Academy side.
// The knobs travel in three spare words of the aim message: [0] = magic | flags, [1] = fuse in ms, [2] = how long an enemy's
// wind-up may wait. A side that does not know them sees zero and keeps its plain grenade. Throw speed, lift and minimum
// charge are Jedi Academy's own thermal detonator values (OpenJK, GPLv2: TD_VELOCITY, TD_MIN_CHARGE).
#ifndef KJA_GRENADE13N_GRENADE13N_V001_H
#define KJA_GRENADE13N_GRENADE13N_V001_H
#include <stdint.h>
#include <math.h>
namespace kja_grenade13n {
constexpr uint32_t WordMagic = 0x47310000u, MagicMask = 0xffff0000u;
enum Flag : uint32_t {
    F_ON = 1u,           /* the bridge sends grenade knobs */
    F_CHARGE_SPEED = 2u, /* the aim's power is a held charge: speed = Speed x charge */
    F_BOUNCE = 4u,       /* bounces, rolls and rests until a body hit or the fuse */
    F_NPC_HOLD = 8u      /* an enemy's wind-up waits through a short refusal */
};
constexpr uint32_t ChargeMs = 900u, FuseMs = 3500u;
constexpr float MinStrength = .15f, Speed = 900.f, Lift = 120.f;
constexpr float ReleaseS =
    .82f; /* throwgren: the hand comes over the head this far into the clip (measured on the clip) */
inline bool valid(uint32_t word) {
    return (word & (MagicMask | F_ON)) == (WordMagic | F_ON);
}
inline float clamp01(float v) {
    return fminf(1.f, fmaxf(0.f, v));
}
// Charge of a throw held this long: rises fast first, then eases into full. Never below the shortest toss.
inline float strength(uint32_t held_ms, uint32_t charge_ms, float shortest) {
    const float t = clamp01(float(held_ms) / float(charge_ms ? charge_ms : ChargeMs)), eased = t * (2.f - t),
                floor = clamp01(shortest);
    return floor + (1.f - floor) * eased;
}
inline float speed(float charge, float type_scale) {
    return clamp01(charge) * Speed * type_scale;
}
// What is left of the fuse after holding past full charge; always enough to leave the hand.
inline int fuse_after_cook(uint32_t fuse_ms, uint32_t cook_ms) {
    const int left = int(fuse_ms) - int(cook_ms < 4000u ? cook_ms : 4000u);
    return left > 250 ? left : 250;
}
inline int npc_fuse(uint32_t fuse_ms, int flight_ms) {
    const int landed = flight_ms + 250;
    return int(fuse_ms) > landed ? int(fuse_ms) : landed;
}
// Fuse light, 0.12..1: one sharp flash per beat; the beat speeds up steadily from 2 to 10 a second as the fuse runs
// out.
inline float glow(uint32_t since_ms, uint32_t fuse_ms) {
    const float total = fuse_ms ? float(fuse_ms) * .001f : 1.f, t = fminf(float(since_ms) * .001f, total),
                u = t / total;
    const float beats = 2.f * t + total * (8.f / 3.f) * u * u * u; /* integral of 2 + 8 u^2 */
    const float phase = beats - floorf(beats);
    return .12f + .88f * expf(-5.f * phase);
}
}
#endif
