#pragma once
#ifndef KJA_CASTWINDOW50_DEFINED
#define KJA_CASTWINDOW50_DEFINED
namespace kja_castwindow50 {
inline uint64_t player_cast_at = 0;
inline uint32_t spell = ~0u;
} // Last accepted player cast
#endif
// Versioned copy of force_INPUT02b_v001.h (supersedes it in the bridge; never include both). Learned Force powers (the
// Exile) are untouched. Droid entries: native feat names, feat-spell checks (class 0 CanAffordSpell, droid-only target
// as 0x0077A4F0), the feat watchdog action, captions via kja_droidwheel::caption, the GL icon stems hook (icon_stems)
// and one "DROIDWHEEL01 wheel" log line whenever a droid's entry list changes. Included after THROWNATIVE: shared
// lookup/knowledge/class adapters, not JA Force physics.
#include "input_core_INPUT02b_v001.h"
#include "grip_weapon_change.h"
#include "cast_native_THROWNATIVE03_v001.h"
#include "throwfix01_policy_v001.h"
#include "throwfix02_policy_v001.h"
#include "force_self_HEAL01_v001.h" // Native self queue + separate cost/script receipts
bool duelfx02_buffer_cast();
unsigned duelfx02_buffer_window_ms(); // (duelfx02_native_v002.inl): F-cast presses wait for a duel exchange end
namespace kja_force02 {
inline bool tutaremove57 = true; // [kja] tuta57_removed=1 - Tutaminis 306 / 307 never on the wheel, never absorbs
using kja_interact::field;
inline kja_force_tiers::Wheel wheel; // Grouped, nonnumeric tier order
inline float fallback_range =
    15.f; // [kja] force_range_fallback_m: used when K2's range lookup yields nothing (live: 0.00 for every power)
// The bridge's no-selection cone candidates (CB01 foes, best angle to the camera first, then distance), rewritten every
// frame; 0 = no cone this frame. tick picks the first one the selected power can affect.
inline uint32_t cone_ids[KJA_CB_ENTITIES]{}, cone_n = 0;
inline bool cast_self = false; // last accepted cast targets the caster (JA gesture choice)
inline uint32_t cast_spell = 0xFFFu, cast_target = 0x7f000000u; // Last accepted F-cast row/target for JA
inline bool faulted = false;
inline uint32_t busy_ms = 0, player = 0, area = 0, epoch = 0;
inline void (*radial_list)(const std::vector<uint32_t>&, std::vector<uint32_t>&, uint32_t, uint32_t,
                           uint32_t) = nullptr;
inline bool (*radial_choose)(kja_force_tiers::Wheel&, uint32_t, uint32_t, uint32_t) = nullptr;
inline bool (*radial_enabled)() = nullptr;
inline uint64_t last_ms = 0;
inline float face_yaw = 0;
struct Entry {
    uint32_t spell = kja_input02::none, target = kja_input02::none;
    int cls = -1, cost = 0, hp_cost = 0;
    bool self = false, from_item = false;
    uint32_t key = ~0u;
    kja_playdroid::Item item{};
    char name[192]{};
    kja_input02::Refusal refusal = kja_input02::Refusal::unknown;
    float dist_m = -1, range_m = -1;
    char code[12]{};
    kja_throwfix01::Route route = kja_throwfix01::Route::direct;
};
inline Entry shown;
inline kja_grip_equip::Input equip_grip_input;
inline kja_grip_equip::Probe (*weapon_swap_in_grip_group)(uint32_t, uint32_t, uint32_t, uint32_t,
                                                          const kja_grip_equip::Probe*) = nullptr;
inline bool (*throw_ready)(uint32_t, uint32_t) = nullptr;
inline bool (*throw_active)() = nullptr;
inline bool (*throw_dispatch)(uintptr_t, const Entry&) = nullptr;
inline bool paid_throw_busy() {
    return throw_active && throw_active();
}
inline kja_playdroid::Items droid_items;
inline kja_playdroid::SelectionMemory droid_selection;
// The last selected power across area changes, save loads, dialogs and loot screens (no area change clears it).
inline kja_playdroid::SelectionMemory carry_selection;
inline bool carry_pending = false;
inline uint32_t display_spell(uint32_t key) {
    const auto i = droid_items.get(key);
    return i ? i->spell : key;
}
// HUD03 value-only presentation events. No change to native cast authority.
inline uint32_t hud_scroll_serial = 0, hud_cast_spell = ~0u;
inline int64_t hud_scroll_position = 0;
inline int hud_steps = 0;
inline uint64_t hud_cast_at = 0;
inline kja_input02::Refusal hud_refusal = kja_input02::Refusal::ok;
inline uint64_t hud_refused_at = 0;
inline kja_throw::Watch watch;
inline uint32_t watch_seq = 0;
// [kja] cast_busy_hold_ms (default 1000, 0 = off): a real F press refused ONLY as busy is held (same power, same
// target) and fired through the normal F path - the root's cast edge, so the cast-observer baseline is taken as for a
// press - as soon as inspect stops saying busy. Any other refusal drops it with that refusal shown; an attack press, an
// F press for another power/target, a wheel change or an actor/area change cancels it; a repeated press of the same
// cast extends it. On expiry hold_busy_at drives the "Busy" notice (tame_feedback_TAME13N_v001.inl). Busy stays a
// refusal while it is real: nothing is dispatched that inspect/dispatch would refuse.
inline uint32_t cast_hold_ms = 1000;
struct HeldCast {
    bool active = false;
    uint32_t key = ~0u, target = 0x7f000000u, epoch = 0;
    uint64_t armed = 0, until = 0;
};
inline HeldCast held;
inline bool hold_synthetic = false, hold_attack_prev = false;
inline uint64_t hold_busy_at = 0;
inline bool duel_hold = false; // The held cast waits for the end of a duel exchange (not a busy refusal)
inline void hold_end(const char* how, const char* why, uint64_t ms) {
    if (held.active)
        KJA_THROW_LOG("TAME13N busy hold %s spell=%u target=%08x reason=%s waited_ms=%u", how, display_spell(held.key),
                      held.target, why, unsigned(ms >= held.armed ? ms - held.armed : 0));
    held.active = false;
    hold_synthetic = false;
    duel_hold = false;
}
// Root, every frame before tick: the cast edge tick sees = a real F press, or the frame after a held cast was freed.
inline bool hold_edge(bool real, bool attack) {
    const bool attack_edge = attack && !hold_attack_prev;
    hold_attack_prev = attack;
    if (real) return true;
    if (held.active && attack_edge) {
        hold_end("cancelled", "attack", GetTickCount64());
        return false;
    }
    if (hold_synthetic && held.active && GetTickCount64() > held.until + 500) {
        hold_end("expired", "not_consumed", GetTickCount64());
        return false;
    }
    return hold_synthetic && held.active;
}
// One quick-slot Force press (QUICKSLOT01 -> quick_request), fired by the next tick as an F-path cast.
struct QuickCast {
    uint32_t spell = ~0u, player = 0, area = 0;
    uint64_t at = 0;
};
inline QuickCast quick;
inline bool quick_enabled = true;
inline bool quick_due(uint32_t pid, uint32_t aid) {
    return quick.spell != ~0u && quick.player == pid && quick.area == aid && GetTickCount64() - quick.at <= 500;
}
inline bool native_yielding() {
    return busy_ms && !faulted;
}
inline bool yielding() {
    return native_yielding() || paid_throw_busy();
}
// Category codes are read from loaded row talent records, not a stock spell whitelist.
inline unsigned categories(uintptr_t row) {
    if (field<uint8_t>(row, 0x14c) == 6) return 0; // Loaded usertype excludes forms after row renumbering
    unsigned result = 0;
    const unsigned count = field<uint8_t>(row, 0x13c);
    for (unsigned i = 0; i < count; ++i) {
        const auto n = reinterpret_cast<int(__thiscall*)(uintptr_t, unsigned)>(0x6c11c0)(row, i);
        if (n >= 0 && n / 1000 == 1) result |= 1;
        if (n >= 0 && n / 1000 == 3) result |= 2;
    }
    return result;
}
inline void localized(uintptr_t cl, uint32_t strref, char* dst, size_t cap) {
    struct Exo {
        char* p;
        uint32_t size;
    };
    Exo s{};
    __try {
        reinterpret_cast<Exo*(__thiscall*)(uintptr_t, Exo*, uint32_t)>(0x7408f0)(cl, &s, strref);
        if (s.p) {
            const size_t n = strnlen(s.p, cap - 1);
            memcpy(dst, s.p, n);
            dst[n] = 0;
        }
    } __finally {
        reinterpret_cast<void(__thiscall*)(Exo*)>(0x733780)(&s);
    }
}
inline bool acquired(std::vector<uint32_t>& ids, uint32_t pid) {
    __try {
        const auto srv = kja_cb_native::server(), c = srv ? kja_cb_native::creature(srv, pid) : 0;
        const auto stats = c ? field<uintptr_t>(c, 0x1198) : 0;
        if (!stats) return false;
        const unsigned classes = field<uint8_t>(stats, 0x8d);
        if (classes > 8) return false;
        for (unsigned i = 0; i < classes; ++i) {
            const auto klass = stats + 0x90 + i * 0x28;
            const int count = field<uint16_t>(klass, 4);
            const auto list = field<uintptr_t>(klass, 0); // 006A4190 masks to 16 bits
            if (count < 0 || count > 4096 || (!list && count)) return false;
            for (int n = 0; n < count; ++n) {
                const uint32_t id = field<uint32_t>(list, n * 4);
                const auto row = kja_throw::spell_row(id);
                if (row && tutaremove57 &&
                    (id == 306u || id == 307u)) { // A save that knows Tutaminis keeps the row, not the slot
                    static bool said57 = false;
                    if (!said57) {
                        said57 = true;
                        KJA_THROW_LOG("TUTAREMOVE57 wheel_hidden id=%u", id);
                    }
                    continue;
                }
                if (row && (categories(row) || (kja_playdroid_native::controlled() && field<uint8_t>(row, 0x14c) == 1)))
                    ids.push_back(id);
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Reproduce the native display quotation by CALLING its loaded-row cost routine; Force Body's integer split follows
// 006B8F40 and 008495C0. No HP/FP write occurs here.
inline void cost(uintptr_t c, uintptr_t stats, uintptr_t row, int& fp, int& hp) {
    const auto a = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(c);
    const int zone = a ? reinterpret_cast<int(__thiscall*)(uintptr_t, uintptr_t)>(0x54b4f0)(a, c + 0x94) : 0;
    const int total = int(reinterpret_cast<uint32_t(__thiscall*)(uintptr_t, int, int, int, int, int)>(0x6c4120)(
        row, field<int16_t>(stats, 0x18a), field<int>(c, 0x11ac), zone, field<int>(c, 0x1110),
        field<uint8_t>(stats, 0xf8)));
    fp = total;
    hp = 0;
    const int count = field<int>(c, 0x14c);
    const auto list = field<uintptr_t>(c, 0x148);
    if (count < 0 || count > 4096 || (!list && count)) return;
    for (int i = 0; i < count; ++i) {
        const auto effect = field<uintptr_t>(list, i * 4);
        if (!effect || field<uint16_t>(effect, 8) != 0x6e) continue;
        const int tier = reinterpret_cast<int(__thiscall*)(uintptr_t, int)>(0x5e4e60)(effect, 0);
        const int percent = tier == 0 ? 50 : tier == 1 ? 40 : tier == 2 ? 30 : 0;
        hp = (total * percent) / 100;
        fp = total - hp;
        break;
    }
}
inline bool ignore_armor =
    true; // Live combat: armor never blocks Force (bridge check; K2's native action is tested live)
inline bool spell_name(uint32_t spell, char* dst, size_t cap) {
    if (const auto item = droid_items.get(spell)) {
        if (item->stealth) {
            strcpy_s(dst, cap, "Stealth field");
            return true;
        }
        if (kja_droidwheel::is_feat(*item) && kja_playdroid_native::feat_name(kja_droidwheel::feat_of(*item), dst, cap))
            return true;
    }
    spell = display_spell(spell);
    dst[0] = 0;
    __try {
        const auto cl = kja_target02::client();
        const auto row = cl ? kja_throw::spell_row(spell) : 0;
        if (!row) return false;
        localized(cl, field<uint32_t>(row, 0xc), dst, cap);
        return dst[0] != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        dst[0] = 0;
        return false;
    }
}
struct NameCache {
    uint32_t epoch = ~0u;
    int n = 0;
    uint32_t id[48]{};
    char name[48][96]{};
    const char* get(uint32_t spell, uint32_t ep) {
        if (ep != epoch) {
            epoch = ep;
            n = 0;
        }
        for (int i = 0; i < n; ++i)
            if (id[i] == spell) return name[i];
        if (n >= 48) n = 0;
        id[n] = spell;
        if (!spell_name(spell, name[n], sizeof(name[n]))) sprintf_s(name[n], "Power %u", spell);
        return name[n++];
    }
};
inline NameCache names;
inline const char* friendly(kja_input02::Refusal r) {
    switch (r) {
        case kja_input02::Refusal::cost: return "Not enough FP";
        case kja_input02::Refusal::forbidden: return "Forbidden item";
        case kja_input02::Refusal::required: return "Requires an item";
        case kja_input02::Refusal::range: return "Out of range";
        case kja_input02::Refusal::no_target: return "No target";
        case kja_input02::Refusal::busy: return "Busy";
        case kja_input02::Refusal::native: return "Unavailable now";
        case kja_input02::Refusal::excluded: return "Invalid target"; // Type-excluded, not missing
        default: return "";
    }
}
inline bool inspect(uint32_t spell, uint32_t target, bool active, Entry& e) {
    e = {};
    e.key = spell;
    e.spell = display_spell(spell);
    if (const auto source = droid_items.get(spell)) {
        e.item = *source;
        e.from_item = true;
    }
    spell = e.spell;
    const bool saber_throw = kja_force_tiers_native::is_throw(spell);
    e.route = kja_throwfix01::wheel_route(saber_throw, e.from_item, false, false);
    if (spell == kja_input02::none) {
        strcpy_s(e.name, "No learned powers");
        e.refusal = kja_input02::Refusal::unknown;
        return true;
    }
    __try {
        const auto srv = kja_cb_native::server(), c = srv ? kja_cb_native::creature(srv, player) : 0;
        const auto stats = c ? field<uintptr_t>(c, 0x1198) : 0;
        const auto cl = kja_target02::client(),
                   pc = cl ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73f450)(cl) : 0;
        if (e.from_item && e.item.stealth) {
            kja_playdroid::Item current;
            const bool known = kja_playdroid_native::current(player, e.item, current);
            if (known) e.item = current;
            e.self = true;
            e.target = player;
            strcpy_s(e.name, e.item.mode_on ? "Disable stealth field" : "Enable stealth field");
            e.refusal = !active || !c || !stats || !cl || !pc ? kja_input02::Refusal::context
                        : !known                              ? kja_input02::Refusal::unknown
                        : yielding() || kja_throw::yielding() ? kja_input02::Refusal::busy
                        : !e.item.usable                      ? kja_input02::Refusal::native
                                                              : kja_input02::Refusal::ok;
            return true;
        }
        const auto row = stats ? kja_throw::spell_row(spell) : 0;
        kja_input02::CastCheck check;
        check.active = active && c && stats && cl && pc && row;
        if (!check.active) {
            e.refusal = kja_input02::Refusal::context;
            return true;
        }
        unsigned cat = categories(row);
        if (kja_playdroid_native::controlled() && field<uint8_t>(row, 0x14c) == 1 && !cat)
            cat = field<int>(row, 0x154) ? 1u : 2u;
        if (e.from_item) {
            kja_playdroid::Item current;
            check.known = kja_playdroid_native::current(player, e.item, current);
            if (check.known) e.item = current;
            e.self = e.item.self;
        } else {
            check.known = kja_throw::stats_has_spell(stats, spell, 0) && cat;
            e.self = (cat & 2) != 0;
        }
        e.target = e.self ? player : target;
        check.self = e.self;
        e.route = kja_throwfix01::wheel_route(saber_throw, e.from_item, e.self, kja_heal01::self_actions);
        if (saber_throw && !e.from_item && !e.self && kja_force_tiers_native::throw_limit(spell) && throw_ready &&
            throw_ready(player, area))
            e.route = kja_throwfix01::Route::live_throw;
        const bool aim_only = e.route == kja_throwfix01::Route::live_throw &&
                              (target == kja_input02::none || target == kja_throw::OBJECT_INVALID);
        const auto obj = e.self ? pc : kja_target02::resolve(cl, target);
        check.target_valid = obj != 0 || aim_only;
        // A feat-granted spell (Droid Trick / Scramble Droid) is cast with class 0, as the native menu sends it;
        // HandleInput 0x11 gates it with CanAffordSpell(spell, 0) (0x006B8F40: class < count and FP cost), so do the
        // same.
        const bool feat = e.from_item && kja_droidwheel::is_feat(e.item);
        e.cls = feat ? 0 : e.from_item ? -1 : kja_throw::class_index(stats, spell);
        check.payable = feat ? reinterpret_cast<char(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t)>(
                                   0x6b8f40)(stats, spell, 0, 0, 0) != 0
                        : e.from_item ? kja_playdroid::available(e.item)
                                      : e.cls >= 0;
        // Native usability also rejects incapacitation; native cast actions revalidate at execution.
        const bool usable =
            e.from_item ? e.item.usable
                        : reinterpret_cast<int(__thiscall*)(uintptr_t, int, uint32_t)>(0x6b8840)(stats, 0, spell) != 0;
        const auto so = kja_interact::vcast(c, 0x10);
        check.busy = yielding() || kja_throw::yielding() || !so ||
                     reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x7a1720)(so + 0x100) != 0;
        check.item_mask = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x58ad80)(c);
        check.forbidden = ignore_armor && !e.from_item ? 0u : field<uint32_t>(row, 0x198);
        check.required = field<uint32_t>(row, 0x19c);
        check.in_range = e.self || aim_only;
        bool excluded = false; // Row 0x194 type mask hit on a resolved target
        if (obj && !e.self) {
            float d2 = 0;
            for (unsigned off = 0x24; off <= 0x2c; off += 4) {
                const float d = field<float>(obj, off) - field<float>(pc, off);
                d2 += d * d;
            }
            // Native menu range (ret 4, ECX=client stats; CExoString pointer stack argument).
            float range = reinterpret_cast<float(__thiscall*)(uintptr_t, uintptr_t)>(0x849470)(
                field<uintptr_t>(pc, 0x310), row + 0x24);
            {
                const auto s = field<uintptr_t>(row, 0x24);
                const uint32_t n = field<uint32_t>(row, 0x28);
                if (s && n && n < 12) memcpy(e.code, reinterpret_cast<const void*>(s), n);
            }
            if (!std::isfinite(range) || range < .5f) range = fallback_range;
            // 0x00849470 quotes W as 5.00 m (live); K2's server path uses 0x005642D0 (W -> rules+0x18 SpellRngThrow 15
            // m + radii). Rows 49/4 use THROWNATIVE's range ([kja] throw_range_dm, 14 m) so F matches Mouse2.
            if (kja_force_tiers_native::is_throw(spell)) range = kja_throw::rt.range_m;
            check.in_range = std::isfinite(range) && range >= 0 && std::isfinite(d2) && d2 <= range * range;
            e.dist_m = std::isfinite(d2) ? std::sqrt(d2) : -1.f;
            e.range_m = range;
            // Loaded target exclusions: other objects / droid / creature, as 0077A4F0.
            const auto cr = kja_interact::vcast(obj, 0x2c);
            uint32_t mask = 4;
            if (cr) {
                const auto cs = field<uintptr_t>(cr, 0x310);
                const int race = cs ? field<int16_t>(cs, 0x24) : -1;
                mask = race == 5 ? 2 : race == 6 ? 1 : 0;
            }
            // 0x0077A4F0 offers the confusion feat action only against a droid (mask bit 2).
            if ((field<uint32_t>(row, 0x194) & mask) || !kja_droidwheel::target_allowed(e.item, mask)) {
                check.target_valid = false;
                excluded = true;
            }
        }
        const auto ar = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(c);
        if (!ar || field<int>(ar, 0x2e4)) check.active = false;
        if (!e.from_item || feat) cost(c, stats, row, e.cost, e.hp_cost);
        localized(cl, field<uint32_t>(row, 0xc), e.name, sizeof(e.name));
        if (feat) {
            char fname[96];
            if (kja_playdroid_native::feat_name(kja_droidwheel::feat_of(e.item), fname, sizeof(fname)))
                strcpy_s(e.name, fname);
        }
        if (!e.name[0]) sprintf_s(e.name, "Power %u", spell);
        e.refusal = kja_input02::check(check);
        if (e.refusal == kja_input02::Refusal::ok && !usable) e.refusal = kja_input02::Refusal::native;
        // Unresolved targets (dist=-1, the UA10 Atton case) keep no_target; only a mask hit reads invalid_target.
        if (excluded && e.refusal == kja_input02::Refusal::no_target) e.refusal = kja_input02::Refusal::excluded;
        if (e.route == kja_throwfix01::Route::unavailable_throw) e.refusal = kja_input02::Refusal::native;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void feedback(kja_input02::Refusal r) {
    // Native refusal text/time slots used by 00751750, without activating a slot.
    __try {
        const auto mi = kja_hud::resolve_main();
        if (!mi) return;
        uint32_t strref = 0;
        switch (r) {
            case kja_input02::Refusal::cost: strref = 0x96d5; break;
            case kja_input02::Refusal::forbidden: strref = 0x96d6; break;
            case kja_input02::Refusal::required: strref = 0x96d7; break;
            case kja_input02::Refusal::range: strref = 0xa5b6; break;
            default: break;
        }
        if (strref) {
            field<uint32_t>(mi, 0x74) = strref;
            field<float>(mi, 0x70) = 5.f;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
}
inline bool dispatch(Entry& e) {
    __try {
        const auto srv = kja_cb_native::server(), c = srv ? kja_cb_native::creature(srv, player) : 0;
        if (!c) return false;
        // Revalidate after resolving fresh pointers; never invoke an impact script or charge FP here.
        const auto source = e.item;
        const bool item = e.from_item;
        if (!inspect(e.key, e.target, true, e) || e.refusal != kja_input02::Refusal::ok ||
            e.route == kja_throwfix01::Route::unavailable_throw ||
            (item && !kja_playdroid::same_source(source, e.item)))
            return false;
        if (e.route == kja_throwfix01::Route::live_throw) {
            if (throw_dispatch && throw_dispatch(c, e)) return true;
            e.route = kja_throwfix01::Route::unavailable_throw;
            e.refusal = kja_input02::Refusal::native;
            return false;
        }
        if (e.from_item && e.item.stealth) {
            const bool accepted = kja_playdroid_native::dispatch(player, area, e.item, player);
            if (!accepted)
                e.refusal = kja_input02::Refusal::native;
            else {
                cast_spell = 0xFFFu;
                cast_target = 0x7f000000u;
                cast_self = true;
            }
            return accepted;
        }
        const auto cl = kja_target02::client();
        const auto target = e.self ? 0 : kja_target02::resolve(cl, e.target);
        if (target) {
            const auto pos = field<kja_vec3>(c, 0x94);
            face_yaw = std::atan2(field<float>(target, 0x28) - pos.y, field<float>(target, 0x24) - pos.x);
        } else {
            const auto o = field<kja_vec3>(c, 0xa0);
            face_yaw = std::atan2(o.y, o.x);
        }
        // F-casts use the direct cast-action route; Lightsaber Throw (49/4) keeps THROWNATIVE03's round route (its dice
        // fix). inspect has verified the actor queue is empty. Appending a learned self/party cast avoids the front
        // route's unconditional 0x11 movement/LOS check against the caster, while retaining native 0x0F, restrictions,
        // timing, payment, impact resref and party-effect scripts.
        const auto route = kja_force_tiers_native::is_throw(e.spell)            ? kja_cast_native::Route::round_queue
                           : !e.from_item && e.self && kja_heal01::self_actions ? kja_cast_native::Route::self_actions
                                                                                : kja_cast_native::Route::cast_actions;
        // K2's 0x11 range/LOS re-check (0x00585CC0 -> 0x0052BB60) parks a blocked cast forever; refuse it here instead
        // (a placeable the JA-driven player stands on is waived, see los_waiver_THROWPLAT01_v001.h).
        if (target && !e.self) {
            uint32_t blocker = 0x7f000000u;
            bool waived = false;
            const auto sc = kja_cb_native::creature(srv, e.target);
            if (sc && !kja_los::probe(c, player, sc, e.target, blocker, waived)) {
                e.refusal = kja_input02::Refusal::native;
                KJA_THROW_LOG("INPUT02 cast spell=%u target=%08x refused: K2 line of sight blocked by %08x", e.spell,
                              e.target, blocker);
                return false;
            }
        }
        if (!(e.from_item ? kja_playdroid_native::dispatch(player, area, e.item, e.target)
                          : kja_cast_native::add(c, e.spell, e.cls, e.target, route))) {
            e.refusal = kja_input02::Refusal::native;
            return false;
        }
        busy_ms = kja_throw::window_ms(e.spell);
        cast_self = e.self;
        cast_spell = e.spell < 0xFFFu ? e.spell : 0xFFFu;
        cast_target = e.self ? 0x7f000000u : e.target;
        if (!e.from_item && (e.self || e.spell == wrist_rocket_push::spell))
            kja_heal01::begin(player, area, e.spell, busy_ms);
        if (!e.self) {
            kja_los::arm(player, e.target, busy_ms + 3500);
            kja_throw::watch_start(watch, ++watch_seq, e.spell, e.target, busy_ms + 3500,
                                   e.from_item ? kja_droidwheel::watch_action(e.item) : 0x0f);
        } // Feat spells run cast action 0x0f
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        return false;
    }
}
// Can the selected power affect this cone id? Only resolve (focus list, area, 40 m.
// 0x778510 visibility) plus the row 0x194 type mask exactly as inspect applies them; no cost/name/usability calls.
// Self powers and self/stealth items need no target, so any id qualifies. Own SEH: resolve has none.
inline bool eligible(uint32_t key, uint32_t id) {
    __try {
        const auto item = droid_items.get(key);
        if (item && (item->stealth || item->self)) return true;
        const auto cl = kja_target02::client(), row = cl ? kja_throw::spell_row(display_spell(key)) : 0;
        if (!row) return false;
        if (!item && (categories(row) & 2)) return true;
        const auto obj = kja_target02::resolve(cl, id);
        if (!obj) return false;
        const auto cr = kja_interact::vcast(obj, 0x2c);
        uint32_t mask = 4;
        if (cr) {
            const auto cs = field<uintptr_t>(cr, 0x310);
            const int race = cs ? field<int16_t>(cs, 0x24) : -1;
            mask = race == 5 ? 2 : race == 6 ? 1 : 0;
        }
        if (item && !kja_droidwheel::target_allowed(*item, mask)) return false; // Confusion feat = droid targets only
        return (field<uint32_t>(row, 0x194) & mask) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// GL selector bar icon files for a wheel key (kja_wheel_text::stems hook). Learned powers keep "<row>"; droid entries
// try "r_<native icon resref>" then "<row>" (kja_droidwheel::icon_stems).
inline int icon_stems(uint32_t key, kja_wheel_text::IconStem* out, int cap) {
    kja_droidwheel::Stem s[4];
    const int n = kja_droidwheel::icon_stems(key, droid_items.get(key), s, cap < 4 ? cap : 4);
    for (int i = 0; i < n; ++i) wcscpy_s(out[i].s, s[i].s);
    return n;
}
// One line per change of a controlled droid's entry list.
inline uint64_t entries_sig = 0;
inline void log_entries() {
    uint64_t h = 1469598103934665603ull;
    const auto mix = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    mix(player);
    mix(kja_playdroid_native::controlled());
    for (const auto& i : droid_items.values) {
        mix(i.key);
        mix(i.spell);
        mix(i.usable);
        mix(i.uses);
        mix(i.mode_on);
        for (const char ch : i.icon) mix(uint8_t(ch));
    }
    if (h == entries_sig) return;
    entries_sig = h;
    if (!kja_playdroid_native::controlled()) return;
    char line[1600];
    int n = sprintf_s(line, "DROIDWHEEL01 wheel actor=%08x entries=%u", player, unsigned(droid_items.values.size()));
    for (const auto& i : droid_items.values) {
        if (n < 0 || n > 1400) {
            strcat_s(line, " ...");
            break;
        }
        n += sprintf_s(line + n, sizeof(line) - size_t(n),
                       " [key=%08x spell=%u route=%s icon=%.16s uses=%u%s usable=%d]", i.key, i.spell,
                       kja_droidwheel::route_name(kja_droidwheel::route(i)), i.icon, unsigned(i.uses),
                       kja_droidwheel::unlimited(i) ? "/unlimited" : "", int(i.usable));
    }
    KJA_THROW_LOG("%s", line);
}
inline kja_forcefix02::WardSink forcefix02_visual = nullptr; // FORCEVFX01 can subscribe.
inline kja_forcefix02::WardSink forcefix03_visual = nullptr;
inline void forcefix02_trace(const kja_forcefix02::WardEvent& event) {
    const char* phase = event.phase == kja_forcefix02::WardPhase::begin ? "begin"
                        : event.phase == kja_forcefix02::WardPhase::end ? "end"
                                                                        : "absorb";
    KJA_THROW_LOG("FORCEFIX02 ward phase=%s mode=jka actor=%08x area=%08x rank=%d absorbed=%d fp_before=%d fp_after=%d",
                  phase, event.actor, event.area, event.rank, event.absorbed, event.fp_before, event.fp_after);
    if (forcefix02_visual) forcefix02_visual(event);
    if (forcefix03_visual) forcefix03_visual(event);
}
// Accept only a power this F path knows (else K2's own click runs, as before).
inline bool quick_request(uint32_t spell) {
    if (!quick_enabled || faulted || !player || spell >= 0xFFFu) return false;
    Entry e;
    if (!inspect(spell, 0x7f000000u, true, e)) return false;
    if (e.from_item || e.refusal == kja_input02::Refusal::unknown || e.refusal == kja_input02::Refusal::context)
        return false;
    quick = QuickCast{spell, player, area, GetTickCount64()};
    return true;
}
inline void tick(bool on, bool pause, uint32_t pid, uint32_t aid, uint32_t total, bool cast_edge, uint32_t target,
                 bool forcefix02_down = false, bool forcefix04_action = false, void (*observe_resume)(void*) = nullptr,
                 void* observe_context = nullptr) {
    auto& ward = kja_cb_native::forcefix02_ward;
    const bool ward_host = forcefix04_action && !GetModuleHandleW(L"swkotor.exe");
    ward.sink = &forcefix02_trace;
    const uint64_t ms = GetTickCount64(), dt = last_ms && ms >= last_ms ? ms - last_ms : 0;
    last_ms = ms;
    ward.sample(pid, aid, ward_host && on && !pause && !faulted, forcefix02_down, ms);
    kja_wheel_text::enabled = false; // Every early return, including a fault, hides stale presentation
    const bool changed_actor = pid != player || aid != area;
    if (changed_actor || !ward_host || !on || pause || faulted || !forcefix02_down) {
        if (equip_grip_input.pending)
            KJA_THROW_LOG("GRIPEQUIP209 input spell=%u target=%08x stage=cancel_context",
                          equip_grip_input.request.spell, equip_grip_input.request.target);
        equip_grip_input.pending = false;
    }
    if (changed_actor) {
        droid_selection.context(aid);
        if (aid == area) droid_selection.put(player, wheel.selected, droid_items);
        {
            const uint32_t keep = wheel.selected != kja_input02::none ? wheel.selected : wheel.parked;
            if (player && player != KJA_ITEM_NONE && player != 0x7f000000u && keep != kja_input02::none)
                carry_selection.put(1u, keep, droid_items);
            carry_pending = true;
        }
        droid_items.values.clear();
        player = pid;
        area = aid;
        ++epoch;
        busy_ms = 0;
        wheel.list({}, epoch);
        hud_cast_at = hud_refused_at = 0;
        watch.active = false;
    }
    kja_heal01::tick(on, pause, pid, aid); // receipts only; never clears or replays a cast
    if (!pause) busy_ms = dt >= busy_ms ? 0 : busy_ms - uint32_t(dt);
    // Same polled watchdog as Mouse2.
    if (!on)
        watch.active = false;
    else if (kja_throw::watch_poll(watch, pause)) {
        busy_ms = 0;
        KJA_THROW_LOG(
            "INPUT02 cast spell=%u target=%08x refused: native cast never started seq=%u head=0x%X (0x11 range/LOS re-check, 0x1e wait, 0x01 move); player actions cleared",
            watch.spell, watch.target, watch.seq, watch.head);
    }
    if (!on) {
        if (held.active) hold_end("cancelled", "context", ms);
        wheel.step(total, false, ms);
        kja_wheel_text::enabled = false;
        return;
    }
    if (faulted) return;
    if (!kja_force_tiers_native::prepare()) {
        ward.stop();
        wheel.list({}, epoch);
        return;
    }
    std::vector<uint32_t> ids;
    if (!acquired(ids, player)) {
        ward.stop();
        faulted = true;
        KJA_THROW_LOG("INPUT02 fault where=learned_list");
        return;
    }
    std::vector<kja_playdroid::Item> current_items;
    if (!kja_playdroid_native::collect(player, current_items)) {
        ward.stop();
        faulted = true;
        KJA_THROW_LOG("PLAYDROID01 item enumeration fault");
        return;
    }
    droid_items.update(std::move(current_items));
    log_entries();
    auto slots = kja_force_tiers_native::compose(ids);
    if (kja_playdroid_native::controlled())
        for (auto id : ids)
            if (std::find(slots.begin(), slots.end(), id) == slots.end()) slots.push_back(id);
    if (radial_list) radial_list(ids, slots, pid, aid, epoch); // FORCEWHEEL50 retains learned lower tiers
    for (const auto& item : droid_items.values) slots.push_back(item.key);
    wheel.list(std::move(slots), epoch);
    if (carry_pending && !wheel.ids.empty()) {
        carry_pending = false; // (was: only in the change tick, per area only)
        const auto remembered = droid_selection.get(player, droid_items);
        if (std::find(wheel.ids.begin(), wheel.ids.end(), remembered) != wheel.ids.end())
            wheel.selected = remembered;
        else {
            const auto carried = carry_selection.get(1u, droid_items);
            if (carried != ~0u && std::find(wheel.ids.begin(), wheel.ids.end(), carried) != wheel.ids.end()) {
                wheel.selected = carried;
                KJA_THROW_LOG("FWHEEL55 kept spell=%u player=%08x area=%08x", display_spell(carried), player, area);
            }
        }
    }
    if (radial_enabled && radial_enabled()) {
        wheel.last_total = total;
        wheel.remainder = 0;
    }
    const int steps = kja_hud03::wheel_steps(wheel.active, wheel.remainder, wheel.last_total, total); // Signed notches
    const bool scrolled = wheel.step(total, true, ms);
    const bool picked = radial_choose && radial_choose(wheel, pid, aid, epoch);
    const bool changed = scrolled || picked;
    if (changed) {
        hud_steps = steps;
        hud_scroll_position += steps;
        ++hud_scroll_serial;
        hud_refused_at = 0;
    }
    // No foe under the crosshair -> first cone candidate the selected power can affect, else the best-angle one (its
    // refusal stays honest). Rank is 1-based; 0 = none eligible. A foe selection never gets here.
    const uint32_t cone_total = target == 0x7f000000u ? (cone_n < KJA_CB_ENTITIES ? cone_n : KJA_CB_ENTITIES) : 0;
    uint32_t cone_rank = 0;
    if (cone_total) {
        for (uint32_t i = 0; i < cone_total; ++i)
            if (eligible(wheel.selected, cone_ids[i])) {
                cone_rank = i + 1;
                break;
            }
        target = cone_ids[cone_rank ? cone_rank - 1 : 0];
    }
    // The root's edge for a freed held cast keeps the held power and target (crosshair / cone ignored).
    const int ward_rank = ward_host && std::find(ids.begin(), ids.end(), wheel.selected) != ids.end()
                              ? (wheel.selected == 306u   ? 1
                                 : wheel.selected == 307u ? 2
                                                          : 0)
                              : 0;
    const bool ward_selected = wheel.selected == 306u || wheel.selected == 307u;
    if (ward_selected) cast_edge = false; // Ward consumes a physical F edge.
    const bool hold_fire = cast_edge && hold_synthetic;
    hold_synthetic = false;
    if (hold_fire) {
        if (!held.active || held.epoch != epoch || held.key != wheel.selected || changed) {
            hold_end("cancelled", held.epoch != epoch ? "actor_or_area" : "wheel", ms);
            cast_edge = false;
        } else
            target = held.target;
    } else if (cast_edge && held.active && (held.key != wheel.selected || held.target != target || held.epoch != epoch))
        hold_end("cancelled", "new_press", ms);
    const bool quick_fire = quick_due(pid, aid) && !hold_fire; // A quick-slot power replaces the wheel pick this tick
    const uint32_t quick_spell = quick.spell;
    quick.spell = ~0u;
    if (quick_fire) {
        cast_edge = true;
        if (cone_total) {
            cone_rank = 0;
            for (uint32_t i = 0; i < cone_total; ++i)
                if (eligible(quick_spell, cone_ids[i])) {
                    cone_rank = i + 1;
                    break;
                }
            target = cone_ids[cone_rank ? cone_rank - 1 : 0];
        }
        KJA_THROW_LOG("QUICKLIVE60 quick-slot cast spell=%u target=%08x route=f_path", quick_spell, target);
    }
    if (!inspect(quick_fire ? quick_spell : wheel.selected, target, on, shown)) {
        ward.stop();
        faulted = true;
        KJA_THROW_LOG("INPUT02 fault where=cast_check");
        return;
    }
    if (cast_edge && shown.spell == 32)
        KJA_THROW_LOG(
            "DOMINIONGROUND261 target wheel_epoch=%u player=%08x area=%08x aim=%08x resolved=%08x cone_rank=%u cone_count=%u buffered=%d gate=%s",
            epoch, pid, aid, target, shown.target, cone_rank, cone_total, int(hold_fire),
            kja_input02::reason(shown.refusal));
    if (ward_host && !pause && weapon_swap_in_grip_group && (cast_edge || equip_grip_input.pending)) {
        const auto request = kja_grip_equip::Request{epoch, pid, shown.target, shown.spell};
        const bool eligible = !shown.from_item && kja_grip_equip::steerable(shown.spell) &&
                              shown.refusal == kja_input02::Refusal::ok && !changed && !changed_actor &&
                              !duelfx02_buffer_cast();
        const bool was_pending = equip_grip_input.pending;
        const auto* captured =
            was_pending && request == equip_grip_input.request ? &equip_grip_input.captured : nullptr;
        const auto probe = eligible && forcefix02_down && !hold_fire
                               ? weapon_swap_in_grip_group(shown.spell, shown.target, pid, aid, captured)
                               : kja_grip_equip::Probe{};
        using GripOutcome = kja_grip_equip::Outcome;
        const auto outcome = equip_grip_input.poll(request, cast_edge, forcefix02_down, eligible, probe, ms);
        if (outcome == GripOutcome::dispatch) {
            if (was_pending && !cast_edge && observe_resume) observe_resume(observe_context);
            cast_edge = true;
        } else if (outcome == GripOutcome::wait || outcome == GripOutcome::expired || outcome == GripOutcome::cancel) {
            cast_edge = false;
        }
        if (was_pending != equip_grip_input.pending)
            KJA_THROW_LOG("GRIPEQUIP209 input spell=%u target=%08x stage=%s switches=%u", shown.spell, shown.target,
                          equip_grip_input.pending          ? "wait_for_weapon"
                          : cast_edge                       ? "dispatch"
                          : outcome == GripOutcome::expired ? "expired"
                                                            : "cancel",
                          equip_grip_input.captured.switches.count);
    }
    if (ward_rank && ward.press(ward_rank, ms,
                                shown.refusal == kja_input02::Refusal::ok && shown.cost == 0 && shown.hp_cost == 0 &&
                                    !duelfx02_buffer_cast())) {
        cast_spell = shown.spell;
        cast_target = pid;
        cast_self = true;
        hud_cast_at = ms;
        hud_cast_spell = shown.key;
        hud_refused_at = 0;
        KJA_THROW_LOG("FORCEFIX08 input power=ward accepted=1 spell=%u actor=%08x fp_cost=0 hp_cost=0", shown.spell,
                      pid);
    }
    // A real F press during a duel exchange is held (newest press only) and fired through the freed-hold edge when the
    // exchange ends; dropped when older than duelfx01_duration_ms + duel13n2_replay_ms. Nothing is dispatched during
    // the exchange.
    if (quick_fire && cast_edge && duelfx02_buffer_cast()) {
        cast_edge = false; // Never buffered under the wheel pick
        KJA_THROW_LOG("QUICKLIVE60 quick-slot cast spell=%u dropped: duel exchange", quick_spell);
    }
    if (cast_edge && !hold_fire && !quick_fire && duelfx02_buffer_cast()) {
        held = HeldCast{true, wheel.selected, target, epoch, ms, ms + duelfx02_buffer_window_ms()};
        duel_hold = true;
        cast_edge = false;
        KJA_THROW_LOG(
            "DUEL13N2 buffer term=player_force_cast spell=%u target=%08x window_ms=%u verdict=held_until_exchange_end",
            display_spell(wheel.selected), target, duelfx02_buffer_window_ms());
    }
    if (cast_edge) {
        if (cone_total && !shown.self && !hold_fire)
            KJA_THROW_LOG("FTGT01 cone pick spell=%u target=%08x rank=%u of %u", shown.spell, target, cone_rank,
                          cone_total);
        const bool accepted = shown.refusal == kja_input02::Refusal::ok && dispatch(shown);
        // A busy refusal is held, not dropped (a freed hold that raced back to busy keeps its deadline).
        const uint32_t hold_duration =
            paid_throw_busy() && cast_hold_ms && shown.route != kja_throwfix01::Route::live_throw
                ? std::max(cast_hold_ms, uint32_t(kja_throwfix02::flight_ms))
                : cast_hold_ms;
        const bool hold_now = !accepted && hold_duration && shown.refusal == kja_input02::Refusal::busy &&
                              !shown.from_item && (!hold_fire || GetTickCount64() < held.until) &&
                              !quick_fire; // No hold under the wheel pick
        if (hold_fire && !hold_now)
            hold_end(accepted ? "fired" : "dropped", accepted ? "freed" : kja_input02::reason(shown.refusal), ms);
        else if (!hold_fire && held.active && !hold_now)
            hold_end(accepted ? "fired" : "dropped", accepted ? "pressed" : kja_input02::reason(shown.refusal), ms);
        if (hold_now && !hold_fire) {
            if (held.active)
                held.until = ms + hold_duration;
            else {
                held = HeldCast{true, wheel.selected, target, epoch, ms, ms + hold_duration};
                KJA_THROW_LOG("TAME13N busy hold armed spell=%u target=%08x hold_ms=%u", shown.spell, target,
                              hold_duration);
            }
        }
        if (hold_now) {
        } else if (!accepted) {
            if (!(shown.from_item && kja_droidwheel::uses_refusal(shown.item) &&
                  shown.refusal == kja_input02::Refusal::cost))
                feedback(shown.refusal);
            wheel.shown = ms;
            hud_refusal = shown.refusal;
            hud_refused_at = ms;
        } else {
            hud_cast_at = ms;
            hud_cast_spell = shown.key;
            hud_refused_at = 0;
            ::kja_castwindow50::player_cast_at = GetTickCount64();
            ::kja_castwindow50::spell = shown.spell;
        }
        KJA_THROW_LOG(
            "INPUT02 cast spell=%u target=%08x result=%s reason=%s dist=%.2f range=%.2f code=%s route=%s fp_quote=%d hp_quote=%d",
            shown.spell, shown.target, accepted ? "accepted" : "refused", kja_input02::reason(shown.refusal),
            double(shown.dist_m), double(shown.range_m), shown.code,
            kja_force_tiers_native::is_throw(shown.spell)                ? "round_queue"
            : !shown.from_item && shown.self && kja_heal01::self_actions ? "self_append"
                                                                         : "direct_actions",
            shown.cost, shown.hp_cost);
    } else if (held.active && duel_hold &&
               (duelfx02_buffer_cast() || ms >= held.until)) { // Wait for the exchange end; expire quietly
        if (ms >= held.until) hold_end("expired", "duel_window", ms);
    } else if (held.active) { // Poll the held cast; once inspect stops saying busy the root's next edge fires it
        Entry e;
        if (changed || held.epoch != epoch || held.key != wheel.selected)
            hold_end("cancelled", held.epoch != epoch ? "actor_or_area" : "wheel", ms);
        else if (!inspect(held.key, held.target, on, e))
            hold_end("dropped", "inspect_fault", ms);
        else if (e.refusal == kja_input02::Refusal::ok)
            hold_synthetic = true;
        else if (e.refusal != kja_input02::Refusal::busy) {
            feedback(e.refusal);
            wheel.shown = ms;
            hud_refusal = e.refusal;
            hud_refused_at = ms;
            hold_end("dropped", kja_input02::reason(e.refusal), ms);
        } else if (ms >= held.until) {
            wheel.shown = ms;
            hud_refusal = e.refusal;
            hud_refused_at = ms;
            hold_busy_at = ms;
            hold_end("expired", "busy", ms);
        }
    }
    if (changed)
        KJA_THROW_LOG("INPUT02 wheel spell=%u count=%u fp=%d hp=%d castable=%d", shown.spell,
                      unsigned(wheel.ids.size()), shown.cost, shown.hp_cost, shown.refusal == kja_input02::Refusal::ok);
    { // Selector bar: neighbours, slide direction, refusal note.
        static uint32_t last_sel = kja_input02::none;
        const size_t n = wheel.ids.size();
        size_t i = 0;
        for (; i < n && wheel.ids[i] != wheel.selected; ++i) {}
        kja_wheel_text::cur_id = i < n ? wheel.ids[i] : 0xffffffffu;
        kja_wheel_text::prev_id = (n > 1 && i < n) ? wheel.ids[(i + n - 1) % n] : 0xffffffffu;
        kja_wheel_text::next_id = (n > 1 && i < n) ? wheel.ids[(i + 1) % n] : 0xffffffffu;
        if (n > 1 && i < n) {
            strcpy_s(kja_wheel_text::prev_name, names.get(wheel.ids[(i + n - 1) % n], epoch));
            strcpy_s(kja_wheel_text::next_name, names.get(wheel.ids[(i + 1) % n], epoch));
        } else {
            kja_wheel_text::prev_name[0] = 0;
            kja_wheel_text::next_name[0] = 0;
        }
        if (wheel.selected != last_sel) {
            size_t j = 0;
            for (; j < n && wheel.ids[j] != last_sel; ++j) {}
            kja_wheel_text::dir = (j < n && i < n) ? ((i == (j + 1) % n) ? 1 : -1) : 0;
            kja_wheel_text::slide_ms = ms;
            last_sel = wheel.selected;
        }
        strcpy_s(kja_wheel_text::note, shown.from_item && kja_droidwheel::uses_refusal(shown.item) &&
                                               shown.refusal == kja_input02::Refusal::cost
                                           ? "No uses remaining"
                                           : friendly(shown.refusal));
    }
    kja_wheel_text::enabled = true;
    kja_wheel_text::changed = wheel.shown;
    kja_wheel_text::castable = shown.refusal == kja_input02::Refusal::ok && !yielding();
    if (shown.from_item)
        kja_droidwheel::caption(kja_wheel_text::text, sizeof(kja_wheel_text::text), shown.name,
                                shown.item); // Same text, one rule
    else if (shown.hp_cost)
        sprintf_s(kja_wheel_text::text, "%.180s  %d FP + %d HP", shown.name, shown.cost, shown.hp_cost);
    else
        sprintf_s(kja_wheel_text::text, "%.180s  %d FP", shown.name, shown.cost);
}
}
