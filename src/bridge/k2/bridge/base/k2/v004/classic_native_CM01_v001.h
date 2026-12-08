#pragma once
#include "classic_CM01_v001.h"
#include "combat_native_CB01_v001.h"
namespace kja_classic_native {
using kja_cb_native::field;
// THROWNATIVE (integrated concurrently) owns entities[63]; never overwrite it.
constexpr uint32_t proxy_limit = KJA_MAX_ENTITIES - 1;
struct Sample {
    bool valid = false, queued = false, started = false, dead = false, has_actions = false;
    uint32_t player = 0, area = 0, action = 0;
};
inline Sample read() {
    Sample s;
    __try {
        const auto srv = kja_cb_native::server();
        if (!srv) return s;
        s.player = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(srv);
        const auto c = kja_cb_native::creature(srv, s.player);
        if (!c) return s;
        s.area = field<uint32_t>(c, 0x90);
        s.dead = kja_cb_native::hp(c) <= 0;
        const auto round = field<uintptr_t>(c, 0x10dc);
        s.started = round && field<int>(round, 0xa84) != 0;
        // CExoLinkedListInternal*: first node +0, next +4, payload +8.
        const auto list = field<uintptr_t>(c, 0x100);
        auto node = list ? field<uintptr_t>(list, 0) : 0;
        s.has_actions = node != 0;
        uint16_t group = 0;
        unsigned n = 0;
        for (; node && n < 64; ++n) {
            const auto a = field<uintptr_t>(node, 8);
            if (!a) return s;
            const auto g = field<uint16_t>(a, 0x6c);
            if (n && g != group) break;
            group = g;
            const auto op = field<uint32_t>(a, 0);
            if (!n) s.action = op;
            s.queued = s.queued || kja_classic::combat_action(op);
            node = field<uintptr_t>(node, 4);
        }
        if (node && n == 64) return s; // corrupt/unbounded group: fail open
        s.valid = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return s;
}
inline bool real_hostile_combat(uint32_t player, uint32_t area) {
    __try {
        const auto srv = kja_cb_native::server();
        const auto source = srv ? kja_cb_native::creature(srv, player) : 0;
        if (!source || field<uint32_t>(source, 4) != player || field<uint32_t>(source, 0x90) != area) return false;
        // Stock GetIsInCombat(...,TRUE) at 00680000, then its actual attack target.
        if (!field<int>(source, 0x520) || field<uint8_t>(source, 0x11e8) != 1) return false;
        const auto id = field<uint32_t>(source, 0x548);
        if (id == player || id == 0 || id == 0x7f000000u) return false;
        const auto target = kja_cb_native::creature(srv, id);
        return target && field<uint32_t>(target, 4) == id && field<uint32_t>(target, 0x90) == area &&
               kja_cb_native::hp(target) > 0 && kja_cb_native::is_enemy(srv, id, player);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool interrupt(uint32_t player, uint32_t area) {
    __try {
        const auto srv = kja_cb_native::server();
        if (!srv) return false;
        const auto current = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(srv);
        const auto c = kja_cb_native::creature(srv, current);
        if (current != player || !c || field<uint32_t>(c, 0x90) != area || field<int>(c, 0xec) != 1) return false;
        // Same server endpoint as vanilla movement 007ac470 -> 007f24c0 ->
        // 0051cb10(server, id). Ret 4, native queue/target cleanup, no DIY writes.
        reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t)>(0x51cb10)(srv, current);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool entities(kja_k2_block& out) {
    out.entity_count = 0;
    __try {
        const auto srv = kja_cb_native::server();
        if (!srv) return false;
        const auto id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(srv);
        const auto pc = kja_cb_native::creature(srv, id);
        if (!pc) return false;
        const auto area = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(pc);
        if (!area) return false;
        const auto area_id = field<uint32_t>(pc, 0x90);
        const auto origin = field<kja_vec3>(pc, 0x94);
        const auto ids = field<uintptr_t>(area, 0x194);
        const int count = field<int>(area, 0x198);
        if (count < 0 || count > 65536 || (!ids && count)) return false;
        float distances[KJA_MAX_ENTITIES]{};
        for (int n = 0; n < count; ++n) {
            const auto target = field<uint32_t>(ids, n * 4);
            if (target == id || !target) continue;
            const auto c = kja_cb_native::creature(srv, target);
            if (!c || field<uint32_t>(c, 0x90) != area_id || kja_cb_native::hp(c) <= 0) continue;
            kja_entity e{};
            e.k2_object_id = target;
            e.kind = KJA_ENT_CREATURE;
            e.feet_k2 = field<kja_vec3>(c, 0x94);
            const auto facing = field<kja_vec3>(c, 0xa0);
            e.yaw_k2 = std::atan2(facing.y, facing.x);
            // Native creature collision data (00586b70): radius +8, height +14.
            const auto collision = field<uintptr_t>(c, 0x380);
            if (!collision) continue;
            e.radius_m = field<float>(collision, 8);
            e.height_m = field<float>(collision, 0x14);
            if (!kja::finite(e.feet_k2) || !std::isfinite(e.yaw_k2) || !std::isfinite(e.radius_m) ||
                !std::isfinite(e.height_m) || e.radius_m <= 0 || e.radius_m > 10 || e.height_m <= 0 || e.height_m > 30)
                continue;
            const float x = e.feet_k2.x - origin.x, y = e.feet_k2.y - origin.y, z = e.feet_k2.z - origin.z,
                        d = x * x + y * y + z * z;
            if (d > 1600) continue;
            uint32_t slot = out.entity_count;
            if (slot == proxy_limit) {
                slot = 0;
                for (uint32_t i = 1; i < proxy_limit; ++i)
                    if (distances[i] > distances[slot]) slot = i;
                if (d >= distances[slot]) continue;
            } else
                ++out.entity_count;
            out.entities[slot] = e;
            distances[slot] = d;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out.entity_count = 0;
        return false;
    }
}
// One new hook: the native queue dispatcher, not the IT01 use-item or CB01 attack-roll sites. This preserves queue
// nodes verbatim while JA is airborne.
namespace gate {
using Tick = void(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t);
inline Tick original = nullptr;
inline bool (*hold)(uintptr_t) = nullptr;
inline void (*observe)(Tick, bool, uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t) = nullptr;
inline void __fastcall dispatch(uintptr_t c, uintptr_t, uint32_t a, uint32_t b, uint32_t d, uint32_t e) {
    const bool held = hold && hold(c);
    if (observe)
        observe(original, held, c, a, b, d, e);
    else if (!held)
        original(c, a, b, d, e);
}
inline bool install() {
    if (original) return true;
    constexpr uintptr_t site = 0x5d56b0;
    const uint8_t expected[] = {0x55, 0x8b, 0xec, 0x6a, 0xff};
    if (memcmp(reinterpret_cast<void*>(site), expected, 5)) return false;
    auto code = static_cast<uint8_t*>(VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!code) return false;
    memcpy(code, expected, 5);
    code[5] = 0xe9;
    uint32_t back = uint32_t(site + 5 - reinterpret_cast<uintptr_t>(code + 10));
    memcpy(code + 6, &back, 4);
    DWORD old = 0;
    if (!VirtualProtect(code, 16, PAGE_EXECUTE_READ, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    FlushInstructionCache(GetCurrentProcess(), code, 16);
    if (!VirtualProtect(reinterpret_cast<void*>(site), 5, PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    original = reinterpret_cast<Tick>(code);
    uint8_t jump[5] = {0xe9};
    uint32_t rel = uint32_t(reinterpret_cast<uintptr_t>(&dispatch) - (site + 5));
    memcpy(jump + 1, &rel, 4);
    memcpy(reinterpret_cast<void*>(site), jump, 5);
    DWORD ignored;
    VirtualProtect(reinterpret_cast<void*>(site), 5, old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), 5);
    return true;
}
}
}
