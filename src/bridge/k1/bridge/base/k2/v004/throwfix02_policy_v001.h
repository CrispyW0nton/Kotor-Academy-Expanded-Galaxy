#pragma once
#include <cstdint>
#include "throwfix06_shared_v001.h"

namespace kja_throwfix02 {
constexpr uint32_t invalid = 0x7f000000u;
constexpr unsigned max_targets = 3;
constexpr uint32_t classic_session = 0x4b325448u;
constexpr uint32_t sequence_first = 0x50000000u, sequence_last = 0x5ffffff0u;
constexpr bool throw_sequence(uint32_t n) {
    return n >= sequence_first && n <= sequence_last;
}
constexpr uint64_t peer_age_ms = 250, flight_ms = 3800;

enum class End : uint32_t {
    none,
    hit,
    miss,
    wall,
    target_dead,
    stun,
    knockdown,
    cutscene,
    pause,
    companion_down,
    mode_switch,
    module,
    save,
    load,
    peer_lost,
    timeout,
    no_launch
};
constexpr const char* name(End reason) {
    switch (reason) {
        case End::hit: return "hit";
        case End::miss: return "miss";
        case End::wall: return "wall";
        case End::target_dead: return "target_dead";
        case End::stun: return "stun";
        case End::knockdown: return "knockdown";
        case End::cutscene: return "cutscene";
        case End::pause: return "pause";
        case End::companion_down: return "companion_down";
        case End::mode_switch: return "mode_switch";
        case End::module: return "module";
        case End::save: return "save";
        case End::load: return "load";
        case End::peer_lost: return "peer_lost";
        case End::timeout: return "timeout";
        case End::no_launch: return "no_launch";
        default: return "none";
    }
}

enum class Cut { stock, intact, exact };
constexpr Cut cut_route(bool enabled, bool protected_actor, bool lethal_saber, bool measured) {
    if (!enabled || protected_actor) return Cut::stock;
    return lethal_saber && measured ? Cut::exact : Cut::intact;
}

struct Lease {
    uint32_t token = 0, next = 0;
    uint64_t hits = 0;
    unsigned count = 0;

    constexpr bool begin(bool admitted, bool paid, unsigned targets, bool held = false) {
        if (token || !admitted || !paid || targets > (held ? kja_throwfix06::contacts : max_targets)) return false;
        if (++next == 0) ++next;
        token = next;
        hits = 0;
        count = targets;
        return true;
    }
    constexpr bool take(uint32_t id, unsigned index) {
        if (!token || id != token || index >= count || (hits & kja_throwfix06::contact_bit(index))) return false;
        hits |= kja_throwfix06::contact_bit(index);
        return true;
    }
    constexpr bool finish(uint32_t id, End reason) {
        if (!token || id != token || reason == End::none) return false;
        token = 0;
        return true;
    }
};
}
