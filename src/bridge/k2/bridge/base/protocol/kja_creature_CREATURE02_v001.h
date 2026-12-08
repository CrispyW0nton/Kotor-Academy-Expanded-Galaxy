// The creature mapping "Local\KotorJABridge.creature.v1".
//
// SEPARATELY VERSIONED. The NPC v2 (kja_npc_ENEMY01_v002.h), pose v2 and combat v4 layouts stay FROZEN and untouched. A
// creature still occupies one of the 7 global NPC slots (creature slot i == npc grant slot i == pose v2 entity i+1);
// this mapping only carries the creature-specific records the frozen layouts have no room for.
//
// Capability handshake: each side publishes `version` and `caps` in its own block. A side uses the peer only when
// peer.version == KJA_CR_VERSION and (peer.caps & KJA_CR_CAPS_REQUIRED) == KJA_CR_CAPS_REQUIRED. Unknown profile ids
// are refused on both sides (kja_cr_profile_known). Both sides parse the SAME creature/attack rows; `rows_hash` (FNV-1a
// over the normalized rows) must match or JA refuses every creature slot (the creature then stays on native K2 AI,
// C20).
//
// Authority (C1): K2 owns d20, HP, damage, saves, status and death. JA owns movement intent, telegraph timing and 3D
// contact qualification. One qualified contact = one strike = at most one native K2 attack roll; a whiff sends nothing.
//
// Records:
//   K2 -> JA GRANT per slot identity, profile, model, scale, hull, H_tell, speeds, TEMPO A, seed
//   JA -> K2 INTENT per slot state, transform intent, clip request {clip id, duration}, cue requests, reservations
//   K2 -> JA ACK per slot acknowledged clip + phase (the owned transition's own cursor), creature/player status.
//                               TEMPO level, K2 HP-fraction bucket, reservation result
//   JA -> K2 STRIKE ring one qualified contact (identity, token, beat, clip/phase, contact point, expected item.
//                               per-strike effect {dc, fx_ms, kind})
//   K2 -> JA VERDICT ring rolled / miss / hit / crit / VF_TEMPO, damage, save, knockdown
// No pointers, no native bool, no size_t, no enum-typed fields: identical layout in the Win32 bridge and the x64 JA
// build. Coordinates are K2 metres, yaw is K2 radians, qpc values are QueryPerformanceCounter ticks.
#ifndef KJA_CREATURE_CREATURE02_V001_H
#define KJA_CREATURE_CREATURE02_V001_H
#include <stdint.h>
#include <stddef.h>
#include "kja_protocol.h" /* kja_vec3, KJA_STALE_MS, KJA_DEFAULT_UNITS_PER_METRE */

#define KJA_CR_NAME                                                                                                    \
    "Local\\EGTEST01_v002.KotorJABridge.creature.v1" /* + "." + KJA_TEST_SHM_SUFFIX when that env var is set */
#define KJA_CR_MAGIC 0x32305243u                     /* bytes 'C','R','0','2' */
#define KJA_CR_VERSION 3u  /* Grant reserved words carry side/target; SOULS04 segment/delay retained, sizes unchanged */
#define KJA_CR_SLOTS 7u    /* == KJA_NPC_SLOTS (static_assert where both headers meet) */
#define KJA_CR_STRIKES 16u /* JA -> K2 strike ring */
#define KJA_CR_VERDICTS 32u /* K2 -> JA verdict ring */
#define KJA_CR_CUES 2u      /* edge-triggered cue requests per intent */

enum kja_cr_caps {
    KJA_CR_CAP_PHASE = 1,
    KJA_CR_CAP_TOKEN = 2,
    KJA_CR_CAP_RESERVE = 4,
    KJA_CR_CAP_CUES = 8,
    KJA_CR_CAP_SPECIAL = 16,
    KJA_CR_CAP_STATUS = 32
};
#define KJA_CR_CAPS_REQUIRED (KJA_CR_CAP_PHASE | KJA_CR_CAP_TOKEN | KJA_CR_CAP_RESERVE)
#define KJA_CR_CAPS_V001                                                                                               \
    (KJA_CR_CAP_PHASE | KJA_CR_CAP_TOKEN | KJA_CR_CAP_RESERVE | KJA_CR_CAP_CUES | KJA_CR_CAP_SPECIAL |                 \
     KJA_CR_CAP_STATUS)

