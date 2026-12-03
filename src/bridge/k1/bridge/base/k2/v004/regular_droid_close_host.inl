// Included in the current ENEMY01 Runtime. Device dispatch, hit rolls and all
// effect application stay with the existing native owners.
kja_droid_close::State regular_droid_close[KJA_NPC_SLOTS]{};
uint64_t regular_droid_next_observation = 0;

uint32_t regular_droid_ranged(const kja_equipped_weapon& right, const kja_equipped_weapon& left) {
    if (kja_blaster::ranged(right.weapon_class)) return right.object_id;
    if (right.weapon_class == KJA_W_NONE && kja_blaster::ranged(left.weapon_class)) return left.object_id;
    return KJA_ITEM_NONE;
}

const kja_dm01::Cap* regular_droid_body(int index) {
    const auto& entry = slot[index];
    const auto& g = entry.grant;
    if (owner.slot[index].state != KJA_NPC_OWNED || !entry.active_echo ||
        !kja_e07::machine(g) || kja_companion::ally(g) || kja_companion_native::member(g.object_id) ||
        (g.flags & KJA_NPC_G_BOSS) || kja_eai05::stationary(g) ||
        native09_owned(g.object_id) || kja_e07::hk_body(entry.appearance_label) ||
        kja_d13::code(g.reserved[2]) == 4 || kja_hkai01::tagged(g.reserved[2]) ||
        regular_droid_ranged(g.right,g.left) == KJA_ITEM_NONE ||
        (entry.effects.mask & (KJA_NPC_E_KNOCKDOWN | kja_stun::hold_bits))) return nullptr;
    const auto creature = nat::creature(g.object_id);
    if (!creature || kja_eai06::kind(kja_dm01_k2::appearance_row(creature)) != kja_eai06::Droid) return nullptr;
    kja_loadout load{};
    if (!nat::loadout(g.object_id,load) || load.right.object_id != g.right.object_id ||
        load.left.object_id != g.left.object_id) return nullptr;
    char model[33]{};
    // Transform-only ownership keeps the model on native clips. The measured rig still decides capability.
    const auto verdict = kja_dm01_k2::rt.verdict(creature, entry.appearance_label, load, model);
    if (!_stricmp(model,"p_hk47") || !_stricmp(model,"p_hk50") || !_stricmp(model,"p_hk51")) return nullptr;
    return verdict.known && verdict.melee_ok && verdict.cap ? verdict.cap : nullptr;
}

kja_droid_close::State* regular_droid_record(uint32_t id, uint32_t generation, bool create = false) {
    kja_droid_close::State* free = nullptr;
    kja_droid_close::State* old = nullptr;
    for (auto& record : regular_droid_close) {
        if (record.identity.actor == id && record.identity.generation == generation &&
            record.identity.host == out.host_epoch && record.identity.area == area) return &record;
        if (!create) continue;
        const auto& key = record.identity;
        const auto* entity = key.actor ? snapshot_entity(combat_context,key.actor) : nullptr;
        if ((!key.actor || key.host != out.host_epoch || key.area != area || !entity ||
             !kja_cb::valid(*entity) || entity->generation != key.generation || entity->hp <= 0) && !free)
            free = &record;
        if ((record.phase == kja_droid_close::Phase::Recovery || record.phase == kja_droid_close::Phase::Ready ||
             (ms()>=record.until && record.phase!=kja_droid_close::Phase::ObserveEffect &&
              record.phase!=kja_droid_close::Phase::Pending)) &&
            owner.find_owning(key.actor) < 0 && (!old || record.touched < old->touched)) old = &record;
    }
    if (!free) free = old;
    if (create && free) *free = {};
    return create ? free : nullptr;
}

bool regular_droid_target(uint32_t actor, uint32_t target, uint32_t& generation, float& range) {
    nat::Facts source{}, victim{};
    if (target == KJA_ITEM_NONE || !nat::facts(actor, source, false) || !nat::facts(target, victim, false) ||
        !source.valid || !victim.valid || source.area != area || victim.area != area ||
        source.hp <= 0 || victim.hp <= 0 || source.commandable != 1 ||
        source.dialog_owner != DIALOG_NONE || source.scripted_queue ||
        kja_companion::direction(combat_context, actor, target) != 2 || !nat::is_enemy(target, actor) ||
        !scene_actor_allowed02(actor, source) || !scene_actor_allowed02(target, victim) ||
        !kja_stealth_runtime::may_cast(actor, target, area)) return false;
    const auto* entity = snapshot_entity(combat_context, target);
    if (target != player && (!entity || !kja_cb::valid(*entity) || entity->hp <= 0)) return false;
    generation = target == player ? 0 : entity->generation;
    const auto dx = victim.feet.x-source.feet.x, dy = victim.feet.y-source.feet.y, dz = victim.feet.z-source.feet.z;
    range = std::sqrt(dx*dx + dy*dy + dz*dz);
    return std::isfinite(range);
}

