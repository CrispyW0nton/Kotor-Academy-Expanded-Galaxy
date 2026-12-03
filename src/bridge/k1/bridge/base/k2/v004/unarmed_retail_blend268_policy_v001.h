#pragma once
#include <cmath>
#include <cstddef>

namespace kja_unarmed_retail268 {

// Source facts from CLIPS_v001.json. The pairing and JA timing are fit inputs.
inline constexpr int melee1 = 122, melee2 = 123;
inline constexpr float strike_length = 1.466670f, strike_marker = .500f;
inline constexpr float reaction_length = .300f;

inline constexpr bool punch_anim(int anim) { return anim == melee1 || anim == melee2; }

struct PunchFit {
    float ja_begin, ja_contact, ja_end;
};

struct Sample {
    float cursor = 0.f, weight = 0.f;
};

inline constexpr float smooth(float t) { return t * t * (3.f - 2.f * t); }
inline constexpr float ramp(float age, float window) {
    return age >= window ? 1.f : smooth(age / window);
}

// The caller supplies the observed JA pose seconds from a matching body/GLA fit.
// Invalid timing, missed phase windows and clip restarts compose the original JA pose.
inline Sample strike_sample(const PunchFit& fit, float ja_time) {
    if (!std::isfinite(ja_time) || !std::isfinite(fit.ja_begin) ||
        !std::isfinite(fit.ja_contact) || !std::isfinite(fit.ja_end) ||
        fit.ja_begin < 0.f || !(fit.ja_begin < fit.ja_contact && fit.ja_contact < fit.ja_end) ||
        ja_time < fit.ja_begin || ja_time > fit.ja_end)
        return {};
    const float lead = fit.ja_contact - fit.ja_begin;
    const float tail = fit.ja_end - fit.ja_contact;
    const float in = lead < .070f ? lead : .070f;
    const float out = tail < .100f ? tail : .100f;
    if (ja_time <= fit.ja_contact)
        return {strike_marker * ((ja_time - fit.ja_begin) / lead), ramp(ja_time - fit.ja_begin, in)};
    return {strike_marker + (strike_length - strike_marker) * ((ja_time - fit.ja_contact) / tail),
            ramp(fit.ja_end - ja_time, out)};
}

// The sample clock starts once, on a current, accepted CB01 hit on a living
// qualified target. The caller owns event correlation and target-key validation.
inline Sample reaction_sample(float elapsed) {
    if (!std::isfinite(elapsed) || elapsed < 0.f || elapsed >= reaction_length)
        return {};
    return {elapsed, ramp(elapsed, .040f) * ramp(reaction_length - elapsed, .060f)};
}

enum class Joint : unsigned {
    ja_owned, chest, right_collar, right_upper_arm, right_forearm, right_wrist,
    left_collar, left_upper_arm, left_forearm, left_wrist
};

inline bool unit_quaternion(const float (&q)[4]) {
    float norm = 0.f;
    for (float v : q)
        norm += v * v;
    return std::isfinite(norm) && std::abs(norm - 1.f) <= .01f;
}

// Local values on the same, verified body, after the JA solve and before the
// existing Cache write transaction. Every unlisted joint and all p/scale stay JA.
// A masked joint, role or quaternion failing validation leaves the whole pose JA.
template<class Local, std::size_t N>
bool blend_upper(Local (&ja)[N], const Local (&sampled)[N], const Joint (&mask)[N],
                 std::size_t count, float weight) {
    if (count > N || !std::isfinite(weight) || weight <= 0.f || weight > 1.f)
        return false;
    unsigned seen = 0;
    constexpr unsigned last = static_cast<unsigned>(Joint::left_wrist);
    for (std::size_t i = 0; i < count; ++i) {
        const unsigned role = static_cast<unsigned>(mask[i]);
        if (!role)
            continue;
        if (role > last || (seen & (1u << role)) ||
            !unit_quaternion(ja[i].q) || !unit_quaternion(sampled[i].q))
            return false;
        seen |= 1u << role;
    }
    if (seen != (1u << (last + 1)) - 2u)
        return false;
    for (std::size_t i = 0; i < count; ++i) {
        if (mask[i] == Joint::ja_owned)
            continue;
        auto& base = ja[i].q;
        const auto& src = sampled[i].q;
        float dot = 0.f;
        for (unsigned j = 0; j < 4; ++j)
            dot += base[j] * src[j];
        const float signed_weight = dot < 0.f ? -weight : weight;
        float norm = 0.f;
        for (unsigned j = 0; j < 4; ++j) {
            base[j] = (1.f - weight) * base[j] + signed_weight * src[j];
            norm += base[j] * base[j];
        }
        const float inverse = 1.f / std::sqrt(norm);
        for (float& v : base)
            v *= inverse;
    }
    return true;
}

}  // namespace kja_unarmed_retail268
