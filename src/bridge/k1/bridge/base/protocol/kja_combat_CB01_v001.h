// CB02 v4: separate mapping; v1 equipment and v2 pose ABI are unchanged. K2 owns k2 (entities/ack/HP); JA owns ja (hit
// ring). All coordinates are K2 metres. Every block is single-writer seqlocked. No pointers, native bools or size_t.
#ifndef KJA_COMBAT_CB01_V001_H
#define KJA_COMBAT_CB01_V001_H
#include "kja_equipment_v001.h"
#define KJA_COMBAT_NAME "Local\\EGTEST01_v002.KotorJABridge.combat.v4"
#define KJA_COMBAT_MAGIC 0x34434a4bu
#define KJA_COMBAT_VERSION 4u
#define KJA_CB_ENTITIES 64u
#define KJA_CB_EVENTS 128u
#define KJA_CB_VERDICTS 32u
enum kja_cb_flags { KJA_CB_ENABLED = 1, KJA_CB_NATIVE_DAMAGE = 2 };
enum kja_cb_entity_flags { KJA_CB_ALIVE = 1, KJA_CB_SABER_DEFENDER = 2 };
// Bits 16..23 of entity flags hold the movement radius in cm (0 = legacy).
#define KJA_CB_CREATUREHULL50_SHIFT 16u
#define KJA_CB_CREATUREHULL50_MIN_CM 15u
#define KJA_CB_CREATUREHULL50_MAX_CM 125u
enum kja_cb_kind { KJA_CB_SABER = 1, KJA_CB_BLASTER = 2, KJA_CB_MELEE = 3 };
enum kja_cb_result { KJA_CB_CONTACT = 0, KJA_CB_LANDED = KJA_CB_CONTACT, KJA_CB_BLOCKED = 1, KJA_CB_DODGED = 2 };
enum kja_cb_location { KJA_CB_GENERIC = 0, KJA_CB_HEAD = 1, KJA_CB_TORSO = 2, KJA_CB_ARM = 3, KJA_CB_LEG = 4 };
#pragma pack(push, 8)
typedef struct kja_cb_entity {
    uint32_t object_id, generation, flags, weapon_class;
    kja_vec3 feet;
    float yaw, radius, height;
    int32_t hp;
    uint32_t reserved;
} kja_cb_entity;
typedef struct kja_cb_event {
    uint32_t sequence, host_epoch, target_generation, attacker;
    uint32_t target, item_id, loadout_revision, weapon_class;
    uint32_t kind, location, critical_hint, result;
    uint32_t hand, attack_token;
    uint64_t qpc;
    kja_vec3 point;
    uint32_t reserved;
} kja_cb_event;
// Raw K2 outcomes: melee parry is presentation of MISS, never result 8.
enum kja_cb_native_result {
    KJA_CB_HIT = 1,
    KJA_CB_CRIT = 2,
    KJA_CB_AUTO = 3,
    KJA_CB_MISS = 4,
    KJA_CB_DEFLECT = 8,
    KJA_CB_REFLECT = 9,
    KJA_CB_SHIELD = 10
};
enum kja_cb_verdict_status {
    KJA_CB_VS_ROLLED = 0,
    KJA_CB_VS_REJECTED = 1,
    KJA_CB_VS_DRY = 2,
    KJA_CB_VS_NATIVE_REJECT = 3,
    KJA_CB_VS_FAULT = 4
};
enum kja_cb_verdict_flags {
    KJA_CB_VF_BLADE_DEFENDER = 1,
    KJA_CB_VF_KILLED = 2,
    KJA_CB_VF_K2_PARRY = 4,
    KJA_CB_VF_K2_DODGE = 8,
    KJA_CB_VF_INCOMING = 0x80
};
typedef struct kja_cb_verdict {
    uint32_t ordinal, host_epoch, producer_session, event_sequence, attack_token;
    uint32_t attacker, target, target_generation;
    uint16_t status;
    uint8_t result, hand, natural;
    int8_t bonus;
    uint8_t defense, flags;
    int16_t damage, target_hp;
    uint32_t reserved;
    uint64_t qpc;
} kja_cb_verdict;
typedef struct kja_cb_k2 {
    volatile uint32_t seq;
    uint32_t host_epoch;
    uint64_t qpc;
    uint32_t flags, combat_mode, player_id, area_id;
    uint32_t ack_session, ack_sequence, accepted, rejected;
    uint32_t faults, entity_count, reaction_sequence, last_damager;
    int32_t player_hp, player_max_hp;
    uint32_t reserved[2];
    kja_cb_entity entities[KJA_CB_ENTITIES];
    uint32_t verdict_head, verdict_reserved;
    kja_cb_verdict verdicts[KJA_CB_VERDICTS];
} kja_cb_k2;
typedef struct kja_cb_ja {
    volatile uint32_t seq;
    uint32_t producer_session;
    uint64_t qpc;
    uint32_t head, dropped, proxy_count, verdict_seen;
    kja_cb_event events[KJA_CB_EVENTS];
} kja_cb_ja;
typedef struct kja_cb_shared {
    uint32_t magic, version, total_size, reserved[13];
    kja_cb_k2 k2;
    kja_cb_ja ja;
} kja_cb_shared;
#pragma pack(pop)
#ifdef __cplusplus
static_assert(sizeof(kja_cb_verdict) == 56, "CB02 verdict ABI");
static_assert(offsetof(kja_cb_verdict, qpc) == 48, "CB02 QPC ABI");
static_assert(offsetof(kja_cb_k2, entities) == 80 && offsetof(kja_cb_k2, verdict_head) == 3152,
              "CB01 K2 prefix preserved");
static_assert(offsetof(kja_cb_shared, ja) == 5016, "CB02 JA block offset");
static_assert(offsetof(kja_cb_ja, events) == 32, "CB01 JA prefix preserved");
static_assert(sizeof(kja_cb_entity) == 48, "CB01 entity ABI");
static_assert(sizeof(kja_cb_event) == 80, "CB01 event ABI");
static_assert(sizeof(kja_cb_k2) == 4952, "CB01 K2 ABI");
static_assert(sizeof(kja_cb_ja) == 10272, "CB01 JA ABI");
static_assert(sizeof(kja_cb_shared) == 15288, "CB01 shared ABI");
#endif
#endif