// Profile registry.
enum kja_cr_profile {
    KJA_CR_P_NONE = 0,
    KJA_CR_P_ZAKKEG = 1,
    KJA_CR_P_BOMA = 2,
    KJA_CR_P_RANCOR = 3,
    KJA_CR_P_OBERON = 4,
    KJA_CR_P_DREXL = 5,
    KJA_CR_P_DREXL_ALPHA = 6,
    KJA_CR_P_BORHEK = 7,
    KJA_CR_P_KLORSLUG_LARVA = 8,
    KJA_CR_P_KLORSLUG = 9,
    KJA_CR_P_KLORSLUG_QUEEN = 10,
    KJA_CR_P_BOMA_YOUNG = 11,
    KJA_CR_P_OBERON135 = 12,
    KJA_CR_P_OBERON_F = 13,
    KJA_CR_P_TANKDROID = 14,
    KJA_CR_P_FIXTURE = 15,
    KJA_CR_P_STOCK_FIRST = 16,
    KJA_CR_P_STOCK_LIMIT = 48,
    KJA_CR_P_COUNT = 48
};

// K2-written values ----------------------------------------------------------------------------------------
enum kja_cr_grant_state {
    KJA_CR_G_FREE = 0,
    KJA_CR_G_ACQUIRED = 1,
    KJA_CR_G_ARMED = 2,
    KJA_CR_G_SUSPENDED = 3,
    KJA_CR_G_RELEASING = 4
};
enum kja_cr_grant_flags {
    KJA_CR_GF_DAMAGE_DISABLED = 1, /* qualification: strikes answer DRY, no roll (plan 1.3.4) */
    KJA_CR_GF_PHASE_ONLY = 2,      /* phase observer only: JA plays attacks, never strikes */
    KJA_CR_GF_NATIVE_FALLBACK = 4  /* brain off: JA must not drive this body */
};
enum kja_cr_clip_state {
    KJA_CR_CS_NONE = 0,
    KJA_CR_CS_STARTED = 1,
    KJA_CR_CS_PLAYING = 2,
    KJA_CR_CS_DONE = 3,
    KJA_CR_CS_INTERRUPTED = 4,
    KJA_CR_CS_REPLACED = 5,
    KJA_CR_CS_REFUSED = 6
};
enum kja_cr_status { /* creature status bits (C19) */
                     KJA_CR_ST_KNOCKDOWN = 1,
                     KJA_CR_ST_STUN = 2,
                     KJA_CR_ST_PARALYSIS = 4,
                     KJA_CR_ST_HORROR = 8,
                     KJA_CR_ST_CONFUSION = 16,
                     KJA_CR_ST_HELD = 32,
                     KJA_CR_ST_DEAD = 64,
                     KJA_CR_ST_HOSTILE = 128
};
#define KJA_CR_ST_FREEZE                                                                                               \
    (KJA_CR_ST_KNOCKDOWN | KJA_CR_ST_STUN | KJA_CR_ST_PARALYSIS | KJA_CR_ST_HORROR | KJA_CR_ST_HELD)
enum kja_cr_player_status { KJA_CR_PS_KNOCKDOWN = 1, KJA_CR_PS_HELD = 2, KJA_CR_PS_DEAD = 4 };
enum kja_cr_ack_flags { KJA_CR_AF_PAUSED = 1, KJA_CR_AF_DAMAGE_DISABLED = 2, KJA_CR_AF_LOADING = 4 };
enum kja_cr_reserve_result { KJA_CR_RR_NONE = 0, KJA_CR_RR_GRANTED = 1, KJA_CR_RR_REFUSED = 2, KJA_CR_RR_REFUNDED = 3 };
enum kja_cr_k2_flags { KJA_CR_K_ENABLED = 1, KJA_CR_K_PAUSED = 2, KJA_CR_K_LOADING = 4, KJA_CR_K_GATES = 8 };
enum kja_cr_vstatus {
    KJA_CR_VS_ROLLED = 0,
    KJA_CR_VS_DRY = 1,
    KJA_CR_VS_TEMPO = 2,
    KJA_CR_VS_R_HEADER = 10,
    KJA_CR_VS_R_SESSION = 11,
    KJA_CR_VS_R_EPOCH = 12,
    KJA_CR_VS_R_SLOT = 13,
    KJA_CR_VS_R_GENERATION = 14,
    KJA_CR_VS_R_DUPLICATE = 15,
    KJA_CR_VS_R_REORDER = 16,
    KJA_CR_VS_R_LATE = 17,
    KJA_CR_VS_R_CLIP = 18,
    KJA_CR_VS_R_PHASE = 19,
    KJA_CR_VS_R_GATE = 20,
    KJA_CR_VS_R_ITEM = 21,
    KJA_CR_VS_R_TARGET = 22,
    KJA_CR_VS_R_AREA_SECONDARY = 23,
    KJA_CR_VS_R_TOKEN = 24,
    KJA_CR_VS_R_NATIVE = 25,
    KJA_CR_VS_R_PROFILE = 26
};
enum kja_cr_vflags { KJA_CR_VF_KNOCKDOWN = 1, KJA_CR_VF_SAVED = 2, KJA_CR_VF_KILLED = 4, KJA_CR_VF_TEMPO = 0x40 };

