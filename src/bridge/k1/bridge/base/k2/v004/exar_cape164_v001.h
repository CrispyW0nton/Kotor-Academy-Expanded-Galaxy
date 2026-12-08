#pragma once
#include <initializer_list>
#include <iterator>
#include "pose_core_v004.h"
#include "exar_cape164_geometry_v001.h"

namespace kja_exar_cape164 {
using namespace kja_pose;
inline bool enabled = false;

template <class ReadRest> bool bind(const Map& map, const char* model, const char* supermodel, ReadRest read) {
    if (_stricmp(model, "PMBOM") || _stricmp(supermodel, "S_Female02") || map.count != int(std::size(rest_nodes)))
        return false;
    for (int i = 0; i < map.count; ++i) {
        const auto& rest = rest_nodes[i];
        T local{};
        if (_stricmp(rest.name, map.entries[i].name) || rest.parent != map.entries[i].parent || !read(i, local) ||
            !finite(local.p) || length(local.p - rest.position) > .0001)
            return false;
        float q[4]{};
        to_quat(local, q);
        double dot = 0;
        for (int c = 0; c < 4; ++c) dot += double(q[c]) * rest.xyzw[c];
        if (!std::isfinite(dot) || std::abs(dot) < .99999) return false;
    }
    for (int i : cape_joints)
        if (map.entries[i].source >= 0) return false;
    return true;
}

struct Capsule {
    V start, axis;
    double inv_length_sq, radius;
};
struct Result {
    bool accepted = false;
    double before = 0, after = 0;
};

inline bool valid_local(const PartTRS& part) {
    double norm = 0;
    for (float q : part.q) norm += double(q) * q;
    return finite({part.p[0], part.p[1], part.p[2]}) && std::isfinite(norm) && std::abs(norm - 1) < .01 &&
           std::abs(part.scale - 1) < .001;
}

inline double penetration(const T (&bones)[8], const Capsule (&legs)[4]) {
    double worst = 0;
    for (const auto& sample : surface) {
        V p{};
        for (unsigned j = 0; j < sample.count; ++j) {
            const auto& w = sample.weights[j];
            const T& bone = bones[w.bone];
            p = p + (bone.p + rotate(bone, w.local)) * w.amount;
        }
        for (const auto& c : legs) {
            const V d = p - c.start;
            const V normal = d - c.axis * std::clamp(dot(d, c.axis) * c.inv_length_sq, 0., 1.);
            worst = std::max(worst, c.radius - length(normal));
        }
    }
    return worst;
}

inline T rest_rotation(int node) {
    const auto& q = rest_nodes[node].xyzw;
    T result = quaternion(q[0], q[1], q[2], q[3]);
    result.p = rest_nodes[node].position;
    return result;
}

// Compose under the displayed torso. Only cape helper locals are published. No history, second clock, repeated
// integration, actor-scale conversion or alteration of the native solver. Failed input leaves the caller's pose intact.
inline Result apply(const PartTRS (&native_cape)[6], PartTRS* pose) {
    T displayed[std::size(rest_nodes)]{};
    for (unsigned i = 0; i < std::size(rest_nodes); ++i) {
        if (!body_nodes[i]) continue;
        if (!valid_local(pose[i])) return {};
        const T local = from_native(pose[i]);
        const int p = rest_nodes[i].parent;
        displayed[i] = p < 0 ? local : mul(displayed[p], local);
    }
    Capsule legs[4]{};
    for (int i = 0; i < 4; ++i) {
        const V start = displayed[leg_segments[i][0]].p;
        const V axis = displayed[leg_segments[i][1]].p - start;
        const double length_sq = dot(axis, axis);
        if (!std::isfinite(length_sq) || length_sq < .05 || length_sq > .36) return {};
        legs[i] = {start, axis, 1. / length_sq, i % 2 == 0 ? .133 : .088};
    }
    T native[6]{};
    for (int i = 0; i < 6; ++i) {
        if (!valid_local(native_cape[i])) return {};
        native[i] = from_native(native_cape[i]);
        // The six authored helper translations are stationary. A mismatch indicates a different asset or an animation
        // requiring its own path.
        if (length(native[i].p - rest_nodes[cape_joints[i]].position) > .002) return {};
    }
    auto evaluate = [&](const T(&local)[6]) {
        T bones[8]{};
        for (int i = 0; i < 6; ++i) bones[i] = mul(i % 3 == 0 ? displayed[torso] : bones[i - 1], local[i]);
        bones[6] = displayed[arm];
        bones[7] = displayed[upper_torso];
        return penetration(bones, legs);
    };

    Result report{true, evaluate(native), 0};
    report.after = report.before;
    T chosen[6]{};
    std::copy_n(native, 6, chosen);
    constexpr double tolerance = .004; // Proxy depth before contact correction.
    if (report.before > tolerance) {
        auto test = [&](const T(&reference)[6], double angle, T(&trial)[6]) {
            std::copy_n(reference, 6, trial);
            T swing = quaternion(-std::sin(angle * .5), 0, 0, std::cos(angle * .5));
            for (int i : {0, 3}) {
                trial[i] = mul(swing, reference[i]);
                trial[i].p = reference[i].p; // pin stays attached to torso_g
            }
            return evaluate(trial);
        };
        // The negative torso-local X swing moves the two unequal chains posteriorly. It retains axial twist and all six
        // native local offsets.
        auto search = [&](const T(&reference)[6]) {
            double low = 0;
            for (int degrees : {0, 12, 24, 36}) {
                double high = degrees * pi / 180.;
                T trial[6]{};
                double error = test(reference, high, trial);
                if (error < report.after) {
                    report.after = error;
                    std::copy_n(trial, 6, chosen);
                }
                if (error > tolerance) {
                    low = high;
                    continue;
                }
                // Retain the smallest tested correction that maintains the clearance. Always retain the known passing
                // upper endpoint.
                for (int step = 0; step < 5 && high > low; ++step) {
                    const double mid = (low + high) * .5;
                    error = test(reference, mid, trial);
                    if (error > tolerance)
                        low = mid;
                    else {
                        high = mid;
                        report.after = error;
                        std::copy_n(trial, 6, chosen);
                    }
                }
                break;
            }
        };
        search(native);
        if (report.after > tolerance) {
            T rest[6]{};
            for (int i = 0; i < 6; ++i) {
                rest[i] = rest_rotation(cape_joints[i]);
                rest[i].p = native[i].p;
            }
            search(rest);
        }
    }
    for (int i = 0; i < 6; ++i) {
        pose[cape_joints[i]] = native_cape[i];
        float q[4]{};
        to_quat(chosen[i], q);
        const float wxyz[4] = {q[3], q[0], q[1], q[2]};
        double hemisphere = 0;
        for (int c = 0; c < 4; ++c) hemisphere += double(wxyz[c]) * native_cape[i].q[c];
        if (report.after != report.before)
            for (int c = 0; c < 4; ++c) pose[cape_joints[i]].q[c] = hemisphere < 0 ? -wxyz[c] : wxyz[c];
    }
    return report;
}
}
