#pragma once
#include "../../protocol/kja_items_IT01_v001.h"
#include <windows.h>
// Existing bridge exact-SHA gate is mandatory. No raw pointer is retained here. Retained x86 disassembly is
// authoritative over disassembly's inferred prototypes.
namespace kja_item_native {
template <class T> T& field(uintptr_t p, unsigned o) {
    return *reinterpret_cast<T*>(p + o);
}
inline uintptr_t server() {
    auto p = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
    return p ? field<uintptr_t>(p, 8) : 0;
}
inline bool paused() {
    // Read at input dispatch too.
    auto app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
    auto client = app ? field<uintptr_t>(app, 4) : 0;
    auto internal = client ? field<uintptr_t>(client, 4) : 0;
    return !internal || field<uint8_t>(internal, 0x1cc) != 0;
}
inline uintptr_t resolve(uintptr_t s, uint32_t id, bool item = false) {
    return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(item ? 0x51c0e0 : 0x51c100)(s, id);
}
// Classify without CanUse, scripts or charge operations: refusal must not spend an item or depend on whether a queued
// grenade is still usable at dispatch.
inline bool grenade_item(uint32_t item) {
    __try {
        const auto s = server();
        const auto it = s ? resolve(s, item, true) : 0;
        const auto base = it ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x6d6e30)(it) : 0;
        return base && field<uint8_t>(base, 0xac) == 6;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline uintptr_t row(uint32_t spell) {
    auto rules = *reinterpret_cast<uintptr_t*>(0xa1b4d0);
    auto table = rules ? field<uintptr_t>(rules, 0x104) : 0;
    return table ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x6c1450)(table, spell) : 0;
}
inline bool script_is(uintptr_t spellrow, const char* name) {
    auto s = field<const char*>(spellrow, 0x38);
    return s && !_stricmp(s, name);
}
struct Use {
    uint32_t actor, area, item, property, spell, target;
    kja_items::Kind kind;
};
inline bool read(uintptr_t c, uint32_t item, uint32_t property, uint32_t target, Use& u) {
    u.actor = field<uint32_t>(c, 4);
    u.area = field<uint32_t>(c, 0x90);
    u.item = item;
    u.property = property;
    u.target = target;
    if (u.property > 255) return false; // native availability takes a byte
    auto s = server();
    auto it = s ? resolve(s, u.item, true) : 0;
    if (!it) return false;
    using CanUse = bool(__thiscall*)(uintptr_t, uintptr_t, int, int);
    if (!reinterpret_cast<CanUse>(0x5d2f80)(c, it, 0, 0)) return false;
    auto prop = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x604260)(it, u.property);
    if (!prop || field<uint16_t>(prop, 0) != 10 || !field<uint8_t>(prop, 12)) return false;
    const uint8_t subtype = field<uint8_t>(prop, 17);
    if (subtype != 255 && !(field<uint32_t>(it, 0x2d4) & (1u << (subtype & 31)))) return false;
    auto charges = reinterpret_cast<uint16_t(__thiscall*)(uintptr_t, uint8_t)>(0x603b50)(it, uint8_t(u.property));
    const auto cost = field<uint16_t>(prop, 6);
    if (!charges && cost != 7 && cost != 13) return false; // native unlimited categories
    u.spell = field<uint16_t>(prop, 2);
    auto r = row(u.spell);
    if (!r) return false;
    auto base = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x6d6e30)(it);
    if (!base) return false;
    if (field<uint8_t>(base, 0xac) == 6 && script_is(r, "k_sup_grenade"))
        u.kind = kja_items::Grenade;
    else if ((u.target == u.actor || u.target == KJA_ITEM_NONE) &&
             (script_is(r, "k_sup_healing") || script_is(r, "k_sup_comshots") || script_is(r, "k_sup_bands")))
        u.kind = kja_items::Self;
    else
        return false; // mines, plot/mod-specific scripts retain vanilla
    auto hpfn = field<uintptr_t>(field<uintptr_t>(c, 0), 0x9c);
    return reinterpret_cast<int16_t(__thiscall*)(uintptr_t, int)>(hpfn)(c, 0) > 0;
}
inline void consume(const Use& u) {
    auto s = server();
    auto it = s ? resolve(s, u.item, true) : 0;
    if (it) reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t, uint32_t)>(0x6070a0)(it, u.property, u.actor);
}
inline void (*grenade_presentation)(uintptr_t, uint32_t, uint32_t, kja_vec3) = nullptr;
inline bool impact(const Use& u, kja_vec3 point) {
    auto s = server();
    auto c = s ? resolve(s, u.actor) : 0;
    auto r = row(u.spell);
    if (!c || !r || field<uint32_t>(c, 0x90) != u.area || !kja_items::finite(point)) return false;
    // Event 8 consumes only the 48-byte payload (0056FD2F). Borrow the loaded row's CExoString for this SYNCHRONOUS
    // call; do not enqueue a borrowed string.
    auto payload = reinterpret_cast<uintptr_t(__cdecl*)(size_t)>(0x919723)(48);
    if (!payload) return false;
    memset(reinterpret_cast<void*>(payload), 0, 48);
    field<uint32_t>(payload, 0) = u.spell;
    field<uint32_t>(payload, 4) = u.actor;
    field<uint32_t>(payload, 8) = u.kind == kja_items::Grenade ? KJA_ITEM_NONE : u.actor;
    field<uint32_t>(payload, 12) = u.item;
    field<kja_vec3>(payload, 16) = point;
    memcpy(reinterpret_cast<void*>(payload + 28), reinterpret_cast<void*>(r + 0x38), 8);
    field<uint32_t>(payload, 36) = u.area;
    // ret 14h: FIVE stack words, although the decompiler prints only three!
    using Event = void(__thiscall*)(uintptr_t, uint32_t, uint32_t, uintptr_t, uint32_t, uint32_t);
    reinterpret_cast<Event>(0x56efd0)(c, 8, u.actor, payload, 0, 0);
    // The script may retire or change the caster. Read back the same live actor/area before publishing presentation
    // from the committed centre.
    __try {
        if (u.kind == kja_items::Grenade && grenade_presentation && resolve(s, u.actor) == c &&
            field<uint32_t>(c, 0x90) == u.area)
            grenade_presentation(c, u.actor, u.spell, point);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return true;
}
}
