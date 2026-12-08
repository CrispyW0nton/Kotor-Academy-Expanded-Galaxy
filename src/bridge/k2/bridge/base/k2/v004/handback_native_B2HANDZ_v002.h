#pragma once
// The native K2 Env for kja_b2z (handback_z_B2HANDZ_v002.h). 2.0-only. Supersedes
// handback_native_B2HANDZ_v001.h.
//  Exact-retail only (the bridge's EXE gate); game thread only; every call resolves the creature by id inside its own SEH and
//  keeps no pointer. Only routines already used by shipped, live-run code are called:
//    face:     kja_handoff_native::Query::project (VERT02: room ray 0x005FF5E0 + face height 0x005FFA40 over ALL live rooms)
//    nearby:   CSWSArea::FindNearbyValidPosition 0x0054BDC0 (area,&hint,radius,creature+0x380,1,&out)  (INT04 retreat, ENEMY01)
//    clear:    kja_vert_native::Query::clear (0x0051CD90 creature placement test, VERT01/02)
//    commit:   CSWSObject::SetPosition 0x00543F50 (creature,&pos,1,1,0) as INT04 retreat, then the local client/Gob mirror
//              (bridge handoff_visible) only when the creature is the controlled player.
//    player:   server player id 0x0051C8F0 (VERT02 read) + the creature's area id (+0x90).
#include "handoff_native_VERT02_v001.h"
#include "handback_z_B2HANDZ_v002.h"

namespace kja_b2z_native {
using kja_vert_native::field;
inline uint32_t player_id(DWORD thread) {
    if (GetCurrentThreadId() != thread) return 0x7f000000u;
    __try {
        auto s = kja_vert_native::server();
        return s ? reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(s) : 0x7f000000u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0x7f000000u;
    }
}
// The controlled player's id, area and current K2 feet (+0x94). False off the game thread or with no valid creature.
inline bool player(DWORD thread, uint32_t& id, uint32_t& area, kja_vec3& feet) {
    if (GetCurrentThreadId() != thread) return false;
    __try {
        const auto s = kja_vert_native::server();
        if (!s) return false;
        id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(s);
        if (id == 0x7f000000u) return false;
        const auto c = kja_vert_native::creature(s, id);
        if (!c) return false;
        area = field<uint32_t>(c, 0x90);
        feet = field<kja_vec3>(c, 0x94);
        return kja_vert::finite(feet);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct Env {
    DWORD thread = 0;
    uint32_t actor = 0x7f000000u, area = 0x7f000000u;
    void (*visible)(kja_vec3) = nullptr;
    uintptr_t creature() const {
        auto c = kja_vert_native::creature(kja_vert_native::server(), actor);
        return c && field<uint32_t>(c, 0x90) == area ? c : 0;
    }
    bool face(kja_vec3 p, float up, float down, kja_vec3& out) {
        kja_handoff_native::Query q;
        q.thread = thread;
        q.actor = actor;
        q.area = area;
        q.depth = down;
        kja_vert::Surface s;
        if (!q.project(p, up, s) || !kja_vert::finite(s.point) || s.room < 0 || s.face < 0) return false;
        out = s.point;
        return true;
    }
    bool nearby(kja_vec3 hint, float radius, kja_vec3& out) {
        if (GetCurrentThreadId() != thread || !kja_vert::finite(hint) || !(radius > 0)) return false;
        __try {
            const auto c = creature();
            if (!c) return false;
            const auto a = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(c);
            if (!a) return false;
            const uintptr_t pathfind = field<uintptr_t>(c, 0x380);
            if (!pathfind) return false;
            float h[3] = {hint.x, hint.y, hint.z}, got[3] = {NAN, NAN, NAN};
            using Find = int(__thiscall*)(uintptr_t, float*, float, uintptr_t, int, float*);
            if (!reinterpret_cast<Find>(0x54bdc0)(a, h, radius, pathfind, 1, got)) return false;
            out = {got[0], got[1], got[2]};
            return kja_vert::finite(out);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool clear(kja_vec3 p) {
        kja_vert_native::Query q{thread, actor, area};
        return q.clear(p);
    }
    bool position(kja_vec3& out) {
        if (GetCurrentThreadId() != thread) return false;
        __try {
            const auto c = creature();
            if (!c) return false;
            out = field<kja_vec3>(c, 0x94);
            return kja_vert::finite(out);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool commit(kja_vec3 p) {
        if (GetCurrentThreadId() != thread || !kja_vert::finite(p)) return false;
        bool ok = false;
        __try {
            const auto c = creature();
            if (!c) return false;
            using Set = void(__thiscall*)(uintptr_t, float*, int, int, int);
            float v[3] = {p.x, p.y, p.z};
            reinterpret_cast<Set>(0x543f50)(c, v, 1, 1, 0);
            ok = field<uint32_t>(c, 0x90) == area && kja_handoff::same(field<kja_vec3>(c, 0x94), p);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
        if (ok && visible && player_id(thread) == actor) visible(p);
        return ok;
    }
};
} // namespace kja_b2z_native
