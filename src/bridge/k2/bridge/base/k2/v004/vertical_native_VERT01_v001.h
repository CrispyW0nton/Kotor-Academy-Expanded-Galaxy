#pragma once
#include "../../protocol/kja_vertical_VERT01_v001.h"
#include <windows.h>
// Exact-retail-only; caller must have passed bridge's EXE gate. Every native operation checks the game thread and
// resolves pointers inside its own SEH.
namespace kja_vert_native {
template <class T> inline T field(uintptr_t p, unsigned o) {
    return *reinterpret_cast<const T*>(p + o);
}
inline uintptr_t server() {
    uintptr_t a = field<uintptr_t>(0xa1b4a4, 0);
    return a ? field<uintptr_t>(a, 8) : 0;
}
inline uintptr_t creature(uintptr_t s, uint32_t id) {
    return s ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x51c100)(s, id) : 0;
}
struct Actor {
    uint32_t id = 0x7f000000u, area = 0x7f000000u;
    char module[17]{};
    bool feat101 = false, feat102 = false, feat103 = false, force_user = false, alive = false, valid = false;
};
// The first word is char*, not inline text. Caller holds SEH/game-thread guard; no pointer escapes this bounded copy.
inline bool module_name(uintptr_t info, char (&out)[17]) {
    const auto chars = info ? field<uintptr_t>(info, 0x104) : 0;
    if (!chars) return false;
    for (unsigned i = 0; i <= 16; ++i) {
        char c = field<char>(chars, i);
        if (!c) {
            out[i] = 0;
            return i != 0;
        }
        if (i == 16) return false;
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
        out[i] = c;
    }
    return false;
}
inline Actor read(DWORD thread) {
    Actor a;
    if (GetCurrentThreadId() != thread) return a;
    __try {
        auto s = server();
        if (!s) return a;
        a.id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(s);
        auto p = creature(s, a.id);
        if (!p) return a;
        a.area = field<uint32_t>(p, 0x90);
        auto stats = field<uintptr_t>(p, 0x1198);
        if (!stats || a.area == 0x7f000000u) return a;
        using Has = int(__thiscall*)(uintptr_t, uint16_t);
        a.feat101 = reinterpret_cast<Has>(0x6b83f0)(stats, 101);
        a.feat102 = reinterpret_cast<Has>(0x6b83f0)(stats, 102);
        a.feat103 = reinterpret_cast<Has>(0x6b83f0)(stats, 103);
        // Same exact-retail class slots as enemy_native_ENEMY01_v002.h.
        const unsigned count = field<uint8_t>(stats, 0x8d);
        if (count <= 8)
            for (unsigned i = 0; i < count; ++i)
                a.force_user = a.force_user || kja_vert::force_user_class(field<uint8_t>(stats, 0xab + i * 0x28));
        auto hp = field<uintptr_t>(field<uintptr_t>(p, 0), 0x9c);
        a.alive = reinterpret_cast<int16_t(__thiscall*)(uintptr_t, int)>(hp)(p, 0) > 0;
        auto internal = field<uintptr_t>(s, 4), info = internal ? field<uintptr_t>(internal, 0x10004) : 0;
        a.valid = module_name(info, a.module);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        a.valid = false;
    }
    return a;
}
// Read-only diagnostic adapter. NOT a handoff hook: it deliberately does not write transforms, own actions, defer
// scripts, or claim pre-save coverage.
struct Query {
    DWORD thread;
    uint32_t actor, area;
    bool project(kja_vec3 p, float tolerance, kja_vert::Surface& out) {
        if (GetCurrentThreadId() != thread || !kja_vert::finite(p)) return false;
        __try {
            auto s = server(), c = creature(s, actor);
            if (!c || field<uint32_t>(c, 0x90) != area) return false;
            auto a = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(c);
            if (!a) return false;
            int face = -1, room_index = -1;
            using Find = uintptr_t(__thiscall*)(uintptr_t, const kja_vec3*, int*, int*);
            auto room = reinterpret_cast<Find>(0x54b1d0)(a, &p, &face, &room_index);
            if (!room || face < 0 || room_index < 0) return false;
            uintptr_t height_room = 0;
            int hint = room_index;
            using Height = float(__thiscall*)(uintptr_t, const kja_vec3*, int, uintptr_t*, int*);
            float z = reinterpret_cast<Height>(0x54b130)(a, &p, 1, &height_room, &hint);
            if (height_room != room || hint != room_index || !std::isfinite(z) || z > p.z + tolerance) return false;
            out = {{p.x, p.y, z}, room_index, face};
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool clear(kja_vec3 p) {
        if (GetCurrentThreadId() != thread || !kja_vert::finite(p)) return false;
        __try {
            auto s = server(), c = creature(s, actor);
            if (!c || field<uint32_t>(c, 0x90) != area) return false;
            auto context = field<uintptr_t>(c, 0x380);
            if (!context) return false;
            float radius = field<float>(context, 4), height = field<float>(context, 0x14);
            if (!std::isfinite(radius) || radius <= 0 || radius > 10 || !std::isfinite(height) || height <= 0 ||
                height > 30)
                return false;
            using Place = int(__thiscall*)(uintptr_t, uint32_t, const kja_vec3*);
            return reinterpret_cast<Place>(0x51cd90)(s, actor, &p) == 1;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
};
} // namespace kja_vert_native
