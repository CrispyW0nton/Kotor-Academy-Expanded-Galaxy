/* ENEMY01 v002: owned-NPC mapping "Local\KotorJABridge.npc.v2" (FROZEN shared ABI; both implementers consume it
 * unchanged; any change needs a new version number and both sides' sign-off).
 *
 * Separate mapping. The v1 block, equipment v1.2, pose v2 and combat v4 ABIs are unchanged.
 * K2 owns `k2` (grants, player profile, cast replies). JA owns `ja` (per-slot status, cast requests).
 * Every block is single-writer and seqlocked (see kja_npc_win_ENEMY01_v002.h for the exact protocol).
 * No pointers, no native bool, no size_t, no enums stored as enum types: identical layout in the Win32 K2 bridge
 * and the x64 JA build. All coordinates are K2 metres; yaw is K2 radians. All qpc values are
 * QueryPerformanceCounter ticks (system-wide clock shared by both processes).
 * v001 of this design was never built; the mapping name carries "v2" so nothing built from v001 can attach.
 */
#ifndef KJA_NPC_ENEMY01_V002_H
#define KJA_NPC_ENEMY01_V002_H
#include "kja_equipment_v001.h" /* kja_vec3 (kja_protocol.h), kja_equipped_weapon (20 bytes), KJA_ITEM_NONE */

#define KJA_NPC_NAME          "Local\\EGTEST01_v002.KotorJABridge.npc.v2" /* + "." + KJA_TEST_SHM_SUFFIX when that env var is set */
#define KJA_NPC_MAGIC         0x3243504eu   /* bytes 'N','P','C','2' */
#define KJA_NPC_VERSION       2u
#define KJA_NPC_SLOTS         7u            /* slot i <-> pose v2 entities[i + 1] */
#define KJA_NPC_CASTS         16u           /* JA -> K2 cast request ring */
#define KJA_NPC_REPLIES       32u           /* K2 -> JA cast reply ring */
#define KJA_NPC_TYPE_LEN      16u           /* JA NPC template name incl. NUL */
#define KJA_NPC_FORCE_POWERS  16u           /* = JA NUM_FORCE_POWERS (JA/qcommon/q_shared.h:740-761) */
#define KJA_NPC_HAND_KICK     2u            /* combat v4 kja_cb_event.hand extension: unarmed kick contact.
                                               kind=KJA_CB_MELEE, item_id=KJA_ITEM_NONE, weapon_class=KJA_W_NONE.
                                               An old K2 rejects hand>1 (fails closed: REJECTED, no knockdown). */

/* ---- K2-written values -------------------------------------------------------------------------------- */
enum kja_npc_state   { KJA_NPC_FREE=0, KJA_NPC_GRANTING=1, KJA_NPC_OWNED=2, KJA_NPC_HOLD=3, KJA_NPC_RELEASING=4 };
enum kja_npc_release { KJA_NPC_R_NONE=0, KJA_NPC_R_DEATH=1, KJA_NPC_R_SCRIPTED=2, KJA_NPC_R_LIVE_OFF=3,
    KJA_NPC_R_AREA=4, KJA_NPC_R_RANGE=5, KJA_NPC_R_HOSTILITY=6, KJA_NPC_R_FAULT=7, KJA_NPC_R_LOAD=8,
    KJA_NPC_R_PRESSURE=9, KJA_NPC_R_JA_REFUSED=10, KJA_NPC_R_JA_TIMEOUT=11, KJA_NPC_R_JA_STALE=12,
    KJA_NPC_R_LOADOUT=13, KJA_NPC_R_DISABLED=14, KJA_NPC_R_NO_MAP=15, KJA_NPC_R_DESTROYED=16 };
/* Terminal reasons (no regrant backoff): DEATH, AREA, LOAD, DESTROYED. Every other reason arms the backoff. */
enum kja_npc_grant_flags { KJA_NPC_G_POSE_MAP=1, KJA_NPC_G_FORCE=2, KJA_NPC_G_KICKS=4, KJA_NPC_G_BOSS=8,
    KJA_NPC_G_TRANSFORM_ONLY=16 };
