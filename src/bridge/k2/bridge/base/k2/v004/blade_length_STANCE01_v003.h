#pragma once
// Read-only loaded K2 MDL qualification. No filenames, resource loads or pointer cache. Evidence: 005124d0, 00512ee0,
// 00513620, 004dcf50, 004dea20.
#include <cstdint>
#include <cstring>
#include <cmath>
#include <algorithm>
namespace kja_stance_length {
struct V {
    double x = 0, y = 0, z = 0;
};
struct T {
    double r[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    V p{};
    double s = 1;
};
inline V add(V a, V b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V sub(V a, V b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V scale(V a, double s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline double norm(V a) {
    return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z);
}
inline V rot(const T& a, V v) {
    return {a.r[0] * v.x + a.r[1] * v.y + a.r[2] * v.z, a.r[3] * v.x + a.r[4] * v.y + a.r[5] * v.z,
            a.r[6] * v.x + a.r[7] * v.y + a.r[8] * v.z};
}
inline T compose(const T& a, const T& b) {
    T o;
    o.p = add(a.p, scale(rot(a, b.p), a.s));
    o.s = a.s * b.s;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            o.r[3 * i + j] = 0;
            for (int k = 0; k < 3; ++k) o.r[3 * i + j] += a.r[3 * i + k] * b.r[3 * k + j];
        }
    return o;
}
struct Result {
    uint32_t mm = 0, meshes = 0;
    V origin{}, axis{};
    const char* reason = "unqualified";
};
// The injected Reader must return false on unreadable spans; all addresses are x86.
template <class Reader> struct Parser {
    Reader& read;
    bool ok = true;
    uint32_t seen[256]{};
    int seen_count = 0;
    struct ScaleEntry {
        uint16_t id;
        float scale;
    };
    ScaleEntry powered[256]{}, off[256]{};
    int np = 0, no = 0;
    template <class U> U get(uint32_t a, uint32_t off = 0) {
        U v{};
        if (a < 0x10000 || a + off < a || !read(a + off, &v, sizeof(v))) ok = false;
        return v;
    }
    bool string_eq(uint32_t a, const char* name) {
        char s[33]{};
        if (!read(a, s, 32)) {
            ok = false;
            return false;
        }
        if (!memchr(s, 0, 32)) {
            ok = false;
            return false;
        }
        for (char& c : s)
            if (c >= 'A' && c <= 'Z') c += 32;
        return !strcmp(s, name);
    }
    bool visit(uint32_t a) {
        if (!a || seen_count >= 256) return ok = false;
        for (int i = 0; i < seen_count; ++i)
            if (seen[i] == a) return ok = false;
        seen[seen_count++] = a;
        return true;
    }
    // Only constant powered/off scale tracks are supported. Complex transform tracks fail closed rather than estimating a
    // full powered reach from a transient pose.
    bool controller(uint32_t node, float& value, bool animation) {
        uint32_t ptr = get<uint32_t>(node, 0x38), n = get<uint32_t>(node, 0x3c), data = get<uint32_t>(node, 0x44),
                 nd = get<uint32_t>(node, 0x48);
        if (n > 256 || nd > 65536) return ok = false;
        bool found = false;
        for (uint32_t i = 0; i < n && ok; ++i) {
            uint32_t c = ptr + 16 * i, type = get<uint32_t>(c);
            if (type != 36) {
                if (animation && (type == 8 || type == 20)) return ok = false;
                continue;
            }
            if (found) return ok = false;
            found = true;
            uint16_t rows = get<uint16_t>(c, 6), index = get<uint16_t>(c, 10);
            uint8_t cols = get<uint8_t>(c, 12);
            int16_t relative = get<int16_t>(c, 4);
            if (rows != 1 || cols != 1 || index >= nd || relative != -1) return ok = false;
            value = get<float>(data, 4 * index);
            if (!std::isfinite(value) || value < 0 || value > 8) return ok = false;
        }
        return found;
    }
    bool animation_tree(uint32_t node, ScaleEntry* entries, int& count) {
        if (!visit(node)) return false;
        float value = 1;
        bool present = controller(node, value, true);
        if (!ok) return false;
        if (present) {
            uint16_t id = get<uint16_t>(node, 2);
            bool duplicate = false;
            for (int i = 0; i < count; ++i)
                if (entries[i].id == id) {
                    if (entries[i].scale != value) return ok = false;
                    duplicate = true;
                }
            if (!duplicate) {
                if (count == 256) return ok = false;
                entries[count++] = {id, value};
            }
        }
        uint32_t arr = get<uint32_t>(node, 0x2c), n = get<uint32_t>(node, 0x30);
        if (n > 128) return ok = false;
        for (uint32_t i = 0; i < n && ok; ++i) animation_tree(get<uint32_t>(arr, 4 * i), entries, count);
        return ok;
    }
    bool animations(uint32_t model) {
        uint32_t arr = get<uint32_t>(model, 0x58), n = get<uint32_t>(model, 0x5c);
        if (n > 256) return ok = false;
        bool p = false, o = false;
        for (uint32_t i = 0; i < n && ok; ++i) {
            uint32_t a = get<uint32_t>(arr, 4 * i);
            bool is_p = string_eq(a + 8, "powered"), is_o = string_eq(a + 8, "off");
            if (!is_p && !is_o) continue;
            if ((is_p && p) || (is_o && o)) return ok = false;
            p |= is_p;
            o |= is_o;
            seen_count = 0;
            if (!animation_tree(get<uint32_t>(a, 0x28), is_p ? powered : off, is_p ? np : no)) return false;
        }
        return ok && p && o;
    }
    float lookup(ScaleEntry* entries, int count, uint16_t id, float fallback) {
        for (int i = 0; i < count; ++i)
            if (entries[i].id == id) return entries[i].scale;
        return fallback;
    }
    T transform(uint32_t node, float powered_scale) {
        T t;
        t.p = {get<float>(node, 0x10), get<float>(node, 0x14), get<float>(node, 0x18)};
        t.s = powered_scale;
        double w = get<float>(node, 0x1c), x = get<float>(node, 0x20), y = get<float>(node, 0x24),
               z = get<float>(node, 0x28), n = w * w + x * x + y * y + z * z;
        if (!std::isfinite(n) || fabs(n - 1) > .01 || !std::isfinite(norm(t.p)) || norm(t.p) > 10) {
            ok = false;
            return t;
        }
        double q = 1 / std::sqrt(n);
        w *= q;
        x *= q;
        y *= q;
        z *= q;
        t.r[0] = 1 - 2 * (y * y + z * z);
        t.r[1] = 2 * (x * y - z * w);
        t.r[2] = 2 * (x * z + y * w);
        t.r[3] = 2 * (x * y + z * w);
        t.r[4] = 1 - 2 * (x * x + z * z);
        t.r[5] = 2 * (y * z - x * w);
        t.r[6] = 2 * (x * z - y * w);
        t.r[7] = 2 * (y * z + x * w);
        t.r[8] = 1 - 2 * (x * x + y * y);
        return t;
    }
    void geometry(uint32_t node, const T& parent, double parent_off, Result& result, double& length) {
        if (!visit(node)) return;
        float base = 1;
        controller(node, base, false);
        uint16_t id = get<uint16_t>(node, 2), type = get<uint16_t>(node);
        float ps = lookup(powered, np, id, base), os = lookup(off, no, id, base);
        T t = compose(parent, transform(node, ps));
        double off_scale = parent_off * os;
        if ((type & 0x20) && t.s > 0 && off_scale == 0) {
            // Plain trimesh and native lightsaber only; deforming/skin/reference types are unsupported.
            if (type != 0x21 && type != 0x821) {
                ok = false;
                return;
            }
            int16_t n = get<int16_t>(node, 0x180);
            uint32_t vertices = get<uint32_t>(node, type == 0x821 ? 0x1a4 : 0x1a0);
            if (n < 3 || n > 4096) {
                ok = false;
                return;
            }
            double maximum = 0;
            V axis = rot(t, {0, 0, 1});
            for (int i = 0; i < n && ok; ++i) {
                V v{get<float>(vertices, 12 * i), get<float>(vertices, 12 * i + 4), get<float>(vertices, 12 * i + 8)};
                if (!std::isfinite(norm(v)) || norm(v) > 10) {
                    ok = false;
                    return;
                }
                maximum = std::max(maximum, v.z * t.s);
                if (std::hypot(v.x, v.y) * t.s > .25 || v.z * t.s < -.25) {
                    ok = false;
                    return;
                }
            }
            if (maximum <= 0 || maximum > 2) {
                ok = false;
                return;
            }
            if (result.meshes && (norm(sub(result.origin, t.p)) > .005 || norm(sub(result.axis, axis)) > .001 ||
                                  fabs(length - maximum) > .005)) {
                ok = false;
                return;
            }
            if (!result.meshes) {
                result.origin = t.p;
                result.axis = axis;
                length = maximum;
            } else
                length = std::max(length, maximum);
            ++result.meshes;
        }
        uint32_t arr = get<uint32_t>(node, 0x2c), n = get<uint32_t>(node, 0x30);
        if (n > 128) {
            ok = false;
            return;
        }
        for (uint32_t i = 0; i < n && ok; ++i) geometry(get<uint32_t>(arr, 4 * i), t, off_scale, result, length);
    }
    Result model(uint32_t address) {
        Result r;
        if (!animations(address)) {
            r.reason = "powered/off controller contract";
            return r;
        }
        seen_count = 0;
        double length = 0;
        geometry(get<uint32_t>(address, 0x28), T{}, 1, r, length);
        if (!ok || !r.meshes) {
            r.mm = 0;
            r.reason = "geometry/axis contract";
            return r;
        }
        r.mm = uint32_t(length * 1000 + .5);
        if (!r.mm || r.mm > 2000) {
            r.mm = 0;
            r.reason = "wire range";
            return r;
        }
        r.reason = "loaded powered geometry";
        return r;
    }
};
template <class Reader> Result measure(Reader& read, uint32_t model) {
    Parser<Reader> p{read};
    return p.model(model);
}
}
