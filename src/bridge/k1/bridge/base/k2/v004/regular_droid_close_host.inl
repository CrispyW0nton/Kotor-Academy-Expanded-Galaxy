// Included in the current ENEMY01 Runtime. Device dispatch, hit rolls and all
// effect application stay with the existing native owners.
kja_droid_close::State regular_droid_close[KJA_NPC_SLOTS]{};
uint64_t regular_droid_next_observation = 0;
static constexpr unsigned Close53NoStrike=0x44433206u;
struct Close53Note {
    uint32_t host=0, area=0, actor=0, generation=0, epoch=0;
    uint32_t event=0, token=0, target=0, targetGeneration=0;
    bool entered=false, broke=false, landed=false;
    uint64_t diagnosticAt=0;
};
Close53Note droidclose53_notes[KJA_NPC_SLOTS]{};

Close53Note& droidclose53_note(int index) {
    auto& n=droidclose53_notes[index];
    const auto& g=slot[index].grant;
    if(n.host!=out.host_epoch || n.area!=area || n.actor!=g.object_id ||
       n.generation!=g.generation || n.epoch!=g.owner_epoch) {
        n={};
        n.host=out.host_epoch; n.area=area; n.actor=g.object_id;
        n.generation=g.generation; n.epoch=g.owner_epoch;
    }
    return n;
}

void droidclose53_gate(int index,const char* why,float range=0.f,float reach=0.f) {
    if(!log || !droidclose53_peer(slot[index]))return;
    auto& n=droidclose53_note(index);
    const auto now=ms();
    if(now<n.diagnosticAt)return;
    n.diagnosticAt=now+350;
    log("DROIDCLOSE53 host_gate id=%08x epoch=%u reason=%s dist=%dcm reach=%dcm",
        n.actor,n.epoch,why,int(range*100.f+.5f),int(reach*100.f+.5f));
}

void droidclose53_contact(int index,const kja_cb_event& event) {
    if(!droidclose53_peer(slot[index]))return;
    auto& n=droidclose53_note(index);
    n.event=event.sequence; n.token=event.attack_token;
    n.target=event.target; n.targetGeneration=event.target_generation;
    n.landed=false;
}

bool droidclose53_routed(const kja_cb_event& e) {
    if(!droidclose53_on || e.reserved!=kja_ranged02::BashTag)return false;
    const int index=owner.find_owning(e.attacker);
    if(index<0)return false;
    const auto& n=droidclose53_note(index);
    return n.host==e.host_epoch && n.epoch==e.loadout_revision && n.event==e.sequence &&
        n.token==e.attack_token && n.target==e.target && n.targetGeneration==e.target_generation;
}

void droidclose53_verdict(const kja_cb_verdict& v) {
    if(!droidclose53_on || !v.attack_token)return;
    const int index=owner.find_owning(v.attacker);
    if(index<0)return;
    auto& n=droidclose53_note(index);
    if(n.host!=v.host_epoch || n.event!=v.event_sequence || n.token!=v.attack_token ||
       n.target!=v.target || n.targetGeneration!=v.target_generation)return;
    n.token=0;
    const bool rolled=v.status==KJA_CB_VS_ROLLED && v.natural>0 && v.natural<=20;
    const bool hit=rolled && v.result>=KJA_CB_HIT && v.result<=KJA_CB_AUTO &&
                   !(v.flags&guard_runtime149::Verdict);
    n.landed=hit && !(v.flags&KJA_CB_VF_KILLED);
    ranged_kit[index].bash_used=v.attack_token;
    if(rolled && log)log("DROIDCLOSE53 bash id=%08x roll=%d hit=%d",v.attacker,int(v.natural),int(hit));
    if(auto* close=regular_droid_record(n.actor,n.generation)) {
        if(rolled)close->bash_contact(ms());
        else droidtac53_disengage(*close,ms(),true);
    }
    if(!rolled)droidclose53_gate(index,"combat_no_roll");
}

// DROIDTAC53. The existing native contact and save own the outcome.
kja_droid_close::Identity droidtac53_stun_identity[KJA_NPC_SLOTS]{};
bool droidtac53_close_lease(const kja_droid_close::State& state) const {
    const auto& key=droidtac53_stun_identity[&state-regular_droid_close];
    return key.actor && key==state.identity;
}
// Disengage after the close attempt even with no item, a saved effect, or lost contact.
bool droidtac53_disengage(kja_droid_close::State& state,uint64_t now,bool enabled) {
    using kja_droid_close::Phase;
    if (!enabled) {
        state.recover(now);
        return false;
    }
    state.phase=Phase::Retreat;
    state.until=now+kja_droid_close::RetreatMs;
    return true;
}

