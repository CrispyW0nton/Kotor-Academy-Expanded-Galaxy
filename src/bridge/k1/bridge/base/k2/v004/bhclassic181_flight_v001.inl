// Included in kja_bhabil_classic after the native item and scene adapters.
namespace hop = bhclassic181;
namespace ch = kja_calo_host;
using FlightPhase = bobaflight139::Classic;

struct FlightFit {
    const char* idle = nullptr;
    const char* thrust = nullptr;
    const char* hook = nullptr;
    const char* clips[3]{};
    ch::hc::TRS mount{};
};

struct ClassicFlight {
    ch::Pack pack;
    FlightFit fit{};
    kja_droid_native::Clip clip{};
    hop::Route<kja_vec3> route{};
    uintptr_t source = 0, victim = 0, action = 0, run = 0;
    uint32_t actor = 0, target = 0, item = 0, area = 0, epoch = 0, cue = 0;
    uint64_t next = 0, due = 0, expires = 0;
    unsigned step = 0;
    FlightPhase phase = FlightPhase::Done;
    bool pending = false, cancelled = false, paid = false, partyAI = false;
};
ClassicFlight classicFlights[8];
uint32_t flightCue = 0;
uint64_t nextFlightSearch = 0;

bool object_id(uint32_t id) {
    return id && id != policy::invalid;
}

uint32_t ordinaryTarget(uintptr_t source, uint32_t actor) {
    const auto target = field<uint32_t>(source, 0x548);
    if (object_id(target) && target != actor) return target;
    return field<uint32_t>(source, 0x550);
}

uintptr_t packItem(uintptr_t source) {
    const auto belt = kja_enemy::runtime.hk47_slot(source, 0x0400u);
    const auto inventory = field<uintptr_t>(source, 0x1150);
    const auto stats = field<uintptr_t>(source, 0x1198);
    DWORD rejected = 0;
    const auto actor = field<uint32_t>(source, 4);
    if (!belt || !inventory || !stats || companionkit181::forbid_flight(actor) ||
        bhgear02_host::readSlot(inventory, stats, 0x0400u, rejected, true) != 1)
        return 0;
    const auto prop = kja_enemy::runtime.ek04_item_property(belt, 0);
    const auto row =
        prop && field<uint16_t>(prop, 0) == 10 && field<uint16_t>(prop, 2) == 321u && field<uint16_t>(prop, 6) == 7u
            ? kja_item_native::row(321)
            : 0;
    if (!row || !kja_item_native::script_is(row, "kja_bhselect") ||
        !kja_mandjet50::allows(module, player, actor, source))
        return 0;
    return belt;
}

bool fitFlight(uint32_t id, uintptr_t source, uintptr_t body, FlightFit& fit) {
    char tag[32]{}, model[33]{};
    kja_companion_native::tag(id, tag);
    const auto appearance = unsigned(kja_dm01_k2::appearance_row(source));
    if (!ch::hn::model_name(body, model) || !_stricmp(model, "p_hk47") || !_strnicmp(tag, "HK50", 4) ||
        companionkit181::forbid_flight(id))
        return false;
    const bool party = companionkit181::identify(id) == companionkit181::Role::Mandalore;
    const bool manual = id == player;
    if (!party && !manual &&
        (kja_companion_native::member(id) || kja_tame_native::member(id) || !nat::is_enemy(id, player) ||
         !phase(source, id, tag)))
        return false;
    const ch::CombatFit* selected = nullptr;
    for (const auto& row : ch::combatFits) {
        if (!row.tag[0] || row.profile != bhgear02_host::profile || _stricmp(model, row.body) ||
            !(row.abilities & ch::fitFlight))
            continue;
        if (!manual && !party &&
            (_stricmp(row.module, module) || _stricmp(row.tag, tag) || row.appearance != appearance))
            continue;
        if (selected &&
            (_stricmp(selected->idle, row.idle) || _stricmp(selected->thrust, row.thrust) ||
             _stricmp(selected->hook, row.hook) || _stricmp(selected->classicFlight[0], row.classicFlight[0]) ||
             _stricmp(selected->classicFlight[1], row.classicFlight[1]) ||
             _stricmp(selected->classicFlight[2], row.classicFlight[2]) || selected->mount.p.x != row.mount.p.x ||
             selected->mount.p.y != row.mount.p.y || selected->mount.p.z != row.mount.p.z))
            return false;
        selected = &row;
    }
    if (selected) {
        const bool named = selected->classicFlight[0][0] != 0;
        fit = {selected->idle,
               selected->thrust,
               selected->hook,
               {named ? selected->classicFlight[0] : "kja_jp_ignite",
                named ? selected->classicFlight[1] : "kja_jp_hover",
                named ? selected->classicFlight[2] : "kja_jp_land"},
               selected->mount};
        return true;
    }
    // Reuse the body-qualified MDJET socket. Exact inherited clip lookup below is mandatory, including on player and
    // Mandalore appearance variants.
    const auto* socket = manual || party ? mdjet13s1::fit(model) : nullptr;
    if (!socket && !manual) return false;
    fit = {"hp151_bd_idle",
           "hp151_bd_thrust",
           socket ? socket->hook : "torsoupr_g",
           {"kja_jp_ignite", "kja_jp_hover", "kja_jp_land"},
           socket ? socket->trs : ch::packFit};
    return true;
}

