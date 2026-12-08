#pragma once
#include "combat_native_CB01_v001.h"
#include "beast_tame_native_TAME01_v001.h"
namespace kja_companion_native {
inline bool enabled = false, snapshot_ready = false;
using kja_cb_native::field;
// The native client-party API is also used by GetPartyMemberByIndex (006874f0). This includes the former PC after a
// leader swap, unlike only scanning the NPC cache.
inline uintptr_t party_manager() {
    const auto app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
    const auto client = app ? field<uintptr_t>(app, 4) : 0;
    return client ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73fb90)(client) : 0;
}
inline uint32_t member_raw(int i) {
    const auto p = party_manager();
    if (!p) return KJA_ITEM_NONE;
    const auto cc = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x7e5da0)(p, i);
    const auto srv = kja_cb_native::server();
    return cc && srv
               ? reinterpret_cast<uint32_t(__thiscall*)(uintptr_t, uint32_t)>(0x51c8b0)(srv, field<uint32_t>(cc, 4))
               : KJA_ITEM_NONE;
}
inline bool member(uint32_t id) {
    if (kja_tame_native::member(id)) return true;
    if (!enabled || id == KJA_ITEM_NONE) return false;
    __try {
        for (int i = 0; i < 3; ++i)
            if (member_raw(i) == id) {
                const auto s = kja_cb_native::server();
                const auto c = s ? kja_cb_native::creature(s, id) : 0;
                const auto st = c ? field<uintptr_t>(c, 0x1198) : 0;
                // Original PC is not an available-NPC roster entry. Companion membership uses the native API, preserving
                // roster-extension hooks and detecting removal before the client list catches up.
                if (st && field<int>(st, 0x6c)) return true;
                const auto p = s ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x51c8d0)(s) : 0;
                return p && reinterpret_cast<int(__thiscall*)(uintptr_t, uint32_t)>(0x5fb070)(p, id) != 0;
            }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// These are spell 318 creatures, outside the roster.
inline bool summon_saber_tag(uintptr_t c) {
    __try {
        const auto tag = c ? field<const char*>(c, 0x18) : nullptr; // same field as tag below
        return tag && (!_strnicmp(tag, "kjfd_saber", sizeof("kjfd_saber")) ||
                       !_strnicmp(tag, "sf01_saber", sizeof("sf01_saber")));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool summon_saber_ally(uintptr_t s, uintptr_t c, uint32_t id, uint32_t leader) {
    if (!s || !id || !leader || id == leader || leader == KJA_ITEM_NONE || !summon_saber_tag(c)) return false;
    __try {
        const auto pc = kja_cb_native::creature(s, leader);
        return pc && kja_cb_native::hp(c) > 0 && field<uint32_t>(c, 0x90) == field<uint32_t>(pc, 0x90) &&
               !kja_cb_native::is_enemy(s, id, leader) && !kja_cb_native::is_enemy(s, leader, id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool summon_saber_ally(uint32_t id, uint32_t leader) {
    __try {
        const auto s = kja_cb_native::server();
        return s && summon_saber_ally(s, kja_cb_native::creature(s, id), id, leader);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool solo() {
    __try {
        auto s = kja_cb_native::server();
        auto p = s ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x51c8d0)(s) : 0;
        return !p || field<int>(p, 0x238) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return true;
    }
}
inline uint32_t follow_cm() {
    // 0x7E7D70 dereferences the server object ([0xA1B4A4]+8). During a module load it is null, and this call then faulted
    // about 130 times per second. Same answer as before for that state (0), without the fault.
    __try {
        const auto p = party_manager();
        if (!p || !kja_cb_native::server()) return 0;
        const float f = reinterpret_cast<float(__thiscall*)(uintptr_t)>(0x7e7d70)(p);
        return std::isfinite(f) && f > .1f && f < 40.f ? uint32_t(f * 100.f) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
// 007e6960 rotates these already-loaded formation offsets. Use their length for JA's native follow steering.
inline uint32_t formation_cm(uint32_t id) {
    __try {
        const auto p = party_manager();
        if (p)
            for (int i = 1; i < 3; ++i)
                if (member_raw(i) == id) {
                    const auto v = field<kja_vec3>(p, 0x5c + i * 0x88);
                    const float d = std::sqrt(v.x * v.x + v.y * v.y);
                    if (std::isfinite(d) && d > .1f && d < 40.f) return uint32_t(d * 100.f);
                }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return follow_cm();
}
// formation_cm (~166/170 cm) sat inside JKA's 65-u Evade ring, so allies circled (FOLLOW_PLAN_v001 2.1/2.2). Party
// member index 1/2 of id (0 = not a follower), same lookup as formation_cm.
inline int party_index(uint32_t id) {
    __try {
        const auto p = party_manager();
        if (p)
            for (int i = 1; i < 3; ++i)
                if (member_raw(i) == id) return i;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return 0;
}
// CSWParty mirrored flag, toggled by MirrorFormationOffsets 007e6670 (+0x1c4 byte).
inline bool mirrored() {
    __try {
        const auto p = party_manager();
        return p && field<uint8_t>(p, 0x1c4) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Per-member JA follow radius = max(range + step*(i-1), min) for member i = 1/2 (defaults step 100, min 280: 300/400 cm
// = 108/144 u, outside the 65-u Evade). Non-members get the party range.
inline uint32_t follow_slot_cm(uint32_t id, uint32_t step_cm, uint32_t min_cm) {
    const uint32_t range = follow_cm();
    const int i = party_index(id);
    if (i < 1) return range;
    const uint32_t want = range + step_cm * uint32_t(i - 1);
    return want > min_cm ? want : min_cm;
}
inline void tag(uint32_t id, char (&out)[32]) {
    out[0] = 0;
    __try {
        auto s = kja_cb_native::server();
        auto c = s ? kja_cb_native::creature(s, id) : 0;
        const char* t = c ? field<const char*>(c, 0x18) : nullptr;
        if (!t) return;
        for (unsigned i = 0; i < 31; ++i) {
            out[i] = t[i];
            out[i + 1] = 0;
            if (!t[i]) break;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out[0] = 0;
    }
}
}