// JA-written values ----------------------------------------------------------------------------------------
enum kja_cr_intent_flags {
    KJA_CR_IF_RED = 1,
    KJA_CR_IF_OPEN = 2,
    KJA_CR_IF_TRANSFORM = 4,
    KJA_CR_IF_BRAIN = 8,
    KJA_CR_IF_LOOP = 16,
    KJA_CR_IF_STOP_CLIP = 32,
    KJA_CR_IF_SHAKE = 64
};
enum kja_cr_cue_kind { KJA_CR_CK_NONE = 0, KJA_CR_CK_SOUND = 1, KJA_CR_CK_VFX_AT = 2, KJA_CR_CK_SHAKE = 3 };
enum kja_cr_strike_flags {
    KJA_CR_SF_AREA_PRIMARY = 1,
    KJA_CR_SF_AREA_SECONDARY = 2,
    KJA_CR_SF_SPECIAL_TICK = 4,
    KJA_CR_SF_GRAB_FOLLOWUP = 8
};
enum kja_cr_effect_kind { KJA_CR_EK_DAMAGE = 0, KJA_CR_EK_KNOCKDOWN = 1 };
enum kja_cr_ja_flags { KJA_CR_J_ACTIVE = 1, KJA_CR_J_ROWS_REFUSED = 2 };

#pragma pack(push, 8)
typedef struct kja_cr_grant { /* K2 writes. 96 bytes. One per slot. */
    uint32_t object_id;       /*  0 K2 creature id (runtime value) */
    uint32_t generation;      /*  4 == npc grant generation */
    uint32_t owner_epoch;     /*  8 == npc grant owner_epoch (bumps on every grant/release; never 0 when owned) */
    uint32_t area_id;         /* 12 */
    uint16_t profile_id;      /* 16 kja_cr_profile */
    uint16_t state;           /* 18 kja_cr_grant_state */
    uint32_t model_hash;      /* 20 FNV-1a of the lower-case exact model resref */
    uint32_t rows_hash;       /* 24 FNV-1a of the parsed rows (must equal JA's) */
    uint16_t scale_milli;     /* 28 */
    uint16_t hull_radius_cm;  /* 30 */
    uint16_t hull_height_cm;  /* 32 */
    uint16_t h_tell_cm;       /* 34 CAM03 large-target input (C12) */
    uint16_t walk_cms, run_cms, charge_cms; /* 36,38,40 */
    uint8_t tempo_a;                        /* 42 natural tokens per 3 s (C8) */
    uint8_t difficulty;                     /* 43 0 easy, 1 normal, 2 difficult */
    uint32_t seed;                          /* 44 per creature generation (deterministic brain RNG) */
    kja_vec3 feet;                          /* 48 */
    float yaw;                              /* 60 */
    uint32_t flags;                         /* 64 kja_cr_grant_flags */
    uint32_t slot_kind;   /* 68 spawn slot kind the terminal used (0 floor large, 1 platform, 2 small) */
    uint32_t reserved[6]; /* 72 */
} kja_cr_grant;