float regular_droid_reach(uint32_t actor, uint32_t target) {
    auto& capability = kja_dm01_k2::rt;
    const auto floor = kja_dm01::floor_m(capability.hr_of(actor), capability.hr_of(target),
                                        capability.cfg.contact_margin_m);
    return kja_droid_close::contact_reach(floor);
}

// Both private campaigns run the exact hosted TSL image. Its existing action
// 161 stores native type 8 in CGameEffect +8. The native spell and creator
// fields are the same observed applied-effect fields used by FORCEFIX01.
bool regular_droid_stun_effect(uint32_t target, uint32_t actor, uint32_t spell, uint64_t& effect) {
    effect = 0;
    const auto creature = nat::creature(target);
    if (!creature) return false;
    __try {
        const int count = *reinterpret_cast<const int*>(creature + 0x14c);
        const auto list = *reinterpret_cast<const uintptr_t*>(creature + 0x148);
        if (count < 0 || count > 512 || (!list && count)) return false;
        for (int i = 0; i < count; ++i) {
            const auto item = *reinterpret_cast<const uintptr_t*>(list + i * sizeof(uintptr_t));
            if (!item || *reinterpret_cast<const uint16_t*>(item + 8) != 8 ||
                *reinterpret_cast<const uint32_t*>(item + 0x18) != actor ||
                *reinterpret_cast<const uint32_t*>(item + 0x1c) != spell) continue;
            const auto serial = *reinterpret_cast<const uint64_t*>(item);
            if (effect && serial != effect) return false;
            effect = serial;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { effect = 0; return false; }
}

bool regular_droid_bash_pose(int index, uintptr_t gob, uint32_t target, uint32_t& contact_ms) {
    const auto* cap = regular_droid_body(index);
    if (!cap) return false;
    const auto& g = slot[index].grant;
    uint32_t generation = 0;
    float range = 0;
    if (!regular_droid_target(g.object_id, target, generation, range)) return false;
    auto* state = regular_droid_record(g.object_id, g.generation, true);
    if (!state) return false;
    const uint64_t now = ms();
    const kja_droid_close::Identity key{out.host_epoch, area, g.object_id, g.generation,
                                      target, generation, regular_droid_ranged(g.right,g.left)};
    const auto reach = regular_droid_reach(g.object_id,target);
    state->update(key, true, now, range, reach);
    auto requested = *state;
    if (!requested.begin_bash(now, range, reach)) return false;
    for (int clip = 0; clip < cap->nstrike; ++clip) {
        const float marker = cap->hit_s[clip];
        if (!std::isfinite(marker) || marker < .12f || marker > .95f) continue;
        if (!kja_droid_native::play(gob, cap->strike[clip], 0, now, slot[index].native_clip)) continue;
        contact_ms = uint32_t(marker*1000.f);
        if (now + contact_ms >= slot[index].native_clip.until) {
            kja_droid_native::stop(gob, slot[index].native_clip);
            continue;
        }
        *state = requested;
        if (log) log("DROIDCLOSE227 bash actor=%08x target=%08x gen=%u clip=%s contact_ms=%u rifle=%08x",
            g.object_id, target, generation, cap->strike[clip], contact_ms, key.rifle);
        return true;
    }
    state->recover(now);
    return false;
}

bool regular_droid_bash_hit(int index, const kja_cb_event& e, uint64_t visible_ms, uint32_t marker) {
    const auto& g = slot[index].grant;
    auto* state = regular_droid_record(g.object_id, g.generation);
    if (!state || !marker || visible_ms + 40 < marker || visible_ms > marker + 280 ||
        !regular_droid_body(index) || state->identity.target != e.target ||
        state->identity.target_generation != e.target_generation ||
        state->identity.rifle != regular_droid_ranged(g.right,g.left)) return false;
    uint32_t generation = 0;
    float range = 0;
    if (!regular_droid_target(e.attacker, e.target, generation, range) ||
        range > regular_droid_reach(e.attacker,e.target) + .14f || generation != e.target_generation) return false;
    return state->bash_contact(ms());
}

bool regular_droid_pending(const kja_e08::Pending& pending) const {
    if (!pending.active) return false;
    for (const auto& state : regular_droid_close) {
        const auto& key = state.identity;
        if (state.phase == kja_droid_close::Phase::Pending && key.host == out.host_epoch && key.area == area &&
            key.actor == pending.actor && key.generation == pending.generation && key.target == pending.target &&
            key.target_generation == pending.target_generation && state.stun_spell == pending.item.spell) return true;
    }
    return false;
}

bool regular_droid_try_stun(int index, uintptr_t creature, const nat::Facts& facts) {
    const auto& g = slot[index].grant;
    auto* state = regular_droid_record(g.object_id,g.generation);
    if (!state || state->phase != kja_droid_close::Phase::CloseChecked || !regular_droid_body(index) ||
        facts.head != HEAD_EMPTY || slot[index].cast.active || !devices08.live || devices08.pending.active) return false;
    const uint64_t now = ms();
    const auto key = state->identity;
    uint32_t generation = 0;
    float range = 0;
    kja_e08::Context ctx{};
    if (!regular_droid_target(key.actor,key.target,generation,range) || generation != key.target_generation ||
        key.rifle != regular_droid_ranged(g.right,g.left) || !device_context08(key.actor,key.target,nullptr,ctx) || ctx.target_held) {
        state->recover(now);
        return false;
    }
    kja_e08::Item equipped[32]{};
    const int count = kja_e08_native::equipped(creature,equipped);
    kja_e08::Item stun{};
    for (int property = 0; property < count; ++property) {
        const auto& item = equipped[property];
        if ((item.spell == 116 || item.spell == 117) && kja_e08::priority(item,ctx) >= 0 &&
            (!stun.usable || item.spell > stun.spell)) stun = item;
    }
    uint64_t prior_effect = 0;
    if (!stun.usable || !regular_droid_stun_effect(key.target,key.actor,stun.spell,prior_effect) ||
        !state->reserve_stun(now,stun.spell,prior_effect)) {
        state->recover(now);
        return false;
    }
    release(index,KJA_NPC_R_SCRIPTED);
    if (owner.slot[index].state != KJA_NPC_RELEASING) {
        state->recover(now);
        return false;
    }
    devices08.reserve(index,key.actor,key.generation,owner.slot[index].owner_epoch,key.target,
                      key.target_generation,stun,now);
    if (log) log("DROIDCLOSE227 stun_lease actor=%08x target=%08x tgen=%u item=%08x spell=%u",
        key.actor,key.target,key.target_generation,stun.item,stun.spell);
    return true;
}

void regular_droid_offer(int index, kja_npcmodes::Actor& out_actor, uint64_t started, unsigned marker) {
    if (!regular_droid_body(index)) return;
    const auto& g = slot[index].grant;
    auto* state = regular_droid_record(g.object_id, g.generation);
    const auto now = ms();
    if (state && state->identity.target) {
        uint32_t generation = 0;
        float range = 0;
        const auto identity = state->identity;
        if (!regular_droid_target(g.object_id, identity.target, generation, range) ||
            generation != identity.target_generation || identity.rifle != regular_droid_ranged(g.right,g.left)) {
            state->recover(now);
            state->identity.target = 0;
            state->identity.target_generation = 0;
            state->identity.rifle = regular_droid_ranged(g.right,g.left);
        } else {
            state->update(identity, true, now, range, regular_droid_reach(g.object_id,identity.target));
        }
    } else if (state) {
        state->update(state->identity,true,now,0.f);
    }
    const unsigned offer = state ? state->offer() : kja_droid_close::BashOffer;
    if (!offer) return;
    out_actor.kit_kind = offer;
    const bool have_target = state && state->identity.target && state->phase != kja_droid_close::Phase::Ready;
    out_actor.kit_offer = unsigned(regular_droid_reach(g.object_id,have_target ? state->identity.target : player)*100.f + .5f);
    if (have_target) {
        out_actor.target = state->identity.target;
        out_actor.spell = state->identity.target_generation;
    }
    if (state && state->phase == kja_droid_close::Phase::Bashing && marker && started <= now) {
        out_actor.property = marker;
        out_actor.commit = unsigned(now - started);
    }
}

void regular_droid_observe() {
    const uint64_t now = ms();
    if (now < regular_droid_next_observation) return;
    regular_droid_next_observation = now + 60;
    const bool safe = live() && peer_fresh && in.requested && in.action && in.focus && !in.gui &&
        !in.paused && !in.scripted && !in.loading;
    for (auto& state : regular_droid_close) {
        if (state.phase != kja_droid_close::Phase::ObserveEffect) continue;
        const auto key = state.identity;
        if (!safe || key.host != out.host_epoch || key.area != area || now >= state.until) {
            if (log) log("DROIDCLOSE227 stun_unconfirmed actor=%08x target=%08x spell=%u",key.actor,key.target,state.stun_spell);
            state.recover(now);
            continue;
        }
        const auto* current = snapshot_entity(combat_context, key.actor);
        uint32_t generation = 0;
        float range = 0;
        kja_loadout load{};
        if (!current || current->generation != key.generation || !kja_cb::valid(*current) || current->hp <= 0 ||
            !regular_droid_target(key.actor,key.target,generation,range) || generation != key.target_generation ||
            !nat::loadout(key.actor,load) || regular_droid_ranged(load.right,load.left) != key.rifle) {
            state.recover(now);
            continue;
        }
        uint64_t serial = 0;
        if (!regular_droid_stun_effect(key.target,key.actor,state.stun_spell,serial) ||
            !state.effect(now,key.actor,key.target,generation,state.stun_spell,serial,true)) continue;
        devices08.get(key.actor,key.generation,now).hold_until=now;
        if (log) log("DROIDCLOSE227 stun_effect actor=%08x target=%08x tgen=%u spell=%u serial=%016llx retreat=1",
            key.actor, key.target, generation, state.stun_spell, static_cast<unsigned long long>(serial));
    }
}
