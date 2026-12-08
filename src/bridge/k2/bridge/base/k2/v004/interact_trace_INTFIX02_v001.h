#pragma once
#include <array>
#include <cstdint>

namespace kja_intfix02 {
constexpr uint64_t duration_ms = 5000;
constexpr unsigned line_limit = 64;
constexpr uint32_t unknown = 0xffffffffu;
constexpr uint32_t no_object = 0x7f000000u;

template <class Read>
bool contains_conversation_event(uintptr_t node, uint32_t player, uint32_t target, Read read, uint32_t& mask) {
    mask = 0;
    for (unsigned i = 0; node && i < 128; ++i) {
        const auto event = read(node + 8);
        if (!event) return false;
        if (read(event + 0x10) == 10) {
            const auto from = read(event + 8), to = read(event + 0xc);
            if ((from == player && to == target) || (from == target && to == player)) {
                const auto payload = read(event + 0x14);
                if (payload) {
                    const auto subtype = read(payload) & 0xffff;
                    if (subtype == 7) mask |= 1;
                    if (subtype == 0x19 && to == target) mask |= 2;
                    if (subtype == 1 && to == target) mask |= 4;
                }
            }
        }
        node = read(node + 4);
    }
    return !node;
}

enum Field {
    target_head,
    target_length,
    target_18,
    player_head,
    player_length,
    player_18,
    server_pause,
    wrapper_load,
    server_load,
    client_pause,
    client_flags,
    marker,
    global_marker,
    controlled,
    mapped,
    server_pc,
    client_pc,
    target_registered,
    mode,
    client_dialogue,
    events,
    event_complete,
    field_count
};
using Snapshot = std::array<uint32_t, field_count>;

enum Witness : uint32_t {
    head18 = 1,
    retained18 = 2,
    requeued18 = 4,
    departed18 = 8,
    queue_held = 16,
    event7 = 32,
    event_use = 64,
    event_dialogue = 128,
    missing_server = 256,
    missing_client = 512,
    requeue_gate = 1024,
    open_dialogue = 2048,
    target_lost = 4096,
    sample_fault = 8192
};

struct Window {
    bool active = false, have_range = false;
    uint64_t started = 0;
    uint32_t seen = 0, first = 0, last = 0;
    unsigned lines = 0, samples = 0, suppressed = 0;
    Snapshot snapshot{};

    void start(uint64_t now) {
        *this = {};
        active = true;
        started = now;
        lines = 1; // dispatch
    }
    bool expires(uint64_t now) const { return now - started >= duration_ms; }
    bool detail() {
        if (lines >= line_limit - 1) {
            ++suppressed;
            return false;
        }
        ++lines;
        return true;
    }
    bool newly(uint32_t bits) {
        const bool fresh = (seen & bits) != bits;
        seen |= bits;
        return fresh;
    }
    template <class Emit> void flush(Emit emit) {
        if (have_range && detail()) emit(first, last, snapshot);
        have_range = false;
    }
    template <class Emit> void record(uint32_t frame, const Snapshot& next, Emit emit) {
        ++samples;
        if (!have_range || next != snapshot || frame != last + 1) {
            flush(emit);
            snapshot = next;
            first = frame;
            have_range = true;
        }
        last = frame;
    }
};
} // namespace kja_intfix02
