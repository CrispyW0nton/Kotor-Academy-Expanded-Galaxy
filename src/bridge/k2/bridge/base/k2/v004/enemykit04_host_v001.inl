// Included inside ENEMY01 Runtime, after the NPCMODES01 geometry helpers.
bool ek04_on = false, ek04_supply_on = false, ek04_hk_on = false;
// [enemykit04] enemykit57_supply=1 (code default; 0 = as shipped) turns the runtime supply on (grenades as coded, plus
// one energy shield and one medpac by role); supplied items never drop as loot.
bool ek04_supply57 = true, ek04_shield_on = false, ek04_medpac_on = false;
unsigned ek04_shield_pct57[7]{0, 0, 0, 50, 60, 0, 0}, ek04_medpac_pct57[7]{0, 40, 25, 60, 70, 0, 0};
kja_enemykit04::Rates ek04_rates{};
unsigned ek04_hk_tell_ms = 700, ek04_hk_rearm_ms = 12000;
uint32_t ek04_host = 0, ek04_area = NONE;
unsigned ek04_cursor = 0;
uint64_t ek04_scan = 0, ek04_hk_rearm = 0;
struct Ek04Spawn {
    uint32_t actor, generation, area_id;
};
std::vector<Ek04Spawn> ek04_checked;
struct Ek04Tell {
    uint32_t actor = NONE, generation = 0, epoch = 0, target = NONE, target_gen = 0;
    kja_e08::Item item{};
    uint64_t started = 0;
    bool named_hk = false;
} ek04_tell;

void ek04_configure(const wchar_t* path) {
    auto get = [&](const wchar_t* key, int fallback, int low, int high) {
        const int val = int(GetPrivateProfileIntW(L"enemykit04", key, fallback, path));
        return unsigned(std::max(low, std::min(high, val)));
    };
    ek04_on = GetPrivateProfileIntW(L"enemykit04", L"hold", 1, path) == 0;
    ek04_supply_on = get(L"runtime_supply", 0, 0, 1) == 1;
    ek04_hk_on = get(L"droid_launchers", 0, 0, 1) == 1;
    ek04_supply57 =
        get(L"enemykit57_supply", 1, 0, 1) == 1;        // One switch; 0 = runtime_supply decides, no shield / medpac
    ek04_gren57 = get(L"gren57_classic", 1, 0, 1) == 1; // Classic supply + retail grenade talents
    for (auto& m : gren57_tried) m = {};
    if (ek04_supply57) ek04_supply_on = true;
    ek04_shield_on = ek04_supply57 && get(L"shield_supply", 1, 0, 1) == 1;
    ek04_medpac_on = ek04_supply57 && get(L"medpac_supply", 1, 0, 1) == 1;
    {
        static const wchar_t* const shieldKeys57[7] = {
            L"shield_ordinary_pct", L"shield_soldier_pct", L"shield_thug_pct",     L"shield_mandalorian_pct",
            L"shield_bounty_pct",   L"shield_heavy_pct",   L"shield_grenadier_pct"};
        static const wchar_t* const medpacKeys57[7] = {
            L"medpac_ordinary_pct", L"medpac_soldier_pct", L"medpac_thug_pct",     L"medpac_mandalorian_pct",
            L"medpac_bounty_pct",   L"medpac_heavy_pct",   L"medpac_grenadier_pct"};
        static const unsigned shield57[7] = {0, 0, 0, 50, 60, 0, 0}, medpac57[7] = {0, 40, 25, 60, 70, 0, 0};
        for (int r = 0; r < 7; ++r) {
            ek04_shield_pct57[r] = get(shieldKeys57[r], int(shield57[r]), 0, 100);
            ek04_medpac_pct57[r] = get(medpacKeys57[r], int(medpac57[r]), 0, 100);
        }
    }
    if (log)
        log("SUPPLY57 config supply57=%d grenades=%d shield=%d medpac=%d shield_pct=%u/%u/%u/%u/%u/%u/%u "
            "medpac_pct=%u/%u/%u/%u/%u/%u/%u",
            int(ek04_supply57), int(ek04_on && ek04_supply_on), int(ek04_on && ek04_shield_on),
            int(ek04_on && ek04_medpac_on), ek04_shield_pct57[0], ek04_shield_pct57[1], ek04_shield_pct57[2],
            ek04_shield_pct57[3], ek04_shield_pct57[4], ek04_shield_pct57[5], ek04_shield_pct57[6],
            ek04_medpac_pct57[0], ek04_medpac_pct57[1], ek04_medpac_pct57[2], ek04_medpac_pct57[3],
            ek04_medpac_pct57[4], ek04_medpac_pct57[5], ek04_medpac_pct57[6]);
    ek04_rates = {get(L"ordinary_pct", 30, 0, 65),  get(L"soldier_pct", 40, 0, 65),
                  get(L"thug_pct", 30, 0, 65),      get(L"mandalorian_pct", 45, 0, 65),
                  get(L"bounty_pct", 45, 0, 65),    get(L"heavy_pct", 50, 0, 65),
                  get(L"grenadier_pct", 55, 0, 65), get(L"level_step_pct", 5, 0, 10),
                  get(L"skill_step_pct", 5, 0, 10), get(L"max_pct", 65, 0, 65)};
    ek04_hk_tell_ms = get(L"launcher_tell_ms", 700, 700, 1500);
    ek04_hk_rearm_ms = get(L"launcher_rearm_ms", 12000, 12000, 60000);
    if (log)
        log("ENEMYKIT04 config active=%d supply=%d hk=%d airborne_cap=1", int(ek04_on), int(ek04_supply_on),
            int(ek04_hk_on));
}

