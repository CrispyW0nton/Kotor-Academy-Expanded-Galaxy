#pragma once
#include <cstdint>
#include <cstdio>
#include <cmath>
// Original contact-selection policy. No damage, animation or input authority.
namespace kja_vibro13r {
enum Type : unsigned { Parry, Block, Heavy, Glance, Grind, Types };
enum Material : unsigned { Unknown, Metal, Vibro, Saber };
enum Pair : unsigned { MM, VM, VV, VS, MS, Pairs, Unsupported = 255 };
struct Weapon {
    Material material = Unknown;
    unsigned size = 1;
};
inline Weapon weapon(unsigned base, unsigned cls) {
    if (cls >= 1 && cls <= 3) return {Saber, cls == 2 ? 2u : cls == 3 ? 0u : 1u};
    if (cls != 4 && cls != 5) return {};
    // Exact vanilla rows verified against the player's installed baseitems.2da. Unknown appended rows fail back to 13q;
    // do not infer material from saber colour.
    switch (base) {
        case 5: return {Vibro, 0};
        case 3: return {Vibro, 1};
        case 7: return {Vibro, 2};
        case 4: return {Metal, 0};
        case 2:
        case 80: return {Metal, 1};
        case 0:
        case 6:
        case 79:
        case 93: return {Metal, 2};
        default: return {};
    }
}
inline Pair pair(Material a, Material b) {
    if (a == Unknown || b == Unknown || (a == Saber && b == Saber)) return Unsupported;
    if (a == Vibro && b == Vibro) return VV;
    if (a == Vibro || b == Vibro) return a == Saber || b == Saber ? VS : VM;
    if (a == Saber || b == Saber) return MS;
    return MM;
}
inline const char* type_name(unsigned t) {
    static const char* n[] = {"parry", "block", "heavy", "glance", "grind"};
    return t < Types ? n[t] : "invalid";
}
inline const char* pair_name(unsigned p) {
    static const char* n[] = {"metal_metal", "vibro_metal", "vibro_vibro", "vibro_saber", "metal_saber"};
    return p < Pairs ? n[p] : "unsupported";
}
inline void filename(char (&out)[17], unsigned p, unsigned size, unsigned t, unsigned v) {
    static const char pc[] = "mxvst", sc[] = "lmh", tc[] = "pbhgr";
    if (p >= Pairs || size > 2 || t >= Types || v >= 8) {
        out[0] = 0;
        return;
    }
    std::snprintf(out, sizeof out, "kv13%c%c%c%u", pc[p], sc[size], tc[t], v + 1);
}
struct Selector {
    uint32_t seed = 0x13a7b931u;
    unsigned last[Pairs][3][Types]{};
    Selector() { reset(); }
    void reset() {
        for (auto& p : last)
            for (auto& s : p)
                for (auto& t : s) t = 8;
    }
    uint32_t random() {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return seed;
    }
    unsigned choose(unsigned p, unsigned s, unsigned t) {
        unsigned& previous = last[p][s][t];
        unsigned n = random() % (previous < 8 ? 7u : 8u);
        if (previous < 8 && n >= previous) ++n;
        previous = n;
        return n;
    }
};
struct Stamp {
    uint32_t a = 0, b = 0, token = 0, epoch = 0;
    uint64_t ms = 0;
    float x = 0, y = 0, z = 0;
    unsigned type = 0;
};
struct Contacts {
    Stamp seen[32]{};
    unsigned next = 0;
    void clear() {
        for (auto& s : seen) s = {};
        next = 0;
    }
    bool duplicate(Stamp n) const {
        for (const auto& s : seen) {
            if (!s.ms || s.epoch != n.epoch || s.a != n.a || s.b != n.b || n.ms < s.ms) continue;
            if (n.token && s.token && n.token == s.token) return true;
            const auto age = n.ms - s.ms;
            const float dx = n.x - s.x, dy = n.y - s.y, dz = n.z - s.z;
            if ((!n.token || !s.token) && age < 60 && dx * dx + dy * dy + dz * dz < .0225f) return true;
            if (n.type == Grind && s.type == Grind && age < 160) return true;
        }
        return false;
    }
    void commit(Stamp n) { seen[next++ % 32] = n; }
};
constexpr uint32_t tag = 0x56335200u;
inline bool tagged(uint32_t n) {
    return (n & 0xffffff00u) == tag;
}
}