typedef struct kja_cr_ack {   /* K2 writes. 64 bytes. One per slot. */
    uint32_t owner_epoch;     /*  0 echo */
    uint32_t clip_seq;        /*  4 the intent clip_seq this sample describes */
    uint16_t clip_id;         /*  8 */
    uint16_t clip_state;      /* 10 kja_cr_clip_state */
    uint32_t phase_ms;        /* 12 acknowledged clip time from the owned transition's cursor (never wall time) */
    uint32_t clip_len_ms;     /* 16 native length */
    uint32_t phase_seq;       /* 20 ++ only when the cursor advanced (frozen while paused) */
    uint32_t creature_status; /* 24 kja_cr_status */
    uint32_t player_status;   /* 28 kja_cr_player_status */
    uint16_t tempo_milli;     /* 32 free natural tokens x 1000 (reserved ones excluded) */
    uint8_t hp_bucket;        /* 34 K2 HP fraction 0..100 % (phase thresholds come from this only, P12) */
    uint8_t flags;            /* 35 kja_cr_ack_flags */
    uint32_t reserve_seq;     /* 36 last reservation request handled */
    uint8_t reserve_result;   /* 40 kja_cr_reserve_result */
    uint8_t reserve_tokens;   /* 41 */
    uint16_t cue_seq_done;    /* 42 last cue_seq executed */
    uint32_t damage_seq;      /* 44 ++ per K2 frame in which the creature lost HP */
    uint16_t damage_last;     /* 48 */
    uint16_t special_done;    /* 50 low 16 bits of the last special_seq queued natively */
    uint32_t item_id;         /* 52 engine-selected creature weapon (0x591e10(0)) */
    uint32_t item_revision;   /* 56 ++ whenever that selection changes */
    uint32_t reserved;        /* 60 */
} kja_cr_ack;

typedef struct kja_cr_verdict { /* K2 writes. 48 bytes. */
    uint32_t ordinal;           /*  0 = ++k2.verdict_head */
    uint32_t strike_seq;        /*  4 */
    uint32_t producer_session;  /*  8 */
    uint32_t owner_epoch;       /* 12 */
    uint32_t attacker;          /* 16 */
    uint32_t target;            /* 20 */
    uint16_t status;            /* 24 kja_cr_vstatus */
    uint8_t result;             /* 26 KJA_CB_HIT/CRIT/AUTO/MISS (0 when not rolled) */
    uint8_t flags;              /* 27 kja_cr_vflags */
    int16_t damage;             /* 28 */
    uint8_t natural;            /* 30 d20 (0 = no die rolled) */
    uint8_t slot;               /* 31 */
    uint32_t token;             /* 32 */
    uint32_t reserved;          /* 36 */
    uint64_t qpc;               /* 40 */
} kja_cr_verdict;

typedef struct kja_cr_k2 {                    /* K2 writes (seqlock). 2,720 bytes */
    volatile uint32_t seq;                    /*    0 */
    uint32_t host_epoch;                      /*    4 == combat v4 host_epoch */
    uint64_t qpc;                             /*    8 */
    uint32_t caps;                            /*   16 kja_cr_caps */
    uint32_t version;                         /*   20 KJA_CR_VERSION */
    uint32_t area_id;                         /*   24 */
    uint32_t player_id;                       /*   28 */
    uint32_t player_generation;               /*   32 */
    uint32_t k2_frame;                        /*   36 */
    uint32_t flags;                           /*   40 kja_cr_k2_flags */
    uint32_t rows_hash;                       /*   44 */
    uint32_t verdict_head;                    /*   48 */
    uint32_t ack_session;                     /*   52 JA producer_session the strike ack refers to */
    uint32_t ack_strike;                      /*   56 last strike seq consumed */
    uint32_t reserved;                        /*   60 */
    kja_cr_grant grants[KJA_CR_SLOTS];        /*   64 */
    kja_cr_ack acks[KJA_CR_SLOTS];            /*  736 */
    kja_cr_verdict verdicts[KJA_CR_VERDICTS]; /* 1184 */
} kja_cr_k2;

typedef struct kja_cr_cue { /* JA writes. 12 bytes. Edge-triggered: executed once per new cue_seq. */
    uint16_t cue_seq;       /*  0 ++ per new cue (0 = empty) */
    uint8_t kind;           /*  2 kja_cr_cue_kind */
    uint8_t mode;           /*  3 cue mode for kja_cr_cue */
    uint16_t sound_id;      /*  4 index into the creature's sound allowlist */
    uint16_t vfx_id;        /*  6 index into the creature's VFX allowlist */
    int16_t fwd_cm;         /*  8 area VFX offset ahead of the feet */
    uint16_t dur_ms;        /* 10 */
} kja_cr_cue;