bool fitReady(uintptr_t body, const FlightFit& fit) {
    if (!ch::hn::body_ok(body) || !ch::packModelAvailable(fit.idle) || !ch::packModelAvailable(fit.thrust))
        return false;
    const auto mdl = field<uintptr_t>(body, 0x84);
    for (const auto* name : fit.clips) {
        const auto anim = mdl ? reinterpret_cast<uintptr_t(__cdecl*)(uintptr_t, const char*)>(0x4dcf50)(mdl, name) : 0;
        if (!anim || _stricmp(reinterpret_cast<const char*>(anim + 8), name)) return false;
    }
    return true;
}

struct HopWorld {
    kja_b2z_native::Env ground;
    uintptr_t nativeArea = 0;
    float radius = 0.f, height = 0.f;
    using TracePoint = kja_fpmuzzle::V;

    bool ray(TracePoint from, TracePoint to) const {
        return kja_fpmuzzle_native::trace(nativeArea, ground.actor, from, to).state == kja_fpmuzzle::Clearance::clear;
    }
    bool floor(kja_vec3 hint, kja_vec3& feet) { return ground.face(hint, .25f, .30f, feet) && ground.clear(feet); }
    bool headroom(kja_vec3 p) const {
        const float x[]{0.f, radius, -radius, 0.f, 0.f}, y[]{0.f, 0.f, 0.f, radius, -radius};
        for (unsigned i = 0; i < 5; ++i)
            if (!ray({p.x + x[i], p.y + y[i], p.z + height * .65f},
                     {p.x + x[i], p.y + y[i], p.z + height + hop::rise + hop::margin}))
                return false;
        return true;
    }
    bool sweep(kja_vec3 a, kja_vec3 b) const {
        const float dx = b.x - a.x, dy = b.y - a.y, d = std::hypot(dx, dy);
        if (!(d > .001f && d < .35f) || !(std::fabs(a.z - b.z) <= .18f)) return false;
        for (const float side : {-radius, 0.f, radius}) {
            const float x = -dy * side / d, y = dx * side / d;
            for (const float z : {.12f, height * .56f, height + hop::rise + hop::margin})
                if (!ray({a.x + x, a.y + y, a.z + z}, {b.x + x, b.y + y, b.z + z})) return false;
        }
        return true;
    }
    bool shot(kja_vec3 a, kja_vec3 target) const {
        return hop::distance(a, target) >= 1.5f && hop::distance(a, target) <= 16.f &&
               ray({a.x, a.y, a.z + height * .72f}, {target.x, target.y, target.z + .95f});
    }
};

