// Included by bhgear02_host after TRACKROCKET243's queueWristRocket. All writes use that owner's one native wrist grant
// and launch path. The wrist gear refills by itself. Two rockets, one back every 10 s; eight bursts of flame, one back
// every 4 s. Only called while the JKA ordnance gate is open, so Classic keeps its rounds. Property cost 6 = one charge
// per use; the engine's own use count (0x603b50) divides the charges at item + 0x298. Never inside a throw: the launch
// path checks that exactly one charge was paid.
struct Wrist355 {
    uint32_t id = 0;
    uint16_t last = 0;
    uint64_t since = 0;
};
inline Wrist355 wrist355Slots[3];
inline uint64_t wrist355Key = 0;
void wrist355Refill(unsigned slot, uintptr_t device, uint32_t id, uint16_t& uses, int cap, uint64_t every) {
    const uint64_t now = GetTickCount64();
    if (GetAsyncKeyState('G') & 0x8001) wrist355Key = now;
    auto& s = wrist355Slots[slot];
    if (s.id != id || s.last != uses) {
        s = {id, uses, now};
        return;
    }
    if (int(uses) >= cap || now - s.since < every || now - wrist355Key < 2500) return;
    auto& charges = *reinterpret_cast<int*>(device + 0x298);
    if (charges < 0 || charges != int(uses)) return;
    ++charges;
    ++uses;
    s = {id, uses, now};
    log("WRIST355 refill item=%08x uses=%u cap=%d", id, unsigned(uses), cap);
}

bool ordnance243_row(uintptr_t body, uint16_t kind, uint32_t& item, uint16_t& count) {
    if (!enabled || fault) return false;
    if (kind == quick_ordnance::flame) {
        const auto inventory = kja_cb_native::field<uintptr_t>(body, 0x1150);
        const auto stats = kja_cb_native::field<uintptr_t>(body, 0x1198);
        DWORD rejected = 0, id = 0;
        DWORD rejected63 = 0,
              left63 = 0; // Only a left FLAME DEVICE beats the all-in-one flame; a shield no longer hides the row
        if (inventory && stats && learned(stats, 2, true) &&
            readSlot(inventory, stats, 0x80, rejected63, true, &left63) != bhwire::Flame)
            if (const auto all = allInOneWorn355(inventory)) {
                item = kja_cb_native::field<uint32_t>(all, 0x14);
                count = uint16_t(pools355(item).flame);
                return true;
            }
        if (!inventory || !stats || readSlot(inventory, stats, 0x80, rejected, true, &id) != bhwire::Flame || !id ||
            id == KJA_ITEM_NONE)
            return false;
        const auto device = ordnance_host::worn(inventory, 0x80);
        const auto property = device ? kja_enemy::runtime.ek04_item_property(device, 0) : 0;
        if (!property || kja_cb_native::field<uint16_t>(property, 0) != 10 ||
            kja_cb_native::field<uint16_t>(property, 2) != 332 || kja_cb_native::field<uint16_t>(property, 6) != 6)
            return false;
        const auto row = kja_item_native::row(332);
        if (!row || !kja_item_native::script_is(row, "kja_bhselect") ||
            !kja_enemy::runtime.hk_flame_uses({id, 0, 332, true}, count))
            return false;
        wrist355Refill(2, device, id, count, 8, 4000);
        item = id;
        return true;
    }
    if (!trackrocket243::hostEnabled || !quick_ordnance::hostedRocket(kind)) return false;
    const auto mode = kind == quick_ordnance::tracking ? trackrocket243::Mode::Tracking : trackrocket243::Mode::Normal;
    const auto worn = calokit01Worn(body, bhwire::Rocket, static_cast<uint32_t>(mode), true);
    if (!worn) return false;
    const auto id = kja_item_native::field<uint32_t>(worn, 0x14);
    if (!id || id == KJA_ITEM_NONE) return false;
    auto& runtime = kja_enemy::runtime;
    if (allInOne355(worn)) {
        const auto left = uint16_t(pools355(id).rocket);
        item = id;
        count = left ? left : 0xffffu;
        return true;
    }
    const auto property = runtime.ek04_item_property(worn, 0);
    if (!property) return false;
    const auto cost = kja_item_native::field<uint16_t>(property, 6);
    uint16_t uses = 0;
    // A zero count on a published hosted row means a native unlimited property.
    if (cost != 7 && cost != 13) {
        // Hosted settlement witnesses a one-charge debit for property cost 6.
        if (cost != 6) return false;
        const kja_e08::Item device{id, 0, kja_item_native::field<uint16_t>(property, 2), true};
        if (!runtime.hk_flame_uses(device, uses)) return false;
        wrist355Refill(kind == quick_ordnance::tracking ? 1u : 0u, worn, id, uses, 2, 10000);
        if (!uses) uses = 0xffffu; // finite zero, distinct from legacy unlimited.
    }
    item = id;
    count = uses;
    return true;
}

bool ordnance243_release(uint32_t actor, uint32_t area, uint32_t epoch, uint32_t item, bool tracking,
                         ordnance243::Aim aim, uint64_t edge) {
    if (!aim.valid() || !edge) return false;
    const auto mode = tracking ? trackrocket243::Mode::Tracking : trackrocket243::Mode::Normal;
    const auto direction = aim.forward();
    const bool offered =
        queueWristRocket(actor, area, epoch, item, mode, {direction.x, direction.y, direction.z}, edge);
    log("PLAYERGEAR256 release actor=%08x area=%08x epoch=%u item=%08x edge=%llu mode=%u offered=%d", actor, area,
        epoch, item, edge, unsigned(mode), int(offered));
    return offered;
}

void ordnance243_cancel(uint32_t actor, uint32_t area, uint32_t epoch) {
    if (!actor || !area || !epoch || !trackrocket243::hostEnabled) return;
    auto& channel = trackrocket243::channel();
    trackrocket243::FireRequest request{};
    if (channel.readFire(request) && request.host == GetCurrentProcessId() && request.actor == actor &&
        request.area == area && request.epoch == epoch)
        channel.postFire({});
}
