// Included in ENEMY01 Runtime after ENEMYKIT04. All native calls stay on its game thread.
char hkStatement[17]{};
struct HkBarkClock {
    uint32_t id = 0, generation = 0, area_id = 0, host = 0;
};
HkBarkClock hkBarks[KJA_NPC_SLOTS]{};
uint64_t hkBarkNext = 0;

void hkai01_configure(const wchar_t* path) {
    wchar_t raw[18]{};
    hkgear57_on = GetPrivateProfileIntW(L"hkai01", L"hkgear57", 1, path) != 0;
    { // [heavy57] enabled, chance_pct, boss_level_delta, resref, include_tags, exclude_tags
        heavy57_on = GetPrivateProfileIntW(L"heavy57", L"enabled", 1, path) != 0;
        const unsigned c57 = GetPrivateProfileIntW(L"heavy57", L"chance_pct", 12, path);
        heavy57_chance = c57 > 100u ? 100u : c57;
        heavy57_boss_delta = GetPrivateProfileIntW(L"heavy57", L"boss_level_delta", 4, path);
        wchar_t w57[256]{};
        GetPrivateProfileStringW(L"heavy57", L"resref", L"w_brifle_17", w57, 256, path);
        WideCharToMultiByte(CP_ACP, 0, w57, -1, heavy57_resref, int(sizeof heavy57_resref), nullptr, nullptr);
        GetPrivateProfileStringW(L"heavy57", L"include_tags", L"", w57, 256, path);
        WideCharToMultiByte(CP_ACP, 0, w57, -1, heavy57_include, int(sizeof heavy57_include), nullptr, nullptr);
        GetPrivateProfileStringW(L"heavy57", L"exclude_tags", L"", w57, 256, path);
        WideCharToMultiByte(CP_ACP, 0, w57, -1, heavy57_exclude, int(sizeof heavy57_exclude), nullptr, nullptr);
        for (auto& m : heavy57_tried) m = {};
        if (log)
            log("HEAVY57 config enabled=%d chance_pct=%u boss_level_delta=%u resref=%s include=%s exclude=%s",
                int(heavy57_on), heavy57_chance, heavy57_boss_delta, heavy57_resref, heavy57_include, heavy57_exclude);
    }
    { // [boba57] enabled, bolt_pct, tags
        boba57_on = GetPrivateProfileIntW(L"boba57", L"enabled", 1, path) != 0;
        const unsigned b57 = GetPrivateProfileIntW(L"boba57", L"bolt_pct", 33, path);
        boba57_bolt_pct = b57 > 100u ? 100u : b57;
        boba57_feats[0] = GetPrivateProfileIntW(L"boba57", L"feat_flame", 272, path);  // shipped [bhauthority] feat3
        boba57_feats[1] = GetPrivateProfileIntW(L"boba57", L"feat_bolt", 273, path);   // feat4
        boba57_feats[2] = GetPrivateProfileIntW(L"boba57", L"feat_rocket", 274, path); // feat5
        wchar_t w57[256]{};
        GetPrivateProfileStringW(L"boba57", L"tags", L"*bount*,*bntyhntr*,*bounhun*,sleyhunter*,sleyspaceman", w57, 256,
                                 path);
        WideCharToMultiByte(CP_ACP, 0, w57, -1, boba57_tags, int(sizeof boba57_tags), nullptr, nullptr);
        for (auto& m : boba57_tried) m = {};
        if (log)
            log("BOBA57 config enabled=%d bolt_pct=%u feats=%u,%u,%u tags=%s", int(boba57_on), boba57_bolt_pct,
                boba57_feats[0], boba57_feats[1], boba57_feats[2], boba57_tags);
    }
    hkgear57_next = 0;
    if (log)
        log("HKGEAR57 config enabled=%d item=kja_hkwrist57 arm=8 spells=120,190,116 party_lock=1", int(hkgear57_on));
    hkwrist57_on = GetPrivateProfileIntW(L"hkai01", L"hkwrist57", 1, path) != 0;
    hkwrist57_base = GetPrivateProfileIntW(L"bhauthority", L"base5", 117, path);
    for (auto& s57 : hkwrist57_seen) s57 = 0;
    if (log) log("HKWRIST57 config enabled=%d launcher_bases=%u,76", int(hkwrist57_on), hkwrist57_base);
    hkstun57_on = GetPrivateProfileIntW(L"hkai01", L"hkstun57", 1, path) != 0;
    {
        const int r57 = int(GetPrivateProfileIntW(L"hkai01", L"hkstun57_rearm_ms", 12000, path));
        hkstun57_rearm_ms = r57 < 3000 ? 3000 : r57 > 60000 ? 60000 : r57;
    }
    if (log) log("HKSTUN57 config enabled=%d rearm_ms=%d spell=116 dc=15", int(hkstun57_on), hkstun57_rearm_ms);
    hkfull57_on = GetPrivateProfileIntW(L"hkai01", L"hkfull57", 1, path) != 0;
    for (auto& m : hkfull57_tried) m = {};
    if (log)
        log("HKFULL57 config enabled=%d labels=hk50,hk51 models=p_hk47,p_hk50_uc182 rifle=w_brifle_01",
            int(hkfull57_on));
    const auto count = GetPrivateProfileStringW(L"hkai01", L"statement_resref", L"", raw, 18, path);
    hkStatement[0] = 0;
    if (!count || count > 16) return;
    for (unsigned i = 0; i < count; ++i) {
        const auto c = raw[i];
        if (!((c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'_')) {
            hkStatement[0] = 0;
            return;
        }
        hkStatement[i] = char(c);
    }
    hkStatement[count] = 0;
}

bool hkai01_owned(unsigned i) const {
    const auto& r = slot[i];
    const auto& g = r.grant;
    return kja_hkai01::tagged(g.reserved[2]) && owner.slot[i].state == KJA_NPC_OWNED && r.active_echo && g.hp > 0 &&
           !kja_companion::ally(g) && !r.cast.active &&
           !(r.effects.mask & (KJA_NPC_E_KNOCKDOWN | kja_stun::hold_bits | kja_forcepwr13_wire::Whirl));
}

bool hkai01_play(int i, uintptr_t gob, kja_hkai01::Clip clip, unsigned duration = 0) {
    auto& r = slot[i];
    if (!hkai01_owned(unsigned(i)) || !r.transform_only || r.native_anim_failed) return false;
    const char* requested = kja_hkai01::name(clip);
    if (!requested) return false;
    const uint32_t bit = 1u << unsigned(clip);
    if (r.hkMissingClips & bit) return false;
    const auto now = ms();
    if (r.native_clip.active && !strcmp(r.native_clip.name, requested) && clip != kja_hkai01::Clip::fire &&
        (now < r.native_clip.until || clip == kja_hkai01::Clip::launcher || clip == kja_hkai01::Clip::flamethrower))
        return true;
    if (!kja_droid_native::play(gob, requested, duration, now, r.native_clip)) {
        r.hkMissingClips |= bit;
        if (log && s.debug) log("HKAI01 clip_fallback actor=%08x name=%s", r.grant.object_id, requested);
        return false;
    }
    ++native_anim_plays;
    if (log && (clip == kja_hkai01::Clip::fire || clip == kja_hkai01::Clip::launcher ||
                clip == kja_hkai01::Clip::flamethrower))
        log("HKTACTICS147 clip_applied host=%u id=%08x gen=%u ep=%u serial=%u model=%s clip=%s", out.host_epoch,
            r.grant.object_id, r.grant.generation, r.grant.owner_epoch, ++r.hkClipSerial, r.native_clip.model,
            requested);
    return true;
}

void hkai01_bark(unsigned i) {
    if (!hkStatement[0] || !devices_live08() || !hkai01_owned(i) || ms() < hkBarkNext) return;
    const auto& r = slot[i];
    const auto& g = r.grant;
    auto& bark = hkBarks[i];
    if (bark.id == g.object_id && bark.generation == g.generation && bark.area_id == area &&
        bark.host == out.host_epoch)
        return;
    bark = {g.object_id, g.generation, area, out.host_epoch};
    if (kja_vfx_native::sound(hkStatement, r.feet, 15)) {
        hkBarkNext = ms() + 9000;
        if (log) log("HKAI01 statement actor=%08x resource=%s", g.object_id, hkStatement);
    }
}

bool hkfull57_on = true;
struct Hkfull57Tried {
    uint32_t id = 0, gen = 0, area_id = 0;
};
Hkfull57Tried hkfull57_tried[32]{};
unsigned hkfull57_cursor = 0;
bool hkfull57_nodrop(uint32_t item, uint32_t& flags_out) {
    __try {
        const auto s = kja_item_native::server();
        const auto it = s ? kja_item_native::resolve(s, item, true) : 0;
        if (!it) return false;
        auto& flags = kja_item_native::field<uint32_t>(it, 0x2c8); // bit 3 = droppable (NPCRANGE01 sidearm rule)
        flags &= ~(1u << 3);
        flags_out = flags;
        return (flags & (1u << 3)) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("HKFULL57 nodrop");
        return false;
    }
}
// A hostile, non-party HK-50 / HK-51 with nothing in its right hand gets one non-droppable w_brifle_01, equipped now.
bool hkfull57_arm(uint32_t id, uint32_t gen, const char* label, const char* tag, const kja_loadout& load) {
    if (!label || !(kja_d13::same(label, "Droid_NPC_hk50") || kja_d13::same(label, "Droid_NPC_hk51"))) return false;
    if (load.right.object_id && load.right.object_id != KJA_ITEM_NONE) return false;
    if (!(nat::is_enemy(id, player) || nat::is_enemy(player, id))) return false; // posing: armed when it turns hostile
    if (kja_companion_native::member(id) || ek04_matches(tag, "*cut*,*holo*")) return false;
    for (const auto& m : hkfull57_tried)
        if (m.id == id && m.gen == gen && m.area_id == area) return false;
    kja_testkit_native::Vm vm{};
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok) return false; // VM busy: next pass
    hkfull57_tried[hkfull57_cursor++ % 32] = {id, gen, area};
    kja_testkit_native::ItemInfo item{};
    uint32_t flags = 0;
    bool nodrop = false, equipped = false;
    if (!nat::faulted && kja_testkit_native::create(vm, "w_brifle_01", id, 1, true, item) && item.valid) {
        nodrop = hkfull57_nodrop(item.id, flags);
        equipped = ek04_equip(vm, id, item.id, 4); // right weapon slot (equip bit 16)
    }
    if (log)
        log("HKFULL57 supply id=%08x gen=%u label=%s tag=%s item=%08x equipped=%d nodrop=%d flags=%08x", id, gen, label,
            tag ? tag : "", item.id, int(equipped), int(nodrop), flags);
    return equipped;
}
// Built-in stun projector for HKAI01 HKs without a stun device.
bool hkstun57_on = true;
int hkstun57_rearm_ms = 12000;
// The combined HK wrist utility, fitted in one arm like a built-in part.
bool hkgear57_on = true;
uint64_t hkgear57_next = 0;
uintptr_t hkgear57_worn(uint32_t actor, int* arm = nullptr) {
    const auto c = nat::creature(actor);
    if (!c) return 0;
    __try {
        const auto inventory = kja_item_native::field<uintptr_t>(c, 0x1150);
        using Slot = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
        for (const int a : {8, 7}) {
            const auto item = inventory ? reinterpret_cast<Slot>(0x6d0620)(inventory, 1u << a) : 0;
            const auto* tag = item ? kja_item_native::field<const char*>(item, 0x28) : nullptr;
            if (tag && !_stricmp(tag, "kja_hkwrist57") && kja_item_native::field<uint32_t>(item, 0x0c) == 76) {
                if (arm) *arm = a;
                return item;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("HKGEAR57 worn");
    }
    return 0;
}
bool hkgear57_nodrop(uint32_t item, uint32_t& flags_out) {
    __try {
        const auto s = kja_item_native::server();
        const auto it = s ? kja_item_native::resolve(s, item, true) : 0;
        if (!it) return false;
        auto& flags = kja_item_native::field<uint32_t>(it, 0x2c8); // bit 3 = droppable (NPCRANGE01 sidearm rule)
        flags &= ~(1u << 3);
        flags_out = flags;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("HKGEAR57 nodrop");
        return false;
    }
}
// Fit the utility: arm 8, or arm 7 when 8 is taken and 7 is free (enemies only); otherwise arm 8 by native equip-swap.
bool hkgear57_fit(const kja_testkit_native::Vm& vm, uint32_t actor, bool party, const char* why) {
    if (hkgear57_worn(actor)) return true;
    uint32_t in7 = KJA_ITEM_NONE, in8 = KJA_ITEM_NONE;
    if (!kja_testkit_native::in_slot(vm, 7, actor, in7) || !kja_testkit_native::in_slot(vm, 8, actor, in8))
        return false;
    const bool free7 = !in7 || in7 == KJA_ITEM_NONE, free8 = !in8 || in8 == KJA_ITEM_NONE;
    const int arm = free8 ? 8 : (!party && free7) ? 7 : 8;
    const uint32_t displaced = arm == 8 ? (free8 ? 0u : in8) : 0u;
    if (displaced && hkwrist57_on && hkwrist57_launcher_id(displaced)) { // Never swap out his own launcher
        if (log) log("HKGEAR57 fit_skipped actor=%08x why=%s reason=own_launcher item=%08x", actor, why, displaced);
        return false;
    }
    kja_testkit_native::ItemInfo item{};
    if (!kja_testkit_native::possessed(vm, actor, "kja_hkwrist57", item)) return false; // inventory probe: next pass
    const bool held = item.valid;
    if (!item.valid &&
        (nat::faulted || !kja_testkit_native::create(vm, "kja_hkwrist57", actor, 1, true, item) || !item.valid)) {
        if (log) log("HKGEAR57 fit_refused actor=%08x party=%d why=%s reason=create", actor, int(party), why);
        return false;
    }
    uint32_t flags = 0;
    const bool nodrop = !party && hkgear57_nodrop(item.id, flags);
    const bool equipped = ek04_equip(vm, actor, item.id, arm);
    if (log)
        log("HKGEAR57 fit actor=%08x party=%d why=%s item=%08x held=%d arm=%d displaced=%08x equipped=%d nodrop=%d flags=%08x",
            actor, int(party), why, item.id, int(held), arm, displaced, int(equipped), int(nodrop), flags);
    return equipped;
}
// A per-creature chance that a hostile blaster trooper fights with a heavy repeating blaster, both modes. Pinned UTC
// tags in the Taris duel ladder and Dxun Battle Circle. The encounter's own scripts select its hands. Generic equipment
// offers cannot infer that ownership from dialogue, plot, appearance or weapon class.
bool storygear60_authored(const char* encounter_module, const char* tag) const {
    using kja_modb::Campaign;
    const auto& session = kja_modb::campaign_session;
    if (!session.bound || !encounter_module || !tag || !*tag) return false;
    if (session.campaign == Campaign::k1 && !_stricmp(encounter_module, "tar_m02ae")) {
        return !_stricmp(tag, "gerlontwof021") || !_stricmp(tag, "deadeyedun021") || !_stricmp(tag, "ice021") ||
               !_stricmp(tag, "marl021") || !_stricmp(tag, "twitch021");
    }
    if (session.campaign == Campaign::k2 && !_stricmp(encounter_module, "403dxn")) {
        return !_stricmp(tag, "npc_bralor") || !_stricmp(tag, "npc_davrel") || !_stricmp(tag, "npc_kelborn") ||
               !_stricmp(tag, "npc_tagren");
    }
    return false;
}

bool heavy57_on = true;
unsigned heavy57_chance = 12, heavy57_boss_delta = 4;
char heavy57_resref[17] = "w_brifle_17", heavy57_include[256]{}, heavy57_exclude[256]{};
struct Heavy57Tried {
    uint32_t id = 0, area_id = 0;
};
Heavy57Tried heavy57_tried[64]{};
unsigned heavy57_cursor = 0;
bool heavy57_destroy(const kja_testkit_native::Vm& v, uint32_t id) {
    using PushF = int(__thiscall*)(uintptr_t, float);
    const int size = kja_testkit_native::depth(v);
    bool ok = false;
    __try { // TSL DestroyObject(o, delay 0, no fade 1, delay-until-fade 0, 1)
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
// Rolled once per creature per area; true when a heavy repeater was equipped now (the caller re-reads the loadout).
bool heavy57_arm(uint32_t id, const char* label, const char* tag, const kja_loadout& load, const char* why,
                 const char* encounter_module = nullptr) {
    if (!heavy57_on || !heavy57_chance || !id || id == player) return false;
    if (storygear60_authored(encounter_module ? encounter_module : module, tag)) return false;
    for (const auto& m : heavy57_tried)
        if (m.id == id && m.area_id == area) return false;
    if (!(nat::is_enemy(id, player) || nat::is_enemy(player, id))) return false; // posing: rolled when it turns hostile
    const char* t = tag ? tag : "";
    const uint32_t right = load.right.weapon_class;
    const bool listed = heavy57_include[0] && ek04_matches(t, heavy57_include);
    const char* skip = nullptr;
    if (kja_companion_native::member(id) || kja_tame_native::member(id))
        skip = "companion";
    else if (right == KJA_W_REPEATER || right == KJA_W_HEAVY)
        skip = "heavy";
    else if (right != KJA_W_PISTOL && right != KJA_W_RIFLE)
        skip = "weapon";
    else if (load.left.object_id && load.left.object_id != KJA_ITEM_NONE)
        skip = "dual";
    else if (label && !_strnicmp(label, "Droid", 5))
        skip = "droid";
    else if (ek04_matches(t, "*cut*,*holo*") || (heavy57_exclude[0] && ek04_matches(t, heavy57_exclude)))
        skip = "tag";
    else if (!listed && heavy57_boss_delta) {
        const int lv = nat::level_of(id), pl = nat::level_of(player);
        if (lv >= pl && unsigned(lv - pl) >= heavy57_boss_delta) skip = "boss";
    }
    uint32_t h = 2166136261u; // Object id + lower-case tag, the same number after a save / load
    for (int b = 0; b < 4; ++b) {
        h ^= (id >> (8 * b)) & 0xffu;
        h *= 16777619u;
    }
    for (const char* p = t; *p; ++p) {
        const char ch = (*p >= 'A' && *p <= 'Z') ? char(*p + 32) : *p;
        h ^= uint8_t(ch);
        h *= 16777619u;
    }
    const unsigned roll = h % 100u;
    const bool picked = !skip && roll < heavy57_chance;
    kja_testkit_native::Vm vm{};
    if (picked && kja_testkit_native::open(vm) != kja_testkit_native::Open::ok) return false; // VM busy: next pass
    heavy57_tried[heavy57_cursor++ % 64] = {id, area};
    if (log)
        log("HEAVY57 roll id=%08x tag=%s label=%s right=%u roll=%u chance=%u picked=%d skip=%s listed=%d why=%s", id, t,
            label ? label : "", right, roll, heavy57_chance, int(picked), skip ? skip : "-", int(listed), why);
    if (!picked) return false;
    bool plot = false;
    uint32_t in7 = KJA_ITEM_NONE, in8 = KJA_ITEM_NONE, flags = 0;
    const char* refused = nullptr;
    if (nat::faulted)
        refused = "faulted";
    else if (!listed && !kja_sabergui_native::sbr2host::plot_flag(vm, id, plot))
        refused = "plot_read";
    else if (!listed && plot)
        refused = "plot";
    else if (!kja_testkit_native::in_slot(vm, 7, id, in7) || !kja_testkit_native::in_slot(vm, 8, id, in8))
        refused = "slot_read";
    else if ((in7 && in7 != KJA_ITEM_NONE) || (in8 && in8 != KJA_ITEM_NONE))
        refused = "wrist";
    kja_testkit_native::ItemInfo item{};
    bool nodrop = false, equipped = false, destroyed = false;
    if (!refused && !(kja_testkit_native::create(vm, heavy57_resref, id, 1, true, item) && item.valid))
        refused = "create";
    if (!refused) {
        nodrop = hkgear57_nodrop(item.id, flags);
        equipped = ek04_equip(vm, id, item.id, 4); // right weapon slot (equip bit 16)
        if (!equipped) {
            destroyed = heavy57_destroy(vm, item.id);
            refused = "equip";
        }
    }
    if (log)
        log("HEAVY57 swap id=%08x tag=%s why=%s resref=%s item=%08x old_right=%08x old_class=%u equipped=%d nodrop=%d flags=%08x refused=%s destroyed=%d",
            id, t, why, heavy57_resref, item.id, load.right.object_id, right, int(equipped), int(nodrop), flags,
            refused ? refused : "-", int(destroyed));
    return equipped;
}
// Classic: the native owner fights; the roll runs at the creature's first combat offer (kja_bhabil_classic::offer).
void heavy57_offer(uint32_t id, const char* encounter_module) {
    if (!heavy57_on || !heavy57_chance) return;
    const auto c = nat::creature(id);
    kja_loadout load{};
    if (!c || !nat::loadout(id, load)) return;
    char label[128]{};
    kja_droid_native::appearance_label(c, label);
    char tag[32]{};
    kja_companion_native::tag(id, tag);
    heavy57_arm(id, label, tag, load, "classic", encounter_module);
}
// Generic bounty hunters get the NPC wrist devices (bc02_*) + their feats, both modes.
bool boba57_on = true;
unsigned boba57_bolt_pct = 33;
unsigned boba57_feats[3] = {272, 273, 274};
char boba57_tags[256] = "*bount*,*bntyhntr*,*bounhun*,sleyhunter*,sleyspaceman";
struct Boba57Tried {
    uint32_t id = 0, area_id = 0;
};
Boba57Tried boba57_tried[32]{};
unsigned boba57_cursor = 0;
bool boba57_hunter(const char* tag, const char* label) {
    if (!boba57_on) return false;
    const char* t = tag ? tag : "";
    if (ek04_matches(t, "*cut*,*holo*")) return false;
    return (boba57_tags[0] && ek04_matches(t, boba57_tags)) ||
           (label && (strstr(label, "Bounty") || strstr(label, "bounty")));
}
bool boba57_feat(kja_racial_native::LoadedStore& feats, unsigned which) {
    const unsigned f = boba57_feats[which];
    bool present = false;
    return f < 65535 && feats.has(uint16_t(f), present) && (present || feats.add(uint16_t(f)));
}
bool boba57_arm(uint32_t id, const char* label, const char* tag, const char* why,
                const char* encounter_module = nullptr) {
    if (!boba57_on || !id || id == player || !boba57_hunter(tag, label)) return false;
    if (storygear60_authored(encounter_module ? encounter_module : module, tag)) return false;
    for (const auto& m : boba57_tried)
        if (m.id == id && m.area_id == area) return false;
    if (!(nat::is_enemy(id, player) || nat::is_enemy(player, id))) return false; // posing: fitted when it turns hostile
    if (kja_companion_native::member(id) || kja_tame_native::member(id)) return false;
    const auto c = nat::creature(id);
    const auto stats = c ? kja_item_native::field<uintptr_t>(c, 0x1198) : 0;
    if (!stats || nat::faulted) return false;
    kja_testkit_native::Vm vm{};
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok) return false; // VM busy: next pass
    boba57_tried[boba57_cursor++ % 32] = {id, area};
    const char* t = tag ? tag : "";
    uint32_t in7 = KJA_ITEM_NONE, in8 = KJA_ITEM_NONE;
    if (!kja_testkit_native::in_slot(vm, 7, id, in7) || !kja_testkit_native::in_slot(vm, 8, id, in8)) {
        if (log) log("BOBA57 fit id=%08x tag=%s why=%s refused=slot_read", id, t, why);
        return false;
    }
    if ((in7 && in7 != KJA_ITEM_NONE) ||
        (in8 && in8 != KJA_ITEM_NONE)) { // a staged roster kit or other wrist gear keeps its own
        if (log) log("BOBA57 fit id=%08x tag=%s why=%s refused=wrist left=%08x right=%08x", id, t, why, in7, in8);
        return false;
    }
    uint32_t h = 2166136261u; // Object id + lower-case tag picks rocket or bolt, the same after a save / load
    for (int b = 0; b < 4; ++b) {
        h ^= (id >> (8 * b)) & 0xffu;
        h *= 16777619u;
    }
    for (const char* p = t; *p; ++p) {
        const char ch = (*p >= 'A' && *p <= 'Z') ? char(*p + 32) : *p;
        h ^= uint8_t(ch);
        h *= 16777619u;
    }
    const bool bolt = (h % 100u) < boba57_bolt_pct;
    kja_racial_native::LoadedStore feats{&vm, stats, id};
    const bool featFlame = boba57_feat(feats, 0), featRight = boba57_feat(feats, bolt ? 1 : 2);
    kja_testkit_native::ItemInfo left{}, right{};
    uint32_t flags = 0;
    bool okLeft = false, okRight = false;
    const char* refused = !featFlame || !featRight ? "feat" : nullptr;
    if (!refused && kja_testkit_native::create(vm, "bc02_flame", id, 1, true, left) && left.valid) {
        hkgear57_nodrop(left.id, flags);
        okLeft = ek04_equip(vm, id, left.id, 7); // left wrist (equip bit 128)
    }
    if (!refused && kja_testkit_native::create(vm, bolt ? "bc02_blaster" : "bc02_rocket", id, 1, true, right) &&
        right.valid) {
        hkgear57_nodrop(right.id, flags);
        okRight = ek04_equip(vm, id, right.id, 8); // right wrist (equip bit 256)
    }
    if (!refused && !okLeft && !okRight) refused = left.valid || right.valid ? "equip" : "create";
    if (log)
        log("BOBA57 fit id=%08x tag=%s label=%s why=%s right=%s feats=%d,%d left_item=%08x right_item=%08x equipped_left=%d equipped_right=%d refused=%s",
            id, t, label ? label : "", why, bolt ? "bc02_blaster" : "bc02_rocket", int(featFlame), int(featRight),
            left.id, right.id, int(okLeft), int(okRight), refused ? refused : "-");
    return okLeft || okRight;
}
// Classic NPCs get the retail ranged feats of the POWER57 / SNIPE57 rule - the retail AI uses them (k_inc_gensupport
// GN_GetIsComboValid / GN_GetSeriesRangedFeat 0x1111; see patch_power57c_v001 docstring).
bool power57c_on = true;
struct Power57Tried {
    uint32_t id = 0, area_id = 0;
};
Power57Tried power57_tried[64]{};
unsigned power57_cursor = 0;
void power57_offer(uint32_t id) {
    if (!power57c_on || (!nm57_power && !nm57_snipe) || !id || id == player) return;
    for (const auto& m : power57_tried)
        if (m.id == id && m.area_id == area) return;
    if (!(nat::is_enemy(id, player) || nat::is_enemy(player, id))) return; // posing: offered when it turns hostile
    if (kja_companion_native::member(id) || kja_tame_native::member(id)) return;
    const unsigned slot = power57_cursor++ % 64;
    power57_tried[slot] = {id, area};
    const auto c = nat::creature(id);
    kja_loadout load{};
    if (!c || !nat::loadout(id, load)) return;
    const uint32_t wc = load.right.weapon_class;
    char label[128]{};
    kja_droid_native::appearance_label(c, label);
    char tag[32]{};
    kja_companion_native::tag(id, tag);
    const int lv = nat::level_of(id), pl = nat::level_of(player);
    const bool elite = lv >= pl + int(nm57_elite_delta);
    const bool hunter = (nm57_hunter_tags[0] && ek04_matches(tag, nm57_hunter_tags)) || strstr(label, "Bounty") ||
                        strstr(label, "bounty");
    const bool power =
        nm57_power && (wc == KJA_W_PISTOL || wc == KJA_W_RIFLE || wc == KJA_W_REPEATER || wc == KJA_W_HEAVY);
    const bool snipe = nm57_snipe && (wc == KJA_W_RIFLE || wc == KJA_W_SNIPER) && (elite || hunter);
    if (!power && !snipe) return;
    const auto stats = kja_item_native::field<uintptr_t>(c, 0x1198);
    if (!stats || nat::faulted) return;
    kja_testkit_native::Vm vm{};
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok) {
        power57_tried[slot] = {};
        return;
    } // VM busy: next offer
    kja_racial_native::LoadedStore feats{&vm, stats, id};
    bool hadP = false, hadS = false;
    const bool okP = !power || (feats.has(29, hadP) && (hadP || feats.add(29)));
    const bool okS = !snipe || (feats.has(31, hadS) && (hadS || feats.add(31)));
    if (log)
        log("POWER57C grant id=%08x tag=%s label=%s weapon=%u level=%d player_level=%d elite=%d hunter=%d power=%d/%d/%d snipe=%d/%d/%d",
            id, tag, label, wc, lv, pl, int(elite), int(hunter), int(power), int(hadP), int(okP), int(snipe), int(hadS),
            int(okS));
}
void boba57_offer(uint32_t id, const char* encounter_module) {
    if (!boba57_on) return;
    const auto c = nat::creature(id);
    if (!c) return;
    char label[128]{};
    kja_droid_native::appearance_label(c, label);
    char tag[32]{};
    kja_companion_native::tag(id, tag);
    boba57_arm(id, label, tag, "classic", encounter_module);
}
// The rocket of a worn utility: its own spell-190 property, finite (cost 6), any index.
bool hkgear57_round(uint32_t actor, uintptr_t util, kja_item_native::Use& use, uint16_t& charges) {
    __try {
        using kja_item_native::field;
        const auto creature = nat::creature(actor);
        const auto row = kja_item_native::row(kja_hkai01::wrist_spell);
        if (!creature || !row || !kja_item_native::script_is(row, "k_sup_grenade") ||
            !reinterpret_cast<bool(__thiscall*)(uintptr_t, uintptr_t, int, int)>(0x5d2f80)(creature, util, 0, 0))
            return false;
        for (unsigned p = 0; p < 8; ++p) {
            const auto prop = ek04_item_property(util, p);
            if (!prop) break;
            if (field<uint16_t>(prop, 0) != 10 || field<uint16_t>(prop, 2) != kja_hkai01::wrist_spell) continue;
            if (!field<uint8_t>(prop, 12) || field<uint8_t>(prop, 17) != 255 || field<uint16_t>(prop, 6) != 6)
                return false;
            charges = reinterpret_cast<uint16_t(__thiscall*)(uintptr_t, uint8_t)>(0x603b50)(util, uint8_t(p));
            if (!charges) return false;
            use = {actor, area, field<uint32_t>(util, 0x14), p, kja_hkai01::wrist_spell, player, kja_items::Kind{}};
            return true;
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("HKGEAR57 rocket readback");
        return false;
    }
}
void hkai01_shield_supply(const kja_testkit_native::Vm& vm, uint32_t actor) {
    constexpr kja_enemykit04::Item shield{"d_shield_01", 75, kja_hkai01::shield_spell};
    uint32_t installed = KJA_ITEM_NONE;
    if (!kja_testkit_native::in_slot(vm, 10, actor, installed) || (installed && installed != KJA_ITEM_NONE)) return;
    kja_testkit_native::ItemInfo item{};
    if (!kja_testkit_native::possessed(vm, actor, shield.resref, item)) return;
    if (!item.valid && !kja_testkit_native::create(vm, shield.resref, actor, 1, true, item)) return;
    const bool equipped =
        item.valid && ek04_binding(item.id, shield, "k_sup_bands") && ek04_equip(vm, actor, item.id, 10);
    if (log) log("HKAI01 shield_equip actor=%08x item=%08x equipped=%d", actor, item.id, int(equipped));
}

void hkai01_wrist_supply(const kja_testkit_native::Vm& vm, const kja_npc_grant& grant) {
    constexpr kja_enemykit04::Item wrist{kja_hkai01::wrist_item, kja_hkai01::wrist_base, kja_hkai01::wrist_spell};
    const auto actor = grant.object_id;
    auto refused = [&](const char* reason) {
        if (log)
            log("HKAI01 grant_refused tool=rocket id=%08x gen=%u epoch=%u reason=%s", actor, grant.generation,
                grant.owner_epoch, reason);
    };
    auto equipped = [&](uint32_t item, int arm) {
        if (log)
            log("HKAI01 grant tool=rocket id=%08x gen=%u epoch=%u item=%08x slot=%d", actor, grant.generation,
                grant.owner_epoch, item, arm);
    };
    if (kja_chargen5::raw_exists(wrist.resref, 2025) != 1) {
        refused("provider_missing");
        return;
    }
    kja_testkit_native::ItemInfo item{};
    if (!kja_testkit_native::possessed(vm, actor, wrist.resref, item)) {
        refused("inventory_probe");
        return;
    }
    int free_arm = -1;
    for (int arm : {7, 8}) {
        uint32_t installed = KJA_ITEM_NONE;
        if (!kja_testkit_native::in_slot(vm, arm, actor, installed)) {
            refused("slot_probe");
            return;
        }
        if (item.valid && installed == item.id) {
            if (ek04_binding(item.id, wrist, "k_sup_grenade"))
                equipped(item.id, arm);
            else
                refused("item_binding");
            return;
        }
        if ((!installed || installed == KJA_ITEM_NONE) && free_arm < 0) free_arm = arm;
    }
    if (free_arm < 0) {
        refused("slots_occupied");
        return;
    }
    if ((item.valid || kja_testkit_native::create(vm, wrist.resref, actor, 1, true, item)) && item.valid &&
        ek04_binding(item.id, wrist, "k_sup_grenade") && ek04_equip(vm, actor, item.id, free_arm)) {
        if (log) log("HKAI01 wrist_equip actor=%08x item=%08x slot=%d equipped=1", actor, item.id, free_arm);
        equipped(item.id, free_arm);
    } else
        refused("native_equip");
}

// The HK's own worn wrist launcher fires the JKA rocket (patch_hkwrist57_v001 docstring).
bool hkwrist57_on = true;
unsigned hkwrist57_base = 117;
uint32_t hkwrist57_seen[KJA_NPC_SLOTS]{};
// Arm 7/8 launcher item pointer (base [bhauthority] base5 with a cast spell, or base 76 with spell 190, not
// kja_hkwrist57).
uintptr_t hkwrist57_item(uintptr_t creature, unsigned& property) {
    using kja_item_native::field;
    const auto inventory = creature ? field<uintptr_t>(creature, 0x1150) : 0;
    if (!inventory) return 0;
    using Slot = uintptr_t(__thiscall*)(uintptr_t, DWORD);
    for (unsigned a : {8u, 7u}) {
        const auto item = reinterpret_cast<Slot>(0x6d0620)(inventory, 1u << a);
        if (!item) continue;
        const auto base = field<uint32_t>(item, 0x0c);
        const auto* tag = field<const char*>(item, 0x28);
        if ((base != hkwrist57_base && base != 76) || (tag && !_stricmp(tag, "kja_hkwrist57"))) continue;
        for (unsigned p = 0; p < 16; ++p) {
            const auto prop = ek04_item_property(item, p);
            if (!prop) break;
            if (field<uint16_t>(prop, 0) != 10 || (base == 76 && field<uint16_t>(prop, 2) != 190)) continue;
            property = p;
            return item;
        }
    }
    return 0;
}
bool hkwrist57_own(uint32_t actor, kja_item_native::Use& use, uint16_t& charges) {
    __try {
        using kja_item_native::field;
        const auto creature = nat::creature(actor);
        unsigned p = 0;
        const auto item = hkwrist57_item(creature, p);
        if (!item ||
            !reinterpret_cast<bool(__thiscall*)(uintptr_t, uintptr_t, int, int)>(0x5d2f80)(creature, item, 0, 0))
            return false;
        const auto prop = ek04_item_property(item, p);
        if (!prop || !field<uint8_t>(prop, 12) || field<uint8_t>(prop, 17) != 255) return false;
        charges = reinterpret_cast<uint16_t(__thiscall*)(uintptr_t, uint8_t)>(0x603b50)(item, uint8_t(p));
        if (!kja_hkai01::finite_round(charges, field<uint16_t>(prop, 6))) return false;
        use = {actor, area, field<uint32_t>(item, 0x14), p, field<uint16_t>(prop, 2), player, kja_items::Kind{}};
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("HKWRIST57 readback");
        return false;
    }
}
bool hkwrist57_launcher_id(uint32_t id) {
    __try {
        const auto s = kja_item_native::server();
        const auto it = s ? kja_item_native::resolve(s, id, true) : 0;
        if (!it) return false;
        const auto base = kja_item_native::field<uint32_t>(it, 0x0c);
        const auto* tag = kja_item_native::field<const char*>(it, 0x28);
        return (base == hkwrist57_base || base == 76) && !(tag && !_stricmp(tag, "kja_hkwrist57"));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
template <class Grant> void hkwrist57_spawn(int i, const Grant& g, bool named) {
    if (!log || !hkwrist57_on || i < 0 || i >= KJA_NPC_SLOTS ||
        hkwrist57_seen[i] == (g.object_id ^ (g.generation << 20)))
        return;
    hkwrist57_seen[i] = g.object_id ^ (g.generation << 20);
    const char* tag = "none";
    __try {
        unsigned p = 0;
        const auto item = hkwrist57_item(nat::creature(g.object_id), p);
        const auto* t = item ? kja_item_native::field<const char*>(item, 0x28) : nullptr;
        if (item) tag = t ? t : "?";
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        tag = "fault";
    }
    log("HKWRIST57 hk id=%08x gen=%u ja_owned=1 named=%d hkai01_owned=%d devices=%d gear_on=%d launcher=%s",
        g.object_id, g.generation, int(named), int(hkai01_owned(unsigned(i))), int(devices_live08()), int(hkgear57_on),
        tag);
}
bool hkai01_wrist_round(uint32_t actor, kja_item_native::Use& use, uint16_t& charges) {
    constexpr kja_enemykit04::Item wrist{kja_hkai01::wrist_item, kja_hkai01::wrist_base, kja_hkai01::wrist_spell};
    if (hkwrist57_on && hkwrist57_own(actor, use, charges)) return true; // His own launcher first
    if (hkgear57_on) { // The worn combined utility carries the rocket next to flame + stun
        const auto util57 = hkgear57_worn(actor);
        if (util57) return hkgear57_round(actor, util57, use, charges);
    }
    kja_testkit_native::Vm vm{};
    kja_testkit_native::ItemInfo info{};
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok ||
        !kja_testkit_native::possessed(vm, actor, wrist.resref, info) || !info.valid ||
        !ek04_binding(info.id, wrist, "k_sup_grenade"))
        return false;
    bool equipped = false;
    for (int arm : {7, 8}) {
        uint32_t found = KJA_ITEM_NONE;
        if (!kja_testkit_native::in_slot(vm, arm, actor, found)) return false;
        equipped |= found == info.id;
    }
    if (!equipped) return false;
    __try {
        using kja_item_native::field;
        const auto srv = kja_item_native::server();
        const auto item = srv ? kja_item_native::resolve(srv, info.id, true) : 0;
        const auto creature = nat::creature(actor);
        if (!item || !creature ||
            !reinterpret_cast<bool(__thiscall*)(uintptr_t, uintptr_t, int, int)>(0x5d2f80)(creature, item, 0, 0))
            return false;
        const auto prop = ek04_item_property(item, 0);
        if (!prop || field<uint16_t>(prop, 0) != 10 || field<uint16_t>(prop, 2) != wrist.spell ||
            !field<uint8_t>(prop, 12) || field<uint8_t>(prop, 17) != 255 || ek04_item_property(item, 1))
            return false;
        charges = reinterpret_cast<uint16_t(__thiscall*)(uintptr_t, uint8_t)>(0x603b50)(item, 0);
        if (!kja_hkai01::finite_round(charges, field<uint16_t>(prop, 6))) return false;
        use = {actor, area, info.id, 0, wrist.spell, player, kja_items::Kind{}};
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("HKAI01 wrist item readback");
        return false;
    }
}

bool hkai01_pay_round(uint32_t actor, uint32_t expected) {
    kja_item_native::Use use{};
    uint16_t before = 0;
    if (!hkai01_wrist_round(actor, use, before) || use.item != expected) return false;
    __try {
        kja_item_native::consume(use);
        const auto srv = kja_item_native::server();
        const auto item = srv ? kja_item_native::resolve(srv, use.item, true) : 0;
        if (!item) return false;
        const auto after = reinterpret_cast<uint16_t(__thiscall*)(uintptr_t, uint8_t)>(0x603b50)(
            item, uint8_t(use.property)); // The rocket's own index
        if (log)
            log("HKAI01 wrist_charge actor=%08x item=%08x before=%u after=%u", actor, use.item, unsigned(before),
                unsigned(after));
        if (log) {
            const auto* t57 = kja_item_native::field<const char*>(item, 0x28);
            log("HKWRIST57 rocket source=item actor=%08x item=%08x tag=%s base=%u spell=%u", actor, use.item,
                t57 ? t57 : "?", kja_item_native::field<uint32_t>(item, 0x0c), unsigned(use.spell));
        }
        return after + 1 == before;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("HKAI01 wrist item debit");
        return false;
    }
}
