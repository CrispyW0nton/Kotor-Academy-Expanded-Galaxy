// Additive side channel. No changes to v1/v2/EQUIP01/CB01 layouts. All positions/velocities use K2 metres. No damage
// authority, pointers or resources. K2 owns request; JA owns ring. Each block has its own whole-block seqlock. A
// request epoch changes across area/player/ownership changes. Ring session changes on a JA DLL restart. Readers
// baseline on a new session and discard stale events.
#ifndef KJA_VFX_VFX01_V002_H
#define KJA_VFX_VFX01_V002_H
#include "kja_equipment_v001.h"
#include <math.h>
#include <stddef.h>
#define KJA_VFX_NAME "Local\\EGTEST01_v002.KotorJABridge.vfx02"
#define KJA_VFX_MAGIC 0x31584656u
#define KJA_VFX_VERSION 2u
#define KJA_VFX_CAPACITY 128u
#define KJA_VFX_ACTIVE 1u
enum kja_vfx_kind { KJA_VFX_FIRE = 1, KJA_VFX_MOVE, KJA_VFX_IMPACT, KJA_VFX_DEFLECT, KJA_VFX_SWING, KJA_VFX_END };
enum kja_vfx_flags { KJA_VFX_ALT = 1, KJA_VFX_HITSCAN = 2, KJA_VFX_LEFT = 4 };
#pragma pack(push, 8)
typedef struct kja_vfx_event {
    uint32_t sequence, kind, projectile, owner, base_item, weapon_class, revision, flags, epoch, item_id;
    uint64_t qpc;
    uint32_t sim_ms, reserved2;
    kja_vec3 position, velocity, normal, endpoint;
} kja_vfx_event;
typedef struct kja_vfx_request {
    volatile uint32_t seq;
    uint32_t flags;
    uint64_t qpc;
    uint32_t epoch, player_id, revision, area_id;
} kja_vfx_request;
typedef struct kja_vfx_ring {
    volatile uint32_t seq;
    uint32_t frame;
    uint64_t qpc, session;
    uint32_t epoch, head, count, reserved;
    kja_vfx_event events[KJA_VFX_CAPACITY];
} kja_vfx_ring;
typedef struct kja_vfx_shared {
    uint32_t magic, version, total_size, reserved[13];
    kja_vfx_request request;
    kja_vfx_ring ring;
} kja_vfx_shared;
#pragma pack(pop)
static inline int kja_vfx_saber(uint32_t c) {
    return c >= KJA_W_SABER && c <= KJA_W_SHORT;
}
static inline int kja_vfx_finite(kja_vec3 v) {
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z) && fabs(v.x) < 1000000 && fabs(v.y) < 1000000 &&
           fabs(v.z) < 1000000;
}
static inline int kja_vfx_valid(const kja_vfx_event* e) {
    return e->kind >= KJA_VFX_FIRE && e->kind <= KJA_VFX_END && e->projectile && e->weapon_class <= KJA_W_UNKNOWN &&
           !(e->flags & ~(e->kind == KJA_VFX_END ? 0x47u : 7u)) && kja_vfx_finite(e->position) &&
           kja_vfx_finite(e->velocity) && kja_vfx_finite(e->normal) && kja_vfx_finite(e->endpoint);
}
static inline void kja_vfx_push(kja_vfx_ring* r, kja_vfx_event e) {
    e.sequence = ++r->head;
    e.epoch = r->epoch;
    r->events[e.sequence % KJA_VFX_CAPACITY] = e;
    if (r->count < KJA_VFX_CAPACITY) ++r->count;
}
// Called on an already coherent snapshot; unsigned distance supports wrap at 2^32.
static inline uint32_t kja_vfx_available(const kja_vfx_ring* r, uint32_t* cursor, uint32_t* lost) {
    if (r->count > KJA_VFX_CAPACITY) return 0;
    uint32_t distance = r->head - *cursor;
    if (distance > 0x7fffffffu) {
        *cursor = r->head;
        return 0;
    }
    if (distance > r->count) {
        *lost += distance - r->count;
        *cursor = r->head - r->count;
        distance = r->count;
    }
    return distance;
}
// A row reader is shared by the native loaded-2DA adapter and offline fixtures. Empty/**** cells are intentionally
// absent, never a request to load "****".
typedef int (*kja_vfx_cell)(void*, int, const char*, char*, size_t);
typedef struct kja_vfx_ammo {
    char model[17], shot[17], impact[17], muzzle[17];
} kja_vfx_ammo;
static inline int kja_vfx_resref(const char* s) {
    if (!s || !*s || !strcmp(s, "****")) return 0;
    size_t n = strlen(s);
    if (n > 16) return 0;
    for (size_t i = 0; i < n; ++i)
        if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= 'A' && s[i] <= 'Z') || (s[i] >= '0' && s[i] <= '9') ||
              s[i] == '_'))
            return 0;
    return 1;
}
static inline int kja_vfx_ammo_lookup(kja_vfx_cell read, void* ctx, int row, unsigned variant, kja_vfx_ammo* out) {
    memset(out, 0, sizeof(*out));
    if (row < 0 || row == 255 || variant > 1) return 0;
    const char* cols[4] = {variant ? "Model1" : "Model0", variant ? "ShotSound1" : "ShotSound0",
                           variant ? "ImpactSound1" : "ImpactSound0", "MuzzleFlash"};
    char* cells[4] = {out->model, out->shot, out->impact, out->muzzle};
    for (int i = 0; i < 4; ++i) {
        char value[128] = {0};
        if (read(ctx, row, cols[i], value, sizeof(value)) && kja_vfx_resref(value))
            memcpy(cells[i], value, strlen(value) + 1);
    }
    return out->model[0] || out->shot[0] || out->impact[0] || out->muzzle[0];
}
#ifdef __cplusplus
static_assert(sizeof(kja_vfx_event) == 104, "VFX01 event ABI");
static_assert(sizeof(kja_vfx_request) == 32 && sizeof(kja_vfx_ring) == 13352, "VFX01 blocks ABI");
static_assert(offsetof(kja_vfx_shared, ring) == 96 && sizeof(kja_vfx_shared) == 13448, "VFX01 mapping ABI");
#endif
#endif
