// ENEMY01 game-thread member implementation, after ENEMYKIT04.
struct DroidGearSeat53 {
    uint32_t actor = NONE, generation = 0, epoch = 0;
    unsigned mask = 0, logged_rolls = 0;
    uint64_t log_again = 0;
    bool checked = false, ready = false;
    const char* why = nullptr;
    unsigned whys = 0; // The last logged gate
};
DroidGearSeat53 droidgear53_seat[KJA_NPC_SLOTS]{};
// Every exit of the gear step is named in the log. Before this a droid that failed a gate got no line at all.
unsigned droidgear53_why_lines = 0;
void droidgear53_wait(int i, const char* why, int a = 0, int b = 0) {
    auto& seat = droidgear53_seat[i];
    if (!why || seat.why == why || seat.whys >= 6 || droidgear53_why_lines >= 200) return;
    seat.why = why;
    ++seat.whys;
    ++droidgear53_why_lines;
    if (log)
        log("DROIDGEAR53 wait id=%08x gen=%u why=%s a=%d b=%d", slot[i].grant.object_id, slot[i].grant.generation, why,
            a, b);
}
void droidgear53_skip(int i, const char* why, int a = 0, int b = 0) {
    if (droidgear53_why_lines >= 200) return;
    ++droidgear53_why_lines;
    if (log)
        log("DROIDGEAR53 skip id=%08x gen=%u why=%s a=%d b=%d", slot[i].grant.object_id, slot[i].grant.generation, why,
            a, b);
}
bool droidgear53_on = false, droidgear53_fault = false;
uint64_t droidgear53_next = 0;

void droidgear53_configure(const wchar_t* ini) {
    droidgear53_on =
        GetPrivateProfileIntW(L"kja", L"droidgear53", 1, ini) != 0 &&
        GetPrivateProfileIntW(L"droidgear53", ek04_campaign_k1 ? L"k1_enabled" : L"k2_enabled", 1, ini) != 0;
}

static bool droidgear53_pin(const kja_testkit_native::Vm& v, unsigned id, uintptr_t address, const char* bytes) {
    return reinterpret_cast<const uintptr_t*>(v.table)[id] == address &&
           !memcmp(reinterpret_cast<const void*>(address), bytes, 8);
}

static bool droidgear53_pins(const kja_testkit_native::Vm& v) {
    return droidgear53_pin(v, 31, 0x66f480, "\x55\x8b\xec\x6a\xff\x68\xeb\x9d") &&
           droidgear53_pin(v, 455, 0x687790, "\x55\x8b\xec\x83\xec\x1c\x89\x4d") &&
           droidgear53_pin(v, 681, 0x682e10, "\x55\x8b\xec\x83\xec\x2c\x89\x4d") &&
           droidgear53_pin(v, 682, 0x692240, "\x55\x8b\xec\x83\xec\x2c\x89\x4d") &&
           droidgear53_pin(v, 715, 0x696890, "\x55\x8b\xec\x83\xec\x18\x89\x4d") &&
           droidgear53_pin(v, 786, 0x6884b0, "\x55\x8b\xec\x83\xec\x2c\x89\x4d");
}

static bool droidgear53_min_one(const kja_testkit_native::Vm& vm, uint32_t actor) {
    namespace tn = kja_testkit_native;
    int value = -1;
    const bool ok =
        tn::push_object(vm, actor) && tn::run(vm, 715, 1) >= 0 &&
        reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(kja_sabergui_native::vmaddr::pop_int)(vm.vm, &value) != 0;
    tn::restore(vm, 0);
    return !ok || tn::depth(vm) != 0 || value != 0;
}

static bool droidgear53_safe_item(const kja_testkit_native::Vm& vm, uint32_t id) {
    namespace locals = kja_sabergui_native::sbr2host;
    if (!id || id == NONE) return true;
    bool plot = false;
    char tag[33]{};
    return locals::plot_flag(vm, id, plot) && !plot && locals::tag(vm, id, tag) && _stricmp(tag, "vibrocutter2") != 0 &&
           _stricmp(tag, "801_access51") != 0;
}

