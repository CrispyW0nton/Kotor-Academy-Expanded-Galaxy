#pragma once
#include "fp_feel_FP6_v001.h"
#include "../../protocol/kja_footstep_FOOTSTEP01_v001.h"
namespace kja_fp7 {
// Gains are percentages read once from INI.
struct Gains {
    double bob = 0, landing = 0, recoil = 0;
};
inline Gains requested_gains{}, gains{};
// No native recording proves alignment/impact for the selected hf6 producer. Configuration cannot turn an unqualified
// input into an admitted one.
constexpr bool contact_producer_qualified = false, impact_producer_qualified = false, recoil_residual_qualified = false;
inline Gains qualified_gains(Gains r) {
    return {contact_producer_qualified ? r.bob : 0, impact_producer_qualified ? r.landing : 0,
            recoil_residual_qualified ? r.recoil : 0};
}
struct Observation {
    uint32_t sample = 0;
    double seconds = 0, vz = 0;
    bool valid = false, grounded = false, airborne = false;
    bool moving = false;
    bool contact_valid = false;
    uint32_t contact_word = 0, generation = 0, epoch = 0;
};
class Inputs {
    Observation previous_{};
    bool have_ = false, contact_have_ = false, air_ = false;
    uint64_t owner_ = 0, frame_ = 0;
    double air_seconds_ = 0, impact_ = 0;
    uint16_t contacts_ = 0;
    uint32_t generation_ = 0, epoch_ = 0;
    kja_fp6::Spring bx_, by_, land_;
    kja_fp6::Delta out_{};

public:
    unsigned contact_events = 0, landing_events = 0, rejected = 0;
    void reset() { *this = {}; }
    kja_fp6::Delta step(uint64_t owner, uint64_t frame, double dt, bool visible, bool paused, bool busy,
                        kja_fprun::Family family, kja_fpauthored::Action action, const Observation& o, const Gains& g) {
        if (owner_ != owner) {
            reset();
            owner_ = owner;
        }
        if (!owner || !frame || !visible || busy) {
            reset();
            return {};
        }
        if (frame_ == frame) return out_;
        if ((frame_ && frame < frame_) || !std::isfinite(dt) || dt < 0 || dt > .1) {
            reset();
            return {};
        }
        frame_ = frame;
        if (paused || dt == 0) {
            have_ = contact_have_ = air_ = false;
            air_seconds_ = impact_ = 0;
            return out_;
        }
        const bool valid =
            o.valid && o.sample && std::isfinite(o.seconds) && std::isfinite(o.vz) && std::fabs(o.vz) <= 30;
        const bool new_sample = valid && (!have_ || o.sample != previous_.sample);
        const bool neutral = action == kja_fpauthored::Action::idle;
        if (new_sample) {
            const double elapsed = o.seconds - previous_.seconds;
            const bool continuous =
                have_ && uint32_t(o.sample - previous_.sample) < 0x80000000u && elapsed > 0 && elapsed <= .1;
            if (!continuous) {
                air_ = false;
                air_seconds_ = impact_ = 0;
                contact_have_ = false;
            }
            if (o.airborne && !o.grounded) {
                if (continuous) {
                    air_seconds_ += elapsed;
                    impact_ = std::max(impact_, std::max(0., -o.vz));
                    air_ = true;
                }
            } else if (o.grounded) {
                if (continuous && air_ && previous_.airborne && air_seconds_ >= .08 && previous_.vz < -.3 &&
                    impact_ >= .5 && neutral && g.landing > 0) {
                    const double peak = .004 + std::min(1., (-previous_.vz) / 6.) * .006;
                    land_.v -= peak * std::exp(1.) * 2 * kja_fp6::pi * 4.5 * std::min(1., g.landing);
                    ++landing_events;
                }
                air_ = false;
                air_seconds_ = impact_ = 0;
            } else {
                air_ = false;
                air_seconds_ = impact_ = 0;
            }
            const auto word = kja_footstep::decode(o.contact_word);
            const bool contact = o.contact_valid && word.tagged && o.generation && o.epoch;
            if (contact) {
                const bool keyed = contact_have_ && generation_ == o.generation && epoch_ == o.epoch;
                const unsigned d = uint16_t(word.count - contacts_);
                const bool left = word.kind == kja_footstep::K_L || word.kind == kja_footstep::K_HEAVY_L;
                const bool right = word.kind == kja_footstep::K_R || word.kind == kja_footstep::K_HEAVY_R;
                // One observed contact anchors a lobe; no free-running phase or inferred intermediate steps. Batches and land
                // events latch without locomotion bob.
                if (keyed && continuous && d == 1 && (left || right) && o.grounded && o.moving && neutral &&
                    g.bob > 0) {
                    static const double x[] = {.002, .0025, .003, .0015}, y[] = {.0015, .0015, .002, .001};
                    const unsigned f = unsigned(family) < 4 ? unsigned(family) : 0;
                    const double gain = std::min(1., g.bob);
                    bx_.v += (left ? -1 : 1) * x[f] * std::exp(1.) * 2 * kja_fp6::pi * 4.5 * gain;
                    by_.v -= y[f] * std::exp(1.) * 2 * kja_fp6::pi * 4.5 * gain;
                    ++contact_events;
                }
                contact_have_ = true;
                contacts_ = word.count;
                generation_ = o.generation;
                epoch_ = o.epoch;
            } else
                contact_have_ = false;
            previous_ = o;
            have_ = true;
        }
        if (!valid) {
            have_ = contact_have_ = air_ = false;
            air_seconds_ = impact_ = 0;
            ++rejected;
        }
        // Suppress extra motion during authored run/fire/handling. No latent impulses.
        if (!neutral || !valid) {
            bx_ = {};
            by_ = {};
            land_ = {};
            air_ = false;
            air_seconds_ = impact_ = 0;
            contact_have_ = false;
        }
        bx_.step(0, dt, 4.5);
        by_.step(0, dt, 4.5);
        land_.step(0, dt, 4.5);
        auto limit = [](kja_fp6::Spring& s, double cap) {
            s.x = kja_fp6::cap(s.x, cap);
            if (std::fabs(s.x) >= cap && s.x * s.v > 0) s.v = 0;
        };
        limit(bx_, .0045);
        limit(by_, .003);
        limit(land_, .006); // combined translation fits FP6's 1 cm lease
        out_ = {bx_.x, by_.x + land_.x, 0, -land_.x * 60, 0};
        return out_;
    }
};
}
