#pragma once

#include <cstdint>

namespace kja_fpcut01 {

enum class Scene : uint8_t { none, dialogue, cutscene };

constexpr const char* name(Scene scene) {
    return scene == Scene::cutscene ? "cutscene" : "dialogue";
}

struct DrawContinuity {
    Scene pending = Scene::none;
    Scene resumed = Scene::none;
    uint64_t remaining = 0;
    bool manual = false;
    bool resumed_manual = false;
    bool cut_return_seen = false;
    uint32_t cut_return_frame = 0;

    constexpr bool step(Scene scene, bool controlled, bool ranged, bool was_drawn,
                        bool was_manual, bool actionable, bool explicit_choice, uint64_t now,
                        uint64_t& deadline, uint32_t frame) {
        resumed = Scene::none;
        resumed_manual = false;
        if (!controlled || explicit_choice) {
            pending = Scene::none;
            remaining = 0;
            manual = false;
            cut_return_seen = false;
            return false;
        }
        if (scene != Scene::none) {
            cut_return_seen = false;
            if (pending == Scene::none && ranged && was_drawn) {
                pending = scene;
                manual = was_manual;
                remaining = deadline > now ? deadline - now : 0;
            }
            // Scripted scenes can overlap the ordinary conversation flags.
            if (pending != Scene::none && scene == Scene::cutscene)
                pending = scene;
            return false;
        }
        if (!actionable || pending == Scene::none) return false;
        if (ranged && pending == Scene::cutscene) {
            // Let the first actionable bridge frame settle the camera handoff.
            if (!cut_return_seen) {
                cut_return_seen = true;
                cut_return_frame = frame;
            }
            if (cut_return_frame == frame) return false;
        }

        const auto ended = pending;
        pending = Scene::none;
        cut_return_seen = false;
        const uint64_t held = remaining;
        remaining = 0;
        const bool previous_manual = manual;
        manual = false;
        if (!ranged) return false;

        // Preserve the interrupted automatic hold, with a 250 ms minimum.
        const uint64_t duration = held < 250 ? 250 : held;
        const uint64_t restored = duration > UINT64_MAX - now ? UINT64_MAX : now + duration;
        if (restored > deadline) deadline = restored;
        resumed = ended;
        resumed_manual = previous_manual;
        return true;
    }
};

constexpr bool next_clean_create_frame(uint64_t failed, uint64_t current) {
    // Zero leaves the legacy identity fence in force for callers without a
    // simulation frame. Equality blocks repeated viewport or HUD passes.
    return current && failed && current != failed;
}

} // namespace kja_fpcut01
