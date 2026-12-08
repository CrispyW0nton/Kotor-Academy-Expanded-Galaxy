#pragma once
#include "../../protocol/kja_blasters_win_BLASTER01_v001.h"
#include "equipment_v001.h"
#include "combat_policy_COMBAT01_v002.h"
#include "../../protocol/kja_ranged_modes_RMODE01_v001.h"
#include "perf_io_PERF106_v001.h"
#include "lethality_DAMAGE01_v001.h" // Player pre-roll deflection lever
#include "heat_keys_HEAT01_v001.h"   // heat01_primary_family
namespace kja_blaster_native {
using namespace kja_blaster;
inline Mapping mapping;
inline State state{};
inline wchar_t filename[MAX_PATH]{};
inline bool enabled = false, faulted = false;
inline bool show_misses = true, text_fault = false;
inline bool combat01_k2_deflection_only = false; // [kja], default OFF; native K2 result 8/9 is the referee
// Existing profile fields carry the mode; native feat ownership remains authoritative.
inline bool mode_enabled = false, mode_context = false, mode_key = false;
// An optional key binding is not firearm authority. GUNPLAY01 uses one authoritative mode for both triggers, including
// without the key.
inline bool gunplay_independent = true, gunplay_controller = false;
inline void gunplay_pair_mode(Profile& p) {
    if (gunplay_independent && gunplay_controller && !mode_enabled && profile_ok(p)) p.alternate = p.primary;
}
inline kja_ranged_modes::Selector modes;
// The selector starts from Standard whenever its identity changes (new area, any equipment revision, a holster). The
// mode the player last chose with the key is kept per weapon class and put back whenever the weapon in hand offers it.
inline uint32_t mode_kept[32]{};
inline bool mode_kept_set[32]{};
inline unsigned mode_restores = 0;
inline uint32_t mode_changes = 0;
inline uint64_t mode_input_qpc = 0;
inline uint32_t mode_input_actor = KJA_ITEM_NONE, mode_input_revision = 0;
inline void mode_input(bool active, bool key, uint32_t player, uint32_t revision) {
    mode_context = active;
    mode_key = key;
    mode_input_actor = player;
    mode_input_revision = revision;
    mode_input_qpc = kja_cb::now();
    if (!active) modes.suspend(key);
}
template <class T> T& at(uintptr_t p, unsigned o) {
    return *reinterpret_cast<T*>(p + o);
}
inline uintptr_t actor(uint32_t id) {
    auto a = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
    auto s = a ? at<uintptr_t>(a, 8) : 0;
    return s ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x51c100)(s, id) : 0;
}
inline bool has(uintptr_t st, uint16_t f) {
    return reinterpret_cast<int(__thiscall*)(uintptr_t, uint16_t)>(0x6b83f0)(st, f) != 0;
}
inline int setting(const wchar_t* section, const wchar_t* key, int value, int low, int high) {
    return clamp(int(GetPrivateProfileIntW(section, key, value, filename)), low, high);
}
inline Profile profile_read(const kja_equipped_weapon& w) { // The original per-call INI read (6 keys)
    const wchar_t* section = L"pistol";
    Profile p{Pistol, Normal, Power};
    switch (w.weapon_class) {
        case KJA_W_RIFLE:
            section = L"rifle";
            p = {Rifle, Normal, Sniper};
            break;
        case KJA_W_REPEATER:
            section = L"repeater";
            p = {Repeater, Rapid, Power};
            break;
        case KJA_W_SNIPER:
            section = L"sniper";
            p = {Disruptor, Normal, Sniper};
            break;
        case KJA_W_HEAVY:
            section = L"heavy";
            p = {Repeater, Rapid, Power};
            break;
    }
    p.simulation = setting(section, L"simulation", p.simulation, 1, 4);
    p.primary = setting(section, L"primary", p.primary, 0, 3);
    p.alternate = setting(section, L"alternate", p.alternate, 0, 3);
    wchar_t row[32];
    swprintf_s(row, L"base_%u", w.base_item);
    p.simulation = setting(row, L"simulation", p.simulation, 1, 4);
    p.primary = setting(row, L"primary", p.primary, 0, 3);
    p.alternate = setting(row, L"alternate", p.alternate, 0, 3);
    return p;
}
// profile ran 6 GetPrivateProfileIntW reads on every JKA frame (combat tick) and per ENEMY01 grant (1.34-1.39 ms
// median, p99 8-11 ms, max 24 ms measured). The result depends only on (weapon_class, base_item) and the file, so it is
// cached per pair and dropped when kja_blasters.ini changes (metadata query at most once a second while the file is
// cold) or on configure. Calls from any other thread than the first caller read the file directly, as before.
struct ProfileSlot {
    bool valid = false;
    uint32_t weapon_class = 0, base_item = 0;
    Profile value{};
};
inline ProfileSlot profile_slots[8]{};
inline unsigned profile_next = 0;
inline DWORD profile_thread = 0;
inline kja_perf106::IniStamp profile_stamp;
inline uint32_t profile_reads = 0, profile_hits = 0;
inline void profile_invalidate() {
    for (auto& s : profile_slots) s = ProfileSlot{};
    profile_stamp.invalidate();
}
inline Profile profile(const kja_equipped_weapon& w) {
    const DWORD self = GetCurrentThreadId();
    if (!profile_thread) profile_thread = self;
    if (self != profile_thread) {
        ++profile_reads;
        return profile_read(w);
    }
    if (profile_stamp.due(filename, GetTickCount64(), 1000))
        for (auto& s : profile_slots) s = ProfileSlot{};
    for (const auto& s : profile_slots)
        if (s.valid && s.weapon_class == uint32_t(w.weapon_class) && s.base_item == uint32_t(w.base_item)) {
            ++profile_hits;
            return s.value;
        }
    auto& slot = profile_slots[profile_next++ % 8];
    ++profile_reads;
    slot.value = profile_read(w);
    slot.weapon_class = uint32_t(w.weapon_class);
    slot.base_item = uint32_t(w.base_item);
    slot.valid = true;
    return slot.value;
}
inline bool source_deflectable(const kja_equipped_weapon& weapon) {
    __try {
        auto rules = *reinterpret_cast<uintptr_t*>(0xa1b4d0);
        if (!ranged(weapon.weapon_class) || !rules) return false;
        auto base = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x6d5200)(at<uintptr_t>(rules, 0x34),
                                                                                            weapon.base_item);
        return base && (at<uint32_t>(base, 0xc) & 0x1000u) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
inline void configure(const wchar_t* path) {
    wcscpy_s(filename, path);
    profile_invalidate();
    enabled = GetFileAttributesW(filename) != INVALID_FILE_ATTRIBUTES && setting(L"blasters", L"enabled", 0, 0, 1) != 0;
    show_misses = setting(L"blasters", L"miss_text", 1, 0, 1) != 0;
    state.config = {
        setting(L"deflection", L"base_chance", 20, 0, 100),   setting(L"deflection", L"bonus_percent", 3, 0, 10),
        setting(L"deflection", L"defense_percent", 1, 0, 10), setting(L"deflection", L"defense_base", 10, 0, 255),
        setting(L"deflection", L"max_chance", 90, 0, 100),    setting(L"deflection", L"cone_degrees", 70, 1, 89),
        setting(L"deflection", L"reflect_level", 12, 1, 255), setting(L"deflection", L"reflect_percent", 75, 0, 100)};
}
inline Skill skill(uint32_t id, uint32_t gen, uint32_t opponent) {
    Skill s{};
    s.id = id;
    s.generation = gen;
    auto c = actor(id), t = actor(opponent);
    if (!c || !t) return s;
    auto st = at<uintptr_t>(c, 0x1198);
    if (!st) return s;
    kja_loadout g{};
    if (!kja_equip::read(c, id, g)) return s;
    const bool saber = (g.right.weapon_class >= KJA_W_SABER && g.right.weapon_class <= KJA_W_SHORT) ||
                       (g.left.weapon_class >= KJA_W_SABER && g.left.weapon_class <= KJA_W_SHORT);
    s.eligible = saber && (has(st, 55) || has(st, 1) || has(st, 24));
    if (!s.eligible) return s;
    s.defense = reinterpret_cast<int16_t(__thiscall*)(uintptr_t, uintptr_t, int)>(0x6a5110)(st, t, 0);
    s.bonus = reinterpret_cast<int(__thiscall*)(uintptr_t)>(0x6a6f80)(st);
    s.bonus += int8_t(uint8_t(at<int8_t>(st, 0x178) + at<int8_t>(st, 0x179)));
    s.bonus += has(st, 24) ? 6 : has(st, 1) ? 3 : 0;
    if (reinterpret_cast<int(__thiscall*)(uintptr_t, int, int, int)>(0x6bd9c0)(st, 0, 0xa3, 0)) s.bonus += 3;
    const unsigned count = at<uint8_t>(st, 0x8d);
    if (count > 3) return Skill{};
    for (unsigned i = 0; i < count; ++i) {
        const unsigned cls = at<uint8_t>(st, 0xab + i * 0x28);
        const int lv = reinterpret_cast<uint8_t(__thiscall*)(uintptr_t, uint8_t, int)>(0x6ad2f0)(st, uint8_t(i), 0);
        if ((cls >= 3 && cls <= 5) || (cls >= 11 && cls <= 16)) s.level += lv;
        if (cls == 11 && has(st, 0xa8) && saber) s.bonus += (lv + 1) / 2;
    }
    if (saber) {
        switch (at<uint32_t>(c, 0x1110)) {
            case 0x103: s.bonus -= 5; break;
            case 0x104: s.bonus += 4; break;
            case 0x105: s.bonus -= 4; break;
            case 0x106: s.bonus += 2; break;
            case 0x107: s.bonus += 1; break;
        }
    }
    for (int tier = 4; tier >= 0; --tier)
        if (has(st, uint16_t(0xf0 + tier))) {
            s.bonus -= 2 * (tier + 1);
            break;
        }
    int n = at<int>(c, 0x14c);
    auto list = at<uintptr_t>(c, 0x148);
    if (n < 0 || n > 4096 || (!list && n)) return Skill{};
    for (int i = 0; i < n; ++i) {
        auto e = at<uintptr_t>(list, i * 4);
        auto kind = at<uint16_t>(e, 8);
        if (kind == 0x5c || kind == 0x5d) {
            int v = reinterpret_cast<int(__thiscall*)(uintptr_t, int)>(0x5e4e60)(e, 1);
            s.bonus += kind == 0x5c ? v : -v;
        }
    }
    return s;
}
// Called on the existing guarded combat game thread only; publish inactive on faults.
inline void tick(const kja_cb_k2& h, const kja_loadout& g) {
    if (!mapping.open()) return;
    state.enabled = 0;
    state.qpc = kja_cb::now();
    state.epoch = h.host_epoch;
    state.player = h.player_id;
    state.revision = g.revision;
    state.count = 0;
    __try {
        if (enabled && !faulted && (h.flags & KJA_CB_ENABLED) && kja_valid_loadout(&g)) {
            const auto& weapon = g.right.weapon_class == KJA_W_NONE ? g.left : g.right;
            state.profile = profile(weapon);
            state.deflectable = 0;
            // The PLAYER's repeater/heavy LMB uses the Normal d20 family (heat01_primary_family, -1 = kja_blasters.ini):
            // Rapid Shot's -4 is gone, its tiers become heat efficiency. NPC profiles (ENEMY01 grant packing) are
            // untouched.
            state.profile.primary = kja_heat::primary_family(kja_heat_keys::on(), kja_heat_keys::k().primary_family,
                                                             weapon.weapon_class, state.profile.primary);
            if (mode_enabled) {
                const auto c = actor(h.player_id), st = c ? at<uintptr_t>(c, 0x1198) : 0;
                const uint32_t mask =
                    st ? kja_ranged_modes::available(weapon.weapon_class, [&](uint16_t f) { return has(st, f); }) : 0;
                const kja_ranged_modes::Identity id{h.host_epoch,         h.area_id,          h.player_id,
                                                    g.revision,           g.right.object_id,  g.left.object_id,
                                                    g.right.weapon_class, g.left.weapon_class};
                const bool input = mode_context && mode_input_actor == h.player_id &&
                                   mode_input_revision == g.revision &&
                                   kja_cb::fresh(mode_input_qpc, kja_cb::now(), kja_cb::frequency());
                const uint32_t kept_class = uint32_t(weapon.weapon_class) & 31u;
                if (modes.step(id, mask, input, mode_key)) {
                    ++mode_changes;
                    mode_kept[kept_class] = modes.selected;
                    mode_kept_set[kept_class] = true;
                } else if (mask && mode_kept_set[kept_class] && modes.selected != mode_kept[kept_class] &&
                           kja_ranged_modes::offered(mask, mode_kept[kept_class])) {
                    modes.selected = mode_kept[kept_class];
                    ++mode_restores;
                } // Put back after a reset
                if (mask) state.profile.primary = state.profile.alternate = modes.selected;
            }
            gunplay_pair_mode(state.profile); // No uncharged legacy alternate under the one-mode controller
            auto rules = *reinterpret_cast<uintptr_t*>(0xa1b4d0);
            if (ranged(weapon.weapon_class) && rules) {
                auto base = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x6d5200)(
                    at<uintptr_t>(rules, 0x34), weapon.base_item);
                if (base) state.deflectable = (at<uint32_t>(base, 0xc) & 0x1000u) != 0;
            }
            state.actors[state.count++] = skill(h.player_id, 0, h.entity_count ? h.entities[0].object_id : h.player_id);
            // [kja] lethality_player_deflect=0 publishes the player as not pre-roll eligible, so JA's gate returns 0 and an
            // NPC bolt crosses the player's blade to the body; the K2 roll's own Deflect/Reflect (results 8/9) then decides
            // alone.
            if (!kja_lethality::cfg.player_preroll_deflect) state.actors[state.count - 1].eligible = 0;
            for (uint32_t i = 0; i < h.entity_count && i < KJA_CB_ENTITIES; ++i)
                state.actors[state.count++] = skill(h.entities[i].object_id, h.entities[i].generation, h.player_id);
            kja_combat01::publish_deflection_authority(state, combat01_k2_deflection_only);
            state.enabled = 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        state.enabled = 0;
    }
    kja_cb::write(mapping.data->state, state);
}
inline bool metadata(const kja_cb_event& e, kja_cb::DamageRequest& r, const kja_cb_k2& h) {
    if (!e.reserved) return true;
    if (!enabled || faulted || !state.enabled || state.epoch != h.host_epoch || !tagged(e.reserved) ||
        e.kind != KJA_CB_BLASTER)
        return false;
    const bool reflected = (e.reserved & Reflected) != 0;
    if (reflected && e.attacker == h.player_id) return false;
    const bool selected = mode_enabled && !reflected && e.attacker == h.player_id && modes.id.epoch == h.host_epoch &&
                          modes.id.actor == h.player_id && modes.id.revision == state.revision;
    const uint32_t family = reflected  ? 0
                            : selected ? (e.reserved & 255u)
                                       : (e.reserved & Alt ? state.profile.alternate : state.profile.primary);
    if (selected && !kja_ranged_modes::accepts(modes.mask, family)) return false;
    if ((e.reserved & 255u) != family) return false;
    r.ranged_family = family;
    r.source = reflected ? h.player_id : KJA_ITEM_NONE;
    return true;
}
// Native localized "miss" (feedback kind 2 -> TLK 0x55d), subject to K2's floating-feedback option. 007408c0 thiscall
// ret 12 -> 0079de60 -> native HUD. Independent visual latch: never rolls or replays a contact on a text fault.
inline void miss_text(uint32_t id, uint32_t area) {
    if (!enabled || !show_misses || text_fault) return;
    __try {
        auto c = actor(id);
        if (!c || at<uint32_t>(c, 0x90) != area) return;
        auto app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
        auto client = app ? at<uintptr_t>(app, 4) : 0;
        auto internal = client ? at<uintptr_t>(client, 4) : 0;
        auto gui = internal ? at<uintptr_t>(internal, 0x40) : 0;
        const uint32_t client_id = id | 0x80000000u;
        if (!gui || !at<uintptr_t>(gui, 0x98) ||
            !reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x73f4d0)(client, client_id))
            return;
        reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t, uint8_t, int)>(0x7408c0)(client, client_id, 2, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        text_fault = true;
    }
}
// Build an isolated inventory view. GetSlotStorage 006d0670 only computes member addresses; GetItemInSlot 006d0620
// resolves IDs. Copy defender armor/accessory slots; replace only the two hands with the captured source's pair. No
// equip scripts/caches/ownership changes. Restore c+1150 in the scratch-round finally.
inline bool reflection_inventory(uintptr_t a, uintptr_t source, void* buffer, size_t size) {
    using Slot = uint32_t*(__thiscall*)(uintptr_t, uint32_t);
    auto slot = reinterpret_cast<Slot>(0x6d0670);
    const uintptr_t scratch = reinterpret_cast<uintptr_t>(buffer), inv = at<uintptr_t>(a, 0x1150),
                    src = at<uintptr_t>(source, 0x1150);
    auto start = slot(scratch, 1);
    if (!inv || !src || reinterpret_cast<uintptr_t>(start) < scratch ||
        reinterpret_cast<uintptr_t>(start) + 80 > scratch + size)
        return false;
    memcpy(start, slot(inv, 1), 80);
    *slot(scratch, 0x10) = *slot(src, 0x10);
    *slot(scratch, 0x20) = *slot(src, 0x20);
    return true;
}
}