void droidtac53_observe_close(kja_droid_close::State& state,bool enabled,uint64_t now,float range,float reach) {
    using kja_droid_close::Phase;
    if (enabled && ((state.phase==Phase::Bashing && now>=state.until) ||
                    (state.phase==Phase::CloseChecked && now+kja_droid_close::ReadyMs>=state.until+650))) {
        droidtac53_disengage(state,now,true);
        return;
    }
    state.update(state.identity,true,now,range,reach);
}

uint32_t regular_droid_ranged(const kja_equipped_weapon& right, const kja_equipped_weapon& left) {
    if (kja_blaster::ranged(right.weapon_class)) return right.object_id;
    if (right.weapon_class == KJA_W_NONE && kja_blaster::ranged(left.weapon_class)) return left.object_id;
    return KJA_ITEM_NONE;
}

const char* regular_droid_body_gate(int index) {
    const auto& entry = slot[index];
    const auto& g = entry.grant;
    if (owner.slot[index].state != KJA_NPC_OWNED || !entry.active_echo ||
        !kja_e07::machine(g) || kja_companion::ally(g) || kja_companion_native::member(g.object_id) ||
        (g.flags & KJA_NPC_G_BOSS) || kja_eai05::stationary(g) ||
        native09_owned(g.object_id) || kja_e07::hk_body(entry.appearance_label) ||
        kja_d13::code(g.reserved[2]) == 4 || kja_hkai01::tagged(g.reserved[2]) ||
        (entry.effects.mask & (KJA_NPC_E_KNOCKDOWN | kja_stun::hold_bits))) return "owner_body_or_hold";
    const auto creature = nat::creature(g.object_id);
    if (!creature || kja_eai06::kind(kja_dm01_k2::appearance_row(creature)) != kja_eai06::Droid) return "not_droid";
    return nullptr;
}

