/* SPEED01 v001 (Claude 2026-10-04, research/force_speed_wf_v001/DESIGN.md + CHALLENGE corrections): additive v1.5
 * player movement word, K2 -> JA only. Director 2026-10-04: "the force speed buff isn't being applied when I cast it".
 * v1 = movement multiplier only (no JKA FP_SPEED, no FOV/camera effects).
 *
 * Where it lives. Every reserved word of both v1 blocks is owned (EQ12, DLG01, ST01, IT01) and entities[0..62] carry the
 * CM01/CAM01 proxies. THROWNATIVE's record in entities[63] (kja_throw_state, tag TN01) uses flags bits 0..7 and FCAST01
 * uses bits 16..27 (KJA_THROW_FORCE_SPELL_MASK). SPEED01 takes the free bits 8..15 and 28..31 of the same word (the
 * DESIGN's bits 8..31 would collide with FCAST01). The K2 bridge ORs them into the published record every frame after
 * kja_throw::tick and the FCAST01 block (THROWNATIVE republishes its private copy, so they never leak into it). No layout,
 * size or tag change: kja_shared stays 2832 bytes, protocol v1. The K2 block seqlock covers the word.
 *
 *   bits 8..15   factor x128       K2 GetMovementRateFactor(c,1) (0x00576610, native clamp .125..1.5) x 128, 16..255;
 *                                  values under 16 read as 1.0 (neutral)
 *   bit  28      KJA_SPEED_V       a SPEED01 v1 writer is present. Absent (older bridge): JA keeps today's behaviour.
 *   bits 29..30  tier              Force Speed power on the K2 player: 0 none, 1 Burst (spells.2da 8), 2 Knight (34),
 *                                  3 Master (37); rows from [kja] speed01_spells (data, rule 8)
 *   bit  31      reserved, 0; a set bit makes the v1 reader ignore the word (room for v2)
 * Every TN01 reader only bit-tests flags (CHALLENGE, confirmed); older JA builds ignore these bits.
 */
#ifndef KJA_SPEED_SPEED01_V001_H
#define KJA_SPEED_SPEED01_V001_H
#include "kja_throw_THROWNATIVE_v001.h"

#define KJA_SPEED_FACTOR_SHIFT 8u
#define KJA_SPEED_FACTOR_BITS  0xffu
#define KJA_SPEED_V            (1u << 28)
#define KJA_SPEED_TIER_SHIFT   29u
#define KJA_SPEED_TIER_BITS    0x3u
#define KJA_SPEED_MASK         0xF000FF00u   /* every SPEED01 bit */

/* K2 side. tier 0..3, factor = K2 movement rate factor. */
static inline uint32_t kja_speed_pack(uint32_t tier, float factor) {
    uint32_t p;
    if (factor != factor) factor = 1.f;                     /* NaN: neutral */
    if (factor < .125f) factor = .125f; else if (factor > 1.99f) factor = 1.99f;
    p = (uint32_t)(factor * 128.f + .5f);
    if (tier > 3u) tier = 3u;
    return KJA_SPEED_V | (tier << KJA_SPEED_TIER_SHIFT) | ((p & KJA_SPEED_FACTOR_BITS) << KJA_SPEED_FACTOR_SHIFT);
}
/* JA side. All readers fail neutral for an absent TN01 record or a pre-SPEED01 bridge. */
static inline int kja_speed_present(const kja_throw_state* s) {
    return s->tag == KJA_THROW_TAG && (s->flags & KJA_SPEED_V) != 0 && (s->flags & 0x80000000u) == 0;
}
static inline uint32_t kja_speed_tier(const kja_throw_state* s) {
    return kja_speed_present(s) ? (s->flags >> KJA_SPEED_TIER_SHIFT) & KJA_SPEED_TIER_BITS : 0u;
}
static inline float kja_speed_factor(const kja_throw_state* s) {
    uint32_t p;
    if (!kja_speed_present(s)) return 1.f;
    p = (s->flags >> KJA_SPEED_FACTOR_SHIFT) & KJA_SPEED_FACTOR_BITS;
    return p >= 16u ? (float)p / 128.f : 1.f;
}

#ifdef __cplusplus
static_assert((KJA_SPEED_MASK & 0xffu) == 0u, "SPEED01 never touches TN01 bits 0..7");
static_assert((KJA_SPEED_MASK & KJA_THROW_FORCE_SPELL_MASK) == 0u, "SPEED01 never touches FCAST01 bits 16..27");
static_assert(KJA_THROW_FORCE_SELF == 0x80u, "TN01 still ends at bit 7");
static_assert(sizeof(kja_throw_state) == 32, "TN01 record size unchanged");
#endif
#endif
