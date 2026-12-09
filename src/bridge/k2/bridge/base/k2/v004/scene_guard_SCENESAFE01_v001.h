#pragma once

#include <cstdint>

namespace kja_scene_safe {
enum Signal : uint32_t {
    pending = 1u,
    dialogue = 2u,
    cutscene = 4u,
    stunt = 8u,
    movie = 16u,
    scripted_actor = 32u,
    consumer = 64u
};
enum class Cause { none, disabled, transition, scene, entry, settling };

constexpr uint64_t entry_ms = 2500;
constexpr uint64_t settle_ms = 350;
constexpr uint64_t watchdog_ms = 5000;

struct Sample {
    uint64_t now;
    uint64_t visit;
    uint64_t entry_grace;
    uint32_t signals;
    bool requested;
    bool world_ready;
    bool owned;
    uint64_t entry_overlap_at = 0;
};

struct Decision {
    Cause cause = Cause::transition;
    bool release = false;
    bool watchdog = false;
    bool allows() const { return cause == Cause::none; }
};

struct Guard {
    Decision decision{};
    uint64_t visit = 0, entry_at = 0, clear_at = 0, progress_at = 0;
    uint32_t signals = 0;
    bool have_visit = false, clearing = false, reported_watchdog = false, had_owner = false;

    uint64_t entry_overlap_at = 0;

    Cause world_cause(uint64_t now, uint64_t entry_grace) const {
        return !have_visit                                                            ? Cause::transition
               : signals                                                              ? Cause::scene
               : now - (entry_overlap_at ? entry_overlap_at : entry_at) < entry_grace ? Cause::entry
               : clearing && now - clear_at < settle_ms                               ? Cause::settling
                                                                                      : Cause::none;
    }

    Decision update(const Sample& s) {
        const bool changed = !have_visit || s.visit != visit;
        if (changed || !s.world_ready) {
            visit = s.visit;
            have_visit = s.world_ready;
            entry_at = s.now;
            clearing = reported_watchdog = had_owner = false;
            signals = 0;
        }
        if (s.signals != signals || (s.owned && !had_owner)) {
            if (signals && !s.signals) {
                clear_at = s.now;
                clearing = true;
            } else if (s.signals) {
                clearing = false;
            }
            progress_at = s.now;
            reported_watchdog = false;
        }
        signals = s.signals;
        entry_overlap_at = changed || !s.world_ready || s.signals ? 0 : s.entry_overlap_at;
        had_owner = s.owned;
        const bool stalled =
            s.world_ready && s.owned && signals && !reported_watchdog && s.now - progress_at >= watchdog_ms;
        if (stalled) reported_watchdog = true;
        const Cause cause = s.requested ? world_cause(s.now, s.entry_grace) : Cause::disabled;
        decision = {cause, cause != Cause::none && s.owned, stalled};
        return decision;
    }
};

constexpr bool admit_npc(bool scene_allows, bool player_live, bool native_required) {
    return scene_allows && player_live && !native_required;
}
}
