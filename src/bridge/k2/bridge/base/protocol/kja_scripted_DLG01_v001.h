// DLG01 additive v1.3. K2 reserved[26..29], JA reserved[20..30]. All v1 offsets/sizes, names and the v2 layout remain
// unchanged. No pointers cross the wire. The containing block seqlock covers these words.
#ifndef KJA_SCRIPTED_DLG01_V001_H
#define KJA_SCRIPTED_DLG01_V001_H
#include "kja_protocol.h"
#include <stddef.h>
#include <string.h>
#define KJA_SCRIPT_TAG 0x33314c44u /* DL13 */
enum kja_script_flags {
    KJA_SCRIPT_BLOCKED = 1u,      /* K2 owns input, camera, body and animation */
    KJA_SCRIPT_FOLLOW_VALID = 2u, /* current K2 player pose exists */
    KJA_SCRIPT_OBSERVER352 = 8u,
    KJA_SCRIPT_RESUMING = 4u /* final K2 pose must be acknowledged first */
};
enum kja_script_reason {
    KJA_SCRIPT_NONE,
    KJA_SCRIPT_SERVER_DIALOGUE,
    KJA_SCRIPT_CLIENT_DIALOGUE,
    KJA_SCRIPT_APPROACH,
    KJA_SCRIPT_CUTSCENE,
    KJA_SCRIPT_STUNT,
    KJA_SCRIPT_MOVIE,
    KJA_SCRIPT_PARTY,
    KJA_SCRIPT_GUI,
    KJA_SCRIPT_PAUSE,
    KJA_SCRIPT_LOADING,
    KJA_SCRIPT_NO_PLAYER,
    KJA_SCRIPT_READ_FAULT,
    KJA_SCRIPT_RESUME,
    KJA_SCRIPT_CLASSIC
};
typedef struct kja_script_state {
    uint32_t tag, flags, reason, epoch;
} kja_script_state;
enum kja_script_status_flags {
    KJA_SCRIPT_FROZEN = 1u,
    KJA_SCRIPT_FOLLOWED = 2u,
    KJA_SCRIPT_RESUME_SAFE = 4u /* final JA box is clear, allowing at most SP's 1-unit floor lift */
};
typedef struct kja_script_status {
    uint32_t tag, epoch, host_frame, flags, force_active;
    int32_t weapon_time, weapon_state, saber_move;
    uint32_t buttons, cancellations, world_time;
} kja_script_status;
static inline void kja_put_script(kja_k2_block* b, const kja_script_state* s) {
    memcpy(b->reserved + 26, s, sizeof(*s));
}
static inline kja_script_state kja_get_script(const kja_k2_block* b) {
    kja_script_state s;
    memcpy(&s, b->reserved + 26, sizeof(s));
    return s;
}
static inline int kja_script_blocked(const kja_k2_block* b) {
    kja_script_state s = kja_get_script(b);
    return s.tag == KJA_SCRIPT_TAG && (s.flags & (KJA_SCRIPT_BLOCKED | KJA_SCRIPT_RESUMING));
}
static inline void kja_put_script_status(kja_ja_block* b, const kja_script_status* s) {
    memcpy(b->reserved + 20, s, sizeof(*s));
}
static inline kja_script_status kja_get_script_status(const kja_ja_block* b) {
    kja_script_status s;
    memcpy(&s, b->reserved + 20, sizeof(s));
    return s;
}
#ifdef __cplusplus
static_assert(sizeof(kja_script_state) == 16 && sizeof(kja_script_status) == 44, "DL13 payload");
static_assert(offsetof(kja_k2_block, reserved) + 26 * 4 == 2436, "DL13 K2 offset");
static_assert(offsetof(kja_ja_block, reserved) + 20 * 4 == 264, "DL13 JA offset");
static_assert(sizeof(kja_shared) == 2832 && sizeof(kja_k2_block) == 2456 && sizeof(kja_ja_block) == 312, "DL13 ABI");
#endif
#endif
