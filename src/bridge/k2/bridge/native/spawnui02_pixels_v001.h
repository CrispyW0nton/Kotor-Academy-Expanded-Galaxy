#pragma once
#include <vector>
#include <array>
#include <string>
#include <sstream>
#include <algorithm>
#include <cstdint>
// Bounded TPC DXT1/DXT5/RGB/RGBA and uncompressed true-color TGA decoder. CPU-only; pixels always top-origin RGBA. No
// borrowed or substituted NPC images.
namespace kja_su02_pixels {
struct Image {
    int w = 0, h = 0;
    std::vector<unsigned char> rgba;
    std::string txi;
    bool valid() const { return w > 0 && h > 0 && rgba.size() == size_t(w) * h * 4; }
};
inline unsigned u16(const unsigned char* p) {
    return p[0] | unsigned(p[1]) << 8;
}
inline uint32_t u32(const unsigned char* p) {
    return u16(p) | uint32_t(u16(p + 2)) << 16;
}
inline std::array<unsigned char, 4> rgb565(unsigned c) {
    return {static_cast<unsigned char>(((c >> 11) & 31) * 255 / 31),
            static_cast<unsigned char>(((c >> 5) & 63) * 255 / 63), static_cast<unsigned char>((c & 31) * 255 / 31),
            255};
}
inline bool decode(const std::string& s, unsigned type, Image& o) {
    o = {};
    const auto* p = reinterpret_cast<const unsigned char*>(s.data());
    size_t off = 0, base = 0, txi = 0;
    unsigned enc = 0, mips = 1;
    bool compressed = false;
    if (type == 3) {
        if (s.size() < 18 || p[1] || p[2] != 2 || (p[16] != 24 && p[16] != 32)) return false;
        o.w = int(u16(p + 12));
        o.h = int(u16(p + 14));
        enc = p[16] / 8;
        off = 18 + p[0];
        base = size_t(o.w) * o.h * enc;
    } else if (type == 3007) {
        if (s.size() < 128) return false;
        o.w = int(u16(p + 8));
        o.h = int(u16(p + 10));
        enc = p[12];
        mips = p[13];
        compressed = u32(p) != 0;
        off = 128;
        if (!mips || mips > 12 || !(enc == 1 || enc == 2 || enc == 4)) return false;
        base = compressed ? size_t((o.w + 3) / 4) * ((o.h + 3) / 4) * (enc == 2 ? 8 : 16)
                          : size_t(o.w) * o.h * (enc == 2 ? 3 : enc);
        txi = 128;
        for (unsigned l = 0; l < mips; ++l) {
            const size_t w = std::max(1, o.w >> l), h = std::max(1, o.h >> l);
            txi += compressed ? ((w + 3) / 4) * ((h + 3) / 4) * (enc == 2 ? 8 : 16) : w * h * (enc == 2 ? 3 : enc);
        }
    } else
        return false;
    if (o.w <= 0 || o.h <= 0 || o.w > 2048 || o.h > 2048 || base > s.size() || off > s.size() - base) return false;
    o.rgba.resize(size_t(o.w) * o.h * 4);
    auto* out = o.rgba.data();
    p += off;
    if (!compressed) {
        const unsigned stride = type == 3 ? enc : enc == 2 ? 3 : enc;
        for (size_t n = 0; n < size_t(o.w) * o.h; ++n) {
            auto* q = out + 4 * n;
            const auto* b = p + stride * n;
            if (stride == 1) {
                q[0] = q[1] = q[2] = b[0];
                q[3] = 255;
            } else {
                q[0] = b[type == 3 ? 2 : 0];
                q[1] = b[1];
                q[2] = b[type == 3 ? 0 : 2];
                q[3] = stride == 4 ? b[3] : 255;
            }
        }
    } else {
        if (enc != 2 && enc != 4) return false;
        const unsigned stride = enc == 2 ? 8 : 16;
        for (int by = 0; by < o.h; by += 4)
            for (int bx = 0; bx < o.w; bx += 4) {
                const auto* b = p + (size_t(by / 4) * ((o.w + 3) / 4) + bx / 4) * stride;
                const auto* c = b + (enc == 4 ? 8 : 0);
                unsigned c0 = u16(c), c1 = u16(c + 2);
                auto a = rgb565(c0), d = rgb565(c1);
                std::array<unsigned char, 4> pal[4]{a, d, {0, 0, 0, 255}, {0, 0, 0, 255}};
                for (int k = 0; k < 3; ++k) {
                    pal[2][k] = static_cast<unsigned char>((2 * a[k] + d[k]) / 3);
                    pal[3][k] = static_cast<unsigned char>((a[k] + 2 * d[k]) / 3);
                }
                if (c0 <= c1 && enc == 2) {
                    for (int k = 0; k < 3; ++k) pal[2][k] = static_cast<unsigned char>((a[k] + d[k]) / 2);
                    pal[3] = {0, 0, 0, 0};
                }
                unsigned char alpha[8]{255, 255, 255, 255, 255, 255, 255, 255};
                uint64_t abits = 0;
                if (enc == 4) {
                    alpha[0] = b[0];
                    alpha[1] = b[1];
                    if (b[0] > b[1])
                        for (unsigned k = 1; k <= 6; ++k)
                            alpha[k + 1] = static_cast<unsigned char>(((7 - k) * b[0] + k * b[1]) / 7);
                    else {
                        for (unsigned k = 1; k <= 4; ++k)
                            alpha[k + 1] = static_cast<unsigned char>(((5 - k) * b[0] + k * b[1]) / 5);
                        alpha[6] = 0;
                        alpha[7] = 255;
                    }
                    for (unsigned k = 0; k < 6; ++k) abits |= uint64_t(b[k + 2]) << (8 * k);
                }
                uint32_t cbits = u32(c + 4);
                for (unsigned k = 0; k < 16; ++k) {
                    int x = bx + int(k % 4), y = by + int(k / 4);
                    if (x >= o.w || y >= o.h) continue;
                    auto q = pal[(cbits >> (2 * k)) & 3];
                    if (enc == 4) q[3] = alpha[(abits >> (3 * k)) & 7];
                    std::copy(q.begin(), q.end(), out + (size_t(y) * o.w + x) * 4);
                }
            }
    }
    const bool flip = type == 3007 || (type == 3 && !(static_cast<unsigned char>(s[17]) & 32));
    if (flip)
        for (int y = 0; y < o.h / 2; ++y)
            for (int x = 0; x < o.w * 4; ++x)
                std::swap(out[size_t(y) * o.w * 4 + x], out[size_t(o.h - 1 - y) * o.w * 4 + x]);
    if (type == 3007 && txi < s.size()) o.txi = s.substr(txi);
    return o.valid();
}
struct Glyph {
    float u = 0, v = 0, r = 0, b = 0;
};
inline bool glyphs(const std::string& txi, std::array<Glyph, 256>& out) {
    const auto a = txi.find("upperleftcoords"), b = txi.find("lowerrightcoords");
    if (a == txi.npos || b == txi.npos) return false;
    std::istringstream upper(txi.substr(a + 15)), lower(txi.substr(b + 16));
    float z = 0;
    unsigned upperCount = 0, lowerCount = 0;
    if (!(upper >> upperCount) || !(lower >> lowerCount) || upperCount != out.size() || lowerCount != out.size())
        return false;
    for (auto& g : out) {
        if (!(upper >> g.u >> g.v >> z) || !(lower >> g.r >> g.b >> z)) return false;
        g.v = 1 - g.v;
        g.b = 1 - g.b;
        if (g.u < 0 || g.r > 1 || g.r < g.u || g.v < 0 || g.b > 1 || g.b < g.v) return false;
    }
    return true;
}
}
