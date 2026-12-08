// Portable posed bounds and COM rotation. Quaternions are XYZW here, WXYZ in Gob.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
namespace kja_dism2 {
struct V {
    float x = 0, y = 0, z = 0;
};
inline V operator+(V a, V b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V operator-(V a, V b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V operator*(V a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline float dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline bool finite(V p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
struct Q {
    float x = 0, y = 0, z = 0, w = 1;
};
inline bool unit(Q q) {
    float n = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    return std::isfinite(n) && std::abs(n - 1) < 1e-4f;
}
inline Q normalized(Q q) {
    float n = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x / n, q.y / n, q.z / n, q.w / n};
}
inline float quaternion_error(Q a, Q b) {
    if (!unit(a) || !unit(b)) return 1e30f;
    return std::max(std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)),
                    std::max(std::abs(a.z - b.z), std::abs(a.w - b.w)));
}
inline V rotate(Q q, V v) {
    auto t = cross({q.x, q.y, q.z}, v) * 2;
    return v + t * q.w + cross({q.x, q.y, q.z}, t);
}
inline Q slerp(Q a, Q b, float t) {
    float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (d < 0) {
        b = {-b.x, -b.y, -b.z, -b.w};
        d = -d;
    }
    d = std::clamp(d, -1.f, 1.f);
    float x = 1 - t, y = t;
    if (d < .9995f) {
        float angle = std::acos(d), s = std::sin(angle);
        x = std::sin((1 - t) * angle) / s;
        y = std::sin(t * angle) / s;
    }
    return normalized({a.x * x + b.x * y, a.y * x + b.y * y, a.z * x + b.z * y, a.w * x + b.w * y});
}
inline bool node_name_ok(const std::string& n) {
    if (n.empty() || n.size() > 64) return false;
    for (unsigned char c : n)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-')) return false;
    return true;
}
struct Box {
    std::string node;
    V lo, hi;
    float mass = 1;
    V centroid;
};
struct Influence {
    std::string node;
    float weight = 0;
    V local;
};
struct SurfaceSample {
    float mass = 0;
    std::vector<Influence> influences;
};
inline std::vector<V> corners(const Box& b) {
    std::vector<V> p;
    for (int i = 0; i < 8; ++i)
        p.push_back({i & 1 ? b.hi.x : b.lo.x, i & 2 ? b.hi.y : b.lo.y, i & 4 ? b.hi.z : b.lo.z});
    return p;
}
inline float posed_bottom(const std::vector<V>& points, V com, Q q) {
    float z = 1e30f;
    for (auto p : points) z = std::min(z, rotate(q, p - com).z);
    return z;
}
// Jacobi diagonalization of the posed corner covariance. Largest principal extent -> X, middle -> Y, smallest -> Z
// (largest rectangular support face).
inline Q rest_orientation(const std::vector<V>& p, V com) {
    double a[3][3]{}, v[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    for (auto x : p) {
        double t[3] = {x.x - com.x, x.y - com.y, x.z - com.z};
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) a[i][j] += t[i] * t[j];
    }
    for (int k = 0; k < 24; ++k) {
        int i = 0, j = 1;
        if (std::abs(a[0][2]) > std::abs(a[i][j])) {
            i = 0;
            j = 2;
        }
        if (std::abs(a[1][2]) > std::abs(a[i][j])) {
            i = 1;
            j = 2;
        }
        if (std::abs(a[i][j]) < 1e-12) break;
        double t = .5 * std::atan2(2 * a[i][j], a[j][j] - a[i][i]), c = std::cos(t), s = std::sin(t);
        for (int n = 0; n < 3; ++n) {
            double x = a[n][i], y = a[n][j];
            a[n][i] = c * x - s * y;
            a[n][j] = s * x + c * y;
        }
        for (int n = 0; n < 3; ++n) {
            double x = a[i][n], y = a[j][n];
            a[i][n] = c * x - s * y;
            a[j][n] = s * x + c * y;
            double u = v[n][i], w = v[n][j];
            v[n][i] = c * u - s * w;
            v[n][j] = s * u + c * w;
        }
    }
    int idx[3] = {0, 1, 2};
    std::sort(idx, idx + 3, [&](int i, int j) { return a[i][i] > a[j][j]; });
    V x{float(v[0][idx[0]]), float(v[1][idx[0]]), float(v[2][idx[0]])},
        y{float(v[0][idx[1]]), float(v[1][idx[1]]), float(v[2][idx[1]])};
    // Deterministic signs avoid arbitrary half-turns for unchanged geometry.
    auto sign = [](V u) {
        float m = std::abs(u.x) >= std::abs(u.y) ? u.x : u.y;
        if (std::abs(u.z) > std::abs(m)) m = u.z;
        return m < 0 ? -1.f : 1.f;
    };
    x = x * sign(x);
    y = y * sign(y);
    V z = cross(x, y);
    float m[3][3] = {{x.x, x.y, x.z}, {y.x, y.y, y.z}, {z.x, z.y, z.z}};
    Q q;
    float trace = m[0][0] + m[1][1] + m[2][2];
    if (trace > 0) {
        float s = std::sqrt(trace + 1) * 2;
        q = {(m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, s * .25f};
    } else {
        int i = 0;
        if (m[1][1] > m[i][i]) i = 1;
        if (m[2][2] > m[i][i]) i = 2;
        int j = (i + 1) % 3, k = (i + 2) % 3;
        float s = std::sqrt(1 + m[i][i] - m[j][j] - m[k][k]) * 2, t[4]{};
        t[i] = s * .25f;
        t[j] = (m[j][i] + m[i][j]) / s;
        t[k] = (m[k][i] + m[i][k]) / s;
        t[3] = (m[k][j] - m[j][k]) / s;
        q = {t[0], t[1], t[2], t[3]};
    }
    return normalized(q);
}
struct RefusalBudget {
    uint32_t session = 0, count = 0;
    bool take(uint32_t s) {
        if (s != session) {
            session = s;
            count = 0;
        }
        if (count >= 32) return false;
        ++count;
        return true;
    }
};
}
