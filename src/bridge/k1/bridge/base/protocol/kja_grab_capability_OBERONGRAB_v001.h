#pragma once
// OBERONGRAB: profile capabilities. Original RANCOR02 contract remains the first row.
#include "kja_creature_CREATURE02_v001.h"
#include <cstring>
namespace kja_og {
constexpr uint32_t TrackingOff = 1u << 20;
constexpr uint32_t SliceEnabled = 1u << 8, HandCut = 1u << 9;
struct Capability {
    uint16_t profile;
    bool extended;
    float scale;
    const char *hand, *forearm, *jaw, *pain;
    const char* clip[12];
};
inline constexpr Capability capabilities[] = {
    {KJA_CR_P_RANCOR,
     false,
     1.4f,
     "Ran_handR",
     "Ran_ForearmR",
     "Ran_Jaw",
     "cspasm",
     {"kjr_grab_lo", "kjr_grab_mid", "kjr_grab_hi", "kjr_hold_sniff", "kjr_hold_drop", "kjr_bite", "kjr_eat",
      "kjr_throw", "kjr_smack_r", "kjr_smack_l", "kjr_lunge_bite", "kjr_roar"}},
    {KJA_CR_P_OBERON135,
     true,
     1.35f,
     "Ran_handR",
     "Ran_ForearmR",
     "Ran_Jaw",
     "cdamages",
     {"g0a2", "g0a2", "g0a2", "cpause1", "cdodgeg", "g0a2", "g0a2", "g0a2", "g0a1", "g0a2", "g0a2", "ctaunt"}},
    {KJA_CR_P_OBERON_F,
     true,
     1.60f,
     "Ran_handR",
     "Ran_ForearmR",
     "Ran_Jaw",
     "cdamages",
     {"g0a2", "g0a2", "g0a2", "cpause1", "cdodgeg", "g0a2", "g0a2", "g0a2", "g0a1", "g0a2", "g0a2", "ctaunt"}}};
inline const Capability* capability(uint16_t p, bool extended = true) {
    for (const auto& c : capabilities)
        if (c.profile == p && (!c.extended || extended)) return &c;
    return nullptr;
}
inline bool extended(uint16_t p) {
    const auto* c = capability(p);
    return c && c->extended;
}
inline bool limb(const Capability& c, const char* bone) {
    if (!bone) return false;
    if (!std::strcmp(c.hand, bone) || !std::strcmp(c.forearm, bone)) return true;
    // These are verified descendants of Ran_handR in BOTH Oberon models and the reference rancor.
    static const char* fingers[] = {"Ran_Thumb_01_R", "Ran_Thumb_02_R", "Ran_Index_01_R", "Ran_Index_02_R",
                                    "Ran_Index_03_R", "Ran_Mid_01_R",   "Ran_Mid_02_R",   "Ran_Mid_03_R",
                                    "Ran_Pink_01_R",  "Ran_Pink_02_R"};
    for (const auto* n : fingers)
        if (!std::strcmp(n, bone)) return true;
    return false;
}
struct LimbDamage {
    uint32_t serial = 0, hits = 0, session = 0, sequence = 0;
    int damage = 0;
    bool hit(uint32_t hold, uint32_t sess, uint32_t seq, int hp, int threshold) {
        if (serial != hold) {
            *this = LimbDamage{};
            serial = hold;
        }
        if (!hold || !sess || !seq || hp <= 0 || (session == sess && int32_t(seq - sequence) <= 0)) return false;
        session = sess;
        sequence = seq;
        ++hits;
        damage += hp;
        return damage >= threshold;
    }
};
} // namespace kja_og