bool hopWorld(uint32_t id, uintptr_t source, HopWorld& env) {
    const auto path = field<uintptr_t>(source, 0x380);
    const auto liveArea = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(source);
    if (!path || !liveArea) return false;
    const auto radius = field<float>(path, 8), height = field<float>(path, 0x14);
    if (!(radius >= .08f && radius <= .65f && height >= .65f && height <= 2.8f)) return false;
    env = {{game_thread, id, area, handoff_visible}, liveArea, radius, height};
    return true;
}

bool hopActors(uint32_t id, uintptr_t source, uint32_t target, uintptr_t victim, nat::Facts& from, nat::Facts& to) {
    return object_id(target) && target != id && victim && nat::creature(target) == victim &&
           nat::creature(id) == source && safe(id, from) && safe(target, to) && nat::is_enemy(target, id) &&
           nat::is_enemy(id, target) && to.area == from.area && kja_vert::finite(from.feet) &&
           kja_vert::finite(to.feet) &&
           !(kja_enemy::runtime.read_effects(source) & (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN));
}

ClassicFlight* flightSeat(uint32_t actor, uint64_t now) {
    ClassicFlight* empty = nullptr;
    for (auto& flight : classicFlights) {
        if (flight.actor == actor) return &flight;
        if (!empty && !flight.pending && flight.phase == FlightPhase::Done && now >= flight.next) empty = &flight;
    }
    return empty;
}

uintptr_t headRecord(uintptr_t source) {
    const auto list = field<uintptr_t>(source, 0x100);
    const auto node = list ? field<uintptr_t>(list, 0) : 0;
    return node ? field<uintptr_t>(node, 8) : 0;
}

bool qualifiedWrist(const ClassicFlight& f, uintptr_t head) {
    if (!head || field<uint32_t>(head, 0) != 0x2eu) return false;
    if (f.actor == player) {
        const auto item = field<uint32_t>(head, 0x38);
        for (const auto slot : {0x80u, 0x100u}) {
            const auto wrist = kja_enemy::runtime.hk47_slot(f.source, slot);
            if (wrist && field<uint32_t>(wrist, 0x14) == item && playerJetAbility(f.source, item) >= 2 &&
                playerJetAbility(f.source, item) <= 5)
                return true;
        }
    }
    for (const auto& record : actors)
        if (record.source == f.source &&
            record.cast.same(f.actor, f.target, field<uint32_t>(head, 0x38), field<uint32_t>(head, 0x3c)) &&
            field<uint32_t>(head, 0x44) == f.target)
            return true;
    return false;
}

void stopPhase(ClassicFlight& f, bool current) {
    if (current && f.run && kja_droid_native::owned_run(f.pack.body, f.clip) == f.run)
        kja_droid_native::stop(f.pack.body, f.clip);
    f.clip = {};
    f.run = 0;
}

void retireFlight(ClassicFlight& f, bool world, const char* why) {
    auto& p = f.pack;
    const bool current = world && nat::creature(f.actor) == f.source && ch::current(p);
    stopPhase(f, current);
    ch::clear(p, current);
    if (trace && f.phase != FlightPhase::Done)
        log("BHCLASSIC181 retire area=%08x epoch=%u actor=%08x target=%08x belt=%08x cue=%u step=%u reason=%s", f.area,
            f.epoch, f.actor, f.target, f.item, f.cue, f.step, why);
    f.phase = FlightPhase::Done;
}

