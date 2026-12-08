// Included inside kja_bhabil_classic. The existing native item queue owns the cast and animation. Only a witnessed
// commit can produce a new item effect.
struct PlayerJetCast {
    uintptr_t source = 0, action = 0, victim = 0;
    uint32_t actor = 0, target = 0, area = 0, epoch = 0, item = 0, ability = 0;
    bool paid = false, cancelled = false;
};
PlayerJetCast playerJetCast{};
bool playerJetDispatching = false;
uint64_t playerJetRecoverAt = 0;
uint32_t playerJetRecoveryActor = 0, playerJetRecoveryEpoch = 0;

unsigned playerJetAbility(uintptr_t source, uint32_t item, uint32_t property = 0) {
    auto& rt = kja_enemy::runtime;
    const auto inventory = field<uintptr_t>(source, 0x1150);
    const auto stats = field<uintptr_t>(source, 0x1198);
    if (!inventory || !stats) return 0;
    for (DWORD slot : {1024ul, 128ul, 256ul}) {
        const auto worn = rt.hk47_slot(source, slot);
        if (!worn || field<uint32_t>(worn, 0x14) != item) continue;
        DWORD rejected = 0;
        const auto ability = bhgear02_host::readSlot(inventory, stats, slot, rejected, true);
        if (!ability) return rejected ? 6u : 0u;
        if (ability == 1 && companionkit181::forbid_flight(field<uint32_t>(source, 4))) return 6u;
        const bool bolt57 =
            property && bhgear02_host::allInOne355(worn) &&
            int(property) == bhgear02_host::wristProperty355(worn, bhwire::Bolt); // The all-in-one's wrist blaster
        if (bolt57 && !bhgear02_host::learned(stats, 3, true)) return 6u;
        if (property && !bolt57 &&
            !(bhgear02_host::allInOne355(worn) &&
              int(property) == bhgear02_host::wristProperty355(worn, bhwire::Flame)))
            return 0;
        const auto prop = rt.ek04_item_property(worn, int(property));
        const auto row = prop && field<uint16_t>(prop, 0) == 10 ? kja_item_native::row(field<uint16_t>(prop, 2)) : 0;
        return row && kja_item_native::script_is(row, "kja_bhselect") ? (bolt57     ? unsigned(bhwire::Bolt)
                                                                         : property ? unsigned(bhwire::Flame)
                                                                                    : ability)
                                                                      : 6u;
    }
    return 0;
}

// The gear sits on the personal bar (K2 never lists worn gear against a target), so without a current attack target it
// takes the nearest enemy in sight and in range.
uint32_t nearest355(uint32_t id, uintptr_t source, const nat::Facts& from, unsigned ability) {
    const auto a = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(source);
    if (!a) return 0;
    const int count = field<int>(a, 0x198);
    const auto ids = field<uintptr_t>(a, 0x194);
    if (!ids || count <= 0 || count > 65536) return 0;
    uint32_t best = 0;
    float bestDistance = 1e30f;
    for (int i = 0; i < count; ++i) {
        const auto other = field<uint32_t>(ids, 4u * unsigned(i));
        const auto victim = other && other != id ? nat::creature(other) : 0;
        nat::Facts to{};
        if (!victim || !nat::is_enemy(other, id) || !safe(other, to)) continue;
        const float distance =
            policy::distance2(to.feet.x - from.feet.x, to.feet.y - from.feet.y, to.feet.z - from.feet.z);
        if (distance < bestDistance && target_ok(id, other, victim, from, ability)) {
            best = other;
            bestDistance = distance;
        }
    }
    return best;
}