const kja_dm01::Cap* regular_droid_body(int index,const char** reason=nullptr) {
    const auto fail=[&](const char* why)->const kja_dm01::Cap* { if(reason)*reason=why; return nullptr; };
    if(const auto* why=regular_droid_body_gate(index))return fail(why);
    const auto& entry=slot[index];
    const auto& g=entry.grant;
    if((!droidclose53_peer(entry) && droidtac53_peer(entry) && !kja_blaster::ranged(g.right.weapon_class)) ||
       regular_droid_ranged(g.right,g.left)==KJA_ITEM_NONE)return fail("ranged_hand");
    const auto creature=nat::creature(g.object_id);
    kja_loadout load{};
    if (!nat::loadout(g.object_id,load) || load.right.object_id!=g.right.object_id ||
        load.left.object_id!=g.left.object_id)return fail("loadout_changed");
    const auto& cap=kja_dm01_k2::rt;
    char model[33]{};
    // Transform-only ownership keeps the model on native clips. The measured rig still decides capability.
    const auto verdict=cap.verdict(creature,entry.appearance_label,load,model);
    if (!_stricmp(model,"p_hk47") || !_stricmp(model,"p_hk50") || !_stricmp(model,"p_hk51"))return fail("hk_body");
    if(!cap.on)return fail("capability_off");
    if(!verdict.known || !verdict.cap)return fail("model_not_in_table");
    if(!verdict.melee_ok || (droidclose53_peer(entry) && !verdict.cap->nstrike))return fail("no_strike_clip");
    return verdict.cap;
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

// DROIDCLOSE53 v003 (Dec 3 2026, hotfix53/patch_v024): the native body radius, the circle that keeps two bodies apart in the
// game and in the JA seat. 0 when it cannot be read.
static float droidclose53_body_radius(uint32_t id) {
    __try {
        const auto c = nat::creature(id);
        const auto context = c ? *reinterpret_cast<const uintptr_t*>(c + 0x380) : 0;
        const float r = context ? *reinterpret_cast<const float*>(context + 4) : 0.f;
        return std::isfinite(r) && r > 0.f && r < 5.f ? r : 0.f;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0.f; }
}
uint32_t droidclose53_reach_told[8]{};
unsigned droidclose53_reach_lines = 0;

float regular_droid_reach(uint32_t actor, uint32_t target,bool close53=false) {
    auto& capability = kja_dm01_k2::rt;
    const auto floor = kja_dm01::floor_m(capability.hr_of(actor), capability.hr_of(target),
                                        capability.cfg.contact_margin_m);
    float reach = std::max(close53?1.60f:0.f,kja_droid_close::contact_reach(floor));
    if (close53) {
        // Self-test Dec 3 23:02: "peer_gate reason=contact_range dist=170cm reach=160cm" with a mining droid touching the
        // player: a 1.60 m reach never landed.
        // DROIDCLOSE53 v004 (hotfix53/patch_v025): v003 added the two radii (0.90 + about 0.30 + 0.25 = 1.45 m), stayed under
        // the 1.60 m floor and changed nothing (23:53 "enter id=.. dist=168cm" twice, no strike). The JA seat keeps two bodies
        // apart as boxes: corner to corner the centres stand (a + b) * 1.414 apart = the measured 1.68-1.70 m. The reach
        // covers that corner distance + 0.20 m, capped at 2.55 m (the close entry is 2.70 m). One line per droid, widened
        // or not, so the numbers are in every log.
        const float a = droidclose53_body_radius(actor), b = droidclose53_body_radius(target);
        if (a > 0.f && b > 0.f) reach = std::max(reach, std::min(2.55f, (a + b) * 1.4143f + .20f));
        bool told = false;
        for (const auto id : droidclose53_reach_told) told = told || id == actor;
        if (!told && log && droidclose53_reach_lines < 48) {
            droidclose53_reach_told[droidclose53_reach_lines++ % 8] = actor;
            log("DROIDCLOSE53 reach v004 id=%08x body=%dcm target_body=%dcm reach=%dcm", actor,
                int(a*100.f+.5f), int(b*100.f+.5f), int(reach*100.f+.5f));
        }
    }
    return reach;
}

// DROIDCLOSE53 v003: names the first check of regular_droid_target that refuses. Log only: the same checks, the same order.
const char* droidclose53_target_why(uint32_t actor, uint32_t target) {
    nat::Facts source{}, victim{};
    if (target == KJA_ITEM_NONE) return "no_target";
    if (!nat::facts(actor, source, false) || !source.valid) return "droid_facts";
    if (!nat::facts(target, victim, false) || !victim.valid) return "target_facts";
    if (source.area != area || victim.area != area) return "area";
    if (source.hp <= 0 || victim.hp <= 0) return "hp";
    if (source.commandable != 1) return "uncommandable";
    if (source.dialog_owner != DIALOG_NONE) return "dialog";
    if (source.scripted_queue) return "scripted_queue";
    if (kja_companion::direction(combat_context, actor, target) != 2) return "not_fighting_target";
    if (!nat::is_enemy(target, actor)) return "not_enemy";
    if (!scene_actor_allowed02(actor, source) || !scene_actor_allowed02(target, victim)) return "scene";
    if (!kja_stealth_runtime::may_cast(actor, target, area)) return "stealth";
    const auto* entity = snapshot_entity(combat_context, target);
    if (target != player && (!entity || !kja_cb::valid(*entity) || entity->hp <= 0)) return "snapshot";
    return "range";
}
void droidclose53_target_gate(int index, uint32_t target, float range) {
    if (!log || !droidclose53_peer(slot[index])) return;
    if (ms() < droidclose53_note(index).diagnosticAt) return;
    droidclose53_gate(index, range > 0.f ? "enter_range" : droidclose53_target_why(slot[index].grant.object_id, target), range);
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
    if (!regular_droid_target(g.object_id, target, generation, range)) {
        droidclose53_target_gate(index,target,0.f); // DROIDCLOSE53 v003: the refusing check by name
        return false;
    }
    auto* state = regular_droid_record(g.object_id, g.generation, true);
    if (!state) return false;
    const uint64_t now = ms();
    const kja_droid_close::Identity key{out.host_epoch, area, g.object_id, g.generation,
                                      target, generation, regular_droid_ranged(g.right,g.left)};
    const bool close53=droidclose53_peer(slot[index]);
    if(close53 && !droidclose53_attack(slot[index]))return false;
    const auto reach = regular_droid_reach(g.object_id,target,close53);
    state->update(key, true, now, range, reach);
    auto requested = *state;
    if (!requested.begin_bash(now, range, reach)) {
        droidclose53_gate(index,range>reach?"native_range":"native_phase_or_cooldown",range,reach);
        return false;
    }
    if(close53)requested.cooldown=now+8000;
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
        if (log && droidtac53_peer(slot[index])) log("DROIDTAC53 event id=%08x kind=bash",g.object_id);
        if (log) log("DROIDCLOSE227 bash actor=%08x target=%08x gen=%u clip=%s contact_ms=%u rifle=%08x",
            g.object_id, target, generation, cap->strike[clip], contact_ms, key.rifle);
        return true;
    }
    if(close53) {
        droidclose53_gate(index,"native_clip_unavailable",range,reach);
        *state=requested;
        state->bash_contact(now); // Enter the equipment/retreat stage. No combat contact or roll is emitted.
    } else state->recover(now);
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
        range > regular_droid_reach(e.attacker,e.target,droidclose53_peer(slot[index])) + .14f ||
        generation != e.target_generation) {
        droidclose53_gate(index,"native_contact_range_or_identity",range);
        return false;
    }
    const auto now=ms();
    if(droidclose53_peer(slot[index]))
        return droidclose53_attack(slot[index]) &&
            state->phase==kja_droid_close::Phase::Bashing && now<state->until;
    return state->bash_contact(now);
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