static bool ek04_matches(const char* value, const char* patterns) {
    return value && *value && kja_playdroid::any(patterns, value);
}

kja_enemykit04::Body ek04_hk_body(int i) const {
    using namespace kja_enemykit04;
    const auto& r = slot[i];
    if (ek04_matches(r.appearance_label, "droid_npc_hk51*,droid_hk51*")) return Body::hk51;
    if (ek04_matches(r.appearance_label, "droid_npc_hk50*,droid_hk50*,droid_npc_hk48*") ||
        kja_d13::hk_stage(r.grant.reserved[2]) != kja_d13::HkStage::none ||
        ek04_matches(r.grant.npc_type, "hk50*,hk_50*,tm01_hk50,br03_hk*"))
        return Body::hk50;
    if (ek04_matches(r.appearance_label, "droid_npc_hk47*,droid_hk47*")) return Body::hk47;
    return Body::unknown;
}

struct Ek04Actor {
    kja_enemykit04::Body body;
    kja_enemykit04::Denial denial;
    kja_enemykit04::Role role;
};

Ek04Actor ek04_actor(int i) {
    using namespace kja_enemykit04;
    const auto& r = slot[i];
    const auto& g = r.grant;
    const auto hk_body = ek04_hk_body(i);
    if (hk(hk_body)) return {hk_body, Denial::hk, Role::ordinary};
    uint32_t classes[8]{};
    const int count = nat::classes(g.object_id, classes, 8);
    if (!count || nat::faulted || !r.appearance_label[0]) return {Body::unknown, Denial::body_unknown, Role::ordinary};
    bool force = (g.flags & KJA_NPC_G_FORCE) != 0;
    bool droid = false, soldier = false;
    for (int n = 0; n < count; ++n) {
        force |= force_class(classes[n]);
        droid |= droid_class(classes[n]);
        soldier |= classes[n] == 0;
    }
    const auto c = nat::creature(g.object_id);
    if (!c) return {Body::unknown, Denial::body_unknown, Role::ordinary};
    const auto appearance = kja_eai06::kind(unsigned(kja_dm01_k2::appearance_row(c)));
    droid |= appearance == kja_eai06::Droid || appearance == kja_eai06::Floating || appearance == kja_eai06::Turret;
    const auto body = droid ? Body::other_droid : humanoid_body(g.object_id) ? Body::humanoid : Body::creature;
    char tag[32]{};
    kja_companion_native::tag(g.object_id, tag);
    const auto has = [&](const char* patterns) {
        return ek04_matches(r.appearance_label, patterns) || ek04_matches(g.npc_type, patterns) ||
               ek04_matches(tag, patterns);
    };
    force |= has("*malak*,*bandon*,sion*,*_sion*,*darthsion*,*nihilus*,*kreia*,*traya*,*atris*,"
                 "*darkjedi*,*dark_jedi*,*sith*apprentice*,*sith*master*,*sith*assassin*,*dathomir*witch*");
    if (!force && body == Body::humanoid)
        for (unsigned spell = 4; spell <= 316 && !force && !nat::faulted; ++spell)
            if (force_spell(spell)) force = nat::knows_spell(g.object_id, spell);
    if (nat::faulted) return {Body::unknown, Denial::body_unknown, Role::ordinary};
    Role role = Role::ordinary;
    if (has("*grenadier*,ek04_gren*"))
        role = Role::grenadier;
    else if (has("*bounty*,*hunter*,*calo*,*bendak*,*zhug*,*gand*hun*"))
        role = Role::bounty;
    else if (has("*heavy*,*repeater*"))
        role = Role::heavy;
    else if (has("*mandalor*,*mandalorian*"))
        role = Role::mandalorian;
    else if (has("*thug*,*gangster*,*vulkar*,*bek*,br03_davik"))
        role = Role::thug;
    else if (soldier || has("*soldier*,*trooper*,*guard*,ek01_rifle"))
        role = Role::soldier;
    return {body, grenade(body, force), role};
}

