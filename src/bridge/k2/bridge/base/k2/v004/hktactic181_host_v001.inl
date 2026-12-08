// Host ownership for the hostile HK-50 only. Included by HKREALTIME148.
bool hk181StatusStunned(uintptr_t victim) {
    uint16_t status = 0;
    // EffectStun (VM 161) and EffectDroidStun (VM 391) apply subtypes 4 and 3.
    return victim && kja_stun_native::status(victim, status) && (status == 4 || status == 3);
}

// Direct EffectStun has a creator but no gear-spell row. Resolve just its native stun record and require the same
// serial while the target is held.
uint64_t hk181EffectSerial(uint32_t target, uint32_t caster) {
    const auto creature = nat::creature(target);
    uint64_t effect = 0;
    if (!creature || !caster) return 0;
    __try {
        const auto count = nat::field<int>(creature, 0x14c);
        const auto list = nat::field<uintptr_t>(creature, 0x148);
        if (count < 0 || count > 512 || (!list && count)) return 0;
        for (int i = 0; i < count; ++i) {
            const auto item = nat::field<uintptr_t>(list, i * sizeof(uintptr_t));
            if (!item || nat::field<uint16_t>(item, 8) != 8 || nat::field<uint32_t>(item, 0x18) != caster) continue;
            const auto serial = nat::field<uint64_t>(item, 0);
            if (!serial || (effect && serial != effect)) return 0;
            effect = serial;
        }
        return effect;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

bool hk181LiveTarget(kja_enemy::Runtime& rt, const kja_npc_grant& grant, hkreal148::Target target) {
    return target.id && hk148Target(rt, target) &&
           (nat::is_enemy(grant.object_id, target.id) || nat::is_enemy(target.id, grant.object_id)) &&
           kja_stealth_runtime::may_cast(grant.object_id, target.id, rt.area);
}

bool hk181Visibility(uintptr_t part, uint8_t value) {
    __try {
        auto& visible = *reinterpret_cast<uint8_t*>(part + 0x2c);
        visible = value;
        return visible == value;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool hk181EmptyHands(kja_enemy::Runtime& rt, unsigned i, HkAttackLease& lease, bool first) {
    const auto& slot = rt.slot[i];
    const auto body = mdjet13s1::body_now(slot.grant.object_id);
    if (!body || body != slot.gob || !hn::guard()) return false;
    const auto root = hn::root(body);
    hn::Graph graph{};
    if (!root.part || !hn::graph(body, graph)) return false;
    if (first)
        lease.strikeBody = root;
    else if (!root.same(lease.strikeBody))
        return false;
    const kja_equipped_weapon* weapons[] = {&slot.grant.right, &slot.grant.left};
    for (unsigned hand = 0; hand < 2; ++hand) {
        const int index = graph.body_child(hand ? "lhand" : "rhand", 0, 0);
        if (weapons[hand]->object_id != KJA_ITEM_NONE && index <= 0) return false;
        if (index <= 0) continue;
        for (unsigned j = 1; j < graph.count; ++j) {
            if (!graph.in_subtree(j, unsigned(index))) continue;
            const auto part = hn::root(graph.gob[j]);
            if (!part.part) return false;
            if (first) {
                if (lease.hiddenCount >= sizeof(lease.hidden) / sizeof(lease.hidden[0])) return false;
                lease.hidden[lease.hiddenCount++] = part;
            } else {
                bool known = false;
                for (unsigned k = 0; k < lease.hiddenCount; ++k)
                    if (part.same(lease.hidden[k])) {
                        known = true;
                        break;
                    }
                if (!known) return false;
            }
            if (!hk181Visibility(part.part, 0)) return false;
        }
    }
    return true;
}

#include "hkfists181_host_v001.inl"
