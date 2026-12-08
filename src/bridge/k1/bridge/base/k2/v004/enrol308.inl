namespace template308 {
// Own this resource lease and its quarantine. Other feature owners keep their own fault state. The inherited reader
// verifies attachment and demand counts.
bool fault = false;
bool& resource_fault() {
    return fault;
}
#include "resource_lease_native_RESLEASE01_v001.inl"
constexpr kja_sbr2_resources::Resource uti{stunTag, 2025, 1039,
                                           "7a1f4e537c469f39c32fcb535b03d26c17a4492f66be247862a235a084cce288"};

bool readPinned(Lease& lease, unsigned char (&bytes)[uti.size]) {
    __try {
        for (const auto& pin : kja_sbr2_resources::pins)
            if (memcmp(reinterpret_cast<const void*>(pin.address), pin.bytes, pin.size)) return false;
        if (!acquire(lease, uti)) return false;
        reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t, void*)>(0x711200)(lease.resource, uti.size, bytes);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        return false;
    }
}

bool matches() {
    Lease lease{};
    unsigned char bytes[uti.size]{};
    const bool got = readPinned(lease, bytes);
    const bool closed = close(lease);
    return got && closed && !fault && kja_sbr2_resources::sha256_hex(bytes, sizeof(bytes)) == uti.sha;
}
}

bool foundryHunter(const Consolefix3Spawn& spawn, const char* module, const char* tag) {
#ifdef KJA_LEVELPICK_K1
    if (bhgear02_host::profile != 3 || (_stricmp(module, "tar_m02ae") && _stricmp(module, "kja_foundry"))) return false;
#else
    if (bhgear02_host::profile != 2 || (_stricmp(module, "351nar") && _stricmp(module, "kja_foundry"))) return false;
#endif
    if (spawn.module != module || _stricmp(spawn.resref.c_str(), tag)) return false;
    if (!_stricmp(tag, "br02_bendak") || !_stricmp(tag, "tm02_calo")) return true;
    for (const auto& row : kja_bhkitbeta::foundry)
        if (!_stricmp(row.tag, tag)) return true;
    return false;
}

bool grantReady(kja_enemy::Runtime& rt, unsigned i, const kja_calo::Host& permit, uint64_t stamp, uint64_t frequency) {
    const auto& g = rt.slot[i].grant;
    if (g.object_id == rt.player || kja_companion_native::member(g.object_id) ||
        !seatOwns(rt, i, permit, stamp, frequency) || !nat::is_enemy(rt.player, g.object_id) ||
        !nat::is_enemy(g.object_id, rt.player) || rt.nm_slot >= 0 || rt.devices08.pending.active ||
        betaLeases[i].ticket.attack || active(leases[i].reply.stage) || mountedWrist::seats[i].motion ||
        !mountedWrist::offered(i, kja_calo::Stun, false) || !mountedWrist::offered(i, kja_calo::Flame, false) ||
        nat::queued(nat::creature(g.object_id), 0x2e) || nat::faulted)
        return false;
    kja_loadout load{};
    if (!nat::loadout(g.object_id, load) || !load.right.object_id || load.right.object_id == KJA_ITEM_NONE ||
        (!kja_blaster::ranged(load.right.weapon_class) && !rt.npcr_melee_class(load.right.weapon_class)))
        return false;
    const auto c = nat::creature(g.object_id);
    __try {
        const auto stats = c ? kja_item_native::field<uintptr_t>(c, 0x1198) : 0;
        return stats && nozzle(rt, g.object_id) && bhgear02_host::learned(stats, 2, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("STUN308 enrolment");
        return false;
    }
}

void enrol(kja_enemy::Runtime& rt, unsigned i, const kja_calo::Host& permit, uint64_t stamp, uint64_t frequency) {
    if (!consolefix3_enabled) return;
    const auto actor = rt.slot[i].grant.object_id;
    for (auto& spawn : consolefix3_spawns) {
        if (!actor || spawn.id != actor || spawn.stunLoadAttempted || !spawn.reported || !spawn.bound ||
            !spawn.placed || spawn.classic || spawn.neutral || spawn.player_team || spawn.faction != 1 ||
            spawn.area != rt.area || spawn.actor != rt.player || !spawn.identity ||
            spawn.identity != nat::creature(actor) || spawn.actor_identity != nat::creature(rt.player))
            continue;
        if (spawn.pending != "none" && spawn.pending != "ENEMY01_CREATURE02_live_grant") continue;
        const auto incarnation = spawn.identity;
        char tag[32]{};
        kja_companion_native::tag(actor, tag);
        if (!foundryHunter(spawn, rt.module, tag) || !grantReady(rt, i, permit, stamp, frequency) ||
            !console02_active())
            return;
        tn::Vm vm{};
        if (tn::open(vm) != tn::Open::ok || tn::depth(vm) != 0) return;
        // The native creation record survives combat-seat churn and is erased on load. An old save can use its existing
        // item but cannot refill it.
        spawn.stunLoadAttempted = true;
        uint32_t prior = 0;
        if (!template308::matches() || spawn.id != actor || spawn.identity != incarnation ||
            nat::creature(actor) != incarnation || !grantReady(rt, i, permit, kja::now(), frequency) ||
            tn::open(vm) != tn::Open::ok || !carried(rt, vm, actor, prior) || prior ||
            !rt.npcr_native_pinned(vm, 31, 0x66f480, "\x55\x8b\xec\x6a\xff\x68\xeb\x9d"))
            return;
        tn::ItemInfo created{};
        spawn.stunLoadRejected = tn::invalid_object;
        const bool returned = tn::create(vm, stunTag, actor, 1, true, created) && created.valid && created.id;
        if (tn::depth(vm) != 0 || nat::creature(actor) != incarnation || spawn.id != actor ||
            spawn.identity != incarnation) {
            log("STUN308 create unconfirmed actor=%08x gen=%u", actor, permit.key.generation);
            return;
        }
        // If the VM lost its return, reconcile only a unique newly appeared tag in the same repository. Quarantine it
        // and clear its drop bit; never treat an ambiguous create as a successful grant or recreate the item.
        uint32_t readback = 0;
        const bool observed = carried(rt, vm, actor, readback) && readback;
        if (!observed || !rt.npcr_carries(vm, actor, readback)) {
            log("STUN308 create unresolved actor=%08x gen=%u", actor, permit.key.generation);
            return;
        }
        const auto id = readback;
        spawn.stunLoadRejected = id;
        const auto item = itemObject(id);
        const bool protectedItem = noDrop(item, true);
        const auto proof = protectedItem ? inspect(rt, actor, item, 0) : BetaDevice{};
        const bool confirmed = returned && created.id == id;
        if (!confirmed || proof.id != id || proof.uses != 3) {
            const bool cleanup = confirmed && protectedItem && rt.npcr_discard_new_sidearm(vm, actor, id);
            log("STUN308 grant refused actor=%08x item=%08x nondrop=%d cleanup_queued=%d", actor, id,
                int(protectedItem), int(cleanup));
            return;
        }
        spawn.stunLoadRejected = 0;
        log("STUN308 grant actor=%08x gen=%u epoch=%u tag=%s item=%08x uses=3 drop=0", actor, permit.key.generation,
            permit.key.epoch, tag, created.id);
        return;
    }
}