static uintptr_t ek04_item_property(uintptr_t item, unsigned property) {
    return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x604260)(item, int(property));
}

// The actor already carries an item of base b1 or b2 (counts first; unreadable = carries, so nothing is added).
bool ek04_has_base57(uint32_t id, unsigned b1, unsigned b2) {
    __try {
        const auto c = nat::creature(id);
        if (!c) return true;
        const auto repo = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x58a2c0)(c, 1);
        const int count = repo ? kja_item_native::field<int>(repo, 0x10) : -1;
        if (count < 0 || count > 256) return true;
        for (int n = 0; n < count; ++n) {
            const auto item = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x606100)(repo, n);
            if (!item) continue;
            const unsigned base = kja_item_native::field<unsigned>(item, 0x0c);
            if (base == b1 || base == b2) return true;
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("SUPPLY57 inventory scan");
        return true;
    }
}
// A supplied item never drops as loot - clear its droppable bit (item +0x2c8 bit 3, the NPCRANGE01 sidearm rule).
bool ek04_nodrop57(uint32_t id, uint32_t* flags_out) {
    __try {
        const auto s = kja_item_native::server();
        const auto it = s ? kja_item_native::resolve(s, id, true) : 0;
        if (!it) return false;
        auto& flags = kja_item_native::field<uint32_t>(it, 0x2c8);
        flags &= ~(1u << 3);
        if (flags_out) *flags_out = flags;
        return (flags & (1u << 3)) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("SUPPLY57 nodrop");
        return false;
    }
}
bool ek04_stock(uint32_t id) {
    __try {
        const auto c = nat::creature(id);
        if (!c) return true;
        const auto repo = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x58a2c0)(c, 1);
        const int count = repo ? kja_item_native::field<int>(repo, 0x10) : -1;
        if (count < 0 || count > 256) return true;
        for (int n = 0; n < count; ++n) {
            const auto item = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(0x606100)(repo, n);
            if (!item) continue;
            if (kja_item_native::grenade_item(kja_item_native::field<uint32_t>(item, 0x14))) return true;
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("ENEMYKIT04 inventory scan");
        return true;
    }
}

bool ek04_party_droid() {
    uint32_t classes[8]{};
    for (unsigned i = 0; i < combat_context.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& e = combat_context.entities[i];
        if (e.hp <= 0 || (e.object_id != player && !kja_companion_native::member(e.object_id))) continue;
        const int count = nat::classes(e.object_id, classes, 8);
        for (int n = 0; n < count; ++n)
            if (kja_enemykit04::droid_class(classes[n])) return true;
    }
    return false;
}