bool playPhase(ClassicFlight& f, FlightPhase phase, uint64_t now) {
    const bool thrust = phase != FlightPhase::Land;
    const auto& fit = f.fit;
    ch::hc::Socket socket{};
    socket.ok = true;
    socket.hook = fit.hook;
    socket.trs = fit.mount;
    const auto name = fit.clips[unsigned(phase)];
    const auto duration = phase == FlightPhase::Hover ? hop::travelMs + hop::hoverMs : 0u;
    const bool changed = f.pack.thrust != thrust;
    stopPhase(f, true);
    if (!ch::bindPack(f.pack, socket, fit.idle, fit.thrust, thrust) ||
        !kja_droid_native::play(f.pack.body, name, duration, now, f.clip))
        return false;
    f.run = kja_droid_native::owned_run(f.pack.body, f.clip);
    if (!f.run) return false;
    f.phase = phase;
    f.due = phase == FlightPhase::Hover ? now + hop::travelMs / hop::segments : f.clip.until;
    f.expires = f.clip.until;
    f.pack.thrust = thrust;
    const bool sound = changed && ch::sound(thrust ? "mgs_basethrust03" : "mgs_turbdwn02", f.pack.lastFeet);
    if (trace)
        log("BHCLASSIC181 phase area=%08x epoch=%u actor=%08x target=%08x belt=%08x cue=%u phase=%u clip=%s thrust=%d sound=%d",
            f.area, f.epoch, f.actor, f.target, f.item, f.cue, unsigned(phase), name, int(thrust), int(sound));
    return true;
}

bool prepareFlight(ClassicFlight& f, uint32_t actor, uintptr_t source, uint32_t target, uintptr_t victim, uint32_t item,
                   uint64_t now) {
    nat::Facts from{}, to{};
    HopWorld env{};
    FlightFit fit{};
    if (!hopActors(actor, source, target, victim, from, to) || !from.combat_state || !native_enabled ||
        !ch::hn::guard() || !hopWorld(actor, source, env))
        return false;
    const auto body = mdjet13s1::body_now(actor);
    const auto identity = ch::packBody(body);
    if (!identity.valid() || !fitFlight(actor, source, body, fit) || !fitReady(body, fit) ||
        !f.pack.io.hook_exists(body, fit.hook))
        return false;
    kja_loadout load{};
    if (!nat::loadout(actor, load) ||
        (!kja_blaster::ranged(load.right.weapon_class) && !kja_blaster::ranged(load.left.weapon_class)))
        return false;
    const auto result = hop::plan(from.feet, to.feet, env, f.route);
    if (trace)
        log("BHCLASSIC181 plan area=%08x epoch=%u actor=%08x target=%08x belt=%08x result=%u choice=%u", area,
            module_rt.epoch, actor, target, item, unsigned(result), f.route.choice);
    if (result != hop::Failure::none) return false;
    ch::clearDisplayForClassic(actor, source, body, area, item);
    f.fit = fit;
    f.actor = actor;
    f.source = source;
    f.target = target;
    f.victim = victim;
    f.item = item;
    f.area = area;
    f.epoch = module_rt.epoch;
    f.step = 0;
    f.action = 0;
    f.paid = f.cancelled = false;
    f.partyAI = actor != player && companionkit181::identify(actor) == companionkit181::Role::Mandalore;
    f.cue = flightCue = bobaflight139::nextCue(flightCue);
    f.pack.body = body;
    f.pack.identity = identity;
    f.pack.lastFeet = from.feet;
    f.pack.key = {combat_stream.state.host_epoch, actor, f.cue, f.epoch};
    f.pack.lastCue = f.cue;
    f.expires = now + 5000;
    return true;
}

void offerClassicFlight(uint32_t id, uint64_t now) {
    if (id == player || now < nextFlightSearch || !nativeClassicRunning() ||
        (companionkit181::identify(id) == companionkit181::Role::Mandalore && !companionkit181::ai_owns(id)))
        return;
    const auto source = nat::creature(id);
    nat::Facts from{};
    if (!source || !safe(id, from) || !from.combat_state || from.head != kja_npc_core::HEAD_EMPTY) return;
    const auto round = field<uintptr_t>(source, 0x10dc);
    if (!round || field<int>(round, 0xa84) || field<int>(source, 0x1074)) return;
    const auto belt = packItem(source);
    const auto target = ordinaryTarget(source, id);
    if (!belt || !object_id(target) || target == id) return;
    auto* f = flightSeat(id, now);
    if (!f || f->pending || f->phase != FlightPhase::Done || now < f->next) return;
    nextFlightSearch = now + 240;
    const auto item = field<uint32_t>(belt, 0x14);
    if (!prepareFlight(*f, id, source, target, nat::creature(target), item, now)) return;
    f->pending = true;
    f->next = now + hop::cooldownMs;
    // QueueItemSpellActions with the native combat-round insertion branch. Its combat-state test cannot clear walks
    // here: source is already fighting.
    const auto queued =
        reinterpret_cast<kja_droidwheel_exec::Queue>(0x5648d0)(source, item, 0, 0, 0.f, 0.f, 0.f, id, 0, 0, 0, 0);
    f->pending = queued != 0;
    if (trace)
        log("BHCLASSIC181 queue area=%08x epoch=%u actor=%08x target=%08x belt=%08x cue=%u queued=%d", area, f->epoch,
            id, target, item, f->cue, int(f->pending));
    if (!f->pending) retireFlight(*f, true, "queue_refused");
}

