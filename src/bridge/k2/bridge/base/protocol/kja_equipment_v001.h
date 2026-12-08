// Protocol v1.2 extension. The v1 mapping and all old offsets stay intact. Equipment occupies K2 reserved[0..25] and JA
// reserved[0..19]. ST01 uses bits in K2 reserved[2] (loadout.flags) and JA reserved[31]. DLG01 owns K2 [26..29] and JA
// [20..30]. Use memcpy, not aliasing casts. The enclosing block's seqlock covers the entire extension. A missing tag is
// a v1.0/1.1 peer: preserve its previous equipment behavior.
#ifndef KJA_EQUIPMENT_V001_H
#define KJA_EQUIPMENT_V001_H
#include "kja_protocol.h"
#include <stddef.h>
#include <string.h>
#define KJA_EQUIP_TAG 0x32315145u /* EQ12 */
#define KJA_EQUIP_VALID 1u
#define KJA_EQUIP_ACTIVE_NORMALIZED 2u
// ST01 flag encoding: bit 2 present, bit 3 readable, bit 4 native saber gate, bits 8..15 signature 0x53, bits 16..31
// raw CurrentForm (0xffff unsupported). Bits 0..1 stay EQ12; 5..7 are unused. Old writers clear this atomically with
// the equipment prefix. Old readers ignore these extra bits. No tail overlap.
#define KJA_EQUIP_FORMS_PRESENT 4u
#define KJA_FORM_WIRE_SIGNATURE 0x5300u
#define KJA_FORM_WIRE_MASK 0xffffff1cu
#define KJA_FORM_UNSUPPORTED 0xffffu
#define KJA_FORM_TAG 0x31305453u /* ST01 */
#define KJA_FORM_READ_VALID 1u
#define KJA_FORM_SABER_ELIGIBLE 2u /* native 005763e0: right-hand lightsaber */
enum kja_form_id {
    KJA_FORM_NONE = 0,
    KJA_FORM_SHII_CHO = 258,
    KJA_FORM_MAKASHI,
    KJA_FORM_SORESU,
    KJA_FORM_ATARU,
    KJA_FORM_SHIEN,
    KJA_FORM_NIMAN,
    KJA_FORM_JUYO,
    KJA_FORM_FOCUS,
    KJA_FORM_POTENCY,
    KJA_FORM_AFFINITY,
    KJA_FORM_MASTERY
};
// JA SP saber_styles_t values, checked against the engine in the adapter.
enum kja_form_style {
    KJA_STYLE_NONE,
    KJA_STYLE_FAST,
    KJA_STYLE_MEDIUM,
    KJA_STYLE_STRONG,
    KJA_STYLE_DESANN,
    KJA_STYLE_TAVION,
    KJA_STYLE_DUAL,
    KJA_STYLE_STAFF
};
enum kja_form_status_flags {
    KJA_FS_PRESENT = 1,
    KJA_FS_VALID = 2,
    KJA_FS_ELIGIBLE = 4,
    KJA_FS_PENDING = 8,
    KJA_FS_STOCK_POSE = 16
};
#define KJA_ITEM_NONE 0x7f000000u
#define KJA_BASE_NONE 0xffffffffu

