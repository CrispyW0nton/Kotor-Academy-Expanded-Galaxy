#pragma once
#include <cstdint>
namespace kja_hk50_recovery {
constexpr uint32_t actor = 0x219u;
struct Input {
    uint64_t now = 0;
    uint32_t load_generation = 0, player = 0, area = 0;
    bool enabled = false, exact = false, thread = false, module = false, loading = false;
    bool alive = false, paused = false, gui = false, scripted = false, classic_round = false;
};
inline bool usable(const Input& i) {
    return i.enabled && i.exact && i.thread && i.module && !i.loading && i.alive && !i.paused && !i.gui &&
           !i.scripted && !i.classic_round && i.player && i.area && i.player != 0x7f000000u && i.area != 0x7f000000u;
}
struct Facts {
    uint32_t object = 0, area = 0;
    bool scripts = false, preflight = false, queue_empty = false, native_owner = false;
};
inline bool eligible(const Input& i, const Facts& f) {
    return usable(i) && f.object == actor && f.area == i.area && f.scripts && f.preflight && f.queue_empty;
}
struct Context {
    uint32_t generation = 0, player = 0, area = 0, epoch = 0;
    bool unavailable = true;
    uint32_t observe(bool loading, uint32_t pc, uint32_t a, uint32_t module_epoch) {
        const bool invalid = loading || !pc || !a || pc == 0x7f000000u || a == 0x7f000000u;
        if (!generation || invalid != unavailable || pc != player || a != area || module_epoch != epoch) {
            ++generation;
            if (!generation) ++generation;
        }
        unavailable = invalid;
        player = pc;
        area = a;
        epoch = module_epoch;
        return generation;
    }
};
enum class State { waiting, consumed, queued, refused };
struct Driver {
    State state = State::waiting;
    uint32_t generation = 0, player = 0, area = 0;
    uint64_t since = 0;
    bool tracking = false;
    bool due(const Input& i) {
        if (state != State::waiting) return false; // load/config toggles cannot rearm a spent attempt
        if (!usable(i)) {
            tracking = false;
            return false;
        }
        if (!tracking || generation != i.load_generation || player != i.player || area != i.area || i.now < since) {
            generation = i.load_generation;
            player = i.player;
            area = i.area;
            since = i.now;
            tracking = true;
            return false;
        }
        return i.now - since >= 1000;
    }
    bool consume(const Input& i, const Facts& f) {
        if (!due(i) || !eligible(i, f) || !f.native_owner) return false;
        state = State::consumed;
        return true;
    }
    void finish(bool queue_readback) {
        if (state == State::consumed) state = queue_readback ? State::queued : State::refused;
    }
};
// Read-only activation reason. No observation consumes or rearms the driver.
enum class Activation {
    disabled,
    exact,
    thread,
    module,
    loading,
    identity,
    dead,
    paused,
    gui,
    scripted,
    classic_round,
    settling,
    probing,
    consumed,
    queued,
    refused
};
inline Activation activation(const Driver& d, const Input& i) {
    if (d.state == State::consumed) return Activation::consumed;
    if (d.state == State::queued) return Activation::queued;
    if (d.state == State::refused) return Activation::refused;
    if (!i.enabled) return Activation::disabled;
    if (!i.exact) return Activation::exact;
    if (!i.thread) return Activation::thread;
    if (!i.module) return Activation::module;
    if (i.loading) return Activation::loading;
    if (!i.player || !i.area || i.player == 0x7f000000u || i.area == 0x7f000000u) return Activation::identity;
    if (!i.alive) return Activation::dead;
    if (i.paused) return Activation::paused;
    if (i.gui) return Activation::gui;
    if (i.scripted) return Activation::scripted;
    if (i.classic_round) return Activation::classic_round;
    if (!d.tracking || d.generation != i.load_generation || d.player != i.player || d.area != i.area ||
        i.now < d.since || i.now - d.since < 1000)
        return Activation::settling;
    return Activation::probing;
}
inline const char* activation_name(Activation a) {
    switch (a) {
        case Activation::disabled: return "disabled";
        case Activation::exact: return "exact_exe";
        case Activation::thread: return "thread";
        case Activation::module: return "module";
        case Activation::loading: return "loading";
        case Activation::identity: return "identity";
        case Activation::dead: return "player_dead";
        case Activation::paused: return "paused";
        case Activation::gui: return "gui";
        case Activation::scripted: return "scripted";
        case Activation::classic_round: return "classic_round";
        case Activation::settling: return "settling";
        case Activation::probing: return "probing";
        case Activation::consumed: return "consumed";
        case Activation::queued: return "countdown_queued";
        case Activation::refused: return "refused";
    }
    return "unknown";
}
}
