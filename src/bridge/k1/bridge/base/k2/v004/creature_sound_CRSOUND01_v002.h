#pragma once
// Copy of creature_sound_CRSOUND01_v001.h (kept) plus.
//  * The Borhek bank plays the creature's OWN recordings already installed beside c_borhek.mdl in the player's
//    Override. Swing / footstep have no own recording: none is played.
//  * Only 3 are installed.
// Fixed local-audio allowlist. No TLK, SSF, protocol or native-address changes.
#include <cstdint>
#include <cstring>
namespace kja_crsound {
enum Event { Roar, Idle, Step, Tell, Swing, Hit, Pain, Death, BreathTell, Breath, Chomp, Shake, Wall, Count };
inline const char* event_name(Event e) {
    static const char* n[] = {
        "first_sight_or_roar", "idle",   "footstep", "tell",          "swing", "hit", "pain", "death",
        "breath_tell",         "breath", "chomp",    "shake_release", "wall"};
    return n[int(e)];
}
struct Bank {
    const char* id;
    const char* file[Count];
};
constexpr int kBanks = 8;
inline const Bank* bank_at(int i) {
    static const Bank banks[kBanks] = {
        {"boma_young",
         {"kjac_bm_roar", "kjac_bm_idle", "kjac_fx_step", "kjac_bm_tell", "kjac_fx_swing", "kjac_fx_hit",
          "kjac_bm_pain", "kjac_bm_death", nullptr, nullptr, nullptr, "kjac_fx_swing", "kjac_fx_hit"}},
        {"boma",
         {"kjac_bm_roar", "kjac_bm_idle", "kjac_fx_step", "kjac_bm_tell", "kjac_fx_swing", "kjac_fx_hit",
          "kjac_bm_pain", "kjac_bm_death", nullptr, nullptr, nullptr, "kjac_fx_swing", "kjac_fx_hit"}},
        {"zakkeg",
         {"kjac_zk_roar", "kjac_zk_idle", "kjac_fx_step", "kjac_zk_tell", "kjac_fx_swing", "kjac_fx_hit",
          "kjac_zk_pain", "kjac_zk_death", nullptr, nullptr, nullptr, "kjac_fx_swing", "kjac_fx_hit"}},
        {"rancor",
         {"kjac_rc_roar", "kjac_rc_idle1", "kjac_rc_step", "kjac_rc_tell", "kjac_rc_swing", "kjac_rc_hit",
          "kjac_rc_pain", "kjac_rc_death", "kjac_rc_bstart", "kjac_rc_breath", "kjac_rc_chomp", "kjac_rc_swing",
          "kjac_fx_hit"}},
        {"oberon",
         {"kjac_rc_roar", "kjac_rc_idle1", "kjac_rc_step", "kjac_rc_tell", "kjac_rc_swing", "kjac_rc_hit",
          "kjac_rc_pain", "kjac_rc_death", "kjac_rc_bstart", "kjac_rc_breath", "kjac_rc_chomp", "kjac_rc_swing",
          "kjac_fx_hit"}},
        {"drexl",
         {"kjac_dx_roar", "kjac_dx_idle", "kjac_fx_step", "kjac_dx_tell", "kjac_fx_swing", "kjac_fx_hit",
          "kjac_dx_pain", "kjac_dx_death", nullptr, nullptr, nullptr, "kjac_fx_swing", "kjac_fx_hit"}},
        {"drexl_alpha",
         {"kjac_dx_roar", "kjac_dx_idle", "kjac_fx_step", "kjac_dx_tell", "kjac_fx_swing", "kjac_fx_hit",
          "kjac_dx_pain", "kjac_dx_death", nullptr, nullptr, nullptr, "kjac_fx_swing", "kjac_fx_hit"}},
        // Own c_borhek recordings. Roar=first sight/bellow/phase, breath=quiet idle, vatk=attack tell, hurt=pain,
        // death, wall=wall impact, roar again on the rider buck. Hit = the shared kjac_fx_hit (installed). No
        // step/swing file.
        {"borhek",
         {"c_borhek_roar", "c_borhek_breath", nullptr, "c_borhek_vatk", nullptr, "kjac_fx_hit", "c_borhek_hurt",
          "c_borhek_death", nullptr, nullptr, nullptr, "c_borhek_roar", "c_borhek_wall"}}};
    return i >= 0 && i < kBanks ? &banks[i] : nullptr;
}
inline int bank_index(const char* id) {
    // New capture row names retain the existing Oberon audio allowlist/assets.
    struct Alias {
        const char* row;
        const char* bank;
    };
    static constexpr Alias aliases[] = {{"oberon_135", "oberon"}, {"oberon_f", "oberon"}};
    for (const auto& a : aliases)
        if (!strcmp(id, a.row)) {
            id = a.bank;
            break;
        }
    for (int i = 0; i < kBanks; ++i)
        if (!strcmp(id, bank_at(i)->id)) return i;
    return -1;
}
inline const Bank* bank(const char* id) {
    return bank_at(bank_index(id));
}
inline bool ready[kBanks]{}; // set by the bridge configure (every named file present in Override)
inline const Bank* live_bank(const char* id) {
    const int i = bank_index(id);
    return i >= 0 && ready[i] ? bank_at(i) : nullptr;
}
struct State {
    bool first = false, dead = false;
    uint32_t clip = 0, bellow = 0;
    int attack_state = -1;
    float phase = -.001f;
    uint16_t steps = 0, swings = 0;
    unsigned idle_variant = 0;
    double next[Count]{};
    double idle_after = 0;
    // Attempt edges are consumed even if the engine refuses a sound. Never retry each frame.
    constexpr bool permit(Event e, double now, double gap) {
        if (now < next[int(e)]) return false;
        next[int(e)] = now + gap;
        return true;
    }
};
// Existing Boma/Drexl/Rancor locomotion inherits stock snd_footstep events. Do not double them. Only missing Borhek
// contacts / Zakkeg cwalk get phase cues. These two cadences are DESIGN, pending visible foot-contact qualification.
inline int steps(const char* id, const char* clip, float* f) {
    if (!strcmp(id, "borhek")) {
        const bool run = !strcmp(clip, "crun");
        f[0] = 0;
        f[1] = run ? .5f : .25f;
        if (run) return 2;
        f[2] = .5f;
        f[3] = .75f;
        return 4;
    }
    if (!strcmp(id, "zakkeg") && !strcmp(clip, "cwalk")) {
        // Adapt its own cwalkinj phase fractions; never claim these as recovered cwalk contacts.
        f[0] = 0;
        f[1] = .350001f;
        f[2] = .600002f;
        f[3] = .850000f;
        return 4;
    }
    return 0;
}
} // namespace kja_crsound
