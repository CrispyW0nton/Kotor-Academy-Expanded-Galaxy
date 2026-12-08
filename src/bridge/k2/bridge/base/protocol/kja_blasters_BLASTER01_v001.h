#pragma once
#include "kja_combat_core_CB01_v001.h"
// Separate single-writer K2 policy stream. Combat v4 reserved word is tagged; untagged events retain CB01 behavior. No
// pointers and no JA damage values.
namespace kja_blaster {
enum { Normal = 0, Rapid = 1, Sniper = 2, Power = 3 };
enum { Pistol = 1, Rifle = 2, Repeater = 3, Disruptor = 4 };
constexpr uint32_t Tag = 0xb1010000u, Reflected = 0x100u, Alt = 0x200u;
inline bool tagged(uint32_t w) {
    return (w & 0xffff0000u) == Tag && !(w & 0xfc00u) && (w & 255u) <= Power;
}
inline bool ranged(uint32_t c) {
    return c >= KJA_W_PISTOL && c <= KJA_W_HEAVY;
}
struct Profile {
    uint32_t simulation, primary, alternate;
};
struct Skill {
    uint32_t id, generation;
    int32_t level, defense, bonus, eligible;
};
struct Config {
    int32_t base_chance, bonus_percent, defense_percent, defense_base, max_chance;
    int32_t cone_degrees, reflect_level, reflect_percent;
};
#pragma pack(push, 8)
struct State {
    volatile uint32_t seq;
    uint32_t epoch;
    uint64_t qpc;
    uint32_t enabled, player, revision, count;
    Profile profile;
    Config config;
    uint32_t deflectable; // loaded source base-item damage flags bit 12 (006e24b0)
    Skill actors[KJA_CB_ENTITIES + 1];
};
struct Shared {
    uint32_t magic, version, bytes, pad[13];
    State state;
};
#pragma pack(pop)
inline int clamp(int x, int lo, int hi) {
    return x < lo ? lo : x > hi ? hi : x;
}
inline int chance(const Skill& s, const Config& c) {
    return s.eligible
               ? clamp(c.base_chance + s.bonus * c.bonus_percent + (s.defense - c.defense_base) * c.defense_percent, 0,
                       c.max_chance)
               : 0;
}
inline bool deflect(const Skill& s, const Config& c, bool active, bool lit, bool held, float facing, int sample) {
    const float threshold = std::cos(float(c.cone_degrees) * 0.0174532925199433f);
    return active && lit && !held && std::isfinite(facing) && facing >= threshold && sample >= 0 &&
           sample < chance(s, c);
}
inline bool reflect(const Skill& s, const Config& c, int sample) {
    return s.level >= c.reflect_level && sample >= 0 && sample < c.reflect_percent;
}
inline bool profile_ok(const Profile& p) {
    return p.simulation >= Pistol && p.simulation <= Disruptor && p.primary <= Power && p.alternate <= Power;
}
inline uint16_t feat(uint32_t family, int tier) {
    static const uint16_t ids[4][3] = {{0, 0, 0}, {30, 92, 26}, {31, 20, 77}, {29, 18, 82}};
    return family <= Power && tier >= 0 && tier < 3 ? ids[family][tier] : 0;
}
template <class Has> uint16_t best_feat(uint32_t family, Has has) {
    if (!family || family > Power) return 0;
    for (int i = 2; i >= 0; --i)
        if (has(feat(family, i))) return feat(family, i);
    return 0;
}
// Reflected contacts retain the PLAYER's captured ranged item/revision. They carry the deflector's current combat
// generation in attack_token. ENEMY02 must extend source provenance before NPC-origin shots can use this route.
inline bool reflected_request(const kja_cb_event& e, const kja_cb_k2& h, const kja_loadout& gear, uint64_t now,
                              uint64_t freq, bool owned, kja_cb::DamageRequest& req) {
    if (!tagged(e.reserved) || !(e.reserved & Reflected) || e.kind != KJA_CB_BLASTER || !owned ||
        e.attacker == h.player_id || h.entity_count > KJA_CB_ENTITIES)
        return false;
    bool actor = false;
    for (uint32_t i = 0; i < h.entity_count; ++i) {
        const auto& a = h.entities[i];
        if (a.object_id == e.attacker && a.generation == e.attack_token && kja_cb::valid(a)) actor = true;
    }
    if (!actor) return false;
    // Reuse all outgoing gates (time, epoch, gear, result, location, finite point).
    kja_cb_event probe = e;
    probe.attacker = h.player_id;
    kja_cb_k2 host = h;
    if (e.target == h.player_id) {
        if (e.target_generation != 0 || h.player_hp <= 0) return false;
        probe.target = 0x7efffffeu;
        probe.target_generation = 1;
        host.entity_count = 1;
        host.entities[0] = {probe.target, 1, KJA_CB_ALIVE, KJA_W_NONE, {}, 0, .5f, 2.f, h.player_hp, 0};
    }
    if (!kja_cb::request(probe, host, gear, now, freq, req)) return false;
    req.attacker = e.attacker;
    req.target = e.target;
    return true;
}
}