typedef struct kja_cr_intent {                   /* JA writes. 96 bytes. One per slot. */
    uint32_t object_id, generation, owner_epoch; /* 0 echo of the grant this intent acts on */
    uint16_t loco_state;                         /* 12 kja_cr02::Loco */
    uint16_t attack_state;                       /* 14 kja_cr02::Att */
    uint16_t attack_id;                          /* 16 row index (0xFFFF none) */
    uint16_t flags;                              /* 18 kja_cr_intent_flags */
    kja_vec3 feet;                               /* 20 transform intent */
    float yaw;                                   /* 32 */
    uint16_t speed_cms;                          /* 36 */
    uint16_t clip_id;                            /* 38 index into the creature's clip whitelist */
    uint32_t clip_seq;                           /* 40 ++ per new clip request */
    uint32_t clip_ms;             /* 44 requested duration (0 = native length; v1 attacks always native) */
    uint32_t reserve_seq;         /* 48 ++ per reservation request (or refund request) */
    uint8_t reserve_tokens;       /* 52 */
    uint8_t reserve_cancel;       /* 53 1 = refund the unused part of reservation reserve_seq */
    uint16_t reserved16;          /* 54 */
    kja_cr_cue cues[KJA_CR_CUES]; /* 56 */
    uint32_t special_seq;         /* 80 ++ per special (Oberon ichor spray) */
    uint8_t special_kind;         /* 84 1 = ichor spray */
    uint8_t special_ticks;        /* 85 bits 0-2: ticks qualified so far this spray */
    uint16_t reserved2;           /* 86 */
    uint32_t reserved[2];         /* 88 */
} kja_cr_intent;

typedef struct kja_cr_strike {    /* JA writes. 96 bytes. One qualified contact. */
    uint32_t seq;                 /*  0 = ++ja.strike_head */
    uint32_t producer_session;    /*  4 */
    uint32_t host_epoch;          /*  8 the K2 host epoch JA read */
    uint32_t attacker;            /* 12 */
    uint32_t attacker_generation; /* 16 */
    uint32_t owner_epoch;         /* 20 */
    uint32_t target;              /* 24 */
    uint32_t target_generation;   /* 28 */
    uint32_t token;               /* 32 reservation seq that pays (0 = unreserved single) */
    uint32_t sequence_id;         /* 36 combo sequence (== token for combos, 0 for singles) */
    uint16_t profile_id;          /* 40 */
    uint16_t clip_id;             /* 42 */
    uint16_t attack_id;           /* 44 */
    uint8_t beat;                 /* 46 */
    uint8_t slot;                 /* 47 */
    uint32_t clip_seq;            /* 48 the ack clip_seq the contact was qualified on */
    uint32_t phase_ms;            /* 52 */
    uint32_t phase_seq;           /* 56 */
    kja_vec3 contact;             /* 60 */
    uint32_t expected_item;       /* 72 engine-selected creature weapon JA saw in the ack */
    uint8_t dc;                   /* 76 per-strike knockdown DC (0 = damage only) */
    uint8_t effect_kind;          /* 77 kja_cr_effect_kind */
    uint16_t fx_ms;               /* 78 per-strike effect length (K2 clamps 100..2500) */
    uint32_t item_revision;       /* 80 */
    uint32_t flags;               /* 84 kja_cr_strike_flags */
    uint64_t qpc;                 /* 88 */
} kja_cr_strike;

typedef struct kja_cr_ja {                 /* JA writes (seqlock). 2,272 bytes */
    volatile uint32_t seq;                 /*    0 */
    uint32_t producer_session;             /*    4 random non-zero per JA process start */
    uint64_t qpc;                          /*    8 */
    uint32_t caps;                         /*   16 */
    uint32_t version;                      /*   20 */
    uint32_t ja_frame;                     /*   24 */
    uint32_t flags;                        /*   28 kja_cr_ja_flags */
    uint32_t rows_hash;                    /*   32 */
    uint32_t strike_head;                  /*   36 */
    uint32_t verdict_seen;                 /*   40 */
    uint32_t refused_slots;                /*   44 bit i = slot i refused (unknown profile / rows / hull) */
    uint32_t reserved[4];                  /*   48 */
    kja_cr_intent intents[KJA_CR_SLOTS];   /* 64 */
    kja_cr_strike strikes[KJA_CR_STRIKES]; /* 736 */
} kja_cr_ja;

typedef struct kja_cr_shared {
    uint32_t magic;                    /*   0 written LAST by the creator */
    uint32_t version;                  /*   4 */
    uint32_t total_size;               /*   8 */
    uint32_t slots, strikes, verdicts; /*  12 */
    uint32_t reserved[10];             /*  24 */
    kja_cr_k2 k2;                      /*  64 */
    kja_cr_ja ja;                      /* 2784 */
} kja_cr_shared;                       /* 5056 */
#pragma pack(pop)

