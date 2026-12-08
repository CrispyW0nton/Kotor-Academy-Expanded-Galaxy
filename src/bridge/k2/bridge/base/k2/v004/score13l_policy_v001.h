#pragma once
#include <cmath>
#include <cstdint>
namespace kja_score13l {
struct Anchor {
    uint32_t target = 0, generation = 0, epoch = 0, area = 0, triangle = 0, node = 0, index[3]{};
    uintptr_t gob = 0, model = 0, root = 0, asset = 0;
    float u = 0, v = 0;
};
constexpr float hot(double age) {
    return age >= 0 && age < 1.2 ? float(1 - age / 1.2) : 0;
}
constexpr float core(double age) {
    return age >= 0 && age < .18 ? float(1 - age / .18) : 0;
}
constexpr float dark(double age, double life) {
    return age >= 0 && age < life ? float(1 - age / life) : 0;
}
inline bool barycentric(float u, float v) {
    return std::isfinite(u) && std::isfinite(v) && u >= 0 && v >= 0 && u + v <= 1.00001f;
}
}