enum kja_weapon_class {
    KJA_W_NONE,
    KJA_W_SABER,
    KJA_W_STAFF,
    KJA_W_SHORT,
    KJA_W_MELEE,
    KJA_W_MELEE_STAFF,
    KJA_W_PISTOL,
    KJA_W_RIFLE,
    KJA_W_REPEATER,
    KJA_W_SNIPER,
    KJA_W_HEAVY,
    KJA_W_GRENADE,
    KJA_W_UNKNOWN,
    KJA_W_BATON_PENDING /* BATON01 v1.3: native wield-1, geometry unqualified */
};
enum kja_gender { KJA_SEX_UNKNOWN, KJA_SEX_MALE, KJA_SEX_FEMALE };
enum kja_blade_color {
    KJA_COLOR_DEFAULT,
    KJA_COLOR_RED,
    KJA_COLOR_ORANGE,
    KJA_COLOR_YELLOW,
    KJA_COLOR_GREEN,
    KJA_COLOR_BLUE,
    KJA_COLOR_PURPLE,
    // The K2 blade colours JKA lacks (JA shaders in kja_sabers_sbs_v001.pk3).
    KJA_COLOR_CYAN,
    KJA_COLOR_SILVER,
    KJA_COLOR_VIRIDIAN,
    KJA_COLOR_BRONZE
};
#define KJA_COLOR_LAST KJA_COLOR_BRONZE
// Weapon.color = blade colour enum (bits 0-7) | K2 item ModelVariation (bits 8-15; 0 = not published).
#define KJA_COLOR_ENUM(c) ((uint32_t)(c) & 0xffu)
#define KJA_COLOR_MV(c) (((uint32_t)(c) >> 8) & 0xffu)
#define KJA_COLOR_PACK(e, mv) (((uint32_t)(e) & 0xffu) | (((uint32_t)(mv) & 0xffu) << 8))
typedef struct kja_equipped_weapon {
    uint32_t object_id, base_item, weapon_class, color, blade_length_mm;
} kja_equipped_weapon;
typedef struct kja_loadout {
    uint32_t tag, revision, flags, active_set, gender, player_id;
    // K2 swaps slot contents, not a bank selector (005df920). active_set=0 means the normalized active pair below;
    // spare slots are never JA inventory.
    kja_equipped_weapon right, left, spare_right, spare_left;
} kja_loadout;
typedef struct kja_equipment_status {
    uint32_t tag, revision, valid, weapon, weapons, style, dual, gender;
    uint32_t blades_right, blades_left, color_right, color_left;
    uint32_t length_right_mm, length_left_mm, solid_right, solid_left;
    int32_t ammo;
    uint32_t attack_events, model_matches, sound_matches;
} kja_equipment_status;

