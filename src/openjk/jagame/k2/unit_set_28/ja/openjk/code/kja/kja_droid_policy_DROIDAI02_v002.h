#pragma once
// JKA command timing. Native game code owns the loadout, clip, defenses, and rolls.
#include <cstdint>

namespace kja_droid02 {
enum Kind : unsigned { none = 0, war = 1, assault = 2, sentry = 3, probe = 5, mining = 7 };
struct Profile {
    Kind kind;
    const char* name;
    float range_m, band_m, standoff_m, walk_mps, turn_dps;
    unsigned burst, cooldown_ms, tell_ms, injury_ms;
};
inline constexpr Profile profiles[] = {
    {war,     "war",     11.f, 3.f, 3.5f, 1.5f,  90.f, 4, 1550, 650, 250},
    {assault, "assault",  9.f, 3.f, 3.0f, 1.4f,  80.f, 3, 1950, 750, 300},
    {sentry,  "sentry",   8.f, 3.f, 2.7f, 1.8f, 100.f, 2, 1700, 520, 220},
    {probe,   "probe",    8.f, 3.f, 3.1f, 1.7f, 110.f, 2, 1850, 560, 250},
    {mining,  "mining",   6.f, 2.f, 2.5f, 1.2f,  75.f, 1, 2200, 700, 200},
};
inline const Profile* find(unsigned code) {
    for (const auto& p : profiles) if (p.kind == code) return &p;
    return nullptr;
}

// Use the same zero-based difficulty published by the CREATURE02 difficulty producer.
// Early mining stays at the introductory cadence even when the player revisits late.
inline unsigned tier(const Profile& p, int difficulty, unsigned party_level) {
    if (p.kind == mining || difficulty == 0 || party_level < 6) return 1;
    return difficulty == 2 && party_level >= 12 ? 3u : 2u;
}
struct Timing { unsigned burst, cooldown_ms, tell_ms; };
inline Timing timing(const Profile& p, unsigned rank) {
    const bool veteran = rank == 3 && p.kind != mining;
    return {p.burst + unsigned(veteran && p.kind == war),
            p.cooldown_ms + (rank == 1 ? 350u : 0u) - (veteran ? 200u : 0u),
            p.tell_ms + (rank == 1 ? 100u : 0u)};
}

enum Phase { hold, telegraph, burst, recover, disabled, dead };
inline const char* name(Phase p) {
    switch (p) {
    case hold: return "hold";
    case telegraph: return "telegraph";
    case burst: return "burst";
    case recover: return "recover";
    case disabled: return "disabled";
    case dead: return "dead";
    }
    return "unknown";
}
struct State {
    Phase phase = hold;
    int until = 0, last_tick = -1, last_hp = -1;
    int target = -1;
};
struct Input {
    int now, hp, max_hp, target;
    bool aim, disabled_native, squad_fire, weapon_ready;
};

// This never fires a shot. It grants the existing AIDROID02 brain permission
// to request it, and that brain still owns its LOS/weapon/ticket/aim contract.
inline bool may_press(const Profile& p, const Timing& t, State& s, const Input& in) {
    if (in.hp <= 0) {
        s.phase = dead;
        return false;
    }
    if (s.last_tick >= 0 && (in.now < s.last_tick || in.now - s.last_tick > 250)) {
        s.phase = hold;
        s.until = 0;
    }
    s.last_tick = in.now;
    const bool redirected = s.target != in.target;
    const int hp_before = s.last_hp;
    s.target = in.target;
    s.last_hp = in.hp;
    if (in.disabled_native) {
        s.phase = disabled;
        return false;
    }
    if (hp_before > in.hp && (hp_before - in.hp >= 4 ||
        (in.max_hp > 0 && hp_before - in.hp > in.max_hp / 5))) {
        s.phase = recover;
        const int injury_end = in.now + int(p.injury_ms);
        if (s.until < injury_end) s.until = injury_end;
        return false;
    }
    if (s.phase == disabled || s.phase == dead || redirected ||
        (!in.aim && (s.phase == burst || s.phase == telegraph))) {
        s.phase = hold;
        s.until = 0;
        return false;
    }
    if (s.phase == recover && in.now < s.until) return false;
    if (s.phase == recover) s.phase = hold;
    if (!in.aim || !in.weapon_ready) return false;
    if (s.phase == burst) return true;
    if (!in.squad_fire) {
        s.phase = hold;
        return false;
    }
    if (s.phase == hold) {
        s.phase = telegraph;
        s.until = in.now + int(t.tell_ms);
        return false;
    }
    return in.now >= s.until;
}
inline void pressed(State& s, int now, const Timing& t, bool burst_ended) {
    s.phase = burst_ended ? recover : burst;
    s.until = burst_ended ? now + int(t.cooldown_ms) : 0;
}
struct SquadTurn { bool fire, advance; };
inline SquadTurn squad(unsigned count, unsigned rank, unsigned phase) {
    if (count < 3 || count > 6 || rank >= count) return {true, true};
    const unsigned relative = (rank + count - phase % count) % count;
    return {relative < 2, relative == 2};
}
} // namespace kja_droid02