// The worn all-in-one's property 4 runs kja_bh57b (spells.2da BH57B_ROCKET: K2 335, K1 336).
bool rocket57bProperty(uintptr_t source, uint32_t item) {
    const auto worn = kja_enemy::runtime.hk47_slot(source, 0x100u);
    if (!worn || field<uint32_t>(worn, 0x14) != item || !bhgear02_host::allInOne355(worn)) return false;
    const auto prop = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x604260)(worn, 4);
    const auto row = prop && field<uint16_t>(prop, 0) == 10 ? kja_item_native::row(field<uint16_t>(prop, 2)) : 0;
    return row && kja_item_native::script_is(row, "kja_bh57b");
}
// The queued 335 use runs natively (cast, throw, projectile); the host only watches the launch.
int rocket57bRun(uintptr_t source, uintptr_t action, uint32_t id, uint32_t item) {
    auto& r = rocket57b;
    if (!r.actor || r.source != source || r.action != action || r.actor != id || r.item != item ||
        !kja_item_runtime::original)
        return -1;
    if (playerJetDispatching) return 1;
    if (nativeClassicPaused()) return 1;
    auto& rt = kja_enemy::runtime;
    uintptr_t round = 0, afterRound = 0;
    const auto before = rt.hk47_cast_count(source, round);
    int result = 3;
    playerJetDispatching = true;
    __try {
        result = kja_item_runtime::original(source, action);
    } __finally {
        playerJetDispatching = false;
    }
    if (!r.cast && round && rt.hk47_cast_count(source, afterRound) == before + 1u && round == afterRound) {
        r.cast = before + 1u;
        r.launched = GetTickCount64();
        log("WRISTCLASSIC57B launch actor=%08x item=%08x target=%08x cast=%u (damage waits for the arrival)", id, item,
            r.target, r.cast);
    }
    if (result != 1 && result != 4) {
        r.source = 0;
        r.action = 0; // the use is over; the arrival keeps actor + target
        if (!r.cast) {
            log("WRISTCLASSIC57B dropped actor=%08x item=%08x target=%08x result=%d (no launch seen; arrival still counts until 12 s)",
                id, item, r.target, result);
        }
    }
    return result;
}
// Classic rocket: the queued 325 self use becomes property 4 at the target. -1 = keep the 325 instant path.
int rocket57bBegin(uintptr_t source, uintptr_t action, uint32_t id, uint32_t item, uint32_t target, uint32_t epoch) {
    if (!rocket57bOn || !target || target == policy::invalid) return -1;
    const bool has = rocket57bProperty(source, item),
               channel = kja::galaxy_travel204::installed && kja::galaxy_travel204::rocket57b;
    if (!has || !channel) {
        if (!rocket57bTold) {
            rocket57bTold = true;
            log("WRISTCLASSIC57B instant path actor=%08x item=%08x property57b=%d channel=%d (old item or no GetGlobalNumber hook)",
                id, item, int(has), int(channel));
        }
        return -1;
    }
    const auto oldProperty = field<uint32_t>(action, 0x3c), oldTarget = field<uint32_t>(action, 0x44);
    *reinterpret_cast<uint32_t*>(action + 0x3c) = 4u;
    *reinterpret_cast<uint32_t*>(action + 0x44) = target;
    rocket57b = {source, action, id, target, area, epoch, item, 0, GetTickCount64(), 0};
    playerJetRecoveryActor = id;
    playerJetRecoveryEpoch = epoch;
    playerJetRecoverAt = classicNow() + 10000;
    log("WRISTCLASSIC57B queue actor=%08x item=%08x target=%08x property=%u->4 target_param=%08x->%08x", id, item,
        target, oldProperty, oldTarget, target);
    return rocket57bRun(source, action, id, item);
}
// frame: the arrival applies the rocket; 12 s without one = no damage.
void rocket57bStep() {
    auto& r = rocket57b;
    if (!r.actor) return;
    const auto now = GetTickCount64();
    for (auto& h : hits57b) {
        if (!h.at) continue;
        const auto hit = h;
        h = {};
        if (hit.caster != r.actor || hit.target != r.target || hit.at < r.queued) {
            log("WRISTCLASSIC57B stray hit caster=%08x target=%08x pending=%08x/%08x", hit.caster, hit.target, r.actor,
                r.target);
            continue;
        }
        bool effect = false, pull = false;
        if (!fault && area == r.area && module_rt.epoch == r.epoch && nat::creature(r.actor) &&
            nat::creature(r.target)) {
            using namespace calokit01_native;
            effect = nativeImpact(r.actor, r.target, r.area, Rocket, false, &pull, r.cast, true, 0u);
        }
        log("WRISTCLASSIC57B impact actor=%08x target=%08x cast=%u flight_ms=%llu launch_seen=%d effect=%d", r.actor,
            r.target, r.cast, r.launched ? (unsigned long long)(hit.at - r.launched) : 0ull, int(r.cast != 0),
            int(effect));
        r = {};
        return;
    }
    if (now - r.queued > 12000) {
        log("WRISTCLASSIC57B no arrival actor=%08x target=%08x cast=%u (no damage)", r.actor, r.target, r.cast);
        r = {};
    }
}