int dispatchFlight(uintptr_t source, uintptr_t action, uint32_t id, uint32_t item, uint32_t property) {
    auto* f = flightSeat(id, classicNow());
    const bool owned = f && f->pending && f->actor == id && f->source == source && f->item == item &&
                       (!f->action || f->action == action);
    if (property || (field<uint32_t>(action, 0x44) != id && field<uint32_t>(action, 0x44) != policy::invalid))
        return -1;
    if (!owned && (id != player || !nativeClassicSelected())) return -1;
    const auto belt = packItem(source);
    if (!owned && (!belt || field<uint32_t>(belt, 0x14) != item)) return -1;
    if (dispatching) return 1;
    if (owned && f->paid) {
        // The stock completed cast still owns its normal recovery.
        const int result = kja_item_runtime::original(source, action);
        if (result != 1 && result != 4) f->pending = false;
        return result;
    }
    if (nativeClassicPaused()) return 1;
    const uint64_t now = classicNow();
    if (!owned) {
        if (!nativeClassicRunning() || !f || f->phase != FlightPhase::Done || now < f->next ||
            field<uint16_t>(action, 0x6e) != 7u)
            return 3;
        const auto target = ordinaryTarget(source, id);
        if (!prepareFlight(*f, id, source, target, nat::creature(target), item, now)) return 3;
        f->pending = true;
    }
    f->action = action;
    nat::Facts from{}, to{};
    HopWorld env{};
    const bool valid =
        nativeClassicRunning() && !f->cancelled && f->area == area && (!f->partyAI || companionkit181::ai_owns(id)) &&
        f->epoch == module_rt.epoch && now <= f->expires && belt && field<uint32_t>(belt, 0x14) == item &&
        headRecord(source) == action && hop::sameOrder(f->target, ordinaryTarget(source, id), id, policy::invalid) &&
        hopActors(id, source, f->target, f->victim, from, to) && from.combat_state && ch::current(f->pack) &&
        hop::distance(f->route.feet.front(), from.feet) <= .10f && hopWorld(id, source, env) &&
        env.headroom(from.feet) && env.shot(f->route.feet.back(), to.feet);
    if (!valid) {
        const policy::Cast cleanup{};
        abort_owned(source, cleanup);
        f->pending = false;
        retireFlight(*f, !worldGone, "cast_refused");
        return 3;
    }
    uintptr_t beforeRound = 0, afterRound = 0;
    const auto before = kja_enemy::runtime.hk47_cast_count(source, beforeRound);
    int result = 3;
    dispatching = true;
    __try {
        result = kja_item_runtime::original(source, action);
    } __finally {
        dispatching = false;
    }
    const auto after = nat::creature(id) == source ? kja_enemy::runtime.hk47_cast_count(source, afterRound) : before;
    if (hop::castAdvanced(beforeRound, afterRound, before, after)) {
        f->paid = true;
        f->next = now + hop::cooldownMs;
        if (trace)
            log("BHCLASSIC181 native area=%08x epoch=%u actor=%08x target=%08x belt=%08x cue=%u action=2e round_before=%u round_after=%u",
                area, f->epoch, id, f->target, item, f->cue, before, after);
        if (!playPhase(*f, FlightPhase::Ignite, now)) retireFlight(*f, true, "presentation");
    }
    if (result != 1 && result != 4) {
        f->pending = false;
        if (!f->paid) retireFlight(*f, true, "native_rejected");
    }
    return result;
}