// Decoded DIAGNOSTICS, not a wire struct. JA reserved[31] only: [0..11] actual readyAnim (4095=-1), [12..14] applied
// saber ordinal (0..7), [15..18] requested ordinal (0=none,1..11=258..268,15=unsupported), [19..23] flags, [24..27]
// apply counter modulo 16, [28..31] signature 0xa. The full 16-bit requested ID remains in the K2 loadout. Native
// torso/legs are already in v1. No combat decisions depend on this diagnostic word.
typedef struct kja_form_status {
    uint32_t tag, requested_form, applied_form;
    int32_t ready_anim;
    uint32_t flags, apply_count;
} kja_form_status;
static inline uint32_t kja_form_code(uint32_t raw) {
    return raw == 0 ? 0 : raw >= 258 && raw <= 268 ? raw - 257 : 15;
}
static inline uint32_t kja_form_from_code(uint32_t code) {
    return code == 0 ? 0 : code <= 11 ? code + 257 : KJA_FORM_UNSUPPORTED;
}
static inline void kja_put_form_status(kja_ja_block* b, const kja_form_status* s) {
    b->reserved[31] = 0xa0000000u | ((s->apply_count & 15u) << 24) | ((s->flags & 31u) << 19) |
                      (kja_form_code(s->requested_form) << 15) |
                      ((s->applied_form >= 258 && s->applied_form <= 264 ? s->applied_form - 257 : 0) << 12) |
                      ((uint32_t)s->ready_anim & 4095u);
}
static inline void kja_get_form_status(const kja_ja_block* b, kja_form_status* s) {
    uint32_t w = b->reserved[31];
    memset(s, 0, sizeof(*s));
    if ((w >> 28) != 10) return;
    s->tag = KJA_FORM_TAG;
    s->ready_anim = (w & 4095u) == 4095u ? -1 : (int32_t)(w & 4095u);
    s->applied_form = kja_form_from_code((w >> 12) & 7u);
    s->requested_form = kja_form_from_code((w >> 15) & 15u);
    s->flags = (w >> 19) & 31u;
    s->apply_count = (w >> 24) & 15u;
}
static inline int kja_form_present(const kja_loadout* e) {
    return (e->flags & KJA_EQUIP_FORMS_PRESENT) && (e->flags & 0xff00u) == KJA_FORM_WIRE_SIGNATURE;
}
static inline uint32_t kja_active_form(const kja_loadout* e) {
    return kja_form_present(e) ? e->flags >> 16 : 0;
}
static inline uint32_t kja_form_read_flags(const kja_loadout* e) {
    return kja_form_present(e) ? (e->flags >> 3) & 3u : 0;
}
static inline void kja_set_form(kja_loadout* e, uint32_t raw, uint32_t flags) {
    // Never truncate an unrepresentable mod ID into a recognized stock form.
    if (raw > 0xffffu) raw = KJA_FORM_UNSUPPORTED;
    e->flags = (e->flags & ~KJA_FORM_WIRE_MASK) | KJA_EQUIP_FORMS_PRESENT | KJA_FORM_WIRE_SIGNATURE |
               ((flags & 3u) << 3) | (raw << 16);
}
static inline int kja_form_known(uint32_t form) {
    return form == 0 || (form >= KJA_FORM_SHII_CHO && form <= KJA_FORM_MASTERY);
}
static inline int kja_form_valid(const kja_loadout* e) {
    return kja_form_present(e) && (e->flags & KJA_EQUIP_VALID) && (kja_form_read_flags(e) & KJA_FORM_READ_VALID) &&
           kja_form_known(kja_active_form(e));
}
static inline uint32_t kja_saber_form(const kja_loadout* e) {
    // Classification includes short and off-hand-only sabers. K2 still owns native bonus eligibility; no new numerical
    // bonuses are synthesized.
    const unsigned r = e->right.weapon_class, l = e->left.weapon_class;
    const int ro = r == KJA_W_SABER || r == KJA_W_SHORT, lo = l == KJA_W_SABER || l == KJA_W_SHORT;
    const int shape = (ro && (lo || l == KJA_W_NONE)) || (r == KJA_W_NONE && lo) ||
                      (r == KJA_W_STAFF && l == KJA_W_NONE) || (r == KJA_W_NONE && l == KJA_W_STAFF);
    const uint32_t raw = kja_active_form(e);
    return kja_form_valid(e) && shape && raw >= 258 && raw <= 264 ? raw : 0;
}
static inline uint32_t kja_form_style_for(uint32_t saber_form, uint32_t equipment_style) {
    if (equipment_style != KJA_STYLE_MEDIUM) return equipment_style; /* staff/dual geometry wins */
    switch (saber_form) {
        case KJA_FORM_MAKASHI:
        case KJA_FORM_SORESU: return KJA_STYLE_FAST;
        case KJA_FORM_ATARU: return KJA_STYLE_TAVION;
        case KJA_FORM_SHIEN: return KJA_STYLE_STRONG;
        case KJA_FORM_JUYO: return KJA_STYLE_DESANN;
        default: return equipment_style;
    }
}
// Testable safe-boundary policy: never cancel a strike, lock, throw or pain animation to adopt a form. Equipment
// replacement still uses EQUIP01 rules.
static inline int kja_form_can_switch(int neutral, int weapon_time, int torso_time, int in_flight, int in_lock,
                                      int alive) {
    return neutral && weapon_time <= 0 && torso_time <= 0 && !in_flight && !in_lock && alive;
}

