// Included inside the existing ENEMY01 Runtime. All calls inherit the game-thread gate.
    kja_hk47kit01::Grant hk47_grants[2]{};
    kja_e08::Pending hk47_release;
    uint64_t hk47_grant_scan = 0;
    bool hk47_native_busy = false;

    bool hk47_guard_enabled() const {
        return live() && ek04_on && ek04_hk_on && allies && !nat::faulted;
    }

    bool hk47_live() const {
        return hk47_guard_enabled() && devices_live08();
    }

    bool hk47_identity(uintptr_t creature, uint32_t actor) {
        if (!creature || !actor || actor == NONE) return false;
        const auto* expected = kja_hk47kit01::appearance_label(kja_dm01_k2::appearance_row(creature));
        if (!expected) return false;
        char tag[32]{}, model[33]{}, label[128]{};
        kja_companion_native::tag(actor, tag);
        return !_stricmp(tag, "HK47") && kja_dm01_k2::model_of(creature, model) &&
            !_stricmp(model, "p_hk47") && kja_droid_native::appearance_label(creature, label) &&
            !_stricmp(label, expected);
    }

    bool hk47_party(uintptr_t creature, uint32_t actor) {
        return hk47_identity(creature, actor) && kja_companion_native::member(actor) &&
            !kja_tame_native::member(actor);
    }

    void hk47_log(const char* event, uint32_t actor, uint32_t item,
                  kja_hk47kit01::Ability tool, const char* reason) {
        if (log) log("HK47KIT01 %s actor=%08x item=%08x ability=%s reason=%s",
                     event, actor, item, kja_hk47kit01::name(tool), reason);
    }

    // Return true for recognized device actions, even when the current slot check refuses.
    // The flame property identifies the stock droid flamethrower. The rocket also needs
    // the exact HKAI01 item tag and its one finite property.
    static bool hk47_device(uintptr_t item, unsigned property, kja_hk47kit01::Ability& tool) {
        if (!item || property > 255) return false;
        using kja_item_native::field;
        const auto prop = ek04_item_property(item, property);
        if (!prop || field<uint16_t>(prop, 0) != 10 ||
            field<uint32_t>(item, 0x0c) != kja_hk47kit01::utility_base) return false;
        tool = kja_hk47kit01::ability(field<uint16_t>(prop, 2));
        if (tool == kja_hk47kit01::Ability::flame) return true;
        if (tool != kja_hk47kit01::Ability::rocket) return false;
        const auto* tag = field<const char*>(item, 0x28);
        return tag && !_stricmp(tag, "hka01_wrist");
    }

    static uintptr_t hk47_slot(uintptr_t creature, unsigned mask) {
        const auto inventory = kja_item_native::field<uintptr_t>(creature, 0x1150);
        using Slot = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
        return inventory ? reinterpret_cast<Slot>(0x6d0620)(inventory, mask) : 0;
    }

    static bool hk47_equipped(uintptr_t creature, uintptr_t item, unsigned property,
                              kja_hk47kit01::Ability tool) {
        using kja_item_native::field;
        const unsigned slot = kja_hk47kit01::utility_slot(
            item, hk47_slot(creature, 0x80), hk47_slot(creature, 0x100));
        if (!slot) return false;
        const auto prop = ek04_item_property(item, property);
        if (!prop || !field<uint8_t>(prop, 12)) return false;
        const auto spell = field<uint16_t>(prop, 2);
        if (kja_hk47kit01::ability(spell) != tool) return false;
        const auto row = kja_item_native::row(spell);
        const bool rocket = tool == kja_hk47kit01::Ability::rocket;
        const char* script = rocket ? "k_sup_grenade" : "k_sup_droid";
        if (!row || !kja_item_native::script_is(row, script)) return false;
        const auto cost = field<uint16_t>(prop, 6);
        const auto sub = field<uint8_t>(prop, 17);
        if (rocket && (property || sub != 255 || cost != 6 || ek04_item_property(item, 1))) return false;
        if (sub != 255 && !(field<uint32_t>(item, 0x2d4) & (1u << (sub & 31)))) return false;
        const auto uses = reinterpret_cast<uint16_t(__thiscall*)(uintptr_t,uint8_t)>(0x603b50)(
            item, uint8_t(property));
        const bool usable = (rocket ? uses >= 1 && uses <= 3 : uses || cost == 7 || cost == 13) &&
            reinterpret_cast<bool(__thiscall*)(uintptr_t,uintptr_t,int,int)>(0x5d2f80)(creature,item,0,0);
        return kja_hk47kit01::permits(tool, slot, field<uint32_t>(item, 0x0c), true, usable, true, rocket);
    }

    static uintptr_t hk47_resolve_item(uint32_t item) {
        const auto server = kja_item_native::server();
        return server && item && item != NONE ? kja_item_native::resolve(server, item, true) : 0;
    }

    bool hk47_matching(uintptr_t creature, const kja_e08::Item& wanted) {
        __try {
            const auto item = hk47_resolve_item(wanted.item);
            kja_hk47kit01::Ability tool{};
            return hk47_device(item, wanted.property, tool) &&
                tool == kja_hk47kit01::ability(wanted.spell) &&
                hk47_equipped(creature, item, wanted.property, tool);
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            nat::fail("HK47KIT01 utility slot");
            return false;
        }
    }

    void hk47_replace_grant(unsigned index, kja_hk47kit01::Grant next, const char* reason) {
        auto& record = hk47_grants[index];
        const auto previous = record;
        const unsigned events = record.update(next);
        const auto event = [&](const char* name, const kja_hk47kit01::Grant& g) {
            if (log) log("HUNTERITEMS144 hk47 %s host=%u area=%08x actor=%08x gen=%u item=%08x prop=%u slot=%x ability=%s reason=%s",
                name,g.host,g.area,g.actor,g.generation,g.item,g.property,index ? 0x100u : 0x80u,
                kja_hk47kit01::name(g.tool),reason);
        };
        if (events & 1u) event("withdraw",previous);
        if (events & 2u) event("grant",record);
    }

    void hk47_poll_grant(uint32_t nextArea, uint32_t host) {
        const bool current = hk47_guard_enabled() && !in.loading && host &&
            nextArea && nextArea != NONE;
        if (!current || hk47_grants[0].host != host || hk47_grants[0].area != nextArea ||
            hk47_grants[1].host != host || hk47_grants[1].area != nextArea) {
            for (unsigned i=0; i<2; ++i) {
                const auto& old = hk47_grants[i];
                if (!current || (old.identity && (old.host != host || old.area != nextArea)))
                    hk47_replace_grant(i,{},"scope");
            }
        }
        if (!current) { hk47_grant_scan = 0; return; }
        if (ms() < hk47_grant_scan) return;
        hk47_grant_scan = ms() + 250;
        kja_hk47kit01::Grant next[2]{};
        __try {
            for (int seat=0; seat<3; ++seat) {
                const auto actor = kja_companion_native::member_raw(seat);
                const auto creature = actor && actor != NONE ? nat::creature(actor) : 0;
                if (!hk47_party(creature, actor) || kja_cb_native::hp(creature) <= 0 ||
                    kja_item_native::field<uint32_t>(creature, 0x90) != nextArea) continue;
                const auto gen = generation(actor);
                for (unsigned i=0; i<2; ++i) {
                    const auto item = hk47_slot(creature,i ? 0x100u : 0x80u);
                    for (unsigned p=0; item && p<16 && ek04_item_property(item,p); ++p) {
                        kja_hk47kit01::Ability tool{};
                        if (!hk47_device(item,p,tool) || !hk47_equipped(creature,item,p,tool)) continue;
                        next[i] = {actor,gen,host,nextArea,kja_item_native::field<uint32_t>(item,0x14),p,creature,tool};
                        break;
                    }
                }
                break;
            }
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            nat::fail("HK47KIT01 party readback");
            next[0] = next[1] = {};
        }
        for (unsigned i=0; i<2; ++i) hk47_replace_grant(i,next[i],"equipment_or_party");
    }

    bool hk47_ai(int i, uintptr_t creature) {
        const auto& grant = slot[i].grant;
        return hk47_live() && grant.object_id != player && kja_companion::ally(grant) &&
            suppression_slot02(grant.object_id, creature) == i &&
            hk47_party(creature, grant.object_id);
    }

    bool hk47_flame_target(uint32_t actor, uint32_t target, float range) {
        if (target == player || kja_companion_native::member(target) ||
            !kja_hk47kit01::flame_range(range)) return false;
        // The leader is omitted from the native combat entity list used by ek04_hk_clear.
        nat::Facts from{}, to{}, leader{};
        if (!nat::facts(actor, from, false) || !nat::facts(target, to, false) ||
            !nat::facts(player, leader, false) || leader.area != area ||
            !kja_items::finite(leader.feet)) return false;
        const kja_vec3 axis{to.feet.x-from.feet.x, to.feet.y-from.feet.y, to.feet.z-from.feet.z};
        const kja_vec3 p{leader.feet.x-from.feet.x, leader.feet.y-from.feet.y, leader.feet.z-from.feet.z};
        const float t = std::max(0.0f, std::min(1.0f, (axis.x*p.x+axis.y*p.y+axis.z*p.z)/(range*range)));
        const float x=p.x-t*axis.x, y=p.y-t*axis.y, z=p.z-t*axis.z;
        return x*x+y*y+z*z > 2.25f;
    }

    bool hk47_releasing(const kja_e08::Pending& p) const {
        return hk47_release.active && hk47_release.actor == p.actor &&
            hk47_release.generation == p.generation && hk47_release.release_epoch == p.release_epoch;
    }

    bool hk47_blocks(uint32_t actor, uint32_t generation) const {
        return hk47_release.active && hk47_release.actor == actor &&
            hk47_release.generation == generation && devices08.blocks(actor, generation, ms());
    }

    int hk47_gate(uintptr_t creature, uint32_t item_id, unsigned property) {
        if (!hk47_guard_enabled() || !creature) return -1;
        __try {
            const auto item = hk47_resolve_item(item_id);
            kja_hk47kit01::Ability tool{};
            if (!hk47_device(item, property, tool)) return -1;
            const auto actor = id_of(creature);
            if (!hk47_identity(creature, actor)) return -1;
            if (!in.loading && hk47_party(creature, actor) && kja_cb_native::hp(creature) > 0 &&
                kja_item_native::field<uint32_t>(creature, 0x90) == area &&
                hk47_equipped(creature, item, property, tool)) return 1;
            hk47_log("refuse", actor, item_id, tool, "equipment_or_party_changed");
            return 0;
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            nat::fail("HK47KIT01 item action");
            return 0;
        }
    }

    static uint32_t hk47_cast_count(uintptr_t creature, uintptr_t& round) {
        __try {
            round = kja_item_native::field<uintptr_t>(creature, 0x10dc);
            return round ? kja_item_native::field<uint32_t>(round, 0xab8) : 0;
        } __except(EXCEPTION_EXECUTE_HANDLER) { round = 0; return 0; }
    }

    int hk47_cast(uintptr_t creature, uintptr_t action) {
        using kja_item_native::field;
        if (!hk47_guard_enabled() || !action || field<uint32_t>(action, 0) != 0x2e) return -1;
        const auto count = field<uint16_t>(action, 0x6e);
        // A committed action with the native follow-through marker only finishes recovery.
        if (count < 7 || (count >= 12 && field<uint32_t>(action, 0x5c))) return -1;
        const uint32_t item = field<uint32_t>(action, 0x38);
        const auto property=field<uint32_t>(action,0x3c);
        const int bhabil=bhabil_rocket_action_guard(creature,action,item,property);
        if (bhabil==0) return 3;
        const int gate = bhabil>0?1:hk47_gate(creature,item,property);
        if (gate <= 0) return gate < 0 ? -1 : 3;
        if (hk47_native_busy) return 1;
        const auto actor = id_of(creature);
        const auto prop = ek04_item_property(hk47_resolve_item(item), field<uint32_t>(action, 0x3c));
        const auto tool = bhabil>0?kja_hk47kit01::Ability::rocket:
            kja_hk47kit01::ability(field<uint16_t>(prop, 2));
        const uint32_t spell = bhabil>0 ? 190 : field<uint16_t>(prop,2);
        const kja_e08::Item device{item,property,spell,true};
        const auto target = field<uint32_t>(action,0x44);
        const auto slot = kja_hk47kit01::utility_slot(hk47_resolve_item(item),
            hk47_slot(creature,0x80),hk47_slot(creature,0x100));
        uint16_t charges=0;
        const bool sampled = hk_flame_uses(device,charges);
        uintptr_t before_round = 0, after_round = 0;
        const auto before = hk47_cast_count(creature, before_round);
        int result = 3;
        hk47_native_busy = true;
        __try {
            result = kja_item_runtime::original(creature, action);
            if (nat::creature(actor) == creature) {
                const auto after = hk47_cast_count(creature, after_round);
                if (before_round && before_round == after_round && after == before + 1u) {
                    hk47_log("fire",actor,item,tool,"native_cast_counter");
                    uint16_t left=charges;
                    const bool paid=sampled && hk_flame_uses(device,left) && kja_hk47kit01::paid(charges,left);
                    if(log)log("HUNTERITEMS144 hk47 use host=%u area=%08x actor=%08x gen=%u item=%08x prop=%u slot=%x spell=%u target=%08x target_gen=%u cast=%u before=%u after=%u paid=%d",
                        combat_context.host_epoch,area,actor,generation(actor),item,property,slot,spell,target,
                        generation(target),after,unsigned(charges),unsigned(left),int(paid));
                    if (bhabil>0 && !bhabil_rocket_committed) {
                        bhabil_rocket_committed=true;
                        if(log)log("BHABILCLASS02 hk47 native_cast actor=%08x target=%08x gen=%u item=%08x before=%u after=%u paid=%d",
                            actor,hk47_release.target,hk47_release.target_generation,item,
                            unsigned(charges),unsigned(left),int(paid));
                    }
                }
                if (bhabil>0 && result!=1 && result!=4) bhabil_rocket_until=0;
            }
        } __finally { hk47_native_busy = false; }
        return result;
    }