bool flightReserves(uint32_t actor) {
    for (const auto& f : classicFlights)
        if (f.actor == actor &&
            (f.pending || f.phase == FlightPhase::Ignite || (f.phase == FlightPhase::Hover && f.step != hop::segments)))
            return true;
    return false;
}

void tickClassicFlights(uint64_t now, bool world) {
    for (auto& f : classicFlights) {
        if (!f.actor) continue;
        const bool same = world && f.area == area && f.epoch == module_rt.epoch && nat::creature(f.actor) == f.source;
        if (!same || !live || (f.partyAI && !companionkit181::ai_owns(f.actor))) {
            retireFlight(f, world && f.area == area, "authority");
            if (!same) {
                f.pending = false;
                f.actor = 0;
                f.next = 0;
            } else
                f.cancelled = true;
        }
        if (!same) continue;
        const auto head = headRecord(f.source);
        if (f.pending && !nat::queued(f.source, 0x2e) && !nat::queued(f.source, 0x3f)) {
            f.pending = false;
            if (!f.paid) retireFlight(f, world, "queue_released");
        }
        if (!live || f.phase == FlightPhase::Done) continue;
        nat::Facts from{}, to{};
        HopWorld env{};
        const auto belt = packItem(f.source);
        if (!belt || field<uint32_t>(belt, 0x14) != f.item || !ch::current(f.pack) ||
            !hopActors(f.actor, f.source, f.target, f.victim, from, to) || !from.combat_state ||
            !hop::sameOrder(f.target, ordinaryTarget(f.source, f.actor), f.actor, policy::invalid) ||
            !hopWorld(f.actor, f.source, env) || hop::distance(from.feet, f.route.feet[f.step]) > .13f) {
            retireFlight(f, world, "actor_target_or_position");
            continue;
        }
        if (head && head != f.action) {
            if (f.phase == FlightPhase::Hover && f.step == hop::segments && qualifiedWrist(f, head)) {
                // The native wrist owns its own animation and release. Only keep the bounded thrust presentation at the
                // supported endpoint.
                stopPhase(f, true);
                if (now < f.expires) continue;
            }
            retireFlight(f, world, "ordinary_order");
            continue;
        }
        if (now < f.due) continue;
        if (f.phase == FlightPhase::Ignite) {
            if (!playPhase(f, FlightPhase::Hover, now)) retireFlight(f, world, "hover_clip");
        } else if (f.phase == FlightPhase::Hover && f.step < hop::segments && now < f.expires) {
            const auto expected = f.route.feet[f.step + 1];
            kja_vec3 next{};
            if (!env.floor(expected, next) || hop::distance(expected, next) > .08f || !env.sweep(from.feet, next) ||
                !env.shot(f.route.feet.back(), to.feet) || !env.ground.commit(next)) {
                if (!playPhase(f, FlightPhase::Land, now))
                    retireFlight(f, world, "blocked");
                else if (trace)
                    log("BHCLASSIC181 blocked area=%08x actor=%08x cue=%u reached=%u", area, f.actor, f.cue, f.step);
                continue;
            }
            f.pack.lastFeet = next;
            ++f.step;
            f.due = f.step == hop::segments ? f.expires : now + hop::travelMs / hop::segments;
            if (trace)
                log("BHCLASSIC181 step area=%08x epoch=%u actor=%08x target=%08x cue=%u step=%u feet=%.3f,%.3f,%.3f",
                    area, f.epoch, f.actor, f.target, f.cue, f.step, next.x, next.y, next.z);
        } else if (f.phase == FlightPhase::Hover) {
            if (!playPhase(f, FlightPhase::Land, now)) retireFlight(f, world, "land_clip");
        } else {
            retireFlight(f, world, "landed");
        }
    }
}