// Self-test of t355ff, both spawned mining droids ended with "skip... why=inventory" and nothing said which read or
// item refused. The inventory guard names it in this text (the checks and their order are those of
// droidgear53_safe_item).
//   slot_read slot=N | equipped slot=N item=.. Why=W tag=T | carried_count count=N | carried index=N item=.. Why=W tag=T
//   W = plot_read | plot_item | tag_read | quest_item
char droidgear53_inv_why[128]{};
static const char* droidgear53_item_why(const kja_testkit_native::Vm& vm, uint32_t id, char (&tag)[33]) {
    namespace locals = kja_sabergui_native::sbr2host;
    tag[0] = 0;
    if (!id || id == NONE) return nullptr;
    bool plot = false;
    if (!locals::plot_flag(vm, id, plot)) return "plot_read";
    if (plot) {
        // It is our test token, not game gear: the caller lets it pass and names it.
        if (locals::tag(vm, id, tag) && !_stricmp(tag, "KJA363_SPAWN_MARK")) return "spawn_mark";
        return "plot_item";
    }
    if (!locals::tag(vm, id, tag)) return "tag_read";
    return _stricmp(tag, "vibrocutter2") != 0 && _stricmp(tag, "801_access51") != 0 ? nullptr : "quest_item";
}

static bool droidgear53_inventory(
    const kja_testkit_native::Vm& vm, uint32_t actor, uintptr_t creature, uint32_t (&equipped)[20],
    char (&droidgear53_inv_why)[128]) { // patch_v026: static function, the caller passes the member buffer
    droidgear53_inv_why[0] = 0;
    char tag[33]{};
    for (int n = 0; n < 20; ++n) {
        if (!kja_testkit_native::in_slot(vm, n, actor, equipped[n])) {
            std::snprintf(droidgear53_inv_why, sizeof droidgear53_inv_why, "slot_read slot=%d", n);
            return false;
        }
        if (const char* why = droidgear53_item_why(vm, equipped[n], tag)) {
            std::snprintf(droidgear53_inv_why, sizeof droidgear53_inv_why, "equipped slot=%d item=%08x why=%s tag=%s",
                          n, equipped[n], why, tag);
            if (strcmp(why, "spawn_mark")) return false; // The console spawn marker passes
        }
    }

    const auto repo = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x58a2c0)(creature, 1);
    const int count = repo ? nat::field<int>(repo, 0x10) : -1;
    if (count < 0 || count > 48) {
        std::snprintf(droidgear53_inv_why, sizeof droidgear53_inv_why, "carried_count count=%d", count);
        return false;
    }
    for (int n = 0; n < count; ++n) {
        const auto item = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x606100)(repo, n);
        if (!item) continue; // An empty repository entry is not an item (ENEMYKIT04 / NPCMODES01 skip it the same way)
        const uint32_t id = nat::field<uint32_t>(item, 0x14);
        if (const char* why = droidgear53_item_why(vm, id, tag)) {
            std::snprintf(droidgear53_inv_why, sizeof droidgear53_inv_why, "carried index=%d item=%08x why=%s tag=%s",
                          n, id, why, tag);
            if (strcmp(why, "spawn_mark")) return false; // The console spawn marker passes
        }
    }
    return true;
}

static bool droidgear53_grant_feat(kja_racial_native::LoadedStore& feats, uint16_t id) {
    bool present = false;
    return feats.has(id, present) && (present || feats.add(id));
}

static void droidgear53_blaster_feats(kja_racial_native::LoadedStore& feats, const kja_dg53::Set& set, unsigned base) {
    for (unsigned rank = 0; rank < set.rank; ++rank) {
        if (!droidgear53_grant_feat(feats, kja_blaster::feat(set.mode, int(rank)))) break;
    }
    const bool pistol = (base >= 12 && base <= 17) || base == 104;
    const bool rifle = (base >= 18 && base <= 24) || base == 77 || base == 105;
    if (!set.focus || (!pistol && !rifle)) return;
    const uint16_t proficiency = pistol ? 39 : 40, focus = pistol ? 32 : 33, specialization = pistol ? 46 : 47;
    bool qualified = false;
    if (!feats.has(proficiency, qualified)) return;
    if (!qualified) {
        bool universal = false;
        if (!feats.has(93, universal) || !universal || !droidgear53_grant_feat(feats, proficiency)) return;
    }
    if (droidgear53_grant_feat(feats, focus) && set.specialization) droidgear53_grant_feat(feats, specialization);
}

