// Included in ENEMY01 Runtime beside the existing HK47KIT01 release owner.
uint64_t bhabil_rocket_until = 0;
uintptr_t bhabil_rocket_actor = 0, bhabil_rocket_victim = 0;
uintptr_t bhabil_rocket_action = 0;
bool bhabil_rocket_committed = false;
struct BhabilRocketTell {
    uint32_t actor = 0, generation = 0, epoch = 0, item = 0, target = 0, targetGen = 0;
    uint64_t at = 0;
} bhabilRocketTell;

bool bhabil_rocket_tell(int i, const kja_e08::Item& item, uint32_t target, uint32_t targetGen) {
    const auto now = ms();
    const auto& g = slot[i].grant;
    auto& tell = bhabilRocketTell;
    if (tell.actor == g.object_id && tell.generation == g.generation && tell.epoch == g.owner_epoch &&
        tell.item == item.item && tell.target == target && tell.targetGen == targetGen && now <= tell.at + 1800)
        return now >= tell.at + 750;
    if (tell.at && now <= tell.at + 1800) return false; // interrupted offer expires before it can be offered again
    if (nm_slot >= 0 || ek04_tell.actor != NONE) return false;
    const auto& feet = slot[i].feet;
    const kja_vec3 point{feet.x, feet.y, feet.z + 1.1f};
    if (!nm_effect(point, nm_cfg.cue_vfx) || !kja_vfx_native::sound(kja_vfx_native::mode_sniper_shot, point))
        return false;
    tell = {g.object_id, g.generation, g.owner_epoch, item.item, target, targetGen, now};
    if (log)
        log("BHABILCLASS02 hk47 tell actor=%08x target=%08x target_gen=%u gen=%u epoch=%u item=%08x", tell.actor,
            target, targetGen, tell.generation, tell.epoch, tell.item);
    return false;
}

bool bhabil_seen(uint32_t actor, uint32_t target) {
    kja_stealth_native::Cache cache{};
    if (!kja_stealth_native::snapshot(actor, area, cache)) return false;
    const auto seen = kja_stealth_native::pair(cache, 0, 0, target, 0);
    return seen.sample == kja_stealth::Cached &&
           (seen.native_bits & (kja_stealth::Seen | kja_stealth::Invisible)) == kja_stealth::Seen;
}

bool bhabil_rocket_target(uint32_t actor, uint32_t target, float range) {
    using namespace kja_bhabil02;
    if (target == player || kja_companion_native::member(target) || !in_range(hkRocket, range) ||
        !scene_actor_allowed02(actor) || !scene_actor_allowed02(target) || !bhabil_seen(actor, target))
        return false;
    nat::Facts from{}, to{};
    if (!nat::facts(actor, from, false) || !nat::facts(target, to, false) || from.area != area || to.area != area)
        return false;
    const float dx = to.feet.x - from.feet.x, dy = to.feet.y - from.feet.y, dz = to.feet.z - from.feet.z;
    for (int i = -1; i < 3; ++i) {
        const auto ally = i < 0 ? player : kja_companion_native::member_raw(i);
        if (!ally || ally == invalid || ally == actor) continue;
        nat::Facts f{};
        if (!nat::facts(ally, f, false)) return false;
        if (f.area == area && f.hp > 0 &&
            !clear_party_rocket(dx, dy, dz, f.feet.x - from.feet.x, f.feet.y - from.feet.y, f.feet.z - from.feet.z))
            return false;
    }
    return true;
}

int bhabil_rocket_choice(int slotIndex, uintptr_t creature, uint32_t& target, uint32_t& generation,
                         kja_e08::Item& item) {
    using namespace kja_bhabil02;
    if (bhabil_rocket_until) return -1;
    const auto& g = slot[slotIndex].grant;
    kja_e08::Item options[32]{};
    const int count = kja_e08_native::equipped(creature, options, true);
    int best = -1;
    float distance = 13.f;
    for (int i = 0; i < count; ++i) {
        if (options[i].spell != 190 || !hk47_matching(creature, options[i])) continue;
        kja_stealth_runtime::targets(combat_context, g.object_id, [&](uint32_t id, uint32_t gen) {
            kja_e08::Context cx{};
            if (!gen || !device_context08(g.object_id, id, nullptr, cx) || cx.range >= distance ||
                !bhabil_rocket_target(g.object_id, id, cx.range))
                return;
            target = id;
            generation = gen;
            distance = cx.range;
            best = i;
        });
    }
    if (best < 0) return -1;
    item = options[best];
    return best;
}

int bhabil_rocket_action_guard(uintptr_t creature, uintptr_t action, uint32_t item, unsigned property) {
    using kja_item_native::field;
    const auto& p = hk47_release;
    if (!bhabil_rocket_until || creature != bhabil_rocket_actor || id_of(creature) != p.actor || item != p.item.item ||
        property != p.item.property || field<uint32_t>(action, 0x44) != p.target ||
        (bhabil_rocket_action && bhabil_rocket_action != action))
        return -1;
    bhabil_rocket_action = action;
    if (bhabil_rocket_committed) return 1;
    const auto scene = kja_script::read();
    kja_e08::Context cx{};
    const bool legal =
        ms() <= bhabil_rocket_until && hk47_live() && p.generation && generation(p.actor) == p.generation &&
        p.target_generation && kja_script::reason(scene, true) == KJA_SCRIPT_NONE &&
        nat::creature(p.actor) == bhabil_rocket_actor && nat::creature(p.target) == bhabil_rocket_victim &&
        generation(p.target) == p.target_generation && p.actor != player && hk47_party(creature, p.actor) &&
        hk47_matching(creature, p.item) && device_context08(p.actor, p.target, nullptr, cx) &&
        bhabil_rocket_target(p.actor, p.target, cx.range);
    if (legal) return 1;
    if (field<int>(creature, 0x1074)) {
        field<int>(creature, 0x1074) = 0;
        using Clean = void(__thiscall*)(uintptr_t);
        reinterpret_cast<Clean>(0x589bf0)(creature);
        reinterpret_cast<Clean>(0x589c30)(creature);
    }
    bhabil_rocket_until = 0;
    if (log)
        log("BHABILCLASS02 hk47 cancelled actor=%08x target=%08x item=%08x gen=%u", p.actor, p.target, p.item.item,
            p.target_generation);
    return 0;
}
