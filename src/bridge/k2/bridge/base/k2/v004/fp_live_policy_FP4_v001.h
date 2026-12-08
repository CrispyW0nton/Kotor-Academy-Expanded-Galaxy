#pragma once
#include "../../protocol/kja_equipment_v001.h"
#include "fp_live_anim_FP4_v001.h"
namespace kja_fp4 {
enum class View { body, viewmodel, hidden };
enum class Reason { off, scene, held, owner, stale, action, family, animation, ready };
struct State {
    bool enabled = false, actions = false, first_person = false, action_mode = false, alive = false,
         animation_fresh = false;
    bool loading = false, dialogue = false, menu = false, held = false, knockdown = false, force = false, item = false,
         interaction = false;
    unsigned right_class = KJA_W_NONE, left_class = KJA_W_NONE;
    int torso_anim = -1, legs_anim = -1;
};
struct Decision {
    View view;
    Reason reason;
};
inline bool ranged(unsigned c) {
    return c >= KJA_W_PISTOL && c <= KJA_W_HEAVY;
}
inline Decision select(const State& s) {
    if (!s.enabled || !s.actions) return {View::body, Reason::off};
    if (s.loading || s.dialogue || s.menu || !s.alive) return {View::hidden, Reason::scene};
    if (s.held || s.knockdown || kja_fp4_anim::kind(s.torso_anim) == 2 || kja_fp4_anim::kind(s.legs_anim) == 2)
        return {View::hidden, Reason::held};
    if (!s.first_person || !s.action_mode) return {View::body, Reason::owner};
    if (!s.animation_fresh) return {View::body, Reason::stale};
    if (s.force || s.item || s.interaction) return {View::body, Reason::action};
    if (!ranged(s.right_class) ||
        (s.left_class != KJA_W_NONE && !(s.right_class == KJA_W_PISTOL && s.left_class == KJA_W_PISTOL)))
        return {View::body, Reason::family};
    if (kja_fp4_anim::kind(s.torso_anim) != 1 || kja_fp4_anim::kind(s.legs_anim) != 1)
        return {View::body, Reason::animation};
    return {View::viewmodel, Reason::ready};
}
}
