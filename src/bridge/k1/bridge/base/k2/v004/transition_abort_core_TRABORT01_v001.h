#pragma once
#include <cstdint>
namespace kja_trabort {
struct Input {
    uint64_t now = 0;
    uint32_t player = 0, area = 0;
    bool enabled = false, exact = false, thread = false, module = false, loading = false;
    bool player_valid = false, alive = false, paused = false, gui = false, scripted = false, classic_round = false;
};
inline bool usable(const Input& i) {
    return i.enabled && i.exact && i.thread && i.module && !i.loading && i.player_valid && i.alive && i.player &&
           i.area && i.player != 0x7f000000u && i.area != 0x7f000000u && !i.paused && !i.gui && !i.scripted &&
           !i.classic_round;
}
enum class Status { waiting, ready, refused };
struct Driver {
    uint32_t player = 0, area = 0;
    uint64_t since = 0;
    bool loading = false, tracked = false, settling = false;
    Status status = Status::waiting;
    int result = 0;
    void reset() {
        player = area = 0;
        since = 0;
        tracked = settling = false;
        status = Status::waiting;
        result = 0;
    }
    bool due(const Input& i) {
        if (i.loading && !loading) reset();
        loading = i.loading;
        if (!i.module || !i.enabled) {
            reset();
            return false;
        }
        // A blocked frame breaks the safe-idle interval, but cannot rearm a completed/refused attempt in the same
        // actor/area.
        if (!usable(i)) {
            settling = false;
            return false;
        }
        if (!tracked || player != i.player || area != i.area || i.now < since) {
            reset();
            tracked = settling = true;
            player = i.player;
            area = i.area;
            since = i.now;
            return false;
        }
        if (status != Status::waiting) return false;
        if (!settling) {
            settling = true;
            since = i.now;
            return false;
        }
        return i.now - since >= 1000;
    }
    void finish(int value) {
        result = value;
        status = (value == 1 || value == 2) ? Status::ready : Status::refused;
    }
};
}
