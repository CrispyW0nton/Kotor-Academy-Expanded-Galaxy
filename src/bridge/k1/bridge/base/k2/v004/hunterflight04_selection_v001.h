#pragma once

#include <cstdint>
#include <string_view>

namespace kja_hunterflight04 {

enum class Campaign { HostedK1, FoundryK2 };
enum class Phase { Ignite, Hover, Left, Right, Land, WristMissile, WristBolt, HoverRocket };

struct Subject {
    Campaign campaign;
    std::string_view module;
    std::string_view actor;
    std::string_view loadedModel;
    bool approvedPair;
    bool currentLease;
};

struct Selection {
    const char* name;
    unsigned previewCueMs;
    bool loop;
    bool passOwnerPulses;
};

constexpr Selection select(const Subject& actor, Phase phase) {
    if (!actor.approvedPair || !actor.currentLease)
        return {};
    const bool foundry = actor.campaign == Campaign::FoundryK2 && actor.module == "kja_foundry";
    const bool calo = actor.loadedModel == "n_calonord" &&
        ((foundry && actor.actor == "tm02_calo") ||
         (actor.campaign == Campaign::HostedK1 && actor.module == "tat_m18ac" &&
          actor.actor == "bp_calo_ambush_2"));
    const bool bendak = actor.loadedModel == "n_mandalorian" && foundry && actor.actor == "br02_bendak";
    if (!calo && !bendak)
        return {};
    switch (phase) {
    case Phase::Ignite:       return calo ? Selection{"kja_cn_ignite", 0, false, false} : Selection{};
    case Phase::Hover:        return calo ? Selection{"kja_cn_hover", 0, true, false} : Selection{};
    case Phase::Left:         return calo ? Selection{"kja_cn_jetl", 0, false, false} : Selection{};
    case Phase::Right:        return calo ? Selection{"kja_cn_jetr", 0, false, false} : Selection{};
    case Phase::Land:         return calo ? Selection{"kja_cn_land", 0, false, false} : Selection{};
    case Phase::HoverRocket:  return calo ? Selection{"kja_cn_rocket", 540, false, false} : Selection{};
    case Phase::WristMissile: return {calo ? "kja_cn_wmiss" : "kja_bd_wmiss", 540, false, false};
    case Phase::WristBolt:    return {calo ? "kja_cn_wbolt" : "kja_bd_wbolt", 400, false, true};
    }
    return {};
}

constexpr bool acknowledges(Selection selected, std::string_view played) {
    return selected.name && played == selected.name;
}

// Join to the existing qualified owner before calling observe. The owner supplies
// the real accepted serial and timestamps. No scheduler or shot is created here.
struct Stamp {
    std::uint32_t object, generation, epoch, cue;
    constexpr bool same(Stamp other) const {
        return object == other.object && generation == other.generation &&
               epoch == other.epoch && cue == other.cue;
    }
};

struct Pulse {
    Stamp stamp{};
    std::uint32_t serial{};
    std::uint64_t timeMs{};
    bool live{};

    bool observe(const Stamp& active, const Stamp& accepted, std::uint32_t acceptedSerial,
                 std::uint64_t acceptedTime, std::uint64_t now, Selection selected,
                 std::string_view played) {
        if (!selected.passOwnerPulses || !acknowledges(selected, played) ||
            !active.cue || !acceptedSerial || !active.same(accepted) ||
            acceptedTime > now || now - acceptedTime >= 110)
            return false;
        if (live && stamp.same(active) && (serial >= acceptedSerial || timeMs > acceptedTime))
            return false;
        stamp = accepted;
        serial = acceptedSerial;
        timeMs = acceptedTime;
        live = true;
        return true;
    }

    // Degree input for the fitted right forearm's barrel-axis roll. The existing
    // aim owner must keep the mounted exit aligned after this cosmetic offset.
    float rollDegrees(const Stamp& active, std::uint64_t now) const {
        if (!live || !stamp.same(active) || now < timeMs)
            return 0.f;
        const auto age = now - timeMs;
        if (age >= 110)
            return 0.f;
        return age <= 24 ? 6.f * float(age) / 24.f : 6.f * float(110 - age) / 86.f;
    }

    void clear() { *this = {}; }
};

} // namespace kja_hunterflight04
