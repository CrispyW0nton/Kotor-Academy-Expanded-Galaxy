// Included after Brain in the CREATURE02 policy namespace.
namespace creatureai01 {

inline bool applies(uint16_t profile) {
    return profile >= KJA_CR_P_ZAKKEG && profile <= KJA_CR_P_OBERON_F;
}

inline bool front_attack(float bearing) {
    return std::fabs(bearing) < 90.f * DEG;
}

inline void plant(Brain& brain) {
    brain.speed = brain.want_speed = 0.f;
    brain.move_dir = V3{0.f, 0.f, 0.f};
    brain.pivoting = false;
    brain.loco = Loco::Hold;
}

inline void turn(Brain& brain, float bearing) {
    plant(brain);
    brain.want_yaw = wrap(brain.yaw + bearing);
    brain.pivoting = true;
    brain.loco = Loco::Reposition;

    const Creature& creature = brain.C();
    const char* clip = bearing > 0.f ? "chturnl" : "chturnr";
    const int index = creature.clip_index(clip);
    if (index >= 0) {
        if (brain.cur_clip != uint16_t(index) || brain.cur_loop) {
            brain.request_clip(clip, 0, false);
        }
        return;
    }

    // An unqualified or opposite-direction clip never substitutes for a turn.
    brain.request_clip(creature.loco_clip[0].c_str(), 0, true);
}

} // namespace creatureai01