#ifdef __cplusplus
static_assert(sizeof(kja_cr_grant) == 96 && offsetof(kja_cr_grant, model_hash) == 20 &&
                  offsetof(kja_cr_grant, seed) == 44 && offsetof(kja_cr_grant, feet) == 48 &&
                  offsetof(kja_cr_grant, flags) == 64,
              "creature grant");
static_assert(sizeof(kja_cr_ack) == 64 && offsetof(kja_cr_ack, phase_ms) == 12 &&
                  offsetof(kja_cr_ack, tempo_milli) == 32 && offsetof(kja_cr_ack, damage_seq) == 44 &&
                  offsetof(kja_cr_ack, item_id) == 52,
              "creature ack");
static_assert(sizeof(kja_cr_verdict) == 48 && offsetof(kja_cr_verdict, status) == 24 &&
                  offsetof(kja_cr_verdict, qpc) == 40,
              "creature verdict");
static_assert(sizeof(kja_cr_k2) == 2720 && offsetof(kja_cr_k2, grants) == 64 && offsetof(kja_cr_k2, acks) == 736 &&
                  offsetof(kja_cr_k2, verdicts) == 1184,
              "creature k2 block");
static_assert(sizeof(kja_cr_cue) == 12, "creature cue");
static_assert(sizeof(kja_cr_intent) == 96 && offsetof(kja_cr_intent, feet) == 20 &&
                  offsetof(kja_cr_intent, clip_seq) == 40 && offsetof(kja_cr_intent, cues) == 56 &&
                  offsetof(kja_cr_intent, special_seq) == 80,
              "creature intent");
static_assert(sizeof(kja_cr_strike) == 96 && offsetof(kja_cr_strike, token) == 32 &&
                  offsetof(kja_cr_strike, contact) == 60 && offsetof(kja_cr_strike, dc) == 76 &&
                  offsetof(kja_cr_strike, qpc) == 88,
              "creature strike");
static_assert(sizeof(kja_cr_ja) == 2272 && offsetof(kja_cr_ja, intents) == 64 && offsetof(kja_cr_ja, strikes) == 736,
              "creature ja block");
static_assert(sizeof(kja_cr_shared) == 5056 && offsetof(kja_cr_shared, k2) == 64 && offsetof(kja_cr_shared, ja) == 2784,
              "creature shared");
#endif

// validation helpers (both sides) ---------------------------------------------------------------------------
static inline int kja_cr_profile_stock(uint32_t p) {
    return p >= KJA_CR_P_STOCK_FIRST && p < KJA_CR_P_STOCK_LIMIT;
}
static inline int kja_cr_profile_known(uint32_t p) {
    if (kja_cr_profile_stock(p)) return 1;
    return p == KJA_CR_P_OBERON135 || p == KJA_CR_P_OBERON_F || p == KJA_CR_P_ZAKKEG || p == KJA_CR_P_BOMA ||
           p == KJA_CR_P_RANCOR || p == KJA_CR_P_OBERON || p == KJA_CR_P_DREXL || p == KJA_CR_P_DREXL_ALPHA ||
           p == KJA_CR_P_BORHEK || p == KJA_CR_P_KLORSLUG_LARVA || p == KJA_CR_P_KLORSLUG ||
           p == KJA_CR_P_KLORSLUG_QUEEN || p == KJA_CR_P_BOMA_YOUNG || p == KJA_CR_P_TANKDROID || p == KJA_CR_P_FIXTURE;
}
static inline int kja_cr_peer_ok(uint32_t version, uint32_t caps) {
    return version == KJA_CR_VERSION && (caps & KJA_CR_CAPS_REQUIRED) == KJA_CR_CAPS_REQUIRED;
}
static inline int kja_cr_header_ok(const kja_cr_shared* s) {
    return s && s->magic == KJA_CR_MAGIC && s->version == KJA_CR_VERSION && s->total_size == sizeof(kja_cr_shared) &&
           s->slots == KJA_CR_SLOTS && s->strikes == KJA_CR_STRIKES && s->verdicts == KJA_CR_VERDICTS;
}
// 1a 32 (rows hash, model hash). Model resrefs are hashed lower-case.
static inline uint32_t kja_cr_fnv1a(const char* s, uint32_t h) {
    if (!h) h = 2166136261u;
    for (; s && *s; ++s) {
        unsigned char c = (unsigned char)*s;
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
        h ^= c;
        h *= 16777619u;
    }
    return h;
}
#endif
