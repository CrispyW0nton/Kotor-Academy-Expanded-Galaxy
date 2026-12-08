#pragma once
#include "vertical_native_VERT01_v001.h"
#include "../../protocol/kja_handoff_VERT02_v001.h"
namespace kja_handoff_native {
using kja_vert_native::field;
struct Query : kja_vert_native::Query {
    float depth = 16;
    // Native room ray/face routines; bounded downward ray, across ALL live rooms.
    // 00650E00 clips its endpoint toward the nearest hit. 005FFA40 computes the
    // actual native face-plane z; no copied WOK or base data overrides are used.
    bool project(kja_vec3 p, float tolerance, kja_vert::Surface& out) {
        if (GetCurrentThreadId() != thread || !kja_vert::finite(p)) return false;
        __try {
            auto c = kja_vert_native::creature(kja_vert_native::server(), actor);
            if (!c || field<uint32_t>(c, 0x90) != area) return false;
            auto a = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(c);
            if (!a) return false;
            const int count = field<int>(a, 0x250);
            const auto rooms = field<uintptr_t>(a, 0x254);
            if (count < 1 || count > 4096 || !rooms) return false;
            bool found = false;
            float best = -INFINITY;
            for (int i = 0; i < count; ++i) {
                auto room = rooms + uintptr_t(i) * 0x4c;
                if (!field<uintptr_t>(room, 0x3c)) continue;
                uint32_t hit[8]{};
                reinterpret_cast<void(__thiscall*)(void*, uint32_t)>(0x64e080)(hit, 0xffffffffu);
                kja_vec3 start{p.x, p.y, p.z + tolerance}, end{p.x, p.y, p.z - depth};
                using Ray = int(__thiscall*)(uintptr_t, const kja_vec3*, const kja_vec3*, void*);
                if (!reinterpret_cast<Ray>(0x5ff5e0)(room, &start, &end, hit) || int32_t(hit[3]) < 0) continue;
                using Height = float(__thiscall*)(uintptr_t, int, float, float, float);
                const float z = reinterpret_cast<Height>(0x5ffa40)(room, int(hit[3]), p.x, p.y, p.z);
                if (std::isfinite(z) && z <= p.z + tolerance && z >= p.z - depth && z > best) {
                    best = z;
                    out = {{p.x, p.y, z}, i, int(hit[3])};
                    found = true;
                }
            }
            return found;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool clear(kja_vec3 p) {
        // Stock placement is first-room based. In overlapping rooms require its selected face height to agree with our
        // below-face result; otherwise refuse rather than certify clearance against the wrong floor.
        kja_vert::Surface legacy;
        return kja_vert_native::Query::project(p, .002f, legacy) && kja_handoff::same(p, legacy.point) &&
               kja_vert_native::Query::clear(p);
    }
    bool commit(const kja_vert::Surface& s) {
        if (GetCurrentThreadId() != thread || !clear(s.point)) return false;
        __try {
            auto srv = kja_vert_native::server();
            auto c = kja_vert_native::creature(srv, actor);
            if (!c || field<uint32_t>(c, 0x90) != area ||
                reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(srv) != actor)
                return false;
            // 00543F50 ret 10h: Vec3*, notify-area, unused, suppress-dirty.
            using Set = void(__thiscall*)(uintptr_t, const kja_vec3*, int, int, int);
            reinterpret_cast<Set>(0x543f50)(c, &s.point, 1, 0, 0);
            return field<uint32_t>(c, 0x90) == area && kja_handoff::same(field<kja_vec3>(c, 0x94), s.point);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
};
}
// Native Env for the K2-valid hand-back feet policy; after the Query above.
#include "handback_native_B2HANDZ_v002.h"
