// Members of the existing exact-EXE-gated NPCMODES runtime.
bool nm_catch_enabled = false;
bool nm_rocket_catch_enabled = false;

uint32_t nm_catch_player(bool enabled) {
    if (!enabled || !player || player == NONE) return 0;
    __try {
        const auto actor = nat::creature(player);
        const auto stats = actor ? nat::field<uintptr_t>(actor, 0x1198) : 0;
        if (!stats || nat::field<uint32_t>(actor, 0x90) != area || !nat::has_feat(stats, 276))
            return 0; // K2 and K1Campaign.
        const unsigned count = nat::field<uint8_t>(stats, 0x8d);
        if (!count || count > 8) return 0;
        int levels = 0;
        for (unsigned i = 0; i < count; ++i) {
            const auto info = stats + i * 0x28;
            if (!kja_forcefix05::jedi_class(nat::field<uint8_t>(info, 0xab))) continue;
            const int level = nat::field<uint8_t>(info, 0xac);
            const int drain = nat::field<uint8_t>(info, 0xad);
            if (level > drain) levels += level - drain;
        }
        // This signed modifier is used by the native FP maximum (0057ECA0).
        return kja_forcefix05::pack_catcher(nat::field<int8_t>(stats, 0xf6), levels);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

bool nm_catch_return_clear(const kja_item_native::Use& original, kja_vec3 point) {
    if (original.target != player || !kja_items::finite(point) || !kja_forcefix05::catcher_present(nm_host.pad))
        return false;
    nat::Facts catcher{}, thrower{};
    if (!nat::facts(player, catcher, false) || !nat::facts(original.actor, thrower, false) || catcher.area != area ||
        thrower.area != area || catcher.hp <= 0 || thrower.hp <= 0 ||
        (!nat::is_enemy(original.actor, player) && !nat::is_enemy(player, original.actor)))
        return false;
    const float dx = thrower.feet.x - point.x;
    const float dy = thrower.feet.y - point.y;
    const float dz = thrower.feet.z - point.z;
    return dx * dx + dy * dy + dz * dz <= 2.5f * 2.5f && nm_friends(player, original.actor, point) &&
           ranged_impact_clear(player, point);
}

void nm_catch_terminal(const kja_npcmodes::Report& reply) {
    const auto original = nm_use;
    const unsigned token = nm_tx.token;
    const bool clear = reply.phase == kja_forcefix05::grenade_returned && nm_catch_return_clear(original, reply.point);
    auto returned = original;
    returned.actor = player;
    returned.target = original.actor;
    // Retire first. Native Event 8 may run a script and reenter the bridge.
    nm_cancel(clear ? "forcecatch_return" : "forcecatch_retired");
    bool applied = false;
    __try {
        if (clear) applied = kja_item_native::impact(returned, reply.point);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nat::fail("FORCEFIX05 return impact");
    }
    if (log)
        log("FORCEFIX05 catch terminal token=%u catcher=%08x thrower=%08x item=%08x spell=%u native_event8=%d", token,
            returned.actor, original.actor, returned.item, returned.spell, int(applied));
}
