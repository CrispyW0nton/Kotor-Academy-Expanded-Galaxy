#pragma once
//   + the rocket burst reaches them too (blastVictims below).
//   ray passes within 20 deg of its origin + 0.8 m (INT03 lift_m, a human chest), range 18 m, nearest wins.
// Blaster hits land on its Head_g at
//   z 111.9-112.8 (MESHCOLL01), INPUT02 aim_hostile picked 0x106 40 times, but TARGET02 never selected it; of 5 tracking
//   rockets 3 had no target and 2 locked merc 0x37. Aiming at the cab (about 3 m above the origin) leaves the 20 deg cone
//   from about 8 m in, so the walker never wins.
// Fix: a creature whose appearance row is listed ([trackrocket243] tall_rows=row:height_m,...; default 22402:3.6) is
//   also tested at 25/50/75/100 % of that height. Ranking (distance), range, hostility, HP and line of sight unchanged.
#include <windows.h>
#include <cstdint>
#include <cwchar>
#include <cmath>

namespace kja_tall57 {
inline int rows[8]{22402};
inline float heights[8]{3.6f};
inline int count = 1;
inline bool blastOn = true; // [trackrocket243] tall_blast=1

inline void configure(const wchar_t* ini) {
    wchar_t b[256]{};
    GetPrivateProfileStringW(L"trackrocket243", L"tall_rows", L"22402:3.6", b, 256, ini);
    int n = 0;
    const wchar_t* p = b;
    while (*p && n < 8) {
        wchar_t* e = nullptr;
        const long r = wcstol(p, &e, 10);
        if (e == p) break;
        p = e;
        float h = 3.f;
        if (*p == L':') {
            ++p;
            h = float(wcstod(p, &e));
            if (e == p) break;
            p = e;
        }
        if (r > 0 && r < 65535 && h > .5f && h < 20.f) {
            rows[n] = int(r);
            heights[n] = h;
            ++n;
        }
        while (*p == L',' || *p == L' ') ++p;
    }
    count = n;
    blastOn = GetPrivateProfileIntW(L"trackrocket243", L"tall_blast", 1, ini) != 0;
}

// Height of a listed tall body (server creature; appearance row at +0x1184 as DROIDMELEE01), else 0.
inline float height(uintptr_t creature) {
    if (!creature || !count) return 0.f;
    int row = -1;
    __try {
        row = int(*reinterpret_cast<const uint16_t*>(creature + 0x1184));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0.f;
    }
    for (int i = 0; i < count; ++i)
        if (rows[i] == row) return heights[i];
    return 0.f;
}
// The rocket burst reaches a tall body up its height. The walker's JA body is a humanoid-size proxy at its feet, so a
// rocket bursting on the cab (about 3 m up) or passing through it to the wall behind is outside 128 u and the walker
// takes nothing. Host side (no peer rebuild): trackrocket243::applyBlast asks here for listed tall hostiles whose
// column feet..feet+height lies within the same radius of the impact; the bridge then settles them exactly like a peer
// victim (same minorFragDamage by horizontal fraction, same calokit01 Rocket impact, de-duplicated by id). JA -> K2: JA
// units = K2 metres * shared->units_per_metre on all three axes (CONSOLE01 "where"). No line-of-sight test (the burst
// is on or beside the body); hostile + enemy + HP > 0 as TARGET02; candidates within 40 m of the player.
inline unsigned blastVictims(float jx, float jy, float jz, float radiusUnits, uint32_t* ids, float* fractions,
                             unsigned cap) {
    if (!blastOn || !count || !shared || !ids || !fractions) return 0;
    const float scale = shared->units_per_metre;
    if (!std::isfinite(scale) || scale < 10.f || scale > 1000.f || !std::isfinite(jx + jy + jz) || !(radiusUnits > 0.f))
        return 0;
    const float p[3]{jx / scale, jy / scale, jz / scale}, r = radiusUnits / scale;
    kja_int03::Native n;
    if (!kja_int03::native(n)) return 0;
    static kja_int03::List L;
    kja_int03::gather(n, 40.f, L);
    unsigned k = 0;
    for (int i = 0; i < L.n && k < cap; ++i) {
        const auto& c = L.c[i];
        if (c.kind != kja_int03::Kind::creature || !c.hostile) continue;
        const auto creature = kja_cb_native::creature(n.srv, c.id);
        const float h = height(creature);
        if (h <= 0.f || kja_cb_native::hp(creature) <= 0 || !kja_cb_native::is_enemy(n.srv, c.id, n.pid)) continue;
        const float dx = p[0] - c.pos[0], dy = p[1] - c.pos[1];
        const float dz = p[2] < c.pos[2] ? p[2] - c.pos[2] : p[2] > c.pos[2] + h ? p[2] - c.pos[2] - h : 0.f;
        if (dx * dx + dy * dy + dz * dz > r * r) continue;
        ids[k] = c.id;
        fractions[k++] = std::hypot(dx, dy) / r;
    }
    return k;
}
} // namespace kja_tall57
