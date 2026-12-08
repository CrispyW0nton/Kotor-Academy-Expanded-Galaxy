#pragma once
// Phase 1 = K2's own wrist-launcher kit in JKA mode. PURE decisions only (no native call, no Windows API): the routing
// table and the G-release replay compile this header unchanged.
//
// K2 facts this header encodes:
//  - baseitems 92 Rocket = itemtype 49 (0x31); baseitems 91 Wrist_Launcher = itemtype 48 (0x30), slots 0x180, reqfeat0
//    208; feat 208 = WEAPON_PROF_WRIST_MOUNTED. Rocket items carry CastSpell rows 185 and 190..199 (k_sup_grenade,
//    projtype homing, projmodel W_rok*).
//  - CSWSCreature::AIActionItemCastSpell 005B8000 (decompiled_0004.c:1007+): itemtype 6 and 0x31 share ONE branch; with
//    castanim "throw" and an itemtype-48 item in slot 0x100 or 0x80 the state is 0x28B1 (launcher fire, 950 ms), else
//    0x2791/0x2792 (hand throw). A rocket's ScheduleSpellImpact receives the TARGET OBJECT (only itemtype 6 below spell
//    0xF6 is cast at a location).
//  - CSWSCreature::RemapItemSpellForEquipment 00576430: with an itemtype-48 item in slot 0x100/0x80, hand rows 87..95
//    and 186..187 are cast as the launched rows 246..256 (Mira's mag-sling). The remap happens INSIDE the native
//    action, so the mag-sling needs nothing from the bridge except the native (GRENADE03) route.
//  - k_sup_grenade applies every rocket/dart primary effect to GetSpellTargetObject: an IT01 position-only Event 8
//    (payload target NONE) would make Buster, Concussion and every dart do nothing. Rockets and darts therefore NEVER
//    take the IT01 forward route: they are classified only with a real hostile target and only K2's native queue
//    (GRENADE03) fires them.
#include <stdint.h>
#include <initializer_list> // range-for over braced lists below: self-contained (the offline proof compiles this header alone)
namespace kja_bh13m {
constexpr uint32_t None = 0x7f000000u; // OBJECT_INVALID (KJA_ITEM_NONE)
constexpr uint8_t ItemtypeGrenade = 6, ItemtypeLauncher = 48, ItemtypeRocket = 49;
constexpr uint16_t FeatWristMounted = 208;
constexpr uint16_t SlotForearmRight = 0x100,
                   SlotForearmLeft = 0x80; // the two slots 00576430 / 005B8000 read, in that order
struct Row {
    uint16_t spell;
    const char* name;
    uint8_t dart;
};
// Names are the item names the player sees in the K2 inventory (w_rocket_01..11); cycle order = this table (rockets,
// then darts).
inline const Row* row(unsigned spell) {
    static const Row rows[] = {
        {185, "Explosive Rocket", 0}, {190, "Buster Rocket", 0},     {191, "Poison Rocket", 0}, {192, "Ion Rocket", 0},
        {193, "Plasma Rocket", 0},    {194, "Concussion Rocket", 0}, {195, "Poison Dart", 1},   {196, "Kyber Dart", 1},
        {197, "Paralysis Dart", 1},   {198, "Tranquilizer Dart", 1}, {199, "Piercing Dart", 1},
    };
    for (const auto& r : rows)
        if (r.spell == spell) return &r;
    return nullptr;
}
inline bool launcher_spell(unsigned spell) {
    return row(spell) != nullptr;
}
inline unsigned order(unsigned spell) {
    unsigned i = 0;
    for (unsigned v : {185u, 190u, 191u, 192u, 193u, 194u, 195u, 196u, 197u, 198u, 199u}) {
        if (v == spell) return 100 + i;
        ++i;
    }
    return 1000;
}
// Fire range: baseitems 92 Rocket maxattackrange 25 m (spells range L = 28 m). A farther target is refused instead of
// letting K2 walk the player into range under the item lease. TARGET02's hold pick is already <= 18 m; this bounds the
// tap selection.
constexpr float DefaultMaxRangeM = 25.f;
inline bool in_range(float dx, float dy, float dz, float max_m) {
    return dx * dx + dy * dy + dz * dz <= max_m * max_m;
}
// The launched row K2 itself casts for a hand-grenade row when a launcher is worn (00576430). Logged only; never sent
// anywhere.
inline unsigned mag_sling(unsigned spell) {
    if (spell >= 87 && spell <= 95) return spell + 159;
    if (spell == 186) return 255;
    if (spell == 187) return 256;
    return spell;
}

// IT01 classification (items_native_IT01_v001.h:51-54 is kind_v001, byte-for-byte the same decision) ----
enum KindValue : unsigned { KindNone = 0, KindSelf = 1, KindGrenade = 2 }; // kja_items::Kind values
struct ItemFacts {
    uint8_t itemtype;
    uint16_t spell;
    bool grenade_script, self_script;
    uint32_t actor, target;
    bool launcher_ready;
};
inline unsigned kind_v001(const ItemFacts& f) {
    if (f.itemtype == ItemtypeGrenade && f.grenade_script) return KindGrenade;
    if ((f.target == f.actor || f.target == None) && f.self_script) return KindSelf;
    return KindNone;
}
// The ONE case BH13M adds: a wrist rocket/dart, worn launcher + feat 208, aimed at another object.
inline bool launcher_case(const ItemFacts& f) {
    return f.itemtype == ItemtypeRocket && f.grenade_script && launcher_spell(f.spell) && f.launcher_ready &&
           f.target != None && f.target != f.actor;
}
inline unsigned kind_v002(const ItemFacts& f, bool launcher_rows) {
    const unsigned k = kind_v001(f);
    if (k) return k;
    return launcher_rows && launcher_case(f) ? KindGrenade : KindNone;
}

// IT01 route (items_runtime_IT01_v002.h: queued_native_item :28-31 + route_use_unguarded :188-208) ----
// bh13m_guard == [kja] bh13m_launcher (kja_item_native::launcher_rows): the guard line in route_use_unguarded is gated
// by it.
enum Route : unsigned { Vanilla = 0, NativeQueued = 1, IT01Self = 2, IT01Forward = 3, Busy = 4 };
inline const char* route_name(unsigned r) {
    switch (r) {
        case Vanilla: return "vanilla";
        case NativeQueued: return "K2_native_queue";
        case IT01Self: return "IT01_self";
        case IT01Forward: return "IT01_forward";
        case Busy: return "busy";
        default: return "?";
    }
}
inline unsigned route(unsigned kind, unsigned spell, uint32_t actor, uint32_t target, bool animate_self,
                      bool animate_target, bool pending, bool bh13m_guard) {
    if (kind == KindNone) return Vanilla;
    const bool queued = (animate_self && kind == KindSelf) ||
                        (animate_target && kind == KindGrenade && target != None && target != actor);
    if (queued) return NativeQueued;
    if (bh13m_guard && launcher_spell(spell)) return Vanilla;
    if (kind == KindGrenade && pending) return Busy;
    return kind == KindSelf ? IT01Self : IT01Forward;
}

// G release (grenade_bridge_GRENADE01_v002.inl) ----
// Target = aimed hold with a fresh TARGET02 grenade pick, else NONE; targeted -> K2 native, else IT01 forward. No
// target -> refused (never IT01 forward); grenade_target01=0 -> refused (the native route is the only rocket route).
enum Throw : unsigned { ThrowForward = 0, ThrowNative = 1, RefuseNoTarget = 2, RefuseTargetOff = 3 };
inline const char* throw_name(unsigned t) {
    switch (t) {
        case ThrowForward: return "IT01_forward";
        case ThrowNative: return "K2_native";
        case RefuseNoTarget: return "refused_no_target";
        case RefuseTargetOff: return "refused_target_off";
        default: return "?";
    }
}
struct Release {
    bool launcher_row, target_cfg, aimed, hud_active, fresh_pick, tap_target_cfg;
    uint32_t pick, selection;
};
inline unsigned g_release(const Release& r, uint32_t& target) {
    target = r.aimed && r.target_cfg && r.hud_active && r.fresh_pick ? r.pick : None;
    if (!r.launcher_row) return r.target_cfg && target != None ? ThrowNative : ThrowForward;
    if (!r.target_cfg) {
        target = None;
        return RefuseTargetOff;
    }
    if (target == None && !r.aimed && r.tap_target_cfg) target = r.selection;
    return target == None ? RefuseNoTarget : ThrowNative;
}
}
