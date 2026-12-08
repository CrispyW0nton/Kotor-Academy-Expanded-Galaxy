// Included at JR01 game-thread adapter boundary after bhgear02_host_v001.inl.
#include "companionkit181_policy.h"

namespace companionkit181 {
namespace vm = kja_testkit_native;
namespace nat = kja_enemy_native;
namespace globals = kja_sabergui_native;

bool enabled = false;
uint64_t next = 0;
void configure(const wchar_t* ini) {
    enabled = GetPrivateProfileIntW(L"companionkit181", L"enabled", 0, ini) == 1;
}
uintptr_t party_table() {
    const auto server = kja_cb_native::server();
    const auto table = server ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x51c8d0)(server) : 0;
    // PARTY32 may detour the function entry, but the stock roster operand survives.
    return table && !memcmp(reinterpret_cast<const void*>(0x5fb09a), "\x3b\x44\x8a\x1c", 4) ? table : 0;
}
Role identify(uint32_t actor) {
    if (!enabled || !bhgear02_host::enabled || !actor || actor == Invalid || GetCurrentThreadId() != game_thread)
        return Role::None;
    const auto profile = role(bhgear02_host::profile);
    if (profile == Role::None) return profile;
    __try {
        const auto table = party_table();
        if (!table) return Role::None;
        // GetIsNPCPartyMember checks these roster IDs; native IsPartyMember checks the same roster-to-live-object
        // table. The controlled slot is independent of former PC order in the current three-member client list.
        const auto found = vm::at<unsigned>(table, 0);
        if (found > 3 || vm::at<uint32_t>(table, 0x1c + 4 * roster(profile)) != actor) return Role::None;
        int32_t members[3]{};
        for (unsigned i = 0; i < found; ++i) members[i] = vm::at<int32_t>(table, 8 + 4 * i);
        if (!member(profile, found, members, vm::at<int32_t>(table, 0x118))) return Role::None;
        char tag[32]{};
        kja_companion_native::tag(actor, tag);
        return !_stricmp(tag, profile == Role::Canderous ? "Cand" : "Mand") ? profile : Role::None;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return Role::None;
    }
}
bool forbid_flight(uint32_t actor) {
    return identify(actor) == Role::Canderous;
}
bool ai_owns(uint32_t actor) {
    const auto r = identify(actor);
    if (r == Role::None) return false;
    __try {
        const auto table = party_table();
        return table && vm::at<int32_t>(table, 0x118) != static_cast<int32_t>(roster(r));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool marker_write(const vm::Vm& v, const char* name, unsigned value) {
    int read = -1;
    return globals::vm_set_number(v, name, value) && globals::vm_get_number(v, name, read) && read == int(value);
}

bool use_feat(const vm::Vm& v, uintptr_t stats, uint32_t id, unsigned index) {
    return kja_blaster_native::has(stats, uint16_t(bhgear02_host::devices[index].feat)) ||
           kja_racial_native::LoadedStore{&v, stats, id}.add(uint16_t(bhgear02_host::devices[index].feat));
}

bool equip(const vm::Vm& v, uint32_t actor, uint32_t item, unsigned inv_index) {
    // Native ACTION 32 uses OBJECT_SELF. Restore the two context words and VM stack before any other feature runs.
    // Native equipment keeps old items.
    if (reinterpret_cast<const uintptr_t*>(v.table)[32] != 0x678700 ||
        memcmp(reinterpret_cast<const void*>(0x678700), "\x55\x8b\xec\x83\xec\x34\x89\x4d", 8) || vm::depth(v) != 0)
        return false;
    const auto mode = vm::at<uint32_t>(v.cmds, 4), self = vm::at<uint32_t>(v.cmds, 8);
    bool ok = false;
    __try {
        vm::at<uint32_t>(v.cmds, 4) = 1;
        vm::at<uint32_t>(v.cmds, 8) = actor;
        ok =
            vm::push_int(v, 1) && vm::push_int(v, int(inv_index)) && vm::push_object(v, item) && vm::run(v, 32, 3) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    vm::at<uint32_t>(v.cmds, 4) = mode;
    vm::at<uint32_t>(v.cmds, 8) = self;
    vm::restore(v, 0);
    return ok && vm::depth(v) == 0;
}

struct Pending {
    uint32_t actor = Invalid, area = Invalid;
    uintptr_t body = 0;
    unsigned index = 0;
    uint64_t expires = 0;
};
Pending pending{};

bool worn(const vm::Vm& v, uint32_t actor, const Device& device, uint32_t& id, bool& occupied) {
    if (!vm::in_slot(v, int(device.slot), actor, id)) return false;
    vm::ItemInfo info{};
    if (!vm::item(id, info)) return false;
    occupied = info.valid;
    const auto item = info.valid ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(vm::item_by_id_fn)(
                                       kja_cb_native::server(), id)
                                 : 0;
    const auto* tag = item ? vm::at<const char*>(item, 0x28) : nullptr;
    const auto& expected = bhgear02_host::devices[device.selector - 1];
    if (!tag || _stricmp(tag, device.item) || info.base != int(expected.base)) id = Invalid;
    return true;
}

void migrate(const vm::Vm& v, Role r, uint32_t actor, uint32_t area, uintptr_t body, uint64_t now) {
    const auto* name = marker(r);
    int saved = -1;
    if (!globals::vm_get_number(v, name, saved) || saved < 0 || !valid_marker(r, unsigned(saved))) return;
    if (unsigned(saved) == finished(r)) {
        pending = {};
        return;
    }
    nat::Facts f{};
    if (!nat::facts(actor, f, false) || f.area != area || f.hp <= 0 || f.commandable != 1 || f.scripted_queue ||
        f.dialog_owner != kja_npc_core::DIALOG_NONE || (f.head != kja_npc_core::HEAD_EMPTY && f.head != 0x3Du) ||
        f.combat_state)
        return; // 0x3D = following you
    unsigned state = unsigned(saved);
    if (!state) {
        if (!marker_write(v, name, Marker)) return;
        state = Marker;
    }
    const auto stats = vm::at<uintptr_t>(body, 0x1198);
    if (!stats) return;
    // Preserve the native prerequisite graph used by the HUD and Gear Use.
    for (unsigned index : {1u, 3u, 2u, 4u})
        if (!use_feat(v, stats, actor, index)) return;
    if (r == Role::Mandalore && !use_feat(v, stats, actor, 0)) return;
    if (pending.actor != actor || pending.area != area || pending.body != body) pending = {};

    for (unsigned i = 0; i < count(r); ++i) {
        if (state & equipped(i)) continue;
        const auto& device = devices[i];
        const auto& spec = bhgear02_host::devices[device.selector - 1];
        uint32_t item = Invalid;
        bool occupied = false;
        if (!worn(v, actor, device, item, occupied)) return;
        if (item != Invalid) {
            state |= offered(i) | equipped(i);
            if (!marker_write(v, name, state)) return;
            if (pending.index == i) pending = {};
            log("COMPANIONKIT181 equipped campaign=%u actor=%08x item=%08x slot=%u role=%u", bhgear02_host::profile,
                actor, item, device.slot, unsigned(r));
            continue;
        }
        if (pending.actor == actor) {
            if (now < pending.expires) return;
            // A queued operation whose native outcome stayed unconfirmed is left to the game's equipment menu. The
            // grant is never duplicated.
            state |= equipped(pending.index);
            pending = {};
            marker_write(v, name, state);
            return;
        }

        vm::ItemInfo gear{};
        if (!vm::possessed(v, actor, device.item, gear)) return;
        if (gear.valid && gear.base != int(spec.base)) return;
        if (!(state & offered(i))) {
            if (should_create(state, i, gear.valid) &&
                (!vm::create(v, device.item, actor, 1, true, gear) || !gear.valid || gear.base != int(spec.base)))
                return;
            state |= offered(i);
            if (!marker_write(v, name, state)) return;
        }
        if (!gear.valid || occupied) {
            // Leave an established loadout alone, and never replace a sold or spent kit.
            return void(marker_write(v, name, state | equipped(i)));
        }
        if (!equip(v, actor, gear.id, device.slot)) return;
        pending = {actor, area, body, i, now + 2200};
        return;
    }
}

void frame(bool stable, uint32_t controlled, uint32_t area) {
    if (!enabled || GetCurrentThreadId() != game_thread) return;
    if (!stable || !controlled || controlled == Invalid || !area || area == Invalid) {
        pending = {};
        return;
    }
    const auto now = GetTickCount64();
    if (now < next) return;
    next = now + 170;
    vm::Vm v{};
    if (vm::open(v) != vm::Open::ok || vm::depth(v) != 0 || !globals::globals_handlers(v)) return;
    __try {
        for (int n = 0; n < 3; ++n) {
            const auto actor = n ? kja_companion_native::member_raw(n) : controlled;
            const auto r = identify(actor);
            const auto body = r != Role::None ? nat::creature(actor) : 0;
            if (body) {
                migrate(v, r, actor, area, body, now);
                return;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        pending = {};
        enabled = false;
        vm::restore(v, 0);
        log("COMPANIONKIT181 native grant retired after exact-image exception");
    }
}
}