enum kja_npc_effect { KJA_NPC_E_KNOCKDOWN=1, KJA_NPC_E_HELPLESS=2, KJA_NPC_E_SLOWED=4, KJA_NPC_E_HASTED=8,
    KJA_NPC_E_FEARED=16 };
enum kja_npc_k2_flags { KJA_NPC_K_ENABLED=1, KJA_NPC_K_FORCE=2, KJA_NPC_K_PLAYER_LEVELS=4, KJA_NPC_K_FAULTED=8,
    KJA_NPC_K_ACTIVE_BUFFS=16 /* COMPPOWER01: native buff-family suppression available */ };
enum kja_npc_cast_status { KJA_NPC_C_QUEUED=1, KJA_NPC_C_STARTED=2, KJA_NPC_C_EFFECT=3, KJA_NPC_C_RESISTED=4,
    KJA_NPC_C_IMMUNE=5, KJA_NPC_C_REFUSED_UNKNOWN=6, KJA_NPC_C_REFUSED_FP=7, KJA_NPC_C_REFUSED_RANGE=8,
    KJA_NPC_C_REFUSED_STATE=9, KJA_NPC_C_TIMEOUT=10, KJA_NPC_C_FAULT=11, KJA_NPC_C_CANCELLED=12,
    KJA_NPC_C_DONE=13 };
/* ---- JA-written values -------------------------------------------------------------------------------- */
enum kja_npc_ja_state { KJA_NPC_JA_NONE=0, KJA_NPC_JA_SPAWNING=1, KJA_NPC_JA_ACTIVE=2, KJA_NPC_JA_RELEASED=3,
    KJA_NPC_JA_REFUSED=4, KJA_NPC_JA_FAULT=5 };
enum kja_npc_ja_reason { KJA_NPC_JR_OK=0, KJA_NPC_JR_TEMPLATE=1, KJA_NPC_JR_SPAWN_FAILED=2,
    KJA_NPC_JR_SPAWN_TIMEOUT=3, KJA_NPC_JR_ENTITY_LOST=4, KJA_NPC_JR_STALE=5, KJA_NPC_JR_DUPLICATE=6 };
enum kja_npc_status_flags { KJA_NPC_S_GROUND=1, KJA_NPC_S_SABER_R=2, KJA_NPC_S_SABER_L=4, KJA_NPC_S_ATTACKING=8,
    KJA_NPC_S_BLOCKING=16, KJA_NPC_S_KNOCKDOWN=32, KJA_NPC_S_POSE=64, KJA_NPC_S_FORCE_ANIM=128, KJA_NPC_S_HELD=256,
    KJA_NPC_S_KICKING=512,
    /* PT6 FOLLOW02 (Claude 2026-10-05): additive bits, layout unchanged; old JA never sets them (= not following). */
    KJA_NPC_S_FOLLOW=1024,      /* owned ally in the follow routine (no e->enemy); LOCO01 eligibility */
    KJA_NPC_S_TORSO_BUSY=2048,  /* torso attack / fire / pain animation playing (LOCO01 keeps the JA pose) */
    KJA_NPC_S_CREATUREHULL50=4096 /* linked small-body movement hull installed by JA */ };
enum kja_npc_ja_flags { KJA_NPC_J_ACTIVE=1, KJA_NPC_J_SELFTEST=2,
    KJA_NPC_J_ACTIVE_BUFFS=4 /* COMPPOWER01: high16 force_mask decoded separately */ };
enum kja_npc_ja_player_flags { KJA_NPC_JP_HELD=1, KJA_NPC_JP_KNOCKDOWN=2 };

#pragma pack(push,8)
typedef struct kja_npc_player {        /* K2 writes. 32 bytes. The player's K2-derived JKA profile. */
    uint32_t level;                    /*  0 GetEffectiveTotalLevel 0x006A4E00 */
    uint8_t  saber_defense;            /*  4 JA FP_SABER_DEFENSE 1..3 (same K2 function as owned NPCs) */
    uint8_t  saber_offense;            /*  5 JA FP_SABER_OFFENSE 1..3 */
    uint8_t  spskill;                  /*  6 desired g_spskill 0..3 */
    uint8_t  reserved8;                /*  7 */
    uint32_t effects;                  /*  8 kja_npc_effect bits currently on the player */
    uint32_t effects_revision;         /* 12 ++ whenever any bit rises (0 after host_epoch change) */
    uint32_t reserved[4];              /* 16 */
} kja_npc_player;

