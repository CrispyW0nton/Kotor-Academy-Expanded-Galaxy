#pragma once
#include <cstdint>

namespace kja_dominion_return {
// GRIP04 Grant::values.reserved[2], scoped to the controlled Dominion row. Zero is missing proof. Legacy grants leave
// this word clear.
constexpr uint32_t TokenBit = 0x80000000u;
constexpr uint32_t Broken = 0xffffffffu;
inline bool token(uint32_t value) {
    return (value & TokenBit) && value != Broken;
}

struct Edges {
    uint32_t serial = TokenBit, down = 0;

    void invalidate() { down = 0; }

    void observe(bool make, bool previouslyDown) {
        if (!make)
            invalidate();
        else if (!previouslyDown && serial < Broken - 1)
            down = ++serial;
    }
};

struct RoutedPress {
    uint32_t proof = 0;

    void observe(bool routeHeld, bool originalRise, uint32_t edge) {
        if (!routeHeld)
            proof = 0;
        else if (originalRise)
            proof = token(edge) ? edge : 0;
    }

    uint32_t publish(uint32_t grantPress, uint32_t routedPress, bool held, uint32_t observedEdge,
                     bool qualified) const {
        if (!proof || !grantPress || grantPress != routedPress || !held) return 0;
        if (observedEdge != proof) return Broken;
        return qualified ? proof : 0;
    }
};
}
