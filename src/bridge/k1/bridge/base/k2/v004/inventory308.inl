// Included inside beam294. The inventory pays. The equipped projector supplies the nozzle. Neither is borrowed from a
// different creature or another slot.
namespace tn = kja_testkit_native;
constexpr char stunTag[] = "sb294_stun";

uintptr_t itemObject(uint32_t id) {
    __try {
        const auto server = kja_item_native::server();
        return server && id && id != tn::invalid_object ? kja_item_native::resolve(server, id, true) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("STUN308 item lookup");
        return 0;
    }
}

bool itemTag(uintptr_t it) {
    const auto tag = kja_item_native::field<tn::ExoStr>(it, 0x28);
    return tag.c && tag.len == sizeof(stunTag) - 1 && !memcmp(tag.c, stunTag, sizeof(stunTag));
}

// A complete, bounded walk distinguishes absence from a failed cursor, an ambiguous second device or a foreign object
// in the repository.
bool carried(kja_enemy::Runtime& rt, const tn::Vm& vm, uint32_t actor, uint32_t& found) {
    found = 0;
    uint32_t seen[128]{};
    __try {
        for (unsigned n = 0; n <= std::size(seen); ++n) {
            uint32_t id = 0;
            if (!rt.npcr_inventory_next(vm, actor, n == 0, id) || tn::depth(vm) != 0 || !id) return false;
            if (id == tn::invalid_object) return true;
            if (n == std::size(seen) || std::find(seen, seen + n, id) != seen + n) return false;
            seen[n] = id;
            const auto it = itemObject(id);
            if (!it || kja_item_native::field<uint32_t>(it, 0x14) != id) return false;
            if (!itemTag(it)) continue;
            if (found || !rt.npcr_carries(vm, actor, id) || tn::depth(vm) != 0) return false;
            found = id;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("STUN308 repository");
    }
    return false;
}

uintptr_t nozzle(kja_enemy::Runtime& rt, uint32_t actor, uint32_t* id = nullptr) {
    if (!bhgear02_host::enabled || bhgear02_host::fault || nat::faulted || bhgear02_host::devices[2].base != 115 ||
        bhgear02_host::devices[2].feat != 272 || bhgear02_host::devices[1].feat != 271)
        return 0;
    bhgear02_host::Worn worn{};
    if (!bhgear02_host::sample(actor, rt.area, worn) || worn.left != bhwire::Flame || !worn.flameItem) return 0;
    // BHGEAR proves the fitted chassis. Its fuel and Cast Spell property belong to the flame owner. A different exact
    // item pays for the stun.
    __try {
        const auto body = nat::creature(actor);
        const auto it = itemObject(worn.flameItem);
        if (!it || !body || rt.hk47_slot(body, 128) != it ||
            kja_item_native::field<uint32_t>(it, 0x14) != worn.flameItem)
            return 0;
        if (id) *id = worn.flameItem;
        return it;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("STUN308 nozzle");
        return 0;
    }
}

// A write requires a newly appeared, unique tag in this actor's repository.
bool noDrop(uintptr_t it, bool fresh) {
    __try {
        if (!it || !itemTag(it) || kja_item_native::field<uint32_t>(it, 0x0c) != 115 ||
            (kja_item_native::field<uint32_t>(it, 0x2cc) & 0xffffu) != 1)
            return false;
        volatile uint32_t& flags = kja_item_native::field<uint32_t>(it, 0x2c8);
        const auto wanted = kja_npcr::without_drop(flags);
        if (fresh) flags = wanted;
        return flags == wanted;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("STUN308 drop flag");
        return false;
    }
}

BetaDevice device(kja_enemy::Runtime& rt, uint32_t actor) {
    // Preserve the prepared NEXT294 left-wrist loadout.
    const auto worn = wornDevice(rt, actor);
    if (worn.id) return worn;
    if (!bhgear02_host::enabled || bhgear02_host::fault || nat::faulted || !nozzle(rt, actor)) return {};
    tn::Vm vm{};
    uint32_t id = 0;
    if (tn::open(vm) != tn::Open::ok || !carried(rt, vm, actor, id) || !id) return {};
    for (const auto& spawn : consolefix3_spawns)
        if (spawn.id == actor && spawn.area == rt.area && spawn.identity == nat::creature(actor) &&
            (spawn.stunLoadRejected == tn::invalid_object || spawn.stunLoadRejected == id))
            return {};
    const auto it = itemObject(id);
    return noDrop(it, false) ? inspect(rt, actor, it, 0) : BetaDevice{};
}

bool sameOutlet(kja_enemy::Runtime& rt, uint32_t actor, const Lease& lease) {
    uint32_t id = 0;
    return lease.device.slot || (nozzle(rt, actor, &id) == lease.outlet && id && id == lease.outletId);
}

bool debit(kja_enemy::Runtime& rt, uint32_t actor, const Lease& lease, uint16_t& after) {
    if (!betaPay(rt, actor, lease.device, after)) return false;
    if (lease.device.slot) return true;
    tn::Vm vm{};
    return lease.body == nat::creature(actor) && itemObject(lease.device.id) == lease.itemBody &&
           tn::open(vm) == tn::Open::ok && rt.npcr_carries(vm, actor, lease.device.id) && tn::depth(vm) == 0;
}
