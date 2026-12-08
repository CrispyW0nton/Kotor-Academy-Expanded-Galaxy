// kja_pose_v2.h - Kotor Academy pose stream (JA evaluated Ghoul2 pose -> KOTOR II model), protocol v2.
//
// Separate named mapping KJA_POSE_SHM_NAME; v1 (kja_protocol.h) is unchanged and stays the movement/camera contract.
// Writer: JA (OpenJK fork). Reader: kja-bridge-k2. Seqlock exactly as in v1. Stale > KJA_STALE_MS (250 ms) = ignore.
// Bones are the canonical JKA _humanoid schema defined by ANIM01 (anim/map, skeleton_schema hash), each as a rotation
// and position in the entity feet frame (metres, K2 axes: x east, y north, z up, yaw applied separately via
// body_yaw_k2). JA physics owns displacement: root motion is NOT applied again by K2.
#ifndef KJA_POSE_V2_H
#define KJA_POSE_V2_H

#include <stdint.h>

#define KJA_POSE_SHM_NAME "Local\\EGTEST01_v002.KotorJABridge.v2"
#define KJA_POSE_MAGIC 0x32414A4Bu /* "KJA2" */
#define KJA_POSE_VERSION 2u
#define KJA_POSE_MAX_BONES 64
#define KJA_POSE_MAX_ENTITIES 8 /* slot 0 = player; others reserved for M2 enemies/party */

#if defined(_MSC_VER)
#pragma pack(push, 8)
#endif

typedef struct kja_pose_bone_v2 {
    float q_xyzw[4]; /* normalized rotation in the entity feet frame */
    float p_m[3];    /* position in the same frame, metres */
} kja_pose_bone_v2;  /* 28 bytes */

enum kja_pose_flags {
    KJA_POSE_VALID = 1u << 0,
    KJA_POSE_JA_OWNED = 1u << 1, /* JA owns this entity's pose this frame */
    KJA_POSE_FULL = 1u << 2      /* full evaluated pose (not partial/torso-only) */
};

typedef struct kja_pose_block_v2 {
    volatile uint32_t seq;                      /* 0: single-writer seqlock */
    uint32_t frame;                             /* 4: same JA frame as the v1 ja block feet/camera */
    uint64_t qpc;                               /* 8 */
    uint32_t payload_bytes;                     /* 16: sizeof(kja_pose_block_v2) */
    uint32_t k2_object_id;                      /* 20: 0 for the player slot */
    uint32_t entity_generation;                 /* 24 */
    uint32_t skeleton_schema;                   /* 28: canonical bone name/order hash (ANIM01) */
    uint32_t source_asset_crc;                  /* 32: _humanoid.gla identity */
    uint32_t bone_count;                        /* 36: <= KJA_POSE_MAX_BONES (53 stock) */
    uint32_t flags;                             /* 40: kja_pose_flags */
    uint32_t valid_mask_lo;                     /* 44 */
    uint32_t valid_mask_hi;                     /* 48 */
    int32_t legs_anim, torso_anim;              /* 52, 56: diagnostics */
    float legs_time_s;                          /* 60 */
    float torso_time_s;                         /* 64 */
    float feet_k2[3];                           /* 68: coherent with this pose */
    float body_yaw_k2;                          /* 80 */
    uint32_t ownership_epoch;                   /* 84: bump on every hand-back; reject late poses */
    uint32_t reserved[2];                       /* 88 */
    kja_pose_bone_v2 bones[KJA_POSE_MAX_BONES]; /* 96: 1792 bytes */
} kja_pose_block_v2;                            /* 1888 bytes */

typedef struct kja_pose_shared_v2 {
    uint32_t magic;         /* KJA_POSE_MAGIC */
    uint32_t version;       /* KJA_POSE_VERSION */
    uint32_t total_size;    /* sizeof(kja_pose_shared_v2) as compiled by the creator */
    uint32_t entity_count;  /* slots in use */
    uint32_t reserved0[12]; /* header = 64 bytes */
    kja_pose_block_v2 entities[KJA_POSE_MAX_ENTITIES];
} kja_pose_shared_v2;

#if defined(_MSC_VER)
#pragma pack(pop)
#endif

#if defined(__cplusplus)
static_assert(sizeof(kja_pose_bone_v2) == 28, "kja_pose_bone_v2 layout");
static_assert(sizeof(kja_pose_block_v2) == 1888, "kja_pose_block_v2 layout");
#endif

#endif
