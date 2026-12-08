#pragma once
#include <cstdint>

namespace scene352 {
enum class Why {
    unknown,
    loading,
    focus,
    paused,
    movie,
    approach,
    dialogue,
    stunt,
    cutscene,
    fade,
    modal,
    vm,
    timer,
    queue,
    transition,
    boundary,
    settling,
    clear,
    native_input
};
inline const char* name(Why w) {
    const char* const names[] = {"unknown",
                                 "loading",
                                 "focus",
                                 "pause",
                                 "movie",
                                 "approach",
                                 "dialogue",
                                 "stunt",
                                 "cutscene",
                                 "fade",
                                 "panel",
                                 "script-running",
                                 "delayed-script",
                                 "action-queue",
                                 "transition",
                                 "native-consumer",
                                 "settling",
                                 "quiet",
                                 "native-input-down"};
    return names[static_cast<unsigned>(w)];
}
struct Identity {
    uintptr_t module{}, area{};
    uint32_t player{};
    bool operator!=(const Identity& o) const { return module != o.module || area != o.area || player != o.player; }
};
struct Facts {
    Identity world{};
    Why reason = Why::unknown;
    uintptr_t panel{};
    uint32_t owner{}, entry = ~0u;
    bool orphan = false;
};
struct Guard {
    static constexpr uint64_t quiet_ms = 750, orphan_ms = 20000, max_gap_ms = 125;
    Identity world{};
    uint64_t last{}, quiet_since{}, orphan_since{};
    uint32_t visit{}, scene{}, owner{}, entry = ~0u;
    uintptr_t panel{};
    Why reason = Why::unknown;
    bool observed{}, clearing{}, timing_orphan{}, attempted{}, recovering{}, new_world = true;
    bool held() const { return reason != Why::clear; }
    void interrupt(bool load) {
        if (!held()) ++scene;
        reason = Why::boundary;
        clearing = timing_orphan = false;
        new_world |= load;
    }
    // Only a complete game-thread frame can grant. An event can revoke immediately.
    bool update(const Facts& f, uint64_t now) {
        const bool changed = new_world || world != f.world;
        const bool gap = !observed || now < last || now - last > max_gap_ms;
        const bool new_panel = panel != f.panel || owner != f.owner || entry != f.entry;
        if (changed) {
            ++visit;
            ++scene;
            new_world = false;
            world = f.world;
        }
        if (!changed && held() && panel && f.panel && new_panel) ++scene;
        if (gap || changed || new_panel || !f.orphan) timing_orphan = false;
        if (changed || new_panel || !f.panel) attempted = false;
        if (gap || changed || f.reason != Why::clear) clearing = false;
        if (!held() && (gap || changed || f.reason != Why::clear) && !changed) ++scene;
        last = now;
        observed = true;
        panel = f.panel;
        owner = f.owner;
        entry = f.entry;
        reason = f.reason;
        if (reason == Why::clear) {
            if (!clearing) {
                quiet_since = now;
                clearing = true;
            }
            if (now - quiet_since < quiet_ms) reason = Why::settling;
        }
        if (!f.orphan || attempted || recovering) return false;
        if (!timing_orphan) {
            orphan_since = now;
            timing_orphan = true;
        }
        if (now - orphan_since < orphan_ms) return false;
        attempted = true;
        return true;
    }
};
}