int playerJetClassic(uintptr_t source, uintptr_t action, uint32_t id, uint32_t item, uint32_t property) {
    if (property == 4) return rocket57bRun(source, action, id, item); // The arrival rocket's own path (else native)
    if (property > 3 || !kja_item_runtime::original) return -1;       // Index 3 = the all-in-one's bolt (was > 1)
    auto& cast = playerJetCast;
    const bool owned = cast.source == source && cast.action == action && cast.actor == id && cast.item == item;
    if (!nativeClassicSelected() && !owned) return -1;
    if (id != player && !owned) return -1;
    const auto ability = playerJetAbility(source, item, property);
    if ((!ability || ability == 1) && !owned) return -1;
    if (nativeClassicPaused()) return 1;
    if (owned && cast.paid) {
        const int result = kja_item_runtime::original(source, action);
        if (result != 1 && result != 4) cast = {};
        return result;
    }
    if (playerJetDispatching) return 1;

    const auto epoch = module_rt.epoch;
    const auto now = classicNow();
    nat::Facts from{};
    const bool active =
        ability >= 2 && ability <= 5 && nativeClassicRunning() && !fault && id == player &&
        nat::creature(id) == source && epoch && kja_script::reason(kja_script::read(), true) == KJA_SCRIPT_NONE &&
        nat::facts(id, from, false) && from.area == area && from.hp > 0 && kja_vert::finite(from.feet) &&
        !(kja_enemy::runtime.read_effects(source) & (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN));
    if (!active || (owned && (cast.cancelled || cast.area != area || cast.epoch != epoch || cast.ability != ability))) {
        if (owned) {
            const policy::Cast cleanup{};
            abort_owned(source, cleanup);
            cast = {};
        }
        return 3;
    }
    if (!owned) {
        if (playerJetRecoveryActor == id && playerJetRecoveryEpoch == epoch && now < playerJetRecoverAt) return 3;
        uint32_t target = 0;
        uintptr_t victim = 0;
        if (ability != 1) {
            target = field<uint32_t>(source, 0x548);
            const auto queued = field<uint32_t>(action, 0x44);
            if (queued && queued != id && queued != policy::invalid)
                target = queued;
            else if (!target || target == id || target == policy::invalid)
                target = field<uint32_t>(source, 0x550);
            victim = nat::creature(target);
            if (!target_ok(id, target, victim, from, ability)) {
                target = nearest355(id, source, from, ability);
                victim = target ? nat::creature(target) : 0;
                if (!target) {
                    log("WRIST355 classic no target actor=%08x ability=%u", id, ability);
                    return 3;
                }
            }
        }
        cast = {source, action, victim, id, target, area, epoch, item, ability, false};
        if (ability == policy::rocket) { // Classic flies BH57B_ROCKET (W_rokplasma) at the target, damage on arrival
            const int r57 = rocket57bBegin(source, action, id, item, target, epoch);
            if (r57 >= 0) {
                cast = {};
                return r57;
            }
        }
    }
    if (!cast.paid && ability != 1 &&
        (nat::creature(cast.target) != cast.victim || !target_ok(id, cast.target, cast.victim, from, ability))) {
        const policy::Cast cleanup{};
        abort_owned(source, cleanup);
        cast = {};
        return 3;
    }
    auto& rt = kja_enemy::runtime;
    uintptr_t round = 0, afterRound = 0;
    const auto before = rt.hk47_cast_count(source, round);
    // The all-in-one sits in the right arm and carries each ability at its own property index.
    const auto right57 = rt.hk47_slot(source, 0x100u);
    const bool all57 = right57 && field<uint32_t>(right57, 0x14) == item && bhgear02_host::allInOne355(right57);
    const auto wrist = rt.hk47_slot(source, ability == policy::flame && !all57 ? 0x80u : 0x100u);
    const auto left = ability == policy::hook ? rt.hk47_slot(source, 0x80u) : 0;
    const auto tool = left && field<uint32_t>(left, 0x14) == item ? left : wrist;
    const auto prop =
        tool && field<uint32_t>(tool, 0x14) == item ? rt.ek04_item_property(tool, all57 ? unsigned(property) : 0u) : 0;
    if (!prop) return 3;
    const kja_e08::Item device{item, property, field<uint16_t>(prop, 2), true};
    const bool finite = field<uint16_t>(prop, 6) == 6u;
    uint16_t charges = 0;
    // In Classic the gear never runs dry; it has a cooldown instead.
    const bool ability355 = finite && (ability == policy::flame || ability == policy::rocket);
    auto& charges355 = *reinterpret_cast<int*>(tool + 0x298);
    if (ability355 && charges355 == 0) charges355 = 1;
    if (finite && (!rt.hk_flame_uses(device, charges) || !charges)) {
        const policy::Cast cleanup{};
        abort_owned(source, cleanup);
        cast = {};
        return 3;
    }
    playerJetDispatching = true;
    int result = 3;
    __try {
        result = kja_item_runtime::original(source, action);
    } __finally {
        playerJetDispatching = false;
    }
    if (!cast.paid && round && nat::creature(id) == source && rt.hk47_cast_count(source, afterRound) == before + 1u &&
        round == afterRound) {
        cast.paid = true;
        playerJetRecoveryActor = id;
        playerJetRecoveryEpoch = epoch;
        playerJetRecoverAt = now + (ability == policy::rocket ? 10000 : ability == policy::flame ? 6000 : 3000);
        using namespace calokit01_native;
        const auto move = ability == 2 ? Grapnel : ability == 3 ? Flame : ability == 4 ? Bolt : Rocket;
        bool effect = false;
        uint16_t leftAfter = charges;
        const bool readAfter = finite && rt.hk_flame_uses(device, leftAfter);
        const bool once = playergear256::paid(true, before, before + 1u, finite, charges, readAfter, leftAfter);
        if (ability355 && readAfter && leftAfter + 1u == charges && charges355 == int(leftAfter)) ++charges355;
        log("PLAYERGEAR256 charge mode=classic actor=%08x area=%08x epoch=%u item=%08x ability=%u cast=%u finite=%d before=%u after=%u observed=%d paid=%d",
            id, area, epoch, item, ability, before + 1u, int(finite), unsigned(charges), unsigned(leftAfter),
            int(readAfter), int(once));
        if (once && nat::creature(cast.target) == cast.victim &&
            target_ok(id, cast.target, cast.victim, from, ability)) {
            bool pull = false;
            effect = nativeImpact(id, cast.target, area, move, false, &pull, before + 1u, true, ability == 4 ? 1u : 0u);
            if (effect && ability == policy::bolt) {
                const policy::Cast receipt{id, cast.target, item, property, device.spell, now, ability};
                classic_burst(receipt, source, cast.victim, before + 1u, from.hp);
            }
            if (pull) {
                const policy::Cast receipt{id, cast.target, item, property, 0, now, ability};
                classic_pull(receipt, source, cast.victim, before + 1u);
            }
        }
        log("PLAYERJET148 classic actor=%08x item=%08x ability=%u cast=%u target=%08x effect=%d", id, item, ability,
            before + 1u, cast.target, int(effect));
    }
    if (result != 1 && result != 4) cast = {};
    return result;
}