bool droidgear53_item(const kja_testkit_native::Vm& vm, uint32_t actor, kja_racial_native::LoadedStore& feats,
                      const kja_dg53::Device& device, int index, unsigned cap, uint32_t (&equipped)[20],
                      unsigned& created, unsigned& equipped_new) {
    using namespace kja_testkit_native;
    bool qualified = false;
    if (!feats.has(device.requires, qualified) || !qualified) return false;
    const kja_enemykit04::Item binding{device.resref, device.base, device.spell};
    ItemInfo item{};
    uint32_t installed = NONE;
    if (!in_slot(vm, index, actor, installed) || (installed && installed != NONE) ||
        !possessed(vm, actor, device.resref, item))
        return false;
    // A matching carried item is already native stock. Leave its slot and charges alone.
    if (item.valid || kja_chargen5::raw_exists(device.resref, 2025) != 1 ||
        !create(vm, device.resref, actor, 1, true, item) || !item.valid)
        return false;
    ++created;
    const auto server = kja_item_native::server();
    const auto ptr = server ? kja_item_native::resolve(server, item.id, true) : 0;
    char tag[33]{};
    if (!ptr || !droidgear53_safe_item(vm, item.id) || !kja_sabergui_native::sbr2host::tag(vm, item.id, tag) ||
        _stricmp(tag, device.resref))
        return false;
    if (item.base != int(device.base) || item.stack != 1 || item.charges <= 0 ||
        (item.max_charges > 0 && item.charges > item.max_charges) ||
        !ek04_binding(item.id, binding, device.base == 75 ? "k_sup_bands" : "k_sup_droid"))
        return false;
    const auto prop = ek04_item_property(ptr, 0);
    if (!prop || nat::field<uint16_t>(prop, 0) != 10 || nat::field<uint16_t>(prop, 2) != device.spell ||
        nat::field<uint16_t>(prop, 6) != 6 || nat::field<uint8_t>(prop, 17) != 255)
        return false;
    auto& charges = nat::field<int>(ptr, 0x298);
    if (charges != item.charges) return false;
    auto& flags = nat::field<uint32_t>(ptr, 0x2c8);
    flags = kja_npcr::without_drop(flags);
    charges = std::min(charges, int(cap));

    if (!in_slot(vm, index, actor, installed) || (installed && installed != NONE) ||
        !ek04_equip(vm, actor, item.id, index))
        return false;
    ++equipped_new;
    equipped[index] = item.id;
    kja_e08::Item usable[32]{};
    const int count = kja_e08_native::equipped(nat::creature(actor), usable, false, true);
    for (int n = 0; n < count; ++n)
        if (usable[n].item == item.id && usable[n].spell == device.spell) return true;
    return false;
}

static unsigned droidgear53_modes(uint32_t id, const kja_npc_grant& g) {
    const uint16_t wanted[] = {30, 92, 26, 31, 20, 77, 29, 18, 82};
    uint16_t owned[9]{};
    unsigned mask = kja_npcmodes::feat_mask(owned, nat::feats(id, wanted, 9, owned, 9));
    const auto& weapon = g.right.weapon_class == KJA_W_NONE ? g.left : g.right;
    if (weapon.weapon_class != KJA_W_PISTOL && weapon.weapon_class != KJA_W_RIFLE) mask &= ~(1u << kja_blaster::Rapid);
    return mask;
}