static inline void kja_put_loadout(kja_k2_block* b, const kja_loadout* e) {
    memcpy(b->reserved, e, sizeof(*e));
}
static inline void kja_get_loadout(const kja_k2_block* b, kja_loadout* e) {
    memcpy(e, b->reserved, sizeof(*e));
}
static inline void kja_put_equipment_status(kja_ja_block* b, const kja_equipment_status* s) {
    memcpy(b->reserved, s, sizeof(*s));
}
// Runtime fields from the loaded baseitems.2da row, returned by GetBaseItem: weaponwield +8, weapontype +9,
// rangedweapon +0x1a, itemtype +0xac. Thus appended/modded rows with the same semantics also classify correctly.
static inline uint32_t kja_classify_weapon(uint32_t base, uint32_t itemtype, uint32_t wield, uint32_t type,
                                           uint32_t ranged) {
    if (base == KJA_BASE_NONE) return KJA_W_NONE;
    if (itemtype == 41) return KJA_W_SABER;
    if (itemtype == 39) return KJA_W_STAFF;
    if (itemtype == 40) return KJA_W_SHORT;
    if (itemtype == 6) return KJA_W_GRENADE;
    if (ranged) {
        if (wield == 4) return KJA_W_PISTOL;
        if (wield == 5) return base == 21 ? KJA_W_SNIPER : KJA_W_RIFLE;
        if (wield == 6) return base == 24 ? KJA_W_HEAVY : KJA_W_REPEATER;
    } else if (type && wield >= 1 && wield <= 3) {
        return wield == 3 ? KJA_W_MELEE_STAFF : KJA_W_MELEE;
    }
    return KJA_W_UNKNOWN;
}
static inline int kja_blade_class(uint32_t c) {
    return c >= KJA_W_SABER && c <= KJA_W_MELEE_STAFF;
}
static inline int kja_one_hand_blade(uint32_t c) {
    return c == KJA_W_SABER || c == KJA_W_SHORT || c == KJA_W_MELEE;
}
static inline int kja_valid_weapon(const kja_equipped_weapon* w) {
    return w->weapon_class <= KJA_W_BATON_PENDING && KJA_COLOR_ENUM(w->color) <= KJA_COLOR_LAST &&
           (w->color >> 16) == 0 && w->blade_length_mm <= 2000;
}
// K2 colour index (a_createpcsaber / 003EBO_PC_Lightsaber: 0 cyan = the "White" templates, 1 red, 2 green, 3 blue, 4
// yellow, 5 violet, 6 orange, 7 silver, 8 bronze, 9 viridian) -> blade colour enum.
static inline uint32_t kja_k2_colour_enum(uint32_t k2_index) {
    static const unsigned char m[10] = {KJA_COLOR_CYAN,   KJA_COLOR_RED,     KJA_COLOR_GREEN,  KJA_COLOR_BLUE,
                                        KJA_COLOR_YELLOW, KJA_COLOR_PURPLE,  KJA_COLOR_ORANGE, KJA_COLOR_SILVER,
                                        KJA_COLOR_BRONZE, KJA_COLOR_VIRIDIAN};
    return k2_index < 10u ? m[k2_index] : (uint32_t)KJA_COLOR_DEFAULT;
}
// Lightsaber ModelVariation -> blade colour. Native long (w_Lghtsbr_NNN; 6 = the unused red model) and short/double
// (w_ShortSbr_NNN / w_Dblsbr_NNN) variations of the K2 colour templates; 92-247 = the KJA MV block.
static inline uint32_t kja_saber_mv_colour(uint32_t weapon_class, uint32_t mv) {
    static const signed char lng[12] = {-1, 3, 1, 2, 4, 5, 1, 6, 0, 9, 7, 8};
    static const signed char shd[11] = {-1, 3, 1, 2, 4, 5, 6, 0, 9, 7, 8};
    if (mv >= 92u && mv <= 247u) return kja_k2_colour_enum((mv - 92u) % 12u);
    if (weapon_class == KJA_W_SABER && mv < 12u && lng[mv] >= 0) return kja_k2_colour_enum((uint32_t)lng[mv]);
    if ((weapon_class == KJA_W_SHORT || weapon_class == KJA_W_STAFF) && mv < 11u && shd[mv] >= 0)
        return kja_k2_colour_enum((uint32_t)shd[mv]);
    return KJA_COLOR_DEFAULT;
}
static inline int kja_valid_loadout(const kja_loadout* e) {
    return e->tag == KJA_EQUIP_TAG && (e->flags & KJA_EQUIP_VALID) && e->active_set == 0 &&
           e->gender <= KJA_SEX_FEMALE && kja_valid_weapon(&e->right) && kja_valid_weapon(&e->left) &&
           kja_valid_weapon(&e->spare_right) && kja_valid_weapon(&e->spare_left);
}
#ifdef __cplusplus
static_assert(sizeof(kja_loadout) == 104, "EQ12 wire layout unchanged");
static_assert(offsetof(kja_loadout, flags) == 8, "ST01 flag word");
static_assert(sizeof(kja_form_status) == 24, "ST01 decoded status (wire is one word)");
static_assert(sizeof(kja_equipment_status) == 80, "v1.2 equipment status size");
static_assert(offsetof(kja_k2_block, reserved) == 2332, "v1.1 reserved offset");
static_assert(offsetof(kja_ja_block, reserved) == 184, "v1 JA reserved offset");
static_assert(sizeof(kja_shared) == 2832 && sizeof(kja_k2_block) == 2456 && sizeof(kja_ja_block) == 312,
              "v1.2 ABI unchanged");
#endif
#endif
