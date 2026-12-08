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
    return !_stricmp(tag, "HK47") && kja_dm01_k2::model_of(creature, model) && !_stricmp(model, "p_hk47") &&
           kja_droid_native::appearance_label(creature, label) && !_stricmp(label, expected);
}

bool hk47_party(uintptr_t creature, uint32_t actor) {
    return hk47_identity(creature, actor) && kja_companion_native::member(actor) && !kja_tame_native::member(actor);
}

void hk47_log(const char* event, uint32_t actor, uint32_t item, kja_hk47kit01::Ability tool, const char* reason) {
    if (log)
        log("HK47KIT01 %s actor=%08x item=%08x ability=%s reason=%s", event, actor, item, kja_hk47kit01::name(tool),
            reason);
}

// Return true for recognized device actions, even when the current slot check refuses. The flame property
// identifies the stock droid flamethrower. The rocket also needs the exact HKAI01 item tag and its one finite
// property.
static bool hk47_device(uintptr_t item, unsigned property, kja_hk47kit01::Ability& tool) {
    if (!item || property > 255) return false;
    using kja_item_native::field;
    const auto prop = ek04_item_property(item, property);
    if (!prop || field<uint16_t>(prop, 0) != 10 || field<uint32_t>(item, 0x0c) != kja_hk47kit01::utility_base)
        return false;
    tool = kja_hk47kit01::ability(field<uint16_t>(prop, 2));
    if (tool == kja_hk47kit01::Ability::flame) return true;
    if (tool != kja_hk47kit01::Ability::rocket) return false;
    const auto* tag = field<const char*>(item, 0x28);
    return tag && (!_stricmp(tag, "hka01_wrist") || !_stricmp(tag, "kja_hkwrist57")); // The combined utility
}

static uintptr_t hk47_slot(uintptr_t creature, unsigned mask) {
    const auto inventory = kja_item_native::field<uintptr_t>(creature, 0x1150);
    using Slot = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
    return inventory ? reinterpret_cast<Slot>(0x6d0620)(inventory, mask) : 0;
}

static bool hk47_equipped(uintptr_t creature, uintptr_t item, unsigned property, kja_hk47kit01::Ability tool) {
    using kja_item_native::field;
    const unsigned slot = kja_hk47kit01::utility_slot(item, hk47_slot(creature, 0x80), hk47_slot(creature, 0x100));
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
    const auto* tag57 = field<const char*>(item, 0x28);
    const bool gear57 = tag57 && !_stricmp(tag57, "kja_hkwrist57"); // Rocket at its own index, shared charges
    if (rocket &&
        (gear57 ? (sub != 255 || cost != 6) : (property || sub != 255 || cost != 6 || ek04_item_property(item, 1))))
        return false;
    if (sub != 255 && !(field<uint32_t>(item, 0x2d4) & (1u << (sub & 31)))) return false;
    const auto uses = reinterpret_cast<uint16_t(__thiscall*)(uintptr_t, uint8_t)>(0x603b50)(item, uint8_t(property));
    const bool usable =
        (rocket ? uses >= 1 && (gear57 || uses <= 3) : uses || cost == 7 || cost == 13) &&
        reinterpret_cast<bool(__thiscall*)(uintptr_t, uintptr_t, int, int)>(0x5d2f80)(creature, item, 0, 0);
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
        return hk47_device(item, wanted.property, tool) && tool == kja_hk47kit01::ability(wanted.spell) &&
               hk47_equipped(creature, item, wanted.property, tool);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("HK47KIT01 utility slot");
        return false;
    }
}

void hk47_replace_grant(unsigned index, kja_hk47kit01::Grant next, const char* reason) {
    auto& record = hk47_grants[index];
    const auto previous = record;
    const unsigned events = record.update(next);
    const auto event = [&](const char* name, const kja_hk47kit01::Grant& g) {
        if (log)
            log("HUNTERITEMS144 hk47 %s host=%u area=%08x actor=%08x gen=%u item=%08x prop=%u slot=%x ability=%s reason=%s",
                name, g.host, g.area, g.actor, g.generation, g.item, g.property, index ? 0x100u : 0x80u,
                kja_hk47kit01::name(g.tool), reason);
    };
    if (events & 1u) event("withdraw", previous);
    if (events & 2u) event("grant", record);
}

