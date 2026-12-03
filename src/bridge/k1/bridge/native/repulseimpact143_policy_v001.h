#pragma once
#include <cmath>
#include <cstdint>

namespace repulseimpact143 {
inline constexpr uint32_t spell = 305;
inline constexpr uint32_t max_sample_ms = 120;

struct Gate {
    uint32_t player = 0, area = 0, epoch = 0;
    uint32_t boundary = 0, last_cast = 0;

    bool observe(bool live, uint32_t actor, uint32_t room, uint32_t generation, uint32_t now) {
        if (!live || !actor || !generation) {
            player = area = epoch = 0;
            boundary = now;
            return false;
        }
        if (player != actor || area != room || epoch != generation) {
            player = actor;
            area = room;
            epoch = generation;
            boundary = now;
        }
        return true;
    }

    bool take(uint32_t cast, uint32_t born, uint32_t stamp, uint32_t now,
              float nx, float ny, float nz) {
        const float length_squared = nx * nx + ny * ny + nz * nz;
        if (!player || !cast || (last_cast && int32_t(cast - last_cast) <= 0) ||
            int32_t(born - boundary) <= 0 || now - stamp >= max_sample_ms ||
            !std::isfinite(length_squared) || length_squared < .81f ||
            length_squared > 1.21f || nz < .35f) return false;
        last_cast = cast;
        return true;
    }
};
}
