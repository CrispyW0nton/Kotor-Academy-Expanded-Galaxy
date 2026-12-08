#pragma once

namespace kja_npcdual {
namespace pose = kja_pose;

// K2 FindAnimation returns a relocated Animation. ApplyControllers matches the animation node's short id to Part+0x28.
// These are read-only witnesses.
struct RotationTrack {
    uintptr_t values = 0;
    unsigned rows = 0, time = 0, first = 0, width = 0;
};

struct Clip {
    uintptr_t address = 0, root = 0;
    float length = 0.f;
    RotationTrack track[pose::max_nodes]{};
    bool ready = false;
};

inline bool sample(const RotationTrack& track, float time, pose::PartTRS& part) {
    using pose::field;
    if (!track.rows) return true;
    unsigned upper = 0;
    for (; upper < track.rows; ++upper) {
        const float key = field<float>(track.values, 4 * (track.time + upper));
        if (!std::isfinite(key)) return false;
        if (key >= time) break;
    }
    const unsigned left = upper ? upper - 1 : 0;
    const unsigned right = std::min(upper, track.rows - 1);
    auto value = [&](unsigned row, pose::PartTRS& out) {
        const unsigned index = track.first + track.width * row;
        if (track.width == 4) {
            float xyzw[4]{};
            if (!pose::copy_read(track.values + 4 * index, xyzw, sizeof(xyzw))) return false;
            for (unsigned c = 0; c < 4; ++c) out.q[c] = xyzw[(c + 3) % 4];
        } else {
            uint32_t packed = 0;
            if (!pose::copy_read(track.values + 4 * index, &packed, sizeof(packed))) return false;
            float x = float(packed & 2047u) / 1023.f - 1.f;
            float y = float((packed >> 11) & 2047u) / 1023.f - 1.f;
            float z = float(packed >> 22) / 511.f - 1.f;
            const float squared = x * x + y * y + z * z;
            if (squared > 1.f) {
                const float n = std::sqrt(squared);
                x /= n;
                y /= n;
                z /= n;
            }
            out.q[0] = std::sqrt(std::max(0.f, 1.f - squared));
            out.q[1] = x;
            out.q[2] = y;
            out.q[3] = z;
        }
        return pose::unit_trs(out);
    };
    pose::PartTRS a = part, b = part;
    if (!value(left, a) || !value(right, b)) return false;
    const float from = field<float>(track.values, 4 * (track.time + left));
    const float to = field<float>(track.values, 4 * (track.time + right));
    if (right != left && !(to > from)) return false;
    const double w = right == left ? 0. : std::clamp(double(time - from) / double(to - from), 0., 1.);
    // Native quaternion interpolation uses the shorter arc.
    double dot = 0.;
    for (unsigned c = 0; c < 4; ++c) dot += double(a.q[c]) * b.q[c];
    const double angle = std::acos(std::clamp(std::abs(dot), 0., 1.));
    const double sine = std::sin(angle);
    const double wa = sine > 1.e-5 ? std::sin((1. - w) * angle) / sine : 1. - w;
    const double wb = (dot < 0. ? -1. : 1.) * (sine > 1.e-5 ? std::sin(w * angle) / sine : w);
    double norm = 0.;
    for (unsigned c = 0; c < 4; ++c) {
        part.q[c] = float(wa * a.q[c] + wb * b.q[c]);
        norm += double(part.q[c]) * part.q[c];
    }
    if (!(norm > .5 && norm < 1.5)) return false;
    for (float& q : part.q) q /= float(std::sqrt(norm));
    return true;
}

inline bool visit(uintptr_t node, const int* ids, int count, Clip& clip, unsigned depth, unsigned& budget) {
    using pose::field;
    if (!node || !budget || depth > 48) return false;
    --budget;
    const int id = field<int16_t>(node, 2);
    for (int i = 0; i < count; ++i)
        if (id >= 0 && ids[i] == id) {
            const auto controllers = field<uintptr_t>(node, 0x38);
            const unsigned n = field<unsigned>(node, 0x3c);
            const auto values = field<uintptr_t>(node, 0x44);
            const unsigned size = field<unsigned>(node, 0x48);
            if (n > 64 || (n && (!controllers || !values))) return false;
            for (unsigned k = 0; k < n; ++k) {
                const auto c = controllers + 16 * k;
                if (field<uint32_t>(c, 0) != 20) continue; // orientation controller
                const unsigned kind = field<uint8_t>(c, 12) & 15u;
                RotationTrack track{values, field<uint16_t>(c, 6), field<uint16_t>(c, 8), field<uint16_t>(c, 10),
                                    kind == 4 ? 4u : 1u};
                if (!track.rows || track.rows > 1024 || (kind != 2 && kind != 4) || track.time + track.rows > size ||
                    track.first + track.rows * track.width > size || clip.track[i].rows)
                    return false;
                clip.track[i] = track;
            }
        }
    const auto children = field<uintptr_t>(node, 0x2c);
    const auto n = field<unsigned>(node, 0x30);
    if (n > 192 || (n && !children)) return false;
    for (unsigned i = 0; i < n; ++i)
        if (!visit(field<uintptr_t>(children, 4 * i), ids, count, clip, depth + 1, budget)) return false;
    return true;
}

inline Clip bind(const pose::Cache& cache, uintptr_t animation) {
    Clip clip{};
    if (!animation) return clip;
    clip.address = animation;
    clip.length = pose::field<float>(animation, 0x50);
    clip.root = pose::field<uintptr_t>(animation, 0x28);
    if (!(clip.length > .01f && clip.length < 60.f) || !clip.root || cache.spine <= 0) return clip;
    int ids[pose::max_nodes];
    std::fill_n(ids, pose::max_nodes, -1);
    for (int i = cache.spine; i > 0; i = cache.map->entries[i].parent)
        ids[i] = pose::field<int32_t>(cache.h[i].part, 0x28);
    for (int i = 0; i < cache.map->count; ++i)
        if (cache.arm_group[i]) ids[i] = pose::field<int32_t>(cache.h[i].part, 0x28);
    unsigned budget = 768;
    if (!visit(clip.root, ids, cache.map->count, clip, 0, budget)) return clip;
    unsigned required = 0;
    for (int i = 0; i < cache.map->count; ++i) {
        if (!clip.track[i].rows) continue;
        const char* name = cache.map->entries[i].name;
        for (unsigned h = 0; h < 2; ++h) {
            if (!_stricmp(name, h ? "lbicep_g" : "rbicep_g")) required |= 1u << (3 * h);
            if (!_stricmp(name, h ? "lforearm_g" : "rforearm_g")) required |= 2u << (3 * h);
            if (!_stricmp(name, h ? "lhand_g" : "rhand_g")) required |= 4u << (3 * h);
        }
    }
    clip.ready = required == 63;
    return clip;
}
}