typedef struct kja_npc_grant {         /* K2 writes. 192 bytes. One per slot. */
    uint32_t object_id;                /*   0 K2 creature id (runtime value, never hardcoded) */
    uint32_t generation;               /*   4 = combat v4 entity generation */
    uint32_t owner_epoch;              /*   8 bumps on every grant and every release; never 0 */
    uint32_t state;                    /*  12 kja_npc_state */
    uint32_t release_reason;           /*  16 kja_npc_release (valid in RELEASING/FREE) */
    uint32_t flags;                    /*  20 kja_npc_grant_flags */
    char     npc_type[KJA_NPC_TYPE_LEN]; /* 24 JA archetype template, NUL-terminated; JA whitelists it */
    kja_equipped_weapon right;         /*  40 EQUIP01 record */
    kja_equipped_weapon left;          /*  60 */
    uint32_t loadout_revision;         /*  80 */
    uint8_t  rank;                     /*  84 JA rank_t (JA/game/ai.h:53-63) */
    uint8_t  saber_style;              /*  85 JA SS_* */
    uint8_t  styles_known;             /*  86 bits (1<<SS_*) */
    uint8_t  aggression;               /*  87 1..5 */
    uint8_t  evasion, intelligence, reactions, move; /* 88..91 JA stats 1..5 */
    uint8_t  force_level[KJA_NPC_FORCE_POWERS]; /* 92 per JA FP_*: K2-known powers, saber skill, levitation */
    uint32_t force_mask;               /* 108 low16: request permission; high16: COMPPOWER01 native active buff routes */
    int32_t  hp, max_hp;               /* 112,116 K2 HP mirror (every K2 frame) */
    int32_t  fp, max_fp;               /* 120,124 K2 FP mirror */
    uint32_t k2_level;                 /* 128 diagnostics */
    uint32_t k2_defense;               /* 132 diagnostics only (Defense stays in the d20) */
    kja_vec3 feet;                     /* 136 K2 position at grant = JA spawn point */
    float    yaw;                      /* 148 */
    uint32_t effects;                  /* 152 kja_npc_effect bits currently on this creature */
    uint32_t effects_revision;         /* 156 ++ whenever any bit rises; 0 at grant */
    uint32_t hp_drop_sequence;         /* 160 ++ per K2 frame with an UNEXPLAINED HP drop (not a CB01 verdict) */
    int32_t  hp_drop_amount;           /* 164 size of the last unexplained drop */
    uint32_t hp_drop_source;           /* 168 K2 id of the last damager (+0x184) or KJA_ITEM_NONE */
    uint32_t profile_id;               /* 172 index of the matched [profile.*] (diagnostics) */
    uint32_t reserved[4];              /* 176 ENEMY02/ENEMY03 tactics packs (kja_enemy02/03 headers); not FOLLOW */
} kja_npc_grant;

typedef struct kja_npc_cast_reply {    /* K2 writes. 40 bytes. One record per stage. */
    uint32_t ordinal;                  /*   0 = ++k2.reply_head */
    uint32_t sequence;                 /*   4 the request's kja_npc_cast.sequence */
    uint32_t owner_epoch;              /*   8 the request's epoch */
    uint32_t caster;                   /*  12 K2 id */
    uint32_t target;                   /*  16 K2 id */
    uint32_t k2_spell;                 /*  20 spells.2da row chosen (0xFFFFFFFF when refused before selection) */
    uint16_t status;                   /*  24 kja_npc_cast_status */
    uint8_t  save;                     /*  26 0 effect, 1 resisted, 2 immune, 0xFF n/a */
    uint8_t  slot;                     /*  27 grant slot */
    int16_t  fp_after;                 /*  28 caster FP after payment (STARTED), else current FP */
    uint16_t ja_power;                 /*  30 the request's FP_* */
    uint64_t qpc;                      /*  32 */
} kja_npc_cast_reply;

