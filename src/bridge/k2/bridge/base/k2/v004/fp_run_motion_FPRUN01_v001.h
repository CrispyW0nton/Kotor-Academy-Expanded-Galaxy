#pragma once
#include "fp_weapon_actions_FPACTION01_v001.h"
#include "fp_rifle_motion_FPRIFLE01_v001.h"
#include <cstring>

// All run clips mean AIMED UNHOLSTERED RUN: preserve ready grips and bore, restrain movement. They are not
// sprint-lowering or ADS. Holstered natural arm swing belongs to an unarmed presentation owner with no displayed
// weapon. Private integration candidate. No native hook, installed asset row, implicit family admission, weapon input
// or game-time source is provided by this file.
namespace kja_fprun {
enum class Family { rifle, single, dual, heavy };
inline const char* run_name(Family f) {
    switch (f) {
        case Family::rifle: return "fp_run";
        case Family::single: return "fp_pst_run";
        case Family::dual: return "fp_dual_run";
        case Family::heavy: return "fp_hvy_run";
    }
    return nullptr;
}
// Exact effective weapon resource pair; repeaters (23) and heavy repeaters (24) need separate rows even if an animator
// chooses the same animation family.
struct Equipment {
    kja_fpaction::Owner owner{};
    const char* model[2]{};
    unsigned base[2]{};
    uint64_t asset_revision = 0, cache_revision = 0;
};
struct Binding {
    Family family = Family::rifle;
    const char* model[2]{};
    unsigned base[2]{};
    uint64_t asset_revision = 0, cache_revision = 0;
    bool held = true, run_clip_verified = false;
};
inline bool eq(const char* a, const char* b) {
    return a && b && !std::strcmp(a, b);
}
inline bool admitted(const Equipment& e, const Binding& b) {
    if (!e.owner.valid() || b.held || !b.run_clip_verified || !e.asset_revision || !e.cache_revision ||
        e.asset_revision != b.asset_revision || e.cache_revision != b.cache_revision || e.base[0] != b.base[0] ||
        e.base[1] != b.base[1] || !eq(e.model[0], b.model[0]))
        return false;
    if (b.family == Family::dual)
        return e.owner.left_weapon && e.owner.left_weapon != e.owner.weapon && eq(e.model[1], b.model[1]);
    return !e.owner.left_weapon && !e.base[1] && (!e.model[1] || !e.model[1][0]) && (!b.model[1] || !b.model[1][0]);
}
struct Movement {
    kja_fpaction::Owner owner{};
    uint32_t sample = 0;
    bool fresh = false, grounded = false, running = false;
};
struct Selection {
    bool run = false, changed = false;
    const char* clip = nullptr;
    unsigned flags = 0;
};
// This selector owns no animation clock. It is called after the existing action and accepted-shot policy but before
// that policy's single native pose evaluation. authored_busy includes draw, inspect, heat, Force, items and
// interactions.
class Selector {
    kja_fpaction::Owner owner_{};
    uint64_t asset_ = 0, cache_ = 0;
    uint32_t sample_ = 0;
    bool have_sample_ = false, running_ = false;
    Family family_ = Family::rifle;

public:
    void reset() { *this = {}; }
    bool running() const { return running_; }
    Selection step(const Equipment& e, const Binding& b, const Movement& m, bool visible, bool armed, bool paused,
                   bool authored_busy, bool accepted_fire, bool base_is_ready) {
        const bool exact = admitted(e, b);
        const bool changed_owner =
            !owner_.same(e.owner) || asset_ != e.asset_revision || cache_ != e.cache_revision || family_ != b.family;
        const bool had = running_;
        if (changed_owner) {
            reset();
            owner_ = e.owner;
            asset_ = e.asset_revision;
            cache_ = e.cache_revision;
            family_ = b.family;
        }
        if (!exact || !visible || !armed || authored_busy) {
            running_ = false;
            have_sample_ = false;
            return {false, had, nullptr, 0};
        }
        // An actor/equipment/load change never retains a paused old owner's loop.
        if (paused) return {running_, had != running_, running_ ? run_name(family_) : nullptr, 0x42u};
        const bool identity = m.owner.same(e.owner);
        // Repeated still-fresh observations retain state, backwards samples invalidate.
        const bool monotonic = !have_sample_ || m.sample == sample_ || uint32_t(m.sample - sample_) < 0x80000000u;
        const bool valid = m.fresh && identity && m.sample && monotonic;
        if (valid) {
            sample_ = m.sample;
            have_sample_ = true;
        }
        running_ = valid && m.grounded && m.running && !accepted_fire && base_is_ready;
        return {running_, had != running_ || (changed_owner && running_), running_ ? run_name(family_) : nullptr,
                0x42u};
    }
};
}
