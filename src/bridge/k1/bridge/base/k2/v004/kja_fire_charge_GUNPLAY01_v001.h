#pragma once
// Private GUNPLAY01 pure state policy. No platform, damage, animation or renderer calls.
#include <cstdint>
#include <algorithm>
#include <cmath>
namespace kja_fire_charge {
enum Mode : uint32_t { Normal = 0, Rapid = 1, Sniper = 2, Power = 3 };
inline bool charged(uint32_t mode) {
    return mode == Power || mode == Sniper;
}
struct Identity {
    uint32_t epoch = 0, area = 0, actor = 0, revision = 0, right = 0, left = 0, right_class = 0, left_class = 0,
             mode = 0;
    bool valid() const {
        return epoch && area && actor && actor != 0x7f000000u && revision && mode <= Power &&
               ((right && right != 0x7f000000u) || (left && left != 0x7f000000u));
    }
    bool operator==(const Identity& b) const {
        return epoch == b.epoch && area == b.area && actor == b.actor && revision == b.revision && right == b.right &&
               left == b.left && right_class == b.right_class && left_class == b.left_class && mode == b.mode;
    }
    bool operator!=(const Identity& b) const { return !(*this == b); }
};
struct Tune {
    uint32_t power_level_ms = 200, power_levels = 5, power_min_level = 3;
    uint32_t charge_grain_ms = 100, charge_grain_gap_ms = 120;
    float rapid_heat_multiplier = 1.5f, sniper_heat_multiplier = 1.3f, power_heat_per_level = .5f;
    bool valid() const {
        return power_level_ms >= 50 && power_level_ms <= 1000 && power_levels >= 1 && power_levels <= 5 &&
               power_min_level >= 1 && power_min_level <= power_levels && charge_grain_ms > 0 &&
               charge_grain_ms <= 150 && charge_grain_gap_ms >= charge_grain_ms && charge_grain_gap_ms <= 1000 &&
               std::isfinite(rapid_heat_multiplier) && rapid_heat_multiplier >= 1.f && rapid_heat_multiplier <= 4.f &&
               std::isfinite(sniper_heat_multiplier) && sniper_heat_multiplier >= 1.f &&
               sniper_heat_multiplier <= 4.f && std::isfinite(power_heat_per_level) && power_heat_per_level >= 0.f &&
               power_heat_per_level <= 1.f;
    }
};
struct Input {
    Identity id{};
    int64_t ms = 0;
    bool down = false, allowed = false, can_fire = false, weapon_ready = false;
};
struct Output {
    bool attack = false, started = false, stopped = false, holding = false;
    uint32_t episode = 0, elapsed_ms = 0, level = 0, mode = Normal;
};
struct Ticket {
    bool valid = false;
    Identity id{};
    int64_t ms = -1;
    uint32_t episode = 0, level = 0;
};
struct Core {
    Identity id{};
    bool bound = false, armed = false, previous_down = false, holding = false;
    int64_t last_ms = -1, start_ms = 0;
    uint32_t sequence = 0;
    Ticket pending{};
    void cancel() {
        holding = false;
        armed = false;
        pending = {};
    }
    Output step(const Input& in, const Tune& tune = Tune{}) {
        Output out{};
        out.mode = in.id.mode;
        const bool changed = !bound || in.id != id;
        const bool backwards = last_ms >= 0 && in.ms < last_ms;
        if (changed || backwards) {
            out.stopped = holding;
            cancel();
            id = in.id;
            bound = true;
            previous_down = in.down;
        }
        // An unconsumed release must not tag any later native shot.
        if (pending.valid && (pending.ms != in.ms || pending.id != in.id)) pending = {};
        last_ms = in.ms;
        if (!tune.valid() || !in.id.valid() || !in.allowed || in.ms < 0) {
            out.stopped = out.stopped || holding;
            cancel();
            previous_down = in.down;
            return out;
        }
        if (!armed) {
            previous_down = in.down;
            if (!in.down) armed = true;
            return out;
        }
        if (!in.can_fire) {
            out.stopped = out.stopped || holding;
            if (holding) cancel(); // charge never resumes/fires after overheat
            previous_down = in.down;
            return out;
        }
        if (!charged(in.id.mode)) {
            out.stopped = out.stopped || holding;
            holding = false;
            pending = {};
            out.attack = in.down;
            previous_down = in.down;
            return out;
        }
        if (in.down) {
            if (!holding && !previous_down && in.weapon_ready) {
                holding = true;
                start_ms = in.ms;
                out.started = true;
                if (++sequence == 0) ++sequence;
            }
            if (holding) {
                out.holding = true;
                out.episode = sequence;
                const uint64_t elapsed = uint64_t(in.ms - start_ms);
                out.elapsed_ms =
                    uint32_t(std::min<uint64_t>(elapsed, uint64_t(tune.power_level_ms) * tune.power_levels));
                out.level = std::max(1u, std::min(tune.power_levels, out.elapsed_ms / tune.power_level_ms));
            }
        } else if (holding) {
            out.stopped = true;
            out.episode = sequence;
            holding = false;
            const uint64_t elapsed = uint64_t(in.ms - start_ms);
            out.elapsed_ms = uint32_t(std::min<uint64_t>(elapsed, uint64_t(tune.power_level_ms) * tune.power_levels));
            out.level = in.id.mode == Power
                            ? std::max(1u, std::min(tune.power_levels, out.elapsed_ms / tune.power_level_ms))
                            : 1u;
            if (in.weapon_ready) {
                out.attack = true;
                pending = {true, in.id, in.ms, sequence, out.level};
            }
        }
        previous_down = in.down;
        return out;
    }
    bool peek(const Identity& owner, int64_t ms) const {
        return pending.valid && pending.id == owner && pending.ms == ms;
    }
    bool take(const Identity& owner, int64_t ms, uint32_t& level) {
        if (!peek(owner, ms)) {
            pending = {};
            return false;
        }
        level = pending.level;
        pending = {};
        return true;
    }
};
inline uint32_t shot_mode(uint32_t selected, uint32_t level, const Tune& tune = Tune{}) {
    return selected == Power && level < tune.power_min_level ? uint32_t(Normal) : selected;
}
inline float heat_multiplier(uint32_t mode, uint32_t level, const Tune& tune = Tune{}) {
    if (mode == Power) return 1.f + tune.power_heat_per_level * float(std::max(1u, std::min(tune.power_levels, level)));
    if (mode == Rapid) return tune.rapid_heat_multiplier;
    if (mode == Sniper) return tune.sniper_heat_multiplier;
    return 1.f;
}
// Live presentation is keyed by the same episode and item as accepted release. The adapter must supply the *current
// prepared* muzzle, never a remembered pose.
struct Presentation {
    Identity id{};
    uint32_t episode = 0, hand = 0, item = 0;
    int64_t observed_ms = 0;
    bool active = false, muzzle_ready = false, obstructed = false, visible_allowed = false;
    uint64_t prepared_pass = 0;
};
struct PresentationOutput {
    bool start = false, stop = false, update = false, grain = false, laser = false, ball = false;
};
struct Presenter {
    Identity id{};
    uint32_t episode = 0, hand = 0, item = 0;
    bool active = false;
    int64_t last_ms = -1, next_grain = 0;
    uint64_t last_pass = 0;
    PresentationOutput stop() {
        PresentationOutput o{};
        o.stop = active;
        active = false;
        last_pass = 0;
        return o;
    }
    PresentationOutput step(const Presentation& p, int64_t now, const Tune& tune = Tune{}) {
        const bool fresh = p.observed_ms >= 0 && now >= p.observed_ms && now - p.observed_ms <= 150;
        const bool item_ok =
            p.hand <= 1 && p.item && p.item != 0x7f000000u && p.item == (p.hand ? p.id.left : p.id.right);
        const bool valid = tune.valid() && p.active && p.id.valid() && charged(p.id.mode) && p.episode && item_ok &&
                           p.muzzle_ready && !p.obstructed && p.visible_allowed && p.prepared_pass && fresh &&
                           now >= 0 && (last_ms < 0 || now >= last_ms);
        const bool changed = p.id != id || p.episode != episode || p.item != item || p.hand != hand;
        PresentationOutput out{};
        if (!valid) {
            out = stop();
            last_ms = now;
            return out;
        }
        if (active && changed) {
            out.stop = true;
            active = false;
            last_pass = 0;
        }
        if (!active) {
            id = p.id;
            episode = p.episode;
            hand = p.hand;
            item = p.item;
            active = true;
            out.start = true;
            next_grain = now;
            last_pass = 0;
        }
        // Repeated native render passes cannot make extra effects/sounds.
        if (last_pass != p.prepared_pass) {
            out.update = true;
            last_pass = p.prepared_pass;
            out.laser = id.mode == Sniper;
            out.ball = id.mode == Power;
        }
        if (out.update && id.mode == Power && now >= next_grain) {
            out.grain = true;
            next_grain = now + tune.charge_grain_gap_ms;
        } // at most one after a hitch
        last_ms = now;
        return out;
    }
};
// Exact source numbers from JA cgame/fx_disruptor.cpp::FX_DisruptorMainShot.
struct DisruptorMainEffect {
    float width_start_ja = .1f, width_end_ja = 4.f, alpha_start = 1.f, alpha_end = 0.f;
    uint32_t lifetime_ms = 120;
};
} // namespace kja_fire_charge
