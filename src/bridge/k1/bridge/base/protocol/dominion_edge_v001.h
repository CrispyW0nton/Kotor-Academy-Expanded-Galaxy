#pragma once
#include "dominion_return_wire_v001.h"

namespace kja_dominion_edge {
using kja_dominion_return::Broken;
using kja_dominion_return::token;
constexpr uint32_t JoinMs = 100;

struct Make {
    uint32_t message = 0, detail = 0, time = 0;

    bool matches(const Make& other) const {
        return message && message == other.message && detail == other.detail && time == other.time;
    }
};

struct Edges {
    uint64_t sequence = 0;
    uint32_t serial = kja_dominion_return::TokenBit, down = 0;
    Make make{};

    void invalidate() {
        ++sequence;
        down = 0;
        make = {};
    }

    void observe(const Make& original) {
        const bool overlap = down != 0;
        invalidate();
        if (overlap || serial >= Broken - 1) return;
        down = ++serial;
        make = original;
    }
};

struct RouteSample {
    uint64_t sequence = 0;
    uint32_t edge = 0, time = 0;
    Make queued{};
};

enum class KeyLevel { uncertain, up, down };

struct RoutedPress {
    uint32_t proof = 0;
    RouteSample pending{};
    bool joining = false, blocked = false;
    uint64_t retired = 0;

    uint32_t observe(bool scope, bool held, bool physical, bool rise, const RouteSample& sample,
                     const Edges& live, KeyLevel level, uint32_t now) {
        if (!scope || !held || !physical) {
            // A routed-up sample can precede a new make later in the same tick.
            // A blocked route also retires any make already delivered after that sample.
            const bool idle = scope && !held && !physical;
            // RAW delivery may trail a window make by a sample. Preserve a
            // fresh unused make while the Windows lane is already down.
            const auto boundary = idle ? (level == KeyLevel::up || proof || joining ? sample.sequence : retired)
                                       : live.sequence;
            if (boundary > retired) retired = boundary;
            proof = 0;
            joining = false;
            if (!idle || level == KeyLevel::up) blocked = level != KeyLevel::up;
            return 0;
        }
        if (rise) {
            proof = 0;
            pending = sample;
            joining = !blocked && (sample.edge ? sample.sequence > retired : sample.queued.message != 0);
        }
        if (!joining) return 0;
        if (now - pending.time > JoinMs) {
            joining = false;
            return 0;
        }
        const bool existing = pending.edge != 0;
        const uint64_t expected = pending.sequence + (existing ? 0 : 1);
        if (live.sequence > expected || (live.sequence == expected &&
            (!token(live.down) || (existing ? live.down != pending.edge : !live.make.matches(pending.queued))))) {
            joining = false;
            return 0;
        }
        if (live.sequence == expected && now - live.make.time > JoinMs) {
            joining = false;
            return 0;
        }
        if (live.sequence == expected && level == KeyLevel::down) {
            proof = live.down;
            retired = live.sequence;
            joining = false;
            return proof;
        }
        // The routed rising tick may leave one specific make unresolved.
        // Only the immediately following input tick may complete the join.
        if (!rise) joining = false;
        return 0;
    }

    uint32_t publish(uint32_t grantPress, uint32_t routedPress, bool held,
                     const Edges& live, bool qualified) const {
        if (!proof || !grantPress || grantPress != routedPress || !held) return 0;
        if (live.down != proof) return Broken;
        return qualified ? proof : 0;
    }
};
}
