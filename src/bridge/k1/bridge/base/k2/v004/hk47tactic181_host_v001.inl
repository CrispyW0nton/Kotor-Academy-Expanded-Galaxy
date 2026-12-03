// Included in ENEMY01 Runtime for the hosted K1 and K2 slot-0 bridges.
    hk47tactic181::State hk47tactic;
    struct Hk47NativeMove {
        hk47tactic181::Actor actor{};
        hk47tactic181::Target target{};
        kja_e08::Item item{};
        uintptr_t action = 0;
        bool executing = false;
    } hk47tactic_device;
    struct Hk47Strike {
        kja_droid_native::Clip clip{};
        kja_fpv01::Root body{}, hidden[16]{};
        unsigned count = 0, marker = 0;
        uint32_t serial = 0;
        kja_loadout load{};
    } hk47tactic_strike;
    uint32_t hk47tactic_serial = 0;
    uint64_t hk47tactic_next = 0;
    bool hk47tactic_fault = false;

    bool hk47tactic_scope() const {
        return hk47_guard_enabled() && !hk47tactic_fault && module_ok() &&
            (combat_context.flags & KJA_CB_ENABLED) && (combat_context.flags & KJA_CB_NATIVE_DAMAGE) &&
            in.requested && in.action && in.focus && !in.loading && !in.gui && !in.paused && !in.scripted;
    }

    static uintptr_t hk47tactic_body(uintptr_t creature) {
        return creature ? nat::gob_of(nat::client_creature(creature)) : 0;
    }

    static bool hk47tactic_visible(uintptr_t part, uint8_t seen) {
        __try {
            auto& field = nat::field<uint8_t>(part, 0x2c);
            field = seen;
            return field == seen;
        } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }

    void hk47tactic_stop() {
        auto& strike = hk47tactic_strike;
        if (strike.body.part) {
            const auto body = hk47tactic_body(nat::creature(hk47tactic.actor.id));
            const auto root = kja_holster01_native::root(body);
            kja_holster01_native::Graph graph{};
            if (root.part && root.same(strike.body)) {
                if (kja_holster01_native::graph(body, graph)) {
                    for (unsigned i = 0; i < strike.count; ++i) {
                        const auto& saved = strike.hidden[i];
                        const int j = graph.find(saved.gob);
                        if (j <= 0) continue;
                        const auto current = kja_holster01_native::root(graph.gob[j]);
                        if (current.part && current.same(saved) && current.visible == 0)
                            hk47tactic_visible(current.part, saved.visible);
                    }
                }
                if (strike.clip.active) kja_droid_native::stop(body, strike.clip);
            }
        }
        strike = {};
        hk47tactic.strikeSpent = true;
    }

    bool hk47tactic_hands(uintptr_t body, const kja_loadout& load, bool first) {
        auto& strike = hk47tactic_strike;
        if (!body || !kja_holster01_native::guard()) return false;
        const auto root = kja_holster01_native::root(body);
        kja_holster01_native::Graph graph{};
        if (!root.part || !kja_holster01_native::graph(body, graph)) return false;
        if (first) strike.body = root;
        else if (!root.same(strike.body) || load.right.object_id != strike.load.right.object_id ||
                 load.left.object_id != strike.load.left.object_id) return false;

        for (unsigned i = 1; i < graph.count; ++i) {
            if (graph.parent[i] != 0 || (_stricmp(graph.hook[i], "rhand") && _stricmp(graph.hook[i], "lhand"))) continue;
            for (unsigned j = 1; j < graph.count; ++j) {
                if (!graph.in_subtree(j, i)) continue;
                const auto part = kja_holster01_native::root(graph.gob[j]);
                if (!part.part) return false;
                if (first) {
                    if (strike.count == sizeof(strike.hidden) / sizeof(strike.hidden[0])) return false;
                    strike.hidden[strike.count++] = part;
                } else {
                    bool known = false;
                    for (unsigned k = 0; k < strike.count; ++k) known |= part.same(strike.hidden[k]);
                    if (!known) return false;
                }
                if (!hk47tactic_visible(part.part, 0)) return false;
            }
        }
        return true;
    }

    static float hk47tactic_phase(uintptr_t body, const kja_droid_native::Clip& clip) {
        __try {
            const auto run = kja_droid_native::owned_run(body, clip);
            const float phase = run ? kja_droid_native::at<float>(run, 0x10) : -1.f;
            return std::isfinite(phase) ? phase : -1.f;
        } __except (EXCEPTION_EXECUTE_HANDLER) { return -1.f; }
    }

    hk47tactic181::Actor hk47tactic_actor(uint32_t id, uintptr_t creature) {
        const auto* e = kja_npc_core::snapshot_entity(combat_context, id);
        return {combat_context.host_epoch, area, id, e ? e->generation : 0u, creature};
    }

    hk47tactic181::Target hk47tactic_target(uint32_t id, uintptr_t source, nat::Facts& facts) {
        __try {
            const uint32_t target = nat::field<uint32_t>(source, 0x550); // native current attack target
            if (!target || target == NONE || target == id || target == player || kja_companion_native::member(target)) return {};
            const auto* e = kja_npc_core::snapshot_entity(combat_context, target);
            if (!e || !kja_cb::valid(*e) || e->hp <= 0 ||
                !nat::is_enemy(id, target) || !nat::is_enemy(target, id) ||
                !nat::facts(target, facts, false) || facts.area != area || facts.hp <= 0 ||
                !scene_actor_allowed02(target, facts) || !kja_stealth_runtime::may_cast(id, target, area)) return {};
            const auto creature = nat::creature(target);
            return creature ? hk47tactic181::Target{target, e->generation, creature} : hk47tactic181::Target{};
        } __except (EXCEPTION_EXECUTE_HANDLER) { hk47tactic_fault = true; return {}; }
    }

    static bool hk47tactic_clear(hk47tactic181::Actor actor, hk47tactic181::Target target) {
        __try {
            const auto targetArea = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(target.creature);
            if (!targetArea) return false;
            const auto a = nat::field<kja_vec3>(actor.creature,0x94), b = nat::field<kja_vec3>(target.creature,0x94);
            if (!kja_cb::finite(a) || !kja_cb::finite(b)) return false;
            const float from[]{a.x,a.y,a.z+1.5f}, to[]{b.x,b.y,b.z+1.5f};
            float hit[3]{};
            uint32_t blocker = NONE;
            return kja_los::trace(targetArea,from,to,hit,&blocker,actor.id,target.id,0,0) != 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }

    static bool hk47tactic_stunned(uintptr_t target) {
        uint16_t status = 0;
        return kja_stun_native::status(target, status) && (status == 3 || status == 4);
    }

    bool hk47tactic_utility(uintptr_t actor, const kja_e08::Item& wanted,
                            uint16_t* remaining = nullptr, bool requireUse = true) {
        __try {
            const auto item = hk47_resolve_item(wanted.item);
            if (!item || !kja_hk47kit01::utility_slot(item, hk47_slot(actor, 0x80), hk47_slot(actor, 0x100)) ||
                nat::field<uint32_t>(item, 0x0c) != kja_hk47kit01::utility_base) return false;
            const auto row = kja_item_native::row(wanted.spell);
            const auto prop = ek04_item_property(item, wanted.property);
            if (!row || !kja_item_native::script_is(row, "k_sup_droid") || !prop ||
                nat::field<uint16_t>(prop, 0) != 10 || nat::field<uint16_t>(prop, 2) != wanted.spell ||
                !nat::field<uint8_t>(prop, 12)) return false;
            const auto sub = nat::field<uint8_t>(prop, 17);
            uint16_t uses = 0;
            const bool available = (sub == 255 || (nat::field<uint32_t>(item, 0x2d4) & (1u << (sub & 31)))) &&
                (!requireUse || (hk_flame_uses(wanted, uses) && uses)) &&
                reinterpret_cast<bool(__thiscall*)(uintptr_t,uintptr_t,int,int)>(0x5d2f80)(actor,item,0,0);
            if (remaining) *remaining = available ? uses : 0;
            return available;
        } __except (EXCEPTION_EXECUTE_HANDLER) { hk47tactic_fault = true; return false; }
    }

    bool hk47tactic_worn(uintptr_t actor) {
        // A final charge can leave a live stun. Check the worn binding independently of uses.
        __try {
            for (const unsigned slot : {0x80u, 0x100u}) {
                const auto item = hk47_slot(actor, slot);
                if (!item || nat::field<uint32_t>(item, 0x0c) != kja_hk47kit01::utility_base) continue;
                const auto id = nat::field<uint32_t>(item, 0x14);
                for (unsigned index=0; index<256; ++index) {
                    const auto prop = ek04_item_property(item, index);
                    if (!prop) break;
                    if (nat::field<uint16_t>(prop, 0) != 10) continue;
                    const auto spell = nat::field<uint16_t>(prop, 2);
                    if ((spell == 116 || spell == 117 || spell == 120) &&
                        hk47tactic_utility(actor, {id,index,spell,true}, nullptr, false)) return true;
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) { hk47tactic_fault = true; }
        return false;
    }

    static uintptr_t hk47tactic_queued_item(uintptr_t actor) {
        __try {
            return actor ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uint32_t)>(0x53f560)(actor,0x2e) : 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    }

    int hk47tactic_dispatch(uintptr_t creature, uintptr_t action) {
        auto& pending = hk47tactic_device;
        if (!pending.action || pending.action != action || pending.actor.creature != creature) return -1;
        using kja_item_native::field;
        const auto item = pending.item;
        if (field<uint32_t>(action, 0) != 0x2e || field<uint16_t>(action, 0x6e) < 7 ||
            field<uint32_t>(action, 0x38) != item.item || field<uint32_t>(action, 0x3c) != item.property ||
            field<uint32_t>(action, 0x44) != pending.target.id) return -1;
        if (pending.executing) return 1;
        if (field<uint16_t>(action, 0x6e) >= 12 && field<uint32_t>(action, 0x5c)) return -1;
        const auto actor = pending.actor;
        nat::Facts a{}, b{};
        const auto current = hk47tactic_scope() && actor.id != combat_context.player_id &&
            hk47_party(creature, actor.id) && hk47tactic_actor(actor.id, creature) == actor &&
            nat::facts(actor.id, a, false) && a.area == area && a.hp > 0 && a.commandable == 1 &&
            !a.scripted_queue && scene_actor_allowed02(actor.id, a) &&
            !(read_effects(creature) & (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN))
            ? hk47tactic_target(actor.id, creature, b) : hk47tactic181::Target{};
        const float range = hk47tactic_range(a.feet, b.feet);
        const bool flame = item.spell == 120;
        uint16_t before = 0, after = 0;
        if (!current.id || !(current == pending.target) || !hk47tactic_utility(creature, item, &before) ||
            !hk47tactic_clear(actor, current) ||
            hk47tactic_stunned(current.creature) ||
            (flame ? (!hktactic181::flameReach(range) || !hk47_flame_target(actor.id, current.id, range) ||
                      !ek04_hk_clear(actor.id, current.id)) : !hktactic181::stunRange(range))) {
            if (log) log("HK47TACTIC181 device_refused actor=%08x target=%08x spell=%u", actor.id, pending.target.id, pending.item.spell);
            pending = {};
            return 3;
        }
        uint64_t priorStun=0;
        const bool trackStun=!flame && regular_droid_stun_effect(current.id,actor.id,item.spell,priorStun);
        uintptr_t beforeRound = 0, afterRound = 0;
        const auto beforeCast = hk47_cast_count(creature, beforeRound);
        int result = 3;
        pending.executing = true;
        __try {
            result = kja_item_runtime::original(creature, action);
            if (nat::creature(actor.id) == creature) {
                const auto afterCast = hk47_cast_count(creature, afterRound);
                if (beforeRound && beforeRound==afterRound && afterCast==beforeCast+1 && hk_flame_uses(item,after)) {
                    if (trackStun && after+1==before && actor==hk47tactic.actor && current==hk47tactic.target)
                        hk47tactic.stunReceipt.committed(item.spell,priorStun,ms());
                    if (log) log("HK47TACTIC181 device_commit host=%u area=%08x actor=%08x target=%08x tgen=%u item=%08x property=%u spell=%u cast=%u before=%u after=%u",
                        actor.host, actor.area, actor.id, current.id, current.generation, item.item, item.property, item.spell,
                        afterCast, unsigned(before), unsigned(after));
                }
            }
        } __finally { pending.executing = false; }
        return result;
    }

    static float hk47tactic_range(kja_vec3 a, kja_vec3 b) {
        return std::hypot(std::hypot(a.x-b.x, a.y-b.y), a.z-b.z);
    }

    static bool hk47tactic_retreat(uintptr_t source, uint32_t actor, uint32_t target) {
        using namespace kja_testkit_native;
        Vm vm{};
        if (open(vm) != Open::ok) return false;
        constexpr int moveAway = 23; // hosted K2 VM ActionMoveAwayFromObject(object,int,float)
        uint32_t mode = 0, self = 0;
        bool staged = false, attempted = false;
        __try {
            __try {
                const auto handler = reinterpret_cast<const uintptr_t*>(vm.table)[moveAway];
                if (depth(vm) != 0 || handler < 0x401000 || handler >= 0x900000 ||
                    memcmp(reinterpret_cast<const void*>(0x6fda00),"\x55\x8b\xec\x51\x89\x4d\xfc\x51",8)) return false;
                mode = at<uint32_t>(vm.cmds,4);
                self = at<uint32_t>(vm.cmds,8);
                staged = true;
                at<uint32_t>(vm.cmds,4) = 1;
                at<uint32_t>(vm.cmds,8) = actor;
                using PushFloat = int(__thiscall*)(uintptr_t,float);
                attempted = reinterpret_cast<PushFloat>(0x6fda00)(vm.vm,hktactic181::firingRange) &&
                    push_int(vm,1) && push_object(vm,target) && run(vm,moveAway,3) >= 0;
            } __finally {
                if (staged) {
                    at<uint32_t>(vm.cmds,4) = mode;
                    at<uint32_t>(vm.cmds,8) = self;
                    restore(vm,0);
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
        return attempted && nat::queue_head(source) != HEAD_EMPTY;
    }

    bool hk47tactic_begin_strike(uintptr_t body, const kja_loadout& load, int now) {
        auto& strike = hk47tactic_strike;
        strike.load = load;
        if (!hk47tactic_hands(body, load, true)) { hk47tactic_stop(); return false; }
        if (kja_droid_native::play(body, "kja_hk_bash", 1500, ms(), strike.clip)) strike.marker = 533;
        else if (kja_droid_native::play(body, "g8a1", 1467, ms(), strike.clip)) strike.marker = 500;
        else { hk47tactic_stop(); return false; }
        strike.serial = ++hk47tactic_serial;
        hk47tactic.started(hk47tactic181::Move::strike, now);
        if (log) log("HK47TACTIC181 pose host=%u area=%08x actor=%08x gen=%u target=%08x tgen=%u strike=%u clip=%s marker_ms=%u hands_empty=1",
            hk47tactic.actor.host, area, hk47tactic.actor.id, hk47tactic.actor.generation, hk47tactic.target.id,
            hk47tactic.target.generation, strike.serial, strike.clip.name, strike.marker);
        return true;
    }

    void hk47tactic_advance_strike(uintptr_t body, float range, const nat::Facts& victim, const kja_loadout& load,
                                   bool idle, bool clear) {
        auto& strike = hk47tactic_strike;
        const float phase = hk47tactic_phase(body, strike.clip);
        if (!idle || !clear || range > hktactic181::strikeReach + .15f || phase < 0.f || ms() >= strike.clip.until ||
            !hk47tactic_hands(body, load, false)) { hk47tactic_stop(); return; }
        const auto target = hk47tactic.target;
        if (!hk47tactic.takeHit(target, phase * 1000.f + .5f >= float(strike.marker))) return;
        if (phase * 1000.f > float(strike.marker + 220)) { hk47tactic_stop(); return; }
        const auto actor = hk47tactic.actor;
        const auto* entity = kja_npc_core::snapshot_entity(combat_context, target.id);
        if (!entity) { hk47tactic_stop(); return; }
        kja_cb::DamageRequest request{actor.id,target.id,KJA_ITEM_NONE,0,0,KJA_CB_MELEE,KJA_CB_TORSO,
            victim.feet,entity->flags,entity->weapon_class};
        kja_cb_native::DamageOptions options{};
        options.unarmed = options.unarmed_damage = options.hk_punch = true;
        options.target_posed = owner.find_owning(target.id) >= 0;
        kja_cb::NativeVerdict verdict{};
        bool fault = false;
        const auto serial = strike.serial;
        const int result = kja_cb_native::damage(request, area, fault, verdict, options);
        if (log) log("HK47TACTIC181 settle host=%u area=%08x actor=%08x gen=%u target=%08x tgen=%u strike=%u result=%d rolled=%d damage=%d hp_before=%d hp_after=%d fault=%d",
            actor.host,actor.area,actor.id,actor.generation,target.id,target.generation,serial,result,int(verdict.rolled),
            int(verdict.damage),victim.hp,int(verdict.target_hp),int(fault));
        if (fault) { hk47tactic_fault = true; hk47tactic_stop(); }
    }

    void hk47tactic_tick() {
        using hk47tactic181::Move;
        const auto& pending = hk47tactic_device;
        if (pending.action && !pending.executing &&
            (nat::creature(pending.actor.id) != pending.actor.creature ||
             hk47tactic_queued_item(pending.actor.creature) != pending.action)) hk47tactic_device = {};
        if (!hk47tactic_scope()) { hk47tactic_stop(); hk47tactic = {}; return; }
        hk47tactic181::Actor actor{};
        for (int seat = 0; seat < 3; ++seat) {
            const auto id = kja_companion_native::member_raw(seat);
            if (id == player || !id || id == NONE) continue;
            const auto creature = nat::creature(id);
            if (hk47_party(creature, id)) { actor = hk47tactic_actor(id,creature); break; }
        }
        if (!(actor == hk47tactic.actor)) { hk47tactic_stop(); hk47tactic_next = 0; }
        nat::Facts a{}, b{};
        if (!actor.id || !nat::facts(actor.id, a, false) || a.hp <= 0 || a.area != area ||
            a.commandable != 1 || a.scripted_queue || !scene_actor_allowed02(actor.id, a) ||
            (read_effects(actor.creature) & (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN))) {
            hk47tactic_stop(); hk47tactic.observe(actor,{}); return;
        }
        const int owned = owner.find_owning(actor.id);
        if (owned >= 0) { release(owned, KJA_NPC_R_SCRIPTED); return; }
        if (owner.find(actor.id) >= 0 || hk47tactic_device.action) return;
        const auto target = hk47tactic_target(actor.id, actor.creature, b);
        if (!(target == hk47tactic.target)) hk47tactic_stop();
        hk47tactic.observe(actor,target);
        if (!target.id || !a.combat_state || nat::faulted) return;
        const auto body = hk47tactic_body(actor.creature);
        const bool idle = a.head == HEAD_EMPTY;
        const float range = hk47tactic_range(a.feet, b.feet);
        const bool clear = kja_cb::finite(a.feet) && kja_cb::finite(b.feet) && range <= 4.f && hk47tactic_clear(actor,target);
        kja_loadout load{};
        if (!nat::loadout(actor.id,load)) { hk47tactic_stop(); return; }
        if ((range <= 4.f || hk47tactic_strike.clip.active || hk47tactic.stunReceipt.spell) &&
            !hk47tactic_worn(actor.creature)) {
            hk47tactic_stop();
            hk47tactic.observe(actor,{});
            return;
        }
        if (hk47tactic_strike.clip.active) {
            hk47tactic_advance_strike(body,range,b,load,idle,clear);
            return;
        }
        if (ms() < hk47tactic_next) return;
        hk47tactic_next = ms() + 50;
        const int now = int(ms() % 1000000000ull);
        const bool stunned = hk47tactic_stunned(target.creature);
        auto& receipt=hk47tactic.stunReceipt;
        uint64_t observed=0;
        if (receipt.spell && stunned && !regular_droid_stun_effect(target.id,actor.id,receipt.spell,observed))
            observed=0;
        const bool ownStun=receipt.live(ms(),stunned,observed);
        const bool ranged = kja_cb::kind(load.right.weapon_class) == KJA_CB_BLASTER ||
            kja_cb::kind(load.left.weapon_class) == KJA_CB_BLASTER;
        kja_e08::Item flame{}, stun{};
        if (idle && clear && !stunned) {
            kja_e08::Item items[32]{};
            const int count = kja_e08_native::equipped(actor.creature, items);
            for (int i = 0; i < count; ++i) {
                const auto& item = items[i];
                if (item.spell == 120 && !flame.usable && hk47tactic_utility(actor.creature,item)) flame = item;
                if ((item.spell == 116 || item.spell == 117) && !stun.usable && hk47tactic_utility(actor.creature,item)) stun = item;
            }
        }
        const bool flameSafe = flame.usable && range >= 2.f && range <= 3.f &&
            hk47_flame_target(actor.id,target.id,range) && ek04_hk_clear(actor.id,target.id);
        const auto move = hk47tactic.decide(now,range,{a.feet.x,a.feet.y},{b.feet.x,b.feet.y},idle,clear,stunned,ownStun,ranged,
            flameSafe,body != 0,stun.usable);
        if (!idle || nat::queue_head(actor.creature) != HEAD_EMPTY) return;
        if (move == Move::strike) { hk47tactic_begin_strike(body,load,now); return; }
        if (move == Move::retreat) {
            if (!clear || !ownStun || !hk47tactic_retreat(actor.creature,actor.id,target.id)) {
                hk47tactic.tactics.blocked(); return;
            }
            hk47tactic.started(move,now);
            if (log) log("HK47TACTIC181 retreat host=%u area=%08x actor=%08x target=%08x tgen=%u range=%.2f stun_observed=1 serial=%016llx",
                actor.host,actor.area,actor.id,target.id,target.generation,double(range),receipt.serial);
            return;
        }
        if (move != Move::flame && move != Move::stun) return;
        const auto item = move == Move::flame ? flame : stun;
        if (!hk47tactic_utility(actor.creature,item) || !kja_e08_native::dispatch(actor.creature,item,target.id)) return;
        const auto action = hk47tactic_queued_item(actor.creature);
        if (!action) { hk47tactic_fault = true; return; }
        hk47tactic_device = {actor,target,item,action,false};
        hk47tactic.started(move,now);
        if (log) log("HK47TACTIC181 device_queue host=%u area=%08x actor=%08x target=%08x tgen=%u spell=%u item=%08x property=%u",
            actor.host,actor.area,actor.id,target.id,target.generation,item.spell,item.item,item.property);
    }