bool ek04_binding(uint32_t id, const kja_enemykit04::Item& expected, const char* script) {
    __try {
        const auto s = kja_item_native::server();
        const auto it = s ? kja_item_native::resolve(s, id, true) : 0;
        const auto row = kja_item_native::row(expected.spell);
        if (!it || !row || !kja_item_native::script_is(row, script) ||
            kja_item_native::field<unsigned>(it, 0x0c) != expected.base)
            return false;
        for (unsigned p = 0; p < 16; ++p) {
            const auto prop = ek04_item_property(it, p);
            if (!prop) break;
            if (kja_item_native::field<uint16_t>(prop, 0) == 10 &&
                kja_item_native::field<uint16_t>(prop, 2) == expected.spell)
                return true;
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("ENEMYKIT04 stock item binding");
        return false;
    }
}

bool ek04_equip(const kja_testkit_native::Vm& vm, uint32_t actor, uint32_t item, int arm) {
    __try {
        const auto c = nat::creature(actor);
        if (!c) return false;
        // ExecuteEquipItem checks possession and CanEquipItem before updating the native slot.
        using Equip = int(__thiscall*)(uintptr_t, uint32_t, uint32_t, int);
        if (!reinterpret_cast<Equip>(0x566650)(c, item, 1u << unsigned(arm), 0)) return false;
        uint32_t readback = KJA_ITEM_NONE;
        return kja_testkit_native::in_slot(vm, arm, actor, readback) && readback == item;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("ENEMYKIT04 droid utility equip");
        return false;
    }
}

bool ek04_utility_slot(const kja_testkit_native::Vm& vm, uint32_t actor, const kja_enemykit04::Item& expected,
                       int& free_arm, uint32_t& equipped_item) {
    for (int arm : {7, 8}) {
        uint32_t item = KJA_ITEM_NONE;
        if (!kja_testkit_native::in_slot(vm, arm, actor, item)) return false;
        if (!item || item == KJA_ITEM_NONE) {
            if (free_arm < 0) free_arm = arm;
        } else if (ek04_binding(item, expected, "k_sup_droid")) {
            free_arm = -1;
            equipped_item = item;
            return true;
        }
    }
    return true;
}

// SUPPLY57 in Classic + the retail grenade talents (patch_gren57_v001 docstring).
bool ek04_gren57 = true;
struct Gren57Tried {
    uint32_t id = 0, area_id = 0;
};
Gren57Tried gren57_tried[64]{};
unsigned gren57_cursor = 0;
// ek04_actor for an object with no JKA slot: the same body / Force / role rules from the tag + appearance label.
Ek04Actor ek04_actor_id(uint32_t id, const char* label) {
    using namespace kja_enemykit04;
    uint32_t classes[8]{};
    const int count = nat::classes(id, classes, 8);
    if (!count || nat::faulted || !label || !label[0]) return {Body::unknown, Denial::body_unknown, Role::ordinary};
    bool force = false, droid = false, soldier = false;
    for (int n = 0; n < count; ++n) {
        force |= force_class(classes[n]);
        droid |= droid_class(classes[n]);
        soldier |= classes[n] == 0;
    }
    const auto c = nat::creature(id);
    if (!c) return {Body::unknown, Denial::body_unknown, Role::ordinary};
    const auto appearance = kja_eai06::kind(unsigned(kja_dm01_k2::appearance_row(c)));
    droid |= appearance == kja_eai06::Droid || appearance == kja_eai06::Floating || appearance == kja_eai06::Turret;
    const auto body = droid ? Body::other_droid : humanoid_body(id) ? Body::humanoid : Body::creature;
    char tag[32]{};
    kja_companion_native::tag(id, tag);
    const auto has = [&](const char* patterns) { return ek04_matches(label, patterns) || ek04_matches(tag, patterns); };
    force |= has("*malak*,*bandon*,sion*,*_sion*,*darthsion*,*nihilus*,*kreia*,*traya*,*atris*,"
                 "*darkjedi*,*dark_jedi*,*sith*apprentice*,*sith*master*,*sith*assassin*,*dathomir*witch*");
    if (!force && body == Body::humanoid)
        for (unsigned spell = 4; spell <= 316 && !force && !nat::faulted; ++spell)
            if (force_spell(spell)) force = nat::knows_spell(id, spell);
    if (nat::faulted) return {Body::unknown, Denial::body_unknown, Role::ordinary};
    Role role = Role::ordinary;
    if (has("*grenadier*,ek04_gren*"))
        role = Role::grenadier;
    else if (has("*bounty*,*hunter*,*calo*,*bendak*,*zhug*,*gand*hun*"))
        role = Role::bounty;
    else if (has("*heavy*,*repeater*"))
        role = Role::heavy;
    else if (has("*mandalor*,*mandalorian*"))
        role = Role::mandalorian;
    else if (has("*thug*,*gangster*,*vulkar*,*bek*,br03_davik"))
        role = Role::thug;
    else if (soldier || has("*soldier*,*trooper*,*guard*,ek01_rifle"))
        role = Role::soldier;
    return {body, grenade(body, force), role};
}
// GetNPCAIStyle 705 (one int out) / SetNPCAIStyle 707 on the idle VM; the stack depth is restored on every path.
bool gren57_style(const kja_testkit_native::Vm& v, uint32_t id, int& out) {
    namespace w = kja_testkit_native;
    const int d = w::depth(v);
    bool ok = false;
    out = -1;
    __try {
        ok = w::push_object(v, id) && w::run(v, 705, 1) >= 0 &&
             reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(
                 kja_sabergui_native::va(kja_sabergui_native::vmaddr::pop_int))(v.vm, &out) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    w::restore(v, d);
    return ok && w::depth(v) == d;
}
bool gren57_set_style(const kja_testkit_native::Vm& v, uint32_t id, int style) {
    namespace w = kja_testkit_native;
    const int d = w::depth(v);
    bool ok = false;
    __try {
        ok = w::push_int(v, style) && w::push_object(v, id) && w::run(v, 707, 2) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    w::restore(v, d);
    return ok && w::depth(v) == d;
}
void gren57_offer(uint32_t id, const char* encounter_module) {
    using namespace kja_enemykit04;
    if (!ek04_on || !ek04_supply57 || !ek04_gren57 || !id || id == player) return;
    char tag[32]{};
    kja_companion_native::tag(id, tag);
    if (storygear60_authored(encounter_module, tag)) return;
    for (const auto& m : gren57_tried)
        if (m.id == id && m.area_id == area) return;
    if (!(nat::is_enemy(id, player) || nat::is_enemy(player, id))) return; // posing: offered when it turns hostile
    if (kja_companion_native::member(id) || kja_tame_native::member(id)) return;
    const auto c = nat::creature(id);
    if (!c) return;
    char label[128]{};
    kja_droid_native::appearance_label(c, label);
    const auto actor = ek04_actor_id(id, label);
    if (nat::faulted || actor.denial == Denial::body_unknown) return;
    kja_testkit_native::Vm vm{};
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok) return; // VM busy: next offer
    gren57_tried[gren57_cursor++ % 64] = {id, area};
    if (actor.denial != Denial::none) {
        if (log) log("GREN57 classic id=%08x label=%s denied=%u", id, label, unsigned(actor.denial));
        return;
    }
    const unsigned role57 = unsigned(actor.role) < 7 ? unsigned(actor.role) : 0u;
    struct Want57 {
        bool on;
        const char* tag;
        Item item;
        const char* script;
        unsigned pct, salt, alt;
    };
    const Want57 wants57[2] = {{ek04_shield_on,
                                "SHIELD57",
                                {"a_shield_01", 46, 99},
                                "k_sup_bands",
                                ek04_shield_pct57[role57],
                                0x53483537u,
                                75},
                               {ek04_medpac_on,
                                "MEDPAC57",
                                {"g_i_medeqpmnt01", 55, 64},
                                "k_sup_healing",
                                ek04_medpac_pct57[role57],
                                0x4d505537u,
                                55}};
    for (const auto& w57 : wants57) {
        if (!w57.on || nat::faulted) continue;
        const unsigned roll57 = roll(id ^ w57.salt, 0, area);
        const bool existing57 = ek04_has_base57(id, w57.item.base, w57.alt);
        unsigned added57 = 0;
        uint32_t flags57 = 0;
        bool nodrop57 = false;
        if (!existing57 && roll57 < w57.pct) {
            kja_testkit_native::ItemInfo item57{};
            if (kja_testkit_native::create(vm, w57.item.resref, id, 1, true, item57) && item57.valid) {
                nodrop57 = ek04_nodrop57(item57.id, &flags57);
                if (ek04_binding(item57.id, w57.item, w57.script)) added57 = 1;
            }
        }
        if (log)
            log("%s classic id=%08x role=%u roll=%u pct=%u existing=%d added=%u nodrop=%d flags=%08x", w57.tag, id,
                role57, roll57, w57.pct, int(existing57), added57, int(nodrop57), flags57);
    }
    if (nat::faulted) return;
    const unsigned sample = roll(id, 0, area);
    const unsigned pct = chance(ek04_rates, actor.role, nat::level_of(id), int(out.player.spskill));
    const bool existing = ek04_stock(id);
    unsigned added = 0;
    bool nodrop = false;
    if (!existing && sample < pct) {
        const auto pack = supply(actor.role, ek04_party_droid(), roll(0, area, id));
        kja_testkit_native::ItemInfo item{};
        if (!nat::faulted && kja_testkit_native::create(vm, pack.item.resref, id, int(pack.count), true, item) &&
            item.valid && ek04_binding(item.id, pack.item, "k_sup_grenade") && item.stack == int(pack.count))
            added = pack.count;
        if (item.valid) nodrop = ek04_nodrop57(item.id, nullptr);
    }
    int style = -1, after = -1;
    bool set = false;
    if ((existing || added) && gren57_style(vm, id, style) && style == 0) { // NPC_AISTYLE_DEFAULT_ATTACK only
        set = gren57_set_style(vm, id, 4); // NPC_AISTYLE_GRENADE_THROWER: retail GN_RunGrenadeAIRoutine
        gren57_style(vm, id, after);
    }
    if (log)
        log("GREN57 classic id=%08x label=%s role=%u grenade_roll=%u pct=%u existing=%d added=%u nodrop=%d style=%d->%d set=%d",
            id, label, role57, sample, pct, int(existing), added, int(nodrop), style, after, int(set));
}
void ek04_supply_tick(bool running, bool fresh_peer) {
    using namespace kja_enemykit04;
    if (ek04_host != out.host_epoch || ek04_area != area) {
        if (ek04_host != out.host_epoch) ek04_checked.clear();
        ek04_host = out.host_epoch;
        ek04_area = area;
        ek04_tell = {};
        ek04_hk_rearm = 0;
        ek04_scan = 0;
    }
    if (!ek04_on || (!ek04_supply_on && !ek04_hk_on) || !running || !fresh_peer || ms() < ek04_scan ||
        ek04_checked.size() >= 2048)
        return;
    ek04_scan = ms() + 125;
    kja_testkit_native::Vm vm{};
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok) return;
    for (unsigned n = 0; n < KJA_NPC_SLOTS; ++n) {
        const int i = int(ek04_cursor++ % KJA_NPC_SLOTS);
        const auto& g = slot[i].grant;
        if (g.state != KJA_NPC_OWNED || !g.generation || !slot[i].active_echo || kja_companion::ally(g) ||
            kja_companion_native::member(g.object_id) || !nat::is_enemy(player, g.object_id))
            continue;
        const auto known = std::find_if(ek04_checked.begin(), ek04_checked.end(), [&](const Ek04Spawn& s) {
            return s.actor == g.object_id && s.generation == g.generation && s.area_id == area;
        });
        if (known != ek04_checked.end()) continue;
        nat::Facts f{};
        if (!nat::facts(g.object_id, f, false) || f.area != area || f.hp <= 0 || f.commandable != 1 ||
            f.dialog_owner != DIALOG_NONE || f.scripted_queue)
            continue;
        const auto actor = ek04_actor(i);
        if (nat::faulted || actor.denial == Denial::body_unknown) return;
        const bool named_hk = actor.denial == Denial::hk && ek04_hk_on && kja_hkai01::tagged(g.reserved[2]);
        if (actor.denial == Denial::hk) hkwrist57_spawn(i, g, named_hk);
        if (named_hk && (!devices_live08() || !hkai01_owned(unsigned(i)) || suppression_slot02(g.object_id) != i))
            continue;
        if (actor.denial == Denial::hk && ek04_hk_on && named_hk &&
            hkgear57_on) { // One combined utility, not flame + wrist
            ek04_checked.push_back({g.object_id, g.generation, area});
            const bool fitted = hkgear57_fit(vm, g.object_id, false, "spawn");
            if (log)
                log("HKAI01 grant tool=gear id=%08x gen=%u epoch=%u fitted=%d", g.object_id, g.generation,
                    g.owner_epoch, int(fitted));
            if (!nat::faulted) hkai01_shield_supply(vm, g.object_id);
            return;
        }
        if (actor.denial == Denial::hk && ek04_hk_on) {
            const auto expected = launcher(actor.body, ek04_campaign_k1);
            int arm = -1;
            uint32_t flame = KJA_ITEM_NONE;
            if (!ek04_utility_slot(vm, g.object_id, expected, arm, flame)) return;
            // Probe before the once-per-generation mark. Create at most once after a definitive inventory read, and
            // reuse retained gear after save/load.
            kja_testkit_native::ItemInfo item{};
            if (arm >= 0 && named_hk && !kja_testkit_native::possessed(vm, g.object_id, expected.resref, item)) return;
            ek04_checked.push_back({g.object_id, g.generation, area});
            if (arm >= 0) {
                const bool equipped =
                    (item.valid || kja_testkit_native::create(vm, expected.resref, g.object_id, 1, true, item)) &&
                    item.valid && ek04_binding(item.id, expected, "k_sup_droid") &&
                    ek04_equip(vm, g.object_id, item.id, arm);
                if (equipped) flame = item.id;
                if (log)
                    log("ENEMYKIT04 hk_equip id=%08x gen=%u resref=%s base=%u spell=%u slot=%d equipped=%d",
                        g.object_id, g.generation, expected.resref, expected.base, expected.spell, arm, int(equipped));
            }
            if (named_hk) {
                if (flame != KJA_ITEM_NONE) {
                    if (log)
                        log("HKAI01 grant tool=flame id=%08x gen=%u epoch=%u item=%08x spell=%u", g.object_id,
                            g.generation, g.owner_epoch, flame, expected.spell);
                } else if (log)
                    log("HKAI01 grant_refused tool=flame id=%08x gen=%u epoch=%u reason=%s", g.object_id, g.generation,
                        g.owner_epoch, arm < 0 ? "slots_occupied" : "native_equip");
                if (!nat::faulted) hkai01_shield_supply(vm, g.object_id);
                if (!nat::faulted) hkai01_wrist_supply(vm, g);
            }
            return;
        }
        ek04_checked.push_back({g.object_id, g.generation, area});
        if (actor.denial == Denial::none) {
            char tag[32]{};
            kja_companion_native::tag(g.object_id, tag);
            if (storygear60_authored(module, tag)) continue;
        }
        if (actor.denial == Denial::none && (ek04_shield_on || ek04_medpac_on)) { // Shield + medpac, own rolls
            const unsigned role57 = unsigned(actor.role) < 7 ? unsigned(actor.role) : 0u;
            struct Want57 {
                bool on;
                const char* tag;
                kja_enemykit04::Item item;
                const char* script;
                unsigned pct, salt, alt;
            };
            const Want57 wants57[2] = {{ek04_shield_on,
                                        "SHIELD57",
                                        {"a_shield_01", 46, 99},
                                        "k_sup_bands",
                                        ek04_shield_pct57[role57],
                                        0x53483537u,
                                        75},
                                       {ek04_medpac_on,
                                        "MEDPAC57",
                                        {"g_i_medeqpmnt01", 55, 64},
                                        "k_sup_healing",
                                        ek04_medpac_pct57[role57],
                                        0x4d505537u,
                                        55}};
            for (const auto& w : wants57) {
                if (!w.on || nat::faulted) continue;
                const unsigned roll57 = roll(g.object_id ^ w.salt, g.generation, area);
                const bool existing57 = ek04_has_base57(g.object_id, w.item.base, w.alt);
                unsigned added57 = 0;
                uint32_t flags57 = 0;
                bool nodrop57 = false;
                if (!existing57 && roll57 < w.pct) {
                    kja_testkit_native::ItemInfo item57{};
                    if (kja_testkit_native::create(vm, w.item.resref, g.object_id, 1, true, item57) && item57.valid) {
                        nodrop57 = ek04_nodrop57(item57.id, &flags57);
                        if (ek04_binding(item57.id, w.item, w.script)) added57 = 1;
                    }
                }
                if (log)
                    log("%s supply id=%08x gen=%u role=%u roll=%u pct=%u existing=%d added=%u nodrop=%d flags=%08x",
                        w.tag, g.object_id, g.generation, role57, roll57, w.pct, int(existing57), added57,
                        int(nodrop57), flags57);
            }
        }
        if (actor.denial != Denial::none || !ek04_supply_on) {
            if (log)
                log("ENEMYKIT04 supply id=%08x gen=%u denied=%u", g.object_id, g.generation, unsigned(actor.denial));
            return;
        }
        const unsigned sample = roll(g.object_id, g.generation, area);
        const unsigned pct = chance(ek04_rates, actor.role, int(g.k2_level), int(out.player.spskill));
        const bool existing = ek04_stock(g.object_id);
        unsigned added = 0;
        bool nodrop57 = false;
        if (!existing && sample < pct) {
            const auto pack = supply(actor.role, ek04_party_droid(), roll(g.generation, area, g.object_id));
            kja_testkit_native::ItemInfo item{};
            if (!nat::faulted &&
                kja_testkit_native::create(vm, pack.item.resref, g.object_id, int(pack.count), true, item) &&
                item.valid && ek04_binding(item.id, pack.item, "k_sup_grenade") && item.stack == int(pack.count))
                added = pack.count;
            if (item.valid && ek04_supply57) nodrop57 = ek04_nodrop57(item.id, nullptr); // Never drops as loot
        }
        if (log)
            log("ENEMYKIT04 supply id=%08x gen=%u role=%u roll=%u pct=%u existing=%d added=%u", g.object_id,
                g.generation, unsigned(actor.role), sample, pct, int(existing), added);
        if (log && added)
            log("SUPPLY57 grenades id=%08x gen=%u added=%u nodrop=%d", g.object_id, g.generation, added, int(nodrop57));
        return;
    }
}

bool ek04_hk_clear(uint32_t actor, uint32_t target, bool named_hk = false, bool closingSweep = false) {
    nat::Facts a{}, b{};
    if (!nat::facts(actor, a, false) || !nat::facts(target, b, false) || a.area != area || b.area != area ||
        a.hp <= 0 || b.hp <= 0 || combat_context.area_id != area || !kja_items::finite(a.feet) ||
        !kja_items::finite(b.feet))
        return false;
    const kja_vec3 axis{b.feet.x - a.feet.x, b.feet.y - a.feet.y, b.feet.z - a.feet.z};
    const float dist2 = axis.x * axis.x + axis.y * axis.y + axis.z * axis.z;
    const float minimum = closingSweep ? 1.4f * 1.4f : named_hk ? 4.f : 1.f;
    const float maximum = closingSweep ? 3.2f * 3.2f : named_hk ? 9.f : 16.f;
    if (dist2 < minimum || dist2 > maximum) return false;
    for (unsigned i = 0; i < combat_context.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& e = combat_context.entities[i];
        if (e.object_id == actor || e.object_id == target || !kja_cb::valid(e) || e.hp <= 0 ||
            nat::is_enemy(e.object_id, actor))
            continue;
        nat::Facts ally{};
        if (!nat::facts(e.object_id, ally, false) || !kja_items::finite(ally.feet)) return false;
        if (ally.area != area || ally.hp <= 0) continue;
        const kja_vec3 p{ally.feet.x - a.feet.x, ally.feet.y - a.feet.y, ally.feet.z - a.feet.z};
        const float t = std::max(0.0f, std::min(1.0f, (p.x * axis.x + p.y * axis.y + p.z * axis.z) / dist2));
        const kja_vec3 d{p.x - t * axis.x, p.y - t * axis.y, p.z - t * axis.z};
        if (d.x * d.x + d.y * d.y + d.z * d.z <= 2.25f) return false;
    }
    return !nat::faulted;
}

bool ek04_hk_start(int i, const kja_e08::Item& item, uint32_t target, uint32_t target_gen) {
    const auto& g = slot[i].grant;
    const auto now = ms();
    if (ek04_tell.actor != NONE && now >= ek04_tell.started + ek04_hk_tell_ms + 1000) ek04_tell = {};
    const bool same = ek04_tell.actor == g.object_id && ek04_tell.generation == g.generation &&
                      ek04_tell.epoch == g.owner_epoch && ek04_tell.target == target &&
                      ek04_tell.target_gen == target_gen && ek04_tell.item.item == item.item &&
                      ek04_tell.item.property == item.property && ek04_tell.item.spell == item.spell;
    if (nm_slot >= 0 || now < ek04_hk_rearm || !ek04_hk_clear(g.object_id, target, kja_hkai01::tagged(g.reserved[2]))) {
        if (same) ek04_tell = {};
        return false;
    }
    if (same && now >= ek04_tell.started + ek04_hk_tell_ms) return true;
    if (same) return false;
    if (ek04_tell.actor != NONE) return false;
    const auto& feet = slot[i].feet;
    const kja_vec3 cue{feet.x, feet.y, feet.z + 1.1f};
    if (!nm_effect(cue, nm_cfg.cue_vfx) || !kja_vfx_native::sound(kja_vfx_native::mode_sniper_shot, cue)) return false;
    ek04_tell = {g.object_id, g.generation, g.owner_epoch, target,
                 target_gen,  item,         now,           kja_hkai01::tagged(g.reserved[2])};
    if (log)
        log("ENEMYKIT04 hk_tell id=%08x gen=%u target=%08x item=%08x spell=%u floor_ms=%u", g.object_id, g.generation,
            target, item.item, item.spell, ek04_hk_tell_ms);
    return false;
}
