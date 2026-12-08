#pragma once
#include <stdint.h>

namespace kja_enemykit01 {
constexpr int medpac_hp_percent = 30;
constexpr int medpac_safe_cm = 450;
constexpr int stim_opening_ms = 5000;
constexpr int shield_threat_ms = 2200;
constexpr int ordinary_tell_ms = 550;
constexpr int medpac_limit = 1;
constexpr int trace_fresh_ms = 250;
constexpr int energy_channel = 12;
constexpr unsigned energy_mask = 1u << energy_channel;
constexpr unsigned energy_band_spell = 99; // BHGEAR01 stock shield UTI witness

enum SeatKind : unsigned { menu_item = 1, grenade = 2, force = 3 };
constexpr unsigned flush_cover = 1u << 16;
constexpr unsigned break_guard = 1u << 17;
constexpr unsigned hit_group = 1u << 18;
constexpr unsigned grenade_reasons = flush_cover | break_guard | hit_group;

inline const char* grenade_reason(unsigned mask) {
    return mask & hit_group ? "opponents_clustered" :
        mask & break_guard ? "guard_held" : "line_blocked";
}

inline int grenade_score(unsigned spell, unsigned intent) {
    const bool splash = spell == 87 || spell == 89 || spell == 94;
    const bool control = spell == 88 || spell == 91 || spell == 92 || spell == 93;
    if ((intent & hit_group) && splash) return 3;
    if ((intent & break_guard) && control) return 3;
    if ((intent & flush_cover) && (splash || control)) return 2;
    return 1;
}

inline int target_limit(int difficulty) {
    return difficulty <= 0 ? 2 : difficulty == 1 ? 3 : 4;
}

inline bool safe_to_heal(int hp, int max_hp, float target_cm, bool visible) {
    return hp > 0 && max_hp > 0 && int64_t(hp) * 100 <= int64_t(max_hp) * medpac_hp_percent &&
        (!visible || target_cm >= medpac_safe_cm);
}

struct Hit {
    unsigned attacker = 0;
    unsigned serial = 0;
    unsigned channels = 0;
    uint64_t at = 0;
    bool fresh(uint64_t now) const {
        return serial && now >= at && now - at <= shield_threat_ms;
    }
};

inline bool shield_matches(unsigned spell, unsigned channels) {
    return spell == energy_band_spell && (channels & energy_mask) != 0;
}
}
