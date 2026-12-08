#pragma once
#include <cstdint>
namespace kja_boundary05 {
enum class Boundary {
    off,
    menu,
    dialogue,
    cutscene,
    stunt,
    round,
    save,
    area_exit,
    load,
    death,
    stale,
    script_move,
    peer_lost,
    peer_ready,
    classic_switch,
    classic_round,
    pause,
    fault,
    reverse
};
enum class Phase { pre, commit, refused, fallback };
inline const char* name(Boundary b) {
    static const char* n[] = {"off",           "menu",        "dialogue",  "cutscene",   "stunt",
                              "round",         "save",        "area-exit", "load",       "death",
                              "stale",         "script-move", "peer-lost", "peer-ready", "classic-switch",
                              "classic-round", "pause",       "fault",     "reverse"};
    return n[unsigned(b)];
}
inline const char* name(Phase p) {
    static const char* n[] = {"pre", "commit", "refused", "fallback"};
    return n[unsigned(p)];
}
struct Event {
    Boundary boundary;
    Phase phase;
    uint32_t epoch, token;
};
using Callback = void (*)(const Event&);
struct Bus {
    Callback slots[8]{};
    uint32_t thread = 0;
    bool delivering = false;
    bool subscribe(Callback f, uint32_t caller) {
        if (!f || caller != thread || delivering) return false;
        for (auto s : slots)
            if (s == f) return true;
        for (auto& s : slots)
            if (!s) {
                s = f;
                return true;
            }
        return false;
    }
    bool emit(Event e, uint32_t caller) {
        if (caller != thread || delivering) return false;
        delivering = true;
        for (auto s : slots)
            if (s) s(e);
        delivering = false;
        return true;
    }
};
inline Bus bus;
}
