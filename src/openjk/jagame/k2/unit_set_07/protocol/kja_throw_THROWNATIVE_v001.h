/* THROWNATIVE v001 (Claude workflow, 2026-10-04): additive v1.4 saber-throw capability, K2 -> JA only.
 *
 * Director 2026-10-04: "the lightsaber throw is still not gated behind the force power ... we should have kotor's
 * native lightsaber throw behavior happen at the targeted enemy".
 *
 * Where it lives. Every reserved word of both v1 blocks is owned: EQ12 K2 reserved[0..25] / JA [0..19], DLG01 K2
 * [26..29] / JA [20..30], ST01 JA [31] plus loadout.flags bits (a flags change would also bump the EQ12 revision and
 * make JA re-apply equipment), IT01 kja_shared.reserved0[0..9]; CB01/VFX01/FP01/FP02 use their own mappings. The v1
 * entity table (kja_k2_block.entity_count / entities[64], the never-built "M0 stretch goal") is written by nobody
 * except as zeros and read by nobody. This record uses ONLY its last slot, entities[63] (32 bytes = one kja_entity);
 * entity_count stays 0. A future v1 entity mirror must keep entity_count <= 63 or move this record.
 * The K2 block seqlock covers it. No pointers. A missing tag (an older K2 bridge) means "throw denied": JA fails closed.
 *
 * Overlap with FP02 (pending card): FP02 publishes the same acquisition rows (4/49, native 0x006BD9C0 with
 * affordable=0) in its separate Force mapping and gates WP_SaberLaunch with KJA_ForceAllowed(). When FP02 is
 * integrated, kja_throw_ja_may_launch() is the single predicate to AND into (or replace) KJA_ForceAllowed(FP_SABERTHROW).
 */
#ifndef KJA_THROW_THROWNATIVE_V001_H
#define KJA_THROW_THROWNATIVE_V001_H
#include "kja_protocol.h"
#include <stddef.h>
#include <string.h>

#define KJA_THROW_TAG  0x31304e54u               /* "TN01" */
#define KJA_THROW_SLOT (KJA_MAX_ENTITIES - 1)     /* entities[63] */
#define KJA_THROW_SPELL_BASIC    49u              /* spells.2da FORCE_POWER_LIGHT_SABER_THROW (TSL, as installed) */
#define KJA_THROW_SPELL_ADVANCED 4u               /* spells.2da FORCE_POWER_LIGHT_SABER_THROW_ADVANCED */

enum kja_throw_mode { KJA_THROW_MODE_UNGATED = 0, KJA_THROW_MODE_GATE = 1, KJA_THROW_MODE_NATIVE = 2 };

enum kja_throw_flags {
    KJA_THROW_KNOWN    = 1u << 0, /* row 49 or 4 acquired by the K2 player (native GetSpellAcquired path, affordable=0) */
    KJA_THROW_CASTABLE = 1u << 1, /* KNOWN, payable now (native GetHasSpell path, affordable=1) and a lightsaber equipped */
    KJA_THROW_NATIVE   = 1u << 2, /* K2 casts its own Lightsaber Throw; JA must never launch a saber itself */
    KJA_THROW_BUSY     = 1u << 3, /* a native throw is queued or playing: JA holds attacks and movement */
    KJA_THROW_ADVANCED = 1u << 4, /* row 4 acquired (diagnostic) */
    KJA_THROW_UNGATED  = 1u << 5, /* throw_mode=0 test switch: K2 asks JA to behave as before (no gate) */
    KJA_THROW_FORCE_CAST = 1u << 6, /* Claude 2026-10-04: a native Force cast (F) is playing; JA keeps movement and plays a
                                       torso gesture on the rising edge (director: "cast while moving like in JKA") */
    KJA_THROW_FORCE_SELF = 1u << 7  /* with FORCE_CAST: the power targets the caster (heal/speed gesture) */
};
/* FCAST01 (Claude 2026-10-04): while KJA_THROW_FORCE_CAST is set, flags bits 16..27 = spells.2da row (0xFFF unknown) and
   `target` = K2 id of the cast target (0x7f000000 self/none). Older JA ignores both; JA never reads THROWNATIVE's
   diagnostic target. Additive, no ABI change. */
