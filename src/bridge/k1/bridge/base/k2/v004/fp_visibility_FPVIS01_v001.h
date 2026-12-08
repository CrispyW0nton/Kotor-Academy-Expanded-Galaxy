#pragma once
#include "fp_weapon_core_FPWEAPON01_v001.h"
namespace kja_fpvis {
// A camera pass, not a simulation tick or last successful HUD draw, owns masking. No address here is dereferenced; the
// adapter must freshly resolve every token.
struct Pass {
    uint64_t serial = 0;
    uint32_t frame = 0;
    uintptr_t module = 0, camera = 0, body = 0;
    uintptr_t weapon = 0, weapon_model = 0, weapon_root = 0, weapon_node = 0;
    uintptr_t left_weapon = 0, left_weapon_model = 0, left_weapon_root = 0, left_weapon_node = 0;
    bool owned_only = false;
    uint64_t pose_owner = 0;
    uintptr_t private_view = 0, private_scene = 0, private_arms = 0, private_camera = 0;
    unsigned private_weapons = 0;
    bool valid() const {
        if (!serial || !module || !camera || !body) return false;
        const bool any_left = left_weapon || left_weapon_model || left_weapon_root || left_weapon_node;
        const bool full_left = left_weapon && left_weapon_model && left_weapon_root && left_weapon_node;
        if (any_left && !full_left) return false;
        if (owned_only)
            return !any_left && !weapon && !weapon_model && !weapon_root && !weapon_node && pose_owner &&
                   private_view && private_scene && private_arms && private_camera && private_weapons <= 2;
        return weapon && weapon_model && weapon_root && weapon_node && !pose_owner && !private_view && !private_scene &&
               !private_arms && !private_camera && !private_weapons;
    }
    bool operator==(const Pass& b) const {
        return serial == b.serial && frame == b.frame && module == b.module && camera == b.camera && body == b.body &&
               weapon == b.weapon && weapon_model == b.weapon_model && weapon_root == b.weapon_root &&
               weapon_node == b.weapon_node && left_weapon == b.left_weapon &&
               left_weapon_model == b.left_weapon_model && left_weapon_root == b.left_weapon_root &&
               left_weapon_node == b.left_weapon_node && owned_only == b.owned_only && pose_owner == b.pose_owner &&
               private_view == b.private_view && private_scene == b.private_scene && private_arms == b.private_arms &&
               private_camera == b.private_camera && private_weapons == b.private_weapons;
    }
};
class Visibility {
    Pass pass_{};
    kja_fpweapon::Frame key_{};
    bool held_ = false, consumed_ = false, masked_ = false;

public:
    void clear() {
        pass_ = {};
        key_ = {};
        held_ = consumed_ = masked_ = false;
    }
    bool active() const { return held_; }
    bool consumed() const { return consumed_; }
    const Pass& pass() const { return pass_; }
    bool begin(const Pass& p, const kja_fpweapon::Frame& f, bool prepared) {
        clear();
        if (!prepared || !p.valid() || !f.visible() || !kja_fpweapon::qualified_grip(f) ||
            p.owned_only != (!f.drawn && f.holstered_presentation) ||
            bool(p.left_weapon) != (!p.owned_only && kja_fpweapon::present(f.equipment.hands[1].id)))
            return false;
        pass_ = p;
        key_ = f;
        held_ = true;
        return true;
    }
    bool matches(const Pass& p, const kja_fpweapon::Frame& f) const {
        return held_ && p == pass_ && f.visible() && kja_fpweapon::qualified_grip(f) && key_.arms.id == f.arms.id &&
               key_.equipment.same_content(f.equipment) && key_.arms.paused == f.arms.paused && key_.drawn == f.drawn &&
               key_.holstered_presentation == f.holstered_presentation;
    }
    // Only the camera completion path may refresh an owned-only proof after this frame's native private pair transition.
    // All surviving allocation and equipment/camera identities must remain exact; no downstream HUD refresh.
    bool refresh_owned(const Pass& p, const kja_fpweapon::Frame& f, bool prepared) {
        if (!prepared || !held_ || !masked_ || consumed_ || !pass_.owned_only || !p.owned_only || !p.valid() ||
            !f.visible() || f.drawn || !f.holstered_presentation || !kja_fpweapon::qualified_grip(f) ||
            pass_.serial != p.serial || pass_.frame != p.frame || pass_.module != p.module ||
            pass_.camera != p.camera || pass_.body != p.body || pass_.private_view != p.private_view ||
            pass_.private_scene != p.private_scene || pass_.private_arms != p.private_arms ||
            pass_.private_camera != p.private_camera || !(key_.arms.id == f.arms.id) ||
            !key_.equipment.same_content(f.equipment) || key_.arms.paused != f.arms.paused || key_.drawn != f.drawn ||
            key_.holstered_presentation != f.holstered_presentation)
            return false;
        pass_ = p;
        return true;
    }
    void commit_masks() {
        if (held_) masked_ = true;
    }
    bool consume(const Pass& p, const kja_fpweapon::Frame& f) {
        if (!masked_ || consumed_ || !matches(p, f)) return false;
        consumed_ = true;
        return true;
    }
};
// Render transaction bits are deliberately absent: KjaFrame clears them before accepted FIRE dispatch. The supplied
// boundary is current FPV01 authority.
inline bool presentation_authority(bool boundary, bool action, bool ja_owner, bool active, bool paused) {
    return boundary && action && ((ja_owner && active) || paused);
}
}
