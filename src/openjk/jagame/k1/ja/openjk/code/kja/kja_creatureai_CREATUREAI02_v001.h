// Included in kja_cr02 after the CREATUREAI01 helpers.
namespace creatureai02 {

inline bool orbit(Brain& brain, const StepIn& in, Services& services,
                  Coordinator& coordinator, float distance, float dt) {
    const Creature& creature = brain.C();
    if (creature.pack != 3 || !in.tgt.valid || in.tgt.follow_only ||
        !in.tgt.on_screen || !in.tgt.reachable || dt <= 0.f || brain.in_punish()) {
        return false;
    }
    const float spacing = creature.hull_r + in.tgt.col.radius + .85f;
    if (distance < .01f || distance > spacing + .65f ||
        (brain.att != Att::Rest && coordinator.melee_holders(in.tgt.id) == 0)) {
        return false;
    }

    V3 radial = brain.feet - in.tgt.col.feet;
    radial.z = 0.f;
    radial = radial * (1.f / distance);
    const float side = (brain.slot & 1) ? -1.f : 1.f;
    const V3 tangent{-radial.y * side, radial.x * side, 0.f};
    const V3 goal = tangent + radial * clampf((spacing - distance) * 1.5f, -.8f, .8f);
    const float desired_yaw = std::atan2(goal.y, goal.x);
    const float error = wrap(desired_yaw - brain.yaw);
    if (std::fabs(error) > 25.f * DEG) {
        creatureai01::turn(brain, error);
        return true;
    }

    brain.want_yaw = desired_yaw;
    brain.pivoting = false;
    brain.move_dir = fwd(brain.yaw);
    brain.want_speed = creature.walk * .72f;
    const V3 previous = brain.feet;
    const MoveResult moved = travel(services, previous,
        previous + brain.move_dir * (brain.want_speed * dt), creature.hull_r);
    brain.feet = moved.end;
    brain.speed = len2d(brain.feet - previous) / dt;
    const bool moving = brain.speed > .05f;
    brain.loco = moving ? Loco::Circle : Loco::Hold;
    if (!moving) brain.speed = brain.want_speed = 0.f;
    const std::string& clip = creature.loco_clip[moving ? 1 : 0];
    if (!clip.empty()) brain.request_clip(clip.c_str(), 0, true);
    return true;
}

} // namespace creatureai02
