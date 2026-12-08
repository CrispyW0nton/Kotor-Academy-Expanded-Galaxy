// Included by the existing NPCMODES01 runtime.
struct RangedKit {
    uint32_t id = 0, epoch = 0, generation = 0, token = 0, kind = 0, spent = 0;
    uint32_t pose_serial = 0, pose_kind = 0, bash_used = 0, droid_contact_ms = 0;
    uint64_t scan_at = 0, opened = 0, pose_at = 0;
    int hp = 0;
    unsigned hit_at_offer = 0, target_at_offer = 0;
    kja_item_native::Use item{};
};
struct RangedKitUse {
    uint32_t id = 0, gen = 0, mask = 0, heals = 0;
};
RangedKit ranged_kit[KJA_NPC_SLOTS];
RangedKitUse ranged_uses[64];
uint32_t ranged_kit_host = 0, ranged_kit_area = 0, ranged_kit_token = 0;

RangedKitUse* ranged_use(uint32_t id, uint32_t generation) {
    RangedKitUse* vacant = nullptr;
    for (auto& use : ranged_uses) {
        if (use.id == id && use.gen == generation) return &use;
        if (!use.id && !vacant) vacant = &use;
    }
    return vacant;
}

bool ranged_kit_item(uint32_t id, unsigned mask, kja_item_native::Use& found, uint32_t wanted = KJA_ITEM_NONE,
                     unsigned channels = 0) {
    __try {
        auto c = nat::creature(id);
        if (!c) return false;
        if (ranged_inventory_kit(id, found, wanted, mask, channels)) return true;
        if (!(mask & kja_ranged02::Shield)) return false;
        kja_e08::Item equipped[32]{};
        const int count = kja_e08_native::equipped(c, equipped);
        for (int i = 0; i < count; ++i) {
            const auto& item = equipped[i];
            if (wanted != KJA_ITEM_NONE && item.item != wanted) continue;
            kja_item_native::Use candidate{};
            if (kja_item_native::read(c, item.item, item.property, id, candidate) &&
                ranged_kind(candidate) == kja_ranged02::Shield &&
                (!channels || kja_enemykit01::shield_matches(candidate.spell, channels))) {
                found = candidate;
                return true;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("RANGEDAI02 carried kit inspection");
    }
    return false;
}

bool ranged_impact_clear(uint32_t actor, kja_vec3 at) {
    if (!kja_items::finite(at) || combat_context.area_id != area) return false;
    const float radius = nm_cfg.blast_cm * .01f;
    for (unsigned i = 0; i < combat_context.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& e = combat_context.entities[i];
        if (!kja_cb::valid(e) || e.hp <= 0 || nat::is_enemy(e.object_id, actor)) continue;
        nat::Facts f{};
        if (!nat::facts(e.object_id, f, false)) return false;
        if (f.area != area || f.hp <= 0) continue;
        const float x = f.feet.x - at.x, y = f.feet.y - at.y, z = f.feet.z - at.z;
        if (x * x + y * y + z * z <= radius * radius) return false;
    }
    return !nat::faulted;
}

bool ranged_pose(int i, uintptr_t gob) {
    using namespace kja_ranged02;
    const auto& r = nm_peer.actors[i];
    const auto& g = slot[i].grant;
    auto& k = ranged_kit[i];
    if (!kja_npcmodes::fresh(nm_peer.qpc, now_qpc, freq) || nm_peer.area != area || r.id != g.object_id ||
        r.epoch != g.owner_epoch || k.epoch != r.epoch || owner.slot[i].state != KJA_NPC_OWNED || !r.kit_serial ||
        !r.pose ||
        (r.pose != ForceTell && r.pose != BashTell && r.pose != kja_droid_close::BashTell &&
         (r.pose != k.kind || r.kit_serial != k.token)))
        return false;
    auto& clip = slot[i].native_clip;
    if (k.pose_serial == r.kit_serial && k.pose_kind == r.pose && clip.active && ms() < clip.until) return true;
    if (k.pose_serial == r.kit_serial && k.pose_kind == r.pose) return false;
    if (r.pose == kja_droid_close::BashTell) {
        if (!regular_droid_bash_pose(i, gob, r.target, k.droid_contact_ms)) return false;
        k.pose_serial = r.kit_serial;
        k.pose_kind = r.pose;
        k.pose_at = ms();
        ++native_anim_plays;
        return true;
    }
    k.droid_contact_ms = 0;
    const bool hkBash = r.pose == BashTell && kja_hkai01::tagged(g.reserved[2]);
    if (hkBash && !hkai01_owned(unsigned(i))) return false;
    const char* clipName = hkBash               ? "kja_hk_bash"
                           : r.pose == BashTell ? "g0a1"
                           : r.pose == Shield   ? "activate"
                                                : "castself";
    const uint32_t duration = r.pose == BashTell ? 650u : std::min(2600u, std::max(1900u, r.kit_ms + 900u));
    if (!kja_droid_native::play(gob, clipName, duration, ms(), clip)) {
        if (hkBash) return false;
        clipName = r.pose == BashTell ? "g0a2" : "castself1";
        if (!kja_droid_native::play(gob, clipName, duration, ms(), clip)) return false;
    }
    k.pose_serial = r.kit_serial;
    k.pose_kind = r.pose;
    k.pose_at = ms();
    ++native_anim_plays;
    if (log)
        log("RANGEDAI02 native_tell id=%08x epoch=%u pose=%u serial=%u clip=%s", r.id, r.epoch, r.pose, r.kit_serial,
            clipName);
    return true;
}

bool ranged_kit_commit(const kja_item_native::Use& item, kja_vec3 at) {
    __try {
        if (!kja_item_native::impact(item, at)) return false;
        kja_item_native::consume(item);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("RANGEDAI02 native kit commit");
        return false;
    }
}

void ranged_kit_tick(int i, bool fresh_peer) {
    using namespace kja_ranged02;
    auto& h = nm_host.actors[i];
    const auto& r = nm_peer.actors[i];
    const auto& g = slot[i].grant;
    auto& k = ranged_kit[i];
    if (k.id != h.id || k.epoch != h.epoch || k.generation != g.generation) {
        k = {};
        k.id = h.id;
        k.epoch = h.epoch;
        k.generation = g.generation;
    }
    const bool hkBash = r.pose == BashTell && kja_hkai01::tagged(g.reserved[2]) && hkai01_owned(unsigned(i));
    const bool regularBash = r.pose == kja_droid_close::BashTell && regular_droid_body(i);
    if (!fresh_peer || !h.id || r.id != h.id || r.epoch != h.epoch || owner.slot[i].state != KJA_NPC_OWNED ||
        !slot[i].active_echo || (g.flags & KJA_NPC_G_BOSS) ||
        ((g.flags & KJA_NPC_G_TRANSFORM_ONLY) && !hkBash && !regularBash) || !kja_enemy02::valid(g) ||
        native09_owned(g.object_id) || nm_slot == i || slot[i].cast.active ||
        (slot[i].effects.mask & (KJA_NPC_E_KNOCKDOWN | kja_stun::hold_bits))) {
        k.token = k.spent = 0;
        return;
    }
    if (r.kit_serial == k.pose_serial && r.pose == k.pose_kind && k.pose_serial && ms() - k.pose_at <= 3000) {
        h.pose_ack = k.pose_serial;
        h.pose_kind = k.pose_kind;
    }
    if (hkBash || r.pose == kja_droid_close::BashTell) return; // Native pose acknowledgement only.
    if (k.spent) {
        h.kit_spent = k.spent;
        h.kit_kind = k.kind;
        if (ms() - k.opened > 2500) {
            k.spent = 0;
            k.kind = 0;
        }
        return;
    }
    if ((!r.aim_kit && !k.token) || (r.pose && !k.token)) return;
    nat::Facts f{};
    if (!nat::facts(h.id, f, false) || f.hp <= 0 || f.area != area || f.commandable != 1 ||
        f.dialog_owner != DIALOG_NONE || f.scripted_queue || f.head != HEAD_EMPTY ||
        !kja_companion::direction(combat_context, h.id, r.target) || !nat::is_enemy(r.target, h.id) ||
        !kja_stealth_runtime::may_cast(h.id, r.target, area)) {
        k.token = 0;
        return;
    }
    auto* used = ranged_use(h.id, g.generation);
    if (!used) {
        k.token = 0;
        return;
    }
    const bool droid = device_actor08(i);
    unsigned mask = r.aim_kit & (droid ? Repair | Shield : Heal | Shield | Stim);
    const bool ordinary = enemykit01_enabled && !droid && humanoid_body(h.id);
    const auto hit = ordinary ? enemykit01_recent_hit(i) : kja_enemykit01::Hit{};
    const bool threatening_energy =
        hit.fresh(ms()) && hit.attacker == r.target && (hit.channels & kja_enemykit01::energy_mask);
    if (ordinary) {
        if (used->heals >= enemykit01_medpacs) mask &= ~Heal;
        mask &= ~(used->mask & ~unsigned(Heal));
        if (!threatening_energy) mask &= ~Shield;
    } else {
        if (used->mask & (Heal | Repair)) mask &= ~(Heal | Repair);
        mask &= ~used->mask;
    }
    if ((mask & Shield) && (shield_up08(h.id) || (droid && devices_live08()))) mask &= ~Shield;
    if (!k.token) {
        if (!mask || ms() < k.scan_at) return;
        k.scan_at = ms() + 600;
        const unsigned priorities[] = {Heal, Repair, Shield, Stim};
        for (unsigned kind : priorities) {
            if ((mask & kind) &&
                ranged_kit_item(h.id, kind, k.item, KJA_ITEM_NONE, ordinary && kind == Shield ? hit.channels : 0)) {
                if (!++ranged_kit_token) ++ranged_kit_token;
                k.token = ranged_kit_token;
                k.kind = kind;
                k.opened = ms();
                k.hp = f.hp;
                k.hit_at_offer = hit.serial;
                k.target_at_offer = r.target;
                if (ordinary && log)
                    log("ENEMYKIT01 decision=%s id=%08x target=%08x item=%08x spell=%u token=%u reason=%s",
                        kind == Heal     ? "medpac"
                        : kind == Shield ? "shield"
                                         : "stim",
                        h.id, r.target, k.item.item, k.item.spell, k.token, enemykit01_kit_reason(kind));
                break;
            }
        }
    }
    if (!k.token) return;
    if (!(mask & k.kind) || f.hp < k.hp ||
        (ordinary && (k.hit_at_offer != hit.serial || k.target_at_offer != r.target)) || ms() - k.opened > 3500 ||
        (r.pose && r.pose != k.kind)) {
        if (log) log("RANGEDAI02 kit_cancel id=%08x token=%u kind=%u", h.id, k.token, k.kind);
        k.token = 0;
        return;
    }
    h.kit_offer = k.token;
    h.kit_kind = k.kind;
    if (r.kit_stage != KitReady || r.kit_serial != k.token || h.pose_ack != k.token || h.pose_kind != k.kind ||
        r.kit_ms < (ordinary ? unsigned(kja_enemykit01::ordinary_tell_ms) : 700u) || r.kit_ms > 1800 ||
        ms() - k.pose_at < r.kit_ms)
        return;
    kja_item_native::Use current{};
    const bool same =
        ranged_kit_item(h.id, k.kind, current, k.item.item, ordinary && k.kind == Shield ? hit.channels : 0) &&
        current.property == k.item.property && current.spell == k.item.spell && current.area == area;
    const unsigned token = k.token;
    const unsigned kind = k.kind;
    k.token = 0;
    h.kit_offer = 0;
    if (!same) return;
    // Fence synchronous script re-entry before Event 8. The host never repeats a consumed token.
    used->id = h.id;
    used->gen = g.generation;
    used->mask |= kind;
    if (kind == Heal) ++used->heals;
    k.spent = h.kit_spent = token;
    k.opened = ms();
    const bool applied = ranged_kit_commit(current, f.feet);
    if (log)
        log("RANGEDAI02 native_kit id=%08x token=%u kind=%u item=%08x accepted=%d", h.id, token, kind, current.item,
            int(applied));
}

int ranged_bash_route(const kja_cb_event& e, const kja_cb_k2& hb, uint64_t now, uint64_t f,
                      kja_cb::DamageRequest& req) {
    const int attackSlot = owner.find_owning(e.attacker);
    if (attackSlot >= 0 && kja_hkai01::tagged(slot[attackSlot].grant.reserved[2]) &&
        kja_dm01_k2::appearance_row(nat::creature(e.attacker)) == hkcombat187::appearance)
        return hk181_strike_route ? hk181_strike_route(*this, unsigned(attackSlot), e, hb, now, f, req) : 0;
    if (!kja_npc_core::common_gates(e, hb, now, f) || e.kind != KJA_CB_MELEE || e.hand > 1 || e.critical_hint ||
        !e.attack_token || !kja_npcmodes::fresh(nm_peer.qpc, now, f) || nm_peer.host_epoch != hb.host_epoch ||
        nm_peer.area != area || kja_companion::direction(hb, e.attacker, e.target) != 2 ||
        !nat::is_enemy(e.target, e.attacker))
        return 0;
    const int i = owner.find_owning(e.attacker);
    if (i < 0 || owner.slot[i].state != KJA_NPC_OWNED || !slot[i].active_echo) return 0;
    const auto& g = slot[i].grant;
    auto& k = ranged_kit[i];
    const auto& r = nm_peer.actors[i];
    const bool hkBash = kja_hkai01::tagged(g.reserved[2]) && hkai01_owned(unsigned(i));
    const bool regular_bash = k.pose_kind == kja_droid_close::BashTell && regular_droid_body(i);
    const bool paired = regular_bash && droidclose53_peer(slot[i]);
    const bool left = paired && g.right.weapon_class == KJA_W_NONE && kja_blaster::ranged(g.left.weapon_class);
    const auto& bash_weapon = left ? g.left : g.right;
    if (e.hand != unsigned(left) || (paired && !droidclose53_attack(slot[i]))) return 0;
    if (!kja_enemy02::valid(g) || g.hp <= 0 || kja_companion::ally(g) || (g.flags & KJA_NPC_G_BOSS) ||
        ((g.flags & KJA_NPC_G_TRANSFORM_ONLY) && !hkBash && !regular_bash) ||
        (g.effects & (KJA_NPC_E_HELPLESS | KJA_NPC_E_KNOCKDOWN | KJA_NPC_E_FEARED)) || k.epoch != e.loadout_revision ||
        g.owner_epoch != k.epoch || r.id != e.attacker || r.epoch != k.epoch || r.target != e.target ||
        (!regular_bash && k.pose_kind != kja_ranged02::BashTell) || k.pose_serial != e.attack_token ||
        k.bash_used >= e.attack_token || ms() - k.pose_at > (regular_bash ? 1250u : 650u) ||
        e.item_id != bash_weapon.object_id || e.weapon_class != bash_weapon.weapon_class)
        return 0;
    const auto* a = kja_npc_core::snapshot_entity(hb, e.attacker);
    const auto* t = kja_npc_core::snapshot_entity(hb, e.target);
    if (!a || a->generation != g.generation || a->hp <= 0) return 0;
    nat::Facts current{};
    if (!nat::facts(e.attacker, current, false) || current.hp <= 0 || current.area != area ||
        current.commandable != 1 || current.dialog_owner != DIALOG_NONE || current.scripted_queue ||
        !kja_stealth_runtime::may_cast(e.attacker, e.target, area))
        return 0;
    if (e.target == hb.player_id) {
        if (e.target_generation || hb.player_hp <= 0) return 0;
    } else if (!t || t->generation != e.target_generation || t->hp <= 0) {
        return 0;
    }
    if (regular_bash && !regular_droid_bash_hit(i, e, ms() - k.pose_at, k.droid_contact_ms)) return 0;
    if (regular_bash && droidclose53_peer(slot[i]))
        droidclose53_contact(i, e); // Commit on CB01 verdict, including a deferred mesh capture.
    else
        k.bash_used = e.attack_token;
    req = {e.attacker,
           e.target,
           e.item_id,
           e.hand,
           0,
           KJA_CB_MELEE,
           e.location,
           e.point,
           t ? t->flags : 0u,
           t ? t->weapon_class : uint32_t(KJA_W_NONE)};
    return 2;
}
