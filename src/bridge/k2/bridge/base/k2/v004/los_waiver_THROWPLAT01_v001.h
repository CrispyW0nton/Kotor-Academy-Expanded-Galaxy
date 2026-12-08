#pragma once
// Included by bridge_v004.cpp after log/KJA_THROW_LOG and the CB01 headers, before throw_native_THROWNATIVE_v001.h
// (draft: research/force_platform_wf_v001/throwplatform/los_waiver_THROWPLAT01_v001.h). Game thread only, SEH-guarded,
// no pointer retained. Native chain.
//   0x00565310 AddCastSpellActions final=1 (both THROWNATIVE routes; round case 9 in 0x006D9500 re-enters with 1) puts
//   0x11 CheckMoveToObjectRadius (0x005BC1D0), 0x13 face and the 0x0f cast at the queue front. 0x11 calls
//   IsWithinInteractionRange 0x00585CC0 (thiscall, 4 args, ret 0x10); its only line-of-sight test is the call at
//   0x00585E77 (E8 E4 5C FA FF) to CSWSArea::TraceLineOfSight 0x0052BB60 (thiscall ECX=area; from=caster+0x94 z+1.5.
//   to=target z+1.5, hit*, blocker_id*, ignore caster, ignore target, flag, 0; ret 0x20). Static placeables/doors
//   (area +0x48 count, +0x4C world AABBs 0x18 each, +0x50 ids; 0x0052D130) are swept as a cylinder over the eye z band
//   (0x005EA8F0), then room LOS meshes. A blocked 0x11 re-queues itself behind a wait and a move-to-point (0x005644B0)
//   that the JA transform never lets finish: the cast never starts and nothing is logged.
//   The plcaa test-kit stations are Static=1 placeables whose PWKs are closed NON_WALK boxes; JA lets the player stand
//   on them, K2 sees the player inside one (inferred cause; the probe log names the blocker live).
// Fix: retarget that single call. When the native trace reports a static PLACEABLE (type 9) that the JA-driven caster
// (or the target) stands on, re-trace with that placeable in an ignore slot (creatures are never static objects, so the
// caster/target ignore slots are free). Only for a bridge-armed Live cast (caster, target, deadline). Doors, room walls
// and every other placeable keep K2's refusal.
#include <windows.h>
#include <cstdint>
#include <cstring>
#ifndef KJA_LOS_LOG
#define KJA_LOS_LOG(...) ((void)0)
#endif
namespace kja_los {
using kja_cb_native::field;
constexpr uint32_t none = 0x7f000000u;
constexpr uintptr_t site = 0x585e77;
constexpr uint8_t expected[5] = {0xe8, 0xe4, 0x5c, 0xfa, 0xff}; // call 0x0052BB60
using Trace = uint32_t(__thiscall*)(uintptr_t, const float*, const float*, float*, uint32_t*, uint32_t, uint32_t,
                                    uint32_t, uint32_t);
inline const Trace trace = reinterpret_cast<Trace>(0x52bb60);
inline bool enabled = false, live = false, feet_ok = false;
inline DWORD thread = 0;
inline kja_vec3 caster_feet{}; // JA feet (K2 m) each KjaFrame; the server z is walkmesh-snapped under a placeable
struct Arm {
    uint32_t caster = none, target = none;
    uint64_t until = 0;
};
inline Arm armed;
// The bridge sets this to the JA-published feet of owned NPCs (kja_enemy slot feet); out unchanged and false for
// everyone else.
inline bool (*npc_feet)(uint32_t id, kja_vec3& out) = nullptr;
inline uint32_t waived = 0, kept = 0;
inline uint64_t last_log = 0, last_tick = 0;
inline void arm(uint32_t caster, uint32_t target, uint32_t ms) {
    armed = {caster, target, GetTickCount64() + ms};
}
inline void disarm() {
    armed = {};
}
// Per KjaFrame: a pause stretches the deadline (K2 AI is frozen too); leaving Live drops the arm.
inline void frame(bool on, bool paused, bool fresh, const kja_vec3& feet) {
    const uint64_t t = GetTickCount64();
    if (paused && armed.until && last_tick) armed.until += t - last_tick;
    last_tick = t;
    live = on;
    feet_ok = fresh;
    if (fresh) caster_feet = feet;
    if (!on) disarm();
}
inline bool aabb(uintptr_t area, uint32_t id, float mn[3], float mx[3]) {
    const int n = *reinterpret_cast<const int*>(area + 0x48);
    const auto b = *reinterpret_cast<const float* const*>(area + 0x4c);
    const auto ids = *reinterpret_cast<const uint32_t* const*>(area + 0x50);
    if (n <= 0 || n > 4096 || !b || !ids) return false;
    for (int i = 0; i < n; ++i)
        if (ids[i] == id) {
            for (int k = 0; k < 3; ++k) {
                mn[k] = b[i * 6 + k];
                mx[k] = b[i * 6 + 3 + k];
            }
            return true;
        }
    return false;
}
// Standing on (or above) it: feet XY inside the AABB footprint +0.45 m (JA player half-width 15 u) and clear of its
// base (a floor player in a gap between a station's boxes stays inside the AABB but at its base z).
inline bool on_top(uintptr_t area, uint32_t id, const kja_vec3& f) {
    float mn[3], mx[3];
    if (!aabb(area, id, mn, mx)) return false;
    return f.x >= mn[0] - .45f && f.x <= mx[0] + .45f && f.y >= mn[1] - .45f && f.y <= mx[1] + .45f &&
           f.z >= mn[2] + .2f;
}
inline bool placeable(uint32_t id) { // object type byte +8 == 9, as DispatchDoorOrPlaceableCollisionTest 0x00552D90
    const uintptr_t s = kja_cb_native::server();
    const uintptr_t o = s ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x51c0a0)(s, id) : 0;
    return o && *reinterpret_cast<const uint8_t*>(o + 8) == 9;
}
// Blocked trace -> retry ignoring the placeable under the caster's JA feet or the target's feet (at most two).
inline uint32_t waive(uintptr_t area, const float* from, const float* to, float* hit, uint32_t* blocker,
                      uint32_t caster, uint32_t target, uint32_t p8, uint32_t p9) {
    const uintptr_t s = kja_cb_native::server();
    const uintptr_t tc = s ? kja_cb_native::creature(s, target) : 0;
    if (!tc) return 0;
    kja_vec3 tf = field<kja_vec3>(tc, 0x94);
    if (npc_feet) npc_feet(target, tf); // owned NPC: JA feet
    uint32_t ign[2] = {caster, target};
    for (int pass = 0; pass < 2; ++pass) {
        const uint32_t b = *blocker;
        if (b == none || !placeable(b) || !((feet_ok && on_top(area, b, caster_feet)) || on_top(area, b, tf))) break;
        ign[pass] = b;
        *blocker = none;
        if (trace(area, from, to, hit, blocker, ign[0], ign[1], p8, p9)) {
            ++waived;
            return 1;
        }
    }
    ++kept;
    return 0;
}
inline bool armed_for(uint32_t caster, uint32_t target) {
    return enabled && live && GetCurrentThreadId() == thread && caster == armed.caster && target == armed.target &&
           GetTickCount64() <= armed.until;
}
// __fastcall = the thiscall shape: ECX=area, EDX unused, callee pops 8 dwords (ret 0x20) like 0x0052BB60. Integration:
// the caller's blocker value is restored whenever the trace wrote none, so an unarmed or room-blocked call stays
// byte-for-byte what 0x00585CC0 saw before.
inline uint32_t __fastcall thunk(uintptr_t area, uintptr_t, const float* from, const float* to, float* hit,
                                 uint32_t* blocker, uint32_t caster, uint32_t target, uint32_t p8, uint32_t p9) {
    const uint32_t saved = blocker ? *blocker : none;
    if (blocker) *blocker = none; // only a static-object block writes it (0x0052D130); a room block leaves it untouched
    const uint32_t r = trace(area, from, to, hit, blocker, caster, target, p8, p9);
    const uint32_t first = blocker ? *blocker : none;
    if (r || first == none || !armed_for(caster, target)) {
        if (blocker && first == none) *blocker = saved;
        return r;
    }
    uint32_t w = 0;
    __try {
        w = waive(area, from, to, hit, blocker, caster, target, p8, p9);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        enabled = false;
        w = 0;
    }
    const uint64_t t = GetTickCount64();
    if (t - last_log >= 500) {
        last_log = t;
        KJA_LOS_LOG("THROWPLAT01 K2 line of sight %s caster=%08x target=%08x blocker=%08x waived=%u kept=%u",
                    w ? "waived (placeable under caster/target)" : "kept", caster, target, first, waived, kept);
    }
    return w;
}
// The same test 0x11 runs later (server positions, eyes +1.5 m), with the waiver as if armed. True = clear. Blocker =
// first static object the native trace reported (none = clear or a room/wall block).
inline bool probe(uintptr_t c, uint32_t caster, uintptr_t t, uint32_t target, uint32_t& blocker, bool& was_waived) {
    blocker = none;
    was_waived = false;
    __try {
        const uintptr_t area = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(t);
        if (!area) return true; // K2 decides
        const kja_vec3 a = field<kja_vec3>(c, 0x94), b = field<kja_vec3>(t, 0x94);
        const float from[3] = {a.x, a.y, a.z + 1.5f}, to[3] = {b.x, b.y, b.z + 1.5f};
        float hit[3]{};
        if (trace(area, from, to, hit, &blocker, caster, target, 0, 0)) return true;
        const uint32_t first = blocker;
        if (enabled && live && waive(area, from, to, hit, &blocker, caster, target, 0, 0)) {
            blocker = first;
            was_waived = true;
            return true;
        }
        blocker = first;
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        blocker = none;
        was_waived = false;
        return true;
    } // fault: K2 keeps its own decision
}
// Call-site retarget in the THROWNATIVE02 style (exact bytes first; another patch on the site -> refuse, no change).
inline bool install(DWORD pinned) {
    if (enabled) return true;
    if (memcmp(reinterpret_cast<const void*>(site), expected, 5)) return false;
    DWORD old = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(site), 5, PAGE_EXECUTE_READWRITE, &old)) return false;
    thread = pinned;
    const uint32_t rel = uint32_t(reinterpret_cast<uintptr_t>(&thunk) - (site + 5));
    memcpy(reinterpret_cast<uint8_t*>(site) + 1, &rel, 4);
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(site), 5, old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), 5);
    enabled = true;
    return true;
}
}
