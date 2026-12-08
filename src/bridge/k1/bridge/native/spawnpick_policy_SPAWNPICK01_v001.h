#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include <numeric>
namespace kja_spawnpick {
struct Entry {
    int id;
    std::string name, utc, group;
};
inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c + 32);
    return s;
}
inline bool match(const Entry& r, const std::string& text) {
    return lower(r.name + " " + r.utc + " " + r.group).find(lower(text)) != std::string::npos;
}
inline unsigned edit(const std::string& a, const std::string& b) {
    std::vector<unsigned> d(b.size() + 1);
    std::iota(d.begin(), d.end(), 0);
    for (unsigned i = 0; i < a.size(); ++i) {
        unsigned prev = d[0];
        d[0] = i + 1;
        for (unsigned j = 0; j < b.size(); ++j) {
            unsigned old = d[j + 1];
            d[j + 1] = std::min({d[j] + 1, old + 1, prev + unsigned(a[i] != b[j])});
            prev = old;
        }
    }
    return d.back();
}
struct Choice {
    int row = -1;
    std::vector<std::string> suggest;
};
inline Choice resolve(const std::vector<Entry>& rows, std::string text) {
    Choice r;
    text = lower(text);
    if (text.empty()) return r;
    bool digits = true;
    unsigned number = 0;
    for (char c : text) {
        if (c < '0' || c > '9') {
            digits = false;
            break;
        }
        if (number > 8192) return r;
        number = number * 10 + unsigned(c - '0');
    }
    if (digits) {
        for (const auto& e : rows)
            if (unsigned(e.id) == number) {
                r.row = e.id;
                break;
            }
        return r;
    }
    for (const auto& e : rows)
        if (lower(e.name) == text || lower(e.utc) == text) {
            r.row = e.id;
            return r;
        }
    for (const auto& e : rows)
        if (lower(e.name).compare(0, text.size(), text) == 0 || lower(e.utc).compare(0, text.size(), text) == 0) {
            r.row = e.id;
            if (r.suggest.size() < 6) r.suggest.push_back(e.name);
        }
    if (r.suggest.size() == 1) {
        r.suggest.clear();
        return r;
    }
    r.row = -1;
    if (!r.suggest.empty()) return r;
    std::vector<std::pair<unsigned, std::string>> scores;
    for (const auto& e : rows)
        scores.push_back({std::min(edit(text, lower(e.name)), edit(text, lower(e.utc))), e.name});
    std::sort(scores.begin(), scores.end());
    for (const auto& s : scores) {
        if (s.first > std::max(2u, unsigned(text.size() / 3)) || r.suggest.size() == 3) break;
        r.suggest.push_back(s.second);
    }
    return r;
}
struct V {
    float x = 0, y = 0, z = 0;
};
inline bool finite(V p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
inline bool within_range(V p, V eye, float range) {
    if (!finite(p) || !finite(eye) || !std::isfinite(range) || range <= 0) return false;
    const float x = p.x - eye.x, y = p.y - eye.y, z = p.z - eye.z;
    return x * x + y * y + z * z <= range * range + .0001f;
}
inline float distance(V a, V b) {
    return std::hypot(a.x - b.x, a.y - b.y);
}
inline bool forward(float w, float x, float y, float z, V& f) {
    const float n = w * w + x * x + y * y + z * z;
    if (!std::isfinite(n) || n < .9f || n > 1.1f) return false;
    f = {-2.f * (x * z + w * y) / n, -2.f * (y * z - w * x) / n, -1.f + 2.f * (x * x + y * y) / n};
    return finite(f);
}
// Ground callback validates footprint, walkmesh, obstacles and snap displacement.
template <class Ground> bool pack(V anchor, float radius, int count, Ground ground, V (&out)[7]) {
    if (!finite(anchor) || !std::isfinite(radius) || radius < .1f || radius > 10 || count < 1 || count > 7)
        return false;
    for (int i = 0; i < count; ++i) {
        bool found = false;
        for (int ring = 0; ring <= (i ? 3 : 0) && !found; ++ring)
            for (int k = 0; k < (ring ? 16 : 1); ++k) {
                const float a = float(k) * 6.28318530718f / 16.f, d = ring * (radius * 2.f + .1f);
                V candidate{anchor.x + std::cos(a) * d, anchor.y + std::sin(a) * d, anchor.z}, g{};
                if (!ground(candidate, g) || !finite(g) || std::fabs(g.z - anchor.z) > .6f ||
                    distance(candidate, g) > .8f)
                    continue;
                bool separate = true;
                for (int j = 0; j < i; ++j)
                    if (distance(g, out[j]) < radius * 2.f + .09f) separate = false;
                if (separate) {
                    out[i] = g;
                    found = true;
                    break;
                }
            }
        if (!found) return false;
    }
    return true;
}
}