bool droidclose53_no_ray(int index,kja_droid_close::State& state,uint64_t now,bool tactical) {
    if(droidclose53_peer(slot[index])) {
        auto& note=droidclose53_note(index);
        const auto key=state.identity;
        if(note.landed && note.target==key.target && note.targetGeneration==key.target_generation) {
            note.landed=false;
            uint32_t generation=0;
            float range=0.f;
            const auto target=nat::creature(key.target);
            if(target && regular_droid_target(key.actor,key.target,generation,range) &&
               generation==key.target_generation && range<=regular_droid_reach(key.actor,key.target,true)+.14f &&
               !kja_companion_native::member(key.actor)) {
                const bool down=(read_effects(target)&KJA_NPC_E_KNOCKDOWN)!=0;
                const bool applied=kja_forcepwr13::knock(key.target,generation,down);
                if(log)log("DROIDCLOSE53 knockdown id=%08x target=%08x applied=%d",key.actor,key.target,int(applied));
            }
        }
    }
    droidtac53_disengage(state,now,tactical);
    return false;
}

bool regular_droid_try_stun(int index, uintptr_t creature, const nat::Facts& facts) {
    const auto& g = slot[index].grant;
    auto* state = regular_droid_record(g.object_id,g.generation);
    const bool close53=droidclose53_peer(slot[index]);
    if (!state || state->phase != kja_droid_close::Phase::CloseChecked ||
        (close53?regular_droid_body_gate(index)!=nullptr:!regular_droid_body(index)) ||
        facts.head != HEAD_EMPTY || slot[index].cast.active) return false;
    const uint64_t now = ms();
    const auto key = state->identity;
    // DROIDABIL53: a native shock lease may have come from the ordinary device scan.
    const bool tactical=droidtac53_peer(slot[index]);
    if(!devices08.live || devices08.pending.active)
        return close53?droidclose53_no_ray(index,*state,now,tactical):false;
    if (tactical && (!droid53_abilities || !droidlive53_devices)) {
        return droidclose53_no_ray(index,*state,now,true);
    }
    if(droid53_abilities){
        const auto& cd=devices08.get(g.object_id,g.generation,now);
        if(now<cd.next_any||now<cd.next[kja_e08::Shock])return droidclose53_no_ray(index,*state,now,tactical);
    }
    uint32_t generation = 0;
    float range = 0;
    kja_e08::Context ctx{};
    if (!regular_droid_target(key.actor,key.target,generation,range) || generation != key.target_generation ||
        key.rifle != regular_droid_ranged(g.right,g.left)) {
        state->recover(now);
        return false;
    }
    if (!device_context08(key.actor,key.target,nullptr,ctx) || ctx.target_held) {
        droidtac53_disengage(*state,now,tactical);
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
        return droidclose53_no_ray(index,*state,now,tactical);
    }
    release(index,KJA_NPC_R_SCRIPTED);
    if (owner.slot[index].state != KJA_NPC_RELEASING) {
        state->recover(now);
        return false;
    }
    devices08.reserve(index,key.actor,key.generation,owner.slot[index].owner_epoch,key.target,
                      key.target_generation,stun,now);
    droidtac53_stun_identity[state-regular_droid_close]=tactical?key:kja_droid_close::Identity{};
    if (log) log("DROIDCLOSE227 stun_lease actor=%08x target=%08x tgen=%u item=%08x spell=%u",
        key.actor,key.target,key.target_generation,stun.item,stun.spell);
    return true;
}

