#pragma once
// Original portable policy. No host addresses, game files, RNG globals or damage APIs.
#include <cstdint>
namespace kja_manblock01 {
template <class T> inline T minv(T a, T b) {
    return a < b ? a : b;
}
template <class T> inline T maxv(T a, T b) {
    return a > b ? a : b;
}
constexpr int Max = 100000, HoldPerMs = 4, RegenPerMs = 18, DelayMs = 1000;
constexpr int BreakMs = 1100, BreakDelayMs = 2000, RearmMs = 400, TimingMs = 150, MinResume = 30000;
constexpr int Success[4] = {12000, 18000, 24000, 12000}, Failure[4] = {4000, 6000, 8000, 4000};
constexpr unsigned RequiredPorts =
    0x3ffu; // DESIGN: stats, identity, input, presentation, stagger, save, duel, red, off replay, C++ parity
struct Gate {
    bool preference = false;
    unsigned qualified = 0;
    bool live() const { return preference && (qualified & RequiredPorts) == RequiredPorts; }
};
struct Key {
    uint32_t session = 0, epoch = 0, sequence = 0, attacker = 0, target = 0, generation = 0;
    bool operator==(const Key& k) const {
        return session == k.session && epoch == k.epoch && sequence == k.sequence && attacker == k.attacker &&
               target == k.target && generation == k.generation;
    }
};
struct State {
    int stamina = Max;
    int64_t now = 0, regenAt = 0, brokenUntil = 0, pressAt = -100000, lastPress = -100000;
    bool holding = false, needsRelease = false;
    Key recent[128]{};
    unsigned recentCount = 0, recentNext = 0;
};
inline void break_guard(State& s) {
    s.stamina = 0;
    s.brokenUntil = s.now + BreakMs;
    s.regenAt = s.now + BreakDelayMs;
    s.holding = false;
    s.needsRelease = true;
}
// Caller supplies unpaused SIMULATION milliseconds, never wall-clock elapsed across a save/menu. Return false on a
// clock jump; adapter then suspends admission, preserving resource debt.
inline bool advance(State& s, int dt, bool want, bool frozen = false, bool eligible = true) {
    if (dt < 0 || dt > 10000) return false;
    if (frozen) return true;
    const int64_t end = s.now + dt;
    if (s.holding) {
        const int cost = dt * HoldPerMs;
        if (cost >= s.stamina) {
            s.now += (s.stamina + HoldPerMs - 1) / HoldPerMs;
            break_guard(s);
            s.now = end;
            if (end > s.regenAt) s.stamina = int(minv<int64_t>(Max, (end - s.regenAt) * RegenPerMs));
        } else {
            s.stamina -= cost;
            s.now = end;
        }
    } else {
        const int64_t from = maxv(s.now, s.regenAt);
        s.now = end;
        if (end > from) s.stamina = int(minv<int64_t>(Max, int64_t(s.stamina) + (end - from) * RegenPerMs));
    }
    if (!want || !eligible) {
        if (s.holding) {
            s.holding = false;
            s.regenAt = maxv(s.regenAt, s.now + DelayMs);
        }
        if (!want) s.needsRelease = false;
        return true;
    }
    if (s.holding) return true;
    if (s.needsRelease || s.now < s.brokenUntil || s.stamina < MinResume) return true;
    s.holding = true;
    s.pressAt = s.now - s.lastPress >= RearmMs ? s.now : -100000;
    s.lastPress = s.now;
    return true;
}
inline int bonus(int defense, int level, bool timed) {
    return defense - 10 + level / 2 + (timed ? 2 : 0);
}
// Strict opposition: d20+B > 8+attackerAB+2*strength. At least 8 on the die (13/20 ceiling).
inline int threshold(int defense, int level, int attackerAB, int grade, bool timed) {
    return maxv(8, 9 + attackerAB + 2 * minv(grade, 2) - bonus(defense, level, timed));
}
enum class Kind { Legacy, Unavailable, Duplicate, Pass, Manual, Invalid };
struct Event {
    Key key{};
    bool enabled = false, bindingReady = false, red = false, automatic = false, duelActive = false,
         duelEligible = false;
    bool eligible = false, ranged = false, saber = false;
    int result = 4, grade = 0, defense = 10, level = 1, attackBonus = 0;
};
struct Decision {
    Kind kind = Kind::Pass;
    bool blocked = false, duel = false, broken = false;
    int original = 4, spent = 0, die = 0, guardBonus = 0, dc = 0, target = 0;
};
inline bool valid_build(const Event& e) {
    return e.defense >= 0 && e.defense <= 255 && e.level >= 1 && e.level <= 60 && e.attackBonus >= -128 &&
           e.attackBonus <= 127 && e.grade >= 0 && e.grade <= 2;
}
// The host has ALREADY rolled, and has NOT called its damage/on-hit calculator. Caller preserves original record,
// resolves duplicate receipts before rolling, and commits presentation once. ManualDie is a separate host-owned
// unbiased d20 source; OFF never calls it or touches State.
template <class ManualDie> Decision resolve(State* state, const Event& e, ManualDie&& die) {
    Decision out;
    out.original = e.result;
    out.duel = e.duelEligible;
    if (!e.enabled) {
        out.kind = Kind::Legacy;
        return out;
    }
    if (!e.bindingReady || !state) {
        out.kind = Kind::Unavailable;
        return out;
    }
    State& s = *state;
    for (unsigned i = 0; i < s.recentCount; ++i)
        if (s.recent[i] == e.key) {
            out.kind = Kind::Duplicate;
            out.duel = false;
            return out;
        }
    s.recent[s.recentNext] = e.key;
    s.recentNext = (s.recentNext + 1) % 128;
    s.recentCount = minv(128u, s.recentCount + 1);
    if (e.red || e.automatic || e.duelActive || !e.eligible || !s.holding || s.now < s.brokenUntil ||
        (e.ranged && !e.saber))
        return out;
    if (e.result != 1 && e.result != 2 && e.result != 8 && e.result != 9) return out;
    if (!valid_build(e)) {
        out.kind = Kind::Invalid;
        return out;
    }
    const unsigned grade = e.ranged ? 3u : unsigned(e.grade);
    const bool nativeBlock = e.result == 8 || e.result == 9;
    const int successCost = Success[grade] + (e.ranged ? 3000 * e.grade : 0),
              failureCost = Failure[grade] + (e.ranged ? 2000 * e.grade : 0);
    if (s.stamina < successCost) {
        out.spent = s.stamina;
        out.broken = true;
        break_guard(s);
        return out;
    }
    const bool timed = s.now >= s.pressAt && s.now - s.pressAt <= TimingMs;
    out.target = threshold(e.defense, e.level, e.attackBonus, e.grade, timed);
    out.guardBonus = bonus(e.defense, e.level, timed);
    out.dc = 8 + e.attackBonus + 2 * e.grade;
    if (!nativeBlock) {
        out.die = die();
        if (out.die < 1 || out.die > 20) {
            out.kind = Kind::Invalid;
            return out;
        }
    }
    const bool success = nativeBlock || out.die >= out.target;
    out.spent = success ? successCost : failureCost;
    s.stamina -= out.spent;
    s.regenAt = maxv(s.regenAt, s.now + DelayMs);
    if (!nativeBlock && success) {
        out.kind = Kind::Manual;
        out.blocked = true;
    }
    if (s.stamina == 0) {
        out.broken = true;
        break_guard(s);
    }
    return out;
}
// Value contract only; this is NOT a KOTOR save-file serializer. Qualified host save/load owner must store it.
struct Saved {
    uint32_t version = 1;
    int stamina = 0, regenLeft = 0, breakLeft = 0;
    bool needsRelease = false;
};
inline Saved save(const State& s) {
    return {1, s.stamina, int(maxv<int64_t>(0, s.regenAt - s.now)), int(maxv<int64_t>(0, s.brokenUntil - s.now)),
            s.needsRelease};
}
inline bool load(const Saved& x, State& out) {
    if (x.version != 1 || x.stamina < 0 || x.stamina > Max || x.regenLeft < 0 || x.regenLeft > BreakDelayMs ||
        x.breakLeft < 0 || x.breakLeft > BreakMs)
        return false;
    State s{};
    s.stamina = x.stamina;
    s.regenAt = x.regenLeft;
    s.brokenUntil = x.breakLeft;
    s.needsRelease = x.needsRelease || x.breakLeft > 0;
    out = s;
    return true;
}
struct Hud {
    bool visible = false, broken = false;
    int milli = 0, segments = 0;
    const char* label = "";
};
inline Hud hud(const State& s, bool active) {
    if (!active) return {};
    const bool broken = s.now < s.brokenUntil;
    return {true, broken, s.stamina, (s.stamina + 9999) / 10000,
            broken           ? "GUARD BROKEN"
            : s.needsRelease ? "RELEASE BLOCK"
            : s.holding      ? "GUARD"
                             : "STAMINA"};
}
// Stateless unbiased conversion for a caller-owned uint32 stream. Never uses KOTOR's attack-roll RNG.
template <class Next> int d20(Next&& next) {
    for (unsigned i = 0; i < 4; ++i) {
        const uint32_t v = next();
        if (v < 4294967280u) return int(v % 20u) + 1;
    }
    return 0;
} // fault sentinel: no retry, no suppression
}