#define KJA_THROW_FORCE_SPELL_SHIFT 16u
#define KJA_THROW_FORCE_SPELL_MASK  0x0FFF0000u

typedef struct kja_throw_state {
    uint32_t tag;        /* KJA_THROW_TAG */
    uint32_t flags;      /* kja_throw_flags */
    uint32_t spell;      /* row K2 would cast now (4 or 49), 0 = none */
    uint32_t sequence;   /* +1 per native cast request */
    uint32_t target;     /* K2 object id of the last native throw target (0x7f000000 = none) */
    int32_t  result;     /* last request: 1 queued, 0 refused by the bridge's own checks, -1 fault/none */
    uint32_t busy_ms;    /* remaining native-throw window in game (unpaused) milliseconds */
    uint32_t mode;       /* kja_throw_mode */
} kja_throw_state;

static inline void kja_put_throw(kja_k2_block* b, const kja_throw_state* s) {
    memcpy(&b->entities[KJA_THROW_SLOT], s, sizeof(*s));
}
static inline kja_throw_state kja_get_throw(const kja_k2_block* b) {
    kja_throw_state s;
    memcpy(&s, &b->entities[KJA_THROW_SLOT], sizeof(s));
    if (s.tag != KJA_THROW_TAG) memset(&s, 0, sizeof(s));
    return s;
}
/* May JA launch its own saber (WP_SaberLaunch thrown=qtrue) this frame? Fails closed for an old/absent K2 peer. */
static inline int kja_throw_ja_may_launch(const kja_throw_state* s) {
    if (s->tag != KJA_THROW_TAG) return 0;
    if (s->flags & KJA_THROW_UNGATED) return 1;
    return (s->flags & KJA_THROW_CASTABLE) && !(s->flags & KJA_THROW_NATIVE);
}
static inline uint32_t kja_throw_force_spell(const kja_throw_state* s) {
    return (s->tag == KJA_THROW_TAG && (s->flags & KJA_THROW_FORCE_CAST))
        ? (s->flags & KJA_THROW_FORCE_SPELL_MASK) >> KJA_THROW_FORCE_SPELL_SHIFT : 0xFFFu;
}
static inline int kja_throw_busy(const kja_throw_state* s) {
    return s->tag == KJA_THROW_TAG && (s->flags & KJA_THROW_BUSY) != 0;
}
/* JA input policy for a saber wielder, pure for offline tests. alt/attack are the usercmd button bits; throwable is
 * JKA's own PM_SaberThrowable() (a lone alt attack throws the saber; otherwise it is the staff/no-throw kick,
 * PM_CheckAltKickAttack). Returns 1 when the lone alt attack must be dropped:
 *   throwable saber: the JKA throw IS the K2 power, so drop unless JA may launch (gate; never in native mode);
 *   kick saber:      keep the JKA kick unless K2 casts its native throw on this button (NATIVE and CASTABLE).
 * attack+alt (katas) is never touched, and a saber already in flight keeps its alt-attack hold so a legitimately
 * thrown saber is not snapped back. (Verification v001: v001 dropped staff kicks too.) */
static inline int kja_throw_drop_alt(const kja_throw_state* s, int alt, int attack, int in_flight, int throwable) {
    if (!alt || attack || in_flight) return 0;
    if (throwable) return !kja_throw_ja_may_launch(s);
    return s->tag == KJA_THROW_TAG && (s->flags & KJA_THROW_NATIVE) != 0 && (s->flags & KJA_THROW_CASTABLE) != 0;
}

#ifdef __cplusplus
static_assert(sizeof(kja_throw_state) == sizeof(kja_entity) && sizeof(kja_throw_state) == 32, "TN01 fills one v1 entity slot");
static_assert(offsetof(kja_k2_block, entities) + KJA_THROW_SLOT * sizeof(kja_entity) == 2292, "TN01 K2 offset");
static_assert(offsetof(kja_k2_block, reserved) == 2332, "v1.1 reserved offset unchanged");
static_assert(sizeof(kja_shared) == 2832 && sizeof(kja_k2_block) == 2456 && sizeof(kja_ja_block) == 312, "v1 ABI unchanged");
#endif
#endif