typedef struct kja_npc_k2 {            /* K2 writes (seqlock). 2,720 bytes */
    volatile uint32_t seq;             /*   0 */
    uint32_t host_epoch;               /*   4 = combat v4 k2.host_epoch */
    uint64_t qpc;                      /*   8 */
    uint32_t flags;                    /*  16 kja_npc_k2_flags */
    uint32_t area_id;                  /*  20 */
    uint32_t player_id;                /*  24 */
    uint32_t grant_count;              /*  28 slots not FREE */
    uint32_t ack_session;              /*  32 JA producer_session the cast ack refers to */
    uint32_t ack_cast;                 /*  36 last cast sequence K2 consumed */
    uint32_t reply_head;               /*  40 last reply ordinal written */
    uint32_t k2_frame;                 /*  44 bridge frame counter */
    kja_npc_player player;             /*  48 */
    uint32_t reserved[4];              /*  80 [0] COMP01 Capability when allies are on, [1] solo/stay, [2] party follow
                                          range cm (kja_companion_COMP01a_v001.h); [3] PT6 FOLLOW02: per-slot party
                                          nibbles, slot i = (v>>4*i)&15: bits 0-1 member index 1/2 (0 unknown), bit 2
                                          mirrored (kja_follow_FOLLOW02_v001.h slot_bits). All 0 from old bridges. */
    kja_npc_grant grants[KJA_NPC_SLOTS];        /*   96 */
    kja_npc_cast_reply replies[KJA_NPC_REPLIES]; /* 1440 */
} kja_npc_k2;

typedef struct kja_npc_status {        /* JA writes. 112 bytes. One per slot. */
    uint32_t object_id, generation, owner_epoch; /* 0 echo of the grant this record acts on */
    uint32_t state;                    /*  12 kja_npc_ja_state */
    uint32_t reason;                   /*  16 kja_npc_ja_reason */
    uint32_t flags;                    /*  20 kja_npc_status_flags */
    uint32_t frame;                    /*  24 JA frame; equals the pose v2 slot's frame */
    uint32_t entity;                   /*  28 JA entity number */
    uint64_t qpc;                      /*  32 equals the pose v2 slot's qpc */
    kja_vec3 feet;                     /*  40 NPC feet, K2 metres */
    float    yaw;                      /*  52 body yaw, K2 radians */
    int32_t  legs_anim, torso_anim, saber_move; /* 56 */
    uint32_t natural_blocks;           /*  68 player swings this NPC blocked (no roll) */
    uint32_t blocked_by_player;        /*  72 NPC swings the player blocked (no roll) */
    uint32_t contacts_out;             /*  76 NPC -> player contacts emitted (saber + kick) */
    uint32_t force_requests;           /*  80 */
    uint32_t hp_drop_seen;             /*  84 echo of grant.hp_drop_sequence handled */
    uint32_t effects_seen;             /*  88 echo of grant.effects_revision handled */
    uint32_t kicks_out;                /*  92 NPC -> player kick contacts emitted */
    uint8_t  rank_applied, defense_applied, offense_applied, levitation_applied; /* 96 */
    uint32_t reserved[3];              /* 100 PT6 FOLLOW02: [0]/[1] horizontal velocity x/y in m/s as bit-cast floats,
                                          [2] loco class (0 idle,1 walk,2 run,3 back,4 air,5 other) | follow branch<<8 |
                                          nearest-enemy decimetres<<16 (0xFFFF none); kja_follow::status_word. 0 from old JA. */
} kja_npc_status;

typedef struct kja_npc_cast {          /* JA writes. 40 bytes */
    uint32_t sequence;                 /*   0 = ++ja.cast_head */
    uint32_t owner_epoch;              /*   4 the grant's epoch */
    uint32_t caster;                   /*   8 K2 id */
    uint32_t target;                   /*  12 K2 id (the player in ENEMY01) */
    uint32_t ja_power;                 /*  16 FP_* */
    uint32_t ja_level;                 /*  20 */
    uint32_t slot;                     /*  24 grant slot */
    uint32_t reserved;                 /*  28 */
    uint64_t qpc;                      /*  32 */
} kja_npc_cast;

