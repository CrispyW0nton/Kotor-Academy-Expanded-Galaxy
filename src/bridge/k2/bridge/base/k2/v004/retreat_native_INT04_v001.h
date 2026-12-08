// INT04: the native half of the K2-side retreat (interact_lease_core_INT04_v001.h). While K2 still owns the body (DL13
// resume_wait or the lease release) and JA reports its hull NOT clear at K2's spot (miss 0x10) for retreat_ms, one
// candidate point per settle period is checked on the K2 walkmesh and committed.
//   CSWSArea::FindNearbyValidPosition 0x0054BDC0 (area, &hint, radius, pathfind = creature+0x380, 1, &out), ret 0x14
//   CSWSObject::SetPosition 0x00543F50 (creature, &pos, 1, 1, 0), ret 0x10
//   then the bridge's handoff_visible mirrors the same point to the client object and Gob (VERT02 convention).
// A point is accepted only if the walkmesh answer stays within 12 cm of the candidate, within max_dz of the start
// height, and moves the body by >= 8 cm (kja_int04::retreat_accept). Game thread only, SEH guarded, no pointer kept.
#pragma once
#include "interact_lease_core_INT04_v001.h"
#include <windows.h>
#include <cstdint>

namespace kja_int04_retreat {
struct Api {
    using Id = uint32_t(__thiscall*)(uintptr_t);
    using Creature = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
    using Area = uintptr_t(__thiscall*)(uintptr_t);
    using Find = int(__thiscall*)(uintptr_t, float*, float, uintptr_t, int, float*);
    using SetPosition = void(__thiscall*)(uintptr_t, float*, int, int, int);
    uintptr_t app_global = 0xa1b4a4;                                    // CAppManager*: +8 server app
    Id player_id = reinterpret_cast<Id>(0x51c8f0);                      // CServerExoApp: controlled player id
    Creature creature = reinterpret_cast<Creature>(0x51c100);           // CServerExoApp::GetCreatureByGameObjectID
    Area area = reinterpret_cast<Area>(0x5453c0);                       // CSWSObject::GetArea
    Find find = reinterpret_cast<Find>(0x54bdc0);                       // CSWSArea::FindNearbyValidPosition
    SetPosition set_position = reinterpret_cast<SetPosition>(0x543f50); // CSWSObject::SetPosition
    void (*visible)(const float*) = nullptr;                            // bridge: handoff_visible (client + Gob mirror)
};
inline Api api;
inline float radius = .5f; // walkmesh search radius around each candidate
inline unsigned faults = 0, queried = 0, rejected = 0, committed = 0;
inline bool try_point(const float* want, const float* origin, float max_dz, float* out) {
    __try {
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(api.app_global);
        const uintptr_t srv = app ? *reinterpret_cast<uintptr_t*>(app + 8) : 0;
        if (!srv) return false;
        const uintptr_t c = api.creature(srv, api.player_id(srv));
        if (!c) return false;
        const uintptr_t a = api.area(c);
        if (!a) return false;
        const uintptr_t pathfind = *reinterpret_cast<uintptr_t*>(c + 0x380);
        float hint[3] = {want[0], want[1], want[2]}, got[3]{NAN, NAN, NAN};
        ++queried;
        if (!api.find(a, hint, radius, pathfind, 1, got) || !kja_int04::retreat_accept(want, got, origin, max_dz)) {
            ++rejected;
            return false;
        }
        api.set_position(c, got, 1, 1, 0);
        ++committed;
        for (int i = 0; i < 3; ++i) out[i] = got[i];
        if (api.visible) api.visible(got);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++faults;
        return false;
    }
}
}
