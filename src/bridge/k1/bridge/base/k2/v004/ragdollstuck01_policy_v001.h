#pragma once
#include <cmath>
#include <cstdint>

namespace kja_ragdollstuck01 {

enum class AnchorSource { unavailable, server, client_corpse };

template<class Point>
struct LootAnchor {
    Point position{};
    bool captured = false;

    // The caller has already bound the exact client, model, root and scope.
    AnchorSource observe(bool serverPresent, bool sameDeadServer, Point sample,
                         bool followingClientCorpse) {
        if (sameDeadServer && std::isfinite(sample.x) && std::isfinite(sample.y) &&
            std::isfinite(sample.z)) {
            position = sample;
            captured = true;
            return AnchorSource::server;
        }
        if (!serverPresent && followingClientCorpse && captured)
            return AnchorSource::client_corpse;
        return AnchorSource::unavailable;
    }
};

// These are the dead-creature clips admitted by Steam/Aspyr's native setter.
constexpr bool native_corpse_clip(std::uint16_t animation) {
    return animation == 10006 || animation == 10008 || animation == 10156;
}

}
