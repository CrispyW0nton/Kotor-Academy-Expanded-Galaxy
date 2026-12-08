#pragma once
// Only native item-property queues. No HP writes or synthetic costs. Include after items_native_IT01_v001.h; every ABI
// is already used by IT01/BH13M/E08.
namespace kja_mdbh13s1 {
constexpr unsigned Flame = 302, Grapple = 303, Cloak = 304;
struct Config {
    bool rockets = false, flame = false, grapple = false, gadgets = false, enemies = false;
};
inline Config cfg;
inline bool faulted = false;
inline uint32_t player = KJA_ITEM_NONE;
inline bool (*target_ready)(uint32_t) = nullptr;
inline void configure(const wchar_t* ini, void (*logger)(const char*, ...)) {
    cfg.rockets = GetPrivateProfileIntW(L"kja", L"md13s1_mandalore_rockets", 0, ini) == 1;
    cfg.flame = GetPrivateProfileIntW(L"kja", L"md13s1_flamethrower", 0, ini) == 1;
    cfg.grapple = GetPrivateProfileIntW(L"kja", L"md13s1_grapple", 0, ini) == 1;
    cfg.gadgets = GetPrivateProfileIntW(L"kja", L"md13s1_gadgets", 0, ini) == 1;
    cfg.enemies = GetPrivateProfileIntW(L"kja", L"md13s1_enemy_kit", 0, ini) == 1;
    if (logger)
        logger("MDBH13S1 config rockets=%d flame=%d grapple=%d gadgets=%d enemies=%d compiled_acceptance=unproven",
               int(cfg.rockets), int(cfg.flame), int(cfg.grapple), int(cfg.gadgets), int(cfg.enemies));
}
inline bool custom(unsigned spell) {
    return spell >= Flame && spell <= Cloak;
}
inline bool custom_on(unsigned spell) {
    return spell == Flame ? cfg.flame : spell == Grapple ? cfg.grapple : spell == Cloak ? cfg.gadgets : true;
}
inline const char* script(unsigned spell) {
    return spell == Flame ? "mdbh_flame" : spell == Grapple ? "mdbh_grapple" : spell == Cloak ? "mdbh_cloak" : "";
}
inline unsigned spell_of(uint32_t item, unsigned property) {
    using namespace kja_item_native;
    if (property > 255) return 0;
    const auto s = server(), it = s ? resolve(s, item, true) : 0;
    const auto p = it ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x604260)(it, int(property)) : 0;
    return p && field<uint16_t>(p, 0) == 10 ? field<uint16_t>(p, 2) : 0;
}
inline bool marked_launcher(uintptr_t c) {
    using namespace kja_item_native;
    const auto inv = c ? field<uintptr_t>(c, 0x1150) : 0;
    if (!inv) return false;
    for (uint32_t slot : {0x100u, 0x80u}) {
        const auto it = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x6d0620)(inv, slot);
        if (!it) continue;
        for (unsigned p = 0; p < 16; ++p) {
            const auto pr = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x604260)(it, int(p));
            if (!pr) break;
            if (field<uint16_t>(pr, 0) != 10) continue;
            const unsigned sp = field<uint16_t>(pr, 2);
            auto r = row(sp);
            if ((sp == Flame || sp == Grapple) && r && script_is(r, script(sp))) return true;
        }
    }
    return false;
}
// Own custom tools are refused before native selection/cost when switched off. Stock Mira's unmarked launcher and all
// stock gadget use remain unchanged.
inline bool allowed(uintptr_t c, uint32_t item, unsigned property, uint32_t target, bool prepare) {
    using namespace kja_item_native;
    __try {
        const unsigned sp = spell_of(item, property);
        if (cfg.enemies && sp == 194 && target == player && field<uint32_t>(c, 4) != player) return false;
        if (sp == Grapple && target == player) return false;
        if (custom(sp)) {
            auto r = row(sp);
            if (!r || !script_is(r, script(sp)) || faulted || !custom_on(sp)) return false;
            if (sp == Grapple && prepare && (!target_ready || !target_ready(target))) return false;
        }
        if (!cfg.rockets && kja_bh13m::launcher_spell(sp) && marked_launcher(c)) return false;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
inline bool read_tool(uintptr_t c, uint32_t item, unsigned property, uint32_t target, kja_item_native::Use& use) {
    using namespace kja_item_native;
    const unsigned sp = spell_of(item, property);
    if (!custom(sp) || !custom_on(sp)) return false;
    auto r = row(sp);
    if (!r || !script_is(r, script(sp))) return false;
    auto s = server(), it = s ? resolve(s, item, true) : 0;
    if (!it) return false;
    if (!reinterpret_cast<bool(__thiscall*)(uintptr_t, uintptr_t, int, int)>(0x5d2f80)(c, it, 0, 0)) return false;
    const auto p = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x604260)(it, int(property));
    if (!p || !field<uint8_t>(p, 12)) return false;
    const uint8_t sub = field<uint8_t>(p, 17);
    if (sub != 255 && !(field<uint32_t>(it, 0x2d4) & (1u << (sub & 31)))) return false;
    const auto cost = field<uint16_t>(p, 6);
    if (cost != 7 && cost != 13 &&
        !reinterpret_cast<uint16_t(__thiscall*)(uintptr_t, uint8_t)>(0x603b50)(it, uint8_t(property)))
        return false;
    const uint32_t who = field<uint32_t>(c, 4);
    if (sp != Cloak && (target == KJA_ITEM_NONE || target == who)) return false;
    if (sp == Cloak && target != KJA_ITEM_NONE && target != who) return false;
    auto hpfn = field<uintptr_t>(field<uintptr_t>(c, 0), 0x9c);
    if (reinterpret_cast<int16_t(__thiscall*)(uintptr_t, int)>(hpfn)(c, 0) <= 0) return false;
    use = {
        who, field<uint32_t>(c, 0x90), item, property, sp, target, sp == Cloak ? kja_items::Self : kja_items::Grenade};
    return true;
}
// This scanner never consumes. Native CanUse/property activation/charges are rechecked at dispatch.
struct Item {
    uint32_t item = KJA_ITEM_NONE, property = 0, spell = 0;
};
inline bool family(unsigned sp) {
    return custom(sp) || (sp >= 99 && sp <= 107) || (sp >= 64 && sp <= 66) ||
           (kja_bh13m::launcher_spell(sp) && sp != 194);
}
inline int scan(uintptr_t c, Item (&out)[48]) {
    using namespace kja_item_native;
    __try {
        uint32_t seen[532]{};
        int ns = 0, n = 0;
        const auto inspect = [&](uintptr_t it) {
            if (!it || ns >= 532) return;
            const uint32_t id = field<uint32_t>(it, 0x14);
            for (int j = 0; j < ns; ++j)
                if (seen[j] == id) return;
            seen[ns++] = id;
            if (!reinterpret_cast<bool(__thiscall*)(uintptr_t, uintptr_t, int, int)>(0x5d2f80)(c, it, 0, 0)) return;
            for (unsigned p = 0; p < 16 && n < 48; ++p) {
                const auto pr = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x604260)(it, int(p));
                if (!pr) break;
                if (field<uint16_t>(pr, 0) != 10 || !field<uint8_t>(pr, 12)) continue;
                const unsigned sp = field<uint16_t>(pr, 2);
                if (!family(sp) || !custom_on(sp)) continue;
                if (kja_bh13m::launcher_spell(sp) && (!cfg.rockets || !launcher_ready(c))) continue;
                const uint8_t sub = field<uint8_t>(pr, 17);
                const auto cost = field<uint16_t>(pr, 6);
                if (sub != 255 && !(field<uint32_t>(it, 0x2d4) & (1u << (sub & 31)))) continue;
                if (cost != 7 && cost != 13 &&
                    !reinterpret_cast<uint16_t(__thiscall*)(uintptr_t, uint8_t)>(0x603b50)(it, uint8_t(p)))
                    continue;
                if (custom(sp)) {
                    auto r = row(sp);
                    if (!r || !script_is(r, script(sp))) continue;
                }
                out[n++] = {id, p, sp};
            }
        };
        const auto inv = field<uintptr_t>(c, 0x1150);
        if (inv)
            for (unsigned slot = 0; slot < 20; ++slot)
                inspect(reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x6d0620)(inv, 1u << slot));
        const auto repo = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x58a2c0)(c, 1);
        const int count = repo ? field<int>(repo, 0x10) : 0;
        if (count < 0 || count > 4096) return 0;
        for (int j = 0; j < count && j < 512 && n < 48; ++j)
            inspect(reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x606100)(repo, j));
        return n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return 0;
    }
}
inline bool dispatch(uintptr_t c, const Item& item, uint32_t target) {
    Item current[48]{};
    int n = scan(c, current);
    bool found = false;
    for (int j = 0; j < n; ++j)
        found |= current[j].item == item.item && current[j].property == item.property && current[j].spell == item.spell;
    if (!found || faulted || !allowed(c, item.item, item.property, target, true)) return false;
    // Queue ABI already used in ENEMYAI08 and DROIDWHEEL01; native pays the item cost exactly once.
    using Queue = int(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, float, float, float, uint32_t, uint32_t,
                                   uint32_t, uint32_t, uint32_t);
    __try {
        return reinterpret_cast<Queue>(0x5648d0)(c, item.item, item.property, 0, 0.f, 0.f, 0.f, target, 0, 0, 0, 1) !=
               0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
}
