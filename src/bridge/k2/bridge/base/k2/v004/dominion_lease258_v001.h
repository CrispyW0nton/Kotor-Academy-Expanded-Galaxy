#pragma once
#include <cstdint>

namespace kja_dominion_lease258 {

enum class Offer { ordinary, pending, choked };

// One replacement per captured actor and press. Store identity and admission
// proof only. The NPC runtime rebuilds every pose and attachment from scratch.
struct Ticket {
    uint32_t retired = 0, offered = 0, session = 0;
    uint32_t member = 0, revision = 0;
    uint64_t started = 0, effect = 0;

    static constexpr uint64_t WindowMs = 1200;

    bool begin(uint32_t owner, uint32_t producer, uint64_t now,
               uint64_t uid, uint32_t ordinal, uint32_t rev) {
        if (retired || !owner || !producer || !now) return false;
        retired = owner;
        session = producer;
        started = now;
        effect = uid;
        member = ordinal;
        revision = rev;
        return true;
    }

    void close() { started = 0; }

    bool open(uint32_t producer, uint64_t now) const {
        return started && session == producer && now >= started && now - started <= WindowMs;
    }

    Offer offer(bool cast_window, bool commandable, bool native_choke, bool has_status,
                uint64_t uid) const {
        if (native_choke && (!effect || effect == uid) && (cast_window || effect)) return Offer::choked;
        if (cast_window && !effect && commandable && !has_status) return Offer::pending;
        return Offer::ordinary;
    }

    bool acknowledged(uint32_t owner, bool active_echo) const {
        return active_echo && offered && owner == offered && owner != retired;
    }
};

} // namespace kja_dominion_lease258