typedef struct kja_npc_ja_player {     /* JA writes. 16 bytes */
    uint8_t  defense_applied, offense_applied, spskill_applied, flags; /* 0 flags: kja_npc_ja_player_flags */
    uint32_t effects_seen;             /*   4 echo of k2.player.effects_revision handled */
    uint32_t player_blocks;            /*   8 NPC swings the player's JA blade blocked */
    uint32_t reserved;                 /*  12 */
} kja_npc_ja_player;

typedef struct kja_npc_ja {            /* JA writes (seqlock). 1,488 bytes */
    volatile uint32_t seq;             /*   0 */
    uint32_t producer_session;         /*   4 random non-zero per JA process start */
    uint64_t qpc;                      /*   8 */
    uint32_t flags;                    /*  16 kja_npc_ja_flags */
    uint32_t cast_head;                /*  20 last cast sequence written */
    uint32_t reply_seen;               /*  24 last reply ordinal handled */
    uint32_t ja_frame;                 /*  28 */
    kja_npc_ja_player player;          /*  32 */
    uint32_t reserved[4];              /*  48 [0] COMP01 Capability (JA supports allies) */
    kja_npc_status status[KJA_NPC_SLOTS]; /*  64 */
    kja_npc_cast casts[KJA_NPC_CASTS];    /* 848 */
} kja_npc_ja;

typedef struct kja_npc_shared {
    uint32_t magic;                    /*   0 written LAST by the creator (InterlockedExchange) */
    uint32_t version;                  /*   4 */
    uint32_t total_size;               /*   8 = sizeof(kja_npc_shared) */
    uint32_t slots, casts, replies;    /*  12 = KJA_NPC_SLOTS, KJA_NPC_CASTS, KJA_NPC_REPLIES */
    uint32_t reserved[10];             /*  24 */
    kja_npc_k2 k2;                     /*  64 */
    kja_npc_ja ja;                     /* 2784 */
} kja_npc_shared;                      /* 4272 */
#pragma pack(pop)

#ifdef __cplusplus
static_assert(sizeof(kja_equipped_weapon)==20, "EQUIP01 weapon record");
static_assert(sizeof(kja_npc_player)==32, "npc player");
static_assert(sizeof(kja_npc_grant)==192 && offsetof(kja_npc_grant,right)==40 && offsetof(kja_npc_grant,rank)==84
    && offsetof(kja_npc_grant,force_level)==92 && offsetof(kja_npc_grant,feet)==136
    && offsetof(kja_npc_grant,effects)==152 && offsetof(kja_npc_grant,reserved)==176, "npc grant");
static_assert(sizeof(kja_npc_cast_reply)==40 && offsetof(kja_npc_cast_reply,status)==24
    && offsetof(kja_npc_cast_reply,qpc)==32, "npc reply");
static_assert(sizeof(kja_npc_k2)==2720 && offsetof(kja_npc_k2,qpc)==8 && offsetof(kja_npc_k2,player)==48
    && offsetof(kja_npc_k2,grants)==96 && offsetof(kja_npc_k2,replies)==1440, "npc k2 block");
static_assert(sizeof(kja_npc_status)==112 && offsetof(kja_npc_status,qpc)==32
    && offsetof(kja_npc_status,rank_applied)==96, "npc status");
static_assert(sizeof(kja_npc_cast)==40 && offsetof(kja_npc_cast,qpc)==32, "npc cast");
static_assert(sizeof(kja_npc_ja_player)==16, "npc ja player");
static_assert(sizeof(kja_npc_ja)==1488 && offsetof(kja_npc_ja,qpc)==8 && offsetof(kja_npc_ja,player)==32
    && offsetof(kja_npc_ja,status)==64 && offsetof(kja_npc_ja,casts)==848, "npc ja block");
static_assert(sizeof(kja_npc_shared)==4272 && offsetof(kja_npc_shared,k2)==64 && offsetof(kja_npc_shared,ja)==2784,
    "npc shared");
#endif
#endif
