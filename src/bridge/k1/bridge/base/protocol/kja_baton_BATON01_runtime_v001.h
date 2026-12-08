#pragma once
// BATON01 partial candidate: value-only observation / qualification contract. v1 movement and CB04 sizes/offsets are
// UNCHANGED. No reserved bytes used.
#include "kja_equipment_v001.h"
#include <cmath>
#include <cstring>
namespace kja_baton {
// Append-only EQ12 class 13. Old v1.2 peers reject it. New v1.3 peers preserve valid native input/interaction metadata
// but grant NO contact kind or blade. This is a pending profile, never a geometry permission.
constexpr uint32_t Unqualified = 13u;
constexpr uint32_t ProfileVersion = 1;
struct Row {
    uint32_t item = KJA_ITEM_NONE, base = KJA_BASE_NONE;
    uint32_t itemtype = 0, wield = 0, type = 0, ranged = 0;
};
struct Observation {
    uint32_t actor = KJA_ITEM_NONE, area = KJA_ITEM_NONE;
    bool valid = false;
    Row hands[4]{}; // active right/left, spare right/left; LOCAL ONLY, not wire
};
inline bool wield1(const Row& r) {
    return r.item != KJA_ITEM_NONE && r.base != KJA_BASE_NONE && r.wield == 1 &&
           kja_classify_weapon(r.base, r.itemtype, r.wield, r.type, r.ranged) == KJA_W_MELEE;
}
inline bool matches(const Row& r, const kja_equipped_weapon& w) {
    return r.item == w.object_id && r.base == w.base_item;
}
inline bool mark_unqualified(kja_loadout& e, const Observation& o) {
    if (!o.valid || o.actor != e.player_id || !kja_valid_loadout(&e)) return false;
    kja_equipped_weapon* active[2] = {&e.right, &e.left};
    bool marked = false;
    for (unsigned h = 0; h < 2; ++h)
        if (wield1(o.hands[h]) && matches(o.hands[h], *active[h])) {
            active[h]->weapon_class = Unqualified;
            active[h]->blade_length_mm = 0;
            marked = true;
        }
    return marked;
}
inline bool marked(const kja_loadout& e) {
    return e.right.weapon_class == Unqualified || e.left.weapon_class == Unqualified;
}
// Future profile providers must bind both assets and the attachment basis to a receipt. These structures are NOT
// published or enabled by this candidate. Hashes are opaque SHA256 bytes, not a claim that a resource was read at
// runtime.
struct Profile {
    uint32_t version = ProfileVersion, id = 0, reviewed = 0;
    unsigned char k2_asset_sha256[32]{}, ja_asset_sha256[32]{};
    kja_vec3 grip_m{}, tip_m{}; // in a QUALIFIED common hand/attachment basis
    float radius_m = 0;
};
inline bool finite(kja_vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
inline float length_m(const Profile& p) {
    const float x = p.tip_m.x - p.grip_m.x, y = p.tip_m.y - p.grip_m.y, z = p.tip_m.z - p.grip_m.z;
    return std::sqrt(x * x + y * y + z * z);
}
inline bool nonzero_hash(const unsigned char* p) {
    unsigned v = 0;
    for (int n = 0; n < 32; ++n) v |= p[n];
    return v != 0;
}
inline bool valid_profile(const Profile& p) {
    const float length = length_m(p);
    return p.version == ProfileVersion && p.id && p.reviewed == 1 && nonzero_hash(p.k2_asset_sha256) &&
           nonzero_hash(p.ja_asset_sha256) && finite(p.grip_m) && finite(p.tip_m) && std::isfinite(length) &&
           length >= .05f && length <= 2.f && std::isfinite(p.radius_m) && p.radius_m >= .001f && p.radius_m <= .1f;
}
inline bool asset_matches(const Profile& p, const unsigned char* k2, const unsigned char* ja) {
    return valid_profile(p) && k2 && ja && !std::memcmp(p.k2_asset_sha256, k2, 32) &&
           !std::memcmp(p.ja_asset_sha256, ja, 32);
}
inline float length_ja(const Profile& p) {
    return valid_profile(p) ? length_m(p) * KJA_DEFAULT_UNITS_PER_METRE : 0.f;
}
// Offline contact probe of the profile's finite capsule. Not a JA trace or a substitute for native anatomy/visible
// attachment acceptance.
inline bool contains(const Profile& p, kja_vec3 point) {
    if (!valid_profile(p) || !finite(point)) return false;
    const kja_vec3 a = p.grip_m, b = p.tip_m;
    const float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
    float t = ((point.x - a.x) * dx + (point.y - a.y) * dy + (point.z - a.z) * dz) / (dx * dx + dy * dy + dz * dz);
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    const float x = point.x - a.x - t * dx, y = point.y - a.y - t * dy, z = point.z - a.z - t * dz;
    return x * x + y * y + z * z <= p.radius_m * p.radius_m;
}
// A blocked profile cannot become a queued strike when a usable weapon arrives. Render-only calls must not clear this
// latch: only real usercmd samples may.
struct AttackLatch {
    bool release_required = false;
    bool filter(bool denied, bool sampled, bool held) {
        if (denied) release_required = true;
        if (!denied && sampled && !held) release_required = false;
        return denied || release_required;
    }
};
static_assert(sizeof(kja_equipped_weapon) == 20 && sizeof(kja_loadout) == 104, "EQ12 unchanged");
static_assert(sizeof(kja_shared) == 2832, "movement ABI unchanged");
}