void hk47_poll_grant(uint32_t nextArea, uint32_t host) {
    const bool current = hk47_guard_enabled() && !in.loading && host && nextArea && nextArea != NONE;
    if (!current || hk47_grants[0].host != host || hk47_grants[0].area != nextArea || hk47_grants[1].host != host ||
        hk47_grants[1].area != nextArea) {
        for (unsigned i = 0; i < 2; ++i) {
            const auto& old = hk47_grants[i];
            if (!current || (old.identity && (old.host != host || old.area != nextArea)))
                hk47_replace_grant(i, {}, "scope");
        }
    }
    if (!current) {
        hk47_grant_scan = 0;
        return;
    }
    if (ms() < hk47_grant_scan) return;
    hk47_grant_scan = ms() + 250;
    kja_hk47kit01::Grant next[2]{};
    __try {
        for (int seat = 0; seat < 3; ++seat) {
            const auto actor = kja_companion_native::member_raw(seat);
            const auto creature = actor && actor != NONE ? nat::creature(actor) : 0;
            if (!hk47_party(creature, actor) || kja_cb_native::hp(creature) <= 0 ||
                kja_item_native::field<uint32_t>(creature, 0x90) != nextArea)
                continue;
            const auto gen = generation(actor);
            for (unsigned i = 0; i < 2; ++i) {
                const auto item = hk47_slot(creature, i ? 0x100u : 0x80u);
                for (unsigned p = 0; item && p < 16 && ek04_item_property(item, p); ++p) {
                    kja_hk47kit01::Ability tool{};
                    if (!hk47_device(item, p, tool) || !hk47_equipped(creature, item, p, tool)) continue;
                    next[i] = {actor, gen,      host, nextArea, kja_item_native::field<uint32_t>(item, 0x14),
                               p,     creature, tool};
                    break;
                }
            }
            break;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("HK47KIT01 party readback");
        next[0] = next[1] = {};
    }
    // The party fit moved to hklock57_party_poll (Classic + JKA); the equip-screen lock is appearance.2da data.
    for (unsigned i = 0; i < 2; ++i) hk47_replace_grant(i, next[i], "equipment_or_party");
}

// One-time load upgrade of the player's combined wrist item kja_bhrocket (rocket 325 + flame 323
// + stun 116 + bolt 324).
// member wearing an older kja_bhrocket in the right arm gets a fresh one from the template, equipped in its place,
// and the old one is destroyed. Both modes, every 2 s; at most 8 attempts per session.
bool wristbolt57_on = true, wristbolt57_dead = false, wristbolt57_want57b = true; // + the arrival rocket
uint64_t wristbolt57_next = 0;
uint32_t wristbolt57_tried[8]{};
unsigned wristbolt57_ntried = 0, wristbolt57_done = 0;
bool wristbolt57_has(uintptr_t item, uint16_t spell) {
    for (unsigned p = 0; p < 8; ++p) {
        const auto prop = ek04_item_property(item, p);
        if (!prop) break;
        if (kja_item_native::field<uint16_t>(prop, 0) == 10 && kja_item_native::field<uint16_t>(prop, 2) == spell)
            return true;
    }
    return false;
}
// The arrival rocket property = a cast-spell property whose row runs kja_bh57b (K2 335, K1 336).
bool wristbolt57_has57b(uintptr_t item) {
    for (unsigned p = 0; p < 8; ++p) {
        const auto prop = ek04_item_property(item, p);
        if (!prop) break;
        if (kja_item_native::field<uint16_t>(prop, 0) != 10) continue;
        const auto row = kja_item_native::row(kja_item_native::field<uint16_t>(prop, 2));
        if (row && kja_item_native::script_is(row, "kja_bh57b")) return true;
    }
    return false;
}
bool wristbolt57_fresh57b(uint32_t id) {
    __try {
        const auto s = kja_item_native::server();
        const auto it = s ? kja_item_native::resolve(s, id, true) : 0;
        return it && wristbolt57_has57b(it);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// TSL DestroyObject = action 241 (object oDestroy, float fDelay, int bNoFade, float fDelayUntilFade, int
// nHideFeedback); pop order = declaration order, so the last parameter is pushed first. StackPushFloat = 0x6fda00.
bool wristbolt57_destroy(const kja_testkit_native::Vm& v, uint32_t id) {
    using PushF = int(__thiscall*)(uintptr_t, float);
    const int size = kja_testkit_native::depth(v);
    bool ok = false;
    __try {
        if (kja_testkit_native::push_int(v, 1) && reinterpret_cast<PushF>(0x6fda00)(v.vm, 0.f) &&
            kja_testkit_native::push_int(v, 1) && reinterpret_cast<PushF>(0x6fda00)(v.vm, 0.f) &&
            kja_testkit_native::push_object(v, id) && kja_testkit_native::run(v, 241, 5) >= 0)
            ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    kja_testkit_native::restore(v, size);
    return ok;
}
bool wristbolt57_both(uint32_t id) {
    __try {
        const auto s = kja_item_native::server();
        const auto it = s ? kja_item_native::resolve(s, id, true) : 0;
        return it && wristbolt57_has(it, 324) && wristbolt57_has(it, 116);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void wristbolt57_poll(uint32_t nextArea) {
    if (!wristbolt57_on || wristbolt57_dead || wristbolt57_ntried >= 8 || nat::faulted || in.loading || !nextArea ||
        nextArea == NONE || ms() < wristbolt57_next)
        return;
    wristbolt57_next = ms() + 2000;
    uint32_t actor57 = 0, old57 = 0;
    bool had324 = false, had116 = false;
    __try {
        for (int seat = 0; seat < 3 && !actor57; ++seat) {
            const auto actor = kja_companion_native::member_raw(seat);
            const auto c = actor && actor != NONE ? nat::creature(actor) : 0;
            if (!c || kja_item_native::field<uint32_t>(c, 0x90) != nextArea) continue;
            const auto inventory = kja_item_native::field<uintptr_t>(c, 0x1150);
            const auto item =
                inventory ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x6d0620)(inventory, 256u)
                          : 0;
            const auto* tag = item ? kja_item_native::field<const char*>(item, 0x28) : nullptr;
            if (!tag || _stricmp(tag, "kja_bhrocket") || kja_item_native::field<uint32_t>(item, 0x0c) != 117) continue;
            const bool b324 = wristbolt57_has(item, 324), b116 = wristbolt57_has(item, 116);
            const uint32_t id = kja_item_native::field<uint32_t>(item, 0x14);
            if (b324 && b116 && (!wristbolt57_want57b || wristbolt57_has57b(item))) continue;
            bool tried = false;
            for (unsigned t = 0; t < wristbolt57_ntried; ++t) tried = tried || wristbolt57_tried[t] == id;
            if (tried) continue;
            actor57 = actor;
            old57 = id;
            had324 = b324;
            had116 = b116;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("WRISTBOLT57 readback");
        return;
    }
    if (!actor57) return;
    kja_testkit_native::Vm vm{};
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok) return; // VM busy: next pass
    wristbolt57_tried[wristbolt57_ntried++] = old57;
    const char* mode = live() ? "jka" : "classic";
    auto refused = [&](const char* reason) {
        if (log)
            log("WRISTBOLT57 upgrade_refused actor=%08x old=%08x had324=%d had116=%d reason=%s mode=%s", actor57, old57,
                int(had324), int(had116), reason, mode);
    };
    kja_testkit_native::ItemInfo fresh{};
    if (!kja_testkit_native::create(vm, "kja_bhrocket", actor57, 1, true, fresh) || !fresh.valid) {
        refused("create");
        return;
    }
    if (!wristbolt57_both(fresh.id)) { // the installed template is older than WRISTBOLT57: stop for this session
        wristbolt57_destroy(vm, fresh.id);
        wristbolt57_dead = true;
        refused("template");
        return;
    }
    if (wristbolt57_want57b && !wristbolt57_fresh57b(fresh.id)) { // The template has no arrival rocket
        wristbolt57_want57b = false;
        if (log) log("WRISTCLASSIC57B template without the kja_bh57b property: old items keep the instant rocket");
        if (had324 && had116) {
            wristbolt57_destroy(vm, fresh.id);
            refused("template57b");
            return;
        }
    }
    if (!ek04_equip(vm, actor57, fresh.id, 8)) {
        wristbolt57_destroy(vm, fresh.id);
        refused("equip");
        return;
    }
    const bool destroyed = wristbolt57_destroy(vm, old57);
    ++wristbolt57_done;
    if (log)
        log("WRISTBOLT57 upgrade actor=%08x old=%08x new=%08x had324=%d had116=%d equipped=1 old_destroyed=%d mode=%s upgrades=%u",
            actor57, old57, fresh.id, int(had324), int(had116), int(destroyed), mode, wristbolt57_done);
}

// HK-47's right arm lock is data (row 3 = 256). This poll runs in BOTH modes (not behind hk47_guard_enabled): fit
// the built-in utility when HK-47 has none, keep it at 50 charges (built in = never runs dry).
uint64_t hklock57_next = 0, hklock57_logAt = 0;
unsigned hklock57_refills = 0;
void hklock57_party_poll(uint32_t nextArea) {
    if (!hkgear57_on || nat::faulted || in.loading || !nextArea || nextArea == NONE || ms() < hklock57_next) return;
    hklock57_next = ms() + 1000;
    uint32_t actor57 = 0, item57 = 0;
    uintptr_t util = 0;
    int was = -1;
    __try {
        for (int seat = 0; seat < 3; ++seat) {
            const auto actor = kja_companion_native::member_raw(seat);
            const auto creature = actor && actor != NONE ? nat::creature(actor) : 0;
            if (!hk47_party(creature, actor) || kja_cb_native::hp(creature) <= 0 ||
                kja_item_native::field<uint32_t>(creature, 0x90) != nextArea)
                continue;
            actor57 = actor;
            util = hkgear57_worn(actor);
            if (util) {
                auto& charges = kja_item_native::field<int>(util, 0x298); // built in: never runs dry
                if (charges < 50) {
                    was = charges;
                    charges = 50;
                    item57 = kja_item_native::field<uint32_t>(util, 0x14);
                }
            }
            break;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("HKLOCK57 party readback");
        return;
    }
    if (was >= 0) {
        ++hklock57_refills;
        if (log && ms() >= hklock57_logAt) {
            hklock57_logAt = ms() + 30000;
            log("HKLOCK57 refill actor=%08x item=%08x charges=%d->50 refills=%u mode=%s", actor57, item57, was,
                hklock57_refills, live() ? "jka" : "classic");
        }
    }
    if (actor57 && !util) {
        kja_testkit_native::Vm vm57{};
        if (kja_testkit_native::open(vm57) == kja_testkit_native::Open::ok)
            hkgear57_fit(vm57, actor57, true, live() ? "party_jka" : "party_classic");
    }
}

bool hk47_ai(int i, uintptr_t creature) {
    const auto& grant = slot[i].grant;
    return hk47_live() && grant.object_id != player && kja_companion::ally(grant) &&
           suppression_slot02(grant.object_id, creature) == i && hk47_party(creature, grant.object_id);
}

bool hk47_flame_target(uint32_t actor, uint32_t target, float range) {
    if (target == player || kja_companion_native::member(target) || !kja_hk47kit01::flame_range(range)) return false;
    // The leader is omitted from the native combat entity list used by ek04_hk_clear.
    nat::Facts from{}, to{}, leader{};
    if (!nat::facts(actor, from, false) || !nat::facts(target, to, false) || !nat::facts(player, leader, false) ||
        leader.area != area || !kja_items::finite(leader.feet))
        return false;
    const kja_vec3 axis{to.feet.x - from.feet.x, to.feet.y - from.feet.y, to.feet.z - from.feet.z};
    const kja_vec3 p{leader.feet.x - from.feet.x, leader.feet.y - from.feet.y, leader.feet.z - from.feet.z};
    const float t = std::max(0.0f, std::min(1.0f, (axis.x * p.x + axis.y * p.y + axis.z * p.z) / (range * range)));
    const float x = p.x - t * axis.x, y = p.y - t * axis.y, z = p.z - t * axis.z;
    return x * x + y * y + z * z > 2.25f;
}

bool hk47_releasing(const kja_e08::Pending& p) const {
    return hk47_release.active && hk47_release.actor == p.actor && hk47_release.generation == p.generation &&
           hk47_release.release_epoch == p.release_epoch;
}

bool hk47_blocks(uint32_t actor, uint32_t generation) const {
    return hk47_release.active && hk47_release.actor == actor && hk47_release.generation == generation &&
           devices08.blocks(actor, generation, ms());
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
            kja_item_native::field<uint32_t>(creature, 0x90) == area && hk47_equipped(creature, item, property, tool))
            return 1;
        hk47_log("refuse", actor, item_id, tool, "equipment_or_party_changed");
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("HK47KIT01 item action");
        return 0;
    }
}

static uint32_t hk47_cast_count(uintptr_t creature, uintptr_t& round) {
    __try {
        round = kja_item_native::field<uintptr_t>(creature, 0x10dc);
        return round ? kja_item_native::field<uint32_t>(round, 0xab8) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        round = 0;
        return 0;
    }
}

int hk47_cast(uintptr_t creature, uintptr_t action) {
    using kja_item_native::field;
    if (!hk47_guard_enabled() || !action || field<uint32_t>(action, 0) != 0x2e) return -1;
    const auto count = field<uint16_t>(action, 0x6e);
    // A committed action with the native follow-through marker only finishes recovery.
    if (count < 7 || (count >= 12 && field<uint32_t>(action, 0x5c))) return -1;
    const uint32_t item = field<uint32_t>(action, 0x38);
    const auto property = field<uint32_t>(action, 0x3c);
    const int bhabil = bhabil_rocket_action_guard(creature, action, item, property);
    if (bhabil == 0) return 3;
    const int gate = bhabil > 0 ? 1 : hk47_gate(creature, item, property);
    if (gate <= 0) return gate < 0 ? -1 : 3;
    if (hk47_native_busy) return 1;
    const auto actor = id_of(creature);
    const auto prop = ek04_item_property(hk47_resolve_item(item), field<uint32_t>(action, 0x3c));
    const auto tool = bhabil > 0 ? kja_hk47kit01::Ability::rocket : kja_hk47kit01::ability(field<uint16_t>(prop, 2));
    const uint32_t spell = bhabil > 0 ? 190 : field<uint16_t>(prop, 2);
    const kja_e08::Item device{item, property, spell, true};
    const auto target = field<uint32_t>(action, 0x44);
    const auto slot =
        kja_hk47kit01::utility_slot(hk47_resolve_item(item), hk47_slot(creature, 0x80), hk47_slot(creature, 0x100));
    uint16_t charges = 0;
    const bool sampled = hk_flame_uses(device, charges);
    uintptr_t before_round = 0, after_round = 0;
    const auto before = hk47_cast_count(creature, before_round);
    int result = 3;
    hk47_native_busy = true;
    __try {
        result = kja_item_runtime::original(creature, action);
        if (nat::creature(actor) == creature) {
            const auto after = hk47_cast_count(creature, after_round);
            if (before_round && before_round == after_round && after == before + 1u) {
                hk47_log("fire", actor, item, tool, "native_cast_counter");
                uint16_t left = charges;
                const bool paid = sampled && hk_flame_uses(device, left) && kja_hk47kit01::paid(charges, left);
                if (log)
                    log("HUNTERITEMS144 hk47 use host=%u area=%08x actor=%08x gen=%u item=%08x prop=%u slot=%x spell=%u target=%08x target_gen=%u cast=%u before=%u after=%u paid=%d",
                        combat_context.host_epoch, area, actor, generation(actor), item, property, slot, spell, target,
                        generation(target), after, unsigned(charges), unsigned(left), int(paid));
                if (bhabil > 0 && !bhabil_rocket_committed) {
                    bhabil_rocket_committed = true;
                    if (log)
                        log("BHABILCLASS02 hk47 native_cast actor=%08x target=%08x gen=%u item=%08x before=%u after=%u paid=%d",
                            actor, hk47_release.target, hk47_release.target_generation, item, unsigned(charges),
                            unsigned(left), int(paid));
                }
            }
            if (bhabil > 0 && result != 1 && result != 4) bhabil_rocket_until = 0;
        }
    } __finally {
        hk47_native_busy = false;
    }
    return result;
}
