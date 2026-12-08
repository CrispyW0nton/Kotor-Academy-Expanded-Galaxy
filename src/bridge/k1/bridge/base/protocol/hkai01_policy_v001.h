#pragma once
#include <cstdint>

namespace kja_hkai01 {
constexpr uint32_t first_stage = 0xd518u;
constexpr uint32_t clip_mask = 0x0f000000u;
constexpr unsigned clip_shift = 24;
constexpr int rocket_tell_ms = 750;
constexpr int rocket_timeout_ms = 1350;
constexpr int rocket_rearm_ms = 12000;
constexpr float close_m = 2.4f;
constexpr uint32_t shield_spell = 110;
constexpr uint32_t wrist_base = 76;
constexpr uint32_t wrist_spell = 190;
constexpr const char* wrist_item = "hka01_wrist";

enum class Clip : uint32_t {
    none,
    aim,
    fire,
    strafe_left,
    strafe_right,
    evade,
    cover,
    launcher,
    flamethrower,
    melee,
    hit,
    death,
    evade_left,
    evade_right,
    stagger,
    flame_loop
};

inline const char* name(Clip clip) {
    switch (clip) {
        case Clip::aim: return "kja_hk_aim";
        case Clip::fire: return "kja_hk_fire";
        case Clip::strafe_left: return "kja_hk_strfl";
        case Clip::strafe_right: return "kja_hk_strfr";
        case Clip::evade: return "kja_hk_evadb";
        case Clip::cover: return "kja_hk_covlp";
        case Clip::launcher: return "kja_hk_wrist";
        case Clip::flamethrower: return "kja_hk_flmin";
        case Clip::melee: return "kja_hk_bash";
        case Clip::hit: return "kja_hk_hitf";
        case Clip::death: return "kja_hk_die";
        case Clip::evade_left: return "kja_hk_evadl";
        case Clip::evade_right: return "kja_hk_evadr";
        case Clip::stagger: return "kja_hk_stagr";
        case Clip::flame_loop: return "kja_hk_flmlp";
        default: return nullptr;
    }
}

inline bool tagged(uint32_t word) {
    const auto marker = word >> 16;
    return marker >= first_stage && marker <= first_stage + 2 && ((word >> 13) & 7u) == 4u && ((word >> 11) & 3u) != 0;
}

inline uint32_t stamp(uint32_t word, unsigned stage) {
    return stage >= 1 && stage <= 3 && (word >> 16) >= 0xd513u && (word >> 16) <= 0xd516u &&
                   ((word >> 13) & 7u) == 4u && ((word >> 11) & 3u) != 0
               ? (word & 0xffffu) | ((first_stage + stage - 1) << 16)
               : word;
}

inline uint32_t status(Clip clip) {
    return uint32_t(clip) << clip_shift;
}

inline Clip clip(uint32_t flags) {
    const auto value = Clip((flags & clip_mask) >> clip_shift);
    return name(value) ? value : Clip::none;
}

inline bool rocket_range(float metres) {
    return metres >= 8.f && metres <= 12.f;
}
inline bool shield_threat(int hp, int max_hp, float range) {
    return hp > 0 && max_hp > 0 && int64_t(hp) * 4 <= int64_t(max_hp) * 3 && range <= 12.f;
}

inline bool finite_round(uint32_t charges, uint32_t cost) {
    return charges > 0 && charges <= 3 && cost == 6;
}

inline float aim_cone(bool advanced, bool continuing) {
    return advanced ? (continuing ? 12.f : 7.f) : (continuing ? 18.f : 12.f);
}

inline int flank_side(unsigned count, unsigned rank, unsigned turn) {
    return count >= 2 && rank == (turn % count + 1) % count ? ((turn & 1) ? -1 : 1) : 0;
}
}
