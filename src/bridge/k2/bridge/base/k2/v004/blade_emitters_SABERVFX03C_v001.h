#pragma once
// Read-only extension of STANCE01. Each independent live MDL lightsaber axis is retained, instead of negating a hand
// axis or relaxing STANCE01's contract.
#include "blade_length_STANCE01_v003.h"
namespace kja_saber_emitters {
using namespace kja_stance_length;
struct Blade {
    T model{};
    double length = 0;
    uint16_t node_id = 0;
    char name[33]{};
    unsigned meshes = 0;
};
struct Pair {
    Blade blade[2]{};
    unsigned count = 0;
    bool valid = false;
};
template <class Reader> struct Parser : kja_stance_length::Parser<Reader> {
    using Base = kja_stance_length::Parser<Reader>;
    using Base::ok;
    using Base::read;
    using Base::visit;
    template <class U> U get(uint32_t a, uint32_t off = 0) { return Base::template get<U>(a, off); }
    Parser(Reader& reader) : Base{reader} {}
    void geometry(uint32_t node, const T& parent, double parent_off, uint32_t names, uint32_t name_count, Pair& out) {
        if (!visit(node)) return;
        float base = 1;
        this->controller(node, base, false);
        const uint16_t id = get<uint16_t>(node, 2), type = get<uint16_t>(node);
        const float ps = this->lookup(this->powered, this->np, id, base),
                    os = this->lookup(this->off, this->no, id, base);
        const T t = compose(parent, this->transform(node, ps));
        const double off_scale = parent_off * os;
        // 0x821 is the engine's native lightsaber mesh. Ordinary hilt/glow meshes are deliberately excluded; all groups must
        // have a powered/off witness.
        if (type == 0x821 && t.s > 0 && off_scale == 0 && ok) {
            const int n = get<int16_t>(node, 0x180);
            const uint32_t vertices = get<uint32_t>(node, 0x1a4);
            if (n < 3 || n > 4096) {
                ok = false;
                return;
            }
            double length = 0;
            for (int i = 0; i < n && ok; ++i) {
                const V v{get<float>(vertices, 12 * i), get<float>(vertices, 12 * i + 4),
                          get<float>(vertices, 12 * i + 8)};
                if (!std::isfinite(norm(v)) || norm(v) > 10 || std::hypot(v.x, v.y) * t.s > .25 || v.z * t.s < -.25) {
                    ok = false;
                    return;
                }
                length = std::max(length, v.z * t.s);
            }
            if (!ok || length <= 0 || length > 2) {
                ok = false;
                return;
            }
            const V axis = rot(t, {0, 0, 1});
            unsigned group = out.count;
            for (unsigned i = 0; i < out.count; ++i)
                if (norm(sub(out.blade[i].model.p, t.p)) <= .005 &&
                    norm(sub(rot(out.blade[i].model, {0, 0, 1}), axis)) <= .001) {
                    group = i;
                    break;
                }
            if (group == out.count) {
                if (out.count >= 2) {
                    ok = false;
                    return;
                }
                auto& b = out.blade[out.count++];
                b.model = t;
                b.model.s = 1;
                b.length = length;
                b.node_id = id;
                const uint16_t ni = get<uint16_t>(node, 4);
                if (ni >= name_count) {
                    ok = false;
                    return;
                }
                const uint32_t name = get<uint32_t>(names, 4 * ni);
                if (!read(name, b.name, 32) || !memchr(b.name, 0, 32)) {
                    ok = false;
                    return;
                }
            } else if (std::fabs(out.blade[group].length - length) > .005) {
                ok = false;
                return;
            }
            ++out.blade[group].meshes;
        }
        const uint32_t arr = get<uint32_t>(node, 0x2c), n = get<uint32_t>(node, 0x30);
        if (n > 128) {
            ok = false;
            return;
        }
        for (uint32_t i = 0; i < n && ok; ++i)
            geometry(get<uint32_t>(arr, 4 * i), t, off_scale, names, name_count, out);
    }
    Pair model(uint32_t address) {
        Pair out{};
        if (!this->animations(address)) return out;
        const uint32_t names = get<uint32_t>(address, 0xb8), n = get<uint32_t>(address, 0xbc);
        if (!n || n > 1024 || !names) return out;
        this->seen_count = 0;
        geometry(get<uint32_t>(address, 0x28), T{}, 1, names, n, out);
        out.valid = ok && out.count > 0;
        return out;
    }
};
template <class Reader> Pair measure(Reader& reader, uint32_t model) {
    Parser<Reader> p(reader);
    return p.model(model);
}
}
