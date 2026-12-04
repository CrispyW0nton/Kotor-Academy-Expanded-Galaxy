#pragma once
#include <cstdint>
#include "jetstate241_policy_v001.h"
#include "kja_jet_control_v001.h"

namespace kja_jetfall {
enum class Phase { Idle, Powered, Controlled, Falling, Landing, GettingUp };
struct Flight {
    Phase phase = Phase::Idle;
    std::uint64_t started = 0;
    KJA_JetControl controller = KJA_JetControl::Grip;
    std::uint64_t control = 0;
    int controlAt = 0;
    int reflyAt = 0;
    int stunOfferUntil = 0;
    jetstate241::StunWindow stun{};
    void (*stopMotor)(gentity_s*) = nullptr;
};
}
