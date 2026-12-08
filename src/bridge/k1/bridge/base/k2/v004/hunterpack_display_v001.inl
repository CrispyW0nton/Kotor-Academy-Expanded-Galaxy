// Included after the combat fit and renderer declarations. Display-only packs never supply ready/acknowledgments or
// inventory actions.
uintptr_t displayScene(uintptr_t gob) {
    if (!gob) return 0;
    __try {
        return *reinterpret_cast<const uintptr_t*>(gob + 0x94);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

PackDisplayKey displayEvidence(kja_enemy::Runtime& rt, uint32_t actor) {
    if (!native_enabled || !betaEnabled || !bhgear02_host::enabled || bhgear02_host::fault || !actor ||
        actor == nat::OBJECT_INVALID || actor == rt.player || !rt.area || rt.area == nat::OBJECT_INVALID ||
        !hn::guard())
        return {};
    __try {
        const auto c = nat::creature(actor);
        if (!c || nat::field<uint32_t>(c, 0x90) != rt.area || kja_cb_native::hp(c) <= 0 ||
            companionkit181::forbid_flight(actor))
            return {};
        const auto inventory = nat::field<uintptr_t>(c, 0x1150);
        const auto stats = nat::field<uintptr_t>(c, 0x1198);
        DWORD rejected = 0;
        if (!inventory || !stats ||
            bhgear02_host::readSlot(inventory, stats, 1024, rejected,
                                    companionkit181::identify(actor) != companionkit181::Role::None) != 1)
            return {};
        const auto belt = rt.hk47_slot(c, 1024);
        const auto body = mdjet13s1::body_now(actor);
        if (!belt || !hn::body_ok(body) || !kja_mandjet50::allows(rt.module, rt.player, actor, c)) return {};
        const auto id = nat::field<uint32_t>(belt, 0x14);
        return {actor, rt.area, module_rt.visit, id, c, belt, body, displayScene(body)};
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
}

bool currentDisplay(kja_enemy::Runtime& rt, const Pack& p) {
    return p.display.same(displayEvidence(rt, p.display.actor)) && current(p);
}

bool ownedDisplayChild(Pack& p, uintptr_t child) {
    if (!p.display.valid() || !p.registry.mine(p.body, child) || !packScene(p.body, child)) return false;
    return usablePackChild(p, child);
}

void suspendDisplay(Pack& p) {
    if (!p.display.valid() || p.displayOnly) return;
    markPackReady(p, false);
    resetPackCombat(p);
    const bool power = p.thrust;
    p.displayOnly = true;
    ++packstall241::counts.parked;
    if (power && p.fit) {
        hc::Socket socket{};
        socket.ok = true;
        socket.hook = p.fit->hook;
        socket.trs = p.fit->mount;
        if (bindPack(p, socket, p.fit->idle, p.fit->thrust, false))
            setThrust(p, false);
        else
            p.thrust = false;
    }
    const auto child = p.registry.rec[0].child;
    log("PACKVIS242 park actor=%08x area=%08x visit=%u belt=%08x body=%p child=%p power=0 ready=0", p.display.actor,
        p.display.area, p.display.visit, p.display.beltId, reinterpret_cast<void*>(p.body),
        reinterpret_cast<void*>(child));
}

void beginPackFrame(kja_enemy::Runtime& rt, bool world) {
    for (auto& p : packs.entries) {
        p.combatSlot = -1;
        if (!p.display.valid()) continue;
        if (world && currentDisplay(rt, p)) continue;
        clear(p, world && p.display.area == rt.area && p.display.visit == module_rt.visit && current(p));
    }
    for (auto& slot : packs.slots) slot = nullptr;
}

Pack* selectPack(unsigned slot, const CombatFit* fit, const PackDisplayKey& key) {
    if (!fit || !key.valid()) return nullptr;
    Pack* empty = nullptr;
    for (auto& p : packs.entries) {
        if (p.display.same(key)) {
            if (p.combatSlot != -1) return nullptr;
            p.combatSlot = int(slot);
            return packs.slots[slot] = &p;
        }
        if (!empty && !p.display.valid() && !p.body) empty = &p;
    }
    if (!empty) return nullptr;
    empty->display = key;
    empty->combatSlot = int(slot);
    return packs.slots[slot] = empty;
}

void endPackFrame(kja_enemy::Runtime& rt, bool world) {
    for (auto& p : packs.entries) {
        if (p.combatSlot != -1 || !p.display.valid()) continue;
        if (world && p.body && currentDisplay(rt, p))
            suspendDisplay(p);
        else
            clear(p, false);
    }
}

void clearDisplayForClassic(uint32_t actor, uintptr_t creature, uintptr_t body, uint32_t area, uint32_t belt) {
    auto& rt = kja_enemy::runtime;
    const auto key = displayEvidence(rt, actor);
    if (!key.valid() || key.creature != creature || key.body != body || key.area != area || key.beltId != belt) return;
    for (auto& p : packs.entries)
        if (p.display.same(key) && p.displayOnly) {
            clear(p, current(p));
            return;
        }
}
