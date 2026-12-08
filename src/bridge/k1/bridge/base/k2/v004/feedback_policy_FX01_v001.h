#pragma once
#include <cstdint>
#include <cmath>
#include "../../protocol/kja_combat_CB01_v001.h"
// Pure policy shared by the native adapter and the offline fixture.
namespace kja_fb {
struct Config {
    bool enabled = false, cinematic = false, debug = false;
    unsigned cooldown_ms = 250, parry_ms = 600, pain_percent = 20;
};
struct Reaction {
    uint16_t parry, dodge, damage, cinematic;
};
inline Reaction reaction(uint8_t w) {
    switch (w) {
        case 1: return {90, 90, 89, 90};
        case 2: return {131, 131, 124, 103};
        case 3: return {172, 172, 165, 144};
        case 4: return {213, 213, 206, 185};
        case 5: return {221, 221, 220, 221};
        case 6: return {235, 235, 234, 235};
        case 7:
        case 9: return {243, 243, 242, 243};
        case 10: return {533, 533, 526, 486};
        default: return {252, 252, 251, 252};
    }
}
constexpr Reaction kMonster{281, 281, 280, 281}; // checked for presence before use
inline uint8_t reaction_wield(uint8_t defender, bool attacker_feat_cf) {
    return defender == 8 && attacker_feat_cf ? 10 : defender;
}
inline bool can_parry(uint8_t w) {
    return w >= 1 && w <= 4;
}
enum class Outcome { None, Hit, Dodge, Parry, Deflect, Shield };
inline Outcome classify(int result, uint32_t kind, uint8_t w) {
    if (result >= 1 && result <= 3) return Outcome::Hit;
    if (result == 8 || result == 9) return kind == KJA_CB_BLASTER ? Outcome::Deflect : Outcome::None;
    if (result == 10) return kind == KJA_CB_BLASTER ? Outcome::Shield : Outcome::None;
    if (result >= 4 && result <= 6) return kind != KJA_CB_BLASTER && can_parry(w) ? Outcome::Parry : Outcome::Dodge;
    return Outcome::None; // no JA BLOCKED bypass of the K2 referee
}
enum class Gate { Played, Dead, NoBase, Attack, Looping, Queue, Cooldown, NoAnim, Unsupported, Count };
inline const char* gate_name(Gate g) {
    const char* names[] = {"played", "dead",     "nobase", "attack",     "looping",
                           "queue",  "cooldown", "noanim", "unsupported"};
    return unsigned(g) < unsigned(Gate::Count) ? names[unsigned(g)] : "?";
}
inline const char* outcome_name(Outcome o) {
    const char* names[] = {"none", "hit", "dodge", "parry", "deflect", "shield"};
    return names[unsigned(o)];
}
struct GateInput {
    bool alive, has_base, attacking, looping;
    unsigned queued;
};
inline Gate gate(const GateInput& s, bool cooling) {
    if (!s.alive) return Gate::Dead;
    if (!s.has_base) return Gate::NoBase;
    if (s.attacking) return Gate::Attack;
    if (!s.looping) return Gate::Looping;
    if (s.queued >= 2) return Gate::Queue;
    return cooling ? Gate::Cooldown : Gate::Played;
}
struct Cooldowns {
    struct Entry {
        uint32_t id = 0, generation = 0;
        uint64_t until = 0;
        bool used = false;
    } entries[64]{};
    void reset() {
        for (auto& e : entries) e = {};
    }
    bool cooling(uint32_t id, uint32_t generation, uint64_t now) const {
        for (const auto& e : entries)
            if (e.used && e.id == id && e.generation == generation && now < e.until) return true;
        return false;
    }
    bool available(uint32_t id, uint32_t generation, uint64_t now) const {
        for (const auto& e : entries)
            if (!e.used || now >= e.until || (e.id == id && e.generation == generation)) return true;
        return false; // full live table fails closed; never evict a defender's cooldown
    }
    void commit(uint32_t id, uint32_t generation, uint64_t now, unsigned delay) {
        Entry* free = nullptr;
        for (auto& e : entries) {
            if (e.used && e.id == id && e.generation == generation) {
                e = {id, generation, now + delay, true};
                return;
            }
            if (!free && (!e.used || now >= e.until)) free = &e;
        }
        if (free) *free = {id, generation, now + delay, true};
    }
};
inline bool valid_length(float ms) {
    return std::isfinite(ms) && ms > 0.f && ms <= 60000.f;
}
struct Choice {
    uint16_t anim = 0;
    uint32_t ms = 0;
    float speed = 1.f;
    bool cinematic = false;
};
template <class Length> Choice choose(Outcome o, uint8_t w, const Config& cfg, Length length) {
    if (o == Outcome::None || o == Outcome::Shield) return {};
    const Reaction r = reaction(w);
    auto pick = [&](Reaction v) { return o == Outcome::Hit ? v.damage : o == Outcome::Dodge ? v.dodge : v.parry; };
    const bool cine = cfg.cinematic && o == Outcome::Parry && r.cinematic != r.parry;
    uint16_t anim = cine ? r.cinematic : pick(r);
    float len = length(anim);
    bool events = cine;
    if (!valid_length(len) && cine) {
        anim = pick(r);
        len = length(anim);
        events = false;
    }
    if (!valid_length(len)) {
        anim = pick(kMonster);
        len = length(anim);
        events = false;
    }
    if (!valid_length(len)) return {};
    uint32_t ms = uint32_t(len + .5f);
    if (!ms) ms = 1;
    // Cinematic events stay at native timing; generic parries may be shortened.
    if (!events && (o == Outcome::Parry || o == Outcome::Deflect) && cfg.parry_ms) ms = cfg.parry_ms;
    return {anim, ms, len / float(ms), events};
}
inline bool should_pain(bool alive, bool player, unsigned percent, unsigned sample) {
    return alive && (player || sample % 100 < percent);
}
inline bool confirmed_feedback(bool dispatch, bool fault, int native_result, bool rolled) {
    return dispatch && !fault && native_result >= 0 && rolled;
}
}