void droidgear53_upkeep(int i, uintptr_t creature, const nat::Facts& f) {
    namespace tn = kja_testkit_native;
    namespace locals = kja_sabergui_native::sbr2host;
    using namespace kja_dg53;
    auto& r = slot[i];
    auto& g = r.grant;
    auto& seat = droidgear53_seat[i];
    if (seat.actor != g.object_id || seat.generation != g.generation || seat.epoch != g.owner_epoch)
        seat = {g.object_id, g.generation, g.owner_epoch};
    if (!droidgear53_on || droidgear53_fault || kja_e08_native::faulted || nat::faulted || seat.checked || !live() ||
        ms() < droidgear53_next || !module[0] || !g.generation || !f.valid || f.area != area || f.hp <= 0 ||
        f.head != HEAD_EMPTY || f.commandable != 1 || f.scripted_queue || f.dialog_owner != DIALOG_NONE ||
        r.cast.active || g.object_id == player || kja_companion::ally(g) || !r.active_echo || !droidlive53_on ||
        !r.droidlive53_family || r.droidlive53_family == kja_droidlive::Hk || !kja_enemy02::valid(g) ||
        !kja_e07::machine(g) || (g.flags & KJA_NPC_G_BOSS) || kja_hkai01::tagged(g.reserved[2]) ||
        kja_e09::native_round(g) || !in.requested || !in.action || in.loading || in.gui || in.paused || !in.focus ||
        in.scripted || owner.slot[i].state != KJA_NPC_OWNED || suppression_slot02(g.object_id, creature) != i ||
        (r.effects.mask & (kja_stun::hold_bits | KJA_NPC_E_KNOCKDOWN))) {
        // Name the gate (same tests, in the same order; the throttle and the finished seats stay quiet).
        if (droidgear53_on && !droidgear53_fault && !seat.checked && live() && ms() >= droidgear53_next && module[0] &&
            g.generation && f.valid && f.hp > 0 && g.object_id != player && !kja_companion::ally(g))
            droidgear53_wait(i,
                             kja_e08_native::faulted || nat::faulted          ? "native_fault"
                             : f.area != area                                 ? "area"
                             : f.head != HEAD_EMPTY                           ? "queue_busy"
                             : f.commandable != 1                             ? "uncommandable"
                             : f.scripted_queue                               ? "scripted_queue"
                             : f.dialog_owner != DIALOG_NONE                  ? "dialog"
                             : r.cast.active                                  ? "cast"
                             : !r.active_echo                                 ? "no_echo"
                             : !droidlive53_on                                ? "droidlive_off"
                             : !r.droidlive53_family                          ? "no_family"
                             : r.droidlive53_family == kja_droidlive::Hk      ? "hk_family"
                             : !kja_enemy02::valid(g)                         ? "enemy02"
                             : !kja_e07::machine(g)                           ? "not_machine"
                             : (g.flags & KJA_NPC_G_BOSS)                     ? "boss"
                             : kja_hkai01::tagged(g.reserved[2])              ? "hk_tagged"
                             : kja_e09::native_round(g)                       ? "native_round"
                             : !in.requested || !in.action                    ? "live_off"
                             : in.loading || in.gui || in.paused || !in.focus ? "hold"
                             : in.scripted                                    ? "scene"
                             : owner.slot[i].state != KJA_NPC_OWNED           ? "not_owned"
                             : suppression_slot02(g.object_id, creature) != i ? "suppression"
                                                                              : "stunned",
                             int(f.head), int(f.commandable));
        return;
    }
    if (kja_companion_native::member(g.object_id) || kja_tame_native::member(g.object_id)) {
        seat.checked = true;
        droidgear53_skip(i, "party_member");
        return;
    }

    char tag[32]{};
    kja_companion_native::tag(g.object_id, tag);
    const auto* approved = approval(ek04_campaign_k1, module, tag, kja_dm01_k2::appearance_row(creature));
    if (!approved) {
        seat.checked = true;
        if (droidgear53_why_lines < 200) {
            ++droidgear53_why_lines;
            if (log)
                log("DROIDGEAR53 skip id=%08x gen=%u why=not_approved module=%s tag=%s row=%d", g.object_id,
                    g.generation, module, tag, int(kja_dm01_k2::appearance_row(creature)));
        }
        return;
    }
    if (!scene_actor_allowed02(g.object_id, f) || !droidlive53_hostile(g.object_id, player)) {
        droidgear53_wait(i, "scene_or_not_hostile");
        return;
    }
    uint32_t classes[8]{};
    const int class_count = nat::classes(g.object_id, classes, 8);
    if (class_count != 1 || !kja_enemykit04::droid_class(classes[0])) {
        seat.checked = true;
        droidgear53_skip(i, "class", class_count, int(classes[0]));
        return;
    }

    tn::Vm vm{};
    if (tn::open(vm) != tn::Open::ok || tn::depth(vm) != 0) {
        droidgear53_wait(i, "vm_busy");
        return;
    }
    droidgear53_next = ms() + 100;
    const auto& weapon = g.right.weapon_class == KJA_W_NONE ? g.left : g.right;
    // The native level read gives 0 for the Peragus mining droids ("ENEMY01 grant... level=0"), and level_band(0) = -1
    // made every one of them leave here without a gear set. Unknown level = the player's level (K2 scales encounters to
    // the party), at least 1.
    const unsigned level53 = f.level ? unsigned(f.level) : (player_level ? unsigned(player_level) : 1u);
    const int band = level_band(level53);
    if (band < 0 || !kja_blaster::ranged(weapon.weapon_class)) {
        seat.checked = true;
        droidgear53_skip(i, band < 0 ? "level" : "not_ranged", int(level53), int(weapon.weapon_class));
        return;
    }
    const unsigned picked = variant(g.object_id);
    const auto& set = sets[approved->family][band][picked];
    __try {
        if (!droidgear53_pins(vm)) {
            droidgear53_fault = true;
            if (log) log("DROIDGEAR53 disabled reason=native_pins");
            __leave;
        }
        const auto stats = nat::field<uintptr_t>(creature, 0x1198);
        bool plot = false;
        int mark = 0;
        uint32_t equipment[20]{};
        // The same guards in the same order, the refusing one named.
        const char* guard = !stats                                                ? "no_stats"
                            : nat::field<uint32_t>(stats, 0x6c)                   ? "stats_6c"
                            : !locals::plot_flag(vm, g.object_id, plot)           ? "plot_read"
                            : plot                                                ? "plot"
                            : droidgear53_min_one(vm, g.object_id)                ? "min_one_hp"
                            : !locals::local_number(vm, g.object_id, Local, mark) ? "local_read"
                            : !droidgear53_inventory(vm, g.object_id, creature, equipment, droidgear53_inv_why)
                                ? "inventory"
                                : nullptr;
        if (guard) {
            seat.checked = true;
            droidgear53_skip(i, guard);
            // What the inventory guard refused, by slot / item / tag
            if (!strcmp(guard, "inventory") && droidgear53_inv_why[0] && log && droidgear53_why_lines < 200)
                log("DROIDGEAR53 inventory id=%08x gen=%u %s", g.object_id, g.generation, droidgear53_inv_why);
            __leave;
        }
        // (patch_v027): the guard passed with the console spawn marker in the inventory: say so once.
        if (droidgear53_inv_why[0] && log && droidgear53_why_lines < 200) {
            ++droidgear53_why_lines;
            log("DROIDGEAR53 v006 passed id=%08x gen=%u %s", g.object_id, g.generation, droidgear53_inv_why);
        }
        if (mark && (mark < Stamp || mark >= Stamp + 8)) {
            seat.checked = true;
            droidgear53_skip(i, "foreign_mark", mark);
            __leave;
        }

        unsigned created = 0, equipped_new = 0, new_usable = 0;
        if (!mark) {
            // Commit the native local before the first write that cannot be repeated. A partial result is retained and
            // never restocked by ownership churn or a save.
            const int stamp = Stamp + band * 2 + int(picked);
            if (!locals::restore_stamp(vm, {g.object_id, Local, stamp})) {
                seat.checked = true;
                droidgear53_skip(i, "stamp_refused", stamp);
                __leave;
            }
            kja_racial_native::LoadedStore feats{&vm, stats, g.object_id};
            droidgear53_blaster_feats(feats, set, weapon.base_item);
            const auto& device_ids = ek04_campaign_k1 ? set.k1 : set.k2;
            for (int device : device_ids) {
                if (device < 0 || nat::faulted || kja_e08_native::faulted) continue;
                for (int arm : {7, 8})
                    if (!equipment[arm] || equipment[arm] == NONE) {
                        new_usable += droidgear53_item(vm, g.object_id, feats, devices[device], arm, set.arm_charges,
                                                       equipment, created, equipped_new);
                        break;
                    }
            }
            if (!ek04_campaign_k1 && set.shield >= 0 && (!equipment[10] || equipment[10] == NONE) && !nat::faulted &&
                !kja_e08_native::faulted)
                new_usable += droidgear53_item(vm, g.object_id, feats, devices[set.shield], 10, set.shield_charges,
                                               equipment, created, equipped_new);
        }
        seat.mask = droidgear53_modes(g.object_id, g);
        seat.checked = true;
        seat.ready = !nat::faulted && !kja_e08_native::faulted;
        if (seat.ready) g.reserved[1] = (g.reserved[1] & ~0x0000e000u) | (seat.mask << 12);
        if (log && (!mark || droidgear53_why_lines++ < 200)) // A droid that already carries its mark is logged too
            log("DROIDGEAR53 kit game=%s id=%08x gen=%u family=%s level=%u set=%s weapon=%u created=%u equipped=%u usable=%u modes=%u mark=%d",
                ek04_campaign_k1 ? "k1" : "k2", g.object_id, g.generation, names[approved->family], level53, set.name,
                weapon.base_item, created, equipped_new, new_usable, seat.mask, mark);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        droidgear53_fault = true;
        if (log) log("DROIDGEAR53 disabled reason=native_fault");
    }
    tn::restore(vm, 0);
}

bool droidgear53_marked(int i) const {
    const auto& seat = droidgear53_seat[i];
    const auto& g = slot[i].grant;
    return droidgear53_on && !droidgear53_fault && !nat::faulted && seat.ready && seat.actor == g.object_id &&
           seat.generation == g.generation && seat.epoch == g.owner_epoch;
}