void regular_droid_offer(int index, kja_npcmodes::Actor& out_actor, uint64_t started, unsigned marker) {
    const auto& g = slot[index].grant;
    const bool close53=droidclose53_peer(slot[index]);
    const char* reason=nullptr;
    const auto* cap=regular_droid_body(index,&reason);
    if (!cap && (!close53 || regular_droid_body_gate(index) || !std::strcmp(reason,"hk_body"))) {
        if(slot[index].status.force_requests&0x00100000u)droidclose53_gate(index,reason?reason:"owner");
        return;
    }
    auto* state = regular_droid_record(g.object_id, g.generation);
    const auto now = ms();
    if(close53) {
        auto& note=droidclose53_note(index);
        const unsigned status=slot[index].status.force_requests;
        const bool enter=(status&0x00100000u)!=0, breaking=(status&0x00200000u)!=0;
        const unsigned seat=kja_droidlive::target_seat(status)&15u;
        const uint32_t target=seat==1?player:seat>=2 && seat<2+KJA_NPC_SLOTS && slot[seat-2].active_echo?
            slot[seat-2].grant.object_id:NONE;
        uint32_t generation=0;
        float range=0.f;
        if(enter && !note.entered && ((slot[index].status.flags>>kja_droidai53::RoleShift)&3u)==kja_droidai53::Closer) {
            note.landed=false;
            if(regular_droid_target(g.object_id,target,generation,range) && range<=2.75f) {
                if(log)log("DROIDCLOSE53 enter id=%08x dist=%dcm",g.object_id,int(range*100.f+.5f));
                note.entered=true;
                if(!cap) {
                    droidclose53_gate(index,reason,range);
                    if(range<=2.70f && (state || (state=regular_droid_record(g.object_id,g.generation,true))) &&
                       (state->phase==kja_droid_close::Phase::Ready ||
                        (state->phase==kja_droid_close::Phase::Recovery && now>=state->cooldown))) {
                        *state={};
                        state->identity={out.host_epoch,area,g.object_id,g.generation,target,generation,
                                         regular_droid_ranged(g.right,g.left)};
                        state->phase=kja_droid_close::Phase::CloseChecked;
                        state->until=now+kja_droid_close::ReadyMs;
                        state->touched=now;
                        state->cooldown=now+8000;
                    }
                }
            } else droidclose53_target_gate(index,target,range); // DROIDCLOSE53 v003: the refusing check, or enter_range + distance
        }
        if(!enter)note.entered=false;
        if(breaking && !note.broke && log) {
            const auto family=slot[index].droidlive53_family;
            const auto chassis=kja_enemy02::droid_family(g);
            const int to=chassis==kja_enemy02::Spyder?500:chassis==kja_enemy02::War?800:
                family==kja_droidlive::MiningTwo?750:family==kja_droidlive::Hover?650:
                family==kja_droidlive::Sentry?700:family==kja_droidlive::Tank?1000:600;
            log("DROIDCLOSE53 break id=%08x to=%dcm",g.object_id,to);
        }
        note.broke=breaking;
    }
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
            const auto cooldown=state->cooldown;
            if(close53 && state->phase==kja_droid_close::Phase::Retreat) {
                // JA owns the checked walk to the preferred band. Keep publishing across the native ray handback.
                if(now>=state->until)state->recover(now);
            } else droidtac53_observe_close(*state,droidtac53_peer(slot[index]),now,range,
                                          regular_droid_reach(g.object_id,identity.target,close53));
            if(close53 && cooldown && state->phase==kja_droid_close::Phase::Recovery) {
                state->until=state->cooldown=cooldown;
                if(now>=cooldown)state->phase=kja_droid_close::Phase::Ready;
            }
        }
    } else if (state) {
        state->update(state->identity,true,now,0.f);
    }
    const unsigned offer = !cap && (!state || state->phase==kja_droid_close::Phase::Ready) ?
        Close53NoStrike : state ? state->offer() : kja_droid_close::BashOffer;
    if (!offer) return;
    out_actor.kit_kind = offer;
    const bool have_target = state && state->identity.target && state->phase != kja_droid_close::Phase::Ready;
    out_actor.kit_offer = unsigned(regular_droid_reach(g.object_id,have_target ? state->identity.target : player,close53)*100.f + .5f);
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
            const bool tactical=safe && key.host==out.host_epoch && key.area==area &&
                droidtac53_close_lease(state);
            droidtac53_disengage(state,now,tactical);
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
